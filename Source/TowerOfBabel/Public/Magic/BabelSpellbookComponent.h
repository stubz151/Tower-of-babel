#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Magic/BabelSpells.h"
#include "Magic/BabelImbues.h"
#include "Magic/BabelSpellFeel.h"
#include "BabelSpellbookComponent.generated.h"

class ABabelCharacter;
class ABabelTelegraphActor;

/**
 * A champion's magic for the run: the school, the syllables in the mouth, the book of pages, cooldowns, Cadence,
 * perks and the glyphs on the floor. The numbers come from BabelSpells; this component holds the state and
 * hands finished moves to the character, which casts them through the same special-move ability as skills
 * (so spells get cast poses, hyper armor, echoes and telegraphs for free).
 */
UCLASS(ClassGroup = (Babel), meta = (BlueprintSpawnableComponent))
class TOWEROFBABEL_API UBabelSpellbookComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBabelSpellbookComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- School ----
	EBabelSpellSchool GetSchool() const { return School; }
	bool HasMagic() const { return School != EBabelSpellSchool::None; }
	bool Crafts() const { return BabelSpells::School(School).bCrafts; }
	void ChooseSchool(EBabelSpellSchool InSchool, FRandomStream& Rng);

	// ---- Crafting (Weaver, Glyphwright) ----
	/** Put a syllable in the mouth. False for book schools. */
	bool VoiceSyllable(EBabelSpellElement Syllable);
	const FBabelVoice& GetVoice() const { return Voice; }
	/** The word the held syllables make, or None. */
	FName GetVoicedWord() const { return Voice.Word(); }
	int32 GetRank(EBabelSpellElement Syllable) const;

	// ---- Book (Wildmage, Bloodcaller) ----
	const TArray<FName>& GetPages() const { return Pages; }
	int32 GetMaxPages() const;
	float GetPageBonus(int32 Page) const { return PageBonuses.IsValidIndex(Page) ? PageBonuses[Page] : 0.f; }

	// ---- Casting ----
	/** Page -1 speaks the voiced word (crafting schools); 0.. casts a page (book schools). */
	bool IsReady(int32 Page) const;
	float GetCooldownRemaining(int32 Page) const;
	float GetWordCooldownRemaining(FName Word) const;
	/** The word a page or the voice would cast now. */
	FName WordAt(int32 Page) const;
	/**
	 * Build the move for this cast and pay for it: cooldown, Cadence, surges, blood price, flux. Call only when
	 * the cast is really going out (the character's special-move start).
	 */
	bool PrepareCast(int32 Page, FBabelWeaponArt& OutMove, FName& OutWord);

	/** The caster as the pure rules see it (stats, ranks, perks, health). */
	FBabelSpellCaster MakeCaster() const;

	// ---- Held syllables (crafting schools): what the mouth gives the body ----
	float HeldDamageScale() const;
	float HeldGuardScale() const;
	float HeldSpeedScale() const;

	// ---- Reactions and residue ----
	float GetResidueDuration() const { return BabelSpells::ResidueDuration(MakeCaster()); }
	float GetReactionBonus() const { return BabelSpells::ReactionBonus(MakeCaster()); }
	/** Spellblade: the residue a weapon hit leaves (None without the perk or before a first word). */
	EBabelSpellElement GetSpellbladeElement() const;
	/** A word hit something: blood schools heal, reactions are counted for the HUD. */
	void OnSpellHit(int32 Damage, bool bKilled, EBabelReaction Reaction);
	EBabelReaction GetLastReaction() const { return LastReaction; }
	float GetLastReactionTime() const { return LastReactionTime; }
	int32 GetReactionCount() const { return ReactionCount; }
	int32 GetCadence() const;
	int32 GetCadenceMax() const;
	bool WasLastCastSurged() const { return bLastSurged; }

	// ---- Weaving (Magic/BabelSpellFeel): words spoken at the right moment ----
	/** A weave's event just happened (a parry, a perfect dodge, a charged heavy or a chain finisher landed). */
	void NoteWeave(EBabelWeave Weave);
	/** The weave the next word would get, or None. */
	EBabelWeave GetOpenWeave() const;
	float GetOpenWeaveTimeLeft() const;
	/** The weave the last cast got (for the popup and HUD), and when. */
	EBabelWeave GetLastWeave() const { return LastWeave; }
	float GetLastWeaveTime() const { return LastWeaveTime; }
	/** Hand back a share of the cooldown the last cast paid (a Perfect draw). */
	void RefundLastCast(float Fraction);
	/** A page (or the voiced word, Page -1) just came off cooldown: the HUD flashes it. */
	bool IsReadyFlashing(int32 Page) const;

	// ---- Imbues (magic in the weapon) ----
	const FBabelImbueLoadout& GetLoadout() const { return Loadout; }
	const FBabelImbueState& GetImbueState() const { return ImbueState; }
	/** Judge a weapon hit (not a skill or spell): what the imbues add. Pays Steel Cadence refunds itself. */
	FBabelImbueProc EvaluateImbues(const FBabelAttack& Attack, EBabelSpellElement VictimResidue, bool bVictimChilled);

	// ---- Inflections ----
	bool IsInflected(FName Word) const { return Inflected.Contains(Word); }
	const TArray<FName>& GetInflected() const { return Inflected; }

	// ---- Glyphs ----
	void TrackGlyph(ABabelTelegraphActor* Glyph, const FBabelWeaponArt& Move, const FVector& At, float Yaw);
	int32 GetLiveGlyphs() const;

	// ---- Rewards ----
	int32 GetPerkStacks(EBabelSpellPerk Perk) const { return Perks.IsValidIndex(static_cast<int32>(Perk)) ? Perks[static_cast<int32>(Perk)] : 0; }
	bool HasPerk(EBabelSpellPerk Perk) const { return GetPerkStacks(Perk) > 0; }
	/** Options for a spell shrine step: perks, and new words for the book schools. */
	TArray<FName> RollRewardOptions(int32 Count, FRandomStream& Rng) const;
	/** Take a reward option (a school, a perk or a word). */
	bool ApplyOption(FName Option, FRandomStream& Rng);
	/** Options for the school choice. */
	static TArray<FName> SchoolOptions();

