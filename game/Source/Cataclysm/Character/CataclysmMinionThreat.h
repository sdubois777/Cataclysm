// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmMinionThreat.generated.h"

class ACataclysmCharacterBase;
class ACataclysmEnemyController;

/** Which of a player's two threat values a deed raises. */
enum class ECataclysmThreatAgainst : uint8
{
	/** Against the player itself. */
	Player,
	/** Against one of the minions or thralls the player commands. */
	Minions,
};

/** One enemy's two threat values, or a table's totals of them, at one moment. */
struct CATACLYSM_API FCataclysmThreat
{
	float AgainstPlayer = 0.0f;
	float AgainstMinions = 0.0f;

	float Total() const { return AgainstPlayer + AgainstMinions; }
};

/**
 * ONE THREAT TABLE: each enemy that has acted against its holder, with its two threat values. The minion threat design,
 * `docs/Proposal_Minion_Threat.md`, ruled by the owner on 2026-12-09. Since 2026-12-18 a player's table holds only
 * threat against the player and each minion's own table only threat against that minion; one table may still hold both,
 * as a test's does.
 *
 * FADING IS WORKED OUT WHEN A VALUE IS READ. Each entry keeps the moment it last changed, and a value read later is
 * halved for every `HalfLifeSeconds` since then, so nothing runs between reads.
 *
 * A PLAIN STRUCT THAT IS GIVEN THE TIME, rather than one that reads a world's clock, so the arithmetic can be tested
 * with no world. `UCataclysmMinionThreat` below keeps one per player and passes the world's time.
 */
struct CATACLYSM_API FCataclysmThreatTable
{
	/** A table keeping up to `UCataclysmMinionThreat::Kept` entries. */
	FCataclysmThreatTable();

	/** The most entries this table keeps: `UCataclysmMinionThreat::Kept` for a player's, `MinionKept` for a minion's. */
	int32 Capacity;

	/** Adds `Amount` to `Enemy`'s value against `Against`, after fading what it held to `Now`. */
	void Add(AActor* Enemy, ECataclysmThreatAgainst Against, float Amount, double Now);

	/** `Enemy`'s two values at `Now`, nought for an enemy the table does not hold. */
	FCataclysmThreat Read(const AActor* Enemy, double Now) const;

	/** The sum of every entry's two values at `Now`. */
	FCataclysmThreat Totals(double Now) const;

	/**
	 * THE LEAN, D in the design: 0 with no threat, toward 0.5 when only the minions are threatened, toward 1 when the
	 * player is. D = (0 x R + 0.5 x M + 1 x P) / (R + M + P), where P and M are the totals against the player and
	 * against the minions and R is `RestWeight`, which pulls D toward 0 when little is happening.
	 */
	float Lean(double Now) const;

	/**
	 * THE LEAN OF ONE MINION, since 2026-12-18: P is `PlayerTable`'s total against the player, shared by every minion the
	 * player commands, and M is `MinionTable`'s total against the minion, that minion's own. Either may be null, which
	 * counts as nought. `Lean` is this with one table passed as both.
	 */
	static float LeanOf(const FCataclysmThreatTable* PlayerTable, const FCataclysmThreatTable* MinionTable, double Now);

	/**
	 * Up to `Count` living entries with the most total threat at `Now`, most first, each with its two values. What a
	 * minion's choice scores: the cap of 16 that bounds a think's work.
	 */
	void Strongest(double Now, int32 Count, TArray<TPair<AActor*, FCataclysmThreat>>& Out) const;

	/** How many entries the table holds, faded ones included until something drops them. */
	int32 Num() const { return Entries.Num(); }

	/** `Value`, last changed at `Since`, as it stands at `Now`. */
	static float Faded(float Value, double Since, double Now);

private:
	struct FEntry
	{
		float AgainstPlayer = 0.0f;
		float AgainstMinions = 0.0f;
		double Seconds = 0.0;
	};

	/** Drops dead, destroyed and faded entries, then the lowest totals while the table is past `Kept`. */
	void Trim(double Now, int32 Room);

	TMap<TWeakObjectPtr<AActor>, FEntry> Entries;
};

