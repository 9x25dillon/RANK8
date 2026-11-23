// RANK//8 — Player input sampler bridging Enhanced Input to simulation ticks

#include "Presentation/R8InputSampler.h"

UR8InputSampler::UR8InputSampler()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UR8InputSampler::SetPelvisInput(float Lateral, float ForeAft)
{
	CurrentInput.PelvisLateral = FMath::Clamp(Lateral, -1.0f, 1.0f);
	CurrentInput.PelvisForeAft = FMath::Clamp(ForeAft, -1.0f, 1.0f);
}

void UR8InputSampler::SetTorsoInput(float Twist, float Extension)
{
	CurrentInput.TorsoTwist = FMath::Clamp(Twist, -1.0f, 1.0f);
	CurrentInput.TorsoExtension = FMath::Clamp(Extension, -1.0f, 1.0f);
}

void UR8InputSampler::SetHoldInput(float LegSqueeze, float GripRequest)
{
	CurrentInput.LegSqueeze = FMath::Clamp(LegSqueeze, 0.0f, 1.0f);
	CurrentInput.GripRequest = FMath::Clamp(GripRequest, 0.0f, 1.0f);
}

R8::Core::RideInputCommand UR8InputSampler::BuildCoreInputCommand(
	std::uint64_t SimulationTick,
	std::uint32_t CommandSequence,
	std::uint32_t AssistMask) const
{
	R8::Core::RideInputCommand Cmd;
	Cmd.simulation_tick = SimulationTick;
	Cmd.command_sequence = CommandSequence;
	Cmd.pelvis_lateral = CurrentInput.PelvisLateral;
	Cmd.pelvis_fore_aft = CurrentInput.PelvisForeAft;
	Cmd.torso_twist = CurrentInput.TorsoTwist;
	Cmd.torso_extension = CurrentInput.TorsoExtension;
	Cmd.leg_squeeze = CurrentInput.LegSqueeze;
	Cmd.grip_request = CurrentInput.GripRequest;
	Cmd.assist_mask = AssistMask;
	return Cmd.Clamped();
}

void UR8InputSampler::ResetInput()
{
	CurrentInput = FR8SampledRideInput{};
}
