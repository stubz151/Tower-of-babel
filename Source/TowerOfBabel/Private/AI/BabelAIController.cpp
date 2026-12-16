#include "AI/BabelAIController.h"
#include "Engine/World.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/CharacterMovementComponent.h"

ABabelAIController::ABabelAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ABabelAIController::HoldFor(float Seconds)
{
	HoldUntil = GetWorld()->GetTimeSeconds() + FMath::Max(0.f, Seconds);
	ScheduleNextThink(1.f);
}

void ABabelAIController::SetDifficulty(float Difficulty)
{
	const float D = FMath::Clamp(Difficulty, 0.f, 1.f);
	ReactionTime = FMath::Lerp(0.26f, 0.12f, D);
	DodgeChance = FMath::Lerp(0.15f, 0.35f, D);
	BlockChance = FMath::Lerp(0.2f, 0.35f, D);
	ParryChance = FMath::Lerp(0.05f, 0.22f, D);
	PunishChance = FMath::Lerp(0.35f, 0.85f, D);
	ComboContinueChance = FMath::Lerp(0.4f, 0.75f, D);
	MinThinkDelay = FMath::Lerp(0.7f, 0.35f, D);
	MaxThinkDelay = FMath::Lerp(1.6f, 0.9f, D);
}

ABabelCharacter* ABabelAIController::GetSelf() const
{
	return Cast<ABabelCharacter>(GetPawn());
}

ABabelCharacter* ABabelAIController::GetTarget()
{
	ABabelCharacter* Self = GetSelf();
	if (!Self)
	{
		return nullptr;
	}
	if (!Target.IsValid() || Target->IsDead())
	{
		Target = Self->FindNearestEnemy(5000.f);
	}
	return Target.Get();
}

void ABabelAIController::ScheduleNextThink(float Scale)
{
	NextThinkTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(MinThinkDelay, MaxThinkDelay) * Scale;
}

void ABabelAIController::StartAttack(bool bHeavy, float Now, int32 ComboLength)
{
	State = EBabelAIState::Attack;
	bPendingHeavy = bHeavy;
	SwingsLeft = FMath::Max(1, ComboLength);
	PendingAttackGiveUpTime = Now + 1.5f;
	bSwingStarted = false;
}

bool ABabelAIController::TryArt(ABabelCharacter* Self, float Dist)
{
	if (!Self->IsWeaponArtReady() || Dist > Self->GetWeaponArt().Reach() * 0.9f)
	{
		return false;
	}
	Self->StopBlocking();
	return Self->TryWeaponArt();
}

bool ABabelAIController::TrySkill(ABabelCharacter* Self, float Dist, bool bFoeStaggered)
{
	TArray<int32, TInlineAllocator<4>> Fits;
	for (int32 Slot = 0; Slot < Self->GetNumSkills(); ++Slot)
	{
		const FBabelWeaponArt* Move = Self->GetSkill(Slot);
		if (!Move || !Self->IsSkillReady(Slot) || Self->GetStamina() < Move->StaminaCost * 0.6f)
		{
			continue;
		}
		const bool bPureBuff = Move->Kind == EBabelArtKind::Warcry && !Move->UsesArea();
		const bool bGapCloser = Move->Kind == EBabelArtKind::Leap || Move->Kind == EBabelArtKind::Blink;
		if (bPureBuff)
		{
			// Cry when about to fight, not mid-chase.
			if (Dist < CircleDistance * 1.3f && !bFoeStaggered)
			{
				Fits.Add(Slot);
			}
		}
		else if (Dist <= Move->Reach() * 0.9f && (!bGapCloser || Dist > CircleDistance * 0.8f || bFoeStaggered))
		{
			Fits.Add(Slot);
		}
	}
	if (Fits.Num() == 0)
	{
		return false;
	}
	Self->StopBlocking();
	return Self->TrySkill(Fits[FMath::RandRange(0, Fits.Num() - 1)]);
}

bool ABabelAIController::TrySwing(ABabelCharacter* Self)
{
	return bPendingHeavy ? Self->TryHeavyAttack() : Self->TryLightAttack();
}

