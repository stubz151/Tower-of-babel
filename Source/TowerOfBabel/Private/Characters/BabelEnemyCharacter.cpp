#include "Characters/BabelEnemyCharacter.h"
#include "Engine/World.h"
#include "Core/BabelPerf.h"
#include "AI/BabelEnemyTactics.h"
#include "Audio/BabelAudioSubsystem.h"

#include "AIController.h"
#include "Animation/BabelProceduralAnimComponent.h"
#include "AbilitySystemComponent.h"
#include "Combat/BabelEnemyPose.h"
#include "Core/BabelFeel.h"
#include "Combat/BabelHitReact.h"
#include "Combat/BabelPhaseShift.h"
#include "Characters/BabelPlayerCharacter.h"
#include "Combat/BabelProjectile.h"
#include "Combat/BabelTelegraphRead.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/BabelTags.h"
#include "Data/BabelEnemyCatalog.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Game/BabelGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GAS/BabelAttributeSet.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "TowerOfBabel.h"
#include "UObject/ConstructorHelpers.h"
#include "Combat/BabelImpactFeedback.h"

namespace
{
	/** Ground slams: dust burst, floor crack, a flash that lights the ring. */
	void PlayEnemySlamImpact(const ACharacter* Enemy, float Strength)
	{
		FBabelImpactRequest Slam;
		Slam.Kind = EBabelImpactKind::Slam;
		Slam.DamageType = EBabelDamageType::Crushing;
		Slam.Location = Enemy->GetActorLocation();
		Slam.Floor = Enemy->GetActorLocation() - FVector(0.f, 0.f, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Slam.Strength = Strength;
		BabelImpact::Play(Enemy, Slam);
	}
}

ABabelEnemyCharacter::ABabelEnemyCharacter()
{
	Team = 1;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
	BodyRoot->SetupAttachment(RootComponent);
	// Feet: the procedural anim pivots the body about this point.
	BodyRoot->SetRelativeLocation(FVector(0.f, 0.f, -92.f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;
	ConeMesh = Cone.Object;
	ShapeMaterial = Mat.Object;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 330.f;
	Move->RotationRate = FRotator(0.f, 420.f, 0.f);

	Rng.GenerateNewSeed();
}

const FBabelEnemyDef* ABabelEnemyCharacter::GetDef() const
{
	return BabelEnemyCatalog::FindEnemy(EnemyId);
}

bool ABabelEnemyCharacter::IsElite() const
{
	const FBabelEnemyDef* Def = GetDef();
	return Def && Def->bElite;
}

bool ABabelEnemyCharacter::IsBoss() const
{
	const FBabelEnemyDef* Def = GetDef();
	return Def && Def->bBoss;
}

int32 ABabelEnemyCharacter::GetBossPhaseCount() const
{
	const FBabelEnemyDef* Def = GetDef();
	return Def && Def->bBoss ? Def->PhaseThresholds.Num() + 1 : 1;
}

const FBabelEnemyAttackDef* ABabelEnemyCharacter::GetCurrentAttack() const
{
	return Kit.IsValidIndex(CurrentAttackIndex) ? &Kit[CurrentAttackIndex] : nullptr;
}

FString ABabelEnemyCharacter::GetAffixText() const
{
	TArray<FString> Names;
	for (EBabelEliteAffix A : Affixes)
	{
		Names.Add(BabelEnemyCatalog::AffixName(A));
	}
	return FString::Join(Names, TEXT("  "));
}

FText ABabelEnemyCharacter::GetCurrentAttackName() const
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	return A && (State == EBabelEnemyState::Telegraph || State == EBabelEnemyState::Active) ? A->Name : FText::GetEmpty();
}

FText ABabelEnemyCharacter::GetFollowUpName() const
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	if (!A || StringDepth >= BabelEnemyIntent::MaxStringLength || !Kit.IsValidIndex(A->FollowUp) || Kit[A->FollowUp].MinPhase > BossPhase
		|| (State != EBabelEnemyState::Telegraph && State != EBabelEnemyState::Active))
	{
		return FText::GetEmpty();
	}
	return Kit[A->FollowUp].Name;
}

bool ABabelEnemyCharacter::IsPunishable() const
{
	// A breath between the parts of a string isn't an opening: the string's end is.
	return (State == EBabelEnemyState::Recover && !IsLinking()) || HasStateTag(BabelTags::State_Staggered);
}

// ---------------------------------------------------------------------------------------------------------------------
// Setup

void ABabelEnemyCharacter::InitNonChampion()
{
	const FBabelEnemyDef* Def = GetDef();
	if (!Def)
	{
		UE_LOG(LogBabel, Error, TEXT("Unknown enemy %s"), *EnemyId.ToString());
		return;
	}

	Stats = Def->Stats;
	ChampionName = Def->Name;
	Trait = BabelEnemyTraits::TraitOf(EnemyId);
	PhaseOffset = Rng.FRandRange(0.f, BabelEnemyTraits::PhaseCycle);
	Team = 1;
	BaseColor = Def->Color;
	SetActorScale3D(FVector(Def->Scale));
	GetCharacterMovement()->MaxWalkSpeed = Def->MoveSpeed * (HasAffix(EBabelEliteAffix::Hasted) ? 1.3f : 1.f);
	Role = BabelEncounter::RoleOf(*Def);
	// Floaters drift silently; totems slide on their base.
	bFootstepsFromAnimNotifies = Def->Body == EBabelEnemyBody::Floater;

	// The kit: the catalog's attacks, bent and extended by affixes.
	Kit = Def->Attacks;
	for (EBabelEliteAffix Affix : Affixes)
	{
		FBabelEnemyAttackDef Extra;
		if (BabelEnemyCatalog::AffixAttack(Affix, Extra))
		{
			Kit.Add(Extra);
		}
	}
	for (FBabelEnemyAttackDef& A : Kit)
	{
		if (HasAffix(EBabelEliteAffix::Molten) && !A.Hit.OnHitStatus.IsSet())
		{
			A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.6f);
		}
		if (HasAffix(EBabelEliteAffix::Frozen) && !A.Hit.OnHitStatus.IsSet())
		{
			A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 0.6f);
		}
		if (HasAffix(EBabelEliteAffix::Hasted))
		{
			A.Cooldown *= 0.7f; // more often, never faster to read
		}
	}

	// A "champion" (affixed regular) is tougher than its kin.
	const bool bChampion = !Def->bElite && Affixes.Num() > 0;
	const float AffixHealth = bChampion ? 1.6f : 1.f;
	const float MaxHp = FMath::RoundToFloat(Def->MaxHealth * HealthScale * AffixHealth);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxHealthAttribute(), MaxHp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetHealthAttribute(), MaxHp);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxStaminaAttribute(), 100.f);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetStaminaAttribute(), 100.f);
	const bool bShielded = HasAffix(EBabelEliteAffix::Shielded);
	const float MaxPoise = Def->MaxPoise * (bShielded ? 1.5f : 1.f);
	const float ShieldBonus = bShielded ? 40.f : 0.f;
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetMaxPoiseAttribute(), MaxPoise);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseAttribute(), MaxPoise);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetArmorAttribute(), Def->Armor + ShieldBonus);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetPoiseDefenseAttribute(), Def->PoiseDefense + ShieldBonus);
	AbilitySystem->SetNumericAttributeBase(UBabelAttributeSet::GetWardAttribute(), Def->Ward + ShieldBonus);

	// Stagger the first attacks so a fresh wave doesn't swing in unison.
	const float Now = GetWorld()->GetTimeSeconds();
	CooldownUntil.Init(0.f, Kit.Num());
	for (float& C : CooldownUntil)
	{
		C = Now + SpawnRiseTime + Rng.FRandRange(0.4f, 1.6f);
	}

	// Rise from the floor, untouchable until fully up.
	State = EBabelEnemyState::Spawning;
	StateTime = 0.f;
	AbilitySystem->AddLooseGameplayTag(BabelTags::State_Invulnerable);
	ProceduralAnim->bBob = Def->Body != EBabelEnemyBody::Floater && Def->Body != EBabelEnemyBody::Totem;
	ProceduralAnim->SetTarget(BodyRoot);
	ProceduralAnim->SetLift(-200.f);
}

void ABabelEnemyCharacter::ApplyDefaultMeshIfMissing()
{
	// No skeleton: build a readable silhouette from basic shapes.
	GetMesh()->SetVisibility(false);
	BuildBody();
}

UStaticMeshComponent* ABabelEnemyCharacter::AddPart(UStaticMesh* ShapeMesh, const FVector& Location, const FVector& Scale, const FRotator& Rotation, bool bEye)
{
	if (!ShapeMesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(ShapeMesh);
	Part->SetupAttachment(BodyRoot);
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->SetRelativeScale3D(Scale);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(true);
	Part->RegisterComponent();
	if (ShapeMaterial)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		Part->SetMaterial(0, MID);
		(bEye ? EyeMaterials : BodyMaterials).Add(MID);
	}
	BodyParts.Add(Part);
	return Part;
}

void ABabelEnemyCharacter::BuildBody()
{
	const FBabelEnemyDef* Def = GetDef();
	const EBabelEnemyBody Body = Def ? Def->Body : EBabelEnemyBody::Humanoid;

	// Basic shapes are 100 cm. Cylinder and cube pivots are centred, so Z is the part's middle.
	switch (Body)
	{
	case EBabelEnemyBody::Humanoid:
		AddPart(CylinderMesh, FVector(0.f, 0.f, 70.f), FVector(0.45f, 0.45f, 0.75f));          // legs + hips
		AddPart(CylinderMesh, FVector(0.f, 0.f, 130.f), FVector(0.6f, 0.6f, 0.55f));           // chest
		AddPart(SphereMesh, FVector(4.f, 0.f, 178.f), FVector(0.38f));                         // head
		AddPart(CubeMesh, FVector(28.f, 38.f, 118.f), FVector(0.55f, 0.12f, 0.12f), FRotator(-20.f, 0.f, 0.f)); // weapon arm
		AddPart(SphereMesh, FVector(20.f, 0.f, 182.f), FVector(0.1f), FRotator::ZeroRotator, true);          // eye: shows facing
		break;

	case EBabelEnemyBody::Brute:
		AddPart(CubeMesh, FVector(0.f, 0.f, 55.f), FVector(0.7f, 0.8f, 0.9f));
		AddPart(CubeMesh, FVector(5.f, 0.f, 135.f), FVector(0.9f, 1.2f, 0.8f));
		AddPart(SphereMesh, FVector(30.f, 0.f, 182.f), FVector(0.42f));
		AddPart(CylinderMesh, FVector(10.f, 72.f, 110.f), FVector(0.38f, 0.38f, 1.0f));
		AddPart(CylinderMesh, FVector(10.f, -72.f, 110.f), FVector(0.38f, 0.38f, 1.0f));
		AddPart(SphereMesh, FVector(50.f, 0.f, 186.f), FVector(0.12f), FRotator::ZeroRotator, true);
		break;

	case EBabelEnemyBody::Floater:
		AddPart(SphereMesh, FVector(0.f, 0.f, 150.f), FVector(0.75f));
		AddPart(CylinderMesh, FVector(0.f, 0.f, 210.f), FVector(1.0f, 1.0f, 0.04f));           // halo
		AddPart(ConeMesh, FVector(0.f, 0.f, 85.f), FVector(0.4f, 0.4f, 0.5f), FRotator(180.f, 0.f, 0.f)); // tail
		AddPart(SphereMesh, FVector(34.f, 0.f, 158.f), FVector(0.14f), FRotator::ZeroRotator, true);
		break;

	case EBabelEnemyBody::Beast:
		AddPart(CubeMesh, FVector(0.f, 0.f, 55.f), FVector(1.4f, 0.6f, 0.5f));
		AddPart(SphereMesh, FVector(80.f, 0.f, 75.f), FVector(0.45f));
		AddPart(CylinderMesh, FVector(-85.f, 0.f, 60.f), FVector(0.15f, 0.15f, 0.8f), FRotator(70.f, 0.f, 0.f)); // tail
		AddPart(SphereMesh, FVector(102.f, 0.f, 82.f), FVector(0.1f), FRotator::ZeroRotator, true);
		break;

	case EBabelEnemyBody::Totem:
		AddPart(CylinderMesh, FVector(0.f, 0.f, 120.f), FVector(0.75f, 0.75f, 2.4f));
		AddPart(ConeMesh, FVector(0.f, 0.f, 265.f), FVector(0.8f, 0.8f, 0.5f));
		AddPart(SphereMesh, FVector(36.f, 0.f, 200.f), FVector(0.16f), FRotator::ZeroRotator, true);
		AddPart(SphereMesh, FVector(36.f, 0.f, 150.f), FVector(0.12f), FRotator::ZeroRotator, true);
		break;
	}

	if (Def && Def->bElite)
	{
		// Crown of spikes: elites read from across the room.
		for (int32 i = 0; i < 5; ++i)
		{
			const float A = i * 72.f;
			const FVector Offset = FRotator(0.f, A, 0.f).Vector() * 22.f;
			AddPart(ConeMesh, FVector(Offset.X, Offset.Y, 215.f), FVector(0.12f, 0.12f, 0.3f));
		}
	}

	SetBodyColor(Def ? Def->Color : BaseColor);
}

