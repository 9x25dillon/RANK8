#pragma once

#include "BullAI/R8BullPolicy.h"
#include "Core/R8RideClock.h"
#include "Core/RideEvent.h"
#include "Core/RideInputCommand.h"
#include "Core/RideState.h"
#include "Dynamics/R8Dynamics.h"
#include "Rider/R8RiderController.h"
#include "Rules/R8RulesEvaluator.h"

#include <cstdint>
#include <string>
#include <vector>

namespace R8::Sim
{

struct RideSimConfig
{
    std::uint32_t simulation_hz{120};
    std::uint32_t qualification_duration_s{8};
    std::uint32_t ruleset_version{1};
    float min_free_hand_confidence{0.8F};
    std::uint32_t assistance_level{0};
    std::uint64_t bull_seed{1};
    std::uint64_t session_seed{1};
    BullAI::BullProfileParams bull{};
    Rider::RiderControlParams rider{};
    Dynamics::RiderBodyParams rider_body{};
    Dynamics::DirtContactProfile dirt{};
};

/** Synchronized replay bookmark for the top destabilizing moments of a ride (§11.2). */
struct DestabilizingMoment
{
    std::uint64_t tick{};
    double sim_time_s{};
    double instability_fraction{}; // max(|lean|/limit, |pitch|/limit)
    BullAI::BullActionKind bull_action{BullAI::BullActionKind::BuckCycle};
    Core::RideFallDirection dominant_axis{Core::RideFallDirection::None};
    std::string summary{};
};

/** Live judge feed: notable beats of a ride, in order, for the HUD ticker and replays. */
enum class RideMomentKind : std::uint8_t
{
    BigKick,
    HighLift,
    DirectionChange,
    BullMove,
    OpenSeat,
    SpurOnBeat,
    SpurOffBeat,
    Edge,
    Save,
    Horn
};

struct RideMoment
{
    std::uint64_t tick{};
    double sim_time_s{};
    RideMomentKind kind{RideMomentKind::BigKick};
    double magnitude{};
    std::string text{};
};

struct RideStepResult
{
    // The clamped command the step actually used, stamped with its tick and sequence.
    Core::RideInputCommand input{};
    BullAI::BullActionKind bull_action{BullAI::BullActionKind::ChuteHold};
    Dynamics::DynamicsStepReport report{};
    bool completed_this_step{};
};

/**
 * One authoritative ride: BullPolicy -> RiderController -> Dynamics -> Rules
 * at a fixed 120 Hz step. Engine-independent, so the Unreal session component
 * and the headless golden-run / balance-sweep suites drive the exact same code.
 */
class R8RideSimulation
{
public:
    /** Start an active ride from the chute. */
    void Begin(const RideSimConfig& config);

    /** Back to the Ready state; the ride is no longer active. */
    void Reset();

    /**
     * Advance one fixed step with the player's intent. Tick and sequence in
     * `intent` are ignored and stamped by the simulation. Does nothing once
     * the ride has completed.
     */
    RideStepResult Step(const Core::RideInputCommand& intent);

    [[nodiscard]] bool IsActive() const { return active_; }
    [[nodiscard]] double DtSeconds() const { return dt_s_; }
    [[nodiscard]] const RideSimConfig& Config() const { return config_; }
    [[nodiscard]] const Core::R8RideClock& Clock() const { return clock_; }
    [[nodiscard]] const Core::RideState& State() const { return state_; }
    [[nodiscard]] const Rules::RideEvaluationResult& Evaluation() const { return evaluation_; }
    [[nodiscard]] const Rules::RideScoreTelemetry& ScoreTelemetry() const { return score_telemetry_; }
    [[nodiscard]] const std::vector<Core::RideEvent>& Events() const { return events_; }
    [[nodiscard]] const std::vector<DestabilizingMoment>& TopMoments() const { return top_moments_; }
    [[nodiscard]] const std::vector<RideMoment>& Moments() const { return moments_; }
    /** Sim time of the bull's last front-end landing (-1 before the first): the spur beat. */
    [[nodiscard]] double LastFrontTouchdownS() const { return last_touchdown_s_; }
    [[nodiscard]] const Dynamics::R8DynamicsWorld& Dynamics() const { return dynamics_; }
    [[nodiscard]] const BullAI::R8BullPolicy& BullPolicy() const { return bull_policy_; }

private:
    void AccumulateScoreAndBookmarks(
        std::uint64_t tick,
        double sim_time_s,
        BullAI::BullActionKind bull_action,
        const Core::RideInputCommand& input,
        const Dynamics::DynamicsStepReport& report);

    RideSimConfig config_{};
    Core::R8RideClock clock_{};
    Core::RideState state_{};
    BullAI::R8BullPolicy bull_policy_{};
    Rider::R8RiderController rider_controller_{};
    Dynamics::R8DynamicsWorld dynamics_{};
    Rules::RulesetConfig ruleset_{};
    Rules::RideScoreTelemetry score_telemetry_{};
    Rules::RideEvaluationResult evaluation_{};
    std::vector<Core::RideEvent> events_{};
    std::vector<DestabilizingMoment> top_moments_{};

    // Scoring v2 / live feed state.
    void ResetFeedState();
    [[nodiscard]] std::uint64_t TicksForSeconds(double seconds) const;
    void PushMoment(std::uint64_t tick, double sim_time_s, RideMomentKind kind, double magnitude, const char* text);
    std::vector<RideMoment> moments_{};
    std::vector<std::uint64_t> pending_spur_ticks_{};
    bool has_touchdown_{false};
    std::uint64_t last_touchdown_tick_{0};
    double last_touchdown_s_{-1.0};
    std::uint32_t credited_touchdown_index_{0};
    double last_kick_moment_s_{-10.0};
    double last_lift_moment_s_{-10.0};
    double last_edge_moment_s_{-10.0};
    std::uint32_t front_airborne_ticks_{};
    std::uint32_t leg_low_ticks_{};
    float prev_leg_{};
    bool leg_squeeze_engaged_{false};
    bool save_armed_{};
    // Spur exposure (see RiderControlParams): one stroke detector shared by physics and scoring.
    bool DetectSpurStroke(float leg, bool bucking);
    bool stroke_this_tick_{};
    bool has_last_spur_{false};
    std::uint64_t last_spur_tick_{0};
    std::uint64_t spur_exposure_ticks_left_{0};
    std::uint64_t spur_exposure_ticks_elapsed_{0};
    std::uint64_t lead_window_ticks_{12};
    std::uint64_t lag_window_ticks_{18};
    double spur_severity_{1.0};
    double beat_period_s_{0.65};       // running estimate of the landing period (the bull's rhythm)
    BullAI::BullActionKind prev_bull_action_{BullAI::BullActionKind::ChuteHold};
    std::uint32_t accumulated_assist_mask_{};
    std::uint32_t command_sequence_{};
    double dt_s_{1.0 / 120.0};
    bool horn_emitted_{};
    bool active_{};
};

} // namespace R8::Sim
