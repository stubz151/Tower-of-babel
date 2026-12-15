#include "Misc/AutomationTest.h"
#include "Magic/BabelImbues.h"
#include "Magic/BabelSpells.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelImbueTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	FBabelImbueHit HitOf(EBabelImbueSlot Kind, float Now = 0.f)
	{
		FBabelImbueHit H;
		H.Kind = Kind;
		H.Now = Now;
		return H;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelImbueCatalogTest, "Babel.Magic.Imbues.Catalog", BabelImbueTestFlags)
bool FBabelImbueCatalogTest::RunTest(const FString& Parameters)
{
	int32 PerSlot[4] = { 0, 0, 0, 0 };
	for (const FBabelImbueDef& D : BabelImbues::Imbues())
	{
		const FString Id = D.Id.ToString();
		++PerSlot[static_cast<int32>(D.Slot)];
		TestTrue(*(Id + TEXT(": found")), BabelImbues::Find(D.Imbue) == &D && BabelImbues::FindById(D.Id) == &D);
		TestFalse(*(Id + TEXT(": named")), D.Name.IsEmpty());
		TestFalse(*(Id + TEXT(": the number is filled in")), BabelImbues::Describe(D.Imbue, 2).Contains(TEXT("{0}")));
		TestTrue(*(Id + TEXT(": ranks never get worse")), D.Values[1] >= D.Values[0] && D.Values[2] >= D.Values[1]);
	}
	TestEqual(TEXT("every imbue in the table"), BabelImbues::Imbues().Num(), int32(EBabelImbue::Count) - 1);
	for (int32 s = 0; s < 4; ++s)
	{
		TestTrue(TEXT("three or more choices per slot"), PerSlot[s] >= 3);
	}
	FBabelAttack Light, Heavy, Dash;
	Heavy.bIsHeavy = true;
	Dash.bIsHeavy = true;
	Dash.bDashStrike = true;
	TestTrue(TEXT("light"), BabelImbues::KindOf(Light) == EBabelImbueSlot::Light);
	TestTrue(TEXT("heavy"), BabelImbues::KindOf(Heavy) == EBabelImbueSlot::Heavy);
	TestTrue(TEXT("a dash strike counts as a dash"), BabelImbues::KindOf(Dash) == EBabelImbueSlot::Dash);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelImbueProcTest, "Babel.Magic.Imbues.Procs", BabelImbueTestFlags)
bool FBabelImbueProcTest::RunTest(const FString& Parameters)
{
	using EL = EBabelSpellElement;
	FBabelImbueLoadout L;
	TestTrue(TEXT("equip"), BabelImbues::Equip(L, EBabelImbue::EmberEdge));
	FBabelImbueState S;
	TestFalse(TEXT("1st light: nothing"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).Fired());
	TestFalse(TEXT("a heavy doesn't count toward the light rhythm"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Heavy)).Fired());
	TestFalse(TEXT("2nd light: nothing"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).Fired());
	const FBabelImbueProc Third = BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light));
	TestTrue(TEXT("3rd light flares and Kindles"), Third.BonusDamage > 0 && Third.Residue == EL::Ash);

	// Ranks, then a swap in the same slot starts over.
	TestTrue(TEXT("rank 2"), BabelImbues::Equip(L, EBabelImbue::EmberEdge));
	TestTrue(TEXT("rank 3"), BabelImbues::Equip(L, EBabelImbue::EmberEdge));
	TestFalse(TEXT("no rank 4"), BabelImbues::Equip(L, EBabelImbue::EmberEdge));
	TestTrue(TEXT("swap"), BabelImbues::Equip(L, EBabelImbue::RimeEdge));
	TestTrue(TEXT("swapped in at rank 1"), L.In(EBabelImbueSlot::Light) == EBabelImbue::RimeEdge && L.RankIn(EBabelImbueSlot::Light) == 1);
	TestTrue(TEXT("rime chills every light"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).Status == EBabelStatus::Chill);

	// Glacier Fall wants a chilled body.
	BabelImbues::Equip(L, EBabelImbue::GlacierFall);
	FBabelImbueHit Cold = HitOf(EBabelImbueSlot::Heavy);
	TestFalse(TEXT("glacier: warm body, nothing"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Heavy)).Fired());
	Cold.bVictimChilled = true;
	const FBabelImbueProc Glacier = BabelImbues::Evaluate(L, S, Cold);
	TestTrue(TEXT("glacier: chilled body, harder and frozen"), Glacier.DamageScale > 1.f && Glacier.FreezeSeconds > 0.f);

	// Mist Cut gives a dash back, but not every time.
	BabelImbues::Equip(L, EBabelImbue::MistCut);
	TestTrue(TEXT("mist cut refunds"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Dash, 10.f)).bRefundDash);
	TestFalse(TEXT("not again so soon"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Dash, 11.f)).bRefundDash);
	TestTrue(TEXT("after the cooldown"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Dash, 10.f + BabelImbues::MistCutCooldown)).bRefundDash);

	// Thunderhead calls one telegraphed circle.
	BabelImbues::Equip(L, EBabelImbue::Thunderhead);
	const FBabelImbueProc Thunder = BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Heavy));
	TestTrue(TEXT("thunderhead calls a circle"), Thunder.Area.bSet && Thunder.Area.Delay > 0.f && Thunder.Area.Hit.bIsSkill);
	TestTrue(TEXT("the proc carries an element"), Thunder.Area.Hit.SpellElement == static_cast<uint8>(EL::Gale));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelImbueRiteTest, "Babel.Magic.Imbues.Rites", BabelImbueTestFlags)
