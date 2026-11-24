// RANK//8 — balance sweep: ride scripted rider archetypes against many bull
// seeds and report qualify rate and mean survival time.
//
//   rank8_balance_sweep [seeds=50] [key=value ...]
//   rank8_balance_sweep --check     assert the balance targets over 200 seeds (CTest)
//
// Overrides (all optional) let you try tuning without editing source:
//   squeeze=<leg_squeeze_damping_bonus>  lean_torque=<max_lean_torque_nm>
//   kp=<lean_kp_nm_per_rad>  kd=<lean_kd_nm_s_per_rad>  buck=<max_buck_force_n>
//   roll=<max_roll_torque_nm>  yaw=<max_yaw_torque_nm>  pitch_torque=<max_pitch_torque_nm>
//   vcouple=<pitch_vertical_coupling>  surge=<pitch_surge_coupling>
//   palpha=<pitch_bull_alpha_coupling>  pkp=<pitch_kp_nm_per_rad>
//
// Balance targets (see Docs/physics/balance.md):
//   none, squeeze_only           <= 2% qualify  (no degenerate wins)
//   ace                          >= 95% qualify (skill ceiling reachable)
//   expert                       >= 75% qualify (skill is rewarded)
//   ace > expert > human_200ms > slow_350ms > squeeze_only, and
//   expert > expert_no_legs      (squeeze helps, it doesn't carry)

#include "Sim/R8RideSimulation.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace
{
using R8::Core::RideInputCommand;
using R8::Sim::R8RideSimulation;

struct Observation
{
    double lean{};
    double lean_vel{};
    double pitch{};
    double pitch_vel{};
};

struct Archetype
{
    const char* name;
    double kp;            // counter-steer gain on lean / pitch angle
    double kd;            // counter-steer gain on lean / pitch rate
    float legs;           // held leg squeeze
    std::size_t delay;    // reaction delay in ticks (120 Hz)
};

const Archetype kArchetypes[] = {
    {"none", 0.0, 0.0, 0.0F, 0},
    {"squeeze_only", 0.0, 0.0, 1.0F, 0},
    {"ace", 4.0, 1.0, 1.0F, 0},
    {"expert", 2.0, 0.3, 1.0F, 0},
    {"expert_no_legs", 2.0, 0.3, 0.0F, 0},
    {"human_200ms", 2.0, 0.3, 1.0F, 24},
    {"slow_350ms", 2.0, 0.3, 1.0F, 42},
};

struct Result
{
    bool qualified{};
    double time_s{};
};

Result Ride(const Archetype& rider, std::uint64_t seed, const R8::Sim::RideSimConfig& base)
{
    R8::Sim::RideSimConfig config = base;
    config.bull_seed = seed;

    R8RideSimulation sim;
    sim.Begin(config);

    std::deque<Observation> seen;
    while (sim.IsActive())
    {
        seen.push_back({sim.Dynamics().RiderLeanRad(), sim.Dynamics().RiderLeanVelRadps(),
            sim.Dynamics().RiderPitchRad(), sim.Dynamics().RiderPitchVelRadps()});
        const Observation obs = seen.size() > rider.delay ? seen[seen.size() - 1 - rider.delay] : Observation{};
        if (seen.size() > rider.delay + 1)
        {
            seen.pop_front();
        }

        RideInputCommand in{};
        in.grip_request = 1.0F;
        in.leg_squeeze = rider.legs;
        // Same counter-steer on both axes: A/D against lean, W/S against pitch.
        in.pelvis_lateral = static_cast<float>(-(rider.kp * obs.lean + rider.kd * obs.lean_vel));
        in.pelvis_fore_aft = static_cast<float>(-(rider.kp * obs.pitch + rider.kd * obs.pitch_vel));
        sim.Step(in);
    }
    return {sim.Evaluation().qualified, sim.Evaluation().official_time_s};
}

bool ApplyOverride(R8::Sim::RideSimConfig& config, const char* arg)
{
    const char* eq = std::strchr(arg, '=');
    if (!eq)
    {
        return false;
    }
    const std::string key(arg, eq);
    char* end = nullptr;
    const double value = std::strtod(eq + 1, &end);
    if (end == eq + 1 || *end != '\0')
    {
        return false; // reject "kp=210 squeeze=15" passed as one argument, "kp=", "kp=abc"
    }
    if (key == "squeeze") config.rider.leg_squeeze_damping_bonus = value;
    else if (key == "lean_torque") config.rider.max_lean_torque_nm = value;
    else if (key == "kp") config.rider.lean_kp_nm_per_rad = value;
    else if (key == "kd") config.rider.lean_kd_nm_s_per_rad = value;
    else if (key == "buck") config.bull.max_buck_force_n = value;
    else if (key == "roll") config.bull.max_roll_torque_nm = value;
    else if (key == "yaw") config.bull.max_yaw_torque_nm = value;
    else if (key == "pitch_torque") config.bull.max_pitch_torque_nm = value;
    else if (key == "vcouple") config.rider_body.pitch_vertical_coupling = value;
    else if (key == "surge") config.rider_body.pitch_surge_coupling = value;
    else if (key == "palpha") config.rider_body.pitch_bull_alpha_coupling = value;
    else if (key == "pkp") config.rider.pitch_kp_nm_per_rad = value;
    else return false;
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    std::uint64_t seeds = 50;
    bool check = false;
    R8::Sim::RideSimConfig config;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--check") == 0)
        {
            check = true;
            seeds = 200;
            continue;
        }
        if (std::strchr(argv[i], '='))
        {
            if (!ApplyOverride(config, argv[i]))
            {
                std::fprintf(stderr, "unknown override: %s\n", argv[i]);
                return 2;
            }
        }
        else
        {
            seeds = std::strtoull(argv[i], nullptr, 10);
        }
    }

    std::printf("%-16s %9s %10s\n", "rider", "qualify", "mean_time");
    std::vector<double> rate;
    for (const Archetype& rider : kArchetypes)
    {
        int qualified = 0;
        double total_time = 0.0;
        for (std::uint64_t seed = 1; seed <= seeds; ++seed)
        {
            const Result r = Ride(rider, seed, config);
            qualified += r.qualified ? 1 : 0;
            total_time += r.time_s;
        }
        rate.push_back(100.0 * qualified / static_cast<double>(seeds));
        std::printf("%-16s %8.0f%% %9.2fs\n", rider.name, rate.back(), total_time / static_cast<double>(seeds));
    }

    if (!check)
    {
        return 0;
    }

    // Indices follow kArchetypes.
    const double none = rate[0], squeeze_only = rate[1], ace = rate[2], expert = rate[3];
    const double no_legs = rate[4], human = rate[5], slow = rate[6];
    int failures = 0;
    auto expect = [&](bool ok, const char* what) {
        if (!ok)
        {
            std::fprintf(stderr, "BALANCE FAIL: %s\n", what);
            ++failures;
        }
    };
    expect(none <= 2.0, "no-input rider qualifies more than 2% of seeds");
    expect(squeeze_only <= 2.0, "squeeze-only rider qualifies more than 2% of seeds");
    expect(ace >= 95.0, "ace rider qualifies less than 95% of seeds");
    expect(expert >= 75.0, "expert rider qualifies less than 75% of seeds");
    expect(ace > expert && expert > human && human > slow && slow > squeeze_only, "skill ordering broken");
    expect(expert > no_legs, "leg squeeze no longer helps the expert");
    if (failures == 0)
    {
        std::printf("balance targets met\n");
    }
    return failures == 0 ? 0 : 1;
}
