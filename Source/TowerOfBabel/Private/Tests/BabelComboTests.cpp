#include "Misc/AutomationTest.h"
#include "Combat/BabelCombo.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelComboTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelComboVarietyTest, "Babel.Combo.Variety", BabelComboTestFlags)
bool FBabelComboVarietyTest::RunTest(const FString& Parameters)
{
	FBabelComboChain Mash;
	for (int32 i = 0; i < 20; ++i)
	{
		Mash.Add(EBabelComboLink::Light, i * 0.3f);
	}
	TestEqual(TEXT("mashing builds hits"), Mash.Hits, 20);
	TestEqual(TEXT("and nothing else"), Mash.Tier(), 0);

	FBabelComboChain Mix;
	Mix.Add(EBabelComboLink::Light, 0.f);
	Mix.Add(EBabelComboLink::Finisher, 0.5f);
	const FBabelComboStep Third = Mix.Add(EBabelComboLink::Word, 1.f);
	TestTrue(TEXT("three kinds: flowing"), Third.bTierUp && Third.Tier == 1);
	Mix.Add(EBabelComboLink::Reaction, 1.2f);
	Mix.Add(EBabelComboLink::DashStrike, 2.f);
	Mix.Add(EBabelComboLink::Heavy, 3.f);
	TestEqual(TEXT("six kinds: unbroken"), Mix.Tier(), 4);
	TestEqual(TEXT("caps at tier 4"), BabelCombo::TierFor(8), 4);
	TestEqual(TEXT("unbroken is +25%"), BabelCombo::DamageScaleFor(4), 1.25f, 0.001f);
	TestEqual(TEXT("no tier, no bonus"), BabelCombo::DamageScaleFor(0), 1.f, 0.001f);

	TestTrue(TEXT("alive inside the window"), Mix.IsAlive(5.4f));
	TestFalse(TEXT("drops after it"), Mix.IsAlive(5.6f));
	const FBabelComboStep Restart = Mix.Add(EBabelComboLink::Light, 9.f);
	TestTrue(TEXT("a late link starts a new chain"), Restart.bStarted && Mix.Hits == 1 && Mix.Tier() == 0);

	Mix.Break();
	TestEqual(TEXT("a real hit breaks it"), Mix.Hits, 0);
	TestFalse(TEXT("and it's dead"), Mix.IsAlive(9.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelComboRecipeTest, "Babel.Combo.Recipes", BabelComboTestFlags)
bool FBabelComboRecipeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("four recipes"), BabelCombo::Recipes().Num(), 4);
	for (const FBabelComboRecipeDef& D : BabelCombo::Recipes())
	{
		TestTrue(TEXT("each step differs from the last"), D.Steps[0] != D.Steps[1] && D.Steps[1] != D.Steps[2]);
		TestTrue(TEXT("found"), BabelCombo::Find(D.Recipe) == &D);
	}

	FBabelComboChain C;
	C.Add(EBabelComboLink::Light, 0.f);
	C.Add(EBabelComboLink::Light, 0.3f);
	C.Add(EBabelComboLink::Finisher, 0.6f);
	C.Add(EBabelComboLink::Word, 1.f);
	C.Add(EBabelComboLink::Word, 1.1f); // a word hitting two bodies is still one step
	const FBabelComboStep Needle = C.Add(EBabelComboLink::DashStrike, 1.5f);
	TestTrue(TEXT("finisher > word > dash strike threads the needle"), Needle.Recipe == EBabelComboRecipe::ThreadTheNeedle);

	C.Add(EBabelComboLink::Finisher, 2.f);
	C.Add(EBabelComboLink::Word, 2.5f);
	const FBabelComboStep Again = C.Add(EBabelComboLink::DashStrike, 3.f);
	TestTrue(TEXT("once per chain"), Again.Recipe == EBabelComboRecipe::None);

	FBabelComboChain D;
	D.Add(EBabelComboLink::Heavy, 0.f);
	D.Add(EBabelComboLink::Word, 0.5f);
	TestTrue(TEXT("anvil psalm"), D.Add(EBabelComboLink::Reaction, 0.6f).Recipe == EBabelComboRecipe::AnvilPsalm);
	TestTrue(TEXT("and it chains into the coda"), D.Add(EBabelComboLink::Finisher, 1.f).Recipe == EBabelComboRecipe::SpellbreakersCoda);
	return true;
}

#endif
