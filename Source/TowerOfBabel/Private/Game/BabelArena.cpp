#include "Game/BabelArena.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ABabelArena::ABabelArena()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UStaticMesh* Cube = CubeFinder.Object;
	UStaticMesh* Cylinder = CylinderFinder.Object;
	BaseMaterial = MaterialFinder.Object;

	const float H = HalfSize;

	// Floor: top surface at Z = 0. The engine cube is 100 cm.
	Floor = MakeShape(TEXT("Floor"), Cube, FVector(0.f, 0.f, -25.f), FVector(H * 2.f / 100.f, H * 2.f / 100.f, 0.5f));

	// Low brick walls on all four sides, with a gap in the middle of each for later bridges.
	const float WallH = 90.f;
	const float SegLen = H * 0.8f;
	int32 WallIndex = 0;
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const FVector Normal = FRotator(0.f, 90.f * Side, 0.f).RotateVector(FVector::ForwardVector);
		const FVector Along = FVector::CrossProduct(FVector::UpVector, Normal);
		for (const float Offset : { -H * 0.55f, H * 0.55f })
		{
			const FVector Location = Normal * (H - 30.f) + Along * Offset + FVector(0.f, 0.f, WallH * 0.5f);
			const bool bAlongX = FMath::Abs(Along.X) > 0.5f;
			const FVector Scale = bAlongX ? FVector(SegLen / 100.f, 0.6f, WallH / 100.f) : FVector(0.6f, SegLen / 100.f, WallH / 100.f);
			Walls.Add(MakeShape(*FString::Printf(TEXT("Wall%d"), WallIndex++), Cube, Location, Scale));
		}
	}

	// Pillars at the corners and mid-way, with a brazier and fire light beside each corner pillar.
	const FVector PillarSpots[] = {
		FVector( H - 150.f,  H - 150.f, 0.f), FVector(-H + 150.f,  H - 150.f, 0.f),
		FVector( H - 150.f, -H + 150.f, 0.f), FVector(-H + 150.f, -H + 150.f, 0.f),
		FVector( H * 0.35f,  H * 0.35f, 0.f), FVector(-H * 0.35f, -H * 0.35f, 0.f)
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(PillarSpots); ++i)
	{
		const bool bBig = i < 4;
		const float PillarH = bBig ? 600.f : 260.f;
		const FVector Scale = bBig ? FVector(1.6f, 1.6f, PillarH / 100.f) : FVector(0.9f, 0.9f, PillarH / 100.f);
		Pillars.Add(MakeShape(*FString::Printf(TEXT("Pillar%d"), i), Cylinder, PillarSpots[i] + FVector(0.f, 0.f, PillarH * 0.5f), Scale));
	}

	const FVector BrazierSpots[] = {
		FVector( H * 0.6f,  H * 0.6f, 0.f), FVector(-H * 0.6f,  H * 0.6f, 0.f),
		FVector( H * 0.6f, -H * 0.6f, 0.f), FVector(-H * 0.6f, -H * 0.6f, 0.f)
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(BrazierSpots); ++i)
	{
		Braziers.Add(MakeShape(*FString::Printf(TEXT("Brazier%d"), i), Cylinder, BrazierSpots[i] + FVector(0.f, 0.f, 45.f), FVector(0.5f, 0.5f, 0.9f)));

		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("FireLight%d"), i));
		Light->SetupAttachment(Root);
		Light->SetRelativeLocation(BrazierSpots[i] + FVector(0.f, 0.f, 140.f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(40.f);
		Light->SetAttenuationRadius(1400.f);
		Light->SetLightColor(EmberColor);
		Light->SetCastShadows(true);
		FireLights.Add(Light);
	}

	// Dim cool key light so the fires carry the warmth, like the reference shots.
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetRelativeRotation(FRotator(-55.f, 30.f, 0.f));
	Moon->SetIntensity(2.5f);
	Moon->SetLightColor(FLinearColor(0.75f, 0.8f, 1.0f));

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(Root);
	Sky->SetIntensity(0.6f);
	Sky->SetLowerHemisphereColor(FLinearColor(0.05f, 0.03f, 0.02f));
	Sky->bLowerHemisphereIsBlack = false;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.03f);
	Fog->SetFogInscatteringColor(FLinearColor(0.25f, 0.12f, 0.06f));
	Fog->SetVolumetricFog(true);
}

UStaticMeshComponent* ABabelArena::MakeShape(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale)
{
	UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Comp->SetupAttachment(Root);
	if (Mesh)
	{
		Comp->SetStaticMesh(Mesh);
	}
	Comp->SetRelativeLocation(Location);
	Comp->SetRelativeScale3D(Scale);
	Comp->SetCollisionProfileName(TEXT("BlockAll"));
	// Movable: the arena is spawned at runtime, so nothing can be pre-baked anyway (Lumen lights it).
	Comp->SetMobility(EComponentMobility::Movable);
	return Comp;
}

void ABabelArena::Tint(UStaticMeshComponent* Comp, const FLinearColor& Color, float Emissive)
{
	if (!Comp || !BaseMaterial)
	{
		return;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	// BasicShapeMaterial exposes a "Color" vector parameter.
	MID->SetVectorParameterValue(TEXT("Color"), Emissive > 0.f ? Color * Emissive : Color);
	Comp->SetMaterial(0, MID);
}

void ABabelArena::BeginPlay()
{
	Super::BeginPlay();

	Tint(Floor, StoneColor);
	for (UStaticMeshComponent* Wall : Walls) { Tint(Wall, BrickColor); }
	for (UStaticMeshComponent* Pillar : Pillars) { Tint(Pillar, StoneColor * 1.4f); }
	for (UStaticMeshComponent* Brazier : Braziers) { Tint(Brazier, EmberColor, 2.f); }
	if (Sky)
	{
		Sky->RecaptureSky();
	}
}
