#pragma once

#include "CoreMinimal.h"
#include "BabelStatusEffects.generated.h"

/**
 * Lingering effects from hits. Each one changes how a fight plays, not just a number:
 *   Burn   - damage over time; keeps ticking while you dodge, so it rewards finishing fast
 *   Chill  - slows movement and makes wind-ups longer (easier to read, easier to interrupt)
 *   Sunder - strips defense in steps; crushing builds open targets for everyone else
 *   Bleed  - builds stacks; the fifth stack bursts for a chunk of damage and clears
 */
UENUM(BlueprintType)
enum class EBabelStatus : uint8
{
	None,
	Burn,
	Chill,
	Sunder,
	Bleed,
	Count UMETA(Hidden)
};

/** "Apply 2 stacks of Bleed 35% of the time." Carried by attacks, weapons and augments. */
USTRUCT(BlueprintType)
struct FBabelStatusApplication
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status")
	EBabelStatus Status = EBabelStatus::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Status", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Stacks = 1;

	bool IsSet() const { return Status != EBabelStatus::None && Chance > 0.f; }

	static FBabelStatusApplication Make(EBabelStatus InStatus, float InChance, int32 InStacks = 1)
	{
		FBabelStatusApplication A;
		A.Status = InStatus;
		A.Chance = InChance;
		A.Stacks = InStacks;
		return A;
	}
};

/** What one Tick of a status set produced: damage to deal now. */
struct FBabelStatusTickResult
{
	int32 BurnDamage = 0;
};

/**
 * The statuses on one character. Plain C++ with no world, so the rules are unit tested.
 * All tuning lives in the static Rules() table.
 */
class TOWEROFBABEL_API FBabelStatusSet
{
public:
	struct FRule
	{
		int32 MaxStacks = 1;
		float Duration = 3.f;
	};

	static const FRule& Rule(EBabelStatus Status);

	/** Seconds between burn ticks and damage per stack per tick. */
	static constexpr float BurnTickInterval = 0.5f;
	static constexpr int32 BurnDamagePerStack = 1;

	/** Chill: movement multiplier and wind-up multiplier. */
	static constexpr float ChillMoveScale = 0.65f;
	static constexpr float ChillWindupScale = 1.25f;

	/** Sunder: defense rating removed per stack (all three types). */
	static constexpr float SunderPerStack = 15.f;

	/** Bleed bursts at this many stacks. */
	static constexpr int32 BleedBurstStacks = 5;

	/**
	 * Add stacks and refresh the duration. Returns true if this application made Bleed burst
	 * (the caller deals the burst damage; stacks are cleared).
	 */
	bool Apply(EBabelStatus Status, int32 Stacks = 1);

	/** Advance timers. Burn damage due this frame is returned. Expired statuses are cleared. */
	FBabelStatusTickResult Tick(float DeltaSeconds);

	void Clear(EBabelStatus Status);
	void ClearAll();

	bool Has(EBabelStatus Status) const { return GetStacks(Status) > 0; }
	int32 GetStacks(EBabelStatus Status) const;
	float GetTimeLeft(EBabelStatus Status) const;
	int32 NumActive() const;

	float MoveSpeedScale() const { return Has(EBabelStatus::Chill) ? ChillMoveScale : 1.f; }
	float WindupScale() const { return Has(EBabelStatus::Chill) ? ChillWindupScale : 1.f; }
	float DefensePenalty() const { return GetStacks(EBabelStatus::Sunder) * SunderPerStack; }

	/** e.g. "BURN x2  CHILL" for the HUD. */
	FString Describe() const;

	static FString Name(EBabelStatus Status);

private:
	static constexpr int32 Num = static_cast<int32>(EBabelStatus::Count);
	int32 Stacks[Num] = {};
	float TimeLeft[Num] = {};
	float BurnTickTimer = 0.f;
};
