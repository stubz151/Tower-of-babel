#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BabelArena.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UPointLightComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UNiagaraSystem;
class UNiagaraComponent;

/** Pure helpers for the arena's living light, kept out of the actor so they can be tested. */
namespace BabelArenaLook
{
	/** Fire flicker multiplier around 1: two slow sines and a fast one, so it breathes and spits but never strobes.
	 *  Amount 0 is steady; 0.25 is a lively kiln. Always within [1 - Amount, 1 + Amount]. */
	TOWEROFBABEL_API float Flicker(float Time, float Phase, float Amount);

	/** World-space texture tiling for a stretched basic-shape mesh: repeats per metre along its longest side. */
	TOWEROFBABEL_API float TilingFor(const FVector& Scale, float RepeatsPerMetre);

	/** Deterministic 0-1 noise per index and salt, so the greybox looks worn the same way every run. */
	TOWEROFBABEL_API float Hash01(int32 Index, int32 Salt);

	/** Tile tint: the base colour darkened or lightened a little, with soot toward the walls. EdgeFrac 0 centre, 1 wall. */
	TOWEROFBABEL_API FLinearColor TileTint(const FLinearColor& Base, int32 Index, float EdgeFrac);
}
/**
 * Greybox duel floor in the mood of "Floor 2: The Kilns": a stone platform, low brick walls,
 * pillars, kiln-glow braziers, dim cool moonlight and warm fog. Built only from engine basic shapes,
 * so the demo runs on an empty level. The game mode spawns one if the level has none.
 * Replace with real Kilns art later; keep the 30 m duel space.
 */
UCLASS()
class TOWEROFBABEL_API ABabelArena : public AActor
{
	GENERATED_BODY()

public:
	ABabelArena();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// --- Real art (all optional). Fill these on a Blueprint child (BP_KilnsArena) once Fab/Megascans assets are in.
	// Anything left empty keeps the greybox look, so the arena can be upgraded one piece at a time.

	/** Ground. Use a world-aligned material (the floor is one stretched cube); "Tiling" is set if it exists. */
	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UMaterialInterface> FloorMaterial;

	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UMaterialInterface> WallMaterial;

	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UMaterialInterface> PillarMaterial;

	/** Brazier body (iron, clay). The glow is the fire effect and the light, not this material. */
	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UMaterialInterface> BrazierMaterial;

	/** Mesh swaps. A swapped mesh is reset to unit scale and keeps the greybox piece's place and yaw. */
	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UStaticMesh> WallMesh;

	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UStaticMesh> PillarMesh;

	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	TObjectPtr<UStaticMesh> BrazierMesh;

	/** Texture repeats per metre for the tinted greybox materials' "Tiling" parameter. */
	UPROPERTY(EditAnywhere, Category = "Arena|Art", meta = (ClampMin = "0.01"))
	float TilingPerMetre = 0.5f;

	/** Kiln fire on each brazier, smoke above it, and embers drifting over the whole floor. */
	UPROPERTY(EditAnywhere, Category = "Arena|Effects")
	TObjectPtr<UNiagaraSystem> BrazierFire;

	UPROPERTY(EditAnywhere, Category = "Arena|Effects")
	TObjectPtr<UNiagaraSystem> BrazierSmoke;

	UPROPERTY(EditAnywhere, Category = "Arena|Effects")
	TObjectPtr<UNiagaraSystem> AmbientEmbers;

	/** Fire lights breathe. 0 is steady. */
	UPROPERTY(EditAnywhere, Category = "Arena|Effects", meta = (ClampMin = "0", ClampMax = "0.6"))
	float FlickerAmount = 0.18f;

	/** Shadowed fire lights look best and cost the most; the Demo60 preset keeps them, Low turns them off. */
	UPROPERTY(EditAnywhere, Category = "Arena|Effects")
	bool bFireShadows = true;

	/** When the level has its own Kilns art built around this actor: hide the greybox shapes and drop their
	 *  collision, keep the lights, fog and effects. */
	UPROPERTY(EditAnywhere, Category = "Arena|Art")
	bool bHideGreybox = false;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> Floor;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Walls;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Pillars;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Braziers;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UPointLightComponent>> FireLights;

	/** Worn floor tiles laid over the slab (visual only; the slab keeps the collision). */
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> FloorTiles;

	/** Kiln mouths glowing in the walls, each with a soft unshadowed light. */
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> KilnMouths;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UPointLightComponent>> KilnLights;

	/** Fallen brick and broken stone at the edges, never on the fight floor. */
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TArray<TObjectPtr<UStaticMeshComponent>> Rubble;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<USkyLightComponent> Sky;

	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY(EditAnywhere, Category = "Arena")
	FLinearColor StoneColor = FLinearColor(0.16f, 0.13f, 0.11f);

	UPROPERTY(EditAnywhere, Category = "Arena")
	FLinearColor BrickColor = FLinearColor(0.30f, 0.12f, 0.07f);

	UPROPERTY(EditAnywhere, Category = "Arena")
	FLinearColor EmberColor = FLinearColor(1.0f, 0.42f, 0.12f);

	/** Half the side of the square duel floor, cm. */
	UPROPERTY(EditAnywhere, Category = "Arena")
	float HalfSize = 1500.f;

private:
	UStaticMeshComponent* MakeShape(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale);
	void Tint(UStaticMeshComponent* Comp, const FLinearColor& Color, float Emissive = 0.f);

	void Dress(UStaticMeshComponent* Comp, UMaterialInterface* Material, UStaticMesh* Mesh, const FLinearColor& Fallback, float Emissive = 0.f);
	void SpawnEffects();

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Effects;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> FlickerLights;

	TArray<float> FireBaseIntensity;
	TArray<float> FirePhase;
	float FireTime = 0.f;
};
