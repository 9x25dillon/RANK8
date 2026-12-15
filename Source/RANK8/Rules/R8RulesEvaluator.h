#pragma once

#include "Core/R8RideClock.h"
#include "Core/RideEvent.h"

#include <cstdint>
#include <string>
#include <vector>

namespace R8::Rules
{

enum class RideOutcomeReason : std::uint8_t
{
    InProgress,
    QualifiedEightSeconds,
    HandReleaseBeforeHorn,
    FreeHandDisqualification,
    RiderGroundContactBeforeHorn
};

struct RulesetConfig
{
    std::uint32_t ruleset_version{1};
    double qualification_duration_s{8.0};
    float min_free_hand_confidence{0.8F};
    std::uint32_t assistance_level{0};
    bool allow_assists_in_ranked{false};
};

/**
 * Authoritative telemetry summary accumulated over a ride for approximate
 * 100-point rodeo scoring (design doc §3.1–3.3, R8-031, R8-032).
 * Explicitly an independent RANK8_STANDARD approximation, not official PBR judging.
 */
struct RideScoreTelemetry
{
    std::uint64_t ticks_observed{};

    // Bull athletic performance accumulators (evaluated regardless of qualification).
    double peak_bull_clearance_m{};
    double sum_bull_clearance_m{};
    double peak_bull_pitch_rate_radps{};
    double sum_bull_pitch_rate_radps{};
    double peak_bull_yaw_rate_radps{};
    double sum_bull_roll_yaw_activity{};
    double peak_bull_accel_g{};
    double sum_bull_accel_g{};
    std::uint32_t distinct_bull_action_mask{};
    std::uint32_t direction_reversals{};

    // Rider performance accumulators (awarded only on a qualified eight-second ride).
    double sum_sq_normalized_excursion{}; // mean((lean/limit)^2 + (pitch/limit)^2)
    double peak_recovered_excursion{};    // highest instability fraction survived
    double sum_counter_alignment{};       // fraction of ticks steering into disturbance
    double sum_free_arm_poise{};          // raised free-arm composure [0..1]
    double min_grip_headroom_ratio{1.0};

    // Scoring v2: edge time and spur rhythm.
    std::uint64_t ticks_near_limit{};     // ticks with instability fraction >= kNearLimitFraction
    std::uint32_t front_touchdowns{};     // bull front end landing after being airborne
    std::uint32_t spurs_total{};          // leg release-and-drive strokes after the gate
    std::uint32_t spurs_on_time{};        // strokes within the landing window
    std::uint32_t saves{};                // recoveries from the edge back to centre
    double last_spur_s{-1.0};             // sim time of the latest stroke (-1: none)
    bool last_spur_off_beat{};            // that stroke came mid-cycle (open seat on a launching bull)
    bool grip_overloaded{};               // rope broke under force load while grip was still held
};

/** Scoring constants shared by the simulation (telemetry) and the evaluator. */
namespace ScoringV2
{
inline constexpr std::uint32_t kVersion = 2;
inline constexpr double kNearLimitFraction = 0.60;   // "in the well": past 60% of a fall limit
inline constexpr double kSaveFromFraction = 0.75;    // a save starts beyond 75% ...
inline constexpr double kSaveToFraction = 0.35;      // ... and ends back inside 35%
inline constexpr double kSpurLeadWindowS = 0.10;     // stroke up to 100 ms before the front feet land
inline constexpr double kSpurLagWindowS = 0.15;      // ... or up to 150 ms after
inline constexpr double kRiderCapOverBull = 2.5;     // a rider cannot outshine the bull by more than this
} // namespace ScoringV2

/**
 * The judge's card: every normalized component [0..1] behind the bull and
 * rider marks, so the HUD can explain a score and tests can audit it.
 */
struct ScoreBreakdown
{
    // Bull components.
    double kick{};
    double lift{};
    double spin{};
    double power{};
    double variety{};
    double bull_weighted{};
    // Rider components (filled whenever ticks > 0; points only on qualified rides).
    double control{};
    double composure{};
    double rhythm{};
    double poise{};
    double rider_weighted{};
    // Scoring v2 detail for the judge's card.
    std::uint32_t scoring_version{ScoringV2::kVersion};
    double edge_fraction{};            // share of the ride spent near a fall limit
    std::uint32_t spurs_on_time{};
    std::uint32_t spurs_total{};
    std::uint32_t front_touchdowns{};
    std::uint32_t saves{};
    double projected_rider_points{};   // what the rider mark would be if the ride ended qualified now
    bool rider_capped_by_bull{};
    double last_spur_s{-1.0};
    bool last_spur_off_beat{};
    bool grip_overloaded{};
};

struct RideEvaluationResult
{
    bool completed{};
    bool qualified{};
    RideOutcomeReason reason{RideOutcomeReason::InProgress};
    std::uint64_t official_tick{};
    double official_time_s{};
    std::uint32_t ruleset_version{1};
    std::uint32_t assistance_level{0};
    bool is_unassisted_competitive{true};
    bool scoring_is_approximate{true};
    double bull_points{};          // [0..50], half-point steps; always computed when ticks > 0
    bool has_rider_score{};        // true ONLY on a qualified ride (§3.1)
    double rider_points{};         // [0..50], half-point steps when qualified; 0 otherwise
    double total_points{};         // bull_points + rider_points when qualified; 0 otherwise
    std::vector<std::uint64_t> evidence_event_ids{};
    Core::RideFallDirection fall_direction{Core::RideFallDirection::None};
    std::string diagnosis{};
    ScoreBreakdown breakdown{};
};

class R8RulesEvaluator
{
public:
    [[nodiscard]] static RideEvaluationResult Evaluate(
        const Core::R8RideClock& clock,
        const std::vector<Core::RideEvent>& raw_events,
        const RulesetConfig& config = {},
        const RideScoreTelemetry& telemetry = {});

    /**
     * One plain-language coaching line from a finished ride's card: what cost the
     * most, and what to do about it. Measured facts only (design §2.4).
     */
    [[nodiscard]] static std::string CoachingTip(const RideEvaluationResult& result);
};

} // namespace R8::Rules
