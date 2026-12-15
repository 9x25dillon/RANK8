// RANK//8 — Broadcast & Ride Lab HUD: letterbox, 100-pt score, Bull Book, 3D force vectors & oscilloscope

#include "Presentation/R8RideHUD.h"
#include "Core/R8CoordinateAdapters.h"
#include "Dynamics/R8Dynamics.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Modes/R8PlayerController.h"
#include "Modes/R8RideGameMode.h"
#include "Modes/R8RideSessionComponent.h"
#include "Presentation/R8BullActor.h"
#include "Presentation/R8InputSampler.h"
#include "Presentation/R8RiderCharacter.h"
#include "Replay/R8ReplaySubsystem.h"
#include "Rider/R8RiderController.h"
#include "Rules/R8RulesEvaluator.h"

namespace
{
const FLinearColor kText(0.93f, 0.93f, 0.91f);
const FLinearColor kDim(0.62f, 0.62f, 0.60f);
const FLinearColor kPanel(0.02f, 0.03f, 0.04f, 0.72f);
const FLinearColor kLetterbox(0.01f, 0.01f, 0.015f, 0.88f);
const FLinearColor kTrack(0.24f, 0.24f, 0.26f, 0.90f);
const FLinearColor kOk(0.28f, 0.84f, 0.42f);
const FLinearColor kWarn(0.96f, 0.72f, 0.16f);
const FLinearColor kBad(0.92f, 0.24f, 0.20f);
const FLinearColor kCyan(0.25f, 0.82f, 0.96f);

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
		return {TEXT("QUALIFIED RIDE"), kOk};
	case RideOutcomeReason::RiderGroundContactBeforeHorn:
		return {TEXT("BUCK-OFF"), kBad};
	case RideOutcomeReason::HandReleaseBeforeHorn:
	case RideOutcomeReason::FreeHandDisqualification:
		return {TEXT("NO SCORE — DISQUALIFIED"), kBad};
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
	const UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>();
	const AR8PlayerController* PC = Cast<AR8PlayerController>(GetOwningPlayerController());

	if (!PC || PC->IsVectorsVisible())
	{
		DrawWorldPhysicsVectors(Session, Replay);
	}

	DrawReplayLetterbox(Session, Replay);
	DrawClockOutcomeAndScore(*RideGM, Session);
	DrawPromptLine(*RideGM, Replay);

	float RightY = (Replay && Replay->IsInReplayReview()) ? 78.0f * UiScale : 24.0f * UiScale;
	if (const AR8RiderCharacter* Rider = Session.RiderCharacter)
	{
		const FString CamTag = FString::Printf(TEXT("CAM: %s (C)   •   VECTORS: %s (F3)   •   BOOK (B)"),
			*Rider->GetCameraModeLabel(), (!PC || PC->IsVectorsVisible()) ? TEXT("ON") : TEXT("OFF"));
		float CW = 0.0f;
		float CH = 0.0f;
		GetTextSize(CamTag, CW, CH, GEngine->GetSmallFont(), 1.05f * UiScale);
		const float CX = Canvas->ClipX - CW - 28.0f * UiScale;
		DrawRect(kPanel, CX - 8.0f * UiScale, RightY, CW + 16.0f * UiScale, CH + 6.0f * UiScale);
		DrawText(CamTag, kCyan, CX, RightY + 2.0f * UiScale, GEngine->GetSmallFont(), 1.05f * UiScale);
	}

	if (Session.GetExperienceMode() == ER8ExperienceMode::EventNight && RideGM->GetRidePhase() != ER8RidePhase::ActiveRide &&
		!(Replay && Replay->IsInReplayReview()))
	{
		DrawEventNightBoard(*RideGM, Session, RightY + 34.0f * UiScale);
	}

	if (!PC || PC->IsTelemetryVisible())
	{
		DrawTelemetryPanel(*RideGM, Session, Replay);
	}
	if (!PC || PC->IsChartVisible())
	{
		DrawOscilloscopeChart(Session, Replay);
	}
	// Judge feed and card last, so translucent panels never dim them.
	if (RideGM->GetRidePhase() == ER8RidePhase::ActiveRide)
	{
		DrawLiveJudgeFeed(*RideGM, Session);
	}
	else if ((RideGM->GetRidePhase() == ER8RidePhase::QualifiedHorn || RideGM->GetRidePhase() == ER8RidePhase::BuckOff) &&
		!(Replay && Replay->IsInReplayReview()) && !(PC && PC->IsBullBookVisible()))
	{
		DrawJudgeCard(Session);
	}

	if (PC && PC->IsBullBookVisible())
	{
		DrawBullBookCard(Session);
	}
}

void AR8RideHUD::DrawReplayLetterbox(const UR8RideSessionComponent& Session, const UR8ReplaySubsystem* Replay)
{
	if (!Replay || !Replay->IsInReplayReview())
	{
		return;
	}

	const float BarH = 62.0f * UiScale;
	DrawRect(kLetterbox, 0.0f, 0.0f, Canvas->ClipX, BarH);
	DrawRect(kLetterbox, 0.0f, Canvas->ClipY - BarH, Canvas->ClipX, BarH);

	FR8ReplayFrame DispFrame;
	const double ReplaySec = Replay->GetCurrentDisplayFrame(DispFrame)
		? DispFrame.SimTimeSeconds
		: static_cast<double>(Replay->GetPlaybackIndex()) / static_cast<double>(FMath::Max(1, Session.TargetSimulationHz));
	const TCHAR* ModeStr = Replay->GetReplayMode() == ER8ReplayMode::Paused ? TEXT("INSTANT REPLAY • PAUSED") : TEXT("INSTANT REPLAY • LIVE");
	const FString Tag = FString::Printf(TEXT("%s   %.2fx   TC %05.2f s"), ModeStr, Replay->GetPlaybackSpeed(), ReplaySec);

	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Tag, W, H, GEngine->GetMediumFont(), 1.15f * UiScale);
	DrawText(Tag, kWarn, Canvas->ClipX - W - 28.0f * UiScale, (BarH - H) * 0.5f, GEngine->GetMediumFont(), 1.15f * UiScale);
}

