// RANK//8 — Arena venue, bucking chute gate, lighting, and hoof-dust director

#include "Modes/R8ArenaDirector.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/R8CoordinateAdapters.h"
#include "Presentation/R8ProxyShapes.h"
#include "Presentation/R8RodeoAudioComponent.h"
#include "RANK8.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"

AR8ArenaDirector::AR8ArenaDirector()
{
	using namespace R8::Presentation;

	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("ArenaRoot"));
	SetRootComponent(Root);

	RodeoAudio = CreateDefaultSubobject<UR8RodeoAudioComponent>(TEXT("RodeoAudio"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(kCubePath);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(kSpherePath);

	// 34 m dirt floor; top face sits at sim z = 0.
	DirtFloor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DirtFloor"));
	DirtFloor->SetupAttachment(Root);
	SetupProxy(DirtFloor, CubeMesh.Object, FVector(0.0, 0.0, -5.0), FVector(34.0, 34.0, 0.1));

	// Steel bucking chute stalls framing the starting origin (-X rear, +/-Y sides).
	auto AddChutePart = [&](const TCHAR* Name, const FVector& LocCm, const FVector& SizeM) {
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Root);
		SetupProxy(Part, CubeMesh.Object, LocCm, SizeM);
		ChuteStructureProxies.Add(Part);
	};
	AddChutePart(TEXT("ChuteLeftWall"),  FVector(-60.0, -95.0, 95.0), FVector(3.4, 0.10, 1.9));
	AddChutePart(TEXT("ChuteRightWall"), FVector(-60.0,  95.0, 95.0), FVector(3.4, 0.10, 1.9));
	AddChutePart(TEXT("ChuteRearGate"),  FVector(-225.0,  0.0, 95.0), FVector(0.10, 1.80, 1.9));
	AddChutePart(TEXT("JudgePlatform"),  FVector(-280.0, -240.0, 110.0), FVector(2.2, 1.8, 2.2));

	// Swinging front delivery gate hinged on the left post (+X end of chute).
	ChuteGatePivot = CreateDefaultSubobject<USceneComponent>(TEXT("ChuteGatePivot"));
	ChuteGatePivot->SetupAttachment(Root);
	ChuteGatePivot->SetRelativeLocation(FVector(110.0, -92.0, 95.0));

	ChuteGatePanel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChuteGatePanel"));
	ChuteGatePanel->SetupAttachment(ChuteGatePivot);
	SetupProxy(ChuteGatePanel, CubeMesh.Object, FVector(0.0, 92.0, 0.0), FVector(0.08, 1.82, 1.75));

	// 12-segment octagonal/dodecagonal steel arena perimeter fence (radius 13.5 m, open behind chute).
	constexpr int32 kSegments = 12;
	constexpr double kRadiusCm = 1350.0;
	for (int32 i = 0; i < kSegments; ++i)
	{
		const double AngleRad = (static_cast<double>(i) / kSegments) * 2.0 * PI;
		const FVector Pos(FMath::Cos(AngleRad) * kRadiusCm, FMath::Sin(AngleRad) * kRadiusCm, 90.0);
		const FRotator Rot(0.0, FMath::RadiansToDegrees(AngleRad) + 90.0, 0.0);

		UStaticMeshComponent* Rail = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("ArenaRail%d"), i));
		Rail->SetupAttachment(Root);
		SetupProxy(Rail, CubeMesh.Object, Pos, FVector(7.1, 0.12, 1.80), Rot);
		FenceRailProxies.Add(Rail);
	}

	// Overhead scoreboard / status header across the far arena wall.
	ScoreboardBanner = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScoreboardBanner"));
	ScoreboardBanner->SetupAttachment(Root);
	SetupProxy(ScoreboardBanner, CubeMesh.Object, FVector(1340.0, 0.0, 360.0), FVector(0.25, 6.8, 1.6));

	// Dramatic overhead arena spotlight + horn status cue light.
	ArenaKeyLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("ArenaKeyLight"));
	ArenaKeyLight->SetupAttachment(Root);
	ArenaKeyLight->SetRelativeLocation(FVector(120.0, -180.0, 1150.0));
	ArenaKeyLight->SetRelativeRotation(FRotator(-78.0, 35.0, 0.0));
	ArenaKeyLight->SetIntensity(65000.0f);
	ArenaKeyLight->SetAttenuationRadius(3200.0f);
	ArenaKeyLight->SetOuterConeAngle(52.0f);
	ArenaKeyLight->SetLightColor(FLinearColor(1.0f, 0.94f, 0.86f));

	ChuteStatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ChuteStatusLight"));
	ChuteStatusLight->SetupAttachment(Root);
	ChuteStatusLight->SetRelativeLocation(FVector(150.0, 0.0, 380.0));
	ChuteStatusLight->SetIntensity(12000.0f);
	ChuteStatusLight->SetAttenuationRadius(1800.0f);
	ChuteStatusLight->SetLightColor(FLinearColor(0.95f, 0.75f, 0.35f));

	// Pre-allocated pool of 16 hoof-dust puff proxies (zero runtime spawns).
	constexpr int32 kDustPoolSize = 16;
	DustStates.SetNum(kDustPoolSize);
	for (int32 i = 0; i < kDustPoolSize; ++i)
	{
		UStaticMeshComponent* Puff = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("DustPuff%d"), i));
		Puff->SetupAttachment(Root);
		SetupProxy(Puff, SphereMesh.Object, FVector(0.0, 0.0, -500.0), FVector(0.01));
		Puff->SetVisibility(false);
		DustPuffPool.Add(Puff);
	}
}

