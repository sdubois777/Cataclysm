// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmIslandAir.h"

#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "Cataclysm.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmIslandGround.h"
#include "Dungeon/CataclysmIslandTerrain.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace CataclysmIslandAir
{
	void ShowEverywhere(IConsoleVariable*)
	{
		for (const FWorldContext& Context : GEngine ? GEngine->GetWorldContexts() : TIndirectArray<FWorldContext>())
		{
			for (TActorIterator<ACataclysmIslandGround> Ground(Context.World()); Context.World() && Ground; ++Ground)
			{
				Ground->ShowAir(FCataclysmIslandAir::IsShown());
			}
		}
	}

	TAutoConsoleVariable<int32> Shown(TEXT("Cataclysm.Air"), 1, TEXT("Whether ash falls and smoke, sparks and haze are seen on the lava islands: 1 or 0."),
									  FConsoleVariableDelegate::CreateStatic(&ShowEverywhere));

	/** One square: where it belongs, and four numbers of luck by which its material tells it from the others. */
	struct FSquare
	{
		FVector3f At;
		FVector4f Luck;
	};

	/** Half of a square's side as it is built. The materials take it off again, and give every square its real size. NOT NOTHING: a square without a size is dropped. */
	constexpr float BuiltHalfCm = 1.0f;

	/** As far as a square gets from where it was built. */
	constexpr double MovesAsideCm = 700.0;
	constexpr double MovesUpCm = 350.0;

	UStaticMeshComponent* Add(AActor& Owner, const TCHAR* Name, UMaterialInterface* Look, const TArray<FSquare>& Squares)
	{
		if (!Look || Squares.IsEmpty())
		{
			return nullptr;
		}
		FMeshDescription Shape;
		FStaticMeshAttributes Attributes(Shape);
		Attributes.Register();
		const FPolygonGroupID Group = Shape.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ACataclysmOpenGround::MaterialSlot;
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
		UVs.SetNumChannels(3);
		for (const FSquare& Square : Squares)
		{
			FVertexInstanceID Corners[4];
			for (int32 Each = 0; Each < 4; ++Each)
			{
				const FVector2f Corner(Each == 1 || Each == 2 ? 1.0f : 0.0f, Each >= 2 ? 1.0f : 0.0f);
				const FVertexID Vertex = Shape.CreateVertex();
				Positions[Vertex] = Square.At + FVector3f((Corner - FVector2f(0.5f, 0.5f)) * 2.0f * BuiltHalfCm, 0.0f);
				Corners[Each] = Shape.CreateVertexInstance(Vertex);
				Normals[Corners[Each]] = FVector3f::UpVector;
				Tangents[Corners[Each]] = FVector3f::ForwardVector;
				Signs[Corners[Each]] = 1.0f;
				UVs.Set(Corners[Each], 0, Corner);
				UVs.Set(Corners[Each], 1, FVector2f(Square.Luck.X, Square.Luck.Y));
				UVs.Set(Corners[Each], 2, FVector2f(Square.Luck.Z, Square.Luck.W));
			}
			Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Corners[0], Corners[2], Corners[1]}));
			Shape.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({Corners[0], Corners[3], Corners[2]}));
		}
		UStaticMesh* const Model = ACataclysmOpenGround::BuildModel(&Owner, Shape, Look, nullptr);
		if (!Model)
		{
			return nullptr;
		}
		// WHAT THE MATERIAL MOVES leaves the model's flat box. Without this the engine drops all of it at once when the lava under it is out of sight.
		Model->SetNegativeBoundsExtension(FVector(MovesAsideCm, MovesAsideCm, 0.0));
		Model->SetPositiveBoundsExtension(FVector(MovesAsideCm, MovesAsideCm, MovesUpCm));
		Model->CalculateExtendedBounds();
		UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(&Owner, MakeUniqueObjectName(&Owner, UStaticMeshComponent::StaticClass(), Name));
		Made->SetMobility(ACataclysmOpenGround::PiecesMobility);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(false);
		// THE RED WARNINGS ON THE GROUND are drawn over the smoke, and so are all effects: burning ground at one lower than a burnt ring, which is one lower than the others. Flakes and sparks, a few points wide, are drawn last of all.
		Made->SetTranslucentSortPriority(FCataclysmEnemyVisuals::DrawnBeforeWarnings - 3);
		Made->SetStaticMesh(Model);
		Made->SetupAttachment(Owner.GetRootComponent());
		Owner.AddInstanceComponent(Made);
		Made->RegisterComponent();
		return Made;
	}
}

