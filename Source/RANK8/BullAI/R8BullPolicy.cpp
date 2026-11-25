#include "BullAI/R8BullPolicy.h"

#include <algorithm>
#include <cmath>

namespace R8::BullAI
{

namespace
{

inline constexpr double kTwoPi = 6.28318530717958647692;
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kGravity = 9.80665;

[[nodiscard]] std::uint64_t SplitMix64(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

} // namespace

const char* BullActionName(BullActionKind action) noexcept
{
    switch (action)
    {
    case BullActionKind::ChuteHold: return "CHUTE_HOLD";
    case BullActionKind::Release: return "RELEASE";
    case BullActionKind::AcquireFooting: return "ACQUIRE_FOOTING";
    case BullActionKind::BuckCycle: return "BUCK_CYCLE";
    case BullActionKind::Kick: return "KICK";
    case BullActionKind::SpinLeft: return "SPIN_LEFT";
    case BullActionKind::SpinRight: return "SPIN_RIGHT";
    case BullActionKind::Reverse: return "REVERSE";
    case BullActionKind::NoseDive: return "NOSE_DIVE";
    case BullActionKind::Recovery: return "RECOVERY";
    case BullActionKind::WindDown: return "WIND_DOWN";
    }
    return "UNKNOWN";
}

R8BullPolicy::R8BullPolicy(std::uint64_t bull_seed, BullProfileParams params)
{
    Reset(bull_seed, params);
}

void R8BullPolicy::Reset(std::uint64_t bull_seed, const BullProfileParams& params)
{
    bull_seed_ = bull_seed;
    params_ = params;
    state_ = BullActionKind::ChuteHold;
    state_elapsed_s_ = 0.0;
    state_min_dwell_s_ = 0.0;
    state_max_dwell_s_ = 0.0;
    state_amp_ = 1.0;
    state_roll_seed_ = 0.0;
    spin_sign_ = 0.0;
    last_spin_sign_ = 0.0;
    last_sim_time_s_ = 0.0;
    nose_dive_planting_ = false;
    nose_dive_plant_elapsed_s_ = 0.0;
    decision_index_ = 0;
    transitions_count_ = 0;
}

double R8BullPolicy::DeterministicUnit(std::uint64_t salt) const
{
    const std::uint64_t mixed = SplitMix64(bull_seed_ ^ (salt * 0x9E3779B97F4A7C15ULL));
    // Map top 53 bits to [0.0, 1.0).
    return static_cast<double>(mixed >> 11) * (1.0 / 9007199254740992.0);
}

void R8BullPolicy::EnterState(
    BullActionKind next,
    double min_dwell_s,
    double max_dwell_s,
    double amp,
    double roll_seed)
{
    state_ = next;
    state_elapsed_s_ = 0.0;
    state_min_dwell_s_ = min_dwell_s;
    state_max_dwell_s_ = std::max(min_dwell_s, max_dwell_s);
    state_amp_ = amp;
    state_roll_seed_ = roll_seed;
    nose_dive_planting_ = false;
    nose_dive_plant_elapsed_s_ = 0.0;
    ++transitions_count_;
}

void R8BullPolicy::EnterWindDown()
{
    EnterState(BullActionKind::WindDown, 0.50, 10.0, 0.35, 0.0);
    spin_sign_ = 0.0;
}

void R8BullPolicy::DecideNextAction(const BullPolicyContext& ctx)
{
    const std::uint64_t idx = decision_index_++;
    const double phase_roll = DeterministicUnit(idx + 17ULL);
    const double phase_amp = 0.70 + 0.30 * DeterministicUnit(idx + 53ULL);
    const double dwell_jitter = 0.12 * DeterministicUnit(idx + 257ULL);
    // Decision 0 follows the 0.24 s chute Release burst so cumulative phase windows align cleanly (~1.5 s cadence).
    const double base_dwell = (idx == 0) ? 1.12 : 1.36;

    spin_sign_ = 0.0;

    if (phase_roll < 0.45)
    {
        // Separate nose-dive draw preserves seed personalities across non-nose-dive phases.
        const bool want_nose_dive = DeterministicUnit(idx + 131ULL) < params_.nose_dive_share;
        if (want_nose_dive && ctx.is_grounded)
        {
            // NoseDive governs its own lunge -> grounded-plant sub-stages; max_dwell is the safety cap.
            EnterState(BullActionKind::NoseDive, 1.45, 1.80, phase_amp, phase_roll);
            return;
        }

        const bool choose_kick = idx >= 1 && DeterministicUnit(idx + 179ULL) < 0.30;
        if (choose_kick)
        {
            EnterState(BullActionKind::Kick, base_dwell + dwell_jitter, base_dwell + 0.42, phase_amp, phase_roll);
        }
        else
        {
            EnterState(BullActionKind::BuckCycle, base_dwell + dwell_jitter, base_dwell + 0.42, phase_amp, phase_roll);
        }
        return;
    }

    if (phase_roll < 0.85)
    {
        // Entry condition for Reverse: bull spun earlier, and mid-ride window allows clean reversal.
        if (last_spin_sign_ != 0.0 && idx >= 1 && ctx.sim_time_s < 5.8 && DeterministicUnit(idx + 211ULL) < 0.22)
        {
            spin_sign_ = -last_spin_sign_;
            last_spin_sign_ = spin_sign_;
            EnterState(BullActionKind::Reverse, base_dwell + dwell_jitter, base_dwell + 0.42, phase_amp, phase_roll);
            return;
        }

        const double dir_roll = DeterministicUnit(idx + 97ULL);
        const double right_threshold =
            (params_.turn_preference == TurnPreference::Right) ? 0.75 :
            (params_.turn_preference == TurnPreference::Left)  ? 0.25 : 0.50;
        if (dir_roll < right_threshold)
        {
            spin_sign_ = -1.0; // Right turn is negative yaw around +Z in right-handed SI frame.
            last_spin_sign_ = spin_sign_;
            EnterState(BullActionKind::SpinRight, base_dwell + dwell_jitter, base_dwell + 0.42, phase_amp, phase_roll);
        }
        else
        {
            spin_sign_ = 1.0;
            last_spin_sign_ = spin_sign_;
            EnterState(BullActionKind::SpinLeft, base_dwell + dwell_jitter, base_dwell + 0.42, phase_amp, phase_roll);
        }
        return;
    }

    // Recovery entry condition: never take two recoveries back-to-back, and keep
    // driving through the final two seconds toward the horn.
    if (state_ != BullActionKind::Recovery && ctx.sim_time_s < 6.0)
    {
        EnterState(BullActionKind::Recovery, 1.15 + 0.20 * (1.0 - std::clamp(params_.recovery_skill, 0.0, 1.0)), 1.55, phase_amp, phase_roll);
        return;
    }

    EnterState(BullActionKind::BuckCycle, base_dwell + dwell_jitter, base_dwell + 0.42, phase_amp, phase_roll);
}

BullActuatorCommand R8BullPolicy::EvaluateTick(
    std::uint64_t simulation_tick,
    double sim_time_s,
    bool is_grounded,
    double forward_speed_mps)
{
    double dt_s = 1.0 / 120.0;
    if (sim_time_s > last_sim_time_s_ && last_sim_time_s_ > 0.0)
    {
        dt_s = std::clamp(sim_time_s - last_sim_time_s_, 1.0 / 1000.0, 0.1);
    }
    return Step(BullPolicyContext{simulation_tick, sim_time_s, dt_s, is_grounded, forward_speed_mps, 0.0});
}

BullActuatorCommand R8BullPolicy::Step(const BullPolicyContext& ctx)
{
    BullActuatorCommand cmd{};
    if (ctx.simulation_tick == 0)
    {
        state_ = BullActionKind::ChuteHold;
        cmd.action = state_;
        return cmd;
    }

    const double dt_s = std::max(0.0, ctx.dt_s);
    last_sim_time_s_ = ctx.sim_time_s;

    // 1. State transitions with minimum/maximum dwell and grounded exit gates.
    if (state_ == BullActionKind::ChuteHold)
    {
        const double release_amp = 0.78 + 0.22 * DeterministicUnit(7ULL);
        const double release_roll = DeterministicUnit(13ULL);
        EnterState(BullActionKind::Release, 0.24, 0.42, release_amp, release_roll);
    }
    else
    {
        state_elapsed_s_ += dt_s;

        if (state_ == BullActionKind::NoseDive)
        {
            constexpr double kLungeMinS = 0.90;
            constexpr double kLungeMaxS = 1.20;
            constexpr double kPlantMinS = 0.55;
            constexpr double kPlantMaxS = 0.75;

            if (!nose_dive_planting_)
            {
                // Exit lunge into plant only once grounded (with max-dwell safety fallback).
                if (state_elapsed_s_ >= kLungeMinS && (ctx.is_grounded || state_elapsed_s_ >= kLungeMaxS))
                {
                    nose_dive_planting_ = true;
                    nose_dive_plant_elapsed_s_ = 0.0;
                }
            }
            else
            {
                nose_dive_plant_elapsed_s_ += dt_s;
                const bool speed_shed = ctx.is_grounded && ctx.forward_speed_mps <= 0.18;
                if ((nose_dive_plant_elapsed_s_ >= kPlantMinS && speed_shed) ||
                    nose_dive_plant_elapsed_s_ >= kPlantMaxS ||
                    state_elapsed_s_ >= state_max_dwell_s_)
                {
                    EnterState(BullActionKind::AcquireFooting, 0.08, 0.22, state_amp_, state_roll_seed_);
                }
            }
        }
        else if (state_ == BullActionKind::Release)
        {
            if (state_elapsed_s_ >= state_min_dwell_s_ && (ctx.is_grounded || state_elapsed_s_ >= state_max_dwell_s_))
            {
                if (!ctx.is_grounded)
                {
                    EnterState(BullActionKind::AcquireFooting, 0.08, 0.22, state_amp_, state_roll_seed_);
                }
                else
                {
                    DecideNextAction(ctx);
                }
            }
        }
        else if (state_ == BullActionKind::AcquireFooting)
        {
            if (state_elapsed_s_ >= state_min_dwell_s_ && (ctx.is_grounded || state_elapsed_s_ >= state_max_dwell_s_))
            {
                DecideNextAction(ctx);
            }
        }
        else if (state_ != BullActionKind::WindDown)
        {
            const bool min_dwell_met = state_elapsed_s_ >= state_min_dwell_s_;
            const bool max_dwell_exceeded = state_elapsed_s_ >= state_max_dwell_s_;
            if (min_dwell_met && (ctx.is_grounded || max_dwell_exceeded))
            {
                // Brief grounded gather after hard spins/reversals when landing fast; otherwise pick next action.
                if (ctx.forward_speed_mps > 2.2 && state_ != BullActionKind::Recovery)
                {
                    EnterState(BullActionKind::AcquireFooting, 0.08, 0.20, state_amp_, state_roll_seed_);
                }
                else
                {
                    DecideNextAction(ctx);
                }
            }
        }
    }

    cmd.action = state_;

    // 2. Hooves can only generate push/turn reactions while grounded (design doc §16.2).
    if (!ctx.is_grounded)
    {
        return cmd;
    }

    const double phase_rad = kTwoPi * params_.buck_frequency_hz * ctx.sim_time_s;
    const double buck_wave = std::max(0.0, std::sin(phase_rad));
    const double pitch_wave = std::cos(phase_rad);
    const double roll_wave = std::sin(phase_rad * 0.5 + state_roll_seed_ * kTwoPi);

    switch (state_)
    {
    case BullActionKind::ChuteHold:
        return cmd;

    case BullActionKind::WindDown:
    {
        if (ctx.forward_speed_mps > 0.05)
        {
            const double gentle_brake = std::min(
                params_.dirt_friction_coeff * params_.mass_kg * kGravity * 0.35,
                params_.mass_kg * ctx.forward_speed_mps / 0.4);
            cmd.ground_push_force_n.value.x = -gentle_brake;
        }
        return cmd;
    }

    case BullActionKind::AcquireFooting:
    {
        const double gather = 0.20 + 0.15 * std::clamp(params_.recovery_skill, 0.0, 1.0);
        cmd.ground_push_force_n.value.z = params_.max_buck_force_n * gather * 0.25;
        cmd.body_torque_nm.value.x = 0.25 * params_.max_roll_torque_nm * state_amp_ * roll_wave;
        return cmd;
    }

    case BullActionKind::Recovery:
    {
        const double scale = 0.25 + 0.25 * std::clamp(params_.recovery_skill, 0.0, 1.0);
        cmd.ground_push_force_n.value.z = params_.max_buck_force_n * scale * 0.25;
        return cmd;
    }

    case BullActionKind::NoseDive:
    {
        constexpr double kStopTimeS = 0.25;
        constexpr double kPlantDurationS = 0.60;
        if (!nose_dive_planting_)
        {
            // Lunge: sustained forward drive while hopping.
            cmd.ground_push_force_n.value.x = params_.max_buck_force_n * params_.nose_dive_surge_share * state_amp_;
            cmd.ground_push_force_n.value.z = params_.max_buck_force_n * 0.4 * state_amp_ * buck_wave;
        }
        else
        {
            // Plant: brake within friction/deceleration limits and never past standstill,
            // while dropping the front end (+pitch about SI +Y is nose-down).
            const double friction_cap_n = params_.dirt_friction_coeff * params_.mass_kg * kGravity;
            const double decel_cap_n = params_.nose_dive_max_brake_decel_mps2 * params_.mass_kg;
            const double stop_n = params_.mass_kg * std::max(0.0, ctx.forward_speed_mps) / kStopTimeS;
            cmd.ground_push_force_n.value.x = -std::min({friction_cap_n, decel_cap_n, stop_n}) * state_amp_;
            const double plant_progress = std::clamp(nose_dive_plant_elapsed_s_ / kPlantDurationS, 0.0, 1.0);
            cmd.body_torque_nm.value.y = params_.max_pitch_torque_nm * state_amp_ * std::sin(plant_progress * kPi);
        }
        cmd.body_torque_nm.value.x = 0.3 * params_.max_roll_torque_nm * state_amp_ * roll_wave;
        return cmd;
    }

    case BullActionKind::Release:
    case BullActionKind::BuckCycle:
    case BullActionKind::Kick:
    case BullActionKind::SpinLeft:
    case BullActionKind::SpinRight:
    case BullActionKind::Reverse:
    {
        const bool is_kick = (state_ == BullActionKind::Kick);
        const bool is_release = (state_ == BullActionKind::Release);
        const bool is_reverse = (state_ == BullActionKind::Reverse);

        const double vertical_scale = is_kick ? 1.05 : 1.0;
        const double forward_scale = is_release ? 0.26 : (is_kick ? 0.14 : 0.18);
        const double pitch_scale = is_kick ? 1.15 : 1.0;
        const double roll_scale = is_reverse ? 1.10 : 1.0;

        // Direction reversal ramps from brief counter-gather (-0.25 -> +1.0) over 0.22 s
        // so angular momentum reverses over a finite physical interval (§4.7).
        double yaw_factor = spin_sign_;
        if (is_reverse)
        {
            const double ramp = std::clamp(state_elapsed_s_ / 0.22, 0.0, 1.0);
            yaw_factor = spin_sign_ * (-0.25 + 1.25 * ramp);
        }

        const double vertical_force = params_.max_buck_force_n * vertical_scale * state_amp_ * buck_wave;
        const double forward_force = params_.max_buck_force_n * forward_scale * state_amp_ * buck_wave;

        cmd.ground_push_force_n.value.x = std::clamp(forward_force, -params_.max_buck_force_n, params_.max_buck_force_n);
        cmd.ground_push_force_n.value.y = 0.0;
        cmd.ground_push_force_n.value.z = std::clamp(vertical_force, 0.0, params_.max_buck_force_n);

        cmd.body_torque_nm.value.x = std::clamp(
            params_.max_roll_torque_nm * roll_scale * state_amp_ * roll_wave,
            -params_.max_roll_torque_nm,
            params_.max_roll_torque_nm);
        cmd.body_torque_nm.value.y = std::clamp(
            params_.max_pitch_torque_nm * pitch_scale * state_amp_ * pitch_wave,
            -params_.max_pitch_torque_nm,
            params_.max_pitch_torque_nm);
        cmd.body_torque_nm.value.z = std::clamp(
            params_.max_yaw_torque_nm * state_amp_ * yaw_factor,
            -params_.max_yaw_torque_nm,
            params_.max_yaw_torque_nm);
        return cmd;
    }
    }

    return cmd;
}

} // namespace R8::BullAI
