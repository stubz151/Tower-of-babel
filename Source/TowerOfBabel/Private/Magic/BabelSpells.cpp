#include "Magic/BabelSpells.h"

#define LOCTEXT_NAMESPACE "BabelSpells"

namespace
{
	using EL = EBabelSpellElement;

	FBabelAttack SpellHit(const FText& Name, int32 Base, int32 Dice, int32 Sides, EBabelDamageType Type, float Poise, float Knockback)
	{
		FBabelAttack Hit;
		Hit.DisplayName = Name;
		Hit.BaseDamage = Base;
		Hit.DiceCount = Dice;
		Hit.DiceSides = FMath::Clamp(Sides, 2, 20);
		Hit.DamageType = Type;
		Hit.ScalingStat = EBabelStat::Intelligence;
		Hit.PoiseDamage = Poise;
		Hit.Knockback = Knockback;
		Hit.bIsHeavy = true;
		Hit.bIsSkill = true;
		Hit.bUnparryable = true;
		return Hit;
	}

	FBabelShapeParams SCircle(float R) { FBabelShapeParams P; P.Shape = EBabelTelegraphShape::Circle; P.Radius = R; return P; }
	FBabelShapeParams SLane(float L, float W) { FBabelShapeParams P; P.Shape = EBabelTelegraphShape::Line; P.Length = L; P.Width = W; return P; }
	FBabelShapeParams SCone(float R, float Half) { FBabelShapeParams P; P.Shape = EBabelTelegraphShape::Cone; P.Radius = R; P.ConeHalfAngle = Half; return P; }
	FBabelShapeParams SRing(float Inner, float Outer) { FBabelShapeParams P; P.Shape = EBabelTelegraphShape::Ring; P.InnerRadius = Inner; P.Radius = Outer; return P; }

	FBabelSpellWord& AddWord(TArray<FBabelSpellWord>& L, FName Id, const FText& Name, const FText& Desc, int32 A, int32 H, int32 G,
		EL Element, EBabelArtKind Kind, EBabelCastStyle Style)
	{
		FBabelSpellWord& W = L.AddDefaulted_GetRef();
		W.Id = Id;
		W.Name = Name;
		W.Description = Desc;
		W.Ash = A;
		W.Hush = H;
		W.Gale = G;
		W.Element = Element;
		W.Move.Name = Name;
		W.Move.Description = Desc;
		W.Move.Kind = Kind;
		W.Move.CastStyle = Style;
		W.Move.StaminaCost = 12.f;
		return W;
	}

	void Timing(FBabelSpellWord& W, float Windup, float Recovery, float Cooldown)
	{
		W.Move.Windup = Windup;
		W.Move.Recovery = Recovery;
		W.Move.Cooldown = Cooldown;
	}

