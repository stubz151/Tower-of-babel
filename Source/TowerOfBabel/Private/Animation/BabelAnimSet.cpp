#include "Animation/BabelAnimSet.h"

#include "Animation/AnimMontage.h"

UAnimMontage* UBabelAnimSet::PickHitReact(float AngleDegrees) const
{
	const float A = FRotator::NormalizeAxis(AngleDegrees);
	UAnimMontage* Pick = nullptr;
	if (FMath::Abs(A) <= 45.f)
	{
		Pick = HitReactFront;
	}
	else if (FMath::Abs(A) >= 135.f)
	{
		Pick = HitReactBack;
	}
	else if (A > 0.f)
	{
		Pick = HitReactRight;
	}
	else
	{
		Pick = HitReactLeft;
	}
	return Pick ? Pick : HitReactFront.Get();
}
