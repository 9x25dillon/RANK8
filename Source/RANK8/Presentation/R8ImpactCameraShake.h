// RANK//8 — Impact camera shake (hoof landings, hard bumps)

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "R8ImpactCameraShake.generated.h"

/** Short Perlin jolt scaled by impact strength; presentation only. */
UCLASS()
class RANK8_API UR8ImpactCameraShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UR8ImpactCameraShake(const FObjectInitializer& ObjectInitializer);
};