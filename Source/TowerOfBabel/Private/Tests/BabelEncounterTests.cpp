#include "Misc/AutomationTest.h"
#include "AI/BabelEnemyTactics.h"
#include "Data/BabelEnemyCatalog.h"
#include "Game/BabelEncounter.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelEncounterTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelRolesTest, "Babel.Encounter.EveryRoleExists", BabelEncounterTestFlags)
bool FBabelRolesTest::RunTest(const FString& Parameters)
{
	TSet<int32> Seen;
	for (const FBabelEnemyDef& Def : BabelEnemyCatalog::Enemies())
	{
		const EBabelEnemyRole Role = BabelEncounter::RoleOf(Def);
		Seen.Add(static_cast<int32>(Role));
		if (Def.bElite)
		{
			TestTrue(FString::Printf(TEXT("%s: elites are Elite"), *Def.Id.ToString()), Role == EBabelEnemyRole::Elite);
		}
	}
	TestTrue(TEXT("the roster covers at least 5 roles"), Seen.Num() >= 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFieldCapTest, "Babel.Encounter.FieldCapAndPacing", BabelEncounterTestFlags)
bool FBabelFieldCapTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("floor 1 cap"), BabelEncounter::FieldThreatCap(0), 3);
	TestTrue(TEXT("cap grows"), BabelEncounter::FieldThreatCap(6) > BabelEncounter::FieldThreatCap(0));
	TestTrue(TEXT("cap is bounded"), BabelEncounter::FieldThreatCap(50) <= 7);
	TestTrue(TEXT("reinforcements slow on floor 1"), BabelEncounter::ReinforceInterval(0) >= 3.f);
	TestTrue(TEXT("never faster than 2 s"), BabelEncounter::ReinforceInterval(50) >= 2.f);
	TestTrue(TEXT("small opening group"), BabelEncounter::OpeningGroupSize(0) <= 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCompositionTest, "Babel.Encounter.CompositionRules", BabelEncounterTestFlags)
