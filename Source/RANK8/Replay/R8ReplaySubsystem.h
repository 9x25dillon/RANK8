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
	PlayingBack UMETA(DisplayName = "Playing Back")
};

USTRUCT(BlueprintType)
struct FR8ReplayFrame
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	int64 Tick = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FVector BullLocationCm = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	FQuat BullOrientation = FQuat::Identity;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderPelvisLeanRad = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderTorsoTwistRad = 0.0f;

	/** SI fore-aft torso pitch, + = toward the bull's head. */
	UPROPERTY(BlueprintReadOnly, Category = "RANK8|Replay")
	float RiderPelvisPitchRad = 0.0f;
};

/**
 * Records authoritative visual state frames for read-only playback and scrubbing.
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
	bool SeekToFrameIndex(int32 FrameIndex, FR8ReplayFrame& OutFrame);

	/** Next frame of playback; returns false (and goes idle) after the last one. */
	UFUNCTION(BlueprintCallable, Category = "RANK8|Replay")
	bool AdvancePlayback(FR8ReplayFrame& OutFrame);

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	int32 GetPlaybackIndex() const { return PlaybackIndex; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	ER8ReplayMode GetReplayMode() const { return Mode; }

	UFUNCTION(BlueprintPure, Category = "RANK8|Replay")
	int32 GetFrameCount() const { return Frames.Num(); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RANK8|Replay")
	int32 MaxFrames = 3600;

private:
	ER8ReplayMode Mode = ER8ReplayMode::Idle;
	int32 PlaybackIndex = 0;
	TArray<FR8ReplayFrame> Frames;
};
