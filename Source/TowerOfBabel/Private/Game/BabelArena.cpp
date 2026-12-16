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
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace BabelArenaLook
{
	float Flicker(float Time, float Phase, float Amount)
	{
		const float A = FMath::Clamp(Amount, 0.f, 1.f);
		// Weights sum to 1, so the result never leaves [1 - A, 1 + A].
		const float Wave = 0.5f * FMath::Sin(Time * 2.1f + Phase)
			+ 0.3f * FMath::Sin(Time * 3.7f + Phase * 1.7f)
			+ 0.2f * FMath::Sin(Time * 11.3f + Phase * 2.3f);
		return 1.f + A * Wave;
	}

	float TilingFor(const FVector& Scale, float RepeatsPerMetre)
	{
		// Basic shapes are 1 m at scale 1.
		return FMath::Max(0.01f, Scale.GetMax() * RepeatsPerMetre);
	}

	float Hash01(int32 Index, int32 Salt)
	{
		uint32 X = static_cast<uint32>(Index) * 0x9E3779B1u ^ static_cast<uint32>(Salt) * 0x85EBCA77u;
		X ^= X >> 15; X *= 0x2C1B3C6Du; X ^= X >> 12; X *= 0x297A2D39u; X ^= X >> 15;
		return static_cast<float>(X & 0xFFFFFFu) / static_cast<float>(0xFFFFFF);
	}

	FLinearColor TileTint(const FLinearColor& Base, int32 Index, float EdgeFrac)
	{
		const float Wear = FMath::Lerp(0.78f, 1.18f, Hash01(Index, 7));
		const float Soot = FMath::Lerp(1.f, 0.7f, FMath::Clamp(EdgeFrac, 0.f, 1.f));
		// A few tiles are fired brick instead of stone: warmer, redder.
		const bool bBrick = Hash01(Index, 13) > 0.82f;
		const FLinearColor Tone = bBrick ? FLinearColor(Base.R * 1.5f, Base.G * 0.95f, Base.B * 0.8f) : Base;
		return FLinearColor(Tone.R * Wear * Soot, Tone.G * Wear * Soot, Tone.B * Wear * Soot, 1.f);
	}
}

