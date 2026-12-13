#include "AI/BabelEnemyTactics.h"

namespace BabelTactics
{
	float SlotAngle(int32 SlotIndex, int32 NumSlots)
	{
		if (NumSlots <= 1)
		{
			return 0.f;
		}
		// Arc widens with the crowd: 100 degrees for two, 200 for three, a full ring from four.
		const float Arc = NumSlots >= 4 ? 360.f : (NumSlots == 3 ? 200.f : 100.f);
		const bool bRing = Arc >= 360.f;
		const float Step = bRing ? Arc / NumSlots : Arc / (NumSlots - 1);
		const float Start = bRing ? 0.f : -Arc * 0.5f;
		return FRotator::NormalizeAxis(Start + Step * FMath::Clamp(SlotIndex, 0, NumSlots - 1));
	}

	float EngageDistance(EBabelEnemyRole Role, float PreferredRange, bool bHasTurn)
	{
		switch (Role)
		{
		case EBabelEnemyRole::Ranged:
		case EBabelEnemyRole::Summoner:
			// Shooters keep their distance whether or not it's their turn.
			return FMath::Max(PreferredRange, 500.f);
		case EBabelEnemyRole::Controller:
			return bHasTurn ? PreferredRange : PreferredRange + 120.f;
		default:
			return bHasTurn ? PreferredRange : PreferredRange + 170.f;
		}
	}

	float SteeringResponsiveness(EBabelEnemyRole Role)
	{
		switch (Role)
		{
		case EBabelEnemyRole::Brute:      return 2.5f;
		case EBabelEnemyRole::Elite:      return 3.5f;
		case EBabelEnemyRole::Skirmisher: return 7.f;
		default:                          return 4.5f;
		}
	}

	float AttackWeight(float BaseWeight, bool bSameAsLast, float Distance, float MinRange, float MaxRange)
	{
		float W = FMath::Max(0.f, BaseWeight);
		if (bSameAsLast)
		{
			W *= 0.35f;
		}
		const float Span = FMath::Max(1.f, MaxRange - MinRange);
		const float Mid = (MinRange + MaxRange) * 0.5f;
		const float Off = FMath::Abs(Distance - Mid) / (Span * 0.5f); // 0 in the middle, 1 at the edges
		return W * FMath::Lerp(1.5f, 0.75f, FMath::Clamp(Off, 0.f, 1.f));
	}

	bool DisengagesAfterAttack(EBabelEnemyRole Role)
	{
		return Role == EBabelEnemyRole::Skirmisher;
	}

	float PressChance(EBabelEnemyRole Role, bool bElite)
	{
		if (bElite || Role == EBabelEnemyRole::Elite)
		{
			return 0.45f;
		}
		switch (Role)
		{
		case EBabelEnemyRole::Brute:      return 0.25f;
		case EBabelEnemyRole::Skirmisher: return 0.15f;
		default:                          return 0.f;
		}
	}
}
