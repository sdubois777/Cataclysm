// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CataclysmEnemyController.generated.h"

class ACataclysmCharacterBase;
class ACataclysmTelegraphMarker;
struct FCataclysmEnemyAbility;

/** What one pass of the controller's thinking decided to do. */
UENUM(BlueprintType)
enum class ECataclysmBrainAction : uint8
{
	/** Nothing hostile within sight, and this character does not roam. Standing still. */
	Idle,

	/** Something hostile is in sight but out of reach. Walking toward it. */
	Chasing,

	/** In reach. Hitting it, or waiting for the attack interval to elapse. */
	Attacking,

	/**
	 * Nothing hostile within sight, and this character roams. Walking to a
	 * point it picked for itself, or standing at one for a moment.
	 *
	 * LAST IN THE LIST RATHER THAN BESIDE Idle, WHICH IT READS LIKE. This is a
	 * UENUM, so the numeric values are part of how it is saved and replicated,
	 * and every existing test compares `static_cast<int32>` of one of these
	 * against another. Inserting a value in the middle silently renumbers
	 * Chasing and Attacking. Appending cannot.
	 */
	Roaming,

	/**
	 * Committed to a telegraphed ability and standing still until it lands.
	 *
	 * The design gives the wind-up five rules: the area is fixed when it starts
	 * and does not follow the player, the player may do anything during it,
	 * leaving the area avoids the attack completely, the enemy is committed
	 * once it starts, and interrupting cancels it. The first four are here. The
	 * fifth is not, because nothing in the project can interrupt anything yet.
	 *
	 * Appended, like Roaming, because this is a UENUM and inserting renumbers
	 * every value after it.
	 */
	WindingUp,

	/**
	 * Stunned. Not acting at all until it wears off.
	 *
	 * THIS IS THE FIFTH WIND-UP RULE ARRIVING. The entry above says interrupting
	 * a wind-up cancels it and that nothing could interrupt anything; a stun is
	 * the first thing that can, and Think abandons a wind-up in progress rather
	 * than resuming it, so a stomp interrupted half a second in does not land.
	 *
	 * Appended, like Roaming and WindingUp, because this is a UENUM and
	 * inserting renumbers every value after it.
	 */
	Stunned,

	/**
	 * Standing still and turning to face the target, before a directional
	 * ability it is not yet pointed at may begin.
	 *
	 * WHY IT IS ITS OWN STATE RATHER THAN PART OF Attacking. A creature that is
	 * turning has chosen what to do and cannot do it yet, which is neither
	 * "walking toward you" nor "hitting you". A test needs to tell a Brute that
	 * is turning apart from a Brute that has stalled, and so does anyone reading
	 * a log.
	 *
	 * Appended, like Roaming, WindingUp and Stunned, because this is a UENUM and
	 * inserting renumbers every value after it.
	 */
	Turning,

	/**
	 * Travelling down a charge that has already begun. Not deciding anything.
	 *
	 * WHAT IT FIXED. Until 2026-08-09 the brain had no idea a charge was
	 * running. `ContinueWindUp` returns true only while a creature is winding
	 * UP; it clears the wind-up and returns on the pass that LANDS the ability,
	 * which is the pass that starts the charge. Every pass after that ran the
	 * ordinary logic four times a second while the creature was in flight, so it
	 * turned to face its target, issued walk-toward-you orders, and called
	 * StopMovement when the target came within reach.
	 *
	 * The visible symptom was reported by the project owner playing the Abyssal
	 * Warden: "he turns around mid charge to face you as he's flying past".
	 *
	 * AND IT WAS NOT ONLY COSMETIC. The design says a charge is committed and
	 * that a miss costs the creature because it ends up past the player FACING
	 * AWAY and has to turn before walking back. A creature that turned to track
	 * the player during the charge arrives already pointed at them, so it skips
	 * the turn the design counts as part of that cost.
	 *
	 * A STUN STILL OUTRANKS THIS, and cancels the charge. See Think.
	 *
	 * Appended, like Roaming, WindingUp, Stunned and Turning, because this is a
	 * UENUM and inserting renumbers every value after it.
	 */
	Charging,

	/**
	 * Held where it stands and unable to close, but still fighting.
	 *
	 * `ForcedMovement=Pin`, which four Spear skills state. A pinned creature
	 * turns to face its target, uses any ability that reaches, and swings at
	 * anything that comes within its reach; the one thing it cannot do is walk.
	 *
	 * WHY IT IS NOT `Stunned`. The two look similar in a log and are opposite in
	 * play: a stunned creature is safe to stand next to and a pinned one is not.
	 * A test that could not tell them apart could not tell a working pin from a
	 * pin that had accidentally been given a stun's behaviour, which is the
	 * mistake most worth catching here. Section VI of the design document draws
	 * the same line -- a hard stop is covered by the anti-stun-lock rules and a
	 * pin is not.
	 *
	 * IT IS ONLY REACHED WHEN THE CREATURE WOULD OTHERWISE CHASE. A pinned
	 * creature already in reach of its target reports `Attacking`, because that
	 * is what it is doing; the pin costs it nothing when it has nowhere to walk.
	 *
	 * Appended, like Roaming, WindingUp, Stunned, Turning and Charging, because
	 * this is a UENUM and inserting renumbers every value after it.
	 */
	Pinned,

	/**
	 * Nothing hostile in sight, and walking back to whoever commands it.
	 *
	 * A SUMMONED CREATURE AND A THRALL, NOT A DEPLOYED GADGET. See
	 * `FollowCommander` for which is which and where the design says so.
	 *
	 * IT COVERS STANDING NEAR THE COMMANDER AS WELL AS WALKING TO IT, the
	 * same way `Roaming` covers standing at the point it reached. A minion
	 * already in place is still following; it simply has no distance left to
	 * close.
	 *
	 * Appended, like Roaming, WindingUp, Stunned, Turning, Charging and
	 * Pinned, because this is a UENUM and inserting renumbers every value
	 * after it.
	 */
	Following,

	/**
	 * In reach of its target, facing it, and deliberately not striking.
	 *
	 * WHY THIS IS NOT `Attacking` WITH THE BLOW REMOVED. The attacking state
	 * is recorded before the attack interval is checked, so a creature in
	 * reach but cooling down already reports `Attacking` -- correctly, that
	 * is what it is doing. A medic reporting the same thing for a whole floor
	 * while never striking would be wrong in a log and would leave a test
	 * nothing to read. The stun does not have that problem because it reports
	 * `Stunned`, and this is the same answer for the same reason.
	 *
	 * NONE OF THE TEN ABOVE FITS. `Turning` is a creature turning to face
	 * before a directional ability, and `Pinned` says in as many words that a
	 * pinned creature in reach still reports `Attacking`.
	 *
	 * Appended, like Roaming, WindingUp, Stunned, Turning, Charging, Pinned
	 * and Following, because this is a UENUM and inserting renumbers every
	 * value after it.
	 */
	NotAttacking,

	/**
	 * Walking to where a floor rule sends it, noticing nobody: Demonic Guide's
	 * guide. Issues #1820 and #41. A guide that waits for the player, or has
	 * arrived, reports `Idle`.
	 *
	 * Appended, like every value from Roaming on, because this is a UENUM and
	 * inserting renumbers every value after it.
	 */
	Guiding,

	/**
	 * Moving away from a point, and neither attacking nor using an ability.
	 *
	 * FEARED, OR TOLD TO FLEE BY A RULE. `UCataclysmFear::FleeSourceOf` answers
	 * both. A creature that cannot move further -- no path, or held by Nowhere to
	 * Run -- still reports this: it is fleeing and standing still, which is what
	 * a cornered feared creature does in Diablo IV.
	 *
	 * Appended, like every value above, because this is a UENUM and inserting
	 * renumbers every value after it.
	 */
	Fleeing,

	/**
	 * Walking to the nearest drop within reach to eat it: Famished Beasts. Issues
	 * #1820 and #41. Appended, for the reason every value above gives.
	 */
	SeekingADrop,

	/**
	 * Walking back to its commander, noticing nobody, because it was left more than the leash's break-off distance
	 * behind: the project owner, 2026-11-28 (issue #2998), "once you get 20m away from them they move to catch up back
	 * to within 10m". It drops its target and ignores enemies until it is within the leash's resume distance.
	 * `ACataclysmEnemyController::LeashToCommander`.
	 *
	 * Appended, like every value since Roaming, because this is a UENUM and inserting renumbers every value after it.
	 */
	Returning,

	/**
	 * Standing in its place in its War squad's formation, within `FCataclysmWarFormationRules::DriftBeforeWalkingBackCm`
	 * of it, facing its target, which is out of its reach. War creature squads slice S3a, 2026-12-13. Appended, for the
	 * reason every value since Roaming gives.
	 */
	HoldingItsPlace,

	/**
	 * Walking back to its place in its War squad's formation, further from it than
	 * `FCataclysmWarFormationRules::DriftBeforeWalkingBackCm`, rather than chasing its target. Slice S3a. Appended.
	 */
	WalkingToItsPlace,

	/**
	 * Running round to its target's side before the attack it holds back until it is there, rather than chasing or
	 * swinging: the Rift Duelist (`ACataclysmEnemyCharacter::CirclePlaceFor`). Step 5a of the Void plan, 2026-12-21.
	 * Appended.
	 */
	Circling,
};

/**
 * Decides who a monster or a summoned imp attacks, and walks it there.
 *
 * WHY IN C++ RATHER THAN A BEHAVIOUR TREE. A behaviour tree and its blackboard
 * are binary `.uasset` files. Every other rule in this project is text a pull
 * request can show a diff of, and every other behaviour is covered by an
 * automation test that runs headless. Four states -- idle, roam, chase, attack
 * -- expressed as a tree would be assets nobody could review and nothing could
 * test, to say what this file says in text. A behaviour tree earns its cost when
 * the logic is deep enough that designers need to edit it without a programmer,
 * and issue #39's seven enemies are the point at which that is worth revisiting.
 *
 * ROAMING IS WHERE THAT COST STARTS TO SHOW. It added a state, a timer and an
 * anchor, and the states now have transitions between them rather than being a
 * flat choice each pass. One more feature of that size -- the wind-up and
 * telegraph issue #371 needs, most likely -- is the point to weigh the tree
 * again rather than assume the answer is still no.
 *
 * IT THINKS ON A TIMER, NOT ON TICK. Four times a second. A dungeon floor can
 * hold a great many monsters, and asking "who is nearest" sixty times a second
 * for each of them is a search per monster per frame for an answer that does
 * not change that fast. The same reasoning already applies to
 * ACataclysmGroundZone's sweep.
 *
 * AND NOT EVERY CREATURE IN THE SAME FRAME. Until issue #1543 every controller
 * waited exactly one interval for its first pass, so creatures made together
 * thought together for the rest of their lives, and a Horde wave of 139 cost
 * about 170 ms of timer work in one frame, four times a second.
 * `FirstThinkDelaySeconds` gives each controller its own first pass.
 *
 * ROAMING IS OPT-IN, AND THAT IS THE POINT. A character roams only when its
 * RoamRadiusCm() is above zero, and the default on ACataclysmCharacterBase is
 * zero. So a monster that has not asked to roam still stands still with nothing
 * in sight, exactly as before. Today only the Brute asks.
 *
 * THAT SENTENCE USED TO END "and a summoned imp does not wander away from the
 * fight its summoner made it for", AND ISSUE #1517 REVERSED IT. A minion does
 * leave the place it was summoned now. Not to wander -- it still does not roam
 * and roaming is still opt-in -- but to follow whoever summoned it, which is
 * what FollowCommander below does and what `docs/Cataclysm_GDD_v2.md` means by
 * "a summon spawns at the caster and walks".
 *
 * WHAT IT DOES NOT DO. It re-picks the nearest target every pass rather than
 * staying with one, so two monsters equally distant can swap between them; what
 * it remembers is whom it noticed last, for five seconds, once nobody is near
 * (`NoticedEarlier`, 2026-12-23). It has no leash: a monster that has noticed the player follows
 * for as long as the player stays within its sight radius, however far that
 * takes it from where it started. Roaming gives it somewhere to go back to --
 * the anchor below -- but nothing pulls it back while it can still see a
 * target. Diablo II gives each monster its own vision distance and Path of
 * Exile monsters break off and return when the player gets far enough; the
 * second of those is still missing.
 */
