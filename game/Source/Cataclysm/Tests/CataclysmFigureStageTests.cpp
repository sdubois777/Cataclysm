// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/AnimationAsset.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponentBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Interface/CataclysmFigureArea.h"
#include "Interface/CataclysmNewCharacterWidget.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "ProceduralMeshComponent.h"
#include "Player/CataclysmFrontEndGameMode.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

/**
 * The stage a character stands on while its look is chosen (`ACataclysmFigureStage`), behind the new-character screen. The owner,
 * 2026-12-30: "Let's just do the sliders".
 *
 * WHAT THESE GUARD. The coordinator's rulings of that day: the figure is never cut at the feet or the head; it is as large at 1920 as
 * at 2560 by 1080 and stands in the middle of the screen's free space; the light comes from the picture's upper left as in the game,
 * with a weak cold one from behind, and the hall behind has weak lamps of its own that leave the figure alone; a drag turns the figure and not the light; the wheel goes from the whole figure
 * to the face and no further; the front end stands one stage and takes it away again.
 *
 * WHAT THEY DO NOT COVER. Anything a person sees: how bright the lamps are, whether the stone is seen, whether the figure is whole in
 * the picture the engine draws. A test has no picture: `Cataclysm.LookShots` takes them. Nor a press of the mouse, which a test world
 * has no screen for: the screen's two functions that a press and the wheel call are tested, and the press itself is the owner's.
 */
namespace CataclysmFigureStageTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	inline ACataclysmFigureStage* StandAStage(UWorld* World)
	{
		return World->SpawnActor<ACataclysmFigureStage>(FVector(300.0, -200.0, 50.0), FRotator::ZeroRotator);
	}

	/** A point of the stage as the camera sees it: X before it, Y to the picture's right, Z up the picture. */
	inline FVector AsTheCameraSees(const FTransform& CameraOnStage, const FVector& OnStage)
	{
		return CameraOnStage.InverseTransformPosition(OnStage);
	}

	inline float HalfFieldTangent()
	{
		return FMath::Tan(FMath::DegreesToRadians(ACataclysmFigureStage::FieldOfViewDegrees / 2.0f));
	}
}

