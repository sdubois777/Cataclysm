// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDebrisBurst.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE BRUTE'S ROCK THROW: its warning is as long as the animation that shows it (issue #416, ruled by the coordinating
 * session on 2026-12-21), and the rock is drawn in the project's own stone (issue #2975).
 */
namespace CataclysmBruteThrowTest
{
	/** Centimetres in a metre, so the distances read as the design's do. */
	constexpr float Metre = 100.0f;

	/**
	 * The rip clip's length. `tools/generate_brute_montages.py` reports it, and
	 * `Cataclysm.Brute.ItsAbilityMontagesAreBuiltCorrectly` holds the asset to it on a machine with the art pack.
	 */
	constexpr float RipSeconds = 1.1333f;

	struct FThrower
	{
		ACataclysmBruteCharacter* Brute = nullptr;
		ACataclysmEnemyController* Brain = nullptr;
	};

	/** A Brute, and an enemy character moved to the players' team 7 m ahead: past the stomp's 3.5 m, inside the throw's 10. */
	FThrower MakeThrower(UWorld* World)
	{
		FThrower Out;
		Out.Brute = World->SpawnActor<ACataclysmBruteCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		Out.Brain = Out.Brute ? Cast<ACataclysmEnemyController>(Out.Brute->GetController()) : nullptr;
		if (ACataclysmEnemyCharacter* Target = World->SpawnActor<ACataclysmEnemyCharacter>(
				FVector(7.0f * Metre, 0.0f, 0.0f), FRotator::ZeroRotator))
		{
			Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Target->SetHealth(1000.0f);
			Target->SetAttackDamage(0.0f);
		}
		return Out;
	}

	/** The one projectile in this world, or null. */
	ACataclysmProjectile* RockIn(UWorld* World)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// T1. The warning, the animation and the moment the rock leaves the hand are one length.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBruteThrowWarningTest,
	"Cataclysm.BruteThrow.ItsWarningIsAsLongAsItsAnimationAndTheRockLeavesThen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The rock leaves the hand 1.67 seconds into the animation, so the warning is 1.67 seconds and the animation plays at the
 * speed it was made at. A Brute with a target 7 metres away begins a throw: after 1 second, which was the whole warning
 * until issue #416, the rock is still in the hand and the circle on the floor; at 1.66 too; at 1.68 it is thrown.
 * CONTROL: the same animation in 1 second would play at 1.67 times its speed. Prints "BRUTE THROW".
 */
bool FCataclysmBruteThrowWarningTest::RunTest(const FString&)
{
	using namespace CataclysmBruteThrowTest;
	constexpr int32 Throw = ACataclysmBruteCharacter::RockThrowAbility;

	const float Animation = RipSeconds + ACataclysmBruteCharacter::StrikeIntoReleaseSecondsFor(Throw);
	const float Warning = ACataclysmBruteCharacter::WindUpSecondsFor(Throw);
	const float Rate = ACataclysmBruteCharacter::MontageRateFor(
		Animation, ACataclysmBruteCharacter::LandsAtSecondsFor(Warning));
	const float RateInOneSecond = ACataclysmBruteCharacter::MontageRateFor(Animation, 1.0f);
	AddInfo(FString::Printf(TEXT("BRUTE THROW: the rock leaves the hand %.3f s into the animation, the warning is %.3f s and "
								 "the animation plays at %.3f times its speed; in 1 s it would play at %.3f"),
							Animation, Warning, Rate, RateInOneSecond));
	TestEqual(TEXT("**the warning is as long as the animation**"), Warning, Animation, 0.01f);
	TestEqual(TEXT("**so the animation plays at the speed it was made at**"), Rate, 1.0f, 0.01f);
	TestEqual(TEXT("CONTROL: in the one second it had it would play at 1.67"), RateInOneSecond, 1.672f, 0.01f);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FThrower Thrower = MakeThrower(World);
	if (!TestNotNull(TEXT("set-up: a Brute's brain"), Thrower.Brain))
	{
		return false;
	}
	Thrower.Brain->Think();
	if (!TestEqual(TEXT("set-up: it begins a throw"), Thrower.Brain->WindingUpAbility, static_cast<int32>(Throw)))
	{
		return false;
	}

	World->TimeSeconds += 1.0;
	TestFalse(TEXT("**after the one second it had, the rock is still in the hand**"), Thrower.Brain->LandWindUpIfDue());
	TestNotNull(TEXT("and its circle is on the floor"), Thrower.Brain->WindUpMarker.Get());
	TestNull(TEXT("and nothing is in the air"), RockIn(World));
	World->TimeSeconds += 0.66;
	TestFalse(TEXT("at 1.66 s still"), Thrower.Brain->LandWindUpIfDue());
	World->TimeSeconds += 0.02;
	TestTrue(TEXT("**by 1.68 s it is thrown**"), Thrower.Brain->LandWindUpIfDue());
	TestNotNull(TEXT("and is in the air"), RockIn(World));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// T2. The rock in the hand, the rock in the air and the hole in the floor are drawn in the project's own stone.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBruteThrowStoneTest,
	"Cataclysm.BruteThrow.TheRockInItsHandInTheAirAndTheHoleAreDrawnInTheProjectsStone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The pack's rock material does not compile for a packaged game, which drew the rock in the engine's default material. The
 * stone is made with or without the art pack: the project's own, painted the rock's colour. An engine cube stands in for the
 * rock and the crater, since a worktree has no pack. CONTROL: the cube's own material is another one.
 */
bool FCataclysmBruteThrowStoneTest::RunTest(const FString&)
{
	using namespace CataclysmBruteThrowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FThrower Thrower = MakeThrower(World);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("set-up: a Brute's brain"), Thrower.Brain) || !TestNotNull(TEXT("set-up: a cube"), Cube)
		|| !TestNotNull(TEXT("set-up: the rock's component"), Thrower.Brute->CarriedRock.Get()))
	{
		return false;
	}
	ACataclysmBruteCharacter* Brute = Thrower.Brute;
	Brute->ResolveBody(/*bIncludeAnimation=*/false);

