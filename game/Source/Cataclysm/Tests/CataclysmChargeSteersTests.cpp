// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Shield Charge steers: WAR-SHD-M-6, issue #3119, ruled 2026-12-09. "Your Shield Charge turns to follow your aim as it
 * runs, up to 90 degrees in all, and runs 14 meters". `charge_turn_degrees`, asked with the charge's own tags as it
 * sets out, is the total of the turns it may make toward the aim; each step (a tenth of a second) turns it at most
 * `UCataclysmMovementSkill::ChargeTurnDegreesPerStep`, 18 degrees.
 *
 * EVERY PLAYER IS A REAL `ACataclysmPlayerCharacter`, so it has the character movement component the walk's force is
 * applied to. The aim is the one a free repeat reads (`bFreeRepeat` and `FreeRepeatAim`), since a test has no cursor,
 * and it is moved between steps as a cursor would be. The first four tests move the character by hand and take each
 * step themselves (`AdvanceOneStep`), as the other walked-charge tests do. The last runs the movement component and
 * reads where the engine itself carried the character.
 *
 * HEADINGS ARE DEGREES FROM +X TOWARD +Y: east is 0, north is 90, west is 180.
 */
namespace CataclysmChargeSteersTest
{
	constexpr float Metre = 100.0f;

	/** Shield Charge's cell and tags, verbatim from the Weapon Skills sheet's `War_Shield_Movement`. */
	constexpr const TCHAR* ShieldChargeCell = TEXT("Mode=Charge; Range=10; Radius=2; Duration=1; Knockback=1; "
												   "MoreDamagePer=4; ScalingSource=Meter; Immune=Displacement, Stun");
	constexpr const TCHAR* ShieldChargeTags =
		TEXT("Item.Weapon.Shield, Element.War, Type.Strike, Type.Melee, Keyword.CC, Slot.Movement");

	/** The scope the enchantment row states: Shield Charge's weapon, damage type and slot. */
	constexpr const TCHAR* ShieldChargeScope = TEXT("Item.Weapon.Shield, Element.War, Slot.Movement");

	/** Inexorable's tags, a walked charge of another weapon and Cataclysm on the same slot. */
	constexpr const TCHAR* InexorableTags = TEXT("Item.Weapon.Greatsword, Element.Demonic, Type.Strike, Type.Melee, "
												 "Keyword.Charge, Keyword.Stagger, Keyword.DoT.Burn, Slot.Movement");

	/** A far point from `From` in the direction `Degrees`, so the aim's direction does not change as the walker moves. */
	FVector FarToward(const FVector& From, float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return From + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * (1000.0f * Metre);
	}

