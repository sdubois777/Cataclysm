// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmFigureStage.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmLowFog.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/CataclysmPlayerState.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmFigureStage::IdleClipPath = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle");

/** The stage's own measures. A NAMED NAMESPACE: the module is a unity build, and two anonymous ones holding one name collide. */
/**
 * `Cataclysm.StageLight`: what the three lamps on the figure are multiplied by, key, rim and fill alike; the hall behind is left as
 * it is. 1 is the lamps as the stage names them. On the stage hair, eyes and skin were two steps lighter than the colour picked
 * ("Red" golden yellow, "Black" charcoal), while the game's own light showed the same colours right (the owner's coordinator,
 * 2026-12-31): the lamps are too strong for them, the colours are not wrong. THE PICTURE IS NOT EXPOSED AUTOMATICALLY
 * (`r.DefaultFeature.AutoExposure=False` in DefaultEngine.ini, and the stage's camera overrides nothing of it), so the number is
 * seen as it is. Read whenever the camera is placed, which the stage does when it begins and whenever its figure or view changes.
 */
static TAutoConsoleVariable<float> CVarCataclysmStageLight(
	TEXT("Cataclysm.StageLight"), 1.0f,
	TEXT("Multiplies the three lamps on the figure of the character's stage (key, rim, fill); the hall behind it is not changed. 1 is as made."),
	ECVF_Default);


namespace CataclysmFigureStageMeasures
{
	/** The stone the figure and the hall stand on: from behind the camera to behind the hall's far wall, so that its edge is never seen. */
	constexpr float FloorAcrossCm = 3000.0f;
	constexpr float FloorMiddleX = -700.0f;
	constexpr float FloorThicknessCm = 40.0f;

	/** What the lights look at: the chest, and for the light from behind the shoulders. */
	const FVector Chest(0.0, 0.0, 110.0);
	const FVector Shoulders(0.0, 0.0, 140.0);

	/** WHERE THE THREE LIGHTS STAND. The camera is at +X and the picture's left is +Y. */
	const FVector KeyStands(250.0, 250.0, 330.0);   // in front, to the picture's left, over the head
	const FVector RimStands(-270.0, -150.0, 370.0); // behind and above, to the picture's right
	const FVector FillStands(400.0, -150.0, 150.0); // in front, to the picture's right, low

	/** The game's sun is this warm (`CataclysmEnemyFilm.cpp`, the new light). */
	const FLinearColor Warm(1.0f, 0.93f, 0.84f);
	const FLinearColor Cold(0.62f, 0.74f, 1.0f);
	const FLinearColor FaintCold(0.70f, 0.80f, 1.0f);

	/** THE HALL'S LAMPS, each with the place it looks at. The second lies low behind the steps, so that its light on the far wall is brightest
	 *  just over them and dies away upwards. */
	const FVector HallStands(-230.0, -260.0, 420.0);
	const FVector HallLooks(-500.0, 130.0, 95.0);
	const FVector NightStands(-1050.0, -140.0, 5.0);
	const FVector NightLooks(-1350.0, -140.0, 110.0);
	const FVector SpillStands(-1000.0, -200.0, 440.0);
	const FVector SpillLooks(-560.0, -80.0, 0.0);

	/** A block of the wall's stone: its middle, its size and how it is turned. */
	struct FBlock
	{
		FVector Middle;
		FVector Size;
		FRotator Turned;
	};

