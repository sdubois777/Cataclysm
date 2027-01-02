// Copyright Stephen Dubois. All Rights Reserved.

#include "Components/DecalComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmVoidNexusFight.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/**
 * The Void Nexus's first attacks (`docs/DECISIONS.md`, 2026-12-21, "The Void Nexus pulls, smashes, shoots and erases"):
 * the pull, Smash, the Black Shot, Erase, and the roar that doubles Erase below a quarter of its health; and a minute of the
 * whole fight with its own brain. Its Devour is `CataclysmVoidNexusDevourTests.cpp`'s, and its room and its body are
 * `CataclysmVoidNexusRoomTests.cpp`'s.
 *
 * WHAT THESE CANNOT SAY. The harness draws nothing and plays no clip, so whether a marker reads as a warning, whether
 * burning ground reads apart from a seal and whether a clip's blow falls when the attack lands are for a picture and for a
 * person playing it. How much a hit takes here is not what it takes in play, where the tier decides it.
 */
namespace CataclysmVoidNexusFightTest
{
	using FNexus = ACataclysmVoidNexusCharacter;
	using FFigures = FCataclysmVoidNexusFight;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::IsSameLoss;
	using CataclysmVoidNexusTest::KillTheNexus;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmVoidNexusTest::StandTheNexus;
	using CataclysmVoidNexusTest::Warnings;
	using CataclysmVoidNexusTest::WoundTo;

	/** What one second of an Erase's burning ground is worth, before the player's defences. */
	float BurnPerSecond(const FNexus* Boss)
	{
		return UCataclysmSkillEffects::WeaponDamageOf(UCataclysmTargeting::AbilitySystemOf(Boss))
			* FFigures::EraseBurnPercent / 100.0f;
	}

	/** What that takes from the player, which has to be something: the control for what a wedge takes. */
	float OneBurnTakes(FAutomationTestBase& Test, const FNexusFight& Fight, FNexus* Boss)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bIsArea = true;
		Delivery.bIsDamageOverTime = true;
		const float Taken = LostTo(Fight, [&]() {
			UCataclysmSkillEffects::ApplyDirectDamage(Boss, Fight.Player, BurnPerSecond(Boss), Delivery);
		});
		Test.TestTrue(FString::Printf(TEXT("CONTROL: a second of its burning ground takes health (%.1f)"), Taken),
					  Taken > 1.0f);
		return Taken;
	}
}

// ---------------------------------------------------------------------------
// The figures and the rules with no world
// ---------------------------------------------------------------------------

/**
 * An Erase falls due 1.5, 9.5 and 17.5 seconds into every 30 of the fight and never in the last 12, none before the fight
 * begins; every third Smash goes all the way round; and an Erase points one way, or that way and straight back.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusEraseClockTest,
	"Cataclysm.VoidNexusFight.AnEraseFallsDueThreeTimesInEveryThirtySeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusEraseClockTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	struct FAt
	{
		float Seconds;
		int32 Due;
	};
	const FAt Cases[] = {{-1.0f, 0}, {0.0f, 0}, {1.4f, 0}, {1.5f, 1}, {9.4f, 1}, {9.5f, 2}, {17.4f, 2}, {17.5f, 3},
						 {29.9f, 3}, {30.0f, 3}, {31.4f, 3}, {31.5f, 4}, {47.5f, 6}, {91.5f, 10}};
	for (const FAt& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("**%.1f seconds in, %d have fallen due**"), Case.Seconds, Case.Due),
				  FFigures::ErasesDueBy(Case.Seconds), Case.Due);
	}

	FString Round;
	for (int32 Landed = 0; Landed < 6; ++Landed)
	{
		Round += FFigures::IsRoundSmash(Landed) ? TEXT("O") : TEXT("v");
	}
	TestEqual(TEXT("**every third Smash goes all the way round**"), Round, FString(TEXT("vvOvvO")));

	const FVector Way(0.6, -0.8, 0.0);
	const TArray<FVector> One = FFigures::EraseFacings(Way, /*bTwo=*/false);
	const TArray<FVector> Two = FFigures::EraseFacings(Way, /*bTwo=*/true);
	TestTrue(TEXT("**one wedge points at the player**"), One.Num() == 1 && One[0].Equals(Way));
	TestTrue(TEXT("**and a second straight across the room**"),
			 Two.Num() == 2 && Two[0].Equals(Way) && Two[1].Equals(FVector(-0.6, 0.8, 0.0)));
	return true;
}

/**
 * THE RULE OF EVERY CATACLYSM BOSS: every attack is marked for one to two seconds and can be walked out of. Asked of each
 * of its attacks as its brain is given it, a round Smash included, and of a player standing on the middle line of an
 * attack aimed at them, every 5 cm from its body to the wall: they are pulled the whole warning, do nothing for 0.3
 * seconds, then walk one way of 72 at the speed the project's walk-out rule uses, 5.92 m a second, and at the blow they
 * stand where it does not reach, by the same test the blow asks. The Nexus's body and the wall stop them. The Black
 * Shot's flight is not counted, which favours nobody but the test. CONTROL: at 1.5 m a second a round Smash cannot be left
 * from beside the boss. Prints "NEXUS WALK-OUT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusWalkOutTest,
	"Cataclysm.VoidNexusFight.EveryAttackIsMarkedASecondOrTwoAndCanBeWalkedOutOf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusWalkOutTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;
	using Walker = ACataclysmPsykerCharacter;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const double Body = ACataclysmPlayerCharacter::CapsuleRadiusCm();
	const double Nearest = Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() + Body;
	const double Farthest = FFigures::RoomReachCm - Body;

	/** Whether the player who stands `Along` cm out along plus X is out of `Reaches` when a warning of `Warning` ends. */
	const auto CanLeave = [Nearest, Farthest](double Along, float Warning, float Speed,
											  TFunctionRef<bool(const FVector&)> Reaches)
	{
		constexpr float Step = 0.05f;
		for (int32 Way = 0; Way < 72; ++Way)
		{
			const FVector Heading = FRotator(0.0f, Way * 5.0f, 0.0f).Vector();
			FVector At(Along, 0.0, 0.0);
			for (float Passed = Step; Passed <= Warning + UE_KINDA_SMALL_NUMBER; Passed += Step)
			{
				At -= At.GetSafeNormal2D() * FFigures::PullCmPerSecond * Step;
				if (Passed > Walker::WalkOutReactionSeconds + UE_KINDA_SMALL_NUMBER)
				{
					At += Heading * Speed * Step;
				}
				At = At.GetSafeNormal2D() * FMath::Clamp(At.Size2D(), Nearest, Farthest);
			}
			if (!Reaches(At))
			{
				return true;
			}
		}
		return false;
	};

	int32 Asked = 0;
	bool bSlowLeavesARoundSmash = true;
	for (const int32 Landed : {0, FFigures::RoundSmashEvery - 1})
	{
		Boss->SmashesLanded = Landed;
		const TArray<FCataclysmEnemyAbility> Abilities = Boss->EnemyAbilities();
		TestEqual(TEXT("it has three attacks"), Abilities.Num(), FNexus::AttackCount);
		for (int32 Index = 0; Index < Abilities.Num(); ++Index)
		{
			const FCataclysmEnemyAbility& Attack = Abilities[Index];
			TestTrue(FString::Printf(TEXT("**%s is marked for one to two seconds (%.1f)**"), *Attack.Name.ToString(),
									 Attack.WindUpSeconds),
					 Attack.WindUpSeconds >= 1.0f && Attack.WindUpSeconds <= 2.0f);

			// THE GROUND IT REACHES, along plus X from the middle, by what its blow asks.
			const auto Reaches = [&Attack, Index, Body](const FVector& At)
			{
				switch (Index)
				{
				case FNexus::EraseAbility:
					return UCataclysmTargeting::IsBodyInCone(FVector::ZeroVector, FVector::ForwardVector, At, Body,
															 FFigures::RoomReachCm, FFigures::EraseAngleDegrees);
				case FNexus::SmashAbility:
					return UCataclysmTargeting::IsBodyInCone(FVector::ZeroVector, FVector::ForwardVector, At, Body,
															 Attack.MarkerRadiusCm, Attack.ConeAngleDegrees);
				default:
					return UCataclysmTargeting::IsInLine(FVector::ZeroVector,
														 FVector::ForwardVector * FFigures::RoomReachCm, At,
														 FFigures::ShotRadiusCm);
				}
			};
			int32 Caught = 0;
			for (double Along = Nearest; Along <= Farthest; Along += 5.0)
			{
				++Asked;
				Caught += CanLeave(Along, Attack.WindUpSeconds, Walker::WalkOutSpeedCmPerSecond, Reaches) ? 0 : 1;
			}
			TestEqual(FString::Printf(TEXT("**nobody who walks out of %s is caught by it (%.0f degrees)**"),
									  *Attack.Name.ToString(), Attack.ConeAngleDegrees),
					  Caught, 0);
			if (Index == FNexus::SmashAbility && Attack.ConeAngleDegrees >= 360.0f)
			{
				bSlowLeavesARoundSmash = CanLeave(Nearest, Attack.WindUpSeconds, 150.0f, Reaches);
			}
		}
	}
	TestFalse(TEXT("CONTROL: at 1.5 m a second nobody leaves a round Smash from beside it"), bSlowLeavesARoundSmash);
	AddInfo(FString::Printf(TEXT("NEXUS WALK-OUT: %d places asked, from %.1f cm out to %.1f"), Asked, Nearest, Farthest));
	return true;
}

