#include "Characters/BabelPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Core/BabelTags.h"
#include "Game/BabelGameMode.h"
#include "UI/BabelHUD.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "TowerOfBabel.h"

ABabelPlayerCharacter::ABabelPlayerCharacter()
{
	// Brawn Sterkfoot, the bruiser: STR 17 DEX 14 INT 10 LUCK 12, greatsword 9 + 1d6, Blades: Expert.
	// Stats, kit and training come from the champion catalog via the build component; the light chain and
	// heavy attack are built from the equipped weapon.
	ChampionId = TEXT("Brawn");
	ChampionName = NSLOCTEXT("Babel", "Brawn", "Brawn Sterkfoot");
	Team = 0;

	// Fixed isometric camera matching the reference shots: about 45 degrees down, long arm, narrow FOV.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->SetRelativeRotation(FRotator(-45.f, -45.f, 0.f));
	CameraBoom->TargetArmLength = 1600.f;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 8.f;
	CameraBoom->bInheritPitch = false;
	CameraBoom->bInheritYaw = false;
	CameraBoom->bInheritRoll = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(35.f);
	Camera->bUsePawnControlRotation = false;
}

void ABabelPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	OnHitTaken.AddDynamic(this, &ABabelPlayerCharacter::HandleHitTaken);
	OnHitLanded.AddDynamic(this, &ABabelPlayerCharacter::HandleHitLanded);
	OnPerfectDodge.AddDynamic(this, &ABabelPlayerCharacter::HandlePerfectDodge);
}

// ---------------------------------------------------------------------------------------------------------------------
// Input