	/**
	 * THE RUINED HALL: 4 to 14 m behind the figure. NOTHING IN IT IS SYMMETRICAL AND NO TWO TOPS ARE LEVEL. The part of the wall behind the
	 * head reaches from Y -35 to 78 and over 3.3 m, so that no edge of it touches the head's outline at any height; a test asks that.
	 */
	const FBlock Blocks[] = {
		// the wall, from the picture's left: whole, broken low, two high parts behind the figure
		{FVector(-595.0, 475.0, 144.0), FVector(70.0, 450.0, 312.0), FRotator(0.0, 0.0, 0.0)},
		{FVector(-607.0, 187.0, 97.0), FVector(70.0, 130.0, 218.0), FRotator(0.0, 1.5, 0.6)},
		{FVector(-596.0, 101.5, 130.0), FVector(80.0, 49.0, 284.0), FRotator(0.0, -1.0, 0.0)},
		{FVector(-605.0, 21.5, 162.0), FVector(74.0, 113.0, 348.0), FRotator(0.0, 0.6, 0.0)},
		// and to the right of the opening
		{FVector(-594.0, -162.0, 107.0), FVector(84.0, 60.0, 238.0), FRotator(0.0, -2.0, -0.8)},
		{FVector(-601.0, -247.0, 119.0), FVector(70.0, 114.0, 262.0), FRotator(0.0, 0.0, 1.2)},
		{FVector(-609.0, -510.0, 92.0), FVector(70.0, 420.0, 208.0), FRotator(0.0, 0.8, 0.0)},
		// THE OPENING'S SIDES ARE BROKEN: on the left some courses stand out and two are missing, on the right one stone stands out, so that
		// no straight line longer than a stone runs beside the head
		{FVector(-601.0, -46.7, 17.0), FVector(74.0, 26.6, 58.0), FRotator(0.0, 0.0, 0.0)},
		{FVector(-607.0, -38.2, 69.0), FVector(74.0, 9.6, 46.0), FRotator(0.0, 0.0, 1.0)},
		{FVector(-603.0, -50.2, 119.0), FVector(74.0, 33.6, 54.0), FRotator(0.0, 0.0, -1.2)},
		{FVector(-608.0, -43.7, 208.0), FVector(74.0, 20.6, 48.0), FRotator(0.0, 0.0, 0.8)},
		{FVector(-602.0, -42.2, 327.5), FVector(74.0, 17.6, 39.0), FRotator(0.0, 0.0, 2.0)},
		{FVector(-588.0, -127.0, 118.0), FVector(74.0, 20.0, 44.0), FRotator(0.0, 0.0, -1.5)},
		// what is left of the arch over the opening: three stones on its left, one on its right
		{FVector(-612.0, -28.6, 214.4), FVector(84.0, 30.0, 29.0), FRotator(0.0, 0.0, 82.0)},
		{FVector(-612.0, -40.1, 242.1), FVector(84.0, 30.0, 29.0), FRotator(0.0, 2.0, 53.0)},
		{FVector(-612.0, -63.6, 257.8), FVector(84.0, 30.0, 29.0), FRotator(0.0, -2.0, 24.0)},
		{FVector(-612.0, -147.1, 213.4), FVector(84.0, 30.0, 29.0), FRotator(0.0, 3.0, -80.0)},
		// the hall's far wall
		{FVector(-1380.0, 0.0, 304.0), FVector(60.0, 2200.0, 632.0), FRotator(0.0, 0.0, 0.0)},
		// the steps that lead up out of the hall
		{FVector(-672.0, -90.0, -11.5), FVector(40.0, 150.0, 57.0), FRotator(0.0, 0.0, 0.0)},
		{FVector(-706.0, -90.0, 5.5), FVector(40.0, 150.0, 57.0), FRotator(0.0, 0.6, 0.0)},
		{FVector(-740.0, -90.0, 22.5), FVector(40.0, 150.0, 57.0), FRotator(0.0, 0.0, 0.0)},
		{FVector(-774.0, -90.0, 39.5), FVector(40.0, 150.0, 57.0), FRotator(0.0, 0.6, 0.0)},
		{FVector(-808.0, -90.0, 56.5), FVector(40.0, 150.0, 57.0), FRotator(0.0, 0.0, 0.0)},
		// broken posts
		{FVector(-480.0, -292.0, 58.0), FVector(56.0, 60.0, 140.0), FRotator(0.0, -6.0, 2.0)},
		{FVector(-455.0, 132.0, 66.0), FVector(52.0, 56.0, 156.0), FRotator(0.0, 9.0, 1.5)},
		// fallen stones
		{FVector(-430.0, 74.0, 12.0), FVector(44.0, 62.0, 36.0), FRotator(4.0, -33.0, 8.0)},
		{FVector(-478.0, -128.0, 8.0), FVector(40.0, 54.0, 30.0), FRotator(-6.0, 24.0, -7.0)},
	};

	/** A model of our own: where, how it is turned, its size, and whether it wears the wall's stone in place of its own surface. */
	struct FThing
	{
		const TCHAR* Path;
		FVector At;
		FRotator Turned;
		FVector Size;
		bool bWallStone;
	};

	/** The broken tops of the wall and of a post, stones on the floor, and one greatsword that leans on the wall. */
	const FThing Things[] = {
		{TEXT("/Game/Models/Dungeon/SM_Dungeon_cap_1.SM_Dungeon_cap_1"),
		 FVector(-605.0, 187.0, 200.0), FRotator(0.0, 90.0, 2.0), FVector(0.34, 0.45, 1.00), false},
		{TEXT("/Game/Models/Dungeon/SM_Dungeon_cap_2.SM_Dungeon_cap_2"),
		 FVector(-605.0, 13.0, 328.0), FRotator(0.0, 90.0, 0.0), FVector(0.28, 0.38, 1.00), false},
		{TEXT("/Game/Models/Dungeon/SM_Dungeon_cap_3.SM_Dungeon_cap_3"),
		 FVector(-600.0, 97.0, 266.0), FRotator(0.0, 90.0, 0.0), FVector(0.15, 0.45, 1.00), false},
		{TEXT("/Game/Models/Dungeon/SM_Dungeon_corner_1.SM_Dungeon_corner_1"),
		 FVector(-595.0, -162.0, 222.0), FRotator(0.0, 0.0, -3.0), FVector(0.45, 0.32, 1.20), false},
		{TEXT("/Game/Models/Dungeon/SM_Dungeon_corner_2.SM_Dungeon_corner_2"),
		 FVector(-455.0, 132.0, 141.0), FRotator(0.0, 20.0, 3.0), FVector(0.28, 0.30, 1.20), false},
		{TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_1.SM_FX_Stone_Slab_1"),
		 FVector(-505.0, -70.0, 6.0), FRotator(8.0, 40.0, 5.0), FVector(0.50, 0.50, 0.50), true},
		{TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_3.SM_FX_Stone_Slab_3"),
		 FVector(-440.0, -150.0, 8.0), FRotator(-10.0, 110.0, 0.0), FVector(0.60, 0.60, 0.60), true},
		{TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_2.SM_FX_Stone_Slab_2"),
		 FVector(-500.0, 150.0, 8.0), FRotator(12.0, 10.0, 0.0), FVector(0.60, 0.60, 0.60), true},
		{TEXT("/Game/Models/War/SM_War_StandingSword_sword.SM_War_StandingSword_sword"),
		 FVector(-488.0, 86.0, -8.0), FRotator(0.0, 14.0, 0.0), FVector(1.00, 1.00, 1.00), false},
	};

