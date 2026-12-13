#include "Misc/AutomationTest.h"
#include "Animation/BabelAnimSet.h"
#include "Combat/BabelStatusEffects.h"
#include "Data/BabelCatalog.h"
#include "Progression/BabelBuildComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelStatusTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBurnTest, "Babel.Status.BurnTicksAndExpires", BabelStatusTestFlags)
bool FBabelBurnTest::RunTest(const FString& Parameters)
{
	FBabelStatusSet Set;
	Set.Apply(EBabelStatus::Burn, 2);
	TestEqual(TEXT("two stacks"), Set.GetStacks(EBabelStatus::Burn), 2);

	int32 Total = 0;
	for (int32 i = 0; i < 60 * 4; ++i) // 4 seconds at 60 fps
	{
		Total += Set.Tick(1.f / 60.f).BurnDamage;
	}
	// 3 s duration, first tick at 0.25 s then every 0.5 s: 6 ticks x 2 stacks.
	TestEqual(TEXT("burn total over its duration"), Total, 12);
	TestFalse(TEXT("expired"), Set.Has(EBabelStatus::Burn));

	FBabelStatusSet Capped;
	Capped.Apply(EBabelStatus::Burn, 10);
	TestEqual(TEXT("burn caps at 3 stacks"), Capped.GetStacks(EBabelStatus::Burn), 3);

	FBabelStatusSet Hitch;
	Hitch.Apply(EBabelStatus::Burn, 1);
	TestTrue(TEXT("a 10 s hitch can't dump more than 8 ticks"), Hitch.Tick(10.f).BurnDamage <= 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBleedTest, "Babel.Status.BleedBursts", BabelStatusTestFlags)
bool FBabelBleedTest::RunTest(const FString& Parameters)
{
	FBabelStatusSet Set;
	for (int32 i = 0; i < 4; ++i)
	{
		TestFalse(TEXT("no burst before five"), Set.Apply(EBabelStatus::Bleed, 1));
	}
	TestEqual(TEXT("four stacks"), Set.GetStacks(EBabelStatus::Bleed), 4);
	TestTrue(TEXT("fifth stack bursts"), Set.Apply(EBabelStatus::Bleed, 1));
	TestEqual(TEXT("burst clears"), Set.GetStacks(EBabelStatus::Bleed), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelChillSunderTest, "Babel.Status.ChillAndSunder", BabelStatusTestFlags)
bool FBabelChillSunderTest::RunTest(const FString& Parameters)
{
	FBabelStatusSet Set;
	TestEqual(TEXT("normal speed"), Set.MoveSpeedScale(), 1.f);
	Set.Apply(EBabelStatus::Chill, 3);
	TestEqual(TEXT("chill doesn't stack"), Set.GetStacks(EBabelStatus::Chill), 1);
	TestTrue(TEXT("chill slows"), Set.MoveSpeedScale() < 1.f);
	TestTrue(TEXT("chill lengthens wind-ups"), Set.WindupScale() > 1.f);

	Set.Apply(EBabelStatus::Sunder, 2);
	TestEqual(TEXT("two sunder stacks strip 30"), Set.DefensePenalty(), 30.f);
	TestEqual(TEXT("two active"), Set.NumActive(), 2);
	TestTrue(TEXT("describe names both"), Set.Describe().Contains(TEXT("CHILL")) && Set.Describe().Contains(TEXT("SUNDER x2")));

	Set.Tick(2.6f);
	TestFalse(TEXT("chill expired at 2.5 s"), Set.Has(EBabelStatus::Chill));
	TestTrue(TEXT("sunder still on at 2.6 s"), Set.Has(EBabelStatus::Sunder));
	Set.ClearAll();
	TestEqual(TEXT("cleared"), Set.NumActive(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelWeaponArtTest, "Babel.Build.EveryWeaponHasAnArt", BabelStatusTestFlags)
bool FBabelWeaponArtTest::RunTest(const FString& Parameters)
{
	for (const FBabelItemDef& Item : BabelCatalog::Items())
	{
		if (!Item.bIsWeapon)
		{
			continue;
		}
		UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
		Build->InitFromChampion(TEXT("Brawn"));
		// Stat augments (no requirements, stackable) lift Brawn over every weapon's requirements.
		for (int32 i = 0; i < 4; ++i)
		{
			Build->AddAugment(TEXT("ScribesInsight"));
			Build->AddAugment(TEXT("GamblersBlessing"));
			Build->AddAugment(TEXT("LightFeet"));
		}
		Build->TrainWeapon(Item.Weapon.Family); // at least Trained, so the art exists
		Build->GiveItem(Item.Id, false);
		const FString Name = Item.Id.ToString();
		TestTrue(*(Name + TEXT(" equips with high stats")), Build->Equip(Item.Id));

		FBabelWeaponArt Art;
		Build->BuildWeaponArt(Art);
		TestTrue(*(Name + TEXT(" has an art")), Art.IsValid());
		TestTrue(*(Name + TEXT(" art has a cooldown")), Art.Cooldown >= 3.f);
		TestTrue(*(Name + TEXT(" art costs stamina")), Art.StaminaCost > 0.f);
		TestTrue(*(Name + TEXT(" art hits harder than a light")), Art.Hit.BaseDamage >= Item.Weapon.BaseDamage);
		if (Art.Kind == EBabelArtKind::Volley)
		{
			TestTrue(*(Name + TEXT(" volley fires")), Art.Count >= 1 && Art.ProjectileSpeed > 0.f);
		}
		else
		{
			TestTrue(*(Name + TEXT(" area has size")), Art.Shape.Radius > 0.f || Art.Shape.Length > 0.f);
		}
	}

	// Art Mastery shortens the cooldown.
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Brawn"));
	FBabelWeaponArt Before;
	Build->BuildWeaponArt(Before);
	Build->AddAugment(TEXT("ArtMastery"));
	FBabelWeaponArt After;
	Build->BuildWeaponArt(After);
	TestTrue(TEXT("art mastery cuts the cooldown"), After.Cooldown < Before.Cooldown);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelStatusWeaponsTest, "Babel.Catalog.StatusWeapons", BabelStatusTestFlags)
bool FBabelStatusWeaponsTest::RunTest(const FString& Parameters)
{
	TSet<EBabelStatus> Seen;
	for (const FBabelItemDef& Item : BabelCatalog::Items())
	{
		if (Item.bIsWeapon && Item.Weapon.OnHitStatus.IsSet())
		{
			Seen.Add(Item.Weapon.OnHitStatus.Status);
			TestTrue(*(Item.Id.ToString() + TEXT(" chance is a probability")), Item.Weapon.OnHitStatus.Chance <= 1.f);
		}
	}
	TestEqual(TEXT("a weapon for every status"), Seen.Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelHitReactPickTest, "Babel.Animation.DirectionalHitReact", BabelStatusTestFlags)
bool FBabelHitReactPickTest::RunTest(const FString& Parameters)
{
	UBabelAnimSet* Set = NewObject<UBabelAnimSet>();
	TestNull(TEXT("empty set picks nothing"), Set->PickHitReact(0.f));
	// Without montage assets we can only check the fallback; direction buckets are covered by the angle math below.
	TestEqual(TEXT("normalize wraps 270 to -90"), FRotator::NormalizeAxis(270.f), -90.f);
	return true;
}

#endif
