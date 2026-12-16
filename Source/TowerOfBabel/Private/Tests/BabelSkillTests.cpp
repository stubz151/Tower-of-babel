#include "Misc/AutomationTest.h"
#include "Animation/AnimMontage.h"
#include "Animation/BabelAnimSet.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelSkillCatalog.h"
#include "Progression/BabelBuildComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelSkillTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillCatalogTest, "Babel.Skills.CatalogIsWellFormed", BabelSkillTestFlags)
bool FBabelSkillCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	TSet<FName> RuneIds;
	int32 PerSchool[static_cast<int32>(EBabelSkillSchool::Count)] = {};
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		const FString Name = Def.Id.ToString();
		TestFalse(FString::Printf(TEXT("%s: unique id"), *Name), Ids.Contains(Def.Id));
		Ids.Add(Def.Id);
		TestTrue(FString::Printf(TEXT("%s: has a name"), *Name), Def.Move.IsValid());
		TestFalse(FString::Printf(TEXT("%s: has a description"), *Name), Def.Move.Description.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s: has a cooldown"), *Name), Def.Move.Cooldown > 0.f);
		TestTrue(FString::Printf(TEXT("%s: asks for at least one stat"), *Name), Def.Requirement.NumStatsRequired() >= 1);
		TestEqual(FString::Printf(TEXT("%s: two runes"), *Name), Def.Runes.Num(), 2);
		for (const FBabelSkillRune& Rune : Def.Runes)
		{
			TestFalse(FString::Printf(TEXT("%s: unique rune id %s"), *Name, *Rune.Id.ToString()), RuneIds.Contains(Rune.Id));
			RuneIds.Add(Rune.Id);
		}
		// Anything that isn't a pure buff must hit something, and must have a shape or be a volley.
		const bool bPureBuff = Def.Move.Kind == EBabelArtKind::Warcry && !Def.Move.UsesArea();
		if (bPureBuff)
		{
			TestTrue(FString::Printf(TEXT("%s: a pure buff has a buff"), *Name), Def.Move.Buff.HasDuration());
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s: deals damage"), *Name), Def.Move.Hit.BaseDamage > 0 || Def.Move.Hit.DiceCount > 0);
			TestTrue(FString::Printf(TEXT("%s: has a shape or is a volley"), *Name),
				Def.Move.Kind == EBabelArtKind::Volley || Def.Move.Shape.Radius > 0.f || Def.Move.Shape.Length > 0.f);
		}
		if (Def.Move.Kind == EBabelArtKind::Leap || Def.Move.Kind == EBabelArtKind::Blink)
		{
			TestTrue(FString::Printf(TEXT("%s: travels"), *Name), Def.Move.TravelDistance > 0.f);
		}
		if (Def.Move.Kind == EBabelArtKind::Zone)
		{
			TestTrue(FString::Printf(TEXT("%s: a zone lingers"), *Name), Def.Move.LingerSeconds > 0.f);
		}
		++PerSchool[static_cast<int32>(Def.School)];
	}
	for (int32 i = 0; i < static_cast<int32>(EBabelSkillSchool::Count); ++i)
	{
		TestTrue(FString::Printf(TEXT("school %d has at least 8 skills"), i), PerSchool[i] >= 8);
	}
	TestTrue(TEXT("at least 40 skills"), BabelSkillCatalog::Skills().Num() >= 40);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillStartTest, "Babel.Skills.EveryChampionStartsWithOneSkill", BabelSkillTestFlags)
