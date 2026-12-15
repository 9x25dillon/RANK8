// RANK//8 — scoring v2 tests: the judge's card separates bulls and riders,
// spurring on the beat pays, off-beat strokes don't, the rider mark is capped by
// the bull, and the live moment feed is ordered. Engine-independent.

#include "Rules/R8RulesEvaluator.h"
#include "Sim/R8EventNight.h"
#include "Sim/R8ProfileLoader.h"

#include <iostream>
#include <string>

#ifndef R8_DATA_DIR
#error "R8_DATA_DIR must point at Data/"
#endif

namespace
{
using R8::Sim::R8EventNight;
using R8::Sim::RivalProfile;

int failures = 0;

void Expect(bool ok, const std::string& msg)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << msg << '\n';
        ++failures;
    }
}

R8::Sim::RideSimConfig Load(const char* id)
{
    R8::Sim::RideSimConfig config{};
    std::string error;
    if (!R8::Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(R8_DATA_DIR, id, config, nullptr, error))
    {
        std::cerr << "load " << id << ": " << error << '\n';
        ++failures;
    }
    return config;
}

struct Summary
{
    int qualified{};
    double mean_total{};
    double mean_bull{};
    double max_total{};
    double on_beat_ratio{};
};

Summary Ride(const RivalProfile& rider, const R8::Sim::RideSimConfig& base, int seeds)
{
    Summary s{};
    double strokes = 0.0;
    double on = 0.0;
    for (int seed = 1; seed <= seeds; ++seed)
    {
        const auto e = R8EventNight::RideScriptedEvaluation(rider, base, static_cast<std::uint64_t>(seed), static_cast<std::uint64_t>(seed) * 31U);
        s.mean_bull += e.bull_points;
        Expect(e.bull_points >= 0.0 && e.bull_points <= 50.0, "bull mark within 0..50");
        if (e.qualified)
        {
            ++s.qualified;
            s.mean_total += e.total_points;
            s.max_total = std::max(s.max_total, e.total_points);
            Expect(e.rider_points <= e.bull_points + R8::Rules::ScoringV2::kRiderCapOverBull + 1e-9,
                "rider mark never exceeds the bull mark by more than the cap");
            Expect(e.breakdown.scoring_version == R8::Rules::ScoringV2::kVersion, "card carries scoring version 2");
        }
        else
        {
            Expect(e.total_points == 0.0 && e.rider_points == 0.0, "no rider or total mark without a qualified ride");
        }
        strokes += e.breakdown.spurs_total;
        on += e.breakdown.spurs_on_time;
    }
    s.mean_bull /= seeds;
    s.mean_total = s.qualified ? s.mean_total / s.qualified : 0.0;
    s.on_beat_ratio = strokes > 0.0 ? on / strokes : 0.0;
    return s;
}

const RivalProfile kAce{"ace", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0};
const RivalProfile kExpert{"expert", "", 2.0, 0.3, 1.0F, 0, 0.0F, 0.0, 0};
const RivalProfile kSlow{"slow", "", 2.0, 0.3, 1.0F, 42, 0.0F, 0.0, 0};
const RivalProfile kAceSpur{"ace_spur", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0, 1, 0.03};
// Strokes scheduled around landings with +/-0.30 s jitter: many miss the beat.
const RivalProfile kAceWildSpur{"ace_wild", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0, 1, 0.30};

void TestSkillShowsInTheMarks()
{
    const auto iron = Load("TestBull_01");
    const Summary ace = Ride(kAce, iron, 40);
    const Summary expert = Ride(kExpert, iron, 40);
    const Summary slow = Ride(kSlow, iron, 40);
    Expect(ace.mean_total > expert.mean_total + 1.0, "ace out-scores expert on qualified rides by > 1 point");
    Expect(expert.mean_total > slow.mean_total + 2.0, "expert out-scores slow by > 2 points");
    Expect(ace.mean_total - slow.mean_total >= 5.0, "skill spread on one bull is at least 5 points (v1 was ~1)");
}

