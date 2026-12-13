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
#include "GAS/BabelGA_Dodge.h"
#include "TimerManager.h"

ABabelCharacter::ABabelCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBabelAttributeSet>(TEXT("Attributes"));

	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);

	// Facing follows movement, not the camera: right for an isometric view.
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

	DamageRng.GenerateNewSeed();
}

UAbilitySystemComponent* ABabelCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void ABabelCharacter::BeginPlay()
{
	Super::BeginPlay();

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
	// Derived vitals. Tuning lives here until we move it into data assets.
	const float MaxHp = 80.f + Stats.Strength * 2.f;
	const float MaxSp = 70.f + Stats.Dexterity * 3.f;

	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxHealthAttribute(), MaxHp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), MaxHp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxStaminaAttribute(), MaxSp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), MaxSp);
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

	const bool bBusy = HasStateTag(BabelTags::State_Attacking) || HasStateTag(BabelTags::State_Dodging);
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bBusy && Now - LastStaminaSpendTime > StaminaRegenDelay && GetStamina() < GetMaxStamina())
	{
		const float NewStamina = FMath::Min(GetMaxStamina(), GetStamina() + StaminaRegenPerSecond * DeltaSeconds);
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), NewStamina);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawCombatDebug && bTelegraphing)
	{
		// Placeholder telegraph until VFX exist: a red ring under the attacker.
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
		DrawDebugCircle(GetWorld(), Feet, 70.f, 32, FColor::Red, false, -1.f, 0, 4.f, FVector::ForwardVector, FVector::RightVector, false);
	}
#endif
}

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
	return AbilitySystem->TryActivateAbilityByClass(DodgeAbility);
}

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

bool ABabelCharacter::IsDead() const
{
	return bIsDead;
}

float ABabelCharacter::GetHealth() const { return Attributes ? Attributes->GetHealth() : 0.f; }
float ABabelCharacter::GetMaxHealth() const { return Attributes ? Attributes->GetMaxHealth() : 1.f; }
float ABabelCharacter::GetStamina() const { return Attributes ? Attributes->GetStamina() : 0.f; }
float ABabelCharacter::GetMaxStamina() const { return Attributes ? Attributes->GetMaxStamina() : 1.f; }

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

void ABabelCharacter::SpendStamina(float Amount)
{
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), GetStamina() - Amount);
	LastStaminaSpendTime = GetWorld()->GetTimeSeconds();
}

void ABabelCharacter::FaceBestTarget()
{
	// Prefer whatever the stick points at; fall back to the nearest enemy within lunge range.
	ABabelCharacter* Target = FindNearestEnemy(450.f);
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
	bTelegraphing = true;
	GetCharacterMovement()->StopMovementImmediately();
	if (Attack.Montage)
	{
		PlayAnimMontage(Attack.Montage);
	}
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
		StartHitStop(Attack.bStaggers ? HitStopDuration * 1.6f : HitStopDuration);
	}
}

bool ABabelCharacter::ReceiveHit(ABabelCharacter* Attacker, const FBabelAttack& Attack)
{
	if (bIsDead || !Attacker || HasStateTag(BabelTags::State_Invulnerable))
	{
		return false;
	}

	const FBabelDamageResult Result = BabelDamage::Roll(Attack, Attacker->GetStats(), GetResistance(Attack.DamageType), DamageRng);
	const float NewHealth = FMath::Max(0.f, GetHealth() - Result.Final);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), NewHealth);

	const FString Line = FString::Printf(TEXT("%s %s %s: %s"),
		*Attacker->GetChampionName().ToString(),
		*Attack.DisplayName.ToString(),
		*ChampionName.ToString(),
		*Result.Describe(Attack.DiceCount, Attack.DiceSides));
	UE_LOG(LogBabel, Log, TEXT("%s"), *Line);
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->ReportCombat(Line);
		const FLinearColor Color = IsPlayerControlled() ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(0.95f, 0.82f, 0.55f);
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 110.f),
			FString::Printf(TEXT("%d %s"), Result.Final, *BabelDamage::TypeName(Result.Type).ToUpper()),
			Result.Breakdown(), Color);
	}

	StartHitStop(Attack.bStaggers ? HitStopDuration * 1.6f : HitStopDuration);

	if (NewHealth <= 0.f)
	{
		Die(Attacker);
	}
	else if (Attack.bStaggers)
	{
		BeginStagger(StaggerDuration);
	}
	else if (HitReactMontage && !HasStateTag(BabelTags::State_Attacking))
	{
		// Light hits flinch the upper body but do not interrupt a committed swing (trading is allowed).
		PlayAnimMontage(HitReactMontage);
	}
	return true;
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
	AbilitySystem->CancelAllAbilities();
	bTelegraphing = false;
	AbilitySystem->AddLooseGameplayTag(BabelTags::State_Staggered);
	GetCharacterMovement()->StopMovementImmediately();
	if (HitReactMontage)
	{
		PlayAnimMontage(HitReactMontage);
	}
	GetWorldTimerManager().SetTimer(StaggerTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AbilitySystem->RemoveLooseGameplayTag(BabelTags::State_Staggered);
	}), Duration, false);
}

void ABabelCharacter::Die(ABabelCharacter* Killer)
{
	bIsDead = true;
	bTelegraphing = false;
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
	}

	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->OnChampionDied(this, Killer);
	}
}
