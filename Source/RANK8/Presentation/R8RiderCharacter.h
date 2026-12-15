// RANK//8 — Articulated rider presentation character & multi-camera adapter

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/RideEvent.h"
#include "R8RiderCharacter.generated.h"

class AR8BullActor;
class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UR8InputSampler;

UENUM(BlueprintType)
enum class ER8CameraMode : uint8
{
	Chase       UMETA(DisplayName = "Chase"),
	Broadcast   UMETA(DisplayName = "Broadcast"),
	RiderPOV    UMETA(DisplayName = "Rider POV"),
	OrbitReplay UMETA(DisplayName = "Orbit")
};

/**
 * Presentation adapter for the rider (design doc §7.3, §7.5).
 * Applies authoritative simulated lean/twist/pitch/free-arm/leg-squeeze posture,
 * provides four camera perspectives, and plays a non-authoritative post-ride
 * buck-off dismount after a failed attempt.
 */
UCLASS()
class RANK8_API AR8RiderCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AR8RiderCharacter();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Rider")
	void ApplySimulatedPosture(
		float PelvisLeanRad,
		float TorsoTwistRad,
		float PelvisPitchRad = 0.0f,
		float FreeArmElevationRad = 0.65f,
		float LegSqueeze = 0.0f,
		bool bHandAttached = true);

	/** Seat the rider on the bull's saddle anchor and clear any post-ride dismount offset. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Rider")
	void MountOnBull(AR8BullActor* Bull);

	/** Snap rider back onto saddle after a buck-off dismount or before replay. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Rider")
	void SnapBackToSaddle();

	/** Launch non-authoritative visual buck-off trajectory after authoritative failure (§7.3). */
	void TriggerBuckOffDismount(R8::Core::RideFallDirection Direction);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Camera")
	ER8CameraMode CycleCameraMode();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Camera")
	void SetCameraMode(ER8CameraMode NewMode);

	UFUNCTION(BlueprintPure, Category = "RANK8|Camera")
	ER8CameraMode GetCameraMode() const { return CameraMode; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Camera")
	FString GetCameraModeLabel() const;

	UFUNCTION(BlueprintPure, Category = "RANK8|Rider")
	UR8InputSampler* GetInputSampler() const { return InputSampler; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Rider")
	FLinearColor ShirtColor = FLinearColor(0.75f, 0.22f, 0.12f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Rider")
	FLinearColor ChapsColor = FLinearColor(0.14f, 0.18f, 0.34f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Rider")
	FLinearColor HatColor = FLinearColor(0.46f, 0.32f, 0.18f);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UR8InputSampler> InputSampler;

	/** Offset node used solely for post-ride buck-off dismount animation; zero while mounted. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<USceneComponent> DismountRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<USceneComponent> TorsoPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> TorsoProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> HeadProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> HatBrimProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> HatCrownProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<USceneComponent> RidingArmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> RidingArmProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<USceneComponent> FreeArmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> FreeArmProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> PelvisProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> LeftLegProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> RightLegProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> VestProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> BeltProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> BuckleProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> NeckProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> HatBandProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> RidingForearmProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> RidingHandProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> FreeForearmProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TObjectPtr<UStaticMeshComponent> FreeHandProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TArray<TObjectPtr<USceneComponent>> ChapPivots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TArray<TObjectPtr<UStaticMeshComponent>> ChapDetailProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Rider")
	TArray<TObjectPtr<UStaticMeshComponent>> BootProxies;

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

private:
	void RefreshCameraRig();

	ER8CameraMode CameraMode = ER8CameraMode::Chase;
	float OrbitAngleDeg = 25.0f;
	bool bDismounting = false;
	float DismountElapsedSeconds = 0.0f;
	FVector DismountVelocityLocalCmps = FVector::ZeroVector;
	FVector DismountOffsetLocalCm = FVector::ZeroVector;
	FRotator DismountTumbleDeg = FRotator::ZeroRotator;
};