void TestBullsAreDistinct()
{
    const double practice = Ride(kAce, Load("PracticeBull_00"), 40).mean_bull;
    const double iron = Ride(kAce, Load("TestBull_01"), 40).mean_bull;
    const double tomb = Ride(kAce, Load("Tombstone_03"), 40).mean_bull;
    Expect(practice + 4.0 < iron, "Schoolmaster scores well below Iron Chute");
    Expect(iron + 1.5 < tomb, "Tombstone out-scores Iron Chute");
    Expect(practice >= 28.0 && tomb <= 48.0, "mean bull marks sit inside 28..48");
}

void TestSpurringOnTheBeatPays()
{
    const auto tomb = Load("Tombstone_03");
    const Summary still = Ride(kAce, tomb, 40);
    const Summary spur = Ride(kAceSpur, tomb, 40);
    const Summary wild = Ride(kAceWildSpur, tomb, 40);
    Expect(still.on_beat_ratio == 0.0, "a rider who never releases throws no strokes");
    Expect(spur.on_beat_ratio >= 0.6, "an accurate spurrer lands most strokes on the beat");
    Expect(wild.on_beat_ratio < spur.on_beat_ratio - 0.15, "scattered strokes land on the beat less often");
    Expect(spur.mean_total > still.mean_total + 1.0, "spurring on the beat raises the qualified total");
    Expect(spur.mean_total > wild.mean_total, "accurate spurring beats scattered spurring");
    Expect(spur.max_total >= 90.0, "a great spurring ride on Tombstone can reach 90+");
}

void TestSpurringIsRisky()
{
    // Spurring opens the seat: it costs rides, and mid-cycle strokes cost far more.
    const auto tomb = Load("Tombstone_03");
    const Summary still = Ride(kAce, tomb, 100);
    const Summary spur = Ride(kAceSpur, tomb, 100);
    const Summary wild = Ride(kAceWildSpur, tomb, 100);
    Expect(spur.qualified <= still.qualified - 5, "accurate spurring on Tombstone costs at least 5% of qualified rides (" +
        std::to_string(still.qualified) + " -> " + std::to_string(spur.qualified) + ")");
    Expect(wild.qualified <= spur.qualified - 5, "scattered spurring costs at least 5% more than accurate spurring (" +
        std::to_string(spur.qualified) + " -> " + std::to_string(wild.qualified) + ")");
    Expect(spur.qualified >= still.qualified / 2, "accurate spurring stays a gamble, not suicide");
}

void TestOffBeatThrowIsExplained()
{
    // Off-beat throws name mid-cycle spurring; on-beat throws name on-beat open seat.
    auto base = Load("Sidewinder_02");
    int off_beat_explained = 0;
    int thrown_after_off_beat = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed)
    {
        const auto e = R8EventNight::RideScriptedEvaluation(kAceWildSpur, base, seed, seed * 13U);
        if (!e.qualified && e.breakdown.last_spur_s >= 0.0 &&
            e.official_time_s - e.breakdown.last_spur_s <= 0.5 &&
            e.breakdown.last_spur_off_beat)
        {
            ++thrown_after_off_beat;
            const std::string tip = R8::Rules::R8RulesEvaluator::CoachingTip(e);
            off_beat_explained += (tip.find("mid-cycle") != std::string::npos) ? 1 : 0;
        }
    }
    Expect(thrown_after_off_beat > 0, "scattered spurring on Sidewinder gets a rider thrown right after an off-beat stroke");
    Expect(off_beat_explained == thrown_after_off_beat, "every off-beat throw is explained as mid-cycle spurring");

    // Direct evaluator check distinguishing off-beat vs on-beat throw coaching tips.
    R8::Core::RideClockConfig cc{};
    cc.dt_numerator_s = 1;
    cc.dt_denominator_s = 120;
    cc.qualification_duration_s = 8;
    R8::Core::R8RideClock clock(cc);
    for (int i = 0; i < 360; ++i)
    {
        clock.Advance();
    }
    R8::Core::RideEvent fall{};
    fall.event_id = 1;
    fall.time.tick = 360;
    fall.type = R8::Core::RideEventType::RiderGroundContact;
    fall.rule_effect = R8::Core::RuleEffect::Disqualify;
    fall.fall_direction = R8::Core::RideFallDirection::Right;

    R8::Rules::RideScoreTelemetry off_t{};
    off_t.ticks_observed = 360;
    off_t.last_spur_s = 2.85;
    off_t.last_spur_off_beat = true;
    const auto off_eval = R8::Rules::R8RulesEvaluator::Evaluate(clock, {fall}, {}, off_t);
    const std::string off_tip = R8::Rules::R8RulesEvaluator::CoachingTip(off_eval);
    Expect(off_tip.find("mid-cycle") != std::string::npos && off_tip.find("even on the beat") == std::string::npos,
        "off-beat throw coaching names mid-cycle spurring");

    R8::Rules::RideScoreTelemetry on_t = off_t;
    on_t.last_spur_off_beat = false;
    const auto on_eval = R8::Rules::R8RulesEvaluator::Evaluate(clock, {fall}, {}, on_t);
    const std::string on_tip = R8::Rules::R8RulesEvaluator::CoachingTip(on_eval);
    Expect(on_tip.find("even on the beat") != std::string::npos && on_tip.find("mid-cycle") == std::string::npos,
        "on-beat throw coaching distinguishes on-beat open seat from mid-cycle");
}

