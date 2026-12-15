#include "Combat/BabelDisciplineComponent.h"

#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelCharacter.h"
#include "Combat/BabelTelegraphActor.h"
#include "Combat/BabelTelegraphShapes.h"
#include "Combat/BabelCombo.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

UBabelDisciplineComponent::UBabelDisciplineComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

ABabelCharacter* UBabelDisciplineComponent::GetOwnerCharacter() const
{
	return Cast<ABabelCharacter>(GetOwner());
}

float UBabelDisciplineComponent::Now() const
{
	return GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

FBabelAttack UBabelDisciplineComponent::BaseSwing() const
{
	const ABabelCharacter* Me = GetOwnerCharacter();
	if (Me && Me->GetLightCombo().Num() > 0)
	{
		return Me->GetLightCombo()[0];
	}
	return FBabelAttack();
}

// ---------------------------------------------------------------------------------------------------------------------
// Learning

bool UBabelDisciplineComponent::ApplyOption(FName Option)
{
	const EBabelVow VowBefore = Loadout.Vow;
	if (!BabelDiscipline::ApplyOption(Loadout, Option))
	{
		return false;
	}
	if (Loadout.Vow != VowBefore)
	{
		if (ABabelCharacter* Me = GetOwnerCharacter())
		{
			Me->RefreshWalkSpeed(); // Long Road taken or given up
		}
	}
	return true;
}

TArray<FName> UBabelDisciplineComponent::RollRewardOptions(int32 Count, FRandomStream& Rng) const
{
	return BabelDiscipline::RollOptions(Loadout, Count, Rng);
}

void UBabelDisciplineComponent::ResetForRun()
{
	if (Active != EBabelTechnique::None)
	{
		EndTechnique();
	}
	Loadout = FBabelDisciplineLoadout();
	Breath = 0.f;
	Tolled.Reset();
	TollStored = 0.f;
	RiverQueue.Reset();
	StrideQueue.Reset();
}

// ---------------------------------------------------------------------------------------------------------------------
// Breath

void UBabelDisciplineComponent::NoteCombat()
{
	LastCombatTime = Now();
}

void UBabelDisciplineComponent::SetBreath(float NewBreath)
{
	const float Old = Breath;
	Breath = FMath::Clamp(NewBreath, 0.f, BabelDiscipline::MaxBreath);
	// Long Road's second step wakes and sleeps at half breath: rebuild the walk speed when it crosses.
	if (Loadout.Vow == EBabelVow::LongRoad && (Old >= BabelDiscipline::VowThreshold) != (Breath >= BabelDiscipline::VowThreshold))
	{
		if (ABabelCharacter* Me = GetOwnerCharacter())
		{
			Me->RefreshWalkSpeed();
		}
	}
	if (Old < BabelDiscipline::MaxBreath && Breath >= BabelDiscipline::MaxBreath && HasDiscipline())
	{
		if (ABabelCharacter* Me = GetOwnerCharacter())
		{
			Me->ShowPopup(TEXT("FULL BREATH"), FString(), FLinearColor(1.f, 0.95f, 0.75f));
		}
	}
}

void UBabelDisciplineComponent::GainBreath(float Raw)
{
	if (!HasDiscipline() || Raw <= 0.f)
	{
		return;
	}
	NoteCombat();
	SetBreath(Breath + Raw * BabelDiscipline::BreathScale(Loadout.Vow));
}

void UBabelDisciplineComponent::OnSwingLanded(const FBabelBreathGain& Gain)
{
	GainBreath(BabelDiscipline::BreathFor(Gain));
}

void UBabelDisciplineComponent::OnPerfectDodge()
{
	GainBreath(BabelDiscipline::PerfectDodgeBreath);
}

void UBabelDisciplineComponent::OnParry()
{
	GainBreath(BabelDiscipline::ParryBreath);
}

// ---------------------------------------------------------------------------------------------------------------------
// Forms

bool UBabelDisciplineComponent::ShapeFinisher(FBabelAttack& Attack) const
{
	if (Loadout.Form == EBabelForm::None)
	{
		return false;
	}
	BabelDiscipline::ShapeFinisher(Attack, Loadout.Form, Loadout.FormRank);
	return true;
}

TArray<ABabelCharacter*> UBabelDisciplineComponent::EnemiesNear(const FVector& Center, float Radius, const ABabelCharacter* Exclude) const
{
	TArray<ABabelCharacter*> Out;
	const ABabelCharacter* Me = GetOwnerCharacter();
	if (!Me || !GetWorld())
	{
		return Out;
	}
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Other = *It;
		if (Other == Me || Other == Exclude || Other->IsDead() || Other->GetTeam() == Me->GetTeam())
		{
			continue;
		}
		if (FVector::DistSquared2D(Other->GetActorLocation(), Center) <= FMath::Square(Radius))
		{
			Out.Add(Other);
		}
	}
	Out.Sort([&Center](const ABabelCharacter& A, const ABabelCharacter& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Center) < FVector::DistSquared2D(B.GetActorLocation(), Center);
	});
	return Out;
}