// ---------------------------------------------------------------------------
// The attacks, each on its own
// ---------------------------------------------------------------------------

/**
 * While it waits for the player's first action it draws nobody; from then the player slides 3 m towards the middle in 3
 * seconds; standing on a seal they do not move, and 5 cm outside one they do; and it draws them no further than its own
 * body. Its fight's clock begins with the first action too. Prints "NEXUS PULL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusPullTest,
	"Cataclysm.VoidNexusFight.FromTheFirstActionItDrawsThePlayerAMetreASecondAndASealStopsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusPullTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	/** How much nearer the middle the player is after `Seconds`, from `Along` cm out on `Bearing`. */
	const auto Drawn = [&Fight, Boss](double Bearing, double Along, float Seconds)
	{
		Fight.PutThePlayer(Bearing, Along);
		Fight.Pass(Boss, Seconds);
		return Along - Fight.PlayersDistance();
	};

	Boss->bWaitsForThePlayersFirstAction = true;
	const double Waiting = Drawn(180.0, 1600.0, 2.0f);
	TestTrue(FString::Printf(TEXT("**while it waits it draws nobody (%.1f cm)**"), Waiting), FMath::Abs(Waiting) <= 0.5);
	TestTrue(TEXT("**and its fight has not begun**"), Boss->FightBeganAt < 0.0f);

	Boss->bWaitsForThePlayersFirstAction = false;
	const float Now = static_cast<float>(Fight.Room.World->GetTimeSeconds());
	const double Open = Drawn(180.0, 1600.0, 3.0f);
	TestTrue(FString::Printf(TEXT("**then the player slides a metre a second, less their resistance's share (%.1f cm in 3 s)**"), Open),
			 FMath::Abs(Open - Fight.Pulled(300.0)) <= 3.0);
	TestTrue(TEXT("**and its fight began with it**"), FMath::IsNearlyEqual(Boss->FightBeganAt, Now, 0.06f));

	const double Bearing = ACataclysmDungeonFloor::NexusSealBearingDegrees(1);
	const double Middle = ACataclysmDungeonFloor::NexusSealFromMiddleCm;
	const double OnASeal = Drawn(Bearing, Middle, 2.0f);
	TestTrue(FString::Printf(TEXT("**on a seal nothing draws them (%.1f cm in 2 s)**"), OnASeal),
			 FMath::Abs(OnASeal) <= 0.5);
	const double BesideIt = Drawn(Bearing, Middle - ACataclysmNexusSeal::RadiusCm - 5.0, 1.0f);
	TestTrue(FString::Printf(TEXT("**5 cm off it they slide again (%.1f cm in 1 s)**"), BesideIt),
			 FMath::Abs(BesideIt - Fight.Pulled(100.0)) <= 3.0);

	Fight.PutThePlayer(180.0, 400.0);
	Fight.Pass(Boss, 6.0f);
	const double AtItsBody = Fight.PlayersDistance();
	const double Touching =
		Boss->GetCapsuleComponent()->GetScaledCapsuleRadius() + ACataclysmPlayerCharacter::CapsuleRadiusCm();
	TestTrue(FString::Printf(TEXT("**its body stops them (%.1f cm out, and the two touch at %.1f)**"), AtItsBody, Touching),
			 AtItsBody >= Touching - 3.0 && AtItsBody <= Touching + 10.0);

	AddInfo(FString::Printf(TEXT("NEXUS PULL: waiting %.1f cm, open floor %.1f in 3 s, on a seal %.1f in 2 s, beside it "
								 "%.1f in 1 s, stopped %.1f from the middle"),
							Waiting, Open, OnASeal, BesideIt, AtItsBody));
	return true;
}

/**
 * A player immune to crowd control is moved neither by the Nexus's steady pull nor by the drag before a Devour's hit. The
 * project owner, 2026-12-22: "Immunity stops them". CONTROLS: without the immunity each of the two moves them. Prints
 * "NEXUS PULL IMMUNE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusPullImmuneTest,
	"Cataclysm.SteadyPull.AnImmunePlayerIsNeitherPulledNorDraggedByTheVoidNexus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusPullImmuneTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	UCataclysmAbilitySystemComponent* System =
		Boss ? Cast<UCataclysmAbilitySystemComponent>(Fight.Player->GetAbilitySystemComponent()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the player's ability system"), System))
	{
		return false;
	}
	/** How much nearer the middle the player is after half a second, from 16 m out on open floor. */
	const auto Drawn = [&Fight, Boss](bool bImmune, UCataclysmAbilitySystemComponent* Theirs)
	{
		Theirs->RevokeImmunitiesFrom(Boss);
		if (bImmune)
		{
			Theirs->GrantImmunity(FName(TEXT("CrowdControl")), Boss, 600.0f);
		}
		Fight.PutThePlayer(180.0, 1600.0);
		Fight.Pass(Boss, 0.5f);
		return 1600.0 - Fight.PlayersDistance();
	};

	const double Pull = Drawn(false, System);
	const double PullImmune = Drawn(true, System);
	TestTrue(FString::Printf(TEXT("CONTROL: an ordinary player is pulled (%.1f cm)"), Pull),
			 FMath::Abs(Pull - Fight.Pulled(50.0)) <= 3.0);
	TestTrue(FString::Printf(TEXT("**an immune one is not (%.1f cm)**"), PullImmune), FMath::Abs(PullImmune) <= 0.5);

	PassUntil(Fight, Boss, 28.1f);
	if (!TestTrue(TEXT("set-up: a Devour drags"), Boss->DevourNow() == FCataclysmVoidNexusFight::EDevour::Drag))
	{
		return false;
	}
	const double DragImmune = Drawn(true, System);
	const double Drag = Drawn(false, System);
	TestTrue(TEXT("set-up: and still does"), Boss->DevourNow() == FCataclysmVoidNexusFight::EDevour::Drag);
	TestTrue(FString::Printf(TEXT("**an immune player is not dragged (%.1f cm)**"), DragImmune),
			 FMath::Abs(DragImmune) <= 0.5);
	TestTrue(FString::Printf(TEXT("CONTROL: an ordinary one is (%.1f cm)"), Drag),
			 FMath::Abs(Drag - Fight.Pulled(175.0)) <= 5.0);
	AddInfo(FString::Printf(TEXT("NEXUS PULL IMMUNE: pull %.1f cm and immune %.1f; drag %.1f and immune %.1f, each in half a "
								 "second"),
							Pull, PullImmune, Drag, DragImmune));
	return true;
}

