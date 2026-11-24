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

/** Tint a proxy through BasicShapeMaterial's "Color" parameter. Call at BeginPlay. */
inline void TintProxy(UStaticMeshComponent* Proxy, const FLinearColor& Color)
{
	if (Proxy && Proxy->GetStaticMesh())
	{
		if (UMaterialInstanceDynamic* Mid = Proxy->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}
} // namespace R8::Presentation
