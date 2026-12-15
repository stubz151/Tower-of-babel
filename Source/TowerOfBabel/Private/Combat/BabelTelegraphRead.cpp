#include "Combat/BabelTelegraphRead.h"

#include "Combat/BabelTelegraphActor.h"

namespace BabelTelegraphRead
{
	FLinearColor StyleColor(EBabelTelegraphStyle Style)
	{
		switch (Style)
		{
		case EBabelTelegraphStyle::Danger:      return FLinearColor(1.f, 0.05f, 0.08f);  // blood red, a touch toward crimson
		case EBabelTelegraphStyle::Unblockable: return FLinearColor(1.f, 0.78f, 0.05f);  // amber-gold: far from red, far from ember floor
		case EBabelTelegraphStyle::Ally:        return FLinearColor(0.25f, 0.6f, 1.f);
		case EBabelTelegraphStyle::Spawn:       return FLinearColor(0.6f, 0.25f, 1.f);
		case EBabelTelegraphStyle::Aim:         return FLinearColor(1.f, 0.9f, 0.75f);
		default:                                return FLinearColor::Red;
		}
	}

	float HueGap(const FLinearColor& A, const FLinearColor& B)
	{
		const float HA = A.LinearRGBToHSV().R;
		const float HB = B.LinearRGBToHSV().R;
		const float D = FMath::Abs(HA - HB);
		return FMath::Min(D, 360.f - D);
	}

	float EffectiveTrackFraction(float TrackFraction, float TelegraphSeconds)
	{
		if (TelegraphSeconds <= 0.f)
		{
			return 0.f;
		}
		const float Latest = 1.f - MinCommitWindow / TelegraphSeconds;
		return FMath::Clamp(FMath::Min(TrackFraction, Latest), 0.f, 1.f);
	}

	float OutlineBrightness(EBabelTelegraphStyle Style, bool bLocked, float Time)
	{
		const float Base = bLocked ? 1.f : 0.35f;
		if (Style == EBabelTelegraphStyle::Unblockable)
		{
			// 5 Hz pulse between 55% and 100% of the base: readable without colour.
			return Base * (0.775f + 0.225f * FMath::Sin(Time * 2.f * PI * 5.f));
		}
		return Base;
	}

	FLinearColor FillColor(const FLinearColor& Base, float Alpha)
	{
		const float Start = 1.f - NowShare;
		if (Alpha <= Start)
		{
			return Base;
		}
		return FLinearColor::LerpUsingHSV(Base, FLinearColor::White, FMath::Clamp((Alpha - Start) / NowShare, 0.f, 1.f) * 0.7f);
	}

	bool IsHarmful(EBabelTelegraphStyle Style)
	{
		return Style == EBabelTelegraphStyle::Danger || Style == EBabelTelegraphStyle::Unblockable;
	}

	bool EdgeArrow(const FVector2D& Screen, const FVector2D& Size, float Margin, FVector2D& OutPos, float& OutAngle)
	{
		if (Screen.X >= 0.f && Screen.X <= Size.X && Screen.Y >= 0.f && Screen.Y <= Size.Y)
		{
			return false;
		}
		const FVector2D Center = Size * 0.5f;
		const FVector2D Dir = (Screen - Center).GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			return false;
		}
		// Walk from the centre toward the point until the inset rectangle's edge.
		const FVector2D Half = Center - FVector2D(Margin, Margin);
		const float ScaleX = FMath::Abs(Dir.X) > KINDA_SMALL_NUMBER ? Half.X / FMath::Abs(Dir.X) : BIG_NUMBER;
		const float ScaleY = FMath::Abs(Dir.Y) > KINDA_SMALL_NUMBER ? Half.Y / FMath::Abs(Dir.Y) : BIG_NUMBER;
		OutPos = Center + Dir * FMath::Min(ScaleX, ScaleY);
		OutAngle = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		return true;
	}
}
