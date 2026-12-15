#include "Misc/AutomationTest.h"
#include "Data/BabelMasteries.h"
#include "Data/BabelSkillCatalog.h"
#include "Progression/BabelBuildComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelMasteryTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	/** Every rank-5 version of a skill: one per rune, or the bare skill when it has none. */
	TArray<FBabelLearnedSkill> RankFiveVersions(const FBabelSkillDef& Def)
	{
		TArray<FBabelLearnedSkill> Out;
		const int32 Runes = FMath::Max(1, Def.Runes.Num());
		for (int32 r = 0; r < Runes; ++r)
		{
			FBabelLearnedSkill L;
			L.Id = Def.Id;
			L.Rank = BabelSkills::MaxRank;
			L.Rune = Def.Runes.Num() ? r : INDEX_NONE;
			Out.Add(L);
		}
		return Out;
	}

	/** True if the Mastery changed anything a player would notice. */
	bool Changed(const FBabelWeaponArt& A, const FBabelWeaponArt& B)
	{
		return A.Hit.BaseDamage != B.Hit.BaseDamage || !FMath::IsNearlyEqual(A.Cooldown, B.Cooldown) || A.bEcho != B.bEcho
			|| A.bHyperArmor != B.bHyperArmor || !FMath::IsNearlyEqual(A.HealPerHit, B.HealPerHit) || A.Count != B.Count
			|| !FMath::IsNearlyEqual(A.Hit.Knockback, B.Hit.Knockback) || !FMath::IsNearlyEqual(A.LingerSeconds, B.LingerSeconds)
			|| !FMath::IsNearlyEqual(A.TravelDistance, B.TravelDistance) || !FMath::IsNearlyEqual(A.Buff.Duration, B.Buff.Duration)
			|| !FMath::IsNearlyEqual(A.Hit.PoiseDamage, B.Hit.PoiseDamage) || !FMath::IsNearlyEqual(A.StaminaPerHit, B.StaminaPerHit)
			|| !FMath::IsNearlyEqual(A.CooldownRefundPerHit, B.CooldownRefundPerHit) || !FMath::IsNearlyEqual(A.Buff.HealOnCast, B.Buff.HealOnCast);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMasteryCatalogTest, "Babel.Skills.Masteries.Catalog", BabelMasteryTestFlags)
bool FBabelMasteryCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	for (const FBabelSkillRune& M : BabelMasteries::All())
	{
		TestFalse(*FString::Printf(TEXT("%s: unique"), *M.Id.ToString()), Ids.Contains(M.Id));
		Ids.Add(M.Id);
		TestFalse(*FString::Printf(TEXT("%s: has a name"), *M.Id.ToString()), M.Name.IsEmpty());
		TestFalse(*FString::Printf(TEXT("%s: says what it does"), *M.Id.ToString()), M.Description.IsEmpty());
		TestTrue(*FString::Printf(TEXT("%s: findable"), *M.Id.ToString()), BabelMasteries::Find(M.Id) == &M);
		// Not a bullet hell: at most one more projectile.
		TestTrue(*FString::Printf(TEXT("%s: adds at most one projectile"), *M.Id.ToString()), M.CountBonus <= 1);
	}
	TestTrue(TEXT("at least eight Masteries"), Ids.Num() >= 8);
	TestTrue(TEXT("None finds nothing"), BabelMasteries::Find(NAME_None) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMasteryCoverageTest, "Babel.Skills.Masteries.EverySkillHasOne", BabelMasteryTestFlags)
