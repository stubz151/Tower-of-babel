#include "Combat/BabelWeaponArt.h"

float FBabelWeaponArt::Reach() const
{
	switch (Kind)
	{
	case EBabelArtKind::Volley: return 1200.f;
	case EBabelArtKind::Dash:   return TravelDistance;
	case EBabelArtKind::Wave:
	case EBabelArtKind::Thrust: return Shape.Length + TravelDistance * 0.5f;
	case EBabelArtKind::Leap:
	case EBabelArtKind::Blink:  return TravelDistance + Shape.Radius * 0.5f;
	case EBabelArtKind::Zone:   return bPlaceAtTarget ? TravelDistance + Shape.Radius * 0.5f : Shape.Radius;
	case EBabelArtKind::Warcry: return UsesArea() ? Shape.Radius : 99999.f; // a pure buff works from anywhere
	case EBabelArtKind::Nova:
	case EBabelArtKind::Burst:
	default:                    return Shape.Radius;
	}
}
