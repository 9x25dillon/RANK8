// RANK//8 — Player input sampler bridging Enhanced Input to simulation ticks

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RideInputCommand.h"
#include "R8InputSampler.generated.h"

USTRUCT(BlueprintType)
struct FR8SampledRideInput
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Input")
	float PelvisLateral = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Input")
	float PelvisForeAft = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Input")
	float TorsoTwist = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Input")
	float TorsoExtension = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Input")
	float LegSqueeze = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Input")
	float GripRequest = 1.0f;
};

/**
 * Captures normalized player inputs from keyboard/gamepad/Enhanced Input and
 * packages them into bounded R8::Core::RideInputCommand structs per tick.
 */
UCLASS(ClassGroup = (RANK8), meta = (BlueprintSpawnableComponent))
class RANK8_API UR8InputSampler : public UActorComponent
{
	GENERATED_BODY()

public:
	UR8InputSampler();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Input")
	void SetPelvisInput(float Lateral, float ForeAft);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Input")
	void SetTorsoInput(float Twist, float Extension);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Input")
	void SetHoldInput(float LegSqueeze, float GripRequest);

	UFUNCTION(BlueprintPure, Category = "RANK8|Input")
	FR8SampledRideInput GetSampledInput() const { return CurrentInput; }

	/** Build a clamped Core RideInputCommand for the given authoritative tick. */
	R8::Core::RideInputCommand BuildCoreInputCommand(
		std::uint64_t SimulationTick,
		std::uint32_t CommandSequence,
		std::uint32_t AssistMask = 0) const;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Input")
	void ResetInput();

private:
	FR8SampledRideInput CurrentInput;
};
