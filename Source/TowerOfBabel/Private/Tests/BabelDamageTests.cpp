#include "Misc/AutomationTest.h"
#include "Combat/BabelCombatTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelStatModifierTest, "Babel.Damage.StatModifier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBabelStatModifierTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("10 is +0"), FBabelStats::Modifier(10), 0);
	TestEqual(TEXT("11 is +0"), FBabelStats::Modifier(11), 0);
	TestEqual(TEXT("15 is +2"), FBabelStats::Modifier(15), 2);
	TestEqual(TEXT("9 is -1"), FBabelStats::Modifier(9), -1);
	TestEqual(TEXT("7 is -2"), FBabelStats::Modifier(7), -2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDamageRangeTest, "Babel.Damage.RollStaysInRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBabelDamageRangeTest::RunTest(const FString& Parameters)
{
	FBabelAttack Attack;
	Attack.BaseDamage = 6;
	Attack.DiceCount = 1;
	Attack.DiceSides = 4;
	Attack.ScalingStat = EBabelStat::Strength;

	FBabelStats Brawn;
	Brawn.Strength = 15; // +2

	TestEqual(TEXT("min"), BabelDamage::MinDamage(Attack, Brawn), 9);
	TestEqual(TEXT("max"), BabelDamage::MaxDamage(Attack, Brawn), 12);

	FRandomStream Rng(1234);
	for (int32 i = 0; i < 500; ++i)
	{
		const FBabelDamageResult R = BabelDamage::Roll(Attack, Brawn, 0.f, Rng);
		if (R.Final < 9 || R.Final > 12)
		{
			AddError(FString::Printf(TEXT("Roll %d out of 9..12"), R.Final));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelResistanceTest, "Babel.Damage.Resistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBabelResistanceTest::RunTest(const FString& Parameters)
{
	FBabelAttack Attack;
	Attack.BaseDamage = 10;
	Attack.DiceCount = 0;

	FBabelStats Avg;
	FRandomStream Rng(1);

	TestEqual(TEXT("no resist"), BabelDamage::Roll(Attack, Avg, 0.f, Rng).Final, 10);
	TestEqual(TEXT("50% resist"), BabelDamage::Roll(Attack, Avg, 0.5f, Rng).Final, 5);
	TestEqual(TEXT("resist caps at 75%"), BabelDamage::Roll(Attack, Avg, 0.99f, Rng).Final, 3);

	Attack.BaseDamage = 1;
	TestEqual(TEXT("always at least 1"), BabelDamage::Roll(Attack, Avg, 0.75f, Rng).Final, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelRiposteTest, "Babel.Damage.RiposteMultiplier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBabelRiposteTest::RunTest(const FString& Parameters)
{
	FBabelAttack Attack;
	Attack.BaseDamage = 10;
	Attack.DiceCount = 0;

	FBabelStats Avg;
	FRandomStream Rng(7);

	const FBabelDamageResult R = BabelDamage::Roll(Attack, Avg, 0.f, Rng, 1.5f);
	TestEqual(TEXT("x1.5 on 10"), R.Final, 15);
	TestTrue(TEXT("breakdown shows multiplier"), R.Breakdown().Contains(TEXT("x1.5")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBreakdownTest, "Babel.Damage.Breakdown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBabelBreakdownTest::RunTest(const FString& Parameters)
{
	FBabelDamageResult R;
	R.Base = 9;
	R.Rolls = { 5 };
	R.StatBonus = 2;
	R.Raw = 16;
	R.Final = 16;
	TestEqual(TEXT("reads like the HUD mockup"), R.Breakdown(), FString(TEXT("(9 + [5] + 2)")));
	return true;
}

#endif
