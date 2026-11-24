#include "Rider/R8RiderController.h"

#include <algorithm>

namespace R8::Rider
{

R8RiderController::R8RiderController(RiderControlParams params)
    : params_(params)
{
}

RiderActuatorCommand R8RiderController::ComputeCommand(
    const Core::RideInputCommand& input,
    double current_lean_rad,
    double current_lean_vel_radps,
    double current_twist_rad,
    double current_twist_vel_radps,
    double current_pitch_rad,
    double current_pitch_vel_radps) const
{
    const Core::RideInputCommand clamped = input.Clamped();

    const double target_lean_rad = static_cast<double>(clamped.pelvis_lateral) * params_.max_target_lean_rad;
    const double target_twist_rad = static_cast<double>(clamped.torso_twist) * params_.max_target_twist_rad;

    const double raw_lean_torque =
        params_.lean_kp_nm_per_rad * (target_lean_rad - current_lean_rad) -
        params_.lean_kd_nm_s_per_rad * current_lean_vel_radps;

    const double raw_twist_torque =
        params_.twist_kp_nm_per_rad * (target_twist_rad - current_twist_rad) -
        params_.twist_kd_nm_s_per_rad * current_twist_vel_radps;

    const double target_pitch_rad = static_cast<double>(clamped.pelvis_fore_aft) * params_.max_target_pitch_rad;
    const double raw_pitch_torque =
        params_.pitch_kp_nm_per_rad * (target_pitch_rad - current_pitch_rad) -
        params_.pitch_kd_nm_s_per_rad * current_pitch_vel_radps;

    RiderActuatorCommand cmd{};
    cmd.pitch_torque_nm = std::clamp(raw_pitch_torque, -params_.max_pitch_torque_nm, params_.max_pitch_torque_nm);
    cmd.lean_torque_nm = std::clamp(raw_lean_torque, -params_.max_lean_torque_nm, params_.max_lean_torque_nm);
    cmd.twist_torque_nm = std::clamp(raw_twist_torque, -params_.max_twist_torque_nm, params_.max_twist_torque_nm);
    cmd.effective_grip_capacity_n = static_cast<double>(clamped.grip_request) * params_.max_grip_capacity_n;
    cmd.extra_seat_damping_nm_s_per_rad = static_cast<double>(clamped.leg_squeeze) * params_.leg_squeeze_damping_bonus;
    return cmd;
}

} // namespace R8::Rider