	TArray<FBabelSpellWord> BuildWords()
	{
		using K = EBabelArtKind;
		using CS = EBabelCastStyle;
		using DT = EBabelDamageType;
		TArray<FBabelSpellWord> L;

		{ // Ash Ash Ash
			FBabelSpellWord& W = AddWord(L, "Kilnheart", LOCTEXT("Kilnheart", "Kilnheart"),
				LOCTEXT("KilnheartD", "Open your chest like a kiln door: a wall of fire bursts out all around you. Burns and leaves everything Kindled."),
				3, 0, 0, EL::Ash, K::Burst, CS::Conjure);
			W.Move.Shape = SCircle(300.f);
			W.Move.Hit = SpellHit(W.Name, 12, 2, 6, DT::Mystical, 35.f, 320.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 2);
			W.Move.bHyperArmor = true;
			Timing(W, 0.55f, 0.5f, 9.f);
		}
		{ // Hush Hush Hush
			FBabelSpellWord& W = AddWord(L, "Stillwater", LOCTEXT("Stillwater", "Stillwater"),
				LOCTEXT("StillwaterD", "Speak the floor still: a pool of cold that slows and chills everything in it for 3s, and wards you while it lasts. Frosted."),
				0, 3, 0, EL::Hush, K::Zone, CS::Conjure);
			W.Move.Shape = SCircle(320.f);
			W.Move.Hit = SpellHit(W.Name, 4, 1, 4, DT::Mystical, 10.f, 0.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 1);
			W.Move.LingerSeconds = 3.f;
			W.Move.Buff.Label = W.Name;
			W.Move.Buff.Duration = 3.f;
			W.Move.Buff.DefenseBonus = 25.f;
			Timing(W, 0.4f, 0.35f, 12.f);
		}
		{ // Gale Gale Gale
			FBabelSpellWord& W = AddWord(L, "Tailwind", LOCTEXT("Tailwind", "Tailwind"),
				LOCTEXT("TailwindD", "Become the wind: you rush down a lane, throwing enemies aside, and run 25% faster for 3s. Stirred."),
				0, 0, 3, EL::Gale, K::Dash, CS::Charge);
			W.Move.Shape = SLane(600.f, 170.f);
			W.Move.TravelDistance = 600.f;
			W.Move.Hit = SpellHit(W.Name, 6, 1, 6, DT::Physical, 25.f, 450.f);
			W.Move.Buff.Label = W.Name;
			W.Move.Buff.Duration = 3.f;
			W.Move.Buff.MoveSpeedScale = 1.25f;
			Timing(W, 0.15f, 0.25f, 7.f);
		}
		{ // Ash Ash Hush
			FBabelSpellWord& W = AddWord(L, "Slagfall", LOCTEXT("Slagfall", "Slagfall"),
				LOCTEXT("SlagfallD", "Call molten slag down on your target. A heavy crushing impact, and the pool cools slowly, chilling what stays in it. Kindled."),
				2, 1, 0, EL::Ash, K::Zone, CS::Utter);
			W.Move.Shape = SCircle(210.f);
			W.Move.bPlaceAtTarget = true;
			W.Move.TravelDistance = 750.f;
			W.Move.LingerSeconds = 1.5f;
			W.Move.Hit = SpellHit(W.Name, 16, 2, 6, DT::Crushing, 50.f, 200.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 1);
			Timing(W, 0.6f, 0.45f, 10.f);
		}
		{ // Ash Ash Gale
			FBabelSpellWord& W = AddWord(L, "Flarelance", LOCTEXT("Flarelance", "Flarelance"),
				LOCTEXT("FlarelanceD", "Spit a lance of fire down a long lane. Fast, far and burning. Kindled."),
				2, 0, 1, EL::Ash, K::Wave, CS::Utter);
			W.Move.Shape = SLane(950.f, 120.f);
			W.Move.Hit = SpellHit(W.Name, 10, 1, 8, DT::Mystical, 20.f, 150.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 1);
			Timing(W, 0.35f, 0.35f, 6.f);
		}
		{ // Hush Hush Ash
			FBabelSpellWord& W = AddWord(L, "GlassCoffin", LOCTEXT("GlassCoffin", "Glass Coffin"),
				LOCTEXT("GlassCoffinD", "Seal your target in ice: it freezes deep, then the glass cracks a second later for the same again. Frosted."),
				1, 2, 0, EL::Hush, K::Zone, CS::Conjure);
			W.Move.Shape = SCircle(150.f);
			W.Move.bPlaceAtTarget = true;
			W.Move.TravelDistance = 700.f;
			W.Move.Hit = SpellHit(W.Name, 8, 1, 6, DT::Mystical, 30.f, 0.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 3);
			W.Move.bEcho = true;
			W.Move.EchoDelay = 1.f;
			W.Move.EchoDamageScale = 1.f;
			Timing(W, 0.45f, 0.4f, 11.f);
		}
		{ // Hush Hush Gale
			FBabelSpellWord& W = AddWord(L, "RimeWind", LOCTEXT("RimeWind", "Rime Wind"),
				LOCTEXT("RimeWindD", "Exhale winter in a wide cone: everything in front is chilled and blown back. Room to breathe. Frosted."),
				0, 2, 1, EL::Hush, K::Burst, CS::Utter);
			W.Move.Shape = SCone(420.f, 40.f);
			W.Move.Hit = SpellHit(W.Name, 5, 1, 6, DT::Mystical, 25.f, 550.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 2);
			Timing(W, 0.3f, 0.35f, 7.f);
		}
		{ // Gale Gale Ash
			FBabelSpellWord& W = AddWord(L, "DustDevil", LOCTEXT("DustDevil", "Dust Devil"),
				LOCTEXT("DustDevilD", "A whirl of hot grit tears down a lane and hangs there for 2s, burning whatever walks through. Stirred."),
				1, 0, 2, EL::Gale, K::Wave, CS::Utter);
			W.Move.Shape = SLane(800.f, 200.f);
			W.Move.LingerSeconds = 2.f;
			W.Move.Hit = SpellHit(W.Name, 7, 1, 6, DT::Physical, 15.f, 100.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.6f, 1);
			Timing(W, 0.3f, 0.3f, 9.f);
		}
		{ // Gale Gale Hush
			FBabelSpellWord& W = AddWord(L, "VeilStep", LOCTEXT("VeilStep", "Veil Step"),
				LOCTEXT("VeilStepD", "Fold into mist and step out behind your target with a burst of cold; hardened for 2s. A spell that moves you. Stirred."),
				0, 1, 2, EL::Gale, K::Blink, CS::Vanish);
			W.Move.Shape = SCircle(220.f);
			W.Move.TravelDistance = 650.f;
			W.Move.bPlaceAtTarget = true;
			W.Move.Hit = SpellHit(W.Name, 6, 1, 4, DT::Mystical, 20.f, 200.f);
			W.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 1);
			W.Move.Buff.Label = W.Name;
			W.Move.Buff.Duration = 2.f;
			W.Move.Buff.DefenseBonus = 30.f;
			Timing(W, 0.2f, 0.25f, 8.f);
		}
		{ // Ash Hush Gale
			FBabelSpellWord& W = AddWord(L, "Firstword", LOCTEXT("Firstword", "Firstword"),
				LOCTEXT("FirstwordD", "The word the Tower was built to say. A ringing wave down a wide lane that answers whatever residue it finds: every reaction, stronger."),
				1, 1, 1, EL::Unity, K::Wave, CS::Utter);
			W.Move.Shape = SLane(1100.f, 220.f);
			W.Move.Hit = SpellHit(W.Name, 14, 2, 8, DT::Mystical, 45.f, 300.f);
			W.Move.bHyperArmor = true;
			Timing(W, 0.65f, 0.5f, 14.f);
		}
		for (FBabelSpellWord& W : L)
		{
			W.Move.Hit.SpellElement = static_cast<uint8>(W.Element);
		}
		return L;
	}

	TArray<FBabelReactionDef> BuildReactions()
	{
		using R = EBabelReaction;
		auto Make = [](R Id, const FText& Name, const FText& Desc, float Scale, const FLinearColor& Color, float Radius)
		{
			FBabelReactionDef D;
			D.Reaction = Id;
			D.Name = Name;
			D.Description = Desc;
			D.DamageScale = Scale;
			D.Color = Color;
			D.Radius = Radius;
			return D;
		};
		TArray<FBabelReactionDef> L;
		L.Add(FBabelReactionDef());
		L.Add(Make(R::Shatter, LOCTEXT("Shatter", "Shatter"), LOCTEXT("ShatterD", "Ash on Frosted: the frost breaks. x1.6 damage and a stagger."),
			1.6f, FLinearColor(0.75f, 0.9f, 1.f), 0.f));
		L.Add(Make(R::Scald, LOCTEXT("Scald", "Scald"), LOCTEXT("ScaldD", "Hush on Kindled: steam bursts out. Sunders and chills everything close."),
			1.25f, FLinearColor(0.9f, 0.9f, 0.85f), 260.f));
		L.Add(Make(R::Wildfire, LOCTEXT("Wildfire", "Wildfire"), LOCTEXT("WildfireD", "Gale on Kindled: the fire leaps. Every enemy nearby starts burning."),
			1.15f, FLinearColor(1.f, 0.45f, 0.1f), 380.f));
		L.Add(Make(R::Updraft, LOCTEXT("Updraft", "Updraft"), LOCTEXT("UpdraftD", "Ash on Stirred: the gust catches fire and throws the body up. x1.35 and a knockdown."),
			1.35f, FLinearColor(1.f, 0.7f, 0.3f), 0.f));
		L.Add(Make(R::Stillwind, LOCTEXT("Stillwind", "Stillwind"), LOCTEXT("StillwindD", "Hush on Stirred: the wind dies. The body freezes where it stands."),
			1.f, FLinearColor(0.55f, 0.8f, 1.f), 0.f));
		L.Add(Make(R::Undertow, LOCTEXT("Undertow", "Undertow"), LOCTEXT("UndertowD", "Gale on Frosted: the cold pulls every enemy nearby into a knot. Line up the next word."),
			1.1f, FLinearColor(0.4f, 0.75f, 0.85f), 450.f));
		return L;
	}

	TArray<FBabelSchoolDef> BuildSchools()
	{
		using S = EBabelSpellSchool;
		auto Make = [](S Id, FName Name, const FText& Text, const FText& Desc, const FText& Rule, const FLinearColor& Color, bool bCrafts)
		{
			FBabelSchoolDef D;
			D.School = Id;
			D.Id = Name;
			D.Name = Text;
			D.Description = Desc;
			D.Rule = Rule;
			D.Color = Color;
			D.bCrafts = bCrafts;
			return D;
		};
		TArray<FBabelSchoolDef> L;
		L.Add(FBabelSchoolDef());
		L.Add(Make(S::Weaver, "Weaver", LOCTEXT("Weaver", "Weaver"),
			LOCTEXT("WeaverD", "Voice syllables on Z, X, V and speak the word on G. Ten words from three sounds; each syllable you hold also feeds you (Ash: damage, Hush: guard, Gale: speed)."),
			LOCTEXT("WeaverR", "Cadence: speak a different word than the last within 5s and the next is 10% stronger (3 stacks). Repeat yourself and it's gone."),
			FLinearColor(0.75f, 0.6f, 1.f), true));
		L.Add(Make(S::Wildmage, "Wildmage", LOCTEXT("Wildmage", "Wildmage"),
			LOCTEXT("WildmageD", "No syllables: a book of three random words on Z, X, V. Every shrine teaches you another random word."),
			LOCTEXT("WildmageR", "Surge: words can come out bigger and 50% stronger (LUCK). Flux: after a cast, a page may turn into a different word."),
			FLinearColor(1.f, 0.55f, 0.85f), false));
		L.Add(Make(S::Glyphwright, "Glyphwright", LOCTEXT("Glyphwright", "Glyphwright"),
			LOCTEXT("GlyphwrightD", "Voice and speak like a Weaver, but every word is written on the floor as a glyph that arms for 2s, then goes off 25% stronger."),
			LOCTEXT("GlyphwrightR", "Dash through a glyph to set it off at once, 30% harder. Write a trap, then run the fight over it."),
			FLinearColor(0.95f, 0.8f, 0.4f), true));
		L.Add(Make(S::Bloodcaller, "Bloodcaller", LOCTEXT("Bloodcaller", "Bloodcaller"),
			LOCTEXT("BloodcallerD", "A book of three words you choose, on Z, X, V. Every word is 15% stronger and its cooldown halved."),
			LOCTEXT("BloodcallerR", "Blood price: each cast costs 6% of your health (never the last of it). A kill with a word gives 4% back."),
			FLinearColor(0.85f, 0.15f, 0.15f), false));
		return L;
	}

	TArray<FBabelPerkDef> BuildPerks()
	{
		using P = EBabelSpellPerk;
		using S = EBabelSpellSchool;
		TArray<FBabelPerkDef> L;
		auto Add = [&L](P Id, FName Name, const FText& Text, const FText& Desc, S School, int32 Max = 1)
		{
			FBabelPerkDef& D = L.AddDefaulted_GetRef();
			D.Perk = Id;
			D.Id = Name;
			D.Name = Text;
			D.Description = Desc;
			D.School = School;
			D.MaxStacks = Max;
		};
		// Syllable ranks belong to the crafting schools (checked in AvailablePerks).
		Add(P::RankAsh, "RankAsh", LOCTEXT("RankAsh", "Deeper Ash"), LOCTEXT("RankAshD", "Ash rank +1: every word with Ash in it hits 6% harder per Ash, and held Ash feeds you more."), S::None, 3);
		Add(P::RankHush, "RankHush", LOCTEXT("RankHush", "Deeper Hush"), LOCTEXT("RankHushD", "Hush rank +1: words with Hush chill one stack deeper and their residue lasts longer."), S::None, 3);
		Add(P::RankGale, "RankGale", LOCTEXT("RankGale", "Deeper Gale"), LOCTEXT("RankGaleD", "Gale rank +1: words with Gale come back 4% sooner per Gale and reach further."), S::None, 3);
		Add(P::CadenceOfMany, "CadenceOfMany", LOCTEXT("CadenceOfMany", "Cadence of Many"), LOCTEXT("CadenceOfManyD", "Cadence holds 5 stacks, each worth 14%."), S::Weaver);
		Add(P::ResonantChord, "ResonantChord", LOCTEXT("ResonantChord", "Resonant Chord"), LOCTEXT("ResonantChordD", "Reactions deal 40% more."), S::Weaver);
		Add(P::LongMemory, "LongMemory", LOCTEXT("LongMemory", "Long Memory"), LOCTEXT("LongMemoryD", "Residue lasts twice as long: more time to find the reaction."), S::Weaver);
		Add(P::PerfectPitch, "PerfectPitch", LOCTEXT("PerfectPitch", "Perfect Pitch"), LOCTEXT("PerfectPitchD", "Speaking Firstword finishes the cooldown of every other word."), S::Weaver);
		Add(P::SurgeTide, "SurgeTide", LOCTEXT("SurgeTide", "Surge Tide"), LOCTEXT("SurgeTideD", "+15% chance to surge."), S::Wildmage);
		Add(P::WildFourth, "WildFourth", LOCTEXT("WildFourth", "Fourth Page"), LOCTEXT("WildFourthD", "A fourth random word, on G."), S::Wildmage);
		Add(P::Fluxcraft, "Fluxcraft", LOCTEXT("Fluxcraft", "Fluxcraft"), LOCTEXT("FluxcraftD", "Each time a page shifts it keeps +15% power (up to +60%)."), S::Wildmage);
		Add(P::ChaosBloom, "ChaosBloom", LOCTEXT("ChaosBloom", "Chaos Bloom"), LOCTEXT("ChaosBloomD", "Surged words echo a moment later."), S::Wildmage);
		Add(P::LuckyDraw, "LuckyDraw", LOCTEXT("LuckyDraw", "Lucky Draw"), LOCTEXT("LuckyDrawD", "A page that shifts is ready to cast at once."), S::Wildmage);
		Add(P::DeepInk, "DeepInk", LOCTEXT("DeepInk", "Deep Ink"), LOCTEXT("DeepInkD", "Glyphs are 25% bigger and wait 1s longer for you."), S::Glyphwright);
		Add(P::Dashwritten, "Dashwritten", LOCTEXT("Dashwritten", "Dashwritten"), LOCTEXT("DashwrittenD", "Dashing through a glyph takes 1.5s off every word's cooldown."), S::Glyphwright);
		Add(P::ChainScript, "ChainScript", LOCTEXT("ChainScript", "Chain Script"), LOCTEXT("ChainScriptD", "A glyph going off sets off every glyph within 500."), S::Glyphwright);
		Add(P::TrailSigils, "TrailSigils", LOCTEXT("TrailSigils", "Trail Sigils"), LOCTEXT("TrailSigilsD", "Every dodge leaves a small Gale glyph where it started (every 3s)."), S::Glyphwright);
		Add(P::RedTithe, "RedTithe", LOCTEXT("RedTithe", "Red Tithe"), LOCTEXT("RedTitheD", "Below half health, words heal you for 20% of their damage."), S::Bloodcaller);
		Add(P::MartyrsFire, "MartyrsFire", LOCTEXT("MartyrsFire", "Martyr's Fire"), LOCTEXT("MartyrsFireD", "Words are up to 30% stronger the more health you've lost."), S::Bloodcaller);
		Add(P::Hemorrhage, "Hemorrhage", LOCTEXT("Hemorrhage", "Hemorrhage"), LOCTEXT("HemorrhageD", "Words open wounds: they bleed, or cut deeper into what's already hurt."), S::Bloodcaller);
		Add(P::VeinWard, "VeinWard", LOCTEXT("VeinWard", "Vein Ward"), LOCTEXT("VeinWardD", "Casting below 35% health hardens you for 3s: hyper armor and +25 defense."), S::Bloodcaller);
		Add(P::EmberTongue, "EmberTongue", LOCTEXT("EmberTongue", "Ember Tongue"), LOCTEXT("EmberTongueD", "Words carrying Ash are 10% bigger per Ash."), S::None);
		Add(P::WinterTongue, "WinterTongue", LOCTEXT("WinterTongue", "Winter Tongue"), LOCTEXT("WinterTongueD", "Words carrying Hush chill one stack deeper."), S::None);
		Add(P::StormTongue, "StormTongue", LOCTEXT("StormTongue", "Storm Tongue"), LOCTEXT("StormTongueD", "Words carrying Gale come back 7% sooner per Gale."), S::None);
		Add(P::Spellblade, "Spellblade", LOCTEXT("Spellblade", "Spellblade"), LOCTEXT("SpellbladeD", "Weapon hits leave the residue of your last word: your blade sets up the reaction."), S::None);
		return L;
	}

	int32 Mod(const FBabelStats& S, EBabelStat Stat) { return FBabelStats::Modifier(S.Get(Stat)); }

	struct FInflection
	{
		FName Word;
		FText Name;
		FText Description;
	};

	const TArray<FInflection>& Inflections()
	{
		static const TArray<FInflection> L = {
			{ "Kilnheart", LOCTEXT("InfKiln", "Second Kiln"), LOCTEXT("InfKilnD", "Kilnheart is 15% wider and leaves the floor burning for 2.5s.") },
			{ "Stillwater", LOCTEXT("InfStill", "Deep Still"), LOCTEXT("InfStillD", "Stillwater lasts 5s, chills three times as deep and wards you for 40.") },
			{ "Tailwind", LOCTEXT("InfTail", "Slipstream"), LOCTEXT("InfTailD", "Tailwind comes back twice as fast and the speed lasts 4s at +40%.") },
			{ "Slagfall", LOCTEXT("InfSlag", "Twin Slag"), LOCTEXT("InfSlagD", "A second fall lands on the same spot 0.8s later, just as hard.") },
			{ "Flarelance", LOCTEXT("InfFlare", "Searing Line"), LOCTEXT("InfFlareD", "The lance leaves its lane burning for 2s and burns twice as deep.") },
			{ "GlassCoffin", LOCTEXT("InfGlass", "Shatterglass"), LOCTEXT("InfGlassD", "The coffin is 60% wider and its crack hits half again as hard.") },
			{ "RimeWind", LOCTEXT("InfRime", "Whiteout"), LOCTEXT("InfRimeD", "Rime Wind blows in a 140-degree arc, chills 3 deep and hardens you for 3s.") },
			{ "DustDevil", LOCTEXT("InfDust", "Cyclone"), LOCTEXT("InfDustD", "Dust Devil hangs for 4s and is 30% wider.") },
			{ "VeilStep", LOCTEXT("InfVeil", "Twinned Veil"), LOCTEXT("InfVeilD", "The cold burst goes off twice and you're hardened for 45 instead of 30.") },
			{ "Firstword", LOCTEXT("InfFirst", "The Name"), LOCTEXT("InfFirstD", "Firstword hits 40% harder down a 30% wider lane.") },
		};
		return L;
	}

	/** Applies a word's Inflection to its base move (before stats). */
	void ApplyInflection(FName WordId, FBabelWeaponArt& M, float& Power, float& Size, float& CooldownScale)
	{
		const FString W = WordId.ToString();
		if (W == TEXT("Kilnheart")) { M.Shape.Radius *= 1.15f; M.LingerSeconds = 2.5f; }
		else if (W == TEXT("Stillwater")) { M.LingerSeconds = 5.f; M.Hit.OnHitStatus.Stacks = 3; M.Buff.DefenseBonus = 40.f; M.Buff.Duration = 5.f; }
		else if (W == TEXT("Tailwind")) { CooldownScale *= 0.5f; M.Buff.Duration = 4.f; M.Buff.MoveSpeedScale = 1.4f; }
		else if (W == TEXT("Slagfall")) { M.bEcho = true; M.EchoDelay = 0.8f; M.EchoDamageScale = 1.f; }
		else if (W == TEXT("Flarelance")) { M.LingerSeconds = 2.f; M.Hit.OnHitStatus.Stacks = 2; }
		else if (W == TEXT("GlassCoffin")) { M.Shape.Radius *= 1.6f; M.EchoDamageScale = 1.5f; }
		else if (W == TEXT("RimeWind")) { M.Shape.ConeHalfAngle = 70.f; M.Hit.OnHitStatus.Stacks = 3; M.Buff.Label = M.Name; M.Buff.Duration = 3.f; M.Buff.DefenseBonus = 20.f; }
		else if (W == TEXT("DustDevil")) { M.LingerSeconds = 4.f; M.Shape.Width *= 1.3f; }
		else if (W == TEXT("VeilStep")) { M.bEcho = true; M.EchoDelay = 0.5f; M.EchoDamageScale = 1.f; M.Buff.DefenseBonus = 45.f; }
		else if (W == TEXT("Firstword")) { Power *= 1.4f; M.Shape.Width *= 1.3f; }
	}

	void ScaleShape(FBabelShapeParams& Shape, float Size)
	{
		Shape.Radius *= Size;
		Shape.InnerRadius *= Size;
		Shape.Width *= Size;
		Shape.Length *= FMath::Lerp(1.f, Size, 0.5f); // lanes grow less long than wide: reach is DEX's job
	}
}

