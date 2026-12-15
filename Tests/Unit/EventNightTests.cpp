// RANK//8 — Event Night tests: rival field, seeded draws, standings, short go,
// assist segregation and determinism. Engine-independent.
//
//   rank8_event_night_tests              run the checks (CTest)
//   rank8_event_night_tests --print [s]  play event seed s with a passive player and print it
//   rank8_event_night_tests --field [n]  each rival's qualify rate and mean points per round over n events

#include "Sim/R8EventNight.h"
#include "Sim/R8ProfileLoader.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#ifndef R8_DATA_DIR
#error "R8_DATA_DIR must point at Data/"
#endif

namespace
{

using R8::Sim::EventBullEntry;
using R8::Sim::R8EventNight;

int failures = 0;

void Expect(bool ok, const std::string& msg)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << msg << '\n';
        ++failures;
    }
}

std::vector<EventBullEntry> LoadCatalog()
{
    std::vector<EventBullEntry> bulls;
    for (const std::string& id : R8::Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR))
    {
        EventBullEntry entry{};
        R8::Sim::LoadedBullProfile meta{};
        std::string error;
        if (R8::Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(R8_DATA_DIR, id, entry.base, &meta, error))
        {
            entry.id = meta.identity;
            entry.display_name = meta.display_name;
            bulls.push_back(entry);
        }
        else
        {
            std::cerr << "could not load bull " << id << ": " << error << '\n';
        }
    }
    return bulls;
}

R8::Rules::RideEvaluationResult FakeRide(bool qualified, double total)
{
    R8::Rules::RideEvaluationResult eval{};
    eval.completed = true;
    eval.qualified = qualified;
    eval.official_time_s = qualified ? 8.0 : 3.25;
    eval.bull_points = qualified ? total / 2.0 : 20.0;
    eval.rider_points = qualified ? total / 2.0 : 0.0;
    eval.has_rider_score = qualified;
    eval.total_points = qualified ? total : 0.0;
    return eval;
}

// Plays every round; the player posts `player_rides[r]` when they ride.
void PlayThrough(R8EventNight& event, const std::vector<R8::Rules::RideEvaluationResult>& player_rides, bool assisted = false)
{
    while (!event.IsFinished())
    {
        if (event.PlayerRidesCurrentRound())
        {
            event.RecordPlayerRide(player_rides.at(event.CurrentRound()), assisted);
        }
        else
        {
            event.ResolveRoundWithoutPlayer();
        }
        event.AdvanceRound();
    }
}

bool StartDefault(R8EventNight& event, const std::vector<EventBullEntry>& bulls, std::uint64_t seed)
{
    std::string error;
    const bool ok = event.Begin({seed, 4}, bulls, R8EventNight::DefaultCard(bulls), R8::Sim::DefaultRivalField(), "You", error);
    if (!ok)
    {
        std::cerr << "Begin failed: " << error << '\n';
    }
    return ok;
}

void TestBeginValidation(const std::vector<EventBullEntry>& bulls)
{
    R8EventNight event;
    std::string error;
    Expect(!event.Begin({1, 4}, {}, {{"R1", {0}, false}}, R8::Sim::DefaultRivalField(), "You", error),
        "Begin rejects an empty bull catalog");
    Expect(!event.Begin({1, 4}, bulls, {{"R1", {99}, false}}, R8::Sim::DefaultRivalField(), "You", error),
        "Begin rejects a pen index outside the catalog");
    Expect(!event.Begin({1, 4}, bulls, {{"R1", {}, false}}, R8::Sim::DefaultRivalField(), "You", error),
        "Begin rejects an empty pen");
    Expect(!event.Begin({1, 4}, bulls, R8EventNight::DefaultCard(bulls), {}, "You", error),
        "Begin rejects an empty rival field");

    const auto card = R8EventNight::DefaultCard(bulls);
    Expect(card.size() == 4, "default card has 3 long rounds and a short go");
    Expect(!card.empty() && card.back().short_go, "last round of the default card is the short go");
    for (const auto& round : card)
    {
        for (std::size_t b : round.pen)
        {
            Expect(bulls[b].id != "PracticeBull_00", "the practice bull is never drawn at Event Night");
        }
    }
}

