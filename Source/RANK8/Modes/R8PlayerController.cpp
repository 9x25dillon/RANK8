// RANK//8 — Player controller: keyboard/gamepad -> UR8InputSampler (R8-011)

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

/** Map one digital key onto a 2D axis: +X by default, optionally swizzled to Y and/or negated. */
void MapKeyTo2D(UInputMappingContext* Ctx, const UInputAction* Action, const FKey& Key, bool bToY, bool bNegate)
{
	FEnhancedActionKeyMapping& Mapping = Ctx->MapKey(Action, Key);
	if (bToY)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Ctx)); // default order YXZ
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
	OpenHandAction = MakeAction(this, TEXT("IA_R8_OpenHand"), EInputActionValueType::Axis1D);
	ReadyAction = MakeAction(this, TEXT("IA_R8_Ready"), EInputActionValueType::Boolean);
	ResetAction = MakeAction(this, TEXT("IA_R8_Reset"), EInputActionValueType::Boolean);
	TelemetryAction = MakeAction(this, TEXT("IA_R8_Telemetry"), EInputActionValueType::Boolean);

	RideContext = NewObject<UInputMappingContext>(this, TEXT("IMC_R8_Ride"));
	UInputMappingContext* Ctx = RideContext;

	// Pelvis: X = lateral lean (right +), Y = fore/aft (forward +).
	MapKeyTo2D(Ctx, PelvisAction, EKeys::D, false, false);
	MapKeyTo2D(Ctx, PelvisAction, EKeys::A, false, true);
	MapKeyTo2D(Ctx, PelvisAction, EKeys::W, true, false);
	MapKeyTo2D(Ctx, PelvisAction, EKeys::S, true, true);
	MapAnalog(Ctx, PelvisAction, EKeys::Gamepad_Left2D, StickDeadZone, EDeadZoneType::Radial);

	// Torso: X = SI twist (+ = counter-clockwise from above, i.e. LEFT), Y = extension (up +).
	// So Left arrow / stick-left give +X and Right gives -X.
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

	Ctx->MapKey(OpenHandAction, EKeys::F);
	MapAnalog(Ctx, OpenHandAction, EKeys::Gamepad_RightTriggerAxis, TriggerDeadZone, EDeadZoneType::Axial);

	Ctx->MapKey(ReadyAction, EKeys::Enter);
	Ctx->MapKey(ReadyAction, EKeys::Gamepad_FaceButton_Bottom);

	Ctx->MapKey(ResetAction, EKeys::R);
	Ctx->MapKey(ResetAction, EKeys::Gamepad_FaceButton_Right);

	Ctx->MapKey(TelemetryAction, EKeys::F1);
	Ctx->MapKey(TelemetryAction, EKeys::Gamepad_Special_Left);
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

	// Axes are polled in PlayerTick; only the discrete actions bind events.
	Input->BindAction(ReadyAction, ETriggerEvent::Started, this, &AR8PlayerController::OnReady);
	Input->BindAction(ResetAction, ETriggerEvent::Started, this, &AR8PlayerController::OnResetToChute);
	Input->BindAction(TelemetryAction, ETriggerEvent::Started, this, &AR8PlayerController::OnToggleTelemetry);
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

	// Sample input before the session steps, so a frame's input reaches the same frame's ticks.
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

	UR8InputSampler* Sampler = GetRiderSampler();
	const UEnhancedPlayerInput* Enhanced = Cast<UEnhancedPlayerInput>(PlayerInput);
	if (!Sampler || !Enhanced || !RideContext)
	{
		return;
	}

	const FVector2D Pelvis = Enhanced->GetActionValue(PelvisAction).Get<FVector2D>();
	const FVector2D Torso = Enhanced->GetActionValue(TorsoAction).Get<FVector2D>();
	const float LegSqueeze = Enhanced->GetActionValue(LegSqueezeAction).Get<float>();
	const float OpenHand = FMath::Clamp(Enhanced->GetActionValue(OpenHandAction).Get<float>(), 0.0f, 1.0f);

	// Two keys on one axis (e.g. A+D) sum to zero; diagonals can exceed 1, so the sampler clamps.
	Sampler->SetPelvisInput(static_cast<float>(Pelvis.X), static_cast<float>(Pelvis.Y));
	Sampler->SetTorsoInput(static_cast<float>(Torso.X), static_cast<float>(Torso.Y));
	Sampler->SetHoldInput(LegSqueeze, 1.0f - OpenHand);
}

void AR8PlayerController::OnReady()
{
	AR8RideGameMode* RideGM = GetRideGameMode();
	if (!RideGM)
	{
		return;
	}

	switch (RideGM->GetRidePhase())
	{
	case ER8RidePhase::PreRideChute:
		RideGM->RequestReady();
		break;
	case ER8RidePhase::QualifiedHorn:
	case ER8RidePhase::BuckOff:
		// Retry with the same seeds: back to the chute, then straight out.
		RideGM->ResetToChute();
		RideGM->RequestReady();
		break;
	default:
		break;
	}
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
