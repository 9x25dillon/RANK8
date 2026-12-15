// RANK//8 — Night-rodeo venue look (additive; see header)

#include "Presentation/R8NightRodeoRig.h"
#include "Presentation/R8ImpactCameraShake.h"
#include "Presentation/R8ProxyShapes.h"
#include "Modes/R8ArenaDirector.h"
#include "Modes/R8RideGameMode.h"
#include "Presentation/R8BullActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Components/VolumetricCloudComponent.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "RANK8.h"

using namespace R8::Presentation;

namespace
{
UStaticMesh* LoadShape(const TCHAR* Path)
{
	return LoadObject<UStaticMesh>(nullptr, Path);
}

UStaticMeshComponent* MakeProxy(AActor* Owner, USceneComponent* Parent, const TCHAR* Name,
	UStaticMesh* Mesh, const FVector& LocCm, const FVector& SizeM, const FRotator& Rot = FRotator::ZeroRotator)
{
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner, Name);
	Comp->SetupAttachment(Parent);
	Owner->AddInstanceComponent(Comp);
	SetupProxy(Comp, Mesh, LocCm, SizeM, Rot);
	Comp->RegisterComponent();
	return Comp;
}
} // namespace

AR8NightRodeoRig::AR8NightRodeoRig()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RigRoot")));
}

void AR8NightRodeoRig::BeginPlay()
{
	Super::BeginPlay();

	{
		TActorIterator<AR8ArenaDirector> It(GetWorld());
		if (It)
		{
			Arena = *It;
		}
	}
	{
		TActorIterator<AR8BullActor> It(GetWorld());
		if (It)
		{
			Bull = *It;
		}
	}

	// Optional launch-time graphics tier; uses UE scalability and never touches the ride clock.
	int32 RequestedQuality = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("R8Quality="), RequestedQuality))
	{
		if (RequestedQuality >= 0 && RequestedQuality <= 3 && GEngine)
		{
			if (UGameUserSettings* Settings = GEngine->GetGameUserSettings())
			{
				Settings->SetOverallScalabilityLevel(RequestedQuality);
				Settings->SetResolutionScaleValueEx(100.0f);
				Settings->ApplyNonResolutionSettings();
				UE_LOG(LogRANK8, Log, TEXT("RANK8: Graphics quality %d (0 Low, 1 Medium, 2 High, 3 Epic), full render resolution."), RequestedQuality);
			}
		}
		else
		{
			UE_LOG(LogRANK8, Warning, TEXT("RANK8: Ignoring R8Quality=%d; expected 0..3."), RequestedQuality);
		}
	}

	BuildVenue();
	BuildLightTowers();
	ConfigureNightSky();
	ConfigurePostProcess();
	UpgradeExistingMaterials();

	bAutoRide = FParse::Param(FCommandLine::Get(), TEXT("R8AutoRide"));
	bPhoto = FParse::Param(FCommandLine::Get(), TEXT("R8Photo"));

	UE_LOG(LogRANK8, Log, TEXT("RANK8: Night-rodeo rig active (arena=%s)."), Arena ? *Arena->GetName() : TEXT("none"));
}

