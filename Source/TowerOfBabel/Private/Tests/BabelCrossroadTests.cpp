#include "Misc/AutomationTest.h"
#include "Movement/BabelFlow.h"
#include "Progression/BabelCrossroads.h"
#include "Progression/BabelIntrinsics.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelCrossroadTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	/** Tuning built into zeroed memory, so two of them can be compared byte for byte (padding included). */
	struct FZeroedTuning
	{
		alignas(FBabelCrossroadTuning) uint8 Bytes[sizeof(FBabelCrossroadTuning)];

		explicit FZeroedTuning(const FBabelCrossroadTuning& From)
		{
			FMemory::Memzero(Bytes, sizeof(Bytes));
			new (Bytes) FBabelCrossroadTuning(From);
		}
		bool operator==(const FZeroedTuning& Other) const { return FMemory::Memcmp(Bytes, Other.Bytes, sizeof(Bytes)) == 0; }
	};

	const EBabelIntrinsic AllTraits[] = {
		EBabelIntrinsic::FullHouse, EBabelIntrinsic::ThroughTheGap, EBabelIntrinsic::Momentum, EBabelIntrinsic::WildGrowth,
		EBabelIntrinsic::TongueThief, EBabelIntrinsic::Overcharge, EBabelIntrinsic::ColdBlood };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCrossroadCatalogTest, "Babel.Crossroads.Catalog", BabelCrossroadTestFlags)
bool FBabelCrossroadCatalogTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("42 roads: 7 champions x 3 forks x 2"), BabelCrossroads::All().Num(), 42);
	TSet<FName> Ids;
	const FZeroedTuning Default{FBabelCrossroadTuning()};
	for (const FBabelCrossroadDef& D : BabelCrossroads::All())
	{
		TestFalse(*FString::Printf(TEXT("%s is unique"), *D.Id.ToString()), Ids.Contains(D.Id));
		Ids.Add(D.Id);
		TestFalse(TEXT("named"), D.Name.IsEmpty() || D.Description.IsEmpty());
		TestTrue(TEXT("does something"), D.Apply != nullptr);
		const FZeroedTuning Taken{BabelCrossroads::Tune({ D.Id })};
		TestFalse(*FString::Printf(TEXT("%s changes the tuning"), *D.Id.ToString()), Taken == Default);
	}
	for (const EBabelIntrinsic Trait : AllTraits)
	{
		for (int32 Tier = 0; Tier < BabelCrossroads::NumTiers; ++Tier)
		{
			const TArray<FName> Roads = BabelCrossroads::RoadsAt(Trait, Tier);
			TestEqual(TEXT("two roads at every fork"), Roads.Num(), 2);
			if (Roads.Num() == 2)
			{
				const FZeroedTuning A{BabelCrossroads::Tune({ Roads[0] })};
				const FZeroedTuning B{BabelCrossroads::Tune({ Roads[1] })};
				TestFalse(TEXT("the two roads really differ"), A == B);
			}
		}
	}
	TestEqual(TEXT("forks at 3, 5, 7"), BabelCrossroads::TierLevel(0) * 100 + BabelCrossroads::TierLevel(1) * 10 + BabelCrossroads::TierLevel(2), 357);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCrossroadRulesTest, "Babel.Crossroads.Rules", BabelCrossroadTestFlags)