int32 FBabelSpellWord::CountOf(EBabelSpellElement Syllable) const
{
	switch (Syllable)
	{
	case EBabelSpellElement::Ash: return Ash;
	case EBabelSpellElement::Hush: return Hush;
	case EBabelSpellElement::Gale: return Gale;
	default: return 0;
	}
}

void FBabelVoice::Voice(EBabelSpellElement Syllable)
{
	if (Syllable != EBabelSpellElement::Ash && Syllable != EBabelSpellElement::Hush && Syllable != EBabelSpellElement::Gale)
	{
		return;
	}
	if (Held.Num() == Size)
	{
		Held.RemoveAt(0);
	}
	Held.Add(Syllable);
}

int32 FBabelVoice::CountOf(EBabelSpellElement Syllable) const
{
	int32 N = 0;
	for (EBabelSpellElement S : Held) { N += S == Syllable ? 1 : 0; }
	return N;
}

FName FBabelVoice::Word() const
{
	return IsFull() ? BabelSpells::WordFor(CountOf(EBabelSpellElement::Ash), CountOf(EBabelSpellElement::Hush), CountOf(EBabelSpellElement::Gale)) : NAME_None;
}

int32 FBabelCadence::Current(float Now) const
{
	return Now - LastTime <= BabelSpells::CadenceWindow ? Stacks : 0;
}

