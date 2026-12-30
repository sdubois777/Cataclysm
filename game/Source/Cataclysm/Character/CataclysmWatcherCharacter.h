// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "CataclysmWatcherCharacter.generated.h"

class ACataclysmDroppedEyeCharacter;
class ACataclysmTelegraphMarker;

/**
 * The Watcher, the boss of an ordinary Void dungeon's boss floors: a heavy crawler on two huge front arms, three eyes in one
 * wide mouth. The owner chose it on 2026-12-23 ("The bosses of the last floors" in `docs/Cataclysm_GDD_v2.md`). STAND WHERE IT
 * DOES NOT LOOK.
 *
 * IT TURNS SLOWLY, 50 degrees a second, and its Stare is begun only at somebody whom an eye of its already sees. So a player
 * who runs round it close by is never stared at, and its other attacks go on meanwhile. From half health on an eye opens on
 * the back of each shoulder too: three looks, a third of a circle apart, whose wedges warn and strike together; the player
 * stands in a gap between them. Each wedge leaves from its own eye.
 *
 * IT IS A GATEKEEPER BY ITS ROW, so a boss floor is as strong as it was, and every rule that asks for a floor's boss finds
 * it. The dungeon game mode chooses this class (`ClassAtRungHere`). A Hollow's lets it sleep.
 *
 * WHILE AN ATTACK WARNS IT TURNS SO THAT THE BLOW FALLS ON WHAT IS MARKED and not after the player: a Stamp comes down with the
 * limb of the quarter of the circle the mark lies in.
 *
 * ITS BODY stands in `FCataclysmVoidBodies::Watcher`.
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
	virtual void BeginsToWake() override;
	/** While it spits an eye: it stands and begins no attack until the eye has left its mouth. */
	virtual bool IsChannellingItsOwnAttack() const override { return SpitSecondsLeft > 0.0f; }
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
	/** Clear of its arms, which reach 3 m to each side. Where no floor is free that far out, nearer by these steps. */
	static constexpr float EyeLiesFromItsMiddleCm = 450.0f;
	static constexpr float EyeLiesAtLeastCm = 250.0f;
	static constexpr float EyeLiesNearerByCm = 50.0f;
	/** JUDGEMENT: two eyes do not lie closer together than this. */
	static constexpr float BetweenItsEyesCm = 150.0f;
	static constexpr float EyeHealthShare = 0.02f;

	/** Which ways its eyes look, the first the way it faces: one, or three from half health on. */
	static TArray<FVector> WaysItLooks(const FVector& Facing, bool bThreeEyes);

	bool HasThreeEyes() const { return CurrentPhase() > 1; }

	/** One Stare: where its wedge begins, on the floor under the eye, which way it goes and how far. */
	struct FStare
	{
		FVector From = FVector::ZeroVector;
		FVector Way = FVector::ForwardVector;
		float ReachCm = 0.0f;
	};

	/**
	 * The Stares it would make at `AimedAt`: the eye that has to turn least looks straight at that place and the others a third
	 * of a circle from it, each from where that eye is as the blow falls. NO PART OF A WEDGE LIES FARTHER THAN `StareReachCm`
	 * from its middle. `OutFacing` is the way its body faces then.
	 */
	TArray<FStare> StaresAt(const FVector& AimedAt, FVector& OutFacing) const;

	/** Whether somebody there is in the middle of what one of its eyes would burn. */
	bool AnEyeSees(const FVector& Where) const;

	/** The eyes it has dropped that still live. */
	TArray<ACataclysmDroppedEyeCharacter*> EyesLying() const;

	/** Drops one beside it, or null where there is no floor for it on any side. */
	ACataclysmDroppedEyeCharacter* DropAnEye();

	/** Where the next eye would lie: the nearest free floor to the side it is spat to. False where there is none. */
	bool FindsAPlaceForAnEye(FVector& OutPlace) const;

	/** Which of the mouth's eyes it spits next: an index into the body's `SpitBones`. */
	int32 NextSpitBone() const;

	/** The way its body turns to while an attack of its warns; nought when none does. For the tests. */
	FVector GetFacingForTheBlow() const { return FacingForTheBlow; }

	/** The clip of the Stamp being warned of. For the tests. */
	const FCataclysmVoidClip* GetPendingClip() const { return PendingClip; }

	/** Whether the eyes on its shoulders are open, which is a look: `HasThreeEyes` is the rule. */
	bool ShouldersAreOpen() const { return bShouldersOpen; }

	/** The light of its eyes, which grows while a Stare warns. For the tests. */
	const FCataclysmVoidLight& GetLight() const { return Light; }

	/** The warnings it has drawn itself: Stare's wedges or Stamp's circle. Read by tests. */
	const TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>>& Markers() const { return AttackMarkers; }

protected:
	virtual void StartPendingWindUpClip() override;
	virtual void PlayPhaseChangeClip(float Seconds) override;
	virtual bool ChooseItsLoop(bool bWalking, class UAnimSequence*& Loop, float& Rate) const override;
	virtual bool ChangesItsLoopUnderAClip() const override { return true; }

private:
	bool FightsSomebody() const;
	void StepTheEyes(float DeltaSeconds);
	void StepTheCamera();
	void DismissItsMarkers();
	void EndItsEyes();
	void StepItsShoulders(float DeltaSeconds);
	/** Opens the shoulders' eyes: every clip from now on is one with them open. */
	void OpenItsShoulders(float WithinSeconds);
	/** Hides those of the mouth's eyes that lie on the floor and shows the others. */
	void ShowItsMouth();
	/** Turns its body to `Way` at its own speed, whatever its brain faced. */
	void FaceForTheBlow(const FVector& Way);
	/** The loaded clip of that name, the one with open shoulders once they are. */
	class UAnimSequence* ClipNow(const TCHAR* Name) const;
	/** A place measured from its middle on the floor while it faces `Facing`, at the size it has. */
	FVector FromItsMiddle(const FCataclysmVoidEye& Eye, const FVector& Facing) const;

	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> AttackMarkers;
	TArray<TWeakObjectPtr<ACataclysmDroppedEyeCharacter>> Eyes;

	/** What the Stare being warned of will strike: the marked ground, wherever it is by then. */
	TArray<FStare> Stares;
	FVector FacingForTheBlow = FVector::ZeroVector;
	const FCataclysmVoidClip* PendingClip = nullptr;

	float SecondsToTheNextEye = FirstEyeAfterSeconds;
	/** Until the eye it is spitting leaves its mouth; 0 when it spits none. */
	float SpitSecondsLeft = 0.0f;

	bool bShouldersOpen = false;
	bool bRises = false;
	TArray<FName> HiddenBones;

	/** How fast it turns, in degrees a second, to the right positive; and the way it faced a moment ago. */
	float TurnsNow = 0.0f;
	float FacedYaw = 0.0f;
	mutable bool bPlaysATurn = false;

	FCataclysmVoidLight Light;

	/** Every clip of the table, by its name; those with open shoulders under theirs. */
	UPROPERTY()
	TMap<FName, TObjectPtr<class UAnimSequence>> Clips;
};
