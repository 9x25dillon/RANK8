// RANK//8 — Ride lifecycle game mode

#include "Modes/R8RideGameMode.h"
#include "Modes/R8ArenaDirector.h"
#include "Modes/R8PlayerController.h"
#include "Modes/R8RideSessionComponent.h"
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
