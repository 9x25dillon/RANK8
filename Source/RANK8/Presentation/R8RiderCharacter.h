// RANK//8 — Rider presentation character (driven by simulation state)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "R8RiderCharacter.generated.h"

class AR8BullActor;
class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UR8InputSampler;

/**
 * Presentation adapter for the rider.
 * Owns the input sampler component and applies simulated lean/posture updates
 * from the authoritative simulation state without bypassing physical constraints.
 *
 * Until a rigged rider exists it draws placeholder proxies (pelvis, torso,
 * head, legs) and carries the Ride Lab chase camera. Once mounted, character
 * movement and collision are off: the bull carries the rider.
 */
UCLASS()
class RANK8_API AR8RiderCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AR8RiderCharacter();

	/**
	 * Apply simulated posture (radians, SI): +lean = right, +twist = left/CCW from above,
	 * +pitch = torso toward the bull's head.
	 */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Rider")
	void ApplySimulatedPosture(float PelvisLeanRad, float TorsoTwistRad, float PelvisPitchRad = 0.0f);

	/** Seat the rider on the bull's saddle anchor. Safe to call more than once. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Rider")
	void MountOnBull(AR8BullActor* Bull);

	UFUNCTION(BlueprintPure, Category = "RANK8|Rider")
	UR8InputSampler* GetInputSampler() const { return InputSampler; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Rider")
	FLinearColor ShirtColor = FLinearColor(0.75f, 0.22f, 0.12f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Rider")
	FLinearColor JeansColor = FLinearColor(0.16f, 0.24f, 0.45f);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UR8InputSampler> InputSampler;

	/** Pelvis joint: lean and twist rotate everything above it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<USceneComponent> TorsoPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> TorsoProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> HeadProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> PelvisProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> LeftLegProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> RightLegProxy;

	/** Chase camera: follows the bull's heading with lag, ignores its pitch and roll. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Camera")
	TObjectPtr<USpringArmComponent> ChaseArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Camera")
	TObjectPtr<UCameraComponent> ChaseCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	float CurrentPelvisLeanRad = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	float CurrentTorsoTwistRad = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	float CurrentPelvisPitchRad = 0.0f;
};
