// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

/** Only for the town's own files that make shapes: `CataclysmTownSoil.cpp` and `CataclysmTownSown.cpp`. */
namespace CataclysmTownSoil
{
	/** What a model is made into: corners with their normals and places in a picture. */
	struct FShape
	{
		FMeshDescription& Mesh;
		FPolygonGroupID Group;
		TVertexAttributesRef<FVector3f> Positions;
		TVertexInstanceAttributesRef<FVector3f> Normals;
		TVertexInstanceAttributesRef<FVector3f> Tangents;
		TVertexInstanceAttributesRef<float> Signs;
		TVertexInstanceAttributesRef<FVector2f> UVs;

		explicit FShape(FMeshDescription& Into)
			: Mesh(Into)
		{
			FStaticMeshAttributes Attributes(Mesh);
			Attributes.Register();
			Group = Mesh.CreatePolygonGroup();
			Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ACataclysmOpenGround::MaterialSlot;
			Positions = Attributes.GetVertexPositions();
			Normals = Attributes.GetVertexInstanceNormals();
			Tangents = Attributes.GetVertexInstanceTangents();
			Signs = Attributes.GetVertexInstanceBinormalSigns();
			UVs = Attributes.GetVertexInstanceUVs();
		}

		FVertexInstanceID Corner(FVertexID Vertex, const FVector3f& Normal, const FVector3f& Along, const FVector2f& UV)
		{
			const FVertexInstanceID Made = Mesh.CreateVertexInstance(Vertex);
			Normals[Made] = Normal;
			Tangents[Made] = (Along - Normal * (Along | Normal)).GetSafeNormal();
			Signs[Made] = 1.0f;
			UVs.Set(Made, 0, UV);
			return Made;
		}

		FVertexID Point(const FVector3f& At)
		{
			const FVertexID Made = Mesh.CreateVertex();
			Positions[Made] = At;
			return Made;
		}

		void Triangle(FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C)
		{
			Mesh.CreateTriangle(Group, MakeArrayView<const FVertexInstanceID>({A, B, C}));
		}
	};
}
