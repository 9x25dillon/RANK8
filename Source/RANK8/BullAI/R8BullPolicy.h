#pragma once

#include "Core/R8Units.h"

#include <cstdint>

namespace R8::BullAI
{

/**
 * Policy states for the F0/F1 hierarchical bull behavior FSM (design doc §6.2).
 *
 * IN_CHUTE (ChuteHold) -> RELEASE -> ACQUIRE_FOOTING -> BUCK_CYCLE <-> DECIDE_ACTION
 *   DECIDE_ACTION -> BuckCycle | Kick | SpinLeft | SpinRight | Reverse | NoseDive | Recovery
 *   Post-ride -> WindDown
 */
enum class BullActionKind : std::uint8_t
{
    ChuteHold = 0,
    Release,
    AcquireFooting,
    BuckCycle,
    Kick,
    SpinLeft,
    SpinRight,
    Reverse,
    NoseDive,  // lunge forward, then plant the front end when grounded and brake
    Recovery,
    WindDown
};

[[nodiscard]] const char* BullActionName(BullActionKind action) noexcept;

enum class TurnPreference : std::uint8_t
{
    Balanced,
    Left,
    Right
};

/**
 * F0/F1 tuning parameters in SI units.
 * Marked unverified until calibrated against reference profiles.
 */
struct BullProfileParams
{
    double mass_kg{750.0};
    double max_buck_force_n{14000.0};
    double max_pitch_torque_nm{2600.0};
    double max_roll_torque_nm{1800.0};
    double max_yaw_torque_nm{2200.0};
    double buck_frequency_hz{1.45};
    double recovery_skill{0.5};
    TurnPreference turn_preference{TurnPreference::Right};
    // Share of buck/kick decisions the bull turns into a nose-dive (0 = never).
    double nose_dive_share{0.35};
    // Braking deceleration the bull aims for when it plants; also capped by
    // dirt friction and by the forward speed it actually has to shed.
    double nose_dive_max_brake_decel_mps2{6.0};
    // Forward drive during the lunge, as a share of max_buck_force_n.
    // Calibrated at 0.33 alongside strict mu*N dirt drag so expert/ace stay >=95% while plants punish forward-campers.
    double nose_dive_surge_share{0.33};
    double dirt_friction_coeff{0.75};
    bool calibration_verified{false};
};

struct BullPolicyContext
{
    std::uint64_t simulation_tick{};
    double sim_time_s{};
    double dt_s{1.0 / 120.0};
    bool is_grounded{true};
    double forward_speed_mps{};
    double yaw_rate_radps{};
};

struct BullActuatorCommand
{
    BullActionKind action{BullActionKind::ChuteHold};
    Core::ForceN ground_push_force_n{};
    Core::TorqueNm body_torque_nm{};
};

/**
 * Stateful bull action-selection policy with minimum/maximum dwell times and
 * grounded entry/exit conditions (design doc §6.2). Replaces fixed 1.5 s phase
 * chopping so actions finish on valid ground contact instead of cutting off
 * mid-air or mid-lunge.
 */
class R8BullPolicy
{
public:
    explicit R8BullPolicy(std::uint64_t bull_seed = 1, BullProfileParams params = {});

    void Reset(std::uint64_t bull_seed, const BullProfileParams& params);

    /** Advance the policy FSM one simulation step and compute bounded actuator intents. */
    [[nodiscard]] BullActuatorCommand Step(const BullPolicyContext& ctx);

    /** Convenience wrapper matching the earlier tick signature; advances internal FSM state. */
    [[nodiscard]] BullActuatorCommand EvaluateTick(
        std::uint64_t simulation_tick,
        double sim_time_s,
        bool is_grounded,
        double forward_speed_mps = 0.0);

    /** Transition into post-ride wind-down once the horn or buck-off ends the scored attempt. */
    void EnterWindDown();

    [[nodiscard]] const BullProfileParams& Params() const { return params_; }
    [[nodiscard]] BullActionKind CurrentAction() const { return state_; }
    [[nodiscard]] double StateElapsedSeconds() const { return state_elapsed_s_; }
    [[nodiscard]] std::uint32_t TransitionsCount() const { return transitions_count_; }
    [[nodiscard]] bool IsNoseDivePlanting() const { return state_ == BullActionKind::NoseDive && nose_dive_planting_; }

private:
    void EnterState(BullActionKind next, double min_dwell_s, double max_dwell_s, double amp, double roll_seed);
    void DecideNextAction(const BullPolicyContext& ctx);
    [[nodiscard]] double DeterministicUnit(std::uint64_t salt) const;

    std::uint64_t bull_seed_{1};
    BullProfileParams params_{};

    BullActionKind state_{BullActionKind::ChuteHold};
    double state_elapsed_s_{0.0};
    double state_min_dwell_s_{0.0};
    double state_max_dwell_s_{0.0};
    double state_amp_{1.0};
    double state_roll_seed_{0.0};
    double spin_sign_{0.0};
    double last_spin_sign_{0.0};
    double last_sim_time_s_{0.0};
    bool nose_dive_planting_{false};
    double nose_dive_plant_elapsed_s_{0.0};
    std::uint64_t decision_index_{0};
    std::uint32_t transitions_count_{0};
};

} // namespace R8::BullAI
