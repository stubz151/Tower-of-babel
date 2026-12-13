#include "Characters/BabelPlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Core/BabelTags.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "TowerOfBabel.h"

namespace
{
	FBabelAttack MakeAttack(const FText& Name, int32 Base, int32 Dice, int32 Sides, EBabelDamageType Type,
		float Cost, float Windup, float Recovery, float Range, float Poise, float Knockback)
	{
		FBabelAttack A;
		A.DisplayName = Name;
		A.BaseDamage = Base;
		A.DiceCount = Dice;
		A.DiceSides = Sides;
		A.DamageType = Type;
		A.ScalingStat = EBabelStat::Strength;
		A.StaminaCost = Cost;
		A.Windup = Windup;
		A.Recovery = Recovery;
		A.Range = Range;
		A.PoiseDamage = Poise;
		A.Knockback = Knockback;
		return A;
	}
}

ABabelPlayerCharacter::ABabelPlayerCharacter()
{
	ChampionName = NSLOCTEXT("Babel", "Brawn", "Brawn Sterkfoot");
	Team = 0;

	// Brawn: a strength fighter with a greatsword. Sturdy, hits hard, average speed, low magic.
	Stats.Strength = 15;
	Stats.Dexterity = 11;
	Stats.Intelligence = 7;
	Stats.Luck = 9;
	PhysicalResist = 0.10f;
	CrushingResist = 0.05f;

	// Three-hit light chain: two quick cuts, then a slower finisher that pushes and breaks poise.
	LightCombo.Reset();
	{
		FBabelAttack A = MakeAttack(NSLOCTEXT("Babel", "BrawnL1", "cuts"), 6, 1, 4, EBabelDamageType::Physical, 18.f, 0.28f, 0.40f, 170.f, 15.f, 120.f);
		A.ArcDegrees = 65.f;
		A.LungeDistance = 50.f;
		LightCombo.Add(A);
	}
	{
		FBabelAttack A = MakeAttack(NSLOCTEXT("Babel", "BrawnL2", "cuts back at"), 6, 1, 4, EBabelDamageType::Physical, 18.f, 0.24f, 0.40f, 170.f, 15.f, 120.f);
		A.ArcDegrees = 70.f;
		A.LungeDistance = 40.f;
		LightCombo.Add(A);
	}
	{
		FBabelAttack A = MakeAttack(NSLOCTEXT("Babel", "BrawnL3", "drives into"), 8, 1, 4, EBabelDamageType::Physical, 22.f, 0.38f, 0.60f, 190.f, 25.f, 260.f);
		A.ArcDegrees = 45.f;
		A.LungeDistance = 90.f;
		A.ChainWindow = 0.15f;
		LightCombo.Add(A);
	}

	HeavyAttack = MakeAttack(NSLOCTEXT("Babel", "BrawnHeavy", "slams"), 11, 1, 6, EBabelDamageType::Crushing, 32.f, 0.70f, 0.70f, 190.f, 45.f, 380.f);
	HeavyAttack.ArcDegrees = 50.f;
	HeavyAttack.LungeDistance = 80.f;
	HeavyAttack.ChainWindow = 0.15f;
	HeavyAttack.GuardDamage = 1.6f;
	HeavyAttack.bHyperArmor = true;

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
}

// ---------------------------------------------------------------------------------------------------------------------
// Input

void ABabelPlayerCharacter::BuildDefaultInput()
{
	if (MappingContext && MoveAction && LightAttackAction && HeavyAttackAction && DodgeAction && BlockAction && LockOnAction)
	{
		return;
	}

	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LightAttackAction = NewObject<UInputAction>(this, TEXT("IA_LightAttack"));
	HeavyAttackAction = NewObject<UInputAction>(this, TEXT("IA_HeavyAttack"));
	DodgeAction = NewObject<UInputAction>(this, TEXT("IA_Dodge"));
	BlockAction = NewObject<UInputAction>(this, TEXT("IA_Block"));
	LockOnAction = NewObject<UInputAction>(this, TEXT("IA_LockOn"));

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
	MappingContext->MapKey(DodgeAction, EKeys::SpaceBar);
	MappingContext->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);
	MappingContext->MapKey(BlockAction, EKeys::LeftShift);
	MappingContext->MapKey(BlockAction, EKeys::Gamepad_LeftShoulder);
	MappingContext->MapKey(LockOnAction, EKeys::Tab);
	MappingContext->MapKey(LockOnAction, EKeys::MiddleMouseButton);
	MappingContext->MapKey(LockOnAction, EKeys::Gamepad_RightThumbstick);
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
	Input->BindAction(BlockAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnBlockStarted);
	Input->BindAction(BlockAction, ETriggerEvent::Completed, this, &ABabelPlayerCharacter::OnBlockReleased);
	Input->BindAction(LockOnAction, ETriggerEvent::Started, this, &ABabelPlayerCharacter::OnToggleLock);
}

FVector ABabelPlayerCharacter::CameraRelative(const FVector2D& Input) const
{
	const float Yaw = CameraBoom ? CameraBoom->GetComponentRotation().Yaw : 0.f;
	const FRotator YawRot(0.f, Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	return Forward * Input.Y + Right * Input.X;
}

void ABabelPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	LastMoveInput = Value.Get<FVector2D>();
	if (!CanMove() || LastMoveInput.IsNearlyZero())
	{
		return;
	}
	const FVector World = CameraRelative(LastMoveInput);
	AddMovementInput(World.GetSafeNormal(), FMath::Min(1.f, LastMoveInput.Size()));
}

void ABabelPlayerCharacter::OnLight(const FInputActionValue& Value) { if (!TryAction(EBabelBufferedAction::Light)) Buffer(EBabelBufferedAction::Light); }
void ABabelPlayerCharacter::OnHeavy(const FInputActionValue& Value) { if (!TryAction(EBabelBufferedAction::Heavy)) Buffer(EBabelBufferedAction::Heavy); }
void ABabelPlayerCharacter::OnDodge(const FInputActionValue& Value) { if (!TryAction(EBabelBufferedAction::Dodge)) Buffer(EBabelBufferedAction::Dodge); }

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

bool ABabelPlayerCharacter::TryAction(EBabelBufferedAction Action)
{
	switch (Action)
	{
	case EBabelBufferedAction::Light: return TryLightAttack();
	case EBabelBufferedAction::Heavy: return TryHeavyAttack();
	case EBabelBufferedAction::Dodge: return TryDodge(CameraRelative(LastMoveInput));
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

void ABabelPlayerCharacter::HandleHitLanded(ABabelCharacter* Other, const FBabelDamageResult& Result, EBabelHitOutcome Outcome)
{
	const bool bBig = Outcome == EBabelHitOutcome::Staggered || Outcome == EBabelHitOutcome::Riposte
		|| Outcome == EBabelHitOutcome::GuardBroken || Outcome == EBabelHitOutcome::Killed;
	AddTrauma(bBig ? 0.45f : 0.15f);
}
