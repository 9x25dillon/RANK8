// RANK//8 — Event Night: rival field, draws, standings and short go.

#include "Sim/R8EventNight.h"

#include <algorithm>
#include <cmath>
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
constexpr std::uint64_t kSaltOrder = 0x0DE2ULL;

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
        // name, hometown, kp, kd, legs, delay, fore bias, form spread, delay spread, spur every, spur jitter
        {"Colt Varner", "Ada, OK", 3.0, 0.70, 1.0F, 8, 0.0F, 0.10, 4, 0, 0.05},          // grinder
        {"Rafael Ibarra", "Hermosillo, SON", 3.4, 0.85, 1.0F, 4, 0.0F, 0.10, 4, 1, 0.04}, // gunslinger: best hands in the field
        {"Dusty Ketchum", "Miles City, MT", 2.2, 0.40, 1.0F, 16, 0.0F, 0.10, 4, 2, 0.05},
        {"Shane Okafor", "Weatherford, TX", 2.2, 0.40, 1.0F, 20, 0.35F, 0.10, 4, 1, 0.08}, // gunslinger, rides forward
        {"Tanner Bly", "Ocala, FL", 2.0, 0.30, 1.0F, 22, 0.0F, 0.10, 4, 0, 0.05},         // grinder
        {"Beau Lindqvist", "Ponoka, AB", 1.8, 0.25, 0.8F, 28, 0.0F, 0.10, 4, 2, 0.10},
        {"Marcus Pell", "Pendleton, OR", 1.6, 0.20, 1.0F, 34, 0.0F, 0.10, 4, 0, 0.05},    // grinder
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
    StartRound();
    return true;
}

void R8EventNight::StartRound()
{
    round_resolved_ = false;
    next_rider_ = 0;
    if (rounds_[round_].short_go)
    {
        SelectShortGoField();
    }
    else
    {
        short_go_field_.assign(entrants_.size(), true);
    }

    order_.clear();
    if (round_ == 0 && !rounds_[round_].short_go)
    {
        // Opening round: a seeded draw for position (Fisher-Yates).
        for (std::size_t e = 0; e < entrants_.size(); ++e)
        {
            order_.push_back(e);
        }
        std::uint64_t h = DeriveSeed(config_.event_seed, 0, round_, kSaltOrder);
        for (std::size_t i = order_.size(); i > 1; --i)
        {
            h = SplitMix64(h);
            std::swap(order_[i - 1], order_[static_cast<std::size_t>(h % i)]);
        }
    }
    else
    {
        // Reverse standings: the leader rides last, knowing the score to beat.
        const std::vector<std::size_t> standings = Standings();
        for (auto it = standings.rbegin(); it != standings.rend(); ++it)
        {
            if (EntrantRidesRound(*it, round_))
            {
                order_.push_back(*it);
            }
        }
    }
    RideRivalsUntilPlayerOrEnd();
}

void R8EventNight::RideRival(std::size_t e)
{
    const std::size_t bull = DrawBullIndex(e, round_);
    const std::uint64_t seed = DrawSeed(e, round_);
    EventRideResult ride = RideScripted(
        rivals_[e - 1], bulls_[bull].base, seed, DeriveSeed(config_.event_seed, e, round_, kSaltForm));
    ride.bull_index = bull;
    entrants_[e].rides[round_] = ride;
}

void R8EventNight::RideRivalsUntilPlayerOrEnd()
{
    while (next_rider_ < order_.size() && order_[next_rider_] != PlayerIndex())
    {
        RideRival(order_[next_rider_]);
        ++next_rider_;
    }
    if (next_rider_ >= order_.size())
    {
        round_resolved_ = true; // the player is not in this round (missed the short go)
    }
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
    ++next_rider_; // past the player
    while (next_rider_ < order_.size())
    {
        RideRival(order_[next_rider_]);
        ++next_rider_;
    }
    round_resolved_ = true;
}

void R8EventNight::ResolveRoundWithoutPlayer()
{
    if (!started_ || finished_ || round_resolved_ || PlayerRidesCurrentRound())
    {
        return;
    }
    RideRivalsUntilPlayerOrEnd();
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
    StartRound();
    return true;
}

