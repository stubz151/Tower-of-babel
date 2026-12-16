#include "Progression/BabelCrossroads.h"

#include "Progression/BabelIntrinsics.h"

#define LOCTEXT_NAMESPACE "BabelCrossroads"

namespace BabelCrossroads
{
	int32 TierLevel(int32 Tier)
	{
		return 3 + 2 * FMath::Clamp(Tier, 0, NumTiers - 1);
	}

	const TArray<FBabelCrossroadDef>& All()
	{
		static const TArray<FBabelCrossroadDef> Roads = []()
		{
			TArray<FBabelCrossroadDef> L;
			auto Road = [&L](const TCHAR* Id, EBabelIntrinsic Intrinsic, int32 Tier, const FText& Name, const FText& Desc, void (*Apply)(FBabelCrossroadTuning&))
			{
				FBabelCrossroadDef D;
				D.Id = FName(Id);
				D.Intrinsic = Intrinsic;
				D.Tier = Tier;
				D.Name = Name;
				D.Description = Desc;
				D.Apply = Apply;
				L.Add(D);
			};
			using I = EBabelIntrinsic;

			// ---- Bard: Full House. Fast small hands, or slow big ones; forgiving or explosive. ----
			Road(TEXT("Bard.ShortDeck"), I::FullHouse, 0, LOCTEXT("ShortDeck", "Short Deck"),
				LOCTEXT("ShortDeckD", "A hand needs only 2 different moves, but pays 1d6 and 1s off cooldowns. Cash in constantly."),
				[](FBabelCrossroadTuning& T) { T.HandSize = 2; T.HandDice = 1; T.HandCooldownCut = 1.f; });
			Road(TEXT("Bard.HighRoller"), I::FullHouse, 0, LOCTEXT("HighRoller", "High Roller"),
				LOCTEXT("HighRollerD", "A hand needs 4 different moves and pays 4d6 and 3s off cooldowns. Use your whole kit."),
				[](FBabelCrossroadTuning& T) { T.HandSize = 4; T.HandDice = 4; T.HandCooldownCut = 3.f; });
			Road(TEXT("Bard.ForgivingTable"), I::FullHouse, 1, LOCTEXT("ForgivingTable", "Forgiving Table"),
				LOCTEXT("ForgivingTableD", "Repeating a move no longer throws the hand in. It just doesn't count."),
				[](FBabelCrossroadTuning& T) { T.bForgivingHand = true; });
			Road(TEXT("Bard.AllIn"), I::FullHouse, 1, LOCTEXT("AllIn", "All In"),
				LOCTEXT("AllInD", "Completing a hand gives a dash back and takes 2s more off cooldowns."),
				[](FBabelCrossroadTuning& T) { T.bHandRefillsDash = true; T.HandCooldownCut += 2.f; });
			Road(TEXT("Bard.HouseEdge"), I::FullHouse, 2, LOCTEXT("HouseEdge", "House Edge"),
				LOCTEXT("HouseEdgeD", "The hit that cashes a hand rolls every die at its max."),
				[](FBabelCrossroadTuning& T) { T.bHandForcesMax = true; });
			Road(TEXT("Bard.Encore"), I::FullHouse, 2, LOCTEXT("Encore", "Encore"),
				LOCTEXT("EncoreD", "Cashing a hand starts the next one with that move already played."),
				[](FBabelCrossroadTuning& T) { T.bEncore = true; });

			// ---- Silhouette: Through the Gap. Long hunts or quick cuts. ----
			Road(TEXT("Silhouette.LongShadow"), I::ThroughTheGap, 0, LOCTEXT("LongShadow", "Long Shadow"),
				LOCTEXT("LongShadowD", "Marks last 8s instead of 4. Mark the room, then collect."),
				[](FBabelCrossroadTuning& T) { T.MarkSeconds = 8.f; });
			Road(TEXT("Silhouette.DeepCut"), I::ThroughTheGap, 0, LOCTEXT("DeepCut", "Deep Cut"),
				LOCTEXT("DeepCutD", "A cashed mark rolls a d20 instead of a d10, but marks last 3s."),
				[](FBabelCrossroadTuning& T) { T.MarkDie = 20; T.MarkSeconds = 3.f; });
			Road(TEXT("Silhouette.GhostStep"), I::ThroughTheGap, 1, LOCTEXT("GhostStep", "Ghost Step"),
				LOCTEXT("GhostStepD", "+1 more dash charge."),
				[](FBabelCrossroadTuning& T) { T.ExtraDashCharges += 1; });
			Road(TEXT("Silhouette.Opportunist"), I::ThroughTheGap, 1, LOCTEXT("Opportunist", "Opportunist"),
				LOCTEXT("OpportunistD", "Any hit cashes a mark for 1d6. Dash strikes still pay the full die and the dash."),
				[](FBabelCrossroadTuning& T) { T.bAnyHitCashes = true; });
			Road(TEXT("Silhouette.CleanExit"), I::ThroughTheGap, 2, LOCTEXT("CleanExit", "Clean Exit"),
				LOCTEXT("CleanExitD", "Cashing a mark gives 2 dashes back instead of 1. Never stop moving."),
				[](FBabelCrossroadTuning& T) { T.CashDashRefund = 2; });
			Road(TEXT("Silhouette.CoupDeGrace"), I::ThroughTheGap, 2, LOCTEXT("CoupDeGrace", "Coup de Grace"),
				LOCTEXT("CoupDeGraceD", "A cashed mark rolls its die twice on an enemy under half health."),
				[](FBabelCrossroadTuning& T) { T.bCoupDeGrace = true; });

			// ---- Brawn: Momentum. Bigger stacks, or stacks from the first second. ----
			Road(TEXT("Brawn.Juggernaut"), I::Momentum, 0, LOCTEXT("Juggernaut", "Juggernaut"),
				LOCTEXT("JuggernautD", "Momentum holds up to 8. The full heavy takes longer to earn and hits like a falling wall."),
				[](FBabelCrossroadTuning& T) { T.MomentumMax = 8; });
			Road(TEXT("Brawn.HotStart"), I::Momentum, 0, LOCTEXT("HotStart", "Hot Start"),
				LOCTEXT("HotStartD", "Every fight starts at full Momentum, and it holds 4s before falling."),
				[](FBabelCrossroadTuning& T) { T.bStartFull = true; T.MomentumDecayDelay = 4.f; });
			Road(TEXT("Brawn.RollingThunder"), I::Momentum, 1, LOCTEXT("RollingThunder", "Rolling Thunder"),
				LOCTEXT("RollingThunderD", "+2 damage per stack instead of +1, but stacks fall twice as fast."),
				[](FBabelCrossroadTuning& T) { T.MomentumPerStack = 2; T.MomentumStepSeconds = 0.5f; T.MomentumDecayDelay *= 0.6f; });
			Road(TEXT("Brawn.SecondWind"), I::Momentum, 1, LOCTEXT("SecondWind", "Second Wind"),
				LOCTEXT("SecondWindD", "The free dash after a skill waits 3s for you and builds 2 stacks."),
				[](FBabelCrossroadTuning& T) { T.FreeDashWindow = 3.f; T.FreeDashStacks = 2; });
			Road(TEXT("Brawn.WreckingBall"), I::Momentum, 2, LOCTEXT("WreckingBall", "Wrecking Ball"),
				LOCTEXT("WreckingBallD", "The full-Momentum heavy keeps half its stacks. Swing, swing again."),
				[](FBabelCrossroadTuning& T) { T.bKeepHalf = true; });
			Road(TEXT("Brawn.Avalanche"), I::Momentum, 2, LOCTEXT("Avalanche", "Avalanche"),
				LOCTEXT("AvalancheD", "The full-Momentum heavy rolls d10s instead of d6s."),
				[](FBabelCrossroadTuning& T) { T.MomentumDie = 10; });

			// ---- Aurene: Wild Growth. Spread wide, or make what spreads hurt. ----
			Road(TEXT("Aurene.WideRoots"), I::WildGrowth, 0, LOCTEXT("WideRoots", "Wide Roots"),
				LOCTEXT("WideRootsD", "Afflictions spread 7m from the dead instead of 4m."),
				[](FBabelCrossroadTuning& T) { T.SpreadRadius = 700.f; });
			Road(TEXT("Aurene.DeepRoots"), I::WildGrowth, 0, LOCTEXT("DeepRoots", "Deep Roots"),
				LOCTEXT("DeepRootsD", "Spread afflictions carry 1 more stack of each."),
				[](FBabelCrossroadTuning& T) { T.SpreadBonusStacks = 1; });
			Road(TEXT("Aurene.GreenMend"), I::WildGrowth, 1, LOCTEXT("GreenMend", "Green Mend"),
				LOCTEXT("GreenMendD", "Area skills heal 4 per enemy caught instead of 2."),
				[](FBabelCrossroadTuning& T) { T.AreaHealPerHit = 4.f; });
			Road(TEXT("Aurene.Thorned"), I::WildGrowth, 1, LOCTEXT("Thorned", "Thorned"),
				LOCTEXT("ThornedD", "Your hits deal +1 for every different affliction on the target."),
				[](FBabelCrossroadTuning& T) { T.bThorns = true; });
			Road(TEXT("Aurene.Bloom"), I::WildGrowth, 2, LOCTEXT("Bloom", "Bloom"),
				LOCTEXT("BloomD", "Every enemy a spread reaches heals you 3."),
				[](FBabelCrossroadTuning& T) { T.BloomHeal = 3.f; });
			Road(TEXT("Aurene.RotBloom"), I::WildGrowth, 2, LOCTEXT("RotBloom", "Rot Bloom"),
				LOCTEXT("RotBloomD", "Every spread also adds 2 bleed."),
				[](FBabelCrossroadTuning& T) { T.RotBleed = 2; });

			// ---- Prong: Tongue-Thief. Keep what you steal, or spend it hard. ----
			Road(TEXT("Prong.SilverTongue"), I::TongueThief, 0, LOCTEXT("SilverTongue", "Silver Tongue"),
				LOCTEXT("SilverTongueD", "Borrowed moves last 3 casts."),
				[](FBabelCrossroadTuning& T) { T.BorrowedUses = 3; });
			Road(TEXT("Prong.SharpTongue"), I::TongueThief, 0, LOCTEXT("SharpTongue", "Sharp Tongue"),
				LOCTEXT("SharpTongueD", "Borrowed moves hit +3 harder and roll 1 more die."),
				[](FBabelCrossroadTuning& T) { T.BorrowedDamage += 3; T.BorrowedDice += 1; });
			Road(TEXT("Prong.Rote"), I::TongueThief, 1, LOCTEXT("Rote", "Rote"),
				LOCTEXT("RoteD", "Each borrowed cast takes 5s off your skills instead of 3."),
				[](FBabelCrossroadTuning& T) { T.BorrowedCooldownCut = 5.f; });
			Road(TEXT("Prong.EchoStep"), I::TongueThief, 1, LOCTEXT("EchoStep", "Echo Step"),
				LOCTEXT("EchoStepD", "Each borrowed cast gives a dash back."),
				[](FBabelCrossroadTuning& T) { T.bBorrowedRefundsDash = true; });
			Road(TEXT("Prong.Polyglot"), I::TongueThief, 2, LOCTEXT("Polyglot", "Polyglot"),
				LOCTEXT("PolyglotD", "Borrowed moves cost no stamina."),
				[](FBabelCrossroadTuning& T) { T.bBorrowedFree = true; });
			Road(TEXT("Prong.LastWord"), I::TongueThief, 2, LOCTEXT("LastWord", "Last Word"),
				LOCTEXT("LastWordD", "The last cast of a borrowed move rolls every die at its max."),
				[](FBabelCrossroadTuning& T) { T.bLastWord = true; });

			// ---- Fizz: Overcharge. Patient weaving, or blink-heavy skirmishing. ----
			Road(TEXT("Fizz.LongFuse"), I::Overcharge, 0, LOCTEXT("LongFuse", "Long Fuse"),
				LOCTEXT("LongFuseD", "Casts weave within 4s instead of 2.5s."),
				[](FBabelCrossroadTuning& T) { T.WeaveWindow = 4.f; });
			Road(TEXT("Fizz.ShortCircuit"), I::Overcharge, 0, LOCTEXT("ShortCircuit", "Short Circuit"),
				LOCTEXT("ShortCircuitD", "Two weaves ready the blink instead of three."),
				[](FBabelCrossroadTuning& T) { T.BlinkAt = 2; });
			Road(TEXT("Fizz.ArcFlash"), I::Overcharge, 1, LOCTEXT("ArcFlash", "Arc Flash"),
				LOCTEXT("ArcFlashD", "Weaves add 2 dice instead of 1."),
				[](FBabelCrossroadTuning& T) { T.WeaveDice = 2; });
			Road(TEXT("Fizz.BlinkStrike"), I::Overcharge, 1, LOCTEXT("BlinkStrike", "Blink Strike"),
				LOCTEXT("BlinkStrikeD", "After a blink, your next hit within 2s adds 1d12."),
				[](FBabelCrossroadTuning& T) { T.bBlinkStrike = true; });
			Road(TEXT("Fizz.Feedback"), I::Overcharge, 2, LOCTEXT("Feedback", "Feedback"),
				LOCTEXT("FeedbackD", "Each weave takes 1s off all your cooldowns."),
				[](FBabelCrossroadTuning& T) { T.WeaveCooldownCut = 1.f; });
			Road(TEXT("Fizz.LeyRunner"), I::Overcharge, 2, LOCTEXT("LeyRunner", "Ley Runner"),
				LOCTEXT("LeyRunnerD", "A blink gives back a dash charge, and you start each fight with one more."),
				[](FBabelCrossroadTuning& T) { T.bBlinkRefundsDash = true; T.ExtraDashCharges += 1; });

			// ---- Lizard: Cold Blood. Live in the danger zone, or bring it with you. ----
			Road(TEXT("Lizard.ThickHide"), I::ColdBlood, 0, LOCTEXT("ThickHide", "Thick Hide"),
				LOCTEXT("ThickHideD", "Cold Blood starts below 55% health instead of 40%."),
				[](FBabelCrossroadTuning& T) { T.ColdThreshold = 0.55f; });
			Road(TEXT("Lizard.ColdSnap"), I::ColdBlood, 0, LOCTEXT("ColdSnap", "Cold Snap"),
				LOCTEXT("ColdSnapD", "Cold Blood starts below 30%, but its lifesteal is 22%."),
				[](FBabelCrossroadTuning& T) { T.ColdThreshold = 0.3f; T.ColdLifesteal = 22.f; });
			Road(TEXT("Lizard.Ram"), I::ColdBlood, 1, LOCTEXT("Ram", "Ram"),
				LOCTEXT("RamD", "A body-check gives the dash back. Bounce from one to the next."),
				[](FBabelCrossroadTuning& T) { T.bRam = true; });
			Road(TEXT("Lizard.TailSweep"), I::ColdBlood, 1, LOCTEXT("TailSweep", "Tail Sweep"),
				LOCTEXT("TailSweepD", "Body-checks add 2 chill."),
				[](FBabelCrossroadTuning& T) { T.TailChill = 2; });
			Road(TEXT("Lizard.IronScales"), I::ColdBlood, 2, LOCTEXT("IronScales", "Iron Scales"),
				LOCTEXT("IronScalesD", "In Cold Blood you take a quarter poise damage instead of half."),
				[](FBabelCrossroadTuning& T) { T.ColdPoiseScale = 0.25f; });
			Road(TEXT("Lizard.Predator"), I::ColdBlood, 2, LOCTEXT("Predator", "Predator"),
				LOCTEXT("PredatorD", "In Cold Blood your hits add 1d6."),
				[](FBabelCrossroadTuning& T) { T.ColdDie = 6; });
			return L;
		}();
		return Roads;
	}

