#include "Characters/BabelCharacter.h"

#include "TowerOfBabel.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/BabelTags.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Game/BabelGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/BabelAttributeSet.h"
#include "GAS/BabelGA_Attack.h"
#include "GAS/BabelGA_Block.h"
#include "GAS/BabelGA_Dodge.h"
#include "TimerManager.h"

ABabelCharacter::ABabelCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBabelAttributeSet>(TEXT("Attributes"));

	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);

	// Facing follows movement (or the lock target), not the camera: right for an isometric view.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 600.f, 0.f);
	Move->MaxWalkSpeed = 420.f;
	Move->MaxAcceleration = 1400.f;
	Move->BrakingDecelerationWalking = 1800.f;
	Move->GroundFriction = 8.f;
	Move->bUseSeparateBrakingFriction = false;

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -92.f), FRotator(0.f, -90.f, 0.f));

	FallbackMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	FallbackAnimClass = TSoftClassPtr<UAnimInstance>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")));

	LightAttackAbility = UBabelGA_LightAttack::StaticClass();
	HeavyAttackAbility = UBabelGA_HeavyAttack::StaticClass();
	DodgeAbility = UBabelGA_Dodge::StaticClass();
	BlockAbility = UBabelGA_Block::StaticClass();

	DamageRng.GenerateNewSeed();
}

UAbilitySystemComponent* ABabelCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void ABabelCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (LightCombo.Num() == 0)
	{
		LightCombo.AddDefaulted();
	}

	ApplyDefaultMeshIfMissing();

	AbilitySystem->InitAbilityActorInfo(this, this);
	InitAttributesFromStats();

	if (HasAuthority())
	{
		for (const TSubclassOf<UGameplayAbility>& AbilityClass : { LightAttackAbility, HeavyAttackAbility, DodgeAbility })
		{
			if (AbilityClass)
			{
				AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
			}
		}
		if (BlockAbility)
		{
			BlockSpecHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(BlockAbility, 1, INDEX_NONE, this));
		}
	}
}

void ABabelCharacter::ApplyDefaultMeshIfMissing()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp->GetSkeletalMeshAsset() != nullptr)
	{
		return;
	}

	if (USkeletalMesh* Loaded = FallbackMesh.LoadSynchronous())
	{
		MeshComp->SetSkeletalMeshAsset(Loaded);
		if (UClass* AnimClass = FallbackAnimClass.LoadSynchronous())
		{
			MeshComp->SetAnimInstanceClass(AnimClass);
		}
	}
	else
	{
		// No mannequin in the project yet: show the capsule so the greybox is still playable.
		GetCapsuleComponent()->SetHiddenInGame(false);
		UE_LOG(LogBabel, Warning, TEXT("%s has no mesh. Add the Third Person content pack or set a mesh in a Blueprint child."), *GetName());
	}
}

void ABabelCharacter::InitAttributesFromStats()
{
	// Derived vitals. Tuning lives here until it moves into data assets.
	const float MaxHp = 80.f + Stats.Strength * 2.f;
	const float MaxSp = 70.f + Stats.Dexterity * 3.f;
	const float MaxPoise = 30.f + Stats.Strength * 2.f;

	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxHealthAttribute(), MaxHp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), MaxHp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxStaminaAttribute(), MaxSp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), MaxSp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxPoiseAttribute(), MaxPoise);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), MaxPoise);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPhysicalResistAttribute(), PhysicalResist);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetCrushingResistAttribute(), CrushingResist);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMysticalResistAttribute(), MysticalResist);
}

void ABabelCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bIsDead)
	{
		return;
	}

	const FVector Accel = GetCharacterMovement()->GetCurrentAcceleration();
	if (!Accel.IsNearlyZero())
	{
		LastMoveDirection = Accel.GetSafeNormal2D();
	}

	if (LockTarget.IsValid() && (LockTarget->IsDead() || FVector::Dist2D(LockTarget->GetActorLocation(), GetActorLocation()) > 2500.f))
	{
		SetLockTarget(nullptr);
	}

	UpdateFacing(DeltaSeconds);
	RegenerateVitals(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	if (bDrawCombatDebug)
	{
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
		if (bTelegraphing)
		{
			// Placeholder telegraph until VFX exist: a red ring under the attacker, gold if it has hyper armor.
			const FColor Color = HasStateTag(BabelTags::State_HyperArmor) ? FColor(255, 190, 40) : FColor::Red;
			DrawDebugCircle(GetWorld(), Feet, 70.f, 32, Color, false, -1.f, 0, 4.f, FVector::ForwardVector, FVector::RightVector, false);
		}
		if (HasStateTag(BabelTags::State_Blocking))
		{
			const FColor Color = HasStateTag(BabelTags::State_Parrying) ? FColor::White : FColor(90, 140, 255);
			DrawDebugCircle(GetWorld(), Feet + GetActorForwardVector() * 50.f + FVector(0.f, 0.f, 90.f), 35.f, 16, Color, false, -1.f, 0, 3.f,
				GetActorRightVector(), FVector::UpVector, false);
		}
	}
#endif
}

