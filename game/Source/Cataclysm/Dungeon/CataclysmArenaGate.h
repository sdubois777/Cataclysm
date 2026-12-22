// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "GameFramework/Actor.h"
#include "CataclysmArenaGate.generated.h"

class ACataclysmDungeonFloor;
class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * One of the four iron gates in the War Cataclysm's colosseum wall (`docs/Proposal_War_Cataclysm_Boss.md`, "The room:
 * the arena"), slice W3: "The only things that stop his charge with a crash. Each holds two crashes." Shaped after the
 * Psyker room's stone pillar (`ACataclysmBreakablePillar`), the nearest thing built: it counts what strikes it and
 * shows the count.
 *
 * THE FLOOR RAISES FOUR, one on each gate of `FCataclysmColosseumShape`, only in the colosseum
 * (`ACataclysmDungeonFloor::Build`), and destroys them when it builds again.
 *
 * NOT AN OPENING AND NOT SOLID. A portcullis of iron bars standing `FromFaceCm` out from the wall's inner face, the
 * gate's width across and the wall's height tall, made with NO COLLISION: the wall behind it stops everything, so
 * walking, shots and the navigation mesh are what the wall makes them. Drawn in the walls' material.
 *
 * WHAT CRASHES IT: the Warlord's Shield Charge (slice L1b), which calls `TakeACrash` when its line ends on a gate that
 * `WillStopACharge`, and `ShowItWillStop` while that line is shown. NOT SAVED: a fight loaded mid-way has four whole
 * gates, as it has four whole pillars. A known gap, recorded in slices W3 and L1b.
 */
