// RANK//8 — Player controller: keyboard/gamepad -> UR8InputSampler, cameras, replay & bull selection

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "R8PlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AR8RideGameMode;
class UR8InputSampler;

/**
 * Routes player input into the rider's UR8InputSampler once per frame and binds
 * Ride Lab / Quick Ride controls without editor-authored input assets (§5.1):
 *
 *   Pelvis lean / fore-aft  : A/D, W/S            | Left stick
 *   Torso twist / free-arm  : Left/Right, Up/Down | Right stick
 *   Leg squeeze             : Space               | Left trigger (hold)
 *   Riding-hand grip (hold) : R-Shift / RMB / F   | Right trigger (hold)
 *   Stability focus / speed : Left Shift / V      | Left bumper (assist in ride; speed in replay)
 *   Replay play / pause     : Tab                 | Right bumper
 *   Chute ready / retry     : Enter               | A / South
 *   New seed variation      : N                   | X / West
 *   Back to chute           : R                   | B / East
 *   Camera cycle            : C                   | Y / North
 *   Prev / next bull, scrub : [ and ]             | D-Pad Left / Right
 *   Replay bookmarks 1..3   : 1 / 2 / 3           | —
 *   Skill / assist preset   : G                   | —
 *   Toggle telemetry / plot : F1 / F2             | Back / Special Left
 */
UCLASS()
class RANK8_API AR8PlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AR8PlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	UFUNCTION(BlueprintPure, Category = "RANK8|Input")
	bool IsTelemetryVisible() const { return bShowTelemetry; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Input")
	bool IsChartVisible() const { return bShowChart; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Input")
	bool IsVectorsVisible() const { return bShowVectors; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Input")
	bool IsBullBookVisible() const { return bShowBullBook; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Input")
	bool NeedsGripWrapReminder() const { return GripWrapReminderSeconds > 0.0f; }

	UFUNCTION(Exec)
	void R8Ready() { OnReady(); }

	UFUNCTION(Exec)
	void R8Reset() { OnResetToChute(); }

	UFUNCTION(Exec)
	void R8Seed(int32 BullSeed);

	UFUNCTION(Exec)
	void R8Bull(const FString& ProfileId);

	UFUNCTION(Exec)
	void R8Replay();

	UFUNCTION(Exec)
	void R8Camera() { OnCycleCamera(); }

	/** Dev: cycle Ride Lab / Practice Chute / Event Night (same as M). */
	UFUNCTION(Exec)
	void R8Mode() { OnCycleExperienceMode(); }

	/** Watch a pro ride your draw (declared assist: never scores competitively). R8Demo 0 hands control back. */
	UFUNCTION(Exec)
	void R8Demo(int32 bOn = 1);

	/** Dev/automation: treat the rope as wrapped at the chute so R8Ready can release without a held trigger. */
	UFUNCTION(Exec)
	void R8Wrap(int32 bOn = 1) { bDebugForceWrap = bOn != 0; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Input", meta = (ClampMin = 0, ClampMax = 0.9))
	float StickDeadZone = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Input", meta = (ClampMin = 0, ClampMax = 0.9))
	float TriggerDeadZone = 0.05f;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	void BuildInputMapping();
	void AddMappingContextToPlayer();
	void WireRiderIntoSession();

	UR8InputSampler* GetRiderSampler() const;
	AR8RideGameMode* GetRideGameMode() const;

	void OnReady();
	void OnNewSeedVariation();
	void OnResetToChute();
	void OnReplayToggle();
	void OnLeftBumperOrSpeed();
	void OnStepLeft();
	void OnStepRight();
	void OnBookmark1();
	void OnBookmark2();
	void OnBookmark3();
	void OnCycleCamera();
	void OnCycleAssistPreset();
	void OnCycleExperienceMode();
	void OnToggleBullBook();
	void OnToggleTelemetry();
	void OnToggleChart();
	void OnToggleVectors();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RideContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PelvisAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TorsoAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LegSqueezeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GripAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> StabilityHoldAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReplayAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReplaySpeedAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReadyAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NewVariationAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ResetAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> StepLeftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> StepRightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> Bookmark1Action;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> Bookmark2Action;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> Bookmark3Action;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CameraAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AssistPresetAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TelemetryAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ChartAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> VectorsAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ExperienceModeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BullBookAction;

	bool bShowTelemetry = true;
	bool bShowChart = true;
	bool bShowVectors = true;
	bool bShowBullBook = false;
	float GripWrapReminderSeconds = 0.0f;
	bool bDebugForceWrap = false;
};