	/** The mist: how high its sheets lie, where it begins behind the feet, where it is whole, where it ends in the wall, and how wide. */
	constexpr float MistHeightsCm[ACataclysmFigureStage::MistSheets] = {6.0f, 16.0f, 30.0f};
	constexpr float MistBeginsX = -45.0f;
	constexpr float MistWholeX = -140.0f;
	constexpr float MistEndsX = -640.0f;
	constexpr float MistHalfWideCm = 700.0f;
	/** Judgements for a hall seen from 5 m, where the fog of a dungeon's floor is seen from 12: smaller banks, slower, darker. */
	constexpr float MistBright = 0.10f;
	constexpr float MistWideCm = 220.0f;
	constexpr float MistWindCm = 9.0f;

	USpotLightComponent* MakeLight(AActor& Stage, USceneComponent* Root, const TCHAR* Name, const FVector& Stands, const FVector& LooksAt,
								   const FLinearColor& Colour, float Candelas, float OuterDegrees, bool bCastsShadows)
	{
		USpotLightComponent* Light = Stage.CreateDefaultSubobject<USpotLightComponent>(Name);
		Light->SetupAttachment(Root);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeLocationAndRotation(Stands, (LooksAt - Stands).Rotation());
		// CANDELAS, NOT THE ENGINE'S OWN NUMBER, which a local light counts in by default and which is 625 to the candela.
		Light->IntensityUnits = ELightUnits::Candelas;
		Light->Intensity = Candelas;
		Light->LightColor = Colour.ToFColor(/*bSRGB=*/true);
		Light->OuterConeAngle = OuterDegrees;
		Light->InnerConeAngle = OuterDegrees * 0.55f;
		Light->AttenuationRadius = 1200.0f;
		Light->CastShadows = bCastsShadows;
		return Light;
	}
}