	const FBabelCrossroadDef* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FBabelCrossroadDef& D) { return D.Id == Id; });
	}

	TArray<FName> RoadsAt(EBabelIntrinsic Intrinsic, int32 Tier)
	{
		TArray<FName> Out;
		for (const FBabelCrossroadDef& D : All())
		{
			if (D.Intrinsic == Intrinsic && D.Tier == Tier)
			{
				Out.Add(D.Id);
			}
		}
		return Out;
	}

	static bool TierTaken(const TArray<FName>& Taken, EBabelIntrinsic Intrinsic, int32 Tier)
	{
		for (const FName& Id : Taken)
		{
			const FBabelCrossroadDef* D = Find(Id);
			if (D && D->Intrinsic == Intrinsic && D->Tier == Tier)
			{
				return true;
			}
		}
		return false;
	}

	int32 PendingTier(EBabelIntrinsic Intrinsic, int32 Level, const TArray<FName>& Taken)
	{
		for (int32 Tier = 0; Tier < NumTiers; ++Tier)
		{
			if (Level >= TierLevel(Tier) && !TierTaken(Taken, Intrinsic, Tier) && RoadsAt(Intrinsic, Tier).Num() > 0)
			{
				return Tier;
			}
		}
		return INDEX_NONE;
	}

	bool CanTake(FName Road, EBabelIntrinsic Intrinsic, int32 Level, const TArray<FName>& Taken)
	{
		const FBabelCrossroadDef* D = Find(Road);
		return D && D->Intrinsic == Intrinsic && Level >= TierLevel(D->Tier) && !TierTaken(Taken, Intrinsic, D->Tier);
	}

	FBabelCrossroadTuning Tune(const TArray<FName>& Taken)
	{
		FBabelCrossroadTuning T;
		for (int32 Tier = 0; Tier < NumTiers; ++Tier)
		{
			for (const FName& Id : Taken)
			{
				const FBabelCrossroadDef* D = Find(Id);
				if (D && D->Tier == Tier && D->Apply)
				{
					D->Apply(T);
				}
			}
		}
		return T;
	}

	FString Describe(const TArray<FName>& Taken)
	{
		TArray<FString> Names;
		for (const FName& Id : Taken)
		{
			if (const FBabelCrossroadDef* D = Find(Id))
			{
				Names.Add(D->Name.ToString());
			}
		}
		return FString::Join(Names, TEXT(", "));
	}
}

#undef LOCTEXT_NAMESPACE
