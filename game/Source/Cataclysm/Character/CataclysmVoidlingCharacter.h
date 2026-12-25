// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmVoidlingCharacter.generated.h"

/**
 * The Voidling: the Void's second creature of its own, a small fast thing that clings to the player. Step 5b of the Void
 * plan, which the project owner approved on 2026-12-21 ("a small voidling"): "Runs at you and attaches, as the Void
 * Parasite floor modifier already does".
 *
 * WHAT IT DOES:
 * - **It runs at the player and clings, while it can hold on there.** Within 1.5 m of the player, on a beat, it is gone and
 *   the player carries one more voidling. Each that clings takes 6% of the player's damage, resistances and movement speed.
 *   Standing in a light zone takes all of them off. It pays nothing for clinging: it did not die.
 * - **Gnaw** (Basic): a quick swipe at 1.32 m, one target, unmarked. At the player while five cling, or while the player
 *   stands in a light, and at the player's minions. The project owner, 2026-12-25: "I think if you have 5 stacks they
 *   should stop jumping on you and just go to attacking."
 *
 * WHAT STOPS IT CLINGING (`MayClingTo`): killing it first; a stun, a freeze or a knockdown, for as long as that lasts;
 * fear, while it flees; being the player's own (a thrall fights for the player); climbing out of a seal of the Void
 * Nexus's room, until it stands; and a blow it has begun, until that lands.
 *
 * THE CLINGING IS NOT HERE. The dungeon game mode does it on its beat for every voidling that stands, wherever it came
 * from (`ACataclysmDungeonGameMode::StepVoidParasite`), because the count of those that cling is the player's and not any
 * one creature's. WHERE THEY COME FROM: a Void floor's own groups, three together (`FCataclysmFloorPopulator::
 * PackKindsFor`); a kill on a floor with Void Parasite (`NoteDeathForVoidParasite`); and the Void Nexus's Devour, out of
 * its room's dark seals (`ACataclysmVoidNexusCharacter::RaiseTheVoidlings`).
 *
 * EVERY FIGURE IS THE IMP'S, by the ruling of 2026-09-25: until 2026-12-21 a voidling WAS an Imp with a mark on it, and
 * only Void Parasite made any. `ARCHETYPES["Voidling"]` and `ABILITIES["Voidling"]` in the simulation hold them, and
 * `tools/tests/test_the_voidling_matches_the_model.py` holds the two together.
 *
 * ITS BODY is the melee lane minion of the owned Paragon Minions pack in its Dusk colours, which nothing else wears,
 * worn at 0.7 of its size so that it reads as smaller than the Imp, which wears the same pack's Dawn body at full size.
 */
UCLASS()
class CATACLYSM_API ACataclysmVoidlingCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmVoidlingCharacter();

	virtual void BeginPlay() override;
	virtual void AttackTarget(AActor* Target) override;
	virtual void HandleDeath() override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual float RoamRadiusCm() const override { return VoidlingRoamRadiusCm; }

	/**
	 * Whether it clings to `Player` now: it stands and is not climbing out of the ground any more, so a player on the seal
	 * it comes out of has that long to go; it is the player's enemy, nothing stops it acting, it is not fleeing, no blow of
	 * its own is waiting to land, and it is within `UCataclysmDungeonModifierEffects::VoidParasiteAttachCm` of the player,
	 * measured flat. WHETHER THERE IS ROOM ON THE PLAYER is the dungeon's to say (`StepVoidParasite`). The
	 * coordinating session ruled the stun and the player's own on 2026-12-21; the fear is the writing session's judgement,
	 * because every other thing a creature does to the player stops for both (`UCataclysmFear::FleeSourceOf`).
	 */
	bool MayClingTo(const AActor* Player) const;

#if !UE_BUILD_SHIPPING
	/**
	 * FOR THE BODY FILM ONLY (`CataclysmBodyFilm.cpp`), which sets it: no voidling clings, so that one can be seen striking
	 * and twenty stay to be measured. A shipping build does not have it.
	 */
	static bool bNoneClings;