void TestCardAndCapDirectly()
{
    // Evaluator only: identical rides except for spurs.
    R8::Core::RideClockConfig cc{};
    cc.dt_numerator_s = 1;
    cc.dt_denominator_s = 120;
    cc.qualification_duration_s = 8;
    R8::Core::R8RideClock clock(cc);
    for (int i = 0; i < 960; ++i)
    {
        clock.Advance();
    }
    std::vector<R8::Core::RideEvent> events;
    R8::Core::RideEvent horn{};
    horn.event_id = 1;
    horn.time.tick = clock.QualificationTick();
    horn.type = R8::Core::RideEventType::Horn;
    horn.rule_effect = R8::Core::RuleEffect::Qualify;
    events.push_back(horn);

    R8::Rules::RideScoreTelemetry t{};
    t.ticks_observed = 960;
    t.sum_sq_normalized_excursion = 960 * 0.01; // rms 0.1
    t.sum_free_arm_poise = 960 * 0.8;
    t.min_grip_headroom_ratio = 0.5;
    t.peak_bull_pitch_rate_radps = 3.0;
    t.sum_bull_pitch_rate_radps = 960 * 0.8;
    t.peak_bull_clearance_m = 0.25;
    t.sum_bull_clearance_m = 960 * 0.04;
    t.peak_bull_yaw_rate_radps = 3.0;
    t.sum_bull_roll_yaw_activity = 960 * 1.2;
    t.peak_bull_accel_g = 2.0;
    t.sum_bull_accel_g = 960 * 0.7;
    t.distinct_bull_action_mask = 0x3F;
    t.front_touchdowns = 12;

    const auto none = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, t);
    auto spurred = t;
    spurred.spurs_total = 7;
    spurred.spurs_on_time = 6;
    const auto good = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, spurred);
    auto sloppy = t;
    sloppy.spurs_total = 12;
    sloppy.spurs_on_time = 3;
    const auto bad = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, sloppy);
    Expect(none.qualified && good.qualified && bad.qualified, "synthetic rides qualify");
    Expect(none.breakdown.rhythm == 0.0, "no strokes, no rhythm");
    Expect(good.breakdown.rhythm > 0.8, "6 of 7 strokes on the beat over 12 landings is near-full rhythm");
    Expect(bad.breakdown.rhythm < good.breakdown.rhythm * 0.5, "off-beat strokes dilute rhythm");
    Expect(good.bull_points == none.bull_points, "spurs never change the bull mark");
    Expect(good.rider_points >= none.rider_points, "on-beat spurs never lower the rider mark");

    auto edge = t;
    edge.ticks_near_limit = 96; // 10% of the ride in the well
    const auto edgy = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, edge);
    Expect(edgy.breakdown.composure < none.breakdown.composure - 0.4, "time near a fall limit costs composure");

    auto dud = t;
    dud.peak_bull_pitch_rate_radps = 0.5;
    dud.sum_bull_pitch_rate_radps = 960 * 0.1;
    dud.peak_bull_clearance_m = 0.02;
    dud.sum_bull_clearance_m = 0.0;
    dud.peak_bull_yaw_rate_radps = 0.5;
    dud.sum_bull_roll_yaw_activity = 960 * 0.1;
    dud.peak_bull_accel_g = 0.3;
    dud.sum_bull_accel_g = 960 * 0.1;
    dud.distinct_bull_action_mask = 0x3;
    dud.spurs_total = 7;
    dud.spurs_on_time = 6;
    const auto flat = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, dud);
    Expect(flat.breakdown.rider_capped_by_bull, "a great ride on a dud bull is capped");
    Expect(R8::Rules::R8RulesEvaluator::CoachingTip(flat).find("capped") != std::string::npos, "capped ride is told why");
    Expect(R8::Rules::R8RulesEvaluator::CoachingTip(none).find("Spur") != std::string::npos,
        "a ride with no spurs and a good bull is coached to spur");
    Expect(R8::Rules::R8RulesEvaluator::CoachingTip(bad).find("on the beat") != std::string::npos,
        "sloppy spurring is coached on timing");
    Expect(flat.rider_points <= flat.bull_points + R8::Rules::ScoringV2::kRiderCapOverBull, "cap holds");

    // 100%-accurate low-coverage spurring coaches frequency, not airborne taps.
    auto sparse = t;
    sparse.spurs_total = 2;
    sparse.spurs_on_time = 2;
    const auto sparse_eval = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, sparse);
    const std::string sparse_tip = R8::Rules::R8RulesEvaluator::CoachingTip(sparse_eval);
    Expect(sparse_tip.find("All 2 spurs landed on the beat") != std::string::npos &&
        sparse_tip.find("not while the bull is in the air") == std::string::npos,
        "100%-accurate low-coverage spurring coaches frequency rather than airborne taps");

    // Coaching clamps available points to the bull + 2.5 cap headroom.
    auto mid_bull = t;
    mid_bull.peak_bull_pitch_rate_radps = 1.6;
    mid_bull.sum_bull_pitch_rate_radps = 960 * 0.55;
    mid_bull.peak_bull_clearance_m = 0.14;
    mid_bull.sum_bull_clearance_m = 960 * 0.03;
    mid_bull.peak_bull_yaw_rate_radps = 1.9;
    mid_bull.sum_bull_roll_yaw_activity = 960 * 0.9;
    mid_bull.peak_bull_accel_g = 1.3;
    mid_bull.sum_bull_accel_g = 960 * 0.475;
    mid_bull.distinct_bull_action_mask = 0x7;
    const auto mid_eval = R8::Rules::R8RulesEvaluator::Evaluate(clock, events, {}, mid_bull);
    const std::string mid_tip = R8::Rules::R8RulesEvaluator::CoachingTip(mid_eval);
    Expect(mid_tip.find("+3.0") != std::string::npos && mid_tip.find("+4.5") == std::string::npos,
        "coaching clamps available rhythm points to bull-cap headroom");

    // HandReleaseBeforeHorn separates explicit grip release from force overload / spur pull-off.
    R8::Core::R8RideClock early_clock(cc);
    for (int i = 0; i < 360; ++i)
    {
        early_clock.Advance();
    }
    R8::Core::RideEvent hand_ev{};
    hand_ev.event_id = 2;
    hand_ev.time.tick = 360;
    hand_ev.type = R8::Core::RideEventType::HandRelease;
    hand_ev.rule_effect = R8::Core::RuleEffect::Disqualify;

    R8::Rules::RideScoreTelemetry explicit_rel{};
    explicit_rel.ticks_observed = 360;
    explicit_rel.grip_overloaded = false;
    const auto explicit_eval = R8::Rules::R8RulesEvaluator::Evaluate(early_clock, {hand_ev}, {}, explicit_rel);
    Expect(R8::Rules::R8RulesEvaluator::CoachingTip(explicit_eval).find("Keep holding grip") != std::string::npos,
        "explicit hand release coaches holding grip");

    R8::Rules::RideScoreTelemetry overload_rel{};
    overload_rel.ticks_observed = 360;
    overload_rel.grip_overloaded = true;
    const auto overload_eval = R8::Rules::R8RulesEvaluator::Evaluate(early_clock, {hand_ev}, {}, overload_rel);
    const std::string overload_tip = R8::Rules::R8RulesEvaluator::CoachingTip(overload_eval);
    Expect(overload_tip.find("overloaded") != std::string::npos &&
        overload_tip.find("Keep holding grip") == std::string::npos,
        "force-overloaded rope break explains overload rather than blaming release");

    overload_rel.last_spur_s = 2.85;
    overload_rel.last_spur_off_beat = true;
    const auto spur_overload_eval = R8::Rules::R8RulesEvaluator::Evaluate(early_clock, {hand_ev}, {}, overload_rel);
    Expect(R8::Rules::R8RulesEvaluator::CoachingTip(spur_overload_eval).find("mid-cycle") != std::string::npos,
        "force-overloaded rope break right after an off-beat spur names mid-cycle spurring");
}

