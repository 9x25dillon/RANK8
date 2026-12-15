// RANK//8 — Articulated rider presentation character & multi-camera adapter

#include "Presentation/R8RiderCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Presentation/R8BullActor.h"
#include "Presentation/R8InputSampler.h"
#include "Presentation/R8ProxyShapes.h"
#include "RANK8.h"
#include "UObject/ConstructorHelpers.h"

AR8RiderCharacter::AR8RiderCharacter()
{
	using namespace R8::Presentation;

	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	InputSampler = CreateDefaultSubobject<UR8InputSampler>(TEXT("InputSampler"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(kCubePath);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(kCylinderPath);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(kSpherePath);

	USceneComponent* Root = GetRootComponent();

	DismountRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DismountRoot"));
	DismountRoot->SetupAttachment(Root);

	auto Part = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh,
		const FVector& Location, const FVector& Scale, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Component->SetupAttachment(Parent);
		SetupProxy(Component, Mesh, Location, Scale, Rotation);
		return Component;
	};
	PelvisProxy = Part(TEXT("PelvisProxy"), DismountRoot, SphereMesh.Object,
		FVector(0.0, 0.0, 8.0), FVector(0.34, 0.41, 0.24));
	BeltProxy = Part(TEXT("BeltProxy"), DismountRoot, CylinderMesh.Object,
		FVector(0.0, 0.0, 15.0), FVector(0.30, 0.40, 0.05));
	BuckleProxy = Part(TEXT("BuckleProxy"), DismountRoot, CubeMesh.Object,
		FVector(15.5, 0.0, 15.0), FVector(0.025, 0.09, 0.065));

	// Thigh, knee, chap and boot share an unscaled pivot so squeeze never scales the boot.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Sign = Side == 0 ? -1.0 : 1.0;
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("ChapPivot%d"), Side));
		Pivot->SetupAttachment(DismountRoot);
		ChapPivots.Add(Pivot);
		const FVector Hip(0.0, Sign * 16.0, 7.0);
		const FVector Knee(17.0, Sign * 46.0, -20.0);
		const FVector Ankle(-1.0, Sign * 51.0, -62.0);
		UStaticMeshComponent* Thigh = Part(*FString::Printf(TEXT("ThighProxy%d"), Side), Pivot,
			SphereMesh.Object, FVector::ZeroVector, FVector::OneVector);
		PoseProxySegment(Thigh, Hip, Knee, 19.0f);
		ChapDetailProxies.Add(Thigh);
		ChapDetailProxies.Add(Part(*FString::Printf(TEXT("RiderKneeProxy%d"), Side), Pivot,
			SphereMesh.Object, Knee, FVector(0.19, 0.18, 0.22)));
		UStaticMeshComponent* Leg = Part(Side == 0 ? TEXT("LeftLegProxy") : TEXT("RightLegProxy"), Pivot,
			SphereMesh.Object, FVector::ZeroVector, FVector::OneVector);
		PoseProxySegment(Leg, Knee, Ankle, 17.0f);
		if (Side == 0) { LeftLegProxy = Leg; } else { RightLegProxy = Leg; }
		BootProxies.Add(Part(*FString::Printf(TEXT("BootProxy%d"), Side), Pivot, CubeMesh.Object,
			Ankle + FVector(7.0, 0.0, -3.0), FVector(0.29, 0.16, 0.15), FRotator(0.0, Sign * 8.0, 0.0)));
		for (int32 Fringe = 0; Fringe < 4; ++Fringe)
		{
			ChapDetailProxies.Add(Part(*FString::Printf(TEXT("ChapFringe%d_%d"), Side, Fringe), Pivot,
				CubeMesh.Object, FVector(7.0 - Fringe * 2.0, Sign * 58.0, -22.0 - Fringe * 8.0),
				FVector(0.14, 0.025, 0.055), FRotator(-18.0, 0.0, Sign * 12.0)));
		}
	}

	TorsoPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TorsoPivot"));
	TorsoPivot->SetupAttachment(DismountRoot);
	TorsoPivot->SetRelativeLocation(FVector(0.0, 0.0, 15.0));
	TorsoProxy = Part(TEXT("TorsoProxy"), TorsoPivot, SphereMesh.Object,
		FVector(0.0, 0.0, 30.0), FVector(0.32, 0.46, 0.60));
	VestProxy = Part(TEXT("VestProxy"), TorsoPivot, CubeMesh.Object,
		FVector(0.0, 0.0, 30.0), FVector(0.34, 0.48, 0.46));
	NeckProxy = Part(TEXT("NeckProxy"), TorsoPivot, CylinderMesh.Object,
		FVector(0.0, 0.0, 63.0), FVector(0.12, 0.12, 0.15));
	HeadProxy = Part(TEXT("HeadProxy"), TorsoPivot, SphereMesh.Object,
		FVector(1.0, 0.0, 74.0), FVector(0.23, 0.22, 0.27));

	// A broad oval brim and low rounded crown read as a cowboy hat rather than a top hat.
	HatBrimProxy = Part(TEXT("HatBrimProxy"), TorsoPivot, CylinderMesh.Object,
		FVector(1.0, 0.0, 85.0), FVector(0.54, 0.44, 0.025), FRotator(-5.0, 0.0, 0.0));
	HatCrownProxy = Part(TEXT("HatCrownProxy"), TorsoPivot, SphereMesh.Object,
		FVector(0.0, 0.0, 91.0), FVector(0.29, 0.25, 0.18));
	HatBandProxy = Part(TEXT("HatBandProxy"), TorsoPivot, CylinderMesh.Object,
		FVector(0.0, 0.0, 87.0), FVector(0.28, 0.24, 0.025));

	RidingArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RidingArmPivot"));
	RidingArmPivot->SetupAttachment(TorsoPivot);
	RidingArmPivot->SetRelativeLocation(FVector(2.0, 23.0, 51.0));
	RidingArmProxy = Part(TEXT("RidingArmProxy"), RidingArmPivot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
	RidingForearmProxy = Part(TEXT("RidingForearmProxy"), RidingArmPivot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
	RidingHandProxy = Part(TEXT("RidingHandProxy"), RidingArmPivot, SphereMesh.Object, FVector::ZeroVector, FVector(0.12, 0.09, 0.11));

	FreeArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("FreeArmPivot"));
	FreeArmPivot->SetupAttachment(TorsoPivot);
	FreeArmPivot->SetRelativeLocation(FVector(0.0, -23.0, 51.0));
	FreeArmProxy = Part(TEXT("FreeArmProxy"), FreeArmPivot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
	FreeForearmProxy = Part(TEXT("FreeForearmProxy"), FreeArmPivot, CylinderMesh.Object, FVector::ZeroVector, FVector::OneVector);
	FreeHandProxy = Part(TEXT("FreeHandProxy"), FreeArmPivot, SphereMesh.Object, FVector::ZeroVector, FVector(0.10, 0.08, 0.13));

	ChaseArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("ChaseArm"));
	ChaseArm->SetupAttachment(Root);
	ChaseArm->SetRelativeLocation(FVector(0.0, 0.0, 40.0));
	ChaseArm->SetRelativeRotation(FRotator(-14.0, 0.0, 0.0));
	ChaseArm->TargetArmLength = 650.0f;
	ChaseArm->bUsePawnControlRotation = false;
	ChaseArm->bInheritPitch = false;
	ChaseArm->bInheritRoll = false;
	ChaseArm->bInheritYaw = true;
	ChaseArm->bDoCollisionTest = false;
	ChaseArm->bEnableCameraLag = true;
	ChaseArm->CameraLagSpeed = 6.0f;
	ChaseArm->bEnableCameraRotationLag = true;
	ChaseArm->CameraRotationLagSpeed = 2.5f;

	ChaseCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCamera"));
	ChaseCamera->SetupAttachment(ChaseArm, USpringArmComponent::SocketName);
	ChaseCamera->SetFieldOfView(80.0f);
}

