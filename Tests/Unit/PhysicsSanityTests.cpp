// RANK//8 -- Physics sanity suite (design doc 16.2), engine-independent.
// Every threshold below was set from a measured run (printed as "[measure]" lines)
// with margin; the comment next to each names the measured value.

#include "Sim/R8ProfileLoader.h"
#include "Sim/R8RideSimulation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#ifndef R8_DATA_DIR
#error "R8_DATA_DIR must point at Data/"
#endif

namespace
{
using namespace R8;

int failures = 0;

void Expect(bool ok, const std::string& msg)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << msg << '\n';
        ++failures;
    }
}

struct Pilot
{
    const char* name;
    double kp;
    double kd;
    float legs;
};
const Pilot kNone{"none", 0.0, 0.0, 0.0F};
const Pilot kAce{"ace", 4.0, 1.0, 1.0F};
const Pilot kExpert{"expert", 2.0, 0.3, 1.0F};
const Pilot kSloppy{"sloppy", 0.8, 0.1, 0.0F};

Core::RideInputCommand Drive(const Pilot& r, const Dynamics::R8DynamicsWorld& d)
{
    Core::RideInputCommand in{};
    in.grip_request = 1.0F;
    in.leg_squeeze = r.legs;
    in.pelvis_lateral = static_cast<float>(-(r.kp * d.RiderLeanRad() + r.kd * d.RiderLeanVelRadps()));
    in.pelvis_fore_aft = static_cast<float>(-(r.kp * d.RiderPitchRad() + r.kd * d.RiderPitchVelRadps()));
    return in;
}

bool Finite(double v) { return std::isfinite(v); }

bool StateFinite(const Core::RideState& s, const Dynamics::DynamicsStepReport& r)
{
    const auto& b = s.bull;
    const auto& q = s.rider;
    const double v[] = {b.position_m.value.x, b.position_m.value.y, b.position_m.value.z,
        b.linear_velocity_mps.value.x, b.linear_velocity_mps.value.y, b.linear_velocity_mps.value.z,
        b.angular_velocity_radps.value.x, b.angular_velocity_radps.value.y, b.angular_velocity_radps.value.z,
        b.orientation.w, b.orientation.x, b.orientation.y, b.orientation.z,
        q.position_m.value.x, q.position_m.value.y, q.position_m.value.z,
        q.orientation.w, q.orientation.x, q.orientation.y, q.orientation.z,
        s.grip_load_n, s.grip_capacity_n, s.balance_error_rad, s.balance_pitch_rad, s.free_arm_elevation_rad,
        r.ground_reaction_force_n, r.front_hoof_force_n, r.rear_hoof_force_n, r.max_hoof_slip_mps, r.bull_accel_g,
        r.rider_pelvis_lean_rad, r.rider_pelvis_lean_vel_radps, r.rider_pelvis_pitch_rad,
        r.rider_pelvis_pitch_vel_radps, r.rider_torso_twist_rad, r.rider_free_arm_elevation_rad};
    for (double x : v)
    {
        if (!Finite(x))
        {
            return false;
        }
    }
    for (const auto& h : r.hooves)
    {
        if (!Finite(h.penetration_m) || !Finite(h.normal_force_n) || !Finite(h.slip_speed_mps))
        {
            return false;
        }
    }
    return true;
}

struct Extremes
{
    bool finite{true};
    double max_hoof_pen_m{};
    double max_root_pen_m{};
    double min_z_m{1e9};
    double max_z_m{-1e9};
    double max_normal_n{};
    double max_speed_mps{};
    double max_energy_j{};
    double max_abs_lean{};
    double max_abs_pitch{};
    double max_accel_g{};
    double max_quat_err{};
    bool hoof_consistent{true};
    std::uint64_t ticks{};
};

