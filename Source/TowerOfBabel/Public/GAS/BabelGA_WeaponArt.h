#pragma once

#include "CoreMinimal.h"
#include "GAS/BabelGameplayAbility.h"
#include "Combat/BabelWeaponArt.h"
#include "BabelGA_WeaponArt.generated.h"

/**
 * Every special move: the weapon art (Q / Y) and the learned skills (1-4). Wind-up (optionally hyper armored),
 * release, recovery. Dashes travel with root motion and i-frames; leaps are untouchable in the air. The character
 * says which move was asked for and owns the cooldowns, so one ability class serves them all.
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

	/** Drawing a word: poll the key until it's let go (Magic/BabelSpellFeel). */
	UFUNCTION()
	void OnDrawTick();

	UFUNCTION()
	void OnRecovered();

	/** Seconds a dash takes. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float DashDuration = 0.22f;

private:
	void StartRecovery();
	/** The wind-up (and any draw) is over: put the move into the world. */
	void ReleaseMove();
	void ScheduleDrawTick();
	void ReleaseTag(FGameplayTag Tag, bool& bHeld);

	FBabelWeaponArt Art;
	int32 MoveSlot = -1;
	bool bHoldsAttacking = false;
	bool bHoldsHyperArmor = false;
	bool bHoldsInvulnerable = false;
	bool bDrawChecked = false;
};