R8EventNight::LeadTarget R8EventNight::PlayerPlaceTarget(std::size_t place) const
{
    LeadTarget target{};
    if (!started_ || finished_ || !PlayerRidesCurrentRound() || round_resolved_ || place == 0)
    {
        return target;
    }
    // A qualified ride this round gives the player one more counted ride. Anyone with more
    // counted rides already finishes ahead; anyone level on rides is passed on points
    // (equal points go to the other rider: assume their best ride is better).
    const EventEntrant& you = entrants_[PlayerIndex()];
    const int rides_after = you.QualifiedRides() + 1;
    const double aggregate = you.Aggregate();
    std::size_t ahead_regardless = 0;
    std::size_t first_ahead = PlayerIndex();
    std::vector<std::size_t> level;
    for (const std::size_t e : Standings())
    {
        if (e == PlayerIndex())
        {
            continue;
        }
        if (entrants_[e].QualifiedRides() > rides_after)
        {
            if (ahead_regardless++ == 0)
            {
                first_ahead = e;
            }
        }
        else if (entrants_[e].QualifiedRides() == rides_after)
        {
            level.push_back(e); // Standings order: highest aggregate first
        }
    }
    if (ahead_regardless >= place)
    {
        target.leader = first_ahead;
        return target;
    }
    const std::size_t may_stay_ahead = place - 1 - ahead_regardless;
    if (level.size() <= may_stay_ahead)
    {
        target.can_lead = true;
        target.any_ride_leads = true;
        const std::vector<std::size_t> standings = Standings();
        target.leader = standings.front() == PlayerIndex() && standings.size() > 1 ? standings[1] : standings.front();
        return target;
    }
    target.leader = level[may_stay_ahead];
    target.points_needed = entrants_[target.leader].Aggregate() - aggregate + 0.5;
    target.can_lead = target.points_needed <= kMaxRideTotal;
    if (target.points_needed <= 0.0)
    {
        // Already ahead on points even with zero for this ride: any qualified ride does it.
        target.any_ride_leads = true;
        target.points_needed = 0.0;
    }
    return target;
}

R8EventNight::LeadTarget R8EventNight::PlayerLeadTarget() const
{
    return PlayerPlaceTarget(1);
}

bool R8EventNight::IsCutRound() const
{
    return started_ && !finished_ && !rounds_[round_].short_go && round_ + 1 < rounds_.size() &&
        rounds_[round_ + 1].short_go;
}

R8EventNight::LeadTarget R8EventNight::PlayerCutTarget() const
{
    return IsCutRound() ? PlayerPlaceTarget(config_.short_go_size) : LeadTarget{};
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

std::vector<std::size_t> R8EventNight::StandingsAfterRiders(std::size_t ridden) const
{
    if (finished_ || ridden >= order_.size())
    {
        return Standings();
    }
    const std::vector<EventEntrant> as_posted = EntrantsAfterRiders(ridden);
    std::vector<std::size_t> order(as_posted.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(), [&as_posted](std::size_t a, std::size_t b) {
        return BetterStanding(as_posted[a], as_posted[b]);
    });
    return order;
}

std::vector<EventEntrant> R8EventNight::EntrantsAfterRiders(std::size_t ridden) const
{
    std::vector<EventEntrant> as_posted = entrants_;
    if (!finished_)
    {
        for (std::size_t i = ridden; i < order_.size(); ++i)
        {
            as_posted[order_[i]].rides[round_] = EventRideResult{};
        }
    }
    return as_posted;
}

std::vector<std::size_t> R8EventNight::RoundRankingAfterRiders(std::size_t ridden) const
{
    if (finished_)
    {
        return RoundRanking(rounds_.size() - 1);
    }
    std::vector<std::size_t> ranking = RoundRanking(round_);
    if (ridden >= order_.size())
    {
        return ranking;
    }
    std::vector<bool> posted(entrants_.size(), false);
    for (std::size_t i = 0; i < ridden; ++i)
    {
        posted[order_[i]] = true;
    }
    std::vector<std::size_t> shown;
    for (const std::size_t e : ranking)
    {
        if (posted[e])
        {
            shown.push_back(e);
        }
    }
    return shown;
}

std::size_t R8EventNight::PlayerOrderPosition() const
{
    for (std::size_t i = 0; i < order_.size(); ++i)
    {
        if (order_[i] == PlayerIndex())
        {
            return i;
        }
    }
    return order_.size();
}

EventRideResult R8EventNight::RideScripted(
    const RivalProfile& rival,
    const RideSimConfig& base,
    std::uint64_t bull_seed,
    std::uint64_t form_seed)
{
    const Rules::RideEvaluationResult eval = RideScriptedEvaluation(rival, base, bull_seed, form_seed);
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

Rules::RideEvaluationResult R8EventNight::RideScriptedEvaluation(
    const RivalProfile& rival,
    const RideSimConfig& base,
    std::uint64_t bull_seed,
    std::uint64_t form_seed)
{
    RideSimConfig config = base;
    config.bull_seed = bull_seed;
    config.assistance_level = 0;

    R8RideSimulation sim;
    sim.Begin(config);
    R8ScriptedRider rider;
    rider.Begin(rival, form_seed, sim.DtSeconds());
    while (sim.IsActive())
    {
        const Core::RideInputCommand in = rider.Next(sim);
        rider.Observe(sim.Step(in));
    }
    return sim.Evaluation();
}

} // namespace R8::Sim
