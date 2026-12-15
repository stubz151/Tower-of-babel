#include "AI/BabelEnemyIntent.h"

#include "Data/BabelEnemyTypes.h"

void FBabelHabits::Note(EBabelAnswer Habit, float Amount)
{
	const int32 Index = static_cast<int32>(Habit);
	if (Index > 0 && Index < static_cast<int32>(EBabelAnswer::Count) && Amount > 0.f)
	{
		Raw[Index] += Amount;
	}
}

void FBabelHabits::Decay(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	const float Keep = FMath::Pow(0.5f, DeltaSeconds / BabelEnemyIntent::HabitHalfLife);
	for (float& R : Raw)
	{
		R *= Keep;
	}
}

float FBabelHabits::Strength(EBabelAnswer Habit) const
{
	const int32 Index = static_cast<int32>(Habit);
	if (Index <= 0 || Index >= static_cast<int32>(EBabelAnswer::Count))
	{
		return 0.f;
	}
	return FMath::Clamp(Raw[Index] / BabelEnemyIntent::Saturation(Habit), 0.f, 1.f);
}

EBabelAnswer FBabelHabits::Dominant(float Threshold) const
{
	EBabelAnswer Best = EBabelAnswer::None;
	float BestStrength = Threshold;
	for (int32 i = 1; i < static_cast<int32>(EBabelAnswer::Count); ++i)
	{
		const float S = Strength(static_cast<EBabelAnswer>(i));
		if (S >= BestStrength)
		{
			BestStrength = S;
			Best = static_cast<EBabelAnswer>(i);
		}
	}
	return Best;
}

namespace BabelEnemyIntent
{
	float Saturation(EBabelAnswer Habit)
	{
		switch (Habit)
		{
		case EBabelAnswer::Guard:    return 5.f; // seconds of held guard in the last few breaths
		case EBabelAnswer::Distance: return 7.f; // seconds spent far from everything
		case EBabelAnswer::Dodge:    return 6.f; // dodges
		case EBabelAnswer::Caster:   return 4.f; // words spoken
		default:                     return 1.f;
		}
	}

	EBabelAnswer AnswerOf(const FBabelEnemyAttackDef& Attack)
	{
		if (Attack.Answer != 0)
		{
			return static_cast<EBabelAnswer>(Attack.Answer);
		}
		// A guard is the first thing worth breaking: unblockable or guard-crushing blows answer it.
		if (Attack.Hit.bUnblockable || Attack.Hit.GuardDamage >= 1.8f)
		{
			return EBabelAnswer::Guard;
		}
		switch (Attack.Move)
		{
		case EBabelEnemyMove::Charge:
		case EBabelEnemyMove::Leap:
		case EBabelEnemyMove::Vortex:
		case EBabelEnemyMove::Projectile:
			return EBabelAnswer::Distance;
		case EBabelEnemyMove::Barrage:
		case EBabelEnemyMove::Cross:
			return EBabelAnswer::Dodge;
		case EBabelEnemyMove::Blink:
			return EBabelAnswer::Caster;
		case EBabelEnemyMove::Nova:
			return Attack.LingerSeconds > 0.f ? EBabelAnswer::Dodge : EBabelAnswer::None;
		case EBabelEnemyMove::Strike:
			if (Attack.bHyperArmor)
			{
				return EBabelAnswer::Guard; // it swings through your poke and into your block
			}
			return Attack.Telegraph <= 0.65f ? EBabelAnswer::Caster : EBabelAnswer::None;
		default:
			return Attack.LingerSeconds > 0.f ? EBabelAnswer::Dodge : EBabelAnswer::None;
		}
	}

	float HabitWeight(EBabelAnswer Answer, const FBabelHabits& Habits)
	{
		return Answer == EBabelAnswer::None ? 1.f : 1.f + MaxHabitBoost * Habits.Strength(Answer);
	}

	bool ShouldFollowUp(EBabelFollowUpWhen When, bool bFirstLanded, float Distance, float FollowUpMaxRange)
	{
		switch (When)
		{
		case EBabelFollowUpWhen::Always:   return true;
		case EBabelFollowUpWhen::IfLanded: return bFirstLanded;
		case EBabelFollowUpWhen::IfMissed: return !bFirstLanded;
		case EBabelFollowUpWhen::IfClose:  return Distance <= FollowUpMaxRange;
		default:                           return false;
		}
	}

	FString HabitName(EBabelAnswer Habit)
	{
		switch (Habit)
		{
		case EBabelAnswer::Guard:    return TEXT("turtling");
		case EBabelAnswer::Distance: return TEXT("keeping away");
		case EBabelAnswer::Dodge:    return TEXT("rolling through everything");
		case EBabelAnswer::Caster:   return TEXT("casting from afar");
		default:                     return FString();
		}
	}

	FString ReadLine(EBabelAnswer Habit)
	{
		switch (Habit)
		{
		case EBabelAnswer::Guard:    return TEXT("THE TOWER READS YOUR GUARD: guard breakers are coming. Move.");
		case EBabelAnswer::Distance: return TEXT("THE TOWER READS YOUR DISTANCE: they'll close the gap. Stand and fight.");
		case EBabelAnswer::Dodge:    return TEXT("THE TOWER READS YOUR ROLLS: shapes that linger. Block or parry.");
		case EBabelAnswer::Caster:   return TEXT("THE TOWER READS YOUR WORDS: quick jabs to break them. Weave steel in.");
		default:                     return FString();
		}
	}
}