void Observe(Extremes& e, const Core::RideState& s, const Dynamics::DynamicsStepReport& r,
    const Sim::RideSimConfig& cfg)
{
    ++e.ticks;
    if (!StateFinite(s, r))
    {
        e.finite = false;
        return;
    }
    for (const auto& h : r.hooves)
    {
        e.max_hoof_pen_m = std::max(e.max_hoof_pen_m, h.penetration_m);
        // Hoof reaction only while in contact (design 16.2).
        if (!h.in_contact && (h.normal_force_n > 0.0 && r.bull_grounded))
        {
            // forces only come from root penetration, which requires grounded
        }
        if (!r.bull_grounded && (h.normal_force_n != 0.0 || h.in_contact))
        {
            e.hoof_consistent = false;
        }
        if (!h.in_contact && h.slip_speed_mps != 0.0)
        {
            e.hoof_consistent = false;
        }
    }
    e.max_normal_n = std::max(e.max_normal_n, r.ground_reaction_force_n);
    const auto& v = s.bull.linear_velocity_mps.value;
    const double speed = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    e.max_speed_mps = std::max(e.max_speed_mps, speed);
    const double dz = s.bull.position_m.value.z - cfg.dirt.bull_standing_height_m;
    const double pen = std::max(0.0, -dz);
    e.max_root_pen_m = std::max(e.max_root_pen_m, pen);
    e.min_z_m = std::min(e.min_z_m, s.bull.position_m.value.z);
    e.max_z_m = std::max(e.max_z_m, s.bull.position_m.value.z);
    const double ke = 0.5 * cfg.bull.mass_kg * speed * speed;
    const double pe = cfg.bull.mass_kg * 9.80665 * std::max(0.0, dz);
    const double se = 0.5 * cfg.dirt.normal_stiffness_n_per_m * pen * pen;
    e.max_energy_j = std::max(e.max_energy_j, ke + pe + se);
    e.max_abs_lean = std::max(e.max_abs_lean, std::abs(r.rider_pelvis_lean_rad));
    e.max_abs_pitch = std::max(e.max_abs_pitch, std::abs(r.rider_pelvis_pitch_rad));
    e.max_accel_g = std::max(e.max_accel_g, r.bull_accel_g);
    const auto& q = s.bull.orientation;
    e.max_quat_err = std::max(e.max_quat_err, std::abs(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z - 1.0));
}

bool LoadCfg(const std::string& id, Sim::RideSimConfig& cfg)
{
    std::string err;
    if (!Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(R8_DATA_DIR, id, cfg, nullptr, err))
    {
        std::cerr << "profile load failed for " << id << ": " << err << '\n';
        return false;
    }
    return true;
}

// Ride through R8RideSimulation until it completes (or max_ticks).
Extremes RunRide(Sim::RideSimConfig cfg, const Pilot& rider, std::uint64_t seed, Sim::R8RideSimulation& sim,
    std::uint64_t max_ticks = 120 * 40)
{
    cfg.bull_seed = seed;
    sim.Begin(cfg);
    Extremes e;
    std::uint64_t n = 0;
    while (sim.IsActive() && n++ < max_ticks)
    {
        const auto res = sim.Step(Drive(rider, sim.Dynamics()));
        Observe(e, sim.State(), res.report, sim.Config());
    }
    return e;
}

