#include "Misc/AutomationTest.h"
#include "Data/BabelSkillCatalog.h"
#include "Data/BabelSpellcraft.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelCraftTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFormulaCatalogTest, "Babel.Spells.Spellcraft.Formulas", BabelCraftTestFlags)
bool FBabelFormulaCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	TMap<EBabelArcanePath, int32> PerPath;
	for (const FBabelFormulaDef& F : BabelSpellcraft::Formulas())
	{
		TestFalse(*FString::Printf(TEXT("%s unique"), *F.Id.ToString()), Ids.Contains(F.Id));
		Ids.Add(F.Id);
		TestTrue(*FString::Printf(TEXT("%s: two or three spells"), *F.Id.ToString()), F.Sequence.Num() >= 2 && F.Sequence.Num() <= FBabelFormulaTracker::Memory);
		for (const FName& S : F.Sequence)
		{
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(S);
			TestTrue(*FString::Printf(TEXT("%s: %s is an Arcane spell"), *F.Id.ToString(), *S.ToString()), Def && Def->School == EBabelSkillSchool::Arcane);
			TestTrue(*FString::Printf(TEXT("%s: %s walks a path"), *F.Id.ToString(), *S.ToString()), BabelSpellcraft::PathOf(S) != EBabelArcanePath::None);
		}
		PerPath.FindOrAdd(F.Path)++;
	}
	for (const EBabelArcanePath P : { EBabelArcanePath::Kiln, EBabelArcanePath::Rime, EBabelArcanePath::Glass, EBabelArcanePath::None })
	{
		TestTrue(TEXT("every path, and the crossings, have three or more"), PerPath.FindRef(P) >= 3);
	}
	// Every Arcane spell is on a path.
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		if (Def.School == EBabelSkillSchool::Arcane)
		{
			TestTrue(*FString::Printf(TEXT("%s walks a path"), *Def.Id.ToString()), BabelSpellcraft::PathOf(Def.Id) != EBabelArcanePath::None);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFormulaTrackerTest, "Babel.Spells.Spellcraft.Tracker", BabelCraftTestFlags)