void AR8NightRodeoRig::BuildVenue()
{
	USceneComponent* Root = GetRootComponent();
	UStaticMesh* Cube = LoadShape(kCubePath);
	UStaticMesh* Cylinder = LoadShape(kCylinderPath);
	UStaticMesh* Sphere = LoadShape(kSpherePath);
	UStaticMesh* Plane = LoadShape(kPlanePath);

	// Grandstands on three sides, outside the director's 13.5 m fence.
	struct FStandSide { FVector Dir; double LengthM; };
	const FStandSide Sides[] = {
		{FVector(0.0, 1.0, 0.0), 26.0}, {FVector(0.0, -1.0, 0.0), 26.0}, {FVector(1.0, 0.0, 0.0), 20.0}};
	FRandomStream Rng(88);
	for (const FStandSide& Side : Sides)
	{
		const bool bAlongX = FMath::Abs(Side.Dir.X) > 0.5;
		for (int32 Row = 0; Row < 5; ++Row)
		{
			const double OffsetCm = 1650.0 + Row * 120.0;
			const double TopCm = 60.0 * (Row + 1);
			const FVector Center = Side.Dir * OffsetCm + FVector(0.0, 0.0, TopCm * 0.5);
			const FVector Size = bAlongX
				? FVector(1.2, Side.LengthM, TopCm / 100.0)
				: FVector(Side.LengthM, 1.2, TopCm / 100.0);
			UStaticMeshComponent* Tier = MakeProxy(this, Root,
				*FString::Printf(TEXT("StandTier_%d_%d"), bAlongX ? 2 : (Side.Dir.Y > 0 ? 0 : 1), Row),
				Cube, Center, Size);
			if (UMaterialInstanceDynamic* Mid = TintProxy(Tier, FLinearColor(0.16f, 0.12f, 0.09f)))
			{
				Mid->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
			}
		}
	}

	// Crowd: two instanced meshes (bodies + heads), per-instance random colors.
	UInstancedStaticMeshComponent* Bodies = NewObject<UInstancedStaticMeshComponent>(this, TEXT("CrowdBodies"));
	Bodies->SetupAttachment(Root);
	AddInstanceComponent(Bodies);
	Bodies->SetStaticMesh(Cylinder);
	Bodies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bodies->SetCanEverAffectNavigation(false);
	Bodies->RegisterComponent();
	if (UMaterialInterface* CrowdMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_R8_Crowd.M_R8_Crowd")))
	{
		Bodies->SetMaterial(0, CrowdMat);
	}
	UInstancedStaticMeshComponent* Heads = NewObject<UInstancedStaticMeshComponent>(this, TEXT("CrowdHeads"));
	Heads->SetupAttachment(Root);
	AddInstanceComponent(Heads);
	Heads->SetStaticMesh(Sphere);
	Heads->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Heads->SetCanEverAffectNavigation(false);
	Heads->RegisterComponent();
	TintProxy(Heads, FLinearColor(0.45f, 0.34f, 0.26f));

	for (const FStandSide& Side : Sides)
	{
		const bool bAlongX = FMath::Abs(Side.Dir.X) > 0.5;
		const int32 Seats = FMath::FloorToInt(Side.LengthM * 100.0 / 85.0);
		for (int32 Row = 0; Row < 5; ++Row)
		{
			const double OffsetCm = 1650.0 + Row * 120.0;
			const double SeatZ = 60.0 * (Row + 1) + 35.0;
			for (int32 Seat = 0; Seat < Seats; ++Seat)
			{
				if (Rng.FRand() < 0.12f)
				{
					continue; // empty seats read as a real crowd
				}
				const double Along = (Seat - Seats * 0.5) * 85.0 + Rng.FRandRange(-8.0, 8.0);
				const FVector Base = bAlongX
					? FVector(OffsetCm, Along, SeatZ)
					: FVector(Along, Side.Dir.Y * OffsetCm, SeatZ);
				Bodies->AddInstance(FTransform(FRotator::ZeroRotator, Base, FVector(0.35, 0.35, 0.7)));
				Heads->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0.0, 0.0, 52.0), FVector(0.22)));
			}
		}
	}

	// Sponsor banners on the inner fence (skip the chute arc around -X).
	const double BannerAngles[] = {0.0, 40.0, 80.0, 120.0, 240.0, 280.0, 320.0};
	const FLinearColor BannerColors[] = {
		FLinearColor(0.55f, 0.12f, 0.10f), FLinearColor(0.12f, 0.22f, 0.50f), FLinearColor(0.65f, 0.50f, 0.12f)};
	for (int32 i = 0; i < UE_ARRAY_COUNT(BannerAngles); ++i)
	{
		const double Rad = FMath::DegreesToRadians(BannerAngles[i]);
		const FVector Normal(-FMath::Cos(Rad), -FMath::Sin(Rad), 0.0);
		const FVector Tangent(FMath::Sin(Rad), -FMath::Cos(Rad), 0.0);
		const FVector Pos(FMath::Cos(Rad) * 1310.0, FMath::Sin(Rad) * 1310.0, 105.0);
		const FRotator Rot = FRotationMatrix::MakeFromZX(Normal, Tangent).Rotator();
		UStaticMeshComponent* Banner = MakeProxy(this, Root, *FString::Printf(TEXT("Banner%d"), i),
			Plane, Pos, FVector(3.0, 1.0, 1.0), Rot);
		if (UMaterialInstanceDynamic* Mid = TintProxy(Banner, BannerColors[i % 3]))
		{
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.9f);
		}
	}

	// Ringside props: barrels and hay bales.
	const FVector BarrelSpots[] = {FVector(1050.0, 750.0, 45.0), FVector(1050.0, -750.0, 45.0), FVector(1180.0, 250.0, 45.0)};
	const FLinearColor BarrelColors[] = {FLinearColor(0.15f, 0.25f, 0.5f), FLinearColor(0.5f, 0.12f, 0.1f), FLinearColor(0.15f, 0.25f, 0.5f)};
	for (int32 i = 0; i < 3; ++i)
	{
		UStaticMeshComponent* Barrel = MakeProxy(this, Root, *FString::Printf(TEXT("Barrel%d"), i),
			Cylinder, BarrelSpots[i], FVector(0.6, 0.6, 0.9));
		if (UMaterialInstanceDynamic* Mid = TintProxy(Barrel, BarrelColors[i]))
		{
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.5f);
		}
	}
	const FVector HaySpots[] = {FVector(800.0, -900.0, 30.0), FVector(930.0, -820.0, 30.0)};
	for (int32 i = 0; i < 2; ++i)
	{
		UStaticMeshComponent* Hay = MakeProxy(this, Root, *FString::Printf(TEXT("HayBale%d"), i),
			Cube, HaySpots[i], FVector(1.2, 0.8, 0.6), FRotator(0.0, 25.0 * i, 0.0));
		if (UMaterialInstanceDynamic* Mid = TintProxy(Hay, FLinearColor(0.55f, 0.45f, 0.22f)))
		{
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.95f);
		}
	}
	// Scoreboard text on the director's banner face (banner at +X, faces -X).
	// Text front face is local -X (reads correctly from that side), so a board
	// at +X facing the arena centre needs no rotation.
	const FRotator TextRot = FRotator::ZeroRotator;
	ScoreboardTitle = NewObject<UTextRenderComponent>(this, TEXT("ScoreboardTitle"));
	ScoreboardTitle->SetupAttachment(Root);
	AddInstanceComponent(ScoreboardTitle);
	ScoreboardTitle->SetRelativeLocation(FVector(1320.0, 0.0, 390.0));
	ScoreboardTitle->SetRelativeRotation(TextRot);
	ScoreboardTitle->SetWorldSize(70.0f);
	ScoreboardTitle->SetHorizontalAlignment(EHTA_Center);
	ScoreboardTitle->SetTextRenderColor(FColor(255, 190, 80));
	ScoreboardTitle->SetText(FText::FromString(TEXT("RANK//8")));
	ScoreboardTitle->RegisterComponent();

	ScoreboardStatus = NewObject<UTextRenderComponent>(this, TEXT("ScoreboardStatus"));
	ScoreboardStatus->SetupAttachment(Root);
	AddInstanceComponent(ScoreboardStatus);
	ScoreboardStatus->SetRelativeLocation(FVector(1320.0, 0.0, 320.0));
	ScoreboardStatus->SetRelativeRotation(TextRot);
	ScoreboardStatus->SetWorldSize(48.0f);
	ScoreboardStatus->SetHorizontalAlignment(EHTA_Center);
	ScoreboardStatus->SetTextRenderColor(FColor(235, 235, 230));
	ScoreboardStatus->SetText(FText::FromString(TEXT("RIDE READY")));
	ScoreboardStatus->RegisterComponent();

	if (UMaterialInterface* TextMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_R8_ScoreboardText.M_R8_ScoreboardText")))
	{
		ScoreboardTitle->SetTextMaterial(TextMat);
		ScoreboardStatus->SetTextMaterial(TextMat);
	}

}

