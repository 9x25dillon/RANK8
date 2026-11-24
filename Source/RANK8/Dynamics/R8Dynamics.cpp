#include "Dynamics/R8Dynamics.h"

#include <algorithm>
#include <cmath>

namespace R8::Dynamics
{

namespace
{

inline constexpr double kGravityMps2 = 9.80665;

[[nodiscard]] Core::Quaternion QuaternionFromRpy(double roll_rad, double pitch_rad, double yaw_rad)
{
    const double cr = std::cos(roll_rad * 0.5);
    const double sr = std::sin(roll_rad * 0.5);
    const double cp = std::cos(pitch_rad * 0.5);
    const double sp = std::sin(pitch_rad * 0.5);
    const double cy = std::cos(yaw_rad * 0.5);
    const double sy = std::sin(yaw_rad * 0.5);

    Core::Quaternion q;
    q.w = cr * cp * cy + sr * sp * sy;
    q.x = sr * cp * cy - cr * sp * sy;
    q.y = cr * sp * cy + sr * cp * sy;
    q.z = cr * cp * sy - sr * sp * cy;
    return q;
}

} // namespace

R8DynamicsWorld::R8DynamicsWorld(
    DirtContactProfile dirt,
    RiderBodyParams rider_body,
    double bull_mass_kg)
    : dirt_(dirt),
      rider_body_(rider_body),
      bull_mass_kg_(std::max(100.0, bull_mass_kg))
{
}

void R8DynamicsWorld::Reset(Core::RideState& state)
{
    bull_grounded_ = true;
    ground_contact_emitted_ = false;
    grip_overload_ticks_ = 0;
    next_event_id_ = 1;

    bull_roll_rad_ = 0.0;
    bull_pitch_rad_ = 0.0;
    bull_yaw_rad_ = 0.0;

    rider_lean_rad_ = 0.0;
    rider_lean_vel_radps_ = 0.0;
    rider_twist_rad_ = 0.0;
    rider_twist_vel_radps_ = 0.0;
    rider_pitch_rad_ = 0.0;
    rider_pitch_vel_radps_ = 0.0;

    state.bull = Core::BodyState{};
    state.bull.position_m.value = {0.0, 0.0, dirt_.bull_standing_height_m};
    state.bull.orientation = Core::Quaternion{0.0, 0.0, 0.0, 1.0};

    state.rider = Core::BodyState{};
    state.rider.position_m.value = {0.0, 0.0, dirt_.bull_standing_height_m + rider_body_.torso_com_height_m};
    state.rider.orientation = Core::Quaternion{0.0, 0.0, 0.0, 1.0};

    state.riding_hand_attached = true;
    state.free_hand_contact_confirmed = false;
    state.grip_load_n = 0.0;
    state.grip_capacity_n = 0.0;
    state.balance_error_rad = 0.0;
    state.balance_pitch_rad = 0.0;
}

Core::RideEvent R8DynamicsWorld::MakeEvent(
    std::uint64_t tick,
    std::uint32_t sub_tick_order,
    Core::RideEventType type,
    Core::RuleEffect effect,
    float impulse_n_s)
{
    Core::RideEvent ev{};
    ev.event_id = next_event_id_++;
    ev.time.tick = tick;
    ev.time.sub_tick_fraction = 0;
    ev.sub_tick_order = sub_tick_order;
    ev.type = type;
    ev.source = Core::RideEventSource::Physics;
    ev.rule_effect = effect;
    ev.actor_id = 1;
    ev.impulse_n_s = impulse_n_s;
    ev.confidence = 1.0F;
    return ev;
}

double R8DynamicsWorld::BullForwardSpeedMps(const Core::RideState& state) const
{
    return state.bull.linear_velocity_mps.value.x * std::cos(bull_yaw_rad_) +
        state.bull.linear_velocity_mps.value.y * std::sin(bull_yaw_rad_);
}

DynamicsStepReport R8DynamicsWorld::Step(
    Core::RideState& state,
    const BullAI::BullActuatorCommand& bull_cmd,
    const Rider::RiderActuatorCommand& rider_cmd,
    const Core::RideInputCommand& input,
    double dt_s)
{
    DynamicsStepReport report{};
    if (dt_s <= 0.0)
    {
        return report;
    }

    std::uint32_t sub_order = 0;
    if (state.simulation_tick == 1)
    {
        report.emitted_events.push_back(
            MakeEvent(state.simulation_tick, sub_order++, Core::RideEventType::ChuteExit, Core::RuleEffect::None));
    }

    // 1. Bull linear dynamics with explicit dirt contact model (R8-008, R8-009).
    const double penetration_m = dirt_.bull_standing_height_m - state.bull.position_m.value.z;
    bull_grounded_ = penetration_m >= -0.02;

    double normal_force_n = 0.0;
    if (penetration_m > 0.0)
    {
        normal_force_n =
            dirt_.normal_stiffness_n_per_m * penetration_m -
            dirt_.normal_damping_n_s_per_m * state.bull.linear_velocity_mps.value.z;
        normal_force_n = std::max(0.0, normal_force_n);
    }

    double fx = 0.0;
    double fy = 0.0;
    double fz = -bull_mass_kg_ * kGravityMps2 + normal_force_n;

    if (bull_grounded_)
    {
        // Rotate local bull forward push into world X/Y via yaw.
        const double cy = std::cos(bull_yaw_rad_);
        const double sy = std::sin(bull_yaw_rad_);
        fx += bull_cmd.ground_push_force_n.value.x * cy;
        fy += bull_cmd.ground_push_force_n.value.x * sy;
        fz += bull_cmd.ground_push_force_n.value.z;

        // Simple Coulomb-like dirt drag on horizontal velocity.
        const double max_drag = dirt_.horizontal_friction_coeff * (normal_force_n + bull_mass_kg_ * kGravityMps2);
        fx -= std::clamp(state.bull.linear_velocity_mps.value.x * 950.0, -max_drag, max_drag);
        fy -= std::clamp(state.bull.linear_velocity_mps.value.y * 950.0, -max_drag, max_drag);
    }

    const double ax = fx / bull_mass_kg_;
    const double ay = fy / bull_mass_kg_;
    const double az = fz / bull_mass_kg_;

    state.bull.linear_velocity_mps.value.x += ax * dt_s;
    state.bull.linear_velocity_mps.value.y += ay * dt_s;
    state.bull.linear_velocity_mps.value.z += az * dt_s;

    state.bull.position_m.value.x += state.bull.linear_velocity_mps.value.x * dt_s;
    state.bull.position_m.value.y += state.bull.linear_velocity_mps.value.y * dt_s;
    state.bull.position_m.value.z += state.bull.linear_velocity_mps.value.z * dt_s;
    if (state.bull.position_m.value.z < dirt_.ground_z_m + 0.5)
    {
        state.bull.position_m.value.z = dirt_.ground_z_m + 0.5;
        state.bull.linear_velocity_mps.value.z = std::max(0.0, state.bull.linear_velocity_mps.value.z);
    }

    // 2. Bull angular dynamics (bounded roll/pitch restoration + yaw spin).
    const double roll_restore_nm = -2800.0 * bull_roll_rad_ - 520.0 * state.bull.angular_velocity_radps.value.x;
    const double pitch_restore_nm = -3200.0 * bull_pitch_rad_ - 620.0 * state.bull.angular_velocity_radps.value.y;
    const double yaw_drag_nm = -480.0 * state.bull.angular_velocity_radps.value.z;

    const double bull_alpha_x = (bull_cmd.body_torque_nm.value.x + roll_restore_nm) / bull_inertia_kg_m2_;
    const double bull_alpha_y = (bull_cmd.body_torque_nm.value.y + pitch_restore_nm) / bull_inertia_kg_m2_;
    const double bull_alpha_z = (bull_cmd.body_torque_nm.value.z + yaw_drag_nm) / bull_inertia_kg_m2_;

    state.bull.angular_velocity_radps.value.x += bull_alpha_x * dt_s;
    state.bull.angular_velocity_radps.value.y += bull_alpha_y * dt_s;
    state.bull.angular_velocity_radps.value.z += bull_alpha_z * dt_s;

    bull_roll_rad_ = std::clamp(bull_roll_rad_ + state.bull.angular_velocity_radps.value.x * dt_s, -0.65, 0.65);
    bull_pitch_rad_ = std::clamp(bull_pitch_rad_ + state.bull.angular_velocity_radps.value.y * dt_s, -0.75, 0.75);
    bull_yaw_rad_ += state.bull.angular_velocity_radps.value.z * dt_s;

    state.bull.orientation = QuaternionFromRpy(bull_roll_rad_, bull_pitch_rad_, bull_yaw_rad_);

    // 3. Rider reduced-order inverted pendulum coupled to bull acceleration (R8-010, R8-011).
    const double gravity_destabilizing_nm =
        rider_body_.torso_mass_kg * kGravityMps2 * rider_body_.torso_com_height_m * std::sin(rider_lean_rad_);

    // Bull lateral roll & yaw spin induce inertial disturbance torque on the rider.
    const double bull_disturbance_nm =
        -rider_body_.torso_mass_kg * rider_body_.torso_com_height_m *
        (bull_alpha_x * 0.75 + state.bull.angular_velocity_radps.value.z * 1.15);

    const double seat_damping_nm =
        -(18.0 + rider_cmd.extra_seat_damping_nm_s_per_rad) * rider_lean_vel_radps_;

    const double total_lean_torque_nm =
        rider_cmd.lean_torque_nm + gravity_destabilizing_nm + bull_disturbance_nm + seat_damping_nm;

    const double lean_alpha = total_lean_torque_nm / rider_body_.torso_inertia_kg_m2;
    rider_lean_vel_radps_ += lean_alpha * dt_s;
    rider_lean_rad_ += rider_lean_vel_radps_ * dt_s;

    // 3b. Fore-aft pendulum (+pitch = torso toward the bull's head, about SI +Y).
    // Gravity is amplified by the share of the bull's vertical acceleration the
    // torso feels; a forward surge and a nose-down pitch rotate the seat out
    // from under the torso, tipping it back.
    {
        const double cy = std::cos(bull_yaw_rad_);
        const double sy = std::sin(bull_yaw_rad_);
        const double surge_accel_mps2 = ax * cy + ay * sy;
        const double effective_g = std::max(0.0, kGravityMps2 + rider_body_.pitch_vertical_coupling * az);
        const double m_h = rider_body_.torso_mass_kg * rider_body_.torso_com_height_m;

        const double gravity_pitch_nm = m_h * effective_g * std::sin(rider_pitch_rad_);
        const double pitch_disturbance_nm =
            -m_h * (rider_body_.pitch_surge_coupling * surge_accel_mps2 +
                       rider_body_.pitch_bull_alpha_coupling * bull_alpha_y);
        const double pitch_damping_nm =
            -(18.0 + rider_cmd.extra_seat_damping_nm_s_per_rad) * rider_pitch_vel_radps_;

        const double pitch_alpha =
            (rider_cmd.pitch_torque_nm + gravity_pitch_nm + pitch_disturbance_nm + pitch_damping_nm) /
            rider_body_.torso_inertia_kg_m2;
        rider_pitch_vel_radps_ += pitch_alpha * dt_s;
        rider_pitch_rad_ += rider_pitch_vel_radps_ * dt_s;
    }

    const double twist_alpha =
        (rider_cmd.twist_torque_nm - 10.0 * rider_twist_vel_radps_) / rider_body_.twist_inertia_kg_m2;
    rider_twist_vel_radps_ += twist_alpha * dt_s;
    rider_twist_rad_ = std::clamp(rider_twist_rad_ + rider_twist_vel_radps_ * dt_s, -1.2, 1.2);

    // 4. Riding-hand rope load vs grip capacity with debounced breakaway (R8-012).
    const double dynamic_accel_mag = std::sqrt(ax * ax + ay * ay + std::max(0.0, az) * std::max(0.0, az));
    // Leaning sideways or sitting back hangs torso weight on the riding hand;
    // leaning forward over the rope does not.
    const double side_load = std::sin(rider_lean_rad_);
    const double back_load = std::max(0.0, -std::sin(rider_pitch_rad_));
    const double lean_tension_n =
        rider_body_.torso_mass_kg * kGravityMps2 * std::sqrt(side_load * side_load + back_load * back_load) * 1.35;
    const double grip_load_n = std::max(0.0, lean_tension_n + rider_body_.torso_mass_kg * dynamic_accel_mag * 0.45);

    state.grip_load_n = grip_load_n;
    state.grip_capacity_n = rider_cmd.effective_grip_capacity_n;
    state.balance_error_rad = rider_lean_rad_;
    state.balance_pitch_rad = rider_pitch_rad_;

    if (state.riding_hand_attached)
    {
        const bool explicit_release = input.Clamped().grip_request <= 0.05F;
        const bool overloaded = grip_load_n > rider_cmd.effective_grip_capacity_n;
        if (explicit_release || overloaded)
        {
            ++grip_overload_ticks_;
            if (grip_overload_ticks_ >= rider_body_.grip_break_debounce_ticks)
            {
                state.riding_hand_attached = false;
                report.emitted_events.push_back(MakeEvent(
                    state.simulation_tick,
                    sub_order++,
                    Core::RideEventType::HandRelease,
                    Core::RuleEffect::Disqualify,
                    static_cast<float>(grip_load_n * dt_s)));
            }
        }
        else
        {
            grip_overload_ticks_ = 0;
        }
    }

    // 5. Buck-off / ground-contact check.
    const bool fell_sideways = std::abs(rider_lean_rad_) >= rider_body_.fall_angle_rad;
    const bool fell_forward = rider_pitch_rad_ >= rider_body_.fall_pitch_forward_rad;
    const bool fell_back = rider_pitch_rad_ <= -rider_body_.fall_pitch_back_rad;
    if (!ground_contact_emitted_ && (fell_sideways || fell_forward || fell_back))
    {
        ground_contact_emitted_ = true;

        // If two limits are crossed on the same tick, the one furthest past its limit wins.
        const double side_excess = std::abs(rider_lean_rad_) / rider_body_.fall_angle_rad;
        const double pitch_excess = rider_pitch_rad_ >= 0.0
            ? rider_pitch_rad_ / rider_body_.fall_pitch_forward_rad
            : -rider_pitch_rad_ / rider_body_.fall_pitch_back_rad;
        Core::RideFallDirection direction = Core::RideFallDirection::None;
        if (side_excess >= pitch_excess)
        {
            // +lean tips the torso right (SI +Y is left).
            direction = rider_lean_rad_ >= 0.0 ? Core::RideFallDirection::Right : Core::RideFallDirection::Left;
        }
        else
        {
            direction = rider_pitch_rad_ >= 0.0 ? Core::RideFallDirection::Forward : Core::RideFallDirection::Back;
        }

        Core::RideEvent contact = MakeEvent(
            state.simulation_tick,
            sub_order++,
            Core::RideEventType::RiderGroundContact,
            Core::RuleEffect::Disqualify,
            static_cast<float>(rider_body_.torso_mass_kg *
                std::sqrt(rider_lean_vel_radps_ * rider_lean_vel_radps_ + rider_pitch_vel_radps_ * rider_pitch_vel_radps_)));
        contact.fall_direction = direction;
        report.emitted_events.push_back(contact);
    }

    // Update rider world proxy position relative to bull back.
    const double lateral_offset_m = rider_body_.torso_com_height_m * std::sin(rider_lean_rad_);
    const double vertical_offset_m = rider_body_.torso_com_height_m * std::cos(rider_lean_rad_);
    state.rider.position_m.value.x = state.bull.position_m.value.x + rider_body_.torso_com_height_m * std::sin(rider_pitch_rad_);
    state.rider.position_m.value.y = state.bull.position_m.value.y + lateral_offset_m;
    state.rider.position_m.value.z = state.bull.position_m.value.z + vertical_offset_m;
    state.rider.orientation =
        QuaternionFromRpy(rider_lean_rad_, bull_pitch_rad_ * 0.5 + rider_pitch_rad_, bull_yaw_rad_ + rider_twist_rad_);

    report.bull_grounded = bull_grounded_;
    report.ground_reaction_force_n = normal_force_n;
    report.rider_pelvis_lean_rad = rider_lean_rad_;
    report.rider_pelvis_lean_vel_radps = rider_lean_vel_radps_;
    report.rider_torso_twist_rad = rider_twist_rad_;
    report.rider_torso_twist_vel_radps = rider_twist_vel_radps_;
    report.rider_pelvis_pitch_rad = rider_pitch_rad_;
    report.rider_pelvis_pitch_vel_radps = rider_pitch_vel_radps_;
    return report;
}

} // namespace R8::Dynamics
