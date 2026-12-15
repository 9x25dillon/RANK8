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
// Strokes on a fixed 0.37 s clock, unrelated to the bull: should mostly miss the beat.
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
    // A rider who spurs only mid-cycle and is thrown is told why.
    auto base = Load("Sidewinder_02");
    int explained = 0;
    int thrown_after_spur = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed)
    {
        const auto e = R8EventNight::RideScriptedEvaluation(kAceWildSpur, base, seed, seed * 13U);
        if (!e.qualified && e.breakdown.last_spur_s >= 0.0 && e.official_time_s - e.breakdown.last_spur_s <= 0.5)
        {
            ++thrown_after_spur;
            explained += R8::Rules::R8RulesEvaluator::CoachingTip(e).find(" spur") != std::string::npos ? 1 : 0;
        }
    }
    Expect(thrown_after_spur > 0, "scattered spurring on Sidewinder gets a rider thrown right after a stroke");
    Expect(explained == thrown_after_spur, "every throw right after a stroke is explained as such");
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
    Expect(horn == sim.Evaluation().qualified, "HORN moment exactly when the ride qualifies");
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
    TestMomentFeed();
    if (failures != 0)
    {
        std::cerr << failures << " scoring test failure(s)\n";
        return 1;
    }
    std::cout << "ScoringTests: all checks passed\n";
    return 0;
}