void ABabelEnemyCharacter::SetBodyColor(const FLinearColor& Color, float EyeGlow)
{
	for (UMaterialInstanceDynamic* MID : BodyMaterials)
	{
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
	for (UMaterialInstanceDynamic* MID : EyeMaterials)
	{
		if (MID)
		{
			const FLinearColor Eye = State == EBabelEnemyState::Telegraph ? FLinearColor(1.f, 0.2f, 0.05f) : FLinearColor(1.f, 0.85f, 0.5f);
			MID->SetVectorParameterValue(TEXT("Color"), Eye * EyeGlow);
		}
	}
}

void ABabelEnemyCharacter::FlashHit(const FLinearColor& Color, float Duration)
{
	SetBodyColor(Color);
	bFlashing = true;
	GetWorldTimerManager().SetTimer(BodyFlashTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bFlashing = false;
		SetBodyColor(BaseColor);
	}), Duration, false);
}

FBabelRollContext ABabelEnemyCharacter::MakeAttackRollContext(const FBabelAttack& Attack)
{
	FBabelRollContext Ctx;
	Ctx.bHeavyAttack = Attack.bIsHeavy;
	Ctx.FlatBonus = DamageBonus;
	return Ctx;
}

// ---------------------------------------------------------------------------------------------------------------------
// Brain

bool ABabelEnemyCharacter::IsHeavyFooted() const
{
	const FBabelEnemyDef* Def = GetDef();
	return Def && (Def->Body == EBabelEnemyBody::Brute || Def->Body == EBabelEnemyBody::Totem || Def->Scale >= 1.25f);
}

float ABabelEnemyCharacter::GetFootstepScale() const
{
	const FBabelEnemyDef* Def = GetDef();
	return Def ? Def->Scale : 1.f;
}

ABabelCharacter* ABabelEnemyCharacter::FindTarget()
{
	ABabelCharacter* Target = GetLockTarget();
	if (!Target || Target->IsDead())
	{
		Target = FindNearestEnemy(6000.f);
		SetLockTarget(Target); // faces the target while free, strafes instead of turning its back
	}
	return Target;
}

void ABabelEnemyCharacter::Tick(float DeltaSeconds)
{
	SCOPE_CYCLE_COUNTER(STAT_BabelEnemyBrain);
	TRACE_CPUPROFILER_EVENT_SCOPE(STAT_BabelEnemyBrain);
	Super::Tick(DeltaSeconds);

	if (IsDead())
	{
		TickDeath(DeltaSeconds);
		return;
	}
	StateTime += DeltaSeconds;
	TickHitReaction(DeltaSeconds);
	TickTrait(DeltaSeconds);

	if (State == EBabelEnemyState::Spawning)
	{
		const float Alpha = FMath::Clamp(StateTime / SpawnRiseTime, 0.f, 1.f);
		ProceduralAnim->SetLift(-200.f * FMath::Square(1.f - Alpha));
		if (Alpha >= 1.f)
		{
			AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Invulnerable, 0);
			ProceduralAnim->Land(1.f);
			// It breaks the surface: a burst of grit and a flash, bigger for elites and bosses.
			PlayEnemySlamImpact(this, IsBoss() ? 2.2f : (IsElite() ? 1.3f : 0.7f));
			State = EBabelEnemyState::Reposition;
			NextDecisionTime = GetWorld()->GetTimeSeconds() + Rng.FRandRange(0.2f, 0.8f);
		}
		return;
	}

	// Bosses: crossing a health threshold starts the next phase, even mid-stagger.
	if (State == EBabelEnemyState::PhaseShift)
	{
		TickPhaseShift(DeltaSeconds);
		return;
	}
	if (const FBabelEnemyDef* BossDef = GetDef(); BossDef && BossDef->bBoss && GetMaxHealth() > 0.f)
	{
		const int32 Phase = BabelEnemyCatalog::BossPhaseFor(GetHealth() / GetMaxHealth(), BossDef->PhaseThresholds);
		if (Phase > BossPhase)
		{
			BeginPhaseShift(Phase);
			return;
		}
	}

	if (HasStateTag(BabelTags::State_Staggered))
	{
		return;
	}

	// Floaters hover.
	if (const FBabelEnemyDef* Def = GetDef())
	{
		if (Def->Body == EBabelEnemyBody::Floater && State != EBabelEnemyState::Active)
		{
			ProceduralAnim->SetLift(10.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.5f));
		}
	}

	ABabelCharacter* Target = FindTarget();
	UpdateAttackPose();

	switch (State)
	{
	case EBabelEnemyState::Reposition:
		if (Target)
		{
			TickReposition(DeltaSeconds, Target);
		}
		break;

	case EBabelEnemyState::BlinkOut:
		if (StateTime >= 0.35f)
		{
			Reappear(Target);
		}
		break;

	case EBabelEnemyState::Telegraph:
		TickTelegraph(DeltaSeconds, Target);
		break;

	case EBabelEnemyState::Active:
		TickActive(DeltaSeconds);
		break;

	case EBabelEnemyState::Recover:
		if (Target)
		{
			FaceTowards(Target->GetActorLocation(), DeltaSeconds, 120.f);
		}
		if (StateTime >= RecoverDuration && PendingFollowUp != INDEX_NONE)
		{
			const int32 Next = PendingFollowUp;
			PendingFollowUp = INDEX_NONE;
			if (Target && !Target->IsDead() && Kit.IsValidIndex(Next))
			{
				++StringDepth;
				NextTelegraphScale = BabelEnemyIntent::FollowUpTelegraphScale;
				StartAttack(Next, Target);
				break;
			}
			EnterRecover(0.3f); // the target's gone: end the turn properly (token and all)
			break;
		}
		if (StateTime >= RecoverDuration)
		{
			State = EBabelEnemyState::Reposition;
			StateTime = 0.f;
			NextDecisionTime = GetWorld()->GetTimeSeconds() + Rng.FRandRange(0.25f, 0.9f);
			SmoothedMove = FVector::ZeroVector;
			if (Target)
			{
				const float D = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation());
				if (BabelTactics::DisengagesAfterAttack(Role) && D < 350.f)
				{
					// Hit and run: a hop back out of reach.
					const FVector Back = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
					LaunchCharacter(Back * 650.f + FVector(0.f, 0.f, 180.f), true, true);
					UBabelAudioSubsystem::Play(this, EBabelSoundCue::DodgeStep, GetActorLocation(), 0.8f);
				}
				else if (D < 320.f && Rng.FRand() < BabelTactics::PressChance(Role, IsElite()))
				{
					// Press the attack: the next swing comes almost at once (still telegraphed).
					NextDecisionTime = GetWorld()->GetTimeSeconds() + 0.08f;
				}
			}
		}
		break;

	default:
		break;
	}
}

void ABabelEnemyCharacter::TickReposition(float DeltaSeconds, ABabelCharacter* Target)
{
	const FBabelEnemyDef* Def = GetDef();
	if (!Def)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Me = GetActorLocation();
	FVector To = Target->GetActorLocation() - Me;
	To.Z = 0.f;
	const float Dist = To.Size();
	const FVector Dir = Dist > 1.f ? To / Dist : GetActorForwardVector();
	const FVector Right(-Dir.Y, Dir.X, 0.f);

	if (Now >= NextStrafeFlip)
	{
		StrafeSign = Rng.FRand() < 0.5f ? -1.f : 1.f;
		NextStrafeFlip = Now + Rng.FRandRange(1.5f, 3.f);
	}

	if (Def->MoveSpeed > 0.f)
	{
		if (Now >= NextSlotRefresh)
		{
			RefreshSlot(Target);
			NextSlotRefresh = Now + 0.4f;
		}

		// Stand in our slot around the target: close in when it's our turn, hover at the edge of reach when not.
		const float Engage = BabelTactics::EngageDistance(Role, Def->PreferredRange, !bWaitingForTurn);
		const FVector TargetLoc = Target->GetActorLocation();
		const float SlotYaw = AnchorYaw + BabelTactics::SlotAngle(SlotIndex, SlotCount);
		const FVector SlotPoint = ClampToArena(TargetLoc + FRotator(0.f, SlotYaw, 0.f).Vector() * Engage);
		FVector ToSlot = SlotPoint - Me;
		ToSlot.Z = 0.f;
		const float SlotDist = ToSlot.Size();

		FVector Move = FVector::ZeroVector;
		if (SlotDist > 40.f)
		{
			// Ease in over the last 1.5 m so bodies settle instead of overshooting.
			Move += ToSlot / SlotDist * FMath::Clamp(SlotDist / 150.f, 0.25f, 1.f);
		}
		// Too close to the target (it walked into us): step back, unless we're about to swing.
		if (Dist < Engage * 0.6f && bWaitingForTurn)
		{
			Move -= Dir * 0.8f;
		}
		// Settled: a slow menacing drift sideways, so they're never statues.
		if (SlotDist < 120.f)
		{
			Move += Right * StrafeSign * 0.3f;
		}

		// Don't stack: push away from nearby allies.
		for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (*It == this || It->IsDead())
			{
				continue;
			}
			const FVector Away = Me - It->GetActorLocation();
			const float D = Away.Size2D();
			if (D < 220.f && D > 1.f)
			{
				Move += Away.GetSafeNormal2D() * (1.f - D / 220.f) * 1.2f;
			}
		}

		// Stay inside the arena.
		if (FMath::Abs(Me.X) > ArenaLimit || FMath::Abs(Me.Y) > ArenaLimit)
		{
			Move += (-Me).GetSafeNormal2D();
		}

		// Bodies have momentum: the intent turns at the role's pace, not instantly.
		SmoothedMove = FMath::VInterpTo(SmoothedMove, Move, DeltaSeconds, BabelTactics::SteeringResponsiveness(Role));
		if (SmoothedMove.SizeSquared() > 0.01f)
		{
			AddMovementInput(SmoothedMove.GetSafeNormal2D(), FMath::Min(1.f, SmoothedMove.Size()));
		}

		// Near the fight, face the target and strafe (lock-on movement); far away, run facing where we go.
		SetLockTarget(Dist < Engage * 1.8f ? Target : nullptr);
	}

	if (Now >= NextDecisionTime)
	{
		if (!TryStartAttack(Target))
		{
			NextDecisionTime = Now + Rng.FRandRange(0.2f, 0.5f);
		}
	}
}

