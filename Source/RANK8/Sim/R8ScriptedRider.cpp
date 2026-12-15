// RANK//8 — scripted rider (see R8ScriptedRider.h).

#include "Sim/R8ScriptedRider.h"

#include <algorithm>
#include <cmath>

namespace R8::Sim
{
namespace
{

std::uint64_t SplitMix64(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31U);
}

double Signed01(std::uint64_t bits)
{
    const double u = static_cast<double>(bits >> 11U) * (1.0 / 9007199254740992.0);
    return u * 2.0 - 1.0;
}

} // namespace

void R8ScriptedRider::Begin(const RivalProfile& profile, std::uint64_t form_seed, double dt_s)
{
    *this = R8ScriptedRider{};
    profile_ = profile;
    dt_s_ = dt_s;
    // Form on the night: kp/kd scaled by up to +/-form_spread, delay shifted by up to +/-delay_spread_ticks.
    kp_ = profile.kp * (1.0 + profile.form_spread * Signed01(SplitMix64(form_seed ^ 0x01ULL)));
    kd_ = profile.kd * (1.0 + profile.form_spread * Signed01(SplitMix64(form_seed ^ 0x02ULL)));
    const double shift =
        std::round(static_cast<double>(profile.delay_spread_ticks) * Signed01(SplitMix64(form_seed ^ 0x03ULL)));
    delay_ = static_cast<std::size_t>(std::max(0.0, static_cast<double>(profile.delay_ticks) + shift));
    spur_rng_ = SplitMix64(form_seed ^ 0x5B0125ULL);
}

Core::RideInputCommand R8ScriptedRider::Next(const R8RideSimulation& sim)
{
    const double now_s = sim.Clock().TimeSeconds();
    seen_.push_back({sim.Dynamics().RiderLeanRad(), sim.Dynamics().RiderLeanVelRadps(),
        sim.Dynamics().RiderPitchRad(), sim.Dynamics().RiderPitchVelRadps(), front_down_now_});
    const Observation obs = seen_.size() > delay_ ? seen_[seen_.size() - 1 - delay_] : Observation{};
    if (seen_.size() > delay_ + 1)
    {
        seen_.pop_front();
    }

    // Feel a landing (late by the reaction delay), learn the beat, and aim the next stroke at it.
    if (!obs.front_down)
    {
        ++obs_airborne_ticks_;
    }
    else
    {
        if (!prev_obs_front_down_ && obs_airborne_ticks_ >= 3)
        {
            const double landing_s = now_s - static_cast<double>(delay_) * dt_s_;
            if (last_landing_s_ >= 0.0)
            {
                period_s_ = 0.5 * period_s_ + 0.5 * std::clamp(landing_s - last_landing_s_, 0.35, 1.2);
            }
            last_landing_s_ = landing_s;
            ++landings_seen_;
            if (profile_.spur_every > 0 && landings_seen_ % profile_.spur_every == 0)
            {
                spur_rng_ = SplitMix64(spur_rng_);
                const double predicted = landing_s + period_s_ + profile_.spur_jitter_s * Signed01(spur_rng_);
                release_s_ = std::max(now_s + dt_s_, predicted - 0.07);
                press_s_ = std::max(release_s_ + 2.5 * dt_s_, predicted - 0.02);
            }
        }
        obs_airborne_ticks_ = 0;
    }
    prev_obs_front_down_ = obs.front_down;

    float legs = profile_.legs;
    if (release_s_ >= 0.0 && now_s >= release_s_)
    {
        if (now_s < press_s_)
        {
            legs = 0.0F;
        }
        else
        {
            legs = 1.0F; // drive the stroke
            release_s_ = -1.0;
            press_s_ = -1.0;
        }
    }

    Core::RideInputCommand in{};
    in.grip_request = 1.0F;
    in.leg_squeeze = legs;
    in.pelvis_lateral = static_cast<float>(-(kp_ * obs.lean + kd_ * obs.lean_vel));
    in.pelvis_fore_aft = profile_.fore_bias + static_cast<float>(-(kp_ * obs.pitch + kd_ * obs.pitch_vel));
    return in;
}

void R8ScriptedRider::Observe(const RideStepResult& step)
{
    front_down_now_ = step.report.hooves[0].in_contact || step.report.hooves[1].in_contact;
}

} // namespace R8::Sim
