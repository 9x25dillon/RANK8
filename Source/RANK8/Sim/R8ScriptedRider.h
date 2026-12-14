// RANK//8 — scripted rider: the counter-steer + spur controller used by Event
// Night rivals, the score study, and the in-game watch-a-pro autopilot.
// Engine-independent; no Unreal headers.

#pragma once

#include "Core/RideInputCommand.h"
#include "Sim/R8RideSimulation.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>

namespace R8::Sim
{

/**
 * A scripted rider's style. Pelvis input = -(kp * angle + kd * rate) on both
 * axes, observed `delay_ticks` late, with held leg squeeze and an optional
 * forward bias. Each ride jitters kp/kd by up to +/-`form_spread` and the delay
 * by up to +/-`delay_spread_ticks`, drawn from the ride's form seed.
 */
struct RivalProfile
{
    std::string name;
    std::string hometown;
    double kp{2.0};
    double kd{0.3};
    float legs{1.0F};
    std::uint32_t delay_ticks{24};
    float fore_bias{0.0F};
    double form_spread{0.10};
    std::uint32_t delay_spread_ticks{4};
    // Spurring style: 0 = grinder (never spurs), 1 = every landing, 2 = every other landing.
    // Strokes aim at the predicted next landing from the period of landings they have seen;
    // `spur_jitter_s` is their timing scatter. Releasing the legs costs seat damping, as for the player.
    std::uint32_t spur_every{0};
    double spur_jitter_s{0.05};
};

class R8ScriptedRider
{
public:
    /** Prepare for one ride; `form_seed` draws this ride's form and spur scatter. */
    void Begin(const RivalProfile& profile, std::uint64_t form_seed, double dt_s);

    /** Input for the next step, from what the rider can see of `sim` (late by their delay). */
    [[nodiscard]] Core::RideInputCommand Next(const R8RideSimulation& sim);

    /** Feed back the step result (the rider feels the front end land). */
    void Observe(const RideStepResult& step);

private:
    struct Observation
    {
        double lean{};
        double lean_vel{};
        double pitch{};
        double pitch_vel{};
        bool front_down{true};
    };

    RivalProfile profile_{};
    double kp_{};
    double kd_{};
    std::size_t delay_{};
    double dt_s_{1.0 / 120.0};
    std::uint64_t spur_rng_{};
    bool front_down_now_{true};
    bool prev_obs_front_down_{true};
    std::uint32_t obs_airborne_ticks_{};
    double last_landing_s_{-1.0};
    double period_s_{0.65};
    std::uint32_t landings_seen_{};
    double release_s_{-1.0};
    double press_s_{-1.0};
    std::deque<Observation> seen_{};
};

} // namespace R8::Sim