bool FBabelCompositionTest::RunTest(const FString& Parameters)
{
	using R = EBabelEnemyRole;
	TestTrue(TEXT("one ranged on an empty field"), BabelEncounter::CanJoinField({}, R::Ranged, 3));
	TestFalse(TEXT("ranged can't outnumber melee"), BabelEncounter::CanJoinField({ R::Ranged }, R::Ranged, 3));
	TestTrue(TEXT("ranged joins two melee"), BabelEncounter::CanJoinField({ R::Brute, R::Skirmisher, R::Ranged }, R::Ranged, 6));
	TestFalse(TEXT("one summoner"), BabelEncounter::CanJoinField({ R::Summoner, R::Brute }, R::Summoner, 6));
	TestFalse(TEXT("one elite"), BabelEncounter::CanJoinField({ R::Elite }, R::Elite, 7));
	TestTrue(TEXT("brutes always welcome"), BabelEncounter::CanJoinField({ R::Brute, R::Brute }, R::Brute, 6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPlanWaveTest, "Babel.Encounter.PlannedWavesHaveAFrontline", BabelEncounterTestFlags)
bool FBabelPlanWaveTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(1234);
	for (int32 Trial = 0; Trial < 60; ++Trial)
	{
		const EBabelForce Force = static_cast<EBabelForce>(Trial % 4);
		const TArray<FName> Wave = BabelEncounter::PlanWave(Force, 3 + Trial % 6, Rng);
		if (Wave.Num() < 2)
		{
			continue;
		}
		bool bMelee = false;
		int32 Elites = 0;
		for (const FName& Id : Wave)
		{
			const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
			if (!TestNotNull(TEXT("known enemy"), Def))
			{
				return false;
			}
			const EBabelEnemyRole Role = BabelEncounter::RoleOf(*Def);
			bMelee |= Role == EBabelEnemyRole::Brute || Role == EBabelEnemyRole::Skirmisher || Role == EBabelEnemyRole::Elite;
			Elites += Def->bElite ? 1 : 0;
		}
		TestTrue(TEXT("a frontline"), bMelee);
		TestTrue(TEXT("at most one elite"), Elites <= 1);
		if (Elites == 1)
		{
			const FBabelEnemyDef* Last = BabelEnemyCatalog::FindEnemy(Wave.Last());
			TestTrue(TEXT("the elite comes last"), Last && Last->bElite);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelReinforceTest, "Babel.Encounter.ReinforcementsRespectTheCap", BabelEncounterTestFlags)
bool FBabelReinforceTest::RunTest(const FString& Parameters)
{
	// Find a threat-1 enemy and an elite to build a reserve.
	FName Cheap, Elite;
	for (const FBabelEnemyDef& Def : BabelEnemyCatalog::Enemies())
	{
		if (Cheap.IsNone() && !Def.bElite && Def.Threat == 1 && BabelEncounter::RoleOf(Def) == EBabelEnemyRole::Brute)
		{
			Cheap = Def.Id;
		}
		if (Elite.IsNone() && Def.bElite)
		{
			Elite = Def.Id;
		}
	}
	if (Cheap.IsNone() || Elite.IsNone())
	{
		AddWarning(TEXT("roster lacks a threat-1 brute or an elite; skipped"));
		return true;
	}
	const TArray<FName> Reserve = { Elite, Cheap };
	const TArray<EBabelEnemyRole> Field = { EBabelEnemyRole::Brute, EBabelEnemyRole::Brute };
	const int32 Pick = BabelEncounter::PickNextReinforcement(Reserve, Field, 2, 3);
	TestEqual(TEXT("the elite doesn't fit, the cheap one does"), Pick, 1);
	TestEqual(TEXT("a full field takes nobody"), BabelEncounter::PickNextReinforcement(Reserve, Field, 3, 3), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("an empty field always takes the next"), BabelEncounter::PickNextReinforcement(Reserve, {}, 0, 3), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSlotsTest, "Babel.Tactics.SlotsSpreadAroundTheTarget", BabelEncounterTestFlags)
bool FBabelSlotsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("alone: straight in"), BabelTactics::SlotAngle(0, 1), 0.f);
	TestEqual(TEXT("two: a 100 degree arc"), BabelTactics::SlotAngle(1, 2) - BabelTactics::SlotAngle(0, 2), 100.f);
	// Four or more surround evenly.
	TSet<int32> Angles;
	for (int32 i = 0; i < 4; ++i)
	{
		Angles.Add(FMath::RoundToInt(FRotator::ClampAxis(BabelTactics::SlotAngle(i, 4))));
	}
	TestEqual(TEXT("four distinct slots"), Angles.Num(), 4);
	TestTrue(TEXT("90 apart"), Angles.Contains(0) && Angles.Contains(90) && Angles.Contains(180) && Angles.Contains(270));

	TestTrue(TEXT("waiting melee hovers outside reach"),
		BabelTactics::EngageDistance(EBabelEnemyRole::Brute, 200.f, false) > BabelTactics::EngageDistance(EBabelEnemyRole::Brute, 200.f, true));
	TestTrue(TEXT("shooters keep distance"), BabelTactics::EngageDistance(EBabelEnemyRole::Ranged, 200.f, true) >= 500.f);
	TestTrue(TEXT("skirmishers steer quicker than brutes"),
		BabelTactics::SteeringResponsiveness(EBabelEnemyRole::Skirmisher) > BabelTactics::SteeringResponsiveness(EBabelEnemyRole::Brute));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAttackWeightTest, "Babel.Tactics.AttackVariety", BabelEncounterTestFlags)
bool FBabelAttackWeightTest::RunTest(const FString& Parameters)
{
	const float Fresh = BabelTactics::AttackWeight(1.f, false, 150.f, 0.f, 300.f);
	const float Repeat = BabelTactics::AttackWeight(1.f, true, 150.f, 0.f, 300.f);
	TestTrue(TEXT("repeating the last attack is less likely"), Repeat < Fresh * 0.5f);
	const float Edge = BabelTactics::AttackWeight(1.f, false, 295.f, 0.f, 300.f);
	TestTrue(TEXT("the right tool for the range is preferred"), Fresh > Edge);
	TestTrue(TEXT("only skirmishers hit and run"), BabelTactics::DisengagesAfterAttack(EBabelEnemyRole::Skirmisher)
		&& !BabelTactics::DisengagesAfterAttack(EBabelEnemyRole::Brute));
	TestTrue(TEXT("elites press hardest"), BabelTactics::PressChance(EBabelEnemyRole::Brute, true) > BabelTactics::PressChance(EBabelEnemyRole::Brute, false));
	return true;
}

#endif
