// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmTerrain.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Pits and thickets are drawn on the floor, as round fissures have been since 2026-12-12. The owner, 2026-12-12: "yes,
 * draw them". Each is a flat disc of its own area in the telegraph markers' material, with no collision and no
 * navigation, in its own colour: a pit indigo (`4A3B8C`) and a thicket sea green (`2E8B57`), ruled by the coordinating
 * session as placeholders open to the owner; a fissure keeps its dark ember red (`C0391B`).
 *
 * EVERY TEST HAS ITS OWN WORLD. Each terrain is spawned directly with `ACataclysmTerrain::Spawn`, at one point, as every
 * skill that leaves a pit or a thicket leaves it, by an owner standing at the origin.
 */
namespace CataclysmTerrainDrawingTest
{
	constexpr float Metre = 100.0f;

	/** The colour a drawing's material was given, read off its dynamic instance; false when there is none. */
	bool ColourOf(const UStaticMeshComponent* Drawing, FLinearColor& Out)
	{
		const UMaterialInstanceDynamic* Paint =
			Drawing ? Cast<UMaterialInstanceDynamic>(Drawing->GetMaterial(0)) : nullptr;
		return Paint && Paint->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Colour")), Out);
	}

	/**
	 * Spawn `Kind` of `RadiusMetres` at `Where`, by `Owner`, and check it is drawn as a disc of its area centred under it,
	 * shown, with no collision and no navigation, in `Expected`, and with no crack strip.
	 */
	void ChecksADisc(FAutomationTestBase& Test, UWorld* World, AActor* Owner, ECataclysmTerrainKind Kind,
					 const FVector& Where, float RadiusMetres, const FLinearColor& Expected, const TCHAR* Named)
	{
		const ACataclysmTerrain* Left = ACataclysmTerrain::Spawn(
			Owner, Kind, Where, Where, RadiusMetres * Metre, /*Duration=*/6.0f, /*HoldSeconds=*/1.0f);
		if (!Test.TestNotNull(*FString::Printf(TEXT("set-up: a %s is left"), Named), Left))
		{
			return;
		}
		const UStaticMeshComponent* Crack = Left->CrackDrawing();
		Test.TestTrue(*FString::Printf(TEXT("a %s shows no crack strip"), Named), !Crack || !Crack->IsVisible());
		const UStaticMeshComponent* Round = Left->DiscDrawing();
		if (!Test.TestNotNull(*FString::Printf(TEXT("A %s HAS A DRAWING"), Named), Round))
		{
			return;
		}
		Test.TestTrue(*FString::Printf(TEXT("A %s IS DRAWN: shown, with a mesh on it"), Named),
					  Round->IsVisible() && Round->GetStaticMesh() != nullptr);
		const FVector Scale = Round->GetComponentScale();
		Test.TestEqual(*FString::Printf(TEXT("as a disc %.0f m across, twice its radius"), 2.0f * RadiusMetres),
					   static_cast<float>(Scale.X), 2.0f * RadiusMetres, 0.01f);
		Test.TestEqual(TEXT("the same across the other way"), static_cast<float>(Scale.Y), 2.0f * RadiusMetres, 0.01f);
		Test.TestEqual(TEXT("centred under it"),
					   static_cast<float>(FVector::Dist2D(Round->GetComponentLocation(), Where)), 0.0f, 1.0f);
		Test.TestEqual(TEXT("with no collision"), Round->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		Test.TestFalse(TEXT("and no effect on navigation"), Round->CanEverAffectNavigation());
		FLinearColor Painted;
		if (Test.TestTrue(TEXT("its material carries a colour"), ColourOf(Round, Painted)))
		{
			Test.TestTrue(*FString::Printf(TEXT("IN ITS OWN COLOUR, %s (it is %s)"), *Expected.ToFColorSRGB().ToHex(),
										   *Painted.ToFColorSRGB().ToHex()),
						  Painted.Equals(Expected, 0.002f));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPitDrawnTest,
	"Cataclysm.TerrainDrawing.APitIsDrawnAsAnIndigoDiscOfItsArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A 5 m pit, Open Grave's and Crater's size, 3 m along +X: a disc 10 m across centred under it, in indigo. */
bool FCataclysmPitDrawnTest::RunTest(const FString&)
{
	using namespace CataclysmTerrainDrawingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Owner = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ChecksADisc(*this, World, Owner, ECataclysmTerrainKind::Pit, FVector(3.0f * Metre, 0.0f, 0.0f), 5.0f,
				FLinearColor::FromSRGBColor(FColor(0x4A, 0x3B, 0x8C)), TEXT("pit"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThicketDrawnTest,
	"Cataclysm.TerrainDrawing.AThicketIsDrawnAsASeaGreenDiscOfItsArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A 12 m thicket, Thicket's own size, at the origin: a disc 24 m across centred under it, in sea green. */
bool FCataclysmThicketDrawnTest::RunTest(const FString&)
{
	using namespace CataclysmTerrainDrawingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Owner = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ChecksADisc(*this, World, Owner, ECataclysmTerrainKind::Thicket, FVector::ZeroVector, 12.0f,
				FLinearColor::FromSRGBColor(FColor(0x2E, 0x8B, 0x57)), TEXT("thicket"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTerrainDrawingControlTest,
	"Cataclysm.TerrainDrawing.AWallIsNotDrawnFlatAndAFissureKeepsItsEmberRed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. A 2 m round fissure is still drawn as a disc in its dark ember red, `ACataclysmTerrain::CrackColour`. A wall
 * along 5 m shows neither a disc nor a crack strip: it is drawn by its own geometry. And the three colours differ.
 */
bool FCataclysmTerrainDrawingControlTest::RunTest(const FString&)
{
	using namespace CataclysmTerrainDrawingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Owner = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ChecksADisc(*this, World, Owner, ECataclysmTerrainKind::Fissure, FVector(0.0f, 10.0f * Metre, 0.0f), 2.0f,
				ACataclysmTerrain::CrackColour(), TEXT("fissure"));

	const FVector WallFrom(0.0f, -10.0f * Metre, 0.0f);
	const ACataclysmTerrain* Wall = ACataclysmTerrain::Spawn(
		Owner, ECataclysmTerrainKind::Wall, WallFrom, WallFrom + FVector(5.0f * Metre, 0.0f, 0.0f), 1.0f * Metre,
		/*Duration=*/6.0f, /*HoldSeconds=*/0.0f);
	if (TestNotNull(TEXT("set-up: a wall is raised"), Wall))
	{
		const UStaticMeshComponent* Round = Wall->DiscDrawing();
		const UStaticMeshComponent* Crack = Wall->CrackDrawing();
		TestTrue(TEXT("control: a wall shows no disc"), !Round || !Round->IsVisible());
		TestTrue(TEXT("control: nor a crack strip"), !Crack || !Crack->IsVisible());
	}

	const FLinearColor Pit = ACataclysmTerrain::ColourOf(ECataclysmTerrainKind::Pit);
	const FLinearColor Thicket = ACataclysmTerrain::ColourOf(ECataclysmTerrainKind::Thicket);
	const FLinearColor Fissure = ACataclysmTerrain::ColourOf(ECataclysmTerrainKind::Fissure);
	TestFalse(TEXT("the pit's colour is not the fissure's"), Pit.Equals(Fissure, 0.05f));
	TestFalse(TEXT("the thicket's is not the fissure's"), Thicket.Equals(Fissure, 0.05f));
	TestFalse(TEXT("nor the pit's"), Thicket.Equals(Pit, 0.05f));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
