// RANK//8 — Authoritative UE-side ride session component

#include "Modes/R8RideSessionComponent.h"
#include "Core/R8CoordinateAdapters.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Modes/R8ArenaDirector.h"
#include "Modes/R8RideGameMode.h"
#include "Presentation/R8BullActor.h"
#include "Presentation/R8BullProfileData.h"
#include "Presentation/R8InputSampler.h"
#include "Presentation/R8RiderCharacter.h"
#include "Presentation/R8RodeoAudioComponent.h"
#include "Presentation/R8RulesetData.h"
#include "RANK8.h"
#include "Replay/R8ReplaySubsystem.h"
#include "Replay/R8TelemetrySubsystem.h"
#include "Sim/R8ProfileLoader.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace
{

std::filesystem::path GetDataRootPath()
{
	const FString DataDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Data")));
	return std::filesystem::path(TCHAR_TO_UTF8(*DataDir));
}

std::filesystem::path GetBullBookFilePath()
{
	const FString FilePath = FPaths::ConvertRelativePathToFull(
		FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Career/BullBook.tsv")));
	return std::filesystem::path(TCHAR_TO_UTF8(*FilePath));
}

FString Ordinal(int32 N)
{
	const int32 Mod100 = N % 100;
	const TCHAR* Suffix = TEXT("th");
	if (Mod100 < 11 || Mod100 > 13)
	{
		switch (N % 10)
		{
		case 1: Suffix = TEXT("st"); break;
		case 2: Suffix = TEXT("nd"); break;
		case 3: Suffix = TEXT("rd"); break;
		default: break;
		}
	}
	return FString::Printf(TEXT("%d%s"), N, Suffix);
}

uint8 PackHoofContactMask(const R8::Dynamics::DynamicsStepReport& Report)
{
	uint8 Mask = 0;
	for (int32 i = 0; i < 4; ++i)
	{
		if (Report.hooves[static_cast<std::size_t>(i)].in_contact)
		{
			Mask |= static_cast<uint8>(1U << i);
		}
	}
	return Mask;
}

} // namespace

UR8RideSessionComponent::UR8RideSessionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UR8RideSessionComponent::BeginPlay()
{
	Super::BeginPlay();
	std::string IgnoredError;
	BullBook.LoadFromFile(GetBullBookFilePath(), IgnoredError);
}

FString UR8RideSessionComponent::GetLastDiagnosis() const
{
	return UTF8_TO_TCHAR(Simulation.Evaluation().diagnosis.c_str());
}

AR8ArenaDirector* UR8RideSessionComponent::FindArenaDirector() const
{
	if (const AR8RideGameMode* RideGM = Cast<AR8RideGameMode>(GetOwner()))
	{
		return RideGM->ArenaDirector;
	}
	return nullptr;
}

void UR8RideSessionComponent::PulseControllerHaptic(float Intensity, float DurationSeconds)
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? UGameplayStatics::GetPlayerController(World, 0) : nullptr;
	if (!PC)
	{
		return;
	}
	PC->PlayDynamicForceFeedback(
		FMath::Clamp(Intensity, 0.05f, 1.0f),
		FMath::Clamp(DurationSeconds, 0.03f, 0.60f),
		Intensity >= 0.55f,
		true,
		Intensity >= 0.55f,
		true);
}

void UR8RideSessionComponent::RefreshProfileMetadata()
{
	R8::Sim::RideSimConfig Preview{};
	R8::Sim::LoadedBullProfile Meta{};
	std::string Error;
	if (R8::Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(
			GetDataRootPath(), TCHAR_TO_UTF8(*BullProfileId), Preview, &Meta, Error))
	{
		ActiveBullDisplayName = UTF8_TO_TCHAR(Meta.display_name.c_str());
		if (BullActor)
		{
			BullActor->ApplyProfileVisuals(BullProfileId);
		}
	}
}

bool UR8RideSessionComponent::SelectBullProfile(const FString& InProfileId)
{
	R8::Sim::LoadedBullProfile Meta{};
	std::string Error;
	const std::filesystem::path Path = GetDataRootPath() / "bulls" / (std::string(TCHAR_TO_UTF8(*InProfileId)) + ".json");
	if (!R8::Sim::R8ProfileLoader::LoadBullProfile(Path, Meta, Error))
	{
		UE_LOG(LogRANK8, Warning, TEXT("RANK8: Failed to load bull profile '%s': %s"), *InProfileId, UTF8_TO_TCHAR(Error.c_str()));
		return false;
	}
	BullProfileId = UTF8_TO_TCHAR(Meta.identity.c_str());
	ActiveBullDisplayName = UTF8_TO_TCHAR(Meta.display_name.c_str());
	if (BullActor)
	{
		BullActor->ApplyProfileVisuals(BullProfileId);
	}
	UE_LOG(LogRANK8, Log, TEXT("RANK8: Selected bull '%s' (%s)."), *ActiveBullDisplayName, *BullProfileId);
	return true;
}

