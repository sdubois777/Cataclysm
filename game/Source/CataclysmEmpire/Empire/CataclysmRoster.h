// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "UObject/Object.h"
#include "CataclysmRoster.generated.h"

/**
 * The eight Cataclysms, from `docs/Cataclysm_GDD_v2.md` section III.
 *
 * WHY THIS EXISTS AT ALL. Until issue #1357 the empire layer had no notion of
 * which Cataclysm was running: no enum, no active list, and no field on
 * `FCataclysmDungeon` saying which one sent it. Two rules the project owner had
 * already given could not be built because of it -- a Quest dungeon's spawn
 * chance "should depend on the Cataclysm", and the Cataclysm dungeon unlocks
 * when half the ACTIVE Cataclysms have had their objectives met. A rule keyed on
 * a thing with one reachable value is not a rule.
 *
 * `None` IS A REAL VALUE AND MEANS "NOBODY SAID". A dungeon built by hand in a
 * test, or one from before this enum existed, carries it, and it counts towards
 * no Cataclysm's objectives. It is NOT one of the eight and never appears in an
 * active set. `Dungeon.source` in `sim/cataclysm_sim/engine.py` is the same
 * field with the same unassigned value, spelt as an empty string.
 *
 * THE ORDER OF THESE VALUES MEANS NOTHING, which is the one thing about it that
 * is easy to get wrong. `sim/cataclysm_sim/config.py` says so of its own
 * `CATACLYSM_ROSTER` in as many words: the project owner ruled on 2026-09-06
 * that a character draws its own order, so a Cataclysm's position here is not
 * "when it is added". `UCataclysmRoster::OrderFor` is what draws. What the
 * numbers ARE fixed by is the same rule as `ECataclysmDungeonType`: a save or a
 * data table row stores the number, so inserting a Cataclysm in the middle later
 * would change what an existing value means. Add to the end.
 */
UENUM(BlueprintType)
enum class ECataclysmType : uint8
{
	None        = 0,
	Demonic     = 1,
	Death       = 2,
	War         = 3,
	Pestilence  = 4,
	Famine      = 5,
	Celestial   = 6,
	Chaos       = 7,
	Void        = 8	UMETA(DisplayName = "The Void"),
};

/**
 * Which Cataclysms a campaign faces, what each of them asks for, and how many
 * of them have to be finished.
 *
 * A PORT OF `cataclysm_order_for`, `active_cataclysms_for` in
 * `sim/cataclysm_sim/engine.py` and `TuningConfig.active_cataclysm_count`,
 * `quest_objectives_for` and `cataclysms_required` in
 * `sim/cataclysm_sim/config.py`. Like every other constant in this module the
 * simulation is the original and this is the copy;
 * `tools/tests/test_the_cataclysm_dungeon_unlocks_at_half.py` compares the two
 * and also compares both against `docs/Cataclysm_GDD_v2.md`.
 *
 * WHAT IS NOT PORTED, named so the scope is not argued later:
 *
 *   - **The eight attack patterns.** The model gives each Cataclysm its own
 *     shape of wave -- a Death wave is a swarm of shallow dungeons, a Celestial
 *     one a handful of deep ones -- and weights how much of a wave each active
 *     Cataclysm contributes by that shape. This module knows WHICH Cataclysms
 *     are active and nothing about how they differ, so
 *     `UCataclysmEmpireRun::RollCataclysm` draws uniformly. Issue #53.
 *   - Nothing about the 123 dungeon modifiers. `UCataclysmDungeonModifierRules`
 *     pools them across the active Cataclysms, exactly as the model does, and
 *     reads `ActiveCataclysms` off the run to do it. Issue #41.
 *   - **The Quest dungeon spawn rate.** The owner ruled it "should depend on the
 *     Cataclysm" and the rule is still not derived; issue #1357 owns it. What
 *     this class removes is the reason it COULD not be built, not the work.
 */
