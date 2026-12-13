#include "Combat/BabelTelegraphShapes.h"

namespace
{
	FVector Flat(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.f);
	}
}

namespace BabelShapes
{
	bool IsInside(const FBabelShapeParams& P, const FVector& Origin, const FVector& Forward, const FVector& Point, float BodyRadius)
	{
		const FVector To = Flat(Point - Origin);
		const float Dist = To.Size();
		const FVector Fwd = Flat(Forward).GetSafeNormal();

		switch (P.Shape)
		{
		case EBabelTelegraphShape::Circle:
			return Dist <= P.Radius + BodyRadius;

		case EBabelTelegraphShape::Ring:
			// Fully in the hole is safe, anything touching the band is hit.
			return Dist <= P.Radius + BodyRadius && Dist + BodyRadius > P.InnerRadius;

		case EBabelTelegraphShape::Cone:
		{
			if (Dist > P.Radius + BodyRadius)
			{
				return false;
			}
			if (Dist <= BodyRadius || Fwd.IsNearlyZero())
			{
				return true; // standing on the attacker's toes
			}
			const float CosAngle = FVector::DotProduct(To / Dist, Fwd);
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(CosAngle, -1.f, 1.f)));
			// Body radius widens the edge by the angle it subtends at that distance.
			const float Slack = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(BodyRadius / Dist, 0.f, 1.f)));
			return Angle <= P.ConeHalfAngle + Slack;
		}

		case EBabelTelegraphShape::Line:
		{
			if (Fwd.IsNearlyZero())
			{
				return false;
			}
			const float Along = FVector::DotProduct(To, Fwd);
			const FVector Right(-Fwd.Y, Fwd.X, 0.f);
			const float Across = FMath::Abs(FVector::DotProduct(To, Right));
			return Along >= -BodyRadius && Along <= P.Length + BodyRadius && Across <= P.Width * 0.5f + BodyRadius;
		}
		}
		return false;
	}

	float EscapeDistance(const FBabelShapeParams& P, const FVector& Origin, const FVector& Forward, const FVector& Point, float BodyRadius)
	{
		if (!IsInside(P, Origin, Forward, Point, BodyRadius))
		{
			return 0.f;
		}
		const FVector To = Flat(Point - Origin);
		const float Dist = To.Size();
		const FVector Fwd = Flat(Forward).GetSafeNormal();

		switch (P.Shape)
		{
		case EBabelTelegraphShape::Circle:
			return P.Radius + BodyRadius - Dist;

		case EBabelTelegraphShape::Ring:
			// Either out past the edge or fully into the hole, whichever is closer.
			return FMath::Min(P.Radius + BodyRadius - Dist, P.InnerRadius > BodyRadius ? FMath::Max(0.f, Dist + BodyRadius - P.InnerRadius) : BIG_NUMBER);

		case EBabelTelegraphShape::Cone:
		{
			const float OutRadially = P.Radius + BodyRadius - Dist;
			if (Dist <= KINDA_SMALL_NUMBER || Fwd.IsNearlyZero())
			{
				return OutRadially;
			}
			const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(To / Dist, Fwd), -1.f, 1.f));
			const float EdgeAngle = FMath::DegreesToRadians(P.ConeHalfAngle);
			const float OutSideways = Dist * FMath::Sin(FMath::Max(0.f, EdgeAngle - Angle)) + BodyRadius;
			return FMath::Min(OutRadially, OutSideways);
		}

		case EBabelTelegraphShape::Line:
		{
			const FVector Right(-Fwd.Y, Fwd.X, 0.f);
			const float Across = FMath::Abs(FVector::DotProduct(To, Right));
			const float Along = FVector::DotProduct(To, Fwd);
			const float Sideways = P.Width * 0.5f + BodyRadius - Across;
			const float Ahead = P.Length + BodyRadius - Along;
			const float Behind = Along + BodyRadius;
			return FMath::Min3(Sideways, Ahead, Behind);
		}
		}
		return 0.f;
	}

	void BuildMesh(const FBabelShapeParams& P, float Fill, TArray<FVector>& OutVerts, TArray<int32>& OutTris)
	{
		OutVerts.Reset();
		OutTris.Reset();
		Fill = FMath::Clamp(Fill, 0.f, 1.f);
		if (Fill <= 0.f)
		{
			return;
		}

		// Forward is +X in local space.
		auto AddArcBand = [&OutVerts, &OutTris](float Inner, float Outer, float StartDeg, float EndDeg, int32 Segments)
		{
			const int32 Base = OutVerts.Num();
			for (int32 i = 0; i <= Segments; ++i)
			{
				const float A = FMath::DegreesToRadians(FMath::Lerp(StartDeg, EndDeg, float(i) / Segments));
				const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
				OutVerts.Add(Dir * Inner);
				OutVerts.Add(Dir * Outer);
			}
			for (int32 i = 0; i < Segments; ++i)
			{
				const int32 I0 = Base + i * 2;
				// Two triangles per segment, wound to face up (+Z).
				OutTris.Append({ I0, I0 + 2, I0 + 1 });
				OutTris.Append({ I0 + 1, I0 + 2, I0 + 3 });
			}
		};

		switch (P.Shape)
		{
		case EBabelTelegraphShape::Circle:
			AddArcBand(0.f, P.Radius * Fill, -180.f, 180.f, 48);
			break;

		case EBabelTelegraphShape::Cone:
			AddArcBand(0.f, P.Radius * Fill, -P.ConeHalfAngle, P.ConeHalfAngle, FMath::Max(6, FMath::RoundToInt(P.ConeHalfAngle / 4.f)));
			break;

		case EBabelTelegraphShape::Ring:
		{
			// Fills inward from the outer edge, so the hole is visible from the first frame.
			const float Band = P.Radius - P.InnerRadius;
			AddArcBand(P.Radius - Band * Fill, P.Radius, -180.f, 180.f, 64);
			break;
		}

		case EBabelTelegraphShape::Line:
		{
			const float L = P.Length * Fill;
			const float W = P.Width * 0.5f;
			OutVerts.Append({ FVector(0.f, -W, 0.f), FVector(0.f, W, 0.f), FVector(L, -W, 0.f), FVector(L, W, 0.f) });
			OutTris.Append({ 0, 2, 1, 1, 2, 3 });
			break;
		}
		}

		// Double-sided, so winding order and the material's two-sided flag never hide a telegraph.
		const int32 NumTris = OutTris.Num();
		for (int32 i = 0; i < NumTris; i += 3)
		{
			OutTris.Append({ OutTris[i], OutTris[i + 2], OutTris[i + 1] });
		}
	}
}
