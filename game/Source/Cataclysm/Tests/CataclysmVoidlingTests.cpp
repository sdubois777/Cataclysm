// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmClingingVoidlings.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Dungeon/CataclysmVoidFloorLooks.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmRoster.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Interface/CataclysmOffScreenArrow.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The Voidling, the Void's second creature of its own: its figures, its swipe, its place on a Void floor, when it clings
 * to the player and when it does not, the lights that take it off, the panel's line, the arrow at the screen's edge, what
 * a boss's room may ask for, an older save's, that no floor rule gives it a part, and its body. Step 5b of the Void plan
 * the project owner approved on 2026-12-21. Its numbers are held to the model by
 * `tools/tests/test_the_voidling_matches_the_model.py`; these hold what the numbers do in a world.
 *
 * WHAT IS CHECKED ELSEWHERE: how many groups a Void floor draws (`CataclysmRiftDuelistTests.cpp`,
 * `Cataclysm.VoidDungeon.`), and the floor modifier Void Parasite, whose voidlings are this creature
 * (`CataclysmDungeonModifierEffectsTests.cpp`).
 *
 * NONE OF THEM NEEDS THE ART PACK but the last, which says so when it is absent.
 *
 * TIME IS MOVED BY HAND, one beat of the dungeon at a time. Nothing walks by itself, so a voidling stands where a test put
 * it until it clings.
 */
namespace CataclysmVoidlingTest
{
	using Voidling_t = ACataclysmVoidlingCharacter;
	using VoidlingRules = UCataclysmDungeonModifierEffects;

	/** Spawned far away and then put where it is wanted, so two capsules near each other do not shove each other first. */
	Voidling_t* SpawnVoidlingAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Voidling_t* Voidling = World->SpawnActor<Voidling_t>(Voidling_t::StaticClass(), FVector(20000.0, 20000.0, 0.0),
															 FRotator::ZeroRotator, Params);
		if (Voidling)
		{
			Voidling->SetActorLocation(Where);
		}
		return Voidling;
	}

	float VoidlingTestHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* AbilitySystem = UCataclysmTargeting::AbilitySystemOf(Actor);
		return AbilitySystem ? AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
							 : -1.0f;
	}

	/** The player's blow that ends it for certain: it has the Imp's evasion, so that is taken away first. */
	void KillTheVoidling(AActor* Killer, Voidling_t* Voidling)
	{
		Voidling->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
																	   0.0f);
		UCataclysmSkillEffects::ApplyHit(Killer, Voidling, 100000.0f);
	}

	/** A world of its own, a player with a controller and a player state in it, and a dungeon. Destroyed with it. */
	struct FVoidlingScene
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* PlayerState = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* PlayerStats = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;

		FVoidlingScene()
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!World)
			{
				return;
			}
			PlayerState = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass());
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!PlayerState || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(PlayerState);
			Controller->Possess(Player);
			PlayerStats = Cast<UCataclysmAbilitySystemComponent>(Player->GetAbilitySystemComponent());
			Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
			if (Mode)
			{
				Mode->StartPlay();
			}
		}

		~FVoidlingScene()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}

		FVoidlingScene(const FVoidlingScene&) = delete;
		FVoidlingScene& operator=(const FVoidlingScene&) = delete;

		bool IsWhole() const { return World && PlayerStats && Mode; }

		/** One beat of the dungeon, which is when a voidling clings and when light takes them off. */
		void Beat() const { Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks); }

		/**
		 * Onto a floor of a dungeon this Cataclysm sent, carrying these rows, the player on its entrance. WITHOUT ITS OWN
		 * CREATURES unless they are asked for, so what stands there is what a test put there.
		 */
		bool Enter(FAutomationTestBase& Test, ECataclysmType Sender, const TArray<FName>& Rows, int32 FloorNumber = 2,
				   bool bWithItsCreatures = false) const
		{
			Mode->DungeonCataclysm = Sender;
			Mode->DungeonModifiers = Rows;
			if (!Test.TestTrue(FString::Printf(TEXT("set-up: floor %d was reached"), FloorNumber),
							   Mode->GoToFloor(FloorNumber))
				|| !Test.TestNotNull(TEXT("set-up: and is built"), Mode->CurrentFloor.Get()))
			{
				return false;
			}
			if (!bWithItsCreatures)
			{
				Mode->ClearFloorEnemies();
			}
			PutThePlayerAt(Mode->CurrentFloor->EntranceWorld());
			return true;
		}

		void PutThePlayerAt(const FVector& Where) const
		{
			Player->SetActorLocation(FVector(Where.X, Where.Y, Player->GetActorLocation().Z));
		}

		/** The voidlings among the floor's own creatures. */
		TArray<Voidling_t*> OfTheFloorsOwn() const
		{
			TArray<Voidling_t*> Own;
			for (const TObjectPtr<ACataclysmEnemyCharacter>& Creature : Mode->FloorEnemies)
			{
				if (Voidling_t* Voidling = Cast<Voidling_t>(Creature.Get()); IsValid(Voidling))
				{
					Own.Add(Voidling);
				}
			}
			return Own;
		}

		/** Floor 2, with its creatures, of the first of twenty Void dungeons whose floor 2 has what is asked for. */
		bool EnterTheFirstWhere(FAutomationTestBase& Test, const TArray<FName>& Rows, TFunctionRef<bool()> HasIt) const
		{
			for (int32 Seed = 1; Seed <= 20; ++Seed)
			{
				Mode->DungeonSeed = Seed;
				if (!Enter(Test, ECataclysmType::Void, Rows, 2, /*bWithItsCreatures=*/true))
				{
					return false;
				}
				if (HasIt())
				{
					return true;
				}
			}
			Test.AddError(TEXT("set-up: floor 2 of none of twenty Void dungeons holds what this test needs"));
			return false;
		}

		/** One of the floor's own creatures, on its list, this far from the player. */
		Voidling_t* OneOfTheFloors(float CmFromThePlayer) const
		{
			Voidling_t* Voidling =
				SpawnVoidlingAt(World, Player->GetActorLocation() + FVector(CmFromThePlayer, 0.0, 0.0));
			if (Voidling)
			{
				Mode->FloorEnemies.Add(Voidling);
			}
			return Voidling;
		}

		/** This many of the floor's own within its reach of the player, and the beat on which they cling. */
		bool LetThemCling(FAutomationTestBase& Test, int32 HowMany) const
		{
			const int32 Before = Mode->VoidParasiteStacksHeld();
			for (int32 Which = 0; Which < HowMany; ++Which)
			{
				OneOfTheFloors(100.0f);
			}
			Beat();
			return Test.TestEqual(TEXT("set-up: every one that was near clings"), Mode->VoidParasiteStacksHeld(),
								  Before + HowMany);
		}

		/** The player struck by every blow and hurt by it: plenty of health, and nothing that turns a blow aside. */
		void MakeThePlayerEasyToHurt() const
		{
			using Vital = UCataclysmVitalAttributeSet;
			using Combat = UCataclysmCombatAttributeSet;
			PlayerStats->SetNumericAttributeBase(Combat::GetEvasionAttribute(), 0.0f);
			PlayerStats->SetNumericAttributeBase(Combat::GetBlockChanceAttribute(), 0.0f);
			PlayerStats->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			PlayerStats->SetNumericAttributeBase(Vital::GetMaxHealthAttribute(), 100000.0f);
			PlayerStats->SetNumericAttributeBase(Vital::GetHealthAttribute(), 100000.0f);
		}

		/** The blow it has begun lands. False when none was waiting. */
		bool LandItsBlow(Voidling_t* Voidling) const
		{
			World->TimeSeconds = FMath::Max<double>(World->TimeSeconds, Voidling->PendingBasicAttackLandsAtSeconds + 0.01);
			return Voidling->LandPendingBasicAttack();
		}

		/** What the floor's rules take from a stat of the player's, in percent; nothing when no rule is on it. */
		float TakenFrom(const TCHAR* Stat) const
		{
			if (const FCataclysmStatInputs* Inputs = PlayerStats->GetStatInputs(FName(Stat)))
			{
				for (const FCataclysmStatModifier& One : Inputs->Modifiers)
				{
					if (One.Source == ECataclysmModifierSource::DungeonRule)
					{
						return -One.Value;
					}
				}
			}
			return 0.0f;
		}
	};
}

#define CATACLYSM_VOIDLING_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ===================================================================================================================
// Its figures, its swipe, and its place on a floor
// ===================================================================================================================

