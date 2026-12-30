// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "CataclysmWarlordCharacter.generated.h"

/**
 * THE WARLORD, THE WAR CATACLYSM'S BOSS (`docs/Proposal_War_Cataclysm_Boss.md`, accepted). A Gatekeeper by class, as both
 * other Cataclysm bosses are, so it keeps the Gatekeeper's stat row, its phase machinery, its hit reactions and its clip
 * player; everything it does is its own.
 *
 * SLICE L1a OF ITS FIRST LIFE (100% to 66%): its body and helm, the sword chain, Guard, Deflect and its phase thresholds.
 * SLICE L1b: Shield Charge, and the crash into a gate that strips Guard, read from the colosseum the War arena's slice
 * W3 built (`ACataclysmDungeonFloor::FindColosseum`).
 * SLICE L2: the Volley, which two sections of the stands fire on the quarter of the sand the player stands in and the
 * one opposite (`ACataclysmArenaStands`).
 * SLICE L3: Reforged, his second and third lives, and the Siege Standards.
 * SLICE L4: Make Way (row 7), Kingsfall (row 9), and the ability levels 1, 3 and 4 that contributions raise.
 */
UCLASS()
class CATACLYSM_API ACataclysmWarlordCharacter : public ACataclysmGatekeeperCharacter
{
	GENERATED_BODY()

public:
	ACataclysmWarlordCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void HandleDeath() override;
	virtual void HealthChanged() override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool ResolveBody(bool bIncludeAnimation = true) override;
	virtual void StartPendingWindUpClip() override;
	virtual void PlayPhaseChangeClip(float Seconds) override;
	virtual float DamageTakenShareFromItsOwnMechanics() const override;
	virtual float PhaseChangeLengthSeconds() const override { return ReforgeLeapSeconds + ReforgeStoneSeconds; }
	virtual bool TakesHordeAsMoreOfItsOwn() const override { return true; }

	/**
	 * ITS SHARE OF THE ARENA'S HEALTH MULTIPLE IS 0.6 FROM TIER 2, ruled by the coordinating session on 2026-12-30: in the
	 * owner's logs of tier 4 its fight took 90 seconds where the other three bosses took 14, 19 and 26, because its own
	 * mechanics keep it from being struck. With the whole multiple that fight would last about 8 minutes, with this about 4
	 * minutes 40 seconds; at tier 2 the whole multiple would give it 183,911 health and about 5 to 7 minutes. Tier 1, whose
	 * multiple did not rise, is not touched. Nobody has been measured against it at tiers 1 to 3. `docs/DECISIONS.md`, 2026-12-30.
	 */
	static constexpr float ShareOfTheArenasHealthFromSecondTier = 0.6f;
	virtual float ShareOfTheArenasHealth(int32 DifficultyTier) const override
	{
		return DifficultyTier >= 2 ? ShareOfTheArenasHealthFromSecondTier : 1.0f;
	}
	/** The owner's play of 2026-12-12: "the timing is off". Every clip and every blow is logged (fix/warlord-play-1). */
	virtual bool LogsItsClipsAndBlows() const override { return true; }
	/** The owner, 2026-12-12: "a good sword swing against nearby enemies". His sword chain, at what is in its reach. */
	virtual bool SwingsAtWhatIsInReach() const override { return true; }
	/**
	 * THE SECOND AND THIRD SWINGS AND THE STANCE HOLD THE BRAIN, which starts nothing else and does not turn him. NOT THE
	 * FIRST SWING: the brain is winding that one up itself, and a wind-up the brain drops must not leave him held.
	 */
	virtual bool IsChannellingItsOwnAttack() const override
	{
		return ChainSwing > 0 || IsDeflecting() || IsCharging() || bHeldAfterCharge || bSecondLinePending || bSpinning
			|| KingsfallStage == EKingsfallStage::Blow;
	}
	/**
	 * SHIELD CHARGE IS TRIED FIRST: Deflect is chosen at the same range and comes first in the list. Judgement of L1b.
	 * KINGSFALL WHILE IT IS DUE (slice L4, ruling K1), when it is also the only ability `EnemyAbilities` lets be chosen.
	 */
	virtual int32 AbilityChosenFirst() const override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual float AttackReachCm() const override { return SwordChainRadiusCm; }
	virtual FString NameInsteadOfItsRow() const override { return WarlordName; }
	virtual bool SendsBackAShot(const class ACataclysmProjectile& Shot) override;

	/** What the boss bar and the arena line call it. */
	static const TCHAR* WarlordName;

	// ----------------------------------------------------------------------
	// Its body (measured 2026-12-11 with tools/measure_greystone_clips.py)
	// ----------------------------------------------------------------------

	static const TCHAR* WarlordMeshPath;
	static const TCHAR* WarlordAnimationFolder;
	static const TCHAR* WarlordHelmPath;

	/** Half its height: the White Tiger skin is 205.5 cm tall in its reference pose, measured. */
	static constexpr float WarlordCapsuleHalfHeight = 102.8f;

	/**
	 * JUDGEMENT: 60 cm. The measured box is 152.5 by 169.3 cm, but it holds the sword and the shield out in front of him,
	 * and a capsule that wide would keep the player a metre from a body that is not there.
	 */
	static constexpr float WarlordCapsuleRadius = 60.0f;

	/** The bone the helm hangs on. */
	static const FName HelmBone;

	/** The socket on `head` where the eyes are, which the helm has to cover. */
	static const FName EyesSocket;

	/** The shield bone the stance's glow sits on. */
	static const FName ShieldBone;

	// ----------------------------------------------------------------------
	// Its abilities, in priority order (the basic attack last)
	// ----------------------------------------------------------------------

	/**
	 * THE VOLLEY COMES BEFORE THE SWORD CHAIN: the coordinating session's ruling of 2026-12-12 for slice L2. So within
	 * 3 m, with the Volley ready, he chooses the Volley. MAKE WAY COMES BEFORE IT TOO (ruling M1 of slice L4), or it
	 * would only ever start between 3 and 8 m; and KINGSFALL IS LAST, chosen only while it is due (ruling K1).
	 */
	enum : int32
	{
		DeflectAbility = 0,
		ShieldChargeAbility = 1,
		VolleyAbility = 2,
		MakeWayAbility = 3,
		SwordChainAbility = 4,
		KingsfallAbility = 5,
	};

	/** How many abilities he has. */
	static constexpr int32 AbilityCount = 6;

	/** A phase no fight reaches: an ability held back has it (the Death boss's `PhaseNeverReached`). */
	static constexpr int32 PhaseNeverReached = 1000;

	// ----------------------------------------------------------------------
	// His ability levels (slice L4; "every five contributions give an ability level, to four")
	//
	// A level counts as reached when `ContributedAbilityLevel` is at least it, as the Death boss reads its own (ruling
	// S1). Level 2, the charge's second line, is slice L5.
	// ----------------------------------------------------------------------

