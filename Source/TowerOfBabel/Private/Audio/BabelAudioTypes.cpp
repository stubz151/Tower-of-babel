#include "Audio/BabelAudioTypes.h"

UBabelSoundSet::UBabelSoundSet()
{
}

namespace BabelAudio
{
	FBabelSoundCueDef DefaultCueDef(EBabelSoundCue Cue)
	{
		FBabelSoundCueDef D;
		using C = EBabelSoundCue;
		switch (Cue)
		{
		case C::Footstep:
			D.Volume = 0.35f; D.PitchMin = 0.9f; D.PitchMax = 1.1f; D.MinInterval = 0.08f; D.MaxVoices = 6; break;
		case C::FootstepHeavy:
			D.Volume = 0.55f; D.PitchMin = 0.85f; D.PitchMax = 1.0f; D.MinInterval = 0.1f; D.MaxVoices = 4; break;
		case C::Land:
			D.Volume = 0.6f; D.MaxVoices = 3; break;
		case C::DodgeRoll:
		case C::DodgeStep:
			D.Volume = 0.55f; D.MaxVoices = 3; break;
		case C::SprintStart:
			D.Volume = 0.4f; D.MinInterval = 0.5f; break;
		case C::SwingLight:
			D.Volume = 0.5f; D.PitchMin = 0.95f; D.PitchMax = 1.15f; D.MaxVoices = 5; break;
		case C::SwingHeavy:
			D.Volume = 0.75f; D.PitchMin = 0.85f; D.PitchMax = 1.0f; break;
		case C::WindupHeavy:
			D.Volume = 0.5f; D.MaxVoices = 2; D.VoiceWindow = 0.5f; break;
		case C::SkillCast:
		case C::BuffCast:
			D.Volume = 0.7f; D.MaxVoices = 3; break;
		case C::ProjectileFire:
			D.Volume = 0.45f; D.MinInterval = 0.05f; D.MaxVoices = 4; break;
		case C::HitPhysical:
		case C::HitCrushing:
		case C::HitMystical:
			D.Volume = 0.85f; D.MinInterval = 0.02f; D.MaxVoices = 5; break;
		case C::CritSting:
			D.Volume = 0.8f; D.b2D = true; D.MinInterval = 0.08f; D.MaxVoices = 2; D.DuckMusic = 0.25f; break;
		case C::Block:
			D.Volume = 0.8f; D.MaxVoices = 3; break;
		case C::Parry:
			D.Volume = 1.f; D.PitchMin = 0.98f; D.PitchMax = 1.04f; D.MaxVoices = 2; D.DuckMusic = 0.5f; break;
		case C::GuardBreak:
			D.Volume = 1.f; D.MaxVoices = 2; D.DuckMusic = 0.4f; break;
		case C::Stagger:
			D.Volume = 0.7f; D.MaxVoices = 3; break;
		case C::PerfectDodge:
			D.Volume = 0.9f; D.b2D = true; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MinInterval = 0.3f; D.MaxVoices = 1; D.DuckMusic = 0.6f; break;
		case C::PlayerHurt:
			D.Volume = 0.8f; D.b2D = true; D.MinInterval = 0.1f; D.MaxVoices = 2; D.DuckMusic = 0.2f; break;
		case C::EnemyDeath:
			D.Volume = 0.7f; D.MaxVoices = 3; break;
		case C::Explosion:
			D.Volume = 1.f; D.PitchMin = 0.85f; D.PitchMax = 1.05f; D.MaxVoices = 3; D.DuckMusic = 0.3f; break;
		case C::TelegraphDanger:
			D.Volume = 0.45f; D.MinInterval = 0.08f; D.MaxVoices = 3; D.VoiceWindow = 0.4f; break;
		case C::TelegraphUnblockable:
			D.Volume = 0.65f; D.MinInterval = 0.12f; D.MaxVoices = 2; D.VoiceWindow = 0.4f; break;
		case C::SpawnRise:
			D.Volume = 0.5f; D.MaxVoices = 3; D.VoiceWindow = 0.5f; break;
		case C::WaveStart:
		case C::WaveClear:
			D.Volume = 0.8f; D.b2D = true; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MinInterval = 1.f; D.MaxVoices = 1; D.DuckMusic = 0.3f; break;
		case C::RewardPick:
		case C::DiceRoll:
			D.Volume = 0.6f; D.b2D = true; D.MaxVoices = 2; break;
		case C::Heartbeat:
			D.Volume = 0.7f; D.b2D = true; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MinInterval = 0.25f; D.MaxVoices = 1; break;
		// Enemy attacks: loud enough to read a fight by ear, limited so a crowd doesn't turn to mush.
		case C::EnemyGrowl:
			D.Volume = 0.55f; D.PitchMin = 0.9f; D.PitchMax = 1.08f; D.MinInterval = 0.1f; D.MaxVoices = 2; D.VoiceWindow = 0.6f; break;
		case C::TelegraphNow:
			D.Volume = 0.5f; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MinInterval = 0.06f; D.MaxVoices = 2; D.VoiceWindow = 0.3f; break;
		case C::ChargeRumble:
			D.Volume = 0.75f; D.PitchMin = 0.9f; D.PitchMax = 1.f; D.MaxVoices = 2; D.VoiceWindow = 0.6f; break;
		case C::LeapWhoosh:
			D.Volume = 0.6f; D.MaxVoices = 2; break;
		case C::GroundSlam:
			D.Volume = 0.95f; D.PitchMin = 0.85f; D.PitchMax = 1.f; D.MaxVoices = 2; D.VoiceWindow = 0.4f; D.DuckMusic = 0.25f; break;
		case C::VortexPull:
			D.Volume = 0.7f; D.MaxVoices = 1; D.VoiceWindow = 1.f; break;
		case C::BlinkOut:
		case C::BlinkIn:
			D.Volume = 0.6f; D.MaxVoices = 2; break;
		case C::SummonChant:
			D.Volume = 0.55f; D.MaxVoices = 1; D.VoiceWindow = 1.f; break;
		case C::ExhaustedBreath:
			D.Volume = 0.35f; D.MinInterval = 0.2f; D.MaxVoices = 2; D.VoiceWindow = 0.8f; break;
		case C::BossDescend:
		case C::BossRoar:
			D.Volume = 1.f; D.b2D = true; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MinInterval = 1.f; D.MaxVoices = 1; D.DuckMusic = 0.7f; break;
		case C::DecreeToll:
			D.Volume = 0.9f; D.b2D = true; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MinInterval = 2.f; D.MaxVoices = 1; D.DuckMusic = 0.5f; break;
		case C::EmberIgnite:
			D.Volume = 0.5f; D.MaxVoices = 2; D.VoiceWindow = 0.5f; break;
		case C::BeamCharge:
			D.Volume = 0.65f; D.MaxVoices = 1; D.VoiceWindow = 0.8f; break;
		case C::RootsCreak:
			D.Volume = 0.55f; D.b2D = true; D.MinInterval = 0.8f; D.MaxVoices = 1; break;
		case C::GoldCoins:
			D.Volume = 0.4f; D.b2D = true; D.MinInterval = 0.12f; D.MaxVoices = 2; break;
		case C::LevelUp:
			D.Volume = 0.8f; D.b2D = true; D.PitchMin = 1.f; D.PitchMax = 1.f; D.MaxVoices = 1; D.DuckMusic = 0.4f; break;
		case C::ShopBuy:
		case C::StairStep:
		case C::MenuMove:
			D.Volume = 0.55f; D.b2D = true; D.MaxVoices = 2; break;
		case C::VoiceMurmur:
			D.Volume = 0.3f; D.b2D = true; D.MinInterval = 0.5f; D.MaxVoices = 1; break;
		default:
			break;
		}
		return D;
	}