UCLASS()
class CATACLYSM_API ACataclysmEnemyController : public AAIController
{
	GENERATED_BODY()

public:
	/**
	 * Builds the controller with a crowd-following component in place of the
	 * default path-following one. Issue #761.
	 *
	 * WHY. A pack used to shove into one blob rather than ring the player: every
	 * creature walked its own path and only capsule collision kept bodies apart.
	 * `docs/Cataclysm_GDD_v2.md`, the Imp's "What the engine has to do", names the
	 * answer: "Unreal's Detour Crowd is the one to use rather than the older RVO
	 * avoidance on the character movement component". Swapping the subobject here
	 * reaches every creature, because every creature in the game -- monsters,
	 * thralls and summoned minions -- is driven by this one controller.
	 *
	 * THE SUBOBJECT NAME IS THE ENGINE'S. `AAIController`'s constructor creates
	 * the component as `CreateOptionalDefaultSubobject<UPathFollowingComponent>(
	 * TEXT("PathFollowingComponent"))` (Runtime/AIModule/Private/AIController.cpp,
	 * engine 5.8), so that is the name the class is swapped under.
	 *
	 * WHAT IT DOES IN A WORLD WITH NO NAVIGATION SYSTEM -- a world from
	 * `UWorld::CreateWorld` of the Game type, which is what almost every
	 * automation test runs in, has none -- nothing. `UCrowdFollowingComponent::
	 * Initialize` finds no crowd manager and sets its own simulation state to
	 * `Disabled`, and from then on every override it has hands straight to
	 * `UPathFollowingComponent`.
	 */
	ACataclysmEnemyController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/**
	 * Whether this actor is a body driven through a crowd-following component,
	 * which is to say another member of the crowd. Issue #761.
	 *
	 * WHY THE QUESTION MATTERS. Detour's obstacle avoidance scores every velocity
	 * it might take by its time to impact with each neighbouring crowd agent, and
	 * it has no idea which of them is the one being chased. A creature walking at
	 * another creature therefore slows as the gap closes, and can stop short of
	 * its own reach. The player is not a crowd agent -- the player controller's
	 * path following is the default class -- so a chase after the player is never
	 * held off this way. See `MoveTo` for what is done about it.
	 *
	 * BY CLASS, NOT BY WHETHER THE SIMULATION IS RUNNING, so the answer is the
	 * same in a test world as in the game. Suspending steering for a target the
	 * crowd is not simulating changes nothing.
	 *
	 * STATIC AND PUBLIC so a test can ask it of any actor.
	 */
	static bool IsDrivenByACrowdAgent(const AActor* Actor);

	/**
	 * Every walk this controller orders passes through here.
	 *
	 * IT TURNS CROWD STEERING OFF FOR A WALK AT ANOTHER CROWD MEMBER AND ON FOR
	 * EVERY OTHER WALK, and then asks `AAIController::MoveTo` exactly as before.
	 * Issue #761. A walk at a creature -- a thrall or a minion going for a
	 * monster, a maddened creature for its neighbour, a monster for a minion --
	 * then closes the way every walk did before crowds, pressed in by its path and
	 * stopped by capsule collision, so `ACataclysmEnemyController::Think`'s reach
	 * test is met as it always was. A walk at the player, at a point or at a
	 * commander keeps avoidance, which is what makes a pack ring the player.
	 *
	 * HERE RATHER THAN IN THE CHASE, because every walk -- the chase, the flee,
	 * the follow, the roam, a guide's and a hungry creature's -- reaches this one
	 * function, so none of them can be left steering the way the previous walk
	 * did. `UCrowdFollowingComponent::SuspendCrowdSteering` does nothing when the
	 * flag is already what it is asked to be.
	 */
	virtual FPathFollowingRequestResult MoveTo(const FAIMoveRequest& MoveRequest,
											   FNavPathSharedPtr* OutPath = nullptr) override;

	/**
	 * Take the body this controller drives out of the crowd, because it has
	 * died. Ruled 2026-11-02 by the coordinating session, under the owner's
	 * delegation: a dead creature leaves the crowd at death.
	 *
	 * WHY. Until this, a creature stayed a crowd agent until its body was
	 * destroyed, which for a dressed creature is after its whole death clip. The
	 * corpse no longer blocks anything -- `ACataclysmEnemyCharacter::HandleDeath`
	 * switches its collision off -- but the crowd still counted it as a
	 * neighbour, so the living steered round a body they could have walked
	 * through, and it held one of the crowd's slots.
	 *
	 * HOW, AND IT IS `LeaveTheCrowdIfItWasNotTakenIn`'S WAY OUT: the component is
	 * set to `ECrowdSimulationState::Disabled`, which unregisters it from the
	 * crowd manager. That call REFUSES UNLESS PATH FOLLOWING IS IDLE, and a
	 * creature can die mid-walk, so the walk is stopped first; `StopMovement`
	 * aborts it and leaves the component idle in the same call.
	 *
	 * CALLED FROM `ACataclysmEnemyCharacter::HandleDeath`, once, after the
	 * creature is marked dead. Does nothing for a body not in the crowd: a world
	 * with no crowd manager, or one the crowd never took in.
	 */
	void LeaveTheCrowdAtDeath();

	/**
	 * Takes Demonic Guide's guide out of the Detour crowd, the same way `LeaveTheCrowdAtDeath` takes out the dead: its
	 * walk stopped, then its component set to `ECrowdSimulationState::Disabled`. Called by the brain the first time it
	 * thinks for a guide. Does nothing for a body not in the crowd. Whether it left is `bGuideLeftTheCrowd`.
	 *
	 * WHY. The owner, 2026-12-02: "It gets surrounded by my minions and can't move." The guide's body has passed through
	 * the player's minions since issue #2861, but a crowd agent is steered round every other agent near it whatever the
	 * bodies do, so a ring of minions left it no way the crowd would steer it. Out of the crowd it walks its path as a
	 * plain follower, which nothing but its own collision stops, and its collision stops on no character.
	 */
	void LeaveTheCrowdAsTheGuide();

	/** Takes a bearer of Funereal Procession out of the crowd while it is in its place, and back in when it fights. */
	void KeepTheBearersPlaceInTheCrowd(bool bInTheCrowd);

	/** Seconds between one pass of the thinking and the next. */
	static constexpr float ThinkIntervalSeconds = 0.25f;

	/**
	 * How long after it is possessed a controller has its FIRST thinking pass,
	 * given how many possessions any enemy controller made before it IN THE SAME
	 * WORLD. One count per world since issue #2827, so a creature's first think
	 * no longer depends on what earlier tests possessed; see
	 * `FCataclysmTimerSpread`, which keeps the count.
	 *
	 * WHAT WAS WRONG, ISSUE #1543. Every controller used to wait exactly
	 * `ThinkIntervalSeconds` for its first pass. A Horde wave possessed all 139
	 * of its creatures in one frame, so all 139 first thought in the same frame,
	 * and a looping timer keeps that timing for as long as the creature lives:
	 * from then on they thought together, four times a second. A frame-time
	 * capture of the project owner's Horde session on 2026-09-10 has 32 frames
	 * with over 100 ms of timer work in them, a median of 250 ms apart, and the
	 * timer work was 90% of the game thread's time in those frames.
	 *
	 * SPREAD ACROSS ONE INTERVAL BY THE GOLDEN RATIO, NOT DRAWN AT RANDOM. The
	 * fraction of the interval is the fractional part of the count times
	 * 0.618..., which spreads any run of consecutive counts evenly across the
	 * interval, wherever the run starts.
	 * `Cataclysm.AI.AWholeWavesFirstThinksSpreadEvenlyFromAnyStartingCount`
	 * checks that for a wave of 139. A random draw would bunch, and it would take
	 * numbers from the random stream other systems draw from, so every test that
	 * spawns a creature would change what the next roll in that test comes out
	 * as.
	 *
	 * ONLY THE FIRST PASS MOVES. The timer still repeats every
	 * `ThinkIntervalSeconds`. (This said that `PassesForWindUp` and the Brute's
	 * `LandsAtSecondsFor` counted whole passes from the pass that began a
	 * wind-up; since issue #2808 a wind-up lands at its own length, checked every
	 * frame, and neither counts passes.) Unreal keeps a looping timer's timing by
	 * adding the interval to the time it was due rather than to the time it ran
	 * (`FTimerManager::Tick`, engine 5.8), so the spread lasts the creature's
	 * whole life.
	 *
	 * ABOVE ZERO AND AT MOST ONE INTERVAL. A count of zero gets exactly one
	 * interval, which is the delay every creature had before.
	 *
	 * STATIC AND PUBLIC so a test can check the arithmetic at the size of a real
	 * wave without spawning one.
	 */
	static float FirstThinkDelaySeconds(uint32 PossessionsBefore);

	/**
	 * Seconds until this controller's next thinking pass, as the world's timer
	 * manager has it scheduled, or -1 when none is scheduled. Read by tests.
	 *
	 * READ FROM THE TIMER MANAGER RATHER THAN RECORDED HERE, so that a test
	 * checks the schedule the engine will act on and not a number that only
	 * says what was asked for.
	 */
	float SecondsUntilNextThink() const;

	/**
	 * How often the thinking timer repeats, from the world's timer manager, or
	 * -1 when there is no timer. Read by tests.
	 */
	float SecondsBetweenThinks() const;

	/**
	 * How near the target the walk aims for, as a fraction of the attack reach.
	 *
	 * Short of the reach rather than exactly at it, so that a target which
	 * shuffles slightly does not put the pawn just outside its own reach and
	 * make it stop and start.
	 */
	static constexpr float ApproachFractionOfReach = 0.8f;

	/** How near a walk to the edge of a siege weapon goes to the place it is sent to. The reach test ends it earlier. */
	static constexpr float BeforeAnEdgeWithinCm = 10.0f;

	/**
	 * How close a commanded creature walks to its commander, in centimetres.
	 *
	 * A JUDGEMENT, AND SAID TO BE ONE. None of the four games looked at while
	 * deciding the shape of following publishes a distance: Path of Exile,
	 * Last Epoch, Torchlight Infinite and Diablo IV all state that minions
	 * follow and none states how near. `docs/DECISIONS.md` records that split.
	 *
	 * THREE METRES, FROM THE BODIES RATHER THAN FROM NOTHING. Summon Imp puts
	 * three imps out at once; an imp's capsule radius is 30 cm and the
	 * player's is 42, so three of them abreast need about two metres of arc
	 * and three metres of radius leaves it. It is also short enough that an
	 * imp arriving is inside its own 15 m notice radius of anything the player
	 * is standing near, so following delivers it into the next fight rather
	 * than merely near the player.
	 *
	 * IT STOPS THERE ONLY WHILE ITS COMMANDER DOES NOT WALK. Beside one that walks it walks on: `IsKeepingPace`,
	 * issue #3023.
	 */
	static constexpr float FollowDistanceCm = 300.0f;

	/**
	 * How near a follower comes to a goal that is walking, in centimetres, before it lets it get ahead again: just past
	 * the 72 cm at which an Imp and the player touch. A judgement. Issue #3023; see `IsKeepingPace`.
	 */
	static constexpr float NearestToAWalkingGoalCm = 100.0f;