void TestDrawsAreSeededAndInPen(const std::vector<EventBullEntry>& bulls)
{
    R8EventNight a;
    R8EventNight b;
    R8EventNight c;
    if (!StartDefault(a, bulls, 7) || !StartDefault(b, bulls, 7) || !StartDefault(c, bulls, 8))
    {
        ++failures;
        return;
    }
    bool any_difference = false;
    std::set<std::uint64_t> seeds;
    for (std::size_t r = 0; r < a.RoundCount(); ++r)
    {
        for (std::size_t e = 0; e < a.Entrants().size(); ++e)
        {
            Expect(a.DrawSeed(e, r) == b.DrawSeed(e, r) && a.DrawBullIndex(e, r) == b.DrawBullIndex(e, r),
                "same event seed gives the same draw");
            any_difference = any_difference || a.DrawSeed(e, r) != c.DrawSeed(e, r);
            Expect(a.DrawSeed(e, r) >= 1 && a.DrawSeed(e, r) <= 1000000, "draw seeds are in [1, 1e6]");
            const auto& pen = a.Round(r).pen;
            Expect(std::find(pen.begin(), pen.end(), a.DrawBullIndex(e, r)) != pen.end(), "draws come from the round's pen");
            seeds.insert(a.DrawSeed(e, r));
        }
    }
    Expect(any_difference, "a different event seed changes the draw");
    Expect(seeds.size() > a.RoundCount() * a.Entrants().size() / 2, "entrants do not all share one bull seed");
}

void TestDeterministicEvent(const std::vector<EventBullEntry>& bulls)
{
    const std::vector<R8::Rules::RideEvaluationResult> rides{FakeRide(true, 80.0), FakeRide(false, 0.0),
        FakeRide(true, 84.5), FakeRide(true, 86.0)};
    R8EventNight a;
    R8EventNight b;
    if (!StartDefault(a, bulls, 42) || !StartDefault(b, bulls, 42))
    {
        ++failures;
        return;
    }
    PlayThrough(a, rides);
    PlayThrough(b, rides);
    Expect(a.Standings() == b.Standings(), "same seed and player rides give the same standings");
    for (std::size_t e = 0; e < a.Entrants().size(); ++e)
    {
        for (std::size_t r = 0; r < a.RoundCount(); ++r)
        {
            const auto& x = a.Entrants()[e].rides[r];
            const auto& y = b.Entrants()[e].rides[r];
            Expect(x.ridden == y.ridden && x.qualified == y.qualified && x.time_s == y.time_s &&
                       x.total_points == y.total_points,
                "rival ride results are bit-identical for the same seed");
        }
    }
}

void TestRivalsRideTheRealSimulation(const std::vector<EventBullEntry>& bulls)
{
    // A rider who does nothing must not qualify; a fast, sharp rider should mostly qualify.
    R8::Sim::RivalProfile passive{"Passive", "", 0.0, 0.0, 0.0F, 0, 0.0F, 0.0, 0};
    R8::Sim::RivalProfile sharp{"Sharp", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0};
    const EventBullEntry* iron = nullptr;
    for (const auto& b : bulls)
    {
        if (b.id == "TestBull_01")
        {
            iron = &b;
        }
    }
    Expect(iron != nullptr, "TestBull_01 is in the catalog");
    if (!iron)
    {
        return;
    }
    int passive_q = 0;
    int sharp_q = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto p = R8EventNight::RideScripted(passive, iron->base, seed, seed);
        const auto s = R8EventNight::RideScripted(sharp, iron->base, seed, seed);
        passive_q += p.qualified ? 1 : 0;
        sharp_q += s.qualified ? 1 : 0;
        Expect(p.ridden && s.ridden, "scripted rides are marked ridden");
        Expect(!p.qualified ? p.total_points == 0.0 : true, "non-qualified rides carry no total score");
        Expect(s.qualified ? (s.total_points > 0.0 && s.time_s >= 8.0) : s.time_s < 8.0,
            "qualified rides reach the horn and score");
    }
    Expect(passive_q == 0, "a passive rival never qualifies on Iron Chute");
    Expect(sharp_q >= 15, "a sharp zero-delay rival qualifies on most Iron Chute seeds (got " + std::to_string(sharp_q) + "/20)");
}

