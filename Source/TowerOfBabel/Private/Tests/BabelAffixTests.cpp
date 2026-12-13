#include "Misc/AutomationTest.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelEnemyCatalog.h"
#include "Data/BabelSkillCatalog.h"
#include "Game/BabelGameMode.h"
#include "Progression/BabelBuildComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelAffixTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelNewMovesFairTest, "Babel.Enemies.NewMovesAreFair", BabelAffixTestFlags)
bool FBabelNewMovesFairTest::RunTest(const FString& Parameters)
{
	int32 Crosses = 0, Vortexes = 0, Summons = 0;
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::Enemies())
	{
		for (const FBabelEnemyAttackDef& A : E.Attacks)
		{
			const FString Name = FString::Printf(TEXT("%s/%s"), *E.Id.ToString(), *A.Name.ToString());
			switch (A.Move)
			{
			case EBabelEnemyMove::Cross:
			{
				++Crosses;
				TestTrue(Name + TEXT(": at least two spokes"), A.Count >= 2);
				// Halfway down the spokes there must be a gap wider than a body between neighbours.
				const float Half = A.Shape.Length * 0.5f;
				const float Chord = 2.f * Half * FMath::Sin(PI / FMath::Max(2, A.Count));
				TestTrue(Name + TEXT(": room to stand between spokes"), Chord - A.Shape.Width >= 120.f);
				break;
			}
			case EBabelEnemyMove::Vortex:
				++Vortexes;
				// The pull must be beatable on foot (champions walk at 380-420).
				TestTrue(Name + TEXT(": pull slower than walking"), A.Speed > 0.f && A.Speed < 330.f);
				TestTrue(Name + TEXT(": long enough to read and leave"), A.Telegraph >= 1.f);
				break;
			case EBabelEnemyMove::Summon:
			{
				++Summons;
				const FBabelEnemyDef* Called = BabelEnemyCatalog::FindEnemy(A.SummonId);
				TestNotNull(Name + TEXT(": summons something real"), Called);
				if (Called)
				{
					TestFalse(Name + TEXT(": summons aren't elites"), Called->bElite);
					TestFalse(Name + TEXT(": summons can't summon (no chains)"),
						Called->Attacks.ContainsByPredicate([](const FBabelEnemyAttackDef& X) { return X.Move == EBabelEnemyMove::Summon; }));
				}
				TestTrue(Name + TEXT(": a long cooldown"), A.Cooldown >= 10.f);
				break;
			}
			default:
				break;
			}
		}
	}
	TestTrue(TEXT("crosses exist"), Crosses >= 3);
	TestTrue(TEXT("vortexes exist"), Vortexes >= 3);
	TestTrue(TEXT("summoners exist"), Summons >= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAffixRollTest, "Babel.Enemies.AffixRolls", BabelAffixTestFlags)
