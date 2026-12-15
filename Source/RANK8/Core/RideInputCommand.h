#pragma once

#include <algorithm>
#include <cstdint>

namespace R8::Core
{

/**
 * Explicit declared rider assistance bitflags (design doc §2.3, §5.1, R8-T009).
 * Assists are never hidden forces: any non-zero mask is recorded on the ride
 * evaluation and segregates assisted runs from unassisted competitive scores.
 */
namespace AssistMask
{
inline constexpr std::uint32_t kNone = 0U;
inline constexpr std::uint32_t kStabilityFocus = 1U << 0;  // Left bumper / Left Shift held
inline constexpr std::uint32_t kBeginnerSupport = 1U << 1; // Beginner skill preset
inline constexpr std::uint32_t kOneStickAssist = 1U << 2;  // Accessibility one-stick mode
inline constexpr std::uint32_t kAutopilot = 1U << 3;       // Watch-a-pro demo: scripted rider drives the input
} // namespace AssistMask

struct RideInputCommand
{
    std::uint64_t simulation_tick{};
    std::uint32_t command_sequence{};
    float pelvis_lateral{};
    float pelvis_fore_aft{};
    float torso_twist{};
    float torso_extension{};
    float leg_squeeze{};
    float grip_request{};
    std::uint32_t assist_mask{};

    [[nodiscard]] constexpr RideInputCommand Clamped() const
    {
        RideInputCommand result = *this;
        result.pelvis_lateral = std::clamp(result.pelvis_lateral, -1.0F, 1.0F);
        result.pelvis_fore_aft = std::clamp(result.pelvis_fore_aft, -1.0F, 1.0F);
        result.torso_twist = std::clamp(result.torso_twist, -1.0F, 1.0F);
        result.torso_extension = std::clamp(result.torso_extension, -1.0F, 1.0F);
        result.leg_squeeze = std::clamp(result.leg_squeeze, 0.0F, 1.0F);
        result.grip_request = std::clamp(result.grip_request, 0.0F, 1.0F);
        return result;
    }
};

} // namespace R8::Core
