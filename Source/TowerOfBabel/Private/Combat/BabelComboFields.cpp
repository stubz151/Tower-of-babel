// Tower of Babel combat demo.

#include "Combat/BabelComboFields.h"

#include "Combat/BabelTelegraphActor.h"
#include "Combat/BabelWeaponArt.h"
#include "Magic/BabelSpells.h"

namespace
{
	using ComboFieldT = EBabelComboField;
	using ComboFinT = EBabelComboFinisher;

	FBabelComboResult ComboRow(const TCHAR* Name, ComboFieldT Field, ComboFinT Fin)
	{
		FBabelComboResult R;
		R.Name = Name;
		R.Field = Field;
		R.Finisher = Fin;
		return R;
	}

	EBabelStatus ComboFieldStatus(ComboFieldT Field)
	{
		switch (Field)
		{
		case ComboFieldT::Fire: return EBabelStatus::Burn;
		case ComboFieldT::Frost: return EBabelStatus::Chill;
		case ComboFieldT::Shadow: return EBabelStatus::Sunder;
		case ComboFieldT::Venom: return EBabelStatus::Bleed;
		default: return EBabelStatus::None;
		}
	}
}

EBabelComboFinisher BabelCombo::FinisherFor(EBabelArtKind Kind, bool bHasArea)
{
	switch (Kind)
	{
	case EBabelArtKind::Burst:
	case EBabelArtKind::Nova:
		return ComboFinT::Burst;
	case EBabelArtKind::Warcry:
		return bHasArea ? ComboFinT::Burst : ComboFinT::None;
	case EBabelArtKind::Leap:
	case EBabelArtKind::Blink:
	case EBabelArtKind::Dash:
	case EBabelArtKind::Thrust:
		return ComboFinT::Leap;
	case EBabelArtKind::Volley:
		return ComboFinT::Projectile;
	case EBabelArtKind::Wave:
		return ComboFinT::Sweep;
	default:
		return ComboFinT::None; // zones lay fields, they don't cash them
	}
}

EBabelComboField BabelCombo::FieldFromHit(const FBabelAttack& Hit, bool bHealing)
{
	if (bHealing)
	{
		return ComboFieldT::Light;
	}
	if (Hit.OnHitStatus.IsSet())
	{
		switch (Hit.OnHitStatus.Status)
		{
		case EBabelStatus::Burn: return ComboFieldT::Fire;
		case EBabelStatus::Chill: return ComboFieldT::Frost;
		case EBabelStatus::Sunder: return ComboFieldT::Shadow;
		case EBabelStatus::Bleed: return ComboFieldT::Venom;
		default: break;
		}
	}
	switch (static_cast<EBabelSpellElement>(Hit.SpellElement))
	{
	case EBabelSpellElement::Ash: return ComboFieldT::Fire;
	case EBabelSpellElement::Hush: return ComboFieldT::Frost;
	case EBabelSpellElement::Gale: return ComboFieldT::Storm;
	default: break;
	}
	return Hit.DamageType == EBabelDamageType::Mystical ? ComboFieldT::Storm : ComboFieldT::None;
}

