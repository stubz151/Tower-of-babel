#include "Misc/AutomationTest.h"
#include "Data/BabelAttunement.h"
#include "Data/BabelSkillCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelTraditionTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTraditionCatalogTest, "Babel.Spells.Traditions.Catalog", BabelTraditionTestFlags)
bool FBabelTraditionCatalogTest::RunTest(const FString& Parameters)
{
	struct FExpect { EBabelSkillSchool School; EBabelForce Force; };
	const FExpect Traditions[] = {
		{ EBabelSkillSchool::Draconic, EBabelForce::Spirit },
		{ EBabelSkillSchool::Faith, EBabelForce::Angelic },
		{ EBabelSkillSchool::Infernal, EBabelForce::Demonic } };
	for (const FExpect& T : Traditions)
	{
		const FString Name = BabelSkills::SchoolName(T.School);
		TSet<FString> Circles;
		TSet<int32> Roles;
		int32 Count = 0;
		for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
		{
			if (Def.School != T.School)
			{
				continue;
			}
			++Count;
			Circles.Add(BabelAttunement::Circle(Def));
			Roles.Add(static_cast<int32>(BabelSkills::RoleOf(Def.Move)));
			TestTrue(*FString::Printf(TEXT("%s answers its force"), *Def.Id.ToString()), Def.Force == T.Force);
			TestFalse(*FString::Printf(TEXT("%s says its circle"), *Def.Id.ToString()), Def.Move.Description.ToString().IsEmpty());
		}
		TestEqual(*FString::Printf(TEXT("%s: eight spells"), *Name), Count, 8);
		TestEqual(*FString::Printf(TEXT("%s: all three circles"), *Name), Circles.Num(), 3);
		TestTrue(*FString::Printf(TEXT("%s: plays more than one way"), *Name), Roles.Num() >= 3);
		TestFalse(*FString::Printf(TEXT("%s: a creed"), *Name), BabelAttunement::Creed(T.School).IsEmpty());
	}
	TestTrue(TEXT("68 skills and spells"), BabelSkillCatalog::Skills().Num() >= 68);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAttunementTest, "Babel.Spells.Traditions.Attunement", BabelTraditionTestFlags)
bool FBabelAttunementTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("one is nothing"), BabelAttunement::TierFor(1), 0);
	TestEqual(TEXT("two is minor"), BabelAttunement::TierFor(2), 1);
	TestEqual(TEXT("three still minor"), BabelAttunement::TierFor(3), 1);
	TestEqual(TEXT("four is major"), BabelAttunement::TierFor(4), 2);

	TArray<FBabelLearnedSkill> Bar;
	for (const TCHAR* Id : { TEXT("CinderBreath"), TEXT("Wyrmclaw"), TEXT("MendingLight") })
	{
		FBabelLearnedSkill L;
		L.Id = FName(Id);
		Bar.Add(L);
	}
	TestEqual(TEXT("two draconic on the bar"), BabelAttunement::CountOnBar(Bar, EBabelSkillSchool::Draconic), 2);
	TestEqual(TEXT("one faith"), BabelAttunement::CountOnBar(Bar, EBabelSkillSchool::Faith), 1);

	FBabelWeaponArt Base;
	Base.Kind = EBabelArtKind::Burst;
	Base.Shape.Radius = 300.f;
	Base.Hit.BaseDamage = 8;
	Base.Hit.DiceCount = 1;
	Base.Hit.DiceSides = 6;
	Base.Cooldown = 10.f;
	Base.StaminaCost = 20.f;

	for (int32 s = 0; s < static_cast<int32>(EBabelSkillSchool::Count); ++s)
	{
		const EBabelSkillSchool School = static_cast<EBabelSkillSchool>(s);
		const FString Name = BabelSkills::SchoolName(School);
		FBabelWeaponArt None = Base;
		BabelAttunement::Apply(School, 1, None);
		TestEqual(*FString::Printf(TEXT("%s: one on the bar changes nothing"), *Name), None.Cooldown, Base.Cooldown);
		TestEqual(*FString::Printf(TEXT("%s: one on the bar changes nothing (shape)"), *Name), None.Shape.Radius, Base.Shape.Radius);

		FBabelWeaponArt Minor = Base;
		BabelAttunement::Apply(School, 2, Minor);
		FBabelWeaponArt Major = Base;
		BabelAttunement::Apply(School, 4, Major);
		const bool bMinorChanged = Minor.Cooldown != Base.Cooldown || Minor.Shape.Radius != Base.Shape.Radius || Minor.StaminaCost != Base.StaminaCost
			|| Minor.Hit.DiceSides != Base.Hit.DiceSides || Minor.bHyperArmor != Base.bHyperArmor || Minor.HealPerHit != Base.HealPerHit
			|| Minor.Hit.MissingHealthPct != Base.Hit.MissingHealthPct;
		const bool bMajorMore = Major.bEcho != Minor.bEcho || Major.bHyperArmor != Minor.bHyperArmor || Major.Charges != Minor.Charges
			|| Major.Hit.DiceCount != Minor.Hit.DiceCount || Major.Shape.Radius != Minor.Shape.Radius || Major.Hit.StunSeconds != Minor.Hit.StunSeconds
			|| Major.Cooldown != Minor.Cooldown;
		TestTrue(*FString::Printf(TEXT("%s: the minor attunement does something"), *Name), bMinorChanged);
		TestTrue(*FString::Printf(TEXT("%s: the major attunement adds more"), *Name), bMajorMore);
		TestFalse(*FString::Printf(TEXT("%s: described"), *Name), BabelAttunement::Describe(School, 1).IsEmpty() || BabelAttunement::Describe(School, 2).IsEmpty());
	}
	return true;
}

#endif
