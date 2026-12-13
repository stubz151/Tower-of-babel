#pragma once

#include "CoreMinimal.h"
#include "Audio/BabelAudioTypes.h"

/**
 * A tiny offline synth for placeholder sound effects: noise bursts, pitch-swept thumps, metallic rings,
 * clicks and swells, rendered to 16-bit mono PCM. Every cue has a recipe; Seed varies it so repeated
 * cues don't sound machine-gunned. Pure functions, no audio device needed.
 */
namespace BabelSynth
{
	constexpr int32 SampleRate = 22050;

	/** Renders one variation of a cue. Returns the samples (empty if the cue has no recipe). */
	TOWEROFBABEL_API TArray<int16> Render(EBabelSoundCue Cue, int32 Seed);

	/** Length in seconds a cue's recipe renders to. */
	TOWEROFBABEL_API float Duration(EBabelSoundCue Cue);

	/** Peak absolute sample value, 0..1. For tests: nothing clips, nothing is silent. */
	TOWEROFBABEL_API float Peak(const TArray<int16>& Samples);
}
