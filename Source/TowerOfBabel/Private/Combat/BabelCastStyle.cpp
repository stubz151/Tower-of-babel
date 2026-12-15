#include "Combat/BabelCastStyle.h"

#include "Combat/BabelWeaponArt.h"
#include "Data/BabelItemTypes.h"

FBabelCastPose FBabelCastPose::Scaled(float S) const
{
	FBabelCastPose P;
	P.Lean = Lean * S;
	P.Twist = Twist * S;
	P.Crouch = Crouch * S;
	P.ArmRaise = ArmRaise * S;
	P.Reach = Reach * S;
	P.BothHands = BothHands * S;
	P.Stretch = Stretch * S;
	return P;
}

FBabelCastPose FBabelCastPose::Lerp(const FBabelCastPose& A, const FBabelCastPose& B, float Alpha)
{
	FBabelCastPose P;
	P.Lean = FMath::Lerp(A.Lean, B.Lean, Alpha);
	P.Twist = FMath::Lerp(A.Twist, B.Twist, Alpha);
	P.Crouch = FMath::Lerp(A.Crouch, B.Crouch, Alpha);
	P.ArmRaise = FMath::Lerp(A.ArmRaise, B.ArmRaise, Alpha);
	P.Reach = FMath::Lerp(A.Reach, B.Reach, Alpha);
	P.BothHands = FMath::Lerp(A.BothHands, B.BothHands, Alpha);
	P.Stretch = FMath::Lerp(A.Stretch, B.Stretch, Alpha);
	return P;
}

namespace
{
	FBabelCastPose MakePose(float Lean, float Twist, float Crouch, float ArmRaise, float Reach, float BothHands, float Stretch)
	{
		FBabelCastPose P;
		P.Lean = Lean;
		P.Twist = Twist;
		P.Crouch = Crouch;
		P.ArmRaise = ArmRaise;
		P.Reach = Reach;
		P.BothHands = BothHands;
		P.Stretch = Stretch;
		return P;
	}
}

namespace BabelCast
{
	EBabelCastStyle DefaultStyle(EBabelArtKind Kind, EBabelWeaponFamily Family)
	{
		switch (Kind)
		{
		case EBabelArtKind::Burst:
			return (Family == EBabelWeaponFamily::Blades || Family == EBabelWeaponFamily::Polearms) ? EBabelCastStyle::Sweep : EBabelCastStyle::Slam;
		case EBabelArtKind::Wave:
			return Family == EBabelWeaponFamily::Focus ? EBabelCastStyle::Point : EBabelCastStyle::Slam;
		case EBabelArtKind::Thrust:
			return EBabelCastStyle::Thrust;
		case EBabelArtKind::Volley:
			switch (Family)
			{
			case EBabelWeaponFamily::Bows: return EBabelCastStyle::Draw;
			case EBabelWeaponFamily::Focus: return EBabelCastStyle::Point;
			case EBabelWeaponFamily::Instruments: return EBabelCastStyle::Channel;
			default: return EBabelCastStyle::Throw;
			}
		case EBabelArtKind::Dash:
			return Family == EBabelWeaponFamily::Natural || Family == EBabelWeaponFamily::Blunt ? EBabelCastStyle::Charge : EBabelCastStyle::Thrust;
		case EBabelArtKind::Nova:
			return Family == EBabelWeaponFamily::Natural || Family == EBabelWeaponFamily::Blunt ? EBabelCastStyle::Stomp : EBabelCastStyle::Channel;
		case EBabelArtKind::Leap:
			return EBabelCastStyle::Overhead;
		case EBabelArtKind::Blink:
			return EBabelCastStyle::Vanish;
		case EBabelArtKind::Warcry:
			return EBabelCastStyle::Roar;
		case EBabelArtKind::Zone:
			return Family == EBabelWeaponFamily::Cards || Family == EBabelWeaponFamily::Thrown ? EBabelCastStyle::Throw : EBabelCastStyle::Channel;
		default:
			return EBabelCastStyle::Slam;
		}
	}

	EBabelCastStyle Resolve(EBabelCastStyle Explicit, EBabelArtKind Kind, EBabelWeaponFamily Family)
	{
		return Explicit != EBabelCastStyle::Auto ? Explicit : DefaultStyle(Kind, Family);
	}