/**
 * WHAT ITS CONSTRUCTOR AND ITS ROW SET, read off a spawned one, each figure written out here rather than taken from the
 * class: the Imp's, on a lower body. And that a floor's Voidling and a save's are this class, which is no Imp.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingProfileTest, "Cataclysm.Voidling.ItCarriesItsDesignedProfileAndItsOwnRow")
{
	using namespace CataclysmVoidlingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const Voidling_t* Voidling = SpawnVoidlingAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a voidling"), Voidling))
	{
		return false;
	}

	TestEqual(TEXT("it is the Voidling row of EnemyArchetypes"), Voidling->ArchetypeRow, FName(TEXT("Voidling")));
	TestEqual(TEXT("its swipe reaches 1.32 m"), Voidling->AttackReachCm(), 132.0f, 0.01f);
	TestEqual(TEXT("it attacks every 0.9 seconds"), Voidling->DesignedSecondsBetweenAttacks(), 0.9f, 0.001f);
	TestEqual(TEXT("with no resistance"), Voidling->ResistancePercent, 0.0f, 0.001f);
	TestEqual(TEXT("5% critical strike chance"), Voidling->CritChancePercent, 5.0f, 0.001f);
	TestEqual(TEXT("at 150%"), Voidling->CritMultiplierPercent, 150.0f, 0.001f);
	TestEqual(TEXT("25% evasion"), Voidling->EvasionPercent, 25.0f, 0.001f);
	TestEqual(TEXT("and no energy shield"), Voidling->EnergyShieldFraction, 0.0f, 0.001f);
	TestEqual(TEXT("it runs at 6.5 metres a second"), Voidling->GetCharacterMovement()->MaxWalkSpeed, 650.0f, 0.01f);
	TestEqual(TEXT("and turns at 480 degrees a second"),
			  static_cast<float>(Voidling->GetCharacterMovement()->RotationRate.Yaw), 480.0f, 0.01f);
	TestEqual(TEXT("its body is 0.30 m in radius"), Voidling->GetCapsuleComponent()->GetScaledCapsuleRadius(), 30.0f,
			  0.01f);
	TestEqual(TEXT("and 123.1 cm tall"), 2.0f * Voidling->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 123.13f,
			  0.01f);
	TestTrue(TEXT("which is lower than the Imp"),
			 Voidling->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
				 < GetDefault<ACataclysmImpCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	TestEqual(TEXT("it notices a player at 10 m"), Voidling->SightRadiusCm(), 1000.0f, 0.01f);
	TestEqual(TEXT("and roams 6 m"), Voidling->RoamRadiusCm(), 600.0f, 0.01f);
	TestEqual(TEXT("it has no ability beside its swipe"), Voidling->EnemyAbilities().Num(), 0);
	TestEqual(TEXT("its own body's run is made for its speed and plays as made"), Voidling->JogPlayRateNow(), 1.0f, 0.001f);
	{
		IConsoleVariable* const OwnBodies = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.OwnBodies"));
		if (!TestNotNull(TEXT("set-up: the switch of the own bodies"), OwnBodies))
		{
			return false;
		}
		const int32 WasSet = OwnBodies->GetInt();
		ON_SCOPE_EXIT { OwnBodies->SetWithCurrentPriority(WasSet); };
		OwnBodies->SetWithCurrentPriority(0);
		const Voidling_t* InThePacksBody = SpawnVoidlingAt(World, FVector(0.0f, 1000.0f, 0.0f));
		TestTrue(TEXT("the pack's walk plays as fast as a body at 0.7 of its size needs: 650 cm a second over 382.6 at that size"),
				 InThePacksBody && FMath::IsNearlyEqual(InThePacksBody->JogPlayRateNow(), 2.427f, 0.001f));
	}

	TestEqual(TEXT("a floor's Voidling is this class"),
			  ACataclysmDungeonGameMode::ClassFor(ECataclysmDungeonCreature::Voidling).Get(), Voidling_t::StaticClass());
	TestEqual(TEXT("and so is a save's"), FCataclysmSaveApply::ClassForArchetype(FName(TEXT("Voidling"))).Get(),
			  Voidling_t::StaticClass());
	TestEqual(TEXT("CONTROL: the Imp's row still names the Imp"),
			  FCataclysmSaveApply::ClassForArchetype(FName(TEXT("Imp"))).Get(), ACataclysmImpCharacter::StaticClass());

	const UDataTable* Archetypes = UCataclysmEnemyStrength::LoadEnemyArchetypeTable();
	const FCataclysmEnemyArchetypeRow* Row = Archetypes
		? Archetypes->FindRow<FCataclysmEnemyArchetypeRow>(Voidling->ArchetypeRow, TEXT("the Voidling's profile test"),
														   /*bWarnIfRowMissing=*/false)
		: nullptr;
	if (!TestNotNull(TEXT("and the archetype table holds its row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("which names the Void"), Row->Cataclysm, FString(TEXT("Void")));
	TestEqual(TEXT("35% of an enemy's health"), Row->HealthShare, 0.35f, 0.001f);
	TestEqual(TEXT("45% of its damage"), Row->DamageShare, 0.45f, 0.001f);
	TestEqual(TEXT("and none of its armour"), Row->ArmorShare, 0.0f, 0.001f);
	return true;
}

/**
 * ITS ORDINARY ATTACK: five swipes in turn, each dealing its blow when that clip strikes, with or without the art, and to
 * its target alone. Two of the five were not measured and strike at the mean of the other three, as the Imp's do.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingGnawTest, "Cataclysm.Voidling.ItsSwipeStrikesItsTargetWhenEachSwingConnects")
{
	using namespace CataclysmVoidlingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const auto OnThePlayersSide = [World](const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), FVector(-20000.0, 20000.0, 0.0), FRotator::ZeroRotator, Params);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Made->SetHealth(10000.0f);
			Made->SetActorLocation(Where);
		}
		return Made;
	};
	Voidling_t* Voidling = SpawnVoidlingAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Target = OnThePlayersSide(FVector(100.0, 0.0, 0.0));
	ACataclysmEnemyCharacter* Beside = OnThePlayersSide(FVector(60.0, 90.0, 0.0));
	if (!TestNotNull(TEXT("a voidling"), Voidling) || !TestNotNull(TEXT("its target"), Target)
		|| !TestNotNull(TEXT("and somebody beside it, within its reach as well"), Beside))
	{
		return false;
	}
	Voidling->SetAttackDamage(50.0f);
	const float BesidesHealth = VoidlingTestHealthOf(Beside);
	const float Strikes[] = {0.242f, 0.276f, 0.276f, 0.278f, 0.308f, 0.242f};
	float FirstBlow = 0.0f;
	for (int32 Swing = 0; Swing < 6; ++Swing)
	{
		const double Began = World->TimeSeconds;
		const float Before = VoidlingTestHealthOf(Target);
		Voidling->AttackTarget(Target);
		TestEqual(FString::Printf(TEXT("swipe %d deals nothing as it starts"), Swing), VoidlingTestHealthOf(Target), Before);
		if (!TestTrue(FString::Printf(TEXT("swipe %d leaves its blow waiting"), Swing), Voidling->HasPendingBasicAttack()))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("swipe %d's blow is due when its clip strikes"), Swing),
				  Voidling->PendingBasicAttackLandsAtSeconds - static_cast<float>(Began), Strikes[Swing], 0.001f);
		World->TimeSeconds = Began + Strikes[Swing] + 0.01;
		TestTrue(FString::Printf(TEXT("swipe %d: a hundredth of a second after, it lands"), Swing),
				 Voidling->LandPendingBasicAttack());
		const float Blow = Before - VoidlingTestHealthOf(Target);
		TestTrue(FString::Printf(TEXT("swipe %d takes health (%.2f)"), Swing, Blow), Blow > 0.0f);
		if (Swing == 0)
		{
			FirstBlow = Blow;
		}
		TestEqual(FString::Printf(TEXT("swipe %d takes as much as the first"), Swing), Blow, FirstBlow, 0.01f);
		World->TimeSeconds = Began + Voidling_t::DesignedAttackIntervalSeconds;
	}
	TestEqual(TEXT("and who stood beside its target is unharmed"), VoidlingTestHealthOf(Beside), BesidesHealth);
	return true;
}

/**
 * A FLOOR OF A VOID DUNGEON, entered as the game enters one, holds voidlings of its own: on the floor's list, with a brain
 * and the word under the bar, raised by no rule and paying for a death. CONTROL: the same floor of a dungeon nobody sent
 * holds none.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingFloorsOwnTest,
	"Cataclysm.Voidling.AVoidFloorHoldsVoidlingsOfItsOwnThatThinkAndPay")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.EnterTheFirstWhere(*this, {}, [&Scene] { return !Scene.OfTheFloorsOwn().IsEmpty(); }))
	{
		return false;
	}
	const TArray<Voidling_t*> Own = Scene.OfTheFloorsOwn();
	AddInfo(FString::Printf(TEXT("VOID FLOOR ENTERED: dungeon seed %d, floor 2, %d of %d creatures are voidlings"),
							Scene.Mode->DungeonSeed, Own.Num(), Scene.Mode->FloorEnemies.Num()));
	for (const Voidling_t* Voidling : Own)
	{
		TestNotNull(TEXT("it has a brain"), Voidling->GetController());
		TestTrue(TEXT("\"Voidling\" stands under its bar"),
				 UCataclysmCombatOverlay::StatusLineFor(Voidling).Contains(TEXT("Voidling")));
		TestTrue(TEXT("it pays for its death"), Voidling->PaysForItsDeath());
		TestFalse(TEXT("and no rule raised it"), Voidling->bRaisedByARule);
	}
	TestEqual(TEXT("so none counts as one a rule raised"), Scene.Mode->VoidlingsNow().Num(), 0);

	if (!Scene.Enter(*this, ECataclysmType::None, {}, 2, /*bWithItsCreatures=*/true))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the same floor of a dungeon nobody sent holds creatures"), Scene.Mode->FloorEnemies.Num() > 0);
	TestEqual(TEXT("CONTROL: and no voidling"), Scene.OfTheFloorsOwn().Num(), 0);
	return true;
}