bool FBabelAffixRollTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(99);
	TestEqual(TEXT("no affixes on floor 1 elites"), BabelEnemyCatalog::RollAffixes(true, 0, Rng).Num(), 0);
	TestEqual(TEXT("one on floor 2 elites"), BabelEnemyCatalog::RollAffixes(true, 1, Rng).Num(), 1);
	TestEqual(TEXT("two from floor 5"), BabelEnemyCatalog::RollAffixes(true, 4, Rng).Num(), 2);

	int32 Champions = 0;
	for (int32 i = 0; i < 2000; ++i)
	{
		TestEqual(TEXT("regulars on floor 1-3 are plain"), BabelEnemyCatalog::RollAffixes(false, 2, Rng).Num(), 0);
		const TArray<EBabelEliteAffix> Deep = BabelEnemyCatalog::RollAffixes(false, 6, Rng, /*bAllowSplitter*/ false);
		Champions += Deep.Num() > 0 ? 1 : 0;
		TestFalse(TEXT("splitter can be ruled out"), Deep.Contains(EBabelEliteAffix::Splitter));

		const TArray<EBabelEliteAffix> Two = BabelEnemyCatalog::RollAffixes(true, 6, Rng);
		TestTrue(TEXT("never the same affix twice"), Two.Num() < 2 || Two[0] != Two[1]);
		TestFalse(TEXT("never None"), Two.Contains(EBabelEliteAffix::None));
	}
	TestTrue(TEXT("champions are rare but real deep in the Tower"), Champions > 50 && Champions < 600);

	for (uint8 i = 1; i < static_cast<uint8>(EBabelEliteAffix::Count); ++i)
	{
		const EBabelEliteAffix A = static_cast<EBabelEliteAffix>(i);
		TestFalse(TEXT("every affix has a name"), BabelEnemyCatalog::AffixName(A).IsEmpty());
	}
	FBabelEnemyAttackDef Extra;
	TestTrue(TEXT("mortar adds an attack"), BabelEnemyCatalog::AffixAttack(EBabelEliteAffix::Mortar, Extra));
	TestTrue(TEXT("mortar telegraph is fair"), Extra.Telegraph >= 0.5f && Extra.Count >= 1);
	TestTrue(TEXT("teleporter adds a blink"), BabelEnemyCatalog::AffixAttack(EBabelEliteAffix::Teleporter, Extra) && Extra.Move == EBabelEnemyMove::Blink);
	TestFalse(TEXT("molten adds none"), BabelEnemyCatalog::AffixAttack(EBabelEliteAffix::Molten, Extra));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelRerollTest, "Babel.Run.RerollsScaleWithLuck", BabelAffixTestFlags)
bool FBabelRerollTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("LUCK 10: one"), ABabelGameMode::StartingRerolls(10), 1);
	TestEqual(TEXT("LUCK 8: still one"), ABabelGameMode::StartingRerolls(8), 1);
	TestEqual(TEXT("LUCK 14: three"), ABabelGameMode::StartingRerolls(14), 3);
	TestEqual(TEXT("LUCK 17: four"), ABabelGameMode::StartingRerolls(17), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillAugmentTest, "Babel.Skills.SkillAugments", BabelAffixTestFlags)
bool FBabelSkillAugmentTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Id : { TEXT("Bloodrush"), TEXT("RuneResonance"), TEXT("EchoChamber"), TEXT("FollowThrough"), TEXT("QuickStudy"), TEXT("Wellspring"), TEXT("KeenMind") })
	{
		TestNotNull(FString::Printf(TEXT("%s exists"), Id), BabelCatalog::FindAugment(FName(Id)));
	}

	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Fizz")); // Frost Nova; INT 17, DEX 14
	FBabelWeaponArt Before;
	Build->BuildSkillMove(0, Before);

	TestTrue(TEXT("Wellspring"), Build->AddAugment("Wellspring"));
	FBabelWeaponArt Cheaper;
	Build->BuildSkillMove(0, Cheaper);
	TestTrue(TEXT("Wellspring cuts stamina"), Cheaper.StaminaCost < Before.StaminaCost);
	TestTrue(TEXT("skill hits are marked"), Cheaper.Hit.bIsSkill);

	Build->AdvanceSkill("FrostNova");
	Build->AdvanceSkill("FrostNova");
	Build->ChooseRune("FrostNova", 1); // Shatterpoint
	FBabelWeaponArt Runed;
	Build->BuildSkillMove(0, Runed);
	TestTrue(TEXT("Rune Resonance"), Build->AddAugment("RuneResonance"));
	FBabelWeaponArt Resonant;
	Build->BuildSkillMove(0, Resonant);
	TestEqual(TEXT("runed skills +2"), Resonant.Hit.BaseDamage, Runed.Hit.BaseDamage + 2);

	FBabelAttack SkillHit = Resonant.Hit;
	const int32 PlainCrit = Build->MakeRollContext(SkillHit).CritThreshold;
	if (Build->Qualifies("KeenMind"))
	{
		Build->AddAugment("KeenMind");
		TestEqual(TEXT("Keen Mind lowers skill crits"), Build->MakeRollContext(SkillHit).CritThreshold, PlainCrit - 2);
		FBabelAttack Swing = SkillHit;
		Swing.bIsSkill = false;
		TestTrue(TEXT("but not weapon swings"), Build->MakeRollContext(Swing).CritThreshold >= PlainCrit);
	}
	return true;
}

#endif
