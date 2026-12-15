#include "Sim/R8BullBook.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace R8::Sim
{

namespace
{

const char* TurnLabel(BullAI::TurnPreference pref)
{
    switch (pref)
    {
    case BullAI::TurnPreference::Left: return "Left Spinner";
    case BullAI::TurnPreference::Right: return "Right Spinner";
    case BullAI::TurnPreference::Balanced:
    default: return "Two-Way Spinner";
    }
}

int TurnToInt(BullAI::TurnPreference pref)
{
    switch (pref)
    {
    case BullAI::TurnPreference::Left: return 1;
    case BullAI::TurnPreference::Right: return 2;
    case BullAI::TurnPreference::Balanced:
    default: return 0;
    }
}

BullAI::TurnPreference IntToTurn(int v)
{
    if (v == 1) return BullAI::TurnPreference::Left;
    if (v == 2) return BullAI::TurnPreference::Right;
    return BullAI::TurnPreference::Balanced;
}

} // namespace

void R8BullBook::RecordCompletedRide(
    std::string_view bull_id,
    std::string_view display_name,
    const BullAI::BullProfileParams& bull_params,
    const Rules::RideEvaluationResult& eval)
{
    if (!eval.completed || bull_id.empty())
    {
        return;
    }

    BullBookEntry* target = nullptr;
    for (BullBookEntry& e : entries_)
    {
        if (e.bull_id == bull_id)
        {
            target = &e;
            break;
        }
    }
    if (target == nullptr)
    {
        entries_.push_back(BullBookEntry{std::string(bull_id), std::string(display_name)});
        target = &entries_.back();
    }

    if (!display_name.empty())
    {
        target->display_name = std::string(display_name);
    }
    ++target->attempts;
    if (eval.qualified)
    {
        ++target->qualified_rides;
        if (eval.is_unassisted_competitive && eval.total_points > target->best_unassisted_total_points)
        {
            target->best_unassisted_total_points = eval.total_points;
        }
    }
    target->best_bull_points = std::max(target->best_bull_points, eval.bull_points);
    target->longest_survival_s = std::max(target->longest_survival_s, eval.official_time_s);
    target->observed_turn_pref = bull_params.turn_preference;
    target->observed_nose_dive_share = bull_params.nose_dive_share;
    target->observed_buck_freq_hz = bull_params.buck_frequency_hz;
}

const BullBookEntry* R8BullBook::Find(std::string_view bull_id) const
{
    for (const BullBookEntry& e : entries_)
    {
        if (e.bull_id == bull_id)
        {
            return &e;
        }
    }
    return nullptr;
}

std::string R8BullBook::FormatScoutingNote(std::string_view bull_id) const
{
    const BullBookEntry* e = Find(bull_id);
    if (e == nullptr || e->attempts == 0)
    {
        return "UNSCOUTED — Complete 1 attempt to unlock observed tendencies";
    }

    const char* dive_risk =
        e->observed_nose_dive_share >= 0.40 ? "Heavy Nose-Dive" :
        e->observed_nose_dive_share >= 0.15 ? "Moderate Nose-Dive" : "Clean Hopper (No Dive)";

    char buf[224];
    if (e->best_unassisted_total_points > 0.0)
    {
        std::snprintf(buf, sizeof(buf),
            "%u/%u Qualified  •  Best %.1f pts  •  %s, %.2f Hz, %s",
            e->qualified_rides, e->attempts, e->best_unassisted_total_points,
            TurnLabel(e->observed_turn_pref), e->observed_buck_freq_hz, dive_risk);
    }
    else
    {
        std::snprintf(buf, sizeof(buf),
            "%u/%u Qualified (best %.2fs)  •  %s, %.2f Hz, %s",
            e->qualified_rides, e->attempts, e->longest_survival_s,
            TurnLabel(e->observed_turn_pref), e->observed_buck_freq_hz, dive_risk);
    }
    return buf;
}

bool R8BullBook::SaveToFile(const std::filesystem::path& path, std::string& out_error) const
{
    std::error_code ec;
    if (path.has_parent_path())
    {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream out(path);
    if (!out)
    {
        out_error = "cannot write BullBook: " + path.string();
        return false;
    }
    out << "# RANK8 BullBook v1\n";
    for (const BullBookEntry& e : entries_)
    {
        out << e.bull_id << '\t'
            << e.display_name << '\t'
            << e.attempts << '\t'
            << e.qualified_rides << '\t'
            << e.best_unassisted_total_points << '\t'
            << e.best_bull_points << '\t'
            << e.longest_survival_s << '\t'
            << TurnToInt(e.observed_turn_pref) << '\t'
            << e.observed_nose_dive_share << '\t'
            << e.observed_buck_freq_hz << '\n';
    }
    return true;
}

bool R8BullBook::LoadFromFile(const std::filesystem::path& path, std::string& out_error)
{
    std::ifstream in(path);
    if (!in)
    {
        out_error = "cannot open BullBook: " + path.string();
        return false;
    }

    entries_.clear();
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::istringstream ss(line);
        BullBookEntry e{};
        std::string tok;
        if (!std::getline(ss, e.bull_id, '\t') ||
            !std::getline(ss, e.display_name, '\t'))
        {
            continue;
        }
        if (std::getline(ss, tok, '\t')) e.attempts = static_cast<std::uint32_t>(std::strtoul(tok.c_str(), nullptr, 10));
        if (std::getline(ss, tok, '\t')) e.qualified_rides = static_cast<std::uint32_t>(std::strtoul(tok.c_str(), nullptr, 10));
        if (std::getline(ss, tok, '\t')) e.best_unassisted_total_points = std::strtod(tok.c_str(), nullptr);
        if (std::getline(ss, tok, '\t')) e.best_bull_points = std::strtod(tok.c_str(), nullptr);
        if (std::getline(ss, tok, '\t')) e.longest_survival_s = std::strtod(tok.c_str(), nullptr);
        if (std::getline(ss, tok, '\t')) e.observed_turn_pref = IntToTurn(static_cast<int>(std::strtol(tok.c_str(), nullptr, 10)));
        if (std::getline(ss, tok, '\t')) e.observed_nose_dive_share = std::strtod(tok.c_str(), nullptr);
        if (std::getline(ss, tok, '\t')) e.observed_buck_freq_hz = std::strtod(tok.c_str(), nullptr);
        entries_.push_back(std::move(e));
    }
    return true;
}

} // namespace R8::Sim