void ABabelAIController::ReactToThreat(ABabelCharacter* Self, ABabelCharacter* Foe, float Now)
{
	// Notice each new enemy swing once, while it is still winding up.
	const int32 Serial = Foe->GetAttackSerial();
	if (Serial != LastSeenAttackSerial && Foe->IsTelegraphing())
	{
		LastSeenAttackSerial = Serial;
		ThreatSeenTime = Now;
		bThreatPending = true;
	}

	if (!bThreatPending || Now - ThreatSeenTime < ReactionTime)
	{
		return;
	}

	const float Dist = FVector::Dist2D(Self->GetActorLocation(), Foe->GetActorLocation());
	const float FoeReach = Foe->GetAttack(false).Range + 120.f;
	if (!Foe->IsTelegraphing() || Dist > FoeReach)
	{
		bThreatPending = false;
		return;
	}
	if (!Self->CanMove() || Self->HasStateTag(BabelTags::State_Attacking))
	{
		// Committed to our own swing: trade.
		bThreatPending = false;
		return;
	}

	const float TimeToHit = Foe->GetTimeUntilHit();

	if (bPlannedParry)
	{
		// Raise the guard just before the blow lands so the parry window catches it.
		if (TimeToHit <= 0.1f)
		{
			Self->TryBlock();
			State = EBabelAIState::Guard;
			GuardReleaseTime = Now + 0.5f;
			bThreatPending = false;
			bPlannedParry = false;
		}
		return;
	}

	bThreatPending = false;
	const float Roll = FMath::FRand();
	const float Dodge = DodgeChance + 0.05f * FBabelStats::Modifier(Self->GetStats().Dexterity);

	if (Roll < ParryChance && Self->GetStamina() > 10.f)
	{
		bPlannedParry = true;
		bThreatPending = true; // keep watching this swing until the timing is right
		return;
	}
	if (Roll < ParryChance + Dodge && Self->GetStamina() > 25.f)
	{
		const FVector Away = (Self->GetActorLocation() - Foe->GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(Away, FVector::UpVector) * CircleSign;
		Self->TryDodge((Away * 0.5f + Side).GetSafeNormal());
		// After a dodge, look for the punish.
		ScheduleNextThink(0.3f);
		return;
	}
	if (Roll < ParryChance + Dodge + BlockChance && Self->GetStamina() > 15.f)
	{
		if (Self->TryBlock())
		{
			State = EBabelAIState::Guard;
			GuardReleaseTime = Now + TimeToHit + 0.35f;
		}
	}
}

void ABabelAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ABabelCharacter* Self = GetSelf();
	ABabelCharacter* Foe = GetTarget();
	if (!Self || Self->IsDead())
	{
		return;
	}
	if (!Foe)
	{
		Self->StopBlocking();
		Self->SetLockTarget(nullptr);
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const FVector ToFoe = Foe->GetActorLocation() - Self->GetActorLocation();
	if (Now < HoldUntil)
	{
		// Squared up for the entrance: face them, don't move.
		Self->SetActorRotation(FMath::RInterpTo(Self->GetActorRotation(), ToFoe.GetSafeNormal2D().Rotation(), DeltaSeconds, 6.f));
		return;
	}
	const float Dist = ToFoe.Size2D();
	const FVector Dir = ToFoe.GetSafeNormal2D();
	const float StaminaFrac = Self->GetStamina() / FMath::Max(1.f, Self->GetMaxStamina());

	// Strafe facing the foe when close; run facing travel when far.
	Self->SetLockTarget(Dist < 1200.f ? Foe : nullptr);

	ReactToThreat(Self, Foe, Now);

	// Dashed in: the strike comes out of the dash the moment it can.
	if (DashStrikeUntil > 0.f)
	{
		if (Now > DashStrikeUntil)
		{
			DashStrikeUntil = -1.f;
		}
		else if (Self->TryLightAttack())
		{
			DashStrikeUntil = -1.f;
			bSwingStarted = true;
			State = EBabelAIState::Attack;
			SwingsLeft = FMath::Min(2, Self->GetLightCombo().Num());
			bPendingHeavy = false;
			return;
		}
	}

	// Mid-swing: wait, then chain the combo when the window opens.
	if (Self->HasStateTag(BabelTags::State_Attacking))
	{
		bSwingStarted = true;
		return;
	}
	if (!Self->CanMove())
	{
		return;
	}

	if (bSwingStarted)
	{
		bSwingStarted = false;
		--SwingsLeft;
		if (State == EBabelAIState::Attack && SwingsLeft > 0 && !bPendingHeavy && Self->GetStamina() > 5.f && Dist < Self->GetAttack(false).Range + 60.f)
		{
			if (TrySwing(Self))
			{
				return;
			}
		}
		State = EBabelAIState::Circle;
		ScheduleNextThink();
	}

	// Openings: the foe is staggered (riposte) or stuck in recovery (punish).
	if (State != EBabelAIState::Attack && State != EBabelAIState::Guard)
	{
		const bool bStaggered = Foe->HasStateTag(BabelTags::State_Staggered);
		const bool bRecovering = Foe->IsInRecovery();
		if ((bStaggered || (bRecovering && FMath::FRand() < PunishChance * DeltaSeconds * 8.f))
			&& Dist < Self->GetAttack(bStaggered).Range + 150.f && Self->GetStamina() > 10.f)
		{
			// A staggered foe is the best moment for the weapon art.
			if (!(bStaggered && (TryArt(Self, Dist) || TrySkill(Self, Dist, true))))
			{
				StartAttack(/*bHeavy*/ bStaggered, Now, bStaggered ? 1 : 2);
			}
		}
	}

	// Wrath full: rivals use their ultimate when it will land (close, or the foe is staggered or recovering).
	if (Self->IsUltimateReady() && State != EBabelAIState::Attack && Now >= NextThinkTime
		&& (Dist < 450.f || Foe->HasStateTag(BabelTags::State_Staggered) || Foe->IsInRecovery()))
	{
		if (Self->TryUltimate())
		{
			ScheduleNextThink(1.5f);
		}
	}

	// A borrowed move: use it while it's fresh and will reach.
	if (Self->HasBorrowed() && State != EBabelAIState::Attack && Now >= NextThinkTime
		&& Dist < FMath::Max(450.f, Self->GetBorrowedMove().Reach()) && FMath::FRand() < 2.f * DeltaSeconds)
	{
		if (Self->TryBorrowed())
		{
			ScheduleNextThink(1.2f);
		}
	}

	if (StaminaFrac < LowStaminaFraction && State != EBabelAIState::Guard && State != EBabelAIState::Attack)
	{
		State = EBabelAIState::Recover;
	}

	switch (State)
	{
	case EBabelAIState::Approach:
		if (Dist > CircleDistance)
		{
			Self->AddMovementInput(Dir, 1.f);
			// Mid range with dashes to spare: dash in and strike out of it (mobile duelists close fast).
			if (Dist > 320.f && Dist < 750.f && Self->GetDashCharges().Charges >= 2 && Self->GetStamina() > 30.f
				&& DashStrikeUntil < 0.f && FMath::FRand() < DashInChance * DeltaSeconds)
			{
				if (Self->TryDodge(Dir))
				{
					DashStrikeUntil = Now + 0.9f;
					return;
				}
			}
			// Far away with a leap or blink ready: close the gap the fast way.
			if (Dist > CircleDistance * 1.6f && Now >= NextThinkTime && FMath::FRand() < SkillChance && TrySkill(Self, Dist, false))
			{
				ScheduleNextThink(1.2f);
			}
		}
		else
		{
			State = EBabelAIState::Circle;
			CircleSign = FMath::RandBool() ? 1.f : -1.f;
			ScheduleNextThink();
		}
		break;

	case EBabelAIState::Circle:
	{
		const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector) * CircleSign;
		const float DistError = (Dist - CircleDistance) / CircleDistance;
		Self->AddMovementInput((Side + Dir * DistError * 2.f).GetSafeNormal(), 0.45f);

		if (Dist > CircleDistance * 1.8f)
		{
			State = EBabelAIState::Approach;
		}
		else if (Now >= NextThinkTime && FMath::FRand() < WeaponArtChance && TryArt(Self, Dist))
		{
			ScheduleNextThink(1.2f);
		}
		else if (Now >= NextThinkTime && FMath::FRand() < SkillChance && TrySkill(Self, Dist, false))
		{
			ScheduleNextThink(1.2f);
		}
		else if (Now >= NextThinkTime)
		{
			const bool bHeavy = FMath::FRand() < HeavyAttackChance;
			int32 Combo = 1;
			while (!bHeavy && Combo < Self->GetLightCombo().Num() && FMath::FRand() < ComboContinueChance)
			{
				++Combo;
			}
			StartAttack(bHeavy, Now, Combo);
			if (FMath::FRand() < 0.25f)
			{
				CircleSign *= -1.f;
			}
		}
		break;
	}

	case EBabelAIState::Attack:
	{
		const float Reach = Self->GetAttack(bPendingHeavy).Range;
		if (Dist <= Reach + 20.f)
		{
			Self->StopBlocking();
			if (!TrySwing(Self))
			{
				State = EBabelAIState::Circle;
				ScheduleNextThink(0.5f);
			}
		}
		else if (Now > PendingAttackGiveUpTime)
		{
			State = EBabelAIState::Circle;
			ScheduleNextThink();
		}
		else
		{
			Self->AddMovementInput(Dir, 1.f);
		}
		break;
	}

	case EBabelAIState::Guard:
		// Shuffle sideways behind the guard, drop it when the threat has passed.
		Self->AddMovementInput(FVector::CrossProduct(Dir, FVector::UpVector) * CircleSign, 0.3f);
		if (Now >= GuardReleaseTime || !Self->HasStateTag(BabelTags::State_Blocking))
		{
			Self->StopBlocking();
			State = EBabelAIState::Circle;
			ScheduleNextThink(0.4f);
		}
		break;

	case EBabelAIState::Recover:
		Self->AddMovementInput((-Dir + FVector::CrossProduct(Dir, FVector::UpVector) * CircleSign * 0.5f).GetSafeNormal(), 0.6f);
		if (StaminaFrac > 0.75f)
		{
			State = EBabelAIState::Circle;
			ScheduleNextThink(0.5f);
		}
		break;
	}
}