void AR8RiderCharacter::BeginPlay()
{
	Super::BeginPlay();

	using R8::Presentation::SetProxyScalar;
	using R8::Presentation::TintProxy;
	TintProxy(TorsoProxy, ShirtColor);        SetProxyScalar(TorsoProxy, TEXT("Roughness"), 0.86f);
	TintProxy(RidingArmProxy, ShirtColor * 0.9f); SetProxyScalar(RidingArmProxy, TEXT("Roughness"), 0.86f);
	TintProxy(FreeArmProxy, ShirtColor * 0.95f);  SetProxyScalar(FreeArmProxy, TEXT("Roughness"), 0.86f);
	TintProxy(HeadProxy, FLinearColor(0.72f, 0.56f, 0.42f)); SetProxyScalar(HeadProxy, TEXT("Roughness"), 0.68f);
	TintProxy(HatBrimProxy, HatColor);        SetProxyScalar(HatBrimProxy, TEXT("Roughness"), 0.92f);
	TintProxy(HatCrownProxy, HatColor);       SetProxyScalar(HatCrownProxy, TEXT("Roughness"), 0.92f);
	TintProxy(PelvisProxy, ChapsColor);       SetProxyScalar(PelvisProxy, TEXT("Roughness"), 0.52f);
	TintProxy(LeftLegProxy, ChapsColor);      SetProxyScalar(LeftLegProxy, TEXT("Roughness"), 0.52f);
	TintProxy(RightLegProxy, ChapsColor);     SetProxyScalar(RightLegProxy, TEXT("Roughness"), 0.52f);
	TintProxy(VestProxy, FLinearColor(0.045f, 0.060f, 0.075f));
	SetProxyScalar(VestProxy, TEXT("Roughness"), 0.70f);
	TintProxy(BeltProxy, FLinearColor(0.085f, 0.045f, 0.020f));
	TintProxy(BuckleProxy, FLinearColor(0.70f, 0.55f, 0.30f));
	SetProxyScalar(BuckleProxy, TEXT("Metallic"), 0.75f);
	SetProxyScalar(BuckleProxy, TEXT("Roughness"), 0.38f);
	TintProxy(NeckProxy, FLinearColor(0.72f, 0.56f, 0.42f));
	TintProxy(HatBandProxy, FLinearColor(0.08f, 0.045f, 0.025f));
	TintProxy(RidingForearmProxy, ShirtColor * 0.95f);
	TintProxy(FreeForearmProxy, ShirtColor);
	TintProxy(RidingHandProxy, FLinearColor(0.28f, 0.16f, 0.07f));
	TintProxy(FreeHandProxy, FLinearColor(0.72f, 0.56f, 0.42f));
	for (UStaticMeshComponent* Detail : ChapDetailProxies)
	{
		TintProxy(Detail, ChapsColor);
		SetProxyScalar(Detail, TEXT("Roughness"), 0.78f);
	}
	for (UStaticMeshComponent* Boot : BootProxies)
	{
		TintProxy(Boot, FLinearColor(0.11f, 0.055f, 0.025f));
		SetProxyScalar(Boot, TEXT("Roughness"), 0.58f);
	}
	ApplySimulatedPosture(0.0f, 0.0f);
	RefreshCameraRig();
}