/**
 * NEVER CUT AT THE FEET OR THE HEAD. The whole figure's picture reaches under the feet and over the tallest hair of the tallest
 * figure, and is the same picture for every height, so that the height slider is seen; the face's picture reaches over the hair and
 * under the chin of the shortest and the tallest. The camera stands as far off as its field of view needs for that. Half way in is as
 * much nearer than the whole as the face is nearer than it. Prints "STAGE VIEW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageNeverCutTest,
	"Cataclysm.FigureStage.TheWholeFigureAndTheFaceAreNeverCutAtAnyHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageNeverCutTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;
	using Stage = ACataclysmFigureStage;

	const float Whole = Stage::ViewHeightCm(0.0f);
	const float Face = Stage::ViewHeightCm(1.0f);
	const float Half = Stage::ViewHeightCm(0.5f);
	TestTrue(TEXT("the whole figure's picture shows more than the tallest figure"), Whole > 195.0f + Stage::RoomForHairCm);
	TestEqual(TEXT("the face's picture shows what the stage says it shows"), Face, Stage::FaceViewCm, 0.01f);
	TestEqual(TEXT("half way in is as much nearer than the whole as the face is nearer than it"), Half * Half, Whole * Face, 1.0f);
	TestEqual(TEXT("a nearness past the face is the face"), Stage::ViewHeightCm(3.0f), Face, 0.01f);
	TestEqual(TEXT("and one before the whole figure the whole figure"), Stage::ViewHeightCm(-2.0f), Whole, 0.01f);

	for (const int32 HeightCm : {CataclysmCharacterLook::LeastHeightCmWoman, CataclysmCharacterLook::DefaultHeightCmMan,
								 CataclysmCharacterLook::MostHeightCmMan})
	{
		const float Height = static_cast<float>(HeightCm);
		const float WholeMiddle = Stage::ViewMiddleCm(0.0f, Height);
		const float FaceMiddle = Stage::ViewMiddleCm(1.0f, Height);
		const float WholeBottom = WholeMiddle - Whole / 2.0f;
		const float WholeTop = WholeMiddle + Whole / 2.0f;
		const float FaceBottom = FaceMiddle - Face / 2.0f;
		const float FaceTop = FaceMiddle + Face / 2.0f;
		AddInfo(FString::Printf(TEXT("STAGE VIEW: %d cm: whole %.1f to %.1f, face %.1f to %.1f, camera %.0f and %.0f cm off"), HeightCm,
								WholeBottom, WholeTop, FaceBottom, FaceTop, Stage::CameraFor(0.0f, Height, 0.0f).GetLocation().X,
								Stage::CameraFor(1.0f, Height, 0.0f).GetLocation().X));

		TestTrue(FString::Printf(TEXT("%d cm: the whole picture begins under the feet"), HeightCm), WholeBottom <= -5.0f);
		TestTrue(FString::Printf(TEXT("%d cm: and ends over the hair"), HeightCm), WholeTop >= Height + Stage::RoomForHairCm);
		TestEqual(FString::Printf(TEXT("%d cm: it is the same picture for every height"), HeightCm), WholeBottom, Stage::WholeViewBottomCm,
				  0.01f);
		TestTrue(FString::Printf(TEXT("%d cm: the face's picture ends over the hair"), HeightCm), FaceTop >= Height + Stage::RoomForHairCm);
		// THE CHIN is at about 0.87 of a figure's height, the collar bones at about 0.82.
		TestTrue(FString::Printf(TEXT("%d cm: and begins under the chin"), HeightCm), FaceBottom <= Height * 0.84f);
		TestTrue(FString::Printf(TEXT("%d cm: and is a near view: it begins over the chest"), HeightCm), FaceBottom >= Height * 0.70f);

		for (const float Nearness : {0.0f, 0.5f, 1.0f})
		{
			const FTransform Camera = Stage::CameraFor(Nearness, Height, 0.0f);
			const FVector Middle(0.0, 0.0, Stage::ViewMiddleCm(Nearness, Height));
			const FVector Seen = AsTheCameraSees(Camera, Middle);
			TestTrue(TEXT("the camera looks at the figure from before it"), Seen.X > 0.0 && Camera.GetLocation().X > 0.0);
			TestEqual(TEXT("with the picture's middle on the figure"), static_cast<float>(Seen.Z), 0.0f, 0.01f);
			TestEqual(TEXT("as far off as shows that much of it"), static_cast<float>(Seen.X) * 2.0f * HalfFieldTangent(),
					  Stage::ViewHeightCm(Nearness), 0.05f);
		}
	}
	return true;
}

/**
 * THE FIGURE STANDS IN THE MIDDLE OF THE FREE SPACE, AND AS LARGE AT BOTH SCREEN SIZES. The screen's panels are 560 and 640 units wide
 * on a screen 1080 high, so the free middle lies a little left of the screen's middle; the camera steps aside by that share of the
 * picture's height, which is the same share at 1920 and at 2560 wide. The camera holds the picture's HEIGHT: an aspect ratio of 1 and
 * the engine's constraint on Y, since the engine reads a camera's field of view as its width's. Prints "STAGE ACROSS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageAcrossTest,
	"Cataclysm.FigureStage.TheFigureStandsInTheMiddleOfTheFreeSpaceAtBothScreenSizes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageAcrossTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;
	using Stage = ACataclysmFigureStage;

	// THE GENERATOR'S TWO WIDTHS (`tools/generate_interface_assets.py`), on the two screens the owner and the pictures use.
	const float Left = 560.0f;
	const float Right = 640.0f;
	const float Narrow = UCataclysmFigureArea::AcrossFor(FVector2D(1920.0, 1080.0), Left + (1920.0f - Left - Right) / 2.0f);
	const float Wide = UCataclysmFigureArea::AcrossFor(FVector2D(2560.0, 1080.0), Left + (2560.0f - Left - Right) / 2.0f);
	AddInfo(FString::Printf(TEXT("STAGE ACROSS: 1920 wide %.4f, 2560 wide %.4f of the picture's height"), Narrow, Wide));
	TestEqual(TEXT("the free space's middle is the same share of the height at both sizes"), Narrow, Wide, 1.0e-5f);
	TestEqual(TEXT("40 units left of the screen's middle, of 1080"), Narrow, -40.0f / 1080.0f, 1.0e-5f);
	TestEqual(TEXT("a screen without a height says the middle"), UCataclysmFigureArea::AcrossFor(FVector2D(1920.0, 0.0), 100.0f),
			  0.0f);

	// A ROOM SMALLER THAN THE SCREEN IS LAID OUT FOR shrinks the whole screen, so that the figure keeps its place between the panels.
	TestEqual(TEXT("1920 by 1080 is not shrunk"), UCataclysmFigureArea::FitFor(FVector2D(1920.0, 1080.0)), 1.0f);
	TestEqual(TEXT("nor is a wider one"), UCataclysmFigureArea::FitFor(FVector2D(2560.0, 1080.0)), 1.0f);
	TestEqual(TEXT("an interface size of 150% leaves 1280 by 720 units, and the screen shrinks to two thirds"),
			  UCataclysmFigureArea::FitFor(FVector2D(1280.0, 720.0)), 2.0f / 3.0f, 1.0e-5f);
	TestEqual(TEXT("the narrower side decides"), UCataclysmFigureArea::FitFor(FVector2D(1440.0, 1080.0)), 0.75f, 1.0e-5f);
	TestEqual(TEXT("a screen without a size yet is not shrunk"), UCataclysmFigureArea::FitFor(FVector2D::ZeroVector), 1.0f);

	for (const float Across : {Narrow, 0.0f, 0.2f})
	{
		for (const float Nearness : {0.0f, 1.0f})
		{
			const FTransform Camera = Stage::CameraFor(Nearness, 180.0f, Across);
			const FVector Seen = AsTheCameraSees(Camera, FVector(0.0, 0.0, Stage::ViewMiddleCm(Nearness, 180.0f)));
			TestEqual(FString::Printf(TEXT("across %.3f, nearness %.0f: the figure stands that share of the picture's height to the right"),
									  Across, Nearness),
					  static_cast<float>(Seen.Y) / Stage::ViewHeightCm(Nearness), Across, 1.0e-4f);
		}
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const ACataclysmFigureStage* Stands = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stands))
	{
		return false;
	}
	const UCameraComponent* Camera = Stands->GetCamera();
	TestTrue(TEXT("the camera holds the picture's height: the engine's constraint on Y, said by the camera itself"),
			 Camera->bOverrideAspectRatioAxisConstraint && Camera->AspectRatioAxisConstraint == EAspectRatioAxisConstraint::AspectRatio_MaintainYFOV);
	TestFalse(TEXT("with no black bars"), static_cast<bool>(Camera->bConstrainAspectRatio));
	TestEqual(TEXT("its field of view is the stage's"), Camera->FieldOfView, Stage::FieldOfViewDegrees, 0.001f);
	TestEqual(TEXT("at an aspect ratio of 1, where the width's field of view and the height's are one number"), Camera->AspectRatio, 1.0f,
			  0.001f);
	return true;
}

/**
 * WHAT STANDS ON THE STAGE. The grey figure with its feet on the stage's middle, in the player's idle clip, looping; our own stone
 * under it with its top where the feet stand; and three lamps that light it (the hall has its own, below): a warm one in front, to the picture's upper left,
 * the strongest, which casts the shadows; a weak cold one behind on the other side; a faint cold one in front without a shadow. Each
 * looks at the figure. Prints "STAGE HOLDS" and "STAGE LAMP".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageHoldsTest,
	"Cataclysm.FigureStage.TheGreyFigureStandsIdleOnStoneUnderAWarmLampFromTheUpperLeftAndAColdOneBehind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageHoldsTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	const FTransform OnStage = Stage->GetActorTransform();

	// THE FIGURE.
	USkeletalMeshComponent* Figure = Stage->GetFigure();
	const UAnimSingleNodeInstance* Single = Figure->GetSingleNodeInstance();
	const UAnimationAsset* Clip = Single ? Single->GetAnimationAsset() : nullptr;
	AddInfo(FString::Printf(TEXT("STAGE HOLDS: body %s, clip %s, %s, %s; floor %s in %s"),
							Figure->GetSkeletalMeshAsset() ? *Figure->GetSkeletalMeshAsset()->GetName() : TEXT("NONE"),
							Clip ? *Clip->GetName() : TEXT("NONE"), Figure->IsPlaying() ? TEXT("playing") : TEXT("STILL"),
							Single && Single->IsLooping() ? TEXT("looping") : TEXT("ONCE"),
							Stage->GetFloor()->GetStaticMesh() ? *Stage->GetFloor()->GetStaticMesh()->GetName() : TEXT("NONE"),
							Stage->GetFloor()->GetMaterial(0) ? *Stage->GetFloor()->GetMaterial(0)->GetName() : TEXT("NONE")));
	TestNotNull(TEXT("the figure has a body"), Figure->GetSkeletalMeshAsset());
	if (TestNotNull(TEXT("it stands in a clip"), Clip))
	{
		TestTrue(TEXT("the player's idle clip"), FString(ACataclysmFigureStage::IdleClipPath).EndsWith(Clip->GetName()));
	}
	TestTrue(TEXT("which plays"), Figure->IsPlaying());
	TestTrue(TEXT("and begins again when it ends"), Single && Single->IsLooping());
	TestTrue(TEXT("its feet are on the stage's middle, at height 0"),
			 OnStage.InverseTransformPosition(Figure->GetComponentLocation()).IsNearlyZero(0.01));
	// THE MANNEQUIN FACES +Y AS IT WAS MADE; on the stage its front is toward the camera, +X.
	const FVector Front = OnStage.InverseTransformVectorNoScale(Figure->GetComponentTransform().TransformVectorNoScale(FVector::YAxisVector));
	TestTrue(TEXT("it faces the camera"), Front.Equals(FVector::XAxisVector, 0.001));

	// THE STONE.
	const UStaticMeshComponent* Floor = Stage->GetFloor();
	TestNotNull(TEXT("the floor has a shape"), Floor->GetStaticMesh().Get());
	if (const UMaterialInterface* Stone = Floor->GetMaterial(0); TestNotNull(TEXT("the floor has a material"), Stone))
	{
		TestEqual(TEXT("our own stone, the dungeon's"), Stone->GetName(), FString(TEXT("M_Dungeon_Floor")));
	}
	const FBoxSphereBounds FloorBounds = Floor->Bounds;
	TestEqual(TEXT("the stone's top is where the feet stand"), static_cast<float>(FloorBounds.Origin.Z + FloorBounds.BoxExtent.Z),
			  static_cast<float>(OnStage.GetLocation().Z), 0.1f);
	TestTrue(TEXT("and it reaches farther than the whole figure's camera stands off"),
			 FloorBounds.BoxExtent.X > ACataclysmFigureStage::CameraFor(0.0f, 180.0f, 0.0f).GetLocation().X);

	// THE LAMPS, AND NOTHING ELSE THAT SHINES.
	TInlineComponentArray<ULightComponentBase*> Lights(Stage);
	TestEqual(TEXT("three lamps stand round the figure and three in the hall"), Lights.Num(), 6);
	int32 OtherLights = 0;
	for (TObjectIterator<ULightComponentBase> Light; Light; ++Light)
	{
		OtherLights += Light->GetWorld() == World && Light->GetOwner() != Stage ? 1 : 0;
	}
	TestEqual(TEXT("and nothing else in the level shines: no sun, no sky"), OtherLights, 0);

	const FTransform Camera = Stage->GetCamera()->GetRelativeTransform();
	auto Lamp = [&](const TCHAR* Name, const USpotLightComponent* Light)
	{
		const FVector Stands = Light->GetRelativeLocation();
		const FVector Seen = AsTheCameraSees(Camera, Stands);
		const FVector ToTheFigure = (FVector(0.0, 0.0, Stands.Z) - Stands).GetSafeNormal();
		const float Aim = static_cast<float>(FVector::DotProduct(Light->GetRelativeRotation().Vector().GetSafeNormal2D(), ToTheFigure));
		AddInfo(FString::Printf(TEXT("STAGE LAMP: %s: %.0f cd, colour %s, stands %s (to the camera: %.0f right, %.0f up), aimed %.3f, %s"), Name,
								Light->Intensity, *Light->LightColor.ToString(), *Stands.ToCompactString(), Seen.Y, Seen.Z, Aim,
								Light->CastShadows ? TEXT("shadows") : TEXT("no shadow")));
		TestEqual(FString::Printf(TEXT("%s is counted in candelas"), Name), Light->IntensityUnits, ELightUnits::Candelas);
		TestTrue(FString::Printf(TEXT("%s looks at the figure"), Name), Aim > 0.99f);
		TestTrue(FString::Printf(TEXT("%s looks down on it"), Name), Light->GetRelativeRotation().Vector().Z < 0.0);
		TestTrue(FString::Printf(TEXT("%s stands over the stone and its light reaches the figure"), Name),
				 Stands.Z > 0.0 && Light->AttenuationRadius > static_cast<float>(Stands.Size()));
		return Seen;
	};
	const USpotLightComponent* Key = Stage->GetKeyLight();
	const USpotLightComponent* Rim = Stage->GetRimLight();
	const USpotLightComponent* Fill = Stage->GetFillLight();
	const FVector KeySeen = Lamp(TEXT("the warm lamp"), Key);
	const FVector RimSeen = Lamp(TEXT("the cold lamp behind"), Rim);
	Lamp(TEXT("the faint lamp in front"), Fill);

	TestTrue(TEXT("THE LIGHT COMES FROM THE PICTURE'S UPPER LEFT: the warm lamp stands to the camera's left"), KeySeen.Y < -100.0);
	TestTrue(TEXT("over the tallest head"), Key->GetRelativeLocation().Z > 195.0 + ACataclysmFigureStage::RoomForHairCm);
	TestTrue(TEXT("and before the figure, on the camera's side"), Key->GetRelativeLocation().X > 100.0);
	TestTrue(TEXT("it is warm"), Key->LightColor.R > Key->LightColor.B);
	TestTrue(TEXT("it casts the shadows"), static_cast<bool>(Key->CastShadows));
	TestEqual(TEXT("at the strength the stage names"), Key->Intensity, ACataclysmFigureStage::KeyCandelas, 0.01f);

	TestTrue(TEXT("THE COLD LAMP STANDS BEHIND THE FIGURE"), Rim->GetRelativeLocation().X < -100.0);
	TestTrue(TEXT("on the other side of the picture"), RimSeen.Y > 100.0);
	TestTrue(TEXT("it is cold"), Rim->LightColor.B > Rim->LightColor.R);
	TestTrue(TEXT("and weak: under half the warm lamp"), Rim->Intensity < Key->Intensity * 0.5f);

	TestTrue(TEXT("the faint lamp is the weakest by far"), Fill->Intensity < Rim->Intensity * 0.5f);
	TestFalse(TEXT("and lays no second shadow before the feet"), static_cast<bool>(Fill->CastShadows));
	TestTrue(TEXT("it stands before the figure, on the side away from the warm lamp"),
			 Fill->GetRelativeLocation().X > 100.0 && Fill->GetRelativeLocation().Y * Key->GetRelativeLocation().Y < 0.0);
	return true;
}

/**
 * THE HALL BEHIND THE FIGURE IS WHOLE AND STAYS SECOND. Every block and every thing has its model and its surface, and stands at least
 * 3.5 m behind the figure; nothing in it can be touched; its three lamps are cold and none of them shines on the figure, so that the light
 * on it is the same with and without the hall; at the face their light is less and the camera is sharp at the face; the mist lies below the
 * knee and begins behind the feet. Prints "STAGE HALL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageHallTest,
	"Cataclysm.FigureStage.TheRuinedHallStandsWellBehindTheFigureAndItsLampsLeaveTheFigureAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageHallTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	const FVector At = Stage->GetActorLocation();

	const UInstancedStaticMeshComponent* Stones = Stage->GetHallStones();
	TestTrue(TEXT("blocks of stone stand there"), Stones->GetInstanceCount() >= 15);
	TestNotNull(TEXT("they have a shape"), Stones->GetStaticMesh().Get());
	if (const UMaterialInterface* Stone = Stones->GetMaterial(0); TestNotNull(TEXT("they have a surface"), Stone))
	{
		TestEqual(TEXT("the dungeon's wall"), Stone->GetName(), FString(TEXT("M_Dungeon_Wall")));
	}
	double Nearest = Stones->CalcBounds(Stones->GetComponentTransform()).GetBox().Max.X - At.X;
	TestEqual(TEXT("no block can be touched"), Stones->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	for (const TObjectPtr<UStaticMeshComponent>& Thing : Stage->GetHallThings())
	{
		TestNotNull(FString::Printf(TEXT("%s has its model"), *Thing->GetName()), Thing->GetStaticMesh().Get());
		TestNotNull(FString::Printf(TEXT("%s has its surface"), *Thing->GetName()), Thing->GetMaterial(0));
		TestEqual(FString::Printf(TEXT("%s cannot be touched"), *Thing->GetName()), Thing->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		Nearest = FMath::Max(Nearest, Thing->Bounds.GetBox().Max.X - At.X);
	}
	AddInfo(FString::Printf(TEXT("STAGE HALL: %d blocks, %d things, the nearest %.0f cm behind the figure"), Stones->GetInstanceCount(),
							Stage->GetHallThings().Num(), -Nearest));
	TestTrue(TEXT("ALL OF IT IS WELL BEHIND THE FIGURE"), Nearest < -350.0);

	const USpotLightComponent* Lamps[] = {Stage->GetHallLight(), Stage->GetNightLight(), Stage->GetSpillLight()};
	float Whole[UE_ARRAY_COUNT(Lamps)] = {};
	for (int32 Each = 0; Each < UE_ARRAY_COUNT(Lamps); ++Each)
	{
		const USpotLightComponent* Lamp = Lamps[Each];
		Whole[Each] = Lamp->Intensity;
		TestEqual(FString::Printf(TEXT("%s is counted in candelas"), *Lamp->GetName()), Lamp->IntensityUnits, ELightUnits::Candelas);
		TestTrue(FString::Printf(TEXT("%s is cold"), *Lamp->GetName()), Lamp->LightColor.B > Lamp->LightColor.R);
		TestTrue(FString::Printf(TEXT("%s is weaker than the lamp that lights the figure"), *Lamp->GetName()),
				 Lamp->Intensity < ACataclysmFigureStage::KeyCandelas);
		// NOT ONE POINT OF THE TALLEST FIGURE IN ITS CONE, or farther than it reaches.
		double Closest = 180.0;
		for (double Height = 0.0; Height <= 207.0; Height += 9.0)
		{
			const FVector To = FVector(0.0, 0.0, Height) - Lamp->GetRelativeLocation();
			const double Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(To.GetSafeNormal(), Lamp->GetRelativeRotation().Vector())));
			Closest = To.Size() < Lamp->AttenuationRadius ? FMath::Min(Closest, Off) : Closest;
		}
		AddInfo(FString::Printf(TEXT("STAGE HALL: %s, %.0f cd, passes the figure by %.1f degrees"), *Lamp->GetName(), Lamp->Intensity,
								Closest - Lamp->OuterConeAngle));
		TestTrue(FString::Printf(TEXT("%s LEAVES THE FIGURE ALONE"), *Lamp->GetName()), Closest > Lamp->OuterConeAngle);
	}

	const FBox MistBox = Stage->GetMist()->Bounds.GetBox();
	TestTrue(TEXT("the mist is seen"), Stage->GetMist()->GetVisibleFlag());
	TestTrue(TEXT("it lies below the knee"), MistBox.Max.Z - At.Z < 48.0);
	TestTrue(TEXT("and begins behind the feet"), MistBox.Max.X - At.X < -30.0);

	// SHARP AT THE FIGURE, in both views.
	const auto SharpAt = [Stage]() { return Stage->GetCamera()->GetRelativeLocation().X - Stage->GetCamera()->PostProcessSettings.DepthOfFieldFocalDistance; };
	TestTrue(TEXT("the camera is told what is sharp"), static_cast<bool>(Stage->GetCamera()->PostProcessSettings.bOverride_DepthOfFieldFocalDistance));
	TestEqual(TEXT("the whole figure is sharp"), static_cast<float>(SharpAt()), ACataclysmFigureStage::FaceBeforeTheMiddleCm, 0.1f);
	Stage->ShowTheFace();
	for (int32 Step = 0; Step < 200 && Stage->NearnessNow() < 1.0f; ++Step)
	{
		Stage->Glide(0.05f);
	}
	TestEqual(TEXT("set-up: the camera is at the face"), Stage->NearnessNow(), 1.0f);
	TestEqual(TEXT("the face is sharp"), static_cast<float>(SharpAt()), ACataclysmFigureStage::FaceBeforeTheMiddleCm, 0.1f);
	for (int32 Each = 0; Each < UE_ARRAY_COUNT(Lamps); ++Each)
	{
		TestEqual(FString::Printf(TEXT("%s steps back at the face"), *Lamps[Each]->GetName()), Lamps[Each]->Intensity,
				  Whole[Each] * ACataclysmFigureStage::HallLightAtTheFace, 0.01f);
	}
	TestEqual(TEXT("and the figure's own light stays"), Stage->GetKeyLight()->Intensity, ACataclysmFigureStage::KeyCandelas, 0.01f);
	return true;
}

/**
 * NOTHING BEHIND THE HEAD TOUCHES ITS OUTLINE. For the shortest and the tallest figure, on both screens' places in the picture, what the
 * camera sees round the head, up to 20 cm from its middle, is one and the same block of the hall. Prints "STAGE HEAD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageHeadTest,
	"Cataclysm.FigureStage.BehindTheHeadIsOnePlainPieceOfWallAtEveryHeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageHeadTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	const UInstancedStaticMeshComponent* Stones = Stage->GetHallStones();
	/** The block this sight meets first, or none. A block is the engine's cube, 100 cm each way about its middle. */
	const auto Meets = [Stones](const FVector& From, const FVector& Through)
	{
		int32 First = INDEX_NONE;
		double Soonest = TNumericLimits<double>::Max();
		for (int32 Each = 0; Each < Stones->GetInstanceCount(); ++Each)
		{
			FTransform Place;
			Stones->GetInstanceTransform(Each, Place, /*bWorldSpace=*/false);
			const FVector Eye = Place.InverseTransformPosition(From);
			const FVector Way = Place.InverseTransformPosition(Through) - Eye;
			double In = 0.0;
			double Out = TNumericLimits<double>::Max();
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				const double One = (-50.0 - Eye[Axis]) / Way[Axis];
				const double Two = (50.0 - Eye[Axis]) / Way[Axis];
				In = FMath::Max(In, FMath::Min(One, Two));
				Out = FMath::Min(Out, FMath::Max(One, Two));
			}
			if (In < Out && In < Soonest)
			{
				Soonest = In;
				First = Each;
			}
		}
		return First;
	};
	// WHERE THE FIGURE STANDS on the new-character screen and on the change-look screen, as `Cataclysm.LookShots` printed it on 2026-12-31.
	for (const float Across : {-0.037f, -0.102f})
	{
		for (const float Height : {static_cast<float>(CataclysmCharacterLook::LeastHeightCmWoman), static_cast<float>(CataclysmCharacterLook::MostHeightCmMan)})
		{
			const FVector Eye = ACataclysmFigureStage::CameraFor(0.0f, Height, Across).GetLocation();
			const double HeadMiddle = Height * ACataclysmFigureStage::FaceMiddleShare;
			TSet<int32> Seen;
			for (int32 Turn = 0; Turn < 24; ++Turn)
			{
				const double Angle = UE_DOUBLE_TWO_PI * Turn / 24.0;
				for (const double Away : {12.0, 16.0, 20.0})
				{
					// A HAIR'S BREADTH OFF THE MIDDLE, so that no sight runs along an axis of a block.
					Seen.Add(Meets(Eye, FVector(0.01, Away * FMath::Cos(Angle) + 0.01, HeadMiddle + Away * FMath::Sin(Angle) + 0.01)));
				}
			}
			AddInfo(FString::Printf(TEXT("STAGE HEAD: %.0f cm at %.3f across: block %s"), Height, Across,
									*FString::JoinBy(Seen, TEXT(", "), [](int32 Each) { return FString::FromInt(Each); })));
			TestEqual(FString::Printf(TEXT("ONE BLOCK behind the head of a figure %.0f cm tall, %.3f across"), Height, Across), Seen.Num(), 1);
			TestFalse(TEXT("and not the open night"), Seen.Contains(INDEX_NONE));
		}
	}
	return true;
}

