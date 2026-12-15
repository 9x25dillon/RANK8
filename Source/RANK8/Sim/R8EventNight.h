// RANK//8 — Event Night: a fictional multi-round bull-riding event with a field
// of scripted rival riders who ride the same authoritative simulation as the
// player (design §2.2 "Event Night"). Engine-independent; no Unreal headers.

#pragma once

#include "Sim/R8RideSimulation.h"
#include "Sim/R8ScriptedRider.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace R8::Sim
{

/** The default fictional field of seven rivals, strongest first. */
[[nodiscard]] std::vector<RivalProfile> DefaultRivalField();

/** One bull available to the event, with the base config its rides start from. */
struct EventBullEntry
{
    std::string id;
    std::string display_name;
    RideSimConfig base{};
};

/** One round of the card: which bulls are in its pen (indices into the catalog). */
struct EventRoundSpec
{
    std::string label;
    std::vector<std::size_t> pen;
    bool short_go{false};
};

struct EventRideResult
{
    bool ridden{};
    bool qualified{};     // the ride itself made the horn
    bool assisted{};      // declared assist: exhibition only, never counts in standings
    double time_s{};
    double bull_points{};
    double rider_points{};
    double total_points{};
    std::size_t bull_index{};
    std::uint64_t bull_seed{};
    Core::RideFallDirection fall{Core::RideFallDirection::None};

    /** Qualified and unassisted: counts as a ride in the standings. */
    [[nodiscard]] bool Counts() const { return ridden && qualified && !assisted; }
};

struct EventEntrant
{
    std::string name;
    std::string hometown;
    bool is_player{};
    std::vector<EventRideResult> rides; // one slot per round

    [[nodiscard]] int QualifiedRides() const;
    [[nodiscard]] double Aggregate() const;
    [[nodiscard]] double BestRide() const;
    /** Seconds survived across every ride taken, counted or not (tie-break: hanging on 7.9 s beats 1.4 s). */
    [[nodiscard]] double RideSeconds() const;
};

struct EventNightConfig
{
    std::uint64_t event_seed{1};
    std::size_t short_go_size{4};
};

/**
 * Event flow: each round starts by riding every rival ahead of the player in the
 * riding order (through `R8RideSimulation`, on their own draws). The player rides
 * their draw, then `RecordPlayerRide` rides the rest; a player who missed the
 * short go sits it out and the field rides it at once. `AdvanceRound` moves on.
 * Results depend only on each rider's own seeds, never on the order. Standings rank by qualified rides, then aggregate
 * points, then best single ride, then total seconds ridden, then entry order
 * (only for exact ties). The same event seed and
 * player results always produce the same event.
 */
class R8EventNight
{
public:
    /**
     * Start an event. `rounds` index into `bulls`. The player is entrant 0;
     * rivals follow in the given order. Returns false (with `error`) on an
     * empty field, an empty card or a pen index out of range.
     */
    bool Begin(
        const EventNightConfig& config,
        std::vector<EventBullEntry> bulls,
        std::vector<EventRoundSpec> rounds,
        std::vector<RivalProfile> rivals,
        std::string player_name,
        std::string& error);

    /**
     * Three long rounds and a short go, built from whichever of the stock
     * bull ids are present in `bulls`. Empty when a round would have no bull.
     */
    [[nodiscard]] static std::vector<EventRoundSpec> DefaultCard(const std::vector<EventBullEntry>& bulls);

    [[nodiscard]] bool IsStarted() const { return started_; }
    [[nodiscard]] bool IsFinished() const { return finished_; }
    [[nodiscard]] std::size_t CurrentRound() const { return round_; }
    [[nodiscard]] std::size_t RoundCount() const { return rounds_.size(); }
    [[nodiscard]] const EventRoundSpec& Round(std::size_t index) const { return rounds_.at(index); }
    [[nodiscard]] bool RoundResolved() const { return round_resolved_; }
    [[nodiscard]] const EventNightConfig& Config() const { return config_; }

    /** Whether the player has a ride this round (always in long rounds; short go only if they made it). */
    [[nodiscard]] bool PlayerRidesCurrentRound() const;
    [[nodiscard]] bool EntrantRidesRound(std::size_t entrant, std::size_t round) const;

    /** The player's draw this round: catalog bull and bull seed. */
    [[nodiscard]] const EventBullEntry& PlayerDrawBull() const;
    [[nodiscard]] std::uint64_t PlayerDrawSeed() const;
    [[nodiscard]] std::size_t DrawBullIndex(std::size_t entrant, std::size_t round) const;
    [[nodiscard]] std::uint64_t DrawSeed(std::size_t entrant, std::size_t round) const;

    /** Post the player's ride for this round, then ride every rival. No-op if already resolved. */
    void RecordPlayerRide(const Rules::RideEvaluationResult& evaluation, bool assisted);

    /** Ride every rival for a round the player is not in (missed short go). */
    void ResolveRoundWithoutPlayer();

    /** Move to the next round once this one is resolved; finishes after the last. Returns false if not resolved. */
    bool AdvanceRound();

    /**
     * This round's riding order (entrant indices). Round 1 is a seeded draw; later rounds
     * and the short go run in reverse standings, so the leader rides last. Riders ahead of
     * the player have already ridden when the round starts; the rest ride after the player.
     */
    [[nodiscard]] const std::vector<std::size_t>& RidingOrder() const { return order_; }
    /** How many riders in RidingOrder() have ridden this round so far. */
    [[nodiscard]] std::size_t RiddenCount() const { return next_rider_; }

    /** What the player's ride this round needs to take over first place, given who has ridden so far. */
    struct LeadTarget
    {
        bool can_lead{};               // a qualified ride this round can put the player first
        bool any_ride_leads{};         // any qualified ride does it (nobody else would be level on rides)
        double points_needed{};        // otherwise: the total (out of 100) needed; ties go the other way
        std::size_t leader{};          // who the player is chasing
    };
    [[nodiscard]] LeadTarget PlayerLeadTarget() const;

    /** The last long round: the standings after it pick the short-go field. */
    [[nodiscard]] bool IsCutRound() const;
    /**
     * In the cut round, what the player's ride needs to sit inside the short-go places on
     * the results posted so far (riders still to come can push the cut up). `leader` is
     * the rider to pass. Empty (can_lead false) outside the cut round.
     */
    [[nodiscard]] LeadTarget PlayerCutTarget() const;

    /** Highest possible ride total (bull 50 + rider 50); a target above it cannot be reached. */
    static constexpr double kMaxRideTotal = 100.0;

    /** Entrant indices, best first. */
    [[nodiscard]] std::vector<std::size_t> Standings() const;

    /**
     * For revealing a resolved round one rider at a time: the standings as they stood once
     * the first `ridden` riders of this round's order had posted (later riders' rides this
     * round left out). `ridden >= RidingOrder().size()` gives Standings().
     */
    [[nodiscard]] std::vector<std::size_t> StandingsAfterRiders(std::size_t ridden) const;
    /** Every entrant's record as it stood once the first `ridden` riders of this round had posted. */
    [[nodiscard]] std::vector<EventEntrant> EntrantsAfterRiders(std::size_t ridden) const;
    /** This round's ranking restricted to the first `ridden` riders of the order. */
    [[nodiscard]] std::vector<std::size_t> RoundRankingAfterRiders(std::size_t ridden) const;
    /** The player's position in this round's riding order, or RidingOrder().size() if they sit it out. */
    [[nodiscard]] std::size_t PlayerOrderPosition() const;

    /** Entrant indices who rode `round`, best ride first (qualified, then points, then time). */
    [[nodiscard]] std::vector<std::size_t> RoundRanking(std::size_t round) const;

    [[nodiscard]] const std::vector<EventEntrant>& Entrants() const { return entrants_; }
    [[nodiscard]] const std::vector<EventBullEntry>& Bulls() const { return bulls_; }
    [[nodiscard]] const std::vector<RivalProfile>& Rivals() const { return rivals_; }
    [[nodiscard]] static constexpr std::size_t PlayerIndex() { return 0; }

    /** Same ride as RideScripted, returning the full rules evaluation (judge's card included). */
    [[nodiscard]] static Rules::RideEvaluationResult RideScriptedEvaluation(
        const RivalProfile& rival,
        const RideSimConfig& base,
        std::uint64_t bull_seed,
        std::uint64_t form_seed);

    /** Ride one scripted rival on `base` with `bull_seed`; `form_seed` draws their form for this ride. */
    [[nodiscard]] static EventRideResult RideScripted(
        const RivalProfile& rival,
        const RideSimConfig& base,
        std::uint64_t bull_seed,
        std::uint64_t form_seed);

private:
    [[nodiscard]] LeadTarget PlayerPlaceTarget(std::size_t place) const;
    void StartRound();
    void RideRival(std::size_t entrant);
    void RideRivalsUntilPlayerOrEnd();
    void SelectShortGoField();

    EventNightConfig config_{};
    std::vector<EventBullEntry> bulls_{};
    std::vector<EventRoundSpec> rounds_{};
    std::vector<RivalProfile> rivals_{};
    std::vector<EventEntrant> entrants_{};
    std::vector<bool> short_go_field_{}; // per entrant; valid once a short-go round is current
    std::vector<std::size_t> order_{};
    std::size_t next_rider_{};
    std::size_t round_{};
    bool round_resolved_{};
    bool started_{};
    bool finished_{};
};

} // namespace R8::Sim
