#pragma once

#include "Core/RideInputCommand.h"

namespace R8::Rider
{

/**
 * F0/F1 reduced-order rider actuator limits (SI units).
 * No hidden recovery magnet is permitted; player intent drives bounded PD torques.
 * Any optional assistance comes solely from declared AssistMask flags.
 */
struct RiderControlParams
{
    double max_target_lean_rad{0.55};
    double max_target_twist_rad{0.75};
    double max_target_pitch_rad{0.45};
    // Below the torso's gravity gradient (m*g*h = 52 kg * 9.81 * 0.55 m ~= 281 N*m/rad),
    // so a passive rider topples: staying upright takes active counter-lean.
    // Balance pass 2026-11-24, see Docs/physics/balance.md.
    double lean_kp_nm_per_rad{210.0};
    double lean_kd_nm_s_per_rad{55.0};
    double max_lean_torque_nm{240.0};
    // Fore-aft mirrors lateral: below the gravity gradient, so no free recovery.
    double pitch_kp_nm_per_rad{210.0};
    double pitch_kd_nm_s_per_rad{55.0};
    double max_pitch_torque_nm{240.0};
    double twist_kp_nm_per_rad{140.0};
    double twist_kd_nm_s_per_rad{28.0};
    double max_twist_torque_nm{110.0};
    // Free-arm poise & counterbalance (driven by torso_extension / right stick Y).
    double neutral_free_arm_rad{0.65};
    double free_arm_range_rad{0.65};
    double free_arm_kp_nm_per_rad{36.0};
    double free_arm_kd_nm_s_per_rad{8.0};
    double max_free_arm_torque_nm{48.0};
    double max_grip_capacity_n{1150.0};
    // Squeeze helps (+13 pts expert qualify rate) but cannot win a ride alone.
    double leg_squeeze_damping_bonus{15.0};
    // Spur exposure (scoring v2 rhythm has a physical price). A spur stroke swings the heels
    // off the bull's sides and drives them back: for `spur_exposure_s` the seat is open (no
    // squeeze damping), the heel drive pushes the torso further the way it is already pitching
    // for `spur_drive_s`, and the bull's spin throws the open-seated rider outward. A stroke
    // on the beat (the scoring window around a front-end landing, from the bull's measured
    // rhythm) costs 1x; mid-cycle, while the bull launches and kicks, `spur_offbeat_severity` x.
    // Tuned 2026-12-14 with rank8_score_study, see Docs/rules/scoring.md.
    double spur_exposure_s{0.22};
    double spur_drive_s{0.10};
    double spur_drive_pitch_nm{35.0};
    double spur_spin_coupling_nm_per_radps{16.0};
    double spur_offbeat_severity{3.0};
};

struct RiderActuatorCommand
{
    double lean_torque_nm{};
    double twist_torque_nm{};
    double pitch_torque_nm{};
    double free_arm_torque_nm{};
    double effective_grip_capacity_n{};
    double extra_seat_damping_nm_s_per_rad{};
    std::uint32_t active_assist_mask{};
};

class R8RiderController
{
public:
    explicit R8RiderController(RiderControlParams params = {});

    [[nodiscard]] RiderActuatorCommand ComputeCommand(
        const Core::RideInputCommand& input,
        double current_lean_rad,
        double current_lean_vel_radps,
        double current_twist_rad,
        double current_twist_vel_radps,
        double current_pitch_rad = 0.0,
        double current_pitch_vel_radps = 0.0,
        double current_free_arm_rad = 0.65,
        double current_free_arm_vel_radps = 0.0) const;

    [[nodiscard]] const RiderControlParams& Params() const { return params_; }

private:
    RiderControlParams params_{};
};

} // namespace R8::Rider
