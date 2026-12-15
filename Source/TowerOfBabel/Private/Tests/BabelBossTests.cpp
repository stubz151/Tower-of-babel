#include "Misc/AutomationTest.h"
#include "Data/BabelEnemyCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelBossTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBossPhaseTest, "Babel.Boss.PhaseFor", BabelBossTestFlags)
bool FBabelBossPhaseTest::RunTest(const FString& Parameters)
{
	const TArray<float> T = { 0.66f, 0.33f };
	TestEqual(TEXT("full health: phase 0"), BabelEnemyCatalog::BossPhaseFor(1.f, T), 0);
	TestEqual(TEXT("just above the first notch"), BabelEnemyCatalog::BossPhaseFor(0.67f, T), 0);
	TestEqual(TEXT("on the first notch"), BabelEnemyCatalog::BossPhaseFor(0.66f, T), 1);
	TestEqual(TEXT("between notches"), BabelEnemyCatalog::BossPhaseFor(0.5f, T), 1);
	TestEqual(TEXT("below the last notch"), BabelEnemyCatalog::BossPhaseFor(0.1f, T), 2);
	TestEqual(TEXT("a big hit skips straight to the last phase"), BabelEnemyCatalog::BossPhaseFor(0.2f, T), 2);
	TestEqual(TEXT("no notches, one phase"), BabelEnemyCatalog::BossPhaseFor(0.1f, TArray<float>()), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelArchitectTest, "Babel.Boss.Architect", BabelBossTestFlags)
bool FBabelArchitectTest::RunTest(const FString& Parameters)
{
	const FBabelEnemyDef* A = BabelEnemyCatalog::FindEnemy(TEXT("Architect"));
	TestTrue(TEXT("the Architect exists"), A != nullptr);
	if (!A)
	{
		return false;
	}
	TestTrue(TEXT("is a boss"), A->bBoss);
	TestEqual(TEXT("one line per phase change"), A->PhaseLines.Num(), A->PhaseThresholds.Num());
	for (int32 i = 1; i < A->PhaseThresholds.Num(); ++i)
	{
		TestTrue(TEXT("thresholds go down"), A->PhaseThresholds[i] < A->PhaseThresholds[i - 1]);
	}
	if (!A->PhaseSummonId.IsNone())
	{
		const FBabelEnemyDef* Help = BabelEnemyCatalog::FindEnemy(A->PhaseSummonId);
		TestTrue(TEXT("summons something real"), Help != nullptr && !Help->bBoss);
	}

	// Every phase brings something new, and every phase has something to do at any range.
	for (int32 Phase = 0; Phase <= A->PhaseThresholds.Num(); ++Phase)
	{
		int32 New = 0;
		float Reach = 0.f;
		for (const FBabelEnemyAttackDef& Atk : A->Attacks)
		{
			New += Atk.MinPhase == Phase ? 1 : 0;
			Reach = Atk.MinPhase <= Phase ? FMath::Max(Reach, Atk.MaxRange) : Reach;
		}
		TestTrue(*FString::Printf(TEXT("phase %d adds attacks"), Phase + 1), New >= 2);
		TestTrue(*FString::Printf(TEXT("phase %d reaches across the arena"), Phase + 1), Reach >= 1000.f);
	}

	// Same fairness rules as every other enemy.
	for (const FBabelEnemyAttackDef& Atk : A->Attacks)
	{
		const FString Name = Atk.Name.ToString();
		TestTrue(*(Name + TEXT(" telegraph >= 0.5 s")), Atk.Telegraph >= 0.5f);
		TestTrue(*(Name + TEXT(" recovery >= 0.5 s")), Atk.Recovery >= 0.5f);
		TestTrue(*(Name + TEXT(" cooldown > telegraph")), Atk.Cooldown > Atk.Telegraph);
		TestTrue(*(Name + TEXT(" max hit <= 30")), Atk.Hit.BaseDamage + Atk.Hit.DiceCount * Atk.Hit.DiceSides <= 30);
		if (Atk.Shape.Shape == EBabelTelegraphShape::Ring)
		{
			TestTrue(*(Name + TEXT(" ring has a hole you fit in")), Atk.Shape.InnerRadius >= 100.f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBossNotInWavesTest, "Babel.Boss.NeverInWaves", BabelBossTestFlags)
bool FBabelBossNotInWavesTest::RunTest(const FString& Parameters)
{
	for (const FBabelEnemyDef& B : BabelEnemyCatalog::Bosses())
	{
		for (EBabelForce Force : { EBabelForce::Neutral, EBabelForce::Angelic, EBabelForce::Demonic, EBabelForce::Spirit })
		{
			TestFalse(*FString::Printf(TEXT("%s not in a pool"), *B.Id.ToString()), BabelEnemyCatalog::PoolForForce(Force).Contains(B.Id));
		}
	}
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS
// Not a bullet hell: fewer, heavier, readable attacks. Every enemy and boss obeys these caps.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelNotBulletHellTest, "Babel.Enemies.NotBulletHell", BabelBossTestFlags)
bool FBabelNotBulletHellTest::RunTest(const FString& Parameters)
{
	TArray<const FBabelEnemyDef*> All;
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::Enemies()) All.Add(&E);
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::Bosses()) All.Add(&E);
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::MiniBosses()) All.Add(&E);
	for (const FBabelEnemyDef* E : All)
	{
		int32 Shooters = 0;
		for (const FBabelEnemyAttackDef& A : E->Attacks)
		{
			const FString Name = FString::Printf(TEXT("%s %s"), *E->Id.ToString(), *A.Name.ToString());
			switch (A.Move)
			{
			case EBabelEnemyMove::Projectile:
				++Shooters;
				TestTrue(*(Name + TEXT(": one projectile at a time")), A.Count <= 1);
				break;
			case EBabelEnemyMove::Barrage:
				TestTrue(*(Name + TEXT(": at most 3 circles")), A.Count <= 3);
				TestTrue(*(Name + TEXT(": circles are big and slow")), A.Shape.Radius >= 110.f && A.Stagger >= 0.15f);
				break;
			case EBabelEnemyMove::Cross:
				TestTrue(*(Name + TEXT(": at most 4 spokes")), A.Count <= 4);
				TestTrue(*(Name + TEXT(": spokes leave gaps")), A.Shape.Width >= 110.f);
				break;
			default:
				break;
			}
		}
		TestTrue(*FString::Printf(TEXT("%s: at most one shooting attack"), *E->Id.ToString()), Shooters <= 1);
	}
	return true;
}
#endif
