// RANK//8 — Articulated bull presentation actor (driven by authoritative simulation state)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BullAI/R8BullPolicy.h"
#include "Core/RideState.h"
#include "R8BullActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UR8BullProfileData;

/**
 * Presentation adapter for the bull (design doc §7.2).
 * Simulation state owns authoritative motion; this actor converts SI Core
 * BodyState via R8::Core::ToUnreal and drives procedural neck, horn, tail,
 * and four-leg articulation directly from physics telemetry.
 */
UCLASS()
class RANK8_API AR8BullActor : public AActor
{
	GENERATED_BODY()

public:
	AR8BullActor();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Bull")
	void ApplySimulatedTransform(const FVector& LocationCm, const FQuat& Orientation);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Bull")
	void SetSimOrigin(const FTransform& InSimOrigin) { SimOrigin = InSimOrigin; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Bull")
	const FTransform& GetSimOrigin() const { return SimOrigin; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Bull")
	USceneComponent* GetSaddleAnchor() const { return SaddleAnchor; }

	/** Convert SI Core BodyState into Unreal space and apply it to this actor. */
	void ApplyCoreBodyState(const R8::Core::BodyState& BullBody);

	/** Procedural secondary motion (neck/horns, legs/hooves, tail) driven strictly by sim telemetry. */
	void ApplyArticulation(
		R8::BullAI::BullActionKind Action,
		const FVector& AngularVelRadps,
		uint8 HoofContactMask,
		double SimTimeSeconds);

	/** Apply distinct visual hide & horn colors per bull identity (R8-037). */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Bull")
	void ApplyProfileVisuals(const FString& ProfileId);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> BullRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> ProxyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> ShoulderHumpProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> BullRopeProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> RopeDetailProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> NeckPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> HeadProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> LeftHornProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> RightHornProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> TailPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> TailProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<USceneComponent>> LegPivots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> LegProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> HoofProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<USceneComponent>> LowerLegPivots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> HideDetailProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> HornTipProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> EyeProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> MuzzleProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> TailTuftProxy;

	/** Where the rider sits, on top of the body behind the withers. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> SaddleAnchor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Bull")
	TObjectPtr<UR8BullProfileData> BullProfile;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Bull")
	FLinearColor HideColor = FLinearColor(0.38f, 0.19f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Bull")
	FLinearColor HornColor = FLinearColor(0.86f, 0.82f, 0.72f);

protected:
	virtual void BeginPlay() override;

private:
	void RefreshColors();

	FTransform SimOrigin = FTransform::Identity;
};
