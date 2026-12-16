#include "Data/BabelLoot.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelEconomyCatalog.h"

#define LOCTEXT_NAMESPACE "BabelLoot"

namespace
{
	using LootFx = EBabelAugmentEffect;
	using LootStat = EBabelStat;
	using LootSlotT = EBabelGearSlot;
	using LootRarity = EBabelRarity;

	constexpr uint16 LootWeapon = BabelLoot::SlotBit(LootSlotT::MainHand);
	constexpr uint16 LootOff = BabelLoot::SlotBit(LootSlotT::OffHand);
	constexpr uint16 LootHead = BabelLoot::SlotBit(LootSlotT::Head);
	constexpr uint16 LootChest = BabelLoot::SlotBit(LootSlotT::Chest);
	constexpr uint16 LootHands = BabelLoot::SlotBit(LootSlotT::Hands);
	constexpr uint16 LootFeet = BabelLoot::SlotBit(LootSlotT::Feet);
	constexpr uint16 LootJewel = BabelLoot::SlotBit(LootSlotT::Relic) | BabelLoot::SlotBit(LootSlotT::Trinket1) | BabelLoot::SlotBit(LootSlotT::Trinket2);
	constexpr uint16 LootArmor = LootOff | LootHead | LootChest | LootHands | LootFeet;
	constexpr uint16 LootAny = 0xFFFF;

	void LootAffix(TArray<FBabelAffixDef>& L, FName Id, const FText& Name, bool bPrefix, LootFx Effect, float Min, float Max, float Growth,
		uint16 Mask, LootStat Affinity, LootRarity MinRarity = LootRarity::Rare, float Weight = 1.f, LootStat Stat = LootStat::Strength)
	{
		FBabelAffixDef& A = L.AddDefaulted_GetRef();
		A.Id = Id;
		A.Name = Name;
		A.bPrefix = bPrefix;
		A.Effect = Effect;
		A.Stat = Stat;
		A.Min = Min;
		A.Max = Max;
		A.Growth = Growth;
		A.SlotMask = Mask;
		A.Affinity = Affinity;
		A.MinRarity = MinRarity;
		A.Weight = Weight;
	}

