#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelTelegraphShapes.h"
#include "BabelTelegraphActor.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ABabelCharacter;

/** How a telegraph reads. Colour language is fixed so players learn it once. */
UENUM(BlueprintType)
enum class EBabelTelegraphStyle : uint8
{
	Danger,      // red: block, parry or dodge
	Unblockable, // orange: dodge or get out
	Ally,        // blue: your own afterimages and reflected hazards
	Spawn,       // violet: something is about to arrive here (harmless)
	Aim          // thin pale line: a projectile is about to fly here (harmless)
};

/**
 * A ground telegraph: the outline appears at once, the fill grows until it reaches the edge, the shape
 * flashes, and then it lands. Anyone of another team inside at that moment is hit through the normal
 * hit pipeline (dodge i-frames, parry, block, poise, dice). With LingerSeconds it stays as a burning
 * hazard that ticks small damage. The owning enemy can move it while it tracks, cancel it when
 * interrupted, or let it detonate on its own (barrages).
 */
UCLASS()
class TOWEROFBABEL_API ABabelTelegraphActor : public AActor
{
	GENERATED_BODY()

public:
	ABabelTelegraphActor();

	/**
	 * Start the telegraph. Duration is how long the fill takes. Hit is what lands. Source is who gets credit
	 * (and who is staggered on a parry); OwnerTeam is never hit.
	 */
	void Setup(const FBabelShapeParams& InShape, float InDuration, const FBabelAttack& InHit, ABabelCharacter* InSource, int32 InOwnerTeam,
		EBabelTelegraphStyle InStyle, bool bInAutoDetonate = true, float InLingerSeconds = 0.f);

	/** Land now: hit everything inside. Returns how many were hit. */
	int32 Detonate();

	/** Fizzle without hitting (attacker was interrupted or died). */
	void Cancel();

	/** 0..1 progress of the fill. */
	float GetFill() const;
	float GetTimeLeft() const { return FMath::Max(0.f, Duration - Elapsed); }
	bool HasDetonated() const { return bDetonated; }
	const FBabelShapeParams& GetShape() const { return Shape; }
	EBabelTelegraphStyle GetStyle() const { return Style; }

	/** Gold rim: the attacker has hyper armor during this wind-up and won't be interrupted. */
	void SetHyperArmorRim(bool bOn) { bHyperArmorRim = bOn; }

	/** Fired once when it lands, with the number of targets hit. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnTelegraphLanded, int32 /*NumHit*/);
	FOnTelegraphLanded OnLanded;

	/** Fired on every lingering tick that hit someone. */
	FOnTelegraphLanded OnLingerTick;

	/**
	 * Replace the default lingering burn (a third of the hit, unblockable) with this hit. Player zones
	 * (glyphs, caltrops) use it so the ground is the whole point of the move, not an afterthought.
	 */
	void SetLingerHit(const FBabelAttack& InLingerHit);

	/** Still lands (and lingers) after its source dies: death explosions, fire left by a corpse. */
	void SetOutlivesSource(bool bOn) { bOutlivesSource = bOn; }

	virtual void Tick(float DeltaSeconds) override;

	/** Every active telegraph in the world. Cheap list for the HUD and the AI. */
	static const TArray<TWeakObjectPtr<ABabelTelegraphActor>>& GetActive() { return Active; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void RebuildMesh(UProceduralMeshComponent* Mesh, float Fill, const FLinearColor& Color, int32 Section);
	FLinearColor StyleColor() const;
	void TickLinger(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	/** The full shape, dim. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> Outline;

	/** The growing fill, bright. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> Fill;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OutlineMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FillMID;

	/** Lingering hazards tick this often. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	float LingerTickInterval = 0.5f;

	/** How long the white impact flash stays before the actor goes away. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	float ImpactFlashTime = 0.12f;

private:
	FBabelShapeParams Shape;
	FBabelAttack Hit;
	FBabelAttack LingerHit;
	bool bCustomLingerHit = false;
	bool bOutlivesSource = false;
	TWeakObjectPtr<ABabelCharacter> Source;
	int32 OwnerTeam = 1;
	EBabelTelegraphStyle Style = EBabelTelegraphStyle::Danger;
	float Duration = 1.f;
	float Elapsed = 0.f;
	float LingerSeconds = 0.f;
	float LingerElapsed = 0.f;
	float NextLingerTick = 0.f;
	float FlashLeft = 0.f;
	int32 LastBuiltFillStep = -1;
	bool bAutoDetonate = true;
	bool bDetonated = false;
	bool bHyperArmorRim = false;
	bool bSetup = false;

	static TArray<TWeakObjectPtr<ABabelTelegraphActor>> Active;
};
