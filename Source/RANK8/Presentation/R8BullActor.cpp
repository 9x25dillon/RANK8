// RANK//8 — Bull presentation actor (driven by simulation state)

#include "Presentation/R8BullActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/R8CoordinateAdapters.h"
#include "Presentation/R8ProxyShapes.h"
#include "UObject/ConstructorHelpers.h"

AR8BullActor::AR8BullActor()
{
	using namespace R8::Presentation;

	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(kCubePath);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(kCylinderPath);

	// The actor root is the simulated bull root: body centre, 1.35 m above the dirt at rest.
	BullRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BullRoot"));
	SetRootComponent(BullRoot);

	// Body: 2.2 m long, 0.8 m wide, 0.9 m deep. +X is the bull's forward.
	ProxyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProxyMesh"));
	ProxyMesh->SetupAttachment(BullRoot);
	SetupProxy(ProxyMesh, CubeMesh.Object, FVector::ZeroVector, FVector(2.2, 0.8, 0.9));

	HeadProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadProxy"));
	HeadProxy->SetupAttachment(BullRoot);
	SetupProxy(HeadProxy, CubeMesh.Object, FVector(135.0, 0.0, 15.0), FVector(0.6, 0.45, 0.5), FRotator(-20.0, 0.0, 0.0));

	// Legs reach from the body's underside (-45 cm) to the dirt (-135 cm).
	static const FVector LegSpots[] = {
		FVector(80.0, 28.0, -90.0), FVector(80.0, -28.0, -90.0),
		FVector(-80.0, 28.0, -90.0), FVector(-80.0, -28.0, -90.0)};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(LegSpots); ++Index)
	{
		UStaticMeshComponent* Leg = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("LegProxy%d"), Index));
		Leg->SetupAttachment(BullRoot);
		SetupProxy(Leg, CylinderMesh.Object, LegSpots[Index], FVector(0.18, 0.18, 0.9));
		LegProxies.Add(Leg);
	}

	SaddleAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("SaddleAnchor"));
	SaddleAnchor->SetupAttachment(BullRoot);
	SaddleAnchor->SetRelativeLocation(FVector(25.0, 0.0, 45.0));
}

void AR8BullActor::BeginPlay()
{
	Super::BeginPlay();

	R8::Presentation::TintProxy(ProxyMesh, HideColor);
	R8::Presentation::TintProxy(HeadProxy, HideColor * 0.7f);
	for (UStaticMeshComponent* Leg : LegProxies)
	{
		R8::Presentation::TintProxy(Leg, HideColor * 0.6f);
	}
}

void AR8BullActor::ApplySimulatedTransform(const FVector& LocationCm, const FQuat& Orientation)
{
	const FTransform SimTransform(Orientation, LocationCm);
	SetActorTransform(SimTransform * SimOrigin, false, nullptr, ETeleportType::TeleportPhysics);
}

void AR8BullActor::ApplyCoreBodyState(const R8::Core::BodyState& BullBody)
{
	const R8::Core::UeVector UePos = R8::Core::ToUnreal(BullBody.position_m);
	const R8::Core::UeQuaternion UeRot = R8::Core::ToUnreal(BullBody.orientation);

	const FVector LocationCm(UePos.x, UePos.y, UePos.z);
	const FQuat Orientation(UeRot.x, UeRot.y, UeRot.z, UeRot.w);
	ApplySimulatedTransform(LocationCm, Orientation.GetNormalized());
}
