// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmRiftDuelistCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Empire/CataclysmRoster.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Rift Duelist, the Void's first creature of its own: its figures, its place on a Void floor, its run round to its
 * target's side, its Twin Cut, what stops that, its Quick Cut and its body. Step 5a of the Void plan the project owner
 * approved on 2026-12-21. Its numbers are held to the model by `tools/tests/test_the_rift_duelist_matches_the_model.py`;
 * these hold what the numbers do in a world.
 *
 * THE GROUP IS `Cataclysm.VoidDungeon.`, shared with the console line that opens a Void dungeon
 * (`CataclysmOpenDungeonTests.cpp`).
 *
 * NONE OF THEM NEEDS THE ART PACK but the last, which says so when it is absent.
 *
 * TIME IS MOVED BY HAND: the world's clock, the creature's own frame and its brain's pass. No timer runs and no body
 * walks or falls by itself, so a stun or a pin applied here lasts for the rest of its test, and a body that has moved was
 * moved by its attack or by `RiftDuelistPassByHand`.
 */
namespace CataclysmRiftDuelistTest
{
	using Duelist_t = ACataclysmRiftDuelistCharacter;

	/** One frame at sixty frames a second. */
	constexpr float RiftDuelistTestFrameSeconds = 1.0f / 60.0f;

	/** The damage given to every Rift Duelist here, so no test depends on what its row or a tier makes of it. */
	constexpr float RiftDuelistTestDamage = 50.0f;

	Duelist_t* SpawnRiftDuelist(UWorld* World, const FVector& Where, float Yaw = 0.0f)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Duelist_t* Duelist =
			World->SpawnActor<Duelist_t>(Duelist_t::StaticClass(), Where, FRotator(0.0, Yaw, 0.0), Params);
		if (Duelist)
		{
			Duelist->SetAttackDamage(RiftDuelistTestDamage);
		}
		return Duelist;
	}

	/** A plain creature on the players' side with 10,000 health, which no fight here uses up and which a float still holds to
	 *  a thousandth: spawned far away and then put where it is wanted, so two capsules near each other do not shove each
	 *  other first. */
	ACataclysmEnemyCharacter* RiftDuelistTestTarget(UWorld* World, const FVector& Where, float Yaw = 0.0f)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Target = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector(20000.0, 20000.0, 0.0), FRotator::ZeroRotator, Params);
		if (!Target)
		{
			return nullptr;
		}
		Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Target->SetHealth(10000.0f);
		Target->SetActorLocationAndRotation(Where, FRotator(0.0, Yaw, 0.0));
		return Target;
	}

	float RiftDuelistTestHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	/**
	 * One fight in a world of its own, destroyed with it. As it is made with no arguments, the Rift Duelist stands at the
	 * origin and faces its target, which stands 5 m ahead WITH ITS BACK TO IT: nothing to run round, so its first
	 * thinking pass begins its Twin Cut.
	 */
	struct FRiftDuelistFight
	{
		UWorld* World = nullptr;
		Duelist_t* Duelist = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
		ACataclysmEnemyCharacter* Target = nullptr;
		int32 Frames = 0;

		explicit FRiftDuelistFight(const FVector& TargetAt = FVector(500.0, 0.0, 0.0), float TargetYaw = 0.0f,
								   const FVector& From = FVector::ZeroVector)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (World)
			{
				Duelist = SpawnRiftDuelist(World, From, static_cast<float>((TargetAt - From).Rotation().Yaw));
				Brain = Duelist ? Cast<ACataclysmEnemyController>(Duelist->GetController()) : nullptr;
				Target = RiftDuelistTestTarget(World, TargetAt, TargetYaw);
			}
		}

		~FRiftDuelistFight()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		FRiftDuelistFight(const FRiftDuelistFight&) = delete;
		FRiftDuelistFight& operator=(const FRiftDuelistFight&) = delete;

		bool IsWhole() const { return World && Duelist && Brain && Target; }

		float Now() const { return static_cast<float>(World->GetTimeSeconds()); }

		/** One frame: the clock, the creature's own frame unless its death has switched it off, and its brain's pass
		 *  every quarter of a second. */
		void Frame()
		{
			++Frames;
			World->TimeSeconds += RiftDuelistTestFrameSeconds;
			if (Duelist->IsActorTickEnabled())
			{
				Duelist->Tick(RiftDuelistTestFrameSeconds);
			}
			if (Frames % 15 == 0)
			{
				Brain->Think();
			}
		}

		void RunToSecond(float Second)
		{
			while (Now() < Second)
			{
				Frame();
			}
		}

		/** Runs until `Done` answers true, four seconds at the most; whether it did. */
		bool RunUntil(TFunctionRef<bool()> Done)
		{
			for (int32 Passed = 0; Passed < 240 && !Done(); ++Passed)
			{
				Frame();
			}
			return Done();
		}

		/** The one circle it has drawn itself, or none. */
		TWeakObjectPtr<ACataclysmTelegraphMarker> Circle() const
		{
			if (Duelist->OwnMarkers.Num() != 1)
			{
				return nullptr;
			}
			return Duelist->OwnMarkers[0];
		}
	};

	/** One thinking pass, then the quarter second to the next: the body walked toward the place it was sent to, or turned
	 *  the way its brain asked, by hand. */
	ECataclysmBrainAction RiftDuelistPassByHand(FRiftDuelistFight& Fight)
	{
		const ECataclysmBrainAction Did = Fight.Brain->Think();
		if (Did == ECataclysmBrainAction::Circling)
		{
			FVector Step = Fight.Brain->LastCirclePlace - Fight.Duelist->GetActorLocation();
			Step.Z = 0.0;
			Step = Step.GetClampedToMaxSize2D(Duelist_t::DesignedWalkSpeedCmPerSecond
											  * ACataclysmEnemyController::ThinkIntervalSeconds);
			Fight.Duelist->SetActorLocationAndRotation(Fight.Duelist->GetActorLocation() + Step, Step.Rotation());
		}
		else if (Did == ECataclysmBrainAction::Turning)
		{
			Fight.Duelist->SetActorRotation(Fight.Brain->GetControlRotation());
		}
		Fight.World->TimeSeconds += ACataclysmEnemyController::ThinkIntervalSeconds;
		return Did;
	}

	/** Whether the brain did what was expected, compared as numbers because the test framework prints no enum. */
	void CheckRiftDuelistDid(FAutomationTestBase& Test, const FString& What, ECataclysmBrainAction Did,
							 ECataclysmBrainAction Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Did), static_cast<int32>(Expected));
	}

	void CheckTwinCutHasGotTo(FAutomationTestBase& Test, const FString& What, const Duelist_t& Duelist,
							  ERiftDuelistTwinCut Expected)
	{
		Test.TestEqual(What, static_cast<int32>(Duelist.TwinCut), static_cast<int32>(Expected));
	}

	/** Begins its Twin Cut at a target with its back to it; false, having failed the test, when anything is missing. */
	bool BeginsItsTwinCut(FAutomationTestBase& Test, FRiftDuelistFight& Fight)
	{
		if (!Test.TestTrue(TEXT("a world, a Rift Duelist with a brain, and a target"), Fight.IsWhole()))
		{
			return false;
		}
		CheckRiftDuelistDid(Test, TEXT("its first pass begins the Twin Cut at a target with its back to it"),
							Fight.Brain->Think(), ECataclysmBrainAction::WindingUp);
		CheckTwinCutHasGotTo(Test, TEXT("which is about to roll"), *Fight.Duelist, ERiftDuelistTwinCut::AboutToRoll);
		return Test.TestTrue(TEXT("with one circle on the floor"), Fight.Circle().IsValid());
	}
}

#define CATACLYSM_RIFT_DUELIST_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ===================================================================================================================
// What it is, and where it stands
// ===================================================================================================================

