#include "Audio/BabelSynth.h"

namespace
{
	/** Builds a sound additively into a float buffer. */
	struct FVoice
	{
		TArray<float> Buf;
		FRandomStream Rng;

		FVoice(float Seconds, int32 Seed) : Rng(Seed)
		{
			Buf.SetNumZeroed(FMath::Max(1, FMath::RoundToInt(Seconds * BabelSynth::SampleRate)));
		}

		int32 Num() const { return Buf.Num(); }

		/** Exponential decay envelope with a short linear attack. */
		static float Env(float T, float Attack, float Decay)
		{
			if (T < Attack)
			{
				return Attack > 0.f ? T / Attack : 1.f;
			}
			return FMath::Exp(-(T - Attack) / FMath::Max(0.001f, Decay));
		}

		/** A sine whose pitch glides exponentially from F0 to F1. Kicks, thumps, zaps. */
		void Sweep(float Start, float Len, float F0, float F1, float Gain, float Attack, float Decay)
		{
			const int32 S0 = FMath::RoundToInt(Start * BabelSynth::SampleRate);
			const int32 N = FMath::RoundToInt(Len * BabelSynth::SampleRate);
			float Phase = 0.f;
			for (int32 i = 0; i < N && S0 + i < Buf.Num(); ++i)
			{
				const float T = static_cast<float>(i) / BabelSynth::SampleRate;
				const float F = F0 * FMath::Pow(F1 / F0, FMath::Clamp(T / Len, 0.f, 1.f));
				Phase += 2.f * PI * F / BabelSynth::SampleRate;
				Buf[S0 + i] += Gain * FMath::Sin(Phase) * Env(T, Attack, Decay);
			}
		}

		/**
		 * Filtered noise. Cutoff glides from C0 to C1 (Hz) through a one-pole low-pass;
		 * bHigh subtracts the low-pass to get a hiss (whooshes, cloth, sizzles).
		 */
		void Noise(float Start, float Len, float C0, float C1, float Gain, float Attack, float Decay, bool bHigh)
		{
			const int32 S0 = FMath::RoundToInt(Start * BabelSynth::SampleRate);
			const int32 N = FMath::RoundToInt(Len * BabelSynth::SampleRate);
			float Low = 0.f;
			for (int32 i = 0; i < N && S0 + i < Buf.Num(); ++i)
			{
				const float T = static_cast<float>(i) / BabelSynth::SampleRate;
				const float Cut = FMath::Lerp(C0, C1, FMath::Clamp(T / Len, 0.f, 1.f));
				const float A = 1.f - FMath::Exp(-2.f * PI * Cut / BabelSynth::SampleRate);
				const float White = Rng.FRandRange(-1.f, 1.f);
				Low += A * (White - Low);
				const float Out = bHigh ? (White - Low) : Low * 2.f;
				Buf[S0 + i] += Gain * Out * Env(T, Attack, Decay);
			}
		}

		/** Inharmonic partials: steel, bells, glyph chimes. */
		void Ring(float Start, float Len, float Base, const TArray<float>& Ratios, float Gain, float Decay)
		{
			for (int32 k = 0; k < Ratios.Num(); ++k)
			{
				Sweep(Start, Len, Base * Ratios[k], Base * Ratios[k] * 0.995f, Gain / (1.f + k * 0.6f), 0.002f, Decay / (1.f + k * 0.3f));
			}
		}

		/** A swell: rises then falls (wind-ups, spawns, telegraphs). */
		void Swell(float Start, float Len, float F0, float F1, float Gain)
		{
			const int32 S0 = FMath::RoundToInt(Start * BabelSynth::SampleRate);
			const int32 N = FMath::RoundToInt(Len * BabelSynth::SampleRate);
			float Phase = 0.f;
			for (int32 i = 0; i < N && S0 + i < Buf.Num(); ++i)
			{
				const float U = static_cast<float>(i) / FMath::Max(1, N);
				const float F = FMath::Lerp(F0, F1, U);
				Phase += 2.f * PI * F / BabelSynth::SampleRate;
				Buf[S0 + i] += Gain * FMath::Sin(Phase) * FMath::Sin(U * PI);
			}
		}

