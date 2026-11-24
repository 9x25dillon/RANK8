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
	return UTF8_TO_TCHAR(LastEvaluation.diagnosis.c_str());
}

void UR8RideSessionComponent::BeginSession()
{
	int32 EffectiveHz = FMath::Max(1, TargetSimulationHz);
	int32 EffectiveQualSeconds = FMath::Max(1, QualificationDurationSeconds);
	uint32 EffectiveRulesetVersion = 1;

	if (RulesetData)
	{
		EffectiveHz = FMath::Max(1, RulesetData->SimulationHz);
		EffectiveQualSeconds = FMath::Max(1, FMath::RoundToInt(RulesetData->QualificationTimeSeconds));
		EffectiveRulesetVersion = static_cast<uint32>(FMath::Max(1, RulesetData->RulesetVersion));
		TargetSimulationHz = EffectiveHz;
		QualificationDurationSeconds = EffectiveQualSeconds;
	}

	R8::Core::RideClockConfig ClockConfig;
	ClockConfig.dt_numerator_s = 1;
	ClockConfig.dt_denominator_s = static_cast<std::uint32_t>(EffectiveHz);
	ClockConfig.qualification_duration_s = static_cast<std::uint32_t>(EffectiveQualSeconds);
	RideClock = R8::Core::R8RideClock(ClockConfig);

	ActiveRuleset = R8::Rules::RulesetConfig{};
	ActiveRuleset.ruleset_version = EffectiveRulesetVersion;
	ActiveRuleset.qualification_duration_s = static_cast<double>(EffectiveQualSeconds);

	R8::BullAI::BullProfileParams BullParams;
	if (BullActor && BullActor->BullProfile)
	{
		BullParams.mass_kg = BullActor->BullProfile->MassKg;
		BullParams.recovery_skill = BullActor->BullProfile->RecoverySkill;
		BullParams.calibration_verified = BullActor->BullProfile->bIsCalibrationVerified;
		switch (BullActor->BullProfile->TurnPreference)
		{
		case ER8TurnPreference::Left:
			BullParams.turn_preference = R8::BullAI::TurnPreference::Left;
			break;
		case ER8TurnPreference::Right:
			BullParams.turn_preference = R8::BullAI::TurnPreference::Right;
			break;
		default:
			BullParams.turn_preference = R8::BullAI::TurnPreference::Balanced;
			break;
		}
	}

	BullPolicy.Reset(static_cast<std::uint64_t>(BullSeed), BullParams);
	DynamicsWorld = R8::Dynamics::R8DynamicsWorld(
		R8::Dynamics::DirtContactProfile{},
		R8::Dynamics::RiderBodyParams{},
		BullParams.mass_kg);

	RideState = R8::Core::RideState{};
	RideState.session.bull_seed = static_cast<std::uint64_t>(BullSeed);
	RideState.session.session_seed = static_cast<std::uint64_t>(SessionSeed);
	RideState.session.ruleset_version = EffectiveRulesetVersion;
	RideState.phase = R8::Core::RidePhase::Active;
	DynamicsWorld.Reset(RideState);

	RecordedEvents.clear();
	LastEvaluation = R8::Rules::RideEvaluationResult{};
	CommandSequence = 0;
	bHornEmitted = false;
	StepAccumulatorSeconds = 0.0;
	bSessionActive = true;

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
	bSessionActive = false;
	bHornEmitted = false;
	CommandSequence = 0;
	RideClock.Reset(0);
	RecordedEvents.clear();
	LastEvaluation = R8::Rules::RideEvaluationResult{};
	RideState = R8::Core::RideState{};
	RideState.phase = R8::Core::RidePhase::Ready;
	DynamicsWorld.Reset(RideState);
	StepAccumulatorSeconds = 0.0;

	// Snap presentation back to the start pose.
	if (BullActor)
	{
		BullActor->ApplyCoreBodyState(RideState.bull);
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

void UR8RideSessionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bSessionActive)
	{
		return;
	}

	const double FixedDtSeconds = 1.0 / static_cast<double>(FMath::Max(1, TargetSimulationHz));
	// Clamp large frame hitches to prevent spiral-of-death sub-stepping.
	const double ClampedDelta = FMath::Min(static_cast<double>(DeltaTime), 0.1);
	StepAccumulatorSeconds += ClampedDelta;

	while (bSessionActive && StepAccumulatorSeconds >= FixedDtSeconds)
	{
		StepSimulationFixed(FixedDtSeconds);
		StepAccumulatorSeconds -= FixedDtSeconds;
	}
}

