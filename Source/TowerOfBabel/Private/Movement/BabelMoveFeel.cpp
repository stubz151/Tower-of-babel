#include "Movement/BabelMoveFeel.h"

namespace BabelMoveFeel
{
	float DashProfile(float Alpha)
	{
		// 1.45 at the start, easing quadratically to 0.55 at the end: v(a) = 0.55 + 0.9 * (1 - a)^2.
		// Its mean over 0..1 is 0.55 + 0.9/3 = 0.85, so divide by that to keep the mean at exactly 1.
		const float A = FMath::Clamp(Alpha, 0.f, 1.f);
		const float Raw = 0.55f + 0.9f * FMath::Square(1.f - A);
		return Raw / 0.85f;
	}

	float DashExitSpeed(float SteerDot, float WalkSpeed, bool bBackstep)
	{
		const float Steer = FMath::Clamp(SteerDot, 0.f, 1.f);
		const float Carry = FMath::Lerp(0.15f, 1.1f, Steer * Steer); // only a real "same way" keeps the speed
		return WalkSpeed * Carry * (bBackstep ? 0.35f : 1.f);
	}

	float BankDegrees(float YawRateDegPerSec, float SpeedFrac, float MaxBank)
	{
		// 360 deg/s at full speed is a full bank; slow walking barely leans.
		const float Speed = FMath::Clamp(SpeedFrac, 0.f, 1.3f);
		return FMath::Clamp(YawRateDegPerSec / 360.f * Speed, -1.f, 1.f) * MaxBank;
	}

	bool IsSkid(float SpeedFracBefore, bool bStoppingOrPivoting)
	{
		return bStoppingOrPivoting && SpeedFracBefore >= 0.85f;
	}

	FVector LookAhead(const FVector& Velocity, float WalkSpeed, float MaxOffset)
	{
		const FVector Flat(Velocity.X, Velocity.Y, 0.f);
		const float Frac = WalkSpeed > 0.f ? FMath::Clamp(Flat.Size() / WalkSpeed, 0.f, 1.4f) / 1.4f : 0.f;
		return Flat.GetSafeNormal() * MaxOffset * Frac;
	}

	float ArmScale(float SpeedFrac)
	{
		// Only past a run: walking and fighting keep the frame tight.
		return 1.f + 0.08f * FMath::Clamp((SpeedFrac - 1.f) / 0.45f, 0.f, 1.f);
	}

	float DashPunch(int32 ChainIndex)
	{
		return 1.2f + 0.6f * FMath::Clamp(ChainIndex, 0, 3);
	}
}
