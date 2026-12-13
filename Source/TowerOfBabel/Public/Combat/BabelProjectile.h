#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelProjectile.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class ABabelCharacter;

/**
 * A slow, readable projectile: a glowing orb with a light, optionally homing. Dodge through it
 * (i-frames), block it (chip), or parry it: a parry destroys it, and with Mirror Ward sends it
 * back at the shooter for double damage. Walls stop it.
 */
UCLASS()
class TOWEROFBABEL_API ABabelProjectile : public AActor
{
	GENERATED_BODY()

public:
	ABabelProjectile();

	void Launch(const FBabelAttack& InHit, ABabelCharacter* InSource, int32 InTeam, const FVector& Direction, float InSpeed,
		float InHomingRate, ABabelCharacter* InHomingTarget, float InRadius);

	virtual void Tick(float DeltaSeconds) override;

	int32 GetTeam() const { return Team; }

protected:
	void Reflect(ABabelCharacter* Parrier);
	void Pop();
	void SetColor(const FLinearColor& Color);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(EditAnywhere, Category = "Babel")
	float Lifetime = 6.f;

	/** Homing stops this close to the target, so a late sidestep still works. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	float HomingCutoffDistance = 220.f;

private:
	FBabelAttack Hit;
	TWeakObjectPtr<ABabelCharacter> Source;
	TWeakObjectPtr<ABabelCharacter> HomingTarget;
	TSet<TWeakObjectPtr<AActor>> PassedThrough;
	FVector Velocity = FVector::ZeroVector;
	float Speed = 1000.f;
	float HomingRate = 0.f;
	float Radius = 20.f;
	float Age = 0.f;
	int32 Team = 1;
	bool bReflected = false;
	bool bLaunched = false;
};