void ABabelEnemyCharacter::RefreshSlot(const ABabelCharacter* Target)
{
	// Everyone in our ring (melee or shooters) around this target, sorted by their angle, so slots are handed
	// out in the order bodies already stand: nobody crosses the circle to get to theirs.
	const bool bShooter = Role == EBabelEnemyRole::Ranged || Role == EBabelEnemyRole::Summoner;
	const FVector Center = Target->GetActorLocation();
	FVector Sum = FVector::ZeroVector;
	TArray<TPair<float, const ABabelEnemyCharacter*>> Ring;
	for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const ABabelEnemyCharacter* E = *It;
		if (E->IsDead())
		{
			continue;
		}
		const bool bTheirShooter = E->GetRole() == EBabelEnemyRole::Ranged || E->GetRole() == EBabelEnemyRole::Summoner;
		if (bTheirShooter != bShooter)
		{
			continue;
		}
		const FVector Off = (E->GetActorLocation() - Center).GetSafeNormal2D();
		Sum += Off;
		Ring.Add(TPair<float, const ABabelEnemyCharacter*>(0.f, E));
	}
	// The anchor is where the group as a whole stands: slots fan out from there.
	AnchorYaw = Sum.IsNearlyZero() ? (GetActorLocation() - Center).Rotation().Yaw : Sum.Rotation().Yaw;
	for (TPair<float, const ABabelEnemyCharacter*>& Entry : Ring)
	{
		const float Yaw = (Entry.Value->GetActorLocation() - Center).Rotation().Yaw;
		Entry.Key = FRotator::NormalizeAxis(Yaw - AnchorYaw);
	}
	Ring.Sort([](const TPair<float, const ABabelEnemyCharacter*>& A, const TPair<float, const ABabelEnemyCharacter*>& B) { return A.Key < B.Key; });
	SlotCount = FMath::Max(1, Ring.Num());
	SlotIndex = 0;
	for (int32 i = 0; i < Ring.Num(); ++i)
	{
		if (Ring[i].Value == this)
		{
			SlotIndex = i;
			break;
		}
	}
}

bool ABabelEnemyCharacter::TryStartAttack(ABabelCharacter* Target)
{
	const FBabelEnemyDef* Def = GetDef();
	if (!Def || !Target || Target->IsDead() || bFuseLit)
	{
		return false;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());

	// The Tower reads the player: attacks that answer what they lean on come up more often.
	const FBabelHabits& TargetHabits = Target->GetHabits();
	const auto WeightOf = [this, &TargetHabits, Dist](int32 i)
	{
		const FBabelEnemyAttackDef& A = Kit[i];
		return BabelTactics::AttackWeight(A.Weight, i == LastAttackIndex, Dist, A.MinRange, A.MaxRange)
			* BabelEnemyIntent::HabitWeight(BabelEnemyIntent::AnswerOf(A), TargetHabits);
	};
	float TotalWeight = 0.f;
	TArray<int32, TInlineAllocator<4>> Options;
	for (int32 i = 0; i < Kit.Num(); ++i)
	{
		const FBabelEnemyAttackDef& A = Kit[i];
		if (A.MinPhase <= BossPhase && Now >= CooldownUntil[i] && Dist >= A.MinRange && Dist <= A.MaxRange)
		{
			Options.Add(i);
			TotalWeight += WeightOf(i);
		}
	}
	if (Options.Num() == 0)
	{
		return false;
	}

	// Take turns: the game mode hands out a few attack tokens. Elites always get one.
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (GM && !GM->RequestAttackToken(this, Def->bElite))
	{
		bWaitingForTurn = true;
		return false;
	}
	bWaitingForTurn = false;
	bHoldsToken = GM != nullptr;

	float Pick = Rng.FRandRange(0.f, TotalWeight);
	int32 Chosen = Options[0];
	for (int32 Index : Options)
	{
		Pick -= WeightOf(Index);
		if (Pick <= 0.f)
		{
			Chosen = Index;
			break;
		}
	}
	StringDepth = 1;
	NextTelegraphScale = 1.f;
	StartAttack(Chosen, Target);
	return true;
}

FVector ABabelEnemyCharacter::GetFeet() const
{
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
}

FVector ABabelEnemyCharacter::FeetOf(const ABabelCharacter* Other) const
{
	return Other->GetActorLocation() - FVector(0.f, 0.f, Other->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f);
}

FVector ABabelEnemyCharacter::ClampToArena(const FVector& Point) const
{
	return FVector(FMath::Clamp(Point.X, -ArenaLimit, ArenaLimit), FMath::Clamp(Point.Y, -ArenaLimit, ArenaLimit), Point.Z);
}

void ABabelEnemyCharacter::FaceTowards(const FVector& Point, float DeltaSeconds, float DegreesPerSecond)
{
	const FVector To = (Point - GetActorLocation()).GetSafeNormal2D();
	if (!To.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), To.Rotation(), DeltaSeconds, DegreesPerSecond));
	}
}

ABabelTelegraphActor* ABabelEnemyCharacter::SpawnTelegraph(const FVector& Feet, const FRotator& Facing, const FBabelShapeParams& Shape, float Duration,
	bool bAutoDetonate, EBabelTelegraphStyle Style, float Linger, bool bOwned)
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	if (!A)
	{
		return nullptr;
	}
	ABabelTelegraphActor* T = SpawnHazard(Feet, Facing.Yaw, Shape, Duration, A->Hit, Style, bAutoDetonate, Linger);
	if (T)
	{
		T->SetHyperArmorRim(A->bHyperArmor);
		// Aimed shapes start dim and lock bright when the enemy commits (TickTelegraph).
		if (bOwned && A->TrackFraction > 0.f && A->Move != EBabelEnemyMove::Barrage && A->Move != EBabelEnemyMove::Cross
			&& A->Move != EBabelEnemyMove::Summon)
		{
			T->SetTracking(true);
		}
		if (bOwned)
		{
			OwnedTelegraphs.Add(T);
		}
	}
	return T;
}

ABabelTelegraphActor* ABabelEnemyCharacter::SpawnHazard(const FVector& Feet, float Yaw, const FBabelShapeParams& Shape, float Duration,
	const FBabelAttack& Hit, EBabelTelegraphStyle Style, bool bAutoDetonate, float Linger)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), Feet, FRotator(0.f, Yaw, 0.f), Params);
	if (!T)
	{
		return nullptr;
	}
	// Attacking out of its own side's ground: the attack carries the field's element (the same rules as yours).
	FBabelAttack Infused = Hit;
	if (!Infused.OnHitStatus.IsSet())
	{
		if (const ABabelTelegraphActor* Field = BabelCombo::FindField(GetWorld(), GetActorLocation(), Team, /*bOwnTeam*/ true))
		{
			Infused.OnHitStatus = BabelCombo::EnemyInfusion(Field->GetComboField());
			if (Infused.OnHitStatus.IsSet() && GetWorld()->GetTimeSeconds() - LastComboTime > 1.f)
			{
				LastComboTime = GetWorld()->GetTimeSeconds();
				Popup(FString::Printf(TEXT("%s-FED"), *BabelCombo::FieldName(Field->GetComboField()).ToUpper()), TEXT("it fights from its ground"),
					BabelCombo::FieldColor(Field->GetComboField()));
			}
		}
	}
	T->Setup(Shape, Duration, Infused, this, Team, Style, bAutoDetonate, Linger);
	if (HasAffix(EBabelEliteAffix::Vampiric))
	{
		TWeakObjectPtr<ABabelEnemyCharacter> WeakThis(this);
		T->OnLanded.AddLambda([WeakThis](int32 NumHit)
		{
			ABabelEnemyCharacter* Self = WeakThis.Get();
			if (Self && NumHit > 0 && !Self->IsDead())
			{
				const float Amount = Self->GetMaxHealth() * Self->VampiricHealFraction * NumHit;
				Self->Heal(Amount);
				Self->Popup(FString::Printf(TEXT("+%.0f"), Amount), TEXT("vampiric"), FLinearColor(0.85f, 0.1f, 0.2f));
			}
		});
	}
	return T;
}

void ABabelEnemyCharacter::StartAttack(int32 Index, ABabelCharacter* Target)
{
	CurrentAttackIndex = Index;
	LastAttackIndex = Index;
	SetLockTarget(nullptr); // the attack owns facing now
	const FBabelEnemyAttackDef& A = Kit[Index];
	const float Now = GetWorld()->GetTimeSeconds();
	CooldownUntil[Index] = Now + A.Cooldown;

	// Foresight on the target stretches every telegraph aimed at them. A string's second part comes quicker.
	TelegraphDuration = FMath::Max(0.45f, A.Telegraph * NextTelegraphScale * Target->GetTelegraphTimeScale() * BabelFeel::EnemyWindupScale());
	NextTelegraphScale = 1.f;
	bCurrentAttackLanded = false;
	PendingFollowUp = INDEX_NONE;
	StateTime = 0.f;
	State = EBabelEnemyState::Telegraph;
	OwnedTelegraphs.Reset();
	AimOffsets.Reset();

	GetCharacterMovement()->StopMovementImmediately();
	bPoseActive = true;
	PoseMove = A.Move;
	bNowCuePlayed = false;
	bBreathPlayed = false;
	// Every wind-up has a voice; some moves add their own.
	PlayBodyCue(EBabelSoundCue::EnemyGrowl, A.bHyperArmor ? 1.2f : 0.9f);
	switch (A.Move)
	{
	case EBabelEnemyMove::Vortex: PlayBodyCue(EBabelSoundCue::VortexPull); break;
	case EBabelEnemyMove::Summon: PlayBodyCue(EBabelSoundCue::SummonChant); break;
	case EBabelEnemyMove::Blink: PlayBodyCue(EBabelSoundCue::BlinkOut); break;
	default: break;
	}
	AbilitySystem->AddLooseGameplayTag(BabelTags::State_Attacking);
	if (A.bHyperArmor)
	{
		AbilitySystem->AddLooseGameplayTag(BabelTags::State_HyperArmor);
	}

	const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SetActorRotation(ToTarget.Rotation());
	const FRotator Facing = GetActorRotation();
	const EBabelTelegraphStyle Style = EBabelTelegraphStyle::Danger;

	switch (A.Move)
	{
	case EBabelEnemyMove::Strike:
	case EBabelEnemyMove::Charge:
		SpawnTelegraph(GetFeet(), Facing, A.Shape, TelegraphDuration, false, Style, A.LingerSeconds, true);
		break;

	case EBabelEnemyMove::Nova:
		SpawnTelegraph(GetFeet(), Facing, A.Shape, TelegraphDuration, false, Style, A.LingerSeconds, true);
		break;

	case EBabelEnemyMove::Leap:
		SpawnTelegraph(ClampToArena(FeetOf(Target)), Facing, A.Shape, TelegraphDuration, false, Style, A.LingerSeconds, true);
		break;

	case EBabelEnemyMove::Barrage:
	{
		// Thrown at once, landing one after another: the first on you, the rest around you. Not cancelled by interrupts.
		const FVector Centre = FeetOf(Target);
		for (int32 i = 0; i < A.Count; ++i)
		{
			FVector Spot = Centre;
			if (i > 0 && A.Spread > 0.f)
			{
				const FVector2D Disk = FMath::RandPointInCircle(A.Spread);
				Spot += FVector(Disk.X, Disk.Y, 0.f);
				// Lead the target a little: punishes running in a straight line.
				Spot += Target->GetVelocity().GetSafeNormal2D() * 120.f * (i % 2);
			}
			SpawnTelegraph(ClampToArena(Spot), Facing, A.Shape, TelegraphDuration + i * A.Stagger, true, Style, A.LingerSeconds, false);
		}
		break;
	}

	case EBabelEnemyMove::Projectile:
	{
		// A thin aim line per projectile shows exactly where they'll fly.
		const int32 N = FMath::Max(1, A.Count);
		for (int32 i = 0; i < N; ++i)
		{
			const float Offset = N == 1 ? 0.f : FMath::Lerp(-A.Spread * 0.5f, A.Spread * 0.5f, float(i) / (N - 1));
			AimOffsets.Add(Offset);
			SpawnTelegraph(GetFeet(), Facing + FRotator(0.f, Offset, 0.f), A.Shape, TelegraphDuration, false, EBabelTelegraphStyle::Aim, 0.f, true);
		}
		break;
	}

	case EBabelEnemyMove::Blink:
		// Vanish first; the cone appears behind the target.
		State = EBabelEnemyState::BlinkOut;
		AbilitySystem->AddLooseGameplayTag(BabelTags::State_Invulnerable);
		BodyRoot->SetVisibility(false, true);
		break;

	case EBabelEnemyMove::Cross:
	{
		// Spokes, evenly spaced, fixed from the first frame: read the gaps and stand in one.
		const int32 N = FMath::Max(1, A.Count);
		for (int32 i = 0; i < N; ++i)
		{
			const float Angle = A.Spread + 360.f * i / N;
			AimOffsets.Add(Angle);
			SpawnTelegraph(GetFeet(), Facing + FRotator(0.f, Angle, 0.f), A.Shape, TelegraphDuration, false, Style, A.LingerSeconds, true);
		}
		break;
	}

	case EBabelEnemyMove::Vortex:
		SpawnTelegraph(GetFeet(), Facing, A.Shape, TelegraphDuration, false, A.Hit.bUnblockable ? EBabelTelegraphStyle::Unblockable : Style, A.LingerSeconds, true);
		break;

	case EBabelEnemyMove::Summon:
	{
		// Violet circles where they'll rise, around the caller, inside the arena.
		SummonSpots.Reset();
		const int32 N = FMath::Max(1, A.Count);
		for (int32 i = 0; i < N; ++i)
		{
			const float Angle = 360.f * i / N + Rng.FRandRange(-20.f, 20.f);
			const FVector Spot = ClampToArena(GetFeet() + FRotator(0.f, Facing.Yaw + 90.f + Angle, 0.f).Vector() * 220.f);
			SummonSpots.Add(Spot);
			SpawnHazard(Spot, 0.f, A.Shape, TelegraphDuration, FBabelAttack(), EBabelTelegraphStyle::Spawn, true, 0.f);
		}
		break;
	}
	}

	SetBodyColor(BaseColor);
}

