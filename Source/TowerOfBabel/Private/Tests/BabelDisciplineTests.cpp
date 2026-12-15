#include "Misc/AutomationTest.h"
#include "Combat/BabelAttackControls.h"
#include "Combat/BabelDiscipline.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelDisciplineTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	FBabelAttack TestSwing()
	{
		FBabelAttack A;
		A.DisplayName = FText::FromString(TEXT("Cut"));
		A.BaseDamage = 10;
		A.Range = 180.f;
		A.PoiseDamage = 15.f;
		A.Knockback = 150.f;
		A.Windup = 0.4f;
		A.Recovery = 0.5f;
		return A;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelChargeTiersTest, "Babel.Controls.ChargeTiers", BabelDisciplineTestFlags)
bool FBabelChargeTiersTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("a quick press is a tap"), BabelControls::TierAt(0.2f) == EBabelChargeTier::Tap);
	TestTrue(TEXT("past the first mark: charged"), BabelControls::TierAt(0.4f) == EBabelChargeTier::Charged);
	TestTrue(TEXT("past the second mark: full"), BabelControls::TierAt(0.9f) == EBabelChargeTier::Full);
	TestTrue(TEXT("just past full is the gleam"), BabelControls::IsPerfectAt(0.9f));
	TestFalse(TEXT("the gleam is short"), BabelControls::IsPerfectAt(1.05f));
	TestFalse(TEXT("no gleam before full"), BabelControls::IsPerfectAt(0.8f));
	TestEqual(TEXT("meter halfway to the first mark"), BabelControls::MeterAt(0.19f), 0.25f, 0.001f);
	TestEqual(TEXT("meter at the first mark"), BabelControls::MeterAt(0.38f), 0.5f, 0.001f);
	TestEqual(TEXT("meter full"), BabelControls::MeterAt(1.2f), 1.f, 0.001f);

	const FBabelChargeRelease Perfect = BabelControls::Release(0.9f);
	TestTrue(TEXT("released on the gleam: perfect"), Perfect.bPerfect && Perfect.Tier == EBabelChargeTier::Full);
	const FBabelChargeRelease Forced = BabelControls::Release(0.9f, 1.f, true);
	TestTrue(TEXT("an over-hold is never perfect"), !Forced.bPerfect && Forced.bOverheld);

	// DEX charges faster, within limits.
	TestEqual(TEXT("average DEX charges at 1x"), BabelControls::ChargeSpeed(10), 1.f, 0.001f);
	TestEqual(TEXT("DEX 20 charges at 1.3x"), BabelControls::ChargeSpeed(20), 1.3f, 0.001f);
	TestEqual(TEXT("capped at 1.4x"), BabelControls::ChargeSpeed(30), 1.4f, 0.001f);
	TestEqual(TEXT("floored at 0.8x"), BabelControls::ChargeSpeed(1), 0.8f, 0.001f);
	TestTrue(TEXT("DEX 20 reaches full sooner"), BabelControls::TierAt(0.66f, 1.3f) == EBabelChargeTier::Full);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelChargeShapeTest, "Babel.Controls.ChargeShape", BabelDisciplineTestFlags)
bool FBabelChargeShapeTest::RunTest(const FString& Parameters)
{
	FBabelAttack Tap = TestSwing();
	BabelControls::ApplyCharge(Tap, BabelControls::Release(0.1f));
	TestEqual(TEXT("a tap is the plain heavy"), Tap.BaseDamage, 10);

	TestEqual(TEXT("charged x1.35"), BabelControls::ChargeDamageScale(BabelControls::Release(0.5f)), 1.35f, 0.001f);
	TestEqual(TEXT("perfect full x2.19"), BabelControls::ChargeDamageScale(BabelControls::Release(0.9f)), 2.1875f, 0.001f);

	FBabelAttack Full = TestSwing();
	BabelControls::ApplyCharge(Full, BabelControls::Release(0.9f));
	TestEqual(TEXT("perfect full damage"), Full.BaseDamage, 22);
	TestEqual(TEXT("full reaches further"), Full.Range, 234.f, 0.01f);
	TestTrue(TEXT("full has hyper armor"), Full.bHyperArmor);
	TestTrue(TEXT("the coil is already paid: a quicker swing"), Full.Windup < 0.4f);
	TestTrue(TEXT("named for the release"), Full.DisplayName.ToString().StartsWith(TEXT("Perfect")));
	TestEqual(TEXT("the die stays: bigger, not swingier"), Full.DiceSides, TestSwing().DiceSides);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSwingAimTest, "Babel.Controls.SwingAim", BabelDisciplineTestFlags)