	/** "1 | The standards' salvos come 1.5 s apart, not 2.0". */
	static constexpr int32 QuickerSalvosAtLevel = 1;
	static constexpr float SalvoSpacingSecondsAtLevelOne = 1.5f;

	/** "3 | Guard is four stacks a life: 80% less with four". */
	static constexpr int32 FourGuardAtLevel = 3;
	static constexpr int32 MostGuardAtLevelThree = 4;

	/** "2 | Shield Charge turns at the wall and runs a second line, marked as the first ends" (slice L5). */
	static constexpr int32 SecondLineAtLevel = 2;

	/** "4 | Make Way lasts 5 seconds". */
	static constexpr int32 LongerMakeWayAtLevel = 4;
	static constexpr float MakeWaySpinSecondsAtLevelFour = 5.0f;

	/** The spacing of the salvos, the most Guard a life, and Make Way's spin, at the level he holds now. */
	float SalvoSpacingNow() const;
	int32 MostGuardNow() const;
	float MakeWaySpinSecondsNow() const;

	/**
	 * Gives him the Guard a higher level adds, once, when his level rises: contributions are given after he is made.
	 * Called from `Tick`. PUBLIC FOR TESTS.
	 */
	void ReadTheAbilityLevel();

	// ----------------------------------------------------------------------
	// Row 1: the sword chain
	// ----------------------------------------------------------------------

	/** Three swings, each its own cone, each struck where its own wind-up began. */
	static constexpr int32 SwordChainSwings = 3;

	/** "3 m" in the proposal's table, for every swing. */
	static constexpr float SwordChainRadiusCm = 300.0f;

	/** 150% of a Warlord hit, each swing. */
	static constexpr float SwordChainDamagePercent = 150.0f;

	/**
	 * THE PROJECT'S CONE RULE AT 3 m: 0.4 s and a second for every 3.5 m of reach, as Mind Lash's. EVERY SWING GETS THE
	 * WHOLE WARNING, the coordinating session's ruling of 2026-12-11, recorded as a judgement the owner can shorten after
	 * playing; the chain is three of them, 3.77 s.
	 */
	static constexpr float SwingWindUpSeconds = 0.4f + SwordChainRadiusCm / 100.0f / 3.5f;

	/** The cone of the first two swings and of the third, from the proposal's table. */
	static float SwingAngleDegrees(int32 Swing);

	/** Its clip, by the swing: `Attack_A_Med`, `Attack_B_Med`, `Attack_C_Med`. */
	static const TCHAR* SwingClipName(int32 Swing);

	/** When its clip's blade connects, measured 2026-12-11 (0.275, 0.242 and 0.284 s). */
	static float SwingStrikeSeconds(int32 Swing);

	/** How long into a swing's warning its clip starts, so the blade connects as the warning ends. Its rate is 1. */
	static float SwingClipDelaySeconds(int32 Swing);

	/** "1.5 s between attacks", the Psyker's, counted from the chain's last swing. */
	static constexpr float WarlordAttackIntervalSeconds = 1.5f;

	// ----------------------------------------------------------------------
	// Row 2: Shield Charge (slice L1b)
	// ----------------------------------------------------------------------

	/** "Every 8 s". */
	static constexpr float ShieldChargeCooldownSeconds = 8.0f;

	/** "When the player is further than 4 m". The proposal's 8 m until the owner's ruling of 2026-12-12, "Charge from
	 * 4 m": with Sword Chain reaching 3 m, a player between 3 and 8 m faced nothing but a Volley every 20 s in his first
	 * life (fix/warlord-play-1). Deflect keeps its 8 m. */
	static constexpr float ShieldChargeMinRangeCm = 400.0f;

	/** "A line marker 9.4 m wide for 1.1 s": the warning, and half the line's width, which is both the marker and what
	 * his run strikes. The walk-out rule's 4.7 m at 1.1 s, 5.92 m/s x (1.1 s - 0.3 s) rounded down to the 10 cm, the
	 * Psyker's Dive's figure: the coordinating session's ruling A of 2026-12-12 (fix/warlord-play-1). It was 3 m wide, a
	 * 1.5 m walk out where the rule gives 4.7 m. */
	static constexpr float ShieldChargeWindUpSeconds = 1.1f;
	static constexpr float ShieldChargeHalfWidthCm = 470.0f;

	/** "At 20 m a second". */
	static constexpr float ShieldChargeSpeedCmPerSecond = 2000.0f;

	/** "450% to what he meets". */
	static constexpr float ShieldChargeDamagePercent = 450.0f;

	/** "He is stopped for about 2.5 s": the crash's clip, `Stun_Start`, is 2.533 s long. */
	static constexpr float CrashHoldSeconds = 2.533f;

	/** "He stops, turns in 0.8 s": `HitReact_Front` is 0.800 s long. */
	static constexpr float WallTurnSeconds = 0.8f;

	/** "Loses one Guard". */
	static constexpr int32 GuardLostPerCrash = 1;

	/**
	 * HOW FAR SHORT OF THE WALL HIS BODY STOPS, beyond his capsule's radius: the wall is 128 flat sides, up to 0.72 cm
	 * inside the true ellipse, and a body run to exactly its radius from the ellipse could be stopped by a side first.
	 * His line ends where his body's centre meets the ellipse shrunk by his radius and this. Judgement of L1b.
	 */
	static constexpr float ChargeWallClearanceCm = 2.0f;

	/** With no colosseum to run to, the line runs the oval's length along his aim and meets no wall. */
	static constexpr float ChargeLengthWithNoRoomCm = 4800.0f;

	/** How near the end of its line a charge must stop to have reached the wall: a charge stopped sooner did not. */
	static constexpr float ChargeReachedTheWallCm = 10.0f;

	static const TCHAR* ChargeRunClipName;
	static const TCHAR* CrashClipName;
	static const TCHAR* WallTurnClipName;

	/** How his last charge ended. */
	enum class EChargeEnd : uint8
	{
		None,
		/** At a gate that will stop him: the gate took a crash and he lost Guard. */
		Crashed,
		/** At plain wall, or a gate that has taken two. */
		Wall,
		/** Before the end of its line, or with no wall to meet. */
		Short,
	};

	/** Where the line he showed meets the wall, and where his body stops on it: a capsule's radius short. */
	FVector ChargeWallPoint() const { return WallPoint; }
	FVector ChargeLineEnd() const { return LineEnd; }

	/** Whether the line he showed meets a wall: false with no colosseum. */
	bool ChargeLineMeetsAWall() const { return bLineMeetsWall; }

	/** The gate the line he showed ends on, or null: plain wall, or no colosseum. */
	class ACataclysmArenaGate* GateTheLineEndsOn() const { return LineGate.Get(); }

