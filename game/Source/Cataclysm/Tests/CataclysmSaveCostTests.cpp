// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformProcess.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UnrealType.h"

/**
 * What a frequent save costs the game thread. Issue #3032.
 *
 * TWO CHANGES OF 2026-12-21, and each could go wrong without anything looking wrong in play:
 * - a fight is saved as it starts and not once for each creature in it. Saving too seldom would lose the moment a player
 *   is drawn into a fight, or a boss joins one, which section 6 of `docs/Save_System_Design.md` writes on purpose;
 * - an asynchronous save turns the record into text in its own task, from a copy. Text made from the record itself could
 *   hold half of the next frame's gather, and would still be a file that loads.
 *
 * NOTHING HERE MEASURES A TIME. `tools/frame_benchmark.py` does.
 */
namespace CataclysmSaveCostTest
{
	constexpr float M = 100.0f;
	constexpr int32 UserIndex = 0;

	/** A player possessed by the game's own controller, as `CataclysmMinionThreatTests.cpp` makes one, or null. */
	static ACataclysmPlayerCharacter* SpawnThePlayer(FAutomationTestBase& Test, UWorld* World)
	{
		ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
		FActorSpawnParameters OwnedByTheController;
		OwnedByTheController.Owner = Controller;
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(OwnedByTheController);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (State && Controller && Player)
		{
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
		}
		Test.TestNotNull(TEXT("set-up: a player possessed by the game's own controller"), Player);
		return Player;
	}

	/** The brain of a new monster of `Kind` at `Where`, which deals no damage and looks at the player's place, or null. */
	static ACataclysmEnemyController* SpawnABrainAt(
		UWorld* World, const FVector& Where,
		TSubclassOf<ACataclysmEnemyCharacter> Kind = ACataclysmEnemyCharacter::StaticClass())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Monster = World->SpawnActor<ACataclysmEnemyCharacter>(
			Kind, Where, (-Where).Rotation(), Params);
		if (!Monster)
		{
			return nullptr;
		}
		Monster->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Monster->SetHealth(100000.0f);
		Monster->SetAttackDamage(0.0f);
		return Cast<ACataclysmEnemyController>(Monster->GetController());
	}
}