// ===================================================================================================================
// When it clings, and when it does not
// ===================================================================================================================

/**
 * ONE OF THE FLOOR'S OWN CLINGS AS VOID PARASITE'S DO: not from 2 m, and from 1 m on the next beat. It is gone, off the
 * floor, the player carries one, which takes 6% of the damage and the speed, and nothing was paid. CONTROL: the same
 * creature killed pays.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingClingsTest,
	"Cataclysm.Voidling.OneOfTheFloorsOwnClingsWithinReachAndPaysNothing")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	Voidling_t* Voidling = Scene.OneOfTheFloors(200.0f);
	if (!TestNotNull(TEXT("one of the floor's own"), Voidling))
	{
		return false;
	}
	// OR "IT PAID NOTHING" WOULD SAY NOTHING: an Enemy Score of zero or less pays nothing for a kill either.
	const int32 AKillPays =
		UCataclysmEnemyScore::ScoreFor(UCataclysmEnemyScore::FloorIn(Scene.World), Voidling->RarityStep);
	if (!TestTrue(FString::Printf(TEXT("set-up: a kill of its rung pays here, %d"), AKillPays), AKillPays > 0))
	{
		return false;
	}
	Scene.Beat();
	TestTrue(TEXT("2 m from the player it still stands"), IsValid(Voidling));
	TestEqual(TEXT("and nothing clings"), Scene.Mode->VoidParasiteStacksHeld(), 0);
	TestEqual(TEXT("so nothing is taken from the player's damage"), Scene.TakenFrom(TEXT("attack_damage")), 0.0f, 0.001f);

	const int64 Before = Scene.PlayerState->GetExperienceIntoLevel();
	Voidling->SetActorLocation(Scene.Player->GetActorLocation() + FVector(100.0, 0.0, 0.0));
	Scene.Beat();
	TestFalse(TEXT("**1 m from the player it clings and is gone**"), IsValid(Voidling));
	TestEqual(TEXT("the player carries one"), Scene.Mode->VoidParasiteStacksHeld(), 1);
	TestEqual(TEXT("which takes 6% of the damage"), Scene.TakenFrom(TEXT("attack_damage")), 6.0f, 0.001f);
	TestEqual(TEXT("and 6% of the speed"), Scene.TakenFrom(TEXT("movement_speed")), 6.0f, 0.001f);
	TestEqual(TEXT("and it paid nothing"), Scene.PlayerState->GetExperienceIntoLevel(), Before);

	Voidling_t* Killed = Scene.OneOfTheFloors(400.0f);
	if (!TestNotNull(TEXT("another of the floor's own"), Killed))
	{
		return false;
	}
	KillTheVoidling(Scene.Player, Killed);
	TestTrue(TEXT("CONTROL: the player killed it"), UCataclysmSkillEffects::IsDead(Killed));
	TestTrue(TEXT("CONTROL: and that paid"), Scene.PlayerState->GetExperienceIntoLevel() != Before);
	return true;
}

/**
 * WHAT STOPS IT, each within its reach of the player on a beat: a stun, for as long as it lasts and no longer; flight; being
 * the player's own; and its death. CONTROL: a plain one beside them clings.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingStoppedTest,
	"Cataclysm.Voidling.AStunnedAFleeingAFriendlyAndADeadOneDoNotCling")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	Voidling_t* Stunned = Scene.OneOfTheFloors(100.0f);
	Voidling_t* Fleeing = Scene.OneOfTheFloors(100.0f);
	Voidling_t* Friendly = Scene.OneOfTheFloors(100.0f);
	Voidling_t* Dead = Scene.OneOfTheFloors(100.0f);
	if (!TestNotNull(TEXT("one to stun"), Stunned) || !TestNotNull(TEXT("one to frighten"), Fleeing)
		|| !TestNotNull(TEXT("one for the player's side"), Friendly) || !TestNotNull(TEXT("one to kill"), Dead))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the stun takes hold"),
			 UCataclysmSkillEffects::ApplyStun(Scene.Player, Stunned, 5.0f, 0.0f, /*bStunIsDesigned=*/true));
	TestTrue(TEXT("set-up: the fright takes hold"),
			 UCataclysmFear::ApplyFear(Scene.Player, Fleeing, 5.0f, Scene.Player->GetActorLocation()));
	Friendly->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	KillTheVoidling(Scene.Player, Dead);
	TestTrue(TEXT("set-up: the blow kills"), UCataclysmSkillEffects::IsDead(Dead));

	Scene.Beat();
	TestTrue(TEXT("**a stunned one does not cling**"), IsValid(Stunned));
	TestTrue(TEXT("**nor one that flees**"), IsValid(Fleeing));
	TestTrue(TEXT("**nor one that fights for the player**"), IsValid(Friendly));
	TestTrue(TEXT("**nor a dead one**"), IsValid(Dead));
	TestEqual(TEXT("so none clings"), Scene.Mode->VoidParasiteStacksHeld(), 0);

	if (!Scene.LetThemCling(*this, 1))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: a plain one clings on the next beat, and the four still stand"),
			 IsValid(Stunned) && IsValid(Fleeing) && IsValid(Friendly) && IsValid(Dead));

	// THE STUN RUNS OUT. The voidling waits far away while the clock runs, out of reach of the player's own attack.
	Fleeing->Destroy();
	Stunned->SetActorLocation(Scene.Player->GetActorLocation() + FVector(5000.0, 0.0, 0.0));
	CataclysmTestWorld::RunClock(Scene.World, 5.5f);
	TestFalse(TEXT("set-up: the stun is over"), UCataclysmSkillEffects::CannotAct(Stunned));
	Stunned->SetActorLocation(Scene.Player->GetActorLocation() + FVector(100.0, 0.0, 0.0));
	Scene.Beat();
	TestFalse(TEXT("**and once the stun is over it clings**"), IsValid(Stunned));
	TestEqual(TEXT("so two do"), Scene.Mode->VoidParasiteStacksHeld(), 2);
	return true;
}

/**
 * WHILE FIVE CLING A SIXTH STAYS AND STRIKES. The project owner, 2026-12-25: "if you have 5 stacks they should stop jumping
 * on you and just go to attacking". From 1.2 m, inside the 1.5 m it clings from, its own brain orders its swipe, and the
 * swipe hurts the player. CONTROL: the fifth clung from there.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingSixthTest, "Cataclysm.Voidling.WhileFiveClingASixthStaysAndStrikesThePlayer")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}) || !Scene.LetThemCling(*this, 4))
	{
		return false;
	}
	const Voidling_t* Fifth = Scene.OneOfTheFloors(120.0f);
	Scene.Beat();
	TestTrue(TEXT("CONTROL: the fifth clings from 1.2 m"), !IsValid(Fifth) && Scene.Mode->VoidParasiteStacksHeld() == 5);

	Voidling_t* Sixth = Scene.OneOfTheFloors(120.0f);
	if (!TestNotNull(TEXT("a sixth"), Sixth))
	{
		return false;
	}
	Scene.Beat();
	if (!TestTrue(TEXT("**from there a sixth does not: it still stands**"), IsValid(Sixth)))
	{
		return false;
	}
	TestEqual(TEXT("and five cling"), Scene.Mode->VoidParasiteStacksHeld(), 5);

	if (!Sixth->GetController())
	{
		Sixth->SpawnDefaultController();
	}
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Sixth->GetController());
	if (!TestNotNull(TEXT("its brain"), Brain))
	{
		return false;
	}
	Sixth->SetAttackDamage(50.0f);
	Scene.MakeThePlayerEasyToHurt();
	const float Before = VoidlingTestHealthOf(Scene.Player);
	TestTrue(TEXT("**its brain has it attack**"), Brain->Think() == ECataclysmBrainAction::Attacking);
	TestTrue(TEXT("a swipe is begun and lands"), Scene.LandItsBlow(Sixth));
	const float After = VoidlingTestHealthOf(Scene.Player);
	TestTrue(FString::Printf(TEXT("**and hurts the player** (%.2f to %.2f)"), Before, After), After < Before);
	Scene.Beat();
	TestTrue(TEXT("and it stands there still"), IsValid(Sixth));
	return true;
}

/**
 * MORE ARE READY THAN PLACES ARE FREE: the nearest spring and the others stay. Three cling and four stand 1.4, 0.6, 1.1 and
 * 0.9 m away, made in that order.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingNearestTest, "Cataclysm.Voidling.TheNearestSpringWhenFewerPlacesAreFreeThanAreReady")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}) || !Scene.LetThemCling(*this, 3))
	{
		return false;
	}
	const Voidling_t* Farthest = Scene.OneOfTheFloors(140.0f);
	const Voidling_t* Nearest = Scene.OneOfTheFloors(60.0f);
	const Voidling_t* Third = Scene.OneOfTheFloors(110.0f);
	const Voidling_t* Second = Scene.OneOfTheFloors(90.0f);
	if (!TestTrue(TEXT("four are ready"), Farthest && Nearest && Third && Second))
	{
		return false;
	}
	Scene.Beat();
	TestEqual(TEXT("five cling"), Scene.Mode->VoidParasiteStacksHeld(), 5);
	TestFalse(TEXT("**the nearest sprang**"), IsValid(Nearest));
	TestFalse(TEXT("**and the second**"), IsValid(Second));
	TestTrue(TEXT("**the third stays**"), IsValid(Third));
	TestTrue(TEXT("**and so does the farthest**"), IsValid(Farthest));
	return true;
}

/** A BLOW IT HAS BEGUN LANDS BEFORE IT SPRINGS, though the player could carry it. */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingMidBlowTest, "Cataclysm.Voidling.OneInTheMiddleOfItsBlowFinishesItAndThenClings")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	Voidling_t* Voidling = Scene.OneOfTheFloors(100.0f);
	if (!TestNotNull(TEXT("a voidling"), Voidling))
	{
		return false;
	}
	Voidling->SetAttackDamage(50.0f);
	Scene.MakeThePlayerEasyToHurt();
	const float Before = VoidlingTestHealthOf(Scene.Player);
	Voidling->AttackTarget(Scene.Player);
	TestTrue(TEXT("set-up: its blow is on its way"), Voidling->HasPendingBasicAttack());
	Scene.Beat();
	if (!TestTrue(TEXT("**it does not cling meanwhile**"), IsValid(Voidling)))
	{
		return false;
	}
	TestEqual(TEXT("and none does"), Scene.Mode->VoidParasiteStacksHeld(), 0);
	TestTrue(TEXT("the blow lands"), Scene.LandItsBlow(Voidling));
	TestTrue(TEXT("and hurts the player"), VoidlingTestHealthOf(Scene.Player) < Before);
	Scene.Beat();
	TestFalse(TEXT("**and then it clings**"), IsValid(Voidling));
	TestEqual(TEXT("so one does"), Scene.Mode->VoidParasiteStacksHeld(), 1);
	return true;
}