FString UR8RideSessionComponent::CycleBullProfile(int32 Delta)
{
	if (ExperienceMode != ER8ExperienceMode::RideLab)
	{
		return BullProfileId;
	}

	const std::vector<std::string> Ids = R8::Sim::R8ProfileLoader::ListBullProfileIds(GetDataRootPath());
	if (Ids.empty())
	{
		return BullProfileId;
	}

	const std::string Current = TCHAR_TO_UTF8(*BullProfileId);
	int32 Index = 0;
	for (std::size_t i = 0; i < Ids.size(); ++i)
	{
		if (Ids[i] == Current)
		{
			Index = static_cast<int32>(i);
			break;
		}
	}
	const int32 Count = static_cast<int32>(Ids.size());
	const int32 NextIndex = ((Index + Delta) % Count + Count) % Count;
	SelectBullProfile(UTF8_TO_TCHAR(Ids[static_cast<std::size_t>(NextIndex)].c_str()));
	return BullProfileId;
}

ER8ExperienceMode UR8RideSessionComponent::CycleExperienceMode()
{
	if (Simulation.IsActive())
	{
		return ExperienceMode;
	}

	switch (ExperienceMode)
	{
	case ER8ExperienceMode::RideLab:
		ExperienceMode = ER8ExperienceMode::PracticeChute;
		PracticeLessonIndex = 1;
		bLastLessonPassed = false;
		break;
	case ER8ExperienceMode::PracticeChute:
		ExperienceMode = ER8ExperienceMode::EventNight;
		StartNewEventNight();
		break;
	case ER8ExperienceMode::EventNight:
		ExperienceMode = ER8ExperienceMode::RideLab;
		break;
	}
	ConfigureDrawForCurrentMode();
	return ExperienceMode;
}

void UR8RideSessionComponent::ConfigureDrawForCurrentMode()
{
	if (ExperienceMode == ER8ExperienceMode::PracticeChute)
	{
		if (PracticeLessonIndex == 1)
		{
			SelectBullProfile(TEXT("PracticeBull_00"));
			BullSeed = 1;
		}
		else if (PracticeLessonIndex == 2)
		{
			SelectBullProfile(TEXT("TestBull_01"));
			BullSeed = 6; // Guaranteed nose-dive lunge & plant drill
		}
		else
		{
			SelectBullProfile(TEXT("Sidewinder_02"));
			BullSeed = 3;
		}
	}
	else if (ExperienceMode == ER8ExperienceMode::EventNight)
	{
		if (EventNight.IsStarted() && EventNight.PlayerRidesCurrentRound())
		{
			SelectBullProfile(UTF8_TO_TCHAR(EventNight.PlayerDrawBull().id.c_str()));
			BullSeed = static_cast<int64>(EventNight.PlayerDrawSeed());
		}
	}
}

void UR8RideSessionComponent::StartNewEventNight()
{
	bEventRevealing = false; // a reveal from the last event must not hide the new event's posted rides
	const std::filesystem::path DataRoot = GetDataRootPath();
	std::vector<R8::Sim::EventBullEntry> Bulls;
	for (const std::string& Id : R8::Sim::R8ProfileLoader::ListBullProfileIds(DataRoot))
	{
		R8::Sim::EventBullEntry Entry{};
		Entry.base.simulation_hz = static_cast<std::uint32_t>(FMath::Max(1, TargetSimulationHz));
		Entry.base.qualification_duration_s = static_cast<std::uint32_t>(FMath::Max(1, QualificationDurationSeconds));
		Entry.base.session_seed = static_cast<std::uint64_t>(SessionSeed);
		R8::Sim::LoadedBullProfile Meta{};
		std::string Error;
		if (!R8::Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(DataRoot, Id, Entry.base, &Meta, Error))
		{
			UE_LOG(LogRANK8, Warning, TEXT("RANK8: Event Night skips bull '%s': %s"), UTF8_TO_TCHAR(Id.c_str()), UTF8_TO_TCHAR(Error.c_str()));
			continue;
		}
		if (RulesetData)
		{
			// Rivals ride under the same ruleset overrides as the player (see BeginSession).
			Entry.base.simulation_hz = static_cast<std::uint32_t>(FMath::Max(1, RulesetData->SimulationHz));
			Entry.base.qualification_duration_s =
				static_cast<std::uint32_t>(FMath::Max(1, FMath::RoundToInt(RulesetData->QualificationTimeSeconds)));
			Entry.base.ruleset_version = static_cast<std::uint32_t>(FMath::Max(1, RulesetData->RulesetVersion));
		}
		Entry.id = Meta.identity;
		Entry.display_name = Meta.display_name;
		Bulls.push_back(std::move(Entry));
	}

	++EventNightNumber;
	// A fresh card every event; the card number is shown so a night can be reproduced.
	R8::Sim::EventNightConfig Config{};
	Config.event_seed = 1U + FPlatformTime::Cycles64() % 1000000U; // fine-grained: FDateTime ticks are coarse on Linux
	Config.short_go_size = 4;

	std::vector<R8::Sim::EventRoundSpec> Card = R8::Sim::R8EventNight::DefaultCard(Bulls);
	std::string Error;
	if (!EventNight.Begin(Config, std::move(Bulls), std::move(Card), R8::Sim::DefaultRivalField(), "YOU", Error))
	{
		UE_LOG(LogRANK8, Warning, TEXT("RANK8: Event Night could not start: %s"), UTF8_TO_TCHAR(Error.c_str()));
		return;
	}
	UE_LOG(LogRANK8, Log, TEXT("RANK8: Event Night #%d started (card %llu, %d riders)."),
		EventNightNumber, static_cast<unsigned long long>(Config.event_seed), static_cast<int32>(EventNight.Entrants().size()));
	ConfigureDrawForCurrentMode();
}