ACataclysmFigureStage::ACataclysmFigureStage()
{
	namespace Measures = CataclysmFigureStageMeasures;

	// IT TICKS TO LET THE CAMERA GLIDE, and for nothing else.
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(Root);

	Figure = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(Turntable);
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetGenerateOverlapEvents(false);
	// THE ENGINE'S TURN FOR A CHARACTER'S MESH, which faces -Y as it was made; `WearTheMannequinsBody` sets it again.
	Figure->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));

	Floor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Floor"));
	Floor->SetupAttachment(Root);
	Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Floor->SetGenerateOverlapEvents(false);
	// THE ENGINE'S UNIT CUBE WITH OUR OWN STONE, as a dungeon's floor is: its top at height 0, where the feet stand.
	Floor->SetRelativeLocation(FVector(Measures::FloorMiddleX, 0.0, -Measures::FloorThicknessCm / 2.0f));
	Floor->SetRelativeScale3D(FVector(Measures::FloorAcrossCm / 100.0f, Measures::FloorAcrossCm / 100.0f, Measures::FloorThicknessCm / 100.0f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Block(ACataclysmDungeonFloor::BlockMeshPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Stone(ACataclysmDungeonFloor::GroundStonePath);
	if (Block.Succeeded())
	{
		Floor->SetStaticMesh(Block.Object);
	}
	if (Stone.Succeeded())
	{
		Floor->SetMaterial(0, Stone.Object);
	}

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	// THE PICTURE'S HEIGHT IS HELD AND ITS WIDTH FOLLOWS THE SCREEN, so the figure is as large at 1920 by 1080 as at 2560 by 1080.
	// THE ENGINE STILL READS `FieldOfView` AS THE WIDTH'S, at the camera's own `AspectRatio`, and works the height's out of the two
	// (`FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle`, 5.9). With an aspect ratio of 1 the two are one number.
	Camera->bConstrainAspectRatio = false;
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV);
	Camera->SetAspectRatio(1.0f);
	Camera->SetFieldOfView(FieldOfViewDegrees);
	// SHARP AT THE FIGURE AND SOFT BEHIND IT; `PlaceTheCamera` says how far away it is.
	Camera->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
	Camera->PostProcessSettings.DepthOfFieldFstop = ApertureFStop;
	Camera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;

	// THE LIGHT ON THE FIGURE. Three lamps and nothing else: no sun and no sky, so that what no lamp reaches is dark.
	KeyLight = Measures::MakeLight(*this, Root, TEXT("KeyLight"), Measures::KeyStands, Measures::Chest, Measures::Warm, KeyCandelas,
								   /*OuterDegrees=*/26.0f, /*bCastsShadows=*/true); // no wider: at 30 it lit the wall behind
	RimLight = Measures::MakeLight(*this, Root, TEXT("RimLight"), Measures::RimStands, Measures::Shoulders, Measures::Cold, RimCandelas,
								   /*OuterDegrees=*/30.0f, /*bCastsShadows=*/true);
	// NO SHADOW OF ITS OWN: a second shadow on the floor before the feet would say there is a second lamp.
	FillLight = Measures::MakeLight(*this, Root, TEXT("FillLight"), Measures::FillStands, Measures::Chest, Measures::FaintCold, FillCandelas,
									/*OuterDegrees=*/24.0f, /*bCastsShadows=*/false);

	// THE HALL. Its models come with `RaiseTheHall`.
	Hall = CreateDefaultSubobject<USceneComponent>(TEXT("Hall"));
	Hall->SetupAttachment(Root);
	HallStones = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("HallStones"));
	HallStones->SetupAttachment(Hall);
	HallStones->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HallStones->SetGenerateOverlapEvents(false);
	for (int32 Each = 0; Each < UE_ARRAY_COUNT(Measures::Things); ++Each)
	{
		const Measures::FThing& Thing = Measures::Things[Each];
		UStaticMeshComponent* Model = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("HallThing%d"), Each));
		Model->SetupAttachment(Hall);
		Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Model->SetGenerateOverlapEvents(false);
		Model->SetRelativeTransform(FTransform(Thing.Turned, Thing.At, Thing.Size));
		HallThings.Add(Model);
	}
	Mist = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mist"));
	Mist->SetupAttachment(Hall);
	Mist->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mist->SetCastShadow(false);
	// NOT SEEN BEFORE IT HAS ITS LOOK: without one the engine would draw three grey sheets.
	Mist->SetVisibility(false);
	HallLight = Measures::MakeLight(*this, Hall, TEXT("HallLight"), Measures::HallStands, Measures::HallLooks, Measures::Cold, HallCandelas,
									/*OuterDegrees=*/34.0f, /*bCastsShadows=*/true);
	NightLight = Measures::MakeLight(*this, Hall, TEXT("NightLight"), Measures::NightStands, Measures::NightLooks, Measures::Cold,
									 NightCandelas, /*OuterDegrees=*/75.0f, /*bCastsShadows=*/false);
	SpillLight = Measures::MakeLight(*this, Hall, TEXT("SpillLight"), Measures::SpillStands, Measures::SpillLooks, Measures::Cold,
									 SpillCandelas, /*OuterDegrees=*/19.0f, /*bCastsShadows=*/true);

	Look = FCataclysmCharacterLook().Allowed();
	PlaceTheCamera();
}