void AR8NightRodeoRig::BuildLightTowers()
{
	USceneComponent* Root = GetRootComponent();
	UStaticMesh* Cube = LoadShape(kCubePath);
	UStaticMesh* Cylinder = LoadShape(kCylinderPath);

	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		const double SX = (Corner & 1) ? -1.0 : 1.0;
		const double SY = (Corner & 2) ? -1.0 : 1.0;
		const FVector TowerBase(SX * 1600.0, SY * 1600.0, 0.0);

		UStaticMeshComponent* Pole = MakeProxy(this, Root, *FString::Printf(TEXT("TowerPole%d"), Corner),
			Cylinder, TowerBase + FVector(0.0, 0.0, 450.0), FVector(0.25, 0.25, 9.0));
		TintProxy(Pole, FLinearColor(0.2f, 0.2f, 0.22f));
		TowerMeshes.Add(Pole);
		UStaticMeshComponent* Bar = MakeProxy(this, Root, *FString::Printf(TEXT("TowerBar%d"), Corner),
			Cube, TowerBase + FVector(0.0, 0.0, 900.0), FVector(1.8, 0.3, 0.25));
		TintProxy(Bar, FLinearColor(0.2f, 0.2f, 0.22f));
		TowerMeshes.Add(Bar);

		for (int32 Lamp = 0; Lamp < 2; ++Lamp)
		{
			const bool bKey = Lamp == 0;
			const FVector LampPos = TowerBase + FVector(0.0, SY * (Lamp * 120.0 - 60.0), 880.0);
			const FVector Target = bKey ? FVector(SX * 500.0, SY * 400.0, 0.0) : FVector::ZeroVector;
			USpotLightComponent* Spot = NewObject<USpotLightComponent>(this,
				*FString::Printf(TEXT("TowerSpot%d_%d"), Corner, Lamp));
			Spot->SetupAttachment(Root);
			AddInstanceComponent(Spot);
			Spot->SetRelativeLocation(LampPos);
			Spot->SetRelativeRotation((Target - LampPos).Rotation());
			Spot->SetMobility(EComponentMobility::Movable);
			Spot->SetIntensityUnits(ELightUnits::Lumens);
			Spot->SetIntensity(bKey ? 320000.0f : 160000.0f);
			Spot->SetAttenuationRadius(5000.0f);
			Spot->SetOuterConeAngle(bKey ? 55.0f : 65.0f);
			Spot->SetInnerConeAngle(bKey ? 35.0f : 40.0f);
			Spot->SetLightColor(bKey ? FLinearColor(1.0f, 0.85f, 0.65f) : FLinearColor(0.75f, 0.82f, 1.0f));
			Spot->SetCastShadows(bKey);
			Spot->SetSourceRadius(12.0f);
			Spot->SetVolumetricScatteringIntensity(bKey ? 1.6f : 0.8f);
			Spot->RegisterComponent();
			TowerSpots.Add(Spot);

			// One shadowless wash on the scoreboard face so the text reads at night.
			if (Corner == 0 && Lamp == 0)
			{
				USpotLightComponent* BoardWash = NewObject<USpotLightComponent>(this, TEXT("ScoreboardWash"));
				BoardWash->SetupAttachment(Root);
				AddInstanceComponent(BoardWash);
				BoardWash->SetRelativeLocation(FVector(900.0, 0.0, 700.0));
				BoardWash->SetRelativeRotation((FVector(1330.0, 0.0, 360.0) - FVector(900.0, 0.0, 700.0)).Rotation());
				BoardWash->SetMobility(EComponentMobility::Movable);
				BoardWash->SetIntensityUnits(ELightUnits::Lumens);
				BoardWash->SetIntensity(30000.0f);
				BoardWash->SetAttenuationRadius(1500.0f);
				BoardWash->SetOuterConeAngle(35.0f);
				BoardWash->SetInnerConeAngle(20.0f);
				BoardWash->SetLightColor(FLinearColor(1.0f, 0.9f, 0.75f));
				BoardWash->SetCastShadows(false);
				BoardWash->SetVolumetricScatteringIntensity(0.3f);
				BoardWash->RegisterComponent();
			}

			// Visible lamp lens.
			UStaticMeshComponent* Lens = MakeProxy(this, Root,
				*FString::Printf(TEXT("TowerLens%d_%d"), Corner, Lamp),
				Cube, LampPos, FVector(0.35, 0.3, 0.2), (Target - LampPos).Rotation());
			if (UMaterialInstanceDynamic* Mid = ApplyMaster(Lens, TEXT("/Game/Materials/M_R8_Emissive.M_R8_Emissive")))
			{
				Mid->SetVectorParameterValue(TEXT("EmissiveColor"),
					bKey ? FLinearColor(1.0f, 0.85f, 0.6f) : FLinearColor(0.75f, 0.82f, 1.0f));
				Mid->SetScalarParameterValue(TEXT("Strength"), 6.0f);
			}
		}
	}
}

