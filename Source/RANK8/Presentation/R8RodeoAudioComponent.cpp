// RANK//8 — Procedural physics-driven rodeo audio synthesizer (zero binary assets)

#include "Presentation/R8RodeoAudioComponent.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Sound/SoundWaveProcedural.h"

UR8RodeoAudioComponent::UR8RodeoAudioComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UR8RodeoAudioComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureAudioStreamReady();
}

bool UR8RodeoAudioComponent::EnsureAudioStreamReady()
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAudioDevice().IsValid())
	{
		return false;
	}

	if (!ProceduralWave)
	{
		ProceduralWave = NewObject<USoundWaveProcedural>(this, TEXT("R8ProceduralAudioWave"));
		ProceduralWave->SetSampleRate(kSampleRate);
		ProceduralWave->NumChannels = 1;
		ProceduralWave->Duration = INDEFINITELY_LOOPING_DURATION;
		ProceduralWave->SoundGroup = SOUNDGROUP_Effects;
		ProceduralWave->bLooping = false;
		ProceduralWave->bCanProcessAsync = true;
	}

	if (!AudioComponent && GetOwner())
	{
		AudioComponent = NewObject<UAudioComponent>(GetOwner(), TEXT("R8ProceduralAudioOut"));
		AudioComponent->SetupAttachment(GetOwner()->GetRootComponent());
		AudioComponent->bAutoActivate = true;
		AudioComponent->bAllowSpatialization = false;
		AudioComponent->SetSound(ProceduralWave);
		AudioComponent->RegisterComponent();
	}

	if (AudioComponent && !AudioComponent->IsPlaying())
	{
		AudioComponent->Play();
	}
	return AudioComponent != nullptr && ProceduralWave != nullptr;
}

void UR8RodeoAudioComponent::QueueSamples(const TArray<int16>& PcmSamples)
{
	if (PcmSamples.IsEmpty() || !EnsureAudioStreamReady())
	{
		return;
	}
	ProceduralWave->QueueAudio(reinterpret_cast<const uint8*>(PcmSamples.GetData()), PcmSamples.Num() * sizeof(int16));
	if (AudioComponent && !AudioComponent->IsPlaying())
	{
		AudioComponent->Play();
	}
}

void UR8RodeoAudioComponent::PlayGateClank()
{
	if (!EnsureAudioStreamReady())
	{
		return;
	}

	// Metallic steel latch transient + resonant pipe partials (0.28 s).
	const int32 Count = static_cast<int32>(kSampleRate * 0.28);
	TArray<int16> Pcm;
	Pcm.SetNumUninitialized(Count);
	uint32 Noise = 0x9E3779B9U;

	for (int32 i = 0; i < Count; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
		Noise = Noise * 1664525U + 1013904223U;
		const float White = (static_cast<float>((Noise >> 8) & 0xFFFFU) / 32768.0f) - 1.0f;

		const float ImpactEnv = FMath::Exp(-t * 48.0f);
		const float RingEnv = FMath::Exp(-t * 14.0f);
		const float Steel =
			0.45f * FMath::Sin(2.0f * PI * 685.0f * t) +
			0.35f * FMath::Sin(2.0f * PI * 1140.0f * t) +
			0.20f * FMath::Sin(2.0f * PI * 1930.0f * t);

		const float Sample = FMath::Clamp((0.55f * White * ImpactEnv + 0.50f * Steel * RingEnv) * MasterGain, -1.0f, 1.0f);
		Pcm[i] = static_cast<int16>(Sample * 30000.0f);
	}
	QueueSamples(Pcm);
}

void UR8RodeoAudioComponent::PlayHoofImpact(float Intensity01, float SlipSpeedMps)
{
	if (!EnsureAudioStreamReady())
	{
		return;
	}

	const float Amp = FMath::Clamp(Intensity01, 0.15f, 1.0f);
	const float Grit = FMath::Clamp(SlipSpeedMps / 3.0f, 0.0f, 0.65f);
	const int32 Count = static_cast<int32>(kSampleRate * 0.11);
	TArray<int16> Pcm;
	Pcm.SetNumUninitialized(Count);
	uint32 Noise = 0xA531C9U + static_cast<uint32>(Amp * 1000.0f);
	float LowPass = 0.0f;

	for (int32 i = 0; i < Count; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
		Noise = Noise * 1664525U + 1013904223U;
		const float White = (static_cast<float>((Noise >> 8) & 0xFFFFU) / 32768.0f) - 1.0f;
		LowPass += 0.18f * (White - LowPass);

		// Sub-bass arena dirt thump sweeping 98 Hz -> 38 Hz.
		const float Phase = 2.0f * PI * (38.0f * t + 60.0f * (1.0f - FMath::Exp(-t * 35.0f)) / 35.0f);
		const float Thump = FMath::Sin(Phase) * FMath::Exp(-t * 28.0f);
		const float Slide = LowPass * Grit * FMath::Exp(-t * 18.0f);

		const float Sample = FMath::Clamp((0.72f * Thump + 0.35f * Slide) * Amp * MasterGain, -1.0f, 1.0f);
		Pcm[i] = static_cast<int16>(Sample * 29000.0f);
	}
	QueueSamples(Pcm);
}