void AR8ArenaDirector::BeginPlay()
{
	Super::BeginPlay();
	using R8::Presentation::TintProxy;

	TintProxy(DirtFloor, DirtColor);
	if (UMaterialInstanceDynamic* GateMid = TintProxy(ChuteGatePanel, FLinearColor(0.75f, 0.55f, 0.14f)))
	{
		GateMid->SetScalarParameterValue(TEXT("Roughness"), 0.42f);
		GateMid->SetScalarParameterValue(TEXT("Metallic"), 0.55f);
	}
	for (UStaticMeshComponent* Part : ChuteStructureProxies)
	{
		if (UMaterialInstanceDynamic* Mid = TintProxy(Part, SteelColor))
		{
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.65f);
			Mid->SetScalarParameterValue(TEXT("Metallic"), 0.60f);
		}
	}
	for (UStaticMeshComponent* Rail : FenceRailProxies)
	{
		if (UMaterialInstanceDynamic* Mid = TintProxy(Rail, SteelColor * 0.78f))
		{
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.62f);
			Mid->SetScalarParameterValue(TEXT("Metallic"), 0.60f);
		}
	}
	TintProxy(ScoreboardBanner, FLinearColor(0.08f, 0.10f, 0.14f));
	for (UStaticMeshComponent* Puff : DustPuffPool)
	{
		if (UMaterialInstanceDynamic* DustMid = R8::Presentation::ApplyMaster(Puff, R8::Presentation::kDustMaterialPath))
		{
			DustMid->SetVectorParameterValue(TEXT("Color"), DirtColor * 1.45f);
			DustMid->SetScalarParameterValue(TEXT("Opacity"), 0.40f);
		}
		else
		{
			TintProxy(Puff, DirtColor * 1.45f);
		}
	}
}

void AR8ArenaDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	DustCooldownSeconds = FMath::Max(0.0f, DustCooldownSeconds - DeltaSeconds);

	if (ChuteGatePivot && !FMath::IsNearlyEqual(CurrentGateAngleDeg, TargetGateAngleDeg, 0.1f))
	{
		CurrentGateAngleDeg = FMath::FInterpTo(CurrentGateAngleDeg, TargetGateAngleDeg, DeltaSeconds, 9.5f);
		ChuteGatePivot->SetRelativeRotation(FRotator(0.0f, CurrentGateAngleDeg, 0.0f));
	}

	for (int32 i = 0; i < DustPuffPool.Num(); ++i)
	{
		FDustPuffState& State = DustStates[i];
		UStaticMeshComponent* Puff = DustPuffPool[i];
		if (!Puff || State.AgeSeconds >= State.LifetimeSeconds)
		{
			continue;
		}
		State.AgeSeconds += DeltaSeconds;
		if (State.AgeSeconds >= State.LifetimeSeconds)
		{
			Puff->SetVisibility(false);
			continue;
		}
		const float Progress = State.AgeSeconds / State.LifetimeSeconds;
		const FVector NextLoc = Puff->GetRelativeLocation() + State.VelocityCmps * DeltaSeconds;
		const float Scale = FMath::Lerp(0.18f, 0.68f, Progress) * (1.0f - 0.55f * Progress * Progress);
		Puff->SetRelativeLocation(NextLoc);
		Puff->SetRelativeScale3D(FVector(Scale, Scale, Scale * 0.65f));
		R8::Presentation::SetProxyScalar(Puff, TEXT("Opacity"), 0.26f * (1.0f - Progress));
	}
}

void AR8ArenaDirector::ResetArena()
{
	TargetGateAngleDeg = 0.0f;
	if (ChuteStatusLight)
	{
		ChuteStatusLight->SetLightColor(FLinearColor(0.95f, 0.75f, 0.35f));
	}
	if (ScoreboardBanner)
	{
		R8::Presentation::TintProxy(ScoreboardBanner, FLinearColor(0.08f, 0.10f, 0.14f));
	}
}

