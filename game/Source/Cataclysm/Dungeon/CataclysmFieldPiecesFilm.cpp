// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Cataclysm.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldSoil.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "Misc/App.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * EVERY PIECE OF WAR'S BATTLEFIELD IN THE GAME: `Cataclysm.FieldPieces <folder>` in the sandbox, for a machine turn (`tools/war_field_pieces.py` starts it).
 *
 * Three stretches of the battlefield's own ground are laid, in the light that was found for it: one with a trench, one without, one that ends at a brow. The
 * pieces stand on them as their drawings have them and are seen from the drawings' camera, which is the game's: 8 m from the ground, looking down by 60
 * degrees. What is larger is seen from farther away, as in its drawing. Then five seconds of the camp's fires and five of the plain's, with nothing held.
 * It ends the game. Not in a shipped game.
 *
 * WHAT IS NOT HERE: the ground under a bridge, which has no bank there, and a brow that is not straight. Both belong to the ground and come with its floor.
 */
namespace CataclysmFieldPiecesFilm
{
	constexpr int32 FramesBefore = 240;
	constexpr int32 FramesAfterAChange = 90;
	constexpr int32 FramesAFileRests = 12;
	constexpr int32 MostFramesForAFile = 1800;
	constexpr int32 GameFramesASecond = 60;
	constexpr int32 FilmSeconds = 5;
	const TCHAR* const Filmed[] = {TEXT("camp_3"), TEXT("edge")};

	/** The light that `Cataclysm.FieldStrip` found on 2027-01-01, where it goes, and how light the sky in the water is. */
	constexpr float SunLux = 1.815f;
	constexpr float SkyLight = 8.360f;
	constexpr float SkyInWater = 0.0662f;
	const FLinearColor SunColour(0.922f, 0.939f, 1.000f);
	const FLinearColor SkyColour(1.000f, 0.611f, 0.390f);
	const FVector SunGoes(0.20, 0.70, -0.62);

	constexpr float SideCm = 2400.0f;

	enum class EStage : uint8
	{
		Trench,
		Yard,
		Brow,
		Count,
	};

	/** Where the corner of each stretch lies in the sandbox: far from everything and from the plain below the brow. And the place of it that is the middle of the drawings. */
	const FVector Corners[] = {FVector(110000.0, 100000.0, 2500.0), FVector(110000.0, 60000.0, 2500.0), FVector(60000.0, 60000.0, 2500.0)};
	const FVector2D Middles[] = {FVector2D(1295.0, 1200.0), FVector2D(1000.0, 1200.0), FVector2D(2215.0, 1200.0)};
	static_assert(UE_ARRAY_COUNT(Corners) == static_cast<int32>(EStage::Count) && UE_ARRAY_COUNT(Middles) == static_cast<int32>(EStage::Count));

	/** A piece: how far away from the drawing's middle, how far to the right, and its yaw. */
	struct FPut
	{
		const TCHAR* Name = TEXT("");
		double Away = 0.0;
		double Right = 0.0;
		double Yaw = 0.0;
	};

	struct FScene
	{
		const TCHAR* Name = TEXT("");
		EStage Stage = EStage::Yard;
		FVector2D Body = FVector2D::ZeroVector;
		double CameraCm = 800.0;
		FVector Focus = FVector::ZeroVector;
		TArray<FPut> Puts;
	};

