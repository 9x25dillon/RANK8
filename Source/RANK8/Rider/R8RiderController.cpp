#include "Rider/R8RiderController.h"

#include <algorithm>
#include <cmath>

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
    double current_pitch_vel_radps,
    double current_free_arm_rad,
    double current_free_arm_vel_radps) const
{
    Core::RideInputCommand clamped = input.Clamped();
    const std::uint32_t assists = clamped.assist_mask;

    // Accessibility One-Stick Assist (declared in AssistMask): coordinates torso twist
    // and raised free-arm poise from the pelvis stick when the right stick is neutral.
    if ((assists & Core::AssistMask::kOneStickAssist) != 0U)
    {
        if (std::abs(clamped.torso_twist) < 0.05F)
        {
            clamped.torso_twist = std::clamp(-0.65F * clamped.pelvis_lateral, -1.0F, 1.0F);
        }
        if (std::abs(clamped.torso_extension) < 0.05F)
        {
            const float excursion = static_cast<float>(std::hypot(current_lean_rad, current_pitch_rad));
            clamped.torso_extension = std::clamp(0.45F * excursion, 0.0F, 0.85F);
        }
    }

    const double target_lean_rad = static_cast<double>(clamped.pelvis_lateral) * params_.max_target_lean_rad;
    const double target_twist_rad = static_cast<double>(clamped.torso_twist) * params_.max_target_twist_rad;
    const double target_pitch_rad = static_cast<double>(clamped.pelvis_fore_aft) * params_.max_target_pitch_rad;
    // torso_extension in [-1, 1]: 0 holds neutral raised riding poise (~0.65 rad),
    // +1 lifts arm overhead (~1.30 rad) for extra counterbalance, -1 drops arm (~0.0 .. -0.25 rad) risking bull contact.
    const double target_free_arm_rad =
        params_.neutral_free_arm_rad + static_cast<double>(clamped.torso_extension) * (params_.free_arm_range_rad + 0.25);

    double lean_kp = params_.lean_kp_nm_per_rad;
    double pitch_kp = params_.pitch_kp_nm_per_rad;
    double extra_damping = static_cast<double>(clamped.leg_squeeze) * params_.leg_squeeze_damping_bonus;
    double grip_bonus_n = 0.0;

    // Declared Beginner Support: explicit bounded posture stiffness + damping boost.
    if ((assists & Core::AssistMask::kBeginnerSupport) != 0U)
    {
        lean_kp += 55.0;
        pitch_kp += 55.0;
        extra_damping += 14.0;
        grip_bonus_n += 220.0;
    }

    // Declared Stability Focus (Left Bumper / Left Shift): temporary extra damping & grip headroom.
    if ((assists & Core::AssistMask::kStabilityFocus) != 0U)
    {
        extra_damping += 18.0;
        grip_bonus_n += 180.0;
    }

    const double raw_lean_torque =
        lean_kp * (target_lean_rad - current_lean_rad) -
        params_.lean_kd_nm_s_per_rad * current_lean_vel_radps;

    const double raw_twist_torque =
        params_.twist_kp_nm_per_rad * (target_twist_rad - current_twist_rad) -
        params_.twist_kd_nm_s_per_rad * current_twist_vel_radps;

    const double raw_pitch_torque =
        pitch_kp * (target_pitch_rad - current_pitch_rad) -
        params_.pitch_kd_nm_s_per_rad * current_pitch_vel_radps;

    const double raw_free_arm_torque =
        params_.free_arm_kp_nm_per_rad * (target_free_arm_rad - current_free_arm_rad) -
        params_.free_arm_kd_nm_s_per_rad * current_free_arm_vel_radps;

    RiderActuatorCommand cmd{};
    cmd.lean_torque_nm = std::clamp(raw_lean_torque, -params_.max_lean_torque_nm, params_.max_lean_torque_nm);
    cmd.twist_torque_nm = std::clamp(raw_twist_torque, -params_.max_twist_torque_nm, params_.max_twist_torque_nm);
    cmd.pitch_torque_nm = std::clamp(raw_pitch_torque, -params_.max_pitch_torque_nm, params_.max_pitch_torque_nm);
    cmd.free_arm_torque_nm = std::clamp(raw_free_arm_torque, -params_.max_free_arm_torque_nm, params_.max_free_arm_torque_nm);
    cmd.effective_grip_capacity_n =
        static_cast<double>(clamped.grip_request) * (params_.max_grip_capacity_n + grip_bonus_n);
    cmd.extra_seat_damping_nm_s_per_rad = extra_damping;
    cmd.active_assist_mask = assists;
    return cmd;
}

} // namespace R8::Rider
