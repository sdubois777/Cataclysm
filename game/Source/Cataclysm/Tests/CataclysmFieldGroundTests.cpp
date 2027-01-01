// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFieldGround.h"
#include "Dungeon/CataclysmFieldSown.h"
#include "Dungeon/CataclysmFieldTraces.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "MeshDescription.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshAttributes.h"
#include "Tests/CataclysmOpenGroundFixture.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldSownLowTest, "Cataclysm.FieldFloor.NothingThatIsSownIsHigherThanAStep",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Every corner of every shape where it lies on walked ground, over three fields. Prints "FIELD HIGH". */
bool FCataclysmFieldSownLowTest::RunTest(const FString& Parameters)
{
	TArray<FVector> Corners[FCataclysmFieldSown::Kinds][FCataclysmFieldSown::Forms];
	for (int32 Kind = 0; Kind < FCataclysmFieldSown::Kinds; ++Kind)
	{
		for (int32 Form = 0; Form < FCataclysmFieldSown::Forms; ++Form)
		{
			FMeshDescription Shape;
			FCataclysmFieldSown::Shape(static_cast<ECataclysmFieldSown>(Kind), Form, Shape);
			FStaticMeshConstAttributes Attributes(Shape);
			for (const FVertexID Vertex : Shape.Vertices().GetElementIDs())
			{
				Corners[Kind][Form].Add(FVector(Attributes.GetVertexPositions()[Vertex]));
			}
			TestTrue(TEXT("every form has a shape"), Corners[Kind][Form].Num() > 3 && Shape.Triangles().Num() > 1);
		}
	}
	double Highest = 0.0;
	int32 TooHigh = 0, Looked = 0;
	for (int32 Seed = 1; Seed <= 3; ++Seed)
	{
		const FCataclysmFloorPlan Plan = CataclysmOpenGroundFixture::Made(ECataclysmFloorLayout::WarField, Seed);
		const FCataclysmFieldStanding Standing = *FCataclysmFieldStanding::For(Plan);
		const FCataclysmFieldMarks Marks = FCataclysmFieldTraces::Of(Plan, Standing);
		const FCataclysmFieldSoil Soil = FCataclysmFieldSoil::Of(Marks);
		const FCataclysmFieldSown Sown = FCataclysmFieldSown::Of(Soil, Marks, Plan, Standing);
		for (int32 Kind = 0; Kind < FCataclysmFieldSown::Kinds; ++Kind)
		{
			for (int32 Form = 0; Form < Sown.Places[Kind].Num(); ++Form)
			{
				for (const FTransform& One : Sown.Places[Kind][Form])
				{
					const FVector At = One.GetLocation();
					if (!Plan.IsFloor(FIntPoint(FMath::FloorToInt32((At.X - FCataclysmFieldTraces::BeyondCm) / FCataclysmFloorGenerator::CellSizeCm), FMath::FloorToInt32((At.Y - FCataclysmFieldTraces::BeyondCm) / FCataclysmFloorGenerator::CellSizeCm))))
					{
						continue;
					}
					double Top = -1000.0;
					for (const FVector& Corner : Corners[Kind][Form])
					{
						Top = FMath::Max(Top, One.TransformPosition(Corner).Z);
					}
					++Looked;
					Highest = FMath::Max(Highest, Top);
					TooHigh += Top > FCataclysmFieldSown::HighestCm + 0.01 ? 1 : 0;
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("FIELD HIGH: %d things on walked ground, the highest %.1f cm"), Looked, Highest));
	TestTrue(TEXT("set-up: things lie on walked ground"), Looked > 5000);
	TestEqual(TEXT("**things higher than 22 cm where one walks**"), TooHigh, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldGroundStandsTest, "Cataclysm.FieldFloor.ItsGroundAndItsLightStandAndGoWithIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
/** Two fields after another and then halls: one ground at a time, which stops nobody, the field's light while it stands and the level's own after it. */
bool FCataclysmFieldGroundStandsTest::RunTest(const FString& Parameters)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ADirectionalLight* const Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-40.0, 15.0, 0.0));
	ACataclysmDungeonFloor* const Floor = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a sun"), Sun) || !TestNotNull(TEXT("a floor"), Floor))
	{
		return false;
	}
	Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sun->GetLightComponent()->SetIntensity(3.5f);
	const FRotator Turn = Sun->GetActorRotation();
	for (const int32 Seed : {1, 2})
	{
		Floor->Build(CataclysmOpenGroundFixture::Made(ECataclysmFloorLayout::WarField, Seed));
		const ACataclysmFieldGround* const Field = Cast<ACataclysmFieldGround>(Floor->OpenGround());
		if (!TestNotNull(TEXT("a field"), Field))
		{
			return false;
		}
		const FCataclysmFieldLight Light;
		TestEqual(TEXT("**its sun**"), Sun->GetLightComponent()->Intensity, Light.Sun);
		TestTrue(TEXT("**which shines as the mud's pictures were shaded**"), Sun->GetActorRotation().Equals(Light.SunGoes.Rotation(), 0.01));
		TestNotNull(TEXT("**the ground has its material**"), Field->GroundLook());
		TInlineComponentArray<UStaticMeshComponent*> Parts(Field);
		int32 Made = 0, Stops = 0;
		for (const UStaticMeshComponent* const Part : Parts)
		{
			if (!Part->IsA<UInstancedStaticMeshComponent>() && Part->GetStaticMesh() && Part->GetStaticMesh()->GetOuter() == Field)
			{
				++Made;
				Stops += Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->CanEverAffectNavigation() ? 1 : 0;
			}
		}
		const TArray<UInstancedStaticMeshComponent*> Clods = Field->SownPartsOf(/*bClods=*/true), Rest = Field->SownPartsOf(/*bClods=*/false);
		for (const TArray<UInstancedStaticMeshComponent*>* const Sown : {&Clods, &Rest})
		{
			for (const UInstancedStaticMeshComponent* const Part : *Sown)
			{
				Stops += Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->CanEverAffectNavigation() ? 1 : 0;
			}
		}
		TestTrue(TEXT("there is ground"), Made > 0);
		TestEqual(TEXT("**and none but this floor's**"), Made, Field->GroundParts().Num());
		TestTrue(TEXT("clods and other things are sown, and none of an earlier floor is left"), !Clods.IsEmpty() && !Rest.IsEmpty() && Clods.Num() + Rest.Num() <= FCataclysmFieldSown::Kinds * FCataclysmFieldSown::Forms);
		TestEqual(TEXT("**none of it stops anybody**"), Stops, 0);
		if (Field->PieceCount(ECataclysmFieldPieceKind::FarEnd) == 1)
		{
			// THE CITY'S FIRES burn with it, and only the camp's have lamps.
			TestTrue(TEXT("**fires burn**"), Field->PieceCount(ECataclysmFieldPieceKind::Fire) > 5);
			TArray<UPointLightComponent*> Lamps;
			Field->GetComponents(Lamps);
			TestTrue(TEXT("**at most four lamps, which cast no shadow**"), Lamps.Num() >= 1 && Lamps.Num() <= FCataclysmFieldFires::LampCount && !Lamps[0]->CastShadows);
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the pieces' models are not here: tools/generate_war_pieces.py makes them"));
		}
		AddInfo(FString::Printf(TEXT("FIELD GROUND: seed %d raised in %.0f ms"), Seed, Field->RaisedInMs()));
		// THE LIMIT IS 450 on a machine that does nothing else; the first field also reads its files.
		TestTrue(TEXT("**the second field is raised within 900 ms**"), Seed == 1 || Field->RaisedInMs() < 900.0f);
	}
	Floor->Build(CataclysmOpenGroundFixture::Made(ECataclysmFloorLayout::Halls, 3));
	TestEqual(TEXT("**the level's own sun is back**"), Sun->GetLightComponent()->Intensity, 3.5f);
	TestTrue(TEXT("**and it shines the way it did**"), Sun->GetActorRotation().Equals(Turn, 0.01));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
