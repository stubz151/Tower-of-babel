#include "Misc/AutomationTest.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelMasteries.h"
#include "Data/BabelSkillCatalog.h"
#include "Progression/BabelBuildComponent.h"
#include "Progression/BabelBuildProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelConcordTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	/** N plain (non-Concord, non-stackable) augments of a force, in catalog order. */
	TArray<FName> OfForce(EBabelForce Force, int32 N)
	{
		TArray<FName> Out;
		for (const FBabelAugmentDef& D : BabelCatalog::Augments())
		{
			if (Out.Num() < N && D.Force == Force && !D.bStackable && !D.bNeedsSpells && !BabelAugments::IsConcord(D))
			{
				Out.Add(D.Id);
			}
		}
		return Out;
	}

	TArray<const FBabelAugmentDef*> Concords()
	{
		TArray<const FBabelAugmentDef*> Out;
		for (const FBabelAugmentDef& D : BabelCatalog::Augments())
		{
			if (BabelAugments::IsConcord(D))
			{
				Out.Add(&D);
			}
		}
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelConcordCatalogTest, "Babel.Augments.Concords.Catalog", BabelConcordTestFlags)
bool FBabelConcordCatalogTest::RunTest(const FString& Parameters)
{
	const TArray<const FBabelAugmentDef*> List = Concords();
	TestEqual(TEXT("eight Concords"), List.Num(), 8);
	TMap<int32, int32> Pairs;
	for (const FBabelAugmentDef* D : List)
	{
		const FString Id = D->Id.ToString();
		TestTrue(*FString::Printf(TEXT("%s: legendary"), *Id), D->Rarity == EBabelRarity::Legendary);
		TestTrue(*FString::Printf(TEXT("%s: takes no slot"), *Id), BabelAugments::SlotOf(*D) == EBabelAugmentSlot::None);
		TestTrue(*FString::Printf(TEXT("%s: two real forces"), *Id), D->Force != EBabelForce::Neutral && D->SecondForce != EBabelForce::Neutral && D->Force != D->SecondForce);
		TestTrue(*FString::Printf(TEXT("%s: fuses at least two effects"), *Id), D->Riders.Num() >= 1);
		TestFalse(*FString::Printf(TEXT("%s: not stackable"), *Id), D->bStackable);
		TestFalse(*FString::Printf(TEXT("%s: not filler"), *Id), BabelAugments::IsFiller(D->Effect));
		const int32 A = FMath::Min(int32(D->Force), int32(D->SecondForce));
		const int32 B = FMath::Max(int32(D->Force), int32(D->SecondForce));
		Pairs.FindOrAdd(A * 10 + B) += 1;
	}
	TestEqual(TEXT("all three force pairs"), Pairs.Num(), 3);
	for (const TPair<int32, int32>& P : Pairs)
	{
		TestTrue(*FString::Printf(TEXT("pair %d has two or three"), P.Key), P.Value >= 2 && P.Value <= 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelConcordUnlockTest, "Babel.Augments.Concords.Unlock", BabelConcordTestFlags)
bool FBabelConcordUnlockTest::RunTest(const FString& Parameters)
{
	const FBabelAugmentDef* Sword = BabelCatalog::FindAugment("SentenceAndSword"); // Angelic + Demonic
	const FBabelAugmentDef* Sight = BabelCatalog::FindAugment("ClearSight");       // Angelic + Spirit
	if (!TestNotNull(TEXT("Sentence and Sword"), Sword) || !TestNotNull(TEXT("Clear Sight"), Sight))
	{
		return false;
	}
	TArray<FName> Owned = OfForce(EBabelForce::Angelic, 2);
	Owned.Append(OfForce(EBabelForce::Demonic, 1));
	TestEqual(TEXT("test set"), Owned.Num(), 3);
	TestFalse(TEXT("one demonic isn't enough"), BabelAugments::IsConcordUnlocked(*Sword, Owned));

	Owned = OfForce(EBabelForce::Angelic, 2);
	Owned.Append(OfForce(EBabelForce::Demonic, 2));
	TestTrue(TEXT("two and two unlock it"), BabelAugments::IsConcordUnlocked(*Sword, Owned));
	TestFalse(TEXT("a different pair stays locked"), BabelAugments::IsConcordUnlocked(*Sight, Owned));

	// A Concord doesn't count toward the next one.
	TArray<FName> WithConcord = OfForce(EBabelForce::Angelic, 1);
	WithConcord.Add(Sword->Id);
	TestEqual(TEXT("Concords aren't counted as their force"), BabelAugments::CountForce(WithConcord, EBabelForce::Angelic), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelConcordRiderTest, "Babel.Augments.Concords.Riders", BabelConcordTestFlags)
bool FBabelConcordRiderTest::RunTest(const FString& Parameters)
{
	const FBabelAugmentDef* Sword = BabelCatalog::FindAugment("SentenceAndSword");
	if (!TestNotNull(TEXT("Sentence and Sword"), Sword))
	{
		return false;
	}
	TestEqual(TEXT("riposte from the main effect"), Sword->MagnitudeOf(EBabelAugmentEffect::Riposteur), 50.f);
	TestEqual(TEXT("heal from a rider"), Sword->MagnitudeOf(EBabelAugmentEffect::Bloodthirst), 8.f);
	TestTrue(TEXT("carries a flag rider"), Sword->Carries(EBabelAugmentEffect::Executioner));
	TestFalse(TEXT("doesn't carry what it doesn't list"), Sword->Carries(EBabelAugmentEffect::LoadedDie));

	// On a real build, HasAugment and SumAugment see riders.
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Brawn"));
	const float RiposteBefore = Build->SumAugment(EBabelAugmentEffect::Riposteur);
	TestTrue(TEXT("Concords have no stat gate"), Build->AddAugment(Sword->Id));
	TestTrue(TEXT("rider flag on the build"), Build->HasAugment(EBabelAugmentEffect::Executioner));
	TestEqual(TEXT("main magnitude on the build"), Build->SumAugment(EBabelAugmentEffect::Riposteur), RiposteBefore + 50.f);
	TestTrue(TEXT("rider magnitude on the build"), Build->SumAugment(EBabelAugmentEffect::Bloodthirst) >= 8.f);
	TestTrue(TEXT("nothing replaced"), Build->GetLastReplacedAugment().IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelConcordOfferTest, "Babel.Augments.Concords.Offers", BabelConcordTestFlags)
bool FBabelConcordOfferTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Locked = NewObject<UBabelBuildComponent>();
	Locked->InitFromChampion(TEXT("Brawn"));
	FRandomStream Rng(1234);
	for (int32 i = 0; i < 40; ++i)
	{
		for (const FName& Id : Locked->RollAugmentChoices(3, EBabelForce::Angelic, Rng))
		{
			const FBabelAugmentDef* D = BabelCatalog::FindAugment(Id);
			TestFalse(TEXT("no Concord before you've mixed forces"), D && BabelAugments::IsConcord(*D));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBuildProfileTest, "Babel.Build.Profile", BabelConcordTestFlags)
bool FBabelBuildProfileTest::RunTest(const FString& Parameters)
{
	const FBabelBuildProfile Empty = BabelBuildProfile::Make({}, {});
	TestEqual(TEXT("an empty run is unformed"), BabelBuildProfile::Title(Empty), FString(TEXT("Unformed")));
	TestTrue(TEXT("no roles to miss with no bar"), BabelBuildProfile::MissingRoles(Empty).IsEmpty());

	const FBabelBuildProfile Dice = BabelBuildProfile::Make({ "LoadedDie", "SecondChance", "WeightedDice" }, {});
	TestTrue(TEXT("three dice augments make a dice build"), Dice.Primary == EBabelBuildStyle::Dice);
	TestEqual(TEXT("named"), BabelBuildProfile::Title(Dice), FString(TEXT("Dicebound")));

	const FBabelBuildProfile OneConcord = BabelBuildProfile::Make({ "DevilsDice" }, {});
	TestTrue(TEXT("a Concord is a statement on its own"), OneConcord.Primary == EBabelBuildStyle::Dice);
	TestEqual(TEXT("held Concord listed"), OneConcord.Concords.Num(), 1);

	const FBabelBuildProfile Mixed = BabelBuildProfile::Make({ "LoadedDie", "SecondChance", "Kindling", "Hemorrhage", "Frostbite" }, {});
	TestTrue(TEXT("status leads"), Mixed.Primary == EBabelBuildStyle::Status);
	TestTrue(TEXT("dice follows"), Mixed.Secondary == EBabelBuildStyle::Dice);
	TestTrue(TEXT("hybrid title"), BabelBuildProfile::Title(Mixed).Contains(TEXT(" / ")));

	// Two Spirit and two Demonic: a Demonic + Spirit Concord can be offered.
	const FBabelBuildProfile Ready = BabelBuildProfile::Make({ "LoadedDie", "SecondChance", "SixesExplode", "SnakeEyes" }, {});
	TestEqual(TEXT("spirit counted"), Ready.ForceCount(EBabelForce::Spirit), 2);
	TestEqual(TEXT("demonic counted"), Ready.ForceCount(EBabelForce::Demonic), 2);
	TestTrue(TEXT("Concords ready"), Ready.ConcordsReady.Num() >= 1);

	// One short of a pair: the sheet points at it.
	const FBabelBuildProfile Near = BabelBuildProfile::Make({ "LoadedDie", "SecondChance", "SixesExplode" }, {});
	TestEqual(TEXT("one away"), Near.NearestConcordNeed, 1);
	const FBabelAugmentDef* NearDef = BabelCatalog::FindAugment(Near.NearestConcord);
	TestTrue(TEXT("the nearest is a Concord"), NearDef && BabelAugments::IsConcord(*NearDef));

	// A mastered skill shows on the sheet and counts toward a skill build.
	const FBabelSkillDef& Def = BabelSkillCatalog::Skills()[0];
	FBabelLearnedSkill L;
	L.Id = Def.Id;
	L.Rank = BabelSkills::MaxRank;
	L.Rune = Def.Runes.Num() ? 0 : INDEX_NONE;
	const TArray<FName> Options = BabelMasteries::OptionsFor(L);
	if (Options.Num())
	{
		L.Mastery = Options[0];
		const FBabelBuildProfile Mastered = BabelBuildProfile::Make({}, { L });
		TestEqual(TEXT("mastery listed"), Mastered.Masteries.Num(), 1);
		TestTrue(TEXT("rune + mastery lean toward the bar"), Mastered.StyleScores[int32(EBabelBuildStyle::Skill)] >= 1);
		TestFalse(TEXT("a one-skill bar is missing roles"), BabelBuildProfile::MissingRoles(Mastered).IsEmpty());
	}
	return true;
}

#endif
