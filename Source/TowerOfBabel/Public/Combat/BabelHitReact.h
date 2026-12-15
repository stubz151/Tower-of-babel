#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCastStyle.h"
#include "Combat/BabelCombatTypes.h"

/**
 * How bodies take hits and die, Diablo style: the size of the hit against the size of the body picks the
 * reaction (a twitch, a flinch, a stumble, a knockdown), and the killing blow picks the death (a crumple, a
 * fling, a launch across the room, a frozen body shattering, a burning one guttering out, a bleed-out, a body
 * unravelling into light). Every kill should look like the hit that caused it.
 *
 * Pure: inputs are plain numbers, outputs are pose channels plus travel, lift, spin, scale and tint, so the
 * greybox rig can play them now and an AnimBP can read the same choices later.
 */
enum class EBabelBodyWeight : uint8
{
	Light,   // imps, wisps: thrown around
	Medium,  // soldiers
	Heavy,   // brutes: they stumble, they don't fly
	Colossal // bosses: they barely move
};

enum class EBabelHitReaction : uint8
{
	None,
	Twitch,   // armored, committed or tiny hit: the body still answers
	Flinch,   // a clean hit: snap away and back
	Stagger,  // poise broken: a backward stumble with a wobble
	Knockdown // poise broken by a heavy or a crit on a light body: off its feet and back up
};

enum class EBabelDeathStyle : uint8
{
	Crumple,  // knees go, falls forward
	Fling,    // a hard blow: thrown back and down
	Launch,   // big overkill: airborne, spinning, lands and bounces
	Shatter,  // frozen and hit hard: stiffens and breaks apart
	EmberOut, // burning: thrashes, chars and gutters
	Bleedout, // bled: staggers to its knees, then goes down
	Unravel,  // mystical overkill: rises a little and comes apart into light
	Count
};

struct FBabelHitReactInput
{
	/** Damage as a fraction of max HP. */
	float DamageFraction = 0.f;
	bool bPoiseBroken = false;
	bool bHeavy = false;
	bool bCrit = false;
	bool bArmored = false;
	/** Mid-attack: light hits never cancel a committed swing, so the body only twitches. */
	bool bCommitted = false;
	EBabelBodyWeight Weight = EBabelBodyWeight::Medium;
};

/** What the killing blow looked like. Captured before death clears statuses. */
struct FBabelKillContext
{
	/** Damage past zero HP, as a fraction of max HP. */
	float OverkillFraction = 0.f;
	EBabelDamageType DamageType = EBabelDamageType::Physical;
	bool bCrit = false;
	bool bHeavy = false;
	bool bRiposte = false;
	int32 BurnStacks = 0;
	int32 ChillStacks = 0;
	int32 BleedStacks = 0;
	EBabelBodyWeight Weight = EBabelBodyWeight::Medium;
	/** Direction the blow travelled (from attacker to victim), flat. */
	FVector Direction = FVector::ForwardVector;
};

struct FBabelReactFrame
{
	FBabelCastPose Pose;
	/** cm along the hit direction from where the reaction started. */
	float Slide = 0.f;
	float Lift = 0.f;
};

struct FBabelDeathFrame
{
	FBabelCastPose Pose;
	/** cm along the blow's direction from where the body died. */
	float Travel = 0.f;
	float Lift = 0.f;
	/** Degrees of yaw spin so far. */
	float Spin = 0.f;
	/** Body scale (1 = whole, 0 = gone). */
	float Scale = 1.f;
	/** 0 = body colour, 1 = charred black. */
	float Darken = 0.f;
	/** 0..1 inner glow (frost, embers, light). */
	float Glow = 0.f;
	/** Hand the fall to the rig's topple from here on. */
	bool bTopple = false;
};

namespace BabelHitReact
{
	TOWEROFBABEL_API EBabelBodyWeight WeightOf(float MaxHealth, float Scale, bool bBoss);
	/** Multiplier on how far a body of this weight is thrown. */
	TOWEROFBABEL_API float ThrowScale(EBabelBodyWeight Weight);

	TOWEROFBABEL_API EBabelHitReaction Choose(const FBabelHitReactInput& In);
	TOWEROFBABEL_API float Duration(EBabelHitReaction Reaction, EBabelBodyWeight Weight);
	/** Alpha 0..1 through the reaction. Ends at the neutral pose with the full slide. */
	TOWEROFBABEL_API FBabelReactFrame Evaluate(EBabelHitReaction Reaction, float Alpha, EBabelBodyWeight Weight);

	TOWEROFBABEL_API EBabelDeathStyle ChooseDeath(const FBabelKillContext& Kill);
	TOWEROFBABEL_API float DeathDuration(EBabelDeathStyle Style);
	/** Seconds since death. Past the duration it holds the last frame. */
	TOWEROFBABEL_API FBabelDeathFrame EvaluateDeath(EBabelDeathStyle Style, float Time, EBabelBodyWeight Weight);
	TOWEROFBABEL_API FString DeathName(EBabelDeathStyle Style);
}