void TestStandingsOrdering(const std::vector<EventBullEntry>& bulls)
{
    R8EventNight event;
    if (!StartDefault(event, bulls, 3))
    {
        ++failures;
        return;
    }
    PlayThrough(event, {FakeRide(true, 70.0), FakeRide(true, 70.0), FakeRide(true, 70.0), FakeRide(true, 70.0)});
    const auto order = event.Standings();
    Expect(order.size() == event.Entrants().size(), "standings list every entrant");
    for (std::size_t i = 1; i < order.size(); ++i)
    {
        const auto& prev = event.Entrants()[order[i - 1]];
        const auto& cur = event.Entrants()[order[i]];
        const bool ok = prev.QualifiedRides() > cur.QualifiedRides() ||
            (prev.QualifiedRides() == cur.QualifiedRides() &&
                (prev.Aggregate() > cur.Aggregate() ||
                    (prev.Aggregate() == cur.Aggregate() &&
                        (prev.BestRide() > cur.BestRide() ||
                            (prev.BestRide() == cur.BestRide() && prev.RideSeconds() >= cur.RideSeconds())))));
        Expect(ok, "standings rank by rides, then aggregate, then best ride, then seconds ridden");
    }
}

void TestTieBreakOnSecondsRidden(const std::vector<EventBullEntry>& bulls)
{
    // Rivals who never stay on: a player who bucks off at 0.5 s must not out-rank a rival who lasted longer.
    R8::Sim::RivalProfile passive{"Passive", "", 0.0, 0.0, 0.0F, 0, 0.0F, 0.0, 0};
    R8EventNight event;
    std::string error;
    if (!event.Begin({2, 1}, bulls, {{"R1", {0}, false}}, {passive}, "You", error))
    {
        ++failures;
        return;
    }
    auto early = FakeRide(false, 0.0);
    early.official_time_s = 0.5;
    event.RecordPlayerRide(early, false);
    const auto& rival = event.Entrants()[1].rides[0];
    Expect(!rival.Counts() && rival.time_s > 0.5, "passive rival bucks off later than 0.5 s");
    Expect(event.Standings().front() == 1, "with no rides on either side, more seconds ridden ranks higher (not entry order)");
}

void TestRidingOrder(const std::vector<EventBullEntry>& bulls)
{
    R8EventNight a;
    R8EventNight b;
    if (!StartDefault(a, bulls, 21) || !StartDefault(b, bulls, 21))
    {
        ++failures;
        return;
    }
    Expect(a.RidingOrder() == b.RidingOrder(), "round 1 order is seeded");
    Expect(a.RidingOrder().size() == a.Entrants().size(), "everyone rides round 1");
    // Everyone ahead of the player has ridden before the player's ride; nobody after.
    const auto& order = a.RidingOrder();
    const std::size_t you = static_cast<std::size_t>(std::find(order.begin(), order.end(), R8EventNight::PlayerIndex()) - order.begin());
    Expect(a.RiddenCount() == you, "riders ahead of the player ride when the round starts");
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        Expect(a.Entrants()[order[i]].rides[0].ridden == (i < you), "only riders ahead of the player have results before the player rides");
    }
    a.RecordPlayerRide(FakeRide(true, 80.0), false);
    Expect(a.RoundResolved() && a.RiddenCount() == order.size(), "the rest ride after the player");

    // Later rounds: reverse standings, leader last.
    a.AdvanceRound();
    const auto standings = a.Standings();
    const auto& order2 = a.RidingOrder();
    Expect(!order2.empty() && order2.back() == standings.front(), "round 2: the leader rides last");
    Expect(!order2.empty() && order2.front() == standings.back(), "round 2: the last-placed rider goes first");
}

