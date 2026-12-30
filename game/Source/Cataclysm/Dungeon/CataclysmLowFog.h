// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmLowFog.generated.h"

class ACataclysmDungeonFloor;
class UProceduralMeshComponent;

/**
 * NECROTIC GROUND'S FOG: banks of it low over the whole floor, with bare floor between them. The project owner, 2026-12-26:
 * "Necrotic ground is making it impossible to see much of anything, needs to be pulled back a lot, and turned into an actual
 * fog effect I think."
 *
 * THREE LEVEL SHEETS BELOW THE KNEE, laid over the floor's cells once. The material makes the banks, where they are in the
 * world, and lets them drift; nothing here moves, and nothing follows the player. Whoever stands in it stands out of it from
 * the knee up, because the camera sees a body before the sheets behind it. EVERY EFFECT AND EVERY WARNING IS DRAWN OVER IT.
 *
 * WHY NOT THE ENGINE'S HEIGHT FOG, which it was until 2026-12-30: that thins out by a thousandth of its falloff a
 * centimetre, so at the figures it had it was half as thick only 5 m up, filled the whole 8 m to the camera and hid 70% of
 * everything, one flat colour.
 *
 * IT IS A PICTURE AND NO RULE: what the row does is the game mode's (`StepNecroticGround`), over the whole floor.
 */
UCLASS()
class CATACLYSM_API ACataclysmLowFog : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmLowFog();

	/** Lays the fog over the floor. Null without a floor. */
	static ACataclysmLowFog* Lay(AActor& Owner, const ACataclysmDungeonFloor& Floor);

	/** Gives it its look once that is loaded. Asked again on every beat until then; without a look it is not drawn. */
	void PutOnItsLook();

	UProceduralMeshComponent* Sheets() const { return Drawn; }

	/** Made by `tools/generate_death_modifier_grounds.py`. */
	static const TCHAR* const MaterialPath;

	/** How high each sheet lies over the floor. Judgements: over the ankle, half way up the shin, just below the knee. */
	static constexpr int32 SheetCount = 3;
	static constexpr float SheetHeightsCm[SheetCount] = {14.0f, 30.0f, 48.0f};

	/**
	 * The most that ONE sheet hides of what lies under it, where its bank is thickest; where all three are, they hide
	 * 1 - 0.85^3, which is 39%. In a drawing of it from the game's camera, 11% of the picture is hidden on the average and
	 * 34% at the thickest place. Judgements, made on that drawing.
	 */
	static constexpr float MostEachHides = 0.15f;
	/** How bright it is: about three times the floor's own light, so that it is seen as fog and not as a shadow. */
	static constexpr float Bright = 0.22f;

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Drawn;
};
