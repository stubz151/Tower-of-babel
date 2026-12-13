#include "Characters/BabelCharacter.h"

#include "TowerOfBabel.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/BabelProceduralAnimComponent.h"
#include "Combat/BabelTelegraphActor.h"
#include "Core/BabelTags.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Data/BabelCatalog.h"
#include "Progression/BabelBuildComponent.h"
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
	Build = CreateDefaultSubobject<UBabelBuildComponent>(TEXT("Build"));
	ProceduralAnim = CreateDefaultSubobject<UBabelProceduralAnimComponent>(TEXT("ProceduralAnim"));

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

	ApplyDefaultMeshIfMissing();

	AbilitySystem->InitAbilityActorInfo(this, this);

	if (UsesChampionBuild())
	{
		// The build drives stats, vitals, defense and the weapon's attacks. Init fires OnBuildChanged -> ApplyBuild.
		Build->OnBuildChanged.AddDynamic(this, &ABabelCharacter::ApplyBuild);
		if (!Build->IsInitialized())
		{
			Build->InitFromChampion(ChampionId);
		}
		if (!bBuildApplied)
		{
			ApplyBuild();
		}

		// Skinned champion: subtle secondary motion only; the animation does the walking.
		ProceduralAnim->bBob = false;
		ProceduralAnim->SquashAmount = 0.2f;
		ProceduralAnim->LeanDegrees = 4.f;
		ProceduralAnim->FlinchDegrees = 7.f;
		ProceduralAnim->FlinchDistance = 10.f;
		ProceduralAnim->SetTarget(GetMesh());
	}
	else
	{
		InitNonChampion();
		bBuildApplied = true;
	}
	if (LightCombo.Num() == 0)
	{
		LightCombo.AddDefaulted();
	}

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

void ABabelCharacter::ApplyBuild()
{
	if (!Build || !AbilitySystem)
	{
		return;
	}

	Stats = Build->GetFinalStats();
	if (const FBabelChampionDef* Def = Build->GetChampion())
	{
		ChampionName = Def->Name;
		if (Def->Id == TEXT("Lizard"))
		{
			SetActorScale3D(FVector(1.15f));
		}
	}

	// Attacks come from the weapon. Keep any montages a Blueprint child assigned, slot by slot.
	if (Build->GetWeapon())
	{
		TArray<FBabelAttack> NewLight;
		FBabelAttack NewHeavy;
		Build->BuildAttacks(NewLight, NewHeavy);
		for (int32 i = 0; i < NewLight.Num(); ++i)
		{
			if (LightCombo.IsValidIndex(i) && LightCombo[i].Montage)
			{
				NewLight[i].Montage = LightCombo[i].Montage;
				NewLight[i].bMontageDrivesTiming = LightCombo[i].bMontageDrivesTiming;
				NewLight[i].MontageSection = LightCombo[i].MontageSection;
			}
		}
		if (HeavyAttack.Montage)
		{
			NewHeavy.Montage = HeavyAttack.Montage;
			NewHeavy.bMontageDrivesTiming = HeavyAttack.bMontageDrivesTiming;
			NewHeavy.MontageSection = HeavyAttack.MontageSection;
		}
		LightCombo = NewLight;
		HeavyAttack = NewHeavy;
		ComboIndex = 0;
	}

	// Vitals: keep the current fractions when the maximums change mid-run.
	const float HealthFrac = bBuildApplied ? GetHealth() / FMath::Max(1.f, GetMaxHealth()) : 1.f;
	const float StaminaFrac = bBuildApplied ? GetStamina() / FMath::Max(1.f, GetMaxStamina()) : 1.f;

	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxHealthAttribute(), Build->GetMaxHealth());
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), Build->GetMaxHealth() * HealthFrac);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxStaminaAttribute(), Build->GetMaxStamina());
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), Build->GetMaxStamina() * StaminaFrac);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxPoiseAttribute(), Build->GetMaxPoise());
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), Build->GetMaxPoise());
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetArmorAttribute(), Build->GetDefenseRating(EBabelDamageType::Physical));
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseDefenseAttribute(), Build->GetDefenseRating(EBabelDamageType::Crushing));
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetWardAttribute(), Build->GetDefenseRating(EBabelDamageType::Mystical));

	BuildStaminaRegenScale = Build->GetStaminaRegenScale();
	BuildRiposteMultiplier = Build->GetRiposteMultiplier();
	bBuildApplied = true;
}

