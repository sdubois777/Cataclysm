// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Dungeon/CataclysmArenaGate.h"
#include "Dungeon/CataclysmBreakablePillar.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonLook.h"
#include "Dungeon/CataclysmFloorBrief.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Each Cataclysm's dungeons have a floor and walls of their own. Issues #810 and #573.
 *
 * The colours themselves -- their brightness, how far apart they are, that none is like a hazard -- and that the table
 * is the design document's are checked in `tools/tests/test_dungeon_looks.py`. These check that the right look reaches
 * every surface of a floor, and that the assets the game asks for are there.
 */

namespace CataclysmDungeonLookTest
{
	using Looks = FCataclysmDungeonLooks;

	/** The dungeon material `Drawn` is, or null for any other. */
	UMaterialInstanceDynamic* LookOn(const UPrimitiveComponent* Drawn, int32 Section = 0)
	{
		UMaterialInstanceDynamic* Worn = Drawn ? Cast<UMaterialInstanceDynamic>(Drawn->GetMaterial(Section)) : nullptr;
		const FString From = Worn && Worn->Parent ? Worn->Parent->GetPathName() : FString();
		return From == Looks::GroundMaterialPath || From == Looks::WallMaterialPath ? Worn : nullptr;
	}

	bool IsColour(UMaterialInstanceDynamic& Worn, const TCHAR* Parameter, const TCHAR* Hex)
	{
		return Worn.K2_GetVectorParameterValue(Parameter).Equals(FLinearColor::FromSRGBColor(FColor::FromHex(Hex)), 0.0001f);
	}

	/** Whether `Worn` is drawn as `Surface` of `Look`: its pattern and every colour. */
	bool Wears(UMaterialInstanceDynamic* Worn, const FCataclysmDungeonLook& Look, const FCataclysmLookSurface& Surface)
	{
		const UTexture* Pattern = Worn ? Worn->K2_GetTextureParameterValue(Looks::PatternParameter) : nullptr;
		return Pattern && Pattern->GetName() == Look.Pattern
			&& IsColour(*Worn, Looks::SurfaceColourParameter, Surface.SurfaceHex)
			&& IsColour(*Worn, Looks::GapColourParameter, Surface.GapHex)
			&& IsColour(*Worn, Looks::GlowColourParameter, Look.GlowHex)
			&& FMath::IsNearlyEqual(Worn->K2_GetScalarParameterValue(Looks::DriftParameter), Look.Drift, 0.0001f)
			&& FMath::IsNearlyEqual(Worn->K2_GetScalarParameterValue(Looks::BrightnessParameter), 1.0f, 0.0001f);
	}

	/** Whether the ground and the walls of `Floor`, and of its hidden chamber, are drawn as `Sender`'s. */
	bool FloorWears(const ACataclysmDungeonFloor& Floor, ECataclysmType Sender)
	{
		const FCataclysmDungeonLook& Look = Looks::Of(Sender);
		return Look.Sender == Sender && Wears(LookOn(Floor.Ground), Look, Look.Ground)
			&& Wears(LookOn(Floor.Walls), Look, Look.Walls)
			&& Floor.ChamberGround->GetMaterial(0) == Floor.Ground->GetMaterial(0)
			&& Floor.ChamberWalls->GetMaterial(0) == Floor.Walls->GetMaterial(0);
	}

	/** A floor of `Layout` at the origin, dressed in `Sender`'s look and then built, or null. */
	ACataclysmDungeonFloor* DressedFloor(UWorld* World, ECataclysmFloorLayout Layout, ECataclysmType Sender)
	{
		ACataclysmDungeonFloor* Floor =
			World ? World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator) : nullptr;
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = Layout;
		return Floor && Looks::Wear(*Floor, Sender) && Floor->Build(FCataclysmFloorGenerator::Generate(Request)) ? Floor
																												 : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookEveryOneHasItsOwnTest,
	"Cataclysm.DungeonLook.EveryCataclysmHasALookOfItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookEveryOneHasItsOwnTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonLookTest;

	TestEqual(TEXT("there are eight looks"), Looks::All().Num(), 8);
	TSet<FString> Patterns;
	TSet<FString> Grounds;
	for (int32 Value = static_cast<int32>(ECataclysmType::Demonic); Value <= static_cast<int32>(ECataclysmType::Void); ++Value)
	{
		const ECataclysmType Sender = static_cast<ECataclysmType>(Value);
		const FCataclysmDungeonLook& Look = Looks::Of(Sender);
		const FString Name = StaticEnum<ECataclysmType>()->GetNameStringByValue(Value);
		TestEqual(*FString::Printf(TEXT("**%s has a row of its own**"), *Name), Look.Sender, Sender);
		TestTrue(*FString::Printf(TEXT("%s's surface is not smooth enough to be a mirror"), *Name),
				 Look.SurfaceRoughness >= Looks::SmoothestRoughness && Look.GapRoughness >= Looks::SmoothestRoughness);
		Patterns.Add(Look.Pattern);
		Grounds.Add(Look.Ground.SurfaceHex);
	}
	TestEqual(TEXT("**no two share a pattern**"), Patterns.Num(), 8);
	TestEqual(TEXT("**nor a ground colour**"), Grounds.Num(), 8);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookAssetsTest,
	"Cataclysm.DungeonLook.TheTwoMaterialsTakeEveryParameterAndAreMarkedForTheFloorsInstancedBlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookAssetsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonLookTest;

