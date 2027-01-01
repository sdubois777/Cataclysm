// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class FCataclysmFieldSoil;
struct FCataclysmFieldMarks;
struct FCataclysmFieldStanding;
struct FCataclysmFloorPlan;
struct FMeshDescription;

/** What lies on War's field by the hundred. None of it stops anybody. */
enum class ECataclysmFieldSown : uint8
{
	/** Lumps of dug earth, 5 to 15 cm: thick where a crater, a trench or a ring was dug, thinner away from it. */
	Clod,

	/** Broken stones, in the dry crust and beside stone balls. */
	Stone,

	/** Dry grass, where no foot went. */
	Tuft,

	/** Straw, at tents and stores. */
	Straw,

	/** Splintered wood, at engines, wrecks and burnt places. */
	Splinter,

	/** Arrows, where squads stood. */
	Arrow,

	Count
};

/** Where everything is sown on one floor, in centimetres from the corner its marks count from. The same floor is always sown the same. */
struct CATACLYSM_API FCataclysmFieldSown
{
	static constexpr int32 Kinds = static_cast<int32>(ECataclysmFieldSown::Count);

	/** Nothing of it reaches higher than this over walked ground. */
	static constexpr float HighestCm = 22.0f;

	/** How far a heap of straw, splinters, arrows or stones reaches from its middle. Straw, splinters, arrows and the stones beside stone balls lie in heaps
	 * and nowhere else; only in the dry crust small stones lie by themselves, in patches. */
	static constexpr float HeapCm = 230.0f;

	/** How many shapes each kind has. Of the clods' the first two are finer and for the large ones. */
	static constexpr int32 Forms = 6;
	static constexpr int32 FineClods = 2;

	/** The shape, in the size it has at a scale of one. */
	static void Shape(ECataclysmFieldSown Kind, int32 Form, FMeshDescription& Into);

	static FCataclysmFieldSown Of(const FCataclysmFieldSoil& Soil, const FCataclysmFieldMarks& Marks, const FCataclysmFloorPlan& Plan, const FCataclysmFieldStanding& Standing);

	/** By kind, then by form. */
	TArray<TArray<FTransform>> Places[Kinds];

	/** The middles of the heaps. */
	TArray<FVector2f> Heaps;

	int32 CountOf(ECataclysmFieldSown Kind) const;
};