void ABabelCharacter::ResetForDuel(bool bRestoreHealth)
{
	bTowersFavorUsed = false;
	bDeathSaveUsed = false;
	bPerfectReadReady = false;
	LightAttackCounter = 0;
	LandedHitCounter = 0;
	if (AbilitySystem)
	{
		if (bRestoreHealth)
		{
			AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), GetMaxHealth());
		}
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), GetMaxStamina());
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), GetMaxPoise());
	}
}

float ABabelCharacter::GetTelegraphTimeScale() const
{
	return 1.f + (Build ? Build->SumAugment(EBabelAugmentEffect::Foresight) / 100.f : 0.f);
}

float ABabelCharacter::GetWindupAlpha() const
{
	if (!bTelegraphing)
	{
		return 0.f;
	}
	const float Total = FMath::Max(0.01f, HitExpectedTime - WindupStartTime);
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - WindupStartTime) / Total, 0.f, 1.f);
}

void ABabelCharacter::FlashHit(const FLinearColor& Color, float Duration)
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp || !MeshComp->GetSkeletalMeshAsset())
	{
		return;
	}
	if (!HitFlashMaterial)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			HitFlashMaterial = UMaterialInstanceDynamic::Create(Base, this);
		}
	}
	if (!HitFlashMaterial)
	{
		return;
	}
	// The overlay draws over the whole mesh for a few frames: the classic white hit flash.
	HitFlashMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	MeshComp->SetOverlayMaterial(HitFlashMaterial);
	GetWorldTimerManager().SetTimer(FlashTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (USkeletalMeshComponent* M = GetMesh())
		{
			M->SetOverlayMaterial(nullptr);
		}
	}), Duration, false);
}

bool ABabelCharacter::CanHeavyAttack() const
{
	const FBabelWeaponProfile* W = Build ? Build->GetWeapon() : nullptr;
	return !W || Build->GetWeaponProficiency(W->Family) != EBabelProficiency::Untrained;
}

float ABabelCharacter::GetAttackStaminaCost(const FBabelAttack& Attack) const
{
	// Infernal Contract (4): heavy attacks are free while you're below 30% HP.
	if (Attack.bIsHeavy && Build && Build->HasSetBonus(EBabelSetId::InfernalContract, 4) && GetHealth() < GetMaxHealth() * 0.3f)
	{
		return 0.f;
	}
	return Attack.StaminaCost;
}

void ABabelCharacter::RefundStamina(float Amount)
{
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), FMath::Min(GetMaxStamina(), GetStamina() + Amount));
}

void ABabelCharacter::Heal(float Amount)
{
	if (!bIsDead)
	{
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), FMath::Min(GetMaxHealth(), GetHealth() + Amount));
	}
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
		const float Rate = StaminaRegenPerSecond * BuildStaminaRegenScale * (HasStateTag(BabelTags::State_Blocking) ? BlockingRegenScale : 1.f);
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
	const bool bDodged = AbilitySystem->TryActivateAbilityByClass(DodgeAbility);
	if (bDodged)
	{
		LastDodgeStartTime = GetWorld()->GetTimeSeconds();
		DodgeStartLocation = GetActorLocation();
		bPerfectDodgeSpent = false;
	}
	return bDodged;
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

