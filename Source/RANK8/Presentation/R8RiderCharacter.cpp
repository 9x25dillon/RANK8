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

	PelvisProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PelvisProxy"));
	PelvisProxy->SetupAttachment(DismountRoot);
	SetupProxy(PelvisProxy, CubeMesh.Object, FVector(0.0, 0.0, 8.0), FVector(0.28, 0.38, 0.18));

	LeftLegProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftLegProxy"));
	LeftLegProxy->SetupAttachment(DismountRoot);
	SetupProxy(LeftLegProxy, CubeMesh.Object, FVector(5.0, -47.0, -30.0), FVector(0.16, 0.14, 0.75), FRotator(0.0, 0.0, 12.0));

	RightLegProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightLegProxy"));
	RightLegProxy->SetupAttachment(DismountRoot);
	SetupProxy(RightLegProxy, CubeMesh.Object, FVector(5.0, 47.0, -30.0), FVector(0.16, 0.14, 0.75), FRotator(0.0, 0.0, -12.0));

	TorsoPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TorsoPivot"));
	TorsoPivot->SetupAttachment(DismountRoot);
	TorsoPivot->SetRelativeLocation(FVector(0.0, 0.0, 15.0));

	TorsoProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoProxy"));
	TorsoProxy->SetupAttachment(TorsoPivot);
	SetupProxy(TorsoProxy, CubeMesh.Object, FVector(0.0, 0.0, 30.0), FVector(0.24, 0.42, 0.58));

	HeadProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadProxy"));
	HeadProxy->SetupAttachment(TorsoPivot);
	SetupProxy(HeadProxy, SphereMesh.Object, FVector(0.0, 0.0, 72.0), FVector(0.23, 0.23, 0.25));

	// Cowboy hat for clear rider head orientation at any camera distance.
	HatBrimProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HatBrimProxy"));
	HatBrimProxy->SetupAttachment(TorsoPivot);
	SetupProxy(HatBrimProxy, CylinderMesh.Object, FVector(1.0, 0.0, 82.0), FVector(0.42, 0.38, 0.03));

	HatCrownProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HatCrownProxy"));
	HatCrownProxy->SetupAttachment(TorsoPivot);
	SetupProxy(HatCrownProxy, CylinderMesh.Object, FVector(0.0, 0.0, 89.0), FVector(0.24, 0.22, 0.13));

	// Right riding arm reaching forward/down to the bull rope.
	RidingArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RidingArmPivot"));
	RidingArmPivot->SetupAttachment(TorsoPivot);
	RidingArmPivot->SetRelativeLocation(FVector(4.0, 23.0, 52.0));

	RidingArmProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RidingArmProxy"));
	RidingArmProxy->SetupAttachment(RidingArmPivot);
	SetupProxy(RidingArmProxy, CylinderMesh.Object, FVector(16.0, -12.0, -24.0), FVector(0.11, 0.11, 0.56), FRotator(-34.0, -20.0, 18.0));

	// Left free arm raised overhead for inertial counterbalance (R8-018, R8-020).
	FreeArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("FreeArmPivot"));
	FreeArmPivot->SetupAttachment(TorsoPivot);
	FreeArmPivot->SetRelativeLocation(FVector(0.0, -24.0, 54.0));

	FreeArmProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FreeArmProxy"));
	FreeArmProxy->SetupAttachment(FreeArmPivot);
	SetupProxy(FreeArmProxy, CylinderMesh.Object, FVector(-4.0, -24.0, 22.0), FVector(0.11, 0.11, 0.62), FRotator(0.0, 0.0, -48.0));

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

	// Free arm sweeps from waist/slap (-20 deg) up to high counterbalance (+75 deg).
	if (FreeArmPivot)
	{
		const float ArmRollDeg = -FMath::RadiansToDegrees(FreeArmElevationRad - 0.65f) * 1.15f;
		const float ArmYawDeg = FMath::RadiansToDegrees(TorsoTwistRad) * 0.45f;
		FreeArmPivot->SetRelativeRotation(FRotator(0.0f, ArmYawDeg, ArmRollDeg));
	}

	// Riding arm releases visibly when hand comes off the bull rope.
	if (RidingArmPivot)
	{
		RidingArmPivot->SetRelativeRotation(bHandAttached ? FRotator::ZeroRotator : FRotator(38.0f, 24.0f, -45.0f));
	}

	// Leg squeeze clamps boots tighter against the bull's ribs.
	const float SqueezeClampCm = 5.0f * FMath::Clamp(LegSqueeze, 0.0f, 1.0f);
	if (LeftLegProxy)
	{
		LeftLegProxy->SetRelativeLocation(FVector(5.0f, -47.0f + SqueezeClampCm, -30.0f));
	}
	if (RightLegProxy)
	{
		RightLegProxy->SetRelativeLocation(FVector(5.0f, 47.0f - SqueezeClampCm, -30.0f));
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