	TArray<FBabelAffixDef> BuildLootAffixes()
	{
		TArray<FBabelAffixDef> L;
		// ---- Prefixes: what the item is made of ----
		LootAffix(L, "Mighty", LOCTEXT("Mighty", "Mighty"), true, LootFx::StatBoost, 1, 1, 0, LootAny, LootStat::Strength, LootRarity::Rare, 1.2f, LootStat::Strength);
		LootAffix(L, "Nimble", LOCTEXT("Nimble", "Nimble"), true, LootFx::StatBoost, 1, 1, 0, LootAny, LootStat::Dexterity, LootRarity::Rare, 1.2f, LootStat::Dexterity);
		LootAffix(L, "Learned", LOCTEXT("Learned", "Learned"), true, LootFx::StatBoost, 1, 1, 0, LootAny, LootStat::Intelligence, LootRarity::Rare, 1.2f, LootStat::Intelligence);
		LootAffix(L, "Fortunate", LOCTEXT("Fortunate", "Fortunate"), true, LootFx::StatBoost, 1, 1, 0, LootAny, LootStat::Luck, LootRarity::Rare, 1.2f, LootStat::Luck);
		LootAffix(L, "Bronzed", LOCTEXT("Bronzed", "Bronzed"), true, LootFx::IronSkin, 6, 10, 0.12f, LootArmor, LootStat::Strength);
		LootAffix(L, "LapisInlaid", LOCTEXT("LapisInlaid", "Lapis-inlaid"), true, LootFx::RuneWard, 6, 10, 0.12f, LootArmor | LootJewel, LootStat::Intelligence);
		LootAffix(L, "Rooted", LOCTEXT("Rooted", "Rooted"), true, LootFx::StoneStance, 6, 10, 0.12f, LootArmor, LootStat::Strength);
		LootAffix(L, "Hale", LOCTEXT("Hale", "Hale"), true, LootFx::Vigor, 10, 18, 0.12f, LootAny, LootStat::Strength, LootRarity::Rare, 1.3f);
		LootAffix(L, "Searing", LOCTEXT("Searing", "Searing"), true, LootFx::Kindling, 8, 14, 0.06f, LootWeapon | LootHands, LootStat::Intelligence);
		LootAffix(L, "Rimed", LOCTEXT("Rimed", "Rimed"), true, LootFx::Frostbite, 8, 14, 0.06f, LootWeapon | LootHands, LootStat::Intelligence);
		LootAffix(L, "Serrated", LOCTEXT("Serrated", "Serrated"), true, LootFx::Hemorrhage, 8, 14, 0.06f, LootWeapon | LootHands, LootStat::Dexterity);
		LootAffix(L, "Cleaving", LOCTEXT("Cleaving", "Cleaving"), true, LootFx::Cleave, 15, 25, 0.05f, LootWeapon, LootStat::Strength);
		LootAffix(L, "Thundering", LOCTEXT("Thundering", "Thundering"), true, LootFx::Bash, 5, 9, 0.05f, LootWeapon | LootHands, LootStat::Strength);

		// ---- Suffixes: who it was made for ----
		LootAffix(L, "OfTheLeech", LOCTEXT("OfTheLeech", "of the Leech"), false, LootFx::Lifesteal, 2, 4, 0.08f, LootWeapon | LootJewel, LootStat::Dexterity);
		LootAffix(L, "OfThorns", LOCTEXT("OfThorns", "of Thorns"), false, LootFx::Thorns, 2, 4, 0.12f, LootArmor, LootStat::Strength);
		LootAffix(L, "OfTheHare", LOCTEXT("OfTheHare", "of the Hare"), false, LootFx::Swiftness, 4, 7, 0.04f, LootFeet | LootJewel, LootStat::Dexterity);
		LootAffix(L, "OfSecondBreath", LOCTEXT("OfSecondBreath", "of Second Breath"), false, LootFx::SecondWind, 8, 14, 0.06f, LootChest | LootFeet, LootStat::Dexterity);
		LootAffix(L, "OfTheScholar", LOCTEXT("OfTheScholar", "of the Scholar"), false, LootFx::ArtMastery, 5, 9, 0.05f, LootHead | LootOff | LootJewel, LootStat::Intelligence);
		LootAffix(L, "OfTheWellspring", LOCTEXT("OfTheWellspring", "of the Wellspring"), false, LootFx::Wellspring, 6, 10, 0.05f, LootHead | LootChest | LootJewel, LootStat::Intelligence);
		LootAffix(L, "OfTheCoin", LOCTEXT("OfTheCoin", "of the Coin"), false, LootFx::GoldFind, 10, 18, 0.05f, LootHands | LootJewel, LootStat::Luck);
		LootAffix(L, "OfWrath", LOCTEXT("OfWrath", "of Wrath"), false, LootFx::WrathGain, 8, 14, 0.05f, LootAny, LootStat::Strength, LootRarity::Rare, 0.8f);
		LootAffix(L, "OfTheKeenEye", LOCTEXT("OfTheKeenEye", "of the Keen Eye"), false, LootFx::KeenEdge, 1, 1, 0, LootWeapon | LootJewel, LootStat::Luck, LootRarity::Epic, 0.6f);
		LootAffix(L, "OfTheHeadsman", LOCTEXT("OfTheHeadsman", "of the Headsman"), false, LootFx::Executioner, 1, 1, 0, LootWeapon, LootStat::Strength, LootRarity::Epic, 0.7f);
		LootAffix(L, "OfRipostes", LOCTEXT("OfRipostes", "of Ripostes"), false, LootFx::Riposteur, 15, 25, 0.05f, LootWeapon | LootOff, LootStat::Dexterity);
		LootAffix(L, "OfForesight", LOCTEXT("OfForesight", "of Foresight"), false, LootFx::Foresight, 8, 14, 0.04f, LootHead, LootStat::Luck);
		LootAffix(L, "OfTheBounty", LOCTEXT("OfTheBounty", "of the Bounty"), false, LootFx::Bounty, 1, 2, 0.1f, LootJewel, LootStat::Luck);
		LootAffix(L, "OfEchoes", LOCTEXT("OfEchoes", "of Echoes"), false, LootFx::RuneResonance, 1, 2, 0.1f, LootOff | LootJewel, LootStat::Intelligence, LootRarity::Epic);
		return L;
	}

