// RANK//8 — Authoritative UE-side ride session component

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Sim/R8RideSimulation.h"
#include <vector>
#include "R8RideSessionComponent.generated.h"

class AR8BullActor;
class AR8RiderCharacter;
class UR8RulesetData;

/**
 * Owns the fixed-step 120 Hz accumulator and drives the authoritative F0
 * simulation (R8::Sim::R8RideSimulation: BullPolicy -> RiderController ->
 * Dynamics -> Rules), forwarding results to Presentation actors, Telemetry,
 * and Replay subsystems. The same simulation class runs the headless golden tests.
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

	/**
	 * Play the last ride's recorded frames back onto the bull and rider at real
	 * speed. Read-only: never touches the simulation, events or score (R8-T010).
	 * Returns false while a ride is running or when nothing was recorded.
	 */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	bool StartReplay();

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool IsSessionActive() const { return Simulation.IsActive(); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	int64 GetCurrentTick() const { return static_cast<int64>(Simulation.Clock().Tick()); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	double GetSimulatedTimeSeconds() const { return Simulation.Clock().TimeSeconds(); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool HasReachedQualification() const { return Simulation.Clock().HasReachedQualification(); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	FString GetLastDiagnosis() const;

	const R8::Core::R8RideClock& GetRideClock() const { return Simulation.Clock(); }
	const R8::Core::RideState& GetRideState() const { return Simulation.State(); }
	const R8::Rules::RideEvaluationResult& GetLastEvaluation() const { return Simulation.Evaluation(); }
	const std::vector<R8::Core::RideEvent>& GetRecordedEvents() const { return Simulation.Events(); }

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
	void StepSimulationFixed();
	void TickReplay(double DeltaSeconds);
	void ApplyReplayFrame(const struct FR8ReplayFrame& Frame);

	R8::Sim::R8RideSimulation Simulation;
	double StepAccumulatorSeconds = 0.0;
	double ReplayAccumulatorSeconds = 0.0;
};
