// RANK//8 — score study: distribution of bull and rider marks per bull profile
// and rider skill, with the judge's-card components behind them.
//
//   rank8_score_study [seeds=200]
//
// Used to calibrate RANK8_STANDARD scoring (Docs/rules/scoring.md). Explicitly
// approximate simulation scoring, not any real organisation's judging.

#include "Sim/R8EventNight.h"
#include "Sim/R8ProfileLoader.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
struct Stat
{
    double n{}, sum{}, sq{}, lo{1e9}, hi{-1e9};
    void Add(double v) { n += 1; sum += v; sq += v * v; lo = std::min(lo, v); hi = std::max(hi, v); }
    double Mean() const { return n > 0 ? sum / n : 0.0; }
    double Sd() const { return n > 1 ? std::sqrt(std::max(0.0, sq / n - Mean() * Mean())) : 0.0; }
};
} // namespace

int main(int argc, char** argv)
{
    const int seeds = argc >= 2 ? std::atoi(argv[1]) : 200;
    using R8::Sim::RivalProfile;
    std::vector<RivalProfile> riders = {
        {"ace", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0},
        {"expert", "", 2.0, 0.3, 1.0F, 0, 0.0F, 0.0, 0},
        {"human_200ms", "", 2.0, 0.3, 1.0F, 24, 0.0F, 0.0, 0},
        {"slow_350ms", "", 2.0, 0.3, 1.0F, 42, 0.0F, 0.0, 0},
        {"ace_spur_every", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0, 1, 0.03},
        {"expert_spur_2nd", "", 2.0, 0.3, 1.0F, 0, 0.0F, 0.0, 0, 2, 0.05},
        {"human_spur_every", "", 2.0, 0.3, 1.0F, 24, 0.0F, 0.0, 0, 1, 0.08},
        {"ace_spur_sloppy", "", 4.0, 1.0, 1.0F, 0, 0.0F, 0.0, 0, 1, 0.30},
        {"human_spur_2nd", "", 2.0, 0.3, 1.0F, 24, 0.0F, 0.0, 0, 2, 0.08},
    };
    for (const RivalProfile& r : R8::Sim::DefaultRivalField())
    {
        riders.push_back(r);
    }

    std::printf("%-15s %-15s %5s | %-17s | %-17s | %-17s | kick lift spin powr vary | ctrl comp rhyt pois | spur on/tot\n",
        "bull", "rider", "qual", "bull pts (all)", "rider pts (qual)", "total (qual)");
    for (const std::string& id : R8::Sim::R8ProfileLoader::ListBullProfileIds(R8_DATA_DIR))
    {
        R8::Sim::RideSimConfig base{};
        std::string error;
        if (!R8::Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(R8_DATA_DIR, id, base, nullptr, error))
        {
            std::fprintf(stderr, "%s: %s\n", id.c_str(), error.c_str());
            return 1;
        }
        for (const RivalProfile& rider : riders)
        {
            Stat bull, rider_pts, total;
            double comp[9] = {};
            double spur_on = 0.0, spur_tot = 0.0;
            int qual = 0;
            for (int s = 1; s <= seeds; ++s)
            {
                const auto e = R8::Sim::R8EventNight::RideScriptedEvaluation(rider, base, static_cast<std::uint64_t>(s), static_cast<std::uint64_t>(s) * 7919U);
                bull.Add(e.bull_points);
                const auto& c = e.breakdown;
                comp[0] += c.kick; comp[1] += c.lift; comp[2] += c.spin; comp[3] += c.power; comp[4] += c.variety;
                if (e.qualified)
                {
                    ++qual;
                    rider_pts.Add(e.rider_points);
                    total.Add(e.total_points);
                    comp[5] += c.control; comp[6] += c.composure; comp[7] += c.rhythm; comp[8] += c.poise;
                    spur_on += c.spurs_on_time; spur_tot += c.spurs_total;
                }
            }
            const double qn = std::max(1, qual);
            std::printf("%-15s %-15s %4.0f%% | %4.1f±%3.1f %4.1f-%4.1f | %4.1f±%3.1f %4.1f-%4.1f | %4.1f±%3.1f %4.1f-%4.1f | %.2f %.2f %.2f %.2f %.2f | %.2f %.2f %.2f %.2f | %4.1f/%4.1f\n",
                id.c_str(), rider.name.c_str(), 100.0 * qual / seeds,
                bull.Mean(), bull.Sd(), bull.lo, bull.hi,
                rider_pts.Mean(), rider_pts.Sd(), qual ? rider_pts.lo : 0.0, qual ? rider_pts.hi : 0.0,
                total.Mean(), total.Sd(), qual ? total.lo : 0.0, qual ? total.hi : 0.0,
                comp[0] / seeds, comp[1] / seeds, comp[2] / seeds, comp[3] / seeds, comp[4] / seeds,
                comp[5] / qn, comp[6] / qn, comp[7] / qn, comp[8] / qn, spur_on / qn, spur_tot / qn);
        }
    }
    return 0;
}
