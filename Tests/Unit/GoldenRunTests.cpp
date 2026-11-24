// RANK//8 — R8-014 golden runs against the authoritative F0 simulation.
//
// Each scenario drives R8::Sim::R8RideSimulation (the same class the Unreal
// session component steps) with a scripted rider and compares the outcome,
// the full event stream and a few state checkpoints with a checked-in
// golden file under Tests/GoldenRuns/.
//
//   rank8_golden_tests            compare against the goldens
//   rank8_golden_tests --update   rewrite the goldens (review the diff!)
//
// Events and outcomes must match exactly. Checkpoint values allow 1e-6 so a
// different compiler's last-bit rounding does not fail the suite, while any
// real change in the dynamics still does.

#include "Sim/R8RideSimulation.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifndef R8_GOLDEN_DIR
#error "R8_GOLDEN_DIR must point at Tests/GoldenRuns"
#endif

namespace
{

using R8::Core::RideInputCommand;
using R8::Sim::R8RideSimulation;

int failures = 0;

void Fail(const std::string& message)
{
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

// ---------------------------------------------------------------------------
// Scripted riders. `t` is the time the upcoming tick will reach.

using RiderPolicy = std::function<RideInputCommand(const R8RideSimulation&, double t)>;

/** Competent rider: squeezes and counter-steers lean and pitch against angle and rate. */
RideInputCommand FeedbackRider(const R8RideSimulation& sim)
{
    RideInputCommand in{};
    in.grip_request = 1.0F;
    in.leg_squeeze = 1.0F;
    in.pelvis_lateral = static_cast<float>(
        -(2.0 * sim.Dynamics().RiderLeanRad() + 0.3 * sim.Dynamics().RiderLeanVelRadps()));
    in.pelvis_fore_aft = static_cast<float>(
        -(2.0 * sim.Dynamics().RiderPitchRad() + 0.3 * sim.Dynamics().RiderPitchVelRadps()));
    return in;
}

/**
 * Human-paced rider who camps forward over the rope: counter-steers on what it
 * saw 0.2 s ago, with full forward posture held on top. Stateful, so each
 * Scenarios() call builds a fresh one.
 */
RiderPolicy ForwardCampingRider()
{
    struct Seen
    {
        double lean, lean_vel, pitch, pitch_vel;
    };
    auto history = std::make_shared<std::deque<Seen>>();
    return [history](const R8RideSimulation& sim, double) {
        constexpr std::size_t kDelayTicks = 24;
        const auto& d = sim.Dynamics();
        history->push_back({d.RiderLeanRad(), d.RiderLeanVelRadps(), d.RiderPitchRad(), d.RiderPitchVelRadps()});
        RideInputCommand in{};
        in.grip_request = 1.0F;
        in.leg_squeeze = 1.0F;
        in.pelvis_fore_aft = 1.0F;
        if (history->size() > kDelayTicks)
        {
            const Seen& o = (*history)[history->size() - 1 - kDelayTicks];
            in.pelvis_lateral = static_cast<float>(-(2.0 * o.lean + 0.3 * o.lean_vel));
            in.pelvis_fore_aft = static_cast<float>(1.0 - (2.0 * o.pitch + 0.3 * o.pitch_vel));
            history->pop_front();
        }
        return in;
    };
}

struct Scenario
{
    const char* name;
    const char* description;
    std::uint64_t bull_seed;
    RiderPolicy policy;
};

std::vector<Scenario> Scenarios()
{
    return {
        {"qualify", "Feedback rider squeezes and counter-leans for the full eight seconds.", 1,
            [](const R8RideSimulation& sim, double) { return FeedbackRider(sim); }},

        {"immediate_slip", "Rider throws weight hard right with no leg squeeze from the gate.", 1,
            [](const R8RideSimulation&, double) {
                RideInputCommand in{};
                in.grip_request = 1.0F;
                in.pelvis_lateral = 1.0F;
                return in;
            }},

        {"hand_release", "Feedback rider opens the riding hand at 2.0 s.", 1,
            [](const R8RideSimulation& sim, double t) {
                RideInputCommand in = FeedbackRider(sim);
                if (t >= 2.0)
                {
                    in.grip_request = 0.0F;
                }
                return in;
            }},

        {"fore_aft_slip", "Rider squeezes and balances sideways but never corrects fore-aft.", 1,
            [](const R8RideSimulation& sim, double) {
                RideInputCommand in = FeedbackRider(sim);
                in.pelvis_fore_aft = 0.0F;
                return in;
            }},

        {"nose_dive_over_front", "Human-paced rider camping forward is thrown over the front by a nose-dive plant.", 6,
            ForwardCampingRider()},

        {"late_slip", "Feedback rider stops squeezing and correcting at 6.5 s.", 1,
            [](const R8RideSimulation& sim, double t) {
                RideInputCommand in = FeedbackRider(sim);
                if (t >= 6.5)
                {
                    in.leg_squeeze = 0.0F;
                    in.pelvis_lateral = 0.0F;
                }
                return in;
            }},
    };
}

// ---------------------------------------------------------------------------
// Running and summarising.

struct Checkpoint
{
    std::uint64_t tick{};
    double lean_rad{};
    double pitch_rad{};
    double bull_z_m{};
    double grip_load_n{};
};

struct RunRecord
{
    std::vector<RideInputCommand> inputs;
    std::vector<R8::Core::RideState> states;
    std::vector<Checkpoint> checkpoints;
    R8::Rules::RideEvaluationResult evaluation;
    std::vector<R8::Core::RideEvent> events;
    double final_lean_rad{};
    double final_pitch_rad{};
};

constexpr std::uint64_t kCheckpointEvery = 60; // every 0.5 s at 120 Hz
constexpr std::uint64_t kTickLimit = 2000;     // guard against a ride that never ends

RunRecord Run(std::uint64_t bull_seed, const std::function<RideInputCommand(const R8RideSimulation&, std::uint64_t)>& next_input)
{
    R8::Sim::RideSimConfig config;
    config.bull_seed = bull_seed;

    R8RideSimulation sim;
    sim.Begin(config);

    RunRecord record;
    while (sim.IsActive() && sim.Clock().Tick() < kTickLimit)
    {
        const R8::Sim::RideStepResult step = sim.Step(next_input(sim, sim.Clock().Tick() + 1));
        record.inputs.push_back(step.input);
        record.states.push_back(sim.State());

        const std::uint64_t tick = sim.Clock().Tick();
        if (tick % kCheckpointEvery == 0 || step.completed_this_step)
        {
            record.checkpoints.push_back(
                {tick, sim.Dynamics().RiderLeanRad(), sim.Dynamics().RiderPitchRad(), sim.State().bull.position_m.value.z,
                    sim.State().grip_load_n});
        }
    }
    if (sim.IsActive())
    {
        Fail("ride did not finish within the tick limit");
    }

    record.evaluation = sim.Evaluation();
    record.events = sim.Events();
    record.final_lean_rad = sim.Dynamics().RiderLeanRad();
    record.final_pitch_rad = sim.Dynamics().RiderPitchRad();
    return record;
}

RunRecord RunScenario(const Scenario& scenario)
{
    return Run(scenario.bull_seed, [&](const R8RideSimulation& sim, std::uint64_t next_tick) {
        return scenario.policy(sim, sim.Clock().TimeSecondsAt(next_tick));
    });
}

const char* ReasonName(R8::Rules::RideOutcomeReason reason)
{
    using R8::Rules::RideOutcomeReason;
    switch (reason)
    {
    case RideOutcomeReason::InProgress: return "InProgress";
    case RideOutcomeReason::QualifiedEightSeconds: return "QualifiedEightSeconds";
    case RideOutcomeReason::HandReleaseBeforeHorn: return "HandReleaseBeforeHorn";
    case RideOutcomeReason::FreeHandDisqualification: return "FreeHandDisqualification";
    case RideOutcomeReason::RiderGroundContactBeforeHorn: return "RiderGroundContactBeforeHorn";
    }
    return "Unknown";
}

const char* EventTypeName(R8::Core::RideEventType type)
{
    using R8::Core::RideEventType;
    switch (type)
    {
    case RideEventType::ChuteExit: return "ChuteExit";
    case RideEventType::HandRelease: return "HandRelease";
    case RideEventType::FreeHandContact: return "FreeHandContact";
    case RideEventType::RiderGroundContact: return "RiderGroundContact";
    case RideEventType::Horn: return "Horn";
    case RideEventType::Diagnostic: return "Diagnostic";
    }
    return "Unknown";
}

const char* FallName(R8::Core::RideFallDirection fall)
{
    using R8::Core::RideFallDirection;
    switch (fall)
    {
    case RideFallDirection::None: return "None";
    case RideFallDirection::Left: return "Left";
    case RideFallDirection::Right: return "Right";
    case RideFallDirection::Forward: return "Forward";
    case RideFallDirection::Back: return "Back";
    }
    return "Unknown";
}

const char* EffectName(R8::Core::RuleEffect effect)
{
    using R8::Core::RuleEffect;
    switch (effect)
    {
    case RuleEffect::None: return "None";
    case RuleEffect::Disqualify: return "Disqualify";
    case RuleEffect::Qualify: return "Qualify";
    case RuleEffect::Review: return "Review";
    }
    return "Unknown";
}

/** Exact-match part of a golden: outcome and event stream. */
std::vector<std::string> ExactLines(const Scenario& scenario, const RunRecord& run)
{
    std::vector<std::string> lines;
    char buffer[256];
    lines.push_back(std::string("scenario ") + scenario.name);
    std::snprintf(buffer, sizeof(buffer), "bull_seed %llu", static_cast<unsigned long long>(scenario.bull_seed));
    lines.emplace_back(buffer);
    lines.push_back(std::string("qualified ") + (run.evaluation.qualified ? "1" : "0"));
    lines.push_back(std::string("reason ") + ReasonName(run.evaluation.reason));
    std::snprintf(buffer, sizeof(buffer), "official_tick %llu", static_cast<unsigned long long>(run.evaluation.official_tick));
    lines.emplace_back(buffer);
    lines.push_back("diagnosis " + run.evaluation.diagnosis);
    for (const R8::Core::RideEvent& ev : run.events)
    {
        std::snprintf(buffer, sizeof(buffer), "event id=%llu tick=%llu order=%u type=%s effect=%s fall=%s",
            static_cast<unsigned long long>(ev.event_id),
            static_cast<unsigned long long>(ev.time.tick),
            ev.sub_tick_order,
            EventTypeName(ev.type),
            EffectName(ev.rule_effect),
            FallName(ev.fall_direction));
        lines.emplace_back(buffer);
    }
    return lines;
}

std::string CheckpointLine(const Checkpoint& cp)
{
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer), "checkpoint tick=%llu lean_rad=%.9f pitch_rad=%.9f bull_z_m=%.9f grip_load_n=%.6f",
        static_cast<unsigned long long>(cp.tick), cp.lean_rad, cp.pitch_rad, cp.bull_z_m, cp.grip_load_n);
    return buffer;
}

