#include "Sim/R8RideSimulation.h"

#include <algorithm>

namespace R8::Sim
{

void R8RideSimulation::Begin(const RideSimConfig& config)
{
    config_ = config;
    config_.simulation_hz = std::max<std::uint32_t>(1, config_.simulation_hz);
    config_.qualification_duration_s = std::max<std::uint32_t>(1, config_.qualification_duration_s);
    config_.ruleset_version = std::max<std::uint32_t>(1, config_.ruleset_version);
    dt_s_ = 1.0 / static_cast<double>(config_.simulation_hz);

    Core::RideClockConfig clock_config;
    clock_config.dt_numerator_s = 1;
    clock_config.dt_denominator_s = config_.simulation_hz;
    clock_config.qualification_duration_s = config_.qualification_duration_s;
    clock_ = Core::R8RideClock(clock_config);

    ruleset_ = Rules::RulesetConfig{};
    ruleset_.ruleset_version = config_.ruleset_version;
    ruleset_.qualification_duration_s = static_cast<double>(config_.qualification_duration_s);

    bull_policy_.Reset(config_.bull_seed, config_.bull);
    rider_controller_ = Rider::R8RiderController(config_.rider);
    dynamics_ = Dynamics::R8DynamicsWorld(
        Dynamics::DirtContactProfile{},
        config_.rider_body,
        config_.bull.mass_kg);

    state_ = Core::RideState{};
    state_.session.bull_seed = config_.bull_seed;
    state_.session.session_seed = config_.session_seed;
    state_.session.ruleset_version = config_.ruleset_version;
    state_.phase = Core::RidePhase::Active;
    dynamics_.Reset(state_);

    events_.clear();
    evaluation_ = Rules::RideEvaluationResult{};
    command_sequence_ = 0;
    horn_emitted_ = false;
    active_ = true;
}

void R8RideSimulation::Reset()
{
    active_ = false;
    horn_emitted_ = false;
    command_sequence_ = 0;
    clock_.Reset(0);
    events_.clear();
    evaluation_ = Rules::RideEvaluationResult{};
    state_ = Core::RideState{};
    state_.phase = Core::RidePhase::Ready;
    dynamics_.Reset(state_);
}

RideStepResult R8RideSimulation::Step(const Core::RideInputCommand& intent)
{
    RideStepResult result{};
    if (!active_)
    {
        return result;
    }

    clock_.Advance(1);
    const std::uint64_t tick = clock_.Tick();
    const double sim_time_s = clock_.TimeSeconds();
    state_.simulation_tick = tick;

    // 1. Player input, stamped and bounded.
    Core::RideInputCommand input = intent;
    input.simulation_tick = tick;
    input.command_sequence = ++command_sequence_;
    input = input.Clamped();
    result.input = input;

    // 2. BullPolicy -> RiderController -> Dynamics.
    const BullAI::BullActuatorCommand bull_cmd =
        bull_policy_.EvaluateTick(tick, sim_time_s, dynamics_.IsBullGrounded(), dynamics_.BullForwardSpeedMps(state_));

    const Rider::RiderActuatorCommand rider_cmd = rider_controller_.ComputeCommand(
        input,
        dynamics_.RiderLeanRad(),
        dynamics_.RiderLeanVelRadps(),
        dynamics_.RiderTwistRad(),
        dynamics_.RiderTwistVelRadps(),
        dynamics_.RiderPitchRad(),
        dynamics_.RiderPitchVelRadps());

    result.report = dynamics_.Step(state_, bull_cmd, rider_cmd, input, dt_s_);
    events_.insert(events_.end(), result.report.emitted_events.begin(), result.report.emitted_events.end());

    if (!horn_emitted_ && clock_.HasReachedQualification())
    {
        horn_emitted_ = true;
        Core::RideEvent horn{};
        horn.event_id = static_cast<std::uint64_t>(events_.size() + 1);
        horn.time.tick = clock_.QualificationTick();
        horn.type = Core::RideEventType::Horn;
        horn.source = Core::RideEventSource::Rules;
        horn.rule_effect = Core::RuleEffect::Qualify;
        events_.push_back(horn);
    }

    // 3. Authoritative rules.
    evaluation_ = Rules::R8RulesEvaluator::Evaluate(clock_, events_, ruleset_);
    if (evaluation_.completed)
    {
        active_ = false;
        result.completed_this_step = true;
        state_.phase = evaluation_.qualified ? Core::RidePhase::Qualified : Core::RidePhase::Failed;
    }
    return result;
}

} // namespace R8::Sim