void AR8RideHUD::DrawWorldPhysicsVectors(const UR8RideSessionComponent& Session, const UR8ReplaySubsystem* Replay)
{
	if (!Session.BullActor)
	{
		return;
	}

	const FTransform& Origin = Session.BullActor->GetSimOrigin();
	FR8ReplayFrame ReplayFrame;
	const bool bReplay = Replay && Replay->IsInReplayReview() && Replay->GetCurrentDisplayFrame(ReplayFrame);
	if (!bReplay && !Session.IsSessionActive())
	{
		return;
	}

	auto ProjectValid = [&](const FVector& WorldPt, FVector2D& OutScreen) -> bool {
		const FVector P = Canvas->Project(WorldPt);
		if (P.Z <= 0.0 || P.X < -200.0 || P.X > Canvas->ClipX + 200.0 || P.Y < -200.0 || P.Y > Canvas->ClipY + 200.0)
		{
			return false;
		}
		OutScreen = FVector2D(static_cast<float>(P.X), static_cast<float>(P.Y));
		return true;
	};

	// 1. Four Hoof Ground-Reaction Force Vectors (§11.3: 1000 N = 16 cm vertical arrow).
	for (int32 i = 0; i < 4; ++i)
	{
		FVector SimHoofCm = FVector::ZeroVector;
		float ForceN = 0.0f;
		if (bReplay)
		{
			if (ReplayFrame.HoofLocationsCm.IsValidIndex(i))
			{
				SimHoofCm = ReplayFrame.HoofLocationsCm[i];
				ForceN = ReplayFrame.HoofForcesN[i];
			}
		}
		else
		{
			const auto& Hoof = Session.GetLastStepReport().hooves[static_cast<std::size_t>(i)];
			const R8::Core::UeVector H = R8::Core::ToUnreal(Hoof.world_position_m);
			SimHoofCm = FVector(H.x, H.y, H.z);
			ForceN = static_cast<float>(Hoof.normal_force_n);
		}

		if (ForceN < 80.0f)
		{
			continue;
		}

		const FVector WorldBase = Origin.TransformPosition(SimHoofCm);
		const FVector WorldTip = WorldBase + FVector(0.0, 0.0, FMath::Clamp(ForceN * 0.016f, 12.0f, 190.0f));
		FVector2D S0, S1;
		if (ProjectValid(WorldBase, S0) && ProjectValid(WorldTip, S1))
		{
			const FLinearColor Col = ForceN > 4500.0f ? kWarn : kOk;
			DrawLine(S0.X, S0.Y, S1.X, S1.Y, Col, 2.4f);
			DrawRect(Col, S1.X - 3.0f, S1.Y - 3.0f, 6.0f, 6.0f);
		}
	}

	// 2. Rider Center-of-Mass (COM) Plumb Line & Saddle Anchor Projection (§11.3).
	FVector SimBullCm = FVector::ZeroVector;
	FVector SimRiderComCm = FVector::ZeroVector;
	if (bReplay)
	{
		SimBullCm = ReplayFrame.BullLocationCm;
		SimRiderComCm = ReplayFrame.RiderComLocationCm;
	}
	else
	{
		const R8::Core::RideState& St = Session.GetRideState();
		const R8::Core::UeVector B = R8::Core::ToUnreal(St.bull.position_m);
		const R8::Core::UeVector R = R8::Core::ToUnreal(St.rider.position_m);
		SimBullCm = FVector(B.x, B.y, B.z);
		SimRiderComCm = FVector(R.x, R.y, R.z);
	}

	const FVector WorldSaddle = Origin.TransformPosition(SimBullCm + FVector(22.0, 0.0, 45.0));
	const FVector WorldCom = Origin.TransformPosition(SimRiderComCm + FVector(22.0, 0.0, 45.0));
	const FVector WorldComGround = FVector(WorldCom.X, WorldCom.Y, Origin.GetLocation().Z + 4.0);

	FVector2D SSaddle, SCom, SGround;
	if (ProjectValid(WorldSaddle, SSaddle) && ProjectValid(WorldCom, SCom))
	{
		DrawLine(SSaddle.X, SSaddle.Y, SCom.X, SCom.Y, kCyan, 2.6f);
		DrawRect(kCyan, SCom.X - 4.5f, SCom.Y - 4.5f, 9.0f, 9.0f);
		if (ProjectValid(WorldComGround, SGround))
		{
			DrawLine(SCom.X, SCom.Y, SGround.X, SGround.Y, FLinearColor(0.25f, 0.82f, 0.96f, 0.40f), 1.2f);
			DrawRect(kCyan, SGround.X - 3.5f, SGround.Y - 3.5f, 7.0f, 7.0f);
		}
	}
}

void AR8RideHUD::DrawClockOutcomeAndScore(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session)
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
	UFont* MedFont = GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();

	const FString Clock = FString::Printf(TEXT("%.2f"), FMath::FloorToDouble(Seconds * 100.0) / 100.0);
	const float ClockScale = 2.85f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Clock, W, H, BigFont, ClockScale);
	const float CenterX = Canvas->ClipX * 0.5f;
	float Y = 14.0f * UiScale;

	// Mode banner + Bull matchup + Bull Book scouting line.
	const FString ModeBanner = Session.GetExperienceBannerText();
	float BW = 0.0f, BH = 0.0f;
	GetTextSize(ModeBanner, BW, BH, SmallFont, 1.05f * UiScale);
	DrawRect(kPanel, CenterX - BW * 0.5f - 10.0f * UiScale, Y, BW + 20.0f * UiScale, BH + 4.0f * UiScale);
	DrawText(ModeBanner, kWarn, CenterX - BW * 0.5f, Y + 2.0f * UiScale, SmallFont, 1.05f * UiScale);
	Y += BH + 5.0f * UiScale;

	const FString Matchup = FString::Printf(TEXT("%s  [seed %lld]   •   %s"),
		*Session.GetActiveBullDisplayName(), Session.BullSeed, *Session.GetAssistPresetLabel());
	float MW = 0.0f, MH = 0.0f;
	GetTextSize(Matchup, MW, MH, SmallFont, 1.05f * UiScale);
	DrawRect(kPanel, CenterX - MW * 0.5f - 10.0f * UiScale, Y, MW + 20.0f * UiScale, MH + 4.0f * UiScale);
	DrawText(Matchup, kText, CenterX - MW * 0.5f, Y + 2.0f * UiScale, SmallFont, 1.05f * UiScale);
	Y += MH + 4.0f * UiScale;

	if (Phase == ER8RidePhase::PreRideChute)
	{
		const FString Scout = FString::Printf(TEXT("BULL BOOK: %s"), *Session.GetActiveBullScoutingText());
		float SW = 0.0f, SH = 0.0f;
		GetTextSize(Scout, SW, SH, SmallFont, 0.98f * UiScale);
		DrawRect(kPanel, CenterX - SW * 0.5f - 8.0f * UiScale, Y, SW + 16.0f * UiScale, SH + 4.0f * UiScale);
		DrawText(Scout, kCyan, CenterX - SW * 0.5f, Y + 2.0f * UiScale, SmallFont, 0.98f * UiScale);
		Y += SH + 6.0f * UiScale;
	}

	const float QualSeconds = static_cast<float>(FMath::Max(1, Session.QualificationDurationSeconds));
	const float ClockPad = 12.0f * UiScale;
	DrawRect(kPanel, CenterX - W * 0.5f - ClockPad, Y, W + ClockPad * 2.0f, H);
	DrawText(Clock, kText, CenterX - W * 0.5f, Y, BigFont, ClockScale);
	Y += H + 4.0f * UiScale;

	const float BarW = 380.0f * UiScale;
	const float BarH = 7.0f * UiScale;
	const float Progress = FMath::Clamp(static_cast<float>(Seconds) / QualSeconds, 0.0f, 1.0f);
	DrawRect(kTrack, CenterX - BarW * 0.5f, Y, BarW, BarH);
	DrawRect(bFinished && Phase == ER8RidePhase::BuckOff ? kBad : kOk, CenterX - BarW * 0.5f, Y, BarW * Progress, BarH);
	Y += BarH + 12.0f * UiScale;

	if (!bFinished)
	{
		if (Phase == ER8RidePhase::PreRideChute)
		{
			const AR8PlayerController* PC = Cast<AR8PlayerController>(GetOwningPlayerController());
			if (PC && PC->NeedsGripWrapReminder())
			{
				const FString WarnMsg = TEXT("HOLD GRIP (RT / RMB / R-Shift / F) TO WRAP THE ROPE BEFORE NODDING!");
				GetTextSize(WarnMsg, W, H, MedFont, UiScale);
				DrawRect(kPanel, CenterX - W * 0.5f - 12.0f * UiScale, Y, W + 24.0f * UiScale, H + 6.0f * UiScale);
				DrawText(WarnMsg, kWarn, CenterX - W * 0.5f, Y + 2.0f * UiScale, MedFont, UiScale);
			}
		}
		return;
	}

	const R8::Rules::RideEvaluationResult& Eval = Session.GetLastEvaluation();
	const FOutcomeSlate Slate = OutcomeFor(Eval.reason);
	const float SlateScale = 1.85f * UiScale;
	GetTextSize(Slate.Title, W, H, BigFont, SlateScale);
	DrawRect(kPanel, CenterX - W * 0.5f - 14.0f * UiScale, Y - 2.0f * UiScale, W + 28.0f * UiScale, H + 4.0f * UiScale);
	DrawText(Slate.Title, Slate.Color, CenterX - W * 0.5f, Y, BigFont, SlateScale);
	Y += H + 6.0f * UiScale;

	FString ScoreLine;
	if (Eval.has_rider_score)
	{
		const TCHAR* BracketTag = Eval.is_unassisted_competitive ? TEXT("UNASSISTED") : TEXT("ASSISTED");
		ScoreLine = FString::Printf(
			TEXT("SCORE  %.1f / 100   (Rider %.1f + Bull %.1f)   [%s • RANK8_STANDARD approx.]"),
			Eval.total_points, Eval.rider_points, Eval.bull_points, BracketTag);
	}
	else
	{
		ScoreLine = FString::Printf(
			TEXT("NO QUALIFIED SCORE   •   Bull Performance: %.1f / 50.0   [RANK8_STANDARD approx.]"),
			Eval.bull_points);
	}
	GetTextSize(ScoreLine, W, H, MedFont, UiScale);
	DrawRect(kPanel, CenterX - W * 0.5f - 10.0f * UiScale, Y - 2.0f * UiScale, W + 20.0f * UiScale, H + 4.0f * UiScale);
	DrawText(ScoreLine, Eval.has_rider_score ? kWarn : kDim, CenterX - W * 0.5f, Y, MedFont, UiScale);
	Y += H + 6.0f * UiScale;

	const FString Diagnosis = RideGM.GetLastDiagnosis();
	if (!Diagnosis.IsEmpty())
	{
		GetTextSize(Diagnosis, W, H, MedFont, UiScale);
		DrawRect(kPanel, CenterX - W * 0.5f - 10.0f * UiScale, Y - 2.0f * UiScale, W + 20.0f * UiScale, H + 4.0f * UiScale);
		DrawText(Diagnosis, kText, CenterX - W * 0.5f, Y, MedFont, UiScale);
		Y += H + 8.0f * UiScale;
	}

	const auto& Moments = Session.GetTopMoments();
	if (!Moments.empty())
	{
		FString Bookmarks = TEXT("PEAK MOMENTS (keys 1-3):  ");
		for (std::size_t i = 0; i < Moments.size(); ++i)
		{
			if (i > 0)
			{
				Bookmarks += TEXT("   |   ");
			}
			Bookmarks += FString::Printf(TEXT("[%zu] %s"), i + 1, UTF8_TO_TCHAR(Moments[i].summary.c_str()));
		}
		GetTextSize(Bookmarks, W, H, SmallFont, 1.02f * UiScale);
		DrawRect(kPanel, CenterX - W * 0.5f - 10.0f * UiScale, Y - 2.0f * UiScale, W + 20.0f * UiScale, H + 6.0f * UiScale);
		DrawText(Bookmarks, kCyan, CenterX - W * 0.5f, Y, SmallFont, 1.02f * UiScale);
	}
}

