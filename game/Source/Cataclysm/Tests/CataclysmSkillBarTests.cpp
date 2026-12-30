// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "CataclysmTestWorld.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Interface/CataclysmHUD.h"
#include "Interface/CataclysmSkillBar.h"
#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmHudScale.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"

/**
 * THE HEADS-UP DISPLAY'S FONT, MEASURED WITHOUT A CANVAS. No canvas exists under `-nullrhi`, so the text the skill bar
 * places is measured here with the font `ACataclysmHUD::OverlayFont` draws with, the engine's large font, at
 * `ACataclysmHUD::TextScale` times the relative scale, as `CataclysmShieldBarAbsorbTests.cpp` and
 * `CataclysmBossStripTests.cpp` already do. A second opinion on the display's own `MeasureTextCentred`, not a copy of it.
 */
namespace CataclysmSkillBarTextTest
{
	static const UFont* Font()
	{
		return GEngine ? GEngine->GetLargeFont() : nullptr;
	}

	static FVector2D Measure(const FString& Text, float Scale)
	{
		const UFont* Large = Font();
		if (!Large || Text.IsEmpty())
		{
			return FVector2D::ZeroVector;
		}
		const float Sized = Scale * ACataclysmHUD::TextScale;
		return FVector2D(Large->GetStringSize(*Text) * Sized, Large->GetMaxCharHeight() * Sized);
	}

	/** Whether two shown pieces of text cover any of the same pixels. Touching edges do not count. */
	static bool Overlap(const FCataclysmPlacedText& A, const FCataclysmPlacedText& B)
	{
		if (!A.IsShown() || !B.IsShown())
		{
			return false;
		}
		const FBox2D One = A.Box();
		const FBox2D Two = B.Box();
		const double Slack = 0.01;
		return One.Max.X > Two.Min.X + Slack && Two.Max.X > One.Min.X + Slack && One.Max.Y > Two.Min.Y + Slack
			&& Two.Max.Y > One.Min.Y + Slack;
	}

	/** Whether a shown piece of text lies inside a box, to a hundredth of a pixel. */
	static bool Inside(const FCataclysmPlacedText& Piece, const FVector2D& Origin, float Size)
	{
		const FBox2D At = Piece.Box();
		const double Slack = 0.01;
		return At.Min.X >= Origin.X - Slack && At.Min.Y >= Origin.Y - Slack && At.Max.X <= Origin.X + Size + Slack
			&& At.Max.Y <= Origin.Y + Size + Slack;
	}

	static FString Describe(const FCataclysmPlacedText& Piece)
	{
		return FString::Printf(TEXT("\"%s\" at (%.1f, %.1f) size %.1f x %.1f scale %.2f"), *Piece.Text, Piece.TopLeft.X,
							   Piece.TopLeft.Y, Piece.Size.X, Piece.Size.Y, Piece.Scale);
	}

	/** The fullest box there is: every figure present at its widest. */
	static FCataclysmSkillBarSlot FullestBox(const FString& Key, const FString& Name)
	{
		FCataclysmSkillBarSlot Box;
		Box.bFilled = true;
		Box.Key = Key;
		Box.Name = Name;
		Box.CooldownRemaining = 99.9f;
		Box.CooldownDuration = 100.0f;
		Box.SkillLevel = 20;
		Box.SkillLevelFraction = 0.5f;
		Box.Charges = 9;
		Box.MaxCharges = 9;
		Box.Banked = 9;
		Box.BankedMost = 9;
		return Box;
	}
}

namespace CataclysmSkillBarTest
{
	/**
	 * An actor the bar can be read from: an ability system and two granted
	 * skills, and nothing else.
	 *
	 * SMALLER THAN THE FIGHTER THE OTHER TEST FILES KEEP, on purpose. Thirteen
	 * files carry their own `FScopedFighter`, each built for what that file
	 * measures. The bar asks a character three things -- which ability is in
	 * which slot, what it costs, and whether a lock refuses it -- so this one
	 * carries the two attribute sets those need and stops there.
	 *
	 * NO PLAYER CONTROLLER, which is why every box's key text is empty here.
	 * `UCataclysmSkillBar::Read` handles that already and says so; these tests
	 * are about the lock, and `EveryKeyTheGameBindsFitsInABox` above covers keys.
	 */
	struct FBarCharacter
	{
		explicit FBarCharacter(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>(FVector::ZeroVector,
											  FRotator::ZeroRotator);
			check(Actor);

			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();

			// AN ATTRIBUTE SET NEEDS AN OWNER WITH A REGISTERED COMPONENT, or
			// writing to it crashes the whole run rather than failing a test.
			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();

			AbilitySystem->AddAttributeSetSubobject(
				NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(
				NewObject<UCataclysmCombatAttributeSet>(Actor));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Put a skill in a slot, carrying the slot tag a designed row would carry. */
	template <typename T>
	T* Grant(FBarCharacter& Who, ECataclysmAbilitySlot Slot, const FString& Params,
			 const FString& TagCell)
	{
		const FGameplayAbilitySpecHandle Handle =
			Who.AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot,
												 /*Level=*/100, Who.Actor);
		FGameplayAbilitySpec* Spec =
			Handle.IsValid() ? Who.AbilitySystem->FindAbilitySpecFromHandle(Handle)
							 : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = TEXT("Test Skill");
			Instance->Params = UCataclysmSkillShapes::ParseParams(Params);

			// READ THE TAG CELL THE WAY THE REAL PATH READS IT, so a test cannot
			// pass with a tag a designed row could not produce.
			Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagCell);
		}
		return Instance;
	}

	/** Lock skills, optionally only those carrying one tag. */
	void LockSkills(FBarCharacter& Who, const FGameplayTag& OnlyThisSlot)
	{
		FCataclysmStatModifier Lock;
		Lock.Bucket = ECataclysmStatBucket::Flat;
		Lock.Source = ECataclysmModifierSource::Enchantment;
		Lock.Value = 1.0f;
		if (OnlyThisSlot.IsValid())
		{
			Lock.RequiredTags.AddTag(OnlyThisSlot);
		}

		FCataclysmStatInputs Inputs;
		Inputs.Base = 0.0f;
		Inputs.Modifiers.Add(Lock);

		TMap<FName, FCataclysmStatInputs> Stats;
		Stats.Add(FName(UCataclysmSkillSlots::LockedStat), Inputs);
		Who.AbilitySystem->SetStatInputs(MoveTemp(Stats));
	}

	/** The box for one slot, or null when the bar drew none. */
	const FCataclysmSkillBarSlot* BoxFor(const TArray<FCataclysmSkillBarSlot>& Bar,
										 ECataclysmAbilitySlot Slot)
	{
		return Bar.FindByPredicate(
			[Slot](const FCataclysmSkillBarSlot& Box) { return Box.Slot == Slot; });
	}
}

/**
 * Tests for the player's skill bar, issue #49.
 *
 * WHAT THEY CAN AND CANNOT REACH, AND IT IS THE SAME WALL THE REST OF THE
 * HEADS-UP DISPLAY HAS. `ACataclysmHUD::DrawHUD` never runs under test: the
 * automation command in `tools/unreal_build.py` passes `-nullrhi`, so there is
 * no canvas to draw on. Everything that DECIDES what the bar shows therefore
 * lives in `UCataclysmSkillBar` and is checked here; the drawing itself is not
 * covered by anything and cannot be.
 *
 * WHAT THAT LEAVES UNCOVERED, said plainly: that the rectangles land where these
 * numbers say, and that they are legible. A person has to look at that.
 */

// ---------------------------------------------------------------------------
// Which slots get a box
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarSlotsTest,
	"Cataclysm.SkillBar.EverySlotThePlayerPressesGetsABoxAndNothingElseDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarSlotsTest::RunTest(const FString& Parameters)
{
	const TArray<ECataclysmAbilitySlot> Shown = UCataclysmSkillBar::SlotsShown();

	TestEqual(TEXT("six slots get a box"), Shown.Num(), 6);

	// THE BASIC ATTACK IS THE ONE LEFT OUT, and it is left out for a reason the
	// ability system itself agrees with: it has no cooldown tag, because the
	// design makes it automatic and attack speed sets its rate. A box for it
	// would show a key that does not exist over a wait that never happens.
	TestFalse(TEXT("the automatic basic attack does not get a box"),
			  Shown.Contains(ECataclysmAbilitySlot::BasicAttack));

	TestFalse(TEXT("and neither does None"),
			  Shown.Contains(ECataclysmAbilitySlot::None));

	// AND EVERY OTHER SLOT DOES. This is the half that notices a slot being
	// added to the game and forgotten here, which would be a key the player can
	// press with nothing on screen for it.
	for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
	{
		if (Slot == ECataclysmAbilitySlot::BasicAttack)
		{
			continue;
		}

		TestTrue(FString::Printf(TEXT("slot %d gets a box"),
				 static_cast<int32>(Slot)), Shown.Contains(Slot));
	}

	// NO SLOT GETS TWO BOXES.
	TSet<ECataclysmAbilitySlot> Seen;
	for (const ECataclysmAbilitySlot Slot : Shown)
	{
		bool bAlready = false;
		Seen.Add(Slot, &bAlready);
		TestFalse(FString::Printf(TEXT("slot %d appears once"),
				  static_cast<int32>(Slot)), bAlready);
	}

	// EVERY SLOT SHOWN HAS A NAME TO WRITE IN ITS BOX, even before anything is
	// granted into it. An unnamed empty box says nothing about why it is empty.
	for (const ECataclysmAbilitySlot Slot : Shown)
	{
		TestFalse(FString::Printf(TEXT("slot %d has a name"),
				  static_cast<int32>(Slot)),
				  UCataclysmSkillBar::NameForEmptySlot(Slot).IsEmpty());
	}

	return true;
}