/**
 * EVERY PLAYER'S MINION THREAT TABLE in this world and what feeds it, the enemies that hit the player, and how many
 * minions go for one enemy. `ACataclysmEnemyController::ChooseFromWhatIsThere` and its `ChooseByThreat` read them.
 *
 * WHAT BUILDS THREAT, each a play-test value the coordinating session ruled on 2026-12-09:
 *
 *   an enemy's blow on the player, landed, blocked or evaded        10   against the player
 *   an enemy begins an attack aimed at the player (its wind-up)       5   against the player
 *   an enemy stands within 4 m of the player                     2 a second   against the player
 *   an enemy's blow on a minion or thrall the player commands         4   against the minions
 *   an enemy begins an attack aimed at one of them                    2   against the minions
 *
 * A DAMAGE OVER TIME TICK IS NOT A BLOW HERE, nor is damage converted to bleed, which names nobody. A poison ticking
 * eight times a second would otherwise weigh eight blows a second, against the design's ordering of deeds.
 *
 * A PLAYER'S TABLE AND EACH OF ITS MINIONS' OWN, since the owner's request of 2026-12-18 (`MinionTableOf`): a deed
 * against the player goes in the player's table, which every minion the player commands reads; a deed against a minion
 * or thrall goes in that one's own table, which no other minion reads. An enemy summoner's creatures are not the
 * player's, and a deployed machine is not a minion, so a deed against either changes nothing here.
 */
