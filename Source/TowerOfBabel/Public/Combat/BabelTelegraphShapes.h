#pragma once

#include "CoreMinimal.h"
#include "BabelTelegraphShapes.generated.h"

/**
 * The four ground shapes every telegraphed attack uses. Same vocabulary as Hades: a filling disc,
 * a filling wedge, a filling lane, and a ring with a safe hole in the middle.
 */
UENUM(BlueprintType)
enum class EBabelTelegraphShape : uint8
{
	Circle, // everything within Radius
	Cone,   // within Radius and within ConeHalfAngle of Forward
	Line,   // a lane Length long and Width wide starting at the origin, along Forward
	Ring    // between InnerRadius and Radius: stand inside the hole or outside the edge
};

/** Size of one telegraph. Pure data: the hit test is a plain function so it is unit tested. */
USTRUCT(BlueprintType)
struct FBabelShapeParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape")
	EBabelTelegraphShape Shape = EBabelTelegraphShape::Circle;

	/** Circle, cone and ring outer radius. cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "0"))
	float Radius = 250.f;

	/** Ring only: the safe hole. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "0"))
	float InnerRadius = 0.f;

	/** Cone only. Degrees from the centre line to the edge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "1", ClampMax = "180"))
	float ConeHalfAngle = 45.f;

	/** Line only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "0"))
	float Length = 800.f;

	/** Line only: full width of the lane. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = "0"))
	float Width = 160.f;
};

namespace BabelShapes
{
	/**
	 * Is a body of radius BodyRadius standing at Point inside the shape placed at Origin facing Forward?
	 * 2D only (Z ignored). A body counts as inside when any part of its capsule overlaps, except the ring's
	 * hole: you are safe in the hole only if your whole body is inside it. Telegraphs are generous to dodge.
	 */
	TOWEROFBABEL_API bool IsInside(const FBabelShapeParams& Params, const FVector& Origin, const FVector& Forward,
		const FVector& Point, float BodyRadius = 0.f);

	/** Shortest distance (2D) a body must move to get out of the shape. 0 if already outside. AI and tests use it. */
	TOWEROFBABEL_API float EscapeDistance(const FBabelShapeParams& Params, const FVector& Origin, const FVector& Forward,
		const FVector& Point, float BodyRadius = 0.f);

	/** Triangle fan for the indicator mesh. Fill 0..1 grows the shape from its origin (circle/cone/line) or edge (ring). */
	TOWEROFBABEL_API void BuildMesh(const FBabelShapeParams& Params, float Fill, TArray<FVector>& OutVerts, TArray<int32>& OutTris);
}