void ABabelPlayerCharacter::BuildDefaultInput()
{
	if (MappingContext && MoveAction && LightAttackAction && HeavyAttackAction && WeaponArtAction && DodgeAction && BlockAction && LockOnAction && SheetAction && RerollAction && UltimateAction && BorrowedAction && PauseAction && OptionActions.Num() == 4)
	{
		return;
	}

	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LightAttackAction = NewObject<UInputAction>(this, TEXT("IA_LightAttack"));
	HeavyAttackAction = NewObject<UInputAction>(this, TEXT("IA_HeavyAttack"));
	WeaponArtAction = NewObject<UInputAction>(this, TEXT("IA_WeaponArt"));
	DodgeAction = NewObject<UInputAction>(this, TEXT("IA_Dodge"));
	BlockAction = NewObject<UInputAction>(this, TEXT("IA_Block"));
	LockOnAction = NewObject<UInputAction>(this, TEXT("IA_LockOn"));
	SheetAction = NewObject<UInputAction>(this, TEXT("IA_Sheet"));
	SheetAction->bTriggerWhenPaused = true;
	UltimateAction = NewObject<UInputAction>(this, TEXT("IA_Ultimate"));
	BorrowedAction = NewObject<UInputAction>(this, TEXT("IA_Borrowed"));
	PauseAction = NewObject<UInputAction>(this, TEXT("IA_Pause"));
	PauseAction->bTriggerWhenPaused = true;
	RerollAction = NewObject<UInputAction>(this, TEXT("IA_Reroll"));
	RerollAction->bTriggerWhenPaused = true;
	OptionActions.Reset();
	for (int32 i = 0; i < 4; ++i)
	{
		UInputAction* Option = NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_Option%d"), i + 1));
		Option->bTriggerWhenPaused = true;
		OptionActions.Add(Option);
	}

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));

	// WASD into one 2D axis: X = right, Y = forward.
	auto MapAxisKey = [this](FKey Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = MappingContext->MapKey(MoveAction, Key);
		if (bSwizzle)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(MappingContext);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
		}
	};
	MapAxisKey(EKeys::W, true, false);
	MapAxisKey(EKeys::S, true, true);
	MapAxisKey(EKeys::A, false, true);
	MapAxisKey(EKeys::D, false, false);

	FEnhancedActionKeyMapping& Stick = MappingContext->MapKey(MoveAction, EKeys::Gamepad_Left2D);
	UInputModifierDeadZone* DeadZone = NewObject<UInputModifierDeadZone>(MappingContext);
	DeadZone->LowerThreshold = 0.2f;
	Stick.Modifiers.Add(DeadZone);

	MappingContext->MapKey(LightAttackAction, EKeys::LeftMouseButton);
	MappingContext->MapKey(LightAttackAction, EKeys::Gamepad_RightShoulder);
	MappingContext->MapKey(HeavyAttackAction, EKeys::RightMouseButton);
	MappingContext->MapKey(HeavyAttackAction, EKeys::Gamepad_RightTrigger);
	MappingContext->MapKey(WeaponArtAction, EKeys::Q);
	MappingContext->MapKey(WeaponArtAction, EKeys::Gamepad_FaceButton_Top);
	MappingContext->MapKey(DodgeAction, EKeys::SpaceBar);
	MappingContext->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);
	MappingContext->MapKey(BlockAction, EKeys::LeftShift);
	MappingContext->MapKey(BlockAction, EKeys::Gamepad_LeftShoulder);
	MappingContext->MapKey(LockOnAction, EKeys::Tab);
	MappingContext->MapKey(LockOnAction, EKeys::MiddleMouseButton);
	MappingContext->MapKey(LockOnAction, EKeys::Gamepad_RightThumbstick);
	MappingContext->MapKey(SheetAction, EKeys::C);
	MappingContext->MapKey(SheetAction, EKeys::Gamepad_Special_Left);
	MappingContext->MapKey(UltimateAction, EKeys::F);
	MappingContext->MapKey(UltimateAction, EKeys::Gamepad_LeftTrigger);
	MappingContext->MapKey(BorrowedAction, EKeys::E);
	MappingContext->MapKey(BorrowedAction, EKeys::Gamepad_LeftThumbstick);
	MappingContext->MapKey(PauseAction, EKeys::Escape);
	MappingContext->MapKey(PauseAction, EKeys::P);
	MappingContext->MapKey(PauseAction, EKeys::Gamepad_Special_Right);
	MappingContext->MapKey(RerollAction, EKeys::R);
	MappingContext->MapKey(RerollAction, EKeys::Gamepad_FaceButton_Left);

	const FKey OptionKeys[4] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	const FKey OptionPads[4] = { EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Down };
	for (int32 i = 0; i < 4; ++i)
	{
		MappingContext->MapKey(OptionActions[i], OptionKeys[i]);
		MappingContext->MapKey(OptionActions[i], OptionPads[i]);
	}
}

void ABabelPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	BuildDefaultInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->ClearAllMappings();
			Subsystem->AddMappingContext(MappingContext, 0);
		}
		PC->bShowMouseCursor = true;
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogBabel, Error, TEXT("Enhanced Input is not the default input component. Check Config/DefaultInput.ini."));
		return;
	}

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABabelPlayerCharacter::OnMove);
	Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnMove);
	Input->BindAction(LightAttackAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnLight);
	Input->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnHeavy);
	Input->BindAction(DodgeAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnDodge);
	Input->BindAction(DodgeAction, ETriggerEvent::Triggered, this, &ABabelPlayerCharacter::OnDodgeHeld);
	Input->BindAction(DodgeAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnDodgeReleased);
	Input->BindAction(WeaponArtAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnWeaponArt);
	Input->BindAction(BlockAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnBlockStarted);
	Input->BindAction(BlockAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnBlockReleased);
	Input->BindAction(LockOnAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnToggleLock);
	Input->BindAction(SheetAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnToggleSheet);
	Input->BindAction(RerollAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnReroll);
	Input->BindAction(UltimateAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnUltimate);
	Input->BindAction(BorrowedAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnBorrowed);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnPause);
	if (OptionActions.Num() == 4)
	{
		Input->BindAction(OptionActions[0], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnOption1);
		Input->BindAction(OptionActions[1], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnOption2);
		Input->BindAction(OptionActions[2], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnOption3);
		Input->BindAction(OptionActions[3], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnOption4);
	}
}