/**
 * WHAT ITS CONSTRUCTOR AND ITS ROW SET, read off a spawned one, each figure written out here rather than taken from the
 * class. And its one ability: a Movement attack of 6 m that draws no marker through its brain, since it marks its own
 * circle, with the wind-up the rule gives a circle of 2 m.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistProfileTest,
	"Cataclysm.VoidDungeon.TheRiftDuelistCarriesItsDesignedProfileAndItsOneAbility")
{
	using namespace CataclysmRiftDuelistTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const Duelist_t* Duelist = SpawnRiftDuelist(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a Rift Duelist"), Duelist))
	{
		return false;
	}

	TestEqual(TEXT("it is the Rift_Duelist row of EnemyArchetypes"), Duelist->ArchetypeRow, FName(TEXT("Rift_Duelist")));
	TestEqual(TEXT("a sword reaches 1.2 m"), Duelist->AttackReachCm(), 120.0f, 0.01f);
	TestEqual(TEXT("it attacks every 1.2 seconds"), Duelist->DesignedSecondsBetweenAttacks(), 1.2f, 0.001f);
	TestEqual(TEXT("with 10% resistance"), Duelist->ResistancePercent, 10.0f, 0.001f);
	TestEqual(TEXT("10% critical strike chance"), Duelist->CritChancePercent, 10.0f, 0.001f);
	TestEqual(TEXT("at 175%"), Duelist->CritMultiplierPercent, 175.0f, 0.001f);
	TestEqual(TEXT("15% evasion"), Duelist->EvasionPercent, 15.0f, 0.001f);
	TestEqual(TEXT("and no energy shield"), Duelist->EnergyShieldFraction, 0.0f, 0.001f);
	TestEqual(TEXT("it runs at 5 metres a second"), Duelist->GetCharacterMovement()->MaxWalkSpeed, 500.0f, 0.01f);
	TestEqual(TEXT("and turns at 480 degrees a second"),
			  static_cast<float>(Duelist->GetCharacterMovement()->RotationRate.Yaw), 480.0f, 0.01f);
	TestEqual(TEXT("its body is 0.48 m in radius"), Duelist->GetCapsuleComponent()->GetScaledCapsuleRadius(), 48.0f,
			  0.01f);
	TestEqual(TEXT("and 187.6 cm tall"), 2.0f * Duelist->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 187.6f,
			  0.01f);
	TestEqual(TEXT("it notices a player at 10 m"), Duelist->SightRadiusCm(), 1000.0f, 0.01f);
	TestEqual(TEXT("and roams 6 m"), Duelist->RoamRadiusCm(), 600.0f, 0.01f);

	const TArray<FCataclysmEnemyAbility> Abilities = Duelist->EnemyAbilities();
	if (!TestEqual(TEXT("it has one ability beside its Quick Cut"), Abilities.Num(), 1))
	{
		return false;
	}
	const FCataclysmEnemyAbility& TwinCut = Abilities[Duelist_t::TwinCutAbility];
	TestEqual(TEXT("the Twin Cut"), TwinCut.Name, FName(TEXT("Twin Cut")));
	TestEqual(TEXT("a Movement attack"), static_cast<int32>(TwinCut.Shape),
			  static_cast<int32>(ECataclysmSkillShape::Movement));
	TestEqual(TEXT("from any distance"), TwinCut.MinRangeCm, 0.0f, 0.01f);
	TestEqual(TEXT("up to 6 m"), TwinCut.MaxRangeCm, 600.0f, 0.01f);
	TestEqual(TEXT("every 6 seconds"), TwinCut.CooldownSeconds, 6.0f, 0.001f);
	TestEqual(TEXT("in a circle 2 m in radius"), TwinCut.MarkerRadiusCm, 200.0f, 0.01f);
	TestEqual(TEXT("with the wind-up the rule gives that circle, 0.4 s and its radius at 3.5 m a second"),
			  TwinCut.WindUpSeconds, 0.4f + 2.0f / 3.5f, 0.001f);
	TestTrue(TEXT("which it draws itself, so its brain draws none"), TwinCut.bDrawsNoMarker);
	TestFalse(TEXT("it does not arc"), TwinCut.bArcsOntoItsTarget);
	TestFalse(TEXT("and it is not its basic attack"), TwinCut.bIsBasicAttack);
	TestEqual(TEXT("with nobody to run round, nothing holds it back"), TwinCut.Phase, 1);

	const UDataTable* Archetypes = UCataclysmEnemyStrength::LoadEnemyArchetypeTable();
	const FCataclysmEnemyArchetypeRow* Row = Archetypes
		? Archetypes->FindRow<FCataclysmEnemyArchetypeRow>(Duelist->ArchetypeRow, TEXT("the Rift Duelist's profile test"),
														   /*bWarnIfRowMissing=*/false)
		: nullptr;
	if (!TestNotNull(TEXT("and the archetype table holds its row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("which names the Void"), Row->Cataclysm, FString(TEXT("Void")));
	TestEqual(TEXT("80% of an enemy's health"), Row->HealthShare, 0.8f, 0.001f);
	TestEqual(TEXT("all of its damage"), Row->DamageShare, 1.0f, 0.001f);
	TestEqual(TEXT("and 30% of its armour"), Row->ArmorShare, 0.3f, 0.001f);
	return true;
}

/**
 * ITS PLACE ON A FLOOR, AND THE VOIDLINGS'. A Void dungeon draws the Demonic groups with the Hellhound's given to the Rift
 * Duelist, the same sizes, weights and order, and after them a sixth kind: three voidlings, at the weight every other kind
 * has (steps 5a and 5b of the Void plan, 2026-12-21). On the same twenty floors a dungeon the Void sent holds Rift
 * Duelists, voidlings and Succubi and no Hellhound, "and Demonic creatures fill the rest"; and no group of voidlings is
 * larger than three.
 *
 * NOT COMPARED CELL BY CELL, as a Death floor is (`Cataclysm.CreatureCataclysm.`): a sixth kind moves every draw after it.
 *
 * WITH THE GORGE AND THE SPLINTERER SWITCHED OFF. What the floors hold with those two, as they do since 2026-12-30, is
 * `Cataclysm.VoidDungeon.ItsFloorsHoldTheGorgeAndTheSplintererInPlaceOfTheDemonsWhileTheirSwitchesAreOn`.
 *
 * THE CONTROLS: one group is the Hellhound's, and the same floors of a dungeon nobody sent hold Hellhounds and Succubi and
 * neither of the Void's two. Prints "VOID FLOORS".
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistVoidFloorTest,
	"Cataclysm.VoidDungeon.AVoidFloorDrawsTheOthersGroupsWithTheRiftDuelistsAndASixthOfThreeVoidlings")
{
	const TGuardValue<bool> NoGorge(FCataclysmFloorPopulator::bTheGorgeIsPlaced, false);
	const TGuardValue<bool> NoSplinterer(FCataclysmFloorPopulator::bTheSplintererIsPlaced, false);
	const TArray<FCataclysmFloorPopulator::FPackKind>& Demonic = FCataclysmFloorPopulator::PackKinds();
	const TArray<FCataclysmFloorPopulator::FPackKind>& TheVoids =
		FCataclysmFloorPopulator::PackKindsFor(ECataclysmType::Void);
	if (!TestEqual(TEXT("the Void draws from one kind of group more than a Demonic dungeon"), TheVoids.Num(),
				   Demonic.Num() + 1))
	{
		return false;
	}
	int32 Given = 0;
	for (int32 Index = 0; Index < Demonic.Num(); ++Index)
	{
		const bool bTheHellhounds = Demonic[Index].Creature == ECataclysmDungeonCreature::Hellhound;
		const ECataclysmDungeonCreature Expected =
			bTheHellhounds ? ECataclysmDungeonCreature::RiftDuelist : Demonic[Index].Creature;
		TestEqual(FString::Printf(TEXT("the Void's group %d is of %s"), Index, CataclysmDungeonCreatureName(Expected)),
				  static_cast<int32>(TheVoids[Index].Creature), static_cast<int32>(Expected));
		TestEqual(FString::Printf(TEXT("of the same size, group %d"), Index), TheVoids[Index].Count, Demonic[Index].Count);
		TestEqual(FString::Printf(TEXT("and weight, group %d"), Index), TheVoids[Index].Weight, Demonic[Index].Weight);
		TestEqual(FString::Printf(TEXT("which is the voidlings' weight too, group %d"), Index), TheVoids.Last().Weight,
				  Demonic[Index].Weight);
		Given += bTheHellhounds ? 1 : 0;
	}
	TestEqual(TEXT("CONTROL: exactly one group was the Hellhound's to give"), Given, 1);
	TestEqual(TEXT("the one more is of voidlings"), static_cast<int32>(TheVoids.Last().Creature),
			  static_cast<int32>(ECataclysmDungeonCreature::Voidling));
	TestEqual(TEXT("three together"), TheVoids.Last().Count, 3);

	// WHAT TWENTY FLOORS HOLD, each populated for a dungeon nobody sent and for one the Void sent.
	struct FRiftDuelistFloorsHeld
	{
		int32 Creatures = 0;
		int32 Hellhounds = 0;
		int32 Succubi = 0;
		int32 RiftDuelists = 0;
		int32 Voidlings = 0;

		void Add(const FCataclysmFloorPopulation& Floor)
		{
			Creatures += Floor.Enemies.Num();
			Hellhounds += Floor.HowMany(ECataclysmDungeonCreature::Hellhound);
			Succubi += Floor.HowMany(ECataclysmDungeonCreature::Succubus);
			RiftDuelists += Floor.HowMany(ECataclysmDungeonCreature::RiftDuelist);
			Voidlings += Floor.HowMany(ECataclysmDungeonCreature::Voidling);
		}
	};
	FCataclysmFloorBrief ByNobody;
	FCataclysmFloorBrief ByTheVoid;
	ByTheVoid.Cataclysm = ECataclysmType::Void;
	FRiftDuelistFloorsHeld Nobodys;
	FRiftDuelistFloorsHeld Voids;
	int32 Floors = 0;
	int32 GroupsOfThree = 0;
	int32 GroupsOfMore = 0;
	for (int32 Seed = 11; Seed < 31; ++Seed)
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = Seed;
		Request.FloorNumber = 2;
		Request.Layout = ECataclysmFloorLayout::Halls;
		const FCataclysmFloorPlan Plan = FCataclysmFloorGenerator::Generate(Request);
		if (!Plan.IsBuilt())
		{
			continue;
		}
		++Floors;
		Nobodys.Add(FCataclysmFloorPopulator::Populate(Plan, 1.0f, ByNobody));
		const FCataclysmFloorPopulation Ours = FCataclysmFloorPopulator::Populate(Plan, 1.0f, ByTheVoid);
		Voids.Add(Ours);
		TMap<int32, int32> VoidlingsInGroup;
		for (const FCataclysmEnemyPlacement& Enemy : Ours.Enemies)
		{
			if (Enemy.Creature == ECataclysmDungeonCreature::Voidling)
			{
				++VoidlingsInGroup.FindOrAdd(Enemy.Pack);
			}
		}
		for (const TPair<int32, int32>& Group : VoidlingsInGroup)
		{
			GroupsOfThree += Group.Value == 3 ? 1 : 0;
			GroupsOfMore += Group.Value > 3 ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("VOID FLOORS: %d floors hold %d creatures, %d Rift Duelists, %d voidlings (%d groups of "
								 "three) and %d Succubi; sent by nobody they hold %d creatures, %d Hellhounds and %d Succubi"),
							Floors, Voids.Creatures, Voids.RiftDuelists, Voids.Voidlings, GroupsOfThree, Voids.Succubi,
							Nobodys.Creatures, Nobodys.Hellhounds, Nobodys.Succubi));
	if (!TestTrue(TEXT("CONTROL: the floors were built"), Floors > 0)
		|| !TestTrue(TEXT("CONTROL: sent by nobody they hold Hellhounds"), Nobodys.Hellhounds > 0)
		|| !TestTrue(TEXT("CONTROL: and Succubi"), Nobodys.Succubi > 0))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: and no Rift Duelist"), Nobodys.RiftDuelists, 0);
	TestEqual(TEXT("CONTROL: nor a voidling"), Nobodys.Voidlings, 0);
	TestTrue(TEXT("sent by the Void they hold Rift Duelists"), Voids.RiftDuelists > 0);
	TestEqual(TEXT("and no Hellhound"), Voids.Hellhounds, 0);
	TestEqual(TEXT("nor a Succubus, whose place the Angler has since 2026-12-23"), Voids.Succubi, 0);
	TestTrue(TEXT("and voidlings, three together"), GroupsOfThree > 0);
	TestEqual(TEXT("never more than three"), GroupsOfMore, 0);
	return true;
}

// ===================================================================================================================
// Running round to its target's side
// ===================================================================================================================

/**
 * "CIRCLES TO YOUR SIDE". Five metres in front of its target and ten degrees to one side, it runs round on that side, 4 m
 * out, for four thinking passes, and is then past 70 degrees: it turns to its target and begins its Twin Cut. On the
 * other side it does the same the other way.
 *
 * AND WHAT DOES NOT CIRCLE: the same start straight in front of a target that holds it (Nowhere to Run), which attacks
 * from where it is held; and one that is silenced, which has no attack to circle for and walks straight in. A target with
 * its back to it is every other test's.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistCirclesTest,
	"Cataclysm.VoidDungeon.TheRiftDuelistRunsRoundToItsTargetsNearerSideAndAttacksFromThere")
{
	using namespace CataclysmRiftDuelistTest;
	for (const float Side : {1.0f, -1.0f})
	{
		const TCHAR* Named = Side > 0.0f ? TEXT("its target's right") : TEXT("its target's left");
		// THE TARGET STANDS AT THE ORIGIN AND FACES +X THROUGHOUT.
		FRiftDuelistFight Fight(FVector::ZeroVector, /*TargetYaw=*/0.0f,
								FRotator(0.0, 10.0 * Side, 0.0).Vector() * 500.0);
		if (!TestTrue(TEXT("a world, a Rift Duelist with a brain, and a target"), Fight.IsWhole()))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("it begins 10 degrees toward %s"), Named),
				  Duelist_t::DegreesRound(*Fight.Target, Fight.Duelist->GetActorLocation()), 10.0f * Side, 0.01f);

		double Nearest = 500.0;
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			CheckRiftDuelistDid(*this, FString::Printf(TEXT("toward %s, pass %d: it runs round"), Named, Pass),
								RiftDuelistPassByHand(Fight), ECataclysmBrainAction::Circling);
			TestEqual(FString::Printf(TEXT("toward %s, pass %d: to a place 4 m from its target"), Named, Pass),
					  static_cast<float>(FVector::Dist2D(Fight.Brain->LastCirclePlace, Fight.Target->GetActorLocation())),
					  400.0f, 0.1f);
			TestEqual(FString::Printf(TEXT("toward %s, pass %d: on the side it was nearer to"), Named, Pass),
					  Fight.Duelist->CircleSide, Side);
			if (Pass == 0)
			{
				TestEqual(FString::Printf(TEXT("toward %s: the first 40 degrees further round than it stood"), Named),
						  Duelist_t::DegreesRound(*Fight.Target, Fight.Brain->LastCirclePlace), 50.0f * Side, 0.01f);
			}
			TestFalse(FString::Printf(TEXT("toward %s, pass %d: with nothing marked"), Named, Pass),
					  Fight.Circle().IsValid());
			Nearest = FMath::Min(Nearest, FVector::Dist2D(Fight.Duelist->GetActorLocation(),
														  Fight.Target->GetActorLocation()));
		}
		const float Round = Duelist_t::DegreesRound(*Fight.Target, Fight.Duelist->GetActorLocation());
		TestTrue(FString::Printf(TEXT("a second later it is %.1f degrees round, at %s"), Round, Named),
				 Round * Side >= 70.0f && Round * Side <= 90.0f);
		TestTrue(FString::Printf(TEXT("having come no nearer than 3.5 m (%.0f cm)"), Nearest), Nearest >= 350.0);
		CheckRiftDuelistDid(*this, FString::Printf(TEXT("at %s it turns to them"), Named), RiftDuelistPassByHand(Fight),
							ECataclysmBrainAction::Turning);
		CheckRiftDuelistDid(*this, FString::Printf(TEXT("and from %s it begins its Twin Cut"), Named),
							RiftDuelistPassByHand(Fight), ECataclysmBrainAction::WindingUp);
		TestTrue(FString::Printf(TEXT("whose circle is on the floor, from %s"), Named), Fight.Circle().IsValid());
	}

	// HELD WHERE IT STANDS, 3.5 m IN FRONT: every place 4 m out is further from its holder, so it attacks from there.
	for (const bool bHeld : {false, true})
	{
		FRiftDuelistFight Fight(FVector::ZeroVector, /*TargetYaw=*/0.0f, FVector(350.0, 0.0, 0.0));
		if (!TestTrue(TEXT("a fight at 3.5 m"), Fight.IsWhole()))
		{
			return false;
		}
		if (bHeld)
		{
			Fight.Duelist->NoteHeldBy(Fight.Target, /*UntilSeconds=*/100.0f, /*RadiusCm=*/500.0f);
		}
		CheckRiftDuelistDid(*this,
							bHeld ? TEXT("held there by its target it begins its Twin Cut at once")
								  : TEXT("CONTROL: 3.5 m straight in front of its target it runs round"),
							Fight.Brain->Think(),
							bHeld ? ECataclysmBrainAction::WindingUp : ECataclysmBrainAction::Circling);
	}

	// SILENCED, IT HAS NO ATTACK TO RUN ROUND FOR.
	{
		FRiftDuelistFight Fight(FVector::ZeroVector, /*TargetYaw=*/0.0f, FVector(500.0, 0.0, 0.0));
		if (!TestTrue(TEXT("one more fight"), Fight.IsWhole())
			|| !TestTrue(TEXT("it is silenced"), UCataclysmSilence::ApplySilence(Fight.Target, Fight.Duelist, 5.0f)))
		{
			return false;
		}
		CheckRiftDuelistDid(*this, TEXT("silenced, 5 m in front of its target, it walks straight in"), Fight.Brain->Think(),
							ECataclysmBrainAction::Chasing);
	}
	return true;
}

