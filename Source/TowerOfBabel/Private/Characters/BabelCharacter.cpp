#include "Characters/BabelCharacter.h"
#include "Engine/World.h"

#include "Core/BabelPerf.h"
#include "Combat/BabelImpactFeedback.h"
#include "UI/BabelPopupStyle.h"
#include "TowerOfBabel.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/BabelAnimSet.h"
#include "Animation/BabelProceduralAnimComponent.h"
#include "Combat/BabelProjectile.h"
#include "GAS/BabelGA_WeaponArt.h"
#include "Core/BabelFeel.h"
#include "Combat/BabelTelegraphActor.h"
#include "Core/BabelTags.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelSkillCatalog.h"
#include "Data/BabelEconomyCatalog.h"
#include "Data/BabelConsumables.h"
#include "Progression/BabelBuildComponent.h"
#include "Progression/BabelIntrinsics.h"
#include "Magic/BabelSpellbookComponent.h"
#include "Combat/BabelDisciplineComponent.h"
#include "Combat/BabelAttackControls.h"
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
#include "Audio/BabelAudioSubsystem.h"

ABabelCharacter::ABabelCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UBabelMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UBabelAttributeSet>(TEXT("Attributes"));
	Build = CreateDefaultSubobject<UBabelBuildComponent>(TEXT("Build"));
	ProceduralAnim = CreateDefaultSubobject<UBabelProceduralAnimComponent>(TEXT("ProceduralAnim"));
	Intrinsics = CreateDefaultSubobject<UBabelIntrinsicComponent>(TEXT("Intrinsics"));
	Spellbook = CreateDefaultSubobject<UBabelSpellbookComponent>(TEXT("Spellbook"));
	Discipline = CreateDefaultSubobject<UBabelDisciplineComponent>(TEXT("Discipline"));

	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);

	// Facing follows movement (or the lock target), not the camera: right for an isometric view.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Acceleration curve, speed-aware turning, pivots, strafing and sprint live in UBabelMovementComponent.
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->MaxWalkSpeed = 420.f;

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -92.f), FRotator(0.f, -90.f, 0.f));

	FallbackMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	FallbackAnimClass = TSoftClassPtr<UAnimInstance>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")));

	LightAttackAbility = UBabelGA_LightAttack::StaticClass();
	HeavyAttackAbility = UBabelGA_HeavyAttack::StaticClass();
	DodgeAbility = UBabelGA_Dodge::StaticClass();
	BlockAbility = UBabelGA_Block::StaticClass();
	WeaponArtAbility = UBabelGA_WeaponArt::StaticClass();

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
		for (const TSubclassOf<UGameplayAbility>& AbilityClass : { LightAttackAbility, HeavyAttackAbility, DodgeAbility, WeaponArtAbility })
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
		const EBabelIntrinsic Trait = BabelIntrinsics::ForChampion(Def->Id);
		if (Intrinsics && Intrinsics->GetIntrinsic() != Trait)
		{
			Intrinsics->SetIntrinsic(Trait);
		}
		if (Intrinsics)
		{
			Intrinsics->SetCrossroads(Build->GetCrossroads());
		}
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

	// Dash charges: DEX decides how many and how fast they come back; intrinsics add.
	{
		const int32 MaxDashes = BabelFlow::DashChargesFor(Stats.Dexterity) + (Intrinsics ? Intrinsics->GetBonusDashCharges() : 0);
		if (DashCharges.Max != MaxDashes || !bBuildApplied)
		{
			DashCharges.Reset(MaxDashes, BabelFlow::DashRechargeFor(Stats.Dexterity));
		}
		else
		{
			DashCharges.RechargeSeconds = BabelFlow::DashRechargeFor(Stats.Dexterity);
		}
	}

	// The weapon's special move; keep a Blueprint-assigned montage.
	{
		UAnimMontage* ArtMontage = WeaponArt.Montage;
		Build->BuildWeaponArt(WeaponArt);
		if (!WeaponArt.Montage)
		{
			WeaponArt.Montage = ArtMontage;
		}
	}
	// Learned skills, slot order. Cooldowns stay with the slot.
	Skills.Reset();
	for (int32 Slot = 0; Slot < Build->GetSkills().Num(); ++Slot)
	{
		FBabelWeaponArt Move;
		if (Build->BuildSkillMove(Slot, Move))
		{
			if (Intrinsics)
			{
				Intrinsics->ModifyBuiltMove(Move);
			}
			Skills.Add(Move);
		}
	}
	// The ultimate, if one has been chosen. Art Mastery doesn't touch it: Wrath gates it.
	UltimateMove = FBabelWeaponArt();
	if (const FBabelUltimateDef* Ult = BabelEconomyCatalog::FindUltimate(Build->GetUltimate()))
	{
		UltimateMove = Ult->Move;
	}
	if (Intrinsics)
	{
		Intrinsics->ModifyBuiltMove(WeaponArt);
		if (UltimateMove.IsValid())
		{
			Intrinsics->ModifyBuiltMove(UltimateMove);
		}
	}
	ApplyAnimSet();
	ApplySkillMontages();
	UpdateWalkSpeed(); // Swiftness talismans

	BuildStaminaRegenScale = Build->GetStaminaRegenScale();
	BuildRiposteMultiplier = Build->GetRiposteMultiplier();
	bBuildApplied = true;
}

void ABabelCharacter::ApplyAnimSet()
{
	const EBabelWeaponFamily Family = GetWeaponFamily();
	const TObjectPtr<UBabelAnimSet>* Found = AnimSets.Find(Family);
	ActiveAnimSet = Found && *Found ? Found->Get() : DefaultAnimSet.Get();
	const UBabelAnimSet* Set = ActiveAnimSet;
	if (!Set)
	{
		return;
	}

	// Only fill what the set provides; anything else keeps its current montage (or the timer-driven swing).
	for (int32 i = 0; i < LightCombo.Num(); ++i)
	{
		if (Set->LightCombo.IsValidIndex(i) && Set->LightCombo[i])
		{
			LightCombo[i].Montage = Set->LightCombo[i];
			LightCombo[i].bMontageDrivesTiming = Set->bMontagesDriveTiming;
		}
	}
	if (Set->HeavyAttack)
	{
		HeavyAttack.Montage = Set->HeavyAttack;
		HeavyAttack.bMontageDrivesTiming = Set->bMontagesDriveTiming;
	}
	if (Set->WeaponArt)
	{
		WeaponArt.Montage = Set->WeaponArt;
	}
	if (Set->Dodge) { DodgeMontage = Set->Dodge; }
	DodgeForwardMontage = Set->DodgeForward;
	DodgeBackMontage = Set->DodgeBack;
	DodgeLeftMontage = Set->DodgeLeft;
	DodgeRightMontage = Set->DodgeRight;
	if (Set->Block) { BlockMontage = Set->Block; }
	if (Set->BlockImpact) { BlockImpactMontage = Set->BlockImpact; }
	if (Set->Stagger) { StaggerMontage = Set->Stagger; }
	if (Set->HitReactFront) { HitReactMontage = Set->HitReactFront; }
}

void ABabelCharacter::ApplySkillMontages()
{
	const UBabelAnimSet* Set = ActiveAnimSet;
	if (!Set || !Build)
	{
		return;
	}
	const TArray<FBabelLearnedSkill>& Learned = Build->GetSkills();
	for (int32 i = 0; i < Skills.Num() && i < Learned.Num(); ++i)
	{
		const EBabelCastStyle Style = BabelCast::Resolve(Skills[i].CastStyle, Skills[i].Kind, GetWeaponFamily());
		if (UAnimMontage* Montage = Set->PickSkillMontage(Learned[i].Id, Skills[i].Kind, Style))
		{
			Skills[i].Montage = Montage;
		}
	}
	// Ultimates use their own id as the override key, then their cast style.
	if (UltimateMove.IsValid() && !UltimateMove.Montage)
	{
		const EBabelCastStyle Style = BabelCast::Resolve(UltimateMove.CastStyle, UltimateMove.Kind, GetWeaponFamily());
		UltimateMove.Montage = Set->PickSkillMontage(Build->GetUltimate(), UltimateMove.Kind, Style);
	}
}

EBabelWeaponFamily ABabelCharacter::GetWeaponFamily() const
{
	const FBabelWeaponProfile* W = Build && UsesChampionBuild() ? Build->GetWeapon() : nullptr;
	return W ? W->Family : EBabelWeaponFamily::None;
}

void ABabelCharacter::ResetForDuel(bool bRestoreHealth)
{
	StatusEffects.ClearAll();
	ClearBuffs();
	FollowThroughCharges = 0;
	WeaponArtReadyTime = 0.f;
	for (float& ReadyAt : SkillReadyTimes)
	{
		ReadyAt = 0.f;
	}
	Formulas.Reset();
	LastSpiteTime = -100.f;
	for (int32 i = 0; i < BabelSkills::MaxSlots; ++i)
	{
		SkillCharges[i].Reset();
		SkillRecasts[i].Close();
	}
	ShieldHP = 0.f;
	ShieldUntil = -1.f;
	bTowersFavorUsed = false;
	bDeathSaveUsed = false;
	bPerfectReadReady = false;
	DashCharges.Refund(DashCharges.Max);
	DashChainIndex = 0;
	if (Intrinsics)
	{
		Intrinsics->ResetForFight();
	}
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
	SCOPE_CYCLE_COUNTER(STAT_BabelCharacterTick);
	TRACE_CPUPROFILER_EVENT_SCOPE(STAT_BabelCharacterTick);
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
	TickFlow(DeltaSeconds);
	TickCastPose();
	TickSprint(DeltaSeconds);
	TickFootsteps(DeltaSeconds);
	RegenerateVitals(DeltaSeconds);
	TickStatusEffects(DeltaSeconds);
	if (bIsDead)
	{
		return; // a burn tick can kill
	}
	TickBuffs();
	TickOmens();
	if (bIsDead)
	{
		return; // a seal can kill
	}

	// Champions coil into their wind-ups a little; enemies drive their own anticipation.
	if (UsesChampionBuild())
	{
		ProceduralAnim->SetAnticipation(GetWindupAlpha() * 0.25f); // the swing rig carries the coil now
	}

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
	if (bIsDead)
	{
		return false;
	}
	if (HasStateTag(BabelTags::State_Dodging))
	{
		// Mid-travel: wait (the input buffer retries). In the dodge's recovery: cut it and strike out of the dash.
		if (!bDodgeTravelDone)
		{
			return false;
		}
		CancelAbilitiesOfClass(DodgeAbility);
		bNextAttackIsDashStrike = true;
	}
	else if (IsInDashStrikeWindow())
	{
		bNextAttackIsDashStrike = true;
	}
	const bool bStarted = AbilitySystem->TryActivateAbilityByClass(LightAttackAbility);
	if (!bStarted)
	{
		bNextAttackIsDashStrike = false;
	}
	return bStarted;
}

bool ABabelCharacter::TryHeavyAttack()
{
	if (bIsDead)
	{
		return false;
	}
	if (HasStateTag(BabelTags::State_Dodging))
	{
		if (!bDodgeTravelDone)
		{
			return false;
		}
		CancelAbilitiesOfClass(DodgeAbility);
	}
	return AbilitySystem->TryActivateAbilityByClass(HeavyAttackAbility);
}

// ---------------------------------------------------------------------------------------------------------------------
// Flow

bool ABabelCharacter::CancelAbilitiesOfClass(TSubclassOf<UGameplayAbility> AbilityClass)
{
	if (!AbilitySystem || !AbilityClass)
	{
		return false;
	}
	TArray<FGameplayAbilitySpecHandle, TInlineAllocator<4>> Running;
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->GetClass()->IsChildOf(AbilityClass) && Spec.IsActive())
		{
			Running.Add(Spec.Handle);
		}
	}
	for (const FGameplayAbilitySpecHandle& Handle : Running)
	{
		AbilitySystem->CancelAbilityHandle(Handle);
	}
	return Running.Num() > 0;
}

bool ABabelCharacter::IsAttackAbilityActive() const
{
	if (!AbilitySystem)
	{
		return false;
	}
	for (const FGameplayAbilitySpec& Spec : AbilitySystem->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA<UBabelGA_Attack>() && Spec.IsActive())
		{
			return true;
		}
	}
	return false;
}

bool ABabelCharacter::TryCancelAttackInto(EBabelCancelInto Into)
{
	// Nothing committed (no swing, or its chain window is already open): nothing to cancel.
	if (!HasStateTag(BabelTags::State_Attacking) || !IsAttackAbilityActive())
	{
		return true;
	}
	const bool bHeavyCancels = false;
	if (!BabelFlow::CanCancelAttack(bAttackHitLanded, bCurrentAttackHeavy, Into, bHeavyCancels))
	{
		return false;
	}
	SpendStamina(BabelFlow::CancelStaminaTax);
	CancelAbilitiesOfClass(UBabelGA_Attack::StaticClass());
	if (UAnimMontage* Playing = GetCurrentMontage())
	{
		StopAnimMontage(Playing);
	}
	return true;
}

void ABabelCharacter::RefundDashCharges(int32 Count)
{
	DashCharges.Refund(Count);
}

bool ABabelCharacter::IsInDashStrikeWindow() const
{
	return !bDodgeRunning && GetWorld() && GetWorld()->GetTimeSeconds() - DodgeTravelEndedAt <= BabelFlow::DashStrikeWindow;
}

void ABabelCharacter::NotifyDodgeTravelEnded()
{
	bDodgeTravelDone = true;
	DodgeTravelEndedAt = GetWorld()->GetTimeSeconds();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);
	if (Intrinsics)
	{
		Intrinsics->OnDashEnded();
	}
}

void ABabelCharacter::NotifyDodgeEnded()
{
	if (!bDodgeRunning)
	{
		return;
	}
	if (!bDodgeTravelDone)
	{
		// Cancelled mid-travel: still put collision back and count the dash as ended.
		NotifyDodgeTravelEnded();
	}
	bDodgeRunning = false;
	LastDodgeEndTime = GetWorld()->GetTimeSeconds();
}

void ABabelCharacter::FireLinkTrigger(EBabelLinkTrigger Trigger)
{
	if (!Build || Trigger == EBabelLinkTrigger::None)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Trigger == EBabelLinkTrigger::HeavyHit && Now - LastSpiteTime < BabelSpellcraft::HeavyHitCooldown)
	{
		return;
	}
	const TArray<FBabelLearnedSkill>& Bar = Build->GetSkills();
	bool bFired = false;
	for (int32 i = 0; i < Bar.Num() && i < BabelSkills::MaxSlots; ++i)
	{
		const FBabelLinkDef* Link = BabelSpellcraft::FindLink(Build->GetLinkOn(Bar[i].Id));
		if (!Link || Link->Trigger != Trigger || !Skills.IsValidIndex(i) || IsSkillReady(i))
		{
			continue;
		}
		SkillReadyTimes[i] = Now;
		SkillCharges[i].Reset();
		bFired = true;
		Popup(FString::Printf(TEXT("%s READY"), *Skills[i].Name.ToString().ToUpper()), Link->Name.ToString(), FLinearColor(0.6f, 0.85f, 1.f));
	}
	if (bFired)
	{
		if (Trigger == EBabelLinkTrigger::HeavyHit)
		{
			LastSpiteTime = Now;
		}
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::BuffCast, GetActorLocation(), 1.3f);
	}
}

void ABabelCharacter::ReduceCooldowns(float Seconds)
{
	WeaponArtReadyTime -= Seconds;
	for (float& ReadyAt : SkillReadyTimes)
	{
		ReadyAt -= Seconds;
	}
}

void ABabelCharacter::BodyCheckedBy(ABabelCharacter* By)
{
	if (!By || bIsDead)
	{
		return;
	}
	ApplyKnockback(By->GetActorLocation(), 420.f);
	ProceduralAnim->Flinch((GetActorLocation() - By->GetActorLocation()).GetSafeNormal2D(), 1.5f);
	const float NewPoise = GetPoise() - 20.f;
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), FMath::Max(0.f, NewPoise));
	if (NewPoise <= 0.f && !HasStateTag(BabelTags::State_HyperArmor))
	{
		BeginStagger(StaggerDuration);
		AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), GetMaxPoise());
	}
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::HitCrushing, GetActorLocation(), 0.8f);
	Popup(TEXT("BODY CHECK"), FString(), FLinearColor(0.4f, 0.7f, 0.3f));
}

void ABabelCharacter::TickFlow(float DeltaSeconds)
{
	DashCharges.Tick(DeltaSeconds);

	// Dashing through people: pawns overlap during the travel, and whoever we pass is reported once.
	if (bDodgeRunning && !bDodgeTravelDone && Intrinsics)
	{
		const float MyRadius = GetCapsuleComponent()->GetScaledCapsuleRadius();
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Other = *It;
			if (Other == this || Other->IsDead() || Other->GetTeam() == Team)
			{
				continue;
			}
			const float Reach = MyRadius + Other->GetCapsuleComponent()->GetScaledCapsuleRadius() + 15.f;
			if (FVector::DistSquared2D(Other->GetActorLocation(), GetActorLocation()) <= Reach * Reach)
			{
				Intrinsics->OnPassedThrough(Other);
			}
		}
	}
}

FBabelCastPose ABabelCharacter::GetCastPose(EBabelCastPhase& OutPhase) const
{
	OutPhase = EBabelCastPhase::None;
	if (!GetWorld())
	{
		return FBabelCastPose();
	}
	if (!bMoveActive)
	{
		if (Discipline && Discipline->IsBusy())
		{
			return BabelDiscipline::TechniquePose(Discipline->GetActiveTechnique(), Discipline->GetActiveAlpha());
		}
		if (bChargingHeavy)
		{
			return BabelControls::ChargePose(HeavyChargeMeter, bHeavyChargeGleam);
		}
		return GetSwingPose();
	}
	// Drawing a word: hold the very top of the wind-up until it's let go.
	const float Elapsed = bDrawingMove ? CastWindup * 0.98f : GetWorld()->GetTimeSeconds() - MoveBeganAt;
	return BabelCast::Evaluate(ActiveCastStyle, Elapsed, CastWindup, CastRecovery, OutPhase);
}