	/**
	 * Extra centimetres allowed on the reach test, so that "touching" counts as
	 * "in reach".
	 *
	 * WITHOUT THIS THE BRUTE CANNOT RELIABLY ATTACK, reported from a play
	 * session on 2026-08-07 as "he doesn't actually attack when he reaches me".
	 *
	 * Its reach is 90 cm and that is exactly the sum of the two capsule radii,
	 * 48 and 42, because the model derives contact reach that way. Two capsules
	 * cannot overlap, so the closest the Brute can physically stand is also
	 * 90 cm. The chase therefore always ends at the single distance where the
	 * comparison has no margin, and a collision solver does not leave two
	 * bodies at exactly their touching distance -- it leaves them a hair
	 * outside it. A hair outside 90 is not within 90, so it chases for ever,
	 * pressed against the player, never attacking.
	 *
	 * NO OTHER ENEMY HAS THIS PROBLEM, which is why it went unnoticed. Every
	 * other reach in the project is 200 cm or more against the same capsules,
	 * so all of them have over a metre of margin. The Brute is the only one
	 * whose designed reach IS the contact distance.
	 *
	 * A JUDGEMENT AT TWO CENTIMETRES. It has to exceed the separation a
	 * collision solver leaves, which is well under a centimetre, and it has to
	 * stay far below anything the design distinguishes -- the closest two
	 * designed reaches are 90 and 200 cm apart. Two centimetres is 2% of the
	 * Brute's reach. It does NOT change the designed number, which stays 90 in
	 * both the model and the header; it changes only how exactly the engine
	 * insists on it. Issue #373 is the earlier half of this same problem.
	 */
	static constexpr float ContactToleranceCm = 2.0f;

	/**
	 * How far `Attacker`'s attack reaches against `Target`, centre to centre along
	 * the floor, in centimetres. Issue #2706.
	 *
	 * IN FULL, ruled by the coordinating session on 2026-11-03:
	 *
	 *     AttackReachCm()
	 *       + max(0, the attacker's scaled capsule radius - its unscaled radius)
	 *       + max(0, the target's scaled capsule radius - the player's radius)
	 *
	 * so an ordinary (Common) creature against the player is exactly unchanged.
	 *
	 * WHY THE TARGET'S SIZE ENTERS AT ALL. Every creature's melee reach is designed
	 * against the PLAYER's body: the Brute's, the Hellhound's and the Abyssal
	 * Warden's 90 cm is their own 48 cm radius plus the player's 42, so it is
	 * exactly the distance at which the two touch (`ContactToleranceCm` above).
	 * Against a body of 48 cm two capsules cannot come closer than 96, so a Brute
	 * that is a thrall, maddened, or otherwise fighting another 48 cm creature
	 * pressed against it and never swung.
	 *
	 * SO THE REACH IS THE DESIGNED ONE PLUS HOW MUCH WIDER THE TARGET IS THAN THE
	 * PLAYER: `AttackReachCm() + (target radius - player radius)`, the target's
	 * radius as its capsule is scaled. Against the player it is exactly
	 * `AttackReachCm()`, so nothing changes there; against a 48 cm body it is 6 cm
	 * longer. Ruled by the coordinating session on 2026-11-03.
	 *
	 * NEVER SHORTER THAN THE DESIGNED REACH. Against a body narrower than the
	 * player (an Imp, a summoned minion, both 30 cm) the difference is negative,
	 * and it is held at zero, as ruled, so the reach there is what it was.
	 *
	 * AND THE ATTACKER'S OWN GROWTH. A rarer creature is bigger: `SetRarityStep`
	 * scales the whole actor (`BodyScale` in game/Data/EnemyRarities.csv, 1.2 for
	 * an Elite), so an Elite Brute's body is 57.6 cm and it touches the player at
	 * 99.6, beyond its 90 plus the tolerance. Until this term it never swung at the
	 * player at all. The growth is the capsule's scaled radius less its unscaled
	 * one, so each creature's own designed body is read from its capsule and not
	 * written again here. It is asked of `ACataclysmEnemyCharacter::BodyGrowthCm`,
	 * which three lobbed attacks' minimum ranges ask too (issue #2716).
	 *
	 * THE DESIGNED REACH UNCHANGED, as it was before issue #2706, for:
	 *   - an attacker that is not an `ACataclysmEnemyCharacter` -- a summoned
	 *     minion or a gadget -- whose reach is a range set against enemies and not
	 *     against the player, and whose "within its reach" is ruled to be the
	 *     brain's own centre-to-centre measure (`ACataclysmMinion::
	 *     HostilesWithinReach`, ruled 2026-10-27), which this keeps true --
	 *     EXCEPT a minion that is a living bomb (Living Bombs, the Second Rite),
	 *     whose reach is contact: that is measured body to body, as
	 *     `UCataclysmDetonation::DetonateOnContact` measures it, by adding both
	 *     bodies' radii (2026-11-27, the owner's play test);
	 *   - a creature whose reach is a RANGE rather than a contact reach
	 *     (`ACataclysmEnemyCharacter::AttackReachIsAContactReach` false: the
	 *     Gatekeeper, the Succubus, the Corrupted Sentinel, a Corrupted Stalker
	 *     wearing a build), whose attack the brain chooses by comparing the
	 *     centre-to-centre distance with the ability's own range, so a longer
	 *     reach would only stand it where it may not attack.
	 * A target with no capsule as its root has no width to read, and adds
	 * nothing; the attacker's own growth still counts.
	 *
	 * Zero for no attacker.
	 */
	static float ReachAgainstCm(const ACataclysmCharacterBase* Attacker, const AActor* Target);

	/**
	 * Whether `Target` stands within `Attacker`'s reach: the floor-plane distance
	 * between the two no more than `ReachAgainstCm` plus `ContactToleranceCm`.
	 * False when either is missing. Issue #2706.
	 *
	 * THE ONE TEST EVERY PLACE ASKS THAT COMPARES A CREATURE'S DISTANCE WITH ITS
	 * REACH, so they cannot disagree: the brain's choice between chasing and
	 * swinging (`Think`), Famished Beasts' "fight rather than eat" in the same
	 * function, and the swing's own two questions in
	 * `ACataclysmEnemyCharacter` -- whether the blow must still be in reach when
	 * it lands, and whether it is (issue #783).
	 *
	 * FAMISHED BEASTS DID NOT ADD THE TOLERANCE UNTIL THIS, and it does now: a
	 * hungry Brute pressed against the player measured a hair past its 90 cm and
	 * walked off to eat.
	 */
	static bool IsInReach(const ACataclysmCharacterBase* Attacker, const AActor* Target);

	/**
	 * The least a roam leg is worth walking, as seconds of the character's own
	 * movement.
	 *
	 * WHY A MINIMUM AT ALL, reported from the same play session as the Brute
	 * taking "weird half steps one at a time, waits a few seconds, moves
	 * again". A roam target is a random reachable point, and nothing stopped it
	 * being a point the character is already standing on. When that happens it
	 * counts as arrived on the very next pass, without moving, and then stands
	 * through the full pause before drawing again. The result is a character
	 * that mostly stands still and twitches.
	 *
	 * ONE SECOND OF WALKING, so it scales with the character rather than being
	 * a distance picked for the Brute. At the Brute's 250 cm/s that is 250 cm,
	 * comfortably clear of the 50 cm arrival radius and well inside the 600 cm
	 * it may roam, so points that qualify always exist.
	 */
	static constexpr float ShortestWorthwhileRoamLegSeconds = 1.0f;

	/**
	 * How many times to re-draw a roam target that is too close before giving
	 * up and taking the last one anyway.
	 *
	 * Bounded because the draw can fail to find a distant point legitimately --
	 * a character boxed into a small room has nowhere far to go -- and looping
	 * until it succeeds would hang the game rather than produce a short walk.
	 */
	static constexpr int32 RoamTargetDrawAttempts = 6;

	/**
	 * Seconds a roaming character stands at a point it reached before choosing
	 * the next one.
	 *
	 * A JUDGEMENT, NOT A DESIGN FIGURE, and the design document has nothing to
	 * offer here: it contains no notice radius, patrol path, roam behaviour or
	 * leash distance for any of the seven enemies. Two seconds is long enough
	 * that the pause reads as the creature stopping rather than as a hitch in
	 * the pathing, and short enough that a Brute is not standing still for most
	 * of the time a player is watching it.
	 *
	 * Fixed rather than a range on purpose. A range would make two Brutes drift
	 * out of step, which is the reason to want one, but it also makes the
	 * behaviour untestable without either seeding the random stream or
	 * asserting on a band. It is the first thing to try if roaming reads as
	 * mechanical once there is more than one Brute on screen.
	 */
	static constexpr float RoamPauseSeconds = 2.0f;

	/**
	 * How near a roam target counts as having arrived, in centimetres.
	 *
	 * The character movement component stops short of a destination by its own
	 * acceptance radius, so a test for exact arrival never fires and the
	 * character stands on its target for ever. This is the same figure passed
	 * to the move request, so the two agree by construction.
	 */
	static constexpr float RoamAcceptanceRadiusCm = 50.0f;

	/**
	 * How much longer than the straight line a roam leg is allowed to take
	 * before the character gives up on it and picks somewhere else.
	 *
	 * Three, because a path around obstacles is longer than the straight line
	 * and a character also spends time turning at each corner. This is the
	 * safety net's generosity, not a pacing figure: a leg that finishes normally
	 * ends by arriving, long before the deadline. Too tight and a Brute
	 * abandons walks it was going to complete; too loose and a stuck one stands
	 * still for longer than a player would take to notice.
	 */
	static constexpr float RoamLegGenerosity = 3.0f;

	/**
	 * The least time a roam leg gets, in seconds, however short it is.
	 *
	 * Without a floor, a leg of a few centimetres would get a deadline of
	 * almost zero and be abandoned on the pass after it started.
	 */
	static constexpr float RoamLegMinimumSeconds = 2.0f;

	/**
	 * Choose a target, walk toward it, and hit it when it is in reach. With
	 * nothing to chase, roam if this character roams and stand still if not.
	 *
	 * Public and callable so that tests can run one pass without waiting for a
	 * timer, in the same way ACataclysmMinion::AttackOnce is.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|AI")
	ECataclysmBrainAction Think();

	/**
	 * Whether this brain noticing `Target`, having had no target, starts a fight, which is one of the moments the run is
	 * saved at. Three rules, ruled by the coordinating session on 2026-12-21; `docs/Save_System_Design.md` section 6 has
	 * them and why.
	 *
	 * A BOSS'S FIGHT ALWAYS STARTS ONE, whoever else is fighting, because leaving a losing boss fight by closing the game
	 * is what the frequent saving is there to stop. A boss is a Gatekeeper of any kind, a Cataclysm arena's boss, or any
	 * creature at the Boss rung or above. NOTICING ONE OF THE PLAYER'S MINIONS COUNTS AS WELL: a boss that turns from a
	 * minion to the player never had no target, so that turn is not a notice and would otherwise go unsaved. One the
	 * player commands is not a boss here.
	 *
	 * A PLAYER'S FIGHT STARTS when nobody else was fighting that player. ANY OTHER FIGHT -- a creature and a minion --
	 * starts when nobody at all was fighting. So a pack that notices the player saves once and not once a creature, and
	 * a creature that notices the player while the player's minions fight others is still saved at that moment.
	 *
	 * EVERY BRAIN IN THE WORLD IS ASKED, the player's minions' included, because they are driven by this class too. One
	 * whose body or target is dead is not fighting: it holds its target only until its next pass.
	 */
	bool StartsAFight(const AActor* Target) const;