float ABabelCharacter::GetDefenseRating(EBabelDamageType Type) const
{
	if (!Attributes)
	{
		return 0.f;
	}
	switch (Type)
	{
	case EBabelDamageType::Physical: return Attributes->GetArmor();
	case EBabelDamageType::Crushing: return Attributes->GetPoiseDefense();
	case EBabelDamageType::Mystical: return Attributes->GetWard();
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
	++LightAttackCounter;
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
	WindupStartTime = GetWorld()->GetTimeSeconds();
	HitExpectedTime = WindupStartTime + Attack.Windup * WindupMultiplier;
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
		// Twin daggers and the like strike more than once; each strike rolls its own dice.
		for (int32 Strike = 0; Strike < FMath::Max(1, Attack.HitsPerSwing) && !Other->IsDead(); ++Strike)
		{
			bHitAnything |= Other->ReceiveHit(this, Attack);
		}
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
	ProceduralAnim->Strike(Forward, Attack.bIsHeavy ? 1.2f : 0.6f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Taking hits

FBabelRollContext ABabelCharacter::MakeAttackRollContext(const FBabelAttack& Attack)
{
	FBabelRollContext Ctx = Build ? Build->MakeRollContext(Attack) : FBabelRollContext();

	if (Build)
	{
		// Quick Hands: every 4th light attack adds 1d4.
		if (!Attack.bIsHeavy && Build->HasAugment(EBabelAugmentEffect::QuickHands) && LightAttackCounter > 0 && LightAttackCounter % 4 == 0)
		{
			Ctx.ExtraDiceSides.Add(4);
			Ctx.ExtraDiceLabels.Add(TEXT("quick hands"));
		}
		// Ancestor's Breath (4): every 4th landed hit brings an ancestor echo for 1d10 mystical.
		if (Build->HasSetBonus(EBabelSetId::AncestorsBreath, 4) && (LandedHitCounter + 1) % 4 == 0)
		{
			Ctx.ExtraDiceSides.Add(10);
			Ctx.ExtraDiceLabels.Add(TEXT("ancestor echo"));
		}
		// Tower's Favor: once per duel, the first hit sets every die to max.
		if (Build->HasAugment(EBabelAugmentEffect::TowersFavor) && !bTowersFavorUsed)
		{
			Ctx.bForceMax = true;
			bTowersFavorUsed = true;
		}
	}
	// Perfect Read: primed by dodging through a hit.
	if (bPerfectReadReady)
	{
		Ctx.bForceMax = true;
		bPerfectReadReady = false;
	}
	return Ctx;
}

bool ABabelCharacter::TryDeathSave(float& InOutHealth)
{
	if (!Build || InOutHealth > 0.f)
	{
		return false;
	}
	// Seraph's Vigil (4): once per duel, a killing blow leaves you at 1 HP.
	if (Build->HasSetBonus(EBabelSetId::SeraphsVigil, 4) && !bDeathSaveUsed)
	{
		bDeathSaveUsed = true;
		InOutHealth = 1.f;
		Popup(TEXT("SERAPH'S VIGIL"), TEXT("saved at 1 HP"), FLinearColor(1.f, 0.95f, 0.7f));
		return true;
	}
	// Juggernaut's Fortune: roll a d20, 15+ leaves you at 1 HP.
	if (Build->HasAugment(EBabelAugmentEffect::JuggernautsFortune))
	{
		const int32 D20 = DamageRng.RandRange(1, 20);
		if (D20 >= 15)
		{
			InOutHealth = 1.f;
			Popup(FString::Printf(TEXT("JUGGERNAUT  d20: %d"), D20), TEXT("saved at 1 HP"), FLinearColor(1.f, 0.7f, 0.3f));
			return true;
		}
		Popup(FString::Printf(TEXT("JUGGERNAUT  d20: %d"), D20), TEXT("not enough"), FLinearColor(0.6f, 0.6f, 0.6f));
	}
	return false;
}

void ABabelCharacter::Popup(const FString& Headline, const FString& Sub, const FLinearColor& Color)
{
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 150.f), Headline, Sub, Color);
	}
}