void AR8NightRodeoRig::ConfigureNightSky()
{
	UWorld* World = GetWorld();
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		It->SetActorRotation(FRotator(15.0, It->GetActorRotation().Yaw, 0.0)); // sun below horizon
		if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent()))
		{
			Sun->SetIntensity(0.02f);
			Sun->SetCastShadows(false);
		}
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (USkyLightComponent* Sky = It->GetLightComponent())
		{
			Sky->SetIntensity(0.3f);
		}
	}

	// Cool moon fill so stands, crowd and silhouettes stay readable at night.
	FActorSpawnParameters MoonParams;
	MoonParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADirectionalLight* Moon = World->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform::Identity, MoonParams))
	{
		Moon->SetActorRotation(FRotator(-35.0, 40.0, 0.0));
		if (UDirectionalLightComponent* MoonLight = Cast<UDirectionalLightComponent>(Moon->GetLightComponent()))
		{
			MoonLight->SetMobility(EComponentMobility::Movable);
			MoonLight->SetIntensity(1.2f);
			MoonLight->SetLightColor(FLinearColor(0.6f, 0.7f, 1.0f));
			MoonLight->SetCastShadows(false);
			MoonLight->SetVolumetricScatteringIntensity(0.0f);
		}
	}
	for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
	{
		It->SetActorHiddenInGame(true);
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		if (UExponentialHeightFogComponent* Fog = It->GetComponent())
		{
			Fog->SetFogDensity(0.028f);
			Fog->SetFogHeightFalloff(0.25f);
			Fog->SetFogInscatteringColor(FLinearColor(0.01f, 0.012f, 0.02f));
			Fog->SetFogMaxOpacity(0.85f);
			Fog->SetStartDistance(100.0f);
			Fog->bEnableVolumetricFog = true;
			Fog->SetVolumetricFogScatteringDistribution(0.25f);
			Fog->SetVolumetricFogAlbedo(FColor(210, 215, 225));
			Fog->SetVolumetricFogEmissive(FLinearColor::Black);
			Fog->SetVolumetricFogExtinctionScale(0.9f);
			Fog->MarkRenderStateDirty();
		}
	}
}

