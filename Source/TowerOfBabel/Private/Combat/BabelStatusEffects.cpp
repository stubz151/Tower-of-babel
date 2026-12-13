#include "Combat/BabelStatusEffects.h"

const FBabelStatusSet::FRule& FBabelStatusSet::Rule(EBabelStatus Status)
{
	static const FRule Rules[Num] = {
		/* None   */ { 0, 0.f },
		/* Burn   */ { 3, 3.f },
		/* Chill  */ { 1, 2.5f },
		/* Sunder */ { 3, 6.f },
		/* Bleed  */ { BleedBurstStacks, 5.f },
	};
	const int32 Index = FMath::Clamp(static_cast<int32>(Status), 0, Num - 1);
	return Rules[Index];
}

bool FBabelStatusSet::Apply(EBabelStatus Status, int32 InStacks)
{
	if (Status == EBabelStatus::None || Status == EBabelStatus::Count || InStacks <= 0)
	{
		return false;
	}
	const int32 I = static_cast<int32>(Status);
	const FRule& R = Rule(Status);

	if (Status == EBabelStatus::Burn && Stacks[I] == 0)
	{
		// First burn ticks half an interval in, so a single application always deals something.
		BurnTickTimer = BurnTickInterval * 0.5f;
	}

	Stacks[I] = FMath::Min(R.MaxStacks, Stacks[I] + InStacks);
	TimeLeft[I] = R.Duration;

	if (Status == EBabelStatus::Bleed && Stacks[I] >= BleedBurstStacks)
	{
		Stacks[I] = 0;
		TimeLeft[I] = 0.f;
		return true;
	}
	return false;
}

FBabelStatusTickResult FBabelStatusSet::Tick(float DeltaSeconds)
{
	FBabelStatusTickResult Result;
	if (DeltaSeconds <= 0.f)
	{
		return Result;
	}

	const int32 BurnIndex = static_cast<int32>(EBabelStatus::Burn);
	if (Stacks[BurnIndex] > 0)
	{
		BurnTickTimer -= DeltaSeconds;
		// A long frame can owe several ticks (capped, so a hitch can't dump a whole burn at once).
		int32 Ticks = 0;
		while (BurnTickTimer <= 0.f && Ticks < 8)
		{
			++Ticks;
			BurnTickTimer += BurnTickInterval;
		}
		Result.BurnDamage = Ticks * Stacks[BurnIndex] * BurnDamagePerStack;
	}

	for (int32 I = 1; I < Num; ++I)
	{
		if (Stacks[I] > 0)
		{
			TimeLeft[I] -= DeltaSeconds;
			if (TimeLeft[I] <= 0.f)
			{
				Stacks[I] = 0;
				TimeLeft[I] = 0.f;
			}
		}
	}
	return Result;
}

void FBabelStatusSet::Clear(EBabelStatus Status)
{
	const int32 I = static_cast<int32>(Status);
	if (I > 0 && I < Num)
	{
		Stacks[I] = 0;
		TimeLeft[I] = 0.f;
	}
}

void FBabelStatusSet::ClearAll()
{
	for (int32 I = 0; I < Num; ++I)
	{
		Stacks[I] = 0;
		TimeLeft[I] = 0.f;
	}
	BurnTickTimer = 0.f;
}

int32 FBabelStatusSet::GetStacks(EBabelStatus Status) const
{
	const int32 I = static_cast<int32>(Status);
	return I > 0 && I < Num ? Stacks[I] : 0;
}

float FBabelStatusSet::GetTimeLeft(EBabelStatus Status) const
{
	const int32 I = static_cast<int32>(Status);
	return I > 0 && I < Num ? TimeLeft[I] : 0.f;
}

int32 FBabelStatusSet::NumActive() const
{
	int32 Count = 0;
	for (int32 I = 1; I < Num; ++I)
	{
		Count += Stacks[I] > 0 ? 1 : 0;
	}
	return Count;
}

FString FBabelStatusSet::Name(EBabelStatus Status)
{
	switch (Status)
	{
	case EBabelStatus::Burn:   return TEXT("BURN");
	case EBabelStatus::Chill:  return TEXT("CHILL");
	case EBabelStatus::Sunder: return TEXT("SUNDER");
	case EBabelStatus::Bleed:  return TEXT("BLEED");
	default:                   return FString();
	}
}

FString FBabelStatusSet::Describe() const
{
	FString Out;
	for (int32 I = 1; I < Num; ++I)
	{
		if (Stacks[I] <= 0)
		{
			continue;
		}
		if (!Out.IsEmpty())
		{
			Out += TEXT("  ");
		}
		Out += Name(static_cast<EBabelStatus>(I));
		if (Rule(static_cast<EBabelStatus>(I)).MaxStacks > 1)
		{
			Out += FString::Printf(TEXT(" x%d"), Stacks[I]);
		}
	}
	return Out;
}
