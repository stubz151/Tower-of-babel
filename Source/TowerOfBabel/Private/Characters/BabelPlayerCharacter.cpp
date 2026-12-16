#include "Characters/BabelPlayerCharacter.h"
#include "Engine/World.h"

#include "Core/BabelFeel.h"
#include "Movement/BabelMoveFeel.h"
#include "Magic/BabelSpellbookComponent.h"
#include "Combat/BabelDisciplineComponent.h"
#include "Combat/BabelAttackControls.h"
#include "Audio/BabelAudioSubsystem.h"
#include "Kismet/GameplayStatics.h"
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
	if (CameraBoom)
	{
		// Whatever the Blueprint set is the baseline the speed zoom and the feel cvars work from.
		BaseArmLength = CameraBoom->TargetArmLength;
		BaseBoomPitch = CameraBoom->GetRelativeRotation().Pitch;
		BaseLagSpeed = CameraBoom->CameraLagSpeed;
		CameraArmSmoothed = BaseArmLength;
		bBaseLagEnabled = CameraBoom->bEnableCameraLag;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Input

void ABabelPlayerCharacter::BuildDefaultInput()
{
	if (MappingContext && MoveAction && LightAttackAction && HeavyAttackAction && WeaponArtAction && DodgeAction && BlockAction && LockOnAction && SheetAction && RerollAction && UltimateAction && BorrowedAction && PauseAction && OptionActions.Num() == 4
		&& SyllableActions.Num() == 3 && SpeakAction && ManualAction && GrimoireAction && PotionAction && BeltAction)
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
	SyllableActions.Reset();
	for (int32 i = 0; i < 3; ++i)
	{
		SyllableActions.Add(NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_Syllable%d"), i + 1)));
	}
	SpeakAction = NewObject<UInputAction>(this, TEXT("IA_Speak"));
	ManualAction = NewObject<UInputAction>(this, TEXT("IA_Manual"));
	ManualAction->bTriggerWhenPaused = true;
	GrimoireAction = NewObject<UInputAction>(this, TEXT("IA_Grimoire"));
	GrimoireAction->bTriggerWhenPaused = true;
	PotionAction = NewObject<UInputAction>(this, TEXT("IA_Potion"));
	PotionAction->bTriggerWhenPaused = true; // the Broker's screen may be paused
	BeltAction = NewObject<UInputAction>(this, TEXT("IA_Belt"));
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
	// Arrow keys page the monster manual (through the option actions, which fire while paused).
	MappingContext->MapKey(OptionActions[0], EKeys::Left);
	MappingContext->MapKey(OptionActions[2], EKeys::Right);

	// Magic. On a pad the right stick is free (the camera is fixed): flick it to voice, flick down to speak.
	const FKey SyllableKeys[3] = { EKeys::Z, EKeys::X, EKeys::V };
	const FKey SyllablePads[3] = { EKeys::Gamepad_RightStick_Left, EKeys::Gamepad_RightStick_Up, EKeys::Gamepad_RightStick_Right };
	for (int32 i = 0; i < 3; ++i)
	{
		MappingContext->MapKey(SyllableActions[i], SyllableKeys[i]);
		MappingContext->MapKey(SyllableActions[i], SyllablePads[i]);
	}
	MappingContext->MapKey(SpeakAction, EKeys::G);
	MappingContext->MapKey(SpeakAction, EKeys::Gamepad_RightStick_Down);
	MappingContext->MapKey(ManualAction, EKeys::M);
	MappingContext->MapKey(GrimoireAction, EKeys::B);
	MappingContext->MapKey(PotionAction, EKeys::H);
	MappingContext->MapKey(PotionAction, EKeys::Gamepad_FaceButton_Bottom);
	MappingContext->MapKey(BeltAction, EKeys::T);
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
	Input->BindAction(LightAttackAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnLightReleased);
	Input->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnHeavy);
	Input->BindAction(HeavyAttackAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnHeavyReleased);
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
	if (SyllableActions.Num() == 3)
	{
		Input->BindAction(SyllableActions[0], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnSyllable1);
		Input->BindAction(SyllableActions[1], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnSyllable2);
		Input->BindAction(SyllableActions[2], ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnSyllable3);
		Input->BindAction(SyllableActions[0], ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnSyllable1Released);
		Input->BindAction(SyllableActions[1], ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnSyllable2Released);
		Input->BindAction(SyllableActions[2], ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnSyllable3Released);
	}
	Input->BindAction(SpeakAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnSpeak);
	Input->BindAction(SpeakAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnSpeakReleased);
	Input->BindAction(ManualAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnToggleManual);
	Input->BindAction(GrimoireAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnToggleGrimoire);
	Input->BindAction(PotionAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnPotion);
	Input->BindAction(BeltAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnBelt);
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
	if (!LastMoveInput.IsNearlyZero())
	{
		LastHeldMoveInput = LastMoveInput;
		LastHeldMoveTime = GetWorld()->GetTimeSeconds();
	}
	if (!CanMove() || LastMoveInput.IsNearlyZero() || IsInputHeldByMoment())
	{
		return;
	}
	const FVector World = CameraRelative(LastMoveInput);
	AddMovementInput(World.GetSafeNormal(), FMath::Min(1.f, LastMoveInput.Size()));
}

void ABabelPlayerCharacter::OnLight(const FInputActionValue& Value)
{
	// From guard, strike: light while holding block spends breath on the Discipline's technique.
	if (bBlockHeld && GetDiscipline() && GetDiscipline()->HasTechnique())
	{
		if (!TryAction(EBabelBufferedAction::Technique))
		{
			Buffer(EBabelBufferedAction::Technique);
		}
		return;
	}
	bLightHeld = true;
	LastLightRepeat = GetWorld()->GetTimeSeconds();
	if (!TryAction(EBabelBufferedAction::Light))
	{
		Buffer(EBabelBufferedAction::Light);
	}
}

void ABabelPlayerCharacter::OnLightReleased(const FInputActionValue& Value)
{
	bLightHeld = false;
}

void ABabelPlayerCharacter::OnHeavy(const FInputActionValue& Value)
{
	SetPendingCharge(FBabelChargeRelease());
	// Free to move and trained in heavies: start the coil. Busy: a plain heavy, buffered as before.
	if (CanMove() && CanHeavyAttack() && !IsDead() && !IsInputHeldByMoment())
	{
		bHeavyCharging = true;
		HeavyChargeStart = GetWorld()->GetTimeSeconds();
		bChargeGleamCued = false;
		bChargeMarkCued = false;
		SetHeavyCharge(true, 0.f, false);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::WindupHeavy, GetActorLocation(), 0.7f);
		return;
	}
	if (!TryAction(EBabelBufferedAction::Heavy))
	{
		Buffer(EBabelBufferedAction::Heavy);
	}
}