void ABabelCharacter::HandleDodgedHit(const FBabelAttack& Attack)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Window = PerfectDodgeWindow + (Build ? Build->SumAugment(EBabelAugmentEffect::Slipstream) : 0.f);
	if (bPerfectDodgeSpent || Now - LastDodgeStartTime > Window)
	{
		return;
	}
	bPerfectDodgeSpent = true;
	LastPerfectDodgeTime = Now;

	// Perfect dodge: the world slows for a breath, and your build cashes in.
	RefundStamina(Build && Build->HasAugment(EBabelAugmentEffect::Slipstream) ? 25.f : 12.f);
	Popup(TEXT("PERFECT DODGE"), FString(), FLinearColor(0.75f, 0.92f, 1.f));
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->TriggerSlowMo(PerfectDodgeSlowMo, PerfectDodgeSlowMoSeconds);
	}

	if (Build && Build->HasAugment(EBabelAugmentEffect::PerfectRead) && !bPerfectReadReady)
	{
		bPerfectReadReady = true;
		Popup(TEXT("PERFECT READ"), TEXT("next hit rolls max"), FLinearColor(0.7f, 0.9f, 1.f));
	}

	if (Build && Build->HasAugment(EBabelAugmentEffect::Afterimage))
	{
		// An afterimage where you stood bursts a moment later: bait the enemy into it.
		FBabelShapeParams Shape;
		Shape.Shape = EBabelTelegraphShape::Circle;
		Shape.Radius = 210.f;
		FBabelAttack Burst;
		Burst.DisplayName = NSLOCTEXT("Babel", "Afterimage", "Afterimage");
		Burst.BaseDamage = 0;
		Burst.DiceCount = 2;
		Burst.DiceSides = 6;
		Burst.DamageType = EBabelDamageType::Mystical;
		Burst.ScalingStat = EBabelStat::Intelligence;
		Burst.PoiseDamage = 30.f;
		Burst.Knockback = 200.f;
		Burst.bUnparryable = true;
		const FVector Feet = DodgeStartLocation - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), Feet, GetActorRotation(), Params))
		{
			T->Setup(Shape, 0.55f, Burst, this, Team, EBabelTelegraphStyle::Ally);
		}
	}

	OnPerfectDodge.Broadcast();
}

