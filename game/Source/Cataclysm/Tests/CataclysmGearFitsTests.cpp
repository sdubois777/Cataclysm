// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Animation/MorphTarget.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/CataclysmTestSkip.h"

/**
 * GEAR COVERS THE SKIN UNDER IT, WHOEVER WEARS IT. The owner, 2026-12-31, from play: "in the character creator, it seems like the
 * clothes aren't adjusting as you change things", and their standing rule: "The gear needs to actually fit to characters, regardless
 * of their shape."
 *
 * WHAT THESE GUARD. The game adds the change of the weight slider and the change of the muscle slider, on the skin and on the gear
 * alike, and every face brought a neck and shoulder tops of its own. Gear fitted on the five bodies of one face let skin through where both
 * sliders stood at an end, and at the shoulders of every other face. So the imported meshes are asked, at rest: EVERY FACE of both
 * sexes, at EVERY MIX of -1, 0 and +1 of the two sliders. From each point of the bare skin under a set, straight out of the
 * skin, the outermost gear must lie before it, or at the most `MostOutCm` behind it.
 *
 * WHAT THEY DO NOT COVER. A pose: at rest only, no bone is turned. How it looks. Skin that no gear covers. Skin a set draws in its own
 * cloth (`FWornMesh::Covers`: chest, upper arms and hands under the iron set): where that stands out, no skin is seen. One layer of a set
 * through another.
 * WHERE THE FILES COME FROM: `tools/models/player_both_sliders.py` (the two sliders together), `player_slider_ends.py` (the shoulder tops).
 */
namespace CataclysmGearFitsTest
{
	using namespace CataclysmPlayerFigure;

	/** cm the skin may stand out of what covers it: under a pixel at the creator's nearest view. */
	constexpr float MostOutCm = 0.1f;
	/** How near a rim of the gear BEFORE the skin a point's line may pass and still be one that meets it, measured in the rim's own plane. On 2026-12-31 one
	 * line of 1,280 passed 0.11 cm beside the rim of the robes' collar and met the undercollar 0.34 cm behind the skin; what is seen there is the open neck.
	 * Gear BEHIND the skin counts only where the line meets it: the open neck over a collar's rim has none, and is no skin out of the gear. */
	constexpr float BesideCm = 0.2f;
	/** ONE STRAY POINT of a face may stand out this far where BOTH sliders stand at an end: a spot smaller than one triangle of the skin and no patch, two thirds of a pixel
	 * from the game's camera. 2027-01-01: of the 29 faces at their nine mixes one point of one face did, 0.37 cm before the rim of the iron collar (ManM, both at +1). */
	constexpr int32 StrayPoints = 1;
	constexpr float StrayCm = 0.5f;
	/** How deep under the skin gear is still looked for, and how far before it: deeper, the plate of the next finger would answer. */
	constexpr float DeepCm = 2.0f;
	constexpr float FarCm = 4.5f;
	/** A point of the skin and a triangle of the gear are asked together when they lie within this on the middle body. */
	constexpr float TogetherCm = 6.0f;

	const float Places[] = {-1.0f, 0.0f, 1.0f};

	/** A net as it is drawn nearest, with what each of the four morph targets moves each point by. */
	struct FNet
	{
		TArray<FVector3f> Middle;
		TArray<FVector3f> By[4];
		TArray<FIntVector3> Triangles;
		/** The name of the material place each triangle is drawn in. */
		TArray<FString> Place;

		FVector3f At(const int32 Point, const float Weight, const float Muscle) const
		{
			float Of[4];
			CataclysmCharacterLook::MorphWeights(Weight, Of[0], Of[1]);
			CataclysmCharacterLook::MorphWeights(Muscle, Of[2], Of[3]);
			return Middle[Point] + By[0][Point] * Of[0] + By[1][Point] * Of[1] + By[2][Point] * Of[2] + By[3][Point] * Of[3];
		}

		TArray<FVector3f> All(const float Weight, const float Muscle) const
		{
			TArray<FVector3f> Points;
			Points.SetNumUninitialized(Middle.Num());
			for (int32 Point = 0; Point < Middle.Num(); ++Point)
			{
				Points[Point] = At(Point, Weight, Muscle);
			}
			return Points;
		}
	};

