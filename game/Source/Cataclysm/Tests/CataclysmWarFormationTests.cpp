// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "Character/CataclysmWarFormation.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WAR CREATURE SQUADS SLICE S3a (2026-12-13): a War squad holds a formation while its leader and a Shieldbearer live,
 * and when its leader dies it becomes individuals that start no attack for two seconds. The coordinating session's
 * rulings 1 to 10 of 2026-12-13, in `docs/DECISIONS.md`.
 *
 * THE WORLD TESTS CHECK WHERE A MEMBER IS SENT, NOT WHERE ITS BODY WALKS TO. A world built for a test has no navigation
 * system, so no walk is made in it; `ACataclysmEnemyController::FormationGoal` is where a thinking pass sent the member.
 * The owner's play is the check of the walking.
 */
namespace CataclysmWarFormationTest
{
	using Rules_t = FCataclysmWarFormationRules;
	using Shape_t = FCataclysmFloorPopulator::FWarSquadShape;

	constexpr float CapsuleRadiusCm = 48.0f;

	Shape_t CommonSquad()
	{
		return FCataclysmFloorPopulator::WarSquadShapeFor(0);
	}

	bool HasPlace(FAutomationTestBase& Test, const FCataclysmWarFormation& Formation, ECataclysmDungeonCreature Kind,
				  int32 Index, const FVector2D& Expected, const TCHAR* What)
	{
		FVector2D Offset;
		if (!Test.TestTrue(*FString::Printf(TEXT("%s has a place"), What), Formation.PlaceOf(Kind, Index, Offset)))
		{
			return false;
		}
		return Test.TestTrue(*FString::Printf(TEXT("%s stands at X %.0f Y %.0f (it stands at X %.0f Y %.0f)"), What,
											  Expected.X, Expected.Y, Offset.X, Offset.Y),
							 Offset.Equals(Expected, 0.01));
	}

	template <typename T>
	T* SpawnAt(UWorld* World, const FVector& Where, float YawDegrees = 0.0f)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(T::StaticClass(), Where, FRotator(0.0f, YawDegrees, 0.0f), Params);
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

	/** A whole Common squad in group `Group`, in a cluster round `At`, facing +X. Leader first, then the members. */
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

	ACataclysmEnemyController* BrainOf(const APawn* Pawn)
	{
		return Pawn ? Cast<ACataclysmEnemyController>(Pawn->GetController()) : nullptr;
	}
}