void ABabelCharacter::TickCastPose()
{
	if (!ProceduralAnim)
	{
		return;
	}
	EBabelCastPhase Phase = EBabelCastPhase::None;
	const FBabelCastPose Pose = (bMoveActive && bCastFromMontage) ? FBabelCastPose() : GetCastPose(Phase);
	// Skinned bodies get a softer version: the AnimBP reads the same pose at full strength.
	const float Scale = UsesChampionBuild() ? 0.6f : 1.f;
	ProceduralAnim->SetCastPose(Pose.Lean * Scale, Pose.Twist * Scale, Pose.Crouch * Scale, Pose.Stretch * Scale);
}

bool ABabelCharacter::TryDodge(FVector WorldDirection)
{
	if (bIsDead)
	{
		return false;
	}
	WorldDirection.Z = 0.f;
	PendingDodgeDirection = WorldDirection.IsNearlyZero() ? -GetActorForwardVector() : WorldDirection.GetSafeNormal();
	// Locked on, the body keeps facing the target and the dodge reads as roll, sidestep or backstep.
	// Free, every dodge is a roll toward the stick (no stick: a backstep).
	if (IsLockedOn())
	{
		const FVector Local = GetActorRotation().UnrotateVector(PendingDodgeDirection);
		PendingDodgeShape = BabelMovement::DodgeShape(BabelMovement::ClassifyDodge(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X))));
	}
	else
	{
		PendingDodgeShape = BabelMovement::DodgeShape(WorldDirection.IsNearlyZero() ? EBabelDodgeKind::Backstep : EBabelDodgeKind::Roll);
	}
	SetWantsSprint(false);

	// Flow: a dash needs a charge (unless a perk makes it free), may cut a connected swing's recovery or the
	// last dash's recovery, and costs less stamina the more of them you chain.
	const float Now = GetWorld()->GetTimeSeconds();
	if (HasStateTag(BabelTags::State_Dodging))
	{
		if (!bDodgeTravelDone)
		{
			return false;
		}
	}
	const bool bFreeAvailable = Intrinsics && Intrinsics->HasFreeDash();
	if (!bFreeAvailable && !DashCharges.CanDash())
	{
		return false;
	}
	// A move that has already gone off can be cut by a dash, Hades style: the hit is out, get moving.
	if (bMoveActive && bMoveRecovering && WeaponArtAbility && HasStateTag(BabelTags::State_Attacking))
	{
		SpendStamina(BabelFlow::CancelStaminaTax);
		CancelAbilitiesOfClass(WeaponArtAbility);
	}
	if (!TryCancelAttackInto(EBabelCancelInto::Dash))
	{
		return false;
	}
	const bool bFree = bFreeAvailable && Intrinsics->ConsumeFreeDash();
	if (HasStateTag(BabelTags::State_Dodging))
	{
		CancelAbilitiesOfClass(DodgeAbility);
	}
	DashChainIndex = (Now - LastDodgeEndTime <= BabelFlow::ChainWindow) ? DashChainIndex + 1 : 0;
	PendingDodgeShape.StaminaScale *= bFree ? 0.f : BabelFlow::ChainStaminaScale(DashChainIndex);
	if (Intrinsics)
	{
		Intrinsics->ModifyDash(PendingDodgeShape);
	}

	StopBlocking();
	// Set up before activating: an ability that ends inside its own activation reports back through
	// NotifyDodgeEnded, which then finds the state to undo. Pass through bodies while travelling.
	bDodgeRunning = true;
	bDodgeTravelDone = false;
	bNextAttackIsDashStrike = false;
	SavedPawnResponse = GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Pawn);
	if (SavedPawnResponse == ECR_Overlap)
	{
		SavedPawnResponse = ECR_Block;
	}
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	bool bDodged = AbilitySystem->TryActivateAbilityByClass(DodgeAbility);
	if (!bDodged || !bDodgeRunning)
	{
		if (bDodgeRunning)
		{
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnResponse);
			bDodgeRunning = false;
		}
		bDodged = false;
	}
	if (bDodged)
	{
		if (!bFree)
		{
			DashCharges.Consume();
		}
		if (Intrinsics)
		{
			Intrinsics->OnDashStarted();
		}
		if (IsPlayerControlled())
		{
			Habits.Note(EBabelAnswer::Dodge, 1.f);
		}
		LastDodgeStartTime = GetWorld()->GetTimeSeconds();
		DodgeStartLocation = GetActorLocation();
		TryComboStep();
		bPerfectDodgeSpent = false;
		UBabelAudioSubsystem::Play(this, PendingDodgeShape.Kind == EBabelDodgeKind::Roll ? EBabelSoundCue::DodgeRoll : EBabelSoundCue::DodgeStep,
			GetActorLocation());
		ProceduralAnim->Strike(PendingDodgeDirection.IsNearlyZero() ? GetActorForwardVector() : PendingDodgeDirection, 0.35f);
	}
	return bDodged;
}

FVector ABabelCharacter::ConsumeDodgeDirection()
{
	const FVector Dir = PendingDodgeDirection.IsNearlyZero() ? -GetActorForwardVector() : PendingDodgeDirection;
	PendingDodgeDirection = FVector::ZeroVector;
	return Dir;
}

void ABabelCharacter::SetWantsSprint(bool bWants)
{
	bWantsSprint = bWants;
	if (UBabelMovementComponent* Move = GetBabelMovement())
	{
		const bool bWas = Move->IsSprinting();
		Move->SetSprinting(bWants && CanMove() && GetStamina() > 1.f);
		if (!bWas && Move->IsSprinting())
		{
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::SprintStart, GetActorLocation());
		}
	}
}

bool ABabelCharacter::IsSprinting() const
{
	const UBabelMovementComponent* Move = GetBabelMovement();
	return Move && Move->IsSprinting();
}

UBabelMovementComponent* ABabelCharacter::GetBabelMovement() const
{
	return Cast<UBabelMovementComponent>(GetCharacterMovement());
}

UAnimMontage* ABabelCharacter::GetDodgeMontageFor(EBabelDodgeKind Kind) const
{
	UAnimMontage* Specific = nullptr;
	switch (Kind)
	{
	case EBabelDodgeKind::Roll: Specific = DodgeForwardMontage; break;
	case EBabelDodgeKind::Backstep: Specific = DodgeBackMontage; break;
	case EBabelDodgeKind::SidestepLeft: Specific = DodgeLeftMontage; break;
	case EBabelDodgeKind::SidestepRight: Specific = DodgeRightMontage; break;
	default: break;
	}
	return Specific ? Specific : DodgeMontage.Get();
}

void ABabelCharacter::TickSprint(float DeltaSeconds)
{
	UBabelMovementComponent* Move = GetBabelMovement();
	if (!Move)
	{
		return;
	}
	// Re-arm after a dodge or an attack ends while the button is still held (roll into a run).
	if (bWantsSprint && !Move->IsSprinting() && CanMove() && GetStamina() > 10.f)
	{
		Move->SetSprinting(true);
	}
	if (!Move->IsSprinting())
	{
		return;
	}
	if (!CanMove() || IsLockedOn() || GetStamina() <= 0.f)
	{
		Move->SetSprinting(false);
		return;
	}
	SpendStamina(Move->SprintStaminaPerSecond * DeltaSeconds);
}

void ABabelCharacter::TickFootsteps(float DeltaSeconds)
{
	if (bFootstepsFromAnimNotifies || !GetCharacterMovement()->IsMovingOnGround())
	{
		return;
	}
	const float Speed = GetVelocity().Size2D();
	if (Speed < 40.f)
	{
		// Standing: the next step lands half a stride in, so starting to walk makes a sound straight away.
		FootstepDistance = FMath::Max(FootstepDistance, BabelAudio::StrideLength(0.f, GetFootstepScale()) * 0.5f);
		return;
	}
	FootstepDistance += Speed * DeltaSeconds;
	const float Stride = BabelAudio::StrideLength(Speed, GetFootstepScale());
	if (FootstepDistance >= Stride)
	{
		FootstepDistance -= Stride;
		PlayFootstep();
	}
}

void ABabelCharacter::PlayFootstep()
{
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const float SpeedFrac = GetCharacterMovement()->MaxWalkSpeed > 0.f ? GetVelocity().Size2D() / GetCharacterMovement()->MaxWalkSpeed : 0.f;
	// Running is louder than walking; sprinting louder still.
	UBabelAudioSubsystem::Play(this, IsHeavyFooted() ? EBabelSoundCue::FootstepHeavy : EBabelSoundCue::Footstep, Feet,
		FMath::Clamp(0.5f + 0.5f * SpeedFrac, 0.4f, 1.3f));
}

void ABabelCharacter::PlayHitSounds(const FBabelAttack& Attack, const FBabelDamageResult& Result, EBabelHitOutcome Outcome, bool bCrit, const FVector& HitDirection)
{
	const FVector At = GetActorLocation() - HitDirection * 30.f;

	// The visual layers (spark, floor mark, flash) land on the same frame as the sound.
	{
		FBabelImpactRequest Impact;
		Impact.Kind = BabelImpact::KindFor(Outcome, Attack.bIsHeavy, bCrit);
		Impact.DamageType = Attack.DamageType;
		Impact.Location = At + FVector(0.f, 0.f, 30.f);
		Impact.Direction = HitDirection;
		Impact.Floor = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Impact.Strength = BabelImpact::StrengthFor(Impact.Kind, static_cast<float>(Result.Final));
		BabelImpact::Play(this, Impact);
	}

	switch (Outcome)
	{
	case EBabelHitOutcome::Blocked:
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::Block, At, Attack.bIsHeavy ? 1.2f : 0.9f);
		return;
	case EBabelHitOutcome::GuardBroken:
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::GuardBreak, At);
		return;
	default:
		break;
	}
	const FVector2D Shape = BabelAudio::ImpactShape(static_cast<float>(Result.Final), Attack.bIsHeavy, bCrit);
	UBabelAudioSubsystem::Play(this, BabelAudio::ImpactCue(Attack.DamageType), At, Shape.X, Shape.Y);
	if (bCrit)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, At);
	}
	if (Outcome == EBabelHitOutcome::Staggered)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::Stagger, At);
	}
	if (IsPlayerControlled() && Result.Final > 0)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::PlayerHurt, At, FMath::Clamp(Result.Final / 15.f, 0.5f, 1.2f));
	}
	if (Outcome == EBabelHitOutcome::Killed && !IsPlayerControlled())
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::EnemyDeath, At, FMath::Clamp(GetMaxHealth() / 80.f, 0.6f, 1.3f));
	}
}

void ABabelCharacter::ApplyTalismanHitEffects(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FBabelDamageResult& Result, EBabelHitOutcome& Outcome)
{
	const float Dealt = static_cast<float>(Result.Final);
	UBabelBuildComponent* AttackerBuild = Attacker->UsesChampionBuild() ? Attacker->Build.Get() : nullptr;
	UBabelBuildComponent* MyBuild = UsesChampionBuild() ? Build.Get() : nullptr;

	// Wrath: both sides charge their ultimates. Taking hits charges faster (comebacks).
	Attacker->AddWrath(BabelEconomy::WrathFromDealing(Dealt, AttackerBuild ? AttackerBuild->SumAugment(EBabelAugmentEffect::WrathGain) : 0.f));
	AddWrath(BabelEconomy::WrathFromTaking(Dealt, MyBuild ? MyBuild->SumAugment(EBabelAugmentEffect::WrathGain) : 0.f));

	if (MyBuild && Dealt > 0.f && Outcome != EBabelHitOutcome::Blocked)
	{
		MyBuild->NotifyHurt(); // the kill streak ends
	}

	// Lifesteal: talismans plus buffs (Ascendance).
	const float Steal = (AttackerBuild ? AttackerBuild->SumAugment(EBabelAugmentEffect::Lifesteal) : 0.f) + Attacker->GetBuffLifesteal()
		+ (Attacker->Intrinsics ? Attacker->Intrinsics->GetLifestealBonus() : 0.f);
	if (Steal > 0.f && Dealt > 0.f)
	{
		Attacker->Heal(Dealt * Steal / 100.f);
	}

	// Thorns: melee only (close attackers, not projectiles or ground effects).
	if (MyBuild && !Attack.bNoHitStop && FVector::Dist2D(Attacker->GetActorLocation(), GetActorLocation()) < 400.f)
	{
		const int32 Thorns = FMath::RoundToInt(MyBuild->SumAugment(EBabelAugmentEffect::Thorns));
		if (Thorns > 0 && !Attacker->IsDead())
		{
			Attacker->ApplyDirectDamage(Thorns, this, TEXT("thorns"), FLinearColor(0.5f, 0.8f, 0.3f));
		}
	}

	// Bash: a chance to stagger outright (not through hyper armor, not on a block).
	if (AttackerBuild && Outcome == EBabelHitOutcome::Hit && !HasStateTag(BabelTags::State_HyperArmor) && !HasStateTag(BabelTags::State_Staggered))
	{
		const float Chance = AttackerBuild->SumAugment(EBabelAugmentEffect::Bash);
		if (Chance > 0.f && DamageRng.FRandRange(0.f, 100.f) < Chance)
		{
			BeginStagger(StaggerDuration * 0.6f);
			Outcome = EBabelHitOutcome::Staggered;
		}
	}
}

void ABabelCharacter::ApplyCleave(const FBabelAttack& Attack, const ABabelCharacter* Primary)
{
	if (!Build || !UsesChampionBuild() || !Primary)
	{
		return;
	}
	const float Pct = Build->SumAugment(EBabelAugmentEffect::Cleave);
	const int32 Splash = FMath::RoundToInt(Attack.BaseDamage * Pct / 100.f);
	if (Splash <= 0)
	{
		return;
	}
	const FVector Center = Primary->GetActorLocation();
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == this || Other == Primary || Other->IsDead() || Other->GetTeam() == Team)
		{
			continue;
		}
		if (FVector::Dist2D(Other->GetActorLocation(), Center) < 220.f)
		{
			Other->ApplyDirectDamage(Splash, this, TEXT("cleave"), FLinearColor(0.9f, 0.75f, 0.4f));
		}
	}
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
// Weapon art

bool ABabelCharacter::TryWeaponArt()
{
	if (bIsDead || !WeaponArt.IsValid() || !WeaponArtAbility)
	{
		return false;
	}
	PendingMoveSlot = WeaponArtSlot;
	return StartPendingSpecialMove();
}

bool ABabelCharacter::TrySkill(int32 Slot)
{
	if (bIsDead || !Skills.IsValidIndex(Slot) || !WeaponArtAbility)
	{
		return false;
	}
	PendingMoveSlot = Slot;
	return StartPendingSpecialMove();
}

bool ABabelCharacter::TryUltimate()
{
	if (bIsDead || !IsUltimateReady() || !WeaponArtAbility)
	{
		return false;
	}
	PendingMoveSlot = UltimateSlot;
	return StartPendingSpecialMove();
}

bool ABabelCharacter::TryBorrowed()
{
	if (bIsDead || !HasBorrowed() || !WeaponArtAbility)
	{
		return false;
	}
	PendingMoveSlot = BorrowedSlot;
	return StartPendingSpecialMove();
}

bool ABabelCharacter::StartPendingSpecialMove()
{
	// The Architect's Silence: no special moves at all.
	if (const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		if (GM->IsSilenced())
		{
			if (IsPlayerControlled())
			{
				Popup(TEXT("SILENCED"), FString(), FLinearColor(0.8f, 0.8f, 0.9f));
			}
			PendingMoveSlot = WeaponArtSlot;
			return false;
		}
	}
	// Only cut a swing or a dash for a move that will actually come out.
	if (!IsPendingMoveReady())
	{
		PendingMoveSlot = WeaponArtSlot;
		return false;
	}
	if (HasStateTag(BabelTags::State_Dodging))
	{
		if (!bDodgeTravelDone)
		{
			return false;
		}
		CancelAbilitiesOfClass(DodgeAbility);
	}
	// Word into word: a spoken word's recovery is cut by the next one, so casts can be strung together.
	if (PendingMoveSlot == SpellSlot && bMoveActive && bMoveRecovering && bActiveMoveIsSpell && HasStateTag(BabelTags::State_Attacking))
	{
		CancelAbilitiesOfClass(WeaponArtAbility);
	}
	if (!TryCancelAttackInto(EBabelCancelInto::Skill))
	{
		return false;
	}
	return AbilitySystem->TryActivateAbilityByClass(WeaponArtAbility);
}

void ABabelCharacter::StealMoveFrom(ABabelCharacter* Victim)
{
	if (!Victim || Victim == this || !UsesChampionBuild() || !Victim->UsesChampionBuild())
	{
		return;
	}
	const FBabelWeaponArt* Pick = nullptr;
	if (Victim->HasUltimate())
	{
		Pick = &Victim->UltimateMove;
	}
	else if (Victim->WeaponArt.IsValid())
	{
		Pick = &Victim->WeaponArt;
	}
	else if (Victim->Skills.Num() > 0)
	{
		Pick = &Victim->Skills[DamageRng.RandRange(0, Victim->Skills.Num() - 1)];
	}
	if (!Pick || !Pick->IsValid())
	{
		return;
	}
	BorrowedMove = *Pick;
	BorrowedMove.Montage = nullptr; // their body's clip, not ours: pick ours by cast style
	BorrowedMove.Cooldown = 0.f;
	BorrowedMove.StaminaCost *= 0.5f;
	if (ActiveAnimSet)
	{
		const EBabelCastStyle Style = BabelCast::Resolve(BorrowedMove.CastStyle, BorrowedMove.Kind, GetWeaponFamily());
		BorrowedMove.Montage = ActiveAnimSet->PickSkillMontage(NAME_None, BorrowedMove.Kind, Style);
	}
	BorrowedUses = 1;
	if (Intrinsics)
	{
		Intrinsics->EmpowerBorrowed(BorrowedMove);
		BorrowedUses = Intrinsics->BorrowedUses();
	}
	BorrowedFrom = Victim->GetChampionName();
	Popup(FString::Printf(TEXT("BORROWED: %s"), *BorrowedMove.Name.ToString().ToUpper()),
		FString::Printf(TEXT("from %s  -  E to cast"), *BorrowedFrom.ToString()), FLinearColor(0.7f, 0.4f, 0.9f));
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::BuffCast, GetActorLocation(), 0.9f);
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->RecordPlayerEvent(this, EBabelRunEvent::Borrowed);
		GM->ReportCombat(FString::Printf(TEXT("%s borrows %s from %s."), *GetChampionName().ToString(), *BorrowedMove.Name.ToString(), *BorrowedFrom.ToString()));
	}
}

