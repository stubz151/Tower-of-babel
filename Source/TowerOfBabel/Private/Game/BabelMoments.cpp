// Tower of Babel combat demo.

#include "Game/BabelMoments.h"
#include "GameFramework/Actor.h"

bool FBabelMomentState::IsActive(float RealNow) const
{
	return Kind != EBabelMoment::None && Elapsed(RealNow) >= 0.f && Elapsed(RealNow) < BabelMoments::Duration(Kind);
}

namespace BabelMoments
{
	float EaseInOut(float X)
	{
		const float T = FMath::Clamp(X, 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}

	float EaseOutCubic(float X)
	{
		const float T = 1.f - FMath::Clamp(X, 0.f, 1.f);
		return 1.f - T * T * T;
	}

	namespace
	{
		/** 0 -> 1 over In seconds, hold, 1 -> 0 over the last Out seconds of Total. */
		float MomentEnvelope(float T, float In, float Out, float Total)
		{
			if (T < 0.f || T >= Total)
			{
				return 0.f;
			}
			const float Up = In > 0.f ? EaseInOut(T / In) : 1.f;
			const float Down = Out > 0.f ? EaseInOut((Total - T) / Out) : 1.f;
			return FMath::Min(Up, Down);
		}
	}

	float Duration(EBabelMoment Kind)
	{
		switch (Kind)
		{
		case EBabelMoment::FloorIntro:    return 3.4f;
		case EBabelMoment::WaveClear:     return 1.5f;
		case EBabelMoment::RivalEntrance: return 3.0f;
		case EBabelMoment::FinishingBlow: return 2.2f;
		case EBabelMoment::Fallen:        return 2.6f;
		case EBabelMoment::Victory:       return 3.0f;
		default:                          return 0.f;
		}
	}

	float Letterbox(EBabelMoment Kind, float T)
	{
		const float D = Duration(Kind);
		switch (Kind)
		{
		case EBabelMoment::FloorIntro:
		case EBabelMoment::RivalEntrance: return MomentEnvelope(T, 0.35f, 0.6f, D);
		case EBabelMoment::FinishingBlow: return 0.7f * MomentEnvelope(T, 0.15f, 0.7f, D);
		case EBabelMoment::Fallen:        return T >= 0.f ? EaseInOut(T / 1.2f) : 0.f; // stays down under the run summary
		default:                          return 0.f;
		}
	}

	float TitleAlpha(EBabelMoment Kind, float T)
	{
		const float D = Duration(Kind);
		switch (Kind)
		{
		case EBabelMoment::FloorIntro:    return MomentEnvelope(T - 0.5f, 0.5f, 0.7f, D - 0.5f);
		case EBabelMoment::RivalEntrance: return MomentEnvelope(T - 0.4f, 0.3f, 0.6f, D - 0.4f);
		case EBabelMoment::WaveClear:     return MomentEnvelope(T - 0.15f, 0.08f, 0.5f, D - 0.15f);
		default:                          return 0.f;
		}
	}

	float ArmScale(EBabelMoment Kind, float T)
	{
		const float D = Duration(Kind);
		switch (Kind)
		{
		case EBabelMoment::FloorIntro:
			// From high above the floor, settling into the fight view.
			return FMath::Lerp(1.75f, 1.f, EaseOutCubic(T / (D * 0.85f)));
		case EBabelMoment::WaveClear:     return 1.f - 0.12f * MomentEnvelope(T, 0.12f, 0.8f, D);
		case EBabelMoment::RivalEntrance: return 1.f - 0.15f * MomentEnvelope(T, 0.6f, 0.8f, D);
		case EBabelMoment::FinishingBlow: return 1.f - 0.3f * MomentEnvelope(T, 0.1f, 0.9f, D);
		case EBabelMoment::Fallen:        return 1.f - 0.25f * EaseInOut(T / D);
		case EBabelMoment::Victory:       return 1.f + 0.12f * MomentEnvelope(T, 1.2f, 1.f, D);
		default:                          return 1.f;
		}
	}

	float FocusPull(EBabelMoment Kind, float T)
	{
		const float D = Duration(Kind);
		switch (Kind)
		{
		case EBabelMoment::RivalEntrance: return 0.55f * MomentEnvelope(T, 0.6f, 0.9f, D);
		case EBabelMoment::FinishingBlow: return 0.5f * MomentEnvelope(T, 0.1f, 0.9f, D);
		case EBabelMoment::WaveClear:     return 0.3f * MomentEnvelope(T, 0.12f, 0.8f, D);
		default:                          return 0.f;
		}
	}

	float Dilation(EBabelMoment Kind, float T)
	{
		if (T < 0.f || T >= Duration(Kind))
		{
			return 1.f;
		}
		switch (Kind)
		{
		case EBabelMoment::WaveClear:
			// A beat of slow motion on the last body, then back to speed before the stamp fades.
			return T < 0.35f ? 0.22f : FMath::Lerp(0.22f, 1.f, EaseInOut((T - 0.35f) / 0.35f));
		case EBabelMoment::FinishingBlow:
			return T < 0.9f ? 0.1f : FMath::Lerp(0.1f, 1.f, EaseInOut((T - 0.9f) / 0.8f));
		case EBabelMoment::Fallen:
			return T < 1.4f ? 0.3f : FMath::Lerp(0.3f, 1.f, EaseInOut((T - 1.4f) / 0.8f));
		default:
			return 1.f;
		}
	}

	float Saturation(EBabelMoment Kind, float T)
	{
		switch (Kind)
		{
		case EBabelMoment::Fallen:        return T >= 0.f ? FMath::Lerp(1.f, 0.12f, EaseInOut(T / 1.6f)) : 1.f;
		case EBabelMoment::FinishingBlow: return 1.f - 0.25f * MomentEnvelope(T, 0.1f, 0.9f, Duration(Kind));
		case EBabelMoment::Victory:       return 1.f + 0.15f * MomentEnvelope(T, 0.8f, 1.f, Duration(Kind));
		default:                          return 1.f;
		}
	}

	float GoldFlush(EBabelMoment Kind, float T)
	{
		return Kind == EBabelMoment::Victory ? MomentEnvelope(T, 0.8f, 1.2f, Duration(Kind)) : 0.f;
	}

	bool LocksInput(EBabelMoment Kind, float T)
	{
		switch (Kind)
		{
		case EBabelMoment::FloorIntro:    return T >= 0.f && T < 1.4f;
		case EBabelMoment::RivalEntrance: return T >= 0.f && T < 1.6f;
		default:                          return false;
		}
	}

	float StampScale(float T)
	{
		// 1.7x on the first frame, settling to 1 in 0.18 s with a slight undershoot.
		if (T <= 0.f)
		{
			return 1.7f;
		}
		if (T < 0.18f)
		{
			return FMath::Lerp(1.7f, 0.94f, EaseOutCubic(T / 0.18f));
		}
		return FMath::Lerp(0.94f, 1.f, EaseInOut((T - 0.18f) / 0.12f));
	}
}