ABabelArena::ABabelArena()
{
	// Ticks only to make the fires breathe; turned off in BeginPlay when FlickerAmount is 0.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 1.f / 30.f; // a fire doesn't need 120 updates a second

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

	// Worn floor: an 8 x 8 lay of slightly uneven stone tiles with dark grout between them (the slab shows through).
	{
		constexpr int32 TilesPerSide = 8;
		const float Tile = H * 2.f / TilesPerSide;
		for (int32 ty = 0; ty < TilesPerSide; ++ty)
		{
			for (int32 tx = 0; tx < TilesPerSide; ++tx)
			{
				const int32 Index = ty * TilesPerSide + tx;
				const FVector Centre(-H + Tile * (tx + 0.5f), -H + Tile * (ty + 0.5f), 0.6f + 1.2f * BabelArenaLook::Hash01(Index, 3));
				UStaticMeshComponent* T = MakeShape(*FString::Printf(TEXT("Tile%d"), Index), Cube, Centre,
					FVector((Tile - 9.f) / 100.f, (Tile - 9.f) / 100.f, 0.03f));
				T->SetRelativeRotation(FRotator(0.f, FMath::Lerp(-1.5f, 1.5f, BabelArenaLook::Hash01(Index, 5)), 0.f));
				T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				T->SetCastShadow(false);
				FloorTiles.Add(T);
			}
		}
	}

	// Kiln mouths: a glowing slot in the inner face of every wall segment, each with a soft light that paints the floor.
	{
		int32 MouthIndex = 0;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector Normal = FRotator(0.f, 90.f * Side, 0.f).RotateVector(FVector::ForwardVector);
			const FVector Along = FVector::CrossProduct(FVector::UpVector, Normal);
			const bool bAlongX = FMath::Abs(Along.X) > 0.5f;
			for (const float Offset : { -H * 0.55f, H * 0.55f })
			{
				const FVector Face = Normal * (H - 30.f - 32.f) + Along * Offset;
				const FVector Scale = bAlongX ? FVector(1.4f, 0.08f, 0.5f) : FVector(0.08f, 1.4f, 0.5f);
				UStaticMeshComponent* Mouth = MakeShape(*FString::Printf(TEXT("KilnMouth%d"), MouthIndex), Cube, Face + FVector(0.f, 0.f, 38.f), Scale);
				Mouth->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Mouth->SetCastShadow(false);
				KilnMouths.Add(Mouth);

				UPointLightComponent* Glow = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("KilnLight%d"), MouthIndex));
				Glow->SetupAttachment(Root);
				Glow->SetRelativeLocation(Face - Normal * 70.f + FVector(0.f, 0.f, 40.f));
				Glow->SetIntensityUnits(ELightUnits::Candelas);
				Glow->SetIntensity(14.f);
				Glow->SetAttenuationRadius(650.f);
				Glow->SetLightColor(FLinearColor(1.f, 0.36f, 0.1f));
				Glow->SetCastShadows(false); // cheap fill: only the braziers cast shadows
				KilnLights.Add(Glow);
				++MouthIndex;
			}
		}
	}

	// Rubble along the walls: fallen brick and broken stone, kept out of the 26 m fight floor.
	{
		constexpr int32 NumRubble = 16;
		for (int32 i = 0; i < NumRubble; ++i)
		{
			const int32 Side = i % 4;
			const FVector Normal = FRotator(0.f, 90.f * Side, 0.f).RotateVector(FVector::ForwardVector);
			const FVector Along = FVector::CrossProduct(FVector::UpVector, Normal);
			const float Inset = FMath::Lerp(80.f, 150.f, BabelArenaLook::Hash01(i, 21));
			const float Run = FMath::Lerp(-H * 0.9f, H * 0.9f, BabelArenaLook::Hash01(i, 23));
			const float Size = FMath::Lerp(0.18f, 0.5f, BabelArenaLook::Hash01(i, 27));
			const FVector At = Normal * (H - Inset) + Along * Run + FVector(0.f, 0.f, Size * 40.f);
			UStaticMeshComponent* Piece = MakeShape(*FString::Printf(TEXT("Rubble%d"), i), Cube, At,
				FVector(Size * FMath::Lerp(0.8f, 1.6f, BabelArenaLook::Hash01(i, 29)), Size, Size * 0.8f));
			Piece->SetRelativeRotation(FRotator(FMath::Lerp(-18.f, 18.f, BabelArenaLook::Hash01(i, 31)),
				360.f * BabelArenaLook::Hash01(i, 33), FMath::Lerp(-12.f, 12.f, BabelArenaLook::Hash01(i, 35))));
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Rubble.Add(Piece);
		}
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

void ABabelArena::Dress(UStaticMeshComponent* Comp, UMaterialInterface* Material, UStaticMesh* Mesh, const FLinearColor& Fallback, float Emissive)
{
	if (!Comp)
	{
		return;
	}
	if (bHideGreybox)
	{
		Comp->SetVisibility(false);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}
	const FVector GreyboxScale = Comp->GetRelativeScale3D();
	if (Mesh)
	{
		Comp->SetStaticMesh(Mesh);
		Comp->SetRelativeScale3D(FVector::OneVector);
	}
	if (Material)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material, this);
		// Harmless when the material has no such parameter.
		MID->SetScalarParameterValue(TEXT("Tiling"), BabelArenaLook::TilingFor(Mesh ? FVector::OneVector : GreyboxScale, TilingPerMetre));
		for (int32 Slot = 0; Slot < FMath::Max(1, Comp->GetNumMaterials()); ++Slot)
		{
			Comp->SetMaterial(Slot, MID);
		}
		return;
	}
	Tint(Comp, Fallback, Emissive);
}

