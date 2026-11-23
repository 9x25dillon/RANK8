// RANK//8 — Arena venue, gate, and broadcast cues director

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "R8ArenaDirector.generated.h"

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
};