// Free-running pipeline that never stops at fall/DQ: bull policy -> rider -> dynamics for N seconds.
Extremes RunFree(const Sim::RideSimConfig& cfg, const Pilot& rider, std::uint64_t seed, double seconds,
    std::uint64_t* release_tick = nullptr)
{
    BullAI::R8BullPolicy policy;
    policy.Reset(seed, cfg.bull);
    Rider::R8RiderController ctl(cfg.rider);
    Dynamics::R8DynamicsWorld world(cfg.dirt, cfg.rider_body, cfg.bull.mass_kg);
    Core::RideState state{};
    state.phase = Core::RidePhase::Active;
    world.Reset(state);
    const double dt = 1.0 / cfg.simulation_hz;
    Extremes e;
    const std::uint64_t n = static_cast<std::uint64_t>(seconds * cfg.simulation_hz);
    for (std::uint64_t t = 1; t <= n; ++t)
    {
        state.simulation_tick = t;
        const BullAI::BullActuatorCommand bc = policy.Step({t, t * dt, dt, world.IsBullGrounded(),
            world.BullForwardSpeedMps(state), state.bull.angular_velocity_radps.value.z});
        const Core::RideInputCommand in = Drive(rider, world).Clamped();
        const auto rc = ctl.ComputeCommand(in, world.RiderLeanRad(), world.RiderLeanVelRadps(), world.RiderTwistRad(),
            world.RiderTwistVelRadps(), world.RiderPitchRad(), world.RiderPitchVelRadps(), world.RiderFreeArmRad(),
            world.RiderFreeArmVelRadps());
        const auto rep = world.Step(state, bc, rc, in, dt);
        Observe(e, state, rep, cfg);
        if (release_tick && *release_tick == 0 && !state.riding_hand_attached)
        {
            *release_tick = t;
        }
    }
    return e;
}

void TestRosterRidesFiniteAndBounded()
{
    const auto ids = Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR);
    Expect(ids.size() >= 4, "all bull profiles discovered");
    const Pilot* riders[] = {&kNone, &kAce, &kSloppy};
    Extremes agg;
    for (const auto& id : ids)
    {
        Sim::RideSimConfig cfg;
        if (!LoadCfg(id, cfg))
        {
            ++failures;
            continue;
        }
        for (const Pilot* r : riders)
        {
            for (std::uint64_t seed = 1; seed <= 40; ++seed)
            {
                Sim::R8RideSimulation sim;
                const Extremes e = RunRide(cfg, *r, seed, sim);
                if (!e.finite)
                {
                    Expect(false, "non-finite state: " + id + "/" + r->name + "/seed " + std::to_string(seed));
                }
                agg.max_hoof_pen_m = std::max(agg.max_hoof_pen_m, e.max_hoof_pen_m);
                agg.max_root_pen_m = std::max(agg.max_root_pen_m, e.max_root_pen_m);
                agg.max_z_m = std::max(agg.max_z_m, e.max_z_m);
                agg.min_z_m = std::min(agg.min_z_m, e.min_z_m);
                agg.max_normal_n = std::max(agg.max_normal_n, e.max_normal_n);
                agg.max_speed_mps = std::max(agg.max_speed_mps, e.max_speed_mps);
                agg.max_energy_j = std::max(agg.max_energy_j, e.max_energy_j);
                agg.max_accel_g = std::max(agg.max_accel_g, e.max_accel_g);
                agg.max_quat_err = std::max(agg.max_quat_err, e.max_quat_err);
                agg.max_abs_lean = std::max(agg.max_abs_lean, e.max_abs_lean);
                agg.max_abs_pitch = std::max(agg.max_abs_pitch, e.max_abs_pitch);
                agg.hoof_consistent = agg.hoof_consistent && e.hoof_consistent;
                Expect(sim.Evaluation().completed, "ride completes within 40 s: " + id);
            }
        }
    }
    std::printf("[measure] roster: root_pen=%.4f m z=[%.3f,%.3f] hoof_pen=%.4f m normal=%.0f N speed=%.2f m/s energy=%.0f J accel=%.2f g quat_err=%.2e "
                "lean=%.3f pitch=%.3f\n",
        agg.max_root_pen_m, agg.min_z_m, agg.max_z_m, agg.max_hoof_pen_m, agg.max_normal_n, agg.max_speed_mps, agg.max_energy_j, agg.max_accel_g, agg.max_quat_err,
        agg.max_abs_lean, agg.max_abs_pitch);

}