void AR8ArenaDirector::TriggerChuteRelease()
{
	TargetGateAngleDeg = -108.0f; // Swings wide away from the bull's path
	if (ChuteStatusLight)
	{
		ChuteStatusLight->SetLightColor(FLinearColor(1.0f, 0.92f, 0.75f));
	}
	if (RodeoAudio)
	{
		RodeoAudio->PlayGateClank();
	}
	UE_LOG(LogRANK8, Log, TEXT("ArenaDirector: Chute gate swung open -> ActiveRide."));
}

void AR8ArenaDirector::TriggerQualificationHorn()
{
	if (ChuteStatusLight)
	{
		ChuteStatusLight->SetLightColor(FLinearColor(0.20f, 0.95f, 0.35f));
	}
	if (ScoreboardBanner)
	{
		R8::Presentation::TintProxy(ScoreboardBanner, FLinearColor(0.12f, 0.52f, 0.22f));
	}
	if (RodeoAudio)
	{
		RodeoAudio->PlayQualificationHorn();
	}
	UE_LOG(LogRANK8, Log, TEXT("ArenaDirector: Eight-second qualification horn triggered."));
}

void AR8ArenaDirector::TriggerBuckOffCue()
{
	if (ChuteStatusLight)
	{
		ChuteStatusLight->SetLightColor(FLinearColor(0.95f, 0.20f, 0.15f));
	}
	if (ScoreboardBanner)
	{
		R8::Presentation::TintProxy(ScoreboardBanner, FLinearColor(0.52f, 0.12f, 0.10f));
	}
	if (RodeoAudio)
	{
		RodeoAudio->PlayBuckOffThud();
	}
	UE_LOG(LogRANK8, Log, TEXT("ArenaDirector: Buck-off / ride-end cue triggered."));
}

void AR8ArenaDirector::SpawnDustPuff(const FVector& SimLocalCm, float Intensity)
{
	if (DustPuffPool.IsEmpty())
	{
		return;
	}
	// Effects tiers budget visible puffs; contact generation and simulation are untouched.
	const IConsoleVariable* EffectsQuality = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.EffectsQuality"));
	const int32 Tier = EffectsQuality ? FMath::Clamp(EffectsQuality->GetInt(), 0, 3) : 2;
	const int32 ActivePoolSize = FMath::Min(DustPuffPool.Num(), 4 + Tier * 4);
	const int32 Idx = NextDustIndex % ActivePoolSize;
	NextDustIndex = (Idx + 1) % ActivePoolSize;

	UStaticMeshComponent* Puff = DustPuffPool[Idx];
	if (!Puff)
	{
		return;
	}
	FDustPuffState& State = DustStates[Idx];
	State.AgeSeconds = 0.0f;
	State.LifetimeSeconds = FMath::Lerp(0.38f, 0.65f, Intensity);
	State.VelocityCmps = FVector(0.0f, 0.0f, FMath::Lerp(45.0f, 115.0f, Intensity));

	Puff->SetRelativeLocation(FVector(SimLocalCm.X, SimLocalCm.Y, 8.0f));
	Puff->SetRelativeScale3D(FVector(0.18f));
	Puff->SetVisibility(true);
}

void AR8ArenaDirector::EmitHoofDustFromContacts(const R8::Dynamics::DynamicsStepReport& StepReport)
{
	if (DustCooldownSeconds > 0.0f || !StepReport.bull_grounded)
	{
		return;
	}

	for (const R8::Dynamics::HoofContactState& Hoof : StepReport.hooves)
	{
		if (!Hoof.in_contact)
		{
			continue;
		}
		const bool bHardLanding = Hoof.normal_force_n >= 3400.0;
		const bool bHighSlip = Hoof.slip_speed_mps >= 1.15;
		if (bHardLanding || bHighSlip)
		{
			const R8::Core::UeVector UeHoof = R8::Core::ToUnreal(Hoof.world_position_m);
			const float Intensity = FMath::Clamp(
				static_cast<float>((Hoof.normal_force_n / 8000.0) + 0.35 * Hoof.slip_speed_mps),
				0.2f,
				1.0f);
			SpawnDustPuff(FVector(UeHoof.x, UeHoof.y, UeHoof.z), Intensity);
			if (RodeoAudio && bHardLanding)
			{
				RodeoAudio->PlayHoofImpact(Intensity, static_cast<float>(Hoof.slip_speed_mps));
			}
			DustCooldownSeconds = 0.055f;
			break;
		}
	}
}