void AR8RideHUD::DrawBullBookCard(const UR8RideSessionComponent& Session)
{
	UFont* MedFont = GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();
	const auto& Entries = Session.GetBullBook().Entries();

	const float CardW = 640.0f * UiScale;
	const float CardH = FMath::Max(160.0f, (95.0f + 26.0f * static_cast<float>(Entries.size()))) * UiScale;
	const float X = (Canvas->ClipX - CardW) * 0.5f;
	const float Y = Canvas->ClipY * 0.56f;

	DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.90f), X, Y, CardW, CardH);
	DrawText(TEXT("RANK//8 BULL BOOK & PERSONAL RECORDS  (press B to close)"),
		kWarn, X + 16.0f * UiScale, Y + 12.0f * UiScale, MedFont, UiScale);

	float RowY = Y + 46.0f * UiScale;
	if (Entries.empty())
	{
		DrawText(TEXT("No completed rides logged yet. Take a ride out of the chute to unlock bull scouting data."),
			kDim, X + 16.0f * UiScale, RowY, SmallFont, 1.08f * UiScale);
		return;
	}

	for (const auto& E : Entries)
	{
		const FString Line = FString::Printf(TEXT("%-14s   %s"),
			UTF8_TO_TCHAR(E.display_name.c_str()),
			UTF8_TO_TCHAR(Session.GetBullBook().FormatScoutingNote(E.bull_id).c_str()));
		DrawText(Line, E.qualified_rides > 0 ? kOk : kText, X + 16.0f * UiScale, RowY, SmallFont, 1.05f * UiScale);
		RowY += 24.0f * UiScale;
	}
}

namespace
{
FLinearColor MomentColor(R8::Sim::RideMomentKind Kind)
{
	using R8::Sim::RideMomentKind;
	switch (Kind)
	{
	case RideMomentKind::SpurOnBeat: return kOk;
	case RideMomentKind::SpurOffBeat: return kWarn;
	case RideMomentKind::Edge:
	case RideMomentKind::OpenSeat: return kBad;
	case RideMomentKind::Save: return kOk;
	case RideMomentKind::Horn: return kOk;
	case RideMomentKind::BigKick:
	case RideMomentKind::HighLift: return kCyan;
	default: return kText;
	}
}
} // namespace