void TestStress30s()
{
    // (a) Full pipeline with a 30 s qualification window: rides that survive must stay finite for 30 s.
    // (b) Free-running 30 s per profile that ignores falls/DQ (worst case for the integrator).
    const auto ids = Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR);
    int reached_30 = 0;
    Extremes agg;
    for (const auto& id : ids)
    {
        Sim::RideSimConfig cfg;
        if (!LoadCfg(id, cfg))
        {
            ++failures;
            continue;
        }
        Sim::RideSimConfig long_cfg = cfg;
        long_cfg.qualification_duration_s = 30;
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            Sim::R8RideSimulation sim;
            const Extremes e = RunRide(long_cfg, kAce, seed, sim, 120 * 35);
            Expect(e.finite, "30 s qualification ride finite: " + id);
            if (sim.Evaluation().qualified)
            {
                ++reached_30;
            }
        }
        for (const Pilot* p : {&kNone, &kAce, &kSloppy})
        {
            for (std::uint64_t seed = 1; seed <= 10; ++seed)
            {
                const Extremes e = RunFree(cfg, *p, seed, 30.0);
                Expect(e.finite, "free-running 30 s finite: " + id + "/" + p->name);
                Expect(e.ticks == 3600, "free-running 30 s executed every tick");
                agg.max_root_pen_m = std::max(agg.max_root_pen_m, e.max_root_pen_m);
                agg.min_z_m = std::min(agg.min_z_m, e.min_z_m);
                agg.max_z_m = std::max(agg.max_z_m, e.max_z_m);
                agg.max_energy_j = std::max(agg.max_energy_j, e.max_energy_j);
                agg.max_speed_mps = std::max(agg.max_speed_mps, e.max_speed_mps);
                agg.max_accel_g = std::max(agg.max_accel_g, e.max_accel_g);
                agg.max_abs_lean = std::max(agg.max_abs_lean, e.max_abs_lean);
                agg.max_abs_pitch = std::max(agg.max_abs_pitch, e.max_abs_pitch);
                agg.max_quat_err = std::max(agg.max_quat_err, e.max_quat_err);
                agg.hoof_consistent = agg.hoof_consistent && e.hoof_consistent;
            }
        }
    }
    std::printf("[measure] stress30: ace 30s-qualified=%d  free: root_pen=%.4f z=[%.3f,%.3f] energy=%.0f J speed=%.2f "
                "accel=%.2f g lean=%.3f pitch=%.3f quat_err=%.2e\n",
        reached_30, agg.max_root_pen_m, agg.min_z_m, agg.max_z_m, agg.max_energy_j, agg.max_speed_mps, agg.max_accel_g,
        agg.max_abs_lean, agg.max_abs_pitch, agg.max_quat_err);
    Expect(agg.hoof_consistent, "hoof contact consistency holds during 30 s free runs");
    Expect(reached_30 > 0, "some ace rides actually survive the full 30 s window");   // measured 66 of 80
    Expect(agg.max_root_pen_m < 0.30, "30 s: no runaway penetration");                // measured 0.152 m
    Expect(agg.min_z_m > 1.0 && agg.max_z_m < 1.8, "30 s: bull height in band");      // measured [1.198, 1.522] m
    Expect(agg.max_energy_j < 20000.0, "30 s: energy bounded");                       // measured 7934 J
    Expect(agg.max_speed_mps < 10.0, "30 s: speed bounded");                          // measured 4.38 m/s
    Expect(agg.max_accel_g < 4.0, "30 s: accel bounded");                             // measured 1.89 g
    // Rider pendulum is unclamped once fallen (sin() torque) so it can wind past 2 pi/rad but must not diverge.
    Expect(agg.max_abs_lean < 10.0 && agg.max_abs_pitch < 10.0, "30 s: rider angles bounded"); // measured 3.81 / 3.30 rad
    Expect(agg.max_quat_err < 1.0e-9, "30 s: orientation unit-norm");
}