		TArray<int16> Finish(float Headroom = 0.9f) const
		{
			float Peak = 0.f;
			for (float V : Buf)
			{
				Peak = FMath::Max(Peak, FMath::Abs(V));
			}
			const float Scale = Peak > 1e-4f ? Headroom / Peak : 0.f;
			TArray<int16> Out;
			Out.SetNumUninitialized(Buf.Num());
			// Soft-clip after normalising, and fade the last 5 ms so nothing clicks.
			const int32 Fade = FMath::Min(Buf.Num(), BabelSynth::SampleRate / 200);
			for (int32 i = 0; i < Buf.Num(); ++i)
			{
				float V = FMath::Clamp(Buf[i] * Scale, -1.f, 1.f);
				V = V * (1.5f - 0.5f * V * V); // cubic soft clip, still <= 1
				if (i >= Buf.Num() - Fade)
				{
					V *= static_cast<float>(Buf.Num() - i) / Fade;
				}
				Out[i] = static_cast<int16>(FMath::Clamp(V * 32767.f, -32767.f, 32767.f) * Headroom);
			}
			return Out;
		}
	};
}

namespace BabelSynth
{
	float Duration(EBabelSoundCue Cue)
	{
		using C = EBabelSoundCue;
		switch (Cue)
		{
		case C::Footstep:            return 0.12f;
		case C::FootstepHeavy:       return 0.22f;
		case C::Land:                return 0.3f;
		case C::DodgeRoll:           return 0.4f;
		case C::DodgeStep:           return 0.22f;
		case C::SprintStart:         return 0.3f;
		case C::SwingLight:          return 0.2f;
		case C::SwingHeavy:          return 0.38f;
		case C::WindupHeavy:         return 0.5f;
		case C::SkillCast:           return 0.5f;
		case C::BuffCast:            return 0.7f;
		case C::ProjectileFire:      return 0.25f;
		case C::HitPhysical:         return 0.22f;
		case C::HitCrushing:         return 0.4f;
		case C::HitMystical:         return 0.45f;
		case C::CritSting:           return 0.5f;
		case C::Block:               return 0.35f;
		case C::Parry:               return 0.9f;
		case C::GuardBreak:          return 0.7f;
		case C::Stagger:             return 0.4f;
		case C::PerfectDodge:        return 0.9f;
		case C::PlayerHurt:          return 0.3f;
		case C::EnemyDeath:          return 0.7f;
		case C::Explosion:           return 0.9f;
		case C::TelegraphDanger:     return 0.3f;
		case C::TelegraphUnblockable:return 0.5f;
		case C::SpawnRise:           return 0.9f;
		case C::WaveStart:           return 1.2f;
		case C::WaveClear:           return 1.4f;
		case C::RewardPick:          return 0.35f;
		case C::DiceRoll:            return 0.6f;
		case C::Heartbeat:           return 0.45f;
		case C::EnemyGrowl:          return 0.6f;
		case C::TelegraphNow:        return 0.18f;
		case C::ChargeRumble:        return 0.8f;
		case C::LeapWhoosh:          return 0.45f;
		case C::GroundSlam:          return 0.85f;
		case C::VortexPull:          return 1.2f;
		case C::BlinkOut:            return 0.3f;
		case C::BlinkIn:             return 0.25f;
		case C::SummonChant:         return 1.1f;
		case C::ExhaustedBreath:     return 0.7f;
		case C::BossDescend:         return 2.4f;
		case C::BossRoar:            return 1.6f;
		case C::DecreeToll:          return 2.f;
		case C::EmberIgnite:         return 0.6f;
		case C::BeamCharge:          return 1.3f;
		case C::RootsCreak:          return 0.6f;
		case C::GoldCoins:           return 0.4f;
		case C::LevelUp:             return 1.1f;
		case C::ShopBuy:             return 0.45f;
		case C::StairStep:           return 0.5f;
		case C::VoiceMurmur:         return 0.55f;
		case C::MenuMove:            return 0.1f;
		default:                     return 0.f;
		}
	}

