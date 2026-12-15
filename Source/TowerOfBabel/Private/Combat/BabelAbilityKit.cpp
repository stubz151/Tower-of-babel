#include "Combat/BabelAbilityKit.h"

int32 FBabelCastCharges::Available(float Now, int32 Max) const
{
	int32 N = 0;
	for (int32 i = 0; i < FMath::Clamp(Max, 0, MaxCharges); ++i)
	{
		N += ReadyAt[i] <= Now ? 1 : 0;
	}
	return N;
}

bool FBabelCastCharges::Spend(float Now, int32 Max, float Recharge)
{
	const int32 Count = FMath::Clamp(Max, 1, MaxCharges);
	int32 Pick = INDEX_NONE;
	float LatestQueued = Now;
	for (int32 i = 0; i < Count; ++i)
	{
		if (ReadyAt[i] <= Now)
		{
			Pick = Pick == INDEX_NONE ? i : Pick;
		}
		else
		{
			LatestQueued = FMath::Max(LatestQueued, ReadyAt[i]);
		}
	}
	if (Pick == INDEX_NONE)
	{
		return false;
	}
	// One at a time: this charge starts recharging when the one ahead of it is back.
	ReadyAt[Pick] = LatestQueued + FMath::Max(0.f, Recharge);
	return true;
}

float FBabelCastCharges::NextIn(float Now, int32 Max) const
{
	float Soonest = BIG_NUMBER;
	for (int32 i = 0; i < FMath::Clamp(Max, 1, MaxCharges); ++i)
	{
		if (ReadyAt[i] <= Now)
		{
			return 0.f;
		}
		Soonest = FMath::Min(Soonest, ReadyAt[i] - Now);
	}
	return Soonest;
}

void FBabelRecast::Open(int32 Recasts, float Now, float Window)
{
	Left = FMath::Max(0, Recasts);
	Until = Now + FMath::Max(0.f, Window);
	Part = 0;
}

bool FBabelRecast::Spend()
{
	if (Left <= 0)
	{
		return true;
	}
	--Left;
	++Part;
	return Left == 0;
}

namespace BabelAbilityKit
{
	float ShieldFor(float Base, int32 StatModifier)
	{
		return FMath::Max(Base * 0.5f, Base + 3.f * StatModifier);
	}

	float StunFor(float Base, int32 StatModifier)
	{
		return FMath::Clamp(Base * (1.f + 0.06f * StatModifier), 0.f, 2.5f);
	}

	float ExecuteFor(float BasePct, int32 StatModifier)
	{
		return FMath::Max(0.f, BasePct + 2.f * StatModifier);
	}

	float StunOnBody(float Seconds, bool bBoss)
	{
		return bBoss ? Seconds * 0.35f : Seconds;
	}

	int32 Absorb(float& Shield, int32 Damage)
	{
		if (Shield <= 0.f || Damage <= 0)
		{
			return FMath::Max(0, Damage);
		}
		const float Soaked = FMath::Min(Shield, static_cast<float>(Damage));
		Shield -= Soaked;
		return Damage - FMath::RoundToInt(Soaked);
	}
}