void ABabelArena::SpawnEffects()
{
	for (int32 i = 0; i < Braziers.Num(); ++i)
	{
		UStaticMeshComponent* Brazier = Braziers[i];
		if (!Brazier)
		{
			continue;
		}
		const FVector Top = Brazier->GetComponentLocation() + FVector(0.f, 0.f, 50.f);
		if (BrazierFire)
		{
			Effects.Add(UNiagaraFunctionLibrary::SpawnSystemAttached(BrazierFire, Root, NAME_None, Top, FRotator::ZeroRotator,
				EAttachLocation::KeepWorldPosition, false));
		}
		if (BrazierSmoke)
		{
			Effects.Add(UNiagaraFunctionLibrary::SpawnSystemAttached(BrazierSmoke, Root, NAME_None, Top + FVector(0.f, 0.f, 80.f), FRotator::ZeroRotator,
				EAttachLocation::KeepWorldPosition, false));
		}
	}
	if (AmbientEmbers)
	{
		// One system over the middle of the floor; the system's own spawn box should cover the 30 m arena.
		Effects.Add(UNiagaraFunctionLibrary::SpawnSystemAttached(AmbientEmbers, Root, NAME_None, GetActorLocation() + FVector(0.f, 0.f, 150.f),
			FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition, false));
	}
	Effects.RemoveAll([](const TObjectPtr<UNiagaraComponent>& C) { return C == nullptr; });
}

void ABabelArena::BeginPlay()
{
	Super::BeginPlay();

	Dress(Floor, FloorMaterial, nullptr, StoneColor);
	for (UStaticMeshComponent* Wall : Walls) { Dress(Wall, WallMaterial, WallMesh, BrickColor); }
	for (UStaticMeshComponent* Pillar : Pillars) { Dress(Pillar, PillarMaterial, PillarMesh, StoneColor * 1.4f); }
	// With a real fire effect the brazier body stops glowing: the flames and the light carry it.
	for (UStaticMeshComponent* Brazier : Braziers) { Dress(Brazier, BrazierMaterial, BrazierMesh, EmberColor, BrazierFire ? 0.f : 2.f); }

	// Greybox wear: per-tile tints, glowing kiln mouths, brick rubble. A real floor material replaces the tiles.
	const float Half = FMath::Max(1.f, HalfSize);
	for (int32 i = 0; i < FloorTiles.Num(); ++i)
	{
		UStaticMeshComponent* TileComp = FloorTiles[i];
		if (!TileComp)
		{
			continue;
		}
		if (bHideGreybox || FloorMaterial)
		{
			TileComp->SetVisibility(false);
			continue;
		}
		const FVector P = TileComp->GetRelativeLocation();
		const float Edge = FMath::Clamp((FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) / Half - 0.55f) / 0.45f, 0.f, 1.f);
		Tint(TileComp, BabelArenaLook::TileTint(StoneColor * 1.25f, i, Edge));
	}
	for (UStaticMeshComponent* Mouth : KilnMouths)
	{
		if (bHideGreybox)
		{
			Mouth->SetVisibility(false);
			continue;
		}
		Tint(Mouth, EmberColor, 4.f);
	}
	for (int32 i = 0; i < Rubble.Num(); ++i)
	{
		if (bHideGreybox)
		{
			Rubble[i]->SetVisibility(false);
			continue;
		}
		Tint(Rubble[i], BabelArenaLook::Hash01(i, 41) > 0.5f ? BrickColor * 0.9f : StoneColor * 1.3f);
	}
	// Every flame breathes out of step: the braziers (shadowed), then the kiln mouths (unshadowed fill).
	FlickerLights.Reset();
	FireBaseIntensity.Reset();
	FirePhase.Reset();
	for (int32 i = 0; i < FireLights.Num(); ++i)
	{
		if (UPointLightComponent* Light = FireLights[i])
		{
			Light->SetCastShadows(bFireShadows);
			FlickerLights.Add(Light);
		}
	}
	for (UPointLightComponent* Light : KilnLights)
	{
		if (Light)
		{
			Light->SetVisibility(!bHideGreybox);
			FlickerLights.Add(Light);
		}
	}
	for (int32 i = 0; i < FlickerLights.Num(); ++i)
	{
		FireBaseIntensity.Add(FlickerLights[i]->Intensity);
		FirePhase.Add(1.37f * i + 0.6f);
	}
	SetActorTickEnabled(FlickerAmount > 0.f && FlickerLights.Num() > 0);

	SpawnEffects();
	if (Sky)
	{
		Sky->RecaptureSky();
	}
}

void ABabelArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FireTime += DeltaSeconds;
	for (int32 i = 0; i < FlickerLights.Num() && i < FireBaseIntensity.Num(); ++i)
	{
		if (UPointLightComponent* Light = FlickerLights[i])
		{
			Light->SetIntensity(FireBaseIntensity[i] * BabelArenaLook::Flicker(FireTime, FirePhase[i], FlickerAmount));
		}
	}
}