void ABabelPlayerCharacter::OnHeavyReleased(const FInputActionValue& Value)
{
	if (bHeavyCharging)
	{
		ReleaseHeavyCharge(false);
	}
}

void ABabelPlayerCharacter::ReleaseHeavyCharge(bool bForced)
{
	const float Held = GetWorld()->GetTimeSeconds() - HeavyChargeStart;
	const FBabelChargeRelease Release = BabelControls::Release(Held, BabelControls::ChargeSpeed(GetStats().Dexterity), bForced);
	bHeavyCharging = false;
	SetHeavyCharge(false, 0.f, false);
	SetPendingCharge(Release);
	if (!TryAction(EBabelBufferedAction::Heavy))
	{
		Buffer(EBabelBufferedAction::Heavy);
	}
}

void ABabelPlayerCharacter::CancelHeavyCharge()
{
	bHeavyCharging = false;
	SetHeavyCharge(false, 0.f, false);
	SetPendingCharge(FBabelChargeRelease());
}

void ABabelPlayerCharacter::TickAttackControls()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bHeavyCharging)
	{
		// Knocked out of it (staggered, dead, dodged, a technique): the coil is lost, nothing fires.
		if (!CanMove() || IsDead())
		{
			CancelHeavyCharge();
		}
		else
		{
			const float Speed = BabelControls::ChargeSpeed(GetStats().Dexterity);
			const float Held = Now - HeavyChargeStart;
			const bool bGleam = BabelControls::IsPerfectAt(Held, Speed);
			SetHeavyCharge(true, BabelControls::MeterAt(Held, Speed), bGleam);
			if (!bChargeMarkCued && BabelControls::TierAt(Held, Speed) != EBabelChargeTier::Tap)
			{
				bChargeMarkCued = true;
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::WindupHeavy, GetActorLocation(), 1.f);
			}
			if (bGleam && !bChargeGleamCued)
			{
				// The gleam: a bright sting you can hear, so the timing works without watching the meter.
				bChargeGleamCued = true;
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, GetActorLocation(), 0.8f);
				AddTrauma(0.08f);
			}
			if (Held * Speed >= BabelControls::OverholdSeconds)
			{
				ReleaseHeavyCharge(true);
			}
		}
	}

	// Hold light: the chain keeps going, each swing still waiting for its own window.
	if (!bBlockHeld && BabelControls::ShouldRepeat(bLightHeld, BufferedAction != EBabelBufferedAction::None, Now - LastLightRepeat))
	{
		LastLightRepeat = Now;
		if (!TryAction(EBabelBufferedAction::Light))
		{
			Buffer(EBabelBufferedAction::Light);
		}
	}
}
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

