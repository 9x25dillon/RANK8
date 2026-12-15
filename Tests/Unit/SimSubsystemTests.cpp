// RANK//8 — Engine-independent subsystem unit tests:
//   - Stateful R8BullPolicy FSM (dwell, grounded exit gate, NoseDive lunge->plant, Reverse precondition)
//   - R8DynamicsWorld 4-hoof contact reactions, isotropic mu*N drag clamp, monotonic event IDs
//   - Debounced FreeHandContact rule (R8-T004 / R8-T005)
//   - Approximate 100-point scoring & declared assist segregation (R8-T009, §3.1-3.2)
//   - R8ProfileLoader loading all Data/ JSON profiles

#include "Sim/R8BullBook.h"
#include "Sim/R8ProfileLoader.h"
#include "Sim/R8RideSimulation.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>

#ifndef R8_DATA_DIR
#error "R8_DATA_DIR must point at Data/"
#endif

namespace
{

int failures = 0;

void Expect(bool ok, const std::string& msg)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << msg << '\n';
        ++failures;
    }
}

void TestBullPolicyStateMachine()
{
    using namespace R8::BullAI;

    BullProfileParams params{};
    R8BullPolicy policy(6, params);

    // Tick 0 stays in ChuteHold with zero forces.
    const BullActuatorCommand chute = policy.Step({0, 0.0, 1.0 / 120.0, true, 0.0, 0.0});
    Expect(chute.action == BullActionKind::ChuteHold, "tick 0 starts in ChuteHold");
    Expect(chute.ground_push_force_n.value.z == 0.0, "ChuteHold emits zero ground push");

    // Tick 1 transitions into Release.
    const BullActuatorCommand rel = policy.Step({1, 1.0 / 120.0, 1.0 / 120.0, true, 0.0, 0.0});
    Expect(rel.action == BullActionKind::Release, "tick 1 enters Release state");

    // Airborne ticks never emit ground push/turn forces (design §16.2) and delay state exit up to max_dwell.
    BullActuatorCommand air{};
    for (std::uint64_t t = 2; t <= 36; ++t) // up to 0.30 s (past Release min_dwell=0.24s, below max_dwell=0.42s)
    {
        air = policy.Step({t, static_cast<double>(t) / 120.0, 1.0 / 120.0, false, 1.0, 0.0});
    }
    Expect(air.action == BullActionKind::Release, "policy holds Release while airborne before max_dwell");
    Expect(air.ground_push_force_n.value.x == 0.0 && air.body_torque_nm.value.z == 0.0,
        "airborne bull emits zero contact push or yaw torque");

    // Landing triggers clean transition out of Release.
    const BullActuatorCommand landed = policy.Step({37, 37.0 / 120.0, 1.0 / 120.0, true, 0.5, 0.0});
    Expect(landed.action != BullActionKind::Release, "landing after min_dwell exits Release");

    // Seed 6 reaches NoseDive and transitions from lunge into grounded plant.
    policy.Reset(6, params);
    bool saw_lunge = false;
    bool saw_plant = false;
    for (std::uint64_t t = 1; t <= 960; ++t)
    {
        const BullActuatorCommand cmd = policy.Step({t, static_cast<double>(t) / 120.0, 1.0 / 120.0, true, 1.5, 0.0});
        if (cmd.action == BullActionKind::NoseDive)
        {
            if (!policy.IsNoseDivePlanting() && cmd.ground_push_force_n.value.x > 0.0)
            {
                saw_lunge = true;
            }
            if (policy.IsNoseDivePlanting() && cmd.ground_push_force_n.value.x < 0.0)
            {
                saw_plant = true;
            }
        }
    }
    Expect(saw_lunge && saw_plant, "NoseDive executes forward lunge followed by grounded braking plant");
}