#endif

	// ---- Its figures, the model's; the archetype row `Voidling` sets its health and damage -----------------------------

	static constexpr float DesignedAttackIntervalSeconds = 0.9f;
	static constexpr float DesignedResistancePercent = 0.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 25.0f;
	static constexpr float DesignedEnergyShieldFraction = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 650.0f;
	static constexpr float DesignedTurnRateDegreesPerSecond = 480.0f;

	/** The model's `ATTACK_REACH["Voidling"]` and the Gnaw's radius, 1.32 m, the Imp's. */
	static constexpr float DesignedMeleeReachCm = 132.0f;

	static constexpr float VoidlingNoticeRadiusCm = 1000.0f;
	static constexpr float VoidlingRoamRadiusCm = 600.0f;

	// ---- Its body ------------------------------------------------------------------------------------------------------

	/**
	 * HOW LARGE THE BODY IS WORN, A JUDGEMENT: 0.7 of the 171.5 cm it was authored at, so it stands 120 cm. Below 0.68 the
	 * walk would need a rate above the ceiling every creature clamps to, and its feet would slide.
	 */
	static constexpr float VoidlingMeshScale = 0.7f;

	/**
	 * Half the height of the IMP'S mesh, 87.95 cm, at that size. This one was measured afterwards and is 4.4 cm shorter, so
	 * the capsule is 3 cm taller than the body. The feet are on the capsule's bottom all the same.
	 */
	static constexpr float VoidlingCapsuleHalfHeight = 87.95f * VoidlingMeshScale;

	/** The model's body radius, 0.30 m, the Imp's. The Imp's shoulders, 63.5 cm across, would be 44.5 cm at this size. */
	static constexpr float VoidlingCapsuleRadius = 30.0f;

	/** `NonCombat_JogFwd_B`'s own ground speed at the size it was authored, the Imp's measurement of 2026-08-20. */
	static constexpr float VoidlingAuthoredJogSpeedCmPerSecond = 382.6f;

	static_assert(DesignedWalkSpeedCmPerSecond / (VoidlingAuthoredJogSpeedCmPerSecond * VoidlingMeshScale) <= MaximumPlayRate,
				  "The Voidling's walk needs a play rate above the ceiling, so its feet would slide: its body is worn too "
				  "small for its speed, or its speed rose.");

	static const TCHAR* BodyMeshPathInUse;
	static const TCHAR* AnimationFolderPath;

	// ---- The body made for it alone, worn in play ----------------------------------------------------------------------

	/**
	 * THE BODIES MADE BY `tools/models/`, all of one shape with their eyes, teeth and tentacles set differently, on a
	 * skeleton of their own. The owner asked for bodies of our own on 2026-12-22. It is worn while
	 * `Cataclysm.OwnBodies` is 1, as it is in play; at 0 a Voidling wears the art pack's. Nothing in their files comes from an art pack.
	 */
	static const TArray<const TCHAR*>& OwnBodyMeshPaths();

	/** The movements of that skeleton, all worked out by `tools/models/voidling_rig.py`. */
	static const TCHAR* OwnAnimationFolderPath;

	/** One of those movements by its name there, such as `Run`; null where its files are not installed. */
	static UAnimSequence* LoadOwnClip(const TCHAR* Name);

	/** Where that movement lies. */
	static FString OwnClipPath(const TCHAR* Name);

	/**
	 * How fast its own run carries it at the size it was made: `RUN_SPEED` there, which is its designed speed over its size,
	 * so the run plays at its own pace and the hands and feet stand still on the floor.
	 */
	static constexpr float OwnRunSpeedCmPerSecond = DesignedWalkSpeedCmPerSecond / VoidlingMeshScale;

	/** How long a change between two of its own movements takes. A JUDGEMENT. */
	static constexpr float OwnBlendSeconds = 0.14f;

	/** Moved over the floor faster than this without walking, it is being dragged, in cm a second. A JUDGEMENT. */
	static constexpr float DraggedAtCmPerSecond = 60.0f;

	/** Which of its own bodies the `Number`th Voidling wears: each in turn. */
	static int32 OwnBodyFor(int32 Number);

	/** Whether Voidlings made from now on wear a body of their own: `Cataclysm.OwnBodies`. */
	static bool WearsItsOwnBody();

	/** Names one of its own bodies before `BeginPlay` dresses it. False, and nothing changes, when its file is not here. */
	bool ChooseItsOwnBody(int32 Which);

	/** Whether it wears a body of its own now, with that body's movements. */
	bool IsInItsOwnBody() const { return bInItsOwnBody; }

protected:
	virtual void StepItsOwnRules() override;
	virtual void LoadItsOtherClips() override;
	/** In its own body: on its back while knocked down, swaying while stunned, scraping while dragged, fleeing while afraid. */
	virtual UAnimSequence* LoopInsteadOf(UAnimSequence* Usual) const override;

private:
	bool bInItsOwnBody = false;

	/** The climb out of the ground was begun, so the clip of it is not begun again. */
	bool bClimbShown = false;

	bool bDragged = false;
	FVector WasAt = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ClimbClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StunnedClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> DownClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> DraggedClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AfraidClip;
};
