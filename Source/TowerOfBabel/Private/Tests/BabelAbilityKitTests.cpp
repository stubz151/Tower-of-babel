#include "Misc/AutomationTest.h"
#include "Combat/BabelAbilityKit.h"
#include "Data/BabelSkillCatalog.h"
#include "Data/BabelSkillTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelKitTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelKitChargesTest, "Babel.Skills.Kit.Charges", BabelKitTestFlags)
bool FBabelKitChargesTest::RunTest(const FString& Parameters)
{
	FBabelCastCharges C;
	TestEqual(TEXT("full to start"), C.Available(0.f, 3), 3);
	TestTrue(TEXT("spend"), C.Spend(0.f, 3, 5.f));
	TestTrue(TEXT("spend"), C.Spend(0.1f, 3, 5.f));
	TestTrue(TEXT("spend"), C.Spend(0.2f, 3, 5.f));
	TestFalse(TEXT("empty"), C.Spend(0.3f, 3, 5.f));
	TestEqual(TEXT("first back at 5s"), C.NextIn(0.3f, 3), 4.7f, 0.001f);
	TestEqual(TEXT("one back"), C.Available(5.f, 3), 1);
	TestEqual(TEXT("one at a time: two back at 10s"), C.Available(10.f, 3), 2);
	TestEqual(TEXT("all back at 15s"), C.Available(15.f, 3), 3);
	C.Reset();
	TestEqual(TEXT("reset"), C.Available(0.f, 4), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelKitRecastTest, "Babel.Skills.Kit.Recast", BabelKitTestFlags)
bool FBabelKitRecastTest::RunTest(const FString& Parameters)
{
	FBabelRecast R;
	TestFalse(TEXT("closed"), R.IsOpen(0.f));
	R.Open(2, 0.f, 3.5f);
	TestTrue(TEXT("open"), R.IsOpen(1.f));
	TestFalse(TEXT("first recast isn't the last"), R.Spend());
	TestEqual(TEXT("part 1"), R.Part, 1);
	TestTrue(TEXT("second is the last"), R.Spend());
	TestFalse(TEXT("spent"), R.IsOpen(1.f));
	R.Open(1, 0.f, 3.f);
	TestFalse(TEXT("the window closes"), R.IsOpen(3.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelKitScalingTest, "Babel.Skills.Kit.Scaling", BabelKitTestFlags)
bool FBabelKitScalingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("shield +3 per mod"), BabelAbilityKit::ShieldFor(30.f, 3), 39.f, 0.001f);
	TestEqual(TEXT("a weak stat never halves it past half"), BabelAbilityKit::ShieldFor(30.f, -10), 15.f, 0.001f);
	TestEqual(TEXT("stun +6% per mod"), BabelAbilityKit::StunFor(1.f, 5), 1.3f, 0.001f);
	TestEqual(TEXT("stuns cap"), BabelAbilityKit::StunFor(2.f, 20), 2.5f, 0.001f);
	TestEqual(TEXT("execute +2 per mod"), BabelAbilityKit::ExecuteFor(25.f, 3), 31.f, 0.001f);
	TestTrue(TEXT("bosses shrug most of a stun"), BabelAbilityKit::StunOnBody(1.f, true) < 0.5f);

	float Shield = 10.f;
	TestEqual(TEXT("shield soaks"), BabelAbilityKit::Absorb(Shield, 6), 0);
	TestEqual(TEXT("what's left"), Shield, 4.f, 0.001f);
	TestEqual(TEXT("overflow gets through"), BabelAbilityKit::Absorb(Shield, 9), 5);
	TestEqual(TEXT("broken"), Shield, 0.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelKitSchoolsTest, "Babel.Skills.Kit.StatSchools", BabelKitTestFlags)
bool FBabelKitSchoolsTest::RunTest(const FString& Parameters)
{
	// Every skill sticks to its school: it scales with the school's stat, and that stat is its highest requirement.
	const auto Asked = [](const FBabelStatRequirement& R, EBabelStat Stat)
	{
		switch (Stat)
		{
		case EBabelStat::Strength:     return R.Strength;
		case EBabelStat::Dexterity:    return R.Dexterity;
		case EBabelStat::Intelligence: return R.Intelligence;
		case EBabelStat::Luck:         return R.Luck;
		default:                       return 0;
		}
	};
	int32 Charges = 0, Recasts = 0, Stuns = 0, Shields = 0, Executes = 0;
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		const FString Name = Def.Id.ToString();
		const EBabelStat SchoolStat = BabelSkills::SchoolStat(Def.School);
		TestTrue(*FString::Printf(TEXT("%s: scales with its school's stat"), *Name), Def.Move.Hit.ScalingStat == SchoolStat);
		const int32 Own = Asked(Def.Requirement, SchoolStat);
		TestTrue(*FString::Printf(TEXT("%s: asks for its school's stat"), *Name), Own > 0);
		for (const EBabelStat Other : { EBabelStat::Strength, EBabelStat::Dexterity, EBabelStat::Intelligence, EBabelStat::Luck })
		{
			TestTrue(*FString::Printf(TEXT("%s: no other stat asked above its own"), *Name), Asked(Def.Requirement, Other) <= Own);
		}
		Charges += Def.Move.Charges > 1 ? 1 : 0;
		Recasts += Def.Move.Recasts > 0 ? 1 : 0;
		Stuns += (Def.Move.Hit.StunSeconds > 0.f || Def.Move.FinalRecastStun > 0.f) ? 1 : 0;
		Shields += Def.Move.Buff.Shield > 0.f ? 1 : 0;
		Executes += Def.Move.Hit.MissingHealthPct > 0.f ? 1 : 0;
		if (Def.Move.Recasts > 0)
		{
			TestTrue(*FString::Printf(TEXT("%s: a recast window you can use"), *Name), Def.Move.RecastWindow >= 2.f);
		}
	}
	TestTrue(TEXT("charge skills"), Charges >= 2);
	TestTrue(TEXT("recast skills"), Recasts >= 2);
	TestTrue(TEXT("stun skills"), Stuns >= 3);
	TestTrue(TEXT("shield skills"), Shields >= 2);
	TestTrue(TEXT("an execute"), Executes >= 1);
	TestTrue(TEXT("at least 40 skills"), BabelSkillCatalog::Skills().Num() >= 40);
	return true;
}

#endif
