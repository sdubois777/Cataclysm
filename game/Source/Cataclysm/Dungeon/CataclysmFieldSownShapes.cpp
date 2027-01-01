// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFieldSown.h"
#include "Dungeon/CataclysmGroundShape.h"
#include "Math/RandomStream.h"

namespace CataclysmFieldSownShapes
{
	using CataclysmGroundShape::FShape;

	/** How large the picture of earth lies on a shape. */
	constexpr float PictureCm = 60.0f;

	/** A thin thing with four sides along X, its ends closed to a point or an edge: `Half` across it at each end and in its middle. */
	void Stick(FShape& Made, const FVector3f& From, const FVector3f& To, float Wide, float High, float AtTheEnds)
	{
		const FVector3f Along = (To - From).GetSafeNormal(), Side = (FVector3f(0, 0, 1) ^ Along).GetSafeNormal(), Up = Along ^ Side;
		const FVector3f Ways[4] = {Side * Wide, Up * High, -Side * Wide, -Up * High};
		const FVector3f Steps[3] = {From, FMath::Lerp(From, To, 0.55f), To};
		const float Broad[3] = {AtTheEnds, 1.0f, AtTheEnds};
		FVertexID Points[3][4];
		for (int32 Step = 0; Step < 3; ++Step)
		{
			for (int32 Way = 0; Way < 4; ++Way)
			{
				Points[Step][Way] = Made.Point(Steps[Step] + Ways[Way] * Broad[Step]);
			}
		}
		const float Long = (To - From).Size();
		for (int32 Step = 0; Step < 2; ++Step)
		{
			for (int32 Way = 0; Way < 4; ++Way)
			{
				const int32 Next = (Way + 1) % 4;
				const FVector3f Looks = (Ways[Way] / Ways[Way].Size() + Ways[Next] / Ways[Next].Size()).GetSafeNormal();
				const auto At = [&](int32 S, int32 W, float Across) { return Made.Corner(Points[S][W], Looks, Along, FVector2f(Long * (S == 0 ? 0.0f : S == 1 ? 0.55f : 1.0f) / PictureCm, 0.25f * Way + 0.06f * Across)); };
				const FVertexInstanceID A = At(Step, Way, 0.0f), B = At(Step + 1, Way, 0.0f), C = At(Step + 1, Next, 1.0f), D = At(Step, Next, 1.0f);
				Made.Triangle(A, B, C);
				Made.Triangle(A, C, D);
			}
		}
	}

	/** STRAW: thirty stalks that lie over one another, flat on the mud. */
	void Straw(FMeshDescription& Into, int32 Form)
	{
		FRandomStream Luck(Form * 401 + 17);
		FShape Made(Into);
		const float Mostly = 2.0f * PI * Luck.FRand();
		for (int32 Stalk = 0; Stalk < 30; ++Stalk)
		{
			const float Round = Mostly + 1.1f * (Luck.FRand() + Luck.FRand() - 1.0f), Off = 2.0f * PI * Luck.FRand(), Far = 17.0f * FMath::Sqrt(Luck.FRand()), Half = 6.0f + 9.0f * Luck.FRand();
			const FVector3f Way(FMath::Cos(Round), FMath::Sin(Round), 0.0f), Side(-Way.Y, Way.X, 0.0f), Middle(Far * FMath::Cos(Off), Far * FMath::Sin(Off), 0.3f + 1.4f * Luck.FRand());
			const FVector3f Tilt(0.0f, 0.0f, 0.9f * (Luck.FRand() - 0.5f)), Bend = Side * (3.0f * (Luck.FRand() - 0.5f));
			const float Wide = 0.28f + 0.16f * Luck.FRand(), Own = (Stalk + 0.5f) / 30.0f;
			const FVector3f A = Middle - Way * Half - Tilt, B = Middle + Bend + FVector3f(0, 0, 0.3f), C = Middle + Way * Half + Tilt;
			const FVertexInstanceID In[] = {Made.Corner(Made.Point(A - Side * Wide), FVector3f(0, 0, 1), Side, FVector2f(Own, 0.0f)), Made.Corner(Made.Point(A + Side * Wide), FVector3f(0, 0, 1), Side, FVector2f(Own, 0.0f)),
											Made.Corner(Made.Point(B - Side * Wide), FVector3f(0, 0, 1), Side, FVector2f(Own, 0.5f)), Made.Corner(Made.Point(B + Side * Wide), FVector3f(0, 0, 1), Side, FVector2f(Own, 0.5f)),
											Made.Corner(Made.Point(C - Side * Wide), FVector3f(0, 0, 1), Side, FVector2f(Own, 1.0f)), Made.Corner(Made.Point(C + Side * Wide), FVector3f(0, 0, 1), Side, FVector2f(Own, 1.0f))};
			Made.Triangle(In[0], In[1], In[2]);
			Made.Triangle(In[1], In[3], In[2]);
			Made.Triangle(In[2], In[3], In[4]);
			Made.Triangle(In[3], In[5], In[4]);
		}
	}