FBabelComboResult BabelCombo::Resolve(EBabelComboField Field, EBabelComboFinisher Finisher)
{
	FBabelComboResult R;
	if (Field == ComboFieldT::None || Finisher == ComboFinT::None)
	{
		return R;
	}
	const EBabelStatus Status = ComboFieldStatus(Field);
	switch (Field)
	{
	case ComboFieldT::Fire:
		switch (Finisher)
		{
		case ComboFinT::Burst:
			R = ComboRow(TEXT("Emberskin"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			R.BuffDuration = 6.f;
			R.BuffFlatDamage = 3;
			break;
		case ComboFinT::Leap:
			R = ComboRow(TEXT("Comet"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 3);
			R.DamageScale = 1.25f;
			R.ExtraBurstRadius = 220.f;
			break;
		case ComboFinT::Projectile:
			R = ComboRow(TEXT("Cinders"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 1);
			R.DamageScale = 1.1f;
			break;
		default:
			R = ComboRow(TEXT("Firebreak"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			R.DamageScale = 1.3f;
			break;
		}
		break;

	case ComboFieldT::Frost:
		switch (Finisher)
		{
		case ComboFinT::Burst:
			R = ComboRow(TEXT("Rime Shell"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 1);
			R.BuffDuration = 5.f;
			R.BuffShield = 30.f;
			break;
		case ComboFinT::Leap:
			R = ComboRow(TEXT("Frostfall"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 3);
			R.DamageScale = 1.15f;
			break;
		case ComboFinT::Projectile:
			R = ComboRow(TEXT("Hail"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 1);
			break;
		default:
			R = ComboRow(TEXT("Glacier Push"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			R.KnockbackScale = 1.6f;
			break;
		}
		break;

	case ComboFieldT::Storm:
		switch (Finisher)
		{
		case ComboFinT::Burst:
			R = ComboRow(TEXT("Static Mantle"), Field, Finisher);
			R.BuffDuration = 5.f;
			R.BuffMoveSpeed = 1.2f;
			R.BuffCritDrop = 2;
			break;
		case ComboFinT::Leap:
			R = ComboRow(TEXT("Thunderstep"), Field, Finisher);
			R.ExtraBurstRadius = 280.f;
			R.DamageScale = 1.1f;
			break;
		case ComboFinT::Projectile:
			R = ComboRow(TEXT("Arc Bolts"), Field, Finisher);
			R.DamageScale = 1.3f;
			break;
		default:
			R = ComboRow(TEXT("Squall"), Field, Finisher);
			R.DamageScale = 1.15f;
			R.KnockbackScale = 2.f;
			break;
		}
		break;

	case ComboFieldT::Shadow:
		switch (Finisher)
		{
		case ComboFinT::Burst:
			R = ComboRow(TEXT("Veil"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 1);
			R.BuffDuration = 4.f;
			R.BuffDefense = 20.f;
			break;
		case ComboFinT::Leap:
			R = ComboRow(TEXT("Ambush"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			R.DamageScale = 1.35f;
			break;
		case ComboFinT::Projectile:
			R = ComboRow(TEXT("Hexbolts"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 1);
			R.DamageScale = 1.1f;
			break;
		default:
			R = ComboRow(TEXT("Nightfall"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			break;
		}
		break;

	case ComboFieldT::Light:
		switch (Finisher)
		{
		case ComboFinT::Burst:
			R = ComboRow(TEXT("Sanctuary"), Field, Finisher);
			R.HealFraction = 0.12f;
			break;
		case ComboFinT::Leap:
			R = ComboRow(TEXT("Halo Landing"), Field, Finisher);
			R.HealFraction = 0.06f;
			R.BuffDuration = 4.f;
			R.BuffShield = 20.f;
			break;
		case ComboFinT::Projectile:
			R = ComboRow(TEXT("Blessed Shot"), Field, Finisher);
			R.BuffDuration = 4.f;
			R.BuffLifestealPct = 10.f;
			break;
		default:
			R = ComboRow(TEXT("Dawnwave"), Field, Finisher);
			R.HealFraction = 0.05f;
			R.DamageScale = 1.1f;
			break;
		}
		break;

	case ComboFieldT::Venom:
		switch (Finisher)
		{
		case ComboFinT::Burst:
			R = ComboRow(TEXT("Miasma"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			break;
		case ComboFinT::Leap:
			R = ComboRow(TEXT("Rupture"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 3);
			R.DamageScale = 1.2f;
			break;
		case ComboFinT::Projectile:
			R = ComboRow(TEXT("Barbs"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 1);
			break;
		default:
			R = ComboRow(TEXT("Bloodtide"), Field, Finisher);
			R.AddStatus = FBabelStatusApplication::Make(Status, 1.f, 2);
			R.BuffDuration = 4.f;
			R.BuffLifestealPct = 8.f;
			break;
		}
		break;

	default:
		break;
	}
	return R;
}

EBabelComboField BabelCombo::FieldForMove(const FBabelWeaponArt& Move)
{
	if (Move.LingerSeconds <= 0.f)
	{
		return ComboFieldT::None;
	}
	if (Move.Field != ComboFieldT::None)
	{
		return Move.Field;
	}
	return FieldFromHit(Move.Hit, Move.HealPerHit > 0.f || Move.Buff.HealOnCast > 0.f);
}

EBabelComboFinisher BabelCombo::FinisherForMove(const FBabelWeaponArt& Move)
{
	return FinisherFor(Move.Kind, Move.UsesArea());
}

FString BabelCombo::DescribeMoveRole(const FBabelWeaponArt& Move)
{
	const EBabelComboField Field = FieldForMove(Move);
	const EBabelComboFinisher Fin = FinisherForMove(Move);
	static const TCHAR* FinNames[] = { TEXT(""), TEXT("burst"), TEXT("leap"), TEXT("volley"), TEXT("wave") };
	const FString FinText = Fin == ComboFinT::None ? FString() : FString::Printf(TEXT("%s finisher"), FinNames[FMath::Clamp(int32(Fin), 0, 4)]);
	if (Field != ComboFieldT::None && !FinText.IsEmpty())
	{
		return FString::Printf(TEXT("lays %s, %s"), *FieldName(Field), *FinText);
	}
	if (Field != ComboFieldT::None)
	{
		return FString::Printf(TEXT("lays a %s field"), *FieldName(Field));
	}
	return FinText;
}

FString BabelCombo::PairName(const FBabelWeaponArt& A, const FBabelWeaponArt& B)
{
	// A lays, B cashes; else the other way round.
	FBabelComboResult R = Resolve(FieldForMove(A), FinisherForMove(B));
	if (!R.IsValid())
	{
		R = Resolve(FieldForMove(B), FinisherForMove(A));
	}
	return R.IsValid() ? R.Name : FString();
}

FBabelComboResult BabelCombo::ResolveStep(EBabelComboField Field)
{
	FBabelComboResult R;
	R.Field = Field;
	R.Finisher = ComboFinT::Leap;
	switch (Field)
	{
	case ComboFieldT::Fire: R.Name = TEXT("Ember Step"); R.BuffDuration = 3.f; R.BuffFlatDamage = 2; break;
	case ComboFieldT::Frost: R.Name = TEXT("Rime Step"); R.BuffDuration = 3.f; R.BuffShield = 15.f; break;
	case ComboFieldT::Storm: R.Name = TEXT("Static Step"); R.BuffDuration = 2.5f; R.BuffMoveSpeed = 1.25f; break;
	case ComboFieldT::Shadow: R.Name = TEXT("Shade Step"); R.BuffDuration = 2.f; R.BuffDefense = 15.f; break;
	case ComboFieldT::Light: R.Name = TEXT("Graced Step"); R.HealFraction = 0.03f; break;
	case ComboFieldT::Venom: R.Name = TEXT("Viper Step"); R.BuffDuration = 3.f; R.BuffLifestealPct = 6.f; break;
	default: R = FBabelComboResult(); break;
	}
	return R;
}

FBabelStatusApplication BabelCombo::EnemyInfusion(EBabelComboField Field)
{
	const EBabelStatus Status = ComboFieldStatus(Field);
	return Status == EBabelStatus::None ? FBabelStatusApplication() : FBabelStatusApplication::Make(Status, 1.f, 1);
}

FString BabelCombo::FieldName(EBabelComboField Field)
{
	switch (Field)
	{
	case ComboFieldT::Fire: return TEXT("fire");
	case ComboFieldT::Frost: return TEXT("frost");
	case ComboFieldT::Storm: return TEXT("storm");
	case ComboFieldT::Shadow: return TEXT("shadow");
	case ComboFieldT::Light: return TEXT("light");
	case ComboFieldT::Venom: return TEXT("venom");
	default: return FString();
	}
}

FLinearColor BabelCombo::FieldColor(EBabelComboField Field)
{
	switch (Field)
	{
	case ComboFieldT::Fire: return FLinearColor(1.f, 0.42f, 0.1f);
	case ComboFieldT::Frost: return FLinearColor(0.45f, 0.8f, 1.f);
	case ComboFieldT::Storm: return FLinearColor(0.65f, 0.55f, 1.f);
	case ComboFieldT::Shadow: return FLinearColor(0.45f, 0.25f, 0.6f);
	case ComboFieldT::Light: return FLinearColor(1.f, 0.92f, 0.55f);
	case ComboFieldT::Venom: return FLinearColor(0.45f, 0.85f, 0.25f);
	default: return FLinearColor::White;
	}
}

ABabelTelegraphActor* BabelCombo::FindField(const UWorld* World, const FVector& Location, int32 Team, bool bOwnTeam)
{
	ABabelTelegraphActor* Best = nullptr;
	for (const TWeakObjectPtr<ABabelTelegraphActor>& Weak : ABabelTelegraphActor::GetActive())
	{
		ABabelTelegraphActor* T = Weak.Get();
		if (!T || T->GetWorld() != World || !T->IsComboFieldLive())
		{
			continue;
		}
		const bool bFloor = T->IsEnvironmental();
		const bool bMine = T->GetOwnerTeam() == Team;
		if (bOwnTeam ? !(bMine || bFloor) : (bMine || bFloor))
		{
			continue;
		}
		if (BabelShapes::IsInside(T->GetShape(), T->GetActorLocation(), T->GetActorForwardVector(), Location, 30.f))
		{
			Best = T; // Active is oldest first, so the last match is the newest field
		}
	}
	return Best;
}
