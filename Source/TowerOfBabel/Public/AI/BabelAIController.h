#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BabelAIController.generated.h"

class ABabelCharacter;

UENUM(BlueprintType)
enum class EBabelAIState : uint8
{
	Approach,   // close the distance
	Circle,     // hold spacing and strafe while waiting for an opening
	Attack,     // stepping in, then swinging a combo
	Guard,      // holding block against an incoming swing
	Recover     // low stamina: back off until it refills
};

/**
 * Duelist AI in plain C++ (no Behavior Tree or NavMesh needed for a flat arena).
 *
 * Plays by the same rules as the player:
 *  - Reads your wind-ups and answers with a dodge, a block, or (rarely, timed) a parry.
 *  - Punishes your recovery frames and ripostes when you are staggered.
 *  - Strings light combos, mixes in heavies, and backs off to recover stamina.
 * Tunables are per-controller so later rivals can feel different. Move to StateTree once the loop is right.
 */
UCLASS()
class TOWEROFBABEL_API ABabelAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABabelAIController();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Babel|AI")
	EBabelAIState GetState() const { return State; }

	/** 0 = floor 1 rival, 1 = summit. Sharpens reactions, defense and aggression. */
	UFUNCTION(BlueprintCallable, Category = "Babel|AI")
	void SetDifficulty(float Difficulty);

	/** Stand still and face the target for a while (a rival's entrance). Game seconds. */
	void HoldFor(float Seconds);

protected:
	/** No decisions before this game time (HoldFor). */
	float HoldUntil = -1.f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float CircleDistance = 320.f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float MinThinkDelay = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float MaxThinkDelay = 1.3f;

	/** Reaction time before answering a wind-up, seconds. Lower is harder. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float ReactionTime = 0.18f;

	/** Chance to dodge a visible swing. DEX modifier adds 5% per point. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float DodgeChance = 0.25f;

	/** Chance to block a visible swing (checked after dodge). */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockChance = 0.3f;

	/** Chance that a block is timed as a parry instead. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float ParryChance = 0.12f;

	/** Chance to step in and punish an opponent's recovery. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float PunishChance = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float HeavyAttackChance = 0.25f;

	/** Chance per decision to open with the weapon art when it's ready and in reach. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float WeaponArtChance = 0.35f;

	/** Chance per decision to use a learned skill that's ready and in reach. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float SkillChance = 0.3f;

	/** Per second, while approaching from mid range with two dashes: dash in and strike out of it. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float DashInChance = 0.9f;

	/** Chance to continue a light combo after each hit. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float ComboContinueChance = 0.55f;

	/** Below this fraction of max stamina it backs off. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float LowStaminaFraction = 0.3f;

private:
	ABabelCharacter* GetSelf() const;
	ABabelCharacter* GetTarget();
	void ScheduleNextThink(float Scale = 1.f);
	/** Use the weapon art if it's ready and the foe is in its reach. */
	bool TryArt(ABabelCharacter* Self, float Dist);
	/**
	 * Use a ready skill that fits the moment: buffs before engaging, damage skills when the foe is in reach,
	 * gap closers (leaps, blinks) when the foe is far. Random among the ones that fit.
	 */
	bool TrySkill(ABabelCharacter* Self, float Dist, bool bFoeStaggered);
	void ReactToThreat(ABabelCharacter* Self, ABabelCharacter* Foe, float Now);
	void StartAttack(bool bHeavy, float Now, int32 ComboLength);
	bool TrySwing(ABabelCharacter* Self);

	TWeakObjectPtr<ABabelCharacter> Target;
	EBabelAIState State = EBabelAIState::Approach;
	float NextThinkTime = 0.f;
	float CircleSign = 1.f;

	// Threat reaction
	int32 LastSeenAttackSerial = 0;
	float ThreatSeenTime = -1.f;
	bool bThreatPending = false;
	bool bPlannedParry = false;
	float GuardReleaseTime = 0.f;

	// Attack plan
	bool bPendingHeavy = false;
	int32 SwingsLeft = 0;
	float PendingAttackGiveUpTime = 0.f;
	bool bSwingStarted = false;
	/** Dashed in: strike as soon as the dash allows (until this time). */
	float DashStrikeUntil = -1.f;
};