bool ParseCheckpoint(const std::string& line, Checkpoint& out)
{
    unsigned long long tick = 0;
    if (std::sscanf(line.c_str(), "checkpoint tick=%llu lean_rad=%lf pitch_rad=%lf bull_z_m=%lf grip_load_n=%lf",
            &tick, &out.lean_rad, &out.pitch_rad, &out.bull_z_m, &out.grip_load_n) != 5)
    {
        return false;
    }
    out.tick = tick;
    return true;
}

std::string GoldenPath(const Scenario& scenario)
{
    return std::string(R8_GOLDEN_DIR) + "/" + scenario.name + ".golden";
}

void WriteGolden(const Scenario& scenario, const RunRecord& run)
{
    std::ofstream out(GoldenPath(scenario));
    out << "# RANK//8 golden run (R8-014): " << scenario.description << '\n';
    out << "# Regenerate with `rank8_golden_tests --update` and review the diff before committing.\n";
    for (const std::string& line : ExactLines(scenario, run))
    {
        out << line << '\n';
    }
    for (const Checkpoint& cp : run.checkpoints)
    {
        out << CheckpointLine(cp) << '\n';
    }
    std::cout << "updated " << GoldenPath(scenario) << '\n';
}

void CompareGolden(const Scenario& scenario, const RunRecord& run)
{
    std::ifstream in(GoldenPath(scenario));
    if (!in)
    {
        Fail(std::string(scenario.name) + ": missing golden " + GoldenPath(scenario) + " (run with --update)");
        return;
    }

    std::vector<std::string> golden_exact;
    std::vector<Checkpoint> golden_checkpoints;
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        if (line.rfind("checkpoint ", 0) == 0)
        {
            Checkpoint cp;
            if (!ParseCheckpoint(line, cp))
            {
                Fail(std::string(scenario.name) + ": unreadable golden line: " + line);
                return;
            }
            golden_checkpoints.push_back(cp);
        }
        else
        {
            golden_exact.push_back(line);
        }
    }

    const std::vector<std::string> actual_exact = ExactLines(scenario, run);
    const std::size_t exact_count = std::max(golden_exact.size(), actual_exact.size());
    for (std::size_t i = 0; i < exact_count; ++i)
    {
        const std::string expected = i < golden_exact.size() ? golden_exact[i] : "<missing>";
        const std::string actual = i < actual_exact.size() ? actual_exact[i] : "<missing>";
        if (expected != actual)
        {
            Fail(std::string(scenario.name) + ":\n  golden: " + expected + "\n  actual: " + actual);
        }
    }

    if (golden_checkpoints.size() != run.checkpoints.size())
    {
        Fail(std::string(scenario.name) + ": checkpoint count " + std::to_string(run.checkpoints.size()) +
            ", golden has " + std::to_string(golden_checkpoints.size()));
        return;
    }
    constexpr double kTolerance = 1.0e-6;
    for (std::size_t i = 0; i < run.checkpoints.size(); ++i)
    {
        const Checkpoint& g = golden_checkpoints[i];
        const Checkpoint& a = run.checkpoints[i];
        const bool same = g.tick == a.tick &&
            std::abs(g.lean_rad - a.lean_rad) <= kTolerance &&
            std::abs(g.pitch_rad - a.pitch_rad) <= kTolerance &&
            std::abs(g.bull_z_m - a.bull_z_m) <= kTolerance &&
            std::abs(g.grip_load_n - a.grip_load_n) <= kTolerance * std::max(1.0, std::abs(g.grip_load_n));
        if (!same)
        {
            Fail(std::string(scenario.name) + ":\n  golden: " + CheckpointLine(g) + "\n  actual: " + CheckpointLine(a));
        }
    }
}

