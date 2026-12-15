#include "Sim/R8RideSimulation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace R8::Sim
{

namespace
{

const char* DirectionLabel(Core::RideFallDirection dir)
{
    switch (dir)
    {
    case Core::RideFallDirection::Left: return "left lean";
    case Core::RideFallDirection::Right: return "right lean";
    case Core::RideFallDirection::Forward: return "fwd pitch";
    case Core::RideFallDirection::Back: return "back pitch";
    case Core::RideFallDirection::None:
    default: return "posture";
    }
}

} // namespace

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
    ruleset_.min_free_hand_confidence = config_.min_free_hand_confidence;
    ruleset_.assistance_level = config_.assistance_level;

    bull_policy_.Reset(config_.bull_seed, config_.bull);
    rider_controller_ = Rider::R8RiderController(config_.rider);
    dynamics_ = Dynamics::R8DynamicsWorld(
        config_.dirt,
        config_.rider_body,
        config_.bull.mass_kg);

    state_ = Core::RideState{};
    state_.session.bull_seed = config_.bull_seed;
    state_.session.session_seed = config_.session_seed;
    state_.session.ruleset_version = config_.ruleset_version;
    state_.phase = Core::RidePhase::Active;
    dynamics_.Reset(state_);

    events_.clear();
    top_moments_.clear();
    ResetFeedState();
    score_telemetry_ = Rules::RideScoreTelemetry{};
    evaluation_ = Rules::RideEvaluationResult{};
    prev_bull_action_ = BullAI::BullActionKind::ChuteHold;
    accumulated_assist_mask_ = config_.assistance_level;
    command_sequence_ = 0;
    horn_emitted_ = false;
    active_ = true;
}

void R8RideSimulation::Reset()
{
    active_ = false;
    horn_emitted_ = false;
    command_sequence_ = 0;
    accumulated_assist_mask_ = 0;
    prev_bull_action_ = BullAI::BullActionKind::ChuteHold;
    clock_.Reset(0);
    events_.clear();
    top_moments_.clear();
    ResetFeedState();
    score_telemetry_ = Rules::RideScoreTelemetry{};
    evaluation_ = Rules::RideEvaluationResult{};
    state_ = Core::RideState{};
    state_.phase = Core::RidePhase::Ready;
    bull_policy_.Reset(config_.bull_seed, config_.bull);
    dynamics_.Reset(state_);
}

void R8RideSimulation::ResetFeedState()
{
    moments_.clear();
    pending_spur_s_.clear();
    last_touchdown_s_ = -1.0;
    last_kick_moment_s_ = -10.0;
    last_lift_moment_s_ = -10.0;
    last_edge_moment_s_ = -10.0;
    front_airborne_ticks_ = 0;
    leg_low_ticks_ = 0;
    prev_leg_ = 0.0F;
    save_armed_ = false;
    stroke_this_tick_ = false;
    spur_exposure_left_s_ = 0.0;
    spur_exposure_elapsed_s_ = 0.0;
    spur_severity_ = 1.0;
    beat_period_s_ = 0.65;
}

bool R8RideSimulation::DetectSpurStroke(float leg, bool bucking)
{
    // A stroke: legs released (below 0.3) for at least 2 ticks, then driven back above 0.6.
    bool stroke = false;
    if (leg < 0.3F)
    {
        ++leg_low_ticks_;
    }
    else if (leg >= 0.6F && prev_leg_ < 0.6F && leg_low_ticks_ >= 2 && bucking)
    {
        stroke = true;
    }
    if (leg >= 0.6F)
    {
        leg_low_ticks_ = 0;
    }
    prev_leg_ = leg;
    return stroke;
}

void R8RideSimulation::PushMoment(
    std::uint64_t tick, double sim_time_s, RideMomentKind kind, double magnitude, const char* text)
{
    moments_.push_back({tick, sim_time_s, kind, magnitude, text});
}