	/** AN ARROW, 76 cm, its point at -X: some have broken. Three feathers, each seen from both sides by the material. */
	void Arrow(FMeshDescription& Into, int32 Form)
	{
		FRandomStream Luck(Form * 233 + 3);
		FShape Made(Into);
		const float End = Form % 3 == 2 ? 2.0f + 10.0f * Luck.FRand() : 38.0f;
		Stick(Made, FVector3f(-38.0f, 0.0f, 0.0f), FVector3f(End, 0.0f, 0.0f), 0.62f, 0.62f, 0.85f);
		if (End < 38.0f)
		{
			return;
		}
		for (int32 Feather = 0; Feather < 3; ++Feather)
		{
			const float Round = 2.0f * PI * (Feather + 0.25f) / 3.0f;
			const FVector3f Out(0.0f, FMath::Cos(Round), FMath::Sin(Round)), Looks = (FVector3f(1, 0, 0) ^ Out).GetSafeNormal();
			const FVertexInstanceID In[] = {Made.Corner(Made.Point(FVector3f(21.0f, 0, 0) + Out * 0.4f), Looks, Out, FVector2f(0.1f, 0.9f)), Made.Corner(Made.Point(FVector3f(36.0f, 0, 0) + Out * 0.4f), Looks, Out, FVector2f(0.3f, 0.9f)),
											Made.Corner(Made.Point(FVector3f(35.0f, 0, 0) + Out * 2.1f), Looks, Out, FVector2f(0.3f, 0.95f)), Made.Corner(Made.Point(FVector3f(26.0f, 0, 0) + Out * 1.9f), Looks, Out, FVector2f(0.1f, 0.95f))};
			Made.Triangle(In[0], In[1], In[2]);
			Made.Triangle(In[0], In[2], In[3]);
		}
	}
}

void FCataclysmFieldSown::Shape(ECataclysmFieldSown Kind, int32 Form, FMeshDescription& Into)
{
	using namespace CataclysmFieldSownShapes;
	switch (Kind)
	{
	case ECataclysmFieldSown::Clod:
		// THE SMALL ONES ARE TWENTY TRIANGLES: there are thousands, and each is a few dots large.
		CataclysmGroundShape::Stone(Into, Form + 120, FVector3f(5.0f, 4.2f, 3.4f), 9, 0.68f, Form < FineClods ? 1 : 0, PictureCm);
		break;
	case ECataclysmFieldSown::Stone:
		CataclysmGroundShape::Stone(Into, Form + 140, FVector3f(10.0f, 7.5f, 5.5f), 7, 0.70f, 1, PictureCm);
		break;
	case ECataclysmFieldSown::Tuft:
		CataclysmGroundShape::Grass(Into, Form + 30);
		break;
	case ECataclysmFieldSown::Straw:
		Straw(Into, Form);
		break;
	case ECataclysmFieldSown::Splinter:
	{
		FShape Made(Into);
		FRandomStream Luck(Form * 59 + 23);
		Stick(Made, FVector3f(-26.0f, 0, 0), FVector3f(12.0f + 14.0f * Luck.FRand(), 3.0f * Luck.FRand(), 1.0f), 1.5f + 1.5f * Luck.FRand(), 0.9f + 0.7f * Luck.FRand(), 0.15f + 0.5f * Luck.FRand());
		break;
	}
	default:
		Arrow(Into, Form);
		break;
	}
}