/**
 * Smash hits a third of a circle, 6 m deep, towards where it was aimed, and the third one all the way round. Each place is
 * asked with the player standing on it; what lands is what a hit of 300% takes from them. Prints "NEXUS SMASH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSmashTest,
	"Cataclysm.VoidNexusFight.SmashHitsAThirdOfACircleAndEveryThirdOneAllTheWayRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSmashTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const FGameplayTagContainer AsItsTags =
		UCataclysmSkillShapes::TagsFromCell(TEXT("Type.AOE.PointBlank, Type.Strike, Type.Melee"));
	const float OneHit =
		LostTo(Fight, [&]() { UCataclysmSkillEffects::ApplyHit(Boss, Fight.Player, 300.0f, AsItsTags); });
	TestTrue(TEXT("CONTROL: a hit of 300% takes health"), OneHit > 1.0f);

	struct FPlace
	{
		int32 Landed;
		double Bearing;
		double Along;
		bool bHit;
	};
	// AIMED ALONG BEARING 30. A body whose edge the cone's edge touches is caught, so one 72 degrees off at 4 m is clear.
	const FPlace Places[] = {{0, 30.0, 400.0, true},   {0, 30.0, 595.0, true},	 {0, 30.0, 605.0, false},
							 {0, 88.0, 400.0, true},   {0, -28.0, 400.0, true},	 {0, 102.0, 400.0, false},
							 {0, -42.0, 400.0, false}, {1, 210.0, 400.0, false}, {2, 210.0, 400.0, true},
							 {2, 102.0, 595.0, true},  {2, 210.0, 605.0, false}, {3, 210.0, 400.0, false}};
	const FVector AimedAt = Fight.Room.At(30.0, 400.0, 0.0);
	FString Said;
	for (const FPlace& Place : Places)
	{
		Boss->SmashesLanded = Place.Landed;
		Fight.PutThePlayer(Place.Bearing, Place.Along);
		const float Lost =
			LostTo(Fight, [&]() { Boss->UseEnemyAbility(FNexus::SmashAbility, Fight.Player, AimedAt); });
		TestTrue(FString::Printf(TEXT("**Smash %d, aimed at 30 degrees, %s at %.0f degrees and %.0f cm (%.1f)**"),
								 Place.Landed + 1, Place.bHit ? TEXT("hits") : TEXT("misses"), Place.Bearing, Place.Along,
								 Lost),
				 IsSameLoss(Lost, Place.bHit ? OneHit : 0.0f));
		TestEqual(TEXT("and it is counted"), Boss->SmashesLanded, Place.Landed + 1);
		Said += FString::Printf(TEXT(" %.0f/%.0f:%.1f"), Place.Bearing, Place.Along, Lost);
	}
	AddInfo(FString::Printf(TEXT("NEXUS SMASH: one hit %.1f;%s"), OneHit, *Said));
	return true;
}

/**
 * The Black Shot leaves the middle a metre up, at 10 m a second, and flies on past where it was aimed to the wall, taking
 * once from a player in its lane what a hit of 150% takes, and nothing from one whose middle is 1.05 m to the side of it.
 * Its marker is that lane, to the wall. Prints "NEXUS SHOT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusShotTest,
	"Cataclysm.VoidNexusFight.TheBlackShotFliesItsMarkedLaneToTheWallAtThePlayersHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusShotTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	const FGameplayTagContainer AsItsTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged"));
	const float OneHit =
		LostTo(Fight, [&]() { UCataclysmSkillEffects::ApplyHit(Boss, Fight.Player, 150.0f, AsItsTags); });
	TestTrue(TEXT("CONTROL: a hit of 150% takes health"), OneHit > 1.0f);

	// ITS WARNING, for a player 8 m out: the whole lane, not the 8 m of it.
	Fight.PutThePlayer(0.0, 800.0);
	Boss->BeginEnemyAbilityWindUp(FNexus::BlackShotAbility, Fight.Player);
	const ACataclysmTelegraphMarker* Lane = Boss->Markers().Num() == 1 ? Boss->Markers()[0].Get() : nullptr;
	if (TestNotNull(TEXT("**its warning is one marker**"), Lane))
	{
		TestTrue(TEXT("**a lane from the middle to the wall, a metre either side**"),
				 Lane->IsLane() && FMath::IsNearlyEqual(Lane->LengthCm, FFigures::RoomReachCm, 1.0f)
					 && FMath::IsNearlyEqual(Lane->RadiusCm, FFigures::ShotRadiusCm, 0.1f));
	}

	struct FFlight
	{
		float Lost = 0.0f;
		float Height = 0.0f;
		float Seconds = 0.0f;
		double Reached = 0.0;
	};
	/** One shot aimed 8 m out along plus X at a player `Along` cm out and `Aside` cm to the side of its lane. */
	const auto Fly = [&Fight, Boss](double Along, double Aside)
	{
		FFlight Flight;
		const FVector Ground = Fight.Room.At(0.0, Along, 0.0) + FVector(0.0, Aside, 0.0);
		Fight.Player->SetActorLocation(FNexusFight::Standing(*Fight.Player, Ground));
		Flight.Lost = LostTo(Fight, [&]() {
			Boss->UseEnemyAbility(FNexus::BlackShotAbility, Fight.Player, Fight.Room.At(0.0, 800.0, 0.0));
			ACataclysmProjectile* Shot = Boss->LastBlackShot;
			if (!IsValid(Shot))
			{
				return;
			}
			const FVector Middle = Fight.Room.Floor->GetActorLocation();
			Flight.Height = static_cast<float>(Shot->GetActorLocation().Z - Middle.Z);
			bool bFlying = true;
			for (int32 Steps = 0; bFlying && Steps < 600; ++Steps)
			{
				bFlying = Shot->Step(1.0f / 60.0f);
				Flight.Seconds += 1.0f / 60.0f;
				if (IsValid(Shot))
				{
					Flight.Reached = FMath::Max(Flight.Reached, FVector::Dist2D(Shot->GetActorLocation(), Middle));
				}
			}
		});
		return Flight;
	};
	const FFlight Through = Fly(1500.0, 0.0);
	TestTrue(FString::Printf(TEXT("**a player in its lane, past where it was aimed, is hit once (%.1f)**"), Through.Lost),
			 IsSameLoss(Through.Lost, OneHit));
	TestTrue(FString::Printf(TEXT("**it flies a metre up (%.1f cm)**"), Through.Height),
			 FMath::IsNearlyEqual(Through.Height, FFigures::ShotHeightCm, 3.0f));
	TestTrue(FString::Printf(TEXT("**to the wall, 18 m, in 1.8 s (%.0f cm in %.2f s)**"), Through.Reached,
							 Through.Seconds),
			 Through.Reached >= 1700.0 && Through.Reached <= 1810.0 && Through.Seconds >= 1.65f && Through.Seconds <= 1.9f);
	const FFlight Edge = Fly(1500.0, 95.0);
	TestTrue(FString::Printf(TEXT("**one whose middle is 95 cm to the side is hit (%.1f)**"), Edge.Lost),
			 IsSameLoss(Edge.Lost, OneHit));
	const FFlight Past = Fly(1500.0, 105.0);
	TestTrue(FString::Printf(TEXT("**and one whose middle is 105 cm to the side is not (%.1f)**"), Past.Lost),
			 IsSameLoss(Past.Lost, 0.0f));

	AddInfo(FString::Printf(TEXT("NEXUS SHOT: one hit %.1f, took %.1f, %.1f cm up, reached %.0f cm in %.2f s; aside 95 cm "
								 "%.1f, 105 cm %.1f"),
							OneHit, Through.Lost, Through.Height, Through.Reached, Through.Seconds, Edge.Lost, Past.Lost));
	return true;
}

