#include "Data/BabelConsumables.h"
#include "Combat/BabelStatusEffects.h"

#define LOCTEXT_NAMESPACE "BabelConsumables"

namespace
{
	using ConsKind = EBabelConsumableKind;
	using ConsRarity = EBabelRarity;

	FBabelConsumableDef& ConsumableEntry(TArray<FBabelConsumableDef>& L, FName Id, const FText& Name, const FText& Desc, ConsKind Kind, ConsRarity Rarity,
		int32 BasePrice, int32 PerFloor, int32 MaxStack, float Magnitude = 0.f)
	{
		FBabelConsumableDef& C = L.AddDefaulted_GetRef();
		C.Id = Id;
		C.Name = Name;
		C.Description = Desc;
		C.Kind = Kind;
		C.Rarity = Rarity;
		C.BasePrice = BasePrice;
		C.PerFloor = PerFloor;
		C.MaxStack = MaxStack;
		C.Magnitude = Magnitude;
		return C;
	}

	/** A bomb: an instant circle around you, no wind-up (you already paid for it). */
	FBabelWeaponArt ConsumableBurst(const FText& Name, float Radius, int32 Base, int32 Dice, int32 Sides, EBabelDamageType Type,
		const FBabelStatusApplication& Status, float Poise, float Knockback, float Linger = 0.f)
	{
		FBabelWeaponArt A;
		A.Name = Name;
		A.Kind = Linger > 0.f ? EBabelArtKind::Zone : EBabelArtKind::Burst;
		A.Shape.Shape = EBabelTelegraphShape::Circle;
		A.Shape.Radius = Radius;
		A.Hit.DisplayName = Name;
		A.Hit.BaseDamage = Base;
		A.Hit.DiceCount = Dice;
		A.Hit.DiceSides = Sides;
		A.Hit.DamageType = Type;
		A.Hit.ScalingStat = EBabelStat::Luck;
		A.Hit.OnHitStatus = Status;
		A.Hit.PoiseDamage = Poise;
		A.Hit.Knockback = Knockback;
		A.Hit.bUnblockable = true;
		A.Windup = 0.f;
		A.Recovery = 0.f;
		A.Cooldown = 0.f;
		A.StaminaCost = 0.f;
		A.LingerSeconds = Linger;
		return A;
	}

	FBabelMoveBuff ConsumableBuff(const FText& Label, float Duration)
	{
		FBabelMoveBuff B;
		B.Label = Label;
		B.Duration = Duration;
		return B;
	}

