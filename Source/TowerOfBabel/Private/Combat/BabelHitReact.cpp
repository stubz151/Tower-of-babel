#include "Combat/BabelHitReact.h"

namespace
{
	float Clamp01(float X) { return FMath::Clamp(X, 0.f, 1.f); }
	float EaseOut(float X) { X = Clamp01(X); return 1.f - FMath::Square(1.f - X); }
	float EaseIn(float X) { X = Clamp01(X); return X * X; }
	/** Fast rise, slow fall: peaks at Peak, 0 at both ends. The shape of a hit. */
	float Snap(float X, float Peak)
	{
		X = Clamp01(X);
		if (X < Peak)
		{
			return EaseOut(X / FMath::Max(0.01f, Peak));
		}
		return 1.f - EaseIn((X - Peak) / FMath::Max(0.01f, 1.f - Peak));
	}
	/** A ballistic arc 0..1..0 over 0..1. */
	float Arc(float X)
	{
		X = Clamp01(X);
		return 4.f * X * (1.f - X);
	}
}

namespace BabelHitReact
{
	EBabelBodyWeight WeightOf(float MaxHealth, float Scale, bool bBoss)
	{
		if (bBoss)
		{
			return EBabelBodyWeight::Colossal;
		}
		// Size reads first: a big body is heavy even if it's fragile.
		const float Mass = MaxHealth * FMath::Square(FMath::Max(0.3f, Scale));
		if (Scale >= 1.35f || Mass >= 140.f)
		{
			return EBabelBodyWeight::Heavy;
		}
		if (Scale <= 0.85f || Mass <= 35.f)
		{
			return EBabelBodyWeight::Light;
		}
		return EBabelBodyWeight::Medium;
	}

	float ThrowScale(EBabelBodyWeight Weight)
	{
		switch (Weight)
		{
		case EBabelBodyWeight::Light: return 1.35f;
		case EBabelBodyWeight::Heavy: return 0.55f;
		case EBabelBodyWeight::Colossal: return 0.2f;
		default: return 1.f;
		}
	}

	EBabelHitReaction Choose(const FBabelHitReactInput& In)
	{
		if (In.Weight == EBabelBodyWeight::Colossal)
		{
			// Bosses never leave their feet: a broken posture is a stumble, anything else a twitch.
			return In.bPoiseBroken ? EBabelHitReaction::Flinch : EBabelHitReaction::Twitch;
		}
		if (In.bPoiseBroken)
		{
			const bool bBig = In.bHeavy || In.bCrit || In.DamageFraction >= 0.3f;
			return bBig && In.Weight != EBabelBodyWeight::Heavy ? EBabelHitReaction::Knockdown : EBabelHitReaction::Stagger;
		}
		if (In.bArmored || In.bCommitted)
		{
			return EBabelHitReaction::Twitch;
		}
		if (In.bCrit || In.bHeavy || In.DamageFraction >= 0.05f)
		{
			return EBabelHitReaction::Flinch;
		}
		return EBabelHitReaction::Twitch;
	}

	float Duration(EBabelHitReaction Reaction, EBabelBodyWeight Weight)
	{
		float Base = 0.f;
		switch (Reaction)
		{
		case EBabelHitReaction::Twitch: Base = 0.18f; break;
		case EBabelHitReaction::Flinch: Base = 0.36f; break;
		case EBabelHitReaction::Stagger: Base = 0.65f; break;
		case EBabelHitReaction::Knockdown: Base = 1.1f; break;
		default: return 0.f;
		}
		// Heavier bodies take longer to come back; light ones snap.
		const float W = Weight == EBabelBodyWeight::Light ? 0.85f : (Weight == EBabelBodyWeight::Heavy ? 1.15f : (Weight == EBabelBodyWeight::Colossal ? 1.25f : 1.f));
		return Base * W;
	}

