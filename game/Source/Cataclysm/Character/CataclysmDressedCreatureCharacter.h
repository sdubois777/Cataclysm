// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmHeldMovements.h"
#include "CataclysmDressedCreatureCharacter.generated.h"

class ACataclysmTelegraphMarker;
class UAnimSequence;

/**
 * A creature that wears a body from an art pack and does nothing about it itself: its idle and jog, its ordinary swing
 * clips played in turn, its hit reactions, its deaths, an ability clip lined up so its blow falls as the wind-up ends,
 * and the circles it draws for its own attacks.
 *
 * WHERE THE CODE CAME FROM. All of it was `ACataclysmWarCreatureCharacter`'s (slice 1a of the War creatures plan,
 * 2026-12-10), which now derives from this class and keeps only what a War squad does. It moved on 2026-12-21, step 5a of
 * the Void plan, because the Void's creatures need the same body code and must not be War creatures: the brain and the
 * dungeon game mode ask a creature whether it is one to decide about squads, orders and the War floor's boss.
 *
 * WHAT A SUBCLASS SETS IN ITS CONSTRUCTOR: `CreatureLabel`, `BodyMeshPath` (the skin), `AnimationFolder`, the clip
 * names, `SwingStrikeSeconds` (one per swing clip), `AbilityClipNames` and `AbilityReleaseSeconds` (one of each per
 * entry of `EnemyAbilities`, in its order), the capsule, and `SetHitReactionClipsIn` after the folder. WHAT IT
 * OVERRIDES: `EnemyAbilities`, `UseEnemyAbility`, and `AttackTarget` when its ordinary attack is a swing
 * (`PlaySwingAt`) rather than an ability.
 *
 * AN ABILITY WHOSE MARKER IS NOT THE ONE ITS BRAIN WOULD DRAW: the Diver's dive marks where it will land, the
 * Centurion's return marks its sword and the Rift Duelist's cuts mark where its target stood, none of which
 * `ACataclysmEnemyController::AimPointFor` knows. Such an ability sets `bDrawsNoMarker`, draws its own circle in
 * `BeginEnemyAbilityWindUp` and hands it to `MarkUntilTheStrike`, as the Psyker draws Hurled Ruin's; this class takes the
 * circle away when the wind-up is given up or the creature dies, and the subclass takes it away when its last blow has
 * landed (`DismissOwnMarkers`).
 *
 * THE ART IS A PACK, only in the main checkout (gitignored, as every pack is). Without it `ResolveBody` keeps the
 * placeholder cylinder and every rule still runs; the tests that check the body report a skipped half. The body plays
 * through `UCataclysmCreatureAnimInstance`, which lays a one-shot over the loop, so a pack whose hit reactions are
 * additive (every Paragon hero's) and one whose are not (the Rift Duelist's) both play.
 */
