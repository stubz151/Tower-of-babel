#include "Misc/AutomationTest.h"
#include "Magic/BabelSpells.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelSpellTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	FBabelSpellCaster Caster(EBabelSpellSchool School, int32 Str = 10, int32 Dex = 10, int32 Int = 10, int32 Luck = 10)
	{
		FBabelSpellCaster C;
		C.School = School;
		C.Stats.Strength = Str;
		C.Stats.Dexterity = Dex;
		C.Stats.Intelligence = Int;
		C.Stats.Luck = Luck;
		C.Perks.Init(0, static_cast<int32>(EBabelSpellPerk::Count));
		return C;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpellWordsTest, "Babel.Magic.Words", BabelSpellTestFlags)
bool FBabelSpellWordsTest::RunTest(const FString& Parameters)
{
	const TArray<FBabelSpellWord>& Words = BabelSpells::Words();
	TestEqual(TEXT("ten words: every multiset of three syllables"), Words.Num(), 10);
	TSet<FName> Ids;
	for (const FBabelSpellWord& W : Words)
	{
		const FString Id = W.Id.ToString();
		Ids.Add(W.Id);
		TestEqual(*(Id + TEXT(": three syllables")), W.Ash + W.Hush + W.Gale, 3);
		TestTrue(*(Id + TEXT(": made of its own syllables")), BabelSpells::WordFor(W.Ash, W.Hush, W.Gale) == W.Id);
		TestTrue(*(Id + TEXT(": hit carries the element")), W.Move.Hit.SpellElement == static_cast<uint8>(W.Element));
		TestFalse(*(Id + TEXT(": named and described")), W.Name.IsEmpty() || W.Description.IsEmpty());
		TestTrue(*(Id + TEXT(": one shape, not a volley")), W.Move.Kind != EBabelArtKind::Volley && W.Move.Count <= 1);
		// The element is the syllable it has most of; one of each is Unity.
		const int32 Most = FMath::Max3(W.Ash, W.Hush, W.Gale);
		if (Most == 1)
		{
			TestTrue(*(Id + TEXT(": one of each is Unity")), W.Element == EBabelSpellElement::Unity);
		}
		else
		{
			TestEqual(*(Id + TEXT(": element is the dominant syllable")), W.CountOf(W.Element), Most);
		}
	}
	TestEqual(TEXT("ids unique"), Ids.Num(), 10);
	TestTrue(TEXT("two syllables make no word"), BabelSpells::WordFor(1, 1, 0).IsNone());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpellVoiceTest, "Babel.Magic.Voice", BabelSpellTestFlags)
