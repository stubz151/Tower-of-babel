#include "Misc/AutomationTest.h"
#include "Data/BabelLoot.h"
#include "Data/BabelSets.h"
#include "Data/BabelConsumables.h"
#include "Data/BabelVault.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelEconomyCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelLootTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelLootCatalogTest, "Babel.Loot.CatalogWellFormed", BabelLootTestFlags)
bool FBabelLootCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	for (const FBabelAffixDef& A : BabelLoot::Affixes())
	{
		TestFalse(FString::Printf(TEXT("affix %s unique"), *A.Id.ToString()), Ids.Contains(A.Id));
		Ids.Add(A.Id);
		TestFalse(FString::Printf(TEXT("affix %s named"), *A.Id.ToString()), A.Name.IsEmpty());
		TestTrue(FString::Printf(TEXT("affix %s range"), *A.Id.ToString()), A.Min <= A.Max && A.Max > 0.f);
	}
	// Every gear slot can roll at least one affix and one legendary power.
	for (uint8 S = 0; S <= uint8(EBabelGearSlot::Trinket2); ++S)
	{
		const EBabelGearSlot Slot = static_cast<EBabelGearSlot>(S);
		bool bAffix = false;
		bool bPower = false;
		for (const FBabelAffixDef& A : BabelLoot::Affixes()) { bAffix |= BabelLoot::SlotAllows(A.SlotMask, Slot); }
		for (const FBabelLegendaryPower& P : BabelLoot::Powers()) { bPower |= BabelLoot::SlotAllows(P.SlotMask, Slot); }
		TestTrue(FString::Printf(TEXT("slot %s has affixes"), *BabelText::SlotName(Slot)), bAffix);
		TestTrue(FString::Printf(TEXT("slot %s has a legendary power"), *BabelText::SlotName(Slot)), bPower);
	}
	for (const FBabelLegendaryPower& P : BabelLoot::Powers())
	{
		TestTrue(FString::Printf(TEXT("power %s has passives"), *P.Id.ToString()), P.Passives.Num() > 0);
		TestTrue(FString::Printf(TEXT("power %s asks for a stat"), *P.Id.ToString()), P.Requirement.NumStatsRequired() >= 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelForgeTest, "Babel.Loot.ForgeRollsAndRequirements", BabelLootTestFlags)
bool FBabelForgeTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(1234);
	int32 Hybrids = 0;
	int32 Forged = 0;
	for (const FBabelItemDef& Base : BabelCatalog::Items())
	{
		if (Base.bIsWeapon && Base.Weapon.Family == EBabelWeaponFamily::Natural)
		{
			continue;
		}
		for (uint8 R = 0; R <= uint8(EBabelRarity::Legendary); ++R)
		{
			const EBabelRarity Rarity = static_cast<EBabelRarity>(R);
			const FBabelForgedItem Item = BabelLoot::Forge(Base.Id, Rarity, 5, Rng);
			++Forged;
			TestTrue(TEXT("forged from its base"), Item.BaseId == Base.Id);
			TestTrue(TEXT("never below the base's rarity"), uint8(Item.Rarity) >= uint8(Base.Rarity));
			TestEqual(FString::Printf(TEXT("%s: affix count for its rarity"), *Base.Id.ToString()), Item.Affixes.Num(), BabelLoot::AffixCount(Item.Rarity));
			TestTrue(TEXT("legendaries carry a power, others don't"), (!Item.Power.IsNone()) == (Item.Rarity == EBabelRarity::Legendary));

			// No effect twice (stat boosts of different stats are fine).
			for (int32 i = 0; i < Item.Affixes.Num(); ++i)
			{
				for (int32 j = i + 1; j < Item.Affixes.Num(); ++j)
				{
					const FBabelPassive& A = Item.Affixes[i].Passive;
					const FBabelPassive& B = Item.Affixes[j].Passive;
					TestFalse(TEXT("no repeated affix"), A.Effect == B.Effect && (A.Effect != EBabelAugmentEffect::StatBoost || A.Stat == B.Stat));
				}
			}
			// Requirements only ever rise from the base's, and stay on the 8-20 scale.
			const FBabelStatRequirement& Req = Item.Requirement;
			TestTrue(TEXT("STR req never drops"), Req.Strength >= Base.Requirement.Strength);
			TestTrue(TEXT("DEX req never drops"), Req.Dexterity >= Base.Requirement.Dexterity);
			TestTrue(TEXT("INT req never drops"), Req.Intelligence >= Base.Requirement.Intelligence);
			TestTrue(TEXT("LUCK req never drops"), Req.Luck >= Base.Requirement.Luck);
			TestTrue(TEXT("requirements capped at 20"), Req.Strength <= 20 && Req.Dexterity <= 20 && Req.Intelligence <= 20 && Req.Luck <= 20);
			Hybrids += Req.NumStatsRequired() >= 2 ? 1 : 0;
			TestFalse(TEXT("forged items have a name"), BabelLoot::DisplayName(Base, Item).IsEmpty());
			TestTrue(TEXT("rarer is dearer"), BabelLoot::BuyPrice(Base, Item) > BabelLoot::SellPrice(Base, &Item));
		}
	}
	// Items should usually live between stats once they roll affixes.
	TestTrue(FString::Printf(TEXT("a good share of forged items ask for two stats (%d of %d)"), Hybrids, Forged), Hybrids * 4 >= Forged);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelRarityCurveTest, "Babel.Loot.RarityClimbsWithFloorAndLuck", BabelLootTestFlags)
