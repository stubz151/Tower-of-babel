#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/BabelWeaponArt.h"
#include "BabelAnimSet.generated.h"

class UAnimMontage;

/**
 * Every montage one weapon family needs, in one asset, so swapping weapons swaps the whole moveset:
 * a greatsword swings two-handed and heavy, daggers flick, a spear thrusts. Characters pick the set
 * that matches their equipped weapon's family (falling back to a default set).
 *
 * Make one per family: right-click > Miscellaneous > Data Asset > BabelAnimSet.
 */
UCLASS(BlueprintType)
class TOWEROFBABEL_API UBabelAnimSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** One montage per light chain step. Missing steps fall back to the timer-driven swing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	TArray<TObjectPtr<UAnimMontage>> LightCombo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	TObjectPtr<UAnimMontage> HeavyAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	TObjectPtr<UAnimMontage> WeaponArt;

	/**
	 * Learned skills, by kind: one slam serves Ground Slam and Frost Nova, one throw serves every volley, one
	 * leap, one blink, one cry. Fill these first; they cover all sixteen skills.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills")
	TMap<EBabelArtKind, TObjectPtr<UAnimMontage>> SkillByKind;

	/** A dedicated montage for one skill (by skill id, e.g. "LeapStrike"). Wins over SkillByKind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills")
	TMap<FName, TObjectPtr<UAnimMontage>> SkillOverrides;

	/**
	 * Casts by body language: one overhead chop, one throw, one channel... These cover every ability in the
	 * game (skills, ultimates, borrowed moves, weapon arts) once each style has a clip. Checked after
	 * SkillOverrides and before SkillByKind.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skills")
	TMap<EBabelCastStyle, TObjectPtr<UAnimMontage>> CastByStyle;

	/** The montage a skill should play with this set, or null to stay procedural. */
	UAnimMontage* PickSkillMontage(FName SkillId, EBabelArtKind Kind, EBabelCastStyle Style = EBabelCastStyle::Auto) const;

	/**
	 * When true, attack montages decide when hits land through their Babel Gameplay Event notifies.
	 * Turn off while montages are still placeholders without notifies.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	bool bMontagesDriveTiming = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> Dodge;

	/** Locked-on directional dodges. Any missing one falls back to Dodge. Forward is also the free roll. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> DodgeForward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> DodgeBack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> DodgeLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> DodgeRight;

	/** Locomotion transitions, played as slot montages on the lower body by the anim instance's owner. Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimMontage> PivotLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimMontage> PivotRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> Block;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> BlockImpact;

	/** Directional hit reacts. Any missing direction uses Front. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit React")
	TObjectPtr<UAnimMontage> HitReactFront;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit React")
	TObjectPtr<UAnimMontage> HitReactBack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit React")
	TObjectPtr<UAnimMontage> HitReactLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit React")
	TObjectPtr<UAnimMontage> HitReactRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit React")
	TObjectPtr<UAnimMontage> Stagger;

	/**
	 * Pick the hit react for a hit arriving from AngleDegrees relative to facing
	 * (0 = from the front, 90 = from the right, +-180 = from behind).
	 */
	UAnimMontage* PickHitReact(float AngleDegrees) const;
};
