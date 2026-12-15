#include "Sim/R8ProfileLoader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace R8::Sim
{

namespace
{

enum class JsonValKind
{
    String,
    Number,
    Bool
};

struct JsonVal
{
    JsonValKind kind{JsonValKind::String};
    std::string str{};
    double num{};
    bool boolean{};
};

using FlatObject = std::unordered_map<std::string, JsonVal>;

void SkipWs(std::string_view src, std::size_t& pos)
{
    while (pos < src.size() && std::isspace(static_cast<unsigned char>(src[pos])) != 0)
    {
        ++pos;
    }
}

bool ParseString(std::string_view src, std::size_t& pos, std::string& out, std::string& err)
{
    if (pos >= src.size() || src[pos] != '"')
    {
        err = "expected '\"'";
        return false;
    }
    ++pos;
    out.clear();
    while (pos < src.size())
    {
        const char ch = src[pos++];
        if (ch == '"')
        {
            return true;
        }
        if (ch == '\\')
        {
            if (pos >= src.size())
            {
                err = "unterminated escape sequence";
                return false;
            }
            const char esc = src[pos++];
            switch (esc)
            {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            default: out.push_back(esc); break;
            }
        }
        else
        {
            out.push_back(ch);
        }
    }
    err = "unterminated string literal";
    return false;
}

bool ParseFlatJsonFile(const std::filesystem::path& path, FlatObject& out_map, std::string& out_error)
{
    std::ifstream in(path);
    if (!in)
    {
        out_error = "cannot open profile: " + path.string();
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string content = ss.str();
    const std::string_view src(content);

    std::size_t pos = 0;
    SkipWs(src, pos);
    if (pos >= src.size() || src[pos] != '{')
    {
        out_error = path.string() + ": expected top-level JSON object";
        return false;
    }
    ++pos;

    out_map.clear();
    while (true)
    {
        SkipWs(src, pos);
        if (pos < src.size() && src[pos] == '}')
        {
            ++pos;
            return true;
        }

        std::string key;
        if (!ParseString(src, pos, key, out_error))
        {
            out_error = path.string() + ": " + out_error;
            return false;
        }
        SkipWs(src, pos);
        if (pos >= src.size() || src[pos] != ':')
        {
            out_error = path.string() + ": expected ':' after key '" + key + "'";
            return false;
        }
        ++pos;
        SkipWs(src, pos);
        if (pos >= src.size())
        {
            out_error = path.string() + ": unexpected end of JSON";
            return false;
        }

        JsonVal val{};
        if (src[pos] == '"')
        {
            val.kind = JsonValKind::String;
            if (!ParseString(src, pos, val.str, out_error))
            {
                out_error = path.string() + ": " + out_error;
                return false;
            }
        }
        else if (src.substr(pos, 4) == "true")
        {
            val.kind = JsonValKind::Bool;
            val.boolean = true;
            pos += 4;
        }
        else if (src.substr(pos, 5) == "false")
        {
            val.kind = JsonValKind::Bool;
            val.boolean = false;
            pos += 5;
        }
        else
        {
            val.kind = JsonValKind::Number;
            const char* start = content.c_str() + pos;
            char* end_ptr = nullptr;
            val.num = std::strtod(start, &end_ptr);
            if (end_ptr == start || !std::isfinite(val.num))
            {
                out_error = path.string() + ": invalid numeric literal for key '" + key + "'";
                return false;
            }
            pos += static_cast<std::size_t>(end_ptr - start);
        }

        out_map[key] = std::move(val);
        SkipWs(src, pos);
        if (pos < src.size() && src[pos] == ',')
        {
            ++pos;
            continue;
        }
        if (pos < src.size() && src[pos] == '}')
        {
            ++pos;
            return true;
        }
        out_error = path.string() + ": expected ',' or '}'";
        return false;
    }
}

bool RequireSchemaAndType(
    const FlatObject& obj,
    std::string_view expected_type,
    const std::filesystem::path& path,
    std::string& err)
{
    const auto sv = obj.find("schema_version");
    if (sv == obj.end() || sv->second.kind != JsonValKind::Number || sv->second.num != 1.0)
    {
        err = path.string() + ": 'schema_version' must be 1";
        return false;
    }
    const auto pt = obj.find("profile_type");
    if (pt == obj.end() || pt->second.kind != JsonValKind::String || pt->second.str != expected_type)
    {
        err = path.string() + ": expected profile_type '" + std::string(expected_type) + "'";
        return false;
    }
    return true;
}

bool ReadPositive(const FlatObject& obj, const char* key, double& out, const std::filesystem::path& path, std::string& err)
{
    const auto it = obj.find(key);
    if (it == obj.end() || it->second.kind != JsonValKind::Number || it->second.num <= 0.0)
    {
        err = path.string() + ": '" + key + "' must be a positive number";
        return false;
    }
    out = it->second.num;
    return true;
}

void ReadOptionalNumber(const FlatObject& obj, const char* key, double& target)
{
    const auto it = obj.find(key);
    if (it != obj.end() && it->second.kind == JsonValKind::Number)
    {
        target = it->second.num;
    }
}

void ReadOptionalString(const FlatObject& obj, const char* key, std::string& target)
{
    const auto it = obj.find(key);
    if (it != obj.end() && it->second.kind == JsonValKind::String)
    {
        target = it->second.str;
    }
}

void ReadOptionalBool(const FlatObject& obj, const char* key, bool& target)
{
    const auto it = obj.find(key);
    if (it != obj.end() && it->second.kind == JsonValKind::Bool)
    {
        target = it->second.boolean;
    }
}

} // namespace

bool R8ProfileLoader::LoadBullProfile(
    const std::filesystem::path& json_path,
    LoadedBullProfile& out_bull,
    std::string& out_error)
{
    FlatObject obj;
    if (!ParseFlatJsonFile(json_path, obj, out_error) ||
        !RequireSchemaAndType(obj, "bull", json_path, out_error))
    {
        return false;
    }

    LoadedBullProfile loaded{};
    ReadOptionalString(obj, "identity", loaded.identity);
    ReadOptionalString(obj, "display_name", loaded.display_name);
    ReadOptionalString(obj, "notes", loaded.notes);
    ReadOptionalString(obj, "hoof_friction_profile", loaded.hoof_friction_profile);
    ReadOptionalBool(obj, "calibration_verified", loaded.params.calibration_verified);

    if (!ReadPositive(obj, "mass_kg", loaded.params.mass_kg, json_path, out_error) ||
        !ReadPositive(obj, "max_buck_force_n", loaded.params.max_buck_force_n, json_path, out_error) ||
        !ReadPositive(obj, "max_pitch_torque_nm", loaded.params.max_pitch_torque_nm, json_path, out_error) ||
        !ReadPositive(obj, "max_roll_torque_nm", loaded.params.max_roll_torque_nm, json_path, out_error) ||
        !ReadPositive(obj, "max_yaw_torque_nm", loaded.params.max_yaw_torque_nm, json_path, out_error) ||
        !ReadPositive(obj, "buck_frequency_hz", loaded.params.buck_frequency_hz, json_path, out_error))
    {
        return false;
    }

    std::string turn_pref = "right";
    ReadOptionalString(obj, "turn_preference", turn_pref);
    if (turn_pref == "left")
    {
        loaded.params.turn_preference = BullAI::TurnPreference::Left;
    }
    else if (turn_pref == "right")
    {
        loaded.params.turn_preference = BullAI::TurnPreference::Right;
    }
    else if (turn_pref == "balanced")
    {
        loaded.params.turn_preference = BullAI::TurnPreference::Balanced;
    }
    else
    {
        out_error = json_path.string() + ": unknown turn_preference '" + turn_pref + "'";
        return false;
    }

    ReadOptionalNumber(obj, "recovery_skill", loaded.params.recovery_skill);
    loaded.params.recovery_skill = std::clamp(loaded.params.recovery_skill, 0.0, 1.0);
    ReadOptionalNumber(obj, "nose_dive_share", loaded.params.nose_dive_share);
    loaded.params.nose_dive_share = std::clamp(loaded.params.nose_dive_share, 0.0, 1.0);
    ReadOptionalNumber(obj, "nose_dive_max_brake_decel_mps2", loaded.params.nose_dive_max_brake_decel_mps2);
    ReadOptionalNumber(obj, "nose_dive_surge_share", loaded.params.nose_dive_surge_share);

    out_bull = std::move(loaded);
    return true;
}

bool R8ProfileLoader::LoadRiderProfile(
    const std::filesystem::path& json_path,
    Rider::RiderControlParams& in_out_control,
    Dynamics::RiderBodyParams& in_out_body,
    std::string& out_error)
{
    FlatObject obj;
    if (!ParseFlatJsonFile(json_path, obj, out_error) ||
        !RequireSchemaAndType(obj, "rider", json_path, out_error))
    {
        return false;
    }

    if (!ReadPositive(obj, "torso_mass_kg", in_out_body.torso_mass_kg, json_path, out_error) ||
        !ReadPositive(obj, "torso_com_height_m", in_out_body.torso_com_height_m, json_path, out_error) ||
        !ReadPositive(obj, "torso_inertia_kg_m2", in_out_body.torso_inertia_kg_m2, json_path, out_error) ||
        !ReadPositive(obj, "max_lean_torque_nm", in_out_control.max_lean_torque_nm, json_path, out_error) ||
        !ReadPositive(obj, "max_grip_capacity_n", in_out_control.max_grip_capacity_n, json_path, out_error) ||
        !ReadPositive(obj, "fall_angle_rad", in_out_body.fall_angle_rad, json_path, out_error))
    {
        return false;
    }

    ReadOptionalNumber(obj, "twist_inertia_kg_m2", in_out_body.twist_inertia_kg_m2);
    ReadOptionalNumber(obj, "max_target_lean_rad", in_out_control.max_target_lean_rad);
    ReadOptionalNumber(obj, "max_target_twist_rad", in_out_control.max_target_twist_rad);
    ReadOptionalNumber(obj, "max_target_pitch_rad", in_out_control.max_target_pitch_rad);
    ReadOptionalNumber(obj, "lean_kp_nm_per_rad", in_out_control.lean_kp_nm_per_rad);
    ReadOptionalNumber(obj, "lean_kd_nm_s_per_rad", in_out_control.lean_kd_nm_s_per_rad);
    ReadOptionalNumber(obj, "pitch_kp_nm_per_rad", in_out_control.pitch_kp_nm_per_rad);
    ReadOptionalNumber(obj, "pitch_kd_nm_s_per_rad", in_out_control.pitch_kd_nm_s_per_rad);
    ReadOptionalNumber(obj, "max_pitch_torque_nm", in_out_control.max_pitch_torque_nm);
    ReadOptionalNumber(obj, "leg_squeeze_damping_bonus", in_out_control.leg_squeeze_damping_bonus);
    ReadOptionalNumber(obj, "fall_pitch_forward_rad", in_out_body.fall_pitch_forward_rad);
    ReadOptionalNumber(obj, "fall_pitch_back_rad", in_out_body.fall_pitch_back_rad);
    ReadOptionalNumber(obj, "pitch_vertical_coupling", in_out_body.pitch_vertical_coupling);
    ReadOptionalNumber(obj, "pitch_surge_coupling", in_out_body.pitch_surge_coupling);
    ReadOptionalNumber(obj, "pitch_bull_alpha_coupling", in_out_body.pitch_bull_alpha_coupling);

    double debounce = static_cast<double>(in_out_body.grip_break_debounce_ticks);
    ReadOptionalNumber(obj, "grip_break_debounce_ticks", debounce);
    in_out_body.grip_break_debounce_ticks = static_cast<std::uint32_t>(std::max(1.0, std::round(debounce)));
    return true;
}

bool R8ProfileLoader::LoadDirtProfile(
    const std::filesystem::path& json_path,
    Dynamics::DirtContactProfile& in_out_dirt,
    std::string& out_error)
{
    FlatObject obj;
    if (!ParseFlatJsonFile(json_path, obj, out_error) ||
        !RequireSchemaAndType(obj, "calibration", json_path, out_error))
    {
        return false;
    }

    if (!ReadPositive(obj, "bull_standing_height_m", in_out_dirt.bull_standing_height_m, json_path, out_error) ||
        !ReadPositive(obj, "normal_stiffness_n_per_m", in_out_dirt.normal_stiffness_n_per_m, json_path, out_error) ||
        !ReadPositive(obj, "normal_damping_n_s_per_m", in_out_dirt.normal_damping_n_s_per_m, json_path, out_error) ||
        !ReadPositive(obj, "horizontal_friction_coeff", in_out_dirt.horizontal_friction_coeff, json_path, out_error))
    {
        return false;
    }

    ReadOptionalNumber(obj, "ground_z_m", in_out_dirt.ground_z_m);
    return true;
}

bool R8ProfileLoader::LoadRulesetProfile(
    const std::filesystem::path& json_path,
    RideSimConfig& in_out_config,
    std::string& out_error)
{
    FlatObject obj;
    if (!ParseFlatJsonFile(json_path, obj, out_error) ||
        !RequireSchemaAndType(obj, "ruleset", json_path, out_error))
    {
        return false;
    }

    double sim_hz = 120.0;
    double qual_s = 8.0;
    if (!ReadPositive(obj, "simulation_hz", sim_hz, json_path, out_error) ||
        !ReadPositive(obj, "qualification_duration_s", qual_s, json_path, out_error))
    {
        return false;
    }

    double version = static_cast<double>(in_out_config.ruleset_version);
    ReadOptionalNumber(obj, "ruleset_version", version);

    double free_hand_conf = static_cast<double>(in_out_config.min_free_hand_confidence);
    ReadOptionalNumber(obj, "min_free_hand_confidence", free_hand_conf);

    in_out_config.simulation_hz = static_cast<std::uint32_t>(std::max(1.0, std::round(sim_hz)));
    in_out_config.qualification_duration_s = static_cast<std::uint32_t>(std::max(1.0, std::round(qual_s)));
    in_out_config.ruleset_version = static_cast<std::uint32_t>(std::max(1.0, std::round(version)));
    in_out_config.min_free_hand_confidence = static_cast<float>(std::clamp(free_hand_conf, 0.0, 1.0));
    return true;
}

bool R8ProfileLoader::LoadSimConfigFromDataRoot(
    const std::filesystem::path& data_root,
    std::string_view bull_profile_id,
    RideSimConfig& in_out_config,
    LoadedBullProfile* out_bull_meta,
    std::string& out_error)
{
    const std::string bull_id = bull_profile_id.empty() ? "TestBull_01" : std::string(bull_profile_id);
    LoadedBullProfile bull_meta{};
    if (!LoadBullProfile(data_root / "bulls" / (bull_id + ".json"), bull_meta, out_error))
    {
        return false;
    }

    const std::string dirt_id = bull_meta.hoof_friction_profile.empty() ? "Dirt_Default_v1" : bull_meta.hoof_friction_profile;
    if (!LoadDirtProfile(data_root / "calibrations" / (dirt_id + ".json"), in_out_config.dirt, out_error) ||
        !LoadRiderProfile(data_root / "riders" / "Rider_Default_01.json", in_out_config.rider, in_out_config.rider_body, out_error) ||
        !LoadRulesetProfile(data_root / "rulesets" / "RANK8_STANDARD_v0.json", in_out_config, out_error))
    {
        return false;
    }

    bull_meta.params.dirt_friction_coeff = in_out_config.dirt.horizontal_friction_coeff;
    in_out_config.bull = bull_meta.params;

    if (out_bull_meta != nullptr)
    {
        *out_bull_meta = std::move(bull_meta);
    }
    return true;
}

std::vector<std::string> R8ProfileLoader::ListBullProfileIds(const std::filesystem::path& data_root)
{
    std::vector<std::string> ids;
    std::error_code ec;
    const std::filesystem::path bulls_dir = data_root / "bulls";
    if (!std::filesystem::is_directory(bulls_dir, ec))
    {
        return ids;
    }
    for (const auto& entry : std::filesystem::directory_iterator(bulls_dir, ec))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".json")
        {
            ids.push_back(entry.path().stem().string());
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

} // namespace R8::Sim