// ---------------------------------------------------------------------------
// Fixed expectations: what each scenario is *for*. A golden regenerated after
// a tuning change must still tell the same story, or these fail.

void CheckScenarioIntent(const Scenario& scenario, const RunRecord& run)
{
    using R8::Rules::RideOutcomeReason;
    const std::string name = scenario.name;
    const double t = run.evaluation.official_time_s;
    const RideOutcomeReason reason = run.evaluation.reason;
    using R8::Core::RideFallDirection;
    const RideFallDirection fall = run.evaluation.fall_direction;
    if (reason == RideOutcomeReason::RiderGroundContactBeforeHorn && fall == RideFallDirection::None)
    {
        Fail(name + ": buck-off without a fall direction");
    }
    if (reason != RideOutcomeReason::RiderGroundContactBeforeHorn && fall != RideFallDirection::None)
    {
        Fail(name + ": fall direction set on a ride that was not a buck-off");
    }

    if (name == "qualify")
    {
        if (!run.evaluation.qualified || reason != RideOutcomeReason::QualifiedEightSeconds || run.evaluation.official_tick != 960)
        {
            Fail("qualify: expected a qualified ride at tick 960, got " + std::string(ReasonName(reason)));
        }
    }
    else if (name == "immediate_slip")
    {
        // The rider throws their weight right, so they must come off the right side.
        if (reason != RideOutcomeReason::RiderGroundContactBeforeHorn || t > 1.5 || fall != RideFallDirection::Right)
        {
            Fail("immediate_slip: expected a right-side buck-off inside 1.5 s, got " + std::string(ReasonName(reason)) +
                " (" + FallName(fall) + ") at " + std::to_string(t));
        }
    }
    else if (name == "hand_release")
    {
        // Grip opens from tick 240; the dynamics debounce a release over 3 ticks.
        if (reason != RideOutcomeReason::HandReleaseBeforeHorn || run.evaluation.official_tick != 242)
        {
            Fail("hand_release: expected HandReleaseBeforeHorn at tick 242, got " + std::string(ReasonName(reason)) +
                " at tick " + std::to_string(run.evaluation.official_tick));
        }
    }
    else if (name == "fore_aft_slip")
    {
        // Sideways balance is handled, so the fall has to come from the fore-aft axis.
        const bool fell_fore_aft = fall == RideFallDirection::Back || fall == RideFallDirection::Forward;
        if (reason != RideOutcomeReason::RiderGroundContactBeforeHorn || !fell_fore_aft)
        {
            Fail("fore_aft_slip: expected a fore-aft buck-off, got " + std::string(ReasonName(reason)) +
                " with lean " + std::to_string(run.final_lean_rad) + " pitch " + std::to_string(run.final_pitch_rad));
        }
    }
    else if (name == "nose_dive_over_front")
    {
        R8::BullAI::R8BullPolicy bull(scenario.bull_seed, R8::BullAI::BullProfileParams{});
        const bool bull_nose_diving =
            bull.EvaluateTick(run.evaluation.official_tick, t, true).action == R8::BullAI::BullActionKind::NoseDive;
        const bool fell_forward = fall == RideFallDirection::Forward;
        if (reason != RideOutcomeReason::RiderGroundContactBeforeHorn || !fell_forward || !bull_nose_diving)
        {
            Fail("nose_dive_over_front: expected a forward fall during a nose-dive, got " + std::string(ReasonName(reason)) +
                " pitch " + std::to_string(run.final_pitch_rad) + (bull_nose_diving ? "" : " (bull not nose-diving)"));
        }
    }
    else if (name == "late_slip")
    {
        if (reason != RideOutcomeReason::RiderGroundContactBeforeHorn || t < 6.5 || t >= 8.0 ||
            fall == RideFallDirection::Forward || fall == RideFallDirection::Back)
        {
            Fail("late_slip: expected a sideways buck-off between 6.5 s and the horn, got " + std::string(ReasonName(reason)) +
                " (" + FallName(fall) + ") at " + std::to_string(t));
        }
    }
}

