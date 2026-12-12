// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "CataclysmWarlordCharacter.generated.h"

/**
 * THE WARLORD, THE WAR CATACLYSM'S BOSS (`docs/Proposal_War_Cataclysm_Boss.md`, accepted). A Gatekeeper by class, as both
 * other Cataclysm bosses are, so it keeps the Gatekeeper's stat row, its phase machinery, its hit reactions and its clip
 * player; everything it does is its own.
 *
 * SLICE L1a OF ITS FIRST LIFE (100% to 66%): its body and helm, the sword chain, Guard, Deflect and its phase thresholds.
 * Shield Charge and the crash into a gate that strips Guard are slice L1b, which needs the colosseum's shape from the
 * War arena's W3 slice. UNTIL L1b NOTHING STRIPS GUARD, so the Warlord takes 60% less for the whole fight: L1a is not
 * for a package the owner plays (the coordinating session, 2026-12-11).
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
	/**
	 * THE SECOND AND THIRD SWINGS AND THE STANCE HOLD THE BRAIN, which starts nothing else and does not turn him. NOT THE
	 * FIRST SWING: the brain is winding that one up itself, and a wind-up the brain drops must not leave him held.
	 */
	virtual bool IsChannellingItsOwnAttack() const override { return ChainSwing > 0 || IsDeflecting(); }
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

	enum : int32
	{
		DeflectAbility = 0,
		SwordChainAbility = 1,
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

	bool bDeflecting = false;
	float StanceEndsAt = 0.0f;
	int32 SentBackThisStance = 0;
	TArray<TWeakObjectPtr<class ACataclysmProjectile>> SentBack;
};
