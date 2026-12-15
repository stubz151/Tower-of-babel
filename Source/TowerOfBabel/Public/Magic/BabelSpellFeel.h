#pragma once

#include "CoreMinimal.h"
#include "Magic/BabelSpells.h"

/**
 * How spells feel in the hands, and the choices they ask for in a fight.
 *
 * Weaving. A word spoken right after a good piece of fighting comes out better, so the question is never just
 * "is it off cooldown" but "is now the moment":
 *  - Answer      after a parry (or Still Mountain): the word costs half its cooldown and hits 25% harder.
 *  - Slipcast    after a perfect dodge: the word comes out almost at once, 20% harder, and can't be interrupted.
 *  - Follow-through  after a Full or Perfect charged heavy lands: 30% bigger, 15% harder.
 *  - Bladecast   after your light chain's last blow lands: a quicker cast and 15% off the cooldown.
 * One weave per cast (the best open window), and a weave spends its window.
 *
 * Follow-ups. The residue on the enemy you're aiming at says which syllable sets off which reaction, so the HUD
 * can name the good choice instead of making you remember the table.
 *
 * Ready pings. A word coming off cooldown makes a small sound and flashes, so you can keep your eyes on the fight.
 *
 * Drawing a word. Keep the key held as the cast winds up and the word is drawn out: you stand there, open,
 * while it grows. Past the mark it's Drawn (30% harder, 20% bigger). Let go in the short gleam just after for
 * a Perfect draw (50% harder, 30% bigger, and 40% of the cooldown back). Hold too long and it goes by itself.
 * A tap casts as always: nothing waits for the release, so quick casting never gets slower.
 */
enum class EBabelWeave : uint8
{
	None,
	Answer,
	Slipcast,
	Followthrough,
	Bladecast,
	Count
};

struct FBabelWeaveDef
{
	EBabelWeave Weave = EBabelWeave::None;
	FText Name;
	FText Description;
	/** Seconds after the event that the window stays open. */
	float Window = 1.f;
	float WindupScale = 1.f;
	float DamageScale = 1.f;
	float SizeScale = 1.f;
	float CooldownScale = 1.f;
	bool bHyperArmor = false;
	FLinearColor Color = FLinearColor::White;
};

/** When each weave's event last happened. */
struct TOWEROFBABEL_API FBabelWeaveClock
{
	float At[static_cast<int32>(EBabelWeave::Count)] = { -100.f, -100.f, -100.f, -100.f, -100.f };

	void Note(EBabelWeave Weave, float Now);
	/** The window was used: close it. */
	void Spend(EBabelWeave Weave);
	float LastAt(EBabelWeave Weave) const;
};

enum class EBabelDraw : uint8
{
	None,
	Drawn,
	Perfect
};

struct FBabelFollowUp
{
	EBabelSpellElement Element = EBabelSpellElement::None;
	EBabelReaction Reaction = EBabelReaction::None;
};

namespace BabelSpellFeel
{
	/** Spells stay in the input buffer a little longer than swings: a word pressed mid-swing still comes out. */
	constexpr float SpellBufferSeconds = 0.45f;

	TOWEROFBABEL_API const TArray<FBabelWeaveDef>& Weaves();
	TOWEROFBABEL_API const FBabelWeaveDef* Find(EBabelWeave Weave);

	/** The best weave open right now (priority: Answer, Slipcast, Follow-through, Bladecast), or None. */
	TOWEROFBABEL_API EBabelWeave Evaluate(const FBabelWeaveClock& Clock, float Now);
	/** Seconds left on a weave's window (0 if closed). */
	TOWEROFBABEL_API float TimeLeft(const FBabelWeaveClock& Clock, EBabelWeave Weave, float Now);

	/** Shape a built word by the weave: wind-up, damage, area size, cooldown, hyper armor. */
	TOWEROFBABEL_API void ApplyWeave(FBabelWeaponArt& Move, EBabelWeave Weave);

	/** For a body carrying Residue: each syllable (and Unity) that would set something off, and what. */
	TOWEROFBABEL_API TArray<FBabelFollowUp> FollowUps(EBabelSpellElement Residue);

	// ---- Drawing ----
	/** Seconds held past the wind-up to reach Drawn. */
	constexpr float DrawMark = 0.5f;
	/** The Perfect gleam right after the mark. */
	constexpr float DrawGleam = 0.15f;
	/** Held this long past the wind-up, the word goes by itself. */
	constexpr float DrawMax = 1.2f;
	/** How often a drawn cast checks the key. */
	constexpr float DrawPoll = 0.03f;
	/** Share of the word's cooldown a Perfect draw hands back. */
	constexpr float PerfectDrawRefund = 0.4f;

	/** The draw for Extra seconds held past the wind-up. bForced: it went by itself (never Perfect). */
	TOWEROFBABEL_API EBabelDraw DrawAt(float Extra, bool bForced);
	TOWEROFBABEL_API bool IsDrawGleam(float Extra);
	/** 0..1 toward the mark. */
	TOWEROFBABEL_API float DrawMeter(float Extra);
	TOWEROFBABEL_API void ApplyDraw(FBabelWeaponArt& Move, EBabelDraw Draw);

	/** True once when Ready goes from false to true (tracks the previous value in bWasReady). */
	TOWEROFBABEL_API bool RisingEdge(bool& bWasReady, bool bReadyNow);
}