/** NONE SPRINGS AT A PLAYER WHO STANDS IN A LIGHT, where it would be gone for nothing; out of the light the same one does. */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingNotInALightTest, "Cataclysm.Voidling.NoneSpringsAtAPlayerInALightAndOutOfItOneDoes")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	const TArray<FVector> Lights = Scene.Mode->LightsOfThisFloor();
	if (!TestTrue(TEXT("set-up: the floor has lights"), !Lights.IsEmpty()))
	{
		return false;
	}
	Scene.PutThePlayerAt(Lights[0]);
	Voidling_t* Voidling = Scene.OneOfTheFloors(100.0f);
	if (!TestNotNull(TEXT("a voidling beside the player"), Voidling))
	{
		return false;
	}
	Scene.Beat();
	if (!TestTrue(TEXT("**in a light it stays on the floor**"), IsValid(Voidling)))
	{
		return false;
	}
	TestEqual(TEXT("and none clings"), Scene.Mode->VoidParasiteStacksHeld(), 0);
	Scene.PutThePlayerAt(Scene.Mode->CurrentFloor->EntranceWorld());
	Voidling->SetActorLocation(Scene.Player->GetActorLocation() + FVector(100.0, 0.0, 0.0));
	Scene.Beat();
	TestFalse(TEXT("**out of it the same one clings**"), IsValid(Voidling));
	TestEqual(TEXT("so one does"), Scene.Mode->VoidParasiteStacksHeld(), 1);
	return true;
}

// ===================================================================================================================
// The lights
// ===================================================================================================================

