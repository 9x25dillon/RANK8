// RANK//8 — Player controller: keyboard/gamepad -> UR8InputSampler, cameras, replay & bull selection

#include "Modes/R8PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Modes/R8RideGameMode.h"
#include "Modes/R8RideSessionComponent.h"
#include "Presentation/R8BullActor.h"
#include "Presentation/R8InputSampler.h"
#include "Presentation/R8RiderCharacter.h"
#include "RANK8.h"

namespace
{
UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* Action = NewObject<UInputAction>(Outer, FName(Name));
	Action->ValueType = Type;
	return Action;
}

void MapKeyTo2D(UInputMappingContext* Ctx, const UInputAction* Action, const FKey& Key, bool bToY, bool bNegate)
{
	FEnhancedActionKeyMapping& Mapping = Ctx->MapKey(Action, Key);
	if (bToY)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Ctx));
	}
	if (bNegate)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Ctx));
	}
}

FEnhancedActionKeyMapping& MapAnalog(UInputMappingContext* Ctx, const UInputAction* Action, const FKey& Key, float DeadZone, EDeadZoneType Type)
{
	FEnhancedActionKeyMapping& Mapping = Ctx->MapKey(Action, Key);
	UInputModifierDeadZone* DeadZoneMod = NewObject<UInputModifierDeadZone>(Ctx);
	DeadZoneMod->LowerThreshold = DeadZone;
	DeadZoneMod->Type = Type;
	Mapping.Modifiers.Add(DeadZoneMod);
	return Mapping;
}
} // namespace

AR8PlayerController::AR8PlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
}