FVector ABabelPlayerCharacter::CameraRelative(const FVector2D& Input) const
{
	const float Yaw = CameraBoom ? CameraBoom->GetComponentRotation().Yaw : 0.f;
	const FRotator YawRot(0.f, Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	return Forward * Input.Y + Right * Input.X;
}

FVector ABabelPlayerCharacter::GetAimInputDirection() const
{
	// The stick, even mid-combo when movement is locked: you aim the next swing by pushing toward an enemy.
	return LastMoveInput.IsNearlyZero() ? FVector::ZeroVector : CameraRelative(LastMoveInput).GetSafeNormal2D();
}

void ABabelPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	LastMoveInput = BabelMovement::ShapeStick(Value.Get<FVector2D>(), StickDeadZone);
	if (!CanMove() || LastMoveInput.IsNearlyZero())
	{
		return;
	}
	const FVector World = CameraRelative(LastMoveInput);
	AddMovementInput(World.GetSafeNormal(), FMath::Min(1.f, LastMoveInput.Size()));
}

void ABabelPlayerCharacter::OnLight(const FInputActionValue& Value) { if (!TryAction(EBabelBufferedAction::Light)) Buffer(EBabelBufferedAction::Light); }
void ABabelPlayerCharacter::OnHeavy(const FInputActionValue& Value) { if (!TryAction(EBabelBufferedAction::Heavy)) Buffer(EBabelBufferedAction::Heavy); }
void ABabelPlayerCharacter::OnDodge(const FInputActionValue& Value)
{
	DodgePressTime = GetWorld()->GetTimeSeconds();
	if (!TryAction(EBabelBufferedAction::Dodge))
	{
		Buffer(EBabelBufferedAction::Dodge);
	}
}

void ABabelPlayerCharacter::OnBorrowed(const FInputActionValue& Value)
{
	if (!TryAction(EBabelBufferedAction::Borrowed) && HasBorrowed())
	{
		Buffer(EBabelBufferedAction::Borrowed);
	}
}

void ABabelPlayerCharacter::OnPause(const FInputActionValue& Value)
{
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->TogglePauseMenu();
	}
}

void ABabelPlayerCharacter::OnUltimate(const FInputActionValue& Value)
{
	if (TryUltimate())
	{
		AddTrauma(0.5f);
	}
}

void ABabelPlayerCharacter::OnDodgeHeld(const FInputActionValue& Value)
{
	if (!IsSprinting() && GetWorld()->GetTimeSeconds() - DodgePressTime >= SprintHoldDelay && !LastMoveInput.IsNearlyZero())
	{
		SetWantsSprint(true);
	}
}

void ABabelPlayerCharacter::OnDodgeReleased(const FInputActionValue& Value)
{
	SetWantsSprint(false);
}

void ABabelPlayerCharacter::OnWeaponArt(const FInputActionValue& Value)
{
	// Only buffer when the art is off cooldown: a press during cooldown shouldn't fire seconds later.
	if (!TryAction(EBabelBufferedAction::WeaponArt) && IsWeaponArtReady())
	{
		Buffer(EBabelBufferedAction::WeaponArt);
	}
}

void ABabelPlayerCharacter::OnBlockStarted(const FInputActionValue& Value)
{
	bBlockHeld = true;
	TryBlock();
}

void ABabelPlayerCharacter::OnBlockReleased(const FInputActionValue& Value)
{
	bBlockHeld = false;
	StopBlocking();
}

void ABabelPlayerCharacter::OnToggleLock(const FInputActionValue& Value)
{
	if (IsLockedOn())
	{
		SetLockTarget(nullptr);
	}
	else
	{
		SetLockTarget(FindNearestEnemy(2000.f));
	}
}

