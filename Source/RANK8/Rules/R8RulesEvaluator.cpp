#include "Rules/R8RulesEvaluator.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>

namespace R8::Rules
{

namespace
{

[[nodiscard]] double RoundHalfPoint(double value, double lo, double hi)
{
    const double clamped = std::clamp(value, lo, hi);
    return std::round(clamped * 2.0) * 0.5;
}

[[nodiscard]] double ComputeBullPoints(const RideScoreTelemetry& t)
{
    if (t.ticks_observed == 0)
    {
        return 0.0;
    }
    const double n = static_cast<double>(t.ticks_observed);

    // 1. Kick amplitude & repeatability (25% -> up to 12.5 pts)
    const double mean_pitch_rate = t.sum_bull_pitch_rate_radps / n;
    const double kick_norm = std::clamp(
        0.55 * (t.peak_bull_pitch_rate_radps / 3.2) + 0.45 * (mean_pitch_rate / 1.1),
        0.0,
        1.0);

    // 2. Vertical lift / power (20% -> up to 10.0 pts)
    const double mean_clearance = t.sum_bull_clearance_m / n;
    const double lift_norm = std::clamp(
        0.60 * (t.peak_bull_clearance_m / 0.28) + 0.40 * (mean_clearance / 0.06),
        0.0,
        1.0);

    // 3. Body roll, spin & direction changes (20% -> up to 10.0 pts)
    const double mean_spin_roll = t.sum_bull_roll_yaw_activity / n;
    const double reversal_bonus = std::min(0.25, 0.125 * static_cast<double>(t.direction_reversals));
    const double spin_norm = std::clamp(
        0.50 * (t.peak_bull_yaw_rate_radps / 3.8) + 0.50 * (mean_spin_roll / 1.8) + reversal_bonus,
        0.0,
        1.0);

    // 4. Acceleration / difficulty (20% -> up to 10.0 pts)
    const double mean_g = t.sum_bull_accel_g / n;
    const double accel_norm = std::clamp(
        0.55 * (t.peak_bull_accel_g / 2.6) + 0.45 * (mean_g / 0.95),
        0.0,
        1.0);

    // 5. Athletic variety (15% -> up to 7.5 pts)
    const int distinct_actions = std::popcount(t.distinct_bull_action_mask);
    const double variety_norm = std::clamp(static_cast<double>(distinct_actions) / 4.0, 0.0, 1.0);

    // Map onto realistic rodeo bull range [28.0 .. 49.5] (explicitly approximate, §3.2).
    const double weighted =
        0.25 * kick_norm +
        0.20 * lift_norm +
        0.20 * spin_norm +
        0.20 * accel_norm +
        0.15 * variety_norm;

    return RoundHalfPoint(26.0 + 23.5 * weighted, 0.0, 49.5);
}

[[nodiscard]] double ComputeRiderPoints(const RideScoreTelemetry& t)
{
    if (t.ticks_observed == 0)
    {
        return 0.0;
    }
    const double n = static_cast<double>(t.ticks_observed);

    // 1. Balance & centered response (40%): lower RMS excursion scores higher.
    const double rms_excursion = std::sqrt(t.sum_sq_normalized_excursion / n);
    const double balance_norm = std::clamp(1.0 - 0.85 * rms_excursion, 0.0, 1.0);

    // 2. Controlled recovery under high acceleration (25%): surviving real excursions cleanly.
    const double recovery_norm = std::clamp(0.45 + 0.65 * std::min(0.95, t.peak_recovered_excursion), 0.0, 1.0);

    // 3. Movement timing & motion matching (20%): proportion of ticks counter-steering cleanly.
    const double timing_norm = std::clamp(t.sum_counter_alignment / n, 0.0, 1.0);

    // 4. Free-arm poise & grip composure (15%).
    const double poise_norm = std::clamp(
        0.70 * (t.sum_free_arm_poise / n) + 0.30 * std::clamp(t.min_grip_headroom_ratio, 0.0, 1.0),
        0.0,
        1.0);

    const double weighted =
        0.40 * balance_norm +
        0.25 * recovery_norm +
        0.20 * timing_norm +
        0.15 * poise_norm;

    return RoundHalfPoint(27.0 + 22.5 * weighted, 0.0, 49.5);
}

[[nodiscard]] bool IsDisqualifyingEvent(const Core::RideEvent& ev, const RulesetConfig& config)
{
    if (ev.rule_effect == Core::RuleEffect::Disqualify)
    {
        return true;
    }

    switch (ev.type)
    {
    case Core::RideEventType::HandRelease:
    case Core::RideEventType::RiderGroundContact:
        return true;
    case Core::RideEventType::FreeHandContact:
        return ev.confidence >= config.min_free_hand_confidence;
    default:
        return false;
    }
}

[[nodiscard]] RideOutcomeReason ReasonFromDisqualifyingEvent(Core::RideEventType type)
{
    switch (type)
    {
    case Core::RideEventType::HandRelease:
        return RideOutcomeReason::HandReleaseBeforeHorn;
    case Core::RideEventType::FreeHandContact:
        return RideOutcomeReason::FreeHandDisqualification;
    case Core::RideEventType::RiderGroundContact:
        return RideOutcomeReason::RiderGroundContactBeforeHorn;
    default:
        return RideOutcomeReason::HandReleaseBeforeHorn;
    }
}

[[nodiscard]] std::string FormatDiagnosis(
    RideOutcomeReason reason,
    double time_s,
    Core::RideFallDirection fall = Core::RideFallDirection::None)
{
    char buffer[192];
    switch (reason)
    {
    case RideOutcomeReason::QualifiedEightSeconds:
        std::snprintf(buffer, sizeof(buffer), "Qualified ride: completed %.3f s without disqualifying events.", time_s);
        return buffer;
    case RideOutcomeReason::HandReleaseBeforeHorn:
        std::snprintf(buffer, sizeof(buffer), "Riding-hand attachment lost at %.3f s before the eight-second horn.", time_s);
        return buffer;
    case RideOutcomeReason::FreeHandDisqualification:
        std::snprintf(buffer, sizeof(buffer), "Confirmed free-hand contact at %.3f s — ride disqualified.", time_s);
        return buffer;
    case RideOutcomeReason::RiderGroundContactBeforeHorn:
        switch (fall)
        {
        case Core::RideFallDirection::Forward:
            std::snprintf(buffer, sizeof(buffer), "Thrown forward over the bull's head at %.3f s — buck-off recorded.", time_s);
            return buffer;
        case Core::RideFallDirection::Back:
            std::snprintf(buffer, sizeof(buffer), "Thrown off the back at %.3f s — buck-off recorded.", time_s);
            return buffer;
        case Core::RideFallDirection::Left:
            std::snprintf(buffer, sizeof(buffer), "Fell off the left side at %.3f s — buck-off recorded.", time_s);
            return buffer;
        case Core::RideFallDirection::Right:
            std::snprintf(buffer, sizeof(buffer), "Fell off the right side at %.3f s — buck-off recorded.", time_s);
            return buffer;
        case Core::RideFallDirection::None:
        default:
            std::snprintf(buffer, sizeof(buffer), "Rider ground contact detected at %.3f s — buck-off recorded.", time_s);
            return buffer;
        }
    case RideOutcomeReason::InProgress:
    default:
        return "Ride in progress.";
    }
}

void PopulateScores(RideEvaluationResult& result, const RideScoreTelemetry& telemetry)
{
    result.bull_points = ComputeBullPoints(telemetry);
    if (result.completed && result.qualified)
    {
        result.has_rider_score = true;
        result.rider_points = ComputeRiderPoints(telemetry);
        result.total_points = result.bull_points + result.rider_points;
    }
    else
    {
        result.has_rider_score = false;
        result.rider_points = 0.0;
        result.total_points = 0.0;
    }
}

} // namespace

RideEvaluationResult R8RulesEvaluator::Evaluate(
    const Core::R8RideClock& clock,
    const std::vector<Core::RideEvent>& raw_events,
    const RulesetConfig& config,
    const RideScoreTelemetry& telemetry)
{
    std::vector<Core::RideEvent> events = raw_events;
    std::sort(events.begin(), events.end(), Core::EventOccursBefore);

    RideEvaluationResult result{};
    result.ruleset_version = config.ruleset_version;
    result.assistance_level = config.assistance_level;
    result.is_unassisted_competitive = (config.assistance_level == 0U);
    result.scoring_is_approximate = true;

    const std::uint64_t qual_tick = clock.QualificationTick();

    for (const Core::RideEvent& ev : events)
    {
        // Events occurring at or after the qualification tick cannot disqualify
        // a ride that already survived to the horn (R8-T003).
        if (ev.time.tick < qual_tick && IsDisqualifyingEvent(ev, config))
        {
            result.completed = true;
            result.qualified = false;
            result.reason = ReasonFromDisqualifyingEvent(ev.type);
            result.official_tick = ev.time.tick;
            result.official_time_s = clock.TimeSecondsAt(ev.time.tick);
            result.evidence_event_ids.push_back(ev.event_id);
            result.fall_direction = ev.fall_direction;
            result.diagnosis = FormatDiagnosis(result.reason, result.official_time_s, ev.fall_direction);
            PopulateScores(result, telemetry);
            return result;
        }

        if (ev.type == Core::RideEventType::Horn && ev.time.tick >= qual_tick)
        {
            result.completed = true;
            result.qualified = true;
            result.reason = RideOutcomeReason::QualifiedEightSeconds;
            result.official_tick = qual_tick;
            result.official_time_s = clock.TimeSecondsAt(qual_tick);
            result.evidence_event_ids.push_back(ev.event_id);
            result.diagnosis = FormatDiagnosis(result.reason, result.official_time_s);
            PopulateScores(result, telemetry);
            return result;
        }
    }

    if (clock.HasReachedQualification())
    {
        result.completed = true;
        result.qualified = true;
        result.reason = RideOutcomeReason::QualifiedEightSeconds;
        result.official_tick = qual_tick;
        result.official_time_s = clock.TimeSecondsAt(qual_tick);
        result.diagnosis = FormatDiagnosis(result.reason, result.official_time_s);
        PopulateScores(result, telemetry);
        return result;
    }

    result.completed = false;
    result.qualified = false;
    result.reason = RideOutcomeReason::InProgress;
    result.official_tick = clock.Tick();
    result.official_time_s = clock.TimeSeconds();
    result.diagnosis = FormatDiagnosis(result.reason, result.official_time_s);
    PopulateScores(result, telemetry);
    return result;
}

} // namespace R8::Rules
