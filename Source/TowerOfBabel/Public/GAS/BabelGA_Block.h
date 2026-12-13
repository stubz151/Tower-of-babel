#pragma once

#include "CoreMinimal.h"
#include "GAS/BabelGameplayAbility.h"
#include "BabelGA_Block.generated.h"

/**
 * Hold to guard. The first ParryWindow seconds are a parry: a frontal hit is deflected and the attacker
 * staggers, open to a riposte. After that, frontal hits deal chip damage and drain stamina; run out and
 * the guard breaks. Stamina does not regenerate while the guard is up. Ends when the input is released
 * (ABabelCharacter::StopBlocking) or on guard break.
 */
UCLASS()
class TOWEROFBABEL_API UBabelGA_Block : public UBabelGameplayAbility
{
	GENERATED_BODY()

public:
	UBabelGA_Block();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float ParryWindow = 0.18f;

	/** Raising the guard costs a little, so parry-spamming is not free. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float RaiseCost = 6.f;

	/** Walk speed multiplier while guarding. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float GuardMoveSpeedScale = 0.45f;

	UFUNCTION()
	void OnParryWindowClosed();

private:
	void RemoveTagIfHeld(const struct FGameplayTag& Tag, bool& bHeld);
	bool bHoldsBlocking = false;
	bool bHoldsParrying = false;
	float SavedWalkSpeed = 0.f;
};