UCLASS()
class CATACLYSM_API ACataclysmArenaGate : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmArenaGate();

	/**
	 * Gate `Which` of the colosseum `Floor`, drawn with `Material` (the floor's walls'), or null with no world or for
	 * `None`. It stands on the wall's inner face at the gate's middle, at the wall's top, facing the centre: its own plus
	 * X points into the sand, and its bars hang from there to the floor.
	 */
	static ACataclysmArenaGate* Raise(UWorld* World, const ACataclysmDungeonFloor& Floor, ECataclysmArenaGate Which,
									  UMaterialInterface* Material);

	/**
	 * A charge has crashed into it. It counts the crash and shows it, while it has taken fewer than `CrashesToHold`.
	 *
	 * @return true when the crash was counted: the charge is stopped with a crash. False once it has taken
	 *         `CrashesToHold`, when it counts nothing more and stops no charge: it hangs broken.
	 */
	bool TakeACrash();

	/** Whether a charge whose line ends on it would crash into it: it has taken fewer than `CrashesToHold`. */
	bool WillStopACharge() const { return Crashes < CrashesToHold; }

	/**
	 * THE GLOW: "Where it ends on a gate that will stop him, the gate glows" (the proposal's row 2). On, it is drawn in
	 * `GlowColour`; off, it is drawn as its crashes show it again: in the walls' material with none, darkened with one or
	 * two. A gate that will stop no charge does not glow: `ShowItWillStop(true)` does nothing to it. Slice L1b.
	 */
	void ShowItWillStop(bool bShow);

	/** Whether it is glowing now. */
	bool IsShowingItWillStop() const { return bGlowing; }

	/** Whether it is drawn in the walls' material now: whole, and not glowing. */
	bool IsDrawnInTheWallsMaterial() const;

	/** The colour it was last painted with, or black while it has the walls' material. Read by tests. */
	FLinearColor DrawnColour() const { return Painted; }

	/**
	 * THE GLOW'S COLOUR: an amber brighter than white, so it reads as lit on the dark stone. A judgement of slice L1b,
	 * accepted by the coordinating session on 2026-12-12; provisional until the owner sees it.
	 */
	static constexpr float GlowRed = 2.0f;
	static constexpr float GlowGreen = 1.1f;
	static constexpr float GlowBlue = 0.2f;
	static FLinearColor GlowColour() { return FLinearColor(GlowRed, GlowGreen, GlowBlue, 1.0f); }

	/** The line it says as it takes a crash: which gate, and the crashes it has left. PUBLIC FOR TESTS. */
	static FString CrashLine(ECataclysmArenaGate Which, int32 CrashesTaken);

	/** Which gate it is. */
	ECataclysmArenaGate Which() const { return Gate; }

	/** How many crashes it has taken. */
	int32 CrashesTaken() const { return Crashes; }

	/** What it draws: its bars, with no collision. */
	UProceduralMeshComponent* Shape() const { return Drawn; }

	/** How far it leans into the sand from its top edge, in degrees: 0 whole, then the figures below. */
	float TiltDegrees() const { return Tilt; }

	/** The brightness its material was last set to, or a negative number while it has the walls' material. */
	float DrawnBrightness() const { return Brightness; }

	/** The proposal's figure: "Each holds two crashes". */
	static constexpr int32 CrashesToHold = 2;

	/**
	 * HOW IT SHOWS ITS CRASHES, "bent after one, hanging broken after two": it darkens, as the pillar does, and leans
	 * TOWARD THE CENTRE from its top edge, so its bottom swings into the sand where it can be seen. A gate leaning out
	 * would put its lower part inside the wall. It has no collision, so a gate hanging into the sand blocks nothing. The
	 * brightness steps are the pillar's own. Judgements of slice W3 and the coordinating session, 2026-12-11,
	 * PROVISIONAL UNTIL THE OWNER SEES IT.
	 */
	static constexpr float BrightnessAfterOneCrash = 0.4f;
	static constexpr float BrightnessAfterTwoCrashes = 0.15f;
	static constexpr float TiltAfterOneCrashDegrees = 8.0f;
	static constexpr float TiltAfterTwoCrashesDegrees = 25.0f;

	/**
	 * ITS BARS, in its own space: each `BarSizeCm` square, from `FromFaceCm` to `FromFaceCm` + `BarSizeCm` out from the
	 * wall's face, one every `BarSpacingCm` or a little less across the gate's width, from the floor to the wall's top;
	 * and two crossbars the whole width, `CrossbarDepthsCm` below the top. Judgements of slice W3.
	 */
	static constexpr float FromFaceCm = 5.0f;
	static constexpr float BarSizeCm = 10.0f;
	static constexpr float BarSpacingCm = 50.0f;
	static constexpr float UpperCrossbarDepthCm = 100.0f;
	static constexpr float LowerCrossbarDepthCm = 300.0f;

	/** How many upright bars a gate of `WidthCm` has: one every `BarSpacingCm` and one more, the outer two at its edges. */
	static int32 BarsFor(float WidthCm);

private:
	/** Leans it to `Degrees` and darkens it to `InBrightness`. */
	void ShowCrashes(float Degrees, float InBrightness);

	/** Draws it with the basic shape material in `Colour`: its glow, and its crashes where the walls wear no look. */
	void PaintWith(const FLinearColor& Colour);

	/**
	 * Draws it as its crashes left it, at `Brightness` of the walls' own stone, as a struck pillar is
	 * (`ACataclysmBreakablePillar::BrightnessAfterOneBlock`), or of white where the walls wear no dungeon look.
	 */
	void PaintItsCrashes();

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Drawn;

	/** The engine's basic shape material, loaded once, which `PaintWith` draws it with. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> CrashedMaterial;

	/** The walls' material it was raised with, which a whole gate goes back to when its glow ends. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> WallsMaterial;

	ECataclysmArenaGate Gate = ECataclysmArenaGate::None;
	FRotator Upright = FRotator::ZeroRotator;
	int32 Crashes = 0;
	float Tilt = 0.0f;
	float Brightness = -1.0f;
	bool bGlowing = false;
	FLinearColor Painted = FLinearColor::Black;
};
