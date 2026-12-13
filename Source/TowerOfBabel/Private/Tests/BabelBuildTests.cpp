#include "Misc/AutomationTest.h"
#include "Combat/BabelDice.h"
#include "Data/BabelCatalog.h"
#include "Progression/BabelBuildComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{

	FBabelAttack SixSided(int32 Base = 0)
	{
		FBabelAttack A;
		A.BaseDamage = Base;
		A.DiceCount = 1;
		A.DiceSides = 6;
		A.ScalingStat = EBabelStat::Strength;
		return A;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDefenseCurveTest, "Babel.Dice.DefenseCurve", BabelTestFlags)
bool FBabelDefenseCurveTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("0 rating = 0%"), BabelDice::DefenseReduction(0.f), 0.f);
	TestTrue(TEXT("50 rating = 33%"), FMath::IsNearlyEqual(BabelDice::DefenseReduction(50.f), 1.f / 3.f, 0.001f));
	TestEqual(TEXT("100 rating = 50%"), BabelDice::DefenseReduction(100.f), 0.5f);
	TestEqual(TEXT("EHP doubles at 100"), BabelDice::EffectiveHealth(100.f, 100.f), 200.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelForceMaxTest, "Babel.Dice.ForceMax", BabelTestFlags)
bool FBabelForceMaxTest::RunTest(const FString& Parameters)
{
	FBabelStats Avg;
	FBabelRollContext Ctx;
	Ctx.bForceMax = true;
	Ctx.CritThreshold = 21; // never crit
	FRandomStream Rng(3);
	const FBabelRollResult R = BabelDice::RollAttack(SixSided(9), Avg, Ctx, Rng);
	TestEqual(TEXT("9 + max d6"), R.Damage.Final, 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelHeavyHandTest, "Babel.Dice.HeavyHandFloor", BabelTestFlags)
bool FBabelHeavyHandTest::RunTest(const FString& Parameters)
{
	FBabelStats Avg;
	FBabelRollContext Ctx;
	Ctx.bHeavyHand = true;
	Ctx.bHeavyAttack = true;
	Ctx.CritThreshold = 21;
	FRandomStream Rng(11);
	for (int32 i = 0; i < 300; ++i)
	{
		const FBabelRollResult R = BabelDice::RollAttack(SixSided(), Avg, Ctx, Rng);
		if (R.Damage.Rolls.Num() != 1 || R.Damage.Rolls[0] < 3)
		{
			AddError(TEXT("Heavy Hand let a die under 3 through"));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelWeightedTest, "Babel.Dice.WeightedSwingy", BabelTestFlags)
bool FBabelWeightedTest::RunTest(const FString& Parameters)
{
	FBabelStats Avg;
	FBabelAttack Deck;
	Deck.BaseDamage = 0;
	Deck.DiceCount = 1;
	Deck.DiceSides = 12;
	FBabelRollContext Ctx;
	Ctx.bWeightedDice = true;
	Ctx.bSwingyWeapon = true;
	Ctx.CritThreshold = 21;
	FRandomStream Rng(5);
	for (int32 i = 0; i < 300; ++i)
	{
		const FBabelRollResult R = BabelDice::RollAttack(Deck, Avg, Ctx, Rng);
		if (R.Damage.Rolls[0] < 6)
		{
			AddError(TEXT("Weighted Dice let a d12 roll under 6"));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCritTest, "Babel.Dice.CritRange", BabelTestFlags)
bool FBabelCritTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("nat 20 = 5%"), BabelDice::CritChance(20), 0.05f);
	TestEqual(TEXT("19-20 = 10%"), BabelDice::CritChance(19), 0.10f);

	FBabelStats Avg;
	FBabelRollContext Ctx;
	Ctx.CritThreshold = 2; // crit on almost anything
	FRandomStream Rng(9);
	int32 Crits = 0;
	for (int32 i = 0; i < 100; ++i)
	{
		Crits += BabelDice::RollAttack(SixSided(10), Avg, Ctx, Rng).bCrit ? 1 : 0;
	}
	TestTrue(TEXT("threshold 2 crits nearly always"), Crits > 85);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCatalogTest, "Babel.Catalog.Integrity", BabelTestFlags)
bool FBabelCatalogTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("seven base champions"), BabelCatalog::Champions().Num(), 7);
	for (const FBabelChampionDef& C : BabelCatalog::Champions())
	{
		for (const FName& Item : C.StartingGear)
		{
			TestNotNull(*FString::Printf(TEXT("%s starting item %s exists"), *C.Id.ToString(), *Item.ToString()), BabelCatalog::FindItem(Item));
		}
	}
	TSet<FName> Seen;
	for (const FBabelItemDef& I : BabelCatalog::Items())
	{
		TestFalse(*FString::Printf(TEXT("duplicate item %s"), *I.Id.ToString()), Seen.Contains(I.Id));
		Seen.Add(I.Id);
	}
	for (const FBabelAugmentDef& A : BabelCatalog::Augments())
	{
		TestFalse(*FString::Printf(TEXT("duplicate augment %s"), *A.Id.ToString()), Seen.Contains(A.Id));
		Seen.Add(A.Id);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBrawnBuildTest, "Babel.Build.BrawnStartsRight", BabelTestFlags)
bool FBabelBrawnBuildTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Brawn"));

	TestEqual(TEXT("STR 17"), Build->GetFinalStats().Strength, 17);
	TestNotNull(TEXT("has a weapon"), Build->GetWeaponItem());
	TestEqual(TEXT("Blades: Expert"), Build->GetWeaponProficiency(EBabelWeaponFamily::Blades), EBabelProficiency::Expert);

	TArray<FBabelAttack> Light;
	FBabelAttack Heavy;
	Build->BuildAttacks(Light, Heavy);
	TestEqual(TEXT("greatsword chains 3"), Light.Num(), 3);
	TestEqual(TEXT("expert steps the die up to d8"), Light[0].DiceSides, 8);
	TestTrue(TEXT("heavy is heavy"), Heavy.bIsHeavy);

	// The doc's rule: only offered what you qualify for.
	FRandomStream Rng(1);
	for (const FName& Id : Build->RollAugmentChoices(10, EBabelForce::Demonic, Rng))
	{
		TestTrue(*FString::Printf(TEXT("qualifies for %s"), *Id.ToString()), Build->Qualifies(Id));
	}
	TestFalse(TEXT("Sixes Explode needs LUCK 16"), Build->Qualifies(TEXT("SixesExplode")));

	// Level 2 is even: +1 primary stat (STR).
	Build->GainLevel();
	TestEqual(TEXT("level 2 gives +1 STR"), Build->GetFinalStats().Strength, 18);
	Build->GainLevel();
	TestEqual(TEXT("level 3 gives a free point"), Build->GetUnspentStatPoints(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelGearGateTest, "Babel.Build.GearRequirements", BabelTestFlags)
bool FBabelGearGateTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Bard"));

	FString Reason;
	TestFalse(TEXT("Bard can't lift the Kiln maul"), Build->CanEquip(TEXT("KilnMaul"), Reason));
	TestTrue(TEXT("reason names STR"), Reason.Contains(TEXT("STR")));

	Build->GiveItem(TEXT("KilnMaul"), true);
	TestTrue(TEXT("unusable gear goes to the bag"), Build->GetBag().Contains(TEXT("KilnMaul")));

	Build->GiveItem(TEXT("LuckyKnucklebone"), true);
	TestEqual(TEXT("+2 LUCK from the knucklebone"), Build->GetFinalStats().Luck, 19);
	return true;
}

#undef BabelTestFlags

#endif
