// RANK//8 — Arena venue, gate, and broadcast cues director

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "R8ArenaDirector.generated.h"

class UStaticMeshComponent;

UCLASS()
class RANK8_API AR8ArenaDirector : public AActor
{
	GENERATED_BODY()

public:
	AR8ArenaDirector();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void TriggerChuteRelease();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void TriggerQualificationHorn();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void TriggerBuckOffCue();

	/** Placeholder dirt pen, 30 m square, top face at the actor's origin (sim ground z = 0). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<UStaticMeshComponent> DirtFloor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Arena")
	FLinearColor DirtColor = FLinearColor(0.40f, 0.28f, 0.16f);

protected:
	virtual void BeginPlay() override;
};
