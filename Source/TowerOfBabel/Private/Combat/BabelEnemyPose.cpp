#include "Combat/BabelEnemyPose.h"

namespace
{
	FBabelCastPose EnemyP(float Lean, float Twist, float Crouch, float ArmRaise, float Reach, float BothHands, float Stretch)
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
}

FBabelCastPose BabelEnemyPose::Key(EBabelEnemyMove Move, EBabelEnemyPosePhase Phase)
{
	using M = EBabelEnemyMove;
	const int32 I = static_cast<int32>(Phase);
	switch (Move)
	{
	case M::Strike:
		// Coil the weapon back over the shoulder, snap through across the body, hang there.
		{ const FBabelCastPose K[] = { EnemyP(-0.35f, 0.9f, 0.35f, 0.8f, 0.f, 0.5f, 0.1f), EnemyP(0.7f, -0.8f, 0.2f, 0.2f, 1.f, 0.5f, 0.25f), EnemyP(0.4f, -0.5f, 0.35f, 0.f, 0.4f, 0.f, -0.1f) }; return K[I]; }
	case M::Charge:
		// A sprinter's set: low and forward, then all of it thrown down the lane.
		{ const FBabelCastPose K[] = { EnemyP(0.6f, 0.1f, 0.7f, 0.f, 0.f, 0.f, -0.3f), EnemyP(0.9f, 0.f, 0.3f, 0.f, 0.6f, 0.f, 0.35f), EnemyP(0.5f, 0.f, 0.4f, 0.f, 0.f, 0.f, -0.15f) }; return K[I]; }
	case M::Leap:
		// Sink deep, explode upward, land in a crouch that takes a moment to stand out of.
		{ const FBabelCastPose K[] = { EnemyP(0.2f, 0.f, 0.9f, 0.4f, 0.f, 1.f, -0.5f), EnemyP(-0.2f, 0.f, 0.f, 1.f, 0.f, 1.f, 0.6f), EnemyP(0.6f, 0.f, 0.7f, 0.f, 0.f, 1.f, -0.4f) }; return K[I]; }
	case M::Nova:
		// Rise up tall, arms high, then slam everything into the ground.
		{ const FBabelCastPose K[] = { EnemyP(-0.3f, 0.f, 0.2f, 1.f, 0.f, 1.f, 0.5f), EnemyP(0.5f, 0.f, 0.8f, 0.2f, 0.f, 1.f, -0.4f), EnemyP(0.3f, 0.f, 0.5f, 0.f, 0.f, 0.5f, -0.2f) }; return K[I]; }
	case M::Vortex:
		// Wind the whole body round like a spring while the pull runs, then unwind in one turn.
		{ const FBabelCastPose K[] = { EnemyP(-0.2f, 0.6f, 0.4f, 0.6f, 0.5f, 1.f, 0.1f), EnemyP(0.4f, -0.9f, 0.5f, 0.3f, 0.f, 1.f, -0.3f), EnemyP(0.3f, -0.3f, 0.4f, 0.f, 0.f, 0.f, -0.1f) }; return K[I]; }
	case M::Barrage:
		// Arms raised to call it down, then thrown forward at you.
		{ const FBabelCastPose K[] = { EnemyP(-0.4f, 0.2f, 0.1f, 1.f, 0.f, 1.f, 0.4f), EnemyP(0.5f, 0.f, 0.3f, 0.6f, 0.8f, 1.f, 0.1f), EnemyP(0.2f, 0.f, 0.2f, 0.f, 0.f, 0.f, 0.f) }; return K[I]; }
	case M::Projectile:
		// Draw back and aim down the arm, then the kick of the release.
		{ const FBabelCastPose K[] = { EnemyP(-0.3f, 0.7f, 0.2f, 0.5f, 0.6f, 0.f, 0.05f), EnemyP(-0.2f, -0.4f, 0.1f, 0.4f, 1.f, 0.f, 0.15f), EnemyP(0.1f, -0.2f, 0.1f, 0.f, 0.2f, 0.f, 0.f) }; return K[I]; }
	case M::Blink:
		// Fold in on itself before vanishing; unfold mid-cut behind you.
		{ const FBabelCastPose K[] = { EnemyP(0.3f, 0.f, 0.8f, 0.f, 0.f, 0.f, -0.6f), EnemyP(0.8f, -0.7f, 0.2f, 0.3f, 1.f, 0.f, 0.3f), EnemyP(0.4f, -0.4f, 0.3f, 0.f, 0.3f, 0.f, -0.1f) }; return K[I]; }
	case M::Cross:
		// Both arms up to draw the lines, then brought down to fire them.
		{ const FBabelCastPose K[] = { EnemyP(-0.2f, 0.f, 0.3f, 1.f, 0.f, 1.f, 0.45f), EnemyP(0.6f, 0.f, 0.7f, 0.2f, 0.f, 1.f, -0.35f), EnemyP(0.3f, 0.f, 0.4f, 0.f, 0.f, 0.5f, -0.15f) }; return K[I]; }
	case M::Summon:
		// Arms up in a call, then a beckoning sweep.
		{ const FBabelCastPose K[] = { EnemyP(-0.3f, 0.f, 0.f, 1.f, 0.f, 1.f, 0.5f), EnemyP(0.3f, 0.f, 0.4f, 0.5f, 0.6f, 1.f, -0.1f), EnemyP(0.15f, 0.f, 0.2f, 0.f, 0.f, 0.f, 0.f) }; return K[I]; }
	}
	return FBabelCastPose();
}

FBabelCastPose BabelEnemyPose::Evaluate(EBabelEnemyMove Move, EBabelEnemyPosePhase Phase, float Alpha)
{
	const float A = FMath::Clamp(Alpha, 0.f, 1.f);
	switch (Phase)
	{
	case EBabelEnemyPosePhase::Windup:
		// Most of the coil arrives early (readable), the rest creeps in: ease out.
		return FBabelCastPose::Lerp(FBabelCastPose(), Key(Move, Phase), FMath::InterpEaseOut(0.f, 1.f, A, 2.5f));
	case EBabelEnemyPosePhase::Release:
		return FBabelCastPose::Lerp(Key(Move, EBabelEnemyPosePhase::Release), Key(Move, EBabelEnemyPosePhase::Recover), FMath::InterpEaseIn(0.f, 1.f, A, 2.f));
	case EBabelEnemyPosePhase::Recover:
		// A heavy settle: it stays open for most of the window, then pulls itself together.
		return FBabelCastPose::Lerp(Key(Move, EBabelEnemyPosePhase::Recover), FBabelCastPose(), FMath::InterpEaseIn(0.f, 1.f, A, 3.f));
	}
	return FBabelCastPose();
}

float BabelEnemyPose::ReleaseHold(EBabelEnemyMove Move)
{
	switch (Move)
	{
	case EBabelEnemyMove::Leap:
	case EBabelEnemyMove::Nova:
	case EBabelEnemyMove::Cross:
	case EBabelEnemyMove::Vortex:
		return 0.3f;
	case EBabelEnemyMove::Projectile:
	case EBabelEnemyMove::Summon:
		return 0.15f;
	default:
		return 0.22f;
	}
}

float BabelEnemyPose::Tremble(float WindupAlpha)
{
	return FMath::Clamp((WindupAlpha - 0.75f) / 0.25f, 0.f, 1.f);
}