void AR8RideHUD::DrawLiveJudgeFeed(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session)
{
	(void)RideGM;
	UFont* MedFont = GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();
	const double Now = Session.GetSimulatedTimeSeconds();

	// 1. Ticker: the last few beats of the ride, newest biggest, fading over 2.2 s of ride time.
	const auto& Feed = Session.GetMoments();
	float Y = Canvas->ClipY * 0.44f;
	const float X = 30.0f * UiScale;
	int32 Shown = 0;
	for (auto It = Feed.rbegin(); It != Feed.rend() && Shown < 5; ++It)
	{
		const double Age = Now - It->sim_time_s;
		if (Age > 2.2 || Age < -0.01)
		{
			continue;
		}
		const float Alpha = FMath::Clamp(1.0f - static_cast<float>(Age / 2.2), 0.15f, 1.0f);
		FLinearColor Col = MomentColor(It->kind);
		Col.A = Alpha;
		const float Scale = (Shown == 0 ? 1.45f : 1.1f) * UiScale;
		const FString Text = UTF8_TO_TCHAR(It->text.c_str());
		float W = 0.0f;
		float H = 0.0f;
		GetTextSize(Text, W, H, MedFont, Scale);
		DrawRect(FLinearColor(0.02f, 0.03f, 0.04f, 0.55f * Alpha), X - 8.0f * UiScale, Y - 2.0f * UiScale, W + 16.0f * UiScale, H + 4.0f * UiScale);
		DrawText(Text, Col, X, Y, MedFont, Scale);
		Y += H + 6.0f * UiScale;
		++Shown;
	}

	// 2. Beat strip above the prompt: landing pulse (the spur window glows), spur count, live marks.
	const R8::Rules::RideEvaluationResult& Live = Session.GetLastEvaluation();
	const double Touch = Session.GetLastFrontTouchdownSeconds();
	const double Since = Touch >= 0.0 ? Now - Touch : 99.0;
	const float StripY = Canvas->ClipY - 92.0f * UiScale;
	const float Box = 26.0f * UiScale;
	const float CenterX = Canvas->ClipX * 0.5f;

	FString Marks = FString::Printf(TEXT("JUDGES   BULL %.1f   RIDER ~%.1f"), Live.bull_points, Live.breakdown.projected_rider_points);
	const FString Spurs = FString::Printf(TEXT("SPURS %u / %u ON BEAT"), Live.breakdown.spurs_on_time, Live.breakdown.spurs_total);
	float MW = 0.0f, MH = 0.0f, SW = 0.0f, SH = 0.0f;
	GetTextSize(Marks, MW, MH, SmallFont, 1.1f * UiScale);
	GetTextSize(Spurs, SW, SH, SmallFont, 1.1f * UiScale);
	const float Gap = 22.0f * UiScale;
	const float TotalW = Box + Gap + SW + Gap + MW;
	float SX = CenterX - TotalW * 0.5f;
	DrawRect(kPanel, SX - 12.0f * UiScale, StripY - 6.0f * UiScale, TotalW + 24.0f * UiScale, Box + 12.0f * UiScale);

	// Pulse: bright inside the spur window just after a landing, fading over 0.4 s.
	const bool bInWindow = Since <= R8::Rules::ScoringV2::kSpurLagWindowS;
	const float Glow = FMath::Clamp(1.0f - static_cast<float>(Since / 0.4), 0.0f, 1.0f);
	FLinearColor Pulse = bInWindow ? kOk : kCyan;
	Pulse.A = 0.25f + 0.75f * Glow;
	const float Grow = Box * 0.25f * Glow;
	DrawRect(kTrack, SX, StripY, Box, Box);
	DrawRect(Pulse, SX - Grow * 0.5f, StripY - Grow * 0.5f, Box + Grow, Box + Grow);
	DrawText(TEXT("LAND"), FLinearColor(0.02f, 0.02f, 0.02f, 0.9f), SX + 1.0f * UiScale, StripY + Box * 0.28f, SmallFont, 0.62f * UiScale);
	SX += Box + Gap;
	DrawText(Spurs, Live.breakdown.spurs_total > 0 ? kOk : kDim, SX, StripY + (Box - SH) * 0.5f, SmallFont, 1.1f * UiScale);
	SX += SW + Gap;
	DrawText(Marks, kWarn, SX, StripY + (Box - MH) * 0.5f, SmallFont, 1.1f * UiScale);

	// Event Night: the score to beat, against the ride's live pace.
	if (Session.GetExperienceMode() == ER8ExperienceMode::EventNight && Session.GetEventNight().IsStarted())
	{
		const R8::Sim::R8EventNight::LeadTarget Target = Session.GetEventNight().PlayerLeadTarget();
		const double Pace = Live.bull_points + Live.breakdown.projected_rider_points;
		FString Goal;
		FLinearColor GoalCol = kWarn;
		if (!Live.is_unassisted_competitive)
		{
			Goal = TEXT("EXHIBITION RIDE (assisted): no score counts");
			GoalCol = kDim;
		}
		else if (!Target.can_lead)
		{
			Goal = TEXT("STAY ON: A RIDE KEEPS YOU IN IT");
		}
		else if (Target.any_ride_leads)
		{
			Goal = TEXT("STAY ON AND YOU LEAD");
			GoalCol = kOk;
		}
		else
		{
			Goal = FString::Printf(TEXT("TO LEAD %.1f"), Target.points_needed);
			GoalCol = Pace >= Target.points_needed ? kOk : kWarn;
		}
		// The cut round: the short-go line matters more than the lead when the lead is out of reach.
		const R8::Sim::R8EventNight::LeadTarget Cut = Session.GetEventNight().PlayerCutTarget();
		const bool bPointsGoal = Live.is_unassisted_competitive && Target.can_lead && !Target.any_ride_leads;
		if (Live.is_unassisted_competitive && Cut.can_lead && !Cut.any_ride_leads &&
			(!bPointsGoal || Pace < Target.points_needed))
		{
			const FString CutText = FString::Printf(TEXT("SHORT GO %.1f"), Cut.points_needed);
			Goal = bPointsGoal ? Goal + TEXT("   •   ") + CutText : CutText;
			GoalCol = Pace >= Cut.points_needed ? (bPointsGoal ? kWarn : kOk) : kBad;
		}
		if (Live.is_unassisted_competitive && (bPointsGoal || (Cut.can_lead && !Cut.any_ride_leads)))
		{
			Goal += FString::Printf(TEXT("   •   ON PACE %.1f"), Pace);
		}
		UFont* MedFont2 = GEngine->GetMediumFont();
		float GW = 0.0f, GH = 0.0f;
		GetTextSize(Goal, GW, GH, MedFont2, 1.25f * UiScale);
		const float GY = StripY - GH - 16.0f * UiScale;
		DrawRect(kPanel, CenterX - GW * 0.5f - 12.0f * UiScale, GY - 3.0f * UiScale, GW + 24.0f * UiScale, GH + 6.0f * UiScale);
		DrawText(Goal, GoalCol, CenterX - GW * 0.5f, GY, MedFont2, 1.25f * UiScale);
	}
}

float AR8RideHUD::DrawCardRow(float X, float Y, float W, const FString& Label, float Fraction, const FString& Value, const FLinearColor& Fill)
{
	UFont* SmallFont = GEngine->GetSmallFont();
	const float S = 1.0f * UiScale;
	DrawText(Label, kDim, X, Y, SmallFont, S);
	const float BarX = X + 96.0f * UiScale;
	const float BarW = W - 96.0f * UiScale - 70.0f * UiScale;
	const float BarH = 7.0f * UiScale;
	const float BarY = Y + 5.0f * UiScale;
	DrawRect(kTrack, BarX, BarY, BarW, BarH);
	DrawRect(Fill, BarX, BarY, BarW * FMath::Clamp(Fraction, 0.0f, 1.0f), BarH);
	DrawText(Value, kText, BarX + BarW + 8.0f * UiScale, Y, SmallFont, S);
	return Y + 17.0f * UiScale;
}

float AR8RideHUD::DrawWrapped(const FString& Text, float X, float Y, float MaxW, const FLinearColor& Color, UFont* Font, float Scale)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	float W = 0.0f;
	float H = 0.0f;
	for (const FString& Word : Words)
	{
		const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		GetTextSize(Candidate, W, H, Font, Scale);
		if (W > MaxW && !Line.IsEmpty())
		{
			DrawText(Line, Color, X, Y, Font, Scale);
			GetTextSize(Line, W, H, Font, Scale);
			Y += H + 2.0f * UiScale;
			Line = Word;
		}
		else
		{
			Line = Candidate;
		}
	}
	if (!Line.IsEmpty())
	{
		DrawText(Line, Color, X, Y, Font, Scale);
		GetTextSize(Line, W, H, Font, Scale);
		Y += H + 2.0f * UiScale;
	}
	return Y;
}