void ABabelEnemyCharacter::Reappear(ABabelCharacter* Target)
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Invulnerable, 0);
	BodyRoot->SetVisibility(true, true);
	PlayBodyCue(EBabelSoundCue::BlinkIn);
	if (!A || !Target)
	{
		EnterRecover(0.5f);
		return;
	}

	// Behind the target, inside the arena.
	FVector Behind = Target->GetActorLocation() - Target->GetActorForwardVector() * 190.f;
	Behind = ClampToArena(Behind);
	Behind.Z = GetActorLocation().Z;
	TeleportTo(Behind, (Target->GetActorLocation() - Behind).GetSafeNormal2D().Rotation(), false, true);
	ProceduralAnim->Land(0.8f);

	State = EBabelEnemyState::Telegraph;
	StateTime = 0.f;
	SpawnTelegraph(GetFeet(), GetActorRotation(), A->Shape, TelegraphDuration, false, EBabelTelegraphStyle::Danger, 0.f, true);
}

void ABabelEnemyCharacter::UpdateTrackedTelegraphs()
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	if (!A)
	{
		return;
	}
	const FRotator Facing = GetActorRotation();
	for (int32 i = 0; i < OwnedTelegraphs.Num(); ++i)
	{
		ABabelTelegraphActor* T = OwnedTelegraphs[i].Get();
		if (!T || A->Move == EBabelEnemyMove::Leap)
		{
			continue;
		}
		const float Offset = AimOffsets.IsValidIndex(i) ? AimOffsets[i] : 0.f;
		T->SetActorLocationAndRotation(GetFeet(), FRotator(0.f, Facing.Yaw + Offset, 0.f));
	}
}

void ABabelEnemyCharacter::TickTelegraph(float DeltaSeconds, ABabelCharacter* Target)
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	if (!A)
	{
		EnterRecover(0.5f);
		return;
	}

	const float Alpha = FMath::Clamp(StateTime / TelegraphDuration, 0.f, 1.f);
	ProceduralAnim->SetAnticipation(Alpha);

	// Track the target early in the wind-up, then commit: that's what makes a late dodge work. The commit always
	// comes at least BabelTelegraphRead::MinCommitWindow before the hit, and the outline flashes bright when it does.
	const float Track = BabelTelegraphRead::EffectiveTrackFraction(A->TrackFraction, TelegraphDuration);
	if (Alpha >= Track)
	{
		for (TWeakObjectPtr<ABabelTelegraphActor>& Owned : OwnedTelegraphs)
		{
			if (Owned.IsValid() && !Owned->IsLocked())
			{
				Owned->MarkLocked();
				ProceduralAnim->Flinch(GetActorForwardVector(), 0.4f); // the body sets its feet
			}
		}
	}
	if (Target && Alpha < Track)
	{
		if (A->Move == EBabelEnemyMove::Leap)
		{
			if (OwnedTelegraphs.Num() && OwnedTelegraphs[0].IsValid())
			{
				ABabelTelegraphActor* T = OwnedTelegraphs[0].Get();
				const FVector Goal = ClampToArena(FeetOf(Target));
				T->SetActorLocation(FMath::VInterpTo(T->GetActorLocation(), Goal, DeltaSeconds, 6.f));
			}
			FaceTowards(Target->GetActorLocation(), DeltaSeconds, 360.f);
		}
		else if (A->Move != EBabelEnemyMove::Barrage && A->Move != EBabelEnemyMove::Cross && A->Move != EBabelEnemyMove::Summon)
		{
			FaceTowards(Target->GetActorLocation(), DeltaSeconds, A->Move == EBabelEnemyMove::Charge ? 200.f : 300.f);
		}
	}
	UpdateTrackedTelegraphs();
	if (A->Move == EBabelEnemyMove::Vortex && Target)
	{
		TickVortexPull(DeltaSeconds, Target, *A);
	}

	// The last 20% flashes: Hades' "it's coming now" cue, on top of the ground fill.
	if (!bFlashing)
	{
		if (Alpha > 0.8f)
		{
			if (!bNowCuePlayed)
			{
				bNowCuePlayed = true;
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::TelegraphNow, GetActorLocation(), 1.f);
			}
			const float Pulse = 0.5f + 0.5f * FMath::Sin(StateTime * 40.f);
			SetBodyColor(FMath::Lerp(BaseColor, FLinearColor(1.f, 0.95f, 0.85f) * 2.f, Pulse), 10.f);
		}
		else
		{
			SetBodyColor(BaseColor, 6.f + Alpha * 6.f);
		}
	}

	if (StateTime >= TelegraphDuration)
	{
		Execute(Target);
	}
}

void ABabelEnemyCharacter::Execute(ABabelCharacter* Target)
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	ProceduralAnim->SetAnticipation(0.f);
	SetBodyColor(BaseColor);
	if (!A)
	{
		EnterRecover(0.5f);
		return;
	}

	const FVector Forward = GetActorForwardVector();
	switch (A->Move)
	{
	case EBabelEnemyMove::Summon:
		if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			for (const FVector& Spot : SummonSpots)
			{
				GM->SummonEnemy(A->SummonId, Spot, 0.f);
			}
		}
		SummonSpots.Reset();
		ProceduralAnim->Strike(FVector::UpVector, 0.8f);
		EnterRecover(A->Recovery, true);
		break;

	case EBabelEnemyMove::Strike:
	case EBabelEnemyMove::Nova:
	case EBabelEnemyMove::Blink:
	case EBabelEnemyMove::Cross:
	case EBabelEnemyMove::Vortex:
		for (TWeakObjectPtr<ABabelTelegraphActor>& T : OwnedTelegraphs)
		{
			if (T.IsValid())
			{
				T->Detonate();
				// Echoing: the same shape lands again a beat later, right where it was.
				if (Trait == EBabelEnemyTrait::Echoing && A->Move != EBabelEnemyMove::Vortex && A->Move != EBabelEnemyMove::Blink)
				{
					SpawnHazard(T->GetActorLocation(), T->GetActorRotation().Yaw, A->Shape, BabelEnemyTraits::EchoDelay,
						BabelEnemyTraits::MakeEcho(A->Hit), EBabelTelegraphStyle::Danger, true, 0.f);
				}
			}
		}
		OwnedTelegraphs.Reset();
		ProceduralAnim->Strike(Forward, (A->Move == EBabelEnemyMove::Nova || A->Move == EBabelEnemyMove::Vortex) ? 0.4f : 1.3f);
		if (A->Move != EBabelEnemyMove::Strike && A->Move != EBabelEnemyMove::Blink)
		{
			ProceduralAnim->Land(1.2f);
			PlayBodyCue(EBabelSoundCue::GroundSlam, FMath::Clamp(A->Shape.Radius / 500.f, 0.6f, 1.3f));
			PlayEnemySlamImpact(this, FMath::Clamp(A->Shape.Radius / 300.f, 0.8f, 2.2f));
		}
		else
		{
			PlayBodyCue(A->Hit.PoiseDamage >= 35.f ? EBabelSoundCue::SwingHeavy : EBabelSoundCue::SwingLight);
		}
		EnterRecover(A->Recovery, true);
		break;

	case EBabelEnemyMove::Charge:
		// The lane goes away and the enemy becomes the hitbox.
		for (TWeakObjectPtr<ABabelTelegraphActor>& T : OwnedTelegraphs)
		{
			if (T.IsValid())
			{
				T->Cancel();
			}
		}
		OwnedTelegraphs.Reset();
		ActiveDirection = Forward;
		ActiveDistanceLeft = A->Shape.Length;
		ChargeHits.Reset();
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		ProceduralAnim->Strike(Forward, 1.5f);
		PlayBodyCue(EBabelSoundCue::ChargeRumble);
		State = EBabelEnemyState::Active;
		StateTime = 0.f;
		break;

	case EBabelEnemyMove::Leap:
		LeapStart = GetActorLocation();
		LeapEnd = OwnedTelegraphs.Num() && OwnedTelegraphs[0].IsValid()
			? OwnedTelegraphs[0]->GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight())
			: LeapStart;
		LeapDuration = 0.5f / FMath::Max(0.2f, A->Speed);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		ProceduralAnim->Strike(FVector::UpVector + Forward, 0.8f);
		PlayBodyCue(EBabelSoundCue::LeapWhoosh);
		State = EBabelEnemyState::Active;
		StateTime = 0.f;
		break;

	case EBabelEnemyMove::Projectile:
		for (TWeakObjectPtr<ABabelTelegraphActor>& T : OwnedTelegraphs)
		{
			if (T.IsValid())
			{
				T->Cancel();
			}
		}
		OwnedTelegraphs.Reset();
		FireProjectiles(Target);
		ProceduralAnim->Strike(-Forward, 0.5f); // recoil
		EnterRecover(A->Recovery, true);
		break;

	case EBabelEnemyMove::Barrage:
		ProceduralAnim->Strike(Forward, 0.6f);
		EnterRecover(A->Recovery, true);
		break;
	}
}

void ABabelEnemyCharacter::FireProjectiles(ABabelCharacter* Target)
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	if (!A)
	{
		return;
	}
	const FVector Muzzle = GetActorLocation() + GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 30.f);
	const int32 N = FMath::Max(1, A->Count);
	for (int32 i = 0; i < N; ++i)
	{
		const float Offset = AimOffsets.IsValidIndex(i) ? AimOffsets[i] : 0.f;
		const FVector Dir = (GetActorRotation() + FRotator(0.f, Offset, 0.f)).Vector();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = this;
		if (ABabelProjectile* P = GetWorld()->SpawnActor<ABabelProjectile>(ABabelProjectile::StaticClass(), Muzzle, Dir.Rotation(), Params))
		{
			P->Launch(A->Hit, this, Team, Dir, A->Speed, A->HomingRate, Target, A->ProjectileRadius);
		}
	}
}

