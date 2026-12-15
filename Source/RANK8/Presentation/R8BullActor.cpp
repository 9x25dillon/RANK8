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

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(kCylinderPath);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(kSpherePath);

	BullRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BullRoot"));
	SetRootComponent(BullRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(kConePath);
	auto Part = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh,
		const FVector& Location, const FVector& Scale, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		SetupProxy(Component, Mesh, Location, Scale, Rotation);
		return Component;
	};

	// Overlapping ellipsoids give the barrel, shoulders and haunches a continuous silhouette.
	// The authoritative body and saddle transforms remain unchanged.
	ProxyMesh = Part(TEXT("ProxyMesh"), BullRoot, SphereMesh.Object, FVector(-4.0, 0.0, 0.0), FVector(2.32, 1.00, 1.04));
	ShoulderHumpProxy = Part(TEXT("ShoulderHumpProxy"), BullRoot, SphereMesh.Object,
		FVector(68.0, 0.0, 38.0), FVector(0.80, 0.80, 0.60), FRotator(-10.0, 0.0, 0.0));
	HideDetailProxies.Add(Part(TEXT("BrisketProxy"), BullRoot, SphereMesh.Object,
		FVector(75.0, 0.0, -11.0), FVector(0.80, 0.89, 1.02)));
	HideDetailProxies.Add(Part(TEXT("HaunchProxy"), BullRoot, SphereMesh.Object,
		FVector(-72.0, 0.0, 3.0), FVector(0.90, 0.88, 0.98)));

	// A narrow loop follows the barrel instead of a solid rectangular band.
	for (int32 Segment = 0; Segment < 16; ++Segment)
	{
		const double A = Segment * 2.0 * PI / 16.0;
		const double B = (Segment + 1) * 2.0 * PI / 16.0;
		const FVector Start(32.0, 48.0 * FMath::Sin(A), 1.0 + 50.0 * FMath::Cos(A));
		const FVector End(32.0, 48.0 * FMath::Sin(B), 1.0 + 50.0 * FMath::Cos(B));
		const FString Name = Segment == 0 ? TEXT("BullRopeProxy") : FString::Printf(TEXT("RopeSegment%d"), Segment);
		UStaticMeshComponent* Rope = Part(*Name, BullRoot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
		PoseProxySegment(Rope, Start, End, 3.0f);
		if (Segment == 0) { BullRopeProxy = Rope; } else { RopeDetailProxies.Add(Rope); }
	}

	NeckPivot = CreateDefaultSubobject<USceneComponent>(TEXT("NeckPivot"));
	NeckPivot->SetupAttachment(BullRoot);
	NeckPivot->SetRelativeLocation(FVector(100.0, 0.0, 14.0));
	HideDetailProxies.Add(Part(TEXT("NeckProxy"), NeckPivot, SphereMesh.Object,
		FVector(0.0, 0.0, -4.0), FVector(0.66, 0.67, 0.76), FRotator(-22.0, 0.0, 0.0)));
	HeadProxy = Part(TEXT("HeadProxy"), NeckPivot, SphereMesh.Object,
		FVector(34.0, 0.0, -9.0), FVector(0.60, 0.48, 0.60), FRotator(-20.0, 0.0, 0.0));
	MuzzleProxy = Part(TEXT("MuzzleProxy"), NeckPivot, SphereMesh.Object,
		FVector(57.0, 0.0, -26.0), FVector(0.33, 0.46, 0.30), FRotator(-12.0, 0.0, 0.0));
	HideDetailProxies.Add(Part(TEXT("DewlapProxy"), NeckPivot, SphereMesh.Object,
		FVector(3.0, 0.0, -32.0), FVector(0.55, 0.23, 0.54), FRotator(22.0, 0.0, 0.0)));

	// Horns sweep out and then up. Each tip is a cone, pointing away from its root.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Sign = Side == 0 ? -1.0 : 1.0;
		HideDetailProxies.Add(Part(*FString::Printf(TEXT("EarProxy%d"), Side), NeckPivot, SphereMesh.Object,
			FVector(14.0, Sign * 31.0, 6.0), FVector(0.28, 0.38, 0.10), FRotator(0.0, Sign * 18.0, Sign * 12.0)));
		EyeProxies.Add(Part(*FString::Printf(TEXT("EyeProxy%d"), Side), NeckPivot, SphereMesh.Object,
			FVector(42.0, Sign * 20.0, 2.0), FVector(0.055, 0.045, 0.055)));
		UStaticMeshComponent* Horn = Part(Side == 0 ? TEXT("LeftHornProxy") : TEXT("RightHornProxy"),
			NeckPivot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
		const FVector HornRoot(22.0, Sign * 18.0, 15.0);
		const FVector HornBend(10.0, Sign * 46.0, 25.0);
		const FVector HornTip(17.0, Sign * 59.0, 47.0);
		PoseProxySegment(Horn, HornRoot, HornBend, 9.0f);
		if (Side == 0) { LeftHornProxy = Horn; } else { RightHornProxy = Horn; }
		UStaticMeshComponent* Tip = Part(*FString::Printf(TEXT("HornTipProxy%d"), Side), NeckPivot,
			ConeMesh.Object, FVector::ZeroVector, FVector::OneVector);
		PoseProxySegment(Tip, HornBend, HornTip, 9.5f);
		HornTipProxies.Add(Tip);
	}

	TailPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TailPivot"));
	TailPivot->SetupAttachment(BullRoot);
	TailPivot->SetRelativeLocation(FVector(-110.0, 0.0, 28.0));
	TailProxy = Part(TEXT("TailProxy"), TailPivot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
	PoseProxySegment(TailProxy, FVector::ZeroVector, FVector(-20.0, 0.0, -75.0), 4.5f);
	TailTuftProxy = Part(TEXT("TailTuftProxy"), TailPivot, SphereMesh.Object,
		FVector(-21.0, 0.0, -78.0), FVector(0.13, 0.13, 0.24), FRotator(15.0, 0.0, 0.0));

	// FL/FR/RL/RR, as in the existing contact-mask contract. Knees/hocks are visual only.
	const FVector HipSpots[] = {
		FVector(76.0, -31.0, -42.0), FVector(76.0, 31.0, -42.0),
		FVector(-76.0, -30.0, -42.0), FVector(-76.0, 30.0, -42.0)};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(HipSpots); ++Index)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("LegPivot%d"), Index));
		Pivot->SetupAttachment(BullRoot);
		Pivot->SetRelativeLocation(HipSpots[Index]);
		LegPivots.Add(Pivot);
		const FVector Knee(Index < 2 ? 5.0 : -10.0, 0.0, -42.0);
		UStaticMeshComponent* Leg = Part(*FString::Printf(TEXT("LegProxy%d"), Index), Pivot,
			SphereMesh.Object, FVector::ZeroVector, FVector::OneVector);
		PoseProxySegment(Leg, FVector(0.0, 0.0, 8.0), Knee, Index < 2 ? 28.0f : 31.0f);
		LegProxies.Add(Leg);
		HideDetailProxies.Add(Part(*FString::Printf(TEXT("KneeProxy%d"), Index), Pivot,
			SphereMesh.Object, Knee, FVector(0.20, 0.19, 0.23)));
		USceneComponent* LowerPivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("LowerLegPivot%d"), Index));
		LowerPivot->SetupAttachment(Pivot);
		LowerPivot->SetRelativeLocation(Knee);
		LowerLegPivots.Add(LowerPivot);
		const FVector HoofEnd(2.0 - Knee.X, 0.0, -46.0);
		UStaticMeshComponent* Lower = Part(*FString::Printf(TEXT("LowerLegProxy%d"), Index), LowerPivot,
			CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
		PoseProxySegment(Lower, FVector::ZeroVector, HoofEnd, 12.0f);
		HideDetailProxies.Add(Lower);
		HoofProxies.Add(Part(*FString::Printf(TEXT("HoofProxy%d"), Index), LowerPivot,
			SphereMesh.Object, HoofEnd, FVector(0.26, 0.22, 0.14)));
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
	for (UStaticMeshComponent* Detail : HideDetailProxies)
	{
		PaintHide(Detail, HideColor * 0.88f);
	}
	TintProxy(MuzzleProxy, HideColor * 0.22f + FLinearColor(0.035f, 0.025f, 0.022f));
	SetProxyScalar(MuzzleProxy, TEXT("Roughness"), 0.48f);
	TintProxy(TailTuftProxy, HideColor * 0.25f);
	for (UStaticMeshComponent* Eye : EyeProxies)
	{
		TintProxy(Eye, FLinearColor(0.012f, 0.009f, 0.006f));
		SetProxyScalar(Eye, TEXT("Roughness"), 0.22f);
	}
	for (UStaticMeshComponent* Tip : HornTipProxies)
	{
		TintProxy(Tip, HornColor * 0.78f);
		SetProxyScalar(Tip, TEXT("Roughness"), 0.48f);
	}
	for (UStaticMeshComponent* Leg : LegProxies)
	{
		PaintHide(Leg, HideColor * 0.65f);
	}

	TintProxy(BullRopeProxy, FLinearColor(0.78f, 0.66f, 0.42f));
	for (UStaticMeshComponent* Rope : RopeDetailProxies)
	{
		TintProxy(Rope, FLinearColor(0.78f, 0.66f, 0.42f));
	}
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
		if (LowerLegPivots.IsValidIndex(i) && LowerLegPivots[i])
		{
			// Fold unloaded knees and extend hocks on a kick; never reposition the sim's hooves.
			const float FoldDeg = bTouching ? 0.0f : (bRear ? -28.0f : 44.0f);
			LowerLegPivots[i]->SetRelativeRotation(FRotator(FoldDeg, 0.0f, 0.0f));
		}
	}
}