/**
 * A PLAYER WHO KEEPS TURNING TO IT IS NOT LEFT ALONE. It never gets round to the side of a target that faces it at every
 * pass, so 2.0 s after it began it attacks from in front. AND THE 2 SECONDS ARE COUNTED ONCE: a target that steps out of
 * its 6 m for one pass and comes back does not begin them again.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistCirclesNoLongerThanTwoSecondsTest,
	"Cataclysm.VoidDungeon.ATargetThatKeepsTurningToTheRiftDuelistIsAttackedFromInFrontAfterTwoSeconds")
{
	using namespace CataclysmRiftDuelistTest;
	// THE PASS, IF ANY, FOR WHICH THE TARGET STANDS 8 m OFF.
	for (const int32 AwayAtPass : {-1, 4})
	{
		const TCHAR* Which = AwayAtPass < 0 ? TEXT("a target that stays") : TEXT("a target that steps out and back");
		FRiftDuelistFight Fight(FVector::ZeroVector, /*TargetYaw=*/0.0f, FVector(500.0, 0.0, 0.0));
		if (!TestTrue(TEXT("a world, a Rift Duelist with a brain, and a target"), Fight.IsWhole()))
		{
			return false;
		}
		const auto TurnsToIt = [&Fight](const FVector& From)
		{
			const FVector Toward = Fight.Duelist->GetActorLocation() - From;
			Fight.Target->SetActorLocationAndRotation(From, FRotator(0.0, Toward.Rotation().Yaw, 0.0));
		};
		for (int32 Pass = 0; Pass < 8; ++Pass)
		{
			if (Pass == AwayAtPass)
			{
				const FVector Off = Fight.Duelist->GetActorLocation()
					- Fight.Duelist->GetActorLocation().GetSafeNormal2D() * 800.0;
				TurnsToIt(Off);
				CheckRiftDuelistDid(*this, FString::Printf(TEXT("%s, pass %d: 8 m off, it is chased"), Which, Pass),
									RiftDuelistPassByHand(Fight), ECataclysmBrainAction::Chasing);
				continue;
			}
			TurnsToIt(FVector::ZeroVector);
			CheckRiftDuelistDid(*this, FString::Printf(TEXT("%s, pass %d: it still runs round"), Which, Pass),
								RiftDuelistPassByHand(Fight), ECataclysmBrainAction::Circling);
		}
		TurnsToIt(FVector::ZeroVector);
		TestEqual(FString::Printf(TEXT("%s: 2 seconds have passed since it began"), Which), Fight.Now(), 2.0f, 0.001f);
		TestTrue(FString::Printf(TEXT("%s: CONTROL: and it is still in front of it"), Which),
				 FMath::Abs(Duelist_t::DegreesRound(*Fight.Target, Fight.Duelist->GetActorLocation())) < 1.0f);
		CheckRiftDuelistDid(*this, FString::Printf(TEXT("%s: it turns to them"), Which), RiftDuelistPassByHand(Fight),
							ECataclysmBrainAction::Turning);
		TurnsToIt(FVector::ZeroVector);
		CheckRiftDuelistDid(*this, FString::Printf(TEXT("%s: and begins its Twin Cut from in front"), Which),
							RiftDuelistPassByHand(Fight), ECataclysmBrainAction::WindingUp);
	}
	return true;
}