void ABabelPlayerCharacter::UseSpellKey(int32 Key)
{
	UBabelSpellbookComponent* Book = GetSpellbook();
	if (!Book || !Book->HasMagic())
	{
		return;
	}
	if (Book->Crafts())
	{
		// Syllables are instant and never buffered: the mouth is always free. Speaking is a cast.
		if (Key < 3)
		{
			VoiceSyllable(static_cast<EBabelSpellElement>(Key + 1));
			return;
		}
		// Held through the wind-up, the word is drawn out (Magic/BabelSpellFeel).
		HeldCastKey = Key;
		SetCastKeyHeld(true);
		if (!TrySpell(-1) && IsSpellReady(-1))
		{
			BufferedSpellPage = -1;
			Buffer(EBabelBufferedAction::Spell);
		}
		return;
	}
	HeldCastKey = Key;
	SetCastKeyHeld(true);
	if (!TrySpell(Key) && IsSpellReady(Key))
	{
		BufferedSpellPage = Key;
		Buffer(EBabelBufferedAction::Spell);
	}
}

void ABabelPlayerCharacter::ReleaseSpellKey(int32 Key)
{
	if (Key == HeldCastKey)
	{
		HeldCastKey = -1;
		SetCastKeyHeld(false);
	}
}

void ABabelPlayerCharacter::ToggleBook(int32 Book)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ABabelHUD* HUD = PC ? Cast<ABabelHUD>(PC->GetHUD()) : nullptr;
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!HUD || !GM)
	{
		return;
	}
	// The other book is open: turn to this one.
	if (HUD->IsManualOpen() && HUD->GetManualBook() != Book)
	{
		HUD->SetManualBook(Book);
		return;
	}
	// A book stops the fight while you read it, unless something else (a reward, the pause menu) already has.
	const bool bOpen = !HUD->IsManualOpen();
	if (bOpen && (GetWorld()->IsPaused() || (GM->GetPhase() != EBabelRunPhase::Encounter && GM->GetPhase() != EBabelRunPhase::Duel)))
	{
		return;
	}
	HUD->SetManualBook(Book);
	HUD->SetManualOpen(bOpen);
	UGameplayStatics::SetGamePaused(this, bOpen);
}

void ABabelPlayerCharacter::ChooseOption(int32 Index)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		ABabelHUD* HUD = Cast<ABabelHUD>(PC->GetHUD());
		if (HUD && HUD->IsManualOpen())
		{
			// Left / right page the manual; the other two close it.
			if (Index == 0 || Index == 2)
			{
				HUD->PageManual(Index == 0 ? -1 : 1);
			}
			else
			{
				HUD->SetManualOpen(false);
				UGameplayStatics::SetGamePaused(this, false);
			}
			return;
		}
	}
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
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (GM && GM->GetPhase() == EBabelRunPhase::Reward)
	{
		GM->RerollCurrent();
		return;
	}
	// In a fight the reroll button walks the belt selection.
	if (GetBuild() && !UGameplayStatics::IsGamePaused(this))
	{
		GetBuild()->CycleBelt();
	}
}

void ABabelPlayerCharacter::OnPotion(const FInputActionValue& Value)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (GM && GM->IsShopOpen())
	{
		GM->ShopSellCurrent();
		return;
	}
	if (GM && GM->IsPauseMenuOpen())
	{
		GM->SetCoachEnabled(!GM->IsCoachEnabled()); // H on the pause menu: tips on or off
		return;
	}
	if (UGameplayStatics::IsGamePaused(this) || (GM && GM->GetPhase() == EBabelRunPhase::Reward))
	{
		return;
	}
	if (bBlockHeld)
	{
		UseBeltItem();
	}
	else
	{
		DrinkDraught();
	}
}

