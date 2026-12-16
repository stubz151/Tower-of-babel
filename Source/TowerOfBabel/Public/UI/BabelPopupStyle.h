// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"

/**
 * How damage numbers and kill callouts move. A number should feel like it was knocked off the target: it pops in
 * oversized, snaps back, flies up and out along an arc that slows at the top, and fades. Bigger hits are bigger
 * numbers; crits are gold, larger and shiver for a moment; killing blows are red; damage you take falls the other
 * way, so the two never read the same. Each popup gets its own sideways throw from a seed, so a flurry of hits fans
 * out instead of stacking on one spot.
 *
 * Pure (age in seconds -> scale, offset, alpha), unit tested; the HUD draws with it.
 */
enum class EBabelPopupStyle : uint8
{
	Text,    // a word: ROOTED, DEFLECTED, +12 gold
	Damage,  // your hit
	Crit,    // your crit
	Kill,    // your killing blow
	Taken    // damage you took
};

namespace BabelPopups
{
	/** Seconds on screen. */
	TOWEROFBABEL_API float Lifetime(EBabelPopupStyle Style);

	/** Font scale: by damage (a 10 is normal, a 40 is half again), with the pop-in overshoot. */
	TOWEROFBABEL_API float Scale(EBabelPopupStyle Style, float Magnitude, float Age);

	/** Screen offset in pixels from the projected point (y down). */
	TOWEROFBABEL_API FVector2D Offset(EBabelPopupStyle Style, int32 Seed, float Age);

	/** Opacity: full, then a fade over the last third. */
	TOWEROFBABEL_API float Alpha(EBabelPopupStyle Style, float Age);

	/** Crit shiver in pixels, gone after 0.25 s. */
	TOWEROFBABEL_API FVector2D Shiver(EBabelPopupStyle Style, int32 Seed, float Age);

	// --- Multikill callouts ---

	/** Kills this close together (game seconds) chain into one callout. */
	constexpr float MultikillWindow = 1.1f;

	/** "DOUBLE", "TRIPLE", "FOURFOLD", "KILN-BREAKER" for 2, 3, 4 and 5+; empty below 2. */
	TOWEROFBABEL_API FString MultikillName(int32 Count);

	/** Gold bonus a multikill pays (the callout says it): 0 for a single kill. */
	TOWEROFBABEL_API int32 MultikillGold(int32 Count);
}
