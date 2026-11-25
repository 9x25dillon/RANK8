// RANK//8 — Spawns the night-rodeo rig once the arena director exists.

#include "Presentation/R8NightRodeoSubsystem.h"
#include "Presentation/R8NightRodeoRig.h"
#include "Modes/R8ArenaDirector.h"
#include "EngineUtils.h"

void UR8NightRodeoSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	TActorIterator<AR8ArenaDirector> It(World);
	if (It)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		World->SpawnActor<AR8NightRodeoRig>(AR8NightRodeoRig::StaticClass(), It->GetActorTransform(), Params);
		bRigSpawned = true;
	}
}

bool UR8NightRodeoSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return !bRigSpawned && World && World->IsGameWorld();
}

TStatId UR8NightRodeoSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UR8NightRodeoSubsystem, STATGROUP_Tickables);
}