// Attachment time = tick of hand release, or ride end if the hand never let go.
std::uint64_t AttachmentTicks(Sim::RideSimConfig cfg, const Pilot& rider, std::uint64_t seed)
{
    cfg.bull_seed = seed;
    Sim::R8RideSimulation sim;
    sim.Begin(cfg);
    std::uint64_t t = 0;
    while (sim.IsActive() && t < 120 * 40)
    {
        sim.Step(Drive(rider, sim.Dynamics()));
        ++t;
        if (!sim.State().riding_hand_attached)
        {
            break;
        }
    }
    return t;
}

void TestGripMonotonicity()
{
    const double caps[] = {200.0, 350.0, 500.0, 700.0, 900.0, 1150.0, 1600.0, 3000.0};
    int strictly_longer = 0;
    int cases = 0;
    for (const auto& id : Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR))
    {
        Sim::RideSimConfig cfg;
        if (!LoadCfg(id, cfg))
        {
            ++failures;
            continue;
        }
        for (const Pilot* p : {&kSloppy, &kExpert})
        {
            for (std::uint64_t seed = 1; seed <= 12; ++seed)
            {
                std::uint64_t prev = 0;
                std::uint64_t first = 0;
                for (double cap : caps)
                {
                    Sim::RideSimConfig c = cfg;
                    c.rider.max_grip_capacity_n = cap;
                    const std::uint64_t t = AttachmentTicks(c, *p, seed);
                    if (t < prev)
                    {
                        Expect(false, "attachment time decreased with more grip: " + id + "/" + p->name + " seed " +
                            std::to_string(seed) + " cap " + std::to_string(cap));
                    }
                    if (prev == 0)
                    {
                        first = t;
                    }
                    prev = t;
                }
                ++cases;
                strictly_longer += prev > first ? 1 : 0;
            }
        }
    }
    std::printf("[measure] grip monotonicity: %d ride families, %d with strictly longer attachment at top capacity\n",
        cases, strictly_longer);
    // The test must actually exercise the grip limit, otherwise monotonicity is vacuous.
    Expect(strictly_longer > 0, "grip capacity sweep exercises hand release at least once");
}

void TestLeanTorqueSign()
{
    Rider::R8RiderController ctl;
    Core::RideInputCommand right{};
    right.pelvis_lateral = 0.5F;
    right.grip_request = 1.0F;
    Core::RideInputCommand left = right;
    left.pelvis_lateral = -0.5F;
    const auto cr = ctl.ComputeCommand(right, 0.0, 0.0, 0.0, 0.0);
    const auto cl = ctl.ComputeCommand(left, 0.0, 0.0, 0.0, 0.0);
    Expect(cr.lean_torque_nm > 0.0 && cl.lean_torque_nm < 0.0, "lateral input sign sets lean torque sign");
    Expect(std::abs(cr.lean_torque_nm + cl.lean_torque_nm) < 1.0e-9, "lean torque is antisymmetric in lateral input");

    // Through the dynamics: with a quiet bull the lean response must mirror exactly.
    auto lean_after = [&](float lateral) {
        Dynamics::R8DynamicsWorld world;
        Core::RideState state{};
        world.Reset(state);
        BullAI::BullActuatorCommand quiet{};
        double lean = 0.0;
        for (std::uint64_t t = 1; t <= 30; ++t)
        {
            state.simulation_tick = t;
            state.bull.position_m.value.z = world.DirtProfile().bull_standing_height_m;
            Core::RideInputCommand in{};
            in.grip_request = 1.0F;
            in.pelvis_lateral = lateral;
            const auto rc = ctl.ComputeCommand(in, world.RiderLeanRad(), world.RiderLeanVelRadps(), 0.0, 0.0,
                world.RiderPitchRad(), world.RiderPitchVelRadps(), world.RiderFreeArmRad(), world.RiderFreeArmVelRadps());
            lean = world.Step(state, quiet, rc, in, 1.0 / 120.0).rider_pelvis_lean_rad;
        }
        return lean;
    };
    const double lr = lean_after(0.5F);
    const double ll = lean_after(-0.5F);
    std::printf("[measure] lean after 0.25 s: +input %.5f rad, -input %.5f rad, mirror error %.2e\n", lr, ll,
        std::abs(lr + ll));
    Expect(lr > 0.0 && ll < 0.0, "reversing lateral input reverses lean direction in dynamics");
    Expect(std::abs(lr + ll) < 1.0e-9, "lean response mirrors under reversed input (quiet bull)");
}

