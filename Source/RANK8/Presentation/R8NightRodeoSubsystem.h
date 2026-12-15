// RANK//8 — Spawns the night-rodeo rig once the arena director exists.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "R8NightRodeoSubsystem.generated.h"

UCLASS()
class RANK8_API UR8NightRodeoSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

private:
	bool bRigSpawned = false;
};