// RANK//8 — Ride lifecycle game mode

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "R8RideGameMode.generated.h"

class AR8ArenaDirector;
class UR8RideSessionComponent;

UENUM(BlueprintType)
enum class ER8RidePhase : uint8
{
	PreRideChute   UMETA(DisplayName = "Pre-Ride Chute"),
	ActiveRide     UMETA(DisplayName = "Active Ride"),
	QualifiedHorn  UMETA(DisplayName = "Qualified (Horn)"),
	BuckOff        UMETA(DisplayName = "Buck-Off / Disqualified"),
	ReplayReview   UMETA(DisplayName = "Replay Review")
};

UCLASS()
class RANK8_API AR8RideGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AR8RideGameMode();

	virtual void StartPlay() override;

	/** Transition from chute setup into an active eight-second attempt. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Ride")
	void RequestReady();

	/** Reset the ride state back to pre-ride chute setup. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Ride")
	void ResetToChute();

	/** Called by UR8RideSessionComponent when authoritative rules complete the ride. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Ride")
	void NotifyRideCompleted(bool bQualified, double OfficialTimeSeconds, const FString& Diagnosis);

	UFUNCTION(BlueprintPure, Category = "RANK8|Ride")
	ER8RidePhase GetRidePhase() const { return RidePhase; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Ride")
	FString GetLastDiagnosis() const { return LastDiagnosis; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Ride")
	double GetLastOfficialTimeSeconds() const { return LastOfficialTimeSeconds; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Ride")
	UR8RideSessionComponent* GetRideSession() const { return RideSession; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Ride")
	TObjectPtr<AR8ArenaDirector> ArenaDirector;

protected:
	/** Spawn the arena and placeholder bull at the first player start when the level has none. */
	void SpawnRideLabIfMissing();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Ride")
	TObjectPtr<UR8RideSessionComponent> RideSession;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Ride")
	ER8RidePhase RidePhase = ER8RidePhase::PreRideChute;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Ride")
	double LastOfficialTimeSeconds = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RANK8|Ride")
	FString LastDiagnosis;
};