	TConstArrayView<FScene> Scenes()
	{
		static const FScene All[] = {
		{TEXT("trench"), EStage::Trench, FVector2D(0, -60), 800.0, FVector(0, 0, 90), {
			{TEXT("side_boards_2"), 405, -560, 0}, {TEXT("floor_boards_1"), 405, -560, 0}, {TEXT("strut_1"), 405, -560, 0}, {TEXT("side_wicker_1"), 405, -160, 0}, {TEXT("floor_boards_2"), 405, -160, 0},
			{TEXT("side_slid"), 405, 240, 0}, {TEXT("floor_boards_3"), 405, 240, 0}, {TEXT("side_boards_1"), 405, 640, 0}, {TEXT("floor_boards_2"), 405, 640, 0}, {TEXT("strut_2"), 405, 640, 0},
			{TEXT("cheek_right"), 405, -760, 0}, {TEXT("cheek_left"), 405, 840, 0}, {TEXT("boards_in_earth_1"), 405, -960, 0}, {TEXT("boards_in_earth_2"), 405, -1360, 0}, {TEXT("basket_1"), 528, -692, -185},
			{TEXT("basket_2"), 541, -618, -138}, {TEXT("basket_3"), 531, -550, -18}, {TEXT("basket_2"), 536, 45, -84}, {TEXT("basket_3"), 543, 108, -323}, {TEXT("basket_1"), 535, 177, -177},
			{TEXT("stakes_1"), 557, -250, 0}, {TEXT("stakes_2"), 557, 330, 0}}},
		{TEXT("trench_2"), EStage::Trench, FVector2D(0, -60), 800.0, FVector(0, 0, 90), {
			{TEXT("side_wicker_2"), 405, -560, 0}, {TEXT("floor_boards_2"), 405, -560, 0}, {TEXT("strut_2"), 405, -560, 0}, {TEXT("side_boards_1"), 405, -160, 0}, {TEXT("floor_boards_3"), 405, -160, 0},
			{TEXT("strut_1"), 405, -160, 0}, {TEXT("side_boards_3"), 405, 240, 0}, {TEXT("floor_boards_1"), 405, 240, 0}, {TEXT("side_wicker_1"), 405, 640, 0}, {TEXT("floor_boards_2"), 405, 640, 0},
			{TEXT("cheek_right"), 405, -760, 0}, {TEXT("cheek_left"), 405, 840, 0}, {TEXT("boards_in_earth_1"), 405, -960, 0}, {TEXT("boards_in_earth_2"), 405, -1360, 0}, {TEXT("basket_1"), 533, -332, -200},
			{TEXT("basket_2"), 535, -257, -23}, {TEXT("basket_3"), 539, -187, -82}, {TEXT("basket_2"), 530, 249, -7}, {TEXT("basket_3"), 535, 317, -181}, {TEXT("basket_1"), 530, 391, -117},
			{TEXT("stakes_2"), 557, -620, 0}, {TEXT("stakes_3"), 557, 30, 0}}},
		{TEXT("large_sword"), EStage::Yard, FVector2D(180, -118), 800.0, FVector(0, 0, 90), {
			{TEXT("great_sword"), 52, -13, -10}}},
		{TEXT("large_row"), EStage::Yard, FVector2D(-170, 20), 800.0, FVector(0, 0, 90), {
			{TEXT("bombard"), -32, -325, -6}, {TEXT("catapult"), -10, 325, 6}}},
		{TEXT("large_ram"), EStage::Yard, FVector2D(-170, 20), 800.0, FVector(0, 0, 90), {
			{TEXT("ram"), 62, 394, 6}, {TEXT("ram_broken"), 62, -392, -3}}},
		{TEXT("large_trebuchet"), EStage::Yard, FVector2D(-170, 20), 1750.0, FVector(-40, 0, 250), {
			{TEXT("trebuchet"), 53, -480, 0}, {TEXT("trebuchet_broken"), 53, 460, 0}}},
		{TEXT("large_broken_1"), EStage::Yard, FVector2D(-40, -70), 800.0, FVector(0, 0, 90), {
			{TEXT("bombard_broken"), -32, -325, -6}, {TEXT("catapult_broken"), -10, 355, 6}}},
		{TEXT("large_gate"), EStage::Yard, FVector2D(-170, 20), 1400.0, FVector(120, 150, 150), {
			{TEXT("gate"), 230, 0, 0}, {TEXT("palisade_1"), 230, -600, 0}, {TEXT("corner_1"), 230, 600, 0}}},
		{TEXT("large_fence"), EStage::Yard, FVector2D(-60, 20), 800.0, FVector(0, 0, 90), {
			{TEXT("palisade_2"), 300, -500, 0}, {TEXT("palisade_3"), 300, -100, 0}, {TEXT("corner_1"), 300, 300, 0}, {TEXT("palisade_low_1"), -330, -400, 0}, {TEXT("palisade_low_2"), -330, 0, 0},
			{TEXT("corner_2"), -330, 400, 0}}},
		{TEXT("camp_1"), EStage::Yard, FVector2D(80, -20), 800.0, FVector(0, 0, 60), {
			{TEXT("group_barrels"), -150, -230, 0}, {TEXT("group_balls"), -100, 266, 0}, {TEXT("group_stores"), 298, -236, 0}, {TEXT("group_logs"), 289, 195, -17}}},
		{TEXT("camp_2"), EStage::Yard, FVector2D(-190, -130), 800.0, FVector(0, 0, 60), {
			{TEXT("group_standard"), 2, -310, 0}, {TEXT("group_spears"), -86, 72, 0}, {TEXT("group_ridden_down"), 90, 380, 0}}},
		{TEXT("camp_3"), EStage::Yard, FVector2D(-60, 270), 800.0, FVector(0, 0, 60), {
			{TEXT("group_cart"), 4, -392, 0}, {TEXT("group_smithy"), 60, 3, 0}, {TEXT("group_kitchen"), 64, 484, 0}}},
		{TEXT("camp_4"), EStage::Yard, FVector2D(-130, -120), 1000.0, FVector(60, 0, 130), {
			{TEXT("tent_round"), 200, -350, -14}, {TEXT("tent_ridge"), 200, 320, 20}, {TEXT("standard_1"), -20, -30, -6}, {TEXT("standard_2"), -20, 640, 6}}},
		{TEXT("camp_5"), EStage::Yard, FVector2D(-190, -20), 800.0, FVector(0, 0, 60), {
			{TEXT("barrel"), 130, -330, 0}, {TEXT("barrel_lying"), 130, -230, -23}, {TEXT("crate"), 130, -120, -11}, {TEXT("crate_open"), 130, -20, 11}, {TEXT("sack"), 130, 70, 0},
			{TEXT("fire_basket"), 130, 150, 0}, {TEXT("ball"), 130, 230, 0}, {TEXT("wheel"), 130, 330, 0}, {TEXT("shield_round"), -60, -320, 0}, {TEXT("shield_long"), -60, -220, -17},
			{TEXT("helmet"), -60, -130, 0}, {TEXT("spear"), -40, 20, -17}, {TEXT("planks"), -110, 30, 0}, {TEXT("balls"), -60, 250, 0}}},
		{TEXT("camp_6"), EStage::Yard, FVector2D(40, 10), 800.0, FVector(0, 0, 60), {
			{TEXT("trodden_engine"), 260, -240, 0}, {TEXT("trodden_cart"), 260, 260, 0}, {TEXT("trodden_standard"), -130, -220, 0}, {TEXT("trodden_shields"), -130, 220, 0}}},
		{TEXT("groups_1"), EStage::Yard, FVector2D(-330, 0), 800.0, FVector(0, 0, 90), {
			{TEXT("large_smithy"), 130, -430, 0}, {TEXT("large_kitchen"), 130, 430, 0}}},
		{TEXT("groups_2"), EStage::Yard, FVector2D(-330, 0), 800.0, FVector(0, 0, 90), {
			{TEXT("large_train"), 130, -430, 0}, {TEXT("large_arms"), 130, 430, 0}}},
		{TEXT("groups_3"), EStage::Yard, FVector2D(-330, 0), 800.0, FVector(0, 0, 90), {
			{TEXT("large_tent_ridge"), 130, -430, 0}, {TEXT("large_tent_round"), 130, 430, 0}}},
		{TEXT("ways"), EStage::Yard, FVector2D(-170, 0), 800.0, FVector(0, 0, 90), {
			{TEXT("bridge_1"), 120, -600, 0}, {TEXT("bridge_2"), 120, -330, 0}, {TEXT("bridge_3"), 120, -60, 0}, {TEXT("boards_in_earth_1"), 120, 280, 0}, {TEXT("boards_in_earth_2"), 120, 690, 0}}},
		{TEXT("edge"), EStage::Brow, FVector2D(0, 0), 800.0, FVector(0, 0, 90), {
			{TEXT("table"), -145, 370, -3}, {TEXT("standard_2"), -50, 120, -6}, {TEXT("standard_1"), -50, 632, 6}, {TEXT("fire_basket"), -240, 625, 0}, {TEXT("crate"), -205, 155, -29},
			{TEXT("crate"), -263, 174, 17}, {TEXT("planks"), -95, -230, -23}, {TEXT("planks"), -230, -60, 23}, {TEXT("shield_round"), 110, -185, 0}, {TEXT("helmet"), -260, 20, 0},
			{TEXT("group_spears"), -166, -498, 0}, {TEXT("far_end"), 0, 0, 0}}},
		};
		return All;
	}

