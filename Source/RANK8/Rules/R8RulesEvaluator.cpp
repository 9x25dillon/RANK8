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

// RANK8_STANDARD scoring v2 — explicitly approximate simulation scoring
// (design §3.2), calibrated with Tools/score_study; see Docs/rules/scoring.md.

[[nodiscard]] double ComputeBullPoints(const RideScoreTelemetry& t, ScoreBreakdown& card)
{
    if (t.ticks_observed == 0)
    {
        return 0.0;
    }
    const double n = static_cast<double>(t.ticks_observed);

    // 1. Kick: front-end drop and hind-end snap (pitch rate).
    const double mean_pitch_rate = t.sum_bull_pitch_rate_radps / n;
    const double kick_norm = std::clamp(
        0.55 * (t.peak_bull_pitch_rate_radps / 3.2) + 0.45 * (mean_pitch_rate / 1.1),
        0.0,
        1.0);

    // 2. Lift: how high and how often the bull leaves the ground.
    const double mean_clearance = t.sum_bull_clearance_m / n;
    const double lift_norm = std::clamp(
        0.60 * (t.peak_bull_clearance_m / 0.28) + 0.40 * (mean_clearance / 0.06),
        0.0,
        1.0);

    // 3. Spin, roll and direction changes.
    const double mean_spin_roll = t.sum_bull_roll_yaw_activity / n;
    const double reversal_bonus = std::min(0.25, 0.125 * static_cast<double>(t.direction_reversals));
    const double spin_norm = std::clamp(
        0.50 * (t.peak_bull_yaw_rate_radps / 3.8) + 0.50 * (mean_spin_roll / 1.8) + reversal_bonus,
        0.0,
        1.0);

    // 4. Power: body acceleration.
    const double mean_g = t.sum_bull_accel_g / n;
    const double accel_norm = std::clamp(
        0.55 * (t.peak_bull_accel_g / 2.6) + 0.45 * (mean_g / 0.95),
        0.0,
        1.0);

    // 5. Variety: distinct bucking actions; six are needed for full marks (v1's four saturated every bull).
    const int distinct_actions = std::popcount(t.distinct_bull_action_mask);
    const double variety_norm = std::clamp(static_cast<double>(distinct_actions) / 6.0, 0.0, 1.0);

    const double weighted =
        0.30 * kick_norm +
        0.20 * lift_norm +
        0.20 * spin_norm +
        0.20 * accel_norm +
        0.10 * variety_norm;
    card.kick = kick_norm;
    card.lift = lift_norm;
    card.spin = spin_norm;
    card.power = accel_norm;
    card.variety = variety_norm;
    card.bull_weighted = weighted;

    // Measured weighted range ~0.33 (Schoolmaster) .. ~0.62 (best Tombstone outs) -> 32 .. 48.
    return RoundHalfPoint(32.0 + (weighted - 0.33) * (16.0 / 0.29), 0.0, 50.0);
}