	const UMaterialInstanceDynamic* Stone = Cast<UMaterialInstanceDynamic>(Brute->RockMaterial.Get());
	if (!TestNotNull(TEXT("**the rock's stone is made, with or without the art pack**"), Stone))
	{
		return false;
	}
	TestEqual(TEXT("**it is the project's own material**"), Stone->Parent ? Stone->Parent->GetPathName() : FString(),
			  FString(ACataclysmBruteCharacter::RockMaterialPath));
	FLinearColor Painted = FLinearColor::Black;
	TestTrue(TEXT("painted the rock's colour"),
			 Stone->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Color")), Painted)
				 && Painted.Equals(FLinearColor(FColor::FromHex(ACataclysmBruteCharacter::RockColourHex)), 0.001f));
	TestTrue(TEXT("CONTROL: the cube's own material is another one"), Cube->GetMaterial(0) != Stone);

	Brute->RockMesh = Cube;
	Brute->DressTheCarriedRock();
	TestTrue(TEXT("**the rock in the hand is drawn in it**"),
			 Brute->CarriedRock->GetStaticMesh() == Cube && Brute->CarriedRock->GetMaterial(0) == Stone);

	Brute->UseEnemyAbility(ACataclysmBruteCharacter::RockThrowAbility, /*Target=*/nullptr, FVector(7.0f * Metre, 0.0f, 0.0f));
	const ACataclysmProjectile* Rock = RockIn(World);
	TestTrue(TEXT("**the rock in the air is drawn in it**"),
			 Rock && Rock->PlaceholderBody && Rock->PlaceholderBody->GetStaticMesh() == Cube
				 && Rock->PlaceholderBody->GetMaterial(0) == Stone);

	// A MOMENT AFTER THE HANDS REACHED THE GROUND: a quarter of a second in with the art pack, 1.395 seconds without it.
	Brute->RockCraterMesh = Cube;
	Thrower.Brain->WindingUpAbility = ACataclysmBruteCharacter::RockThrowAbility;
	Brute->AbilityWindUpBeganAtSeconds =
		static_cast<float>(World->GetTimeSeconds()) - Brute->RipReachesGroundAtSeconds() - 0.1f;
	Brute->bCraterLeftForThisThrow = false;
	Brute->UpdateRipCrater();
	const ACataclysmDebrisBurst* Hole = nullptr;
	for (TActorIterator<ACataclysmDebrisBurst> It(World); It; ++It)
	{
		Hole = *It;
	}
	TestTrue(TEXT("**and so is the hole it came out of**"),
			 Hole && Hole->Pieces.Num() == 1 && Hole->Pieces[0] && Hole->Pieces[0]->GetMaterial(0) == Stone);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
