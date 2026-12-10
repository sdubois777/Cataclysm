// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Issue #3217: a lobbed shot's warning circle stays on the floor until the shot lands.
 *
 * WHAT WAS WRONG. The owner's report of 2026-12-09: "Some enemy telegraphs go off before the enemy sends the attack, so
 * you think you're clear because the telegraph goes away only to catch a lobbed projectile when you move back". The
 * brain took every wind-up's circle away at the moment the creature let go of its attack. For a strike that is the
 * moment it lands; a lobbed shot then flies for sqrt(8 x 0.25 x distance / 980) seconds, 0.78 s over three metres.
 *
 * WHAT THESE GUARD, ruled by the coordinating session on 2026-12-09: a lob's circle passes to the shot and stays until
 * the shot lands or is removed; its lifespan backstop is the wind-up, the flight and one thinking interval; a strike's
 * circle is unchanged. The three lobbed creature abilities are each checked: the Brute's Rip and Toss, the Gatekeeper's
 * Soulfall and the Corrupted Sentinel's Brimstone Mortar.
 *
 * HOW. Each scene is a world of its own. The creature spawns at the origin facing +X at the Common rung; the target is
 * a plain `ACataclysmEnemyCharacter` of the players' side, 100,000 health and no damage, on +X. No world is ticked: the
 * clock is moved by hand and the shot is flown by calling its own `Step`. A lob's target stands 2 cm beyond the
 * ability's marked radius plus the caster's body, the distance `Cataclysm.LobMinimum.` shows each creature throws at.
 * The Brute's Stomp reaches that far and comes first in its list, so it is spent first, as `Cataclysm.LobMinimum.`
 * spends it.
 */
namespace CataclysmLobWarningTest
{
	/** How long one hand-made step of the shot's flight is. Far under the shortest flight, 0.78 s. */
	constexpr float LobWarningStepSeconds = 0.05f;

	/** More steps than any flight these throw can need: 400 x 0.05 s is 20 s. */
	constexpr int32 LobWarningMostSteps = 400;

	/** True while the marker is in the world and not on its way out. */
	static bool LobWarningStands(const ACataclysmTelegraphMarker* Marker)
	{
		return IsValid(Marker) && !Marker->IsActorBeingDestroyed();
	}