UCLASS()
class CATACLYSM_API UCataclysmMinionThreat : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ The numbers, play-test values ruled by the coordinating session on 2026-12-09. None is derived from a source.

	static constexpr float BlowOnPlayer = 10.0f;
	static constexpr float AttackBegunAtPlayer = 5.0f;
	static constexpr float NearPlayerPerSecond = 2.0f;
	static constexpr float NearPlayerMetres = 4.0f;
	static constexpr float BlowOnMinion = 4.0f;
	static constexpr float AttackBegunAtMinion = 2.0f;
	static constexpr float HalfLifeSeconds = 3.0f;
	static constexpr float RestWeight = 5.0f;
	/** An entry whose two values have both faded below this is dropped. */
	static constexpr float DropBelow = 0.1f;
	/** The most entries one player's table keeps; past it, the lowest total goes. */
	static constexpr int32 Kept = 32;
	/**
	 * The most entries one minion's own table keeps (2026-12-18, approved by the coordinating session): few enemies
	 * strike one minion at a time.
	 */
	static constexpr int32 MinionKept = 8;
	/** How often the nearness pass runs, in seconds: four times a second. */
	static constexpr float NearnessPassSeconds = 0.25f;
	/**
	 * GUARD THE MASTER, slice M3 (2026-12-09), the owner's "Double threat + damage": "Enemies that hit you build twice
	 * the threat with your minions". A blow on a player holding `DoubleThreatStat` above nought builds this many times
	 * `BlowOnPlayer`. Blows only, as the text says; an attack begun is not doubled (the coordinating session's ruling).
	 */
	static constexpr float GuardTheMasterBlowMultiplier = 2.0f;
	/**
	 * How much threat against the player an enemy must hold for Guard the Master's damage to count it as an enemy "with
	 * threat against you" (`target_has_threat_against_you`): the table's own floor, below which it drops an entry.
	 */
	static constexpr float CountsAgainstYouAbove = DropBelow;
	/** The stat Guard the Master states on the player, whose blows on it then build double threat. On at any point. */
	static const TCHAR* DoubleThreatStat;

	/** A minion's current target scores this many times its own score, so it does not keep switching. Slice M2. */
	static constexpr float Stickiness = 1.25f;
	/** The most table entries one minion's choice scores. Slice M2. */
	static constexpr int32 Scored = 16;

	/**
	 * EVERY ENEMY THAT HIT THE PLAYER IS ANSWERED BY ITS NEAREST FEW (2027-01-01). The owner, 2026-12-18: "if an enemy
	 * hits you they instantly come back to kill it". How long an enemy's last blow on the player counts. A blow counts
	 * landed, blocked or evaded, as the table counts it; a tick of damage over time does not.
	 */
	static constexpr float RetaliationSeconds = 4.0f;

	/** The same, for a player holding Guard the Master (`DoubleThreatStat`), which the ruling lengthens to 8 seconds. */
	static constexpr float GuardTheMasterRetaliationSeconds = 8.0f;

	/** How many enemies that hit one player are remembered at once; the one whose blow is oldest goes. A judgement. */
	static constexpr int32 MostRetaliators = 8;

	/**
	 * The enemy `Minion` attacks because it hit `Player`, or null (2027-01-01). Of every enemy that hit the player within
	 * `RetaliationSecondsFor`, lives, stands within the leash's break distance of the player, and is not full for this
	 * minion (`IsFullFor`): the one it has already (`Current`), or the nearest to ITSELF. Null when each of them has its
	 * few: the minion is not needed there.
	 *
	 * @param MayTake what else the caller asks of one before it is taken
	 */
	AActor* RetaliationTargetFor(const AActor* Player, const ACataclysmCharacterBase* Minion, const AActor* Current,
								 TFunctionRef<bool(const AActor*)> MayTake) const;

	// ---- Places: only as many minions go for one enemy as it takes. 2027-01-01 ---------------------------------------
	//
	// The owner, from play: "they move in a herd and they all attack the same thing at all times". In their log of that
	// day 80% of the minions that struck in one second struck one and the same enemy. The numbers are the coordinating
	// session's judgements: no game was found that publishes how its minions spread over enemies.

	/** What each change of a minion's target writes to the log, so a play log can be measured. */
	static const TCHAR* ChoiceLogPrefix;

	static constexpr int32 PlacesRoundACommon = 3;
	static constexpr int32 PlacesRoundAnElite = 4;
	static constexpr int32 PlacesRoundALegendary = 6;
	static constexpr int32 PlacesRoundAHerald = 9;
	/** A Boss, a Cataclysm arena's boss, and whatever is no enemy creature with a rank. */
	static constexpr int32 NoLimitOfPlaces = MAX_int32;

	/** A minion counts as this much nearer to the enemy it has already, so that two do not trade a place to and fro. */
	static constexpr float NearerToItsOwnCm = 200.0f;

	/** How many minions of one player go for `Enemy`: by its rank. */
	static int32 PlacesRound(const AActor* Enemy);

	/**
	 * Whether `Enemy` is FULL for `Minion`: at least `PlacesRound` other followers of `Player` that walk have it as their
	 * target and stand nearer to it. So the nearest few take it, in whatever order they think. NEVER FULL FOR ONE IT
	 * THREATENS: a minion may always fight what strikes it (its own table, above `DropBelow`).
	 */
	bool IsFullFor(const ACataclysmCharacterBase* Minion, const AActor* Player, const AActor* Enemy) const;

	/** How many followers of `Player` that walk have `Enemy` as their target, `Except` not counted. */
	int32 HowManyGoFor(const AActor* Enemy, const AActor* Player, const AActor* Except = nullptr) const;

	/**
	 * Whether `Enemy` is a weapon of War's siege whose edge is farther from `Player` than the leash's resume distance. NO MINION OF HIS GOES TO
	 * ONE, neither because it hit him nor by its threat: it shoots across the field and never comes, so they would leave him for it. Nearer
	 * than that it is an enemy like any other. A Quarry order, which he gives himself, still sends them.
	 */
	static bool IsAWeaponTooFarFrom(const AActor* Enemy, const AActor* Player);

	/** `RetaliationSeconds`, or `GuardTheMasterRetaliationSeconds` for a player holding Guard the Master. */
	static float RetaliationSecondsFor(const AActor* Player);

	/** This world's tables, or null in a world that has no subsystems. */
	static UCataclysmMinionThreat* In(const UWorld* World);

	/**
	 * A blow by `Attacker` on `Target`, heard by `UCataclysmCombatEvents::NoteBlow` for landed, blocked and evaded
	 * blows alike. Changes nothing unless `Target` is a player or a minion or thrall a player commands, and `Attacker`
	 * is hostile to it.
	 */
	static void NoteBlow(AActor* Attacker, AActor* Target);

	/** `Attacker` has begun an attack aimed at `Target`: its wind-up has started. The same sides as `NoteBlow`. */
	static void NoteAttackBegun(AActor* Attacker, AActor* Target);

	/** `Player`'s table, or null when nothing has acted against that player or its minions. */
	const FCataclysmThreatTable* TableOf(const AActor* Player) const;

	/** `Enemy`'s two values in `Player`'s table now. */
	FCataclysmThreat ThreatOf(const AActor* Player, const AActor* Enemy) const;

	/** `Player`'s lean now: see `FCataclysmThreatTable::Lean`. 0 for a player with no table. */
	float LeanFor(const AActor* Player) const;

	/**
	 * `Minion`'s own table: each enemy's threat against that minion alone, or null when nothing has acted against it.
	 * EACH MINION OR THRALL HAS ITS OWN, since the owner's request of 2026-12-18: "each individual minion should have it's
	 * own dynamic threat tracker. It makes them play better and prevents minions spawning immediately rushing to help the
	 * one minion getting attacked". A minion summoned later starts with none.
	 */
	const FCataclysmThreatTable* MinionTableOf(const AActor* Minion) const;

	/** `Enemy`'s threat against `Minion` in `Minion`'s own table now; `AgainstPlayer` is always nought. */
	FCataclysmThreat MinionThreatOf(const AActor* Minion, const AActor* Enemy) const;

	/** What `Minion`'s choice reads of `Enemy`: against `Player` from the player's table, against it from its own. */
	FCataclysmThreat ThreatFor(const AActor* Player, const AActor* Minion, const AActor* Enemy) const;

	/** `Minion`'s lean now: `FCataclysmThreatTable::LeanOf` of `Player`'s table and `Minion`'s own. */
	float LeanFor(const AActor* Player, const AActor* Minion) const;

	/**
	 * The enemies `Minion`'s choice scores: the strongest `Scored` of `Player`'s table and the strongest `MinionKept` of
	 * `Minion`'s own, each once, with the two values `ThreatFor` gives. No other minion's table is read: no minion
	 * defends another (the coordinating session, 2026-12-18).
	 */
	void StrongestFor(const AActor* Player, const AActor* Minion, TArray<TPair<AActor*, FCataclysmThreat>>& Out) const;

	/**
	 * THE NEARNESS PASS: every enemy within `NearPlayerMetres` of each player gains `NearPlayerPerSecond` times
	 * `Seconds` against that player. `Tick` runs it every `NearnessPassSeconds`; public so a test can run it once.
	 */
	void RunNearnessPass(float Seconds);

	/**
	 * Whose table a deed against `Target` goes in, and which value it raises: the player itself, or a minion or thrall
	 * whose chain of command reaches a player. Null for anything else, a deployed machine included. Public since slice
	 * M2, whose choice asks it which player's table a minion reads.
	 */
	static AActor* PlayerSideOf(const AActor* Target, ECataclysmThreatAgainst& OutAgainst);

	/** Forgets every table. For tests. */
	void ForgetAllForTest()
	{
		Tables.Reset();
		MinionTables.Reset();
		Retaliations.Reset();
	}

	/**
	 * Forgets which enemies hit each player, and keeps the threat tables. For a test of the threat scale, which
	 * `RetaliationTargetFor` comes before: without it, any blow on the player decides the minion's choice by itself.
	 */
	void ForgetRetaliationsForTest() { Retaliations.Reset(); }

	//~ UTickableWorldSubsystem
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	/**
	 * Adds a deed's threat to the right table, if `Target` is on a player's side and `Attacker` is hostile to it: a deed
	 * against the player to the player's table, a deed against a minion or thrall to that one's own table.
	 */
	void Note(AActor* Attacker, AActor* Target, float OnPlayer, float OnMinion, bool bIsABlow);

	double Now() const;

	/** Each player's table, by player: threat against the player only, since 2026-12-18. */
	TMap<TWeakObjectPtr<AActor>, FCataclysmThreatTable> Tables;

	/** Each minion's or thrall's own table, by minion: threat against that minion only. Dropped when it dies. */
	TMap<TWeakObjectPtr<AActor>, FCataclysmThreatTable> MinionTables;

	/** Seconds gathered toward the next nearness pass. */
	float SinceNearnessPass = 0.0f;

	/** One player's record for `RetaliationTargetFor`: each enemy that hit it and when it last did, at most `MostRetaliators`. */
	struct FRetaliation
	{
		struct FHit
		{
			TWeakObjectPtr<AActor> Enemy;
			double Seconds = 0.0;
		};
		TArray<FHit> Hits;
	};
	/** Each player's retaliation record, by player. */
	TMap<TWeakObjectPtr<AActor>, FRetaliation> Retaliations;

	/** `Who` when it is alive, hit `Player` at `HitSeconds`, no longer ago than `Window`, and stands within reach; else null. */
	AActor* StillRetaliatedAgainst(const TWeakObjectPtr<AActor>& Who, double HitSeconds, const AActor* Player,
								   double Window) const;

	/** One follower that walks: a minion or thrall, a thrall's own creatures among them, and the brain that has its target. */
	struct FFollower
	{
		TWeakObjectPtr<const ACataclysmCharacterBase> Body;
		TWeakObjectPtr<const ACataclysmEnemyController> Brain;
	};

	/**
	 * `Player`'s living followers that walk. ONE WALK OF THE LEVEL'S CHARACTERS FOR ALL PLAYERS AND A WHOLE FRAME, made
	 * again when the target lists are (`UCataclysmTargetCandidates::PresentLists`). Whom each goes for is read live.
	 */
	const TArray<FFollower>& FollowersOf(const AActor* Player) const;

	/** What `FollowersOf` keeps, and the build of the target lists it belongs to. */
	mutable TMap<TWeakObjectPtr<const AActor>, TArray<FFollower>> Followers;
	mutable int32 FollowersBuiltAt = INDEX_NONE;
};
