// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Components/PointLightComponent.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshResources.h"

/**
 * The pieces of War's battlefield as the game finds them. That the table tells what the pieces are is asked in Python, `tools/tests/test_war_pieces.py`, where
 * they are made; here it is asked that the engine has the same ones, and what the lamps of their fires do.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldPiecesModelsTest, "Cataclysm.FieldPieces.EveryRowHasItsModelInItsOwnLooks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFieldPiecesModelsTest::RunTest(const FString&)
{
	TestTrue(TEXT("there are rows"), CataclysmFieldPieces::All().Num() > 60);
	for (const FCataclysmFieldPieceRow& Row : CataclysmFieldPieces::All())
	{
		TestEqual(FString::Printf(TEXT("%s is found by its name"), Row.Name), CataclysmFieldPieces::Find(Row.Name), &Row);
		UStaticMesh* const Model = CataclysmFieldPieces::ModelOf(Row);
		if (!TestNotNull(FString::Printf(TEXT("**%s has its model**"), Row.Name), Model))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s has a slot"), Row.Name), Model->GetStaticMaterials().Num() > 0);
		for (const FStaticMaterial& Slot : Model->GetStaticMaterials())
		{
			const FString Wears = Slot.MaterialInterface ? Slot.MaterialInterface->GetName() : FString(TEXT("nothing"));
			TestEqual(FString::Printf(TEXT("**%s wears the look of its slot**"), Row.Name), Wears, Slot.MaterialSlotName.ToString().Replace(TEXT("war_"), TEXT("MI_War_")));
			const UMaterial* const Whole = Slot.MaterialInterface ? Slot.MaterialInterface->GetMaterial() : nullptr;
			TestTrue(FString::Printf(TEXT("%s may be worn by instances"), *Wears), Whole && Whole->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
		}
		const bool bFire = Row.Kind == ECataclysmFieldPieceKind::Fire;
		if (Model->GetRenderData() && Model->GetRenderData()->LODResources.Num() > 0)
		{
			const FStaticMeshLODResources& Resources = Model->GetRenderData()->LODResources[0];
			TestTrue(FString::Printf(TEXT("%s has %d triangles and its row says %d"), Row.Name, Resources.GetNumTriangles(), Row.Triangles), FMath::Abs(Resources.GetNumTriangles() - Row.Triangles) <= Row.Triangles / 50);
			if (bFire)
			{
				TestTrue(FString::Printf(TEXT("**%s kept what its cards carry**"), Row.Name), Resources.VertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords() >= 3);
			}
			else
			{
				TestTrue(FString::Printf(TEXT("%s kept its colours"), Row.Name), Resources.bHasColorVertexData != 0);
			}
		}
		// A FIRE'S box is larger than its cards, for the smoke leaves them.
		const FBox Box = Model->GetBoundingBox();
		const double Slack = bFire ? 1400.0 : Row.Kind == ECataclysmFieldPieceKind::FarEnd ? 40.0 : 1.5;
		TestTrue(FString::Printf(TEXT("%s reaches from %s to %s, and its row says %s to %s"), Row.Name, *Box.Min.ToCompactString(), *Box.Max.ToCompactString(), *Row.Low.ToCompactString(), *Row.High.ToCompactString()),
				 Box.Min.Equals(Row.Low, Slack) && Box.Max.Equals(Row.High, Slack));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldPiecesFittingTest, "Cataclysm.FieldPieces.WhoeverSetsOneDownNeedsNoName", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFieldPiecesFittingTest::RunTest(const FString&)
{
	using EKind = ECataclysmFieldPieceKind;
	const struct
	{
		EKind Kind;
		FIntPoint Cells;
		int32 AtLeast;
	} Asked[] = {{EKind::GroupUpright, FIntPoint(1, 1), 10}, {EKind::GroupUpright, FIntPoint(2, 2), 4}, {EKind::Tent, FIntPoint(2, 2), 2}, {EKind::GroupLying, FIntPoint(1, 1), 4}, {EKind::Engine, FIntPoint(3, 3), 4},
				 {EKind::EngineBroken, FIntPoint(3, 3), 4}, {EKind::TrenchSide, FIntPoint(1, 1), 6}, {EKind::GreatSword, FIntPoint(4, 2), 1}};
	for (const auto& One : Asked)
	{
		const TArray<const FCataclysmFieldPieceRow*> Found = CataclysmFieldPieces::Fitting(One.Kind, One.Cells);
		TestTrue(FString::Printf(TEXT("**there are %d of kind %d on %s cells**"), Found.Num(), static_cast<int32>(One.Kind), *One.Cells.ToString()), Found.Num() >= One.AtLeast);
		for (const FCataclysmFieldPieceRow* const Row : Found)
		{
			TestTrue(FString::Printf(TEXT("%s is what was asked for"), Row->Name), Row->Kind == One.Kind && Row->Cells == One.Cells);
		}
	}
	TestEqual(TEXT("nothing is 7 by 7"), CataclysmFieldPieces::Fitting(EKind::GroupUpright, FIntPoint(7, 7)).Num(), 0);
	for (const FCataclysmFieldPieceRow& Row : CataclysmFieldPieces::All())
	{
		for (const FCataclysmFieldPieceFire& Fire : Row.Fires)
		{
			const FCataclysmFieldPieceRow* const Flames = CataclysmFieldPieces::Find(Fire.Flames);
			TestTrue(FString::Printf(TEXT("**the flames %s of %s are a row**"), Fire.Flames, Row.Name), Flames && Flames->Kind == EKind::Fire);
		}
	}
	// TURNED BY A QUARTER to the right, what was ahead is to the right, and the flames themselves are not turned.
	FCataclysmFieldPieceFire Fire;
	Fire.At = FVector(100.0, 0.0, 58.0);
	Fire.Wide = 2.0f;
	Fire.High = 1.5f;
	const FTransform There = Fire.Standing(FTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 2000.0, 10.0)));
	TestTrue(TEXT("**a fire stays in its hearth when the piece is turned**"), There.GetLocation().Equals(FVector(1000.0, 2100.0, 68.0), 0.01));
	TestTrue(TEXT("and keeps the wind's way and its own size"), There.GetRotation().IsIdentity(1.0e-6) && There.GetScale3D().Equals(FVector(2.0, 2.0, 1.5), 1.0e-4));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFieldPiecesLampsTest, "Cataclysm.FieldPieces.FourLampsAreAtTheNearestFiresAndNoneGoesOutAtOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmFieldPiecesLampsTest::RunTest(const FString&)
{
	// SEVEN FIRES in a row, six metres apart, and a player who walks past them.
	TArray<FVector> Places;
	for (int32 Each = 0; Each < 7; ++Each)
	{
		Places.Add(FVector(250.0, 600.0 * Each, 60.0));
	}
	TMap<int32, float> Before;
	float MostAtOnce = 0.0f;
	for (double Y = -3000.0; Y <= 6600.0; Y += 10.0)
	{
		const FVector Player(0.0, Y, 0.0);
		const TArray<FCataclysmFieldFires::FLit, TInlineAllocator<FCataclysmFieldFires::LampCount>> Lit = FCataclysmFieldFires::Lit(Places, Player);
		TMap<int32, float> Now;
		for (const FCataclysmFieldFires::FLit& One : Lit)
		{
			Now.Add(One.Fire, One.Share);
		}
		TestEqual(TEXT("no fire has two lamps"), Now.Num(), Lit.Num());
		for (int32 Fire = 0; Fire < Places.Num(); ++Fire)
		{
			const float Had = Before.Contains(Fire) ? Before[Fire] : 0.0f, Has = Now.Contains(Fire) ? Now[Fire] : 0.0f;
			MostAtOnce = FMath::Max(MostAtOnce, FMath::Abs(Has - Had));
			if (FVector::Dist2D(Places[Fire], Player) < 500.0)
			{
				TestTrue(FString::Printf(TEXT("**a fire five metres away is lit whole** (at %.0f)"), Y), Has > 0.999f);
			}
		}
		Before = MoveTemp(Now);
	}
	TestTrue(FString::Printf(TEXT("**no light changes by more than an eighth within ten centimetres**: %.3f"), MostAtOnce), MostAtOnce < 0.125f);
	TestEqual(TEXT("without fires nothing is lit"), FCataclysmFieldFires::Lit({}, FVector::ZeroVector).Num(), 0);

	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	AActor* const Owner = World->SpawnActor<AActor>();
	USceneComponent* const Root = NewObject<USceneComponent>(Owner);
	Owner->SetRootComponent(Root);
	Root->RegisterComponent();
	// THE LAMPS STAND AT THE FIRES' OWN PLACES IN THE WORLD, wherever their owner is.
	Owner->SetActorLocation(FVector(5000.0, 0.0, 0.0));
	FCataclysmFieldFires Fires;
	Fires.Begin(*Owner, Places);
	Fires.Begin(*Owner, Places);
	TestEqual(TEXT("**four lamps and no more**, though it was begun twice"), Fires.GetLamps().Num(), FCataclysmFieldFires::LampCount);
	Fires.Follow(FVector(0.0, 600.0, 0.0), 12.5);
	int32 Lit = 0;
	for (const TWeakObjectPtr<UPointLightComponent>& Lamp : Fires.GetLamps())
	{
		if (!TestTrue(TEXT("a lamp is there"), Lamp.IsValid()))
		{
			continue;
		}
		TestFalse(TEXT("**no lamp casts a shadow**"), Lamp->CastShadows != 0);
		TestEqual(TEXT("each reaches three and a half metres"), Lamp->AttenuationRadius, FCataclysmFieldFires::ReachCm);
		Lit += Lamp->IsVisible() && Lamp->Intensity > 0.0f ? 1 : 0;
	}
	TestTrue(TEXT("three are near enough to burn"), Lit >= 3);
	if (Fires.GetLamps().Num() > 0 && Fires.GetLamps()[0].IsValid())
	{
		TestTrue(TEXT("**the first is at the nearest fire**"), Fires.GetLamps()[0]->GetComponentLocation().Equals(Places[1] + FVector(0.0, 0.0, FCataclysmFieldFires::HangsCm), 0.01));
	}
	// A QUIET FLICKER: never more than fifteen of a hundred between its weakest and its strongest, and never still.
	float Weakest = 1.0e9f, Strongest = 0.0f;
	for (int32 Frame = 0; Frame < 1800; ++Frame)
	{
		Fires.Follow(FVector(0.0, 600.0, 0.0), Frame / 60.0);
		const UPointLightComponent* const First = Fires.GetLamps().Num() > 0 ? Fires.GetLamps()[0].Get() : nullptr;
		Weakest = FMath::Min(Weakest, First ? First->Intensity : 0.0f);
		Strongest = FMath::Max(Strongest, First ? First->Intensity : 0.0f);
	}
	TestTrue(FString::Printf(TEXT("**the flicker is quiet**: from %.3f to %.3f"), Weakest, Strongest), Strongest - Weakest <= 0.1501f * FCataclysmFieldFires::Strength && Strongest > 1.02f * Weakest);
	Fires.Follow(FVector(0.0, 90000.0, 0.0), 13.0);
	for (const TWeakObjectPtr<UPointLightComponent>& Lamp : Fires.GetLamps())
	{
		TestFalse(TEXT("far from every fire none burns"), Lamp.IsValid() && Lamp->IsVisible());
	}
	World->DestroyWorld(/*bInformEngineOfWorld=*/false);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