void TestRevealAfterRiders(const std::vector<EventBullEntry>& bulls)
{
    // Revealing a resolved round rider by rider replays the standings as they stood.
    for (std::uint64_t seed : {5ULL, 21ULL, 580001ULL})
    {
        R8EventNight event;
        if (!StartDefault(event, bulls, seed))
        {
            ++failures;
            return;
        }
        event.RecordPlayerRide(FakeRide(true, 78.0), false);
        event.AdvanceRound(); // round 2: real prior standings to move
        const std::size_t you = event.PlayerOrderPosition();
        Expect(you < event.RidingOrder().size() && event.RidingOrder()[you] == R8EventNight::PlayerIndex(),
            "the player's order position points at the player");
        const auto before = event.Standings();
        Expect(event.StandingsAfterRiders(you) == before, "before the player rides, the reveal shows the live standings");
        event.RecordPlayerRide(FakeRide(true, 81.5), false);
        const std::size_t n = event.RidingOrder().size();
        Expect(event.StandingsAfterRiders(you) == before, "hiding the player and everyone after replays the pre-ride standings");
        Expect(event.StandingsAfterRiders(n) == event.Standings(), "a full reveal is the final standings");
        Expect(event.RoundRankingAfterRiders(n) == event.RoundRanking(event.CurrentRound()), "a full reveal is the full round");
        for (std::size_t k = 0; k <= n; ++k)
        {
            Expect(event.RoundRankingAfterRiders(k).size() == k, "each step of the reveal posts exactly one more ride");
            // What the board prints must be the record as posted, not the final one.
            const auto posted = event.EntrantsAfterRiders(k);
            for (std::size_t i = 0; i < n; ++i)
            {
                const std::size_t e = event.RidingOrder()[i];
                const bool shown = posted[e].rides[event.CurrentRound()].ridden;
                Expect(shown == (i < k), "a rider's ride this round shows only once they have posted");
                if (i >= k)
                {
                    Expect(posted[e].QualifiedRides() <= event.Entrants()[e].QualifiedRides(), "a hidden ride never adds to the record");
                }
            }
        }
    }
}

void TestLeadTarget(const std::vector<EventBullEntry>& bulls)
{
    // Two rivals: one who always rides (kp high), one who never does. Check the target arithmetic.
    R8::Sim::RivalProfile rider{"Rider", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0};
    R8::Sim::RivalProfile passive{"Passive", "", 0.0, 0.0, 0.0F, 0, 0.0F, 0.0, 0};
    R8EventNight event;
    std::string error;
    std::size_t practice = 0;
    for (std::size_t i = 0; i < bulls.size(); ++i)
    {
        practice = bulls[i].id == "PracticeBull_00" ? i : practice;
    }
    if (!event.Begin({4, 4}, bulls, {{"R1", {practice}, false}, {"R2", {practice}, false}}, {rider, passive}, "You", error))
    {
        ++failures;
        return;
    }
    event.RecordPlayerRide(FakeRide(true, 70.0), false);
    event.AdvanceRound();
    const auto& r1 = event.Entrants()[1];
    Expect(r1.QualifiedRides() == 1, "the sharp rival rides the practice bull");
    // Round 2: player and rival level on one ride each. If the rival has ridden already, the
    // target is exact; otherwise the player chases the round-1 gap.
    const auto target = event.PlayerLeadTarget();
    const auto& rival = event.Entrants()[1];
    const int rides_after = event.Entrants()[0].QualifiedRides() + 1; // 2
    if (rival.QualifiedRides() > rides_after)
    {
        Expect(!target.can_lead, "cannot lead a rival with more rides than you can reach");
    }
    else if (rival.QualifiedRides() == rides_after)
    {
        // Rival already posted a second ride this round: exact points target.
        Expect(target.can_lead && !target.any_ride_leads, "level with a rival who has posted: points decide");
        Expect(std::abs(target.points_needed - (rival.Aggregate() - 70.0 + 0.5)) < 1e-9,
            "target is the rival's aggregate minus yours, plus half a point");
    }
    else
    {
        // Rival has one ride (rides after you this round): any qualified ride puts you level-plus.
        Expect(target.can_lead && target.any_ride_leads, "a second ride leads a rival still on one");
    }
    Expect(target.leader == 1, "the player chases the rival who rides, not the one who never does");
}