void ABabelEnemyCharacter::TickActive(float DeltaSeconds)
{
	const FBabelEnemyAttackDef* A = GetCurrentAttack();
	if (!A)
	{
		EnterRecover(0.5f);
		return;
	}

	if (A->Move == EBabelEnemyMove::Charge)
	{
		const float Step = FMath::Min(ActiveDistanceLeft, A->Speed * DeltaSeconds);
		FHitResult Blocked;
		AddActorWorldOffset(ActiveDirection * Step, true, &Blocked);
		ActiveDistanceLeft -= Step;

		// Everyone of the other team near the body gets hit once per charge.
		const float HitRadius = A->Shape.Width * 0.5f;
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Victim = *It;
			if (Victim->IsDead() || Victim->GetTeam() == Team || ChargeHits.Contains(Victim))
			{
				continue;
			}
			const float Reach = HitRadius + Victim->GetCapsuleComponent()->GetScaledCapsuleRadius();
			if (FVector::DistSquared2D(Victim->GetActorLocation(), GetActorLocation()) <= FMath::Square(Reach))
			{
				ChargeHits.Add(Victim);
				const FVector Source = GetActorLocation();
				Victim->ReceiveHit(this, A->Hit, &Source);
			}
		}

		if (Blocked.bBlockingHit)
		{
			// Into a wall or pillar: stunned. Bait chargers into the architecture.
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			ProceduralAnim->Flinch(-ActiveDirection, 2.5f);
			Popup(TEXT("STUNNED"), TEXT("hit the wall"), FLinearColor(1.f, 0.85f, 0.3f));
			EnterRecover(0.f);
			BeginStagger(WallStunDuration);
			return;
		}
		if (ActiveDistanceLeft <= 1.f)
		{
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			ProceduralAnim->Land(1.f);
			EnterRecover(A->Recovery, true);
		}
		return;
	}

	if (A->Move == EBabelEnemyMove::Leap)
	{
		const float T = FMath::Clamp(StateTime / LeapDuration, 0.f, 1.f);
		FVector Pos = FMath::Lerp(LeapStart, LeapEnd, T);
		Pos.Z += 4.f * LeapHeight * T * (1.f - T);
		SetActorLocation(Pos);
		if (T >= 1.f)
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			for (TWeakObjectPtr<ABabelTelegraphActor>& Tel : OwnedTelegraphs)
			{
				if (Tel.IsValid())
				{
					Tel->Detonate();
				}
			}
			OwnedTelegraphs.Reset();
			ProceduralAnim->Land(2.f);
			PlayBodyCue(EBabelSoundCue::GroundSlam, 1.2f);
			PlayEnemySlamImpact(this, 1.6f);
			EnterRecover(A->Recovery, true);
		}
	}
}

void ABabelEnemyCharacter::EnterRecover(float Duration, bool bAllowFollowUp)
{
	// A string: the first part flows into a second, with a breath between. Its end is the punish window.
	PendingFollowUp = INDEX_NONE;
	if (bAllowFollowUp && StringDepth < BabelEnemyIntent::MaxStringLength && !HasStateTag(BabelTags::State_Staggered))
	{
		const FBabelEnemyAttackDef* A = GetCurrentAttack();
		ABabelCharacter* Target = FindTarget();
		if (A && Target && !Target->IsDead() && Kit.IsValidIndex(A->FollowUp) && Kit[A->FollowUp].MinPhase <= BossPhase)
		{
			const float Dist = FVector::Dist2D(Target->GetActorLocation(), GetActorLocation());
			if (BabelEnemyIntent::ShouldFollowUp(static_cast<EBabelFollowUpWhen>(A->FollowUpWhen), bCurrentAttackLanded, Dist, Kit[A->FollowUp].MaxRange))
			{
				PendingFollowUp = A->FollowUp;
				Duration = BabelEnemyIntent::LinkPause;
			}
		}
	}

	State = EBabelEnemyState::Recover;
	StateTime = 0.f;
	RecoverDuration = Duration * (HasAffix(EBabelEliteAffix::Hasted) ? 0.75f : 1.f);
	AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Attacking, 0);
	AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_HyperArmor, 0);
	ProceduralAnim->SetAnticipation(0.f);
	if (!bFlashing)
	{
		SetBodyColor(BaseColor);
	}

	// Release the token now: the next enemy can start winding up during this one's punish window.
	// Mid-string the turn isn't over: keep it.
	if (bHoldsToken && PendingFollowUp == INDEX_NONE)
	{
		if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
		{
			GM->ReleaseAttackToken(this);
		}
		bHoldsToken = false;
	}
}

void ABabelEnemyCharacter::CancelAttack()
{
	for (TWeakObjectPtr<ABabelTelegraphActor>& T : OwnedTelegraphs)
	{
		if (T.IsValid())
		{
			T->Cancel();
		}
	}
	OwnedTelegraphs.Reset();
	AimOffsets.Reset();
	PendingFollowUp = INDEX_NONE; // an interrupted string ends here
	SummonSpots.Reset(); // an interrupted call brings no one
	bPoseActive = false; // an interrupted attack drops its pose: the stagger owns the body now
	ProceduralAnim->SetCastPose(0.f, 0.f, 0.f, 0.f);

	BodyRoot->SetVisibility(true, true);
	AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Invulnerable, 0);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	if (GetCharacterMovement()->MovementMode == MOVE_Flying)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	ProceduralAnim->SetLift(0.f);
}

void ABabelEnemyCharacter::OnStaggerBegin(float Duration)
{
	const bool bWasWindingUp = State == EBabelEnemyState::Telegraph || State == EBabelEnemyState::Active || State == EBabelEnemyState::BlinkOut;
	CancelAttack();
	EnterRecover(Duration + 0.25f);
	if (bWasWindingUp)
	{
		// Interrupting is a build path: poise damage stops attacks before they land.
		Popup(TEXT("INTERRUPTED"), FString(), FLinearColor(1.f, 0.9f, 0.4f));
	}
	if (Trait == EBabelEnemyTrait::Armored && !bArmorCracked)
	{
		// Break it once and it stays broken: the reward for a poise build.
		bArmorCracked = true;
		Popup(TEXT("ARMOR CRACKED"), FString(), FLinearColor(1.f, 0.6f, 0.2f));
		PlayBodyCue(EBabelSoundCue::GuardBreak, 1.1f);
	}
}