void AR8RiderCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (CameraMode == ER8CameraMode::OrbitReplay && ChaseArm)
	{
		OrbitAngleDeg = FMath::Fmod(OrbitAngleDeg + 22.0f * DeltaSeconds, 360.0f);
		ChaseArm->SetRelativeRotation(FRotator(-22.0f, OrbitAngleDeg, 0.0f));
	}

	if (bDismounting && DismountRoot)
	{
		DismountElapsedSeconds += DeltaSeconds;
		DismountVelocityLocalCmps.Z -= 980.0f * DeltaSeconds;
		DismountOffsetLocalCm += DismountVelocityLocalCmps * DeltaSeconds;

		// Stop sinking at approximate arena dirt level (~180 cm below saddle).
		if (DismountOffsetLocalCm.Z <= -175.0f)
		{
			DismountOffsetLocalCm.Z = -175.0f;
			DismountVelocityLocalCmps *= 0.25f;
			DismountVelocityLocalCmps.Z = 0.0f;
		}
		else
		{
			DismountTumbleDeg.Pitch += DismountVelocityLocalCmps.X * 0.18f * DeltaSeconds;
			DismountTumbleDeg.Roll += DismountVelocityLocalCmps.Y * 0.22f * DeltaSeconds;
		}

		DismountRoot->SetRelativeLocationAndRotation(DismountOffsetLocalCm, DismountTumbleDeg);
	}
}