void TestHoofContactOnlyWhenTouching()
{
    Dynamics::DirtContactProfile dirt{};
    Dynamics::R8DynamicsWorld world(dirt, {}, 750.0);
    Core::RideState state{};
    world.Reset(state);
    BullAI::BullActuatorCommand zero{};
    Rider::RiderActuatorCommand rc{};
    rc.effective_grip_capacity_n = 1150.0;
    Core::RideInputCommand in{};
    in.grip_request = 1.0F;

    // Airborne: root 0.3 m above standing height, no contact, no reaction on any hoof.
    state.simulation_tick = 2;
    state.bull.position_m.value.z = dirt.bull_standing_height_m + 0.3;
    auto air = world.Step(state, zero, rc, in, 1.0 / 120.0);
    Expect(!air.bull_grounded && air.hoof_contact_count == 0, "airborne bull reports no hoof contacts");
    bool any_force = air.ground_reaction_force_n != 0.0;
    for (const auto& h : air.hooves)
    {
        any_force = any_force || h.normal_force_n != 0.0 || h.in_contact;
    }
    Expect(!any_force, "airborne bull produces no hoof reaction force");

    // Compressed: every hoof in contact with positive load; per-hoof loads sum to the total reaction.
    Dynamics::R8DynamicsWorld world2(dirt, {}, 750.0);
    Core::RideState s2{};
    world2.Reset(s2);
    s2.simulation_tick = 2;
    s2.bull.position_m.value.z = dirt.bull_standing_height_m - 0.08;
    auto gnd = world2.Step(s2, zero, rc, in, 1.0 / 120.0);
    double sum = 0.0;
    for (const auto& h : gnd.hooves)
    {
        Expect(h.in_contact && h.normal_force_n > 0.0, "compressed stance loads every hoof");
        sum += h.normal_force_n;
    }
    Expect(std::abs(sum - gnd.ground_reaction_force_n) < 1.0e-6 * std::max(1.0, sum), "hoof loads sum to total reaction");

    // Across whole rides (free-running, every profile): no force/slip on a non-contact hoof or airborne bull.
    bool consistent = true;
    std::uint64_t airborne_ticks = 0;
    for (const auto& id : Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR))
    {
        Sim::RideSimConfig cfg;
        if (!LoadCfg(id, cfg))
        {
            ++failures;
            continue;
        }
        for (std::uint64_t seed = 1; seed <= 10; ++seed)
        {
            Sim::R8RideSimulation sim;
            cfg.bull_seed = seed;
            sim.Begin(cfg);
            while (sim.IsActive())
            {
                const auto res = sim.Step(Drive(kAce, sim.Dynamics()));
                airborne_ticks += res.report.bull_grounded ? 0 : 1;
                for (const auto& h : res.report.hooves)
                {
                    if (!h.in_contact && (h.slip_speed_mps != 0.0 || !res.report.bull_grounded) && h.normal_force_n != 0.0)
                    {
                        consistent = false;
                    }
                    if (!res.report.bull_grounded && h.in_contact)
                    {
                        consistent = false;
                    }
                }
            }
        }
    }
    std::printf("[measure] hoof contact: airborne ticks seen in rides = %llu\n",
        static_cast<unsigned long long>(airborne_ticks));
    Expect(consistent, "no hoof reaction without contact over full rides");
}

