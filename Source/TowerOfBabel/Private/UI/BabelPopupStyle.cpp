// Tower of Babel combat demo.

#include "UI/BabelPopupStyle.h"

namespace BabelPopups
{
	namespace
	{
		float PopupHash(int32 Seed, int32 Salt)
		{
			uint32 X = static_cast<uint32>(Seed) * 0x9E3779B1u ^ static_cast<uint32>(Salt) * 0x7FEB352Du;
			X ^= X >> 16; X *= 0x846CA68Bu; X ^= X >> 16;
			return static_cast<float>(X & 0xFFFFu) / 65535.f;
		}
	}

	float Lifetime(EBabelPopupStyle Style)
	{
		switch (Style)
		{
		case EBabelPopupStyle::Damage: return 0.95f;
		case EBabelPopupStyle::Crit:   return 1.3f;
		case EBabelPopupStyle::Kill:   return 1.2f;
		case EBabelPopupStyle::Taken:  return 0.9f;
		default:                       return 1.4f;
		}
	}

	float Scale(EBabelPopupStyle Style, float Magnitude, float Age)
	{
		float Base = 1.f;
		if (Style != EBabelPopupStyle::Text)
		{
			Base = 0.85f + FMath::Clamp(Magnitude / 40.f, 0.f, 1.f) * 0.65f; // 0.85 .. 1.5
		}
		if (Style == EBabelPopupStyle::Crit) { Base *= 1.3f; }
		if (Style == EBabelPopupStyle::Kill) { Base *= 1.15f; }
		if (Style == EBabelPopupStyle::Taken) { Base *= 0.9f; }
		// Pop: 1.8x on the first frames, snap under, settle.
		float Pop = 1.f;
		if (Age < 0.06f)
		{
			Pop = 1.8f;
		}
		else if (Age < 0.16f)
		{
			Pop = FMath::Lerp(1.8f, 0.92f, (Age - 0.06f) / 0.1f);
		}
		else if (Age < 0.26f)
		{
			Pop = FMath::Lerp(0.92f, 1.f, (Age - 0.16f) / 0.1f);
		}
		return Base * Pop;
	}

	FVector2D Offset(EBabelPopupStyle Style, int32 Seed, float Age)
	{
		const float T = FMath::Max(0.f, Age);
		const float Side = PopupHash(Seed, 1) < 0.5f ? -1.f : 1.f;
		const float Throw = FMath::Lerp(25.f, 75.f, PopupHash(Seed, 2));
		const float Lift = FMath::Lerp(70.f, 110.f, PopupHash(Seed, 3));
		// Sideways: fast at first, easing out. Up: decelerating arc (a thrown chip, not a balloon).
		const float X = Side * Throw * (1.f - FMath::Exp(-4.f * T));
		float Y = -Lift * (1.f - FMath::Exp(-3.5f * T)) + 25.f * T * T;
		if (Style == EBabelPopupStyle::Taken)
		{
			// Your own blood falls: down and toward the screen's left of the body.
			return FVector2D(-FMath::Abs(X) - 20.f, 30.f * (1.f - FMath::Exp(-3.f * T)) + 20.f);
		}
		if (Style == EBabelPopupStyle::Text)
		{
			return FVector2D(X * 0.3f, -45.f * T);
		}
		return FVector2D(X, Y);
	}

	float Alpha(EBabelPopupStyle Style, float Age)
	{
		const float Life = Lifetime(Style);
		const float FadeStart = Life * 0.66f;
		return FMath::Clamp(1.f - (Age - FadeStart) / (Life - FadeStart), 0.f, 1.f);
	}

	FVector2D Shiver(EBabelPopupStyle Style, int32 Seed, float Age)
	{
		if (Style != EBabelPopupStyle::Crit || Age >= 0.25f || Age < 0.f)
		{
			return FVector2D::ZeroVector;
		}
		const float Amp = 4.f * (1.f - Age / 0.25f);
		const int32 Frame = FMath::FloorToInt(Age * 60.f);
		return FVector2D((PopupHash(Seed + Frame, 7) - 0.5f) * 2.f * Amp, (PopupHash(Seed + Frame, 9) - 0.5f) * 2.f * Amp);
	}

	FString MultikillName(int32 Count)
	{
		switch (Count)
		{
		case 0:
		case 1:  return FString();
		case 2:  return TEXT("DOUBLE");
		case 3:  return TEXT("TRIPLE");
		case 4:  return TEXT("FOURFOLD");
		default: return TEXT("KILN-BREAKER");
		}
	}

	int32 MultikillGold(int32 Count)
	{
		return Count < 2 ? 0 : 5 * (Count - 1) * Count / 2 + 5; // 10, 20, 35, 55 ...
	}
}