	FBabelPassive LootP(LootFx Effect, float Magnitude, LootStat Stat = LootStat::Strength) { return FBabelPassive::Make(Effect, Magnitude, Stat); }

	void LootPower(TArray<FBabelLegendaryPower>& L, FName Id, const FText& Name, const FText& Desc, std::initializer_list<FBabelPassive> Passives,
		uint16 Mask, const FBabelStatRequirement& Req, EBabelForce Force)
	{
		FBabelLegendaryPower& P = L.AddDefaulted_GetRef();
		P.Id = Id;
		P.Name = Name;
		P.Description = Desc;
		P.Passives = TArray<FBabelPassive>(Passives);
		P.SlotMask = Mask;
		P.Requirement = Req;
		P.Force = Force;
	}

	TArray<FBabelLegendaryPower> BuildLootPowers()
	{
		TArray<FBabelLegendaryPower> L;
		using Fo = EBabelForce;
		LootPower(L, "Kilnheart", LOCTEXT("Kilnheart", "Kilnheart"),
			LOCTEXT("KilnheartD", "Heavies leave a ring that bursts again a moment later, and every hit has a 15% chance to burn."),
			{ LootP(LootFx::Afterquake, 1.f), LootP(LootFx::Kindling, 15.f) }, LootWeapon | LootChest, FBabelStatRequirement::Make(14, 0, 12), Fo::Demonic);
		LootPower(L, "PatientSeal", LOCTEXT("PatientSeal", "The Patient Seal"),
			LOCTEXT("PatientSealD", "Heavies plant a seal your hits feed; it bursts for 1d6 + 3 per stack."),
			{ LootP(LootFx::Reckoning, 3.f) }, LootWeapon | LootHands, FBabelStatRequirement::Make(13, 0, 0, 12), Fo::Demonic);
		LootPower(L, "Wirewalker", LOCTEXT("Wirewalker", "Wirewalker's Coil"),
			LOCTEXT("WirewalkerD", "Light blows jump to two more enemies for 1d4 + 3 mystical."),
			{ LootP(LootFx::Arcwire, 3.f) }, LootWeapon | LootHands | LootJewel, FBabelStatRequirement::Make(0, 14, 12), Fo::Angelic);
		LootPower(L, "Riverbed", LOCTEXT("Riverbed", "Riverbed Treads"),
			LOCTEXT("RiverbedD", "Dash strikes drag nearby enemies into the one you hit. +6% speed."),
			{ LootP(LootFx::Undertow, 1.f), LootP(LootFx::Swiftness, 6.f) }, LootFeet, FBabelStatRequirement::Make(12, 13), Fo::Spirit);
		LootPower(L, "Flayer", LOCTEXT("Flayer", "The Flayer's Mark"),
			LOCTEXT("FlayerD", "Heavies and finishers lay the target bare: +15% damage from everything for 3s."),
			{ LootP(LootFx::LaidBare, 15.f) }, LootWeapon | LootHead, FBabelStatRequirement::Make(13, 13), Fo::Neutral);
		LootPower(L, "SecondVerse", LOCTEXT("SecondVerse", "Crown of the Second Verse"),
			LOCTEXT("SecondVerseD", "Echoes of your skills hit for 80%, and runed skills deal +2."),
			{ LootP(LootFx::EchoChamber, 1.f), LootP(LootFx::RuneResonance, 2.f) }, LootHead | LootOff | LootJewel, FBabelStatRequirement::Make(0, 0, 14, 12), Fo::Angelic);
		LootPower(L, "LoadedBones", LOCTEXT("LoadedBones", "Loaded Bones"),
			LOCTEXT("LoadedBonesD", "Sixes explode into another die, and every 6 adds +1."),
			{ LootP(LootFx::SixesExplode, 1.f), LootP(LootFx::LoadedDie, 1.f) }, LootJewel | LootHands, FBabelStatRequirement::Make(0, 12, 0, 14), Fo::Spirit);
		LootPower(L, "Glutton", LOCTEXT("Glutton", "The Glutton's Cleaver"),
			LOCTEXT("GluttonD", "A killing blow's spare damage carries to the nearest enemy. Heal 6 on a kill."),
			{ LootP(LootFx::Overkill, 1.f), LootP(LootFx::Bloodthirst, 6.f) }, LootWeapon, FBabelStatRequirement::Make(14, 0, 0, 12), Fo::Demonic);
		LootPower(L, "Mirrorhide", LOCTEXT("Mirrorhide", "Mirrorhide"),
			LOCTEXT("MirrorhideD", "A parry answers with a crushing shockwave, and parried shots fly back at double damage."),
			{ LootP(LootFx::Retort, 1.f), LootP(LootFx::MirrorWard, 1.f) }, LootOff | LootChest, FBabelStatRequirement::Make(13, 0, 13), Fo::Angelic);
		LootPower(L, "GravePatience", LOCTEXT("GravePatience", "Grave Patience"),
			LOCTEXT("GravePatienceD", "Hits on an enemy in its recovery add 1d6, and telegraphs last 15% longer."),
			{ LootP(LootFx::Punisher, 1.f), LootP(LootFx::Foresight, 15.f) }, LootHead | LootHands, FBabelStatRequirement::Make(0, 13, 0, 13), Fo::Spirit);
		LootPower(L, "Ledger", LOCTEXT("Ledger", "The Usurer's Ledger"),
			LOCTEXT("LedgerD", "+40% gold, and +3 gold per kill for every kill in your streak."),
			{ LootP(LootFx::GoldFind, 40.f), LootP(LootFx::Bounty, 3.f) }, LootJewel, FBabelStatRequirement::Make(12, 0, 0, 14), Fo::Culture);
		LootPower(L, "RedCrown", LOCTEXT("RedCrown", "The Red Crown"),
			LOCTEXT("RedCrownD", "Every kill takes 1.5s off all cooldowns, and they run 10% faster."),
			{ LootP(LootFx::Bloodrush, 1.5f), LootP(LootFx::ArtMastery, 10.f) }, LootHead | LootJewel, FBabelStatRequirement::Make(0, 13, 13), Fo::Demonic);
		LootPower(L, "Juggernaut", LOCTEXT("JuggernautPower", "The Last Wall"),
			LOCTEXT("JuggernautPowerD", "A killing blow on you rolls a d20: 15+ leaves you at 1 HP. +25 max health."),
			{ LootP(LootFx::JuggernautsFortune, 1.f), LootP(LootFx::Vigor, 25.f) }, LootChest | LootOff | LootFeet, FBabelStatRequirement::Make(14, 0, 0, 12), Fo::Culture);
		return L;
	}

