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
	Attack,     // stepping in to swing, then committed to it
	Recover     // low stamina: back off until it refills
};

/**
 * Duelist AI in plain C++ (no Behavior Tree or NavMesh needed for a flat arena).
 * Reads the player's attacks and sometimes dodges them, manages its own stamina,
 * and attacks with readable wind-ups. Move to a StateTree once the loop feels right.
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

protected:
	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float CircleDistance = 320.f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float MinThinkDelay = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI")
	float MaxThinkDelay = 1.3f;

	/** Base chance to dodge a player attack it can see coming. DEX adds to it. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float BaseDodgeChance = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float HeavyAttackChance = 0.3f;

	/** Below this fraction of max stamina it backs off. */
	UPROPERTY(EditAnywhere, Category = "Babel|AI", meta = (ClampMin = "0", ClampMax = "1"))
	float LowStaminaFraction = 0.3f;

private:
	ABabelCharacter* GetSelf() const;
	ABabelCharacter* GetTarget();
	void FaceTarget(ABabelCharacter* Self, ABabelCharacter* Target, float DeltaSeconds);
	void ConsiderDodge(ABabelCharacter* Self, ABabelCharacter* Target);
	void ScheduleNextThink();

	TWeakObjectPtr<ABabelCharacter> Target;
	EBabelAIState State = EBabelAIState::Approach;
	float NextThinkTime = 0.f;
	float CircleSign = 1.f;
	int32 LastSeenAttackSerial = 0;
	float PendingAttackGiveUpTime = 0.f;
	bool bPendingHeavy = false;
	bool bSwingStarted = false;
};