void ABabelCharacter::UpdateFacing(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bLocked = LockTarget.IsValid();
	Move->bOrientRotationToMovement = !bLocked;

	const bool bFree = !HasStateTag(BabelTags::State_Attacking) && !HasStateTag(BabelTags::State_Dodging) && !HasStateTag(BabelTags::State_Staggered);
	if (bLocked && bFree)
	{
		const FVector To = (LockTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			const FRotator Desired = To.Rotation();
			SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Desired, DeltaSeconds, LockTurnRate));
		}
	}
}

void ABabelCharacter::RegenerateVitals(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();

	const bool bBusy = HasStateTag(BabelTags::State_Attacking) || HasStateTag(BabelTags::State_Dodging);
	if (!bBusy && Now - LastStaminaSpendTime > StaminaRegenDelay && GetStamina() < GetMaxStamina())
	{
		const float Rate = StaminaRegenPerSecond * (HasStateTag(BabelTags::State_Blocking) ? BlockingRegenScale : 1.f);
		const float NewStamina = FMath::Min(GetMaxStamina(), GetStamina() + Rate * DeltaSeconds);
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), NewStamina);
	}

	if (Now - LastHitTakenTime > PoiseRegenDelay && GetPoise() < GetMaxPoise())
	{
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(),
			FMath::Min(GetMaxPoise(), GetPoise() + PoiseRegenPerSecond * DeltaSeconds));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Actions

bool ABabelCharacter::TryLightAttack()
{
	return !bIsDead && AbilitySystem->TryActivateAbilityByClass(LightAttackAbility);
}

bool ABabelCharacter::TryHeavyAttack()
{
	return !bIsDead && AbilitySystem->TryActivateAbilityByClass(HeavyAttackAbility);
}

bool ABabelCharacter::TryDodge(FVector WorldDirection)
{
	if (bIsDead)
	{
		return false;
	}
	WorldDirection.Z = 0.f;
	PendingDodgeDirection = WorldDirection.IsNearlyZero() ? -GetActorForwardVector() : WorldDirection.GetSafeNormal();
	StopBlocking();
	return AbilitySystem->TryActivateAbilityByClass(DodgeAbility);
}

FVector ABabelCharacter::ConsumeDodgeDirection()
{
	const FVector Dir = PendingDodgeDirection.IsNearlyZero() ? -GetActorForwardVector() : PendingDodgeDirection;
	PendingDodgeDirection = FVector::ZeroVector;
	return Dir;
}

bool ABabelCharacter::TryBlock()
{
	return !bIsDead && BlockSpecHandle.IsValid() && AbilitySystem->TryActivateAbility(BlockSpecHandle);
}

void ABabelCharacter::StopBlocking()
{
	if (BlockSpecHandle.IsValid() && HasStateTag(BabelTags::State_Blocking))
	{
		AbilitySystem->CancelAbilityHandle(BlockSpecHandle);
	}
}

