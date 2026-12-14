#include "Combat/BabelSwingPose.h"

namespace
{
	FBabelCastPose P(float Lean, float Twist, float Crouch, float ArmRaise, float Reach, float BothHands, float Stretch)
	{
		FBabelCastPose Out;
		Out.Lean = Lean;
		Out.Twist = Twist;
		Out.Crouch = Crouch;
		Out.ArmRaise = ArmRaise;
		Out.Reach = Reach;
		Out.BothHands = BothHands;
		Out.Stretch = Stretch;
		return Out;
	}

	FBabelCastPose Mirror(const FBabelCastPose& In)
	{
		FBabelCastPose Out = In;
		Out.Twist = -In.Twist;
		return Out;
	}

	float Clamp1(float V) { return FMath::Clamp(V, -1.f, 1.f); }
}

EBabelSwingArc BabelSwingPose::ArcFor(EBabelWeaponFamily Family, int32 Step)
{
	using A = EBabelSwingArc;
	using F = EBabelWeaponFamily;
	const bool bHeavy = Step < 0;
	const int32 S = bHeavy ? 0 : Step % 3;
	switch (Family)
	{
	case F::Blades:      { const A Chain[] = { A::SlashRight, A::SlashLeft, A::Thrust }; return bHeavy ? A::Overhead : Chain[S]; }
	case F::Blunt:       { const A Chain[] = { A::SlashRight, A::SlashLeft, A::Overhead }; return bHeavy ? A::Overhead : Chain[S]; }
	case F::Polearms:    { const A Chain[] = { A::Thrust, A::SlashRight, A::Thrust }; return bHeavy ? A::Spin : Chain[S]; }
	case F::Bows:        return A::Draw;
	case F::Thrown:      return A::Throw;
	case F::Focus:       return A::Cast;
	case F::Instruments: return bHeavy ? A::Overhead : A::Strum;
	case F::Cards:       { const A Chain[] = { A::Flick, A::FlickLeft, A::Flick }; return bHeavy ? A::Throw : Chain[S]; }
	case F::Natural:     { const A Chain[] = { A::Claw, A::ClawLeft, A::Thrust }; return bHeavy ? A::Spin : Chain[S]; }
	default:             { const A Chain[] = { A::SlashRight, A::SlashLeft, A::Thrust }; return bHeavy ? A::Overhead : Chain[S]; }
	}
}