void UBabelDisciplineComponent::OnFinisherLanded(ABabelCharacter* Primary, const FBabelAttack& Finisher)
{
	ABabelCharacter* Me = GetOwnerCharacter();
	if (!Me || !Primary)
	{
		return;
	}
	const int32 Rank = Loadout.FormRank;
	const FVector At = Primary->GetActorLocation();
	switch (Loadout.Form)
	{
	case EBabelForm::Riverhand:
	{
		// The river runs on to the nearest bodies around the one you struck.
		RiverQueue.Reset();
		const TArray<ABabelCharacter*> Near = EnemiesNear(At, 450.f, Primary);
		for (int32 i = 0; i < Near.Num() && i < BabelDiscipline::RiverhandJumps(Rank); ++i)
		{
			RiverQueue.Add(Near[i]);
		}
		RiverStrike = BabelDiscipline::MakeRiverStrike(BaseSwing());
		RiverClock = 0.1f;
		break;
	}
	case EBabelForm::Bellpalm:
	{
		const FBabelAttack Wave = BabelDiscipline::MakeBellWave(Finisher, Rank);
		for (ABabelCharacter* Other : EnemiesNear(At, BabelDiscipline::BellpalmRadius(Rank), Primary))
		{
			Other->ReceiveHit(Me, Wave, &At);
		}
		UBabelAudioSubsystem::Play(Me, EBabelSoundCue::HitCrushing, At, 1.3f);
		Me->OnImpactKick(0.3f);
		break;
	}
	case EBabelForm::KestrelKnee:
		Me->RefundDashCharges(BabelDiscipline::KestrelDashRefund(Rank));
		Me->OnImpactKick(0.2f);
		break;
	case EBabelForm::Emberstep:
	{
		// Embers leap from the one you lit to everyone standing close.
		FBabelAttack Ember;
		Ember.DisplayName = NSLOCTEXT("BabelDiscipline", "Ember", "Emberstep");
		Ember.BaseDamage = 0;
		Ember.DiceCount = 1;
		Ember.DiceSides = 2;
		Ember.DamageType = EBabelDamageType::Mystical;
		Ember.StaminaCost = 0.f;
		Ember.PoiseDamage = 0.f;
		Ember.Knockback = 0.f;
		Ember.bIsSkill = true;
		Ember.ComboLink = static_cast<uint8>(EBabelComboLink::Finisher);
		Ember.bNoHitStop = true;
		Ember.bUnparryable = true;
		Ember.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, FMath::Max(1, BabelDiscipline::EmberstepStacks(Rank) - 1));
		for (ABabelCharacter* Other : EnemiesNear(At, BabelDiscipline::EmberstepSpread(Rank), Primary))
		{
			Other->ReceiveHit(Me, Ember, &At);
		}
		break;
	}
	default:
		break;
	}
}

void UBabelDisciplineComponent::TickRiver(float DeltaTime)
{
	if (RiverQueue.Num() == 0)
	{
		return;
	}
	RiverClock -= DeltaTime;
	if (RiverClock > 0.f)
	{
		return;
	}
	RiverClock = 0.12f;
	ABabelCharacter* Me = GetOwnerCharacter();
	ABabelCharacter* Next = RiverQueue[0].Get();
	RiverQueue.RemoveAt(0);
	if (!Me || Me->IsDead() || !Next || Next->IsDead())
	{
		return;
	}
	StepTo(Next, 95.f);
	const FVector From = Me->GetActorLocation();
	Next->ReceiveHit(Me, RiverStrike, &From);
	UBabelAudioSubsystem::Play(Me, EBabelSoundCue::SwingLight, From, 1.2f);
}

