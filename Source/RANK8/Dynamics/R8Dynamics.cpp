#include "Dynamics/R8Dynamics.h"

#include <algorithm>
#include <cmath>

namespace R8::Dynamics
{

namespace
{

inline constexpr double kGravityMps2 = 9.80665;

struct LocalHoofOffset
{
    double x_m; // +forward
    double y_m; // +left (SI)
};

// FL, FR, RL, RR hoof ground patches relative to bull COM (matching AR8BullActor geometry).
inline constexpr std::array<LocalHoofOffset, 4> kHoofOffsets{{
    {0.80, 0.28},
    {0.80, -0.28},
    {-0.80, 0.28},
    {-0.80, -0.28},
}};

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
    hoof_contact_count_ = 4;
    ground_contact_emitted_ = false;
    free_hand_dq_emitted_ = false;
    grip_overload_ticks_ = 0;
    free_hand_contact_ticks_ = 0;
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
    rider_free_arm_rad_ = 0.65;
    rider_free_arm_vel_radps_ = 0.0;

    state.bull = Core::BodyState{};
    state.bull.position_m.value = {0.0, 0.0, dirt_.bull_standing_height_m};
    state.bull.orientation = Core::Quaternion{0.0, 0.0, 0.0, 1.0};

    state.rider = Core::BodyState{};
    state.rider.position_m.value = {0.0, 0.0, dirt_.bull_standing_height_m + rider_body_.torso_com_height_m};
    state.rider.orientation = Core::Quaternion{0.0, 0.0, 0.0, 1.0};

    state.riding_hand_attached = true;
    state.free_hand_contact_confirmed = false;
    state.hoof_contact_count = 4;
    state.grip_load_n = 0.0;
    state.grip_capacity_n = 0.0;
    state.balance_error_rad = 0.0;
    state.balance_pitch_rad = 0.0;
    state.free_arm_elevation_rad = rider_free_arm_rad_;
}

Core::RideEvent R8DynamicsWorld::MakeEvent(
    std::uint64_t tick,
    std::uint32_t sub_tick_order,
    Core::RideEventType type,
    Core::RuleEffect effect,
    float impulse_n_s,
    float confidence)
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
    ev.confidence = confidence;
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

    // 1. Bull root suspension + four-hoof contact load distribution (R8-008, R8-009, R8-016).
    const double cy = std::cos(bull_yaw_rad_);
    const double sy = std::sin(bull_yaw_rad_);
    const double sin_pitch = std::sin(bull_pitch_rad_);
    const double sin_roll = std::sin(bull_roll_rad_);

    const double root_penetration_m = dirt_.bull_standing_height_m - state.bull.position_m.value.z;
    bull_grounded_ = root_penetration_m >= -0.02;

    double normal_force_n = 0.0;
    if (root_penetration_m > 0.0)
    {
        normal_force_n = std::max(
            0.0,
            dirt_.normal_stiffness_n_per_m * root_penetration_m -
                dirt_.normal_damping_n_s_per_m * state.bull.linear_velocity_mps.value.z);
    }

    // Partition total ground reaction force across FL, FR, RL, RR hooves by pitch & roll attitude.
    const double front_share = std::clamp(0.5 + 0.45 * sin_pitch, 0.05, 0.95);
    const double left_share = std::clamp(0.5 - 0.45 * sin_roll, 0.05, 0.95);
    const std::array<double, 4> hoof_weights{{
        front_share * left_share,
        front_share * (1.0 - left_share),
        (1.0 - front_share) * left_share,
        (1.0 - front_share) * (1.0 - left_share),
    }};

    double front_force_n = 0.0;
    double rear_force_n = 0.0;
    double max_slip_mps = 0.0;
    std::uint8_t contact_count = 0;