FBabelCastPose BabelSwingPose::Key(EBabelSwingArc Arc, EBabelSwingPhase Phase)
{
	using A = EBabelSwingArc;
	const int32 I = static_cast<int32>(Phase);
	switch (Arc)
	{
	case A::SlashRight: { const FBabelCastPose K[] = { P(-0.2f, 0.8f, 0.25f, 0.6f, 0.f, 0.f, 0.05f), P(0.5f, -0.7f, 0.2f, 0.3f, 0.9f, 0.f, 0.15f), P(0.25f, -0.45f, 0.2f, 0.f, 0.3f, 0.f, 0.f) }; return K[I]; }
	case A::SlashLeft:  return Mirror(Key(A::SlashRight, Phase));
	case A::Overhead:   { const FBabelCastPose K[] = { P(-0.45f, 0.2f, 0.3f, 1.f, 0.f, 1.f, 0.35f), P(0.75f, 0.f, 0.55f, 0.1f, 0.6f, 1.f, -0.3f), P(0.45f, 0.f, 0.45f, 0.f, 0.2f, 1.f, -0.15f) }; return K[I]; }
	case A::Thrust:     { const FBabelCastPose K[] = { P(-0.3f, 0.4f, 0.35f, 0.3f, 0.f, 0.5f, -0.1f), P(0.8f, -0.1f, 0.25f, 0.3f, 1.f, 0.5f, 0.3f), P(0.35f, 0.f, 0.3f, 0.f, 0.5f, 0.5f, 0.f) }; return K[I]; }
	case A::Spin:       { const FBabelCastPose K[] = { P(-0.1f, 0.95f, 0.5f, 0.4f, 0.3f, 1.f, -0.2f), P(0.4f, -0.95f, 0.4f, 0.3f, 1.f, 1.f, 0.1f), P(0.2f, -0.5f, 0.35f, 0.f, 0.3f, 0.5f, -0.1f) }; return K[I]; }
	case A::Draw:       { const FBabelCastPose K[] = { P(-0.15f, 0.6f, 0.15f, 0.5f, 1.f, 1.f, 0.1f), P(-0.25f, 0.25f, 0.1f, 0.5f, 1.f, 0.f, 0.15f), P(0.f, 0.15f, 0.1f, 0.2f, 0.4f, 0.f, 0.f) }; return K[I]; }
	case A::Throw:      { const FBabelCastPose K[] = { P(-0.35f, 0.7f, 0.2f, 0.9f, 0.f, 0.f, 0.15f), P(0.55f, -0.6f, 0.15f, 0.3f, 1.f, 0.f, 0.2f), P(0.25f, -0.3f, 0.15f, 0.f, 0.4f, 0.f, 0.f) }; return K[I]; }
	case A::Cast:       { const FBabelCastPose K[] = { P(-0.25f, 0.2f, 0.1f, 0.8f, 0.3f, 1.f, 0.3f), P(0.35f, -0.1f, 0.2f, 0.4f, 1.f, 1.f, 0.15f), P(0.15f, 0.f, 0.15f, 0.1f, 0.3f, 0.5f, 0.f) }; return K[I]; }
	case A::Strum:      { const FBabelCastPose K[] = { P(-0.1f, 0.5f, 0.15f, 0.3f, 0.4f, 1.f, 0.1f), P(0.3f, -0.5f, 0.25f, 0.2f, 0.6f, 1.f, 0.2f), P(0.15f, -0.2f, 0.15f, 0.f, 0.2f, 1.f, 0.f) }; return K[I]; }
	case A::Flick:      { const FBabelCastPose K[] = { P(-0.15f, 0.6f, 0.1f, 0.4f, 0.2f, 0.f, 0.05f), P(0.35f, -0.5f, 0.1f, 0.3f, 1.f, 0.f, 0.1f), P(0.15f, -0.25f, 0.1f, 0.f, 0.3f, 0.f, 0.f) }; return K[I]; }
	case A::FlickLeft:  return Mirror(Key(A::Flick, Phase));
	case A::Claw:       { const FBabelCastPose K[] = { P(0.1f, 0.7f, 0.6f, 0.5f, 0.f, 0.f, -0.3f), P(0.7f, -0.6f, 0.35f, 0.3f, 1.f, 0.f, 0.2f), P(0.35f, -0.3f, 0.4f, 0.f, 0.3f, 0.f, -0.1f) }; return K[I]; }
	case A::ClawLeft:   return Mirror(Key(A::Claw, Phase));
	}
	return FBabelCastPose();
}

FBabelCastPose BabelSwingPose::Evaluate(EBabelSwingArc Arc, EBabelSwingPhase Phase, float Alpha, bool bHeavy)
{
	const float A = FMath::Clamp(Alpha, 0.f, 1.f);
	FBabelCastPose Out;
	switch (Phase)
	{
	case EBabelSwingPhase::Windup:
		// Light swings coil fast (ease out); heavies take the time to load (ease in-out).
		Out = FBabelCastPose::Lerp(FBabelCastPose(), Key(Arc, Phase),
			bHeavy ? FMath::InterpEaseInOut(0.f, 1.f, A, 2.f) : FMath::InterpEaseOut(0.f, 1.f, A, 2.f));
		break;
	case EBabelSwingPhase::Release:
		Out = FBabelCastPose::Lerp(Key(Arc, EBabelSwingPhase::Release), Key(Arc, EBabelSwingPhase::Recover), FMath::InterpEaseIn(0.f, 1.f, A, 2.f));
		break;
	case EBabelSwingPhase::Recover:
		Out = FBabelCastPose::Lerp(Key(Arc, EBabelSwingPhase::Recover), FBabelCastPose(), FMath::InterpEaseInOut(0.f, 1.f, A, 2.f));
		break;
	}
	if (bHeavy)
	{
		// Heavies: deeper coil, bigger follow-through, lower stance.
		Out.Lean = Clamp1(Out.Lean * 1.3f);
		Out.Twist = Clamp1(Out.Twist * 1.25f);
		Out.Crouch = FMath::Clamp(Out.Crouch * 1.3f, 0.f, 1.f);
		Out.Stretch = Clamp1(Out.Stretch * 1.2f);
	}
	return Out;
}

float BabelSwingPose::ReleaseHold(bool bHeavy)
{
	return bHeavy ? 0.14f : 0.08f;
}