void AR8RideHUD::DrawJudgeCard(const UR8RideSessionComponent& Session)
{
	const R8::Rules::RideEvaluationResult& Eval = Session.GetLastEvaluation();
	if (!Eval.completed)
	{
		return;
	}
	const R8::Rules::ScoreBreakdown& C = Eval.breakdown;
	UFont* MedFont = GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();
	const float W = 470.0f * UiScale;
	const float X = 20.0f * UiScale;
	const float Top = Canvas->ClipY * 0.42f;
	const float Pad = 12.0f * UiScale;
	const float H = 330.0f * UiScale;
	DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.88f), X, Top, W, H);

	float Y = Top + Pad;
	const float IX = X + Pad;
	const float IW = W - Pad * 2.0f;
	DrawText(TEXT("JUDGE'S CARD  (RANK8_STANDARD v2, approx.)"), kWarn, IX, Y, MedFont, 0.9f * UiScale);
	Y += 24.0f * UiScale;

	DrawText(FString::Printf(TEXT("BULL  %.1f / 50"), Eval.bull_points), kText, IX, Y, SmallFont, 1.05f * UiScale);
	Y += 18.0f * UiScale;
	Y = DrawCardRow(IX, Y, IW, TEXT("Kick"), C.kick, FString::Printf(TEXT("%.0f%%"), 100.0 * C.kick), kCyan);
	Y = DrawCardRow(IX, Y, IW, TEXT("Lift"), C.lift, FString::Printf(TEXT("%.0f%%"), 100.0 * C.lift), kCyan);
	Y = DrawCardRow(IX, Y, IW, TEXT("Spin"), C.spin, FString::Printf(TEXT("%.0f%%"), 100.0 * C.spin), kCyan);
	Y = DrawCardRow(IX, Y, IW, TEXT("Power"), C.power, FString::Printf(TEXT("%.0f%%"), 100.0 * C.power), kCyan);
	Y = DrawCardRow(IX, Y, IW, TEXT("Variety"), C.variety, FString::Printf(TEXT("%.0f%%"), 100.0 * C.variety), kCyan);
	Y += 4.0f * UiScale;

	const FString RiderHead = Eval.has_rider_score
		? FString::Printf(TEXT("RIDER  %.1f / 50%s"), Eval.rider_points, C.rider_capped_by_bull ? TEXT("   (capped: bull + 2.5)") : TEXT(""))
		: FString(TEXT("RIDER  no score (no qualified ride) — how it was going:"));
	DrawText(RiderHead, Eval.has_rider_score ? kText : kDim, IX, Y, SmallFont, 1.05f * UiScale);
	Y += 18.0f * UiScale;
	Y = DrawCardRow(IX, Y, IW, TEXT("Control"), C.control, FString::Printf(TEXT("%.0f%%"), 100.0 * C.control), kOk);
	Y = DrawCardRow(IX, Y, IW, TEXT("Composure"), C.composure, FString::Printf(TEXT("%.0f%%"), 100.0 * C.composure), kOk);
	Y = DrawCardRow(IX, Y, IW, TEXT("Rhythm"), C.rhythm, FString::Printf(TEXT("%.0f%%"), 100.0 * C.rhythm), kOk);
	Y = DrawCardRow(IX, Y, IW, TEXT("Poise"), C.poise, FString::Printf(TEXT("%.0f%%"), 100.0 * C.poise), kOk);
	Y += 2.0f * UiScale;
	DrawText(FString::Printf(TEXT("Spurs %u/%u on beat  •  %u landings  •  near the edge %.0f%%  •  saves %u"),
				 C.spurs_on_time, C.spurs_total, C.front_touchdowns, 100.0 * C.edge_fraction, C.saves),
		kDim, IX, Y, SmallFont, 0.98f * UiScale);
	Y += 22.0f * UiScale;

	const FString Tip = UTF8_TO_TCHAR(R8::Rules::R8RulesEvaluator::CoachingTip(Eval).c_str());
	if (!Tip.IsEmpty())
	{
		DrawWrapped(FString(TEXT("TIP: ")) + Tip, IX, Y, IW, kCyan, SmallFont, 1.02f * UiScale);
	}
}