bool ABabelCharacter::ReceiveHit(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FVector* SourceLocation)
{
	if (bIsDead || !Attacker)
	{
		return false;
	}

	// Dodged through it. Early in the dodge it's a perfect dodge.
	if (HasStateTag(BabelTags::State_Invulnerable))
	{
		HandleDodgedHit(Attack);
		return false;
	}
	if (Attacker == this)
	{
		return false;
	}

	LastHitTakenTime = GetWorld()->GetTimeSeconds();

	const FVector From = SourceLocation ? *SourceLocation : Attacker->GetActorLocation();
	FVector ToSource = (From - GetActorLocation()).GetSafeNormal2D();
	if (ToSource.IsNearlyZero())
	{
		ToSource = (Attacker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	}
	const bool bFrontal = FVector::DotProduct(GetActorForwardVector(), ToSource) > 0.25f;
	LastHitDirection = -ToSource;
	LastHitStrength = Attack.bIsHeavy || Attack.PoiseDamage >= 40.f ? 2.f : 1.f;

	// 1. Parry: no damage, the attacker is wide open. Area slams can't be parried.
	if (bFrontal && HasStateTag(BabelTags::State_Parrying) && !Attack.bUnparryable)
	{
		FBabelRollResult None;
		None.Damage.Type = Attack.DamageType;
		Attacker->BeginStagger(ParriedStaggerDuration);
		StartHitStop(HitStopDuration * 2.f);
		ReportToGameMode(Attacker, Attack, None, EBabelHitOutcome::Parried);
		OnHitTaken.Broadcast(Attacker, None.Damage, EBabelHitOutcome::Parried);
		Attacker->OnHitLanded.Broadcast(this, None.Damage, EBabelHitOutcome::Parried);
		return true;
	}

	// 2. Roll with the attacker's whole build: augments, training, crit range. Staggered targets take riposte damage.
	const bool bRiposte = HasStateTag(BabelTags::State_Staggered);
	FBabelRollContext Ctx = Attacker->MakeAttackRollContext(Attack);
	Ctx.Multiplier = bRiposte ? Attacker->BuildRiposteMultiplier : 1.f;
	// Punisher: hitting someone stuck in their recovery adds 1d6.
	if (Attacker->Build && Attacker->Build->HasAugment(EBabelAugmentEffect::Punisher) && IsPunishable())
	{
		Ctx.ExtraDiceSides.Add(6);
		Ctx.ExtraDiceLabels.Add(TEXT("punish"));
	}
	Ctx.DefenseRating = GetDefenseRating(Attack.DamageType);
	FBabelRollResult Roll = BabelDice::RollAttack(Attack, Attacker->GetStats(), Ctx, DamageRng);
	FBabelDamageResult& Result = Roll.Damage;
	EBabelHitOutcome Outcome = bRiposte ? EBabelHitOutcome::Riposte : EBabelHitOutcome::Hit;
	++Attacker->LandedHitCounter;

	// Dice side effects on the attacker.
	if (Attacker->Build)
	{
		if (Roll.bRolledOne && Attacker->Build->HasAugment(EBabelAugmentEffect::SnakeEyes))
		{
			Attacker->RefundStamina(Attack.StaminaCost);
			Roll.Notes.Add(TEXT("snake eyes: stamina back"));
		}
		if (Roll.bCrit && Attacker->Build->HasAugment(EBabelAugmentEffect::GamblersEdge))
		{
			Attacker->RefundStamina(22.f);
			Roll.Notes.Add(TEXT("gambler's edge: dodge back"));
		}
	}

	// Orange attacks go through a guard, unless you're built for it.
	const bool bStonewall = Attack.bUnblockable && Build && Build->HasAugment(EBabelAugmentEffect::Stonewall);
	const bool bCanBlock = !Attack.bUnblockable || bStonewall;
	if (bFrontal && bCanBlock && HasStateTag(BabelTags::State_Blocking))
	{
		// 3. Block: chip damage, stamina drain, maybe guard break.
		Result.Final = FMath::Max(0, FMath::RoundToInt(Result.Final * (1.f - BlockDamageReduction)));
		SpendStamina(Attack.StaminaCost * Attack.GuardDamage * (bStonewall ? 3.f : 1.f));
		Outcome = EBabelHitOutcome::Blocked;
		ApplyKnockback(From, Attack.Knockback * 0.5f);
		ProceduralAnim->Flinch(-ToSource, 0.5f);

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
		// 4. Clean hit: poise damage (crushing hits harder on poise), knockback, maybe stagger.
		const float PoiseHit = Attack.PoiseDamage * (Attack.DamageType == EBabelDamageType::Crushing ? 1.25f : 1.f);
		const float NewPoise = GetPoise() - PoiseHit;
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), FMath::Max(0.f, NewPoise));

		const bool bArmored = HasStateTag(BabelTags::State_HyperArmor);
		if (!bArmored)
		{
			ApplyKnockback(From, Attack.Knockback);
		}
		if (!Attack.bNoHitStop)
		{
			// Body reacts even with hyper armor (smaller), so hits always read.
			ProceduralAnim->Flinch(-ToSource, (bArmored ? 0.4f : 1.f) * LastHitStrength);
			FlashHit(FLinearColor(1.f, 1.f, 1.f) * 4.f, 0.07f);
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
		else if (HitReactMontage && !HasStateTag(BabelTags::State_Attacking) && !bArmored && !Attack.bNoHitStop)
		{
			// Light hits flinch but never cancel a committed swing: trading blows is allowed.
			PlayAnimMontage(HitReactMontage);
		}
	}

	// Bloodthirst: the attacker heals when they break someone.
	if ((Outcome == EBabelHitOutcome::Staggered || Outcome == EBabelHitOutcome::GuardBroken) && Attacker->Build)
	{
		const float HealAmount = Attacker->Build->SumAugment(EBabelAugmentEffect::Bloodthirst);
		if (HealAmount > 0.f)
		{
			Attacker->Heal(HealAmount);
		}
	}

	float NewHealth = FMath::Max(0.f, GetHealth() - Result.Final);
	if (NewHealth <= 0.f)
	{
		TryDeathSave(NewHealth);
	}
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), NewHealth);
	if (NewHealth <= 0.f)
	{
		Outcome = EBabelHitOutcome::Killed;
	}

	if (!Attack.bNoHitStop)
	{
		StartHitStop(Attack.PoiseDamage >= 40.f || Roll.bCrit ? HitStopDuration * 1.6f : HitStopDuration);
	}
	ReportToGameMode(Attacker, Attack, Roll, Outcome);
	OnHitTaken.Broadcast(Attacker, Result, Outcome);
	Attacker->OnHitLanded.Broadcast(this, Result, Outcome);

	if (Outcome == EBabelHitOutcome::Killed)
	{
		Die(Attacker);
	}
	return true;
}

