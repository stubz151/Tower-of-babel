// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UAnimMontage;
class UBabelAnimSet;

/**
 * Real montages, code timing. The combat numbers (wind-up, chain window, i-frames) are tuned in code and in
 * Core/BabelFeel; the animation is authored in Cascadeur or from motion capture. This module makes them agree:
 *
 *  - FindEventTime reads a montage's "Babel Gameplay Event" notifies (Event.Attack.Hit, Event.Attack.ChainOpen),
 *    so the code knows where the authored impact frame sits.
 *  - FitPlayRate stretches the montage so that frame lands exactly on the tuned wind-up (within 0.6x - 1.6x, so a
 *    bad fit never looks broken; outside that, retime the animation instead).
 *  - Audit walks an anim set and lists every montage missing the notifies the game relies on. Run it from the
 *    console with "babel.AnimAudit" while the champion is in the level.
 */
namespace BabelMontageTiming
{
	constexpr float MinRate = 0.6f;
	constexpr float MaxRate = 1.6f;

	/** Play rate so an impact authored at AuthoredHitTime lands at DesiredWindup. Pure, unit tested. */
	TOWEROFBABEL_API float FitPlayRate(float AuthoredHitTime, float DesiredWindup);

	/** Seconds from the start of Section (or the montage) to the first Babel Gameplay Event with Tag, or -1. */
	TOWEROFBABEL_API float FindEventTime(const UAnimMontage* Montage, const FGameplayTag& Tag, FName Section = NAME_None);

	/** True if the montage grants Tag over some window (a Babel: Grant Tag Window notify state). */
	TOWEROFBABEL_API bool HasTagWindow(const UAnimMontage* Montage, const FGameplayTag& Tag);

	struct TOWEROFBABEL_API FAudit
	{
		int32 Montages = 0;
		int32 Problems = 0;
		TArray<FString> Lines;
	};

	/** Every montage in the set, checked for what the game needs (hit and chain events on attacks, i-frames on
	 *  dodges, parry frames on the block). */
	TOWEROFBABEL_API FAudit Audit(const UBabelAnimSet* Set);
}
