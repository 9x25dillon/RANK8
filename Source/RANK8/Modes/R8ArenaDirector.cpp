// RANK//8 — Arena venue, gate, and broadcast cues director

#include "Modes/R8ArenaDirector.h"
#include "Components/StaticMeshComponent.h"
#include "Presentation/R8ProxyShapes.h"
#include "RANK8.h"
#include "UObject/ConstructorHelpers.h"

AR8ArenaDirector::AR8ArenaDirector()
{
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ArenaRoot")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(R8::Presentation::kCubePath);
	DirtFloor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DirtFloor"));
	DirtFloor->SetupAttachment(GetRootComponent());
	R8::Presentation::SetupProxy(DirtFloor, CubeMesh.Object, FVector(0.0, 0.0, -5.0), FVector(30.0, 30.0, 0.1));
}

void AR8ArenaDirector::BeginPlay()
{
	Super::BeginPlay();
	R8::Presentation::TintProxy(DirtFloor, DirtColor);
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