int32 FBabelCadence::Cast(FName Word, float Now, int32 MaxStacks)
{
	const bool bInWindow = Now - LastTime <= BabelSpells::CadenceWindow;
	int32 Applies = bInWindow ? Stacks : 0;
	if (Word == LastWord)
	{
		// Repeating yourself breaks the rhythm: this cast gets nothing, and the count starts over.
		Applies = 0;
		Stacks = 0;
	}
	else
	{
		Stacks = FMath::Min(MaxStacks, (bInWindow ? Stacks : 0) + 1);
	}
	LastWord = Word;
	LastTime = Now;
	return Applies;
}

namespace BabelSpells
{
	const TArray<FBabelSpellWord>& Words()
	{
		static const TArray<FBabelSpellWord> L = BuildWords();
		return L;
	}

	const FBabelSpellWord* FindWord(FName Id)
	{
		return Words().FindByPredicate([Id](const FBabelSpellWord& W) { return W.Id == Id; });
	}

	FName WordFor(int32 Ash, int32 Hush, int32 Gale)
	{
		if (Ash + Hush + Gale != 3 || Ash < 0 || Hush < 0 || Gale < 0)
		{
			return NAME_None;
		}
		for (const FBabelSpellWord& W : Words())
		{
			if (W.Ash == Ash && W.Hush == Hush && W.Gale == Gale)
			{
				return W.Id;
			}
		}
		return NAME_None;
	}