	/**
	 * Where to wander to next, or false if this character cannot pick a point.
	 *
	 * SEPARATE FROM THE STATE MACHINE ON PURPOSE, the same split
	 * ACataclysmBruteCharacter::PlayOneShot makes when it records
	 * LastPlayedAnimation before asking anything to play it. This is the
	 * decision and Think is the application. A
	 * test can call this in any world and get a definite answer, which matters
	 * a great deal here: every automation test world is built by
	 * UWorld::CreateWorld and has no navigation mesh at all, so the navigation
	 * system's own answer is unavailable in exactly the place the behaviour
	 * most needs checking.
	 *
	 * THE NAVIGATION SYSTEM FIRST, A CIRCLE AROUND THE ANCHOR SECOND. With a
	 * navigation mesh, UNavigationSystemV1::GetRandomReachablePointInRadius
	 * returns somewhere the character can actually walk to, which is the
	 * answer that respects walls. Without one it falls back to a random point
	 * in the circle, which is what the chase already does in the same
	 * situation. The fallback is bounded where the chase's is not: the point is
	 * always within RoamRadiusCm of the anchor, so the worst it can do is walk
	 * the character a known distance from where it started, rather than
	 * following a target to anywhere at all.
	 *
	 * @param OutTarget  set to the chosen point when this returns true
	 * @return false when the character does not roam, or has no anchor yet
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|AI")
	bool ChooseRoamTarget(FVector& OutTarget) const;

	/**
	 * The move request used to walk at something it is chasing.
	 *
	 * SEPARATE SO A TEST CAN READ ITS FLAGS, which is the only way to check the
	 * thing this function exists to get right. What it does cannot be seen from
	 * outside otherwise: the request is handed to the path following component
	 * and the only visible consequence is where the character stops, which
	 * needs a navigation mesh no automation test world has.
	 *
	 * WHAT IT GETS RIGHT, AND WHY IT IS NOT THE DEFAULT. FAIMoveRequest is
	 * constructed with bReachTestIncludesAgentRadius and
	 * bReachTestIncludesGoalRadius both TRUE, verified in the engine source at
	 * Runtime/AIModule/Private/AITypes.cpp. That adds BOTH capsule radii to the
	 * acceptance radius, so a request that reads as "stop within 72 cm" really
	 * means "stop within 72 + 48 + 42 = 162 cm".
	 *
	 * For every other enemy that is invisible: a training dummy reaches 200 cm
	 * and 162 is inside it. For the Brute, whose reach is 90 cm, it means the
	 * chase ends a metre and a half short and it never attacks at all --
	 * reported from a play session on 2026-08-07 as "he doesn't attack when he
	 * reaches me". Both flags are turned off so the acceptance radius means the
	 * centre-to-centre distance the rest of this class measures in.
	 *
	 * The resulting 72 cm is closer than two capsules can physically get, so
	 * the request is never satisfied and the character presses up against its
	 * target. That is intended: arriving is not what triggers the attack. The
	 * reach test in Think does, and it calls StopMovement when it fires.
	 */
	FAIMoveRequest MakeChaseMoveRequest(AActor* Target, float ReachCm) const;

	/**
	 * Where it was when this controller took it over. Roaming is around here.
	 *
	 * AN ANCHOR RATHER THAN WHEREVER IT HAPPENS TO BE STANDING. Without one,
	 * each roam leg starts from the end of the last, which is a random walk: a
	 * Brute left alone long enough arrives anywhere the navigation mesh
	 * reaches. Anchoring to the spawn point bounds the whole behaviour to a
	 * circle, which is also what makes the sandbox safe -- see RoamRadiusCm on
	 * ACataclysmBruteCharacter for the arithmetic.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	FVector RoamAnchor = FVector::ZeroVector;

	/** Where it is currently walking to while roaming. Meaningless otherwise. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	FVector RoamTarget = FVector::ZeroVector;

	/** Whether RoamTarget is a place it is actually going. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	bool bHasRoamTarget = false;

	/**
	 * World seconds until which a roaming character stands at the point it
	 * reached. Zero means it is not pausing. Read by tests.
	 *
	 * PUBLIC SO THE PAUSE CAN BE CHECKED WITHOUT ADVANCING TIME. An automation
	 * test world built by UWorld::CreateWorld is never ticked, so
	 * GetTimeSeconds does not move and a test cannot wait two seconds for the
	 * pause to end. Reading the deadline proves the pause was set for the right
	 * length; that the character stays put until then is checked by calling
	 * Think again and finding it has not chosen a new target.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	float RoamPauseUntil = 0.0f;

	/**
	 * World seconds by which the current roam leg must have finished, after
	 * which the character gives up on it and chooses somewhere else. Read by
	 * tests.
	 *
	 * The safety net against a walk that ends without arriving. See the comment
	 * on it in Roam for why this is a deadline rather than the path following
	 * component's own status.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	float RoamLegDeadline = 0.0f;

	/**
	 * The nearest thing the possessed pawn may attack, or null.
	 *
	 * Nearest rather than chosen. Which side something is on is
	 * UCataclysmTeams's question, and it is what makes a maddened monster's
	 * neighbours legal targets: Madness makes an actor hostile to everything.
	 *
	 * AND WITH NOTHING THERE, WHOM IT NOTICED IN THE LAST FIVE SECONDS (`NoticedEarlier`), since 2026-12-23.
	 *
	 * AND ASKED FIRST, IN THIS ORDER, before the nearest: a taunt, a Quarry mark, a gadget's most-health row, and a
	 * minion whose type row says `Furthest`. The definition says each.
	 *
	 * SEARCHED FROM UCataclysmTargetCandidates's LISTS, NOT A PHYSICS SPHERE,
	 * since issue #1547. They list Madness beside the sides for the reason above:
	 * a maddened creature is a target for its own side as well.
	 *
	 * WHILE ITS COMMANDER IS TRAVELLING (`IsCommanderTravelling`), a follower that walks takes from the search only what
	 * is within `LeashResumeCm` of the commander, the search then made from the commander.
	 * A taunt, a Quarry order and a gadget are exempt. Issue #3039.
	 *
	 * WHILE ITS PLAYER MOVES (`LeadPointFor`), the nearest hostile within `LeashResumeCm` of the lead point is asked for
	 * BEFORE the ordinary search. 2026-12-02, the coordinating session's ruling.
	 *
	 * A MINION OR THRALL A PLAYER COMMANDS DOES NOT SEARCH FOR THE NEAREST: below the taunt, the order and a gadget's
	 * rows, it takes an enemy that hit its player and has not its few yet, and then chooses by threat with a pick of its
	 * own (`ChooseByThreat`), 2026-12-09 and 2027-01-01. The lead point then decides only where it walks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|AI")
	AActor* ChooseTarget() const;

	// ---- Whom it noticed, and for how long it keeps that. The owner's ruling of 2026-12-06, issue #3188, the part the
	// ranged weapons' longer reach needs (2026-12-23). `docs/Cataclysm_GDD_v2.md`, "How an enemy notices the player". ----

	/** How long an enemy goes on after the last one it noticed once nothing hostile is within its notice distance. The
	 *  owner's starting figure, 2026-12-06. Every further damage starts it anew. */
	static constexpr float ForgetsAfterSeconds = 5.0f;

	/** How near another enemy must stand to be called by one that notices somebody, in centimetres. 2026-12-06. */
	static constexpr float CallsWithinCm = 600.0f;

	/**
	 * `Struck` lost something to damage that `DealtBy` dealt: a blow, a tick, anything of an amount. Its brain notices
	 * whoever is to be gone after for it, wherever that one stands: the minion or thrall that dealt it, and for a trap, a
	 * gadget or any other device the one who placed it. Does nothing for a body no enemy's brain drives. Told by
	 * `UCataclysmCombatEvents::NoteBlow`.
	 */
	static void NoteDamage(const AActor* Struck, AActor* DealtBy);

	/**
	 * What an enemy brings into the fight -- raises, calls, splits off, or leaves behind when it dies -- knows at once whom
	 * that enemy goes after or noticed last, wherever they stand, and forgets by the ordinary rule. Nothing when the maker
	 * had noticed nobody. The coordinating session, 2026-12-24 (issue #3188). Told where each is made, once it has its side.
	 */
	static void TellOfItsMakersNotice(const APawn* Maker, const ACataclysmCharacterBase* Brought);

	/**
	 * Whom it noticed within the last `ForgetsAfterSeconds` and may still choose, or null: not one that has died, has
	 * vanished or is hostile no longer. `ChooseTarget` answers this when nothing hostile is within its notice distance.
	 */
	AActor* NoticedEarlier() const;

	/** Whether it has noticed somebody and has not forgotten it. One that has calls nobody again. */
	bool HasNoticedSomebody() const;

	/** How wide the cone is in which an enemy that has noticed nobody sees, in degrees. 2026-12-06, to be tuned in play. */
	static constexpr float SeesWithinDegrees = 120.0f;

	/** How near somebody is noticed whichever way the enemy faces, in centimetres. 2026-12-06, to be tuned in play. */
	static constexpr float SensesWithinCm = 300.0f;

	/**
	 * Whether this creature notices with its eyes: an ordinary enemy. FALSE, SO IT NOTICES ALL ROUND AND THROUGH WALLS, for
	 * an enemy at the Boss rung or above, one whose notice distance a rule multiplies (a Horde's wave, a rift's hunter and
	 * the others that notice from across the floor), one that Madness holds, and whatever stands on the player's side.
	 */
	bool NoticesByEye() const;

	/** Whether it sees `Whom` now while it has noticed nobody: within `SensesWithinCm`, or in its cone with no wall between.
	 *  It does not ask how far its notice reaches. */
	bool SeesFromHere(const ACataclysmCharacterBase& Whom) const;

	/** What the last pass of Think decided. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	ECataclysmBrainAction LastAction = ECataclysmBrainAction::Idle;

	/** What the last pass of Think was going after. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	TObjectPtr<AActor> CurrentTarget;

	// ---- The leash: a minion left behind walks back to its commander. Issue #2998 ----------------------------------

	/**
	 * How far from its commander a minion that walks may be before it breaks off and walks back, in centimetres:
	 * `Cataclysm.MinionLeash.BreakMetres`, 20 by default. THE OWNER'S STARTING FIGURE, 2026-11-28: "once you get 20m
	 * away from them they move to catch up back to within 10m or something".
	 */
	static float LeashBreakCm();

	/** How near it must come before it fights again: `Cataclysm.MinionLeash.ResumeMetres`, 10, the owner's figure. */
	static float LeashResumeCm();

	/**
	 * How fast a returning minion walks, as a share of the GREATER of its commander's walking speed and its commander's
	 * travel speed (`CommanderTravelSpeedCmPerSecond`): `Cataclysm.MinionLeash.ReturnSpeedShare`, 1.5. THE OWNER,
	 * 2026-12-02 (issue #3039): "They should just stop what they're doing and run a little faster to catch up"; 1.5 is
	 * the coordinating session's figure for "a little faster". Of the travel speed since the issue was reopened the same
	 * day ("I was able to constantly outrun them by just using my movement ability"), the coordinating session's ruling.
	 * Back at `UCataclysmCommand::CommandedWalkSpeedShareOfCommander` of the walk, 1.25, once it resumes, but only
	 * while the commander's travel speed is not above its walk; see `UCataclysmCommand::CommandedWalkSpeedCmPerSecond`.
	 */
	static float LeashReturnSpeedShare();

	/**
	 * The window over which a commander's travel speed is measured, in seconds: `Cataclysm.MinionLeash.TravelWindowSeconds`,
	 * 3, the coordinating session's figure (issue #3039). Held above nought and to at most
	 * `UCataclysmAbilitySystemComponent::LongestTravelWindowSeconds`.
	 */
	static float LeashTravelWindowSeconds();

