// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsychicConduitCharacter.h"
#include "Character/CataclysmPsykerBodyCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmSoulAnchorCharacter.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/CataclysmDroppedItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for what the Psyker's fight gained after the owner's third fight against it, 2026-12-05: the line that says the
 * player's speed and shield at the fight's start, and the markers resized so a player who sees one at once can walk
 * out of it (radius = 4 m/s x (warning - 0.3 s), 5.92 m/s since the sixth fight), and Psychic Nova, which strikes the whole room from its middle and
 * spares only what a wall or a stone pillar stands in front of, traced as a projectile's line is. The design is
 * `docs/Proposal_Psyker_Boss_Fight.md`, "The owner's third play, 2026-12-05".
 */
namespace CataclysmPsykerNovaTest
{
	using NovaPsyker_t = ACataclysmPsykerCharacter;

	/** A creature on `Side`, spawned far off and moved, so two capsules never start inside each other. */
	template <typename T = ACataclysmEnemyCharacter>
	static T* NovaSpawnOn(UWorld* World, ECataclysmTeam Side, const FVector& Where, float Health)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* Actor = World->SpawnActor<T>(T::StaticClass(), FVector(30000.0f, 30000.0f, 0.0f), FRotator::ZeroRotator,
										Params);
		if (!Actor)
		{
			return nullptr;
		}
		Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
		Actor->SetHealth(Health);
		Actor->SetActorLocation(Where);
		return Actor;
	}

	/** A player character with its ability system on its player state, as `CataclysmHitLogTests.cpp` builds one. */
	static ACataclysmPlayerCharacter* NovaPlayerAt(UWorld* World, const FVector& Where)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>(
			ACataclysmPlayerCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (State == nullptr || Player == nullptr)
		{
			return nullptr;
		}
		Player->SetPlayerState(State);
		Player->OnRep_PlayerState();
		return Player;
	}

	/** A round boss room, built at the origin as `CataclysmBreakablePillarTests.cpp` builds one, or null. */
	static ACataclysmDungeonFloor* NovaBossRoom(UWorld* World)
	{
		ACataclysmDungeonFloor* Floor =
			World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::CataclysmBossRoom;
		return (Floor && Floor->Build(FCataclysmFloorGenerator::Generate(Request))) ? Floor : nullptr;
	}

	/** A point `DistanceCm` from the room's middle along `Direction`, 1 m up, as the pillar tests stand things. */
	static FVector NovaOutAlong(const FVector& Middle, const FVector& Direction, float DistanceCm)
	{
		const FVector Flat = FVector(Direction.X, Direction.Y, 0.0f).GetSafeNormal();
		return FVector(Middle.X, Middle.Y, Middle.Z + 100.0f) + Flat * DistanceCm;
	}

	/**
	 * The markers `Caster` drew that are still up, less its Psychic Pressure ring: the Psyker's Tick draws that ring
	 * every frame (`SpanPressureRing`), so it is up whatever attack is being counted.
	 */
	static TArray<ACataclysmTelegraphMarker*> NovaMarkersOf(UWorld* World, const NovaPsyker_t* Caster)
	{
		TArray<ACataclysmTelegraphMarker*> Out;
		const ACataclysmTelegraphMarker* Ring = Caster ? Caster->PressureRing.Get() : nullptr;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->IsActorBeingDestroyed() && It->GetOwner() == Caster && *It != Ring)
			{
				Out.Add(*It);
			}
		}
		return Out;
	}

	/** The projectiles in `World` not being destroyed: a strike that came fired one. */
	static int32 NovaProjectilesIn(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			Count += IsValid(*It) && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Count;
	}

	/** `Actor`'s health, or -1 with none. */
	static float NovaHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** Every telegraph marker in `World`, its owner and its shape, for a count that came out wrong. */
	static FString NovaDescribeMarkers(UWorld* World, const NovaPsyker_t* Caster)
	{
		const ACataclysmTelegraphMarker* Ring = Caster ? Caster->PressureRing.Get() : nullptr;
		FString Out;
		int32 Count = 0;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			++Count;
			Out += FString::Printf(
				TEXT(" [%s, owner %s%s, radius %.0f cm, length %.0f cm, %d rays, warning %.2f s, at (%.0f, %.0f, %.0f)%s%s]"),
				*GetNameSafe(*It), *GetNameSafe(It->GetOwner()), It->GetOwner() == Caster ? TEXT(" (the Psyker)") : TEXT(""),
				It->RadiusCm, It->LengthCm, It->ReachByRayCm.Num(), It->WindUpSeconds, It->GetActorLocation().X,
				It->GetActorLocation().Y, It->GetActorLocation().Z, *It == Ring ? TEXT(", its Pressure Ring") : TEXT(""),
				It->IsActorBeingDestroyed() ? TEXT(", being destroyed") : TEXT(""));
		}
		return FString::Printf(TEXT("%d marker(s) in the world:%s"), Count, *Out);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerSaysThePlayersSpeedAndShield,
	"Cataclysm.Psyker.ItSaysThePlayersSpeedAndShieldOnceWhenItFirstTakesThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerSaysThePlayersSpeedAndShield::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;
	using Vital = UCataclysmVitalAttributeSet;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: the owner's third fight logged neither the player's speed nor their
	// energy shield, so it could not tell an attack outrun from one absorbed. THE LINE: the walk speed the player's
	// movement component holds, and the shield and its maximum as set. THE ONCE: said the first time it takes a player
	// as its target, and not for a target that is not a player (THE CONTROL).
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = NovaPlayerAt(World, FVector(1000.0f, 0.0f, 0.0f));
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Player);
	NovaPsyker_t* Boss = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* NotAPlayer =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(-1000.0f, 0.0f, 0.0f), 1000.0f);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: its ability system"), Its)
		|| !TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: a creature on the players' side"),
																		  NotAPlayer))
	{
		return false;
	}
	Its->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 300.0f);
	Its->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 120.0f);
	const float Speed = Player->GetCharacterMovement() ? Player->GetCharacterMovement()->MaxWalkSpeed : -1.0f;

	const FString Line = NovaPsyker_t::FightStartLine(Player);
	AddInfo(FString::Printf(TEXT("PSYKER FIGHT START LINE: [%s]"), *Line));
	TestTrue(TEXT("set-up: the player moves"), Speed > 0.0f);
	TestTrue(TEXT("**it names the player and the speed its movement component holds**"),
			 Line.StartsWith(FString::Printf(TEXT("PSYKER FIGHT START: %s moves at %.0f cm/s; "), *Player->GetName(),
											 Speed)));
	TestTrue(TEXT("**and the energy shield and its maximum**"), Line.Contains(TEXT("; energy shield 120 of 300; ")));
	TestTrue(TEXT("and the health"), Line.Contains(TEXT("; health ")));

	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Boss->GetController());
	if (!TestNotNull(TEXT("set-up: the Psyker has its brain"), Brain))
	{
		return false;
	}
	Brain->CurrentTarget = NotAPlayer;
	Boss->Tick(0.1f);
	TestFalse(TEXT("CONTROL: a target that is not a player is not the fight's start"), Boss->bSaidTheFightStart);
	Brain->CurrentTarget = Player;
	Boss->Tick(0.1f);
	TestTrue(TEXT("**it says the line the first time it takes a player**"), Boss->bSaidTheFightStart);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerHurledRuinDrawsItsBurst,
	"Cataclysm.Psyker.HurledRuinDrawsItsBurstWhereItsTargetStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerHurledRuinDrawsItsBurst::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: Hurled Ruin had no ground marker, and its burst is drawn where its
	// target stands for the lift and the flight together, so a player who sees it at once walks out of it. 4.4 m over
	// 0.7 s + 0.7 s at 4 m/s until the sixth fight; since then 4.7 m over 0.7 s + 0.4 s at 5.92 m/s. THE STRIKE releases the circle, which stays up through the flight; A WIND-UP GIVEN UP
	// takes it away (THE CONTROL), because a marker of an attack that never comes teaches the player to distrust
	// markers.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	NovaPsyker_t* Boss = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyCharacter* Target =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(1000.0f, 300.0f, 0.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: its target"), Target)
		|| !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	TestEqual(TEXT("set-up: nothing drawn yet"), NovaMarkersOf(World, Boss).Num(), 0);

	Brain->WindingUpAbility = NovaPsyker_t::HurledRuinAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	if (!TestEqual(TEXT("**its wind-up draws one circle**"), Drawn.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**4.7 m across its radius**"), Drawn[0]->RadiusCm, 470.0f);
	TestEqual(TEXT("**for the lift and the flight: 1.1 s**"), Drawn[0]->WindUpSeconds, 1.1f, 0.001f);
	TestEqual(TEXT("**where its target stands (X)**"), Drawn[0]->GetActorLocation().X, 1000.0, 1.0);
	TestEqual(TEXT("**where its target stands (Y)**"), Drawn[0]->GetActorLocation().Y, 300.0, 1.0);
	TestTrue(TEXT("the rule: 5.92 m/s x (1.1 s - 0.3 s) = 4.736 m, rounded down to the 10 cm"),
			 NovaPsyker_t::HurledRuinRadiusCm <= 592.0f * (1.1f - 0.3f)
				 && NovaPsyker_t::HurledRuinRadiusCm > 592.0f * (1.1f - 0.3f) - 10.0f);

	// THE STRIKE: its brain stops winding up as it lands one, then the Psyker ticks.
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->UseEnemyAbility(NovaPsyker_t::HurledRuinAbility, Target, Target->GetActorLocation());
	Boss->Tick(0.1f);
	TestEqual(TEXT("**the throw leaves the circle up through the flight**"), NovaMarkersOf(World, Boss).Num(), 1);

	// THE CONTROL: a second wind-up its brain gives up.
	for (ACataclysmTelegraphMarker* Marker : NovaMarkersOf(World, Boss))
	{
		Marker->Dismiss();
	}
	Brain->WindingUpAbility = NovaPsyker_t::HurledRuinAbility;
	// AND WHEN ITS BRAIN LANDS IT, as `ACataclysmEnemyController` sets it at a wind-up's start. Left at nought, the
	// next Tick's `LandWindUpIfDue` landed it at once, so the strike came and the marker was let go to run out its
	// time, which read as a wind-up given up leaving its marker (the run of 2026-12-05).
	Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + NovaPsyker_t::HurledRuinWindUpSeconds;
	const int32 LandedBefore = Brain->AbilitiesUsed;
	const int32 FlyingBefore = NovaProjectilesIn(World);
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	AddInfo(FString::Printf(TEXT("Ruin, its second wind-up begun: brain winding up %d; its markers await %d, holding %d"),
		Brain->WindingUpAbility, Boss->AbilityItsMarkersAwait(), Boss->MarkersItHoldsForTheStrike()));
	Boss->Tick(0.1f);
	AddInfo(FString::Printf(TEXT("Ruin, a tick later: brain winding up %d; its markers await %d, holding %d"),
		Brain->WindingUpAbility, Boss->AbilityItsMarkersAwait(), Boss->MarkersItHoldsForTheStrike()));
	AddInfo(FString::Printf(TEXT("Ruin, winding up again: %s"), *NovaDescribeMarkers(World, Boss)));
	TestEqual(TEXT("CONTROL: while it winds up, its circle stays"), NovaMarkersOf(World, Boss).Num(), 1);
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->Tick(0.1f);
	AddInfo(FString::Printf(TEXT("Ruin, given up: brain winding up %d; its markers await %d, holding %d"),
		Brain->WindingUpAbility, Boss->AbilityItsMarkersAwait(), Boss->MarkersItHoldsForTheStrike()));
	AddInfo(FString::Printf(TEXT("Ruin, given up: %s"), *NovaDescribeMarkers(World, Boss)));
	// GIVEN UP, NOT LANDED: its brain landed no ability and no block was thrown, so the marker counted below is one
	// whose strike never came.
	TestEqual(TEXT("**given up, not landed: its brain landed nothing**"), Brain->AbilitiesUsed, LandedBefore);
	TestEqual(TEXT("**and no block was thrown**"), NovaProjectilesIn(World), FlyingBefore);
	TestEqual(TEXT("**a wind-up given up takes its circle away**"), NovaMarkersOf(World, Boss).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerDiveRunsToTheWall,
	"Cataclysm.Psyker.DiveDrawsItsLineToTheRoomsWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerDiveRunsToTheWall::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION'S RULING, 2026-12-05: Dive's line is 9.4 m wide (5.92 m/s x (1.1 s - 0.3 s) either side,
	// rounded down to the 10 cm; 9.6 m at 4 m/s over 1.5 s until the sixth fight), and runs from its feet to the round
	// room's wall less its body, because a line that stopped 14 m out would
	// leave the far half of the room unmarked ground it crosses. With no round room, as in a test world, it is the
	// old 14 m.
	const FVector Centre(0.0f, 0.0f, 0.0f);
	const float Wall = 2200.0f;
	const float Reach = Wall - NovaPsyker_t::PsykerCapsuleRadius;
	TestEqual(TEXT("**from the centre, to the wall less its body**"),
			  NovaPsyker_t::DiveLaneEndFor(Centre, FVector::ForwardVector, true, Centre, Wall).X, static_cast<double>(Reach), 0.5);
	TestEqual(TEXT("**from behind the centre, the same far wall**"),
			  NovaPsyker_t::DiveLaneEndFor(FVector(-1000.0f, 0.0f, 0.0f), FVector::ForwardVector, true, Centre, Wall).X,
			  static_cast<double>(Reach), 0.5);
	TestEqual(TEXT("**facing the other way, the near wall**"),
			  NovaPsyker_t::DiveLaneEndFor(FVector(-1000.0f, 0.0f, 0.0f), -FVector::ForwardVector, true, Centre, Wall).X,
			  static_cast<double>(-Reach), 0.5);
	const FVector Aside = NovaPsyker_t::DiveLaneEndFor(FVector(0.0f, 1000.0f, 0.0f), FVector::ForwardVector, true, Centre,
													   Wall);
	TestEqual(TEXT("**off the middle, where its line meets the wall**"), Aside.X,
			  static_cast<double>(FMath::Sqrt(Reach * Reach - 1000.0f * 1000.0f)), 0.5);
	TestEqual(TEXT("and on its own line"), Aside.Y, 1000.0, 0.01);
	TestEqual(TEXT("CONTROL: with no room, 14 m on"),
			  NovaPsyker_t::DiveLaneEndFor(Centre, FVector::ForwardVector, false, Centre, Wall).X,
			  static_cast<double>(NovaPsyker_t::DiveLengthCm), 0.01);
	TestEqual(TEXT("CONTROL: standing outside the room, 14 m on"),
			  NovaPsyker_t::DiveLaneEndFor(FVector(3000.0f, 0.0f, 0.0f), FVector::ForwardVector, true, Centre, Wall).X,
			  static_cast<double>(3000.0f + NovaPsyker_t::DiveLengthCm), 0.01);
	TestTrue(TEXT("**a longer line waits longer for its clip's lowest point**"),
			 NovaPsyker_t::DiveDelaySecondsFor(2.0f * Reach) > NovaPsyker_t::DiveDelaySecondsFor(NovaPsyker_t::DiveLengthCm));

	// AND THE LINE IT DRAWS, in a test world with no round room.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	NovaPsyker_t* Boss = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector::ZeroVector, 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	Boss->SetActorRotation(FRotator::ZeroRotator);
	Brain->WindingUpAbility = NovaPsyker_t::DiveAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::DiveAbility, nullptr);
	const TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	if (!TestEqual(TEXT("**its wind-up draws one line**"), Drawn.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("**9.4 m wide**"), Drawn[0]->RadiusCm, 470.0f);
	TestTrue(TEXT("the rule: 5.92 m/s x (1.1 s - 0.3 s) = 4.736 m either side, rounded down to the 10 cm"),
			 NovaPsyker_t::DiveHalfWidthCm <= 592.0f * (1.1f - 0.3f)
				 && NovaPsyker_t::DiveHalfWidthCm > 592.0f * (1.1f - 0.3f) - 10.0f);
	TestEqual(TEXT("**14 m long, with no room**"), Drawn[0]->LengthCm, NovaPsyker_t::DiveLengthCm, 1.0f);
	TestEqual(TEXT("**for its wind-up**"), Drawn[0]->WindUpSeconds, NovaPsyker_t::DiveWindUpSeconds, 0.001f);
	TestTrue(TEXT("**and it runs to the line's end**"), Boss->bDiveLaneDrawn);
	TestEqual(TEXT("**which is 14 m along its facing**"), Boss->DiveLaneEnd.X, 1400.0, 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaIsDue,
	"Cataclysm.Psyker.PsychicNovaIsDueEveryTwentySecondsAndThenNothingElseIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaIsDue::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// "Every 25 s, in all phases", and every 20 s since the sixth fight (the coordinating session's ruling,
	// 2026-12-05): the first 20 s into the fight, counted from when it first has a middle; while it
	// is due nothing else is chosen, as Psychic Collapse's rule; Psychic Collapse goes first when both are due; and
	// with no round room it is never due (THE CONTROL), since only the room's pillars make it escapable.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	NovaPsyker_t* Roomless = NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(0.0f, 0.0f, 30000.0f),
														100000.0f);
	if (!TestNotNull(TEXT("set-up: a Psyker in a world with no room"), Roomless))
	{
		return false;
	}
	Roomless->SoulAnchorsRaised = NovaPsyker_t::SoulAnchorCount;
	Roomless->Tick(0.1f);
	TestTrue(TEXT("set-up: it has the middle of its fight"), Roomless->bHasFightCentre);
	TestFalse(TEXT("CONTROL: with no round room it finds none"), Roomless->bHasNovaRoom);
	Roomless->NextPsychicNovaAtSeconds = 0.0f;
	TestFalse(TEXT("**CONTROL: with no round room a Nova is never due**"), Roomless->IsPsychicNovaDue(1000.0f));
	TestEqual(TEXT("**and never chosen**"), Roomless->EnemyAbilities()[NovaPsyker_t::PsychicNovaAbility].Phase,
			  NovaPsyker_t::PhaseNeverReached);
	Roomless->Destroy();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker in it"), Boss))
	{
		return false;
	}
	Boss->SoulAnchorsRaised = NovaPsyker_t::SoulAnchorCount;
	const float Start = static_cast<float>(World->GetTimeSeconds());
	TestFalse(TEXT("**before its fight has a middle, none is due**"), Boss->IsPsychicNovaDue(Start + 1000.0f));
	Boss->Tick(0.1f);
	TestTrue(TEXT("**it finds its round room**"), Boss->bHasNovaRoom);
	TestEqual(TEXT("**whose middle is the floor's**"), FVector::Dist2D(Boss->NovaRoomCentre, Room->GetActorLocation()),
			  0.0, 0.5);
	TestEqual(TEXT("**the first is due 20 s into the fight**"), Boss->NextPsychicNovaAtSeconds,
			  Start + NovaPsyker_t::PsychicNovaIntervalSeconds, 0.01f);
	TestFalse(TEXT("**not a moment before**"), Boss->IsPsychicNovaDue(Start + 19.9f));
	TestTrue(TEXT("**and due at 20 s**"), Boss->IsPsychicNovaDue(Start + 20.0f));

	TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
	if (!TestEqual(TEXT("eight abilities, the Nova last"), Abilities.Num(), 8))
	{
		return false;
	}
	TestEqual(TEXT("it is the Nova"), Abilities[NovaPsyker_t::PsychicNovaAbility].Name, FName(TEXT("Psychic Nova")));
	TestEqual(TEXT("**not due: never chosen**"), Abilities[NovaPsyker_t::PsychicNovaAbility].Phase,
			  NovaPsyker_t::PhaseNeverReached);
	TestEqual(TEXT("and Mind Lash may be"), Abilities[NovaPsyker_t::MindLashAbility].Phase, 1);

	// DUE NOW.
	Boss->NextPsychicNovaAtSeconds = Start;
	Abilities = Boss->EnemyAbilities();
	const FCataclysmEnemyAbility& Nova = Abilities[NovaPsyker_t::PsychicNovaAbility];
	TestEqual(TEXT("**due: chosen in phase 1, so in every phase**"), Nova.Phase, 1);
	TestEqual(TEXT("**its warning: the jump and the channel**"), Nova.WindUpSeconds,
			  NovaPsyker_t::MirrorSplitJumpSeconds + 2.0f, 0.0001f);
	TestTrue(TEXT("**about 4 s, as ruled**"), Nova.WindUpSeconds > 4.0f && Nova.WindUpSeconds < 4.1f);
	TestTrue(TEXT("**from anywhere in the room**"), Nova.MaxRangeCm >= 2.0f * ACataclysmDungeonFloor::RoundRoomWallRadiusCm);
	TestTrue(TEXT("it draws its own markers"), Nova.bDrawsNoMarker);
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		if (Index != NovaPsyker_t::PsychicNovaAbility)
		{
			TestEqual(*FString::Printf(TEXT("**while it is due, %s is never chosen**"), *Abilities[Index].Name.ToString()),
					  Abilities[Index].Phase, NovaPsyker_t::PhaseNeverReached);
		}
	}

	// AND PSYCHIC COLLAPSE, DUE AS WELL, GOES FIRST.
	Boss->MirrorSplit = NovaPsyker_t::EMirrorSplit::Joined;
	Boss->NextPsychicCollapseAtSeconds = Start;
	Abilities = Boss->EnemyAbilities();
	TestEqual(TEXT("**both due: the Nova waits**"), Abilities[NovaPsyker_t::PsychicNovaAbility].Phase,
			  NovaPsyker_t::PhaseNeverReached);
	TestEqual(TEXT("**for Psychic Collapse**"), Abilities[NovaPsyker_t::PsychicCollapseAbility].Phase, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaStrikesTheOpen,
	"Cataclysm.Psyker.PsychicNovaIsStoppedByWallsAndPillarsAndByNoCreature",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaStrikesTheOpen::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE OWNER, 2026-12-05: "making those big attacks behave like projectiles ... they can hit walls and such but wont
	// just go around them", and "The bosses soul anchors and conduits shouldn't be blocking its own attacks". So in a
	// round boss room, with P the way to a stone pillar and A square to it:
	//   a player straight behind the pillar      -- not struck, and outside the drawn area;
	//   a creature in the open, along P+A         -- struck, and inside it;
	//   a creature behind a Soul Anchor, P-A      -- struck, and inside it;
	//   a player behind its own Bolt Turret, -P-A -- struck, and inside it;
	//   a creature behind a Psychic Conduit, A-P, while it is in the air -- struck, and inside it;
	//   a creature past the room's wall           -- not struck, and outside it;
	//   a creature behind a dropped item, and one behind a deployed trap -- struck, and inside it: nothing that is not
	//   room geometry shelters (the coordinating session, 2026-12-05);
	//   a creature behind a box that blocks the trace's channel and is WorldDynamic -- struck, and inside it. A dropped
	//   item has no collision at all and a trap is a pawn the channel does not meet, so neither reaches the trace's
	//   filter on parts that are not WorldStatic; this box is what does (the coordinating session, 2026-12-05).
	// NO PAWN MEETS THE CHANNEL IN PLAY: a character's capsule and mesh take the engine's Pawn and CharacterMesh
	// profiles, and both ignore Visibility. So its Soul Anchor's capsule is set to block it here, so that a pawn reaches
	// the trace's pawn branch. That capsule's object type is Pawn, so the object-type check after the branch would ignore
	// it as well: the two overlap, and a test failing with the branch broken shows the test notices a pawn treated as
	// cover, not that the branch alone is needed (the coordinating session, 2026-12-05).
	// THEN the pillar is broken, as in the channel: the drawn area is traced again and takes in the floor behind it, and
	// the next strike reaches the player.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetAttackDamage(100.0f);
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Pillar = Pillars[0];
	const FVector P = (Pillar->GetActorLocation() - Middle).GetSafeNormal2D();
	const FVector A(-P.Y, P.X, 0.0f);

	auto GiveHealth = [](AActor* Actor, float Health)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Health);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		}
	};
	auto HealthOf = [](const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	};

	// ITS PLAYER BEHIND THE PILLAR, AND ONE IN THE OPEN.
	ACataclysmPlayerCharacter* BehindThePillar = NovaPlayerAt(World, NovaOutAlong(Middle, P, 1400.0f));
	ACataclysmEnemyCharacter* InTheOpen =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, P + A, 1400.0f), 100000.0f);
	// ITS OWN SOUL ANCHOR, AND ONE BEHIND IT.
	ACataclysmSoulAnchorCharacter* Anchor = NovaSpawnOn<ACataclysmSoulAnchorCharacter>(
		World, ECataclysmTeam::Monsters, NovaOutAlong(Middle, P - A, 600.0f), 1000.0f);
	ACataclysmEnemyCharacter* BehindTheAnchor =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, P - A, 1400.0f), 100000.0f);
	// A PLAYER'S OWN BOLT TURRET, AND THAT PLAYER BEHIND IT.
	ACataclysmPlayerCharacter* BehindTheTurret = NovaPlayerAt(World, NovaOutAlong(Middle, -P - A, 1400.0f));
	ACataclysmMinion* Turret =
		BehindTheTurret ? ACataclysmMinion::Spawn(BehindTheTurret, NovaOutAlong(Middle, -P - A, 1000.0f),
												  /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("BoltTurret"))
						: nullptr;
	if (!TestNotNull(TEXT("set-up: a player behind the pillar"), BehindThePillar)
		|| !TestNotNull(TEXT("set-up: one in the open"), InTheOpen) || !TestNotNull(TEXT("set-up: an anchor"), Anchor)
		|| !TestNotNull(TEXT("set-up: one behind the anchor"), BehindTheAnchor)
		|| !TestNotNull(TEXT("set-up: a player behind its turret"), BehindTheTurret)
		|| !TestNotNull(TEXT("set-up: its turret"), Turret))
	{
		return false;
	}
	TestEqual(TEXT("set-up: DT_MinionTypes supplied the BoltTurret row"), Turret->TypeName, FString(TEXT("BoltTurret")));
	// ALIVE, so the Nova's search finds them: a player built this way has no health until it is given some.
	GiveHealth(BehindThePillar, 100000.0f);
	GiveHealth(BehindTheTurret, 100000.0f);
	Boss->SoulAnchors.Emplace(Anchor);
	// ITS TURRET IS A PAWN, a minion and so a character. It shelters nothing for two reasons, either enough: its capsule
	// and mesh ignore the channel, and it stands from the floor to 90 cm, below the trace's 1 m (the diagnostic run of
	// 2026-12-05 printed its capsule from Z 0 to 90 against a trace at 100).
	TestTrue(TEXT("**its Bolt Turret is a pawn**"), Turret->IsA<APawn>());
	// ITS SOUL ANCHOR'S CAPSULE BLOCKS THE CHANNEL HERE, so the line to the one behind it meets it (THE CONTROL) and it
	// is the pawn branch that lets the line through. An anchor is an enemy character, tall enough to stand in the line.
	if (!TestNotNull(TEXT("set-up: its anchor's capsule"), Anchor->GetCapsuleComponent()))
	{
		return false;
	}
	Anchor->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	{
		FHitResult Raw;
		const FVector From = Boss->PsychicNovaTraceOrigin();
		const FVector Toward(BehindTheAnchor->GetActorLocation().X, BehindTheAnchor->GetActorLocation().Y, From.Z);
		const bool bMet = World->LineTraceSingleByChannel(Raw, From, Toward, ECC_Visibility,
			FCollisionQueryParams(SCENE_QUERY_STAT(CataclysmPsykerNovaTest), false, Boss));
		TestTrue(TEXT("CONTROL: a plain trace on the channel toward the one behind its anchor meets the anchor"),
				 bMet && Raw.GetActor() == Anchor);
	}

	// A DROPPED ITEM AND A DEPLOYED TRAP, each 10 m out on a line of its own with a creature 14 m out behind it: 67.5 and
	// 157.5 degrees from the pillar's way, between every other line here and clear of every pillar, which the set-up
	// checks by tracing each line before anything is put on it.
	const FVector ItemWay = P.RotateAngleAxis(67.5f, FVector::UpVector);
	const FVector TrapWay = P.RotateAngleAxis(157.5f, FVector::UpVector);
	const FVector BoxWay = P.RotateAngleAxis(247.5f, FVector::UpVector);
	const FVector EmptyFrom = Boss->PsychicNovaTraceOrigin();
	for (const FVector& Way : {ItemWay, TrapWay, BoxWay})
	{
		if (!TestTrue(TEXT("set-up: the line is open 16 m out before anything is put on it"),
				NovaPsyker_t::ReachAlongCm(World, EmptyFrom, EmptyFrom + Way, 1600.0f, Boss) >= 1599.0f))
		{
			return false;
		}
	}
	ACataclysmDroppedItem* Dropped = UCataclysmDropSpawner::PutOnTheFloor(
		World, NovaOutAlong(Middle, ItemWay, 1000.0f), FCataclysmItem(), NAME_None, 0, /*Gold=*/50);
	ACataclysmEnemyCharacter* BehindTheItem =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, ItemWay, 1400.0f), 100000.0f);
	ACataclysmMinion* Trap = ACataclysmMinion::Spawn(BehindTheTurret, NovaOutAlong(Middle, TrapWay, 1000.0f),
		/*Lifetime=*/600.0f, /*bBurns=*/false, ACataclysmMinion::SkillTrapTypeName);
	ACataclysmEnemyCharacter* BehindTheTrap =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, TrapWay, 1400.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: a dropped item"), Dropped) || !TestNotNull(TEXT("set-up: one behind it"), BehindTheItem)
		|| !TestNotNull(TEXT("set-up: a deployed trap"), Trap) || !TestNotNull(TEXT("set-up: one behind it"), BehindTheTrap))
	{
		return false;
	}
	TestTrue(TEXT("set-up: DT_MinionTypes supplied the trap row, so it is a trap"), Trap->IsTrap());

	// A BOX THAT BLOCKS EVERY CHANNEL AS WORLDDYNAMIC, 10 m out on a line of its own, 4 m tall about the trace's
	// height, and a creature 14 m out behind it: what a later movable part with collision would be.
	AActor* Box = World->SpawnActor<AActor>(NovaOutAlong(Middle, BoxWay, 1000.0f), FRotator::ZeroRotator);
	UBoxComponent* BoxBody = Box ? NewObject<UBoxComponent>(Box) : nullptr;
	if (BoxBody)
	{
		BoxBody->InitBoxExtent(FVector(60.0f, 60.0f, 200.0f));
		BoxBody->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		BoxBody->SetCollisionObjectType(ECC_WorldDynamic);
		BoxBody->SetCollisionResponseToAllChannels(ECR_Block);
		Box->SetRootComponent(BoxBody);
		BoxBody->RegisterComponent();
		Box->SetActorLocationAndRotation(NovaOutAlong(Middle, BoxWay, 1000.0f), FRotator::ZeroRotator);
	}
	ACataclysmEnemyCharacter* BehindTheBox =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, BoxWay, 1400.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: a box"), BoxBody) || !TestNotNull(TEXT("set-up: one behind it"), BehindTheBox))
	{
		return false;
	}
	// THE CONTROL: the box is in the trace's way. A plain trace on the channel from the trace's origin toward the one
	// behind it meets the box, so it is the filter on object type, and nothing else, that lets the line through.
	{
		FHitResult Raw;
		const FVector Toward(BehindTheBox->GetActorLocation().X, BehindTheBox->GetActorLocation().Y, EmptyFrom.Z);
		const bool bMet = World->LineTraceSingleByChannel(Raw, EmptyFrom, Toward, ECC_Visibility,
			FCollisionQueryParams(SCENE_QUERY_STAT(CataclysmPsykerNovaTest), false, Boss));
		TestTrue(TEXT("CONTROL: a plain trace on the channel toward the one behind the box meets the box"),
				 bMet && Raw.GetActor() == Box);
	}

	// ITS PSYCHIC CONDUIT, raised while it is in the air, AND ONE BEHIND IT.
	if (!TestTrue(TEXT("set-up: it rises"), Boss->Ascend()))
	{
		return false;
	}
	ACataclysmPsychicConduitCharacter* Conduit = NovaSpawnOn<ACataclysmPsychicConduitCharacter>(
		World, ECataclysmTeam::Monsters, NovaOutAlong(Middle, A - P, 600.0f), 1000.0f);
	ACataclysmEnemyCharacter* BehindTheConduit =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, A - P, 1400.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: a conduit"), Conduit) || !TestNotNull(TEXT("set-up: one behind it"), BehindTheConduit))
	{
		return false;
	}
	Boss->PsychicConduits.Emplace(Conduit);

	// AND ONE PAST THE ROOM'S WALL: a way out from the middle, between the pillar and the turret's line, that a wall
	// stops short of the trace's range, so no doorway.
	const float Range = Boss->PsychicNovaTraceRangeCm();
	const FVector Origin = Boss->PsychicNovaTraceOrigin();
	FVector WallWay = FVector::ZeroVector;
	float WallAt = 0.0f;
	for (float Degrees = 20.0f; Degrees < 360.0f && WallAt <= 0.0f; Degrees += 5.0f)
	{
		const FVector Way = P.RotateAngleAxis(Degrees, FVector::UpVector);
		const float Reach = NovaPsyker_t::ReachAlongCm(World, Origin, Origin + Way, Range, Boss);
		const bool bClearOfEverySpawn = FMath::Abs(FMath::Fmod(Degrees, 45.0f)) > 10.0f
			&& FMath::Abs(FMath::Fmod(Degrees, 45.0f) - 45.0f) > 10.0f;
		if (bClearOfEverySpawn && Reach > ACataclysmDungeonFloor::RoundRoomWallRadiusCm - 300.0f && Reach < Range - 1.0f)
		{
			WallWay = Way;
			WallAt = Reach;
		}
	}
	if (!TestTrue(TEXT("set-up: a way out that a wall stops"), WallAt > 0.0f))
	{
		return false;
	}
	ACataclysmEnemyCharacter* PastTheWall =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, WallWay, WallAt + 150.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: one past the wall"), PastTheWall))
	{
		return false;
	}

	// WHAT A PLAIN TRACE ON THE CHANNEL MEETS ON EACH OF THESE LINES, said in the log: nothing, on the turret's, the
	// item's and the trap's lines (the runs of 2026-12-05).
	for (const TPair<const TCHAR*, const AActor*>& Behind :
		 TArray<TPair<const TCHAR*, const AActor*>>{{TEXT("its turret"), BehindTheTurret},
													{TEXT("a dropped item"), BehindTheItem},
													{TEXT("a deployed trap"), BehindTheTrap}})
	{
		FHitResult Raw;
		FCollisionQueryParams Plain(SCENE_QUERY_STAT(CataclysmPsykerNovaTest), false, Boss);
		const FVector Toward(Behind.Value->GetActorLocation().X, Behind.Value->GetActorLocation().Y, Origin.Z);
		const bool bMet = World->LineTraceSingleByChannel(Raw, Origin, Toward, ECC_Visibility, Plain);
		AddInfo(FString::Printf(TEXT("A plain Visibility trace toward the one behind %s first meets %s."), Behind.Key,
								bMet ? *GetNameSafe(Raw.GetActor()) : TEXT("nothing")));
	}

	// WHAT SHELTERS WHAT.
	TestTrue(TEXT("**the pillar shelters the player behind it**"),
			 Boss->PsychicNovaShelterFor(BehindThePillar->GetActorLocation()) == Pillar);
	TestNull(TEXT("**nothing shelters the one in the open**"), Boss->PsychicNovaShelterFor(InTheOpen->GetActorLocation()));
	TestNull(TEXT("**its own Soul Anchor shelters nothing**"),
			 Boss->PsychicNovaShelterFor(BehindTheAnchor->GetActorLocation()));
	TestNull(TEXT("**a Bolt Turret does not shelter its player**"),
			 Boss->PsychicNovaShelterFor(BehindTheTurret->GetActorLocation()));
	TestNull(TEXT("**its own Psychic Conduit shelters nothing, in the air**"),
			 Boss->PsychicNovaShelterFor(BehindTheConduit->GetActorLocation()));
	TestNull(TEXT("**a dropped item shelters nothing**"), Boss->PsychicNovaShelterFor(BehindTheItem->GetActorLocation()));
	TestNull(TEXT("**nor does a deployed trap**"), Boss->PsychicNovaShelterFor(BehindTheTrap->GetActorLocation()));
	TestNull(TEXT("**nor a WorldDynamic box that blocks the channel**"),
			 Boss->PsychicNovaShelterFor(BehindTheBox->GetActorLocation()));
	const AActor* Wall = Boss->PsychicNovaShelterFor(PastTheWall->GetActorLocation());
	TestNotNull(TEXT("**the wall shelters what is past it**"), Wall);
	TestFalse(TEXT("**and it is no creature**"), Wall && Wall->IsA<APawn>());
	TestTrue(TEXT("CONTROL: nor the pillar"), Wall != Pillar);

	// THE DRAWN AREA, FROM THE SAME TRACES, AGREES.
	const float Now = static_cast<float>(World->GetTimeSeconds());
	ACataclysmTelegraphMarker* Danger = ACataclysmTelegraphMarker::ShowReach(
		Boss, FVector(Origin.X, Origin.Y, Middle.Z), Boss->PsychicNovaReachByRay(), NovaPsyker_t::PsychicNovaWindUpSeconds);
	if (!TestNotNull(TEXT("set-up: the danger area is drawn"), Danger))
	{
		return false;
	}
	Boss->NovaDangerArea = Danger;
	Boss->NovaDangerTracedAtSeconds = Now;
	TestFalse(TEXT("**the floor behind the pillar is left unmarked**"),
			  Danger->ReachAreaCovers(BehindThePillar->GetActorLocation()));
	TestTrue(TEXT("**the open is marked**"), Danger->ReachAreaCovers(InTheOpen->GetActorLocation()));
	TestTrue(TEXT("**behind its anchor is marked**"), Danger->ReachAreaCovers(BehindTheAnchor->GetActorLocation()));
	TestTrue(TEXT("**behind a turret is marked**"), Danger->ReachAreaCovers(BehindTheTurret->GetActorLocation()));
	TestTrue(TEXT("**behind its conduit is marked**"), Danger->ReachAreaCovers(BehindTheConduit->GetActorLocation()));
	TestTrue(TEXT("**behind a dropped item is marked**"), Danger->ReachAreaCovers(BehindTheItem->GetActorLocation()));
	TestTrue(TEXT("**behind a deployed trap is marked**"), Danger->ReachAreaCovers(BehindTheTrap->GetActorLocation()));
	TestTrue(TEXT("**behind a WorldDynamic box is marked**"), Danger->ReachAreaCovers(BehindTheBox->GetActorLocation()));
	TestFalse(TEXT("**past the wall is not**"), Danger->ReachAreaCovers(PastTheWall->GetActorLocation()));

	// THE STRIKE.
	Boss->StrikeWithPsychicNova();
	TestEqual(TEXT("**the player behind the pillar is not struck**"), HealthOf(BehindThePillar), 100000.0f);
	TestTrue(TEXT("**the one in the open is**"), HealthOf(InTheOpen) < 100000.0f);
	TestTrue(TEXT("**and the one behind its anchor**"), HealthOf(BehindTheAnchor) < 100000.0f);
	TestTrue(TEXT("**and the player behind its turret**"), HealthOf(BehindTheTurret) < 100000.0f);
	TestTrue(TEXT("**and the one behind its conduit**"), HealthOf(BehindTheConduit) < 100000.0f);
	TestTrue(TEXT("**and the one behind a dropped item**"), HealthOf(BehindTheItem) < 100000.0f);
	TestTrue(TEXT("**and the one behind a deployed trap**"), HealthOf(BehindTheTrap) < 100000.0f);
	TestTrue(TEXT("**and the one behind a WorldDynamic box**"), HealthOf(BehindTheBox) < 100000.0f);
	TestEqual(TEXT("**the one past the wall is not**"), HealthOf(PastTheWall), 100000.0f);
	TestEqual(TEXT("two were sheltered: by the pillar and by the wall"), Boss->LastNovaSheltered, 2);
	TestEqual(TEXT("it does not strike its own anchor"), HealthOf(Anchor), 1000.0f);
	TestEqual(TEXT("nor its own conduit"), HealthOf(Conduit), 1000.0f);

	// THE PILLAR BROKEN, AS IN THE CHANNEL. Before it breaks, a redraw finds nothing moved (THE CONTROL).
	TestFalse(TEXT("CONTROL: nothing has moved, so nothing is redrawn"), Boss->RedrawNovaDangerArea(Now + 0.5f));
	for (int32 Block = 0; Block < ACataclysmBreakablePillar::BlocksToBreak && !Pillar->IsBroken(); ++Block)
	{
		Pillar->TakeABlock();
	}
	if (!TestTrue(TEXT("set-up: the pillar is broken"), Pillar->IsBroken()))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: not traced again within a quarter second"), Boss->RedrawNovaDangerArea(Now + 0.6f));
	TestTrue(TEXT("**traced again, the area is redrawn**"), Boss->RedrawNovaDangerArea(Now + 1.0f));
	TestTrue(TEXT("**and the floor behind where the pillar stood is marked**"),
			 Danger->ReachAreaCovers(BehindThePillar->GetActorLocation()));
	TestFalse(TEXT("CONTROL: past the wall still is not"), Danger->ReachAreaCovers(PastTheWall->GetActorLocation()));
	TestNull(TEXT("**the broken pillar shelters nothing**"), Boss->PsychicNovaShelterFor(BehindThePillar->GetActorLocation()));
	Boss->StrikeWithPsychicNova();
	TestTrue(TEXT("**and the next strike reaches the player**"), HealthOf(BehindThePillar) < 100000.0f);
	TestEqual(TEXT("only the wall shelters now"), Boss->LastNovaSheltered, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaWearsAPillar,
	"Cataclysm.Psyker.EachNovaAPillarSheltersThePlayerFromTakesOneOfItsBlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaWearsAPillar::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE OWNER, 2026-12-05: "Yes to the nova taking a pillars hits". The player and a minion behind one pillar: one
	// block a Nova, not two. A minion alone behind another:
	// none. The third Nova breaks the first pillar, and the fourth strikes the player.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetAttackDamage(100.0f);
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Hiding = Pillars[0];
	ACataclysmBreakablePillar* MinionsOnly = Pillars[1];
	ACataclysmPlayerCharacter* Player =
		NovaPlayerAt(World, NovaOutAlong(Middle, Hiding->GetActorLocation() - Middle, 1400.0f));
	ACataclysmEnemyCharacter* MinionWithIt = NovaSpawnOn(
		World, ECataclysmTeam::Players, NovaOutAlong(Middle, Hiding->GetActorLocation() - Middle, 1800.0f), 100000.0f);
	ACataclysmEnemyCharacter* MinionAlone = NovaSpawnOn(
		World, ECataclysmTeam::Players, NovaOutAlong(Middle, MinionsOnly->GetActorLocation() - Middle, 1400.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the player"), Player) || !TestNotNull(TEXT("set-up: a minion with it"), MinionWithIt)
		|| !TestNotNull(TEXT("set-up: a minion alone"), MinionAlone))
	{
		return false;
	}
	// ALIVE, so the Nova's search finds it: a player built this way has no health until it is given some.
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Player);
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Its))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
	if (!TestTrue(TEXT("set-up: the player hides behind the first pillar"),
				  Boss->PsychicNovaShelterFor(Player->GetActorLocation()) == Hiding)
		|| !TestTrue(TEXT("set-up: and so does a minion"), Boss->PsychicNovaShelterFor(MinionWithIt->GetActorLocation()) == Hiding)
		|| !TestTrue(TEXT("set-up: a minion alone behind the second"),
					 Boss->PsychicNovaShelterFor(MinionAlone->GetActorLocation()) == MinionsOnly))
	{
		return false;
	}

	for (int32 Nova = 1; Nova < ACataclysmBreakablePillar::BlocksToBreak; ++Nova)
	{
		TestEqual(FString::Printf(TEXT("**Nova %d strikes nobody**"), Nova), Boss->StrikeWithPsychicNova(), 0);
		TestEqual(FString::Printf(TEXT("**Nova %d: the pillar hiding the player has taken %d block(s), one a Nova, "
										"not one a creature it shelters**"), Nova, Nova),
				  Hiding->BlocksTaken(), Nova);
		TestEqual(TEXT("one pillar took a block"), Boss->LastNovaPillarsWorn, 1);
		// ITS LINE'S COUNT, the coordinating session's ruling of 2026-12-05: every stone pillar still standing, and the
		// blocks they have left.
		TestEqual(TEXT("**its line counts four pillars standing**"), Boss->LastNovaPillarsStanding, 4);
		TestEqual(TEXT("**with the blocks they have left**"), Boss->LastNovaBlocksLeft,
				  4 * ACataclysmBreakablePillar::BlocksToBreak - Nova);
		TestEqual(TEXT("**CONTROL: a pillar sheltering only a minion takes none**"), MinionsOnly->BlocksTaken(), 0);
	}
	TestFalse(TEXT("set-up: it stands before the last Nova it can take"), Hiding->IsBroken());
	Boss->StrikeWithPsychicNova();
	TestTrue(TEXT("**the third Nova it shelters the player from breaks it**"), Hiding->IsBroken());
	TestEqual(TEXT("**and its line counts three standing**"), Boss->LastNovaPillarsStanding, 3);
	TestEqual(TEXT("**with three full pillars' blocks left**"), Boss->LastNovaBlocksLeft,
			  3 * ACataclysmBreakablePillar::BlocksToBreak);
	TestEqual(TEXT("**and the next strikes the player and the minion with it**"), Boss->StrikeWithPsychicNova(), 2);
	TestEqual(TEXT("CONTROL: the other pillar still stands"), MinionsOnly->BlocksTaken(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerNovaJumpsToTheMiddle,
	"Cataclysm.Psyker.PsychicNovaJumpsToTheMiddleAndMarksOnlyTheGroundItCanReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerNovaJumpsToTheMiddle::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// "Jump to the centre, 2.0 s channel", the ground it can reach marked for the whole of it, and the next in 20 s. THE
	// OWNER, 2026-12-05: "when telegraphing those big attacks they need to not cover places where they can't hit", so
	// the floor behind each pillar is left unmarked, and marked again when the pillar breaks. THE CONTROL: a wind-up its
	// brain gives up takes the marking away. AND A JUMP STOPPED (as it dies or splits) puts it on the floor.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const FVector From(1000.0f, 500.0f, 100.0f);
	NovaPsyker_t* Boss = Room ? NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, From, 100000.0f) : nullptr;
	ACataclysmEnemyCharacter* Target =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(-1000.0f, 0.0f, 100.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker in a round room"), Boss) || !TestNotNull(TEXT("set-up: a target"), Target)
		|| !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	// RESTING ON THE FLOOR, its capsule's bottom on the floor's top: spawned at 100 cm it sat 42.8 cm inside the floor,
	// and the walking switch at the landing pushed it to 187.875 cm (the run of 2026-12-05).
	FHitResult UnderFrom;
	FCollisionQueryParams NotTheBoss(SCENE_QUERY_STAT(PsykerNovaFloorTop), /*bTraceComplex=*/false, Boss);
	const bool bFloorUnderFrom = World->LineTraceSingleByChannel(UnderFrom, FVector(From.X, From.Y, From.Z + 1000.0f),
		FVector(From.X, From.Y, From.Z - 1000.0f), ECC_Visibility, NotTheBoss);
	const double HalfHeight = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (!TestTrue(TEXT("set-up: a floor where it stands"), bFloorUnderFrom))
	{
		return false;
	}
	const FVector StandsAt(From.X, From.Y, UnderFrom.ImpactPoint.Z + HalfHeight);
	Boss->SetActorLocation(StandsAt);
	Boss->SoulAnchorsRaised = NovaPsyker_t::SoulAnchorCount;
	Boss->Tick(0.1f);
	if (!TestTrue(TEXT("set-up: it found its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	const float Now = static_cast<float>(World->GetTimeSeconds());
	// THE HEIGHT IT JUMPS FROM, read as the wind-up begins: the jump lands at it.
	const double WindUpZ = Boss->GetActorLocation().Z;
	// AND THE FLOOR'S TOP UNDER THE ROOM'S MIDDLE, traced, so the landing can be checked against the floor too.
	FHitResult Ground;
	const bool bFoundTheFloor = World->LineTraceSingleByChannel(Ground, FVector(Middle.X, Middle.Y, Middle.Z + 1000.0f),
		FVector(Middle.X, Middle.Y, Middle.Z - 1000.0f), ECC_Visibility, NotTheBoss);
	if (!TestTrue(TEXT("set-up: a floor under the room's middle"), bFoundTheFloor))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("height at the wind-up's start %.3f cm; floor top %.3f cm; scaled half height %.3f cm"),
		WindUpZ, Ground.ImpactPoint.Z, HalfHeight));

	Brain->WindingUpAbility = NovaPsyker_t::PsychicNovaAbility;
	// AND WHEN ITS BRAIN LANDS IT, as `ACataclysmEnemyController` sets it at a wind-up's start. Left at nought, the
	// next Tick's `LandWindUpIfDue` landed it at once, so the strike came and the marker was let go to run out its
	// time, which read as a wind-up given up leaving its marker (the run of 2026-12-05).
	Brain->WindUpLandsAt = static_cast<float>(World->GetTimeSeconds()) + NovaPsyker_t::PsychicNovaWindUpSeconds;
	const int32 LandedBefore = Brain->AbilitiesUsed;
	const float TargetHealthBefore = NovaHealthOf(Target);
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::PsychicNovaAbility, Target);
	TestTrue(TEXT("**it jumps**"), Boss->bJumping);
	TestEqual(TEXT("**the next is due 20 s from this one's start**"), Boss->NextPsychicNovaAtSeconds,
			  Now + NovaPsyker_t::PsychicNovaIntervalSeconds, 0.01f);
	TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	ACataclysmTelegraphMarker* Danger = Boss->NovaDangerArea.Get();
	if (!TestNotNull(TEXT("**the ground it can reach is marked**"), Danger))
	{
		return false;
	}
	TestEqual(TEXT("**one marker, and nothing else**"), Drawn.Num(), 1);
	TestTrue(TEXT("**a reach area**"), Danger->IsReachArea());
	TestEqual(TEXT("**of 720 rays**"), Danger->ReachByRayCm.Num(), NovaPsyker_t::PsychicNovaRays);
	TestEqual(TEXT("**from the room's middle**"), FVector::Dist2D(Danger->GetActorLocation(), Middle), 0.0, 1.0);
	TestEqual(TEXT("**for the whole warning**"), Danger->WindUpSeconds, NovaPsyker_t::PsychicNovaWindUpSeconds, 0.001f);
	TestTrue(TEXT("**its rays are the strike's own traces**"), Danger->ReachByRayCm == Boss->PsychicNovaReachByRay());

	// BEHIND EACH OF THE ROOM'S FOUR PILLARS, UNMARKED AND SHELTERED; 30 DEGREES ASIDE, MARKED AND NOT.
	const TArray<ACataclysmBreakablePillar*> Pillars = Room->StandingPillars();
	if (!TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	for (ACataclysmBreakablePillar* Pillar : Pillars)
	{
		const FVector Way = (Pillar->GetActorLocation() - Middle).GetSafeNormal2D();
		const float Behind = FVector::Dist2D(Pillar->GetActorLocation(), Middle) + 600.0f;
		const FVector Sheltered = NovaOutAlong(Middle, Way, Behind);
		const FVector Aside = NovaOutAlong(Middle, Way.RotateAngleAxis(30.0f, FVector::UpVector), Behind);
		TestFalse(TEXT("**behind a pillar: unmarked**"), Danger->ReachAreaCovers(Sheltered));
		TestTrue(TEXT("**and sheltered by it**"), Boss->PsychicNovaShelterFor(Sheltered) == Pillar);
		TestTrue(TEXT("**aside: marked**"), Danger->ReachAreaCovers(Aside));
		TestNull(TEXT("**and in the open**"), Boss->PsychicNovaShelterFor(Aside));
	}

	// A PILLAR BROKEN DURING THE CHANNEL: traced again, the floor behind it is marked; the rest stay unmarked.
	ACataclysmBreakablePillar* Breaking = Pillars[0];
	const FVector BehindBreaking =
		NovaOutAlong(Middle, (Breaking->GetActorLocation() - Middle).GetSafeNormal2D(),
					 FVector::Dist2D(Breaking->GetActorLocation(), Middle) + 600.0f);
	const FVector BehindAnother =
		NovaOutAlong(Middle, (Pillars[1]->GetActorLocation() - Middle).GetSafeNormal2D(),
					 FVector::Dist2D(Pillars[1]->GetActorLocation(), Middle) + 600.0f);
	for (int32 Block = 0; Block < ACataclysmBreakablePillar::BlocksToBreak; ++Block)
	{
		Breaking->TakeABlock();
	}
	TestTrue(TEXT("**traced again a second on, the area is redrawn**"), Boss->RedrawNovaDangerArea(Now + 1.0f));
	TestTrue(TEXT("**the floor behind the broken pillar is marked**"), Danger->ReachAreaCovers(BehindBreaking));
	TestFalse(TEXT("CONTROL: behind a standing one it is not"), Danger->ReachAreaCovers(BehindAnother));
	TestTrue(TEXT("the same marker, redrawn"), Boss->NovaDangerArea.Get() == Danger);
	Drawn = NovaMarkersOf(World, Boss);

	Boss->StepTheJump(Now + 0.5f * NovaPsyker_t::PsychicNovaJumpSeconds);
	TestTrue(TEXT("half way, still in the air"), Boss->bJumping);
	TestTrue(TEXT("**and on its way**"), FVector::Dist2D(Boss->GetActorLocation(), Middle) < FVector::Dist2D(From, Middle));
	Boss->StepTheJump(Now + NovaPsyker_t::PsychicNovaJumpSeconds);
	TestFalse(TEXT("**landed**"), Boss->bJumping);
	TestEqual(TEXT("**in the room's middle**"), FVector::Dist2D(Boss->GetActorLocation(), Middle), 0.0, 1.0);
	AddInfo(FString::Printf(TEXT("landed at %.3f cm"), Boss->GetActorLocation().Z));
	// A WALKING CAPSULE RESTS 1.9 TO 2.4 CM ABOVE THE FLOOR (`UCharacterMovementComponent`'s MIN_FLOOR_DIST and
	// MAX_FLOOR_DIST), and the switch to walking at the landing may lift it so far; hence 3 cm, in both checks.
	TestEqual(TEXT("**at the height it left from**"), Boss->GetActorLocation().Z, WindUpZ, 3.0);
	// ON THE FLOOR, NOT MERELY WHERE IT STARTED.
	TestEqual(TEXT("**on the floor: its top plus the scaled half height**"), Boss->GetActorLocation().Z,
		Ground.ImpactPoint.Z + HalfHeight, 3.0);

	// THE CONTROL: given up, its marking goes. The blocks the pillars hold now, after the one broken above by hand.
	int32 BlocksBefore = 0;
	for (const ACataclysmBreakablePillar* Pillar : Pillars)
	{
		BlocksBefore += IsValid(Pillar) ? Pillar->BlocksTaken() : 0;
	}
	Boss->Tick(0.1f);
	TestEqual(TEXT("CONTROL: while it winds up, the marking stays"), NovaMarkersOf(World, Boss).Num(), Drawn.Num());
	AddInfo(FString::Printf(TEXT("Nova, before it is given up: brain winding up %d; its markers await %d, holding %d"),
		Brain->WindingUpAbility, Boss->AbilityItsMarkersAwait(), Boss->MarkersItHoldsForTheStrike()));
	Brain->WindingUpAbility = INDEX_NONE;
	Boss->Tick(0.1f);
	AddInfo(FString::Printf(TEXT("Nova, given up: brain winding up %d; its markers await %d, holding %d"),
		Brain->WindingUpAbility, Boss->AbilityItsMarkersAwait(), Boss->MarkersItHoldsForTheStrike()));
	AddInfo(FString::Printf(TEXT("Nova, given up: %s"), *NovaDescribeMarkers(World, Boss)));
	// GIVEN UP, NOT LANDED: its brain landed no ability, its target took no damage and no pillar took a block.
	int32 BlocksAfter = 0;
	for (const ACataclysmBreakablePillar* Pillar : Pillars)
	{
		BlocksAfter += IsValid(Pillar) ? Pillar->BlocksTaken() : 0;
	}
	TestEqual(TEXT("**given up, not landed: its brain landed nothing**"), Brain->AbilitiesUsed, LandedBefore);
	TestEqual(TEXT("**its target took no Nova damage**"), NovaHealthOf(Target), TargetHealthBefore);
	TestEqual(TEXT("**and no pillar took a block**"), BlocksAfter, BlocksBefore);
	TestEqual(TEXT("**a Nova given up takes its marking away**"), NovaMarkersOf(World, Boss).Num(), 0);

	// A JUMP STOPPED PART WAY: down on the floor under it.
	const float Later = static_cast<float>(World->GetTimeSeconds());
	Boss->BeginJump(StandsAt, 0.0f, NovaPsyker_t::PsychicNovaJumpSeconds, Later);
	Boss->StepTheJump(Later + 0.5f * NovaPsyker_t::PsychicNovaJumpSeconds);
	TestTrue(TEXT("set-up: in the air, above the floor"), Boss->GetActorLocation().Z > StandsAt.Z + 100.0f);
	Boss->StopTheJump();
	TestFalse(TEXT("**a stopped jump has ended**"), Boss->bJumping);
	AddInfo(FString::Printf(TEXT("stopped at %.3f cm"), Boss->GetActorLocation().Z));
	TestEqual(TEXT("**on the floor**"), Boss->GetActorLocation().Z, Ground.ImpactPoint.Z + HalfHeight, 3.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerFliesLowInsideItsRoom,
	"Cataclysm.Psyker.InTheAirItStaysLowAndInsideItsRoomAtItsBossSize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerFliesLowInsideItsRoom::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE OWNER, 2026-12-05: "When he hit his flying stage he started flying over the wall and just kinda hung out there",
	// and "he's just flying way too high. You can only see his shadow". At the Cataclysm Boss rung's scale, 2.48832
	// (`UCataclysmEnemyRarity::BodyScaleForStep`), the 300 cm hover of its mesh's own space was 746 cm in the world. So
	// at that size: its body rises no more than the stated ceiling in the world; Dive's line stops its scaled body at
	// the wall; and a body somehow past the wall while it flies is brought back inside on its next frame.
	constexpr float BossScale = 2.48832f;
	constexpr float CeilingCm = NovaPsyker_t::PsykerHoverHeightCm;
	static_assert(CeilingCm <= 150.0f, "The ceiling stated to the coordinating session: 150 cm in the world.");

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	NovaPsyker_t* Boss =
		Room ? NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 250.0f), 100000.0f)
			 : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker in a round room"), Boss) || !TestNotNull(TEXT("set-up: its mesh"), Boss->GetMesh()))
	{
		return false;
	}
	Boss->SetActorScale3D(FVector(BossScale));
	Boss->Tick(0.1f);
	if (!TestTrue(TEXT("set-up: it found its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	const double MeshOnTheGround = Boss->GetMesh()->GetComponentLocation().Z;
	const float FeetOnTheGround = Boss->FeetAboveTheFloorCm();
	if (!TestTrue(TEXT("set-up: it rises"), Boss->Ascend()))
	{
		return false;
	}
	const double Rise = Boss->GetMesh()->GetComponentLocation().Z - MeshOnTheGround;
	AddInfo(FString::Printf(TEXT("At scale %.5f its body rose %.1f cm in the world."), BossScale, Rise));
	TestTrue(TEXT("**its body rises no higher than the ceiling in the world**"), Rise <= CeilingCm + 0.5);
	TestEqual(TEXT("**and by the hover height, at its boss size**"), Rise, static_cast<double>(CeilingCm), 0.5);
	TestEqual(TEXT("the rise it reports is the one measured"), static_cast<double>(Boss->HoverRiseInTheWorldCm()), Rise, 0.5);
	// THE LINE IT SAYS AS IT REACHES ITS HOVER, the coordinating session's ruling of 2026-12-05: measured from its mesh
	// and its capsule as they stand. With the stand-in body of a worktree the mesh is not stood at its feet, so only
	// the rise is asserted here; with the PsykerEpic pack its feet stand at its capsule's foot on the ground.
	const float FeetInTheAir = Boss->FeetAboveTheFloorCm();
	AddInfo(FString::Printf(TEXT("Its feet stood %.1f cm above its capsule's foot on the ground, %.1f cm in the air."),
							FeetOnTheGround, FeetInTheAir));
	TestEqual(TEXT("**its feet rose by the hover height, measured from its mesh and its capsule**"),
			  static_cast<double>(FeetInTheAir - FeetOnTheGround), static_cast<double>(CeilingCm), 0.5);
	const FString HoverSaid = NovaPsyker_t::HoverLine(Boss, FeetInTheAir);
	AddInfo(HoverSaid);
	TestTrue(TEXT("**its hover line says how high its feet stand, against the designed 150 cm**"),
			 HoverSaid.StartsWith(TEXT("PSYKER reached its hover: "))
				 && HoverSaid.Contains(FString::Printf(TEXT("'s feet %.0f cm above the floor (designed 150) at X="),
													 FeetInTheAir)));

	// DIVE'S LINE, FROM THE MIDDLE TO THE WALL, STOPS ITS SCALED BODY AT THE WALL.
	const float BodyCm = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius();
	TestEqual(TEXT("set-up: its body is the boss size"), BodyCm, NovaPsyker_t::PsykerCapsuleRadius * BossScale, 0.5f);
	const FVector Middle = Boss->NovaRoomCentre;
	const float Wall = Boss->NovaWallRadiusCm;
	const FVector LineEnd =
		NovaPsyker_t::DiveLaneEndFor(Middle, FVector::ForwardVector, true, Middle, Wall, BodyCm);
	TestEqual(TEXT("**Dive's line ends its body's width inside the wall**"), FVector::Dist2D(LineEnd, Middle),
			  static_cast<double>(Wall - BodyCm), 0.5);
	TestTrue(TEXT("CONTROL: the unscaled radius would have run it past that"),
			 FVector::Dist2D(NovaPsyker_t::DiveLaneEndFor(Middle, FVector::ForwardVector, true, Middle, Wall), Middle)
				 > Wall - BodyCm + 100.0);

	// A BODY PAST THE WALL WHILE IT FLIES is brought back inside, its body's width in.
	const FVector Outside = NovaOutAlong(Middle, FVector(1.0f, 1.0f, 0.0f), Wall + 500.0f);
	Boss->SetActorLocation(FVector(Outside.X, Outside.Y, Boss->GetActorLocation().Z));
	TestTrue(TEXT("set-up: it stands past the wall"), FVector::Dist2D(Boss->GetActorLocation(), Middle) > Wall);
	Boss->Tick(0.1f);
	TestTrue(TEXT("set-up: still in the air"), Boss->bAirborne);
	TestTrue(TEXT("**on its next frame its body is inside the wall**"),
			 FVector::Dist2D(Boss->GetActorLocation(), Middle) <= Wall - BodyCm + 0.5);
	TestTrue(TEXT("**and still no higher**"), Boss->HoverRiseInTheWorldCm() <= CeilingCm + 0.5f);
	TestTrue(TEXT("CONTROL: inside the wall, it is not moved"),
			 NovaPsyker_t::KeptInsideTheWall(Middle + FVector(500.0f, 0.0f, 0.0f), Middle, Wall, BodyCm)
				 .Equals(Middle + FVector(500.0f, 0.0f, 0.0f)));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerCollapseShelteredByPillars,
	"Cataclysm.Psyker.PsychicCollapseIsCastFromTheMiddleAndAPillarSheltersWithoutBeingWorn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerCollapseShelteredByPillars::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION, 2026-12-05: "Cast from the middle with the same cover trace. Collapse does NOT use up
	// pillar blocks. Only the Nova and Hurled Ruin do." With none of its bodies killed, 22 m: a player behind a stone
	// pillar is not struck and the pillar takes no block, and a creature in the open is struck. THE CONTROL: a Nova
	// then takes a block from the same pillar, so the test can see a block taken. With two killed, still 22 m (the
	// owner, 2026-12-06: "keep it at it's full size regardless of how many of them you kill"): what stands 6 m out and
	// what stands 9 m out are both marked and struck. Until then it was 7.3 m and 9 m out was neither.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	// AWAY FROM THE MIDDLE, so a strike that came from where it stands rather than from the middle would be seen.
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(-900.0f, 600.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetAttackDamage(100.0f);
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom))
	{
		return false;
	}
	Boss->MirrorSplit = NovaPsyker_t::EMirrorSplit::Joined;
	Boss->BodiesKilledAtTheJoin = 0;
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Pillar = Pillars[0];
	const FVector P = (Pillar->GetActorLocation() - Middle).GetSafeNormal2D();
	const FVector A(-P.Y, P.X, 0.0f);

	ACataclysmPlayerCharacter* BehindThePillar = NovaPlayerAt(World, NovaOutAlong(Middle, P, 1400.0f));
	ACataclysmEnemyCharacter* InTheOpen =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, P + A, 1400.0f), 100000.0f);
	ACataclysmEnemyCharacter* SixMetresOut =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, A - P, 600.0f), 100000.0f);
	ACataclysmEnemyCharacter* NineMetresOut =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, -P - A, 900.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: a player behind the pillar"), BehindThePillar)
		|| !TestNotNull(TEXT("set-up: one in the open"), InTheOpen) || !TestNotNull(TEXT("set-up: one 6 m out"), SixMetresOut)
		|| !TestNotNull(TEXT("set-up: one 9 m out"), NineMetresOut))
	{
		return false;
	}
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(BehindThePillar);
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Its))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
	auto HealthOf = [](const AActor* Actor)
	{
		const UAbilitySystemComponent* Of = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Of ? Of->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	};
	if (!TestTrue(TEXT("set-up: the pillar shelters the player from the middle"),
				  Boss->PsychicNovaShelterFor(BehindThePillar->GetActorLocation()) == Pillar))
	{
		return false;
	}

	// NONE KILLED: 22 M.
	TestEqual(TEXT("**cast from the room's middle, not from where it stands**"),
			  FVector::Dist2D(Boss->PsychicNovaTraceOrigin(), Middle), 0.0, 1.0);
	Boss->StrikeWithPsychicCollapse();
	TestEqual(TEXT("**the player behind the pillar is not struck**"), HealthOf(BehindThePillar), 100000.0f);
	TestTrue(TEXT("**the one in the open is**"), HealthOf(InTheOpen) < 100000.0f);
	TestTrue(TEXT("**and, 22 m reaching past it, the one 9 m out**"), HealthOf(NineMetresOut) < 100000.0f);
	TestEqual(TEXT("one was sheltered"), Boss->LastCollapseSheltered, 1);
	TestEqual(TEXT("**and the pillar that sheltered it took no block**"), Pillar->BlocksTaken(), 0);
	Boss->StrikeWithPsychicNova();
	TestEqual(TEXT("CONTROL: a Nova sheltered by the same pillar takes a block from it"), Pillar->BlocksTaken(), 1);

	// TWO KILLED: STILL 22 M, MARKED AND STRUCK 9 M OUT.
	Boss->BodiesKilledAtTheJoin = 2;
	const float SixBefore = HealthOf(SixMetresOut);
	const float NineBefore = HealthOf(NineMetresOut);
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::PsychicCollapseAbility, InTheOpen);
	ACataclysmTelegraphMarker* Danger = Boss->NovaDangerArea.Get();
	if (!TestNotNull(TEXT("set-up: its wind-up draws its area"), Danger))
	{
		return false;
	}
	TestEqual(TEXT("**its area is drawn out to 22 m**"), Boss->NovaDangerReachCm, 2200.0f, 0.01f);
	TestTrue(TEXT("**6 m out is marked**"), Danger->ReachAreaCovers(SixMetresOut->GetActorLocation()));
	TestTrue(TEXT("**and so is 9 m out**"), Danger->ReachAreaCovers(NineMetresOut->GetActorLocation()));
	Boss->StrikeWithPsychicCollapse();
	TestTrue(TEXT("**6 m out is struck**"), HealthOf(SixMetresOut) < SixBefore);
	TestTrue(TEXT("**and so is 9 m out**"), HealthOf(NineMetresOut) < NineBefore);
	TestEqual(TEXT("CONTROL: still no block taken by a Collapse"), Pillar->BlocksTaken(), 1);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerCollapseKeepsItsFullSize,
	"Cataclysm.Psyker.PsychicCollapseKeepsItsFullSizeWhateverBodiesAreKilled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerCollapseKeepsItsFullSize::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE PROJECT OWNER, 2026-12-06: "For the finale attack, I think we should keep it at it's full size regardless of
	// how many of them you kill. Killing the mirrors only lowers damage and cast speed." With none, one and two bodies
	// killed, in the round boss room whose wall is 22 m from the middle: its ability's ring and the area drawn at its
	// wind-up are 22 m, a creature in the open 20 m from the middle is marked and struck, and with two killed so is one
	// 9 m out, which the 7.3 m ring of two kills did not reach until that day. A hit with two killed is weaker than one
	// with none. THE CONTROL IS A PLAYER BEHIND A STONE PILLAR, who is not struck, so the test can see a Collapse that
	// leaves something unstruck. A creature past 22 m cannot be the control: the room's wall is at 22 m, so anything
	// past the radius is past the wall too, and the wall would shelter it whatever the radius.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(-900.0f, 600.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss))
	{
		return false;
	}
	Boss->SetAttackDamage(100.0f);
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom)
		|| !TestEqual(TEXT("set-up: its wall is 22 m from the middle"), Boss->NovaWallRadiusCm, 2200.0f, 1.0f))
	{
		return false;
	}
	Boss->MirrorSplit = NovaPsyker_t::EMirrorSplit::Joined;
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Pillar = Pillars[0];
	const FVector P = (Pillar->GetActorLocation() - Middle).GetSafeNormal2D();
	const FVector A(-P.Y, P.X, 0.0f);

	// BETWEEN TWO PILLARS, 20 m out, and 9 m out the other way between two others.
	ACataclysmPlayerCharacter* BehindThePillar = NovaPlayerAt(World, NovaOutAlong(Middle, P, 1400.0f));
	ACataclysmEnemyCharacter* TwentyMetresOut =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, P + A, 2000.0f), 100000.0f);
	ACataclysmEnemyCharacter* NineMetresOut =
		NovaSpawnOn(World, ECataclysmTeam::Players, NovaOutAlong(Middle, -P - A, 900.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: a player behind the pillar"), BehindThePillar)
		|| !TestNotNull(TEXT("set-up: one 20 m out"), TwentyMetresOut)
		|| !TestNotNull(TEXT("set-up: one 9 m out"), NineMetresOut))
	{
		return false;
	}
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(BehindThePillar);
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Its))
	{
		return false;
	}
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
	auto HealthOf = [](const AActor* Actor)
	{
		const UAbilitySystemComponent* Of = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Of ? Of->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	};
	if (!TestTrue(TEXT("set-up: the pillar shelters the player from the middle"),
				  Boss->PsychicNovaShelterFor(BehindThePillar->GetActorLocation()) == Pillar))
	{
		return false;
	}

	float HitWithNoneKilled = -1.0f;
	for (int32 Killed = 0; Killed <= 2; ++Killed)
	{
		Boss->BodiesKilledAtTheJoin = Killed;
		const FString With = FString::Printf(TEXT("with %d killed"), Killed);
		TestEqual(FString::Printf(TEXT("**%s, its ring is 22 m**"), *With),
				  Boss->EnemyAbilities()[NovaPsyker_t::PsychicCollapseAbility].MarkerRadiusCm, 2200.0f, 0.01f);
		Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::PsychicCollapseAbility, TwentyMetresOut);
		ACataclysmTelegraphMarker* Danger = Boss->NovaDangerArea.Get();
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s, its wind-up draws its area"), *With), Danger))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("**%s, its area is drawn out to 22 m**"), *With), Boss->NovaDangerReachCm, 2200.0f,
				  0.01f);
		TestTrue(FString::Printf(TEXT("**%s, 20 m out is marked**"), *With),
				 Danger->ReachAreaCovers(TwentyMetresOut->GetActorLocation()));

		const float TwentyBefore = HealthOf(TwentyMetresOut);
		const float NineBefore = HealthOf(NineMetresOut);
		const float PlayerBefore = HealthOf(BehindThePillar);
		Boss->StrikeWithPsychicCollapse();
		const float Hit = TwentyBefore - HealthOf(TwentyMetresOut);
		TestTrue(FString::Printf(TEXT("**%s, 20 m out is struck**"), *With), Hit > 0.0f);
		TestTrue(FString::Printf(TEXT("**%s, 9 m out is struck**"), *With), HealthOf(NineMetresOut) < NineBefore);
		TestEqual(FString::Printf(TEXT("CONTROL: %s, the player behind the pillar is not struck"), *With),
				  HealthOf(BehindThePillar), PlayerBefore);
		if (Killed == 0)
		{
			HitWithNoneKilled = Hit;
		}
		else if (Killed == 2)
		{
			TestTrue(TEXT("**a hit with two killed is weaker than one with none: a kill lowers its damage**"),
					 Hit > 0.0f && Hit < HitWithNoneKilled);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerDiveFliesOverPillars,
	"Cataclysm.Psyker.DiveFliesOverAPillarToTheEndOfItsLineAndThePillarStillShelters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerDiveFliesOverPillars::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE OWNER'S RULING ON ISSUE #3198, 2026-12-06, "Flies over pillars (Recommended)": the dive passes over the pillars
	// to the end of its line; the pillars still shelter the player from the finale and still block the player. So, in a
	// round boss room, with a stone pillar on the line its wind-up draws:
	//   the dive reaches the end of the line drawn, and the line drawn is as long as the dive it runs;
	//   the pillar is still standing, unworn;
	//   CONTROL: a player behind that pillar is still sheltered by it from the finale's trace (`PsychicNovaShelterFor`,
	//   which Psychic Collapse and Psychic Nova both ask);
	//   CONTROL: the pillar still blocks a body: its collision is on and blocks Pawn, and a creature on the ground
	//   charging the same line is stopped short of it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	const TArray<ACataclysmBreakablePillar*> Pillars = Room ? Room->StandingPillars() : TArray<ACataclysmBreakablePillar*>();
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room) || !TestEqual(TEXT("set-up: four pillars"), Pillars.Num(), 4))
	{
		return false;
	}
	NovaPsyker_t* Boss =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(300.0f, 300.0f, 100.0f), 100000.0f);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the Psyker"), Boss) || !TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
	if (!TestTrue(TEXT("set-up: it finds its room"), Boss->bHasNovaRoom)
		|| !TestTrue(TEXT("set-up: it rises into the air, where it dives"), Boss->Ascend()))
	{
		return false;
	}
	const FVector Middle = Boss->NovaRoomCentre;
	ACataclysmBreakablePillar* Pillar = Pillars[0];
	const FVector P = (Pillar->GetActorLocation() - Middle).GetSafeNormal2D();
	const FVector A(-P.Y, P.X, 0.0f);

	// IT STARTS 3 M BEHIND THE MIDDLE AND 0.6 M TO ONE SIDE, FACING THE PILLAR, on its feet.
	const float HalfHeightCm = Boss->GetCapsuleComponent() ? Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const float BodyRadiusCm = Boss->GetCapsuleComponent() ? Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f;
	const FVector Start = FVector(Middle.X, Middle.Y, Middle.Z + HalfHeightCm + 5.0f) - P * 300.0f + A * 60.0f;
	Boss->SetActorLocation(Start);
	Boss->SetActorRotation(P.Rotation());
	Brain->WindingUpAbility = NovaPsyker_t::DiveAbility;
	Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::DiveAbility, nullptr);
	const TArray<ACataclysmTelegraphMarker*> Drawn = NovaMarkersOf(World, Boss);
	if (!TestEqual(TEXT("set-up: its wind-up draws one line"), Drawn.Num(), 1) || !TestTrue(TEXT("set-up: to the room's wall"),
		Boss->bDiveLaneDrawn))
	{
		return false;
	}
	const FVector LineEnd = Boss->DiveLaneEnd;
	const float LineLengthCm = Boss->DiveLaneLengthCm;

	// SET-UP: THIS PILLAR, AND NO OTHER, STANDS ON THE LINE, between its start and its end, nearer the line than its own
	// radius and the Psyker's body together, which is where the dive's sweep met it before the ruling.
	auto Along = [&](const FVector& Where) { return FVector::DotProduct(Where - Start, P); };
	auto Aside = [&](const FVector& Where) { return FMath::Abs(FVector::DotProduct(Where - Start, A)); };
	int32 OnTheLine = 0;
	for (const ACataclysmBreakablePillar* Each : Pillars)
	{
		const FVector At = Each->GetActorLocation();
		OnTheLine += Along(At) > 0.0f && Along(At) < LineLengthCm
						 && Aside(At) < ACataclysmDungeonFloor::RoundRoomPillarRadiusCm + BodyRadiusCm
					 ? 1
					 : 0;
	}
	AddInfo(FString::Printf(TEXT("DIVE OVER A PILLAR: from (%.0f, %.0f) to (%.0f, %.0f), %.0f cm drawn; the pillar at "
								 "(%.0f, %.0f), %.0f cm along and %.0f cm aside; body radius %.0f cm"),
							Start.X, Start.Y, LineEnd.X, LineEnd.Y, LineLengthCm, Pillar->GetActorLocation().X,
							Pillar->GetActorLocation().Y, Along(Pillar->GetActorLocation()), Aside(Pillar->GetActorLocation()),
							BodyRadiusCm));
	if (!TestEqual(TEXT("set-up: one pillar stands on the line"), OnTheLine, 1)
		|| !TestTrue(TEXT("set-up: and it is this one"), Along(Pillar->GetActorLocation()) > 0.0f
			&& Along(Pillar->GetActorLocation()) < LineLengthCm
			&& Aside(Pillar->GetActorLocation()) < ACataclysmDungeonFloor::RoundRoomPillarRadiusCm + BodyRadiusCm))
	{
		return false;
	}
	TestEqual(TEXT("**the line drawn is the line it will run**"), Drawn[0]->LengthCm, LineLengthCm, 1.0f);

	// THE DIVE.
	Boss->UseEnemyAbility(NovaPsyker_t::DiveAbility, nullptr, LineEnd);
	if (!TestTrue(TEXT("**it dives**"), Boss->IsCharging()))
	{
		return false;
	}
	for (int32 Frame = 0; Frame < 600 && Boss->IsCharging(); ++Frame)
	{
		Boss->AdvanceCharge(1.0f / 60.0f);
	}
	const FVector Landed = Boss->GetActorLocation();
	AddInfo(FString::Printf(TEXT("DIVE OVER A PILLAR: it travelled %.1f cm of %.1f and stopped at (%.0f, %.0f), %.1f cm "
								 "from the line's end"),
							Boss->ChargeTravelledCm, LineLengthCm, Landed.X, Landed.Y, FVector::Dist2D(Landed, LineEnd)));
	TestFalse(TEXT("it has finished"), Boss->IsCharging());
	TestTrue(TEXT("**it passed the pillar**"), Along(Landed) > Along(Pillar->GetActorLocation()));
	TestTrue(TEXT("**and reached the end of the line it drew**"), FVector::Dist2D(Landed, LineEnd) < 5.0f);
	TestEqual(TEXT("**having run the whole line**"), Boss->ChargeTravelledCm, LineLengthCm, 5.0f);
	TestTrue(TEXT("and hovers there, still in the air"), Boss->bAirborne);
	TestFalse(TEXT("**the pillar still stands**"), Pillar->IsBroken());
	TestEqual(TEXT("**unworn by the dive**"), Pillar->BlocksTaken(), 0);

	// CONTROL: IT STILL SHELTERS THE PLAYER FROM THE FINALE, a player 3 m behind it from the room's middle.
	ACataclysmPlayerCharacter* Behind =
		NovaPlayerAt(World, NovaOutAlong(Middle, P, FVector::Dist2D(Middle, Pillar->GetActorLocation()) + 300.0f));
	if (!TestNotNull(TEXT("set-up: a player behind the pillar"), Behind))
	{
		return false;
	}
	TestTrue(TEXT("**CONTROL: the pillar still shelters the player behind it from the finale**"),
			 Boss->PsychicNovaShelterFor(Behind->GetActorLocation()) == Pillar);

	// CONTROL: IT STILL BLOCKS A BODY.
	UPrimitiveComponent* Solid = Pillar->Shape();
	if (!TestNotNull(TEXT("set-up: the pillar's shape"), Solid))
	{
		return false;
	}
	TestTrue(TEXT("**CONTROL: its collision is still on**"), Solid->IsCollisionEnabled());
	TestEqual(TEXT("**CONTROL: and still blocks a pawn, so the player**"),
			  static_cast<int32>(Solid->GetCollisionResponseToChannel(ECC_Pawn)), static_cast<int32>(ECR_Block));
	ACataclysmEnemyCharacter* Runner = NovaSpawnOn(World, ECataclysmTeam::Monsters, Start, 100000.0f);
	if (!TestNotNull(TEXT("set-up: a creature on the ground at the dive's start"), Runner))
	{
		return false;
	}
	Runner->SetActorRotation(P.Rotation());
	Runner->BeginCharge(LineEnd, NovaPsyker_t::DiveSpeedCmPerSecond, 50.0f, 0.0f);
	for (int32 Frame = 0; Frame < 600 && Runner->IsCharging(); ++Frame)
	{
		Runner->AdvanceCharge(1.0f / 60.0f);
	}
	AddInfo(FString::Printf(TEXT("DIVE OVER A PILLAR: the creature on the ground charging the same line stopped %.0f cm "
								 "along it, the pillar's middle %.0f cm along"),
							Along(Runner->GetActorLocation()), Along(Pillar->GetActorLocation())));
	TestTrue(TEXT("**CONTROL: a creature on the ground charging the same line is stopped short of the pillar**"),
			 Along(Runner->GetActorLocation()) < Along(Pillar->GetActorLocation()));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerWhatItDrewEndsAtItsDeath,
	"Cataclysm.Psyker.EverythingItDrewGoesTheMomentItDiesMidFinale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerWhatItDrewEndsAtItsDeath::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// ISSUE #3199, the owner's play of 2026-12-06: after the Psyker died its finale's danger area kept spreading. Its
	// death switches its Tick off, and the Tick was the only place that took its markers away. The coordinating
	// session, 2026-12-06: everything the Psyker draws ends at its death. One Psyker is killed part way through
	// Psychic Collapse's wind-up, with a Mind Rain circle, a Dive's line, a long ring and a tether of its own also
	// drawn; nothing it owns may be left. CONTROL: a second Psyker, alive, drawing the same, keeps every one of them,
	// and its finale's area lasts its whole wind-up, so it still ends at the strike as it did.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	ACataclysmDungeonFloor* Room = NovaBossRoom(World);
	if (!TestNotNull(TEXT("set-up: a round boss room"), Room))
	{
		return false;
	}
	NovaPsyker_t* Dies =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(-900.0f, 600.0f, 100.0f), 100000.0f);
	NovaPsyker_t* Lives =
		NovaSpawnOn<NovaPsyker_t>(World, ECataclysmTeam::Monsters, FVector(900.0f, -600.0f, 100.0f), 100000.0f);
	ACataclysmEnemyCharacter* Target =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(0.0f, 1200.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the Psyker that dies"), Dies) || !TestNotNull(TEXT("set-up: the one that lives"), Lives)
		|| !TestNotNull(TEXT("set-up: a target"), Target))
	{
		return false;
	}

	auto Owned = [World](const AActor* Owner, int32& Markers, int32& Wires, int32& ReachAreas)
	{
		Markers = 0;
		Wires = 0;
		ReachAreas = 0;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner && !It->IsActorBeingDestroyed())
			{
				++Markers;
				ReachAreas += It->IsReachArea() ? 1 : 0;
			}
		}
		for (TActorIterator<ACataclysmDeviceWire> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner && !It->IsActorBeingDestroyed())
			{
				++Wires;
			}
		}
	};

	// EACH DRAWS THE SAME: Mind Rain's first circle, a Dive's line, a ring of 6 s as The Fall's, a tether, and last
	// the finale's area, whose wind-up is the one running when it dies.
	float FinaleWindUp = 0.0f;
	for (NovaPsyker_t* Boss : {Dies, Lives})
	{
		Boss->bHasNovaRoom = Boss->FindItsRoom(Boss->NovaRoomCentre, Boss->NovaWallRadiusCm);
		Boss->MirrorSplit = NovaPsyker_t::EMirrorSplit::Joined;
		Boss->BodiesKilledAtTheJoin = 2;
		Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::MindRainAbility, Target);
		Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::DiveAbility, Target);
		ACataclysmTelegraphMarker::ShowCircle(Boss, Boss->GetActorLocation(), 300.0f, 6.0f);
		ACataclysmDeviceWire::Stretch(World, Boss, Boss->GetActorLocation(), Target->GetActorLocation());
		Boss->BeginEnemyAbilityWindUp(NovaPsyker_t::PsychicCollapseAbility, Target);
		FinaleWindUp = NovaPsyker_t::PsychicCollapseWindUpFor(Boss->BodiesKilledAtTheJoin);
	}
	if (!TestTrue(TEXT("set-up: it finds its room"), Dies->bHasNovaRoom))
	{
		return false;
	}

	int32 Markers = 0;
	int32 Wires = 0;
	int32 ReachAreas = 0;
	Owned(Dies, Markers, Wires, ReachAreas);
	AddInfo(FString::Printf(TEXT("before its death it owns %d markers (%d a reach area) and %d wires"), Markers,
							ReachAreas, Wires));
	if (!TestNotNull(TEXT("set-up: its finale's wind-up draws its area"), Dies->NovaDangerArea.Get())
		|| !TestEqual(TEXT("set-up: one reach area"), ReachAreas, 1)
		|| !TestTrue(TEXT("set-up: a rain circle, a dive line and the ring as well"), Markers >= 4)
		|| !TestEqual(TEXT("set-up: one wire"), Wires, 1)
		|| !TestEqual(TEXT("set-up: a rain circle placed"), Dies->MindRainCircles.Num(), 1))
	{
		return false;
	}
	const int32 LivingMarkersBefore = [&]()
	{
		int32 M = 0, W = 0, R = 0;
		Owned(Lives, M, W, R);
		return M;
	}();

	// THE DEATH, by the path a real one takes.
	Dies->HandleDeath();
	if (!TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Dies)))
	{
		return false;
	}
	Owned(Dies, Markers, Wires, ReachAreas);
	TestEqual(TEXT("**its finale's area is gone**"), ReachAreas, 0);
	TestEqual(TEXT("**and every other marker it drew**"), Markers, 0);
	TestEqual(TEXT("**and its tether**"), Wires, 0);
	TestNull(TEXT("**it holds no danger area**"), Dies->NovaDangerArea.Get());

	// CONTROL: THE ONE STILL ALIVE KEEPS ALL OF IT, and its finale's area lasts to the strike.
	int32 LivingMarkers = 0;
	int32 LivingWires = 0;
	int32 LivingReach = 0;
	Owned(Lives, LivingMarkers, LivingWires, LivingReach);
	TestEqual(TEXT("CONTROL: the living one keeps every marker it drew"), LivingMarkers, LivingMarkersBefore);
	TestEqual(TEXT("CONTROL: and its finale's area"), LivingReach, 1);
	TestEqual(TEXT("CONTROL: and its tether"), LivingWires, 1);
	const ACataclysmTelegraphMarker* LivingArea = Lives->NovaDangerArea.Get();
	if (TestNotNull(TEXT("CONTROL: it holds its danger area"), LivingArea))
	{
		TestEqual(TEXT("CONTROL: which lasts its whole wind-up, to the strike"), LivingArea->GetLifeSpan(), FinaleWindUp,
				  0.05f);
	}
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmPsykerThrownBlockKeepsItsCircle,
	"Cataclysm.Psyker.ABodysThrownBlockStillLandsUnderItsCircleAfterTheBodyDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPsykerThrownBlockKeepsItsCircle::RunTest(const FString&)
{
	using namespace CataclysmPsykerNovaTest;

	// THE COORDINATING SESSION, 2026-12-06, on issue #3199: every boss attack is visible, so a strike that still lands
	// after its caster dies keeps its warning. Hurled Ruin is the one: its block flies on its own once thrown
	// (`ACataclysmProjectile`), and its circle lasts the flight. Two Mirror Split bodies; one throws, then begins a
	// second wind-up, then dies while the block is in the air. Its thrown block's circle stays and the block lands on
	// its target; the second wind-up's circle, whose strike never comes, goes. CONTROL: the other body, alive, keeps
	// the circle of its own wind-up.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	CataclysmTestWorld::SilenceCriticalStrikes();

	if (!TestNotNull(TEXT("set-up: a round boss room"), NovaBossRoom(World)))
	{
		return false;
	}
	// ON A LINE 3 M OFF THE MIDDLE, clear of the pillars on the room's axes.
	ACataclysmPsykerBodyCharacter* Dies = NovaSpawnOn<ACataclysmPsykerBodyCharacter>(
		World, ECataclysmTeam::Monsters, FVector(-500.0f, 300.0f, 100.0f), 100000.0f);
	ACataclysmPsykerBodyCharacter* Lives = NovaSpawnOn<ACataclysmPsykerBodyCharacter>(
		World, ECataclysmTeam::Monsters, FVector(-500.0f, -300.0f, 100.0f), 100000.0f);
	ACataclysmEnemyCharacter* Target =
		NovaSpawnOn(World, ECataclysmTeam::Players, FVector(500.0f, 300.0f, 100.0f), 100000.0f);
	if (!TestNotNull(TEXT("set-up: the body that dies"), Dies) || !TestNotNull(TEXT("set-up: the one that lives"), Lives)
		|| !TestNotNull(TEXT("set-up: a target"), Target))
	{
		return false;
	}
	Dies->SetAttackDamage(100.0f);
	Lives->SetAttackDamage(100.0f);

	auto LiveMarkersOf = [World](const AActor* Owner)
	{
		TArray<ACataclysmTelegraphMarker*> Found;
		for (TActorIterator<ACataclysmTelegraphMarker> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner && !It->IsActorBeingDestroyed())
			{
				Found.Add(*It);
			}
		}
		return Found;
	};
	auto HealthOf = [](const AActor* Actor)
	{
		const UAbilitySystemComponent* Of = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Of ? Of->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	};

	// ITS WIND-UP DRAWS THE CIRCLE, THEN ITS STRIKE THROWS THE BLOCK.
	Dies->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	const TArray<ACataclysmTelegraphMarker*> FirstDrawn = LiveMarkersOf(Dies);
	if (!TestEqual(TEXT("set-up: its wind-up draws one circle"), FirstDrawn.Num(), 1))
	{
		return false;
	}
	ACataclysmTelegraphMarker* ThrownCircle = FirstDrawn[0];
	Dies->UseEnemyAbility(NovaPsyker_t::HurledRuinAbility, Target, Target->GetActorLocation());
	ACataclysmProjectile* Block = Dies->LastRuinHurled.Get();
	if (!TestNotNull(TEXT("set-up: it threw a block"), Block))
	{
		return false;
	}
	// AND A SECOND WIND-UP, whose strike will never come.
	Dies->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	Lives->BeginEnemyAbilityWindUp(NovaPsyker_t::HurledRuinAbility, Target);
	const int32 LivingBefore = LiveMarkersOf(Lives).Num();
	if (!TestEqual(TEXT("set-up: it owns both circles"), LiveMarkersOf(Dies).Num(), 2)
		|| !TestEqual(TEXT("set-up: the living body drew its own"), LivingBefore, 1))
	{
		return false;
	}

	const float TargetBefore = HealthOf(Target);
	Dies->HandleDeath();
	if (!TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Dies)))
	{
		return false;
	}
	const TArray<ACataclysmTelegraphMarker*> Left = LiveMarkersOf(Dies);
	TestEqual(TEXT("**one circle is left**"), Left.Num(), 1);
	TestTrue(TEXT("**and it is the thrown block's**"), Left.Num() == 1 && Left[0] == ThrownCircle);
	TestTrue(TEXT("**the block is still in the air**"), IsValid(Block));
	TestEqual(TEXT("CONTROL: the living body keeps its circle"), LiveMarkersOf(Lives).Num(), LivingBefore);

	// THE BLOCK FLIES ON AND LANDS.
	bool bStopped = false;
	Block->OnFinished.AddLambda([&bStopped](ACataclysmProjectile*) { bStopped = true; });
	for (int32 Step = 0; Step < 300 && IsValid(Block) && Block->Step(1.0f / 60.0f); ++Step)
	{
	}
	TestTrue(TEXT("set-up: the block stopped"), bStopped);
	TestTrue(TEXT("**and struck its target under the circle that warned of it**"), HealthOf(Target) < TargetBefore);
	AddInfo(FString::Printf(TEXT("the target went from %.0f to %.0f"), TargetBefore, HealthOf(Target)));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