	TArray<int16> Render(EBabelSoundCue Cue, int32 Seed)
	{
		const float Len = Duration(Cue);
		if (Len <= 0.f)
		{
			return TArray<int16>();
		}
		FVoice V(Len, Seed * 7919 + static_cast<int32>(Cue) * 104729);
		// Small per-seed detune so variations differ.
		const float D = 1.f + V.Rng.FRandRange(-0.06f, 0.06f);
		using C = EBabelSoundCue;
		switch (Cue)
		{
		case C::Footstep:
			// Grit under a boot: a soft low tap and a little scuff.
			V.Sweep(0.f, 0.1f, 140.f * D, 70.f, 0.7f, 0.002f, 0.025f);
			V.Noise(0.f, 0.1f, 2500.f, 900.f, 0.35f, 0.003f, 0.03f, false);
			break;
		case C::FootstepHeavy:
			V.Sweep(0.f, 0.2f, 90.f * D, 40.f, 1.f, 0.003f, 0.06f);
			V.Noise(0.f, 0.15f, 1200.f, 300.f, 0.5f, 0.004f, 0.05f, false);
			break;
		case C::Land:
			V.Sweep(0.f, 0.28f, 110.f * D, 45.f, 1.f, 0.002f, 0.08f);
			V.Noise(0.f, 0.25f, 3000.f, 500.f, 0.5f, 0.002f, 0.06f, false);
			break;
		case C::DodgeRoll:
			// Cloth and armor tumbling: a hiss that swells and fades, with a body thud near the end.
			V.Noise(0.f, 0.38f, 1500.f, 5000.f, 0.6f, 0.12f, 0.12f, true);
			V.Sweep(0.26f, 0.12f, 120.f * D, 60.f, 0.5f, 0.003f, 0.04f);
			break;
		case C::DodgeStep:
			V.Noise(0.f, 0.2f, 2500.f, 6000.f, 0.6f, 0.05f, 0.06f, true);
			break;
		case C::SprintStart:
			V.Noise(0.f, 0.28f, 800.f, 4000.f, 0.5f, 0.08f, 0.1f, true);
			V.Sweep(0.f, 0.1f, 130.f * D, 70.f, 0.4f, 0.002f, 0.03f);
			break;
		case C::SwingLight:
			// Blade through air: a fast high whoosh.
			V.Noise(0.f, 0.19f, 2000.f * D, 7000.f, 0.8f, 0.06f, 0.05f, true);
			break;
		case C::SwingHeavy:
			// A big weapon: lower, longer, with weight behind it.
			V.Noise(0.f, 0.36f, 600.f * D, 3500.f, 0.9f, 0.15f, 0.1f, true);
			V.Sweep(0.05f, 0.3f, 90.f, 55.f, 0.3f, 0.1f, 0.12f);
			break;
		case C::WindupHeavy:
			// Leather and wood creaking under tension: a rising buzz.
			V.Swell(0.f, 0.48f, 70.f * D, 140.f * D, 0.5f);
			V.Noise(0.f, 0.48f, 300.f, 1200.f, 0.25f, 0.3f, 0.2f, false);
			break;
		case C::SkillCast:
			V.Swell(0.f, 0.45f, 300.f * D, 900.f * D, 0.6f);
			V.Noise(0.f, 0.45f, 1000.f, 6000.f, 0.35f, 0.1f, 0.15f, true);
			break;
		case C::BuffCast:
			// A rising chord: you got stronger.
			V.Swell(0.f, 0.65f, 220.f * D, 330.f * D, 0.4f);
			V.Swell(0.05f, 0.6f, 277.f * D, 415.f * D, 0.35f);
			V.Swell(0.1f, 0.55f, 330.f * D, 494.f * D, 0.3f);
			break;
		case C::ProjectileFire:
			V.Sweep(0.f, 0.22f, 900.f * D, 300.f, 0.5f, 0.002f, 0.06f);
			V.Noise(0.f, 0.2f, 3000.f, 1500.f, 0.4f, 0.002f, 0.05f, true);
			break;
		case C::HitPhysical:
			// Flesh and cloth: a crack of noise on a short thump.
			V.Noise(0.f, 0.08f, 6000.f, 2000.f, 0.9f, 0.001f, 0.02f, false);
			V.Sweep(0.f, 0.2f, 180.f * D, 60.f, 1.f, 0.001f, 0.05f);
			break;
		case C::HitCrushing:
			// Bone-deep: a lower thump that lingers, with grit.
			V.Sweep(0.f, 0.38f, 110.f * D, 35.f, 1.f, 0.001f, 0.1f);
			V.Noise(0.f, 0.15f, 2500.f, 400.f, 0.7f, 0.001f, 0.04f, false);
			break;
		case C::HitMystical:
			// A zap: falling chirp over a shimmer.
			V.Sweep(0.f, 0.3f, 1800.f * D, 200.f, 0.6f, 0.001f, 0.08f);
			V.Ring(0.f, 0.44f, 520.f * D, { 1.f, 2.76f, 5.4f }, 0.35f, 0.15f);
			V.Sweep(0.f, 0.15f, 160.f, 70.f, 0.6f, 0.001f, 0.04f);
			break;
		case C::CritSting:
			// A bright double "ting" that says: that one counted.
			V.Ring(0.f, 0.48f, 1320.f * D, { 1.f, 2.01f, 3.03f }, 0.6f, 0.12f);
			V.Ring(0.06f, 0.42f, 1760.f * D, { 1.f, 2.01f }, 0.5f, 0.12f);
			break;
		case C::Block:
			// Steel on steel or wood: a dull clank.
			V.Ring(0.f, 0.33f, 380.f * D, { 1.f, 1.47f, 2.09f, 2.56f }, 0.6f, 0.07f);
			V.Noise(0.f, 0.05f, 5000.f, 2000.f, 0.6f, 0.001f, 0.012f, false);
			break;
		case C::Parry:
			// The money shot: a long bright ring with a hard transient.
			V.Noise(0.f, 0.04f, 8000.f, 4000.f, 1.f, 0.0005f, 0.008f, false);
			V.Ring(0.f, 0.88f, 880.f * D, { 1.f, 2.32f, 4.25f, 6.63f }, 0.8f, 0.35f);
			break;
		case C::GuardBreak:
			V.Ring(0.f, 0.5f, 300.f * D, { 1.f, 1.41f, 2.2f }, 0.6f, 0.12f);
			V.Sweep(0.f, 0.6f, 140.f, 30.f, 1.f, 0.001f, 0.2f);
			V.Noise(0.f, 0.3f, 4000.f, 300.f, 0.6f, 0.001f, 0.08f, false);
			break;
		case C::Stagger:
			// Off balance: a wobbling low groan.
			V.Sweep(0.f, 0.38f, 200.f * D, 90.f, 0.7f, 0.01f, 0.12f);
			V.Sweep(0.02f, 0.36f, 206.f * D, 92.f, 0.5f, 0.01f, 0.12f);
			break;
		case C::PerfectDodge:
			// Time slows: a reversed swell into a glassy chime.
			V.Swell(0.f, 0.35f, 2000.f, 400.f, 0.4f);
			V.Ring(0.25f, 0.64f, 1046.f, { 1.f, 1.5f, 2.f, 3.f }, 0.6f, 0.3f);
			break;
		case C::PlayerHurt:
			V.Sweep(0.f, 0.28f, 300.f * D, 120.f, 0.7f, 0.001f, 0.07f);
			V.Noise(0.f, 0.2f, 1500.f, 400.f, 0.5f, 0.001f, 0.05f, false);
			break;
		case C::EnemyDeath:
			// Kiln clay crumbling: a falling thump and a long gritty tail.
			V.Sweep(0.f, 0.5f, 160.f * D, 40.f, 0.9f, 0.002f, 0.15f);
			V.Noise(0.05f, 0.6f, 1800.f, 200.f, 0.6f, 0.02f, 0.2f, false);
			break;
		case C::Explosion:
			V.Sweep(0.f, 0.85f, 80.f * D, 25.f, 1.f, 0.001f, 0.25f);
			V.Noise(0.f, 0.85f, 5000.f, 200.f, 0.9f, 0.001f, 0.2f, false);
			break;
		case C::TelegraphDanger:
			// A short warning tick-tock: "something's coming here".
			V.Sweep(0.f, 0.12f, 660.f * D, 620.f, 0.6f, 0.002f, 0.04f);
			V.Sweep(0.14f, 0.12f, 520.f * D, 490.f, 0.5f, 0.002f, 0.04f);
			break;
		case C::TelegraphUnblockable:
			// Lower and more urgent, a rising horn: don't block this, move.
			V.Swell(0.f, 0.48f, 180.f * D, 260.f * D, 0.7f);
			V.Swell(0.f, 0.48f, 270.f * D, 390.f * D, 0.4f);
			break;
		case C::SpawnRise:
			// Something climbing out of the floor.
			V.Noise(0.f, 0.85f, 200.f, 2500.f, 0.6f, 0.5f, 0.2f, false);
			V.Swell(0.f, 0.85f, 55.f * D, 110.f * D, 0.6f);
			break;
		case C::WaveStart:
			// A low war drum, twice.
			V.Sweep(0.f, 0.5f, 70.f, 45.f, 1.f, 0.002f, 0.18f);
			V.Sweep(0.45f, 0.7f, 70.f, 40.f, 1.f, 0.002f, 0.25f);
			V.Noise(0.f, 0.2f, 1500.f, 300.f, 0.4f, 0.001f, 0.05f, false);
			break;
		case C::WaveClear:
			// A gong: the floor falls quiet.
			V.Ring(0.f, 1.38f, 196.f, { 1.f, 1.52f, 2.41f, 3.17f, 4.53f }, 0.8f, 0.6f);
			break;
		case C::RewardPick:
			V.Ring(0.f, 0.33f, 784.f * D, { 1.f, 2.f, 3.f }, 0.6f, 0.1f);
			V.Ring(0.08f, 0.25f, 1175.f * D, { 1.f, 2.f }, 0.5f, 0.08f);
			break;
		case C::DiceRoll:
		{
			// Bone dice tumbling: a run of decaying clicks.
			float T = 0.f;
			float Gap = 0.04f;
			for (int32 k = 0; k < 9 && T < 0.55f; ++k)
			{
				V.Noise(T, 0.03f, 7000.f, 3000.f, 0.8f - k * 0.06f, 0.0005f, 0.006f, false);
				V.Ring(T, 0.04f, 2400.f + V.Rng.FRandRange(-300.f, 300.f), { 1.f, 2.7f }, 0.3f, 0.01f);
				T += Gap;
				Gap *= 1.2f + V.Rng.FRandRange(0.f, 0.2f);
			}
			break;
		}
		case C::Heartbeat:
			// Lub-dub.
			V.Sweep(0.f, 0.15f, 60.f, 40.f, 1.f, 0.005f, 0.05f);
			V.Sweep(0.18f, 0.2f, 55.f, 38.f, 0.8f, 0.005f, 0.06f);
			break;

		// ---- Enemy attacks ----
		case C::EnemyGrowl:
			// A chest-deep rasp rising into the effort: two detuned swells and breathy noise.
			V.Swell(0.f, 0.58f, 85.f * D, 125.f * D, 0.6f);
			V.Swell(0.f, 0.58f, 88.f * D, 131.f * D, 0.45f);
			V.Noise(0.f, 0.58f, 400.f, 1400.f, 0.35f, 0.25f, 0.2f, false);
			break;
		case C::TelegraphNow:
			// A sharp high click with a short ring: the timing cue for the dodge.
			V.Noise(0.f, 0.02f, 9000.f, 6000.f, 0.7f, 0.0005f, 0.005f, false);
			V.Ring(0.f, 0.17f, 1568.f, { 1.f, 2.4f }, 0.6f, 0.05f);
			break;
		case C::ChargeRumble:
			// Feet hammering the floor: a fast run of low thumps over a building roar.
			for (int32 k = 0; k < 7; ++k)
			{
				V.Sweep(0.02f + k * 0.1f, 0.1f, 95.f * D, 50.f, 0.7f, 0.002f, 0.03f);
			}
			V.Noise(0.f, 0.78f, 200.f, 900.f, 0.6f, 0.3f, 0.3f, false);
			break;
		case C::LeapWhoosh:
			// A body pushing off and tearing through air.
			V.Sweep(0.f, 0.12f, 120.f * D, 60.f, 0.6f, 0.002f, 0.04f);
			V.Noise(0.03f, 0.4f, 600.f, 4500.f, 0.7f, 0.15f, 0.12f, true);
			break;
		case C::GroundSlam:
			// Stone breaking: deep impact, a crack, and debris settling.
			V.Sweep(0.f, 0.8f, 75.f * D, 28.f, 1.f, 0.001f, 0.22f);
			V.Noise(0.f, 0.06f, 7000.f, 2500.f, 0.8f, 0.0005f, 0.015f, false);
			V.Noise(0.05f, 0.75f, 2200.f, 250.f, 0.5f, 0.02f, 0.25f, false);
			break;
		case C::VortexPull:
			// Air dragged inward: a rising, tightening hiss with a growing sub.
			V.Noise(0.f, 1.18f, 300.f, 6000.f, 0.6f, 0.9f, 0.2f, true);
			V.Swell(0.f, 1.18f, 40.f * D, 90.f * D, 0.6f);
			break;
		case C::BlinkOut:
			// Sucked out of the world: a fast upward zip.
			V.Sweep(0.f, 0.28f, 300.f * D, 2400.f, 0.6f, 0.002f, 0.1f);
			V.Noise(0.f, 0.25f, 3000.f, 8000.f, 0.4f, 0.01f, 0.06f, true);
			break;
		case C::BlinkIn:
			// Dropped back in: a downward zip into a soft thump.
			V.Sweep(0.f, 0.15f, 2400.f * D, 300.f, 0.5f, 0.002f, 0.05f);
			V.Sweep(0.1f, 0.14f, 120.f, 60.f, 0.6f, 0.002f, 0.04f);
			break;
		case C::SummonChant:
			// A low drone in fifths with a breathy choir on top.
			V.Swell(0.f, 1.08f, 110.f * D, 110.f * D, 0.5f);
			V.Swell(0.f, 1.08f, 165.f * D, 165.f * D, 0.35f);
			V.Swell(0.15f, 0.9f, 330.f * D, 349.f * D, 0.2f);
			V.Noise(0.f, 1.08f, 800.f, 1600.f, 0.15f, 0.4f, 0.4f, false);
			break;
		case C::ExhaustedBreath:
			// A heavy out-breath: the opening is here.
			V.Noise(0.f, 0.68f, 1200.f * D, 500.f, 0.7f, 0.08f, 0.25f, false);
			V.Swell(0.f, 0.5f, 95.f * D, 75.f * D, 0.2f);
			break;

		// ---- Bosses ----
		case C::BossDescend:
			// The floor of the world shifting: a huge sub swell, a choir chord and a final bell.
			V.Swell(0.f, 2.f, 30.f, 55.f, 0.9f);
			V.Swell(0.3f, 1.8f, 196.f, 196.f, 0.3f);
			V.Swell(0.4f, 1.7f, 247.f, 247.f, 0.25f);
			V.Swell(0.5f, 1.6f, 294.f, 294.f, 0.25f);
			V.Ring(1.6f, 0.78f, 98.f, { 1.f, 2.f, 2.76f, 5.4f }, 0.7f, 0.5f);
			break;
		case C::BossRoar:
			// Not an animal: a tearing chord of stone and brass.
			V.Swell(0.f, 1.55f, 70.f * D, 55.f * D, 0.7f);
			V.Swell(0.f, 1.55f, 105.f * D, 82.f * D, 0.5f);
			V.Swell(0.f, 1.55f, 140.f * D, 110.f * D, 0.35f);
			V.Noise(0.f, 1.55f, 600.f, 200.f, 0.5f, 0.1f, 0.5f, false);
			break;

		// ---- Floors and the run ----
		case C::DecreeToll:
			// One great bell: the Architect clearing its throat.
			V.Ring(0.f, 1.98f, 110.f, { 1.f, 2.f, 2.4f, 3.f, 4.2f, 5.4f }, 0.9f, 0.8f);
			V.Sweep(0.f, 0.3f, 80.f, 50.f, 0.5f, 0.001f, 0.1f);
			break;
		case C::EmberIgnite:
			// A whump of catching fire, then crackle.
			V.Sweep(0.f, 0.25f, 140.f * D, 60.f, 0.7f, 0.01f, 0.08f);
			V.Noise(0.f, 0.58f, 1500.f, 4000.f, 0.5f, 0.05f, 0.2f, false);
			for (int32 k = 0; k < 6; ++k)
			{
				V.Noise(0.15f + V.Rng.FRandRange(0.f, 0.38f), 0.02f, 6000.f, 4000.f, 0.35f, 0.0005f, 0.006f, false);
			}
			break;
		case C::BeamCharge:
			// Light gathering: a bright rising tone that thickens, then a shimmer.
			V.Swell(0.f, 1.28f, 440.f * D, 880.f * D, 0.5f);
			V.Swell(0.f, 1.28f, 660.f * D, 1320.f * D, 0.3f);
			V.Ring(0.9f, 0.38f, 1760.f, { 1.f, 1.5f, 2.f }, 0.35f, 0.15f);
			break;
		case C::RootsCreak:
			// Wood straining: slow detuned groans.
			V.Swell(0.f, 0.58f, 60.f * D, 48.f * D, 0.6f);
			V.Swell(0.05f, 0.5f, 63.f * D, 50.f * D, 0.5f);
			V.Noise(0.f, 0.58f, 300.f, 700.f, 0.3f, 0.1f, 0.2f, false);
			break;
		case C::GoldCoins:
			// A few coins landing on each other.
			for (int32 k = 0; k < 4; ++k)
			{
				V.Ring(k * 0.07f + V.Rng.FRandRange(0.f, 0.02f), 0.12f, 2600.f + V.Rng.FRandRange(-400.f, 400.f), { 1.f, 2.65f, 4.1f }, 0.5f, 0.04f);
			}
			break;
		case C::LevelUp:
			// A rising arpeggio into a held chord: you grew.
			V.Ring(0.f, 0.3f, 392.f, { 1.f, 2.f }, 0.5f, 0.12f);
			V.Ring(0.12f, 0.3f, 494.f, { 1.f, 2.f }, 0.5f, 0.12f);
			V.Ring(0.24f, 0.3f, 587.f, { 1.f, 2.f }, 0.5f, 0.12f);
			V.Swell(0.36f, 0.72f, 784.f, 784.f, 0.35f);
			V.Swell(0.36f, 0.72f, 988.f, 988.f, 0.25f);
			break;
		case C::ShopBuy:
			// A purse dropped on the counter and a chime.
			V.Noise(0.f, 0.12f, 2500.f, 800.f, 0.6f, 0.002f, 0.04f, false);
			V.Ring(0.08f, 0.35f, 1046.f * D, { 1.f, 2.f, 3.f }, 0.5f, 0.1f);
			break;
		case C::StairStep:
			// Stone steps under you, going up.
			V.Sweep(0.f, 0.1f, 150.f, 80.f, 0.6f, 0.002f, 0.03f);
			V.Sweep(0.16f, 0.1f, 165.f, 88.f, 0.6f, 0.002f, 0.03f);
			V.Sweep(0.32f, 0.1f, 180.f, 96.f, 0.6f, 0.002f, 0.03f);
			break;
		case C::VoiceMurmur:
			// Wordless speech-shaped blips, so a line has a sound.
			for (int32 k = 0; k < 5; ++k)
			{
				const float F = (180.f + V.Rng.FRandRange(-30.f, 60.f)) * D;
				V.Swell(k * 0.1f, 0.09f, F, F * V.Rng.FRandRange(0.9f, 1.15f), 0.4f);
			}
			break;
		case C::MenuMove:
			V.Noise(0.f, 0.03f, 6000.f, 3000.f, 0.5f, 0.0005f, 0.008f, false);
			V.Ring(0.f, 0.09f, 1200.f * D, { 1.f }, 0.4f, 0.03f);
			break;
		default:
			break;
		}
		// A whisper of seeded room tone under everything: no two variations are bit-identical.
		V.Noise(0.f, Len, 3000.f, 3000.f, 0.008f, 0.001f, Len, false);
		return V.Finish();
	}

	float Peak(const TArray<int16>& Samples)
	{
		int32 P = 0;
		for (int16 S : Samples)
		{
			P = FMath::Max(P, FMath::Abs(static_cast<int32>(S)));
		}
		return P / 32767.f;
	}
}