void R8RideSimulation::AccumulateScoreAndBookmarks(
    std::uint64_t tick,
    double sim_time_s,
    BullAI::BullActionKind bull_action,
    const Core::RideInputCommand& input,
    const Dynamics::DynamicsStepReport& report)
{
    ++score_telemetry_.ticks_observed;

    const double clearance_m = std::max(0.0, state_.bull.position_m.value.z - config_.dirt.bull_standing_height_m);
    const double pitch_rate = std::abs(state_.bull.angular_velocity_radps.value.y);
    const double yaw_rate = std::abs(state_.bull.angular_velocity_radps.value.z);
    const double roll_rate = std::abs(state_.bull.angular_velocity_radps.value.x);

    score_telemetry_.peak_bull_clearance_m = std::max(score_telemetry_.peak_bull_clearance_m, clearance_m);
    score_telemetry_.sum_bull_clearance_m += clearance_m;
    score_telemetry_.peak_bull_pitch_rate_radps = std::max(score_telemetry_.peak_bull_pitch_rate_radps, pitch_rate);
    score_telemetry_.sum_bull_pitch_rate_radps += pitch_rate;
    score_telemetry_.peak_bull_yaw_rate_radps = std::max(score_telemetry_.peak_bull_yaw_rate_radps, yaw_rate);
    score_telemetry_.sum_bull_roll_yaw_activity += yaw_rate + 0.65 * roll_rate;
    score_telemetry_.peak_bull_accel_g = std::max(score_telemetry_.peak_bull_accel_g, report.bull_accel_g);
    score_telemetry_.sum_bull_accel_g += report.bull_accel_g;

    if (bull_action != BullAI::BullActionKind::ChuteHold &&
        bull_action != BullAI::BullActionKind::AcquireFooting &&
        bull_action != BullAI::BullActionKind::Recovery &&
        bull_action != BullAI::BullActionKind::WindDown)
    {
        score_telemetry_.distinct_bull_action_mask |= (1U << static_cast<unsigned>(bull_action));
    }
    if (bull_action != prev_bull_action_)
    {
        const char* move = nullptr;
        switch (bull_action)
        {
        case BullAI::BullActionKind::SpinLeft: move = "SPINS LEFT"; break;
        case BullAI::BullActionKind::SpinRight: move = "SPINS RIGHT"; break;
        case BullAI::BullActionKind::NoseDive: move = "NOSE-DIVE"; break;
        case BullAI::BullActionKind::Kick: move = "HIND KICK"; break;
        default: break;
        }
        if (move != nullptr)
        {
            PushMoment(tick, sim_time_s, RideMomentKind::BullMove, 0.0, move);
        }
    }
    if (bull_action == BullAI::BullActionKind::Reverse && prev_bull_action_ != BullAI::BullActionKind::Reverse)
    {
        ++score_telemetry_.direction_reversals;
        PushMoment(tick, sim_time_s, RideMomentKind::DirectionChange, 0.0, "DIRECTION CHANGE");
    }
    prev_bull_action_ = bull_action;

    const double side_frac = std::abs(report.rider_pelvis_lean_rad) / std::max(0.1, config_.rider_body.fall_angle_rad);
    const double pitch_limit = report.rider_pelvis_pitch_rad >= 0.0
        ? config_.rider_body.fall_pitch_forward_rad
        : config_.rider_body.fall_pitch_back_rad;
    const double pitch_frac = std::abs(report.rider_pelvis_pitch_rad) / std::max(0.1, pitch_limit);
    const double peak_frac = std::max(side_frac, pitch_frac);

    score_telemetry_.sum_sq_normalized_excursion += 0.5 * (side_frac * side_frac + pitch_frac * pitch_frac);
    score_telemetry_.peak_recovered_excursion = std::max(score_telemetry_.peak_recovered_excursion, peak_frac);

    // Reward counter-steering in opposition to active lean/pitch error (or staying centered when small).
    const bool lateral_ok = std::abs(report.rider_pelvis_lean_rad) < 0.08 ||
        (input.pelvis_lateral * report.rider_pelvis_lean_rad) < 0.0;
    const bool pitch_ok = std::abs(report.rider_pelvis_pitch_rad) < 0.08 ||
        (input.pelvis_fore_aft * report.rider_pelvis_pitch_rad) < 0.0;
    score_telemetry_.sum_counter_alignment += (lateral_ok ? 0.5 : 0.0) + (pitch_ok ? 0.5 : 0.0);

    const bool bucking = bull_action != BullAI::BullActionKind::ChuteHold &&
        bull_action != BullAI::BullActionKind::WindDown;

    // Scoring v2: edge time and saves.
    if (peak_frac >= Rules::ScoringV2::kNearLimitFraction)
    {
        ++score_telemetry_.ticks_near_limit;
    }
    if (bucking && peak_frac >= Rules::ScoringV2::kNearLimitFraction && sim_time_s - last_edge_moment_s_ > 1.0)
    {
        last_edge_moment_s_ = sim_time_s;
        const char* text = "SLIPPING";
        if (side_frac >= pitch_frac)
        {
            text = report.rider_pelvis_lean_rad >= 0.0 ? "SLIPPING RIGHT" : "SLIPPING LEFT";
        }
        else
        {
            text = report.rider_pelvis_pitch_rad >= 0.0 ? "PITCHED FORWARD" : "LEANING BACK";
        }
        PushMoment(tick, sim_time_s, RideMomentKind::Edge, peak_frac, text);
    }
    if (peak_frac >= Rules::ScoringV2::kSaveFromFraction)
    {
        save_armed_ = true;
    }
    else if (save_armed_ && peak_frac <= Rules::ScoringV2::kSaveToFraction)
    {
        save_armed_ = false;
        ++score_telemetry_.saves;
        PushMoment(tick, sim_time_s, RideMomentKind::Save, 0.0, "SAVE!");
    }

    // Scoring v2: the beat. A front-end landing is either front hoof touching down
    // after both were off the ground for at least 3 ticks (debounce).
    const bool front_airborne = !report.hooves[0].in_contact && !report.hooves[1].in_contact;
    if (front_airborne)
    {
        ++front_airborne_ticks_;
    }
    else
    {
        if (bucking && front_airborne_ticks_ >= 3)
        {
            ++score_telemetry_.front_touchdowns;
            if (last_touchdown_s_ >= 0.0)
            {
                beat_period_s_ = 0.5 * beat_period_s_ + 0.5 * std::clamp(sim_time_s - last_touchdown_s_, 0.35, 1.2);
            }
            last_touchdown_s_ = sim_time_s;
            // Strokes thrown just before this landing were on the beat.
            for (double spur_s : pending_spur_s_)
            {
                if (sim_time_s - spur_s <= Rules::ScoringV2::kSpurLeadWindowS)
                {
                    ++score_telemetry_.spurs_on_time;
                    PushMoment(tick, sim_time_s, RideMomentKind::SpurOnBeat, 0.0, "SPUR ON THE BEAT");
                }
                else
                {
                    PushMoment(tick, sim_time_s, RideMomentKind::SpurOffBeat, 0.0, "SPUR OFF-BEAT");
                }
            }
            pending_spur_s_.clear();
        }
        front_airborne_ticks_ = 0;
    }
    // Strokes that waited longer than the lead window for a landing were off the beat.
    for (auto it = pending_spur_s_.begin(); it != pending_spur_s_.end();)
    {
        if (sim_time_s - *it > Rules::ScoringV2::kSpurLeadWindowS)
        {
            PushMoment(tick, sim_time_s, RideMomentKind::SpurOffBeat, 0.0, "SPUR OFF-BEAT");
            it = pending_spur_s_.erase(it);
        }
        else
        {
            ++it;
        }
    }

    // A spur stroke (detected before the physics step, see Step).
    if (stroke_this_tick_)
    {
        ++score_telemetry_.spurs_total;
        if (last_touchdown_s_ >= 0.0 && sim_time_s - last_touchdown_s_ <= Rules::ScoringV2::kSpurLagWindowS)
        {
            ++score_telemetry_.spurs_on_time;
            PushMoment(tick, sim_time_s, RideMomentKind::SpurOnBeat, 0.0, "SPUR ON THE BEAT");
        }
        else
        {
            pending_spur_s_.push_back(sim_time_s);
        }
    }

    // Bull beats for the live feed.
    // Callouts fire when the bull comes within 10% of its biggest effort so far this ride
    // (peaks are already folded into the telemetry above), with floors so calm bulls stay quiet.
    if (bucking && pitch_rate >= 1.0 && pitch_rate >= 0.9 * score_telemetry_.peak_bull_pitch_rate_radps &&
        sim_time_s - last_kick_moment_s_ > 0.8)
    {
        last_kick_moment_s_ = sim_time_s;
        PushMoment(tick, sim_time_s, RideMomentKind::BigKick, pitch_rate, "BIG KICK");
    }
    if (bucking && clearance_m >= 0.10 && clearance_m >= 0.9 * score_telemetry_.peak_bull_clearance_m &&
        sim_time_s - last_lift_moment_s_ > 0.8)
    {
        last_lift_moment_s_ = sim_time_s;
        PushMoment(tick, sim_time_s, RideMomentKind::HighLift, clearance_m, "AIRBORNE");
    }

    const double arm_poise = std::clamp((report.rider_free_arm_elevation_rad + 0.1) / 0.85, 0.0, 1.0);
    score_telemetry_.sum_free_arm_poise += arm_poise;

    if (state_.grip_capacity_n > 1.0)
    {
        const double headroom = std::clamp(1.0 - state_.grip_load_n / state_.grip_capacity_n, 0.0, 1.0);
        score_telemetry_.min_grip_headroom_ratio = std::min(score_telemetry_.min_grip_headroom_ratio, headroom);
    }

    // Track top 3 destabilizing moments separated by at least 0.65 s for replay bookmarks (§11.2).
    if (peak_frac >= 0.22)
    {
        Core::RideFallDirection dom = Core::RideFallDirection::None;
        if (side_frac >= pitch_frac)
        {
            dom = report.rider_pelvis_lean_rad >= 0.0 ? Core::RideFallDirection::Right : Core::RideFallDirection::Left;
        }
        else
        {
            dom = report.rider_pelvis_pitch_rad >= 0.0 ? Core::RideFallDirection::Forward : Core::RideFallDirection::Back;
        }

        char summary[96];
        std::snprintf(summary, sizeof(summary), "%.2fs %s (%.0f%% %s)",
            sim_time_s,
            BullAI::BullActionName(bull_action),
            std::min(100.0, peak_frac * 100.0),
            DirectionLabel(dom));

        DestabilizingMoment candidate{tick, sim_time_s, peak_frac, bull_action, dom, summary};

        bool merged_nearby = false;
        for (DestabilizingMoment& existing : top_moments_)
        {
            if (std::abs(existing.sim_time_s - sim_time_s) < 0.65)
            {
                if (peak_frac > existing.instability_fraction)
                {
                    existing = candidate;
                }
                merged_nearby = true;
                break;
            }
        }
        if (!merged_nearby)
        {
            top_moments_.push_back(candidate);
        }

        std::sort(top_moments_.begin(), top_moments_.end(), [](const DestabilizingMoment& a, const DestabilizingMoment& b) {
            return a.instability_fraction > b.instability_fraction;
        });
        if (top_moments_.size() > 3)
        {
            top_moments_.resize(3);
        }
    }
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
    input.assist_mask |= config_.assistance_level;
    input = input.Clamped();
    accumulated_assist_mask_ |= input.assist_mask;
    ruleset_.assistance_level = accumulated_assist_mask_;
    result.input = input;

    // 2. BullPolicy -> RiderController -> Dynamics.
    const BullAI::BullPolicyContext bull_ctx{
        tick,
        sim_time_s,
        dt_s_,
        dynamics_.IsBullGrounded(),
        dynamics_.BullForwardSpeedMps(state_),
        state_.bull.angular_velocity_radps.value.z};
    const BullAI::BullActuatorCommand bull_cmd = bull_policy_.Step(bull_ctx);
    result.bull_action = bull_cmd.action;

    // Spur stroke and its physical price (open seat, heel-drive pitch, spin throw).
    const bool bucking_now = bull_cmd.action != BullAI::BullActionKind::ChuteHold &&
        bull_cmd.action != BullAI::BullActionKind::WindDown;
    stroke_this_tick_ = DetectSpurStroke(input.leg_squeeze, bucking_now);
    const Rider::RiderControlParams& rider_params = rider_controller_.Params();
    if (stroke_this_tick_)
    {
        // Safe phase = the scoring window around a landing: just after the last one, or just
        // before the next one expected from the bull's rhythm. Mid-cycle the bull is launching
        // and kicking, and an open seat there is what gets riders thrown.
        bool in_beat = false;
        if (last_touchdown_s_ >= 0.0)
        {
            const double since = sim_time_s - last_touchdown_s_;
            in_beat = since <= Rules::ScoringV2::kSpurLagWindowS ||
                std::abs(beat_period_s_ - since) <= Rules::ScoringV2::kSpurLeadWindowS;
        }
        spur_severity_ = in_beat ? 1.0 : rider_params.spur_offbeat_severity;
        score_telemetry_.last_spur_s = sim_time_s;
        score_telemetry_.last_spur_off_beat = !in_beat;
        if (!in_beat)
        {
            PushMoment(tick, sim_time_s, RideMomentKind::OpenSeat, spur_severity_, "OPEN SEAT!");
        }
        spur_exposure_left_s_ = rider_params.spur_exposure_s;
        spur_exposure_elapsed_s_ = 0.0;
    }

    Rider::RiderActuatorCommand rider_cmd = rider_controller_.ComputeCommand(
        input,
        dynamics_.RiderLeanRad(),
        dynamics_.RiderLeanVelRadps(),
        dynamics_.RiderTwistRad(),
        dynamics_.RiderTwistVelRadps(),
        dynamics_.RiderPitchRad(),
        dynamics_.RiderPitchVelRadps(),
        dynamics_.RiderFreeArmRad(),
        dynamics_.RiderFreeArmVelRadps());

    if (spur_exposure_left_s_ > 0.0)
    {
        // Open seat: the legs are swinging, not clamping, whatever the trigger says.
        rider_cmd.extra_seat_damping_nm_s_per_rad = std::max(0.0,
            rider_cmd.extra_seat_damping_nm_s_per_rad -
                static_cast<double>(input.leg_squeeze) * rider_params.leg_squeeze_damping_bonus);
        // The heel drive unbraces the core: the torso keeps going the way it is already pitching.
        if (spur_exposure_elapsed_s_ < rider_params.spur_drive_s)
        {
            const double pitch_dir = dynamics_.RiderPitchRad() + 0.1 * dynamics_.RiderPitchVelRadps() >= 0.0 ? 1.0 : -1.0;
            rider_cmd.pitch_torque_nm += pitch_dir * rider_params.spur_drive_pitch_nm * spur_severity_;
        }
        // The bull's spin throws an open-seated rider outward: same sense as the dynamics'
        // own yaw disturbance on lean (-m*h*1.15*yaw_rate, R8Dynamics.cpp), amplified.
        rider_cmd.lean_torque_nm -= rider_params.spur_spin_coupling_nm_per_radps *
            state_.bull.angular_velocity_radps.value.z * spur_severity_;
        spur_exposure_elapsed_s_ += dt_s_;
        spur_exposure_left_s_ -= dt_s_;
    }

    result.report = dynamics_.Step(state_, bull_cmd, rider_cmd, input, dt_s_);
    events_.insert(events_.end(), result.report.emitted_events.begin(), result.report.emitted_events.end());

    AccumulateScoreAndBookmarks(tick, sim_time_s, bull_cmd.action, input, result.report);

    if (!horn_emitted_ && clock_.HasReachedQualification())
    {
        horn_emitted_ = true;
        Core::RideEvent horn{};
        horn.event_id = dynamics_.AllocateEventId();
        horn.time.tick = clock_.QualificationTick();
        horn.type = Core::RideEventType::Horn;
        horn.source = Core::RideEventSource::Rules;
        horn.rule_effect = Core::RuleEffect::Qualify;
        events_.push_back(horn);
        PushMoment(horn.time.tick, clock_.QualificationTick() * dt_s_, RideMomentKind::Horn, 0.0, "HORN");
    }

    // 3. Authoritative rules + approximate scoring.
    evaluation_ = Rules::R8RulesEvaluator::Evaluate(clock_, events_, ruleset_, score_telemetry_);
    if (evaluation_.completed)
    {
        active_ = false;
        result.completed_this_step = true;
        bull_policy_.EnterWindDown();
        state_.phase = evaluation_.qualified ? Core::RidePhase::Qualified : Core::RidePhase::Failed;
        // Order bookmarks chronologically once the ride concludes for clean 1/2/3 scrubbing.
        std::sort(top_moments_.begin(), top_moments_.end(), [](const DestabilizingMoment& a, const DestabilizingMoment& b) {
            return a.tick < b.tick;
        });
    }
    return result;
}

} // namespace R8::Sim