void ABabelPlayerCharacter::OnBelt(const FInputActionValue& Value)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!UGameplayStatics::IsGamePaused(this) && !(GM && GM->GetPhase() == EBabelRunPhase::Reward))
	{
		UseBeltItem();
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

bool ABabelPlayerCharacter::IsInputHeldByMoment() const
{
	const ABabelGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ABabelGameMode>() : nullptr;
	return GM && GM->IsMomentLockingInput();
}

void ABabelPlayerCharacter::ApplyMomentCamera(float& InOutArm, FVector& InOutOffset)
{
	const ABabelGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ABabelGameMode>() : nullptr;
	float Saturation = 1.f;
	float Gold = 0.f;
	bool bMoment = false;
	if (GM && GM->IsMomentActive())
	{
		const FBabelMomentState& M = GM->GetMoment();
		const float T = GM->GetMomentElapsed();
		bMoment = true;
		InOutArm *= BabelMoments::ArmScale(M.Kind, T);
		if (const AActor* Focus = M.Focus.Get())
		{
			FVector Toward = Focus->GetActorLocation() - GetActorLocation();
			Toward.Z = 0.f;
			InOutOffset = FMath::Lerp(InOutOffset, Toward, BabelMoments::FocusPull(M.Kind, T));
		}
		Saturation = BabelMoments::Saturation(M.Kind, T);
		Gold = BabelMoments::GoldFlush(M.Kind, T);
	}
	else if (GM && GM->GetMoment().Kind == EBabelMoment::Fallen)
	{
		// The drained colour stays under the run summary.
		Saturation = BabelMoments::Saturation(EBabelMoment::Fallen, 100.f);
		InOutArm *= BabelMoments::ArmScale(EBabelMoment::Fallen, BabelMoments::Duration(EBabelMoment::Fallen));
	}
	// Spring-arm lag runs on game time, so in deep slow motion it would drag the moment's framing behind.
	CameraBoom->bEnableCameraLag = bBaseLagEnabled && !bMoment;

	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_ColorSaturation = !FMath::IsNearlyEqual(Saturation, 1.f, 0.002f);
	PP.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.f);
	PP.bOverride_ColorGain = Gold > 0.002f;
	PP.ColorGain = FVector4(FMath::Lerp(1.f, 1.12f, Gold), FMath::Lerp(1.f, 1.03f, Gold), FMath::Lerp(1.f, 0.86f, Gold), 1.f);
}

bool ABabelPlayerCharacter::TryAction(EBabelBufferedAction Action)
{
	if (IsInputHeldByMoment())
	{
		return false; // buffered: it comes out the moment the beat lets go
	}
	// A technique is moving the body: everything waits in the buffer until it lands.
	if (GetDiscipline() && GetDiscipline()->IsBusy())
	{
		return false;
	}
	switch (Action)
	{
	case EBabelBufferedAction::Technique: return TryTechnique();
	case EBabelBufferedAction::Light: return TryLightAttack();
	case EBabelBufferedAction::Heavy: return TryHeavyAttack();
	case EBabelBufferedAction::Dodge: return TryDodge(CameraRelative(GetDodgeStick()));
	case EBabelBufferedAction::WeaponArt: return TryWeaponArt();
	case EBabelBufferedAction::Skill1: return TrySkill(0);
	case EBabelBufferedAction::Skill2: return TrySkill(1);
	case EBabelBufferedAction::Skill3: return TrySkill(2);
	case EBabelBufferedAction::Skill4: return TrySkill(3);
	case EBabelBufferedAction::Spell: return TrySpell(BufferedSpellPage);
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
		// Words wait a little longer than swings: a word pressed mid-swing still comes out.
		const float Buffer = BabelFeel::InputBuffer(InputBufferSeconds);
		const float Window = BufferedAction == EBabelBufferedAction::Spell ? FMath::Max(Buffer, BabelSpellFeel::SpellBufferSeconds) : Buffer;
		if (GetWorld()->GetTimeSeconds() - BufferedAt > Window)
		{
			BufferedAction = EBabelBufferedAction::None;
		}
		else if (TryAction(BufferedAction))
		{
			BufferedAction = EBabelBufferedAction::None;
		}
	}

	TickAttackControls();
	TickHabits(DeltaSeconds);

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
	Trauma = FMath::Clamp(Trauma + Amount * BabelFeel::ShakeScale(), 0.f, 1.f);
}

