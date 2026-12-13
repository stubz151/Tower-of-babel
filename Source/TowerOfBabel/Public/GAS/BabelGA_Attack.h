#pragma once

#include "CoreMinimal.h"
#include "GAS/BabelGameplayAbility.h"
#include "Combat/BabelCombatTypes.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "BabelGA_Attack.generated.h"

/**
 * A committed melee swing: spend stamina, face the target, wind up (telegraph), hit, recover.
 *
 * Timing comes from one of two sources:
 *  - Timers from FBabelAttack (Windup, Recovery, ChainWindow). Works with no animation at all.
 *  - The montage, when the attack has one and bMontageDrivesTiming is set: the hit lands on the
 *    "Event.Attack.Hit" notify and the chain window opens on "Event.Attack.ChainOpen".
 *    If the montage has no hit notify, a timer fallback still lands the hit so nothing breaks.
 *
 * State.Attacking is held until the chain window opens, so a buffered dodge or the next combo hit
 * comes out a little early, but never mid-swing.
 */
UCLASS(Abstract)
class TOWEROFBABEL_API UBabelGA_Attack : public UBabelGameplayAbility
{
	GENERATED_BODY()

public:
	UBabelGA_Attack();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	bool bHeavy = false;

	UFUNCTION()
	void OnHitFrame();

	UFUNCTION()
	void OnHitEvent(FGameplayEventData Payload);

	UFUNCTION()
	void OnChainEvent(FGameplayEventData Payload);

	UFUNCTION()
	void OnChainWindowOpen();

	UFUNCTION()
	void OnRecovered();

	UFUNCTION()
	void OnMontageEnded();

private:
	void StartTimerDrivenSwing(float Windup);
	void StartMontageDrivenSwing(float PlayRate);
	void ReleaseAttackingTag();
	void ReleaseHyperArmor();

	FBabelAttack CurrentAttack;
	bool bHoldsAttackingTag = false;
	bool bHoldsHyperArmor = false;
	bool bHitDone = false;
	bool bChainOpened = false;
	bool bMontageDriven = false;
};

UCLASS()
class TOWEROFBABEL_API UBabelGA_LightAttack : public UBabelGA_Attack
{
	GENERATED_BODY()
public:
	UBabelGA_LightAttack() { bHeavy = false; }
};

UCLASS()
class TOWEROFBABEL_API UBabelGA_HeavyAttack : public UBabelGA_Attack
{
	GENERATED_BODY()
public:
	UBabelGA_HeavyAttack() { bHeavy = true; }
};
