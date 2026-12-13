#include "GAS/BabelAttributeSet.h"

UBabelAttributeSet::UBabelAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitStamina(100.f);
	InitMaxStamina(100.f);
	InitPoise(50.f);
	InitMaxPoise(50.f);
	InitPhysicalResist(0.f);
	InitCrushingResist(0.f);
	InitMysticalResist(0.f);
}

void UBabelAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBabelAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBabelAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		// Stamina may dip below zero like Elden Ring: you can start a swing with a little left,
		// then you wait longer for it to come back.
		NewValue = FMath::Clamp(NewValue, -30.f, GetMaxStamina());
	}
	else if (Attribute == GetPoiseAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxPoise());
	}
	else if (Attribute == GetPhysicalResistAttribute() || Attribute == GetCrushingResistAttribute() || Attribute == GetMysticalResistAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 0.75f);
	}
}
