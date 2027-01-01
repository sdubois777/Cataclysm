// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

/** What the open grounds' files that make shapes share: the Void's town and War's field. */
namespace CataclysmGroundShape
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

	/**
	 * BROKEN STONE: a ball cut flat by planes, each with a face of its own, so every edge is sharp and no side is round. `Nearest` is how near to its middle a cut may
	 * go, `Halvings` how fine the ball is: 20 triangles, four times as many for each. A picture of `PictureCm` lies on each side.
	 */
	void Stone(FMeshDescription& Into, int32 Form, const FVector3f& Half, int32 Cuts, float Nearest, int32 Halvings, float PictureCm);

	/** How high the highest blade of a tuft is, before its size. */
	constexpr float HighestTuftCm = 19.0f;

	/** DRY GRASS: single blades that rise from one place and lie over to all sides. The place in the picture says how far along a blade a corner is, and which blade. */
	void Grass(FMeshDescription& Into, int32 Form);
}
