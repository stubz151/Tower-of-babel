#include "Movement/BabelFlow.h"

void FBabelDashCharges::Reset(int32 InMax, float InRechargeSeconds)
{
	Max = FMath::Max(1, InMax);
	Charges = Max;
	RechargeSeconds = FMath::Max(0.1f, InRechargeSeconds);
	Progress = 0.f;
}

bool FBabelDashCharges::Consume()
{
	if (Charges <= 0)
	{
		return false;
	}
	--Charges;
	return true;
}

void FBabelDashCharges::Refund(int32 Count)
{
	Charges = FMath::Clamp(Charges + FMath::Max(0, Count), 0, Max);
	if (Charges >= Max)
	{
		Progress = 0.f;
	}
}

void FBabelDashCharges::Tick(float DeltaSeconds)
{
	if (Charges >= Max)
	{
		Progress = 0.f;
		return;
	}
	Progress += FMath::Max(0.f, DeltaSeconds) / RechargeSeconds;
	while (Progress >= 1.f && Charges < Max)
	{
		Progress -= 1.f;
		++Charges;
	}
	if (Charges >= Max)
	{
		Progress = 0.f;
	}
}

namespace BabelFlow
{
	float ChainStaminaScale(int32 ChainIndex)
	{
		if (ChainIndex <= 0)
		{
			return 1.f;
		}
		return ChainIndex == 1 ? 0.7f : 0.5f;
	}

	int32 DashChargesFor(int32 Dexterity)
	{
		return Dexterity >= 16 ? 3 : 2;
	}

	float DashRechargeFor(int32 Dexterity)
	{
		const float T = FMath::Clamp((Dexterity - 10) / 10.f, 0.f, 1.f);
		return FMath::Lerp(1.8f, 1.2f, T);
	}

	FBabelAttack MakeDashStrike(const FBabelAttack& Light)
	{
		FBabelAttack A = Light;
		A.DisplayName = NSLOCTEXT("BabelFlow", "DashStrike", "Dash Strike");
		A.Windup = FMath::Max(0.08f, Light.Windup * 0.65f);
		A.LungeDistance = Light.LungeDistance + 180.f;
		A.BaseDamage = Light.BaseDamage + 2;
		A.PoiseDamage = Light.PoiseDamage * 1.3f;
		A.Knockback = Light.Knockback * 1.2f;
		A.bIsHeavy = false;
		A.bHyperArmor = false;
		A.bDashStrike = true;
		return A;
	}

	FBabelAttack MakeRunningStrike(const FBabelAttack& Light)
	{
		FBabelAttack A = Light;
		A.DisplayName = NSLOCTEXT("BabelFlow", "RunningStrike", "Running Strike");
		A.Windup = FMath::Max(0.1f, Light.Windup * 0.75f);
		A.LungeDistance = Light.LungeDistance + 260.f;
		A.BaseDamage = Light.BaseDamage + 3;
		A.PoiseDamage = Light.PoiseDamage * 1.4f;
		A.Knockback = Light.Knockback * 1.3f;
		A.bIsHeavy = false;
		A.bHyperArmor = false;
		A.bDashStrike = false;
		A.bRunning = true;
		return A;
	}

	FBabelAttack MakeRunningHeavy(const FBabelAttack& Heavy)
	{
		FBabelAttack A = Heavy;
		A.DisplayName = NSLOCTEXT("BabelFlow", "RunningHeavy", "Running Heavy");
		A.LungeDistance = Heavy.LungeDistance + 320.f;
		A.PoiseDamage = Heavy.PoiseDamage * 1.5f;
		A.Knockback = Heavy.Knockback * 1.5f;
		A.Recovery = Heavy.Recovery * 1.2f;
		A.bIsHeavy = true;
		A.bHyperArmor = true;
		A.bRunning = true;
		return A;
	}

	bool CanCancelAttack(bool bHitLanded, bool bHeavy, EBabelCancelInto Into, bool bHeavyCancels)
	{
		if (!bHitLanded)
		{
			return false;
		}
		if (!bHeavy)
		{
			return true;
		}
		return Into == EBabelCancelInto::Dash || (bHeavyCancels && Into == EBabelCancelInto::Skill);
	}
}
