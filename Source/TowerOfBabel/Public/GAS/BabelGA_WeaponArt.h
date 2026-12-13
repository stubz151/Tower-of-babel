#pragma once

#include "CoreMinimal.h"
#include "GAS/BabelGameplayAbility.h"
#include "Combat/BabelWeaponArt.h"
#include "BabelGA_WeaponArt.generated.h"

/**
 * The weapon's special move: wind-up (optionally hyper armored), release, recovery. Dashes travel with
 * root motion and i-frames. Gated by the character's art cooldown and stamina.
 */
UCLASS()
class TOWEROFBABEL_API UBabelGA_WeaponArt : public UBabelGameplayAbility
{
	GENERATED_BODY()

public:
	UBabelGA_WeaponArt();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	UFUNCTION()
	void OnWindupDone();

	UFUNCTION()
	void OnTravelDone();

	UFUNCTION()
	void OnRecovered();

	/** Seconds a dash takes. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float DashDuration = 0.22f;

private:
	void StartRecovery();
	void ReleaseTag(FGameplayTag Tag, bool& bHeld);

	FBabelWeaponArt Art;
	bool bHoldsAttacking = false;
	bool bHoldsHyperArmor = false;
	bool bHoldsInvulnerable = false;
};