	struct FFilm
	{
		TWeakObjectPtr<UWorld> World;
		FString Folder;
		double Began = 0.0;
		int32 Frame = 0;
		int32 Scene = INDEX_NONE;
		int32 Part = 0;
		int32 Pictures = 0;
		int32 FilmPictures = 0;
		int32 Missing = 0;
		TOptional<FCataclysmFieldSoil> Dug;
		TWeakObjectPtr<AActor> Standing;
		TWeakObjectPtr<ACameraActor> Camera;
		FCataclysmFieldFires Fires;
		FVector Player = FVector::ZeroVector;
		FString Asked;
		int32 AskedFor = 0;
		int64 AskedSize = -1;
		int32 AskedRests = 0;
	};

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	FCataclysmFieldMarks MarksOf(EStage Stage)
	{
		FCataclysmFieldMarks Made;
		Made.Size = FVector2f(SideCm, SideCm);
		Made.Seed = 21 + static_cast<int32>(Stage);
		switch (Stage)
		{
		case EStage::Trench:
			// SIXTEEN METRES between two filled ways, a cart's track before it, and the crater of the approved picture.
			Made.Trenches.Add({1500.0f, 440.0f, 2040.0f});
			Made.Craters.Add({FVector2f(1085.0f, 560.0f), 150.0f, 62.0f});
			Made.Tracks.Add({{FVector2f(395.0f, 900.0f), FVector2f(875.0f, 1020.0f), FVector2f(1165.0f, 1350.0f), FVector2f(1300.0f, 1760.0f), FVector2f(1500.0f, 2200.0f), FVector2f(2460.0f, 2230.0f)}, 1.0f, 0, 0.5f});
			Made.Walks.Add({{FVector2f(1380.0f, -60.0f), FVector2f(1390.0f, 900.0f), FVector2f(1360.0f, 1600.0f), FVector2f(1480.0f, 2240.0f), FVector2f(2460.0f, 2260.0f)}, 9, 50.0f, 0.3f});
			Made.Walks.Add({{FVector2f(-60.0f, 1500.0f), FVector2f(700.0f, 1420.0f), FVector2f(1300.0f, 300.0f), FVector2f(1700.0f, 220.0f), FVector2f(2460.0f, 200.0f)}, 5, 50.0f, 0.3f});
			break;
		case EStage::Yard:
			Made.Tracks.Add({{FVector2f(730.0f, -60.0f), FVector2f(670.0f, 500.0f), FVector2f(700.0f, 1400.0f), FVector2f(620.0f, 2100.0f), FVector2f(650.0f, 2460.0f)}, 1.0f, 0, 0.4f});
			Made.Tracks.Add({{FVector2f(1850.0f, -60.0f), FVector2f(1820.0f, 800.0f), FVector2f(1880.0f, 1700.0f), FVector2f(1840.0f, 2460.0f)}, 0.7f, 1, 0.3f});
			Made.Walks.Add({{FVector2f(-60.0f, 900.0f), FVector2f(900.0f, 1300.0f), FVector2f(1700.0f, 900.0f), FVector2f(2460.0f, 1300.0f)}, 6, 60.0f, 0.4f});
			Made.Walks.Add({{FVector2f(560.0f, -60.0f), FVector2f(1000.0f, 1100.0f), FVector2f(1500.0f, 2460.0f)}, 4, 50.0f, 0.3f});
			Made.Pools.Add({FVector2f(1550.0f, 260.0f), 110.0f, 8.0f});
			break;
		default:
			Made.Walks.Add({{FVector2f(2240.0f, -60.0f), FVector2f(2230.0f, 1200.0f), FVector2f(2260.0f, 2460.0f)}, 6, 60.0f, 0.5f});
			Made.Walks.Add({{FVector2f(-60.0f, 1000.0f), FVector2f(1200.0f, 1500.0f), FVector2f(2180.0f, 1300.0f)}, 5, 60.0f, 0.4f});
			break;
		}
		return Made;
	}

