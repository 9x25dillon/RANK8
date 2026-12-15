// RANK//8 — Articulated bull presentation actor (driven by authoritative simulation state)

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
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(kSpherePath);

	BullRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BullRoot"));
	SetRootComponent(BullRoot);

	// Muscular barrel & flank: 2.2 m long, 0.82 m wide, 0.90 m deep. +X is forward.
	ProxyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProxyMesh"));
	ProxyMesh->SetupAttachment(BullRoot);
	SetupProxy(ProxyMesh, CubeMesh.Object, FVector::ZeroVector, FVector(2.20, 0.82, 0.90));

	// Brahma-style shoulder hump forward of the bull rope for strong silhouette legibility.
	ShoulderHumpProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShoulderHumpProxy"));
	ShoulderHumpProxy->SetupAttachment(BullRoot);
	SetupProxy(ShoulderHumpProxy, SphereMesh.Object, FVector(68.0, 0.0, 44.0), FVector(0.62, 0.56, 0.44));

	// Bull rope band behind the shoulders where the rider's hand anchors.
	BullRopeProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BullRopeProxy"));
	BullRopeProxy->SetupAttachment(BullRoot);
	SetupProxy(BullRopeProxy, CubeMesh.Object, FVector(32.0, 0.0, 2.0), FVector(0.08, 0.86, 0.94));

	// Articulated neck & head pivot.
	NeckPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NeckPivot"));
	NeckPivot->SetupAttachment(BullRoot);
	NeckPivot->SetRelativeLocation(FVector(105.0, 0.0, 18.0));

	HeadProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadProxy"));
	HeadProxy->SetupAttachment(NeckPivot);
	SetupProxy(HeadProxy, CubeMesh.Object, FVector(32.0, 0.0, -4.0), FVector(0.58, 0.44, 0.48), FRotator(-18.0, 0.0, 0.0));

	LeftHornProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftHornProxy"));
	LeftHornProxy->SetupAttachment(NeckPivot);
	SetupProxy(LeftHornProxy, CylinderMesh.Object, FVector(36.0, -34.0, 18.0), FVector(0.08, 0.08, 0.42), FRotator(14.0, 0.0, -68.0));

	RightHornProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightHornProxy"));
	RightHornProxy->SetupAttachment(NeckPivot);
	SetupProxy(RightHornProxy, CylinderMesh.Object, FVector(36.0, 34.0, 18.0), FVector(0.08, 0.08, 0.42), FRotator(14.0, 0.0, 68.0));

	// Articulated tail pivot at rear croup.
	TailPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TailPivot"));
	TailPivot->SetupAttachment(BullRoot);
	TailPivot->SetRelativeLocation(FVector(-110.0, 0.0, 30.0));

	TailProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TailProxy"));
	TailProxy->SetupAttachment(TailPivot);
	SetupProxy(TailProxy, CylinderMesh.Object, FVector(-14.0, 0.0, -34.0), FVector(0.07, 0.07, 0.72), FRotator(22.0, 0.0, 0.0));

	// Four articulated leg hip/shoulder pivots (FL=0, FR=1, RL=2, RR=3; Note UE +Y is Right, SI +Y is Left).
	static const FVector HipSpots[] = {
		FVector(80.0, -28.0, -42.0), // FL (UE -Y = left)
		FVector(80.0,  28.0, -42.0), // FR (UE +Y = right)
		FVector(-80.0, -28.0, -42.0), // RL
		FVector(-80.0,  28.0, -42.0)  // RR
	};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(HipSpots); ++Index)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("LegPivot%d"), Index));
		Pivot->SetupAttachment(BullRoot);
		Pivot->SetRelativeLocation(HipSpots[Index]);
		LegPivots.Add(Pivot);

		UStaticMeshComponent* Leg = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("LegProxy%d"), Index));
		Leg->SetupAttachment(Pivot);
		SetupProxy(Leg, CylinderMesh.Object, FVector(0.0, 0.0, -46.0), FVector(0.18, 0.18, 0.88));
		LegProxies.Add(Leg);

		UStaticMeshComponent* Hoof = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("HoofProxy%d"), Index));
		Hoof->SetupAttachment(Pivot);
		SetupProxy(Hoof, CylinderMesh.Object, FVector(2.0, 0.0, -88.0), FVector(0.21, 0.21, 0.12));
		HoofProxies.Add(Hoof);
	}

	SaddleAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("SaddleAnchor"));
	SaddleAnchor->SetupAttachment(BullRoot);
	SaddleAnchor->SetRelativeLocation(FVector(22.0, 0.0, 45.0));
}

void AR8BullActor::BeginPlay()
{
	Super::BeginPlay();
	RefreshColors();
}

