// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class FCataclysmTownSoil;
struct FCataclysmTownLayout;
struct FCataclysmTownSolid;
struct FMeshDescription;

/** What lies, grows and hangs about the Void's town. None of it stops anybody. */
enum class ECataclysmTownSown : uint8
{
	/** Dry grass, each blade a shape of its own. */
	Tuft,

	/** Small broken stones on the ground. */
	Stone,

	/** Paving stones that lie loose or tipped. */
	Loose,

	/** Slates fallen from the roofs. */
	Slate,

	/** Clods of earth and broken rock that stand out of the torn side: what makes its ledges. */
	Clod,

	/** Pale stones that hang over the depth and drift. */
	Drifting,

	/** Thin pale dust low over the depth's edge, beneath the walked ground. */
	Dust,

	Count
};

/** Where everything is sown on one floor, in centimetres from the corner of its first cell. The same floor is always sown the same. */
struct CATACLYSM_API FCataclysmTownSown
{
	static constexpr int32 Kinds = static_cast<int32>(ECataclysmTownSown::Count);

	/** Nothing on walked ground is higher than this, and nothing that drifts hangs higher than the second. */
	static constexpr float HighestCm = 22.0f;
	static constexpr float DriftsToCm = 20.0f;

	/** How far past the line where a body is stopped a drifting stone's nearest point stays, its drift included. */
	static constexpr float DriftsPastCm = 15.0f;

	/** How far what drifts moves from its place, at most, each way. The material is told. */
	static constexpr float DriftCm = 12.0f;

	/** How many shapes each kind has. */
	static int32 FormsOf(ECataclysmTownSown Kind);

	/** The shape, in the size it has at a scale of one. */
	static void Shape(ECataclysmTownSown Kind, int32 Form, FMeshDescription& Into);

	static FCataclysmTownSown Of(const FCataclysmTownLayout& Layout, const FCataclysmTownSoil& Soil, const TArray<FCataclysmTownSolid>& Solids, const FVector& SolidsFrom);

	/** By kind, then by form. */
	TArray<TArray<FTransform>> Places[Kinds];

	int32 CountOf(ECataclysmTownSown Kind) const;
};
