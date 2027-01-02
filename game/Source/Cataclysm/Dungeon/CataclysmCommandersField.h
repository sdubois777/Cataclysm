// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmFloorPopulation.h"

struct FCataclysmFloorRequest;
class ACataclysmDungeonFloor;

/**
 * The open ground of the Siege Commander's field in world centimetres: where its three strips lie. The strips run along +X, up
 * the screen, so that the border of a strip is left and right of whoever stands in it. Strip 0 is the one on the left.
 */
struct CATACLYSM_API FCataclysmCommanderGround
{
	static constexpr int32 Strips = 3;

	FVector2D Low = FVector2D::ZeroVector;
	FVector2D High = FVector2D::ZeroVector;

	double StripWideCm() const { return (High.Y - Low.Y) / Strips; }

	/** The strip a place lies in by its middle, or INDEX_NONE outside the field. WHAT IS MARKED IS WHAT IS STRUCK. */
	int32 StripOf(const FVector2D& Place) const;

	/** The Y of a strip's middle line. */
	double MiddleOf(int32 Strip) const { return Low.Y + (Strip + 0.5) * StripWideCm(); }

	bool Holds(const FVector2D& Place, double InsideCm = 0.0) const;
	FVector2D HeldInside(const FVector2D& Place, double InsideCm) const;

	/** The field of this floor, or one of the same size round `Otherwise`, its far end 12 m behind it, where no such floor is built. */
	static FCataclysmCommanderGround In(const UWorld* World, const FVector2D& Otherwise);
};

/**
 * The last floor of War's Quest dungeon: an open field of 13 by 9 cells of mud, three strips of three cells, with nothing in
 * it but flags along the strips' borders. `docs/Cataclysm_GDD_v2.md`, "The Siege Commander", which the owner approved on
 * 2026-12-23; `docs/War_Field_Plan.md` has what stands round it.
 *
 * IT IS A WAR FIELD in every look: its plan fills the same `FCataclysmFieldPlan` (`bCommanders`), and the same ground is made
 * of it. Round it lie the palisade with its shut gate, a trench right across the far end, and behind that, where nobody walks,
 * the hill with his standard, the rows of stakes and the great siege weapon.
 *
 * EVERY SUCH FLOOR HAS THE SAME PLAN, with other mud, ruts and small things from its seed.
 */
struct CATACLYSM_API FCataclysmCommandersField
{
	/** The open ground in cells, and the whole grid with what lies round it. */
	static constexpr int32 Length = 13;
	static constexpr int32 Across = 9;
	static constexpr int32 GridX = 23;
	static constexpr int32 GridY = Across + 2;
	static constexpr int32 TrenchX = Length + 1;

	/** On each border of two strips: where the first flag stands from the near end, and how far apart they are. At 6 m two of each row are always on the screen. */
	static constexpr int32 FlagsInARow = 9;
	static constexpr double FlagsApartCm = 600.0;
	static constexpr double FirstFlagCm = 350.0;
	static constexpr float FlagScale = 0.55f;
	static constexpr float HillStandardScale = 1.5f;

	/** War's standards at the field's far end, one on each side of the place he commands from: whoever looks for him looks between them. In cells past the open ground. */
	static constexpr double StandardsBehindTheEnd = 0.15;

	/** Nobody walks on it, so it may be higher than a step. */
	static constexpr float HillHighCm = 150.0f;
	static constexpr float HillSlopeCm = 330.0f;

	/** `bombard`, 5.65 m long in the gun pits of the other fields. */
	static constexpr float GreatWeaponScale = 3.0f;

	/** What the great weapon's shots come out of, from the field's far end, and how high. */
	static constexpr double MuzzleBehindTheFieldCm = 840.0;
	static constexpr double MuzzleHighCm = 330.0;

	/** The cells of the plan. `Request`'s seed and floor number count; its size does not. */
	static FCataclysmFloorPlan Generate(const FCataclysmFloorRequest& Request);

	/** Whether a plan is this field. */
	static bool Is(const FCataclysmFloorPlan& Plan) { return Plan.Field.bCommanders; }

	static FIntRect OpenGround() { return FIntRect(1, 1, 1 + Length, 1 + Across); }
	static FIntRect Hill() { return FIntRect(TrenchX + 1, 4, TrenchX + 3, 7); }

	/** The middle of the great weapon, in cells from the grid's corner. */
	static FVector2D GreatWeapon() { return FVector2D(TrenchX + 4.2, 0.5 * GridY); }

	/**
	 * Who stands on it: the Commander at the far end, and before him a shield line of a Centurion and four Shieldbearers and a
	 * line of two Archers and two Gunners, each squad at the Elite rung. Nobody else. They pay as any creature does.
	 */
	static FCataclysmFloorPopulation Population(const FCataclysmFloorPlan& Plan);

	/** Who is in a shield line and in a line of shooters, at the start and when he calls one. */
	static TArray<ECataclysmDungeonCreature> ShieldSquad();
	static TArray<ECataclysmDungeonCreature> ShooterSquad();

	static constexpr int32 SquadsRung = 1;
};
