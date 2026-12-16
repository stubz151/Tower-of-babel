#pragma once

#include "CoreMinimal.h"

enum class EBabelIntrinsic : uint8;

/**
 * Crossroads: each champion's own talent forks. At levels 3, 5 and 7 the climb stops at a fork with two roads,
 * both bending that champion's intrinsic, and you take one for the rest of the run. Short Deck or High Roller,
 * Juggernaut or Hot Start: the same champion plays a different fight depending on the roads taken.
 *
 * Every road is a change to one plain tuning struct the intrinsic reads, so a road is data plus numbers and the
 * whole thing is unit tested. Original designs throughout.
 */

/** Everything a road can bend. Defaults are the intrinsic as written. */
struct TOWEROFBABEL_API FBabelCrossroadTuning
{
	int32 ExtraDashCharges = 0;

	// ---- Full House (Bard) ----
	int32 HandSize = 3;
	int32 HandDice = 2;
	float HandCooldownCut = 2.f;
	/** Repeating a move doesn't throw the hand in; it just doesn't count. */
	bool bForgivingHand = false;
	/** A completed hand gives a dash back. */
	bool bHandRefillsDash = false;
	/** The cashing hit rolls every die at its max. */
	bool bHandForcesMax = false;
	/** Cashing a hand starts the next one with that card already played. */
	bool bEncore = false;

	// ---- Through the Gap (Silhouette) ----
	float MarkSeconds = 4.f;
	int32 MarkDie = 10;
	/** Any hit cashes a mark (a dash strike still pays the full die; anything else 1d6). */
	bool bAnyHitCashes = false;
	int32 CashDashRefund = 1;
	/** A cashed mark pays a second die on an enemy under half health. */
	bool bCoupDeGrace = false;

	// ---- Momentum (Brawn) ----
	int32 MomentumMax = 5;
	float MomentumDecayDelay = 2.5f;
	/** Seconds per stack lost once decay starts. */
	float MomentumStepSeconds = 1.f;
	int32 MomentumPerStack = 1;
	float FreeDashWindow = 1.5f;
	/** Stacks a free dash builds (any dash builds 1). */
	int32 FreeDashStacks = 1;
	bool bStartFull = false;
	/** The full-momentum heavy keeps half its stacks. */
	bool bKeepHalf = false;
	int32 MomentumDie = 6;

	// ---- Wild Growth (Aurene) ----
	float SpreadRadius = 400.f;
	int32 SpreadBonusStacks = 0;
	float AreaHealPerHit = 2.f;
	/** +1 damage per different affliction on the target. */
	bool bThorns = false;
	/** Heal per enemy a spread reaches. */
	float BloomHeal = 0.f;
	/** Bleed stacks every spread adds on top. */
	int32 RotBleed = 0;

	// ---- Tongue-Thief (Prong) ----
	int32 BorrowedUses = 2;
	int32 BorrowedDamage = 2;
	int32 BorrowedDice = 1;
	float BorrowedCooldownCut = 3.f;
	bool bBorrowedRefundsDash = false;
	bool bBorrowedFree = false;
	/** The last cast of a borrowed move rolls every die at its max. */
	bool bLastWord = false;

	// ---- Overcharge (Fizz) ----
	float WeaveWindow = 2.5f;
	int32 BlinkAt = 3;
	int32 WeaveDice = 1;
	float WeaveCooldownCut = 0.f;
	/** After a blink, the next hit within 2s adds 1d12. */
	bool bBlinkStrike = false;
	bool bBlinkRefundsDash = false;

	// ---- Cold Blood (Lizard) ----
	float ColdThreshold = 0.4f;
	float ColdLifesteal = 12.f;
	float ColdPoiseScale = 0.5f;
	/** A body-check gives a dash back. */
	bool bRam = false;
	/** Chill stacks a body-check adds. */
	int32 TailChill = 0;
	/** Hits while cold add this die (0 = none). */
	int32 ColdDie = 0;
};

struct TOWEROFBABEL_API FBabelCrossroadDef
{
	FName Id;
	EBabelIntrinsic Intrinsic;
	/** 0, 1 or 2: the fork at level 3, 5 or 7. */
	int32 Tier = 0;
	FText Name;
	FText Description;
	void (*Apply)(FBabelCrossroadTuning&) = nullptr;
};

namespace BabelCrossroads
{
	/** Levels the forks stand at. */
	constexpr int32 NumTiers = 3;
	TOWEROFBABEL_API int32 TierLevel(int32 Tier);

	TOWEROFBABEL_API const TArray<FBabelCrossroadDef>& All();
	TOWEROFBABEL_API const FBabelCrossroadDef* Find(FName Id);

	/** The two roads at this fork for this intrinsic (empty if none). */
	TOWEROFBABEL_API TArray<FName> RoadsAt(EBabelIntrinsic Intrinsic, int32 Tier);

	/**
	 * The next fork a champion at this level has reached and not yet chosen, or INDEX_NONE. Taken lists the
	 * roads already chosen.
	 */
	TOWEROFBABEL_API int32 PendingTier(EBabelIntrinsic Intrinsic, int32 Level, const TArray<FName>& Taken);

	/** May this road be taken now? Right champion, a fork reached, not already decided. */
	TOWEROFBABEL_API bool CanTake(FName Road, EBabelIntrinsic Intrinsic, int32 Level, const TArray<FName>& Taken);

	/** The intrinsic's tuning with every taken road applied, in tier order. */
	TOWEROFBABEL_API FBabelCrossroadTuning Tune(const TArray<FName>& Taken);

	/** "Short Deck, Forgiving Table" for the sheet and the run summary. */
	TOWEROFBABEL_API FString Describe(const TArray<FName>& Taken);
}
