#pragma once

#include "Sim/R8RideSimulation.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace R8::Sim
{

struct LoadedBullProfile
{
    std::string identity{"TestBull_01"};
    std::string display_name{"Iron Chute"};
    std::string notes{};
    std::string hoof_friction_profile{"Dirt_Default_v1"};
    BullAI::BullProfileParams params{};
};

/**
 * Engine-independent loader for versioned SI JSON profiles under `Data/`.
 * Validates `schema_version == 1`, `profile_type`, and positive physical bounds.
 */
class R8ProfileLoader
{
public:
    [[nodiscard]] static bool LoadBullProfile(
        const std::filesystem::path& json_path,
        LoadedBullProfile& out_bull,
        std::string& out_error);

    [[nodiscard]] static bool LoadRiderProfile(
        const std::filesystem::path& json_path,
        Rider::RiderControlParams& in_out_control,
        Dynamics::RiderBodyParams& in_out_body,
        std::string& out_error);

    [[nodiscard]] static bool LoadDirtProfile(
        const std::filesystem::path& json_path,
        Dynamics::DirtContactProfile& in_out_dirt,
        std::string& out_error);

    [[nodiscard]] static bool LoadRulesetProfile(
        const std::filesystem::path& json_path,
        RideSimConfig& in_out_config,
        std::string& out_error);

    /**
     * Populate `in_out_config` from `<data_root>` (`bulls`, `riders`, `calibrations`, `rulesets` JSON files).
     * Preserves `bull_seed`, `session_seed`, and `assistance_level` from `in_out_config`.
     */
    [[nodiscard]] static bool LoadSimConfigFromDataRoot(
        const std::filesystem::path& data_root,
        std::string_view bull_profile_id,
        RideSimConfig& in_out_config,
        LoadedBullProfile* out_bull_meta,
        std::string& out_error);

    /** Sorted list of bull profile IDs (stem filenames) discovered under `<data_root>/bulls`. */
    [[nodiscard]] static std::vector<std::string> ListBullProfileIds(
        const std::filesystem::path& data_root);
};

} // namespace R8::Sim
