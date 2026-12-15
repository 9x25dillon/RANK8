// RANK//8 — Night-rodeo venue look: floodlights, fog beams, stands, crowd, post FX.
// Additive presentation layer: enhances the arena director's actors at runtime
// without editing them. Spawned by UR8NightRodeoSubsystem at the arena transform.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "R8NightRodeoRig.generated.h"

class UInstancedStaticMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class AR8ArenaDirector;
class AR8BullActor;

UCLASS()
class RANK8_API AR8NightRodeoRig : public AActor
{
	GENERATED_BODY()

public:
	AR8NightRodeoRig();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void BuildVenue();
	void BuildLightTowers();
	void ConfigureNightSky();
	void ConfigurePostProcess();
	void UpgradeExistingMaterials();
	void UpdateScoreboard();
	void UpdateImpactShake(float DeltaSeconds);

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> ScoreboardTitle;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> ScoreboardStatus;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TowerMeshes;

	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> TowerSpots;

	UPROPERTY()
	TObjectPtr<AR8ArenaDirector> Arena = nullptr;

	UPROPERTY()
	TObjectPtr<AR8BullActor> Bull = nullptr;

	// Playtest hooks: -R8AutoRide starts the ride after 2 s; -R8Photo takes screenshots.
	bool bAutoRide = false;
	bool bAutoRideStarted = false;
	bool bPhoto = false;
	int32 PhotoIndex = 0;
	bool bPerfLogged = false;
	int32 FrameCount = 0;

	float ScoreboardPollSeconds = 0.0f;
	float PrevBullZCm = 0.0f;
	float PrevBullVzCmps = 0.0f;
	bool bHavePrevBullZ = false;
	float ShakeCooldownSeconds = 0.0f;
	float ElapsedSeconds = 0.0f;
};