// RANK//8 — Versioned bull profile DataAsset (SI units)

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "R8BullProfileData.generated.h"

UENUM(BlueprintType)
enum class ER8TurnPreference : uint8
{
	Balanced UMETA(DisplayName = "Balanced"),
	Left     UMETA(DisplayName = "Left"),
	Right    UMETA(DisplayName = "Right")
};

/**
 * Editable bull trait profile in SI units.
 * Initial numeric defaults are placeholder tuning assumptions until validated
 * against reference profiles (see RANK8_MASTER_DESIGN.md section 4.7).
 */
UCLASS(BlueprintType)
class RANK8_API UR8BullProfileData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName ProfileId = TEXT("TestBull_01");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	int32 SchemaVersion = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	bool bIsCalibrationVerified = false;

	/** Total bull mass in kilograms (placeholder tuning assumption). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics|SI", meta = (ClampMin = "100.0"))
	double MassKg = 750.0;

	/** Reference hoof-to-dirt friction profile name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physics|SI")
	FName HoofFrictionProfile = TEXT("Dirt_Default_v1");

	/** Dimensionless simulation energy budget for buck cycles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior", meta = (ClampMin = "0.0"))
	double BuckEnergyEnvelope = 1.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
	ER8TurnPreference TurnPreference = ER8TurnPreference::Right;

	/** Dimensionless gameplay trait in [0, 1]. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double RecoverySkill = 0.5;
};