	int32 LootStatCap(int32 Value) { return FMath::Clamp(Value, 0, 20); }

	int32& LootReqField(FBabelStatRequirement& Req, EBabelStat Stat)
	{
		switch (Stat)
		{
		case EBabelStat::Dexterity:    return Req.Dexterity;
		case EBabelStat::Intelligence: return Req.Intelligence;
		case EBabelStat::Luck:         return Req.Luck;
		default:                       return Req.Strength;
		}
	}
}

namespace BabelLoot
{
	const TArray<FBabelAffixDef>& Affixes()
	{
		static const TArray<FBabelAffixDef> List = BuildLootAffixes();
		return List;
	}

	const FBabelAffixDef* FindAffix(FName Id)
	{
		return Affixes().FindByPredicate([Id](const FBabelAffixDef& A) { return A.Id == Id; });
	}

	const TArray<FBabelLegendaryPower>& Powers()
	{
		static const TArray<FBabelLegendaryPower> List = BuildLootPowers();
		return List;
	}

	const FBabelLegendaryPower* FindPower(FName Id)
	{
		return Powers().FindByPredicate([Id](const FBabelLegendaryPower& P) { return P.Id == Id; });
	}

	bool SlotAllows(uint16 Mask, EBabelGearSlot Slot)
	{
		if (Slot == EBabelGearSlot::Trinket2)
		{
			Slot = EBabelGearSlot::Trinket1;
		}
		return (Mask & SlotBit(Slot)) != 0;
	}

