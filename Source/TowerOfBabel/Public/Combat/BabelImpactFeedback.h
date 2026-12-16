// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelImpactFeedback.generated.h"

class UNiagaraSystem;
class UMaterialInterface;
class USoundBase;
class UPointLightComponent;

/**
 * Layered hit feedback. Every blow is four layers that land on the same frame:
 *
 *   sound   (the audio subsystem, already played by the caller)
 *   spark   (a Niagara burst at the contact point, along the blow)
 *   decal   (a scorch, crack or smear on the floor under the target, for heavy blows and kills)
 *   flash   (a very short point light, so the hit lights the floor and the body for two or three frames)
 *
 * The art lives in a UBabelImpactSet data asset on the game mode. Every layer is optional: with no set, or a set
 * with gaps, the greybox fallback still flashes a coloured light, so a hit always reads, and the fallback is the
 * only part that costs anything when there is no art. Flashes are capped (MaxLiveFlashes) so a crowd can't flood
 * the lighting budget.
 */
UENUM(BlueprintType)
enum class EBabelImpactKind : uint8
{
	Hit,
	Heavy,
	Crit,
	Block,
	GuardBreak,
	Parry,
	Kill,
	Slam,        // ground slams, dive landings, area blows
	PhaseShift   // a boss changes phase
};

/** One layer stack: what one kind of impact looks and sounds like. */
USTRUCT(BlueprintType)
struct TOWEROFBABEL_API FBabelImpactLook
{
	GENERATED_BODY()

	/** Burst at the contact point. Oriented along the blow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	TObjectPtr<UNiagaraSystem> Spark;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.1"))
	float SparkScale = 1.f;

	/** Floor mark under the target (a deferred decal material). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	TObjectPtr<UMaterialInterface> Decal;

	/** Decal radius in cm at strength 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "5"))
	float DecalRadius = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0.5"))
	float DecalLifetime = 8.f;

	/** An extra authored sound layered over the cue the caller already played (a crunch, a ring). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	TObjectPtr<USoundBase> Sound;

	/** Flash light colour. Black uses the built-in colour for the kind and damage type. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	FLinearColor FlashColor = FLinearColor::Black;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	bool bFlash = true;
};

/**
 * The game's impact art. Assign on the game mode (ImpactSet). Damage-type sparks override the Hit and Heavy spark
 * so a mace, a blade and a spell each throw their own burst: grit and dust for crushing, metal sparks for physical,
 * motes for mystical.
 */
UCLASS(BlueprintType)
class TOWEROFBABEL_API UBabelImpactSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	TMap<EBabelImpactKind, FBabelImpactLook> Looks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	TMap<EBabelDamageType, TObjectPtr<UNiagaraSystem>> DamageTypeSparks;

	/** Live flash lights at once. Older flashes are not cut; new ones are skipped past the cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact", meta = (ClampMin = "0", ClampMax = "16"))
	int32 MaxLiveFlashes = 6;

	const FBabelImpactLook* Find(EBabelImpactKind Kind) const { return Looks.Find(Kind); }
};

/** A two-to-four frame light. Spawned by BabelImpact::Play; destroys itself. */
UCLASS(NotPlaceable)
class TOWEROFBABEL_API ABabelImpactFlash : public AActor
{
	GENERATED_BODY()

public:
	ABabelImpactFlash();

	void Setup(const FLinearColor& Color, float Intensity, float Radius, float Duration);

	virtual void Tick(float DeltaSeconds) override;

	/** Live flashes in this world. Cheap: only flashes are counted. */
	static int32 CountLive(const UWorld* World);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Impact")
	TObjectPtr<UPointLightComponent> Light;

	float PeakIntensity = 0.f;
	float Life = 0.1f;
	float Age = 0.f;
};

/** One impact, as the caller knows it. */
struct TOWEROFBABEL_API FBabelImpactRequest
{
	EBabelImpactKind Kind = EBabelImpactKind::Hit;
	EBabelDamageType DamageType = EBabelDamageType::Physical;
	FVector Location = FVector::ZeroVector;
	/** Direction the blow travelled (attacker to target). Zero for radial impacts. */
	FVector Direction = FVector::ZeroVector;
	/** Floor point for the decal. Zero means "trace down from Location". */
	FVector Floor = FVector::ZeroVector;
	/** 0.5 for a chip, 1 for a normal hit, 2+ for heavies, slams and phase shifts. Scales every layer. */
	float Strength = 1.f;
};

namespace BabelImpact
{
	/** Plays every layer the impact set has for this kind, plus the fallback flash. Safe with no set at all. */
	TOWEROFBABEL_API void Play(const UObject* WorldContext, const FBabelImpactRequest& Request);

	/** Which kind a resolved hit is. Kill beats crit beats heavy; blocks and parries keep their own looks. */
	TOWEROFBABEL_API EBabelImpactKind KindFor(EBabelHitOutcome Outcome, bool bHeavy, bool bCrit);

	/** Strength from damage dealt and the kind. Clamped to [0.4, 3]. */
	TOWEROFBABEL_API float StrengthFor(EBabelImpactKind Kind, float Damage);

	/** Built-in flash colour: hot white-orange for physical, amber dust for crushing, violet for mystical,
	 *  cold blue for blocks, white-gold for parries, red for kills, ember for phase shifts. */
	TOWEROFBABEL_API FLinearColor FallbackColor(EBabelImpactKind Kind, EBabelDamageType Type);

	/** Whether this kind leaves a floor mark. Plain hits don't, or the floor would be a mess in a minute. */
	TOWEROFBABEL_API bool LeavesDecal(EBabelImpactKind Kind);

	/** Flash light intensity (candela-ish units) and radius for a kind at strength 1. */
	TOWEROFBABEL_API FVector2D FlashShape(EBabelImpactKind Kind);

	/** Flash length in seconds. Short on purpose: it should read as a frame of light, not a lamp. */
	TOWEROFBABEL_API float FlashDuration(EBabelImpactKind Kind);
}