void AR8PlayerController::BuildInputMapping()
{
	if (RideContext)
	{
		return;
	}

	PelvisAction = MakeAction(this, TEXT("IA_R8_Pelvis"), EInputActionValueType::Axis2D);
	TorsoAction = MakeAction(this, TEXT("IA_R8_Torso"), EInputActionValueType::Axis2D);
	LegSqueezeAction = MakeAction(this, TEXT("IA_R8_LegSqueeze"), EInputActionValueType::Axis1D);
	GripAction = MakeAction(this, TEXT("IA_R8_Grip"), EInputActionValueType::Axis1D);
	StabilityHoldAction = MakeAction(this, TEXT("IA_R8_StabilityHold"), EInputActionValueType::Axis1D);
	ReplayAction = MakeAction(this, TEXT("IA_R8_Replay"), EInputActionValueType::Boolean);
	ReplaySpeedAction = MakeAction(this, TEXT("IA_R8_ReplaySpeed"), EInputActionValueType::Boolean);
	ReadyAction = MakeAction(this, TEXT("IA_R8_Ready"), EInputActionValueType::Boolean);
	NewVariationAction = MakeAction(this, TEXT("IA_R8_NewVariation"), EInputActionValueType::Boolean);
	ResetAction = MakeAction(this, TEXT("IA_R8_Reset"), EInputActionValueType::Boolean);
	StepLeftAction = MakeAction(this, TEXT("IA_R8_StepLeft"), EInputActionValueType::Boolean);
	StepRightAction = MakeAction(this, TEXT("IA_R8_StepRight"), EInputActionValueType::Boolean);
	Bookmark1Action = MakeAction(this, TEXT("IA_R8_Bookmark1"), EInputActionValueType::Boolean);
	Bookmark2Action = MakeAction(this, TEXT("IA_R8_Bookmark2"), EInputActionValueType::Boolean);
	Bookmark3Action = MakeAction(this, TEXT("IA_R8_Bookmark3"), EInputActionValueType::Boolean);
	CameraAction = MakeAction(this, TEXT("IA_R8_Camera"), EInputActionValueType::Boolean);
	AssistPresetAction = MakeAction(this, TEXT("IA_R8_AssistPreset"), EInputActionValueType::Boolean);
	TelemetryAction = MakeAction(this, TEXT("IA_R8_Telemetry"), EInputActionValueType::Boolean);
	ChartAction = MakeAction(this, TEXT("IA_R8_Chart"), EInputActionValueType::Boolean);
	VectorsAction = MakeAction(this, TEXT("IA_R8_Vectors"), EInputActionValueType::Boolean);
	ExperienceModeAction = MakeAction(this, TEXT("IA_R8_Mode"), EInputActionValueType::Boolean);
	BullBookAction = MakeAction(this, TEXT("IA_R8_BullBook"), EInputActionValueType::Boolean);

	RideContext = NewObject<UInputMappingContext>(this, TEXT("IMC_R8_Ride"));
	UInputMappingContext* Ctx = RideContext;

	// Pelvis: X = lateral lean (right +), Y = fore/aft (forward +).
	MapKeyTo2D(Ctx, PelvisAction, EKeys::D, false, false);
	MapKeyTo2D(Ctx, PelvisAction, EKeys::A, false, true);
	MapKeyTo2D(Ctx, PelvisAction, EKeys::W, true, false);
	MapKeyTo2D(Ctx, PelvisAction, EKeys::S, true, true);
	MapAnalog(Ctx, PelvisAction, EKeys::Gamepad_Left2D, StickDeadZone, EDeadZoneType::Radial);

	// Torso & free-arm: X = SI twist (+ = CCW / LEFT), Y = free-arm elevation (+ = raise high, - = drop).
	MapKeyTo2D(Ctx, TorsoAction, EKeys::Left, false, false);
	MapKeyTo2D(Ctx, TorsoAction, EKeys::Right, false, true);
	MapKeyTo2D(Ctx, TorsoAction, EKeys::Up, true, false);
	MapKeyTo2D(Ctx, TorsoAction, EKeys::Down, true, true);
	{
		FEnhancedActionKeyMapping& Stick = MapAnalog(Ctx, TorsoAction, EKeys::Gamepad_Right2D, StickDeadZone, EDeadZoneType::Radial);
		UInputModifierNegate* FlipX = NewObject<UInputModifierNegate>(Ctx);
		FlipX->bY = false;
		FlipX->bZ = false;
		Stick.Modifiers.Add(FlipX);
	}

	Ctx->MapKey(LegSqueezeAction, EKeys::SpaceBar);
	MapAnalog(Ctx, LegSqueezeAction, EKeys::Gamepad_LeftTriggerAxis, TriggerDeadZone, EDeadZoneType::Axial);

	// Hold-to-grip (design §5.1): RT on gamepad; Right Shift, Right Mouse Button, or F on keyboard/mouse.
	Ctx->MapKey(GripAction, EKeys::RightShift);
	Ctx->MapKey(GripAction, EKeys::RightMouseButton);
	Ctx->MapKey(GripAction, EKeys::F);
	MapAnalog(Ctx, GripAction, EKeys::Gamepad_RightTriggerAxis, TriggerDeadZone, EDeadZoneType::Axial);

	Ctx->MapKey(StabilityHoldAction, EKeys::LeftShift);
	Ctx->MapKey(StabilityHoldAction, EKeys::Gamepad_LeftShoulder);

	Ctx->MapKey(ReplayAction, EKeys::Tab);
	Ctx->MapKey(ReplayAction, EKeys::Gamepad_RightShoulder);

	Ctx->MapKey(ReplaySpeedAction, EKeys::V);
	Ctx->MapKey(ReplaySpeedAction, EKeys::Gamepad_LeftShoulder);

	Ctx->MapKey(ReadyAction, EKeys::Enter);
	Ctx->MapKey(ReadyAction, EKeys::Gamepad_FaceButton_Bottom);

	Ctx->MapKey(NewVariationAction, EKeys::N);
	Ctx->MapKey(NewVariationAction, EKeys::Gamepad_FaceButton_Left);

	Ctx->MapKey(ResetAction, EKeys::R);
	Ctx->MapKey(ResetAction, EKeys::Gamepad_FaceButton_Right);

	Ctx->MapKey(StepLeftAction, EKeys::LeftBracket);
	Ctx->MapKey(StepLeftAction, EKeys::Gamepad_DPad_Left);

	Ctx->MapKey(StepRightAction, EKeys::RightBracket);
	Ctx->MapKey(StepRightAction, EKeys::Gamepad_DPad_Right);

	Ctx->MapKey(Bookmark1Action, EKeys::One);
	Ctx->MapKey(Bookmark2Action, EKeys::Two);
	Ctx->MapKey(Bookmark3Action, EKeys::Three);

	Ctx->MapKey(CameraAction, EKeys::C);
	Ctx->MapKey(CameraAction, EKeys::Gamepad_FaceButton_Top);

	Ctx->MapKey(AssistPresetAction, EKeys::G);

	Ctx->MapKey(TelemetryAction, EKeys::F1);
	Ctx->MapKey(TelemetryAction, EKeys::Gamepad_Special_Left);

	Ctx->MapKey(ChartAction, EKeys::F2);
	Ctx->MapKey(VectorsAction, EKeys::F3);
	Ctx->MapKey(ExperienceModeAction, EKeys::M);
	Ctx->MapKey(BullBookAction, EKeys::B);
}

