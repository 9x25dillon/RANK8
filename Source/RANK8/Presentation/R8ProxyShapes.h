// RANK//8 — Placeholder proxy shapes built from engine basic shapes (presentation only)

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace R8::Presentation
{
/** Engine basic shapes: 100 cm across, pivot at the centre. */
inline constexpr const TCHAR* kCubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
inline constexpr const TCHAR* kCylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
inline constexpr const TCHAR* kSpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
inline constexpr const TCHAR* kConePath = TEXT("/Engine/BasicShapes/Cone.Cone");
inline constexpr const TCHAR* kPlanePath = TEXT("/Engine/BasicShapes/Plane.Plane");

/** Generated PBR masters (Tools/asset_gen). Loaded by string at BeginPlay, never in constructors. */
inline constexpr const TCHAR* kSurfaceMaterialPath = TEXT("/Game/Materials/M_R8_Surface.M_R8_Surface");
inline constexpr const TCHAR* kDirtMaterialPath = TEXT("/Game/Materials/M_R8_Dirt.M_R8_Dirt");
inline constexpr const TCHAR* kHideMaterialPath = TEXT("/Game/Materials/M_R8_Hide.M_R8_Hide");
inline constexpr const TCHAR* kDustMaterialPath = TEXT("/Game/Materials/M_R8_Dust.M_R8_Dust");

/**
 * Configure a constructor-created proxy: mesh, placement in cm, size in metres, no collision.
 * Call only from a constructor. The basic shapes default to WorldGridMaterial, which has no
 * colour parameter, so the proxy gets BasicShapeMaterial (vector parameter "Color") instead.
 */
inline void SetupProxy(UStaticMeshComponent* Proxy, UStaticMesh* Mesh, const FVector& LocationCm, const FVector& SizeM,
	const FRotator& Rotation = FRotator::ZeroRotator)
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TintableMaterial(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Proxy->SetStaticMesh(Mesh);
	Proxy->SetMaterial(0, TintableMaterial.Object);
	Proxy->SetRelativeLocation(LocationCm);
	Proxy->SetRelativeRotation(Rotation);
	Proxy->SetRelativeScale3D(SizeM);
	Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Proxy->SetGenerateOverlapEvents(false);
	Proxy->SetCanEverAffectNavigation(false);
}

/** Pose a 100 cm, Z-aligned proxy between two endpoints in its parent's space. */
inline void PoseProxySegment(UStaticMeshComponent* Proxy, const FVector& StartCm, const FVector& EndCm, float DiameterCm)
{
	if (!Proxy)
	{
		return;
	}
	const FVector Axis = EndCm - StartCm;
	if (Axis.IsNearlyZero())
	{
		return;
	}
	Proxy->SetRelativeLocation((StartCm + EndCm) * 0.5);
	Proxy->SetRelativeRotation(FRotationMatrix::MakeFromZ(Axis).ToQuat());
	Proxy->SetRelativeScale3D(FVector(DiameterCm / 100.0f, DiameterCm / 100.0f, Axis.Size() / 100.0));
}

/**
 * Tint a proxy with the PBR surface master (params Color/Roughness/Metallic).
 * Falls back to whatever material the proxy already has (BasicShapeMaterial "Color")
 * when the generated asset is missing. Call at BeginPlay, never in constructors.
 */
inline UMaterialInstanceDynamic* TintProxy(UStaticMeshComponent* Proxy, const FLinearColor& Color)
{
	if (!Proxy || !Proxy->GetStaticMesh())
	{
		return nullptr;
	}
	if (UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, kSurfaceMaterialPath))
	{
		Proxy->SetMaterial(0, Surface);
	}
	if (UMaterialInstanceDynamic* Mid = Proxy->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		return Mid;
	}
	return nullptr;
}

/** Swap a proxy onto a generated master and return its MID. Null if the asset is missing. */
inline UMaterialInstanceDynamic* ApplyMaster(UStaticMeshComponent* Proxy, const TCHAR* MaterialPath)
{
	if (!Proxy)
	{
		return nullptr;
	}
	if (UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, MaterialPath))
	{
		Proxy->SetMaterial(0, Master);
		return Proxy->CreateAndSetMaterialInstanceDynamic(0);
	}
	return nullptr;
}

inline void SetProxyScalar(UStaticMeshComponent* Proxy, FName Param, float Value)
{
	if (Proxy)
	{
		if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Proxy->GetMaterial(0)))
		{
			Mid->SetScalarParameterValue(Param, Value);
		}
	}
}

inline void SetProxyVector(UStaticMeshComponent* Proxy, FName Param, const FLinearColor& Value)
{
	if (Proxy)
	{
		if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Proxy->GetMaterial(0)))
		{
			Mid->SetVectorParameterValue(Param, Value);
		}
	}
}
} // namespace R8::Presentation