void TestSpurDefectsRegression()
{
    auto base = Load("PracticeBull_00");
    base.bull_seed = 1;

    // Defect 1: clamping legs from 0 -> 1 on ride start must never fire a phantom spur stroke.
    {
        R8::Sim::R8RideSimulation sim;
        sim.Begin(base);
        for (int i = 0; i < 51 && sim.IsActive(); ++i)
        {
            R8::Core::RideInputCommand in{};
            in.grip_request = 1.0F;
            in.pelvis_lateral = static_cast<float>(-(4.0 * sim.Dynamics().RiderLeanRad() + sim.Dynamics().RiderLeanVelRadps()));
            in.pelvis_fore_aft = static_cast<float>(-(4.0 * sim.Dynamics().RiderPitchRad() + sim.Dynamics().RiderPitchVelRadps()));
            if (i < 24)
            {
                in.leg_squeeze = 0.0F;
            }
            else if (i < 48)
            {
                in.leg_squeeze = 1.0F;
            }
            else if (i < 50)
            {
                in.leg_squeeze = 0.0F;
            }
            else
            {
                in.leg_squeeze = 1.0F;
            }
            sim.Step(in);
            if (i == 47)
            {
                Expect(sim.ScoreTelemetry().spurs_total == 0 && sim.ScoreTelemetry().last_spur_s < 0.0,
                    "initial leg clamp from 0 to 1 never fires a phantom spur stroke");
            }
        }
        Expect(sim.ScoreTelemetry().spurs_total == 1,
            "squeeze -> release (2 ticks) -> re-drive fires exactly one spur stroke");
    }

    // Defects 2, 3 & 4: exact 18-tick (150 ms) lag boundary, 1-credit-per-landing cap, and horn-window cleanup.
    {
        R8::Sim::R8RideSimulation sim;
        sim.Begin(base);
        std::uint64_t td1_tick = 0;
        std::uint64_t td2_tick = 0;
        bool checked_td1_lag = false;
        bool checked_td2_farm = false;
        while (sim.IsActive())
        {
            const std::uint64_t next_tick = sim.Clock().Tick() + 1;
            R8::Core::RideInputCommand in{};
            in.grip_request = 1.0F;
            in.leg_squeeze = 1.0F;
            in.pelvis_lateral = static_cast<float>(-(4.0 * sim.Dynamics().RiderLeanRad() + sim.Dynamics().RiderLeanVelRadps()));
            in.pelvis_fore_aft = static_cast<float>(-(4.0 * sim.Dynamics().RiderPitchRad() + sim.Dynamics().RiderPitchVelRadps()));

            if (td1_tick > 0 && (next_tick == td1_tick + 16 || next_tick == td1_tick + 17))
            {
                in.leg_squeeze = 0.0F;
            }
            else if (td2_tick > 0 && next_tick >= td2_tick + 1 && next_tick <= td2_tick + 12)
            {
                const std::uint64_t off = next_tick - td2_tick;
                in.leg_squeeze = (off % 3 == 0) ? 1.0F : 0.0F;
            }
            else if (next_tick == 952 || next_tick == 953)
            {
                in.leg_squeeze = 0.0F;
            }

            sim.Step(in);

            if (td1_tick == 0 && sim.ScoreTelemetry().front_touchdowns >= 1)
            {
                td1_tick = sim.Clock().Tick();
            }
            if (td1_tick > 0 && sim.Clock().Tick() == td1_tick + 18 && sim.ScoreTelemetry().front_touchdowns == 1)
            {
                checked_td1_lag = true;
                Expect(sim.ScoreTelemetry().spurs_on_time == 1 && !sim.ScoreTelemetry().last_spur_off_beat,
                    "exact 18-tick (150 ms) lag stroke counts on-beat and clears last_spur_off_beat");
            }
            if (td2_tick == 0 && sim.ScoreTelemetry().front_touchdowns >= 2)
            {
                td2_tick = sim.Clock().Tick();
            }
            if (td2_tick > 0 && sim.Clock().Tick() == td2_tick + 12)
            {
                checked_td2_farm = true;
                Expect(sim.ScoreTelemetry().spurs_on_time <= sim.ScoreTelemetry().front_touchdowns,
                    "fluttering multiple strokes on one landing credits at most once per landing");
            }
        }
        Expect(sim.Evaluation().qualified && checked_td1_lag && checked_td2_farm,
            "spur defect regression ride qualified and reached all boundary checkpoints");
        std::uint32_t on_moments = 0;
        std::uint32_t off_moments = 0;
        for (const auto& m : sim.Moments())
        {
            if (m.kind == R8::Sim::RideMomentKind::SpurOnBeat)
            {
                ++on_moments;
            }
            else if (m.kind == R8::Sim::RideMomentKind::SpurOffBeat)
            {
                ++off_moments;
            }
        }
        Expect(sim.Evaluation().breakdown.spurs_on_time == on_moments,
            "spurs_on_time matches SpurOnBeat moments");
        Expect(sim.Evaluation().breakdown.spurs_total == on_moments + off_moments,
            "qualified ride backs out unresolved horn-window pending strokes from spurs_total");
        Expect(sim.Evaluation().breakdown.spurs_on_time <= sim.Evaluation().breakdown.front_touchdowns,
            "on-beat spur credits never exceed front touchdowns");
    }
}