	/** The line's marker while it shows. */
	class ACataclysmTelegraphMarker* ChargeLine() const { return LineMarker.Get(); }

	/** How his last charge ended, and until when he is held after it. */
	EChargeEnd LastChargeEnd() const { return LastEnd; }
	bool IsHeldAfterCharge() const { return bHeldAfterCharge; }
	float HeldAfterChargeUntil() const { return ChargeHoldEndsAt; }

	/**
	 * LEVEL 2'S SECOND LINE (slice L5): marked as a charge ends at plain wall or a gate that has taken two, through where
	 * the player stands then; he runs it the first line's 1.1 s later, by the first line's rules. Never a third.
	 */
	bool IsSecondLineMarked() const { return bSecondLinePending; }
	bool IsOnSecondLine() const { return bOnSecondLine; }
	float SecondLineSetsOffAtSeconds() const { return SecondLineSetsOffAt; }

	// ----------------------------------------------------------------------
	// Row 5: the Volley (slice L2)
	// ----------------------------------------------------------------------

	/** "Every 20 s", at any range. */
	static constexpr float VolleyCooldownSeconds = 20.0f;

	/**
	 * "3.0 s later both fire": the warning. The proposal's arithmetic: the deepest a player can stand inside a quarter is
	 * 14.4 m from both paths, and the walk-out rule gives 16.0 m in 3.0 s.
	 */
	static constexpr float VolleyWindUpSeconds = 3.0f;

	/** "1200%", on whoever is in a marked quarter when it fires. */
	static constexpr float VolleyDamagePercent = 1200.0f;

	/**
	 * THE MARKER'S RAYS, one every half degree: the coordinating session's ruling of 2026-12-12. A ray on a path's middle
	 * line is drawn at nought, so the marked area leans in from the line by at most half a degree, 21 cm at the far wall.
	 */
	static constexpr int32 VolleyRays = 720;

	/** How long the edge of the marked quarters stays lit as the arrows land: 0.15 s, the coordinating session's figure
	 *  of 2026-12-30. Until then the whole area was painted for 0.4 s (`ACataclysmTelegraphMarker::ShowItLanded`). */
	static constexpr float VolleyLandedSeconds = 0.15f;

	/** The colour that edge is lit in, sRGB hex: a pale yellow, apart from the warning's red. A judgement of slice L2. */
	static const TCHAR* VolleyLandedColourHex;

	/**
	 * WHAT ARROWS DO TO THE GROUND THEY LAND ON: stone chips thrown up and low dust, in places spread over the struck
	 * area (`StruckPlaces`). War's own stones and dust, those of the Catapult Stone's pieces. The Volley, each Siege
	 * Standard's salvo and Kingsfall's sand show it, which are the three that lit the whole area until 2026-12-30.
	 * JUDGEMENTS, to be looked at in the film: a place every 30 degrees, at 45% and 80% of the way from the unmarked
	 * middle to the wall; each 3.5 m wide with 12 chips, which lie 1.5 s.
	 */
	static const TCHAR* StruckGroundSkillRow;
	static constexpr int32 StruckBearings = 12;
	static constexpr float StruckNearShare = 0.45f;
	static constexpr float StruckFarShare = 0.8f;
	static constexpr float StruckChipsRadiusCm = 350.0f;
	static constexpr int32 StruckChips = 12;
	static constexpr float StruckChipsLieSeconds = 1.5f;

	/**
	 * Where the ground is thrown up for an area struck from `Centre`: on every one of `StruckBearings` bearings whose
	 * ray reaches further than `InnerRadiusCm`, two places between that radius and the ray's end. The bearings stand half
	 * a step off the paths' middle lines, where a quarter's rays are nought. `ReachByRayCm` as `ShowReach` takes it.
	 */
	static TArray<FVector> StruckPlaces(const FVector& Centre, const TArray<float>& ReachByRayCm, float InnerRadiusCm);

	/** How many places the last blow threw the ground up in, whether or not anything could be drawn there. For tests. */
	int32 LastStruckPlaces() const { return LastStruckPlaceCount; }

	/** "Emote_Taunt_SwordPoint_T1 3.800, its first 3.0 s": he points his sword for the warning. */
	static const TCHAR* VolleyClipName;

	/** The tags of an arrow falling on an area from above: Mind Rain's, the Psyker's arrows of light. */
	static const TCHAR* VolleyTags;

	/** The quarter across the centre from `Quarter`: east-north and west-south, east-south and west-north. */
	static ECataclysmArenaQuarter OppositeQuarter(ECataclysmArenaQuarter Quarter);

	/** The first quarter of the pair a pair holding `Quarter` spares: east-south for east-north's, east-north for east-south's. */
	static ECataclysmArenaQuarter SparedBy(ECataclysmArenaQuarter Quarter);

	/**
	 * The Volley's marker as `VolleyRays` rays from `Shape`'s centre: ray `i`, at i/N of a turn from plus X, reaches the
	 * wall's inner face when it lies inside `First` or `Second`, and nought when it lies outside both or on a path's
	 * middle line.
	 */
	static TArray<float> VolleyReachByRay(const FCataclysmColosseumShape& Shape, ECataclysmArenaQuarter First,
										  ECataclysmArenaQuarter Second);

	/** Whether its warning is showing: from its wind-up until it fires or is given up. */
	bool IsVolleyWarning() const { return bVolleyShown; }

	/** The two quarters the Volley under way, or the last, marked: the player's, and the one opposite. */
	ECataclysmArenaQuarter VolleyFirstQuarter() const { return VolleyFirst; }
	ECataclysmArenaQuarter VolleySecondQuarter() const { return VolleySecond; }

	/** Its marker, while the warning or the landing shows. */
	class ACataclysmTelegraphMarker* VolleyMarker() const { return VolleyArea.Get(); }

	/** How many Volleys have fired, and how many the last caught. */
	int32 VolleysFired() const { return VolleysLanded; }
	int32 LastVolleyCaught() const { return LastVolleyHit; }

	/**
	 * THE ARROWS SEEN FALLING (falling projectiles, part 2 of 3), while they fall: the Volley's, a salvo's and
	 * Kingsfall's. Each is dropped `ACataclysmProjectile::SecondsToFall` before its attack lands, let go when it lands
	 * and taken away when it is called off. Read by tests.
	 */
	const TArray<TWeakObjectPtr<class ACataclysmProjectile>>& VolleyArrowsFalling() const { return VolleyArrows; }
	const TArray<TWeakObjectPtr<class ACataclysmProjectile>>& SalvoArrowsFalling() const { return SalvoArrows; }
	const TArray<TWeakObjectPtr<class ACataclysmProjectile>>& KingsfallArrowsFalling() const { return KingsfallArrows; }