	const FBabelReactionDef& Reaction(EBabelReaction In)
	{
		static const TArray<FBabelReactionDef> L = BuildReactions();
		const int32 I = static_cast<int32>(In);
		return L.IsValidIndex(I) ? L[I] : L[0];
	}

	EBabelReaction React(EBabelSpellElement Residue, EBabelSpellElement Incoming)
	{
		using R = EBabelReaction;
		if (Residue == EL::None || Residue == EL::Unity || Incoming == EL::None || Residue == Incoming)
		{
			return R::None;
		}
		if (Incoming == EL::Unity)
		{
			// Firstword answers each residue with the reaction its "next" syllable would make.
			switch (Residue)
			{
			case EL::Ash: return R::Wildfire;
			case EL::Hush: return R::Shatter;
			case EL::Gale: return R::Stillwind;
			default: return R::None;
			}
		}
		switch (Residue)
		{
		case EL::Hush: return Incoming == EL::Ash ? R::Shatter : R::Undertow;
		case EL::Ash: return Incoming == EL::Hush ? R::Scald : R::Wildfire;
		case EL::Gale: return Incoming == EL::Ash ? R::Updraft : R::Stillwind;
		default: return R::None;
		}
	}

	const TArray<FBabelSchoolDef>& Schools()
	{
		static const TArray<FBabelSchoolDef> L = BuildSchools();
		return L;
	}

