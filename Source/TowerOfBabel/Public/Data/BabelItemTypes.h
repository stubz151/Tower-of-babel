#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelItemTypes.generated.h"

/** Gear slots from the design doc: main hand, off hand, head, chest, hands, feet, one relic, two trinkets. */
UENUM(BlueprintType)
enum class EBabelGearSlot : uint8
{
	MainHand,
	OffHand,
	Head,
	Chest,
	Hands,
	Feet,
	Relic,
	Trinket1,
	Trinket2
};

/** Weapon families. Each trains separately (Untrained, Trained, Expert, Master). */
UENUM(BlueprintType)
enum class EBabelWeaponFamily : uint8
{
	Blades,
	Blunt,
	Polearms,
	Bows,
	Thrown,
	Focus,       // staves, wands, tomes
	Instruments,
	Cards,
	Natural,     // claws, bites, tails
	None
};

UENUM(BlueprintType)
enum class EBabelArmorWeight : uint8
{
	None,
	Light,
	Medium,
	Heavy
};

/** How a weapon's damage is shaped. Steady: high base + small die. Quick: low base, many hits. Swingy: no base, big dice. */
UENUM(BlueprintType)
enum class EBabelWeaponShape : uint8
{
	Steady,
	Quick,
	Swingy
};

/** The three forces that rule floors, plus culture sets and neutral items. */
UENUM(BlueprintType)
enum class EBabelForce : uint8
{
	Neutral,
	Angelic,
	Demonic,
	Spirit,
	Culture
};

UENUM(BlueprintType)
enum class EBabelSetId : uint8
{
	None,
	SeraphsVigil,      // angelic
	InfernalContract,  // demonic
	AncestorsBreath,   // spirit
	ZigguratBronze,    // culture
	// Data-driven sets (Data/BabelSets): bonuses are passives, each set sits between two stats.
	KilnwrightRegalia, // STR + INT, demonic: fire and quakes
	LapisChoir,        // INT + LUCK, angelic: skills and echoes
	FoxgloveSilks,     // DEX + LUCK, spirit: speed, bleeds and arcs
	UsurersFinery      // LUCK + STR, culture: gold, bounties and crits
};

UENUM(BlueprintType)
enum class EBabelProficiency : uint8
{
	Untrained,
	Trained,
	Expert,
	Master
};

UENUM(BlueprintType)
enum class EBabelRarity : uint8
{
	Common,
	Rare,
	Epic,
	Legendary
};

/** Minimum stats to use something. 0 means no requirement. */
USTRUCT(BlueprintType)
struct FBabelStatRequirement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	int32 Strength = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	int32 Dexterity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	int32 Intelligence = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Requirement")
	int32 Luck = 0;

	bool IsMetBy(const FBabelStats& Stats) const;

	/** e.g. "STR 15, LUCK 13". Empty if there are no requirements. */
	FString Describe() const;

	/** e.g. "needs STR 15 (have 14)". Empty if met. */
	FString DescribeMissing(const FBabelStats& Stats) const;

	/** How many different stats this asks for. Cross-domain augments ask for 2+. */
	int32 NumStatsRequired() const;

	static FBabelStatRequirement Make(int32 Str, int32 Dex = 0, int32 Int = 0, int32 Lck = 0);
};

/** A flat stat bonus, e.g. +1 STR from a set or +2 LUCK from a trinket. */
USTRUCT(BlueprintType)
struct FBabelStatBonus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonus")
	EBabelStat Stat = EBabelStat::Strength;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bonus")
	int32 Amount = 0;
};

/** What a weapon does when swung. The character builds its light combo and heavy attack from this. */
USTRUCT(BlueprintType)
struct FBabelWeaponProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EBabelWeaponFamily Family = EBabelWeaponFamily::Blades;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EBabelWeaponShape Shape = EBabelWeaponShape::Steady;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 BaseDamage = 9;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 DiceCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 DiceSides = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EBabelDamageType DamageType = EBabelDamageType::Physical;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EBabelStat ScalingStat = EBabelStat::Strength;

	/** Number of hits in the light chain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (ClampMin = "1", ClampMax = "5"))
	int32 ComboLength = 3;

	/** Hits per swing (twin daggers strike twice). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon", meta = (ClampMin = "1", ClampMax = "3"))
	int32 HitsPerSwing = 1;

	/** Seconds from the start of one light swing to the next, roughly. Lower is faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float SwingTime = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float StaminaPerSwing = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float Range = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float ArcDegrees = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float PoiseDamage = 15.f;

	/** Heavy attack type. Most heavies crush. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EBabelDamageType HeavyDamageType = EBabelDamageType::Crushing;

	/** Bonus damage of another type, e.g. +2 mystical on rare gear. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 FlatBonusDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EBabelDamageType FlatBonusType = EBabelDamageType::Mystical;

	/** Status the weapon's hits may inflict (Frost Sickle chills, Ember Flail burns). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FBabelStatusApplication OnHitStatus;

	/** "Card deck", "Greatsword". Used in attack log lines. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FText Verb;
};

/** One piece of gear: weapon, armor, relic or trinket. */
USTRUCT(BlueprintType)
struct FBabelItemDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EBabelGearSlot Slot = EBabelGearSlot::MainHand;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EBabelRarity Rarity = EBabelRarity::Common;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EBabelForce Force = EBabelForce::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EBabelSetId Set = EBabelSetId::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FBabelStatRequirement Requirement;

	/** Only for MainHand items. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	bool bIsWeapon = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FBabelWeaponProfile Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	EBabelArmorWeight ArmorWeight = EBabelArmorWeight::None;

	/** Defense ratings. Each point cuts that damage type with diminishing returns (50 = 33%, 100 = 50%). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 Armor = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 PoiseRating = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 Ward = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	TArray<FBabelStatBonus> StatBonuses;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText Description;
};

/** The champions from the design doc. Rivals are just a champion def plus a level, gear and augments. */
USTRUCT(BlueprintType)
struct FBabelChampionDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FText Role;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FText Culture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FBabelStats Stats;

	/** Gets +1 on even levels. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	EBabelStat PrimaryStat = EBabelStat::Strength;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	TArray<FName> StartingGear;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	TMap<EBabelWeaponFamily, EBabelProficiency> WeaponTraining;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	EBabelProficiency ArmorTraining = EBabelProficiency::Trained;

	/** Heaviest armor the champion is trained in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	EBabelArmorWeight ArmorWeightTrained = EBabelArmorWeight::Medium;

	/** Base max HP before stats and levels (on the demo's HP scale). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	float BaseHealth = 90.f;

	/** Tint for the greybox mannequin until real models exist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FLinearColor Tint = FLinearColor::White;

	/** The one skill a run starts with (slot 1). The rest are learned on the climb. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Champion")
	FName StartingSkill;
};

namespace BabelText
{
	TOWEROFBABEL_API FString StatShort(EBabelStat Stat);
	TOWEROFBABEL_API FString SlotName(EBabelGearSlot Slot);
	TOWEROFBABEL_API FString FamilyName(EBabelWeaponFamily Family);
	TOWEROFBABEL_API FString ProficiencyName(EBabelProficiency Rank);
	TOWEROFBABEL_API FString SetName(EBabelSetId Set);
	TOWEROFBABEL_API FString ForceName(EBabelForce Force);
}
