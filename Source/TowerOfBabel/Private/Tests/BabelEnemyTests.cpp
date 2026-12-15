#include "Misc/AutomationTest.h"
#include "Animation/BabelProceduralAnimComponent.h"
#include "Combat/BabelTelegraphShapes.h"
#include "Data/BabelEnemyCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelEnemyTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelShapeCircleTest, "Babel.Telegraph.Circle", BabelEnemyTestFlags)
bool FBabelShapeCircleTest::RunTest(const FString& Parameters)
{
	FBabelShapeParams P;
	P.Shape = EBabelTelegraphShape::Circle;
	P.Radius = 200.f;
	const FVector O = FVector::ZeroVector;
	const FVector F = FVector::ForwardVector;
	TestTrue(TEXT("centre is inside"), BabelShapes::IsInside(P, O, F, O));
	TestTrue(TEXT("edge is inside"), BabelShapes::IsInside(P, O, F, FVector(200.f, 0.f, 0.f)));
	TestFalse(TEXT("outside"), BabelShapes::IsInside(P, O, F, FVector(250.f, 0.f, 0.f)));
	TestTrue(TEXT("body radius overlaps the edge"), BabelShapes::IsInside(P, O, F, FVector(230.f, 0.f, 0.f), 40.f));
	TestTrue(TEXT("height is ignored"), BabelShapes::IsInside(P, O, F, FVector(0.f, 0.f, 500.f)));
	TestEqual(TEXT("escape distance from the centre is the radius"), BabelShapes::EscapeDistance(P, O, F, O), 200.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelShapeRingTest, "Babel.Telegraph.RingHoleIsSafe", BabelEnemyTestFlags)
bool FBabelShapeRingTest::RunTest(const FString& Parameters)
{
	FBabelShapeParams P;
	P.Shape = EBabelTelegraphShape::Ring;
	P.InnerRadius = 150.f;
	P.Radius = 500.f;
	const FVector O = FVector::ZeroVector;
	const FVector F = FVector::ForwardVector;
	TestFalse(TEXT("deep in the hole is safe"), BabelShapes::IsInside(P, O, F, FVector(50.f, 0.f, 0.f), 30.f));
	TestTrue(TEXT("straddling the hole's edge is hit"), BabelShapes::IsInside(P, O, F, FVector(140.f, 0.f, 0.f), 30.f));
	TestTrue(TEXT("in the band is hit"), BabelShapes::IsInside(P, O, F, FVector(0.f, 300.f, 0.f)));
	TestFalse(TEXT("beyond the edge is safe"), BabelShapes::IsInside(P, O, F, FVector(600.f, 0.f, 0.f)));
	// From the band the hole can be the closer escape.
	TestTrue(TEXT("escape into the hole is short"), BabelShapes::EscapeDistance(P, O, F, FVector(200.f, 0.f, 0.f)) < 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelShapeConeTest, "Babel.Telegraph.Cone", BabelEnemyTestFlags)
bool FBabelShapeConeTest::RunTest(const FString& Parameters)
{
	FBabelShapeParams P;
	P.Shape = EBabelTelegraphShape::Cone;
	P.Radius = 300.f;
	P.ConeHalfAngle = 45.f;
	const FVector O = FVector::ZeroVector;
	const FVector F = FVector::ForwardVector;
	TestTrue(TEXT("straight ahead"), BabelShapes::IsInside(P, O, F, FVector(200.f, 0.f, 0.f)));
	TestTrue(TEXT("30 degrees off"), BabelShapes::IsInside(P, O, F, FRotator(0.f, 30.f, 0.f).Vector() * 200.f));
	TestFalse(TEXT("60 degrees off"), BabelShapes::IsInside(P, O, F, FRotator(0.f, 60.f, 0.f).Vector() * 200.f));
	TestFalse(TEXT("behind"), BabelShapes::IsInside(P, O, F, FVector(-100.f, 0.f, 0.f)));
	TestFalse(TEXT("too far"), BabelShapes::IsInside(P, O, F, FVector(400.f, 0.f, 0.f)));
	TestTrue(TEXT("hugging the attacker counts"), BabelShapes::IsInside(P, O, F, FVector(-10.f, 0.f, 0.f), 40.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelShapeLineTest, "Babel.Telegraph.Line", BabelEnemyTestFlags)
bool FBabelShapeLineTest::RunTest(const FString& Parameters)
{
	FBabelShapeParams P;
	P.Shape = EBabelTelegraphShape::Line;
	P.Length = 800.f;
	P.Width = 160.f;
	const FVector O = FVector::ZeroVector;
	const FVector F = FVector(0.f, 1.f, 0.f); // facing +Y
	TestTrue(TEXT("in the lane"), BabelShapes::IsInside(P, O, F, FVector(0.f, 500.f, 0.f)));
	TestTrue(TEXT("lane edge"), BabelShapes::IsInside(P, O, F, FVector(79.f, 500.f, 0.f)));
	TestFalse(TEXT("beside the lane"), BabelShapes::IsInside(P, O, F, FVector(120.f, 500.f, 0.f)));
	TestFalse(TEXT("past the end"), BabelShapes::IsInside(P, O, F, FVector(0.f, 900.f, 0.f)));
	TestEqual(TEXT("sidestep distance from the centre line is half the width"),
		BabelShapes::EscapeDistance(P, O, F, FVector(0.f, 400.f, 0.f)), 80.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelShapeMeshTest, "Babel.Telegraph.MeshGrowsWithFill", BabelEnemyTestFlags)
bool FBabelShapeMeshTest::RunTest(const FString& Parameters)
{
	for (EBabelTelegraphShape Shape : { EBabelTelegraphShape::Circle, EBabelTelegraphShape::Cone, EBabelTelegraphShape::Line, EBabelTelegraphShape::Ring })
	{
		FBabelShapeParams P;
		P.Shape = Shape;
		P.InnerRadius = 100.f;
		TArray<FVector> V;
		TArray<int32> T;
		BabelShapes::BuildMesh(P, 0.f, V, T);
		TestEqual(TEXT("empty at fill 0"), V.Num(), 0);

		BabelShapes::BuildMesh(P, 1.f, V, T);
		TestTrue(TEXT("has triangles at fill 1"), T.Num() > 0 && T.Num() % 3 == 0);
		float MaxReach = 0.f;
		for (const FVector& X : V)
		{
			MaxReach = FMath::Max(MaxReach, X.Size2D());
			TestEqual(TEXT("flat on the ground"), X.Z, 0.f);
		}
		for (int32 Index : T)
		{
			TestTrue(TEXT("indices in range"), V.IsValidIndex(Index));
		}
		if (Shape != EBabelTelegraphShape::Line)
		{
			TestTrue(TEXT("reaches the radius"), FMath::IsNearlyEqual(MaxReach, P.Radius, 1.f));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelEnemyCatalogTest, "Babel.Enemies.CatalogIsFair", BabelEnemyTestFlags)
bool FBabelEnemyCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::Enemies())
	{
		TestFalse(*FString::Printf(TEXT("%s duplicate id"), *E.Id.ToString()), Ids.Contains(E.Id));
		Ids.Add(E.Id);
		TestTrue(*FString::Printf(TEXT("%s has attacks"), *E.Id.ToString()), E.Attacks.Num() > 0);
		TestTrue(*FString::Printf(TEXT("%s has health"), *E.Id.ToString()), E.MaxHealth > 0.f);
		TestTrue(*FString::Printf(TEXT("%s threat"), *E.Id.ToString()), E.Threat >= 1);
		for (const FBabelEnemyAttackDef& A : E.Attacks)
		{
			const FString Name = FString::Printf(TEXT("%s/%s"), *E.Id.ToString(), *A.Name.ToString());
			// Fairness rules: every attack telegraphs long enough to react, and leaves a punish window.
			TestTrue(*(Name + TEXT(" telegraph >= 0.5 s")), A.Telegraph >= 0.5f);
			TestTrue(*(Name + TEXT(" recovery >= 0.5 s")), A.Recovery >= 0.5f);
			TestTrue(*(Name + TEXT(" range order")), A.MinRange <= A.MaxRange);
			TestTrue(*(Name + TEXT(" cooldown")), A.Cooldown > A.Telegraph);
			// No single enemy hit should be able to take more than ~40% of Brawn's starting HP.
			const int32 MaxHit = A.Hit.BaseDamage + A.Hit.DiceCount * A.Hit.DiceSides;
			TestTrue(*(Name + TEXT(" max hit <= 30")), MaxHit <= 30);
			if (A.Shape.Shape == EBabelTelegraphShape::Ring)
			{
				TestTrue(*(Name + TEXT(" ring has a hole you fit in")), A.Shape.InnerRadius >= 100.f && A.Shape.InnerRadius < A.Shape.Radius);
			}
		}
	}
	TestEqual(TEXT("twenty-four enemies"), Ids.Num(), 24);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelWaveBudgetTest, "Babel.Enemies.WaveBudget", BabelEnemyTestFlags)
bool FBabelWaveBudgetTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(1234);
	for (EBabelForce Force : { EBabelForce::Neutral, EBabelForce::Angelic, EBabelForce::Demonic, EBabelForce::Spirit })
	{
		for (int32 Budget = 1; Budget <= 12; ++Budget)
		{
			const TArray<FName> Wave = BabelEnemyCatalog::RollWave(Force, Budget, Rng);
			int32 Threat = 0;
			int32 Elites = 0;
			for (const FName& Id : Wave)
			{
				const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
				TestNotNull(TEXT("known enemy"), Def);
				if (Def)
				{
					Threat += Def->Threat;
					Elites += Def->bElite ? 1 : 0;
				}
			}
			TestTrue(TEXT("never over budget"), Threat <= Budget);
			TestTrue(TEXT("at most one elite"), Elites <= 1);
			TestTrue(TEXT("never empty"), Wave.Num() > 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpringTest, "Babel.Animation.SpringSettles", BabelEnemyTestFlags)
bool FBabelSpringTest::RunTest(const FString& Parameters)
{
	FBabelSpring Spring;
	Spring.Impulse(500.f);
	float Peak = 0.f;
	for (int32 i = 0; i < 120; ++i)
	{
		Spring.Step(0.f, 260.f, 0.45f, 1.f / 60.f);
		Peak = FMath::Max(Peak, FMath::Abs(Spring.Value));
	}
	TestTrue(TEXT("the kick moves it"), Peak > 5.f);
	TestTrue(TEXT("settles back within 2 s"), FMath::Abs(Spring.Value) < 0.5f);

	// A huge frame (hitch) must not explode.
	FBabelSpring Hitch;
	Hitch.Impulse(500.f);
	Hitch.Step(0.f, 260.f, 0.45f, 0.5f);
	TestTrue(TEXT("stable on a long frame"), FMath::Abs(Hitch.Value) < 100.f);
	return true;
}

#endif
