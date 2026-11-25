// RANK//8 — State-based replay orchestration subsystem

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "R8ReplaySubsystem.generated.h"

UENUM(BlueprintType)
enum class ER8ReplayMode : uint8
{
	Idle        UMETA(DisplayName = "Idle"),
	Recording   UMETA(DisplayName = "Recording"),
	PlayingBack UMETA(DisplayName = "Playing Back"),
	Paused      UMETA(DisplayName = "Paused")
};

USTRUCT(BlueprintType)
struct FR8ReplayFrame
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	int64 Tick = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	double SimTimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FVector BullLocationCm = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FVector RiderComLocationCm = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	TArray<FVector> HoofLocationsCm;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FVector4f HoofForcesN = FVector4f(0.0f, 0.0f, 0.0f, 0.0f);

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FQuat BullOrientation = FQuat::Identity;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FVector BullAngularVelocityRadps = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderPelvisLeanRad = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderTorsoTwistRad = 0.0f;

	/** SI fore-aft torso pitch, + = toward the bull's head. */
	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderPelvisPitchRad = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderFreeArmRad = 0.65f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	double BullHeightMeters = 1.35;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	double GripLoadN = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	double GripCapacityN = 1150.0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	int32 HoofContactCount = 4;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	uint8 HoofContactMask = 0x0F;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	uint8 BullActionCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FName BullActionName = TEXT("CHUTE_HOLD");

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	bool bHandAttached = true;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float InputPelvisLateral = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float InputPelvisForeAft = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float InputTorsoTwist = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float InputTorsoExtension = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float InputLegSqueeze = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float InputGripRequest = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	int32 AssistMask = 0;
};

/**
 * Records authoritative visual and diagnostic state frames for read-only
 * playback, slow-motion review, and bookmark scrubbing.
 * Playback never mutates authoritative ride scores or rule events (R8-T010).
 */
UCLASS()
class RANK8_API UR8ReplaySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	void StartRecording();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	void RecordFrame(const FR8ReplayFrame& Frame);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	void StopRecording();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool StartPlayback();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	void StopPlayback();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool TogglePause();

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool SeekToFrameIndex(int32 FrameIndex, FR8ReplayFrame& OutFrame);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool SeekToTick(int64 TargetTick, FR8ReplayFrame& OutFrame);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool StepFrames(int32 DeltaFrames, FR8ReplayFrame& OutFrame);

	/** Next frame of playback; returns false (and pauses at last frame) when done. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool AdvancePlayback(FR8ReplayFrame& OutFrame);

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	bool GetCurrentDisplayFrame(FR8ReplayFrame& OutFrame) const;

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	bool IsInReplayReview() const { return Mode == ER8ReplayMode::PlayingBack || Mode == ER8ReplayMode::Paused; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	int32 GetPlaybackIndex() const { return PlaybackIndex; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	ER8ReplayMode GetReplayMode() const { return Mode; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	int32 GetFrameCount() const { return Frames.Num(); }

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	float GetPlaybackSpeed() const { return PlaybackSpeed; }

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	void SetPlaybackSpeed(float NewSpeed);

	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	float CyclePlaybackSpeed();

	const TArray<FR8ReplayFrame>& GetFrames() const { return Frames; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Replay")
	int32 MaxFrames = 3600;

private:
	ER8ReplayMode Mode = ER8ReplayMode::Idle;
	int32 PlaybackIndex = 0;
	int32 DisplayIndex = 0;
	float PlaybackSpeed = 1.0f;
	TArray<FR8ReplayFrame> Frames;
};
