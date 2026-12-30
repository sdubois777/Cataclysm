// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyRemains.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE BODIES OF THE PLAYER'S OWN MINIONS, TURRETS, TRAPS AND GADGETS (`FCataclysmMinionBodies`), 2026-12-23.
 *
 * TWO BODIES OF THE TEST'S OWN stand in for the table: machines built of the engine's cube, and a walker with the project's
 * mannequin and four of its clips. Both are in every checkout, so nothing here is skipped.
 *
 * NO TEST TICKS A WORLD. The clock and the timers are moved by hand (`RunClock`), a part that moves is asked where it is,
 * and a component's tick is called directly. What is DRAWN is not seen here.
 */
namespace CataclysmMinionBodiesTest
{
	constexpr float M = 100.0f;
	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const NoSuchFile = TEXT("/Game/Tests/NoSuchMachine.NoSuchMachine");

	const TCHAR* const Waits = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle");
	const TCHAR* const Walks = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd");
	const TCHAR* const Strikes = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01");
	const TCHAR* const FallsApart = TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01");

	/** A stand, a head that rises 40 cm in 0.4 s, and a bolt on the head that slides 30 cm forward. */
	const FCataclysmBodyPart TurretParts[] = {
		{.Mesh = Cube},
		{.Mesh = Cube, .OpenAt = FVector(0.0f, 0.0f, 60.0f), .ClosedMoved = FVector(0.0f, 0.0f, -40.0f), .Lasts = 0.4f,
		 .Job = ECataclysmBodyPartJob::Head},
		{.Mesh = Cube, .OpenAt = FVector(40.0f, 0.0f, 60.0f), .ClosedMoved = FVector(-30.0f, 0.0f, 0.0f), .Lasts = 0.12f,
		 .Job = ECataclysmBodyPartJob::ShotWithHead},
	};
	/** A frame, a lid that lies flat until the trap is armed and shuts as it goes off, and teeth its blast draws. */
	const FCataclysmBodyPart TrapParts[] = {
		{.Mesh = Cube},
		{.Mesh = Cube, .OpenAt = FVector(20.0f, 0.0f, 5.0f), .ClosedTurned = FRotator(90.0f, 0.0f, 0.0f), .Lasts = 0.3f,
		 .Opens = ECataclysmBodyPartOpens::AsArmed, .SetOff = ECataclysmBodyPartSetOff::Closes},
		{.Mesh = Cube, .OpenAt = FVector(0.0f, 0.0f, 10.0f), .SetOff = ECataclysmBodyPartSetOff::Hidden},
	};
	/** A pole, and a cage that hangs from its end. */
	const FCataclysmBodyPart LanternParts[] = {
		{.Mesh = Cube}, {.Mesh = Cube, .OpenAt = FVector(38.0f, 0.0f, 128.0f), .Job = ECataclysmBodyPartJob::Head}};
	/** A shield, and a wing that swings out beside it. */
	const FCataclysmBodyPart WallParts[] = {{.Mesh = Cube}, {.Mesh = Cube, .ClosedTurned = FRotator(0.0f, 88.0f, 0.0f), .Lasts = 0.25f}};
	/** A sword that is taken away, and the rut it leaves. */
	const FCataclysmBodyPart SwordParts[] = {{.Mesh = Cube, .SetOff = ECataclysmBodyPartSetOff::Hidden}, {.Mesh = Cube}};
	/** A plate, and two stakes that rise 100 cm before and behind the enemy, from 112 cm below. */
	const FCataclysmBodyPart StakeParts[] = {
		{.Mesh = Cube},
		{.Mesh = Cube, .OpenAt = FVector(-100.0f, 0.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, -112.0f),
		 .SetOff = ECataclysmBodyPartSetOff::RisesRoundTheEnemy},
		{.Mesh = Cube, .OpenAt = FVector(100.0f, 0.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, -112.0f),
		 .SetOff = ECataclysmBodyPartSetOff::RisesRoundTheEnemy}};
	/** Two pegs a metre to each side of the middle that a wire's first victim rips out, and the wire between them. */
	const FCataclysmBodyPart WireParts[] = {
		{.Mesh = Cube, .OpenAt = FVector(0.0f, 100.0f, 0.0f), .SetOff = ECataclysmBodyPartSetOff::Moves,
		 .SetOffTurned = FRotator(0.0f, 0.0f, 80.0f), .SetOffSeconds = 0.2f},
		{.Mesh = Cube, .OpenAt = FVector(0.0f, -100.0f, 0.0f), .SetOff = ECataclysmBodyPartSetOff::Moves,
		 .SetOffTurned = FRotator(0.0f, 0.0f, -80.0f), .SetOffSeconds = 0.2f},
		{.Mesh = Cube, .OpenAt = FVector(0.0f, 0.0f, 80.0f), .ClosedMoved = FVector(0.0f, 0.0f, -60.0f), .Starts = 0.1f,
		 .Lasts = 0.1f, .SetOff = ECataclysmBodyPartSetOff::Hidden, .bLongAsTheWire = true}};
	const FCataclysmMinionBody WireBodies[] = {{.TypeName = TEXT("SkillTrap"), .Parts = WireParts, .WireHalfCm = 100.0f}};
	const FCataclysmBodyPart MissingParts[] = {{.Mesh = Cube}, {.Mesh = NoSuchFile}};

	TArray<FCataclysmMinionBody> TestBodies()
	{
		return {
			{.TypeName = TEXT("Ballista"), .Parts = TurretParts, .RocksBackCm = 14.0f},
			{.TypeName = TEXT("SkillTrap"), .Parts = TrapParts},
			{.TypeName = TEXT("SkillGadget"), .Parts = LanternParts, .SwingsToPitch = 42.0f},
			{.TypeName = TEXT("BoltTurret"), .Parts = MissingParts},
			{.TypeName = TEXT("BarrowGuard"),
			 .Skeletal = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
			 .Clips = {.Waits = Waits, .Walks = Walks, .Strikes = Strikes, .FallsApart = FallsApart, .Flinches = Strikes,
					   .WalkMadeCmPerSecond = 500.0f}},
			{.TypeName = TEXT("Husk"),
			 .Skeletal = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
			 .Clips = {.Rises = Strikes, .Waits = Waits, .RaisedRisesInSeconds = 0.25f}},
			{.TypeName = TEXT("SkeletalMage"),
			 .Skeletal = TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"),
			 .Clips = {.Waits = Waits, .Strikes = Strikes},
			 .ThrowsFrom = FVector(57.0f, 0.0f, 146.0f)},
		};
	}

	/** Moments of a pose that stands open since long ago, and whose trap went off at 10 seconds. */
	FCataclysmBodyPose WentOffAtTen()
	{
		FCataclysmBodyPose Pose;
		Pose.WentOffAt = 10.0;
		return Pose;
	}

