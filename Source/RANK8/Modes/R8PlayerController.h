// RANK//8 — Player controller: keyboard/gamepad -> UR8InputSampler (R8-011)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "R8PlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AR8RideGameMode;
class UR8InputSampler;

/**
 * Routes player input into the rider's UR8InputSampler once per frame.
 *
 * Input actions and the mapping context are built in C++ at runtime so the
 * project stays playable without editor-authored input assets. Keyboard and
 * gamepad are both first-class (design doc §5.1):
 *
 *   Pelvis lean / fore-aft  : A/D, W/S          | Left stick
 *   Torso twist / extension : Left/Right, Up/Down | Right stick (right = turn right)
 *   Leg squeeze             : Space             | Left trigger
 *   Open riding hand        : F                 | Right trigger
 *   Chute ready             : Enter             | A / South
 *   Back to chute           : R                 | B / East
 *   Toggle telemetry        : F1                | Back / Special Left
 *
 * The riding hand is closed by default and the open-hand input eases it, so
 * nobody has to hold an analog trigger just to stay on the bull. A full
 * press is an explicit release (no score before the horn).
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

	/** Console: same as the Ready button (start, or retry after a ride). */
	UFUNCTION(Exec)
	void R8Ready() { OnReady(); }

	/** Console: same as the back-to-chute button. */
	UFUNCTION(Exec)
	void R8Reset() { OnResetToChute(); }

	/** Console: draw bull seed N and return to the chute (seed 1 never nose-dives; try 6). */
	UFUNCTION(Exec)
	void R8Seed(int32 BullSeed);

	/** Console: replay the last ride (bull and rider posture, including fore-aft pitch). */
	UFUNCTION(Exec)
	void R8Replay();

	/** Gamepad stick dead zone (radial, 0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RANK8|Input", meta = (ClampMin = 0, ClampMax = 0.9))
	float StickDeadZone = 0.15f;

	/** Gamepad trigger dead zone (0..1). */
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
	void OnResetToChute();
	void OnToggleTelemetry();

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RideContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PelvisAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TorsoAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LegSqueezeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> OpenHandAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReadyAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ResetAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TelemetryAction;

	bool bShowTelemetry = true;
};
