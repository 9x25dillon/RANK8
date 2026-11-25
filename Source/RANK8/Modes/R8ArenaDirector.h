// RANK//8 — Arena venue, bucking chute gate, lighting, and hoof-dust director

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dynamics/R8Dynamics.h"
#include "R8ArenaDirector.generated.h"

class UPointLightComponent;
class UR8RodeoAudioComponent;
class USceneComponent;
class USpotLightComponent;
class UStaticMeshComponent;

UCLASS()
class RANK8_API AR8ArenaDirector : public AActor
{
	GENERATED_BODY()

public:
	AR8ArenaDirector();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void ResetArena();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void TriggerChuteRelease();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void TriggerQualificationHorn();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Arena")
	void TriggerBuckOffCue();

	/** Emit contact-driven hoof dust bursts on hard landings or high-slip spins (R8-027, §7.4). */
	void EmitHoofDustFromContacts(const R8::Dynamics::DynamicsStepReport& StepReport);

	UFUNCTION(BlueprintPure, Category = "RANK8|Arena")
	UR8RodeoAudioComponent* GetRodeoAudio() const { return RodeoAudio; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<UR8RodeoAudioComponent> RodeoAudio;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<UStaticMeshComponent> DirtFloor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<USceneComponent> ChuteGatePivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<UStaticMeshComponent> ChuteGatePanel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> ChuteStructureProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> FenceRailProxies;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<UStaticMeshComponent> ScoreboardBanner;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<USpotLightComponent> ArenaKeyLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TObjectPtr<UPointLightComponent> ChuteStatusLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> DustPuffPool;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Arena")
	FLinearColor DirtColor = FLinearColor(0.38f, 0.26f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Arena")
	FLinearColor SteelColor = FLinearColor(0.55f, 0.57f, 0.60f);

protected:
	virtual void BeginPlay() override;

private:
	struct FDustPuffState
	{
		float AgeSeconds = 99.0f;
		float LifetimeSeconds = 0.55f;
		FVector VelocityCmps = FVector::ZeroVector;
	};

	void SpawnDustPuff(const FVector& SimLocalCm, float Intensity);

	float CurrentGateAngleDeg = 0.0f;
	float TargetGateAngleDeg = 0.0f;
	float DustCooldownSeconds = 0.0f;
	int32 NextDustIndex = 0;
	TArray<FDustPuffState> DustStates;
};