UCLASS(Abstract)
class CATACLYSM_API ACataclysmDressedCreatureCharacter : public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmDressedCreatureCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(UAnimSequence* Clip) override;

	/** The files of what its attacks show beside its own body: a tear, a nail. Things, whether or not they have bones. */
	const TArray<const TCHAR*>& ThingsItsBlowsShow() const { return BlowThings; }
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;

	/** A body made with a movement for a stun goes down by itself. */
	virtual bool ShowsItsOwnStun() const override { return Held.Stunned != nullptr; }

	/**
	 * Its death, and the circles it drew itself go with it. HERE AND NOT IN `Tick`, because the death switches its Tick
	 * off (`ACataclysmEnemyCharacter::HandleDeath`), so `DropAbandonedOwnMarkers` never sees it dead. The fault the
	 * project owner reported of the Psyker on 2026-12-06: the area "should go away if the boss is dead" (issue #3199).
	 */
	virtual void HandleDeath() override;

	/** It keeps the placeholder. For measuring what a body costs, and only before it has begun to play. */
	void WearNothing() { BodyMeshPath = nullptr; }

	/** Loads the skin and the clips; false, keeping the placeholder cylinder, when the pack is not installed. */
	bool ResolveBody(bool bIncludeAnimation = true);

	/** Above this it is moving and jogs, below it it stands and idles. The Hellhound's figure, for its reason. */
	static constexpr float MovingThresholdCmPerSecond = 10.0f;

	/** Play rate floor and ceiling, the figures every creature clamps to. */
	static constexpr float MinimumPlayRate = 0.2f;
	static constexpr float MaximumPlayRate = 2.5f;

	// ---- What it last did, for the tests ----------------------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> IdleAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> JogAnimation;

	/** What it walks in while it flees from what frightens it; null when its body has nothing for that. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> AfraidAnimation;

	/** What it shows while it is stunned or knocked down. Empty for a body without movements for that. */
	UPROPERTY(Transient)
	FCataclysmHeldMovements Held;

	/** Its ordinary swings, played in turn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<UAnimSequence>> SwingAnimations;

	/** One clip per entry of `EnemyAbilities`, in its order; a null entry for an ability with no clip. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<UAnimSequence>> AbilityAnimations;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> CurrentLoopingAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> LastPlayedAnimation;

	/** The rate the last one-shot played at; 0 when none played, which is every one-shot without the art. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float LastPlayedRate = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotEndsAtSeconds = 0.0f;

	/** From when on that clip hides the loop under it: once it has blended in. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotCoversAtSeconds = 0.0f;

	/**
	 * How long a clip of `PlayedSeconds` blends in: `LoopBlendSeconds` for a body that has one, or a limb that is elsewhere in
	 * its loop would whip into the clip. NOT FOR A SHORT CLIP WHILE IT STANDS: a flinch would be over before it is seen.
	 */
	float BlendInSecondsOf(float PlayedSeconds, bool bStands) const;

	/** The ability whose clip waits to start, so its release lines up with the wind-up's end; -1 for none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 PendingWindUpAbility = -1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float WindUpBeganAtSeconds = 0.0f;

	/** Which swing plays next. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 NextSwing = 0;

	/** The clip, release time and wind-up of an ability; a null clip for none. */
	UAnimSequence* ClipFor(int32 Index, float& OutReleaseSeconds, float& OutWindUpSeconds) const;

	/** What it is wearing: `BodyMeshPath`. For the tests and the log. */
	const TCHAR* GetBodyMeshPath() const { return BodyMeshPath; }

	/** When the swing `SwingIndex` connects, in seconds into its clip at its authored speed; zero for NOT MEASURED. */
	float StrikeSecondsOfSwing(int32 SwingIndex) const;

	/** How large its body is worn, 1 for the size it was authored at. For the tests. */
	float GetBodyScale() const { return BodyScale; }

	/**
	 * The rate its jog plays at now. ONE, ITS AUTHORED SPEED, for a jog whose stride was not measured, which is every
	 * creature of this class but the Voidling. For one that was, what makes its feet cover the ground it really walks:
	 * its designed speed over its stride at the size it is worn, held between `MinimumPlayRate` and `MaximumPlayRate`,
	 * and a commander's or a charge's speed while it has one (`JogPlayRateAtItsWalkingSpeed`), as the Imp's.
	 */
	float JogPlayRateNow() const;

	/** How fast it is designed to go while its jog plays: its class's own walk, unless its body goes another way. */
	virtual float DesignedJogSpeedCmPerSecond() const;

	/** The circles it drew itself for the wind-up under way and has not yet taken away. For the tests. */
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> OwnMarkers;

	/** The ability those circles warn of; INDEX_NONE when there are none. */
	int32 OwnMarkersAbility = INDEX_NONE;

	/** Where an actor's feet are: its location, lowered by its capsule's half height when it has one. */
	static FVector FeetOf(const AActor* Actor);

	/** One thing its last blow threw up: an effect's file, or the row whose stones or crack it was. For the tests. */
	struct FThrownUp
	{
		FName What;
		FVector At = FVector::ZeroVector;
		double YawDegrees = 0.0;
		float SizeOrRadius = 1.0f;
	};

	/** What its last blow threw up, whether or not the files are here. Emptied as the next blow lands. */
	TArray<FThrownUp> ThrownUpByItsBlow;

	/** Draws an effect once at a place, and nothing while its file is still on its way. For what a creature lets fall as well. */
	static void DrawAnEffect(UWorld* World, const TCHAR* Effect, const FVector& At, double YawDegrees = 0.0, float Scale = 1.0f);

