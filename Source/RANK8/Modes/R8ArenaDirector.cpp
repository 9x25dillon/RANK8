// RANK//8 — Arena venue, gate, and broadcast cues director

#include "Modes/R8ArenaDirector.h"
#include "RANK8.h"

AR8ArenaDirector::AR8ArenaDirector()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AR8ArenaDirector::TriggerChuteRelease()
{
	UE_LOG(LogRANK8, Log, TEXT("ArenaDirector: Chute release cue triggered."));
}

void AR8ArenaDirector::TriggerQualificationHorn()
{
	UE_LOG(LogRANK8, Log, TEXT("ArenaDirector: Eight-second qualification horn triggered."));
}

void AR8ArenaDirector::TriggerBuckOffCue()
{
	UE_LOG(LogRANK8, Log, TEXT("ArenaDirector: Buck-off / ride-end cue triggered."));
}
