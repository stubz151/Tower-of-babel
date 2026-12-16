// Tower of Babel combat demo.

#include "Combat/BabelPhaseShift.h"

namespace
{
	FBabelCastPose PhaseShiftPose(float Lean, float Crouch, float ArmRaise, float BothHands, float Stretch)
	{
		FBabelCastPose P;
		P.Lean = Lean;
		P.Crouch = Crouch;
		P.ArmRaise = ArmRaise;
		P.BothHands = BothHands;
		P.Stretch = Stretch;
		return P;
	}

	float PhaseEase(float A) { return FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(A, 0.f, 1.f), 2.f); }
}

float BabelPhaseShift::BeatLength(EBabelPhaseBeat Beat, bool bFinal)
{
	const float Scale = bFinal ? 1.25f : 1.f;
	switch (Beat)
	{
	case EBabelPhaseBeat::Reel: return 0.5f * Scale;
	case EBabelPhaseBeat::Rise: return 0.8f * Scale;
	case EBabelPhaseBeat::Gather: return 1.5f * Scale;
	case EBabelPhaseBeat::Dive: return 0.3f; // the slam is always quick: it's the punctuation
	case EBabelPhaseBeat::Roar: return 0.9f * Scale;
	default: return 0.f;
	}
}

float BabelPhaseShift::BeatStart(EBabelPhaseBeat Beat, bool bFinal)
{
	float T = 0.f;
	for (uint8 B = 0; B < uint8(Beat); ++B)
	{
		T += BeatLength(static_cast<EBabelPhaseBeat>(B), bFinal);
	}
	return T;
}

float BabelPhaseShift::TotalTime(bool bFinal)
{
	return BeatStart(EBabelPhaseBeat::Done, bFinal);
}

FBabelPhaseShiftFrame BabelPhaseShift::Sample(float Time, bool bFinal)
{
	FBabelPhaseShiftFrame F;
	EBabelPhaseBeat Beat = EBabelPhaseBeat::Done;
	for (uint8 B = 0; B < uint8(EBabelPhaseBeat::Done); ++B)
	{
		const EBabelPhaseBeat Candidate = static_cast<EBabelPhaseBeat>(B);
		if (Time < BeatStart(Candidate, bFinal) + BeatLength(Candidate, bFinal))
		{
			Beat = Candidate;
			break;
		}
	}
	F.Beat = Beat;
	if (Beat == EBabelPhaseBeat::Done)
	{
		return F;
	}
	const float A = FMath::Clamp((Time - BeatStart(Beat, bFinal)) / FMath::Max(0.01f, BeatLength(Beat, bFinal)), 0.f, 1.f);
	F.BeatAlpha = A;
	const float Hang = bFinal ? 220.f : 170.f;

	switch (Beat)
	{
	case EBabelPhaseBeat::Reel:
		// Rocked back on its heels, arms thrown up.
		F.Pose = PhaseShiftPose(-0.8f * FMath::Sin(A * PI * 0.5f), 0.3f, 0.5f, 0.f, -0.2f);
		F.Glow = 0.3f * A;
		break;
	case EBabelPhaseBeat::Rise:
		F.Lift = Hang * PhaseEase(A);
		F.SpinRate = 180.f * A;
		F.Pose = FBabelCastPose::Lerp(PhaseShiftPose(-0.8f, 0.3f, 0.5f, 0.f, -0.2f), PhaseShiftPose(-0.2f, 0.f, 1.f, 1.f, 0.6f), PhaseEase(A));
		F.Glow = FMath::Lerp(0.3f, 1.f, A);
		break;
	case EBabelPhaseBeat::Gather:
		// Hangs, breathing, arms wide; the turn slows to a stop before the dive.
		F.Lift = Hang + 10.f * FMath::Sin(A * PI * 4.f);
		F.SpinRate = 180.f * (1.f - A);
		F.Pose = PhaseShiftPose(-0.2f, 0.f, 1.f, 1.f, 0.6f + 0.1f * FMath::Sin(A * PI * 6.f));
		F.Glow = 1.f;
		break;
	case EBabelPhaseBeat::Dive:
		// Fold and drop: fast in, a hard stop.
		F.Lift = Hang * (1.f - A * A);
		F.Pose = FBabelCastPose::Lerp(PhaseShiftPose(-0.2f, 0.f, 1.f, 1.f, 0.6f), PhaseShiftPose(0.9f, 1.f, 0.f, 1.f, -0.6f), A);
		F.Glow = 1.f;
		break;
	case EBabelPhaseBeat::Roar:
		// Straighten from the crouch into the roar: chest out, head back, arms wide.
		F.Pose = FBabelCastPose::Lerp(PhaseShiftPose(0.9f, 1.f, 0.f, 1.f, -0.6f), PhaseShiftPose(-0.6f, 0.f, 0.7f, 1.f, 0.4f),
			PhaseEase(FMath::Min(1.f, A * 2.5f)));
		F.Glow = 1.f - A;
		break;
	default:
		break;
	}
	return F;
}

int32 BabelPhaseShift::RingCount(bool bFinal)
{
	return bFinal ? 4 : 3;
}

float BabelPhaseShift::DiveRadius(bool bFinal)
{
	return bFinal ? 300.f : 260.f;
}

void BabelPhaseShift::Ring(int32 Index, bool bFinal, float& OutInner, float& OutOuter, float& OutLandAt)
{
	// Bands 200 wide with 110 of floor between them, starting just outside the dive: step into a gap and the dive
	// misses you too. They land one after another, inside out, through Gather.
	const float First = DiveRadius(bFinal) + 110.f;
	OutInner = First + Index * 310.f;
	OutOuter = OutInner + 200.f;
	const float Start = BeatStart(EBabelPhaseBeat::Gather, bFinal);
	const float Span = BeatLength(EBabelPhaseBeat::Gather, bFinal);
	OutLandAt = Start + Span * (0.35f + 0.6f * Index / FMath::Max(1, RingCount(bFinal) - 1));
}

FLinearColor BabelPhaseShift::PhaseGlow(int32 NewPhase, int32 PhaseCount)
{
	// Gold for the middle of the fight, white-hot for the last.
	const bool bLast = NewPhase >= PhaseCount - 1;
	return bLast ? FLinearColor(1.f, 0.97f, 0.9f) : FLinearColor(1.f, 0.72f, 0.25f);
}