	/**
	 * WHERE `Count` ARROWS LAND IN ONE QUARTER OF THE SAND, the same every time: the seeded spread over the whole oval
	 * within 90% of the wall (so none lands in it), keeping those in `Quarter`, a drawn arrow's width off the lines
	 * between the quarters, and further than `KeepOffCentreCm` from the centre: the first `Count` of them. Kingsfall
	 * keeps them off its centre stone; the Volleys keep none off.
	 */
	static TArray<FVector> ArrowPointsIn(const FCataclysmColosseumShape& Shape, ECataclysmArenaQuarter Quarter,
										 int32 Count, float KeepOffCentreCm);

	// ----------------------------------------------------------------------
	// Row 8: Reforged, his second and third lives; and row 6: the Siege Standards (slice L3)
	//
	// "He leaps to the centre stone and turns to stone for 4.4 s, taking 90% less. The standards rise. He breaks out: a
	// circle 8 m in radius round the centre, 450%. His Guard is whole again" (`docs/Proposal_War_Cataclysm_Boss.md`).
	// His phase change: `PhaseChangeLengthSeconds` is the leap and the stone together, and the 90% less is the phase
	// change's own, for all of it (ruling U7 of 2026-12-12). It ENDS WHATEVER IS UNDER WAY (ruling U11).
	// ----------------------------------------------------------------------

	/** "Ability_E 1.267 for the leap": a straight line to the centre over the clip's length (ruling J6). */
	static constexpr float ReforgeLeapSeconds = 1.267f;

	/** "Turns to stone for 4.4 s". */
	static constexpr float ReforgeStoneSeconds = 4.4f;

	/** "A circle 8 m in radius round the centre". */
	static constexpr float ReforgeCircleRadiusCm = 800.0f;

	/** "450%". */
	static constexpr float ReforgeCircleDamagePercent = 450.0f;

	/** "The circle marked for the last 1.7 s" of the stone. */
	static constexpr float ReforgeCircleMarkedSeconds = 1.7f;

	/** His leap's clip and his stone's ("Ability_Ultimate 4.367", of which two parts are played: see below). */
	static const TCHAR* LeapClipName;
	static const TCHAR* StoneClipName;

	/**
	 * WHICH PARTS OF THE STONE'S CLIP ARE PLAYED, AND WHY ITS MIDDLE IS CUT OUT. `Ability_Ultimate` is Greystone's leap
	 * into the sky and his landing. Measured on 2026-12-30 (`tools/measure_clip_body.py`): its root bone stands until
	 * 1.53 s, is 39.4 m up at 1.60 s, which at the Warlord's size is 98 m, and is on the ground again from 3.35 s.
	 * Played whole, as it was until then, his body left the screen 1.5 s into every stone; the engine then stopped
	 * bringing his bones up to date and he was never drawn again. The owner, 2026-12-27: "he glitched out and went
	 * invisible".
	 *
	 * SO: he sinks into the crouch as the clip begins; from `StoneClipHoldAtSeconds` that pose is HELD (the clip does not
	 * move between 1.02 and 1.53 s); and for the stone's last `StoneRiseSeconds` the clip's last second plays, in
	 * which he rises from the crouch he landed in, blended in over `StoneRiseBlendSeconds`. NOTHING BETWEEN IS EVER
	 * PLAYED. The coordinating session's ruling of 2026-12-30; the design says stone for 4.4 s, and he is seen for all
	 * of it. A stone longer or shorter than 4.4 s holds the pose longer or shorter. THE LAST SECOND and not the "about
	 * 1.07 s" of that ruling: at 3.275 s his root is still 138 cm up, which is 3.4 m at his size, and it is on the
	 * ground in the next measurement, at 3.348 s. The last second begins at 3.367 s.
	 */
	static constexpr float StoneClipHoldAtSeconds = 1.3f;
	static constexpr float StoneRiseSeconds = 1.0f;
	static constexpr float StoneRiseBlendSeconds = 0.2f;

	/** Where in a stone's clip so long its last part begins. */
	static float StoneClipRisesFromSeconds(float ClipSeconds) { return FMath::Max(0.0f, ClipSeconds - StoneRiseSeconds); }

	/** Whether the stone's pose is held now, and whether he is rising out of it. For tests. */
	bool IsStoneHeld() const { return bStoneHeld; }
	bool IsRisingFromTheStone() const { return bStoneRises; }

	/**
	 * HOW FAR THE STONE IS BROKEN, 0 to 1, when he has been stone for `SecondsOfStone`: nought while he sinks and
	 * crouches, rising evenly to 1 over the stone's last `StoneRiseSeconds`, in which he rises. The stone he wears is
	 * told it in every frame of that second (`StoneBreaksParameter`): its cracks widen from hair cracks and a dull ember
	 * smoulders in them (`tools/warlord_granite.py`). The coordinating session, 2026-12-30: "in the last second before he
	 * breaks out the cracks widen and a dull ember glow shows in them, then the stone is thrown off as chips".
	 */
	static float StoneBreaksShare(float SecondsOfStone)
	{
		return FMath::Clamp((SecondsOfStone - (ReforgeStoneSeconds - StoneRiseSeconds)) / StoneRiseSeconds, 0.0f, 1.0f);
	}

	/** The stone's one number, as the material names it. */
	static const TCHAR* StoneBreaksParameter;

	/** The stone as he wears it now, or null while he is flesh. For tests. */
	class UMaterialInstanceDynamic* StoneWorn() const { return WornStone; }

	/**
	 * THE STONE CRACKS AND FALLS OFF HIM: chips thrown out from his feet and low dust, as he begins to rise and again as
	 * he breaks out. The same stones and dust as `StruckGroundSkillRow`. Judgements: 4.5 m wide, 24 chips, lying 2 s.
	 */
	static constexpr float StoneChipsRadiusCm = 450.0f;
	static constexpr int32 StoneChips = 24;
	static constexpr float StoneChipsLieSeconds = 2.0f;

	/** How often the stone has fallen off him. For tests. */
	int32 TimesStoneFellOff() const { return StoneFellOffCount; }

	/** The two clips as loaded, or null without the pack. For tests. */
	class UAnimSequence* LeapClip() const { return LeapAnimation; }
	class UAnimSequence* StoneClip() const { return StoneAnimation; }

	/** The stone's material: DARK GRANITE of his own, a project material marked for skeletal meshes, built by
	 * `tools/generate_warlord_granite.py`. Not the engine's `BasicShapeMaterial`, which ruling J7 chose: it lacks that
	 * mark, so the packaged game of 2026-12-12 drew his body with the engine's default material while he was stone
	 * (fix/warlord-play-1). And not the flat grey `M_WarlordStone` of that day, which in the film of 2026-12-30 "looks
	 * like unpainted plaster"; the Brute's rock and the Void Nexus's room still wear that one. */
	static const TCHAR* StoneMaterialPath;