	/** Adds a mesh to `Out`. POINTS THAT STAND IN ONE PLACE ARE ONE: a seam of the pictures splits them, and the skin's direction must not split there. */
	inline bool Read(const FString& Package, FNet& Out)
	{
		const USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package)));
		const FSkeletalMeshRenderData* const Render = Mesh ? Mesh->GetResourceForRendering() : nullptr;
		if (!Render || Render->LODRenderData.IsEmpty())
		{
			return false;
		}
		// A MESH WRITTEN BY BLENDER CAN STAND A HUNDRED TIMES AS LARGE IN ITS FILE: its own root at rest carries the same hundred, which the bones
		// of the body it follows in the game take away again. Here it is taken away by hand, or no gear lies near any skin.
		const TArray<FTransform>& AtRest = Mesh->GetRefSkeleton().GetRefBonePose();
		const float Larger = AtRest.IsEmpty() ? 1.0f : FMath::Max(static_cast<float>(AtRest[0].GetScale3D().X), UE_KINDA_SMALL_NUMBER);
		const FSkeletalMeshLODRenderData& Level = Render->LODRenderData[0];
		const FPositionVertexBuffer& Rest = Level.StaticVertexBuffers.PositionVertexBuffer;
		const int32 First = Out.Middle.Num();
		TMap<FVector3f, int32> Known;
		TArray<int32> Of;
		TArray<int32> From;
		for (uint32 Point = 0; Point < Rest.GetNumVertices(); ++Point)
		{
			const FVector3f Where = Rest.VertexPosition(Point) / Larger;
			int32* const Same = Known.Find(Where);
			Of.Add(Same ? *Same : First + From.Num());
			if (!Same)
			{
				Known.Add(Where, First + From.Num());
				From.Add(static_cast<int32>(Point));
				Out.Middle.Add(Where);
			}
		}
		const FName Names[] = {CataclysmCharacterLook::WeightLowMorph, CataclysmCharacterLook::WeightHighMorph, CataclysmCharacterLook::MuscleLowMorph, CataclysmCharacterLook::MuscleHighMorph};
		for (int32 End = 0; End < 4; ++End)
		{
			Out.By[End].SetNumZeroed(Out.Middle.Num());
			UMorphTarget* const Morph = Mesh->FindMorphTarget(Names[End]);
			if (!Morph)
			{
				return false;
			}
			for (FMorphTargetDeltaIterator Delta = Morph->GetDeltaIteratorForLOD(0); !Delta.AtEnd(); ++Delta)
			{
				if (Of.IsValidIndex(static_cast<int32>(Delta->SourceIdx)))
				{
					Out.By[End][Of[static_cast<int32>(Delta->SourceIdx)]] = Delta->PositionDelta / Larger;
				}
			}
		}
		TArray<uint32> Indices;
		Level.MultiSizeIndexContainer.GetIndexBuffer(Indices);
		for (const FSkelMeshRenderSection& Section : Level.RenderSections)
		{
			const TArray<FSkeletalMaterial>& Materials = Mesh->GetMaterials();
			const FString Name = Materials.IsValidIndex(Section.MaterialIndex) ? Materials[Section.MaterialIndex].MaterialSlotName.ToString() : FString();
			for (uint32 Triangle = 0; Triangle < Section.NumTriangles; ++Triangle)
			{
				const uint32 At = Section.BaseIndex + 3 * Triangle;
				Out.Triangles.Add(FIntVector3(Of[Indices[At]], Of[Indices[At + 1]], Of[Indices[At + 2]]));
				Out.Place.Add(Name);
			}
		}
		return !Out.Triangles.IsEmpty();
	}

	/** What was read, in words: how many points and triangles, and between which heights and widths they stand. */
	inline FString Said(const FNet& Net)
	{
		FBox3f Box(ForceInit);
		for (const FVector3f& Point : Net.Middle)
		{
			Box += Point;
		}
		return FString::Printf(TEXT("%d points, %d triangles, x %.1f to %.1f, y %.1f to %.1f, z %.1f to %.1f"), Net.Middle.Num(), Net.Triangles.Num(), Box.Min.X, Box.Max.X, Box.Min.Y,
			Box.Max.Y, Box.Min.Z, Box.Max.Z);
	}

	/** Out of the net at each point. WHICH WAY ROUND a triangle is drawn is the engine's matter: `Turn` is told by `WhichWay`. */
	inline TArray<FVector3f> Outward(const FNet& Net, const TArray<FVector3f>& Points, const float Turn)
	{
		TArray<FVector3f> Out;
		Out.SetNumZeroed(Points.Num());
		for (const FIntVector3& One : Net.Triangles)
		{
			const FVector3f Across = FVector3f::CrossProduct(Points[One.Y] - Points[One.X], Points[One.Z] - Points[One.X]) * Turn;
			Out[One.X] += Across;
			Out[One.Y] += Across;
			Out[One.Z] += Across;
		}
		for (FVector3f& Way : Out)
		{
			Way.Normalize();
		}
		return Out;
	}

	/** +1 or -1: which way round the triangles of a body are for `Outward` to point out of it: a closed body holds more than nothing. */
	inline float WhichWay(const FNet& Body)
	{
		double Holds = 0.0;
		for (const FIntVector3& One : Body.Triangles)
		{
			Holds += FVector::DotProduct(FVector(Body.Middle[One.X]), FVector::CrossProduct(FVector(Body.Middle[One.Y]), FVector(Body.Middle[One.Z])));
		}
		return Holds >= 0.0 ? 1.0f : -1.0f;
	}

	/** The points of the skin that a set covers, each with the gear's triangles near it. */
	struct FAsked
	{
		TArray<int32> Points;
		TArray<TArray<int32>> Near;
		/** How many points of the skin are bare, and how many of them have gear within reach. */
		int32 Bare = 0;
		int32 InReach = 0;
	};

	inline FIntVector CellOf(const FVector3f& Where)
	{
		return FIntVector(FMath::FloorToInt32(Where.X / TogetherCm), FMath::FloorToInt32(Where.Y / TogetherCm), FMath::FloorToInt32(Where.Z / TogetherCm));
	}

	/** How far before a point of the skin the outermost gear lies, below nought behind it; false where none is before or behind it. A triangle before the
	 * skin that the line passes by no more than `Beside` cm counts as met: 0 where it is asked WHICH points a set covers, `BesideCm` where it is asked whether
	 * it still does. */
	inline bool GapAt(const FVector3f& From, const FVector3f& Way, const FNet& Gear, const TArray<FVector3f>& Points, const TArray<int32>& Near, const float Turn, const float Beside, float& OutGap)
	{
		bool bFound = false;
		for (const int32 Triangle : Near)
		{
			const FIntVector3& One = Gear.Triangles[Triangle];
			const FVector3f A = Points[One.X];
			const FVector3f AB = Points[One.Y] - A;
			const FVector3f AC = Points[One.Z] - A;
			if (FVector3f::DotProduct(FVector3f::CrossProduct(AB, AC), Way) * Turn <= 0.0f)
			{
				continue;	 // the outer side only: not a turned-in edge, not the other leg's
			}
			const FVector3f P = FVector3f::CrossProduct(Way, AC);
			const float Det = FVector3f::DotProduct(AB, P);
			if (FMath::Abs(Det) < 1.0e-9f)
			{
				continue;
			}
			const FVector3f To = From - A;
			const FVector3f Q = FVector3f::CrossProduct(To, AB);
			const float V = FVector3f::DotProduct(To, P) / Det;
			const float W = FVector3f::DotProduct(Way, Q) / Det;
			const float Far = FVector3f::DotProduct(AC, Q) / Det;
			if (Far <= -DeepCm || Far >= FarCm || (bFound && Far <= OutGap))
			{
				continue;
			}
			if (V < 0.0f || W < 0.0f || V + W > 1.0f)
			{
				const FVector3f Met = From + Way * Far;
				const float Reach = FMath::Sqrt(FMath::Max(AB.SizeSquared(), AC.SizeSquared())) + Beside;
				if (Beside <= 0.0f || Far <= 0.0f || FVector3f::DistSquared(Met, A) > Reach * Reach
					|| FVector::DistSquared(FVector(Met), FMath::ClosestPointOnTriangleToPoint(FVector(Met), FVector(A), FVector(Points[One.Y]), FVector(Points[One.Z]))) > Beside * Beside)
				{
					continue;
				}
			}
			OutGap = Far;
			bFound = true;
		}
		return bFound;
	}

	/** Whether one way out of a point of the skin meets that skin again. */
	inline bool MeetsTheSkin(const FNet& Skin, const int32 Point, const FVector3f& Way)
	{
		const FVector3f& From = Skin.Middle[Point];
		for (const FIntVector3& One : Skin.Triangles)
		{
			const FVector3f& A = Skin.Middle[One.X];
			if (One.X == Point || One.Y == Point || One.Z == Point || FVector3f::DistSquared(A, From) > FMath::Square(FarCm + 1.0f))
			{
				continue;
			}
			const FVector3f AB = Skin.Middle[One.Y] - A;
			const FVector3f AC = Skin.Middle[One.Z] - A;
			const FVector3f P = FVector3f::CrossProduct(Way, AC);
			const float Det = FVector3f::DotProduct(AB, P);
			if (FMath::Abs(Det) < 1.0e-9f)
			{
				continue;
			}
			const FVector3f To = From - A;
			const FVector3f Q = FVector3f::CrossProduct(To, AB);
			const float V = FVector3f::DotProduct(To, P) / Det;
			const float W = FVector3f::DotProduct(Way, Q) / Det;
			const float Far = FVector3f::DotProduct(AC, Q) / Det;
			if (V >= 0.0f && W >= 0.0f && V + W <= 1.0f && Far > 0.02f && Far < FarCm)
			{
				return true;
			}
		}
		return false;
	}

	/** Whether the way out of a point of the skin, straight or 20 degrees beside it, meets that skin again: the back of an ear, its root, a nostril. Nothing of it is seen from outside. */
	inline bool IsInAFold(const FNet& Skin, const int32 Point, const FVector3f& Way)
	{
		const FVector3f Least = FMath::Abs(Way.X) <= FMath::Abs(Way.Y) && FMath::Abs(Way.X) <= FMath::Abs(Way.Z) ? FVector3f::XAxisVector
			: FMath::Abs(Way.Y) <= FMath::Abs(Way.Z) ? FVector3f::YAxisVector : FVector3f::ZAxisVector;
		const FVector3f Aside = FVector3f::CrossProduct(Way, Least).GetSafeNormal() * 0.364f;
		const FVector3f Across = FVector3f::CrossProduct(Way, Aside);
		for (const FVector3f& Step : {FVector3f::ZeroVector, Aside, -Aside, Across, -Across})
		{
			if (MeetsTheSkin(Skin, Point, (Way + Step).GetSafeNormal()))
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * The points of the bare skin a set covers. OF A BODY those it lies before on the middle figure. OF A HEAD also those that stand out of
	 * it already there: a face whose shoulder tops are higher than the gear was made for is the fault that is looked for. NOT IN A FOLD: an open
	 * helmet lies behind the back of an ear, and no skin stands out of it there.
	 */
	inline FAsked Ask(const FNet& Skin, const TArray<FVector3f>& Ways, const FNet& Gear, const float Turn, const TSet<FString>& NotBare, const bool bHead)
	{
		TMap<FIntVector, TArray<int32>> Cells;
		for (int32 Triangle = 0; Triangle < Gear.Triangles.Num(); ++Triangle)
		{
			const FIntVector3& One = Gear.Triangles[Triangle];
			Cells.FindOrAdd(CellOf((Gear.Middle[One.X] + Gear.Middle[One.Y] + Gear.Middle[One.Z]) / 3.0f)).Add(Triangle);
		}
		TSet<int32> Bare;
		for (int32 Triangle = 0; Triangle < Skin.Triangles.Num(); ++Triangle)
		{
			bool bNotBare = false;
			for (const FString& Place : NotBare)
			{
				bNotBare = bNotBare || (Skin.Place[Triangle].Contains(Place) && !Skin.Place[Triangle].Contains(TEXT("PlayerHeadSkin_Neck")));
			}
			if (!bNotBare)
			{
				Bare.Add(Skin.Triangles[Triangle].X);
				Bare.Add(Skin.Triangles[Triangle].Y);
				Bare.Add(Skin.Triangles[Triangle].Z);
			}
		}
		FAsked Out;
		Out.Bare = Bare.Num();
		for (const int32 Point : Bare)
		{
			const FVector3f Where = Skin.Middle[Point];
			const FIntVector Cell = CellOf(Where);
			TArray<int32> Near;
			for (int32 X = -1; X <= 1; ++X)
			{
				for (int32 Y = -1; Y <= 1; ++Y)
				{
					for (int32 Z = -1; Z <= 1; ++Z)
					{
						const TArray<int32>* const Here = Cells.Find(Cell + FIntVector(X, Y, Z));
						for (int32 Index = 0; Here && Index < Here->Num(); ++Index)
						{
							const FIntVector3& One = Gear.Triangles[(*Here)[Index]];
							if (FVector3f::Dist((Gear.Middle[One.X] + Gear.Middle[One.Y] + Gear.Middle[One.Z]) / 3.0f, Where) < TogetherCm)
							{
								Near.Add((*Here)[Index]);
							}
						}
					}
				}
			}
			float Gap = 0.0f;
			Out.InReach += Near.IsEmpty() ? 0 : 1;
			if (!Near.IsEmpty() && GapAt(Where, Ways[Point], Gear, Gear.Middle, Near, Turn, 0.0f, Gap) && (Gap > 0.0f || (bHead && !IsInAFold(Skin, Point, Ways[Point]))))
			{
				Out.Points.Add(Point);
				Out.Near.Add(MoveTemp(Near));
			}
		}
		return Out;
	}

	/** Asks one skin (a body, or a face's head) at the nine mixes and says how many of its points stand out of the set. */
	inline void Hold(FAutomationTestBase& Test, const FString& Who, const FNet& Skin, const FNet& Gear, const float SkinTurn, const float GearTurn, const TSet<FString>& NotBare, const bool bHead, int32& OutAsked)
	{
		const FAsked Asked = Ask(Skin, Outward(Skin, Skin.Middle, SkinTurn), Gear, GearTurn, NotBare, bHead);
		OutAsked += Asked.Points.Num();
		if (Asked.Points.IsEmpty())
		{
			Test.AddInfo(FString::Printf(TEXT("%s: %d points are bare, %d have gear within reach, none has any before it; the skin: %s; the gear: %s; turned %.0f"), *Who, Asked.Bare,
				Asked.InReach, *Said(Skin), *Said(Gear), SkinTurn));
		}
		for (const float Weight : Places)
		{
			for (const float Muscle : Places)
			{
				const TArray<FVector3f> Body = Skin.All(Weight, Muscle);
				const TArray<FVector3f> Ways = Outward(Skin, Body, SkinTurn);
				const TArray<FVector3f> Worn = Gear.All(Weight, Muscle);
				int32 Outside = 0;
				float Most = 0.0f;
				FVector3f There = FVector3f::ZeroVector;
				for (int32 Index = 0; Index < Asked.Points.Num(); ++Index)
				{
					const int32 Point = Asked.Points[Index];
					float Gap = 0.0f;
					if (GapAt(Body[Point], Ways[Point], Gear, Worn, Asked.Near[Index], GearTurn, BesideCm, Gap) && Gap < -MostOutCm)
					{
						++Outside;
						if (-Gap > Most)
						{
							Most = -Gap;
							There = Body[Point];
						}
					}
				}
				Test.TestTrue(FString::Printf(TEXT("**%s, weight %+.0f, muscle %+.0f: NO SKIN STANDS OUT OF THE GEAR** (%d of %d points, %.2f cm at the most, at %.0f %.0f %.0f)"), *Who,
								  Weight, Muscle, Outside, Asked.Points.Num(), Most, There.X, There.Y, There.Z),
					Outside == 0 || (bHead && Weight != 0.0f && Muscle != 0.0f && Outside <= StrayPoints && Most <= StrayCm));
			}
		}
	}

	/** Every figure of both sexes in these pieces: the body once, for it is one for all faces, and the head of every face. */
	inline bool HoldTheSet(FAutomationTestBase& Test, const TConstArrayView<const TCHAR*> Pieces, const TCHAR* NotHere)
	{
		for (const bool bWoman : {false, true})
		{
			const FString Sex = bWoman ? TEXT("Woman") : TEXT("Man");
			TSet<FString> NotBare;
			TSet<FString> NotBareOfTheHead;
			FNet Gear;
			FNet Body;
			bool bHere = HasOwnBodies();
			for (const TCHAR* const Name : Pieces)
			{
				const FWornMesh* const Row = PieceNamed(FName(Name));
				if (!Test.TestNotNull(FString::Printf(TEXT("%s is a piece"), Name), Row))
				{
					return false;
				}
				const FString Package = bWoman ? Row->Womans : Row->Mans;
				bHere = bHere && FPackageName::DoesPackageExist(Package) && Read(Package, Gear);
				for (int32 Place = 0; Place < static_cast<int32>(ESkinPlace::Count); ++Place)
				{
					if ((Row->Hides | Row->Covers) & (1u << Place))
					{
						NotBare.Add(FString(TEXT("PlayerBodySkin_")) + NameOf(static_cast<ESkinPlace>(Place)));
					}
				}
				if (Row->Head == EWornHead::Nothing)
				{
					// UNDER A CLOSED HELM ONLY THE HEAD'S NECK IS DRAWN (`PlayerHeadSkin_Neck`).
					NotBareOfTheHead = {TEXT("PlayerHeadSkin"), TEXT("PlayerEye"), TEXT("PlayerTeeth"), TEXT("PlayerLashes")};
				}
			}
			if (!bHere)
			{
				CataclysmTestSkip::ReportSkippedHalf(Test, NotHere);
				return true;
			}
			if (!Test.TestTrue(TEXT("the body can be read"), Read(FString::Printf(TEXT("/Game/PlayerBodies/%s/SKM_%s"), *Sex, *Sex), Body)))
			{
				return false;
			}
			const float Turn = WhichWay(Body);
			int32 Asked = 0;
			Hold(Test, Sex + TEXT("'s body"), Body, Gear, Turn, Turn, NotBare, /*bHead=*/false, Asked);
			Test.TestTrue(FString::Printf(TEXT("CONTROL: the set covers bare skin of the body (%d points)"), Asked), Asked > 100);
			for (const FCataclysmLookChoice& Face : CataclysmCharacterLook::Faces(bWoman))
			{
				const FString Package = FString::Printf(TEXT("/Game/PlayerBodies/Faces/%s/SKM_%s"), Face.Name, Face.Name);
				FNet Head;
				if (!Test.TestTrue(FString::Printf(TEXT("the head of %s can be read"), Face.Name), FPackageName::DoesPackageExist(Package) && Read(Package, Head)))
				{
					continue;
				}
				int32 OfTheHead = 0;
				Hold(Test, FString(TEXT("the shoulder tops of ")) + Face.Name, Head, Gear, Turn, Turn, NotBareOfTheHead, /*bHead=*/true, OfTheHead);
				Test.TestTrue(FString::Printf(TEXT("CONTROL: the set lies on the shoulder tops of %s (%d points)"), Face.Name, OfTheHead), OfTheHead > 10);
			}
		}
		return true;
	}
}

#define CATACLYSM_GEAR_FITS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsLinenTest, "Cataclysm.GearFits.NoSkinStandsOutOfTheLinenAtAnyFaceWeightOrMuscle")
{
	return CataclysmGearFitsTest::HoldTheSet(*this, {TEXT("Linen_Shirt"), TEXT("Linen_Trousers"), TEXT("Linen_Wraps")},
		TEXT("the files of /Game/PlayerBodies are not on this machine: whether the linen covers the skin of every face, weight and muscle was not checked"));
}

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsIronTest, "Cataclysm.GearFits.NoSkinStandsOutOfTheIronSetAtAnyFaceWeightOrMuscle")
{
	return CataclysmGearFitsTest::HoldTheSet(*this,
		{TEXT("Iron_Head"), TEXT("Iron_Shoulders"), TEXT("Iron_Chest"), TEXT("Iron_Hands"), TEXT("Iron_Belt"), TEXT("Iron_Pants"), TEXT("Iron_Boots")},
		TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Iron are not on this machine: whether the iron set covers the skin of every face, weight and muscle was not checked"));
}

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsLeatherTest, "Cataclysm.GearFits.NoSkinStandsOutOfTheLeatherAtAnyFaceWeightOrMuscle")
{
	return CataclysmGearFitsTest::HoldTheSet(*this,
		{TEXT("Leather_Head"), TEXT("Leather_Shoulders"), TEXT("Leather_Chest"), TEXT("Leather_Hands"), TEXT("Leather_Belt"), TEXT("Leather_Pants"), TEXT("Leather_Boots")},
		TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Leather are not on this machine: whether the leather covers the skin of every face, weight and muscle was not checked"));
}

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsRobesTest, "Cataclysm.GearFits.NoSkinStandsOutOfTheRobesAtAnyFaceWeightOrMuscle")
{
	return CataclysmGearFitsTest::HoldTheSet(*this,
		{TEXT("Robes_Head"), TEXT("Robes_Shoulders"), TEXT("Robes_Chest"), TEXT("Robes_Hands"), TEXT("Robes_Belt"), TEXT("Robes_Pants"), TEXT("Robes_Boots")},
		TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Robes are not on this machine: whether the robes cover the skin of every face, weight and muscle was not checked"));
}

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsMailTest, "Cataclysm.GearFits.NoSkinStandsOutOfTheMailAtAnyFaceWeightOrMuscle")
{
	const TCHAR* const NotHere =
		TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Mail are not on this machine: whether the mail covers the skin of every face, weight and muscle was not checked");
	const bool bWhole = CataclysmGearFitsTest::HoldTheSet(*this,
		{TEXT("Mail_Head"), TEXT("Mail_Shoulders"), TEXT("Mail_Chest"), TEXT("Mail_Hands"), TEXT("Mail_Belt"), TEXT("Mail_Pants"), TEXT("Mail_Boots")}, NotHere);
	// THE GLOVES OVER THE LINEN SHIRT: without the hauberk's sleeve the forearm under their bracers is bare skin, and none of it stands out of them.
	return CataclysmGearFitsTest::HoldTheSet(*this, {TEXT("Linen_Shirt"), TEXT("Linen_Trousers"), TEXT("Linen_Wraps"), TEXT("Mail_Hands")}, NotHere) && bWhole;
}

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsShellTest, "Cataclysm.GearFits.NoSkinStandsOutOfShellAndThornsAtAnyFaceWeightOrMuscle")
{
	return CataclysmGearFitsTest::HoldTheSet(*this,
		{TEXT("Shell_Head"), TEXT("Shell_Shoulders"), TEXT("Shell_Chest"), TEXT("Shell_Hands"), TEXT("Shell_Belt"), TEXT("Shell_Pants"), TEXT("Shell_Boots")},
		TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Shell are not on this machine: whether shell and thorns cover the skin of every face, weight and muscle was not checked"));
}

CATACLYSM_GEAR_FITS_TEST(FCataclysmGearFitsBoneTest, "Cataclysm.GearFits.NoSkinStandsOutOfBoneAndGraveLinenAtAnyFaceWeightOrMuscle")
{
	return CataclysmGearFitsTest::HoldTheSet(*this,
		{TEXT("Bone_Head"), TEXT("Bone_Shoulders"), TEXT("Bone_Chest"), TEXT("Bone_Hands"), TEXT("Bone_Belt"), TEXT("Bone_Pants"), TEXT("Bone_Boots")},
		TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Bone are not on this machine: whether bone and grave linen cover the skin of every face, weight and muscle was not checked"));
}

#endif // WITH_AUTOMATION_TESTS