    for (std::size_t i = 0; i < kHoofOffsets.size(); ++i)
    {
        const double lx = kHoofOffsets[i].x_m;
        const double ly = kHoofOffsets[i].y_m;

        const double wx = state.bull.position_m.value.x + lx * cy - ly * sy;
        const double wy = state.bull.position_m.value.y + lx * sy + ly * cy;
        const double wz = state.bull.position_m.value.z - dirt_.bull_standing_height_m - lx * sin_pitch + ly * sin_roll;

        const double hoof_vx = state.bull.linear_velocity_mps.value.x - state.bull.angular_velocity_radps.value.z * (lx * sy + ly * cy);
        const double hoof_vy = state.bull.linear_velocity_mps.value.y + state.bull.angular_velocity_radps.value.z * (lx * cy - ly * sy);
        const double slip_speed = std::hypot(hoof_vx, hoof_vy);

        const double pen_m = dirt_.ground_z_m - wz;
        const bool touching = bull_grounded_ && (pen_m >= -0.05);
        const double hoof_n = normal_force_n * hoof_weights[i];

        if (touching)
        {
            ++contact_count;
            max_slip_mps = std::max(max_slip_mps, slip_speed);
        }

        if (i < 2)
        {
            front_force_n += hoof_n;
        }
        else
        {
            rear_force_n += hoof_n;
        }

        report.hooves[i].world_position_m.value = {wx, wy, std::max(dirt_.ground_z_m, wz)};
        report.hooves[i].penetration_m = std::max(0.0, pen_m);
        report.hooves[i].normal_force_n = hoof_n;
        report.hooves[i].slip_speed_mps = touching ? slip_speed : 0.0;
        report.hooves[i].in_contact = touching;
    }

    hoof_contact_count_ = contact_count;
    state.hoof_contact_count = contact_count;

    double fx = 0.0;
    double fy = 0.0;
    double fz = -bull_mass_kg_ * kGravityMps2 + normal_force_n;

