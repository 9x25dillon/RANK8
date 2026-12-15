// RANK//8 — Impact camera shake (hoof landings, hard bumps)

#include "Presentation/R8ImpactCameraShake.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

UR8ImpactCameraShake::UR8ImpactCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true;

	UPerlinNoiseCameraShakePattern* Pattern = CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("Perlin"));
	Pattern->Duration = 0.55f;
	Pattern->BlendInTime = 0.04f;
	Pattern->BlendOutTime = 0.35f;
	Pattern->X.Amplitude = 1.2f;  Pattern->X.Frequency = 22.0f;
	Pattern->Y.Amplitude = 1.8f;  Pattern->Y.Frequency = 20.0f;
	Pattern->Z.Amplitude = 2.5f;  Pattern->Z.Frequency = 18.0f;
	Pattern->Pitch.Amplitude = 0.35f; Pattern->Pitch.Frequency = 16.0f;
	Pattern->Yaw.Amplitude = 0.25f;   Pattern->Yaw.Frequency = 14.0f;
	Pattern->Roll.Amplitude = 0.5f;   Pattern->Roll.Frequency = 12.0f;
	Pattern->FOV.Amplitude = 0.6f;    Pattern->FOV.Frequency = 10.0f;
	SetRootShakePattern(Pattern);
}