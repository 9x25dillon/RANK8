// RANK//8 — Broadcast & Ride Lab HUD: letterbox, 100-pt score, Bull Book, 3D force vectors & oscilloscope

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "R8RideHUD.generated.h"

class AR8RideGameMode;
class UR8ReplaySubsystem;
class UR8RideSessionComponent;

/**
 * Canvas-drawn broadcast + developer Ride Lab HUD (§11.1–11.3, R8-028, R8-035).
 */
UCLASS()
class RANK8_API AR8RideHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawReplayLetterbox(const UR8RideSessionComponent& Session, const UR8ReplaySubsystem* Replay);
	void DrawWorldPhysicsVectors(const UR8RideSessionComponent& Session, const UR8ReplaySubsystem* Replay);
	void DrawClockOutcomeAndScore(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session);
	void DrawTelemetryPanel(
		const AR8RideGameMode& RideGM,
		const UR8RideSessionComponent& Session,
		const UR8ReplaySubsystem* Replay);
	void DrawOscilloscopeChart(
		const UR8RideSessionComponent& Session,
		const UR8ReplaySubsystem* Replay);
	void DrawBullBookCard(const UR8RideSessionComponent& Session);
	void DrawLiveJudgeFeed(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session);
	void DrawJudgeCard(const UR8RideSessionComponent& Session);
	float DrawCardRow(float X, float Y, float W, const FString& Label, float Fraction, const FString& Value, const FLinearColor& Fill);
	float DrawWrapped(const FString& Text, float X, float Y, float MaxW, const FLinearColor& Color, UFont* Font, float Scale);
	void DrawEventNightBoard(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session, float TopY);
	void DrawPromptLine(const AR8RideGameMode& RideGM, const UR8ReplaySubsystem* Replay);

	float DrawBar(float X, float Y, const FString& Label, const FString& ValueText, float Fraction, const FLinearColor& FillColor);

	float UiScale = 1.0f;
};
