// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "Character/CataclysmWarFormation.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WAR CREATURE SQUADS SLICE S4a (2026-12-13): a squad's leader calls an order every eight seconds, and the only order
 * is the Volley, a 4 m circle on the floor where the target stood that the squad's Archers' arrows land in two seconds
 * later. The coordinating session's rulings F1 to F6 of 2026-12-13, in `docs/DECISIONS.md`.
 *
 * TIME IS MOVED BY HAND, as the formation tests move it: the world's clock is set, a member asks for its place (which
 * steps the leader's formation and its order clock), and an Archer lands its share when asked. No world tick runs.
 */
namespace CataclysmWarOrdersTest
{
	using Orders_t = FCataclysmWarOrderRules;

	template <typename T>
	T* SpawnAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(T::StaticClass(), Where, FRotator::ZeroRotator, Params);
	}

	ACataclysmEnemyCharacter* SpawnTarget(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Target = SpawnAt<ACataclysmEnemyCharacter>(World, Where);
		if (Target)
		{
			Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Target->SetHealth(100000.0f);
		}
		return Target;
	}

	/** A whole Common squad in group `Group`, in a cluster round `At`. */
	struct FSquad
	{
		ACataclysmCenturionCharacter* Leader = nullptr;
		TArray<ACataclysmShieldbearerCharacter*> Shields;
		TArray<ACataclysmArcherCharacter*> Archers;
		ACataclysmGunnerCharacter* Gunner = nullptr;
		TArray<ACataclysmLegionaryCharacter*> Legionaries;
		ACataclysmDiverCharacter* Diver = nullptr;

		TArray<ACataclysmWarCreatureCharacter*> All() const
		{
			TArray<ACataclysmWarCreatureCharacter*> Out;
			Out.Add(Leader);
			Out.Append(Shields);
			Out.Append(Archers);
			Out.Add(Gunner);
			Out.Append(Legionaries);
			Out.Add(Diver);
			return Out;
		}
	};

	FSquad SpawnCommonSquad(UWorld* World, const FVector& At, int32 Group)
	{
		FSquad Squad;
		int32 Placed = 0;
		const auto Next = [&At, &Placed]()
		{
			const int32 Index = Placed++;
			return At + FVector(-(Index / 4) * 150.0f, (Index % 4) * 150.0f, 0.0f);
		};
		Squad.Leader = SpawnAt<ACataclysmCenturionCharacter>(World, Next());
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Squad.Shields.Add(SpawnAt<ACataclysmShieldbearerCharacter>(World, Next()));
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Squad.Archers.Add(SpawnAt<ACataclysmArcherCharacter>(World, Next()));
			// ITS HIT, WHICH A DUNGEON GIVES IT WHEN IT IS PLACED (`ACataclysmDungeonGameMode` calls `SetAttackDamage`)
			// AND A TEST WORLD DOES NOT: without it the attribute is nought and a Volley lands nothing. 50, as the War
			// creature tests give theirs.
			if (Squad.Archers.Last())
			{
				Squad.Archers.Last()->SetAttackDamage(50.0f);
			}
		}
		Squad.Gunner = SpawnAt<ACataclysmGunnerCharacter>(World, Next());
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Squad.Legionaries.Add(SpawnAt<ACataclysmLegionaryCharacter>(World, Next()));
		}
		Squad.Diver = SpawnAt<ACataclysmDiverCharacter>(World, Next());
		for (ACataclysmWarCreatureCharacter* Member : Squad.All())
		{
			if (Member)
			{
				Member->PackGroup = Group;
			}
		}
		return Squad;
	}

	bool AllSpawned(FAutomationTestBase& Test, const FSquad& Squad)
	{
		for (const ACataclysmWarCreatureCharacter* Member : Squad.All())
		{
			if (!Test.TestNotNull(TEXT("set-up: every member of the squad"), Member))
			{
				return false;
			}
		}
		return true;
	}

	void Kill(AActor* Killer, ACataclysmCharacterBase* Victim)
	{
		FCataclysmHitDelivery Killing;
		Killing.bCannotCriticallyStrike = true;
		Killing.bCannotBeEvaded = true;
		Killing.bCannotBeMitigated = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Killer, Victim, 1.0e9f, Killing);
	}

	/** Sets the clock to `At` and has a Shieldbearer ask for its place, which steps the leader's formation and orders. */
	void AskAt(UWorld* World, const FSquad& Squad, const AActor* Target, double At)
	{
		World->TimeSeconds = At;
		FVector Place;
		Squad.Shields[0]->FormationPlaceFor(Target, Place);
	}

	/** Asks every quarter second from `From` to `To`, both included, as its members' thinking does. */
	void AskEveryStep(UWorld* World, const FSquad& Squad, const AActor* Target, double From, double To)
	{
		for (double At = From; At <= To + 1.0e-6; At += FCataclysmWarFormationRules::StepEverySeconds)
		{
			AskAt(World, Squad, Target, At);
		}
	}

	float HealthOf(const AActor* Creature)
	{
		const UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Own ? Own->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	float AttackDamageOf(const AActor* Creature)
	{
		const UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Own ? Own->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute()) : 0.0f;
	}

	/** Lands every Archer's share at `At`; how many blows they landed in all. */
	int32 LandAt(UWorld* World, const FSquad& Squad, double At)
	{
		World->TimeSeconds = At;
		int32 Blows = 0;
		for (ACataclysmArcherCharacter* Archer : Squad.Archers)
		{
			Blows += Archer->LandVolleyIfDue();
		}
		return Blows;
	}
}

