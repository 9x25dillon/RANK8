// RANK//8 — Authoritative UE-side ride session component

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Sim/R8BullBook.h"
#include "Sim/R8EventNight.h"
#include "Sim/R8RideSimulation.h"
#include "Sim/R8ScriptedRider.h"
#include <vector>
#include "R8RideSessionComponent.generated.h"

class AR8ArenaDirector;
class AR8BullActor;
class AR8RiderCharacter;
class UR8RulesetData;

UENUM(BlueprintType)
enum class ER8ExperienceMode : uint8
{
	RideLab       UMETA(DisplayName = "Ride Lab"),
	PracticeChute UMETA(DisplayName = "Practice Chute"),
	EventNight    UMETA(DisplayName = "Event Night")
};

/**
 * Owns the fixed-step 120 Hz accumulator, runtime JSON profile loading,
 * Practice Chute / Event Night progression, persistent Bull Book scouting,
 * declared rider assist settings, and drives R8::Sim::R8RideSimulation.
 */
UCLASS(ClassGroup = (RANK8), meta = (BlueprintSpawnableComponent))
class RANK8_API UR8RideSessionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UR8RideSessionComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	void BeginSession();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	void ResetSession();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	bool SelectBullProfile(const FString& InProfileId);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	FString CycleBullProfile(int32 Delta);

	/** Switch between Ride Lab, Practice Chute (3 drills), and Event Night (3-round tournament). */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Mode")
	ER8ExperienceMode CycleExperienceMode();

	/** Advance to the next round/lesson when pressing Enter/(A) after a ride in Event Night / Practice Chute. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Mode")
	void PrepareNextModeAttempt();

	UFUNCTION(BlueprintPure, Category = "RANK8|Mode")
	ER8ExperienceMode GetExperienceMode() const { return ExperienceMode; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Mode")
	FString GetExperienceBannerText() const;

	/** False while Event Night is waiting for Enter to advance the card (round resolved, sat out, or finished). */
	UFUNCTION(BlueprintPure, Category = "RANK8|Mode")
	bool CanStartRide() const;

	/** Practice Chute and Event Night assign the bull and seed; the chute cannot reroll or swap them. */
	UFUNCTION(BlueprintPure, Category = "RANK8|Mode")
	bool IsDrawLocked() const { return ExperienceMode != ER8ExperienceMode::RideLab; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Mode")
	int32 GetEventNightNumber() const { return EventNightNumber; }

	const R8::Sim::R8EventNight& GetEventNight() const { return EventNight; }

	/**
	 * Event Night results come in from the fence: after the player's ride, the riders who
	 * follow post one at a time. How many riders of this round's order the board shows now.
	 */
	std::size_t GetEventRevealedRiders() const;
	/** Riders after the player are still being revealed. */
	bool IsEventRevealing() const;
	/** Enter during the reveal: show every result now. */
	void SkipEventReveal() { bEventRevealing = false; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Mode")
	FString GetActiveBullScoutingText() const;

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	FString CycleAssistPreset();

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	FString GetAssistPresetLabel() const;

	/** Watch-a-pro: a scripted spurring rider drives the next rides. Declared as an assist; never scores competitively. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	void SetAutopilot(bool bEnabled) { bAutopilot = bEnabled; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool IsAutopilot() const { return bAutopilot; }

	/** A declared assist (preset or autopilot) is set for the next ride: in competitive modes it is an exhibition. */
	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool IsDeclaringAssist() const { return BaseAssistPresetMask != 0U || bAutopilot; }

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	void SetStabilityFocusHeld(bool bHeld) { bStabilityFocusHeld = bHeld; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	bool IsStabilityFocusHeld() const { return bStabilityFocusHeld; }

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	bool StartReplay();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	bool ToggleReplay();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	float CycleReplaySpeed();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	bool ScrubReplayFrames(int32 DeltaFrames);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Session")
	bool JumpToReplayBookmark(int32 BookmarkIndex);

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

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	FString GetActiveBullDisplayName() const { return ActiveBullDisplayName; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Session")
	FName GetLastBullActionName() const { return LastBullActionName; }

	const R8::Core::R8RideClock& GetRideClock() const { return Simulation.Clock(); }
	const R8::Core::RideState& GetRideState() const { return Simulation.State(); }
	const R8::Dynamics::DynamicsStepReport& GetLastStepReport() const { return LastStepReport; }
	const R8::Rules::RideEvaluationResult& GetLastEvaluation() const { return Simulation.Evaluation(); }
	const std::vector<R8::Core::RideEvent>& GetRecordedEvents() const { return Simulation.Events(); }
	const std::vector<R8::Sim::DestabilizingMoment>& GetTopMoments() const { return Simulation.TopMoments(); }
	const std::vector<R8::Sim::RideMoment>& GetMoments() const { return Simulation.Moments(); }
	double GetLastFrontTouchdownSeconds() const { return Simulation.LastFrontTouchdownS(); }

	/** Real-time slow motion on the horn and the wreck, once the outcome is decided (never during live control). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Feel", meta = (ClampMin = 0.05, ClampMax = 1.0))
	float OutcomeSlowMoScale = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Feel", meta = (ClampMin = 0.0, ClampMax = 4.0))
	float OutcomeSlowMoRealSeconds = 1.2f;
	const R8::Sim::R8BullBook& GetBullBook() const { return BullBook; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Session")
	int32 TargetSimulationHz = 120;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Session")
	int32 QualificationDurationSeconds = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Session")
	FString BullProfileId = TEXT("TestBull_01");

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
	void RefreshProfileMetadata();
	void ConfigureDrawForCurrentMode();
	void PulseControllerHaptic(float Intensity, float DurationSeconds);
	void StepSimulationFixed();
	void TickReplay(double DeltaSeconds);
	void ApplyReplayFrame(const struct FR8ReplayFrame& Frame);
	AR8ArenaDirector* FindArenaDirector() const;

	R8::Sim::R8RideSimulation Simulation;
	R8::Sim::R8BullBook BullBook;
	R8::Dynamics::DynamicsStepReport LastStepReport{};
	ER8ExperienceMode ExperienceMode = ER8ExperienceMode::RideLab;
	int32 PracticeLessonIndex = 1;
	bool bLastLessonPassed = false;
	R8::Sim::R8EventNight EventNight;
	int32 EventNightNumber = 0;
	void StartNewEventNight();
	void StartEventReveal(std::size_t AlreadyPosted);
	bool bEventRevealing = false;
	std::size_t EventRevealBase = 0;
	double EventRevealStartRealSeconds = 0.0;
	/** Real seconds before the first rival posts (lets the slow-mo play) and between posts. */
	static constexpr double EventRevealDelaySeconds = 1.8;
	static constexpr double EventRevealIntervalSeconds = 1.25;
	FString ActiveBullDisplayName = TEXT("Iron Chute");
	FName LastBullActionName = TEXT("CHUTE_HOLD");
	uint32 BaseAssistPresetMask = 0U;
	bool bStabilityFocusHeld = false;
	double StepAccumulatorSeconds = 0.0;
	double ReplayAccumulatorSeconds = 0.0;
	double HapticCooldownSeconds = 0.0;
	void BeginOutcomeSlowMo();
	void EndOutcomeSlowMo();
	void TickOutcomeSlowMo();
	double SlowMoEndRealSeconds = -1.0;
	bool bSlowMoActive = false;
	bool bAutopilot = false;
	R8::Sim::R8ScriptedRider Autopilot;
	double LastBeatPulseSimSeconds = -1.0;
	std::size_t LastPulsedMomentCount = 0;
};