bool FBabelCrossroadRulesTest::RunTest(const FString& Parameters)
{
	using I = EBabelIntrinsic;
	TArray<FName> Taken;
	TestEqual(TEXT("nothing before level 3"), BabelCrossroads::PendingTier(I::Momentum, 2, Taken), int32(INDEX_NONE));
	TestEqual(TEXT("first fork at 3"), BabelCrossroads::PendingTier(I::Momentum, 3, Taken), 0);
	TestFalse(TEXT("not another champion's road"), BabelCrossroads::CanTake(TEXT("Bard.ShortDeck"), I::Momentum, 3, Taken));
	TestFalse(TEXT("not a fork you haven't reached"), BabelCrossroads::CanTake(TEXT("Brawn.WreckingBall"), I::Momentum, 3, Taken));
	TestTrue(TEXT("a reached fork"), BabelCrossroads::CanTake(TEXT("Brawn.Juggernaut"), I::Momentum, 3, Taken));
	Taken.Add(TEXT("Brawn.Juggernaut"));
	TestFalse(TEXT("one road per fork"), BabelCrossroads::CanTake(TEXT("Brawn.HotStart"), I::Momentum, 9, Taken));
	TestEqual(TEXT("decided"), BabelCrossroads::PendingTier(I::Momentum, 4, Taken), int32(INDEX_NONE));
	TestEqual(TEXT("a late arrival catches up in order"), BabelCrossroads::PendingTier(I::Momentum, 8, Taken), 1);

	Taken.Add(TEXT("Brawn.RollingThunder"));
	const FBabelCrossroadTuning T = BabelCrossroads::Tune(Taken);
	TestEqual(TEXT("Juggernaut"), T.MomentumMax, 8);
	TestEqual(TEXT("Rolling Thunder"), T.MomentumPerStack, 2);
	TestTrue(TEXT("stacks fall faster"), T.MomentumStepSeconds < 1.f && T.MomentumDecayDelay < 2.5f);
	TestFalse(TEXT("untouched elsewhere"), T.bStartFull);

	TestEqual(TEXT("Ley Runner and Ghost Step each add a dash"),
		BabelCrossroads::Tune({ FName(TEXT("Fizz.LeyRunner")) }).ExtraDashCharges + BabelCrossroads::Tune({ FName(TEXT("Silhouette.GhostStep")) }).ExtraDashCharges, 2);
	TestEqual(TEXT("described"), BabelCrossroads::Describe(Taken), FString(TEXT("Juggernaut, Rolling Thunder")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCrossroadStateTest, "Babel.Crossroads.TunedState", BabelCrossroadTestFlags)
bool FBabelCrossroadStateTest::RunTest(const FString& Parameters)
{
	FBabelHand Short;
	Short.Need = 2;
	TestFalse(TEXT("short deck: one card"), Short.Play(TEXT("Light")));
	TestTrue(TEXT("short deck: two different cash in"), Short.Play(TEXT("Heavy")));

	FBabelHand Forgiving;
	Forgiving.bForgiving = true;
	Forgiving.Play(TEXT("Light"));
	Forgiving.Play(TEXT("Heavy"));
	TestFalse(TEXT("a repeat doesn't count"), Forgiving.Play(TEXT("Heavy")));
	TestEqual(TEXT("...and doesn't throw the hand in"), Forgiving.Cards.Num(), 2);
	TestTrue(TEXT("a new move completes it"), Forgiving.Play(TEXT("Skill0")));

	FBabelMomentum M;
	M.Cap = 8;
	M.Gain(20);
	TestEqual(TEXT("Juggernaut holds 8"), M.Stacks, 8);
	TestTrue(TEXT("full at 8"), M.IsFull());
	M.StepSeconds = 0.5f;
	M.Delay = 1.f;
	M.Tick(1.01f);
	M.Tick(0.f);
	const int32 AfterFirst = M.Stacks;
	M.Tick(0.51f);
	TestTrue(TEXT("falls a stack per half second"), M.Stacks < AfterFirst);

	FBabelWeave W;
	W.BlinkNeed = 2;
	W.Cast(0.f);
	W.Cast(1.f);
	W.Cast(2.f);
	TestTrue(TEXT("short circuit: two weaves ready the blink"), W.bBlinkReady);
	FBabelWeave Long;
	Long.WindowSeconds = 4.f;
	Long.Cast(0.f);
	TestTrue(TEXT("long fuse: 3.5s still weaves"), Long.Cast(3.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelRunningAttackTest, "Babel.Flow.RunningAttacks", BabelCrossroadTestFlags)
bool FBabelRunningAttackTest::RunTest(const FString& Parameters)
{
	FBabelAttack Light;
	Light.Windup = 0.35f;
	Light.LungeDistance = 60.f;
	Light.BaseDamage = 5;
	FBabelAttack Heavy = Light;
	Heavy.bIsHeavy = true;
	Heavy.Windup = 0.8f;
	Heavy.Recovery = 0.7f;

	const FBabelAttack Dash = BabelFlow::MakeDashStrike(Light);
	const FBabelAttack Run = BabelFlow::MakeRunningStrike(Light);
	TestTrue(TEXT("marked running"), Run.bRunning && !Run.bDashStrike && !Run.bIsHeavy);
	TestTrue(TEXT("reaches further than a dash strike"), Run.LungeDistance > Dash.LungeDistance);
	TestTrue(TEXT("quicker than a standing light"), Run.Windup < Light.Windup);
	TestTrue(TEXT("hits harder"), Run.BaseDamage > Light.BaseDamage && Run.PoiseDamage > Light.PoiseDamage);

	const FBabelAttack Charge = BabelFlow::MakeRunningHeavy(Heavy);
	TestTrue(TEXT("running heavy: committed, so armored"), Charge.bRunning && Charge.bIsHeavy && Charge.bHyperArmor);
	TestTrue(TEXT("reaches"), Charge.LungeDistance > Heavy.LungeDistance + 300.f);
	TestTrue(TEXT("miss it and you're open"), Charge.Recovery > Heavy.Recovery);
	return true;
}

#endif
