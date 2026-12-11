// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "CataclysmHeadstoneCharacter.generated.h"

class UFXSystemComponent;
class UNavModifierComponent;
class UPointLightComponent;

/**
 * One of the 24 headstones in the Death Cataclysm's graveyard arena. `docs/Proposal_Death_Cataclysm_Boss.md`, slice 2.
 *
 * A FLOOR SOURCE, as the Psyker's Soul Anchor is: no brain, no archetype row, and it never moves, so Necrotic Ground
 * never regenerates it (`ACataclysmDungeonGameMode::CreatureCannotMove`). The dungeon game mode places all 24 and
 * decides which become active (`FCataclysmGraveyardHeadstones`); this class only holds whether it is active.
 *
 * INACTIVE: it cannot be hurt (`bCannotBeHurt`) and it is nobody's target, so no search finds it, no blow lands on it
 * and a click passes through it. ACTIVE: both are off, and the game mode gives it its health. A broken headstone is
 * destroyed by the game mode and is never active again.
 *
 * IT TURNS PATHS ASIDE. A creature's capsule blocks walkers but does not cut the navigation mesh, so it carries a
 * navigation modifier of the null area, as `ACataclysmBreakablePillar` does. The coordinating session's ruling,
 * 2026-12-10.
 *
 * ITS SIZE: 1 m wide and 1.5 m tall, the proposal's figures; its stand-in body is the engine's cube, 30 cm deep, its
 * wide face towards the bier along the yard's long axis. The depth and the facing are this slice's judgement.
 *
 * ITS LOOK, the owner's picks of 2026-12-11 (`DressAs`): one of HauntedVillage's six tombs, chosen by its place in
 * `FCataclysmGraveyardHeadstones::Places`, at its made size and facing the bier; Sevarog's `P_Ult_GreenFlames` on the
 * top of that tomb's own bounds; and a green point light in front of its face. The flame burns and the light is on only
 * while it is active, which is what makes an active headstone look different. The capsule and the navigation block
 * are unchanged, so the tomb is drawn and does not collide. Without the pack the cube stays and no flame is attached;
 * the light is the engine's, so it is there either way.
 */
UCLASS()
class CATACLYSM_API ACataclysmHeadstoneCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()

public:
	ACataclysmHeadstoneCharacter();

	/** The proposal's size. Its capsule is a cylinder this wide and this tall. */
	static constexpr float WidthCm = 100.0f;
	static constexpr float HeightCm = 150.0f;

	/** The stand-in stone's depth, a judgement: the proposal gives only its width and height. */
	static constexpr float DepthCm = 30.0f;

	/** Nobody's target while inactive. See the class comment. */
	virtual bool IsNeverATarget() const override { return !bActive || Super::IsNeverATarget(); }

	/** Whether it has been made active and can be hurt. */
	bool IsActive() const { return bActive; }

	/** Makes it active or inactive: whether it can be hurt and whether it is a target go with it. */
	void SetActive(bool bNowActive);

	/** What keeps it off the navigation mesh. Read by tests. */
	UNavModifierComponent* NavigationBlock() const { return NavBlock; }

	/** The six tombs, HauntedVillage's `SM_Tomb_01` to `07` (there is no `05`). */
	static constexpr int32 TombCount = 6;
	static const TCHAR* const TombMeshPaths[TombCount];
	/** Its flame, at its made size. */
	static const TCHAR* const FlamePath;

	/** The face light: the choice window's light, accepted by the owner. */
	static const FLinearColor FaceLightColour;
	static constexpr float FaceLightCandela = 40.0f;
	static constexpr float FaceLightRadiusCm = 250.0f;
	/** How far in front of the face, and how high above the ground, the light stands. */
	static constexpr float FaceLightOutCm = 70.0f;
	static constexpr float FaceLightUpCm = 80.0f;

	/** The tomb of the headstone at place `PlaceIndex`: by its place, so a test knows which tomb stands where. */
	static int32 TombFor(int32 PlaceIndex);

	/**
	 * Draws it as the tomb of place `PlaceIndex`, its face turned to `FaceYawDegrees` (0 faces plus X), and attaches its
	 * flame on the tomb's top, burning only if it is active. Called once, by the game mode, as it places it.
	 */
	void DressAs(int32 PlaceIndex, float FaceYawDegrees);

	/** The tomb it was dressed as, or -1. Read by tests. */
	int32 DressedAsTomb() const { return Tomb; }

	/** Its flame, or null without the pack; and its face light. Read by tests. */
	UFXSystemComponent* Flame() const { return FlameEffect; }
	UPointLightComponent* FaceLight() const { return Light; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Headstone")
	bool bActive = false;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Headstone")
	TObjectPtr<UNavModifierComponent> NavBlock;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Headstone")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Headstone")
	TObjectPtr<UFXSystemComponent> FlameEffect;

	int32 Tomb = -1;
};