	TArray<FBabelConsumableDef> BuildConsumables()
	{
		TArray<FBabelConsumableDef> L;
		using D = EBabelDamageType;
		using St = EBabelStatus;

		// ---- Draughts: healing, the expensive necessity ----
		ConsumableEntry(L, "ClayDraught", LOCTEXT("ClayDraught", "Clay Draught"),
			LOCTEXT("ClayDraughtD", "Drink: restore 30% of your health."), ConsKind::Potion, ConsRarity::Common, 40, 6, 3, 0.3f);
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "KilnDraught", LOCTEXT("KilnDraught", "Kiln-Fired Draught"),
				LOCTEXT("KilnDraughtD", "Drink: restore 60% of your health and 40 stamina."), ConsKind::Potion, ConsRarity::Rare, 85, 10, 2, 0.6f);
			C.Buff.StaminaOnCast = 40.f;
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "HoneyedWine", LOCTEXT("HoneyedWine", "Honeyed Wine"),
				LOCTEXT("HoneyedWineD", "Drink: restore 15% of your health, then heal 10% of the damage you deal for 15s."), ConsKind::Potion, ConsRarity::Rare, 55, 6, 2, 0.15f);
			C.Buff = ConsumableBuff(LOCTEXT("HoneyedWineB", "Honeyed"), 15.f);
			C.Buff.LifestealPct = 10.f;
		}

		// ---- Elixirs: a short window of power ----
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "WhetstoneOil", LOCTEXT("WhetstoneOil", "Whetstone Oil"),
				LOCTEXT("WhetstoneOilD", "+3 damage on every hit for 30s."), ConsKind::Elixir, ConsRarity::Common, 50, 5, 2);
			C.Buff = ConsumableBuff(LOCTEXT("WhetstoneOilB", "Whetted"), 30.f);
			C.Buff.FlatDamage = 3;
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "LapisUnguent", LOCTEXT("LapisUnguent", "Lapis Unguent"),
				LOCTEXT("LapisUnguentD", "+30 armor, poise and ward for 30s."), ConsKind::Elixir, ConsRarity::Common, 50, 5, 2);
			C.Buff = ConsumableBuff(LOCTEXT("LapisUnguentB", "Anointed"), 30.f);
			C.Buff.DefenseBonus = 30.f;
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "GamblersTincture", LOCTEXT("GamblersTincture", "Gambler's Tincture"),
				LOCTEXT("GamblersTinctureD", "Crit on 18+ for 20s."), ConsKind::Elixir, ConsRarity::Rare, 65, 6, 2);
			C.Buff = ConsumableBuff(LOCTEXT("GamblersTinctureB", "Lucky streak"), 20.f);
			C.Buff.CritThresholdDrop = 2;
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "BullsBlood", LOCTEXT("BullsBlood", "Bull's Blood"),
				LOCTEXT("BullsBloodD", "Nothing staggers you for 8s, and a 40-point shield holds."), ConsKind::Elixir, ConsRarity::Rare, 75, 7, 1);
			C.Buff = ConsumableBuff(LOCTEXT("BullsBloodB", "Bull's blood"), 8.f);
			C.Buff.bHyperArmor = true;
			C.Buff.Shield = 40.f;
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "Quicksilver", LOCTEXT("Quicksilver", "Quicksilver"),
				LOCTEXT("QuicksilverD", "+25% speed for 15s and 50 stamina now."), ConsKind::Elixir, ConsRarity::Common, 45, 4, 2);
			C.Buff = ConsumableBuff(LOCTEXT("QuicksilverB", "Quicksilver"), 15.f);
			C.Buff.MoveSpeedScale = 1.25f;
			C.Buff.StaminaOnCast = 50.f;
		}
		ConsumableEntry(L, "WrathEmber", LOCTEXT("WrathEmber", "Wrath Ember"),
			LOCTEXT("WrathEmberD", "Swallow it: +50 Wrath."), ConsKind::Wrath, ConsRarity::Epic, 90, 8, 1, 50.f);

		// ---- Throws: an answer to a crowd ----
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "KilnFlask", LOCTEXT("KilnFlask", "Kiln Flask"),
				LOCTEXT("KilnFlaskD", "Smash it: fire in a wide circle, 8 + 2d6 mystical, burns twice, and the ground keeps burning 3s."), ConsKind::Throw, ConsRarity::Common, 60, 6, 2);
			C.Burst = ConsumableBurst(C.Name, 350.f, 8, 2, 6, D::Mystical, FBabelStatusApplication::Make(St::Burn, 1.f, 2), 20.f, 150.f, 3.f);
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "RimeSalts", LOCTEXT("RimeSalts", "Rime Salts"),
				LOCTEXT("RimeSaltsD", "Scatter them: 4 + 1d6 mystical in a wide circle and two stacks of chill."), ConsKind::Throw, ConsRarity::Common, 50, 5, 2);
			C.Burst = ConsumableBurst(C.Name, 400.f, 4, 1, 6, D::Mystical, FBabelStatusApplication::Make(St::Chill, 1.f, 2), 10.f, 50.f);
		}
		{
			FBabelConsumableDef& C = ConsumableEntry(L, "ThunderJar", LOCTEXT("ThunderJar", "Thunder Jar"),
				LOCTEXT("ThunderJarD", "Break it: 12 + 2d8 crushing around you, huge poise damage, throws everyone back."), ConsKind::Throw, ConsRarity::Rare, 75, 7, 1);
			C.Burst = ConsumableBurst(C.Name, 320.f, 12, 2, 8, D::Crushing, FBabelStatusApplication(), 60.f, 450.f);
		}

		// ---- The plume: insurance ----
		ConsumableEntry(L, "PhoenixPlume", LOCTEXT("PhoenixPlume", "Phoenix Plume"),
			LOCTEXT("PhoenixPlumeD", "Sits on your belt. The first time you'd die, it burns instead and you rise with 40% health."), ConsKind::Ward, ConsRarity::Legendary, 220, 15, 1, 0.4f);
		return L;
	}

	float ConsumableWeight(const FBabelConsumableDef& Def, int32 FloorIndex)
	{
		switch (Def.Rarity)
		{
		case ConsRarity::Common:    return 4.f;
		case ConsRarity::Rare:      return 2.f + 0.3f * FloorIndex;
		case ConsRarity::Epic:      return 0.6f + 0.2f * FloorIndex;
		case ConsRarity::Legendary: return FloorIndex >= 2 ? 0.5f : 0.f;
		}
		return 1.f;
	}
}

