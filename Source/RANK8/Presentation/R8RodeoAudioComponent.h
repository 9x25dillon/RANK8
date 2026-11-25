// RANK//8 — Procedural physics-driven rodeo audio synthesizer (zero binary assets)

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "R8RodeoAudioComponent.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/**
 * Synthesizes event-driven 16-bit PCM rodeo audio cues directly from simulation
 * telemetry (design doc §7.6, R8-027, R8-038): steel chute gate clank, energy-scaled
 * hoof dirt thuds, taut bull-rope creak, buck-off impact, and the 8.000 s horn.
 */
UCLASS(ClassGroup = (RANK8), meta = (BlueprintSpawnableComponent))
class RANK8_API UR8RodeoAudioComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UR8RodeoAudioComponent();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Audio")
	void PlayGateClank();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Audio")
	void PlayHoofImpact(float Intensity01, float SlipSpeedMps);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Audio")
	void PlayRopeStrain(float LoadRatio01);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Audio")
	void PlayQualificationHorn();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Audio")
	void PlayBuckOffThud();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Audio", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float MasterGain = 0.55f;

protected:
	virtual void BeginPlay() override;

private:
	bool EnsureAudioStreamReady();
	void QueueSamples(const TArray<int16>& PcmSamples);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AudioComponent;

	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> ProceduralWave;

	static constexpr int32 kSampleRate = 24000;
	double RopeCooldownPlatformSeconds = 0.0;
};
