#include "Game/BabelEncounter.h"

#include "Data/BabelEnemyCatalog.h"

namespace BabelEncounter
{
	EBabelEnemyRole RoleOf(const FBabelEnemyDef& Def)
	{
		if (Def.bElite)
		{
			return EBabelEnemyRole::Elite;
		}
		int32 Ranged = 0;
		int32 Control = 0;
		int32 Mobile = 0;
		for (const FBabelEnemyAttackDef& A : Def.Attacks)
		{
			switch (A.Move)
			{
			case EBabelEnemyMove::Summon:
				return EBabelEnemyRole::Summoner;
			case EBabelEnemyMove::Projectile:
			case EBabelEnemyMove::Barrage:
				++Ranged;
				break;
			case EBabelEnemyMove::Nova:
			case EBabelEnemyMove::Cross:
			case EBabelEnemyMove::Vortex:
				++Control;
				break;
			case EBabelEnemyMove::Charge:
			case EBabelEnemyMove::Leap:
			case EBabelEnemyMove::Blink:
				++Mobile;
				break;
			default:
				break;
			}
		}
		if (Ranged > 0 && (Def.PreferredRange > 350.f || Ranged >= Def.Attacks.Num() - Ranged))
		{
			return EBabelEnemyRole::Ranged;
		}
		if (Control > 0 && Control >= Mobile)
		{
			return EBabelEnemyRole::Controller;
		}
		if (Mobile > 0 || Def.MoveSpeed >= 380.f)
		{
			return EBabelEnemyRole::Skirmisher;
		}
		return EBabelEnemyRole::Brute;
	}

	FString RoleName(EBabelEnemyRole Role)
	{
		switch (Role)
		{
		case EBabelEnemyRole::Brute:      return TEXT("Brute");
		case EBabelEnemyRole::Skirmisher: return TEXT("Skirmisher");
		case EBabelEnemyRole::Ranged:     return TEXT("Ranged");
		case EBabelEnemyRole::Controller: return TEXT("Controller");
		case EBabelEnemyRole::Summoner:   return TEXT("Summoner");
		case EBabelEnemyRole::Elite:      return TEXT("Elite");
		}
		return FString();
	}

	static bool IsMelee(EBabelEnemyRole Role)
	{
		return Role == EBabelEnemyRole::Brute || Role == EBabelEnemyRole::Skirmisher || Role == EBabelEnemyRole::Elite;
	}

	int32 FieldThreatCap(int32 FloorIndex)
	{
		return FMath::Clamp(3 + FMath::Max(0, FloorIndex) / 2, 3, 7);
	}

	int32 OpeningGroupSize(int32 FloorIndex)
	{
		return FloorIndex >= 4 ? 3 : 2;
	}

	float ReinforceInterval(int32 FloorIndex)
	{
		return FMath::Max(2.f, 3.2f - 0.2f * FMath::Max(0, FloorIndex));
	}

	bool CanJoinField(const TArray<EBabelEnemyRole>& OnField, EBabelEnemyRole Candidate, int32 FieldCap)
	{
		int32 Melee = 0, Ranged = 0, Summoners = 0, Controllers = 0, Elites = 0;
		for (EBabelEnemyRole R : OnField)
		{
			Melee += IsMelee(R) ? 1 : 0;
			Ranged += R == EBabelEnemyRole::Ranged ? 1 : 0;
			Summoners += R == EBabelEnemyRole::Summoner ? 1 : 0;
			Controllers += R == EBabelEnemyRole::Controller ? 1 : 0;
			Elites += R == EBabelEnemyRole::Elite ? 1 : 0;
		}
		switch (Candidate)
		{
		case EBabelEnemyRole::Ranged:     return Ranged == 0 || Ranged < Melee;
		case EBabelEnemyRole::Summoner:   return Summoners == 0;
		case EBabelEnemyRole::Controller: return Controllers < FMath::Max(1, FieldCap / 3);
		case EBabelEnemyRole::Elite:      return Elites == 0;
		default:                          return true;
		}
	}

