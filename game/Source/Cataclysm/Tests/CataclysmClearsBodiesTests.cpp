// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * "A Leap and a Blink clear a ring of bodies. A Charge does not." The design, section XI, built 2026-12-13 after Blood
 * Bond's elite pinned the owner in a corner. A Leap or a Blink of a character on the player's side passes through
 * hostile creatures for the move only, a wall still stops it, and a move ending inside a creature ends beside it along
 * the line. A creature's own Leap is unchanged (the coordinating session's judgement).
 *
 * THE TESTS USE THE REAL SKILL. A Leap and a Blink are never carried by root motion, which a test world does not run:
 * only a Charge with a `Duration` is (`UCataclysmMovementSkill::BeginAdvance`). Both take the instant swept move in
 * `UCataclysmMovementSkill::ActivateAbility`, so activating the skill makes the move the game makes.
 */
namespace CataclysmClearsBodiesTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float M = 100.0f;

	/** A character on `Team`'s side at `Where`, with 100 attack damage, a mana pool and no critical strikes. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float Health = 1000.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	float HealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	float RadiusOf(const AActor* Actor)
	{
		const ACharacter* Body = Cast<ACharacter>(Actor);
		return Body && Body->GetCapsuleComponent() ? Body->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f;
	}

	/** A movement skill of `Shape` on `Mover`, used once aimed at `Aim`, as a free repeat aims since a test has no cursor. */
	bool MoveAimedAt(AActor* Mover, const TCHAR* Shape, const FVector& Aim)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Mover);
		if (!System)
		{
			return false;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/100, Mover);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmMovementSkill* Move = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Move)
		{
			return false;
		}
		Move->SkillName = TEXT("A test move");
		Move->Params = UCataclysmSkillShapes::ParseParams(Shape);
		Move->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Movement"));
		Move->DamagePercentOverride = 100.0f;
		Move->bFreeRepeat = true;
		Move->FreeRepeatAim = Aim;
		return System->TryActivateAbility(Handle);
	}

	/**
	 * Where a mover on `Team`'s side at the origin got to along X, using a movement skill of `Shape` aimed 6 metres
	 * east, inside a ring of eight hostile creatures standing side by side, each capsule under a centimetre from its
	 * neighbours', so the mover cannot fit between any two. Also whether its moves
	 * still passed through enemies once the use had ended.
	 */
	struct FRingResult
	{
		bool bMade = false;
		float ArrivedX = 0.0f;
		float RingCm = 0.0f;
		float MoverWidthCm = 0.0f;
		float GapCm = 0.0f;
		bool bStillThrough = true;
	};

	FRingResult LeaveARing(const TCHAR* Shape, ECataclysmTeam MoverTeam = ECataclysmTeam::Players)
	{
		FRingResult Result;
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Result;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Mover = BodyAt(World, FVector::ZeroVector, MoverTeam);
		if (!Mover)
		{
			return Result;
		}
		// THE RING'S CREATURES ARE OF THE OTHER SIDE FROM THE MOVER, so they are its enemies either way.
		const ECataclysmTeam RingTeam =
			MoverTeam == ECataclysmTeam::Players ? ECataclysmTeam::Monsters : ECataclysmTeam::Players;
		// AS CLOSE AS EIGHT CAPSULES OF THE SAME SIZE CAN STAND ROUND IT WITHOUT OVERLAPPING EACH OTHER, plus 1 cm: their
		// centres are then 2 r + 0.77 cm apart, and the mover's own 2 r cannot pass between. Until window stuck-w1 the
		// ring was 2 r + 5 cm from the centre: 101 cm, so a 48 cm radius, which put neighbours' capsules about 19 cm into
		// each other, and the engine refused to spawn the creature at 270 degrees ("SpawnActor failed because of
		// collision").
		const float Radius = RadiusOf(Mover);
		const float Ring = FMath::Max(2.0f * Radius + 5.0f, Radius / FMath::Sin(FMath::DegreesToRadians(22.5f)) + 1.0f);
		Result.RingCm = Ring;
		// THE GAP BETWEEN TWO NEIGHBOURS' CAPSULES, which is what the mover would have to fit through: their centres'
		// distance apart, a chord of the ring, less the two radii. The ring's creatures are the mover's own class, so
		// theirs is its radius too.
		Result.MoverWidthCm = 2.0f * Radius;
		Result.GapCm = 2.0f * Ring * FMath::Sin(FMath::DegreesToRadians(22.5f)) - 2.0f * Radius;
		for (int32 Place = 0; Place < 8; ++Place)
		{
			const float Radians = FMath::DegreesToRadians(45.0f * Place);
			if (!BodyAt(World, FVector(FMath::Cos(Radians) * Ring, FMath::Sin(Radians) * Ring, 0.0f), RingTeam))
			{
				return Result;
			}
		}
		Result.bMade = MoveAimedAt(Mover, Shape, FVector(6.0f * M, 0.0f, 0.0f));
		Result.ArrivedX = static_cast<float>(Mover->GetActorLocation().X);
		Result.bStillThrough = Mover->MovesThroughHostiles();
		return Result;
	}

	/** A wall 40 cm thick and 10 m wide whose near face is `NearFaceX` east of the origin. */
	AActor* WallAt(UWorld* World, float NearFaceX)
	{
		const FVector Centre(NearFaceX + 20.0f, 0.0f, 0.0f);
		AActor* Wall = World->SpawnActor<AActor>(Centre, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(20.0f, 5.0f * M, 5.0f * M));
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(Centre);
		return Wall;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLeapLeavesARingTest,
	"Cataclysm.ClearsBodies.APlayersLeapLeavesARingOfCreatures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A character on the player's side inside a ring of eight creatures standing side by side, leaps 6 metres east: it
 * arrives at 6 metres, and its moves no longer pass through enemies once the use has ended. CONTROL: the same ring and an
 * instant Charge of the same range stops against the creature on its line, inside the ring ("A Charge does not").
 * Prints "RING OF BODIES: LEAP".
 */
bool FCataclysmLeapLeavesARingTest::RunTest(const FString&)
{
	using namespace CataclysmClearsBodiesTest;
	const FRingResult Leap = LeaveARing(TEXT("Mode=Leap; Range=6; Radius=1"));
	const FRingResult Charge = LeaveARing(TEXT("Mode=Charge; Range=6; Radius=1"));
	if (!TestTrue(TEXT("set-up: both moves were made"), Leap.bMade && Charge.bMade))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("RING OF BODIES: LEAP: the ring's centres at %.1f cm; the leap arrived at %.1f cm; "
								 "CONTROL: the charge at %.1f cm"),
							Leap.RingCm, Leap.ArrivedX, Charge.ArrivedX));
	AddInfo(FString::Printf(TEXT("RING SIZE: LEAP: the ring's centres %.1f cm from the mover's; %.2f cm between neighbouring "
								 "creatures' capsules, against the mover's own width of %.1f cm"),
							Leap.RingCm, Leap.GapCm, Leap.MoverWidthCm));
	TestTrue(TEXT("set-up: the mover is wider than the gap between any two of the ring"), Leap.GapCm < Leap.MoverWidthCm);
	TestEqual(TEXT("**the leap arrives at 6 metres, through the ring**"), Leap.ArrivedX, 6.0f * M, 5.0f);
	TestFalse(TEXT("and once the use has ended its moves no longer pass through enemies"), Leap.bStillThrough);
	TestTrue(TEXT("CONTROL: an instant charge stops inside the ring"), Charge.ArrivedX < Leap.RingCm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBlinkLeavesARingTest,
	"Cataclysm.ClearsBodies.APlayersBlinkLeavesARingOfCreatures",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same ring and a Blink of 6 metres east: it arrives at 6 metres, and its moves no longer pass through enemies once
 * the use has ended. CONTROL: the instant Charge, as in the Leap's test. Prints "RING OF BODIES: BLINK".
 */
bool FCataclysmBlinkLeavesARingTest::RunTest(const FString&)
{
	using namespace CataclysmClearsBodiesTest;
	const FRingResult Blink = LeaveARing(TEXT("Mode=Blink; Range=6; Radius=1"));
	const FRingResult Charge = LeaveARing(TEXT("Mode=Charge; Range=6; Radius=1"));
	if (!TestTrue(TEXT("set-up: both moves were made"), Blink.bMade && Charge.bMade))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("RING OF BODIES: BLINK: the ring's centres at %.1f cm; the blink arrived at %.1f cm; "
								 "CONTROL: the charge at %.1f cm"),
							Blink.RingCm, Blink.ArrivedX, Charge.ArrivedX));
	AddInfo(FString::Printf(TEXT("RING SIZE: BLINK: the ring's centres %.1f cm from the mover's; %.2f cm between neighbouring "
								 "creatures' capsules, against the mover's own width of %.1f cm"),
							Blink.RingCm, Blink.GapCm, Blink.MoverWidthCm));
	TestTrue(TEXT("set-up: the mover is wider than the gap between any two of the ring"), Blink.GapCm < Blink.MoverWidthCm);
	TestEqual(TEXT("**the blink arrives at 6 metres, through the ring**"), Blink.ArrivedX, 6.0f * M, 5.0f);
	TestFalse(TEXT("and once the use has ended its moves no longer pass through enemies"), Blink.bStillThrough);
	TestTrue(TEXT("CONTROL: an instant charge stops inside the ring"), Charge.ArrivedX < Blink.RingCm);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreaturesLeapUnchangedTest,
	"Cataclysm.ClearsBodies.ACreaturesOwnLeapStillStopsAgainstABody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's judgement of 2026-12-13: the player's side only. A creature leaping 6 metres east past
 * another creature 3 metres ahead is stopped against it, as before, short of 3 metres. A hostile creature's body
 * carries the bit a creature's own pass-through would ignore, so this is the case that would change if the rule
 * reached creatures. Prints "CREATURE LEAP".
 */