	/** The material he turns to stone with, or null where it is absent. For tests. */
	class UMaterialInterface* StoneMaterial() const { return StoneBase; }

	/** "Three are planted at each Reforged", before Horde's. */
	static constexpr int32 StandardsPlanted = 3;

	/** "10 m from the centre". */
	static constexpr float StandardRadiusCm = 1000.0f;

	/** "Each holds 10% of his maximum health". */
	static constexpr float StandardHealthFraction = 0.1f;

	/** "2.0 s after the salvo before it", marked for those 2.0 s. */
	static constexpr float SalvoSpacingSeconds = 2.0f;

	/** A salvo's blow: the Volley's, 1200% with its tags (ruling U1). */
	static constexpr float SalvoDamagePercent = VolleyDamagePercent;

	/**
	 * The angle from plus X, in degrees, of standard `Index` of `Count` planted with the player in `PlayersQuarter`: spread
	 * evenly over the 270 degrees of the other three quarters (ruling U2), so three stand on those quarters' middle lines.
	 */
	static float StandardAngleDegrees(ECataclysmArenaQuarter PlayersQuarter, int32 Index, int32 Count);

	/** How many standards a Reforged plants: three, and one more for every four Horde (ruling U13). */
	int32 StandardsToPlant() const { return StandardsPlanted + FMath::Max(0, ContributedCreaturesPerCall); }

	/** Whether he is leaping, is stone, and how many Reforged he has begun. */
	bool IsLeaping() const;
	bool IsStone() const { return bStone; }
	int32 ReforgedBegun() const { return ReforgesBegun; }

	/** Where his leap lands: the colosseum's centre, or the floor under him with none (ruling U9). */
	FVector ReforgeCentre() const { return ReforgeAt; }

	/** The circle's marker while it shows, and how many the last circle caught. */
	class ACataclysmTelegraphMarker* ReforgeCircleMarker() const { return CircleMarker.Get(); }
	int32 LastCircleCaught() const { return LastCircleHit; }

	/** The standards standing now, forgetting the broken. */
	int32 StandardsStanding();
	const TArray<TWeakObjectPtr<class ACataclysmEnemyCharacter>>& Standards() const { return PlantedStandards; }

	/** The extra salvos: whether one is marked, its two quarters, how many have fired, and their lines. */
	bool IsSalvoMarked() const { return bSalvoMarked; }

	/** When the salvo marked now fires, in world seconds. Read by tests. */
	float SalvoDueAtSeconds() const { return SalvoDueAt; }
	ECataclysmArenaQuarter SalvoFirstQuarter() const { return SalvoFirst; }
	ECataclysmArenaQuarter SalvoSecondQuarter() const { return SalvoSecond; }
	int32 SalvosFired() const { return SalvosLanded; }
	int32 SalvosOfThisVolley() const { return SalvosThisVolley; }
	int32 LastSalvoCaught() const { return LastSalvoHit; }
	int32 StoneMaterialSlots() const { return OwnMaterials.Num(); }
	int32 SalvoLinesShown() const;

	/**
	 * Steps Reforged and the salvos at `NowSeconds`: the leap, the stone, the circle, and each salvo as it comes due.
	 * Called from `Tick`. PUBLIC SO A TEST CAN DRIVE IT with a clock of its own, because no automation test ticks a world.
	 */
	void StepTheReforging(float NowSeconds);
	void StepTheSalvos(float NowSeconds);

	// ----------------------------------------------------------------------
	// Row 7: Make Way (slice L4)
	//
	// "Every 15 s when the player is within 8 m. He spins for 3 s and walks at the player at 4.5 m a second. What is
	// within 4 m of him takes 60% every half second. A ring on the sand at 4 m that follows him, drawn 0.6 s before the
	// first tick." The 0.6 s is a wind-up before the 3 s, in which he stands with the ring shown (ruling M2).
	// ----------------------------------------------------------------------

	/** "Lives 2, 3". */
	static constexpr int32 MakeWayPhase = 2;

	/** "Every 15 s when the player is within 8 m". */
	static constexpr float MakeWayCooldownSeconds = 15.0f;
	static constexpr float MakeWayMaxRangeCm = 800.0f;

	/** The ring shown with him standing before the spin begins (ruling M2). */
	static constexpr float MakeWayWindUpSeconds = 0.6f;

	/** "He spins for 3 s": 5 at level 4. */
	static constexpr float MakeWaySpinSeconds = 3.0f;

	/** "Every half second": the first tick half a second into the spin, so 3 s holds six. */
	static constexpr float MakeWayTickSeconds = 0.5f;

	/** "Within 4 m of him", along the floor (ruling M4). */
	static constexpr float MakeWayRadiusCm = 400.0f;

	/** "60%" each tick. */
	static constexpr float MakeWayDamagePercent = 60.0f;

	/** "Walks at the player at 4.5 m a second", swept so a wall stops him (ruling M3). */
	static constexpr float MakeWaySpeedCmPerSecond = 450.0f;

	/** Within this of the player he spins where he stands (ruling M3). */
	static constexpr float MakeWayStopsWithinCm = 100.0f;

	/** "Ability_Q 0.933, repeated", and the pack's sword-spinning effects (ruling M7). */
	static const TCHAR* MakeWayClipName;
	static const TCHAR* MakeWaySpinEffectPath;
	static const TCHAR* MakeWayStartEffectPath;
	static const TCHAR* MakeWayEndEffectPath;

	/** Whether the ring shows, whether he spins, and how many ticks of this spin, and how many the last, struck. */
	bool IsMakeWayShown() const { return bMakeWayShown; }
	bool IsSpinning() const { return bSpinning; }
	int32 MakeWayTicksStruck() const { return SpinTicks; }
	int32 LastMakeWayTickCaught() const { return LastSpinTickHit; }
	float SpinEndsAtSeconds() const { return SpinEndsAt; }

	/** The ring, while it shows. */
	class ACataclysmTelegraphMarker* MakeWayRing() const { return SpinRing.Get(); }

	/** The spin's effect and its clip as loaded, or null without the pack. For tests. */
	class UFXSystemComponent* MakeWayEffect() const { return SpinGlow; }
	class UAnimSequence* MakeWayClip() const { return MakeWayAnimation; }

	/** Steps Make Way at `NowSeconds`: the ring under him, his walk, each tick, and the end. PUBLIC FOR TESTS. */
	void StepTheMakeWay(float NowSeconds);