// ---------------------------------------------------------------------------
// Where the boxes go
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarLayoutTest,
	"Cataclysm.SkillBar.TheBarIsCentredAlongTheBottomAndItsBoxesDoNotOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarLayoutTest::RunTest(const FString& Parameters)
{
	constexpr float Width = 1920.0f;
	constexpr float Height = 1080.0f;

	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	const float Size = UCataclysmSkillBar::BoxSizePx;

	const FVector2D First = UCataclysmSkillBar::BoxOriginFor(0, Count, Width, Height);
	const FVector2D Last =
		UCataclysmSkillBar::BoxOriginFor(Count - 1, Count, Width, Height);

	// CENTRED: the gap to the left edge equals the gap to the right edge.
	//
	// DOUBLES, BECAUSE `FVector2D` HOLDS DOUBLES in Unreal 5. Narrowing them to
	// float here would compile with a warning and compare something slightly
	// different from what the drawing uses.
	const double LeftGap = First.X;
	const double RightGap = Width - (Last.X + Size);

	TestTrue(FString::Printf(
		TEXT("the bar is centred: %.1f px to the left, %.1f to the right"),
		LeftGap, RightGap),
		FMath::IsNearlyEqual(LeftGap, RightGap, 0.01));

	// ALONG THE BOTTOM, and inside the screen.
	TestTrue(FString::Printf(TEXT("the bar sits above the bottom edge: %.1f"),
			 Last.Y + Size), Last.Y + Size < Height);
	TestTrue(TEXT("and below the middle of the screen"), First.Y > Height * 0.5f);
	TestTrue(TEXT("and its left edge is on screen"), First.X > 0.0f);

	// THE BOXES DO NOT OVERLAP, and they are in order.
	for (int32 Index = 1; Index < Count; ++Index)
	{
		const FVector2D Before =
			UCataclysmSkillBar::BoxOriginFor(Index - 1, Count, Width, Height);
		const FVector2D Here =
			UCataclysmSkillBar::BoxOriginFor(Index, Count, Width, Height);

		TestTrue(FString::Printf(TEXT("box %d starts after box %d ends"),
				 Index, Index - 1), Here.X >= Before.X + Size);
		TestTrue(FString::Printf(TEXT("box %d is on the same row"), Index),
				 FMath::IsNearlyEqual(Here.Y, Before.Y, 0.01));
	}

	// THE WIDTH IS THE BOXES PLUS THE GAPS BETWEEN THEM, and no gap after the
	// last one. Worked out here rather than read from the function, so this is a
	// second opinion rather than a restatement.
	const float Expected = Count * UCataclysmSkillBar::BoxSizePx
		+ (Count - 1) * UCataclysmSkillBar::BoxGapPx;

	TestEqual(TEXT("the bar is as wide as its boxes and gaps"),
			  UCataclysmSkillBar::BarWidthFor(Count), Expected, 0.01f);
	TestEqual(TEXT("a bar of no boxes has no width"),
			  UCataclysmSkillBar::BarWidthFor(0), 0.0f, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarClearOfVitalsTest,
	"Cataclysm.SkillBar.TheBarDoesNotRunIntoTheHealthAndManaBars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarClearOfVitalsTest::RunTest(const FString& Parameters)
{
	// THE FAULT THIS RULES OUT IS TWO PIECES OF INTERFACE DRAWN ON TOP OF EACH
	// OTHER. The player's health, mana and energy shield stack upward from the
	// bottom LEFT corner and the skill bar is centred along the bottom, so on a
	// wide screen they are far apart -- and on a narrow one they are not
	// obviously so. Both are drawn every frame with no test between them.
	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	const float Width = UCataclysmSkillBar::NarrowestCheckedViewportPx;

	const FVector2D First = UCataclysmSkillBar::BoxOriginFor(0, Count, Width, 768.0f);

	// WHERE THE PLAYER'S BARS END, worked out from the heads-up display's own
	// numbers rather than copied: they start `PlayerBarMarginPx` in from the left
	// and are `PlayerBarWidthPx` wide.
	const float VitalsRightEdge = ACataclysmHUD::PlayerBarMarginPx
		+ ACataclysmHUD::PlayerBarWidthPx;

	TestTrue(FString::Printf(
		TEXT("on a %.0f pixel screen the bar starts at %.1f, clear of the "
			 "player's bars which end at %.1f"),
		Width, First.X, VitalsRightEdge),
		First.X > VitalsRightEdge);

	return true;
}

// ---------------------------------------------------------------------------
// What a box says
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarCooldownTest,
	"Cataclysm.SkillBar.TheWaitOnASkillIsShownAsItRunsDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarCooldownTest::RunTest(const FString& Parameters)
{
	// THE SWEEP DRAINS FROM FULL TO EMPTY.
	TestEqual(TEXT("a wait that has just started covers the whole box"),
			  UCataclysmSkillBar::CooldownFractionFor(8.0f, 8.0f), 1.0f, 0.001f);
	TestEqual(TEXT("halfway through, half the box"),
			  UCataclysmSkillBar::CooldownFractionFor(4.0f, 8.0f), 0.5f, 0.001f);
	TestEqual(TEXT("a skill that is ready covers none of it"),
			  UCataclysmSkillBar::CooldownFractionFor(0.0f, 8.0f), 0.0f, 0.001f);

	// A SKILL WITH NO COOLDOWN AT ALL IS NOT A SKILL WAITING FOR EVER. The Aura
	// is a toggle and has no cooldown tag, so it reports a duration of zero, and
	// dividing by that would cover its box permanently.
	TestEqual(TEXT("a wait with no length covers none of the box"),
			  UCataclysmSkillBar::CooldownFractionFor(5.0f, 0.0f), 0.0f, 0.001f);
	TestEqual(TEXT("and neither does a negative one"),
			  UCataclysmSkillBar::CooldownFractionFor(5.0f, -3.0f), 0.0f, 0.001f);

	// A REMAINING TIME LONGER THAN THE DURATION IS CLAMPED rather than drawn
	// past the top of the box.
	TestEqual(TEXT("more remaining than the wait was long still covers one box"),
			  UCataclysmSkillBar::CooldownFractionFor(20.0f, 8.0f), 1.0f, 0.001f);

	// THE NUMBER: tenths below ten seconds, whole seconds above.
	TestEqual(TEXT("a skill that is ready shows no number at all"),
			  UCataclysmSkillBar::CooldownTextFor(0.0f), FString());
	TestEqual(TEXT("and neither does a negative wait"),
			  UCataclysmSkillBar::CooldownTextFor(-2.0f), FString());
	TestEqual(TEXT("a short wait is shown to a tenth"),
			  UCataclysmSkillBar::CooldownTextFor(4.24f), FString(TEXT("4.2")));
	TestEqual(TEXT("just under a second still shows something"),
			  UCataclysmSkillBar::CooldownTextFor(0.4f), FString(TEXT("0.4")));

	// TENTHS UP TO A HUNDRED SECONDS, issue #3011: a 14.2 s Ultimate read "15" when
	// tenths stopped at ten, and the owner's enchantment looked unchanged.
	TestEqual(TEXT("**a 14.2 s wait reads 14.2, not 15**"),
			  UCataclysmSkillBar::CooldownTextFor(14.2f), FString(TEXT("14.2")));
	TestEqual(TEXT("ten seconds is shown to a tenth"),
			  UCataclysmSkillBar::CooldownTextFor(10.0f), FString(TEXT("10.0")));

	// ROUNDED UP FROM A HUNDRED SECONDS. Rounding down would show "120" for a wait
	// of 120.9 seconds and "120" again a second later, so the number would appear
	// to stall.
	TestEqual(TEXT("a wait of a hundred seconds or more is shown in whole seconds, rounded up"),
			  UCataclysmSkillBar::CooldownTextFor(120.1f), FString(TEXT("121")));

	// AND THE NUMBER FITS THE BOX AT EVERY LENGTH A COOLDOWN CAN BE. The longest
	// designed wait is far under a thousand seconds, so four characters is the
	// most this can ever produce.
	for (float Seconds = 0.1f; Seconds < 300.0f; Seconds += 0.7f)
	{
		const FString Text = UCataclysmSkillBar::CooldownTextFor(Seconds);
		if (!TestTrue(FString::Printf(
			TEXT("a wait of %.1f seconds reads as \"%s\", which fits the box"),
			Seconds, *Text), Text.Len() <= 4))
		{
			return false;
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarAffordTest,
	"Cataclysm.SkillBar.ASkillTheCharacterCannotPayForIsMarked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarAffordTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;

	// THIS IS THE ONE THAT ALREADY COST SOMEBODY AN EVENING. Issue #653 was
	// reported as "sometimes all of my abilities just become disabled", and it
	// was an empty mana pool with nothing on screen saying so.
	//
	// ON A CHARACTER SINCE ISSUE #1910. The rule is asked of a character's own
	// pool rather than of two numbers, so the numbers are put in its mana.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	Who.AbilitySystem->SetNumericAttributeBase(
		UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100.0f);
	const auto AffordsWith = [&Who, &Mana](float Held, float Cost)
	{
		Who.AbilitySystem->SetNumericAttributeBase(Mana, Held);
		return UCataclysmSkillBar::CanAfford(Who.AbilitySystem, Mana, Cost);
	};

	TestTrue(TEXT("plenty of mana pays a small cost"), AffordsWith(100.0f, 10.0f));
	TestFalse(TEXT("too little mana does not"), AffordsWith(9.0f, 10.0f));

	// EXACTLY ENOUGH IS ENOUGH. A bar that greyed out a skill the character could
	// actually cast would be worse than no bar at all.
	TestTrue(TEXT("exactly enough mana pays"), AffordsWith(10.0f, 10.0f));

	// A FREE SKILL IS ALWAYS PAYABLE, including on an empty pool. The Movement
	// slot's designed cost is zero.
	TestTrue(TEXT("a skill that costs nothing is payable with nothing"),
			 AffordsWith(0.0f, 0.0f));

	// AND NOTHING IS GREYED OUT WHILE THERE IS NO POOL TO READ. A pool that
	// cannot be read reads as zero, so asking it anyway in the frames after a
	// pawn appears would grey out every skill, which is issue #653 again.
	TestTrue(TEXT("with no ability system every cost is payable"),
			 UCataclysmSkillBar::CanAfford(nullptr, Mana, 10.0f));
	AActor* Bare = World->SpawnActor<AActor>(FVector::ZeroVector,
											 FRotator::ZeroRotator);
	const UCataclysmAbilitySystemComponent* NoSets =
		Bare ? NewObject<UCataclysmAbilitySystemComponent>(Bare) : nullptr;
	if (TestNotNull(TEXT("an ability system with no attribute sets"), NoSets))
	{
		TestTrue(TEXT("and with no attribute set holding the pool, neither is any"),
				 UCataclysmSkillBar::CanAfford(NoSets, Mana, 10.0f));
	}

	// AND THE COLOUR FOLLOWS IT. Three states, three different colours: an empty
	// slot, a slot that cannot be paid for, and one that can.
	FCataclysmSkillBarSlot Empty;
	Empty.bFilled = false;

	FCataclysmSkillBarSlot Broke;
	Broke.bFilled = true;
	Broke.bAffordable = false;

	FCataclysmSkillBarSlot Ready;
	Ready.bFilled = true;
	Ready.bAffordable = true;

	TestFalse(TEXT("an empty slot looks different from a ready one"),
			  UCataclysmSkillBar::TintFor(Empty)
				  .Equals(UCataclysmSkillBar::TintFor(Ready), 0.001f));
	TestFalse(TEXT("an unpayable slot looks different from a ready one"),
			  UCataclysmSkillBar::TintFor(Broke)
				  .Equals(UCataclysmSkillBar::TintFor(Ready), 0.001f));
	TestFalse(TEXT("and different from an empty one"),
			  UCataclysmSkillBar::TintFor(Broke)
				  .Equals(UCataclysmSkillBar::TintFor(Empty), 0.001f));

	// EVERY BOX IS DRAWN, whatever state it is in. A colour with no opacity is a
	// box nobody can see, which would look like the bar losing a slot.
	TestTrue(TEXT("an empty box is still visible"),
			 UCataclysmSkillBar::TintFor(Empty).A > 0.0f);
	TestTrue(TEXT("an unpayable box is still visible"),
			 UCataclysmSkillBar::TintFor(Broke).A > 0.0f);
	TestTrue(TEXT("a ready box is still visible"),
			 UCataclysmSkillBar::TintFor(Ready).A > 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarWaterToBloodTest,
	"Cataclysm.SkillBar.ASkillIsPayableFromHealthWhenTheManaPoolBecameHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The bar shows a skill as payable when the cast would be paid from health.
 * Issue #1910.
 *
 * WHAT WENT WRONG. The bar compared raw mana with each skill's cost. Water to
 * Blood sets the mana pool to zero and pays every cost from health, so a
 * Masochist holding it saw every skill with a cost drawn as unaffordable while
 * each one cast.
 *
 * THROUGH `Read`, THE FUNCTION THE HEADS-UP DISPLAY CALLS, rather than
 * `CanAfford` alone, so this fails if the bar stops asking the rule even while
 * the rule itself is right.
 *
 * THE FLAG IS A STAT INPUT, for the reason `FCataclysmSkillWaterToBloodCostTest`
 * gives: the option is asked through `StatForSkill`, so writing the attribute
 * would measure nothing.
 */
bool FCataclysmSkillBarWaterToBloodTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;
	using Vital = UCataclysmVitalAttributeSet;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	const UCataclysmStrikeSkill* Strike = Grant<UCataclysmStrikeSkill>(
		Who, ECataclysmAbilitySlot::Heavy, TEXT("Radius=4; Angle=360"),
		TEXT("Slot.Heavy"));
	if (!TestNotNull(TEXT("a heavy skill was granted"), Strike))
	{
		return false;
	}
	const float Cost = Strike->GetManaCost();
	if (!TestTrue(FString::Printf(TEXT("the heavy skill costs something (%.1f)"),
								  Cost),
				  Cost > 0.0f))
	{
		return false;
	}

	// NO MANA AT ALL, which is how the option leaves a character, and far more
	// health than the cost.
	Who.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxManaAttribute(), 0.0f);
	Who.AbilitySystem->SetNumericAttributeBase(Vital::GetManaAttribute(), 0.0f);
	Who.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(),
											  100'000.0f);
	Who.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(),
											  100'000.0f);

	// THE CONTROL FIRST. Without the option a character with no mana cannot pay,
	// so what follows is evidence of the option and not of a bar that marks
	// everything payable.
	{
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
		const FCataclysmSkillBarSlot* Box = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
		if (!TestNotNull(TEXT("the bar drew a box for the heavy skill"), Box))
		{
			return false;
		}
		TestFalse(TEXT("without the option, no mana cannot pay"), Box->bAffordable);
	}

	FCataclysmStatModifier Traded;
	Traded.Bucket = ECataclysmStatBucket::Flat;
	Traded.Source = ECataclysmModifierSource::PassiveKeystone;
	Traded.Value = 1.0f;

	FCataclysmStatInputs Inputs;
	Inputs.Base = 0.0f;
	Inputs.Modifiers.Add(Traded);

	TMap<FName, FCataclysmStatInputs> Stats;
	Stats.Add(FName(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat), Inputs);
	Who.AbilitySystem->SetStatInputs(MoveTemp(Stats));

	// THE HEADLINE. The same character, holding the option, can pay from health.
	{
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
		const FCataclysmSkillBarSlot* Box = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
		if (!TestNotNull(TEXT("the bar still draws the heavy skill"), Box))
		{
			return false;
		}
		TestTrue(TEXT("holding the option, it is payable from health"),
				 Box->bAffordable);
	}

	// AND HEALTH IS ASKED THE WAY THE CAST ASKS IT: strictly more than the cost,
	// because a cost that took the last of it would kill.
	Who.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Cost);
	{
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
		const FCataclysmSkillBarSlot* Box = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
		if (!TestNotNull(TEXT("and draws it again"), Box))
		{
			return false;
		}
		TestFalse(TEXT("with health exactly equal to the cost it is not payable"),
				  Box->bAffordable);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarHealthLimitsTest,
	"Cataclysm.SkillBar.ACostPaidFromHealthIsShownAsPayableWithinItsTwoLimits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Water to Blood's two limits, on the bar: "a skill cannot be used when this cost would take your last health at once, or when
 * it is higher than your maximum health". The Masochist tree edit, 2026-12-21. What is owed is not taken at once, so owing
 * half of a cost halves what the first limit asks and owing all of it leaves the second alone.
 */
bool FCataclysmSkillBarHealthLimitsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;
	using Vital = UCataclysmVitalAttributeSet;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	Who.AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Who.Actor));
	const UCataclysmStrikeSkill* Strike = Grant<UCataclysmStrikeSkill>(
		Who, ECataclysmAbilitySlot::Heavy, TEXT("Radius=4; Angle=360"), TEXT("Slot.Heavy"));
	if (!TestNotNull(TEXT("a heavy skill was granted"), Strike))
	{
		return false;
	}
	FCataclysmStatModifier Traded;
	Traded.Bucket = ECataclysmStatBucket::Flat;
	Traded.Source = ECataclysmModifierSource::PassiveKeystone;
	Traded.Value = 1.0f;
	FCataclysmStatInputs Inputs;
	Inputs.Base = 0.0f;
	Inputs.Modifiers.Add(Traded);
	TMap<FName, FCataclysmStatInputs> Stats;
	Stats.Add(FName(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat), Inputs);
	Who.AbilitySystem->SetStatInputs(MoveTemp(Stats));

	const float Cost = Strike->ManaCostFor(Who.AbilitySystem);
	if (!TestTrue(FString::Printf(TEXT("the heavy skill costs more than 4 (%.1f)"), Cost), Cost > 4.0f))
	{
		return false;
	}

	struct FCase
	{
		const TCHAR* When;
		float OwedShare;
		float MaximumHealth;
		float Health;
		bool bPayable;
	};
	for (const FCase& Each : {FCase{TEXT("one health less than the cost"), 0.0f, 100000.0f, Cost - 1.0f, false},
							  FCase{TEXT("one health more than the cost"), 0.0f, 100000.0f, Cost + 1.0f, true},
							  FCase{TEXT("owing half, one health less than the other half"), 50.0f, 100000.0f,
									Cost * 0.5f - 1.0f, false},
							  FCase{TEXT("owing half, one health more than the other half"), 50.0f, 100000.0f,
									Cost * 0.5f + 1.0f, true},
							  FCase{TEXT("owing all of it, with 1 health"), 100.0f, 100000.0f, 1.0f, true},
							  FCase{TEXT("owing all of it, above maximum health"), 100.0f, Cost - 1.0f, Cost - 1.0f, false}})
	{
		Who.AbilitySystem->SetNumericAttributeBase(
			UCataclysmClassResourceAttributeSet::GetDeferredHealthCostShareAttribute(), Each.OwedShare);
		Who.AbilitySystem->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), Each.MaximumHealth);
		Who.AbilitySystem->SetNumericAttributeBase(Vital::GetHealthAttribute(), Each.Health);
		const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
		const FCataclysmSkillBarSlot* Box = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
		if (!TestNotNull(TEXT("the bar draws the heavy skill"), Box))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s: shown as payable"), Each.When), Box->bAffordable, Each.bPayable);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarKeyTest,
	"Cataclysm.SkillBar.EveryKeyTheGameBindsFitsInABox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarKeyTest::RunTest(const FString& Parameters)
{
	// THE KEYS THE GAME ACTUALLY BINDS, from the two mapping contexts in
	// `tools/generate_input_assets.py`. The Support slot is on W under mouse
	// movement and on 1 under keyboard movement, which is why both are here.
	TestEqual(TEXT("the right mouse button is RMB"),
			  UCataclysmSkillBar::KeyTextFor(EKeys::RightMouseButton),
			  FString(TEXT("RMB")));
	TestEqual(TEXT("the space bar is Space"),
			  UCataclysmSkillBar::KeyTextFor(EKeys::SpaceBar),
			  FString(TEXT("Space")));
	TestEqual(TEXT("the 1 key is 1 and not One"),
			  UCataclysmSkillBar::KeyTextFor(EKeys::One), FString(TEXT("1")));
	TestEqual(TEXT("a letter key is itself"),
			  UCataclysmSkillBar::KeyTextFor(EKeys::Q), FString(TEXT("Q")));

	// AND EVERY ONE OF THEM FITS. Five characters is what the box holds at the
	// size this text is drawn; the engine's own names -- "Right Mouse Button",
	// "Space Bar", "One" -- are what this function exists to avoid.
	const TArray<FKey> Bound = {
		EKeys::RightMouseButton, EKeys::Q, EKeys::W, EKeys::One,
		EKeys::E, EKeys::R, EKeys::SpaceBar,
	};

	for (const FKey& Key : Bound)
	{
		const FString Text = UCataclysmSkillBar::KeyTextFor(Key);

		TestFalse(FString::Printf(TEXT("%s has a label"), *Key.ToString()),
				  Text.IsEmpty());
		// MEASURED, NOT COUNTED (2026-12-16). This said "five characters or fewer" until the bar's text was measured;
		// "Space" is five characters and measured wider than the box at the size the key was drawn.
		FCataclysmSkillBarSlot Box;
		Box.Key = Text;
		const FVector2D Origin(100.0f, 100.0f);
		const FCataclysmPlacedText Placed =
			UCataclysmSkillBar::BoxTextFor(Box, Origin, CataclysmSkillBarTextTest::Measure).Key;
		TestTrue(FString::Printf(TEXT("%s reads as \"%s\", which fits the box: %s"), *Key.ToString(), *Text,
								 *CataclysmSkillBarTextTest::Describe(Placed)),
				 Placed.IsShown() && CataclysmSkillBarTextTest::Inside(Placed, Origin, UCataclysmSkillBar::BoxSizePx));
		FCataclysmSkillBarSlot Widest;
		Widest.Key = UCataclysmSkillBar::KeyReference;
		TestEqual(FString::Printf(TEXT("and \"%s\" is drawn at the size \"%s\" is"), *Text,
								  UCataclysmSkillBar::KeyReference),
				  Placed.Scale,
				  UCataclysmSkillBar::BoxTextFor(Widest, Origin, CataclysmSkillBarTextTest::Measure).Key.Scale);
	}

	// A KEY THAT IS NOT BOUND TO ANYTHING HAS NO LABEL, rather than a label
	// saying so. An empty box with a name under it is honest; a box reading
	// "None" looks like a key called None.
	TestTrue(TEXT("an invalid key has no label"),
			 UCataclysmSkillBar::KeyTextFor(FKey()).IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarNameTest,
	"Cataclysm.SkillBar.ALongSkillNameIsShortenedToFitAndSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarNameTest::RunTest(const FString& Parameters)
{
	// THE FAULT THIS RULES OUT IS TWO NAMES PRINTED OVER EACH OTHER. The weapon skill matrix holds names such as
	// "Devastating Cleave", and the boxes are 64 pixels apart. MEASURED IN PIXELS SINCE 2026-12-16: until then this
	// counted characters against a limit of eleven, which measured about 115 pixels, and the owner's screenshot showed
	// the names run together.
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const float Width = UCataclysmSkillBar::NameWidthPx();
	const float Scale = UCataclysmSkillBar::NameScaleFor(Measure);
	AddInfo(FString::Printf(TEXT("NAME SIZE: scale %.3f; a line may be %.1f px; \"%s\" measures %.1f px"), Scale, Width,
							UCataclysmSkillBar::NameReference, Measure(UCataclysmSkillBar::NameReference, Scale).X));
	TestTrue(TEXT("nine characters of a real name fit one line, as ruled"),
			 Measure(UCataclysmSkillBar::NameReference, Scale).X <= Width + 0.01);
	TestTrue(TEXT("and a line is no wider than a box and its gap, so two names do not meet"),
			 Width < UCataclysmSkillBar::BoxSizePx + UCataclysmSkillBar::BoxGapPx);

	TestEqual(TEXT("a short name is left alone, on one line"),
			  FString::Join(UCataclysmSkillBar::NameLinesFor(TEXT("Cleave"), Width, Scale, Measure), TEXT("|")),
			  FString(TEXT("Cleave")));
	TestEqual(TEXT("an empty name has no lines"),
			  UCataclysmSkillBar::NameLinesFor(FString(), Width, Scale, Measure).Num(), 0);

	// EVERY CASE: two words, a word too wide for a line, and more words than two lines hold.
	for (const TCHAR* Name : {TEXT("Devastating Cleave"), TEXT("Conflagration"), TEXT("Molten Edge of the Burning Sky"),
							  TEXT("Infernal Pyre")})
	{
		const TArray<FString> Lines = UCataclysmSkillBar::NameLinesFor(Name, Width, Scale, Measure);
		AddInfo(FString::Printf(TEXT("NAME: \"%s\" is drawn as \"%s\""), Name, *FString::Join(Lines, TEXT(" | "))));
		TestTrue(FString::Printf(TEXT("\"%s\" has one or two lines"), Name),
				 Lines.Num() >= 1 && Lines.Num() <= UCataclysmSkillBar::NameLinesMost);
		FString Rejoined;
		for (const FString& Line : Lines)
		{
			TestTrue(FString::Printf(TEXT("\"%s\" measures %.1f px, within %.1f"), *Line, Measure(Line, Scale).X, Width),
					 Measure(Line, Scale).X <= Width + 0.01);
			Rejoined += (Rejoined.IsEmpty() ? TEXT("") : TEXT(" ")) + Line;
		}
		const bool bWhole = Rejoined == Name;
		TestTrue(FString::Printf(TEXT("\"%s\" is either whole or marked as shortened"), Name),
				 bWhole || Rejoined.EndsWith(TEXT(".")) || Lines[0].EndsWith(TEXT(".")));
	}
	const TArray<FString> TooWide = UCataclysmSkillBar::NameLinesFor(TEXT("Conflagration"), Width, Scale, Measure);
	TestTrue(TEXT("a single word too wide for a line is cut and marked with a full stop"),
			 TooWide.Num() == 1 && TooWide[0].EndsWith(TEXT(".")) && FString(TEXT("Conflagration")).StartsWith(TooWide[0].LeftChop(1)));
	const TArray<FString> TwoWords = UCataclysmSkillBar::NameLinesFor(TEXT("Infernal Pyre"), Width, Scale, Measure);
	TestEqual(TEXT("two words that do not fit one line are broken at the space"), FString::Join(TwoWords, TEXT("|")),
			  FString(TEXT("Infernal|Pyre")));

	// AND EVERY SLOT'S OWN NAME ALREADY FITS, so an empty bar is never a row of shortened words.
	for (const ECataclysmAbilitySlot Slot : UCataclysmSkillBar::SlotsShown())
	{
		const FString Name = UCataclysmSkillBar::NameForEmptySlot(Slot);
		TestEqual(FString::Printf(TEXT("the name \"%s\" fits without shortening"), *Name),
				  FString::Join(UCataclysmSkillBar::NameLinesFor(Name, Width, Scale, Measure), TEXT(" ")), Name);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarNoPlayerTest,
	"Cataclysm.SkillBar.ReadingTheBarOfNothingGivesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarNoPlayerTest::RunTest(const FString& Parameters)
{
	// A HEADS-UP DISPLAY DRAWS BEFORE THERE IS A PAWN TO DRAW FOR, on the frames
	// between a level opening and a player appearing. Answering with an empty bar
	// is what lets the drawing code ask without checking first.
	TestEqual(TEXT("no player means no boxes"),
			  UCataclysmSkillBar::Read(nullptr).Num(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// A skill a lock is refusing. Issue #1810
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarUnscopedLockTest,
	"Cataclysm.SkillBar.AnUnscopedLockMarksEverySkillOnTheBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarUnscopedLockTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;

	// WHAT A SILENCED PLAYER SAW BEFORE THIS: nothing. Issue #1810. The refusal
	// in `UCataclysmSkillTemplate::CanActivateAbility` returns before the
	// engine's own checks so the player is not told the wrong reason, and no
	// reason was ever put in its place. This is the reason.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	const bool bGranted =
		Grant<UCataclysmMovementSkill>(Who, ECataclysmAbilitySlot::Movement,
									   TEXT("Mode=Blink; Range=9; Radius=2"),
									   TEXT("Slot.Movement")) != nullptr
		&& Grant<UCataclysmStrikeSkill>(Who, ECataclysmAbilitySlot::Heavy,
										TEXT("Radius=4; Angle=360"),
										TEXT("Slot.Heavy")) != nullptr;
	if (!TestTrue(TEXT("two skills were granted"), bGranted))
	{
		return false;
	}

	// THE CONTROL FIRST, so what follows is evidence of the lock rather than of
	// a bar that marks everything.
	{
		const TArray<FCataclysmSkillBarSlot> Before = UCataclysmSkillBar::Read(Who.Actor);
		const FCataclysmSkillBarSlot* Step = BoxFor(Before, ECataclysmAbilitySlot::Movement);
		const FCataclysmSkillBarSlot* Swing = BoxFor(Before, ECataclysmAbilitySlot::Heavy);
		if (!TestNotNull(TEXT("the bar drew a box for the movement skill"), Step)
			|| !TestNotNull(TEXT("and one for the heavy skill"), Swing))
		{
			return false;
		}
		if (!TestTrue(TEXT("both boxes hold a skill"), Step->bFilled && Swing->bFilled))
		{
			return false;
		}
		TestFalse(TEXT("neither is marked locked before anything locks them"),
				  Step->bLocked || Swing->bLocked);
	}

	// THE LOCK, CARRYING NO TAGS, which is what "preventing all skill usage"
	// means and what the dungeon rule `Celestial_Edict_of_Silence` applies.
	LockSkills(Who, FGameplayTag());

	const TArray<FCataclysmSkillBarSlot> After = UCataclysmSkillBar::Read(Who.Actor);

	int32 Holding = 0;
	int32 Marked = 0;
	for (const FCataclysmSkillBarSlot& Box : After)
	{
		if (!Box.bFilled)
		{
			continue;
		}
		++Holding;
		Marked += Box.bLocked ? 1 : 0;
	}

	// COUNTED RATHER THAN SPOT-CHECKED, so this says how many boxes it looked at
	// as well as what it found. An empty box holds no skill and is not counted
	// either way; only two of the six slots were granted anything.
	TestEqual(TEXT("the bar drew two boxes holding a skill"), Holding, 2);
	TestEqual(TEXT("and an unscoped lock marks every one of them"), Marked, Holding);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarScopedLockTest,
	"Cataclysm.SkillBar.ALockScopedToOneSlotMarksOnlyThatBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarScopedLockTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;

	// THIS IS THE TEST THE WHOLE DESIGN RESTS ON, and the test above cannot do
	// its job. Issue #1810. The lock is read through
	// `UCataclysmAbilitySystemComponent::StatForSkill`, which scopes each
	// modifier by the tags it is handed, so one stat serves both an enchantment
	// that locks a single slot and a dungeon rule that locks everything.
	//
	// THE OBVIOUS MISTAKE IS TO READ IT ONCE FOR THE WHOLE BAR, the way mana is
	// read once above -- and an UNSCOPED lock answers the same either way, so the
	// test above would pass with that mistake in place. A scoped lock is the only
	// arrangement where the two implementations differ.
	//
	// `game/Data/EnchantmentEffects.csv` holds two rows that do exactly this, so
	// it is not a hypothetical shape: one is scoped to `Slot.Movement` and one to
	// `Slot.Ultimate`.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	const bool bGranted =
		Grant<UCataclysmMovementSkill>(Who, ECataclysmAbilitySlot::Movement,
									   TEXT("Mode=Blink; Range=9; Radius=2"),
									   TEXT("Slot.Movement")) != nullptr
		&& Grant<UCataclysmStrikeSkill>(Who, ECataclysmAbilitySlot::Heavy,
										TEXT("Radius=4; Angle=360"),
										TEXT("Slot.Heavy")) != nullptr;
	if (!TestTrue(TEXT("two skills were granted"), bGranted))
	{
		return false;
	}

	LockSkills(Who, CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Movement));

	const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
	const FCataclysmSkillBarSlot* Step = BoxFor(Bar, ECataclysmAbilitySlot::Movement);
	const FCataclysmSkillBarSlot* Swing = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
	if (!TestNotNull(TEXT("the bar drew a box for the movement skill"), Step)
		|| !TestNotNull(TEXT("and one for the heavy skill"), Swing))
	{
		return false;
	}
	if (!TestTrue(TEXT("both boxes hold a skill, so both could have been marked"),
				  Step->bFilled && Swing->bFilled))
	{
		return false;
	}

	// BOTH ASSERTIONS OR NEITHER. Either one alone passes for an implementation
	// that ignores the scoping entirely -- marking everything, or marking
	// nothing -- which is the argument
	// `Cataclysm.Skills.ALockScopedToOneSlotLeavesTheOtherSlotsAlone` already
	// makes where it holds the same property at the refusal.
	TestTrue(TEXT("a lock scoped to the movement slot marks the movement box"),
			 Step->bLocked);
	TestFalse(TEXT("and leaves the box in another slot alone"), Swing->bLocked);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarLockedTintTest,
	"Cataclysm.SkillBar.ALockedAndUnaffordableBoxShowsLockedRatherThanUnaffordable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarLockedTintTest::RunTest(const FString& Parameters)
{
	// A LOCKED SKILL IS REFUSED AT EVERY MANA LEVEL, so the lock is the fact that
	// decides whether the box can be used and the other order would tell a
	// silenced player to go and find mana. The same kind of argument `TintFor`
	// already makes for showing unpayable before the wait.
	FCataclysmSkillBarSlot Both;
	Both.bFilled = true;
	Both.bLocked = true;
	Both.bAffordable = false;

	FCataclysmSkillBarSlot Broke;
	Broke.bFilled = true;
	Broke.bLocked = false;
	Broke.bAffordable = false;

	FCataclysmSkillBarSlot Locked;
	Locked.bFilled = true;
	Locked.bLocked = true;
	Locked.bAffordable = true;

	FCataclysmSkillBarSlot Ready;
	Ready.bFilled = true;

	// THE WINDOW HAS TO EXIST BEFORE THE ASSERTION MEANS ANYTHING. If the locked
	// and unpayable colours were ever given the same value, the assertion below
	// would pass whichever order `TintFor` checked them in, and this test would
	// go on passing while saying nothing. Asserted first for that reason.
	if (!TestFalse(TEXT("the locked and unpayable colours differ, so an order exists"),
				   UCataclysmSkillBar::TintFor(Locked)
					   .Equals(UCataclysmSkillBar::TintFor(Broke), 0.001f)))
	{
		return false;
	}
	if (!TestTrue(TEXT("and the box under test really is both locked and unpayable"),
				  Both.bLocked && !Both.bAffordable))
	{
		return false;
	}

	TestTrue(TEXT("a box that is both shows the locked colour"),
			 UCataclysmSkillBar::TintFor(Both)
				 .Equals(UCataclysmSkillBar::TintFor(Locked), 0.001f));

	// AND IT IS ITS OWN STATE, not a shade of one that already existed.
	TestFalse(TEXT("a locked box looks different from a ready one"),
			  UCataclysmSkillBar::TintFor(Locked)
				  .Equals(UCataclysmSkillBar::TintFor(Ready), 0.001f));

	// EVERY BOX IS STILL DRAWN, for the reason the affordability test gives: a
	// colour with no opacity is a box nobody can see, which reads as the bar
	// losing a slot.
	TestTrue(TEXT("a locked box is still visible"),
			 UCataclysmSkillBar::TintFor(Locked).A > 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarNoLockTest,
	"Cataclysm.SkillBar.NoBoxIsMarkedWhenNothingIsLocked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarNoLockTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;

	// THE CONTROL FOR THE WHOLE FEATURE. A bar that marked every box locked would
	// pass both tests above and would grey out every skill of every character who
	// has no lock on them at all, which is the fault issue #653 was reported as
	// and which `bAffordable`'s own comment was written to prevent repeating.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	if (!TestNotNull(TEXT("a skill was granted"),
					 Grant<UCataclysmStrikeSkill>(Who, ECataclysmAbilitySlot::Heavy,
												  TEXT("Radius=4; Angle=360"),
												  TEXT("Slot.Heavy"))))
	{
		return false;
	}

	const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);

	int32 Holding = 0;
	int32 Marked = 0;
	for (const FCataclysmSkillBarSlot& Box : Bar)
	{
		Holding += Box.bFilled ? 1 : 0;
		Marked += Box.bLocked ? 1 : 0;
	}

	TestEqual(TEXT("the bar drew one box holding a skill"), Holding, 1);
	TestEqual(TEXT("and no box of any kind is marked locked"), Marked, 0);

	// AND NOTHING IS SAID IN WORDS EITHER, which is the other half: a character
	// nothing has locked must not be told their skills are locked.
	TestFalse(TEXT("and the words are not shown"),
			  UCataclysmSkillBar::EverySkillIsLocked(Bar));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarLockedWordTest,
	"Cataclysm.SkillBar.TheWordIsShownOnlyWhileEveryDrawnSlotIsLocked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarLockedWordTest::RunTest(const FString& Parameters)
{
	// SOME LOCKED IS NOT THE SAME AS ALL LOCKED, and the difference is the whole
	// reason this function exists. Issue #1810. A single-slot enchantment lock is
	// the bar's business and a line of text across the screen for one greyed box
	// would be noise; fifteen seconds with every skill refused is the case a
	// player reads as the game having stopped working.
	auto Slot = [](bool bFilled, bool bLocked)
	{
		FCataclysmSkillBarSlot Box;
		Box.bFilled = bFilled;
		Box.bLocked = bLocked;
		return Box;
	};

	TArray<FCataclysmSkillBarSlot> AllLocked;
	TArray<FCataclysmSkillBarSlot> OneLocked;
	TArray<FCataclysmSkillBarSlot> NoneLocked;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		AllLocked.Add(Slot(true, true));
		OneLocked.Add(Slot(true, Index == 0));
		NoneLocked.Add(Slot(true, false));
	}

	TestTrue(TEXT("six skills, all locked, says so"),
			 UCataclysmSkillBar::EverySkillIsLocked(AllLocked));
	TestFalse(TEXT("six skills with one locked says nothing"),
			  UCataclysmSkillBar::EverySkillIsLocked(OneLocked));
	TestFalse(TEXT("and six skills with none locked says nothing"),
			  UCataclysmSkillBar::EverySkillIsLocked(NoneLocked));

	// FIVE LOCKED OUT OF SIX IS STILL NOT ALL OF THEM. The case above has one
	// locked; this one has one NOT locked, which is the boundary the word turns
	// on and the case an "any locked" reading and an "all locked" reading agree
	// about least.
	TArray<FCataclysmSkillBarSlot> AllButOne = AllLocked;
	AllButOne[5] = Slot(true, false);
	TestFalse(TEXT("five of six locked still says nothing"),
			  UCataclysmSkillBar::EverySkillIsLocked(AllButOne));

	// AN EMPTY BOX HOLDS NO SKILL, so it is neither locked nor unlocked. A
	// character with a slot spare must not be silenced from saying anything, and
	// a character with no skills at all is unarmed rather than silenced.
	TArray<FCataclysmSkillBarSlot> LockedAndEmpty;
	LockedAndEmpty.Add(Slot(true, true));
	LockedAndEmpty.Add(Slot(false, false));
	TestTrue(TEXT("an empty box beside a locked one does not stop the words"),
			 UCataclysmSkillBar::EverySkillIsLocked(LockedAndEmpty));

	TArray<FCataclysmSkillBarSlot> Empty;
	Empty.Add(Slot(false, false));
	TestFalse(TEXT("a bar holding no skills at all says nothing"),
			  UCataclysmSkillBar::EverySkillIsLocked(Empty));
	TestFalse(TEXT("and neither does an empty bar"),
			  UCataclysmSkillBar::EverySkillIsLocked(TArray<FCataclysmSkillBarSlot>()));

	// AND THE WORDS MUST NOT SAY THE PLAYER CANNOT ACT, because that is false:
	// `UCataclysmSkillTemplate::CanActivateAbility` exempts the basic attack
	// unconditionally and `Celestial_Edict_of_Silence`'s row says "Only basic
	// attacks function during this period". The bar draws no box for that slot,
	// so this line is the only place the player is told.
	const FString Notice = UCataclysmSkillBar::LockedNotice();
	TestFalse(TEXT("the words are not empty"), Notice.IsEmpty());
	TestTrue(TEXT("and they say the basic attack still works"),
			 Notice.Contains(TEXT("BASIC ATTACK")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarGrantedNameTest,
	"Cataclysm.SkillBar.ABoxShowsTheNameOfTheSkillTheWeaponGranted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarGrantedNameTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;

	// THIS IS A DEFECT THE LOCK WORK FOUND, NOT PART OF THE LOCK. Issue #1810.
	// `CataclysmSkillBarAbilityIn` returned `Spec.Ability`, which is the CLASS
	// DEFAULT OBJECT. Everything that tells one granted skill from another is
	// stamped on the INSTANCE by `UCataclysmWeaponSlotsComponent`, so
	// `DisplayedName()` answered empty and `Read` fell through to
	// `NameForEmptySlot` -- every box on the bar showed its slot's generic name
	// instead of the skill the weapon granted, for as long as that helper has
	// existed.
	//
	// NOTHING NOTICED BECAUSE NOTHING CALLED `Read` WITH A CHARACTER. The only
	// call in this file before the lock tests was `Read(nullptr)`. This test
	// exists so the fallback written to stop an empty box cannot go back to
	// covering a real name.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	UCataclysmStrikeSkill* Granted =
		Grant<UCataclysmStrikeSkill>(Who, ECataclysmAbilitySlot::Heavy,
									 TEXT("Radius=4; Angle=360"), TEXT("Slot.Heavy"));
	if (!TestNotNull(TEXT("a skill was granted"), Granted))
	{
		return false;
	}

	// A NAME THAT COULD NOT COME FROM ANYWHERE ELSE, so a box carrying it proves
	// the instance was read. The slot's own fallback is the string this is being
	// told apart from, and it is asserted below rather than assumed.
	Granted->SkillName = TEXT("Riven Arc");

	const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
	const FCataclysmSkillBarSlot* Box = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
	if (!TestNotNull(TEXT("the bar drew a box for the granted skill"), Box))
	{
		return false;
	}

	const FString Fallback =
		UCataclysmSkillBar::NameForEmptySlot(ECataclysmAbilitySlot::Heavy);
	if (!TestFalse(TEXT("the granted name and the slot's fallback differ, so an "
						"answer exists"),
				   Granted->SkillName.Equals(Fallback)))
	{
		return false;
	}

	TestEqual(TEXT("the box shows the granted skill's own name"),
			  Box->Name, FString(TEXT("Riven Arc")));
	TestNotEqual(TEXT("and not the slot's generic name"), Box->Name, Fallback);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarNextUseLineTest,
	"Cataclysm.SkillBar.TheNextUseLineNamesEachKindOfChargeHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The line drawn above the bar for held next-use charges. Issue #1833, phase 2:
 * the owner's rule that every system ships with a basic interface. One entry
 * per kind, the count only when more than one is held, and nothing at all when
 * none are.
 */
bool FCataclysmSkillBarNextUseLineTest::RunTest(const FString&)
{
	TestEqual(TEXT("one skill charge of 60 and two attack charges worth 40"),
		UCataclysmSkillBar::NextUseLine(60.0f, 1, 40.0f, 2),
		FString(TEXT("Next skill +60%   Next attack +40% (2)")));
	TestTrue(TEXT("and nothing held draws nothing"),
		UCataclysmSkillBar::NextUseLine(0.0f, 0, 0.0f, 0).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarHeldStacksLineTest,
	"Cataclysm.SkillBar.TheLineNamesEffectivenessAndEachEnchantmentsOwnStacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The line above the bar, with an effectiveness charge and two enchantments'
 * own stacks. Issue #1833, timed grants: the own stacks of #2083 shipped with
 * nothing on screen, which the owner's standing rule forbids. "Every 10 seconds
 * gain a stack of momentum" is two rows, on attack and spell damage, granted
 * together, and shows as ONE entry.
 */
bool FCataclysmSkillBarHeldStacksLineTest::RunTest(const FString&)
{
	const TArray<FString> Stacks = {
		UCataclysmSkillBar::OwnStacksEntry(
			{FName(TEXT("attack_damage")), FName(TEXT("spell_damage"))}, 3, 5),
		UCataclysmSkillBar::OwnStacksEntry({FName(TEXT("armor"))}, 2, 10),
	};
	TestEqual(TEXT("a skill charge, an effectiveness charge and two enchantments' stacks"),
		UCataclysmSkillBar::NextUseLine(60.0f, 1, 0.0f, 0, 300.0f, Stacks),
		FString(TEXT("Next skill +60%   Next skill 300% effectiveness   "
					 "attack/spell damage 3/5   armor 2/10")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarHitsInARowTest,
	"Cataclysm.SkillBar.TheLineSaysWhenACountIsHitsInARow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A count of hits in a row on one enemy says so, and a timed stack of the same
 * stats does not. Issue #1833, phase 2: without it the two entries would read
 * the same.
 */
bool FCataclysmSkillBarHitsInARowTest::RunTest(const FString&)
{
	const TArray<FName> Damage = {FName(TEXT("attack_damage")), FName(TEXT("spell_damage"))};
	TestEqual(TEXT("hits in a row"),
		UCataclysmSkillBar::OwnStacksEntry(Damage, 3, 8, /*bConsecutiveHits=*/true),
		FString(TEXT("attack/spell damage 3/8 (hits in a row)")));
	TestEqual(TEXT("a timed stack of the same stats"),
		UCataclysmSkillBar::OwnStacksEntry(Damage, 3, 5),
		FString(TEXT("attack/spell damage 3/5")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarEveryNthTest,
	"Cataclysm.SkillBar.TheLineCountsEachEveryNthRowAgainstItsN",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The line above the bar with one count of each "every Nth" kind, so the player
 * sees the Nth coming. Issue #1833, phase 2.
 */
bool FCataclysmSkillBarEveryNthTest::RunTest(const FString&)
{
	const TArray<FString> Counts = {
		UCataclysmSkillBar::NthEntry(ECataclysmEveryNth::HitTaken, 4, 5),
		UCataclysmSkillBar::NthEntry(ECataclysmEveryNth::SpellCast, 2, 3),
		UCataclysmSkillBar::NthEntry(ECataclysmEveryNth::Attack, 9, 10),
	};
	TestEqual(TEXT("each count against its N"),
		UCataclysmSkillBar::NextUseLine(0.0f, 0, 0.0f, 0, 0.0f, Counts),
		FString(TEXT("Hit taken 4/5   Spell 2/3   Attack 9/10")));
	return true;
}

// ---------------------------------------------------------------------------
// The pop-up over a box. Issue #1193.
// ---------------------------------------------------------------------------

/**
 * A box carries the written description of the skill the weapon granted, for the pop-up. Issue #1193. The same
 * instance-level read as `ABoxShowsTheNameOfTheSkillTheWeaponGranted`, for the same reason: the row's words are
 * stamped on the granted instance, not on the class. Prints "SKILL POPUP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarGrantedDescriptionTest,
	"Cataclysm.SkillBar.ABoxCarriesTheDescriptionOfTheSkillTheWeaponGranted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarGrantedDescriptionTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FBarCharacter Who(World);
	UCataclysmStrikeSkill* Granted =
		Grant<UCataclysmStrikeSkill>(Who, ECataclysmAbilitySlot::Heavy,
									 TEXT("Radius=4; Angle=360"), TEXT("Slot.Heavy"));
	if (!TestNotNull(TEXT("a skill was granted"), Granted))
	{
		return false;
	}
	Granted->SkillName = TEXT("Riven Arc");
	Granted->SkillDescription = TEXT("Swing in a wide arc that splits the ground.");

	const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(Who.Actor);
	const FCataclysmSkillBarSlot* Box = BoxFor(Bar, ECataclysmAbilitySlot::Heavy);
	if (!TestNotNull(TEXT("the bar drew a box for the granted skill"), Box))
	{
		return false;
	}
	const TArray<FString> Lines = UCataclysmSkillBar::PopupLinesFor(*Box);
	AddInfo(FString::Printf(TEXT("SKILL POPUP: name '%s'; description '%s'; %d lines [%s]"), *Box->Name, *Box->Description,
							Lines.Num(), *FString::Join(Lines, TEXT(" | "))));

	TestEqual(TEXT("CONTROL: the box shows the granted skill's name"), Box->Name, FString(TEXT("Riven Arc")));
	TestEqual(TEXT("the box carries the granted skill's description"), Box->Description,
			  FString(TEXT("Swing in a wide arc that splits the ground.")));
	// THE COST LINE BETWEEN THEM since issue #2801, which is what a press of the skill costs.
	if (TestEqual(TEXT("and the pop-up shows the name, the cost, the description, then the tags"), Lines.Num(), 4))
	{
		TestTrue(TEXT("its second line is the cost"), Lines[1].StartsWith(TEXT("Costs ")));
		TestEqual(TEXT("its third the description"), Lines[2],
				  FString(TEXT("Swing in a wide arc that splits the ground.")));
		TestEqual(TEXT("and its last the tags in words"), Lines[3], FString(TEXT("Tags: Heavy")));
	}
	return true;
}

/**
 * The box under a point: a box's left and top edges are inside it, its right and bottom edges are not, and a point in
 * the gap between two boxes is in none. Issue #1193. Read for the third of six boxes on a 1920 by 1080 screen.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarBoxUnderTest,
	"Cataclysm.SkillBar.APointFindsTheBoxItIsInAndTheEdgesAreHalfOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarBoxUnderTest::RunTest(const FString& Parameters)
{
	constexpr int32 Count = 6;
	constexpr float Width = 1920.0f;
	constexpr float Height = 1080.0f;
	const float Size = UCataclysmSkillBar::BoxSizePx;
	const FVector2D At = UCataclysmSkillBar::BoxOriginFor(2, Count, Width, Height);

	auto Under = [&](float X, float Y) { return UCataclysmSkillBar::BoxUnder(FVector2D(X, Y), Count, Width, Height); };

	TestEqual(TEXT("a point in the middle of the third box is in it"), Under(At.X + Size * 0.5f, At.Y + Size * 0.5f), 2);
	TestEqual(TEXT("a point on its left and top edges is in it"), Under(At.X, At.Y), 2);
	TestEqual(TEXT("a point on its right edge is not"), Under(At.X + Size, At.Y + Size * 0.5f), INDEX_NONE);
	TestEqual(TEXT("nor one on its bottom edge"), Under(At.X + Size * 0.5f, At.Y + Size), INDEX_NONE);
	TestEqual(TEXT("a point in the gap after it is in no box"),
			  Under(At.X + Size + UCataclysmSkillBar::BoxGapPx * 0.5f, At.Y + Size * 0.5f), INDEX_NONE);
	TestEqual(TEXT("and a point above the bar is in none"), Under(At.X + Size * 0.5f, At.Y - 1.0f), INDEX_NONE);
	return true;
}

/**
 * The pop-up's lines: the name, then the description wrapped at `PopupWrapChars` with words kept whole; a word longer
 * than the width on a line of its own; a box with no description shows its name alone, and one with no name nothing.
 * Issue #1193.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarPopupLinesTest,
	"Cataclysm.SkillBar.ThePopupNamesTheSkillThenWrapsItsDescription",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillBarPopupLinesTest::RunTest(const FString& Parameters)
{
	FCataclysmSkillBarSlot Box;
	Box.Name = TEXT("Sundering Arc");
	Box.Description = TEXT("Swing your greataxe in a brutal horizontal arc that hits all enemies in a wide cone, "
						   "dealing heavy damage to each.");
	const TArray<FString> Lines = UCataclysmSkillBar::PopupLinesFor(Box);

	TestTrue(TEXT("the name first"), Lines.Num() > 0 && Lines[0] == Box.Name);
	bool bFits = true;
	TArray<FString> Rejoined;
	for (int32 Index = 1; Index < Lines.Num(); ++Index)
	{
		bFits = bFits && Lines[Index].Len() <= UCataclysmSkillBar::PopupWrapChars;
		Rejoined.Add(Lines[Index]);
	}
	TestTrue(TEXT("the description takes more than one line"), Lines.Num() > 2);
	TestTrue(TEXT("no line is wider than the width"), bFits);
	TestEqual(TEXT("and the lines rejoined are the description, every word kept whole"),
			  FString::Join(Rejoined, TEXT(" ")), Box.Description);

	// THE TAGS START A LINE OF THEIR OWN, AND WRAP AS THE DESCRIPTION DOES. The owner, 2026-12-27.
	Box.TagsLine = TEXT("Tags: Demonic, Heavy, Melee, Strike, Area, Crowd control, Damage over time, Burn");
	const TArray<FString> Tagged = UCataclysmSkillBar::PopupLinesFor(Box);
	TestEqual(TEXT("the tags take two more lines"), Tagged.Num(), Lines.Num() + 2);
	if (Tagged.Num() == Lines.Num() + 2)
	{
		TestTrue(TEXT("the first begins with \"Tags: \""), Tagged[Lines.Num()].StartsWith(TEXT("Tags: Demonic, ")));
		TestTrue(TEXT("and neither is wider than the width"),
				 Tagged[Lines.Num()].Len() <= UCataclysmSkillBar::PopupWrapChars
					 && Tagged.Last().Len() <= UCataclysmSkillBar::PopupWrapChars);
		// AND THE AILMENTS IT LAYS STAND ABOVE THE DESCRIPTION, WITH THE TAGS STILL LAST.
		Box.AilmentText = TEXT("Burn: 145% chance, 1.45x strength");
		const TArray<FString> Laying = UCataclysmSkillBar::PopupLinesFor(Box);
		const int32 At = Laying.Find(Box.AilmentText);
		TestEqual(TEXT("the ailments take one line more"), Laying.Num(), Tagged.Num() + 1);
		TestTrue(TEXT("and the description starts under them"),
				 Laying.IsValidIndex(At + 1) && At > 0 && Box.Description.StartsWith(Laying[At + 1]));
		TestEqual(TEXT("the tags are still last"), Laying.Last(), Tagged.Last());
		Box.AilmentText.Reset();
	}

	FCataclysmSkillBarSlot Long;
	Long.Name = TEXT("Long");
	Long.Description = FString::ChrN(UCataclysmSkillBar::PopupWrapChars + 12, TEXT('a')) + TEXT(" b");
	const TArray<FString> LongLines = UCataclysmSkillBar::PopupLinesFor(Long);
	TestEqual(TEXT("a word longer than the width is a line of its own, unbroken"), LongLines.Num(), 3);

	FCataclysmSkillBarSlot Unwritten;
	Unwritten.Name = TEXT("Special");
	TestEqual(TEXT("a box with no description shows its name alone"),
			  UCataclysmSkillBar::PopupLinesFor(Unwritten).Num(), 1);
	TestEqual(TEXT("and a box with no name shows nothing"),
			  UCataclysmSkillBar::PopupLinesFor(FCataclysmSkillBarSlot()).Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// Where the bar's text goes, measured. 2026-12-16.
//
// THE FAULT THESE RULE OUT IS TEXT DRAWN OVER TEXT, which the owner's screenshot at 1920x1080 showed four ways: names
// run together under the boxes, the skill level on the key's line ("1RMB"), "Ultimate needs 50 Fervour" over the keys,
// and a potion's key and drinks touching. Every piece is placed by `UCataclysmSkillBar` and measured here in the
// heads-up display's own font; none of these could fail while the text was counted in characters.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarBoxTextFitsTest,
	"Cataclysm.SkillBar.EveryPieceOfTextOnABoxFitsInsideItAndNoTwoOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarBoxTextFitsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	const float Size = UCataclysmSkillBar::BoxSizePx;
	for (const TCHAR* Key : {TEXT("Space"), TEXT("RMB"), TEXT("Q"), TEXT("1")})
	{
		// THE FULLEST BOX THERE IS: a wait of 99.9 seconds, level 20, nine charges held of nine and nine wisps of nine.
		const FVector2D Origin = UCataclysmSkillBar::BoxOriginFor(0, Count, 1920.0f, 1080.0f);
		const FCataclysmSkillBoxText Text =
			UCataclysmSkillBar::BoxTextFor(FullestBox(Key, TEXT("Devastating Cleave")), Origin, Measure);
		const FCataclysmPlacedText* Pieces[] = {&Text.Key, &Text.Wait, &Text.Level, &Text.Uses};
		const TCHAR* Names[] = {TEXT("key"), TEXT("seconds left"), TEXT("level"), TEXT("uses held")};
		for (int32 One = 0; One < UE_ARRAY_COUNT(Pieces); ++One)
		{
			AddInfo(FString::Printf(TEXT("BOX TEXT (%s): %s %s"), Key, Names[One], *Describe(*Pieces[One])));
			TestTrue(FString::Printf(TEXT("with the key %s, the %s is drawn"), Key, Names[One]), Pieces[One]->IsShown());
			TestTrue(FString::Printf(TEXT("with the key %s, the %s lies inside the box"), Key, Names[One]),
					 Inside(*Pieces[One], Origin, Size));
			TestTrue(FString::Printf(TEXT("with the key %s, the %s stays above the level bar"), Key, Names[One]),
					 Pieces[One]->Box().Max.Y <= Origin.Y + Size - UCataclysmSkillBar::LevelBarPx + 0.01);
			for (int32 Other = One + 1; Other < UE_ARRAY_COUNT(Pieces); ++Other)
			{
				TestFalse(FString::Printf(TEXT("with the key %s, the %s and the %s do not overlap"), Key, Names[One],
										  Names[Other]),
						  Overlap(*Pieces[One], *Pieces[Other]));
			}
		}
		TestEqual(TEXT("the charges and the wisps share the bottom right corner"), Text.Uses.Text, FString(TEXT("x9 9/9")));

		// THE SECONDS LEFT FILL THE MIDDLE OF THE BOX in one direction at least (the coordinating session, 2026-12-16):
		// as large as fits, not a fixed size. Worked out from the constants here, as a second opinion on the placing.
		// Within 6%, because a size that measures too large is stepped down by 5% at a time.
		const double Inner = UCataclysmSkillBar::BoxSizePx - UCataclysmSkillBar::TextInsetPx * 2.0;
		const double MiddleTall = (Inner - UCataclysmSkillBar::LevelBarPx) * (1.0 - UCataclysmSkillBar::EdgeLineShare * 2.0);
		const double Fill = FMath::Max(Text.Wait.Size.X / Inner, Text.Wait.Size.Y / MiddleTall);
		AddInfo(FString::Printf(TEXT("WAIT SIZE (%s): \"%s\" at scale %.3f is %.1f x %.1f px in a middle %.1f wide and %.1f "
									 "tall; %s limits it"),
								Key, *Text.Wait.Text, Text.Wait.Scale, Text.Wait.Size.X, Text.Wait.Size.Y, Inner, MiddleTall,
								Text.Wait.Size.Y / MiddleTall >= Text.Wait.Size.X / Inner ? TEXT("the height")
																						   : TEXT("the width")));
		TestTrue(FString::Printf(TEXT("with the key %s, the seconds left fill %.0f%% of the middle in one direction"), Key,
								 Fill * 100.0),
				 Fill >= 0.94 && Fill <= 1.0 + 1.0e-3);
		for (const FCataclysmPlacedText& Line : Text.Name)
		{
			TestTrue(FString::Printf(TEXT("the name line \"%s\" is under the box"), *Line.Text),
					 Line.Box().Min.Y >= Origin.Y + Size);
		}
	}

	// AND THE NAMES OF TWO NEIGHBOURING BOXES DO NOT MEET, each at its longest.
	const FCataclysmSkillBoxText Left = UCataclysmSkillBar::BoxTextFor(
		FullestBox(TEXT("Q"), TEXT("Devastating Cleave")), UCataclysmSkillBar::BoxOriginFor(1, Count, 1920.0f, 1080.0f),
		Measure);
	const FCataclysmSkillBoxText Right = UCataclysmSkillBar::BoxTextFor(
		FullestBox(TEXT("1"), TEXT("Molten Edge of the Burning Sky")),
		UCataclysmSkillBar::BoxOriginFor(2, Count, 1920.0f, 1080.0f), Measure);
	TestTrue(TEXT("set-up: both names are drawn"), Left.Name.Num() > 0 && Right.Name.Num() > 0);
	for (const FCataclysmPlacedText& One : Left.Name)
	{
		for (const FCataclysmPlacedText& Two : Right.Name)
		{
			TestFalse(FString::Printf(TEXT("\"%s\" and \"%s\" under neighbouring boxes do not overlap"), *One.Text,
									  *Two.Text),
					  Overlap(One, Two));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarOnScreenTest,
	"Cataclysm.SkillBar.NothingOnTheBarIsDrawnOffTheScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarOnScreenTest::RunTest(const FString& Parameters)
{
	// AT THE NARROWEST WIDTH CHECKED AND THE THREE THE OWNER'S QUESTION NAMED. The heads-up display draws in screen
	// pixels and does not scale, so the bar is the same size at each; what differs is how much room is around it.
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	const FVector2D Screens[] = {FVector2D(UCataclysmSkillBar::NarrowestCheckedViewportPx, 768.0f),
								 FVector2D(1280.0f, 720.0f), FVector2D(1920.0f, 1080.0f), FVector2D(2560.0f, 1440.0f)};
	for (const FVector2D& Screen : Screens)
	{
		const float Width = static_cast<float>(Screen.X);
		const float Height = static_cast<float>(Screen.Y);
		const FVector2D First = UCataclysmSkillBar::BoxOriginFor(0, Count, Width, Height);
		const FCataclysmSkillBoxText Text = UCataclysmSkillBar::BoxTextFor(
			FullestBox(TEXT("RMB"), TEXT("Devastating Cleave")), First, Measure);
		TestEqual(FString::Printf(TEXT("%.0fx%.0f: set-up, a name in two lines"), Width, Height), Text.Name.Num(), 2);
		if (Text.Name.Num() > 0)
		{
			const double Foot = Text.Name.Last().Box().Max.Y;
			AddInfo(FString::Printf(TEXT("ON SCREEN %.0fx%.0f: the name's second line ends at %.1f"), Width, Height, Foot));
			TestTrue(FString::Printf(TEXT("%.0fx%.0f: the name's last line ends at %.1f, on the screen"), Width, Height, Foot),
					 Foot <= Height);
		}

		const TArray<FCataclysmPlacedText> Stack = UCataclysmSkillBar::StackAbove(
			{MakeTuple(FString(TEXT("R: Ultimate needs 50 Fervour   Q: Traps 3")), UCataclysmSkillBar::EdgeScaleMost),
			 MakeTuple(UCataclysmSkillBar::LockedNotice(), 1.4f),
			 MakeTuple(FString(TEXT("Next skill +40% damage")), 1.1f)},
			Width * 0.5f, static_cast<float>(First.Y), Measure);
		TestTrue(FString::Printf(TEXT("%.0fx%.0f: the top of the lines above the bar is on the screen"), Width, Height),
				 Stack.Num() == 3 && Stack.Last().Box().Min.Y >= 0.0);

		const FCataclysmPlacedText Hint = UCataclysmSkillBar::ScreenHintFor(Count, Width, Height, Measure);
		TestTrue(FString::Printf(TEXT("%.0fx%.0f: \"%s\" ends on the screen"), Width, Height, *Hint.Text),
				 Hint.IsShown() && Hint.Box().Max.X <= Width && Hint.Box().Max.Y <= Height);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarStackTest,
	"Cataclysm.SkillBar.TheLinesAboveTheBarDoNotOverlapEachOtherOrTheBoxes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarStackTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const float BarTop = 900.0f;
	// THE BOXES' DARK EDGE IS DRAWN 2 PIXELS WIDER THAN THEM, `ACataclysmHUD::BarBackingInsetPx`.
	const float EdgeTop = BarTop - 2.0f;
	const TArray<FCataclysmPlacedText> Every = UCataclysmSkillBar::StackAbove(
		{MakeTuple(FString(TEXT("R: Ultimate needs 50 Fervour")), UCataclysmSkillBar::EdgeScaleMost),
		 MakeTuple(UCataclysmSkillBar::LockedNotice(), 1.4f), MakeTuple(FString(TEXT("Next skill +40% damage")), 1.1f)},
		960.0f, BarTop, Measure);
	if (!TestEqual(TEXT("one place for each line"), Every.Num(), 3))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("the lowest line ends at %.1f, above the boxes' edge at %.1f"), Every[0].Box().Max.Y,
							 EdgeTop),
			 Every[0].Box().Max.Y <= EdgeTop);
	for (int32 Line = 1; Line < Every.Num(); ++Line)
	{
		AddInfo(FString::Printf(TEXT("STACK: %s"), *Describe(Every[Line])));
		TestTrue(FString::Printf(TEXT("line %d ends above line %d begins"), Line, Line - 1),
				 Every[Line].Box().Max.Y <= Every[Line - 1].Box().Min.Y);
	}

	// AN EMPTY LINE TAKES NO ROOM: with nothing locked, the next-use line sits where the locked notice would.
	const TArray<FCataclysmPlacedText> NoneLocked = UCataclysmSkillBar::StackAbove(
		{MakeTuple(FString(TEXT("R: Ultimate needs 50 Fervour")), UCataclysmSkillBar::EdgeScaleMost),
		 MakeTuple(FString(), 1.4f), MakeTuple(FString(TEXT("Next skill +40% damage")), 1.1f)},
		960.0f, BarTop, Measure);
	TestFalse(TEXT("the empty line is placed nowhere"), NoneLocked[1].IsShown());
	TestEqual(TEXT("and the line above it moves down to the line below"),
			  NoneLocked[2].Box().Max.Y, NoneLocked[0].Box().Min.Y - UCataclysmSkillBar::StackGapPx, 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarNoticesLineTest,
	"Cataclysm.SkillBar.WhatTheBoxesNeedIsOneLineThatNamesEachBoxsKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarNoticesLineTest::RunTest(const FString& Parameters)
{
	// ONE LINE, EACH PART AFTER ITS BOX'S KEY. Until 2026-12-16 each box's words were centred over that box, about
	// 265 pixels wide over a 56 pixel box, and spread over its neighbours; in one line, the key says which box.
	FCataclysmSkillBarSlot Gadget;
	Gadget.Key = TEXT("Q");
	Gadget.bIsASkillGadget = true;
	Gadget.bSkillGadgetCastsNothing = true;
	FCataclysmSkillBarSlot Quiet;
	Quiet.Key = TEXT("E");
	FCataclysmSkillBarSlot Another = Gadget;
	Another.Key = TEXT("R");
	TestEqual(TEXT("each box's words after its key, the quiet box left out"),
			  UCataclysmSkillBar::BoxNoticesLine({Gadget, Quiet, Another}),
			  FString(TEXT("Q: Gadget casts nothing   R: Gadget casts nothing")));
	TestEqual(TEXT("and nothing when no box needs anything"), UCataclysmSkillBar::BoxNoticesLine({Quiet}), FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarHintBesideTest,
	"Cataclysm.SkillBar.KSkillsSitsBesideTheBarClearOfThePotions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarHintBesideTest::RunTest(const FString& Parameters)
{
	// TO THE RIGHT OF THE BAR, at the two narrowest widths, where the room between the bar and the potion boxes is
	// least. Not to the left: at 1024 pixels the bar starts 16 pixels from the health and mana bars.
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	for (const FVector2D& Screen : {FVector2D(UCataclysmSkillBar::NarrowestCheckedViewportPx, 768.0f),
									FVector2D(1280.0f, 720.0f)})
	{
		const float Width = static_cast<float>(Screen.X);
		const float Height = static_cast<float>(Screen.Y);
		const FVector2D Last = UCataclysmSkillBar::BoxOriginFor(Count - 1, Count, Width, Height);
		const FVector2D Potion = UCataclysmPotions::BoxOriginFor(0, Width, Height);
		const FCataclysmPlacedText Hint = UCataclysmSkillBar::ScreenHintFor(Count, Width, Height, Measure);
		AddInfo(FString::Printf(TEXT("HINT %.0fx%.0f: %s; the last box ends at %.1f and the potions start at %.1f"),
								Width, Height, *Describe(Hint), Last.X + UCataclysmSkillBar::BoxSizePx, Potion.X));
		// BOTH DARK EDGES ARE 2 PIXELS WIDER THAN THEIR BOXES, `ACataclysmHUD::BarBackingInsetPx`.
		TestTrue(FString::Printf(TEXT("%.0f wide: \"%s\" starts right of the last box's edge"), Width, *Hint.Text),
				 Hint.Box().Min.X >= Last.X + UCataclysmSkillBar::BoxSizePx + 2.0f);
		TestTrue(FString::Printf(TEXT("%.0f wide: and ends left of the first potion box's edge"), Width),
				 Hint.Box().Max.X <= Potion.X - 2.0f);
		TestTrue(FString::Printf(TEXT("%.0f wide: and sits within the boxes' height"), Width),
				 Hint.Box().Min.Y >= Last.Y && Hint.Box().Max.Y <= Last.Y + UCataclysmSkillBar::BoxSizePx);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPotionBoxTextTest,
	"Cataclysm.Potions.TheKeyAndTheDrinksFitTheBoxAndDoNotOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmPotionBoxTextTest::RunTest(const FString& Parameters)
{
	// THE KEY SMALL IN THE TOP LEFT CORNER, THE DRINKS LARGER BELOW. Until 2026-12-16 both were the same size, one
	// above the other at fixed offsets in a 44 pixel box, touching, and read as a fraction.
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const float Size = UCataclysmPotions::BoxSizePx;
	for (int32 Slot = 0; Slot < UCataclysmPotions::SlotCount; ++Slot)
	{
		const FVector2D Origin = UCataclysmPotions::BoxOriginFor(Slot, 1920.0f, 1080.0f);
		const FCataclysmPotionBoxText Text = UCataclysmSkillBar::PotionTextFor(
			FString::FromInt(Slot + 2), TEXT("9"), Origin, Size, Measure);
		AddInfo(FString::Printf(TEXT("POTION %d: key %s; drinks %s"), Slot, *Describe(Text.Key), *Describe(Text.Drinks)));
		TestTrue(FString::Printf(TEXT("slot %d: the key is inside the box"), Slot), Inside(Text.Key, Origin, Size));
		TestTrue(FString::Printf(TEXT("slot %d: the drinks are inside the box"), Slot), Inside(Text.Drinks, Origin, Size));
		TestFalse(FString::Printf(TEXT("slot %d: the key and the drinks do not overlap"), Slot),
				  Overlap(Text.Key, Text.Drinks));
		TestTrue(FString::Printf(TEXT("slot %d: the drinks are drawn larger than the key"), Slot),
				 Text.Drinks.Scale > Text.Key.Scale);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarScaleTest,
	"Cataclysm.SkillBar.AtScaleTwoTheBoxesAreTwiceTheSizeAndAClickStillFindsEachKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarScaleTest::RunTest(const FString& Parameters)
{
	// THE BAR CAN BE DRAWN LARGER, AND A CLICK STILL LANDS ON THE BOX THE PLAYER SEES (the coordinating session,
	// 2026-12-16): every size on the bar is multiplied by one scale, which the drawing and the click both ask of
	// `UCataclysmSkillBar::ScaleFor`. It is the heads-up display's scale since that scaling's second slice (2026-12-17),
	// and this is the check that the bar's geometry follows whatever it answers.
	constexpr float Width = 1920.0f;
	constexpr float Height = 1080.0f;
	const float SettingWas = UCataclysmHudScale::PlayerScale();
	ON_SCOPE_EXIT { UCataclysmHudScale::SetPlayerScale(SettingWas); };
	UCataclysmHudScale::SetPlayerScale(1.0f);
	TestEqual(TEXT("at 1080 and an Interface size of 100% the bar is drawn at its designed size"),
			  UCataclysmSkillBar::ScaleFor(Width, Height), 1.0f);

	TArray<FCataclysmSkillBarSlot> Slots;
	for (const ECataclysmAbilitySlot Slot : UCataclysmSkillBar::SlotsShown())
	{
		FCataclysmSkillBarSlot Box;
		Box.Slot = Slot;
		Slots.Add(Box);
	}
	const int32 Count = Slots.Num();
	TestEqual(TEXT("at scale 2 the bar is twice as wide"), UCataclysmSkillBar::BarWidthFor(Count, 2.0f),
			  UCataclysmSkillBar::BarWidthFor(Count) * 2.0f, 0.01f);

	const float Big = UCataclysmSkillBar::BoxSizePx * 2.0f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D One = UCataclysmSkillBar::BoxOriginFor(Index, Count, Width, Height);
		const FVector2D Two = UCataclysmSkillBar::BoxOriginFor(Index, Count, Width, Height, 2.0f);
		TestEqual(FString::Printf(TEXT("box %d: twice as far from the bottom of the screen"), Index), Height - Two.Y,
				  (Height - One.Y) * 2.0, 0.01);
		TestEqual(FString::Printf(TEXT("box %d: twice as far from the bar's centre"), Index), Two.X + Big * 0.5 - Width * 0.5,
				  (One.X + UCataclysmSkillBar::BoxSizePx * 0.5 - Width * 0.5) * 2.0, 0.01);

		const FVector2D Centre = Two + FVector2D(Big * 0.5f, Big * 0.5f);
		TestEqual(FString::Printf(TEXT("box %d: a click at its centre at scale 2 finds its key"), Index),
				  static_cast<int32>(UCataclysmSkillBar::KeyUnder(Slots, Centre, Width, Height, 2.0f)),
				  static_cast<int32>(Slots[Index].Slot));
		// AND A CLICK JUST INSIDE ITS FAR CORNER, 111 pixels from its corner, past where a box of the designed 56 pixels
		// and its 8 pixel gap would end: the box really is twice the size, not only moved.
		const FVector2D Corner = Two + FVector2D(Big - 1.0f, Big - 1.0f);
		TestTrue(TEXT("set-up: the far corner lies past a designed box and its gap"),
				 Big - 1.0f > UCataclysmSkillBar::BoxSizePx + UCataclysmSkillBar::BoxGapPx);
		TestEqual(FString::Printf(TEXT("box %d: a click just inside its far corner at scale 2 finds its key"), Index),
				  static_cast<int32>(UCataclysmSkillBar::KeyUnder(Slots, Corner, Width, Height, 2.0f)),
				  static_cast<int32>(Slots[Index].Slot));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarStackWhileMapTest,
	"Cataclysm.SkillBar.WhileTheFloorMapIsDrawnNothingIsStackedAboveTheBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarStackWhileMapTest::RunTest(const FString& Parameters)
{
	// THE COORDINATING SESSION'S RULING OF 2026-12-16: while Tab's floor map is drawn, what the boxes need, the locked
	// notice and the next-use line are left out, and they return when the map closes. The heads-up display passes
	// `ACataclysmHUD::IsTheFloorMapDrawn`, the same question `DrawFloorMap` asks; a Python check holds that.
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const TArray<TPair<FString, float>> Lines = {
		MakeTuple(FString(TEXT("R: Ultimate needs 50 Fervour")), UCataclysmSkillBar::EdgeScaleMost),
		MakeTuple(UCataclysmSkillBar::LockedNotice(), 1.4f), MakeTuple(FString(TEXT("Next skill +40% damage")), 1.1f)};
	const float BarTop = 980.0f;

	const TArray<FCataclysmPlacedText> Closed =
		UCataclysmSkillBar::StackAboveUnlessTheMapIsDrawn(false, Lines, 960.0f, BarTop, Measure);
	const TArray<FCataclysmPlacedText> Open =
		UCataclysmSkillBar::StackAboveUnlessTheMapIsDrawn(true, Lines, 960.0f, BarTop, Measure);
	const TArray<FCataclysmPlacedText> ClosedAgain =
		UCataclysmSkillBar::StackAboveUnlessTheMapIsDrawn(false, Lines, 960.0f, BarTop, Measure);
	const TArray<FCataclysmPlacedText> Plain = UCataclysmSkillBar::StackAbove(Lines, 960.0f, BarTop, Measure);

	TestEqual(TEXT("CONTROL: with the map closed, three lines are stacked above the bar"), Closed.Num(), 3);
	TestEqual(TEXT("**with the map drawn, nothing is stacked above the bar**"), Open.Num(), 0);
	TestEqual(TEXT("**the lines return when the map closes**"), ClosedAgain.Num(), 3);
	const int32 Shared = FMath::Min(ClosedAgain.Num(), Plain.Num());
	for (int32 Line = 0; Line < Shared; ++Line)
	{
		TestEqual(FString::Printf(TEXT("line %d says what StackAbove places"), Line), ClosedAgain[Line].Text,
				  Plain[Line].Text);
		TestTrue(FString::Printf(TEXT("line %d is where StackAbove places it"), Line),
				 ClosedAgain[Line].TopLeft.Equals(Plain[Line].TopLeft, 1.0e-3)
					 && ClosedAgain[Line].Size.Equals(Plain[Line].Size, 1.0e-3));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarClearOfTheMapTest,
	"Cataclysm.SkillBar.TheBoxesAndNamesStayClearOfTheFloorMapAndItsEdgeMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarClearOfTheMapTest::RunTest(const FString& Parameters)
{
	// THE MAP'S SQUARE, AND HOW FAR OUTSIDE IT A MARK HELD ON ITS EDGE DRAWS ITS CHEVRON: `DrawFloorMap`'s EdgeChevron
	// puts the chevron's tip `MarkSize / 2 + EdgeChevronPxAt1080 + 2` beyond the mark, all times the display's scale,
	// for the stairs, what holds them, the coffin and Legendary drops: `UCataclysmFloorMap::EdgeMarkReachPx`. A Python check holds
	// that expression.
	//
	// AT EVERY SCREEN HEIGHT CHECKED AND AT INTERFACE SIZES OF 100%, 130% AND 150%, the heads-up display scaling's second
	// slice (2026-12-17): the bar, its names and the marks are all drawn at `UCataclysmHudScale::For`. Without the cut
	// `UCataclysmFloorMap::LayoutFor` makes, a chevron reached into the boxes at 130% and 150% at every height. The
	// lines stacked above the bar are not counted: none is drawn while the map is (`StackAboveUnlessTheMapIsDrawn`).
	using namespace CataclysmSkillBarTextTest;
	using Map = UCataclysmFloorMap;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	const float SettingWas = UCataclysmHudScale::PlayerScale();
	ON_SCOPE_EXIT { UCataclysmHudScale::SetPlayerScale(SettingWas); };

	const int32 Count = UCataclysmSkillBar::SlotsShown().Num();
	const FVector2D Screens[] = {FVector2D(1280.0f, 720.0f), FVector2D(1024.0f, 768.0f), FVector2D(1920.0f, 1080.0f),
								 FVector2D(2560.0f, 1440.0f)};
	for (const float Setting : {1.0f, 1.3f, 1.5f})
	{
		UCataclysmHudScale::SetPlayerScale(Setting);
		for (const FVector2D& Screen : Screens)
		{
			const float Width = static_cast<float>(Screen.X);
			const float Height = static_cast<float>(Screen.Y);
			const float Scale = UCataclysmSkillBar::ScaleFor(Width, Height);
			const FCataclysmFloorMapLayout Layout = Map::LayoutFor(Screen);
			TestEqual(FString::Printf(TEXT("%.0fx%.0f at %.0f%%: the map is drawn at the bar's scale"), Width, Height,
									  Setting * 100.0f),
					  Layout.Scale, Scale, 0.0001f);
			const float Reach = Map::EdgeMarkReachPx() * Scale;
			const FBox2D Square = Layout.Area();
			const FBox2D MapAndMarks(Square.Min - FVector2D(Reach, Reach), Square.Max + FVector2D(Reach, Reach));
			const float BarEdgeTop = static_cast<float>(UCataclysmSkillBar::BoxOriginFor(0, Count, Width, Height, Scale).Y)
				- Map::SkillBarEdgePx * Scale;
			AddInfo(FString::Printf(TEXT("MAP %.0fx%.0f at %.0f%%: scale %.3f, square %.1f px (share %.1f), marks end "
										 "%.1f px down, the bar's edge starts %.1f, clear by %.1f"),
									Width, Height, Setting * 100.0f, Scale, Square.GetSize().Y,
									FMath::Min(Width, Height) * Map::AreaShareOfShorterSide, MapAndMarks.Max.Y, BarEdgeTop,
									BarEdgeTop - MapAndMarks.Max.Y));

			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FVector2D Origin = UCataclysmSkillBar::BoxOriginFor(Index, Count, Width, Height, Scale);
				// THE BOXES' DARK EDGE IS DRAWN `ACataclysmHUD::BarBackingInsetPx` WIDER THAN THEM, at the scale.
				const FVector2D Edge(Map::SkillBarEdgePx * Scale, Map::SkillBarEdgePx * Scale);
				const FBox2D Box(Origin - Edge,
								 Origin + FVector2D(UCataclysmSkillBar::BoxSizePx * Scale) + Edge);
				TestFalse(FString::Printf(TEXT("%.0fx%.0f at %.0f%%: box %d (top %.1f) is clear of the map and its edge marks"),
										  Width, Height, Setting * 100.0f, Index, Box.Min.Y),
						  Box.Intersect(MapAndMarks));

				const FCataclysmSkillBoxText Text = UCataclysmSkillBar::BoxTextFor(
					FullestBox(TEXT("RMB"), TEXT("Devastating Cleave")), Origin, Measure, Scale);
				for (const FCataclysmPlacedText& Line : Text.Name)
				{
					TestFalse(FString::Printf(TEXT("%.0fx%.0f at %.0f%%: box %d's name line \"%s\" is clear of the map"),
											  Width, Height, Setting * 100.0f, Index, *Line.Text),
							  Line.Box().Intersect(MapAndMarks));
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarPictureStatesTest,
	"Cataclysm.SkillBar.ASkillsPictureShowsWhetherItIsLockedOrCannotBePaidFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarPictureStatesTest::RunTest(const FString& Parameters)
{
	using Bar = UCataclysmSkillBar;
	FCataclysmSkillBarSlot Ready;
	Ready.bFilled = true;
	Ready.PicturePath = TEXT("/Game/Any.Any");
	FCataclysmSkillBarSlot Broke = Ready;
	Broke.bAffordable = false;
	FCataclysmSkillBarSlot Locked = Ready;
	Locked.bLocked = true;
	FCataclysmSkillBarSlot Both = Broke;
	Both.bLocked = true;

	TestTrue(TEXT("a ready skill's picture is drawn as it is"), Bar::PictureTintFor(Ready).Equals(FLinearColor::White));

	// AS BRIGHT AS SEEN: the canvas multiplies this one in linear light, so what is seen is the hexadecimal colour itself.
	const FColor Seen = Bar::PictureTintFor(Broke).ToFColor(/*bSRGB=*/true);
	const float Brightness = (0.2126f * Seen.R + 0.7152f * Seen.G + 0.0722f * Seen.B) / 255.0f;
	TestTrue(FString::Printf(TEXT("one that cannot be paid for is half as bright (%.2f)"), Brightness),
			 Brightness > 0.45f && Brightness < 0.55f);
	TestTrue(TEXT("and blue"), Seen.B > Seen.G && Seen.G > Seen.R);

	TestTrue(TEXT("a locked one is at a third"), Bar::PictureTintFor(Locked).Equals(FLinearColor(1.f / 3, 1.f / 3, 1.f / 3)));
	TestTrue(TEXT("whether it could be paid for or not"), Bar::PictureTintFor(Both).Equals(Bar::PictureTintFor(Locked)));
	TestTrue(TEXT("with a lock on it"), Bar::LockIsDrawn(Locked) && Bar::LockIsDrawn(Both));
	TestFalse(TEXT("which no other has"), Bar::LockIsDrawn(Ready) || Bar::LockIsDrawn(Broke));

	// A SKILL WITHOUT A PICTURE LOOKS AS IT DID: no lock, and its name under its box.
	FCataclysmSkillBarSlot Plain = Locked;
	Plain.PicturePath.Reset();
	TestFalse(TEXT("a skill without a picture has no lock"), Bar::LockIsDrawn(Plain));
	TestTrue(TEXT("and its name under its box"), Bar::NameIsWritten(Plain));
	TestFalse(TEXT("one with a picture has its name in the pop-up"), Bar::NameIsWritten(Ready));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillBarLockPlaceTest,
	"Cataclysm.SkillBar.TheLockOnAPictureCoversNoTextAtAnyInterfaceSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmSkillBarLockPlaceTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmSkillBarTextTest;
	if (!TestNotNull(TEXT("set-up: the engine's large font, which the heads-up display draws with"), Font()))
	{
		return false;
	}
	FCataclysmSkillBarSlot Box = FullestBox(TEXT("Space"), TEXT("Devastating Cleave"));
	Box.PicturePath = TEXT("/Game/Any.Any");
	const FVector2D Origin(100.0, 200.0);
	TestTrue(TEXT("control: the level is written while the skill is not locked"),
			 UCataclysmSkillBar::BoxTextFor(Box, Origin, Measure).Level.IsShown());
	Box.bLocked = true;
	for (const float Scale : {0.75f, 1.0f, 1.25f, 1.5f, 2.0f})
	{
		const FCataclysmSkillBoxText Text = UCataclysmSkillBar::BoxTextFor(Box, Origin, Measure, Scale);
		TestFalse(FString::Printf(TEXT("at %.2f the lock stands in the level's place"), Scale), Text.Level.IsShown());
		const FCataclysmSkillBoxLock Lock = UCataclysmSkillBar::LockFor(Origin, Scale);
		const FBox2D Whole(Origin, Origin + FVector2D(1.0, 1.0) * UCataclysmSkillBar::BoxSizePx * Scale);
		FBox2D Iron(ForceInit);
		for (const FBox2D& Part : Lock.Iron)
		{
			Iron += Part;
		}
		TestTrue(FString::Printf(TEXT("at %.2f the hole is in the lock"), Scale), Iron.IsInside(Lock.Hole));
		// WITH THE DARK EDGE the display draws round it.
		Iron = Iron.ExpandBy(Scale);
		TestTrue(FString::Printf(TEXT("at %.2f the lock is on the box, above the level bar"), Scale),
				 Whole.IsInside(Iron) && Iron.Max.Y <= Whole.Max.Y - UCataclysmSkillBar::LevelBarPx * Scale);
		for (const FCataclysmPlacedText* Piece : {&Text.Key, &Text.Wait, &Text.Uses})
		{
			TestTrue(TEXT("set-up: the text is written"), Piece->IsShown());
			TestFalse(FString::Printf(TEXT("at %.2f the lock covers no part of \"%s\""), Scale, *Piece->Text),
					  Iron.Intersect(Piece->Box()));
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
