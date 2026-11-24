// RANK//8 — Rider presentation character (driven by simulation state)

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

	PrimaryActorTick.bCanEverTick = false;

	// The bull sets the rider's heading, not the controller.
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	InputSampler = CreateDefaultSubobject<UR8InputSampler>(TEXT("InputSampler"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(kCubePath);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(kSpherePath);

	USceneComponent* Root = GetRootComponent(); // capsule centre = seat point once mounted

	PelvisProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PelvisProxy"));
	PelvisProxy->SetupAttachment(Root);
	SetupProxy(PelvisProxy, CubeMesh.Object, FVector(0.0, 0.0, 8.0), FVector(0.28, 0.38, 0.18));

	// Legs hang either side of the bull's 0.8 m wide body.
	LeftLegProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftLegProxy"));
	LeftLegProxy->SetupAttachment(Root);
	SetupProxy(LeftLegProxy, CubeMesh.Object, FVector(5.0, -47.0, -30.0), FVector(0.16, 0.14, 0.75), FRotator(0.0, 0.0, 12.0));

	RightLegProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightLegProxy"));
	RightLegProxy->SetupAttachment(Root);
	SetupProxy(RightLegProxy, CubeMesh.Object, FVector(5.0, 47.0, -30.0), FVector(0.16, 0.14, 0.75), FRotator(0.0, 0.0, -12.0));

	TorsoPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TorsoPivot"));
	TorsoPivot->SetupAttachment(Root);
	TorsoPivot->SetRelativeLocation(FVector(0.0, 0.0, 15.0));

	TorsoProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoProxy"));
	TorsoProxy->SetupAttachment(TorsoPivot);
	SetupProxy(TorsoProxy, CubeMesh.Object, FVector(0.0, 0.0, 30.0), FVector(0.24, 0.40, 0.60));

	HeadProxy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadProxy"));
	HeadProxy->SetupAttachment(TorsoPivot);
	SetupProxy(HeadProxy, SphereMesh.Object, FVector(0.0, 0.0, 74.0), FVector(0.24, 0.24, 0.26));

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

	using R8::Presentation::TintProxy;
	TintProxy(TorsoProxy, ShirtColor);
	TintProxy(HeadProxy, FLinearColor(0.72f, 0.56f, 0.42f));
	TintProxy(PelvisProxy, JeansColor);
	TintProxy(LeftLegProxy, JeansColor);
	TintProxy(RightLegProxy, JeansColor);
}

void AR8RiderCharacter::MountOnBull(AR8BullActor* Bull)
{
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

void AR8RiderCharacter::ApplySimulatedPosture(float PelvisLeanRad, float TorsoTwistRad, float PelvisPitchRad)
{
	CurrentPelvisLeanRad = PelvisLeanRad;
	CurrentTorsoTwistRad = TorsoTwistRad;
	CurrentPelvisPitchRad = PelvisPitchRad;

	// SI is right-handed (+Y left, +Z up); Unreal is +Y right. SI +lean tips the
	// torso right, which is +Roll in Unreal. SI +twist is counter-clockwise seen
	// from above, which is -Yaw in Unreal. SI +pitch tips the torso forward,
	// which is -Pitch in Unreal (+Pitch raises the nose, tipping the top back).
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
}
