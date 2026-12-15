#pragma once

#include "CoreMinimal.h"

/**
 * The verbs MOBA abilities are made of, as plain rules: charges you spend and get back one at a time, recasts
 * that let one ability come out two or three times in a short window, stuns, shields and executes. Every one
 * scales with the stat of the ability's school (STR, DEX, INT, LUCK), so a Might build stuns longer and a
 * Fortune build's shields swing wider, and a skill never leans on a stat its school doesn't use.
 */

/** Ammo: up to MaxCharges = 4 casts banked, each recharging in turn (the next starts when the last is back). */
struct TOWEROFBABEL_API FBabelCastCharges
{
	static constexpr int32 MaxCharges = 4;
	/** When each charge is (or was) ready. */
	float ReadyAt[MaxCharges] = { 0.f, 0.f, 0.f, 0.f };

	/** Charges ready at Now, out of Max. */
	int32 Available(float Now, int32 Max) const;
	/** Spends one (false if none). Its recharge queues behind any charge already recharging. */
	bool Spend(float Now, int32 Max, float Recharge);
	/** Seconds until the next charge is back (0 if one is ready). */
	float NextIn(float Now, int32 Max) const;
	void Reset() { for (float& R : ReadyAt) { R = 0.f; } }
};

/** Recasts: after the first cast, the ability can come out Left more times until Until. */
struct TOWEROFBABEL_API FBabelRecast
{
	int32 Left = 0;
	float Until = -1.f;
	/** Which part comes next (1 = the first recast). */
	int32 Part = 0;

	bool IsOpen(float Now) const { return Left > 0 && Now <= Until; }
	void Open(int32 Recasts, float Now, float Window);
	/** Uses a recast. True if this was the last one. */
	bool Spend();
	void Close() { Left = 0; Until = -1.f; Part = 0; }
};

namespace BabelAbilityKit
{
	/** Shield strength: the base plus 3 per point of the school stat's modifier (never below half the base). */
	TOWEROFBABEL_API float ShieldFor(float Base, int32 StatModifier);
	/** Stun length: +6% per point of the school stat's modifier, capped at 2.5s. */
	TOWEROFBABEL_API float StunFor(float Base, int32 StatModifier);
	/** Execute share: +2 percentage points of missing health per point of modifier. */
	TOWEROFBABEL_API float ExecuteFor(float BasePct, int32 StatModifier);
	/** Bosses and guardians shrug off most of a stun. */
	TOWEROFBABEL_API float StunOnBody(float Seconds, bool bBoss);
	/** What a shield soaks out of Damage; the rest gets through. Updates Shield. */
	TOWEROFBABEL_API int32 Absorb(float& Shield, int32 Damage);
}
