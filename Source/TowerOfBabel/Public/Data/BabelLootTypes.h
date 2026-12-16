#pragma once

#include "CoreMinimal.h"
#include "Data/BabelItemTypes.h"
#include "Data/BabelEconomyTypes.h"
#include "Combat/BabelWeaponArt.h"
#include "BabelLootTypes.generated.h"

/**
 * Diablo-style loot. A catalog item (Data/BabelCatalog) is a base: a greatsword, a bronze helm. When one drops
 * or sits on the Broker's shelf it is forged: it rolls a rarity, affixes that scale with the floor, and, for
 * legendaries, one power that changes how you fight. Every affix leans on a stat, and the item asks for that stat
 * on top of what its base asks, so a STR greatsword "of the Scholar" needs STR and INT: items live between stats.
 */

/** One rolled affix on a forged item: "Searing" (12% burn) or "of the Hare" (+6% speed). */
USTRUCT(BlueprintType)
struct FBabelRolledAffix
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Loot") FName AffixId;
	/** What it does, rolled and scaled to the item level. Same effects as augments and talismans. */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") FBabelPassive Passive;
};

/** One item instance: a base from the catalog plus what it rolled. Lives in the owner's build, keyed by Uid. */
USTRUCT(BlueprintType)
struct FBabelForgedItem
{
	GENERATED_BODY()

	/** "Forged_12". What Equipped and the backpack hold instead of a catalog id. */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") FName Uid;
	/** The catalog item it was forged from. */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") FName BaseId;
	UPROPERTY(BlueprintReadOnly, Category = "Loot") EBabelRarity Rarity = EBabelRarity::Common;
	/** Floor it dropped on, 1 to 9. Affixes grow with it. */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") int32 ItemLevel = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Loot") TArray<FBabelRolledAffix> Affixes;
	/** Legendaries only: the power (Data/BabelLoot). */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") FName Power;
	/** Base requirement + what the affixes and power ask. Computed when forged. */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") FBabelStatRequirement Requirement;
	/** Bought blind from the Broker's lot: shows as "???" until it's yours. */
	UPROPERTY(BlueprintReadOnly, Category = "Loot") bool bUnidentified = false;

	bool IsValid() const { return !BaseId.IsNone(); }
};

/** A rolled affix's template. */
struct FBabelAffixDef
{
	FName Id;
	FText Name;
	/** Prefix ("Searing Greatsword") or suffix ("Greatsword of the Hare"). */
	bool bPrefix = true;
	EBabelAugmentEffect Effect = EBabelAugmentEffect::StatBoost;
	/** For StatBoost. */
	EBabelStat Stat = EBabelStat::Strength;
	/** Roll range at item level 1. */
	float Min = 1.f;
	float Max = 1.f;
	/** Fraction added per item level past 1 (0.1 = +10% per floor). Stat boosts and flags don't grow. */
	float Growth = 0.f;
	/** Bit per EBabelGearSlot this can roll on. */
	uint16 SlotMask = 0xFFFF;
	/** The stat the item asks for when it carries this affix. */
	EBabelStat Affinity = EBabelStat::Strength;
	/** Lowest rarity that can roll it (strong affixes are Epic and up). */
	EBabelRarity MinRarity = EBabelRarity::Rare;
	float Weight = 1.f;
};

/** A legendary power: one build-defining effect on one item. */
struct FBabelLegendaryPower
{
	FName Id;
	FText Name;
	FText Description;
	TArray<FBabelPassive> Passives;
	uint16 SlotMask = 0xFFFF;
	/** Always two stats: legendaries sit between builds. */
	FBabelStatRequirement Requirement;
	EBabelForce Force = EBabelForce::Neutral;
};

/** What a consumable does when used. */
UENUM(BlueprintType)
enum class EBabelConsumableKind : uint8
{
	Potion, // heals (and maybe more) at once
	Elixir, // a timed buff on you
	Throw,  // a burst around you (bombs, salts, jars)
	Wrath,  // fills the ultimate meter
	Ward    // sits on the belt and saves you once (never used by hand)
};

/** Potions, elixirs and bombs: single use, carried on the belt, bought from the Broker or dropped by elites. */
USTRUCT(BlueprintType)
struct FBabelConsumableDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Consumable") FName Id;
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") FText Name;
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") FText Description;
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") EBabelConsumableKind Kind = EBabelConsumableKind::Potion;
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") EBabelRarity Rarity = EBabelRarity::Common;
	/** Potions: fraction of max health. Wrath: wrath added. Ward: fraction of max health you come back with. */
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") float Magnitude = 0.f;
	/** Elixirs (and potions that also buff): put on you. */
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") FBabelMoveBuff Buff;
	/** Throws: the burst, fired at your feet as an area move. */
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") FBabelWeaponArt Burst;
	/** Price on floor 1; PerFloor added each floor after. */
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") int32 BasePrice = 40;
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") int32 PerFloor = 5;
	/** How many fit in one belt slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Consumable") int32 MaxStack = 2;

	bool IsHealing() const { return Kind == EBabelConsumableKind::Potion; }
};

/** One belt slot: a consumable and how many. */
USTRUCT(BlueprintType)
struct FBabelBeltSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Belt") FName Id;
	UPROPERTY(BlueprintReadOnly, Category = "Belt") int32 Count = 0;
};

/**
 * Vault relics: the luxury shelf. Expensive (200 to 400 gold), one at a time, never offered anywhere else.
 * They take no augment slot and no talisman room: money you saved turns into a second build engine.
 */
USTRUCT(BlueprintType)
struct FBabelRelicDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Relic") FName Id;
	UPROPERTY(BlueprintReadOnly, Category = "Relic") FText Name;
	UPROPERTY(BlueprintReadOnly, Category = "Relic") FText Description;
	UPROPERTY(BlueprintReadOnly, Category = "Relic") int32 Price = 250;
	UPROPERTY(BlueprintReadOnly, Category = "Relic") TArray<FBabelPassive> Passives;
	UPROPERTY(BlueprintReadOnly, Category = "Relic") FBabelStatRequirement Requirement;
	UPROPERTY(BlueprintReadOnly, Category = "Relic") EBabelForce Force = EBabelForce::Neutral;
	/** The economy relics: more interest room (gold held that still earns). */
	UPROPERTY(BlueprintReadOnly, Category = "Relic") int32 InterestCapBonus = 0;
	/** The economy relics: Broker discount, percent. */
	UPROPERTY(BlueprintReadOnly, Category = "Relic") int32 DiscountPct = 0;
};

/** Data-driven set bonus (Data/BabelSets): the passives you get at N pieces worn. */
struct FBabelSetBonusDef
{
	EBabelSetId Set = EBabelSetId::None;
	int32 Pieces = 2;
	FText Text;
	TArray<FBabelPassive> Passives;
};