protected:
	// ---- What a subclass names, in its constructor -------------------------------------------------------------------

	/** For log lines: "Shieldbearer", "Archer". */
	const TCHAR* CreatureLabel = TEXT("Creature");

	/** The skin: a skeletal mesh. Every Paragon skin is a mesh of its own. */
	const TCHAR* BodyMeshPath = nullptr;

	/** The pack's animation folder, which `ClipPathIn` joins to each clip name. */
	const TCHAR* AnimationFolder = nullptr;

	const TCHAR* IdleClipName = nullptr;
	const TCHAR* JogClipName = nullptr;
	TArray<const TCHAR*> SwingClipNames;
	TArray<const TCHAR*> DeathClipNames;

	/**
	 * When each swing of `SwingClipNames` connects, in seconds into its clip at its authored speed, in the same order:
	 * measured by `tools/measure_attack_impact.py`'s three rules (`game/docs/enemy-source-assets.md`, "War's measured
	 * strikes"). A missing entry, or zero, is NOT MEASURED, and that swing's blow lands at once (issue #783).
	 */
	TArray<float> SwingStrikeSeconds;

	/** One per entry of `EnemyAbilities`, in its order; nullptr for an ability with no clip. */
	TArray<const TCHAR*> AbilityClipNames;

	/** When each ability clip releases its blow, in seconds after the place it is begun at, at its authored speed. */
	TArray<float> AbilityReleaseSeconds;

	/**
	 * Where each ability clip is begun, in seconds into it; its beginning when missing. Begun later it plays to its end and
	 * then on from its beginning (`UCataclysmCreatureAnimInstance::PlayOneShot`).
	 */
	TArray<float> AbilityStartSeconds;

	/**
	 * THE ABILITIES IT STANDS STILL FOR, as indices into `EnemyAbilities`: once such a blow has landed, what is left of its
	 * clip ends as soon as the creature walks, so it does not slide over the floor in the end of a shot. Since 2026-12-21,
	 * when these clips were lined up by their measured moments and began to run for up to 2.6 seconds after the blow. NOT
	 * FOR AN ABILITY THAT CARRIES THE CREATURE, a dive or a lunge, whose clip would end in the middle of it. The clip of one
	 * not named here runs to its end.
	 */
	TArray<int32> AbilitiesItStandsFor;

	/** Half the capsule's height: the mesh is dropped by this so its feet stand on the capsule's bottom. */
	float CapsuleHalfHeightCm = 90.4f;

	/**
	 * WHAT ITS BLOWS THROW UP, of effects the game has already: dust, chips, drops (2026-12-30). Named in the constructor so
	 * that they are loaded before its first blow. `BlowGrounds` are rows of `ACataclysmGroundLook`: stones and cracks.
	 */
	TArray<const TCHAR*> BlowEffects;
	TArray<const TCHAR*> BlowGrounds;
	/** Models, clips and materials of what else its attacks show, a tear or a nail: loaded with those, and taken without waiting. */
	TArray<const TCHAR*> BlowThings;
	/** The body and the movements of another creature that it brings into the fight: loaded with those. */
	TArray<FString> WhoComesOutOfIt;

	/** Draws one of `BlowEffects` at a place, turned so and so large; and nothing while its file is still on its way. */
	void ThrowUp(const TCHAR* Effect, const FVector& At, double YawDegrees = 0.0, float Scale = 1.0f);

	/** Stone chips and low dust round a place on the floor. They sink after so many seconds. */
	void ThrowUpStones(const TCHAR* Ground, const FVector& At, float RadiusCm, int32 Count, float Seconds);

	/** The floor stays cracked round a place, and closes after so many seconds. */
	void CrackTheFloor(const TCHAR* Ground, const FVector& At, float RadiusCm, float Seconds);

	/**
	 * How large the body is worn, 1 for the size it was authored at. The Voidling's alone is not 1 (2026-12-21). THE
	 * CAPSULE IS NOT SCALED BY IT: a subclass that wears its body smaller states the smaller capsule too, and
	 * `CapsuleHalfHeightCm` with it.
	 */
	float BodyScale = 1.0f;

	/**
	 * How fast the jog clip's own feet carry it at the size it was authored, in cm a second, measured by
	 * `tools/measure_animation_stride.py`. Zero is NOT MEASURED, and that jog plays at its authored speed.
	 */
	float AuthoredJogSpeedCmPerSecond = 0.0f;

	// ---- What a subclass overrides -----------------------------------------------------------------------------------

	/**
	 * What the creature does each frame of its own, such as an attack it has already begun: called by `Tick` after the
	 * enemy base has moved it and before its abandoned circles are taken away and its clip is chosen.
	 */
	virtual void StepItsOwnRules() {}

	/**
	 * How long one of its loops takes to come up out of the one before, and one of its clips out of a loop
	 * (`BlendInSecondsOf`). Nought, a cut between loops, unless its body says otherwise. A body that has one also changes its
	 * loop UNDER a clip that hides it, so that the clip ends in what the creature does by then.
	 */
	float LoopBlendSeconds = 0.0f;

	/** The loop it plays now, given the one it would play by standing or walking alone. */
	virtual UAnimSequence* LoopInsteadOf(UAnimSequence* Usual) const { return Usual; }

	/** Loads any clip the lists above do not name. Called by `ResolveBody` once the body itself has loaded. */
	virtual void LoadItsOtherClips() {}

	/**
	 * Whether a blow is still to come inside the circles it drew, though their wind-up has ended, so they stay. False
	 * for a creature whose attack is over at its first blow.
	 */
	virtual bool StillStrikesInItsOwnMarkers() const { return false; }

	/**
	 * Takes everything of `Body` that this class names, in a constructor; `Attacks` are the names of its abilities in the order
	 * of `EnemyAbilities`. For a creature with a body of our own.
	 */
	void Wear(const struct FCataclysmVoidBody& Body, TConstArrayView<const TCHAR*> Attacks);

	// ---- What a subclass calls ---------------------------------------------------------------------------------------

	/** The clip `Name` of `AnimationFolder`, or null when there is no name or no such clip. */
	UAnimSequence* LoadClip(const TCHAR* Name) const;

	/**
	 * The ordinary attack as a swing: the next swing clip, fitted inside the attack interval, and the blow dealt to
	 * `Target` when that clip strikes (`StrikeWhenTheSwingConnects`), at its own `SwingStrikeSeconds` divided by the
	 * rate it plays at. A swing NOT MEASURED lands at once, as the Wraith's does until its clips are
	 * read.
	 */
	void PlaySwingAt(AActor* Target);

	/** Keeps `Marker`, a circle this creature drew for `Ability`'s wind-up, until the blow lands or the wind-up ends. */
	void MarkUntilTheStrike(int32 Ability, ACataclysmTelegraphMarker* Marker);

	/**
	 * Lays a lane from its feet towards where `Target` stands now, `LengthCm` long and ending at a wall. THE WAY TO THE TARGET
	 * AND NOT ITS FACING, because a brain lets it begin up to 10 degrees off and turns it on in the first moments of the
	 * warning. With no target, an echo's, the way it faces.
	 */
	void LayALane(const AActor* Target, float LengthCm, FVector& OutFrom, FVector& OutTo) const;

	/** Takes away every circle it drew itself. Called by a subclass as its blow lands. */
	void DismissOwnMarkers();

	/** Plays a clip once over the loop, never slower than authored, faster only to fit `HoldSeconds`; its length. */
	float PlayOneShot(UAnimSequence* Animation, float HoldSeconds = 0.0f);

	/** Plays a clip once at exactly `Rate`, begun `StartSeconds` into it; its length at that rate. With `bStaysToItsEnd` it does not
	 *  begin to go over into the loop before its last picture: for one that another is to follow. Without `bThenItsBeginning` it is over at its end. */
	float PlayOneShotAtRate(UAnimSequence* Animation, float Rate, float StartSeconds = 0.0f, bool bStaysToItsEnd = false,
							bool bThenItsBeginning = true);

	/** The clip of one of its abilities, or null: without the art there is none. */
	UAnimSequence* ClipOfAbility(int32 Ability) const
	{
		return AbilityAnimations.IsValidIndex(Ability) ? AbilityAnimations[Ability].Get() : nullptr;
	}

	/** While this is so a clip is there whole from its first picture: for a body that was not seen before it, and would be seen lying in its loop. */
	bool bClipsCutIn = false;

	/** Ends `Clip`, if it is the one that still plays: what it shows will not come. */
	void BreakOff(const UAnimSequence* Clip);

private:
	/** Whether it is held and shows that. Then nothing else says what loops. */
	bool ShowItHeld();
	/** What it wears, when `Wear` was told: the clips of it that the lists above do not name. */
	const struct FCataclysmVoidBody* Worn = nullptr;
	void UpdateLoopingAnimation();
	bool WalksOutOfTheClip() const;
	void StartPendingWindUpClip();
	/** Plays an ability's clip at the rate its release needs, from where `AbilityStartSeconds` begins it. */
	void PlayWindUpClip(int32 Index, UAnimSequence* Clip, float ReleaseSeconds, float WindUpSeconds);
	void DropAbandonedOwnMarkers();
};