/**
 * Erase marks a tenth of the room on the player, from the middle to the wall, and burns nobody yet; when it lands the
 * marker goes and that wedge burns: whoever stands on it loses once a second what 200% of an ordinary hit takes as burning
 * ground, for 30 seconds, and then it is gone. A player beside it loses nothing. Prints "NEXUS ERASE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusEraseTest,
	"Cataclysm.VoidNexusFight.EraseMarksAWedgeOnThePlayerWhichThenBurnsForThirtySeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusEraseTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	UWorld* World = Fight.Room.World;
	const float OneBurn = OneBurnTakes(*this, Fight, Boss);

	Fight.PutThePlayer(108.0, 900.0);
	const FVector Way = (Fight.Player->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D();
	Boss->BeginEnemyAbilityWindUp(FNexus::EraseAbility, Fight.Player);
	const ACataclysmTelegraphMarker* Marked = Boss->Markers().Num() == 1 ? Boss->Markers()[0].Get() : nullptr;
	if (TestNotNull(TEXT("**its warning is one marker**"), Marked))
	{
		TestTrue(TEXT("**a wedge of 36 degrees from the middle to the wall**"),
				 Marked->IsCone() && !Marked->bIsGroundHazard && Marked->AngleDegrees == FFigures::EraseAngleDegrees
					 && Marked->RadiusCm == FFigures::RoomReachCm);
		TestTrue(TEXT("**pointing at the player from the middle**"),
				 (Marked->GetActorForwardVector() | Way) > 0.9999
					 && FVector::Dist2D(Marked->GetActorLocation(), Boss->GetActorLocation()) <= 1.0);
	}
	TestEqual(TEXT("**and nothing burns yet**"), Boss->BurningWedges().Num(), 0);

	Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, Fight.Player->GetActorLocation());
	TestEqual(TEXT("**when it lands its marker goes**"), Boss->Markers().Num(), 0);
	const TArray<ACataclysmGroundZone*> Burning = Boss->BurningWedges();
	if (!TestEqual(TEXT("**and one wedge burns**"), Burning.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("**THE FLOOR HAS PEELED OFF and teeth stand in it**"),
			 Burning[0]->GetHurtingFloor() && Burning[0]->GetHurtingFloor()->GetKind() == ECataclysmFloorKind::Flesh);
	TestTrue(TEXT("**the ground it marked**"),
			 Burning[0]->IsWedge() && Burning[0]->WedgeDegrees == FFigures::EraseAngleDegrees
				 && Burning[0]->RadiusCm == FFigures::RoomReachCm
				 && (Burning[0]->GetActorForwardVector() | Way) > 0.9999);

	// ON IT, THEN BESIDE IT, THEN ON IT AGAIN. 108 degrees is its middle and 126 its edge; 130 at 9 m is 63 cm outside.
	// EACH TIME ENDS BETWEEN TWO BURNS, which come once a second from its landing.
	const float First = LostTo(Fight, [World]() { CataclysmTestWorld::RunClock(World, 3.5f); });
	TestTrue(FString::Printf(TEXT("**three burns in 3.5 s (%.1f)**"), First), IsSameLoss(First, 3.0f * OneBurn));
	Fight.PutThePlayer(130.0, 900.0);
	const float Beside = LostTo(Fight, [World]() { CataclysmTestWorld::RunClock(World, 4.0f); });
	TestTrue(FString::Printf(TEXT("**none beside it in 4 s (%.1f)**"), Beside), IsSameLoss(Beside, 0.0f));
	Fight.PutThePlayer(122.0, 1700.0);
	const float Rest = LostTo(Fight, [World]() { CataclysmTestWorld::RunClock(World, 21.2f); });
	TestEqual(TEXT("**28.7 s in it still burns**"), Boss->BurningWedges().Num(), 1);
	TestTrue(FString::Printf(TEXT("**once each second, by the wall and near its edge too (%.1f)**"), Rest),
			 IsSameLoss(Rest, 21.0f * OneBurn));
	CataclysmTestWorld::RunClock(World, 1.8f);
	TestEqual(TEXT("**30.5 s in it is gone**"), Boss->BurningWedges().Num(), 0);
	const float After = LostTo(Fight, [World]() { CataclysmTestWorld::RunClock(World, 3.0f); });
	TestTrue(FString::Printf(TEXT("**and burns nobody (%.1f)**"), After), IsSameLoss(After, 0.0f));

	AddInfo(FString::Printf(TEXT("NEXUS ERASE: one burn %.1f; 3.5 s on it %.1f, 4 s beside it %.1f, 21.2 s more on it "
								 "%.1f, 3 s after it %.1f"),
							OneBurn, First, Beside, Rest, After));
	return true;
}

/**
 * Two of its wedges over one body, the second landing half a second after the first, burn it once a second between them
 * and not twice. CONTROL: two wedges of the same ground that share no record burn it twice. Prints "NEXUS TWO WEDGES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusTwoWedgesTest,
	"Cataclysm.VoidNexusFight.TwoOfItsWedgesOverOneBodyBurnItOnceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusTwoWedgesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	UWorld* World = Fight.Room.World;
	const float OneBurn = OneBurnTakes(*this, Fight, Boss);
	Fight.PutThePlayer(180.0, 900.0);
	const FVector There = Fight.Player->GetActorLocation();

	const float Shared = LostTo(Fight, [&]() {
		Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, There);
		CataclysmTestWorld::RunClock(World, 0.5f);
		Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, There);
		CataclysmTestWorld::RunClock(World, 4.2f);
	});
	const TArray<ACataclysmGroundZone*> Both = Boss->BurningWedges();
	TestEqual(TEXT("set-up: two wedges burn"), Both.Num(), 2);
	TestTrue(FString::Printf(TEXT("**one body in both burns four times in 4.7 s and not eight (%.1f)**"), Shared),
			 IsSameLoss(Shared, 4.0f * OneBurn));

	// THE CONTROL: the same two, each on its own.
	for (ACataclysmGroundZone* Wedge : Both)
	{
		Wedge->Destroy();
	}
	const FVector Middle = Fight.Room.Floor->GetActorLocation();
	const float Apart = LostTo(Fight, [&]() {
		for (int32 Which = 0; Which < 2; ++Which)
		{
			ACataclysmGroundZone::SpawnWedge(Boss, Middle, There - Middle, FFigures::RoomReachCm,
											 FFigures::EraseAngleDegrees, FFigures::EraseBurnSeconds, BurnPerSecond(Boss));
			CataclysmTestWorld::RunClock(World, Which == 0 ? 0.5f : 4.2f);
		}
	});
	TestTrue(FString::Printf(TEXT("CONTROL: two that share no record burn it eight times (%.1f)"), Apart),
			 IsSameLoss(Apart, 8.0f * OneBurn));
	AddInfo(FString::Printf(TEXT("NEXUS TWO WEDGES: one burn %.1f, its own two %.1f, two apart %.1f"), OneBurn, Shared,
							Apart));
	return true;
}

/**
 * Above a quarter of its health, its roar at 60% behind it, an Erase is one wedge. As it crosses that quarter it roars for
 * 2.5 seconds, during which its brain starts nothing, and from then an Erase marks and burns a second wedge straight across
 * the room. One already marked when it crosses stays one wedge, and the roar's clip is played when that has landed and not
 * over it. Prints "NEXUS ROAR".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusRoarTest,
	"Cataclysm.VoidNexusFight.BelowAQuarterItRoarsAndEraseBurnsStraightAcrossTheRoomToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusRoarTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/true);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	Fight.PutThePlayer(180.0, 900.0);
	const FVector There = Fight.Player->GetActorLocation();
	// WHERE THE GOLEM'S ART IS ABSENT ANOTHER CLIP STANDS FOR ITS ROAR: what is asked is when it is played.
	if (!Boss->SoulfallAnimation)
	{
		Boss->SoulfallAnimation = LoadObject<UAnimSequence>(
			nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	}
	if (!TestNotNull(TEXT("set-up: a clip for its roar"), Boss->SoulfallAnimation.Get()))
	{
		return false;
	}

	WoundTo(Boss, 0.26f);
	TestTrue(TEXT("set-up: it roars at 60%"), Boss->IsChangingPhase());
	CataclysmTestWorld::RunClock(Fight.Room.World, FFigures::RoarSeconds + 0.1f);
	Boss->LastPlayedAnimation = nullptr;
	Boss->RefreshPhase();
	TestFalse(TEXT("**at 26% it has not roared again**"), Boss->IsChangingPhase());
	Boss->BeginEnemyAbilityWindUp(FNexus::EraseAbility, Fight.Player);
	TestEqual(TEXT("**and an Erase marks one wedge**"), Boss->Markers().Num(), 1);

	WoundTo(Boss, 0.25f);
	TestTrue(TEXT("**at 25% it roars**"), Boss->IsChangingPhase());
	TestFalse(TEXT("**its clip is not played over the attack it had marked**"),
			  Boss->LastPlayedAnimation == Boss->SoulfallAnimation);
	Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, There);
	TestEqual(TEXT("**the Erase it had marked stays one wedge**"), Boss->BurningWedges().Num(), 1);
	TestTrue(TEXT("**and its clip is played now that has landed**"), Boss->LastPlayedAnimation == Boss->SoulfallAnimation);
	// FROM WHERE THE BODY HAS LANDED: the clip's first third of a second has the golem in the air, 3.5 m up at its size.
	if (UCataclysmCreatureAnimInstance::On(Boss->GetMesh()))
	{
		const float BeginsAt = UCataclysmCreatureAnimInstance::OneShotPosition(Boss->GetMesh());
		// ITS OWN BODY'S ROAR IS PLAYED FROM ITS BEGINNING: it was made standing where it stands.
		const float ItBegins = Boss->WearsItsOwnBody() ? 0.0f : FNexus::RoarClipBeginsAtSeconds;
		TestTrue(FString::Printf(TEXT("**its roar begins %.2f s into its clip, where the body has landed, and not in the air "
									  "at its beginning** (it is %.2f s in)"), ItBegins, BeginsAt),
				 BeginsAt >= ItBegins - 0.01f && BeginsAt < ItBegins + 0.2f);
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("where its roar's clip begins: the golem's body is not here"));
	}

	int32 Started = 0;
	float Roared = 0.0f;
	while (Boss->IsChangingPhase() && Roared < 10.0f)
	{
		CataclysmTestWorld::RunClock(Fight.Room.World, 0.05f, 0.05f);
		Roared += 0.05f;
		Started += Boss->IsChangingPhase() && Brain->WindingUpAbility != INDEX_NONE ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("**for 2.5 seconds (%.2f)**"), Roared), FMath::IsNearlyEqual(Roared, 2.5f, 0.11f));
	TestEqual(TEXT("**and starts nothing meanwhile**"), Started, 0);

	// AND FROM THEN ON TWO, with its brain away so that the second is the one asked for.
	Boss->DetachFromControllerPendingDestroy();
	for (ACataclysmGroundZone* Wedge : Boss->BurningWedges())
	{
		Wedge->Destroy();
	}
	Boss->BeginEnemyAbilityWindUp(FNexus::EraseAbility, Fight.Player);
	TArray<FVector> Facings;
	for (const TWeakObjectPtr<ACataclysmTelegraphMarker>& Marker : Boss->Markers())
	{
		if (Marker.IsValid())
		{
			Facings.Add(Marker->GetActorForwardVector());
		}
	}
	if (TestEqual(TEXT("**then an Erase marks two wedges**"), Facings.Num(), 2))
	{
		TestTrue(TEXT("**one on the player, at 180 degrees, and one straight across**"),
				 Facings[0].X < -0.9999 && Facings[1].X > 0.9999);
	}
	Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, There);
	TestEqual(TEXT("**and both burn**"), Boss->BurningWedges().Num(), 2);
	const float OneBurn = OneBurnTakes(*this, Fight, Boss);
	Fight.PutThePlayer(0.0, 900.0);
	const float Across =
		LostTo(Fight, [&Fight]() { CataclysmTestWorld::RunClock(Fight.Room.World, 1.2f); });
	TestTrue(FString::Printf(TEXT("**a player straight across burns (%.1f)**"), Across), IsSameLoss(Across, OneBurn));

	AddInfo(FString::Printf(TEXT("NEXUS ROAR: %.2f s, attacks begun in it %d, one burn %.1f, straight across %.1f"),
							Roared, Started, OneBurn, Across));
	return true;
}

/**
 * When it dies, with a wedge burning and another Erase marked, the wedge and the marker go at once, and in the two seconds
 * after it the player neither slides nor loses health. CONTROL: in the second before it dies they do both. Prints "NEXUS
 * DEAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusDeathTest,
	"Cataclysm.VoidNexusFight.WhenItDiesItsWedgesAndMarkersGoAndItsPullStops",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusDeathTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	if (!Boss)
	{
		return false;
	}
	Fight.PutThePlayer(180.0, 900.0);
	Boss->UseEnemyAbility(FNexus::EraseAbility, Fight.Player, Fight.Player->GetActorLocation());
	const double From = Fight.PlayersDistance();
	const float Burned = LostTo(Fight, [&]() { Fight.Pass(Boss, 1.1f); });
	const double Slid = From - Fight.PlayersDistance();
	TestTrue(FString::Printf(TEXT("CONTROL: alive, it draws them (%.1f cm) and its wedge burns them (%.1f)"), Slid, Burned),
			 Slid >= 50.0 && Burned > 1.0f);
	Boss->BeginEnemyAbilityWindUp(FNexus::EraseAbility, Fight.Player);
	TestEqual(TEXT("set-up: another Erase is marked"), Warnings(Fight.Room.World).Num(), 1);

	KillTheNexus(Fight.Player, Boss);
	TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Boss));

	int32 Left = 0;
	for (TActorIterator<ACataclysmGroundZone> It(Fight.Room.World); It; ++It)
	{
		Left += IsValid(*It) ? 1 : 0;
	}
	for (TActorIterator<ACataclysmTelegraphMarker> It(Fight.Room.World); It; ++It)
	{
		Left += IsValid(*It) ? 1 : 0;
	}
	TestEqual(TEXT("**no wedge and no marker is left on the floor**"), Left, 0);

	const double Stood = Fight.PlayersDistance();
	const float Lost = LostTo(Fight, [&]() { Fight.Pass(Boss, 2.0f); });
	const double Drawn = Stood - Fight.PlayersDistance();
	TestTrue(FString::Printf(TEXT("**nothing draws the player (%.1f cm)**"), Drawn), FMath::Abs(Drawn) <= 0.5);
	TestTrue(FString::Printf(TEXT("**and nothing burns them (%.1f)**"), Lost), IsSameLoss(Lost, 0.0f));
	AddInfo(FString::Printf(TEXT("NEXUS DEAD: alive %.1f cm and %.1f health in 1.1 s; dead %.1f cm and %.1f in 2 s, %d left "
								 "on the floor"),
							Slid, Burned, Drawn, Lost, Left));
	return true;
}

/**
 * A Smash's warning is drawn by its brain and not by it, and goes with it as well: killed while it marks one, it leaves no
 * warning on the floor, and in the two seconds after none comes and the player loses nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusDeathInASmashTest,
	"Cataclysm.VoidNexusFight.KilledWhileItMarksASmashItLeavesNoWarningAndStrikesNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusDeathInASmashTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}

	// 4 m FROM IT, WHERE IT SMASHES, until it marks its first.
	for (int32 Steps = 0; Steps < 100 && Brain->WindingUpAbility == INDEX_NONE; ++Steps)
	{
		Fight.PutThePlayer(180.0, 400.0);
		Fight.Pass(Boss, 0.05f);
	}
	TestTrue(TEXT("set-up: it marks a Smash"), Brain->WindingUpAbility == FNexus::SmashAbility);
	TestEqual(TEXT("set-up: with one warning on the floor"), Warnings(Fight.Room.World).Num(), 1);

	KillTheNexus(Fight.Player, Boss);
	TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Boss));
	TestEqual(TEXT("**killed, it leaves no warning**"), Warnings(Fight.Room.World).Num(), 0);
	int32 Seen = 0;
	const float Lost = LostTo(Fight, [&]() {
		Fight.Pass(Boss, 2.0f, [&Fight, &Seen]() { Seen += Warnings(Fight.Room.World).Num(); });
	});
	TestEqual(TEXT("**and none comes in the two seconds after**"), Seen, 0);
	TestTrue(FString::Printf(TEXT("**and nobody is struck (%.1f)**"), Lost), IsSameLoss(Lost, 0.0f));
	return true;
}

// ---------------------------------------------------------------------------
// The fight, through its brain
// ---------------------------------------------------------------------------

/**
 * Between its attacks it turns at 120 degrees a second: the player stands 8 m straight behind it, where it does not Smash
 * and waits to face them before it shoots, and an Erase is not due yet. Prints "NEXUS TURNS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusTurnsSlowlyTest,
	"Cataclysm.VoidNexusFight.BetweenItsAttacksItTurnsAHundredAndTwentyDegreesASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusTurnsSlowlyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/true);
	const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}
	Boss->SetActorRotation(FRotator::ZeroRotator);
	double Before = 0.0, Turned = 0.0;
	int32 Steps = 0, WoundUp = 0;
	Fight.PutThePlayer(180.0, 800.0);
	Fight.Pass(Boss, 1.2f, [&]() {
		Fight.PutThePlayer(180.0, 800.0);
		WoundUp += Brain->WindingUpAbility != INDEX_NONE ? 1 : 0;
		Boss->GetCharacterMovement()->TickComponent(0.05f, LEVELTICK_All, nullptr);
		const double Now = Boss->GetActorRotation().Yaw;
		const double Step = FMath::Abs(FRotator::NormalizeAxis(Now - Before));
		Before = Now;
		Turned += Step;
		Steps += Step > 0.01 ? 1 : 0;
	});
	TestEqual(TEXT("CONTROL: it wound nothing up meanwhile"), WoundUp, 0);
	// ITS BRAIN THINKS FOUR TIMES A SECOND, so it begins to turn up to a quarter of a second in.
	TestTrue(FString::Printf(TEXT("CONTROL: it turned for most of it (%d steps of 24)"), Steps), Steps >= 18);
	const double Speed = Steps > 0 ? Turned / (Steps * 0.05) : 0.0;
	TestTrue(FString::Printf(TEXT("**at 120 degrees a second (%.1f)**"), Speed), FMath::IsNearlyEqual(Speed, 120.0, 1.0));
	AddInfo(FString::Printf(TEXT("NEXUS TURNS: %.1f degrees in %d steps, %.1f a second"), Turned, Steps, Speed));
	return true;
}

/**
 * While it winds up a Smash it turns just so fast that it looks at the marked place when the blow falls: from straight
 * behind it and from 60 degrees aside it is half way round half way through the warning and there at its end. Afterwards
 * it turns slowly again. No warning asks for more than 180 degrees a second. Prints "NEXUS TURNS TO STRIKE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusTurnsToStrikeTest,
	"Cataclysm.VoidNexusFight.WindingUpItLooksAtTheMarkedPlaceWhenTheBlowFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusTurnsToStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	TestEqual(TEXT("**half a circle in the shortest warning, 1 s, is 180 degrees a second**"),
			  FFigures::WindUpTurnDegreesPerSecond(180.0f, FFigures::ShotWarningSeconds), 180.0f);
	TestEqual(TEXT("**and no shorter time asks for more**"), FFigures::WindUpTurnDegreesPerSecond(180.0f, 0.5f), 180.0f);
	TestEqual(TEXT("**nor does none at all**"), FFigures::WindUpTurnDegreesPerSecond(180.0f, 0.0f), 180.0f);

	for (const double Bearing : {180.0, 60.0})
	{
		FNexusFight Fight(*this);
		FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/true);
		const ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
		if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
		{
			return false;
		}
		Boss->SetActorRotation(FRotator::ZeroRotator);
		const auto Off = [Boss, Bearing]()
		{ return FMath::Abs(FRotator::NormalizeAxis(Boss->GetActorRotation().Yaw - Bearing)); };
		double HalfWay = -1.0, AtTheBlow = -1.0, RateAfter = -1.0;
		Fight.PutThePlayer(Bearing, 500.0);
		Fight.Pass(Boss, 1.6f, [&]() {
			Fight.PutThePlayer(Bearing, 500.0);
			const double Left = Brain->WindUpLandsAt - Fight.Room.World->GetTimeSeconds();
			if (Brain->WindingUpAbility == FNexus::SmashAbility && HalfWay < 0.0
				&& Left <= FFigures::SmashWarningSeconds * 0.5 + 0.01)
			{
				HalfWay = Off();
			}
			if (Boss->SmashesLanded == 1 && AtTheBlow < 0.0)
			{
				AtTheBlow = Off();
				RateAfter = Boss->GetCharacterMovement()->RotationRate.Yaw;
			}
			Boss->GetCharacterMovement()->TickComponent(0.05f, LEVELTICK_All, nullptr);
		});
		TestTrue(FString::Printf(TEXT("**from %.0f degrees aside it is half way round half way through (%.1f left)**"), Bearing,
								 HalfWay),
				 FMath::IsNearlyEqual(HalfWay, Bearing * 0.5, Bearing * 0.06));
		TestTrue(FString::Printf(TEXT("**and looks at the marked place when the blow falls (%.2f off)**"), AtTheBlow),
				 AtTheBlow >= 0.0 && AtTheBlow <= 1.0);
		TestEqual(TEXT("**and then turns slowly again**"), RateAfter, static_cast<double>(FFigures::TurnDegreesPerSecond));
		AddInfo(FString::Printf(TEXT("NEXUS TURNS TO STRIKE: from %.0f degrees, %.1f left half way, %.2f at the blow"),
								Bearing, HalfWay, AtTheBlow));
	}
	return true;
}

/**
 * A minute of its fight with its own brain choosing: the player 5 m from it for the first half and 14 m for the second.
 * It Smashes near and shoots far; it begins three Erases in each half, so three wedges burn at once, and four for the
 * moment a new one lands before the one a round older is out; it winds up one attack at a time, and while it does there is
 * one warning on the floor for as long as the attack says. Each half ends in a Devour, the second a moment after the test:
 * from 1.6 seconds before its warning to the end of its rest nothing is begun, none of its own warnings runs into the
 * seals', and while it drags there is that one mark on the floor. At every other time there is none. Prints "NEXUS
 * MINUTE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusMinuteTest,
	"Cataclysm.VoidNexusFight.AMinuteOfItIsOneMarkedAttackAtATimeAndThreeErasesInEachHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusMinuteTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/true);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!TestNotNull(TEXT("set-up: with its brain"), Brain))
	{
		return false;
	}

	// TURNED TO THE PLAYER'S BEARING FOR ALL OF IT: a Black Shot begins only when it faces them, and `Pass` does not tick the
	// movement that turns it, which `Cataclysm.VoidNexus.ItTurnsToThePlayerAndNeverWalks` does.
	Boss->SetActorRotation(FRotator(0.0, 36.0, 0.0));

	using EDevour = FFigures::EDevour;
	int32 Begun[2][FNexus::AttackCount] = {};
	int32 Unmarked = 0, Stray = 0, MostBurning = 0, ShortWarnings = 0, BegunInADevour = 0, MarkedInADevour = 0;
	int32 WasWindingUp = INDEX_NONE;
	double BeganAt = 0.0, LastEraseAt[2] = {};
	float Wanted = 0.0f;
	for (int32 Half = 0; Half < 2; ++Half)
	{
		const double Along = Half == 0 ? 500.0 : 1400.0;
		// BEARING 36 IS BETWEEN TWO SEALS, so the pull is on for all of it.
		Fight.PutThePlayer(36.0, Along);
		Fight.Pass(Boss, FFigures::RoundSeconds, [&]() {
			Fight.PutThePlayer(36.0, Along);
			const double Now = Fight.Room.World->GetTimeSeconds();
			const int32 WindingUp = Brain->WindingUpAbility;
			const EDevour Devour = Boss->DevourNow();
			// A DEVOUR'S OWN MARK IS COUNTED APART from the warnings of the attacks its brain begins.
			const int32 Drawn = Warnings(Fight.Room.World).Num() - (Boss->DevourMark() ? 1 : 0);
			Stray += (Boss->DevourMark() != nullptr) == (Devour == EDevour::Drag) ? 0 : 1;
			MarkedInADevour += WindingUp != INDEX_NONE && Devour != EDevour::None && Devour != EDevour::Held ? 1 : 0;
			if (WindingUp != WasWindingUp && WasWindingUp != INDEX_NONE)
			{
				// IT LANDED, or it was given up, which nothing here makes it do.
				ShortWarnings += Now - BeganAt + 0.06 >= Wanted ? 0 : 1;
			}
			if (WindingUp != WasWindingUp && WindingUp != INDEX_NONE)
			{
				BeganAt = Now;
				Wanted = Boss->EnemyAbilities()[WindingUp].WindUpSeconds;
				++Begun[Half][WindingUp];
				BegunInADevour += Devour == EDevour::None ? 0 : 1;
				if (WindingUp == FNexus::EraseAbility)
				{
					LastEraseAt[Half] = Now - Boss->FightBeganAt - Half * FFigures::RoundSeconds;
				}
			}
			WasWindingUp = WindingUp;
			Unmarked += WindingUp != INDEX_NONE && Drawn != 1 ? 1 : 0;
			Stray += WindingUp == INDEX_NONE && Drawn != 0 ? 1 : 0;
			MostBurning = FMath::Max(MostBurning, Boss->BurningWedges().Num());
		});
	}

	TestEqual(TEXT("**whenever it winds an attack up there is one warning on the floor**"), Unmarked, 0);
	TestEqual(TEXT("**and at no other time but while a Devour drags**"), Stray, 0);
	TestEqual(TEXT("**it begins nothing from shortly before a Devour's warning to the end of its rest**"), BegunInADevour,
			  0);
	TestEqual(TEXT("**and winds nothing up while the seals warn**"), MarkedInADevour, 0);
	// THE FIGHT BEGAN AT THE FIRST OF THE STEPS, so its clock stands one short of the minute, and the second is about to hit.
	TestTrue(FString::Printf(TEXT("**one Devour has hit (%d), and the second drags**"), Boss->DevoursLanded),
			 Boss->DevoursLanded == 1 && Boss->DevourNow() == EDevour::Drag);
	TestEqual(TEXT("**no warning is shorter than its attack says**"), ShortWarnings, 0);
	for (int32 Half = 0; Half < 2; ++Half)
	{
		TestEqual(FString::Printf(TEXT("**half %d has three Erases**"), Half + 1), Begun[Half][FNexus::EraseAbility], 3);
		TestTrue(FString::Printf(TEXT("**the last of them begun by 21.5 s, to land before a Devour's warning (%.2f)**"),
								 LastEraseAt[Half]),
				 LastEraseAt[Half] >= 17.5 && LastEraseAt[Half] <= 21.5);
	}
	TestTrue(FString::Printf(TEXT("**near it, it Smashes (%d) and never shoots (%d)**"), Begun[0][FNexus::SmashAbility],
							 Begun[0][FNexus::BlackShotAbility]),
			 Begun[0][FNexus::SmashAbility] >= 3 && Begun[0][FNexus::BlackShotAbility] == 0);
	TestTrue(FString::Printf(TEXT("**far from it, it shoots (%d) and never Smashes (%d)**"),
							 Begun[1][FNexus::BlackShotAbility], Begun[1][FNexus::SmashAbility]),
			 Begun[1][FNexus::BlackShotAbility] >= 3 && Begun[1][FNexus::SmashAbility] == 0);
	TestTrue(FString::Printf(TEXT("**three wedges burn at once, or four for a moment (%d)**"), MostBurning),
			 MostBurning == 3 || MostBurning == 4);
	AddInfo(FString::Printf(TEXT("NEXUS MINUTE: near, Erase %d, Smash %d, Black Shot %d; far, %d, %d, %d; the last Erases "
								 "begun %.2f s and %.2f s into their halves; at most %d wedges; the player lost %.0f"),
							Begun[0][0], Begun[0][1], Begun[0][2], Begun[1][0], Begun[1][1], Begun[1][2], LastEraseAt[0],
							LastEraseAt[1], MostBurning, 1.0e6f - Fight.PlayersHealth()));
	return true;
}

// ---------------------------------------------------------------------------
// The wedge of ground, which belongs to nobody's fight
// ---------------------------------------------------------------------------

/**
 * A wedge of ground is the slice asked for and nothing else: what it says it covers, whom its burn finds, and the cone it
 * is drawn as, in its owner's damage type's colour, kept until the ground goes. A wedge with no length, no angle, no time
 * or no direction across the floor is refused. A Gatekeeper owns it, so none of it is the Nexus's. Prints "WEDGE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGroundWedgeTest,
	"Cataclysm.VoidNexusFight.AWedgeOfGroundCoversItsAngleAndNothingElseAndIsDrawnAsOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGroundWedgeTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusFightTest;

	FNexusFight Fight(*this);
	ACataclysmGatekeeperCharacter* Owner = Fight.Player ? Fight.Stand<ACataclysmGatekeeperCharacter>() : nullptr;
	if (!TestNotNull(TEXT("set-up: a Gatekeeper to own it"), Owner))
	{
		return false;
	}
	Owner->DetachFromControllerPendingDestroy();
	Fight.GiveThePlayerHealth();
	const FVector Middle = Fight.Room.Floor->GetActorLocation();
	const auto Lay = [Owner, Middle](const FVector& Facing, float Length, float Angle, float Seconds)
	{ return ACataclysmGroundZone::SpawnWedge(Owner, Middle, Facing, Length, Angle, Seconds, 10.0f); };

	const FVector Along(1.0, 0.0, 0.0);
	TestNull(TEXT("**none with no length**"), Lay(Along, 0.0f, 40.0f, 5.0f));
	TestNull(TEXT("**none with no angle**"), Lay(Along, 1000.0f, 0.0f, 5.0f));
	TestNull(TEXT("**none for no time**"), Lay(Along, 1000.0f, 40.0f, 0.0f));
	TestNull(TEXT("**none pointing straight up**"), Lay(FVector::UpVector, 1000.0f, 40.0f, 5.0f));

	// TOWARDS BEARING 90, AND WITH A SLOPE THAT IS IGNORED.
	ACataclysmGroundZone* Wedge = Lay(FVector(0.0, 3.0, 2.0), 1000.0f, 40.0f, 5.0f);
	if (!TestNotNull(TEXT("**and one of 40 degrees and 10 m**"), Wedge))
	{
		return false;
	}
	struct FPoint
	{
		double Bearing;
		double Along;
		bool bInside;
	};
	const FPoint Points[] = {{90.0, 500.0, true}, {71.0, 500.0, true},	 {109.0, 990.0, true},	{69.0, 500.0, false},
							 {111.0, 990.0, false}, {90.0, 1010.0, false}, {270.0, 100.0, false}, {0.0, 300.0, false}};
	for (const FPoint& Point : Points)
	{
		TestTrue(FString::Printf(TEXT("**it covers %.0f degrees at %.0f cm: %s**"), Point.Bearing, Point.Along,
								 Point.bInside ? TEXT("yes") : TEXT("no")),
				 Wedge->Covers(Fight.Room.At(Point.Bearing, Point.Along, 0.0)) == Point.bInside);
	}

	// A BODY COUNTS WHERE ITS EDGE TOUCHES THE WEDGE'S, as in every cone search: 42 cm is 4.8 degrees at 5 m.
	const auto FoundAt = [&Fight, Wedge](double Bearing)
	{
		Fight.PutThePlayer(Bearing, 500.0);
		Wedge->Sweep();
		return Wedge->LastSweepCount;
	};
	TestEqual(TEXT("**its burn finds a player in its middle**"), FoundAt(90.0), 1);
	TestEqual(TEXT("**and one whose edge is over its edge, 3 degrees outside**"), FoundAt(113.0), 1);
	TestEqual(TEXT("**and none 6 degrees outside**"), FoundAt(116.0), 0);

	ACataclysmTelegraphMarker* Drawn = Wedge->GetHazardMarker();
	FLinearColor Primary, Secondary;
	const bool bKnown = UCataclysmElementVisuals::ColoursFor(Owner->DamageType, Primary, Secondary);
	if (TestNotNull(TEXT("**it is drawn on the floor**"), Drawn))
	{
		TestTrue(TEXT("**as a cone of 40 degrees and 10 m, as ground that hurts now**"),
				 Drawn->IsCone() && Drawn->bIsGroundHazard && Drawn->AngleDegrees == 40.0f && Drawn->RadiusCm == 1000.0f
					 && Drawn->WindUpSeconds == 0.0f && Drawn->GetLifeSpan() == 0.0f);
		TestTrue(TEXT("**in its owner's damage type's colour**"), bKnown && Drawn->HazardColour.Equals(Primary, 0.001f));
		TestTrue(TEXT("**turned the way it points**"), Drawn->GetActorForwardVector().Y > 0.9999);
		// ITS OUTER TENTH BURNS AS THE REST DOES, and a circle's pattern fades there.
		const UMaterialInstanceDynamic* const Paint =
			Drawn->GetHazardPicture() ? Cast<UMaterialInstanceDynamic>(Drawn->GetHazardPicture()->GetDecalMaterial()) : nullptr;
		FLinearColor EdgeScale(-1.0f, -1.0f, -1.0f, -1.0f);
		TestTrue(TEXT("**and at full strength to its far edge**"),
				 Drawn->bHazardDrawnWithItsOwnMaterial && Paint
					 && Paint->GetVectorParameterValue(FMaterialParameterInfo(TEXT("EdgeScale")), EdgeScale)
					 && EdgeScale.R == 0.0f && EdgeScale.G == 0.0f);
	}
	const TWeakObjectPtr<ACataclysmGroundZone> Ground = Wedge;
	const TWeakObjectPtr<ACataclysmTelegraphMarker> Picture = Drawn;
	CataclysmTestWorld::RunClock(Fight.Room.World, 5.2f);
	TestFalse(TEXT("**after its 5 seconds the ground is gone**"), Ground.IsValid());
	TestFalse(TEXT("**and its drawing with it**"), Picture.IsValid());
	AddInfo(FString::Printf(TEXT("WEDGE: %d points asked, drawn in %s"), static_cast<int32>(UE_ARRAY_COUNT(Points)),
							*Primary.ToString()));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