// ===================================================================================================================
// Twin Cut
// ===================================================================================================================

/**
 * "ROLLS IN". The circle is marked where its target stood as the wind-up began, 2 m in radius, by the Rift Duelist and not
 * by its brain. The body leaves at 0.15 s and is 1 m short of the circle's middle by 0.75 s, and whoever it passes takes
 * nothing, not even a blow of nought: the charge counts nobody. A target that walks out of the circle in time is not cut
 * and the circle does not follow it.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistRollTest,
	"Cataclysm.VoidDungeon.TwinCutMarksWhereItsTargetStoodAndTheRollThereHarmsNobody")
{
	using namespace CataclysmRiftDuelistTest;
	FRiftDuelistFight Fight;
	if (!BeginsItsTwinCut(*this, Fight))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmTelegraphMarker> Circle = Fight.Circle();
	const FVector Stood = Fight.Target->GetActorLocation();
	TestEqual(TEXT("the circle is 2 m in radius"), Circle->RadiusCm, 200.0f, 0.01f);
	TestFalse(TEXT("and not a lane"), Circle->IsLane());
	TestEqual(TEXT("drawn for the wind-up and a thinking pass"), Circle->WindUpSeconds, 0.9714f + 0.25f, 0.001f);
	TestTrue(TEXT("where its target stands"), FVector::Dist2D(Circle->GetActorLocation(), Stood) < 1.0);
	TestFalse(TEXT("and its brain has drawn none"), Fight.Brain->WindUpMarker.IsValid());

	// SOMEBODY STANDS ON THE WAY, OUT OF THE CIRCLE, put there once the attack has begun: nearer, it would be the target.
	ACataclysmEnemyCharacter* Bystander = RiftDuelistTestTarget(Fight.World, FVector(200.0, 40.0, 0.0));
	if (!TestNotNull(TEXT("somebody on the way"), Bystander))
	{
		return false;
	}
	const float BystandersHealth = RiftDuelistTestHealthOf(Bystander);
	const float TargetsHealth = RiftDuelistTestHealthOf(Fight.Target);

	Fight.RunToSecond(0.13f);
	TestEqual(TEXT("at 0.13 s it has not left the ground it stood on"), static_cast<float>(Fight.Duelist->GetActorLocation().X),
			  0.0f, 0.01f);
	Fight.RunToSecond(0.3f);
	TestTrue(TEXT("at 0.3 s it is rolling"), Fight.Duelist->IsCharging());
	Fight.Target->SetActorLocation(FVector(500.0, 700.0, 0.0));

	Fight.RunToSecond(0.75f);
	TestFalse(TEXT("by 0.75 s it has stopped"), Fight.Duelist->IsCharging());
	TestEqual(TEXT("a metre short of the circle's middle"), static_cast<float>(Fight.Duelist->GetActorLocation().X), 400.0f,
			  1.0f);
	TestEqual(TEXT("on a straight line"), static_cast<float>(Fight.Duelist->GetActorLocation().Y), 0.0f, 1.0f);
	TestEqual(TEXT("4 metres rolled"), Fight.Duelist->ChargeTravelledCm, 400.0f, 1.0f);
	TestEqual(TEXT("and nobody touched"), Fight.Duelist->ChargeHitCount, 0);
	TestEqual(TEXT("who stood on the way has all their health"), RiftDuelistTestHealthOf(Bystander), BystandersHealth);
	TestTrue(TEXT("the circle is where it was, not where its target went"),
			 Circle.IsValid() && FVector::Dist2D(Circle->GetActorLocation(), Stood) < 1.0);

	TestTrue(TEXT("the attack runs to its end"),
			 Fight.RunUntil([&Fight] { return Fight.Duelist->TwinCut == ERiftDuelistTwinCut::None; }));
	TestEqual(TEXT("its first cut caught nobody"), Fight.Duelist->FirstCutCaught, 0);
	TestEqual(TEXT("nor its second"), Fight.Duelist->SecondCutCaught, 0);
	TestEqual(TEXT("its target walked out of it unharmed"), RiftDuelistTestHealthOf(Fight.Target), TargetsHealth);
	TestEqual(TEXT("and so did who stood on the way"), RiftDuelistTestHealthOf(Bystander), BystandersHealth);
	return true;
}

/**
 * "AND STRIKES TWICE". As the wind-up ends it cuts everything in the circle for 60% of its damage, and half a second later
 * again: who stays takes two equal blows, who steps out after the first takes one, who stood outside takes none. The
 * circle is drawn anew at the first cut, for the half second to the second, and gone at that one. Then it stands for half
 * a second, starting nothing, and its Twin Cut is spent: with a target 5 m in front of it, facing it, it walks in rather
 * than running round.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistTwinCutTest,
	"Cataclysm.VoidDungeon.TwinCutCutsItsCircleTwiceHalfASecondApartAndThenTheRiftDuelistStands")
{
	using namespace CataclysmRiftDuelistTest;
	FRiftDuelistFight Fight;
	if (!Fight.IsWhole())
	{
		return TestTrue(TEXT("a world, a Rift Duelist with a brain, and a target"), false);
	}
	// BOTH FURTHER FROM IT THAN ITS TARGET, so neither is chosen: one 1 m from the circle's middle, one 3 m from it.
	ACataclysmEnemyCharacter* StepsOut = RiftDuelistTestTarget(Fight.World, FVector(600.0, 0.0, 0.0));
	ACataclysmEnemyCharacter* Outside = RiftDuelistTestTarget(Fight.World, FVector(500.0, 300.0, 0.0));
	if (!TestNotNull(TEXT("one who will step out"), StepsOut) || !TestNotNull(TEXT("one outside"), Outside)
		|| !BeginsItsTwinCut(*this, Fight))
	{
		return false;
	}
	const float Whole = RiftDuelistTestHealthOf(Fight.Target);
	const TWeakObjectPtr<ACataclysmTelegraphMarker> First = Fight.Circle();
	const float FrameAndABit = RiftDuelistTestFrameSeconds + 0.002f;

	// THE FIRST CUT.
	TestTrue(TEXT("the first cut comes"), Fight.RunUntil([&Fight] { return Fight.Duelist->FirstCutCaught >= 0; }));
	const float FirstAt = Fight.Now();
	TestTrue(FString::Printf(TEXT("as the wind-up ends (%.3f s)"), FirstAt),
			 FirstAt >= 0.9714f - 0.002f && FirstAt <= 0.9714f + FrameAndABit);
	TestEqual(TEXT("and catches the two in the circle"), Fight.Duelist->FirstCutCaught, 2);
	const float Blow = Whole - RiftDuelistTestHealthOf(Fight.Target);
	TestTrue(FString::Printf(TEXT("its target loses health (%.2f)"), Blow), Blow > 0.0f);
	TestEqual(TEXT("and the other as much"), Whole - RiftDuelistTestHealthOf(StepsOut), Blow, 0.01f);
	TestEqual(TEXT("who stands outside loses none"), RiftDuelistTestHealthOf(Outside), Whole);
	TestFalse(TEXT("the first circle is gone"), First.IsValid());
	const TWeakObjectPtr<ACataclysmTelegraphMarker> Second = Fight.Circle();
	if (!TestTrue(TEXT("and another is marked"), Second.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("of the same radius"), Second->RadiusCm, 200.0f, 0.01f);
	TestTrue(TEXT("in the same place"), FVector::Dist2D(Second->GetActorLocation(), FVector(500.0, 0.0, 0.0)) < 1.0);
	TestEqual(TEXT("for the half second to the next cut and a thinking pass"), Second->WindUpSeconds, 0.75f, 0.001f);
	CheckTwinCutHasGotTo(*this, TEXT("the second cut is coming"), *Fight.Duelist, ERiftDuelistTwinCut::SecondCutComing);
	const FVector CutsFrom = Fight.Duelist->GetActorLocation();

	// THE SECOND, WITH ONE OF THEM GONE FROM THE CIRCLE.
	StepsOut->SetActorLocation(FVector(600.0, 2000.0, 0.0));
	TestTrue(TEXT("the second cut comes"), Fight.RunUntil([&Fight] { return Fight.Duelist->SecondCutCaught >= 0; }));
	const float SecondAt = Fight.Now();
	TestTrue(FString::Printf(TEXT("half a second after the first (%.3f s)"), SecondAt - FirstAt),
			 SecondAt - FirstAt >= 0.5f - 0.002f && SecondAt - FirstAt <= 0.5f + FrameAndABit);
	TestEqual(TEXT("and catches the one who stayed"), Fight.Duelist->SecondCutCaught, 1);
	TestEqual(TEXT("for the same again"), Whole - RiftDuelistTestHealthOf(Fight.Target), 2.0f * Blow, 0.02f);
	TestEqual(TEXT("who stepped out took one"), Whole - RiftDuelistTestHealthOf(StepsOut), Blow, 0.01f);
	TestEqual(TEXT("who stood outside took none"), RiftDuelistTestHealthOf(Outside), Whole);
	TestFalse(TEXT("the second circle is gone"), Second.IsValid());
	TestEqual(TEXT("and no other is marked"), Fight.Duelist->OwnMarkers.Num(), 0);

	// AND THEN IT STANDS.
	CheckTwinCutHasGotTo(*this, TEXT("it stands"), *Fight.Duelist, ERiftDuelistTwinCut::Standing);
	CheckRiftDuelistDid(*this, TEXT("and its brain starts nothing"), Fight.Brain->Think(), ECataclysmBrainAction::Idle);
	// FOR WHAT IT DOES NEXT: its target 5 m in front of it and facing it, the others far off.
	Outside->SetActorLocation(FVector(500.0, 5000.0, 0.0));
	StepsOut->SetActorLocation(FVector(600.0, 5000.0, 0.0));
	Fight.Target->SetActorLocationAndRotation(CutsFrom + FVector(500.0, 0.0, 0.0), FRotator(0.0, 180.0, 0.0));
	TestTrue(TEXT("until it is done"),
			 Fight.RunUntil([&Fight] { return Fight.Duelist->TwinCut == ERiftDuelistTwinCut::None; }));
	const float Stood = Fight.Now() - SecondAt;
	TestTrue(FString::Printf(TEXT("half a second later (%.3f s)"), Stood),
			 Stood >= 0.5f - RiftDuelistTestFrameSeconds - 0.002f && Stood <= 0.5f + FrameAndABit);
	TestTrue(TEXT("where it cut from"), FVector::Dist2D(Fight.Duelist->GetActorLocation(), CutsFrom) < 1.0);

	// SPENT, IT IS NOTHING TO RUN ROUND FOR.
	TestFalse(TEXT("its Twin Cut cools down"), Fight.Brain->IsAbilityReady(Duelist_t::TwinCutAbility));
	CheckRiftDuelistDid(*this, TEXT("so it walks straight in at a target that faces it"), Fight.Brain->Think(),
						ECataclysmBrainAction::Chasing);

	// EACH CUT IS 60% OF ITS DAMAGE: a blow of 100% with the same tags takes a target's health by that much more.
	const float BeforeTheWhole = RiftDuelistTestHealthOf(Outside);
	UCataclysmSkillEffects::ApplyHit(Fight.Duelist, Outside, 100.0f,
									 UCataclysmSkillShapes::TagsFromCell(Duelist_t::TwinCutTags));
	const float WholeBlow = BeforeTheWhole - RiftDuelistTestHealthOf(Outside);
	TestEqual(FString::Printf(TEXT("a cut is 60%% of its damage (%.2f of %.2f)"), Blow, WholeBlow), Blow, 0.6f * WholeBlow,
			  0.01f);
	return true;
}

// ===================================================================================================================
// What stops it
// ===================================================================================================================

/**
 * A STUN, AND FEAR, END IT IN THE NEXT FRAME, not at its brain's next pass up to a quarter of a second later: stunned
 * before it has set off, it does not roll and nothing is cut; feared while it rolls, it stops there; stunned between its
 * cuts, the second never comes. The circle goes each time.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistStunTest,
	"Cataclysm.VoidDungeon.AStunEndsTwinCutAndItsCircleBeforeTheFirstCutAndBetweenTheTwo")
{
	using namespace CataclysmRiftDuelistTest;

	// BEFORE IT SETS OFF, AT 0.1 s, WHICH IS BETWEEN TWO OF ITS BRAIN'S PASSES.
	{
		FRiftDuelistFight Fight;
		if (!BeginsItsTwinCut(*this, Fight))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Circle = Fight.Circle();
		const float Whole = RiftDuelistTestHealthOf(Fight.Target);
		Fight.RunToSecond(0.1f);
		TestTrue(TEXT("CONTROL: at 0.1 s its circle is there"), Circle.IsValid());
		TestTrue(TEXT("it is stunned"), UCataclysmSkillEffects::ApplyStun(Fight.Target, Fight.Duelist, 5.0f, 0.0f,
																		  /*bStunIsDesigned=*/true));
		Fight.Frame();
		CheckTwinCutHasGotTo(*this, TEXT("stunned before it rolls, a frame later its Twin Cut is over"), *Fight.Duelist,
							 ERiftDuelistTwinCut::None);
		TestEqual(TEXT("and its brain winds nothing up"), Fight.Brain->WindingUpAbility, -1);
		TestFalse(TEXT("and its circle is gone"), Circle.IsValid());
		Fight.RunToSecond(1.6f);
		TestEqual(TEXT("it has not moved"), static_cast<float>(Fight.Duelist->GetActorLocation().Size2D()), 0.0f, 0.01f);
		TestEqual(TEXT("it has cut nothing"), Fight.Duelist->FirstCutCaught, -1);
		TestEqual(TEXT("and its target is unharmed"), RiftDuelistTestHealthOf(Fight.Target), Whole);
		TestTrue(TEXT("the attack it never made is not spent"), Fight.Brain->IsAbilityReady(Duelist_t::TwinCutAbility));
	}

	// FEARED AS IT ROLLS.
	{
		FRiftDuelistFight Fight;
		if (!BeginsItsTwinCut(*this, Fight))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Circle = Fight.Circle();
		const float Whole = RiftDuelistTestHealthOf(Fight.Target);
		Fight.RunToSecond(0.4f);
		TestTrue(TEXT("CONTROL: at 0.4 s it is rolling"), Fight.Duelist->IsCharging());
		TestTrue(TEXT("it is feared"),
				 UCataclysmFear::ApplyFear(Fight.Target, Fight.Duelist, 5.0f, Fight.Target->GetActorLocation()));
		Fight.Frame();
		const FVector Stopped = Fight.Duelist->GetActorLocation();
		TestFalse(TEXT("feared as it rolls, a frame later it rolls no more"), Fight.Duelist->IsCharging());
		CheckTwinCutHasGotTo(*this, TEXT("its Twin Cut is over"), *Fight.Duelist, ERiftDuelistTwinCut::None);
		TestFalse(TEXT("and its circle is gone"), Circle.IsValid());
		Fight.RunToSecond(1.6f);
		TestTrue(TEXT("it has come no further"), FVector::Dist2D(Fight.Duelist->GetActorLocation(), Stopped) < 1.0);
		TestEqual(TEXT("and cut nothing"), Fight.Duelist->FirstCutCaught, -1);
		TestEqual(TEXT("its target unharmed"), RiftDuelistTestHealthOf(Fight.Target), Whole);
	}

	// BETWEEN ITS CUTS.
	{
		FRiftDuelistFight Fight;
		if (!BeginsItsTwinCut(*this, Fight)
			|| !TestTrue(TEXT("the first cut comes"), Fight.RunUntil([&Fight] { return Fight.Duelist->FirstCutCaught >= 0; })))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Circle = Fight.Circle();
		const float AfterTheFirst = RiftDuelistTestHealthOf(Fight.Target);
		TestTrue(TEXT("CONTROL: the second circle is there"), Circle.IsValid());
		TestTrue(TEXT("it is stunned"), UCataclysmSkillEffects::ApplyStun(Fight.Target, Fight.Duelist, 5.0f, 0.0f,
																		  /*bStunIsDesigned=*/true));
		Fight.Frame();
		CheckTwinCutHasGotTo(*this, TEXT("stunned between its cuts, a frame later its Twin Cut is over"), *Fight.Duelist,
							 ERiftDuelistTwinCut::None);
		TestFalse(TEXT("and the second circle is gone"), Circle.IsValid());
		Fight.RunToSecond(2.5f);
		TestEqual(TEXT("the second cut never came"), Fight.Duelist->SecondCutCaught, -1);
		TestEqual(TEXT("and its target took one blow"), RiftDuelistTestHealthOf(Fight.Target), AfterTheFirst);
	}
	return true;
}

