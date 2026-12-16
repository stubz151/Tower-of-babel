#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"

/**
 * Flow: the mobile-melee layer. Dashes come in charges that refill on their own, dashing again right
 * after a dash costs less (so dash-dash-strike is a real line, not a stamina trap), an attack pressed out of
 * a dash becomes a fast lunging dash strike, and once a swing has connected you may cancel its recovery into
 * a dash or a skill. Before the hit frame you are committed: the deliberate, readable part stays.
 *
 * Plain structs and functions so the rules are unit tested.
 */

/** Dash charges, refilled one at a time. */
struct TOWEROFBABEL_API FBabelDashCharges
{
	int32 Max = 2;
	int32 Charges = 2;
	float RechargeSeconds = 1.6f;
	/** 0..1 toward the next charge. */
	float Progress = 0.f;

	void Reset(int32 InMax, float InRechargeSeconds);
	bool CanDash() const { return Charges > 0; }
	/** Spend one. False (and nothing spent) when empty. */
	bool Consume();
	/** Give charges back (resets on kills, perfect dodges). Never above Max. */
	void Refund(int32 Count);
	void Tick(float DeltaSeconds);
	bool IsFull() const { return Charges >= Max; }
};

/** What a cancel would go into. */
enum class EBabelCancelInto : uint8
{
	Dash,
	Skill,
	Attack
};

namespace BabelFlow
{
	/** A dash started within this many seconds of the last one ending is part of a chain. */
	constexpr float ChainWindow = 0.6f;

	/** An attack pressed within this many seconds after a dash's travel ends becomes a dash strike. */
	constexpr float DashStrikeWindow = 0.3f;

	/** Extra stamina a cancel costs on top of the thing you cancel into. */
	constexpr float CancelStaminaTax = 6.f;

	/** Stamina scale for the Nth dash in a chain (0 = first): 1, 0.7, 0.5, 0.5... */
	TOWEROFBABEL_API float ChainStaminaScale(int32 ChainIndex);

	/** Base dash charges from DEX: 2, or 3 at DEX 16+. Intrinsics add on top. */
	TOWEROFBABEL_API int32 DashChargesFor(int32 Dexterity);

	/** Seconds per charge: quicker with DEX (1.8s at 10, 1.2s at 20). */
	TOWEROFBABEL_API float DashRechargeFor(int32 Dexterity);

	/**
	 * The dash strike: the light attack, but quick out of the dash (65% windup), carrying further (+180 lunge),
	 * a little harder (+2 base, +30% poise damage), and it opens the light chain at step two.
	 */
	TOWEROFBABEL_API FBabelAttack MakeDashStrike(const FBabelAttack& Light);

	/**
	 * A light pressed at a sprint: the running strike. The run goes into the blow instead of stopping dead: the
	 * longest lunge of any light (+260), quick (75% windup), +3 base and +40% poise damage. Opens the chain at step two.
	 */
	TOWEROFBABEL_API FBabelAttack MakeRunningStrike(const FBabelAttack& Light);

	/**
	 * A heavy tapped at a sprint: the running heavy, shoulder first. Hyper armor through the wind-up (you're
	 * already committed), +320 lunge, half again the knockback and +50% poise damage, but 20% more recovery:
	 * miss it and you're open.
	 */
	TOWEROFBABEL_API FBabelAttack MakeRunningHeavy(const FBabelAttack& Heavy);

	/**
	 * May a swing in progress be cancelled? Never before its hit frame. After it: lights cancel into anything,
	 * heavies only into a dash (and only with bHeavyCancels, an intrinsic perk, into skills too).
	 */
	TOWEROFBABEL_API bool CanCancelAttack(bool bHitLanded, bool bHeavy, EBabelCancelInto Into, bool bHeavyCancels);
}