/** Entrants a hypothetical player ride of `points` (qualified) would leave ahead, ties going to them. */
std::size_t RidersAheadWith(const R8EventNight& event, double points)
{
    const auto& entrants = event.Entrants();
    const int rides = entrants[0].QualifiedRides() + 1;
    const double aggregate = entrants[0].Aggregate() + points;
    std::size_t ahead = 0;
    for (std::size_t e = 1; e < entrants.size(); ++e)
    {
        const int r = entrants[e].QualifiedRides();
        ahead += (r > rides || (r == rides && entrants[e].Aggregate() >= aggregate)) ? 1U : 0U;
    }
    return ahead;
}

void TestCutTarget(const std::vector<EventBullEntry>& bulls)
{
    // Three riders who can ride, two who never do; a 2-rider short go after round 2.
    // The cut target is checked against a brute-force count of who would stay ahead.
    const R8::Sim::RivalProfile sharp{"Sharp", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0};
    const R8::Sim::RivalProfile steady{"Steady", "", 3.0, 0.7, 1.0F, 6, 0.0F, 0.0, 0};
    const R8::Sim::RivalProfile shaky{"Shaky", "", 2.0, 0.3, 1.0F, 20, 0.0F, 0.0, 0};
    const R8::Sim::RivalProfile passive{"Passive", "", 0.0, 0.0, 0.0F, 0, 0.0F, 0.0, 0};
    std::size_t iron = 0;
    for (std::size_t i = 0; i < bulls.size(); ++i)
    {
        iron = bulls[i].id == "TestBull_01" ? i : iron;
    }
    int exact = 0;
    int any = 0;
    int out = 0;
    for (std::uint64_t seed = 1; seed <= 24; ++seed)
    {
        for (const double first : {-1.0, 62.0, 80.0})
        {
            R8EventNight event;
            std::string error;
            if (!event.Begin({seed, 2}, bulls,
                    {{"R1", {iron}, false}, {"R2", {iron}, false}, {"SG", {iron}, true}},
                    {sharp, steady, shaky, passive, passive}, "You", error))
            {
                ++failures;
                return;
            }
            Expect(!event.IsCutRound() && !event.PlayerCutTarget().can_lead, "round 1 is not the cut round");
            event.RecordPlayerRide(first < 0.0 ? FakeRide(false, 0.0) : FakeRide(true, first), false);
            event.AdvanceRound();
            Expect(event.IsCutRound(), "the round before the short go is the cut round");
            const auto cut = event.PlayerCutTarget();
            if (!cut.can_lead)
            {
                ++out;
                Expect(RidersAheadWith(event, R8EventNight::kMaxRideTotal) >= 2, "out of reach means even 100 misses");
            }
            else if (cut.any_ride_leads)
            {
                ++any;
                Expect(RidersAheadWith(event, 0.0) < 2, "any ride makes it: a zero-point ride is inside the cut");
            }
            else
            {
                ++exact;
                Expect(RidersAheadWith(event, cut.points_needed) < 2, "the target is enough");
                Expect(RidersAheadWith(event, cut.points_needed - 0.5) >= 2, "half a point less is not");
                Expect(cut.leader != 0 && event.Entrants()[cut.leader].QualifiedRides() == event.Entrants()[0].QualifiedRides() + 1,
                    "the rider to pass is level on rides");
            }
            const auto lead = event.PlayerLeadTarget();
            if (lead.can_lead && !lead.any_ride_leads && cut.can_lead && !cut.any_ride_leads)
            {
                Expect(lead.points_needed >= cut.points_needed, "leading never needs less than making the cut");
            }
        }
    }
    Expect(exact > 0 && any > 0, "the sweep covers both a points target and an any-ride cut");
    std::cout << "cut target cases: points " << exact << ", any ride " << any << ", out of reach " << out << "\n";
}

