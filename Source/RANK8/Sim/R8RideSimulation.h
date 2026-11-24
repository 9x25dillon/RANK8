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
#include <vector>

namespace R8::Sim
{

struct RideSimConfig
{
    std::uint32_t simulation_hz{120};
    std::uint32_t qualification_duration_s{8};
    std::uint32_t ruleset_version{1};
    std::uint64_t bull_seed{1};
    std::uint64_t session_seed{1};
    BullAI::BullProfileParams bull{};
    Rider::RiderControlParams rider{};
    Dynamics::RiderBodyParams rider_body{};
};

struct RideStepResult
{
    // The clamped command the step actually used, stamped with its tick and sequence.
    Core::RideInputCommand input{};
    Dynamics::DynamicsStepReport report{};
    bool completed_this_step{};
};

/**
 * One authoritative F0 ride: BullPolicy -> RiderController -> Dynamics -> Rules
 * at a fixed step. Engine-independent, so the Unreal session component and the
 * headless golden-run tests drive exactly the same code.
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
    [[nodiscard]] const std::vector<Core::RideEvent>& Events() const { return events_; }
    [[nodiscard]] const Dynamics::R8DynamicsWorld& Dynamics() const { return dynamics_; }

private:
    RideSimConfig config_{};
    Core::R8RideClock clock_{};
    Core::RideState state_{};
    BullAI::R8BullPolicy bull_policy_{};
    Rider::R8RiderController rider_controller_{};
    Dynamics::R8DynamicsWorld dynamics_{};
    Rules::RulesetConfig ruleset_{};
    Rules::RideEvaluationResult evaluation_{};
    std::vector<Core::RideEvent> events_{};
    std::uint32_t command_sequence_{};
    double dt_s_{1.0 / 120.0};
    bool horn_emitted_{};
    bool active_{};
};

} // namespace R8::Sim