void ACataclysmFigureStage::RaiseTheHall()
{
	namespace Measures = CataclysmFigureStageMeasures;

	UMaterialInterface* const Stone = Cast<UMaterialInterface>(FSoftObjectPath(ACataclysmDungeonFloor::WallStonePath).TryLoad());
	HallStones->ClearInstances();
	// THE ENGINE'S UNIT CUBE WITH OUR OWN STONE, as a dungeon's walls are: the picture lies by the place in the world.
	HallStones->SetStaticMesh(Cast<UStaticMesh>(FSoftObjectPath(ACataclysmDungeonFloor::BlockMeshPath).TryLoad()));
	HallStones->SetMaterial(0, Stone);
	for (const Measures::FBlock& Block : Measures::Blocks)
	{
		HallStones->AddInstance(FTransform(Block.Turned, Block.Middle, Block.Size / 100.0));
	}
	for (int32 Each = 0; Each < HallThings.Num(); ++Each)
	{
		HallThings[Each]->SetStaticMesh(Cast<UStaticMesh>(FSoftObjectPath(Measures::Things[Each].Path).TryLoad()));
		if (Measures::Things[Each].bWallStone)
		{
			HallThings[Each]->SetMaterial(0, Stone);
		}
	}

	// THE MIST. A corner's `UV` holds which sheet it is of and how much mist is there: none at the feet, all of it from a good meter behind them.
	TArray<FVector> Corners;
	TArray<int32> Triangles;
	TArray<FVector> Up;
	TArray<FVector2D> SheetAndThick;
	for (int32 Sheet = 0; Sheet < MistSheets; ++Sheet)
	{
		const int32 First = Corners.Num();
		for (const FVector2D& Row : {FVector2D(Measures::MistBeginsX, 0.0), FVector2D(Measures::MistWholeX, 1.0), FVector2D(Measures::MistEndsX, 1.0)})
		{
			for (const float Side : {-Measures::MistHalfWideCm, Measures::MistHalfWideCm})
			{
				Corners.Add(FVector(Row.X, Side, Measures::MistHeightsCm[Sheet]));
				Up.Add(FVector::UpVector);
				SheetAndThick.Add(FVector2D(Sheet, Row.Y));
			}
		}
		for (const int32 Row : {0, 2})
		{
			Triangles.Append({First + Row, First + Row + 1, First + Row + 2, First + Row + 1, First + Row + 3, First + Row + 2});
		}
	}
	Mist->CreateMeshSection(0, Corners, Triangles, Up, SheetAndThick, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision=*/false);
	if (UMaterialInterface* const Fog = Cast<UMaterialInterface>(FSoftObjectPath(ACataclysmLowFog::MaterialPath).TryLoad()))
	{
		UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Fog, this);
		Paint->SetScalarParameterValue(TEXT("Most"), MistMostEach);
		Paint->SetScalarParameterValue(TEXT("Bright"), Measures::MistBright);
		Paint->SetScalarParameterValue(TEXT("Wide"), Measures::MistWideCm);
		Paint->SetScalarParameterValue(TEXT("Wind"), Measures::MistWindCm);
		Mist->SetMaterial(0, Paint);
		Mist->SetVisibility(true);
	}
}

float ACataclysmFigureStage::ViewHeightCm(float Nearness)
{
	const float Whole = WholeViewTopCm - WholeViewBottomCm;
	// EQUAL SHARES TO THE EYE: each step multiplies what is seen by the same number.
	return Whole * FMath::Pow(FaceViewCm / Whole, FMath::Clamp(Nearness, 0.0f, 1.0f));
}

float ACataclysmFigureStage::ViewMiddleCm(float Nearness, float HeightCm)
{
	const float Whole = WholeViewTopCm - WholeViewBottomCm;
	const float WholeMiddle = (WholeViewTopCm + WholeViewBottomCm) / 2.0f;
	const float FaceMiddle = HeightCm * FaceMiddleShare;
	// THE MIDDLE GOES TO THE FACE AS FAST AS THE PICTURE SHRINKS, so the face stays in the picture all the way in.
	const float Shrunk = (Whole - ViewHeightCm(Nearness)) / (Whole - FaceViewCm);
	return FMath::Lerp(WholeMiddle, FaceMiddle, Shrunk);
}

FTransform ACataclysmFigureStage::CameraFor(float Nearness, float HeightCm, float Across)
{
	const float Seen = ViewHeightCm(Nearness);
	const float Away = (Seen / 2.0f) / FMath::Tan(FMath::DegreesToRadians(FieldOfViewDegrees / 2.0f));
	// THE CAMERA LOOKS BACK ALONG -X, so its right is -Y: it steps to ITS left for the figure to stand to the right.
	const FVector Stands(Away, Across * Seen, ViewMiddleCm(Nearness, HeightCm));
	return FTransform(FRotator(0.0f, 180.0f, 0.0f), Stands);
}

void ACataclysmFigureStage::BeginPlay()
{
	Super::BeginPlay();

	if (!bForAPicture)
	{
		RaiseTheHall();
	}
	// THE GREY FIGURE, WITH ITS FEET ON THE STAGE'S MIDDLE. `Dress` puts the body of our own over it where the files are.
	ACataclysmPlayerCharacter::WearTheMannequinsBody(Figure, /*HalfHeightCm=*/0.0f);
	// NOT `ABP_Player`: its graph asks its owner for a character's movement, and this actor is none. One clip, on the mesh itself.
	Figure->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Show(Look);
}

void ACataclysmFigureStage::Wears(const TArray<CataclysmPlayerFigure::FWornBase>& Bases)
{
	if (WornBases != Bases)
	{
		WornBases = Bases;
		if (HasActorBegunPlay())
		{
			Show(Look);
		}
	}
}

void ACataclysmFigureStage::Show(const FCataclysmCharacterLook& InLook)
{
	Look = InLook.Allowed();
	CataclysmPlayerFigure::Dress(*this, *Figure, Look, CataclysmPlayerFigure::WornOf(WornBases));
	// IT STANDS IN ITS IDLE CLIP, AND AGAIN AFTER ANOTHER BODY. A body of the other sex is another mesh, a new mesh makes the animation
	// anew, and the engine fills a new single-node instance from the component's `AnimationData`, which playing a clip never writes:
	// until 2026-12-31 the figure of the creator stood in its mesh's rest pose, arms out, from its first body of our own on.
	const UAnimSingleNodeInstance* const Single = Figure->GetSingleNodeInstance();
	if (!Single || !Single->GetAnimationAsset())
	{
		UCataclysmCreatureAnimInstance::PlayLoop(Figure, Cast<UAnimSequence>(FSoftObjectPath(IdleClipPath).TryLoad()), /*bLooping=*/true);
	}
	// THE FACE'S PLACE FOLLOWS THE HEIGHT.
	PlaceTheCamera();
}

