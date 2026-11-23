// RANK//8 — Versioned competition ruleset DataAsset

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "R8RulesetData.generated.h"

/**
 * Independent RANK//8 ruleset configuration (not an officially certified PBR ruleset).
 * See RANK8_MASTER_DESIGN.md section 3.1.
 */
UCLASS(BlueprintType)
class RANK8_API UR8RulesetData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName RulesetId = TEXT("RANK8_STANDARD_v0");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	int32 RulesetVersion = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clock", meta = (ClampMin = "1"))
	int32 SimulationHz = 120;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Clock", meta = (ClampMin = "1.0"))
	double QualificationTimeSeconds = 8.0;

	/** Minimum sustained contact dwell before free-hand DQ fires (debounce policy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contacts", meta = (ClampMin = "0.0"))
	double FreeHandContactDwellSeconds = 0.025;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Competitive")
	bool bAllowAssistsInRanked = false;
};