	int32 AffixCount(EBabelRarity Rarity)
	{
		switch (Rarity)
		{
		case EBabelRarity::Rare:      return 1;
		case EBabelRarity::Epic:      return 2;
		case EBabelRarity::Legendary: return 2;
		default:                      return 0;
		}
	}

	EBabelRarity RollRarity(int32 FloorIndex, int32 Luck, float Bias, FRandomStream& Rng)
	{
		const float F = float(FMath::Max(0, FloorIndex));
		const float Boost = 1.f + FMath::Max(0.f, Bias) + 0.04f * FMath::Max(0, Luck - 10);
		const float Leg = FMath::Min(0.25f, (0.01f + 0.012f * F) * Boost);
		const float Epic = FMath::Min(0.45f, (0.08f + 0.04f * F) * Boost);
		const float Rare = FMath::Min(0.9f, (0.45f + 0.03f * F) * Boost);
		const float Roll = Rng.FRand();
		if (Roll < Leg) { return EBabelRarity::Legendary; }
		if (Roll < Leg + Epic) { return EBabelRarity::Epic; }
		if (Roll < Leg + Epic + Rare) { return EBabelRarity::Rare; }
		return EBabelRarity::Common;
	}

	FBabelForgedItem Forge(FName BaseId, EBabelRarity Rarity, int32 ItemLevel, FRandomStream& Rng)
	{
		FBabelForgedItem Item;
		const FBabelItemDef* Base = BabelCatalog::FindItem(BaseId);
		if (!Base)
		{
			return Item;
		}
		Item.BaseId = BaseId;
		Item.Rarity = uint8(Rarity) > uint8(Base->Rarity) ? Rarity : Base->Rarity;
		Item.ItemLevel = FMath::Clamp(ItemLevel, 1, 9);

		// Affixes: weighted, no effect twice (two stat boosts of different stats are fine).
		struct FCandidate { const FBabelAffixDef* Def; float Weight; };
		TArray<FCandidate> Pool;
		for (const FBabelAffixDef& A : Affixes())
		{
			if (SlotAllows(A.SlotMask, Base->Slot) && uint8(Item.Rarity) >= uint8(A.MinRarity))
			{
				Pool.Add({ &A, A.Weight });
			}
		}
		const int32 Want = AffixCount(Item.Rarity);
		while (Item.Affixes.Num() < Want && Pool.Num() > 0)
		{
			float Total = 0.f;
			for (const FCandidate& C : Pool) { Total += C.Weight; }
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
			const FBabelAffixDef& Def = *Pool[Chosen].Def;
			FBabelRolledAffix& Rolled = Item.Affixes.AddDefaulted_GetRef();
			Rolled.AffixId = Def.Id;
			float Value = FMath::Lerp(Def.Min, Def.Max, Rng.FRand()) * (1.f + Def.Growth * (Item.ItemLevel - 1));
			if (Def.Effect == LootFx::StatBoost && Item.ItemLevel >= 6 && uint8(Item.Rarity) >= uint8(EBabelRarity::Epic))
			{
				Value = 2.f; // late Epic and Legendary stat rolls give two points
			}
			Rolled.Passive = FBabelPassive::Make(Def.Effect, Def.Max >= 1.f ? float(FMath::RoundToInt(Value)) : Value, Def.Stat);
			// Drop every candidate with the same effect (keep other stats' boosts).
			for (int32 i = Pool.Num() - 1; i >= 0; --i)
			{
				const FBabelAffixDef& Other = *Pool[i].Def;
				if (Other.Effect == Def.Effect && (Def.Effect != LootFx::StatBoost || Other.Stat == Def.Stat))
				{
					Pool.RemoveAtSwap(i);
				}
			}
		}

		if (Item.Rarity == EBabelRarity::Legendary)
		{
			TArray<const FBabelLegendaryPower*> Fits;
			for (const FBabelLegendaryPower& P : Powers())
			{
				if (SlotAllows(P.SlotMask, Base->Slot))
				{
					Fits.Add(&P);
				}
			}
			if (Fits.Num())
			{
				Item.Power = Fits[Rng.RandRange(0, Fits.Num() - 1)]->Id;
			}
		}
		Item.Requirement = RequirementFor(*Base, Item);
		return Item;
	}