[[nodiscard]] double ComputeRiderPoints(const RideScoreTelemetry& t, ScoreBreakdown& card)
{
    if (t.ticks_observed == 0)
    {
        return 0.0;
    }
    const double n = static_cast<double>(t.ticks_observed);

    // 1. Control (40%): staying centred. RMS of normalized excursion, steeper than v1.
    const double rms_excursion = std::sqrt(t.sum_sq_normalized_excursion / n);
    const double control_norm = std::clamp(1.0 - 2.2 * rms_excursion, 0.0, 1.0);

    // 2. Composure (20%): time spent near a fall limit costs marks; clean saves earn a little back.
    const double edge_fraction = static_cast<double>(t.ticks_near_limit) / n;
    const double composure_norm = std::clamp(
        1.0 - 5.0 * edge_fraction + 0.05 * static_cast<double>(std::min<std::uint32_t>(t.saves, 3)),
        0.0,
        1.0);

    // 3. Rhythm (25%): spurring in time with the front feet landing.
    //    Coverage: one on-time stroke every other landing earns full coverage.
    //    Accuracy: off-beat strokes dilute it.
    const double touchdowns = static_cast<double>(std::max<std::uint32_t>(t.front_touchdowns, 1));
    const double coverage = std::clamp(static_cast<double>(t.spurs_on_time) / (0.5 * touchdowns), 0.0, 1.0);
    const double accuracy = t.spurs_total > 0
        ? static_cast<double>(t.spurs_on_time) / static_cast<double>(t.spurs_total)
        : 0.0;
    const double rhythm_norm = std::clamp(coverage * (0.4 + 0.6 * accuracy), 0.0, 1.0);

    // 4. Poise (15%): free arm up and away, grip not at its limit.
    const double poise_norm = std::clamp(
        0.70 * (t.sum_free_arm_poise / n) + 0.30 * std::clamp(t.min_grip_headroom_ratio, 0.0, 1.0),
        0.0,
        1.0);

    const double weighted =
        0.40 * control_norm +
        0.20 * composure_norm +
        0.25 * rhythm_norm +
        0.15 * poise_norm;
    card.control = control_norm;
    card.composure = composure_norm;
    card.rhythm = rhythm_norm;
    card.poise = poise_norm;
    card.rider_weighted = weighted;
    card.edge_fraction = edge_fraction;
    card.spurs_on_time = t.spurs_on_time;
    card.spurs_total = t.spurs_total;
    card.front_touchdowns = t.front_touchdowns;
    card.saves = t.saves;
    card.last_spur_s = t.last_spur_s;
    card.last_spur_off_beat = t.last_spur_off_beat;
    card.grip_overloaded = t.grip_overloaded;

    return RoundHalfPoint(30.0 + 18.0 * weighted, 0.0, 50.0);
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
    result.bull_points = ComputeBullPoints(telemetry, result.breakdown);
    const double uncapped_rider = ComputeRiderPoints(telemetry, result.breakdown);
    // A rider can only look as good as the bull lets him (cap relative to the bull mark).
    const double rider_points = std::min(uncapped_rider,
        RoundHalfPoint(result.bull_points + ScoringV2::kRiderCapOverBull, 0.0, 50.0));
    result.breakdown.rider_capped_by_bull = rider_points < uncapped_rider;
    result.breakdown.projected_rider_points = telemetry.ticks_observed > 0 ? rider_points : 0.0;
    if (result.completed && result.qualified)
    {
        result.has_rider_score = true;
        result.rider_points = rider_points;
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

std::string R8RulesEvaluator::CoachingTip(const RideEvaluationResult& r)
{
    const ScoreBreakdown& c = r.breakdown;
    char buffer[240];
    if (!r.completed)
    {
        return {};
    }
    if (!r.qualified)
    {
        switch (r.reason)
        {
        case RideOutcomeReason::HandReleaseBeforeHorn:
            if (!c.grip_overloaded)
            {
                return "Keep holding grip (RT / F / RMB) for the whole ride: the rope only holds while you squeeze it.";
            }
            break;
        case RideOutcomeReason::FreeHandDisqualification:
            return "Keep the free arm up and away: touching the bull or yourself with it disqualifies the ride.";
        default:
            break;
        }
        // Thrown or pulled loose right after a spur stroke: name the cause.
        if (c.last_spur_s >= 0.0 && r.official_time_s - c.last_spur_s <= 0.5)
        {
            std::snprintf(buffer, sizeof(buffer), c.last_spur_off_beat
                    ? "Thrown %.2f s after spurring mid-cycle: the seat opens while you spur, so only spur as the front feet land."
                    : "Thrown %.2f s after a spur: even on the beat the seat opens for a moment; spur less when you're already off-centre.",
                r.official_time_s - c.last_spur_s);
            return buffer;
        }
        if (r.reason == RideOutcomeReason::HandReleaseBeforeHorn && c.grip_overloaded)
        {
            return "Rope grip overloaded: heavy off-centre lean or back pitch tore the rope free — stay over your hand on big landings.";
        }
        if (c.edge_fraction >= 0.10)
        {
            std::snprintf(buffer, sizeof(buffer),
                "You spent %.0f%% of the ride past 60%% of a fall limit: counter earlier, before the bull's move peaks.",
                100.0 * c.edge_fraction);
            return buffer;
        }
        switch (r.fall_direction)
        {
        case Core::RideFallDirection::Forward:
            return "Thrown forward: sit back (S / stick down) as the front end drops; riding over the rope invites a nose-dive.";
        case Core::RideFallDirection::Back:
            return "Thrown back: lean forward (W / stick up) as the bull lunges out of the dive.";
        case Core::RideFallDirection::Left:
            return "Fell left: push your hips right (D / stick right) as soon as the lean starts; don't wait for the spin to finish.";
        case Core::RideFallDirection::Right:
            return "Fell right: push your hips left (A / stick left) as soon as the lean starts; don't wait for the spin to finish.";
        default:
            return "Watch the balance bars: correct small leans early and big ones never happen.";
        }
    }

    const double cap_limit = RoundHalfPoint(r.bull_points + ScoringV2::kRiderCapOverBull, 0.0, 50.0);
    const double cap_headroom = std::max(0.0, cap_limit - r.rider_points);
    if (c.rider_capped_by_bull || cap_headroom <= 0.0)
    {
        return "Your riding outscored this bull: marks are capped at bull + 2.5, so rank bulls pay more.";
    }
    // Points left on the table per component (weights x 18-point rider span), bounded by bull-cap headroom.
    const double lost_control = 0.40 * 18.0 * (1.0 - c.control);
    const double lost_composure = 0.20 * 18.0 * (1.0 - c.composure);
    const double lost_rhythm = 0.25 * 18.0 * (1.0 - c.rhythm);
    const double lost_poise = 0.15 * 18.0 * (1.0 - c.poise);
    const double worst = std::max({lost_control, lost_composure, lost_rhythm, lost_poise});
    if (worst < 1.0)
    {
        return "Textbook ride: centred, composed, on the beat. Only a rank bull can score you higher.";
    }
    const double avail_rhythm = std::min(lost_rhythm, cap_headroom);
    const double avail_control = std::min(lost_control, cap_headroom);
    const double avail_composure = std::min(lost_composure, cap_headroom);
    const double avail_poise = std::min(lost_poise, cap_headroom);
    if (worst == lost_rhythm)
    {
        if (c.spurs_total == 0)
        {
            std::snprintf(buffer, sizeof(buffer),
                "Spur for style: tap Space / LT as the front feet land (%u landings this ride). Worth up to +%.1f rider points.",
                c.front_touchdowns, avail_rhythm);
        }
        else if (c.spurs_on_time >= c.spurs_total)
        {
            std::snprintf(buffer, sizeof(buffer),
                "All %u spurs landed on the beat (%u landings): spur every other landing for full rhythm (+%.1f available).",
                c.spurs_on_time, c.front_touchdowns, avail_rhythm);
        }
        else
        {
            std::snprintf(buffer, sizeof(buffer),
                "%u of %u spurs landed on the beat: tap as the front feet hit the dirt, not while the bull is in the air (+%.1f available).",
                c.spurs_on_time, c.spurs_total, avail_rhythm);
        }
        return buffer;
    }
    if (worst == lost_control)
    {
        std::snprintf(buffer, sizeof(buffer),
            "Stay centred: smaller, earlier corrections keep you over the rope (control cost %.1f points).", avail_control);
        return buffer;
    }
    if (worst == lost_composure)
    {
        std::snprintf(buffer, sizeof(buffer),
            "%.0f%% of the ride was spent near a fall limit: judges mark that down (%.1f points). Correct before the edge.",
            100.0 * c.edge_fraction, avail_composure);
        return buffer;
    }
    std::snprintf(buffer, sizeof(buffer),
        "Poise: keep the free arm high and the grip short of its limit (%.1f points available).", avail_poise);
    return buffer;
}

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
