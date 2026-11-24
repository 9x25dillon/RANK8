// RANK//8 — Ride Lab HUD: clock, outcome slate and diagnostic telemetry

#include "Presentation/R8RideHUD.h"
#include "Dynamics/R8Dynamics.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Modes/R8PlayerController.h"
#include "Modes/R8RideGameMode.h"
#include "Modes/R8RideSessionComponent.h"
#include "Presentation/R8InputSampler.h"
#include "Presentation/R8RiderCharacter.h"
#include "Replay/R8ReplaySubsystem.h"
#include "Rider/R8RiderController.h"

namespace
{
const FLinearColor kText(0.92f, 0.92f, 0.90f);
const FLinearColor kDim(0.60f, 0.60f, 0.58f);
const FLinearColor kPanel(0.0f, 0.0f, 0.0f, 0.55f);
const FLinearColor kTrack(0.25f, 0.25f, 0.25f, 0.9f);
const FLinearColor kOk(0.30f, 0.80f, 0.40f);
const FLinearColor kWarn(0.95f, 0.70f, 0.15f);
const FLinearColor kBad(0.90f, 0.25f, 0.20f);

FLinearColor RiskColor(float Fraction)
{
	return Fraction >= 0.9f ? kBad : (Fraction >= 0.65f ? kWarn : kOk);
}

struct FOutcomeSlate
{
	FString Title;
	FLinearColor Color;
};

FOutcomeSlate OutcomeFor(R8::Rules::RideOutcomeReason Reason)
{
	using R8::Rules::RideOutcomeReason;
	switch (Reason)
	{
	case RideOutcomeReason::QualifiedEightSeconds:
		return {TEXT("QUALIFIED"), kOk};
	case RideOutcomeReason::RiderGroundContactBeforeHorn:
		return {TEXT("BUCK-OFF"), kBad};
	case RideOutcomeReason::HandReleaseBeforeHorn:
	case RideOutcomeReason::FreeHandDisqualification:
		return {TEXT("NO SCORE"), kBad};
	default:
		return {TEXT("REVIEW"), kWarn};
	}
}
} // namespace

void AR8RideHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	UiScale = FMath::Max(0.75f, Canvas->ClipY / 1080.0f);

	const UWorld* World = GetWorld();
	AR8RideGameMode* RideGM = World ? World->GetAuthGameMode<AR8RideGameMode>() : nullptr;
	if (!RideGM || !RideGM->GetRideSession())
	{
		DrawText(TEXT("RANK//8: no AR8RideGameMode in this world"), kWarn, 24.0f, 24.0f, GEngine->GetMediumFont(), UiScale);
		return;
	}

	const UR8RideSessionComponent& Session = *RideGM->GetRideSession();
	DrawClockAndOutcome(*RideGM, Session);
	DrawPromptLine(*RideGM);

	if (const UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>())
	{
		if (Replay->GetReplayMode() == ER8ReplayMode::PlayingBack)
		{
			const FString Tag = FString::Printf(TEXT("REPLAY  %.2f s"),
				static_cast<double>(Replay->GetPlaybackIndex()) / static_cast<double>(FMath::Max(1, Session.TargetSimulationHz)));
			float W = 0.0f;
			float H = 0.0f;
			GetTextSize(Tag, W, H, GEngine->GetLargeFont(), 1.5f * UiScale);
			const float X = Canvas->ClipX - W - 32.0f * UiScale;
			const float Y = 24.0f * UiScale;
			DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), X - 10.0f * UiScale, Y, W + 20.0f * UiScale, H);
			DrawText(Tag, FLinearColor(0.95f, 0.70f, 0.15f), X, Y, GEngine->GetLargeFont(), 1.5f * UiScale);
		}
	}

	const AR8PlayerController* PC = Cast<AR8PlayerController>(GetOwningPlayerController());
	if (!PC || PC->IsTelemetryVisible())
	{
		DrawTelemetryPanel(*RideGM, Session);
	}
}

