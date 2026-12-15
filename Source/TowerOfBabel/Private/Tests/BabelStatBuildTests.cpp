#include "Misc/AutomationTest.h"
#include "Progression/BabelBuildComponent.h"
#include "Progression/BabelStatBreakpoints.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelStatBuildTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	FBabelStats Flat(int32 Str, int32 Dex, int32 Int, int32 Lck)
	{
		FBabelStats S;
		S.Strength = Str;
		S.Dexterity = Dex;
		S.Intelligence = Int;
		S.Luck = Lck;
		return S;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBreakpointCatalogTest, "Babel.Build.Breakpoints.Catalog", BabelStatBuildTestFlags)
bool FBabelBreakpointCatalogTest::RunTest(const FString& Parameters)
{
	int32 Singles = 0;
	int32 Hybrids = 0;
	TSet<FName> Ids;
	for (const FBabelStatBreakpoint& B : BabelStatBreakpoints::All())
	{
		const FString Id = B.Id.ToString();
		TestFalse(*FString::Printf(TEXT("%s: unique"), *Id), Ids.Contains(B.Id));
		Ids.Add(B.Id);
		TestFalse(*FString::Printf(TEXT("%s: named"), *Id), B.Name.IsEmpty() || B.Description.IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s: does something"), *Id), B.Effects.Num() > 0);
		for (const FBabelAugmentRider& R : B.Effects)
		{
			// No feedback loops: a breakpoint never grants the stats that unlock it.
			TestTrue(*FString::Printf(TEXT("%s: grants no stats"), *Id), R.Effect != EBabelAugmentEffect::StatBoost);
		}
		(B.IsHybrid() ? Hybrids : Singles) += 1;
	}
	TestEqual(TEXT("three tiers for each of four stats"), Singles, 12);
	TestEqual(TEXT("a hybrid for every pair of stats"), Hybrids, 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBreakpointRulesTest, "Babel.Build.Breakpoints.Rules", BabelStatBuildTestFlags)
bool FBabelBreakpointRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("10s unlock nothing"), BabelStatBreakpoints::ActiveFor(Flat(10, 10, 10, 10)).Num(), 0);
	TestEqual(TEXT("STR 15: one tier"), BabelStatBreakpoints::ActiveFor(Flat(15, 10, 10, 10)).Num(), 1);
	TestEqual(TEXT("STR 21: three tiers"), BabelStatBreakpoints::ActiveFor(Flat(21, 10, 10, 10)).Num(), 3);
	// STR 15 + DEX 15: two first tiers and the Duelist.
	TestEqual(TEXT("STR and DEX 15: two tiers and a hybrid"), BabelStatBreakpoints::ActiveFor(Flat(15, 15, 10, 10)).Num(), 3);

	const TArray<const FBabelStatBreakpoint*> Unlocks = BabelStatBreakpoints::UnlockedByPoint(Flat(14, 15, 10, 10), EBabelStat::Strength);
	TestEqual(TEXT("the 15th STR point unlocks a tier and the hybrid"), Unlocks.Num(), 2);
	TestEqual(TEXT("a point that crosses nothing unlocks nothing"), BabelStatBreakpoints::UnlockedByPoint(Flat(12, 10, 10, 10), EBabelStat::Strength).Num(), 0);

	const FBabelStatBreakpoint* Next = BabelStatBreakpoints::NextTier(Flat(16, 10, 10, 10), EBabelStat::Strength);
	if (TestNotNull(TEXT("next STR tier"), Next))
	{
		TestEqual(TEXT("at 18"), BabelStatBreakpoints::Needs(*Next, EBabelStat::Strength), BabelStatBreakpoints::TierTwo);
	}
	TestNull(TEXT("nothing past the top"), BabelStatBreakpoints::NextTier(Flat(25, 10, 10, 10), EBabelStat::Strength));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBreakpointBuildTest, "Babel.Build.Breakpoints.OnTheBuild", BabelStatBuildTestFlags)
bool FBabelBreakpointBuildTest::RunTest(const FString& Parameters)
{
	// The build reads its breakpoints from final stats and the effects show up like augments.
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Fizz"));
	const FBabelStats Have = Build->GetFinalStats();
	TestEqual(TEXT("active set matches the stats"), Build->GetActiveBreakpoints().Num(), BabelStatBreakpoints::ActiveFor(Have).Num());
	for (const int32 Index : Build->GetActiveBreakpoints())
	{
		for (const FBabelAugmentRider& R : BabelStatBreakpoints::All()[Index].Effects)
		{
			TestTrue(TEXT("the build has the breakpoint's effect"), Build->HasAugment(R.Effect));
			TestTrue(TEXT("and its magnitude"), Build->SumAugment(R.Effect) >= R.Magnitude - 0.001f);
		}
	}
	return true;
}

#endif
