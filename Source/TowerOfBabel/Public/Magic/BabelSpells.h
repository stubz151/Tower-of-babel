#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelWeaponArt.h"

/**
 * Magic in the Tower is speech. The Tower was built to make one language, and its oldest words still work: three
 * syllables (Ash, Hush, Gale), and every word you can make from three of them is a spell. Ten words in all.
 *
 * What makes it play like a puzzle you solve at speed:
 *  - Words leave RESIDUE on what they hit (Kindled, Frosted, Stirred). The next word of a different element
 *    REACTS with it: Ash on frost Shatters, Hush on fire Scalds, Gale on fire spreads Wildfire, Ash on a gust
 *    is an Updraft, Hush on a gust is Stillwind, Gale on frost is an Undertow. Firstword (one of each) answers
 *    whatever residue is there. So the order you speak in matters more than any single spell.
 *  - Your stats shape every word: INT is power, STR is size, DEX is speed (cast time, cooldown, reach), LUCK is
 *    the chance a word surges or echoes. A STR caster's Kilnheart covers the room; a DEX caster's comes back
 *    twice as often.
 *  - Four schools play the same words four ways (see EBabelSpellSchool), each with its own rewards.
 *
 * Not a bullet hell: a word is one shape on the floor, telegraphed for allies like any skill; the depth is in
 * the reactions and the order, never in more things on screen. All of this file is pure and unit tested.
 */

enum class EBabelSpellElement : uint8
{
	None,
	Ash,   // fire and force: damage, burn, Kindled
	Hush,  // stillness and frost: control, chill, Frosted
	Gale,  // wind and motion: speed, reach, Stirred
	Unity  // Firstword only: answers any residue
};

enum class EBabelReaction : uint8
{
	None,
	Shatter,   // Ash on Frosted: the frost breaks for big damage and a stagger
	Scald,     // Hush on Kindled: a burst of steam sunders and chills everything close
	Wildfire,  // Gale on Kindled: the fire leaps to every enemy nearby
	Updraft,   // Ash on Stirred: the gust catches fire and throws the body into the air
	Stillwind, // Hush on Stirred: the wind dies and the body freezes where it stands
	Undertow,  // Gale on Frosted: the cold pulls every chilled enemy nearby into a knot
	Count
};

enum class EBabelSpellSchool : uint8
{
	None,
	Weaver,      // voice syllables, speak the word; Cadence rewards never saying the same word twice
	Wildmage,    // no syllables: a book of random words that SURGE and shift into other words as you cast
	Glyphwright, // voice and speak, but words are written on the floor: they arm, and a dash through one sets it off
	Bloodcaller, // a book of chosen words paid for in blood: half the cooldowns, a price in health, kills feed you
	Count
};

enum class EBabelSpellPerk : uint8
{
	None,
	// Weaver
	RankAsh, RankHush, RankGale, // a syllable's rank (1..4): words carrying it get stronger
	CadenceOfMany,  // Cadence holds 5 stacks and each is worth more
	ResonantChord,  // reactions hit harder
	LongMemory,     // residues last twice as long
	PerfectPitch,   // speaking Firstword finishes every other word's cooldown
	// Wildmage
	SurgeTide,      // more surges
	WildFourth,     // a fourth page in the book
	Fluxcraft,      // a page that shifts keeps a power bonus
	ChaosBloom,     // surged words echo
	LuckyDraw,      // a page that shifts is ready at once
	// Glyphwright
	DeepInk,        // bigger glyphs that wait longer
	Dashwritten,    // a dash through a glyph takes a second off every word
	ChainScript,    // a glyph going off sets off glyphs near it
	TrailSigils,    // dodges leave a small Gale glyph behind
	// Bloodcaller
	RedTithe,       // below half health, words heal for part of their damage
	MartyrsFire,    // words grow stronger the more health you've lost
	Hemorrhage,     // words open wounds (bleed)
	VeinWard,       // casting low on health hardens you
	// Any school
	EmberTongue,    // Ash words are bigger
	WinterTongue,   // Hush words chill deeper
	StormTongue,    // Gale words come back sooner
	Spellblade,     // weapon hits leave your last word's residue: your blade sets up your spells
	Count
};

/** A word: its syllables, its element, and the move it makes before stats and school shape it. */
struct FBabelSpellWord
{
	FName Id;
	FText Name;
	FText Description;
	int32 Ash = 0;
	int32 Hush = 0;
	int32 Gale = 0;
	EBabelSpellElement Element = EBabelSpellElement::None;
	FBabelWeaponArt Move;