void ABabelCharacter::SetLockTarget(ABabelCharacter* NewTarget)
{
	LockTarget = (NewTarget && NewTarget != this && !NewTarget->IsDead()) ? NewTarget : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// State

bool ABabelCharacter::CanMove() const
{
	return !bIsDead
		&& !HasStateTag(BabelTags::State_Attacking)
		&& !HasStateTag(BabelTags::State_Dodging)
		&& !HasStateTag(BabelTags::State_Staggered);
}

bool ABabelCharacter::HasStateTag(FGameplayTag Tag) const
{
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(Tag);
}

float ABabelCharacter::GetTimeUntilHit() const
{
	return bTelegraphing ? FMath::Max(0.f, HitExpectedTime - GetWorld()->GetTimeSeconds()) : 999.f;
}

bool ABabelCharacter::IsInRecovery() const
{
	return bAttackInProgress && !bTelegraphing && HasStateTag(BabelTags::State_Attacking);
}

float ABabelCharacter::GetHealth() const { return Attributes ? Attributes->GetHealth() : 0.f; }
float ABabelCharacter::GetMaxHealth() const { return Attributes ? Attributes->GetMaxHealth() : 1.f; }
float ABabelCharacter::GetStamina() const { return Attributes ? Attributes->GetStamina() : 0.f; }
float ABabelCharacter::GetMaxStamina() const { return Attributes ? Attributes->GetMaxStamina() : 1.f; }
float ABabelCharacter::GetPoise() const { return Attributes ? Attributes->GetPoise() : 0.f; }
float ABabelCharacter::GetMaxPoise() const { return Attributes ? Attributes->GetMaxPoise() : 1.f; }

float ABabelCharacter::GetResistance(EBabelDamageType Type) const
{
	if (!Attributes)
	{
		return 0.f;
	}
	switch (Type)
	{
	case EBabelDamageType::Physical: return Attributes->GetPhysicalResist();
	case EBabelDamageType::Crushing: return Attributes->GetCrushingResist();
	case EBabelDamageType::Mystical: return Attributes->GetMysticalResist();
	}
	return 0.f;
}

const FBabelAttack& ABabelCharacter::GetAttack(bool bHeavy) const
{
	if (bHeavy || LightCombo.Num() == 0)
	{
		return HeavyAttack;
	}
	return LightCombo[0];
}

ABabelCharacter* ABabelCharacter::FindNearestEnemy(float MaxDistance) const
{
	ABabelCharacter* Best = nullptr;
	float BestDistSq = FMath::Square(MaxDistance);
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == this || Other->IsDead() || Other->GetTeam() == Team)
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(Other->GetActorLocation(), GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Other;
		}
	}
	return Best;
}

// ---------------------------------------------------------------------------------------------------------------------
// Attacking

FBabelAttack ABabelCharacter::ConsumeNextAttack(bool bHeavy)
{
	if (bHeavy || LightCombo.Num() == 0)
	{
		ComboIndex = 0;
		return HeavyAttack;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	// Starting fresh, or paused too long after the last swing: back to the first hit.
	if (!bAttackInProgress && Now - LastAttackEndTime > ComboResetTime)
	{
		ComboIndex = 0;
	}
	const FBabelAttack Attack = LightCombo[ComboIndex % LightCombo.Num()];
	ComboIndex = (ComboIndex + 1) % LightCombo.Num();
	return Attack;
}

void ABabelCharacter::NotifyAttackFinished(bool bWasCancelled)
{
	bAttackInProgress = false;
	LastAttackEndTime = GetWorld()->GetTimeSeconds();
}

void ABabelCharacter::SpendStamina(float Amount)
{
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), GetStamina() - Amount);
	LastStaminaSpendTime = GetWorld()->GetTimeSeconds();
}

void ABabelCharacter::FaceBestTarget()
{
	ABabelCharacter* Target = LockTarget.IsValid() ? LockTarget.Get() : FindNearestEnemy(450.f);
	if (!Target)
	{
		if (!LastMoveDirection.IsNearlyZero() && IsPlayerControlled())
		{
			SetActorRotation(LastMoveDirection.Rotation());
		}
		return;
	}
	const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SetActorRotation(ToTarget.Rotation());
}

void ABabelCharacter::BeginAttack(const FBabelAttack& Attack)
{
	++AttackSerial;
	bAttackInProgress = true;
	HitExpectedTime = GetWorld()->GetTimeSeconds() + Attack.Windup * WindupMultiplier;
	bTelegraphing = true;
	GetCharacterMovement()->StopMovementImmediately();
}

void ABabelCharacter::EndTelegraph()
{
	bTelegraphing = false;
}

void ABabelCharacter::PerformAttackHit(const FBabelAttack& Attack)
{
	bTelegraphing = false;

	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector();
	const float CosArc = FMath::Cos(FMath::DegreesToRadians(Attack.ArcDegrees));
	bool bHitAnything = false;

	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == this || Other->IsDead() || Other->GetTeam() == Team)
		{
			continue;
		}
		FVector ToOther = Other->GetActorLocation() - Origin;
		ToOther.Z = 0.f;
		const float Reach = Attack.Range + Other->GetCapsuleComponent()->GetScaledCapsuleRadius();
		if (ToOther.SizeSquared() > FMath::Square(Reach))
		{
			continue;
		}
		if (FVector::DotProduct(ToOther.GetSafeNormal(), Forward) < CosArc)
		{
			continue;
		}
		bHitAnything |= Other->ReceiveHit(this, Attack);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawCombatDebug)
	{
		const FColor Color = bHitAnything ? FColor::Orange : FColor::White;
		const FVector Feet = Origin - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 4.f);
		DrawDebugCone(GetWorld(), Feet, Forward, Attack.Range, FMath::DegreesToRadians(Attack.ArcDegrees), 0.05f, 12, Color, false, 0.25f, 0, 2.f);
	}
