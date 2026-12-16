#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/BabelDice.h"
#include "Data/BabelAugmentTypes.h"
#include "Combat/BabelWeaponArt.h"
#include "Data/BabelItemTypes.h"
#include "Data/BabelSkillTypes.h"
#include "Data/BabelEconomyTypes.h"
#include "Data/BabelLootTypes.h"
#include "BabelBuildComponent.generated.h"

/** One line of the modifier stack: where a number came from. "Ziggurat Bronze (2)  +1 STR". */
USTRUCT(BlueprintType)
struct FBabelModifierLine
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Build") FString Source;
	UPROPERTY(BlueprintReadOnly, Category = "Build") FString What;
	UPROPERTY(BlueprintReadOnly, Category = "Build") float Value = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBabelBuildChanged);

/**
 * A champion's run build: level, stats, gear, training, augments and set bonuses, and the modifier stack
 * that explains every number ("Readable power" pillar). The character reads its final stats, defense and
 * weapon from here and rebuilds whenever OnBuildChanged fires. Rivals use the same component, so a rival
 * is just a champion def plus a level, gear and augments (ghost builds can slot in later).
 */
UCLASS(ClassGroup = (Babel), meta = (BlueprintSpawnableComponent))
class TOWEROFBABEL_API UBabelBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBabelBuildComponent();

	UPROPERTY(BlueprintAssignable, Category = "Build")
	FBabelBuildChanged OnBuildChanged;

	// ---- Setup ----
	/** Start a run as this champion: base stats, starting kit and training. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	void InitFromChampion(FName ChampionId);

	UFUNCTION(BlueprintPure, Category = "Build")
	bool IsInitialized() const { return !ChampionId.IsNone(); }

	UFUNCTION(BlueprintPure, Category = "Build")
	FName GetChampionId() const { return ChampionId; }

	const FBabelChampionDef* GetChampion() const;

	// ---- Stats ----
	UFUNCTION(BlueprintPure, Category = "Build")
	FBabelStats GetFinalStats() const { return FinalStats; }

	UFUNCTION(BlueprintPure, Category = "Build")
	FBabelStats GetBaseStats() const { return BaseStats; }

	/** Every modifier, for the character sheet. */
	const TArray<FBabelModifierLine>& GetModifierStack() const { return Modifiers; }

	// ---- Levels ----
	UFUNCTION(BlueprintPure, Category = "Build")
	int32 GetLevel() const { return Level; }

	UFUNCTION(BlueprintPure, Category = "Build")
	int32 GetUnspentStatPoints() const { return UnspentStatPoints; }

	/** Design doc growth rule: +1 primary stat on even levels, a free point on odd levels, plus max HP. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	void GainLevel();

	UFUNCTION(BlueprintCallable, Category = "Build")
	bool SpendStatPoint(EBabelStat Stat);

	/** Spend all free points on the primary stat (for AI rivals). */
	void AutoSpendStatPoints();

	// ---- Gear ----
	UFUNCTION(BlueprintPure, Category = "Build")
	bool CanEquip(FName ItemId, FString& OutReason) const;

	/** Equips if the stats allow; the replaced item goes to the bag. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool Equip(FName ItemId);

	/**
	 * Take an item: equips it if you can (what it replaces goes to the backpack), else packs it. With no room
	 * in the backpack the Broker's runner sells it for you (GetLastOverflowNote says so) and this returns false.
	 */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool GiveItem(FName ItemId, bool bAutoEquip = true);

	const TMap<EBabelGearSlot, FName>& GetEquipped() const { return Equipped; }
	const TArray<FName>& GetBag() const { return Bag; }

	const FBabelItemDef* GetWeaponItem() const;
	const FBabelWeaponProfile* GetWeapon() const;

	int32 CountSetPieces(EBabelSetId Set) const;

	// ---- Loot (Data/BabelLoot): forged items and the backpack ----
	/** The catalog item behind an id: a catalog id itself, or a forged item's base. */
	const FBabelItemDef* ResolveItem(FName ItemId) const;
	const FBabelForgedItem* FindForged(FName ItemId) const { return Forged.Find(ItemId); }
	/** Keep a forged item (it may only be on offer for now) and give it a Uid. Returns the Uid. */
	FName RegisterForged(FBabelForgedItem Item);
	/** Roll a drop for this champion: a base that suits it, a rarity for the floor, registered. Returns the Uid. */
	FName ForgeDrop(int32 FloorIndex, float RarityBias, FRandomStream& Rng, int32 SetChancePct = 15);
	/** Forget forged items that aren't equipped, packed or in Keep (old shelves and reward cards). */
	void PruneForged(const TArray<FName>& Keep);
	/** Clear the unidentified flag (the blind lot, once paid for), or set it with bKnown false. */
	void Identify(FName ItemId, bool bKnown = true);
	FString GetItemName(FName ItemId) const;
	/** Base requirement, raised by the item's affixes and power. */
	FBabelStatRequirement GetItemRequirement(FName ItemId) const;
	EBabelRarity GetItemRarity(FName ItemId) const;
	/** "+1 STR, 12% burn" and a legendary's power. Empty for a plain catalog item. */
	FString DescribeItemRolls(FName ItemId) const;
	int32 GetItemSellPrice(FName ItemId) const;
	/** The item now worn in the slot this one would take, or None. */
	FName GetEquippedFor(FName ItemId) const;

	/** Backpack room: 4, +1 per STR modifier point. Strong champions carry more spares. */
	int32 GetBackpackCapacity() const;
	bool HasBackpackRoom() const { return Bag.Num() < GetBackpackCapacity(); }
	/** Sell a packed item to the Broker. Returns the gold paid. */
	int32 SellBagItem(int32 BagIndex);
	/** Wear a packed item; what it replaces takes its place in the pack. */
	bool EquipFromBag(int32 BagIndex);
	const FString& GetLastOverflowNote() const { return LastOverflowNote; }

	// ---- Belt (Data/BabelConsumables) ----
	const TArray<FBabelBeltSlot>& GetBelt() const { return Belt; }
	/** 3 slots, 4 at DEX 15. */
	int32 GetBeltCapacity() const;
	/** True if one more fits (a stack with room, or a free slot). */
	bool CanCarry(FName ConsumableId) const;
	bool AddConsumable(FName ConsumableId, int32 Count = 1);
	/** Take one out (it was used). False if there is none. */
	bool TakeConsumable(FName ConsumableId);
	int32 CountConsumable(FName ConsumableId) const;
	/** The belt slot T uses. R / X in a fight moves it along. */
	int32 GetSelectedBeltSlot() const { return Belt.Num() ? FMath::Clamp(SelectedBeltSlot, 0, Belt.Num() - 1) : INDEX_NONE; }
	void CycleBelt() { SelectedBeltSlot = Belt.Num() ? (GetSelectedBeltSlot() + 1) % Belt.Num() : 0; OnBuildChanged.Broadcast(); }
	/** The best healing draught on the belt (biggest heal), or None. */
	FName GetBestDraught() const;
	int32 GetDraughtsBought() const { return DraughtsBought; }
	void NotifyDraughtBought() { ++DraughtsBought; }

	// ---- Vault relics (Data/BabelVault) ----
	const TArray<FName>& GetRelics() const { return Relics; }
	bool QualifiesForRelic(FName RelicId) const;
	/** Pay and keep. Fails without the gold, the stats, or if owned. */
	bool BuyRelic(FName RelicId, int32 Price);

	/** Interest stops growing at this much (8, raised by relics and Usurer's Finery). */
	int32 GetInterestCap() const;
	/** Broker prices are multiplied by this (relic discounts, never below 0.7). */
	float GetShopPriceScale() const;
	bool HasSetBonus(EBabelSetId Set, int32 Pieces) const { return CountSetPieces(Set) >= Pieces; }

	// ---- Training ----
	EBabelProficiency GetWeaponProficiency(EBabelWeaponFamily Family) const;
	static int32 ProficiencyBonus(EBabelProficiency Rank);

	UFUNCTION(BlueprintCallable, Category = "Build")
	void TrainWeapon(EBabelWeaponFamily Family);

	/** True if wearing armor heavier than trained and Ziggurat 4-piece isn't removing the penalty. */
	bool HasArmorPenalty() const;

	// ---- Spellcraft (Data/BabelSpellcraft): links on skills and school keystones ----
	const TMap<FName, FName>& GetSkillLinks() const { return SkillLinks; }
	FName GetLinkOn(FName SkillId) const { return SkillLinks.FindRef(SkillId); }
	const TArray<FName>& GetKeystones() const { return Keystones; }
	/** Take a "Link.<Link>.<Skill>" or "Keystone.<Id>" option. False if it doesn't fit. */
	bool ApplySpellcraftOption(FName Option);
	TArray<FName> RollSpellcraftOptions(int32 Count, FRandomStream& Rng) const;
	/** Rivals: take Picks spellcraft options. */
	void AutoSpellcraft(int32 Picks, FRandomStream& Rng);

	// ---- Crossroads (Progression/BabelCrossroads) ----
	/** The roads taken at this champion's talent forks, in order. */
	const TArray<FName>& GetCrossroads() const { return Crossroads; }
	/** The fork reached and not yet decided (0..2), or INDEX_NONE. */
	int32 GetPendingCrossroad() const;
	/** Take a road at a fork reached. False if it's another champion's, not reached or already decided. */
	bool TakeCrossroad(FName Road);
	/** Rivals: take a road at every fork reached. */
	void AutoTakeCrossroads(FRandomStream& Rng);

	// ---- Augments ----
	UFUNCTION(BlueprintPure, Category = "Build")
	bool Qualifies(FName AugmentId) const;

	UFUNCTION(BlueprintCallable, Category = "Build")
	bool AddAugment(FName AugmentId);

	bool HasAugment(EBabelAugmentEffect Effect) const;
	float SumAugment(EBabelAugmentEffect Effect) const;
	const TArray<FName>& GetAugments() const { return Augments; }
	/** The augment the last AddAugment swapped out of its slot, or None. */
	FName GetLastReplacedAugment() const { return LastReplacedAugment; }

	/**
	 * Up to Count augments the champion qualifies for, favouring the floor's force, never one already owned
	 * (unless stackable), never spell-only ones. The design doc rule: you are only offered what you qualify for.
	 */
	/** Weighted augment offer. FloorIndex >= 0 turns on rarity tiers (rarer tiers open on later floors, LUCK leans
	 *  toward them); -1 offers every tier evenly, for tests and fixed gifts. Prerequisites always apply. */
	TArray<FName> RollAugmentChoices(int32 Count, EBabelForce FloorForce, FRandomStream& Rng, int32 FloorIndex = -1) const;
	/** One augment of exactly this tier that you could take now (stats, prerequisites, not held), for the Temple's
	 *  shelf. The floor's force is favoured. None if nothing fits. */
	FName RollAugmentOfTier(EBabelRarity Tier, EBabelForce FloorForce, FRandomStream& Rng) const;
	/** Gold find %: augments, gear and relics, plus LUCK (+3% a point over 10, at most +30%). */
	float GetGoldFindPct() const;

	/** Up to Count items not owned, weighted toward ones the champion can equip. */
	TArray<FName> RollGearChoices(int32 Count, FRandomStream& Rng) const;

	// ---- Economy: gold and talismans ----
	int32 GetGold() const { return Gold; }
	/** Adds gold (gold find already applied by the caller's bounty maths). */
	void AddGold(int32 Amount);
	bool SpendGold(int32 Amount);

	const TArray<FName>& GetTalismans() const { return Talismans; }
	bool HasTalismanRoom() const { return Talismans.Num() < BabelEconomy::MaxTalismans; }

	/** Price to buy a talisman now, using the components you carry. */
	int32 GetTalismanPrice(FName TalismanId) const;

	/**
	 * Buy a talisman: spends the gold, uses up carried components for a finished one.
	 * Fails without the gold or the room (a finished talisman frees the room its components took).
	 */
	bool BuyTalisman(FName TalismanId);
	/** Sell for half its full price. */
	int32 SellTalisman(int32 Index);

	/** Kills since you were last hit. Feeds Bounty talismans. */
	int32 GetKillStreak() const { return KillStreak; }
	void NotifyKill() { ++KillStreak; }
	void NotifyHurt() { KillStreak = 0; }

	int32 GetTomesBought() const { return TomesBought; }
	/** Buy a stat point from the Broker. */
	void BuyTome() { ++TomesBought; ++UnspentStatPoints; Recalculate(); }

	/** Rivals shop too: spend a floor's worth of gold on talismans. */
	void AutoBuyTalismans(int32 Budget, FRandomStream& Rng);

	// ---- Ultimate ----
	FName GetUltimate() const { return Ultimate; }
	bool QualifiesForUltimate(FName UltimateId) const;
	void SetUltimate(FName UltimateId);
	/** Up to Count ultimates you qualify for (all of them if fewer qualify), favouring your primary stat's school. */
	TArray<FName> RollUltimateChoices(int32 Count, FRandomStream& Rng) const;

	/** Every passive from augments and talismans, for the code that sums effects. */
	void GatherPassives(TArray<TPair<FString, FBabelPassive>>& Out, bool bWithBreakpoints = true) const;

	/** Stat breakpoints your final stats meet (indices into BabelStatBreakpoints::All()). */
	const TArray<int32>& GetActiveBreakpoints() const { return ActiveBreakpoints; }
	/** An active stat breakpoint carries this effect. */
	bool BreakpointsCarry(EBabelAugmentEffect Effect) const;

	// ---- Skills ----
	/** The skill bar, slot order. A run starts with the champion's one skill. */
	const TArray<FBabelLearnedSkill>& GetSkills() const { return Skills; }
	const FBabelLearnedSkill* FindLearnedSkill(FName SkillId) const;
	bool HasFreeSkillSlot() const { return Skills.Num() < BabelSkills::MaxSlots; }

	/** Stats meet the skill's requirement. */
	UFUNCTION(BlueprintPure, Category = "Build")
	bool QualifiesForSkill(FName SkillId) const;

	/** Learn a new skill into the next free slot. The starting skill ignores requirements. */
	bool LearnSkill(FName SkillId, bool bIgnoreRequirement = false);

	/** +1 rank, up to the max. Fails while a rune choice is pending. */
	bool RankUpSkill(FName SkillId);

	/** Learn it if new, rank it up if known: what a skill reward card does. */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool AdvanceSkill(FName SkillId);

	/** Lock in one of the skill's runes (once it reached the rune rank). */
	UFUNCTION(BlueprintCallable, Category = "Build")
	bool ChooseRune(FName SkillId, int32 RuneIndex);

	/** First skill on the bar that reached the rune rank without a rune, or None. */
	FName GetSkillAwaitingRune() const;

	/** Rank 5: keep one of the skill's Masteries. False if it isn't waiting for one or MasteryId isn't offered. */
	UFUNCTION(BlueprintCallable, Category = "Build|Skills")
	bool ChooseMastery(FName SkillId, FName MasteryId);

	/** A skill at rank 5 still choosing its Mastery, or None. */
	FName GetSkillAwaitingMastery() const;

	/**
	 * Up to Count skill offers: new skills you qualify for (while the bar has room, at least one when possible)
	 * and rank-ups of skills you have, favouring the floor's force and your primary stat's school.
	 */
	TArray<FName> RollSkillChoices(int32 Count, EBabelForce FloorForce, FRandomStream& Rng) const;

	/** The finished move for a bar slot: rank, rune, and Art Mastery on the cooldown. */
	bool BuildSkillMove(int32 Slot, FBabelWeaponArt& OutMove) const;

	/** Rivals: take Picks skill rewards the way a player would, runes chosen at random. */
	void AutoAdvanceSkills(int32 Picks, EBabelForce FloorForce, FRandomStream& Rng);

	// ---- Derived numbers ----
	float GetDefenseRating(EBabelDamageType Type) const;
	float GetMaxHealth() const { return MaxHealth; }
	float GetMaxStamina() const { return MaxStamina; }
	float GetMaxPoise() const { return MaxPoise; }
	float GetStaminaRegenScale() const { return StaminaRegenScale; }
	float GetRiposteMultiplier() const { return RiposteMultiplier; }
	int32 GetCritThreshold() const { return CritThreshold; }

	/** Light chain and heavy attack from the equipped weapon and training. */
	/** The equipped weapon's special move. Expert and Master training shorten its cooldown. */
	void BuildWeaponArt(FBabelWeaponArt& OutArt) const;

	void BuildAttacks(TArray<FBabelAttack>& OutLightCombo, FBabelAttack& OutHeavy) const;

	/** Everything this champion brings to one roll. The target's defense is filled in by the target. */
	FBabelRollContext MakeRollContext(const FBabelAttack& Attack) const;

	/** Readable average and DPS for the sheet. */
	float AverageHit(const FBabelAttack& Attack) const;

	/** Rebuild everything and broadcast. Called after any change. */
	void Recalculate();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Build")
	FName ChampionId;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	FBabelStats BaseStats;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	int32 Level = 1;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	int32 UnspentStatPoints = 0;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TMap<EBabelGearSlot, FName> Equipped;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TArray<FName> Bag;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TArray<FName> Augments;
	TArray<FName> Crossroads;
	TMap<FName, FName> SkillLinks;
	TArray<FName> Keystones;

	FName LastReplacedAugment;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TMap<EBabelWeaponFamily, EBabelProficiency> WeaponTraining;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TArray<FBabelLearnedSkill> Skills;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	EBabelArmorWeight ArmorWeightTrained = EBabelArmorWeight::Medium;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	int32 Gold = 0;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TArray<FName> Talismans;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	FName Ultimate;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	int32 TomesBought = 0;

	/** Forged items by Uid: everything worn or packed that isn't a plain catalog item, and what's on offer. */
	UPROPERTY(VisibleAnywhere, Category = "Build")
	TMap<FName, FBabelForgedItem> Forged;
	int32 NextForgedUid = 1;
	FString LastOverflowNote;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TArray<FBabelBeltSlot> Belt;
	int32 SelectedBeltSlot = 0;
	int32 DraughtsBought = 0;

	UPROPERTY(VisibleAnywhere, Category = "Build")
	TArray<FName> Relics;

	int32 KillStreak = 0;

private:
	void AddStatModifier(const FString& Source, EBabelStat Stat, int32 Amount);
	void AddLine(const FString& Source, const FString& What, float Value);
	bool SlotFor(const FBabelItemDef& Item, EBabelGearSlot& OutSlot) const;
	/** Affixes, legendary powers, data-driven set bonuses and vault relics: the passives gear brings. */
	void GatherGearPassives(TArray<TPair<FString, FBabelPassive>>& Out) const;
	/** Sell an item the pack can't hold and say so. */
	void OverflowSell(FName ItemId);

	// Derived
	FBabelStats FinalStats;
	TArray<FBabelModifierLine> Modifiers;
	float Armor = 0.f;
	float PoiseDefense = 0.f;
	float Ward = 0.f;
	float MaxHealth = 100.f;
	float MaxStamina = 100.f;
	float MaxPoise = 50.f;
	float StaminaRegenScale = 1.f;
	float RiposteMultiplier = 1.5f;
	int32 CritThreshold = 20;

private:
	/** Recomputed in Recalculate from FinalStats. */
	TArray<int32> ActiveBreakpoints;
};