void UBabelDisciplineComponent::StepTo(ABabelCharacter* Target, float Standoff)
{
	ABabelCharacter* Me = GetOwnerCharacter();
	if (!Me || !Target)
	{
		return;
	}
	FVector Away = (Me->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = -Target->GetActorForwardVector();
	}
	const float Gap = Standoff + Target->GetCapsuleComponent()->GetScaledCapsuleRadius() + Me->GetCapsuleComponent()->GetScaledCapsuleRadius();
	FVector Spot = Target->GetActorLocation() + Away * Gap;
	Spot.Z = Me->GetActorLocation().Z;
	Me->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
	Me->SetActorRotation((-Away).Rotation());
}

// ---------------------------------------------------------------------------------------------------------------------
// Techniques

bool UBabelDisciplineComponent::StartTechnique(ABabelCharacter* AimTarget, const FVector& AimDirection)
{
	ABabelCharacter* Me = GetOwnerCharacter();
	if (!Me || Me->IsDead() || IsBusy() || !HasTechnique())
	{
		return false;
	}
	const FBabelTechniqueDef* Def = BabelDiscipline::Find(Loadout.Technique);
	const float Cost = GetTechniqueCost();
	if (!Def)
	{
		return false;
	}
	if (Breath < Cost)
	{
		Me->ShowPopup(TEXT("NOT ENOUGH BREATH"), FString::Printf(TEXT("%d / %d"), FMath::FloorToInt(Breath), FMath::RoundToInt(Cost)), FLinearColor(0.6f, 0.6f, 0.65f));
		return false;
	}
	const int32 Rank = Loadout.TechniqueRank;
	const FVector Here = Me->GetActorLocation();
	FVector Aim = FVector(AimDirection.X, AimDirection.Y, 0.f).GetSafeNormal();
	if (Aim.IsNearlyZero())
	{
		Aim = Me->GetActorForwardVector();
	}

	switch (Loadout.Technique)
	{
	case EBabelTechnique::HundredStrides:
	{
		TArray<ABabelCharacter*> Near = EnemiesNear(Here, BabelDiscipline::StridesReach, nullptr);
		if (Near.Num() == 0)
		{
			Me->ShowPopup(TEXT("NO ONE IN REACH"), FString(), FLinearColor(0.6f, 0.6f, 0.65f));
			return false;
		}
		if (AimTarget && Near.Contains(AimTarget))
		{
			Near.Remove(AimTarget);
			Near.Insert(AimTarget, 0);
		}
		StrideQueue.Reset();
		const int32 Visits = BabelDiscipline::StridesTargets(Rank);
		// Fewer bodies than visits: go round again, so a duel still gets the whole flurry.
		for (int32 i = 0; i < Visits; ++i)
		{
			StrideQueue.Add(Near[i % Near.Num()]);
		}
		StrideClock = 0.f;
		ActiveDuration = Visits * BabelDiscipline::StridesStepSeconds + 0.1f;
		break;
	}
	case EBabelTechnique::TollingPalm:
	{
		ABabelCharacter* Target = AimTarget;
		if (!Target || FVector::Dist2D(Target->GetActorLocation(), Here) > 320.f)
		{
			const TArray<ABabelCharacter*> Near = EnemiesNear(Here, 320.f, nullptr);
			Target = Near.Num() > 0 ? Near[0] : nullptr;
		}
		if (!Target)
		{
			Me->ShowPopup(TEXT("NO ONE IN REACH"), FString(), FLinearColor(0.6f, 0.6f, 0.65f));
			return false;
		}
		Me->SetActorRotation((Target->GetActorLocation() - Here).GetSafeNormal2D().Rotation());
		SetBreath(Breath - Cost);
		NoteCombat();
		if (Target->ReceiveHit(Me, BabelDiscipline::MakePalm(BaseSwing()), &Here) && !Target->IsDead())
		{
			// Mark after the palm itself, so the palm isn't counted twice.
			Tolled = Target;
			TollStored = 0.f;
			TollUntil = Now() + BabelDiscipline::TollSeconds;
			Target->ShowPopup(TEXT("TOLLED"), FString::Printf(TEXT("rings in %.0fs"), BabelDiscipline::TollSeconds), Def->Color);
		}
		UBabelAudioSubsystem::Play(Me, EBabelSoundCue::HitCrushing, Target->GetActorLocation(), 0.9f);
		Me->ShowPopup(Def->Name.ToString().ToUpper(), FString(), Def->Color);
		return true; // instant: no running state
	}
	case EBabelTechnique::StillMountain:
		StillCost = Cost;
		bStillTurned = false;
		ActiveDuration = BabelDiscipline::StillSeconds(Rank);
		Me->GetCharacterMovement()->StopMovementImmediately();
		break;
	case EBabelTechnique::FallingLantern:
	{
		FVector To = AimTarget ? AimTarget->GetActorLocation() : Here + Aim * 450.f;
		FVector Delta = To - Here;
		Delta.Z = 0.f;
		if (Delta.Size() > BabelDiscipline::LanternMaxReach)
		{
			Delta = Delta.GetSafeNormal() * BabelDiscipline::LanternMaxReach;
		}
		LanternFrom = Here;
		LanternTo = Here + Delta;
		LanternClock = 0.f;
		ActiveDuration = BabelDiscipline::LanternFlightSeconds;
		if (!Delta.IsNearlyZero())
		{
			Me->SetActorRotation(Delta.GetSafeNormal().Rotation());
		}
		Me->GetCharacterMovement()->StopMovementImmediately();
		Me->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		break;
	}
	default:
		return false;
	}

	SetBreath(Breath - Cost);
	NoteCombat();
	Active = Loadout.Technique;
	ActiveStarted = Now();
	UBabelAudioSubsystem::Play(Me, EBabelSoundCue::SkillCast, Here);
	Me->ShowPopup(Def->Name.ToString().ToUpper(), FString(), Def->Color);
	return true;
}

