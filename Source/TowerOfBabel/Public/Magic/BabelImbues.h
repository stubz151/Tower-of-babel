#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelStatusEffects.h"
#include "Combat/BabelTelegraphShapes.h"
#include "Magic/BabelSpells.h"

/**
 * Imbues: magic in the weapon. Four slots (light, heavy, dash strike, and the Rite that ties steel to speech),
 * one imbue per slot, each with three ranks. Taking an imbue for a slot that has one replaces it; taking the
 * same one again ranks it up. So a build is a few clear sentences: "my lights Kindle, my heavies call thunder,
 * and every word I speak charges my next hits".
 *
 * Imbues use the same residue as words: a Galecut light leaves Stirred, so the next Ash word makes an Updraft.
 * Melee sets up spells, spells set up melee. Every imbue is a proc on a hit you already landed or one telegraphed
 * shape at most: no orbiting projectiles, nothing that fills the screen.
 *
 * Pure rules (Evaluate) so the procs are unit tested; the character applies what comes back.
 */
enum class EBabelImbueSlot : uint8
{
	Light,
	Heavy,
	Dash,
	Rite,
	Count
};

enum class EBabelImbue : uint8
{
	None,
	// Light
	EmberEdge,    // every 3rd light: bonus fire and Kindled
	RimeEdge,     // lights chill; every 3rd leaves Frosted
	Galecut,      // every 3rd light throws a wind slash down a lane: Stirred
	Stormthread,  // every 4th light arcs to nearby enemies
	// Heavy
	KilnHammer,   // heavies erupt a ring of fire around the body hit
	GlacierFall,  // heavies on a chilled body hit far harder and freeze it
	Thunderhead,  // heavies call a lightning circle onto the target a beat later
	Sunderweight, // heavies sunder and crack poise
	// Dash strike
	CinderTrail,  // dash strikes leave burning ground under the target
	MistCut,      // dash strikes chill and give a dash back (every few seconds)
	Tailcut,      // dash strikes hit harder, throw the body and Stir it
	// Rite (steel and speech)
	Wordsworn,    // casting a word charges your next weapon hits with its element and residue
	SteelCadence, // weapon hits shave time off every word's cooldown
	ResonantSteel,// a weapon hit on a residue sets off its reaction (once per residue)
	Count
};

struct FBabelImbueDef
{
	EBabelImbue Imbue = EBabelImbue::None;
	FName Id;
	FText Name;
	/** With {0} for the rank number that changes with rank. */
	FText Description;
	EBabelImbueSlot Slot = EBabelImbueSlot::Light;
	EBabelSpellElement Element = EBabelSpellElement::None;
	/** Rank 1..3 values (meaning depends on the imbue: bonus damage, every-Nth, percent...). */
	float Values[3] = { 0.f, 0.f, 0.f };
};

/** What's in the four slots. */
struct FBabelImbueLoadout
{
	EBabelImbue Slots[static_cast<int32>(EBabelImbueSlot::Count)] = { EBabelImbue::None, EBabelImbue::None, EBabelImbue::None, EBabelImbue::None };
	int32 Ranks[static_cast<int32>(EBabelImbueSlot::Count)] = { 0, 0, 0, 0 };

	EBabelImbue In(EBabelImbueSlot Slot) const { return Slots[static_cast<int32>(Slot)]; }
	int32 RankIn(EBabelImbueSlot Slot) const { return Ranks[static_cast<int32>(Slot)]; }
	/** Rank of this imbue if equipped, else 0. */
	int32 RankOf(EBabelImbue Imbue) const;
};

/** Counters that make "every 3rd hit" work. */
struct FBabelImbueState
{
	int32 LightHits = 0;
	int32 WeaponHits = 0;
	int32 WordswornCharges = 0;
	EBabelSpellElement WordswornElement = EBabelSpellElement::None;
	float LastMistCut = -100.f;
};

/** The hit being judged. */
struct FBabelImbueHit
{
	EBabelImbueSlot Kind = EBabelImbueSlot::Light;
	EBabelSpellElement VictimResidue = EBabelSpellElement::None;
	bool bVictimChilled = false;
	int32 IntModifier = 0;
	float Now = 0.f;
};

/** A delayed or placed area an imbue calls (one shape, telegraphed for allies). */
struct FBabelImbueArea
{
	bool bSet = false;
	FBabelShapeParams Shape;
	FBabelAttack Hit;
	float Delay = 0.1f;
	float Linger = 0.f;
	/** At the victim's feet (else a lane from the attacker toward it). */
	bool bAtVictim = true;
};

/** What the imbues add to this hit. */
struct FBabelImbueProc
{
	int32 BonusDamage = 0;
	float DamageScale = 1.f;
	float BonusPoise = 0.f;
	EBabelSpellElement Residue = EBabelSpellElement::None;
	EBabelStatus Status = EBabelStatus::None;
	int32 StatusStacks = 0;
	float FreezeSeconds = 0.f;
	float Knockback = 0.f;
	/** ResonantSteel: set off the residue's reaction at this share of its damage bonus. */
	float ResonanceScale = 0.f;
	int32 ChainTargets = 0;
	int32 ChainDamage = 0;
	float ChainRadius = 0.f;
	bool bRefundDash = false;
	float WordCooldownRefund = 0.f;
	FBabelImbueArea Area;
	/** Short names of what fired, for the damage breakdown. */
	TArray<FString> Notes;

	bool Fired() const { return Notes.Num() > 0; }
};

namespace BabelImbues
{
	constexpr int32 MaxRank = 3;
	constexpr float MistCutCooldown = 3.f;

	TOWEROFBABEL_API const TArray<FBabelImbueDef>& Imbues();
	TOWEROFBABEL_API const FBabelImbueDef* Find(EBabelImbue Imbue);
	TOWEROFBABEL_API const FBabelImbueDef* FindById(FName Id);
	TOWEROFBABEL_API float Value(EBabelImbue Imbue, int32 Rank);
	/** The description with this rank's number in it. */
	TOWEROFBABEL_API FString Describe(EBabelImbue Imbue, int32 Rank);
	TOWEROFBABEL_API FString SlotName(EBabelImbueSlot Slot);

	/** Which slot a weapon hit counts as. */
	TOWEROFBABEL_API EBabelImbueSlot KindOf(const FBabelAttack& Attack);

	/** Judge one weapon hit against the loadout, advancing the counters. */
	TOWEROFBABEL_API FBabelImbueProc Evaluate(const FBabelImbueLoadout& Loadout, FBabelImbueState& State, const FBabelImbueHit& Hit);

	/** A word was spoken: Wordsworn charges up. */
	TOWEROFBABEL_API void OnWordCast(const FBabelImbueLoadout& Loadout, FBabelImbueState& State, EBabelSpellElement Element);

	/** Equip (or rank up) an imbue. Returns false if it's already maxed. */
	TOWEROFBABEL_API bool Equip(FBabelImbueLoadout& Loadout, EBabelImbue Imbue);
}