	int32 CountOf(EBabelSpellElement Syllable) const;
};

struct FBabelReactionDef
{
	EBabelReaction Reaction = EBabelReaction::None;
	FText Name;
	FText Description;
	/** Multiplier on the hit that sets it off. */
	float DamageScale = 1.f;
	FLinearColor Color = FLinearColor::White;
	/** Radius of the splash (0 = only the body hit). */
	float Radius = 0.f;
};

struct FBabelPerkDef
{
	EBabelSpellPerk Perk = EBabelSpellPerk::None;
	FName Id;
	FText Name;
	FText Description;
	/** None = any school can take it. */
	EBabelSpellSchool School = EBabelSpellSchool::None;
	/** How many times it can be taken (syllable ranks stack to 3). */
	int32 MaxStacks = 1;
};

struct FBabelSchoolDef
{
	EBabelSpellSchool School = EBabelSpellSchool::None;
	FName Id;
	FText Name;
	FText Description;
	/** One line on how it plays. */
	FText Rule;
	FLinearColor Color = FLinearColor::White;
	/** Crafted from syllables (Weaver, Glyphwright) or a book of pages (Wildmage, Bloodcaller). */
	bool bCrafts = true;
};

/** What a caster's stats (and a few perks) do to every word. */
struct FBabelSpellTuning
{
	float Power = 1.f;     // damage and poise (INT)
	float Size = 1.f;      // radius, lane width and length (STR)
	float Haste = 1.f;     // divides cast time and cooldown, stretches reach (DEX)
	float SurgeChance = 0.f; // a surge: bigger and stronger, once (LUCK)
};

/** Everything a word needs to be built: who is casting it, how, and what they've learned. */
struct FBabelSpellCaster
{
	FBabelStats Stats;
	EBabelSpellSchool School = EBabelSpellSchool::None;
	/** Syllable ranks 1..4, indexed by EBabelSpellElement (Ash, Hush, Gale). */
	int32 Ranks[4] = { 0, 1, 1, 1 };
	/** Perk stacks, indexed by EBabelSpellPerk. */
	TArray<int32> Perks;
	int32 CadenceStacks = 0;
	/** Bloodcaller: share of health missing, 0..1. */
	float MissingHealth = 0.f;
	/** Words with their Inflection (the big upgrade that changes how the word works). */
	TArray<FName> Inflected;
	/** Wildmage: power bonus carried by this page (Fluxcraft). */
	float PageBonus = 0.f;
	bool bSurge = false;

	int32 PerkStacks(EBabelSpellPerk Perk) const { return Perks.IsValidIndex(static_cast<int32>(Perk)) ? Perks[static_cast<int32>(Perk)] : 0; }
	bool Has(EBabelSpellPerk Perk) const { return PerkStacks(Perk) > 0; }
};

/** The three syllables you're holding, oldest first. Voicing a fourth pushes the oldest out. */
struct TOWEROFBABEL_API FBabelVoice
{
	static constexpr int32 Size = 3;
	TArray<EBabelSpellElement, TInlineAllocator<Size>> Held;

	void Voice(EBabelSpellElement Syllable);
	bool IsFull() const { return Held.Num() == Size; }
	int32 CountOf(EBabelSpellElement Syllable) const;
	/** The word these three make (order doesn't matter), or None. */
	FName Word() const;
	void Clear() { Held.Reset(); }
};

/** Weaver: say a different word than the last one inside the window and the next word is stronger. */
struct TOWEROFBABEL_API FBabelCadence
{
	FName LastWord;
	float LastTime = -100.f;
	int32 Stacks = 0;

	/** Record a cast at Now; returns the stacks that apply to THIS cast (before it adds its own). */
	int32 Cast(FName Word, float Now, int32 MaxStacks);
	int32 Current(float Now) const;
};