void ABabelEnemyCharacter::OnDeathBegin(ABabelCharacter* Killer)
{
	CancelAttack();
	EnterRecover(0.f);
	State = EBabelEnemyState::Dead;
	Reaction = EBabelHitReaction::None;

	// Every kill looks like the blow that caused it (see BabelHitReact). A kill without a blow (a burn tick,
	// a hazard) uses the killer's direction and the statuses that were on the body.
	FBabelKillContext Kill = GetLastKill();
	Kill.Weight = GetBodyWeight();
	if (Kill.Direction.IsNearlyZero())
	{
		Kill.Direction = Killer ? (GetActorLocation() - Killer->GetActorLocation()).GetSafeNormal2D() : -GetActorForwardVector();
	}
	DeathStyle = BabelHitReact::ChooseDeath(Kill);
	DeathDirection = Kill.Direction.GetSafeNormal2D();
	if (DeathDirection.IsNearlyZero())
	{
		DeathDirection = -GetActorForwardVector();
	}
	DeathTime = 0.f;
	DeathTravelDone = 0.f;
	DeathSpinDone = 0.f;
	DeathStartScale = GetActorScale3D();
	bDeathToppled = false;
	bDeathCuePlayed = false;
	SetBodyColor(BaseColor * 0.35f, 0.f);
	TriggerDeathAffixes();
	TriggerDeathTrait();
	if (bTraitArmor)
	{
		bTraitArmor = false;
		AbilitySystem->RemoveLooseGameplayTag(BabelTags::State_HyperArmor);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Signature traits

FString ABabelEnemyCharacter::GetTraitLabel() const
{
	if (Trait == EBabelEnemyTrait::None)
	{
		return FString();
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	switch (Trait)
	{
	case EBabelEnemyTrait::Incorporeal: if (bWasPhased) { return TEXT("PHASED"); } break;
	case EBabelEnemyTrait::WispShield: if (bShieldUp) { return TEXT("SHIELDED"); } break;
	case EBabelEnemyTrait::StoneShell: if (Now < HardenUntil) { return TEXT("HARDENED"); } break;
	case EBabelEnemyTrait::Armored: if (bArmorCracked) { return TEXT("CRACKED"); } break;
	case EBabelEnemyTrait::Enrage: if (bEnraged) { return TEXT("ENRAGED"); } break;
	case EBabelEnemyTrait::Retaliate: if (bTraitArmor) { return TEXT("RETALIATING"); } break;
	case EBabelEnemyTrait::Fuse: if (bFuseLit) { return FString::Printf(TEXT("FUSE %.1fs: get away"), FMath::Max(0.f, FuseBurstAt - Now)); } break;
	default: break;
	}
	const FBabelEnemyTraitDef& D = BabelEnemyTraits::Def(Trait);
	return FString::Printf(TEXT("%s: %s"), *D.Name.ToString().ToUpper(), *D.Hint.ToString());
}

int32 ABabelEnemyCharacter::CountEnemiesNear(float Radius, FName OnlyId) const
{
	int32 N = 0;
	const FVector Here = GetActorLocation();
	for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const ABabelEnemyCharacter* Other = *It;
		if (Other == this || Other->IsDead() || (!OnlyId.IsNone() && Other->EnemyId != OnlyId))
		{
			continue;
		}
		N += FVector::DistSquared2D(Other->GetActorLocation(), Here) <= FMath::Square(Radius) ? 1 : 0;
	}
	return N;
}

void ABabelEnemyCharacter::GrantTraitArmor(float Seconds)
{
	if (!bTraitArmor)
	{
		bTraitArmor = true;
		AbilitySystem->AddLooseGameplayTag(BabelTags::State_HyperArmor);
	}
	TraitArmorUntil = FMath::Max(TraitArmorUntil, GetWorld()->GetTimeSeconds() + Seconds);
}

float ABabelEnemyCharacter::ScaleIncomingDamage(ABabelCharacter* Attacker, const FBabelAttack& Attack, EBabelDamageType Type, bool bFrontal)
{
	using namespace BabelEnemyTraits;
	const float Now = GetWorld()->GetTimeSeconds();
	FBabelTraitContext C;
	C.DamageType = Type;
	C.bFrontal = bFrontal;
	C.AttackerDistance = Attacker ? FVector::Dist2D(Attacker->GetActorLocation(), GetActorLocation()) : 1000.f;
	C.PackmatesNear = Trait == EBabelEnemyTrait::Packbound ? CountEnemiesNear(PackRadius, EnemyId) : 0;
	C.WardensNear = CountEnemiesNear(HaloRadius, TEXT("HaloWarden"));
	C.bArmorCracked = bArmorCracked;
	C.bPhased = Trait == EBabelEnemyTrait::Incorporeal && IsPhased(TraitClock, PhaseOffset);
	C.bShieldUp = Trait == EBabelEnemyTrait::WispShield && bShieldUp;
	C.bRolling = State == EBabelEnemyState::Active;
	C.bRecovering = State == EBabelEnemyState::Recover;
	C.bHardened = Now < HardenUntil;
	const float Scale = DamageTakenScale(Trait, C);
	LastHurtTime = Now;

	switch (Trait)
	{
	case EBabelEnemyTrait::WispShield:
		if (C.bShieldUp)
		{
			bShieldUp = false;
			ShieldTimer = 0.f;
			Popup(TEXT("ABSORBED"), FString(), FLinearColor(0.6f, 0.95f, 1.f));
			PlayBodyCue(EBabelSoundCue::Block, 0.9f);
		}
		break;

	case EBabelEnemyTrait::Retaliate:
	{
		RecentHitTimes.RemoveAll([Now](float T) { return Now - T > RetaliateWindow; });
		RecentHitTimes.Add(Now);
		if (RecentHitTimes.Num() >= RetaliateHits && !bTraitArmor)
		{
			// It answers: armored, and every attack ready. Three hits, then step out.
			RecentHitTimes.Reset();
			GrantTraitArmor(RetaliateArmor);
			for (float& Ready : CooldownUntil)
			{
				Ready = 0.f;
			}
			Popup(TEXT("RETALIATES"), FString(), FLinearColor(1.f, 0.85f, 0.3f));
			PlayBodyCue(EBabelSoundCue::EnemyGrowl, 1.1f);
		}
		break;
	}

	case EBabelEnemyTrait::Skittish:
		if (Attacker && Now >= SkittishReadyAt && (State == EBabelEnemyState::Reposition || State == EBabelEnemyState::Recover))
		{
			HopDirection = (GetActorLocation() - Attacker->GetActorLocation()).GetSafeNormal2D();
			HopRemaining = SkittishHop;
			SkittishReadyAt = Now + SkittishCooldown;
			PlayBodyCue(EBabelSoundCue::DodgeStep, 0.8f);
		}
		break;

	default:
		break;
	}
	return Scale;
}

void ABabelEnemyCharacter::OnLandedHit(ABabelCharacter* Victim, int32 Damage, EBabelHitOutcome Outcome)
{
	if (Outcome != EBabelHitOutcome::Parried)
	{
		bCurrentAttackLanded = true; // strings that press an advantage key off this
	}
	if (Trait == EBabelEnemyTrait::Brander && Victim && Damage > 0 && Outcome != EBabelHitOutcome::Parried && !Victim->IsDead())
	{
		if (!Victim->IsExposed())
		{
			Victim->ShowPopup(TEXT("BRANDED"), TEXT("+25% damage taken"), FLinearColor(1.f, 0.4f, 0.15f));
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::EmberIgnite, Victim->GetActorLocation(), 0.8f);
		}
		Victim->Expose(BabelEnemyTraits::BrandSeconds, BabelEnemyTraits::BrandPct);
	}
	if (Trait == EBabelEnemyTrait::Bloodlust && Damage > 0 && !IsDead())
	{
		Heal(GetMaxHealth() * BabelEnemyTraits::BloodlustHeal);
		FlashHit(FLinearColor(1.f, 0.1f, 0.1f) * 3.f, 0.15f);
	}
}

void ABabelEnemyCharacter::TickTrait(float DeltaSeconds)
{
	using namespace BabelEnemyTraits;
	const float Now = GetWorld()->GetTimeSeconds();
	// Trait armor can be granted from outside (a Penitent's death), so it wears off whatever this body's trait.
	if (bTraitArmor && Now >= TraitArmorUntil)
	{
		bTraitArmor = false;
		AbilitySystem->RemoveLooseGameplayTag(BabelTags::State_HyperArmor);
	}
	if (Trait == EBabelEnemyTrait::None || State == EBabelEnemyState::Spawning)
	{
		return;
	}
	TraitClock += DeltaSeconds;
	const float HealthFraction = GetHealth() / FMath::Max(1.f, GetMaxHealth());

	switch (Trait)
	{
	case EBabelEnemyTrait::Incorporeal:
	{
		// The body tells you its beat: pale and see-through when phased, solid colour when it can be hurt.
		const bool bPhased = IsPhased(TraitClock, PhaseOffset);
		if (bPhased != bWasPhased)
		{
			bWasPhased = bPhased;
			SetBodyColor(bPhased ? BaseColor * 0.3f + FLinearColor(0.25f, 0.4f, 0.6f) : BaseColor, bPhased ? 2.f : 6.f);
			PlayBodyCue(bPhased ? EBabelSoundCue::BlinkOut : EBabelSoundCue::BlinkIn, 0.5f);
		}
		break;
	}

	case EBabelEnemyTrait::WispShield:
		if (!bShieldUp)
		{
			ShieldTimer += DeltaSeconds;
			if (ShieldTimer >= ShieldRecharge)
			{
				bShieldUp = true;
				PlayBodyCue(EBabelSoundCue::BuffCast, 0.6f);
			}
		}
		break;

	case EBabelEnemyTrait::DeepRoots:
		if (Now - LastHurtTime >= RootsDelay && HealthFraction < 1.f)
		{
			Heal(GetMaxHealth() * RootsRegenPerSecond * DeltaSeconds);
		}
		break;

	case EBabelEnemyTrait::Censer:
		CenserPulse += DeltaSeconds;
		if (CenserPulse >= 0.5f)
		{
			CenserPulse = 0.f;
			const FVector Here = GetActorLocation();
			for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
			{
				ABabelEnemyCharacter* Other = *It;
				if (Other != this && !Other->IsDead() && Other->GetHealth() < Other->GetMaxHealth()
					&& FVector::DistSquared2D(Other->GetActorLocation(), Here) <= FMath::Square(CenserRadius))
				{
					Other->Heal(CenserHealPerSecond * 0.5f);
				}
			}
		}
		break;

	case EBabelEnemyTrait::Enrage:
		if (!bEnraged && HealthFraction < EnrageAt)
		{
			bEnraged = true;
			GetCharacterMovement()->MaxWalkSpeed *= EnrageSpeed;
			BaseColor = BaseColor * 0.6f + FLinearColor(0.9f, 0.15f, 0.05f);
			SetBodyColor(BaseColor, 10.f);
			Popup(TEXT("ENRAGED"), FString(), FLinearColor(1.f, 0.3f, 0.15f));
			PlayBodyCue(EBabelSoundCue::EnemyGrowl, 1.2f);
		}
		break;

	case EBabelEnemyTrait::BlinkAway:
	{
		ABabelCharacter* Target = GetLockTarget();
		const bool bClose = Target && !Target->IsDead() && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) <= BlinkRange;
		CloseTime = bClose ? CloseTime + DeltaSeconds : 0.f;
		if (bClose && CloseTime >= BlinkAfter && Now >= BlinkReadyAt && State == EBabelEnemyState::Reposition)
		{
			// Away from you, kept in the arena: you see it go and you see where it lands.
			const FVector Away = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
			const FVector Dest = ClampToArena(GetActorLocation() + Away * BlinkDistance);
			PlayBodyCue(EBabelSoundCue::BlinkOut, 0.9f);
			SetActorLocation(FVector(Dest.X, Dest.Y, GetActorLocation().Z), true);
			PlayBodyCue(EBabelSoundCue::BlinkIn, 0.9f);
			BlinkReadyAt = Now + BlinkCooldown;
			CloseTime = 0.f;
		}
		break;
	}

	case EBabelEnemyTrait::StoneShell:
	{
		const int32 Steps = ShellSteps(HealthFraction);
		if (Steps > ShellStepsTaken)
		{
			ShellStepsTaken = Steps;
			HardenUntil = Now + HardenDuration;
			GrantTraitArmor(HardenDuration);
			SetBodyColor(FLinearColor(0.35f, 0.35f, 0.38f), 1.f);
			Popup(TEXT("HARDENED"), FString(), FLinearColor(0.7f, 0.7f, 0.75f));
			PlayBodyCue(EBabelSoundCue::RootsCreak, 1.f);
		}
		else if (HardenUntil > 0.f && Now >= HardenUntil)
		{
			HardenUntil = -1.f;
			SetBodyColor(BaseColor);
		}
		break;
	}

	case EBabelEnemyTrait::Fuse:
	{
		if (!bFuseLit && FuseLights(HealthFraction))
		{
			// Lit: no more attacks, just a sprint at you with a hissing, brightening body.
			bFuseLit = true;
			FuseBurstAt = Now + FuseSeconds;
			CancelAttack();
			if (State == EBabelEnemyState::Telegraph || State == EBabelEnemyState::Active)
			{
				EnterRecover(0.f);
			}
			GetCharacterMovement()->MaxWalkSpeed *= FuseSpeed;
			Popup(TEXT("FUSE LIT"), FString(), FLinearColor(1.f, 0.55f, 0.1f));
			PlayBodyCue(EBabelSoundCue::EmberIgnite, 1.1f);
		}
		if (bFuseLit)
		{
			const float Left = FuseBurstAt - Now;
			const float Glow = FMath::Clamp(1.f - Left / FuseSeconds, 0.f, 1.f);
			// Faster blinking as it runs down: the body is the timer.
			const bool bBlink = FMath::Fmod(Now * (3.f + 9.f * Glow), 1.f) < 0.5f;
			SetBodyColor(bBlink ? FLinearColor(1.f, 0.5f, 0.1f) * (1.f + 2.f * Glow) : BaseColor, 4.f + 10.f * Glow);
			if (ABabelCharacter* Target = FindTarget())
			{
				AddMovementInput((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 1.f);
			}
			if (Left <= 0.f && !bFuseBlown)
			{
				bFuseBlown = true;
				FBabelShapeParams Blast;
				Blast.Shape = EBabelTelegraphShape::Circle;
				Blast.Radius = FuseRadius;
				FBabelAttack Hit;
				Hit.DisplayName = NSLOCTEXT("BabelEnemies", "SapperBlast", "Sapper's Charge");
				Hit.BaseDamage = 8 + DamageBonus;
				Hit.DiceCount = 2;
				Hit.DiceSides = 6;
				Hit.DamageType = EBabelDamageType::Crushing;
				Hit.PoiseDamage = 40.f;
				Hit.Knockback = 450.f;
				Hit.bUnparryable = true;
				Hit.bUnblockable = true;
				SpawnHazard(GetFeet(), 0.f, Blast, FuseBlastTelegraph, Hit, EBabelTelegraphStyle::Unblockable, true, 0.f);
				ApplyDirectDamage(FMath::CeilToInt(GetHealth()) + 1, nullptr, TEXT("fuse"), FLinearColor(1.f, 0.55f, 0.1f));
			}
		}
		break;
	}

	default:
		break;
	}

	// Skittish hop: a quick swept slide back, a few frames long.
	if (HopRemaining > 0.f)
	{
		const float Step = FMath::Min(HopRemaining, 1100.f * DeltaSeconds);
		HopRemaining -= Step;
		AddActorWorldOffset(HopDirection * Step, true);
		if (HopRemaining <= 0.f)
		{
			ProceduralAnim->Land(0.6f);
		}
	}
}

void ABabelEnemyCharacter::TriggerDeathTrait()
{
	const FVector Feet = GetFeet();
	auto Circle = [](float Radius)
	{
		FBabelShapeParams P;
		P.Shape = EBabelTelegraphShape::Circle;
		P.Radius = Radius;
		return P;
	};
	auto MakeHit = [this](const TCHAR* Name, int32 Base, int32 Sides, EBabelDamageType Type)
	{
		FBabelAttack Hit;
		Hit.DisplayName = FText::FromString(Name);
		Hit.BaseDamage = Base + DamageBonus;
		Hit.DiceCount = 1;
		Hit.DiceSides = Sides;
		Hit.DamageType = Type;
		Hit.PoiseDamage = 15.f;
		Hit.Knockback = 250.f;
		Hit.bUnparryable = true;
		return Hit;
	};

	switch (Trait)
	{
	case EBabelEnemyTrait::Volatile:
	{
		// One telegraphed burst, a beat after death: you can always step out.
		FBabelAttack Hit = MakeHit(TEXT("Imp Burst"), 4, 6, EBabelDamageType::Mystical);
		Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.5f);
		SpawnHazard(Feet, 0.f, Circle(170.f), 0.7f, Hit, EBabelTelegraphStyle::Danger, true, 0.f);
		break;
	}
	case EBabelEnemyTrait::HexOnDeath:
	{
		FBabelAttack Hit = MakeHit(TEXT("Dying Hex"), 2, 4, EBabelDamageType::Mystical);
		Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
		Hit.Knockback = 0.f;
		SpawnHazard(Feet, 0.f, Circle(240.f), 0.9f, Hit, EBabelTelegraphStyle::Danger, true, 2.5f);
		break;
	}
	case EBabelEnemyTrait::Martyr:
	{
		// Its death is a blessing for the ones around it: heal and harden. Kill it last, or pull it away.
		const FVector Here = GetActorLocation();
		int32 Blessed = 0;
		for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
		{
			ABabelEnemyCharacter* Other = *It;
			if (Other != this && !Other->IsDead() && !Other->IsBoss()
				&& FVector::DistSquared2D(Other->GetActorLocation(), Here) <= FMath::Square(BabelEnemyTraits::MartyrRadius))
			{
				Other->Heal(BabelEnemyTraits::MartyrHealFor(Other->GetMaxHealth()));
				Other->GrantTraitArmor(BabelEnemyTraits::MartyrArmor);
				Other->FlashHit(FLinearColor(1.f, 0.9f, 0.5f) * 3.f, 0.3f);
				++Blessed;
			}
		}
		if (Blessed > 0)
		{
			Popup(TEXT("MARTYRED"), FString::Printf(TEXT("%d blessed"), Blessed), FLinearColor(1.f, 0.9f, 0.55f));
			PlayBodyCue(EBabelSoundCue::BuffCast, 1.1f);
		}
		break;
	}
	case EBabelEnemyTrait::Fuse:
		if (bFuseLit && !bFuseBlown)
		{
			Popup(TEXT("DEFUSED"), FString(), FLinearColor(0.7f, 0.9f, 0.6f));
		}
		break;
	case EBabelEnemyTrait::Taskmaster:
	{
		// The crew's will breaks with it: a free opening on everyone close by.
		const FVector Here = GetActorLocation();
		int32 Broken = 0;
		for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
		{
			ABabelEnemyCharacter* Other = *It;
			if (Other != this && !Other->IsDead() && FVector::DistSquared2D(Other->GetActorLocation(), Here) <= FMath::Square(BabelEnemyTraits::TaskmasterRadius))
			{
				Other->BeginStagger(BabelEnemyTraits::TaskmasterStagger);
				++Broken;
			}
		}
		if (Broken > 0)
		{
			Popup(TEXT("THE CREW BREAKS"), FString(), FLinearColor(1.f, 0.85f, 0.4f));
		}
		break;
	}
	default:
		break;
	}
}