void ABabelCharacter::AddWrath(float Amount)
{
	if (!HasUltimate() || Amount <= 0.f)
	{
		return;
	}
	const bool bWasReady = IsUltimateReady();
	Wrath = FMath::Min(BabelEconomy::MaxWrath, Wrath + Amount);
	if (!bWasReady && IsUltimateReady() && IsPlayerControlled())
	{
		Popup(TEXT("WRATH IS FULL"), FString::Printf(TEXT("%s ready"), *UltimateMove.Name.ToString()), FLinearColor(1.f, 0.35f, 0.1f));
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::BuffCast, GetActorLocation(), 0.8f);
	}
}

float ABabelCharacter::GetBuffLifesteal() const
{
	float Total = 0.f;
	for (const FBabelActiveBuff& Active : ActiveBuffs) { Total += Active.Buff.LifestealPct; }
	return Total;
}

bool ABabelCharacter::IsWeaponArtReady() const
{
	return WeaponArt.IsValid() && GetWorld()->GetTimeSeconds() >= WeaponArtReadyTime;
}

float ABabelCharacter::GetWeaponArtCooldownRemaining() const
{
	return FMath::Max(0.f, WeaponArtReadyTime - GetWorld()->GetTimeSeconds());
}

bool ABabelCharacter::IsSkillReady(int32 Slot) const
{
	if (!Skills.IsValidIndex(Slot) || Slot >= BabelSkills::MaxSlots)
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (SkillRecasts[Slot].IsOpen(Now))
	{
		return true; // the next part of a recast move
	}
	if (Skills[Slot].Charges > 1)
	{
		return SkillCharges[Slot].Available(Now, Skills[Slot].Charges) > 0;
	}
	return Now >= SkillReadyTimes[Slot];
}

int32 ABabelCharacter::GetSkillCharges(int32 Slot) const
{
	if (!Skills.IsValidIndex(Slot) || Slot >= BabelSkills::MaxSlots || Skills[Slot].Charges <= 1)
	{
		return -1;
	}
	return SkillCharges[Slot].Available(GetWorld()->GetTimeSeconds(), Skills[Slot].Charges);
}

bool ABabelCharacter::IsSkillRecastOpen(int32 Slot) const
{
	return Slot >= 0 && Slot < BabelSkills::MaxSlots && SkillRecasts[Slot].IsOpen(GetWorld()->GetTimeSeconds());
}

float ABabelCharacter::GetSkillRecastTimeLeft(int32 Slot) const
{
	return IsSkillRecastOpen(Slot) ? FMath::Max(0.f, SkillRecasts[Slot].Until - GetWorld()->GetTimeSeconds()) : 0.f;
}

float ABabelCharacter::GetShield() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() <= ShieldUntil ? ShieldHP : 0.f;
}

float ABabelCharacter::GetSkillCooldownRemaining(int32 Slot) const
{
	if (Slot < 0 || Slot >= BabelSkills::MaxSlots)
	{
		return 0.f;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (SkillRecasts[Slot].IsOpen(Now))
	{
		return 0.f;
	}
	if (Skills.IsValidIndex(Slot) && Skills[Slot].Charges > 1)
	{
		return SkillCharges[Slot].NextIn(Now, Skills[Slot].Charges);
	}
	return FMath::Max(0.f, SkillReadyTimes[Slot] - Now);
}

bool ABabelCharacter::IsPendingMoveReady() const
{
	if (PendingMoveSlot == UltimateSlot)
	{
		return IsUltimateReady();
	}
	if (PendingMoveSlot == BorrowedSlot)
	{
		return HasBorrowed();
	}
	if (PendingMoveSlot == SpellSlot)
	{
		return IsSpellReady(PendingSpellPage);
	}
	return PendingMoveSlot == WeaponArtSlot ? IsWeaponArtReady() : IsSkillReady(PendingMoveSlot);
}

FBabelWeaponArt ABabelCharacter::BeginSpecialMove(int32& OutSlot)
{
	OutSlot = PendingMoveSlot;
	const bool bUltimate = OutSlot == UltimateSlot && HasUltimate();
	const bool bBorrowed = OutSlot == BorrowedSlot && HasBorrowed();
	const bool bSkill = !bUltimate && !bBorrowed && Skills.IsValidIndex(OutSlot) && OutSlot < BabelSkills::MaxSlots;
	// A spell: the spellbook builds it from the word, the stats and the school, and pays its cooldown and price.
	FBabelWeaponArt SpellMove;
	FName SpellWord;
	const bool bSpell = OutSlot == SpellSlot && Spellbook && Spellbook->PrepareCast(PendingSpellPage, SpellMove, SpellWord);
	bActiveMoveIsSpell = bSpell;
	if (IsPlayerControlled() && (bSpell || bSkill))
	{
		Habits.Note(EBabelAnswer::Caster, bSpell ? 1.f : 0.5f);
	}
	bMoveRecovering = false;
	bDrawingMove = false;
	if (!bSkill && !bUltimate && !bBorrowed && !bSpell)
	{
		OutSlot = WeaponArtSlot;
	}
	// A copy: intrinsics may empower this one cast.
	FBabelWeaponArt Move = bSpell ? SpellMove : (bUltimate ? UltimateMove : (bBorrowed ? BorrowedMove : (bSkill ? Skills[OutSlot] : WeaponArt)));
	const float Now = GetWorld()->GetTimeSeconds();

	float StaminaScale = 1.f;
	float CooldownScale = 1.f;
	const FName MoveKey = bSpell ? FName(*FString::Printf(TEXT("Spell.%s"), *SpellWord.ToString()))
		: bUltimate ? FName(TEXT("Ultimate")) : (bBorrowed ? FName(TEXT("Borrowed")) : (bSkill ? FName(*FString::Printf(TEXT("Skill%d"), OutSlot)) : FName(TEXT("Art"))));
	if (Intrinsics)
	{
		StaminaScale = Intrinsics->OnMoveCast(Move, MoveKey);
	}
	// The Hall of Scribes: saying the same thing twice costs more.
	if (const ABabelGameMode* RuleGM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		if (RuleGM->GetFloorRule() == EBabelFloorRule::RepeatTax && MoveKey == LastSpecialKey && !bUltimate)
		{
			StaminaScale *= 1.5f;
			CooldownScale = 1.35f;
			Popup(TEXT("REPEATED"), TEXT("+50% stamina, longer cooldown"), FLinearColor(0.95f, 0.85f, 0.5f));
		}
	}
	LastSpecialKey = MoveKey;

	StopBlocking();
	SpendStamina(Move.StaminaCost * StaminaScale);
	if (bBorrowed)
	{
		--BorrowedUses;
		if (BorrowedUses <= 0)
		{
			BorrowedMove = FBabelWeaponArt();
		}
		if (Intrinsics)
		{
			Intrinsics->OnBorrowedCast();
		}
	}
	else if (bUltimate)
	{
		Wrath = 0.f;
		// The world holds its breath for the big one.
		if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			GM->TriggerSlowMo(0.35f, 0.25f);
			GM->RecordPlayerEvent(this, EBabelRunEvent::Ultimate);
		}
		if (UBabelAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBabelAudioSubsystem>())
		{
			Audio->DuckMusic(0.7f, 1.2f);
		}
	}
	else if (bSpell)
	{
		// Cooldown already paid by the spellbook.
	}
	else if (bSkill)
	{
		// MOBA verbs: a recast window, banked charges, or a plain cooldown.
		const float Cd = Move.Cooldown * CooldownScale;
		FBabelRecast& Recast = SkillRecasts[OutSlot];
		if (Recast.IsOpen(Now))
		{
			if (Recast.Spend())
			{
				// The last part: the payoff, then the cooldown starts.
				Recast.Close();
				SkillReadyTimes[OutSlot] = Now + Cd;
				Move.Hit.StunSeconds = FMath::Max(Move.Hit.StunSeconds, Move.FinalRecastStun);
				Move.Hit.BaseDamage = FMath::RoundToInt(Move.Hit.BaseDamage * Move.FinalRecastScale);
				Move.Hit.PoiseDamage *= Move.FinalRecastScale;
			}
		}
		else if (Move.Recasts > 0)
		{
			// Unused recasts expire with the window, and the cooldown runs from there.
			Recast.Open(Move.Recasts, Now, Move.RecastWindow);
			SkillReadyTimes[OutSlot] = Now + Move.RecastWindow + Cd;
		}
		else if (Move.Charges > 1)
		{
			SkillCharges[OutSlot].Spend(Now, Move.Charges, Cd);
		}
		else
		{
			SkillReadyTimes[OutSlot] = Now + Cd;
		}
	}
	else
	{
		WeaponArtReadyTime = Now + Move.Cooldown * CooldownScale;
	}
	// Arcane Formulas: the right spells in the right order, each within 3s, empower the last one.
	if (bSkill && Build && Build->GetSkills().IsValidIndex(OutSlot))
	{
		if (const FBabelFormulaDef* Formula = Formulas.Cast(Build->GetSkills()[OutSlot].Id, Now))
		{
			const EBabelArcanePath Walked = BabelSpellcraft::WalkedPath(Build->GetKeystones());
			BabelSpellcraft::ApplyFormula(*Formula, Walked, Move);
			ReduceCooldowns(BabelSpellcraft::FormulaCooldownCut(*Formula, Walked));
			Popup(FString::Printf(TEXT("FORMULA: %s"), *Formula->Name.ToString().ToUpper()), BabelSpellcraft::Spell(*Formula), FLinearColor(0.55f, 0.65f, 1.f));
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, GetActorLocation(), 1.4f);
			if (ABabelGameMode* FormulaGM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
			{
				FormulaGM->TriggerSlowMo(0.6f, 0.12f);
			}
		}
	}
	// Stuns, shields and executes grow with the move's own stat, so a skill never leans on another school's stat.
	if (!bSpell)
	{
		const int32 StatMod = FBabelStats::Modifier(GetStats().Get(Move.Hit.ScalingStat));
		if (Move.Hit.StunSeconds > 0.f)
		{
			Move.Hit.StunSeconds = BabelAbilityKit::StunFor(Move.Hit.StunSeconds, StatMod);
		}
		if (Move.Buff.Shield > 0.f)
		{
			Move.Buff.Shield = BabelAbilityKit::ShieldFor(Move.Buff.Shield, StatMod);
		}
		if (Move.Hit.MissingHealthPct > 0.f)
		{
			Move.Hit.MissingHealthPct = BabelAbilityKit::ExecuteFor(Move.Hit.MissingHealthPct, StatMod);
		}
	}
	FaceBestTarget();
	GetCharacterMovement()->StopMovementImmediately();
	bAttackInProgress = true;

	ActiveMove = Move;
	bMoveActive = true;

	// Cast animation: the move's montage, else the anim set's clip for its body language, else the
	// procedural cast pose (TickCastPose) and the anim instance's pose channels.
	ActiveCastStyle = BabelCast::Resolve(Move.CastStyle, Move.Kind, GetWeaponFamily());
	MoveBeganAt = Now;
	CastWindup = Move.Windup * GetWindupMultiplier();
	CastRecovery = Move.Recovery + GetMoveTravelTime(Move);
	UAnimMontage* CastMontage = Move.Montage;
	if (!CastMontage && ActiveAnimSet)
	{
		CastMontage = ActiveAnimSet->PickSkillMontage(NAME_None, Move.Kind, ActiveCastStyle);
	}
	bCastFromMontage = CastMontage != nullptr;

	if (CastMontage)
	{
		PlayAnimMontage(CastMontage, 1.f / FMath::Max(0.1f, GetWindupMultiplier()));
	}
	else
	{
		// No montage yet: the procedural rig sells it. Coil low for slams and leaps, rear back for throws and cries.
		switch (Move.Kind)
		{
		case EBabelArtKind::Leap:
		case EBabelArtKind::Burst:
		case EBabelArtKind::Wave:
			ProceduralAnim->Land(0.8f); // crouch into it
			break;
		case EBabelArtKind::Warcry:
		case EBabelArtKind::Volley:
			ProceduralAnim->Strike(-GetActorForwardVector(), 0.6f);
			break;
		default:
			break;
		}
	}
	PendingMoveSlot = WeaponArtSlot;
	return Move;
}

float ABabelCharacter::GetMoveTravelTime(const FBabelWeaponArt& Move)
{
	return Move.Kind == EBabelArtKind::Leap ? FMath::Max(0.1f, Move.AirTime) : 0.f;
}

void ABabelCharacter::NotifySpecialMoveEnded()
{
	bMoveActive = false;
	bMoveRecovering = false;
	bDrawingMove = false;
}

void ABabelCharacter::BeginDraw()
{
	bDrawingMove = true;
	bDrawGleamCued = false;
	DrawStartTime = GetWorld()->GetTimeSeconds();
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::WindupHeavy, GetActorLocation(), 0.6f, 1.3f);
}

float ABabelCharacter::GetDrawExtra() const
{
	return bDrawingMove && GetWorld() ? GetWorld()->GetTimeSeconds() - DrawStartTime : 0.f;
}

bool ABabelCharacter::TickDraw()
{
	if (!bDrawingMove || bIsDead)
	{
		return false;
	}
	const float Extra = GetDrawExtra();
	if (BabelSpellFeel::IsDrawGleam(Extra) && !bDrawGleamCued)
	{
		// The gleam has a sound, so the timing works without looking at the meter.
		bDrawGleamCued = true;
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, GetActorLocation(), 0.8f, 1.2f);
		OnImpactKick(0.06f);
	}
	return bCastKeyHeld && Extra < BabelSpellFeel::DrawMax;
}

void ABabelCharacter::FinishDraw(FBabelWeaponArt& Move)
{
	if (!bDrawingMove)
	{
		return;
	}
	const float Extra = GetDrawExtra();
	const EBabelDraw Draw = BabelSpellFeel::DrawAt(Extra, Extra >= BabelSpellFeel::DrawMax);
	bDrawingMove = false;
	BabelSpellFeel::ApplyDraw(Move, Draw);
	if (Draw == EBabelDraw::Perfect)
	{
		if (Spellbook)
		{
			Spellbook->RefundLastCast(BabelSpellFeel::PerfectDrawRefund);
		}
		Popup(TEXT("PERFECT DRAW"), TEXT("40% of the cooldown back"), FLinearColor(1.f, 0.95f, 0.7f));
		OnImpactKick(0.2f);
	}
	else if (Draw == EBabelDraw::Drawn)
	{
		Popup(TEXT("DRAWN"), FString(), FLinearColor(0.85f, 0.8f, 1.f));
	}
}

FVector ABabelCharacter::PickMovePoint(const FBabelWeaponArt& Move)
{
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
	ABabelCharacter* Target = GetLockTarget() ? GetLockTarget() : FindNearestEnemy(Move.TravelDistance + 300.f);
	if (Target)
	{
		const FVector To = (Target->GetActorLocation() - GetActorLocation()) * FVector(1.f, 1.f, 0.f);
		const float Dist = FMath::Min(To.Size(), Move.TravelDistance);
		return Feet + To.GetSafeNormal() * Dist;
	}
	return Feet + GetActorForwardVector() * Move.TravelDistance;
}

EBabelComboField ABabelCharacter::GetComboFieldUnderfoot() const
{
	const ABabelTelegraphActor* Field = BabelCombo::FindField(GetWorld(), GetActorLocation(), Team, /*bOwnTeam*/ true);
	return Field ? Field->GetComboField() : EBabelComboField::None;
}

bool ABabelCharacter::TryComboFinisher(FBabelWeaponArt& Move, const FVector& At, float& OutExtraBurst)
{
	OutExtraBurst = 0.f;
	const EBabelComboFinisher Finisher = BabelCombo::FinisherFor(Move.Kind, Move.UsesArea());
	const float Now = GetWorld()->GetTimeSeconds();
	if (Finisher == EBabelComboFinisher::None || Now - LastComboTime < BabelCombo::Cooldown)
	{
		return false;
	}
	// Where the finisher meets the ground: leaps and blinks where they land, bursts where they go off, lanes and
	// volleys where you stand.
	const bool bArrives = Move.Kind == EBabelArtKind::Leap || Move.Kind == EBabelArtKind::Blink || Finisher == EBabelComboFinisher::Burst;
	const FVector Where = bArrives ? At : GetActorLocation();

	// An enemy's ground under your burst: blow it out.
	if (Finisher == EBabelComboFinisher::Burst)
	{
		if (ABabelTelegraphActor* Theirs = BabelCombo::FindField(GetWorld(), Where, Team, /*bOwnTeam*/ false))
		{
			const EBabelComboField Was = Theirs->GetComboField();
			Theirs->EndLinger();
			LastComboTime = Now;
			Popup(TEXT("UNMADE"), FString::Printf(TEXT("their %s is out"), *BabelCombo::FieldName(Was)), BabelCombo::FieldColor(Was));
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::Parry, Where, 0.8f);
			return true;
		}
	}

	const ABabelTelegraphActor* Field = BabelCombo::FindField(GetWorld(), Where, Team, /*bOwnTeam*/ true);
	const FBabelComboResult R = Field ? BabelCombo::Resolve(Field->GetComboField(), Finisher) : FBabelComboResult();
	if (!R.IsValid())
	{
		return false;
	}
	LastComboTime = Now;

	// Reshape the hit.
	if (R.AddStatus.IsSet() && (!Move.Hit.OnHitStatus.IsSet() || Move.Hit.OnHitStatus.Stacks <= R.AddStatus.Stacks))
	{
		Move.Hit.OnHitStatus = R.AddStatus;
	}
	if (!FMath::IsNearlyEqual(R.DamageScale, 1.f))
	{
		Move.Hit.BaseDamage = FMath::Max(1, FMath::RoundToInt(Move.Hit.BaseDamage * R.DamageScale));
	}
	Move.Hit.Knockback *= R.KnockbackScale;
	OutExtraBurst = R.ExtraBurstRadius;

	ApplyComboPayout(R);

	// Say it loud: a combo is a reward for planning, it should feel like one.
	Popup(FString::Printf(TEXT("COMBO: %s"), *R.Name.ToUpper()), FString::Printf(TEXT("%s field"), *BabelCombo::FieldName(R.Field)),
		BabelCombo::FieldColor(R.Field));
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, Where, 1.1f);
	StartHitStop(HitStopDuration * 0.8f);
	++CombosLanded;
	if (IsPlayerControlled())
	{
		if (ABabelGameMode* ComboGM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			ComboGM->OfferTip(EBabelTip::FirstCombo);
		}
	}
	return true;
}