void AR8RideHUD::DrawClockAndOutcome(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session)
{
	const ER8RidePhase Phase = RideGM.GetRidePhase();
	const bool bFinished = Phase == ER8RidePhase::QualifiedHorn || Phase == ER8RidePhase::BuckOff;

	double Seconds = 0.0;
	if (bFinished)
	{
		Seconds = RideGM.GetLastOfficialTimeSeconds();
	}
	else if (Phase == ER8RidePhase::ActiveRide)
	{
		Seconds = Session.GetSimulatedTimeSeconds();
	}

	UFont* BigFont = GEngine->GetLargeFont();
	// Truncate, never round: a 7.995 s buck-off must not read "8.00".
	const FString Clock = FString::Printf(TEXT("%.2f"), FMath::FloorToDouble(Seconds * 100.0) / 100.0);
	const float ClockScale = 3.0f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Clock, W, H, BigFont, ClockScale);
	const float CenterX = Canvas->ClipX * 0.5f;
	float Y = 24.0f * UiScale;

	const float QualSeconds = static_cast<float>(FMath::Max(1, Session.QualificationDurationSeconds));
	const float ClockPad = 10.0f * UiScale;
	DrawRect(kPanel, CenterX - W * 0.5f - ClockPad, Y, W + ClockPad * 2.0f, H);
	DrawText(Clock, kText, CenterX - W * 0.5f, Y, BigFont, ClockScale);
	Y += H + 4.0f * UiScale;

	// Progress toward the horn.
	const float BarW = 360.0f * UiScale;
	const float BarH = 6.0f * UiScale;
	const float Progress = FMath::Clamp(static_cast<float>(Seconds) / QualSeconds, 0.0f, 1.0f);
	DrawRect(kTrack, CenterX - BarW * 0.5f, Y, BarW, BarH);
	DrawRect(bFinished && Phase == ER8RidePhase::BuckOff ? kBad : kOk, CenterX - BarW * 0.5f, Y, BarW * Progress, BarH);
	Y += BarH + 16.0f * UiScale;

	if (!bFinished)
	{
		return;
	}

	const FOutcomeSlate Slate = OutcomeFor(Session.GetLastEvaluation().reason);
	const float SlateScale = 2.0f * UiScale;
	GetTextSize(Slate.Title, W, H, BigFont, SlateScale);
	DrawText(Slate.Title, Slate.Color, CenterX - W * 0.5f, Y, BigFont, SlateScale);
	Y += H + 6.0f * UiScale;

	const FString Diagnosis = RideGM.GetLastDiagnosis();
	if (!Diagnosis.IsEmpty())
	{
		UFont* Medium = GEngine->GetMediumFont();
		GetTextSize(Diagnosis, W, H, Medium, UiScale);
		DrawText(Diagnosis, kText, CenterX - W * 0.5f, Y, Medium, UiScale);
	}
}

void AR8RideHUD::DrawPromptLine(const AR8RideGameMode& RideGM)
{
	FString Prompt;
	switch (RideGM.GetRidePhase())
	{
	case ER8RidePhase::PreRideChute:
		Prompt = TEXT("In the chute. Enter / (A) when ready.");
		break;
	case ER8RidePhase::ActiveRide:
		Prompt = TEXT("Lean A/D, W/S or left stick   Torso arrows or right stick   Squeeze Space / LT   Open hand F / RT");
		break;
	case ER8RidePhase::QualifiedHorn:
	case ER8RidePhase::BuckOff:
		Prompt = TEXT("Enter / (A) ride again, same seed   R / (B) back to chute   F1 telemetry");
		break;
	default:
		break;
	}

	if (Prompt.IsEmpty())
	{
		return;
	}

	UFont* Font = GEngine->GetMediumFont();
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Prompt, W, H, Font, UiScale);
	const float PromptX = Canvas->ClipX * 0.5f - W * 0.5f;
	const float PromptY = Canvas->ClipY - H - 24.0f * UiScale;
	const float Pad = 8.0f * UiScale;
	DrawRect(kPanel, PromptX - Pad, PromptY - Pad * 0.5f, W + Pad * 2.0f, H + Pad);
	DrawText(Prompt, kText, PromptX, PromptY, Font, UiScale);
}

float AR8RideHUD::DrawBar(float X, float Y, const FString& Label, const FString& ValueText, float Fraction, const FLinearColor& FillColor)
{
	UFont* Font = GEngine->GetSmallFont();
	const float TextScale = 1.1f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Label, W, H, Font, TextScale);

	DrawText(Label, kDim, X, Y, Font, TextScale);
	DrawText(ValueText, kText, X + 110.0f * UiScale, Y, Font, TextScale);
	Y += H + 2.0f * UiScale;

	const float BarW = 280.0f * UiScale;
	const float BarH = 8.0f * UiScale;
	DrawRect(kTrack, X, Y, BarW, BarH);
	DrawRect(FillColor, X, Y, BarW * FMath::Clamp(Fraction, 0.0f, 1.0f), BarH);
	return Y + BarH + 8.0f * UiScale;
}

