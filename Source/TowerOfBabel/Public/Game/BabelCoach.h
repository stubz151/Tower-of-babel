// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"

/**
 * The demo coach: one short tip, once, at the moment a system first matters. Nothing up front, no tutorial level:
 * the game shows you the deep end the first time you're standing in it. Tips queue (one on screen at a time, a
 * pause between them), and each one says what to press. H (gamepad A) on the pause menu turns them off (bEnabled).
 */
enum class EBabelTip : uint8
{
	FirstTelegraph,  // the first enemy wind-up
	PerfectDodge,    // first perfect dodge
	OwnField,        // standing in your own combo field
	EnemyField,      // enemy ground on the floor
	LowHealth,       // low with a draught on the belt
	Broker,          // the first shop
	AugmentTree,     // the first augment card with a prerequisite or an opening
	SkillCombo,      // the first skill card that combos with your bar
	FirstCombo,      // just landed a combo
	BossPhase,       // the first boss phase change
	BackpackFull,    // something was sold because the pack was full
	Count
};

struct TOWEROFBABEL_API FBabelCoach
{
	static constexpr float ShowSeconds = 6.f;
	static constexpr float GapSeconds = 1.5f;

	bool bEnabled = true;

	/** Ask for a tip. Ignored if seen already or turned off; queued if another is showing. */
	void Offer(EBabelTip Tip, float Now);

	/** Advance the queue. Call each tick (or a few times a second). */
	void Tick(float Now);

	/** The tip on screen, or empty. */
	FString GetCurrentText() const;
	/** 0..1 fade for the HUD (in fast, out over the last half second). */
	float GetAlpha(float Now) const;
	bool HasSeen(EBabelTip Tip) const { return (SeenMask & (1u << uint32(Tip))) != 0; }
	int32 NumQueued() const { return Queue.Num(); }

	static FString Text(EBabelTip Tip);

private:
	uint32 SeenMask = 0;
	TArray<EBabelTip, TInlineAllocator<4>> Queue;
	EBabelTip Current = EBabelTip::Count;
	float ShownAt = -100.f;
	float ClearedAt = -100.f;
};