void ABabelCharacter::ApplyComboPayout(const FBabelComboResult& R)
{
	if (R.HealFraction > 0.f)
	{
		Heal(GetMaxHealth() * R.HealFraction);
	}
	if (R.HasBuff())
	{
		FBabelMoveBuff Buff;
		Buff.Label = FText::FromString(R.Name);
		Buff.Duration = FMath::Max(R.BuffDuration, 0.1f);
		Buff.FlatDamage = R.BuffFlatDamage;
		Buff.DefenseBonus = R.BuffDefense;
		Buff.MoveSpeedScale = R.BuffMoveSpeed;
		Buff.CritThresholdDrop = R.BuffCritDrop;
		Buff.Shield = R.BuffShield;
		Buff.LifestealPct = R.BuffLifestealPct;
		AddBuff(Buff);
	}
}

void ABabelCharacter::TryComboStep()
{
	// Dashing out of your own field: the ground gives you a step to take with you. Movement is part of the rotation.
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastComboStepTime < BabelCombo::StepCooldown)
	{
		return;
	}
	const EBabelComboField Field = GetComboFieldUnderfoot();
	const FBabelComboResult R = BabelCombo::ResolveStep(Field);
	if (!R.IsValid())
	{
		return;
	}
	LastComboStepTime = Now;
	ApplyComboPayout(R);
	Popup(R.Name.ToUpper(), FString(), BabelCombo::FieldColor(Field) * 0.9f);
}

void ABabelCharacter::FireMoveHit(const FBabelWeaponArt& InMove, const FVector& At, float Yaw, float FillTime, int32 Slot)
{
	FBabelWeaponArt Move = InMove;
	float ComboBurst = 0.f;
	TryComboFinisher(Move, At, ComboBurst);
	if (ComboBurst > 0.f)
	{
		// The combo's own circle: half the hit, a moment after the move lands.
		FActorSpawnParameters BurstParams;
		BurstParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		BurstParams.Owner = this;
		if (ABabelTelegraphActor* Extra = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), At, FRotator(0.f, Yaw, 0.f), BurstParams))
		{
			FBabelShapeParams Circle;
			Circle.Shape = EBabelTelegraphShape::Circle;
			Circle.Radius = ComboBurst;
			FBabelAttack Half = Move.Hit;
			Half.BaseDamage = FMath::Max(1, Half.BaseDamage / 2);
			Half.DiceCount = FMath::Min(Half.DiceCount, 1);
			Half.bUnparryable = true;
			Extra->Setup(Circle, FillTime + 0.12f, Half, this, Team, EBabelTelegraphStyle::Ally, /*bAutoDetonate*/ true);
		}
	}

	if (Move.Kind == EBabelArtKind::Volley)
	{
		ABabelCharacter* Target = GetLockTarget() ? GetLockTarget() : FindNearestEnemy(1500.f);
		const FVector Forward = GetActorForwardVector();
		const FVector Muzzle = GetActorLocation() + Forward * 60.f + FVector(0.f, 0.f, 30.f);
		const int32 N = FMath::Max(1, Move.Count);
		for (int32 i = 0; i < N; ++i)
		{
			const float Offset = N == 1 ? 0.f : FMath::Lerp(-Move.Spread * 0.5f, Move.Spread * 0.5f, float(i) / (N - 1));
			const FVector Dir = (GetActorRotation() + FRotator(0.f, Offset, 0.f)).Vector();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Params.Owner = this;
			if (ABabelProjectile* P = GetWorld()->SpawnActor<ABabelProjectile>(ABabelProjectile::StaticClass(), Muzzle, Dir.Rotation(), Params))
			{
				P->Launch(Move.Hit, this, Team, Dir, Move.ProjectileSpeed, Move.HomingRate, Target, 18.f);
			}
		}
		return;
	}
	if (!Move.UsesArea())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), At, FRotator(0.f, Yaw, 0.f), Params);
	if (!T)
	{
		return;
	}
	T->Setup(Move.Shape, FillTime, Move.Hit, this, Team, EBabelTelegraphStyle::Ally, /*bAutoDetonate*/ true, Move.LingerSeconds);
	if (Move.LingerSeconds > 0.f)
	{
		// The field this ground holds: named on the move, else healing ground is light, else the hit decides.
		T->SetComboField(BabelCombo::FieldForMove(Move));
	}
	if (Move.ArmSeconds > 0.f && Spellbook)
	{
		Spellbook->TrackGlyph(T, Move, At, Yaw);
	}
	if (Move.Kind == EBabelArtKind::Zone)
	{
		// The ground is the move: every tick is the full hit, minus the shove.
		FBabelAttack ZoneHit = Move.Hit;
		ZoneHit.Knockback = 0.f;
		ZoneHit.PoiseDamage *= 0.5f;
		ZoneHit.bUnblockable = true;
		T->SetLingerHit(ZoneHit);
	}

	// Per-enemy rewards (heal, stamina, cooldown) on the landing and every lingering tick.
	TWeakObjectPtr<ABabelCharacter> WeakThis(this);
	const float HealPer = Move.HealPerHit;
	const float StaminaPer = Move.StaminaPerHit;
	const float RefundPer = Move.CooldownRefundPerHit;
	auto Reward = [WeakThis, HealPer, StaminaPer, RefundPer, Slot](int32 NumHit)
	{
		ABabelCharacter* Self = WeakThis.Get();
		if (!Self || NumHit <= 0 || Self->IsDead())
		{
			return;
		}
		if (HealPer > 0.f) { Self->Heal(HealPer * NumHit); }
		if (StaminaPer > 0.f) { Self->RefundStamina(StaminaPer * NumHit); }
		if (RefundPer > 0.f && (Slot == WeaponArtSlot || Slot >= 0))
		{
			float& ReadyAt = Slot == WeaponArtSlot ? Self->WeaponArtReadyTime : Self->SkillReadyTimes[FMath::Clamp(Slot, 0, BabelSkills::MaxSlots - 1)];
			ReadyAt -= RefundPer * NumHit;
		}
	};
	T->OnLanded.AddLambda([WeakThis, Reward](int32 NumHit)
	{
		// Landing a big move freezes the frame like a heavy hit.
		if (WeakThis.IsValid() && NumHit > 0)
		{
			WeakThis->StartHitStop(WeakThis->HitStopDuration * 1.8f);
		}
		Reward(NumHit);
	});
	if (HealPer > 0.f || StaminaPer > 0.f || RefundPer > 0.f)
	{
		T->OnLingerTick.AddLambda(Reward);
	}
}

void ABabelCharacter::ReleaseSpecialMove(const FBabelWeaponArt& Move, int32 Slot)
{
	const FVector Forward = GetActorForwardVector();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Feet = GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 2.f);
	float Yaw = GetActorRotation().Yaw;
	float FillTime = 0.06f;
	UBabelAudioSubsystem::Play(this, Move.Kind == EBabelArtKind::Warcry ? EBabelSoundCue::BuffCast : EBabelSoundCue::SkillCast, GetActorLocation());

	switch (Move.Kind)
	{
	case EBabelArtKind::Burst:
	case EBabelArtKind::Nova:
		ProceduralAnim->Strike(Forward, 1.2f);
		ProceduralAnim->Land(1.f);
		break;

	case EBabelArtKind::Wave:
		// The fill racing down the lane is the shockwave.
		FillTime = 0.15f;
		ProceduralAnim->Strike(Forward, 1.4f);
		ProceduralAnim->Land(1.4f);
		break;

	case EBabelArtKind::Thrust:
		LaunchCharacter(Forward * Move.TravelDistance * 6.f, true, false);
		FillTime = 0.1f;
		ProceduralAnim->Strike(Forward, 1.5f);
		break;

	case EBabelArtKind::Dash:
		// Lands as the dash ends, along the whole path.
		FillTime = 0.22f;
		ProceduralAnim->Strike(Forward, 1.f);
		break;

	case EBabelArtKind::Volley:
		ProceduralAnim->Strike(-Forward, 0.5f);
		break;

	case EBabelArtKind::Leap:
	{
		// A ballistic arc that lands exactly as the circle on the floor fills.
		const FVector Landing = Move.bPlaceAtTarget ? PickMovePoint(Move) : Feet + Forward * Move.TravelDistance;
		const float Air = GetMoveTravelTime(Move);
		const float Gravity = FMath::Abs(GetCharacterMovement()->GetGravityZ());
		const FVector Horizontal = (Landing - Feet) * FVector(1.f, 1.f, 0.f) / Air;
		LaunchCharacter(Horizontal + FVector(0.f, 0.f, 0.5f * Gravity * Air), true, true);
		if (!Horizontal.IsNearlyZero())
		{
			Yaw = Horizontal.Rotation().Yaw;
			SetActorRotation(FRotator(0.f, Yaw, 0.f));
		}
		Feet = Landing;
		FillTime = Air;
		ProceduralAnim->Strike(Forward, 0.8f);
		break;
	}

	case EBabelArtKind::Blink:
	{
		// Behind the target if one is in reach, otherwise straight ahead. Arrive facing them.
		FVector Dest = Feet + Forward * Move.TravelDistance;
		ABabelCharacter* Target = GetLockTarget() ? GetLockTarget() : FindNearestEnemy(Move.TravelDistance + 200.f);
		if (Move.bPlaceAtTarget && Target)
		{
			const FVector TargetFeet = Target->GetActorLocation() - FVector(0.f, 0.f, Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
			const FVector Through = ((TargetFeet - Feet) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
			Dest = TargetFeet + Through * (Target->GetCapsuleComponent()->GetScaledCapsuleRadius() + GetCapsuleComponent()->GetScaledCapsuleRadius() + 40.f);
		}
		const FVector Origin = GetActorLocation();
		const FRotator Facing = Target ? ((Target->GetActorLocation() - Dest) * FVector(1.f, 1.f, 0.f)).Rotation() : GetActorRotation();
		if (!TeleportTo(Dest + FVector(0.f, 0.f, HalfHeight), FRotator(0.f, Facing.Yaw, 0.f)))
		{
			// Something's in the way: blink as far as the floor allows.
			SetActorLocation(Dest + FVector(0.f, 0.f, HalfHeight), /*bSweep*/ true);
			SetActorRotation(FRotator(0.f, Facing.Yaw, 0.f));
		}
		if (bDrawCombatDebug)
		{
			DrawDebugLine(GetWorld(), Origin, GetActorLocation(), FColor(120, 160, 255), false, 0.35f, 0, 3.f);
		}
		Feet = GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 2.f);
		Yaw = Facing.Yaw;
		FlashHit(FLinearColor(0.4f, 0.6f, 1.f), 0.12f);
		ProceduralAnim->Land(0.8f);
		break;
	}

	case EBabelArtKind::Warcry:
		ProceduralAnim->Strike(Forward, 0.4f);
		ProceduralAnim->Land(0.7f);
		break;

	case EBabelArtKind::Zone:
		if (Move.bPlaceAtTarget)
		{
			Feet = PickMovePoint(Move);
		}
		FillTime = 0.25f;
		ProceduralAnim->Strike(Forward, 0.6f);
		break;
	}

	if (Move.Buff.IsSet())
	{
		AddBuff(Move.Buff);
	}
	if (Move.ArmSeconds > 0.f)
	{
		// A glyph: written now, waits on the floor (or for a dash through it).
		FillTime = Move.ArmSeconds;
	}
	FireMoveHit(Move, Feet, Yaw, FillTime, Slot);
	OnSpecialMoveReleased(Move);
	if (Slot != WeaponArtSlot && Build && Build->HasAugment(EBabelAugmentEffect::FollowThrough))
	{
		FollowThroughCharges = 2;
	}

	// Echo: the same hit again, weaker, a moment after this one lands.
	if (Move.bEcho)
	{
		FBabelWeaponArt Echo = Move;
		Echo.bEcho = false;
		Echo.Buff = FBabelMoveBuff();
		Echo.Hit.BaseDamage = FMath::Max(1, FMath::RoundToInt(Move.Hit.BaseDamage * Move.EchoDamageScale));
		Echo.Hit.PoiseDamage *= Move.EchoDamageScale;
		Echo.LingerSeconds = 0.f;
		const FText EchoName = FText::Format(NSLOCTEXT("Babel", "EchoFmt", "{0} (echo)"), Move.Name);
		Echo.Hit.DisplayName = EchoName;
		const FVector EchoAt = Feet;
		const float EchoYaw = Yaw;
		FTimerHandle EchoTimer;
		GetWorldTimerManager().SetTimer(EchoTimer, FTimerDelegate::CreateWeakLambda(this, [this, Echo, EchoAt, EchoYaw, Slot]()
		{
			if (!bIsDead)
			{
				// Blinks and leaps echo where you are now; everything else where it first landed.
				const bool bFollow = Echo.Kind == EBabelArtKind::Blink;
				const FVector At = bFollow ? GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f) : EchoAt;
				FireMoveHit(Echo, At, EchoYaw, 0.12f, Slot);
				ProceduralAnim->Land(0.5f);
			}
		}), FillTime + Move.EchoDelay, false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Buffs

void ABabelCharacter::AddBuff(const FBabelMoveBuff& Buff)
{
	if (Buff.HealOnCast > 0.f)
	{
		Heal(Buff.HealOnCast);
	}
	if (Buff.Shield > 0.f)
	{
		// Shields don't stack: the bigger one holds, and the timer refreshes.
		ShieldHP = FMath::Max(GetShield(), Buff.Shield);
		ShieldUntil = GetWorld()->GetTimeSeconds() + FMath::Max(1.f, Buff.Duration);
		Popup(FString::Printf(TEXT("SHIELD %.0f"), ShieldHP), FString(), FLinearColor(0.75f, 0.85f, 1.f));
	}
	if (Buff.StaminaOnCast > 0.f)
	{
		RefundStamina(Buff.StaminaOnCast);
	}
	if (!Buff.HasDuration())
	{
		return;
	}

	// Recasting the same buff refreshes it instead of stacking.
	const FString Label = Buff.Label.ToString();
	for (int32 i = ActiveBuffs.Num() - 1; i >= 0; --i)
	{
		if (ActiveBuffs[i].Buff.Label.ToString() == Label)
		{
			if (ActiveBuffs[i].bHoldsHyperArmor)
			{
				AbilitySystem->RemoveLooseGameplayTag(BabelTags::State_HyperArmor);
			}
			ActiveBuffs.RemoveAt(i);
		}
	}

	FBabelActiveBuff& Active = ActiveBuffs.AddDefaulted_GetRef();
	Active.Buff = Buff;
	Active.EndTime = GetWorld()->GetTimeSeconds() + Buff.Duration;
	if (Buff.bHyperArmor)
	{
		AbilitySystem->AddLooseGameplayTag(BabelTags::State_HyperArmor);
		Active.bHoldsHyperArmor = true;
	}
	UpdateWalkSpeed();
	Popup(Label.ToUpper(), FString::Printf(TEXT("%.0fs"), Buff.Duration), FLinearColor(1.f, 0.8f, 0.3f));
}

void ABabelCharacter::TickBuffs()
{
	if (ActiveBuffs.Num() == 0)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	bool bChanged = false;
	for (int32 i = ActiveBuffs.Num() - 1; i >= 0; --i)
	{
		if (Now >= ActiveBuffs[i].EndTime)
		{
			if (ActiveBuffs[i].bHoldsHyperArmor)
			{
				AbilitySystem->RemoveLooseGameplayTag(BabelTags::State_HyperArmor);
			}
			ActiveBuffs.RemoveAt(i);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		UpdateWalkSpeed();
	}
}

void ABabelCharacter::ClearBuffs()
{
	for (const FBabelActiveBuff& Active : ActiveBuffs)
	{
		if (Active.bHoldsHyperArmor && AbilitySystem)
		{
			AbilitySystem->RemoveLooseGameplayTag(BabelTags::State_HyperArmor);
		}
	}
	ActiveBuffs.Reset();
	UpdateWalkSpeed();
}

void ABabelCharacter::UpdateWalkSpeed()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move)
	{
		return;
	}
	if (BaseWalkSpeed <= 0.f)
	{
		BaseWalkSpeed = Move->MaxWalkSpeed;
	}
	float Scale = 1.f;
	for (const FBabelActiveBuff& Active : ActiveBuffs)
	{
		Scale *= FMath::Max(0.1f, Active.Buff.MoveSpeedScale);
	}
	if (Build && UsesChampionBuild())
	{
		Scale *= 1.f + Build->SumAugment(EBabelAugmentEffect::Swiftness) / 100.f;
	}
	if (Spellbook)
	{
		Scale *= Spellbook->HeldSpeedScale();
	}
	if (Discipline)
	{
		Scale *= Discipline->GetWalkScale();
	}
	if (bChargingHeavy)
	{
		Scale *= BabelControls::ChargeWalkScale;
	}
	Move->MaxWalkSpeed = BaseWalkSpeed * Scale;
}

int32 ABabelCharacter::GetBuffFlatDamage() const
{
	int32 Total = 0;
	for (const FBabelActiveBuff& Active : ActiveBuffs) { Total += Active.Buff.FlatDamage; }
	return Total;
}

float ABabelCharacter::GetBuffDefense() const
{
	float Total = 0.f;
	for (const FBabelActiveBuff& Active : ActiveBuffs) { Total += Active.Buff.DefenseBonus; }
	return Total;
}

int32 ABabelCharacter::GetBuffCritDrop() const
{
	int32 Total = 0;
	for (const FBabelActiveBuff& Active : ActiveBuffs) { Total += Active.Buff.CritThresholdDrop; }
	return Total;
}

// ---------------------------------------------------------------------------------------------------------------------
// Status effects

void ABabelCharacter::AddMovementInput(FVector WorldDirection, float ScaleValue, bool bForce)
{
	Super::AddMovementInput(WorldDirection, ScaleValue * StatusEffects.MoveSpeedScale(), bForce);
}

void ABabelCharacter::ApplyStatus(EBabelStatus Status, int32 Stacks, ABabelCharacter* Source)
{
	if (bIsDead || Status == EBabelStatus::None)
	{
		return;
	}
	const bool bWasActive = StatusEffects.Has(Status);
	LastStatusSource = Source;
	const bool bBurst = StatusEffects.Apply(Status, Stacks);

	if (bBurst)
	{
		// Bleed's payoff: a burst that ignores defense.
		int32 Damage = BleedBurstBase;
		for (int32 i = 0; i < BleedBurstDice; ++i)
		{
			Damage += DamageRng.RandRange(1, 6);
		}
		ApplyDirectDamage(Damage, Source, FString::Printf(TEXT("BLEED BURST %d"), Damage), FLinearColor(0.85f, 0.05f, 0.08f));
		ProceduralAnim->Flinch(-GetActorForwardVector(), 1.5f);
		return;
	}
	if (!bWasActive)
	{
		static const FLinearColor Colors[] = {
			FLinearColor::White, FLinearColor(1.f, 0.45f, 0.1f), FLinearColor(0.55f, 0.85f, 1.f), FLinearColor(0.75f, 0.7f, 0.6f), FLinearColor(0.85f, 0.1f, 0.12f)
		};
		const int32 Index = FMath::Clamp(static_cast<int32>(Status), 0, int32(UE_ARRAY_COUNT(Colors)) - 1);
		Popup(FBabelStatusSet::Name(Status), FString(), Colors[Index]);
	}
}

void ABabelCharacter::TickStatusEffects(float DeltaSeconds)
{
	if (StatusEffects.NumActive() == 0)
	{
		return;
	}
	const FBabelStatusTickResult Tick = StatusEffects.Tick(DeltaSeconds);
	if (Tick.BurnDamage > 0)
	{
		ApplyDirectDamage(Tick.BurnDamage, LastStatusSource.Get(), FString::Printf(TEXT("%d BURN"), Tick.BurnDamage), FLinearColor(1.f, 0.5f, 0.15f));
	}
}

void ABabelCharacter::ApplyDirectDamage(int32 Amount, ABabelCharacter* Source, const FString& Label, const FLinearColor& Color)
{
	if (bIsDead || Amount <= 0)
	{
		return;
	}
	bLastHitCrit = false;
	float NewHealth = FMath::Max(0.f, GetHealth() - Amount);
	if (NewHealth <= 0.f)
	{
		TryDeathSave(NewHealth);
	}
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), NewHealth);
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 90.f), Label, FString(), Color);
	}
	if (NewHealth <= 0.f)
	{
		Die(Source);
	}
}