	/** The heading of a direction along the ground, in degrees from +X toward +Y, in (-180, 180]. */
	float HeadingOf(const FVector& Direction)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Direction.Y), static_cast<float>(Direction.X)));
	}

	/** Pins the random-direction roll for as long as it lives, then rolls for real again. */
	struct FPinnedDirection
	{
		explicit FPinnedDirection(float Degrees)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.MovementDirectionRoll")))
		{
			if (Variable)
			{
				Variable->Set(Degrees, ECVF_SetByConsole);
			}
		}
		~FPinnedDirection()
		{
			if (Variable)
			{
				Variable->Set(-1.0f, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};

	/** One stat line a test gives a player: the stat's name and its flat value. */
	struct FStatLine
	{
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
	};

	/** A player standing at `Home` with mana to spare and no stat line but what a test gives it. */
	struct FChargeSteerer
	{
		FChargeSteerer(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->SetStatInputs({});
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		bool IsUsable() const { return Character && System; }

		/** Each of `Lines`, flat, scoped as the row is, and no other stat line. */
		void Carry(std::initializer_list<FStatLine> Lines) const
		{
			TMap<FName, FCataclysmStatInputs> Stats;
			for (const FStatLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(ShieldChargeScope);
				FCataclysmStatInputs Input;
				Input.Base = 0.0f;
				Input.Modifiers.Add(Row);
				Stats.Add(FName(Line.Stat), Input);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/** A walked charge reading Shield Charge's cell with `Tags`, granted on the Movement key, or null. */
		UCataclysmMovementSkill* Grant(const TCHAR* Tags = ShieldChargeTags) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmMovementSkill* Charge = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Charge)
			{
				Charge->SkillName = TEXT("Shield Charge");
				Charge->Params = UCataclysmSkillShapes::ParseParams(ShieldChargeCell);
				Charge->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			}
			return Charge;
		}

		/** Use `Charge` aimed toward `Degrees`. */
		bool UseToward(UCataclysmMovementSkill* Charge, float Degrees) const
		{
			Charge->bFreeRepeat = true;
			Charge->FreeRepeatAim = FarToward(Character->GetActorLocation(), Degrees);
			return System->TryActivateAbility(Charge->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** Move half a metre along `Charge`'s own heading, aim toward `AimDegrees` from there, and take one step. */
		void StepAimedToward(UCataclysmMovementSkill* Charge, float AimDegrees) const
		{
			const FVector Along = UCataclysmMovementSkill::AdvanceDirectionFor(Character);
			Character->SetActorLocation(Character->GetActorLocation() + Along * 50.0f);
			Charge->FreeRepeatAim = FarToward(Character->GetActorLocation(), AimDegrees);
			Charge->AdvanceOneStep();
		}

		/** The heading the running charge is carrying this player along. */
		float Heading() const { return HeadingOf(UCataclysmMovementSkill::AdvanceDirectionFor(Character)); }

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** Every ground zone standing in `World`. */
	TArray<FVector> ZonesIn(UWorld* World)
	{
		TArray<FVector> Places;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Places.Add(It->GetActorLocation());
		}
		return Places;
	}

	/** Whether one of `Places` is within `ToleranceCm` of `Point` along the ground. */
	bool OneStandsAt(const TArray<FVector>& Places, const FVector& Point, float ToleranceCm)
	{
		return Places.ContainsByPredicate(
			[&](const FVector& Place) { return FVector::Dist2D(Place, Point) <= ToleranceCm; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeSteersFollowsTheAimTest,
	"Cataclysm.ChargeSteers.AChargeTurnsToFollowTheAimByAtMostItsDegreesInAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Shield Charge carrying 90 degrees, used toward the east, with the aim then held to the north: its five steps head
 * 18, 36, 54, 72 and 90 degrees, 18 a step, and the 90 is all spent. A sixth step with the aim to the west leaves it
 * heading north, because nothing is left. THE SIBLING: a fresh charge used toward the north, with the aim to the west,
 * turns 18 degrees toward it on its first step, so the stop at 90 above is the total's and not a refusal to turn left.
 * THE CONTROL: the same steps with no row leave the charge heading east.
 */
bool FCataclysmChargeSteersFollowsTheAimTest::RunTest(const FString&)
{
	using namespace CataclysmChargeSteersTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FChargeSteerer Steered(World, FVector(0.0f, 0.0f, 0.0f));
	const FChargeSteerer Fresh(World, FVector(0.0f, 50.0f * Metre, 0.0f));
	const FChargeSteerer Plain(World, FVector(0.0f, 100.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: three players"), Steered.IsUsable() && Fresh.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	Steered.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f}});
	Fresh.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f}});
	UCataclysmMovementSkill* SteeredCharge = Steered.Grant();
	UCataclysmMovementSkill* FreshCharge = Fresh.Grant();
	UCataclysmMovementSkill* PlainCharge = Plain.Grant();
	if (!TestTrue(TEXT("set-up: three charges granted"), SteeredCharge && FreshCharge && PlainCharge))
	{
		return false;
	}

	if (!TestTrue(TEXT("the steered charge is used toward the east"), Steered.UseToward(SteeredCharge, 0.0f))
		|| !TestTrue(TEXT("the control is used toward the east"), Plain.UseToward(PlainCharge, 0.0f)))
	{
		return false;
	}
	TestEqual(TEXT("the row gives the charge 90 degrees to turn"), SteeredCharge->TurnDegreesLeft, 90.0f, 0.01f);
	TestEqual(TEXT("control: no row, nothing to turn"), PlainCharge->TurnDegreesLeft, 0.0f, 0.01f);
	TestEqual(TEXT("it sets out heading east"), Steered.Heading(), 0.0f, 0.1f);

	for (int32 Step = 1; Step <= 5; ++Step)
	{
		Steered.StepAimedToward(SteeredCharge, 90.0f);
		Plain.StepAimedToward(PlainCharge, 90.0f);
		TestEqual(FString::Printf(TEXT("aimed north, step %d heads %d degrees: 18 a step"), Step, Step * 18),
				  Steered.Heading(), static_cast<float>(Step * 18), 0.1f);
		TestEqual(FString::Printf(TEXT("control: with no row, step %d still heads east"), Step), Plain.Heading(), 0.0f,
				  0.1f);
	}
	TestEqual(TEXT("after five steps the 90 degrees are spent"), SteeredCharge->TurnDegreesLeft, 0.0f, 0.01f);

	Steered.StepAimedToward(SteeredCharge, 180.0f);
	TestEqual(TEXT("aimed west, the spent charge still heads north"), Steered.Heading(), 90.0f, 0.1f);

	if (!TestTrue(TEXT("the fresh charge is used toward the north"), Fresh.UseToward(FreshCharge, 90.0f)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it sets out heading north"), Fresh.Heading(), 90.0f, 0.1f);
	Fresh.StepAimedToward(FreshCharge, 180.0f);
	TestEqual(TEXT("aimed west, a fresh charge heading north turns 18 degrees toward it"), Fresh.Heading(), 108.0f, 0.1f);
	TestEqual(TEXT("and has 72 degrees left"), FreshCharge->TurnDegreesLeft, 72.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeSteersOnlyTheNamedSkillTest,
	"Cataclysm.ChargeSteers.ATurnReachesOnlyTheSkillTheRowNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player carrying the row, scoped to Shield Charge, uses a walked charge with Inexorable's tags toward the east and
 * then holds the aim to the north: the charge has nothing to turn and still heads east after a step, because the row's
 * scope does not reach a greatsword's charge. Test one shows the same row turning Shield Charge.
 */
bool FCataclysmChargeSteersOnlyTheNamedSkillTest::RunTest(const FString&)
{
	using namespace CataclysmChargeSteersTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FChargeSteerer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f}});
	UCataclysmMovementSkill* Inexorable = Player.Grant(InexorableTags);
	if (!TestNotNull(TEXT("set-up: the greatsword's charge granted"), Inexorable)
		|| !TestTrue(TEXT("it is used toward the east"), Player.UseToward(Inexorable, 0.0f)))
	{
		return false;
	}
	TestEqual(TEXT("the row gives a greatsword's charge nothing to turn"), Inexorable->TurnDegreesLeft, 0.0f, 0.01f);
	Player.StepAimedToward(Inexorable, 90.0f);
	TestEqual(TEXT("aimed north, it still heads east"), Player.Heading(), 0.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeSteersNotARolledWalkTest,
	"Cataclysm.ChargeSteers.ARolledWalkIsNotSteered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A JUDGEMENT, ruled 2026-12-09: a walk a row sends in a random direction is never steered. With the roll pinned to the
 * east, a Shield Charge carrying both the random direction and 90 degrees to turn, used toward the north, sets out east,
 * has nothing to turn, and still heads east after a step aimed north. THE CONTROL: with no random direction the same
 * player's charge, used toward the east and aimed north, turns 18 degrees on its step.
 */
bool FCataclysmChargeSteersNotARolledWalkTest::RunTest(const FString&)
{
	using namespace CataclysmChargeSteersTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FPinnedDirection East(0.0f);
	const FChargeSteerer Rolled(World, FVector::ZeroVector);
	const FChargeSteerer Steered(World, FVector(0.0f, 50.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Rolled.IsUsable() && Steered.IsUsable()))
	{
		return false;
	}
	Rolled.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f},
				  {UCataclysmMovementSkill::RandomDirectionStat, 1.0f}});
	Steered.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f}});
	UCataclysmMovementSkill* RolledCharge = Rolled.Grant();
	UCataclysmMovementSkill* SteeredCharge = Steered.Grant();
	if (!TestTrue(TEXT("set-up: two charges granted"), RolledCharge && SteeredCharge)
		|| !TestTrue(TEXT("the rolled charge is used toward the north"), Rolled.UseToward(RolledCharge, 90.0f))
		|| !TestTrue(TEXT("the control is used toward the east"), Steered.UseToward(SteeredCharge, 0.0f)))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the rolled walk sets out east, the pinned roll, not north where it was aimed"),
			  Rolled.Heading(), 0.0f, 0.1f);
	TestEqual(TEXT("a rolled walk has nothing to turn"), RolledCharge->TurnDegreesLeft, 0.0f, 0.01f);
	Rolled.StepAimedToward(RolledCharge, 90.0f);
	TestEqual(TEXT("aimed north, the rolled walk still heads east"), Rolled.Heading(), 0.0f, 0.1f);
	Steered.StepAimedToward(SteeredCharge, 90.0f);
	TestEqual(TEXT("control: with no roll, aimed north, the charge turns 18 degrees"), Steered.Heading(), 18.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeSteersStartZoneTest,
	"Cataclysm.ChargeSteers.ATurnedChargeLeavesItsStartZoneWhereItSetOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Shield Charge carrying 90 degrees and a zone at both ends of a move (`zone_at_start_and_end_seconds`, 4) sets out
 * east from the origin, walks 3 m east, then turns north and walks on, and the world's clock runs past its one second.
 * A zone stands where it set out, at the origin, and none on the line back from where it arrived along its last heading,
 * which is where the start was worked out to be until 2026-12-09. THE CONTROL: an unturned charge walked straight east
 * leaves its zone at its own start, as before.
 */
bool FCataclysmChargeSteersStartZoneTest::RunTest(const FString&)
{
	using namespace CataclysmChargeSteersTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FVector TurnedHome(0.0f, 0.0f, 0.0f);
	const FVector StraightHome(0.0f, 100.0f * Metre, 0.0f);
	const FChargeSteerer Turned(World, TurnedHome);
	const FChargeSteerer Straight(World, StraightHome);
	if (!TestTrue(TEXT("set-up: two players"), Turned.IsUsable() && Straight.IsUsable()))
	{
		return false;
	}
	Turned.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f},
				  {UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f}});
	Straight.Carry({{UCataclysmDamageCalculation::ZoneAtStartAndEndSecondsStat, 4.0f}});
	UCataclysmMovementSkill* TurnedCharge = Turned.Grant();
	UCataclysmMovementSkill* StraightCharge = Straight.Grant();
	if (!TestTrue(TEXT("set-up: two charges granted"), TurnedCharge && StraightCharge)
		|| !TestTrue(TEXT("the turned charge is used toward the east"), Turned.UseToward(TurnedCharge, 0.0f))
		|| !TestTrue(TEXT("the straight charge is used toward the east"), Straight.UseToward(StraightCharge, 0.0f)))
	{
		return false;
	}
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Turned.StepAimedToward(TurnedCharge, 0.0f);
		Straight.StepAimedToward(StraightCharge, 0.0f);
	}
	for (int32 Step = 0; Step < 6; ++Step)
	{
		Turned.StepAimedToward(TurnedCharge, 90.0f);
		Straight.StepAimedToward(StraightCharge, 0.0f);
	}
	if (!TestEqual(TEXT("set-up: the turned charge has spent its 90 degrees"), TurnedCharge->TurnDegreesLeft, 0.0f,
				   0.01f))
	{
		return false;
	}
	const FVector ArrivedAt = Turned.Character->GetActorLocation();
	const FVector LineBack = ArrivedAt - UCataclysmMovementSkill::AdvanceDirectionFor(Turned.Character)
		* static_cast<double>(TurnedCharge->WalkedCm);
	if (!TestTrue(FString::Printf(TEXT("set-up: the line back from the arrival misses the start by %.0f cm"),
								  FVector::Dist2D(LineBack, TurnedHome)),
				  FVector::Dist2D(LineBack, TurnedHome) > 200.0))
	{
		return false;
	}

	// THE WORLD'S CLOCK, PAST THE ONE SECOND, SO THE CHARGES END AS THEY DO IN PLAY: the stop timer calls the walk's end.
	CataclysmTestWorld::RunClock(World, 1.2f);
	const TArray<FVector> Zones = ZonesIn(World);
	TestTrue(TEXT("a zone stands where the turned charge set out"), OneStandsAt(Zones, TurnedHome, 10.0f));
	TestFalse(TEXT("and none on the line back from where it arrived"), OneStandsAt(Zones, LineBack, 10.0f));
	TestTrue(TEXT("control: the straight charge's zone stands where it set out"), OneStandsAt(Zones, StraightHome, 10.0f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmChargeSteersCarriesTheCharacterTest,
	"Cataclysm.ChargeSteers.TheMovementComponentCarriesATurnedChargeAlongItsNewHeading",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT THE OTHER FOUR CANNOT SEE: that the engine moves the character the new way. Two players stand on a floor and
 * their character movement components are run by hand, a twentieth of a second at a time, each player possessed by
 * a plain player controller as in play, with the world's clock and timers run before each frame. Each uses Shield
 * Charge toward the east, the aim moves to the north, and the walk's own force carries each east for 0.09 s, before the
 * charge's first step. The step timer then takes the first step; the steered player is carried 18 degrees north of
 * east for 0.08 s more, measured from after the step; the control, with no row, is carried east.
 */
bool FCataclysmChargeSteersCarriesTheCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmChargeSteersTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A FLOOR, its top at height nought, 100 m across.
	AActor* Floor = World->SpawnActor<AActor>(FVector(0.0f, 0.0f, -50.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a floor"), Floor))
	{
		return false;
	}
	UBoxComponent* Solid = NewObject<UBoxComponent>(Floor);
	Solid->InitBoxExtent(FVector(5000.0f, 5000.0f, 50.0f));
	Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Solid->SetCollisionObjectType(ECC_WorldStatic);
	Solid->SetCollisionResponseToAllChannels(ECR_Block);
	Floor->SetRootComponent(Solid);
	Solid->RegisterComponent();
	Floor->SetActorLocation(FVector(0.0f, 0.0f, -50.0f));

	const FChargeSteerer Steered(World, FVector(-2000.0f, -1000.0f, 120.0f));
	const FChargeSteerer Plain(World, FVector(-2000.0f, 1000.0f, 120.0f));
	if (!TestTrue(TEXT("set-up: two players"), Steered.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	UCharacterMovementComponent* SteeredMoves = Steered.Character->GetCharacterMovement();
	UCharacterMovementComponent* PlainMoves = Plain.Character->GetCharacterMovement();
	if (!TestTrue(TEXT("set-up: both have a character movement component"), SteeredMoves && PlainMoves))
	{
		return false;
	}
	// EACH PLAYER IS POSSESSED BY A PLAIN PLAYER CONTROLLER, as a player is in play. The run of 2026-12-10 at
	// a877c9243 had no controller and set `bRunPhysicsWithNoController` after the spawn; the engine then moved the
	// steered player 0.0 cm in three frames (the control was not measured). The engine header says that flag sets the
	// movement mode only for a character SPAWNED with it, so the line below records each player's movement mode and
	// controller before and after possession: what the run says the cause was, and not only that it went away. The
	// controller is given the player's own state first, because possession hands the pawn its controller's state.
	const auto Describe = [](const ACataclysmPlayerCharacter* Character, const UCharacterMovementComponent* Moves)
	{
		return FString::Printf(TEXT("movement mode %s, controller %s"), *Moves->GetMovementName(),
							   *GetNameSafe(Character->GetController()));
	};
	const FString SteeredBefore = Describe(Steered.Character, SteeredMoves);
	const FString PlainBefore = Describe(Plain.Character, PlainMoves);
	for (ACataclysmPlayerCharacter* Character : {Steered.Character, Plain.Character})
	{
		if (APlayerController* Controller = World->SpawnActor<APlayerController>())
		{
			Controller->SetPlayerState(Character->GetPlayerState());
			Controller->Possess(Character);
		}
	}
	AddInfo(FString::Printf(TEXT("Possession: the steered player had %s before and %s after; the control had %s before "
								 "and %s after."),
							*SteeredBefore, *Describe(Steered.Character, SteeredMoves), *PlainBefore,
							*Describe(Plain.Character, PlainMoves)));
	if (!TestTrue(TEXT("set-up: both players are possessed"),
				  Steered.Character->GetController() != nullptr && Plain.Character->GetController() != nullptr))
	{
		return false;
	}
	// EACH FRAME MOVES THE WORLD'S CLOCK AND ITS TIMERS FIRST (`CataclysmTestWorld::RunClock`, which ticks no actor and
	// no component), THEN RUNS EACH MOVEMENT COMPONENT FOR THE SAME TIME, as the Psyker's split test does. The run of
	// 2026-12-10 at cdb98c9fe ran the movement components with the clock standing still: possessed, walking and holding
	// the charge's force, the steered player still moved 0.0 cm in three frames.
	const auto RunFrames = [&](int32 Count, float Seconds)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			CataclysmTestWorld::RunClock(World, Seconds, Seconds);
			SteeredMoves->TickComponent(Seconds, LEVELTICK_All, nullptr);
			PlainMoves->TickComponent(Seconds, LEVELTICK_All, nullptr);
		}
	};
	// ONE LINE OF WHAT THE ENGINE DID, whatever the checks below find: each player's velocity, the world's time, and
	// whether its movement component still holds the charge's force.
	const auto Report = [&](const TCHAR* When)
	{
		AddInfo(FString::Printf(
			TEXT("%s, world time %.3f s: the steered player's velocity (%.1f, %.1f, %.1f) cm/s, force %s; the control's "
				 "(%.1f, %.1f, %.1f) cm/s, force %s."),
			When, World->GetTimeSeconds(), SteeredMoves->Velocity.X, SteeredMoves->Velocity.Y, SteeredMoves->Velocity.Z,
			SteeredMoves->GetRootMotionSource(FName(TEXT("CataclysmAdvance"))).IsValid() ? TEXT("held") : TEXT("gone"),
			PlainMoves->Velocity.X, PlainMoves->Velocity.Y, PlainMoves->Velocity.Z,
			PlainMoves->GetRootMotionSource(FName(TEXT("CataclysmAdvance"))).IsValid() ? TEXT("held") : TEXT("gone")));
	};
	// HALF A SECOND TO LAND ON THE FLOOR before anything is used.
	RunFrames(10, 0.05f);
	if (!TestTrue(FString::Printf(TEXT("set-up: both players are walking after landing (%s; %s)"),
								  *SteeredMoves->GetMovementName(), *PlainMoves->GetMovementName()),
				  SteeredMoves->MovementMode == MOVE_Walking && PlainMoves->MovementMode == MOVE_Walking))
	{
		return false;
	}

	Steered.Carry({{UCataclysmMovementSkill::ChargeTurnDegreesStat, 90.0f}});
	UCataclysmMovementSkill* SteeredCharge = Steered.Grant();
	UCataclysmMovementSkill* PlainCharge = Plain.Grant();
	if (!TestTrue(TEXT("set-up: two charges granted"), SteeredCharge && PlainCharge)
		|| !TestTrue(TEXT("the steered charge is used toward the east"), Steered.UseToward(SteeredCharge, 0.0f))
		|| !TestTrue(TEXT("the control is used toward the east"), Plain.UseToward(PlainCharge, 0.0f)))
	{
		return false;
	}

	// THE WALK'S OWN FORCE IS ON EACH MOVEMENT COMPONENT, under the name `BeginAdvance` gives it.
	if (!TestTrue(TEXT("set-up: the steered player's movement component holds the charge's force"),
				  SteeredMoves->GetRootMotionSource(FName(TEXT("CataclysmAdvance"))).IsValid())
		|| !TestTrue(TEXT("set-up: and the control's"),
					 PlainMoves->GetRootMotionSource(FName(TEXT("CataclysmAdvance"))).IsValid()))
	{
		return false;
	}

	// THE AIM MOVES NORTH AT ONCE, so a step taken early would show as a turn.
	SteeredCharge->FreeRepeatAim = FarToward(Steered.Character->GetActorLocation(), 90.0f);
	PlainCharge->FreeRepeatAim = FarToward(Plain.Character->GetActorLocation(), 90.0f);

	// TWO FRAMES ON THE WALK'S OWN FORCE, 0.09 s IN ALL, ENDING BEFORE THE CHARGE'S FIRST STEP: its step timer fires
	// every `SecondsPerAdvanceStep` (private; a tenth of a second), the first a tenth of a second after the use. 10 m in
	// a second (Shield Charge's Range=10 over Duration=1) for 0.09 s is 90 cm east. The heading still east after them
	// is what says no step was taken inside them.
	const FVector SteeredSetOut = Steered.Character->GetActorLocation();
	const FVector PlainSetOut = Plain.Character->GetActorLocation();
	RunFrames(2, 0.045f);
	Report(TEXT("Before the first step"));
	if (!TestEqual(TEXT("set-up: no step was taken inside the first frames, so the steered heading is still east"),
				   Steered.Heading(), 0.0f, 0.1f))
	{
		return false;
	}
	const FVector SteeredFirst = Steered.Character->GetActorLocation() - SteeredSetOut;
	const FVector PlainFirst = Plain.Character->GetActorLocation() - PlainSetOut;
	if (!TestTrue(FString::Printf(TEXT("set-up: the engine carried the steered player east, (%.1f, %.1f) cm"),
								  SteeredFirst.X, SteeredFirst.Y),
				  SteeredFirst.X > 60.0 && FMath::Abs(SteeredFirst.Y) < 5.0)
		|| !TestTrue(FString::Printf(TEXT("set-up: and the control east, (%.1f, %.1f) cm"), PlainFirst.X, PlainFirst.Y),
					 PlainFirst.X > 60.0 && FMath::Abs(PlainFirst.Y) < 5.0)
		// AND THE CONTROLLER'S INPUT DIRECTION (`AdvanceDirectionFor`) DOES NOT CARRY ONE DIFFERENTLY FROM THE OTHER
		// before the turn: the two have walked the same way and the same distance.
		|| !TestTrue(FString::Printf(
						 TEXT("set-up: the two walked alike before the turn, (%.1f, %.1f) against (%.1f, %.1f) cm"),
									 SteeredFirst.X, SteeredFirst.Y, PlainFirst.X, PlainFirst.Y),
					 FVector::Dist2D(SteeredFirst, PlainFirst) < 5.0))
	{
		return false;
	}

	// THE CHARGE'S OWN STEP TIMER TAKES THE STEP TOWARD THE AIM, as it does in play: one frame of 0.02 s takes the
	// clock past the first step, a tenth of a second after the use, and the timer fires inside `RunClock`, before the
	// movement components run that frame.
	RunFrames(1, 0.02f);
	TestEqual(TEXT("set-up: at its first step the steered charge turned 18 degrees"), Steered.Heading(), 18.0f, 0.1f);
	TestEqual(TEXT("set-up: and the control did not turn"), Plain.Heading(), 0.0f, 0.1f);

	// TWO FRAMES MORE, 0.08 s, MEASURED FROM AFTER THE STEP and ending before the second step, two tenths of a second
	// after the use: 80 cm along the new heading.
	const FVector SteeredTurnedAt = Steered.Character->GetActorLocation();
	const FVector PlainTurnedAt = Plain.Character->GetActorLocation();
	RunFrames(2, 0.04f);
	Report(TEXT("After the first step"));
	const FVector SteeredAfter = Steered.Character->GetActorLocation() - SteeredTurnedAt;
	const FVector PlainAfter = Plain.Character->GetActorLocation() - PlainTurnedAt;
	TestTrue(FString::Printf(TEXT("the engine carried the steered player on, %.1f cm"), SteeredAfter.Size2D()),
			 SteeredAfter.Size2D() > 50.0);
	TestEqual(TEXT("along its new heading, 18 degrees north of east, measured from where it was carried"),
			  HeadingOf(SteeredAfter), 18.0f, 2.0f);
	TestEqual(TEXT("control: with no row the engine carried the player east"), HeadingOf(PlainAfter), 0.0f, 2.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