void AR8RiderCharacter::SnapBackToSaddle()
{
	bDismounting = false;
	DismountElapsedSeconds = 0.0f;
	DismountVelocityLocalCmps = FVector::ZeroVector;
	DismountOffsetLocalCm = FVector::ZeroVector;
	DismountTumbleDeg = FRotator::ZeroRotator;
	if (DismountRoot)
	{
		DismountRoot->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
}

void AR8RiderCharacter::TriggerBuckOffDismount(R8::Core::RideFallDirection Direction)
{
	using R8::Core::RideFallDirection;
	bDismounting = true;
	DismountElapsedSeconds = 0.0f;
	DismountOffsetLocalCm = FVector::ZeroVector;
	DismountTumbleDeg = FRotator::ZeroRotator;

	// UE axes on rider: +X forward (over bull's head), +Y right, +Z up.
	switch (Direction)
	{
	case RideFallDirection::Forward:
		DismountVelocityLocalCmps = FVector(340.0f, 40.0f, 160.0f);
		break;
	case RideFallDirection::Back:
		DismountVelocityLocalCmps = FVector(-310.0f, -35.0f, 150.0f);
		break;
	case RideFallDirection::Left:
		DismountVelocityLocalCmps = FVector(40.0f, -320.0f, 140.0f);
		break;
	case RideFallDirection::Right:
	default:
		DismountVelocityLocalCmps = FVector(40.0f, 320.0f, 140.0f);
		break;
	}
}

void AR8RiderCharacter::MountOnBull(AR8BullActor* Bull)
{
	SnapBackToSaddle();
	if (!Bull || !Bull->GetSaddleAnchor() || GetAttachParentActor() == Bull)
	{
		return;
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
		Movement->SetComponentTickEnabled(false);
	}
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	AttachToComponent(Bull->GetSaddleAnchor(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	UE_LOG(LogRANK8, Log, TEXT("RANK8: Rider %s mounted on %s."), *GetName(), *Bull->GetName());
}

void AR8RiderCharacter::ApplySimulatedPosture(
	float PelvisLeanRad,
	float TorsoTwistRad,
	float PelvisPitchRad,
	float FreeArmElevationRad,
	float LegSqueeze,
	bool bHandAttached)
{
	CurrentPelvisLeanRad = PelvisLeanRad;
	CurrentTorsoTwistRad = TorsoTwistRad;
	CurrentPelvisPitchRad = PelvisPitchRad;

	const FRotator Posture(
		-FMath::RadiansToDegrees(PelvisPitchRad),
		-FMath::RadiansToDegrees(TorsoTwistRad),
		FMath::RadiansToDegrees(PelvisLeanRad));

	if (TorsoPivot)
	{
		TorsoPivot->SetRelativeRotation(Posture);
	}
	if (USkeletalMeshComponent* RiderMesh = GetMesh())
	{
		RiderMesh->SetRelativeRotation(Posture);
	}

	using R8::Presentation::PoseProxySegment;
	// Both arm segments meet at the elbow. The free hand follows the actual sim poise.
	if (FreeArmPivot)
	{
		const double Elevation = FMath::Clamp(static_cast<double>(FreeArmElevationRad), -0.35, 1.45);
		const FVector Elbow(-5.0, -31.0 * FMath::Cos(Elevation), 31.0 * FMath::Sin(Elevation));
		const FVector Hand = Elbow + FVector(-6.0, -30.0 * FMath::Cos(Elevation + 0.35), 30.0 * FMath::Sin(Elevation + 0.35));
		FreeArmPivot->SetRelativeRotation(FRotator(0.0, FMath::RadiansToDegrees(TorsoTwistRad) * 0.25f, 0.0));
		PoseProxySegment(FreeArmProxy, FVector::ZeroVector, Elbow, 11.5f);
		PoseProxySegment(FreeForearmProxy, Elbow, Hand, 9.0f);
		FreeHandProxy->SetRelativeLocation(Hand);
	}

	if (RidingArmPivot && DismountRoot)
	{
		// Render-only two-bone reach. Clamp to arm length: this never pulls the torso or applies a force.
		RidingArmPivot->SetRelativeRotation(FRotator::ZeroRotator);
		const FVector RopeWorld = DismountRoot->GetComponentTransform().TransformPosition(FVector(10.0, 0.0, 6.0));
		const FVector Target = bHandAttached && !bDismounting
			? RidingArmPivot->GetComponentTransform().InverseTransformPosition(RopeWorld)
			: FVector(24.0, 26.0, 9.0);
		constexpr double UpperLength = 32.0;
		constexpr double LowerLength = 35.0;
		const double Distance = FMath::Clamp(Target.Size(), 3.1, UpperLength + LowerLength - 0.1);
		const FVector Direction = Target.GetSafeNormal();
		FVector BendAxis = (FVector::RightVector - Direction * FVector::DotProduct(FVector::RightVector, Direction)).GetSafeNormal();
		if (BendAxis.IsNearlyZero()) { BendAxis = FVector::ForwardVector; }
		const double Along = (UpperLength * UpperLength - LowerLength * LowerLength + Distance * Distance) / (2.0 * Distance);
		const double Bend = FMath::Sqrt(FMath::Max(0.0, UpperLength * UpperLength - Along * Along));
		const FVector Elbow = Direction * Along + BendAxis * Bend;
		const FVector Hand = Direction * Distance;
		PoseProxySegment(RidingArmProxy, FVector::ZeroVector, Elbow, 11.5f);
		PoseProxySegment(RidingForearmProxy, Elbow, Hand, 9.0f);
		RidingHandProxy->SetRelativeLocation(Hand);
	}

	const float SqueezeClampCm = 5.0f * FMath::Clamp(LegSqueeze, 0.0f, 1.0f);
	for (int32 Side = 0; Side < ChapPivots.Num(); ++Side)
	{
		const double Sign = Side == 0 ? -1.0 : 1.0;
		ChapPivots[Side]->SetRelativeLocation(FVector(0.0, -Sign * SqueezeClampCm, 0.0));
		const float FollowPitch = FMath::Clamp(FMath::RadiansToDegrees(PelvisPitchRad) * 0.12f, -5.0f, 5.0f);
		ChapPivots[Side]->SetRelativeRotation(FRotator(-FollowPitch, 0.0, 0.0));
	}
}

ER8CameraMode AR8RiderCharacter::CycleCameraMode()
{
	switch (CameraMode)
	{
	case ER8CameraMode::Chase:       SetCameraMode(ER8CameraMode::Broadcast); break;
	case ER8CameraMode::Broadcast:   SetCameraMode(ER8CameraMode::RiderPOV); break;
	case ER8CameraMode::RiderPOV:    SetCameraMode(ER8CameraMode::OrbitReplay); break;
	case ER8CameraMode::OrbitReplay: SetCameraMode(ER8CameraMode::Chase); break;
	}
	return CameraMode;
}

void AR8RiderCharacter::SetCameraMode(ER8CameraMode NewMode)
{
	CameraMode = NewMode;
	RefreshCameraRig();
}

FString AR8RiderCharacter::GetCameraModeLabel() const
{
	switch (CameraMode)
	{
	case ER8CameraMode::Chase:       return TEXT("Chase");
	case ER8CameraMode::Broadcast:   return TEXT("Broadcast");
	case ER8CameraMode::RiderPOV:    return TEXT("Rider POV");
	case ER8CameraMode::OrbitReplay: return TEXT("Orbit");
	}
	return TEXT("Chase");
}

void AR8RiderCharacter::RefreshCameraRig()
{
	if (!ChaseArm || !ChaseCamera)
	{
		return;
	}

	// Keep our head and hat out of the first-person near plane, restoring them in every other camera.
	const bool bShowHead = CameraMode != ER8CameraMode::RiderPOV;
	// Shift the camera right in its own frame so the ride sits left of the Event Night board.
	const bool bHudFraming = CameraMode == ER8CameraMode::Chase || CameraMode == ER8CameraMode::Broadcast;
	ChaseArm->SocketOffset = bHudFraming ? FVector(0.0, 120.0, 0.0) : FVector::ZeroVector;
	ChaseArm->bEnableCameraRotationLag = bShowHead;
	ChaseArm->CameraRotationLagSpeed = 2.6f;
	HeadProxy->SetVisibility(bShowHead);
	HatBrimProxy->SetVisibility(bShowHead);
	HatCrownProxy->SetVisibility(bShowHead);
	HatBandProxy->SetVisibility(bShowHead);
	NeckProxy->SetVisibility(bShowHead);

	switch (CameraMode)
	{
	case ER8CameraMode::Chase:
		ChaseArm->SetRelativeLocation(FVector(0.0f, 0.0f, 42.0f));
		ChaseArm->SetRelativeRotation(FRotator(-14.0f, 0.0f, 0.0f));
		ChaseArm->TargetArmLength = 640.0f;
		ChaseArm->bInheritYaw = true;
		ChaseArm->bInheritPitch = false;
		ChaseArm->bInheritRoll = false;
		ChaseArm->bEnableCameraLag = true;
		ChaseArm->CameraLagSpeed = 6.0f;
		ChaseArm->bEnableCameraRotationLag = true;
		ChaseArm->CameraRotationLagSpeed = 2.6f;
		ChaseCamera->SetFieldOfView(80.0f);
		break;

	case ER8CameraMode::Broadcast:
		// Televised arena sideline boom angle: fixed world heading, tighter telephoto FOV.
		ChaseArm->SetRelativeLocation(FVector(80.0f, 0.0f, 85.0f));
		ChaseArm->SetRelativeRotation(FRotator(-16.0f, -62.0f, 0.0f));
		ChaseArm->TargetArmLength = 980.0f;
		ChaseArm->bInheritYaw = false;
		ChaseArm->bInheritPitch = false;
		ChaseArm->bInheritRoll = false;
		ChaseArm->bEnableCameraLag = true;
		ChaseArm->CameraLagSpeed = 3.8f;
		ChaseCamera->SetFieldOfView(58.0f);
		break;

	case ER8CameraMode::RiderPOV:
		// First-person over-the-horns perspective with comfort roll horizon damping.
		ChaseArm->SetRelativeLocation(FVector(16.0f, 0.0f, 102.0f));
		ChaseArm->SetRelativeRotation(FRotator(-12.0f, 0.0f, 0.0f));
		ChaseArm->TargetArmLength = 0.0f;
		ChaseArm->bInheritYaw = true;
		ChaseArm->bInheritPitch = true;
		ChaseArm->bInheritRoll = false;
		ChaseArm->bEnableCameraLag = false;
		ChaseCamera->SetFieldOfView(92.0f);
		break;

	case ER8CameraMode::OrbitReplay:
		ChaseArm->SetRelativeLocation(FVector(0.0f, 0.0f, 55.0f));
		ChaseArm->SetRelativeRotation(FRotator(-22.0f, OrbitAngleDeg, 0.0f));
		ChaseArm->TargetArmLength = 760.0f;
		ChaseArm->bInheritYaw = false;
		ChaseArm->bInheritPitch = false;
		ChaseArm->bInheritRoll = false;
		ChaseArm->bEnableCameraLag = true;
		ChaseArm->CameraLagSpeed = 8.0f;
		ChaseCamera->SetFieldOfView(72.0f);
		break;
	}
}