bool FBabelSwingAimTest::RunTest(const FString& Parameters)
{
	const FVector Facing(1.f, 0.f, 0.f);
	const FVector East(1.f, 0.f, 0.f);
	const FVector North(0.f, 1.f, 0.f);
	TestTrue(TEXT("stick away from the enemy: swing where you aim"),
		BabelControls::ResolveSwingDirection(East, 1.f, North * 200.f, true, false, Facing).Equals(East, 0.01f));
	const FVector Near(1.f, 0.3f, 0.f);
	TestTrue(TEXT("stick close to the enemy: assist bends onto it"),
		BabelControls::ResolveSwingDirection(East, 1.f, Near * 200.f, true, false, Facing).Equals(Near.GetSafeNormal(), 0.01f));
	TestTrue(TEXT("locked on: always the target"),
		BabelControls::ResolveSwingDirection(East, 1.f, North * 200.f, true, true, Facing).Equals(North, 0.01f));
	TestTrue(TEXT("stick at rest: the enemy"),
		BabelControls::ResolveSwingDirection(FVector::ZeroVector, 0.f, North * 200.f, true, false, Facing).Equals(North, 0.01f));
	TestTrue(TEXT("nothing at all: straight ahead"),
		BabelControls::ResolveSwingDirection(FVector::ZeroVector, 0.f, FVector::ZeroVector, false, false, Facing).Equals(Facing, 0.01f));

	TestTrue(TEXT("hold light repeats"), BabelControls::ShouldRepeat(true, false, 0.1f));
	TestFalse(TEXT("not while one is already queued"), BabelControls::ShouldRepeat(true, true, 0.1f));
	TestFalse(TEXT("not faster than the interval"), BabelControls::ShouldRepeat(true, false, 0.05f));
	TestFalse(TEXT("not when released"), BabelControls::ShouldRepeat(false, false, 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDisciplineCatalogTest, "Babel.Discipline.Catalog", BabelDisciplineTestFlags)
bool FBabelDisciplineCatalogTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("four forms"), BabelDiscipline::Forms().Num(), 4);
	TestEqual(TEXT("four techniques"), BabelDiscipline::Techniques().Num(), 4);
	TestEqual(TEXT("four vows"), BabelDiscipline::Vows().Num(), 4);
	for (const FBabelFormDef& F : BabelDiscipline::Forms())
	{
		TestTrue(*(F.Id.ToString() + TEXT(": found")), BabelDiscipline::Find(F.Form) == &F);
		for (int32 Rank = 1; Rank <= 3; ++Rank)
		{
			TestFalse(*(F.Id.ToString() + TEXT(": number filled")), BabelDiscipline::DescribeForm(F.Form, Rank).Contains(TEXT("{0}")));
		}
		EBabelForm Fo; EBabelTechnique Te; EBabelVow Vo;
		TestTrue(*(F.Id.ToString() + TEXT(": option round-trips")), BabelDiscipline::ParseOption(BabelDiscipline::FormOption(F.Form), Fo, Te, Vo) && Fo == F.Form);
	}
	for (const FBabelTechniqueDef& T : BabelDiscipline::Techniques())
	{
		TestTrue(*(T.Id.ToString() + TEXT(": found")), BabelDiscipline::Find(T.Technique) == &T);
		TestTrue(*(T.Id.ToString() + TEXT(": costs something, never more than a full breath")), T.Cost > 0.f && T.Cost <= BabelDiscipline::MaxBreath);
		TestFalse(*(T.Id.ToString() + TEXT(": number filled")), BabelDiscipline::DescribeTechnique(T.Technique, 2).Contains(TEXT("{0}")));
		EBabelForm Fo; EBabelTechnique Te; EBabelVow Vo;
		TestTrue(*(T.Id.ToString() + TEXT(": option round-trips")), BabelDiscipline::ParseOption(BabelDiscipline::TechniqueOption(T.Technique), Fo, Te, Vo) && Te == T.Technique);
	}
	for (const FBabelVowDef& V : BabelDiscipline::Vows())
	{
		EBabelForm Fo; EBabelTechnique Te; EBabelVow Vo;
		TestTrue(*(V.Id.ToString() + TEXT(": option round-trips")), BabelDiscipline::ParseOption(BabelDiscipline::VowOption(V.Vow), Fo, Te, Vo) && Vo == V.Vow);
	}
	EBabelForm Fo; EBabelTechnique Te; EBabelVow Vo;
	TestFalse(TEXT("spell options are not discipline options"), BabelDiscipline::ParseOption(FName(TEXT("Word.Kilnheart")), Fo, Te, Vo));
	TestFalse(TEXT("unknown forms are refused"), BabelDiscipline::ParseOption(FName(TEXT("Form.Nothing")), Fo, Te, Vo));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBreathTest, "Babel.Discipline.Breath", BabelDisciplineTestFlags)