void ACataclysmFigureStage::TurnBy(float Degrees)
{
	TurnedDegrees = FRotator::NormalizeAxis(TurnedDegrees + Degrees);
	// THE FRONT TO THE PICTURE'S RIGHT, which is -Y: a turn against the engine's yaw.
	Turntable->SetRelativeRotation(FRotator(0.0f, -TurnedDegrees, 0.0f));
}

void ACataclysmFigureStage::ShowTheWholeFigure()
{
	Wanted = 0.0f;
}

void ACataclysmFigureStage::ShowTheFace()
{
	Wanted = 1.0f;
}

void ACataclysmFigureStage::MoveNearerBy(float Steps)
{
	Wanted = FMath::Clamp(Wanted + Steps * WheelStep, 0.0f, 1.0f);
}

void ACataclysmFigureStage::StandAcross(float InAcross)
{
	Across = InAcross;
	PlaceTheCamera();
}

void ACataclysmFigureStage::Glide(float Seconds)
{
	if (Now == Wanted)
	{
		return;
	}
	Now = FMath::FInterpTo(Now, Wanted, Seconds, GlideSpeed);
	// IT ARRIVES: a glide that only ever halves what is left never does.
	if (FMath::IsNearlyEqual(Now, Wanted, 0.002f))
	{
		Now = Wanted;
	}
	PlaceTheCamera();
}

void ACataclysmFigureStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Glide(DeltaSeconds);
	if (Capture)
	{
		Capture->CaptureSceneDeferred();
	}
}

ACataclysmFigureStage* ACataclysmFigureStage::ForAPicture(ACataclysmPlayerCharacter& Of, FIntPoint Dots)
{
	UWorld* const World = Of.GetWorld();
	if (!World || Dots.X <= 0 || Dots.Y <= 0)
	{
		return nullptr;
	}
	const FTransform At(FVector(Of.GetActorLocation().X, Of.GetActorLocation().Y, -50000.0));
	ACataclysmFigureStage* const Stage = World->SpawnActorDeferred<ACataclysmFigureStage>(
		StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Stage)
	{
		return nullptr;
	}
	Stage->bForAPicture = true;
	// BEFORE THE STAGE BEGINS TO PLAY, which dresses its own figure; and the camera stands for this look's height.
	if (const ACataclysmPlayerState* const State = Of.GetPlayerState<ACataclysmPlayerState>())
	{
		Stage->Look = State->GetLook();
	}
	Stage->Hall->SetVisibility(false, /*bPropagateToChildren=*/true);
	Stage->SetTickableWhenPaused(true);
	Stage->PrimaryActorTick.TickInterval = 1.0f / PicturesASecond;
	Stage->FinishSpawning(At);

	USceneCaptureComponent2D* const Capture = NewObject<USceneCaptureComponent2D>(Stage);
	Capture->SetupAttachment(Stage->Root);
	Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Stage);
	Capture->TextureTarget->ClearColor = FLinearColor::Black;
	// AS LIGHT AND NOT AS SCREEN NUMBERS, in halves of a float: the interface lays the screen's brightness curve on once, as on every
	// picture. In a picture of 8 bits it was laid on twice, and the figure had chalk skin; told not to, the engine's own noise of one
	// step in 255 stood in the dark as coloured dots (`BackbufferQuantizationDithering`, PostProcessTonemap.cpp). 2026-12-31.
	Capture->TextureTarget->InitCustomFormat(Dots.X * DotsToOne, Dots.Y * DotsToOne, PF_FloatRGBA, /*bInForceLinearGamma=*/true);
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalToneCurveHDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	// THE PICTURE BEFORE IS KEPT, which is what makes hair and thin edges smooth.
	Capture->bAlwaysPersistRenderingState = true;
	// THE ENGINE COUNTS THE ANGLE ACROSS; the stage holds the one up and down.
	Capture->FOVAngle = FMath::RadiansToDegrees(2.0f * FMath::Atan(
		FMath::Tan(FMath::DegreesToRadians(FieldOfViewDegrees / 2.0f)) * Dots.X / Dots.Y));
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->ShowOnlyActors.Add(Stage);
	// ONLY THE STAGE'S THREE LAMPS: the level's sun, sky and fog stay with the level. AS SETTINGS AND NOT AS FLAGS: each time the
	// component is registered the engine takes all its flags from the class's defaults and puts only the settings on them
	// (`USceneCaptureComponent::UpdateShowFlags`). Flags set here before that left the figure in the level's daylight.
	TArray<FEngineShowFlagsSetting> Off;
	for (const TCHAR* const Flag : {TEXT("DirectionalLights"), TEXT("SkyLighting"), TEXT("Atmosphere"), TEXT("Fog"),
									TEXT("VolumetricFog"), TEXT("MotionBlur"), TEXT("DepthOfField")})
	{
		FEngineShowFlagsSetting& Setting = Off.AddDefaulted_GetRef();
		Setting.ShowFlagName = Flag;
		Setting.Enabled = false;
	}
	Capture->SetShowFlagSettings(Off);
	Capture->RegisterComponent();
	Stage->Capture = Capture;
	Stage->LightTheGear();
	Stage->StandAs(Of);
	return Stage;
}