void ABabelCharacter::AddVictimDice(ABabelCharacter* Attacker, const FBabelAttack& Attack, FBabelRollContext& Ctx, bool& bOutShatter) const
{
	bOutShatter = false;
	const UBabelBuildComponent* AB = Attacker ? Attacker->Build.Get() : nullptr;
	if (!AB)
	{
		return;
	}
	// The attacker's intrinsic (Full House, Through the Gap, Momentum).
	if (Attacker->Intrinsics)
	{
		Attacker->Intrinsics->ModifyOutgoing(const_cast<ABabelCharacter*>(this), Attack, Attack.bDashStrike, Ctx);
	}
	// Punisher: hitting someone stuck in their recovery.
	if (AB->HasAugment(EBabelAugmentEffect::Punisher) && IsPunishable())
	{
		Ctx.ExtraDiceSides.Add(6);
		Ctx.ExtraDiceLabels.Add(TEXT("punish"));
	}
	// Shatter: heavy on a chilled target.
	if (Attack.bIsHeavy && AB->HasAugment(EBabelAugmentEffect::Shatter) && StatusEffects.Has(EBabelStatus::Chill))
	{
		Ctx.ExtraDiceSides.Add(8);
		Ctx.ExtraDiceLabels.Add(TEXT("shatter"));
		bOutShatter = true;
	}
	// Executioner: finishing blows come easier.
	if (AB->HasAugment(EBabelAugmentEffect::Executioner) && GetHealth() < GetMaxHealth() * 0.25f)
	{
		Ctx.ExtraDiceSides.Add(8);
		Ctx.ExtraDiceLabels.Add(TEXT("execute"));
	}
	// Opportunist: a die per different affliction.
	if (AB->HasAugment(EBabelAugmentEffect::Opportunist))
	{
		for (int32 i = 0; i < StatusEffects.NumActive(); ++i)
		{
			Ctx.ExtraDiceSides.Add(4);
			Ctx.ExtraDiceLabels.Add(TEXT("opportunist"));
		}
	}
}

void ABabelCharacter::ApplyOnHitStatuses(ABabelCharacter* Attacker, const FBabelAttack& Attack)
{
	if (bIsDead)
	{
		return;
	}
	TArray<FBabelStatusApplication, TInlineAllocator<4>> Rolls;
	if (Attack.OnHitStatus.IsSet())
	{
		Rolls.Add(Attack.OnHitStatus);
	}
	if (const UBabelBuildComponent* AB = Attacker ? Attacker->Build.Get() : nullptr)
	{
		const auto AddAug = [&Rolls, AB](EBabelAugmentEffect Effect, EBabelStatus Status)
		{
			const float Chance = AB->SumAugment(Effect) / 100.f;
			if (Chance > 0.f)
			{
				Rolls.Add(FBabelStatusApplication::Make(Status, Chance));
			}
		};
		AddAug(EBabelAugmentEffect::Kindling, EBabelStatus::Burn);
		AddAug(EBabelAugmentEffect::Frostbite, EBabelStatus::Chill);
		AddAug(EBabelAugmentEffect::Hemorrhage, EBabelStatus::Bleed);
	}
	for (const FBabelStatusApplication& R : Rolls)
	{
		if (DamageRng.FRand() < R.Chance)
		{
			ApplyStatus(R.Status, R.Stacks, Attacker);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// State

bool ABabelCharacter::CanMove() const
{
	return !bIsDead
		&& !HasStateTag(BabelTags::State_Attacking)
		&& !HasStateTag(BabelTags::State_Dodging)
		&& !HasStateTag(BabelTags::State_Staggered)
		&& !(Discipline && Discipline->IsBusy());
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
	float Rating = 0.f;
	switch (Type)
	{
	case EBabelDamageType::Physical: Rating = Attributes->GetArmor(); break;
	case EBabelDamageType::Crushing: Rating = Attributes->GetPoiseDefense(); break;
	case EBabelDamageType::Mystical: Rating = Attributes->GetWard(); break;
	}
	// Sunder strips every defense.
	return FMath::Max(0.f, Rating + GetBuffDefense() - StatusEffects.DefensePenalty());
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
	// Out of a sprint the run goes into the blow (a dash strike, if one is pending, wins).
	const bool bFromSprint = IsSprinting() && !bNextAttackIsDashStrike;
	if (bFromSprint)
	{
		SetWantsSprint(false);
	}
	if (bHeavy && bFromSprint && PendingCharge.Tier == EBabelChargeTier::Tap && LightCombo.Num() > 0)
	{
		ComboIndex = 0;
		SwingPoseStep = -1;
		bSwingIsChainEnd = false;
		bSwingIsFullCharge = false;
		PendingCharge = FBabelChargeRelease();
		return BabelFlow::MakeRunningHeavy(HeavyAttack);
	}
	if (!bHeavy && bFromSprint && LightCombo.Num() > 0)
	{
		bSwingIsChainEnd = false;
		bSwingIsFullCharge = false;
		ComboIndex = LightCombo.Num() > 1 ? 1 : 0;
		++LightAttackCounter;
		SwingPoseStep = 2; // the long reaching thrust
		return BabelFlow::MakeRunningStrike(LightCombo[0]);
	}
	if (bHeavy || LightCombo.Num() == 0)
	{
		ComboIndex = 0;
		bNextAttackIsDashStrike = false;
		SwingPoseStep = -1;
		FBabelAttack Heavy = HeavyAttack;
		bSwingIsChainEnd = false;
		bSwingIsFullCharge = bHeavy && PendingCharge.Tier == EBabelChargeTier::Full;
		if (bHeavy && PendingCharge.Tier != EBabelChargeTier::Tap)
		{
			// Held and released: the coil is spent into the swing.
			BabelControls::ApplyCharge(Heavy, PendingCharge);
			const bool bFull = PendingCharge.Tier == EBabelChargeTier::Full;
			if (PendingCharge.bPerfect)
			{
				RefundStamina(BabelControls::PerfectStaminaRefund);
				Popup(TEXT("PERFECT"), TEXT("released on the gleam"), FLinearColor(1.f, 0.9f, 0.45f));
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, GetActorLocation(), 1.2f);
			}
			else if (bFull)
			{
				Popup(TEXT("FULL CHARGE"), PendingCharge.bOverheld ? TEXT("held too long") : FString(), FLinearColor(1.f, 0.75f, 0.4f));
			}
		}
		PendingCharge = FBabelChargeRelease();
		return Heavy;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (bNextAttackIsDashStrike)
	{
		// Out of a dash: a fast lunging strike, and the chain carries on from its second hit.
		bNextAttackIsDashStrike = false;
		bSwingIsChainEnd = false;
		bSwingIsFullCharge = false;
		ComboIndex = LightCombo.Num() > 1 ? 1 : 0;
		++LightAttackCounter;
		SwingPoseStep = 2; // out of a dash: the thrusting finisher shape
		return BabelFlow::MakeDashStrike(LightCombo[0]);
	}
	// Starting fresh, or paused too long after the last swing: back to the first hit.
	if (!bAttackInProgress && Now - LastAttackEndTime > ComboResetTime)
	{
		ComboIndex = 0;
	}
	FBabelAttack Attack = LightCombo[ComboIndex % LightCombo.Num()];
	SwingPoseStep = ComboIndex % LightCombo.Num();
	// The chain's last blow: a Discipline Form rewrites it into a signature finisher.
	bSwingIsChainEnd = LightCombo.Num() >= 2 && SwingPoseStep == LightCombo.Num() - 1;
	bSwingIsFullCharge = false;
	if (bSwingIsChainEnd && Discipline)
	{
		Discipline->ShapeFinisher(Attack);
	}
	ComboIndex = (ComboIndex + 1) % LightCombo.Num();
	++LightAttackCounter;
	return Attack;
}

void ABabelCharacter::NotifyAttackFinished(bool bWasCancelled)
{
	bAttackInProgress = false;
	if (bWasCancelled && SwingHitTime < 0.f)
	{
		bSwingPoseActive = false; // cancelled out of the wind-up: drop the coil at once
	}
	LastAttackEndTime = GetWorld()->GetTimeSeconds();
}

void ABabelCharacter::SpendStamina(float Amount)
{
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), GetStamina() - Amount);
	LastStaminaSpendTime = GetWorld()->GetTimeSeconds();
}

FVector ABabelCharacter::GetAimInputDirection() const
{
	const FVector Accel = GetCharacterMovement()->GetCurrentAcceleration();
	return Accel.IsNearlyZero() ? FVector::ZeroVector : Accel.GetSafeNormal2D();
}

ABabelCharacter* ABabelCharacter::FindAimTarget(float MaxDistance) const
{
	const FVector Input = GetAimInputDirection();
	ABabelCharacter* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == this || Other->IsDead() || Other->GetTeam() == Team)
		{
			continue;
		}
		const float Score = BabelMovement::AimScore(Other->GetActorLocation() - GetActorLocation(), Input, MaxDistance, 70.f);
		if (Score >= 0.f && Score < BestScore)
		{
			BestScore = Score;
			Best = Other;
		}
	}
	// Pushing away from everyone: swing where the stick points, don't snap back to the nearest enemy.
	return Best;
}

float ABabelCharacter::GetAttackLungeDistance(const FBabelAttack& Attack) const
{
	const ABabelCharacter* Target = LockTarget.IsValid() ? LockTarget.Get() : FindAimTarget(Attack.Range + 250.f);
	const float Dist = Target ? FVector::Dist2D(Target->GetActorLocation(), GetActorLocation())
		- Target->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.f;
	return BabelMovement::MagnetLunge(Dist, Attack.Range, Attack.LungeDistance, Target != nullptr);
}

void ABabelCharacter::NoteCombo(EBabelComboLink Link)
{
	if (bIsDead || !IsPlayerControlled() || !GetWorld())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FBabelComboStep Step = Combo.Add(Link, Now);
	if (Step.bTierUp)
	{
		const int32 Pct = FMath::RoundToInt((BabelCombo::DamageScaleFor(Step.Tier) - 1.f) * 100.f);
		Popup(BabelCombo::TierName(Step.Tier).ToUpper(), FString::Printf(TEXT("%d kinds in the chain  +%d%% damage"), Combo.Variety(), Pct),
			FLinearColor(1.f, 0.85f, 0.45f));
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, GetActorLocation(), 0.5f + 0.15f * Step.Tier, 0.9f + 0.1f * Step.Tier);
		OnImpactKick(0.06f * Step.Tier);
	}
	if (const FBabelComboRecipeDef* Recipe = BabelCombo::Find(Step.Recipe))
	{
		switch (Step.Recipe)
		{
		case EBabelComboRecipe::ThreadTheNeedle:   RefundDashCharges(1); break;
		case EBabelComboRecipe::AnvilPsalm:        ReduceCooldowns(BabelCombo::AnvilCooldownCut); break;
		case EBabelComboRecipe::RiverThroughStone: if (Discipline) { Discipline->GainBreath(BabelCombo::RecipeRefund); } break;
		case EBabelComboRecipe::SpellbreakersCoda: RefundStamina(BabelCombo::RecipeRefund); break;
		default: break;
		}
		Popup(Recipe->Name.ToString().ToUpper(), Recipe->Payoff.ToString(), FLinearColor(0.75f, 0.9f, 1.f));
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, GetActorLocation(), 0.8f, 1.2f);
	}
}

float ABabelCharacter::GetComboDamageScale() const
{
	return GetWorld() && Combo.IsAlive(GetWorld()->GetTimeSeconds()) ? BabelCombo::DamageScaleFor(Combo.Tier()) : 1.f;
}

void ABabelCharacter::SetHeavyCharge(bool bCharging, float Meter, bool bGleam)
{
	const bool bWas = bChargingHeavy;
	bChargingHeavy = bCharging;
	HeavyChargeMeter = FMath::Clamp(Meter, 0.f, 1.f);
	bHeavyChargeGleam = bCharging && bGleam;
	if (bWas != bCharging)
	{
		UpdateWalkSpeed();
	}
}

bool ABabelCharacter::TryTechnique()
{
	if (bIsDead || !Discipline || !Discipline->HasTechnique() || !CanMove())
	{
		return false;
	}
	StopBlocking();
	ABabelCharacter* Target = LockTarget.IsValid() ? LockTarget.Get() : FindAimTarget(BabelDiscipline::StridesReach);
	FVector Aim = GetAimInputDirection();
	if (Aim.IsNearlyZero())
	{
		Aim = Target ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	}
	return Discipline->StartTechnique(Target, Aim);
}

void ABabelCharacter::FaceBestTarget()
{
	ABabelCharacter* Target = LockTarget.IsValid() ? LockTarget.Get() : FindAimTarget(450.f);
	if (IsPlayerControlled())
	{
		// The swing goes where the stick points; assist bends it only onto an enemy close to that line.
		const FVector Stick = GetAimInputDirection();
		const FVector ToTarget = Target ? Target->GetActorLocation() - GetActorLocation() : FVector::ZeroVector;
		const FVector Facing = LastMoveDirection.IsNearlyZero() ? GetActorForwardVector() : LastMoveDirection;
		const FVector Dir = BabelControls::ResolveSwingDirection(Stick, Stick.Size(), ToTarget, Target != nullptr, LockTarget.IsValid(),
			Stick.IsNearlyZero() && !Target ? Facing : GetActorForwardVector());
		SetActorRotation(Dir.Rotation());
		return;
	}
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
	bAttackHitLanded = false;
	bCurrentAttackHeavy = Attack.bIsHeavy;
	bCurrentDashStrike = Attack.bDashStrike;
	if (Intrinsics)
	{
		Intrinsics->OnAttackStarted(Attack.bDashStrike ? FName(TEXT("DashStrike"))
			: Attack.bRunning ? FName(TEXT("Running"))
			: (Attack.bIsHeavy ? FName(TEXT("Heavy")) : FName(TEXT("Light"))), Attack.bIsHeavy);
	}
	if (Attack.bRunning)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::DodgeStep, GetActorLocation(), Attack.bIsHeavy ? 0.85f : 1.2f);
	}
	if (Attack.bDashStrike)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::DodgeStep, GetActorLocation(), 1.1f);
		if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			GM->RecordPlayerEvent(this, EBabelRunEvent::DashStrike);
		}
	}
	WindupStartTime = GetWorld()->GetTimeSeconds();
	HitExpectedTime = WindupStartTime + Attack.Windup * WindupMultiplier;
	// The swing rig: an arc for this weapon and chain step, unless a montage is animating it.
	bSwingPoseActive = Attack.Montage == nullptr;
	bSwingHeavy = Attack.bIsHeavy;
	SwingArc = BabelSwingPose::ArcFor(GetWeaponFamily(), Attack.bIsHeavy ? -1 : SwingPoseStep);
	SwingHitTime = -1.f;
	SwingRecovery = FMath::Max(0.1f, Attack.Recovery);
	bTelegraphing = true;
	GetCharacterMovement()->StopMovementImmediately();
	if (Attack.bIsHeavy)
	{
		// Heavies creak as they coil: an audio tell to go with the gold ring.
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::WindupHeavy, GetActorLocation());
	}
}

void ABabelCharacter::EndTelegraph()
{
	bTelegraphing = false;
}

