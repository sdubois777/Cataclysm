// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmBreakablePillar.generated.h"

class ACataclysmDungeonFloor;
class UMaterialInterface;
class UNavModifierComponent;
class UProceduralMeshComponent;

/**
 * One of a Cataclysm boss room's four round pillars: cover that breaks. Issue #3037, slice S4, P4 of
 * `docs/Proposal_Psyker_Boss_Fight.md`: "Put a pillar between yourself and the Psyker: the block stops on geometry.
 * Each pillar breaks after three blocks".
 *
 * THE FLOOR RAISES FOUR OF THESE, on `FCataclysmFloorPlan::PillarSpots`, in every round boss room
 * (`ACataclysmDungeonFloor::Build`). Only a Psyker's Hurled Ruin block that stops on one counts as a block, so the
 * pillars in War's and Death's rooms never break. The coordinating session's judgement, 2026-12-04.
 *
 * THREE THINGS MAKE IT SOLID, as they do an obstacle a rule raises (`ACataclysmFloorObstacle`):
 *
 * - ITS OWN ROUND MESH, 128 sides like the room's wall (`CataclysmRoundMesh::AddCylinder`), whose triangles are its
 *   collision, `BlockAll`: a character's capsule stops on it, and so does a shot's Visibility trace.
 * - A NAVIGATION MODIFIER OF NavArea_Null over its cell, so every path goes round it. The mesh itself does not affect
 *   navigation, which would put walkable polygons on its top (the floor obstacle's measurement, 2026-10-02).
 * - ITS CELL IS SOLID IN THE FLOOR'S PLAN, as the generator made it, until it breaks.
 *
 * BREAKING takes all three away: the actor is destroyed, which removes its collision and its navigation modifier, and
 * the floor opens its cell (`ACataclysmDungeonFloor::OpenPillarCell`).
 */
UCLASS()
class CATACLYSM_API ACataclysmBreakablePillar : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmBreakablePillar();

	/**
	 * A pillar standing on `Cell` of `Floor`, drawn with `Material` (the floor's walls'), or null with no world. The
	 * cell must already be Solid in the plan: the generator makes every pillar spot Solid.
	 */
	static ACataclysmBreakablePillar* Raise(UWorld* World, ACataclysmDungeonFloor& Floor, FIntPoint Cell,
											UMaterialInterface* Material);

	/**
	 * One block has stopped on it. It darkens a step, and breaks on its `BlocksToBreak`th: the block that breaks it was
	 * still stopped by it, so a pillar always stops that many.
	 *
	 * @return true when this block broke it. False for a pillar already broken, which counts nothing more.
	 */
	bool TakeABlock();

	/**
	 * The line it says as a block stops on it: its name and where it stands, and the blocks it has left, or that the
	 * block broke it. Said by `TakeABlock`, whatever stopped on it, a Psychic Nova it sheltered the player from or a
	 * Hurled Ruin. The coordinating session's ruling, 2026-12-05: the owner's sixth fight could not say which pillar
	 * was worn or how much cover was left. PUBLIC FOR TESTS.
	 */
	static FString BlockLine(const AActor* Pillar, int32 BlocksTaken, bool bBroke);

	/** How many blocks have stopped on it. */
	int32 BlocksTaken() const { return Blocks; }

	/** Broken: the block that broke it has been counted and the actor is being destroyed. */
	bool IsBroken() const { return bBroken; }

	/** The plan cell it stands on. */
	FIntPoint StandsOn() const { return Cell; }

	/** What it draws and collides with. */
	UProceduralMeshComponent* Shape() const { return Drawn; }

	/** Its navigation modifier. */
	UNavModifierComponent* NavigationBlock() const { return NavBlock; }

	/** The pillar from an actor a shot stopped on, or null for anything else. */
	static ACataclysmBreakablePillar* From(AActor* Actor) { return Cast<ACataclysmBreakablePillar>(Actor); }

	/** The proposal's figure: "Each pillar breaks after three blocks". */
	static constexpr int32 BlocksToBreak = 3;

	/**
	 * The proposal's contributions row, "Ability level 4 (20): pillars break after two blocks, not three". READY FOR
	 * SLICE S4 AND NOT READ: the contributions are S4's, as Mirror Split's four bodies at ability level 3 are.
	 */
	static constexpr int32 BlocksToBreakAtAbilityLevelFour = 2;

	/**
	 * How bright it is drawn after one block and after two, as a share of a standing one: the tell that it is breaking.
	 * It keeps the walls' own stone and pattern, darker (`FCataclysmDungeonLooks::Darkened`). On a floor that wears no
	 * dungeon look, whose walls have no brightness to set, it is a share of white on the engine's basic shape material,
	 * as it was on every floor until 2026-12-21: 0.4 of white is lighter than the walls of every look, so a pillar
	 * about to break would have grown brighter. The steps are the coordinating session's judgement, 2026-12-04;
	 * provisional until the owner has seen it.
	 */
	static constexpr float BrightnessAfterOneBlock = 0.4f;
	static constexpr float BrightnessAfterTwoBlocks = 0.15f;

	/** The brightness its material was last set to, or a negative number while it has the walls' material. */
	float DrawnBrightness() const { return Brightness; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Drawn;

	UPROPERTY()
	TObjectPtr<UNavModifierComponent> NavBlock;

	/** The engine's basic shape material, loaded once: a struck pillar's on a floor that wears no dungeon look. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> CrackedMaterial;

	TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
	FIntPoint Cell = FIntPoint::ZeroValue;
	int32 Blocks = 0;
	bool bBroken = false;
	float Brightness = -1.0f;

	/** Draws it at `InBrightness` of the walls' own, or of white. See `BrightnessAfterOneBlock`. */
	void DarkenTo(float InBrightness);
};