void AR8PlayerController::AddMappingContextToPlayer()
{
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(RideContext, 0);
	}
}

void AR8PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInputMapping();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogRANK8, Error, TEXT("RANK8: InputComponent is not an EnhancedInputComponent; check Config/DefaultInput.ini."));
		return;
	}

	Input->BindAction(ReadyAction, ETriggerEvent::Started, this, &AR8PlayerController::OnReady);
	Input->BindAction(NewVariationAction, ETriggerEvent::Started, this, &AR8PlayerController::OnNewSeedVariation);
	Input->BindAction(ResetAction, ETriggerEvent::Started, this, &AR8PlayerController::OnResetToChute);
	Input->BindAction(ReplayAction, ETriggerEvent::Started, this, &AR8PlayerController::OnReplayToggle);
	Input->BindAction(ReplaySpeedAction, ETriggerEvent::Started, this, &AR8PlayerController::OnLeftBumperOrSpeed);
	Input->BindAction(StepLeftAction, ETriggerEvent::Started, this, &AR8PlayerController::OnStepLeft);
	Input->BindAction(StepRightAction, ETriggerEvent::Started, this, &AR8PlayerController::OnStepRight);
	Input->BindAction(Bookmark1Action, ETriggerEvent::Started, this, &AR8PlayerController::OnBookmark1);
	Input->BindAction(Bookmark2Action, ETriggerEvent::Started, this, &AR8PlayerController::OnBookmark2);
	Input->BindAction(Bookmark3Action, ETriggerEvent::Started, this, &AR8PlayerController::OnBookmark3);
	Input->BindAction(CameraAction, ETriggerEvent::Started, this, &AR8PlayerController::OnCycleCamera);
	Input->BindAction(AssistPresetAction, ETriggerEvent::Started, this, &AR8PlayerController::OnCycleAssistPreset);
	Input->BindAction(TelemetryAction, ETriggerEvent::Started, this, &AR8PlayerController::OnToggleTelemetry);
	Input->BindAction(ChartAction, ETriggerEvent::Started, this, &AR8PlayerController::OnToggleChart);
	Input->BindAction(VectorsAction, ETriggerEvent::Started, this, &AR8PlayerController::OnToggleVectors);
	Input->BindAction(ExperienceModeAction, ETriggerEvent::Started, this, &AR8PlayerController::OnCycleExperienceMode);
	Input->BindAction(BullBookAction, ETriggerEvent::Started, this, &AR8PlayerController::OnToggleBullBook);
}

void AR8PlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		BuildInputMapping();
		AddMappingContextToPlayer();
		SetInputMode(FInputModeGameOnly());
	}

	if (AR8RideGameMode* RideGM = GetRideGameMode())
	{
		if (UR8RideSessionComponent* Session = RideGM->GetRideSession())
		{
			Session->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);
		}
	}

	WireRiderIntoSession();
}

void AR8PlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	WireRiderIntoSession();
}

void AR8PlayerController::WireRiderIntoSession()
{
	AR8RiderCharacter* Rider = Cast<AR8RiderCharacter>(GetPawn());
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!Rider || !RideGM || !RideGM->GetRideSession())
	{
		return;
	}

	UR8RideSessionComponent* Session = RideGM->GetRideSession();
	if (!Session->RiderCharacter)
	{
		Session->RiderCharacter = Rider;
		UE_LOG(LogRANK8, Log, TEXT("RANK8: Possessed rider %s wired into ride session."), *Rider->GetName());
	}
	if (Session->RiderCharacter == Rider && Session->BullActor)
	{
		Rider->MountOnBull(Session->BullActor);
	}
}