FVector2D ABabelPlayerCharacter::GetDodgeStick() const
{
	if (!LastMoveInput.IsNearlyZero())
	{
		return LastMoveInput;
	}
	const float Since = GetWorld()->GetTimeSeconds() - LastHeldMoveTime;
	return Since <= BabelMoveFeel::StickGraceSeconds ? LastHeldMoveInput : FVector2D::ZeroVector;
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

	// Look-ahead: lead the run so you see where you're going, not where you've been. Off when locked on
	// (the lock framing owns the frame) and eased so a dash doesn't whip the camera.
	const float WalkSpeed = GetCharacterMovement() ? GetCharacterMovement()->MaxWalkSpeed : 600.f;
	const FVector DesiredLook = GetLockTarget() ? FVector::ZeroVector : BabelMoveFeel::LookAhead(GetVelocity(), WalkSpeed, 170.f);
	LookAheadOffset = FMath::VInterpTo(LookAheadOffset, DesiredLook, DeltaSeconds, 2.2f);
	DesiredFraming += LookAheadOffset;

	// Speed zoom: a sprint pulls the arm out a touch.
	const float SpeedFrac = WalkSpeed > 0.f ? GetVelocity().Size2D() / WalkSpeed : 0.f;
	// Live feel tuning (Core/BabelFeel): distance, pitch and lag can be changed from the console while playing.
	const float ArmBase = BabelFeel::CameraDistance(BaseArmLength);
	CameraArmSmoothed = FMath::FInterpTo(CameraArmSmoothed, ArmBase * BabelMoveFeel::ArmScale(SpeedFrac), DeltaSeconds, 1.5f);
	CameraBoom->CameraLagSpeed = BabelFeel::CameraLag(BaseLagSpeed);
	const FRotator BoomRot = CameraBoom->GetRelativeRotation();
	const float WantPitch = BabelFeel::CameraPitch(BaseBoomPitch);
	if (!FMath::IsNearlyEqual(BoomRot.Pitch, WantPitch, 0.01f))
	{
		CameraBoom->SetRelativeRotation(FRotator(FMath::FInterpTo(BoomRot.Pitch, WantPitch, DeltaSeconds, 4.f), BoomRot.Yaw, BoomRot.Roll));
	}

	// Dash punch: every dash kicks the lens; a chained dash kicks harder.
	if (GetLastDodgeStartTime() > PunchedDodgeTime)
	{
		PunchedDodgeTime = GetLastDodgeStartTime();
		FovPunch = FMath::Max(FovPunch, BabelMoveFeel::DashPunch(GetDashChainIndex()));
	}

	// Zoom punch: in fast, out slow (real time, so it still plays during slow-mo).
	const float RealDelta = FApp::GetDeltaTime();
	FovPunch = FMath::FInterpTo(FovPunch, 0.f, RealDelta, 4.f);
	Camera->SetFieldOfView(BaseFov - FovPunch);
	FramingOffset = FMath::VInterpTo(FramingOffset, DesiredFraming, DeltaSeconds, 3.f);
	// Moments (intros, finishing blows) lay their real-time framing over the live camera.
	float Arm = CameraArmSmoothed;
	FVector Offset = FramingOffset;
	ApplyMomentCamera(Arm, Offset);
	CameraBoom->TargetArmLength = Arm;
	CameraBoom->TargetOffset = Offset;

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

void ABabelPlayerCharacter::TickHabits(float DeltaSeconds)
{
	Habits.Decay(DeltaSeconds);
	if (IsDead())
	{
		return;
	}
	// Only a fight teaches the Tower anything: find the nearest foe.
	float Nearest = TNumericLimits<float>::Max();
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		const ABabelCharacter* Other = *It;
		if (Other != this && !Other->IsDead() && Other->GetTeam() != GetTeam())
		{
			Nearest = FMath::Min(Nearest, FVector::Dist2D(Other->GetActorLocation(), GetActorLocation()));
		}
	}
	if (Nearest == TNumericLimits<float>::Max())
	{
		return;
	}
	if (HasStateTag(BabelTags::State_Blocking))
	{
		Habits.Note(EBabelAnswer::Guard, DeltaSeconds);
	}
	if (Nearest > 650.f)
	{
		Habits.Note(EBabelAnswer::Distance, DeltaSeconds);
	}

	// Say it once when a habit is read, so the change in the enemies' choices never feels random.
	const EBabelAnswer Read = GetReadHabit();
	if (Read != AnnouncedHabit)
	{
		if (Read != EBabelAnswer::None)
		{
			ShowPopup(TEXT("READ"), BabelEnemyIntent::HabitName(Read), FLinearColor(0.75f, 0.55f, 0.95f));
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::DecreeToll, GetActorLocation(), 0.5f, 1.3f);
		}
		AnnouncedHabit = Read;
	}
}