private:
	ABabelCharacter* GetBabelOwner() const;
	void SetPerk(EBabelSpellPerk Perk, int32 Stacks);
	FName RandomWordNotInBook(FRandomStream& Rng) const;
	void LearnPage(FName Word, FRandomStream& Rng);
	void WriteGlyph(const FBabelShapeParams& Shape, const FBabelAttack& Hit, const FVector& At, float Yaw, float Arm);
	void TickGlyphs();
	/** Pings when pages or the voiced word come off cooldown. */
	void TickReadyPings();

	struct FGlyph
	{
		TWeakObjectPtr<ABabelTelegraphActor> Actor;
		FBabelShapeParams Shape;
		FBabelAttack Hit;
		FVector At = FVector::ZeroVector;
		float Yaw = 0.f;
		bool bDone = false;
	};

	EBabelSpellSchool School = EBabelSpellSchool::None;
	FBabelImbueLoadout Loadout;
	FBabelImbueState ImbueState;
	TArray<FName> Inflected;
	/** Words this caster has spoken (crafters are offered Inflections for these). */
	TSet<FName> SpokenWords;
	FBabelVoice Voice;
	FBabelCadence Cadence;
	TArray<int32> Perks;
	int32 Ranks[4] = { 0, 1, 1, 1 };
	TArray<FName> Pages;
	TArray<float> PageBonuses;
	TArray<float> PageReadyAt;
	TMap<FName, float> WordReadyAt;
	TArray<FGlyph> Glyphs;
	EBabelSpellElement LastElement = EBabelSpellElement::None;
	EBabelReaction LastReaction = EBabelReaction::None;
	float LastReactionTime = -100.f;
	int32 ReactionCount = 0;
	float LastSigilTime = -100.f;
	float SeenDodgeTime = -100.f;
	bool bLastSurged = false;
	FRandomStream CastRng;

	FBabelWeaveClock WeaveClock;
	FName LastCastWord;
	int32 LastCastPage = -1;
	EBabelWeave LastWeave = EBabelWeave::None;
	float LastWeaveTime = -100.f;
	TArray<bool> PageWasReady;
	TArray<float> PageFlashUntil;
	bool bVoicedWasReady = false;
	FName LastVoicedWord;
	float VoicedFlashUntil = -100.f;
};