	FString CueName(EBabelSoundCue Cue)
	{
		if (const UEnum* Enum = StaticEnum<EBabelSoundCue>())
		{
			return Enum->GetNameStringByValue(static_cast<int64>(Cue));
		}
		return FString::FromInt(static_cast<int32>(Cue));
	}

	EBabelSoundCue ImpactCue(EBabelDamageType Type)
	{
		switch (Type)
		{
		case EBabelDamageType::Crushing: return EBabelSoundCue::HitCrushing;
		case EBabelDamageType::Mystical: return EBabelSoundCue::HitMystical;
		default:                         return EBabelSoundCue::HitPhysical;
		}
	}

	int32 PickVariation(int32 Count, int32 LastIndex, FRandomStream& Rng)
	{
		if (Count <= 1)
		{
			return 0;
		}
		int32 Index = Rng.RandRange(0, Count - 2);
		if (LastIndex >= 0 && Index >= LastIndex)
		{
			++Index; // skip the last one without biasing the rest
		}
		return FMath::Clamp(Index, 0, Count - 1);
	}

	bool CanPlay(const FBabelSoundCueDef& Def, const TArray<float>& RecentTimes, float Now)
	{
		if (RecentTimes.Num() > 0 && Now - RecentTimes.Last() < Def.MinInterval)
		{
			return false;
		}
		int32 InWindow = 0;
		for (float T : RecentTimes)
		{
			InWindow += (Now - T) < Def.VoiceWindow ? 1 : 0;
		}
		return InWindow < Def.MaxVoices;
	}