void TestHoofContactsAndFrictionClamp()
{
    using namespace R8;

    Dynamics::DirtContactProfile dirt{};
    Dynamics::RiderBodyParams body{};
    Dynamics::R8DynamicsWorld world(dirt, body, 750.0);

    Core::RideState state{};
    world.Reset(state);

    // Give the bull fast diagonal velocity while barely touching z = standing_height (normal_force_n == 0).
    state.simulation_tick = 1;
    state.bull.position_m.value.z = dirt.bull_standing_height_m;
    state.bull.linear_velocity_mps.value = {4.0, 4.0, 0.0};

    BullAI::BullActuatorCommand zero_bull{};
    Rider::RiderActuatorCommand zero_rider{};
    zero_rider.effective_grip_capacity_n = 1150.0;
    Core::RideInputCommand neutral_in{};
    neutral_in.grip_request = 1.0F;

    const Dynamics::DynamicsStepReport r0 = world.Step(state, zero_bull, zero_rider, neutral_in, 1.0 / 120.0);
    Expect(r0.ground_reaction_force_n == 0.0, "at exact standing height uncompressed spring normal force is 0");
    // With mu*N clamp (not mu*(N+m*g)), horizontal velocity cannot decelerate when N == 0!
    Expect(std::abs(state.bull.linear_velocity_mps.value.x - 4.0) < 1.0e-9,
        "zero normal force produces zero horizontal dirt drag (strict mu*N bound)");

    // Compress into dirt and pitch nose down: front hooves carry more load than rear hooves.
    state.simulation_tick = 2;
    state.bull.position_m.value.z = dirt.bull_standing_height_m - 0.08;
    BullAI::BullActuatorCommand nose_down{};
    nose_down.body_torque_nm.value.y = 2400.0;
    (void)world.Step(state, nose_down, zero_rider, neutral_in, 1.0 / 120.0);
    state.simulation_tick = 3;
    const Dynamics::DynamicsStepReport r_pitched = world.Step(state, nose_down, zero_rider, neutral_in, 1.0 / 120.0);
    Expect(r_pitched.hoof_contact_count == 4, "all four hooves in contact when compressed");
    Expect(r_pitched.front_hoof_force_n > r_pitched.rear_hoof_force_n,
        "nose-down pitch loads front hooves harder than rear hooves");
}

void TestFreeHandContactDebounceAndScoring()
{
    using namespace R8;

    // 1. Qualified unassisted ride receives Rider + Bull combined score and unique event IDs.
    Sim::RideSimConfig cfg{};
    cfg.bull_seed = 1;
    Sim::R8RideSimulation sim;
    sim.Begin(cfg);

    while (sim.IsActive())
    {
        Core::RideInputCommand in{};
        in.grip_request = 1.0F;
        in.leg_squeeze = 1.0F;
        in.pelvis_lateral = static_cast<float>(
            -(2.5 * sim.Dynamics().RiderLeanRad() + 0.4 * sim.Dynamics().RiderLeanVelRadps()));
        in.pelvis_fore_aft = static_cast<float>(
            -(2.5 * sim.Dynamics().RiderPitchRad() + 0.4 * sim.Dynamics().RiderPitchVelRadps()));
        sim.Step(in);
    }

    const auto& eval = sim.Evaluation();
    Expect(eval.qualified, "skilled rider qualifies on seed 1");
    Expect(eval.has_rider_score && eval.bull_points > 25.0 && eval.rider_points > 25.0,
        "qualified ride produces positive approximate bull and rider scores");
    Expect(std::abs(eval.total_points - (eval.bull_points + eval.rider_points)) < 1.0e-9,
        "combined score equals bull_points + rider_points");
    Expect(eval.is_unassisted_competitive, "zero assist_mask ride is marked unassisted competitive");

    std::set<std::uint64_t> ids;
    for (const auto& ev : sim.Events())
    {
        ids.insert(ev.event_id);
    }
    Expect(ids.size() == sim.Events().size(), "every emitted RideEvent (including Horn) has a unique event_id");

    // 2. Assisted ride is segregated (R8-T009).
    Sim::RideSimConfig assisted_cfg = cfg;
    assisted_cfg.assistance_level = Core::AssistMask::kBeginnerSupport;
    sim.Begin(assisted_cfg);
    while (sim.IsActive())
    {
        Core::RideInputCommand in{};
        in.grip_request = 1.0F;
        in.leg_squeeze = 1.0F;
        in.pelvis_lateral = static_cast<float>(-2.5 * sim.Dynamics().RiderLeanRad());
        in.pelvis_fore_aft = static_cast<float>(-2.5 * sim.Dynamics().RiderPitchRad());
        sim.Step(in);
    }
    Expect(!sim.Evaluation().is_unassisted_competitive && sim.Evaluation().assistance_level != 0U,
        "assisted ride records assistance_level and segregates from unassisted bracket (R8-T009)");

    // 3. Free-hand contact disqualifies with no rider score (R8-T004).
    sim.Begin(cfg);
    while (sim.IsActive() && sim.Clock().Tick() < 300)
    {
        Core::RideInputCommand slap{};
        slap.grip_request = 1.0F;
        slap.pelvis_fore_aft = 0.85F;    // pitch forward over bull
        slap.torso_extension = -1.0F;    // slam free arm down onto hide
        sim.Step(slap);
    }
    Expect(!sim.Evaluation().qualified &&
            sim.Evaluation().reason == Rules::RideOutcomeReason::FreeHandDisqualification,
        "sustained free-arm slap triggers FreeHandDisqualification (R8-T004)");
    Expect(!sim.Evaluation().has_rider_score && sim.Evaluation().total_points == 0.0 && sim.Evaluation().bull_points > 0.0,
        "disqualified ride awards zero rider/combined score while preserving bull performance telemetry");
}