/**
 * Six creatures notice the player and the game is asked to save once, on the first. The player goes out of sight of all
 * of them and comes back, and it is asked once more.
 *
 * COUNTED BY THE WRITER, which has been told no run and so counts each trigger instead of writing. Nothing dies, is
 * picked up or loses health here, and no timer runs, so a fight starting is the only trigger there is.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCostPack,
	"Cataclysm.SaveCost.APackNoticingThePlayerIsSavedOnceAndAgainWhenThePlayerComesBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCostPack::RunTest(const FString&)
{
	using namespace CataclysmSaveCostTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player = SpawnThePlayer(*this, World);
	const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(World);
	if (!Player || !TestNotNull(TEXT("set-up: the world has a save writer"), Writer)
		|| !TestFalse(TEXT("set-up: which has been told no run"), Writer->IsWriting()))
	{
		return false;
	}

	constexpr int32 PackSize = 6;
	TArray<ACataclysmEnemyController*> Pack;
	for (int32 Index = 0; Index < PackSize; ++Index)
	{
		Pack.Add(SpawnABrainAt(World, FRotator(0.0f, Index * 60.0f, 0.0f).RotateVector(FVector(4.0f * M, 0.0f, 0.0f))));
	}
	if (!TestFalse(TEXT("set-up: six monsters with brains"), Pack.Contains(nullptr)))
	{
		return false;
	}

	const auto EachThinks = [&Pack](const AActor* Expected)
	{
		int32 Fighting = 0;
		for (ACataclysmEnemyController* Brain : Pack)
		{
			Brain->Think();
			Fighting += Brain->CurrentTarget.Get() == Expected ? 1 : 0;
		}
		return Fighting;
	};

	const int32 Before = Writer->TriggersWithNowhereToWrite();
	Pack[0]->Think();
	TestEqual(TEXT("the first creature to notice the player is a fight starting"),
			  Writer->TriggersWithNowhereToWrite() - Before, 1);
	TestTrue(TEXT("and is what the writer was told"), Writer->LastTrigger() == ECataclysmSaveTrigger::FightStarted);

	TestEqual(TEXT("set-up: all six are fighting the player"), EachThinks(Player), PackSize);
	TestEqual(TEXT("**the other five add no save**"), Writer->TriggersWithNowhereToWrite() - Before, 1);

	Player->SetActorLocation(FVector(1000.0f * M, 0.0f, 0.0f));
	// ONCE THEY HAVE FORGOTTEN THE PLAYER: for five seconds each goes on after whom it noticed (2026-12-23).
	World->TimeSeconds += ACataclysmEnemyController::ForgetsAfterSeconds + 0.1f;
	TestEqual(TEXT("set-up: with the player a kilometre away nobody is fighting"), EachThinks(nullptr), PackSize);
	TestEqual(TEXT("losing the player is not a save"), Writer->TriggersWithNowhereToWrite() - Before, 1);

	Player->SetActorLocation(FVector::ZeroVector);
	TestEqual(TEXT("set-up: and all six notice the player again"), EachThinks(Player), PackSize);
	TestEqual(TEXT("**which is a second fight, and one save**"), Writer->TriggersWithNowhereToWrite() - Before, 2);
	return true;
}

/**
 * The player's minions start a fight of their own while no monster has noticed anybody. It is saved once, on the first
 * minion. The second minion adds no save. Then their target dies, which is saved for itself, and both go on to the next
 * monster without another save.
 *
 * AT THAT MOMENT NOBODY LIVING IS FIGHTING, so the rule about who is fighting would answer yes, which is checked. What
 * stops the save is that the dead target is still the brain's target, so the next one is not a notice.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCostMinions,
	"Cataclysm.SaveCost.AMinionsFightIsSavedOnceAndAKillAndItsNextTargetAreNotSavedTwice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCostMinions::RunTest(const FString&)
{
	using namespace CataclysmSaveCostTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player = SpawnThePlayer(*this, World);
	const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(World);
	TArray<ACataclysmEnemyController*> Imps;
	for (const float Side : {-1.0f, 1.0f})
	{
		ACataclysmMinion* Imp = Player ? ACataclysmMinion::Spawn(Player, FVector(0.0f, Side * M, 0.0f), 60.0f, false,
															   TEXT("Imp"))
									   : nullptr;
		if (Imp)
		{
			Imp->StandsReady();
		}
		Imps.Add(Imp ? Cast<ACataclysmEnemyController>(Imp->GetController()) : nullptr);
	}
	// NEITHER MONSTER THINKS IN THIS TEST, so only the minions fight.
	const ACataclysmEnemyController* Near = SpawnABrainAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	const ACataclysmEnemyController* Far = SpawnABrainAt(World, FVector(8.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a writer, two Imps with brains and two monsters"),
				  Writer && !Imps.Contains(nullptr) && Near && Far))
	{
		return false;
	}

	const int32 Before = Writer->TriggersWithNowhereToWrite();
	Imps[0]->Think();
	ACataclysmEnemyCharacter* First = Cast<ACataclysmEnemyCharacter>(Imps[0]->CurrentTarget.Get());
	if (!TestNotNull(TEXT("set-up: the first Imp fights a monster"), First))
	{
		return false;
	}
	TestEqual(TEXT("**the first Imp to notice a monster is a fight starting**"),
			  Writer->TriggersWithNowhereToWrite() - Before, 1);

	Imps[1]->Think();
	TestTrue(TEXT("set-up: the second Imp fights the same one"), Imps[1]->CurrentTarget.Get() == First);
	TestEqual(TEXT("**the second Imp adds no save**"), Writer->TriggersWithNowhereToWrite() - Before, 1);

	First->HandleDeath();
	TestTrue(TEXT("the kill is saved for itself"),
			 Writer->TriggersWithNowhereToWrite() - Before == 2
				 && Writer->LastTrigger() == ECataclysmSaveTrigger::CreatureDied);

	const APawn* Next = First == Near->GetPawn() ? Far->GetPawn() : Near->GetPawn();
	TestTrue(TEXT("control: nobody living is fighting, so a notice now would start a fight"), Imps[0]->StartsAFight(Next));
	Imps[0]->Think();
	Imps[1]->Think();
	TestTrue(TEXT("set-up: both go on to the other monster"),
			 Imps[0]->CurrentTarget.Get() == Next && Imps[1]->CurrentTarget.Get() == Next);
	TestEqual(TEXT("**and the kill is the only save**"), Writer->TriggersWithNowhereToWrite() - Before, 2);
	return true;
}

/**
 * A boss that starts fighting is saved though another creature is already fighting the player: a Gatekeeper, a Cataclysm
 * arena's boss, and a creature at the Boss rung. One rung lower is not a boss. Nor is a Gatekeeper on the player's side.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCostBoss,
	"Cataclysm.SaveCost.ABossNoticingThePlayerIsSavedThoughOthersAreAlreadyFighting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCostBoss::RunTest(const FString&)
{
	using namespace CataclysmSaveCostTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player = SpawnThePlayer(*this, World);
	const UCataclysmSaveWriter* Writer = UCataclysmSaveWriter::In(World);
	ACataclysmEnemyController* First = SpawnABrainAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyController* Second = SpawnABrainAt(World, FVector(0.0f, 5.0f * M, 0.0f));
	ACataclysmEnemyController* Gatekeeper =
		SpawnABrainAt(World, FVector(-7.0f * M, 0.0f, 0.0f), ACataclysmGatekeeperCharacter::StaticClass());
	if (!TestTrue(TEXT("set-up: a player, a writer, two monsters and a Gatekeeper"),
				  Player && Writer && First && Second && Gatekeeper))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Keeper = Cast<ACataclysmEnemyCharacter>(Gatekeeper->GetPawn());
	Keeper->SetRarityStep(0);

	const int32 Before = Writer->TriggersWithNowhereToWrite();
	First->Think();
	Second->Think();
	TestTrue(TEXT("set-up: two monsters are fighting the player"),
			 First->CurrentTarget.Get() == Player && Second->CurrentTarget.Get() == Player);
	TestEqual(TEXT("which is one save"), Writer->TriggersWithNowhereToWrite() - Before, 1);

	Gatekeeper->Think();
	TestTrue(TEXT("set-up: the Gatekeeper is fighting the player, and is no boss by its rung"),
			 Gatekeeper->CurrentTarget.Get() == Player && !Keeper->IsBoss());
	TestEqual(TEXT("**the Gatekeeper noticing the player is a second**"),
			  Writer->TriggersWithNowhereToWrite() - Before, 2);
	Gatekeeper->Think();
	TestEqual(TEXT("**and it going on fighting is not a third**"), Writer->TriggersWithNowhereToWrite() - Before, 2);

	// THE OTHER KINDS OF BOSS, asked by hand on a monster that is not the one fighting.
	ACataclysmEnemyCharacter* Other = Cast<ACataclysmEnemyCharacter>(Second->GetPawn());
	Second->CurrentTarget = nullptr;
	Other->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep - 1);
	TestFalse(TEXT("**control: a creature one rung below Boss starts no fight while others fight the player**"),
			  Second->StartsAFight(Player));
	Other->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestTrue(TEXT("**one at the Boss rung does**"), Second->StartsAFight(Player));
	Other->SetRarityStep(0);
	Other->bIsACataclysmArenaBoss = true;
	TestTrue(TEXT("**so does a Cataclysm arena's boss, whatever its rung**"), Second->StartsAFight(Player));

	Keeper->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	TestFalse(TEXT("**a Gatekeeper on the player's side is not a boss here**"),
			  Gatekeeper->StartsAFight(First->GetPawn()));
	return true;
}

/**
 * Who has to be fighting already for a new notice to start no fight. The targets are set by hand, so each line asks one
 * thing: the player's minions fighting does not hide the player's own fight, and the dead fight nobody.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCostWho,
	"Cataclysm.SaveCost.AMinionsFightDoesNotHideThePlayersAndTheDeadFightNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCostWho::RunTest(const FString&)
{
	using namespace CataclysmSaveCostTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player = SpawnThePlayer(*this, World);
	ACataclysmMinion* Imp = Player ? ACataclysmMinion::Spawn(Player, FVector(2.0f * M, 0.0f, 0.0f), 60.0f, false, TEXT("Imp"))
								   : nullptr;
	ACataclysmEnemyController* ImpsBrain = Imp ? Cast<ACataclysmEnemyController>(Imp->GetController()) : nullptr;
	ACataclysmEnemyController* First = SpawnABrainAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyController* Second = SpawnABrainAt(World, FVector(0.0f, 4.0f * M, 0.0f));
	ACataclysmEnemyController* Third = SpawnABrainAt(World, FVector(0.0f, -4.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the player's Imp has the brain a monster has, and there are three monsters"),
				  ImpsBrain && First && Second && Third))
	{
		return false;
	}
	for (ACataclysmEnemyController* Brain : {ImpsBrain, First, Second, Third})
	{
		Brain->CurrentTarget = nullptr;
	}

	TestTrue(TEXT("with nobody fighting, a monster noticing the Imp starts a fight"), First->StartsAFight(Imp));
	First->CurrentTarget = Imp;
	TestFalse(TEXT("**the Imp noticing that monster starts no second one**"), ImpsBrain->StartsAFight(First->GetPawn()));
	TestFalse(TEXT("nor does another monster noticing the Imp"), Second->StartsAFight(Imp));

	TestTrue(TEXT("**a monster noticing the player does: nobody was fighting the player**"), Second->StartsAFight(Player));
	Second->CurrentTarget = Player;
	TestFalse(TEXT("**and the next one to notice the player does not**"), Third->StartsAFight(Player));

	First->CurrentTarget = nullptr;
	APawn* Dying = Second->GetPawn();
	UCataclysmSkillEffects::MarkDead(Dying);
	TestTrue(TEXT("set-up: the monster fighting the player died and still holds its target"),
			 UCataclysmSkillEffects::IsDead(Dying) && Second->GetPawn() == Dying && Second->CurrentTarget.Get() == Player);
	TestTrue(TEXT("**a dead monster is not fighting the player, so the next to notice starts a fight**"),
			 Third->StartsAFight(Player));

	TestFalse(TEXT("noticing nobody starts nothing"), Third->StartsAFight(nullptr));
	return true;
}

/**
 * An asynchronous save writes the record as it was when it was asked for, byte for byte what the synchronous one would
 * have written, though the record is emptied before the write begins.
 *
 * THE COMMITTED EXAMPLE RUN IS WHAT IS SAVED, so every kind of field a run holds is copied: lists, maps and structures
 * inside structures. THE WRITES ARE HELD while the record is emptied, so the task cannot have read it first.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCostCopy,
	"Cataclysm.SaveCost.AnAsynchronousSaveHoldsTheRecordAsItWasWhenItWasAskedFor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCostCopy::RunTest(const FString&)
{
	using namespace CataclysmSaveCostTest;

	FString Fixture;
	FString Reason;
	ECataclysmSaveLoadResult Loaded = ECataclysmSaveLoadResult::SlotIsEmpty;
	UCataclysmRunSave* Record = nullptr;
	if (CataclysmSaveFixtures::Read(TEXT("Run_v23.json"), Fixture, Reason))
	{
		Record = Cast<UCataclysmRunSave>(FCataclysmSaveStorage::FromJson(
			Fixture, UCataclysmRunSave::StaticClass(), GetTransientPackage(), Loaded, Reason));
	}
	FString Expected;
	if (!TestNotNull(FString::Printf(TEXT("set-up: the committed example run loads (%s)"), *Reason), Record)
		|| !TestTrue(TEXT("set-up: and turns into text"), FCataclysmSaveStorage::ToJson(Record, Expected, Reason)))
	{
		return false;
	}

	const FString Slot = TEXT("CataclysmAutomationTest_SaveCost_Copy");
	FCataclysmSaveStorage::DeleteSlot(Slot, UserIndex);
	FCataclysmSaveStorage::HoldTheWritesForATest();
	bool bReleased = false;
	ON_SCOPE_EXIT
	{
		if (!bReleased)
		{
			FCataclysmSaveStorage::ReleaseTheWritesForATest();
		}
	};

	FString Error;
	const bool bStarted = FCataclysmSaveStorage::WriteToSlotAsync(Record, Slot, UserIndex, nullptr, Error);

	for (TFieldIterator<FProperty> It(Record->GetClass()); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_SaveGame))
		{
			It->ClearValue_InContainer(Record);
		}
	}
	FString Emptied;
	const bool bEmptied = FCataclysmSaveStorage::ToJson(Record, Emptied, Reason) && Emptied != Expected;

	FCataclysmSaveStorage::ReleaseTheWritesForATest();
	bReleased = true;
	const double GiveUpAt = FPlatformTime::Seconds() + 10.0;
	while (FCataclysmSaveStorage::HasAWriteInFlight(Slot) && FPlatformTime::Seconds() < GiveUpAt)
	{
		FPlatformProcess::Sleep(0.01f);
	}

	FString OnDisk;
	FString SlotRead;
	FString Message;
	const ECataclysmSaveLoadResult Read =
		FCataclysmSaveStorage::ReadRecordText(Slot, UserIndex, OnDisk, SlotRead, Message);

	TestTrue(FString::Printf(TEXT("set-up: the save was started (%s)"), *Error), bStarted);
	TestTrue(TEXT("set-up: and the record was emptied before the write could begin"), bEmptied);
	TestTrue(FString::Printf(TEXT("set-up: the slot reads back (%s)"), *Message),
			 Read == ECataclysmSaveLoadResult::Loaded);
	TestTrue(FString::Printf(TEXT("**the file holds the record as it was: %d characters, %d expected, %d once emptied**"),
							 OnDisk.Len(), Expected.Len(), Emptied.Len()),
			 OnDisk == Expected);
	return true;
}

/**
 * No field any record saves points at an object, whatever structure or list it is inside. The save's own task reads a
 * copy that no garbage collection knows about, so such a pointer could be to an object already gone.
 *
 * THE CONTROL is a field that does: the target a creature's brain holds.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSaveCostNoPointers,
	"Cataclysm.SaveCost.NoRecordPersistsAPointerToAnObject",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSaveCostNoPointers::RunTest(const FString&)
{
	const auto PointsAtAnObject = [](const FProperty* Property)
	{
		TArray<const FStructProperty*> Met;
		return Property->ContainsObjectReference(Met, EPropertyObjectReferenceType::Strong | EPropertyObjectReferenceType::Weak);
	};

	const FProperty* Target = FindFProperty<FProperty>(ACataclysmEnemyController::StaticClass(),
		GET_MEMBER_NAME_CHECKED(ACataclysmEnemyController, CurrentTarget));
	if (!TestNotNull(TEXT("set-up: a brain's target is a property"), Target))
	{
		return false;
	}
	TestTrue(TEXT("control: a brain's target points at an object"), PointsAtAnObject(Target));

	const TArray<TSubclassOf<UCataclysmSaveRecord>> Records = CataclysmSaveRecordClasses();
	TestEqual(TEXT("the design's three records are looked at"), Records.Num(), 3);
	for (const TSubclassOf<UCataclysmSaveRecord>& Record : Records)
	{
		int32 Saved = 0;
		for (TFieldIterator<FProperty> It(Record.Get()); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_SaveGame))
			{
				++Saved;
				TestFalse(FString::Printf(TEXT("%s's %s points at an object"), *Record->GetName(), *It->GetName()),
						  PointsAtAnObject(*It));
			}
		}
		TestTrue(FString::Printf(TEXT("%s has fields that are saved"), *Record->GetName()), Saved > 1);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