// ---------------------------------------------------------------------------
// Same-seed replay: re-simulating the recorded input stream from the same
// seed must reproduce every tick of state and every event bit for bit.

bool SameState(const R8::Core::RideState& a, const R8::Core::RideState& b)
{
    auto same_body = [](const R8::Core::BodyState& x, const R8::Core::BodyState& y) {
        return x.position_m.value == y.position_m.value &&
            x.linear_velocity_mps.value == y.linear_velocity_mps.value &&
            x.angular_velocity_radps.value == y.angular_velocity_radps.value &&
            std::memcmp(&x.orientation, &y.orientation, sizeof(x.orientation)) == 0;
    };
    return a.simulation_tick == b.simulation_tick && a.phase == b.phase && same_body(a.bull, b.bull) &&
        same_body(a.rider, b.rider) && a.riding_hand_attached == b.riding_hand_attached &&
        a.grip_load_n == b.grip_load_n && a.grip_capacity_n == b.grip_capacity_n &&
        a.balance_error_rad == b.balance_error_rad && a.balance_pitch_rad == b.balance_pitch_rad;
}

bool SameEvents(const std::vector<R8::Core::RideEvent>& a, const std::vector<R8::Core::RideEvent>& b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        if (a[i].OrderingKey() != b[i].OrderingKey() || a[i].type != b[i].type || a[i].rule_effect != b[i].rule_effect ||
            a[i].impulse_n_s != b[i].impulse_n_s || a[i].fall_direction != b[i].fall_direction)
        {
            return false;
        }
    }
    return true;
}