void ACataclysmFigureStage::LightTheGear()
{
	namespace Measures = CataclysmFigureStageMeasures;

	// PANELS MOSTLY FOR WHAT SHINES: skin and cloth take a third of their light, so that the face keeps the look it was given.
	const auto Hang = [this](const FVector& Stands, float WideCm, float HighCm, float Strength, float ForCloth = 0.35f)
	{
		URectLightComponent* const Panel = NewObject<URectLightComponent>(this);
		Panel->SetupAttachment(Root);
		Panel->SetMobility(EComponentMobility::Movable);
		Panel->SetRelativeLocationAndRotation(Stands, (Measures::Chest - Stands).Rotation());
		Panel->IntensityUnits = ELightUnits::Candelas;
		Panel->Intensity = Strength;
		Panel->LightColor = Measures::FaintCold.ToFColor(/*bSRGB=*/true);
		Panel->SourceWidth = WideCm;
		Panel->SourceHeight = HighCm;
		Panel->AttenuationRadius = 900.0f;
		Panel->DiffuseScale = ForCloth;
		Panel->CastShadows = false;
		Panel->RegisterComponent();
	};
	Hang(FVector(280.0, -60.0, 150.0), 200.0f, 240.0f, GearFrontCandelas);
	Hang(FVector(-140.0, 260.0, 150.0), 70.0f, 240.0f, GearSideCandelas);
	// A FAINT PANEL ON EVERY SIDE, FOR METAL ALONE: see `RoomCandelas`. Where each stands, how wide and high it is, and its share of that number.
	static const struct { FVector Stands; float WideCm; float HighCm; float Share; } Room[] = {
		{FVector(330.0, 0.0, 195.0), 700.0f, 210.0f, 0.34f},	// before it, the upper half
		{FVector(330.0, 0.0, -15.0), 700.0f, 210.0f, 0.15f},	// and the lower half, which shins and boots show
		{FVector(80.0, 340.0, 100.0), 500.0f, 420.0f, 0.48f},	// the picture's left
		{FVector(80.0, -340.0, 100.0), 500.0f, 420.0f, 0.32f},	// its right, darker, so that a limb stays round
		{FVector(60.0, 0.0, 360.0), 600.0f, 500.0f, 1.0f},		// over it: what slopes up, as a helmet, shoulders and the breastplate's upper half
		{FVector(150.0, 0.0, -140.0), 500.0f, 500.0f, 0.13f}};	// under it: what slopes down
	for (const auto& Panel : Room)
	{
		Hang(Panel.Stands, Panel.WideCm, Panel.HighCm, RoomCandelas * Panel.Share, /*ForCloth=*/0.0f);
	}
	Hang(FVector(280.0, -60.0, -45.0), 200.0f, 150.0f, GearLowCandelas);

	// A WALL OF THE HALL'S STONE, 3 m behind the figure, and its lamp, which stands behind the figure and never reaches it.
	UStaticMeshComponent* const Wall = NewObject<UStaticMeshComponent>(this);
	Wall->SetupAttachment(Root);
	Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall->SetGenerateOverlapEvents(false);
	Wall->SetStaticMesh(Cast<UStaticMesh>(FSoftObjectPath(ACataclysmDungeonFloor::BlockMeshPath).TryLoad()));
	Wall->SetMaterial(0, Cast<UMaterialInterface>(FSoftObjectPath(ACataclysmDungeonFloor::WallStonePath).TryLoad()));
	Wall->SetRelativeLocation(FVector(-330.0, 0.0, 250.0));
	Wall->SetRelativeScale3D(FVector(0.4, 12.0, 6.0));
	Wall->RegisterComponent();
	const FVector Stands(-120.0, 90.0, 300.0);
	USpotLightComponent* const Lamp = NewObject<USpotLightComponent>(this);
	Lamp->SetupAttachment(Root);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetRelativeLocationAndRotation(Stands, (FVector(-310.0, 0.0, 120.0) - Stands).Rotation());
	Lamp->IntensityUnits = ELightUnits::Candelas;
	Lamp->Intensity = BackdropCandelas;
	Lamp->LightColor = Measures::Cold.ToFColor(/*bSRGB=*/true);
	Lamp->OuterConeAngle = 50.0f;
	Lamp->InnerConeAngle = 0.0f;
	Lamp->AttenuationRadius = 700.0f;
	Lamp->CastShadows = false;
	Lamp->RegisterComponent();
}