float UBabelDisciplineComponent::GetActiveAlpha() const
{
	return Active == EBabelTechnique::None || ActiveDuration <= 0.f ? 0.f : FMath::Clamp((Now() - ActiveStarted) / ActiveDuration, 0.f, 1.f);
}

void UBabelDisciplineComponent::EndTechnique()
{
	ABabelCharacter* Me = GetOwnerCharacter();
	if (Me && Active == EBabelTechnique::FallingLantern && Me->GetCharacterMovement())
	{
		Me->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	Active = EBabelTechnique::None;
	StrideQueue.Reset();
}

void UBabelDisciplineComponent::TickStrides(float DeltaTime)
{
	ABabelCharacter* Me = GetOwnerCharacter();
	StrideClock -= DeltaTime;
	if (StrideClock > 0.f || !Me)
	{
		return;
	}
	StrideClock = BabelDiscipline::StridesStepSeconds;
	while (StrideQueue.Num() > 0 && (!StrideQueue[0].IsValid() || StrideQueue[0]->IsDead()))
	{
		StrideQueue.RemoveAt(0);
	}
	if (StrideQueue.Num() == 0)
	{
		EndTechnique();
		Me->OnImpactKick(0.15f);
		return;
	}
	ABabelCharacter* Target = StrideQueue[0].Get();
	StrideQueue.RemoveAt(0);
	// Arrive from the other side each time: the blink reads as circling the crowd, not hopping in place.
	StepTo(Target, 70.f);
	const FVector From = Me->GetActorLocation();
	const FBabelAttack Strike = BabelDiscipline::MakeStrideStrike(BaseSwing(), Loadout.TechniqueRank);
	for (int32 i = 0; i < 2 && !Target->IsDead(); ++i)
	{
		Target->ReceiveHit(Me, Strike, &From);
	}
	UBabelAudioSubsystem::Play(Me, EBabelSoundCue::DodgeStep, From, 1.3f);
}

void UBabelDisciplineComponent::TickLantern(float DeltaTime)
{
	ABabelCharacter* Me = GetOwnerCharacter();
	if (!Me)
	{
		return;
	}
	LanternClock += DeltaTime;
	const float A = FMath::Clamp(LanternClock / BabelDiscipline::LanternFlightSeconds, 0.f, 1.f);
	// Ease out on the way up, drop hard: the apex hangs, the landing slams.
	const float Ground = FMath::InterpEaseIn(0.f, 1.f, A, 1.6f);
	FVector P = FMath::Lerp(LanternFrom, LanternTo, Ground);
	P.Z = LanternFrom.Z + FMath::Sin(A * PI) * 240.f;
	Me->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
	if (A < 1.f)
	{
		return;
	}

	Me->SetActorLocation(LanternTo, false, nullptr, ETeleportType::TeleportPhysics);
	EndTechnique();

	FBabelShapeParams Shape;
	Shape.Shape = EBabelTelegraphShape::Circle;
	Shape.Radius = BabelDiscipline::LanternRadius(Loadout.TechniqueRank);
	const FVector Feet = LanternTo - FVector(0.f, 0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), Feet, Me->GetActorRotation(), Params))
	{
		T->Setup(Shape, 0.06f, BabelDiscipline::MakeLantern(BaseSwing(), Loadout.TechniqueRank), Me, Me->GetTeam(), EBabelTelegraphStyle::Ally);
	}
	UBabelAudioSubsystem::Play(Me, EBabelSoundCue::Explosion, Feet, 0.9f);
	Me->OnImpactKick(0.45f);
}

