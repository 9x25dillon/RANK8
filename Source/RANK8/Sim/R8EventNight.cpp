// RANK//8 — Event Night: rival field, draws, standings and short go.

#include "Sim/R8EventNight.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <utility>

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

// Independent streams per (event, entrant, round, purpose).
std::uint64_t DeriveSeed(std::uint64_t event_seed, std::size_t entrant, std::size_t round, std::uint64_t salt)
{
    std::uint64_t h = SplitMix64(event_seed ^ 0x52414E4B38ULL); // "RANK8"
    h = SplitMix64(h ^ (static_cast<std::uint64_t>(entrant) + 1U) * 0x100000001B3ULL);
    h = SplitMix64(h ^ (static_cast<std::uint64_t>(round) + 1U) * 0xC2B2AE3D27D4EB4FULL);
    return SplitMix64(h ^ salt);
}

constexpr std::uint64_t kSaltBull = 0xB011ULL;
constexpr std::uint64_t kSaltSeed = 0x5EEDULL;
constexpr std::uint64_t kSaltForm = 0xF0F0ULL;

// Uniform in [-1, 1] from 53 bits.
double Signed01(std::uint64_t bits)
{
    const double u = static_cast<double>(bits >> 11U) * (1.0 / 9007199254740992.0);
    return u * 2.0 - 1.0;
}

struct Observation
{
    double lean{};
    double lean_vel{};
    double pitch{};
    double pitch_vel{};
};

bool BetterStanding(const EventEntrant& a, const EventEntrant& b)
{
    if (a.QualifiedRides() != b.QualifiedRides())
    {
        return a.QualifiedRides() > b.QualifiedRides();
    }
    if (a.Aggregate() != b.Aggregate())
    {
        return a.Aggregate() > b.Aggregate();
    }
    if (a.BestRide() != b.BestRide())
    {
        return a.BestRide() > b.BestRide();
    }
    return a.RideSeconds() > b.RideSeconds();
}

} // namespace

std::vector<RivalProfile> DefaultRivalField()
{
    // Fictional riders. Gains/delays bracket the balance sweep's archetypes
    // (expert kp 2.0/kd 0.3 at 0 ms; human at 200 ms = 24 ticks).
    return {
        {"Colt Varner", "Ada, OK", 3.0, 0.70, 1.0F, 8, 0.0F},
        {"Rafael Ibarra", "Hermosillo, SON", 2.6, 0.50, 1.0F, 12, 0.0F},
        {"Dusty Ketchum", "Miles City, MT", 2.2, 0.40, 1.0F, 16, 0.0F},
        {"Shane Okafor", "Weatherford, TX", 2.2, 0.40, 1.0F, 20, 0.35F},
        {"Tanner Bly", "Ocala, FL", 2.0, 0.30, 1.0F, 22, 0.0F},
        {"Beau Lindqvist", "Ponoka, AB", 1.8, 0.25, 0.8F, 28, 0.0F},
        {"Marcus Pell", "Pendleton, OR", 1.6, 0.20, 1.0F, 34, 0.0F},
    };
}

int EventEntrant::QualifiedRides() const
{
    int n = 0;
    for (const EventRideResult& r : rides)
    {
        n += r.Counts() ? 1 : 0;
    }
    return n;
}

double EventEntrant::Aggregate() const
{
    double sum = 0.0;
    for (const EventRideResult& r : rides)
    {
        sum += r.Counts() ? r.total_points : 0.0;
    }
    return sum;
}

double EventEntrant::BestRide() const
{
    double best = 0.0;
    for (const EventRideResult& r : rides)
    {
        if (r.Counts())
        {
            best = std::max(best, r.total_points);
        }
    }
    return best;
}

double EventEntrant::RideSeconds() const
{
    double sum = 0.0;
    for (const EventRideResult& r : rides)
    {
        sum += r.ridden ? r.time_s : 0.0;
    }
    return sum;
}

std::vector<EventRoundSpec> R8EventNight::DefaultCard(const std::vector<EventBullEntry>& bulls)
{
    auto pen_of = [&bulls](std::initializer_list<const char*> ids) {
        std::vector<std::size_t> pen;
        for (const char* id : ids)
        {
            for (std::size_t i = 0; i < bulls.size(); ++i)
            {
                if (bulls[i].id == id)
                {
                    pen.push_back(i);
                }
            }
        }
        return pen;
    };

    std::vector<EventRoundSpec> card{
        {"Round 1", pen_of({"TestBull_01", "Sidewinder_02"}), false},
        {"Round 2", pen_of({"TestBull_01", "Sidewinder_02", "Tombstone_03"}), false},
        {"Round 3", pen_of({"Sidewinder_02", "Tombstone_03"}), false},
        {"Short Go", pen_of({"Tombstone_03"}), true},
    };
    for (const EventRoundSpec& round : card)
    {
        if (round.pen.empty())
        {
            return {};
        }
    }
    return card;
}