	// ----------------------------------------------------------------------
	// Row 9: Kingsfall (slice L4)
	//
	// "Life 3, every 25 s. He goes to the centre stone and raises his sword, and all four sections stand. 3.6 s later
	// they fire on all the sand, 1200%; the centre stone is not fired on. 2.3 s after that he strikes the whole centre
	// stone, 450%." He goes there with Reforged's leap, and the 3.6 s begins as he lands (ruling K2).
	// ----------------------------------------------------------------------

	/** "Life 3". */
	static constexpr int32 KingsfallPhase = 3;

	/** "Every 25 s", from the end of his second Reforged and then from the end of the last Kingsfall (ruling K1). */
	static constexpr float KingsfallIntervalSeconds = 25.0f;

	/**
	 * "3.6 s later they fire". The proposal's arithmetic: the sand furthest from the centre stone is 19.3 m from its
	 * edge, and the walk-out rule gives 19.5 m in 3.6 s.
	 */
	static constexpr float KingsfallWarningSeconds = 3.6f;

	/** "1200%", the Volley's, with its tags. */
	static constexpr float KingsfallDamagePercent = VolleyDamagePercent;

	/** "2.3 s after that he strikes the whole centre stone, 450%". */
	static constexpr float KingsfallBlowSeconds = 2.3f;
	static constexpr float KingsfallBlowDamagePercent = 450.0f;

	/**
	 * THE CENTRE STONE'S RADIUS, 4.7 m: the army does not fire inside it and his blow strikes all of it. Exactly 4.7 m
	 * from the centre is on the stone (ruling K5). Held equal to `ACataclysmDungeonFloor::ColosseumCentreStoneRadiusCm`.
	 */
	static constexpr float KingsfallStoneRadiusCm = 470.0f;

	/** How far past a circle's edge still counts as on it: a hundredth of a millimetre, against float rounding. */
	static constexpr float EdgeToleranceCm = 0.001f;

	/** "Ultimate_Entry 0.967 and Ultimate_Part1 1.667, slowed or held to fill 3.6 s; Ultimate_Part2 2.267 for his blow". */
	static const TCHAR* KingsfallEntryClipName;
	static const TCHAR* KingsfallRaiseClipName;
	static const TCHAR* KingsfallBlowClipName;

	/** The entry clip's own length, after which the raise is slowed to fill the rest of the 3.6 s (ruling K3). */
	static constexpr float KingsfallEntrySeconds = 0.967f;

	/** Where a Kingsfall stands. */
	enum class EKingsfallStage : uint8
	{
		None,
		/** Reforged's leap to the centre stone. */
		Leap,
		/** On the stone, the sand marked and the four sections standing, for 3.6 s. */
		Warning,
		/** The army has fired; the stone is marked for his blow, 2.3 s. */
		Blow,
	};
	EKingsfallStage KingsfallStageNow() const { return KingsfallStage; }

	/** When the next is due, or below nought before his third life. */
	float NextKingsfallAtSeconds() const { return NextKingsfallAt; }

	/** Whether its time has come at `NowSeconds`, in his third life: from then he starts nothing else. */
	bool IsKingsfallTimeCome(float NowSeconds) const;

	/** Whether one can begin at `NowSeconds`: its time come, and with nothing of his under way. */
	bool IsKingsfallDue(float NowSeconds) const;

	/** How many have fired, how many the army's last fire and his last blow caught, and the two markers. */
	int32 KingsfallsFired() const { return KingsfallsLanded; }
	int32 LastKingsfallArmyCaught() const { return LastKingsfallArmyHit; }
	int32 LastKingsfallBlowCaught() const { return LastKingsfallBlowHit; }
	class ACataclysmTelegraphMarker* KingsfallSandMarker() const { return KingsfallSand.Get(); }
	class ACataclysmTelegraphMarker* KingsfallStoneMarker() const { return KingsfallStone.Get(); }

	/** The marker's rays from the centre: each reaches the wall's inner face. */
	static TArray<float> KingsfallReachByRay(const FCataclysmColosseumShape& Shape);

	/** Steps Kingsfall at `NowSeconds`: the leap, the clips, and his blow. PUBLIC FOR TESTS. */
	void StepTheKingsfall(float NowSeconds);

	// ----------------------------------------------------------------------
	// Row 3: Guard
	// ----------------------------------------------------------------------

	/** Three stacks at the start of each life, and again when a phase is reached; four from level 3 (`MostGuardNow`). */
	static constexpr int32 MostGuard = 3;

	/** "20% less damage taken" a stack. */
	static constexpr float GuardLessPerStack = 0.20f;

	/** The share of a blow Guard lets through at `Stacks`: one less a fifth a stack, to level 3's four. */
	static constexpr float GuardDamageTakenShare(int32 Stacks)
	{
		return 1.0f - GuardLessPerStack
			* static_cast<float>(Stacks < 0 ? 0 : (Stacks > MostGuardAtLevelThree ? MostGuardAtLevelThree : Stacks));
	}

	/** The stacks it holds now. */
	int32 GuardHeld() const { return GuardStacks; }

	/** Sets the stacks it holds, within 0 and `MostGuardNow`. A crash takes one (slice L1b); tests set them. */
	void SetGuard(int32 Stacks);

	// ----------------------------------------------------------------------
	// Row 4: Deflect
	// ----------------------------------------------------------------------

	/** "Every 12 s". */
	static constexpr float DeflectCooldownSeconds = 12.0f;

	/** "When the player is further than 8 m". */
	static constexpr float DeflectMinRangeCm = 800.0f;

	/** The stance's length: `Deflect_InPlace` is 1.133 s. */
	static constexpr float DeflectStanceSeconds = 1.1f;

	/** "90% less damage taken" in the stance. */
	static constexpr float DeflectDamageTakenShare = 0.1f;

	/**
	 * THE FIRST FIVE SHOTS IN ONE STANCE ARE TURNED BACK; THE SIXTH AND LATER STRIKE HIM AT 90% LESS. The coordinating
	 * session's ruling of 2026-12-11: a turned shot does him no damage.
	 */
	static constexpr int32 MostShotsSentBackPerStance = 5;

	/** A shot he sends back strikes at 100% of a Warlord hit. */
	static constexpr float SentBackDamagePercent = 100.0f;

	static const TCHAR* DeflectClipName;

	/** The pack's looping Deflect effect: held on him while he has Guard, and a second copy on the shield in the stance. */
	static const TCHAR* DeflectEffectPath;

	/** JUDGEMENT: the shield's copy drawn half as large again, so the stance reads over Guard's. */
	static constexpr float ShieldGlowScale = 1.5f;

	bool IsDeflecting() const { return bDeflecting; }
	int32 ShotsSentBackThisStance() const { return SentBackThisStance; }

	/** Every shot he has sent back, oldest first. Read by tests. */
	const TArray<TWeakObjectPtr<class ACataclysmProjectile>>& ShotsSentBack() const { return SentBack; }