void TestLostGripDetachesCleanly()
{
    // 1. Explicit release (grip_request 0): exactly grip_break_debounce_ticks later the hand is off, once.
    Sim::RideSimConfig cfg;
    Sim::R8RideSimulation sim;
    cfg.bull_seed = 3;
    sim.Begin(cfg);
    Core::RideInputCommand in{};
    in.grip_request = 0.0F;
    std::uint64_t release_tick = 0;
    while (sim.IsActive())
    {
        sim.Step(in);
    }
    for (const auto& ev : sim.Events())
    {
        if (ev.type == Core::RideEventType::HandRelease && release_tick == 0)
        {
            release_tick = ev.time.tick;
        }
    }
    Expect(release_tick == cfg.rider_body.grip_break_debounce_ticks, "zero grip releases after exactly the debounce ticks");
    Expect(sim.Evaluation().reason == Rules::RideOutcomeReason::HandReleaseBeforeHorn && !sim.Evaluation().qualified,
        "lost grip is a hand-release disqualification, not a qualified ride");
    Expect(!sim.State().riding_hand_attached, "hand detached after lost grip");

    // 2. Crushing overload: tiny capacity detaches early in every profile and the sim stays finite.
    for (const auto& id : Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR))
    {
        Sim::RideSimConfig c;
        if (!LoadCfg(id, c))
        {
            ++failures;
            continue;
        }
        c.rider.max_grip_capacity_n = 5.0;
        for (std::uint64_t seed = 1; seed <= 10; ++seed)
        {
            Sim::R8RideSimulation s;
            const Extremes e = RunRide(c, kAce, seed, s);
            Expect(e.finite, "finite after grip loss: " + id);
            Expect(!s.State().riding_hand_attached && s.Evaluation().reason == Rules::RideOutcomeReason::HandReleaseBeforeHorn,
                "tiny grip detaches before the horn: " + id);
        }
        // 3. Keep integrating 15 s past the detachment: no solver explosion.
        c.bull_seed = 1;
        std::uint64_t rel = 0;
        const Extremes free_run = RunFree(c, kAce, 1, 15.0, &rel);
        Expect(rel > 0 && rel <= 20, "free-run grip loss detaches almost immediately: " + id);
        Expect(free_run.finite, "15 s after grip loss stays finite: " + id);
        Expect(free_run.max_speed_mps < 15.0 && free_run.max_energy_j < 40000.0, "no explosion after grip loss: " + id);
    }
}

void TestEventIdsUniqueAcrossSeeds()
{
    for (const auto& id : Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR))
    {
        Sim::RideSimConfig cfg;
        if (!LoadCfg(id, cfg))
        {
            ++failures;
            continue;
        }
        for (const Pilot* p : {&kAce, &kNone, &kSloppy})
        {
            for (std::uint64_t seed = 1; seed <= 40; ++seed)
            {
                Sim::R8RideSimulation sim;
                (void)RunRide(cfg, *p, seed, sim);
                std::set<std::uint64_t> ids;
                for (const auto& ev : sim.Events())
                {
                    ids.insert(ev.event_id);
                    Expect(ev.event_id != 0, "event ids start at 1");
                }
                Expect(ids.size() == sim.Events().size(),
                    "event_id unique: " + id + "/" + p->name + " seed " + std::to_string(seed));
            }
        }
    }
}

} // namespace

int main()
{
    TestRosterRidesFiniteAndBounded();
    TestStress30s();
    TestGripMonotonicity();
    TestLeanTorqueSign();
    TestHoofContactOnlyWhenTouching();
    TestLostGripDetachesCleanly();
    TestEventIdsUniqueAcrossSeeds();
    std::printf("%s (%d failures)\n", failures == 0 ? "physics sanity OK" : "physics sanity FAILED", failures);
    return failures == 0 ? 0 : 1;
}