void AR8NightRodeoRig::ConfigurePostProcess()
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APostProcessVolume* PPV = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity, Params);
	if (!PPV)
	{
		return;
	}
	PPV->bUnbound = true;
	PPV->Priority = 100.0f;
	FPostProcessSettings& S = PPV->Settings;
	S.bOverride_BloomIntensity = true;            S.BloomIntensity = 0.35f;
	S.bOverride_VignetteIntensity = true;         S.VignetteIntensity = 0.18f;
	S.bOverride_FilmGrainIntensity = true;        S.FilmGrainIntensity = 0.035f;
	S.bOverride_SceneFringeIntensity = true;      S.SceneFringeIntensity = 0.0f;
	S.bOverride_MotionBlurAmount = true;          S.MotionBlurAmount = 0.12f;
	S.bOverride_WhiteTemp = true;                 S.WhiteTemp = 5400.0f;
	S.bOverride_ColorSaturation = true;           S.ColorSaturation = FVector4(1.05f, 1.05f, 1.05f, 1.0f);
	S.bOverride_ColorContrast = true;             S.ColorContrast = FVector4(1.04f, 1.04f, 1.04f, 1.0f);
	S.bOverride_ColorGainShadows = true;          S.ColorGainShadows = FVector4(0.95f, 0.97f, 1.05f, 1.0f);
	S.bOverride_AutoExposureMinBrightness = true; S.AutoExposureMinBrightness = 4.5f;
	S.bOverride_AutoExposureMaxBrightness = true; S.AutoExposureMaxBrightness = 6.5f;
	S.bOverride_AutoExposureBias = true;          S.AutoExposureBias = 0.25f;
	S.bOverride_AutoExposureSpeedUp = true;       S.AutoExposureSpeedUp = 2.5f;
	S.bOverride_AutoExposureSpeedDown = true;     S.AutoExposureSpeedDown = 1.0f;
	S.bOverride_AutoExposureLowPercent = true;    S.AutoExposureLowPercent = 70.0f;
	S.bOverride_AutoExposureHighPercent = true;   S.AutoExposureHighPercent = 90.0f;
}
void AR8NightRodeoRig::UpgradeExistingMaterials()
{
	if (Arena)
	{
		TArray<UStaticMeshComponent*> Meshes;
		Arena->GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			const FString Name = Mesh->GetName();
			if (Name == TEXT("DirtFloor"))
			{
				if (UMaterialInstanceDynamic* Mid = ApplyMaster(Mesh, kDirtMaterialPath))
				{
					Mid->SetVectorParameterValue(TEXT("ColorA"), Arena->DirtColor * 0.95f);
					Mid->SetVectorParameterValue(TEXT("ColorB"), Arena->DirtColor * 1.45f);
				}
			}
			else if (Name.StartsWith(TEXT("DustPuff")))
			{
				if (UMaterialInstanceDynamic* Mid = ApplyMaster(Mesh, kDustMaterialPath))
				{
					Mid->SetScalarParameterValue(TEXT("Opacity"), 0.26f);
					Mid->SetScalarParameterValue(TEXT("Brightness"), 2.0f);
				}
			}
		}
		TArray<USpotLightComponent*> Spots;
		Arena->GetComponents<USpotLightComponent>(Spots);
		for (USpotLightComponent* Spot : Spots)
		{
			if (Spot->GetName() == TEXT("ArenaKeyLight"))
			{
				Spot->SetIntensityUnits(ELightUnits::Lumens);
				Spot->SetIntensity(140000.0f);
				Spot->SetCastShadows(true);
				Spot->SetSourceRadius(10.0f);
				Spot->SetVolumetricScatteringIntensity(1.3f);
				Spot->SetLightColor(FLinearColor(1.0f, 0.88f, 0.7f));
			}
		}
	}
	// BullActor owns all hide materials, including profile changes and articulated details.
}