void ABabelCharacter::PerformAttackHit(const FBabelAttack& Attack)
{
	bTelegraphing = false;
	bAttackHitLanded = true; // from here the swing's recovery may be cancelled
	SwingHitTime = GetWorld()->GetTimeSeconds();
	UBabelAudioSubsystem::Play(this, Attack.bIsHeavy ? EBabelSoundCue::SwingHeavy : EBabelSoundCue::SwingLight, GetActorLocation(),
		Attack.bIsHeavy ? 1.f : 0.85f);

	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector();
	const float CosArc = FMath::Cos(FMath::DegreesToRadians(Attack.ArcDegrees));
	bool bHitAnything = false;
	ABabelCharacter* Primary = nullptr;
	int32 BodiesHit = 0;
	bool bKilledAny = false;

	// Vow of the Coal: with breath in you, light blows carry fire (unless the weapon already brings a status).
	FBabelAttack Swing = Attack;
	if (Discipline && !Swing.bIsHeavy && !Swing.OnHitStatus.IsSet())
	{
		const int32 Coal = Discipline->GetCoalStacks(true);
		if (Coal > 0)
		{
			Swing.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, Coal);
		}
	}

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
		bool bLandedOnThis = false;
		for (int32 Strike = 0; Strike < FMath::Max(1, Attack.HitsPerSwing) && !Other->IsDead(); ++Strike)
		{
			const bool bLanded = Other->ReceiveHit(this, Swing);
			bHitAnything |= bLanded;
			bLandedOnThis |= bLanded;
			if (bLanded && Intrinsics)
			{
				Intrinsics->OnHitLanded(Other, Attack, 0);
			}
			if (bLanded && !Primary)
			{
				Primary = Other;
			}
		}
		if (bLandedOnThis)
		{
			++BodiesHit;
			bKilledAny |= Other->IsDead();
		}
	}
	ApplyCleave(Attack, Primary);
	ApplyOmensOnSwing(Attack, Primary);

	// The combo chain: what kind of blow this was.
	if (BodiesHit > 0)
	{
		NoteCombo(Attack.bFormFinisher || bSwingIsChainEnd ? EBabelComboLink::Finisher
			: Attack.bDashStrike ? EBabelComboLink::DashStrike
			: Attack.bIsHeavy ? EBabelComboLink::Heavy
			: EBabelComboLink::Light);
	}

	// Weaving: a chain's last blow or a full charged heavy that connects opens a window for a better word.
	if (Spellbook && BodiesHit > 0)
	{
		if (bSwingIsFullCharge)
		{
			Spellbook->NoteWeave(EBabelWeave::Followthrough);
		}
		else if (bSwingIsChainEnd)
		{
			Spellbook->NoteWeave(EBabelWeave::Bladecast);
		}
	}

	// Discipline: every landed swing feeds the breath; a form's finisher does its signature thing.
	if (Discipline && BodiesHit > 0)
	{
		FBabelBreathGain Gain;
		Gain.TargetsHit = BodiesHit;
		Gain.bFinisher = Attack.bFormFinisher;
		Gain.bHeavy = Attack.bIsHeavy;
		Gain.bKilled = bKilledAny;
		Discipline->OnSwingLanded(Gain);
		if (Attack.bFormFinisher && Primary)
		{
			Discipline->OnFinisherLanded(Primary, Attack);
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
	// Momentum: the light chain builds, +1 per step up to +3.
	if (Build && !Attack.bIsHeavy && Build->HasAugment(EBabelAugmentEffect::Momentum) && LightCombo.Num() > 1)
	{
		const int32 Step = (ComboIndex + LightCombo.Num() - 1) % LightCombo.Num();
		Ctx.FlatBonus += FMath::Min(3, Step);
	}

	// Follow Through: the lights after a skill carry its momentum.
	if (FollowThroughCharges > 0 && !Attack.bIsHeavy && !Attack.bIsSkill)
	{
		--FollowThroughCharges;
		Ctx.ExtraDiceSides.Add(6);
		Ctx.ExtraDiceLabels.Add(TEXT("follow through"));
	}

	// Buffs from war cries, smoke and the wheel.
	Ctx.FlatBonus += GetBuffFlatDamage();
	Ctx.CritThreshold = FMath::Max(2, Ctx.CritThreshold - GetBuffCritDrop());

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
	// The Foundations: the builders' ghosts reform once, unless a crit put them down.
	if (!UsesChampionBuild() && !bReformed && !bLastHitCrit)
	{
		const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
		if (GM && GM->GetFloorRule() == EBabelFloorRule::Reform)
		{
			bReformed = true;
			InOutHealth = GetMaxHealth() * 0.4f;
			Popup(TEXT("REFORMS"), TEXT("crit it to keep it down"), FLinearColor(0.6f, 0.85f, 1.f));
			FlashHit(FLinearColor(0.5f, 0.8f, 1.f) * 3.f, 0.4f);
			return true;
		}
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
	// The Phoenix Plume on your belt: it burns instead of you, once.
	static const FName PlumeId(TEXT("PhoenixPlume"));
	if (Build->CountConsumable(PlumeId) > 0 && Build->TakeConsumable(PlumeId))
	{
		const FBabelConsumableDef* Plume = BabelConsumables::Find(PlumeId);
		InOutHealth = GetMaxHealth() * (Plume ? Plume->Magnitude : 0.4f);
		Popup(TEXT("THE PLUME BURNS"), TEXT("you rise again"), FLinearColor(1.f, 0.55f, 0.15f));
		FlashHit(FLinearColor(1.f, 0.6f, 0.2f) * 4.f, 0.5f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::EmberIgnite, GetActorLocation(), 1.2f);
		if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			GM->TriggerSlowMo(0.35f, 0.5f);
		}
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Belt

float ABabelCharacter::GetDraughtReadyIn() const
{
	return GetWorld() ? FMath::Max(0.f, NextDraughtTime - GetWorld()->GetTimeSeconds()) : 0.f;
}

bool ABabelCharacter::DrinkDraught()
{
	if (!Build)
	{
		return false;
	}
	const FName Best = Build->GetBestDraught();
	if (Best.IsNone())
	{
		Popup(TEXT("NO DRAUGHTS"), TEXT("the Broker sells them"), FLinearColor(0.7f, 0.65f, 0.6f));
		return false;
	}
	return UseConsumable(Best);
}

bool ABabelCharacter::UseBeltItem()
{
	if (!Build)
	{
		return false;
	}
	const int32 Slot = Build->GetSelectedBeltSlot();
	if (!Build->GetBelt().IsValidIndex(Slot))
	{
		Popup(TEXT("EMPTY BELT"), FString(), FLinearColor(0.7f, 0.65f, 0.6f));
		return false;
	}
	return UseConsumable(Build->GetBelt()[Slot].Id);
}

bool ABabelCharacter::UseConsumable(FName ConsumableId)
{
	const FBabelConsumableDef* Def = BabelConsumables::Find(ConsumableId);
	if (bIsDead || !Build || !Def || Build->CountConsumable(ConsumableId) <= 0)
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	switch (Def->Kind)
	{
	case EBabelConsumableKind::Potion:
	{
		if (Now < NextDraughtTime)
		{
			Popup(TEXT("NOT YET"), FString::Printf(TEXT("%.1fs"), NextDraughtTime - Now), FLinearColor(0.7f, 0.65f, 0.6f));
			return false;
		}
		if (GetHealth() >= GetMaxHealth() - 0.5f)
		{
			Popup(TEXT("ALREADY WHOLE"), TEXT("save it"), FLinearColor(0.7f, 0.65f, 0.6f));
			return false;
		}
		const float Amount = GetMaxHealth() * Def->Magnitude;
		Heal(Amount);
		NextDraughtTime = Now + BabelConsumables::DraughtCooldown;
		AddBuff(Def->Buff); // stamina, or a lingering effect (honeyed wine)
		Popup(FString::Printf(TEXT("+%.0f"), Amount), Def->Name.ToString(), FLinearColor(0.85f, 0.2f, 0.2f));
		FlashHit(FLinearColor(1.f, 0.25f, 0.2f) * 2.f, 0.2f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::BuffCast, GetActorLocation(), 0.8f);
		break;
	}
	case EBabelConsumableKind::Elixir:
		AddBuff(Def->Buff);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::BuffCast, GetActorLocation());
		break;
	case EBabelConsumableKind::Throw:
	{
		// Smashed at your feet: no wind-up, so it's an answer, not a commitment.
		const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 2.f);
		FireMoveHit(Def->Burst, Feet, GetActorRotation().Yaw, 0.08f, /*Slot*/ -2);
		ProceduralAnim->Strike(GetActorForwardVector(), 0.8f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::Explosion, GetActorLocation());
		Popup(Def->Name.ToString().ToUpper(), FString(), FLinearColor(1.f, 0.6f, 0.3f));
		break;
	}
	case EBabelConsumableKind::Wrath:
		AddWrath(Def->Magnitude);
		Popup(FString::Printf(TEXT("+%.0f WRATH"), Def->Magnitude), FString(), FLinearColor(1.f, 0.35f, 0.1f));
		break;
	case EBabelConsumableKind::Ward:
	default:
		Popup(TEXT("IT WAITS"), TEXT("it saves you when you'd fall"), FLinearColor(1.f, 0.7f, 0.35f));
		return false;
	}
	Build->TakeConsumable(ConsumableId);
	return true;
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
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::PerfectDodge, GetActorLocation());

	// Perfect dodge: the world slows for a breath, and your build cashes in.
	RefundStamina(Build && Build->HasAugment(EBabelAugmentEffect::Slipstream) ? 25.f : 12.f);
	Popup(TEXT("PERFECT DODGE"), FString(), FLinearColor(0.75f, 0.92f, 1.f));
	FireLinkTrigger(EBabelLinkTrigger::PerfectDodge);
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		if (IsPlayerControlled())
		{
			GM->OfferTip(EBabelTip::PerfectDodge);
		}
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

	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->RecordPlayerEvent(this, EBabelRunEvent::PerfectDodge);
	}
	// A perfect dodge gives the dash back: dodge into it, dash out of it.
	DashCharges.Refund(1);
	if (Discipline)
	{
		Discipline->OnPerfectDodge();
	}
	if (Spellbook)
	{
		Spellbook->NoteWeave(EBabelWeave::Slipcast);
	}
	OnPerfectDodge.Broadcast();
}