	/**
	 * How fast `Commander` has travelled over `LeashTravelWindowSeconds`, in centimetres a second, blinks and dashes
	 * included: `UCataclysmAbilitySystemComponent::TravelSpeedCmPerSecond` on its ability system. Nought for a commander
	 * with no ability system of this project's, which nothing then samples. Issue #3039.
	 */
	static float CommanderTravelSpeedCmPerSecond(const AActor* Commander);

	/** The share of its walk a commander must travel above to be travelling: `Cataclysm.MinionLeash.TravelThresholdShare`, 1.1. */
	static float LeashTravelThresholdShare();

	/**
	 * Whether `Commander` is TRAVELLING: its travel speed (`CommanderTravelSpeedCmPerSecond`) above
	 * `LeashTravelThresholdShare` times its walking speed now. False for a commander that is not a walking character.
	 * Issue #3039, the coordinating session's ruling: ONE predicate for both things it decides, so they cannot disagree.
	 * While it holds, a commanded follower walks at `LeashReturnSpeedShare` of the travel speed
	 * (`UCataclysmCommand::CommandedWalkSpeedCmPerSecond`), and a follower that walks picks from its ordinary search only
	 * what stands within `LeashResumeCm` of the commander (`ChooseTarget`).
	 *
	 * THE MARGIN IS FOR MEASUREMENT, NOT DESIGN: a player walking at its walking speed measures about its walk, and a
	 * strict "above the walk" would flip on noise. 1.1 is the coordinating session's figure.
	 */
	static bool IsCommanderTravelling(const AActor* Commander);

	// ---- The lead: a player's minions walk ahead of it, toward the cursor, while it moves. 2026-12-02 ----------------

	/** How far ahead of its player a minion is led, in centimetres: `Cataclysm.MinionLead.AheadMetres`, 6. */
	static float LeadAheadCm();

	/** The share of its walking speed a player's velocity must be above to lead: `Cataclysm.MinionLead.MovingShare`, 0.5. */
	static float LeadMovingShare();

	/**
	 * How near its player the cursor's point may be before its direction is not used: 1 m. A judgement, recorded in
	 * `docs/DECISIONS.md`: a point that close turns the direction by a large angle for a small move of the mouse.
	 */
	static constexpr float LeadCursorNoiseCm = 100.0f;

	/**
	 * Whether `Commander` is moving for the lead: its movement component's horizontal velocity above `LeadMovingShare`
	 * of its walking speed, OR travelling (`IsCommanderTravelling`), which a blink makes true at a velocity of nought.
	 * False for a commander that is not a walking character.
	 */
	static bool IsCommanderMovingForTheLead(const AActor* Commander);

	/**
	 * The point `Commander`'s minions walk to and search from while it moves, or false when there is none. 2026-12-02,
	 * the owner: "They never move ahead of you to clear the way". See `docs/DECISIONS.md`.
	 *
	 * ONLY A COMMANDER THAT IS THE PAWN OF AN `ACataclysmPlayerController` LEADS, and only while it is moving
	 * (`IsCommanderMovingForTheLead`). A monster's minions, and a taken Gatekeeper's Imps, which follow the Gatekeeper,
	 * follow as before. The coordinating session's ruling.
	 *
	 * THE POINT: the commander's place plus `LeadAheadCm` toward the cursor (`AimPointUnderCursor`), or the cursor
	 * itself when it is nearer than that. With no cursor point, or one within `LeadCursorNoiseCm`, `LeadAheadCm` along
	 * the horizontal velocity; with neither, there is no lead. Where the world has a navigation mesh the point is cut
	 * short where a navigation ray from the commander meets an edge, then put on the mesh; a point that cannot be put on
	 * it is no lead. It keeps the commander's height. Logs a line when a commander's lead starts and when it stops.
	 */
	static bool LeadPointOf(const AActor* Commander, FVector& OutPoint);

	/** `LeadPointOf` the commander of `Follower`, false for a follower that stays where it is put or has no commander. */
	static bool LeadPointFor(const ACataclysmCharacterBase* Follower, FVector& OutPoint);

	/** How far to either side across the way, and along it, a follower's own place round the lead point may be. 2027-01-01. */
	static constexpr float PlaceAsideCm = 300.0f;
	static constexpr float PlaceAlongCm = 150.0f;

	/**
	 * Where `Follower` walks to while it is led: a place of its own round `LeadPoint`, the same for its whole life, or the
	 * point itself where it could not walk straight there. NO FORMATION. The owner, 2027-01-01: "they move in a herd".
	 */
	static FVector PlaceRoundTheLead(const ACataclysmCharacterBase& Follower, const AActor& Commander,
									 const FVector& LeadPoint);

	/** What the last follow walked by, or stood at: the lead point when `bLastFollowLed`, else the commander. Tests. */
	FVector LastFollowGoal = FVector::ZeroVector;

	/** Whether the last follow walked to the lead point rather than to the commander. Read by tests. */
	bool bLastFollowLed = false;

	/**
	 * Whether this follower walks WITH its goal rather than after it: its last follow found it within `FollowDistanceCm`
	 * of a goal that its commander's walk is carrying along (`IsCarriedByTheWalk`), or of its own place round the point it
	 * is led to (`PlaceRoundTheLead`). It then walks on at its commander's
	 * own speed (`UCataclysmCommand::HeldToTheCommandersPace`) instead of stopping.
	 *
	 * ISSUE #3023, the owner, 2026-12-02: "The skelly mages and risen minions appear to do the same", of the Brutes'
	 * "kinda stutter stepping". A follower is faster than its goal, so it caught it up, stopped, and set off again when
	 * the goal was past `FollowDistanceCm`. Measured on 2026-12-21, following a player for 20 seconds: 13 stops, 105 of
	 * 570 frames under half its speed. Ruled the same day by the coordinating session. It takes up its faster speed
	 * again as soon as a follow finds it further off.
	 */
	bool IsKeepingPace() const { return bKeepingPace && LastAction == ECataclysmBrainAction::Following; }

	/**
	 * Whether `Commander`'s walk is carrying `Goal` along, and not toward `From`: its horizontal velocity is above
	 * `LeadMovingShare` of its walking speed, and does not point within 60 degrees of straight at `From`. The goal is the
	 * commander or its lead point, which move together. A follower the goal is coming to waits for it. Issue #3023.
	 */
	static bool IsCarriedByTheWalk(const AActor* Commander, const FVector& Goal, const FVector& From);

	/**
	 * How many times this brain, guiding the player for the floor rule, was refused a move to the exit with and without
	 * pathfinding. Logged on the first refusal after a move that was accepted. Issue #3005. Read by tests.
	 */
	int32 GuideMovesRefused = 0;

	/**
	 * Every creature's roam moves since the floor began, and those refused with and without a path. Issue #3005: the
	 * owner, 2026-12-02, "monsters don't roam anymore"; a roam goes to a point, which a missing navigation mesh refuses.
	 * Reset and logged by `ACataclysmDungeonGameMode` about 30 seconds into each floor. Read by tests.
	 */
	static int32 RoamMovesRequested;
	static int32 RoamMovesRefused;

	/** How near its place at the coffin a bearer of Funereal Procession stands still. Issue #3025. */
	static constexpr float BearersPlaceWithinCm = 30.0f;

	/** Whether the guide walks the floor's grid now, its way to the exit refused by the mesh (issue #3005). */
	bool IsGuideWalkingTheGrid() const { return bGuideWalksTheGrid; }

	/** Whether this brain has taken its guide out of the crowd (`LeaveTheCrowdAsTheGuide`). For tests and the log. */
	bool HasGuideLeftTheCrowd() const { return bGuideLeftTheCrowd; }

	/** How near a grid step's cell middle the guide must come before its next step: a quarter cell. Issue #3005. */
	static constexpr float GuideGridStepAcceptanceCm = 100.0f;

	/** Whether this brain's minion is walking back on the leash. Read by tests. */
	bool IsReturningToCommander() const { return bReturningToCommander; }

	/**
	 * Where the last flee move aimed, or zero when the creature stood still.
	 * Read by tests, because a world built for a test never ticks movement, so
	 * the aim is what can be checked.
	 */
	FVector LastFleeGoal = FVector::ZeroVector;

	/**
	 * Whether the last flee pass stood still because the creature is held --
	 * `ACataclysmEnemyCharacter::IsHeld`, Nowhere to Run, not the `Pinned` action
	 * above. Written only in Think's flee branch: true when the hold stopped the
	 * flight, false on every other flee pass. Read by tests.
	 *
	 * WHY `LastFleeGoal` IS NOT ENOUGH: it is zero both when the hold stops the
	 * flight and when both moves fail, and a world built for a test has no
	 * navigation system, so there every move fails or reports it is already at
	 * its goal. Measured 2026-09-26; recorded in docs/DECISIONS.md.
	 */
	bool bLastFleeHeld = false;

	/** How many times it has told its pawn to attack. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	int32 AttacksOrdered = 0;

	/**
	 * Where its last thinking pass sent it in its War squad's formation, or zero when that pass gave it no place. Slice
	 * S3a, 2026-12-13. READ BY TESTS, WHICH CHECK WHERE A MEMBER IS SENT AND NOT WHERE ITS BODY WALKS TO: a world built for
	 * a test has no navigation system, so no walk is made there. The owner's play is the check of the walking.
	 */
	FVector FormationGoal = FVector::ZeroVector;

	/**
	 * How many walks it has ordered, through `MoveTo`, whether or not the walk could be made. Read by tests: a world built
	 * for a test has no navigation system, so a walk's status there is never "moving" (measured in window cs-w1,
	 * 2026-11-27), and this is what says the brain ordered one. The walking Corrupted Sentinel's test reads it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	int32 MovesOrdered = 0;

	/**
	 * Which entry of the pawn's EnemyAbilities it would use against a target at
	 * the given distance, or -1 for none of them.
	 *
	 * -1 MEANS THE ORDINARY ATTACK, not "do nothing". The ordinary attack has no
	 * cooldown, so an enemy in reach always has something to do; an enemy out of
	 * reach with nothing available keeps walking.
	 *
	 * SEPARATE FROM Think SO A TEST CAN ASK IT DIRECTLY, at any distance, with
	 * any cooldown state, without arranging a world in which that distance
	 * happens. It is the same split ChooseRoamTarget makes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|AI")
	int32 ChooseAbility(float DistanceCm) const;

	/**
	 * The nearest living enemy of `Driven`'s, other than `Target`, inside the reach of its basic attack ability, or null.
	 * For a creature that `SwingsAtWhatIsInReach` (fix/warlord-play-1).
	 */
	static AActor* NearestOtherWithinBasicReach(const class ACataclysmCharacterBase* Driven, const AActor* Target);

	/**
	 * For a creature that `SwingsAtWhatIsInReach`, with `Target` out of its reach: its basic attack, begun on the nearest
	 * other enemy in that attack's reach. Idle when it starts nothing. Asked by `Think` after `UseAbilitiesOn` on its
	 * target chose nothing; public so a test can ask it with the target it names.
	 */
	ECataclysmBrainAction SwingAtWhatIsInReach(class ACataclysmCharacterBase* Driven, AActor* Target);

	/**
	 * For a creature that needs free floor behind it (`ACataclysmEnemyCharacter::NeedsRoomBehindCm`) and has too little as it would
	 * face `Target` from here: orders it to walk on towards them, and answers true. False, with nothing ordered, for every other
	 * creature, for one that is pinned or held, and where less floor lies ahead than is missing behind, so that it never goes to
	 * and fro. Asked by `Think` below a wind-up already running and before an attack is chosen.
	 */
	bool WalksOnForRoomBehind(class ACataclysmCharacterBase* Driven, AActor* Target);