#endif

	if (bHitAnything)
	{
		StartHitStop(Attack.PoiseDamage >= 40.f ? HitStopDuration * 1.6f : HitStopDuration);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Taking hits

bool ABabelCharacter::ReceiveHit(ABabelCharacter* Attacker, const FBabelAttack& Attack)
{
	if (bIsDead || !Attacker || HasStateTag(BabelTags::State_Invulnerable))
	{
		return false;
	}

	LastHitTakenTime = GetWorld()->GetTimeSeconds();

	const FVector ToAttacker = (Attacker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const bool bFrontal = FVector::DotProduct(GetActorForwardVector(), ToAttacker) > 0.25f;

	// 1. Parry: no damage, the attacker is wide open.
	if (bFrontal && HasStateTag(BabelTags::State_Parrying))
	{
		FBabelDamageResult None;
		None.Type = Attack.DamageType;
		Attacker->BeginStagger(ParriedStaggerDuration);
		StartHitStop(HitStopDuration * 2.f);
		ReportToGameMode(Attacker, Attack, None, EBabelHitOutcome::Parried);
		OnHitTaken.Broadcast(Attacker, None, EBabelHitOutcome::Parried);
		Attacker->OnHitLanded.Broadcast(this, None, EBabelHitOutcome::Parried);
		return true;
	}

	// 2. Roll damage. Staggered targets take riposte damage.
	const bool bRiposte = HasStateTag(BabelTags::State_Staggered);
	FBabelDamageResult Result = BabelDamage::Roll(Attack, Attacker->GetStats(), GetResistance(Attack.DamageType), DamageRng,
		bRiposte ? RiposteMultiplier : 1.f);
	EBabelHitOutcome Outcome = bRiposte ? EBabelHitOutcome::Riposte : EBabelHitOutcome::Hit;

	if (bFrontal && HasStateTag(BabelTags::State_Blocking))
	{
		// 3. Block: chip damage, stamina drain, maybe guard break.
		Result.Final = FMath::Max(0, FMath::RoundToInt(Result.Final * (1.f - BlockDamageReduction)));
		SpendStamina(Attack.StaminaCost * Attack.GuardDamage);
		Outcome = EBabelHitOutcome::Blocked;
		ApplyKnockback(Attacker->GetActorLocation(), Attack.Knockback * 0.5f);

		if (GetStamina() < 0.f)
		{
			StopBlocking();
			BeginStagger(GuardBreakDuration);
			Outcome = EBabelHitOutcome::GuardBroken;
		}
		else if (BlockImpactMontage)
		{
			PlayAnimMontage(BlockImpactMontage);
		}
	}
	else
	{
		// 4. Clean hit: poise damage, knockback, maybe stagger.
		const float NewPoise = GetPoise() - Attack.PoiseDamage;
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), FMath::Max(0.f, NewPoise));

		const bool bArmored = HasStateTag(BabelTags::State_HyperArmor);
		if (!bArmored)
		{
			ApplyKnockback(Attacker->GetActorLocation(), Attack.Knockback);
		}

		if (NewPoise <= 0.f && !bArmored)
		{
			BeginStagger(StaggerDuration);
			AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), GetMaxPoise());
			if (Outcome == EBabelHitOutcome::Hit)
			{
				Outcome = EBabelHitOutcome::Staggered;
			}
		}
		else if (HitReactMontage && !HasStateTag(BabelTags::State_Attacking) && !bArmored)
		{
			// Light hits flinch but never cancel a committed swing: trading blows is allowed.
			PlayAnimMontage(HitReactMontage);
		}
	}

	const float NewHealth = FMath::Max(0.f, GetHealth() - Result.Final);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), NewHealth);
	if (NewHealth <= 0.f)
	{
		Outcome = EBabelHitOutcome::Killed;
	}

	StartHitStop(Attack.PoiseDamage >= 40.f ? HitStopDuration * 1.6f : HitStopDuration);
	ReportToGameMode(Attacker, Attack, Result, Outcome);
	OnHitTaken.Broadcast(Attacker, Result, Outcome);
	Attacker->OnHitLanded.Broadcast(this, Result, Outcome);

	if (Outcome == EBabelHitOutcome::Killed)
	{
		Die(Attacker);
	}
	return true;
}

