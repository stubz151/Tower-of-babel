#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BabelAttributeSet.generated.h"

#define BABEL_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/** Vitals and per-type defense ratings. Stats (STR/DEX/INT/LUCK) live on the build component. */
UCLASS()
class TOWEROFBABEL_API UBabelAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UBabelAttributeSet();

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayAttributeData Health;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayAttributeData MaxHealth;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayAttributeData Stamina;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, Stamina)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayAttributeData MaxStamina;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, MaxStamina)

	/** Stagger resistance. Hits remove poise; at 0 you stagger and it refills. */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayAttributeData Poise;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, Poise)

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayAttributeData MaxPoise;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, MaxPoise)

	/** Defense ratings. Each cuts its damage type by R / (R + 100): 50 = 33%, 100 = 50%. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	FGameplayAttributeData Armor;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, Armor)

	/** Defends against crushing damage. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	FGameplayAttributeData PoiseDefense;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, PoiseDefense)

	/** Defends against mystical damage. Mystical ignores Armor. */
	UPROPERTY(BlueprintReadOnly, Category = "Defense")
	FGameplayAttributeData Ward;
	BABEL_ATTRIBUTE_ACCESSORS(UBabelAttributeSet, Ward)

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;
};
