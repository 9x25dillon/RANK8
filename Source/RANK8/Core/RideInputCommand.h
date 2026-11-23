#pragma once

#include <algorithm>
#include <cstdint>

namespace R8::Core
{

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