bool R8EventNight::Begin(
    const EventNightConfig& config,
    std::vector<EventBullEntry> bulls,
    std::vector<EventRoundSpec> rounds,
    std::vector<RivalProfile> rivals,
    std::string player_name,
    std::string& error)
{
    *this = R8EventNight{};
    if (bulls.empty())
    {
        error = "event has no bulls";
        return false;
    }
    if (rounds.empty())
    {
        error = "event has no rounds";
        return false;
    }
    if (rivals.empty())
    {
        error = "event has no rivals";
        return false;
    }
    for (const EventRoundSpec& round : rounds)
    {
        if (round.pen.empty())
        {
            error = round.label + " has an empty pen";
            return false;
        }
        for (std::size_t index : round.pen)
        {
            if (index >= bulls.size())
            {
                error = round.label + " references a bull outside the catalog";
                return false;
            }
        }
    }

    config_ = config;
    bulls_ = std::move(bulls);
    rounds_ = std::move(rounds);
    rivals_ = std::move(rivals);

    entrants_.push_back({std::move(player_name), std::string{}, true, {}});
    for (const RivalProfile& rival : rivals_)
    {
        entrants_.push_back({rival.name, rival.hometown, false, {}});
    }
    for (EventEntrant& entrant : entrants_)
    {
        entrant.rides.resize(rounds_.size());
    }
    short_go_field_.assign(entrants_.size(), true);
    started_ = true;
    if (rounds_[0].short_go)
    {
        SelectShortGoField();
    }
    return true;
}

bool R8EventNight::EntrantRidesRound(std::size_t entrant, std::size_t round) const
{
    if (entrant >= entrants_.size() || round >= rounds_.size())
    {
        return false;
    }
    if (!rounds_[round].short_go)
    {
        return true;
    }
    // The short-go field is fixed when that round becomes current.
    return round == round_ ? short_go_field_[entrant] : entrants_[entrant].rides[round].ridden;
}

bool R8EventNight::PlayerRidesCurrentRound() const
{
    return started_ && !finished_ && EntrantRidesRound(PlayerIndex(), round_);
}

std::size_t R8EventNight::DrawBullIndex(std::size_t entrant, std::size_t round) const
{
    const std::vector<std::size_t>& pen = rounds_.at(round).pen;
    const std::uint64_t pick = DeriveSeed(config_.event_seed, entrant, round, kSaltBull);
    return pen[static_cast<std::size_t>(pick % pen.size())];
}

std::uint64_t R8EventNight::DrawSeed(std::size_t entrant, std::size_t round) const
{
    // Bull seeds in [1, 1e6] so they read like the Ride Lab's seeds.
    return 1U + DeriveSeed(config_.event_seed, entrant, round, kSaltSeed) % 1000000U;
}

const EventBullEntry& R8EventNight::PlayerDrawBull() const
{
    return bulls_.at(DrawBullIndex(PlayerIndex(), round_));
}

std::uint64_t R8EventNight::PlayerDrawSeed() const
{
    return DrawSeed(PlayerIndex(), round_);
}

void R8EventNight::RecordPlayerRide(const Rules::RideEvaluationResult& evaluation, bool assisted)
{
    if (!started_ || finished_ || round_resolved_ || !PlayerRidesCurrentRound())
    {
        return;
    }
    EventRideResult& ride = entrants_[PlayerIndex()].rides[round_];
    ride.ridden = true;
    ride.qualified = evaluation.qualified;
    ride.assisted = assisted;
    ride.time_s = evaluation.official_time_s;
    ride.bull_points = evaluation.bull_points;
    ride.rider_points = evaluation.rider_points;
    ride.total_points = evaluation.total_points;
    ride.bull_index = DrawBullIndex(PlayerIndex(), round_);
    ride.bull_seed = DrawSeed(PlayerIndex(), round_);
    ride.fall = evaluation.fall_direction;
    ResolveRivals();
}

void R8EventNight::ResolveRoundWithoutPlayer()
{
    if (!started_ || finished_ || round_resolved_ || PlayerRidesCurrentRound())
    {
        return;
    }
    ResolveRivals();
}