bool FBabelImbueRiteTest::RunTest(const FString& Parameters)
{
	using EL = EBabelSpellElement;
	FBabelImbueLoadout L;
	FBabelImbueState S;
	BabelImbues::Equip(L, EBabelImbue::Wordsworn);
	TestFalse(TEXT("no word, no charge"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).Fired());
	BabelImbues::OnWordCast(L, S, EL::Hush);
	TestEqual(TEXT("rank 1: two charges"), S.WordswornCharges, 2);
	const FBabelImbueProc A = BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Heavy));
	TestTrue(TEXT("charged hit carries the word's residue"), A.BonusDamage > 0 && A.Residue == EL::Hush);
	BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light));
	TestEqual(TEXT("spent"), S.WordswornCharges, 0);
	BabelImbues::OnWordCast(L, S, EL::Unity);
	TestTrue(TEXT("Firstword charges without a residue"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).Residue == EL::None);

	BabelImbues::Equip(L, EBabelImbue::ResonantSteel);
	TestTrue(TEXT("rite slot swapped"), L.In(EBabelImbueSlot::Rite) == EBabelImbue::ResonantSteel);
	TestEqual(TEXT("no residue, no resonance"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).ResonanceScale, 0.f);
	FBabelImbueHit Marked = HitOf(EBabelImbueSlot::Light);
	Marked.VictimResidue = EL::Ash;
	TestTrue(TEXT("residue resonates"), BabelImbues::Evaluate(L, S, Marked).ResonanceScale > 0.f);

	BabelImbues::Equip(L, EBabelImbue::SteelCadence);
	TestTrue(TEXT("steel cadence refunds word cooldowns"), BabelImbues::Evaluate(L, S, HitOf(EBabelImbueSlot::Light)).WordCooldownRefund > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelInflectionTest, "Babel.Magic.Inflections", BabelImbueTestFlags)
bool FBabelInflectionTest::RunTest(const FString& Parameters)
{
	FBabelSpellCaster C;
	C.School = EBabelSpellSchool::Weaver;
	C.Perks.Init(0, static_cast<int32>(EBabelSpellPerk::Count));
	for (const FBabelSpellWord& W : BabelSpells::Words())
	{
		TestFalse(*(W.Id.ToString() + TEXT(": has an inflection")), BabelSpells::InflectionName(W.Id).IsEmpty() || BabelSpells::InflectionDescription(W.Id).IsEmpty());
		TestTrue(TEXT("option round-trips"), BabelSpells::ParseInflectOption(BabelSpells::InflectOption(W.Id)) == W.Id);
	}
	FBabelWeaponArt Plain, Twin;
	BabelSpells::BuildSpell("Slagfall", C, Plain);
	C.Inflected.Add("Slagfall");
	BabelSpells::BuildSpell("Slagfall", C, Twin);
	TestTrue(TEXT("Twin Slag falls twice"), !Plain.bEcho && Twin.bEcho);

	FBabelWeaponArt Wind, Slip;
	BabelSpells::BuildSpell("Tailwind", C, Wind);
	C.Inflected.Add("Tailwind");
	BabelSpells::BuildSpell("Tailwind", C, Slip);
	TestTrue(TEXT("Slipstream comes back sooner"), Slip.Cooldown < Wind.Cooldown);

	FBabelWeaponArt Word, Name;
	BabelSpells::BuildSpell("Firstword", C, Word);
	C.Inflected.Add("Firstword");
	BabelSpells::BuildSpell("Firstword", C, Name);
	TestTrue(TEXT("The Name hits harder"), Name.Hit.BaseDamage > Word.Hit.BaseDamage);
	TestTrue(TEXT("still one shape"), Name.Count <= 1);
	TestTrue(TEXT("junk is no inflection"), BabelSpells::ParseInflectOption("Inflect.Nothing").IsNone());
	TestTrue(TEXT("imbue option round-trips"), BabelSpells::ParseImbueOption(BabelSpells::ImbueOption("Galecut")) == FName(TEXT("Galecut")));
	return true;
}

#endif