	/**
	 * For a creature that circles its target before one of its attacks (`ACataclysmEnemyCharacter::CirclePlaceFor`):
	 * sends it to the next place round them, facing the way it runs. Idle for a creature that is not circling, and
	 * nothing is ordered. Asked by `Think` after `UseAbilitiesOn` chose nothing, so an attack no longer held back comes
	 * first; public so a test can ask it with the target it names.
	 */
	ECataclysmBrainAction CircleRoundTo(class ACataclysmCharacterBase* Driven, AActor* Target);

	/** Where `CircleRoundTo` last sent it. For the tests. */
	FVector LastCirclePlace = FVector::ZeroVector;

	/**
	 * How near its next place counts as reached while it circles, in centimetres. It is sent a new place each thinking
	 * pass, further round than it can run in one, so this only stops it treading on the spot at the last of them.
	 */
	static constexpr float CircleAcceptanceRadiusCm = 30.0f;

	/** Whether that ability has finished cooling down. Read by tests. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|AI")
	bool IsAbilityReady(int32 Index) const;

	/**
	 * The line a Cataclysm arena boss's brain says as it chooses, once its attack interval has run: what it chose, or
	 * nothing, at what distance, and for each ability of its present phase whether it was ready, cooling down and for
	 * how long, or out of range and what its range is. `Chosen` is `INDEX_NONE` for nothing. The coordinating
	 * session's ruling, 2026-12-05: the owner's sixth Psyker fight could not say why it never began Dive. Said by
	 * `UseAbilitiesOn` for an arena boss only, and at most once each `ChoiceLineRepeatSeconds` while the choice is the
	 * same. PUBLIC FOR TESTS.
	 */
	FString AbilityChoiceLine(float DistanceCm, int32 Chosen) const;

	/** The shortest time between two of those lines that name the same choice: a choice repeats each thinking pass
	 *  while the creature turns, and nothing is chosen each pass while nothing is in range. */
	static constexpr float ChoiceLineRepeatSeconds = 2.0f;

	/** The text that begins it. */
	static const TCHAR* AbilityChoicePrefix;

	/**
	 * Whether a wind-up that lands at `LandsAt` is due at world time `Now`.
	 *
	 * AT ITS OWN LENGTH, NOT ON THE NEXT THINKING PASS. Issue #2808, the owner's
	 * choice of 2026-11-21: "each one lands exactly on time instead of waiting
	 * up to a quarter second extra". Until then a wind-up was counted in
	 * quarter-second thinking passes and rounded up (issue #413), so the Brute's
	 * 1.4 second stomp landed at 1.5 and the Succubus's 1.3 second bolt at 1.5.
	 *
	 * WHAT #413 COUNTED FOR, AND WHY THIS KEEPS IT. Comparing the clock on a
	 * thinking pass turned a frame of timer overshoot into a whole quarter
	 * second for a telegraph sitting exactly on a pass boundary, so #413 counted
	 * passes instead. That coin toss came from checking four times a second.
	 * `LandWindUpIfDue` checks every frame, so the overshoot is at most one
	 * frame whatever the telegraph's length, and nothing rounds to a pass.
	 *
	 * A MILLISECOND OF TOLERANCE, `WindUpLandingToleranceSeconds`, so a deadline
	 * stored as a float is met by a clock that reached it: a test that moves the
	 * clock by exactly the wind-up lands it, deterministically. Never early by
	 * more than that millisecond.
	 *
	 * Static and public so a test can check the comparison without a world.
	 */
	static bool IsWindUpDue(float Now, float LandsAt);

	/** See `IsWindUpDue`. One millisecond: far under a frame at any rate the game runs. */
	static constexpr float WindUpLandingToleranceSeconds = 0.001f;

	/**
	 * Land the wind-up in progress if it is due, and do nothing otherwise.
	 *
	 * CALLED EVERY FRAME FROM `ACataclysmEnemyCharacter::Tick`, which is what
	 * makes an attack land at its own length rather than on the next thinking
	 * pass. Issue #2808. A test calls it by hand after moving the clock, because
	 * no automation test ticks a world.
	 *
	 * IT DOES NOT LAND ONE THE CREATURE CAN NO LONGER MAKE. Dead, unable to act
	 * or fleeing, it leaves the wind-up for `Think`, whose next pass abandons it
	 * in the order it always has.
	 *
	 * @return whether it landed one
	 */
	bool LandWindUpIfDue();

	/** Which ability it is winding up, or -1. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	int32 WindingUpAbility = -1;

	/** Whom the wind-up began on, when that is not its target: the one its basic attack swings at instead. */
	TWeakObjectPtr<AActor> WindUpStruckInstead;

	/** Whether the wind-up under way was ordered by a rule (`BeginOrderedAttack`), so it lands on `WindUpStruckInstead`. */
	bool bWindUpOrderedByARule = false;

	/** True only while it chooses a basic attack at what is in its reach: `ChooseAbility` then offers no other. */
	bool bChoosingTheBasicAttackOnly = false;

	/**
	 * World seconds at which the ability being wound up lands. Read by tests.
	 *
	 * THE WIND-UP'S OWN LENGTH AFTER IT BEGAN, AND IT LANDS THEN. Issue #2808;
	 * see `IsWindUpDue`. Until then a count of thinking passes, rounded up,
	 * decided the landing and this was only a backstop (issue #413). The count,
	 * `WindUpPassesLeft`, was removed with the rounding.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	float WindUpLandsAt = 0.0f;

	/**
	 * Where the ability being wound up was aimed when it started.
	 *
	 * FIXED AT THE START AND NOT FOLLOWED, which is the design rule that makes
	 * walking out of a telegraph work: "the area is fixed when the wind-up
	 * starts and does not follow the player".
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	FVector WindUpAimedAt = FVector::ZeroVector;

	/**
	 * The ground marker drawn for the wind-up in progress, or null.
	 *
	 * ON THE CONTROLLER RATHER THAN ON THE CHARACTER, and that is what makes
	 * every enemy telegraph rather than only the ones that remember to. The
	 * controller already owns the whole wind-up: it decides which ability
	 * starts, fixes the point it is aimed at, knows when it lands, and knows
	 * when a stun abandons it. A character's BeginEnemyAbilityWindUp is a hook a
	 * subclass may override without calling its parent -- the Brute's does --
	 * so drawing from there would be a rule each enemy could silently opt out
	 * of.
	 *
	 * WEAK, because the marker carries its own lifespan as a backstop and can
	 * go away underneath this.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	TWeakObjectPtr<ACataclysmTelegraphMarker> WindUpMarker;

	/** How many abilities it has used. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|AI")
	int32 AbilitiesUsed = 0;

	/**
	 * The same point, moved straight down (or up) onto the walking surface under
	 * it.
	 *
	 * WHY EVERYTHING GOES THROUGH ONE FUNCTION. Issue #471. A character's actor
	 * location is its capsule centre -- 96 cm up for the player, 110 for a Brute
	 * -- and an aim point is a place on the GROUND. Before this, each marker
	 * flattened the aim point for itself and the thing the marker promised did
	 * not, so the Brute's lobbed rock ended its flight a metre above the circle
	 * that had been drawn for it. Two expressions that have to agree will stop
	 * agreeing; one expression cannot.
	 *
	 * THE SURFACE UNDER THE POINT, NOT THE CREATURE'S OWN FLOOR, since issue
	 * #2878: `CataclysmEffectPlacement::FloorSurfaceUnder`. It was the creature's
	 * capsule bottom, which put the point up to 60 cm inside the exit stairs
	 * under a target standing on them. Where no surface is found -- a test world
	 * with no geometry, a point over the void -- it is still the creature's
	 * capsule bottom, as it always was.
	 */
	static FVector FloorUnder(const ACataclysmCharacterBase* Driven,
							  const FVector& Point);

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The possessed pawn as the class this controller knows how to drive. */
	ACataclysmCharacterBase* Body() const;

private:
	/**
	 * WHAT A MINION OR THRALL A PLAYER COMMANDS ATTACKS, chosen by threat: slice M2 of the minion threat build, ruled by
	 * the owner on 2026-12-09 (`UCataclysmMinionThreat`), with a pick of each minion's own since 2027-01-01. Asked by
	 * `ChooseTarget` in place of the nearest-first search, below a taunt, a Quarry order, an enemy that hit the player and
	 * a gadget's own rows.
	 *
	 * Each candidate scores w0 x Own + wHalf x Minion / most Minion + w1 x Player / most Player, the three weights
	 * triangles on the lean D: w0 is 1 at 0 and 0 from a half, wHalf 1 at a half and 0 at 0 and 1, w1 0 up to a half and
	 * 1 at 1. Own is 1 for the 0 end's enemy alone, THIS MINION'S OWN PICK: the nearest to it of the enemies within
	 * `NearPlayerMetres` of the player; with none, while the player walks, of those within `LeashResumeCm` of a point
	 * `LeadAheadCm` along its velocity, NOT the cursor (the owner: the cursor is for movement only); with none, of those
	 * within `ReachCm` of the player; with none, while the player does not travel, of those within its own notice. It
	 * keeps the one it has while that one still fits, unless somebody stands near the player and its own does not, or it
	 * has still to walk there and another is nearer by a fifth.
	 *
	 * ONLY AS MANY GO FOR ONE ENEMY AS IT TAKES (`UCataclysmMinionThreat::IsFullFor`): a full one is left out while any
	 * other is not; with all full, it is asked as if there were room, so nobody stands idle.
	 *
	 * The candidates are the 0 end's enemy, which its own search bounds, and the `UCataclysmMinionThreat::Scored` entries
	 * with the most threat and the current target, each alive, hostile, and within `ReachCm` of the player or, while the
	 * player does not travel, within the minion's own notice of the minion: a minion does not ignore an enemy beside it
	 * because its player is far away (the coordinating session's judgement, 2026-12-09). The current target's score is
	 * multiplied by `UCataclysmMinionThreat::Stickiness`. Null with no candidate.
	 *
	 * @param Player  the player whose table it reads, from `UCataclysmMinionThreat::PlayerSideOf`
	 * @param ReachCm how far from the player a candidate may be: `LeashResumeCm` while the player travels, the
	 *                follower's notice otherwise
	 * @param bPlayerTravels whether the player travels (`IsCommanderTravelling`), when the minion's own reach is not used
	 */
	AActor* ChooseByThreat(const ACataclysmCharacterBase* Driven, const AActor* Player, float ReachCm,
						   bool bPlayerTravels) const;

	/** Why the last choice fell as it did, for `NoteTheChoice`. Null for a reason that line has no word for. */
	mutable const TCHAR* ChosenBecause = nullptr;

	/**
	 * One `UCataclysmMinionThreat::ChoiceLogPrefix` line when a follower of a player that walks takes another target than
	 * `CurrentTarget`, so a play log can be measured (2027-01-01). Asked before `CurrentTarget` is set.
	 */
	void NoteTheChoice(const ACataclysmCharacterBase& Driven, const AActor* Target) const;

	/**
	 * Roam, or stand still if this character does not roam.
	 *
	 * The whole of what Think does when there is nothing to chase. Separate
	 * only so that Think stays readable as four cases rather than three cases
	 * and a paragraph.
	 */
	ECataclysmBrainAction Roam();

