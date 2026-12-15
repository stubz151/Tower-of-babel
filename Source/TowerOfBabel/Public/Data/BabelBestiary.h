#pragma once

#include "CoreMinimal.h"
#include "Data/BabelEnemyTypes.h"

/**
 * The monster manual: every denizen, guardian and the Architect, with the numbers and the way to beat them.
 * Everything here is derived from the enemy catalog and the trait table (nothing is written twice), so the manual
 * can't drift from the game. Weaknesses come from the three defenses (physical against Armor, crushing against
 * Poise defense, mystical against Ward) and from the trait; attack lines say how to answer each move.
 */
struct FBabelBestiaryAttack
{
	FString Name;
	FString Kind;      // "leap", "charge", ...
	FString Damage;    // "8 + 1d6 crushing"
	float Telegraph = 0.f;
	bool bUnblockable = false;
	FString Answer;    // how to answer it
	FString Status;    // "burns", "chills" (empty if none)
	FString FlowsInto; // "flows into Shockwave (always)" for a string's first part (empty if none)
	FString Punishes;  // "punishes turtling" when the move answers a habit (empty if none)
};

struct FBabelBestiaryEntry
{
	FName Id;
	FString Name;
	FString Lore;
	FString Tier;      // "Denizen", "Elite", "Guardian", "Boss"
	EBabelForce Force = EBabelForce::Neutral;
	float Health = 0.f;
	float Poise = 0.f;
	/** Share of each damage type the body shrugs off, 0..1. */
	float PhysicalResist = 0.f;
	float CrushingResist = 0.f;
	float MysticalResist = 0.f;
	float Speed = 0.f;
	float PreferredRange = 0.f;
	FString TraitName;
	FString TraitDescription;
	FString TraitHint;
	TArray<FString> Weaknesses;
	TArray<FString> Resistances;
	TArray<FBabelBestiaryAttack> Attacks;
	/** Which spoken reaction works best on it. */
	FString SpellTip;
};

namespace BabelBestiary
{
	/** Every entry in manual order: denizens, then guardians, then the Architect. */
	TOWEROFBABEL_API TArray<FName> AllIds();
	TOWEROFBABEL_API bool Make(FName Id, FBabelBestiaryEntry& Out);
	/** Rating to share resisted, the same R/(R+100) curve the dice use. */
	TOWEROFBABEL_API float Resist(float Rating);
	TOWEROFBABEL_API FString MoveName(EBabelEnemyMove Move);
	/** How to answer a move: the readable rule the telegraph teaches. */
	TOWEROFBABEL_API FString AnswerFor(EBabelEnemyMove Move, bool bUnblockable);
}
