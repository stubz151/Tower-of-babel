#pragma once

#include "CoreMinimal.h"

/**
 * Champion voice lines. Each champion talks in their own voice at the moments that matter: a new floor, a kill,
 * nearly dying, meeting a rival, the Architect. Shown as a subtitle under the combat log until audio exists.
 * Barks are rationed by FBabelBarkGate so they stay special: one at a time, cooldowns per moment, and the
 * small stuff (kills) only now and then.
 */
enum class EBabelBark : uint8
{
	FloorStart,
	Kill,
	EliteKill,
	LowHealth,
	PerfectDodge,
	BigCrit,
	RivalMeet,
	RivalBeaten,
	BossMeet,
	BossPhase,
	Victory,
	Death,
	Count
};

/** Decides whether a bark may play now. Pure, so it can be tested. */
struct TOWEROFBABEL_API FBabelBarkGate
{
	/** No bark within this long of the last one, unless it's important. */
	float GlobalGap = 5.f;

	/** Important moments (rivals, the boss, death, victory) always speak, interrupting anything. */
	static bool IsImportant(EBabelBark Bark);
	/** Seconds before the same moment can speak again. */
	static float CooldownFor(EBabelBark Bark);
	/** Chance the moment speaks at all when allowed (kills are common, so they rarely speak). */
	static float ChanceFor(EBabelBark Bark);

	bool CanSpeak(EBabelBark Bark, float Now) const;
	void NoteSpoken(EBabelBark Bark, float Now);

	float LastAny = -1000.f;
	float LastByBark[static_cast<int32>(EBabelBark::Count)] = {};
	bool bAnySpoken[static_cast<int32>(EBabelBark::Count)] = {};
};

namespace BabelBarks
{
	/** Every line a champion has for a moment. Empty if they have none. */
	TOWEROFBABEL_API const TArray<FString>& Lines(FName Champion, EBabelBark Bark);

	/** A line, never the same one twice in a row for this moment (LastIndex tracks it). Empty if none. */
	TOWEROFBABEL_API FString Pick(FName Champion, EBabelBark Bark, FRandomStream& Rng, int32& InOutLastIndex);
}
