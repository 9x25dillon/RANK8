#include "Rules/R8RulesEvaluator.h"

#include <algorithm>
#include <cstdio>

namespace R8::Rules
{

namespace
{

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

[[nodiscard]] std::string FormatDiagnosis(RideOutcomeReason reason, double time_s,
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

} // namespace

RideEvaluationResult R8RulesEvaluator::Evaluate(
    const Core::R8RideClock& clock,
    const std::vector<Core::RideEvent>& raw_events,
    const RulesetConfig& config)
{
    std::vector<Core::RideEvent> events = raw_events;
    std::sort(events.begin(), events.end(), Core::EventOccursBefore);

    RideEvaluationResult result{};
    result.ruleset_version = config.ruleset_version;
    result.assistance_level = config.assistance_level;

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
        return result;
    }

    result.completed = false;
    result.qualified = false;
    result.reason = RideOutcomeReason::InProgress;
    result.official_tick = clock.Tick();
    result.official_time_s = clock.TimeSeconds();
    result.diagnosis = FormatDiagnosis(result.reason, result.official_time_s);
    return result;
}

} // namespace R8::Rules