namespace BabelSpells
{
	constexpr float ResidueSeconds = 5.f;
	constexpr float CadenceWindow = 5.f;
	constexpr int32 CadenceMax = 3;
	constexpr float CadencePerStack = 0.1f;
	constexpr float GlyphArmSeconds = 2.f;
	constexpr float GlyphPower = 1.25f;
	constexpr float GlyphDashBonus = 1.3f;
	constexpr float WildSurgeBase = 0.1f;
	constexpr float WildFluxChance = 0.3f;
	constexpr float BloodCooldownScale = 0.5f;
	constexpr float BloodPricePct = 0.06f;
	constexpr float BloodPower = 1.15f;
	constexpr float BloodKillHealPct = 0.04f;
	/** Per syllable held (Weaver, Glyphwright). */
	constexpr float HeldAshDamage = 0.04f;
	constexpr float HeldHushGuard = 0.04f;
	constexpr float HeldGaleSpeed = 0.04f;
	constexpr int32 MaxRank = 4;
	constexpr int32 BookPages = 3;

	TOWEROFBABEL_API const TArray<FBabelSpellWord>& Words();
	TOWEROFBABEL_API const FBabelSpellWord* FindWord(FName Id);
	/** The word made of these counts (they sum to 3), or None. */
	TOWEROFBABEL_API FName WordFor(int32 Ash, int32 Hush, int32 Gale);

	TOWEROFBABEL_API const FBabelReactionDef& Reaction(EBabelReaction Reaction);
	/** What happens when Incoming hits a body carrying Residue. */
	TOWEROFBABEL_API EBabelReaction React(EBabelSpellElement Residue, EBabelSpellElement Incoming);

	TOWEROFBABEL_API const TArray<FBabelSchoolDef>& Schools();
	TOWEROFBABEL_API const FBabelSchoolDef& School(EBabelSpellSchool School);
	TOWEROFBABEL_API const TArray<FBabelPerkDef>& Perks();
	TOWEROFBABEL_API const FBabelPerkDef* FindPerk(EBabelSpellPerk Perk);
	TOWEROFBABEL_API const FBabelPerkDef* FindPerkById(FName Id);

	/** Stats into power, size, haste and surge chance. */
	TOWEROFBABEL_API FBabelSpellTuning TuningFor(const FBabelSpellCaster& Caster);

	/**
	 * The finished move for a word in this caster's hands: stats, ranks, perks, school and Cadence applied.
	 * The hit carries the word's element so the target can take residue and react.
	 */
	TOWEROFBABEL_API bool BuildSpell(FName WordId, const FBabelSpellCaster& Caster, FBabelWeaponArt& OutMove);

	/** Seconds a residue lasts for this caster. */
	TOWEROFBABEL_API float ResidueDuration(const FBabelSpellCaster& Caster);
	/** Multiplier on reaction damage for this caster. */
	TOWEROFBABEL_API float ReactionBonus(const FBabelSpellCaster& Caster);

	/** A word's Inflection: one big upgrade per word, in the spirit of a spell's late-game upgrade. */
	TOWEROFBABEL_API FText InflectionName(FName WordId);
	TOWEROFBABEL_API FText InflectionDescription(FName WordId);
	TOWEROFBABEL_API FName InflectOption(FName WordId);
	TOWEROFBABEL_API FName ImbueOption(FName ImbueId);
	/** "Inflect.<Word>" or "Imbue.<Id>": the word or imbue id, or None. */
	TOWEROFBABEL_API FName ParseInflectOption(FName Option);
	TOWEROFBABEL_API FName ParseImbueOption(FName Option);

	/** Reward option ids: "School.<Id>", "Perk.<Id>", "Word.<Id>". */
	TOWEROFBABEL_API FName SchoolOption(EBabelSpellSchool School);
	TOWEROFBABEL_API FName PerkOption(EBabelSpellPerk Perk);
	TOWEROFBABEL_API FName WordOption(FName WordId);
	TOWEROFBABEL_API bool ParseOption(FName Option, EBabelSpellSchool& OutSchool, EBabelSpellPerk& OutPerk, FName& OutWord);

	/** Perks this caster could be offered now (school or shared, not maxed). */
	TOWEROFBABEL_API TArray<EBabelSpellPerk> AvailablePerks(const FBabelSpellCaster& Caster);

	TOWEROFBABEL_API FString ElementName(EBabelSpellElement Element);
	TOWEROFBABEL_API FLinearColor ElementColor(EBabelSpellElement Element);
	/** "Kindled", "Frosted", "Stirred". */
	TOWEROFBABEL_API FString ResidueName(EBabelSpellElement Element);
	/** "A A H" style spelling of a word, for the HUD. */
	TOWEROFBABEL_API FString Spelling(const FBabelSpellWord& Word);
}
