#pragma once

#include <cstdint>

namespace R8::Core
{

// RANK//8's engine-independent frame is right-handed:
// +X forward, +Y left, +Z up. Values are always SI at this boundary.
struct Vector3
{
    double x{};
    double y{};
    double z{};

    constexpr bool operator==(const Vector3&) const = default;
};

struct Quaternion
{
    double x{};
    double y{};
    double z{};
    double w{1.0};

    constexpr bool operator==(const Quaternion&) const = default;
};

struct PositionM
{
    Vector3 value{};
};

struct LinearVelocityMps
{
    Vector3 value{};
};

struct ForceN
{
    Vector3 value{};
};

// Angular velocity and torque are axial vectors. They do not transform like
// positions under a handedness-changing reflection.
struct AngularVelocityRadps
{
    Vector3 value{};
};

struct TorqueNm
{
    Vector3 value{};
};

struct DurationS
{
    double value{};
};

namespace Literals
{
constexpr double operator""_m(long double value) { return static_cast<double>(value); }
constexpr double operator""_kg(long double value) { return static_cast<double>(value); }
constexpr double operator""_s(long double value) { return static_cast<double>(value); }
constexpr double operator""_n(long double value) { return static_cast<double>(value); }
constexpr double operator""_nm(long double value) { return static_cast<double>(value); }
constexpr double operator""_rad(long double value) { return static_cast<double>(value); }
constexpr double operator""_radps(long double value) { return static_cast<double>(value); }
} // namespace Literals

} // namespace R8::Core
