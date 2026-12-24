// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmMovement.generated.h"

class AActor;
class ACataclysmCharacterBase;
class UWorld;

/**
 * Whether a character is moving, how long it has stood still, and how far it
 * has walked since its own last attack. Issue #41, slice 2.
 *
 * WHY IT EXISTS. Rows across the data ask about a character's movement and
 * nothing could answer. Two dungeon modifiers of issue #41 need it -- Forced
 * March, "you take stacking damage if you stand still for >3s", and The
 * Nihil's Embrace, "as you move, your resistances are slowly and permanently
 * reduced" -- and so do a long list of enchantment rows and passive nodes,
 * from "while moving you deal increased damage" to "your first melee attack
 * after moving 5 metres deals 50% increased damage".
 *
 * WHAT IT DOES NOT DO. It keeps no state of its own. The readings live on the
 * character's `UCataclysmAbilitySystemComponent`, beside the other "when did
 * this last happen" clocks, and this class only samples the position and tells
 * that component what it saw.
 *
 * MOVING MEANS A CHANGE OF POSITION, whatever caused it: walking, a movement
 * skill that travels, a charge, a shove or a pull. That is the rule a Path of
 * Exile developer stated for the same question -- "if it changes, for any
 * reason, you moved" -- and it is recorded as a judgement in
 * `docs/DECISIONS.md` with its source.
 *
 * AN INSTANT RELOCATION IS NOT MOVEMENT, and it cannot be told from a very
 * fast walk by sampling position. So each place that relocates a character at
 * once calls `UCataclysmMovement::NoteRelocatedInstantly` below itself rather
 * than being inferred here; the list is on
 * `UCataclysmAbilitySystemComponent::NoteRelocatedInstantly`. Until issue #2388
 * none of them did.
 */