	const FBabelSchoolDef& School(EBabelSpellSchool In)
	{
		const int32 I = static_cast<int32>(In);
		return Schools().IsValidIndex(I) ? Schools()[I] : Schools()[0];
	}

	const TArray<FBabelPerkDef>& Perks()
	{
		static const TArray<FBabelPerkDef> L = BuildPerks();
		return L;
	}

	const FBabelPerkDef* FindPerk(EBabelSpellPerk Perk)
	{
		return Perks().FindByPredicate([Perk](const FBabelPerkDef& D) { return D.Perk == Perk; });
	}

	const FBabelPerkDef* FindPerkById(FName Id)
	{
		return Perks().FindByPredicate([Id](const FBabelPerkDef& D) { return D.Id == Id; });
	}

	FBabelSpellTuning TuningFor(const FBabelSpellCaster& C)
	{
		FBabelSpellTuning T;
		T.Power = FMath::Max(0.6f, 1.f + 0.06f * Mod(C.Stats, EBabelStat::Intelligence));
		T.Size = FMath::Clamp(1.f + 0.05f * Mod(C.Stats, EBabelStat::Strength), 0.75f, 1.6f);
		T.Haste = FMath::Clamp(1.f + 0.04f * Mod(C.Stats, EBabelStat::Dexterity), 0.75f, 1.5f);
		float Surge = 0.03f * FMath::Max(0, Mod(C.Stats, EBabelStat::Luck));
		if (C.School == EBabelSpellSchool::Wildmage)
		{
			Surge += WildSurgeBase + (C.Has(EBabelSpellPerk::SurgeTide) ? 0.15f : 0.f);
		}
		T.SurgeChance = FMath::Clamp(Surge, 0.f, 0.5f);
		return T;
	}

	float ResidueDuration(const FBabelSpellCaster& C)
	{
		const float Hush = 1.f + 0.15f * FMath::Max(0, C.Ranks[static_cast<int32>(EL::Hush)] - 1);
		return ResidueSeconds * Hush * (C.Has(EBabelSpellPerk::LongMemory) ? 2.f : 1.f);
	}

	float ReactionBonus(const FBabelSpellCaster& C)
	{
		return 1.f + (C.Has(EBabelSpellPerk::ResonantChord) ? 0.4f : 0.f);
	}