	//                                                   Lean  Twist Crouch Arm  Reach Both  Stretch
	FBabelCastPose WindupPose(EBabelCastStyle Style)
	{
		switch (Style)
		{
		case EBabelCastStyle::Overhead: return MakePose(-0.4f, 0.2f, 0.5f, 1.0f, 0.0f, 1.0f, 0.3f);
		case EBabelCastStyle::Slam:     return MakePose(-0.3f, 0.0f, 0.4f, 0.9f, 0.0f, 1.0f, 0.4f);
		case EBabelCastStyle::Sweep:    return MakePose(-0.1f, 1.0f, 0.5f, 0.4f, 0.2f, 0.5f, -0.1f);
		case EBabelCastStyle::Thrust:   return MakePose(-0.3f, 0.6f, 0.6f, 0.2f, 0.0f, 0.3f, -0.2f);
		case EBabelCastStyle::Throw:    return MakePose(-0.5f, 0.9f, 0.3f, 0.8f, 0.0f, 0.0f, 0.1f);
		case EBabelCastStyle::Draw:     return MakePose(-0.1f, 0.7f, 0.2f, 0.5f, 1.0f, 1.0f, 0.0f);
		case EBabelCastStyle::Point:    return MakePose(-0.2f, 0.4f, 0.2f, 0.4f, 0.3f, 0.0f, 0.0f);
		case EBabelCastStyle::Channel:  return MakePose(-0.2f, 0.0f, 0.3f, 0.7f, 0.2f, 1.0f, 0.2f);
		case EBabelCastStyle::Roar:     return MakePose(-0.6f, 0.0f, 0.4f, 0.3f, 0.0f, 1.0f, -0.3f);
		case EBabelCastStyle::Stomp:    return MakePose(-0.2f, 0.1f, 0.0f, 0.3f, 0.0f, 0.5f, 0.5f);
		case EBabelCastStyle::Vanish:   return MakePose(0.4f, 0.3f, 0.8f, 0.0f, 0.0f, 0.5f, -0.6f);
		case EBabelCastStyle::Charge:   return MakePose(0.5f, 0.3f, 0.6f, 0.1f, 0.0f, 0.3f, -0.3f);
		case EBabelCastStyle::Conjure:  return MakePose(0.1f, 0.2f, 0.5f, 0.3f, 0.1f, 1.0f, -0.3f);
		case EBabelCastStyle::Utter:    return MakePose(-0.6f, 0.3f, 0.1f, 0.6f, 0.0f, 0.3f, 0.6f);
		case EBabelCastStyle::Inscribe: return MakePose(0.5f, 0.6f, 0.9f, 0.0f, 0.6f, 0.0f, -0.6f);
		case EBabelCastStyle::Offering: return MakePose(-0.3f, -0.2f, 0.2f, 1.0f, 0.0f, 0.6f, 0.5f);
		default:                        return FBabelCastPose();
		}
	}

	FBabelCastPose ReleasePose(EBabelCastStyle Style)
	{
		switch (Style)
		{
		case EBabelCastStyle::Overhead: return MakePose(0.8f, -0.1f, 0.7f, 0.1f, 0.8f, 1.0f, -0.4f);
		case EBabelCastStyle::Slam:     return MakePose(0.9f, 0.0f, 0.9f, 0.0f, 0.5f, 1.0f, -0.6f);
		case EBabelCastStyle::Sweep:    return MakePose(0.2f, -1.0f, 0.4f, 0.3f, 0.9f, 0.5f, 0.1f);
		case EBabelCastStyle::Thrust:   return MakePose(0.7f, -0.4f, 0.4f, 0.3f, 1.0f, 0.3f, 0.3f);
		case EBabelCastStyle::Throw:    return MakePose(0.6f, -0.8f, 0.2f, 0.5f, 1.0f, 0.0f, 0.2f);
		case EBabelCastStyle::Draw:     return MakePose(0.1f, 0.2f, 0.2f, 0.5f, 1.0f, 0.4f, 0.2f);
		case EBabelCastStyle::Point:    return MakePose(0.3f, -0.2f, 0.1f, 0.5f, 1.0f, 0.0f, 0.1f);
		case EBabelCastStyle::Channel:  return MakePose(-0.1f, 0.0f, 0.1f, 1.0f, 0.6f, 1.0f, 0.4f);
		case EBabelCastStyle::Roar:     return MakePose(-0.5f, 0.0f, 0.1f, 0.8f, 0.0f, 1.0f, 0.6f);
		case EBabelCastStyle::Stomp:    return MakePose(0.3f, 0.0f, 0.6f, 0.2f, 0.0f, 0.5f, -0.5f);
		case EBabelCastStyle::Vanish:   return MakePose(0.0f, 0.0f, 0.2f, 0.0f, 0.6f, 0.0f, 0.5f);
		case EBabelCastStyle::Charge:   return MakePose(0.8f, 0.0f, 0.4f, 0.1f, 0.3f, 0.3f, 0.2f);
		case EBabelCastStyle::Conjure:  return MakePose(0.5f, -0.1f, 0.2f, 0.5f, 1.0f, 1.0f, 0.4f);
		case EBabelCastStyle::Utter:    return MakePose(0.6f, -0.4f, 0.2f, 0.4f, 1.0f, 0.0f, 0.1f);
		case EBabelCastStyle::Inscribe: return MakePose(0.9f, -0.5f, 1.0f, 0.0f, 0.3f, 0.6f, -0.8f);
		case EBabelCastStyle::Offering: return MakePose(0.8f, 0.1f, 0.7f, 0.0f, 0.6f, 0.6f, -0.5f);
		default:                        return FBabelCastPose();
		}
	}