bool FBabelMasteryCoverageTest::RunTest(const FString& Parameters)
{
	int32 Versions = 0;
	int32 RealChoices = 0;
	TSet<FName> Reached;
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		for (const FBabelLearnedSkill& L : RankFiveVersions(Def))
		{
			++Versions;
			const TArray<FName> Options = BabelMasteries::OptionsFor(L);
			const FString Name = FString::Printf(TEXT("%s rune %d"), *Def.Id.ToString(), L.Rune);
			TestTrue(*FString::Printf(TEXT("%s: offers a Mastery"), *Name), Options.Num() >= 1);
			TestTrue(*FString::Printf(TEXT("%s: offers at most three"), *Name), Options.Num() <= BabelMasteries::OfferCount);
			TestTrue(*FString::Printf(TEXT("%s: offers are stable"), *Name), Options == BabelMasteries::OptionsFor(L));
			RealChoices += Options.Num() >= 2 ? 1 : 0;

			FBabelWeaponArt Bare;
			BabelSkills::BuildMove(L, Bare);
			for (const FName& Id : Options)
			{
				Reached.Add(Id);
				FBabelLearnedSkill With = L;
				With.Mastery = Id;
				FBabelWeaponArt After;
				TestTrue(*FString::Printf(TEXT("%s + %s builds"), *Name, *Id.ToString()), BabelSkills::BuildMove(With, After));
				TestTrue(*FString::Printf(TEXT("%s + %s changes the move"), *Name, *Id.ToString()), Changed(Bare, After));
				TestTrue(*FString::Printf(TEXT("%s + %s keeps volleys readable"), *Name, *Id.ToString()),
					After.Count <= FMath::Max(BabelMasteries::MaxVolleyCount, Bare.Count));
				TestTrue(*FString::Printf(TEXT("%s + %s keeps a real cooldown"), *Name, *Id.ToString()), After.Cooldown >= 1.f);
			}
		}
	}
	// Most skills get a real choice; a few single-purpose ones (a pure buff) get the one that fits.
	TestTrue(FString::Printf(TEXT("most rank-5 skills choose between Masteries (%d of %d)"), RealChoices, Versions), RealChoices * 4 >= Versions * 3);
	TestTrue(FString::Printf(TEXT("most Masteries reachable (%d)"), Reached.Num()), Reached.Num() >= BabelMasteries::All().Num() - 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMasteryRankTest, "Babel.Skills.Masteries.OnlyAtRankFive", BabelMasteryTestFlags)