void UR8RodeoAudioComponent::PlayRopeStrain(float LoadRatio01)
{
	const double Now = FPlatformTime::Seconds();
	if (Now < RopeCooldownPlatformSeconds || LoadRatio01 < 0.78f || !EnsureAudioStreamReady())
	{
		return;
	}
	RopeCooldownPlatformSeconds = Now + 0.32;

	const int32 Count = static_cast<int32>(kSampleRate * 0.08);
	TArray<int16> Pcm;
	Pcm.SetNumUninitialized(Count);
	const float BaseFreq = FMath::Lerp(240.0f, 360.0f, FMath::Clamp((LoadRatio01 - 0.75f) * 4.0f, 0.0f, 1.0f));

	for (int32 i = 0; i < Count; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
		const float Env = FMath::Sin(PI * FMath::Clamp(t / 0.08f, 0.0f, 1.0f));
		const float Creak = 0.6f * FMath::Sin(2.0f * PI * BaseFreq * t + 2.5f * FMath::Sin(2.0f * PI * 38.0f * t));
		const float Sample = FMath::Clamp(Creak * Env * 0.32f * MasterGain, -1.0f, 1.0f);
		Pcm[i] = static_cast<int16>(Sample * 26000.0f);
	}
	QueueSamples(Pcm);
}

void UR8RodeoAudioComponent::PlayQualificationHorn()
{
	if (!EnsureAudioStreamReady())
	{
		return;
	}

	// Classic stadium dual-reed air horn (Eb4 311.1 Hz + G4 392.0 Hz + brass harmonics, 1.05 s).
	const int32 Count = static_cast<int32>(kSampleRate * 1.05);
	TArray<int16> Pcm;
	Pcm.SetNumUninitialized(Count);

	for (int32 i = 0; i < Count; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
		const float Attack = FMath::Clamp(t / 0.025f, 0.0f, 1.0f);
		const float Release = FMath::Clamp((1.05f - t) / 0.16f, 0.0f, 1.0f);
		const float Env = Attack * Release;

		auto Reed = [t](float f) {
			return 0.55f * FMath::Sin(2.0f * PI * f * t) +
				0.28f * FMath::Sin(2.0f * PI * 2.0f * f * t) +
				0.17f * FMath::Sin(2.0f * PI * 3.0f * f * t);
		};
		const float Chord = 0.52f * Reed(311.13f) + 0.48f * Reed(392.00f);
		const float Sample = FMath::Clamp(FMath::Tanh(Chord * 1.4f) * Env * 0.75f * MasterGain, -1.0f, 1.0f);
		Pcm[i] = static_cast<int16>(Sample * 30000.0f);
	}
	QueueSamples(Pcm);
}

void UR8RodeoAudioComponent::PlayBuckOffThud()
{
	if (!EnsureAudioStreamReady())
	{
		return;
	}

	const int32 Count = static_cast<int32>(kSampleRate * 0.36);
	TArray<int16> Pcm;
	Pcm.SetNumUninitialized(Count);

	for (int32 i = 0; i < Count; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
		const float BodyDrop = FMath::Sin(2.0f * PI * 52.0f * t) * FMath::Exp(-t * 16.0f);
		const float LowBuzz = (0.6f * FMath::Sin(2.0f * PI * 138.0f * t) + 0.4f * FMath::Sin(2.0f * PI * 145.0f * t)) *
			FMath::Exp(-t * 6.5f);
		const float Sample = FMath::Clamp((0.55f * BodyDrop + 0.40f * LowBuzz) * MasterGain, -1.0f, 1.0f);
		Pcm[i] = static_cast<int16>(Sample * 29000.0f);
	}
	QueueSamples(Pcm);
}