bool UR8RideSessionComponent::CanStartRide() const
{
	if (ExperienceMode != ER8ExperienceMode::EventNight)
	{
		return true;
	}
	return EventNight.IsStarted() && !EventNight.IsFinished() && !EventNight.RoundResolved() &&
		EventNight.PlayerRidesCurrentRound();
}

void UR8RideSessionComponent::PrepareNextModeAttempt()
{
	if (ExperienceMode == ER8ExperienceMode::PracticeChute)
	{
		if (bLastLessonPassed)
		{
			PracticeLessonIndex = (PracticeLessonIndex % 3) + 1;
			bLastLessonPassed = false;
		}
		ConfigureDrawForCurrentMode();
	}
	else if (ExperienceMode == ER8ExperienceMode::EventNight)
	{
		if (!EventNight.IsStarted() || EventNight.IsFinished())
		{
			StartNewEventNight();
			return;
		}
		bEventRevealing = false;
		if (EventNight.RoundResolved())
		{
			EventNight.AdvanceRound();
			// Missed the short go: the rest of the field rides it now, posting one at a time.
			if (!EventNight.IsFinished() && !EventNight.PlayerRidesCurrentRound())
			{
				EventNight.ResolveRoundWithoutPlayer();
				StartEventReveal(0);
			}
		}
		ConfigureDrawForCurrentMode();
	}
}

void UR8RideSessionComponent::StartEventReveal(std::size_t AlreadyPosted)
{
	EventRevealBase = AlreadyPosted;
	EventRevealStartRealSeconds = FPlatformTime::Seconds();
	bEventRevealing = AlreadyPosted < EventNight.RidingOrder().size();
}

std::size_t UR8RideSessionComponent::GetEventRevealedRiders() const
{
	const std::size_t All = EventNight.RidingOrder().size();
	if (!bEventRevealing || EventNight.IsFinished())
	{
		return All;
	}
	const double Elapsed = FPlatformTime::Seconds() - EventRevealStartRealSeconds - EventRevealDelaySeconds;
	const std::size_t Posted = Elapsed < 0.0 ? 0U : 1U + static_cast<std::size_t>(Elapsed / EventRevealIntervalSeconds);
	return FMath::Min(All, EventRevealBase + Posted);
}

bool UR8RideSessionComponent::IsEventRevealing() const
{
	return bEventRevealing && !EventNight.IsFinished() && GetEventRevealedRiders() < EventNight.RidingOrder().size();
}

FString UR8RideSessionComponent::GetExperienceBannerText() const
{
	switch (ExperienceMode)
	{
	case ER8ExperienceMode::RideLab:
		return TEXT("MODE: RIDE LAB  (M)");
	case ER8ExperienceMode::PracticeChute:
		if (PracticeLessonIndex == 1)
		{
			return TEXT("PRACTICE 1/3: Wrap Rope & Counter-Lean Schoolmaster for 8.00s  (M)");
		}
		if (PracticeLessonIndex == 2)
		{
			return TEXT("PRACTICE 2/3: Survive Iron Chute's Nose-Dive Plant (Seed 6)  (M)");
		}
		return TEXT("PRACTICE 3/3: Hold High Free-Arm Poise on Sidewinder  (M)");
	case ER8ExperienceMode::EventNight:
	{
		if (!EventNight.IsStarted())
		{
			return TEXT("EVENT NIGHT — no bulls loaded  (M)");
		}
		const std::vector<std::size_t> Order = EventNight.StandingsAfterRiders(GetEventRevealedRiders());
		const std::vector<R8::Sim::EventEntrant> Entrants = EventNight.EntrantsAfterRiders(GetEventRevealedRiders());
		const int32 Place = 1 + static_cast<int32>(
			std::find(Order.begin(), Order.end(), R8::Sim::R8EventNight::PlayerIndex()) - Order.begin());
		const auto& You = Entrants[R8::Sim::R8EventNight::PlayerIndex()];
		const FString Card = FString::Printf(TEXT("EVENT NIGHT #%d (card %llu)"),
			EventNightNumber, static_cast<unsigned long long>(EventNight.Config().event_seed));
		if (EventNight.IsFinished())
		{
			return FString::Printf(TEXT("%s — FINAL   •   Champion: %s   •   You placed %s  (M)"),
				*Card, UTF8_TO_TCHAR(Entrants[Order.front()].name.c_str()), *Ordinal(Place));
		}
		const FString RoundLabel = UTF8_TO_TCHAR(EventNight.Round(EventNight.CurrentRound()).label.c_str());
		const FString SatOut = EventNight.PlayerRidesCurrentRound() ? FString() : FString(TEXT("   •   you missed the cut"));
		return FString::Printf(TEXT("%s — %s (%d/%d)   •   You: %s, %d ride%s, %.1f pts%s  (M)"),
			*Card, *RoundLabel, static_cast<int32>(EventNight.CurrentRound()) + 1, static_cast<int32>(EventNight.RoundCount()),
			*Ordinal(Place), You.QualifiedRides(), You.QualifiedRides() == 1 ? TEXT("") : TEXT("s"), You.Aggregate(), *SatOut);
	}
	}
	return TEXT("RIDE LAB");
}

