// RANK//8 — State-based replay orchestration subsystem

#include "Replay/R8ReplaySubsystem.h"

void UR8ReplaySubsystem::StartRecording()
{
	Frames.Reset();
	Frames.Reserve(FMath::Clamp(MaxFrames, 1, 7200));
	PlaybackIndex = 0;
	Mode = ER8ReplayMode::Recording;
}

void UR8ReplaySubsystem::RecordFrame(const FR8ReplayFrame& Frame)
{
	if (Mode != ER8ReplayMode::Recording || Frames.Num() >= MaxFrames)
	{
		return;
	}

	Frames.Add(Frame);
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
	Mode = ER8ReplayMode::PlayingBack;
	return true;
}

void UR8ReplaySubsystem::StopPlayback()
{
	if (Mode == ER8ReplayMode::PlayingBack)
	{
		Mode = ER8ReplayMode::Idle;
	}
}

bool UR8ReplaySubsystem::SeekToFrameIndex(int32 FrameIndex, FR8ReplayFrame& OutFrame)
{
	if (!Frames.IsValidIndex(FrameIndex))
	{
		return false;
	}

	PlaybackIndex = FrameIndex;
	OutFrame = Frames[FrameIndex];
	return true;
}

bool UR8ReplaySubsystem::AdvancePlayback(FR8ReplayFrame& OutFrame)
{
	if (Mode != ER8ReplayMode::PlayingBack || !Frames.IsValidIndex(PlaybackIndex))
	{
		Mode = Mode == ER8ReplayMode::PlayingBack ? ER8ReplayMode::Idle : Mode;
		return false;
	}
	OutFrame = Frames[PlaybackIndex++];
	if (PlaybackIndex >= Frames.Num())
	{
		Mode = ER8ReplayMode::Idle;
	}
	return true;
}
