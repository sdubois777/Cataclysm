// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/EngineTypes.h"

#include "CataclysmMinionBodyComponent.generated.h"

class ACataclysmMinion;
class ACataclysmProjectile;
class UAnimSequence;
struct FCataclysmWeaponSkill;
class USkeletalMeshComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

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

	/** At most one blow in so many seconds shakes it, and from which bone on. */
	static constexpr double FlinchesEverySeconds = 1.5;
	static const FName FlinchesFromBone;

	/** How often it asks again for files still on their way, and how many times before the cone stays. */
	static constexpr float AskAgainSeconds = 0.25f;
	static constexpr int32 AsksAtMost = 40;

	/** How long after it went off a trap that stays for each enemy is seen live again. */
	static constexpr float LiveAgainSeconds = 0.35f;

	/** A trap the player wears: how large it is then, and how far beside the bone of the hips it hangs. */
	static constexpr float WornSize = 0.3f;
	static constexpr float WornBesideCm = 16.0f;
	static const FName WornOnBone;

	UCataclysmMinionBodyComponent();

	/** Gives a minion just made its body, on the next tick. A machine stands turned by `FacingYaw`. */
	static void Give(ACataclysmMinion& Minion, float FacingYaw);

	/**
	 * How long until this machine is seen to come out of the floor, because its player's blow that brings it falls only then: nought for one that is there at
	 * once. ASKED BY THE SKILL THAT PLACES IT, once its row is on the machine, so that the machine waits as long (`ACataclysmMinion::WaitsForTheBlow`).
	 */
	static float SecondsUntilItComes(const ACataclysmMinion& Minion);

	/**
	 * Gives another thing a skill puts on the floor its body: the row of the table that names `SkillRow` and `TypeName`. It
	 * stands with its foot at `FootAt`, turned by `Yaw`. `InsteadOf` is what is drawn while there is none, or null.
	 * `GroundCm` is how far the ground round it strikes, for a part that shows that (`FCataclysmBodyPart::MadeForGroundCm`).
	 */
	static void GiveTo(AActor& Owner, FName SkillRow, const TCHAR* TypeName, const FVector& FootAt, float Yaw,
					   UPrimitiveComponent* InsteadOf, float GroundCm = 0.0f);

	static UCataclysmMinionBodyComponent* Of(const AActor* Owner);

	//~ What the minion's own code says. Each does nothing for a minion that has no body.
	static void Armed(const ACataclysmMinion& Minion, bool bArmed);
	/** It attacks `Target` now, which may be null. */
	static void Strikes(const ACataclysmMinion& Minion, const AActor* Target);
	/**
	 * A blow has struck it, and not a tick of damage over time: its trunk and arms are jolted while its legs go on. False, and nothing
	 * is shown, for one whose body has no such movement, one that rises or strikes, one that is stunned or dead, and too soon after the last.
	 */
	static bool Flinches(const ACataclysmMinion& Minion);
	/**
	 * A bolt it has just fired is drawn from where its body throws it. FROM A MACHINE THAT HAS A BOLT LYING READY it is that bolt which flies,
	 * without a glow, from where it lay; any other bolt is left as it is. `WayCm` is how far it is to what the bolt is shot at: so long is what its flight
	 * leaves along its way, for a skill with such a look (`ECataclysmVisualMoment::BoltFlies`).
	 */
	static void Throws(const ACataclysmMinion& Minion, ACataclysmProjectile& Bolt, float WayCm = 0.0f);
	/** A blow of its own has landed on `Target`, with all it lays (`FCataclysmMinionBody::bShowsItsHits`). */
	static void BlowLanded(const ACataclysmMinion& Minion, AActor& Target);
	/** Its player has just moved it here from `StoodAt`: a body that `bIsDraggedWhenMoved` is seen to come. ITS RULES ARE HERE ALREADY. */
	static void IsPulledHere(const ACataclysmMinion& Minion, const FVector& StoodAt);
	/** How long the rope to such a body is taut before the body moves: it is seen to be pulled, and not to jump. */
	static constexpr float RopeIsTautSeconds = 0.15f;
	/** A trap goes off, set off by `Enemy`, which may be null. */
	static void GoesOff(const ACataclysmMinion& Minion, const AActor* Enemy);
	static void Ends(const ACataclysmMinion& Minion, ECataclysmBodyEnd How);
	/** Put back by a save: it is shown as it stands, without unfolding or rising again. */
	static void StandsAlready(const ACataclysmMinion& Minion);
	/** A minion just made looks like one this skill placed. A PICTURE ONLY: `SummoningSkillRow`, which its blows credit, stays. */
	static void LooksAsPlacedBy(const ACataclysmMinion& Minion, FName SkillRow);
	/** What a trap or a gadget holds. When its damage type is another than before, so are the light and the body. */
	static void Holds(const ACataclysmMinion& Minion, const FCataclysmWeaponSkill& Skill);
	//~

	/** Chooses and makes the body, or asks again later. Called a tick after `Give`; a test may call it at once. */
	void Dress();

	/** Puts every part where it belongs now. */
	void ShowNow();

	/** Where a part belongs now, seen from where the machine stands. */
	FTransform PartPlaceNow(int32 Index) const;
	bool PartIsSeenNow(int32 Index) const { return Pose.IsSeen(*Body, Index, Now()); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	const FCataclysmMinionBody* GetBody() const { return Body; }
	const FCataclysmBodyPose& GetPose() const { return Pose; }
	/** The world's seconds, which the pose counts in. */
	double Now() const;
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetParts() const { return Parts; }
	USkeletalMeshComponent* GetSkeletal() const { return Skeletal; }
	const USceneComponent* GetStand() const { return Stand; }
	/** True while it breaks the floor where a drag has just brought it: what is drawn for a machine that comes up by a skill's use is not all drawn then. */
	bool ArrivesByADrag() const { return bArrivesByADrag; }
	bool Walks() const { return bWalks; }
	bool HasEnded() const { return bEnded; }
	/** When the clip that plays strikes, in the world's seconds, or below nought. */
	double StrikesAt() const { return ClipStrikesAt; }
	/** When a blow last shook it, in the world's seconds, or below nought. */
	double LastFlinchedAt() const { return FlinchedAt; }

private:
	static UCataclysmMinionBodyComponent* MakeOn(AActor& Owner, float Yaw, UPrimitiveComponent* InsteadOf);
	/** How long until the movement this one's player began in this very moment strikes; nought when none did. */
	static float SecondsUntilItsPlayerStrikes(const ACataclysmMinion& Minion);
	/** The floor breaks round it, once, as it comes (`FCataclysmMinionBody::BreaksTheFloorCm`). */
	void BreakTheFloor();
	/** It strikes, goes off or ends before the movement that places it has struck: it is there from now on. */
	void IsThereByNow();
	/** Null for a body that is not a minion's. */
	ACataclysmMinion* Minion() const;
	const FCataclysmMinionBody* Choose() const;
	/** The foot of what wears it, in the world. */
	FVector Foot() const;
	void ShowTheCone(bool bShown) const;

	/** Which way it faces, how long its wire is and where the floor under it lies: all that is known once it is placed. */
	void ReadHowItIsPlaced();
	/** Where the static parts stand, in the world. */
	FVector StandsAt();
	void MakeParts();
	void TakeOffTheParts();
	/** At the right hip of the player who wears the trap, small. False for one that nobody wears. */
	bool HangOnItsWearer();
	/** What went off with the trap is back. */
	void IsBack();
	void MakeSkeletal();
	void End(ECataclysmBodyEnd How);

	/** Shows a change of the pose, and ticks while anything of it moves. */
	void ShowTheChange();

	void OnMoved(USceneComponent* Moved, EUpdateTransformFlags Flags, ETeleportType Teleport);
	void Step();
	bool HasMoreToStep() const;
	/** The way its enemy lies, or none when its brain has faced nothing yet. */
	TOptional<float> WantedHeadYaw() const;

	void StrikeWithParts(const AActor* Target);
	void StrikeWithAClip(const AActor* Target);
	void BeginTheNextStrike(TWeakObjectPtr<const AActor> Target);
	UAnimSequence* Clip(const TCHAR* Path) const;
	/** Waits or walks, begun at a moment of its own, so that no two made one after the other move together. */
	void PlayWhatItDoes();
	/** From 0 to 1: 0.618 more than that of the minion made before it, which keeps any number of them farthest apart. */
	float OwnShare() const;
	float SecondsBetweenStrikes(const AActor* Target) const;
	/** How fast the strike's clip plays so that it is over before the next, and where in the clip it strikes. */
	void HowItSwings(const UAnimSequence& Swing, const AActor* Target, float& OutRate, float& OutStrikeSeconds) const;

	/** A row of the table, which stands as long as the game runs. */
	const FCataclysmMinionBody* Body = nullptr;

	FCataclysmBodyPose Pose;

	/**
	 * The surface under a trap, looked for once. A TRAP IS PLACED AT ITS PLAYER'S MIDDLE AND FALLS, and is seen on the floor from
	 * its first frame. Once it has landed it is followed wherever it goes. Unset for anything else, and where no floor is found.
	 */
	TOptional<double> FloorZ;
	bool bLanded = false;

	/** The damage type its light shows, or is to show once the files are here. */
	FName LightOf;
	/** It has a body and waits for the files of another. */
	bool bChanges = false;

	/** What another thing than a minion is found by in the table, and where it stands. For a minion, `LooksAsPlacedBy`. */
	FName GivenSkillRow;
	FName GivenTypeName;
	FVector GivenFootAt = FVector::ZeroVector;
	float GivenGroundCm = 0.0f;

	/** The plain shape that is drawn while there is no body. */
	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> Cone;

	/** Where the static parts hang: at the minion's foot, and turned by the pose's `StandYaw` whichever way the minion turns. */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Stand;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	/** The minion's own mesh component. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Skeletal;

	bool bWalks = false;
	bool bEnded = false;
	int32 Asks = 0;

	double ClipStrikesAt = FCataclysmBodyPose::Never;
	/** When the movement that placed it strikes. Read for a body that `bComesWithTheBlow`. */
	double ComesAt = FCataclysmBodyPose::Never;
	/** Where it was dragged from, how long that takes, and where its stand belongs on its owner. */
	FVector DraggedFrom = FVector::ZeroVector;
	double DraggedAt = FCataclysmBodyPose::Never;
	float DraggedForSeconds = 0.0f;
	FVector StandBelongs = FVector::ZeroVector;
	bool IsDragged() const { return DraggedAt != FCataclysmBodyPose::Never; }
	void PutWhereItIsDragged();
	void IsDraggedNoMore();
	bool bWillBreakTheFloor = false;
	bool bArrivesByADrag = false;
	double FlinchedAt = FCataclysmBodyPose::Never;

	FTimerHandle AskAgain;
	FTimerHandle Stepping;
	FTimerHandle NextStrike;
	FTimerHandle LiveAgain;
	FDelegateHandle Moving;
};