/**
 * A LOOK IS SHOWN AT ITS SIZE WITH ITS FEET ON THE STONE. The figure is as large as the look is tall, a look outside its limits is
 * shown as the nearest one inside them, and showing again and again (a slider being dragged) adds nothing to the stage. The face's
 * picture follows the height. Prints "STAGE SHOWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageShowsTest,
	"Cataclysm.FigureStage.ALookIsShownAtItsSizeWithItsFeetOnTheStone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageShowsTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	USkeletalMeshComponent* Figure = Stage->GetFigure();
	TestEqual(TEXT("CONTROL: before anything is shown the stage holds the record's own look"), Stage->Shown(),
			  FCataclysmCharacterLook().Allowed());

	FCataclysmCharacterLook Tall = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
	Tall.HeightCm = CataclysmCharacterLook::MostHeightCmMan;
	Stage->Show(Tall);
	const float TallScale = static_cast<float>(Figure->GetComponentScale().Z);
	TestEqual(TEXT("a man of 195 cm is 195 / 180.5 of the figure as it was made"), TallScale, 195.0f / CataclysmCharacterLook::FigureHeightCm,
			  1.0e-4f);
	TestEqual(TEXT("the stage holds what it shows"), Stage->Shown(), Tall);
	TestTrue(TEXT("its feet are still on the stage's middle"),
			 Stage->GetActorTransform().InverseTransformPosition(Figure->GetComponentLocation()).IsNearlyZero(0.01));

	FCataclysmCharacterLook Beyond = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
	Beyond.HeightCm = 250;
	Beyond.Weight = 7.0f;
	Beyond.Hair = TEXT("NoSuchHair");
	Stage->Show(Beyond);
	TestEqual(TEXT("a look outside its limits is shown as the nearest inside them"), Stage->Shown(), Beyond.Allowed());
	TestEqual(TEXT("a woman of 250 cm is shown at 190"), static_cast<float>(Figure->GetComponentScale().Z),
			  190.0f / CataclysmCharacterLook::FigureHeightCm, 1.0e-4f);

	// A SLIDER BEING DRAGGED.
	const int32 PartsBefore = Stage->GetComponents().Num();
	FCataclysmCharacterLook Dragged = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
	for (int32 Step = 0; Step <= 30; ++Step)
	{
		Dragged.HeightCm = CataclysmCharacterLook::LeastHeightCmWoman + Step;
		Dragged.Weight = -1.0f + Step / 15.0f;
		Dragged.Muscle = 1.0f - Step / 15.0f;
		Stage->Show(Dragged);
	}
	AddInfo(FString::Printf(TEXT("STAGE SHOWS: tall %.4f, after 31 moves of a slider %.4f; %d parts before, %d after"), TallScale,
							Figure->GetComponentScale().Z, PartsBefore, Stage->GetComponents().Num()));
	TestEqual(TEXT("31 moves of a slider add nothing to the stage"), Stage->GetComponents().Num(), PartsBefore);
	TestEqual(TEXT("and the figure is as tall as the last"), static_cast<float>(Figure->GetComponentScale().Z),
			  190.0f / CataclysmCharacterLook::FigureHeightCm, 1.0e-4f);
	TestTrue(TEXT("and still stands in its clip"), Figure->IsPlaying());

	// THE FACE'S PICTURE FOLLOWS THE HEIGHT.
	Stage->ShowTheFace();
	Stage->Glide(60.0f);
	const float FaceAt190 = static_cast<float>(Stage->GetCamera()->GetRelativeLocation().Z);
	FCataclysmCharacterLook Short = Dragged;
	Short.HeightCm = CataclysmCharacterLook::LeastHeightCmWoman;
	Stage->Show(Short);
	const float FaceAt160 = static_cast<float>(Stage->GetCamera()->GetRelativeLocation().Z);
	TestEqual(TEXT("near the face the camera is at the face of a woman of 190 cm"), FaceAt190, 190.0f * ACataclysmFigureStage::FaceMiddleShare,
			  0.01f);
	TestEqual(TEXT("and goes down with her to 160 cm without a glide"), FaceAt160, 160.0f * ACataclysmFigureStage::FaceMiddleShare, 0.01f);
	return true;
}

/**
 * A DRAG TURNS THE FIGURE AND NOT THE LIGHT. Dragged to the right the figure's front goes to the picture's right; the lamps and the
 * camera stay where they were; turned on, the turn is kept within one round. The screen turns it by 0.4 degrees for each pixel, and a
 * screen without a stage does nothing. Prints "STAGE TURNS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageTurnsTest,
	"Cataclysm.FigureStage.ADragTurnsTheFigureAndLeavesTheLampsAndTheCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageTurnsTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	USkeletalMeshComponent* Figure = Stage->GetFigure();
	const FTransform OnStage = Stage->GetActorTransform();
	auto Front = [&]()
	{
		return OnStage.InverseTransformVectorNoScale(Figure->GetComponentTransform().TransformVectorNoScale(FVector::YAxisVector));
	};
	const FTransform KeyWas = Stage->GetKeyLight()->GetComponentTransform();
	const FTransform RimWas = Stage->GetRimLight()->GetComponentTransform();
	const FTransform CameraWas = Stage->GetCamera()->GetComponentTransform();
	const FVector FeetWere = Figure->GetComponentLocation();

	TestEqual(TEXT("CONTROL: the figure begins turned to the camera"), Stage->Turned(), 0.0f);
	Stage->TurnBy(90.0f);
	const FVector Quarter = Front();
	// THE CAMERA LOOKS BACK ALONG -X, so the picture's right is -Y.
	TestTrue(TEXT("turned a quarter to the right, its front is to the picture's right"), Quarter.Equals(-FVector::YAxisVector, 0.001));
	TestEqual(TEXT("and the stage says a quarter"), Stage->Turned(), 90.0f, 0.001f);
	TestTrue(TEXT("its feet have not moved"), Figure->GetComponentLocation().Equals(FeetWere, 0.001));
	TestTrue(TEXT("the warm lamp has not moved"), Stage->GetKeyLight()->GetComponentTransform().Equals(KeyWas, 0.0001));
	TestTrue(TEXT("nor the cold one"), Stage->GetRimLight()->GetComponentTransform().Equals(RimWas, 0.0001));
	TestTrue(TEXT("nor the camera"), Stage->GetCamera()->GetComponentTransform().Equals(CameraWas, 0.0001));

	Stage->TurnBy(300.0f);
	TestEqual(TEXT("turned on by 300 it is 30 past the camera, within one round"), Stage->Turned(), 30.0f, 0.001f);
	Stage->TurnBy(-30.0f);
	TestTrue(TEXT("and turned back it faces the camera again"), Front().Equals(FVector::XAxisVector, 0.001));

	// THE SCREEN'S DRAG.
	UCataclysmFigureArea* Screen = NewObject<UCataclysmFigureArea>();
	TestNull(TEXT("CONTROL: a screen nobody gave a stage, with no front end, has none"), Screen->Stage());
	Screen->TurnTheFigureBy(100.0f);
	TestEqual(TEXT("and its drag turns nothing"), Stage->Turned(), 0.0f, 0.001f);
	Screen->UseStage(Stage);
	Screen->TurnTheFigureBy(100.0f);
	AddInfo(FString::Printf(TEXT("STAGE TURNS: a quarter's front %s; a drag of 100 pixels turned it %.1f degrees"), *Quarter.ToCompactString(),
							Stage->Turned()));
	TestEqual(TEXT("a drag of 100 pixels to the right turns the front 40 degrees to the right"), Stage->Turned(),
			  100.0f * UCataclysmFigureArea::DegreesAPixel, 0.001f);
	Screen->TurnTheFigureBy(-250.0f);
	TestEqual(TEXT("and a drag back to the left turns it back, and on"), Stage->Turned(), -60.0f, 0.001f);
	return true;
}

/**
 * THE WHEEL GOES FROM THE WHOLE FIGURE TO THE FACE AND NO FURTHER, four steps of it, and the camera GLIDES there and arrives: at the
 * face it stands exactly where `CameraFor` says. A choice about the face asks for the face and one about the body for the whole
 * figure by the stage's two functions. Prints "STAGE WHEEL".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageWheelTest,
	"Cataclysm.FigureStage.TheWheelGoesFromTheWholeFigureToTheFaceAndNoFurther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageWheelTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmFigureStage* Stage = StandAStage(World);
	if (!TestNotNull(TEXT("set-up: a stage"), Stage))
	{
		return false;
	}
	const float Height = static_cast<float>(Stage->Shown().HeightCm);
	Stage->StandAcross(-0.05f);
	TestEqual(TEXT("CONTROL: the stage begins at the whole figure"), Stage->NearnessNow(), 0.0f);
	TestTrue(TEXT("with the camera where the whole figure is seen"),
			 Stage->GetCamera()->GetRelativeTransform().Equals(ACataclysmFigureStage::CameraFor(0.0f, Height, -0.05f), 0.001));

	Stage->MoveNearerBy(1.0f);
	TestEqual(TEXT("one step of the wheel asks for a quarter of the way"), Stage->NearnessWanted(), ACataclysmFigureStage::WheelStep, 1.0e-5f);
	TestEqual(TEXT("and the camera has not jumped there"), Stage->NearnessNow(), 0.0f);
	Stage->MoveNearerBy(3.0f);
	TestEqual(TEXT("four steps ask for the face"), Stage->NearnessWanted(), 1.0f, 1.0e-5f);
	Stage->MoveNearerBy(5.0f);
	TestEqual(TEXT("and more steps for nothing nearer"), Stage->NearnessWanted(), 1.0f, 1.0e-5f);

	Stage->Glide(0.1f);
	const float AfterATenth = Stage->NearnessNow();
	TestTrue(TEXT("a tenth of a second on, the camera is on its way and not there"), AfterATenth > 0.05f && AfterATenth < 0.95f);
	for (int32 Step = 0; Step < 60; ++Step)
	{
		Stage->Glide(0.05f);
	}
	AddInfo(FString::Printf(TEXT("STAGE WHEEL: after 0.1 s %.3f of the way; after 3.1 s %.3f; the camera %s"), AfterATenth, Stage->NearnessNow(),
							*Stage->GetCamera()->GetRelativeLocation().ToCompactString()));
	TestEqual(TEXT("three seconds on it has arrived"), Stage->NearnessNow(), 1.0f);
	TestTrue(TEXT("exactly where the face is seen"),
			 Stage->GetCamera()->GetRelativeTransform().Equals(ACataclysmFigureStage::CameraFor(1.0f, Height, -0.05f), 0.001));

	Stage->MoveNearerBy(-9.0f);
	TestEqual(TEXT("the wheel back asks for the whole figure and nothing farther"), Stage->NearnessWanted(), 0.0f, 1.0e-5f);
	Stage->ShowTheFace();
	TestEqual(TEXT("a choice about the face asks for the face"), Stage->NearnessWanted(), 1.0f);
	Stage->ShowTheWholeFigure();
	TestEqual(TEXT("and one about the body for the whole figure"), Stage->NearnessWanted(), 0.0f);
	Stage->Glide(60.0f);
	TestEqual(TEXT("where the camera then goes"), Stage->NearnessNow(), 0.0f);

	// THE SCREEN'S WHEEL.
	UCataclysmFigureArea* Screen = NewObject<UCataclysmFigureArea>();
	Screen->MoveTheViewBy(2.0f);
	TestEqual(TEXT("CONTROL: a screen without a stage moves nothing"), Stage->NearnessWanted(), 0.0f);
	Screen->UseStage(Stage);
	Screen->MoveTheViewBy(2.0f);
	TestEqual(TEXT("the screen's wheel, two steps forward, asks for half the way"), Stage->NearnessWanted(), 0.5f, 1.0e-5f);
	Screen->MoveTheViewBy(-1.0f);
	TestEqual(TEXT("and one back for a quarter"), Stage->NearnessWanted(), 0.25f, 1.0e-5f);
	return true;
}

/**
 * THE FRONT END STANDS ONE STAGE AND TAKES IT AWAY AGAIN. Asked twice it stands the same one; it stands where the front end says,
 * far from the level's player start; taken away it is gone and may be asked for anew. The new-character screen asks for it and the
 * list of characters takes it away: a test world cannot make either screen (#1841), so the two functions they call are pressed here.
 * Prints "STAGE FRONT END".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFigureStageFrontEndTest,
	"Cataclysm.FigureStage.TheFrontEndStandsOneStageAndTakesItAwayAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFigureStageFrontEndTest::RunTest(const FString&)
{
	using namespace CataclysmFigureStageTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a test world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	// DEFERRED AND NEVER FINISHED, so its `BeginPlay` does not look for the select screen's asset.
	ACataclysmFrontEndPlayerController* FrontEnd = World->SpawnActorDeferred<ACataclysmFrontEndPlayerController>(
		ACataclysmFrontEndPlayerController::StaticClass(), FTransform::Identity);
	if (!TestNotNull(TEXT("set-up: the front end's controller"), FrontEnd))
	{
		return false;
	}
	auto StagesInTheLevel = [World]()
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmFigureStage> Each(World); Each; ++Each)
		{
			Count += IsValid(*Each) && !Each->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Count;
	};

	TestNull(TEXT("CONTROL: the front end begins without a stage"), FrontEnd->FigureStage());
	TestEqual(TEXT("CONTROL: and the level holds none"), StagesInTheLevel(), 0);
	FrontEnd->HideTheFigureStage();

	ACataclysmFigureStage* First = FrontEnd->ShowTheFigureStage();
	ACataclysmFigureStage* Again = FrontEnd->ShowTheFigureStage();
	AddInfo(FString::Printf(TEXT("STAGE FRONT END: %d stage(s) after two askings, at %s"), StagesInTheLevel(),
							First ? *First->GetActorLocation().ToCompactString() : TEXT("NOWHERE")));
	if (!TestNotNull(TEXT("asked, the front end stands a stage"), First))
	{
		return false;
	}
	TestTrue(TEXT("asked again, the same one"), First == Again && FrontEnd->FigureStage() == First);
	TestEqual(TEXT("so the level holds one"), StagesInTheLevel(), 1);
	TestTrue(TEXT("it stands where the front end says"), First->GetActorLocation().Equals(ACataclysmFrontEndPlayerController::StageStandsAt));
	TestTrue(TEXT("which is far from where the level's player starts"), ACataclysmFrontEndPlayerController::StageStandsAt.Size() > 1000.0);

	// A SCREEN OF THIS FRONT END FINDS IT ONLY THROUGH ITS PLAYER, which a test's screen has none of: the given stage stands in.
	UCataclysmNewCharacterWidget* Screen = NewObject<UCataclysmNewCharacterWidget>();
	Screen->UseStage(First);
	TestTrue(TEXT("a screen given the stage uses it"), Screen->Stage() == First);

	FrontEnd->HideTheFigureStage();
	TestNull(TEXT("taken away, the front end has none"), FrontEnd->FigureStage());
	TestEqual(TEXT("and the level holds none"), StagesInTheLevel(), 0);
	TestNull(TEXT("and the screen that was given it has none either"), Screen->Stage());

	ACataclysmFigureStage* Second = FrontEnd->ShowTheFigureStage();
	TestTrue(TEXT("asked anew, a new one stands"), Second != nullptr && StagesInTheLevel() == 1);
	FrontEnd->HideTheFigureStage();
	FrontEnd->Destroy();
	return true;
}

#endif // WITH_AUTOMATION_TESTS