	FBabelStatRequirement RequirementFor(const FBabelItemDef& Base, const FBabelForgedItem& Item)
	{
		FBabelStatRequirement Req = Base.Requirement;
		for (const FBabelRolledAffix& A : Item.Affixes)
		{
			const FBabelAffixDef* Def = FindAffix(A.AffixId);
			if (!Def)
			{
				continue;
			}
			int32& Field = LootReqField(Req, Def->Affinity);
			Field = LootStatCap(Field > 0 ? Field + 1 : 11 + Item.ItemLevel / 3);
		}
		if (const FBabelLegendaryPower* Power = FindPower(Item.Power))
		{
			Req.Strength = FMath::Max(Req.Strength, Power->Requirement.Strength);
			Req.Dexterity = FMath::Max(Req.Dexterity, Power->Requirement.Dexterity);
			Req.Intelligence = FMath::Max(Req.Intelligence, Power->Requirement.Intelligence);
			Req.Luck = FMath::Max(Req.Luck, Power->Requirement.Luck);
		}
		return Req;
	}

	FString DisplayName(const FBabelItemDef& Base, const FBabelForgedItem& Item)
	{
		if (Item.bUnidentified)
		{
			return FString::Printf(TEXT("Unidentified %s"), *BabelText::SlotName(Base.Slot).ToLower());
		}
		if (const FBabelLegendaryPower* Power = FindPower(Item.Power))
		{
			return FString::Printf(TEXT("%s (%s)"), *Power->Name.ToString(), *Base.Name.ToString());
		}
		FString Prefix, Suffix;
		for (const FBabelRolledAffix& A : Item.Affixes)
		{
			if (const FBabelAffixDef* Def = FindAffix(A.AffixId))
			{
				if (Def->bPrefix && Prefix.IsEmpty())
				{
					Prefix = Def->Name.ToString() + TEXT(" ");
				}
				else if (!Def->bPrefix && Suffix.IsEmpty())
				{
					Suffix = TEXT(" ") + Def->Name.ToString();
				}
			}
		}
		const FString BaseName = Prefix.IsEmpty() ? Base.Name.ToString() : Base.Name.ToString().ToLower();
		return Prefix + BaseName + Suffix;
	}

	void Passives(const FBabelForgedItem& Item, TArray<FBabelPassive>& Out)
	{
		for (const FBabelRolledAffix& A : Item.Affixes)
		{
			Out.Add(A.Passive);
		}
		if (const FBabelLegendaryPower* Power = FindPower(Item.Power))
		{
			Out.Append(Power->Passives);
		}
	}

	FString DescribeRolls(const FBabelForgedItem& Item)
	{
		if (Item.bUnidentified)
		{
			return TEXT("???");
		}
		TArray<FBabelPassive> Rolls;
		for (const FBabelRolledAffix& A : Item.Affixes)
		{
			Rolls.Add(A.Passive);
		}
		FString Text = BabelEconomyCatalog::DescribePassives(Rolls);
		if (const FBabelLegendaryPower* Power = FindPower(Item.Power))
		{
			Text += FString::Printf(TEXT("%s%s"), Text.IsEmpty() ? TEXT("") : TEXT(".  "), *Power->Description.ToString());
		}
		return Text;
	}

