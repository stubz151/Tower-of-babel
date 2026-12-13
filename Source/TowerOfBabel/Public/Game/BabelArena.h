#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BabelArena.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;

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

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;
};
