// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Rending Strike's line: WAR-SW-H-1, accepted 2026-12-11 as "Your Rending Strike is a 6 meter thrust through every
 * enemy in its line". `strike_line_metres`, asked with the strike's own tags by `UCataclysmStrikeSkill::LineReachCm`,
 * adds a line that long along the aim, 2 metres wide, to the swing's cone (`SwingOnce`, `EnemiesInLine`).
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along +X. A strike used with
 * no player controller is aimed along its user's facing. The strike is Rending Strike's cell, verbatim from the Weapon
 * Skills sheet, with its tag cell, so a row scoped to `Item.Weapon.Sword, Element.War, Slot.Heavy` reaches it as the
 * workbook's row does. Its cone is 3 m and 30 degrees, so an enemy 4 m or more ahead is the line's alone.
 */
namespace CataclysmStrikeLineTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Rending Strike's cell and tags, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* RendingCell =
		TEXT("Radius=3; Angle=30; Ailment=Bleed; ArmourRemoved=15; ArmourRemovedDuration=8");
	constexpr const TCHAR* RendingTags = TEXT(
		"Item.Weapon.Sword, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, Stat.Defense.Armor, Slot.Heavy");

	/** The tag cell the workbook's row scopes "Your Rending Strike" by. */
	constexpr const TCHAR* RowTags = TEXT("Item.Weapon.Sword, Element.War, Slot.Heavy");

	/** Flaying Lash's tags: another War heavy, which the row's scope keeps out. */
	constexpr const TCHAR* OtherHeavyTags =
		TEXT("Item.Weapon.Whip, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, Slot.Heavy");

	/** Rending Strike's damage column. */
	constexpr float RendingDamagePercent = 296.0f;

	/** One stat line of a row: which stat, how much, and the tag cell that scopes it. Flat. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FLineBody
	{
		FLineBody(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FLineBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Lost() const
		{
			return Pool - AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. Flat, no base on any stat. */
		void Carry(const TArray<FLine>& Lines) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
				FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
				Stat.Base = 0.0f;
				Stat.Modifiers.Add(Row);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** Rending Strike, or a strike with `Tags` instead, granted on the heavy attack, dealing its sheet figure. */
		UCataclysmStrikeSkill* Strike(const TCHAR* Tags = RendingTags) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Granted =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = TEXT("Rending Strike");
				Granted->Params = UCataclysmSkillShapes::ParseParams(RendingCell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Granted->DamagePercentOverride = RendingDamagePercent;
			}
			return Granted;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Use the strike once. False when it did not run. A swing has struck by the time the use returns. */
	bool Swing(const FLineBody& User, UCataclysmStrikeSkill* Strike)
	{
		return Strike && User.AbilitySystem->TryActivateAbility(
			Strike->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** The row's line, at this length. */
	FLine Line(float Metres, const TCHAR* Tags = RowTags)
	{
		return {UCataclysmStrikeSkill::StrikeLineMetresStat, Metres, Tags};
	}

	/** Whether the Bleed ailment's tag is on `Who`. */
	bool Bleeds(const FLineBody& Who)
	{
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
		const FGameplayTag Bleeding = Bleed
			? FGameplayTag::RequestGameplayTag(FName(Bleed->TagName), /*ErrorIfNotFound=*/false)
			: FGameplayTag();
		return Bleeding.IsValid() && UCataclysmSkillEffects::HasTag(Who.Actor, Bleeding);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStrikeLineReachTest,
	"Cataclysm.StrikeLine.ItStrikesEveryEnemyWithinSixMetresAheadAndNothingPastOrBesideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStrikeLineReachTest::RunTest(const FString&)
{
	using namespace CataclysmStrikeLineTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// CONTROL: NO ROW. An enemy 5.5 m along the aim stands outside the strike's 3 m cone and is untouched.
	{
		FLineBody User(World, FVector(0.0f, 0.0f, 0.0f));
		FLineBody Far(World, FVector(5.5f * Metre, 0.0f, 0.0f));
		TestTrue(TEXT("set-up: the control's strike ran"), Swing(User, User.Strike()));
		TestEqual(TEXT("control: with no row, an enemy 5.5 m ahead loses nothing"), Far.Lost(), 0.0f, 0.001f);
	}

	// THE ROW: a 6 m line. Enemies 2 m (in the cone as well), 4 m and 5.5 m ahead are struck and bleed. One 6.5 m
	// ahead is past the line's end; one 4 m ahead and 1.5 m to the side is outside its 1 m half width.
	{
		const float Y = LaneApart;
		FLineBody User(World, FVector(0.0f, Y, 0.0f));
		FLineBody Near(World, FVector(2.0f * Metre, Y, 0.0f));
		FLineBody Middle(World, FVector(4.0f * Metre, Y, 0.0f));
		FLineBody End(World, FVector(5.5f * Metre, Y, 0.0f));
		FLineBody Past(World, FVector(6.5f * Metre, Y, 0.0f));
		FLineBody Beside(World, FVector(4.0f * Metre, Y + 1.5f * Metre, 0.0f));
		User.Carry({Line(6.0f)});
		if (!TestTrue(TEXT("set-up: the strike with a line ran"), Swing(User, User.Strike())))
		{
			return false;
		}
		TestTrue(TEXT("the enemy 2 m ahead, in the cone and the line, is struck"), Near.Lost() > 0.0f);
		TestTrue(TEXT("the enemy 4 m ahead, past the cone, is struck by the line"), Middle.Lost() > 0.0f);
		TestTrue(TEXT("the enemy 5.5 m ahead is struck by the line"), End.Lost() > 0.0f);
		TestEqual(TEXT("the enemy 6.5 m ahead, past the line's 6 m, loses nothing"), Past.Lost(), 0.0f, 0.001f);
		TestEqual(TEXT("the enemy 4 m ahead and 1.5 m to the side, outside the line's width, loses nothing"),
				  Beside.Lost(), 0.0f, 0.001f);
		TestTrue(TEXT("the line lays the strike's bleed on the enemy 4 m ahead"), Bleeds(Middle));
		TestTrue(TEXT("and on the enemy 5.5 m ahead"), Bleeds(End));
		TestFalse(TEXT("and none on the enemy past its end"), Bleeds(Past));

		// STRUCK ONCE. An enemy in the cone and the line loses what an enemy in the line alone loses: a second blow
		// would double it.
		TestEqual(TEXT("the enemy in both the cone and the line loses what one in the line alone loses"),
				  Near.Lost(), Middle.Lost(), 0.01f);
	}

	// ANOTHER WAR HEAVY. The row is scoped to Rending Strike's tags, so a strike with Flaying Lash's tags has no line.
	{
		const float Y = 2.0f * LaneApart;
		FLineBody User(World, FVector(0.0f, Y, 0.0f));
		FLineBody End(World, FVector(5.5f * Metre, Y, 0.0f));
		User.Carry({Line(6.0f)});
		TestTrue(TEXT("set-up: the other heavy ran"), Swing(User, User.Strike(OtherHeavyTags)));
		TestEqual(TEXT("control: another War heavy, carrying the same row, has no line"), End.Lost(), 0.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStrikeLineRowsAddTest,
	"Cataclysm.StrikeLine.TwoRowsLinesAddTheirMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The owner's rule of 2026-12-05: rows from several items add. Two rows of 3 m make a 6 m line. */
bool FCataclysmStrikeLineRowsAddTest::RunTest(const FString&)
{
	using namespace CataclysmStrikeLineTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// CONTROL: ONE ROW OF 3 M. An enemy 5.5 m ahead is past it.
	{
		FLineBody User(World, FVector(0.0f, 0.0f, 0.0f));
		FLineBody End(World, FVector(5.5f * Metre, 0.0f, 0.0f));
		User.Carry({Line(3.0f)});
		TestTrue(TEXT("set-up: the one-row strike ran"), Swing(User, User.Strike()));
		TestEqual(TEXT("control: one 3 m line does not reach 5.5 m"), End.Lost(), 0.0f, 0.001f);
	}

	// TWO ROWS OF 3 M.
	{
		const float Y = LaneApart;
		FLineBody User(World, FVector(0.0f, Y, 0.0f));
		FLineBody End(World, FVector(5.5f * Metre, Y, 0.0f));
		User.Carry({Line(3.0f), Line(3.0f)});
		UCataclysmStrikeSkill* Strike = User.Strike();
		if (!TestNotNull(TEXT("set-up: the strike is granted"), Strike))
		{
			return false;
		}
		TestEqual(TEXT("set-up: the two rows come to 600 cm"), Strike->LineReachCm(), 600.0f, 0.001f);
		TestTrue(TEXT("set-up: the two-row strike ran"), Swing(User, Strike));
		TestTrue(TEXT("two 3 m lines reach 5.5 m"), End.Lost() > 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStrikeLineAndArcTest,
	"Cataclysm.StrikeLine.ALineAndAWidenedArcBothStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The line is added to the cone, not put in its place: worn with a row widening the arc to 180 degrees (the generic
 * "Your heavy attack hits all enemies in a 180 degree arc in front of you", `strike_arc_at_least_degrees`), the strike
 * strikes an enemy 0.5 m ahead and 2 m to the side, 76 degrees off the aim, which only the arc reaches, and one 5.5 m
 * ahead, which only the line reaches.
 */
bool FCataclysmStrikeLineAndArcTest::RunTest(const FString&)
{
	using namespace CataclysmStrikeLineTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// CONTROL: THE LINE ALONE. The enemy 0.5 m ahead and 2 m to the side is outside the 30 degree cone and the line.
	{
		FLineBody User(World, FVector(0.0f, 0.0f, 0.0f));
		FLineBody Side(World, FVector(0.5f * Metre, 2.0f * Metre, 0.0f));
		User.Carry({Line(6.0f)});
		TestTrue(TEXT("set-up: the line-only strike ran"), Swing(User, User.Strike()));
		TestEqual(TEXT("control: with the line alone, an enemy 2 m to the side loses nothing"), Side.Lost(), 0.0f,
				  0.001f);
	}

	// BOTH ROWS.
	{
		const float Y = LaneApart;
		FLineBody User(World, FVector(0.0f, Y, 0.0f));
		FLineBody Side(World, FVector(0.5f * Metre, Y + 2.0f * Metre, 0.0f));
		FLineBody End(World, FVector(5.5f * Metre, Y, 0.0f));
		User.Carry({Line(6.0f), {UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 180.0f, TEXT("Slot.Heavy")}});
		TestTrue(TEXT("set-up: the strike with both ran"), Swing(User, User.Strike()));
		TestTrue(TEXT("the widened arc strikes the enemy 2 m to the side"), Side.Lost() > 0.0f);
		TestTrue(TEXT("and the line strikes the enemy 5.5 m ahead"), End.Lost() > 0.0f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