FString UR8RideSessionComponent::GetActiveBullScoutingText() const
{
	return UTF8_TO_TCHAR(BullBook.FormatScoutingNote(TCHAR_TO_UTF8(*BullProfileId)).c_str());
}

FString UR8RideSessionComponent::CycleAssistPreset()
{
	using namespace R8::Core::AssistMask;
	if (BaseAssistPresetMask == kNone)
	{
		BaseAssistPresetMask = kBeginnerSupport;
	}
	else if (BaseAssistPresetMask == kBeginnerSupport)
	{
		BaseAssistPresetMask = kOneStickAssist;
	}
	else if (BaseAssistPresetMask == kOneStickAssist)
	{
		BaseAssistPresetMask = kBeginnerSupport | kOneStickAssist;
	}
	else
	{
		BaseAssistPresetMask = kNone;
	}
	return GetAssistPresetLabel();
}

FString UR8RideSessionComponent::GetAssistPresetLabel() const
{
	using namespace R8::Core::AssistMask;
	if (bAutopilot)
	{
		return TEXT("AUTOPILOT: watching a pro (demo, no score)");
	}
	if (BaseAssistPresetMask == kNone)
	{
		return TEXT("SIMULATION (Unassisted)");
	}
	if (BaseAssistPresetMask == kBeginnerSupport)
	{
		return TEXT("ASSISTED: Beginner Support");
	}
	if (BaseAssistPresetMask == kOneStickAssist)
	{
		return TEXT("ASSISTED: One-Stick");
	}
	return TEXT("ASSISTED: Beginner + One-Stick");
}

void UR8RideSessionComponent::BeginSession()
{
	ConfigureDrawForCurrentMode();

	R8::Sim::RideSimConfig Config;
	Config.simulation_hz = static_cast<std::uint32_t>(FMath::Max(1, TargetSimulationHz));
	Config.qualification_duration_s = static_cast<std::uint32_t>(FMath::Max(1, QualificationDurationSeconds));
	Config.ruleset_version = 1;
	Config.assistance_level = BaseAssistPresetMask | (bAutopilot ? R8::Core::AssistMask::kAutopilot : 0U);
	Config.bull_seed = static_cast<std::uint64_t>(BullSeed);
	Config.session_seed = static_cast<std::uint64_t>(SessionSeed);

	R8::Sim::LoadedBullProfile LoadedBull{};
	std::string LoadError;
	if (R8::Sim::R8ProfileLoader::LoadSimConfigFromDataRoot(
			GetDataRootPath(), TCHAR_TO_UTF8(*BullProfileId), Config, &LoadedBull, LoadError))
	{
		ActiveBullDisplayName = UTF8_TO_TCHAR(LoadedBull.display_name.c_str());
		TargetSimulationHz = static_cast<int32>(Config.simulation_hz);
		QualificationDurationSeconds = static_cast<int32>(Config.qualification_duration_s);
	}
	else
	{
		UE_LOG(LogRANK8, Warning, TEXT("RANK8: Falling back to built-in defaults (%s)"), UTF8_TO_TCHAR(LoadError.c_str()));
	}

	if (RulesetData)
	{
		Config.simulation_hz = static_cast<std::uint32_t>(FMath::Max(1, RulesetData->SimulationHz));
		Config.qualification_duration_s =
			static_cast<std::uint32_t>(FMath::Max(1, FMath::RoundToInt(RulesetData->QualificationTimeSeconds)));
		Config.ruleset_version = static_cast<std::uint32_t>(FMath::Max(1, RulesetData->RulesetVersion));
		TargetSimulationHz = static_cast<int32>(Config.simulation_hz);
		QualificationDurationSeconds = static_cast<int32>(Config.qualification_duration_s);
	}

	if (BullActor)
	{
		BullActor->ApplyProfileVisuals(BullProfileId);
		if (BullActor->BullProfile)
		{
			Config.bull.mass_kg = BullActor->BullProfile->MassKg;
			Config.bull.recovery_skill = BullActor->BullProfile->RecoverySkill;
			Config.bull.calibration_verified = BullActor->BullProfile->bIsCalibrationVerified;
			switch (BullActor->BullProfile->TurnPreference)
			{
			case ER8TurnPreference::Left:
				Config.bull.turn_preference = R8::BullAI::TurnPreference::Left;
				break;
			case ER8TurnPreference::Right:
				Config.bull.turn_preference = R8::BullAI::TurnPreference::Right;
				break;
			default:
				Config.bull.turn_preference = R8::BullAI::TurnPreference::Balanced;
				break;
			}
		}
	}

	if (RiderCharacter)
	{
		RiderCharacter->SnapBackToSaddle();
	}

	EndOutcomeSlowMo();
	Simulation.Begin(Config);
	if (bAutopilot)
	{
		// A pro who spurs every landing: quick hands, tight timing.
		const R8::Sim::RivalProfile Pro{"Autopilot", "", 3.0, 0.7, 1.0F, 8, 0.0F, 0.0, 0, 1, 0.03};
		Autopilot.Begin(Pro, static_cast<std::uint64_t>(BullSeed) * 7919U, Simulation.DtSeconds());
	}
	LastBeatPulseSimSeconds = -1.0;
	LastPulsedMomentCount = 0;
	LastStepReport = R8::Dynamics::DynamicsStepReport{};
	LastBullActionName = TEXT("RELEASE");
	StepAccumulatorSeconds = 0.0;
	PulseControllerHaptic(0.55f, 0.12f);

	if (UWorld* World = GetWorld())
	{
		if (UR8TelemetrySubsystem* Telemetry = World->GetSubsystem<UR8TelemetrySubsystem>())
		{
			const FString RideId = FString::Printf(TEXT("ride_%s_b%lld_s%lld"), *BullProfileId, BullSeed, SessionSeed);
			Telemetry->BeginCapture(RideId);
		}
		if (UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>())
		{
			Replay->StartRecording();
		}
	}
}

