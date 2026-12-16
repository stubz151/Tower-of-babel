// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "Stats/Stats.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

/**
 * Hitting 60 fps. Three parts:
 *
 * 1. Stats. "stat Babel" in the console shows what the game's own code costs per frame (characters, enemy brains,
 *    telegraphs, the director, the HUD). Every one is also a named scope in Unreal Insights
 *    (-trace=cpu,frame,gpu on the command line).
 * 2. Presets. "babel.Perf.Preset Demo60" sets the scalability groups and the Lumen, shadow and TSR settings that
 *    hold 60 on a mid-range GPU at 1440p in this arena; Low, Medium, High and Epic step around it. The game applies
 *    Demo60 on start unless babel.Perf.AutoPreset is 0.
 * 3. A budget. "babel.Perf.Report" prints the live counts that cost the most (enemies, telegraphs, projectiles,
 *    lights) and the frame, game and GPU times, so a slow moment can be read without a profiler.
 */
DECLARE_STATS_GROUP(TEXT("Babel"), STATGROUP_Babel, STATCAT_Advanced);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Character Tick"), STAT_BabelCharacterTick, STATGROUP_Babel, TOWEROFBABEL_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Enemy Brain"), STAT_BabelEnemyBrain, STATGROUP_Babel, TOWEROFBABEL_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Telegraph Tick"), STAT_BabelTelegraphTick, STATGROUP_Babel, TOWEROFBABEL_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Director"), STAT_BabelDirector, STATGROUP_Babel, TOWEROFBABEL_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("HUD"), STAT_BabelHUD, STATGROUP_Babel, TOWEROFBABEL_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Impact Feedback"), STAT_BabelImpact, STATGROUP_Babel, TOWEROFBABEL_API);

class UWorld;

namespace BabelPerf
{
	/** The console commands a preset runs, in order. Empty for an unknown name. */
	TOWEROFBABEL_API TArray<FString> PresetCommands(const FString& Name);

	/** Run a preset's commands. */
	TOWEROFBABEL_API bool ApplyPreset(UWorld* World, const FString& Name);

	/** Applies Demo60 once per launch, unless babel.Perf.AutoPreset is 0. */
	TOWEROFBABEL_API void ApplyStartupPreset(UWorld* World);

	/** The lines babel.Perf.Report prints. */
	TOWEROFBABEL_API TArray<FString> Report(const UWorld* World);
}
