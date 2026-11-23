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

	/** Apply an authoritative transform already converted into Unreal cm/quat space. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Bull")
	void ApplySimulatedTransform(const FVector& LocationCm, const FQuat& Orientation);

	/** Convert SI Core BodyState into Unreal space and apply it to this actor. */
	void ApplyCoreBodyState(const R8::Core::BodyState& BullBody);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<USceneComponent> BullRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Bull")
	TObjectPtr<UStaticMeshComponent> ProxyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Bull")
	TObjectPtr<UR8BullProfileData> BullProfile;
};