void AR8NightRodeoRig::UpdateScoreboard()
{
	if (!ScoreboardStatus)
	{
		return;
	}
	AR8RideGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AR8RideGameMode>() : nullptr;
	if (!GM)
	{
		return;
	}
	FString Line;
	FColor Color(235, 235, 230);
	switch (GM->GetRidePhase())
	{
	case ER8RidePhase::PreRideChute:
		Line = TEXT("RIDE READY");
		break;
	case ER8RidePhase::ActiveRide:
		Line = TEXT("RIDING");
		Color = FColor(255, 220, 120);
		break;
	case ER8RidePhase::QualifiedHorn:
		Line = FString::Printf(TEXT("QUALIFIED %.2f"), GM->GetLastOfficialTimeSeconds());
		Color = FColor(120, 255, 140);
		break;
	case ER8RidePhase::BuckOff:
		Line = TEXT("BUCK-OFF");
		Color = FColor(255, 110, 90);
		break;
	}
	ScoreboardStatus->SetText(FText::FromString(Line));
	ScoreboardStatus->SetTextRenderColor(Color);
}

void AR8NightRodeoRig::UpdateImpactShake(float DeltaSeconds)
{
	ShakeCooldownSeconds = FMath::Max(0.0f, ShakeCooldownSeconds - DeltaSeconds);
	if (!Bull || DeltaSeconds <= 0.0f)
	{
		return;
	}
	const double Z = Bull->GetActorLocation().Z;
	if (bHavePrevBullZ)
	{
		const float Vz = static_cast<float>((Z - PrevBullZCm) / DeltaSeconds);
		const double RestZ = GetActorLocation().Z + 135.0;
		const bool bLanding = PrevBullVzCmps < -120.0f && Vz > -40.0f && Z < RestZ + 90.0;
		if (bLanding && ShakeCooldownSeconds <= 0.0f)
		{
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
			{
				if (PC->PlayerCameraManager)
				{
					const float Scale = FMath::Clamp(FMath::Abs(PrevBullVzCmps) / 350.0f, 0.25f, 1.2f);
					PC->PlayerCameraManager->StartCameraShake(UR8ImpactCameraShake::StaticClass(), Scale);
					ShakeCooldownSeconds = 0.25f;
				}
			}
		}
		PrevBullVzCmps = Vz;
	}
	PrevBullZCm = static_cast<float>(Z);
	bHavePrevBullZ = true;
}