void ABabelCharacter::ReportToGameMode(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FBabelDamageResult& Result, EBabelHitOutcome Outcome)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();

	FString Headline;
	FLinearColor Color = IsPlayerControlled() ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(0.95f, 0.82f, 0.55f);
	switch (Outcome)
	{
	case EBabelHitOutcome::Parried:
		Headline = TEXT("PARRIED");
		Color = FLinearColor(0.85f, 0.9f, 1.f);
		break;
	case EBabelHitOutcome::Blocked:
		Headline = FString::Printf(TEXT("BLOCKED  %d"), Result.Final);
		Color = FLinearColor(0.55f, 0.7f, 1.f);
		break;
	case EBabelHitOutcome::GuardBroken:
		Headline = FString::Printf(TEXT("GUARD BROKEN  %d"), Result.Final);
		Color = FLinearColor(1.f, 0.6f, 0.2f);
		break;
	case EBabelHitOutcome::Riposte:
		Headline = FString::Printf(TEXT("RIPOSTE  %d %s"), Result.Final, *BabelDamage::TypeName(Result.Type).ToUpper());
		Color = FLinearColor(1.f, 0.8f, 0.2f);
		break;
	case EBabelHitOutcome::Staggered:
		Headline = FString::Printf(TEXT("%d %s  STAGGER"), Result.Final, *BabelDamage::TypeName(Result.Type).ToUpper());
		break;
	default:
		Headline = FString::Printf(TEXT("%d %s"), Result.Final, *BabelDamage::TypeName(Result.Type).ToUpper());
		break;
	}

	const FString Line = Outcome == EBabelHitOutcome::Parried
		? FString::Printf(TEXT("%s parries %s"), *ChampionName.ToString(), *Attacker->GetChampionName().ToString())
		: FString::Printf(TEXT("%s %s %s: %s"), *Attacker->GetChampionName().ToString(), *Attack.DisplayName.ToString(),
			*ChampionName.ToString(), *Result.Describe(Attack.DiceCount, Attack.DiceSides));
	UE_LOG(LogBabel, Log, TEXT("%s"), *Line);

	if (GM)
	{
		GM->ReportCombat(Line);
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 110.f), Headline,
			Outcome == EBabelHitOutcome::Parried ? FString() : Result.Breakdown(), Color);
	}
}

void ABabelCharacter::ApplyKnockback(const FVector& From, float Strength)
{
	if (Strength <= 0.f)
	{
		return;
	}
	const FVector Away = (GetActorLocation() - From).GetSafeNormal2D();
	LaunchCharacter(Away * Strength, true, false);
}

void ABabelCharacter::StartHitStop(float Duration)
{
	CustomTimeDilation = 0.05f;
	GetWorldTimerManager().SetTimer(HitStopTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		CustomTimeDilation = 1.f;
	}), Duration, false);
}

void ABabelCharacter::BeginStagger(float Duration)
{
	if (bIsDead)
	{
		return;
	}
	AbilitySystem->CancelAllAbilities();
	bTelegraphing = false;
	bAttackInProgress = false;
	if (!HasStateTag(BabelTags::State_Staggered))
	{
		AbilitySystem->AddLooseGameplayTag(BabelTags::State_Staggered);
	}
	GetCharacterMovement()->StopMovementImmediately();
	if (UAnimMontage* Montage = StaggerMontage ? StaggerMontage.Get() : HitReactMontage.Get())
	{
		PlayAnimMontage(Montage);
	}
	GetWorldTimerManager().SetTimer(StaggerTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Staggered, 0);
	}), Duration, false);
}

void ABabelCharacter::Die(ABabelCharacter* Killer)
{
	bIsDead = true;
	bTelegraphing = false;
	LockTarget.Reset();
	AbilitySystem->CancelAllAbilities();
	AbilitySystem->AddLooseGameplayTag(BabelTags::State_Dead);

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp->GetPhysicsAsset())
	{
		MeshComp->SetCollisionProfileName(TEXT("Ragdoll"));
		MeshComp->SetSimulatePhysics(true);
		MeshComp->AddImpulse((GetActorLocation() - (Killer ? Killer->GetActorLocation() : GetActorLocation())).GetSafeNormal2D() * 600.f, NAME_None, true);
	}

	OnDied.Broadcast(Killer);
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->OnChampionDied(this, Killer);
	}
}