void UR8RideSessionComponent::StepSimulationFixed(double FixedDtSeconds)
{
	RideClock.Advance(1);
	const std::uint64_t Tick = RideClock.Tick();
	const double SimTimeS = RideClock.TimeSeconds();
	RideState.simulation_tick = Tick;

	// 1. Sample player input into Core contract.
	R8::Core::RideInputCommand InputCmd{};
	InputCmd.simulation_tick = Tick;
	InputCmd.command_sequence = ++CommandSequence;
	InputCmd.grip_request = 1.0F;

	if (RiderCharacter)
	{
		if (const UR8InputSampler* Sampler = RiderCharacter->GetInputSampler())
		{
			InputCmd = Sampler->BuildCoreInputCommand(Tick, CommandSequence, 0);
		}
	}

	// 2. Step BullPolicy -> RiderController -> DynamicsWorld.
	const R8::BullAI::BullActuatorCommand BullCmd =
		BullPolicy.EvaluateTick(Tick, SimTimeS, DynamicsWorld.IsBullGrounded());

	const R8::Rider::RiderActuatorCommand RiderCmd = RiderController.ComputeCommand(
		InputCmd,
		DynamicsWorld.RiderLeanRad(),
		DynamicsWorld.RiderLeanVelRadps(),
		DynamicsWorld.RiderTwistRad(),
		DynamicsWorld.RiderTwistVelRadps());

	const R8::Dynamics::DynamicsStepReport StepReport =
		DynamicsWorld.Step(RideState, BullCmd, RiderCmd, InputCmd, FixedDtSeconds);

	for (const R8::Core::RideEvent& Ev : StepReport.emitted_events)
	{
		RecordedEvents.push_back(Ev);
	}

	if (!bHornEmitted && RideClock.HasReachedQualification())
	{
		bHornEmitted = true;
		R8::Core::RideEvent HornEvent{};
		HornEvent.event_id = static_cast<std::uint64_t>(RecordedEvents.size() + 1);
		HornEvent.time.tick = RideClock.QualificationTick();
		HornEvent.type = R8::Core::RideEventType::Horn;
		HornEvent.source = R8::Core::RideEventSource::Rules;
		HornEvent.rule_effect = R8::Core::RuleEffect::Qualify;
		RecordedEvents.push_back(HornEvent);
	}

	// 3. Push authoritative simulation state to Presentation actors & Replay/Telemetry.
	if (BullActor)
	{
		BullActor->ApplyCoreBodyState(RideState.bull);
	}
	if (RiderCharacter)
	{
		RiderCharacter->ApplySimulatedPosture(
			static_cast<float>(StepReport.rider_pelvis_lean_rad),
			static_cast<float>(StepReport.rider_torso_twist_rad));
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
			Replay->RecordFrame(Frame);
		}
	}

	// 4. Evaluate authoritative rules.
	LastEvaluation = R8::Rules::R8RulesEvaluator::Evaluate(RideClock, RecordedEvents, ActiveRuleset);
	if (LastEvaluation.completed)
	{
		bSessionActive = false;
		RideState.phase = LastEvaluation.qualified
			? R8::Core::RidePhase::Qualified
			: R8::Core::RidePhase::Failed;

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

		if (AR8RideGameMode* RideGM = Cast<AR8RideGameMode>(GetOwner()))
		{
			RideGM->NotifyRideCompleted(
				LastEvaluation.qualified,
				LastEvaluation.official_time_s,
				GetLastDiagnosis());
		}
	}
}
