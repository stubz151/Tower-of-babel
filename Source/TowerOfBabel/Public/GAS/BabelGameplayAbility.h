#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "BabelGameplayAbility.generated.h"

class ABabelCharacter;

/** Base for champion abilities: one instance per actor, blocked while dead or staggered. */
UCLASS(Abstract)
class TOWEROFBABEL_API UBabelGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UBabelGameplayAbility();

protected:
	ABabelCharacter* GetBabelCharacter() const;

	/** Minimum stamina needed to start. Stamina may then go negative (Elden Ring style). */
	UPROPERTY(EditDefaultsOnly, Category = "Babel")
	float MinStaminaToActivate = 1.f;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
};
