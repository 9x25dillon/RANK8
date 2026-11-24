#pragma once

#include <compare>
#include <cstdint>

namespace R8::Core
{

enum class RideEventType : std::uint8_t
{
    ChuteExit,
    HandRelease,
    FreeHandContact,
    RiderGroundContact,
    Horn,
    Diagnostic
};

enum class RideEventSource : std::uint8_t
{
    Physics,
    Rules,
    Gameplay,
    Diagnostics
};

// Which way a rider left the bull (RiderGroundContact only). Sides follow the
// bull's frame: Left/Right as seen by the rider, Forward = over the head.
enum class RideFallDirection : std::uint8_t
{
    None,
    Left,
    Right,
    Forward,
    Back
};

enum class RuleEffect : std::uint8_t
{
    None,
    Disqualify,
    Qualify,
    Review
};

struct RideEventTime
{
    std::uint64_t tick{};
    // Fraction of one tick in [0, 2^32). This preserves measured sub-tick
    // timing; sub_tick_order remains the deterministic tie breaker.
    std::uint32_t sub_tick_fraction{};

    constexpr auto operator<=>(const RideEventTime&) const = default;
};

struct RideEvent
{
    std::uint64_t event_id{};
    RideEventTime time{};
    std::uint32_t sub_tick_order{};
    RideEventType type{RideEventType::Diagnostic};
    RideEventSource source{RideEventSource::Diagnostics};
    RuleEffect rule_effect{RuleEffect::None};
    std::uint32_t actor_id{};
    float impulse_n_s{};
    float confidence{1.0F};
    RideFallDirection fall_direction{RideFallDirection::None};

    [[nodiscard]] constexpr auto OrderingKey() const
    {
        struct Key
        {
            std::uint64_t tick;
            std::uint32_t fraction;
            std::uint32_t order;
            std::uint64_t id;
            constexpr auto operator<=>(const Key&) const = default;
        };
        return Key{time.tick, time.sub_tick_fraction, sub_tick_order, event_id};
    }
};

[[nodiscard]] constexpr bool EventOccursBefore(const RideEvent& lhs, const RideEvent& rhs)
{
    return lhs.OrderingKey() < rhs.OrderingKey();
}

} // namespace R8::Core
