// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmVoidNexusFight.h"
#include "Character/CataclysmVoidNexusLooks.h"
#include "Character/CataclysmVoidNexusMoves.h"
#include "CataclysmVoidNexusCharacter.generated.h"

class ACataclysmGroundZone;
class ACataclysmNexusSeal;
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
 * burning. Every 30 seconds it Devours: it drags everything in, and whoever is on no lit seal (`ACataclysmNexusSeal`) is
 * hit. It roars at 60% of its health and at a quarter, and from the second Erase marks two slices. The figures and their
 * reasons are `FCataclysmVoidNexusFight`'s.
 *
 * FROM 60% OF ITS HEALTH A VOIDLING CLIMBS OUT OF EACH DARK SEAL when a Devour has hit, and runs at the player. It clings,
 * as on any Void floor (`ACataclysmDungeonGameMode::StepVoidParasite`), until the player steps on a lit seal. When the
 * Nexus dies its voidlings die with it, those that cling come off, and none of them pays anything.
 *
 * IT IS THE BOSS OF THE VOID'S ARENA (`ACataclysmDungeonGameMode::CataclysmBossClassFor`), in a campaign and in a practice
 * fight (`Cataclysm.PracticeBoss Void <tier>`).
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
	/** Its Black Shot, over the floor below its middle. */
	virtual FVector ShotLeavesFrom(const FVector& AimedAt) const override;
	virtual float DesignedSecondsBetweenAttacks() const override { return FCataclysmVoidNexusFight::SecondsBetweenAttacks; }
	virtual float PhaseChangeLengthSeconds() const override { return FCataclysmVoidNexusFight::RoarSeconds; }
	/** Its own roar is played from its beginning; the golem's from where that body has landed. */
	virtual float PhaseChangeClipBeginsAtSeconds() const override { return bWearsItsOwnBody ? 0.0f : RoarClipBeginsAtSeconds; }

	/** Its looks stand under a name of its own: by its row in the creature table it is a Gatekeeper. */
	virtual FName EffectsRow() const override { return FCataclysmVoidNexusLooks::Owner; }

	/**
	 * Whether it wears the body made for it (`FCataclysmVoidNexusMoves`), which it does wherever that body's files are. Then every attack has a
	 * movement of its own, as long as its warning. Else it wears the bought golem, as it did before it had one.
	 */
	bool WearsItsOwnBody() const { return bWearsItsOwnBody; }

	/** The movement of its own body it plays for the attack at this place in `EnemyAbilities()`: every third Smash has another. */
	const FCataclysmVoidNexusMoves::FMove& OwnMoveOf(int32 Ability) const;

	/** One of its own body's movements, or null where it wears the golem or the clip is not there. */
	UAnimSequence* OwnClip(const FCataclysmVoidNexusMoves::FMove& Move) const;

	/** What it holds of its looks. Read by tests. */
	const FCataclysmVoidNexusLooksHeld& LooksHeld() const { return Looks; }

	/** How long its fight has run, in seconds, before a load and since; below nought until the player's first action. */
	float FightSeconds() const;

	/** What a save keeps of its fight: its seconds, below nought before it begins, and the dark seals, the longest dark first. */
	void FightToSave(float& OutSeconds, TArray<int32>& OutDarkSeals) const;

	/**
	 * Puts a saved fight back: the dark seals at once, and the clock from the player's first action on, from
	 * `FCataclysmVoidNexusFight::ResumeAt`. Its wedges, its marks and its shots are not saved, and an Erase that was due or
	 * marked is let go by. Nothing when `Seconds` is below nought: no fight had begun.
	 */
	void GoOnFromASave(float Seconds, const TArray<int32>& Dark);

	/** Whether an Erase has fallen due that it has not begun. */
	bool IsEraseDue() const;

	/** Whether an Erase marks two wedges now: it is past the last of its health's marks. */
	bool ErasesTwice() const { return CurrentPhase() > PhaseHealthFractions.Num(); }

	/** Whether a Devour raises voidlings now: it is past the first of its health's marks. */
	bool RaisesVoidlings() const { return CurrentPhase() > 1; }

	/** The wedges burning now. */
	TArray<ACataclysmGroundZone*> BurningWedges() const;

	/** The markers it has drawn itself for the attack it is winding up: Erase's and the Black Shot's. Read by tests. */
	const TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>>& Markers() const { return AttackMarkers; }

	// ----------------------------------------------------------------------
	// Its Devour, which its clock begins and not its brain
	// ----------------------------------------------------------------------

	/** What this moment of its fight is to Devour. Always `None` in a room with no seals, which leaves nowhere to stand. */
	FCataclysmVoidNexusFight::EDevour DevourNow() const;

	/** Seconds until its next Devour hits, or below nought when none will: what the boss bar counts down. */
	float SecondsToDevour() const;

	/** From shortly before Devour's warning to the end of its rest its brain begins nothing and turns to nobody. */
	virtual bool IsChannellingItsOwnAttack() const override
	{
		return DevourNow() != FCataclysmVoidNexusFight::EDevour::None;
	}

	/** Its room's lit seals: where a Devour is survived. None before its fight begins. */
	TArray<ACataclysmNexusSeal*> LitSeals() const;

	/** The mark of the Devour that is dragging, or null. Read by tests. */
	ACataclysmTelegraphMarker* DevourMark() const { return DevourMarker.Get(); }

	/** How many of its Devours have hit. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 DevoursLanded = 0;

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

	/** The whole of its 7.2 m and the seals round it, at the furthest the wheel reaches. The owner, 2026-12-23. */
	virtual float FightCameraDistanceCm() const override { return NexusCameraCm; }
	static constexpr float NexusCameraCm = 1200.0f;

	/** Why the black skin of its roar lies on its own body, among the body's layers (`UCataclysmBodyLayers`). */
	static const FName RoarsSkin;

	/**
	 * WHILE IT LIVES THE CAMERA LOOKS AT A POINT BETWEEN THE PLAYER AND IT, this far from the player at most and never more
	 * than this share of the way to it. Aimed at the player, the camera of 12 m cut it off above its eyes, and the eyes are
	 * half of its look (2027-01-01). The console number `Cataclysm.VoidNexus.CameraLooksTowardIt` at 0 leaves the camera on
	 * the player.
	 */
	static constexpr float CameraLooksTowardItCm = 250.0f;
	static constexpr float CameraLooksTowardItShare = 1.0f / 3.0f;

	/** What the boss bar calls it. */
	static const TCHAR* NexusName;

	static constexpr float NexusReachCm = 10000.0f;

	// ----------------------------------------------------------------------
	// Its body: Prime Helix, the golem of the Paragon Minions pack
	// ----------------------------------------------------------------------

	static const TCHAR* NexusMeshPath;
	static const TCHAR* NexusAnimationFolder;

	/** Each attack's clip in that folder, by the attack's index. */
	static const TCHAR* const AttackClipNames[AttackCount];

	/**
	 * How far into each of those clips the blow is, in seconds, read off where its hands are in what
	 * `tools/measure_prime_helix_clips.py` printed in the editor on 2026-12-21.
	 */
	static const float AttackClipStrikeSeconds[AttackCount];

	/** What Devour is, as gameplay tags: an area no step aside evades, and no blow of its fists, as the Death Soulfall. */
	static const TCHAR* DevourTags;

	/** Devour's clip, and how far into it its arms, held low before it, fly apart: measured as those above. */
	static const TCHAR* DevourClipName;
	static constexpr float DevourClipStrikeSeconds = 1.4f;

	/** The clip of its phase change, a roar. */
	static const TCHAR* RoarClipName;

	/**
	 * ITS ROAR BEGINS A THIRD OF A SECOND INTO THAT CLIP, where the body has landed. The clip is the golem's `Spawn`,
	 * and it begins in the air: its pelvis is 368 cm up where it stands at 133 (the body's own cm), 395 at 0.07 s, and
	 * down at 97, the lowest of its landing, at 0.33 s. The middle of its bones is 401 cm from where the body was made
	 * at 0.03 s and 78 at 0.33 s; from there to the clip's end it is 85 at most. PLAYED FROM ITS BEGINNING, as it was
	 * until 2026-12-30, a boss that stood on the floor was drawn 3.5 m over it on the roar's first frame and fell.
	 * Read from the clip's file that day; the clip check found it (`Cataclysm.ClipBody.`).
	 */
	static constexpr float RoarClipBeginsAtSeconds = 1.0f / 3.0f;

	/**
	 * THE MESH IS MADE 480 cm TALL AND 648 cm WIDE, so it is drawn at 0.6 of that before its rarity grows it. On the
	 * Cataclysm Boss rung, 2.48832 times, it stands about 7.2 m tall, near the Gatekeeper's 7.7 m and the Psyker's 7.1 m,
	 * and 9.7 m across its spread arms. JUDGEMENT: larger, and the player behind it is hidden from the camera.
	 *
	 * THE SIZE IS THE MESH'S OWN BOX AS THE EDITOR GIVES IT, 647.6 x 292.4 x 480.1 cm, printed on 2026-12-21 by
	 * `tools/measure_prime_helix_clips.py`.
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

	/** Every colour written to one of its materials, its torso's or another. One without one of the names ignores it. */
	static TArray<FTint> Tints(bool bTorso);

	/** The colour of the torso's own glowing lines, purple as the pack ships it: only the torso's material has it. */
	static const TCHAR* TorsoLinesParameter;

	/** The brightness of its eye, which the pack ships at 1.0: only the eye's material has it. */
	static const TCHAR* VisorBrightnessParameter;
	static constexpr float VisorBrightness = 0.4f;

	/**
	 * THE DARK LAYER OVER EVERY PART BUT ITS EYE, in the see-through material an Echo of the Past is drawn with
	 * (`GhostMaterialPath`). The first pictures of it, 2026-12-21, showed silver arms: the metal of its limbs is a fixed
	 * number in the pack's material, which no parameter reaches. A tenth of the light on the metal comes through the
	 * layer, and at the body's outline none. JUDGEMENT, both: worked out on those pictures and kept after the next.
	 */
	static const TCHAR* LayerColourHex;
	static constexpr float LayerOpacity = 0.9f;