/**
 * A PIN STOPS THE ROLL AND NOT THE WIND-UP, so its swords come down where it stands, which is outside its circle: they cut
 * nothing, first or second, and the circle goes. Pinned before it begins, it begins nothing: it would mark a circle it
 * could not reach. And moved out of its circle between its two cuts, as a shove or a pull moves it, it makes no second.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistPinTest,
	"Cataclysm.VoidDungeon.ARiftDuelistPinnedPartWayCutsNothingAndTakesItsCircleAway")
{
	using namespace CataclysmRiftDuelistTest;
	{
		FRiftDuelistFight Fight;
		if (!BeginsItsTwinCut(*this, Fight))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Circle = Fight.Circle();
		const float Whole = RiftDuelistTestHealthOf(Fight.Target);
		Fight.RunToSecond(0.3f);
		TestTrue(TEXT("CONTROL: at 0.3 s it is rolling"), Fight.Duelist->IsCharging());
		TestTrue(TEXT("it is pinned there"), UCataclysmSkillEffects::ApplyPin(Fight.Target, Fight.Duelist, 5.0f));
		const FVector Pinned = Fight.Duelist->GetActorLocation();
		TestTrue(FString::Printf(TEXT("CONTROL: outside its circle (%.0f cm from the middle)"),
								 FVector::Dist2D(Pinned, Fight.Duelist->TwinCutCentre)),
				 FVector::Dist2D(Pinned, Fight.Duelist->TwinCutCentre) > 200.0);

		Fight.RunToSecond(0.9f);
		TestTrue(TEXT("it goes no further"), FVector::Dist2D(Fight.Duelist->GetActorLocation(), Pinned) < 1.0);
		TestTrue(TEXT("and still winds up, its circle marked"), Circle.IsValid());
		Fight.RunToSecond(1.05f);
		CheckTwinCutHasGotTo(*this, TEXT("as the wind-up ends its Twin Cut is over"), *Fight.Duelist,
							 ERiftDuelistTwinCut::None);
		TestFalse(TEXT("and its circle is gone"), Circle.IsValid());
		Fight.RunToSecond(2.5f);
		TestEqual(TEXT("there was no first cut"), Fight.Duelist->FirstCutCaught, -1);
		TestEqual(TEXT("and no second"), Fight.Duelist->SecondCutCaught, -1);
		TestEqual(TEXT("its target is unharmed"), RiftDuelistTestHealthOf(Fight.Target), Whole);
	}
	{
		FRiftDuelistFight Fight;
		if (!TestTrue(TEXT("one more fight"), Fight.IsWhole())
			|| !TestTrue(TEXT("pinned before it begins"),
						 UCataclysmSkillEffects::ApplyPin(Fight.Target, Fight.Duelist, 5.0f)))
		{
			return false;
		}
		CheckRiftDuelistDid(*this, TEXT("5 m from its target it stands where it is held"), Fight.Brain->Think(),
							ECataclysmBrainAction::Pinned);
		TestEqual(TEXT("winding nothing up"), Fight.Brain->WindingUpAbility, -1);
		TestEqual(TEXT("and marking nothing"), Fight.Duelist->OwnMarkers.Num(), 0);
	}
	{
		FRiftDuelistFight Fight;
		if (!BeginsItsTwinCut(*this, Fight)
			|| !TestTrue(TEXT("the first cut comes"), Fight.RunUntil([&Fight] { return Fight.Duelist->FirstCutCaught >= 0; })))
		{
			return false;
		}
		const float AfterTheFirst = RiftDuelistTestHealthOf(Fight.Target);
		Fight.Duelist->SetActorLocation(FVector(100.0, 0.0, 0.0));
		Fight.RunToSecond(2.5f);
		TestEqual(TEXT("moved out of its circle between its cuts, it makes no second"), Fight.Duelist->SecondCutCaught, -1);
		TestEqual(TEXT("and its target took one blow"), RiftDuelistTestHealthOf(Fight.Target), AfterTheFirst);
	}
	return true;
}

/**
 * ITS DEATH TAKES ITS CIRCLE WITH IT, IN THE SAME CALL. A death switches a creature's own frame off, so nothing that runs
 * there could: part way through the roll and between its cuts, the circle is gone, the body stops and no cut comes. The
 * project owner asked this of the Psyker on 2026-12-06: the area "should go away if the boss is dead" (issue #3199).
 *
 * AND THE SAME FOR WAR'S DIVER, whose dive marks its own landing through the same shared class.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistDeathTest,
	"Cataclysm.VoidDungeon.TheRiftDuelistsDeathEndsItsTwinCut")
{
	using namespace CataclysmRiftDuelistTest;
	for (const bool bBetweenItsCuts : {false, true})
	{
		const TCHAR* When = bBetweenItsCuts ? TEXT("between its cuts") : TEXT("as it rolls");
		FRiftDuelistFight Fight;
		if (!BeginsItsTwinCut(*this, Fight))
		{
			return false;
		}
		if (bBetweenItsCuts)
		{
			TestTrue(TEXT("the first cut comes"), Fight.RunUntil([&Fight] { return Fight.Duelist->FirstCutCaught >= 0; }));
		}
		else
		{
			Fight.RunToSecond(0.4f);
			TestTrue(TEXT("CONTROL: at 0.4 s it is rolling"), Fight.Duelist->IsCharging());
		}
		const TWeakObjectPtr<ACataclysmTelegraphMarker> Circle = Fight.Circle();
		const float Then = RiftDuelistTestHealthOf(Fight.Target);
		const FVector DiedAt = Fight.Duelist->GetActorLocation();
		TestTrue(FString::Printf(TEXT("CONTROL: alive %s, its circle is there"), When), Circle.IsValid());

		Fight.Duelist->HandleDeath();
		TestTrue(FString::Printf(TEXT("killed %s, it is dead"), When), UCataclysmSkillEffects::IsDead(Fight.Duelist));
		TestFalse(FString::Printf(TEXT("and with no frame passed its circle is gone, %s"), When), Circle.IsValid());
		CheckTwinCutHasGotTo(*this, FString::Printf(TEXT("its Twin Cut is over, %s"), When), *Fight.Duelist,
							 ERiftDuelistTwinCut::None);
		TestFalse(FString::Printf(TEXT("CONTROL: its own frame is switched off, %s"), When),
				  Fight.Duelist->IsActorTickEnabled());

		Fight.RunToSecond(Fight.Now() + 2.0f);
		TestTrue(FString::Printf(TEXT("two seconds later it lies where it died, %s"), When),
				 FVector::Dist2D(Fight.Duelist->GetActorLocation(), DiedAt) < 1.0);
		TestEqual(FString::Printf(TEXT("and no cut came after its death, %s"), When), RiftDuelistTestHealthOf(Fight.Target),
				  Then);
		TestEqual(FString::Printf(TEXT("no second cut, %s"), When), Fight.Duelist->SecondCutCaught, -1);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world for the Diver"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmDiverCharacter* Diver = World->SpawnActor<ACataclysmDiverCharacter>(
		ACataclysmDiverCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	ACataclysmEnemyCharacter* Below = RiftDuelistTestTarget(World, FVector(700.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("a Diver"), Diver) || !TestNotNull(TEXT("and whom it dives at"), Below))
	{
		return false;
	}
	Diver->BeginEnemyAbilityWindUp(ACataclysmDiverCharacter::DiveAbility, Below);
	if (!TestEqual(TEXT("its dive marks where it will land"), Diver->OwnMarkers.Num(), 1))
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmTelegraphMarker> Landing = Diver->OwnMarkers[0];
	TestTrue(TEXT("CONTROL: the mark is there while it lives"), Landing.IsValid());
	Diver->HandleDeath();
	TestFalse(TEXT("and gone as it dies"), Landing.IsValid());
	return true;
}

/**
 * AN ECHO OF A DEAD ONE (the dungeon modifier Echoes of the Past) makes this attack with no wind-up, standing at its reach
 * of the player: it cuts round its target's feet at once, marks that circle, and cuts it again half a second later. One
 * with nobody within its swords' circle cuts nothing.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistEchoTest,
	"Cataclysm.VoidDungeon.AnEchosTwinCutWithNoWindUpCutsRoundItsTargetsFeetTwice")
{
	using namespace CataclysmRiftDuelistTest;
	{
		FRiftDuelistFight Fight(FVector(100.0, 0.0, 0.0));
		if (!TestTrue(TEXT("a world, a Rift Duelist with a brain, and a target"), Fight.IsWhole()))
		{
			return false;
		}
		const float Whole = RiftDuelistTestHealthOf(Fight.Target);
		Fight.Duelist->UseEnemyAbility(Duelist_t::TwinCutAbility, Fight.Target, Fight.Target->GetActorLocation());
		TestEqual(TEXT("with no wind-up, its first cut lands at once"), Fight.Duelist->FirstCutCaught, 1);
		const float Blow = Whole - RiftDuelistTestHealthOf(Fight.Target);
		TestTrue(FString::Printf(TEXT("and takes health (%.2f)"), Blow), Blow > 0.0f);
		TestTrue(TEXT("round its target's feet"),
				 FVector::Dist2D(Fight.Duelist->TwinCutCentre, Fight.Target->GetActorLocation()) < 1.0);
		TestTrue(TEXT("where the circle of the second is marked"), Fight.Circle().IsValid());
		TestTrue(TEXT("the second cut comes"), Fight.RunUntil([&Fight] { return Fight.Duelist->SecondCutCaught >= 0; }));
		TestTrue(FString::Printf(TEXT("half a second later (%.3f s)"), Fight.Now()),
				 Fight.Now() >= 0.5f - 0.002f && Fight.Now() <= 0.5f + RiftDuelistTestFrameSeconds + 0.002f);
		TestEqual(TEXT("and catches its target again"), Fight.Duelist->SecondCutCaught, 1);
		TestEqual(TEXT("for as much"), Whole - RiftDuelistTestHealthOf(Fight.Target), 2.0f * Blow, 0.02f);
	}
	{
		FRiftDuelistFight Far;
		if (!TestTrue(TEXT("one more fight"), Far.IsWhole()))
		{
			return false;
		}
		const float Whole = RiftDuelistTestHealthOf(Far.Target);
		Far.Duelist->UseEnemyAbility(Duelist_t::TwinCutAbility, Far.Target, Far.Target->GetActorLocation());
		CheckTwinCutHasGotTo(*this, TEXT("5 m from its target, with no wind-up to roll in, nothing begins"), *Far.Duelist,
							 ERiftDuelistTwinCut::None);
		TestEqual(TEXT("nothing is cut"), Far.Duelist->FirstCutCaught, -1);
		TestEqual(TEXT("nothing is marked"), Far.Duelist->OwnMarkers.Num(), 0);
		TestEqual(TEXT("and its target is unharmed"), RiftDuelistTestHealthOf(Far.Target), Whole);
	}
	return true;
}

// ===================================================================================================================
// Quick Cut, and its body
// ===================================================================================================================

/**
 * ITS ORDINARY ATTACK: a cut of one sword, then a low spinning kick, then the cut again. Each deals its blow when that
 * clip strikes, 0.394 s and 0.202 s after it starts, with or without the art, and to its target alone.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistQuickCutTest,
	"Cataclysm.VoidDungeon.QuickCutStrikesItsTargetWhenEachSwingConnects")
{
	using namespace CataclysmRiftDuelistTest;
	FRiftDuelistFight Fight(FVector(100.0, 0.0, 0.0));
	ACataclysmEnemyCharacter* Beside =
		Fight.World ? RiftDuelistTestTarget(Fight.World, FVector(60.0, 100.0, 0.0)) : nullptr;
	if (!TestTrue(TEXT("a world, a Rift Duelist with a brain, and a target"), Fight.IsWhole())
		|| !TestNotNull(TEXT("and somebody beside its target, within its reach as well"), Beside))
	{
		return false;
	}
	const float BesidesHealth = RiftDuelistTestHealthOf(Beside);
	const float Strikes[] = {0.394f, 0.202f, 0.394f};
	float FirstBlow = 0.0f;
	for (int32 Swing = 0; Swing < 3; ++Swing)
	{
		const double Began = Fight.World->TimeSeconds;
		const float Before = RiftDuelistTestHealthOf(Fight.Target);
		Fight.Duelist->AttackTarget(Fight.Target);
		TestEqual(FString::Printf(TEXT("swing %d deals nothing as it starts"), Swing), RiftDuelistTestHealthOf(Fight.Target),
				  Before);
		if (!TestTrue(FString::Printf(TEXT("swing %d leaves its blow waiting"), Swing), Fight.Duelist->HasPendingBasicAttack()))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("swing %d's blow is due when its clip strikes"), Swing),
				  Fight.Duelist->PendingBasicAttackLandsAtSeconds - static_cast<float>(Began), Strikes[Swing], 0.001f);

		Fight.World->TimeSeconds = Began + Strikes[Swing] - 0.01;
		TestFalse(FString::Printf(TEXT("swing %d: a hundredth of a second before, nothing lands"), Swing),
				  Fight.Duelist->LandPendingBasicAttack());
		Fight.World->TimeSeconds = Began + Strikes[Swing] + 0.01;
		TestTrue(FString::Printf(TEXT("swing %d: a hundredth of a second after, it lands"), Swing),
				 Fight.Duelist->LandPendingBasicAttack());
		const float Blow = Before - RiftDuelistTestHealthOf(Fight.Target);
		TestTrue(FString::Printf(TEXT("swing %d takes health (%.2f)"), Swing, Blow), Blow > 0.0f);
		if (Swing == 0)
		{
			FirstBlow = Blow;
		}
		TestEqual(FString::Printf(TEXT("swing %d takes as much as the first"), Swing), Blow, FirstBlow, 0.01f);
		Fight.World->TimeSeconds = Began + Duelist_t::DesignedAttackIntervalSeconds;
	}
	TestEqual(TEXT("and who stood beside its target is unharmed"), RiftDuelistTestHealthOf(Beside), BesidesHealth);
	return true;
}

/**
 * ITS BODY: the art pack Alien5Remake's mesh and clips, at the lengths and the height its timing and its capsule were
 * taken from, and the placeholder cylinder hidden. AND THE ORDER ITS TWIN CUT PLAYS THEM IN: the roll across the whole
 * wind-up, the right sword's cut at two and a half times its speed so that it strikes as the wind-up ends, and the left
 * sword's at its own speed so that it strikes half a second later.
 *
 * Without the pack, which only the main checkout has, what is checked is that the cylinder is kept.
 */