UTextureRenderTarget2D* ACataclysmFigureStage::GetPicture() const
{
	return Capture ? Capture->TextureTarget.Get() : nullptr;
}

void ACataclysmFigureStage::KeepUpWith(ACataclysmPlayerCharacter& Of)
{
	if (Of.GetMesh() && CataclysmPlayerFigure::SeenAs(Of, *Of.GetMesh()) != CopiedFrom)
	{
		StandAs(Of);
	}
	else if (Copy)
	{
		// THE SAME PIECES, BUT AN ITEM MAY HAVE GOT BETTER AT THE FORGE, and then its piece is drawn less worn.
		CataclysmPlayerFigure::KeepLike(*this, *Copy, Of, *Of.GetMesh());
	}
}

void ACataclysmFigureStage::StandAs(ACataclysmPlayerCharacter& Of)
{
	if (Copy)
	{
		// ITS HEAD, ITS HAIR, WHAT IT WEARS AND WHAT IT HOLDS GO WITH IT.
		TArray<USceneComponent*> Parts;
		Copy->GetChildrenComponents(/*bIncludeAllDescendants=*/true, Parts);
		for (USceneComponent* const Part : Parts)
		{
			Part->DestroyComponent();
		}
		Copy->DestroyComponent();
		Copy = nullptr;
	}
	USkeletalMeshComponent* const Theirs = Of.GetMesh();
	CopiedFrom = Theirs ? CataclysmPlayerFigure::SeenAs(Of, *Theirs) : TArray<FObjectKey>();
	if (Theirs && CataclysmPlayerFigure::IsOurOwn(Of, *Theirs))
	{
		CataclysmPlayerFigure::FCopyAs As;
		As.bStill = false;
		As.bWhatItHolds = true;
		As.bCastsShadow = true;
		Copy = CataclysmPlayerFigure::CopyOf(*this, *Theirs, As).Body;
	}
	// WITHOUT A BODY OF OUR OWN THE GREY FIGURE STANDS HERE, which `BeginPlay` has dressed.
	Figure->SetVisibility(Copy == nullptr, /*bPropagateToChildren=*/true);
	if (Copy)
	{
		// ON THE TURNTABLE, WITH ITS FEET ON THE FLOOR: it hangs in the player's capsule until here.
		Copy->AttachToComponent(Turntable, FAttachmentTransformRules::KeepRelativeTransform);
		Copy->SetRelativeLocation(FVector::ZeroVector);
		UCataclysmCreatureAnimInstance::PlayLoop(Copy, Cast<UAnimSequence>(FSoftObjectPath(IdleClipPath).TryLoad()), /*bLooping=*/true);
		for (USkeletalMeshComponent* const Mesh : CataclysmPlayerFigure::Meshes(*this, *Copy))
		{
			// THE ENGINE JUDGES BOTH BY THE GAME'S VIEW, which never sees this figure.
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Mesh->SetForcedLOD(1);
		}
	}
	HideFromTheGame();
	PlaceTheCamera();
}

void ACataclysmFigureStage::HideFromTheGame()
{
	ForEachComponent<UActorComponent>(/*bIncludeFromChildActors=*/false, [](UActorComponent* Component)
	{
		Component->SetTickableWhenPaused(true);
		if (UPrimitiveComponent* const Seen = Cast<UPrimitiveComponent>(Component))
		{
			Seen->SetVisibleInSceneCaptureOnly(true);
		}
	});
}

void ACataclysmFigureStage::PlaceTheCamera()
{
	const FTransform Stands = CameraFor(Now, static_cast<float>(Look.HeightCm), Across);
	Camera->SetRelativeTransform(Stands);
	Camera->PostProcessSettings.DepthOfFieldFocalDistance = static_cast<float>(Stands.GetLocation().X) - FaceBeforeTheMiddleCm;
	if (Capture)
	{
		Capture->SetRelativeTransform(Stands);
	}

	// THE LAMPS ON THE FIGURE, all three by the one number of `Cataclysm.StageLight`, so that they keep their strengths against
	// each other.
	const float OnTheFigure = FMath::Max(CVarCataclysmStageLight.GetValueOnGameThread(), 0.0f);
	KeyLight->SetIntensity(KeyCandelas * OnTheFigure);
	RimLight->SetIntensity(RimCandelas * OnTheFigure);
	FillLight->SetIntensity(FillCandelas * OnTheFigure);

	// THE FACE ALONE IS LOOKED AT when the camera is there: the hall steps back.
	const float Left = FMath::Lerp(1.0f, HallLightAtTheFace, Now);
	HallLight->SetIntensity(HallCandelas * Left);
	NightLight->SetIntensity(NightCandelas * Left);
	SpillLight->SetIntensity(SpillCandelas * Left);
}