void AR8NightRodeoRig::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ElapsedSeconds += DeltaSeconds;

	ScoreboardPollSeconds -= DeltaSeconds;
	if (ScoreboardPollSeconds <= 0.0f)
	{
		UpdateScoreboard();
		ScoreboardPollSeconds = 0.25f;
	}

	UpdateImpactShake(DeltaSeconds);

	if (bAutoRide && !bAutoRideStarted && ElapsedSeconds > 2.0f)
	{
		if (AR8RideGameMode* GM = GetWorld()->GetAuthGameMode<AR8RideGameMode>())
		{
			GM->RequestReady();
			bAutoRideStarted = true;
		}
	}
	if (!bPerfLogged && ElapsedSeconds > 12.0f)
	{
		UE_LOG(LogRANK8, Log, TEXT("RANK8: Night rig average %.1f fps over first 12 s (%d frames)."),
			FrameCount / FMath::Max(ElapsedSeconds, 0.001f), FrameCount);
		bPerfLogged = true;
	}
	FrameCount++;

	if (bPhoto)
	{
		const double PhotoTimes[] = {3.0, 6.0, 10.0};
		if (PhotoIndex < 3 && ElapsedSeconds > PhotoTimes[PhotoIndex])
		{
			const FString Path = FPaths::ScreenShotDir() / FString::Printf(TEXT("R8Night_%d.png"), PhotoIndex);
			FScreenshotRequest::RequestScreenshot(Path, false, false);
			PhotoIndex++;
		}
	}
}