void AR8BullActor::RefreshColors()
{
	using namespace R8::Presentation;

	auto PaintHide = [](UStaticMeshComponent* Mesh, const FLinearColor& Base) {
		if (UMaterialInstanceDynamic* HideMid = ApplyMaster(Mesh, kHideMaterialPath))
		{
			HideMid->SetVectorParameterValue(TEXT("ColorA"), Base);
			HideMid->SetVectorParameterValue(TEXT("ColorB"), Base * 1.35f);
		}
		else
		{
			TintProxy(Mesh, Base);
		}
	};

	PaintHide(ProxyMesh, HideColor);
	PaintHide(ShoulderHumpProxy, HideColor * 0.88f);
	PaintHide(HeadProxy, HideColor * 0.72f);
	PaintHide(TailProxy, HideColor * 0.55f);
	for (UStaticMeshComponent* Leg : LegProxies)
	{
		PaintHide(Leg, HideColor * 0.65f);
	}

	TintProxy(BullRopeProxy, FLinearColor(0.78f, 0.66f, 0.42f));
	TintProxy(LeftHornProxy, HornColor);
	TintProxy(RightHornProxy, HornColor);
	for (UStaticMeshComponent* Hoof : HoofProxies)
	{
		TintProxy(Hoof, FLinearColor(0.12f, 0.10f, 0.09f));
	}
}

void AR8BullActor::ApplyProfileVisuals(const FString& ProfileId)
{
	if (ProfileId.Contains(TEXT("Practice")))
	{
		HideColor = FLinearColor(0.62f, 0.46f, 0.24f); // Schoolmaster buckskin tan
		HornColor = FLinearColor(0.84f, 0.80f, 0.70f);
	}
	else if (ProfileId.Contains(TEXT("Sidewinder")))
	{
		HideColor = FLinearColor(0.28f, 0.25f, 0.24f); // Sidewinder smoky brindle grey
		HornColor = FLinearColor(0.82f, 0.78f, 0.68f);
	}
	else if (ProfileId.Contains(TEXT("Tombstone")))
	{
		HideColor = FLinearColor(0.07f, 0.07f, 0.08f); // Tombstone championship black
		HornColor = FLinearColor(0.93f, 0.91f, 0.85f);
	}
	else
	{
		HideColor = FLinearColor(0.38f, 0.19f, 0.08f); // Iron Chute mahogany
		HornColor = FLinearColor(0.86f, 0.82f, 0.72f);
	}
	RefreshColors();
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

void AR8BullActor::ApplyArticulation(
	R8::BullAI::BullActionKind Action,
	const FVector& AngularVelRadps,
	uint8 HoofContactMask,
	double SimTimeSeconds)
{
	using R8::BullAI::BullActionKind;

	// Neck leads spins in yaw (SI +Z is CCW/left -> UE -Yaw) and tucks down on nose-dives/kicks.
	float NeckPitchDeg = FMath::Clamp(-static_cast<float>(AngularVelRadps.Y) * 10.0f, -26.0f, 18.0f);
	if (Action == BullActionKind::NoseDive)
	{
		NeckPitchDeg -= 18.0f;
	}
	else if (Action == BullActionKind::Kick)
	{
		NeckPitchDeg -= 10.0f;
	}
	const float NeckYawDeg = FMath::Clamp(-static_cast<float>(AngularVelRadps.Z) * 14.0f, -32.0f, 32.0f);
	const float NeckRollDeg = FMath::Clamp(static_cast<float>(AngularVelRadps.X) * 8.0f, -18.0f, 18.0f);
	if (NeckPivot)
	{
		NeckPivot->SetRelativeRotation(FRotator(NeckPitchDeg, NeckYawDeg, NeckRollDeg));
	}

	// Tail whips opposite pitch & yaw angular velocity.
	if (TailPivot)
	{
		const float TailPitch = 28.0f + FMath::Clamp(static_cast<float>(AngularVelRadps.Y) * 18.0f, -25.0f, 45.0f);
		const float TailRoll = FMath::Clamp(static_cast<float>(AngularVelRadps.Z) * 16.0f, -40.0f, 40.0f);
		TailPivot->SetRelativeRotation(FRotator(TailPitch, 0.0f, TailRoll));
	}

	// Four-leg procedural kick/plant response from hoof contact mask.
	const float GaitOsc = FMath::Sin(static_cast<float>(SimTimeSeconds * 9.5));
	for (int32 i = 0; i < LegPivots.Num(); ++i)
	{
		USceneComponent* Pivot = LegPivots[i];
		if (!Pivot)
		{
			continue;
		}
		const bool bTouching = (HoofContactMask & (1U << i)) != 0;
		const bool bRear = (i >= 2);
		const float SidePhase = (i % 2 == 0) ? 1.0f : -1.0f;

		float LegPitchDeg = 0.0f;
		if (!bTouching)
		{
			// Airborne: rear hooves kick high aft (+Pitch swings bottom backward in UE); front legs tuck.
			if (bRear)
			{
				LegPitchDeg = (Action == BullActionKind::Kick) ? 52.0f : 36.0f;
			}
			else
			{
				LegPitchDeg = -22.0f;
			}
		}
		else
		{
			if (Action == BullActionKind::NoseDive && !bRear)
			{
				LegPitchDeg = 14.0f; // Front hooves braced forward during plant
			}
			else if (Action == BullActionKind::SpinLeft || Action == BullActionKind::SpinRight || Action == BullActionKind::Reverse)
			{
				LegPitchDeg = 10.0f * SidePhase * GaitOsc;
			}
		}
		Pivot->SetRelativeRotation(FRotator(LegPitchDeg, 0.0f, 0.0f));
	}
}