bool FBabelSkillStartTest::RunTest(const FString& Parameters)
{
	for (const FBabelChampionDef& Champ : BabelCatalog::Champions())
	{
		TestNotNull(FString::Printf(TEXT("%s: starting skill exists"), *Champ.Id.ToString()), BabelSkillCatalog::FindSkill(Champ.StartingSkill));

		UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
		Build->InitFromChampion(Champ.Id);
		TestEqual(FString::Printf(TEXT("%s: one skill on the bar"), *Champ.Id.ToString()), Build->GetSkills().Num(), 1);
		if (Build->GetSkills().Num() == 1)
		{
			TestTrue(TEXT("it's the starting skill"), Build->GetSkills()[0].Id == Champ.StartingSkill);
			TestEqual(TEXT("at rank 1"), Build->GetSkills()[0].Rank, 1);
			FBabelWeaponArt Move;
			TestTrue(TEXT("builds a move"), Build->BuildSkillMove(0, Move));
			TestTrue(TEXT("the move is valid"), Move.IsValid());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillRankTest, "Babel.Skills.RanksGrowAndRuneGates", BabelSkillTestFlags)
bool FBabelSkillRankTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Brawn")); // Ground Slam

	FBabelWeaponArt Rank1;
	Build->BuildSkillMove(0, Rank1);

	TestTrue(TEXT("rank 2"), Build->AdvanceSkill("GroundSlam"));
	TestTrue(TEXT("rank 3"), Build->AdvanceSkill("GroundSlam"));
	TestTrue(TEXT("waiting for a rune at rank 3"), Build->GetSkillAwaitingRune() == FName("GroundSlam"));
	TestFalse(TEXT("can't rank past a pending rune"), Build->AdvanceSkill("GroundSlam"));

	FBabelWeaponArt Rank3;
	Build->BuildSkillMove(0, Rank3);
	TestTrue(TEXT("ranks add damage"), Rank3.Hit.BaseDamage > Rank1.Hit.BaseDamage);
	TestTrue(TEXT("ranks shorten the cooldown"), Rank3.Cooldown < Rank1.Cooldown);
	TestTrue(TEXT("ranks widen the area"), Rank3.Shape.Radius > Rank1.Shape.Radius);

	TestFalse(TEXT("an invalid rune is refused"), Build->ChooseRune("GroundSlam", 5));
	TestTrue(TEXT("Aftershock"), Build->ChooseRune("GroundSlam", 0));
	TestTrue(TEXT("no rune pending"), Build->GetSkillAwaitingRune().IsNone());
	TestFalse(TEXT("the rune is locked in"), Build->ChooseRune("GroundSlam", 1));

	FBabelWeaponArt Runed;
	Build->BuildSkillMove(0, Runed);
	TestTrue(TEXT("Aftershock echoes"), Runed.bEcho);

	TestTrue(TEXT("rank 4"), Build->AdvanceSkill("GroundSlam"));
	TestTrue(TEXT("rank 5"), Build->AdvanceSkill("GroundSlam"));
	TestFalse(TEXT("rank 5 is the cap"), Build->AdvanceSkill("GroundSlam"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillOffersTest, "Babel.Skills.OffersRespectStatsAndSlots", BabelSkillTestFlags)
bool FBabelSkillOffersTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Brawn")); // STR 17, INT 10: no arcane skills
	FRandomStream Rng(1234);

	for (int32 Roll = 0; Roll < 30; ++Roll)
	{
		const TArray<FName> Offers = Build->RollSkillChoices(3, EBabelForce::Neutral, Rng);
		TestTrue(TEXT("three offers"), Offers.Num() == 3);
		bool bHasNew = false;
		for (const FName& Id : Offers)
		{
			TestTrue(FString::Printf(TEXT("%s is qualified for or already known"), *Id.ToString()),
				Build->QualifiesForSkill(Id) || Build->FindLearnedSkill(Id) != nullptr);
			bHasNew |= Build->FindLearnedSkill(Id) == nullptr;
		}
		TestTrue(TEXT("with room on the bar, at least one new skill is offered"), bHasNew);
	}

	// Fill the bar and check new skills stop appearing.
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		if (Build->HasFreeSkillSlot() && Build->QualifiesForSkill(Def.Id))
		{
			Build->LearnSkill(Def.Id);
		}
	}
	TestEqual(TEXT("bar is full"), Build->GetSkills().Num(), BabelSkills::MaxSlots);
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		if (!Build->FindLearnedSkill(Def.Id))
		{
			TestFalse(FString::Printf(TEXT("a fifth skill (%s) is refused"), *Def.Id.ToString()), Build->LearnSkill(Def.Id, /*bIgnoreRequirement*/ true));
		}
	}
	for (int32 Roll = 0; Roll < 10; ++Roll)
	{
		for (const FName& Id : Build->RollSkillChoices(3, EBabelForce::Neutral, Rng))
		{
			TestNotNull(TEXT("a full bar only offers rank-ups"), Build->FindLearnedSkill(Id));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillRuneMathTest, "Babel.Skills.RuneDeltasApply", BabelSkillTestFlags)
bool FBabelSkillRuneMathTest::RunTest(const FString& Parameters)
{
	FBabelWeaponArt Move;
	Move.Name = FText::FromString(TEXT("Test"));
	Move.Kind = EBabelArtKind::Volley;
	Move.Count = 1;
	Move.Cooldown = 3.f;
	Move.Hit.BaseDamage = 2;

	FBabelSkillRune Rune;
	Rune.CountBonus = 2;
	Rune.BonusDamage = -5;
	Rune.CooldownDelta = -10.f;
	Rune.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
	BabelSkills::ApplyRune(Rune, Move);

	TestEqual(TEXT("count grows"), Move.Count, 3);
	TestEqual(TEXT("damage never goes negative"), Move.Hit.BaseDamage, 0);
	TestTrue(TEXT("cooldown floors at 1s"), Move.Cooldown >= 1.f);
	TestTrue(TEXT("status replaced"), Move.Hit.OnHitStatus.Status == EBabelStatus::Chill);

	// Pull: Chain Hook's knockback is negative so targets come to you.
	const FBabelSkillDef* Hook = BabelSkillCatalog::FindSkill("ChainHook");
	TestNotNull(TEXT("chain hook exists"), Hook);
	if (Hook)
	{
		TestTrue(TEXT("chain hook pulls"), Hook->Move.Hit.Knockback < 0.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillRivalTest, "Babel.Skills.RivalsClimbToo", BabelSkillTestFlags)
bool FBabelSkillRivalTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Fizz"));
	FRandomStream Rng(77);
	Build->AutoAdvanceSkills(8, EBabelForce::Spirit, Rng);

	int32 TotalRanks = 0;
	for (const FBabelLearnedSkill& S : Build->GetSkills())
	{
		TotalRanks += S.Rank;
		TestFalse(FString::Printf(TEXT("%s: no rune left pending"), *S.Id.ToString()), BabelSkills::NeedsRune(S));
	}
	TestEqual(TEXT("eight picks = eight more ranks or skills"), TotalRanks, 1 + 8);
	TestTrue(TEXT("learned more than the starting skill"), Build->GetSkills().Num() > 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillMontageTest, "Babel.Skills.AnimSetPicksSkillMontage", BabelSkillTestFlags)
bool FBabelSkillMontageTest::RunTest(const FString& Parameters)
{
	UBabelAnimSet* Set = NewObject<UBabelAnimSet>();
	TestNull(TEXT("empty set stays procedural"), Set->PickSkillMontage("LeapStrike", EBabelArtKind::Leap));
	UAnimMontage* Slam = NewObject<UAnimMontage>();
	UAnimMontage* Leap = NewObject<UAnimMontage>();
	Set->SkillByKind.Add(EBabelArtKind::Leap, Slam);
	TestTrue(TEXT("by kind"), Set->PickSkillMontage("LeapStrike", EBabelArtKind::Leap) == Slam);
	Set->SkillOverrides.Add("LeapStrike", Leap);
	TestTrue(TEXT("override wins"), Set->PickSkillMontage("LeapStrike", EBabelArtKind::Leap) == Leap);
	return true;
}

#endif