void TestShortGoField(const std::vector<EventBullEntry>& bulls)
{
    // Player buck-offs every long round: they must miss a 4-rider short go
    // only if at least four rivals have a counted ride.
    R8EventNight event;
    if (!StartDefault(event, bulls, 11))
    {
        ++failures;
        return;
    }
    for (int r = 0; r < 3; ++r)
    {
        Expect(event.PlayerRidesCurrentRound(), "player rides every long round");
        event.RecordPlayerRide(FakeRide(false, 0.0), false);
        Expect(event.RoundResolved(), "recording the player's ride resolves the round");
        event.AdvanceRound();
    }
    Expect(event.Round(event.CurrentRound()).short_go, "round 4 is the short go");
    int riders = 0;
    for (std::size_t e = 0; e < event.Entrants().size(); ++e)
    {
        riders += event.EntrantRidesRound(e, event.CurrentRound()) ? 1 : 0;
    }
    Expect(riders == 4, "exactly short_go_size entrants make the short go");
    const auto order = event.Standings();
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        Expect(event.EntrantRidesRound(order[i], event.CurrentRound()) == (i < 4), "the short go is the top 4 by standings");
    }
    if (!event.PlayerRidesCurrentRound())
    {
        Expect(event.RoundResolved(), "a short go without the player is ridden as soon as it starts");
        event.RecordPlayerRide(FakeRide(true, 99.0), false);
        Expect(!event.Entrants()[0].rides[3].ridden, "a player outside the short go cannot post a ride");
        event.ResolveRoundWithoutPlayer();
    }
    else
    {
        event.RecordPlayerRide(FakeRide(false, 0.0), false);
    }
    Expect(event.RoundResolved(), "the short go resolves");
    for (std::size_t e = 0; e < event.Entrants().size(); ++e)
    {
        Expect(event.Entrants()[e].rides[3].ridden == (std::find(order.begin(), order.begin() + 4, e) != order.begin() + 4),
            "only short-go riders have a short-go ride");
    }
    Expect(event.AdvanceRound() && event.IsFinished(), "event finishes after the short go");
    Expect(!event.AdvanceRound(), "AdvanceRound after the finish is refused");
}

void TestAssistedRidesAreExhibition(const std::vector<EventBullEntry>& bulls)
{
    R8EventNight event;
    if (!StartDefault(event, bulls, 5))
    {
        ++failures;
        return;
    }
    event.RecordPlayerRide(FakeRide(true, 90.0), true);
    const auto& ride = event.Entrants()[R8EventNight::PlayerIndex()].rides[0];
    Expect(ride.ridden && ride.qualified && ride.assisted, "assisted ride is recorded as ridden, qualified, assisted");
    Expect(!ride.Counts(), "assisted ride does not count");
    Expect(event.Entrants()[0].QualifiedRides() == 0 && event.Entrants()[0].Aggregate() == 0.0,
        "assisted ride adds no rides or points to the standings");
}

void TestRecordingTwiceIsIgnored(const std::vector<EventBullEntry>& bulls)
{
    R8EventNight event;
    if (!StartDefault(event, bulls, 9))
    {
        ++failures;
        return;
    }
    event.RecordPlayerRide(FakeRide(true, 75.0), false);
    event.RecordPlayerRide(FakeRide(true, 99.0), false);
    Expect(event.Entrants()[0].Aggregate() == 75.0, "a second post in the same round is ignored");
    Expect(!R8EventNight{}.AdvanceRound(), "AdvanceRound on an unstarted event is refused");
}

const char* FallName(R8::Core::RideFallDirection f)
{
    switch (f)
    {
    case R8::Core::RideFallDirection::Forward: return "forward";
    case R8::Core::RideFallDirection::Back: return "back";
    case R8::Core::RideFallDirection::None: return "-";
    default: return "side";
    }
}

int PrintEvent(const std::vector<EventBullEntry>& bulls, std::uint64_t seed)
{
    R8EventNight event;
    if (!StartDefault(event, bulls, seed))
    {
        return 1;
    }
    std::vector<R8::Rules::RideEvaluationResult> none(event.RoundCount(), FakeRide(false, 0.0));
    PlayThrough(event, none);
    std::printf("EVENT NIGHT seed %llu (player bucked off every round)\n", static_cast<unsigned long long>(seed));
    for (std::size_t r = 0; r < event.RoundCount(); ++r)
    {
        std::printf("\n%s\n", event.Round(r).label.c_str());
        for (std::size_t e : event.RoundRanking(r))
        {
            const auto& ride = event.Entrants()[e].rides[r];
            std::printf("  %-16s %-12s seed %7llu  %5.2fs  %s  %5.1f  fall %s\n", event.Entrants()[e].name.c_str(),
                event.Bulls()[ride.bull_index].display_name.c_str(), static_cast<unsigned long long>(ride.bull_seed),
                ride.time_s, ride.Counts() ? "QUAL" : "    ", ride.total_points, FallName(ride.fall));
        }
    }
    std::printf("\nFINAL STANDINGS\n");
    int place = 1;
    for (std::size_t e : event.Standings())
    {
        const auto& en = event.Entrants()[e];
        std::printf("  %d. %-16s rides %d  aggregate %6.1f  best %5.1f\n", place++, en.name.c_str(),
            en.QualifiedRides(), en.Aggregate(), en.BestRide());
    }
    return 0;
}

