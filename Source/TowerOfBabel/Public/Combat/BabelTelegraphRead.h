#pragma once

#include "CoreMinimal.h"

enum class EBabelTelegraphStyle : uint8;

/**
 * How a telegraph reads. The rules behind every ground warning, kept pure so they're tested:
 *
 *  - Two danger colours you can't confuse in a room full of fire: blood red (block, parry or dodge) and
 *    bright amber (unblockable: dodge or leave). Amber outlines also pulse, so the difference holds for
 *    colour-blind players and in the glow of a burning floor.
 *  - A lock moment. While the enemy is still tracking you the outline is dim; the instant it commits, the
 *    outline snaps bright. That flash is the moment a dodge starts to work. Every attack leaves at least
 *    MinCommitWindow between the lock and the landing, even quick follow-ups.
 *  - Nothing hits you from where you can't see. A danger shape you're in, or one forming near you off screen,
 *    gets an arrow on the screen edge and a mark over your head.
 */
namespace BabelTelegraphRead
{
	/** Seconds between the lock and the landing, at least. Below this, a dodge after the lock is a guess. */
	constexpr float MinCommitWindow = 0.3f;
	/** The last share of the fill that whitens: "now". */
	constexpr float NowShare = 0.15f;
	/** Off-screen telegraphs closer than this to the player get an edge arrow. */
	constexpr float WarnRange = 1700.f;
	/** Screen-edge inset for arrows, pixels. */
	constexpr float EdgeMargin = 46.f;

	TOWEROFBABEL_API FLinearColor StyleColor(EBabelTelegraphStyle Style);

	/** Hue distance between two colours in degrees (0..180). Tests hold danger and unblockable apart. */
	TOWEROFBABEL_API float HueGap(const FLinearColor& A, const FLinearColor& B);

	/**
	 * The fraction of the wind-up an attack may keep tracking you for: its own TrackFraction, cut short so the
	 * commit always comes at least MinCommitWindow before the hit.
	 */
	TOWEROFBABEL_API float EffectiveTrackFraction(float TrackFraction, float TelegraphSeconds);

	/** Outline brightness 0..1: dim while tracking, full once locked; unblockable outlines pulse (Time in seconds). */
	TOWEROFBABEL_API float OutlineBrightness(EBabelTelegraphStyle Style, bool bLocked, float Time);

	/** Fill colour at this progress (0..1): the style colour, whitening over the last NowShare. */
	TOWEROFBABEL_API FLinearColor FillColor(const FLinearColor& Base, float Alpha);

	/** Does this style hurt (and so deserve a warning)? */
	TOWEROFBABEL_API bool IsHarmful(EBabelTelegraphStyle Style);

	/**
	 * Where on the screen edge to point at an off-screen point. False if the point is on screen (no arrow).
	 * Screen is the projected position; Size the viewport. OutAngle is in degrees, 0 = pointing right.
	 */
	TOWEROFBABEL_API bool EdgeArrow(const FVector2D& Screen, const FVector2D& Size, float Margin, FVector2D& OutPos, float& OutAngle);
}