void TestSameSeedReplay()
{
    for (const Scenario& scenario : Scenarios())
    {
        const RunRecord original = RunScenario(scenario);

        // Open-loop replay of the recorded inputs: no rider logic involved.
        const RunRecord replay = Run(scenario.bull_seed, [&](const R8RideSimulation&, std::uint64_t next_tick) {
            return next_tick - 1 < original.inputs.size() ? original.inputs[next_tick - 1] : RideInputCommand{};
        });

        if (replay.states.size() != original.states.size())
        {
            Fail(std::string("same_seed_replay/") + scenario.name + ": replay ran " + std::to_string(replay.states.size()) +
                " ticks, original " + std::to_string(original.states.size()));
            continue;
        }
        for (std::size_t i = 0; i < original.states.size(); ++i)
        {
            if (!SameState(original.states[i], replay.states[i]))
            {
                Fail(std::string("same_seed_replay/") + scenario.name + ": state diverged at tick " + std::to_string(i + 1));
                break;
            }
        }
        if (!SameEvents(original.events, replay.events) || original.evaluation.official_tick != replay.evaluation.official_tick)
        {
            Fail(std::string("same_seed_replay/") + scenario.name + ": events or outcome differ on replay");
        }
    }

    // The seed has to matter, or "same seed" proves nothing.
    const RunRecord seed1 = Run(1, [&](const R8RideSimulation& sim, std::uint64_t) { return FeedbackRider(sim); });
    const RunRecord seed2 = Run(2, [&](const R8RideSimulation& sim, std::uint64_t) { return FeedbackRider(sim); });
    bool diverged = seed1.states.size() != seed2.states.size();
    for (std::size_t i = 0; !diverged && i < seed1.states.size(); ++i)
    {
        diverged = seed1.states[i].bull.position_m.value != seed2.states[i].bull.position_m.value ||
            seed1.states[i].bull.angular_velocity_radps.value != seed2.states[i].bull.angular_velocity_radps.value;
    }
    if (!diverged)
    {
        Fail("same_seed_replay: bull seeds 1 and 2 produced identical bull motion");
    }
}

} // namespace

int main(int argc, char** argv)
{
    const bool update = argc > 1 && std::strcmp(argv[1], "--update") == 0;

    for (const Scenario& scenario : Scenarios())
    {
        const RunRecord run = RunScenario(scenario);
        CheckScenarioIntent(scenario, run);
        if (update)
        {
            WriteGolden(scenario, run);
        }
        else
        {
            CompareGolden(scenario, run);
        }
    }
    TestSameSeedReplay();

    if (failures != 0)
    {
        std::cerr << failures << " golden-run failure(s)\n";
        return 1;
    }
    std::cout << "RANK8 golden runs passed (" << Scenarios().size() << " scenarios + same-seed replay)\n";
    return 0;
}
