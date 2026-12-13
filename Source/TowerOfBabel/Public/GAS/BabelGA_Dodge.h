#pragma once

#include "CoreMinimal.h"
#include "GAS/BabelGameplayAbility.h"
#include "BabelGA_Dodge.generated.h"

/** Directional dodge with i-frames at the start and a short recovery at the end. */
UCLASS()
class TOWEROFBABEL_API UBabelGA_Dodge : public UBabelGameplayAbility
{
	GENERATED_BODY()

public:
	UBabelGA_Dodge();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float StaminaCost = 22.f;

	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float Distance = 420.f;

	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float Duration = 0.4f;

	/** Seconds of invulnerability from the start of the dodge. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float InvulnerableTime = 0.28f;

	/** Seconds after the movement before you can act. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float Recovery = 0.12f;

	UFUNCTION()
	void OnInvulnerabilityEnd();

	UFUNCTION()
	void OnMoveFinished();

	UFUNCTION()
	void OnRecovered();

private:
	void ReleaseInvulnerable();
	bool bHoldsInvulnerable = false;
	bool bHoldsDodging = false;
};