	/**
	 * Walk back to whoever commands this creature, or Idle if nobody does.
	 *
	 * WHAT WAS WRONG. A summoned imp with nothing in sight stood where it was
	 * summoned for the rest of its twenty seconds. The project owner reported
	 * it on 2026-09-09 playing a Ritualist in a Horde dungeon -- "minions
	 * aren't following me" -- and issue #1517 is that report. Chasing already
	 * worked; there was nothing to do between fights.
	 *
	 * IT REACHES A THRALL AS WELL AS A MINION, because it asks
	 * `UCataclysmCommand::CommanderOf`, which answers for both: a minion names
	 * its summoner and a thrall names its owner. Nothing else in the project
	 * spawns a character with an owner, so an ordinary monster has no
	 * commander and reaches `Roam` exactly as it did before.
	 *
	 * A DEPLOYED GADGET IS REFUSED, AND THE REFUSAL IS THE POINT. A bolt
	 * turret, a ballista and a spike trap are the same C++ class as an imp,
	 * so a follow added without asking would make traps walk.
	 * `StaysWhereItIsPut` is what separates them and it comes from the type's
	 * move speed in `game/Data/MinionTypes.csv` rather than from the skill's
	 * Shape column, for two reasons recorded in `docs/DECISIONS.md`: the thing
	 * that walks is the creature rather than the skill that placed it, and
	 * Subjugate is Shape=Summon while creating no minion at all.
	 *
	 * TESTING THE FLAG RATHER THAN THE WALK SPEED IS DELIBERATE. A gadget's
	 * speed is zero, so ordering it to walk would move it nowhere and a test
	 * that only watched its position could not fail. Refusing here means the
	 * brain reports `Idle` rather than `Following`, which a test can see.
	 *
	 * IT OUTRANKS ROAMING. A creature with somebody to follow has somewhere to
	 * be, and wandering a circle around where it was summoned instead is what
	 * this replaces.
	 *
	 * WHILE A PLAYER MOVES IT WALKS TO THE LEAD POINT (`LeadPointFor`) INSTEAD, with the same distances, when `bMayLead`.
	 * The leash passes false: a minion walking back goes to its commander, as issue #2998 ruled.
	 *
	 * WITHIN `FollowDistanceCm` IT STOPS, unless its commander's walk is carrying the goal along (`IsCarriedByTheWalk`):
	 * then it walks on beside it at its commander's own speed. Issue #3023; see `IsKeepingPace`.
	 */
	ECataclysmBrainAction FollowCommander(ACataclysmCharacterBase* Driven, bool bMayLead = true);

	/**
	 * The leash, issue #2998. For a minion that walks and has a commander (a summon, a thrall, a permanent raise; not a
	 * gadget, which stays where it is put): past `LeashBreakCm` it drops its target and any wind-up or charge and walks
	 * back, noticing nobody, until within `LeashResumeCm`, walking at `LeashReturnSpeedShare` of the greater of its
	 * commander's walking and travel speeds meanwhile. One log line when it breaks off, naming the speed it was given
	 * and its commander's travel speed, and one when it resumes.
	 *
	 * IT IS NEVER PLACED BESIDE ITS COMMANDER. The owner, 2026-12-02 (issue #3039): "I don't want the minion leash to
	 * teleport your minions to you." Until then a minion 40 m behind, or one no nearer for 3 s, was placed there.
	 *
	 * WHY A GAP BETWEEN THE TWO DISTANCES: a minion that turned back at one distance would turn again the moment it
	 * crossed it, running back and forth, which Last Epoch patched out of its minions in Season 3 (`docs/DECISIONS.md`).
	 *
	 * ONE THAT CANNOT GET BACK ATTACKS WHAT IS BESIDE IT, issue #3024: see `AttackWhileHeldOnTheWayBack`.
	 *
	 * @return true when the leash acted this pass and `LastAction` says what it did
	 */
	bool LeashToCommander(ACataclysmCharacterBase* Driven);

	/**
	 * A returning minion that has not moved `LeashHeldCm` in `LeashHeldSeconds` attacks the nearest enemy in its reach,
	 * its basic attack only, while the walk back stays asked for. It stops as soon as it has moved that far.
	 *
	 * WHY. Issue #3024, the owner, 2026-12-02: "My skelly mages seem to be dumb and get stuck staring at walls for entire
	 * floors." A returning minion notices nobody, and one shut in by enemies cannot walk either. In the owner's logs of
	 * 2026-12-18 to 2026-12-21 a returning minion stood for four seconds or more 68 times, the longest 67 s, and an
	 * enemy struck it in 67 of them.
	 */
	void AttackWhileHeldOnTheWayBack(ACataclysmCharacterBase* Driven);

	/** Whether the guide's last move to the exit was accepted, so a refusal is logged once after it. #3005. */
	bool bGuideMoveAccepted = true;

	/** `ChooseTarget` without the five seconds: whom a taunt, an order, a floor's rule or the search gives it now. */
	AActor* ChooseFromWhatIsThere() const;

	/** Whether this body keeps whom it noticed at all: an enemy that notices anybody, and not the Reaper or a Cataclysm
	 *  arena's boss, which choose the player by rules of their own, nor anything a player commands or a gadget. */
	bool KeepsWhomItNoticed() const;

	/** Whether no wall stands between it and `Whom`, middle to middle, as the Corrupted Sentinel asks for its shot. */
	bool HasAClearLineTo(const ACataclysmCharacterBase& Whom) const;

	/** Whether `Whom` is within what it notices from where it stands: its notice distance, or for a boss its whole room. */
	bool IsWithinItsNotice(const ACataclysmCharacterBase& Whom) const;

	/** Whether what it chose keeps it from forgetting: `Whom`, or anybody else hostile, within its notice and seen. */
	bool KeepsFromForgetting(const ACataclysmCharacterBase& Whom) const;

	/** Whether it is a boss in a room or an arena and `Whom` stands in the same one (`docs/Cataclysm_GDD_v2.md`). */
	bool SharesItsRoomWith(const ACataclysmCharacterBase& Whom) const;

	/**
	 * Keep `Whom` for `ForgetsAfterSeconds`. With `bByItself`, because this enemy saw it or was struck by it, and only
	 * when it had noticed nobody, it calls the enemies near it, once. One that was called calls nobody, so one arrow
	 * cannot bring a whole floor (the coordinating session, 2026-12-23).
	 */
	void Notice(AActor* Whom, bool bByItself);

	/** Whether it flees, is stunned, knocked down, pinned or held, and so cannot look round for whom it noticed. */
	static bool CannotLook(const ACataclysmCharacterBase& Driven);

	/** Every enemy within `CallsWithinCm` with a clear line to this one, and hostile to `Whom`, notices `Whom` too. */
	void CallThoseNear(AActor* Whom) const;

	/** Whether `Whom` is alive, shows itself and may be chosen by this enemy, however far off it is. */
	bool MayGoAfter(class ACataclysmCharacterBase* Whom) const;

	/** Whoever struck it in the last `ForgetsAfterSeconds` and may still be chosen, or null. */
	AActor* StruckLatelyBy() const;

	/** Who struck it last, and the world's seconds at which that is forgotten. Not saved. */
	TWeakObjectPtr<AActor> StruckBy;
	double StruckForgottenAtSeconds = -1.0;

	/** Whom it noticed last, and the world's seconds at which it forgets it. Not saved: a floor loaded starts unaware. */
	TWeakObjectPtr<AActor> NoticedLast;
	double ForgetsAtSeconds = -1.0;

	/** Whether the guide's last move was a step on the floor's grid, so that step's log line is written once. #3005. */
	bool bGuideWalksTheGrid = false;

	/** Whether `LeaveTheCrowdAsTheGuide` has run for this brain's guide, so the brain asks it once. */
	bool bGuideLeftTheCrowd = false;

	/** Whether `Point` lands on this world's navigation mesh within a cell across and 2.5 m up and down. #3005. */
	bool IsOnTheNavigationMesh(const FVector& Point) const;

	/** True while the leash holds this brain's minion walking back. */
	bool bReturningToCommander = false;

	/** Whether the last follow was beside a goal its commander's walk carries along. See `IsKeepingPace`. */
	bool bKeepingPace = false;

	/**
	 * THE LEASH'S TWO LOG LINES, issue #3024 and the owner's report of 2026-12-02 that minions stop moving after a
	 * floor change. "Minion leash, still returning: ..." every `LeashReportSeconds` while a minion walks back, and
	 * "Minion leash, not closing: ..." once when a returning minion gains less than `LeashNotClosingCm` on its
	 * commander in `LeashNotClosingSeconds`. Both carry what the brain, its path follower and its crowd agent say.
	 */
	static constexpr float LeashReportSeconds = 2.0f;
	static constexpr float LeashNotClosingSeconds = 5.0f;
	static constexpr float LeashNotClosingCm = 100.0f;

	/**
	 * What the last `MoveTo` answered, read only once `bAnyMoveAsked` is true, and the world time of the last one accepted
	 * (-1 before any). EMPTY-BRACED AND NOT `Failed`: this header sees the enum only as `AIController.h` declares it, with
	 * no enumerators; `Navigation/PathFollowingComponent.h` defines them, and the build failed on `Failed` (window
	 * followers-w1, 2026-12-03).
	 */
	EPathFollowingRequestResult::Type LastMoveResult = {};
	bool bAnyMoveAsked = false;
	float LastMoveAcceptedAt = -1.0f;

	/** When the next "still returning" line is due, and the window the "not closing" line measures. */
	float LeashNextReportAt = 0.0f;
	float LeashProgressSince = 0.0f;
	float LeashProgressFromCm = 0.0f;
	bool bLeashNotClosingSaid = false;

	/** A returning minion is held when it has not moved this far in this long. See `AttackWhileHeldOnTheWayBack`. */
	static constexpr float LeashHeldSeconds = 1.0f;
	static constexpr float LeashHeldCm = 100.0f;

	/** Where a returning minion was when it last got a metre further, when that was, and whether its line was said. */
	FVector LeashHeldFrom = FVector::ZeroVector;
	float LeashHeldSince = 0.0f;
	bool bLeashHeldSaid = false;

	/** Starts the held clock again from `Where`. */
	void NoteLeashProgressFrom(const FVector& Where);

	/** The nearest living enemy `IsInReach` of `Driven` that it has a clear shot at, or null. */
	static AActor* NearestEnemyInReach(const ACataclysmCharacterBase* Driven);

	/**
	 * Its ordinary attack at `Target`, when its attack interval has passed: the end of `Think`, and what a held minion
	 * does on its way back. It neither turns nor stops the creature.
	 */
	ECataclysmBrainAction OrderTheOrdinaryAttack(ACataclysmCharacterBase* Driven, AActor* Target);

	/** Writes one leash line, `Lead` first, with every field the two lines carry. */
	void ReportTheLeash(const ACataclysmCharacterBase* Driven, const AActor* Commander, float DistanceCm,
						const TCHAR* Lead) const;

	/** Starts the two lines' clocks when a minion breaks off, and writes either line when it is due. */
	void WatchTheLeash(const ACataclysmCharacterBase* Driven, const AActor* Commander, float DistanceCm,
					   bool bJustBrokeOff);

	/**
	 * Take the possessed body out of the crowd when the crowd did not take it in,
	 * so it walks as every creature walked before crowds rather than not at all.
	 * Issue #761. Called once, at the end of `OnPossess`.
	 *
	 * WHY IT IS NEEDED. A crowd-following component that registered with a crowd
	 * manager stays in crowd mode, and in crowd mode nothing moves it but the
	 * crowd's own velocity, which the manager applies only to agents its Detour
	 * crowd holds. Two cases leave it registered and not held, and both would
	 * leave the creature standing for ever: a level with a navigation system and
	 * no navigation mesh (the crowd has nothing to simulate on, so the chase's
	 * straight-line fallback, which this file keeps on purpose for a broken
	 * level, would stop working), and a crowd already holding `MaxAgents`
	 * creatures (`game/Config/DefaultEngine.ini`).
	 *
	 * NOTHING HAPPENS WITHOUT A CROWD MANAGER, which is every world from
	 * `UWorld::CreateWorld`; the component has already switched itself off there.
	 */
	void LeaveTheCrowdIfItWasNotTakenIn();

