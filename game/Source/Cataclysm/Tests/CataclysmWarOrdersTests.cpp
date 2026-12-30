// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTaunt.h"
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
#include "Character/CataclysmPsykerCharacter.h"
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
			// ITS HIT, for the Advance (slice S4b), as the Archers' below.
			if (Squad.Shields.Last())
			{
				Squad.Shields.Last()->SetAttackDamage(50.0f);
			}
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
		TestEqual(TEXT("**of 4 m**"), Circle->RadiusCm, FCataclysmWarOrderRules::VolleyRadiusCm, 0.01f);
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
				  AttackDamageOf(Archer) * FCataclysmWarOrderRules::VolleyArcherHits, 0.01f);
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

	// SINCE SLICE S4b THE LEADER CALLS ADVANCE AND HOLD THE LINE IN TURN WITH THE VOLLEY, so a squad with no Archer
	// still calls orders: what it cannot call is a Volley. The next Volley comes within three orders.
	double At = 15.25;
	for (; At <= 45.0 && Squad.Leader->VolleysCalled < 2; At += FCataclysmWarFormationRules::StepEverySeconds)
	{
		AskAt(World, Squad, Player, At);
	}
	TestEqual(TEXT("**CONTROL: with one Archer alive a Volley is called again**"), Squad.Leader->VolleysCalled, 2);
	LandAt(World, Squad, At + 2.0);
	World->TimeSeconds = At + 2.5;
	Kill(Player, Squad.Archers[1]);
	const int32 OrdersBefore = Squad.Leader->OrdersCalled;
	AskEveryStep(World, Squad, Player, At + 2.5, At + 26.0);
	TestEqual(TEXT("**with no Archer alive no Volley is called**"), Squad.Leader->VolleysCalled, 2);
	TestEqual(TEXT("**CONTROL: and the leader still calls its other orders, one every 8 s**"),
			  Squad.Leader->OrdersCalled, OrdersBefore + 3);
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

// ---- Slice S4b: Hold the line and Advance, in turn with the Volley -------------------------------------------------

namespace CataclysmWarOrdersTest
{
	FVector2D FacingOf(const ACataclysmWarCreatureCharacter* Leader)
	{
		return FCataclysmWarFormationRules::Rotate(FVector2D(1.0, 0.0), Leader->FormationYawDegrees);
	}

	/** Puts `Target` `AheadCm` in front of the squad's line, `AcrossCm` to its side; behind it for a negative ahead. */
	void PutTarget(AActor* Target, const ACataclysmWarCreatureCharacter* Leader, double AheadCm, double AcrossCm = 0.0)
	{
		const FVector2D Facing = FacingOf(Leader);
		const FVector2D Across(-Facing.Y, Facing.X);
		const FVector2D At = Leader->FormationAnchor + Facing * AheadCm + Across * AcrossCm;
		Target->SetActorLocation(FVector(At, 100.0));
	}

	/** Forms the squad at 10 s, calls its Volley at 13 s, and puts the target where the 21 s order will see it. */
	void UpToTheSecondOrder(UWorld* World, const FSquad& Squad, AActor* Target, double AheadCm)
	{
		AskEveryStep(World, Squad, Target, 10.0, 20.75);
		PutTarget(Target, Squad.Leader, AheadCm);
		AskAt(World, Squad, Target, 21.0);
	}

