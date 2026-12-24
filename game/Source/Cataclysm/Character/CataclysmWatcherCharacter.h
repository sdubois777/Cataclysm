// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "CataclysmWatcherCharacter.generated.h"

class ACataclysmDroppedEyeCharacter;
class ACataclysmTelegraphMarker;

/**
 * The Watcher, the boss of an ordinary Void dungeon's boss floors: one great eye on six arms. The owner chose it on
 * 2026-12-23 ("The bosses of the last floors" in `docs/Cataclysm_GDD_v2.md`). STAND WHERE IT DOES NOT LOOK.
 *
 * IT TURNS SLOWLY, 50 degrees a second, and its Stare is begun only at somebody whom an eye of its already sees. So a player
 * who runs round it close by is never stared at, and its other attacks go on meanwhile. From half health on it has three
 * eyes, a third of a circle apart, whose wedges warn and strike together; the player stands in a gap between them.
 *
 * IT IS A GATEKEEPER BY ITS ROW, so a boss floor is as strong as it was, and every rule that asks for a floor's boss finds
 * it. The dungeon game mode chooses this class (`GatekeeperClassHere`). A Hollow's lets it sleep.
 *
 * ITS BODY IS NOT MADE YET and stands in `FCataclysmVoidBodies::Watcher`.
 */
UCLASS()
class CATACLYSM_API ACataclysmWatcherCharacter : public ACataclysmGatekeeperCharacter
{
	GENERATED_BODY()

public:
	ACataclysmWatcherCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool ResolveBody(bool bIncludeAnimation = true) override;
	virtual FString NameInsteadOfItsRow() const override { return WatcherName; }
	virtual float AttackReachCm() const override { return WalksUpToCm; }
	virtual float FightCameraDistanceCm() const override { return CameraCm; }
	virtual float DesignedSecondsBetweenAttacks() const override;

	static const TCHAR* WatcherName;

	/** In the order its brain chooses in. */
	enum : int32 { SnapAbility = 0, StareAbility = 1, StampAbility = 2 };

	/** A phase no fight reaches: an attack held back has it. */
	static constexpr int32 PhaseNeverReached = 1000;

	static constexpr float ThreeEyesHealthFraction = 0.5f;
	static constexpr float TurnsDegreesPerSecond = 50.0f;

	/** Between its attacks once it has three eyes; the Gatekeeper's 3 until then. The coordinating session, 2026-12-23. */
	static constexpr float ThreeEyesSecondsBetweenAttacks = 2.0f;
	static constexpr float CameraCm = 1200.0f;

	/** JUDGEMENT: it walks until it is this near, so that Snap comes into play, and Stamp reaches a little further. */
	static constexpr float WalksUpToCm = 500.0f;

	/** All round it. 0.4 s and the way out at 3.5 m/s, from beside its body: 1.49 s. */
	static constexpr float SnapRadiusCm = 500.0f;
	static constexpr float SnapWarningSeconds = 1.5f;
	static constexpr float SnapCooldownSeconds = 10.0f;
	static constexpr float SnapDamagePercent = 200.0f;

	static constexpr float StareReachCm = 1200.0f;
	static constexpr float StareAngleDegrees = 45.0f;
	static constexpr float StareWarningSeconds = 1.5f;
	static constexpr float StareCooldownSeconds = 6.0f;
	static constexpr float StareDamagePercent = 150.0f;
	static const TCHAR* StareTags;

	/** On whoever it fights: 0.4 s and 3 m at 3.5 m/s. */
	static constexpr float StampReachCm = 600.0f;
	static constexpr float StampRadiusCm = 300.0f;
	static constexpr float StampWarningSeconds = 1.2571f;
	static constexpr float StampDamagePercent = 100.0f;

	/** The eyes it drops. The first comes sooner than the next ones do, a JUDGEMENT. */
	static constexpr float FirstEyeAfterSeconds = 6.0f;
	static constexpr float SecondsBetweenEyes = 12.0f;
	static constexpr int32 MostEyes = 2;
	static constexpr float EyeLiesFromItsMiddleCm = 300.0f;
	static constexpr float EyeHealthShare = 0.02f;

	/** Which ways its eyes look, the first the way it faces: one, or three from half health on. */
	static TArray<FVector> WaysItLooks(const FVector& Facing, bool bThreeEyes);

	bool HasThreeEyes() const { return CurrentPhase() > 1; }

	/** Whether somebody there is in the middle of what one of its eyes would burn. */
	bool AnEyeSees(const FVector& Where) const;

	/** The eyes it has dropped that still live. */
	TArray<ACataclysmDroppedEyeCharacter*> EyesLying() const;

	/** Drops one beside it, or null where there is no floor for it on any side. */
	ACataclysmDroppedEyeCharacter* DropAnEye();

	/** The warnings it has drawn itself: Stare's wedges or Stamp's circle. Read by tests. */
	const TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>>& Markers() const { return AttackMarkers; }

protected:
	virtual void StartPendingWindUpClip() override;

private:
	bool FightsSomebody() const;
	void StepTheEyes(float DeltaSeconds);
	void StepTheCamera();
	void DismissItsMarkers();
	void EndItsEyes();

	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> AttackMarkers;
	TArray<TWeakObjectPtr<ACataclysmDroppedEyeCharacter>> Eyes;

	/** What the Stare being warned of will strike: the marked ground, wherever it is by then. */
	FVector StareFrom = FVector::ZeroVector;
	TArray<FVector> StareWays;

	float SecondsToTheNextEye = FirstEyeAfterSeconds;
	int32 EyesDropped = 0;

	UPROPERTY()
	TArray<TObjectPtr<class UAnimSequence>> AttackClips;

	UPROPERTY()
	TObjectPtr<class UAnimSequence> AwakeIdle;

	UPROPERTY()
	TObjectPtr<class UAnimSequence> AsleepIdle;
};
