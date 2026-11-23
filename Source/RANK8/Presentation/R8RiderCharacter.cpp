// RANK//8 — Rider presentation character (driven by simulation state)

#include "Presentation/R8RiderCharacter.h"
#include "Presentation/R8InputSampler.h"

AR8RiderCharacter::AR8RiderCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	InputSampler = CreateDefaultSubobject<UR8InputSampler>(TEXT("InputSampler"));
}

void AR8RiderCharacter::ApplySimulatedPosture(float PelvisLeanRad, float TorsoTwistRad)
{
	CurrentPelvisLeanRad = PelvisLeanRad;
	CurrentTorsoTwistRad = TorsoTwistRad;

	if (USkeletalMeshComponent* RiderMesh = GetMesh())
	{
		const FRotator VisualRot(0.0f, FMath::RadiansToDegrees(TorsoTwistRad), FMath::RadiansToDegrees(PelvisLeanRad));
		RiderMesh->SetRelativeRotation(VisualRot);
	}
}