	bool BuildSpell(FName WordId, const FBabelSpellCaster& C, FBabelWeaponArt& Out)
	{
		const FBabelSpellWord* W = FindWord(WordId);
		if (!W)
		{
			return false;
		}
		Out = W->Move;
		const FBabelSpellTuning T = TuningFor(C);
		const bool bCrafts = School(C.School).bCrafts;

		float Power = T.Power;
		float Size = T.Size;
		float Haste = T.Haste;
		float CooldownScale = 1.f;
		int32 ExtraChill = 0;
		if (C.Inflected.Contains(WordId))
		{
			ApplyInflection(WordId, Out, Power, Size, CooldownScale);
		}

		// Syllable ranks: only the crafting schools grow them, and only the syllables in this word count.
		if (bCrafts)
		{
			Power *= 1.f + 0.06f * W->Ash * FMath::Max(0, C.Ranks[static_cast<int32>(EL::Ash)] - 1);
			ExtraChill += W->Hush > 0 ? FMath::Max(0, C.Ranks[static_cast<int32>(EL::Hush)] - 1) / 2 : 0;
			CooldownScale *= 1.f - 0.04f * W->Gale * FMath::Max(0, C.Ranks[static_cast<int32>(EL::Gale)] - 1);
			Out.TravelDistance *= 1.f + 0.05f * W->Gale * FMath::Max(0, C.Ranks[static_cast<int32>(EL::Gale)] - 1);
		}

		// Shared tongues.
		if (C.Has(EBabelSpellPerk::EmberTongue)) { Size *= 1.f + 0.1f * W->Ash; }
		if (C.Has(EBabelSpellPerk::WinterTongue) && W->Hush > 0) { ExtraChill += 1; }
		if (C.Has(EBabelSpellPerk::StormTongue)) { CooldownScale *= 1.f - 0.07f * W->Gale; }

		// Schools.
		switch (C.School)
		{
		case EBabelSpellSchool::Weaver:
		{
			const float PerStack = C.Has(EBabelSpellPerk::CadenceOfMany) ? 0.14f : CadencePerStack;
			Power *= 1.f + PerStack * FMath::Max(0, C.CadenceStacks);
			break;
		}
		case EBabelSpellSchool::Wildmage:
			Power *= 1.f + FMath::Clamp(C.PageBonus, 0.f, 0.6f);
			break;
		case EBabelSpellSchool::Glyphwright:
			Power *= GlyphPower;
			break;
		case EBabelSpellSchool::Bloodcaller:
			Power *= BloodPower * (1.f + (C.Has(EBabelSpellPerk::MartyrsFire) ? 0.3f * FMath::Clamp(C.MissingHealth, 0.f, 1.f) : 0.f));
			CooldownScale *= BloodCooldownScale;
			if (C.Has(EBabelSpellPerk::Hemorrhage))
			{
				if (!Out.Hit.OnHitStatus.IsSet())
				{
					Out.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 1);
				}
				else
				{
					Out.Hit.MissingHealthPct += 3.f;
				}
			}
			break;
		default:
			break;
		}

		if (C.bSurge)
		{
			Power *= 1.5f;
			Size *= 1.25f;
			if (C.Has(EBabelSpellPerk::ChaosBloom) && !Out.bEcho)
			{
				Out.bEcho = true;
				Out.EchoDelay = 0.6f;
				Out.EchoDamageScale = 0.5f;
			}
		}

		// Apply. Dice stay as written (the swing stays small); the fixed part carries the scaling.
		Out.Hit.BaseDamage = FMath::Max(1, FMath::RoundToInt(Out.Hit.BaseDamage * Power));
		Out.Hit.PoiseDamage *= Power;
		ScaleShape(Out.Shape, Size);
		Out.TravelDistance *= FMath::Lerp(1.f, Haste, 0.5f);
		Out.Windup = FMath::Max(0.15f, Out.Windup / Haste);
		Out.Recovery = FMath::Max(0.15f, Out.Recovery / Haste);
		Out.Cooldown = FMath::Max(1.5f, Out.Cooldown * CooldownScale / Haste);
		if (ExtraChill > 0 && Out.Hit.OnHitStatus.Status == EBabelStatus::Chill)
		{
			Out.Hit.OnHitStatus.Stacks = FMath::Clamp(Out.Hit.OnHitStatus.Stacks + ExtraChill, 1, 5);
		}

		// Glyphwright: the word is written on the floor instead. Same shape, no travel, arms and waits.
		if (C.School == EBabelSpellSchool::Glyphwright)
		{
			const bool bDeep = C.Has(EBabelSpellPerk::DeepInk);
			if (bDeep)
			{
				ScaleShape(Out.Shape, 1.25f);
			}
			const bool bRound = Out.Shape.Shape == EBabelTelegraphShape::Circle || Out.Shape.Shape == EBabelTelegraphShape::Ring;
			Out.Kind = EBabelArtKind::Zone;
			Out.bPlaceAtTarget = bRound;
			Out.TravelDistance = bRound ? 550.f : 0.f;
			Out.ArmSeconds = GlyphArmSeconds + (bDeep ? 1.f : 0.f);
			Out.Windup = FMath::Min(Out.Windup, 0.25f);
			Out.CastStyle = EBabelCastStyle::Inscribe;
			Out.bHyperArmor = false;
		}
		else if (C.School == EBabelSpellSchool::Bloodcaller)
		{
			Out.CastStyle = EBabelCastStyle::Offering;
		}