	/** A skill of `T` with this cell and this row's name, given to the player of `World` and used. */
	template <typename T>
	T* UseSkill(UWorld* World, ACataclysmPlayerCharacter* Player, const TCHAR* Cell, const TCHAR* RowName)
	{
		ACataclysmPlayerState* const State = World->SpawnActor<ACataclysmPlayerState>();
		if (!State || !Player)
		{
			return nullptr;
		}
		Player->SetPlayerState(State);
		Player->OnRep_PlayerState();
		UCataclysmAbilitySystemComponent* const Its = State->GetCataclysmAbilitySystemComponent();
		if (!Its)
		{
			return nullptr;
		}
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		const FGameplayAbilitySpecHandle Handle =
			Its->GiveAbilityInSlot(T::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/100, Player);
		FGameplayAbilitySpec* const Spec = Handle.IsValid() ? Its->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* const Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Skill)
		{
			return nullptr;
		}
		Skill->SkillName = RowName;
		Skill->SkillRow = FName(RowName);
		Skill->Params = UCataclysmSkillShapes::ParseParams(Cell);
		return Its->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false) ? Skill : nullptr;
	}

	/** A world with a player in it, and the test's bodies in place of the table. */
	struct FBodiesWorld
	{
		FBodiesWorld() : Rows(TestBodies()), Scoped(Rows), World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator(0.0f, 30.0f, 0.0f), Params);
		}
		~FBodiesWorld() { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

		ACataclysmMinion* Make(const TCHAR* Type, const FVector& Where = FVector(5.0f * M, 0.0f, 0.0f)) const
		{
			return ACataclysmMinion::Spawn(Player, Where, /*Lifetime=*/30.0f, /*bBurns=*/false, Type);
		}
		/** The same, with its body chosen, which the next tick does. */
		ACataclysmMinion* MakeDressed(const TCHAR* Type, const FVector& Where = FVector(5.0f * M, 0.0f, 0.0f)) const
		{
			ACataclysmMinion* const Made = Make(Type, Where);
			CataclysmTestWorld::RunClock(World, 0.05f);
			return Made;
		}
		ACataclysmEnemyCharacter* Enemy(const FVector& Where) const
		{
			ACataclysmEnemyCharacter* const Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			if (Made)
			{
				Made->SetHealth(100000.0f);
			}
			return Made;
		}
		TArray<ACataclysmBodyRemains*> Remains() const
		{
			TArray<ACataclysmBodyRemains*> All;
			for (TActorIterator<ACataclysmBodyRemains> Each(World); Each; ++Each)
			{
				All.Add(*Each);
			}
			return All;
		}
		void Run(float Seconds) const { CataclysmTestWorld::RunClock(World, Seconds); }

		TArray<FCataclysmMinionBody> Rows;
		FCataclysmMinionBodies::FScopedRows Scoped;
		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
	};

	/** Stops a brain, so that nobody attacks but the test. */
	void StopBrain(const APawn& Body)
	{
		if (AController* const Brain = Body.GetController())
		{
			Brain->UnPossess();
		}
	}

	/** A wire 1.25 m to each side, across `Facing`, held as Gut Wire's trap is. Its body is chosen at the next tick. */
	ACataclysmMinion* MakeAWire(const FBodiesWorld& Here, const FVector& Where, const FVector& Facing, bool bStaysForEach)
	{
		ACataclysmMinion* const Made = Here.Make(TEXT("SkillTrap"), Where);
		if (Made)
		{
			FCataclysmPlacedTrap Trap;
			Trap.Slot = ECataclysmAbilitySlot::Heavy;
			Trap.bCastsItsOwnRow = true;
			Trap.OwnRow.RowName = TEXT("War_Dagger_Heavy");
			Trap.OwnRow.Shape = ECataclysmSkillShape::Strike;
			Trap.OwnRow.Params.bTrapIsAWire = true;
			Trap.OwnRow.Params.TrapTriggerRadiusCm = 125.0f;
			Trap.OwnRow.Params.bTrapStrikesEach = bStaysForEach;
			Trap.Facing = Facing;
			Made->CastAs(Trap);
		}
		return Made;
	}

	/** The component of a minion that shows a body, or null with an error. */
	UCataclysmMinionBodyComponent* ShownBy(FAutomationTestBase& Test, const ACataclysmMinion* Minion)
	{
		UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Minion);
		return Test.TestTrue(TEXT("set-up: it shows a body"), Shown && Shown->GetBody()) ? Shown : nullptr;
	}

	/**
	 * What is wrong with a table, a line each. With `NotMadeYet`, a row whose mesh with bones is not in the content is named there, and neither
	 * that mesh nor its clips are a fault: nothing of the row is shown then. With the mesh there, a clip that is missing is a fault.
	 */
	TArray<FString> FaultsOf(TConstArrayView<const FCataclysmMinionBody*> Rows, TArray<FString>* NotMadeYet = nullptr)
	{
		TArray<FString> Faults;
		/** Of each key named so far, whether every row of it has bones: a kind may have several such bodies and wears them in turn. */
		TMap<FString, bool> Keys;
		for (const FCataclysmMinionBody* Row : Rows)
		{
			const FString Key = FString::Printf(TEXT("%s/%s/%s"), Row->SkillRow ? Row->SkillRow : TEXT(""),
												Row->TypeName ? Row->TypeName : TEXT(""), Row->DamageType ? Row->DamageType : TEXT(""));
			const bool* const bBonesBefore = Keys.Find(Key);
			if (bBonesBefore && !(*bBonesBefore && Row->Skeletal))
			{
				Faults.Add(Key + TEXT(": named twice"));
			}
			Keys.Add(Key, Row->Skeletal && (!bBonesBefore || *bBonesBefore));
			if (!Row->SkillRow && !Row->TypeName)
			{
				Faults.Add(Key + TEXT(": names neither a skill nor a type"));
			}
			if (Row->Parts.IsEmpty() == (Row->Skeletal == nullptr))
			{
				Faults.Add(Key + TEXT(": is not either parts or one mesh with bones"));
			}
			const bool bRoundWall = Row->TypeName && FString(Row->TypeName) == FCataclysmMinionBodies::ShieldWallRound;
			if (Row->Parts.Num() > (bRoundWall ? FCataclysmMinionBodies::MostPartsOfTheRoundWall : FCataclysmMinionBodies::MostParts))
			{
				Faults.Add(Key + TEXT(": has too many parts"));
			}
			int32 Heads = 0;
			for (const FCataclysmBodyPart& Part : Row->Parts)
			{
				Heads += Part.Job == ECataclysmBodyPartJob::Head ? 1 : 0;
				if (Part.Starts + Part.Lasts > 0.5f)
				{
					Faults.Add(Key + TEXT(": a part is not open within half a second"));
				}
			}
			if (Heads > 1)
			{
				Faults.Add(Key + TEXT(": has two heads"));
			}
			if (Row->EndSeconds > ACataclysmBodyRemains::MostSeconds)
			{
				Faults.Add(Key + TEXT(": its end is seen for too long"));
			}
			const auto IsThere = [](const FString& File)
			{
				return FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(File));
			};
			if (NotMadeYet && Row->Skeletal && !IsThere(Row->Skeletal))
			{
				NotMadeYet->Add(Key);
				continue;
			}
			for (const FString& File : FCataclysmMinionBodies::FilesOf(*Row))
			{
				if (!IsThere(File))
				{
					Faults.Add(Key + TEXT(": there is no ") + File);
				}
			}
		}
		return Faults;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// The table
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesLookup,
	"Cataclysm.MinionBodies.ASkillsOwnBodyWinsThenTheMinionsTypeThenTheDamageType",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesLookup::RunTest(const FString&)
{
	const FCataclysmMinionBody Rows[] = {
		{.TypeName = TEXT("SkillGadget")},
		{.TypeName = TEXT("SkillGadget"), .DamageType = TEXT("War")},
		{.SkillRow = TEXT("War_Bow_Heavy")},
		{.SkillRow = TEXT("War_Bow_Heavy"), .TypeName = TEXT("SkillGadget")},
		{},
	};
	const FCataclysmMinionBodies::FScopedRows Scoped(Rows);
	const auto Found = [&Rows](const TCHAR* Skill, const TCHAR* Type, const TCHAR* Damage)
	{
		const FCataclysmMinionBody* const Row = FCataclysmMinionBodies::Find(FName(Skill), Type, FName(Damage));
		return Row ? static_cast<int32>(Row - Rows) : INDEX_NONE;
	};
	TestEqual(TEXT("a gadget of any skill"), Found(TEXT("None"), TEXT("SkillGadget"), TEXT("Death")), 0);
	TestEqual(TEXT("a gadget of a War skill"), Found(TEXT("None"), TEXT("SkillGadget"), TEXT("War")), 1);
	TestEqual(TEXT("a minion of the skill"), Found(TEXT("War_Bow_Heavy"), TEXT("Ballista"), TEXT("War")), 2);
	TestEqual(TEXT("the skill's row that also names the type"), Found(TEXT("War_Bow_Heavy"), TEXT("SkillGadget"), TEXT("War")), 3);
	TestEqual(TEXT("nothing fits, and a row that names nothing fits nothing"), Found(TEXT("None"), TEXT("Imp"), TEXT("War")),
			  static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTableIsWhole,
	"Cataclysm.MinionBodies.EveryRowOfTheTableCanBeShown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTableIsWhole::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	TArray<FString> NotMadeYet;
	for (const FString& Fault : FaultsOf(FCataclysmMinionBodies::All(), &NotMadeYet))
	{
		AddError(Fault);
	}
	if (!NotMadeYet.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("these keep the plain cone, for their body with bones is not made yet: ") + FString::Join(NotMadeYet, TEXT(", ")));
	}
	// CONTROL: a table with one of each fault is told so.
	const FCataclysmBodyPart TwoHeadsAndSlow[] = {{.Mesh = Cube, .Lasts = 0.6f, .Job = ECataclysmBodyPartJob::Head},
												  {.Mesh = NoSuchFile, .Job = ECataclysmBodyPartJob::Head}};
	const FCataclysmMinionBody Bad[] = {{.TypeName = TEXT("Imp"), .Parts = TwoHeadsAndSlow, .EndSeconds = 5.0f},
										{.TypeName = TEXT("Imp"), .Skeletal = NoSuchFile},
										{.DamageType = TEXT("War")}};
	const FCataclysmMinionBodies::FScopedRows Scoped(Bad);
	TestEqual(TEXT("control: the faults of a bad table"), FaultsOf(FCataclysmMinionBodies::All()).Num(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesPartOpens,
	"Cataclysm.MinionBodies.APartSwingsALittlePastItsOpenPlaceAndComesBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesPartOpens::RunTest(const FString&)
{
	const FCataclysmBodyPart Part{.OpenAt = FVector(10.0f, 0.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, -100.0f),
								  .ClosedTurned = FRotator(0.0f, 90.0f, 0.0f), .ClosedSize = 0.5f, .Starts = 0.1f, .Lasts = 0.4f};
	const FTransform Closed = Part.PlaceAfter(0.1f);
	TestTrue(TEXT("closed it is moved"), Closed.GetLocation().Equals(FVector(10.0f, 0.0f, -100.0f), 0.01));
	TestEqual(TEXT("turned"), Closed.Rotator().Yaw, 90.0, 0.01);
	TestEqual(TEXT("and smaller"), Closed.GetScale3D().X, 0.5, 0.001);
	TestTrue(TEXT("open it is where the row says"), Part.PlaceAfter(0.5f).Equals(FTransform(FVector(10.0f, 0.0f, 0.0f)), 0.01));
	// AN IRON JAW: it lies a little raised while it is open, and stands almost upright once it is shut.
	const FCataclysmBodyPart Jaw{.OpenTurned = FRotator(0.0f, 0.0f, 6.0f), .ClosedTurned = FRotator(0.0f, 0.0f, 78.0f), .Lasts = 0.3f};
	TestEqual(TEXT("a part may lie turned while it is open"), Jaw.PlaceAfter(0.3f).Rotator().Roll, 6.0, 0.01);
	TestEqual(TEXT("and is turned further while it is shut"), Jaw.PlaceAfter(0.0f).Rotator().Roll, 84.0, 0.01);
	double Highest = -100.0;
	for (float At = 0.1f; At <= 0.5f; At += 0.01f)
	{
		Highest = FMath::Max(Highest, Part.PlaceAfter(At).GetLocation().Z);
	}
	TestTrue(FString::Printf(TEXT("it goes past its place by 2 to 10 of its 100 cm: %.1f"), Highest), Highest > 2.0 && Highest < 10.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesFilesAhead,
	"Cataclysm.MinionBodies.TheFilesOfWhatASkillPlacesAreNamedAheadOfItsUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesFilesAhead::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const TArray<FCataclysmMinionBody> Rows = TestBodies();
	const FCataclysmMinionBodies::FScopedRows Scoped(Rows);
	FCataclysmWeaponSkill Skill;
	const TArray<FString> Any = FCataclysmMinionBodies::FilesFor({Skill});
	TestTrue(TEXT("any skill may become a trap"), Any.Contains(Cube));
	TestFalse(TEXT("control: this one summons no guard"), Any.Contains(Strikes));
	FCataclysmMinionSpawn Guard;
	Guard.Type = TEXT("BarrowGuard");
	Skill.Params.Minions.Add(Guard);
	const TArray<FString> Summons = FCataclysmMinionBodies::FilesFor({Skill});
	TestTrue(TEXT("and with a guard its clips are named"), Summons.Contains(Strikes) && Summons.Contains(FallsApart));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// Putting a body on
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTakeTheConesPlace,
	"Cataclysm.MinionBodies.ABodyTakesTheConesPlaceATickAfterTheMinionIsMade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTakeTheConesPlace::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Machine = Here.Make(TEXT("Ballista"));
	if (!TestNotNull(TEXT("set-up: a Ballista"), Machine))
	{
		return false;
	}
	TestFalse(TEXT("the cone is not seen, not even for the first frame"), Machine->PlaceholderBody->IsVisible());
	Here.Run(0.05f);
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Machine);
	if (!Shown)
	{
		return false;
	}
	TestFalse(TEXT("nor after it"), Machine->PlaceholderBody->IsVisible());
	TestEqual(TEXT("its three parts"), Shown->GetParts().Num(), 3);
	for (const UStaticMeshComponent* Part : Shown->GetParts())
	{
		if (TestNotNull(TEXT("a part"), Part))
		{
			TestTrue(TEXT("is seen"), Part->IsVisible());
			TestEqual(TEXT("touches nothing"), static_cast<int32>(Part->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::NoCollision));
			TestFalse(TEXT("overlaps nothing"), Part->GetGenerateOverlapEvents());
			TestFalse(TEXT("and nobody walks round it"), Part->CanEverAffectNavigation());
		}
	}
	const double Foot = Machine->GetActorLocation().Z - Machine->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TestEqual(TEXT("it stands on the floor"), Shown->GetStand()->GetComponentLocation().Z, Foot, 0.1);
	TestEqual(TEXT("turned as the player stands"), Shown->GetStand()->GetComponentRotation().Yaw, 30.0, 0.1);
	Machine->SetActorRotation(FRotator(0.0f, 100.0f, 0.0f));
	TestEqual(TEXT("and stays so when the minion turns to an enemy"), Shown->GetStand()->GetComponentRotation().Yaw, 30.0, 0.1);

	const ACataclysmMinion* const Walker = Here.MakeDressed(TEXT("BarrowGuard"), FVector(-5.0f * M, 0.0f, 0.0f));
	const UCataclysmMinionBodyComponent* const Bones = ShownBy(*this, Walker);
	if (Bones && TestNotNull(TEXT("a walker has a mesh with bones"), Bones->GetSkeletal()))
	{
		TestNotNull(TEXT("with its mesh"), Bones->GetSkeletal()->GetSkeletalMeshAsset());
		TestEqual(TEXT("that touches nothing"), static_cast<int32>(Bones->GetSkeletal()->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::NoCollision));
		TestFalse(TEXT("and its cone is not seen"), Walker->PlaceholderBody->IsVisible());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesConeStays,
	"Cataclysm.MinionBodies.TheConeStaysWhileAFileIsMissingAndForAMinionWithNoBody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesConeStays::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const ACataclysmMinion* const Missing = Here.MakeDressed(TEXT("BoltTurret"));
	const ACataclysmMinion* const NoRow = Here.MakeDressed(TEXT("Imp"), FVector(-5.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a turret"), Missing) || !TestNotNull(TEXT("set-up: an imp"), NoRow))
	{
		return false;
	}
	TestTrue(TEXT("a missing file leaves the cone"), Missing->PlaceholderBody->IsVisible());
	const UCataclysmMinionBodyComponent* const Asks = UCataclysmMinionBodyComponent::Of(Missing);
	TestTrue(TEXT("it asks again"), Asks && !Asks->GetBody());
	Here.Run(UCataclysmMinionBodyComponent::AskAgainSeconds * (UCataclysmMinionBodyComponent::AsksAtMost + 2));
	TestTrue(TEXT("and stops asking"), UCataclysmMinionBodyComponent::Of(Missing) == nullptr);
	TestTrue(TEXT("with the cone there"), Missing->PlaceholderBody->IsVisible());
	TestTrue(TEXT("no row leaves the cone"), NoRow->PlaceholderBody->IsVisible());
	TestTrue(TEXT("and asks nothing"), UCataclysmMinionBodyComponent::Of(NoRow) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesSaved,
	"Cataclysm.MinionBodies.AMachinePutBackByASaveStandsOpenAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesSaved::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const First = Here.MakeDressed(TEXT("Ballista"));
	const UCataclysmMinionBodyComponent* const New = ShownBy(*this, First);
	if (!New)
	{
		return false;
	}
	TestTrue(TEXT("control: a new one still opens"), New->PartPlaceNow(1).GetLocation().Z < 50.0);
	First->SetActorRotation(FRotator(0.0f, 100.0f, 0.0f));
	const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*First);
	First->Destroy();
	const ACataclysmMinion* const Back = FCataclysmSaveApply::MinionInto(*Here.World, Saved, *Here.Player);
	if (!TestNotNull(TEXT("it comes back"), Back))
	{
		return false;
	}
	Here.Run(0.05f);
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Back);
	if (!Shown)
	{
		return false;
	}
	TestEqual(TEXT("its head is up"), Shown->PartPlaceNow(1).GetLocation().Z, 60.0, 0.01);
	TestFalse(TEXT("and nothing moves"), Shown->IsComponentTickEnabled());
	TestEqual(TEXT("turned as the saved one was"), Shown->GetStand()->GetComponentRotation().Yaw, 100.0, 0.1);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// Machines
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesRest,
	"Cataclysm.MinionBodies.AMachineAtRestRunsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesRest::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Machine = Here.MakeDressed(TEXT("Ballista"));
	UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Machine);
	if (!Shown)
	{
		return false;
	}
	TestTrue(TEXT("it runs while it opens"), Shown->IsComponentTickEnabled());
	Here.Run(1.0f);
	Shown->TickComponent(0.05f, LEVELTICK_All, nullptr);
	TestFalse(TEXT("and no longer once it is open"), Shown->IsComponentTickEnabled());
	TestEqual(TEXT("with its head left up"), Shown->GetParts()[1]->GetRelativeLocation().Z, 60.0, 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesHeadTurns,
	"Cataclysm.MinionBodies.AHeadTurnsToItsEnemyInStepsAndThenStops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesHeadTurns::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Machine = Here.MakeDressed(TEXT("Ballista"));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Machine);
	if (!Shown || !TestNotNull(TEXT("set-up: its brain"), Machine->GetController()))
	{
		return false;
	}
	Here.Run(1.0f);
	const auto HeadYaw = [Shown]() { return Shown->GetParts()[1]->GetComponentRotation().Yaw; };
	Machine->SetActorRotation(FRotator(0.0f, 5.0f, 0.0f));
	TestEqual(TEXT("until its brain has faced anything it looks as it was put"), HeadYaw(), 30.0, 0.1);

	// AS `FaceTarget` DOES IT: the brain looks at the enemy, and the engine turns the minion after it.
	Machine->GetCharacterMovement()->bUseControllerDesiredRotation = true;
	Machine->GetController()->SetControlRotation(FRotator(0.0f, 130.0f, 0.0f));
	Machine->SetActorRotation(FRotator(0.0f, 10.0f, 0.0f));
	TestEqual(TEXT("the first step is 60 degrees"), HeadYaw(), 90.0, 0.1);
	const FVector Bolt = Shown->GetParts()[2]->GetRelativeLocation();
	TestTrue(TEXT("the bolt turns round the head"), Bolt.Equals(FVector(20.0f, 34.64f, 60.0f), 0.1));
	TestTrue(TEXT("the stand does not turn"), Shown->GetParts()[0]->GetRelativeRotation().IsNearlyZero(0.01));
	Here.Run(UCataclysmMinionBodyComponent::StepSeconds + 0.05f);
	TestEqual(TEXT("the second brings it there"), HeadYaw(), 130.0, 0.1);
	Machine->GetController()->SetControlRotation(FRotator(0.0f, 0.0f, 0.0f));
	Here.Run(1.0f);
	TestEqual(TEXT("then nothing looks any more until the minion moves"), HeadYaw(), 130.0, 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesShot,
	"Cataclysm.MinionBodies.AShotLeavesTheMachineAndIsBackBeforeTheNext",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesShot::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Machine = Here.MakeDressed(TEXT("Ballista"));
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(5.0f * M, 8.0f * M, 0.0f));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Machine);
	if (!Shown || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Machine);
	StopBrain(*Enemy);
	Here.Run(1.0f);
	const float Between = Machine->SecondsBetweenAttacks();
	Machine->AttackTarget(Enemy);
	TestFalse(TEXT("its bolt is gone at the shot"), Shown->GetParts()[2]->IsVisible());
	TestEqual(TEXT("its head looks at the enemy, however far it had come"), Shown->GetParts()[1]->GetComponentRotation().Yaw, 90.0, 1.5);
	Here.Run(0.05f);
	const FVector Rocked = Shown->PartPlaceNow(1).GetLocation();
	TestEqual(TEXT("it has rocked back 14 cm"), FVector::Dist2D(Rocked, FVector::ZeroVector), 14.0, 1.0);
	Here.Run(0.5f);
	TestEqual(TEXT("and returned"), FVector::Dist2D(Shown->PartPlaceNow(1).GetLocation(), FVector::ZeroVector), 0.0, 0.01);
	Here.Run(Between - 0.55f - FCataclysmBodyPose::LoadsInSeconds - 0.1f);
	TestFalse(TEXT("the bolt stays away"), Shown->PartIsSeenNow(2));
	Here.Run(0.2f);
	TestTrue(TEXT("slides in"), Shown->PartIsSeenNow(2) && Shown->GetParts()[2]->IsVisible() && Shown->IsComponentTickEnabled());
	Here.Run(0.3f);
	TestEqual(TEXT("and lies there as the next is due"), FVector::Dist2D(Shown->PartPlaceNow(2).GetLocation(), FVector::ZeroVector), 40.0, 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTips,
	"Cataclysm.MinionBodies.AHangingHeadTipsForwardAsItsDeviceCasts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTips::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const ACataclysmMinion* const Lantern = Here.MakeDressed(TEXT("SkillGadget"));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Lantern);
	if (!Shown)
	{
		return false;
	}
	const FVector Under(0.0f, 0.0f, -36.7f);
	TestTrue(TEXT("its light hangs straight down"), Shown->PartPlaceNow(1).TransformPosition(Under).Equals(FVector(38.0f, 0.0f, 91.3f), 0.1));
	UCataclysmMinionBodyComponent::Strikes(*Lantern, nullptr);
	Here.Run(FCataclysmBodyPose::SwingsInSeconds);
	const FTransform Tipped = Shown->PartPlaceNow(1);
	TestTrue(TEXT("it swings forward"), Tipped.TransformPosition(Under).X > 38.0 + 20.0);
	TestTrue(TEXT("from the hook it hangs on"), Tipped.GetLocation().Equals(FVector(38.0f, 0.0f, 128.0f), 0.1));
	Here.Run(0.5f);
	TestEqual(TEXT("and hangs down again"), Shown->PartPlaceNow(1).TransformPosition(Under).X, 38.0, 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTrap,
	"Cataclysm.MinionBodies.ATrapOpensWhenItIsArmedAndShutsAsItGoesOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTrap::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Trap = Here.MakeDressed(TEXT("SkillTrap"));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Trap);
	if (!Shown)
	{
		return false;
	}
	const auto LidPitch = [Shown]() { return Shown->PartPlaceNow(1).Rotator().Pitch; };
	Here.Run(1.0f);
	TestEqual(TEXT("its lid lies shut until it is armed"), LidPitch(), 90.0, 0.1);
	Trap->bSkillTrapArmed = true;
	Trap->ShowSkillTrapTint();
	TestTrue(TEXT("then it moves"), Shown->IsComponentTickEnabled());
	Here.Run(0.35f);
	TestEqual(TEXT("and is open"), LidPitch(), 0.0, 0.1);

	UCataclysmMinionBodyComponent::GoesOff(*Trap, nullptr);
	TestFalse(TEXT("as it goes off the teeth are the blast's to draw"), Shown->GetParts()[2]->IsVisible());
	Here.Run(0.1f);
	TestEqual(TEXT("and the lid has shut"), LidPitch(), 90.0, 0.1);
	Trap->bSkillTrapArmed = false;
	Trap->ShowSkillTrapTint();
	Here.Run(0.5f);
	Trap->bSkillTrapArmed = true;
	Trap->ShowSkillTrapTint();
	Here.Run(0.35f);
	TestTrue(TEXT("armed again it is whole and open"), Shown->PartIsSeenNow(2) && FMath::Abs(LidPitch()) < 0.1);
	UCataclysmMinionBodyComponent::GoesOff(*Trap, nullptr);
	Trap->ShowSkillTrapTint();
	Here.Run(0.35f);
	TestTrue(TEXT("and so it is when it is armed again at once"), Shown->PartIsSeenNow(2) && FMath::Abs(LidPitch()) < 0.1);

	UCataclysmMinionBodyComponent::GoesOff(*Trap, nullptr);
	Trap->Destroy();
	const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
	if (TestEqual(TEXT("used up by going off, it is seen a moment longer"), Left.Num(), 1))
	{
		TestEqual(TEXT("as a trap that went off"), static_cast<int32>(Left[0]->GetHow()), static_cast<int32>(ECataclysmBodyEnd::SetOff));
		TestEqual(TEXT("without its teeth"), Left[0]->GetParts().Num(), 2);
		Left[0]->ShowAfter(FCataclysmBodyPose::ShutsInSeconds);
		TestEqual(TEXT("its lid shuts"), FMath::Abs(Left[0]->GetParts()[1]->GetComponentRotation().Pitch), 90.0, 0.5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTrapMoves,
	"Cataclysm.MinionBodies.WhatATrapsPartsDoAsItGoesOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTrapMoves::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FCataclysmBodyPart Parts[] = {
		{.SetOff = ECataclysmBodyPartSetOff::MovesAndIsHidden, .SetOffMoved = FVector(0.0f, 0.0f, 60.0f), .SetOffSeconds = 0.1f},
		{.SetOff = ECataclysmBodyPartSetOff::Moves, .SetOffTurned = FRotator(0.0f, 40.0f, 0.0f), .SetOffSeconds = 0.08f, .SetOffHolds = 0.08f},
		{.SetOff = ECataclysmBodyPartSetOff::Moves, .SetOffTurned = FRotator(-900.0f, 0.0f, 0.0f), .SetOffSeconds = 1.0f},
		{.ClosedMoved = FVector(0.0f, 0.0f, -112.0f), .SetOff = ECataclysmBodyPartSetOff::RisesRoundTheEnemy, .SetOffSeconds = 0.1f,
		 .SetOffHolds = 0.7f},
	};
	const FCataclysmMinionBody Body{.Parts = Parts};
	const FCataclysmBodyPose Pose = WentOffAtTen();
	TestEqual(TEXT("a mine jumps"), Pose.PlaceOf(Body, 0, 10.05).GetLocation().Z, 30.0, 0.1);
	TestTrue(TEXT("and is seen until it is up"), Pose.IsSeen(Body, 0, 10.09));
	TestFalse(TEXT("then the blast is drawn instead"), Pose.IsSeen(Body, 0, 10.11));
	TestEqual(TEXT("a sickle swings out"), Pose.PlaceOf(Body, 1, 10.12).Rotator().Yaw, 40.0, 0.1);
	TestEqual(TEXT("and comes back"), Pose.PlaceOf(Body, 1, 10.3).Rotator().Yaw, 0.0, 0.1);
	// A QUARTER OF A SECOND IS 225 DEGREES of the way it turns. The short way round would be a turn of 45 in the whole second.
	const FQuat Drum = Pose.PlaceOf(Body, 2, 10.25).GetRotation();
	TestTrue(TEXT("a drum goes round more than once"), Drum.Equals(FRotator(-225.0f, 0.0f, 0.0f).Quaternion(), 0.01)
			 || Drum.Equals(FRotator(-225.0f, 0.0f, 0.0f).Quaternion() * -1.0, 0.01));
	TestTrue(TEXT("a stake stands"), Pose.IsSeen(Body, 3, 10.7) && FMath::Abs(Pose.PlaceOf(Body, 3, 10.7).GetLocation().Z) < 0.1);
	TestEqual(TEXT("sinks back 0.8 seconds after its blow"), Pose.PlaceOf(Body, 3, 10.86).GetLocation().Z, -56.0, 0.5);
	TestFalse(TEXT("and is seen no more, though its trap is kept"), Pose.IsSeen(Body, 3, 11.5));
	TestTrue(TEXT("something moves"), Pose.Moves(Body, 10.9));
	TestFalse(TEXT("until all have come to rest"), Pose.Moves(Body, 11.1));
	const FCataclysmBodyPose Still;
	TestTrue(TEXT("control: a trap that did not go off keeps still"), Still.PlaceOf(Body, 0, 10.05).Equals(FTransform::Identity, 0.001)
			 && !Still.Moves(Body, 10.05) && Still.IsSeen(Body, 0, 11.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesHeadParts,
	"Cataclysm.MinionBodies.WhatStandsOnAHeadGoesWithItAndASpikeIsSeenOnlyAsItStabs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesHeadParts::RunTest(const FString&)
{
	const FCataclysmBodyPart Parts[] = {
		{.OpenAt = FVector(0.0f, 0.0f, 40.0f), .ClosedSize = 0.5f, .Lasts = 0.2f, .Job = ECataclysmBodyPartJob::Head},
		{.OpenAt = FVector(60.0f, 0.0f, 40.0f), .Job = ECataclysmBodyPartJob::WithHead},
		{.OpenAt = FVector(20.0f, 0.0f, 50.0f), .ClosedMoved = FVector(-10.0f, 0.0f, 0.0f), .Job = ECataclysmBodyPartJob::Stabs},
	};
	const FCataclysmMinionBody Body{.Parts = Parts, .SwingsFromPitch = 50.0f, .SwingsToPitch = -30.0f, .bHeadWhipsRound = true,
									.HeadSpinsDegrees = 360.0f};
	FCataclysmBodyPose Pose;
	Pose.PlacedAt = 5.0;
	const FTransform Early = Pose.PlaceOf(Body, 1, 5.0);
	TestTrue(TEXT("while the head is half its size, so is what stands on it, half as far out"),
			 Early.GetLocation().Equals(FVector(30.0f, 0.0f, 40.0f), 0.1) && FMath::IsNearlyEqual(Early.GetScale3D().X, 0.5, 0.01));
	Pose.StruckAt = 8.0;
	TestEqual(TEXT("a throwing arm begins far back"), Pose.PlaceOf(Body, 0, 8.0).Rotator().Pitch, 50.0, 0.1);
	TestEqual(TEXT("and is through in 0.15 seconds"), Pose.PlaceOf(Body, 0, 8.15).Rotator().Pitch, -30.0, 0.5);
	TestTrue(TEXT("with its load"), Pose.PlaceOf(Body, 1, 8.15).GetLocation().Equals(FVector(51.96f, 0.0f, 10.0f), 0.6));

	Pose.HeadYaw = 90.0f;
	TestFalse(TEXT("a spike is not seen before it stabs"), Pose.IsSeen(Body, 2, 7.9));
	TestTrue(TEXT("nor once it is back"), Pose.IsSeen(Body, 2, 8.1) && !Pose.IsSeen(Body, 2, 8.5));
	TestTrue(TEXT("it stabs toward the enemy"), Pose.PlaceOf(Body, 2, 8.06).GetLocation().Equals(FVector(0.0f, 20.0f, 50.0f), 0.1));

	Pose.HeadYawBefore = 0.0f;
	Pose.WentOffAt = 10.0;
	TestEqual(TEXT("a head that goes off starts as it looked"), Pose.PlaceOf(Body, 0, 10.0).Rotator().Yaw, 0.0, 0.1);
	const double Then = Pose.PlaceOf(Body, 0, 10.125).Rotator().Yaw;
	TestEqual(TEXT("halfway round it looks away from the enemy"), Then, -90.0, 0.5);
	TestEqual(TEXT("and at last at it"), Pose.PlaceOf(Body, 0, 10.25).Rotator().Yaw, 90.0, 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesStakes,
	"Cataclysm.MinionBodies.StakesRiseRoundTheEnemyThatSetTheTrapOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesStakes::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	FBodiesWorld Here;
	const FCataclysmMinionBody Stakes[] = {{.TypeName = TEXT("SkillTrap"), .Parts = StakeParts}};
	const FCataclysmMinionBodies::FScopedRows Scoped(Stakes);
	ACataclysmMinion* const Trap = Here.MakeDressed(TEXT("SkillTrap"));
	const ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(6.0f * M, 1.5f * M, 0.0f));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Trap);
	if (!Shown || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	TestFalse(TEXT("nobody sees a stake before that"), Shown->GetParts()[1]->IsVisible());
	UCataclysmMinionBodyComponent::GoesOff(*Trap, Enemy);
	Trap->Destroy();
	const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
	if (!TestEqual(TEXT("it is seen a moment longer"), Left.Num(), 1) || !TestEqual(TEXT("with its stakes"), Left[0]->GetParts().Num(), 3))
	{
		return false;
	}
	const double Floor = Left[0]->GetActorLocation().Z;
	TestEqual(TEXT("they come from below"), Left[0]->GetParts()[1]->GetComponentLocation().Z, Floor - 112.0, 0.5);
	Left[0]->ShowAfter(0.1f);
	for (const int32 Index : {1, 2})
	{
		const UStaticMeshComponent* const Stake = Left[0]->GetParts()[Index];
		TestTrue(TEXT("a stake is seen"), Stake->IsVisible());
		TestEqual(TEXT("a meter from the enemy"), FVector::Dist2D(Stake->GetComponentLocation(), Enemy->GetActorLocation()), 100.0, 0.5);
		TestEqual(TEXT("out of the floor"), Stake->GetComponentLocation().Z, Floor, 0.5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTrapStays,
	"Cataclysm.MinionBodies.ATrapThatStaysForEachEnemyIsWholeAgainAndAnyOtherOnlyWhenItIsArmed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTrapStays::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBodies::FScopedRows Scoped(WireBodies);
	ACataclysmMinion* const Stays = MakeAWire(Here, FVector(5.0f * M, 0.0f, 0.0f), FVector::ForwardVector, /*bStaysForEach=*/true);
	ACataclysmMinion* const Once = MakeAWire(Here, FVector(-5.0f * M, 0.0f, 0.0f), FVector::ForwardVector, /*bStaysForEach=*/false);
	const ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(20.0f * M, 0.0f, 0.0f));
	Here.Run(1.0f);
	const UCataclysmMinionBodyComponent* const Holds = ShownBy(*this, Stays);
	const UCataclysmMinionBodyComponent* const Falls = ShownBy(*this, Once);
	if (!Holds || !Falls || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	const auto Leans = [](const UCataclysmMinionBodyComponent* Wire) { return FMath::Abs(Wire->PartPlaceNow(0).Rotator().Roll); };
	UCataclysmMinionBodyComponent::GoesOff(*Stays, Enemy);
	UCataclysmMinionBodyComponent::GoesOff(*Once, Enemy);
	TestFalse(TEXT("the wire has struck"), Holds->GetParts()[2]->IsVisible() || Falls->GetParts()[2]->IsVisible());
	Here.Run(0.25f);
	TestFalse(TEXT("it is not back at once"), Holds->PartIsSeenNow(2));
	TestEqual(TEXT("where it stays its pegs hold"), Leans(Holds), 0.0, 0.1);
	TestEqual(TEXT("control: where it does not they are ripped out"), Leans(Falls), 80.0, 0.1);
	Here.Run(0.35f);
	TestTrue(TEXT("then the wire is back"), Holds->PartIsSeenNow(2) && Holds->GetParts()[2]->IsVisible());
	TestEqual(TEXT("and tight"), Holds->PartPlaceNow(2).GetLocation().Z, 80.0, 0.1);
	TestTrue(TEXT("control: the other is gone"), !Falls->PartIsSeenNow(2) && Leans(Falls) > 79.0);

	// KEPT, as Reinforced Housing keeps one: armed again it opens as it did when it was placed.
	Once->bSkillTrapArmed = false;
	Once->ShowSkillTrapTint();
	Once->bSkillTrapArmed = true;
	Once->ShowSkillTrapTint();
	TestTrue(TEXT("armed again its wire comes from below"), Falls->PartIsSeenNow(2) && Falls->PartPlaceNow(2).GetLocation().Z < 25.0);
	Here.Run(0.3f);
	TestEqual(TEXT("and is tight"), Falls->PartPlaceNow(2).GetLocation().Z, 80.0, 0.1);
	TestEqual(TEXT("between pegs that stand"), Leans(Falls), 0.0, 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesWireLies,
	"Cataclysm.MinionBodies.AWireIsSeenWhereTheLineThatSetsItOffLiesAlsoAfterASave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesWireLies::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBodies::FScopedRows Scoped(WireBodies);
	// THE PLAYER LOOKS 30 DEGREES ROUND, AND THE WIRE LIES ACROSS 90.
	ACataclysmMinion* const Laid = MakeAWire(Here, FVector(5.0f * M, 0.0f, 0.0f), FVector::RightVector, /*bStaysForEach=*/false);
	const auto LiesOnItsLine = [this](const TCHAR* When, const ACataclysmMinion* Wire)
	{
		const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Wire);
		if (!Shown)
		{
			return;
		}
		FVector From, To;
		Wire->WireEnds(125.0f, From, To);
		TestEqual(FString::Printf(TEXT("%s: one peg at one end"), When),
				  FVector::Dist2D(Shown->GetParts()[0]->GetComponentLocation(), To), 0.0, 0.5);
		TestEqual(FString::Printf(TEXT("%s: the other at the other"), When),
				  FVector::Dist2D(Shown->GetParts()[1]->GetComponentLocation(), From), 0.0, 0.5);
		TestEqual(FString::Printf(TEXT("%s: the wire as long as that"), When), Shown->GetParts()[2]->GetComponentScale().Y, 1.25, 0.001);
		TestEqual(FString::Printf(TEXT("%s: and no thicker"), When), Shown->GetParts()[2]->GetComponentScale().X, 1.0, 0.001);
		TestEqual(FString::Printf(TEXT("%s: nor are the pegs"), When), Shown->GetParts()[0]->GetComponentScale().Y, 1.0, 0.001);
	};
	Here.Run(0.5f);
	LiesOnItsLine(TEXT("laid"), Laid);
	if (!Laid)
	{
		return false;
	}
	const FCataclysmSavedMinion Saved = FCataclysmSaveGather::MinionFrom(*Laid);
	Laid->Destroy();
	const ACataclysmMinion* const Back = FCataclysmSaveApply::MinionInto(*Here.World, Saved, *Here.Player);
	if (!TestTrue(TEXT("it comes back as a wire"), Back && Back->IsAWire()))
	{
		return false;
	}
	Here.Run(0.05f);
	LiesOnItsLine(TEXT("after a save"), Back);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesOnTheFloor,
	"Cataclysm.MinionBodies.ATrapIsSeenOnTheFloorBeforeItHasFallenThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesOnTheFloor::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	// A FLOOR 40 METRES SQUARE, 3 metres up.
	constexpr double Floor = 300.0;
	AActor* const Ground = Here.World->SpawnActor<AActor>();
	UBoxComponent* const Block = Ground ? NewObject<UBoxComponent>(Ground) : nullptr;
	if (!TestNotNull(TEXT("set-up: a floor"), Block))
	{
		return false;
	}
	Block->InitBoxExtent(FVector(2000.0f, 2000.0f, 20.0f));
	Block->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Block->SetCollisionObjectType(ECC_WorldStatic);
	Block->SetCollisionResponseToAllChannels(ECR_Block);
	Ground->SetRootComponent(Block);
	Block->RegisterComponent();
	Ground->SetActorLocation(FVector(0.0f, 0.0f, Floor - 20.0));

	ACataclysmMinion* const Trap = Here.Make(TEXT("SkillTrap"));
	ACataclysmMinion* const Outside = Here.Make(TEXT("SkillTrap"), FVector(50.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a trap"), Trap) || !TestNotNull(TEXT("set-up: a trap over no floor"), Outside))
	{
		return false;
	}
	const double Half = Trap->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const auto PutFootAt = [Half](ACataclysmMinion& Which, double X, double Z) { Which.SetActorLocation(FVector(X, 0.0, Z + Half)); };
	PutFootAt(*Trap, 500.0, Floor + 50.0);
	PutFootAt(*Outside, 5000.0, Floor + 50.0);
	Here.Run(0.05f);
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Trap);
	const UCataclysmMinionBodyComponent* const Hangs = ShownBy(*this, Outside);
	if (!Shown || !Hangs)
	{
		return false;
	}
	const auto StandsAt = [](const UCataclysmMinionBodyComponent* Which) { return Which->GetStand()->GetComponentLocation(); };
	TestEqual(TEXT("it stands on the floor while its capsule is half a metre above it"), StandsAt(Shown).Z, Floor, 0.1);
	TestEqual(TEXT("and its capsule was left where it is"), Trap->GetActorLocation().Z, Floor + 50.0 + Half, 0.1);
	TestEqual(TEXT("control: over no floor it stands at the capsule's foot"), StandsAt(Hangs).Z, Floor + 50.0, 0.1);
	PutFootAt(*Trap, 500.0, Floor + 20.0);
	TestEqual(TEXT("it does not fall with it"), StandsAt(Shown).Z, Floor, 0.1);
	PutFootAt(*Trap, 500.0, Floor + 2.0);
	TestEqual(TEXT("nor rise when it has landed"), StandsAt(Shown).Z, Floor, 0.1);
	PutFootAt(*Trap, 700.0, Floor - 30.0);
	TestTrue(TEXT("from then on it goes where the trap goes, down a step too"), StandsAt(Shown).Equals(FVector(700.0, 0.0, Floor - 30.0), 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesWorn,
	"Cataclysm.MinionBodies.AWornTrapHangsSmallAtItsWearersHip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesWorn::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBodies::FScopedRows Scoped(WireBodies);
	const USkeletalMeshComponent* const Figure = Here.Player->GetMesh();
	const FName Hips = UCataclysmMinionBodyComponent::WornOnBone;
	ACataclysmMinion* const Trap = MakeAWire(Here, Here.Player->GetActorLocation(), FVector::ForwardVector, /*bStaysForEach=*/false);
	if (!TestNotNull(TEXT("set-up: a trap"), Trap) || !TestTrue(TEXT("set-up: a player with hips"), Figure->DoesSocketExist(Hips)))
	{
		return false;
	}
	Trap->WearOn(Here.Player, 3.0f);
	Here.Run(0.05f);
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Trap);
	if (!Shown)
	{
		return false;
	}
	const USceneComponent* const Stand = Shown->GetStand();
	TestTrue(TEXT("it hangs on the player's hips"), Stand->GetAttachParent() == Figure && Stand->GetAttachSocketName() == Hips);
	TestTrue(TEXT("small"), Stand->GetComponentScale().Equals(FVector(UCataclysmMinionBodyComponent::WornSize), 0.001));
	const FVector Beside = Stand->GetComponentLocation() - Figure->GetSocketLocation(Hips);
	TestTrue(TEXT("on the right"), Beside.Equals(Here.Player->GetActorRightVector() * UCataclysmMinionBodyComponent::WornBesideCm, 0.1));
	TestFalse(TEXT("and no cone is seen"), Trap->PlaceholderBody->IsVisible());
	for (const UStaticMeshComponent* Part : Shown->GetParts())
	{
		TestTrue(TEXT("nothing touches it"), Part && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	}
	Here.Player->SetActorHiddenInGame(true);
	Trap->KeepOnItsWearer();
	TestTrue(TEXT("it is unseen while its wearer is"), Trap->IsHidden());
	Here.Player->SetActorHiddenInGame(false);
	Trap->KeepOnItsWearer();
	TestFalse(TEXT("and seen again with them"), Trap->IsHidden());
	const FVector Was = Stand->GetComponentLocation();
	Here.Player->SetActorLocation(Here.Player->GetActorLocation() + FVector(5.0f * M, 0.0f, 0.0f));
	TestTrue(TEXT("it goes with the player"), (Stand->GetComponentLocation() - Was).Equals(FVector(5.0f * M, 0.0f, 0.0f), 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesScrap,
	"Cataclysm.MinionBodies.TheScrapOfAMachineLooksLikeTheMachineAndIsCreditedAsBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesScrap::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBody Rows[] = {{.TypeName = TEXT("Ballista"), .Parts = TurretParts},
										 {.SkillRow = TEXT("War_Spear_Ultimate"), .TypeName = TEXT("Ballista"), .Parts = WallParts}};
	const FCataclysmMinionBodies::FScopedRows Scoped(Rows);
	for (const TCHAR* Skill : {TEXT("War_Spear_Special"), TEXT("War_Spear_Ultimate")})
	{
		ACataclysmMinion* const Machine = Here.Make(TEXT("Ballista"));
		if (!TestNotNull(TEXT("set-up: a Ballista"), Machine))
		{
			return false;
		}
		Machine->SummoningSkillRow = FName(Skill);
		Here.Run(0.05f);
		const ACataclysmMinion* const Scrap = ACataclysmMinion::LeaveScrapTrapOf(Machine, 1.0f, 3.0f * M);
		Here.Run(0.05f);
		const UCataclysmMinionBodyComponent* const Was = ShownBy(*this, Machine);
		const UCataclysmMinionBodyComponent* const Is = ShownBy(*this, Scrap);
		if (!Was || !Is)
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: the same body"), Skill), Is->GetBody() == Was->GetBody());
		TestTrue(FString::Printf(TEXT("%s: no skill is written on the scrap"), Skill), Scrap->SummoningSkillRow.IsNone());
		Machine->Destroy();
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// What is no minion
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesWall,
	"Cataclysm.MinionBodies.AShieldWallShowsItsModelAndItsBlocksGoOnStopping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesWall::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBody Walls[] = {
		{.SkillRow = TEXT("War_Shield_Special"), .TypeName = FCataclysmMinionBodies::ShieldWall, .Parts = WallParts}};
	const TCHAR* const Cell = TEXT("Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50");
	const FCataclysmMinionBodies::FScopedRows Scoped(Walls);
	const UCataclysmSelfBuffSkill* const Skill =
		UseSkill<UCataclysmSelfBuffSkill>(Here.World, Here.Player, Cell, TEXT("War_Shield_Special"));
	ACataclysmTerrain* const Wall = Skill ? Skill->WallRaisedThisCast() : nullptr;
	const UInstancedStaticMeshComponent* const Blocks = Wall ? Wall->FindComponentByClass<UInstancedStaticMeshComponent>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a wall is raised"), Blocks))
	{
		return false;
	}
	Here.Run(0.05f);
	const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Wall);
	if (!TestTrue(TEXT("it shows its model"), Shown && Shown->GetBody() && Shown->GetParts().Num() == 2))
	{
		return false;
	}
	TestFalse(TEXT("and not its blocks"), Blocks->IsVisible());
	TestEqual(TEXT("which still stop everything"), static_cast<int32>(Blocks->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::QueryAndPhysics));
	const FVector Middle = (Wall->GetActorLocation() + Wall->FarEnd) * 0.5;
	TestEqual(TEXT("the model stands in the middle"), FVector::Dist2D(Shown->GetStand()->GetComponentLocation(), Middle), 0.0, 0.5);
	const FVector Front = Shown->GetStand()->GetForwardVector();
	TestTrue(TEXT("facing what the wall faces"), Front.Equals(Wall->ShelterFront, 0.01));
	Wall->SetLifeSpan(0.2f);
	Here.Run(0.4f);
	const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
	if (TestEqual(TEXT("its time run out, it is seen folding up"), Left.Num(), 1))
	{
		TestEqual(TEXT("as that"), static_cast<int32>(Left[0]->GetHow()), static_cast<int32>(ECataclysmBodyEnd::Expired));
		Left[0]->ShowAfter(0.3f);
		TestEqual(TEXT("its wing is shut again"), FMath::Abs(FRotator::NormalizeAxis(Left[0]->GetParts()[1]->GetComponentRotation().Yaw - Front.Rotation().Yaw)), 88.0, 0.5);
	}

	// CONTROL: a wall of another skill keeps its blocks.
	const UCataclysmSelfBuffSkill* const Other = UseSkill<UCataclysmSelfBuffSkill>(Here.World, Here.Player, Cell, TEXT("War_Test_Special"));
	const ACataclysmTerrain* const Plain = Other ? Other->WallRaisedThisCast() : nullptr;
	Here.Run(0.05f);
	TestTrue(TEXT("control: a wall with no model shows its blocks"), Plain && Plain->FindComponentByClass<UInstancedStaticMeshComponent>()->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesSword,
	"Cataclysm.MinionBodies.AThrownSwordIsSeenInTheFloorUntilItComesBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesSword::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBody Swords[] = {
		{.SkillRow = TEXT("War_Greatsword_Special"), .TypeName = FCataclysmMinionBodies::StandingSword, .Parts = SwordParts}};
	const FCataclysmMinionBodies::FScopedRows Scoped(Swords);
	const UCataclysmProjectileSkill* const Skill = UseSkill<UCataclysmProjectileSkill>(
		Here.World, Here.Player,
		TEXT("Range=12; Radius=1.5; Pierce=99; Speed=0; LandsAtAim=1; GroundRadius=2; GroundDuration=5; GroundPercent=20; "
			 "GroundAilment=Bleed; DisarmsUntilRecalled=1"),
		TEXT("War_Greatsword_Special"));
	const ACataclysmPlantedWeapon* Sword = nullptr;
	// THE ARM SWINGS FIRST: a player with a body throws at the end of the wind-up.
	for (int32 Step = 0; Skill && !Sword && Step < 40; ++Step)
	{
		Here.Run(0.05f);
		Sword = ACataclysmPlantedWeapon::HeldBy(Here.Player);
	}
	if (!TestNotNull(TEXT("set-up: a sword stands in the floor"), Sword))
	{
		return false;
	}
	Here.Run(0.05f);
	const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Sword);
	if (!TestTrue(TEXT("it is seen"), Shown && Shown->GetBody() && Shown->GetParts().Num() == 2 && Shown->GetParts()[0]->IsVisible()))
	{
		return false;
	}
	const FVector Flew = (Sword->GetActorLocation() - Here.Player->GetActorLocation()).GetSafeNormal2D();
	TestTrue(TEXT("slanting the way it flew"), Shown->GetStand()->GetForwardVector().Equals(Flew, 0.01));
	Here.Run(5.2f);
	TestNull(TEXT("it comes back when it did before"), ACataclysmPlantedWeapon::HeldBy(Here.Player));
	const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
	if (TestEqual(TEXT("what it broke is seen a moment longer"), Left.Num(), 1))
	{
		TestEqual(TEXT("without the sword"), Left[0]->GetParts().Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesOfWar,
	"Cataclysm.MinionBodies.EveryMachineOfWarIsFoundByWhatPlacesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesOfWar::RunTest(const FString&)
{
	struct FPlaced
	{
		const TCHAR* Skill;
		const TCHAR* Type;
		const TCHAR* Damage;
		const TCHAR* Shows;
	};
	const FPlaced All[] = {
		{TEXT("War_Spear_Special"), TEXT("Ballista"), TEXT("None"), TEXT("War_Ballista_base")},
		{TEXT("War_Spear_Ultimate"), TEXT("Ballista"), TEXT("None"), TEXT("War_PlatedBallista_base")},
		{TEXT("War_Spear_Ultimate"), TEXT("SpikeTrap"), TEXT("None"), TEXT("War_SpikePost_post")},
		{TEXT("War_Crossbow_Special"), TEXT("BoltTurret"), TEXT("None"), TEXT("War_BoltTurret_post")},
		{TEXT("War_Spear_Heavy"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_DentedPlate_plate")},
		{TEXT("War_Dagger_Heavy"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_GutWire_peg1")},
		{TEXT("War_Dagger_Special"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_Mine_earth")},
		{TEXT("War_Dagger_Ultimate"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_KnifePot_pot")},
		{TEXT("War_Dagger_Movement"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_BladeTrap_base")},
		{TEXT("War_Whip_Special"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_Winch_frame")},
		{TEXT("War_Crossbow_Movement"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_TripMine_box")},
		{TEXT("War_Crossbow_Ultimate"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_TailMine_tail")},
		{TEXT("War_2H_Crossbow_Special"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_BoltTrap_base")},
		{TEXT("War_Shield_Special"), FCataclysmMinionBodies::ShieldWall, TEXT("None"), TEXT("War_ShieldWall_shield")},
		{TEXT("War_Shield_Special"), FCataclysmMinionBodies::ShieldWallRound, TEXT("None"), TEXT("War_ShieldWallRound_shield")},
		{TEXT("War_Greatsword_Special"), FCataclysmMinionBodies::StandingSword, TEXT("None"), TEXT("War_StandingSword_sword")},
		{TEXT("War_Greatsword_Special"), FCataclysmMinionBodies::StandingSplinters, TEXT("None"), TEXT("War_StandingSword_splinters")},
		{TEXT("War_Greatsword_Support"), FCataclysmMinionBodies::PlantedBanner, TEXT("None"), TEXT("War_Banner_pole")},
		{TEXT("None"), TEXT("SkillTrap"), TEXT("War"), TEXT("War_TrapLid_frame")},
		{TEXT("None"), TEXT("SkillGadget"), TEXT("War"), TEXT("War_Gadget_frame")},
		{TEXT("None"), TEXT("SkillTrap"), TEXT("Death"), TEXT("Device_IronJaw_frame")},
		{TEXT("None"), TEXT("SkillGadget"), TEXT("Demonic"), TEXT("Device_LanternStaff_staff")},
	};
	for (const FPlaced& Each : All)
	{
		const FCataclysmMinionBody* const Body = FCataclysmMinionBodies::Find(FName(Each.Skill), Each.Type, FName(Each.Damage));
		const FString Shows = Body && !Body->Parts.IsEmpty() ? FString(Body->Parts[0].Mesh) : FString();
		TestTrue(FString::Printf(TEXT("%s, %s: %s"), Each.Skill, Each.Type, *Shows), Shows.EndsWith(FString(TEXT(".SM_")) + Each.Shows));
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// Walkers
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesWalk,
	"Cataclysm.MinionBodies.AWalkersFeetFollowItsPace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesWalk::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Walker = Here.MakeDressed(TEXT("BarrowGuard"));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Walker);
	if (!Shown)
	{
		return false;
	}
	TestFalse(TEXT("it stands"), Shown->Walks());
	Walker->GetCharacterMovement()->Velocity = FVector(250.0f, 0.0f, 0.0f);
	Walker->SetActorLocation(Walker->GetActorLocation() + FVector(5.0f, 0.0f, 0.0f));
	TestTrue(TEXT("it walks once it moves"), Shown->Walks());
	TestEqual(TEXT("at half the pace of its clip, half as fast"), UCataclysmCreatureAnimInstance::LoopPlayRate(Shown->GetSkeletal()), 0.5f, 0.01f);
	Walker->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	Here.Run(UCataclysmMinionBodyComponent::StepSeconds + 0.05f);
	TestFalse(TEXT("and stands again when it stops, though nothing moved it"), Shown->Walks());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesThrows,
	"Cataclysm.MinionBodies.ABoltIsSeenToLeaveTheMouthAndFliesAsBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesThrows::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Mage = Here.MakeDressed(TEXT("SkeletalMage"));
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(13.0f * M, 0.0f, 0.0f));
	if (!ShownBy(*this, Mage) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Mage);
	StopBrain(*Enemy);
	Mage->SetActorRotation(FRotator::ZeroRotator);
	Mage->FireShotOfBolts(Enemy, {});
	ACataclysmProjectile* const Bolt =
		Mage->BoltsOfTheLastShot.IsEmpty() ? nullptr : Cast<ACataclysmProjectile>(Mage->BoltsOfTheLastShot[0].Get());
	if (!TestNotNull(TEXT("set-up: it fires a bolt"), Bolt))
	{
		return false;
	}
	const FVector Middle = Mage->GetActorLocation();
	const FVector Mouth = Middle + FVector(57.0f, 0.0f, 146.0f - Mage->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	TestTrue(TEXT("the bolt itself begins at the middle of the one that fires it"), Bolt->GetActorLocation().Equals(Middle, 0.5));
	TestTrue(TEXT("and is seen at the mouth"), Bolt->PlaceholderBody->GetComponentLocation().Equals(Mouth, 0.5));

	// BY HAND, A SIXTIETH OF A SECOND AT A TIME, until it has flown a metre and until it has flown three.
	const auto FlyTo = [&](float Cm)
	{
		for (int32 Step = 0; Step < 60 && FVector::Dist(Middle, Bolt->GetActorLocation()) < Cm; ++Step)
		{
			Bolt->Step(1.0f / 60.0f);
		}
	};
	FlyTo(1.0f * M);
	const FVector Beside = Bolt->PlaceholderBody->GetComponentLocation() - Bolt->GetActorLocation();
	TestTrue(TEXT("a metre on it is seen nearer to its line"), Beside.Size() > 1.0 && Beside.Size() < (Mouth - Middle).Size() - 10.0);
	FlyTo(3.0f * M);
	Bolt->Step(1.0f / 60.0f);
	TestTrue(TEXT("three metres on it is seen where it is"),
			 Bolt->PlaceholderBody->GetComponentLocation().Equals(Bolt->GetActorLocation(), 0.1));
	TestTrue(TEXT("and it has flown straight at the enemy"),
			 FMath::IsNearlyEqual(Bolt->GetActorLocation().Y, Middle.Y, 0.5) && FMath::IsNearlyEqual(Bolt->GetActorLocation().Z, Middle.Z, 0.5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesComesWithTheBlow,
	"Cataclysm.MinionBodies.AMachineItsPlayerStrikesUpIsSeenWithTheBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The rule places it as the button is pressed; it is seen when the movement strikes, or when it fires or goes itself. */
bool FCataclysmBodiesComesWithTheBlow::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const FCataclysmMinionBody Rows[] = {
		{.TypeName = TEXT("Ballista"), .Parts = TurretParts, .RocksBackCm = 14.0f, .bComesWithTheBlow = true}};
	const FCataclysmMinionBodies::FScopedRows Waiting(Rows);
	const auto IsSeen = [](const UCataclysmMinionBodyComponent& Shown) { return Shown.PartIsSeenNow(0) || Shown.PartIsSeenNow(1) || Shown.PartIsSeenNow(2); };

	ACataclysmMinion* const AtOnce = Here.MakeDressed(TEXT("Ballista"));
	const UCataclysmMinionBodyComponent* const ShownAtOnce = ShownBy(*this, AtOnce);
	if (!ShownAtOnce)
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: placed while nobody swings it is there at once"), IsSeen(*ShownAtOnce));

	Here.Player->PlayAttackAnimation();
	const float BlowIn = Here.Player->SecondsUntilTheSwingConnects();
	if (!TestTrue(TEXT("set-up: the player swings"), BlowIn > 0.12f))
	{
		return false;
	}
	ACataclysmMinion* const Machine = Here.MakeDressed(TEXT("Ballista"), FVector(5.0f * M, 3.0f * M, 0.0f));
	ACataclysmMinion* const Fires = Here.Make(TEXT("Ballista"), FVector(5.0f * M, 6.0f * M, 0.0f));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Machine);
	if (!Shown || !TestNotNull(TEXT("set-up: a second"), Fires))
	{
		return false;
	}
	TestFalse(TEXT("**PLACED IN THE MOMENT THE SWING BEGINS IT IS NOT SEEN YET**"), IsSeen(*Shown));
	TestFalse(TEXT("nor drawn"), Shown->GetParts()[0]->IsVisible());
	TestTrue(TEXT("and it asks again each frame"), Shown->IsComponentTickEnabled());
	Here.Run(BlowIn - 0.05f + 0.02f);
	TestTrue(TEXT("**WITH THE BLOW IT IS**"), IsSeen(*Shown));
	TestTrue(TEXT("and begins to unfold then"), Shown->PartPlaceNow(1).GetLocation().Z < 40.0);
	Here.Run(0.5f);
	TestEqual(TEXT("and stands open in its own time"), Shown->PartPlaceNow(1).GetLocation().Z, 60.0, 0.01);

	Here.Player->PlayAttackAnimation();
	ACataclysmMinion* const Early = Here.MakeDressed(TEXT("Ballista"), FVector(5.0f * M, 9.0f * M, 0.0f));
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(9.0f * M, 9.0f * M, 0.0f));
	const UCataclysmMinionBodyComponent* const ShownEarly = ShownBy(*this, Early);
	if (!ShownEarly || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Early);
	StopBrain(*Enemy);
	TestFalse(TEXT("CONTROL: not seen yet"), IsSeen(*ShownEarly));
	Early->FireShotOfBolts(Enemy, {});
	TestTrue(TEXT("**NO BOLT COMES FROM A MACHINE NOBODY SEES**"), IsSeen(*ShownEarly));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesItsOwnBoltFlies,
	"Cataclysm.MinionBodies.TheBoltThatLayReadyIsTheOneThatFlies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesItsOwnBoltFlies::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Machine = Here.MakeDressed(TEXT("Ballista"));
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(5.0f * M, 12.0f * M, 0.0f));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Machine);
	if (!Shown || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Machine);
	StopBrain(*Enemy);
	Here.Run(1.0f);
	Machine->FireShotOfBolts(Enemy, {});
	ACataclysmProjectile* const Bolt =
		Machine->BoltsOfTheLastShot.IsEmpty() ? nullptr : Cast<ACataclysmProjectile>(Machine->BoltsOfTheLastShot[0].Get());
	if (!TestNotNull(TEXT("set-up: it fires a bolt"), Bolt))
	{
		return false;
	}
	TestFalse(TEXT("the one on the machine is gone"), Shown->PartIsSeenNow(2));
	TestEqual(TEXT("**AND THE ONE IN THE AIR IS ITS MODEL**"), Bolt->PlaceholderBody->GetStaticMesh()->GetPathName(), FString(Cube));
	TestTrue(TEXT("as large"), Bolt->PlaceholderBody->GetComponentScale().Equals(FVector::OneVector, 0.001));
	// 40 CM AHEAD OF THE MIDDLE AND 60 UP, turned to the enemy, who stands to the machine's left.
	const FVector Lay = Shown->GetStand()->GetComponentLocation() + FVector(0.0, 40.0, 60.0);
	TestTrue(TEXT("**BEGINNING WHERE IT LAY**"), Bolt->PlaceholderBody->GetComponentLocation().Equals(Lay, 2.0));
	for (int32 Step = 0; Step < 120 && FVector::Dist(Machine->GetActorLocation(), Bolt->GetActorLocation()) < 3.0f * M; ++Step)
	{
		Bolt->Step(1.0f / 60.0f);
	}
	Bolt->Step(1.0f / 60.0f);
	TestTrue(TEXT("and three metres on it is on the line that strikes"),
			 Bolt->PlaceholderBody->GetComponentLocation().Equals(Bolt->GetActorLocation(), 0.1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesTold,
	"Cataclysm.MinionBodies.AMaterialThatAsksIsToldWhenItsBodyFallsApart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesTold::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Guard = Here.MakeDressed(TEXT("BarrowGuard"));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Guard);
	UMaterialInterface* const Asks = LoadObject<UMaterialInterface>(nullptr, FCataclysmSkillBodies::EmbersPath);
	if (!Shown || !TestNotNull(TEXT("set-up: a material with the number FallsAt"), Asks))
	{
		return false;
	}
	USkeletalMeshComponent* const Figure = Shown->GetSkeletal();
	if (!TestTrue(TEXT("set-up: a figure with two materials"), Figure && Figure->GetNumMaterials() >= 2))
	{
		return false;
	}
	UMaterialInterface* const DoesNotAsk = Figure->GetMaterial(1);
	float Was = 0.0f;
	TestFalse(TEXT("set-up: the second has no such number"), DoesNotAsk->GetScalarParameterValue(FCataclysmMinionBodies::FallsAtNumber, Was));
	Figure->SetMaterial(0, Asks);
	CataclysmTestWorld::RunClock(Here.World, 0.5f);
	const float Now = static_cast<float>(Here.World->GetTimeSeconds());
	Guard->HandleDeath();
	const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
	if (!TestEqual(TEXT("it leaves its remains"), Left.Num(), 1) || !TestNotNull(TEXT("with bones"), Left[0]->GetSkeletal()))
	{
		return false;
	}
	float Told = -1.0f;
	TestTrue(TEXT("the material of the remains has the number"),
			 Left[0]->GetSkeletal()->GetMaterial(0)->GetScalarParameterValue(FCataclysmMinionBodies::FallsAtNumber, Told));
	TestEqual(TEXT("and it is the second in which it fell"), Told, Now, 0.001f);
	TestTrue(TEXT("the other material is the one it was"), Left[0]->GetSkeletal()->GetMaterial(1) == DoesNotAsk);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesApart,
	"Cataclysm.MinionBodies.TwoThatWaitSideBySideNeverMoveTogether",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesApart::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	TArray<const USkeletalMeshComponent*> Figures;
	for (int32 Made = 0; Made < 3; ++Made)
	{
		const UCataclysmMinionBodyComponent* const Shown =
			ShownBy(*this, Here.MakeDressed(TEXT("BarrowGuard"), FVector(5.0f * M, 3.0f * M * Made, 0.0f)));
		if (!Shown)
		{
			return false;
		}
		Figures.Add(Shown->GetSkeletal());
	}
	for (int32 One = 0; One < Figures.Num(); ++One)
	{
		for (int32 Other = One + 1; Other < Figures.Num(); ++Other)
		{
			const UCataclysmCreatureAnimInstance* const A = UCataclysmCreatureAnimInstance::On(Figures[One]);
			const UCataclysmCreatureAnimInstance* const B = UCataclysmCreatureAnimInstance::On(Figures[Other]);
			if (!TestTrue(TEXT("set-up: both play a loop"), A && B && A->GetLoopClip() && A->GetLoopClip() == B->GetLoopClip()))
			{
				return false;
			}
			const float Length = A->GetLoopClip()->GetPlayLength();
			const float Between = FMath::Abs(A->GetLoopStartSeconds() - B->GetLoopStartSeconds());
			TestTrue(TEXT("a fifth of the clip or more lies between them"), FMath::Min(Between, Length - Between) > 0.2f * Length);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesRaised,
	"Cataclysm.MinionBodies.OneThatARuleRaisedRisesInItsOwnTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesRaised::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const auto RateOf = [&](bool bRaised, float& OutLength)
	{
		ACataclysmMinion* const Made = Here.Make(TEXT("Husk"), FVector(5.0f * M, bRaised ? 4.0f * M : 0.0f, 0.0f));
		if (Made && bRaised)
		{
			// AS THE RULES DO, in the frame it is made in.
			Made->RisenAtSeconds = static_cast<float>(Here.World->GetTimeSeconds());
		}
		Here.Run(0.05f);
		const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Made);
		const UAnimInstance* const Plays = Shown ? Shown->GetSkeletal()->GetAnimInstance() : nullptr;
		const UAnimMontage* const Rising = Plays ? Plays->GetCurrentActiveMontage() : nullptr;
		OutLength = Rising ? Rising->GetPlayLength() : 0.0f;
		return Shown ? UCataclysmCreatureAnimInstance::OneShotPlayRate(Shown->GetSkeletal()) : 0.0f;
	};
	float Length = 0.0f;
	TestEqual(TEXT("one a skill placed rises as its clip was made"), RateOf(/*bRaised=*/false, Length), 1.0f, 0.001f);
	const float Raised = RateOf(/*bRaised=*/true, Length);
	TestTrue(TEXT("set-up: its clip is longer than the time it has"), Length > 0.3f);
	TestEqual(TEXT("one a rule raised is up in 0.25 s"), Length / FMath::Max(Raised, 0.001f), 0.25f, 0.005f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesStrike,
	"Cataclysm.MinionBodies.AClipStrikesAsTheBlowLandsAndTheBlowNeverWaits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesStrike::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Walker = Here.MakeDressed(TEXT("BarrowGuard"));
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(6.5f * M, 0.0f, 0.0f));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Walker);
	if (!Shown || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Walker);
	StopBrain(*Enemy);
	UAnimInstance* const Plays = Shown->GetSkeletal()->GetAnimInstance();
	if (!TestNotNull(TEXT("set-up: something plays its clips"), Plays))
	{
		return false;
	}
	const UAbilitySystemComponent* const Its = Enemy->GetAbilitySystemComponent();
	const auto Health = [Its]() { return Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); };

	const float Before = Health();
	Walker->AttackTarget(Enemy);
	TestTrue(TEXT("the blow lands in the call that orders it"), Health() < Before);
	const UAnimMontage* const First = Plays->GetCurrentActiveMontage();
	if (!TestNotNull(TEXT("the first blow is shown"), First))
	{
		return false;
	}
	TestTrue(TEXT("from its strike on"), Plays->Montage_GetPosition(First) > 0.0f);
	TestEqual(TEXT("which is now"), Shown->StrikesAt(), static_cast<double>(Here.World->GetTimeSeconds()), 0.001);

	// THE NEXT BLOW'S CLIP BEGINS BEFORE THE BLOW, and is timed to strike as it is due.
	const double Due = Here.World->GetTimeSeconds() + Walker->SecondsBetweenAttacks();
	Here.Run(Walker->SecondsBetweenAttacks() - 0.05f);
	TestEqual(TEXT("the next one strikes as its blow is due"), Shown->StrikesAt(), Due, 0.06);
	const UAnimMontage* const Second = Plays->GetCurrentActiveMontage();
	TestTrue(TEXT("with a swing of its own"), Second && Second != First);
	Here.Run(0.05f);
	Walker->AttackTarget(Enemy);
	TestTrue(TEXT("and the blow does not begin it over again"), Plays->GetCurrentActiveMontage() == Second);

	// AN ENEMY THAT IS GONE IS NOT SWUNG AT.
	const double Last = Shown->StrikesAt();
	Enemy->SetActorLocation(FVector(50.0f * M, 0.0f, 0.0f));
	Here.Run(Walker->SecondsBetweenAttacks());
	TestEqual(TEXT("nobody in reach, no swing"), Shown->StrikesAt(), Last, 0.001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesFlinch,
	"Cataclysm.MinionBodies.ABlowShakesAMinionAtMostOnceInOneAndAHalfSecondsAndNeverWhileItStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Every blow here is an enemy's own ordinary attack, so the way from the damage to the body is walked too. CONTROLS: each blow takes health. */
bool FCataclysmBodiesFlinch::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	ACataclysmMinion* const Struck = Here.MakeDressed(TEXT("BarrowGuard"));
	ACataclysmMinion* const Plain = Here.MakeDressed(TEXT("SkeletalMage"), FVector(5.0f * M, 5.0f * M, 0.0f));
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(6.5f * M, 0.0f, 0.0f));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Struck);
	const UCataclysmMinionBodyComponent* const PlainShown = ShownBy(*this, Plain);
	if (!Shown || !PlainShown || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Struck);
	StopBrain(*Plain);
	StopBrain(*Enemy);
	Enemy->SetAttackDamage(100.0f);
	for (const ACataclysmMinion* const One : {Struck, Plain})
	{
		UAbilitySystemComponent* const Its = One->GetAbilitySystemComponent();
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
	}
	const auto Blow = [this, Enemy](ACataclysmMinion& At)
	{
		const UAbilitySystemComponent* const Its = At.GetAbilitySystemComponent();
		const float Before = Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		Enemy->ACataclysmEnemyCharacter::AttackTarget(&At);
		TestTrue(TEXT("CONTROL: the blow takes health"), Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) < Before);
	};
	const auto Now = [&Here]() { return static_cast<double>(Here.World->GetTimeSeconds()); };

	TestTrue(TEXT("nothing has shaken it yet"), Shown->LastFlinchedAt() < 0.0);
	Blow(*Struck);
	const double First = Now();
	TestEqual(TEXT("**A BLOW SHAKES IT**"), Shown->LastFlinchedAt(), First, 0.001);
	Here.Run(1.0f);
	Blow(*Struck);
	TestEqual(TEXT("**a second later it is not shaken again**"), Shown->LastFlinchedAt(), First, 0.001);
	Here.Run(0.6f);
	Blow(*Struck);
	const double Second = Now();
	TestEqual(TEXT("and 1.6 seconds later it is"), Shown->LastFlinchedAt(), Second, 0.001);

	Here.Run(2.0f);
	Struck->AttackTarget(Enemy);
	TestTrue(TEXT("set-up: it strikes"), UCataclysmCreatureAnimInstance::PlaysAOneShot(Shown->GetSkeletal()));
	Blow(*Struck);
	TestEqual(TEXT("**NEVER WHILE IT STRIKES**"), Shown->LastFlinchedAt(), Second, 0.001);

	Blow(*Plain);
	TestTrue(TEXT("one whose body has no such movement is not shaken"), PlainShown->LastFlinchedAt() < 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesJolt,
	"Cataclysm.MinionBodies.AFlinchMovesTheTrunkAndLeavesTheHipsAndLegsToTheWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Two figures play one walk, and one of them is jolted by a clip made here: it bends the lowest bone of the back by 40 degrees and the left thigh too, in 0.2 s. */
bool FCataclysmBodiesJolt::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	using Anim = UCataclysmCreatureAnimInstance;
	USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	UAnimSequence* const Walk = LoadObject<UAnimSequence>(nullptr, Walks);
	if (!TestTrue(TEXT("set-up: the player's mesh and its walk"), Mesh && Walk))
	{
		return false;
	}
	const FName Back(TEXT("spine_01"));
	const FName Thigh(TEXT("thigh_l"));
	UAnimSequence* const Jolt = NewObject<UAnimSequence>(GetTransientPackage());
	{
		const FReferenceSkeleton& Bones = Mesh->GetSkeleton()->GetReferenceSkeleton();
		Jolt->SetSkeleton(Mesh->GetSkeleton());
		IAnimationDataController& Writes = Jolt->GetController();
		Writes.InitializeModel();
		Writes.OpenBracket(FText::FromString(TEXT("a test's clip")), /*bShouldTransact=*/false);
		Writes.SetFrameRate(FFrameRate(30, 1), false);
		Writes.SetNumberOfFrames(FFrameNumber(6), false);
		for (const FName Bone : {Back, Thigh})
		{
			const FTransform Rest = Bones.GetRefBonePose()[Bones.FindBoneIndex(Bone)];
			TArray<FVector> Places;
			TArray<FQuat> Turns;
			TArray<FVector> Sizes;
			for (int32 Key = 0; Key <= 6; ++Key)
			{
				Places.Add(Rest.GetLocation());
				Turns.Add(FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Key == 0 || Key == 6 ? 0.0 : 40.0)) * Rest.GetRotation());
				Sizes.Add(FVector::OneVector);
			}
			Writes.AddBoneCurve(Bone, false);
			Writes.SetBoneTrackKeys(Bone, Places, Turns, Sizes, false);
		}
		Writes.NotifyPopulated();
		Writes.CloseBracket(false);
	}
	const FBodiesWorld Here;
	const auto Figure = [&Here, Mesh, Walk]()
	{
		USkeletalMeshComponent* const Made = NewObject<USkeletalMeshComponent>(Here.Player);
		Made->SetSkeletalMeshAsset(Mesh);
		Made->RegisterComponentWithWorld(Here.World);
		Anim::UseOn(Made);
		Anim::PlayLoop(Made, Walk, /*bLooping=*/true, /*PlayRate=*/1.0f);
		return Made;
	};
	USkeletalMeshComponent* const Shaken = Figure();
	USkeletalMeshComponent* const Twin = Figure();
	const auto Pass = [Shaken, Twin](float Seconds)
	{
		for (USkeletalMeshComponent* const One : {Shaken, Twin})
		{
			One->TickAnimation(Seconds, /*bNeedsValidRootMotion=*/false);
			One->RefreshBoneTransforms(nullptr);
		}
	};
	const auto Off = [Shaken, Twin](FName Bone)
	{
		return FVector::Dist(Shaken->GetSocketTransform(Bone, RTS_Component).GetLocation(), Twin->GetSocketTransform(Bone, RTS_Component).GetLocation());
	};
	const FName Head(TEXT("head"));
	const FName Foot(TEXT("foot_l"));
	Pass(0.1f);
	TestTrue(TEXT("CONTROL: the two walk alike"), Off(Head) < 0.01 && Off(Foot) < 0.01);
	const FVector FootBefore = Shaken->GetSocketTransform(Foot, RTS_Component).GetLocation();
	TestEqual(TEXT("it says how long it lasts"), Anim::JoltOver(Shaken, Jolt, Back), 0.2f, 0.001f);
	Pass(0.1f);
	TestTrue(FString::Printf(TEXT("**THE SKULL IS JOLTED**: %.1f cm"), Off(Head)), Off(Head) > 15.0);
	TestTrue(FString::Printf(TEXT("**THE LEGS WALK ON**: %.3f cm off"), Off(Foot)), Off(Foot) < 0.01);
	TestTrue(TEXT("CONTROL: and they do walk"), FVector::Dist(FootBefore, Shaken->GetSocketTransform(Foot, RTS_Component).GetLocation()) > 2.0);
	Pass(0.15f);
	TestTrue(TEXT("it is over when its clip is"), Off(Head) < 0.01);
	Anim::JoltOver(Shaken, Jolt, Back);
	Pass(0.06f);
	TestTrue(TEXT("CONTROL: a second one is seen"), Off(Head) > 15.0);
	Anim::StopJolt(Shaken);
	Pass(0.06f);
	TestTrue(TEXT("**AND A BLOW OF ITS OWN ENDS IT AT ONCE**"), Off(Head) < 0.01);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// How it ends
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesEnds,
	"Cataclysm.MinionBodies.AMinionsEndIsSeenAndOneThatIsClearedAwayJustGoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesEnds::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const auto Ends = [this, &Here](const TCHAR* What, const TCHAR* Type, TFunctionRef<void(ACataclysmMinion&)> How,
									TOptional<ECataclysmBodyEnd> Expected)
	{
		for (ACataclysmBodyRemains* Old : Here.Remains())
		{
			Old->Destroy();
		}
		ACataclysmMinion* const Minion = Here.MakeDressed(Type);
		if (!ShownBy(*this, Minion))
		{
			return;
		}
		Here.Run(0.5f);
		How(*Minion);
		const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
		TestEqual(FString::Printf(TEXT("%s: what is left to see"), What), Left.Num(), Expected ? 1 : 0);
		if (Expected && Left.Num() == 1)
		{
			TestEqual(FString::Printf(TEXT("%s: its kind"), What), static_cast<int32>(Left[0]->GetHow()), static_cast<int32>(*Expected));
			TestTrue(FString::Printf(TEXT("%s: for a second at most"), What),
					 Left[0]->GetLifeSpan() > 0.0f && Left[0]->GetLifeSpan() <= ACataclysmBodyRemains::MostSeconds);
			TestFalse(FString::Printf(TEXT("%s: nothing touches it"), What), Left[0]->GetActorEnableCollision());
		}
	};
	Ends(TEXT("a machine killed"), TEXT("Ballista"), [](ACataclysmMinion& Each) { Each.HandleDeath(); }, ECataclysmBodyEnd::Killed);
	Ends(TEXT("a walker killed"), TEXT("BarrowGuard"), [](ACataclysmMinion& Each) { Each.HandleDeath(); }, ECataclysmBodyEnd::Killed);
	Ends(TEXT("its time run out"), TEXT("Ballista"), [](ACataclysmMinion& Each) { Each.LifeSpanExpired(); }, ECataclysmBodyEnd::Expired);
	Ends(TEXT("exploded"), TEXT("BarrowGuard"), [](ACataclysmMinion& Each) { Each.ExplodeSetOffBy(nullptr); Each.Destroy(); },
		 ECataclysmBodyEnd::Explodes);
	Ends(TEXT("cleared with its floor"), TEXT("Ballista"), [](ACataclysmMinion& Each) { Each.Destroy(); }, {});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesRemainsAreFew,
	"Cataclysm.MinionBodies.NoMoreThanTwelveEndsAreSeenAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesRemainsAreFew::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	TArray<ACataclysmMinion*> Many;
	for (int32 Index = 0; Index < ACataclysmBodyRemains::MostAtOnce + 3; ++Index)
	{
		Many.Add(Here.Make(TEXT("Ballista"), FVector(5.0f * M + 2.0f * M * Index, 0.0f, 0.0f)));
	}
	Here.Run(0.05f);
	for (ACataclysmMinion* Each : Many)
	{
		if (!TestNotNull(TEXT("set-up: a Ballista"), Each))
		{
			return false;
		}
		Each->HandleDeath();
	}
	TestEqual(TEXT("the oldest have gone"), Here.Remains().Num(), ACataclysmBodyRemains::MostAtOnce);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesFallApart,
	"Cataclysm.MinionBodies.PartsFallAwayAndSinkAndABodyThatExplodesIsDrawnTogether",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesFallApart::RunTest(const FString&)
{
	const FTransform From(FVector(30.0f, 0.0f, 80.0f));
	const FVector Middle = FVector::ZeroVector;
	const auto At = [&](ECataclysmBodyEnd How, float Share) { return ACataclysmBodyRemains::PlaceOf(From, Middle, 0, How, Share); };
	TestTrue(TEXT("it begins where the part was"), At(ECataclysmBodyEnd::Killed, 0.0f).Equals(From, 0.01));
	const FVector Lies = At(ECataclysmBodyEnd::Killed, 0.6f).GetLocation();
	TestTrue(TEXT("it falls away and down"), Lies.X > 60.0 && FMath::Abs(Lies.Z) < 0.1);
	TestTrue(TEXT("and sinks"), At(ECataclysmBodyEnd::Killed, 1.0f).GetLocation().Z < -30.0);
	const FTransform Drawn = At(ECataclysmBodyEnd::Explodes, 1.0f);
	TestTrue(TEXT("before a blast it is drawn together"), Drawn.GetLocation().X < 20.0 && Drawn.GetScale3D().X < 0.6);
	TestTrue(TEXT("a used-up trap falls nowhere"), At(ECataclysmBodyEnd::SetOff, 0.5f).Equals(From, 0.01));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// No rule reads it
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesChangeNoRule,
	"Cataclysm.MinionBodies.AMinionWithABodyFollowsTheSameRulesAsOneWithTheCone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesChangeNoRule::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	for (const TCHAR* Type : {TEXT("Ballista"), TEXT("SkillTrap"), TEXT("BarrowGuard")})
	{
		// ONE LINE FOR EACH THING A RULE READS, taken first with the body and then with the cone.
		TArray<FString> Said[2];
		for (const bool bCone : {false, true})
		{
			const FBodiesWorld Here;
			TOptional<FCataclysmMinionBodies::FScopedRows> NoRows;
			if (bCone)
			{
				NoRows.Emplace(TConstArrayView<FCataclysmMinionBody>());
			}
			ACataclysmMinion* const Minion = Here.MakeDressed(Type);
			ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(6.5f * M, 0.0f, 0.0f));
			if (!TestNotNull(TEXT("set-up: a minion"), Minion) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
			{
				return false;
			}
			const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Minion);
			TestEqual(FString::Printf(TEXT("control: %s shows a body"), Type), Shown && Shown->GetBody(), !bCone);
			TArray<FString>& Lines = Said[bCone ? 1 : 0];
			const auto Say = [&Lines](const TCHAR* What, double Is) { Lines.Add(FString::Printf(TEXT("%s %.3f"), What, Is)); };
			const UAbilitySystemComponent* const Its = Minion->GetAbilitySystemComponent();
			const UAbilitySystemComponent* const Theirs = Enemy->GetAbilitySystemComponent();
			const float Before = Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
			Say(TEXT("capsule radius"), Minion->GetCapsuleComponent()->GetScaledCapsuleRadius());
			Say(TEXT("capsule half height"), Minion->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			Say(TEXT("collision radius"), Minion->GetSimpleCollisionRadius());
			Say(TEXT("reach"), Minion->AttackReachCm());
			Say(TEXT("sight"), Minion->SightRadiusCm());
			Say(TEXT("seconds between attacks"), Minion->SecondsBetweenAttacks());
			Say(TEXT("walking pace"), Minion->GetCharacterMovement()->MaxWalkSpeed);
			Say(TEXT("damage"), Minion->OwnDamagePerHit);
			Say(TEXT("maximum health"), Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
			Say(TEXT("health"), Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()));
			Say(TEXT("life span"), Minion->GetLifeSpan());
			Say(TEXT("ticks"), Minion->IsActorTickEnabled());
			Say(TEXT("collides"), Minion->GetActorEnableCollision());
			Say(TEXT("place"), Minion->GetActorLocation().Z);
			Say(TEXT("yaw"), Minion->GetActorRotation().Yaw);
			// THE BOUNDS A RULE MAY ASK FOR are those of what collides.
			FVector Middle, Extent;
			Minion->GetActorBounds(/*bOnlyCollidingComponents=*/true, Middle, Extent);
			Say(TEXT("colliding bounds"), Extent.Size());
			// A BLOW'S DAMAGE IS ROLLED BY NOTHING FOR A MINION WITHOUT CRITICALS, so both worlds deal the same.
			Minion->AttackTarget(Enemy);
			Say(TEXT("dealt"), Before - Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()));
			Minion->HandleDeath();
			Say(TEXT("collides once dead"), Minion->GetActorEnableCollision());
			Say(TEXT("dead for"), Minion->GetLifeSpan());
		}
		if (TestEqual(TEXT("as many lines"), Said[0].Num(), Said[1].Num()))
		{
			for (int32 Index = 0; Index < Said[0].Num(); ++Index)
			{
				TestEqual(FString::Printf(TEXT("%s, line %d"), Type, Index), Said[0][Index], Said[1][Index]);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesFirstMoment,
	"Cataclysm.MinionBodies.ABodyIsNeverSeenInThePoseItWasBuiltIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesFirstMoment::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	const auto Hand = [](const USkeletalMeshComponent& Figure) { return Figure.GetSocketTransform(TEXT("hand_l"), RTS_Component).GetLocation(); };
	// NOTHING MOVES AN ANIMATION IN THIS WORLD, so what is read here is what the first picture would show.
	const auto Check = [this, &Hand](const TCHAR* Who, USkeletalMeshComponent& Figure)
	{
		const FVector Seen = Hand(Figure);
		Figure.TickAnimation(0.0f, /*bNeedsValidRootMotion=*/false);
		Figure.RefreshBoneTransforms(nullptr);
		const FVector First = Hand(Figure);
		TestTrue(FString::Printf(TEXT("%s is seen as its clip begins, %.1f cm from it"), Who, FVector::Dist(Seen, First)), FVector::Dist(Seen, First) < 0.5);
		const FVector Built = Figure.GetSkeletalMeshAsset()->GetComposedRefPoseMatrix(FName(TEXT("hand_l"))).GetOrigin();
		TestTrue(FString::Printf(TEXT("set-up: %s was built with its hand elsewhere"), Who), FVector::Dist(Built, First) > 10.0);
	};
	ACataclysmMinion* const Rises = Here.MakeDressed(TEXT("Husk"));
	const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Rises);
	if (!Shown || !TestNotNull(TEXT("set-up: it has bones"), Shown->GetSkeletal()))
	{
		return false;
	}
	Check(TEXT("one that rises"), *Shown->GetSkeletal());
	Here.MakeDressed(TEXT("BarrowGuard"))->HandleDeath();
	const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
	if (!TestEqual(TEXT("the other leaves its remains"), Left.Num(), 1) || !TestNotNull(TEXT("with bones"), Left[0]->GetSkeletal()))
	{
		return false;
	}
	Check(TEXT("one that falls apart"), *Left[0]->GetSkeletal());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesComeApart,
	"Cataclysm.MinionBodies.TheBonesOfDeathsServantsComeApartAsTheyFall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesComeApart::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	// THE GAME'S OWN ROWS, not the test's: whether a bone may leave its joint is said by the skeleton these meshes stand on.
	TArray<FCataclysmMinionBody> Real;
	for (const FCataclysmMinionBody* Row : FCataclysmMinionBodies::All())
	{
		Real.Add(*Row);
	}
	const FBodiesWorld Here;
	const FCataclysmMinionBodies::FScopedRows Scoped(Real);
	// THE TEST'S CLOCK MOVES NO ANIMATION (`RunClock` moves the time and the timers), so the seconds are given to the figure here.
	const auto HipToThigh = [](USkeletalMeshComponent& Figure, float Seconds)
	{
		Figure.TickAnimation(Seconds, /*bNeedsValidRootMotion=*/false);
		Figure.RefreshBoneTransforms(nullptr);
		return FVector::Dist(Figure.GetSocketTransform(TEXT("pelvis"), RTS_Component).GetLocation(),
							 Figure.GetSocketTransform(TEXT("thigh_l"), RTS_Component).GetLocation());
	};
	for (const TCHAR* const Servant : {TEXT("BarrowGuard"), TEXT("Husk"), TEXT("BoneReaper"), TEXT("SkeletalMage")})
	{
		const FCataclysmMinionBody* const Row = Real.FindByPredicate([Servant](const FCataclysmMinionBody& One) { return One.TypeName && FCString::Strcmp(One.TypeName, Servant) == 0; });
		if (!TestTrue(FString::Printf(TEXT("%s has a row with bones"), Servant), Row && Row->Skeletal))
		{
			continue;
		}
		if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(Row->Skeletal))))
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("the body of %s is not made yet"), Servant));
			continue;
		}
		ACataclysmMinion* const Stands = Here.MakeDressed(Servant);
		const UCataclysmMinionBodyComponent* const Shown = ShownBy(*this, Stands);
		if (!Shown || !TestNotNull(FString::Printf(TEXT("set-up: %s has bones"), Servant), Shown->GetSkeletal()))
		{
			return false;
		}
		// 10.2 CM IN THE SKELETON; 21 to 31 cm in the clips 0.3 s into the fall.
		TestTrue(FString::Printf(TEXT("%s holds together while it stands"), Servant), HipToThigh(*Shown->GetSkeletal(), 0.0f) < 12.0);
		Stands->HandleDeath();
		const TArray<ACataclysmBodyRemains*> Left = Here.Remains();
		if (!TestEqual(FString::Printf(TEXT("%s leaves its remains"), Servant), Left.Num(), 1) || !Left[0]->GetSkeletal())
		{
			return false;
		}
		const double Apart = HipToThigh(*Left[0]->GetSkeletal(), 0.3f);
		TestTrue(FString::Printf(TEXT("%s comes apart: the thigh is %.1f cm from the hip"), Servant, Apart), Apart > 18.0);
		Left[0]->Destroy();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesKeepTheirWeapon,
	"Cataclysm.MinionBodies.AWeaponStaysInTheHandBetweenTwoMovementsAndInOneThatKnowsNothingOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A long weapon hangs on a bone of the root's, not of the hand's. Two clips are made here: each turns the right arm in the shoulder
 * another way, and neither has a track for the weapon's bone. A third moves that bone 12 cm from its place at rest, which means that
 * the weapon lies 12 cm off in the hand. CONTROLS: the same body without the rule leaves the weapon hanging in the air, and the hand
 * is truly between its two places when the blend is measured.
 */
bool FCataclysmBodiesKeepTheirWeapon::RunTest(const FString&)
{
	using Anim = UCataclysmCreatureAnimInstance;
	USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!TestNotNull(TEXT("set-up: the player's mesh"), Mesh))
	{
		return false;
	}
	const FReferenceSkeleton& Bones = Mesh->GetSkeleton()->GetReferenceSkeleton();
	const auto Clip = [Mesh, &Bones](FName Bone, const FQuat& Turned, const FVector& Moved)
	{
		const FTransform Rest = Bones.GetRefBonePose()[Bones.FindBoneIndex(Bone)];
		UAnimSequence* const Made = NewObject<UAnimSequence>(GetTransientPackage());
		Made->SetSkeleton(Mesh->GetSkeleton());
		IAnimationDataController& Writes = Made->GetController();
		Writes.InitializeModel();
		Writes.OpenBracket(FText::FromString(TEXT("a test's clip")), /*bShouldTransact=*/false);
		Writes.SetFrameRate(FFrameRate(30, 1), false);
		Writes.SetNumberOfFrames(FFrameNumber(60), false);
		Writes.AddBoneCurve(Bone, false);
		TArray<FVector> Places;
		TArray<FQuat> Turns;
		TArray<FVector> Sizes;
		Places.Init(Rest.GetLocation() + Moved, 61);
		Turns.Init(Turned * Rest.GetRotation(), 61);
		Sizes.Init(FVector::OneVector, 61);
		Writes.SetBoneTrackKeys(Bone, Places, Turns, Sizes, false);
		Writes.NotifyPopulated();
		Writes.CloseBracket(false);
		return Made;
	};
	UAnimSequence* const Raised = Clip(TEXT("upperarm_r"), FQuat(FVector::XAxisVector, UE_DOUBLE_HALF_PI), FVector::ZeroVector);
	UAnimSequence* const Swung = Clip(TEXT("upperarm_r"), FQuat(FVector::YAxisVector, UE_DOUBLE_HALF_PI), FVector::ZeroVector);
	UAnimSequence* const Shifted = Clip(Anim::WeaponBone, FQuat::Identity, FVector(0.0f, 0.0f, 12.0f));

	const CataclysmMinionBodiesTest::FBodiesWorld Here;
	const auto Figure = [&Here, Mesh](bool bKeeps)
	{
		USkeletalMeshComponent* const Made = NewObject<USkeletalMeshComponent>(Here.Player);
		Made->SetSkeletalMeshAsset(Mesh);
		Made->RegisterComponentWithWorld(Here.World);
		Anim::UseOn(Made);
		if (bKeeps)
		{
			Anim::LetTheHandKeepItsWeapon(Made);
		}
		return Made;
	};
	const auto Pass = [](USkeletalMeshComponent& One, float Seconds)
	{
		One.TickAnimation(Seconds, /*bNeedsValidRootMotion=*/false);
		One.RefreshBoneTransforms(nullptr);
	};
	const auto Place = [](const USkeletalMeshComponent& One, FName Bone) { return One.GetSocketTransform(Bone, RTS_Component).GetLocation(); };
	const auto Gap = [&Place](const USkeletalMeshComponent& One) { return FVector::Dist(Place(One, Anim::HandBone), Place(One, Anim::WeaponBone)); };

	USkeletalMeshComponent* const Holds = Figure(/*bKeeps=*/true);
	USkeletalMeshComponent* const Without = Figure(/*bKeeps=*/false);
	for (USkeletalMeshComponent* const One : {Holds, Without})
	{
		Anim::PlayLoop(One, Raised, /*bLooping=*/true, /*PlayRate=*/1.0f);
		Pass(*One, 0.1f);
	}
	const FVector HandRaised = Place(*Holds, Anim::HandBone);
	TestTrue(FString::Printf(TEXT("CONTROL: without the rule the weapon hangs in the air, %.1f cm from the hand"), Gap(*Without)), Gap(*Without) > 25.0);
	TestTrue(FString::Printf(TEXT("**THE WEAPON IS IN THE HAND in a clip that knows nothing of it: %.2f cm"), Gap(*Holds)), Gap(*Holds) < 0.1);
	TestTrue(TEXT("and it is turned as the hand is"), Holds->GetSocketTransform(Anim::HandBone, RTS_Component).GetRotation().AngularDistance(
				 Holds->GetSocketTransform(Anim::WeaponBone, RTS_Component).GetRotation()) < 0.01);

	Anim::PlayOneShot(Holds, Swung, 1.0f, /*BlendInSeconds=*/0.2f, /*BlendOutSeconds=*/0.2f);
	Pass(*Holds, 0.1f);
	const FVector Between = Place(*Holds, Anim::HandBone);
	const double BetweenGap = Gap(*Holds);
	Pass(*Holds, 0.3f);
	const FVector HandSwung = Place(*Holds, Anim::HandBone);
	TestTrue(TEXT("CONTROL: in the middle of the blend the hand is at neither end"),
			 FVector::Dist(Between, HandRaised) > 10.0 && FVector::Dist(Between, HandSwung) > 10.0);
	TestTrue(FString::Printf(TEXT("**AND IT STAYS THERE IN THE MIDDLE OF A BLEND: %.2f cm"), BetweenGap), BetweenGap < 0.1);

	USkeletalMeshComponent* const Lies = Figure(/*bKeeps=*/true);
	Anim::PlayLoop(Lies, Shifted, /*bLooping=*/true, /*PlayRate=*/1.0f);
	Pass(*Lies, 0.1f);
	TestEqual(TEXT("**A CLIP SAYS HOW IT LIES IN THE HAND**: 12 cm off"), Gap(*Lies), 12.0, 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesFirstBlow,
	"Cataclysm.MinionBodies.WhatYouSummonStrikesFirstWhenItHasRisenAndLivesAsMuchLonger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * RULED 2026-12-23: what the player summons strikes or shoots for the first time when it has finished rising or unfolding, and
 * its time begins then. Two Barrow Guards, one made for 8 seconds and one that stands until it is destroyed, and a Ballista for
 * 8 seconds, each with the enemy in reach. CONTROLS: the Tyrant's minion, which does not rise, strikes at once; a rule cannot order a blow of
 * one that rises, and can when it stands.
 */
bool FCataclysmBodiesFirstBlow::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	// ONE ENEMY FOR ALL FOUR, and each in reach of it: a minion fights the enemy nearest to its PLAYER, so with an enemy each the
	// two furthest from the player walk to another's instead of striking.
	ACataclysmEnemyCharacter* const Enemy = Here.Enemy(FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	StopBrain(*Enemy);
	const auto Summon = [&Here](const TCHAR* Type, float AheadMetres, float AcrossMetres)
	{
		return ACataclysmMinion::Spawn(Here.Player, FVector(AheadMetres * M, AcrossMetres * M, 0.0f), /*Lifetime=*/8.0f, /*bBurns=*/false, Type);
	};
	ACataclysmMinion* const Limited = Summon(TEXT("BarrowGuard"), 5.0f, -1.2f);
	ACataclysmMinion* const Standing = Summon(TEXT("BarrowGuard"), 5.0f, 1.2f);
	ACataclysmMinion* const Machine = Summon(TEXT("Ballista"), 5.0f, 6.0f);
	ACataclysmMinion* const Stands = Summon(TEXT("TyrantsMinion"), 6.2f, 0.0f);
	if (!TestTrue(TEXT("set-up: all four"), Limited && Standing && Machine && Stands))
	{
		return false;
	}
	// AS EVERY SKILL MAKES ONE THAT STANDS.
	Standing->SetLifeSpan(0.0f);
	const auto Struck = [](const ACataclysmMinion* Each) { return Each->AttacksMade > 0 || !Each->BoltsOfTheLastShot.IsEmpty(); };

	const float GuardRises = ACataclysmMinion::SecondsToRise(TEXT("BarrowGuard"));
	const float BallistaUnfolds = ACataclysmMinion::SecondsToRise(TEXT("Ballista"));
	TestTrue(TEXT("set-up: both take their time"), GuardRises > 0.6f && BallistaUnfolds > 0.3f && BallistaUnfolds < GuardRises);
	TestEqual(TEXT("**THE GUARD LIVES LONGER BY WHAT IT NEEDS TO RISE**"), Limited->GetLifeSpan(), 8.0f + GuardRises, 0.001f);
	TestEqual(TEXT("**AND THE BALLISTA BY WHAT IT NEEDS TO UNFOLD**"), Machine->GetLifeSpan(), 8.0f + BallistaUnfolds, 0.001f);
	TestEqual(TEXT("CONTROL: the one that does not rise has its 8 seconds"), Stands->GetLifeSpan(), 8.0f, 0.001f);
	TestEqual(TEXT("what a second life would give is the 8 seconds alone"), Limited->GrantedLifetimeSeconds, 8.0f, 0.001f);
	TestFalse(TEXT("no rule can order a blow of one that rises"), Limited->AnswerWithItsOwnBlow(Enemy, 1.0f));
	TestFalse(TEXT("and an unfolding machine is none that can fire"), Machine->CanFireAShotAt(Enemy));

	Here.Run(0.35f);
	TestTrue(TEXT("CONTROL: the one that does not rise has struck"), Struck(Stands));
	TestFalse(TEXT("**THE BALLISTA HAS NOT SHOT WHILE IT UNFOLDS**"), Struck(Machine));
	Here.Run(0.4f);
	TestTrue(TEXT("**IT SHOOTS WHEN IT STANDS**"), Struck(Machine));
	TestFalse(TEXT("**THE GUARD HAS NOT STRUCK WHILE IT RISES**"), Struck(Limited));
	TestFalse(TEXT("**NOR HAS THE ONE THAT STANDS FOR GOOD**"), Struck(Standing));
	Here.Run(0.45f);
	TestTrue(TEXT("**THE GUARD STRIKES WHEN IT IS UP**"), Struck(Limited));
	TestTrue(TEXT("**AND SO DOES THE OTHER**"), Struck(Standing));
	TestTrue(TEXT("a rule can order it now"), Limited->AnswerWithItsOwnBlow(Enemy, 1.0f));
	TestEqual(TEXT("the one that stands for good still does"), Standing->GetLifeSpan(), 0.0f, 0.001f);

	// A RULE'S HUSK IS UP SOONER, and its life is longer by that alone.
	ACataclysmMinion* const Husk = Summon(TEXT("Husk"), 5.0f, 12.0f);
	if (!TestNotNull(TEXT("set-up: a husk"), Husk))
	{
		return false;
	}
	Husk->HasRisen();
	const float Raised = ACataclysmMinion::SecondsToRise(TEXT("Husk"), /*bRaisedByARule=*/true);
	TestTrue(TEXT("set-up: sooner than one a skill raises"), Raised > 0.0f && Raised < ACataclysmMinion::SecondsToRise(TEXT("Husk")));
	TestEqual(TEXT("**A RULE'S HUSK LIVES LONGER BY ITS SHORTER RISE**"), Husk->GetLifeSpan(), 8.0f + Raised, 0.001f);
	TestEqual(TEXT("**AND ACTS WHEN THAT IS OVER**"), Husk->ActsFromSeconds() - static_cast<float>(Here.World->GetTimeSeconds()), Raised, 0.001f);

	// ONE SENT TO CHARGE AS IT RISES IS UP AT ONCE, as Barrow Guard's enchantment says.
	ACataclysmMinion* const Charges = Summon(TEXT("BarrowGuard"), 5.0f, -12.0f);
	Charges->BeginMinionCharge(Charges->GetActorLocation() + FVector(5.0f * M, 0.0f, 0.0f), 800.0f,
									ECataclysmMinionChargeLays::TheSummonsEffects, /*bThroughBodies=*/true);
	TestFalse(TEXT("**A GUARD THAT CHARGES AS IT RISES IS UP**"), Charges->IsStillRising());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesUpInTime,
	"Cataclysm.MinionBodies.ABodyIsUpWhenTheRuleSaysItIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** `ACataclysmMinion::SecondsToRise` is a rule and a body is a picture: here the picture is held to the rule. */
bool FCataclysmBodiesUpInTime::RunTest(const FString&)
{
	int32 Rising = 0;
	for (const FCataclysmMinionBody* const Row : FCataclysmMinionBodies::All())
	{
		const FString Type = Row->TypeName ? Row->TypeName : TEXT("");
		const float Rule = ACataclysmMinion::SecondsToRise(Type);
		if (Row->Skeletal)
		{
			++Rising;
			TestTrue(FString::Printf(TEXT("%s has bones and rises, so the rule names it"), *Type), Rule > 0.0f);
			if (Row->Clips.RaisedRisesInSeconds > 0.0f)
			{
				TestEqual(FString::Printf(TEXT("%s: one a rule raised"), *Type), Row->Clips.RaisedRisesInSeconds,
						  ACataclysmMinion::SecondsToRise(Type, /*bRaisedByARule=*/true), 0.001f);
			}
			else
			{
				TestEqual(FString::Printf(TEXT("%s: one a rule raised takes as long"), *Type), Rule,
						  ACataclysmMinion::SecondsToRise(Type, /*bRaisedByARule=*/true), 0.001f);
			}
			if (!Row->Clips.Rises || !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(Row->Clips.Rises))))
			{
				CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("the movements of %s are not made yet"), *Type));
				continue;
			}
			const UAnimSequence* const Clip = LoadObject<UAnimSequence>(nullptr, Row->Clips.Rises);
			if (TestNotNull(FString::Printf(TEXT("%s: its rising"), *Type), Clip))
			{
				TestEqual(FString::Printf(TEXT("**%s RISES IN THE RULE'S SECONDS**"), *Type), Clip->GetPlayLength(), Rule, 0.02f);
			}
		}
		else if (Rule > 0.0f)
		{
			++Rising;
			float Unfolds = 0.0f;
			for (const FCataclysmBodyPart& Part : Row->Parts)
			{
				if (!Part.ClosedMoved.IsZero() || !Part.ClosedTurned.IsZero() || Part.ClosedSize != 1.0f)
				{
					Unfolds = FMath::Max(Unfolds, Part.Starts + Part.Lasts);
				}
			}
			TestEqual(FString::Printf(TEXT("**%s OF SKILL '%s' UNFOLDS IN THE RULE'S SECONDS**"), *Type, Row->SkillRow ? Row->SkillRow : TEXT("any")),
					  Unfolds, Rule, 0.001f);
		}
	}
	// THE EFFIGY OF DEATH'S CROSSBOW climbs out of its grave; above its body is held to this figure.
	TestEqual(TEXT("**THE EFFIGY IS UP AFTER 0.8 SECONDS**"), ACataclysmMinion::SecondsToRise(TEXT("Effigy")), 0.8f, 0.001f);
	TestEqual(TEXT("four of Death's servants, the Effigy, the Ballista three times, the Bolt Turret and the Imp's ten bodies"), Rising, 19);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodiesAfterALoad,
	"Cataclysm.MinionBodies.ALoadGivesAMinionWithSeveralBodiesTheOneItWore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodiesAfterALoad::RunTest(const FString&)
{
	using namespace CataclysmMinionBodiesTest;
	const FBodiesWorld Here;
	// THREE THAT FIT ALIKE, in place of the bodies of the other tests.
	const TArray<FCataclysmMinionBody> Three = {{.TypeName = TEXT("SkillGadget"), .Parts = TurretParts},
												{.TypeName = TEXT("SkillGadget"), .Parts = TrapParts},
												{.TypeName = TEXT("SkillGadget"), .Parts = LanternParts}};
	const FCataclysmMinionBodies::FScopedRows Instead(Three);

	TArray<FCataclysmSavedMinion> Records;
	TArray<const FCataclysmMinionBody*> Wore;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const ACataclysmMinion* const Made = Here.Make(TEXT("SkillGadget"), FVector(3.0f * M, (Index - 1) * 3.0f * M, 0.0f));
		if (!TestNotNull(TEXT("set-up: a gadget"), Made))
		{
			return false;
		}
		Records.Add(FCataclysmSaveGather::MinionFrom(*Made));
		Wore.Add(FCataclysmMinionBodies::For(*Made));
	}
	TestTrue(TEXT("CONTROL: three made in a row have three bodies"), Wore[0] != Wore[1] && Wore[1] != Wore[2] && Wore[0] != Wore[2]);
	// THE LAST FIRST, so that its new place among all minions would give it another body.
	int32 WouldDiffer = 0;
	for (int32 Index = 2; Index >= 0; --Index)
	{
		const ACataclysmMinion* const Back = FCataclysmSaveApply::MinionInto(*Here.World, Records[Index], *Here.Player);
		if (!TestNotNull(TEXT("set-up: it is back"), Back))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("**GADGET %d HAS THE BODY IT HAD**"), Index + 1), FCataclysmMinionBodies::For(*Back) == Wore[Index]);
		TestEqual(TEXT("and will have it after the next load"), FCataclysmSaveGather::MinionFrom(*Back).BodyNumber, Records[Index].BodyNumber);
		WouldDiffer += Back->SpawnOrder % 3 != Records[Index].BodyNumber % 3 ? 1 : 0;
	}
	TestTrue(TEXT("CONTROL: by its new place it would have had another"), WouldDiffer > 0);

	// A SAVE WRITTEN BEFORE IT HELD THE NUMBER holds the place the body was chosen by.
	FCataclysmSavedMinion Older = Records[1];
	Older.BodyNumber = FCataclysmSavedMinion().BodyNumber;
	const ACataclysmMinion* const FromOlder = FCataclysmSaveApply::MinionInto(*Here.World, Older, *Here.Player);
	TestTrue(TEXT("**ONE OF AN OLDER SAVE HAS ITS BODY TOO**"), FromOlder && FCataclysmMinionBodies::For(*FromOlder) == Wore[1]);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
