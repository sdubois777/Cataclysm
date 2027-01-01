// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A follower beside a walking player walks with it. Issue #3023; the owner, 2026-12-02, of skeletal mages and risen
 * minions: "kinda stutter stepping". A follower walks at 1.25 times its player's speed, so it caught the player up,
 * stopped 3 m from it, and set off again when the player had gone on. Ruled by the coordinating session on 2026-12-21:
 * within 3 m of the place it is walking to, while that place moves, it walks at the player's own speed.
 *
 * NOTHING TICKS HERE. The player's walk is its movement component's velocity, set by hand, and what is read is what the
 * brain decided and the speed the body was told to walk at. That a follower really walks on is measured on a whole
 * ticking floor by `Cataclysm.SteadyWalk.AMinionFollowingAWalkingPlayerIsMeasuredFrameByFrame`.
 */
namespace CataclysmFollowerPaceTest
{
	constexpr float M = 100.0f;

	/** A player at the origin that nobody possesses, so nothing is led ahead of it and the goal is the player itself. It
	 *  walks at its designed 400 cm/s, and what it commands at 500. */
	ACataclysmPlayerCharacter* SpawnPlayer(UWorld* World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmPlayerCharacter>(ACataclysmPlayerCharacter::StaticClass(),
															FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

	/** The player walking along `X` and `Y` at `Speed`; nought is standing. */
	void Walk(const ACataclysmPlayerCharacter* Player, double X, double Y, double Speed)
	{
		Player->GetCharacterMovement()->Velocity = FVector(X, Y, 0.0).GetSafeNormal() * Speed;
	}

	ACataclysmEnemyController* BrainOf(const APawn* Body)
	{
		return Body ? Cast<ACataclysmEnemyController>(Body->GetController()) : nullptr;
	}

	float SpeedOf(const ACharacter* Body) { return Body->GetCharacterMovement()->MaxWalkSpeed; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowerPaceBesideTest,
	"Cataclysm.FollowerPace.WithinThreeMetresOfAWalkingPlayerItWalksAtThePlayersOwnSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** One Imp, put at five places around a player that walks at 400 cm/s or stands. Prints "FOLLOWER PACE". */
bool FCataclysmFollowerPaceBesideTest::RunTest(const FString&)
{
	using namespace CataclysmFollowerPaceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	ACataclysmMinion* Imp = Player ? ACataclysmMinion::Spawn(Player, FVector(-2.5f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
															 /*bBurns=*/false, TEXT("Imp"))
								   : nullptr;
	ACataclysmEnemyController* Brain = BrainOf(Imp);
	if (Imp)
	{
		// UP ALREADY: how it climbs out of the ground is no matter of this test.
		Imp->StandsReady();
	}
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: its imp with a brain"), Brain)
		|| !TestEqual(TEXT("set-up: the player walks at 400"), SpeedOf(Player), 400.0f, 0.01f))
	{
		return false;
	}

	struct FPlace
	{
		const TCHAR* What;
		float XMetres;
		double WalksX;
		double WalksY;
		double WalksAt;
		bool bKeepsPace;
		float Speed;
	};
	const FPlace Places[] = {
		{TEXT("2.5 m behind a walking player"), -2.5f, 1.0, 0.0, 400.0, true, 400.0f},
		{TEXT("2.5 m from a player that has turned square to it"), -2.5f, 0.0, 1.0, 400.0, true, 400.0f},
		{TEXT("3.5 m behind a walking player, so it catches up"), -3.5f, 1.0, 0.0, 400.0, false, 500.0f},
		{TEXT("2.5 m ahead of a walking player, so it waits for it"), 2.5f, 1.0, 0.0, 400.0, false, 500.0f},
		{TEXT("2.5 m from a standing player, so it stands"), -2.5f, 1.0, 0.0, 0.0, false, 500.0f},
	};
	FString Read;
	for (const FPlace& Place : Places)
	{
		Walk(Player, Place.WalksX, Place.WalksY, Place.WalksAt);
		Imp->SetActorLocation(FVector(Place.XMetres * M, 0.0f, 0.0f), /*bSweep=*/false, nullptr,
							  ETeleportType::TeleportPhysics);
		const ECataclysmBrainAction Action = Brain->Think();
		Imp->RefreshWalkSpeed();
		Read += FString::Printf(TEXT("; %s: %.0f cm/s"), Place.What, SpeedOf(Imp));

		TestEqual(FString::Printf(TEXT("set-up, %s: it follows"), Place.What), static_cast<int32>(Action),
				  static_cast<int32>(ECataclysmBrainAction::Following));
		TestFalse(FString::Printf(TEXT("set-up, %s: the goal is the player itself"), Place.What), Brain->bLastFollowLed);
		TestEqual(FString::Printf(TEXT("**%s: whether it keeps pace**"), Place.What), Brain->IsKeepingPace(),
				  Place.bKeepsPace);
		TestEqual(FString::Printf(TEXT("**%s: the speed it walks at**"), Place.What), SpeedOf(Imp), Place.Speed, 0.01f);
	}
	AddInfo(FString::Printf(TEXT("FOLLOWER PACE: an Imp of a player that walks at 400 cm/s%s"), *Read));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowerPaceEveryKindTest,
	"Cataclysm.FollowerPace.ASummonAThrallAndABruteAllKeepThePaceAndNoHasteCarriesThemPastIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three places a follower's walking speed is written: a summoned minion's, an enemy's and a Brute's own. Each stands
 * 2.5 m from the walking player and is told to walk at the player's 400. A haste that would take it to 900 does not, and
 * a slow that takes it to 200 does. CONTROL: once the player stands, the same three are told 500, and 900 is left alone.
 */
bool FCataclysmFollowerPaceEveryKindTest::RunTest(const FString&)
{
	using namespace CataclysmFollowerPaceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// EACH 2.5 M FROM THE PLAYER AND MORE THAN 2 M FROM THE OTHERS, behind a walk along +X.
	const FVector Behind(-2.5f * M, 0.0f, 0.0f);
	const FVector Left(-1.5f * M, 2.0f * M, 0.0f);
	const FVector Right(-1.5f * M, -2.0f * M, 0.0f);
	ACataclysmMinion* Summon =
		Player ? ACataclysmMinion::Spawn(Player, Behind, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp")) : nullptr;
	if (Summon)
	{
		// UP ALREADY: how it climbs out of the ground is no matter of this test.
		Summon->StandsReady();
	}
	ACataclysmImpCharacter* Thrall = World->SpawnActor<ACataclysmImpCharacter>(ACataclysmImpCharacter::StaticClass(), Left,
																			  FRotator::ZeroRotator, Params);
	ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
		ACataclysmBruteCharacter::StaticClass(), Right, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a summoned imp"), Summon)
		|| !TestNotNull(TEXT("set-up: an imp to take"), Thrall) || !TestNotNull(TEXT("set-up: a Brute to take"), Brute))
	{
		return false;
	}
	for (ACataclysmEnemyCharacter* Taken : {static_cast<ACataclysmEnemyCharacter*>(Thrall),
											static_cast<ACataclysmEnemyCharacter*>(Brute)})
	{
		Taken->SetHealth(100.0f);
		if (!TestTrue(TEXT("set-up: the player takes it"), UCataclysmCommand::Subjugate(Player, Taken)))
		{
			return false;
		}
	}

	struct FFollower
	{
		const TCHAR* Name;
		ACharacter* Body;
		FVector Stands;
	};
	const FFollower Followers[] = {
		{TEXT("the summoned Imp"), Summon, Behind}, {TEXT("the Imp thrall"), Thrall, Left}, {TEXT("the Brute"), Brute, Right}};
	for (const bool bWalks : {true, false})
	{
		Walk(Player, 1.0, 0.0, bWalks ? 400.0 : 0.0);
		const TCHAR* When = bWalks ? TEXT("**beside a walking player**") : TEXT("CONTROL, beside a standing one");
		for (const FFollower& Follower : Followers)
		{
			ACataclysmEnemyController* Brain = BrainOf(Follower.Body);
			if (!TestNotNull(FString::Printf(TEXT("set-up: the brain of %s"), Follower.Name), Brain))
			{
				continue;
			}
			Follower.Body->SetActorLocation(Follower.Stands, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
			TestEqual(FString::Printf(TEXT("set-up, %s, %s: it follows"), Follower.Name, When),
					  static_cast<int32>(Brain->Think()), static_cast<int32>(ECataclysmBrainAction::Following));
			if (ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Follower.Body))
			{
				Minion->RefreshWalkSpeed();
			}
			else if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Follower.Body))
			{
				Creature->RefreshWalkSpeed();
			}
			TestEqual(FString::Printf(TEXT("%s, %s walks at"), When, Follower.Name), SpeedOf(Follower.Body),
					  bWalks ? 400.0f : 500.0f, 0.01f);
			TestEqual(FString::Printf(TEXT("%s, %s hasted to 900 is held to"), When, Follower.Name),
					  UCataclysmCommand::HeldToTheCommandersPace(Follower.Body, 900.0f), bWalks ? 400.0f : 900.0f, 0.01f);
			TestEqual(FString::Printf(TEXT("%s, %s slowed to 200 stays at"), When, Follower.Name),
					  UCataclysmCommand::HeldToTheCommandersPace(Follower.Body, 200.0f), 200.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFollowerPaceLeadTest,
	"Cataclysm.FollowerPace.ALedMinionKeepsThePaceOfThePointAheadOfThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A player possessed by the game's own controller leads its minions to a point 6 m ahead of its walk. An Imp 2.5 m short
 * of that point, 3.5 m ahead of the player, keeps pace with it; one 2 m past it waits for it.
 */
bool FCataclysmFollowerPaceLeadTest::RunTest(const FString&)
{
	using namespace CataclysmFollowerPaceTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	// THE PLAYER STATE OWNED BY ITS CONTROLLER, as the engine makes it in play.
	ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
	FActorSpawnParameters Owned;
	Owned.Owner = Controller;
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(Owned);
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	if (!TestNotNull(TEXT("set-up: a controller"), Controller) || !TestNotNull(TEXT("set-up: a player state"), State)
		|| !TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	Controller->SetPlayerState(State);
	Controller->Possess(Player);
	Controller->ForgetCursorForTest();
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player, FVector(3.5f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
													/*bBurns=*/false, TEXT("Imp"));
	ACataclysmEnemyController* Brain = BrainOf(Imp);
	if (!TestNotNull(TEXT("set-up: its imp with a brain"), Brain))
	{
		return false;
	}
	// UP ALREADY: how it climbs out of the ground is no matter of this test.
	Imp->StandsReady();
	const float PlayersWalk = SpeedOf(Player);
	Walk(Player, 1.0, 0.0, PlayersWalk);

	const FVector At = Player->GetActorLocation();
	Imp->SetActorLocation(At + FVector(3.5f * M, 0.0f, 0.0f), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	Brain->Think();
	Imp->RefreshWalkSpeed();
	if (!TestTrue(TEXT("set-up: it is led"), Brain->bLastFollowLed)
		|| !TestEqual(TEXT("set-up: 6 m ahead of the player, 0 cm off"),
					  static_cast<float>(FVector::Dist2D(Brain->LastFollowGoal, At + FVector(6.0f * M, 0.0f, 0.0f))), 0.0f,
					  1.0f))
	{
		return false;
	}
	TestTrue(TEXT("**2.5 m short of the point, it keeps pace**"), Brain->IsKeepingPace());
	TestEqual(TEXT("**at the player's own walking speed**"), SpeedOf(Imp), PlayersWalk, 0.01f);

	Imp->SetActorLocation(At + FVector(8.0f * M, 0.0f, 0.0f), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	Brain->Think();
	Imp->RefreshWalkSpeed();
	TestFalse(TEXT("**2 m past the point, it waits for it**"), Brain->IsKeepingPace());
	TestEqual(TEXT("and would walk at 1.25 times the player's speed"), SpeedOf(Imp), PlayersWalk * 1.25f, 0.01f);

	// BESIDE ITS OWN PLACE, AND FARTHER THAN 3 M FROM THE POINT. Every minion walks to a place of its own round the point
	// since 2027-01-01. Judged by the point alone, one whose place lies to the side went on at 1.25 times the speed,
	// stopped at its place and set off again.
	const FVector Lead = At + FVector(6.0f * M, 0.0f, 0.0f);
	for (int32 Try = 0; Try < 12; ++Try)
	{
		ACataclysmMinion* Other = ACataclysmMinion::Spawn(Player, At + FVector(3.5f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f,
														  /*bBurns=*/false, TEXT("Imp"));
		ACataclysmEnemyController* Its = BrainOf(Other);
		if (!TestNotNull(TEXT("set-up: another imp with a brain"), Its))
		{
			return false;
		}
		const FVector Place = ACataclysmEnemyController::PlaceRoundTheLead(*Other, *Player, Lead);
		if (FMath::Abs(Place.Y - Lead.Y) < 1.0f * M)
		{
			continue;
		}
		Other->StandsReady();
		Other->SetActorLocation(Place + FVector(0.0f, Place.Y > Lead.Y ? 2.5f * M : -2.5f * M, 0.0f), /*bSweep=*/false, nullptr,
								ETeleportType::TeleportPhysics);
		Its->Think();
		Other->RefreshWalkSpeed();
		TestTrue(TEXT("set-up: it is led, and farther from the point than the follow distance"),
				 Its->bLastFollowLed
					 && FVector::Dist2D(Other->GetActorLocation(), Lead) > ACataclysmEnemyController::FollowDistanceCm + 1.0f);
		TestTrue(TEXT("**2.5 m from its own place, it keeps pace too**"), Its->IsKeepingPace());
		TestEqual(TEXT("**at the player's own walking speed, so it does not stop and start**"), SpeedOf(Other), PlayersWalk, 0.01f);
		return true;
	}
	AddError(TEXT("set-up: none of twelve imps has a place a metre or more to the side"));
	return false;
}

#endif // WITH_AUTOMATION_TESTS
