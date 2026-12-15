#pragma once

#include "CoreMinimal.h"

struct FBabelEnemyAttackDef;

/**
 * Enemy intent: two things that make a fight feel like it's fought *against you*, not near you.
 *
 * 1. Strings. Some attacks flow into a second one (a leap into a shockwave, a pull into a swing, a plus into an
 *    X), Diablo-boss style. The second part still has its own telegraph, a shorter one, and the string ends in
 *    the punish window. Strings can depend on the first part: only if it landed, only if it missed, only if you
 *    are still close.
 *
 * 2. Reading you. The Tower watches what you lean on (holding block, staying far away, rolling through
 *    everything, casting from range) and its enemies favour the attacks that answer that habit: guard breakers
 *    against a turtle, gap closers against a kiter, lingering and staggered shapes against a dodge spammer, fast
 *    jabs and blinks against a caster. Habits fade in seconds, so changing how you fight changes how they fight.
 *    The HUD tells you when you've been read.
 */
enum class EBabelAnswer : uint8
{
	None,
	Guard,    // breaks or ignores a held guard
	Distance, // closes a gap or reaches far
	Dodge,    // staggered or lingering: a single roll doesn't clear it
	Caster,   // fast and direct: interrupts a wind-up
	Count
};

/** When a string's second part comes. Stored as a byte on FBabelEnemyAttackDef. */
enum class EBabelFollowUpWhen : uint8
{
	Always,   // the second part always comes
	IfLanded, // only if the first part hit you (press the advantage)
	IfMissed, // only if you got away (cover the escape)
	IfClose   // only if you're still inside the second part's reach
};

/** What the player has been leaning on lately. Raw amounts decay; Strength saturates to 0..1. */
struct TOWEROFBABEL_API FBabelHabits
{
	float Raw[static_cast<int32>(EBabelAnswer::Count)] = {};

	/** Adds Amount to a habit (seconds of guard or distance, a count of dodges or casts). */
	void Note(EBabelAnswer Habit, float Amount);
	/** Everything fades with a half-life of HabitHalfLife seconds. */
	void Decay(float DeltaSeconds);
	/** 0..1: how much of a habit it is right now. */
	float Strength(EBabelAnswer Habit) const;
	/** The strongest habit at or above Threshold, or None. */
	EBabelAnswer Dominant(float Threshold) const;
};

namespace BabelEnemyIntent
{
	constexpr float HabitHalfLife = 8.f;
	/** Strength at which the HUD says you've been read. */
	constexpr float ReadThreshold = 0.7f;
	/** A fully read habit makes the answering attacks this much likelier (on top of their own weight). */
	constexpr float MaxHabitBoost = 1.5f;
	/** Breath between the parts of a string. */
	constexpr float LinkPause = 0.28f;
	/** The second part's telegraph is this share of its usual length (never below the 0.45 s floor). */
	constexpr float FollowUpTelegraphScale = 0.8f;
	/** Parts in a string, counting the first. */
	constexpr int32 MaxStringLength = 2;

	/** Raw amount at which a habit counts as fully formed. */
	TOWEROFBABEL_API float Saturation(EBabelAnswer Habit);

	/** Which habit an attack answers: its explicit Answer if set, else read from its move and hit. */
	TOWEROFBABEL_API EBabelAnswer AnswerOf(const FBabelEnemyAttackDef& Attack);

	/** Multiplier on an attack's pick weight against these habits (1 when it answers nothing you do). */
	TOWEROFBABEL_API float HabitWeight(EBabelAnswer Answer, const FBabelHabits& Habits);

	/** Should the string's second part come? */
	TOWEROFBABEL_API bool ShouldFollowUp(EBabelFollowUpWhen When, bool bFirstLanded, float Distance, float FollowUpMaxRange);

	/** "turtling", "keeping away", "rolling through everything", "casting from afar". */
	TOWEROFBABEL_API FString HabitName(EBabelAnswer Habit);

	/** The line the HUD shows once a habit is read: what's coming and how to change it. */
	TOWEROFBABEL_API FString ReadLine(EBabelAnswer Habit);
}
