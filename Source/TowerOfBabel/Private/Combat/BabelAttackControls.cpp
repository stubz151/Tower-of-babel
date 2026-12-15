#include "Combat/BabelAttackControls.h"


namespace BabelControls
{
	float ChargeSpeed(int32 Dexterity)
	{
		return FMath::Clamp(1.f + 0.06f * FBabelStats::Modifier(Dexterity), 0.8f, 1.4f);
	}

	EBabelChargeTier TierAt(float Held, float Speed)
	{
		const float T = Held * FMath::Max(0.1f, Speed);
		if (T >= FullMark)
		{
			return EBabelChargeTier::Full;
		}
		if (T >= ChargedMark)
		{
			return EBabelChargeTier::Charged;
		}
		return EBabelChargeTier::Tap;
	}

	bool IsPerfectAt(float Held, float Speed)
	{
		const float T = Held * FMath::Max(0.1f, Speed);
		return T >= FullMark && T < FullMark + PerfectWindow;
	}

	float MeterAt(float Held, float Speed)
	{
		const float T = Held * FMath::Max(0.1f, Speed);
		if (T >= FullMark)
		{
			return 1.f;
		}
		if (T >= ChargedMark)
		{
			return 0.5f + 0.5f * (T - ChargedMark) / (FullMark - ChargedMark);
		}
		return 0.5f * T / ChargedMark;
	}

	FBabelChargeRelease Release(float Held, float Speed, bool bForced)
	{
		FBabelChargeRelease R;
		R.HeldSeconds = Held;
		R.Tier = TierAt(Held, Speed);
		R.bOverheld = bForced;
		R.bPerfect = !bForced && IsPerfectAt(Held, Speed);
		return R;
	}

	float ChargeDamageScale(const FBabelChargeRelease& Release)
	{
		float Scale = 1.f;
		switch (Release.Tier)
		{
		case EBabelChargeTier::Charged: Scale = 1.35f; break;
		case EBabelChargeTier::Full:    Scale = 1.75f; break;
		default: break;
		}
		if (Release.bPerfect)
		{
			Scale *= 1.25f;
		}
		return Scale;
	}

	void ApplyCharge(FBabelAttack& Heavy, const FBabelChargeRelease& Release)
	{
		if (Release.Tier == EBabelChargeTier::Tap)
		{
			return;
		}
		const bool bFull = Release.Tier == EBabelChargeTier::Full;
		const float Damage = ChargeDamageScale(Release);
		Heavy.BaseDamage = FMath::RoundToInt(Heavy.BaseDamage * Damage);
		// The die stays: a charged hit is bigger, not swingier.
		Heavy.Range *= bFull ? 1.3f : 1.15f;
		Heavy.ArcDegrees = FMath::Min(180.f, Heavy.ArcDegrees * (bFull ? 1.25f : 1.1f));
		Heavy.PoiseDamage *= bFull ? 1.8f : 1.35f;
		Heavy.Knockback *= bFull ? 1.7f : 1.3f;
		Heavy.GuardDamage *= bFull ? 1.6f : 1.25f;
		Heavy.LungeDistance *= bFull ? 1.5f : 1.2f;
		// You already paid with time: the coil happened before the swing, so the swing itself comes out quick.
		Heavy.Windup *= bFull ? 0.45f : 0.65f;
		Heavy.bHyperArmor = Heavy.bHyperArmor || bFull;
		if (Release.bPerfect)
		{
			Heavy.Recovery *= 0.75f;
			Heavy.ChainWindow = FMath::Max(Heavy.ChainWindow, 0.25f);
		}
		const FString Tag = TierName(Release.Tier, Release.bPerfect);
		Heavy.DisplayName = FText::FromString(FString::Printf(TEXT("%s %s"), *Tag, *Heavy.DisplayName.ToString()).TrimStartAndEnd());
	}

	FVector ResolveSwingDirection(const FVector& Stick, float StickLength, const FVector& ToTarget, bool bHasTarget, bool bLocked,
		const FVector& Facing)
	{
		const FVector Target2D = FVector(ToTarget.X, ToTarget.Y, 0.f).GetSafeNormal();
		const FVector Stick2D = FVector(Stick.X, Stick.Y, 0.f).GetSafeNormal();
		FVector Face2D = FVector(Facing.X, Facing.Y, 0.f).GetSafeNormal();
		if (Face2D.IsNearlyZero())
		{
			Face2D = FVector::ForwardVector;
		}
		if (bLocked && bHasTarget && !Target2D.IsNearlyZero())
		{
			return Target2D;
		}
		const bool bAiming = StickLength >= AimStickThreshold && !Stick2D.IsNearlyZero();
		if (!bAiming)
		{
			return bHasTarget && !Target2D.IsNearlyZero() ? Target2D : Face2D;
		}
		if (bHasTarget && !Target2D.IsNearlyZero())
		{
			const float Cos = FVector::DotProduct(Stick2D, Target2D);
			if (Cos >= FMath::Cos(FMath::DegreesToRadians(AimAssistDegrees)))
			{
				return Target2D;
			}
		}
		return Stick2D;
	}

	bool ShouldRepeat(bool bHeld, bool bAlreadyBuffered, float SinceLastQueue)
	{
		return bHeld && !bAlreadyBuffered && SinceLastQueue >= HoldRepeatInterval;
	}

	FBabelCastPose ChargePose(float Meter, bool bGleam)
	{
		const float M = FMath::Clamp(Meter, 0.f, 1.f);
		FBabelCastPose P;
		P.Lean = -0.15f - 0.2f * M;
		P.Twist = 0.4f + 0.6f * M;
		P.Crouch = 0.2f + 0.5f * M;
		P.ArmRaise = 0.5f + 0.4f * M;
		P.BothHands = 1.f;
		// At the gleam the body is wound as tight as it goes: squashed, ready to spring.
		P.Stretch = bGleam ? -0.45f : -0.3f * M;
		return P;
	}

	FString TierName(EBabelChargeTier Tier, bool bPerfect)
	{
		if (bPerfect)
		{
			return TEXT("Perfect");
		}
		switch (Tier)
		{
		case EBabelChargeTier::Charged: return TEXT("Charged");
		case EBabelChargeTier::Full:    return TEXT("Full");
		default:                        return FString();
		}
	}
}
