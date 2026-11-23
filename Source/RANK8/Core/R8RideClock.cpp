#include "R8RideClock.h"

#include <limits>

namespace R8::Core
{

namespace
{

std::uint32_t BinaryFraction(std::uint64_t numerator, std::uint64_t denominator)
{
    std::uint32_t fraction = 0;
    for (std::uint32_t bit = 0; bit < 32; ++bit)
    {
        numerator *= 2;
        fraction <<= 1;
        if (numerator >= denominator)
        {
            numerator -= denominator;
            fraction |= 1U;
        }
    }
    return fraction;
}

} // namespace

R8RideClock::R8RideClock(RideClockConfig config)
    : config_(config)
{
    if (config_.dt_numerator_s == 0 || config_.dt_denominator_s == 0)
    {
        // UE builds commonly disable exceptions. Fall back to the documented
        // 120 Hz default while keeping the clock usable and deterministic.
        config_.dt_numerator_s = 1;
        config_.dt_denominator_s = 120;
    }

    const std::uint64_t threshold_numerator =
        static_cast<std::uint64_t>(config_.qualification_duration_s) * config_.dt_denominator_s;
    qualification_tick_ =
        (threshold_numerator + config_.dt_numerator_s - 1) / config_.dt_numerator_s;
    const std::uint64_t whole_ticks = threshold_numerator / config_.dt_numerator_s;
    const std::uint64_t remainder = threshold_numerator % config_.dt_numerator_s;
    qualification_time_ = {
        whole_ticks,
        remainder == 0 ? 0U : BinaryFraction(remainder, config_.dt_numerator_s)};
    qualification_is_tick_exact_ = remainder == 0;
}

double R8RideClock::TimeSeconds() const
{
    return TimeSecondsAt(tick_);
}

double R8RideClock::TimeSecondsAt(std::uint64_t tick) const
{
    return static_cast<double>(tick) * static_cast<double>(config_.dt_numerator_s)
        / static_cast<double>(config_.dt_denominator_s);
}

void R8RideClock::Advance(std::uint64_t ticks)
{
    const auto remaining = std::numeric_limits<std::uint64_t>::max() - tick_;
    tick_ += ticks > remaining ? remaining : ticks;
}

void R8RideClock::Reset(std::uint64_t tick)
{
    tick_ = tick;
}

} // namespace R8::Core