void AR8RideHUD::DrawTelemetryPanel(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session)
{
	const R8::Core::RideState& State = Session.GetRideState();
	// The session builds its dynamics and rider controller from these defaults.
	const R8::Dynamics::RiderBodyParams Body{};
	const double FallAngleRad = Body.fall_angle_rad;
	const double MaxGripN = R8::Rider::RiderControlParams{}.max_grip_capacity_n;

	const float X = 24.0f * UiScale;
	float Y = 24.0f * UiScale;
	const float PanelW = 330.0f * UiScale;
	const float PanelH = 372.0f * UiScale;
	DrawRect(kPanel, X - 12.0f * UiScale, Y - 12.0f * UiScale, PanelW, PanelH);

	UFont* Font = GEngine->GetSmallFont();
	const float TextScale = 1.1f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(TEXT("Ag"), W, H, Font, TextScale);
	const float Line = H + 4.0f * UiScale;

	DrawText(TEXT("RIDE LAB TELEMETRY  (F1)"), kText, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("tick %lld @ %d Hz   bull seed %lld   session %lld"),
		Session.GetCurrentTick(), Session.TargetSimulationHz, Session.BullSeed, Session.SessionSeed), kDim, X, Y, Font, TextScale);
	Y += Line + 6.0f * UiScale;

	// Grip: capacity follows the grip request, so show load against the live capacity.
	const double CapacityN = State.grip_capacity_n > 0.0 ? State.grip_capacity_n : MaxGripN;
	const float GripFrac = static_cast<float>(State.grip_load_n / FMath::Max(1.0, CapacityN));
	Y = DrawBar(X, Y, TEXT("Grip load"),
		FString::Printf(TEXT("%4.0f / %4.0f N"), State.grip_load_n, CapacityN),
		GripFrac, RiskColor(GripFrac));

	const float LeanFrac = static_cast<float>(FMath::Abs(State.balance_error_rad) / FallAngleRad);
	Y = DrawBar(X, Y, TEXT("Lean"),
		FString::Printf(TEXT("%+5.1f deg  (falls at %.0f)"),
			FMath::RadiansToDegrees(State.balance_error_rad), FMath::RadiansToDegrees(FallAngleRad)),
		LeanFrac, RiskColor(LeanFrac));

	// Fore-aft: measured against whichever fall limit the torso is heading for.
	const double Pitch = State.balance_pitch_rad;
	const double PitchLimit = Pitch >= 0.0 ? Body.fall_pitch_forward_rad : Body.fall_pitch_back_rad;
	const float PitchFrac = static_cast<float>(FMath::Abs(Pitch) / PitchLimit);
	Y = DrawBar(X, Y, TEXT("Fore / aft"),
		FString::Printf(TEXT("%+5.1f deg %s (falls at %.0f)"),
			FMath::RadiansToDegrees(Pitch), Pitch >= 0.0 ? TEXT("fwd") : TEXT("back"), FMath::RadiansToDegrees(PitchLimit)),
		PitchFrac, RiskColor(PitchFrac));

	DrawText(TEXT("Riding hand"), kDim, X, Y, Font, TextScale);
	DrawText(State.riding_hand_attached ? TEXT("on the rope") : TEXT("RELEASED"),
		State.riding_hand_attached ? kOk : kBad, X + 110.0f * UiScale, Y, Font, TextScale);
	Y += Line;

	DrawText(TEXT("Bull height"), kDim, X, Y, Font, TextScale);
	DrawText(FString::Printf(TEXT("%.2f m"), State.bull.position_m.value.z), kText, X + 110.0f * UiScale, Y, Font, TextScale);
	Y += Line + 6.0f * UiScale;

	// Input echo: what the sampler will hand the next simulation tick.
	const AR8RiderCharacter* Rider = Session.RiderCharacter;
	const UR8InputSampler* Sampler = Rider ? Rider->GetInputSampler() : nullptr;
	if (!Sampler)
	{
		DrawText(TEXT("No rider wired into the session: input is ignored"), kWarn, X, Y, Font, TextScale);
		return;
	}

	const FR8SampledRideInput In = Sampler->GetSampledInput();
	DrawText(TEXT("INPUT"), kText, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("pelvis  %+.2f lat  %+.2f fore"), In.PelvisLateral, In.PelvisForeAft), kDim, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("torso   %+.2f twist  %+.2f ext"), In.TorsoTwist, In.TorsoExtension), kDim, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("legs    %.2f   grip %.2f"), In.LegSqueeze, In.GripRequest),
		In.GripRequest <= 0.05f ? kBad : kDim, X, Y, Font, TextScale);
}