namespace BabelConsumables
{
	const TArray<FBabelConsumableDef>& All()
	{
		static const TArray<FBabelConsumableDef> List = BuildConsumables();
		return List;
	}

	const FBabelConsumableDef* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FBabelConsumableDef& C) { return C.Id == Id; });
	}

	int32 BeltSlots(int32 Dexterity)
	{
		return Dexterity >= 15 ? 4 : 3;
	}

	int32 Price(const FBabelConsumableDef& Def, int32 FloorIndex, int32 DraughtsBought)
	{
		const int32 F = FMath::Max(0, FloorIndex);
		return Def.BasePrice + Def.PerFloor * F + (Def.IsHealing() ? 8 * FMath::Max(0, DraughtsBought) : 0);
	}

	TArray<FName> RollStock(int32 Count, int32 FloorIndex, FRandomStream& Rng)
	{
		TArray<FName> Out;
		if (Count <= 0)
		{
			return Out;
		}
		// The Broker always has something to drink. Better draughts later.
		Out.Add(FloorIndex >= 3 && Rng.FRand() < 0.5f ? FName("KilnDraught") : FName("ClayDraught"));
		struct FCandidate { FName Id; float Weight; };
		TArray<FCandidate> Pool;
		for (const FBabelConsumableDef& C : All())
		{
			if (!Out.Contains(C.Id))
			{
				Pool.Add({ C.Id, ConsumableWeight(C, FloorIndex) });
			}
		}
		while (Out.Num() < Count && Pool.Num() > 0)
		{
			float Total = 0.f;
			for (const FCandidate& C : Pool) { Total += C.Weight; }
			if (Total <= 0.f)
			{
				break;
			}
			float Roll = Rng.FRandRange(0.f, Total);
			int32 Chosen = Pool.Num() - 1;
			for (int32 i = 0; i < Pool.Num(); ++i)
			{
				Roll -= Pool[i].Weight;
				if (Roll <= 0.f)
				{
					Chosen = i;
					break;
				}
			}
			Out.Add(Pool[Chosen].Id);
			Pool.RemoveAtSwap(Chosen);
		}
		return Out;
	}

	FName RollEliteDrop(int32 FloorIndex, FRandomStream& Rng)
	{
		if (Rng.FRand() >= 0.2f)
		{
			return NAME_None;
		}
		TArray<FName> Stock = RollStock(2, FloorIndex, Rng);
		// Half the time the draught, half the time whatever else came up.
		return Stock.Num() > 1 && Rng.FRand() < 0.5f ? Stock[1] : Stock[0];
	}
}

#undef LOCTEXT_NAMESPACE