void AR8PlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	GripWrapReminderSeconds = FMath::Max(0.0f, GripWrapReminderSeconds - DeltaTime);

	UR8InputSampler* Sampler = GetRiderSampler();
	const UEnhancedPlayerInput* Enhanced = Cast<UEnhancedPlayerInput>(PlayerInput);
	if (!Sampler || !Enhanced || !RideContext)
	{
		return;
	}

	const FVector2D Pelvis = Enhanced->GetActionValue(PelvisAction).Get<FVector2D>();
	const FVector2D Torso = Enhanced->GetActionValue(TorsoAction).Get<FVector2D>();
	const float LegSqueeze = Enhanced->GetActionValue(LegSqueezeAction).Get<float>();
	const float Grip = FMath::Clamp(Enhanced->GetActionValue(GripAction).Get<float>(), 0.0f, 1.0f);
	const float StabilityHold = Enhanced->GetActionValue(StabilityHoldAction).Get<float>();

	Sampler->SetPelvisInput(static_cast<float>(Pelvis.X), static_cast<float>(Pelvis.Y));
	Sampler->SetTorsoInput(static_cast<float>(Torso.X), static_cast<float>(Torso.Y));
	Sampler->SetHoldInput(LegSqueeze, Grip);

	if (Grip > 0.15f)
	{
		GripWrapReminderSeconds = 0.0f;
	}

	if (AR8RideGameMode* RideGM = GetRideGameMode())
	{
		if (UR8RideSessionComponent* Session = RideGM->GetRideSession())
		{
			Session->SetStabilityFocusHeld(RideGM->GetRidePhase() == ER8RidePhase::ActiveRide && StabilityHold > 0.5f);
		}
	}
}

void AR8PlayerController::OnReady()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM)
	{
		return;
	}

	const UR8InputSampler* Sampler = GetRiderSampler();
	const bool bGripHeld = bDebugForceWrap || (Sampler && Sampler->GetSampledInput().GripRequest > 0.15f);

	UR8RideSessionComponent* ReadySession = RideGM->GetRideSession();
	switch (RideGM->GetRidePhase())
	{
	case ER8RidePhase::PreRideChute:
		if (ReadySession && ReadySession->IsEventRevealing())
		{
			ReadySession->SkipEventReveal(); // first press: every result now; next press moves on
			return;
		}
		if (ReadySession && !ReadySession->CanStartRide())
		{
			// Event Night board is up (round resolved, sat out, or final): Enter advances the card.
			ReadySession->PrepareNextModeAttempt();
			RideGM->ResetToChute();
			return;
		}
		if (!bGripHeld)
		{
			GripWrapReminderSeconds = 2.5f;
			UE_LOG(LogRANK8, Log, TEXT("RANK8: Hold grip (RT / R-Shift / RMB / F) to wrap the bull rope before nodding."));
			return;
		}
		RideGM->RequestReady();
		break;
	case ER8RidePhase::QualifiedHorn:
	case ER8RidePhase::BuckOff:
		if (ReadySession && ReadySession->IsEventRevealing())
		{
			ReadySession->SkipEventReveal();
			return;
		}
		if (UR8RideSessionComponent* Session = RideGM->GetRideSession())
		{
			Session->PrepareNextModeAttempt();
		}
		RideGM->ResetToChute();
		if (ReadySession && !ReadySession->CanStartRide())
		{
			break; // the board shows the sat-out short go or the final standings first
		}
		if (bGripHeld)
		{
			RideGM->RequestReady();
		}
		else
		{
			GripWrapReminderSeconds = 2.5f;
		}
		break;
	default:
		break;
	}
}

void AR8PlayerController::R8Demo(int32 bOn)
{
	if (AR8RideGameMode* RideGM = GetRideGameMode(); RideGM && RideGM->GetRideSession())
	{
		RideGM->GetRideSession()->SetAutopilot(bOn != 0);
		bDebugForceWrap = bOn != 0;
		UE_LOG(LogRANK8, Log, TEXT("RANK8: Autopilot %s."), bOn != 0 ? TEXT("on (demo rides, no score)") : TEXT("off"));
	}
}

void AR8PlayerController::OnNewSeedVariation()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession() || RideGM->GetRidePhase() == ER8RidePhase::ActiveRide ||
		RideGM->GetRideSession()->IsDrawLocked())
	{
		return;
	}
	RideGM->GetRideSession()->BullSeed += 1;
	OnResetToChute();
}

void AR8PlayerController::OnResetToChute()
{
	if (AR8RideGameMode* RideGM = GetRideGameMode())
	{
		RideGM->ResetToChute();
	}
	if (UR8InputSampler* Sampler = GetRiderSampler())
	{
		Sampler->ResetInput();
	}
}

void AR8PlayerController::OnReplayToggle()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (RideGM && RideGM->GetRideSession())
	{
		RideGM->GetRideSession()->ToggleReplay();
	}
}

void AR8PlayerController::OnLeftBumperOrSpeed()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession() || RideGM->GetRidePhase() == ER8RidePhase::ActiveRide)
	{
		return;
	}
	RideGM->GetRideSession()->CycleReplaySpeed();
}

