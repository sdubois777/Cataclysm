// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmNexusSeal.generated.h"

class ACataclysmDungeonFloor;
class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * One of the five round seals drawn on the floor at the edge of the Void Nexus's room (`ECataclysmFloorLayout::
 * CataclysmNexusRoom`). Step 6 of the Void plan the owner approved on 2026-12-21: the player survives the Nexus's
 * Devour by standing on a lit seal. THE NEXUS HAS NO DEVOUR YET, so every seal is lit; what one does today is stop the
 * Nexus's pull on whoever stands on it (`Under`).
 *
 * THE FLOOR RAISES FIVE, each at `ACataclysmDungeonFloor::NexusSealMiddle`, only in the Nexus room
 * (`ACataclysmDungeonFloor::Build`), and destroys them when it builds again, as it does the colosseum's gates.
 *
 * DRAWN AND NOTHING ELSE: flat on the floor, with no collision and no part in navigation, so walking, shots and the
 * navigation mesh are what the floor makes them. Drawn nearly white with the telegraph markers' unlit material, so it is
 * as bright on the black floor whatever the light is. NOT IN THE VOID'S PURPLE, because the floor the Nexus's Erase leaves
 * burning is, and the one is safe where the other hurts. An attack's marker is red with a near-black rim, so a seal does
 * not read as one either; and a seal is drawn before them, so a marker laid over a seal is drawn on top of it
 * (`DrawnBeforeMarkers`).
 */
UCLASS()
class CATACLYSM_API ACataclysmNexusSeal : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmNexusSeal();

	/** Seal `Which` of `Floor`, 0 to `ACataclysmDungeonFloor::NexusSealCount` - 1, or null with no world. */
	static ACataclysmNexusSeal* Raise(UWorld* World, const ACataclysmDungeonFloor& Floor, int32 Which);

	/** The seal of `World` whose disc holds `Where`, its height left out, or null when it is on none. */
	static ACataclysmNexusSeal* Under(const UWorld* World, const FVector& Where);

	/** Which seal it is, 0 to 4: 0 along plus X, the top of the screen, and the rest in turn towards plus Y. */
	int32 Which() const { return Index; }

	/** What it draws: `GlowSection` and `LinesSection`, neither with collision. */
	UProceduralMeshComponent* Shape() const { return Drawn; }

	/** A lit seal's colour, as hex: white with a trace of the Void's violet. A judgement, not yet looked at. */
	static const TCHAR* const LitColourHex;

	/**
	 * ITS SIZE: 6 m across, so a player who reaches it has a body's length to spare on every side, and it is not mistaken
	 * for one spot. A judgement, first written for the owner in the fight's page of 2026-12-21.
	 */
	static constexpr float RadiusCm = 300.0f;

	/**
	 * HOW IT IS DRAWN: the whole disc faintly, so it reads as lit ground, and over it at full strength a rim whose outer
	 * edge is the seal's, a thinner ring inside it and a small disc in the middle. Judgements of this branch.
	 */
	static constexpr int32 GlowSection = 0;
	static constexpr int32 LinesSection = 1;
	static constexpr float GlowOpacity = 0.25f;
	static constexpr float RimWidthCm = 30.0f;
	static constexpr float RingRadiusCm = 200.0f;
	static constexpr float RingWidthCm = 15.0f;
	static constexpr float MiddleRadiusCm = 50.0f;

	/** How high above the floor it is drawn: clear of the floor's top, and under every attack's marker. */
	static constexpr float DrawnHeightCm = 1.0f;

	/** The sort priority of what is drawn on this room's floor: below the markers' 0, so a marker is drawn over it. */
	static constexpr int32 DrawnBeforeMarkers = -1;

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Drawn;

	/** The telegraph markers' material. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;

	int32 Index = 0;
};