void ABabelCharacter::ReportToGameMode(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FBabelRollResult& Roll, EBabelHitOutcome Outcome)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	const FBabelDamageResult& Result = Roll.Damage;
	const FString TypeText = BabelDamage::TypeName(Result.Type).ToUpper();
	const FString CritText = Roll.bCrit ? TEXT("CRIT ") : TEXT("");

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
		Headline = FString::Printf(TEXT("%sRIPOSTE  %d %s"), *CritText, Result.Final, *TypeText);
		Color = FLinearColor(1.f, 0.8f, 0.2f);
		break;
	case EBabelHitOutcome::Staggered:
		Headline = FString::Printf(TEXT("%s%d %s  STAGGER"), *CritText, Result.Final, *TypeText);
		break;
	default:
		Headline = FString::Printf(TEXT("%s%d %s"), *CritText, Result.Final, *TypeText);
		break;
	}
	if (Roll.bCrit && Outcome != EBabelHitOutcome::Parried)
	{
		Color = FLinearColor(1.f, 0.9f, 0.35f);
	}

	const FString Line = Outcome == EBabelHitOutcome::Parried
		? FString::Printf(TEXT("%s parries %s"), *ChampionName.ToString(), *Attacker->GetChampionName().ToString())
		: FString::Printf(TEXT("%s (%s) -> %s: %d %s  %s"), *Attacker->GetChampionName().ToString(), *Attack.DisplayName.ToString(),
			*ChampionName.ToString(), Result.Final, *BabelDamage::TypeName(Result.Type), *Roll.Breakdown());
	UE_LOG(LogBabel, Log, TEXT("%s"), *Line);

	if (GM)
	{
		GM->ReportCombat(Line);
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 110.f), Headline,
			Outcome == EBabelHitOutcome::Parried ? FString() : Roll.Breakdown(), Color);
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
	ProceduralAnim->SetStaggered(true);
	OnStaggerBegin(Duration);
	GetWorldTimerManager().SetTimer(StaggerTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Staggered, 0);
		ProceduralAnim->SetStaggered(false);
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
	ProceduralAnim->SetStaggered(false);
	OnDeathBegin(Killer);

	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp->GetSkeletalMeshAsset() && MeshComp->GetPhysicsAsset())
	{
		ProceduralAnim->SetTarget(nullptr); // physics owns the body now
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
