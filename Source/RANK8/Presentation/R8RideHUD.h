// RANK//8 — Ride Lab HUD: clock, outcome slate and diagnostic telemetry

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "R8RideHUD.generated.h"

class AR8RideGameMode;
class UR8RideSessionComponent;

/**
 * Canvas-drawn Ride Lab HUD (design doc §11.1, R8-028 groundwork).
 *
 * Always shows the eight-second clock (0.01 s display; adjudication stays at
 * tick resolution) and the outcome slate. The telemetry panel (grip load vs
 * capacity, lean vs fall angle, hand state, input echo) is toggled by the
 * player controller and is on by default in the lab.
 */
UCLASS()
class RANK8_API AR8RideHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawClockAndOutcome(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session);
	void DrawTelemetryPanel(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session);
	void DrawPromptLine(const AR8RideGameMode& RideGM);

	/** Labelled horizontal bar; Fraction is clamped to 0..1. Returns the next row's Y. */
	float DrawBar(float X, float Y, const FString& Label, const FString& ValueText, float Fraction, const FLinearColor& FillColor);

	float UiScale = 1.0f;
};