CATACLYSM_RIFT_DUELIST_TEST(FCataclysmRiftDuelistBodyTest,
	"Cataclysm.VoidDungeon.TheRiftDuelistWearsItsArtPackAndHidesThePlaceholder")
{
	using namespace CataclysmRiftDuelistTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Duelist_t* Duelist =
		World->SpawnActor<Duelist_t>(Duelist_t::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("a Rift Duelist"), Duelist)
		|| !TestNotNull(TEXT("a placeholder to hide"), Duelist->PlaceholderBody.Get()))
	{
		return false;
	}
	const bool bDressed = Duelist->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Duelist->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the art pack Alien5Remake is not present, so what was checked is that the placeholder is KEPT; the "
				 "body, its height, its clips and the order the Twin Cut plays them in were not."));
		return true;
	}

	const USkeletalMesh* Body = Duelist->GetMesh()->GetSkeletalMeshAsset();
	if (!TestNotNull(TEXT("it wears a body"), Body))
	{
		return false;
	}
	TestEqual(TEXT("the pack's"), Body->GetPathName(), FString(Duelist_t::BodyMeshPathInUse));
	TestEqual(TEXT("as tall as its capsule"), static_cast<float>(2.0 * Body->GetImportedBounds().BoxExtent.Z),
			  2.0f * Duelist_t::RiftDuelistCapsuleHalfHeight, 1.0f);

	const auto CheckItsClip = [this](const TCHAR* What, const UAnimSequence* Clip, float Seconds)
	{
		if (TestNotNull(What, Clip))
		{
			TestEqual(FString::Printf(TEXT("%s, %.3f s long"), What, Seconds), Clip->GetPlayLength(), Seconds, 0.01f);
		}
	};
	CheckItsClip(TEXT("its idle"), Duelist->IdleAnimation.Get(), 16.067f);
	CheckItsClip(TEXT("its run"), Duelist->JogAnimation.Get(), 0.6f);
	CheckItsClip(TEXT("the first cut's clip"), Duelist->FirstCutAnimation.Get(), 1.933f);
	CheckItsClip(TEXT("the second cut's clip"), Duelist->SecondCutAnimation.Get(), 2.033f);
	if (!TestEqual(TEXT("two swings"), Duelist->SwingAnimations.Num(), 2)
		|| !TestEqual(TEXT("one clip for its one ability"), Duelist->AbilityAnimations.Num(), 1)
		|| !TestEqual(TEXT("two deaths"), Duelist->DeathAnimations.Num(), 2)
		|| !TestEqual(TEXT("four hit reactions"), Duelist->HitReactionAnimations.Num(), 4))
	{
		return false;
	}
	CheckItsClip(TEXT("the sword's swing"), Duelist->SwingAnimations[0].Get(), 0.4f);
	CheckItsClip(TEXT("the kick"), Duelist->SwingAnimations[1].Get(), Duelist_t::LongestQuickCutSeconds);
	CheckItsClip(TEXT("the roll"), Duelist->AbilityAnimations[0].Get(), Duelist_t::RollClipSeconds);
	CheckItsClip(TEXT("one death"), Duelist->DeathAnimations[0].Get(), 2.133f);
	CheckItsClip(TEXT("the other death"), Duelist->DeathAnimations[1].Get(), 3.667f);
	for (const TObjectPtr<UAnimSequence>& Clip : Duelist->HitReactionAnimations)
	{
		TestNotNull(TEXT("each hit reaction loaded"), Clip.Get());
	}

	// THE ORDER, IN A FIGHT.
	FRiftDuelistFight Fight;
	if (!BeginsItsTwinCut(*this, Fight))
	{
		return false;
	}
	const Duelist_t* Fighting = Fight.Duelist;
	TestTrue(TEXT("the wind-up plays the roll"),
			 Fighting->LastPlayedAnimation && Fighting->LastPlayedAnimation == Fighting->AbilityAnimations[0]);
	TestEqual(TEXT("at the speed that ends it as the wind-up ends"), Fighting->LastPlayedRate, 1.967f / 0.9714f, 0.01f);
	Fight.RunToSecond(0.72f);
	TestTrue(TEXT("CONTROL: at 0.72 s it is still the roll"),
			 Fighting->LastPlayedAnimation == Fighting->AbilityAnimations[0]);
	Fight.RunToSecond(0.77f);
	TestTrue(TEXT("by 0.77 s it is the first cut"),
			 Fighting->LastPlayedAnimation && Fighting->LastPlayedAnimation == Fighting->FirstCutAnimation);
	TestEqual(TEXT("at two and a half times its speed"), Fighting->LastPlayedRate, 2.5f, 0.001f);
	TestTrue(TEXT("the first cut comes"), Fight.RunUntil([Fighting] { return Fighting->FirstCutCaught >= 0; }));
	const float FirstAt = Fight.Now();
	Fight.RunToSecond(FirstAt + 0.15f);
	TestTrue(TEXT("CONTROL: 0.15 s later the second has not begun"),
			 Fighting->LastPlayedAnimation == Fighting->FirstCutAnimation);
	Fight.RunToSecond(FirstAt + 0.21f);
	TestTrue(TEXT("by 0.21 s it has"),
			 Fighting->LastPlayedAnimation && Fighting->LastPlayedAnimation == Fighting->SecondCutAnimation);
	TestEqual(TEXT("at its own speed"), Fighting->LastPlayedRate, 1.0f, 0.001f);
	// NOBODY LEFT IN ITS REACH, so no swing follows and what plays at the end is what the Twin Cut left playing.
	Fight.Target->SetActorLocation(FVector(500.0, 5000.0, 0.0));
	TestTrue(TEXT("the Twin Cut ends"),
			 Fight.RunUntil([Fighting] { return Fighting->TwinCut == ERiftDuelistTwinCut::None; }));
	TestFalse(TEXT("and stops the second cut's clip, which is longer than the time it stands"),
			  Fighting->IsPlayingAOneShot());
	return true;
}

#undef CATACLYSM_RIFT_DUELIST_TEST

#endif // WITH_AUTOMATION_TESTS