void AR8PlayerController::OnStepLeft()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession())
	{
		return;
	}
	if (RideGM->GetRidePhase() == ER8RidePhase::PreRideChute)
	{
		if (!RideGM->GetRideSession()->IsDrawLocked())
		{
			RideGM->GetRideSession()->CycleBullProfile(-1);
			OnResetToChute();
		}
	}
	else if (RideGM->GetRidePhase() != ER8RidePhase::ActiveRide)
	{
		RideGM->GetRideSession()->ScrubReplayFrames(-6); // 50 ms step back
	}
}

void AR8PlayerController::OnStepRight()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession())
	{
		return;
	}
	if (RideGM->GetRidePhase() == ER8RidePhase::PreRideChute)
	{
		if (!RideGM->GetRideSession()->IsDrawLocked())
		{
			RideGM->GetRideSession()->CycleBullProfile(1);
			OnResetToChute();
		}
	}
	else if (RideGM->GetRidePhase() != ER8RidePhase::ActiveRide)
	{
		RideGM->GetRideSession()->ScrubReplayFrames(6); // 50 ms step forward
	}
}

void AR8PlayerController::OnBookmark1()
{
	if (AR8RideGameMode* RideGM = GetRideGameMode(); RideGM && RideGM->GetRideSession())
	{
		RideGM->GetRideSession()->JumpToReplayBookmark(0);
	}
}

void AR8PlayerController::OnBookmark2()
{
	if (AR8RideGameMode* RideGM = GetRideGameMode(); RideGM && RideGM->GetRideSession())
	{
		RideGM->GetRideSession()->JumpToReplayBookmark(1);
	}
}

void AR8PlayerController::OnBookmark3()
{
	if (AR8RideGameMode* RideGM = GetRideGameMode(); RideGM && RideGM->GetRideSession())
	{
		RideGM->GetRideSession()->JumpToReplayBookmark(2);
	}
}

void AR8PlayerController::OnCycleCamera()
{
	if (AR8RiderCharacter* Rider = Cast<AR8RiderCharacter>(GetPawn()))
	{
		Rider->CycleCameraMode();
	}
}

void AR8PlayerController::OnCycleAssistPreset()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession() || RideGM->GetRidePhase() == ER8RidePhase::ActiveRide)
	{
		return;
	}
	RideGM->GetRideSession()->CycleAssistPreset();
}

void AR8PlayerController::R8Seed(int32 BullSeed)
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession())
	{
		return;
	}
	RideGM->GetRideSession()->BullSeed = FMath::Max(1, BullSeed);
	OnResetToChute();
	UE_LOG(LogRANK8, Log, TEXT("RANK8: Bull seed set to %d."), FMath::Max(1, BullSeed));
}

void AR8PlayerController::R8Bull(const FString& ProfileId)
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession())
	{
		return;
	}
	if (RideGM->GetRideSession()->SelectBullProfile(ProfileId))
	{
		OnResetToChute();
	}
}

void AR8PlayerController::R8Replay()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession() || !RideGM->GetRideSession()->StartReplay())
	{
		UE_LOG(LogRANK8, Log, TEXT("RANK8: Nothing to replay (ride still running, or none recorded)."));
	}
}

void AR8PlayerController::OnToggleTelemetry()
{
	bShowTelemetry = !bShowTelemetry;
}

void AR8PlayerController::OnToggleChart()
{
	bShowChart = !bShowChart;
}

void AR8PlayerController::OnToggleVectors()
{
	bShowVectors = !bShowVectors;
}

void AR8PlayerController::OnCycleExperienceMode()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM || !RideGM->GetRideSession() || RideGM->GetRidePhase() == ER8RidePhase::ActiveRide)
	{
		return;
	}
	RideGM->GetRideSession()->CycleExperienceMode();
	OnResetToChute();
}

void AR8PlayerController::OnToggleBullBook()
{
	bShowBullBook = !bShowBullBook;
}

UR8InputSampler* AR8PlayerController::GetRiderSampler() const
{
	if (const AR8RiderCharacter* Rider = Cast<AR8RiderCharacter>(GetPawn()))
	{
		return Rider->GetInputSampler();
	}
	return nullptr;
}

AR8RideGameMode* AR8PlayerController::GetRideGameMode() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<AR8RideGameMode>() : nullptr;
}