UCLASS()
class CATACLYSMEMPIRE_API UCataclysmRoster : public UObject
{
	GENERATED_BODY()

public:
	/** How many Cataclysms there are. `config.CATACLYSM_ROSTER` has eight. */
	static constexpr int32 Count = 8;

	/**
	 * All eight, in declaration order, which means nothing. See the enum.
	 *
	 * `None` IS NOT IN IT. It is the unassigned value and not a Cataclysm.
	 */
	static const TArray<ECataclysmType>& All();

	/**
	 * The Cataclysms that are built in the game, which a character draws before any other.
	 *
	 * THE PROJECT OWNER'S RULING OF 2026-11-26, verbatim: "yeah only draw the ones that are built. It's kinda pointless
	 * to test stuff that isn't even in the game." Until it, `OrderFor` shuffled all eight alike, so a new character
	 * usually began against a Cataclysm with nothing behind it -- the owner's Death character drew Famine.
	 *
	 * DEMONIC, DEATH AND WAR ARE BUILT. War was in the list as first built and was taken out the same day, the owner
	 * play-testing: "it put me in the war cataclysm, which as far as i'm aware is not built yet". On 2026-12-03 the
	 * owner, asked whether War should count as built now, chose "Count War as built now", and it is in the list again.
	 * It still has no creatures of its own: a War dungeon is filled with the Demonic ones, dealing War damage. A saved
	 * run keeps the Cataclysms its record stores;
	 * a run begun any other way -- a new character's, or a loaded character's whose run could not be read -- draws
	 * from this list, since `OrderFor` reads it each time, and so does the one Cataclysm the run after a win adds
	 * (`ActiveAfterAWin`). The run after a win keeps the won run's Cataclysms and the run after a loss keeps the lost
	 * run's, whatever this list says by then: ruled 2026-12-05. Until then this said a character's next new run draws
	 * from this list, which is how a run begun while War was off it was paid for War when it was won.
	 *
	 * ADDING ONE WHEN IT IS BUILT IS ONE LINE in `CataclysmRoster.cpp`'s list. `config.BUILT_CATACLYSMS` in
	 * `sim/cataclysm_sim/config.py` is the model's copy, and
	 * `tools/tests/test_only_built_cataclysms_are_drawn_first.py` holds the two equal.
	 *
	 * THE ORDER OF THIS LIST MEANS NOTHING, as `All`'s does not: `OrderFor` reads only whether a Cataclysm is in it.
	 */
	static const TArray<ECataclysmType>& Built();

	/** Whether this Cataclysm is in `Built`. `None` is not. */
	static bool IsBuilt(ECataclysmType Cataclysm);

