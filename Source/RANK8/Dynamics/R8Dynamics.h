#pragma once

#include "BullAI/R8BullPolicy.h"
#include "Core/R8Units.h"
#include "Core/RideEvent.h"
#include "Core/RideInputCommand.h"
#include "Core/RideState.h"
#include "Rider/R8RiderController.h"

#include <array>
#include <cstdint>
#include <vector>

namespace R8::Dynamics
{

/**
 * Explicit dirt ground contact profile (R8-009, SI units).
 */
struct DirtContactProfile
{
    double ground_z_m{0.0};
    double bull_standing_height_m{1.35};
    double normal_stiffness_n_per_m{85000.0};
    double normal_damping_n_s_per_m{7500.0};
    double horizontal_friction_coeff{0.75};
};

struct RiderBodyParams
{
    double torso_mass_kg{52.0};
    double torso_com_height_m{0.55};
    double torso_inertia_kg_m2{18.0};
    double twist_inertia_kg_m2{4.5};
    double free_arm_inertia_kg_m2{1.2};
    double fall_angle_rad{1.15};
    // Fore-aft pendulum (tuning assumptions, not measured values).
    double fall_pitch_forward_rad{1.0};     // over the bull's head
    double fall_pitch_back_rad{1.0};        // whipped off the back
    double pitch_vertical_coupling{0.35};   // share of bull vertical accel the torso feels
    double pitch_surge_coupling{1.0};       // bull forward surge tips the torso back
    double pitch_bull_alpha_coupling{0.75}; // bull pitch acceleration rotates the seat under the torso
    double free_hand_slap_elevation_rad{-0.12}; // below this while displaced = free hand slaps bull hide
    std::uint32_t grip_break_debounce_ticks{3};
    std::uint32_t free_hand_contact_debounce_ticks{3};
};

/** Individual hoof-to-dirt contact telemetry (FL=0, FR=1, RL=2, RR=3; R8-016). */
struct HoofContactState
{
    Core::PositionM world_position_m{};
    double penetration_m{};
    double normal_force_n{};
    double slip_speed_mps{};
    bool in_contact{true};
};

struct DynamicsStepReport
{
    bool bull_grounded{true};
    std::uint8_t hoof_contact_count{4};
    std::array<HoofContactState, 4> hooves{};
    double ground_reaction_force_n{};
    double front_hoof_force_n{};
    double rear_hoof_force_n{};
    double max_hoof_slip_mps{};
    double bull_accel_g{};
    double rider_pelvis_lean_rad{};
    double rider_pelvis_lean_vel_radps{};
    double rider_torso_twist_rad{};
    double rider_torso_twist_vel_radps{};
    double rider_pelvis_pitch_rad{};
    double rider_pelvis_pitch_vel_radps{};
    double rider_free_arm_elevation_rad{0.65};
    bool hand_release_by_overload{false};
    std::vector<Core::RideEvent> emitted_events{};
};

/**
 * F0/F1 coupled bull/rider simulator (SI units, fixed dt).
 * Owns bull 6-DOF root + 4-hoof dirt contacts + 2-axis inverted-pendulum rider
 * torso + free-arm counterbalance/contact rule + force-limited rope grip.
 */
class R8DynamicsWorld
{
public:
    R8DynamicsWorld(
        DirtContactProfile dirt = {},
        RiderBodyParams rider_body = {},
        double bull_mass_kg = 750.0);

    void Reset(Core::RideState& state);

    [[nodiscard]] DynamicsStepReport Step(
        Core::RideState& state,
        const BullAI::BullActuatorCommand& bull_cmd,
        const Rider::RiderActuatorCommand& rider_cmd,
        const Core::RideInputCommand& input,
        double dt_s);

    [[nodiscard]] bool IsBullGrounded() const { return bull_grounded_; }
    [[nodiscard]] std::uint8_t HoofContactCount() const { return hoof_contact_count_; }
    [[nodiscard]] double RiderLeanRad() const { return rider_lean_rad_; }
    [[nodiscard]] double RiderLeanVelRadps() const { return rider_lean_vel_radps_; }
    [[nodiscard]] double RiderTwistRad() const { return rider_twist_rad_; }
    [[nodiscard]] double RiderTwistVelRadps() const { return rider_twist_vel_radps_; }
    [[nodiscard]] double RiderPitchRad() const { return rider_pitch_rad_; }
    [[nodiscard]] double RiderPitchVelRadps() const { return rider_pitch_vel_radps_; }
    [[nodiscard]] double RiderFreeArmRad() const { return rider_free_arm_rad_; }
    [[nodiscard]] double RiderFreeArmVelRadps() const { return rider_free_arm_vel_radps_; }
    /** Bull speed along its own heading (m/s); what the bull can feel and brake against. */
    [[nodiscard]] double BullForwardSpeedMps(const Core::RideState& state) const;
    [[nodiscard]] const DirtContactProfile& DirtProfile() const { return dirt_; }
    [[nodiscard]] const RiderBodyParams& RiderBody() const { return rider_body_; }

    /** Allocate a ride-unique monotonic event ID shared across physics and rules events. */
    [[nodiscard]] std::uint64_t AllocateEventId() { return next_event_id_++; }

private:
    Core::RideEvent MakeEvent(
        std::uint64_t tick,
        std::uint32_t sub_tick_order,
        Core::RideEventType type,
        Core::RuleEffect effect,
        float impulse_n_s = 0.0F,
        float confidence = 1.0F);

    DirtContactProfile dirt_{};
    RiderBodyParams rider_body_{};
    double bull_mass_kg_{750.0};
    double bull_inertia_kg_m2_{380.0};

    bool bull_grounded_{true};
    std::uint8_t hoof_contact_count_{4};
    bool ground_contact_emitted_{false};
    bool free_hand_dq_emitted_{false};
    std::uint32_t grip_overload_ticks_{0};
    std::uint32_t free_hand_contact_ticks_{0};
    std::uint64_t next_event_id_{1};

    double bull_roll_rad_{0.0};
    double bull_pitch_rad_{0.0};
    double bull_yaw_rad_{0.0};

    double rider_lean_rad_{0.0};
    double rider_lean_vel_radps_{0.0};
    double rider_twist_rad_{0.0};
    double rider_twist_vel_radps_{0.0};
    double rider_pitch_rad_{0.0};
    double rider_pitch_vel_radps_{0.0};
    double rider_free_arm_rad_{0.65};
    double rider_free_arm_vel_radps_{0.0};
};

} // namespace R8::Dynamics