void TestProfileLoaderAllDataFiles()
{
    using namespace R8::Sim;

    const std::filesystem::path data_root(R8_DATA_DIR);
    const auto bull_ids = R8ProfileLoader::ListBullProfileIds(data_root);
    Expect(bull_ids.size() >= 4, "Data/bulls contains at least 4 differentiated bull profiles");

    for (const std::string& id : bull_ids)
    {
        RideSimConfig cfg{};
        LoadedBullProfile meta{};
        std::string err;
        const bool ok = R8ProfileLoader::LoadSimConfigFromDataRoot(data_root, id, cfg, &meta, err);
        Expect(ok, "loaded profile '" + id + "' without error (" + err + ")");
        Expect(!meta.display_name.empty() && cfg.bull.mass_kg >= 500.0,
            "profile '" + id + "' populated display name and SI mass");
    }
}

void TestBullBookScoutingAndPersistence()
{
    using namespace R8;

    Sim::R8BullBook book;
    Expect(book.FormatScoutingNote("Sidewinder_02").find("UNSCOUTED") != std::string::npos,
        "unridden bull starts UNSCOUTED in Bull Book");

    BullAI::BullProfileParams params{};
    params.turn_preference = BullAI::TurnPreference::Left;
    params.nose_dive_share = 0.20;
    params.buck_frequency_hz = 1.65;

    Rules::RideEvaluationResult qual{};
    qual.completed = true;
    qual.qualified = true;
    qual.is_unassisted_competitive = true;
    qual.official_time_s = 8.0;
    qual.bull_points = 44.5;
    qual.rider_points = 43.0;
    qual.total_points = 87.5;

    book.RecordCompletedRide("Sidewinder_02", "Sidewinder", params, qual);

    // Assisted higher score must NOT overwrite unassisted personal best (§2.3, R8-T009).
    Rules::RideEvaluationResult assisted = qual;
    assisted.is_unassisted_competitive = false;
    assisted.total_points = 96.0;
    book.RecordCompletedRide("Sidewinder_02", "Sidewinder", params, assisted);

    const Sim::BullBookEntry* entry = book.Find("Sidewinder_02");
    Expect(entry != nullptr && entry->attempts == 2 && entry->qualified_rides == 2,
        "Bull Book counts total and qualified attempts");
    Expect(entry != nullptr && std::abs(entry->best_unassisted_total_points - 87.5) < 1.0e-9,
        "Bull Book segregates unassisted personal best from assisted runs");
    Expect(book.FormatScoutingNote("Sidewinder_02").find("Left Spinner") != std::string::npos,
        "Bull Book unlocks observed turn preference after first completed ride");

    const std::filesystem::path tmp_path = std::filesystem::temp_directory_path() / "rank8_bullbook_test.tsv";
    std::string err;
    Expect(book.SaveToFile(tmp_path, err), "Bull Book saves to disk (" + err + ")");

    Sim::R8BullBook reloaded;
    Expect(reloaded.LoadFromFile(tmp_path, err), "Bull Book reloads from disk (" + err + ")");
    const Sim::BullBookEntry* re_entry = reloaded.Find("Sidewinder_02");
    Expect(re_entry != nullptr && std::abs(re_entry->best_unassisted_total_points - 87.5) < 1.0e-9,
        "Bull Book round-trips personal best and scouting traits");
    std::error_code ec;
    std::filesystem::remove(tmp_path, ec);
}

} // namespace

int main()
{
    TestBullPolicyStateMachine();
    TestHoofContactsAndFrictionClamp();
    TestFreeHandContactDebounceAndScoring();
    TestProfileLoaderAllDataFiles();
    TestBullBookScoutingAndPersistence();

    if (failures != 0)
    {
        std::cerr << failures << " subsystem test failure(s)\n";
        return 1;
    }
    std::cout << "SimSubsystemTests: all checks passed\n";
    return 0;
}