	/**
	 * How many Cataclysms are active at once at this difficulty tier.
	 *
	 * THE DIFFICULTY TIER IS THE COUNT. `docs/Cataclysm_GDD_v2.md`, Game Start:
	 * a character faces one Cataclysm at first and every boss defeated adds one
	 * more, "so the player will eventually face all eight simultaneously". A
	 * port of `TuningConfig.active_cataclysm_count`, including its clamp: a tier
	 * outside 1..8 is held to the range rather than asked for a ninth
	 * Cataclysm.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 ActiveCountFor(int32 DifficultyTier);

	/**
	 * The order this character adds Cataclysms in, all eight of them.
	 *
	 * **THE BUILT ONES COME FIRST**, in the order the draw gave them, and the unbuilt ones after them, also in the
	 * order the draw gave them: the project owner's ruling of 2026-11-26 (see `Built`). So a tier no higher than
	 * `Built().Num()` faces only built Cataclysms, and a tier that needs more takes unbuilt ones after them. HOW: the
	 * whole roster is shuffled exactly as before the ruling, then split, keeping each part's order. Each part is
	 * therefore a uniform shuffle of itself, the seed alone still decides everything, and if every Cataclysm were
	 * built the order would be the one drawn before the ruling.
	 *
	 * THE SEED IS THE CHARACTER, which is the whole of why this is drawn rather
	 * than fixed. The project owner ruled on 2026-09-06, verbatim, "if they are
	 * on t3 with demonic/war/death they restart with those same cataclysms", so
	 * replaying a run at the same seed must meet the same Cataclysms and the
	 * same seed one tier higher must meet those plus one. Drawing from the seed
	 * gives both. `cataclysm_order_for` in `sim/cataclysm_sim/engine.py` has the
	 * argument in full.
	 *
	 * **IN THE GAME THE SEED IS THE CHARACTER RECORD'S** since issue #1324 slice
	 * 6a: `UCataclysmCharacterSave::CataclysmOrderSeed`, drawn once when the
	 * character is made and handed to `UCataclysmEmpireRun::BeginForCharacter`.
	 * Until then every run passed its own clock-drawn seed here, so a character's
	 * next run met whatever the clock drew.
	 *
	 * **IT DRAWS FROM ITS OWN STREAM AND NOT FROM THE RUN'S**, which is a port
	 * of the model's private generator and is here for the model's own stated
	 * reason: taking these draws from the run's stream would shift every later
	 * draw, so a change to how many Cataclysms are active would silently re-roll
	 * the whole campaign -- every wave, every depth, every city lost.
	 *
	 * IT DOES NOT REPRODUCE THE MODEL'S SEQUENCE and does not claim to.
	 * `random.Random` seeded from a string and `FRandomStream` are different
	 * generators, so seed 7 draws a different order in each. What is ported is
	 * the shape -- a uniform draw over the eight, keyed only on the seed, with
	 * the built ones then moved to the front -- and uniformity within each part
	 * is the model's stated ASSUMPTION rather than a design decision. Issue
	 * #1338 carries whether any ordering should be constrained.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<ECataclysmType> OrderFor(int32 Seed);

	/** The Cataclysms this campaign faces: the first `ActiveCountFor` of its draw. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<ECataclysmType> ActiveFor(int32 Seed, int32 DifficultyTier);

	/**
	 * The Cataclysms the run after a win faces: the won run's `Won`, in their order, and then the first of today's
	 * `OrderFor(Seed)` that `Won` does not hold, until there are `ActiveCountFor(DifficultyTier)`. Ruled by the
	 * coordinating session on 2026-12-05 from `docs/Cataclysm_GDD_v2.md`, section II, Ending a Run, the paragraph led by
	 * "What a failed run costs is the run: the empire and the tier.": "Only defeating the boss dungeon adds a Cataclysm
	 * to the next run."
	 *
	 * WHY NOT `ActiveFor` AT THE NEW TIER, as until that day. `OrderFor` reads the built list each time (`Built`), so a
	 * draw made after that list changed can name different Cataclysms from those the won run faced: a run begun while
	 * War was off the list faced Demonic, and the same seed's draw at tier 2 once War was back began with War and could
	 * leave Demonic out. Only the Cataclysm added reads today's draw.
	 *
	 * - EVERY CATACLYSM ALREADY HELD, which is tier 8's case: nothing is added, so the same eight in the same order.
	 * - AN EMPTY `Won`, which only a malformed record holds: `ActiveFor(Seed, DifficultyTier)`, today's draw.
	 * - A `Won` LONGER THAN THE COUNT, which only a malformed record holds either: cut to the count.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static TArray<ECataclysmType> ActiveAfterAWin(const TArray<ECataclysmType>& Won, int32 Seed, int32 DifficultyTier);

	/**
	 * How many quest dungeons this Cataclysm asks the player to clear.
	 *
	 * THE COUNTS DIFFER AND THAT IS DELIBERATE. `docs/Cataclysm_GDD_v2.md`
	 * section XI states all eight, and the project owner was asked whether to
	 * keep them or settle on one number and answered "Keep the per-Cataclysm
	 * numbers". A port of `TuningConfig.quest_objectives_for`.
	 *
	 * `None` ASKS FOR NOTHING, because it is not a Cataclysm. Nothing can be
	 * completed by it: it never appears in an active set, and the unlock rule
	 * only ever reads the active set.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 QuestObjectivesFor(ECataclysmType Cataclysm);

	/**
	 * How many quest dungeons this Cataclysm asks for in a run that faces `Faced` Cataclysms: the design count
	 * (`QuestObjectivesFor`) divided by the square root of `Faced`, rounded up.
	 *
	 * THE PROJECT OWNER RULED IT ON 2026-12-06, the count rule of the per-Cataclysm bosses (`docs/DECISIONS.md`, the
	 * entries of #3186 and #3189): ceil(count / sqrt(Cataclysms faced)). A 10 asks for 10, 8, 6, 5, 5, 5, 4, 4 at one
	 * to eight faced; an 8 for 8, 6, 5, 4, 4, 4, 4, 3; a 5 for 5, 4, 3, 3, 3, 3, 2, 2.
	 *
	 * `Faced` IS THE NUMBER THE RUN BEGAN FACING (`UCataclysmEmpireRun::ActiveCataclysms.Num()`), confirmed by the
	 * coordinating session on 2026-12-07. It is clamped to 1 .. `Count`. `None` asks for nothing, as in
	 * `QuestObjectivesFor`. A port of `TuningConfig.quest_objectives_needed`.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 QuestObjectivesNeededFor(ECataclysmType Cataclysm, int32 Faced);

	/**
	 * How many of the active Cataclysms must be finished to open the Cataclysm
	 * dungeon.
	 *
	 * HALF, ROUNDED UP. The project owner ruled it on 2026-09-06, verbatim:
	 *
	 *     "what if we did something a bit more creative. For instance something
	 *     like, you have to meet the quest objectives for half of the cataclysms
	 *     you're facing in order to unlock the cataclysm dungeon. So if you're
	 *     facing 4, you have to complete 2 quests, 8 would be 4. For odd numbers
	 *     do something like 3 you need 2, 5 you need 3, 7 you need 4? Since what
	 *     quest dungeons spawn during a surge, if any, is random, this might
	 *     make it a bit more interesting."
	 *
	 * Every worked example is the ceiling of a half -- 3 to 2, 4 to 2, 5 to 3,
	 * 7 to 4, 8 to 4 -- so that is what this computes, as `(N + 1) / 2` in
	 * integer arithmetic.
	 *
	 * **THE ODD COUNTS ARE THE ONLY ONES THAT PROVE WHICH WAS BUILT.** Floor and
	 * ceiling agree at 4 and at 8 and disagree at 3, 5 and 7, so a test that
	 * exercises only the owner's even examples says nothing about whether the
	 * rounding is right. `Cataclysm.Roster.HalfRoundsUpAtEveryOddCount` is the
	 * one that does.
	 *
	 * AT ONE ACTIVE CATACLYSM IT IS ONE. Half of one rounded down is none, which
	 * would open the boss before the player had cleared anything; the ceiling
	 * gives one, and the rule then reduces to the single count the design
	 * already describes at difficulty tier 1.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static int32 CataclysmsRequiredFor(int32 ActiveCount);

	/**
	 * What the design calls this Cataclysm.
	 *
	 * THE SPELLING IS THE MODEL'S KEY and not the display name, so
	 * `tools/tests/test_the_cataclysm_dungeon_unlocks_at_half.py` can join the
	 * two sides of the port by name. That is why The Void is `Void` here while
	 * the enum's `UMETA(DisplayName)` says "The Void": the design document uses
	 * the article and `config.CATACLYSM_ROSTER` does not.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Empire")
	static FName NameFor(ECataclysmType Cataclysm);

	/**
	 * A run's seed, scrambled, so a second stream keyed on it is not a copy of
	 * the first.
	 *
	 * WHY IT IS NEEDED AT ALL. `FRandomStream` is a linear congruential
	 * generator: two streams initialised with neighbouring numbers produce
	 * closely related first draws, and a stream initialised with `Seed + 1` is
	 * exactly the stream the run of seed `Seed + 1` uses. Deriving a second
	 * stream by adding to the seed therefore makes one run's Cataclysm draws a
	 * copy of the next run's wave draws, which is a correlation nobody asked
	 * for and which a test comparing two runs could easily trip over.
	 *
	 * KNUTH'S MULTIPLICATIVE HASH, AND IT IS LINEAR. `Salt` makes the uses'
	 * seeds different, but `(Seed + Salt * Offset) * Mix + Offset` gives two
	 * salts of one seed a FIXED DISTANCE APART for every seed, and two streams a
	 * fixed distance apart draw related numbers. The run's Cataclysm stream and
	 * modifier stream were seeded this way until issue #2749's placement seeding
	 * slice, which put them, and every other stream that was derived from a
	 * related seed, through `CataclysmSeedMix::Mix`.
	 *
	 * STILL USED, AND SAFE THERE, as ruled on 2026-11-19: `OrderFor`, whose one
	 * stream a character is the only stream made from that seed this way, so
	 * there is no second stream for it to be related to; and two seeds that are
	 * not streams, the run's Stalker seed and its walk seed mask, which reach a
	 * stream only through `CataclysmSeedMix::Mix` or
	 * `FCataclysmFloorGenerator::SeedForFloor`. Left unchanged so the Unreal
	 * tests whose seeds were chosen for their Cataclysm orders keep them.
	 */
	static int32 MixedSeed(int32 Seed, int32 Salt);

