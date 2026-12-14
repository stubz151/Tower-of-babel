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

UAnimMontage* UBabelAnimSet::PickSkillMontage(FName SkillId, EBabelArtKind Kind, EBabelCastStyle Style) const
{
	if (const TObjectPtr<UAnimMontage>* Found = SkillOverrides.Find(SkillId))
	{
		if (*Found)
		{
			return Found->Get();
		}
	}
	if (Style != EBabelCastStyle::Auto)
	{
		if (const TObjectPtr<UAnimMontage>* Found = CastByStyle.Find(Style))
		{
			if (*Found)
			{
				return Found->Get();
			}
		}
	}
	if (const TObjectPtr<UAnimMontage>* Found = SkillByKind.Find(Kind))
	{
		return Found->Get();
	}
	return nullptr;
}
