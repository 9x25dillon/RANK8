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
};

class R8RulesEvaluator
{
public:
    [[nodiscard]] static RideEvaluationResult Evaluate(
        const Core::R8RideClock& clock,
        const std::vector<Core::RideEvent>& raw_events,
        const RulesetConfig& config = {},
        const RideScoreTelemetry& telemetry = {});
};

} // namespace R8::Rules