EBabelBodyWeight ABabelEnemyCharacter::GetBodyWeight() const
{
	if (Trait == EBabelEnemyTrait::DeepRoots)
	{
		return EBabelBodyWeight::Colossal; // rooted: it barely answers a hit
	}
	const FBabelEnemyDef* Def = GetDef();
	return Def ? BabelHitReact::WeightOf(Def->MaxHealth, Def->Scale, Def->bBoss) : EBabelBodyWeight::Medium;
}

void ABabelEnemyCharacter::OnHitReaction(const FBabelHitReactInput& In, const FVector& BlowDirection)
{
	FBabelHitReactInput Input = In;
	// Committed: wind-ups and blows don't get knocked out of their pose by a light hit (that's what poise is for).
	Input.bCommitted |= State == EBabelEnemyState::Telegraph || State == EBabelEnemyState::Active || State == EBabelEnemyState::PhaseShift;
	const EBabelHitReaction Next = BabelHitReact::Choose(Input);
	// A smaller reaction never interrupts a bigger one still playing.
	if (Next == EBabelHitReaction::None || (Reaction != EBabelHitReaction::None && uint8(Next) < uint8(Reaction) && ReactionTime < ReactionDuration))
	{
		return;
	}
	Reaction = Next;
	ReactionTime = 0.f;
	ReactionSlideDone = 0.f;
	ReactionDuration = BabelHitReact::Duration(Next, Input.Weight);
	ReactionDirection = BlowDirection.GetSafeNormal2D();
	if (Next == EBabelHitReaction::Knockdown)
	{
		PlayBodyCue(EBabelSoundCue::Land, 0.9f);
	}
}

void ABabelEnemyCharacter::TickHitReaction(float DeltaSeconds)
{
	if (Reaction == EBabelHitReaction::None)
	{
		return;
	}
	ReactionTime += DeltaSeconds;
	const float Alpha = ReactionDuration > 0.f ? ReactionTime / ReactionDuration : 1.f;
	ReactionFrame = BabelHitReact::Evaluate(Reaction, Alpha, GetBodyWeight());
	// Slide by the difference since last frame, swept so a body never goes through a wall.
	const float Step = ReactionFrame.Slide - ReactionSlideDone;
	ReactionSlideDone = ReactionFrame.Slide;
	if (!FMath::IsNearlyZero(Step))
	{
		AddActorWorldOffset(ReactionDirection * Step, true);
	}
	if (Alpha >= 1.f)
	{
		Reaction = EBabelHitReaction::None;
		ReactionFrame = FBabelReactFrame();
		if (!bPoseActive && State != EBabelEnemyState::Spawning)
		{
			ProceduralAnim->SetLift(0.f); // leaps and spawns own the lift while they run
		}
	}
}