bool FBabelMasteryRankTest::RunTest(const FString& Parameters)
{
	const FBabelSkillDef& Def = BabelSkillCatalog::Skills()[0];
	FBabelLearnedSkill L;
	L.Id = Def.Id;
	L.Rune = Def.Runes.Num() ? 0 : INDEX_NONE;
	for (int32 Rank = 1; Rank < BabelSkills::MaxRank; ++Rank)
	{
		L.Rank = Rank;
		TestFalse(*FString::Printf(TEXT("rank %d: no Mastery yet"), Rank), BabelMasteries::NeedsMastery(L));
	}
	L.Rank = BabelSkills::MaxRank;
	TestTrue(TEXT("rank 5 asks for one"), BabelMasteries::NeedsMastery(L));
	const TArray<FName> Options = BabelMasteries::OptionsFor(L);
	if (Options.Num())
	{
		L.Mastery = Options[0];
		TestFalse(TEXT("chosen: asks no more"), BabelMasteries::NeedsMastery(L));
		TestFalse(TEXT("named on the sheet"), BabelMasteries::NameOf(L).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMasteryFitTest, "Babel.Skills.Masteries.FitTheMove", BabelMasteryTestFlags)
bool FBabelMasteryFitTest::RunTest(const FString& Parameters)
{
	const FBabelSkillRune* Twin = BabelMasteries::Find("TwinCast");
	const FBabelSkillRune* Hymn = BabelMasteries::Find("ShieldHymn");
	const FBabelSkillRune* Seekers = BabelMasteries::Find("Seekers");
	const FBabelSkillRune* Wind = BabelMasteries::Find("Windborne");
	if (!TestNotNull(TEXT("Twin Cast"), Twin) || !TestNotNull(TEXT("Shield Hymn"), Hymn) || !TestNotNull(TEXT("Seekers"), Seekers) || !TestNotNull(TEXT("Windborne"), Wind))
	{
		return false;
	}

	FBabelWeaponArt Burst;
	Burst.Kind = EBabelArtKind::Burst;
	Burst.Hit.BaseDamage = 8;
	Burst.Cooldown = 8.f;
	TestTrue(TEXT("a burst can twin cast"), BabelMasteries::Fits(*Twin, Burst));
	Burst.bEcho = true;
	TestFalse(TEXT("but not if it already echoes"), BabelMasteries::Fits(*Twin, Burst));
	TestFalse(TEXT("a burst isn't a movement skill"), BabelMasteries::Fits(*Wind, Burst));

	FBabelWeaponArt Cry;
	Cry.Kind = EBabelArtKind::Warcry;
	Cry.Buff.Duration = 5.f;
	TestTrue(TEXT("a war cry can become a shield wall"), BabelMasteries::Fits(*Hymn, Cry));
	TestFalse(TEXT("a war cry with no damage can't twin cast"), BabelMasteries::Fits(*Twin, Cry));

	FBabelWeaponArt Volley;
	Volley.Kind = EBabelArtKind::Volley;
	Volley.Hit.BaseDamage = 4;
	Volley.Count = 3;
	TestTrue(TEXT("three bolts can become four seekers"), BabelMasteries::Fits(*Seekers, Volley));
	Volley.Count = 4;
	TestFalse(TEXT("four bolts never become five"), BabelMasteries::Fits(*Seekers, Volley));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMasteryBuildTest, "Babel.Skills.Masteries.ChosenOnTheBuild", BabelMasteryTestFlags)
bool FBabelMasteryBuildTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Fizz"));
	if (!TestEqual(TEXT("starting skill"), Build->GetSkills().Num(), 1))
	{
		return false;
	}
	const FName Skill = Build->GetSkills()[0].Id;
	TestTrue(TEXT("nothing waiting at rank 1"), Build->GetSkillAwaitingMastery().IsNone());
	while (Build->FindLearnedSkill(Skill)->Rank < BabelSkills::MaxRank)
	{
		if (!Build->GetSkillAwaitingRune().IsNone())
		{
			TestTrue(TEXT("rune at rank 3"), Build->ChooseRune(Skill, 0));
		}
		if (!Build->RankUpSkill(Skill))
		{
			break;
		}
	}
	TestEqual(TEXT("reached rank 5"), Build->FindLearnedSkill(Skill)->Rank, BabelSkills::MaxRank);
	TestTrue(TEXT("the skill waits for its Mastery"), Build->GetSkillAwaitingMastery() == Skill);

	const TArray<FName> Options = BabelMasteries::OptionsFor(*Build->FindLearnedSkill(Skill));
	FName NotOffered;
	for (const FBabelSkillRune& M : BabelMasteries::All())
	{
		if (!Options.Contains(M.Id))
		{
			NotOffered = M.Id;
			break;
		}
	}
	if (!NotOffered.IsNone())
	{
		TestFalse(TEXT("can't take a Mastery that wasn't offered"), Build->ChooseMastery(Skill, NotOffered));
	}
	if (Options.Num())
	{
		FBabelWeaponArt Before;
		Build->BuildSkillMove(0, Before);
		TestTrue(TEXT("takes an offered one"), Build->ChooseMastery(Skill, Options[0]));
		TestTrue(TEXT("kept"), Build->FindLearnedSkill(Skill)->Mastery == Options[0]);
		TestTrue(TEXT("nothing waiting after"), Build->GetSkillAwaitingMastery().IsNone());
		TestFalse(TEXT("can't take a second"), Build->ChooseMastery(Skill, Options.Last()));
		FBabelWeaponArt After;
		Build->BuildSkillMove(0, After);
		TestTrue(TEXT("the bar's move changed"), Changed(Before, After));
	}
	return true;
}

#endif