bool FBabelRarityCurveTest::RunTest(const FString& Parameters)
{
	auto CountRare = [](int32 Floor, int32 Luck, float Bias)
	{
		FRandomStream Rng(77);
		int32 Good = 0;
		for (int32 i = 0; i < 2000; ++i)
		{
			Good += uint8(BabelLoot::RollRarity(Floor, Luck, Bias, Rng)) >= uint8(EBabelRarity::Epic) ? 1 : 0;
		}
		return Good;
	};
	TestTrue(TEXT("deeper floors drop more Epic+"), CountRare(6, 10, 0.f) > CountRare(0, 10, 0.f));
	TestTrue(TEXT("LUCK finds better items"), CountRare(3, 18, 0.f) > CountRare(3, 10, 0.f));
	TestTrue(TEXT("rivals and the blind lot roll rarer"), CountRare(3, 10, 1.f) > CountRare(3, 10, 0.f));
	TestEqual(TEXT("STR 10 carries 4"), BabelLoot::BackpackCapacity(10), 4);
	TestEqual(TEXT("STR 16 carries 7"), BabelLoot::BackpackCapacity(16), 7);
	TestEqual(TEXT("STR 8 still carries 3"), BabelLoot::BackpackCapacity(8), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSetsTest, "Babel.Loot.SetsAreHybridAndComplete", BabelLootTestFlags)
bool FBabelSetsTest::RunTest(const FString& Parameters)
{
	for (const EBabelSetId Set : { EBabelSetId::KilnwrightRegalia, EBabelSetId::LapisChoir, EBabelSetId::FoxgloveSilks, EBabelSetId::UsurersFinery })
	{
		const FString Name = BabelText::SetName(Set);
		TestFalse(TEXT("set named"), Name.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s is data-driven"), *Name), BabelSets::IsDataDriven(Set));
		const TArray<FName> Pieces = BabelSets::Pieces(Set);
		TestEqual(FString::Printf(TEXT("%s has 4 pieces"), *Name), Pieces.Num(), 4);
		TSet<EBabelGearSlot> Slots;
		for (const FName& Id : Pieces)
		{
			const FBabelItemDef* Item = BabelCatalog::FindItem(Id);
			TestNotNull(TEXT("piece exists"), Item);
			if (Item)
			{
				TestTrue(FString::Printf(TEXT("%s asks for two stats"), *Id.ToString()), Item->Requirement.NumStatsRequired() >= 2);
				TestFalse(FString::Printf(TEXT("%s: one piece per slot"), *Id.ToString()), Slots.Contains(Item->Slot));
				Slots.Add(Item->Slot);
			}
		}
		TestEqual(FString::Printf(TEXT("%s: 2-piece bonus"), *Name), BabelSets::Earned(Set, 2).Num(), 1);
		TestEqual(FString::Printf(TEXT("%s: 4-piece adds the second"), *Name), BabelSets::Earned(Set, 4).Num(), 2);
		TestEqual(FString::Printf(TEXT("%s: nothing at 1"), *Name), BabelSets::Earned(Set, 1).Num(), 0);
		TestFalse(TEXT("bonus text"), BabelCatalog::SetBonusText(Set, 4).IsEmpty());
	}
	TestFalse(TEXT("old sets keep their hand-written bonuses"), BabelSets::IsDataDriven(EBabelSetId::ZigguratBronze));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelConsumablesTest, "Babel.Loot.ConsumablesAndBelt", BabelLootTestFlags)
bool FBabelConsumablesTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	bool bHeal = false;
	for (const FBabelConsumableDef& C : BabelConsumables::All())
	{
		TestFalse(TEXT("unique"), Ids.Contains(C.Id));
		Ids.Add(C.Id);
		TestTrue(FString::Printf(TEXT("%s stacks"), *C.Id.ToString()), C.MaxStack >= 1);
		bHeal |= C.IsHealing();
		switch (C.Kind)
		{
		case EBabelConsumableKind::Potion: TestTrue(FString::Printf(TEXT("%s heals"), *C.Id.ToString()), C.Magnitude > 0.f && C.Magnitude <= 1.f); break;
		case EBabelConsumableKind::Elixir: TestTrue(FString::Printf(TEXT("%s buffs for a while"), *C.Id.ToString()), C.Buff.HasDuration()); break;
		case EBabelConsumableKind::Throw:  TestTrue(FString::Printf(TEXT("%s bursts"), *C.Id.ToString()), C.Burst.IsValid() && C.Burst.UsesArea()); break;
		default: break;
		}
	}
	TestTrue(TEXT("there is a draught"), bHeal);
	const FBabelConsumableDef* Clay = BabelConsumables::Find(TEXT("ClayDraught"));
	TestNotNull(TEXT("clay draught"), Clay);
	if (Clay)
	{
		TestTrue(TEXT("draughts get dearer as you buy them"), BabelConsumables::Price(*Clay, 2, 3) > BabelConsumables::Price(*Clay, 2, 0));
		TestTrue(TEXT("and on later floors"), BabelConsumables::Price(*Clay, 6, 0) > BabelConsumables::Price(*Clay, 0, 0));
	}
	FRandomStream Rng(5);
	for (int32 Floor = 0; Floor < 8; ++Floor)
	{
		const TArray<FName> Stock = BabelConsumables::RollStock(3, Floor, Rng);
		TestEqual(TEXT("three on the shelf"), Stock.Num(), 3);
		const FBabelConsumableDef* First = Stock.Num() ? BabelConsumables::Find(Stock[0]) : nullptr;
		TestTrue(TEXT("the shelf always has a draught"), First && First->IsHealing());
	}
	TestEqual(TEXT("3 belt slots"), BabelConsumables::BeltSlots(12), 3);
	TestEqual(TEXT("DEX 15 adds a slot"), BabelConsumables::BeltSlots(15), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelVaultTest, "Babel.Loot.VaultIsLuxury", BabelLootTestFlags)
bool FBabelVaultTest::RunTest(const FString& Parameters)
{
	int32 MostExpensiveTalisman = 0;
	for (const FBabelTalismanDef& T : BabelEconomyCatalog::Talismans())
	{
		MostExpensiveTalisman = FMath::Max(MostExpensiveTalisman, BabelEconomy::TotalCost(T.Id));
	}
	for (const FBabelRelicDef& R : BabelVault::Relics())
	{
		TestTrue(FString::Printf(TEXT("%s does something"), *R.Id.ToString()), R.Passives.Num() > 0 || R.InterestCapBonus > 0 || R.DiscountPct > 0);
		TestTrue(FString::Printf(TEXT("%s costs more than any talisman"), *R.Id.ToString()), R.Price > MostExpensiveTalisman);
		TestTrue(FString::Printf(TEXT("%s climbs with the floor"), *R.Id.ToString()), BabelVault::Price(R, 5) > BabelVault::Price(R, 0));
	}
	FRandomStream Rng(9);
	TArray<FName> Owned;
	FBabelStats Stats;
	for (int32 i = 0; i < BabelVault::Relics().Num(); ++i)
	{
		const FName Id = BabelVault::Roll(Owned, Stats, Rng);
		TestFalse(TEXT("never offers one you own"), Owned.Contains(Id));
		Owned.Add(Id);
	}
	TestTrue(TEXT("an empty vault offers nothing"), BabelVault::Roll(Owned, Stats, Rng).IsNone());
	TestEqual(TEXT("interest cap raises the ceiling"), BabelEconomy::Interest(500, 18), 18);
	return true;
}

#endif