bool FBabelBreathTest::RunTest(const FString& Parameters)
{
	FBabelBreathGain G;
	TestEqual(TEXT("a miss gives nothing"), BabelDiscipline::BreathFor(G), 0.f);
	G.TargetsHit = 1;
	TestEqual(TEXT("one body: 6"), BabelDiscipline::BreathFor(G), 6.f);
	G.TargetsHit = 3;
	TestEqual(TEXT("three bodies: 10"), BabelDiscipline::BreathFor(G), 10.f);
	G.TargetsHit = 9;
	G.bFinisher = true;
	TestEqual(TEXT("crowds cap at four, finisher doubles"), BabelDiscipline::BreathFor(G), 24.f);
	FBabelBreathGain H;
	H.TargetsHit = 1;
	H.bHeavy = true;
	H.bKilled = true;
	TestEqual(TEXT("heavy kill"), BabelDiscipline::BreathFor(H), 13.f);

	TestEqual(TEXT("Open Eye breathes quicker"), BabelDiscipline::BreathScale(EBabelVow::OpenEye), 1.5f);
	TestEqual(TEXT("strides cost 60"), BabelDiscipline::TechniqueCost(EBabelTechnique::HundredStrides, EBabelVow::None), 60.f);
	TestEqual(TEXT("Open Eye takes 10 off"), BabelDiscipline::TechniqueCost(EBabelTechnique::HundredStrides, EBabelVow::OpenEye), 50.f);

	TestEqual(TEXT("Long Road below half"), BabelDiscipline::WalkScale(EBabelVow::LongRoad, 49.f), 1.1f, 0.001f);
	TestEqual(TEXT("Long Road at half"), BabelDiscipline::WalkScale(EBabelVow::LongRoad, 50.f), 1.2f, 0.001f);
	TestEqual(TEXT("other vows don't hurry you"), BabelDiscipline::WalkScale(EBabelVow::Coal, 100.f), 1.f, 0.001f);
	TestEqual(TEXT("Unmoved"), BabelDiscipline::IncomingScale(EBabelVow::Unmoved, 99.f), 0.88f, 0.001f);
	TestEqual(TEXT("Unmoved at full breath"), BabelDiscipline::IncomingScale(EBabelVow::Unmoved, 100.f), 0.75f, 0.001f);
	TestEqual(TEXT("Coal at half"), BabelDiscipline::CoalStacks(EBabelVow::Coal, 50.f, true), 1);
	TestEqual(TEXT("Coal below half"), BabelDiscipline::CoalStacks(EBabelVow::Coal, 49.f, true), 0);
	TestEqual(TEXT("Coal is for light blows"), BabelDiscipline::CoalStacks(EBabelVow::Coal, 100.f, false), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFormsTest, "Babel.Discipline.Forms", BabelDisciplineTestFlags)
bool FBabelFormsTest::RunTest(const FString& Parameters)
{
	FBabelAttack River = TestSwing();
	BabelDiscipline::ShapeFinisher(River, EBabelForm::Riverhand, 1);
	TestTrue(TEXT("finisher is flagged"), River.bFormFinisher);
	TestEqual(TEXT("Riverhand strikes three times"), River.HitsPerSwing, 3);
	TestEqual(TEXT("each a little lighter"), River.BaseDamage, 6);

	FBabelAttack Bell = TestSwing();
	BabelDiscipline::ShapeFinisher(Bell, EBabelForm::Bellpalm, 1);
	TestTrue(TEXT("Bellpalm crushes"), Bell.DamageType == EBabelDamageType::Crushing);
	TestEqual(TEXT("Bellpalm hits harder"), Bell.BaseDamage, 12);
	TestEqual(TEXT("the wave takes a share"), BabelDiscipline::MakeBellWave(Bell, 3).BaseDamage, 10);

	FBabelAttack Knee = TestSwing();
	BabelDiscipline::ShapeFinisher(Knee, EBabelForm::KestrelKnee, 2);
	TestEqual(TEXT("the knee carries"), Knee.LungeDistance, 380.f);
	TestEqual(TEXT("and staggers"), Knee.PoiseDamage, 30.f);

	FBabelAttack Ember = TestSwing();
	BabelDiscipline::ShapeFinisher(Ember, EBabelForm::Emberstep, 3);
	TestTrue(TEXT("Emberstep always burns"), Ember.OnHitStatus.Status == EBabelStatus::Burn && Ember.OnHitStatus.Chance >= 1.f);
	TestEqual(TEXT("burn grows with rank"), Ember.OnHitStatus.Stacks, 4);

	FBabelAttack Plain = TestSwing();
	BabelDiscipline::ShapeFinisher(Plain, EBabelForm::None, 1);
	TestFalse(TEXT("no form: untouched"), Plain.bFormFinisher);

	TestEqual(TEXT("river jumps by rank"), BabelDiscipline::RiverhandJumps(3), 3);
	TestEqual(TEXT("ranks clamp"), BabelDiscipline::RiverhandJumps(9), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTechniquesTest, "Babel.Discipline.Techniques", BabelDisciplineTestFlags)
bool FBabelTechniquesTest::RunTest(const FString& Parameters)
{
	const FBabelAttack Base = TestSwing();
	TestEqual(TEXT("strides strike at 70% at rank 2"), BabelDiscipline::MakeStrideStrike(Base, 2).BaseDamage, 7);
	TestTrue(TEXT("techniques count as skills"), BabelDiscipline::MakeStrideStrike(Base, 1).bIsSkill);
	const FBabelAttack Toll = BabelDiscipline::MakeToll(37);
	TestEqual(TEXT("the toll rings what it stored"), Toll.BaseDamage, 37);
	TestTrue(TEXT("a bell can't be blocked"), Toll.bUnblockable && Toll.bUnparryable);
	const FBabelAttack Counter = BabelDiscipline::MakeCounter(Base);
	TestEqual(TEXT("the counter doubles"), Counter.BaseDamage, 20);
	TestTrue(TEXT("and breaks poise"), Counter.PoiseDamage >= 80.f);
	TestTrue(TEXT("lantern is light, scaling with INT"), BabelDiscipline::MakeLantern(Base, 1).DamageType == EBabelDamageType::Mystical
		&& BabelDiscipline::MakeLantern(Base, 1).ScalingStat == EBabelStat::Intelligence);
	TestFalse(TEXT("Still Mountain turns slams only at rank 3"), BabelDiscipline::StillTurnsSlams(2));
	TestTrue(TEXT("Still Mountain turns slams only at rank 3"), BabelDiscipline::StillTurnsSlams(3));
	TestEqual(TEXT("toll share by rank"), BabelDiscipline::TollShare(3), 0.5f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDisciplineOptionsTest, "Babel.Discipline.Options", BabelDisciplineTestFlags)
bool FBabelDisciplineOptionsTest::RunTest(const FString& Parameters)
{
	FBabelDisciplineLoadout L;
	L.LearnForm(EBabelForm::Riverhand);
	L.LearnForm(EBabelForm::Riverhand);
	TestEqual(TEXT("learning your form again ranks it up"), L.FormRank, 2);
	L.LearnForm(EBabelForm::Riverhand);
	L.LearnForm(EBabelForm::Riverhand);
	TestEqual(TEXT("rank stops at 3"), L.FormRank, 3);
	L.LearnForm(EBabelForm::Bellpalm);
	TestTrue(TEXT("a new form replaces yours at rank 1"), L.Form == EBabelForm::Bellpalm && L.FormRank == 1);
	TestFalse(TEXT("garbage is refused"), BabelDiscipline::ApplyOption(L, FName(TEXT("Perk.Nothing"))));
	TestTrue(TEXT("a vow option is taken"), BabelDiscipline::ApplyOption(L, BabelDiscipline::VowOption(EBabelVow::Coal)) && L.Vow == EBabelVow::Coal);

	FRandomStream Rng(7);
	const TArray<FName> First = BabelDiscipline::RollOptions(FBabelDisciplineLoadout(), 4, Rng);
	TestEqual(TEXT("first lesson offers four"), First.Num(), 4);
	int32 Forms = 0, Techs = 0;
	for (const FName& Id : First)
	{
		EBabelForm Fo; EBabelTechnique Te; EBabelVow Vo;
		BabelDiscipline::ParseOption(Id, Fo, Te, Vo);
		Forms += Fo != EBabelForm::None ? 1 : 0;
		Techs += Te != EBabelTechnique::None ? 1 : 0;
	}
	TestTrue(TEXT("two forms and two techniques"), Forms == 2 && Techs == 2);

	FBabelDisciplineLoadout Master;
	Master.Form = EBabelForm::Emberstep;
	Master.FormRank = 3;
	Master.Technique = EBabelTechnique::StillMountain;
	Master.TechniqueRank = 3;
	Master.Vow = EBabelVow::LongRoad;
	for (int32 Seed = 0; Seed < 20; ++Seed)
	{
		FRandomStream R(Seed);
		const TArray<FName> Offer = BabelDiscipline::RollOptions(Master, 4, R);
		TestEqual(TEXT("always four"), Offer.Num(), 4);
		TestFalse(TEXT("no rank past 3 on offer (form)"), Offer.Contains(BabelDiscipline::FormOption(EBabelForm::Emberstep)));
		TestFalse(TEXT("no rank past 3 on offer (technique)"), Offer.Contains(BabelDiscipline::TechniqueOption(EBabelTechnique::StillMountain)));
		TestFalse(TEXT("never your own vow"), Offer.Contains(BabelDiscipline::VowOption(EBabelVow::LongRoad)));
		TSet<FName> Unique(Offer);
		TestEqual(TEXT("no repeats"), Unique.Num(), Offer.Num());
	}

	FBabelDisciplineLoadout Growing;
	Growing.LearnForm(EBabelForm::KestrelKnee);
	Growing.LearnTechnique(EBabelTechnique::TollingPalm);
	FRandomStream R2(3);
	const TArray<FName> Deepen = BabelDiscipline::RollOptions(Growing, 4, R2);
	TestTrue(TEXT("your form's next rank is offered"), Deepen.Contains(BabelDiscipline::FormOption(EBabelForm::KestrelKnee)));
	TestTrue(TEXT("your technique's next rank is offered"), Deepen.Contains(BabelDiscipline::TechniqueOption(EBabelTechnique::TollingPalm)));
	return true;
}

#endif
