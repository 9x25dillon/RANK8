// RANK//8 — Authoritative UE-side ride session component

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BullAI/R8BullPolicy.h"
#include "Core/R8RideClock.h"
#include "Core/RideEvent.h"
#include "Core/RideSessionKey.h"
#include "Core/RideState.h"
#include "Dynamics/R8Dynamics.h"
#include "Rider/R8RiderController.h"
#include "Rules/R8RulesEvaluator.h"
#include <vector>
#include "R8RideSessionComponent.generated.h"

class AR8BullActor;
class AR8RiderCharacter;
class UR8RulesetData;

/**
 * Owns the fixed-step 120 Hz accumulator and drives the authoritative F0
 * simulation pipeline (BullPolicy -> RiderController -> Dynamics -> Rules),
 * forwarding results to Presentation actors, Telemetry, and Replay subsystems.
 */
UCLASS(ClassGroup = (RANK8), meta = (BlueprintSpawnableComponent))
class RANK8_API UR8RideSessionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UR8RideSessionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	void BeginSession();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	void ResetSession();

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool IsSessionActive() const { return bSessionActive; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	int64 GetCurrentTick() const { return static_cast<int64>(RideClock.Tick()); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	double GetSimulatedTimeSeconds() const { return RideClock.TimeSeconds(); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool HasReachedQualification() const { return RideClock.HasReachedQualification(); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	FString GetLastDiagnosis() const;

	const R8::Core::R8RideClock& GetRideClock() const { return RideClock; }
	const R8::Core::RideState& GetRideState() const { return RideState; }
	const R8::Rules::RideEvaluationResult& GetLastEvaluation() const { return LastEvaluation; }
	const std::vector<R8::Core::RideEvent>& GetRecordedEvents() const { return RecordedEvents; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Session")
	int32 TargetSimulationHz = 120;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Session")
	int32 QualificationDurationSeconds = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	TObjectPtr<UR8RulesetData> RulesetData;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	TObjectPtr<AR8BullActor> BullActor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	TObjectPtr<AR8RiderCharacter> RiderCharacter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	int64 BullSeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	int64 SessionSeed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	bool bAutoExportTelemetryCsv = true;

private:
	void StepSimulationFixed(double FixedDtSeconds);

	R8::Core::R8RideClock RideClock;
	R8::Core::RideState RideState;
	R8::BullAI::R8BullPolicy BullPolicy;
	R8::Rider::R8RiderController RiderController;
	R8::Dynamics::R8DynamicsWorld DynamicsWorld;
	R8::Rules::RulesetConfig ActiveRuleset;
	R8::Rules::RideEvaluationResult LastEvaluation;
	std::vector<R8::Core::RideEvent> RecordedEvents;

	uint32 CommandSequence = 0;
	bool bHornEmitted = false;
	bool bSessionActive = false;
	double StepAccumulatorSeconds = 0.0;
};
