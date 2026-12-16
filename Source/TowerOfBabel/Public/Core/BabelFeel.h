// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"

/**
 * Feel tuning, live. Every number that decides how the fight feels in the hand is a console variable here, so it
 * can be tuned while playing (open the console with ~):
 *
 *   babel.Feel.HitStop 1.2        hit-stop length, x
 *   babel.Feel.InputBuffer 0.3    seconds a press waits for the current move to finish (-1: the character's own)
 *   babel.Feel.Shake 1            camera trauma, x
 *   babel.Feel.CameraLag 8        spring-arm lag speed (0: the character's own)
 *   babel.Feel.CameraDistance 0   spring-arm length in cm (0: the character's own)
 *   babel.Feel.CameraPitch 0      camera pitch in degrees, e.g. -50 (0: the character's own)
 *   babel.Feel.CancelWindow 1     chain and cancel windows, x
 *   babel.Feel.EnemyWindup 1      enemy telegraph length, x (never below the 0.45 s fairness floor)
 *   babel.Feel.FitMontages 1      stretch attack montages so their hit frame lands on the tuned wind-up
 *
 *   babel.Feel.Preset Snappy|Weighty|Default   set them all at once
 *   babel.Feel.Dump                             print every value (paste it back into DefaultEngine.ini)
 *   babel.SlowMo 0.25                           global slow motion for frame-by-frame reading (1 or 0 resets)
 *   babel.ShowFeel                              on-screen overlay: values, frame time, hit-stops this second
 *
 * Gameplay code reads the values through the functions below, so nothing else needs to know these are cvars.
 */
namespace BabelFeel
{
	TOWEROFBABEL_API float HitStopScale();
	/** The buffer to use, given the character's own default. */
	TOWEROFBABEL_API float InputBuffer(float CharacterDefault);
	TOWEROFBABEL_API float ShakeScale();
	/** The lag speed, arm length and pitch to use, given the character's own. */
	TOWEROFBABEL_API float CameraLag(float CharacterDefault);
	TOWEROFBABEL_API float CameraDistance(float CharacterDefault);
	TOWEROFBABEL_API float CameraPitch(float CharacterDefault);
	TOWEROFBABEL_API float CancelWindowScale();
	TOWEROFBABEL_API float EnemyWindupScale();
	TOWEROFBABEL_API bool FitMontages();
	TOWEROFBABEL_API bool ShowOverlay();

	/** Apply a named preset. Returns false for an unknown name. */
	TOWEROFBABEL_API bool ApplyPreset(const FString& Name);

	/** One line per value, for the overlay and babel.Feel.Dump. */
	TOWEROFBABEL_API TArray<FString> Describe();

	/** The overlay's live counters: hit-stops started (reset each second by the HUD). */
	TOWEROFBABEL_API void NoteHitStop(float RealNow);
	TOWEROFBABEL_API int32 HitStopsThisSecond(float RealNow);
}