	FBabelReactFrame Evaluate(EBabelHitReaction Reaction, float Alpha, EBabelBodyWeight Weight)
	{
		FBabelReactFrame F;
		const float A = Clamp01(Alpha);
		const float Throw = ThrowScale(Weight);
		switch (Reaction)
		{
		case EBabelHitReaction::Twitch:
		{
			const float S = Snap(A, 0.2f);
			F.Pose.Lean = -0.22f * S;
			F.Pose.Stretch = -0.08f * S;
			break;
		}
		case EBabelHitReaction::Flinch:
		{
			// Head goes back first, the hips catch it, a small overshoot forward on the return.
			const float S = Snap(A, 0.18f);
			F.Pose.Lean = -0.6f * S + 0.12f * FMath::Sin(UE_PI * Clamp01((A - 0.55f) / 0.45f));
			F.Pose.Twist = 0.25f * S;
			F.Pose.Crouch = 0.15f * S;
			F.Pose.Stretch = -0.12f * S;
			F.Slide = 22.f * Throw * EaseOut(A / 0.4f);
			break;
		}
		case EBabelHitReaction::Stagger:
		{
			// Two steps back, arms out, a wobble while it finds its feet.
			const float S = Snap(A, 0.25f);
			const float Wobble = FMath::Sin(A * UE_PI * 5.f) * (1.f - A);
			F.Pose.Lean = -0.85f * S;
			F.Pose.Twist = 0.35f * Wobble;
			F.Pose.Crouch = 0.3f * S;
			F.Pose.ArmRaise = 0.5f * S;
			F.Pose.BothHands = 0.4f * S;
			F.Slide = 60.f * Throw * EaseOut(A / 0.6f);
			break;
		}
		case EBabelHitReaction::Knockdown:
		{
			// Off its feet (a short hop back), flat by 25%, down until 65%, then back up with a heave.
			const float Down = A < 0.25f ? EaseOut(A / 0.25f) : (A < 0.65f ? 1.f : 1.f - EaseIn((A - 0.65f) / 0.35f));
			F.Pose.Lean = -1.f * Down;
			F.Pose.Crouch = 0.75f * Down;
			F.Pose.Stretch = -0.25f * Down;
			F.Pose.BothHands = A > 0.65f ? 0.6f * Snap((A - 0.65f) / 0.35f, 0.4f) : 0.f; // pushing off the floor
			F.Lift = A < 0.25f ? 22.f * Throw * Arc(A / 0.25f) : 0.f;
			F.Slide = 95.f * Throw * EaseOut(A / 0.3f);
			break;
		}
		default:
			break;
		}
		return F;
	}

	EBabelDeathStyle ChooseDeath(const FBabelKillContext& K)
	{
		if (K.Weight == EBabelBodyWeight::Colossal)
		{
			return EBabelDeathStyle::Crumple; // a boss falls where it stood
		}
		// The status on the body tells the story first: frozen bodies break, burning ones gutter.
		if (K.ChillStacks > 0 && (K.bHeavy || K.DamageType == EBabelDamageType::Crushing || K.bCrit))
		{
			return EBabelDeathStyle::Shatter;
		}
		if (K.DamageType == EBabelDamageType::Mystical && K.OverkillFraction >= 0.15f)
		{
			return EBabelDeathStyle::Unravel;
		}
		if (K.BurnStacks >= 2)
		{
			return EBabelDeathStyle::EmberOut;
		}
		// Then the size of the blow.
		if (K.Weight != EBabelBodyWeight::Heavy && (K.OverkillFraction >= 0.5f || (K.bCrit && K.OverkillFraction >= 0.3f) || K.bRiposte))
		{
			return EBabelDeathStyle::Launch;
		}
		if (K.bHeavy || K.bCrit || K.OverkillFraction >= 0.2f)
		{
			return EBabelDeathStyle::Fling;
		}
		if (K.BleedStacks >= 2)
		{
			return EBabelDeathStyle::Bleedout;
		}
		if (K.BurnStacks >= 1)
		{
			return EBabelDeathStyle::EmberOut;
		}
		return EBabelDeathStyle::Crumple;
	}

	float DeathDuration(EBabelDeathStyle Style)
	{
		switch (Style)
		{
		case EBabelDeathStyle::Crumple: return 0.9f;
		case EBabelDeathStyle::Fling: return 1.f;
		case EBabelDeathStyle::Launch: return 1.4f;
		case EBabelDeathStyle::Shatter: return 0.55f;
		case EBabelDeathStyle::EmberOut: return 1.8f;
		case EBabelDeathStyle::Bleedout: return 1.6f;
		case EBabelDeathStyle::Unravel: return 1.5f;
		default: return 1.f;
		}
	}

