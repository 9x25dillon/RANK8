#pragma once

#include "RideEvent.h"

#include <cstdint>

namespace R8::Core
{

struct RideClockConfig
{
    // Fixed rational step: dt_numerator_s / dt_denominator_s seconds.
    // The default is exactly 1/120 s without floating-point accumulation.
    std::uint32_t dt_numerator_s{1};
    std::uint32_t dt_denominator_s{120};
    std::uint32_t qualification_duration_s{8};
};

class R8RideClock
{
public:
    explicit R8RideClock(RideClockConfig config = {});

    [[nodiscard]] constexpr std::uint64_t Tick() const { return tick_; }
    [[nodiscard]] constexpr std::uint64_t QualificationTick() const { return qualification_tick_; }
    // Exact theoretical threshold in tick + binary sub-tick form. This lets
    // rules distinguish 7.999 s from 8.001 s even at a 120 Hz fixed step.
    [[nodiscard]] constexpr RideEventTime QualificationTime() const { return qualification_time_; }
    [[nodiscard]] constexpr bool QualificationIsTickExact() const { return qualification_is_tick_exact_; }
    [[nodiscard]] constexpr bool HasReachedQualification() const { return tick_ >= qualification_tick_; }
    [[nodiscard]] double TimeSeconds() const;
    [[nodiscard]] double TimeSecondsAt(std::uint64_t tick) const;

    void Advance(std::uint64_t ticks = 1);
    void Reset(std::uint64_t tick = 0);

private:
    RideClockConfig config_{};
    std::uint64_t tick_{};
    std::uint64_t qualification_tick_{};
    RideEventTime qualification_time_{};
    bool qualification_is_tick_exact_{};
};

} // namespace R8::Core
