// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"

#include "CataclysmMinionBodyComponent.generated.h"

class ACataclysmMinion;
class UAnimSequence;
class USkeletalMeshComponent;
class UStaticMeshComponent;
struct FCataclysmBodyPart;
struct FCataclysmMinionBody;

/** How a minion leaves, as far as it is seen. One that is cleared away with its floor, or bolted onto another, just goes. */
enum class ECataclysmBodyEnd : uint8
{
	Killed,
	/** Its time ran out. */
	Expired,
	/** A trap, used up by going off. */
	SetOff,
	/** THE ONE PLACE THAT SAYS "THIS MINION EXPLODES": a death's blast, a detonation and Ripened all reach it. */
	Explodes,
};

/**
 * Shows a minion's body (`FCataclysmMinionBodies`) in place of the plain cone, and moves it.
 *
 * IT CHANGES NO RULE. It reads the minion and writes nothing but pictures, and a blow never waits for it: a blow lands when
 * the minion's brain orders it. So that a clip still strikes as the blow lands, the clip of a LATER blow begins ahead of the
 * moment it is due, and the first blow's begins at its strike. (Agreed with the coordinating session, 2026-12-23.)
 *
 * NOTHING RUNS WHILE A MACHINE RESTS. It ticks only while a part moves. A head or a walk is looked at every
 * `StepSeconds`, begun by the engine's word that the minion moved, and no longer than it does.
 *
 * THE BODY IS CHOSEN A TICK AFTER THE MINION IS MADE, because the skill that made it writes its row and its slot after
 * `ACataclysmMinion::Spawn` returns. The cone is hidden until then, and shown again while files are missing.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API UCataclysmMinionBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** How often a head turns on and a walk is looked at, and how far a head turns at once. */
	static constexpr float StepSeconds = 0.12f;
	static constexpr float HeadStepDegrees = 60.0f;

	/** How long the first blow's clip takes to blend in at its strike. */
	static constexpr float FirstStrikeBlendSeconds = 0.1f;

	/** How often it asks again for files still on their way, and how many times before the cone stays. */
	static constexpr float AskAgainSeconds = 0.25f;
	static constexpr int32 AsksAtMost = 40;

	/** How long a new shot takes to lie ready, up to the moment the next is due. */
	static constexpr float LoadsInSeconds = 0.4f;

	/** How fast a part that shuts as its trap goes off is shut. */
	static constexpr float ShutsInSeconds = 0.06f;

	UCataclysmMinionBodyComponent();

	/** Gives a minion just made its body, on the next tick. A machine stands turned by `FacingYaw`. */
	static void Give(ACataclysmMinion& Minion, float FacingYaw);

	static UCataclysmMinionBodyComponent* Of(const AActor* Minion);

	//~ What the minion's own code says. Each does nothing for a minion that has no body.
	static void Armed(const ACataclysmMinion& Minion, bool bArmed);
	/** It attacks `Target` now, which may be null. */
	static void Strikes(const ACataclysmMinion& Minion, const AActor* Target);
	static void GoesOff(const ACataclysmMinion& Minion);
	static void Ends(const ACataclysmMinion& Minion, ECataclysmBodyEnd How);
	/** Put back by a save: it is shown as it stands, without unfolding or rising again. */
	static void StandsAlready(const ACataclysmMinion& Minion);
	//~

	/** Chooses and makes the body, or asks again later. Called a tick after `Give`; a test may call it at once. */
	void Dress();

	/** Puts every part where it belongs now. */
	void ShowNow();

	/** Where a part belongs now, seen from where the machine stands. */
	FTransform PartPlaceNow(int32 Index) const;
	bool PartIsSeenNow(int32 Index) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	const FCataclysmMinionBody* GetBody() const { return Body; }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetParts() const { return Parts; }
	USkeletalMeshComponent* GetSkeletal() const { return Skeletal; }
	const USceneComponent* GetStand() const { return Stand; }
	bool Walks() const { return bWalks; }
	bool HasEnded() const { return bEnded; }
	/** When the clip that plays strikes, in the world's seconds, or below nought. */
	double StrikesAt() const { return ClipStrikesAt; }

private:
	ACataclysmMinion* Minion() const;
	double Now() const;
	void ShowTheCone(bool bShown) const;
	void MakeParts();
	void MakeSkeletal();
	void End(ECataclysmBodyEnd How);

	/** Ticks until every part that opens, shuts or rocks from now on has come to rest. */
	void MovesFor(float Seconds);

	void OnMoved(USceneComponent* Moved, EUpdateTransformFlags Flags, ETeleportType Teleport);
	void Step();
	bool HasMoreToStep() const;
	/** The way its enemy lies, or none when its brain has faced nothing yet. */
	TOptional<float> WantedHeadYaw() const;

	void StrikeWithParts(const AActor* Target);
	void StrikeWithAClip(const AActor* Target);
	void BeginTheNextStrike(TWeakObjectPtr<const AActor> Target);
	UAnimSequence* Clip(const TCHAR* Path) const;
	float SecondsBetweenStrikes(const AActor* Target) const;
	/** How fast the strike's clip plays so that it is over before the next, and where in the clip it strikes. */
	void HowItSwings(const UAnimSequence& Swing, const AActor* Target, float& OutRate, float& OutStrikeSeconds) const;

	const FCataclysmBodyPart* Head() const;

	/** A row of the table, which stands as long as the game runs. */
	const FCataclysmMinionBody* Body = nullptr;

	/** Where the static parts hang: at the minion's foot, and turned by `StandYaw` whichever way the minion turns. */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Stand;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	/** The minion's own mesh component. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Skeletal;

	float StandYaw = 0.0f;
	float HeadYaw = 0.0f;
	bool bArmed = false;
	bool bWalks = false;
	bool bEnded = false;
	int32 Asks = 0;

	//~ Moments, in the world's seconds; `Never` for one that has not come.
	static constexpr double Never = -1.0e6;
	double PlacedAt = Never;
	double ArmedChangedAt = Never;
	double StruckAt = Never;
	double ShotIsBackAt = Never;
	double WentOffAt = Never;
	double MovesUntil = Never;
	double ClipStrikesAt = Never;
	//~

	FTimerHandle AskAgain;
	FTimerHandle Stepping;
	FTimerHandle NextStrike;
	FDelegateHandle Moving;
};