	float CombatIntensity(bool bInEncounter, bool bInDuel, int32 FieldThreat, int32 FieldCap, float PlayerHealthFraction)
	{
		const float Danger = FMath::Clamp((0.5f - PlayerHealthFraction) / 0.5f, 0.f, 1.f); // 0 above half health
		if (bInDuel)
		{
			return FMath::Clamp(0.75f + 0.25f * Danger, 0.f, 1.f);
		}
		if (!bInEncounter || FieldThreat <= 0)
		{
			return 0.f;
		}
		const float Field = FMath::Clamp(static_cast<float>(FieldThreat) / FMath::Max(1, FieldCap), 0.f, 1.f);
		return FMath::Clamp(0.3f + 0.5f * Field + 0.35f * Danger, 0.f, 1.f);
	}

	FVector LayerVolumes(float Intensity)
	{
		const float I = FMath::Clamp(Intensity, 0.f, 1.f);
		// Calm <-> Combat crossfade over 0..0.4 (equal power), Danger fades in over 0.6..1 on top of Combat.
		const float T = FMath::Clamp(I / 0.4f, 0.f, 1.f);
		const float Calm = FMath::Cos(T * HALF_PI);
		const float Combat = FMath::Sin(T * HALF_PI);
		const float Danger = FMath::SmoothStep(0.6f, 1.f, I);
		return FVector(Calm, Combat, Danger);
	}

	FVector2D ImpactShape(float Damage, bool bHeavy, bool bCrit)
	{
		const float Size = FMath::Clamp(Damage / 25.f, 0.f, 1.f);
		float Volume = 0.6f + 0.4f * Size;
		float Pitch = 1.08f - 0.2f * Size;
		if (bHeavy)
		{
			Volume += 0.1f;
			Pitch -= 0.06f;
		}
		if (bCrit)
		{
			Volume += 0.1f;
		}
		return FVector2D(FMath::Min(Volume, 1.2f), FMath::Clamp(Pitch, 0.7f, 1.2f));
	}

	float HeartbeatInterval(float HealthFraction)
	{
		if (HealthFraction > 0.3f || HealthFraction <= 0.f)
		{
			return 0.f;
		}
		// 1.1 s at 30%, 0.55 s near death.
		return FMath::Lerp(0.55f, 1.1f, HealthFraction / 0.3f);
	}

	float StrideLength(float Speed, float BodyScale)
	{
		// Walking strides are short, running strides long: about 70 cm at a walk to 120 cm at a run, scaled by body size.
		const float T = FMath::Clamp((Speed - 150.f) / 350.f, 0.f, 1.f);
		return FMath::Lerp(70.f, 120.f, T) * FMath::Max(0.5f, BodyScale);
	}
}