    if (bull_grounded_)
    {
        // Rotate local bull forward push into world X/Y via yaw.
        fx += bull_cmd.ground_push_force_n.value.x * cy;
        fy += bull_cmd.ground_push_force_n.value.x * sy;
        fz += bull_cmd.ground_push_force_n.value.z;

        // Isotropic Coulomb-bounded dirt drag: ||F_drag_xy|| <= mu * N.
        const double max_drag = dirt_.horizontal_friction_coeff * normal_force_n;
        double drag_x = state.bull.linear_velocity_mps.value.x * 950.0;
        double drag_y = state.bull.linear_velocity_mps.value.y * 950.0;
        const double drag_mag = std::hypot(drag_x, drag_y);
        if (drag_mag > max_drag && drag_mag > 1.0e-9)
        {
            const double scale = max_drag / drag_mag;
            drag_x *= scale;
            drag_y *= scale;
        }
        fx -= drag_x;
        fy -= drag_y;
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

    // 2b. Free-arm elevation dynamics & inertial counterbalance (R8-018, R8-020).
    const double free_arm_alpha =
        (rider_cmd.free_arm_torque_nm - 4.0 * rider_free_arm_vel_radps_) /
        std::max(0.2, rider_body_.free_arm_inertia_kg_m2);
    rider_free_arm_vel_radps_ += free_arm_alpha * dt_s;
    rider_free_arm_rad_ = std::clamp(rider_free_arm_rad_ + rider_free_arm_vel_radps_ * dt_s, -0.35, 1.35);
    state.free_arm_elevation_rad = rider_free_arm_rad_;

    // Actively sweeping the free arm (non-zero arm velocity) transfers bounded reaction torque;
    // a stationary arm adds zero hidden passive damping.
    const double free_arm_counter_lean_nm =
        -0.85 * std::max(0.0, std::sin(rider_free_arm_rad_)) * rider_free_arm_vel_radps_;

    // 3. Rider reduced-order inverted pendulum coupled to bull acceleration (R8-010, R8-011).
    const double gravity_destabilizing_nm =
        rider_body_.torso_mass_kg * kGravityMps2 * rider_body_.torso_com_height_m * std::sin(rider_lean_rad_);

    const double bull_disturbance_nm =
        -rider_body_.torso_mass_kg * rider_body_.torso_com_height_m *
        (bull_alpha_x * 0.75 + state.bull.angular_velocity_radps.value.z * 1.15);

    const double seat_damping_nm =
        -(18.0 + rider_cmd.extra_seat_damping_nm_s_per_rad) * rider_lean_vel_radps_;

    const double total_lean_torque_nm =
        rider_cmd.lean_torque_nm + gravity_destabilizing_nm + bull_disturbance_nm + seat_damping_nm + free_arm_counter_lean_nm;

    const double lean_alpha = total_lean_torque_nm / rider_body_.torso_inertia_kg_m2;
    rider_lean_vel_radps_ += lean_alpha * dt_s;
    rider_lean_rad_ += rider_lean_vel_radps_ * dt_s;

    // 3b. Fore-aft pendulum (+pitch = torso toward the bull's head, about SI +Y).
    {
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

    // 4. Riding-hand rope load vs grip capacity with debounced breakaway (R8-012, R8-019).
    const double dynamic_accel_mag = std::sqrt(ax * ax + ay * ay + std::max(0.0, az) * std::max(0.0, az));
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
                report.hand_release_by_overload = !explicit_release && overloaded;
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

    // 4b. Free-hand contact classifier with dwell debouncing (R8-020, R8-T004, R8-T005).
    // Dropping the free arm into the bull's hide while pitched/leaned over triggers contact.
    if (!free_hand_dq_emitted_)
    {
        const bool arm_dropped_into_bull =
            rider_free_arm_rad_ <= rider_body_.free_hand_slap_elevation_rad &&
            (std::abs(rider_lean_rad_) >= 0.20 || rider_pitch_rad_ >= 0.18);
        if (arm_dropped_into_bull)
        {
            ++free_hand_contact_ticks_;
            if (free_hand_contact_ticks_ >= rider_body_.free_hand_contact_debounce_ticks)
            {
                free_hand_dq_emitted_ = true;
                state.free_hand_contact_confirmed = true;
                const float slap_impulse = static_cast<float>(
                    3.5 * std::max(0.2, std::abs(rider_free_arm_vel_radps_)));
                report.emitted_events.push_back(MakeEvent(
                    state.simulation_tick,
                    sub_order++,
                    Core::RideEventType::FreeHandContact,
                    Core::RuleEffect::Disqualify,
                    slap_impulse,
                    0.95F));
            }
        }
        else
        {
            free_hand_contact_ticks_ = 0;
        }
    }

    // 5. Buck-off / ground-contact check.
    const bool fell_sideways = std::abs(rider_lean_rad_) >= rider_body_.fall_angle_rad;
    const bool fell_forward = rider_pitch_rad_ >= rider_body_.fall_pitch_forward_rad;
    const bool fell_back = rider_pitch_rad_ <= -rider_body_.fall_pitch_back_rad;
    if (!ground_contact_emitted_ && (fell_sideways || fell_forward || fell_back))
    {
        ground_contact_emitted_ = true;

        const double side_excess = std::abs(rider_lean_rad_) / rider_body_.fall_angle_rad;
        const double pitch_excess = rider_pitch_rad_ >= 0.0
            ? rider_pitch_rad_ / rider_body_.fall_pitch_forward_rad
            : -rider_pitch_rad_ / rider_body_.fall_pitch_back_rad;
        Core::RideFallDirection direction = Core::RideFallDirection::None;
        if (side_excess >= pitch_excess)
        {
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
    report.hoof_contact_count = hoof_contact_count_;
    report.ground_reaction_force_n = normal_force_n;
    report.front_hoof_force_n = front_force_n;
    report.rear_hoof_force_n = rear_force_n;
    report.max_hoof_slip_mps = max_slip_mps;
    report.bull_accel_g = std::sqrt(ax * ax + ay * ay + az * az) / kGravityMps2;
    report.rider_pelvis_lean_rad = rider_lean_rad_;
    report.rider_pelvis_lean_vel_radps = rider_lean_vel_radps_;
    report.rider_torso_twist_rad = rider_twist_rad_;
    report.rider_torso_twist_vel_radps = rider_twist_vel_radps_;
    report.rider_pelvis_pitch_rad = rider_pitch_rad_;
    report.rider_pelvis_pitch_vel_radps = rider_pitch_vel_radps_;
    report.rider_free_arm_elevation_rad = rider_free_arm_rad_;
    return report;
}

} // namespace R8::Dynamics
