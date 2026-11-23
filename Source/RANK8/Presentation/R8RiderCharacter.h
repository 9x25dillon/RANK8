// RANK//8 — Rider presentation character (driven by simulation state)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "R8RiderCharacter.generated.h"

class UR8InputSampler;

/**
 * Presentation adapter for the rider.
 * Owns the input sampler component and applies simulated lean/posture updates
 * from the authoritative simulation state without bypassing physical constraints.
 */
UCLASS()
class RANK8_API AR8RiderCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AR8RiderCharacter();

	/** Apply simulated pelvis lean and torso twist (radians) to the visual proxy. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Rider")
	void ApplySimulatedPosture(float PelvisLeanRad, float TorsoTwistRad);

	UFUNCTION(BlueprintPure, Category = "RANK8|Rider")
	UR8InputSampler* GetInputSampler() const { return InputSampler; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UR8InputSampler> InputSampler;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	float CurrentPelvisLeanRad = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	float CurrentTorsoTwistRad = 0.0f;
};
