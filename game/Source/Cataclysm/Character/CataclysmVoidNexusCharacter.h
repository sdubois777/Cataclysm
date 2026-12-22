// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmVoidNexusFight.h"
#include "CataclysmVoidNexusCharacter.generated.h"

class ACataclysmGroundZone;
class ACataclysmProjectile;
class ACataclysmTelegraphMarker;
class UAnimSequence;
struct FCataclysmOneCastsSweeps;

/**
 * THE VOID NEXUS, THE VOID CATACLYSM'S BOSS. A Gatekeeper by class, as the other Cataclysm bosses are, so it keeps the
 * Gatekeeper's row of stats, its hit reactions and its clip player.
 *
 * IT STANDS IN THE MIDDLE OF ITS ROOM (`ACataclysmDungeonFloor`, the Nexus room), turns to face the player, never walks,
 * and nothing can move it. From the player's first action it pulls the player towards it, and it has three attacks, each
 * marked on the floor first: Smash near it, the Black Shot further away, and Erase, which leaves a slice of the room
 * burning. Below a quarter of its health it roars and Erase marks two slices. The figures and their reasons are
 * `FCataclysmVoidNexusFight`'s. Its Devour and its voidlings are not built yet.
 *
 * ONLY A PRACTICE FIGHT RAISES IT TODAY (`Cataclysm.PracticeBoss Void <tier>`,
 * `ACataclysmDungeonGameMode::CataclysmBossClassHere`). A campaign can draw the Void from tier 4, and there the
 * Gatekeeper stands in its room until this fight is whole.
 */
UCLASS()
class CATACLYSM_API ACataclysmVoidNexusCharacter : public ACataclysmGatekeeperCharacter
{
	GENERATED_BODY()

public:
	ACataclysmVoidNexusCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// ----------------------------------------------------------------------
	// Its attacks. Its brain chooses the first of the three it can use, one at a time, so no two are marked at once.
	// ----------------------------------------------------------------------

	enum : int32
	{
		/** First, so it is chosen whenever it is due (`IsEraseDue`), and held back by its phase whenever it is not. */
		EraseAbility = 0,
		/** Within 6 m of it. */
		SmashAbility = 1,
		/** Beyond that. */
		BlackShotAbility = 2,
	};
	static constexpr int32 AttackCount = 3;

	/** A phase no fight reaches: an ability held back has it (the Death boss's `PhaseNeverReached`). */
	static constexpr int32 PhaseNeverReached = 1000;

	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual float DesignedSecondsBetweenAttacks() const override { return FCataclysmVoidNexusFight::SecondsBetweenAttacks; }
	virtual float PhaseChangeLengthSeconds() const override { return FCataclysmVoidNexusFight::RoarSeconds; }

	/** Whether an Erase has fallen due that it has not begun. */
	bool IsEraseDue() const;

	/** Whether an Erase marks two wedges now: it is past the last of its health's marks. */
	bool ErasesTwice() const { return CurrentPhase() > PhaseHealthFractions.Num(); }

	/** The wedges burning now. */
	TArray<ACataclysmGroundZone*> BurningWedges() const;

	/** The markers it has drawn itself for the attack it is winding up: Erase's and the Black Shot's. Read by tests. */
	const TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>>& Markers() const { return AttackMarkers; }

	/** The last Black Shot it fired. Read by tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<ACataclysmProjectile> LastBlackShot;

	/** How many Smashes have landed, which decides whether the next goes all the way round. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 SmashesLanded = 0;

	/** When its fight began, in world seconds: the player's first action. Below nought until then. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float FightBeganAt = -1.0f;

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

	/** Each attack's clip in that folder, by the attack's index: chosen from what the pack's effects beside each are. */
	static const TCHAR* const AttackClipNames[AttackCount];

	/**
	 * How far into each of those clips the blow is, in seconds. GUESSES: `tools/measure_prime_helix_clips.py` measures
	 * them in the editor and has not been run.
	 */
	static const float AttackClipStrikeSeconds[AttackCount];

	/** The clip of its phase change, a roar. */
	static const TCHAR* RoarClipName;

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

protected:
	/** Starts the clip of the attack it is winding up once what is left of the warning is the clip's way to its blow. */
	virtual void StartPendingWindUpClip() override;

	virtual bool LogsItsClipsAndBlows() const override { return true; }

private:
	/** Gives every material slot an instance of its own and writes `Tints` and the eye's brightness to it. */
	void WearItsColours();

	/** The floor under its middle: every wedge's point, every Smash's centre and every Black Shot's start. */
	FVector FloorBelowIt() const;

	/** Moves every living player towards it by one frame of the pull, but one standing on a seal. */
	void PullThePlayer(float DeltaSeconds);

	void LandTheSmash(const FVector& AimedAt);
	void FireTheBlackShot(const FVector& AimedAt);

	/** Sets each wedge the last Erase marked alight. */
	void LayTheWedges(const FVector& AimedAt);

	void DismissItsMarkers();

	/** Everything it has drawn or left on the floor goes: it is dead or gone. */
	void ClearTheFloorOfItsAttacks();

	/** Its attacks' clips, by the attack's index. Empty where the art is absent. */
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> AttackClips;

	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> AttackMarkers;
	TArray<TWeakObjectPtr<ACataclysmGroundZone>> Wedges;

	/** Whom its wedges have burned and when, so a body in two of them burns once a second and not twice. */
	TSharedPtr<FCataclysmOneCastsSweeps> WedgesBurn;

	/** How many of the Erases fallen due (`FCataclysmVoidNexusFight::ErasesDueBy`) it has begun or let go by. */
	int32 ErasesBegun = 0;

	/** Whether the Erase being marked has two wedges, held from the warning to the blow so a roar between adds none. */
	bool bErasingTwice = false;
};
