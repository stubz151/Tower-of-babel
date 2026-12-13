#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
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
	 * When true, attack montages decide when hits land through their Babel Gameplay Event notifies.
	 * Turn off while montages are still placeholders without notifies.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attacks")
	bool bMontagesDriveTiming = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Defense")
	TObjectPtr<UAnimMontage> Dodge;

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