	// ----------------------------------------------------------------------
	// What tests read
	// ----------------------------------------------------------------------

	bool IsChaining() const { return ChainSwing != INDEX_NONE; }

	/** The swing whose warning is showing, 0 to 2, or `INDEX_NONE`. */
	int32 SwingUnderWay() const { return ChainSwing; }

	/** How many swings of the chain under way have struck. */
	int32 SwingsStruck() const { return ChainSwingsStruck; }

	/** The cone of the swing under way, while it shows. The brain draws the first; the Warlord the second and third. */
	class ACataclysmTelegraphMarker* SwingCone() const { return SwingMarker.Get(); }

	/** The angle the last swing to strike was struck with, and how many it caught. */
	float LastSwingAngle() const { return LastStruckAngle; }
	int32 LastSwingCaught() const { return LastStruckCaught; }

	class UStaticMeshComponent* Helm() const { return HelmMesh; }
	class UFXSystemComponent* GuardEffect() const { return GuardGlow; }
	class UFXSystemComponent* ShieldGlow() const { return ShieldStanceGlow; }

	/** The relative rotation the helm needs on `head`: the inverse of that bone's reference-pose rotation. */
	static FQuat HelmRotationFor(const class USkeletalMesh* Body);

protected:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Enemy")
	TObjectPtr<class UStaticMeshComponent> HelmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<class UAnimSequence>> SwingAnimations;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> DeflectAnimation;

	/** The walk, kept while the run's clip stands in its slot during a charge. */
	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> WalkAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> ChargeRunAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> CrashAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> WallTurnAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> VolleyAnimation;

	UPROPERTY(Transient)
	TObjectPtr<class UFXSystemComponent> GuardGlow;

	UPROPERTY(Transient)
	TObjectPtr<class UFXSystemComponent> ShieldStanceGlow;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> MakeWayAnimation;

	/** Make Way's effects: the spin held on him for its length, and the start and the end played once. */
	UPROPERTY(Transient)
	TObjectPtr<class UFXSystemComponent> SpinGlow;

	UPROPERTY(Transient)
	TObjectPtr<class UFXSystemComponent> SpinStartGlow;

	UPROPERTY(Transient)
	TObjectPtr<class UFXSystemComponent> SpinEndGlow;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> KingsfallEntryAnimation;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> KingsfallRaiseAnimation;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> KingsfallBlowAnimation;

private:
	/** Shows the cone of `Swing` and begins its warning from where he stands, toward his target now. */
	void BeginSwing(int32 Swing);

	/** Strikes the swing under way, from where its warning began toward where it was aimed. */
	void StrikeSwing();

	/** Steps the chain: starts a swing's clip, strikes it, and begins the next. */
	void StepTheChain(float NowSeconds);

	/** Ends the chain where it stands and takes its cone away. */
	void EndTheChain();

	void BeginTheStance();
	void EndTheStance();

	/** Holds the Guard effect on while he has Guard. */
	void ShowGuard();

	/** Fixes the line from where he stands through `Target` to the wall, shows it, and lights the gate it ends on. */
	void ShowTheChargeLine(AActor* Target);

	/** Takes the line's marker away and puts out its gate's glow. */
	void ClearTheChargeLine();

	/** Steps the charge: notices it has ended and settles how, and lets him go when his hold ends. */
	void StepTheCharge(float NowSeconds);

	/** Settles the end of a charge that has stopped: the crash, the turn at the wall, or nothing. */
	void EndTheCharge(float NowSeconds);

	/** Sets him running along the line he showed: the first line as the brain lands it, or level 2's second. */
	void SetOffAlongTheLine(bool bSecondLine);

	/** The run's clip in the walk's slot while he charges, and the walk back after. */
	void UseTheRunClip(bool bRunning);

	/** Fixes the Volley's two quarters from where `Target` stands, stands their sections up and marks them. */
	void BeginTheVolley(AActor* Target);

	/** Fires the Volley: strikes whoever is in its two quarters, shows them struck, and sits their sections down. */
	void FireTheVolley();

	/** Takes the warning's marker away and sits the two sections down: a Volley given up. */
	void ClearTheVolley();

	/** Sits down the sections a Volley stood up. */
	void SitTheVolleysStandsDown();

	/** Steps the Volley: a wind-up the brain has dropped is given up. */
	void StepTheVolley();

	/** Ends every attack he has under way, the Volley's pending salvos with it: Reforged, and his death. */
	void EndEverythingUnderWay();

	/** The leap ends: he is stone, the standards rise, and the circle is due. */
	void TurnToStone(float NowSeconds);

	/** He breaks out: the circle strikes, and he is flesh again. */
	void BreakOut();

	/** His body and helm in the stone, or their own materials again. */
	void WearTheStone(bool bStoneNow);

	/** Chips of the stone thrown out from his feet, and dust. */
	void ShedStone();

	/** The ground thrown up over an area struck from `Centre` (`StruckPlaces`). */
	void ThrowUpTheStruckGround(const FVector& Centre, const TArray<float>& ReachByRayCm, float InnerRadiusCm);

	/** Plants this Reforged's standards round `ReforgeAt`, away from the player's quarter. */
	void PlantTheStandards();

	/** Marks the next salvo, on the player's quarter and the one opposite, for `SalvoSpacingSeconds`. */
	void MarkTheSalvo(float NowSeconds);

	/** Fires the salvo marked. */
	void FireTheSalvo(float NowSeconds);

	/** Takes the salvo's marker and lines away and sits its sections down. */
	void ClearTheSalvo();

	/** The one he fights: his brain's target, or the first player. */
	AActor* TheOneHeFights() const;

	/** Everyone he fights standing in `First` or `Second`: the Volley's blow and each salvo's. */
	TArray<AActor*> CaughtIn(ECataclysmArenaQuarter First, ECataclysmArenaQuarter Second) const;

	/** Everyone he fights whose place along the floor is within `RadiusCm` of `Centre`, or beyond it when `bBeyond`. */
	TArray<AActor*> CaughtAround(const FVector& Centre, float RadiusCm, bool bBeyond) const;

	/** The colosseum and its shape, or with none the same oval round the floor under him. */
	class ACataclysmDungeonFloor* FindTheRoom(FCataclysmColosseumShape& Shape) const;

	/**
	 * Places him along a leap from `From` to the floor at `To`, `Share` of the way. As a step of a movement unless `MovedAs`
	 * says a teleport: that one is drawn without motion blur, so it is for a jump made in one frame.
	 */
	void PlaceOnTheLeap(const FVector& From, const FVector& To, float Share, ETeleportType MovedAs = ETeleportType::None);

	/** Shows Make Way's ring under him. */
	void ShowTheMakeWayRing();

	/** Begins the spin: its clock, its first tick's time, its effects and its clip. */
	void BeginTheSpin(AActor* Target);