	/** Every Shieldbearer asked to land the line's Advance at `At`; how many targets they struck in all. */
	int32 LandAdvanceAt(UWorld* World, const FSquad& Squad, double At)
	{
		World->TimeSeconds = At;
		int32 Struck = 0;
		for (ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
		{
			Struck += Shield->LandAdvanceIfDue();
		}
		return Struck;
	}

	void EndHoldsAt(UWorld* World, const FSquad& Squad, double At)
	{
		World->TimeSeconds = At;
		for (ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
		{
			Shield->EndHoldIfDue();
		}
	}

	float ResistanceOf(const AActor* Creature)
	{
		const UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Own ? Own->GetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute())
				   : -1.0f;
	}

	void SetResistance(AActor* Creature, float Percent)
	{
		if (UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			Own->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), Percent);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheRotation,
	"Cataclysm.WarOrders.TheLeaderCallsVolleyThenAdvanceThenHoldAndPassesOverAnOrderThatCannotAct",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheRotation::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, 150.0);
	TestEqual(TEXT("**the first order, at 13 s, is a Volley**"), Squad.Leader->VolleysCalled, 1);
	TestEqual(TEXT("**the second, at 21 s with the target 1.5 m in front of the line, an Advance**"),
			  Squad.Leader->AdvancesCalled, 1);
	TestEqual(TEXT("CONTROL: no hold yet"), Squad.Leader->HoldsCalled, 0);
	AskEveryStep(World, Squad, Player, 21.25, 29.0);
	TestEqual(TEXT("**the third, at 29 s, Hold the line**"), Squad.Leader->HoldsCalled, 1);
	AskEveryStep(World, Squad, Player, 29.25, 36.75);
	PutTarget(Player, Squad.Leader, 150.0);
	AskAt(World, Squad, Player, 37.0);
	TestEqual(TEXT("**the fourth, at 37 s, a Volley again**"), Squad.Leader->VolleysCalled, 2);
	AskEveryStep(World, Squad, Player, 37.25, 44.75);
	PutTarget(Player, Squad.Leader, -300.0);
	AskAt(World, Squad, Player, 45.0);
	TestEqual(TEXT("**CONTROL: at 45 s with the target behind the line, no Advance**"), Squad.Leader->AdvancesCalled,
			  1);
	TestEqual(TEXT("**and Hold the line is called in its place at the same call**"), Squad.Leader->HoldsCalled, 2);
	TestEqual(TEXT("five orders in all"), Squad.Leader->OrdersCalled, 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheHoldRefuses,
	"Cataclysm.WarOrders.HoldTheLineMakesEveryShieldbearerRefuseAStunAndAShoveFor4Seconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheHoldRefuses::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, -300.0);
	if (!TestEqual(TEXT("set-up: Hold the line is called at 21 s"), Squad.Leader->HoldsCalled, 1))
	{
		return false;
	}
	for (ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
	{
		World->TimeSeconds = 22.0;
		TestTrue(TEXT("it holds the line"), Shield->HoldsTheLine());
		TestFalse(TEXT("**a stun is refused while it holds**"),
				  UCataclysmSkillEffects::ApplyStun(Player, Shield, 1.0f, 0.0f, /*bStunIsDesigned=*/true));
		const FVector Before = Shield->GetActorLocation();
		TestFalse(TEXT("**a shove is refused while it holds**"),
				  UCataclysmSkillEffects::ApplyKnockbackFrom(Player, Shield, Before - FVector(100.0, 0.0, 0.0),
															 200.0f));
		TestTrue(TEXT("and it is not moved"), FVector::Dist2D(Shield->GetActorLocation(), Before) < 1.0);
	}
	EndHoldsAt(World, Squad, 24.9);
	TestTrue(TEXT("**CONTROL: it still holds at 3.9 s**"), Squad.Shields[0]->HoldsTheLine());
	EndHoldsAt(World, Squad, 25.0);
	for (ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
	{
		TestFalse(TEXT("**the hold ends at 4 s**"), Shield->HoldsTheLine());
		const FVector Before = Shield->GetActorLocation();
		TestTrue(TEXT("**CONTROL: after it a shove lands**"),
				 UCataclysmSkillEffects::ApplyKnockbackFrom(Player, Shield, Before - FVector(100.0, 0.0, 0.0),
															200.0f));
		TestTrue(TEXT("**CONTROL: and a stun lands**"),
				 UCataclysmSkillEffects::ApplyStun(Player, Shield, 1.0f, 0.0f, /*bStunIsDesigned=*/true));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheHoldPutsBack,
	"Cataclysm.WarOrders.HoldTheLinePutsBackEachShieldbearersOwnResistanceAndAnUnyieldingOneKeeps100",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheHoldPutsBack::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	SetResistance(Squad.Shields[0], 30.0f);
	SetResistance(Squad.Shields[1], 100.0f);
	UpToTheSecondOrder(World, Squad, Player, -300.0);
	if (!TestEqual(TEXT("set-up: Hold the line is called at 21 s"), Squad.Leader->HoldsCalled, 1))
	{
		return false;
	}
	TestEqual(TEXT("**while it holds, the one at 30 is at 100**"), ResistanceOf(Squad.Shields[0]),
			  FCataclysmWarOrderRules::HoldCrowdControlResistance, 0.01f);
	TestEqual(TEXT("**and the one at 0 is at 100**"), ResistanceOf(Squad.Shields[2]),
			  FCataclysmWarOrderRules::HoldCrowdControlResistance, 0.01f);
	EndHoldsAt(World, Squad, 25.0);
	TestEqual(TEXT("**after it, the one at 30 is at 30 again**"), ResistanceOf(Squad.Shields[0]), 30.0f, 0.01f);
	TestEqual(TEXT("**the one at 0 is at 0 again**"), ResistanceOf(Squad.Shields[2]), 0.0f, 0.01f);
	TestEqual(TEXT("**CONTROL: the Unyielding one keeps its 100**"), ResistanceOf(Squad.Shields[1]), 100.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheHoldIsSeen,
	"Cataclysm.WarOrders.HoldTheLineDrawsARingRoundEachShieldbearerAndAsksForItsHelmetClip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheHoldIsSeen::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, -300.0);
	if (!TestEqual(TEXT("set-up: Hold the line is called at 21 s"), Squad.Leader->HoldsCalled, 1))
	{
		return false;
	}
	for (const ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
	{
		const ACataclysmTelegraphMarker* Ring = Shield->HoldRing.Get();
		if (TestNotNull(TEXT("**a ring is drawn round each Shieldbearer**"), Ring))
		{
			TestTrue(TEXT("**round it**"), FVector::Dist2D(Ring->GetActorLocation(), Shield->GetActorLocation()) < 1.0);
		}
		TestEqual(TEXT("**and it asks for its helmet clip as the hold begins**"), Shield->HoldClipAskedAtSeconds, 21.0f,
				  0.001f);
	}
	TestTrue(TEXT("**CONTROL: the Gunner asks for no helmet clip**"), Squad.Gunner->HoldClipAskedAtSeconds < 0.0f);
	EndHoldsAt(World, Squad, 25.0);
	TestFalse(TEXT("**the ring is taken away when the hold ends**"), Squad.Shields[0]->HoldRing.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheLane,
	"Cataclysm.WarOrders.TheAdvanceDrawsALane5MWideAnd3MDeepInFrontOfTheShields",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheLane::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, 150.0);
	if (!TestEqual(TEXT("set-up: an Advance is called at 21 s"), Squad.Leader->AdvancesCalled, 1))
	{
		return false;
	}
	const ACataclysmTelegraphMarker* Lane = Squad.Leader->LastAdvanceMarker.Get();
	if (TestNotNull(TEXT("**a lane is drawn**"), Lane))
	{
		TestEqual(TEXT("**5 m wide for three Shieldbearers: half of it either side**"), Lane->RadiusCm, 250.0f, 0.5f);
		TestEqual(TEXT("**3 m deep**"), Lane->LengthCm, FCataclysmWarOrderRules::AdvanceDepthCm, 0.5f);
	}
	TestTrue(TEXT("**from the shield line**"),
			 Squad.Leader->LastAdvanceLineAt.Equals(Squad.Leader->FormationAnchor, 0.5));
	for (const ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
	{
		TestEqual(TEXT("**each Shieldbearer asks for its Advance clip**"), Shield->OrderClipAskedAtSeconds, 21.0f,
				  0.001f);
		TestEqual(TEXT("and is to land it 1.0 s later"), Shield->AdvanceLandsAtSeconds, 22.0, 0.001);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersThePush,
	"Cataclysm.WarOrders.TheAdvancePushesWhatIsInItsLane4MAwayFromTheLineAfter1SecondAndStrikesItOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersThePush::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, 150.0);
	if (!TestEqual(TEXT("set-up: an Advance is called at 21 s"), Squad.Leader->AdvancesCalled, 1))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Outside = SpawnTarget(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a second target"), Outside))
	{
		return false;
	}
	// 2.75 M TO THE SIDE: 25 cm outside the lane's 2.5 m half width, and within the 2.91 m the landing searches round the
	// lane's middle, so only the lane's sideways bound keeps it out.
	PutTarget(Outside, Squad.Leader, 150.0, 275.0);
	const FVector2D Facing = FacingOf(Squad.Leader);
	const FVector Before = Player->GetActorLocation();
	const FVector OutsideBefore = Outside->GetActorLocation();
	const float HealthBefore = HealthOf(Player);

	TestEqual(TEXT("**CONTROL: nothing lands at 0.9 s**"), LandAdvanceAt(World, Squad, 21.9), 0);
	TestTrue(TEXT("**CONTROL: and the target is where it was**"),
			 FVector::Dist2D(Player->GetActorLocation(), Before) < 1.0);
	TestEqual(TEXT("**at 1.0 s the line strikes the target in its lane once, not once per Shieldbearer**"),
			  LandAdvanceAt(World, Squad, 22.0), 1);
	const double Pushed = FVector2D::DotProduct(FVector2D(Player->GetActorLocation() - Before), Facing);
	TestTrue(*FString::Printf(TEXT("**and pushes it about 4 m straight away from the line (%.0f cm)**"), Pushed),
			 Pushed > 350.0 && Pushed < 450.0);
	TestTrue(TEXT("**it loses health**"), HealthOf(Player) < HealthBefore);
	TestEqual(TEXT("**the blow is 1.0 of a Shieldbearer's hit**"), Squad.Shields[0]->LastAdvanceBlowDamage,
			  50.0f * FCataclysmWarOrderRules::AdvanceShieldbearerHits, 0.01f);
	TestTrue(TEXT("**CONTROL: the target 2.75 m to the side, just outside the lane, is not moved**"),
			 FVector::Dist2D(Outside->GetActorLocation(), OutsideBefore) < 1.0);
	TestEqual(TEXT("CONTROL: it lands once"), LandAdvanceAt(World, Squad, 22.5), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheImmune,
	"Cataclysm.WarOrders.ATargetThatCannotBeMovedIsStruckByTheAdvanceAndNotPushed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheImmune::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	SetResistance(Player, 100.0f);
	UpToTheSecondOrder(World, Squad, Player, 150.0);
	if (!TestEqual(TEXT("set-up: an Advance is called at 21 s"), Squad.Leader->AdvancesCalled, 1))
	{
		return false;
	}
	const FVector Before = Player->GetActorLocation();
	const float HealthBefore = HealthOf(Player);
	TestEqual(TEXT("**a target with crowd control resistance 100 is struck**"), LandAdvanceAt(World, Squad, 22.0), 1);
	TestTrue(TEXT("**and loses health**"), HealthOf(Player) < HealthBefore);
	TestTrue(TEXT("**and is not moved**"), FVector::Dist2D(Player->GetActorLocation(), Before) < 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheStep,
	"Cataclysm.WarOrders.TheAdvanceStepsTheFormationsCentrePoint2MForward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheStep::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, 150.0);
	if (!TestEqual(TEXT("set-up: an Advance is called at 21 s"), Squad.Leader->AdvancesCalled, 1))
	{
		return false;
	}
	const FVector2D Facing = FacingOf(Squad.Leader);
	const FVector2D Before = Squad.Leader->FormationAnchor;
	TestTrue(TEXT("CONTROL: it has not stepped before it lands"),
			 Squad.Leader->FormationAnchor.Equals(Before, 0.01));
	LandAdvanceAt(World, Squad, 22.0);
	const FVector2D Moved = Squad.Leader->FormationAnchor - Before;
	TestEqual(TEXT("**the centre point steps 2 m forward**"), FVector2D::DotProduct(Moved, Facing),
			  static_cast<double>(FCataclysmWarOrderRules::AdvanceStepCm), 0.5);
	TestEqual(TEXT("**and not to the side**"), FVector2D::CrossProduct(Facing, Moved), 0.0, 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheAdvanceOutlivesTheLeader,
	"Cataclysm.WarOrders.AnAdvanceMarkedBeforeTheLeaderDiesStillLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheAdvanceOutlivesTheLeader::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, 150.0);
	if (!TestEqual(TEXT("set-up: an Advance is called at 21 s"), Squad.Leader->AdvancesCalled, 1))
	{
		return false;
	}
	const FVector Before = Player->GetActorLocation();
	World->TimeSeconds = 21.5;
	Kill(Player, Squad.Leader);
	TestTrue(TEXT("set-up: the leader is dead"), UCataclysmSkillEffects::IsDead(Squad.Leader));
	TestEqual(TEXT("**the Advance still lands**"), LandAdvanceAt(World, Squad, 22.0), 1);
	const double Pushed = FVector2D::DotProduct(FVector2D(Player->GetActorLocation() - Before), FacingOf(Squad.Leader));
	TestTrue(*FString::Printf(TEXT("**and pushes the target about 4 m away from the line (%.0f cm)**"), Pushed),
			 Pushed > 350.0 && Pushed < 450.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheHoldOutlivesTheLeader,
	"Cataclysm.WarOrders.AHoldStillEndsOn4SecondsAfterTheLeaderDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheHoldOutlivesTheLeader::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	UpToTheSecondOrder(World, Squad, Player, -300.0);
	if (!TestEqual(TEXT("set-up: Hold the line is called at 21 s"), Squad.Leader->HoldsCalled, 1))
	{
		return false;
	}
	World->TimeSeconds = 22.0;
	Kill(Player, Squad.Leader);
	EndHoldsAt(World, Squad, 24.9);
	TestTrue(TEXT("**CONTROL: the line still holds at 3.9 s after its leader died**"),
			 Squad.Shields[0]->HoldsTheLine());
	EndHoldsAt(World, Squad, 25.0);
	for (const ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
	{
		TestFalse(TEXT("**its hold ends at 4 s**"), Shield->HoldsTheLine());
		TestEqual(TEXT("**and its resistance is put back**"), ResistanceOf(Shield), 0.0f, 0.01f);
	}
	return true;
}

// ---- Slice S4c: Focus, last in the rotation --------------------------------------------------------------------------

namespace CataclysmWarOrdersTest
{
	/** Asks every step from `From` until `Done` answers true or `Limit` passes; the time it answered true, or -1. */
	double StepUntil(UWorld* World, const FSquad& Squad, const AActor* Target, double From, TFunctionRef<bool()> Done,
					 double Limit = 70.0)
	{
		for (double At = From; At <= Limit + 1.0e-6; At += FCataclysmWarFormationRules::StepEverySeconds)
		{
			AskAt(World, Squad, Target, At);
			if (Done())
			{
				return At;
			}
		}
		return -1.0;
	}

	/** A thrall of `Player`'s: a creature on the players' side that `Player` owns, `AheadCm` and `AcrossCm` from the line. */
	ACataclysmEnemyCharacter* SpawnThrall(UWorld* World, AActor* Player, const ACataclysmWarCreatureCharacter* Leader,
										  double AheadCm, double AcrossCm)
	{
		ACataclysmEnemyCharacter* Thrall = SpawnTarget(World, FVector::ZeroVector);
		if (Thrall)
		{
			Thrall->SetOwner(Player);
			PutTarget(Thrall, Leader, AheadCm, AcrossCm);
		}
		return Thrall;
	}

	/** The squad's ranged members: its Archers and its Gunner. */
	TArray<ACataclysmWarCreatureCharacter*> RangedOf(const FSquad& Squad)
	{
		TArray<ACataclysmWarCreatureCharacter*> Out;
		for (ACataclysmArcherCharacter* Archer : Squad.Archers)
		{
			Out.Add(Archer);
		}
		Out.Add(Squad.Gunner);
		return Out;
	}

	AActor* ChoiceOf(const ACataclysmWarCreatureCharacter* Creature)
	{
		const ACataclysmEnemyController* Brain =
			Creature ? Cast<ACataclysmEnemyController>(Creature->GetController()) : nullptr;
		return Brain ? Brain->ChooseTarget() : nullptr;
	}
}

// Forms the squad, steps until its first Hold the line, puts a thrall where the test says, and steps until the next
// order. Names `HeldAt`, `Thrall` and `FocusAt` (-1 when no Focus was called).
#define CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(AheadCm, AcrossCm)                                                           \
	CATACLYSM_WAR_ORDERS_SET_UP();                                                                                   \
	const double HeldAt = StepUntil(World, Squad, Player, 10.0, [&Squad]() { return Squad.Leader->HoldsCalled > 0; }); \
	if (!TestTrue(TEXT("set-up: Hold the line is called"), HeldAt > 0.0))                                           \
	{                                                                                                                \
		return false;                                                                                                \
	}                                                                                                                \
	ACataclysmEnemyCharacter* Thrall = SpawnThrall(World, Player, Squad.Leader, AheadCm, AcrossCm);                  \
	if (!TestNotNull(TEXT("set-up: a thrall"), Thrall))                                                              \
	{                                                                                                                \
		return false;                                                                                                \
	}                                                                                                                \
	const int32 OrdersBeforeFocus = Squad.Leader->OrdersCalled;                                                      \
	const double FocusAt = StepUntil(World, Squad, Player, HeldAt + FCataclysmWarFormationRules::StepEverySeconds,  \
									 [&Squad, OrdersBeforeFocus]() { return Squad.Leader->OrdersCalled > OrdersBeforeFocus; });

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheFocus,
	"Cataclysm.WarOrders.FocusSendsEveryArcherAndTheGunnerOntoTheMinionTheOrderAfterHoldTheLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheFocus::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(150.0, 600.0);
	TestTrue(TEXT("set-up: the next order is called"), FocusAt > 0.0);
	TestEqual(TEXT("**the order after Hold the line, with a minion 6.2 m from the line's centre, is a Focus**"),
			  Squad.Leader->FocusesCalled, 1);
	TestTrue(TEXT("**on the thrall**"), Squad.Leader->LastFocusTarget.Get() == Thrall);
	TestEqual(TEXT("**the leader asks for its order clip as it calls it**"), Squad.Leader->OrderClipAskedAtSeconds,
			  static_cast<float>(FocusAt), 0.001f);
	for (const ACataclysmWarCreatureCharacter* Ranged : RangedOf(Squad))
	{
		TestTrue(*FString::Printf(TEXT("**%s chooses the thrall**"), *GetNameSafe(Ranged)), ChoiceOf(Ranged) == Thrall);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersOnlyTheRanged,
	"Cataclysm.WarOrders.TheShieldbearersLegionariesAndDiverDoNotObeyAFocus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersOnlyTheRanged::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	const double HeldAt = StepUntil(World, Squad, Player, 10.0, [&Squad]() { return Squad.Leader->HoldsCalled > 0; });
	ACataclysmEnemyCharacter* Thrall = SpawnThrall(World, Player, Squad.Leader, 150.0, 600.0);
	if (!TestTrue(TEXT("set-up: Hold the line is called"), HeldAt > 0.0) || !TestNotNull(TEXT("set-up: a thrall"), Thrall))
	{
		return false;
	}
	TArray<ACataclysmWarCreatureCharacter*> Melee;
	Melee.Append(Squad.Shields);
	Melee.Append(Squad.Legionaries);
	Melee.Add(Squad.Diver);
	TArray<AActor*> Before;
	for (const ACataclysmWarCreatureCharacter* Member : Melee)
	{
		Before.Add(ChoiceOf(Member));
	}
	StepUntil(World, Squad, Player, HeldAt + FCataclysmWarFormationRules::StepEverySeconds,
			  [&Squad]() { return Squad.Leader->FocusesCalled > 0; });
	if (!TestEqual(TEXT("set-up: a Focus is called"), Squad.Leader->FocusesCalled, 1))
	{
		return false;
	}
	for (int32 Index = 0; Index < Melee.Num(); ++Index)
	{
		TestTrue(*FString::Printf(TEXT("**%s has no Focus**"), *GetNameSafe(Melee[Index])),
				 Melee[Index]->FocusedTarget() == nullptr);
		TestTrue(*FString::Printf(TEXT("**%s chooses what it chose before**"), *GetNameSafe(Melee[Index])),
				 ChoiceOf(Melee[Index]) == Before[Index]);
	}
	TestTrue(TEXT("**CONTROL: an Archer has it**"), Squad.Archers[0]->FocusedTarget() == Thrall);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheNearest,
	"Cataclysm.WarOrders.FocusChoosesTheMinionNearestTheFormationsCentreAndNotTheOneNearestItsLeader",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheNearest::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	const double HeldAt = StepUntil(World, Squad, Player, 10.0, [&Squad]() { return Squad.Leader->HoldsCalled > 0; });
	ACataclysmEnemyCharacter* Near = SpawnThrall(World, Player, Squad.Leader, 150.0, 600.0);
	ACataclysmEnemyCharacter* ByTheLeader = SpawnThrall(World, Player, Squad.Leader, -700.0, 0.0);
	if (!TestTrue(TEXT("set-up: Hold the line is called"), HeldAt > 0.0) || !TestNotNull(TEXT("set-up: thrall one"), Near)
		|| !TestNotNull(TEXT("set-up: thrall two"), ByTheLeader))
	{
		return false;
	}
	const FVector2D Centre = Squad.Leader->FormationAnchor;
	const FVector2D LeaderAt(Squad.Leader->GetActorLocation());
	TestTrue(TEXT("CONTROL: the first is nearer the centre point"),
			 FVector2D::Distance(FVector2D(Near->GetActorLocation()), Centre)
				 < FVector2D::Distance(FVector2D(ByTheLeader->GetActorLocation()), Centre));
	TestTrue(TEXT("CONTROL: and the second nearer the leader, so the two rules disagree"),
			 FVector2D::Distance(FVector2D(ByTheLeader->GetActorLocation()), LeaderAt)
				 < FVector2D::Distance(FVector2D(Near->GetActorLocation()), LeaderAt));
	StepUntil(World, Squad, Player, HeldAt + FCataclysmWarFormationRules::StepEverySeconds,
			  [&Squad]() { return Squad.Leader->FocusesCalled > 0; });
	TestTrue(TEXT("**the Focus is on the one nearer the formation's centre point**"),
			 Squad.Leader->LastFocusTarget.Get() == Near);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTooFar,
	"Cataclysm.WarOrders.FocusIsPassedOverForAMinion15MFromTheLineAndTheNextOrderIsAVolley",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTooFar::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(0.0, 1500.0);
	TestTrue(TEXT("**CONTROL: an order is still called at that call**"), FocusAt > 0.0);
	TestEqual(TEXT("**no Focus is called on a minion 15 m from the line's centre**"), Squad.Leader->FocusesCalled, 0);
	TestEqual(TEXT("**the Volley is called in its place**"), Squad.Leader->VolleysCalled, 2);
	TestTrue(TEXT("and no Archer has a Focus"), Squad.Archers[0]->FocusedTarget() == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersSixSeconds,
	"Cataclysm.WarOrders.AFocusLasts6Seconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersSixSeconds::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(150.0, 600.0);
	if (!TestEqual(TEXT("set-up: a Focus is called"), Squad.Leader->FocusesCalled, 1))
	{
		return false;
	}
	World->TimeSeconds = FocusAt + 5.9;
	TestTrue(TEXT("**CONTROL: at 5.9 s the Gunner still has it**"), Squad.Gunner->FocusedTarget() == Thrall);
	TestTrue(TEXT("**and chooses it**"), ChoiceOf(Squad.Gunner) == Thrall);
	World->TimeSeconds = FocusAt + 6.0;
	TestTrue(TEXT("**at 6 s the Focus has ended**"), Squad.Gunner->FocusedTarget() == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheMinionDies,
	"Cataclysm.WarOrders.AFocusEndsAtOnceWhenItsMinionDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheMinionDies::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(150.0, 600.0);
	if (!TestEqual(TEXT("set-up: a Focus is called"), Squad.Leader->FocusesCalled, 1))
	{
		return false;
	}
	World->TimeSeconds = FocusAt + 2.0;
	TestTrue(TEXT("CONTROL: at 2 s an Archer chooses the thrall"), ChoiceOf(Squad.Archers[0]) == Thrall);
	Kill(Player, Thrall);
	TestTrue(TEXT("set-up: the thrall is dead"), UCataclysmSkillEffects::IsDead(Thrall));
	TestTrue(TEXT("**its Focus has ended at once**"), Squad.Archers[0]->FocusedTarget() == nullptr);
	TestTrue(TEXT("**and it chooses something else**"), ChoiceOf(Squad.Archers[0]) != Thrall);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheTaunt,
	"Cataclysm.WarOrders.ATauntOutranksAFocus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheTaunt::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(150.0, 600.0);
	if (!TestEqual(TEXT("set-up: a Focus is called"), Squad.Leader->FocusesCalled, 1))
	{
		return false;
	}
	World->TimeSeconds = FocusAt + 1.0;
	if (!TestTrue(TEXT("set-up: the taunt lands"), UCataclysmTaunt::ApplyTaunt(Player, Squad.Archers[0], 3.0f)))
	{
		return false;
	}
	TestTrue(TEXT("**the taunted Archer chooses its taunter over its Focus**"), ChoiceOf(Squad.Archers[0]) == Player);
	TestTrue(TEXT("**CONTROL: the other Archer chooses the focused thrall**"), ChoiceOf(Squad.Archers[1]) == Thrall);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheRedRing,
	"Cataclysm.WarOrders.AFocusDrawsARedRingThatFollowsItsMinionAndGoesWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheRedRing::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(150.0, 600.0);
	if (!TestEqual(TEXT("set-up: a Focus is called"), Squad.Leader->FocusesCalled, 1))
	{
		return false;
	}
	ACataclysmTelegraphMarker* Ring = Squad.Leader->LastFocusRing.Get();
	if (!TestNotNull(TEXT("**a ring is drawn**"), Ring))
	{
		return false;
	}
	TestTrue(TEXT("**round the thrall**"), FVector::Dist2D(Ring->GetActorLocation(), Thrall->GetActorLocation()) < 1.0);
	TestEqual(TEXT("**1 m across its radius**"), Ring->RadiusCm, ACataclysmTelegraphMarker::SmallestUsefulRadiusCm, 0.01f);
	TestEqual(TEXT("**in the telegraph's red**"), Ring->AuraColourHex,
			  FString(ACataclysmTelegraphMarker::DesignedRingHex));
	TestNotEqual(TEXT("CONTROL: which is not the hold's colour"), Ring->AuraColourHex,
				 FString(ACataclysmPsykerCharacter::PsychicPressureRingColourHex));
	Thrall->SetActorLocation(Thrall->GetActorLocation() + FVector(200.0, 0.0, 0.0));
	World->TimeSeconds = FocusAt + 1.0;
	Squad.Archers[0]->EndFocusIfDue();
	TestTrue(TEXT("**it follows the thrall**"), FVector::Dist2D(Ring->GetActorLocation(), Thrall->GetActorLocation()) < 1.0);
	World->TimeSeconds = FocusAt + 6.0;
	for (ACataclysmWarCreatureCharacter* Ranged : RangedOf(Squad))
	{
		Ranged->EndFocusIfDue();
	}
	TestFalse(TEXT("**and is taken away when the Focus ends**"), IsValid(Ring));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheFormationHolds,
	"Cataclysm.WarOrders.AFocusedArcherAskingItsPlaceLeavesTheSquadFormedOnItsLeadersTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheFormationHolds::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_UP_TO_FOCUS(150.0, 600.0);
	if (!TestEqual(TEXT("set-up: a Focus is called"), Squad.Leader->FocusesCalled, 1))
	{
		return false;
	}
	const double NextOrder = Squad.Leader->NextOrderAtSeconds;
	World->TimeSeconds = FocusAt + 0.5;
	FVector Place;
	TestTrue(TEXT("**the focused Archer still has a place**"), Squad.Archers[0]->FormationPlaceFor(Thrall, Place));
	TestTrue(TEXT("**the squad stays formed on the leader's target**"), Squad.Leader->FormationTarget.Get() == Player);
	TestEqual(TEXT("**and its order clock is not restarted**"), Squad.Leader->NextOrderAtSeconds, NextOrder, 0.001);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheChampionsFocus,
	"Cataclysm.WarOrders.TheBossFloorsChampionCallsNoFocusAndItsGuardsOwnLeaderDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheChampionsFocus::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	ACataclysmCenturionCharacter* Champion = SpawnAt<ACataclysmCenturionCharacter>(World, FVector(-600.0f, 0.0f, 100.0f));
	if (!TestNotNull(TEXT("set-up: the Champion"), Champion))
	{
		return false;
	}
	Champion->RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Champion->PackGroup = 7;
	const double HeldAt = StepUntil(World, Squad, Player, 10.0, [&Squad]() { return Squad.Leader->HoldsCalled > 0; });
	ACataclysmEnemyCharacter* Thrall = SpawnThrall(World, Player, Squad.Leader, 150.0, 600.0);
	if (!TestTrue(TEXT("set-up: Hold the line is called"), HeldAt > 0.0) || !TestNotNull(TEXT("set-up: a thrall"), Thrall))
	{
		return false;
	}
	FVector Place;
	for (double At = HeldAt + FCataclysmWarFormationRules::StepEverySeconds; At <= 70.0 && Squad.Leader->FocusesCalled == 0;
		 At += FCataclysmWarFormationRules::StepEverySeconds)
	{
		AskAt(World, Squad, Player, At);
		Champion->FormationPlaceFor(Player, Place);
	}
	TestEqual(TEXT("**CONTROL: its guard's own leader calls a Focus**"), Squad.Leader->FocusesCalled, 1);
	TestEqual(TEXT("**the Champion, a boss, calls none**"), Champion->FocusesCalled, 0);
	TestTrue(TEXT("**and has no Focus of its own**"), Champion->FocusedTarget() == nullptr);
	return true;
}

// ---- A member whose own choice of target is not the leader's ---------------------------------------------------------

// MEASURES, the coordinating session's question of 2026-12-13: each member asks its place with the target it chose, and
// a step on a target other than the formation's is a new fight. A Diver whose nearest enemy is a thrall, while the rest
// of its squad fights the player, would then re-form the squad on every thinking pass and restart its order clock, and
// the squad would call no order at all. This asserts what the design wants: the squad stays formed on its leader's
// target and calls its orders on time.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersAMemberWithItsOwnTarget,
	"Cataclysm.WarOrders.AMemberWhoseNearestEnemyIsNotTheLeadersLeavesTheSquadFormedAndItsOrdersOnTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersAMemberWithItsOwnTarget::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	// 5 M BEHIND THE DIVER, which stands 3 m behind the leader: 8.1 m from the leader, whose nearest is then the player
	// at 6 m, and 5 m from the Diver, whose nearest is then the thrall rather than the player at 9.1 m.
	ACataclysmEnemyCharacter* Thrall = SpawnTarget(World, Squad.Diver->GetActorLocation() + FVector(-500.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a thrall"), Thrall))
	{
		return false;
	}
	Thrall->SetOwner(Player);
	Squad.Diver->SetActorRotation(FRotator(0.0f, 180.0f, 0.0f)); // It looks at the thrall (issue #3188).
	AskAt(World, Squad, Player, 10.0);
	if (!TestTrue(TEXT("set-up: the squad forms on the player"), Squad.Leader->FormationTarget.Get() == Player))
	{
		return false;
	}
	const bool bLeaderChoosesThePlayer = ChoiceOf(Squad.Leader) == Player;
	const bool bDiverChoosesTheThrall = ChoiceOf(Squad.Diver) == Thrall;
	AddInfo(FString::Printf(TEXT("CHOICES: the leader chose %s, the Diver %s; the player is %s, the thrall %s"),
							*GetNameSafe(ChoiceOf(Squad.Leader)), *GetNameSafe(ChoiceOf(Squad.Diver)),
							*GetNameSafe(Player), *GetNameSafe(Thrall)));
	TestTrue(TEXT("CONTROL: the leader's own choice is the player"), bLeaderChoosesThePlayer);
	TestTrue(TEXT("CONTROL: the Diver's own choice is the thrall"), bDiverChoosesTheThrall);
	if (!bLeaderChoosesThePlayer || !bDiverChoosesTheThrall)
	{
		return false;
	}

	// EACH THINKING PASS: a Shieldbearer asks with the player, and the Diver with what it chose, as `Think` would.
	int32 FormedOnTheThrall = 0;
	FVector Place;
	for (double At = 10.25; At <= 29.0 + 1.0e-6; At += FCataclysmWarFormationRules::StepEverySeconds)
	{
		AskAt(World, Squad, Player, At);
		Squad.Diver->FormationPlaceFor(ChoiceOf(Squad.Diver), Place);
		FormedOnTheThrall += Squad.Leader->FormationTarget.Get() == Thrall ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("MEASURED: over 76 passes from 10.25 s to 29 s the squad stood formed on the thrall "
								 "after %d of them, and called %d orders; its next order is due at %.2f s"),
							FormedOnTheThrall, Squad.Leader->OrdersCalled, Squad.Leader->NextOrderAtSeconds));
	TestEqual(TEXT("**the squad never forms on the Diver's own target**"), FormedOnTheThrall, 0);
	TestEqual(TEXT("**and calls its orders at 13, 21 and 29 s as it would without the thrall**"),
			  Squad.Leader->OrdersCalled, 3);
	return true;
}

// Slice S4d: every member asks with what it chose, as `Think` does. The leader and its three Shieldbearers choose the
// player; the two Archers, the Gunner, the two Legionaries and the Diver, nearer the thrall, choose the thrall.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheFormationsTargetDies,
	"Cataclysm.WarOrders.TheSquadStaysFormedOnItsTargetWhileItLivesAndReformsOnceOnTheNextWhenItDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarOrdersTheFormationsTargetDies::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	ACataclysmEnemyCharacter* Thrall = SpawnTarget(World, Squad.Diver->GetActorLocation() + FVector(-500.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a thrall"), Thrall))
	{
		return false;
	}
	Thrall->SetOwner(Player);
	// THE SIX AT THE BACK LOOK AT THE THRALL, the leader and its Shieldbearers at the player (issue #3188).
	for (ACataclysmWarCreatureCharacter* Member : Squad.All())
	{
		if (Member != Squad.Leader && !Squad.Shields.Contains(Member))
		{
			Member->SetActorRotation((Thrall->GetActorLocation() - Member->GetActorLocation()).GetSafeNormal2D().Rotation());
		}
	}
	World->TimeSeconds = 10.0;
	int32 ChooseThePlayer = 0;
	int32 ChooseTheThrall = 0;
	for (const ACataclysmWarCreatureCharacter* Member : Squad.All())
	{
		const AActor* Chosen = ChoiceOf(Member);
		ChooseThePlayer += Chosen == Player ? 1 : 0;
		ChooseTheThrall += Chosen == Thrall ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("CHOICES: %d members choose the player and %d the thrall"), ChooseThePlayer,
							ChooseTheThrall));
	if (!TestEqual(TEXT("CONTROL: the leader and its three Shieldbearers choose the player"), ChooseThePlayer, 4)
		|| !TestEqual(TEXT("CONTROL: the other six choose the thrall"), ChooseTheThrall, 6))
	{
		return false;
	}

	FVector Place;
	const auto EveryoneAsksAt = [World, &Squad, &Place](double At)
	{
		World->TimeSeconds = At;
		for (ACataclysmWarCreatureCharacter* Member : Squad.All())
		{
			Member->FormationPlaceFor(ChoiceOf(Member), Place);
		}
	};
	int32 OffThePlayer = 0;
	for (double At = 10.0; At <= 14.0 + 1.0e-6; At += FCataclysmWarFormationRules::StepEverySeconds)
	{
		EveryoneAsksAt(At);
		OffThePlayer += Squad.Leader->FormationTarget.Get() == Player ? 0 : 1;
	}
	TestEqual(TEXT("**with six of ten asking with the thrall, the squad stays formed on the player on every pass**"),
			  OffThePlayer, 0);
	TestEqual(TEXT("**and calls its first order at 13 s**"), Squad.Leader->OrdersCalled, 1);

	Kill(Squad.Leader, Player);
	if (!TestTrue(TEXT("set-up: the player is dead"), UCataclysmSkillEffects::IsDead(Player)))
	{
		return false;
	}
	EveryoneAsksAt(14.25);
	TestTrue(TEXT("**on the next pass it forms on the thrall**"), Squad.Leader->FormationTarget.Get() == Thrall);
	TestEqual(TEXT("**and its order clock starts again: the next order 3 s after it re-forms**"),
			  Squad.Leader->NextOrderAtSeconds, 17.25, 0.001);
	int32 ClockMoved = 0;
	for (double At = 14.5; At <= 17.0 + 1.0e-6; At += FCataclysmWarFormationRules::StepEverySeconds)
	{
		EveryoneAsksAt(At);
		ClockMoved += FMath::IsNearlyEqual(Squad.Leader->NextOrderAtSeconds, 17.25, 0.001) ? 0 : 1;
	}
	TestEqual(TEXT("**it re-forms once: the clock does not move again before 17.25 s**"), ClockMoved, 0);
	EveryoneAsksAt(17.25);
	TestEqual(TEXT("**and the order is called at 17.25 s**"), Squad.Leader->OrdersCalled, 2);
	return true;
}

// --------------------------------------------------------------------------
// Falling projectiles, part 2 of 3: the Volley's arrows are seen falling onto its circle
// --------------------------------------------------------------------------

namespace CataclysmWarOrdersTest
{
	/** How many arrows the squad's Archers hold falling, all told. */
	int32 ArrowsFalling(const FSquad& Squad)
	{
		int32 Count = 0;
		for (const ACataclysmArcherCharacter* Archer : Squad.Archers)
		{
			Count += Archer ? Archer->VolleyArrowsFalling.Num() : 0;
		}
		return Count;
	}

	/** A step of the game at 60 frames a second. */
	constexpr double OneFrame = 1.0 / 60.0;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheVolleysArrowsFall,
	"Cataclysm.WarOrders.TheVolleysEightArrowsFallOntoItsCircleFromThreeQuartersOfASecondBeforeItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE OWNER, 2026-12-14: "any of those kinda rain of arrow type skills should show actual projectiles falling from the
 * sky ... this applies to enemy abilities as well." Eight arrows, the model alone, fall onto the Volley's circle from
 * 0.75 s before it lands, and it lands at its own time as before. THE MOMENTS ARE READ FROM THE GAME'S OWN FIELD,
 * `VolleyLandsAtSeconds`, never from when this test called the order, and checked a frame either side.
 */
bool FCataclysmWarOrdersTheVolleysArrowsFall::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	ACataclysmArcherCharacter* First = Squad.Archers[0];
	const double LandsAt = First->VolleyLandsAtSeconds;
	if (!TestTrue(TEXT("set-up: a Volley is drawn"), LandsAt > 0.0))
	{
		return false;
	}
	const double FallsAt = LandsAt - ACataclysmProjectile::SecondsToFall;

	TestEqual(TEXT("CONTROL: a frame before its arrows are due nothing lands"), LandAt(World, Squad, FallsAt - OneFrame), 0);
	TestEqual(TEXT("**and a frame before they are due no arrow falls**"), ArrowsFalling(Squad), 0);
	TestEqual(TEXT("CONTROL: a frame after, nothing lands yet"), LandAt(World, Squad, FallsAt + OneFrame), 0);
	if (!TestEqual(TEXT("**a frame after, its eight arrows fall**"), ArrowsFalling(Squad),
				   FCataclysmFallingArrow::SquadVolleyArrows))
	{
		return false;
	}
	TestEqual(TEXT("**all eight dropped by one Archer, the first living**"), First->VolleyArrowsFalling.Num(),
			  FCataclysmFallingArrow::SquadVolleyArrows);
	LandAt(World, Squad, FallsAt + 2.0 * OneFrame);
	TestEqual(TEXT("**they are dropped once: a frame later there are still eight**"), ArrowsFalling(Squad),
			  FCataclysmFallingArrow::SquadVolleyArrows);
	TestEqual(TEXT("**and the Archer owns no other falling shot**"), FCataclysmFallingArrow::FallingOwnedBy(First),
			  FCataclysmFallingArrow::SquadVolleyArrows);

	const float Left = static_cast<float>(LandsAt - (FallsAt + OneFrame));
	for (const TWeakObjectPtr<ACataclysmProjectile>& Held : First->VolleyArrowsFalling)
	{
		ACataclysmProjectile* Arrow = Held.Get();
		if (!TestNotNull(TEXT("an arrow"), Arrow))
		{
			continue;
		}
		TestTrue(TEXT("it is only seen"), Arrow->IsOnlySeen());
		TestTrue(TEXT("it points along its fall"), Arrow->PointsAlongItsFlight());
		TestFalse(TEXT("**the model alone: it asked for no glow**"), Arrow->AskedForAGlow());
		TestEqual(TEXT("**it falls for what was left of the warning when it was dropped**"), Arrow->FlightSeconds, Left,
				  1.0e-3f);
		for (int32 Step = 0; Step < 300 && Arrow->Step(1.0f / 60.0f); ++Step)
		{
		}
		const double Off = FVector::Dist2D(Arrow->GetActorLocation(), First->VolleyAt);
		TestTrue(*FString::Printf(TEXT("**it lands inside the 4 m circle: %.0f cm from its middle**"), Off),
				 Arrow->bFinished && Off <= FCataclysmWarOrderRules::VolleyRadiusCm + 1.0);
	}

	TestEqual(TEXT("CONTROL: a frame before its own time the Volley has not landed"), LandAt(World, Squad, LandsAt - OneFrame),
			  0);
	TestEqual(TEXT("**it lands at its own time: one blow from each Archer**"), LandAt(World, Squad, LandsAt), 2);
	TestEqual(TEXT("**and its arrows are let go**"), ArrowsFalling(Squad), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarOrdersTheNextArcherDropsTheArrows,
	"Cataclysm.WarOrders.AnArcherKilledBeforeTheArrowsFallLeavesTheNextLivingOneToDropAllEight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The arrows do not depend on which Archer is left: the first killed, the second drops all eight. */
bool FCataclysmWarOrdersTheNextArcherDropsTheArrows::RunTest(const FString&)
{
	CATACLYSM_WAR_ORDERS_SET_UP();
	AskEveryStep(World, Squad, Player, 10.0, 13.0);
	if (!TestEqual(TEXT("set-up: one order is called"), Squad.Leader->OrdersCalled, 1))
	{
		return false;
	}
	const double FallsAt = Squad.Archers[0]->VolleyLandsAtSeconds - ACataclysmProjectile::SecondsToFall;
	World->TimeSeconds = FallsAt - OneFrame;
	Kill(Player, Squad.Archers[0]);
	if (!TestTrue(TEXT("set-up: the first Archer is dead"), UCataclysmSkillEffects::IsDead(Squad.Archers[0])))
	{
		return false;
	}
	LandAt(World, Squad, FallsAt + OneFrame);
	TestEqual(TEXT("**the dead Archer drops none**"), Squad.Archers[0]->VolleyArrowsFalling.Num(), 0);
	TestEqual(TEXT("**the living one drops all eight**"), Squad.Archers[1]->VolleyArrowsFalling.Num(),
			  FCataclysmFallingArrow::SquadVolleyArrows);
	return true;
}

#undef CATACLYSM_WAR_ORDERS_UP_TO_FOCUS
#undef CATACLYSM_WAR_ORDERS_SET_UP

#endif // WITH_AUTOMATION_TESTS
