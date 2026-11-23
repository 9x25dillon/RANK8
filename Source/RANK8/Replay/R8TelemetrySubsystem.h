// RANK//8 — Telemetry capture and CSV export subsystem

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "R8TelemetrySubsystem.generated.h"

USTRUCT(BlueprintType)
struct FR8TelemetrySample
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	int64 Tick = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	double SimTimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	float PelvisLateral = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	float PelvisForeAft = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	float GripRequest = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	double BullHeightMeters = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	double RiderLeanRad = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Telemetry")
	bool bHandAttached = true;
};

/**
 * Captures bounded diagnostic telemetry (default 30s at 120 Hz = 3600 samples)
 * and exports tick logs to CSV under Saved/Telemetry/.
 */
UCLASS()
class RANK8_API UR8TelemetrySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RANK8|Telemetry")
	void BeginCapture(const FString& InRideId);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Telemetry")
	void RecordSample(const FR8TelemetrySample& Sample);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Telemetry")
	bool ExportCsv(FString& OutFilePath) const;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Telemetry")
	void ClearCapture();

	UFUNCTION(BlueprintPure, Category = "RANK8|Telemetry")
	int32 GetSampleCount() const { return Samples.Num(); }

	/** Maximum retained samples per ride (30 s * 120 Hz = 3600). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Telemetry")
	int32 MaxSamples = 3600;

private:
	FString RideId = TEXT("local-dev");
	TArray<FR8TelemetrySample> Samples;
};