void AR8RideHUD::DrawEventNightBoard(const AR8RideGameMode& RideGM, const UR8RideSessionComponent& Session, float TopY)
{
	const R8::Sim::R8EventNight& Event = Session.GetEventNight();
	if (!Event.IsStarted())
	{
		return;
	}

	UFont* MedFont = GEngine->GetMediumFont();
	UFont* SmallFont = GEngine->GetSmallFont();
	const float S = 1.02f * UiScale;
	const float RowH = 19.0f * UiScale;
	const float CardW = 470.0f * UiScale;
	const float X = Canvas->ClipX - CardW - 20.0f * UiScale;
	const float Pad = 12.0f * UiScale;
	const auto& Entrants = Event.Entrants();
	const auto& Bulls = Event.Bulls();
	const std::size_t Round = Event.CurrentRound();
	const bool bShowRound = Event.RoundResolved() || Event.IsFinished();
	const std::size_t ShownRound = Event.IsFinished() ? Event.RoundCount() - 1 : Round;
	// Results come in from the fence: riders after the player post one at a time.
	const std::size_t Revealed = Session.GetEventRevealedRiders();
	const bool bRevealing = bShowRound && Session.IsEventRevealing();
	const std::vector<std::size_t> RoundOrder = bShowRound ? Event.RoundRankingAfterRiders(Revealed) : std::vector<std::size_t>{};
	const std::vector<std::size_t> Order = Event.StandingsAfterRiders(Revealed);
	const std::vector<R8::Sim::EventEntrant> Posted = Event.EntrantsAfterRiders(Revealed);
	const std::size_t JustPosted = bRevealing && Revealed > 0 ? Event.RidingOrder()[Revealed - 1] : Entrants.size();

	const bool bPreRide = !bShowRound && Event.PlayerRidesCurrentRound();
	const float Rows = static_cast<float>(RoundOrder.size() + Order.size()) + 5.5f + (bRevealing ? 1.2f : 0.0f) +
		(bPreRide ? static_cast<float>(Event.RidingOrder().size()) + 3.6f + (Event.IsCutRound() ? 1.0f : 0.0f) : 0.0f);
	const float CardH = Rows * RowH + Pad * 2.0f + 8.0f * UiScale;
	DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.88f), X, TopY, CardW, CardH);

	float Y = TopY + Pad;
	const FString Title = Event.IsFinished()
		? FString::Printf(TEXT("EVENT NIGHT #%d — FINAL STANDINGS"), Session.GetEventNightNumber())
		: FString::Printf(TEXT("EVENT NIGHT #%d — %s"), Session.GetEventNightNumber(),
			  UTF8_TO_TCHAR(Event.Round(Round).label.c_str()));
	DrawText(Title, kWarn, X + Pad, Y, MedFont, 0.95f * UiScale);
	Y += RowH * 1.4f;

	auto RideCell = [&Bulls](const R8::Sim::EventRideResult& Ride) {
		const FString Bull = UTF8_TO_TCHAR(Bulls[Ride.bull_index].display_name.c_str());
		if (Ride.Counts())
		{
			return FString::Printf(TEXT("%-11s %5.1f"), *Bull, Ride.total_points);
		}
		if (Ride.assisted && Ride.qualified)
		{
			return FString::Printf(TEXT("%-11s  EXH"), *Bull);
		}
		return FString::Printf(TEXT("%-11s %4.2fs NS"), *Bull, Ride.time_s);
	};

	if (bShowRound)
	{
		DrawText(FString::Printf(TEXT("%s RESULTS"), UTF8_TO_TCHAR(Event.Round(ShownRound).label.c_str())),
			kDim, X + Pad, Y, SmallFont, S);
		Y += RowH;
		for (std::size_t I : RoundOrder)
		{
			const auto& E = Entrants[I];
			const auto& Ride = E.rides[ShownRound];
			const FString Line = FString::Printf(TEXT("%-16s %s"), UTF8_TO_TCHAR(E.name.c_str()), *RideCell(Ride));
			if (I == JustPosted)
			{
				DrawRect(FLinearColor(0.95f, 0.75f, 0.25f, 0.16f), X + Pad - 4.0f * UiScale, Y - 1.0f * UiScale, CardW - Pad * 2.0f + 8.0f * UiScale, RowH);
			}
			DrawText(Line, E.is_player ? kCyan : (I == JustPosted ? kWarn : (Ride.Counts() ? kOk : kText)), X + Pad, Y, SmallFont, S);
			Y += RowH;
		}
		if (bRevealing)
		{
			const std::size_t Next = Event.RidingOrder()[Revealed];
			const auto& Ride = Entrants[Next].rides[ShownRound];
			const FString Chute = FString::Printf(TEXT("IN THE CHUTE: %s on %s   (%d to come)"),
				UTF8_TO_TCHAR(Entrants[Next].name.c_str()), UTF8_TO_TCHAR(Bulls[Ride.bull_index].display_name.c_str()),
				static_cast<int32>(Event.RidingOrder().size() - Revealed));
			DrawText(Chute, kCyan, X + Pad, Y + RowH * 0.2f, SmallFont, S);
			Y += RowH * 1.2f;
		}
		Y += RowH * 0.5f;
	}
	else if (Event.PlayerRidesCurrentRound())
	{
		const FString Draw = FString::Printf(TEXT("YOUR DRAW: %s  (seed %llu)"),
			UTF8_TO_TCHAR(Event.PlayerDrawBull().display_name.c_str()),
			static_cast<unsigned long long>(Event.PlayerDrawSeed()));
		DrawText(Draw, kCyan, X + Pad, Y, SmallFont, S);
		Y += RowH * 1.2f;

		DrawText(TEXT("RIDING ORDER"), kDim, X + Pad, Y, SmallFont, S);
		Y += RowH;
		const auto& RideOrder = Event.RidingOrder();
		for (std::size_t I = 0; I < RideOrder.size(); ++I)
		{
			const auto& E = Entrants[RideOrder[I]];
			FString Line;
			FLinearColor Col = kDim;
			if (E.is_player)
			{
				Line = FString::Printf(TEXT("%d. > YOU"), static_cast<int32>(I) + 1);
				Col = kCyan;
			}
			else if (I < Event.RiddenCount())
			{
				Line = FString::Printf(TEXT("%d. %-16s %s"), static_cast<int32>(I) + 1, UTF8_TO_TCHAR(E.name.c_str()), *RideCell(E.rides[Round]));
				Col = E.rides[Round].Counts() ? kOk : kText;
			}
			else
			{
				Line = FString::Printf(TEXT("%d. %-16s (rides after you)"), static_cast<int32>(I) + 1, UTF8_TO_TCHAR(E.name.c_str()));
			}
			DrawText(Line, Col, X + Pad, Y, SmallFont, S);
			Y += RowH;
		}

		const R8::Sim::R8EventNight::LeadTarget Target = Event.PlayerLeadTarget();
		const FString Chasing = UTF8_TO_TCHAR(Entrants[Target.leader].name.c_str());
		FString Goal;
		if (Session.IsDeclaringAssist())
		{
			Goal = TEXT("ASSIST ON: this ride is an exhibition and will not count");
		}
		else if (!Target.can_lead)
		{
			Goal = FString::Printf(TEXT("%s is out of reach this round: a qualified ride keeps you in it"), *Chasing);
		}
		else if (Target.any_ride_leads)
		{
			Goal = TEXT("ANY QUALIFIED RIDE TAKES THE LEAD");
		}
		else
		{
			Goal = FString::Printf(TEXT("TO LEAD: %.1f  (passing %s)"), Target.points_needed, *Chasing);
		}
		DrawText(Goal, kWarn, X + Pad, Y, SmallFont, 1.08f * UiScale);
		if (Event.IsCutRound() && !Session.IsDeclaringAssist())
		{
			Y += RowH;
			const R8::Sim::R8EventNight::LeadTarget Cut = Event.PlayerCutTarget();
			FString CutLine;
			FLinearColor CutCol = kCyan;
			if (!Cut.can_lead)
			{
				CutLine = TEXT("SHORT GO: out of reach on one ride");
				CutCol = kBad;
			}
			else if (Cut.any_ride_leads)
			{
				CutLine = TEXT("SHORT GO: any qualified ride puts you in (so far)");
				CutCol = kOk;
			}
			else
			{
				CutLine = FString::Printf(TEXT("SHORT GO: %.1f to pass %s (so far)"), Cut.points_needed,
					UTF8_TO_TCHAR(Entrants[Cut.leader].name.c_str()));
			}
			DrawText(CutLine, CutCol, X + Pad, Y, SmallFont, 1.08f * UiScale);
		}
		Y += RowH * 1.4f;
	}

	const bool bCutLine = !Event.IsFinished() && Round + 1 < Event.RoundCount() && Event.Round(Round + 1).short_go;
	DrawText(TEXT("STANDINGS                 RIDES     POINTS"), kDim, X + Pad, Y, SmallFont, S);
	Y += RowH;
	for (std::size_t P = 0; P < Order.size(); ++P)
	{
		const auto& E = Posted[Order[P]];
		const FString Line = FString::Printf(TEXT("%d. %-18s %3d   %8.1f"),
			static_cast<int32>(P) + 1, UTF8_TO_TCHAR(E.name.c_str()), E.QualifiedRides(), E.Aggregate());
		const FLinearColor Col = E.is_player ? kCyan : (P == 0 ? kWarn : kText);
		DrawText(Line, Col, X + Pad, Y, SmallFont, S);
		Y += RowH;
		if (bCutLine && P + 1 == Event.Config().short_go_size)
		{
			DrawRect(kWarn, X + Pad, Y - 2.0f * UiScale, CardW - Pad * 2.0f, 1.5f * UiScale);
		}
	}
	Y += RowH * 0.3f;

	FString Footer;
	if (bRevealing)
	{
		Footer = TEXT("Enter/(A): show all results");
	}
	else if (Event.IsFinished())
	{
		Footer = TEXT("Enter/(A): start a new Event Night");
	}
	else if (!Event.PlayerRidesCurrentRound())
	{
		Footer = TEXT("You missed the short-go cut.  Enter/(A): final standings");
	}
	else if (Event.RoundResolved())
	{
		Footer = TEXT("Enter/(A): next round");
	}
	else
	{
		Footer = bCutLine ? TEXT("Top 4 after this round make the short go") : TEXT("Wrap the rope and nod when ready");
	}
	DrawText(Footer, kDim, X + Pad, Y, SmallFont, S);
}

