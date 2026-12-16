#include "Data/BabelSpellcraft.h"

#include "Data/BabelSkillCatalog.h"

#define LOCTEXT_NAMESPACE "BabelSpellcraft"

namespace
{
	bool CraftHits(const FBabelWeaponArt& M) { return M.Hit.BaseDamage > 0 || M.Hit.DiceCount > 0; }
	bool CraftHasArea(const FBabelWeaponArt& M) { return M.Shape.Radius > 0.f || M.Shape.Length > 0.f; }

	void CraftScaleArea(FBabelWeaponArt& M, float S)
	{
		M.Shape.Radius *= S;
		M.Shape.InnerRadius *= S;
		M.Shape.Length *= S;
		M.Shape.Width *= S;
	}

	void CraftScaleDamage(FBabelWeaponArt& M, float S)
	{
		M.Hit.BaseDamage = FMath::Max(M.Hit.BaseDamage > 0 ? 1 : 0, FMath::RoundToInt(M.Hit.BaseDamage * S));
		if (S > 1.f)
		{
			M.Hit.DiceCount = FMath::Max(M.Hit.DiceCount, FMath::RoundToInt(M.Hit.DiceCount * S));
		}
		M.Hit.PoiseDamage *= S;
	}

	/** Add stacks of a status, or set it if the move carries none. */
	void CraftAddStatus(FBabelWeaponArt& M, EBabelStatus Status, int32 Stacks)
	{
		if (M.Hit.OnHitStatus.Status == Status)
		{
			M.Hit.OnHitStatus.Stacks = FMath::Min(5, M.Hit.OnHitStatus.Stacks + Stacks);
			M.Hit.OnHitStatus.Chance = 1.f;
		}
		else if (!M.Hit.OnHitStatus.IsSet())
		{
			M.Hit.OnHitStatus = FBabelStatusApplication::Make(Status, 1.f, Stacks);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Formula memory

const FBabelFormulaDef* FBabelFormulaTracker::Cast(FName SkillId, float Now)
{
	if (Recent.Num() > 0 && Now - Recent.Last().Value > Window)
	{
		Recent.Reset(); // too slow: the chain is broken
	}
	Recent.Add(TPair<FName, float>(SkillId, Now));
	while (Recent.Num() > Memory)
	{
		Recent.RemoveAt(0);
	}
	const FBabelFormulaDef* Best = nullptr;
	for (const FBabelFormulaDef& F : BabelSpellcraft::Formulas())
	{
		const int32 N = F.Sequence.Num();
		if (N == 0 || N > Recent.Num() || (Best && Best->Sequence.Num() >= N))
		{
			continue;
		}
		bool bMatch = true;
		for (int32 i = 0; i < N && bMatch; ++i)
		{
			bMatch = Recent[Recent.Num() - N + i].Key == F.Sequence[i];
		}
		if (bMatch)
		{
			Best = &F;
		}
	}
	if (Best)
	{
		Recent.Reset();
	}
	return Best;
}

namespace BabelSpellcraft
{
	// -----------------------------------------------------------------------------------------------------------------
	// Arcane paths

	EBabelArcanePath PathOf(FName Id)
	{
		struct FEntry { const TCHAR* Id; EBabelArcanePath Path; };
		static const FEntry Entries[] = {
			{ TEXT("EmberLance"), EBabelArcanePath::Kiln }, { TEXT("MeteorCall"), EBabelArcanePath::Kiln },
			{ TEXT("Starfall"), EBabelArcanePath::Kiln }, { TEXT("GlyphOfBabel"), EBabelArcanePath::Kiln },
			{ TEXT("FrostNova"), EBabelArcanePath::Rime }, { TEXT("FrostOrb"), EBabelArcanePath::Rime },
			{ TEXT("GravityWell"), EBabelArcanePath::Rime }, { TEXT("BindingGlyph"), EBabelArcanePath::Rime },
			{ TEXT("LapisWard"), EBabelArcanePath::Rime },
			{ TEXT("Blink"), EBabelArcanePath::Glass }, { TEXT("Mirrorstep"), EBabelArcanePath::Glass },
			{ TEXT("PrismLance"), EBabelArcanePath::Glass }, { TEXT("LatticeBolts"), EBabelArcanePath::Glass },
			{ TEXT("ArcBolts"), EBabelArcanePath::Glass } };
		for (const FEntry& E : Entries)
		{
			if (Id == FName(E.Id))
			{
				return E.Path;
			}
		}
		return EBabelArcanePath::None;
	}

	FText PathName(EBabelArcanePath Path)
	{
		switch (Path)
		{
		case EBabelArcanePath::Kiln:  return LOCTEXT("KilnPath", "Kiln Path");
		case EBabelArcanePath::Rime:  return LOCTEXT("RimePath", "Rime Path");
		case EBabelArcanePath::Glass: return LOCTEXT("GlassPath", "Glass Path");
		default:                      return LOCTEXT("CrossPath", "Crossing");
		}
	}

	const TArray<FBabelFormulaDef>& Formulas()
	{
		static const TArray<FBabelFormulaDef> List = []()
		{
			TArray<FBabelFormulaDef> L;
			auto F = [&L](const TCHAR* Id, EBabelArcanePath Path, std::initializer_list<const TCHAR*> Seq, const FText& Name, const FText& Desc) -> FBabelFormulaEffect&
			{
				FBabelFormulaDef& D = L.AddDefaulted_GetRef();
				D.Id = FName(Id);
				D.Path = Path;
				for (const TCHAR* S : Seq)
				{
					D.Sequence.Add(FName(S));
				}
				D.Name = Name;
				D.Description = Desc;
				return D.Effect;
			};
			using P = EBabelArcanePath;
			// ---- Kiln ----
			{ FBabelFormulaEffect& E = F(TEXT("Kindling"), P::Kiln, { TEXT("EmberLance"), TEXT("MeteorCall") }, LOCTEXT("Kindling", "Kindling"),
				LOCTEXT("KindlingD", "The lance lights the way: the meteor falls in less than half the time and hits 40% harder."));
				E.ArmScale = 0.4f; E.DamageScale = 1.4f; }
			{ FBabelFormulaEffect& E = F(TEXT("Starfire"), P::Kiln, { TEXT("Starfall"), TEXT("EmberLance") }, LOCTEXT("Starfire", "Starfire"),
				LOCTEXT("StarfireD", "A star feeds the lance: it fires twice and hits 20% harder."));
				E.bEcho = true; E.DamageScale = 1.2f; }
			{ FBabelFormulaEffect& E = F(TEXT("WordOfAsh"), P::Kiln, { TEXT("GlyphOfBabel"), TEXT("EmberLance"), TEXT("MeteorCall") }, LOCTEXT("WordOfAsh", "Word of Ash"),
				LOCTEXT("WordOfAshD", "Write, strike, call: the meteor lands at twice the damage, 40% wider, in half the time."));
				E.DamageScale = 2.f; E.AreaScale = 1.4f; E.ArmScale = 0.5f; }
			// ---- Rime ----
			{ FBabelFormulaEffect& E = F(TEXT("DeepFreeze"), P::Rime, { TEXT("FrostOrb"), TEXT("FrostNova") }, LOCTEXT("DeepFreeze", "Deep Freeze"),
				LOCTEXT("DeepFreezeD", "The orb's cold primes the nova: 20% wider and it stuns for 1s."));
				E.StunAtLeast = 1.f; E.AreaScale = 1.2f; }
			{ FBabelFormulaEffect& E = F(TEXT("GatherAndBind"), P::Rime, { TEXT("GravityWell"), TEXT("BindingGlyph") }, LOCTEXT("GatherAndBind", "Gather and Bind"),
				LOCTEXT("GatherAndBindD", "Pull them in, then shut the glyph on all of them: it snaps shut at once, half again as wide."));
				E.ArmScale = 0.f; E.AreaScale = 1.5f; }
			{ FBabelFormulaEffect& E = F(TEXT("StillWinter"), P::Rime, { TEXT("FrostNova"), TEXT("GravityWell"), TEXT("BindingGlyph") }, LOCTEXT("StillWinter", "Still Winter"),
				LOCTEXT("StillWinterD", "Slow, gather, bind: the glyph holds them for 2s, half again as wide, and 3s comes off every cooldown."));
				E.StunAtLeast = 2.f; E.AreaScale = 1.5f; E.CooldownCut = 3.f; }
			{ FBabelFormulaEffect& E = F(TEXT("LapisShell"), P::Rime, { TEXT("LapisWard"), TEXT("FrostNova") }, LOCTEXT("LapisShell", "Lapis Shell"),
				LOCTEXT("LapisShellD", "The ward breaks outward as frost: the nova is 60% wider and 30% harder."));
				E.AreaScale = 1.6f; E.DamageScale = 1.3f; }
			// ---- Glass ----
			{ FBabelFormulaEffect& E = F(TEXT("Refraction"), P::Glass, { TEXT("LatticeBolts"), TEXT("PrismLance") }, LOCTEXT("RefractionF", "Refraction"),
				LOCTEXT("RefractionFD", "The bolts leave a lattice for the light: the lance hits 50% harder and 2s comes off every cooldown."));
				E.DamageScale = 1.5f; E.CooldownCut = 2.f; }
			{ FBabelFormulaEffect& E = F(TEXT("HallOfMirrors"), P::Glass, { TEXT("Blink"), TEXT("Mirrorstep") }, LOCTEXT("HallOfMirrors", "Hall of Mirrors"),
				LOCTEXT("HallOfMirrorsD", "Step and step again: the mirror breaks twice and 3s comes off every cooldown."));
				E.bEcho = true; E.CooldownCut = 3.f; }
			{ FBabelFormulaEffect& E = F(TEXT("ArcPrism"), P::Glass, { TEXT("ArcBolts"), TEXT("LatticeBolts") }, LOCTEXT("ArcPrism", "Arc Prism"),
				LOCTEXT("ArcPrismD", "Lightning through the lattice: two more bolts, 20% harder."));
				E.CountBonus = 2; E.DamageScale = 1.2f; }
			{ FBabelFormulaEffect& E = F(TEXT("GlassCannon"), P::Glass, { TEXT("Mirrorstep"), TEXT("PrismLance"), TEXT("LatticeBolts") }, LOCTEXT("GlassCannon", "Glass Cannon"),
				LOCTEXT("GlassCannonD", "Step, split, scatter: three more bolts at twice the damage."));
				E.CountBonus = 3; E.DamageScale = 2.f; }
			// ---- Crossings: two paths at once ----
			{ FBabelFormulaEffect& E = F(TEXT("SteamLance"), P::None, { TEXT("FrostOrb"), TEXT("EmberLance") }, LOCTEXT("SteamLance", "Thermal Shock"),
				LOCTEXT("SteamLanceD", "Fire on frost: the lance hits 60% harder."));
				E.DamageScale = 1.6f; }
			{ FBabelFormulaEffect& E = F(TEXT("FallingSky"), P::None, { TEXT("GravityWell"), TEXT("MeteorCall") }, LOCTEXT("FallingSky", "Falling Sky"),
				LOCTEXT("FallingSkyD", "Gather them under the sky: the meteor drops almost at once, half again as wide."));
				E.ArmScale = 0.3f; E.AreaScale = 1.5f; }
			{ FBabelFormulaEffect& E = F(TEXT("Shatterpoint"), P::None, { TEXT("BindingGlyph"), TEXT("PrismLance") }, LOCTEXT("Shatterpoint", "Shatterpoint"),
				LOCTEXT("ShatterpointD", "Bound bodies don't dodge: the lance hits twice as hard."));
				E.DamageScale = 2.f; }
			return L;
		}();
		return List;
	}

	const FBabelFormulaDef* FindFormula(FName Id)
	{
		return Formulas().FindByPredicate([Id](const FBabelFormulaDef& F) { return F.Id == Id; });
	}

	void ApplyFormula(const FBabelFormulaDef& Formula, EBabelArcanePath Walked, FBabelWeaponArt& M)
	{
		// Walking the Formula's own path: half again the bonus.
		const float Boost = (Formula.Path != EBabelArcanePath::None && Formula.Path == Walked) ? 1.5f : 1.f;
		const FBabelFormulaEffect& E = Formula.Effect;
		if (E.DamageScale != 1.f)
		{
			CraftScaleDamage(M, 1.f + (E.DamageScale - 1.f) * Boost);
		}
		if (E.AreaScale != 1.f)
		{
			CraftScaleArea(M, 1.f + (E.AreaScale - 1.f) * Boost);
		}
		M.ArmSeconds *= E.ArmScale;
		M.bEcho = M.bEcho || E.bEcho;
		if (E.StunAtLeast > 0.f)
		{
			M.Hit.StunSeconds = FMath::Max(M.Hit.StunSeconds, E.StunAtLeast * Boost);
		}
		M.Count += E.CountBonus;
	}

	float FormulaCooldownCut(const FBabelFormulaDef& Formula, EBabelArcanePath Walked)
	{
		// Every Formula takes a second off; walking its path, two more.
		return Formula.Effect.CooldownCut + 1.f + ((Formula.Path != EBabelArcanePath::None && Formula.Path == Walked) ? 2.f : 0.f);
	}

	FString Spell(const FBabelFormulaDef& Formula)
	{
		TArray<FString> Names;
		for (const FName& Id : Formula.Sequence)
		{
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Id);
			Names.Add(Def ? Def->GetName().ToString() : Id.ToString());
		}
		return FString::Join(Names, TEXT(" > "));
	}

	// -----------------------------------------------------------------------------------------------------------------
	// Links

	const TArray<FBabelLinkDef>& Links()
	{
		static const TArray<FBabelLinkDef> List = []()
		{
			TArray<FBabelLinkDef> L;
			auto Link = [&L](const TCHAR* Id, const FText& Name, const FText& Desc, bool (*Fits)(const FBabelWeaponArt&), void (*Apply)(FBabelWeaponArt&),
				EBabelLinkTrigger Trigger = EBabelLinkTrigger::None)
			{
				FBabelLinkDef& D = L.AddDefaulted_GetRef();
				D.Id = FName(Id);
				D.Name = Name;
				D.Description = Desc;
				D.Fits = Fits;
				D.Apply = Apply;
				D.Trigger = Trigger;
			};
			Link(TEXT("Twinned"), LOCTEXT("Twinned", "Twinned Utterance"), LOCTEXT("TwinnedD", "The skill repeats itself a moment later at 60% strength. Everything it does, twice."),
				[](const FBabelWeaponArt& M) { return CraftHits(M) && !M.bEcho; },
				[](FBabelWeaponArt& M) { M.bEcho = true; M.EchoDamageScale = FMath::Max(M.EchoDamageScale, 0.6f); });
			Link(TEXT("Scatter"), LOCTEXT("Scatter", "Scatter"), LOCTEXT("ScatterD", "Two more projectiles in a wider fan, each 20% weaker."),
				[](const FBabelWeaponArt& M) { return M.Kind == EBabelArtKind::Volley; },
				[](FBabelWeaponArt& M) { M.Count += 2; M.Spread += 20.f; CraftScaleDamage(M, 0.8f); });
			Link(TEXT("Focused"), LOCTEXT("Focused", "Focused"), LOCTEXT("FocusedD", "A quarter smaller, 35% harder. Aim it."),
				[](const FBabelWeaponArt& M) { return CraftHasArea(M) && CraftHits(M); },
				[](FBabelWeaponArt& M) { CraftScaleArea(M, 0.75f); CraftScaleDamage(M, 1.35f); });
			Link(TEXT("Widened"), LOCTEXT("Widened", "Widened"), LOCTEXT("WidenedD", "35% bigger."),
				[](const FBabelWeaponArt& M) { return CraftHasArea(M); },
				[](FBabelWeaponArt& M) { CraftScaleArea(M, 1.35f); });
			Link(TEXT("Quickened"), LOCTEXT("Quickened", "Quickened"), LOCTEXT("QuickenedD", "A third faster to cast, a fifth faster to recover."),
				[](const FBabelWeaponArt& M) { return M.Windup > 0.15f; },
				[](FBabelWeaponArt& M) { M.Windup *= 0.65f; M.Recovery *= 0.8f; });
			Link(TEXT("Hastened"), LOCTEXT("Hastened", "Hastened Return"), LOCTEXT("HastenedD", "Comes back 30% sooner, hits 15% softer."),
				[](const FBabelWeaponArt& M) { return M.Cooldown > 4.f; },
				[](FBabelWeaponArt& M) { M.Cooldown *= 0.7f; CraftScaleDamage(M, 0.85f); });
			Link(TEXT("Lingering"), LOCTEXT("Lingering", "Lingering"), LOCTEXT("LingeringD", "Leaves its ground for 1.5s more."),
				[](const FBabelWeaponArt& M) { return CraftHasArea(M) && CraftHits(M) && M.Kind != EBabelArtKind::Volley; },
				[](FBabelWeaponArt& M) { M.LingerSeconds += 1.5f; });
			Link(TEXT("Proliferate"), LOCTEXT("Proliferate", "Proliferate"), LOCTEXT("ProliferateD", "Its affliction always lands, one stack deeper."),
				[](const FBabelWeaponArt& M) { return M.Hit.OnHitStatus.IsSet(); },
				[](FBabelWeaponArt& M) { M.Hit.OnHitStatus.Chance = 1.f; M.Hit.OnHitStatus.Stacks = FMath::Min(5, M.Hit.OnHitStatus.Stacks + 1); });
			Link(TEXT("Siphon"), LOCTEXT("Siphon", "Siphon"), LOCTEXT("SiphonD", "Heals you 3 for every enemy it hits."),
				[](const FBabelWeaponArt& M) { return CraftHits(M); },
				[](FBabelWeaponArt& M) { M.HealPerHit += 3.f; });
			Link(TEXT("Executioner"), LOCTEXT("Executioner", "Executioner"), LOCTEXT("ExecutionerD", "Adds 10% of the target's missing health."),
				[](const FBabelWeaponArt& M) { return CraftHits(M); },
				[](FBabelWeaponArt& M) { M.Hit.MissingHealthPct += 10.f; });
			Link(TEXT("Concussive"), LOCTEXT("Concussive", "Concussive"), LOCTEXT("ConcussiveD", "Stuns everything it hits for at least 0.5s."),
				[](const FBabelWeaponArt& M) { return CraftHits(M) && M.Hit.StunSeconds < 0.5f; },
				[](FBabelWeaponArt& M) { M.Hit.StunSeconds = FMath::Max(M.Hit.StunSeconds, 0.5f); });
			Link(TEXT("Banked"), LOCTEXT("Banked", "Banked"), LOCTEXT("BankedD", "Holds one more charge."),
				[](const FBabelWeaponArt& M) { return M.Recasts == 0 && M.Charges < 4; },
				[](FBabelWeaponArt& M) { M.Charges = FMath::Min(4, FMath::Max(1, M.Charges) + 1); });
			Link(TEXT("SecondVerse"), LOCTEXT("SecondVerse", "Second Verse"), LOCTEXT("SecondVerseD", "Can be cast again within 3s before its cooldown starts."),
				[](const FBabelWeaponArt& M) { return CraftHits(M) && M.Recasts == 0 && M.Charges <= 1; },
				[](FBabelWeaponArt& M) { M.Recasts = 1; M.RecastWindow = 3.f; });
			Link(TEXT("Reflex"), LOCTEXT("Reflex", "Reflex"), LOCTEXT("ReflexD", "A perfect dodge finishes its cooldown."),
				[](const FBabelWeaponArt& M) { return M.Cooldown >= 6.f; },
				[](FBabelWeaponArt& M) {}, EBabelLinkTrigger::PerfectDodge);
			Link(TEXT("Spite"), LOCTEXT("Spite", "Spite"), LOCTEXT("SpiteD", "Taking a hit of 10% of your health or more finishes its cooldown (once every 8s)."),
				[](const FBabelWeaponArt& M) { return M.Cooldown >= 6.f; },
				[](FBabelWeaponArt& M) {}, EBabelLinkTrigger::HeavyHit);
			return L;
		}();
		return List;
	}

	const FBabelLinkDef* FindLink(FName Id)
	{
		return Links().FindByPredicate([Id](const FBabelLinkDef& D) { return D.Id == Id; });
	}

	FName LinkOption(FName LinkId, FName SkillId)
	{
		return FName(*FString::Printf(TEXT("Link.%s.%s"), *LinkId.ToString(), *SkillId.ToString()));
	}

	FName KeystoneOption(FName KeystoneId)
	{
		return FName(*FString::Printf(TEXT("Keystone.%s"), *KeystoneId.ToString()));
	}

	bool ParseOption(FName Option, FName& OutLink, FName& OutSkill, FName& OutKeystone)
	{
		OutLink = NAME_None;
		OutSkill = NAME_None;
		OutKeystone = NAME_None;
		TArray<FString> Parts;
		Option.ToString().ParseIntoArray(Parts, TEXT("."));
		if (Parts.Num() == 3 && Parts[0] == TEXT("Link"))
		{
			OutLink = FName(*Parts[1]);
			OutSkill = FName(*Parts[2]);
			return FindLink(OutLink) != nullptr;
		}
		if (Parts.Num() == 2 && Parts[0] == TEXT("Keystone"))
		{
			OutKeystone = FName(*Parts[1]);
			return FindKeystone(OutKeystone) != nullptr;
		}
		return false;
	}

	// -----------------------------------------------------------------------------------------------------------------
	// Keystones

	const TArray<FBabelKeystoneDef>& Keystones()
	{
		static const TArray<FBabelKeystoneDef> List = []()
		{
			TArray<FBabelKeystoneDef> L;
			auto Key = [&L](const TCHAR* Id, EBabelSkillSchool School, EBabelArcanePath Path, const FText& Name, const FText& Desc, void (*Apply)(FBabelWeaponArt&))
			{
				FBabelKeystoneDef& D = L.AddDefaulted_GetRef();
				D.Id = FName(Id);
				D.School = School;
				D.Path = Path;
				D.Name = Name;
				D.Description = Desc;
				D.Apply = Apply;
			};
			using S = EBabelSkillSchool;
			using P = EBabelArcanePath;
			Key(TEXT("KilnPath"), S::Arcane, P::Kiln, LOCTEXT("KilnPathK", "Walk the Kiln Path"),
				LOCTEXT("KilnPathKD", "Kiln spells hit 25% harder and burn one stack deeper. Kiln Formulas pay half again. You walk one Arcane path."),
				[](FBabelWeaponArt& M) { CraftScaleDamage(M, 1.25f); CraftAddStatus(M, EBabelStatus::Burn, 1); });
			Key(TEXT("RimePath"), S::Arcane, P::Rime, LOCTEXT("RimePathK", "Walk the Rime Path"),
				LOCTEXT("RimePathKD", "Rime spells chill two stacks and stun for at least 0.3s. Rime Formulas pay half again. You walk one Arcane path."),
				[](FBabelWeaponArt& M) { CraftAddStatus(M, EBabelStatus::Chill, 2); if (CraftHits(M)) { M.Hit.StunSeconds = FMath::Max(M.Hit.StunSeconds, 0.3f); } });
			Key(TEXT("GlassPath"), S::Arcane, P::Glass, LOCTEXT("GlassPathK", "Walk the Glass Path"),
				LOCTEXT("GlassPathKD", "Glass spells cast 30% faster for 30% less stamina. Glass Formulas pay half again. You walk one Arcane path."),
				[](FBabelWeaponArt& M) { M.Windup *= 0.7f; M.StaminaCost *= 0.7f; });
			Key(TEXT("Earthshaker"), S::Might, P::None, LOCTEXT("Earthshaker", "Earthshaker"),
				LOCTEXT("EarthshakerD", "Every Might skill shakes the ground again a moment later and is 20% bigger, but comes back 15% slower."),
				[](FBabelWeaponArt& M) { if (CraftHits(M)) { M.bEcho = true; } CraftScaleArea(M, 1.2f); M.Cooldown *= 1.15f; });
			Key(TEXT("ThousandCuts"), S::Shadow, P::None, LOCTEXT("ThousandCuts", "A Thousand Cuts"),
				LOCTEXT("ThousandCutsD", "Every Shadow skill holds one more charge and bleeds, but hits 10% softer."),
				[](FBabelWeaponArt& M) { if (M.Recasts == 0) { M.Charges = FMath::Min(4, FMath::Max(1, M.Charges) + 1); } CraftAddStatus(M, EBabelStatus::Bleed, 2); CraftScaleDamage(M, 0.9f); });
			Key(TEXT("AllOrNothing"), S::Fortune, P::None, LOCTEXT("AllOrNothing", "All or Nothing"),
				LOCTEXT("AllOrNothingD", "Fortune skills roll two more dice, each two sides bigger, but their flat damage is halved. Live by the roll."),
				[](FBabelWeaponArt& M) { if (CraftHits(M)) { M.Hit.DiceCount += 2; M.Hit.DiceSides = FMath::Min(20, M.Hit.DiceSides + 2); M.Hit.BaseDamage /= 2; } });
			Key(TEXT("Wyrmblood"), S::Draconic, P::None, LOCTEXT("Wyrmblood", "Wyrmblood"),
				LOCTEXT("WyrmbloodD", "Draconic spells heal you 4 per enemy hit, roll one more die and burn deeper, but come back 20% slower."),
				[](FBabelWeaponArt& M) { if (CraftHits(M)) { M.HealPerHit += 4.f; M.Hit.DiceCount += 1; CraftAddStatus(M, EBabelStatus::Burn, 1); } M.Cooldown *= 1.2f; });
			Key(TEXT("ZealotsOath"), S::Faith, P::None, LOCTEXT("ZealotsOath", "Zealot's Oath"),
				LOCTEXT("ZealotsOathD", "Faith wards and heals are 60% stronger and striking Faith spells stun for at least 0.5s, but they hit 20% softer."),
				[](FBabelWeaponArt& M) { M.Buff.Shield *= 1.6f; M.Buff.HealOnCast *= 1.6f; M.HealPerHit *= 1.6f; if (CraftHits(M)) { M.Hit.StunSeconds = FMath::Max(M.Hit.StunSeconds, 0.5f); CraftScaleDamage(M, 0.8f); } });
			Key(TEXT("HellboundContract"), S::Infernal, P::None, LOCTEXT("HellboundContract", "Hellbound Contract"),
				LOCTEXT("HellboundContractD", "Infernal spells add 10% of the target's missing health and come back 25% sooner, but cost half again the stamina."),
				[](FBabelWeaponArt& M) { if (CraftHits(M)) { M.Hit.MissingHealthPct += 10.f; } M.Cooldown *= 0.75f; M.StaminaCost *= 1.5f; });
			return L;
		}();
		return List;
	}

	const FBabelKeystoneDef* FindKeystone(FName Id)
	{
		return Keystones().FindByPredicate([Id](const FBabelKeystoneDef& D) { return D.Id == Id; });
	}

	EBabelArcanePath WalkedPath(const TArray<FName>& Taken)
	{
		for (const FName& Id : Taken)
		{
			if (const FBabelKeystoneDef* K = FindKeystone(Id); K && K->Path != EBabelArcanePath::None)
			{
				return K->Path;
			}
		}
		return EBabelArcanePath::None;
	}

	bool CanTakeKeystone(FName Id, const TArray<FName>& Taken)
	{
		const FBabelKeystoneDef* K = FindKeystone(Id);
		if (!K || Taken.Contains(Id))
		{
			return false;
		}
		return K->Path == EBabelArcanePath::None || WalkedPath(Taken) == EBabelArcanePath::None;
	}

	void ApplyAll(FName SkillId, EBabelSkillSchool School, FName LinkId, const TArray<FName>& Taken, FBabelWeaponArt& M)
	{
		if (const FBabelLinkDef* Link = FindLink(LinkId); Link && Link->Apply && (!Link->Fits || Link->Fits(M)))
		{
			Link->Apply(M);
		}
		for (const FName& Id : Taken)
		{
			const FBabelKeystoneDef* K = FindKeystone(Id);
			if (!K || K->School != School || !K->Apply)
			{
				continue;
			}
			if (K->Path != EBabelArcanePath::None && PathOf(SkillId) != K->Path)
			{
				continue; // a path keystone only touches its own path
			}
			K->Apply(M);
		}
	}

	TArray<FName> RollOptions(const TArray<FBabelLearnedSkill>& Bar, const TMap<FName, FName>& Linked, const TArray<FName>& Taken, int32 Count, FRandomStream& Rng)
	{
		TArray<FName> Out;
		if (Count <= 0 || Bar.Num() == 0)
		{
			return Out;
		}
		auto Shuffle = [&Rng](auto& Array)
		{
			for (int32 i = Array.Num() - 1; i > 0; --i)
			{
				Array.Swap(i, Rng.RandRange(0, i));
			}
		};

		// A keystone, when the bar has earned one.
		TArray<FName> Keys;
		TMap<EBabelSkillSchool, int32> PerSchool;
		for (const FBabelLearnedSkill& L : Bar)
		{
			if (const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(L.Id))
			{
				PerSchool.FindOrAdd(Def->School)++;
			}
		}
		for (const FBabelKeystoneDef& K : Keystones())
		{
			if (PerSchool.FindRef(K.School) >= KeystoneAt && CanTakeKeystone(K.Id, Taken))
			{
				Keys.Add(K.Id);
			}
		}
		Shuffle(Keys);
		if (Keys.Num() > 0)
		{
			Out.Add(KeystoneOption(Keys[0]));
		}

		// Links: unlinked skills first, never the link a skill already has, one option per skill and per link.
		TArray<TPair<FName, FName>> Fresh, Relink;
		for (const FBabelLearnedSkill& L : Bar)
		{
			FBabelWeaponArt Move;
			if (!BabelSkills::BuildMove(L, Move))
			{
				continue;
			}
			const FName* Has = Linked.Find(L.Id);
			for (const FBabelLinkDef& Link : Links())
			{
				if ((Has && *Has == Link.Id) || (Link.Fits && !Link.Fits(Move)))
				{
					continue;
				}
				(Has ? Relink : Fresh).Add(TPair<FName, FName>(Link.Id, L.Id));
			}
		}
		Shuffle(Fresh);
		Shuffle(Relink);
		TSet<FName> UsedSkills, UsedLinks;
		for (const TArray<TPair<FName, FName>>* Pool : { &Fresh, &Relink })
		{
			for (const TPair<FName, FName>& P : *Pool)
			{
				if (Out.Num() >= Count)
				{
					return Out;
				}
				if (UsedLinks.Contains(P.Key) || (UsedSkills.Contains(P.Value) && UsedSkills.Num() < Bar.Num()))
				{
					continue;
				}
				UsedLinks.Add(P.Key);
				UsedSkills.Add(P.Value);
				Out.Add(LinkOption(P.Key, P.Value));
			}
		}
		return Out;
	}
}

#undef LOCTEXT_NAMESPACE