void UBabelDisciplineComponent::TickStill()
{
	if (Now() - ActiveStarted < ActiveDuration)
	{
		return;
	}
	EndTechnique();
	if (!bStillTurned)
	{
		// Nothing came. The mountain keeps half of what it cost.
		SetBreath(Breath + StillCost * 0.5f);
	}
}

bool UBabelDisciplineComponent::TryTurnAside(const FBabelAttack& Incoming)
{
	if (Active != EBabelTechnique::StillMountain || bStillTurned)
	{
		return false;
	}
	if (Incoming.bUnparryable && !BabelDiscipline::StillTurnsSlams(Loadout.TechniqueRank))
	{
		return false;
	}
	bStillTurned = true;
	EndTechnique();
	return true;
}

void UBabelDisciplineComponent::NoteDamageDealt(const ABabelCharacter* Victim, int32 Damage)
{
	if (Victim && Tolled.Get() == Victim && Damage > 0)
	{
		TollStored += Damage * BabelDiscipline::TollShare(Loadout.TechniqueRank);
	}
}

float UBabelDisciplineComponent::GetTollTimeLeft() const
{
	return Tolled.IsValid() ? FMath::Max(0.f, TollUntil - Now()) : 0.f;
}

void UBabelDisciplineComponent::TickToll()
{
	if (!Tolled.IsValid())
	{
		return;
	}
	ABabelCharacter* Victim = Tolled.Get();
	if (Victim->IsDead())
	{
		Tolled.Reset();
		return;
	}
	if (Now() < TollUntil)
	{
		return;
	}
	ABabelCharacter* Me = GetOwnerCharacter();
	const int32 Stored = FMath::RoundToInt(TollStored);
	// Clear the mark before ringing, so the ring doesn't feed itself.
	Tolled.Reset();
	TollStored = 0.f;
	if (!Me || Me->IsDead())
	{
		return;
	}
	const FVector At = Victim->GetActorLocation();
	Victim->ShowPopup(FString::Printf(TEXT("THE TOLL  %d"), Stored), FString(), FLinearColor(0.95f, 0.75f, 0.35f));
	Victim->ReceiveHit(Me, BabelDiscipline::MakeToll(Stored), &At);
	UBabelAudioSubsystem::Play(Me, EBabelSoundCue::HitCrushing, At, 0.7f);
	Me->OnImpactKick(0.25f);
	if (Victim->IsDead())
	{
		GainBreath(BabelDiscipline::TollKillBreath);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tick

void UBabelDisciplineComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ABabelCharacter* Me = GetOwnerCharacter();
	if (!Me || !HasDiscipline())
	{
		return;
	}
	if (Me->IsDead())
	{
		if (Active != EBabelTechnique::None)
		{
			EndTechnique();
		}
		return;
	}

	switch (Active)
	{
	case EBabelTechnique::HundredStrides: TickStrides(DeltaTime); break;
	case EBabelTechnique::FallingLantern: TickLantern(DeltaTime); break;
	case EBabelTechnique::StillMountain:  TickStill(); break;
	default: break;
	}
	TickRiver(DeltaTime);
	TickToll();

	// Out of the fight, the breath settles.
	if (Breath > 0.f && Now() - LastCombatTime > BabelDiscipline::CalmDelay && Active == EBabelTechnique::None)
	{
		SetBreath(Breath - BabelDiscipline::CalmDrainPerSecond * DeltaTime);
	}
}