bool FBabelSpellVoiceTest::RunTest(const FString& Parameters)
{
	using EL = EBabelSpellElement;
	FBabelVoice V;
	V.Voice(EL::Ash);
	V.Voice(EL::Hush);
	TestTrue(TEXT("two held is no word"), V.Word().IsNone());
	V.Voice(EL::Ash);
	TestTrue(TEXT("A H A is Slagfall (order doesn't matter)"), V.Word() == FName(TEXT("Slagfall")));
	V.Voice(EL::Gale);
	TestEqual(TEXT("oldest pushed out"), V.Held.Num(), 3);
	TestTrue(TEXT("H A G is Firstword"), V.Word() == FName(TEXT("Firstword")));
	V.Voice(EL::Unity);
	TestTrue(TEXT("Unity is not a syllable"), V.Word() == FName(TEXT("Firstword")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpellReactTest, "Babel.Magic.Reactions", BabelSpellTestFlags)
bool FBabelSpellReactTest::RunTest(const FString& Parameters)
{
	using EL = EBabelSpellElement;
	using R = EBabelReaction;
	TestTrue(TEXT("Ash on frost shatters"), BabelSpells::React(EL::Hush, EL::Ash) == R::Shatter);
	TestTrue(TEXT("Hush on fire scalds"), BabelSpells::React(EL::Ash, EL::Hush) == R::Scald);
	TestTrue(TEXT("Gale on fire spreads"), BabelSpells::React(EL::Ash, EL::Gale) == R::Wildfire);
	TestTrue(TEXT("Ash on a gust lifts"), BabelSpells::React(EL::Gale, EL::Ash) == R::Updraft);
	TestTrue(TEXT("Hush on a gust freezes"), BabelSpells::React(EL::Gale, EL::Hush) == R::Stillwind);
	TestTrue(TEXT("Gale on frost pulls"), BabelSpells::React(EL::Hush, EL::Gale) == R::Undertow);
	TestTrue(TEXT("same element: no reaction"), BabelSpells::React(EL::Ash, EL::Ash) == R::None);
	TestTrue(TEXT("nothing there: no reaction"), BabelSpells::React(EL::None, EL::Ash) == R::None);
	for (EL Residue : { EL::Ash, EL::Hush, EL::Gale })
	{
		TestTrue(TEXT("Firstword answers every residue"), BabelSpells::React(Residue, EL::Unity) != R::None);
	}
	// Every reaction is reachable, named, and the damage ones hit harder.
	TSet<uint8> Seen;
	for (EL A : { EL::Ash, EL::Hush, EL::Gale })
	{
		for (EL B : { EL::Ash, EL::Hush, EL::Gale })
		{
			Seen.Add(uint8(BabelSpells::React(A, B)));
		}
	}
	Seen.Remove(uint8(R::None));
	TestEqual(TEXT("six reactions from three syllables"), Seen.Num(), int32(R::Count) - 1);
	for (uint8 i = 1; i < uint8(R::Count); ++i)
	{
		const FBabelReactionDef& D = BabelSpells::Reaction(static_cast<R>(i));
		TestFalse(TEXT("reaction named"), D.Name.IsEmpty() || D.Description.IsEmpty());
		TestTrue(TEXT("reactions never weaken a hit"), D.DamageScale >= 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpellCadenceTest, "Babel.Magic.Cadence", BabelSpellTestFlags)
bool FBabelSpellCadenceTest::RunTest(const FString& Parameters)
{
	FBabelCadence C;
	TestEqual(TEXT("first word: nothing yet"), C.Cast("Kilnheart", 0.f, 3), 0);
	TestEqual(TEXT("a different word gets one"), C.Cast("RimeWind", 1.f, 3), 1);
	TestEqual(TEXT("and another gets two"), C.Cast("Tailwind", 2.f, 3), 2);
	TestEqual(TEXT("caps"), C.Cast("Slagfall", 3.f, 3), 3);
	TestEqual(TEXT("still capped"), C.Cast("Flarelance", 4.f, 3), 3);
	TestEqual(TEXT("repeating yourself gets nothing"), C.Cast("Flarelance", 5.f, 3), 0);
	TestEqual(TEXT("and starts over"), C.Stacks, 0);
	C.Cast("Kilnheart", 6.f, 3);
	TestEqual(TEXT("silence breaks the rhythm"), C.Cast("RimeWind", 6.f + BabelSpells::CadenceWindow + 0.1f, 3), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpellStatsTest, "Babel.Magic.StatsShapeWords", BabelSpellTestFlags)
bool FBabelSpellStatsTest::RunTest(const FString& Parameters)
{
	using S = EBabelSpellSchool;
	FBabelWeaponArt Base, Smart, Strong, Quick;
	TestTrue(TEXT("builds"), BabelSpells::BuildSpell("Kilnheart", Caster(S::Weaver), Base));
	BabelSpells::BuildSpell("Kilnheart", Caster(S::Weaver, 10, 10, 20), Smart);
	BabelSpells::BuildSpell("Kilnheart", Caster(S::Weaver, 20), Strong);
	BabelSpells::BuildSpell("Kilnheart", Caster(S::Weaver, 10, 20), Quick);
	TestTrue(TEXT("INT is power"), Smart.Hit.BaseDamage > Base.Hit.BaseDamage);
	TestTrue(TEXT("STR is size"), Strong.Shape.Radius > Base.Shape.Radius);
	TestTrue(TEXT("DEX is speed"), Quick.Cooldown < Base.Cooldown && Quick.Windup < Base.Windup);
	TestTrue(TEXT("LUCK is surge"), BabelSpells::TuningFor(Caster(S::Weaver, 10, 10, 10, 20)).SurgeChance > BabelSpells::TuningFor(Caster(S::Weaver)).SurgeChance);
	TestTrue(TEXT("Wildmage surges without luck"), BabelSpells::TuningFor(Caster(S::Wildmage)).SurgeChance > 0.f);

	FBabelSpellCaster Surged = Caster(S::Weaver);
	Surged.bSurge = true;
	FBabelWeaponArt Big;
	BabelSpells::BuildSpell("Kilnheart", Surged, Big);
	TestTrue(TEXT("a surge is bigger and stronger"), Big.Hit.BaseDamage > Base.Hit.BaseDamage && Big.Shape.Radius > Base.Shape.Radius);

	FBabelSpellCaster Cadenced = Caster(S::Weaver);
	Cadenced.CadenceStacks = 3;
	FBabelWeaponArt InRhythm;
	BabelSpells::BuildSpell("Kilnheart", Cadenced, InRhythm);
	TestTrue(TEXT("cadence adds power"), InRhythm.Hit.BaseDamage > Base.Hit.BaseDamage);

	FBabelWeaponArt Blood;
	BabelSpells::BuildSpell("Kilnheart", Caster(S::Bloodcaller), Blood);
	TestTrue(TEXT("blood: half the cooldown"), Blood.Cooldown < Base.Cooldown * 0.6f);
	TestTrue(TEXT("blood: stronger"), Blood.Hit.BaseDamage > Base.Hit.BaseDamage);
	TestTrue(TEXT("blood: an offering"), Blood.CastStyle == EBabelCastStyle::Offering);

	FBabelWeaponArt Glyph;
	BabelSpells::BuildSpell("Flarelance", Caster(S::Glyphwright), Glyph);
	TestTrue(TEXT("glyph: written on the floor"), Glyph.Kind == EBabelArtKind::Zone && Glyph.ArmSeconds > 0.f);
	TestTrue(TEXT("glyph: inscribed"), Glyph.CastStyle == EBabelCastStyle::Inscribe);
	FBabelWeaponArt RoundGlyph;
	BabelSpells::BuildSpell("Kilnheart", Caster(S::Glyphwright), RoundGlyph);
	TestTrue(TEXT("round glyphs go where you aim"), RoundGlyph.bPlaceAtTarget);

	// Ranks only feed the words that carry the syllable.
	FBabelSpellCaster Ranked = Caster(S::Weaver);
	Ranked.Ranks[1] = 4;
	FBabelWeaponArt AshRanked, HushRanked, HushBase;
	BabelSpells::BuildSpell("Kilnheart", Ranked, AshRanked);
	BabelSpells::BuildSpell("Stillwater", Ranked, HushRanked);
	BabelSpells::BuildSpell("Stillwater", Caster(S::Weaver), HushBase);
	TestTrue(TEXT("Ash rank feeds Ash words"), AshRanked.Hit.BaseDamage > Base.Hit.BaseDamage);
	TestEqual(TEXT("and not Hush words"), HushRanked.Hit.BaseDamage, HushBase.Hit.BaseDamage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSpellSchoolsTest, "Babel.Magic.SchoolsAndPerks", BabelSpellTestFlags)
bool FBabelSpellSchoolsTest::RunTest(const FString& Parameters)
{
	using S = EBabelSpellSchool;
	for (uint8 i = 1; i < uint8(S::Count); ++i)
	{
		const FBabelSchoolDef& D = BabelSpells::School(static_cast<S>(i));
		TestTrue(TEXT("school def matches"), D.School == static_cast<S>(i));
		TestFalse(TEXT("school described"), D.Name.IsEmpty() || D.Description.IsEmpty() || D.Rule.IsEmpty());

		// Every school has perks of its own, and only sees its own.
		const TArray<EBabelSpellPerk> Avail = BabelSpells::AvailablePerks(Caster(static_cast<S>(i)));
		int32 Own = 0;
		for (EBabelSpellPerk P : Avail)
		{
			const FBabelPerkDef* Def = BabelSpells::FindPerk(P);
			TestTrue(TEXT("perk known"), Def != nullptr);
			if (Def)
			{
				TestTrue(TEXT("no other school's perks"), Def->School == S::None || Def->School == static_cast<S>(i));
				Own += Def->School == static_cast<S>(i) ? 1 : 0;
			}
		}
		TestTrue(TEXT("at least four of its own"), Own >= 4);
		const bool bRanks = Avail.Contains(EBabelSpellPerk::RankAsh);
		TestTrue(TEXT("only crafting schools rank syllables"), bRanks == D.bCrafts);

		// Option ids round-trip.
		EBabelSpellSchool OutS;
		EBabelSpellPerk OutP;
		FName OutW;
		TestTrue(TEXT("school option parses"), BabelSpells::ParseOption(BabelSpells::SchoolOption(static_cast<S>(i)), OutS, OutP, OutW) && OutS == static_cast<S>(i));
	}
	TestTrue(TEXT("no school, no perks"), BabelSpells::AvailablePerks(Caster(S::None)).Num() == 0);
	EBabelSpellSchool OutS;
	EBabelSpellPerk OutP;
	FName OutW;
	TestTrue(TEXT("perk option parses"), BabelSpells::ParseOption(BabelSpells::PerkOption(EBabelSpellPerk::Spellblade), OutS, OutP, OutW) && OutP == EBabelSpellPerk::Spellblade);
	TestTrue(TEXT("word option parses"), BabelSpells::ParseOption(BabelSpells::WordOption("VeilStep"), OutS, OutP, OutW) && OutW == FName(TEXT("VeilStep")));
	TestFalse(TEXT("junk doesn't"), BabelSpells::ParseOption("Perk.Nonsense", OutS, OutP, OutW));

	// A maxed perk leaves the pool.
	FBabelSpellCaster Maxed = Caster(S::Weaver);
	Maxed.Perks[static_cast<int32>(EBabelSpellPerk::RankAsh)] = 3;
	TestFalse(TEXT("maxed rank not offered"), BabelSpells::AvailablePerks(Maxed).Contains(EBabelSpellPerk::RankAsh));
	return true;
}

#endif