	int32 BuyPrice(const FBabelItemDef& Base, const FBabelForgedItem& Item)
	{
		static const int32 ByRarity[4] = { 35, 80, 160, 300 };
		int32 Price = ByRarity[FMath::Clamp(int32(Item.Rarity), 0, 3)] + 6 * Item.ItemLevel + 8 * Item.Affixes.Num();
		Price += Base.Set != EBabelSetId::None ? 30 : 0;
		Price += Base.bIsWeapon ? 15 : 0;
		return Price;
	}

	int32 SellPrice(const FBabelItemDef& Base, const FBabelForgedItem* Item)
	{
		if (!Item)
		{
			return 12 + (Base.Set != EBabelSetId::None ? 10 : 0);
		}
		return FMath::Max(5, BuyPrice(Base, *Item) / 3);
	}

	int32 BlindLotPrice(int32 FloorIndex)
	{
		return 75 + 12 * FMath::Max(0, FloorIndex);
	}

	int32 BackpackCapacity(int32 Strength)
	{
		return FMath::Max(3, 4 + FBabelStats::Modifier(Strength));
	}

	FLinearColor RarityColor(EBabelRarity Rarity)
	{
		switch (Rarity)
		{
		case EBabelRarity::Rare:      return FLinearColor(0.42f, 0.62f, 1.f);
		case EBabelRarity::Epic:      return FLinearColor(0.72f, 0.42f, 1.f);
		case EBabelRarity::Legendary: return FLinearColor(1.f, 0.55f, 0.15f);
		default:                      return FLinearColor(0.85f, 0.82f, 0.75f);
		}
	}

	FString RarityName(EBabelRarity Rarity)
	{
		switch (Rarity)
		{
		case EBabelRarity::Rare:      return TEXT("Rare");
		case EBabelRarity::Epic:      return TEXT("Epic");
		case EBabelRarity::Legendary: return TEXT("Legendary");
		default:                      return TEXT("Common");
		}
	}

	FName PickBase(const FBabelStats& Stats, const TArray<EBabelGearSlot>& EmptySlots, FRandomStream& Rng, int32 SetChancePct)
	{
		FBabelStats Slack = Stats;
		Slack.Strength += 2;
		Slack.Dexterity += 2;
		Slack.Intelligence += 2;
		Slack.Luck += 2;

		struct FCandidate { FName Id; float Weight; };
		TArray<FCandidate> Pool;
		const bool bSetRoll = Rng.RandRange(1, 100) <= SetChancePct;
		for (const FBabelItemDef& Item : BabelCatalog::Items())
		{
			if (Item.bIsWeapon && Item.Weapon.Family == EBabelWeaponFamily::Natural)
			{
				continue; // claws come with the body
			}
			const bool bSet = Item.Set != EBabelSetId::None;
			if (bSet != bSetRoll)
			{
				continue;
			}
			float Weight = Item.Requirement.IsMetBy(Slack) ? 3.f : 1.f;
			EBabelGearSlot Slot = Item.Slot == EBabelGearSlot::Trinket2 ? EBabelGearSlot::Trinket1 : Item.Slot;
			if (EmptySlots.Contains(Slot) || (Slot == EBabelGearSlot::Trinket1 && EmptySlots.Contains(EBabelGearSlot::Trinket2)))
			{
				Weight *= 2.f;
			}
			Pool.Add({ Item.Id, Weight });
		}
		if (Pool.Num() == 0)
		{
			return NAME_None;
		}
		float Total = 0.f;
		for (const FCandidate& C : Pool) { Total += C.Weight; }
		float Roll = Rng.FRandRange(0.f, Total);
		for (const FCandidate& C : Pool)
		{
			Roll -= C.Weight;
			if (Roll <= 0.f)
			{
				return C.Id;
			}
		}
		return Pool.Last().Id;
	}
}

#undef LOCTEXT_NAMESPACE
