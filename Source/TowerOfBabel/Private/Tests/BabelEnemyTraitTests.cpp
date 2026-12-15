#include "Misc/AutomationTest.h"
#include "Data/BabelEnemyCatalog.h"
#include "Data/BabelEnemyTraits.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelTraitTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTraitUniqueTest, "Babel.Enemies.Traits.EveryEnemyUnique", BabelTraitTestFlags)
bool FBabelTraitUniqueTest::RunTest(const FString& Parameters)
{
	TSet<uint8> Used;
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::Enemies())
	{
		const EBabelEnemyTrait Trait = BabelEnemyTraits::TraitOf(E.Id);
		const FString Id = E.Id.ToString();
		TestTrue(*FString::Printf(TEXT("%s: has a signature trait"), *Id), Trait != EBabelEnemyTrait::None);
		TestFalse(*FString::Printf(TEXT("%s: its trait is its own"), *Id), Used.Contains(uint8(Trait)));
		Used.Add(uint8(Trait));
		const FBabelEnemyTraitDef& D = BabelEnemyTraits::Def(Trait);
		TestTrue(*FString::Printf(TEXT("%s: def matches"), *Id), D.Trait == Trait);
		TestFalse(*FString::Printf(TEXT("%s: named, described, with a counter"), *Id), D.Name.IsEmpty() || D.Description.IsEmpty() || D.Hint.IsEmpty());
	}
	TestEqual(TEXT("every trait is used"), Used.Num(), int32(EBabelEnemyTrait::Count) - 1);
	for (const FBabelEnemyDef& B : BabelEnemyCatalog::Bosses())
	{
		TestTrue(TEXT("bosses have their phases instead"), BabelEnemyTraits::TraitOf(B.Id) == EBabelEnemyTrait::None);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTraitDamageTest, "Babel.Enemies.Traits.DamageRules", BabelTraitTestFlags)
