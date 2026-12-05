// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Tests for the cone-shaped wind-up marker: a sweep of an angle is drawn as that angle, so the player is not told to
 * leave ground nothing strikes. Issue #3037, slice S4, for the Psyker's Mind Lash (a 120 degree cone, 3 m out).
 */
namespace CataclysmConeMarkerTest
{
	static void TearDown(UWorld* World)
	{
		if (World)
		{
			World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	}

	static AActor* SpawnCaster(UWorld* World)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmEnemyCharacter>(ACataclysmEnemyCharacter::StaticClass(),
														   FVector(0.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
	}

	/** The fill's vertices, where they are in the world. */
	static TArray<FVector> WorldVerticesOf(const UProceduralMeshComponent* Component)
	{
		TArray<FVector> Out;
		const FProcMeshSection* Section = Component ? const_cast<UProceduralMeshComponent*>(Component)->GetProcMeshSection(0) : nullptr;
		if (!Section)
		{
			return Out;
		}
		const FTransform ToWorld = Component->GetComponentTransform();
		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
		{
			Out.Add(ToWorld.TransformPosition(Vertex.Position));
		}
		return Out;
	}
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmConeMarkerCoversItsAngleAndItsRadius,
	"Cataclysm.ConeMarker.ItCoversItsAngleAndItsRadiusAndNothingBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConeMarkerCoversItsAngleAndItsRadius::RunTest(const FString&)
{
	using namespace CataclysmConeMarkerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	AActor* Caster = SpawnCaster(World);
	if (!Caster)
	{
		AddError(TEXT("could not spawn a caster"));
		return false;
	}

	// FACING +Y, so a fan that ignored the facing (built along +X) would fail the angle check below.
	constexpr float Radius = 300.0f;
	constexpr float Angle = 120.0f;
	const FVector Apex(1000.0f, 2000.0f, 0.0f);
	ACataclysmTelegraphMarker* Marker =
		ACataclysmTelegraphMarker::ShowCone(Caster, Apex, FVector(0.0f, 1.0f, 0.0f), Radius, Angle, 1.26f);
	if (!TestNotNull(TEXT("a 120 degree cone of 3 m is drawn"), Marker))
	{
		return false;
	}

	TestTrue(TEXT("it says it is a cone"), Marker->IsCone());
	TestFalse(TEXT("and not a lane"), Marker->IsLane());
	TestEqual(TEXT("its angle is the one asked for"), Marker->AngleDegrees, Angle);
	TestEqual(TEXT("its radius is the one asked for"), Marker->RadiusCm, Radius);

	const TArray<FVector> Vertices = WorldVerticesOf(Marker->GetConePatch());
	if (!TestEqual(TEXT("its fill is a fan of 24 triangles: the apex and 25 points on the arc"), Vertices.Num(),
			2 + FMath::CeilToInt(Angle / ACataclysmTelegraphMarker::ConeDegreesPerTriangle)))
	{
		return false;
	}

	const FVector Placed = Marker->GetActorLocation();
	TestEqual(TEXT("**the fan's first point is the apex, where the creature stands**"),
		FVector::Dist2D(Vertices[0], Placed), 0.0, 0.5);

	float Widest = 0.0f;
	for (int32 Index = 1; Index < Vertices.Num(); ++Index)
	{
		const FVector Out = Vertices[Index] - Vertices[0];
		TestEqual(*FString::Printf(TEXT("point %d on the arc is 3 m from the apex"), Index), Out.Size2D(), static_cast<double>(Radius),
			0.5);
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Out.GetSafeNormal2D(),
			FVector(0.0f, 1.0f, 0.0f))));
		Widest = FMath::Max(Widest, Off);
	}
	TestEqual(TEXT("**the arc reaches 60 degrees either side of the facing, and no further**"), Widest, Angle / 2.0f,
		0.1f);
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmConeMarkerIsRefusedWhenThereIsNothingToDraw,
	"Cataclysm.ConeMarker.ItIsRefusedWhenThereIsNothingToDraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConeMarkerIsRefusedWhenThereIsNothingToDraw::RunTest(const FString&)
{
	using namespace CataclysmConeMarkerTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	AActor* Caster = SpawnCaster(World);
	if (!Caster)
	{
		AddError(TEXT("could not spawn a caster"));
		return false;
	}
	const FVector Forward(1.0f, 0.0f, 0.0f);

	TestNull(TEXT("a radius under the circle's 1 m floor is refused, as a circle's is"),
		ACataclysmTelegraphMarker::ShowCone(Caster, FVector::ZeroVector, Forward,
			ACataclysmTelegraphMarker::SmallestUsefulRadiusCm - 1.0f, 120.0f, 1.0f));
	TestNull(TEXT("an angle of nought is refused"),
		ACataclysmTelegraphMarker::ShowCone(Caster, FVector::ZeroVector, Forward, 300.0f, 0.0f, 1.0f));
	TestNull(TEXT("an angle above a full turn is refused"),
		ACataclysmTelegraphMarker::ShowCone(Caster, FVector::ZeroVector, Forward, 300.0f, 361.0f, 1.0f));
	TestNull(TEXT("a facing with no floor-plane direction is refused"),
		ACataclysmTelegraphMarker::ShowCone(Caster, FVector::ZeroVector, FVector(0.0f, 0.0f, 1.0f), 300.0f, 120.0f,
			1.0f));

	// AND THE CONTROL: the same call with a usable figure draws.
	TestNotNull(TEXT("while 3 m at 120 degrees facing forward draws"),
		ACataclysmTelegraphMarker::ShowCone(Caster, FVector::ZeroVector, Forward, 300.0f, 120.0f, 1.0f));
	return true;
}

// --------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCataclysmConeMarkerDreadCleaveIsStillACircle,
	"Cataclysm.ConeMarker.DreadCleaveIsStillDrawnAsACircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConeMarkerDreadCleaveIsStillACircle::RunTest(const FString&)
{
	using namespace CataclysmConeMarkerTest;

	// THE GATEKEEPER'S SWEEP IS LEFT AS IT WAS in this change: moving it to the cone is queued separately. This test
	// is the one to change when it moves.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!World)
	{
		AddError(TEXT("could not make a world"));
		return false;
	}
	ON_SCOPE_EXIT { TearDown(World); };

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmGatekeeperCharacter* Boss = World->SpawnActor<ACataclysmGatekeeperCharacter>(
		ACataclysmGatekeeperCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	ACataclysmEnemyCharacter* Player = World->SpawnActor<ACataclysmEnemyCharacter>(
		ACataclysmEnemyCharacter::StaticClass(), FVector(30000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
	ACataclysmEnemyController* Brain = Boss ? Cast<ACataclysmEnemyController>(Boss->GetController()) : nullptr;
	if (!Boss || !Player || !Brain)
	{
		AddError(TEXT("could not spawn a Gatekeeper with its controller and something for it to fight"));
		return false;
	}
	Boss->SetHealth(1000.0f);
	Player->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Player->SetHealth(100000.0f);
	Player->SetActorLocation(FVector(100.0f, 0.0f, 0.0f));

	Brain->Think();
	if (!TestEqual(TEXT("set-up: close up, it winds up Dread Cleave"), Brain->WindingUpAbility,
			(int32)ACataclysmGatekeeperCharacter::DreadCleaveAbility))
	{
		return false;
	}
	const ACataclysmTelegraphMarker* Marker = Brain->WindUpMarker.Get();
	if (!TestNotNull(TEXT("set-up: Dread Cleave draws a marker"), Marker))
	{
		return false;
	}
	TestFalse(TEXT("**Dread Cleave's marker is still a circle**"), Marker->IsCone());
	TestEqual(TEXT("of the sweep's radius"), Marker->RadiusCm, ACataclysmGatekeeperCharacter::DreadCleaveRadiusCm);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