/**
 * WHERE THE LIGHTS ARE. A Void floor has three, each at least 20 m from the entrance and from the others and 3 m in radius;
 * one with Void Parasite's row, whose own words are that lights are rare, whoever sent the dungeon and even where a boss
 * stands; one more at the stairs of a Void floor where a boss stands; none of these on a floor with Shadowy Enemies, which
 * has its own; none in a Cataclysm's arena; and none on a floor nobody sent.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingLightsTest,
	"Cataclysm.Voidling.AVoidFloorHasThreeLightsAndOneMoreWhereItsBossStands")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	const TArray<FName> TheRow = {FName(VoidlingRules::VoidParasiteKey)};
	Scene.Beat();
	const TArray<ACataclysmGroundZone*> Three = Scene.Mode->VoidlingLightsNow();
	TestEqual(TEXT("**a Void floor has three lights**"), Three.Num(), 3);
	TestEqual(TEXT("and they are every light of the floor"), Scene.Mode->LightsOfThisFloor().Num(), 3);
	const FVector Entrance = Scene.Mode->CurrentFloor->EntranceWorld();
	for (int32 Index = 0; Index < Three.Num(); ++Index)
	{
		const FVector Middle = Three[Index]->GetActorLocation();
		TestTrue(FString::Printf(TEXT("light %d is at least 20 m from the entrance"), Index),
				 FVector::Dist2D(Middle, Entrance) >= 1999.0);
		for (int32 Other = 0; Other < Index; ++Other)
		{
			TestTrue(FString::Printf(TEXT("light %d is at least 20 m from light %d"), Index, Other),
					 FVector::Dist2D(Middle, Three[Other]->GetActorLocation()) >= 1999.0);
		}
		TestTrue(FString::Printf(TEXT("light %d reaches 2.5 m"), Index), Three[Index]->Covers(Middle + FVector(250.0, 0.0, 0.0)));
		TestFalse(FString::Printf(TEXT("and not 3.5 m, light %d"), Index),
				  Three[Index]->Covers(Middle + FVector(350.0, 0.0, 0.0)));
	}

	// WHAT IS SEEN OF EACH: A BEAM OF LIGHT FROM ABOVE. The owner, 2026-12-26: "like impact spots on the ground with yellow
	// in the cracks. I think we should make them actual beams of searing light, so they're more obvious." Until 2026-12-30
	// each was only the ground's own drawing, rings of an impact. THE GROUND STAYS, because it is what takes voidlings off.
	int32 Beams = 0;
	int32 SeenTwiceOrNotAtAll = 0;
	for (const ACataclysmGroundZone* Light : Three)
	{
		const bool bBeam = FCataclysmCleansingLight::StandsOn(*Light);
		Beams += bBeam ? 1 : 0;
		SeenTwiceOrNotAtAll += bBeam != Light->bIsDrawn ? 0 : 1;
	}
	TestEqual(TEXT("**lights with both a beam and the old rings, or with neither**"), SeenTwiceOrNotAtAll, 0);
	if (Beams == Three.Num())
	{
		Scene.Beat();
		Scene.Beat();
		int32 Parts = 0;
		for (const ACataclysmGroundZone* Light : Three)
		{
			Parts += Light->GetComponentsByTag(UActorComponent::StaticClass(), FCataclysmCleansingLight::Tag).Num();
		}
		TestEqual(TEXT("**each light has one beam and one pool of light under it, and later beats raise no second**"), Parts,
				  2 * Three.Num());
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(
			*this, TEXT("the beam's two materials are not made yet (tools/generate_void_dungeons.py): that a beam stands on "
						"each light is not checked; that each is still drawn as ground is"));
	}

	const auto LightsAfterABeat = [this, &Scene](ECataclysmType Sender, const TArray<FName>& Rows, int32 FloorNumber)
	{
		if (!Scene.Enter(*this, Sender, Rows, FloorNumber))
		{
			return -1;
		}
		Scene.Beat();
		return Scene.Mode->VoidlingLightsNow().Num();
	};
	TestEqual(TEXT("with Void Parasite's row a Void floor has one"), LightsAfterABeat(ECataclysmType::Void, TheRow, 2), 1);
	TestEqual(TEXT("and so has a floor nobody sent"), LightsAfterABeat(ECataclysmType::None, TheRow, 2), 1);
	TestEqual(TEXT("without the row a floor nobody sent has none"), LightsAfterABeat(ECataclysmType::None, {}, 2), 0);
	TestEqual(TEXT("of any kind"), Scene.Mode->LightsOfThisFloor().Num(), 0);

	TestEqual(TEXT("with Shadowy Enemies a Void floor has none of these"),
			  LightsAfterABeat(ECataclysmType::Void, {FName(VoidlingRules::ShadowyEnemiesKey)}, 2), 0);
	TestEqual(TEXT("and has that rule's three"), Scene.Mode->LightsOfThisFloor().Num(), 3);

	// AN ELITE DUNGEON OF TWO FLOORS: a boss stands at the first one's stairs.
	Scene.Mode->TotalFloors = 2;
	Scene.Mode->DungeonSubType = ECataclysmDungeonSubType::Elite;
	TestEqual(TEXT("**where a boss stands at the stairs a Void floor has four**"),
			  LightsAfterABeat(ECataclysmType::Void, {}, 1), 4);
	TestTrue(TEXT("set-up: a boss does stand there"), Scene.Mode->FloorBrief.bBossAtTheExit);
	const TArray<FVector> WithABoss = Scene.Mode->LightsOfThisFloor();
	TestTrue(TEXT("the last of them at the stairs"),
			 !WithABoss.IsEmpty() && FVector::Dist2D(WithABoss.Last(), Scene.Mode->CurrentFloor->ExitWorld()) < 1.0);
	TestEqual(TEXT("and with the row still one"), LightsAfterABeat(ECataclysmType::Void, TheRow, 1), 1);
	TestTrue(TEXT("set-up: where a boss stands as well"), Scene.Mode->FloorBrief.bBossAtTheExit);

	// A CATACLYSM'S ARENA.
	Scene.Mode->DungeonSubType = ECataclysmDungeonSubType::None;
	Scene.Mode->DungeonType = ECataclysmDungeonType::Cataclysm;
	TestEqual(TEXT("a Void arena has none"), LightsAfterABeat(ECataclysmType::Void, {}, 1), 0);
	TestTrue(TEXT("set-up: it is an arena"), Scene.Mode->FloorBrief.bArena);
	return true;
}

/**
 * EITHER KIND OF LIGHT DOES BOTH JOBS. Each light of a Void floor takes every voidling off at once and gives back what they
 * took; so does a light of Shadowy Enemies; and Void Parasite's light lights a creature Shadowy Enemies shrouds.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingAnyLightTest,
	"Cataclysm.Voidling.AnyLightTakesThemOffAndLightsAShroudedCreature")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	const FName Shadowy(VoidlingRules::ShadowyEnemiesKey);
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	const TArray<FVector> Lights = Scene.Mode->LightsOfThisFloor();
	TestEqual(TEXT("set-up: three lights"), Lights.Num(), 3);
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		Scene.PutThePlayerAt(Scene.Mode->CurrentFloor->EntranceWorld());
		if (!Scene.LetThemCling(*this, 2))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("two take 12%% of the damage, before light %d"), Index),
				  Scene.TakenFrom(TEXT("attack_damage")), 12.0f, 0.001f);
		Scene.PutThePlayerAt(Lights[Index]);
		Scene.Beat();
		TestEqual(FString::Printf(TEXT("**light %d takes both off**"), Index), Scene.Mode->VoidParasiteStacksHeld(), 0);
		TestEqual(FString::Printf(TEXT("and gives back what they took, light %d"), Index),
				  Scene.TakenFrom(TEXT("attack_damage")), 0.0f, 0.001f);
	}

	if (!Scene.Enter(*this, ECataclysmType::Void, {Shadowy}) || !Scene.LetThemCling(*this, 2))
	{
		return false;
	}
	const TArray<FVector> ItsOwn = Scene.Mode->ShadowyEnemiesLightsNow();
	if (!TestTrue(TEXT("set-up: Shadowy Enemies has lights"), !ItsOwn.IsEmpty()))
	{
		return false;
	}
	Scene.PutThePlayerAt(ItsOwn[0] + FVector(350.0, 0.0, 0.0));
	Scene.Beat();
	TestEqual(TEXT("**a light of Shadowy Enemies takes them off too**, 3.5 m from its middle, for its lights reach 4 m"),
			  Scene.Mode->VoidParasiteStacksHeld(), 0);

	// BOTH ROWS, on a floor where none of Shadowy Enemies' own lights reaches the other's.
	const auto NoneOfItsOwnIsThere = [&Scene]
	{
		const TArray<FVector> All = Scene.Mode->LightsOfThisFloor();
		const TArray<FVector> Its = Scene.Mode->ShadowyEnemiesLightsNow();
		return All.Num() == Its.Num() + 1 && !Its.IsEmpty() && !Its.ContainsByPredicate([&All](const FVector& One)
		{
			return FVector::Dist2D(One, All[0]) <= VoidlingRules::ShadowyEnemiesLightRadiusCm;
		});
	};
	if (!Scene.EnterTheFirstWhere(*this, {FName(VoidlingRules::VoidParasiteKey), Shadowy}, NoneOfItsOwnIsThere))
	{
		return false;
	}
	Scene.Mode->ClearFloorEnemies();
	ACataclysmEnemyCharacter* Imp = Scene.World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(), FVector(20000.0, 20000.0, 0.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("an Imp"), Imp))
	{
		return false;
	}
	Scene.Mode->FloorEnemies.Add(Imp);
	Imp->SetActorLocation(Scene.Player->GetActorLocation() + FVector(600.0, 0.0, 0.0));
	Scene.Beat();
	TestTrue(TEXT("CONTROL: 6 m from the entrance, where no light is, an Imp is shrouded"), Imp->bShrouded);
	const FVector ParasitesLight = Scene.Mode->LightsOfThisFloor()[0];
	Imp->SetActorLocation(FVector(ParasitesLight.X, ParasitesLight.Y, Imp->GetActorLocation().Z));
	Scene.Beat();
	TestFalse(TEXT("**in Void Parasite's light it is not**"), Imp->bShrouded);
	return true;
}

// ===================================================================================================================
// What the player is shown
// ===================================================================================================================

/**
 * THE PANEL'S LINE: while any clings, on a floor without Void Parasite, how many of the most there can be, what they take
 * and what takes them off, under a name of its own. None while none clings, and none on a floor whose row says it already.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingPanelTest,
	"Cataclysm.Voidling.ThePanelSaysHowManyClingOnAFloorWithoutTheRow")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	const FName Key(UCataclysmFloorModifierPanelLayout::VoidlingsKey);
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	Scene.Beat();
	TestFalse(TEXT("none clings, and the panel has no line of them"), Scene.Mode->RowsTheFloorPanelLists().Contains(Key));
	TestFalse(TEXT("nor a count"), Scene.Mode->LiveCountsForTheFloor().Contains(Key));

	if (!Scene.LetThemCling(*this, 2))
	{
		return false;
	}
	const TArray<FName> Rows = Scene.Mode->RowsTheFloorPanelLists();
	const TMap<FName, FString> Counts = Scene.Mode->LiveCountsForTheFloor();
	TestTrue(TEXT("two cling, and it has one"), Rows.Contains(Key));
	const TArray<FCataclysmFloorModifierLine> Lines = UCataclysmFloorModifierPanelLayout::LinesFor(
		Rows, UCataclysmDungeonModifierTable::LoadDungeonModifierTable(), Counts);
	const FCataclysmFloorModifierLine* Line =
		Lines.FindByPredicate([Key](const FCataclysmFloorModifierLine& One) { return One.RowKey == Key; });
	if (!TestNotNull(TEXT("the panel draws it"), Line))
	{
		return false;
	}
	TestEqual(TEXT("**it says how many, what they take and what takes them off**"),
			  UCataclysmFloorModifierPanelLayout::NameLineFor(*Line),
			  FString(TEXT("Voidlings cling to you (2 of 5: 12% less damage, resistances and movement speed; standing in "
						   "light takes them off)")));
	TestTrue(TEXT("and it is not counted as a modifier of the floor"), Line->IsALineOfItsOwn());

	const FName TheRow(VoidlingRules::VoidParasiteKey);
	if (!Scene.Enter(*this, ECataclysmType::Void, {TheRow}) || !Scene.LetThemCling(*this, 1))
	{
		return false;
	}
	TestFalse(TEXT("with Void Parasite's row there is no second line"), Scene.Mode->RowsTheFloorPanelLists().Contains(Key));
	TestFalse(TEXT("nor a second count"), Scene.Mode->LiveCountsForTheFloor().Contains(Key));
	TestTrue(TEXT("for the row's own says it"),
			 Scene.Mode->LiveCountsForTheFloor().FindRef(TheRow).StartsWith(TEXT("void parasite: 1 attached")));
	return true;
}

/**
 * WHERE THE ARROW AT THE SCREEN'S EDGE POINTS: nowhere while none clings, at the nearest light of the floor while one does,
 * and nowhere on a floor without light. The drawing of it is not checked here.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingArrowTest,
	"Cataclysm.Voidling.AnArrowPointsAtTheNearestLightWhileOneClings")
{
	using namespace CataclysmVoidlingTest;
	using Arrow_t = UCataclysmOffScreenArrow;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	FVector At = FVector::ZeroVector;
	Scene.Beat();
	TestFalse(TEXT("none clings, and there is no arrow"),
			  Arrow_t::LightToPointAt(Scene.Mode, Scene.Player->GetActorLocation(), At));
	if (!Scene.LetThemCling(*this, 1))
	{
		return false;
	}
	const TArray<FVector> Lights = Scene.Mode->LightsOfThisFloor();
	TestEqual(TEXT("set-up: three lights to choose from"), Lights.Num(), 3);
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("one clings, and from 9 m beside light %d there is an arrow"), Index),
				 Arrow_t::LightToPointAt(Scene.Mode, Lights[Index] + FVector(0.0, 900.0, 0.0), At));
		TestTrue(FString::Printf(TEXT("**which points at light %d, the nearest**"), Index),
				 FVector::Dist2D(At, Lights[Index]) < 1.0);
	}
	TestFalse(TEXT("nothing to ask, no arrow"), Arrow_t::LightToPointAt(nullptr, FVector::ZeroVector, At));

	if (!Scene.Enter(*this, ECataclysmType::None, {}) || !Scene.LetThemCling(*this, 1))
	{
		return false;
	}
	TestFalse(TEXT("one clings on a floor without light, and there is no arrow"),
			  Arrow_t::LightToPointAt(Scene.Mode, Scene.Player->GetActorLocation(), At));
	return true;
}

// ===================================================================================================================
// What a boss's room asks for, an older save's, and what no floor rule gives it
// ===================================================================================================================

/**
 * WHAT A BOSS'S ROOM MAY ASK FOR. `RaiseAVoidling` raises a Common with a brain that notices the player from anywhere on
 * the floor, is none of the floor's own creatures and pays nothing. `TakeTheVoidlingsOff` takes every one off the player
 * wherever they stand, answers how many, and the next beat gives back what they took.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingRoomTest, "Cataclysm.Voidling.ARoomMayRaiseOneAndTakeThemOff")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	const FVector Entrance = Scene.Mode->CurrentFloor->EntranceWorld();
	ACataclysmEnemyCharacter* First = Scene.Mode->RaiseAVoidling(Entrance);
	ACataclysmEnemyCharacter* Second = Scene.Mode->RaiseAVoidling(Entrance);
	if (!TestNotNull(TEXT("one is raised"), First) || !TestNotNull(TEXT("and a second"), Second))
	{
		return false;
	}
	TestTrue(TEXT("a voidling"), First->IsA<Voidling_t>());
	TestEqual(TEXT("at Common"), First->RarityStep, 0);
	TestNotNull(TEXT("with a brain"), First->GetController());
	TestEqual(TEXT("that notices the player from 300 m"), First->NoticesFromCm(), 30000.0f, 1.0f);
	TestTrue(TEXT("raised by a rule"), First->bRaisedByARule);
	TestFalse(TEXT("so it pays nothing"), First->PaysForItsDeath());
	TestFalse(TEXT("and is none of the floor's own"), Scene.Mode->FloorEnemies.Contains(First));
	TestEqual(TEXT("both are counted as standing"), Scene.Mode->VoidlingsNow().Num(), 2);

	First->SetActorLocation(Scene.Player->GetActorLocation() + FVector(100.0, 0.0, 0.0));
	Second->SetActorLocation(Scene.Player->GetActorLocation() - FVector(100.0, 0.0, 0.0));
	Scene.Beat();
	TestEqual(TEXT("beside the player both cling"), Scene.Mode->VoidParasiteStacksHeld(), 2);
	TestEqual(TEXT("and stand no longer"), Scene.Mode->VoidlingsNow().Num(), 0);
	TestEqual(TEXT("and take 12% of the damage"), Scene.TakenFrom(TEXT("attack_damage")), 12.0f, 0.001f);

	TestFalse(TEXT("set-up: the player stands in no light"),
			  Scene.Mode->StandsInALight(Scene.Player->GetActorLocation()));
	TestEqual(TEXT("**the room takes both off**"), Scene.Mode->TakeTheVoidlingsOff(TEXT("a lit seal")), 2);
	TestEqual(TEXT("none clings"), Scene.Mode->VoidParasiteStacksHeld(), 0);
	Scene.Beat();
	TestEqual(TEXT("and the next beat gives back what they took"), Scene.TakenFrom(TEXT("attack_damage")), 0.0f, 0.001f);
	TestEqual(TEXT("with none on the player there is none to take off"),
			  Scene.Mode->TakeTheVoidlingsOff(TEXT("a lit seal")), 0);
	return true;
}

/**
 * AN OLDER SAVE'S VOIDLING, written while a voidling was an Imp with a mark on it: its record names the Imp's row, and the
 * rule that raised it. It comes back as this creature, with the health it had, in its rule and paying nothing. CONTROL: an
 * Imp's record without the rule comes back as an Imp. NOTHING IS WRITTEN TO DISK.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingOlderSaveTest,
	"Cataclysm.Voidling.ASavedOneComesBackAsAVoidlingWhateverItsRowSays")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {FName(VoidlingRules::VoidParasiteKey)}))
	{
		return false;
	}
	FCataclysmSavedCreature OfTheRule;
	OfTheRule.ArchetypeRow = FName(TEXT("Imp"));
	OfTheRule.RaisedBy = FName(TEXT("Voidling"));
	OfTheRule.Location = Scene.Player->GetActorLocation() + FVector(800.0, 0.0, 0.0);
	OfTheRule.Health = 40.0f;
	OfTheRule.MaxHealth = 87.0f;
	FCataclysmSavedCreature AnImp = OfTheRule;
	AnImp.RaisedBy = NAME_None;
	AnImp.Location += FVector(400.0, 0.0, 0.0);
	TestEqual(TEXT("**the rule's record is put back as this class, though its row is the Imp's**"),
			  Scene.Mode->ClassToRestore(OfTheRule).Get(), Voidling_t::StaticClass());
	TestNull(TEXT("CONTROL: an Imp's is put back by its row"), Scene.Mode->ClassToRestore(AnImp).Get());

	FCataclysmSavedFloor Floor;
	Floor.Creatures.Add(OfTheRule);
	Floor.Creatures.Add(AnImp);
	const FCataclysmFloorRestored Restored = FCataclysmSaveApply::DungeonFloorInto(*Scene.Mode, Floor);
	if (!TestEqual(TEXT("both are put back"), Restored.Spawned.Num(), 2))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Back = Restored.Spawned[0].Key;
	const ACataclysmEnemyCharacter* TheImp = Restored.Spawned[1].Key;
	if (!TestNotNull(TEXT("the rule's"), Back) || !TestNotNull(TEXT("and the Imp"), TheImp))
	{
		return false;
	}
	TestTrue(TEXT("the rule's is a voidling"), Back->IsA<Voidling_t>());
	TestEqual(TEXT("with the health it had"), VoidlingTestHealthOf(Back), 40.0f, 0.01f);
	TestTrue(TEXT("CONTROL: the other is an Imp"), TheImp->IsA<ACataclysmImpCharacter>());

	Scene.Mode->RestoreCreatureRoles(*Back, OfTheRule);
	TestTrue(TEXT("and it is one of the rule's again"), Scene.Mode->VoidlingsNow().Contains(Back));
	TestFalse(TEXT("which pays nothing"), Back->PaysForItsDeath());
	TestFalse(TEXT("and is none of the floor's own"), Scene.Mode->FloorEnemies.Contains(Back));
	return true;
}

/**
 * NO FLOOR RULE GIVES A VOIDLING A PART TO PLAY, for it leaves the floor without dying when it clings: a part that ends
 * with its holder's death would not end, and one that pays for that death could not be earned. ON A FLOOR WHERE THEY WOULD
 * BE CHOSEN: every voidling is Elite and every other creature of the floor's groups Common, and each of these rules takes
 * the rarest, an Elite, or any. Blood Bond binds on a beat, so it has a floor of its own below. CONTROLS: each part that a
 * Common may be raised to is held, and by none of them.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingPartsTest, "Cataclysm.Voidling.NoFloorRuleGivesAVoidlingAPart")
{
	using namespace CataclysmVoidlingTest;
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole()))
	{
		return false;
	}
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	Mode->VoidlingRarityStep = 1;
	Mode->ImpRarityStep = 0;
	Mode->RiftDuelistRarityStep = 0;
	Mode->BruteRarityStep = 0;
	Mode->AbyssalWardenRarityStep = 0;
	Mode->CorruptedSentinelRarityStep = 0;
	Mode->AnglerRarityStep = 0;
	const FName Chains(VoidlingRules::SoulChainsKey);
	const TArray<FName> Rows = {FName(VoidlingRules::MarchOfProgressKey), FName(VoidlingRules::FieldMedicKey),
								FName(VoidlingRules::PlagueHarbingersKey), FName(VoidlingRules::PlaguebearerKey),
								FName(VoidlingRules::MoraleBreakKey), FName(VoidlingRules::InfernalSealsKey), Chains};
	if (!Scene.EnterTheFirstWhere(*this, Rows, [&Scene, Mode, Chains]
		{ return Scene.OfTheFloorsOwn().Num() >= 3 && Mode->GatedShortcutsOf(Chains).Num() > 0; }))
	{
		return false;
	}
	const TArray<Voidling_t*> Own = Scene.OfTheFloorsOwn();
	AddInfo(FString::Printf(TEXT("VOIDLINGS AND PARTS: dungeon seed %d, floor 2, %d of %d creatures are voidlings"),
							Mode->DungeonSeed, Own.Num(), Mode->FloorEnemies.Num()));
	for (const Voidling_t* Voidling : Own)
	{
		TestEqual(TEXT("set-up: every voidling is Elite"), Voidling->RarityStep, 1);
		TestFalse(TEXT("none is the floor's medic"), Voidling->bHealsAlliesForTheFloorRule);
		TestFalse(TEXT("none is a Plague Harbinger"), Voidling->bPlagueHarbinger);
		TestFalse(TEXT("none is the Plaguebearer"), Voidling->bIsPlaguebearer);
		TestFalse(TEXT("none leads its group's morale"), Voidling->bIsMoraleLeader);
		TestFalse(TEXT("none bears a seal"), Voidling->bIsASealBearer);
	}
	TestTrue(TEXT("CONTROL: an Elite leads the morale of a group of three"), VoidlingRules::MoraleBreakLeads(1, 3));

	const ACataclysmEnemyCharacter* Commander = Mode->TheFloorsCommander();
	TestTrue(TEXT("CONTROL: the floor has its Commander, which is no voidling"),
			 Commander && !Commander->IsA<Voidling_t>());
	int32 Medics = 0;
	int32 Harbingers = 0;
	int32 Plaguebearers = 0;
	for (const TObjectPtr<ACataclysmEnemyCharacter>& Creature : Mode->FloorEnemies)
	{
		Medics += IsValid(Creature) && Creature->bHealsAlliesForTheFloorRule ? 1 : 0;
		Harbingers += IsValid(Creature) && Creature->bPlagueHarbinger ? 1 : 0;
		Plaguebearers += IsValid(Creature) && Creature->bIsPlaguebearer ? 1 : 0;
	}
	TestEqual(TEXT("CONTROL: it has its medic"), Medics, 1);
	TestTrue(TEXT("CONTROL: and Plague Harbingers"), Harbingers > 0);
	TestEqual(TEXT("CONTROL: and its Plaguebearer"), Plaguebearers, 1);
	TestEqual(TEXT("CONTROL: and as many seal bearers as it needs"), Mode->InfernalSealBearersNow().Num(),
			  VoidlingRules::InfernalSealsPieces);
	int32 ChainBearers = 0;
	for (int32 Gate = 0; Gate < Mode->GatedShortcutsOf(Chains).Num(); ++Gate)
	{
		for (const ACataclysmEnemyCharacter* Bearer : Mode->SoulChainBearersNow(Gate))
		{
			++ChainBearers;
			TestFalse(TEXT("no voidling bears a chain"), Bearer->IsA<Voidling_t>());
		}
	}
	TestTrue(TEXT("CONTROL: its first gate's chains are borne"), ChainBearers > 0);

	// BLOOD BOND, WHICH BINDS THE NEAREST ELITE THAT NOTICES THE PLAYER, ON A BEAT.
	if (!Scene.Enter(*this, ECataclysmType::Void, {FName(VoidlingRules::BloodBondKey)}))
	{
		return false;
	}
	Voidling_t* Near = Scene.OneOfTheFloors(300.0f);
	ACataclysmEnemyCharacter* Imp = Scene.World->SpawnActor<ACataclysmImpCharacter>(
		ACataclysmImpCharacter::StaticClass(), FVector(20000.0, 20000.0, 0.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a voidling 3 m from the player"), Near) || !TestNotNull(TEXT("and an Imp"), Imp))
	{
		return false;
	}
	Near->SetRarityStep(1);
	Imp->SetRarityStep(1);
	Mode->FloorEnemies.Add(Imp);
	Scene.Beat();
	TestNull(TEXT("**an Elite voidling that notices the player is not bound**"), Mode->BloodBondedOnTheFloor());
	Imp->SetActorLocation(Scene.Player->GetActorLocation() + FVector(500.0, 0.0, 0.0));
	Scene.Beat();
	TestTrue(TEXT("CONTROL: an Elite Imp further off is"), Mode->BloodBondedOnTheFloor() == Imp);
	return true;
}

// ===================================================================================================================
// Its body
// ===================================================================================================================

/**
 * ITS BODY: the Dusk lane minion of the Paragon Minions pack at 0.7 of its size, its feet on its capsule's bottom, with the
 * Imp's clips, and the placeholder cylinder hidden. Without the pack, which only the main checkout has, what is checked is
 * that the cylinder is kept.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingBodyTest, "Cataclysm.Voidling.ItWearsTheDuskMinionAndHidesThePlaceholder")
{
	using namespace CataclysmVoidlingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Voidling_t* Voidling = SpawnVoidlingAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a voidling"), Voidling)
		|| !TestNotNull(TEXT("a placeholder to hide"), Voidling->PlaceholderBody.Get()))
	{
		return false;
	}
	TestEqual(TEXT("its body is worn at 0.7 of its size"), Voidling->GetBodyScale(), 0.7f, 0.001f);
	const bool bDressed = Voidling->ResolveBody(/*bIncludeAnimation=*/true);
	TestEqual(TEXT("the placeholder is hidden exactly when the body resolved"), Voidling->PlaceholderBody->IsVisible(),
			  !bDressed);
	if (!bDressed)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Minions pack is not present, so what was checked is that the placeholder is KEPT; the body, "
				 "its size and its clips were not."));
		return true;
	}

	const USkeletalMeshComponent* Worn = Voidling->GetMesh();
	const USkeletalMesh* Body = Worn->GetSkeletalMeshAsset();
	if (!TestNotNull(TEXT("it wears a body"), Body))
	{
		return false;
	}
	TestEqual(TEXT("the pack's Dusk minion"), Body->GetPathName(), FString(Voidling_t::BodyMeshPathInUse));
	TestEqual(TEXT("at 0.7 of its size"), static_cast<float>(Worn->GetRelativeScale3D().Z), 0.7f, 0.001f);
	TestEqual(TEXT("its feet on its capsule's bottom"), static_cast<float>(Worn->GetRelativeLocation().Z), -61.565f, 0.01f);
	AddInfo(FString::Printf(TEXT("VOIDLING BODY: its mesh's bounds are %.1f cm tall at the size it was authored, %.1f cm as "
								 "worn; its capsule is %.1f cm tall"),
							2.0 * Body->GetImportedBounds().BoxExtent.Z, 2.0 * 0.7 * Body->GetImportedBounds().BoxExtent.Z,
							2.0 * Voidling->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));

	TestNotNull(TEXT("its standing clip"), Voidling->IdleAnimation.Get());
	TestNotNull(TEXT("its walking clip"), Voidling->JogAnimation.Get());
	TestEqual(TEXT("five swipes"), Voidling->SwingAnimations.Num(), 5);
	TestEqual(TEXT("five deaths"), Voidling->DeathAnimations.Num(), 5);
	TestEqual(TEXT("four hit reactions"), Voidling->HitReactionAnimations.Num(), 4);
	for (const TObjectPtr<UAnimSequence>& Clip : Voidling->SwingAnimations)
	{
		if (TestNotNull(TEXT("each swipe loaded"), Clip.Get()))
		{
			TestEqual(TEXT("0.8 s long, inside its 0.9 s interval"), Clip->GetPlayLength(), 0.8f, 0.01f);
		}
	}
	for (const TObjectPtr<UAnimSequence>& Clip : Voidling->DeathAnimations)
	{
		TestNotNull(TEXT("each death loaded"), Clip.Get());
	}
	for (const TObjectPtr<UAnimSequence>& Clip : Voidling->HitReactionAnimations)
	{
		TestNotNull(TEXT("each hit reaction loaded"), Clip.Get());
	}
	return true;
}

