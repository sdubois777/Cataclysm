// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "CataclysmWarCreatureCharacter.generated.h"

class UAnimSequence;

/**
 * What every War creature shares: a Paragon hero's body worn in a chosen skin, its idle and jog, its ordinary swing
 * clips played in turn, its four hit reactions, its deaths, and an ability clip lined up so its blow falls as the
 * wind-up ends. Slice 1a of the War creatures plan, 2026-12-10 (`docs/Proposal_War_Creatures.md`, merged in #3194).
 *
 * WHY A BASE CLASS. Each creature dressed before this one carries its own copy of the same body, loop, one-shot and
 * wind-up code -- the Lich's is about 250 lines of its 563 -- and War has six creatures to dress. Each War creature
 * names its art and its abilities; this class does the rest. Later War slices (squads, formation, the leader's orders)
 * hang off this class too.
 *
 * WHAT A SUBCLASS SETS IN ITS CONSTRUCTOR: `CreatureLabel`, `BodyMeshPath` (the skin), `AnimationFolder`, the clip
 * names, `AbilityClipNames` and `AbilityReleaseSeconds` (one of each per entry of `EnemyAbilities`, in its order), the
 * capsule, and `SetHitReactionClipsIn` after the folder. WHAT IT OVERRIDES: `EnemyAbilities`, `UseEnemyAbility`, and
 * `AttackTarget` when its ordinary attack is a swing (`PlaySwingAt`) rather than an ability.
 *
 * THE ART IS A PARAGON PACK, only in the main checkout (gitignored, as every pack is). Without it `ResolveBody` keeps
 * the placeholder cylinder and every rule still runs; the tests that check the body report a skipped half.
 * Every Paragon hero's hit reactions are ADDITIVE (`AAT_LocalSpaceBase` in each `.uasset`, read 2026-12-10), so the
 * body plays through `UCataclysmCreatureAnimInstance`, as the Succubus's does.
 */
UCLASS(Abstract)
class CATACLYSM_API ACataclysmWarCreatureCharacter : public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmWarCreatureCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(UAnimSequence* Clip) override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;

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

protected:
	// ---- What a subclass names, in its constructor -------------------------------------------------------------------

	/** For log lines: "Shieldbearer", "Archer". */
	const TCHAR* CreatureLabel = TEXT("War creature");

	/** The skin: a skeletal mesh of the hero's own skeleton. Every Paragon skin is a mesh of its own. */
	const TCHAR* BodyMeshPath = nullptr;

	/** The hero's animation folder, which `ClipPathIn` joins to each clip name. */
	const TCHAR* AnimationFolder = nullptr;

	const TCHAR* IdleClipName = nullptr;
	const TCHAR* JogClipName = nullptr;
	TArray<const TCHAR*> SwingClipNames;
	TArray<const TCHAR*> DeathClipNames;

	/** One per entry of `EnemyAbilities`, in its order; nullptr for an ability with no clip. */
	TArray<const TCHAR*> AbilityClipNames;

	/** When each ability clip releases its blow, in seconds into the clip at its authored speed. */
	TArray<float> AbilityReleaseSeconds;

	/** Half the capsule's height: the mesh is dropped by this so its feet stand on the capsule's bottom. */
	float CapsuleHalfHeightCm = 90.4f;

	// ---- What a subclass calls ---------------------------------------------------------------------------------------

	/**
	 * The ordinary attack as a swing: the next swing clip, fitted inside the attack interval, and the blow dealt to
	 * `Target` when the clip strikes (`StrikeWhenTheSwingConnects`). `StrikeSeconds` of zero is NOT MEASURED, and the
	 * blow lands at once, as the Hellhound's and the Wraith's do until their clips are read.
	 */
	void PlaySwingAt(AActor* Target, float StrikeSeconds);

	/** Plays a clip once over the loop, never slower than authored, faster only to fit `HoldSeconds`; its length. */
	float PlayOneShot(UAnimSequence* Animation, float HoldSeconds = 0.0f);

	/** Plays a clip once at exactly `Rate`; its length at that rate. */
	float PlayOneShotAtRate(UAnimSequence* Animation, float Rate);

private:
	void UpdateLoopingAnimation();
	void StartPendingWindUpClip();
};
