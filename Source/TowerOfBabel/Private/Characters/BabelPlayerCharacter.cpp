#include "Characters/BabelPlayerCharacter.h"

#include "Camera/CameraComponent.h"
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
	ChampionName = NSLOCTEXT("Babel", "Brawn", "Brawn Sterkfoot");
	Team = 0;

	// Brawn: a strength fighter. Sturdy, hits hard, average speed, low magic.
	Stats.Strength = 15;
	Stats.Dexterity = 11;
	Stats.Intelligence = 7;
	Stats.Luck = 9;
	PhysicalResist = 0.10f;
	CrushingResist = 0.05f;

	LightAttack.DisplayName = NSLOCTEXT("Babel", "BrawnLight", "chops");
	LightAttack.BaseDamage = 6;
	LightAttack.DiceCount = 1;
	LightAttack.DiceSides = 4;
	LightAttack.DamageType = EBabelDamageType::Physical;
	LightAttack.ScalingStat = EBabelStat::Strength;
	LightAttack.StaminaCost = 18.f;
	LightAttack.Windup = 0.28f;
	LightAttack.Recovery = 0.42f;
	LightAttack.ChainWindow = 0.2f;
	LightAttack.Range = 170.f;
	LightAttack.ArcDegrees = 65.f;
	LightAttack.LungeDistance = 50.f;

	HeavyAttack.DisplayName = NSLOCTEXT("Babel", "BrawnHeavy", "slams");
	HeavyAttack.BaseDamage = 11;
	HeavyAttack.DiceCount = 1;
	HeavyAttack.DiceSides = 6;
	HeavyAttack.DamageType = EBabelDamageType::Crushing;
	HeavyAttack.ScalingStat = EBabelStat::Strength;
	HeavyAttack.StaminaCost = 32.f;
	HeavyAttack.Windup = 0.7f;
	HeavyAttack.Recovery = 0.7f;
	HeavyAttack.ChainWindow = 0.15f;
	HeavyAttack.Range = 190.f;
	HeavyAttack.ArcDegrees = 50.f;
	HeavyAttack.LungeDistance = 80.f;
	HeavyAttack.bStaggers = true;

	// Fixed isometric-style camera: long arm, narrow FOV, no rotation with the character.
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

void ABabelPlayerCharacter::BuildDefaultInput()
{
	if (MappingContext && MoveAction && LightAttackAction && HeavyAttackAction && DodgeAction)
	{
		return;
	}

	MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LightAttackAction = NewObject<UInputAction>(this, TEXT("IA_LightAttack"));
	HeavyAttackAction = NewObject<UInputAction>(this, TEXT("IA_HeavyAttack"));
	DodgeAction = NewObject<UInputAction>(this, TEXT("IA_Dodge"));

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
}
