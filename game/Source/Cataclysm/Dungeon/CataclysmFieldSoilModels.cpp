// Copyright Stephen Dubois. All Rights Reserved.

// What the engine is given of `FCataclysmFieldSoil`: the model's shapes and the floor's own pictures.

#include "Async/ParallelFor.h"
#include "Dungeon/CataclysmFieldSoil.h"
#include "Dungeon/CataclysmGroundShape.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace CataclysmFieldSoilModels
{
	uint8 InAByte(float Part)
	{
		return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Part * 255.0f), 0, 255));
	}

	/** A picture of numbers, one of `Point` for each place, never read past its sides. */
	template <typename Point>
	UTexture2D* PictureOf(int32 Wide, int32 Deep, EPixelFormat Format, TextureCompressionSettings Kept, TextureFilter Filter, TFunctionRef<Point(int32)> Written)
	{
		UTexture2D* const Made = UTexture2D::CreateTransient(Wide, Deep, Format);
		if (!Made || !Made->GetPlatformData() || Made->GetPlatformData()->Mips.IsEmpty())
		{
			return nullptr;
		}
		Made->SRGB = false;
		Made->CompressionSettings = Kept;
		Made->Filter = Filter;
		Made->AddressX = TA_Clamp;
		Made->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		Point* const Into = static_cast<Point*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		ParallelFor(Deep, [&](int32 Row)
		{
			for (int32 Index = Row * Wide; Index < (Row + 1) * Wide; ++Index)
			{
				Into[Index] = Written(Index);
			}
		});
		Mip.BulkData.Unlock();
		Made->UpdateResource();
		return Made;
	}
}

void FCataclysmFieldSoil::MakeGround(TArray<TUniquePtr<FMeshDescription>>& Shapes, TArray<bool>& CastsShadow) const
{
	TArray<FSheet> Sheets;
	MakeSheets(Sheets);
	const int32 First = Shapes.Num();
	for (int32 Which = 0; Which < Sheets.Num(); ++Which)
	{
		Shapes.Add(MakeUnique<FMeshDescription>());
		CastsShadow.Add(Sheets[Which].bCastsShadow);
	}
	ParallelFor(Sheets.Num(), [&](int32 Which)
	{
		const FSheet& Sheet = Sheets[Which];
		CataclysmGroundShape::FShape Shape(*Shapes[First + Which]);
		TArray<FVertexInstanceID> Corners;
		Corners.Reserve(Sheet.Points.Num());
		for (int32 Point = 0; Point < Sheet.Points.Num(); ++Point)
		{
			const FVector3f& At = Sheet.Points[Point];
			Corners.Add(Shape.Corner(Shape.Point(At), Sheet.Normals[Point], FVector3f(0.0f, 1.0f, 0.0f), FVector2f(At.Y, At.X) / 512.0f));
		}
		for (int32 Corner = 0; Corner + 2 < Sheet.Corners.Num(); Corner += 3)
		{
			Shape.Triangle(Corners[Sheet.Corners[Corner]], Corners[Sheet.Corners[Corner + 1]], Corners[Sheet.Corners[Corner + 2]]);
		}
	});
}

void FCataclysmFieldSoil::Dress(UMaterialInstanceDynamic& Look, const FVector& Origin) const
{
	using namespace CataclysmFieldSoilModels;
	Look.SetTextureParameterValue(TEXT("Fields"), PictureOf<FColor>(Wide, Deep, PF_B8G8R8A8, TC_VectorDisplacementmap, TF_Bilinear, [this](int32 Index)
	{
		return FColor(InAByte((Water[Index] - DriestCm) / (DeepestCm - DriestCm)), InAByte(Wet[Index]), InAByte(Fresh[Index]), InAByte(Burnt[Index]));
	}));
	Look.SetTextureParameterValue(TEXT("More"), PictureOf<FColor>(Wide, Deep, PF_B8G8R8A8, TC_VectorDisplacementmap, TF_Bilinear, [this](int32 Index)
	{
		return FColor(InAByte(Firm[Index]), InAByte(Smooth[Index]), InAByte(Filled[Index]), InAByte(Raised[Index] / HighestRaisedCm));
	}));
	// HALF FLOATS: eight bits would move a groove's line by a quarter of a centimetre from point to point.
	const TCHAR* const Names[RutLays] = {TEXT("Ruts0"), TEXT("Ruts1"), TEXT("Ruts2")};
	for (int32 Lay = 0; Lay < RutLays; ++Lay)
	{
		Look.SetTextureParameterValue(Names[Lay], PictureOf<FFloat16Color>(Wide, Deep, PF_FloatRGBA, TC_HDR, TF_Bilinear, [this, Lay](int32 Index)
		{
			const FRut& Rut = Ruts[Lay][Index];
			return FFloat16Color(FLinearColor(Rut.Aside, Rut.Side, Rut.AlongCos, Rut.AlongSin));
		}));
	}
	Look.SetTextureParameterValue(TEXT("Steps"), PictureOf<FColor>(PrintsWide, PrintsDeep * PrintLays, PF_B8G8R8A8, TC_VectorDisplacementmap, TF_Nearest, [this](int32 Index)
	{
		const FPrint& Print = Steps[Index];
		return FColor(InAByte(Print.Right), InAByte(Print.Up), Print.Which, InAByte(Print.Deep));
	}));
	Look.SetScalarParameterValue(TEXT("FromX"), static_cast<float>(Origin.X));
	Look.SetScalarParameterValue(TEXT("FromY"), static_cast<float>(Origin.Y));
	Look.SetScalarParameterValue(TEXT("FloorAt"), static_cast<float>(Origin.Z));
	Look.SetScalarParameterValue(TEXT("FallsX"), Marks.FallsAt);
	Look.SetScalarParameterValue(TEXT("PointsX"), static_cast<float>(Wide));
	Look.SetScalarParameterValue(TEXT("PointsY"), static_cast<float>(Deep));
	Look.SetScalarParameterValue(TEXT("PrintsX"), static_cast<float>(PrintsWide));
	Look.SetScalarParameterValue(TEXT("PrintsY"), static_cast<float>(PrintsDeep));
}