	/** Strikes everyone within Make Way's 4 m of him: one tick. */
	void StrikeTheSpinTick();

	/** Ends Make Way where it stands: the ring, the effects and the clip go. */
	void EndTheMakeWay();

	/** Begins Kingsfall: the leap to the centre stone. */
	void BeginTheKingsfall();

	/** He lands on the stone: the four sections stand, the sand is marked, and he raises his sword. */
	void LandForTheKingsfall(float NowSeconds);

	/** The army fires on the sand off the stone, and the stone is marked for his blow. */
	void FireTheKingsfall(float NowSeconds);

	/** His blow on the whole stone, and the next Kingsfall's time. */
	void StrikeTheStone(float NowSeconds);

	/** Ends a Kingsfall where it stands: its markers go and the four sections sit. */
	void EndTheKingsfall();

	/** Sits down every section a Kingsfall stood. */
	void SitTheKingsfallsStandsDown();

	int32 GuardStacks = MostGuard;
	int32 GuardRefilledInPhase = 1;
	/** The most Guard his level gave when it was last read: a rise gives the difference once. */
	int32 GuardCapRead = MostGuard;

	bool bMakeWayShown = false;
	bool bSpinning = false;
	float SpinBeganAt = 0.0f;
	float SpinEndsAt = 0.0f;
	float NextSpinTickAt = 0.0f;
	float LastSpinStepAt = 0.0f;
	int32 SpinTicks = 0;
	int32 LastSpinTickHit = 0;
	TWeakObjectPtr<AActor> SpinTarget;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> SpinRing;

	EKingsfallStage KingsfallStage = EKingsfallStage::None;
	float NextKingsfallAt = -1.0f;
	float KingsfallLeapBeganAt = 0.0f;
	float KingsfallLandedAt = 0.0f;
	float KingsfallBlowDueAt = 0.0f;
	bool bKingsfallRaiseStarted = false;
	FVector KingsfallLeapFrom = FVector::ZeroVector;
	FCataclysmColosseumShape KingsfallShape;
	TWeakObjectPtr<class ACataclysmDungeonFloor> KingsfallRoom;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> KingsfallSand;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> KingsfallStone;
	int32 KingsfallsLanded = 0;
	int32 LastKingsfallArmyHit = 0;
	int32 LastKingsfallBlowHit = 0;

	int32 ChainSwing = INDEX_NONE;
	int32 ChainSwingsStruck = 0;
	float SwingBeganAt = 0.0f;
	bool bSwingClipStarted = false;
	FVector SwingFrom = FVector::ZeroVector;
	FVector SwingAimedAt = FVector::ZeroVector;
	TWeakObjectPtr<AActor> ChainTarget;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> SwingMarker;
	float LastStruckAngle = 0.0f;
	int32 LastStruckCaught = 0;

	bool bLineShown = false;
	bool bLineMeetsWall = false;
	FVector WallPoint = FVector::ZeroVector;
	FVector LineEnd = FVector::ZeroVector;
	TWeakObjectPtr<class ACataclysmArenaGate> LineGate;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> LineMarker;
	bool bChargeRunning = false;
	bool bHeldAfterCharge = false;
	float ChargeHoldEndsAt = 0.0f;
	/** Level 2's second line: marked and waiting, when it sets off, and whether the run under way is it. */
	bool bSecondLinePending = false;
	float SecondLineSetsOffAt = 0.0f;
	bool bOnSecondLine = false;
	EChargeEnd LastEnd = EChargeEnd::None;
	TWeakObjectPtr<AActor> ChargeTarget;

	bool bVolleyShown = false;
	FCataclysmColosseumShape VolleyShape;
	ECataclysmArenaQuarter VolleyFirst = ECataclysmArenaQuarter::EastNorth;
	ECataclysmArenaQuarter VolleySecond = ECataclysmArenaQuarter::WestSouth;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> VolleyArea;
	TWeakObjectPtr<class ACataclysmDungeonFloor> VolleyRoom;
	int32 VolleysLanded = 0;
	int32 LastVolleyHit = 0;
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> VolleyArrows;
	bool bVolleyArrowsDropped = false;
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> SalvoArrows;
	bool bSalvoArrowsDropped = false;
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> KingsfallArrows;
	bool bKingsfallArrowsDropped = false;

	/**
	 * Drops `PerQuarter` arrows over each of `Quarters` of `Shape`, landing in `Seconds`, each shot from the stands over
	 * its quarter in `Room` (or from him, with no stands), into `Out`.
	 */
	void DropArrowsOver(const FCataclysmColosseumShape& Shape, std::initializer_list<ECataclysmArenaQuarter> Quarters,
						int32 PerQuarter, float KeepOffCentreCm, const class ACataclysmDungeonFloor* Room, float Seconds,
						TArray<TWeakObjectPtr<class ACataclysmProjectile>>& Out);

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> LeapAnimation;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> StoneAnimation;

	/** The stone's material (`StoneMaterialPath`). */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInterface> StoneBase;

	/** The stone as he wears it, which is told how far it is broken. Null while he is flesh. */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> WornStone;

	/** His own materials while he is stone, body's then helm's, to put back. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInterface>> OwnMaterials;

	int32 ReforgesBegun = 0;
	bool bLeaping = false;
	bool bStone = false;
	bool bStoneHeld = false;
	bool bStoneRises = false;
	int32 StoneFellOffCount = 0;
	int32 LastStruckPlaceCount = 0;
	float LeapBeganAt = 0.0f;
	float StoneBeganAt = 0.0f;
	FVector LeapFrom = FVector::ZeroVector;
	FVector ReforgeAt = FVector::ZeroVector;
	FCataclysmColosseumShape ReforgeShape;
	TWeakObjectPtr<class ACataclysmDungeonFloor> ReforgeRoom;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> CircleMarker;
	int32 LastCircleHit = 0;
	TArray<TWeakObjectPtr<class ACataclysmEnemyCharacter>> PlantedStandards;

	bool bSalvoMarked = false;
	float SalvoDueAt = 0.0f;
	int32 SalvosThisVolley = 0;
	int32 SalvosLanded = 0;
	ECataclysmArenaQuarter SalvoFirst = ECataclysmArenaQuarter::EastSouth;
	ECataclysmArenaQuarter SalvoSecond = ECataclysmArenaQuarter::WestNorth;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> SalvoArea;
	TArray<TWeakObjectPtr<class ACataclysmDeviceWire>> SalvoLines;
	TArray<TWeakObjectPtr<class ACataclysmEnemyCharacter>> SalvoLineStandards;
	int32 LastSalvoHit = 0;
	bool bCircleShown = false;

	bool bDeflecting = false;
	float StanceEndsAt = 0.0f;
	int32 SentBackThisStance = 0;
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> SentBack;
};
