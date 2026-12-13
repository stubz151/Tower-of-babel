#include "Combat/BabelDice.h"

FString FBabelRollResult::Breakdown() const
{
	FString Text = Damage.Breakdown();
	if (bCrit)
	{
		Text += FString::Printf(TEXT("  CRIT %d"), D20);
	}
	if (Notes.Num())
	{
		Text += TEXT("  ") + FString::Join(Notes, TEXT(", "));
	}
	return Text;
}

namespace BabelDice
{
	float DefenseReduction(float Rating)
	{
		const float R = FMath::Max(0.f, Rating);
		return R / (R + 100.f);
	}

	float EffectiveHealth(float MaxHealth, float Rating)
	{
		return MaxHealth / FMath::Max(0.05f, 1.f - DefenseReduction(Rating));
	}

	float CritChance(int32 CritThreshold)
	{
		const int32 Faces = FMath::Clamp(21 - CritThreshold, 0, 20);
		return Faces / 20.f;
	}

	namespace
	{
		int32 RollDie(int32 Sides, FRandomStream& Rng)
		{
			return Rng.RandRange(1, FMath::Max(2, Sides));
		}

		/** Rolls one weapon die with the dice augments applied. Returns the die's contribution and appends notes. */
		int32 RollWeaponDie(int32 Sides, const FBabelRollContext& Ctx, FRandomStream& Rng, FBabelRollResult& Out, int32& OutFace)
		{
			if (Ctx.bForceMax)
			{
				OutFace = Sides;
				return Sides;
			}

			int32 Face = RollDie(Sides, Rng);

			// Second Chance: reroll a 5 once.
			if (Ctx.bSecondChance && Face == 5)
			{
				const int32 Rerolled = RollDie(Sides, Rng);
				Out.Notes.Add(FString::Printf(TEXT("5->%d"), Rerolled));
				Face = Rerolled;
			}

			// Heavy Hand: heavy attack dice can't go below 3.
			if (Ctx.bHeavyHand && Ctx.bHeavyAttack && Face < 3)
			{
				Out.Notes.Add(FString::Printf(TEXT("%d->3 heavy hand"), Face));
				Face = 3;
			}

			// Weighted Dice: swingy weapons can't roll below half their max.
			const int32 Half = FMath::Max(1, Sides / 2);
			if (Ctx.bWeightedDice && Ctx.bSwingyWeapon && Face < Half)
			{
				Out.Notes.Add(FString::Printf(TEXT("%d->%d weighted"), Face, Half));
				Face = Half;
			}

			if (Face == 1)
			{
				Out.bRolledOne = true;
			}

			int32 Total = Face;

			// Loaded Die: a 6 adds +1 (a flat +1, as the design doc decided).
			if (Ctx.bLoadedDie && Face == 6)
			{
				Total += 1;
				Out.Notes.Add(TEXT("6! +1"));
			}

			// Sixes Explode: each 6 rolls another die and adds it, chaining. Capped so it can't run away.
			if (Ctx.bSixesExplode && Face == 6)
			{
				int32 Chain = 0;
				int32 Next = 6;
				while (Next == 6 && Chain < 4)
				{
					Next = RollDie(Sides, Rng);
					Total += Next;
					++Chain;
					Out.Notes.Add(FString::Printf(TEXT("explode +%d"), Next));
				}
			}

			OutFace = Face;
			return Total;
		}

		/** One complete pass of the weapon dice. */
		int32 RollWeaponDice(const FBabelAttack& Attack, const FBabelRollContext& Ctx, FRandomStream& Rng, FBabelRollResult& Out, TArray<int32>& OutFaces)
		{
			int32 Sum = 0;
			OutFaces.Reset();
			for (int32 i = 0; i < Attack.DiceCount; ++i)
			{
				int32 Face = 0;
				Sum += RollWeaponDie(Attack.DiceSides, Ctx, Rng, Out, Face);
				OutFaces.Add(Face);
			}
			return Sum;
		}
	}