UCLASS()
class CATACLYSM_API UCataclysmMovement : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * How far a character has to move in one sample to count as moving, in
	 * metres.
	 *
	 * IT EXISTS TO STOP AN ANIMATION COUNTING AS MOVEMENT. A character playing a
	 * swing or a hit reaction drifts a little without the player asking it to,
	 * and without a threshold that drift would read as walking and would cancel
	 * every bonus for standing still. Diablo IV players reported exactly that
	 * failure against its standing-still bonus, which is the reason this number is
	 * here rather than zero.
	 *
	 * FIVE CENTIMETRES IN A QUARTER OF A SECOND, which is twenty centimetres a
	 * second: far below any walking speed in this game and far above animation
	 * drift. A JUDGEMENT, recorded in `docs/DECISIONS.md`: no game in the genre
	 * publishes such a figure.
	 */
	static constexpr float MovedMetresThreshold = 0.05f;

	/** Centimetres in a metre. Unreal measures in centimetres; rows say metres. */
	static constexpr float CentimetresPerMetre = 100.0f;

	/**
	 * Look at where this character is, compare it with where the last sample saw
	 * it, and tell its ability system component what changed.
	 *
	 * A TWELFTH JOB ON THE 0.25-SECOND STEP rather than a timer of its own, for
	 * the reason the eleven before it give: that step already runs several times a
	 * second for the player, every creature and every minion, and a timer per
	 * character is one more thing to cancel when one dies.
	 *
	 * IT NEEDS NO INTERVAL. A distance is a distance; only the clocks care about
	 * time, and the component stamps those from the world.
	 *
	 * THE FIRST SAMPLE ONLY REMEMBERS WHERE THE CHARACTER IS. There is nothing to
	 * compare against yet, so it reports standing still, which also starts the
	 * clock: a character that never moves then reads a real number of seconds
	 * rather than "never".
	 *
	 * AND IT GIVES THE SAME PLACE TO `UCataclysmAbilitySystemComponent::NoteTravelSampleAt`, the travel speed the
	 * minion leash reads (issue #3039), which counts a relocation as ground covered where the walk does not.
	 */
	static void SampleStep(ACataclysmCharacterBase* Character);

	/**
	 * Tell a character's ability system it was relocated at once from `From` to where it now stands, so the
	 * relocation is not counted as walked and its standing-still clock starts again. Issue #2388.
	 *
	 * CALLED AFTER THE MOVE, by every place in the game that puts a character somewhere else at once; the list is
	 * on `UCataclysmAbilitySystemComponent::NoteRelocatedInstantly`. Anything that is not one of this project's
	 * characters, or has no ability system of this project's, is left alone: nothing samples it.
	 */
	static void NoteRelocatedInstantly(AActor* Character, const FVector& From);

	/**
	 * Count this character's steps up to where it stands: on foot, unless a skill carries it now or did when the sampler
	 * last looked. Headlong's "moved on foot" (2026-12-22). `bStart` begins the counting for one not counted yet.
	 */
	static void CountStepsHere(AActor* Character, bool bStart = false);

	/**
	 * Move `Actor` by `Delta`, swept, so a wall stops it, AND NOT REFUSED FOR STARTING ON THE FLOOR. Issues #2203 and
	 * #2505, ruled by the coordinating session on 2026-10-26.
	 *
	 * WHY A PLAIN SWEEP IS NOT ENOUGH. The game stands a pawn at exactly its capsule's half height, so the capsule
	 * touches the floor's ground, and a swept move begun touching it starts "penetrating": the engine refuses a move
	 * along the ground then and the actor moves 0 cm. Measured on a real floor more than once. A walking character
	 * with a controller is lifted about 2.15 cm on its first walking update, so in play this is the frame a character
	 * is placed in, the frame after a teleport until its next update, and characters with no controller -- a floor
	 * source, an Echo -- always. In a test, which never updates movement, it is every placed character.
	 *
	 * A CHARACTER GOES THROUGH ITS MOVEMENT COMPONENT'S `SafeMoveUpdatedComponent`, which, when the move starts
	 * penetrating, lifts it out by the depth and a little more and makes the same move again. A wall still stops the
	 * retried sweep. The Singularity Wells pull made this move first. ANYTHING ELSE, with no character movement, is
	 * moved by the plain sweep it had before.
	 *
	 * THE ONE PLACE A SWEPT RELOCATION IS MADE. `tools/tests/test_swept_moves_go_through_the_one_that_does_not_stick.py`
	 * fails on a plain swept `SetActorLocation` or `AddActorWorldOffset` anywhere else in the game's source.
	 *
	 * SO IT IS WHERE A CREATURE NOTHING CAN MOVE IS LEFT WHERE IT STANDS (`ACataclysmCharacterBase::NothingMovesIt`).
	 *
	 * @return whether something that is not a body stopped it short: a wall, a pillar, ground that rises. A movement
	 * skill asks, so that what its arrival does is done where it really ended (2026-12-21). FALSE WHEN A BODY STOPPED
	 * IT, a creature's or a character's: a charge that stops against the first enemy still strikes the whole line it
	 * was aimed along.
	 *
	 * @param OutHit  when given, what the move ran against, as the engine tells it: `bBlockingHit` is false when nothing
	 * stopped it. For who an enemy was pushed into (the Singularity's Inversion, 2026-12-22).
	 */
	static bool MoveWithoutSticking(AActor* Actor, const FVector& Delta, FHitResult* OutHit = nullptr);

	/**
	 * A mover whose capsule overlaps a living hostile creature is put back along the line toward `LineStart`, in steps
	 * of 10 centimetres, to the first point where it overlaps none, never past `LineStart`; unswept. The Death trees'
	 * slice C6e (2026-11-25), as ruled for Hollow Step (H1, condition 2), and used by `PlaceBeside`. Answers whether it
	 * moved the mover.
	 */
	static bool StepOutOfEnemies(AActor* Mover, const FVector& LineStart);

	/**
	 * Whether a Leap or a Blink this mover makes passes through bodies: true for a character on the player's side. The
	 * design, section XI: "A Leap and a Blink clear a ring of bodies. A Charge does not." Built 2026-12-13, when Blood
	 * Bond's elite pinned the owner in a corner. THE PLAYER'S SIDE ONLY, a judgement of the coordinating session: the
	 * sentence is about the player not being trapped, and a creature's Leap or Blink is left as it was.
	 */
	static bool ClearsBodies(const AActor* Mover);

	/**
	 * A blink by `Delta` that passes through hostile creatures: the mover's moves pass through them for this move only
	 * (`ACataclysmCharacterBase::SetMovesThroughHostiles`), the move is `MoveWithoutSticking`, so a wall still stops it,
	 * and a mover ending inside a creature is put beside it back along the line (`StepOutOfEnemies`). The War Dagger's
	 * Smoke Bomb's blink into its cloud (WAR-DAG-P-4) makes it; the movement skill's own Leap and Blink make the same
	 * three steps in `UCataclysmMovementSkill::ActivateAbility`.
	 */
	static void BlinkThroughEnemies(AActor* Mover, const FVector& Delta, bool bCrossesTheEdge = false);

	/**
	 * `BlinkThroughEnemies` for a move the player did not choose: Soul Lash's drag (DTH-WHP-H-2) and the step of each turn
	 * of Pyroclasm (DEM-GAX-U-5), ruled by the coordinating session on 2026-12-21: it "ends at the last point that is not
	 * over the chasm, as it does at a wall." A move whose end `AutomaticMoveMayEndAt` refuses is brought back along its
	 * line, 10 centimetres a step, to the first place that function allows and that is in no enemy's body, and with none to
	 * where it began. ONLY WHERE IT ENDS IS ASKED: a move that passes over a chasm and ends past it is left as it is, as the
	 * rule's sentence has it, "never ends in a chasm". A 1 On 1 arena's ring stops the sweep itself.
	 */
	static void BlinkThroughEnemiesAutomatically(AActor* Mover, const FVector& Delta);

	/**
	 * For a movement skill the player did not press, once it has ended: back to `From`, where it began, when it ended where
	 * such a move may not end (`AutomaticMoveMayEndAt`). To where it began and not along its line, because a skill that
	 * goes from enemy to enemy has no line. An Ultimate that Nothing Stops It used, 2026-12-22.
	 */
	static void BringBackFromWhereItMayNotEnd(AActor* Mover, const FVector& From);

	/**
	 * The mover is put at `Creature`'s feet at its own height, unswept, and then out of any enemy's body back toward where
	 * it stood, so it stands beside the creature. Noted as an instant relocation. Ruled for Thousand Cuts (Q6), which
	 * since 2026-12-21 goes to the same place through `PlaceBesideInSight`. A minion brought beside an enemy goes by this;
	 * `PlaceBehind`'s mover goes to the same place when there is no room behind, and is not noted there. IT CHECKS NOTHING,
	 * so a move the player did not choose never goes by it.
	 */
	static void PlaceBeside(AActor* Mover, const AActor* Creature);

	/**
	 * Whether nothing on the visibility channel stands between the middles of the two, their own bodies left out: "that
	 * you can see", as Shadow Step asks it and as a flicker's arrivals do. A wall or a pillar blocks the channel; a
	 * character and a pit's blocker do not. One check for every move that puts the mover beside a creature, unswept.
	 */
	static bool CanSee(const AActor* Mover, const AActor* Creature);

	/**
	 * Cut and Run's move (the owner's Berserker tree edit, 2026-12-21; the coordinating session's ruling of that day that
	 * it takes the Shadow's checks), and since a second ruling of that day Thousand Cuts' and the Lunge enchantment's: to
	 * where `PlaceBeside` puts the mover, only for a creature the mover can see (`CanSee`), and then the nearest place the
	 * world finds it room (`UWorld::FindTeleportSpot`), as `PlaceBehind` asks, so it never ends inside a wall or a pit's
	 * blocker; AND ONLY WHERE A MOVE THE PLAYER DID NOT CHOOSE MAY END (`AutomaticMoveMayEndAt`). False for a creature that
	 * fails any of these, and then the mover has not been moved at all: the place is worked out first, so its
	 * standing-still clock runs on.
	 */
	static bool PlaceBesideInSight(AActor* Mover, const AActor* Creature);

	/** Whether `PlaceBesideInSight` would put the mover beside this creature now, and where. Moves nobody. */
	static bool MayBePlacedBesideInSight(const AActor* Mover, const AActor* Creature, FVector& OutSpot);

	/**
	 * WHETHER A MOVE THE PLAYER DID NOT CHOOSE MAY PUT THEM AT `Spot`, beside `Creature` when it is beside one. Ruled by
	 * the coordinating session on 2026-12-21, on the owner's words of 2026-10-08 about chasms: "The point is that players
	 * who just spam their movement button to blaze through the floor are more likely to fall in". A kill is no movement
	 * button. First for Cut and Run, and by a second ruling of that day for every such move, with no exception. No to a
	 * place where the player would fall into a chasm (`ACataclysmDungeonGameMode::APlayerWouldFallAt`),
	 * and no to leaving a 1 On 1 arena the player is inside, by the place or by the creature being outside it
	 * (`ACataclysmOneOnOneArena::WouldBeLeft`).
	 *
	 * ASK IT BEFORE THE PLAYER IS MOVED, since it reads where they stand for the arena. WHO ASKS: Cut and Run, Thousand
	 * Cuts, the Lunge enchantment, Searing Hook's (DEM-FST-H-1) and Freefall, through `PlaceBesideInSight`; Emberpierce's step from behind, through
	 * `PlaceBehindInSight`; Soul Lash's drag and Pyroclasm's steps, through `BlinkThroughEnemiesAutomatically`, which asks
	 * after its sweep because the arena's ring has stopped that; the random teleport when hit
	 * (`UCataclysmAbilitySystemComponent::TeleportTheWearerRandomly`); and Phylactery's revival
	 * (`ACataclysmDungeonGameMode::MovePhylacteryRevived`). A move the player presses a button for (Shadow Step, a flicker, a
	 * blink, a trade) does not, and falls or crosses as it always has. EVERY NEW MOVE THE PLAYER DOES NOT CHOOSE ASKS IT.
	 */
	static bool AutomaticMoveMayEndAt(const AActor* Player, const FVector& Spot, const AActor* Creature = nullptr);

	/**
	 * Where Shadow Step puts the mover (the Death line's finishing slice E, 2026-11-26): behind `Creature`, opposite its
	 * facing along the ground, its capsule touching the creature's and not inside it (the two radii and
	 * `BehindGapCm` apart), at the mover's own height.
	 */
	static FVector SpotBehind(const AActor* Mover, const AActor* Creature);

	/**
	 * Shadow Step's move: the mover is put at `SpotBehind`, unswept; then, if a wall leaves no room there, at the nearest
	 * place the world finds it room (`UWorld::FindTeleportSpot`), and failing that beside the creature, where `PlaceBeside`
	 * puts a mover; then out of any OTHER enemy's body, further behind; and turned to face the creature. NOT noted as an
	 * instant relocation here, wherever it ends: the movement skill that calls it notes it, once.
	 */
	static void PlaceBehind(AActor* Mover, const AActor* Creature);

	/**
	 * The same move for one the player did not choose, Emberpierce's step from behind (DEM-DAG-H-2), ruled by the
	 * coordinating session on 2026-12-21: to where `PlaceBehind` puts the mover, turned to face the creature, on
	 * `PlaceBesideInSight`'s three conditions: the mover can see the creature (`CanSee`), the place has room, and such a
	 * move may end there (`AutomaticMoveMayEndAt`). False for a creature that fails any of them, and then the mover has not
	 * been moved at all. Noted here as an instant relocation, as `PlaceBesideInSight` is.
	 */
	static bool PlaceBehindInSight(AActor* Mover, const AActor* Creature);

	// ------------------------------------------------------------------------------------------------------------------
	// A FLOOR WITH A DEPTH: the Void's town, and War's field, whose trenches and whose plain below count as one
	// (`docs/DECISIONS.md`, 2026-12-23). Its ground ends at an edge that stops
	// every body, and a leap or a blink that lands on ground may cross it. On every other floor each of these answers as
	// if there were ground everywhere, and changes nothing.
	// ------------------------------------------------------------------------------------------------------------------

	/** The nearest place to `Point` with ground under it, `InsideCm` from where the ground ends. */
	static FVector NearestGround(const UWorld* World, const FVector& Point, float InsideCm);

	/**
	 * Where a floor's rule drops something round a player: `LeastCm` to `MostCm` from `Centre` in a drawn direction, at its
	 * height. ON A FLOOR WITH A DEPTH, ONLY WHERE THERE IS GROUND: drawn again until there is, `GroundRoundDraws` times at
	 * most, and then the ground nearest to the draw that keeps farthest from the player, so that what falls is never put under
	 * the feet of somebody at the edge while there is ground elsewhere. On every other floor the first draw is the answer.
	 */
	static FVector GroundRound(const UWorld* World, const FVector& Centre, float LeastCm, float MostCm);

	/** How often `GroundRound` draws before it takes the nearest ground. A judgement: on open ground the first few draws find it. */
	static constexpr int32 GroundRoundDraws = 24;

	/** Whether `Point` has ground under it. */
	static bool IsOnGround(const UWorld* World, const FVector& Point);

	/** Whether the floor in `World` has a depth at all. */
	static bool HasADepth(const UWorld* World);

	/**
	 * Where a leap or a blink from `From` toward `InOutEnd` is aimed: there, unless that is over the depth, and then on the
	 * nearest ground within `ReachCm`. A HOUSE, A WALL OR ANOTHER SOLID THING IS LEFT ALONE, as on every other floor: the
	 * move is stopped by it, is paid for and strikes where it ends. FALSE WHEN THE NEAREST GROUND IS WHERE THE MOVER
	 * STANDS: then the move does not happen, and a caller asks this before anything is paid.
	 */
	static bool LandingInReach(const AActor* Mover, const FVector& From, float ReachCm, FVector& InOutEnd);

	/**
	 * `MoveWithoutSticking` FOR A LEAP OR A BLINK, which the edge of the ground does not stop and a house does. A body the
	 * house stopped over the depth is put on the nearest ground with no solid thing between, so never behind the house. A
	 * run, a dash, a push, a pull and a drag are not this.
	 */
	static bool LeapWithoutSticking(AActor* Actor, const FVector& Delta);

	/** Lets `Actor` pass the edge of the ground until it is called again with false: a blink that flies. */
	static void LetCrossTheEdge(AActor* Actor, bool bMayCross);

	/** How little a leap may move its user and still be one. Shorter than this, the ground in reach is where they stand. */
	static constexpr float LeastLeapCm = 50.0f;

	/** How far apart two touching capsules are put behind a creature, past their two radii. */
	static constexpr float BehindGapCm = 5.0f;
};
