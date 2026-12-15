#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/BabelDiscipline.h"
#include "BabelDisciplineComponent.generated.h"

class ABabelCharacter;

/**
 * A champion's Discipline for the run (Combat/BabelDiscipline holds the rules): breath, the learned Form,
 * Technique and Vow, and the techniques while they run (the stride chain, the leap, the stance, the toll mark,
 * the river flowing from body to body). The character asks it at a few fixed points: when a light chain reaches
 * its last blow, when a swing lands, when a hit arrives, and when the walk speed is rebuilt.
 */
UCLASS(ClassGroup = (Babel), meta = (BlueprintSpawnableComponent))
class TOWEROFBABEL_API UBabelDisciplineComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBabelDisciplineComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- What you've learned ----
	const FBabelDisciplineLoadout& GetLoadout() const { return Loadout; }
	bool HasDiscipline() const { return Loadout.HasAny(); }
	/** A shrine pick ("Form.", "Tech.", "Vow."). */
	bool ApplyOption(FName Option);
	TArray<FName> RollRewardOptions(int32 Count, FRandomStream& Rng) const;

	// ---- Breath ----
	float GetBreath() const { return Breath; }
	float GetBreathFraction() const { return Breath / BabelDiscipline::MaxBreath; }
	/** Add breath (the vow scales it). Anything that adds breath counts as fighting. */
	void GainBreath(float Raw);
	void OnSwingLanded(const FBabelBreathGain& Gain);
	void OnPerfectDodge();
	void OnParry();

	// ---- Form ----
	/** Rewrite a light chain's last blow. False with no form. */
	bool ShapeFinisher(FBabelAttack& Attack) const;
	/** The finisher connected with Primary: ring the bell, flow the river, hand the dash back, spread the fire. */
	void OnFinisherLanded(ABabelCharacter* Primary, const FBabelAttack& Finisher);

	// ---- Technique ----
	bool HasTechnique() const { return Loadout.Technique != EBabelTechnique::None; }
	float GetTechniqueCost() const { return BabelDiscipline::TechniqueCost(Loadout.Technique, Loadout.Vow); }
	bool CanAffordTechnique() const { return HasTechnique() && Breath >= GetTechniqueCost(); }
	/** Spend breath and begin. AimTarget may be null; AimDirection is flat. False (nothing spent) if it can't start. */
	bool StartTechnique(ABabelCharacter* AimTarget, const FVector& AimDirection);
	/** A technique is moving the body: no walking, swinging or dodging until it ends. */
	bool IsBusy() const { return Active != EBabelTechnique::None; }
	EBabelTechnique GetActiveTechnique() const { return Active; }
	/** 0..1 through the running technique (for the pose). */
	float GetActiveAlpha() const;
	/** Mid-stride or mid-air: hits pass through. */
	bool IsUntouchable() const { return Active == EBabelTechnique::HundredStrides || Active == EBabelTechnique::FallingLantern; }
	/** Still Mountain: turn this blow aside. True if it was (the stance ends). */
	bool TryTurnAside(const FBabelAttack& Incoming);
	/** Tolling Palm: the owner just dealt Damage to Victim. */
	void NoteDamageDealt(const ABabelCharacter* Victim, int32 Damage);
	const ABabelCharacter* GetTolled() const { return Tolled.Get(); }
	int32 GetTollStored() const { return FMath::RoundToInt(TollStored); }
	float GetTollTimeLeft() const;

	// ---- Vow ----
	float GetWalkScale() const { return BabelDiscipline::WalkScale(Loadout.Vow, Breath); }
	float GetIncomingScale() const { return BabelDiscipline::IncomingScale(Loadout.Vow, Breath); }
	int32 GetCoalStacks(bool bLightSwing) const { return BabelDiscipline::CoalStacks(Loadout.Vow, Breath, bLightSwing); }

	/** Run over (death or new run): forget the breath and anything mid-flight; keep nothing learned. */
	void ResetForRun();

private:
	ABabelCharacter* GetOwnerCharacter() const;
	/** The champion's first light swing: techniques scale from the weapon in hand. */
	FBabelAttack BaseSwing() const;
	void SetBreath(float NewBreath);
	void NoteCombat();
	float Now() const;

	void TickStrides(float DeltaTime);
	void TickLantern(float DeltaTime);
	void TickStill();
	void TickToll();
	void TickRiver(float DeltaTime);
	void EndTechnique();
	/** Put the owner a step in front of Target, facing it. */
	void StepTo(ABabelCharacter* Target, float Standoff);
	TArray<ABabelCharacter*> EnemiesNear(const FVector& Center, float Radius, const ABabelCharacter* Exclude) const;

	FBabelDisciplineLoadout Loadout;
	float Breath = 0.f;
	float LastCombatTime = -100.f;

	EBabelTechnique Active = EBabelTechnique::None;
	float ActiveStarted = 0.f;
	float ActiveDuration = 0.f;

	// Hundred Strides
	TArray<TWeakObjectPtr<ABabelCharacter>> StrideQueue;
	float StrideClock = 0.f;

	// Falling Lantern
	FVector LanternFrom = FVector::ZeroVector;
	FVector LanternTo = FVector::ZeroVector;
	float LanternClock = 0.f;

	// Still Mountain
	float StillCost = 0.f;
	bool bStillTurned = false;

	// Tolling Palm
	TWeakObjectPtr<ABabelCharacter> Tolled;
	float TollUntil = -1.f;
	float TollStored = 0.f;

	// Riverhand
	TArray<TWeakObjectPtr<ABabelCharacter>> RiverQueue;
	FBabelAttack RiverStrike;
	float RiverClock = 0.f;
};