#define CATACLYSM_WAR_ORDERS_SET_UP()                                                                                \
	using namespace CataclysmWarOrdersTest;                                                                          \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();                                                 \
	if (!TestNotNull(TEXT("set-up: a world"), World))                                                                \
	{                                                                                                                \
		return false;                                                                                                \
	}                                                                                                                \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };                                          \
	const FSquad Squad = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);                                   \
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(600.0f, 0.0f, 100.0f));                            \
	if (!AllSpawned(*this, Squad) || !TestNotNull(TEXT("set-up: the target"), Player))                               \
	{                                                                                                                \
		return false;                                                                                                \
	}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheClock,
	"Cataclysm.WarOrders.TheLeaderCallsItsFirstOrder3SecondsAfterItsSquadFormsAndOneEvery8SecondsAfter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheClock::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 12.75);
	TestEqual(TEXT("**CONTROL: no order in the first 2.75 s after it forms**"), Squad.Leader->OrdersCalled, 0);
	AskAt(World, Squad, Player, 13.0);
	TestEqual(TEXT("**its first order 3 s after it forms**"), Squad.Leader->OrdersCalled, 1);
	AskEveryStep(World, Squad, Player, 13.25, 20.75);
	TestEqual(TEXT("**CONTROL: none in the 7.75 s after it**"), Squad.Leader->OrdersCalled, 1);
	AskAt(World, Squad, Player, 21.0);
	TestEqual(TEXT("**its second 8 s after the first**"), Squad.Leader->OrdersCalled, 2);

	// BEYOND 20 M THE ORDER IS NOT CALLED, AND THE CLOCK WAITS FOR THE NEXT INTERVAL RATHER THAN CALLING AT ONCE.
	Player->SetActorLocation(FVector(2100.0f, 0.0f, 100.0f));
	AskEveryStep(World, Squad, Player, 21.25, 29.0);
	TestEqual(TEXT("**CONTROL: a target 21 m from the leader is called no order at 29 s**"), Squad.Leader->OrdersCalled,
			  2);
	Player->SetActorLocation(FVector(1900.0f, 0.0f, 100.0f));
	AskEveryStep(World, Squad, Player, 29.25, 36.75);
	TestEqual(TEXT("**and one that comes within 19 m waits for the next interval**"), Squad.Leader->OrdersCalled, 2);
	AskAt(World, Squad, Player, 37.0);
	TestEqual(TEXT("**which calls it at 37 s**"), Squad.Leader->OrdersCalled, 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheCircle,
	"Cataclysm.WarOrders.TheVolleyDrawsOne4MCircleWhereTheTargetStoodAndTheLeaderAndArchersPlayTheirClips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheCircle::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	const ACataclysmTelegraphMarker* Circle = Squad.Leader->LastVolleyMarker.Get();
	if (TestNotNull(TEXT("**a circle is drawn**"), Circle))
	{
		TestEqual(TEXT("**of 4 m**"), Circle->RadiusCm, Orders_t::VolleyRadiusCm, 0.01f);
		TestEqual(TEXT("**a circle and not a lane**"), Circle->LengthCm, 0.0f, 0.01f);
	}
	TestTrue(TEXT("**where the target stood**"),
			 FVector::Dist2D(Squad.Leader->LastVolleyAt, Player->GetActorLocation()) < 1.0);
	TestTrue(TEXT("**CONTROL: not where the leader stands**"),
			 FVector::Dist2D(Squad.Leader->LastVolleyAt, Squad.Leader->GetActorLocation()) > 400.0);
	TestEqual(TEXT("**the leader asks for its order clip as it calls**"), Squad.Leader->OrderClipAskedAtSeconds, 13.0f,
			  0.001f);
	for (const ACataclysmArcherCharacter* Archer : Squad.Archers)
	{
		TestEqual(TEXT("**each Archer asks for its volley clip as it is called**"), Archer->OrderClipAskedAtSeconds,
				  13.0f, 0.001f);
		TestEqual(TEXT("**and is to land 2 s later**"), Archer->VolleyLandsAtSeconds, 15.0, 0.001);
		TestTrue(TEXT("and draws it now"), Archer->DrawsAVolley());
	}
	TestTrue(TEXT("**CONTROL: the Gunner is not asked to draw it**"),
			 Squad.Gunner->OrderClipAskedAtSeconds < 0.0f && Squad.Gunner->VolleyLandsAtSeconds < 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheLanding,
	"Cataclysm.WarOrders.TheVolleyLands2SecondsLaterFor1Point5HitsOfEachArcherOnWhatIsInsideItsCircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheLanding::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	ACataclysmEnemyCharacter* Outside = SpawnTarget(World, FVector(600.0f, 450.0f, 100.0f));
	if (!TestNotNull(TEXT("set-up: a second target 4.5 m from the first"), Outside))
	{
		return false;
	}
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	const float InsideBefore = HealthOf(Player);
	const float OutsideBefore = HealthOf(Outside);

	TestEqual(TEXT("**CONTROL: nothing lands at 1.9 s**"), LandAt(World, Squad, 14.9), 0);
	TestEqual(TEXT("**CONTROL: and the target is untouched**"), HealthOf(Player), InsideBefore, 0.01f);
	TestEqual(TEXT("**at 2.0 s each Archer lands one blow on the target inside the circle**"),
			  LandAt(World, Squad, 15.0), 2);
	for (const ACataclysmArcherCharacter* Archer : Squad.Archers)
	{
		TestEqual(TEXT("**each blow 1.5 of that Archer's hits**"), Archer->LastVolleyBlowDamage,
				  AttackDamageOf(Archer) * Orders_t::VolleyArcherHits, 0.01f);
		TestTrue(TEXT("CONTROL: of a hit that is not nothing"), Archer->LastVolleyBlowDamage > 0.0f);
		TestFalse(TEXT("and it no longer draws one"), Archer->DrawsAVolley());
	}
	TestTrue(TEXT("**the target inside loses health**"), HealthOf(Player) < InsideBefore);
	TestEqual(TEXT("**CONTROL: the target 4.5 m away does not**"), HealthOf(Outside), OutsideBefore, 0.01f);
	TestEqual(TEXT("CONTROL: it lands once"), LandAt(World, Squad, 15.5), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersWhereDrawn,
	"Cataclysm.WarOrders.TheVolleyLandsWhereItsCircleWasDrawnNotWhereTheTargetWent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersWhereDrawn::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Later = SpawnTarget(World, FVector(600.0f, 150.0f, 100.0f));
	if (!TestNotNull(TEXT("set-up: a second target inside the circle"), Later))
	{
		return false;
	}
	const float LeftBefore = HealthOf(Player);
	const float LaterBefore = HealthOf(Later);
	Player->SetActorLocation(FVector(600.0f, -500.0f, 100.0f));
	TestEqual(TEXT("**the blows land on the one now inside the circle**"), LandAt(World, Squad, 15.0), 2);
	TestTrue(TEXT("**which loses health**"), HealthOf(Later) < LaterBefore);
	TestEqual(TEXT("**CONTROL: the target that walked 5 m out of it is untouched**"), HealthOf(Player), LeftBefore,
			  0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersAnArcherKilled,
	"Cataclysm.WarOrders.AnArcherKilledDuringTheWarningAddsNothingAndASquadWithNoArcherCallsNoVolley",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersAnArcherKilled::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	World->TimeSeconds = 14.0;
	Kill(Player, Squad.Archers[0]);
	TestEqual(TEXT("**one Archer of two killed during the warning: one blow lands**"), LandAt(World, Squad, 15.0), 1);
	TestEqual(TEXT("**CONTROL: the living Archer's**"), Squad.Archers[1]->LastVolleyBlows, 1);

	AskEveryStep(World, Squad, Player, 15.25, 21.0);
	TestEqual(TEXT("**CONTROL: with one Archer alive the next order is called**"), Squad.Leader->OrdersCalled, 2);
	LandAt(World, Squad, 23.0);
	World->TimeSeconds = 24.0;
	Kill(Player, Squad.Archers[1]);
	AskEveryStep(World, Squad, Player, 24.0, 29.0);
	TestEqual(TEXT("**with no Archer alive no order is called**"), Squad.Leader->OrdersCalled, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheLeaderKilled,
	"Cataclysm.WarOrders.AVolleyMarkedBeforeTheLeaderDiesStillLandsAndNoFurtherOrderIsCalled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheLeaderKilled::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	World->TimeSeconds = 14.0;
	Kill(Player, Squad.Leader);
	TestTrue(TEXT("set-up: the leader is dead"), UCataclysmSkillEffects::IsDead(Squad.Leader));
	TestEqual(TEXT("**the Volley still lands: one blow from each Archer**"), LandAt(World, Squad, 15.0), 2);
	AskEveryStep(World, Squad, Player, 15.25, 30.0);
	TestEqual(TEXT("**no further order is called**"), Squad.Leader->OrdersCalled, 1);
	for (const ACataclysmArcherCharacter* Archer : Squad.Archers)
	{
		TestTrue(TEXT("**CONTROL: and no Archer draws another**"), Archer->VolleyLandsAtSeconds < 0.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheArchersHold,
	"Cataclysm.WarOrders.AnArcherDrawingTheVolleyFiresNoOrdinaryArrowUntilItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheArchersHold::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	ACataclysmArcherCharacter* Archer = Squad.Archers[0];
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Archer->GetController());
	if (!TestNotNull(TEXT("set-up: its brain"), Brain))
	{
		return false;
	}
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1)
		|| !TestTrue(TEXT("set-up: it sees the target"), Brain->ChooseTarget() == Player))
	{
		return false;
	}
	World->TimeSeconds = 14.0;
	const ECataclysmBrainAction During = Brain->Think();
	TestTrue(*FString::Printf(TEXT("**during the warning it keeps or walks to its place and starts no attack (%d)**"),
							  static_cast<int32>(During)),
			 During == ECataclysmBrainAction::HoldingItsPlace || During == ECataclysmBrainAction::WalkingToItsPlace);
	LandAt(World, Squad, 15.0);
	World->TimeSeconds = 15.25;
	const ECataclysmBrainAction After = Brain->Think();
	TestTrue(*FString::Printf(TEXT("**CONTROL: once it has landed it shoots again (%d)**"), static_cast<int32>(After)),
			 After == ECataclysmBrainAction::Attacking || After == ECataclysmBrainAction::WindingUp);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheChampion,
	"Cataclysm.WarOrders.TheBossFloorsChampionCallsNoOrderAndItsGuardsOwnLeaderDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheChampion::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	ACataclysmCenturionCharacter* Champion = SpawnAt<ACataclysmCenturionCharacter>(World, FVector(-600.0f, 0.0f, 100.0f));
	if (!TestNotNull(TEXT("set-up: the Champion"), Champion))
	{
		return false;
	}
	Champion->RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Champion->PackGroup = 7;
	FVector Place;
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	World->TimeSeconds = 13.0;
	Champion->FormationPlaceFor(Player, Place);
	TestEqual(TEXT("**the Champion, a boss, calls no order**"), Champion->OrdersCalled, 0);
	TestFalse(TEXT("**and draws no circle**"), Champion->LastVolleyMarker.IsValid());
	TestEqual(TEXT("**CONTROL: its guard's own leader calls one**"), Squad.Leader->OrdersCalled, 1);
	return true;
}

#undef CATACLYSM_WAR_ORDERS_SET_UP

#endif // WITH_AUTOMATION_TESTS
