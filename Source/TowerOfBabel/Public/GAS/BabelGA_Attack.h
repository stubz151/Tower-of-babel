#pragma once

#include "CoreMinimal.h"
#include "GAS/BabelGameplayAbility.h"
#include "BabelGA_Attack.generated.h"

/**
 * A committed melee swing: spend stamina, face the target, wind up (telegraph), hit, recover.
 * State.Attacking is held from the start until the chain window opens near the end of recovery,
 * so a buffered dodge or next attack can come out a little early, but never mid-swing.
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

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	bool bHeavy = false;

	UFUNCTION()
	void OnHitFrame();

	UFUNCTION()
	void OnChainWindowOpen();

	UFUNCTION()
	void OnRecovered();

private:
	void ReleaseAttackingTag();
	bool bHoldsAttackingTag = false;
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