bool FBabelTraitDamageTest::RunTest(const FString& Parameters)
{
	using T = EBabelEnemyTrait;
	FBabelTraitContext C;
	TestEqual(TEXT("no trait, no change"), BabelEnemyTraits::DamageTakenScale(T::None, C), 1.f);

	C.bFrontal = true;
	const float Front = BabelEnemyTraits::DamageTakenScale(T::FrontPlate, C);
	C.bFrontal = false;
	const float Back = BabelEnemyTraits::DamageTakenScale(T::FrontPlate, C);
	TestTrue(TEXT("behind the plate is the way"), Back > 1.f && Front < 0.6f);

	C = FBabelTraitContext();
	C.DamageType = EBabelDamageType::Physical;
	const float Cut = BabelEnemyTraits::DamageTakenScale(T::SlagSkin, C);
	C.DamageType = EBabelDamageType::Crushing;
	const float Crush = BabelEnemyTraits::DamageTakenScale(T::SlagSkin, C);
	TestTrue(TEXT("bring a hammer"), Crush > 1.f && Cut < 1.f);

	C = FBabelTraitContext();
	TestTrue(TEXT("armor holds until cracked"), BabelEnemyTraits::DamageTakenScale(T::Armored, C) < 1.f);
	C.bArmorCracked = true;
	TestEqual(TEXT("cracked for good"), BabelEnemyTraits::DamageTakenScale(T::Armored, C), 1.f);

	C = FBabelTraitContext();
	C.bShieldUp = true;
	TestEqual(TEXT("the wisp shield eats one hit"), BabelEnemyTraits::DamageTakenScale(T::WispShield, C), 0.f);

	C = FBabelTraitContext();
	C.bRolling = true;
	const float Rolling = BabelEnemyTraits::DamageTakenScale(T::Momentum, C);
	C.bRolling = false;
	C.bRecovering = true;
	TestTrue(TEXT("punish the stop"), BabelEnemyTraits::DamageTakenScale(T::Momentum, C) > 1.f && Rolling < 1.f);

	C = FBabelTraitContext();
	C.AttackerDistance = 120.f;
	TestTrue(TEXT("archers are fragile up close"), BabelEnemyTraits::DamageTakenScale(T::FragileUpClose, C) > 1.f);
	C.AttackerDistance = 900.f;
	TestEqual(TEXT("but not at range"), BabelEnemyTraits::DamageTakenScale(T::FragileUpClose, C), 1.f);

	C = FBabelTraitContext();
	C.PackmatesNear = 5;
	TestTrue(TEXT("the pack caps at 30%"), FMath::IsNearlyEqual(BabelEnemyTraits::DamageTakenScale(T::Packbound, C), 0.7f));

	C = FBabelTraitContext();
	C.WardensNear = 1;
	TestTrue(TEXT("a warden protects the others"), BabelEnemyTraits::DamageTakenScale(T::Skittish, C) < 1.f);
	TestEqual(TEXT("but not other wardens"), BabelEnemyTraits::DamageTakenScale(T::AegisHalo, C), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTraitTimingTest, "Babel.Enemies.Traits.Timing", BabelTraitTestFlags)
bool FBabelTraitTimingTest::RunTest(const FString& Parameters)
{
	// The shade is solid for half its cycle: there's always a window.
	int32 Phased = 0;
	const int32 Samples = 600;
	for (int32 i = 0; i < Samples; ++i)
	{
		Phased += BabelEnemyTraits::IsPhased(i * BabelEnemyTraits::PhaseCycle * 2.f / Samples, 0.7f) ? 1 : 0;
	}
	TestTrue(TEXT("phased about half the time"), FMath::Abs(Phased - Samples / 2) <= Samples / 20);

	TestEqual(TEXT("full HP: no shell yet"), BabelEnemyTraits::ShellSteps(1.f), 0);
	TestEqual(TEXT("80%: still none"), BabelEnemyTraits::ShellSteps(0.8f), 0);
	TestEqual(TEXT("75%: first shell"), BabelEnemyTraits::ShellSteps(0.75f), 1);
	TestEqual(TEXT("30%: two"), BabelEnemyTraits::ShellSteps(0.3f), 2);
	TestEqual(TEXT("never more than three"), BabelEnemyTraits::ShellSteps(0.f), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelEnemyNewTraitsTest, "Babel.Enemies.Traits.NewDenizens", BabelTraitTestFlags)
bool FBabelEnemyNewTraitsTest::RunTest(const FString& Parameters)
{
	using T = EBabelEnemyTrait;
	TestTrue(TEXT("brander"), BabelEnemyTraits::TraitOf(TEXT("AshenBrander")) == T::Brander);
	TestTrue(TEXT("echo"), BabelEnemyTraits::TraitOf(TEXT("EchoWraith")) == T::Echoing);
	TestTrue(TEXT("sapper"), BabelEnemyTraits::TraitOf(TEXT("KilnSapper")) == T::Fuse);
	TestTrue(TEXT("penitent"), BabelEnemyTraits::TraitOf(TEXT("Penitent")) == T::Martyr);

	TestFalse(TEXT("a healthy sapper is calm"), BabelEnemyTraits::FuseLights(0.8f));
	TestTrue(TEXT("a hurt sapper lights"), BabelEnemyTraits::FuseLights(0.4f));
	TestFalse(TEXT("a dead one doesn't"), BabelEnemyTraits::FuseLights(0.f));
	TestEqual(TEXT("martyr gives a quarter"), BabelEnemyTraits::MartyrHealFor(80.f), 20.f, 0.001f);

	FBabelAttack Hit;
	Hit.BaseDamage = 8;
	Hit.PoiseDamage = 20.f;
	Hit.DisplayName = FText::FromString(TEXT("Grief Arc"));
	const FBabelAttack Echo = BabelEnemyTraits::MakeEcho(Hit);
	TestEqual(TEXT("the echo is weaker"), Echo.BaseDamage, 6);
	TestTrue(TEXT("and named"), Echo.DisplayName.ToString().Contains(TEXT("Echo")));
	TestTrue(TEXT("no parrying a memory"), Echo.bUnparryable);

	// None of the new rules change damage taken: they're about how you approach the body, not a bigger bar.
	const FBabelTraitContext C;
	for (T Trait : { T::Brander, T::Echoing, T::Fuse, T::Martyr })
	{
		TestEqual(TEXT("plain damage"), BabelEnemyTraits::DamageTakenScale(Trait, C), 1.f, 0.001f);
		TestFalse(TEXT("described"), BabelEnemyTraits::Def(Trait).Description.IsEmpty());
	}
	return true;
}

#endif
