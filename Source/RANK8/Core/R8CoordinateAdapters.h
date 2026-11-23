#pragma once

#include "R8Units.h"

namespace R8::Core
{

// Lightweight Unreal-boundary values. The Unreal layer can copy these fields
// into FVector/FQuat without making the standalone core include UE headers.
struct UeVector
{
    double x{};
    double y{};
    double z{};
};

struct UeQuaternion
{
    double x{};
    double y{};
    double z{};
    double w{1.0};
};

inline constexpr double UeCentimetersPerMeter = 100.0;
inline constexpr double UeForceUnitsPerNewton = UeCentimetersPerMeter;
inline constexpr double UeTorqueUnitsPerNewtonMeter =
    UeCentimetersPerMeter * UeCentimetersPerMeter;

[[nodiscard]] constexpr UeVector ToUnreal(PositionM position_m)
{
    return {
        position_m.value.x * UeCentimetersPerMeter,
        -position_m.value.y * UeCentimetersPerMeter,
        position_m.value.z * UeCentimetersPerMeter};
}

[[nodiscard]] constexpr PositionM FromUnrealPosition(UeVector position_cm)
{
    return {{
        position_cm.x / UeCentimetersPerMeter,
        -position_cm.y / UeCentimetersPerMeter,
        position_cm.z / UeCentimetersPerMeter}};
}

[[nodiscard]] constexpr UeVector ToUnreal(LinearVelocityMps velocity_mps)
{
    return {
        velocity_mps.value.x * UeCentimetersPerMeter,
        -velocity_mps.value.y * UeCentimetersPerMeter,
        velocity_mps.value.z * UeCentimetersPerMeter};
}

[[nodiscard]] constexpr LinearVelocityMps FromUnrealLinearVelocity(UeVector velocity_cmps)
{
    return {{
        velocity_cmps.x / UeCentimetersPerMeter,
        -velocity_cmps.y / UeCentimetersPerMeter,
        velocity_cmps.z / UeCentimetersPerMeter}};
}

[[nodiscard]] constexpr UeVector ToUnreal(ForceN force_n)
{
    return {
        force_n.value.x * UeForceUnitsPerNewton,
        -force_n.value.y * UeForceUnitsPerNewton,
        force_n.value.z * UeForceUnitsPerNewton};
}

[[nodiscard]] constexpr ForceN FromUnrealForce(UeVector force_kg_cmps2)
{
    return {{
        force_kg_cmps2.x / UeForceUnitsPerNewton,
        -force_kg_cmps2.y / UeForceUnitsPerNewton,
        force_kg_cmps2.z / UeForceUnitsPerNewton}};
}

// For reflection matrix M=diag(1,-1,1), an axial vector transforms as
// det(M)*M*v. This preserves cross products and therefore torque direction.
[[nodiscard]] constexpr UeVector ToUnreal(AngularVelocityRadps velocity_radps)
{
    return {-velocity_radps.value.x, velocity_radps.value.y, -velocity_radps.value.z};
}

[[nodiscard]] constexpr AngularVelocityRadps FromUnrealAngularVelocity(UeVector velocity_radps)
{
    return {{-velocity_radps.x, velocity_radps.y, -velocity_radps.z}};
}

[[nodiscard]] constexpr UeVector ToUnreal(TorqueNm torque_nm)
{
    return {
        -torque_nm.value.x * UeTorqueUnitsPerNewtonMeter,
        torque_nm.value.y * UeTorqueUnitsPerNewtonMeter,
        -torque_nm.value.z * UeTorqueUnitsPerNewtonMeter};
}

[[nodiscard]] constexpr TorqueNm FromUnrealTorque(UeVector torque_kg_cm2ps2)
{
    return {{
        -torque_kg_cm2ps2.x / UeTorqueUnitsPerNewtonMeter,
        torque_kg_cm2ps2.y / UeTorqueUnitsPerNewtonMeter,
        -torque_kg_cm2ps2.z / UeTorqueUnitsPerNewtonMeter}};
}

// Equivalent to R_ue = M * R_si * M for the same reflection matrix.
[[nodiscard]] constexpr UeQuaternion ToUnreal(Quaternion orientation)
{
    return {-orientation.x, orientation.y, -orientation.z, orientation.w};
}

[[nodiscard]] constexpr Quaternion FromUnreal(UeQuaternion orientation)
{
    return {-orientation.x, orientation.y, -orientation.z, orientation.w};
}

} // namespace R8::Core