		if (C.bSurge)
		{
			Out.Name = FText::Format(LOCTEXT("SurgedFmt", "{0} (surged)"), W->Name);
			Out.Hit.DisplayName = Out.Name;
		}
		return true;
	}

	FText InflectionName(FName WordId)
	{
		const FInflection* F = Inflections().FindByPredicate([WordId](const FInflection& X) { return X.Word == WordId; });
		return F ? F->Name : FText::GetEmpty();
	}

	FText InflectionDescription(FName WordId)
	{
		const FInflection* F = Inflections().FindByPredicate([WordId](const FInflection& X) { return X.Word == WordId; });
		return F ? F->Description : FText::GetEmpty();
	}

	FName InflectOption(FName WordId) { return FName(*FString::Printf(TEXT("Inflect.%s"), *WordId.ToString())); }
	FName ImbueOption(FName ImbueId) { return FName(*FString::Printf(TEXT("Imbue.%s"), *ImbueId.ToString())); }

	namespace
	{
		FName ParsePrefixed(FName Option, const TCHAR* Prefix)
		{
			FString Kind, Rest;
			return Option.ToString().Split(TEXT("."), &Kind, &Rest) && Kind == Prefix ? FName(*Rest) : NAME_None;
		}
	}

	FName ParseInflectOption(FName Option)
	{
		const FName W = ParsePrefixed(Option, TEXT("Inflect"));
		return FindWord(W) ? W : NAME_None;
	}

	FName ParseImbueOption(FName Option)
	{
		return ParsePrefixed(Option, TEXT("Imbue"));
	}

	FName SchoolOption(EBabelSpellSchool In) { return FName(*FString::Printf(TEXT("School.%s"), *School(In).Id.ToString())); }

	FName PerkOption(EBabelSpellPerk Perk)
	{
		const FBabelPerkDef* D = FindPerk(Perk);
		return D ? FName(*FString::Printf(TEXT("Perk.%s"), *D->Id.ToString())) : NAME_None;
	}

	FName WordOption(FName WordId) { return FName(*FString::Printf(TEXT("Word.%s"), *WordId.ToString())); }

	bool ParseOption(FName Option, EBabelSpellSchool& OutSchool, EBabelSpellPerk& OutPerk, FName& OutWord)
	{
		OutSchool = EBabelSpellSchool::None;
		OutPerk = EBabelSpellPerk::None;
		OutWord = NAME_None;
		FString Kind, Rest;
		if (!Option.ToString().Split(TEXT("."), &Kind, &Rest))
		{
			return false;
		}
		const FName Id(*Rest);
		if (Kind == TEXT("School"))
		{
			for (const FBabelSchoolDef& S : Schools())
			{
				if (S.School != EBabelSpellSchool::None && S.Id == Id) { OutSchool = S.School; return true; }
			}
		}
		else if (Kind == TEXT("Perk"))
		{
			if (const FBabelPerkDef* D = FindPerkById(Id)) { OutPerk = D->Perk; return true; }
		}
		else if (Kind == TEXT("Word"))
		{
			if (FindWord(Id)) { OutWord = Id; return true; }
		}
		return false;
	}

	TArray<EBabelSpellPerk> AvailablePerks(const FBabelSpellCaster& C)
	{
		TArray<EBabelSpellPerk> Out;
		if (C.School == EBabelSpellSchool::None)
		{
			return Out;
		}
		const bool bCrafts = School(C.School).bCrafts;
		for (const FBabelPerkDef& D : Perks())
		{
			const bool bRank = D.Perk == EBabelSpellPerk::RankAsh || D.Perk == EBabelSpellPerk::RankHush || D.Perk == EBabelSpellPerk::RankGale;
			if (bRank && !bCrafts)
			{
				continue;
			}
			if (D.School != EBabelSpellSchool::None && D.School != C.School)
			{
				continue;
			}
			if (C.PerkStacks(D.Perk) >= D.MaxStacks)
			{
				continue;
			}
			Out.Add(D.Perk);
		}
		return Out;
	}

	FString ElementName(EBabelSpellElement E)
	{
		switch (E)
		{
		case EL::Ash: return TEXT("Ash");
		case EL::Hush: return TEXT("Hush");
		case EL::Gale: return TEXT("Gale");
		case EL::Unity: return TEXT("Unity");
		default: return TEXT("-");
		}
	}

	FLinearColor ElementColor(EBabelSpellElement E)
	{
		switch (E)
		{
		case EL::Ash: return FLinearColor(1.f, 0.42f, 0.1f);
		case EL::Hush: return FLinearColor(0.55f, 0.8f, 1.f);
		case EL::Gale: return FLinearColor(0.6f, 0.95f, 0.6f);
		case EL::Unity: return FLinearColor(0.95f, 0.85f, 0.5f);
		default: return FLinearColor(0.5f, 0.5f, 0.5f);
		}
	}

	FString ResidueName(EBabelSpellElement E)
	{
		switch (E)
		{
		case EL::Ash: return TEXT("Kindled");
		case EL::Hush: return TEXT("Frosted");
		case EL::Gale: return TEXT("Stirred");
		default: return FString();
		}
	}

	FString Spelling(const FBabelSpellWord& W)
	{
		FString S;
		for (int32 i = 0; i < W.Ash; ++i) { S += TEXT("A "); }
		for (int32 i = 0; i < W.Hush; ++i) { S += TEXT("H "); }
		for (int32 i = 0; i < W.Gale; ++i) { S += TEXT("G "); }
		return S.TrimEnd();
	}
}

#undef LOCTEXT_NAMESPACE