	FBabelDeathFrame EvaluateDeath(EBabelDeathStyle Style, float Time, EBabelBodyWeight Weight)
	{
		FBabelDeathFrame F;
		const float T = FMath::Clamp(Time, 0.f, DeathDuration(Style));
		const float Throw = ThrowScale(Weight);
		switch (Style)
		{
		case EBabelDeathStyle::Crumple:
			// Knees first, then the chest folds forward over them.
			F.Pose.Crouch = 0.8f * EaseOut(T / 0.4f);
			F.Pose.Lean = 0.5f * EaseOut(T / 0.35f);
			F.Pose.Stretch = -0.2f * EaseOut(T / 0.4f);
			F.bTopple = T >= 0.35f;
			break;

		case EBabelDeathStyle::Fling:
			// Thrown back off its feet in a low arc.
			F.Travel = 150.f * Throw * EaseOut(T / 0.55f);
			F.Lift = 55.f * Throw * Arc(T / 0.5f);
			F.Pose.Lean = -1.f * EaseOut(T / 0.15f);
			F.Pose.ArmRaise = 0.7f * Snap(T / 0.6f, 0.3f);
			F.bTopple = T >= 0.1f;
			break;

		case EBabelDeathStyle::Launch:
		{
			// Airborne and spinning, lands at 0.9s and bounces once.
			const float Air = T / 0.9f;
			F.Travel = 380.f * Throw * EaseOut(Air) + (T > 0.9f ? 40.f * Throw * EaseOut((T - 0.9f) / 0.4f) : 0.f);
			F.Lift = T <= 0.9f ? 210.f * Throw * Arc(Air) : 26.f * Throw * Arc((T - 0.9f) / 0.3f);
			F.Spin = 540.f * EaseOut(Air);
			F.Pose.Lean = -1.f;
			F.Pose.Stretch = 0.2f * (1.f - Clamp01(Air));
			F.bTopple = true;
			break;
		}

		case EBabelDeathStyle::Shatter:
			// A frozen beat (it locks stiff and pale), then it breaks into nothing.
			F.Pose.Stretch = 0.3f;
			F.Glow = 1.f;
			F.Scale = T < 0.15f ? 1.f : 1.f - EaseIn((T - 0.15f) / 0.4f);
			break;

		case EBabelDeathStyle::EmberOut:
		{
			// Thrashes against the fire, chars, sinks to its knees, tips over.
			const float Thrash = T < 1.f ? FMath::Sin(T * 19.f) * (1.f - T) : 0.f;
			F.Pose.Twist = 0.55f * Thrash;
			F.Pose.ArmRaise = 0.8f * Snap(T / 1.f, 0.2f);
			F.Pose.Crouch = 0.7f * EaseOut((T - 0.5f) / 0.7f);
			F.Darken = EaseOut(T / 1.4f);
			F.Glow = 0.9f * (1.f - Clamp01((T - 0.6f) / 1.2f));
			F.Scale = 1.f - 0.15f * EaseIn((T - 1.f) / 0.8f);
			F.bTopple = T >= 1.1f;
			break;
		}

		case EBabelDeathStyle::Bleedout:
		{
			// Stumbles, clutching, sways on its knees, goes over.
			const float Sway = FMath::Sin(T * 6.f) * Clamp01(T / 0.5f) * (1.f - Clamp01((T - 1.f) / 0.3f));
			F.Pose.Crouch = 0.65f * EaseOut(T / 0.7f);
			F.Pose.Lean = 0.55f * EaseOut(T / 0.8f);
			F.Pose.Twist = 0.2f * Sway;
			F.Pose.BothHands = 0.7f * EaseOut(T / 0.3f); // hands to the wound
			F.Travel = 25.f * EaseOut(T / 0.6f);
			F.Darken = 0.45f * EaseOut(T / 1.6f);
			F.bTopple = T >= 1.15f;
			break;
		}

		case EBabelDeathStyle::Unravel:
			// Lifts off the floor, stretches, and comes apart into light from the edges in.
			F.Lift = 45.f * EaseOut(T / 1.2f);
			F.Pose.Stretch = 0.6f * EaseOut(T / 0.8f);
			F.Pose.ArmRaise = 0.9f * EaseOut(T / 0.6f);
			F.Pose.Lean = -0.3f * EaseOut(T / 0.6f);
			F.Glow = EaseOut(T / 0.5f);
			F.Scale = T < 0.6f ? 1.f : 1.f - EaseIn((T - 0.6f) / 0.9f);
			break;

		default:
			break;
		}
		return F;
	}

	FString DeathName(EBabelDeathStyle Style)
	{
		switch (Style)
		{
		case EBabelDeathStyle::Crumple: return TEXT("crumple");
		case EBabelDeathStyle::Fling: return TEXT("fling");
		case EBabelDeathStyle::Launch: return TEXT("launch");
		case EBabelDeathStyle::Shatter: return TEXT("shatter");
		case EBabelDeathStyle::EmberOut: return TEXT("ember-out");
		case EBabelDeathStyle::Bleedout: return TEXT("bleed-out");
		case EBabelDeathStyle::Unravel: return TEXT("unravel");
		default: return TEXT("?");
		}
	}
}
