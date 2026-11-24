// RANK//8 — Authoritative UE-side ride session component

#include "Modes/R8RideSessionComponent.h"
#include "Core/R8CoordinateAdapters.h"
#include "Modes/R8RideGameMode.h"
#include "Presentation/R8BullActor.h"
#include "Presentation/R8BullProfileData.h"
#include "Presentation/R8InputSampler.h"
#include "Presentation/R8RiderCharacter.h"
#include "Presentation/R8RulesetData.h"
#include "RANK8.h"
#include "Replay/R8ReplaySubsystem.h"
#include "Replay/R8TelemetrySubsystem.h"

UR8RideSessionComponent::UR8RideSessionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

FString UR8RideSessionComponent::GetLastDiagnosis() const
{
	return UTF8_TO_TCHAR(Simulation.Evaluation().diagnosis.c_str());
}

void UR8RideSessionComponent::BeginSession()
{
	R8::Sim::RideSimConfig Config;
	Config.simulation_hz = static_cast<std::uint32_t>(FMath::Max(1, TargetSimulationHz));
	Config.qualification_duration_s = static_cast<std::uint32_t>(FMath::Max(1, QualificationDurationSeconds));
	Config.ruleset_version = 1;
	Config.bull_seed = static_cast<std::uint64_t>(BullSeed);
	Config.session_seed = static_cast<std::uint64_t>(SessionSeed);

	if (RulesetData)
	{
		Config.simulation_hz = static_cast<std::uint32_t>(FMath::Max(1, RulesetData->SimulationHz));
		Config.qualification_duration_s =
			static_cast<std::uint32_t>(FMath::Max(1, FMath::RoundToInt(RulesetData->QualificationTimeSeconds)));
		Config.ruleset_version = static_cast<std::uint32_t>(FMath::Max(1, RulesetData->RulesetVersion));
		TargetSimulationHz = static_cast<int32>(Config.simulation_hz);
		QualificationDurationSeconds = static_cast<int32>(Config.qualification_duration_s);
	}

	if (BullActor && BullActor->BullProfile)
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
	// Without a profile the bull keeps BullProfileParams defaults (F0 bull, right-turn preference).

	Simulation.Begin(Config);
	StepAccumulatorSeconds = 0.0;

	if (UWorld* World = GetWorld())
	{
		if (UR8TelemetrySubsystem* Telemetry = World->GetSubsystem<UR8TelemetrySubsystem>())
		{
			const FString RideId = FString::Printf(TEXT("ride_b%lld_s%lld"), BullSeed, SessionSeed);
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
	Simulation.Reset();
	StepAccumulatorSeconds = 0.0;

	// Snap presentation back to the start pose.
	if (BullActor)
	{
		BullActor->ApplyCoreBodyState(Simulation.State().bull);
	}
	if (RiderCharacter)
	{
		RiderCharacter->ApplySimulatedPosture(0.0f, 0.0f);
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
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (Simulation.IsActive() || !Replay || !Replay->StartPlayback())
	{
		return false;
	}
	ReplayAccumulatorSeconds = 0.0;
	UE_LOG(LogRANK8, Log, TEXT("RANK8: Replaying %d frames."), Replay->GetFrameCount());
	return true;
}

void UR8RideSessionComponent::TickReplay(double DeltaSeconds)
{
	UWorld* World = GetWorld();
	UR8ReplaySubsystem* Replay = World ? World->GetSubsystem<UR8ReplaySubsystem>() : nullptr;
	if (!Replay || Replay->GetReplayMode() != ER8ReplayMode::PlayingBack)
	{
		return;
	}

	// Frames were recorded once per simulation tick, so play them at that rate.
	const double FrameDt = Simulation.DtSeconds();
	ReplayAccumulatorSeconds += FMath::Min(DeltaSeconds, 0.1);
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
	}
	if (RiderCharacter)
	{
		RiderCharacter->ApplySimulatedPosture(Frame.RiderPelvisLeanRad, Frame.RiderTorsoTwistRad, Frame.RiderPelvisPitchRad);
	}
}

void UR8RideSessionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Simulation.IsActive())
	{
		TickReplay(static_cast<double>(DeltaTime));
		return;
	}

	const double FixedDtSeconds = Simulation.DtSeconds();
	// Clamp large frame hitches to prevent spiral-of-death sub-stepping.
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
	// 1. Player intent (the simulation stamps tick and sequence).
	R8::Core::RideInputCommand Intent{};
	Intent.grip_request = 1.0F;
	if (RiderCharacter)
	{
		if (const UR8InputSampler* Sampler = RiderCharacter->GetInputSampler())
		{
			Intent = Sampler->BuildCoreInputCommand(0, 0, 0);
		}
	}

	// 2. Authoritative step: BullPolicy -> RiderController -> Dynamics -> Rules.
	const R8::Sim::RideStepResult Step = Simulation.Step(Intent);
	const R8::Core::RideState& RideState = Simulation.State();
	const R8::Core::RideInputCommand& InputCmd = Step.input;
	const R8::Dynamics::DynamicsStepReport& StepReport = Step.report;
	const std::uint64_t Tick = Simulation.Clock().Tick();
	const double SimTimeS = Simulation.Clock().TimeSeconds();

	// 3. Push authoritative simulation state to Presentation actors & Replay/Telemetry.
	if (BullActor)
	{
		BullActor->ApplyCoreBodyState(RideState.bull);
	}
	if (RiderCharacter)
	{
		RiderCharacter->ApplySimulatedPosture(
			static_cast<float>(StepReport.rider_pelvis_lean_rad),
			static_cast<float>(StepReport.rider_torso_twist_rad),
			static_cast<float>(StepReport.rider_pelvis_pitch_rad));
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
			Sample.GripRequest = InputCmd.grip_request;
			Sample.BullHeightMeters = RideState.bull.position_m.value.z;
			Sample.RiderLeanRad = StepReport.rider_pelvis_lean_rad;
			Sample.bHandAttached = RideState.riding_hand_attached;
			Telemetry->RecordSample(Sample);
		}

		if (UR8ReplaySubsystem* Replay = World->GetSubsystem<UR8ReplaySubsystem>())
		{
			const R8::Core::UeVector UePos = R8::Core::ToUnreal(RideState.bull.position_m);
			const R8::Core::UeQuaternion UeRot = R8::Core::ToUnreal(RideState.bull.orientation);

			FR8ReplayFrame Frame;
			Frame.Tick = static_cast<int64>(Tick);
			Frame.BullLocationCm = FVector(UePos.x, UePos.y, UePos.z);
			Frame.BullOrientation = FQuat(UeRot.x, UeRot.y, UeRot.z, UeRot.w).GetNormalized();
			Frame.RiderPelvisLeanRad = static_cast<float>(StepReport.rider_pelvis_lean_rad);
			Frame.RiderTorsoTwistRad = static_cast<float>(StepReport.rider_torso_twist_rad);
			Frame.RiderPelvisPitchRad = static_cast<float>(StepReport.rider_pelvis_pitch_rad);
			Replay->RecordFrame(Frame);
		}
	}

	// 4. Ride over: close out recording and tell the game mode.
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
		if (AR8RideGameMode* RideGM = Cast<AR8RideGameMode>(GetOwner()))
		{
			RideGM->NotifyRideCompleted(Evaluation.qualified, Evaluation.official_time_s, GetLastDiagnosis());
		}
	}
}
