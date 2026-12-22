// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "CataclysmVoidNexusCharacter.generated.h"

/**
 * THE VOID NEXUS, THE VOID CATACLYSM'S BOSS. A Gatekeeper by class, as the other Cataclysm bosses are, so it keeps the
 * Gatekeeper's row of stats, its hit reactions and its clip player.
 *
 * SLICE 1, 2026-12-21: ITS BODY, AND NO ATTACK. It stands in the middle of its room (`ACataclysmDungeonFloor`, the
 * Nexus room), turns to face the player, never walks, and nothing can move it. It can be hurt and killed. The owner
 * accepted that much on 2026-12-21; its attacks wait for the owner's answers about them.
 *
 * ONLY A PRACTICE FIGHT RAISES IT TODAY (`Cataclysm.PracticeBoss Void <tier>`,
 * `ACataclysmDungeonGameMode::CataclysmBossClassHere`). A campaign can draw the Void from tier 4, and a campaign's boss
 * must be a fight, so there the Gatekeeper stands in its room until this creature has its attacks.
 */
UCLASS()
class CATACLYSM_API ACataclysmVoidNexusCharacter : public ACataclysmGatekeeperCharacter
{
	GENERATED_BODY()

public:
	ACataclysmVoidNexusCharacter();

	/** NONE YET, so no phase changes either (`PhaseHealthFractions` is empty). */
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override { return {}; }

	/** IT DOES NOTHING TO ANYBODY YET, its modifiers' own attacks included. */
	virtual bool TakesNoHostileAction() const override { return true; }

	/** "It stands in the middle and never walks": no knockback, pull or drag moves it either. */
	virtual bool NothingMovesIt() const override { return true; }

	/**
	 * AS FAR AS ITS ROOM AND FURTHER, SO ITS BRAIN TURNS IT AND NEVER ORDERS A WALK. A creature's brain walks it to a
	 * target out of its reach. The Psyker in the air answers the same way (`PsykerAirReachCm`).
	 */
	virtual float AttackReachCm() const override { return NexusReachCm; }
	virtual float RoamRadiusCm() const override { return 0.0f; }

	virtual bool ResolveBody(bool bIncludeAnimation = true) override;
	virtual FString NameInsteadOfItsRow() const override { return NexusName; }

	/** What the boss bar calls it. */
	static const TCHAR* NexusName;

	static constexpr float NexusReachCm = 10000.0f;

	// ----------------------------------------------------------------------
	// Its body: Prime Helix, the golem of the Paragon Minions pack
	// ----------------------------------------------------------------------

	static const TCHAR* NexusMeshPath;
	static const TCHAR* NexusAnimationFolder;

	/**
	 * THE MESH IS MADE ABOUT 480 cm TALL AND 648 cm WIDE, so it is drawn at 0.6 of that before its rarity grows it. On the
	 * Cataclysm Boss rung, 2.48832 times, it stands about 7.2 m tall, near the Gatekeeper's 7.7 m and the Psyker's 7.1 m,
	 * and 9.7 m across its spread arms. JUDGEMENT: larger, and the player behind it is hidden from the camera.
	 *
	 * THE SIZE IS WORKED OUT FROM THE MESH FILE'S OWN BOX (647.6 x 292.4 x 372.1 cm, whose height is 0.775 of a body's
	 * in two meshes that were measured in the editor). It has not been measured in the editor itself.
	 */
	static constexpr float NexusMeshScale = 0.6f;

	/** Half of 480 cm at `NexusMeshScale`. */
	static constexpr float NexusCapsuleHalfHeight = 144.0f;

	/**
	 * JUDGEMENT: 70 cm, which its rarity makes 1.74 m, the Psyker's. The mesh's box reaches 88 cm to its front and 194 cm
	 * to each side at this scale, but it holds the arms, and a capsule that wide would keep the player off a body that is
	 * not there.
	 */
	static constexpr float NexusCapsuleRadius = 70.0f;

	// ----------------------------------------------------------------------
	// Black and purple (the owner, 2026-12-21)
	// ----------------------------------------------------------------------

	/** One colour of its materials: the parameter's name in the pack, and what is written to it. */
	struct FTint
	{
		const TCHAR* Parameter;
		FLinearColor Colour;
	};

	/** Every colour written to its body. A material without one of the names ignores it. */
	static TArray<FTint> Tints();

	/** The brightness of its eye, which the pack ships at 1.0. */
	static const TCHAR* VisorBrightnessParameter;
	static constexpr float VisorBrightness = 0.4f;

private:
	/** Gives every material slot an instance of its own and writes `Tints` and the eye's brightness to it. */
	void WearItsColours();
};
