#include "Misc/AutomationTest.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelSlotTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAugmentSlotMapTest, "Babel.Augments.Slots", BabelSlotTestFlags)
bool FBabelAugmentSlotMapTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("quick hands is an attack augment"), BabelAugments::SlotFor(EBabelAugmentEffect::QuickHands) == EBabelAugmentSlot::Attack);
	TestTrue(TEXT("heavy hand is a heavy augment"), BabelAugments::SlotFor(EBabelAugmentEffect::HeavyHand) == EBabelAugmentSlot::Heavy);
	TestTrue(TEXT("afterimage is a dash augment"), BabelAugments::SlotFor(EBabelAugmentEffect::Afterimage) == EBabelAugmentSlot::Dash);
	TestTrue(TEXT("mirror ward is a parry augment"), BabelAugments::SlotFor(EBabelAugmentEffect::MirrorWard) == EBabelAugmentSlot::Parry);
	TestTrue(TEXT("echo chamber is a skill augment"), BabelAugments::SlotFor(EBabelAugmentEffect::EchoChamber) == EBabelAugmentSlot::Skill);
	TestTrue(TEXT("vigor has no slot"), BabelAugments::SlotFor(EBabelAugmentEffect::Vigor) == EBabelAugmentSlot::None);
	TestTrue(TEXT("vigor is filler"), BabelAugments::IsFiller(EBabelAugmentEffect::Vigor));
	TestFalse(TEXT("loaded die is not filler"), BabelAugments::IsFiller(EBabelAugmentEffect::LoadedDie));

	// A slotted augment never stacks with itself, and filler never takes a slot.
	int32 Slotted = 0;
	for (const FBabelAugmentDef& D : BabelCatalog::Augments())
	{
		const EBabelAugmentSlot Slot = BabelAugments::SlotOf(D);
		if (Slot != EBabelAugmentSlot::None)
		{
			++Slotted;
			TestFalse(*FString::Printf(TEXT("%s: slotted augments don't stack"), *D.Id.ToString()), D.bStackable);
			TestFalse(*FString::Printf(TEXT("%s: slotted augments aren't filler"), *D.Id.ToString()), BabelAugments::IsFiller(D.Effect));
		}
	}
	TestTrue(TEXT("plenty of slotted augments to build around"), Slotted >= 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAugmentConflictTest, "Babel.Augments.SlotConflict", BabelSlotTestFlags)
bool FBabelAugmentConflictTest::RunTest(const FString& Parameters)
{
	// Find two different augments sharing a slot, and one with no slot.
	TMap<EBabelAugmentSlot, FName> FirstInSlot;
	FName A, B, Free;
	for (const FBabelAugmentDef& D : BabelCatalog::Augments())
	{
		const EBabelAugmentSlot Slot = BabelAugments::SlotOf(D);
		if (Slot == EBabelAugmentSlot::None)
		{
			Free = Free.IsNone() ? D.Id : Free;
			continue;
		}
		if (const FName* Existing = FirstInSlot.Find(Slot))
		{
			if (A.IsNone())
			{
				A = *Existing;
				B = D.Id;
			}
		}
		else
		{
			FirstInSlot.Add(Slot, D.Id);
		}
	}
	TestFalse(TEXT("some slot has two augments to choose between"), A.IsNone());
	if (!A.IsNone())
	{
		TestTrue(TEXT("taking B replaces A"), BabelAugments::FindSlotConflict({ A }, B) == A);
		TestTrue(TEXT("taking A again replaces nothing"), BabelAugments::FindSlotConflict({ A }, A).IsNone());
	}
	if (!Free.IsNone() && !A.IsNone())
	{
		TestTrue(TEXT("a passive never replaces"), BabelAugments::FindSlotConflict({ A }, Free).IsNone());
	}
	TestTrue(TEXT("nothing owned, nothing replaced"), BabelAugments::FindSlotConflict({}, B).IsNone());
	return true;
}

#endif