bool ABabelCharacter::ReceiveHit(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FVector* SourceLocation)
{
	if (bIsDead || !Attacker)
	{
		return false;
	}

	// Mid-stride or mid-leap (Hundred Strides, Falling Lantern): the blow finds nobody there.
	if (Discipline && Discipline->IsUntouchable() && Attacker != this)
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

	// 0. Still Mountain: the stance turns the blow aside from any side, staggers its owner and answers it.
	if (Discipline && Discipline->TryTurnAside(Attack))
	{
		FBabelRollResult None;
		None.Damage.Type = Attack.DamageType;
		Attacker->BeginStagger(1.2f);
		StartHitStop(HitStopDuration * 2.f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::Parry, GetActorLocation() + ToSource * 50.f, 0.8f);
		{
			FBabelImpactRequest Turned;
			Turned.Kind = EBabelImpactKind::Parry;
			Turned.DamageType = Attack.DamageType;
			Turned.Location = GetActorLocation() + ToSource * 50.f + FVector(0.f, 0.f, 40.f);
			Turned.Direction = -ToSource;
			Turned.Strength = 1.2f;
			BabelImpact::Play(this, Turned);
		}
		Popup(TEXT("TURNED ASIDE"), FString(), FLinearColor(0.85f, 0.8f, 0.7f));
		SetActorRotation(ToSource.Rotation());
		ReportToGameMode(Attacker, Attack, None, EBabelHitOutcome::Parried);
		OnHitTaken.Broadcast(Attacker, None.Damage, EBabelHitOutcome::Parried);
		Attacker->OnHitLanded.Broadcast(this, None.Damage, EBabelHitOutcome::Parried);
		Discipline->OnParry();
		if (Spellbook)
		{
			Spellbook->NoteWeave(EBabelWeave::Answer);
		}
		const FVector Here = GetActorLocation();
		Attacker->ReceiveHit(this, BabelDiscipline::MakeCounter(LightCombo.Num() > 0 ? LightCombo[0] : HeavyAttack), &Here);
		OnImpactKick(0.35f);
		return true;
	}

	// 1. Parry: no damage, the attacker is wide open. Area slams can't be parried.
	if (bFrontal && HasStateTag(BabelTags::State_Parrying) && !Attack.bUnparryable)
	{
		if (Discipline)
		{
			Discipline->OnParry();
		}
		if (Spellbook)
		{
			Spellbook->NoteWeave(EBabelWeave::Answer);
		}
		FBabelRollResult None;
		None.Damage.Type = Attack.DamageType;
		Attacker->BeginStagger(ParriedStaggerDuration);
		StartHitStop(HitStopDuration * 2.f);
		if (Intrinsics && Intrinsics->StealsOnParry())
		{
			StealMoveFrom(Attacker); // Tongue-Thief: the parry itself takes the words out of their mouth
		}
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::Parry, GetActorLocation() + ToSource * 50.f);
		{
			FBabelImpactRequest Ring;
			Ring.Kind = EBabelImpactKind::Parry;
			Ring.DamageType = Attack.DamageType;
			Ring.Location = GetActorLocation() + ToSource * 50.f + FVector(0.f, 0.f, 40.f);
			Ring.Direction = -ToSource;
			Ring.Strength = BabelImpact::StrengthFor(EBabelImpactKind::Parry, 0.f);
			BabelImpact::Play(this, Ring);
		}
		if (Build && UsesChampionBuild() && Build->HasAugment(EBabelAugmentEffect::Retort))
		{
			SetActorRotation(ToSource.Rotation());
			FireRetort(Attack);
		}
		ReportToGameMode(Attacker, Attack, None, EBabelHitOutcome::Parried);
		OnHitTaken.Broadcast(Attacker, None.Damage, EBabelHitOutcome::Parried);
		Attacker->OnHitLanded.Broadcast(this, None.Damage, EBabelHitOutcome::Parried);
		return true;
	}

	// 2. Roll with the attacker's whole build: augments, training, crit range. Staggered targets take riposte damage.
	const bool bRiposte = HasStateTag(BabelTags::State_Staggered);
	FBabelRollContext Ctx = Attacker->MakeAttackRollContext(Attack);
	Ctx.Multiplier = bRiposte ? Attacker->BuildRiposteMultiplier : 1.f;
	bool bShatter = false;
	AddVictimDice(Attacker, Attack, Ctx, bShatter);
	Ctx.DefenseRating = GetDefenseRating(Attack.DamageType);
	FBabelRollResult Roll = BabelDice::RollAttack(Attack, Attacker->GetStats(), Ctx, DamageRng);
	bLastHitCrit = Roll.bCrit;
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
		const float PoiseHit = Attack.PoiseDamage * (Attack.DamageType == EBabelDamageType::Crushing ? 1.25f : 1.f)
			* (Intrinsics ? Intrinsics->GetPoiseScale() : 1.f);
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
		else if (!HasStateTag(BabelTags::State_Attacking) && !bArmored && !Attack.bNoHitStop)
		{
			// Light hits flinch but never cancel a committed swing: trading blows is allowed.
			// With an anim set, the react matches the side the hit came from.
			UAnimMontage* React = HitReactMontage;
			if (ActiveAnimSet)
			{
				const FVector Local = GetActorRotation().UnrotateVector(ToSource);
				if (UAnimMontage* Directional = ActiveAnimSet->PickHitReact(FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X))))
				{
					React = Directional;
				}
			}
			if (React)
			{
				PlayAnimMontage(React);
			}
		}
	}

	// A riposte on a champion takes their best move (Prong also takes it on a parry).
	if (Outcome == EBabelHitOutcome::Riposte && UsesChampionBuild() && Attacker->UsesChampionBuild())
	{
		Attacker->StealMoveFrom(this);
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

	// Execute-style hits: a share of the health already lost.
	if (Attack.MissingHealthPct > 0.f && Outcome != EBabelHitOutcome::Blocked && Outcome != EBabelHitOutcome::GuardBroken)
	{
		const int32 Execute = FMath::RoundToInt((GetMaxHealth() - GetHealth()) * Attack.MissingHealthPct / 100.f);
		if (Execute > 0)
		{
			Result.Final += Execute;
			Roll.Notes.Add(FString::Printf(TEXT("+%d execute"), Execute));
		}
	}
	ApplyTalismanHitEffects(Attacker, Attack, Result, Outcome);

	// Spoken words: a residue on this body and a word of another element make a reaction.
	const bool bSpellLanded = Outcome != EBabelHitOutcome::Blocked && Outcome != EBabelHitOutcome::GuardBroken;
	EBabelReaction SpellReaction = EBabelReaction::None;
	if (bSpellLanded && Attack.SpellElement != 0)
	{
		const EBabelSpellElement Incoming = static_cast<EBabelSpellElement>(Attack.SpellElement);
		SpellReaction = BabelSpells::React(GetSpellResidue(), Incoming);
		if (SpellReaction != EBabelReaction::None)
		{
			float Scale = BabelSpells::Reaction(SpellReaction).DamageScale + (Incoming == EBabelSpellElement::Unity ? 0.3f : 0.f);
			if (Attacker->Spellbook)
			{
				Scale *= Attacker->Spellbook->GetReactionBonus();
			}
			Result.Final = FMath::Max(1, FMath::RoundToInt(Result.Final * Scale));
			Roll.Notes.Add(FString::Printf(TEXT("%s x%.2f"), *BabelSpells::Reaction(SpellReaction).Name.ToString().ToLower(), Scale));
		}
	}
	// Syllables held in the mouth: Ash sharpens the attacker, Hush steadies the defender.
	if (Attacker->Spellbook && Attacker->Spellbook->HeldDamageScale() > 1.f)
	{
		Result.Final = FMath::RoundToInt(Result.Final * Attacker->Spellbook->HeldDamageScale());
	}
	if (Spellbook && Spellbook->HeldGuardScale() < 1.f)
	{
		Result.Final = FMath::RoundToInt(Result.Final * Spellbook->HeldGuardScale());
	}
	// The attacker's combo chain.
	if (Attacker->IsPlayerControlled())
	{
		const float ComboScale = Attacker->GetComboDamageScale();
		if (ComboScale > 1.f)
		{
			Result.Final = FMath::RoundToInt(Result.Final * ComboScale);
		}
	}
	// Vow of the Unmoved.
	if (Discipline && Discipline->GetIncomingScale() < 1.f)
	{
		Result.Final = FMath::RoundToInt(Result.Final * Discipline->GetIncomingScale());
	}
	// Omens: an exposed body takes more, an unnerved attacker hits softer.
	{
		const float OmenScale = BabelOmens::IncomingScale(IsExposed(), ExposedPct, Attacker->IsUnnerved(), Attacker->UnnervePct);
		if (!FMath::IsNearlyEqual(OmenScale, 1.f))
		{
			Result.Final = FMath::Max(0, FMath::RoundToInt(Result.Final * OmenScale));
			Roll.Notes.Add(FString::Printf(TEXT("%s x%.2f"), OmenScale > 1.f ? TEXT("exposed") : TEXT("unnerved"), OmenScale));
		}
	}

	// Imbues: magic in the weapon. Only real weapon hits (not words, skills or the procs themselves).
	FBabelImbueProc ImbueProc;
	EBabelReaction ImbueResonance = EBabelReaction::None;
	if (bSpellLanded && Attack.SpellElement == 0 && !Attack.bIsSkill && Attacker->Spellbook)
	{
		ImbueProc = Attacker->Spellbook->EvaluateImbues(Attack, GetSpellResidue(), StatusEffects.Has(EBabelStatus::Chill));
		if (ImbueProc.BonusDamage > 0 || !FMath::IsNearlyEqual(ImbueProc.DamageScale, 1.f))
		{
			Result.Final = FMath::Max(0, FMath::RoundToInt((Result.Final + ImbueProc.BonusDamage) * ImbueProc.DamageScale));
		}
		if (ImbueProc.ResonanceScale > 0.f)
		{
			// Resonant Steel: the blade answers the residue like Firstword would, at a share of the bonus.
			ImbueResonance = BabelSpells::React(GetSpellResidue(), EBabelSpellElement::Unity);
			if (ImbueResonance != EBabelReaction::None)
			{
				const float Bonus = (BabelSpells::Reaction(ImbueResonance).DamageScale - 1.f + 0.3f) * ImbueProc.ResonanceScale;
				Result.Final = FMath::RoundToInt(Result.Final * (1.f + Bonus));
			}
		}
		if (ImbueProc.Fired())
		{
			Roll.Notes.Add(FString::Join(ImbueProc.Notes, TEXT(", ")));
		}
	}

	// The victim's own rules: a front plate, a phased shade, a wisp shield, a cracked carapace.
	const float TraitScale = ScaleIncomingDamage(Attacker, Attack, Result.Type, bFrontal);
	if (!FMath::IsNearlyEqual(TraitScale, 1.f))
	{
		Result.Final = FMath::Max(0, FMath::RoundToInt(Result.Final * TraitScale));
		Roll.Notes.Add(FString::Printf(TEXT("%s x%.2f"), TraitScale < 1.f ? TEXT("resisted") : TEXT("exposed"), TraitScale));
	}

	// Tolling Palm: the mark remembers what this body took from its owner.
	if (Attacker->Discipline)
	{
		Attacker->Discipline->NoteDamageDealt(this, Result.Final);
	}

	// A shield soaks first.
	if (Result.Final > 0 && GetShield() > 0.f)
	{
		const int32 Before = Result.Final;
		Result.Final = BabelAbilityKit::Absorb(ShieldHP, Result.Final);
		Roll.Notes.Add(FString::Printf(TEXT("shield -%d"), Before - Result.Final));
		if (ShieldHP <= 0.f)
		{
			Popup(TEXT("SHIELD BROKEN"), FString(), FLinearColor(0.75f, 0.85f, 1.f));
		}
	}

	const float HealthBefore = GetHealth();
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
	else if (HealthBefore - NewHealth >= GetMaxHealth() * BabelSpellcraft::HeavyHitShare)
	{
		FireLinkTrigger(EBabelLinkTrigger::HeavyHit); // Spite: a big hit hands you an answer
	}
	else if (Outcome != EBabelHitOutcome::Blocked && Outcome != EBabelHitOutcome::GuardBroken)
	{
		if (bShatter)
		{
			StatusEffects.Clear(EBabelStatus::Chill);
			Roll.Notes.Add(TEXT("shattered"));
		}
		ApplyOnHitStatuses(Attacker, Attack);
		// Stuns: a clean hit locks the body, unless it's armoured against it. Big bodies shake most of it off.
		if (Attack.StunSeconds > 0.f && !HasStateTag(BabelTags::State_HyperArmor) && !HasStateTag(BabelTags::State_Staggered))
		{
			const float Stun = BabelAbilityKit::StunOnBody(Attack.StunSeconds, GetBodyWeight() == EBabelBodyWeight::Colossal);
			BeginStagger(Stun);
			Outcome = EBabelHitOutcome::Staggered;
			Popup(TEXT("STUNNED"), FString::Printf(TEXT("%.1fs"), Stun), FLinearColor(1.f, 0.9f, 0.4f));
		}
	}
	ApplyOmensOnReceive(Attacker, Attack, HealthBefore, Result.Final, Outcome);

	if (bSpellLanded && Attack.SpellElement != 0)
	{
		ApplySpellAftermath(Attacker, Attack, SpellReaction, Result.Final, Outcome == EBabelHitOutcome::Killed);
	}
	if (ImbueProc.Fired() || ImbueProc.WordCooldownRefund > 0.f)
	{
		ApplyImbueAftermath(Attacker, ImbueProc, ImbueResonance, Outcome == EBabelHitOutcome::Killed);
	}
	else if (bSpellLanded && !Attack.bIsSkill && Outcome != EBabelHitOutcome::Killed && Attacker->Spellbook
		&& Attacker->Spellbook->GetSpellbladeElement() != EBabelSpellElement::None)
	{
		// Spellblade: the weapon leaves the last word's residue, so the next word reacts.
		SpellResidue = Attacker->Spellbook->GetSpellbladeElement();
		SpellResidueUntil = GetWorld()->GetTimeSeconds() + Attacker->Spellbook->GetResidueDuration();
	}

	// Body language, Diablo style: the size of the hit against the size of the body picks the reaction, and the
	// killing blow (overkill, damage type, the statuses on the body) picks the death.
	const FVector BlowDirection = -ToSource;
	if (Outcome == EBabelHitOutcome::Killed)
	{
		LastKill = FBabelKillContext();
		LastKill.OverkillFraction = FMath::Max(0.f, Result.Final - HealthBefore) / FMath::Max(1.f, GetMaxHealth());
		LastKill.DamageType = Result.Type;
		LastKill.bCrit = Roll.bCrit;
		LastKill.bHeavy = Attack.bIsHeavy || Attack.PoiseDamage >= 40.f;
		LastKill.bRiposte = bRiposte;
		LastKill.BurnStacks = StatusEffects.GetStacks(EBabelStatus::Burn);
		LastKill.ChillStacks = StatusEffects.GetStacks(EBabelStatus::Chill) + (bShatter ? 1 : 0);
		LastKill.BleedStacks = StatusEffects.GetStacks(EBabelStatus::Bleed);
		LastKill.Weight = GetBodyWeight();
		LastKill.Direction = BlowDirection;
	}
	else if (Outcome != EBabelHitOutcome::Blocked && Outcome != EBabelHitOutcome::GuardBroken && !Attack.bNoHitStop)
	{
		FBabelHitReactInput React;
		React.DamageFraction = Result.Final / FMath::Max(1.f, GetMaxHealth());
		React.bPoiseBroken = Outcome == EBabelHitOutcome::Staggered;
		React.bHeavy = Attack.bIsHeavy || Attack.PoiseDamage >= 40.f;
		React.bCrit = Roll.bCrit;
		React.bArmored = HasStateTag(BabelTags::State_HyperArmor);
		React.bCommitted = HasStateTag(BabelTags::State_Attacking);
		React.Weight = GetBodyWeight();
		OnHitReaction(React, BlowDirection);
	}

	if (!Attack.bNoHitStop)
	{
		StartHitStop(Attack.PoiseDamage >= 40.f || Roll.bCrit ? HitStopDuration * 1.6f : HitStopDuration);
	}
	PlayHitSounds(Attack, Result, Outcome, Roll.bCrit, -ToSource);
	ReportToGameMode(Attacker, Attack, Roll, Outcome);
	OnHitTaken.Broadcast(Attacker, Result, Outcome);
	Attacker->OnHitLanded.Broadcast(this, Result, Outcome);
	if (Outcome != EBabelHitOutcome::Blocked)
	{
		Attacker->OnLandedHit(this, Result.Final, Outcome);
	}

	// Combo chain: words, skills and techniques link here (swings link in PerformAttackHit). A real hit taken
	// (not a block) drops the defender's chain.
	if (Outcome != EBabelHitOutcome::Blocked && Outcome != EBabelHitOutcome::GuardBroken)
	{
		const EBabelComboLink Link = Attack.ComboLink != 0 ? static_cast<EBabelComboLink>(Attack.ComboLink)
			: Attack.SpellElement != 0 ? EBabelComboLink::Word
			: Attack.bIsSkill ? EBabelComboLink::Skill
			: EBabelComboLink::None;
		if (Link != EBabelComboLink::None)
		{
			Attacker->NoteCombo(Link);
		}
	}
	if (Outcome != EBabelHitOutcome::Blocked && Result.Final > 0 && Combo.Hits > 0)
	{
		if (IsPlayerControlled() && Combo.Hits >= 5)
		{
			Popup(TEXT("CHAIN BROKEN"), FString::Printf(TEXT("%d hits"), Combo.Hits), FLinearColor(0.6f, 0.55f, 0.5f));
		}
		Combo.Break();
	}

	if (Outcome == EBabelHitOutcome::Killed)
	{
		Die(Attacker);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Magic

bool ABabelCharacter::VoiceSyllable(EBabelSpellElement Syllable)
{
	return !bIsDead && Spellbook && Spellbook->VoiceSyllable(Syllable);
}

bool ABabelCharacter::IsSpellReady(int32 Page) const
{
	return Spellbook && Spellbook->IsReady(Page);
}

bool ABabelCharacter::TrySpell(int32 Page)
{
	if (bIsDead || !Spellbook || !Spellbook->HasMagic() || !WeaponArtAbility)
	{
		return false;
	}
	if (!Spellbook->IsReady(Page))
	{
		if (IsPlayerControlled() && Spellbook->Crafts() && Page < 0 && Spellbook->GetVoicedWord().IsNone())
		{
			Popup(TEXT("THREE SYLLABLES"), TEXT("voice Ash, Hush or Gale first"), FLinearColor(0.75f, 0.6f, 1.f));
		}
		return false;
	}
	PendingMoveSlot = SpellSlot;
	PendingSpellPage = Page;
	return StartPendingSpecialMove();
}

EBabelSpellElement ABabelCharacter::GetSpellResidue() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < SpellResidueUntil ? SpellResidue : EBabelSpellElement::None;
}

float ABabelCharacter::GetSpellResidueTimeLeft() const
{
	return GetSpellResidue() == EBabelSpellElement::None ? 0.f : SpellResidueUntil - GetWorld()->GetTimeSeconds();
}

void ABabelCharacter::PayHealth(float Amount)
{
	if (bIsDead || Amount <= 0.f)
	{
		return;
	}
	const float NewHealth = FMath::Max(1.f, GetHealth() - Amount);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), NewHealth);
	FlashHit(FLinearColor(0.7f, 0.05f, 0.05f), 0.12f);
}

void ABabelCharacter::ApplySpellAftermath(ABabelCharacter* Attacker, const FBabelAttack& Attack, EBabelReaction Reaction, int32 Damage, bool bKilled)
{
	const EBabelSpellElement Incoming = static_cast<EBabelSpellElement>(Attack.SpellElement);
	UBabelSpellbookComponent* Book = Attacker ? Attacker->Spellbook.Get() : nullptr;
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Here = GetActorLocation();

	// Everyone on this body's side within a radius (the splash of a reaction).
	auto ForEachNear = [this, Attacker, Here](float Radius, TFunctionRef<void(ABabelCharacter*)> Fn)
	{
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Other = *It;
			if (Other != this && !Other->IsDead() && Attacker && Other->GetTeam() != Attacker->GetTeam()
				&& FVector::DistSquared2D(Other->GetActorLocation(), Here) <= FMath::Square(Radius))
			{
				Fn(Other);
			}
		}
	};

	if (Reaction != EBabelReaction::None)
	{
		const FBabelReactionDef& Def = BabelSpells::Reaction(Reaction);
		Popup(Def.Name.ToString().ToUpper(), FString(), Def.Color);
		// A reaction is the payoff for setting it up: make it land like one.
		StartHitStop(HitStopDuration * 1.5f);
		if (Attacker)
		{
			Attacker->NoteCombo(EBabelComboLink::Reaction);
			Attacker->OnImpactKick(Def.Radius > 0.f ? 0.3f : 0.2f);
		}
		EBabelSoundCue Cue = EBabelSoundCue::HitCrushing;
		switch (Reaction)
		{
		case EBabelReaction::Shatter:
			StatusEffects.Clear(EBabelStatus::Chill);
			if (!bKilled) { BeginStagger(0.9f); }
			break;
		case EBabelReaction::Scald:
			Cue = EBabelSoundCue::BuffCast;
			StatusEffects.Apply(EBabelStatus::Sunder, 2);
			StatusEffects.Apply(EBabelStatus::Chill, 1);
			ForEachNear(Def.Radius, [](ABabelCharacter* O) { O->StatusEffects.Apply(EBabelStatus::Sunder, 2); O->StatusEffects.Apply(EBabelStatus::Chill, 1); });
			break;
		case EBabelReaction::Wildfire:
			Cue = EBabelSoundCue::EmberIgnite;
			StatusEffects.Apply(EBabelStatus::Burn, 1);
			ForEachNear(Def.Radius, [](ABabelCharacter* O) { O->StatusEffects.Apply(EBabelStatus::Burn, 2); });
			break;
		case EBabelReaction::Updraft:
			Cue = EBabelSoundCue::LeapWhoosh;
			if (!bKilled)
			{
				LaunchCharacter(FVector(0.f, 0.f, 750.f), false, true);
				BeginStagger(1.2f);
			}
			break;
		case EBabelReaction::Stillwind:
			Cue = EBabelSoundCue::RootsCreak;
			if (!bKilled)
			{
				GetCharacterMovement()->StopMovementImmediately();
				StatusEffects.Apply(EBabelStatus::Chill, 2);
				BeginStagger(1.6f);
			}
			break;
		case EBabelReaction::Undertow:
			Cue = EBabelSoundCue::BlinkIn;
			ForEachNear(Def.Radius, [Here](ABabelCharacter* O)
			{
				const FVector Pull = ((Here - O->GetActorLocation()) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
				O->LaunchCharacter(Pull * 900.f + FVector(0.f, 0.f, 120.f), true, true);
				O->StatusEffects.Apply(EBabelStatus::Chill, 1);
			});
			break;
		default:
			break;
		}
		UBabelAudioSubsystem::Play(this, Cue, Here, 1.2f);
		if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			GM->ReportCombat(FString::Printf(TEXT("%s  %s"), *Def.Name.ToString().ToUpper(), *Def.Description.ToString()));
		}
	}

	// The word's own residue stays (after a reaction too), so words chain: frost, fire, frost, fire...
	if (!bKilled && Incoming != EBabelSpellElement::Unity && Incoming != EBabelSpellElement::None)
	{
		SpellResidue = Incoming;
		SpellResidueUntil = Now + (Book ? Book->GetResidueDuration() : BabelSpells::ResidueSeconds);
	}
	else if (Incoming == EBabelSpellElement::Unity)
	{
		SpellResidue = EBabelSpellElement::None;
	}
	if (Book)
	{
		Book->OnSpellHit(Damage, bKilled, Reaction);
	}
}

void ABabelCharacter::ApplyImbueAftermath(ABabelCharacter* Attacker, const FBabelImbueProc& Proc, EBabelReaction Resonance, bool bKilled)
{
	if (!Attacker)
	{
		return;
	}
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Here = GetActorLocation();
	const FVector Feet = Here - FVector(0.f, 0.f, HalfHeight - 2.f);

	// Resonant Steel sets off the reaction (and spends the residue) through the same code as a word.
	if (Resonance != EBabelReaction::None)
	{
		FBabelAttack Unity;
		Unity.SpellElement = static_cast<uint8>(EBabelSpellElement::Unity);
		ApplySpellAftermath(Attacker, Unity, Resonance, 0, bKilled);
	}
	if (!bKilled)
	{
		if (Proc.Residue != EBabelSpellElement::None && Proc.Residue != EBabelSpellElement::Unity)
		{
			SpellResidue = Proc.Residue;
			SpellResidueUntil = GetWorld()->GetTimeSeconds() + (Attacker->Spellbook ? Attacker->Spellbook->GetResidueDuration() : BabelSpells::ResidueSeconds);
		}
		if (Proc.Status != EBabelStatus::None && Proc.StatusStacks > 0)
		{
			StatusEffects.Apply(Proc.Status, Proc.StatusStacks);
		}
		if (Proc.FreezeSeconds > 0.f)
		{
			GetCharacterMovement()->StopMovementImmediately();
			BeginStagger(Proc.FreezeSeconds);
			Popup(TEXT("FROZEN"), FString(), FLinearColor(0.6f, 0.85f, 1.f));
		}
		if (Proc.Knockback > 0.f)
		{
			const FVector Away = ((Here - Attacker->GetActorLocation()) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
			LaunchCharacter(Away * Proc.Knockback + FVector(0.f, 0.f, 150.f), true, true);
		}
	}
	if (Proc.bRefundDash)
	{
		Attacker->RefundDashCharges(1);
	}

	// One telegraphed shape: a ring of fire, a lightning circle, a wind slash, burning ground.
	if (Proc.Area.bSet)
	{
		const FVector AttackerFeet = Attacker->GetActorLocation() - FVector(0.f, 0.f, Attacker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
		const FVector At = Proc.Area.bAtVictim ? Feet : AttackerFeet;
		const float Yaw = Proc.Area.bAtVictim ? Attacker->GetActorRotation().Yaw : ((Feet - AttackerFeet) * FVector(1.f, 1.f, 0.f)).Rotation().Yaw;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = Attacker;
		if (ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), At, FRotator(0.f, Yaw, 0.f), Params))
		{
			T->Setup(Proc.Area.Shape, Proc.Area.Delay, Proc.Area.Hit, Attacker, Attacker->GetTeam(), EBabelTelegraphStyle::Ally, /*bAutoDetonate*/ true, Proc.Area.Linger);
			if (Proc.Area.Linger > 0.f)
			{
				FBabelAttack Tick = Proc.Area.Hit;
				Tick.Knockback = 0.f;
				Tick.bNoHitStop = true;
				T->SetLingerHit(Tick);
			}
		}
	}

	// Stormthread: a short arc to a few bodies nearby. Each arc is a skill hit, so it never procs again.
	if (Proc.ChainTargets > 0)
	{
		TArray<ABabelCharacter*> Near;
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Other = *It;
			if (Other != this && !Other->IsDead() && Other->GetTeam() != Attacker->GetTeam()
				&& FVector::DistSquared2D(Other->GetActorLocation(), Here) <= FMath::Square(Proc.ChainRadius))
			{
				Near.Add(Other);
			}
		}
		Near.Sort([Here](const ABabelCharacter& A, const ABabelCharacter& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), Here) < FVector::DistSquared2D(B.GetActorLocation(), Here);
		});
		FBabelAttack Arc;
		Arc.DisplayName = NSLOCTEXT("Babel", "Stormthread", "Stormthread");
		Arc.BaseDamage = Proc.ChainDamage;
		Arc.DiceCount = 0;
		Arc.DamageType = EBabelDamageType::Mystical;
		Arc.PoiseDamage = 8.f;
		Arc.Knockback = 60.f;
		Arc.bIsSkill = true;
		Arc.bUnparryable = true;
		Arc.bNoHitStop = true;
		for (int32 i = 0; i < Near.Num() && i < Proc.ChainTargets; ++i)
		{
			Near[i]->ReceiveHit(Attacker, Arc, &Here);
			if (bDrawCombatDebug)
			{
				DrawDebugLine(GetWorld(), Here, Near[i]->GetActorLocation(), FColor(170, 140, 255), false, 0.25f, 0, 3.f);
			}
		}
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::BlinkIn, Here, 0.7f, 1.4f);
	}
}

