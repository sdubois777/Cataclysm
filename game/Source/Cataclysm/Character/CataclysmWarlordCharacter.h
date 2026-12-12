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
	 * THE SECOND AND THIRD SWINGS AND THE STANCE HOLD THE BRAIN, which starts nothing else and does not turn him. NOT THE
	 * FIRST SWING: the brain is winding that one up itself, and a wind-up the brain drops must not leave him held.
	 */
	virtual bool IsChannellingItsOwnAttack() const override
	{
		return ChainSwing > 0 || IsDeflecting() || IsCharging() || bHeldAfterCharge;
	}
	/** SHIELD CHARGE IS TRIED FIRST: Deflect is chosen at the same range and comes first in the list. Judgement of L1b. */
	virtual int32 AbilityChosenFirst() const override { return ShieldChargeAbility; }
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
	 * THE VOLLEY COMES BEFORE THE SWORD CHAIN, SO HIS BASIC ATTACK STAYS LAST: the coordinating session's ruling of
	 * 2026-12-12 for slice L2. So within 3 m, with the Volley ready, he chooses the Volley.
	 */
	enum : int32
	{
		DeflectAbility = 0,
		ShieldChargeAbility = 1,
		VolleyAbility = 2,
		SwordChainAbility = 3,
	};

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

	/** "When the player is further than 8 m". */
	static constexpr float ShieldChargeMinRangeCm = 800.0f;

	/** "A line marker 3 m wide for 1.1 s": the warning, and half the line's width. */
	static constexpr float ShieldChargeWindUpSeconds = 1.1f;
	static constexpr float ShieldChargeHalfWidthCm = 150.0f;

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

	/** How long the marked quarters show that the arrows have landed. A judgement of slice L2. */
	static constexpr float VolleyLandedSeconds = 0.4f;

	/** The colour they show it in, sRGB hex: a pale yellow, apart from the warning's red. A judgement of slice L2. */
	static const TCHAR* VolleyLandedColourHex;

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

	/** His leap's clip and his stone's ("Ability_Ultimate 4.367", played once and its last pose held). */
	static const TCHAR* LeapClipName;
	static const TCHAR* StoneClipName;

	/** The two clips as loaded, or null without the pack. For tests. */
	class UAnimSequence* LeapClip() const { return LeapAnimation; }
	class UAnimSequence* StoneClip() const { return StoneAnimation; }

	/** The grey he turns, sRGB hex, on the engine's basic material (ruling J7). A judgement of slice L3. */
	static const TCHAR* StoneColourHex;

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
	// Row 3: Guard
	// ----------------------------------------------------------------------

	/** Three stacks at the start of each life, and again when a phase is reached. */
	static constexpr int32 MostGuard = 3;

	/** "20% less damage taken" a stack. */
	static constexpr float GuardLessPerStack = 0.20f;

	/** The share of a blow Guard lets through at `Stacks`: one less a fifth a stack. */
	static constexpr float GuardDamageTakenShare(int32 Stacks)
	{
		return 1.0f - GuardLessPerStack * static_cast<float>(Stacks < 0 ? 0 : (Stacks > MostGuard ? MostGuard : Stacks));
	}

	/** The stacks it holds now. */
	int32 GuardHeld() const { return GuardStacks; }

	/** Sets the stacks it holds, within 0 and `MostGuard`. A crash takes one (slice L1b); tests set them. */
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

	/** His body and helm in grey, or their own materials again. */
	void WearTheStone(bool bStoneNow);

	/** Plants this Reforged's standards round `ReforgeAt`, away from the player's quarter. */
	void PlantTheStandards();

	/** Marks the next salvo, on the two quarters the last spared, for `SalvoSpacingSeconds`. */
	void MarkTheSalvo(float NowSeconds);

	/** Fires the salvo marked. */
	void FireTheSalvo(float NowSeconds);

	/** Takes the salvo's marker and lines away and sits its sections down. */
	void ClearTheSalvo();

	/** The one he fights: his brain's target, or the first player. */
	AActor* TheOneHeFights() const;

	/** Everyone he fights standing in `First` or `Second`: the Volley's blow and each salvo's. */
	TArray<AActor*> CaughtIn(ECataclysmArenaQuarter First, ECataclysmArenaQuarter Second) const;

	int32 GuardStacks = MostGuard;
	int32 GuardRefilledInPhase = 1;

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

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> LeapAnimation;

	UPROPERTY(Transient)
	TObjectPtr<class UAnimSequence> StoneAnimation;

	/** The engine's basic material, painted grey for the stone. */
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInterface> StoneBase;

	/** His own materials while he is stone, body's then helm's, to put back. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInterface>> OwnMaterials;

	int32 ReforgesBegun = 0;
	bool bLeaping = false;
	bool bStone = false;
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
