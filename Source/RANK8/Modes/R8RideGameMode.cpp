// RANK//8 — Ride lifecycle game mode

#include "Modes/R8RideGameMode.h"
#include "Modes/R8ArenaDirector.h"
#include "Modes/R8PlayerController.h"
#include "Modes/R8RideSessionComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Presentation/R8BullActor.h"
#include "Presentation/R8RideHUD.h"
#include "Presentation/R8RiderCharacter.h"
#include "RANK8.h"

AR8RideGameMode::AR8RideGameMode()
{
	RideSession = CreateDefaultSubobject<UR8RideSessionComponent>(TEXT("RideSession"));

	PlayerControllerClass = AR8PlayerController::StaticClass();
	DefaultPawnClass = AR8RiderCharacter::StaticClass();
	HUDClass = AR8RideHUD::StaticClass();
}

void AR8RideGameMode::StartPlay()
{
	SpawnRideLabIfMissing();
	Super::StartPlay();
}

void AR8RideGameMode::SpawnRideLabIfMissing()
{
	UWorld* World = GetWorld();
	if (!World || !RideSession)
	{
		return;
	}

	// Anchor: the dirt under the first player start, facing the way it faces.
	FVector Anchor = FVector::ZeroVector;
	float AnchorYaw = 0.0f;
	if (TActorIterator<APlayerStart> It(World); It)
	{
		Anchor = It->GetActorLocation();
		AnchorYaw = It->GetActorRotation().Yaw;

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(R8RideLabAnchor), false, *It);
		if (World->LineTraceSingleByChannel(Hit, Anchor, Anchor - FVector(0.0, 0.0, 10000.0), ECC_Visibility, Params))
		{
			Anchor = Hit.ImpactPoint;
		}
		else
		{
			Anchor.Z -= 90.0; // player starts sit roughly one capsule half-height up
		}
	}
	// Float the pen a hair above the terrain so the two don't z-fight.
	const FTransform Origin(FRotator(0.0f, AnchorYaw, 0.0f), Anchor + FVector(0.0, 0.0, 3.0));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (!ArenaDirector)
	{
		ArenaDirector = World->SpawnActor<AR8ArenaDirector>(AR8ArenaDirector::StaticClass(), Origin, SpawnParams);
	}

	if (!RideSession->BullActor)
	{
		AR8BullActor* Bull = World->SpawnActor<AR8BullActor>(AR8BullActor::StaticClass(), Origin, SpawnParams);
		if (Bull)
		{
			Bull->SetSimOrigin(Origin);
			RideSession->BullActor = Bull;
			UE_LOG(LogRANK8, Log, TEXT("RANK8: Ride Lab spawned at %s (yaw %.0f)."), *Anchor.ToCompactString(), AnchorYaw);
		}
	}

	// Puts the bull in its start pose.
	RideSession->ResetSession();
}

void AR8RideGameMode::RequestReady()
{
	if (RidePhase != ER8RidePhase::PreRideChute)
	{
		return;
	}

	RidePhase = ER8RidePhase::ActiveRide;
	LastOfficialTimeSeconds = 0.0;
	LastDiagnosis.Empty();

	if (ArenaDirector)
	{
		ArenaDirector->TriggerChuteRelease();
	}

	if (RideSession)
	{
		RideSession->BeginSession();
	}

	UE_LOG(LogRANK8, Log, TEXT("RANK8: Chute release requested -> ActiveRide."));
}

void AR8RideGameMode::ResetToChute()
{
	RidePhase = ER8RidePhase::PreRideChute;
	LastOfficialTimeSeconds = 0.0;
	LastDiagnosis.Empty();

	if (ArenaDirector)
	{
		ArenaDirector->ResetArena();
	}

	if (RideSession)
	{
		RideSession->ResetSession();
	}

	UE_LOG(LogRANK8, Log, TEXT("RANK8: Ride reset -> PreRideChute."));
}

void AR8RideGameMode::NotifyRideCompleted(bool bQualified, double OfficialTimeSeconds, const FString& Diagnosis)
{
	LastOfficialTimeSeconds = OfficialTimeSeconds;
	LastDiagnosis = Diagnosis;
	RidePhase = bQualified ? ER8RidePhase::QualifiedHorn : ER8RidePhase::BuckOff;

	if (ArenaDirector)
	{
		if (bQualified)
		{
			ArenaDirector->TriggerQualificationHorn();
		}
		else
		{
			ArenaDirector->TriggerBuckOffCue();
		}
	}

	UE_LOG(LogRANK8, Log, TEXT("RANK8: Ride finished (%s at %.3fs): %s"),
		bQualified ? TEXT("QUALIFIED") : TEXT("NO SCORE"),
		OfficialTimeSeconds,
		*Diagnosis);
}