void AR8RideHUD::DrawPromptLine(const AR8RideGameMode& RideGM, const UR8ReplaySubsystem* Replay)
{
	FString Prompt;
	switch (RideGM.GetRidePhase())
	{
	case ER8RidePhase::PreRideChute:
	{
		bool bWrapped = false;
		if (const UR8RideSessionComponent* S = RideGM.GetRideSession(); S && S->RiderCharacter && S->RiderCharacter->GetInputSampler())
		{
			bWrapped = S->RiderCharacter->GetInputSampler()->GetSampledInput().GripRequest > 0.15f;
		}
		const UR8RideSessionComponent* PromptSession = RideGM.GetRideSession();
		if (PromptSession && !PromptSession->CanStartRide())
		{
			Prompt = TEXT("Enter/(A) Continue   M Mode   B Book   C Cam");
		}
		else if (PromptSession && PromptSession->IsDrawLocked())
		{
			Prompt = bWrapped
				? TEXT("ROPE WRAPPED — Enter/(A) Release Gate!   M Mode   G Preset   B Book   C Cam")
				: TEXT("Hold Grip (RT/RMB/R-Shift/F) to wrap, then Enter/(A) Nod   M Mode   G Preset   B Book");
		}
		else
		{
			Prompt = bWrapped
				? TEXT("ROPE WRAPPED — Enter/(A) Release Gate!   M Mode   [ / ] Bull   N/(X) Seed   G Preset   B Book   C Cam")
				: TEXT("Hold Grip (RT/RMB/R-Shift/F) to wrap, then Enter/(A) Nod   M Mode   [ / ] Bull   G Preset   B Book");
		}
		break;
	}
	case ER8RidePhase::ActiveRide:
		Prompt = TEXT("HOLD Grip RT/F!   Pelvis WASD/L-Stick   Arm Arrows/R-Stick   Squeeze: hold Space/LT   SPUR: re-tap Space/LT as the front feet LAND");
		break;
	case ER8RidePhase::QualifiedHorn:
	case ER8RidePhase::BuckOff:
		if (Replay && Replay->IsInReplayReview())
		{
			Prompt = TEXT("Tab/(RB) Play/Pause   V/(LB) Speed   [ / ] Scrub   1-3 Bookmarks   F3 Vectors   Enter/(A) Next/Retry   R/(B) Chute");
		}
		else if (RideGM.GetRideSession() && RideGM.GetRideSession()->IsDrawLocked())
		{
			Prompt = TEXT("Tab/(RB) Watch Replay   1-3 Peak Moments   Enter/(A) Continue   B Bull Book   R/(B) Chute");
		}
		else
		{
			Prompt = TEXT("Tab/(RB) Watch Replay   1-3 Peak Moments   Enter/(A) Next/Retry   N/(X) New Seed   B Bull Book   R/(B) Chute");
		}
		break;
	default:
		break;
	}

	if (Prompt.IsEmpty())
	{
		return;
	}

	UFont* Font = GEngine->GetSmallFont();
	const float Scale = 1.12f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Prompt, W, H, Font, Scale);
	const float PromptX = Canvas->ClipX * 0.5f - W * 0.5f;
	const float PromptY = Canvas->ClipY - H - 18.0f * UiScale;
	const float Pad = 10.0f * UiScale;
	DrawRect(kPanel, PromptX - Pad, PromptY - Pad * 0.5f, W + Pad * 2.0f, H + Pad);
	DrawText(Prompt, kText, PromptX, PromptY, Font, Scale);
}

float AR8RideHUD::DrawBar(float X, float Y, const FString& Label, const FString& ValueText, float Fraction, const FLinearColor& FillColor)
{
	UFont* Font = GEngine->GetSmallFont();
	const float TextScale = 1.08f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Label, W, H, Font, TextScale);

	DrawText(Label, kDim, X, Y, Font, TextScale);
	DrawText(ValueText, kText, X + 112.0f * UiScale, Y, Font, TextScale);
	Y += H + 2.0f * UiScale;

	const float BarW = 290.0f * UiScale;
	const float BarH = 8.0f * UiScale;
	DrawRect(kTrack, X, Y, BarW, BarH);
	DrawRect(FillColor, X, Y, BarW * FMath::Clamp(Fraction, 0.0f, 1.0f), BarH);
	return Y + BarH + 7.0f * UiScale;
}

void AR8RideHUD::DrawTelemetryPanel(
	const AR8RideGameMode& RideGM,
	const UR8RideSessionComponent& Session,
	const UR8ReplaySubsystem* Replay)
{
	const R8::Dynamics::RiderBodyParams Body{};
	const double FallAngleRad = Body.fall_angle_rad;
	const double MaxGripN = R8::Rider::RiderControlParams{}.max_grip_capacity_n;

	FR8ReplayFrame ReplayFrame;
	const bool bShowingReplay = Replay && Replay->IsInReplayReview() && Replay->GetCurrentDisplayFrame(ReplayFrame);

	const R8::Core::RideState& LiveState = Session.GetRideState();
	const int64 Tick = bShowingReplay ? ReplayFrame.Tick : Session.GetCurrentTick();
	const double GripLoad = bShowingReplay ? ReplayFrame.GripLoadN : LiveState.grip_load_n;
	const double RawCap = bShowingReplay ? ReplayFrame.GripCapacityN : LiveState.grip_capacity_n;
	const double CapacityN = RawCap > 0.0 ? RawCap : MaxGripN;
	const double LeanRad = bShowingReplay ? static_cast<double>(ReplayFrame.RiderPelvisLeanRad) : LiveState.balance_error_rad;
	const double PitchRad = bShowingReplay ? static_cast<double>(ReplayFrame.RiderPelvisPitchRad) : LiveState.balance_pitch_rad;
	const double FreeArmRad = bShowingReplay ? static_cast<double>(ReplayFrame.RiderFreeArmRad) : LiveState.free_arm_elevation_rad;
	const double BullHeightM = bShowingReplay ? ReplayFrame.BullHeightMeters : LiveState.bull.position_m.value.z;
	const int32 HoovesOnDirt = bShowingReplay ? ReplayFrame.HoofContactCount : static_cast<int32>(LiveState.hoof_contact_count);
	const bool bHandAttached = bShowingReplay ? ReplayFrame.bHandAttached : LiveState.riding_hand_attached;
	const FName BullAct = bShowingReplay ? ReplayFrame.BullActionName : Session.GetLastBullActionName();

	const float X = 24.0f * UiScale;
	float Y = (bShowingReplay ? 78.0f : 24.0f) * UiScale;
	const float PanelW = 342.0f * UiScale;
	const float PanelH = 442.0f * UiScale;
	DrawRect(kPanel, X - 12.0f * UiScale, Y - 12.0f * UiScale, PanelW, PanelH);

	UFont* Font = GEngine->GetSmallFont();
	const float TextScale = 1.08f * UiScale;
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(TEXT("Ag"), W, H, Font, TextScale);
	const float Line = H + 4.0f * UiScale;

	DrawText(bShowingReplay ? TEXT("REPLAY TELEMETRY  (F1)") : TEXT("RIDE LAB TELEMETRY  (F1)"),
		bShowingReplay ? kWarn : kText, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("tick %lld @ %d Hz   bull: %s"),
		Tick, Session.TargetSimulationHz, *Session.BullProfileId), kDim, X, Y, Font, TextScale);
	Y += Line + 5.0f * UiScale;

	const float GripFrac = static_cast<float>(GripLoad / FMath::Max(1.0, CapacityN));
	Y = DrawBar(X, Y, TEXT("Grip load"),
		FString::Printf(TEXT("%4.0f / %4.0f N"), GripLoad, CapacityN),
		GripFrac, RiskColor(GripFrac));

	const float LeanFrac = static_cast<float>(FMath::Abs(LeanRad) / FallAngleRad);
	Y = DrawBar(X, Y, TEXT("Lean"),
		FString::Printf(TEXT("%+5.1f deg  (limit %.0f)"),
			FMath::RadiansToDegrees(LeanRad), FMath::RadiansToDegrees(FallAngleRad)),
		LeanFrac, RiskColor(LeanFrac));

	const double PitchLimit = PitchRad >= 0.0 ? Body.fall_pitch_forward_rad : Body.fall_pitch_back_rad;
	const float PitchFrac = static_cast<float>(FMath::Abs(PitchRad) / PitchLimit);
	Y = DrawBar(X, Y, TEXT("Fore / aft"),
		FString::Printf(TEXT("%+5.1f deg %s (limit %.0f)"),
			FMath::RadiansToDegrees(PitchRad), PitchRad >= 0.0 ? TEXT("fwd") : TEXT("back"), FMath::RadiansToDegrees(PitchLimit)),
		PitchFrac, RiskColor(PitchFrac));

	const float SlapRisk = FMath::Clamp(static_cast<float>((0.50 - FreeArmRad) / 0.65), 0.0f, 1.0f);
	Y = DrawBar(X, Y, TEXT("Free arm"),
		FString::Printf(TEXT("%+5.1f deg  %s"),
			FMath::RadiansToDegrees(FreeArmRad), FreeArmRad <= 0.0 ? TEXT("SLAP RISK") : TEXT("poised")),
		1.0f - SlapRisk, RiskColor(SlapRisk));

	DrawText(TEXT("Bull state"), kDim, X, Y, Font, TextScale);
	DrawText(FString::Printf(TEXT("%s  (%d/4 hooves, %.2fm)"), *BullAct.ToString(), HoovesOnDirt, BullHeightM),
		kCyan, X + 96.0f * UiScale, Y, Font, TextScale);
	Y += Line;

	const bool bInChute = !bShowingReplay && RideGM.GetRidePhase() == ER8RidePhase::PreRideChute;
	bool bChuteWrapped = false;
	if (bInChute && Session.RiderCharacter && Session.RiderCharacter->GetInputSampler())
	{
		bChuteWrapped = Session.RiderCharacter->GetInputSampler()->GetSampledInput().GripRequest > 0.15f;
	}

	DrawText(TEXT("Riding hand"), kDim, X, Y, Font, TextScale);
	if (bInChute)
	{
		DrawText(bChuteWrapped ? TEXT("WRAPPED (ready to nod)") : TEXT("OPEN (hold grip to wrap)"),
			bChuteWrapped ? kOk : kWarn, X + 96.0f * UiScale, Y, Font, TextScale);
	}
	else
	{
		DrawText(bHandAttached ? TEXT("on the rope") : TEXT("RELEASED"),
			bHandAttached ? kOk : kBad, X + 96.0f * UiScale, Y, Font, TextScale);
	}
	Y += Line + 5.0f * UiScale;

	float InLat = 0.0f, InFore = 0.0f, InTwist = 0.0f, InExt = 0.0f, InLegs = 0.0f, InGrip = 0.0f;
	if (bShowingReplay)
	{
		InLat = ReplayFrame.InputPelvisLateral;
		InFore = ReplayFrame.InputPelvisForeAft;
		InTwist = ReplayFrame.InputTorsoTwist;
		InExt = ReplayFrame.InputTorsoExtension;
		InLegs = ReplayFrame.InputLegSqueeze;
		InGrip = ReplayFrame.InputGripRequest;
	}
	else
	{
		const AR8RiderCharacter* Rider = Session.RiderCharacter;
		const UR8InputSampler* Sampler = Rider ? Rider->GetInputSampler() : nullptr;
		if (!Sampler)
		{
			DrawText(TEXT("No rider wired into the session"), kWarn, X, Y, Font, TextScale);
			return;
		}
		const FR8SampledRideInput In = Sampler->GetSampledInput();
		InLat = In.PelvisLateral;
		InFore = In.PelvisForeAft;
		InTwist = In.TorsoTwist;
		InExt = In.TorsoExtension;
		InLegs = In.LegSqueeze;
		InGrip = In.GripRequest;
	}

	DrawText(bShowingReplay ? TEXT("RECORDED INPUT") : TEXT("LIVE INPUT"), kText, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("pelvis  %+.2f lat   %+.2f fore"), InLat, InFore), kDim, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("arm/tw  %+.2f twist %+.2f poise"), InTwist, InExt), kDim, X, Y, Font, TextScale);
	Y += Line;
	DrawText(FString::Printf(TEXT("legs    %.2f   grip %.2f%s"),
		InLegs, InGrip, Session.IsStabilityFocusHeld() ? TEXT("  [FOCUS]") : TEXT("")),
		InGrip <= 0.05f ? kBad : kDim, X, Y, Font, TextScale);
}