/**
 * THOSE THAT CLING ARE SEEN ON THE PLAYER, as many as the dungeon counts and never more than five: one springs and then
 * holds; a sixth stays on the floor; a light makes all let go, and they are gone after they have fallen
 * apart; and when the count goes to nought without a light, as when a floor ends, they are gone at once. A count that
 * nobody sprang for, a loaded save's, is shown at once.
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingSeenClingingTest, "Cataclysm.Voidling.AsManyAreSeenOnThePlayerAsCling")
{
	using namespace CataclysmVoidlingTest;
	IConsoleVariable* OwnBodies = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.OwnBodies"));
	if (!TestNotNull(TEXT("the switch for the bodies of our own"), OwnBodies))
	{
		return false;
	}
	const int32 Was = OwnBodies->GetInt();
	OwnBodies->SetWithCurrentPriority(1);
	ON_SCOPE_EXIT { OwnBodies->SetWithCurrentPriority(Was); };
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	UCataclysmClingingVoidlings* Seen = Scene.Player->ClingingVoidlings;
	if (!TestNotNull(TEXT("what draws them"), Seen))
	{
		return false;
	}
	const auto Follow = [&Scene, Seen](float Seconds)
	{
		for (float Left = Seconds; Left > 0.0f; Left -= 0.05f)
		{
			Seen->Follow(Scene.Mode->VoidParasiteStacksHeld(), 0.05f);
		}
	};
	if (!Voidling_t::LoadOwnClip(TEXT("Cling")) || !Scene.Player->GetMesh()->GetSkeletalMeshAsset())
	{
		if (!Scene.LetThemCling(*this, 1))
		{
			return false;
		}
		Follow(0.1f);
		TestEqual(TEXT("without the body's files nothing is drawn"), Seen->Holding(), 0);
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Voidling's own body or the player's is not installed, so what was checked is that one clings by the rule "
				 "and nothing is drawn; the drawn bodies were not."));
		return true;
	}

	if (!Scene.LetThemCling(*this, 1))
	{
		return false;
	}
	Follow(0.05f);
	TestEqual(TEXT("**one that clings is seen at once**"), Seen->Holding(), 1);
	if (!Scene.LetThemCling(*this, 4))
	{
		return false;
	}
	Follow(0.5f);
	TestEqual(TEXT("**and five when five cling**"), Seen->Holding(), 5);
	const Voidling_t* Sixth = Scene.OneOfTheFloors(100.0f);
	Scene.Beat();
	TestTrue(TEXT("a sixth stays on the floor, and the count at five"),
			 IsValid(Sixth) && Scene.Mode->VoidParasiteStacksHeld() == 5);
	Follow(0.5f);
	TestEqual(TEXT("**and five are seen**"), Seen->Holding(), 5);

	Scene.Mode->TakeTheVoidlingsOff(TEXT("a test's light"));
	Follow(0.05f);
	TestEqual(TEXT("**in a light none holds**"), Seen->Holding(), 0);
	TestEqual(TEXT("and all five let go"), Seen->Falling(), 5);
	Follow(UCataclysmClingingVoidlings::LetGoSeconds + UCataclysmClingingVoidlings::FallsApartSeconds + 0.2f);
	TestEqual(TEXT("and are gone once they have fallen apart"), Seen->Falling(), 0);

	Seen->Follow(3, 0.05f);
	TestEqual(TEXT("**three that nobody saw spring hold at once, after a loaded save**"), Seen->Holding(), 3);
	Seen->Follow(0, 0.05f);
	TestEqual(TEXT("**and with no light they are gone at once**"), Seen->Holding() + Seen->Falling(), 0);
	return true;
}

/**
 * NONE THAT CLINGS IS SUNK INTO THE PLAYER. For each of the five: how far the player's skin stands out past its belly, along
 * the way it holds on, measured in the pose the player's body was made in. The first film of 2026-12-23 showed the one on
 * the back with only a dark patch of it outside. Prints "VOIDLING SINKS".
 */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingOutsideTheSkinTest, "Cataclysm.Voidling.NoneThatClingsIsSunkIntoThePlayer")
{
	using namespace CataclysmVoidlingTest;
	/** `BellyCm` in CataclysmClingingVoidlings.cpp, at the size the creature is made in. */
	constexpr double BellyCm = 15.0;
	constexpr double RoundItCm = 6.0;
	constexpr double NoFartherCm = 20.0;
	constexpr double MostSunkCm = 4.0;

	IConsoleVariable* OwnBodies = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.OwnBodies"));
	if (!TestNotNull(TEXT("the switch for the bodies of our own"), OwnBodies))
	{
		return false;
	}
	const int32 Was = OwnBodies->GetInt();
	OwnBodies->SetWithCurrentPriority(1);
	ON_SCOPE_EXIT { OwnBodies->SetWithCurrentPriority(Was); };
	const FVoidlingScene Scene;
	if (!TestTrue(TEXT("a world, a player and a dungeon"), Scene.IsWhole())
		|| !Scene.Enter(*this, ECataclysmType::Void, {}))
	{
		return false;
	}
	USkeletalMeshComponent* Player = Scene.Player->GetMesh();
	const USkeletalMesh* Mesh = Player->GetSkeletalMeshAsset();
	if (!Voidling_t::LoadOwnClip(TEXT("Cling")) || !Mesh || !Mesh->GetImportedModel() || Mesh->GetImportedModel()->LODModels.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Voidling's own body or the player's is not installed, so nothing was measured."));
		return true;
	}
	UCataclysmClingingVoidlings* Seen = Scene.Player->ClingingVoidlings;
	Seen->Follow(UCataclysmClingingVoidlings::Places, 0.05f);
	if (!TestEqual(TEXT("five hold"), Seen->Holding(), UCataclysmClingingVoidlings::Places))
	{
		return false;
	}

	TArray<FSoftSkinVertex> Skin;
	Mesh->GetImportedModel()->LODModels[0].GetVertices(Skin);
	const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
	for (int32 Place = 0; Place < UCataclysmClingingVoidlings::Places; ++Place)
	{
		const FName Name = UCataclysmClingingVoidlings::BoneOf(Place);
		const TObjectPtr<USceneComponent>* One = Player->GetAttachChildren().FindByPredicate(
			[Name](const TObjectPtr<USceneComponent>& Child) { return Child && Child->GetAttachSocketName() == Name && Child->IsA<USkeletalMeshComponent>(); });
		if (!TestNotNull(FString::Printf(TEXT("one holds %s"), *Name.ToString()), One))
		{
			continue;
		}
		FTransform Made = FTransform::Identity;
		for (int32 Bone = Bones.FindBoneIndex(Name); Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			Made = Made * Bones.GetRefBonePose()[Bone];
		}
		const FTransform Held = (*One)->GetComponentTransform().GetRelativeTransform(Player->GetSocketTransform(Name)) * Made;
		const FVector Out = -Held.GetUnitAxis(EAxis::Y);
		const FVector Belly = Held.GetLocation() + Out * BellyCm * Held.GetScale3D().Y;
		double Sunk = -NoFartherCm;
		int32 Measured = 0;
		for (const FSoftSkinVertex& Point : Skin)
		{
			const FVector From = FVector(Point.Position) - Belly;
			const double Along = From | Out;
			if ((From - Out * Along).Size() < RoundItCm && FMath::Abs(Along) < NoFartherCm)
			{
				Sunk = FMath::Max(Sunk, Along);
				++Measured;
			}
		}
		AddInfo(FString::Printf(TEXT("VOIDLING SINKS: %s %.1f cm past its belly, %d points"), *Name.ToString(), Sunk, Measured));
		TestTrue(FString::Printf(TEXT("the player's skin is found at %s"), *Name.ToString()), Measured > 0);
		TestTrue(FString::Printf(TEXT("**the one on %s is outside the skin** (%.1f cm)"), *Name.ToString(), Sunk), Sunk <= MostSunkCm);
	}
	return true;
}

