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
 * CataclysmNexusRoom`). Step 6 of the Void plan the owner approved on 2026-12-21.
 *
 * LIT, IT IS THE SAFE PLACE: the Nexus draws nobody who stands on it and its Devour hits nobody there (`IsSafe`). Every
 * seal is lit until the Nexus puts it out, which it does to the one a Devour is survived on, for 90 seconds. DARK, it is
 * floor. The Nexus alone says which a seal is and when it warns (`ACataclysmVoidNexusCharacter`); this only draws it.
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

	/** The seal of `World` whose disc holds `Where`, its height left out, or null when it is on none. Lit or dark. */
	static ACataclysmNexusSeal* Under(const UWorld* World, const FVector& Where);

	/** Whether `Where` is on a lit seal of `World`. */
	static bool IsSafe(const UWorld* World, const FVector& Where);

	/** Of `Seals`, the one whose middle is nearest to `Where`, or null when there are none. */
	static ACataclysmNexusSeal* Nearest(const TArray<ACataclysmNexusSeal*>& Seals, const FVector& Where);

	/** Every seal of `World`, in order. */
	static TArray<ACataclysmNexusSeal*> AllIn(const UWorld* World);

	/** Which seal it is, 0 to 4: 0 along plus X, the top of the screen, and the rest in turn towards plus Y. */
	int32 Which() const { return Index; }

	/** What a lit seal says of the Devour to come. */
	enum class EWarning : uint8
	{
		/** None is coming. */
		None,
		/** One is: the disc flashes. */
		Flashing,
		/** It is dragging everything in: the disc is at its brightest. */
		Bright,
	};

	/** Lights it or puts it out. A dark one does not warn. */
	void SetLit(bool bNowLit);
	bool IsLit() const { return bLit; }

	/** Draws the warning from now on. */
	void Warn(EWarning Now);
	EWarning Warning() const { return bLit ? Warns : EWarning::None; }

	virtual void Tick(float DeltaSeconds) override;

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

	/**
	 * HOW IT WARNS: its disc swells to `BrightOpacity` and back `FlashesPerSecond` times a second, and then stays there
	 * while a Devour drags. JUDGEMENT: two a second, under the three a second that WCAG 2.2 allows, for people whose
	 * seizures flashing light sets off (success criterion 2.3.1).
	 */
	static constexpr float BrightOpacity = 0.9f;
	static constexpr float FlashesPerSecond = 2.0f;

	/** How opaque the disc of a flashing seal is, this many seconds after it began. */
	static float FlashAt(float Seconds);

	/** A DARK SEAL IS ITS LINES, this faint, and no disc: where it will be lit again, and not a place to stand. */
	static constexpr float DarkLinesOpacity = 0.12f;
	static constexpr float RimWidthCm = 30.0f;
	static constexpr float RingRadiusCm = 200.0f;
	static constexpr float RingWidthCm = 15.0f;
	static constexpr float MiddleRadiusCm = 50.0f;

	/** How high above the floor it is drawn: clear of the floor's top, and under every attack's marker. */
	static constexpr float DrawnHeightCm = 1.0f;

	/** The sort priority of what is drawn on this room's floor: below the markers' 0, so a marker is drawn over it. */
	static constexpr int32 DrawnBeforeMarkers = -1;

private:
	/** Draws it as it is: lit or dark, and warning or not. */
	void Draw();

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Drawn;

	/** The telegraph markers' material. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;

	int32 Index = 0;
	bool bLit = true;
	EWarning Warns = EWarning::None;

	/** How long it has been flashing. */
	float FlashedFor = 0.0f;
};