protected:
	/** Starts the clip of the attack it is winding up once what is left of the warning is the clip's way to its blow. */
	virtual void StartPendingWindUpClip() override;

	/** Its roar, but not over the clip of a Devour that is dragging, which shows when that hits. */
	virtual void PlayPhaseChangeClip(float Seconds) override;

	virtual bool LogsItsClipsAndBlows() const override { return true; }

	/** Standing it breathes, and turning on the spot it steps round with its arms. Its own body only. */
	virtual bool ChooseItsLoop(bool bWalking, class UAnimSequence*& Loop, float& Rate) const override;

private:
	/** Puts on the body made for it and loads its movements. False, and nothing changed, where its files are not there. */
	bool WearItsOwnBody(bool bIncludeAnimation);

	/** What its looks need each frame: the threads of its pull, the teeth of its wedges, what a new phase grows, and the black skin of a roar. */
	void StepItsLooks(float DeltaSeconds);

	/** Plays one of its own body's movements once, at its own speed. */
	void PlayItsOwn(const FCataclysmVoidNexusMoves::FMove& Move);

	bool bWearsItsOwnBody = false;

	/** Its own body's movements, by name. Empty while it wears the golem. */
	UPROPERTY()
	TMap<FName, TObjectPtr<UAnimSequence>> OwnClips;

	/** Whether the black skin that covers its own body while it roars lies on it: a layer of its body's, by the name `RoarsSkin`. */
	bool bRoarSkinOn = false;

	FCataclysmVoidNexusLooksHeld Looks;

	/** How fast it turns, in degrees a second, evened out; and whether its loop is a turn, so that one once begun goes on until it nearly stands. */
	float TurnsNow = 0.0f;
	float FacedYaw = 0.0f;
	mutable bool bPlaysATurn = false;

	/** Gives every material slot an instance of its own with `Tints` and the eye's brightness, and lays the layer. */
	void WearItsColours();

	/** The floor under its middle: every wedge's point, every Smash's centre and every Black Shot's start. */
	FVector FloorBelowIt() const;

	/**
	 * One frame of its drawing things in: every living player at the pull's speed, or while a Devour drags every living
	 * body in the room at the drag's. Nobody who stands on a lit seal, and nobody immune to crowd control.
	 */
	void DrawThemIn(float DeltaSeconds);

	void LandTheSmash(const FVector& AimedAt);
	void FireTheBlackShot(const FVector& AimedAt);

	/** Which way each wedge of an Erase aimed there points, turned where that is what leaves a lit seal clear. */
	TArray<FVector> FacingsOfAnErase(const FVector& AimedAt) const;

	/** Sets each wedge the last Erase marked alight. */
	void LayTheWedges(const FVector& AimedAt);

	/** What its clock asks of Devour this frame: the seals' warning, the floor's mark, the clip, and the hit. */
	void StepDevour();

	/** Hits everything hostile that is on no lit seal, puts out the seal the player used, and raises its voidlings. */
	void LandTheDevour();

	/**
	 * One voidling out of the middle of each dark seal, climbing. JUDGEMENT: it climbs as the Death arena's Risen do, 1.5
	 * seconds, and that is its warning.
	 */
	void RaiseTheVoidlings();

	/** The voidlings that cling to a player on a lit seal come off. */
	void LetALitSealTakeThemOff();

	/** The camera stands back while it fights a living player in its room, and from a load on before its fight goes on. */
	void StepTheCamera();

	/** Each living player in its room is told to look toward it, every other one to look at themselves again. */
	void DrawTheCameraToIt(bool bFightIsOn);

	/** Whether a load put its fight back, until the player dies. */
	bool bGoesOnFromASave = false;

	/** The dungeon its room is a floor of, which raises voidlings and counts those that cling. Null in a room alone. */
	class ACataclysmDungeonGameMode* Dungeon() const;

	/** The roar it held back while an attack of its own was marked, in what is left of its phase change. */
	void PlayTheRoarItHeldBack();

	void DismissItsMarkers();

	/** Everything it has drawn or left on the floor goes, and every seal is lit again: it is dead or gone. */
	void ClearTheFloorOfItsAttacks();

	/** Its attacks' clips, by the attack's index. Empty where the art is absent. */
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> AttackClips;

	UPROPERTY()
	TObjectPtr<UAnimSequence> DevourClip;

	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> AttackMarkers;
	TArray<TWeakObjectPtr<ACataclysmGroundZone>> Wedges;

	/** Whom its wedges have burned and when, so a body in two of them burns once a second and not twice. */
	TSharedPtr<FCataclysmOneCastsSweeps> WedgesBurn;

	/** How many of the Erases fallen due (`FCataclysmVoidNexusFight::ErasesDueBy`) it has begun or let go by. */
	int32 ErasesBegun = 0;

	/** How long the fight had run when it was saved, or nought for one that no load put back. */
	float SecondsBeforeTheLoad = 0.0f;

	/** Which way each wedge of the Erase being marked points, held to the blow: it burns the ground that was marked. */
	TArray<FVector> MarkedFacings;

	/** Its room's seals, found when its fight begins, and of them the dark ones, the longest dark first. */
	TArray<TWeakObjectPtr<ACataclysmNexusSeal>> Seals;
	TArray<TWeakObjectPtr<ACataclysmNexusSeal>> DarkSeals;

	/** What its last frame was to Devour, so that each part of one begins once. */
	FCataclysmVoidNexusFight::EDevour DevourShown = FCataclysmVoidNexusFight::EDevour::None;

	/** Whether the clip of the Devour that is dragging is still to be played. */
	bool bDevourClipWaits = false;

	TWeakObjectPtr<ACataclysmTelegraphMarker> DevourMarker;
};