	FTimerHandle ThinkTimer;

	/**
	 * World seconds at the last attack, so the interval can be honoured. As of when that attack was due, if it was made
	 * at the first thought since; see `LateByAThought`.
	 */
	float LastAttackTime = 0.0f;

	/**
	 * How long before `Now` something due at `DueAt` could have been done, when this is the first thought since; nought
	 * when it was due earlier than that, or is not due yet.
	 *
	 * WHY. The brain thinks each `ThinkIntervalSeconds`, so an attack is made at the first thought after it is due. Until
	 * 2026-12-22 the next interval was counted from that thought, which rounded every attack interval and every cooldown up
	 * to a whole number of thoughts: a Mote with 0.80 s between attacks made one a second. Counted from when the attack was
	 * due, the average is the stated interval, as the player's held attack has it (`ACataclysmPlayerController::TrySwing`).
	 * ONE DUE EARLIER THAN THE LAST THOUGHT waited for something else, its target's distance or its own turning, and is
	 * counted from now, so no attack is ever owed. A frame is allowed on top, because a thought runs with the first frame
	 * after its time.
	 */
	float LateByAThought(float DueAt, float Now) const;

	/** How late the wind-up under way began, by the attack interval and by its ability's cooldown. */
	float WindUpIntervalLateSeconds = 0.0f;
	float WindUpCooldownLateSeconds = 0.0f;

	/** False until the first attack, so the first one is never made to wait. */
	bool bHasAttacked = false;

	/**
	 * World seconds at which each ability was last used, indexed as
	 * EnemyAbilities is. Grown to fit on first use.
	 *
	 * A LARGE NEGATIVE START, so that every ability is off cooldown when a
	 * creature spawns rather than all of them waiting out one cooldown from a
	 * world time of zero. Using zero would have been the obvious choice and
	 * would make a Brute spawned into a fresh world unable to stomp for its
	 * first five seconds.
	 */
	TArray<float> AbilityLastUsedAt;

	/** Start each ability far enough in the past to be ready immediately. */
	static constexpr float NeverUsed = -1000000.0f;

	/** When it last said `AbilityChoiceLine`, and what that line chose; below nought until the first. */
	float LastChoiceLineAt = -1000000.0f;
	int32 LastChoiceLineChosen = INDEX_NONE;
	bool bHasSaidAChoice = false;

	/**
	 * Carry on a wind-up already in progress, landing it if it is due.
	 *
	 * Called before the target search, because a committed attack finishes
	 * whether or not what it was aimed at is still there.
	 *
	 * @return true when it handled this pass, so Think should stop.
	 */
	bool ContinueWindUp(ACataclysmCharacterBase* Driven);

	/**
	 * Where an ability is aimed: the one point its marker is drawn at and its
	 * own code is given.
	 *
	 * TWO ANSWERS, AND THE SHAPE DECIDES WHICH. Issue #491.
	 *
	 * For a Strike or a Projectile it is the target's feet, which is what every
	 * ability in the project meant by an aim point before a charge existed.
	 *
	 * FOR A MOVEMENT ABILITY IT IS THE FAR END OF THE CHARGE, taken along the
	 * creature's facing at its full range. A charge is committed and runs the
	 * whole distance, ending past whatever it was aimed at, so aiming it at the
	 * target would draw a lane that stops short of where the creature actually
	 * finishes.
	 *
	 * ONE POINT RATHER THAN TWO, which is the rule issue #471 established after
	 * a marker and the attack it warned of were computed separately and drifted
	 * apart by a metre.
	 */
	static FVector AimPointFor(const ACataclysmCharacterBase* Driven,
							   const AActor* Target,
							   const FCataclysmEnemyAbility& Ability);

	/**
	 * Draw the ground marker for an ability that is starting its wind-up.
	 *
	 * Does nothing for an ability whose shape has no marker, and nothing for one
	 * whose marked area is under the design's one metre floor. Both are ordinary
	 * outcomes rather than failures; see ACataclysmTelegraphMarker.
	 */
	void ShowWindUpMarker(ACataclysmCharacterBase* Driven,
						  const FCataclysmEnemyAbility& Ability);

	/**
	 * Take the wind-up's marker away.
	 *
	 * Called when the attack lands and when a stun abandons the wind-up. Safe
	 * when there is no marker, which is most of the time.
	 */
	void DismissWindUpMarker();

	/** Aims, marks, shows and announces a wind-up whose index and moment are already set: the brain's own and an ordered one. */
	void BeginTheWindUp(ACataclysmCharacterBase* Driven, AActor* Target, int32 Chosen, const FCataclysmEnemyAbility& Ability);

	/**
	 * Give `Marker`, the circle a LOBBED ability drew where it comes down, to the shot `Driven` has just let go of, so
	 * the circle stays until the shot lands. Issue #3217. The shot is the lobbed `ACataclysmProjectile` `Driven` owns
	 * that is not in `ShotsBefore`, the list `ShotsOwnedBy` took before it fired, and holds no circle yet. Its
	 * lifespan backstop becomes the shot's flight plus a thinking interval, so the circle's whole life is the wind-up,
	 * the flight and one interval. With no such shot -- the creature threw nothing -- the circle is taken away at
	 * once, as it always was.
	 *
	 * NOT FOUND BY ITS AGE. This first looked for a shot whose time since creation was at most zero, and missed one
	 * whenever the world's clock, a double, was not exactly a float: `AActor::CreationTime` is a float, so the
	 * difference came out at a few hundred-millionths of a second. The Brute's test let go at 3.7500000238 s and its
	 * rock read 0.000000024 s old. A list taken before the throw does not depend on the clock.
	 */
	void HandLobWarningToItsShot(ACataclysmCharacterBase* Driven, ACataclysmTelegraphMarker* Marker,
		const TArray<const class ACataclysmProjectile*>& ShotsBefore);

	/** Every projectile `Driven` owns that is in the world now. See `HandLobWarningToItsShot`. */
	static TArray<const class ACataclysmProjectile*> ShotsOwnedBy(const ACataclysmCharacterBase* Driven);

	/** Start an ability if one is in range and off cooldown. */
	ECataclysmBrainAction UseAbilitiesOn(ACataclysmCharacterBase* Driven,
										 AActor* Target, float DistanceCm);

public:

	/**
	 * Abandons the wind-up under way, if any, and takes its marker down: the attack it warned of will not land. For a
	 * creature that stops what it was doing for a reason of its own -- the Psyker splitting into its bodies (issue
	 * #3037, P3) -- since a marker left up would warn of an attack that never comes. Safe with no wind-up.
	 */
	void CancelWindUp();

	/**
	 * Begins the ability at `Index` on `Target` at once because a RULE ordered it, in the place of whatever this creature was
	 * winding up: its cooldown, its attack interval and the distance are not asked. The movement and the wind-up are the
	 * ability's own, and it lands on `Target` wherever that stands then. Both clocks count from the landing, so its next own
	 * attack waits its interval. 2026-12-23; called by `ACataclysmEnemyCharacter::StrikeAsARuleOrders` alone.
	 *
	 * @return false, with nothing changed, for an ability without a wind-up: the caller then lands it itself
	 */
	bool BeginOrderedAttack(int32 Index, AActor* Target);

	/**
	 * How far off a creature may be pointed and still be counted as facing its
	 * target, in degrees.
	 *
	 * DERIVED, NOT PICKED. The widest a directional attack may miss by and still
	 * cover what it was aimed at is set by the attack's own geometry: at a range
	 * of R with a marked half-width of W, being off by an angle A displaces the
	 * marked area by R * sin(A), so the target leaves it once
	 * sin(A) > W / R. The Brute's rock throw is the longest-ranged directional
	 * attack in the project at 1000 cm with a 210 cm half-width, which gives
	 * 12.1 degrees. This is 10, which clears it with a little to spare.
	 *
	 * `Cataclysm.Enemy.TheFacingToleranceCoversEveryDirectionalAbility` checks
	 * every ability of every enemy against its own geometry, so an attack added
	 * later that is longer-ranged or narrower than the rock throw fails rather
	 * than quietly firing while pointed away from what it is aimed at.
	 *
	 * IT CANNOT BE ZERO. A creature turns a whole number of degrees per frame
	 * and a target moves between frames, so "exactly facing" is a condition that
	 * would come true only by coincidence and the creature would turn for ever.
	 */
	static constexpr float FacingToleranceDegrees = 10.0f;

	/**
	 * Whether this ability has to be pointed at anything to be worth using.
	 *
	 * ONLY A PROJECTILE DOES, of the shapes any enemy has today. A Strike marks
	 * a circle around the creature itself: the Brute's Stomp is written
	 * `Angle=360` in `sim/cataclysm_sim/enemy_abilities.py` and the reason given
	 * there is that a ring "stops the answer to a Brute being stand behind it
	 * and ignore the marker". Making a ring wait to be faced would hand that
	 * answer straight back, so a Strike must never require facing.
	 *
	 * ONE THAT LAYS ITS LANE OR ITS CIRCLE AHEAD OF ITSELF says so (`FCataclysmEnemyAbility::bTurnsFirst`). 2026-12-24.
	 *
	 * Public and static so a test can ask the question without a world.
	 */
	static bool AbilityNeedsFacing(const FCataclysmEnemyAbility& Ability);

	/**
	 * The angle between where the creature is pointed and where the target is,
	 * in degrees, ignoring height.
	 *
	 * HEIGHT IS IGNORED FOR THE SAME REASON REACH IGNORES IT. Facing is a
	 * floor-plane question and capsule centres sit at different heights, so a
	 * 3D angle would report a Brute standing against the player as pointed
	 * downward at them rather than at them.
	 *
	 * Returns 0 when either actor is missing, which reads as "facing" and is the
	 * safe direction: a missing actor must not leave a creature turning for ever.
	 */
	static float DegreesOffTarget(const AActor* Driven, const AActor* Target);

protected:

	/**
	 * Point the creature at the target and let it turn there at its own rate.
	 *
	 * HOW THIS WORKS, BECAUSE THE OBVIOUS ROUTE SILENTLY DOES NOTHING.
	 * `AAIController::SetFocus` is the usual way to make an AI look at
	 * something, and it would have no effect here: `SetFocus` is only read by
	 * `AAIController::UpdateControlRotation`, which runs from the controller's
	 * `Tick`, and this controller sets `PrimaryActorTick.bCanEverTick = false`
	 * because it thinks on a timer instead. Nothing would ever turn.
	 *
	 * So the control rotation is set directly. `UCharacterMovementComponent::
	 * PhysicsRotation` reads `Controller->GetDesiredRotation()`, which is
	 * `GetControlRotation()`, and turns toward it by `RotationRate * DeltaTime`
	 * every movement tick. That gives smooth turning at the creature's designed
	 * rate with no per-frame work in this class, and the rotation only has to be
	 * refreshed on a thinking pass.
	 *
	 * `bOrientRotationToMovement` OVERRIDES `bUseControllerDesiredRotation` in
	 * `PhysicsRotation`, in that order, so the two are swapped rather than both
	 * set. See `FaceTravelDirection` for the other half.
	 */
	void FaceTarget(ACataclysmCharacterBase* Driven, const AActor* Target);

	/**
	 * Go back to facing whichever way the creature is walking.
	 *
	 * Called whenever it starts moving again, because the constructor's setting
	 * is what makes a walking monster point where it is going, and `FaceTarget`
	 * turns it off.
	 */
	void FaceTravelDirection(ACataclysmCharacterBase* Driven);

	/**
	 * Whether the anchor has been recorded. Distinct from the anchor being the
	 * zero vector, which is a legitimate place to stand.
	 */
	bool bHasRoamAnchor = false;

};