void ABabelPlayerCharacter::ChooseOption(int32 Index)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (GM && GM->IsPauseMenuOpen())
	{
		GM->ChoosePauseOption(Index);
		return;
	}
	const bool bChoosing = GM && (GM->GetPhase() == EBabelRunPhase::Reward || GM->GetPhase() == EBabelRunPhase::RunOver
		|| GM->GetPhase() == EBabelRunPhase::Victory || GM->GetPhase() == EBabelRunPhase::ChampionSelect);
	if (bChoosing || !GM)
	{
		if (GM)
		{
			GM->ChooseOption(Index);
		}
		return;
	}

	// In a fight the same keys are the skill bar. Buffer only skills that are off cooldown.
	const EBabelBufferedAction Action = static_cast<EBabelBufferedAction>(static_cast<uint8>(EBabelBufferedAction::Skill1) + FMath::Clamp(Index, 0, 3));
	if (!TryAction(Action) && IsSkillReady(Index))
	{
		Buffer(Action);
	}
}

void ABabelPlayerCharacter::OnReroll(const FInputActionValue& Value)
{
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->RerollCurrent();
	}
}

void ABabelPlayerCharacter::OnToggleSheet(const FInputActionValue& Value)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ABabelHUD* HUD = Cast<ABabelHUD>(PC->GetHUD()))
		{
			HUD->ToggleSheet();
		}
	}
}

bool ABabelPlayerCharacter::TryAction(EBabelBufferedAction Action)
{
	switch (Action)
	{
	case EBabelBufferedAction::Light: return TryLightAttack();
	case EBabelBufferedAction::Heavy: return TryHeavyAttack();
	case EBabelBufferedAction::Dodge: return TryDodge(CameraRelative(LastMoveInput));
	case EBabelBufferedAction::WeaponArt: return TryWeaponArt();
	case EBabelBufferedAction::Skill1: return TrySkill(0);
	case EBabelBufferedAction::Skill2: return TrySkill(1);
	case EBabelBufferedAction::Skill3: return TrySkill(2);
	case EBabelBufferedAction::Skill4: return TrySkill(3);
	case EBabelBufferedAction::Borrowed: return TryBorrowed();
	default: return false;
	}
}

void ABabelPlayerCharacter::Buffer(EBabelBufferedAction Action)
{
	BufferedAction = Action;
	BufferedAt = GetWorld()->GetTimeSeconds();
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick, camera, feel

void ABabelPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (BufferedAction != EBabelBufferedAction::None)
	{
		if (GetWorld()->GetTimeSeconds() - BufferedAt > InputBufferSeconds)
		{
			BufferedAction = EBabelBufferedAction::None;
		}
		else if (TryAction(BufferedAction))
		{
			BufferedAction = EBabelBufferedAction::None;
		}
	}

	// Holding block through an attack or dodge raises the guard again as soon as it can.
	if (bBlockHeld && !HasStateTag(BabelTags::State_Blocking) && CanMove())
	{
		TryBlock();
	}

	UpdateCamera(DeltaSeconds);
}

void ABabelPlayerCharacter::OnSpecialMoveReleased(const FBabelWeaponArt& Move)
{
	switch (Move.Kind)
	{
	case EBabelArtKind::Leap:   AddTrauma(0.25f); break; // the big one comes on landing
	case EBabelArtKind::Burst:
	case EBabelArtKind::Wave:   AddTrauma(0.35f); break;
	case EBabelArtKind::Nova:
	case EBabelArtKind::Zone:   AddTrauma(0.2f); break;
	case EBabelArtKind::Warcry: AddTrauma(0.3f); break;
	case EBabelArtKind::Blink:  AddTrauma(0.15f); break;
	default:                    AddTrauma(0.1f); break;
	}
}

