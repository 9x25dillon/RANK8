#pragma once

#include "BullAI/R8BullPolicy.h"
#include "Rules/R8RulesEvaluator.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace R8::Sim
{

struct BullBookEntry
{
    std::string bull_id{};
    std::string display_name{};
    std::uint32_t attempts{};
    std::uint32_t qualified_rides{};
    double best_unassisted_total_points{};
    double best_bull_points{};
    double longest_survival_s{};
    // Traits unlocked after >= 1 observed ride on this bull (§6.3).
    BullAI::TurnPreference observed_turn_pref{BullAI::TurnPreference::Balanced};
    double observed_nose_dive_share{};
    double observed_buck_freq_hz{};
};

/**
 * Engine-independent persistent ledger for the Bull Book & personal bests (§2.2, §6.3).
 * Stores discovered bull tendencies and unassisted personal records in JSON/TSV-safe format.
 */
class R8BullBook
{
public:
    void RecordCompletedRide(
        std::string_view bull_id,
        std::string_view display_name,
        const BullAI::BullProfileParams& bull_params,
        const Rules::RideEvaluationResult& eval);

    [[nodiscard]] const BullBookEntry* Find(std::string_view bull_id) const;
    [[nodiscard]] const std::vector<BullBookEntry>& Entries() const { return entries_; }

    /** Format a short scouting report once the player has ridden this bull at least once. */
    [[nodiscard]] std::string FormatScoutingNote(std::string_view bull_id) const;

    bool SaveToFile(const std::filesystem::path& path, std::string& out_error) const;
    bool LoadFromFile(const std::filesystem::path& path, std::string& out_error);

private:
    std::vector<BullBookEntry> entries_{};
};

} // namespace R8::Sim
