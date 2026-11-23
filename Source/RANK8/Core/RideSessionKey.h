#pragma once

#include <cstdint>

namespace R8::Core
{

struct RideSessionKey
{
    std::uint64_t bull_seed{};
    std::uint64_t session_seed{};
    std::uint32_t sim_schema_version{1};
    std::uint32_t ruleset_version{1};

    constexpr bool operator==(const RideSessionKey&) const = default;
};

} // namespace R8::Core