	UStaticMeshComponent* Stand(AActor& Holder, UStaticMesh* Mesh, const FTransform& At, UMaterialInterface* Look = nullptr)
	{
		UStaticMeshComponent* const Shown = NewObject<UStaticMeshComponent>(&Holder);
		Shown->SetMobility(EComponentMobility::Movable);
		Shown->SetStaticMesh(Mesh);
		if (Look)
		{
			Shown->SetMaterial(0, Look);
		}
		Shown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shown->SetupAttachment(Holder.GetRootComponent());
		Shown->SetWorldTransform(At);
		Shown->RegisterComponent();
		return Shown;
	}

	AActor* Holder(UWorld& World)
	{
		AActor* const Made = World.SpawnActor<AActor>();
		if (Made)
		{
			USceneComponent* const Root = NewObject<USceneComponent>(Made);
			Root->SetMobility(EComponentMobility::Movable);
			Made->SetRootComponent(Root);
			Root->RegisterComponent();
		}
		return Made;
	}

	void SetTheLight(UWorld& World, AActor& Holder)
	{
		for (TActorIterator<ADirectionalLight> Sun(&World); Sun; ++Sun)
		{
			Sun->SetActorRotation(SunGoes.Rotation());
			Sun->GetLightComponent()->SetIntensity(SunLux);
			Sun->GetLightComponent()->SetLightColor(SunColour);
		}
		for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
		{
			Sky->GetLightComponent()->SetIntensity(SkyLight);
			Sky->GetLightComponent()->SetLightColor(SkyColour);
		}
		for (TActorIterator<AExponentialHeightFog> Fog(&World); Fog; ++Fog)
		{
			if (UExponentialHeightFogComponent* const Own = Fog->GetComponent())
			{
				Own->SetVisibility(false);
			}
		}
		UPostProcessComponent* const Shade = NewObject<UPostProcessComponent>(&Holder);
		Shade->bUnbound = true;
		Shade->Settings.bOverride_LumenSkylightLeaking = true;
		Shade->Settings.bOverride_LumenFullSkylightLeakingDistance = true;
		Shade->Settings.LumenSkylightLeaking = 0.45f;
		Shade->Settings.LumenFullSkylightLeakingDistance = 150.0f;
		Shade->RegisterComponent();
	}