void UR8RideSessionComponent::ResetSession()
{
	if (ExperienceMode == ER8ExperienceMode::EventNight && Simulation.IsActive() && CanStartRide())
	{
		// Pulling out mid-ride is a turned-out ride: no score, and no free re-ride on the same draw.
		R8::Rules::RideEvaluationResult TurnedOut = Simulation.Evaluation();
		TurnedOut.qualified = false;
		TurnedOut.has_rider_score = false;
		TurnedOut.rider_points = 0.0;
		TurnedOut.total_points = 0.0;
		TurnedOut.official_time_s = Simulation.Clock().TimeSeconds();
		EventNight.RecordPlayerRide(TurnedOut, BaseAssistPresetMask != 0U);
		StartEventReveal(EventNight.PlayerOrderPosition() + 1);
		UE_LOG(LogRANK8, Log, TEXT("RANK8: Event Night ride abandoned at %.2fs: posted as no score."), TurnedOut.official_time_s);
	}
	EndOutcomeSlowMo();
	Simulation.Reset();
	LastStepReport = R8::Dynamics::DynamicsStepReport{};
	LastBullActionName = TEXT("CHUTE_HOLD");
	StepAccumulatorSeconds = 0.0;
	RefreshProfileMetadata();

	if (BullActor)
	{
		BullActor->ApplyCoreBodyState(Simulation.State().bull);
		BullActor->ApplyArticulation(R8::BullAI::BullActionKind::ChuteHold, FVector::ZeroVector, 0x0F, 0.0);
	}
	if (RiderCharacter)
	{
		RiderCharacter->SnapBackToSaddle();
		RiderCharacter->ApplySimulatedPosture(0.0f, 0.0f, 0.0f, 0.65f, 0.0f, false);
	}

	if (UWorld* World = GetWorld())
	{
		if (UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>())
		{
			Replay->StopRecording();
			Replay->StopPlayback();
		}
	}
}

bool UR8RideSessionComponent::StartReplay()
{
	EndOutcomeSlowMo(); // replays run at their own chosen speed
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (Simulation.IsActive() || !Replay || !Replay->StartPlayback())
	{
		return false;
	}
	if (RiderCharacter)
	{
		RiderCharacter->SnapBackToSaddle();
	}
	ReplayAccumulatorSeconds = 0.0;
	FR8ReplayFrame FirstFrame;
	if (Replay->GetCurrentDisplayFrame(FirstFrame))
	{
		ApplyReplayFrame(FirstFrame);
	}
	UE_LOG(LogRANK8, Log, TEXT("RANK8: Replaying %d frames (%.2fx)."), Replay->GetFrameCount(), Replay->GetPlaybackSpeed());
	return true;
}

bool UR8RideSessionComponent::ToggleReplay()
{
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (Simulation.IsActive() || !Replay)
	{
		return false;
	}
	if (Replay->IsInReplayReview())
	{
		return Replay->TogglePause();
	}
	return StartReplay();
}

float UR8RideSessionComponent::CycleReplaySpeed()
{
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	return Replay ? Replay->CyclePlaybackSpeed() : 1.0f;
}

bool UR8RideSessionComponent::ScrubReplayFrames(int32 DeltaFrames)
{
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (Simulation.IsActive() || !Replay)
	{
		return false;
	}
	if (RiderCharacter)
	{
		RiderCharacter->SnapBackToSaddle();
	}
	FR8ReplayFrame Frame;
	if (Replay->StepFrames(DeltaFrames, Frame))
	{
		ApplyReplayFrame(Frame);
		return true;
	}
	return false;
}

bool UR8RideSessionComponent::JumpToReplayBookmark(int32 BookmarkIndex)
{
	const auto& Moments = Simulation.TopMoments();
	if (Simulation.IsActive() || BookmarkIndex < 0 || static_cast<std::size_t>(BookmarkIndex) >= Moments.size())
	{
		return false;
	}
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (!Replay)
	{
		return false;
	}
	if (RiderCharacter)
	{
		RiderCharacter->SnapBackToSaddle();
	}
	FR8ReplayFrame Frame;
	if (Replay->SeekToTick(static_cast<int64>(Moments[static_cast<std::size_t>(BookmarkIndex)].tick), Frame))
	{
		ApplyReplayFrame(Frame);
		return true;
	}
	return false;
}