int PrintField(const std::vector<EventBullEntry>& bulls, int events)
{
    const auto rivals = R8::Sim::DefaultRivalField();
    std::vector<std::vector<int>> rides(rivals.size(), std::vector<int>(4, 0));
    std::vector<std::vector<int>> quals(rivals.size(), std::vector<int>(4, 0));
    std::vector<double> points(rivals.size(), 0.0);
    std::vector<int> qual_total(rivals.size(), 0);
    std::vector<int> wins(rivals.size() + 1, 0);
    for (int s = 1; s <= events; ++s)
    {
        R8EventNight event;
        if (!StartDefault(event, bulls, static_cast<std::uint64_t>(s)))
        {
            return 1;
        }
        PlayThrough(event, std::vector<R8::Rules::RideEvaluationResult>(event.RoundCount(), FakeRide(false, 0.0)));
        ++wins[event.Standings().front()];
        for (std::size_t i = 0; i < rivals.size(); ++i)
        {
            for (std::size_t r = 0; r < event.RoundCount() && r < 4; ++r)
            {
                const auto& ride = event.Entrants()[i + 1].rides[r];
                rides[i][r] += ride.ridden ? 1 : 0;
                quals[i][r] += ride.Counts() ? 1 : 0;
                if (ride.Counts())
                {
                    points[i] += ride.total_points;
                    ++qual_total[i];
                }
            }
        }
    }
    std::printf("%-16s %8s %8s %8s %8s %9s %6s\n", "rival", "R1", "R2", "R3", "ShortGo", "mean_pts", "wins");
    for (std::size_t i = 0; i < rivals.size(); ++i)
    {
        std::printf("%-16s", rivals[i].name.c_str());
        for (int r = 0; r < 4; ++r)
        {
            if (rides[i][r] == 0)
            {
                std::printf(" %8s", "-");
            }
            else
            {
                std::printf(" %3d/%-4d", quals[i][r], rides[i][r]);
            }
        }
        std::printf(" %9.1f %6d\n", qual_total[i] ? points[i] / qual_total[i] : 0.0, wins[i + 1]);
    }
    std::printf("(player bucked off every round; %d events; player wins %d)\n", events, wins[0]);
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    const std::vector<EventBullEntry> bulls = LoadCatalog();
    if (argc >= 2 && std::strcmp(argv[1], "--print") == 0)
    {
        return PrintEvent(bulls, argc >= 3 ? std::strtoull(argv[2], nullptr, 10) : 1);
    }
    if (argc >= 2 && std::strcmp(argv[1], "--field") == 0)
    {
        return PrintField(bulls, argc >= 3 ? std::atoi(argv[2]) : 100);
    }

    Expect(bulls.size() >= 3, "catalog loads the stock bulls");
    TestBeginValidation(bulls);
    TestDrawsAreSeededAndInPen(bulls);
    TestDeterministicEvent(bulls);
    TestRivalsRideTheRealSimulation(bulls);
    TestStandingsOrdering(bulls);
    TestTieBreakOnSecondsRidden(bulls);
    TestRidingOrder(bulls);
    TestRevealAfterRiders(bulls);
    TestLeadTarget(bulls);
    TestCutTarget(bulls);
    TestShortGoField(bulls);
    TestAssistedRidesAreExhibition(bulls);
    TestRecordingTwiceIsIgnored(bulls);

    if (failures != 0)
    {
        std::cerr << failures << " event night test failure(s)\n";
        return 1;
    }
    std::cout << "EventNightTests: all checks passed\n";
    return 0;
}