void ABabelCharacter::ReportToGameMode(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FBabelRollResult& Roll, EBabelHitOutcome Outcome)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	const FBabelDamageResult& Result = Roll.Damage;
	if (GM)
	{
		GM->RecordHit(Attacker, this, Result.Final, Outcome, Roll.bCrit);
	}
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
		// Numbers you deal fly up and out; numbers you take fall. Crits shiver gold, killing blows read red.
		EBabelPopupStyle Style = EBabelPopupStyle::Damage;
		if (Outcome == EBabelHitOutcome::Parried || Outcome == EBabelHitOutcome::Blocked)
		{
			Style = EBabelPopupStyle::Text;
		}
		else if (IsPlayerControlled())
		{
			Style = EBabelPopupStyle::Taken;
		}
		else if (Outcome == EBabelHitOutcome::Killed)
		{
			Style = EBabelPopupStyle::Kill;
			Color = FLinearColor(1.f, 0.28f, 0.18f);
		}
		else if (Roll.bCrit)
		{
			Style = EBabelPopupStyle::Crit;
		}
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 110.f), Headline,
			Outcome == EBabelHitOutcome::Parried || IsPlayerControlled() ? FString() : Roll.Breakdown(), Color,
			static_cast<float>(Result.Final), static_cast<uint8>(Style));
	}
}

void ABabelCharacter::ApplyKnockback(const FVector& From, float Strength)
{
	if (FMath::IsNearlyZero(Strength))
	{
		return;
	}
	// Negative strength pulls toward the source (chain hooks), never much past it.
	const FVector ToSelf = GetActorLocation() - From;
	const FVector Away = ToSelf.GetSafeNormal2D();
	if (Strength < 0.f)
	{
		const float MaxPull = ToSelf.Size2D() * 3.5f; // roughly the launch speed that stops at the source's feet
		Strength = -FMath::Min(-Strength, MaxPull);
	}
	LaunchCharacter(Away * Strength, true, false);
}

void ABabelCharacter::StartHitStop(float Duration)
{
	Duration *= BabelFeel::HitStopScale();
	if (Duration <= 0.f)
	{
		return;
	}
	BabelFeel::NoteHitStop(GetWorld()->GetRealTimeSeconds());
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

void ABabelCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// Heavier landings squash more.
	const float Impact = FMath::Clamp(-GetVelocity().Z / 900.f, 0.2f, 1.5f);
	ProceduralAnim->Land(Impact);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::Land, GetActorLocation(), FMath::Clamp(Impact, 0.4f, 1.4f));
	// A hard landing costs a beat: you can't sprint or roll out of it instantly (Hades-style weight).
	LandRecoveryUntil = GetWorld()->GetTimeSeconds() + FMath::Lerp(0.f, 0.18f, FMath::Clamp(Impact - 0.5f, 0.f, 1.f));
	FootstepDistance = 0.f;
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
	StatusEffects.ClearAll();
	ClearBuffs();
	OnDeathBegin(Killer);
	if (Killer && Killer != this && !Killer->IsDead())
	{
		Killer->NotifyKilledOther(this);
	}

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

void ABabelCharacter::NotifyKilledOther(ABabelCharacter* Victim)
{
	if (!Build || !UsesChampionBuild())
	{
		return;
	}
	Build->NotifyKill();
	if (Intrinsics)
	{
		Intrinsics->OnKill(Victim);
	}
	const float KillHeal = Build->SumAugment(EBabelAugmentEffect::Bloodthirst);
	if (KillHeal > 0.f && Victim && !Victim->UsesChampionBuild())
	{
		Heal(KillHeal); // against waves, Bloodthirst heals on every kill
	}
	const float Rush = Build->SumAugment(EBabelAugmentEffect::Bloodrush);
	if (Rush > 0.f)
	{
		WeaponArtReadyTime -= Rush;
		for (float& ReadyAt : SkillReadyTimes)
		{
			ReadyAt -= Rush;
		}
		Popup(TEXT("BLOODRUSH"), FString::Printf(TEXT("-%.0fs cooldowns"), Rush), FLinearColor(0.9f, 0.15f, 0.1f));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Swing rig

FBabelCastPose ABabelCharacter::GetSwingPose() const
{
	if (!bSwingPoseActive || !GetWorld())
	{
		return FBabelCastPose();
	}
	if (SwingHitTime < 0.f)
	{
		return BabelSwingPose::Evaluate(SwingArc, EBabelSwingPhase::Windup, GetWindupAlpha(), bSwingHeavy);
	}
	const float Since = GetWorld()->GetTimeSeconds() - SwingHitTime;
	const float Hold = BabelSwingPose::ReleaseHold(bSwingHeavy);
	if (Since < Hold)
	{
		return BabelSwingPose::Evaluate(SwingArc, EBabelSwingPhase::Release, Since / Hold, bSwingHeavy);
	}
	const float Settle = FMath::Max(0.05f, SwingRecovery - Hold) + 0.15f; // a touch past the recovery, so a chain blends
	const float Alpha = (Since - Hold) / Settle;
	return Alpha >= 1.f ? FBabelCastPose() : BabelSwingPose::Evaluate(SwingArc, EBabelSwingPhase::Recover, Alpha, bSwingHeavy);
}

// ---------------------------------------------------------------------------------------------------------------------
// Omens (Combat/BabelOmens)

bool ABabelCharacter::IsExposed() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < ExposedUntil;
}

void ABabelCharacter::Expose(float Seconds, float Pct)
{
	const float Now = GetWorld()->GetTimeSeconds();
	ExposedPct = IsExposed() ? FMath::Max(ExposedPct, Pct) : Pct;
	ExposedUntil = FMath::Max(ExposedUntil, Now + Seconds);
}

bool ABabelCharacter::IsUnnerved() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < UnnervedUntil;
}

FString ABabelCharacter::GetOmenText() const
{
	return GetWorld() ? BabelOmens::Describe(IsExposed(), IsUnnerved(), Seal, GetWorld()->GetTimeSeconds()) : FString();
}

int32 ABabelCharacter::GetOverwhelmLeft() const
{
	return Build && UsesChampionBuild() && Build->HasAugment(EBabelAugmentEffect::Overwhelm) ? Overwhelm.Left() : 0;
}

int32 ABabelCharacter::GetGrudgeBanked() const
{
	return GetWorld() && Grudge.IsReady(GetWorld()->GetTimeSeconds()) ? FMath::FloorToInt(Grudge.Bank) : 0;
}

ABabelCharacter* ABabelCharacter::NearestFoeTo(const FVector& Point, float Range, const ABabelCharacter* Exclude) const
{
	ABabelCharacter* Best = nullptr;
	float BestDist = Range;
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == this || Other == Exclude || Other->IsDead() || Other->GetTeam() == Team)
		{
			continue;
		}
		const float D = FVector::Dist2D(Other->GetActorLocation(), Point);
		if (D <= BestDist)
		{
			BestDist = D;
			Best = Other;
		}
	}
	return Best;
}

void ABabelCharacter::ApplyOmensOnSwing(const FBabelAttack& Attack, ABabelCharacter* Primary)
{
	if (!Primary || !Build || !UsesChampionBuild() || Attack.bOmen)
	{
		return;
	}
	const FVector Center = Primary->GetActorLocation();
	const bool bLight = !Attack.bIsHeavy && !Attack.bDashStrike && !Attack.bIsSkill;

	// Grudge: what they did to you comes back on this blow.
	if (Build->HasAugment(EBabelAugmentEffect::Grudge) && !Primary->IsDead())
	{
		const int32 Back = Grudge.Spend(GetWorld()->GetTimeSeconds());
		if (Back > 0)
		{
			FBabelAttack Carry = BabelOmens::MakeCarry(Back, NSLOCTEXT("BabelOmens", "GrudgeHit", "Grudge"), EBabelDamageType::Physical);
			Primary->ReceiveHit(this, Carry);
			Popup(FString::Printf(TEXT("GRUDGE +%d"), Back), FString(), FLinearColor(0.85f, 0.25f, 0.2f));
		}
	}

	// Arcwire: light blows jump to the nearest other bodies.
	const float ArcFlat = Build->SumAugment(EBabelAugmentEffect::Arcwire);
	if (bLight && Build->HasAugment(EBabelAugmentEffect::Arcwire))
	{
		TArray<ABabelCharacter*> Candidates;
		TArray<float> Distances;
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Other = *It;
			if (Other != this && Other != Primary && !Other->IsDead() && Other->GetTeam() != Team)
			{
				Candidates.Add(Other);
				Distances.Add(FVector::Dist2D(Other->GetActorLocation(), Center));
			}
		}
		const TArray<int32> Jumps = BabelOmens::PickArcTargets(Distances, BabelOmens::ArcRange, BabelOmens::ArcJumps);
		const bool bFeedsSeals = Build->HasAugment(EBabelAugmentEffect::Reckoning);
		for (const int32 Index : Jumps)
		{
			ABabelCharacter* Struck = Candidates[Index];
			const FVector From = Center;
			Struck->ReceiveHit(this, BabelOmens::MakeArc(FMath::RoundToInt(ArcFlat)), &From);
			if (bFeedsSeals && Struck->SealOwner.Get() == this)
			{
				Struck->Seal.Feed(); // Storm Verdict: the arcs feed the seals
			}
#if ENABLE_DRAW_DEBUG
			DrawDebugLine(GetWorld(), From + FVector(0.f, 0.f, 60.f), Struck->GetActorLocation() + FVector(0.f, 0.f, 60.f), FColor(140, 200, 255), false, 0.15f, 0, 3.f);
#endif
		}
		if (Jumps.Num() > 0)
		{
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::HitMystical, Center, 0.6f, 1.4f);
		}
	}

	// Afterquake: a heavy leaves a ring that lands again half a second later. Step out and let it.
	if (Attack.bIsHeavy && Build->HasAugment(EBabelAugmentEffect::Afterquake))
	{
		FBabelShapeParams Shape;
		Shape.Shape = EBabelTelegraphShape::Circle;
		Shape.Radius = BabelOmens::AfterquakeRadius;
		const FVector Feet = Center - FVector(0.f, 0.f, Primary->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), Feet, FRotator::ZeroRotator, Params))
		{
			T->Setup(Shape, BabelOmens::AfterquakeDelay, BabelOmens::MakeAfterquake(Attack), this, Team, EBabelTelegraphStyle::Ally);
		}
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::GroundSlam, Feet, 0.6f, 0.8f);
	}

	// Undertow: a dash strike drags the crowd into the one it hit.
	if (Attack.bDashStrike && Build->HasAugment(EBabelAugmentEffect::Undertow))
	{
		bool bPulled = false;
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Other = *It;
			if (Other == this || Other == Primary || Other->IsDead() || Other->GetTeam() == Team)
			{
				continue;
			}
			const FVector ToCenter = Center - Other->GetActorLocation();
			const float D = ToCenter.Size2D();
			if (D > BabelOmens::UndertowRadius || D < 90.f || Other->GetBodyWeight() == EBabelBodyWeight::Colossal
				|| Other->HasStateTag(BabelTags::State_HyperArmor))
			{
				continue;
			}
			// Enough speed to arrive at arm's length, not on top of it.
			const float Speed = FMath::Min(BabelOmens::UndertowSpeed, (D - 80.f) * 4.f);
			Other->LaunchCharacter(ToCenter.GetSafeNormal2D() * Speed + FVector(0.f, 0.f, 120.f), true, true);
			bPulled = true;
		}
		if (bPulled)
		{
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::VortexPull, Center, 0.7f, 1.3f);
		}
	}

	// Overwhelm: every tenth landed swing is a body blow.
	if (Build->HasAugment(EBabelAugmentEffect::Overwhelm) && Overwhelm.Note() && !Primary->IsDead())
	{
		const int32 Damage = BabelOmens::OverwhelmDamage(GetMaxHealth(), Build->SumAugment(EBabelAugmentEffect::Overwhelm));
		const FVector From = GetActorLocation();
		Primary->ReceiveHit(this, BabelOmens::MakeOverwhelm(Damage), &From);
		StartHitStop(HitStopDuration * 2.5f);
		OnImpactKick(0.5f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, Center, 1.2f, 0.8f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::HitCrushing, Center, 1.3f, 0.7f);
	}
}

void ABabelCharacter::ApplyOmensOnReceive(ABabelCharacter* Attacker, const FBabelAttack& Attack, float HealthBefore, int32 Dealt, EBabelHitOutcome Outcome)
{
	if (!Attacker)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bConnected = Outcome != EBabelHitOutcome::Blocked && Outcome != EBabelHitOutcome::GuardBroken && Outcome != EBabelHitOutcome::Parried;

	// My grudge: what gets through is banked for my next blow.
	if (Build && UsesChampionBuild() && Dealt > 0 && bConnected && Build->HasAugment(EBabelAugmentEffect::Grudge))
	{
		Grudge.Take(static_cast<float>(Dealt), Build->SumAugment(EBabelAugmentEffect::Grudge), Now);
	}

	const UBabelBuildComponent* AB = Attacker->UsesChampionBuild() ? Attacker->Build.Get() : nullptr;
	if (!AB || Attack.bOmen || !bConnected)
	{
		return;
	}
	const bool bFinisher = Attack.bFormFinisher || Attacker->bSwingIsChainEnd;

	// Overkill: the spare damage of a killing blow goes looking for someone else.
	if (Outcome == EBabelHitOutcome::Killed && AB->HasAugment(EBabelAugmentEffect::Overkill))
	{
		const int32 Excess = BabelOmens::OverkillExcess(HealthBefore, Dealt);
		if (Excess > 0)
		{
			if (ABabelCharacter* Next = Attacker->NearestFoeTo(GetActorLocation(), BabelOmens::OverkillRange, this))
			{
				const FVector From = GetActorLocation();
				Next->ReceiveHit(Attacker, BabelOmens::MakeCarry(Excess, NSLOCTEXT("BabelOmens", "OverkillHit", "Overkill"), Attack.DamageType), &From);
			}
		}
		return;
	}
	if (Outcome == EBabelHitOutcome::Killed)
	{
		return;
	}

	// Laid Bare: heavies and finishers expose.
	if ((Attack.bIsHeavy || bFinisher) && AB->HasAugment(EBabelAugmentEffect::LaidBare))
	{
		if (!IsExposed())
		{
			Popup(TEXT("EXPOSED"), FString(), FLinearColor(1.f, 0.6f, 0.3f));
		}
		Expose(BabelOmens::ExposedSeconds, AB->SumAugment(EBabelAugmentEffect::LaidBare));
	}

	// Unnerve: dash strikes and finishers rattle it.
	if ((Attack.bDashStrike || bFinisher) && AB->HasAugment(EBabelAugmentEffect::Unnerve))
	{
		UnnervedUntil = Now + BabelOmens::UnnerveSeconds;
		UnnervePct = FMath::Max(UnnervePct, AB->SumAugment(EBabelAugmentEffect::Unnerve));
	}

	// Reckoning: heavies plant the seal, every other blow of the same hand feeds it.
	if (AB->HasAugment(EBabelAugmentEffect::Reckoning))
	{
		if (Attack.bIsHeavy || (Seal.IsSet() && SealOwner.Get() == Attacker))
		{
			if (!Seal.IsSet())
			{
				SealOwner = Attacker;
				SealPerStack = FMath::Max(1, FMath::RoundToInt(AB->SumAugment(EBabelAugmentEffect::Reckoning)));
			}
			Seal.Plant(Now);
		}
	}
}

void ABabelCharacter::TickOmens()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Seal.IsDue(Now))
	{
		return;
	}
	const int32 Damage = Seal.BurstDamage(SealPerStack, DamageRng.RandRange(1, BabelOmens::SealDieSides));
	const int32 Stacks = Seal.Stacks;
	Seal.Clear();
	ABabelCharacter* SealHand = SealOwner.Get();
	SealOwner.Reset();
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::Explosion, GetActorLocation(), FMath::Clamp(0.5f + Stacks * 0.12f, 0.5f, 1.2f), 1.2f);
	if (SealHand && !SealHand->IsDead())
	{
		const FVector Here = GetActorLocation();
		ReceiveHit(SealHand, BabelOmens::MakeSealBurst(Damage), &Here);
		SealHand->OnImpactKick(0.15f + Stacks * 0.04f);
	}
	else
	{
		ApplyDirectDamage(Damage, nullptr, FString::Printf(TEXT("%d reckoning"), Damage), FLinearColor(0.9f, 0.3f, 0.6f));
	}
}

void ABabelCharacter::FireRetort(const FBabelAttack& Parried)
{
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const float CosArc = FMath::Cos(FMath::DegreesToRadians(BabelOmens::RetortHalfAngle));
	const FBabelAttack Wave = BabelOmens::MakeRetort(LightCombo.Num() > 0 ? LightCombo[0] : HeavyAttack);
	const FVector Here = GetActorLocation();
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == this || Other->IsDead() || Other->GetTeam() == Team)
		{
			continue;
		}
		const FVector To = Other->GetActorLocation() - Here;
		if (To.Size2D() > BabelOmens::RetortRange + Other->GetCapsuleComponent()->GetScaledCapsuleRadius()
			|| FVector::DotProduct(To.GetSafeNormal2D(), Forward) < CosArc)
		{
			continue;
		}
		Other->ReceiveHit(this, Wave, &Here);
	}
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::GroundSlam, Here + Forward * 150.f, 0.9f, 1.2f);
	OnImpactKick(0.3f);
}