void ABabelEnemyCharacter::TickDeath(float DeltaSeconds)
{
	DeathTime += DeltaSeconds;
	const FBabelDeathFrame F = BabelHitReact::EvaluateDeath(DeathStyle, DeathTime, GetBodyWeight());

	// Travel and spin by the difference since last frame (collision is off: a corpse slides along the floor).
	const float Travel = F.Travel - DeathTravelDone;
	DeathTravelDone = F.Travel;
	if (!FMath::IsNearlyZero(Travel))
	{
		AddActorWorldOffset(ClampToArena(GetActorLocation() + DeathDirection * Travel) - GetActorLocation());
	}
	const float Spin = F.Spin - DeathSpinDone;
	DeathSpinDone = F.Spin;
	if (!FMath::IsNearlyZero(Spin))
	{
		AddActorWorldRotation(FRotator(0.f, Spin, 0.f));
	}

	ProceduralAnim->SetLift(F.Lift);
	ProceduralAnim->SetCastPose(F.Pose.Lean, F.Pose.Twist, F.Pose.Crouch, F.Pose.Stretch);
	if (F.bTopple && !bDeathToppled)
	{
		bDeathToppled = true;
		ProceduralAnim->Topple(DeathDirection);
	}
	if (!FMath::IsNearlyEqual(F.Scale, 1.f))
	{
		SetActorScale3D(DeathStartScale * FMath::Max(0.02f, F.Scale));
	}

	// Tint: the dead colour, charred toward black, with a glow that matches the death (frost, embers, light).
	FLinearColor Glow = FLinearColor::Black;
	switch (DeathStyle)
	{
	case EBabelDeathStyle::Shatter: Glow = FLinearColor(0.55f, 0.8f, 1.f); break;
	case EBabelDeathStyle::EmberOut: Glow = FLinearColor(1.f, 0.35f, 0.05f); break;
	case EBabelDeathStyle::Unravel: Glow = FLinearColor(1.f, 0.9f, 0.6f); break;
	default: break;
	}
	const FLinearColor Dead = FMath::Lerp(BaseColor * 0.35f, FLinearColor(0.02f, 0.02f, 0.02f), F.Darken);
	SetBodyColor(Dead + Glow * (F.Glow * 2.5f), 0.f);

	if (!bDeathCuePlayed)
	{
		bDeathCuePlayed = true;
		switch (DeathStyle)
		{
		case EBabelDeathStyle::Shatter: PlayBodyCue(EBabelSoundCue::HitCrushing, 1.2f); break;
		case EBabelDeathStyle::EmberOut: PlayBodyCue(EBabelSoundCue::EmberIgnite, 0.9f); break;
		case EBabelDeathStyle::Unravel: PlayBodyCue(EBabelSoundCue::BlinkOut, 0.9f); break;
		case EBabelDeathStyle::Launch: PlayBodyCue(EBabelSoundCue::LeapWhoosh, 1.f); break;
		default: break;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// New moves and affixes

void ABabelEnemyCharacter::TickVortexPull(float DeltaSeconds, ABabelCharacter* Target, const FBabelEnemyAttackDef& A)
{
	// Dodging breaks the pull for its i-frames, and it never drags you through the enemy.
	if (Target->IsDead() || Target->HasStateTag(BabelTags::State_Invulnerable))
	{
		return;
	}
	const FVector ToMe = (GetActorLocation() - Target->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	const float Dist = ToMe.Size();
	const float Reach = A.Shape.Radius * 2.5f;
	if (Dist < 80.f || Dist > Reach)
	{
		return;
	}
	// Stronger as the wind-up builds, so the first half lets you get your bearings.
	const float Alpha = FMath::Clamp(StateTime / FMath::Max(0.01f, TelegraphDuration), 0.f, 1.f);
	const float Step = A.Speed * (0.4f + 0.6f * Alpha) * DeltaSeconds;
	FHitResult Blocked;
	Target->AddActorWorldOffset(ToMe / Dist * FMath::Min(Step, Dist - 80.f), true, &Blocked);
}

void ABabelEnemyCharacter::TriggerDeathAffixes()
{
	if (Affixes.Num() == 0)
	{
		return;
	}
	const FVector Feet = GetFeet();
	auto MakeHit = [this](const TCHAR* Name, int32 Base, int32 Sides, EBabelDamageType Type)
	{
		FBabelAttack Hit;
		Hit.DisplayName = FText::FromString(Name);
		Hit.BaseDamage = Base + DamageBonus;
		Hit.DiceCount = 1;
		Hit.DiceSides = Sides;
		Hit.DamageType = Type;
		Hit.PoiseDamage = 20.f;
		Hit.Knockback = 300.f;
		Hit.bUnparryable = true;
		return Hit;
	};
	auto CircleShape = [](float Radius, float Inner)
	{
		FBabelShapeParams P;
		P.Shape = Inner > 0.f ? EBabelTelegraphShape::Ring : EBabelTelegraphShape::Circle;
		P.Radius = Radius;
		P.InnerRadius = Inner;
		return P;
	};

	for (EBabelEliteAffix Affix : Affixes)
	{
		ABabelTelegraphActor* T = nullptr;
		switch (Affix)
		{
		case EBabelEliteAffix::Molten:
		{
			FBabelAttack Hit = MakeHit(TEXT("Molten Pool"), 4, 4, EBabelDamageType::Mystical);
			Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
			T = SpawnHazard(Feet, 0.f, CircleShape(220.f, 0.f), 0.7f, Hit, EBabelTelegraphStyle::Danger, true, 2.f);
			break;
		}
		case EBabelEliteAffix::Frozen:
		{
			FBabelAttack Hit = MakeHit(TEXT("Frost Ring"), 5, 6, EBabelDamageType::Mystical);
			Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
			T = SpawnHazard(Feet, 0.f, CircleShape(420.f, 140.f), 1.0f, Hit, EBabelTelegraphStyle::Danger, true, 0.f);
			break;
		}
		case EBabelEliteAffix::Vengeful:
		{
			FBabelAttack Hit = MakeHit(TEXT("Vengeance"), 10, 8, EBabelDamageType::Crushing);
			Hit.bUnblockable = true;
			Hit.PoiseDamage = 50.f;
			T = SpawnHazard(Feet, 0.f, CircleShape(280.f, 0.f), 1.2f, Hit, EBabelTelegraphStyle::Unblockable, true, 0.f);
			break;
		}
		case EBabelEliteAffix::Splitter:
			if (!bSummoned)
			{
				if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
				{
					// Two of the cheapest thing of its force rise from the pieces.
					FName Lesser = TEXT("KilnThrall");
					const FBabelEnemyDef* Mine = GetDef();
					for (const FName& Id : BabelEnemyCatalog::PoolForForce(Mine ? Mine->Force : EBabelForce::Neutral))
					{
						const FBabelEnemyDef* Other = BabelEnemyCatalog::FindEnemy(Id);
						if (Other && Other->Threat == 1 && Other->Id != EnemyId && (!Mine || Other->Force == Mine->Force))
						{
							Lesser = Id;
							break;
						}
					}
					for (int32 i = 0; i < 2; ++i)
					{
						const FVector Spot = ClampToArena(Feet + FRotator(0.f, 180.f * i + Rng.FRandRange(0.f, 90.f), 0.f).Vector() * 160.f);
						GM->SummonEnemy(Lesser, Spot, 0.6f);
					}
				}
			}
			break;
		default:
			break;
		}
		if (T)
		{
			T->SetOutlivesSource(true);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Boss phases

void ABabelEnemyCharacter::BeginPhaseShift(int32 NewPhase)
{
	const FBabelEnemyDef* Def = GetDef();
	if (!Def)
	{
		return;
	}
	BossPhase = NewPhase;
	CancelAttack();
	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->ReleaseAttackToken(this);
		bHoldsToken = false;
		const int32 LineIndex = NewPhase - 1;
		const FString Line = Def->PhaseLines.IsValidIndex(LineIndex) ? Def->PhaseLines[LineIndex].ToString() : FString();
		GM->AnnounceBossPhase(this, Line);
		GM->TriggerSlowMo(0.35f, 0.5f);
		// Help arrives as the phase turns: risen out of violet circles either side.
		if (!Def->PhaseSummonId.IsNone())
		{
			for (int32 i = 0; i < Def->PhaseSummonCount; ++i)
			{
				const float Angle = (2.f * PI * i) / FMath::Max(1, Def->PhaseSummonCount) + Rng.FRandRange(-0.4f, 0.4f);
				const FVector Spot = ClampToArena(GetFeet() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 420.f);
				GM->SummonEnemy(Def->PhaseSummonId, Spot, 0.6f + 0.2f * i);
			}
		}
	}

	State = EBabelEnemyState::PhaseShift;
	StateTime = 0.f;
	bPhaseShockwaveDone = false;
	bFinalPhaseShift = NewPhase >= GetBossPhaseCount() - 1;
	PhaseBeatPlayed = 0;
	PhaseGlowColor = BabelPhaseShift::PhaseGlow(NewPhase, GetBossPhaseCount());
	CurrentAttackIndex = INDEX_NONE;
	bPoseActive = false;
	AbilitySystem->AddLooseGameplayTag(BabelTags::State_Invulnerable);
	AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Staggered, 0);
	GetCharacterMovement()->StopMovementImmediately();
	Popup(FString::Printf(TEXT("PHASE %d"), NewPhase + 1), bFinalPhaseShift ? TEXT("the last of it") : FString(), PhaseGlowColor);
	EnterPhaseBeat(uint8(EBabelPhaseBeat::Reel));
}

void ABabelEnemyCharacter::EnterPhaseBeat(uint8 Beat)
{
	ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	ABabelPlayerCharacter* Player = Cast<ABabelPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const FVector Feet = GetFeet();
	PhaseBeatPlayed = Beat;

	switch (static_cast<EBabelPhaseBeat>(Beat))
	{
	case EBabelPhaseBeat::Reel:
		// The blow that crossed the line: rock back, flash, the world slows to let it land.
		ProceduralAnim->Flinch(-GetActorForwardVector(), 2.5f);
		SetBodyColor(FLinearColor(1.f, 0.95f, 0.85f), 14.f);
		PlayBodyCue(EBabelSoundCue::Stagger, 1.4f);
		if (GM)
		{
			GM->TriggerSlowMo(0.3f, bFinalPhaseShift ? 0.8f : 0.6f);
		}
		if (Player)
		{
			Player->AddTrauma(0.35f);
		}
		break;

	case EBabelPhaseBeat::Rise:
	{
		// Lift off, and wipe the floor: every field in the arena goes out, yours and its own.
		SetBodyColor(PhaseGlowColor, 18.f);
		PlayBodyCue(EBabelSoundCue::BossDescend, 1.2f);
		for (const TWeakObjectPtr<ABabelTelegraphActor>& Weak : ABabelTelegraphActor::GetActive())
		{
			if (ABabelTelegraphActor* T = Weak.Get())
			{
				if (T->IsComboFieldLive() && !T->IsEnvironmental())
				{
					T->EndLinger();
				}
			}
		}
		break;
	}

	case EBabelPhaseBeat::Gather:
	{
		// Rings ripple out from under it, inside out, then it dives into the middle. Stand in a gap and both miss.
		const float Now = StateTime;
		FBabelAttack RingHit;
		RingHit.DisplayName = FText::FromString(TEXT("Correction"));
		RingHit.BaseDamage = 6 + DamageBonus;
		RingHit.DiceCount = 1;
		RingHit.DiceSides = 6;
		RingHit.DamageType = EBabelDamageType::Mystical;
		RingHit.PoiseDamage = 35.f;
		RingHit.Knockback = 500.f;
		RingHit.bUnparryable = true;
		RingHit.bUnblockable = true;
		for (int32 i = 0; i < BabelPhaseShift::RingCount(bFinalPhaseShift); ++i)
		{
			float Inner = 0.f, Outer = 0.f, LandAt = 0.f;
			BabelPhaseShift::Ring(i, bFinalPhaseShift, Inner, Outer, LandAt);
			FBabelShapeParams Band;
			Band.Shape = EBabelTelegraphShape::Ring;
			Band.InnerRadius = Inner;
			Band.Radius = Outer;
			SpawnHazard(Feet, 0.f, Band, FMath::Max(0.45f, LandAt - Now), RingHit, EBabelTelegraphStyle::Unblockable, true, 0.f);
		}
		FBabelAttack DiveHit = RingHit;
		DiveHit.DisplayName = FText::FromString(TEXT("The Descent"));
		DiveHit.BaseDamage = 10 + DamageBonus;
		DiveHit.DiceSides = 8;
		DiveHit.PoiseDamage = 60.f;
		DiveHit.Knockback = 900.f;
		FBabelShapeParams Centre;
		Centre.Shape = EBabelTelegraphShape::Circle;
		Centre.Radius = BabelPhaseShift::DiveRadius(bFinalPhaseShift);
		const float DiveLands = BabelPhaseShift::BeatStart(EBabelPhaseBeat::Roar, bFinalPhaseShift);
		SpawnHazard(Feet, 0.f, Centre, FMath::Max(0.45f, DiveLands - Now), DiveHit, EBabelTelegraphStyle::Unblockable, true, 0.f);
		PlayBodyCue(EBabelSoundCue::ChargeRumble, 1.3f);
		break;
	}

	case EBabelPhaseBeat::Dive:
		PlayBodyCue(EBabelSoundCue::LeapWhoosh, 1.2f);
		break;

	case EBabelPhaseBeat::Roar:
	{
		// Impact, then the roar: the new phase starts here.
		bPhaseShockwaveDone = true;
		ProceduralAnim->Land(2.5f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::GroundSlam, GetActorLocation(), 1.4f);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::BossRoar, GetActorLocation(), 1.2f);
		{
			FBabelImpactRequest Shift;
			Shift.Kind = EBabelImpactKind::PhaseShift;
			Shift.DamageType = EBabelDamageType::Crushing;
			Shift.Location = GetActorLocation();
			Shift.Floor = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			Shift.Strength = bFinalPhaseShift ? 3.f : 2.5f;
			BabelImpact::Play(this, Shift);
		}
		if (Player)
		{
			Player->AddTrauma(bFinalPhaseShift ? 0.95f : 0.8f);
		}
		if (GM)
		{
			GM->TriggerSlowMo(0.5f, 0.25f);
		}
		break;
	}

	default:
		break;
	}
}

void ABabelEnemyCharacter::TickPhaseShift(float DeltaSeconds)
{
	const FBabelPhaseShiftFrame Frame = BabelPhaseShift::Sample(StateTime, bFinalPhaseShift);

	// Each beat's entry effects fire once, in order, even if a long frame skips a beat.
	while (PhaseBeatPlayed < uint8(Frame.Beat) && PhaseBeatPlayed < uint8(EBabelPhaseBeat::Done))
	{
		EnterPhaseBeat(uint8(PhaseBeatPlayed + 1));
	}

	if (Frame.Beat != EBabelPhaseBeat::Done)
	{
		ProceduralAnim->SetLift(Frame.Lift);
		ProceduralAnim->SetCastPose(Frame.Pose.Lean, Frame.Pose.Twist, Frame.Pose.Crouch, Frame.Pose.Stretch);
		if (Frame.SpinRate > 0.f)
		{
			AddActorWorldRotation(FRotator(0.f, Frame.SpinRate * DeltaSeconds, 0.f));
		}
		return;
	}

	SetBodyColor(BaseColor, 6.f);
	AbilitySystem->SetLooseGameplayTagCount(BabelTags::State_Invulnerable, 0);
	ProceduralAnim->SetLift(0.f);
	ProceduralAnim->SetCastPose(0.f, 0.f, 0.f, 0.f);
	// The new phase opens with its own moves: fresh cooldowns for them, a short wait for the old ones.
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Kit.Num() && i < CooldownUntil.Num(); ++i)
	{
		CooldownUntil[i] = Now + (Kit[i].MinPhase == BossPhase ? Rng.FRandRange(0.2f, 0.8f) : Rng.FRandRange(1.5f, 3.f));
	}
	State = EBabelEnemyState::Reposition;
	StateTime = 0.f;
	NextDecisionTime = Now + 0.3f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Attack body language and voice

void ABabelEnemyCharacter::PlayBodyCue(EBabelSoundCue Cue, float Intensity)
{
	const FBabelEnemyDef* Def = GetDef();
	const float Size = Def ? Def->Scale : 1.f;
	// Bigger bodies: lower and a touch louder. Floaters are lighter, a little higher.
	const float Pitch = FMath::Clamp(1.f / FMath::Sqrt(FMath::Max(0.3f, Size)), 0.6f, 1.3f)
		* (Def && Def->Body == EBabelEnemyBody::Floater ? 1.12f : 1.f)
		* (Def && Def->Body == EBabelEnemyBody::Brute ? 0.9f : 1.f);
	UBabelAudioSubsystem::Play(this, Cue, GetActorLocation(), Intensity * FMath::Clamp(Size, 0.8f, 1.4f), Pitch);
}

void ABabelEnemyCharacter::UpdateAttackPose()
{
	if (State == EBabelEnemyState::PhaseShift)
	{
		// The phase shift owns the body: its choreography (Combat/BabelPhaseShift) sets the pose.
		const FBabelPhaseShiftFrame Frame = BabelPhaseShift::Sample(StateTime, bFinalPhaseShift);
		ProceduralAnim->SetCastPose(Frame.Pose.Lean, Frame.Pose.Twist, Frame.Pose.Crouch, Frame.Pose.Stretch);
		return;
	}
	if (!bPoseActive || State == EBabelEnemyState::Reposition || State == EBabelEnemyState::Spawning || State == EBabelEnemyState::Dead)
	{
		bPoseActive = false;
		// No attack in progress: the body shows its hit reaction (or stands neutral).
		const FBabelCastPose& R = ReactionFrame.Pose;
		ProceduralAnim->SetCastPose(R.Lean, R.Twist, R.Crouch, R.Stretch);
		if (Reaction != EBabelHitReaction::None)
		{
			ProceduralAnim->SetLift(ReactionFrame.Lift);
		}
		return;
	}

	FBabelCastPose Pose;
	float Shake = 0.f;
	switch (State)
	{
	case EBabelEnemyState::Telegraph:
	{
		const float Alpha = TelegraphDuration > 0.f ? StateTime / TelegraphDuration : 1.f;
		Pose = BabelEnemyPose::Evaluate(PoseMove, EBabelEnemyPosePhase::Windup, Alpha);
		// The coil shivers in the last quarter: the body tells you "now" along with the flash.
		Shake = BabelEnemyPose::Tremble(Alpha);
		break;
	}
	case EBabelEnemyState::BlinkOut:
		Pose = BabelEnemyPose::Key(PoseMove, EBabelEnemyPosePhase::Windup);
		break;
	case EBabelEnemyState::Active:
		// Mid-charge or mid-leap: hold the snap.
		Pose = BabelEnemyPose::Key(PoseMove, EBabelEnemyPosePhase::Release);
		break;
	case EBabelEnemyState::Recover:
	{
		const float Hold = BabelEnemyPose::ReleaseHold(PoseMove);
		if (StateTime < Hold)
		{
			Pose = BabelEnemyPose::Evaluate(PoseMove, EBabelEnemyPosePhase::Release, StateTime / Hold);
		}
		else
		{
			const float Settle = FMath::Max(0.05f, RecoverDuration - Hold);
			Pose = BabelEnemyPose::Evaluate(PoseMove, EBabelEnemyPosePhase::Recover, (StateTime - Hold) / Settle);
			// Long recoveries breathe out: the punish window is audible as well as visible.
			if (!bBreathPlayed && RecoverDuration >= 1.f)
			{
				bBreathPlayed = true;
				PlayBodyCue(EBabelSoundCue::ExhaustedBreath, 0.8f);
			}
		}
		break;
	}
	default:
		bPoseActive = false;
		break;
	}

	const float Jitter = Shake * 0.12f * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.f);
	ProceduralAnim->SetCastPose(Pose.Lean, Pose.Twist + Jitter, Pose.Crouch, Pose.Stretch);
}
