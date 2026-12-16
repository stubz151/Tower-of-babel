#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelTelegraphShapes.h"
#include "Combat/BabelComboFields.h"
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

	/** The attacker is still aiming this shape: the outline stays dim until MarkLocked (BabelTelegraphRead). */
	void SetTracking(bool bOn);
	/** The attacker has committed: the outline snaps bright. From here a dodge works. */
	void MarkLocked();
	bool IsLocked() const { return bLocked; }
	int32 GetOwnerTeam() const { return OwnerTeam; }
	/** The colour shown (the Confusion may lie about danger and unblockable). */
	FLinearColor GetShownColor() const { return StyleColor(); }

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

	/**
	 * The floor itself: no source, hits everyone (any team) with flat damage, a status, and a lingering burn.
	 * Dodge i-frames still avoid it; Hazard Walker is immune.
	 */
	void SetEnvironmental(int32 InDamage, int32 InLingerDamage, EBabelStatus InStatus, int32 InStacks, const FString& InLabel);

	/**
	 * The Confusion: enemy telegraphs show a random danger colour (red or orange), so only the sound tells you
	 * whether you can block. Set by the game mode per floor.
	 */
	static bool bScrambleStyles;

	// ---- Combo fields (Combat/BabelComboFields) ----
	/** The element this ground holds while it lingers. Setup derives it from the hit; moves can override it. */
	void SetComboField(EBabelComboField InField) { ComboField = InField; }
	EBabelComboField GetComboField() const { return ComboField; }
	/** Landed, still lingering, and holding an element: a finisher can use it. */
	bool IsComboFieldLive() const { return ComboField != EBabelComboField::None && bDetonated && LingerElapsed < LingerSeconds; }
	bool IsEnvironmental() const { return bEnvironmental; }
	/** Unmade: the ground goes out at the next tick (a player's burst cleansed it, or a boss reset the arena). */
	void EndLinger();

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
	/** Environmental damage to everyone inside. Returns how many were hurt. */
	int32 HitEnvironmental(int32 Damage, bool bWithStatus);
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
	bool bEnvironmental = false;
	bool bScrambled = false;
	int32 EnvDamage = 0;
	int32 EnvLingerDamage = 0;
	EBabelStatus EnvStatus = EBabelStatus::None;
	int32 EnvStacks = 0;
	FString EnvLabel;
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
	bool bLocked = true;
	int32 LastOutlineStep = -1;
	void RebuildOutline();
	bool bSetup = false;
	EBabelComboField ComboField = EBabelComboField::None;

	static TArray<TWeakObjectPtr<ABabelTelegraphActor>> Active;
};
