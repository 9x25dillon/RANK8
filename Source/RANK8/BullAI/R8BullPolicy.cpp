#include "BullAI/R8BullPolicy.h"

#include <algorithm>
#include <cmath>

namespace R8::BullAI
{

namespace
{

inline constexpr double kTwoPi = 6.28318530717958647692;

[[nodiscard]] std::uint64_t SplitMix64(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

} // namespace

R8BullPolicy::R8BullPolicy(std::uint64_t bull_seed, BullProfileParams params)
    : bull_seed_(bull_seed), params_(params)
{
}

void R8BullPolicy::Reset(std::uint64_t bull_seed, const BullProfileParams& params)
{
    bull_seed_ = bull_seed;
    params_ = params;
}

double R8BullPolicy::DeterministicUnit(std::uint64_t salt) const
{
    const std::uint64_t mixed = SplitMix64(bull_seed_ ^ (salt * 0x9E3779B97F4A7C15ULL));
    // Map top 53 bits to [0.0, 1.0).
    return static_cast<double>(mixed >> 11) * (1.0 / 9007199254740992.0);
}

BullActuatorCommand R8BullPolicy::EvaluateTick(
    std::uint64_t simulation_tick,
    double sim_time_s,
    bool is_grounded,
    double forward_speed_mps) const
{
    BullActuatorCommand cmd{};
    if (simulation_tick == 0)
    {
        cmd.action = BullActionKind::ChuteHold;
        return cmd;
    }

    // Divide the 8-second ride into ~1.5 s deterministic behavioral phases.
    const std::uint64_t phase_index = static_cast<std::uint64_t>(sim_time_s / 1.5);
    const double phase_roll = DeterministicUnit(phase_index + 17ULL);
    const double phase_amp = 0.70 + 0.30 * DeterministicUnit(phase_index + 53ULL);

    double spin_sign = 0.0;
    if (phase_roll < 0.45)
    {
        // Separate draw so adding nose-dives leaves every other phase untouched.
        const bool nose_dive = DeterministicUnit(phase_index + 131ULL) < params_.nose_dive_share;
        cmd.action = nose_dive ? BullActionKind::NoseDive : BullActionKind::BuckCycle;
    }
    else if (phase_roll < 0.85)
    {
        const double dir_roll = DeterministicUnit(phase_index + 97ULL);
        const double right_threshold =
            (params_.turn_preference == TurnPreference::Right) ? 0.75 :
            (params_.turn_preference == TurnPreference::Left)  ? 0.25 : 0.50;
        if (dir_roll < right_threshold)
        {
            cmd.action = BullActionKind::SpinRight;
            spin_sign = -1.0; // Right turn is negative yaw around +Z in right-handed SI frame.
        }
        else
        {
            cmd.action = BullActionKind::SpinLeft;
            spin_sign = 1.0;
        }
    }
    else
    {
        cmd.action = BullActionKind::Recovery;
    }

    // Hooves can only generate push/turn reactions while grounded (R8 section 16.2).
    if (!is_grounded)
    {
        return cmd;
    }

    const double phase_rad = kTwoPi * params_.buck_frequency_hz * sim_time_s;
    const double buck_wave = std::max(0.0, std::sin(phase_rad));
    const double pitch_wave = std::cos(phase_rad);
    const double roll_wave = std::sin(phase_rad * 0.5 + phase_roll * kTwoPi);

    if (cmd.action == BullActionKind::Recovery)
    {
        const double scale = 0.25 + 0.25 * std::clamp(params_.recovery_skill, 0.0, 1.0);
        cmd.ground_push_force_n.value.z = params_.max_buck_force_n * scale * 0.25;
        return cmd;
    }

    if (cmd.action == BullActionKind::NoseDive)
    {
        // One 1.5 s phase: lunge forward, then plant the front end and stop.
        // Finishing with the plant (instead of being cut off mid-lunge by the
        // next phase) keeps the stop part of the action, under its limits.
        constexpr double kGravity = 9.80665;
        constexpr double kPhaseS = 1.5;
        constexpr double kLungeS = 0.9;
        constexpr double kStopTimeS = 0.25; // shed the forward speed over about a quarter second
        const double t_in_phase = sim_time_s - static_cast<double>(phase_index) * kPhaseS;
        if (t_in_phase < kLungeS)
        {
            // Lunge: sustained forward drive while the bull keeps hopping.
            cmd.ground_push_force_n.value.x = params_.max_buck_force_n * params_.nose_dive_surge_share * phase_amp;
            cmd.ground_push_force_n.value.z = params_.max_buck_force_n * 0.4 * phase_amp * buck_wave;
        }
        else
        {
            // Plant: brake no harder than friction allows and never past a standstill,
            // while the front end drops (+pitch about SI +Y is nose-down).
            const double friction_cap_n = params_.dirt_friction_coeff * params_.mass_kg * kGravity;
            const double decel_cap_n = params_.nose_dive_max_brake_decel_mps2 * params_.mass_kg;
            const double stop_n = params_.mass_kg * std::max(0.0, forward_speed_mps) / kStopTimeS;
            cmd.ground_push_force_n.value.x = -std::min({friction_cap_n, decel_cap_n, stop_n}) * phase_amp;
            const double plant_progress = std::clamp((t_in_phase - kLungeS) / (kPhaseS - kLungeS), 0.0, 1.0);
            cmd.body_torque_nm.value.y = params_.max_pitch_torque_nm * phase_amp * std::sin(plant_progress * kTwoPi * 0.5);
        }
        cmd.body_torque_nm.value.x = 0.3 * params_.max_roll_torque_nm * phase_amp * roll_wave;
        return cmd;
    }

    const double vertical_force = params_.max_buck_force_n * phase_amp * buck_wave;
    const double forward_force = params_.max_buck_force_n * 0.18 * phase_amp * buck_wave;

    cmd.ground_push_force_n.value.x = std::clamp(forward_force, -params_.max_buck_force_n, params_.max_buck_force_n);
    cmd.ground_push_force_n.value.y = 0.0;
    cmd.ground_push_force_n.value.z = std::clamp(vertical_force, 0.0, params_.max_buck_force_n);

    cmd.body_torque_nm.value.x = std::clamp(
        params_.max_roll_torque_nm * phase_amp * roll_wave,
        -params_.max_roll_torque_nm,
        params_.max_roll_torque_nm);
    cmd.body_torque_nm.value.y = std::clamp(
        params_.max_pitch_torque_nm * phase_amp * pitch_wave,
        -params_.max_pitch_torque_nm,
        params_.max_pitch_torque_nm);
    cmd.body_torque_nm.value.z = std::clamp(
        params_.max_yaw_torque_nm * phase_amp * spin_sign,
        -params_.max_yaw_torque_nm,
        params_.max_yaw_torque_nm);

    return cmd;
}

} // namespace R8::BullAI