	FBabelCastPose Evaluate(EBabelCastStyle Style, float Elapsed, float Windup, float Recovery, EBabelCastPhase& OutPhase)
	{
		const FBabelCastPose Neutral;
		const FBabelCastPose Wound = WindupPose(Style);
		const FBabelCastPose Released = ReleasePose(Style);
		Windup = FMath::Max(0.01f, Windup);
		Recovery = FMath::Max(0.01f, Recovery);

		if (Elapsed < 0.f)
		{
			OutPhase = EBabelCastPhase::None;
			return Neutral;
		}
		if (Elapsed < Windup)
		{
			// Ease in: slow to start, coiling fastest right before the release. That's anticipation.
			OutPhase = EBabelCastPhase::Windup;
			const float T = Elapsed / Windup;
			return FBabelCastPose::Lerp(Neutral, Wound, T * T * (3.f - 2.f * T) * 0.4f + T * T * 0.6f);
		}
		const float AfterWindup = Elapsed - Windup;
		if (AfterWindup < ReleaseTime)
		{
			// Snap through with 15% overshoot.
			OutPhase = EBabelCastPhase::Release;
			const float T = AfterWindup / ReleaseTime;
			const float Over = 1.f + 0.15f * FMath::Sin(T * PI);
			return FBabelCastPose::Lerp(Wound, Released, FMath::Min(T * Over, 1.15f));
		}
		const float AfterRelease = AfterWindup - ReleaseTime;
		if (AfterRelease < Recovery)
		{
			// Hold the follow-through a beat, then ease home.
			OutPhase = EBabelCastPhase::Recover;
			const float T = AfterRelease / Recovery;
			const float Hold = 0.3f;
			const float Back = T < Hold ? 0.f : FMath::InterpEaseInOut(0.f, 1.f, (T - Hold) / (1.f - Hold), 2.f);
			return FBabelCastPose::Lerp(Released, Neutral, Back);
		}
		OutPhase = EBabelCastPhase::None;
		return Neutral;
	}

	FString StyleName(EBabelCastStyle Style)
	{
		switch (Style)
		{
		case EBabelCastStyle::Overhead: return TEXT("overhead");
		case EBabelCastStyle::Slam: return TEXT("slam");
		case EBabelCastStyle::Sweep: return TEXT("sweep");
		case EBabelCastStyle::Thrust: return TEXT("thrust");
		case EBabelCastStyle::Throw: return TEXT("throw");
		case EBabelCastStyle::Draw: return TEXT("draw");
		case EBabelCastStyle::Point: return TEXT("point");
		case EBabelCastStyle::Channel: return TEXT("channel");
		case EBabelCastStyle::Roar: return TEXT("roar");
		case EBabelCastStyle::Stomp: return TEXT("stomp");
		case EBabelCastStyle::Vanish: return TEXT("vanish");
		case EBabelCastStyle::Charge: return TEXT("charge");
		case EBabelCastStyle::Conjure: return TEXT("conjure");
		case EBabelCastStyle::Utter: return TEXT("utter");
		case EBabelCastStyle::Inscribe: return TEXT("inscribe");
		case EBabelCastStyle::Offering: return TEXT("offering");
		default: return TEXT("auto");
		}
	}
}
