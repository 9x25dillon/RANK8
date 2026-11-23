// RANK//8 — Bull presentation actor (driven by simulation state)

#include "Presentation/R8BullActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/R8CoordinateAdapters.h"

AR8BullActor::AR8BullActor()
{
	PrimaryActorTick.bCanEverTick = false;

	BullRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BullRoot"));
	SetRootComponent(BullRoot);

	ProxyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProxyMesh"));
	ProxyMesh->SetupAttachment(BullRoot);
}

void AR8BullActor::ApplySimulatedTransform(const FVector& LocationCm, const FQuat& Orientation)
{
	SetActorLocationAndRotation(LocationCm, Orientation, false, nullptr, ETeleportType::TeleportPhysics);
}

void AR8BullActor::ApplyCoreBodyState(const R8::Core::BodyState& BullBody)
{
	const R8::Core::UeVector UePos = R8::Core::ToUnreal(BullBody.position_m);
	const R8::Core::UeQuaternion UeRot = R8::Core::ToUnreal(BullBody.orientation);

	const FVector LocationCm(UePos.x, UePos.y, UePos.z);
	const FQuat Orientation(UeRot.x, UeRot.y, UeRot.z, UeRot.w);
	ApplySimulatedTransform(LocationCm, Orientation.GetNormalized());
}