	/** The one shot `Caster` owns, or null when it has none or more than one. */
	static ACataclysmProjectile* LobWarningShotOf(UWorld* World, const AActor* Caster, int32& OutCount)
	{
		ACataclysmProjectile* Found = nullptr;
		OutCount = 0;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Caster)
			{
				Found = *It;
				++OutCount;
			}
		}
		return OutCount == 1 ? Found : nullptr;
	}

	/** One creature, its brain and a target, in `World`. */
	struct FLobWarningScene
	{
		ACataclysmEnemyCharacter* Caster = nullptr;
		ACataclysmEnemyCharacter* Target = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
	};

	template <typename TCreature>
	static FLobWarningScene SpawnLobWarningScene(FAutomationTestBase& Test, UWorld* World, const TCHAR* Name)
	{
		FLobWarningScene Scene;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scene.Caster =
			World->SpawnActor<TCreature>(TCreature::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		Scene.Target = World->SpawnActor<ACataclysmEnemyCharacter>(ACataclysmEnemyCharacter::StaticClass(),
			FVector(0.0f, 5000.0f, 0.0f), FRotator::ZeroRotator, Params);
		Scene.Brain = Scene.Caster ? Cast<ACataclysmEnemyController>(Scene.Caster->GetController()) : nullptr;
		if (!Test.TestNotNull(*FString::Printf(TEXT("set-up: a %s"), Name), Scene.Caster)
			|| !Test.TestNotNull(TEXT("set-up: something for it to attack"), Scene.Target)
			|| !Test.TestNotNull(TEXT("set-up: with a brain"), Scene.Brain))
		{
			return FLobWarningScene();
		}
		Scene.Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
		Scene.Target->SetHealth(100000.0f);
		Scene.Target->SetAttackDamage(0.0f);
		return Scene;
	}

	/** Put the target at `DistanceCm` along +X from the caster, at its own height. */
	static void PlaceLobWarningTarget(const FLobWarningScene& Scene, float DistanceCm)
	{
		const FVector Origin = Scene.Caster->GetActorLocation();
		Scene.Target->SetActorLocation(
			FVector(Origin.X + DistanceCm, Origin.Y, Scene.Target->GetActorLocation().Z));
	}

	/**
	 * The whole of one lob: the creature begins it and draws its circle; at the end of the wind-up it lets go, and the
	 * circle is still on the floor, held by the shot, with a backstop of the flight plus a thinking interval; one step
	 * into the flight it is still there; and once the shot has landed it is gone. `SpendFirst` is an ability spent
	 * beforehand, or INDEX_NONE.
	 */
	template <typename TCreature>
	static void CheckTheCircleStaysUntilTheShotLands(FAutomationTestBase& Test, const TCHAR* Name, const TCHAR* Lob,
		int32 LobIndex, int32 SpendFirst)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("set-up: a world"), World))
		{
			return;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };

		const FLobWarningScene Scene = SpawnLobWarningScene<TCreature>(Test, World, Name);
		if (!Scene.Brain)
		{
			return;
		}
		ACataclysmEnemyController* Brain = Scene.Brain;
		const TArray<FCataclysmEnemyAbility> Abilities = Scene.Caster->EnemyAbilities();
		const UCapsuleComponent* Capsule = Scene.Caster->GetCapsuleComponent();
		if (!Test.TestTrue(TEXT("set-up: the lob is one of its abilities"), Abilities.IsValidIndex(LobIndex))
			|| !Test.TestTrue(TEXT("set-up: and it arcs onto where it is aimed"), Abilities[LobIndex].bArcsOntoItsTarget)
			|| !Test.TestNotNull(TEXT("set-up: the caster has a body"), Capsule))
		{
			return;
		}
		const float DistanceCm =
			Abilities[LobIndex].MarkerRadiusCm + Capsule->GetScaledCapsuleRadius() + 2.0f;
		PlaceLobWarningTarget(Scene, DistanceCm);

		if (SpendFirst != INDEX_NONE)
		{
			Brain->Think();
			if (!Test.TestEqual(TEXT("set-up: the first pass begins the ability ahead of the lob"),
					Brain->WindingUpAbility, SpendFirst))
			{
				return;
			}
			World->TimeSeconds += Abilities[SpendFirst].WindUpSeconds + 0.1;
			Brain->Think();
			World->TimeSeconds += Scene.Caster->SecondsBetweenAttacks() + 0.05;
			PlaceLobWarningTarget(Scene, DistanceCm);
		}

		Brain->Think();
		if (!Test.TestEqual(*FString::Printf(TEXT("set-up: the %s begins %s"), Name, Lob), Brain->WindingUpAbility,
				LobIndex))
		{
			return;
		}
		ACataclysmTelegraphMarker* Marker = Brain->WindUpMarker.Get();
		if (!Test.TestNotNull(TEXT("set-up: and marks a circle where it comes down"), Marker))
		{
			return;
		}

		// LET GO.
		World->TimeSeconds += Abilities[LobIndex].WindUpSeconds;
		if (!Test.TestTrue(TEXT("set-up: at the end of the wind-up it lets go"), Brain->LandWindUpIfDue()))
		{
			return;
		}
		int32 Shots = 0;
		ACataclysmProjectile* Shot = LobWarningShotOf(World, Scene.Caster, Shots);
		if (!Test.TestEqual(TEXT("set-up: and one shot is in the air"), Shots, 1)
			|| !Test.TestTrue(TEXT("set-up: a lobbed one"), Shot->FlightSeconds > 0.0f))
		{
			return;
		}
		Test.TestNull(TEXT("its brain no longer holds the circle"), Brain->WindUpMarker.Get());
		Test.TestTrue(*FString::Printf(TEXT("**the %s's circle for %s is still on the floor when the shot is let go**"),
				Name, Lob),
			LobWarningStands(Marker));
		Test.TestTrue(TEXT("**held by the shot**"), Shot->LandingWarning() == Marker);
		if (LobWarningStands(Marker))
		{
			Test.TestEqual(TEXT("and its backstop is the flight plus a thinking interval"), Marker->GetLifeSpan(),
				Shot->FlightSeconds + ACataclysmEnemyController::ThinkIntervalSeconds, 0.0001f);
		}

		// ONE STEP INTO THE FLIGHT.
		Test.TestTrue(TEXT("set-up: one step in, the shot is still flying"), Shot->Step(LobWarningStepSeconds));
		Test.TestTrue(TEXT("**and the circle is still on the floor**"), LobWarningStands(Marker));

		// AND DOWN.
		int32 Steps = 1;
		while (Shot->Step(LobWarningStepSeconds) && Steps < LobWarningMostSteps)
		{
			++Steps;
		}
		if (!Test.TestTrue(TEXT("set-up: the shot has come down"), Shot->bFinished))
		{
			return;
		}
		Test.TestTrue(*FString::Printf(TEXT("set-up: after %.2f s of flight, near its stated %.2f s or short of it "
											 "if it struck the target on the way"),
				Steps * LobWarningStepSeconds, Shot->FlightSeconds),
			Steps * LobWarningStepSeconds <= Shot->FlightSeconds + LobWarningStepSeconds);
		Test.TestFalse(*FString::Printf(TEXT("**once %s has landed its circle is gone**"), Lob),
			LobWarningStands(Marker));
		Test.TestNull(TEXT("and the shot holds none"), Shot->LandingWarning());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLobWarningBruteTest,
	"Cataclysm.LobWarning.TheBrutesRockCircleStaysUntilTheRockLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmLobWarningBruteTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLobWarningTest;
	CheckTheCircleStaysUntilTheShotLands<ACataclysmBruteCharacter>(*this, TEXT("Brute"), TEXT("Rip and Toss"),
		ACataclysmBruteCharacter::RockThrowAbility, ACataclysmBruteCharacter::StompAbility);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLobWarningGatekeeperTest,
	"Cataclysm.LobWarning.TheGatekeepersSoulfallCircleStaysUntilItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmLobWarningGatekeeperTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLobWarningTest;
	CheckTheCircleStaysUntilTheShotLands<ACataclysmGatekeeperCharacter>(*this, TEXT("Gatekeeper"), TEXT("Soulfall"),
		ACataclysmGatekeeperCharacter::SoulfallAbility, INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLobWarningSentinelTest,
	"Cataclysm.LobWarning.TheCorruptedSentinelsMortarCircleStaysUntilItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmLobWarningSentinelTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLobWarningTest;
	CheckTheCircleStaysUntilTheShotLands<ACataclysmCorruptedSentinelCharacter>(*this, TEXT("Corrupted Sentinel"),
		TEXT("Brimstone Mortar"), ACataclysmCorruptedSentinelCharacter::BrimstoneMortarAbility, INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLobWarningRemovedShotTest,
	"Cataclysm.LobWarning.AShotRemovedBeforeItLandsTakesItsCircleWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmLobWarningRemovedShotTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLobWarningTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// A BRUTE 7 M FROM ITS TARGET, beyond the Stomp's 3.5 m, so it begins the throw at once.
	const FLobWarningScene Scene = SpawnLobWarningScene<ACataclysmBruteCharacter>(*this, World, TEXT("Brute"));
	if (!Scene.Brain)
	{
		return false;
	}
	PlaceLobWarningTarget(Scene, 700.0f);
	Scene.Brain->Think();
	if (!TestEqual(TEXT("it begins the throw"), Scene.Brain->WindingUpAbility,
			static_cast<int32>(ACataclysmBruteCharacter::RockThrowAbility)))
	{
		return false;
	}
	ACataclysmTelegraphMarker* Marker = Scene.Brain->WindUpMarker.Get();
	World->TimeSeconds += ACataclysmBruteCharacter::RockThrowWindUpSeconds;
	if (!TestNotNull(TEXT("and marks a circle"), Marker)
		|| !TestTrue(TEXT("and lets go"), Scene.Brain->LandWindUpIfDue()))
	{
		return false;
	}
	int32 Shots = 0;
	ACataclysmProjectile* Shot = LobWarningShotOf(World, Scene.Caster, Shots);
	if (!TestNotNull(TEXT("one rock is in the air"), Shot)
		|| !TestTrue(TEXT("CONTROL: and its circle is on the floor"), LobWarningStands(Marker)))
	{
		return false;
	}

	// REMOVED BEFORE IT LANDS -- a floor change does this.
	Shot->Destroy();
	TestFalse(TEXT("**a rock removed in the air takes its circle with it**"), LobWarningStands(Marker));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLobWarningStompControlTest,
	"Cataclysm.LobWarning.AStompsCircleStillGoesWhenTheStompLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmLobWarningStompControlTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmLobWarningTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// A BRUTE 1 M FROM ITS TARGET, so it stomps. A strike lands where it is when the wind-up ends.
	const FLobWarningScene Scene = SpawnLobWarningScene<ACataclysmBruteCharacter>(*this, World, TEXT("Brute"));
	if (!Scene.Brain)
	{
		return false;
	}
	PlaceLobWarningTarget(Scene, 100.0f);
	Scene.Brain->Think();
	if (!TestEqual(TEXT("it begins a stomp"), Scene.Brain->WindingUpAbility,
			static_cast<int32>(ACataclysmBruteCharacter::StompAbility)))
	{
		return false;
	}
	ACataclysmTelegraphMarker* Marker = Scene.Brain->WindUpMarker.Get();
	if (!TestNotNull(TEXT("and marks a circle"), Marker))
	{
		return false;
	}
	World->TimeSeconds += ACataclysmBruteCharacter::StompWindUpSeconds;
	if (!TestTrue(TEXT("the stomp lands"), Scene.Brain->LandWindUpIfDue()))
	{
		return false;
	}
	TestFalse(TEXT("**CONTROL: a stomp's circle goes when the stomp lands, as it always did**"),
		LobWarningStands(Marker));
	int32 Shots = 0;
	LobWarningShotOf(World, Scene.Caster, Shots);
	TestEqual(TEXT("and nothing was thrown to hold it"), Shots, 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