	for (const TCHAR* Path : {Looks::GroundMaterialPath, Looks::WallMaterialPath})
	{
		UMaterialInterface* Made = LoadObject<UMaterialInterface>(nullptr, Path);
		if (!TestNotNull(*FString::Printf(TEXT("**%s is in this checkout**"), Path), Made))
		{
			continue;
		}
		// WITHOUT THE MARK a packaged game draws the engine's default material on the blocks, and nothing in the editor
		// shows it: the Warlord's stone was lost that way on 2026-12-12.
		const UMaterial* Base = Made->GetMaterial();
		TestTrue(*FString::Printf(TEXT("**%s is marked for instanced meshes**"), Path),
				 Base && Base->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));

		for (const TCHAR* Name : {Looks::SurfaceRoughnessParameter, Looks::GapRoughnessParameter,
								  Looks::GapMetallicParameter, Looks::VariationParameter, Looks::TileParameter,
								  Looks::DriftParameter, Looks::WarpParameter, Looks::BrightnessParameter})
		{
			float Value = 0.0f;
			TestTrue(*FString::Printf(TEXT("%s has the number %s"), Path, Name),
					 Made->GetScalarParameterValue(FName(Name), Value));
		}
		for (const TCHAR* Name : {Looks::SurfaceColourParameter, Looks::GapColourParameter, Looks::GlowColourParameter})
		{
			FLinearColor Value;
			TestTrue(*FString::Printf(TEXT("%s has the colour %s"), Path, Name),
					 Made->GetVectorParameterValue(FName(Name), Value));
		}
		UTexture* Pattern = nullptr;
		TestTrue(*FString::Printf(TEXT("%s has a pattern"), Path),
				 Made->GetTextureParameterValue(FName(Looks::PatternParameter), Pattern));
	}
	for (const FCataclysmDungeonLook& Look : Looks::All())
	{
		const UTexture* Pattern =
			LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), Looks::Folder, Look.Pattern, Look.Pattern));
		TestTrue(*FString::Printf(TEXT("**%s is in this checkout and holds amounts, not colours**"), Look.Pattern),
				 Pattern && !Pattern->SRGB);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookSenderTest,
	"Cataclysm.DungeonLook.AFloorWearsTheLookOfTheCataclysmThatSentTheDungeonAndTheNextOneChangesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookSenderTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonLookTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (!TestNotNull(TEXT("the dungeon game mode spawned"), Mode))
	{
		return false;
	}

	Mode->DungeonCataclysm = ECataclysmType::Pestilence;
	const ACataclysmDungeonFloor* Floor = Mode->BuildFloor();
	if (!TestNotNull(TEXT("set-up: it built a floor"), Floor))
	{
		return false;
	}
	TestTrue(TEXT("**a dungeon Pestilence sent is drawn as Pestilence's**"), FloorWears(*Floor, ECataclysmType::Pestilence));
	const UMaterialInterface* Ground = Floor->Ground->GetMaterial(0);

	Mode->DungeonCataclysm = ECataclysmType::Famine;
	Mode->FloorNumber = 2;
	if (!TestNotNull(TEXT("set-up: it built another"), Mode->BuildFloor()))
	{
		return false;
	}
	TestTrue(TEXT("**and the next one, sent by Famine, as Famine's**"), FloorWears(*Floor, ECataclysmType::Famine));
	TestTrue(TEXT("with the same material repainted, not one more for every floor"), Floor->Ground->GetMaterial(0) == Ground);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookNobodyTest,
	"Cataclysm.DungeonLook.ADungeonNobodySentIsDrawnAsDemonics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookNobodyTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonLookTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	const ACataclysmDungeonFloor* Floor = Mode ? Mode->BuildFloor() : nullptr;
	if (!TestNotNull(TEXT("set-up: it built a floor"), Floor))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: nobody sent it"), Mode->DungeonCataclysm, ECataclysmType::None);
	TestTrue(TEXT("**it is drawn as Demonic's, whose damage its creatures deal**"),
			 FloorWears(*Floor, ECataclysmType::Demonic));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookArenaTest,
	"Cataclysm.DungeonLook.ABossesArenaIsDrawnAsItsOwnCataclysmsAndNotTheDungeons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookArenaTest::RunTest(const FString& Parameters)
{
	FCataclysmFloorBrief Brief;
	Brief.Cataclysm = ECataclysmType::Void;
	TestEqual(TEXT("CONTROL: an ordinary floor is whoever sent the dungeon's"), FCataclysmDungeonLooks::SenderFor(Brief),
			  ECataclysmType::Void);
	Brief.bArena = true;
	Brief.ArenaCataclysm = ECataclysmType::War;
	TestEqual(TEXT("**War's arena is War's, whoever sent the dungeon**"), FCataclysmDungeonLooks::SenderFor(Brief),
			  ECataclysmType::War);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookPillarTest,
	"Cataclysm.DungeonLook.TheRoundRoomAndItsPillarsWearTheWallsLookAndAStruckPillarIsTheSameStoneDarker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookPillarTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonLookTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmDungeonFloor* Floor =
		DressedFloor(World, ECataclysmFloorLayout::CataclysmBossRoom, ECataclysmType::Demonic);
	if (!TestNotNull(TEXT("set-up: a round room in Demonic's look"), Floor))
	{
		return false;
	}
	const FCataclysmDungeonLook& Look = Looks::Of(ECataclysmType::Demonic);
	TestTrue(TEXT("**the round floor is Demonic's ground**"),
			 Wears(LookOn(Floor->RoundRoom, ACataclysmDungeonFloor::RoundRoomFloorSection), Look, Look.Ground));
	TestTrue(TEXT("**the round wall is Demonic's wall**"),
			 Wears(LookOn(Floor->RoundRoom, ACataclysmDungeonFloor::RoundRoomWallSection), Look, Look.Walls));

	const TArray<ACataclysmBreakablePillar*> Pillars = Floor->StandingPillars();
	if (!TestTrue(TEXT("set-up: its pillars stand"), Pillars.Num() >= 2))
	{
		return false;
	}
	ACataclysmBreakablePillar* Struck = Pillars[0];
	TestTrue(TEXT("CONTROL: a standing pillar is drawn as the wall is"), Wears(LookOn(Struck->Shape()), Look, Look.Walls));

	for (const float Wanted : {ACataclysmBreakablePillar::BrightnessAfterOneBlock,
							   ACataclysmBreakablePillar::BrightnessAfterTwoBlocks})
	{
		Struck->TakeABlock();
		UMaterialInstanceDynamic* Worn = LookOn(Struck->Shape());
		if (!TestNotNull(TEXT("**a struck pillar is still drawn with the dungeon's wall material**"), Worn))
		{
			return false;
		}
		TestTrue(TEXT("**in the wall's own colour**"), IsColour(*Worn, Looks::SurfaceColourParameter, Look.Walls.SurfaceHex));
		TestEqual(TEXT("**and darker than a standing one**"), Worn->K2_GetScalarParameterValue(Looks::BrightnessParameter),
				  Wanted, 0.0001f);
	}
	TestTrue(TEXT("**the pillar beside it is not darkened**"), Wears(LookOn(Pillars[1]->Shape()), Look, Look.Walls));
	TestNull(TEXT("CONTROL: a material that is no dungeon look's is left to the old way of darkening"),
			 Looks::Darkened(UMaterial::GetDefaultMaterial(MD_Surface), Struck, 0.4f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDungeonLookGateTest,
	"Cataclysm.DungeonLook.ACrashedArenaGateIsTheSameWallDarkerAndIsAgainAfterItsGlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDungeonLookGateTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDungeonLookTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmDungeonFloor* Floor =
		DressedFloor(World, ECataclysmFloorLayout::CataclysmColosseum, ECataclysmType::War);
	const TArray<ACataclysmArenaGate*> Gates = Floor ? Floor->Gates() : TArray<ACataclysmArenaGate*>();
	if (!TestTrue(TEXT("set-up: the colosseum's gates stand, in War's look"), Gates.Num() > 0))
	{
		return false;
	}
	const FCataclysmDungeonLook& Look = Looks::Of(ECataclysmType::War);
	ACataclysmArenaGate* Gate = Gates[0];
	const UPrimitiveComponent* Bars = Cast<UPrimitiveComponent>(Gate->GetRootComponent());
	TestTrue(TEXT("CONTROL: a whole gate is drawn as the wall is"), Wears(LookOn(Bars), Look, Look.Walls));

	const auto IsDarkened = [this, Bars, &Look](const TCHAR* When)
	{
		UMaterialInstanceDynamic* Worn = LookOn(Bars);
		TestTrue(*FString::Printf(TEXT("**%s it is War's wall at the first crash's brightness**"), When),
				 Worn && IsColour(*Worn, Looks::SurfaceColourParameter, Look.Walls.SurfaceHex)
					 && FMath::IsNearlyEqual(Worn->K2_GetScalarParameterValue(Looks::BrightnessParameter),
											 ACataclysmArenaGate::BrightnessAfterOneCrash, 0.0001f));
	};
	Gate->TakeACrash();
	IsDarkened(TEXT("after a crash"));
	Gate->ShowItWillStop(true);
	TestNull(TEXT("CONTROL: glowing, it is not drawn as a wall at all"), LookOn(Bars));
	Gate->ShowItWillStop(false);
	IsDarkened(TEXT("when its glow ends"));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
