#pragma once

#include "Core/R8Units.h"

#include <cstdint>

namespace R8::BullAI
{

enum class BullActionKind : std::uint8_t
{
    ChuteHold,
    BuckCycle,
    SpinLeft,
    SpinRight,
    Recovery,
    NoseDive   // lunge forward, then plant the front end and stop with the nose dropping
};

enum class TurnPreference : std::uint8_t
{
    Balanced,
    Left,
    Right
};

/**
 * F0 placeholder tuning parameters in SI units.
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
    // Share of buck phases the bull turns into a nose-dive (0 = never).
    double nose_dive_share{0.35};
    // Braking deceleration the bull aims for when it plants; the policy also
    // caps it by dirt friction and by the speed it actually has to shed.
    double nose_dive_max_brake_decel_mps2{6.0};
    // Forward drive during the lunge, as a share of max_buck_force_n.
    // 0.4 (2026-11-24): leaves expert/ace riders untouched, throws slow riders
    // back on the lunge and riders camping forward over the front on the plant.
    double nose_dive_surge_share{0.4};
    double dirt_friction_coeff{0.75};
    bool calibration_verified{false};
};

struct BullActuatorCommand
{
    BullActionKind action{BullActionKind::ChuteHold};
    Core::ForceN ground_push_force_n{};
    Core::TorqueNm body_torque_nm{};
};

class R8BullPolicy
{
public:
    explicit R8BullPolicy(std::uint64_t bull_seed = 1, BullProfileParams params = {});

    void Reset(std::uint64_t bull_seed, const BullProfileParams& params);

    [[nodiscard]] BullActuatorCommand EvaluateTick(
        std::uint64_t simulation_tick,
        double sim_time_s,
        bool is_grounded,
        double forward_speed_mps = 0.0) const;

    [[nodiscard]] const BullProfileParams& Params() const { return params_; }

private:
    [[nodiscard]] double DeterministicUnit(std::uint64_t salt) const;

    std::uint64_t bull_seed_{1};
    BullProfileParams params_{};
};

} // namespace R8::BullAI