// ---- Pure ----------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheCommonSquad,
	"Cataclysm.WarFormation.TheCommonSquadStandsShieldsInFrontRangedBehindLeaderAtTheBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheCommonSquad::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	using Kind = ECataclysmDungeonCreature;

	const FCataclysmWarFormation Common =
		Rules_t::ArrangeWarSquad(CommonSquad(), /*bLeader=*/true, Rules_t::UnlimitedWidthCm, CapsuleRadiusCm);
	TestTrue(TEXT("a line where it fits"), Common.Shape == ECataclysmWarFormationShape::Line);
	TestEqual(TEXT("a place for each of the ten"), Common.Slots.Num(), 10);
	HasPlace(*this, Common, Kind::Shieldbearer, 0, FVector2D(0.0, -150.0), TEXT("the first Shieldbearer"));
	HasPlace(*this, Common, Kind::Shieldbearer, 1, FVector2D(0.0, 0.0), TEXT("the second Shieldbearer"));
	HasPlace(*this, Common, Kind::Shieldbearer, 2, FVector2D(0.0, 150.0), TEXT("the third Shieldbearer"));
	HasPlace(*this, Common, Kind::Legionary, 0, FVector2D(0.0, 300.0), TEXT("the first Legionary, the line's right end"));
	HasPlace(*this, Common, Kind::Legionary, 1, FVector2D(0.0, -300.0), TEXT("the second Legionary, its left end"));
	HasPlace(*this, Common, Kind::Gunner, 0, FVector2D(-250.0, 0.0), TEXT("the Gunner, the ranged rank's centre"));
	HasPlace(*this, Common, Kind::Archer, 0, FVector2D(-250.0, 150.0), TEXT("the first Archer"));
	HasPlace(*this, Common, Kind::Archer, 1, FVector2D(-250.0, -150.0), TEXT("the second Archer"));
	HasPlace(*this, Common, Kind::Diver, 0, FVector2D(-250.0, 300.0), TEXT("the Diver, held back at the rank's end"));
	HasPlace(*this, Common, Kind::Centurion, 0, FVector2D(-500.0, 0.0), TEXT("the leader, a rank behind"));

	// EVERY RANGED PLACE IS BEHIND THE SHIELD LINE.
	for (const FCataclysmWarFormationSlot& Slot : Common.Slots)
	{
		if (Slot.Kind == Kind::Archer || Slot.Kind == Kind::Gunner)
		{
			TestTrue(*FString::Printf(TEXT("**a ranged place is behind the line: X %.0f**"), Slot.OffsetCm.X),
					 Slot.OffsetCm.X < 0.0);
		}
	}

	// A HERALD SQUAD, ONE OF EACH BUT THE DIVER.
	const FCataclysmWarFormation Herald = Rules_t::ArrangeWarSquad(FCataclysmFloorPopulator::WarSquadShapeFor(3),
																   /*bLeader=*/true, Rules_t::UnlimitedWidthCm,
																   CapsuleRadiusCm);
	TestEqual(TEXT("a Herald squad has five places"), Herald.Slots.Num(), 5);
	HasPlace(*this, Herald, Kind::Shieldbearer, 0, FVector2D(0.0, 0.0), TEXT("a Herald squad's Shieldbearer"));
	HasPlace(*this, Herald, Kind::Legionary, 0, FVector2D(0.0, 150.0), TEXT("its Legionary"));
	HasPlace(*this, Herald, Kind::Gunner, 0, FVector2D(-250.0, 0.0), TEXT("its Gunner"));
	HasPlace(*this, Herald, Kind::Archer, 0, FVector2D(-250.0, 150.0), TEXT("its Archer"));
	HasPlace(*this, Herald, Kind::Centurion, 0, FVector2D(-500.0, 0.0), TEXT("its leader"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheFit,
	"Cataclysm.WarFormation.ALineClosesUpThenFilesIntoAColumnWhereItDoesNotFit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheFit::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	using Kind = ECataclysmDungeonCreature;

	// THE COMMON SQUAD IS 6 M ACROSS ITS PLACES AT 1.5 M, 4.64 M CLOSED UP AT 1.16 M, AND A CAPSULE'S WIDTH MORE.
	const float Closed = 2.0f * CapsuleRadiusCm + Rules_t::ClosedUpGapCm;
	TestEqual(TEXT("closed up to a capsule's width and 20 cm"), Closed, 116.0f, 0.001f);
	const float LineWidth = 4.0f * Rules_t::ShieldSpacingCm + 2.0f * CapsuleRadiusCm;
	const float ClosedWidth = 4.0f * Closed + 2.0f * CapsuleRadiusCm;

	const FCataclysmWarFormation Wide = Rules_t::ArrangeWarSquad(CommonSquad(), true, LineWidth, CapsuleRadiusCm);
	TestTrue(TEXT("CONTROL: exactly its width is a line"), Wide.Shape == ECataclysmWarFormationShape::Line);
	TestEqual(TEXT("whose width is what it measures"), Rules_t::WidthOf(Wide, CapsuleRadiusCm), LineWidth, 0.01f);

	const FCataclysmWarFormation Narrower =
		Rules_t::ArrangeWarSquad(CommonSquad(), true, LineWidth - 1.0f, CapsuleRadiusCm);
	TestTrue(TEXT("**a centimetre narrower, it closes up**"), Narrower.Shape == ECataclysmWarFormationShape::ClosedLine);
	HasPlace(*this, Narrower, Kind::Shieldbearer, 2, FVector2D(0.0, Closed), TEXT("closed up, the third Shieldbearer"));
	HasPlace(*this, Narrower, Kind::Gunner, 0, FVector2D(-250.0, 0.0), TEXT("closed up, the Gunner, the same rank"));

	const FCataclysmWarFormation Column =
		Rules_t::ArrangeWarSquad(CommonSquad(), true, ClosedWidth - 1.0f, CapsuleRadiusCm);
	TestTrue(TEXT("**narrower than closed up, it files into a column**"),
			 Column.Shape == ECataclysmWarFormationShape::Column);
	const Kind Order[] = {Kind::Shieldbearer, Kind::Shieldbearer, Kind::Shieldbearer, Kind::Legionary, Kind::Legionary,
						  Kind::Gunner,		  Kind::Archer,		  Kind::Archer,		  Kind::Centurion, Kind::Diver};
	if (TestEqual(TEXT("the column holds all ten"), Column.Slots.Num(), 10))
	{
		for (int32 Rank = 0; Rank < 10; ++Rank)
		{
			const FCataclysmWarFormationSlot& Slot = Column.Slots[Rank];
			TestTrue(*FString::Printf(TEXT("rank %d is the expected kind"), Rank), Slot.Kind == Order[Rank]);
			TestTrue(*FString::Printf(TEXT("rank %d stands %.0f cm behind the front, on the line's axis"), Rank,
									  Rank * Closed),
					 Slot.OffsetCm.Equals(FVector2D(-Rank * Closed, 0.0), 0.01));
		}
	}
	TestTrue(TEXT("CONTROL: closed up exactly fits"),
			 Rules_t::ArrangeWarSquad(CommonSquad(), true, ClosedWidth, CapsuleRadiusCm).Shape
				 == ECataclysmWarFormationShape::ClosedLine);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationNoShield,
	"Cataclysm.WarFormation.NoFormationWithoutAShieldbearer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationNoShield::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	Shape_t Shape = CommonSquad();
	Shape.Shieldbearers = 0;
	TestTrue(TEXT("**with no Shieldbearer, nobody has a place**"),
			 Rules_t::ArrangeWarSquad(Shape, true, Rules_t::UnlimitedWidthCm, CapsuleRadiusCm).Slots.IsEmpty());
	Shape.Shieldbearers = 1;
	TestEqual(TEXT("CONTROL: with one, every member and the leader has one"),
			  Rules_t::ArrangeWarSquad(Shape, true, Rules_t::UnlimitedWidthCm, CapsuleRadiusCm).Slots.Num(),
			  Shape.Members() + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheAnchor,
	"Cataclysm.WarFormation.TheCentrePointTurnsAtMost90DegreesASecondAndMovesAtTheSquadsPace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheAnchor::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	constexpr float Pace = 460.0f;

	FVector2D Anchor(0.0, 0.0);
	float Yaw = 0.0f;
	Rules_t::StepAnchor(Anchor, Yaw, FVector2D(1000.0, 0.0), 180.0f, Pace, 0.25f);
	TestEqual(TEXT("**a quarter second turns it 22.5 degrees, not the whole half turn**"), FMath::Abs(Yaw), 22.5f,
			  0.001f);
	TestTrue(*FString::Printf(TEXT("**and moves it 115 cm, a quarter of its pace: X %.1f**"), Anchor.X),
			 Anchor.Equals(FVector2D(115.0, 0.0), 0.01));

	Anchor = FVector2D(0.0, 0.0);
	Yaw = 0.0f;
	Rules_t::StepAnchor(Anchor, Yaw, FVector2D(1000.0, 0.0), 180.0f, Pace, 5.0f);
	TestEqual(TEXT("a long gap is held to one second: 90 degrees"), FMath::Abs(Yaw), 90.0f, 0.001f);
	TestTrue(TEXT("and 460 cm"), Anchor.Equals(FVector2D(460.0, 0.0), 0.01));

	Anchor = FVector2D(10.0, 0.0);
	Yaw = 30.0f;
	Rules_t::StepAnchor(Anchor, Yaw, FVector2D(10.0, 0.0), 30.0f, Pace, 0.25f);
	TestTrue(TEXT("CONTROL: at its aim and its facing, it stays"), Anchor.Equals(FVector2D(10.0, 0.0), 0.001)
																	  && FMath::IsNearlyEqual(Yaw, 30.0f, 0.001f));

	Anchor = FVector2D(0.0, 0.0);
	Yaw = 0.0f;
	Rules_t::StepAnchor(Anchor, Yaw, FVector2D(50.0, 0.0), 10.0f, Pace, 0.25f);
	TestTrue(TEXT("CONTROL: an aim nearer than a step is reached, not passed"), Anchor.Equals(FVector2D(50.0, 0.0), 0.01));
	TestEqual(TEXT("CONTROL: a turn smaller than a step is made whole"), Yaw, 10.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheWidth,
	"Cataclysm.WarFormation.TheFreeWidthIsMeasuredAcrossAFloorPlansCorridor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheWidth::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	FCataclysmFloorPlan Corridor;
	Corridor.Reset(10, 10);
	for (int32 X = 1; X <= 8; ++X)
	{
		Corridor.Carve(FIntPoint(X, 4));
		Corridor.Carve(FIntPoint(X, 5));
	}
	const float Across = Rules_t::FreeWidthAcrossCells(Corridor, FVector2D(4.5, 5.0), FVector2D(0.0, 1.0), 100.0f);
	TestTrue(*FString::Printf(TEXT("**a corridor two cells wide measures under two cells: %.2f**"), Across),
			 Across >= 1.5f && Across <= 2.0f);
	const float Along = Rules_t::FreeWidthAcrossCells(Corridor, FVector2D(4.5, 5.0), FVector2D(1.0, 0.0), 100.0f);
	TestTrue(*FString::Printf(TEXT("CONTROL: along it, nearly its eight cells: %.2f"), Along),
			 Along >= 7.5f && Along <= 8.0f);
	TestEqual(TEXT("CONTROL: off the floor, nothing"),
			  Rules_t::FreeWidthAcrossCells(Corridor, FVector2D(4.5, 1.5), FVector2D(0.0, 1.0), 100.0f), 0.0f);
	TestTrue(TEXT("CONTROL: a reach of a cell each way stops at a cell each way"),
			 Rules_t::FreeWidthAcrossCells(Corridor, FVector2D(4.5, 5.0), FVector2D(1.0, 0.0), 1.0f) <= 2.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheWall,
	"Cataclysm.WarFormation.TheCentrePointWalksRoundAWallOnTheFloorsGridAndNeverCrossesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheWall::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;

	// A ROOM TEN CELLS BY FIVE WITH A WALL DOWN ITS MIDDLE, open only in its bottom row.
	FCataclysmFloorPlan Plan;
	Plan.Reset(12, 7);
	for (int32 X = 1; X <= 10; ++X)
	{
		for (int32 Y = 1; Y <= 5; ++Y)
		{
			Plan.Carve(FIntPoint(X, Y));
		}
	}
	for (int32 Y = 1; Y <= 4; ++Y)
	{
		Plan.Fill(FIntPoint(6, Y));
	}
	const FVector2D Start(3.5, 2.5);
	const FVector2D Goal(9.5, 2.5);
	if (!TestFalse(TEXT("CONTROL: the straight line between them crosses the wall"),
				   Rules_t::LineCrossesOnlyFloor(Plan, Start, Goal)))
	{
		return false;
	}

	FVector2D Anchor = Start;
	float Yaw = 0.0f;
	int32 Steps = 0;
	bool bCrossed = false;
	while (!Anchor.Equals(Goal, 0.001) && Steps < 400)
	{
		const FVector2D Before = Anchor;
		const FVector2D Aim = Rules_t::AimOnTheGrid(Plan, Anchor, Goal);
		Rules_t::StepAnchor(Anchor, Yaw, Aim, 0.0f, /*Pace, cells a second=*/1.0f, 0.25f);
		if (!Rules_t::LineCrossesOnlyFloor(Plan, Before, Anchor))
		{
			AddError(FString::Printf(TEXT("the step from %.2f, %.2f to %.2f, %.2f crosses rock"), Before.X, Before.Y,
									 Anchor.X, Anchor.Y));
			bCrossed = true;
			break;
		}
		++Steps;
	}
	TestFalse(TEXT("**no step of the centre point crosses rock**"), bCrossed);
	TestTrue(*FString::Printf(TEXT("**and it reaches the far side, round the wall, in %d steps**"), Steps),
			 Anchor.Equals(Goal, 0.001));
	TestTrue(TEXT("CONTROL: a walk round the wall is longer than the straight six cells"), Steps * 0.25f > 6.0f);
	TestTrue(TEXT("CONTROL: with the straight line clear, it aims at the goal itself"),
			 Rules_t::AimOnTheGrid(Plan, FVector2D(7.5, 2.5), Goal).Equals(Goal, 0.001));
	return true;
}

// ---- World ---------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationEachIsSent,
	"Cataclysm.WarFormation.EachMemberIsSentToItsPlaceAndTheShieldLineStandsBetweenThePlayerAndTheRanged",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationEachIsSent::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSquad Squad = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(900.0f, 225.0f, 100.0f));
	if (!AllSpawned(*this, Squad) || !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}

	// EVERY MEMBER HAS A PLACE, the leader's formation stepped once.
	TMap<const ACataclysmWarCreatureCharacter*, FVector> Places;
	for (ACataclysmWarCreatureCharacter* Member : Squad.All())
	{
		FVector Place;
		if (TestTrue(*FString::Printf(TEXT("%s has a place"), *Member->GetName()),
					 Member->FormationPlaceFor(Player, Place)))
		{
			Places.Add(Member, Place);
		}
	}
	if (!TestEqual(TEXT("set-up: ten places"), Places.Num(), 10))
	{
		return false;
	}

	// THE SHIELD LINE STANDS BETWEEN THE TARGET AND EVERY RANGED MEMBER: each ranged place is further from the target
	// than every Shieldbearer's place, and further back along the line's facing.
	const FVector2D Facing = Rules_t::Rotate(FVector2D(1.0, 0.0), Squad.Leader->FormationYawDegrees);
	const auto Forward = [&Facing](const FVector& At) { return FVector2D::DotProduct(FVector2D(At), Facing); };
	float LineFront = TNumericLimits<float>::Max();
	float LineNearest = TNumericLimits<float>::Max();
	for (const ACataclysmShieldbearerCharacter* Shield : Squad.Shields)
	{
		LineFront = FMath::Min(LineFront, static_cast<float>(Forward(Places[Shield])));
		LineNearest = FMath::Min(LineNearest, static_cast<float>(FVector::Dist2D(Places[Shield], Player->GetActorLocation())));
	}
	TArray<const ACataclysmWarCreatureCharacter*> Ranged;
	Ranged.Append(Squad.Archers);
	Ranged.Add(Squad.Gunner);
	for (const ACataclysmWarCreatureCharacter* Shot : Ranged)
	{
		TestTrue(*FString::Printf(TEXT("**%s is sent 250 cm behind the shield line**"), *Shot->GetName()),
				 FMath::IsNearlyEqual(static_cast<float>(Forward(Places[Shot])), LineFront - 250.0f, 0.5f));
		TestTrue(*FString::Printf(TEXT("**%s is further from the target than the line**"), *Shot->GetName()),
				 FVector::Dist2D(Places[Shot], Player->GetActorLocation()) > LineNearest);
	}

	// THE BRAIN SENDS A SHIELDBEARER FAR FROM ITS PLACE TO IT, rather than chasing.
	ACataclysmShieldbearerCharacter* Shield = Squad.Shields[0];
	ACataclysmEnemyController* Brain = BrainOf(Shield);
	if (!TestNotNull(TEXT("set-up: the Shieldbearer has a brain"), Brain)
		|| !TestTrue(TEXT("set-up: it sees the target"), Brain->ChooseTarget() == Player))
	{
		return false;
	}
	// THREE METRES BEHIND ITS PLACE, so it is not already standing in it.
	Shield->SetActorLocation(Places[Shield] - FVector(Facing.X, Facing.Y, 0.0) * 300.0);
	const ECataclysmBrainAction Did = Brain->Think();
	TestEqual(TEXT("**it walks to its place**"), static_cast<int32>(Did),
			  static_cast<int32>(ECataclysmBrainAction::WalkingToItsPlace));
	TestTrue(TEXT("**sent to the place its formation gives it**"), Brain->FormationGoal.Equals(Places[Shield], 1.0));

	// CONTROL: OUT OF ANY SQUAD, THE SAME SHIELDBEARER CHASES AS BEFORE, sent to no place.
	for (ACataclysmWarCreatureCharacter* Member : Squad.All())
	{
		Member->PackGroup = INDEX_NONE;
	}
	World->TimeSeconds += 1.5;
	Shield->SetActorLocation(Player->GetActorLocation() - FVector(Facing.X, Facing.Y, 0.0) * 500.0);
	const ECataclysmBrainAction Alone = Brain->Think();
	TestEqual(TEXT("CONTROL: in no squad it chases"), static_cast<int32>(Alone),
			  static_cast<int32>(ECataclysmBrainAction::Chasing));
	TestTrue(TEXT("CONTROL: and is sent to no place"), Brain->FormationGoal.IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheDrift,
	"Cataclysm.WarFormation.AMemberWithinAMetreOfItsPlaceHoldsAndOneFurtherWalksBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheDrift::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSquad Squad = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(900.0f, 225.0f, 100.0f));
	if (!AllSpawned(*this, Squad) || !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}
	// THE LEADER, whose place is furthest back and whose sword never reaches the target from it.
	ACataclysmCenturionCharacter* Leader = Squad.Leader;
	ACataclysmEnemyController* Brain = BrainOf(Leader);
	FVector Place;
	if (!TestNotNull(TEXT("set-up: the leader has a brain"), Brain)
		|| !TestTrue(TEXT("set-up: it has a place"), Leader->FormationPlaceFor(Player, Place)))
	{
		return false;
	}
	const FVector2D Facing = Rules_t::Rotate(FVector2D(1.0, 0.0), Leader->FormationYawDegrees);
	const FVector Aside(-Facing.Y, Facing.X, 0.0);

	// THE TIME IS HELD STILL, so the formation does not step between the passes below and the place does not move.
	Leader->SetActorLocation(Place + Aside * 90.0);
	TestEqual(TEXT("**90 cm from its place, it holds**"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::HoldingItsPlace));
	TestTrue(TEXT("and is sent to its place"), Brain->FormationGoal.Equals(Place, 1.0));

	Leader->SetActorLocation(Place + Aside * 110.0);
	TestEqual(TEXT("**110 cm from it, it walks back**"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::WalkingToItsPlace));
	TestTrue(TEXT("to its place"), Brain->FormationGoal.Equals(Place, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheLeaderFalls,
	"Cataclysm.WarFormation.WhenItsLeaderDiesTheSquadStartsNoAttackFor2SecondsButAWindUpUnderWayLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheLeaderFalls::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// A LEADER, A SHIELDBEARER PRESSED AGAINST THE TARGET, A LEGIONARY AT LUNGING DISTANCE AND AN ARCHER, ONE SQUAD.
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(0.0f, 0.0f, 100.0f));
	ACataclysmCenturionCharacter* Leader = SpawnAt<ACataclysmCenturionCharacter>(World, FVector(-900.0f, 0.0f, 100.0f));
	ACataclysmShieldbearerCharacter* Shield =
		SpawnAt<ACataclysmShieldbearerCharacter>(World, FVector(-80.0f, 0.0f, 100.0f));
	ACataclysmArcherCharacter* Archer = SpawnAt<ACataclysmArcherCharacter>(World, FVector(-600.0f, 300.0f, 100.0f));
	ACataclysmLegionaryCharacter* Legionary = SpawnAt<ACataclysmLegionaryCharacter>(World, FVector(0.0f, 0.0f, 100.0f));
	if (!TestNotNull(TEXT("set-up: the target"), Player) || !TestNotNull(TEXT("set-up: the leader"), Leader)
		|| !TestNotNull(TEXT("set-up: the Shieldbearer"), Shield) || !TestNotNull(TEXT("set-up: the Archer"), Archer)
		|| !TestNotNull(TEXT("set-up: the Legionary"), Legionary))
	{
		return false;
	}
	const TArray<FCataclysmEnemyAbility> Abilities = Legionary->EnemyAbilities();
	if (!TestTrue(TEXT("set-up: the Legionary has its Lunge"), Abilities.IsValidIndex(ACataclysmLegionaryCharacter::LungeAbility)))
	{
		return false;
	}
	const FCataclysmEnemyAbility& Lunge = Abilities[ACataclysmLegionaryCharacter::LungeAbility];
	const float LungeFromCm = (Lunge.MinRangeCm + Lunge.MaxRangeCm) * 0.5f;
	Legionary->SetActorLocation(FVector(0.0f, -LungeFromCm, 100.0f));
	Legionary->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	for (ACataclysmWarCreatureCharacter* Member : TArray<ACataclysmWarCreatureCharacter*>{Leader, Shield, Archer, Legionary})
	{
		Member->PackGroup = 7;
	}

	// THE LEGIONARY WINDS UP ITS LUNGE.
	ACataclysmEnemyController* LegionaryBrain = BrainOf(Legionary);
	ACataclysmEnemyController* ShieldBrain = BrainOf(Shield);
	if (!TestNotNull(TEXT("set-up: the Legionary's brain"), LegionaryBrain)
		|| !TestNotNull(TEXT("set-up: the Shieldbearer's brain"), ShieldBrain))
	{
		return false;
	}
	for (int32 Pass = 0; Pass < 8 && LegionaryBrain->WindingUpAbility != ACataclysmLegionaryCharacter::LungeAbility; ++Pass)
	{
		LegionaryBrain->Think();
		World->TimeSeconds += 0.05;
	}
	if (!TestEqual(TEXT("set-up: the Legionary is winding up its Lunge"), LegionaryBrain->WindingUpAbility,
				   static_cast<int32>(ACataclysmLegionaryCharacter::LungeAbility)))
	{
		return false;
	}

	// CONTROL: AN ARCHER'S DEATH STOPS NOBODY.
	Kill(Player, Archer);
	if (!TestTrue(TEXT("set-up: the Archer is dead"), UCataclysmSkillEffects::IsDead(Archer)))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: an Archer's death stops nobody's attacks"), Shield->HoldsFireAfterItsLeaderFell());

	// THE LEADER FALLS.
	Kill(Player, Leader);
	if (!TestTrue(TEXT("set-up: the leader is dead"), UCataclysmSkillEffects::IsDead(Leader)))
	{
		return false;
	}
	const double FellAt = World->GetTimeSeconds();
	TestTrue(TEXT("its Shieldbearer holds its fire"), Shield->HoldsFireAfterItsLeaderFell());
	FVector NoPlace;
	TestFalse(TEXT("**and the formation has ended: no place for anyone**"), Shield->FormationPlaceFor(Player, NoPlace));

	// THE LUNGE UNDER WAY STILL LANDS.
	World->TimeSeconds = FellAt + Lunge.WindUpSeconds + 0.05;
	LegionaryBrain->Think();
	TestTrue(TEXT("**the Lunge wound up before the leader fell still lands**"), Legionary->IsCharging());

	// NO ATTACK STARTS BEFORE 2 SECONDS.
	const int32 OrderedBefore = ShieldBrain->AttacksOrdered;
	World->TimeSeconds = FellAt + Rules_t::LeaderFallPauseSeconds - 0.05;
	TestEqual(TEXT("**at 1.95 s, in reach of its target, it starts no attack**"), static_cast<int32>(ShieldBrain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::NotAttacking));
	TestEqual(TEXT("**and orders no swing**"), ShieldBrain->AttacksOrdered, OrderedBefore);
	TestEqual(TEXT("**and winds up no ability**"), ShieldBrain->WindingUpAbility, static_cast<int32>(INDEX_NONE));

	// AND ONE STARTS AFTER: its swing, or its Wide Swing's wind-up, whichever its brain picks first.
	World->TimeSeconds = FellAt + Rules_t::LeaderFallPauseSeconds + 0.05;
	ShieldBrain->Think();
	TestTrue(*FString::Printf(TEXT("**at 2.05 s it attacks again (swings ordered %d, ability winding up %d)**"),
							  ShieldBrain->AttacksOrdered - OrderedBefore, ShieldBrain->WindingUpAbility),
			 ShieldBrain->AttacksOrdered > OrderedBefore || ShieldBrain->WindingUpAbility != INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheChampion,
	"Cataclysm.WarFormation.TheBossFloorsChampionTakesNoPlaceAndItsGuardFormsOnItsOwnLeader",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheChampion::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSquad Guard = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);
	ACataclysmCenturionCharacter* Champion =
		SpawnAt<ACataclysmCenturionCharacter>(World, FVector(-300.0f, -300.0f, 100.0f));
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(900.0f, 225.0f, 100.0f));
	if (!AllSpawned(*this, Guard) || !TestNotNull(TEXT("set-up: the Champion"), Champion)
		|| !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}
	Champion->RarityStep = ACataclysmEnemyCharacter::FirstBossRarityStep;
	Champion->PackGroup = 7;

	TestFalse(TEXT("**the Champion, a boss, does not lead the guard**"), Champion->IsSquadLeader());
	TestTrue(TEXT("CONTROL: the guard's own Centurion does"), Guard.Leader->IsSquadLeader());
	TestTrue(TEXT("**every Shieldbearer's leader is the guard's own Centurion**"),
			 Guard.Shields[0]->SquadLeader() == Guard.Leader);
	FVector Place;
	TestFalse(TEXT("**the Champion has no place in the formation**"), Champion->FormationPlaceFor(Player, Place));
	TestTrue(TEXT("CONTROL: a Shieldbearer has one"), Guard.Shields[0]->FormationPlaceFor(Player, Place));
	TestEqual(TEXT("ten places, the Champion not among them"), Guard.Leader->FormationOffsets.Num(), 10);

	// THE CHAMPION'S DEATH IS NOT THE LEADER'S.
	Kill(Player, Champion);
	TestFalse(TEXT("**the Champion's death stops nobody's attacks**"), Guard.Shields[0]->HoldsFireAfterItsLeaderFell());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationDemonicControl,
	"Cataclysm.WarFormation.ADemonicPackInOneGroupStillChases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationDemonicControl::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmHellhoundCharacter* First = SpawnAt<ACataclysmHellhoundCharacter>(World, FVector(0.0f, 0.0f, 100.0f));
	ACataclysmHellhoundCharacter* Second = SpawnAt<ACataclysmHellhoundCharacter>(World, FVector(0.0f, 150.0f, 100.0f));
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(600.0f, 0.0f, 100.0f));
	if (!TestNotNull(TEXT("set-up: a Hellhound"), First) || !TestNotNull(TEXT("set-up: another"), Second)
		|| !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}
	First->PackGroup = 7;
	Second->PackGroup = 7;
	ACataclysmEnemyController* Brain = BrainOf(First);
	if (!TestNotNull(TEXT("set-up: its brain"), Brain)
		|| !TestTrue(TEXT("set-up: it sees the target"), Brain->ChooseTarget() == Player))
	{
		return false;
	}
	const ECataclysmBrainAction Did = Brain->Think();
	TestTrue(TEXT("**a Demonic pack takes no place: it does not walk to one or hold one**"),
			 Did != ECataclysmBrainAction::WalkingToItsPlace && Did != ECataclysmBrainAction::HoldingItsPlace);
	TestTrue(TEXT("**and is sent to none**"), Brain->FormationGoal.IsZero());
	return true;
}

// ---- Slice S3b: the flankers close on a target that stands still in front of the line -----------------------------

namespace CataclysmWarFormationTest
{
	/**
	 * Asks for a place every quarter second from `From` to `To`, world seconds, and at `To` itself, as its members'
	 * thinking does; the leader steps its formation when a step is due. Time only moves forward.
	 */
	void StandFor(UWorld* World, const FSquad& Squad, const AActor* Target, double From, double To)
	{
		FVector Place;
		for (double At = From; At <= To + 1.0e-6; At += Rules_t::StepEverySeconds)
		{
			World->TimeSeconds = At;
			Squad.Shields[0]->FormationPlaceFor(Target, Place);
		}
		World->TimeSeconds = To;
		Squad.Shields[0]->FormationPlaceFor(Target, Place);
	}

	bool PlaceOf(ACataclysmWarCreatureCharacter* Member, const AActor* Target)
	{
		FVector Place;
		return Member->FormationPlaceFor(Target, Place);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationStandingStill,
	"Cataclysm.WarFormation.ATargetStandsStillWhenWithin8MInFrontOfTheLineItMovesUnderHalfAMetreFor2Seconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationStandingStill::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	const FVector2D Anchor(0.0, 0.0);
	constexpr float Yaw = 0.0f;
	FVector2D StillAt;
	double Since = -1.0;

	TestFalse(TEXT("its first check starts the record"),
			  Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(300.0, 0.0), Anchor, Yaw, 10.0));
	TestFalse(TEXT("**CONTROL: 1.9 s is not long enough**"),
			  Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(300.0, 0.0), Anchor, Yaw, 11.9));
	TestTrue(TEXT("**2.0 s standing 3 m in front is standing still**"),
			 Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(300.0, 0.0), Anchor, Yaw, 12.0));
	TestTrue(TEXT("a move of 0.4 m does not end it"),
			 Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(340.0, 0.0), Anchor, Yaw, 12.25));

	TestFalse(TEXT("**CONTROL: a move of 0.6 m starts it again**"),
			  Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(360.0, 0.0), Anchor, Yaw, 12.5));
	TestFalse(TEXT("CONTROL: and 1.9 s after that is not long enough"),
			  Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(360.0, 0.0), Anchor, Yaw, 14.4));
	TestTrue(TEXT("and 2.0 s after it is"),
			 Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(360.0, 0.0), Anchor, Yaw, 14.5));

	StillAt = FVector2D::ZeroVector;
	Since = -1.0;
	for (const double At : {20.0, 21.0, 22.0, 23.0})
	{
		TestFalse(*FString::Printf(TEXT("**CONTROL: 3 m behind the line is never standing still in front (%.0f s)**"),
								   At - 20.0),
				  Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(-300.0, 0.0), Anchor, Yaw, At));
	}
	TestTrue(TEXT("and time behind it is not counted"), Since < 0.0);
	for (const double At : {30.0, 31.0, 32.0, 33.0})
	{
		TestFalse(*FString::Printf(TEXT("**CONTROL: 8.5 m in front is beyond the line's reach (%.0f s)**"), At - 30.0),
				  Rules_t::UpdateStandingStill(StillAt, Since, FVector2D(850.0, 0.0), Anchor, Yaw, At));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheFlankersClose,
	"Cataclysm.WarFormation.TheLegionariesAndTheDiverLeaveTheirPlacesWhenTheTargetStandsStillInFrontOfTheLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheFlankersClose::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE TARGET 5 M IN FRONT OF THE SHIELD LINE, which forms round (0, 300).
	const FSquad Squad = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(500.0f, 300.0f, 100.0f));
	if (!AllSpawned(*this, Squad) || !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}
	const double T0 = World->GetTimeSeconds();

	StandFor(World, Squad, Player, T0, T0 + 1.9);
	TestTrue(TEXT("**CONTROL: at 1.9 s a Legionary keeps its place**"), PlaceOf(Squad.Legionaries[0], Player));
	TestTrue(TEXT("**CONTROL: and so does the Diver**"), PlaceOf(Squad.Diver, Player));

	StandFor(World, Squad, Player, T0 + 1.9, T0 + 2.1);
	TestTrue(TEXT("set-up: the leader sees its target standing still"), Squad.Leader->bTargetStandsStill);
	TestFalse(TEXT("**at 2.1 s the first Legionary has no place**"), PlaceOf(Squad.Legionaries[0], Player));
	TestFalse(TEXT("**nor the second**"), PlaceOf(Squad.Legionaries[1], Player));
	TestFalse(TEXT("**nor the Diver**"), PlaceOf(Squad.Diver, Player));
	TestTrue(TEXT("CONTROL: a Shieldbearer keeps its place"), PlaceOf(Squad.Shields[0], Player));
	TestTrue(TEXT("CONTROL: an Archer keeps its place"), PlaceOf(Squad.Archers[0], Player));
	TestTrue(TEXT("CONTROL: the leader keeps its place"), PlaceOf(Squad.Leader, Player));

	// ITS BRAIN CLOSES ON THE TARGET, sent to no place.
	ACataclysmEnemyController* Brain = BrainOf(Squad.Legionaries[0]);
	if (!TestNotNull(TEXT("set-up: the Legionary's brain"), Brain)
		|| !TestTrue(TEXT("set-up: it sees the target"), Brain->ChooseTarget() == Player))
	{
		return false;
	}
	const ECataclysmBrainAction Did = Brain->Think();
	TestTrue(*FString::Printf(TEXT("**the Legionary neither walks to a place nor holds one (it did %d)**"),
							  static_cast<int32>(Did)),
			 Did != ECataclysmBrainAction::WalkingToItsPlace && Did != ECataclysmBrainAction::HoldingItsPlace);
	TestTrue(TEXT("**and is sent to none**"), Brain->FormationGoal.IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationMovingKeepsThemBack,
	"Cataclysm.WarFormation.ATargetThatMovesHalfAMetreOrStandsBehindTheLineKeepsTheFlankersInTheirPlaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationMovingKeepsThemBack::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSquad Squad = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(500.0f, 300.0f, 100.0f));
	if (!AllSpawned(*this, Squad) || !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}

	// A STEP OF 0.6 M AT 1.0 S STARTS THE COUNT AGAIN.
	double T0 = World->GetTimeSeconds();
	StandFor(World, Squad, Player, T0, T0 + 1.0);
	Player->SetActorLocation(Player->GetActorLocation() + FVector(0.0f, 60.0f, 0.0f));
	StandFor(World, Squad, Player, T0 + 1.25, T0 + 2.1);
	TestTrue(TEXT("**2.1 s after it began, with a 0.6 m step at 1.0 s, a Legionary keeps its place**"),
			 PlaceOf(Squad.Legionaries[0], Player));
	TestTrue(TEXT("**and so does the Diver**"), PlaceOf(Squad.Diver, Player));
	StandFor(World, Squad, Player, T0 + 2.25, T0 + 3.4);
	TestFalse(TEXT("CONTROL: 2.15 s after the step was seen, the Legionary leaves its place"),
			  PlaceOf(Squad.Legionaries[0], Player));

	// BEHIND THE LINE, THE TIME IS NOT COUNTED: the line turns to face it at 90 degrees a second, and the count begins
	// only once it is in front again.
	const FVector2D Facing = Rules_t::Rotate(FVector2D(1.0, 0.0), Squad.Leader->FormationYawDegrees);
	const FVector Behind = FVector(Squad.Leader->FormationAnchor.X, Squad.Leader->FormationAnchor.Y, 100.0)
		- FVector(Facing.X, Facing.Y, 0.0) * 300.0;
	Player->SetActorLocation(Behind);
	T0 = World->GetTimeSeconds() + Rules_t::StepEverySeconds;
	StandFor(World, Squad, Player, T0, T0 + 2.1);
	TestTrue(TEXT("**standing 3 m behind the line for 2.1 s, a Legionary keeps its place**"),
			 PlaceOf(Squad.Legionaries[0], Player));
	TestTrue(TEXT("**and so does the Diver**"), PlaceOf(Squad.Diver, Player));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmWarFormationTheyComeBack,
	"Cataclysm.WarFormation.WhenTheTargetMovesAgainTheFlankersAreSentBackToTheirPlaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmWarFormationTheyComeBack::RunTest(const FString&)
{
	using namespace CataclysmWarFormationTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FSquad Squad = SpawnCommonSquad(World, FVector(0.0f, 0.0f, 100.0f), 7);
	ACataclysmEnemyCharacter* Player = SpawnTarget(World, FVector(500.0f, 300.0f, 100.0f));
	if (!AllSpawned(*this, Squad) || !TestNotNull(TEXT("set-up: the target"), Player))
	{
		return false;
	}
	const double T0 = World->GetTimeSeconds();
	StandFor(World, Squad, Player, T0, T0 + 2.1);
	if (!TestFalse(TEXT("set-up: the Legionary has left its place"), PlaceOf(Squad.Legionaries[0], Player)))
	{
		return false;
	}

	// THE TARGET STEPS A METRE AWAY FROM THE LINE.
	Player->SetActorLocation(Player->GetActorLocation() + FVector(100.0f, 0.0f, 0.0f));
	World->TimeSeconds = T0 + 2.1 + Rules_t::StepEverySeconds;
	FVector Place;
	TestTrue(TEXT("**once it moves, the Legionary has its place again**"),
			 Squad.Legionaries[0]->FormationPlaceFor(Player, Place));
	TestTrue(TEXT("**and so does the Diver**"), PlaceOf(Squad.Diver, Player));

	ACataclysmEnemyController* Brain = BrainOf(Squad.Legionaries[0]);
	if (!TestNotNull(TEXT("set-up: the Legionary's brain"), Brain)
		|| !TestTrue(TEXT("set-up: it sees the target"), Brain->ChooseTarget() == Player))
	{
		return false;
	}
	const ECataclysmBrainAction Did = Brain->Think();
	TestTrue(*FString::Printf(TEXT("**its brain walks it back to its place or holds it there (it did %d)**"),
							  static_cast<int32>(Did)),
			 Did == ECataclysmBrainAction::WalkingToItsPlace || Did == ECataclysmBrainAction::HoldingItsPlace);
	TestTrue(TEXT("**sent to its place**"), Brain->FormationGoal.Equals(Place, 1.0));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
