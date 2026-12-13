#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayTagContainer.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelCharacter.generated.h"

class UAbilitySystemComponent;
class UBabelAttributeSet;
class UGameplayAbility;
class UAnimMontage;
class UAnimInstance;
class USkeletalMesh;

/**
 * Base champion: owns the Ability System Component, stats, attacks and the hit/damage pipeline.
 * The player (ABabelPlayerCharacter) and the AI rival (ABabelRivalCharacter) both derive from this,
 * so they fight by exactly the same rules.
 */
UCLASS(Abstract)
class TOWEROFBABEL_API ABabelCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABabelCharacter();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- Actions (used by player input and AI alike) ----
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryLightAttack();

	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryHeavyAttack();

	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryDodge(FVector WorldDirection);

	/** False while committed to an attack, dodging, staggered or dead. */
	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool CanMove() const;

	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool HasStateTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool IsTelegraphing() const { return bTelegraphing; }

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetHealth() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetStamina() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetMaxStamina() const;

	float GetResistance(EBabelDamageType Type) const;

	const FBabelAttack& GetAttack(bool bHeavy) const { return bHeavy ? HeavyAttack : LightAttack; }
	float GetWindupMultiplier() const { return WindupMultiplier; }
	int32 GetAttackSerial() const { return AttackSerial; }
	int32 GetTeam() const { return Team; }
	const FText& GetChampionName() const { return ChampionName; }
	const FBabelStats& GetStats() const { return Stats; }
	FVector GetLastMoveDirection() const { return LastMoveDirection; }
	UAnimMontage* GetDodgeMontage() const { return DodgeMontage; }

	/** The closest living enemy, or null. */
	ABabelCharacter* FindNearestEnemy(float MaxDistance) const;

	// ---- Called by abilities ----
	void SpendStamina(float Amount);
	void BeginAttack(const FBabelAttack& Attack);
	void PerformAttackHit(const FBabelAttack& Attack);
	void EndTelegraph();

	/** Turn to face the nearest enemy in front of us (soft lock for isometric play). */
	void FaceBestTarget();

	/** Returns true if the hit landed. */
	bool ReceiveHit(ABabelCharacter* Attacker, const FBabelAttack& Attack);

protected:
	virtual void BeginPlay() override;

	void InitAttributesFromStats();
	void ApplyDefaultMeshIfMissing();
	void StartHitStop(float Duration);
	void BeginStagger(float Duration);
	void Die(ABabelCharacter* Killer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|GAS")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UBabelAttributeSet> Attributes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	FText ChampionName;

	/** 0 = player side, anything else is hostile to 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	int32 Team = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	FBabelStats Stats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	float PhysicalResist = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	float CrushingResist = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	float MysticalResist = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	FBabelAttack LightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	FBabelAttack HeavyAttack;

	/** Wind-ups are multiplied by this. Enemies use > 1 so their attacks read clearly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat", meta = (ClampMin = "0.5"))
	float WindupMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float StaminaRegenPerSecond = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float StaminaRegenDelay = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float StaggerDuration = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float HitStopDuration = 0.07f;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> LightAttackAbility;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> HeavyAttackAbility;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> DodgeAbility;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> HitReactMontage;

	/** Used only when no mesh is set (e.g. before Blueprint children exist). Third Person template mannequin by default. */
	UPROPERTY(EditAnywhere, Category = "Babel|Animation")
	TSoftObjectPtr<USkeletalMesh> FallbackMesh;

	UPROPERTY(EditAnywhere, Category = "Babel|Animation")
	TSoftClassPtr<UAnimInstance> FallbackAnimClass;

	UPROPERTY(EditAnywhere, Category = "Babel|Debug")
	bool bDrawCombatDebug = true;

private:
	FVector PendingDodgeDirection = FVector::ZeroVector;
	FVector LastMoveDirection = FVector::ZeroVector;
	FRandomStream DamageRng;
	FTimerHandle HitStopTimer;
	FTimerHandle StaggerTimer;
	float LastStaminaSpendTime = -100.f;
	int32 AttackSerial = 0;
	bool bTelegraphing = false;
	bool bIsDead = false;

	friend class UBabelGA_Dodge;
};
