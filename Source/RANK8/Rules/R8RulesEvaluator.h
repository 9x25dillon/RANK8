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
        const RulesetConfig& config = {});
};

} // namespace R8::Rules
