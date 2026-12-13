#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "BabelAnimInstance.generated.h"

class ABabelCharacter;

/**
 * C++ parent for champion Animation Blueprints. Computes everything the AnimGraph needs once per frame
 * on the game thread, so the graph stays a thin state machine (Idle/Move, Strafe when locked on,
 * Block layer, Dead). Works alongside Motion Matching: feed these into the chooser as extra context.
 */
UCLASS()
class TOWEROFBABEL_API UBabelAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	/** Ground speed, cm/s. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float Speed = 0.f;

	/** Ground speed divided by max walk speed, 0..1. Use for blend spaces. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float SpeedNormalized = 0.f;

	/** Movement direction relative to facing, -180..180 degrees. For strafing blend spaces. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float Direction = 0.f;

	/** Turn rate in degrees per second, smoothed. Drive an additive lean with it. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float YawRate = 0.f;

	/** -1..1 lean into turns. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float Lean = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bIsMoving = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bIsAccelerating = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bIsInAir = false;

	/** Strafe locomotion instead of turn-to-move. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsLockedOn = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsAttacking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsDodging = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsBlocking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsStaggered = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsDead = false;

	/** 0..1, low stamina: blend in a tired idle / heavier breathing. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	float Fatigue = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<ABabelCharacter> Champion;

private:
	float LastYaw = 0.f;
};
