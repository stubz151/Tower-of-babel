#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"

/**
 * Omens: augments that change what a hit *does*, not how big its number is. Each one leaves something you can
 * see on the enemy bar or the floor (an arc jumping between bodies, a seal ticking down, an aftershock ring, an
 * EXPOSED tag), so a build reads on screen the way a good Hades boon or a Diablo legendary power does.
 *
 *   Arcwire    (Attack slot) light blows jump to two more enemies.
 *   Reckoning  (Heavy slot)  heavies plant a seal; your hits feed it; it bursts a beat later.
 *   Afterquake (Heavy slot)  heavies leave a ring that bursts again half a second later.
 *   Undertow   (Dash slot)   dash strikes drag the crowd into the one you hit.
 *   Unnerve    (Dash slot)   dash strikes and finishers make enemies hit 30% softer.
 *   Retort     (Parry slot)  a parry answers with a crushing shockwave in front of you.
 *   Laid Bare  (passive)     heavies and finishers expose: +20% damage from everything.
 *   Overwhelm  (passive)     every 10th landed swing overwhelms: a big crushing hit that staggers.
 *   Overkill   (passive)     a killing blow's spare damage carries to the nearest enemy.
 *   Grudge     (passive)     half of what you take comes back on your next hit.
 *
 * Omen hits are marked (FBabelAttack::bOmen) and never set off other omens, so nothing chains forever.
 * The rules here are pure; the character runs them.
 */

/** Reckoning: a seal on a body. The first heavy plants it, every hit of its owner adds a stack, then it bursts. */
struct TOWEROFBABEL_API FBabelSeal
{
	int32 Stacks = 0;
	float BurstAt = -1.f;

	bool IsSet() const { return Stacks > 0; }
	/** Plants a fresh seal (fuse starts) or, if one is ticking, adds a stack to it. */
	void Plant(float Now);
	/** One more stack, up to the cap. Does nothing without a seal. */
	void Feed();
	bool IsDue(float Now) const { return IsSet() && Now >= BurstAt; }
	float TimeLeft(float Now) const { return IsSet() ? FMath::Max(0.f, BurstAt - Now) : 0.f; }
	/** Burst damage: the die plus PerStack for every stack. */
	int32 BurstDamage(int32 PerStack, int32 DieRoll) const { return DieRoll + PerStack * Stacks; }
	void Clear() { Stacks = 0; BurstAt = -1.f; }
};

/** Overwhelm: counts landed swings; every Nth one overwhelms. */
struct TOWEROFBABEL_API FBabelOverwhelm
{
	int32 Count = 0;
	/** Counts one landed swing. True when this one overwhelms (and the count starts again). */
	bool Note();
	/** Swings until the next one overwhelms (1 = the next). */
	int32 Left() const;
};

/** Grudge: what you take is banked for a few seconds and comes back on your next landed hit. */
struct TOWEROFBABEL_API FBabelGrudge
{
	float Bank = 0.f;
	float Until = -1.f;

	/** Banks Percent% of Damage (capped) and restarts the clock. */
	void Take(float Damage, float Percent, float Now);
	bool IsReady(float Now) const { return Bank >= 1.f && Now <= Until; }
	/** The banked damage if it's still warm (0 if it went cold), and empties the bank. */
	int32 Spend(float Now);
};

namespace BabelOmens
{
	constexpr float SealFuse = 1.1f;
	constexpr int32 SealMaxStacks = 6;
	constexpr int32 SealDieSides = 6;
	constexpr int32 OverwhelmEvery = 10;
	constexpr float OverwhelmHealthShare = 0.06f;
	constexpr float ExposedSeconds = 3.f;
	constexpr float UnnerveSeconds = 4.f;
	constexpr float ArcRange = 380.f;
	constexpr int32 ArcJumps = 2;
	constexpr float UndertowRadius = 400.f;
	constexpr float UndertowSpeed = 950.f;
	constexpr float OverkillRange = 520.f;
	constexpr float GrudgeSeconds = 3.f;
	constexpr float GrudgeCap = 40.f;
	constexpr float AfterquakeDelay = 0.55f;
	constexpr float AfterquakeRadius = 260.f;
	constexpr float RetortRange = 360.f;
	constexpr float RetortHalfAngle = 70.f;

	/**
	 * Arcwire: which candidates the arc jumps to. Distances are from the first body hit; INDEX order is the caller's.
	 * Returns up to MaxJumps indices within Range, nearest first.
	 */
	TOWEROFBABEL_API TArray<int32> PickArcTargets(const TArray<float>& Distances, float Range, int32 MaxJumps);

	/**
	 * Damage multiplier from omens on this exchange: an exposed victim takes ExposedPct% more, an unnerved attacker
	 * deals UnnervePct% less. Both can apply.
	 */
	TOWEROFBABEL_API float IncomingScale(bool bVictimExposed, float ExposedPct, bool bAttackerUnnerved, float UnnervePct);

	/** Overwhelm's hit: a share of the attacker's max health plus the augment's flat amount. */
	TOWEROFBABEL_API int32 OverwhelmDamage(float AttackerMaxHealth, float Flat);

	/** Overkill: the damage a killing blow had left over (0 if it wasn't a kill or had none spare). */
	TOWEROFBABEL_API int32 OverkillExcess(float HealthBefore, int32 Dealt);

	// ---- The hits omens deal. All marked bOmen, none can be parried, none feed the combo chain twice. ----
	TOWEROFBABEL_API FBabelAttack MakeArc(int32 Flat);
	TOWEROFBABEL_API FBabelAttack MakeSealBurst(int32 Damage);
	TOWEROFBABEL_API FBabelAttack MakeAfterquake(const FBabelAttack& Heavy);
	TOWEROFBABEL_API FBabelAttack MakeRetort(const FBabelAttack& Base);
	TOWEROFBABEL_API FBabelAttack MakeOverwhelm(int32 Damage);
	TOWEROFBABEL_API FBabelAttack MakeCarry(int32 Damage, const FText& Name, EBabelDamageType Type);

	/** "EXPOSED  SEAL x3 0.6s  UNNERVED" for the enemy bar. Empty when nothing is on the body. */
	TOWEROFBABEL_API FString Describe(bool bExposed, bool bUnnerved, const FBabelSeal& Seal, float Now);
}
