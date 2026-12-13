#include "AI/BabelAIController.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/CharacterMovementComponent.h"

ABabelAIController::ABabelAIController()
{
	PrimaryActorTick.bCanEverTick = true;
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

void ABabelAIController::ScheduleNextThink()
{
	NextThinkTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(MinThinkDelay, MaxThinkDelay);
}

void ABabelAIController::FaceTarget(ABabelCharacter* Self, ABabelCharacter* InTarget, float DeltaSeconds)
{
	const FVector To = (InTarget->GetActorLocation() - Self->GetActorLocation()).GetSafeNormal2D();
	const FRotator Desired = To.Rotation();
	Self->SetActorRotation(FMath::RInterpTo(Self->GetActorRotation(), Desired, DeltaSeconds, 8.f));
}

void ABabelAIController::ConsiderDodge(ABabelCharacter* Self, ABabelCharacter* InTarget)
{
	// React once per enemy swing, only while that swing is still winding up.
	const int32 Serial = InTarget->GetAttackSerial();
	if (Serial == LastSeenAttackSerial || !InTarget->IsTelegraphing())
	{
		return;
	}
	LastSeenAttackSerial = Serial;

	const float Dist = FVector::Dist2D(Self->GetActorLocation(), InTarget->GetActorLocation());
	if (Dist > 320.f || Self->GetStamina() < 25.f || !Self->CanMove())
	{
		return;
	}

	const float DexBonus = 0.05f * FBabelStats::Modifier(Self->GetStats().Dexterity);
	if (FMath::FRand() < BaseDodgeChance + DexBonus)
	{
		// Sidestep away from the attacker.
		const FVector Away = (Self->GetActorLocation() - InTarget->GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(Away, FVector::UpVector) * CircleSign;
		Self->TryDodge((Away + Side).GetSafeNormal());
	}
}

void ABabelAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ABabelCharacter* Self = GetSelf();
	ABabelCharacter* Foe = GetTarget();
	if (!Self || Self->IsDead() || !Foe)
	{
		return;
	}

	ConsiderDodge(Self, Foe);

	const float Now = GetWorld()->GetTimeSeconds();
	const FVector ToFoe = (Foe->GetActorLocation() - Self->GetActorLocation());
	const float Dist = ToFoe.Size2D();
	const FVector Dir = ToFoe.GetSafeNormal2D();
	const float StaminaFrac = Self->GetStamina() / FMath::Max(1.f, Self->GetMaxStamina());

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
		// The swing just finished: back to spacing.
		bSwingStarted = false;
		State = EBabelAIState::Circle;
		ScheduleNextThink();
	}

	if (StaminaFrac < LowStaminaFraction)
	{
		State = EBabelAIState::Recover;
	}
	else if (State == EBabelAIState::Recover && StaminaFrac > 0.75f)
	{
		State = EBabelAIState::Circle;
		ScheduleNextThink();
	}

	switch (State)
	{
	case EBabelAIState::Approach:
		if (Dist > CircleDistance)
		{
			Self->AddMovementInput(Dir, 1.f);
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
		FaceTarget(Self, Foe, DeltaSeconds);

		if (Dist > CircleDistance * 1.8f)
		{
			State = EBabelAIState::Approach;
		}
		else if (Now >= NextThinkTime)
		{
			// Pick an attack, then step in until it reaches.
			State = EBabelAIState::Attack;
			bPendingHeavy = FMath::FRand() < HeavyAttackChance;
			PendingAttackGiveUpTime = Now + 1.5f;
			if (FMath::FRand() < 0.2f)
			{
				CircleSign *= -1.f;
			}
		}
		break;
	}

	case EBabelAIState::Recover:
		Self->AddMovementInput((-Dir + FVector::CrossProduct(Dir, FVector::UpVector) * CircleSign * 0.5f).GetSafeNormal(), 0.6f);
		FaceTarget(Self, Foe, DeltaSeconds);
		break;

	case EBabelAIState::Attack:
	{
		const float Reach = Self->GetAttack(bPendingHeavy).Range;
		if (Dist <= Reach + 20.f)
		{
			Self->SetActorRotation(Dir.Rotation());
			const bool bStarted = bPendingHeavy ? Self->TryHeavyAttack() : Self->TryLightAttack();
			if (!bStarted)
			{
				State = EBabelAIState::Circle;
				ScheduleNextThink();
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
	}

	// Face the movement direction when travelling; face the foe while strafing or backing off.
	Self->GetCharacterMovement()->bOrientRotationToMovement = (State == EBabelAIState::Approach || State == EBabelAIState::Attack);
}