void UR8RideSessionComponent::TickReplay(double DeltaSeconds)
{
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (!Replay || Replay->GetReplayMode() != ER8ReplayMode::PlayingBack)
	{
		return;
	}

	const double FrameDt = Simulation.DtSeconds();
	ReplayAccumulatorSeconds += FMath::Min(DeltaSeconds, 0.1) * static_cast<double>(Replay->GetPlaybackSpeed());
	FR8ReplayFrame Frame;
	bool bHaveFrame = false;
	while (ReplayAccumulatorSeconds >= FrameDt && Replay->AdvancePlayback(Frame))
	{
		ReplayAccumulatorSeconds -= FrameDt;
		bHaveFrame = true;
	}
	if (bHaveFrame)
	{
		ApplyReplayFrame(Frame);
	}
}

void UR8RideSessionComponent::ApplyReplayFrame(const FR8ReplayFrame& Frame)
{
	if (BullActor)
	{
		BullActor->ApplySimulatedTransform(Frame.BullLocationCm, Frame.BullOrientation);
		BullActor->ApplyArticulation(
			static_cast<R8::BullAI::BullActionKind>(Frame.BullActionCode),
			Frame.BullAngularVelocityRadps,
			Frame.HoofContactMask,
			Frame.SimTimeSeconds);
	}
	if (RiderCharacter)
	{
		RiderCharacter->ApplySimulatedPosture(
			Frame.RiderPelvisLeanRad,
			Frame.RiderTorsoTwistRad,
			Frame.RiderPelvisPitchRad,
			Frame.RiderFreeArmRad,
			Frame.InputLegSqueeze,
			Frame.bHandAttached);
	}
}

void UR8RideSessionComponent::BeginOutcomeSlowMo()
{
	UWorld* World = GetWorld();
	if (!World || OutcomeSlowMoScale >= 0.999f || OutcomeSlowMoRealSeconds <= 0.0f)
	{
		return;
	}
	UGameplayStatics::SetGlobalTimeDilation(this, OutcomeSlowMoScale);
	SlowMoEndRealSeconds = World->GetRealTimeSeconds() + OutcomeSlowMoRealSeconds;
	bSlowMoActive = true;
}

void UR8RideSessionComponent::EndOutcomeSlowMo()
{
	if (bSlowMoActive)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
		bSlowMoActive = false;
	}
}

void UR8RideSessionComponent::TickOutcomeSlowMo()
{
	const UWorld* World = GetWorld();
	if (!bSlowMoActive || !World)
	{
		return;
	}
	// Hold, then ease back to real time over 0.35 s of real time.
	const double Over = World->GetRealTimeSeconds() - SlowMoEndRealSeconds;
	if (Over >= 0.35)
	{
		EndOutcomeSlowMo();
	}
	else if (Over > 0.0)
	{
		const float Alpha = static_cast<float>(Over / 0.35);
		UGameplayStatics::SetGlobalTimeDilation(this, FMath::Lerp(OutcomeSlowMoScale, 1.0f, Alpha * Alpha));
	}
}

void UR8RideSessionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TickOutcomeSlowMo();

	HapticCooldownSeconds = FMath::Max(0.0, HapticCooldownSeconds - static_cast<double>(DeltaTime));

	if (!Simulation.IsActive())
	{
		if (const AR8RideGameMode* RideGM = Cast<AR8RideGameMode>(GetOwner());
			RideGM && RideGM->GetRidePhase() == ER8RidePhase::PreRideChute && RiderCharacter)
		{
			if (const UR8InputSampler* Sampler = RiderCharacter->GetInputSampler())
			{
				const FR8SampledRideInput In = Sampler->GetSampledInput();
				RiderCharacter->ApplySimulatedPosture(
					In.PelvisLateral * 0.18f,
					In.TorsoTwist * 0.22f,
					In.PelvisForeAft * 0.15f,
					0.65f + In.TorsoExtension * 0.35f,
					In.LegSqueeze,
					In.GripRequest > 0.15f);
			}
		}
		TickReplay(static_cast<double>(DeltaTime));
		return;
	}

	const double FixedDtSeconds = Simulation.DtSeconds();
	const double ClampedDelta = FMath::Min(static_cast<double>(DeltaTime), 0.1);
	StepAccumulatorSeconds += ClampedDelta;

	while (Simulation.IsActive() && StepAccumulatorSeconds >= FixedDtSeconds)
	{
		StepSimulationFixed();
		StepAccumulatorSeconds -= FixedDtSeconds;
	}
}