	/** The three stretches of ground, plain earth round them so that no picture has the sky in it, and the light. */
	bool Raise(FFilm& Film, UWorld& World)
	{
		UMaterialInterface* const Mud = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Models/WarField/M_War_Ground.M_War_Ground"));
		UMaterialInterface* const Plainly = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		UStaticMesh* const Block = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		AActor* const Ground = Holder(World);
		if (!Mud || !Plainly || !Block || !Ground)
		{
			UE_LOG(LogCataclysm, Error, TEXT("FIELD PIECES: M_War_Ground is MISSING: tools/generate_war_field.py makes it"));
			return false;
		}
		UMaterialInstanceDynamic* const Earth = UMaterialInstanceDynamic::Create(Plainly, &World);
		Earth->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.090f, 0.083f, 0.076f));
		for (int32 Stage = 0; Stage < static_cast<int32>(EStage::Count); ++Stage)
		{
			const FVector& Corner = Corners[Stage];
			UMaterialInstanceDynamic* const Look = UMaterialInstanceDynamic::Create(Mud, &World);
			const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(MarksOf(static_cast<EStage>(Stage)));
			TArray<TUniquePtr<FMeshDescription>> Shapes;
			TArray<bool> Shadows;
			Soil.MakeGround(Shapes, Shadows);
			TArray<UStaticMesh*> Models;
			ACataclysmOpenGround::BuildModels(&World, Shapes, Look, Models);
			Soil.Dress(*Look, Corner);
			Look->SetScalarParameterValue(TEXT("Sky"), SkyInWater);
			for (UStaticMesh* const Each : Models)
			{
				Stand(*Ground, Each, FTransform(Corner), Look);
			}
			constexpr double Far = 6000.0, Half = SideCm / 2.0;
			const auto Box = [&](double MinX, double MinY, double MaxX, double MaxY, double Top)
			{
				return Stand(*Ground, Block, FTransform(FQuat::Identity, Corner + FVector((MinX + MaxX) / 2.0, (MinY + MaxY) / 2.0, Top - 50.0), FVector((MaxX - MinX) / 100.0, (MaxY - MinY) / 100.0, 1.0)), Earth);
			};
			Box(-Far, -Far, 0.0, SideCm + Far, -6.0);
			Box(0.0, -Far, SideCm, 0.0, -6.0);
			Box(0.0, SideCm, SideCm, SideCm + Far, -6.0);
			if (static_cast<EStage>(Stage) != EStage::Brow)
			{
				Box(SideCm, -Far, SideCm + Far, SideCm + Far, -6.0);
			}
			// WHAT CARRIES THE BODY: an unseen block under everything.
			UStaticMeshComponent* const Under = Box(Half - 3000.0, Half - 3000.0, Half + 3000.0, Half + 3000.0, 0.0);
			Under->SetCollisionProfileName(TEXT("BlockAll"));
			Under->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Under->SetVisibility(false);
			Under->SetCastShadow(false);
			if (static_cast<EStage>(Stage) == EStage::Trench)
			{
				Film.Dug = Soil;
			}
		}
		SetTheLight(World, *Ground);
		return true;
	}

	UStaticMeshComponent* StandRow(FFilm& Film, AActor& Standing, const TCHAR* Name, const FTransform& At)
	{
		const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(Name);
		UStaticMesh* const Model = Row ? CataclysmFieldPieces::ModelOf(*Row) : nullptr;
		if (!Model)
		{
			++Film.Missing;
			UE_LOG(LogCataclysm, Error, TEXT("FIELD PIECES: the model of %s is MISSING, AND LEFT OUT: tools/generate_war_pieces.py makes it"), Name);
			return nullptr;
		}
		return Stand(Standing, Model, At);
	}

	void Put(FFilm& Film, UWorld& World, APlayerController& Controller, APawn& Body, const FScene& Scene)
	{
		if (Film.Standing.IsValid())
		{
			Film.Standing->Destroy();
		}
		AActor* const Standing = Holder(World);
		Film.Standing = Standing;
		Film.Fires = FCataclysmFieldFires();
		if (!Standing)
		{
			++Film.Missing;
			return;
		}
		const int32 Stage = static_cast<int32>(Scene.Stage);
		const FVector Middle = Corners[Stage] + FVector(Middles[Stage], 0.0);
		TArray<FVector> Burning;
		int32 Flames = 0;
		for (const FPut& Each : Scene.Puts)
		{
			const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(Each.Name);
			if (!Row)
			{
				++Film.Missing;
				UE_LOG(LogCataclysm, Error, TEXT("FIELD PIECES: no row is called %s"), Each.Name);
				continue;
			}
			FVector Foot = Middle + FVector(Each.Away, Each.Right, 0.0);
			// ON THE BANK and on a filled way a piece stands as high as the ground there.
			if (Scene.Stage == EStage::Trench && Film.Dug && (Row->Kind == ECataclysmFieldPieceKind::Basket || Row->Kind == ECataclysmFieldPieceKind::Stakes || Row->Kind == ECataclysmFieldPieceKind::FilledWay))
			{
				Foot.Z += Film.Dug->HeightAt(FVector2f(static_cast<float>(Middles[Stage].X + Each.Away), static_cast<float>(Middles[Stage].Y + Each.Right)));
			}
			const FTransform At(FRotator(0.0, Each.Yaw, 0.0), Foot);
			UStaticMeshComponent* const Shown = StandRow(Film, *Standing, Each.Name, At);
			if (Shown && Row->Kind == ECataclysmFieldPieceKind::FarEnd)
			{
				Shown->SetCastShadow(false);
				Shown->bAffectDynamicIndirectLighting = false;
				Shown->MarkRenderStateDirty();
			}
			for (const FCataclysmFieldPieceFire& Fire : Row->Fires)
			{
				const FTransform There = Fire.Standing(At);
				if (UStaticMeshComponent* const Lit = StandRow(Film, *Standing, Fire.Flames, There))
				{
					Lit->SetCastShadow(false);
					++Flames;
				}
				if (Row->Kind != ECataclysmFieldPieceKind::FarEnd)
				{
					Burning.Add(There.GetLocation());
				}
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("FIELD PIECES VIEW: %s: %d pieces, %d fires, %d of them may have a lamp"), Scene.Name, Scene.Puts.Num(), Flames, Burning.Num());
		Film.Fires.Begin(*Standing, MoveTemp(Burning));

		if (ACharacter* const Walker = Cast<ACharacter>(&Body))
		{
			Walker->GetCharacterMovement()->StopMovementImmediately();
		}
		Film.Player = Middle + FVector(Scene.Body, 0.0);
		Body.TeleportTo(Film.Player + FVector(0.0, 0.0, Body.GetSimpleCollisionHalfHeight() + 2.0), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);

		const FRotator Down(-60.0, 0.0, 0.0);
		const FVector Eye = Middle + Scene.Focus - Down.Vector() * Scene.CameraCm;
		if (!Film.Camera.IsValid())
		{
			Film.Camera = World.SpawnActor<ACameraActor>(Eye, Down);
		}
		if (ACameraActor* const Camera = Film.Camera.Get())
		{
			Camera->SetActorLocationAndRotation(Eye, Down);
			Camera->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera->GetCameraComponent()->SetFieldOfView(90.0f);
			Controller.SetViewTarget(Camera);
		}
		if (Controller.PlayerCameraManager)
		{
			Controller.PlayerCameraManager->SetGameCameraCutThisFrame();
		}
	}

	/** Asks for a picture and waits until it is written. 1 when it lies there, 0 while it does not, -1 when it never will. */
	int32 Taken(FFilm& Film, const TCHAR* Name)
	{
		if (Film.Asked.IsEmpty())
		{
			Film.Asked = Film.Folder / (FString(Name) + TEXT(".png"));
			Film.AskedFor = 0;
			Film.AskedSize = -1;
			Film.AskedRests = 0;
			IFileManager::Get().Delete(*Film.Asked, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
			FScreenshotRequest::RequestScreenshot(Film.Asked, /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			return 0;
		}
		const int64 Size = IFileManager::Get().FileSize(*Film.Asked);
		Film.AskedRests = Size > 0 && Size == Film.AskedSize ? Film.AskedRests + 1 : 0;
		Film.AskedSize = Size;
		if (Film.AskedRests >= FramesAFileRests)
		{
			return 1;
		}
		return ++Film.AskedFor > MostFramesForAFile ? -1 : 0;
	}

	/** One frame. False when it is over, well or badly. */
	bool StepOn(FFilm& Film, bool& bFailed)
	{
		UWorld* const World = Film.World.Get();
		APlayerController* const Controller = World ? World->GetFirstPlayerController() : nullptr;
		APawn* const Body = Controller ? Controller->GetPawn() : nullptr;
		if (!World || !Body || !GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport)
		{
			bFailed = !World || FPlatformTime::Seconds() - Film.Began > 180.0;
			if (bFailed)
			{
				UE_LOG(LogCataclysm, Error, TEXT("FIELD PIECES: no player came into the level; start it on the sandbox level, L_Sandbox"));
			}
			return !bFailed;
		}
		if (AHUD* const Painted = Controller->GetHUD())
		{
			Painted->bShowHUD = false;
		}
		if (Film.Scene == INDEX_NONE)
		{
			bFailed = !Raise(Film, *World);
			Film.Scene = 0;
			return !bFailed;
		}
		Film.Fires.Follow(Film.Player, World->GetTimeSeconds());
		if (Scenes().IsValidIndex(Film.Scene))
		{
			const FScene& Scene = Scenes()[Film.Scene];
			if (Film.Frame++ == 0)
			{
				Put(Film, *World, *Controller, *Body, Scene);
				Film.Asked.Reset();
				return true;
			}
			if (Film.Asked.IsEmpty() && (Film.Frame < (Film.Scene == 0 ? FramesBefore : FramesAfterAChange) || ShadersLeft()))
			{
				return true;
			}
			const int32 Done = Taken(Film, Scene.Name);
			if (Done < 0)
			{
				UE_LOG(LogCataclysm, Error, TEXT("FIELD PIECES: the picture %s was never written"), *Film.Asked);
				bFailed = true;
				return false;
			}
			if (Done > 0)
			{
				++Film.Pictures;
				++Film.Scene;
				Film.Frame = 0;
			}
			return true;
		}

		// THE FIRES AS IN PLAY.
		if (Film.Part >= static_cast<int32>(UE_ARRAY_COUNT(Filmed)))
		{
			FApp::SetUseFixedTimeStep(false);
			bFailed = Film.Missing > 0;
			return false;
		}
		if (Film.Frame == 0)
		{
			const FScene* const Scene = Scenes().FindByPredicate([&Film](const FScene& One) { return FCString::Strcmp(One.Name, Filmed[Film.Part]) == 0; });
			if (!Scene)
			{
				bFailed = true;
				return false;
			}
			Put(Film, *World, *Controller, *Body, *Scene);
			FApp::SetFixedDeltaTime(1.0 / GameFramesASecond);
			FApp::SetUseFixedTimeStep(true);
		}
		const int32 Since = Film.Frame++ - FramesAfterAChange;
		if (Since >= FilmSeconds * GameFramesASecond)
		{
			++Film.Part;
			Film.Frame = 0;
			return true;
		}
		if (Since >= 0 && Since % 2 == 0)
		{
			FScreenshotRequest::RequestScreenshot(Film.Folder / TEXT("walk") / FString::Printf(TEXT("%05d.png"), Film.FilmPictures++), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		return true;
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || !World->IsGameWorld() || Args.Num() != 1)
		{
			Ar.Log(TEXT("Cataclysm.FieldPieces <folder>, in a running game. Nothing was started."));
			return;
		}
		const TSharedRef<FFilm> Film = MakeShared<FFilm>();
		Film->World = World;
		Film->Folder = Args[0];
		Film->Began = FPlatformTime::Seconds();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Film](float)
		{
			bool bFailed = false;
			if (StepOn(*Film, bFailed))
			{
				return true;
			}
			UE_LOG(LogCataclysm, Display, TEXT("FIELD PIECES: ended with %d pictures, %d models missing%s"), Film->Pictures, Film->Missing, bFailed ? TEXT(", and NOT as it should") : TEXT(", as it should"));
			FPlatformMisc::RequestExit(/*Force=*/false);
			return false;
		}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmFieldPiecesCommand(
	TEXT("Cataclysm.FieldPieces"),
	TEXT("DEVELOPMENT ONLY. Stand every piece of War's battlefield on its own ground in the sandbox as its drawing has it, take the pictures and a film of the fires, and quit the game: "
		 "Cataclysm.FieldPieces <folder>. tools/war_field_pieces.py starts it."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar) { CataclysmFieldPiecesFilm::Begin(Args, World, Ar); }));

#endif // !UE_BUILD_SHIPPING