void R8EventNight::ResolveRivals()
{
    for (std::size_t e = 1; e < entrants_.size(); ++e)
    {
        if (!EntrantRidesRound(e, round_))
        {
            continue;
        }
        const std::size_t bull = DrawBullIndex(e, round_);
        const std::uint64_t seed = DrawSeed(e, round_);
        EventRideResult ride = RideScripted(
            rivals_[e - 1], bulls_[bull].base, seed, DeriveSeed(config_.event_seed, e, round_, kSaltForm));
        ride.bull_index = bull;
        entrants_[e].rides[round_] = ride;
    }
    round_resolved_ = true;
}

bool R8EventNight::AdvanceRound()
{
    if (!started_ || finished_ || !round_resolved_)
    {
        return false;
    }
    if (round_ + 1 >= rounds_.size())
    {
        finished_ = true;
        return true;
    }
    ++round_;
    round_resolved_ = false;
    if (rounds_[round_].short_go)
    {
        SelectShortGoField();
    }
    else
    {
        short_go_field_.assign(entrants_.size(), true);
    }
    return true;
}

void R8EventNight::SelectShortGoField()
{
    const std::vector<std::size_t> order = Standings();
    short_go_field_.assign(entrants_.size(), false);
    const std::size_t n = std::min(config_.short_go_size, order.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        short_go_field_[order[i]] = true;
    }
}

std::vector<std::size_t> R8EventNight::Standings() const
{
    std::vector<std::size_t> order(entrants_.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(), [this](std::size_t a, std::size_t b) {
        return BetterStanding(entrants_[a], entrants_[b]);
    });
    return order;
}

std::vector<std::size_t> R8EventNight::RoundRanking(std::size_t round) const
{
    std::vector<std::size_t> order;
    if (round >= rounds_.size())
    {
        return order;
    }
    for (std::size_t i = 0; i < entrants_.size(); ++i)
    {
        if (entrants_[i].rides[round].ridden)
        {
            order.push_back(i);
        }
    }
    std::stable_sort(order.begin(), order.end(), [this, round](std::size_t a, std::size_t b) {
        const EventRideResult& ra = entrants_[a].rides[round];
        const EventRideResult& rb = entrants_[b].rides[round];
        if (ra.Counts() != rb.Counts())
        {
            return ra.Counts();
        }
        if (ra.total_points != rb.total_points)
        {
            return ra.total_points > rb.total_points;
        }
        return ra.time_s > rb.time_s;
    });
    return order;
}

EventRideResult R8EventNight::RideScripted(
    const RivalProfile& rival,
    const RideSimConfig& base,
    std::uint64_t bull_seed,
    std::uint64_t form_seed)
{
    // Form on the night: kp/kd scaled by up to +/-form_spread, delay shifted by up to +/-delay_spread_ticks.
    const double kp = rival.kp * (1.0 + rival.form_spread * Signed01(SplitMix64(form_seed ^ 0x01ULL)));
    const double kd = rival.kd * (1.0 + rival.form_spread * Signed01(SplitMix64(form_seed ^ 0x02ULL)));
    const double shift =
        std::round(static_cast<double>(rival.delay_spread_ticks) * Signed01(SplitMix64(form_seed ^ 0x03ULL)));
    const std::size_t delay =
        static_cast<std::size_t>(std::max(0.0, static_cast<double>(rival.delay_ticks) + shift));

    RideSimConfig config = base;
    config.bull_seed = bull_seed;
    config.assistance_level = 0;

    R8RideSimulation sim;
    sim.Begin(config);

    std::deque<Observation> seen;
    while (sim.IsActive())
    {
        seen.push_back({sim.Dynamics().RiderLeanRad(), sim.Dynamics().RiderLeanVelRadps(),
            sim.Dynamics().RiderPitchRad(), sim.Dynamics().RiderPitchVelRadps()});
        const Observation obs = seen.size() > delay ? seen[seen.size() - 1 - delay] : Observation{};
        if (seen.size() > delay + 1)
        {
            seen.pop_front();
        }

        Core::RideInputCommand in{};
        in.grip_request = 1.0F;
        in.leg_squeeze = rival.legs;
        in.pelvis_lateral = static_cast<float>(-(kp * obs.lean + kd * obs.lean_vel));
        in.pelvis_fore_aft = rival.fore_bias + static_cast<float>(-(kp * obs.pitch + kd * obs.pitch_vel));
        sim.Step(in);
    }

    const Rules::RideEvaluationResult& eval = sim.Evaluation();
    EventRideResult ride{};
    ride.ridden = true;
    ride.qualified = eval.qualified;
    ride.assisted = false;
    ride.time_s = eval.official_time_s;
    ride.bull_points = eval.bull_points;
    ride.rider_points = eval.rider_points;
    ride.total_points = eval.total_points;
    ride.bull_seed = bull_seed;
    ride.fall = eval.fall_direction;
    return ride;
}

} // namespace R8::Sim