void UR8RideSessionComponent::StepSimulationFixed()
{
	uint32 ActiveAssists = BaseAssistPresetMask;
	if (bStabilityFocusHeld)
	{
		ActiveAssists |= R8::Core::AssistMask::kStabilityFocus;
	}

	R8::Core::RideInputCommand Intent{};
	Intent.grip_request = 0.0F;
	Intent.assist_mask = ActiveAssists;
	if (RiderCharacter)
	{
		if (const UR8InputSampler* Sampler = RiderCharacter->GetInputSampler())
		{
			Intent = Sampler->BuildCoreInputCommand(0, 0, ActiveAssists);
		}
	}

	if (bAutopilot)
	{
		Intent = Autopilot.Next(Simulation);
		Intent.assist_mask = ActiveAssists | R8::Core::AssistMask::kAutopilot;
	}
	const R8::Sim::RideStepResult Step = Simulation.Step(Intent);
	if (bAutopilot)
	{
		Autopilot.Observe(Step);
	}
	LastStepReport = Step.report;

	// Feel the beat: a short rumble on each front-end landing, a firmer one for a spur on the beat.
	if (Simulation.LastFrontTouchdownS() > LastBeatPulseSimSeconds)
	{
		LastBeatPulseSimSeconds = Simulation.LastFrontTouchdownS();
		PulseControllerHaptic(0.30f, 0.05f);
	}
	const auto& Feed = Simulation.Moments();
	for (std::size_t i = LastPulsedMomentCount; i < Feed.size(); ++i)
	{
		if (Feed[i].kind == R8::Sim::RideMomentKind::SpurOnBeat)
		{
			PulseControllerHaptic(0.55f, 0.07f);
		}
	}
	LastPulsedMomentCount = Feed.size();
	const R8::Core::RideState& RideState = Simulation.State();
	const R8::Core::RideInputCommand& InputCmd = Step.input;
	const R8::Dynamics::DynamicsStepReport& StepReport = Step.report;
	const std::uint64_t Tick = Simulation.Clock().Tick();
	const double SimTimeS = Simulation.Clock().TimeSeconds();
	const FString BullActionStr = UTF8_TO_TCHAR(R8::BullAI::BullActionName(Step.bull_action));
	LastBullActionName = FName(*BullActionStr);
	const uint8 HoofMask = PackHoofContactMask(StepReport);
	const FVector BullOmega(
		RideState.bull.angular_velocity_radps.value.x,
		RideState.bull.angular_velocity_radps.value.y,
		RideState.bull.angular_velocity_radps.value.z);

	if (BullActor)
	{
		BullActor->ApplyCoreBodyState(RideState.bull);
		BullActor->ApplyArticulation(Step.bull_action, BullOmega, HoofMask, SimTimeS);
	}
	if (RiderCharacter)
	{
		RiderCharacter->ApplySimulatedPosture(
			static_cast<float>(StepReport.rider_pelvis_lean_rad),
			static_cast<float>(StepReport.rider_torso_twist_rad),
			static_cast<float>(StepReport.rider_pelvis_pitch_rad),
			static_cast<float>(StepReport.rider_free_arm_elevation_rad),
			InputCmd.leg_squeeze,
			RideState.riding_hand_attached);
	}

	// Event-correlated Arena dust, procedural rope/hoof audio, and controller haptics (§5.2, §7.6).
	const float GripRatio = RideState.grip_capacity_n > 1.0
		? static_cast<float>(RideState.grip_load_n / RideState.grip_capacity_n)
		: 0.0f;

	if (AR8ArenaDirector* Arena = FindArenaDirector())
	{
		Arena->EmitHoofDustFromContacts(StepReport);
		if (UR8RodeoAudioComponent* Audio = Arena->GetRodeoAudio())
		{
			Audio->PlayRopeStrain(GripRatio);
		}
	}
	if (HapticCooldownSeconds <= 0.0)
	{
		if (StepReport.ground_reaction_force_n >= 13500.0)
		{
			PulseControllerHaptic(FMath::Clamp(static_cast<float>(StepReport.ground_reaction_force_n / 22000.0), 0.25f, 0.75f), 0.06f);
			HapticCooldownSeconds = 0.14;
		}
		else if (GripRatio >= 0.85f)
		{
			PulseControllerHaptic(0.35f, 0.05f);
			HapticCooldownSeconds = 0.18;
		}
	}

	if (UWorld* World = GetWorld())
	{
		if (UR8TelemetrySubsystem* Telemetry = World->GetSubsystem<UR8TelemetrySubsystem>())
		{
			FR8TelemetrySample Sample;
			Sample.Tick = static_cast<int64>(Tick);
			Sample.SimTimeSeconds = SimTimeS;
			Sample.PelvisLateral = InputCmd.pelvis_lateral;
			Sample.PelvisForeAft = InputCmd.pelvis_fore_aft;
			Sample.TorsoTwist = InputCmd.torso_twist;
			Sample.TorsoExtension = InputCmd.torso_extension;
			Sample.LegSqueeze = InputCmd.leg_squeeze;
			Sample.GripRequest = InputCmd.grip_request;
			Sample.BullHeightMeters = RideState.bull.position_m.value.z;
			Sample.RiderLeanRad = StepReport.rider_pelvis_lean_rad;
			Sample.RiderPitchRad = StepReport.rider_pelvis_pitch_rad;
			Sample.RiderTwistRad = StepReport.rider_torso_twist_rad;
			Sample.RiderFreeArmRad = StepReport.rider_free_arm_elevation_rad;
			Sample.GripLoadN = RideState.grip_load_n;
			Sample.GripCapacityN = RideState.grip_capacity_n;
			Sample.HoofContactCount = static_cast<int32>(StepReport.hoof_contact_count);
			Sample.BullAction = BullActionStr;
			Sample.bHandAttached = RideState.riding_hand_attached;
			Telemetry->RecordSample(Sample);
		}

		if (UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>())
		{
			const R8::Core::UeVector UePos = R8::Core::ToUnreal(RideState.bull.position_m);
			const R8::Core::UeVector UeRiderCom = R8::Core::ToUnreal(RideState.rider.position_m);
			const R8::Core::UeQuaternion UeRot = R8::Core::ToUnreal(RideState.bull.orientation);

			FR8ReplayFrame Frame;
			Frame.Tick = static_cast<int64>(Tick);
			Frame.SimTimeSeconds = SimTimeS;
			Frame.BullLocationCm = FVector(UePos.x, UePos.y, UePos.z);
			Frame.RiderComLocationCm = FVector(UeRiderCom.x, UeRiderCom.y, UeRiderCom.z);
			Frame.HoofLocationsCm.Reserve(4);
			for (int32 i = 0; i < 4; ++i)
			{
				const R8::Core::UeVector H = R8::Core::ToUnreal(StepReport.hooves[static_cast<std::size_t>(i)].world_position_m);
				Frame.HoofLocationsCm.Add(FVector(H.x, H.y, H.z));
			}
			Frame.HoofForcesN = FVector4f(
				static_cast<float>(StepReport.hooves[0].normal_force_n),
				static_cast<float>(StepReport.hooves[1].normal_force_n),
				static_cast<float>(StepReport.hooves[2].normal_force_n),
				static_cast<float>(StepReport.hooves[3].normal_force_n));
			Frame.BullOrientation = FQuat(UeRot.x, UeRot.y, UeRot.z, UeRot.w).GetNormalized();
			Frame.BullAngularVelocityRadps = BullOmega;
			Frame.RiderPelvisLeanRad = static_cast<float>(StepReport.rider_pelvis_lean_rad);
			Frame.RiderTorsoTwistRad = static_cast<float>(StepReport.rider_torso_twist_rad);
			Frame.RiderPelvisPitchRad = static_cast<float>(StepReport.rider_pelvis_pitch_rad);
			Frame.RiderFreeArmRad = static_cast<float>(StepReport.rider_free_arm_elevation_rad);
			Frame.BullHeightMeters = RideState.bull.position_m.value.z;
			Frame.GripLoadN = RideState.grip_load_n;
			Frame.GripCapacityN = RideState.grip_capacity_n;
			Frame.HoofContactCount = static_cast<int32>(StepReport.hoof_contact_count);
			Frame.HoofContactMask = HoofMask;
			Frame.BullActionCode = static_cast<uint8>(Step.bull_action);
			Frame.BullActionName = LastBullActionName;
			Frame.bHandAttached = RideState.riding_hand_attached;
			Frame.InputPelvisLateral = InputCmd.pelvis_lateral;
			Frame.InputPelvisForeAft = InputCmd.pelvis_fore_aft;
			Frame.InputTorsoTwist = InputCmd.torso_twist;
			Frame.InputTorsoExtension = InputCmd.torso_extension;
			Frame.InputLegSqueeze = InputCmd.leg_squeeze;
			Frame.InputGripRequest = InputCmd.grip_request;
			Frame.AssistMask = static_cast<int32>(InputCmd.assist_mask);
			Replay->RecordFrame(Frame);
		}
	}

	if (Step.completed_this_step)
	{
		if (UWorld* World = GetWorld())
		{
			if (UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>())
			{
				Replay->StopRecording();
			}
			if (bAutoExportTelemetryCsv)
			{
				if (UR8TelemetrySubsystem* Telemetry = World->GetSubsystem<UR8TelemetrySubsystem>())
				{
					FString ExportedPath;
					Telemetry->ExportCsv(ExportedPath);
				}
			}
		}

		const R8::Rules::RideEvaluationResult& Evaluation = Simulation.Evaluation();

		// Update persistent Bull Book & Event Night / Practice Chute state!
		BullBook.RecordCompletedRide(
			TCHAR_TO_UTF8(*BullProfileId),
			TCHAR_TO_UTF8(*ActiveBullDisplayName),
			Simulation.Config().bull,
			Evaluation);
		// Automated/offscreen runs pass -R8NoBullBook so scripted rides never land in the player's records.
		if (!FParse::Param(FCommandLine::Get(), TEXT("R8NoBullBook")))
		{
			std::string SaveError;
			BullBook.SaveToFile(GetBullBookFilePath(), SaveError);
		}

		if (ExperienceMode == ER8ExperienceMode::PracticeChute)
		{
			bLastLessonPassed = Evaluation.qualified;
		}
		else if (ExperienceMode == ER8ExperienceMode::EventNight)
		{
			// Posts the player's ride (assisted rides are exhibition), then the rivals ride their draws.
			EventNight.RecordPlayerRide(Evaluation, !Evaluation.is_unassisted_competitive);
			StartEventReveal(EventNight.PlayerOrderPosition() + 1);
		}

		PulseControllerHaptic(Evaluation.qualified ? 0.70f : 0.95f, Evaluation.qualified ? 0.30f : 0.22f);
		// The outcome is decided: stretch the horn or the wreck in real time (the sim is already finished).
		BeginOutcomeSlowMo();

		if (!Evaluation.qualified && RiderCharacter)
		{
			RiderCharacter->TriggerBuckOffDismount(Evaluation.fall_direction);
		}

		if (AR8RideGameMode* RideGM = Cast<AR8RideGameMode>(GetOwner()))
		{
			RideGM->NotifyRideCompleted(Evaluation.qualified, Evaluation.official_time_s, GetLastDiagnosis());
		}
	}
}