/** ITS OWN BODY HAS ITS OWN MOVEMENTS, every one of them installed, and each swipe is as long as today's. */
CATACLYSM_VOIDLING_TEST(FCataclysmVoidlingOwnMovementsTest, "Cataclysm.Voidling.ItsOwnBodyHasItsOwnMovements")
{
	using namespace CataclysmVoidlingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Voidling_t* Voidling = SpawnVoidlingAt(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("a voidling"), Voidling))
	{
		return false;
	}
	TestFalse(TEXT("it wears none of its own until one is chosen"), Voidling->IsInItsOwnBody());
	if (!Voidling->ChooseItsOwnBody(0))
	{
		TestFalse(TEXT("and none when the files are absent"), Voidling->IsInItsOwnBody());
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Voidling's own body is not installed; its movements were not checked."));
		return true;
	}
	TestTrue(TEXT("it is dressed"), Voidling->ResolveBody(/*bIncludeAnimation=*/true));
	TestNotNull(TEXT("it stands"), Voidling->IdleAnimation.Get());
	TestNotNull(TEXT("it runs"), Voidling->JogAnimation.Get());
	TestEqual(TEXT("five swipes"), Voidling->SwingAnimations.Num(), 5);
	for (const TObjectPtr<UAnimSequence>& Clip : Voidling->SwingAnimations)
	{
		if (TestNotNull(TEXT("each installed"), Clip.Get()))
		{
			TestEqual(TEXT("0.8 s long, as today's"), Clip->GetPlayLength(), 0.8f, 0.01f);
		}
	}
	TestEqual(TEXT("three deaths"), Voidling->DeathAnimations.Num(), 3);
	TestEqual(TEXT("four hit reactions"), Voidling->HitReactionAnimations.Num(), 4);
	for (const TObjectPtr<UAnimSequence>& Clip : Voidling->DeathAnimations)
	{
		TestNotNull(TEXT("each death installed"), Clip.Get());
	}
	for (const TObjectPtr<UAnimSequence>& Clip : Voidling->HitReactionAnimations)
	{
		TestNotNull(TEXT("each hit reaction installed"), Clip.Get());
	}
	for (const TCHAR* Name : {TEXT("Climb"), TEXT("Stunned"), TEXT("Down"), TEXT("Dragged"), TEXT("Run_Afraid"),
							  TEXT("Cling_Spring"), TEXT("Cling"), TEXT("Cling_LetGo")})
	{
		TestNotNull(FString::Printf(TEXT("%s is installed"), Name), Voidling_t::LoadOwnClip(Name));
	}
	return true;
}

#undef CATACLYSM_VOIDLING_TEST

#endif // WITH_AUTOMATION_TESTS