void AR8RideHUD::DrawOscilloscopeChart(
	const UR8RideSessionComponent& Session,
	const UR8ReplaySubsystem* Replay)
{
	if (!Replay)
	{
		return;
	}
	const TArray<FR8ReplayFrame>& Frames = Replay->GetFrames();
	if (Frames.Num() < 2)
	{
		return;
	}

	const bool bReplayView = Replay->IsInReplayReview();
	const float ChartW = 360.0f * UiScale;
	const float ChartH = 130.0f * UiScale;
	const float X0 = Canvas->ClipX - ChartW - 24.0f * UiScale;
	const float Y0 = Canvas->ClipY - ChartH - (bReplayView ? 82.0f : 68.0f) * UiScale;
	const float MidY = Y0 + ChartH * 0.5f;
	const float HalfAmp = ChartH * 0.42f;

	DrawRect(kPanel, X0 - 8.0f * UiScale, Y0 - 22.0f * UiScale, ChartW + 16.0f * UiScale, ChartH + 30.0f * UiScale);
	DrawText(TEXT("BALANCE TRACE (F2)   cyan=lean   amber=fore/aft"),
		kDim, X0, Y0 - 18.0f * UiScale, GEngine->GetSmallFont(), 0.95f * UiScale);

	DrawLine(X0, MidY, X0 + ChartW, MidY, FLinearColor(0.45f, 0.45f, 0.45f, 0.7f), 1.0f);
	DrawLine(X0, MidY - HalfAmp, X0 + ChartW, MidY - HalfAmp, FLinearColor(0.85f, 0.22f, 0.18f, 0.55f), 1.0f);
	DrawLine(X0, MidY + HalfAmp, X0 + ChartW, MidY + HalfAmp, FLinearColor(0.85f, 0.22f, 0.18f, 0.55f), 1.0f);

	const R8::Dynamics::RiderBodyParams Body{};
	const int32 Total = Frames.Num();
	const int32 StartIdx = bReplayView ? 0 : FMath::Max(0, Total - 480);
	const int32 Span = FMath::Max(1, Total - 1 - StartIdx);

	auto XForIndex = [&](int32 Idx) -> float {
		return X0 + ChartW * (static_cast<float>(Idx - StartIdx) / static_cast<float>(Span));
	};

	const int32 Stride = FMath::Max(1, Span / 180);
	for (int32 i = StartIdx; i + Stride < Total; i += Stride)
	{
		const int32 j = FMath::Min(Total - 1, i + Stride);
		const float X1 = XForIndex(i);
		const float X2 = XForIndex(j);

		const float L1 = FMath::Clamp(Frames[i].RiderPelvisLeanRad / static_cast<float>(Body.fall_angle_rad), -1.15f, 1.15f);
		const float L2 = FMath::Clamp(Frames[j].RiderPelvisLeanRad / static_cast<float>(Body.fall_angle_rad), -1.15f, 1.15f);
		DrawLine(X1, MidY - L1 * HalfAmp, X2, MidY - L2 * HalfAmp, kCyan, 1.6f);

		const float P1 = FMath::Clamp(Frames[i].RiderPelvisPitchRad / static_cast<float>(Body.fall_pitch_forward_rad), -1.15f, 1.15f);
		const float P2 = FMath::Clamp(Frames[j].RiderPelvisPitchRad / static_cast<float>(Body.fall_pitch_forward_rad), -1.15f, 1.15f);
		DrawLine(X1, MidY - P1 * HalfAmp, X2, MidY - P2 * HalfAmp, kWarn, 1.6f);
	}

	if (bReplayView)
	{
		for (const auto& Moment : Session.GetTopMoments())
		{
			const int32 TickIdx = FMath::Clamp(static_cast<int32>(Moment.tick) - 1, 0, Total - 1);
			const float BX = XForIndex(TickIdx);
			DrawLine(BX, Y0, BX, Y0 + ChartH, FLinearColor(0.95f, 0.35f, 0.85f, 0.65f), 1.2f);
		}
		FR8ReplayFrame Cur;
		if (Replay->GetCurrentDisplayFrame(Cur))
		{
			const int32 CurIdx = FMath::Clamp(static_cast<int32>(Cur.Tick) - 1, 0, Total - 1);
			const float PX = XForIndex(CurIdx);
			DrawLine(PX, Y0, PX, Y0 + ChartH, kText, 2.0f);
		}
	}
}
