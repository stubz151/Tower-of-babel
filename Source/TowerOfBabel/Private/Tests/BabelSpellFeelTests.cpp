#include "Misc/AutomationTest.h"
#include "Magic/BabelSpellFeel.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelSpellFeelTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelWeaveWindowsTest, "Babel.Magic.Feel.WeaveWindows", BabelSpellFeelTestFlags)
bool FBabelWeaveWindowsTest::RunTest(const FString& Parameters)
{
	FBabelWeaveClock Clock;
	TestTrue(TEXT("nothing happened: no weave"), BabelSpellFeel::Evaluate(Clock, 10.f) == EBabelWeave::None);

	Clock.Note(EBabelWeave::Bladecast, 10.f);
	TestTrue(TEXT("a finisher opens Bladecast"), BabelSpellFeel::Evaluate(Clock, 10.5f) == EBabelWeave::Bladecast);
	TestTrue(TEXT("and it closes"), BabelSpellFeel::Evaluate(Clock, 10.8f) == EBabelWeave::None);
	TestEqual(TEXT("time left counts down"), BabelSpellFeel::TimeLeft(Clock, EBabelWeave::Bladecast, 10.2f), 0.5f, 0.001f);

	Clock.Note(EBabelWeave::Bladecast, 20.f);
	Clock.Note(EBabelWeave::Slipcast, 20.f);
	TestTrue(TEXT("Slipcast outranks Bladecast"), BabelSpellFeel::Evaluate(Clock, 20.1f) == EBabelWeave::Slipcast);
	Clock.Note(EBabelWeave::Answer, 20.f);
	TestTrue(TEXT("Answer outranks everything"), BabelSpellFeel::Evaluate(Clock, 20.1f) == EBabelWeave::Answer);
	Clock.Spend(EBabelWeave::Answer);
	TestTrue(TEXT("a spent window falls to the next"), BabelSpellFeel::Evaluate(Clock, 20.1f) == EBabelWeave::Slipcast);
	TestTrue(TEXT("events before the clock started don't count"), BabelSpellFeel::TimeLeft(Clock, EBabelWeave::Slipcast, 19.f) == 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelWeaveShapeTest, "Babel.Magic.Feel.WeaveShape", BabelSpellFeelTestFlags)
bool FBabelWeaveShapeTest::RunTest(const FString& Parameters)
{
	FBabelWeaponArt Base;
	Base.Name = FText::FromString(TEXT("Kilnheart"));
	Base.Windup = 0.4f;
	Base.Cooldown = 8.f;
	Base.Hit.BaseDamage = 20;
	Base.Shape.Radius = 200.f;

	FBabelWeaponArt Slip = Base;
	BabelSpellFeel::ApplyWeave(Slip, EBabelWeave::Slipcast);
	TestEqual(TEXT("Slipcast is quick"), Slip.Windup, 0.14f, 0.001f);
	TestEqual(TEXT("and harder"), Slip.Hit.BaseDamage, 24);
	TestTrue(TEXT("and unstoppable"), Slip.bHyperArmor);
	TestTrue(TEXT("and says so"), Slip.Name.ToString().StartsWith(TEXT("Slipcast")));

	FBabelWeaponArt Answer = Base;
	BabelSpellFeel::ApplyWeave(Answer, EBabelWeave::Answer);
	TestEqual(TEXT("Answer halves the cooldown"), Answer.Cooldown, 4.f, 0.001f);
	TestEqual(TEXT("Answer hits harder"), Answer.Hit.BaseDamage, 25);

	FBabelWeaponArt Follow = Base;
	BabelSpellFeel::ApplyWeave(Follow, EBabelWeave::Followthrough);
	TestEqual(TEXT("Follow-through is bigger"), Follow.Shape.Radius, 260.f, 0.01f);

	FBabelWeaponArt Blade = Base;
	BabelSpellFeel::ApplyWeave(Blade, EBabelWeave::Bladecast);
	TestEqual(TEXT("Bladecast trims the cooldown"), Blade.Cooldown, 6.8f, 0.001f);
	TestEqual(TEXT("Bladecast keeps the damage"), Blade.Hit.BaseDamage, 20);

	FBabelWeaponArt None = Base;
	BabelSpellFeel::ApplyWeave(None, EBabelWeave::None);
	TestTrue(TEXT("no weave: untouched"), None.Name.ToString() == TEXT("Kilnheart") && None.Hit.BaseDamage == 20);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFollowUpTest, "Babel.Magic.Feel.FollowUps", BabelSpellFeelTestFlags)
bool FBabelFollowUpTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("a clean body suggests nothing"), BabelSpellFeel::FollowUps(EBabelSpellElement::None).Num(), 0);
	for (EBabelSpellElement Residue : { EBabelSpellElement::Ash, EBabelSpellElement::Hush, EBabelSpellElement::Gale })
	{
		const TArray<FBabelFollowUp> Follow = BabelSpellFeel::FollowUps(Residue);
		TestTrue(TEXT("every residue has an answer"), Follow.Num() > 0);
		for (const FBabelFollowUp& F : Follow)
		{
			TestTrue(TEXT("each suggestion matches the reaction table"), BabelSpells::React(Residue, F.Element) == F.Reaction && F.Reaction != EBabelReaction::None);
		}
	}

	bool bWas = false;
	TestFalse(TEXT("not ready: no ping"), BabelSpellFeel::RisingEdge(bWas, false));
	TestTrue(TEXT("becomes ready: ping"), BabelSpellFeel::RisingEdge(bWas, true));
	TestFalse(TEXT("stays ready: no second ping"), BabelSpellFeel::RisingEdge(bWas, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDrawTest, "Babel.Magic.Feel.Draw", BabelSpellFeelTestFlags)
bool FBabelDrawTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("a tap draws nothing"), BabelSpellFeel::DrawAt(0.f, false) == EBabelDraw::None);
	TestTrue(TEXT("short of the mark: nothing"), BabelSpellFeel::DrawAt(0.4f, false) == EBabelDraw::None);
	TestTrue(TEXT("on the gleam: perfect"), BabelSpellFeel::DrawAt(0.55f, false) == EBabelDraw::Perfect);
	TestTrue(TEXT("past the gleam: drawn"), BabelSpellFeel::DrawAt(0.8f, false) == EBabelDraw::Drawn);
	TestTrue(TEXT("forced out is never perfect"), BabelSpellFeel::DrawAt(0.55f, true) == EBabelDraw::Drawn);
	TestEqual(TEXT("meter halfway"), BabelSpellFeel::DrawMeter(0.25f), 0.5f, 0.001f);
	TestTrue(TEXT("the limit is past the gleam"), BabelSpellFeel::DrawMax > BabelSpellFeel::DrawMark + BabelSpellFeel::DrawGleam);

	FBabelWeaponArt Base;
	Base.Name = FText::FromString(TEXT("Slagfall"));
	Base.Hit.BaseDamage = 20;
	Base.Shape.Radius = 200.f;
	FBabelWeaponArt Drawn = Base;
	BabelSpellFeel::ApplyDraw(Drawn, EBabelDraw::Drawn);
	TestEqual(TEXT("drawn hits 30% harder"), Drawn.Hit.BaseDamage, 26);
	TestEqual(TEXT("drawn is 20% bigger"), Drawn.Shape.Radius, 240.f, 0.01f);
	FBabelWeaponArt Perfect = Base;
	BabelSpellFeel::ApplyDraw(Perfect, EBabelDraw::Perfect);
	TestEqual(TEXT("perfect hits 50% harder"), Perfect.Hit.BaseDamage, 30);
	TestEqual(TEXT("perfect is 30% bigger"), Perfect.Shape.Radius, 260.f, 0.01f);
	TestTrue(TEXT("and says so"), Perfect.Name.ToString().StartsWith(TEXT("Perfect")));
	return true;
}

#endif