bool FBabelFormulaTrackerTest::RunTest(const FString& Parameters)
{
	FBabelFormulaTracker T;
	TestNull(TEXT("one spell is nothing"), T.Cast(TEXT("GravityWell"), 0.f));
	const FBabelFormulaDef* F = T.Cast(TEXT("MeteorCall"), 1.f);
	TestTrue(TEXT("Gravity Well > Meteor Call is Falling Sky"), F && F->Id == TEXT("FallingSky"));
	TestNull(TEXT("a completed formula clears memory"), T.Cast(TEXT("MeteorCall"), 1.5f));

	T.Reset();
	T.Cast(TEXT("GravityWell"), 0.f);
	TestNull(TEXT("too slow breaks the chain"), T.Cast(TEXT("MeteorCall"), 3.5f));

	T.Reset();
	T.Cast(TEXT("MeteorCall"), 0.f);
	TestNull(TEXT("order matters"), T.Cast(TEXT("GravityWell"), 1.f));

	T.Reset();
	T.Cast(TEXT("GravityWell"), 0.f);
	T.Cast(TEXT("Wyrmclaw"), 0.5f);
	TestNull(TEXT("another spell in between breaks it"), T.Cast(TEXT("MeteorCall"), 1.f));

	T.Reset();
	T.Cast(TEXT("FrostNova"), 0.f);
	T.Cast(TEXT("GravityWell"), 1.f);
	const FBabelFormulaDef* Long = T.Cast(TEXT("BindingGlyph"), 2.f);
	TestTrue(TEXT("the longest formula wins (Still Winter over Gather and Bind)"), Long && Long->Id == TEXT("StillWinter"));

	// Walking the path pays more.
	const FBabelFormulaDef* Kindling = BabelSpellcraft::FindFormula(TEXT("Kindling"));
	if (TestNotNull(TEXT("Kindling"), Kindling))
	{
		FBabelWeaponArt Meteor;
		Meteor.Hit.BaseDamage = 10;
		Meteor.Hit.DiceCount = 2;
		Meteor.ArmSeconds = 1.f;
		FBabelWeaponArt Plain = Meteor, Walked = Meteor;
		BabelSpellcraft::ApplyFormula(*Kindling, EBabelArcanePath::None, Plain);
		BabelSpellcraft::ApplyFormula(*Kindling, EBabelArcanePath::Kiln, Walked);
		TestTrue(TEXT("empowered"), Plain.Hit.BaseDamage > Meteor.Hit.BaseDamage && Plain.ArmSeconds < Meteor.ArmSeconds);
		TestTrue(TEXT("walking the Kiln Path pays more"), Walked.Hit.BaseDamage > Plain.Hit.BaseDamage);
		TestTrue(TEXT("and cuts more cooldown"), BabelSpellcraft::FormulaCooldownCut(*Kindling, EBabelArcanePath::Kiln) > BabelSpellcraft::FormulaCooldownCut(*Kindling, EBabelArcanePath::None));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelLinkKeystoneTest, "Babel.Spells.Spellcraft.LinksAndKeystones", BabelCraftTestFlags)
bool FBabelLinkKeystoneTest::RunTest(const FString& Parameters)
{
	// Every link fits some skill and changes it (or is a trigger).
	for (const FBabelLinkDef& Link : BabelSpellcraft::Links())
	{
		int32 Fits = 0;
		bool bChanges = Link.Trigger != EBabelLinkTrigger::None;
		for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
		{
			FBabelLearnedSkill L;
			L.Id = Def.Id;
			FBabelWeaponArt Move;
			BabelSkills::BuildMove(L, Move);
			if (Link.Fits && !Link.Fits(Move))
			{
				continue;
			}
			++Fits;
			FBabelWeaponArt After = Move;
			Link.Apply(After);
			bChanges = bChanges || After.Cooldown != Move.Cooldown || After.Count != Move.Count || After.Shape.Radius != Move.Shape.Radius
				|| After.Shape.Length != Move.Shape.Length || After.bEcho != Move.bEcho || After.Windup != Move.Windup || After.LingerSeconds != Move.LingerSeconds
				|| After.Hit.OnHitStatus.Stacks != Move.Hit.OnHitStatus.Stacks || After.HealPerHit != Move.HealPerHit
				|| After.Hit.MissingHealthPct != Move.Hit.MissingHealthPct || After.Hit.StunSeconds != Move.Hit.StunSeconds
				|| After.Charges != Move.Charges || After.Recasts != Move.Recasts || After.Hit.BaseDamage != Move.Hit.BaseDamage;
		}
		TestTrue(*FString::Printf(TEXT("%s fits five or more skills"), *Link.Id.ToString()), Fits >= 5);
		TestTrue(*FString::Printf(TEXT("%s changes what it touches"), *Link.Id.ToString()), bChanges);
	}

	// Keystones: one per school, three Arcane paths, and you walk only one.
	TSet<EBabelSkillSchool> Schools;
	for (const FBabelKeystoneDef& K : BabelSpellcraft::Keystones())
	{
		Schools.Add(K.School);
	}
	TestEqual(TEXT("every school has a keystone"), Schools.Num(), static_cast<int32>(EBabelSkillSchool::Count));
	TArray<FName> Taken = { FName(TEXT("KilnPath")) };
	TestTrue(TEXT("walking Kiln"), BabelSpellcraft::WalkedPath(Taken) == EBabelArcanePath::Kiln);
	TestFalse(TEXT("one Arcane path"), BabelSpellcraft::CanTakeKeystone(TEXT("GlassPath"), Taken));
	TestTrue(TEXT("other schools still open"), BabelSpellcraft::CanTakeKeystone(TEXT("Wyrmblood"), Taken));

	FBabelWeaponArt Lance;
	Lance.Hit.BaseDamage = 10;
	FBabelWeaponArt Prism = Lance;
	BabelSpellcraft::ApplyAll(TEXT("EmberLance"), EBabelSkillSchool::Arcane, NAME_None, Taken, Lance);
	BabelSpellcraft::ApplyAll(TEXT("PrismLance"), EBabelSkillSchool::Arcane, NAME_None, Taken, Prism);
	TestTrue(TEXT("the Kiln Path touches Kiln spells"), Lance.Hit.BaseDamage > 10);
	TestEqual(TEXT("...and not Glass ones"), Prism.Hit.BaseDamage, 10);

	// Options parse back, and a bar of two Draconic spells is offered Wyrmblood.
	FName L, S, K;
	TestTrue(TEXT("link option"), BabelSpellcraft::ParseOption(BabelSpellcraft::LinkOption(TEXT("Twinned"), TEXT("CinderBreath")), L, S, K) && L == TEXT("Twinned") && S == TEXT("CinderBreath"));
	TestTrue(TEXT("keystone option"), BabelSpellcraft::ParseOption(BabelSpellcraft::KeystoneOption(TEXT("Wyrmblood")), L, S, K) && K == TEXT("Wyrmblood"));
	TArray<FBabelLearnedSkill> Bar;
	for (const TCHAR* Id : { TEXT("CinderBreath"), TEXT("Wyrmclaw") })
	{
		FBabelLearnedSkill One;
		One.Id = FName(Id);
		Bar.Add(One);
	}
	FRandomStream Rng(7);
	const TArray<FName> Options = BabelSpellcraft::RollOptions(Bar, TMap<FName, FName>(), TArray<FName>(), 3, Rng);
	TestEqual(TEXT("three options"), Options.Num(), 3);
	TestTrue(TEXT("the earned keystone is offered"), Options.Contains(BabelSpellcraft::KeystoneOption(TEXT("Wyrmblood"))));
	return true;
}

#endif
