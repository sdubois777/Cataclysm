// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "CataclysmWhipRope.generated.h"

class UStaticMeshComponent;
enum class ECataclysmVisualMoment : uint8;
struct FCataclysmVisualPlace;

/**
 * THE LASH OF A WHIP AS A ROPE: 29 points in a row that begin at the end of the handle. The owner, 2026-12-25, playing: "we should really
 * animate the whips and just let them drag on the ground. Right now it looks crazy lol".
 *
 * NO PHYSICS SCENE AND NO CLOTH, so it costs a few hundredths of a millisecond and does the same on every computer. It moves in steps of one
 * length, whatever the length of a picture. A piece is never longer than it is made, but in a blow that reaches further than the lash is long;
 * a point on the floor slides only while its piece is pulled, and the floor brakes it. Every length is a centimetre and every place one of the world.
 */
struct CATACLYSM_API FCataclysmWhipRope
{
	static constexpr int32 Pieces = 28;
	static constexpr double PieceCm = 12.5;
	static constexpr double LengthCm = Pieces * PieceCm;
	/** "The whip's lash is as long as it strikes at any attack range" (docs/DECISIONS.md): in a blow it is drawn out so many times at most. */
	static constexpr double DrawnOutAtMost = 1.5;
	static constexpr double StepSeconds = 1.0 / 120.0;
	/** How many steps it settles where it is laid. All, and it lies in its first picture as it will lie: 0.4 ms, after a stair, a leap or a load.
	 *  Few after a blow, because that is every attack: it comes to rest where one sees it. */
	static constexpr int32 SettlesAll = 120;
	static constexpr int32 SettlesAfterABlow = 12;
	/** A longer picture than this is taken as one of this length: what a stop of the game missed is not caught up with. */
	static constexpr double LongestPictureSeconds = 0.1;

	/** How a blow goes that draws no lash of its own: out to its reach, held there, down to the floor. */
	static constexpr double OutSeconds = 0.07;
	static constexpr double HeldSeconds = 0.1;
	static constexpr double FallsSeconds = 0.35;

	/** Where each point is. The first is the end of the handle. */
	TStaticArray<FVector, Pieces + 1> At{InPlace, FVector::ZeroVector};

	/** Half as thick as the lash is there: so high over the floor its middle lies. */
	static double HalfThickAt(int32 Point);

	/** Lays it down anew: from the hand to the floor and away behind the holder. */
	void Lay(const FVector& Hand, const FVector& HandleWay, const FVector& Behind, double FloorZ, int32 Settles = SettlesAll);

	/** One picture of the game: the hand is there now, its handle points that way, and the floor is that high. */
	void Advance(const FVector& Hand, const FVector& HandleWay, double FloorZ, double Seconds);

	/** Throws it out straight, `ReachCm` far, and lets it fall along that line. On the floor it has its own length again. */
	void Shoot(const FVector& Toward, double ReachCm);
	bool IsShooting() const { return ShotSeconds >= 0.0; }

	/** The points for this picture: the hand may be a part of a step further than the last step had it. */
	TStaticArray<FVector, Pieces + 1> Seen(const FVector& Hand, double FloorZ) const;

private:
	using FPoints = TStaticArray<FVector, Pieces + 1>;

	void Step(const FVector& Hand, const FVector& HandleWay, double FloorZ);
	void StepOfAShot(const FVector& Hand, const FVector& HandleWay, double FloorZ);
	/** From the hand outward: no piece longer than it may be now, and no point under the floor. */
	void Hold(FPoints& Points, double FloorZ) const;
	/** From the hand to the floor and straight away. */
	static void LayDown(FPoints& Points, const FVector& Hand, const FVector& Along, double FloorZ);

	FPoints Speed{InPlace, FVector::ZeroVector};
	/** Where the hand was in the last step, and what is left of the last picture. */
	FVector LastHand = FVector::ZeroVector;
	double LeftSeconds = 0.0;

	/** The blow it makes: below nought for none. */
	double ShotSeconds = -1.0;
	double ShotCm = 0.0;
	/** So many times as long as it is made it may be now: 1 but in a blow. */
	double DrawnOut = 1.0;
	FVector ShotToward = FVector::ZeroVector;
	FPoints ShotFrom{InPlace, FVector::ZeroVector};
};

/**
 * The whip in a hand, drawn: the handle turns with the hand and the lash is an `FCataclysmWhipRope`.
 *
 * THE COIL STAYS THE HAND'S OWN MODEL AND IS ONLY NOT DRAWN, because effects, tests and the skills that plant, bury or throw the weapon ask the
 * hand for it. Without the model of the rope the coil is drawn as before.
 *
 * ONE LASH IS SEEN IN A BLOW: a skill that draws a lash of its own hides this one for that time (`BlowsOf` in the .cpp says which), and any
 * other blow is made by this one.
 */
UCLASS()
class CATACLYSM_API UCataclysmWhipRopeComponent : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	UCataclysmWhipRopeComponent(const FObjectInitializer& ObjectInitializer);

	/** The weapon base that is drawn so, and its model. */
	static const FName Base;
	static const TCHAR* const MeshPath;

	/** Gives this hand a rope, or takes it away. Asked each time the weapons are drawn, and changes nothing for one that has it already. */
	static void Dress(UStaticMeshComponent& Hand, bool bHoldsAWhip);
	/** The rope in this hand, or null. */
	static UCataclysmWhipRopeComponent* In(const UStaticMeshComponent* Hand);

	/** A skill of the user's shows this moment now. Where that is a lash of its own, the hand's is not drawn. */
	static void OnMoment(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, const FCataclysmVisualPlace& Place);
	/** The same for what is seen until it ends. */
	static void OnLasting(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, const TArray<TWeakObjectPtr<UObject>>& Shown,
						  bool bFromADevice);
	/** A blow without a look of its own: the hand's lash makes it. */
	static void OnPlainBlow(const AActor& User, const FVector& Toward, float ReachCm, bool bLeft);

	/** Whether the lash is drawn now, or a skill's own in its place. */
	bool IsLashSeen() const { return bLashSeen; }
	const FCataclysmWhipRope& Rope() const { return Lash; }
	/** How often it was laid down anew. For the tests. */
	int32 TimesLaid() const { return Laid; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	/** The user's rope that makes this blow: the left hand's for one of the left hand, and the only one when there is one. */
	static UCataclysmWhipRopeComponent* Striking(const AActor& User, bool bLeft);

	void HideFor(float Seconds, const FVector& Toward);
	void ShowLash(bool bShown);
	/** How high the floor under the holder is. */
	double FloorZ();
	/** Puts each bone where its point is. */
	void Pose(const FVector& Hand, double Floor);

	FCataclysmWhipRope Lash;
	/** Each bone of the model at rest, in the model's own space. */
	TArray<FTransform> AtRest;
	FBox SeenIn{ForceInit};

	/** The blow it lies along when it is seen again; nought for behind the holder. */
	FVector LastBlow = FVector::ZeroVector;
	double HiddenUntil = 0.0;
	TArray<TWeakObjectPtr<UObject>> HiddenWhile;
	bool bLashSeen = true;

	bool bLaid = false;
	/** Its holder is somewhere else since it was laid, so the next time it settles all its steps. */
	bool bElsewhere = true;
	int32 Laid = 0;
	FVector HandBefore = FVector::ZeroVector;
	TOptional<double> KnownFloor;
	/** Where the hand left the floor, and since when. */
	double InTheAirSeconds = 0.0;
	FVector LeftTheFloorAt = FVector::ZeroVector;
};