	/** Lower plays earlier in the wave. */
	static int32 OrderKey(EBabelEnemyRole Role)
	{
		switch (Role)
		{
		case EBabelEnemyRole::Brute:      return 0;
		case EBabelEnemyRole::Skirmisher: return 1;
		case EBabelEnemyRole::Ranged:     return 2;
		case EBabelEnemyRole::Controller: return 3;
		case EBabelEnemyRole::Summoner:   return 4;
		case EBabelEnemyRole::Elite:      return 5;
		}
		return 0;
	}

	TArray<FName> PlanWave(EBabelForce Force, int32 ThreatBudget, FRandomStream& Rng)
	{
		TArray<FName> Wave = BabelEnemyCatalog::RollWave(Force, ThreatBudget, Rng);
		if (Wave.Num() == 0)
		{
			return Wave;
		}

		// Guarantee a frontline: if nothing melee rolled, swap the cheapest non-elite for a melee enemy of the pool.
		bool bHasMelee = false;
		for (const FName& Id : Wave)
		{
			const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
			bHasMelee |= Def && IsMelee(RoleOf(*Def));
		}
		if (!bHasMelee && Wave.Num() >= 2)
		{
			TArray<FName> MeleePool;
			for (const FName& Id : BabelEnemyCatalog::PoolForForce(Force))
			{
				const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
				if (Def && !Def->bElite && IsMelee(RoleOf(*Def)))
				{
					MeleePool.Add(Id);
				}
			}
			if (MeleePool.Num() > 0)
			{
				Wave[0] = MeleePool[Rng.RandRange(0, MeleePool.Num() - 1)];
			}
		}

		// Stable sort by role, with a little shuffle inside each role so waves don't feel scripted.
		TArray<TPair<int32, FName>> Keyed;
		for (const FName& Id : Wave)
		{
			const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
			const int32 Key = (Def ? OrderKey(RoleOf(*Def)) : 0) * 100 + Rng.RandRange(0, 99);
			Keyed.Add(TPair<int32, FName>(Key, Id));
		}
		Keyed.Sort([](const TPair<int32, FName>& A, const TPair<int32, FName>& B) { return A.Key < B.Key; });

		TArray<FName> Ordered;
		for (const TPair<int32, FName>& P : Keyed)
		{
			Ordered.Add(P.Value);
		}
		return Ordered;
	}

	FVector2D SpawnDistanceBand(EBabelEnemyRole Role)
	{
		switch (Role)
		{
		case EBabelEnemyRole::Brute:      return FVector2D(500.f, 750.f);
		case EBabelEnemyRole::Skirmisher: return FVector2D(650.f, 950.f);
		case EBabelEnemyRole::Ranged:     return FVector2D(800.f, 1100.f);
		case EBabelEnemyRole::Controller: return FVector2D(600.f, 900.f);
		case EBabelEnemyRole::Summoner:   return FVector2D(850.f, 1100.f);
		case EBabelEnemyRole::Elite:      return FVector2D(550.f, 800.f);
		}
		return FVector2D(500.f, 1000.f);
	}

	int32 PickNextReinforcement(const TArray<FName>& Reserve, const TArray<EBabelEnemyRole>& OnField, int32 FieldThreat, int32 FieldCap)
	{
		for (int32 i = 0; i < Reserve.Num(); ++i)
		{
			const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Reserve[i]);
			if (!Def)
			{
				continue;
			}
			// An empty field always takes the next one, even over the cap (a lone elite on floor 1).
			const bool bFits = OnField.Num() == 0 || FieldThreat + Def->Threat <= FieldCap;
			if (bFits && CanJoinField(OnField, RoleOf(*Def), FieldCap))
			{
				return i;
			}
		}
		return INDEX_NONE;
	}
}
