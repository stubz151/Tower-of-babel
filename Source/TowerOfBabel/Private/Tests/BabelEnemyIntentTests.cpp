#include "Misc/AutomationTest.h"
#include "AI/BabelEnemyIntent.h"
#include "Data/BabelEnemyCatalog.h"
#include "Data/BabelEnemyTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelIntentTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelIntentHabitsTest, "Babel.Enemies.Intent.Habits", BabelIntentTestFlags)
bool FBabelIntentHabitsTest::RunTest(const FString& Parameters)
{
	FBabelHabits H;
	TestTrue(TEXT("a fresh player hasn't been read"), H.Dominant(BabelEnemyIntent::ReadThreshold) == EBabelAnswer::None);
	H.Note(EBabelAnswer::Guard, BabelEnemyIntent::Saturation(EBabelAnswer::Guard));
	TestEqual(TEXT("saturated"), H.Strength(EBabelAnswer::Guard), 1.f, 0.001f);
	TestTrue(TEXT("read as a turtle"), H.Dominant(BabelEnemyIntent::ReadThreshold) == EBabelAnswer::Guard);
	H.Note(EBabelAnswer::None, 100.f);
	TestEqual(TEXT("None is never a habit"), H.Strength(EBabelAnswer::None), 0.f);

	H.Decay(BabelEnemyIntent::HabitHalfLife);
	TestEqual(TEXT("half gone after a half-life"), H.Strength(EBabelAnswer::Guard), 0.5f, 0.01f);
	TestTrue(TEXT("no longer read"), H.Dominant(BabelEnemyIntent::ReadThreshold) == EBabelAnswer::None);

	H.Note(EBabelAnswer::Dodge, 100.f);
	TestTrue(TEXT("the strongest habit wins"), H.Dominant(0.1f) == EBabelAnswer::Dodge);

	TestEqual(TEXT("an answer to nothing is plain"), BabelEnemyIntent::HabitWeight(EBabelAnswer::None, H), 1.f, 0.001f);
	TestEqual(TEXT("an answer to a read habit is boosted"), BabelEnemyIntent::HabitWeight(EBabelAnswer::Dodge, H), 1.f + BabelEnemyIntent::MaxHabitBoost, 0.001f);
	for (int32 i = 1; i < static_cast<int32>(EBabelAnswer::Count); ++i)
	{
		const EBabelAnswer A = static_cast<EBabelAnswer>(i);
		TestFalse(TEXT("every habit has a name"), BabelEnemyIntent::HabitName(A).IsEmpty());
		TestFalse(TEXT("and a read line"), BabelEnemyIntent::ReadLine(A).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelIntentAnswersTest, "Babel.Enemies.Intent.Answers", BabelIntentTestFlags)
bool FBabelIntentAnswersTest::RunTest(const FString& Parameters)
{
	FBabelEnemyAttackDef A;
	A.Move = EBabelEnemyMove::Leap;
	TestTrue(TEXT("leaps close the gap"), BabelEnemyIntent::AnswerOf(A) == EBabelAnswer::Distance);
	A.Move = EBabelEnemyMove::Barrage;
	TestTrue(TEXT("barrages beat a single roll"), BabelEnemyIntent::AnswerOf(A) == EBabelAnswer::Dodge);
	A.Move = EBabelEnemyMove::Strike;
	A.Hit.bUnblockable = true;
	TestTrue(TEXT("unblockable answers a guard"), BabelEnemyIntent::AnswerOf(A) == EBabelAnswer::Guard);
	A.Hit.bUnblockable = false;
	A.Telegraph = 0.5f;
	TestTrue(TEXT("a quick jab breaks a cast"), BabelEnemyIntent::AnswerOf(A) == EBabelAnswer::Caster);
	A.Answer = static_cast<uint8>(EBabelAnswer::Distance);
	TestTrue(TEXT("an explicit answer wins"), BabelEnemyIntent::AnswerOf(A) == EBabelAnswer::Distance);

	// Every habit has at least a few enemies that answer it, or reading it would change nothing.
	int32 Count[static_cast<int32>(EBabelAnswer::Count)] = {};
	for (const FBabelEnemyDef& E : BabelEnemyCatalog::Enemies())
	{
		for (const FBabelEnemyAttackDef& Atk : E.Attacks)
		{
			++Count[static_cast<int32>(BabelEnemyIntent::AnswerOf(Atk))];
		}
	}
	for (int32 i = 1; i < static_cast<int32>(EBabelAnswer::Count); ++i)
	{
		TestTrue(*FString::Printf(TEXT("habit %d is answered by 3+ attacks"), i), Count[i] >= 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelIntentStringsTest, "Babel.Enemies.Intent.Strings", BabelIntentTestFlags)
bool FBabelIntentStringsTest::RunTest(const FString& Parameters)
{
	using W = EBabelFollowUpWhen;
	TestTrue(TEXT("always"), BabelEnemyIntent::ShouldFollowUp(W::Always, false, 2000.f, 100.f));
	TestTrue(TEXT("pressing a hit"), BabelEnemyIntent::ShouldFollowUp(W::IfLanded, true, 0.f, 0.f));
	TestFalse(TEXT("not after a miss"), BabelEnemyIntent::ShouldFollowUp(W::IfLanded, false, 0.f, 0.f));
	TestTrue(TEXT("covering an escape"), BabelEnemyIntent::ShouldFollowUp(W::IfMissed, false, 0.f, 0.f));
	TestTrue(TEXT("close enough"), BabelEnemyIntent::ShouldFollowUp(W::IfClose, false, 200.f, 260.f));
	TestFalse(TEXT("walked out of reach"), BabelEnemyIntent::ShouldFollowUp(W::IfClose, false, 400.f, 260.f));

	// Every string in every roster points at a real, different attack, and its quicker telegraph stays fair.
	int32 Strings = 0;
	TArray<const TArray<FBabelEnemyDef>*> Rosters = { &BabelEnemyCatalog::Enemies(), &BabelEnemyCatalog::Bosses(), &BabelEnemyCatalog::MiniBosses() };
	for (const TArray<FBabelEnemyDef>* Roster : Rosters)
	{
		for (const FBabelEnemyDef& E : *Roster)
		{
			for (int32 i = 0; i < E.Attacks.Num(); ++i)
			{
				const FBabelEnemyAttackDef& A = E.Attacks[i];
				if (A.FollowUp == INDEX_NONE)
				{
					continue;
				}
				++Strings;
				const FString Name = FString::Printf(TEXT("%s/%s"), *E.Id.ToString(), *A.Name.ToString());
				TestTrue(*FString::Printf(TEXT("%s: real follow-up"), *Name), E.Attacks.IsValidIndex(A.FollowUp) && A.FollowUp != i);
				TestTrue(*FString::Printf(TEXT("%s: a known condition"), *Name), A.FollowUpWhen <= static_cast<uint8>(W::IfClose));
				if (E.Attacks.IsValidIndex(A.FollowUp))
				{
					const FBabelEnemyAttackDef& Next = E.Attacks[A.FollowUp];
					TestTrue(*FString::Printf(TEXT("%s: second telegraph still readable"), *Name),
						FMath::Max(0.45f, Next.Telegraph * BabelEnemyIntent::FollowUpTelegraphScale) >= 0.45f);
					TestTrue(*FString::Printf(TEXT("%s: never a projectile string (not a bullet hell)"), *Name),
						Next.Move != EBabelEnemyMove::Projectile && Next.Move != EBabelEnemyMove::Summon);
				}
			}
		}
	}
	TestTrue(TEXT("a good number of strings"), Strings >= 15);
	return true;
}

#endif
