#pragma once

#include "R8Units.h"
#include "RideSessionKey.h"

#include <cstdint>

namespace R8::Core
{

enum class RidePhase : std::uint8_t
{
    Ready,
    Active,
    Qualified,
    Failed
};

struct BodyState
{
    PositionM position_m{};
    Quaternion orientation{};
    LinearVelocityMps linear_velocity_mps{};
    AngularVelocityRadps angular_velocity_radps{};
};

struct RideState
{
    std::uint32_t schema_version{1};
    RideSessionKey session{};
    std::uint64_t simulation_tick{};
    RidePhase phase{RidePhase::Ready};
    BodyState bull{};
    BodyState rider{};
    bool riding_hand_attached{true};
    bool free_hand_contact_confirmed{};
    std::uint8_t hoof_contact_count{4};
    double grip_load_n{};
    double grip_capacity_n{};
    double balance_error_rad{};          // lateral lean, + = right
    double balance_pitch_rad{};          // fore-aft, + = torso toward the bull's head
    double free_arm_elevation_rad{0.65}; // free-arm poise: + = raised overhead, <0 = dropped toward bull
};

} // namespace R8::Core
