// RANK//8 — State-based replay orchestration subsystem

#include "Replay/R8ReplaySubsystem.h"

void UR8ReplaySubsystem::StartRecording()
{
	Frames.Reset();
	Frames.Reserve(FMath::Clamp(MaxFrames, 1, 7200));
	PlaybackIndex = 0;
	DisplayIndex = 0;
	Mode = ER8ReplayMode::Recording;
}

void UR8ReplaySubsystem::RecordFrame(const FR8ReplayFrame& Frame)
{
	if (Mode != ER8ReplayMode::Recording || Frames.Num() >= MaxFrames)
	{
		return;
	}

	Frames.Add(Frame);
	DisplayIndex = Frames.Num() - 1;
}

void UR8ReplaySubsystem::StopRecording()
{
	if (Mode == ER8ReplayMode::Recording)
	{
		Mode = ER8ReplayMode::Idle;
	}
}

bool UR8ReplaySubsystem::StartPlayback()
{
	if (Frames.IsEmpty())
	{
		return false;
	}

	PlaybackIndex = 0;
	DisplayIndex = 0;
	Mode = ER8ReplayMode::PlayingBack;
	return true;
}

void UR8ReplaySubsystem::StopPlayback()
{
	if (Mode == ER8ReplayMode::PlayingBack || Mode == ER8ReplayMode::Paused)
	{
		Mode = ER8ReplayMode::Idle;
	}
}

bool UR8ReplaySubsystem::TogglePause()
{
	if (Mode == ER8ReplayMode::PlayingBack)
	{
		Mode = ER8ReplayMode::Paused;
		return true;
	}
	if (Mode == ER8ReplayMode::Paused)
	{
		if (PlaybackIndex >= Frames.Num())
		{
			PlaybackIndex = 0;
			DisplayIndex = 0;
		}
		Mode = ER8ReplayMode::PlayingBack;
		return true;
	}
	return false;
}

bool UR8ReplaySubsystem::SeekToFrameIndex(int32 FrameIndex, FR8ReplayFrame& OutFrame)
{
	if (Frames.IsEmpty())
	{
		return false;
	}

	const int32 Clamped = FMath::Clamp(FrameIndex, 0, Frames.Num() - 1);
	PlaybackIndex = Clamped;
	DisplayIndex = Clamped;
	OutFrame = Frames[Clamped];
	if (Mode == ER8ReplayMode::Idle)
	{
		Mode = ER8ReplayMode::Paused;
	}
	return true;
}

bool UR8ReplaySubsystem::SeekToTick(int64 TargetTick, FR8ReplayFrame& OutFrame)
{
	if (Frames.IsEmpty())
	{
		return false;
	}
	int32 BestIdx = 0;
	int64 BestDiff = TNumericLimits<int64>::Max();
	for (int32 i = 0; i < Frames.Num(); ++i)
	{
		const int64 Diff = FMath::Abs(Frames[i].Tick - TargetTick);
		if (Diff < BestDiff)
		{
			BestDiff = Diff;
			BestIdx = i;
		}
	}
	Mode = ER8ReplayMode::Paused;
	return SeekToFrameIndex(BestIdx, OutFrame);
}

bool UR8ReplaySubsystem::StepFrames(int32 DeltaFrames, FR8ReplayFrame& OutFrame)
{
	if (Frames.IsEmpty())
	{
		return false;
	}
	Mode = ER8ReplayMode::Paused;
	return SeekToFrameIndex(DisplayIndex + DeltaFrames, OutFrame);
}

bool UR8ReplaySubsystem::AdvancePlayback(FR8ReplayFrame& OutFrame)
{
	if (Mode != ER8ReplayMode::PlayingBack || !Frames.IsValidIndex(PlaybackIndex))
	{
		if (Mode == ER8ReplayMode::PlayingBack)
		{
			Mode = ER8ReplayMode::Idle;
		}
		return false;
	}
	DisplayIndex = PlaybackIndex;
	OutFrame = Frames[PlaybackIndex++];
	if (PlaybackIndex >= Frames.Num())
	{
		Mode = ER8ReplayMode::Idle;
	}
	return true;
}

bool UR8ReplaySubsystem::GetCurrentDisplayFrame(FR8ReplayFrame& OutFrame) const
{
	if (!Frames.IsValidIndex(DisplayIndex))
	{
		return false;
	}
	OutFrame = Frames[DisplayIndex];
	return true;
}

void UR8ReplaySubsystem::SetPlaybackSpeed(float NewSpeed)
{
	PlaybackSpeed = FMath::Clamp(NewSpeed, 0.1f, 2.0f);
}

float UR8ReplaySubsystem::CyclePlaybackSpeed()
{
	if (PlaybackSpeed > 0.75f)
	{
		PlaybackSpeed = 0.5f;
	}
	else if (PlaybackSpeed > 0.35f)
	{
		PlaybackSpeed = 0.25f;
	}
	else if (PlaybackSpeed > 0.15f)
	{
		PlaybackSpeed = 0.1f;
	}
	else
	{
		PlaybackSpeed = 1.0f;
	}
	return PlaybackSpeed;
}