bool FCataclysmIslandAir::IsShown()
{
	return CataclysmIslandAir::Shown.GetValueOnGameThread() != 0;
}

TArray<UStaticMeshComponent*> FCataclysmIslandAir::Raise(AActor& Owner, const FCataclysmIslandTerrain& Land, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Looks) const
{
	using namespace CataclysmIslandAir;
	const auto Look = [&](const TCHAR* Name, std::initializer_list<TPair<const TCHAR*, float>> Numbers)
	{
		UMaterialInterface* const Found = LoadObject<UMaterialInterface>(nullptr, *ACataclysmIslandGround::AssetPath(Name));
		// THE ONE OF THE FLOOR BEFORE, if there was one.
		const TObjectPtr<UMaterialInstanceDynamic>* const Last = Looks.FindByPredicate([Found](const UMaterialInstanceDynamic* Each) { return Found && Each && Each->Parent == Found; });
		if (Last)
		{
			return Last->Get();
		}
		UMaterialInstanceDynamic* const Own = Found ? UMaterialInstanceDynamic::Create(Found, &Owner) : nullptr;
		if (Own)
		{
			Own->SetScalarParameterValue(TEXT("Wind"), WindCmPerSecond);
			for (const TPair<const TCHAR*, float>& Number : Numbers)
			{
				Own->SetScalarParameterValue(Number.Key, Number.Value);
			}
			Looks.Add(Own);
		}
		return Own;
	};
	// ITS OWN LUCK, so that nothing else of a floor changes with the air.
	FRandomStream Stream(Land.Wide * 7919 + Land.Deep);
	const auto Luck = [&Stream] { return FVector4f(Stream.FRand(), Stream.FRand(), Stream.FRand(), Stream.FRand()); };
	const FVector2D Size = FVector2D(Land.Wide, Land.Deep) * FCataclysmIslandTerrain::StepCm;

	// THEIR PLACES ARE SPREAD OVER THE WHOLE LAND, so the engine never takes the model for out of sight; the material folds them into the box.
	TArray<FSquare> Flakes;
	for (int32 Each = 0; Each < FlakesInTheBox; ++Each)
	{
		const FVector2D At = Land.Corner + Size * FVector2D(Stream.FRand(), Stream.FRand());
		Flakes.Add({FVector3f(FVector2f(At), Stream.FRand() * FlakeBoxCm.Z), Luck()});
	}

	const auto IsOpen = [&Land](int32 X, int32 Y) { return X >= 0 && Y >= 0 && X < Land.Wide && Y < Land.Deep && Land.IsLava(Land.IndexOf(X, Y)) && Land.Stream[Land.IndexOf(X, Y)] > 0.55f; };
	/** Which way the dark lies from a place of open lava. Nothing in the middle of a river, where there is none near. */
	const auto Outward = [&IsOpen](const FIntPoint& At)
	{
		FVector2D Way = FVector2D::ZeroVector;
		for (int32 Y = -2; Y <= 2; ++Y)
		{
			for (int32 X = -2; X <= 2; ++X)
			{
				Way += IsOpen(At.X + X, At.Y + Y) ? FVector2D::ZeroVector : FVector2D(X, Y);
			}
		}
		return Way;
	};
	const auto IsEdge = [&](const FIntPoint& At) { return IsOpen(At.X, At.Y) && !Outward(At).IsNearlyZero(); };
	const auto IsCrust = [&](const FIntPoint& At) { return Land.IsLava(Land.IndexOf(At.X, At.Y)) && Land.Stream[Land.IndexOf(At.X, At.Y)] <= 0.0f; };
	/** In every square of so many centimetres one place where the land is as asked, if one of so many tries finds it. */
	const auto Over = [&](float ApartCm, int32 Tries, TFunctionRef<bool(const FIntPoint&)> IsThere, TFunctionRef<void(const FVector3f&, const FIntPoint&)> Put)
	{
		for (double Y = 0.0; Y < Size.Y; Y += ApartCm)
		{
			for (double X = 0.0; X < Size.X; X += ApartCm)
			{
				for (int32 Try = 0; Try < Tries; ++Try)
				{
					const FVector2D At = Land.Corner + FVector2D(X, Y) + FVector2D(Stream.FRand(), Stream.FRand()) * ApartCm;
					const FIntPoint Near = Land.NearestTo(At);
					if (IsThere(Near))
					{
						Put(FVector3f(FVector2f(At), -Land.BelowCm), Near);
						break;
					}
				}
			}
		}
	};
	TArray<FSquare> Smoke;
	TArray<FSquare> Sparks;
	// THE SHEETS OF ONE PLACE share how long they live, and begin one after the other. The third number is how thick they are.
	const auto Give = [&](const FVector3f& At, float Thick)
	{
		const FVector4f Of = Luck();
		for (int32 Sheet = 0; Sheet < SheetsEach; ++Sheet)
		{
			Smoke.Add({At, FVector4f((Of.X + Sheet) / SheetsEach, Of.Y, Thick, Stream.FRand())});
		}
	};
	// IN AN ORDER BY CHANCE each such place takes its room, so that no stretch of a river is left without.
	TArray<FVector2D> Taken;
	const auto Smokes = [&](float ApartCm, TFunctionRef<bool(const FIntPoint&)> IsThere, float Thin, float Thick)
	{
		TArray<FIntPoint> Free;
		for (int32 Index = 0; Index < Land.Height.Num(); ++Index)
		{
			const FIntPoint At(Index % Land.Wide, Index / Land.Wide);
			if (IsThere(At))
			{
				Free.Add(At);
			}
		}
		for (int32 Left = Free.Num(); Left > 0; --Left)
		{
			Free.Swap(Stream.RandHelper(Left), Left - 1);
			const FVector2D At = Land.PlaceOf(Free[Left - 1].X, Free[Left - 1].Y);
			if (!Taken.ContainsByPredicate([&](const FVector2D& Each) { return FVector2D::DistSquared(Each, At) < ApartCm * ApartCm; }))
			{
				Taken.Add(At);
				Give(FVector3f(FVector2f(At), -Land.BelowCm), Stream.FRandRange(Thin, Thick));
			}
		}
	};
	Smokes(SmokeApartCm, IsEdge, 0.8f, 1.0f);
	// Every eighth place of the crust is enough to choose from.
	Smokes(SmokeApartOverCrustCm, [&](const FIntPoint& At) { return At.X % 4 == 0 && At.Y % 2 == 0 && IsCrust(At); }, 0.55f, 0.75f);
	// THE FOURTH OF A SPARK'S NUMBERS is the way it flies: outward, half a right angle to each side at most.
	Over(SparksApartCm, 2, IsEdge, [&](const FVector3f& At, const FIntPoint& Near)
	{
		const FVector2D Way = Outward(Near);
		FVector4f Of = Luck();
		Of.W = FMath::Frac(static_cast<float>(FMath::Atan2(Way.Y, Way.X)) / UE_TWO_PI + Stream.FRandRange(-0.125f, 0.125f) + 1.0f);
		Sparks.Add({At, Of});
	});

	TArray<UStaticMeshComponent*> Made = {
		Add(Owner, TEXT("AirFlakes"), Look(TEXT("M_Lava_AirFlakes"), {{TEXT("BoxX"), static_cast<float>(FlakeBoxCm.X)}, {TEXT("BoxY"), static_cast<float>(FlakeBoxCm.Y)},
			{TEXT("BoxZ"), static_cast<float>(FlakeBoxCm.Z)}, {TEXT("Small"), FlakeSmallCm}, {TEXT("Large"), FlakeLargeCm}, {TEXT("Falls"), FlakeFallsCmPerSecond}, {TEXT("Bright"), FlakeBright}}), Flakes),
		Add(Owner, TEXT("AirSmoke"), Look(TEXT("M_Lava_AirSmoke"), {{TEXT("Long"), SmokeLongCm}, {TEXT("Rises"), SmokeRisesCm}, {TEXT("Most"), SmokeMost}, {TEXT("Bright"), SmokeBright}}), Smoke),
		Add(Owner, TEXT("AirSparks"), Look(TEXT("M_Lava_AirSparks"), {{TEXT("Size"), SparkCm}, {TEXT("Rises"), SparkRisesCm}, {TEXT("Flies"), SparkFliesCm}, {TEXT("Bright"), SparkBright}}), Sparks)};
	Made.RemoveAll([](const UStaticMeshComponent* Each) { return Each == nullptr; });
	UE_LOG(LogCataclysm, Log, TEXT("Lava islands: the air has %d flakes, %d sheets of smoke and %d sparks in %d models"), Flakes.Num(), Smoke.Num(), Sparks.Num(), Made.Num());
	return Made;
}