	FBabelRollResult RollAttack(const FBabelAttack& Attack, const FBabelStats& AttackerStats, const FBabelRollContext& Ctx, FRandomStream& Rng)
	{
		FBabelRollResult Out;
		FBabelDamageResult& R = Out.Damage;
		R.Base = Attack.BaseDamage;
		R.Type = Attack.DamageType;
		R.StatBonus = FBabelStats::Modifier(AttackerStats.Get(Attack.ScalingStat));

		// Weapon dice (twice for Brutal Rolls, keep the higher).
		TArray<int32> Faces;
		int32 DiceTotal = RollWeaponDice(Attack, Ctx, Rng, Out, Faces);
		if (Ctx.bBrutalRolls && !Ctx.bForceMax)
		{
			FBabelRollResult Scratch;
			TArray<int32> SecondFaces;
			const int32 Second = RollWeaponDice(Attack, Ctx, Rng, Scratch, SecondFaces);
			if (Second > DiceTotal)
			{
				Out.Notes.Add(FString::Printf(TEXT("brutal %d>%d"), Second, DiceTotal));
				DiceTotal = Second;
				Faces = SecondFaces;
				Out.Notes.Append(Scratch.Notes);
				Out.bRolledOne = Scratch.bRolledOne;
			}
		}
		R.Rolls = Faces;

		// Extra dice from augments and sets.
		int32 ExtraTotal = 0;
		for (int32 i = 0; i < Ctx.ExtraDiceSides.Num(); ++i)
		{
			const int32 Sides = Ctx.ExtraDiceSides[i];
			const int32 Face = Ctx.bForceMax ? Sides : RollDie(Sides, Rng);
			ExtraTotal += Face;
			const FString Label = Ctx.ExtraDiceLabels.IsValidIndex(i) ? Ctx.ExtraDiceLabels[i] : FString();
			Out.Notes.Add(FString::Printf(TEXT("%s +%d"), Label.IsEmpty() ? *FString::Printf(TEXT("d%d"), Sides) : *Label, Face));
		}

		// The extras roll into StatBonus-like flat terms so the basic breakdown still reads (base + [dice] + bonus).
		const int32 Flat = R.StatBonus + Ctx.ProficiencyBonus + Ctx.FlatBonus + ExtraTotal;
		const int32 Raw = FMath::Max(0, R.Base + DiceTotal + Flat);
		R.StatBonus = Flat;
		R.Raw = Raw;

		// Hidden d20: crit on threshold or above.
		Out.D20 = RollDie(20, Rng);
		Out.bCrit = Out.D20 >= FMath::Clamp(Ctx.CritThreshold, 2, 20);

		float Multiplier = FMath::Max(0.f, Ctx.Multiplier);
		if (Out.bCrit)
		{
			Multiplier *= Ctx.CritMultiplier;
		}
		R.Multiplier = Multiplier;

		const float Reduction = DefenseReduction(Ctx.DefenseRating);
		const float BeforeDefense = Raw * Multiplier;
		R.Final = FMath::Max(1, FMath::RoundToInt(BeforeDefense * (1.f - Reduction)));
		Out.Mitigated = FMath::Max(0, FMath::RoundToInt(BeforeDefense) - R.Final);
		return Out;
	}

	float AverageHit(const FBabelAttack& Attack, const FBabelStats& AttackerStats, int32 ProficiencyBonus, int32 FlatBonus, float InCritChance)
	{
		const float DiceAvg = Attack.DiceCount * (Attack.DiceSides + 1) * 0.5f;
		const float Raw = FMath::Max(0.f, Attack.BaseDamage + DiceAvg + FBabelStats::Modifier(AttackerStats.Get(Attack.ScalingStat)) + ProficiencyBonus + FlatBonus);
		return Raw * (1.f + InCritChance * 0.5f);
	}
}