void TestMomentFeed()
{
    auto base = Load("Tombstone_03");
    base.bull_seed = 6;
    R8::Sim::R8RideSimulation sim;
    sim.Begin(base);
    while (sim.IsActive())
    {
        R8::Core::RideInputCommand in{};
        in.grip_request = 1.0F;
        in.leg_squeeze = 1.0F;
        in.pelvis_lateral = static_cast<float>(-(4.0 * sim.Dynamics().RiderLeanRad() + sim.Dynamics().RiderLeanVelRadps()));
        in.pelvis_fore_aft = static_cast<float>(-(4.0 * sim.Dynamics().RiderPitchRad() + sim.Dynamics().RiderPitchVelRadps()));
        sim.Step(in);
    }
    const auto& m = sim.Moments();
    Expect(!m.empty(), "a Tombstone ride produces live moments");
    for (std::size_t i = 1; i < m.size(); ++i)
    {
        Expect(m[i].sim_time_s >= m[i - 1].sim_time_s - 1e-9, "moments are in time order");
    }
    bool kick = false;
    bool horn = false;
    for (const auto& x : m)
    {
        kick = kick || x.kind == R8::Sim::RideMomentKind::BigKick;
        horn = horn || x.kind == R8::Sim::RideMomentKind::Horn;
    }
    Expect(kick, "Tombstone throws at least one BIG KICK");
    Expect(sim.Evaluation().qualified && horn, "ace qualifies on Tombstone seed 6 and emits HORN moment");
    Expect(sim.Evaluation().breakdown.front_touchdowns >= 6, "an 8 s ride has at least 6 front-end landings to spur on");
}
} // namespace

int main()
{
    TestSkillShowsInTheMarks();
    TestBullsAreDistinct();
    TestSpurringOnTheBeatPays();
    TestSpurringIsRisky();
    TestOffBeatThrowIsExplained();
    TestCardAndCapDirectly();
    TestSpurDefectsRegression();
    TestMomentFeed();
    if (failures != 0)
    {
        std::cerr << failures << " scoring test failure(s)\n";
        return 1;
    }
    std::cout << "ScoringTests: all checks passed\n";
    return 0;
}
