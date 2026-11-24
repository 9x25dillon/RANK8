// RANK//8 — Bull presentation actor (driven by simulation state)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RideState.h"
#include "R8BullActor.generated.h"

class UStaticMeshComponent;
class UR8BullProfileData;

/**
 * Presentation adapter for the bull.
 * Simulation state owns authoritative motion; this actor converts SI Core
 * BodyState via R8::Core::ToUnreal and renders the resulting transform.
 */
UCLASS()
class RANK8_API AR8BullActor : public AActor
{
	GENERATED_BODY()

public:
	AR8BullActor();

	/**
	 * Apply an authoritative transform already converted into Unreal cm/quat space.
	 * The transform is in simulation space and is placed in the world through SimOrigin.
	 */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Bull")
	void ApplySimulatedTransform(const FVector& LocationCm, const FQuat& Orientation);

	/** World placement of the simulation origin (ground point under the bull's start). */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Bull")
	void SetSimOrigin(const FTransform& InSimOrigin) { SimOrigin = InSimOrigin; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Bull")
	USceneComponent* GetSaddleAnchor() const { return SaddleAnchor; }

	/** Convert SI Core BodyState into Unreal space and apply it to this actor. */
	void ApplyCoreBodyState(const R8::Core::BodyState& BullBody);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> BullRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> ProxyMesh;

	/** Placeholder head; body is ProxyMesh. Engine basic shapes, presentation only. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> HeadProxy;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TArray<TObjectPtr<UStaticMeshComponent>> LegProxies;

	/** Where the rider sits, on top of the body behind the withers. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> SaddleAnchor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Bull")
	TObjectPtr<UR8BullProfileData> BullProfile;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Bull")
	FLinearColor HideColor = FLinearColor(0.38f, 0.19f, 0.08f);

protected:
	virtual void BeginPlay() override;

private:
	FTransform SimOrigin = FTransform::Identity;
};