bool FCataclysmCreaturesLeapUnchangedTest::RunTest(const FString&)
{
	using namespace CataclysmClearsBodiesTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Mover = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* InTheWay = BodyAt(World, FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	if (!TestTrue(TEXT("set-up: two creatures"), Mover && InTheWay))
	{
		return false;
	}
	Mover->SetAttackDamage(100.0f);
	TestTrue(TEXT("the leap was used"),
			 MoveAimedAt(Mover, TEXT("Mode=Leap; Range=6; Radius=1"), FVector(6.0f * M, 0.0f, 0.0f)));
	const float Arrived = static_cast<float>(Mover->GetActorLocation().X);
	AddInfo(FString::Printf(TEXT("CREATURE LEAP: a creature's leap past another 3 m ahead arrived at %.1f cm"), Arrived));
	TestTrue(TEXT("**a creature's own leap is still stopped short of the creature 3 metres ahead**"), Arrived < 3.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLeapEndsBesideTest,
	"Cataclysm.ClearsBodies.APlayersLeapIntoACreatureEndsBesideItAlongTheLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Leap of the player's side aimed at the centre of a creature 4 metres ahead, which the move passes into, ends beside it
 * on the line: its capsule touching but not inside the creature's, within one 10 cm step, short of 4 metres. The Hollow
 * Step rule, now every Leap's. Prints "LEAP ENDS BESIDE".
 */
bool FCataclysmLeapEndsBesideTest::RunTest(const FString&)
{
	using namespace CataclysmClearsBodiesTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Mover = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* AtTheEnd = BodyAt(World, FVector(4.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	if (!TestTrue(TEXT("set-up: a mover and a creature"), Mover && AtTheEnd))
	{
		return false;
	}
	TestTrue(TEXT("the leap was used"),
			 MoveAimedAt(Mover, TEXT("Mode=Leap; Range=6; Radius=1"), FVector(4.0f * M, 0.0f, 0.0f)));
	const float Apart = FVector::Dist2D(Mover->GetActorLocation(), AtTheEnd->GetActorLocation());
	const float Touching = RadiusOf(Mover) + RadiusOf(AtTheEnd);
	AddInfo(FString::Printf(TEXT("LEAP ENDS BESIDE: at %.1f cm, %.1f cm from the creature's centre; the two radii make "
								 "%.1f"),
							Mover->GetActorLocation().X, Apart, Touching));
	TestTrue(TEXT("it ends outside the creature"), Apart >= Touching - 0.5f);
	TestTrue(TEXT("beside it, within one 10 cm step"), Apart <= Touching + 10.5f);
	TestTrue(TEXT("on the near side, short of 4 metres"), Mover->GetActorLocation().X < 4.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWallStillStopsTest,
	"Cataclysm.ClearsBodies.AWallStillStopsAPlayersLeapAndBlink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A wall whose near face is 3 metres east, and a Leap and a Blink of the player's side aimed 6 metres east, past it:
 * each moved east and stopped on the near side of the wall. The pass-through is for bodies only. Prints "WALL STILL
 * STOPS".
 */
bool FCataclysmWallStillStopsTest::RunTest(const FString&)
{
	using namespace CataclysmClearsBodiesTest;
	float Arrived[2] = {0.0f, 0.0f};
	const TCHAR* const Shapes[2] = {TEXT("Mode=Leap; Range=6; Radius=1"), TEXT("Mode=Blink; Range=6; Radius=1")};
	for (int32 Which = 0; Which < 2; ++Which)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		ACataclysmEnemyCharacter* Mover = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		if (!TestTrue(TEXT("set-up: a mover and a wall"), Mover && WallAt(World, 3.0f * M)))
		{
			return false;
		}
		TestTrue(TEXT("the move was used"), MoveAimedAt(Mover, Shapes[Which], FVector(6.0f * M, 0.0f, 0.0f)));
		Arrived[Which] = static_cast<float>(Mover->GetActorLocation().X);
	}
	AddInfo(FString::Printf(TEXT("WALL STILL STOPS: the wall's near face at 300 cm; the leap arrived at %.1f cm, the "
								 "blink at %.1f cm"),
							Arrived[0], Arrived[1]));
	TestTrue(TEXT("the leap moved east"), Arrived[0] > 50.0f);
	TestTrue(TEXT("**and stopped on the near side of the wall**"), Arrived[0] < 3.0f * M);
	TestTrue(TEXT("the blink moved east"), Arrived[1] > 50.0f);
	TestTrue(TEXT("**and stopped on the near side of the wall**"), Arrived[1] < 3.0f * M);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLeapNoLineHitTest,
	"Cataclysm.ClearsBodies.APlayersLeapStrikesNothingItPassedOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Leap of the player's side, 6 metres east with a 1 metre landing, over a creature standing on its line 3 metres out:
 * it arrives at 6 metres and the creature is not struck. A Leap still strikes only where it lands ("Slam down ... on
 * impact"); a hit along the line stays Hollow Step's. Prints "LEAP PASSES OVER".
 */
bool FCataclysmLeapNoLineHitTest::RunTest(const FString&)
{
	using namespace CataclysmClearsBodiesTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Mover = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* OnTheLine = BodyAt(World, FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	if (!TestTrue(TEXT("set-up: a mover and a creature"), Mover && OnTheLine))
	{
		return false;
	}
	const float Before = HealthOf(OnTheLine);
	TestTrue(TEXT("the leap was used"),
			 MoveAimedAt(Mover, TEXT("Mode=Leap; Range=6; Radius=1"), FVector(6.0f * M, 0.0f, 0.0f)));
	const float Arrived = static_cast<float>(Mover->GetActorLocation().X);
	const float Lost = Before - HealthOf(OnTheLine);
	AddInfo(FString::Printf(TEXT("LEAP PASSES OVER: arrived at %.1f cm; the creature on the line lost %.1f"), Arrived,
							Lost));
	TestEqual(TEXT("**the leap arrives at 6 metres, over the creature**"), Arrived, 6.0f * M, 5.0f);
	TestEqual(TEXT("and the creature it passed over is not struck"), Lost, 0.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