	/** The salt `OrderFor` uses. */
	static constexpr int32 OrderSalt = 1;

	/**
	 * The salt `UCataclysmEmpireRun::RollCataclysm`'s stream uses.
	 *
	 * DIFFERENT FROM `OrderSalt` so that a campaign's order and its per-dungeon
	 * draws are not the same sequence read twice.
	 */
	static constexpr int32 WaveSalt = 2;

	/**
	 * The salt `UCataclysmEmpireRun::ModifierStream` uses.
	 *
	 * A THIRD STREAM FOR THE SAME REASON THE SECOND ONE EXISTS. Drawing a
	 * dungeon's modifiers from the run's main stream would consume one number
	 * per modifier and shift every later draw, so the same seed would land
	 * different waves on different cities at different depths than it did before
	 * issue #41's modifier slice -- and every fixed-seed test measuring
	 * something else would start failing for a reason that has nothing to do
	 * with what it measures. `CataclysmStream` carries the argument in full.
	 */
	static constexpr int32 ModifierSalt = 3;
};

/**
 * FOR TESTS ONLY: `UCataclysmRoster::Built` answers `Instead` while one of these is alive, and its own list again once
 * the last is gone. Nothing in the game makes one.
 *
 * WHY IT EXISTS. A test that begins a run from a fixed seed faces whatever that seed draws, and the built list decides
 * the draw's front. When War left the built list (the owner, 2026-11-26: "it put me in the war cataclysm, which as far
 * as i'm aware is not built yet"), nine tests whose seeds had faced War began facing Demonic or Death, whose waves,
 * Quest dungeons and modifiers follow their own rules, and failed on things that have nothing to do with what they
 * measure. Each now holds one of these naming the list it was written against, so its run is the one it checked.
 *
 * Nested scopes restore in order: each remembers the list it replaced.
 */
struct CATACLYSMEMPIRE_API FCataclysmBuiltCataclysmsForTests
{
	explicit FCataclysmBuiltCataclysmsForTests(const TArray<ECataclysmType>& InInstead);
	~FCataclysmBuiltCataclysmsForTests();

	/**
	 * Whether a test holds one now. `CataclysmTestRun::FBuiltAsWritten` (`Tests/CataclysmTestRun.h`) keeps the list an
	 * outer test already holds rather than replacing it with its own. Issue #2928.
	 */
	static bool IsHeld();

	FCataclysmBuiltCataclysmsForTests(const FCataclysmBuiltCataclysmsForTests&) = delete;
	FCataclysmBuiltCataclysmsForTests& operator=(const FCataclysmBuiltCataclysmsForTests&) = delete;

private:
	TArray<ECataclysmType> Instead;
	const TArray<ECataclysmType>* Replaced = nullptr;
};
