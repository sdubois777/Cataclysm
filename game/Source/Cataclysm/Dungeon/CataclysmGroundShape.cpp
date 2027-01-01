// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGroundShape.h"

#include "Math/RandomStream.h"

namespace CataclysmGroundShape
{
	void Stone(FMeshDescription& Into, int32 Form, const FVector3f& Half, int32 Cuts, float Nearest, int32 Halvings, float PictureCm)
	{
		FRandomStream Luck(Form * 977 + Cuts * 31 + 5);
		TArray<FVector3f> Ways;
		TArray<float> Fars;
		// SIX SIDES OF A BOX, a little turned each, and then what has broken off.
		const FVector3f Box[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
		for (const FVector3f& Side : Box)
		{
			Ways.Add((Side + FVector3f(Luck.FRand() - 0.5f, Luck.FRand() - 0.5f, Luck.FRand() - 0.5f) * 0.34f).GetSafeNormal());
			Fars.Add(0.86f + 0.16f * Luck.FRand());
		}
		for (int32 Cut = 0; Cut < Cuts; ++Cut)
		{
			const float Up = 2.0f * Luck.FRand() - 1.0f, Round = 2.0f * PI * Luck.FRand(), Flat = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Up * Up));
			Ways.Add(FVector3f(Flat * FMath::Cos(Round), Flat * FMath::Sin(Round), Up));
			Fars.Add(FMath::Lerp(Nearest, 1.12f, Luck.FRand()));
		}
		TArray<FVector3f> Points;
		TArray<FIntVector> Faces;
		const float Gold = 1.618034f;
		for (const FVector3f& One : {FVector3f(-1, Gold, 0), FVector3f(1, Gold, 0), FVector3f(-1, -Gold, 0), FVector3f(1, -Gold, 0), FVector3f(0, -1, Gold), FVector3f(0, 1, Gold), FVector3f(0, -1, -Gold), FVector3f(0, 1, -Gold),
									 FVector3f(Gold, 0, -1), FVector3f(Gold, 0, 1), FVector3f(-Gold, 0, -1), FVector3f(-Gold, 0, 1)})
		{
			Points.Add(One.GetSafeNormal());
		}
		const int32 Ball[][3] = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
		for (const auto& Face : Ball)
		{
			Faces.Add(FIntVector(Face[0], Face[1], Face[2]));
		}
		for (int32 Half2 = 0; Half2 < Halvings; ++Half2)
		{
			TMap<FIntPoint, int32> Middles;
			const auto Middle = [&](int32 A, int32 B)
			{
				const FIntPoint Side(FMath::Min(A, B), FMath::Max(A, B));
				if (const int32* const Known = Middles.Find(Side))
				{
					return *Known;
				}
				const FVector3f Between = (Points[A] + Points[B]).GetSafeNormal();
				Points.Add(Between);
				const int32 Made = Points.Num() - 1;
				Middles.Add(Side, Made);
				return Made;
			};
			TArray<FIntVector> Finer;
			for (const FIntVector& Face : Faces)
			{
				const int32 AB = Middle(Face.X, Face.Y), BC = Middle(Face.Y, Face.Z), CA = Middle(Face.Z, Face.X);
				Finer.Add(FIntVector(Face.X, AB, CA));
				Finer.Add(FIntVector(Face.Y, BC, AB));
				Finer.Add(FIntVector(Face.Z, CA, BC));
				Finer.Add(FIntVector(AB, BC, CA));
			}
			Faces = MoveTemp(Finer);
		}
		FShape Made(Into);
		TArray<FVertexID> Corners;
		for (FVector3f& Point : Points)
		{
			float Far = 1.4f;
			for (int32 Which = 0; Which < Ways.Num(); ++Which)
			{
				const float Toward = Point | Ways[Which];
				Far = Toward > 0.05f ? FMath::Min(Far, Fars[Which] / Toward) : Far;
			}
			Point = Point * Far * Half;
			Corners.Add(Made.Point(Point));
		}
		TArray<FVector3f> Own;
		for (const FIntVector& Face : Faces)
		{
			const FVector3f A = Points[Face.X], B = Points[Face.Y], C = Points[Face.Z], Looks = ((C - A) ^ (B - A)).GetSafeNormal();
			Own.Add((Looks | (A + B + C)) > 0.0f ? Looks : -Looks);
		}
		// SOFT BETWEEN SIDES THAT MEET AT LESS THAN FORTY DEGREES, or it would look like a cut gem.
		const auto Soft = [&](int32 Point, int32 Which)
		{
			FVector3f Sum = FVector3f::ZeroVector;
			for (int32 Other = 0; Other < Faces.Num(); ++Other)
			{
				const FIntVector& Face = Faces[Other];
				Sum += (Face.X == Point || Face.Y == Point || Face.Z == Point) && (Own[Other] | Own[Which]) > 0.77f ? Own[Other] : FVector3f::ZeroVector;
			}
			return Sum.GetSafeNormal();
		};
		for (int32 Which = 0; Which < Faces.Num(); ++Which)
		{
			const FIntVector Face = Faces[Which];
			const FVector3f A = Points[Face.X], B = Points[Face.Y], C = Points[Face.Z], Looks = Own[Which];
			const bool bOut = (((C - A) ^ (B - A)) | Looks) > 0.0f;
			// ITS PICTURE IS LAID ON FROM THE SIDE IT LOOKS TO.
			const FVector3f Flat = Looks.GetAbs();
			const auto Lay = [&](const FVector3f& At) { return (Flat.Z >= Flat.X && Flat.Z >= Flat.Y ? FVector2f(At.X, At.Y) : Flat.X >= Flat.Y ? FVector2f(At.Y, At.Z) : FVector2f(At.X, At.Z)) / PictureCm + FVector2f(0.37f * Form, 0.61f * Form); };
			const FVector3f Along = FMath::Abs(Looks.Z) > 0.9f ? FVector3f(1, 0, 0) : FVector3f(0, 0, 1);
			const FVertexInstanceID IA = Made.Corner(Corners[Face.X], Soft(Face.X, Which), Along, Lay(A)), IB = Made.Corner(Corners[Face.Y], Soft(Face.Y, Which), Along, Lay(B)), IC = Made.Corner(Corners[Face.Z], Soft(Face.Z, Which), Along, Lay(C));
			if (bOut)
			{
				Made.Triangle(IA, IB, IC);
			}
			else
			{
				Made.Triangle(IA, IC, IB);
			}
		}
	}

	void Grass(FMeshDescription& Into, int32 Form)
	{
		FRandomStream Luck(Form * 613 + 11);
		FShape Made(Into);
		const int32 Blades = 44 + 6 * (Form % 3);
		// IT LIES MOSTLY TO ONE SIDE and its blades cross: with all of them going out from one point it would look like a flower.
		const float Mostly = 2.0f * PI * Luck.FRand();
		for (int32 Blade = 0; Blade < Blades; ++Blade)
		{
			const float Round = Mostly + PI * 1.15f * (Luck.FRand() + Luck.FRand() - 1.0f) + (Luck.FRand() < 0.2f ? PI : 0.0f), Off = 2.0f * PI * Luck.FRand(), From = 15.0f * FMath::Sqrt(Luck.FRand());
			const float Long = 11.0f + 23.0f * Luck.FRand() * Luck.FRand() + 6.0f * Luck.FRand(), Lies = 0.38f + 0.58f * Luck.FRand();
			const float High = FMath::Min(HighestTuftCm, Long * (1.0f - 0.80f * Lies)), Wide = 0.38f + 0.30f * Luck.FRand(), Own = (Blade + 0.5f) / Blades;
			const FVector3f Way(FMath::Cos(Round), FMath::Sin(Round), 0.0f), Side(-Way.Y, Way.X, 0.0f), Foot = FVector3f(FMath::Cos(Off), FMath::Sin(Off), 0.0f) * From - Way * (0.35f * Long * Lies);
			const float Bends = 9.0f * Luck.FRand() - 4.5f;
			const FVector3f Knee = Foot + Way * (Long * Lies * 0.45f) + FVector3f(0, 0, High * 0.8f) + Side * Bends, Tip = Foot + Way * (Long * Lies) + FVector3f(0, 0, High * (0.45f + 0.55f * Luck.FRand())) + Side * 2.0f * Bends;
			const FVector3f Looks = (Way * 0.35f + FVector3f(0, 0, 1)).GetSafeNormal();
			const FVertexID Ids[] = {Made.Point(Foot - Side * Wide), Made.Point(Foot + Side * Wide), Made.Point(Knee - Side * Wide), Made.Point(Knee + Side * Wide), Made.Point(Tip)};
			const float Ups[] = {0.0f, 0.0f, 0.5f, 0.5f, 1.0f};
			FVertexInstanceID In[5];
			for (int32 K = 0; K < 5; ++K)
			{
				In[K] = Made.Corner(Ids[K], Looks, Side, FVector2f(Own, Ups[K]));
			}
			Made.Triangle(In[0], In[1], In[2]);
			Made.Triangle(In[1], In[3], In[2]);
			Made.Triangle(In[2], In[3], In[4]);
		}
	}
}
