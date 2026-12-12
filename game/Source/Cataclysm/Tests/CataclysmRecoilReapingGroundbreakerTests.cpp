// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The third batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-12:
 *
 * - WAR-2HXB-M-5, "Your Recoil Dash launches you forward through enemies instead of back, and its blast goes off where
 *   you land". `movement_forward_through_enemies`: `Cataclysm.RecoilForward.`.
 * - DTH-SPR-H-7, "Your Reaping Arc also drives the spear's butt behind you, striking every enemy within 2 meters at your
 *   back for 50% of the sweep's damage". `strike_rear_metres` and `strike_rear_damage_percent`:
 *   `Cataclysm.ReapingRear.`.
 * - DEM-HAM-P-3, "Groundbreaker's fissures run as 5 meter cracks in the direction of your blow instead of 2 meter
 *   patches". `terrain_crack_metres`, and the crack drawn along its length: `Cataclysm.GroundbreakerCrack.`.
 *
 * EVERY TEST HAS ITS OWN WORLD and a user at the origin facing along +X. A skill used with no player controller is aimed
 * along its user's facing, so an aimed point within R is R along +X. Each skill is its Weapon Skills cell, verbatim,
 * with its tag cell, so a row scoped as the workbook's row is reaches it as the worn row will.
 */
namespace CataclysmRecoilReapingGroundbreakerTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;

	/** Recoil Dash, the War 2H Crossbow's movement skill, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* RecoilCell = TEXT("Mode=Blink; Range=6; Radius=2.5; Knockback=2; Backward=1");
	constexpr const TCHAR* RecoilTags = TEXT("Item.Weapon.2HCrossbow, Element.War, Type.AOE.PointBlank, Keyword.CC, "
											 "Type.Melee, Slot.Movement");
	constexpr const TCHAR* RecoilRowTags = TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Movement");

	/** Reaping Arc, the Death Spear's heavy, verbatim. */
	constexpr const TCHAR* ReapingCell = TEXT("Radius=7; Angle=120; Ailment=Necrosis");
	constexpr const TCHAR* ReapingTags = TEXT("Item.Weapon.Spear, Element.Death, Type.Strike, Type.Melee, "
											  "Type.AOE.PointBlank, Keyword.DoT.Necrosis, Slot.Heavy");
	constexpr const TCHAR* ReapingRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Heavy");

	/** Groundbreaker, the Demonic Warhammer's support, verbatim. */
	constexpr const TCHAR* GroundbreakerCell = TEXT("Duration=10; Terrain=Fissure; TerrainSize=2; TerrainDuration=6");
	constexpr const TCHAR* GroundbreakerTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.Buff, Keyword.Stagger, "
													"Trigger.OnHit, Type.AOE.Persistent, Slot.Support");
	constexpr const TCHAR* GroundbreakerRowTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Support");

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where)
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
			Actor->SetActorLocationAndRotation(Where, FRotator::ZeroRotator);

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

		~FBody()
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

		/** One more flat stat line, as a worn row's, scoped by `Tags`. No base. Every line carried so far is kept. */
		void Carry(const TCHAR* Stat, float Value, const TCHAR* Tags)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			FCataclysmStatInputs& Line = Carried.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			TMap<FName, FCataclysmStatInputs> Inputs = Carried;
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** A skill of class `T` in `Slot`, given this cell, these tags and this name, or null. */
		template <typename T>
		T* Grant(const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name, ECataclysmAbilitySlot Slot) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Name;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		TMap<FName, FCataclysmStatInputs> Carried;
	};

	/** Every terrain in the world. */
	TArray<ACataclysmTerrain*> TerrainIn(UWorld* World)
	{
		TArray<ACataclysmTerrain*> Found;
		for (TActorIterator<ACataclysmTerrain> Each(World); Each; ++Each)
		{
			if (IsValid(*Each))
			{
				Found.Add(*Each);
			}
		}
		return Found;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRecoilForwardTest,
	"Cataclysm.RecoilForward.TheDashGoesToTheAimAndStrikesOnlyWhereItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, Recoil Dash takes its user 6 m ALONG the aim rather than away from it, and strikes the enemy within 2.5
 * m of where it lands. The enemy within 2.5 m of where it began is not struck ("its blast goes off where you land"), and
 * nor is the enemy it passed halfway, 3 m from both ends: the row gives no line hit.
 */
bool FCataclysmRecoilForwardTest::RunTest(const FString&)
{
	using namespace CataclysmRecoilReapingGroundbreakerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	FBody AtTheStart(World, FVector(-1.0f * Metre, 0.0f, 0.0f));
	FBody Passed(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody AtTheLanding(World, FVector(6.5f * Metre, 0.0f, 0.0f));
	User.Carry(UCataclysmMovementSkill::MovementForwardThroughEnemiesStat, 1.0f, RecoilRowTags);
	UCataclysmMovementSkill* Dash =
		User.Grant<UCataclysmMovementSkill>(RecoilCell, RecoilTags, TEXT("Recoil Dash"), ECataclysmAbilitySlot::Movement);
	if (!TestTrue(TEXT("set-up: Recoil Dash is used with the row"), User.Use(Dash)))
	{
		return false;
	}

	TestEqual(TEXT("THE DASH GOES 6 M ALONG THE AIM, NOT AWAY FROM IT"),
			  static_cast<float>(FVector::Dist2D(User.Actor->GetActorLocation(), FVector(6.0f * Metre, 0.0f, 0.0f))),
			  0.0f, 10.0f);
	TestTrue(TEXT("THE ENEMY WHERE IT LANDS IS STRUCK"), AtTheLanding.Lost() > 0.0f);
	TestEqual(TEXT("THE ENEMY WHERE IT BEGAN IS NOT: the blast goes off where you land"), AtTheStart.Lost(), 0.0f);
	TestEqual(TEXT("and the enemy passed halfway is not: the row gives no line hit"), Passed.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRecoilBackwardControlTest,
	"Cataclysm.RecoilForward.WithoutTheRowItGoesBackAndStrikesBothEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the row, Recoil Dash takes its user 6 m AWAY from the aim, and a blink strikes at both ends: the enemy
 * within 2.5 m of where it began and the one within 2.5 m of where it lands are both struck.
 */
bool FCataclysmRecoilBackwardControlTest::RunTest(const FString&)
{
	using namespace CataclysmRecoilReapingGroundbreakerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	FBody AtTheStart(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	FBody AtTheLanding(World, FVector(-6.5f * Metre, 0.0f, 0.0f));
	UCataclysmMovementSkill* Dash =
		User.Grant<UCataclysmMovementSkill>(RecoilCell, RecoilTags, TEXT("Recoil Dash"), ECataclysmAbilitySlot::Movement);
	if (!TestTrue(TEXT("set-up: Recoil Dash is used without the row"), User.Use(Dash)))
	{
		return false;
	}

	TestEqual(TEXT("control: without the row the dash goes 6 m away from the aim"),
			  static_cast<float>(FVector::Dist2D(User.Actor->GetActorLocation(), FVector(-6.0f * Metre, 0.0f, 0.0f))),
			  0.0f, 10.0f);
	TestTrue(TEXT("control: the enemy where it began is struck"), AtTheStart.Lost() > 0.0f);
	TestTrue(TEXT("control: and the enemy where it lands is struck"), AtTheLanding.Lost() > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReapingRearTest,
	"Cataclysm.ReapingRear.TheEnemyAtYourBackIsStruckForHalfTheSweep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both rows, Reaping Arc strikes the enemy 1.5 m behind its user for half of what the sweep strikes the enemy 3 m
 * in front for, and does not strike the enemy 3 m behind, beyond the 2 m. No critical strike, so the two blows differ by
 * the share alone.
 */
bool FCataclysmReapingRearTest::RunTest(const FString&)
{
	using namespace CataclysmRecoilReapingGroundbreakerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody InFront(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Behind(World, FVector(-1.5f * Metre, 0.0f, 0.0f));
	FBody FarBehind(World, FVector(-3.0f * Metre, 0.0f, 0.0f));
	User.Carry(UCataclysmStrikeSkill::StrikeRearMetresStat, 2.0f, ReapingRowTags);
	User.Carry(UCataclysmStrikeSkill::StrikeRearDamagePercentStat, 50.0f, ReapingRowTags);
	UCataclysmStrikeSkill* Arc =
		User.Grant<UCataclysmStrikeSkill>(ReapingCell, ReapingTags, TEXT("Reaping Arc"), ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: Reaping Arc is used with both rows"), User.Use(Arc)))
	{
		return false;
	}

	if (!TestTrue(TEXT("set-up: the sweep strikes the enemy in front"), InFront.Lost() > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("THE ENEMY 1.5 M BEHIND IS STRUCK FOR HALF OF THE SWEEP'S BLOW"),
			  Behind.Lost() / InFront.Lost(), 0.5f, 0.005f);
	TestEqual(TEXT("and the enemy 3 m behind, beyond the 2 m, is not struck"), FarBehind.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReapingRearControlTest,
	"Cataclysm.ReapingRear.WithoutTheRowsNothingBehindIsStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the rows, Reaping Arc's 120 degree sweep strikes the enemy in front and not the one 1.5 m behind. And
 * with the reach alone and no share, still nothing behind is struck: the game strikes the rear only with both.
 */
bool FCataclysmReapingRearControlTest::RunTest(const FString&)
{
	using namespace CataclysmRecoilReapingGroundbreakerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody InFront(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Behind(World, FVector(-1.5f * Metre, 0.0f, 0.0f));
	UCataclysmStrikeSkill* Arc =
		User.Grant<UCataclysmStrikeSkill>(ReapingCell, ReapingTags, TEXT("Reaping Arc"), ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: Reaping Arc is used without the rows"), User.Use(Arc)))
	{
		return false;
	}
	TestTrue(TEXT("control: the sweep strikes the enemy in front"), InFront.Lost() > 0.0f);
	TestEqual(TEXT("control: without the rows the enemy behind is not struck"), Behind.Lost(), 0.0f);

	// A SECOND USER 30 M ALONG Y, its own lane: its sweep reaches 7 m, so nothing of the first lane's is in reach.
	const FVector Lane(0.0f, 30.0f * Metre, 0.0f);
	FBody ReachAlone(World, Lane);
	FBody InFrontOfIt(World, Lane + FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody BehindIt(World, Lane + FVector(-1.5f * Metre, 0.0f, 0.0f));
	ReachAlone.Carry(UCataclysmStrikeSkill::StrikeRearMetresStat, 2.0f, ReapingRowTags);
	UCataclysmStrikeSkill* ItsArc = ReachAlone.Grant<UCataclysmStrikeSkill>(
		ReapingCell, ReapingTags, TEXT("Reaping Arc"), ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: Reaping Arc is used with the reach alone"), ReachAlone.Use(ItsArc)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: that sweep strikes the enemy in front of it"), InFrontOfIt.Lost() > 0.0f);
	TestEqual(TEXT("with the reach and no share, the enemy behind is still not struck"), BehindIt.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundbreakerCrackTest,
	"Cataclysm.GroundbreakerCrack.TheFissureRunsFiveMetresAlongTheBlowAndIsDrawnAlongIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, a blow Groundbreaker notes on an enemy 3 m along +X leaves one fissure: its near end under that enemy,
 * its line running 3 m on along +X, away from the holder, with a 1 m half-width, so it is 5 m end to end and 2 m wide.
 * An enemy 3.5 m beyond the struck one stands in it. Its strip is shown, 5 m long and 2 m wide, along the crack.
 */
bool FCataclysmGroundbreakerCrackTest::RunTest(const FString&)
{
	using namespace CataclysmRecoilReapingGroundbreakerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	const FVector StruckAt(3.0f * Metre, 0.0f, 0.0f);
	FBody Struck(World, StruckAt);
	FBody Ahead(World, FVector(6.5f * Metre, 0.0f, 0.0f));
	User.Carry(UCataclysmSelfBuffSkill::TerrainCrackMetresStat, 5.0f, GroundbreakerRowTags);
	UCataclysmSelfBuffSkill* Groundbreaker = User.Grant<UCataclysmSelfBuffSkill>(
		GroundbreakerCell, GroundbreakerTags, TEXT("Groundbreaker"), ECataclysmAbilitySlot::Support);
	if (!TestTrue(TEXT("set-up: Groundbreaker is used with the row"), User.Use(Groundbreaker)))
	{
		return false;
	}
	Groundbreaker->NoteBlowLanded(Struck.Actor, StruckAt);

	const TArray<ACataclysmTerrain*> Left = TerrainIn(World);
	if (!TestEqual(TEXT("one fissure is left for the blow"), Left.Num(), 1))
	{
		return false;
	}
	const ACataclysmTerrain* Crack = Left[0];
	TestTrue(TEXT("it is a fissure"), Crack->Kind == ECataclysmTerrainKind::Fissure);
	TestEqual(TEXT("its near end is under the struck enemy"),
			  static_cast<float>(FVector::Dist2D(Crack->GetActorLocation(), StruckAt)), 0.0f, 1.0f);
	TestEqual(TEXT("IT IS 1 M WIDE EITHER SIDE OF ITS LINE, half the patch's 2 m"), Crack->RadiusCm, 100.0f, 0.5f);
	TestEqual(TEXT("ITS LINE RUNS 3 M ON ALONG +X, AWAY FROM THE HOLDER: 5 M END TO END"),
			  static_cast<float>(FVector::Dist2D(Crack->FarEnd, FVector(6.0f * Metre, 0.0f, 0.0f))), 0.0f, 1.0f);
	TestTrue(TEXT("THE ENEMY 3.5 M BEYOND THE STRUCK ONE STANDS IN IT"),
			 ACataclysmTerrain::IsStandingIn(Ahead.Actor, ECataclysmTerrainKind::Fissure));

	const UStaticMeshComponent* Drawn = Crack->CrackDrawing();
	if (TestNotNull(TEXT("A CRACK HAS A DRAWING"), Drawn))
	{
		TestTrue(TEXT("shown, with a mesh on it"), Drawn->IsVisible() && Drawn->GetStaticMesh() != nullptr);
		const FVector Scale = Drawn->GetComponentScale();
		TestEqual(TEXT("5 m long"), static_cast<float>(Scale.X), 5.0f, 0.01f);
		TestEqual(TEXT("2 m wide"), static_cast<float>(Scale.Y), 2.0f, 0.01f);
		TestEqual(TEXT("centred on the crack, 4.5 m along +X from the holder"),
				  static_cast<float>(FVector::Dist2D(Drawn->GetComponentLocation(), FVector(4.5f * Metre, 0.0f, 0.0f))),
				  0.0f, 1.0f);
		TestEqual(TEXT("and turned along it"), static_cast<float>(Drawn->GetComponentRotation().Yaw), 0.0f, 0.5f);
	}
	const UStaticMeshComponent* Round = Crack->DiscDrawing();
	TestTrue(TEXT("and a crack shows no round disc"), !Round || !Round->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundbreakerPatchControlTest,
	"Cataclysm.GroundbreakerCrack.WithoutTheRowTheFissureIsARoundPatchDrawnAsADisc",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the row, the same blow leaves a round fissure 2 m in radius under the struck enemy, both its ends at
 * one point. The enemy 3.5 m beyond does not stand in it. It is drawn as a flat disc of its 2 m radius centred under
 * the struck enemy (the coordinating session, 2026-12-12: every fissure is drawn), and no crack strip is shown.
 */
bool FCataclysmGroundbreakerPatchControlTest::RunTest(const FString&)
{
	using namespace CataclysmRecoilReapingGroundbreakerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	const FVector StruckAt(3.0f * Metre, 0.0f, 0.0f);
	FBody Struck(World, StruckAt);
	FBody Ahead(World, FVector(6.5f * Metre, 0.0f, 0.0f));
	UCataclysmSelfBuffSkill* Groundbreaker = User.Grant<UCataclysmSelfBuffSkill>(
		GroundbreakerCell, GroundbreakerTags, TEXT("Groundbreaker"), ECataclysmAbilitySlot::Support);
	if (!TestTrue(TEXT("set-up: Groundbreaker is used without the row"), User.Use(Groundbreaker)))
	{
		return false;
	}
	Groundbreaker->NoteBlowLanded(Struck.Actor, StruckAt);

	const TArray<ACataclysmTerrain*> Left = TerrainIn(World);
	if (!TestEqual(TEXT("control: one fissure is left for the blow"), Left.Num(), 1))
	{
		return false;
	}
	const ACataclysmTerrain* Patch = Left[0];
	TestEqual(TEXT("control: a round patch of the row's 2 m"), Patch->RadiusCm, 200.0f, 0.5f);
	TestEqual(TEXT("control: both its ends at one point"),
			  static_cast<float>(FVector::Dist2D(Patch->FarEnd, Patch->GetActorLocation())), 0.0f, 1.0f);
	TestFalse(TEXT("control: the enemy 3.5 m beyond does not stand in it"),
			  ACataclysmTerrain::IsStandingIn(Ahead.Actor, ECataclysmTerrainKind::Fissure));
	const UStaticMeshComponent* Drawn = Patch->CrackDrawing();
	TestTrue(TEXT("control: no crack strip is shown"), !Drawn || !Drawn->IsVisible());
	const UStaticMeshComponent* Round = Patch->DiscDrawing();
	if (TestNotNull(TEXT("A ROUND FISSURE HAS A DRAWING"), Round))
	{
		TestTrue(TEXT("shown, with a mesh on it"), Round->IsVisible() && Round->GetStaticMesh() != nullptr);
		const FVector Scale = Round->GetComponentScale();
		TestEqual(TEXT("4 m across, twice the 2 m radius"), static_cast<float>(Scale.X), 4.0f, 0.01f);
		TestEqual(TEXT("4 m across the other way"), static_cast<float>(Scale.Y), 4.0f, 0.01f);
		TestEqual(TEXT("centred under the struck enemy"),
				  static_cast<float>(FVector::Dist2D(Round->GetComponentLocation(), StruckAt)), 0.0f, 1.0f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