void ABabelPlayerCharacter::AddTrauma(float Amount)
{
	Trauma = FMath::Clamp(Trauma + Amount, 0.f, 1.f);
}

void ABabelPlayerCharacter::UpdateCamera(float DeltaSeconds)
{
	if (!Camera || !CameraBoom)
	{
		return;
	}

	// Frame the fight: drift toward the lock target so both fighters stay on screen.
	FVector DesiredFraming = FVector::ZeroVector;
	if (ABabelCharacter* Target = GetLockTarget())
	{
		DesiredFraming = (Target->GetActorLocation() - GetActorLocation()) * LockFraming;
		DesiredFraming.Z = 0.f;
	}
	else
	{
		// Not locked on in a crowd: lean the frame toward the nearby enemies so their telegraphs stay on screen.
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0;
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			if (*It != this && !It->IsDead() && It->GetTeam() != GetTeam() && FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation()) < FMath::Square(1100.f))
			{
				Sum += It->GetActorLocation();
				++Count;
			}
		}
		if (Count > 0)
		{
			DesiredFraming = (Sum / Count - GetActorLocation()) * 0.2f;
			DesiredFraming.Z = 0.f;
		}
	}

	// Zoom punch: in fast, out slow (real time, so it still plays during slow-mo).
	const float RealDelta = FApp::GetDeltaTime();
	FovPunch = FMath::FInterpTo(FovPunch, 0.f, RealDelta, 4.f);
	Camera->SetFieldOfView(BaseFov - FovPunch);
	FramingOffset = FMath::VInterpTo(FramingOffset, DesiredFraming, DeltaSeconds, 3.f);
	CameraBoom->TargetOffset = FramingOffset;

	// Trauma shake: Perlin noise, strength = trauma^2.
	ShakeTime += DeltaSeconds;
	Trauma = FMath::Max(0.f, Trauma - TraumaDecay * DeltaSeconds);
	const float Shake = Trauma * Trauma;
	const float Freq = 22.f;
	const FVector Offset(
		0.f,
		MaxShakeOffset * Shake * FMath::PerlinNoise1D(ShakeTime * Freq),
		MaxShakeOffset * Shake * FMath::PerlinNoise1D(ShakeTime * Freq + 100.f));
	Camera->SetRelativeLocation(Offset);
	Camera->SetRelativeRotation(FRotator(0.f, 0.f, MaxShakeRoll * Shake * FMath::PerlinNoise1D(ShakeTime * Freq + 200.f)));
}

void ABabelPlayerCharacter::HandleHitTaken(ABabelCharacter* Other, const FBabelDamageResult& Result, EBabelHitOutcome Outcome)
{
	switch (Outcome)
	{
	case EBabelHitOutcome::Parried:     AddTrauma(0.25f); break;
	case EBabelHitOutcome::Blocked:     AddTrauma(0.2f); break;
	case EBabelHitOutcome::GuardBroken: AddTrauma(0.6f); break;
	case EBabelHitOutcome::Killed:      AddTrauma(0.8f); break;
	default:                            AddTrauma(Outcome == EBabelHitOutcome::Hit ? 0.35f : 0.55f); break;
	}
}

void ABabelPlayerCharacter::HandlePerfectDodge()
{
	FovPunch = FMath::Max(FovPunch, 4.f);
	AddTrauma(0.1f);
}

void ABabelPlayerCharacter::HandleHitLanded(ABabelCharacter* Other, const FBabelDamageResult& Result, EBabelHitOutcome Outcome)
{
	const bool bBig = Outcome == EBabelHitOutcome::Staggered || Outcome == EBabelHitOutcome::Riposte
		|| Outcome == EBabelHitOutcome::GuardBroken || Outcome == EBabelHitOutcome::Killed;
	AddTrauma(bBig ? 0.45f : 0.15f);
	if (bBig)
	{
		FovPunch = FMath::Max(FovPunch, 2.f);
	}
}
