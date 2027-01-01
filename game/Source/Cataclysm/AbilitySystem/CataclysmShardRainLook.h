// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmShardRainLook.generated.h"

class UInstancedStaticMeshComponent;

/**
 * SHARD RAIN: BLACK SHARDS LIKE BROKEN GLASS COME UP BEHIND THE SHOULDER, one after another, fly, and stay stuck in the enemies (`docs/Skill_Looks.md`, "Void").
 * Only what is seen; the shots and the splinter are the skill's own rules.
 *
 * The model and its material are made by `tools/generate_shard_rain.py`.
 */
struct CATACLYSM_API FCataclysmShardRainLook
{
	static const TCHAR* const SkillRow;
	static const TCHAR* const Model;
	static const TCHAR* const Material;

	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;

	/** What happens to the shards of one enemy as another one strikes it. */
	struct FRoom
	{
		/** The new one stays in it. Else it breaks. */
		bool bSticks = true;
		/** And this one of those that were there falls out. */
		int32 FallsOut = INDEX_NONE;
	};

	/**
	 * AT MOST SO MANY IN ONE ENEMY, the oldest falls out first. A character with much attack speed strikes one enemy many times a second: then what is there
	 * stays for a moment and the new one breaks on it, or nobody could tell one from the next. Of several that strike in one frame one stays.
	 */
	static FRoom RoomFor(TConstArrayView<float> AgesInSeconds);
	static constexpr int32 MostInOne = 3;
	static constexpr float StaysAtLeastSeconds = 0.3f;
	/** And in all enemies together, for one user. */
	static constexpr int32 MostStuck = 48;
	/** Loose pieces at once. Past these none is added. */
	static constexpr int32 MostLoose = 56;
	/** With more in the air than this, none has splinters behind it. */
	static constexpr int32 MostWithATail = 16;
	/** And flashes where one went in. */
	static constexpr int32 MostFlashes = 12;
	/** `PIECES` in `tools/shard_rain_shapes.py`: three broken pieces, none like the next. */
	static constexpr int32 Shapes = 3;

	/** SO MANY STAND BEHIND THE SHOULDER with this time between two throws: each is there at least `SeenAtLeastSeconds` before the hand sends it off. */
	static int32 WaitingFor(float EverySeconds);
	static constexpr float SeenAtLeastSeconds = 0.3f;
	static constexpr int32 LeastWaiting = 3;
	static constexpr int32 MostWaiting = 6;
};

/** ALL THE GLASS OF ONE USER, one drawn thing however many pieces there are. Gone when no piece is left and none is to come. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmShardRain : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmShardRain();

	/** The user's one, made if there is none. Null when its model is not here. */
	static ACataclysmShardRain* Of(const AActor& User);

	/** The skill has begun: pieces come up behind the shoulder until `StopRising`. ONCE FOR EACH USE: two may run at once, and the glass is one. */
	void BeginRising();
	void StopRising();
	/** So many are held back round the user now (`ECataclysmVisualMoment::Gathers`): each that is new comes to a place of its own, and of those that are
	 *  too many the first fall. With `bLetsGo` every shot that begins from now until the next call is one of them. */
	void Gather(int32 HowMany, bool bLetsGo = false);
	/** One was loosed. It sets off from where it was gathered while those are let go (`bLetsGo`), from behind the shoulder when it was loosed at the
	 *  user, else from where it is. */
	void Flies(USceneComponent& Shot, bool bFromTheUser);
	/** One struck this enemy, on its way from there. */
	void Strikes(AActor& Struck, const FVector& Way);

	/** The time from one throw to the next that is shown before two throws have told it: the row's `Interval`. */
	static constexpr float FirstEverySeconds = 0.25f;
	/** So long it takes from behind the shoulder on to the way the shot flies. */
	static constexpr float SetsOffSeconds = 0.1f;
	/** The blow comes a moment before the splinter is laid, so it is not asked for sooner. */
	static constexpr float NotAskedForSeconds = 0.25f;
	/** In one that died they go down with the body and are gone in fine dots after so long. */
	static constexpr float StaysInTheDeadSeconds = 0.5f;
	static constexpr float FallsSeconds = 0.45f;
	/** A whole piece that falls breaks on the floor, or is gone after so long where it finds none. */
	static constexpr float WholeFallsSeconds = 1.0f;
	static constexpr float FlashSeconds = 0.1f;
	/** So long one takes to come up, and the next begins at least so much later. */
	static constexpr float ComesUpSeconds = 0.15f;
	static constexpr float OneAfterAnotherSeconds = 0.07f;
	/** Where along the model the skin of the body lies: `SKIN_AT` in `tools/shard_rain_shapes.py`. */
	static constexpr float SkinAtCm = 12.0f;
	/** How large they are drawn, of a metre and of the model's width: 72 cm long and 17 to 20 wide. IN AN ENEMY AS LARGE AS IN THE AIR, and 45 cm of it stick out. */
	static constexpr float DrawnLong = 0.72f;
	static constexpr float DrawnWide = 0.75f;
	/** ONE THAT KILLED AND FLIES ON is drawn out of the dead body first, so far and in so long. */
	static constexpr float PullsOutSeconds = 0.1f;
	static constexpr double PullsOutCm = 42.0;
	/** One that struck before it had caught up with its shot comes the rest of the way in so long. */
	static constexpr float ComesTheRestSeconds = 0.1f;
	/** The gathered come after a user that turns: in so long two thirds of the way. */
	static constexpr double GatheredLagsSeconds = 0.18;
	/** It turns once about its long axis on so much of its way. */
	static constexpr double TurnsOnceInCm = 800.0;

	/** Read by tests. */
	bool IsRising() const { return Uses > 0; }
	int32 WaitingNow() const { return Waiting.Num(); }
	int32 GatheredNow() const { return Gathered.Num(); }
	/** Where the gathered are drawn, those that are drawn yet. */
	TArray<FTransform> GatheredAt() const;
	int32 FlashesNow() const { return Flashes.Num(); }
	int32 FlyingNow() const { return Flying.Num(); }
	int32 StuckNow() const { return Stuck.Num(); }
	int32 StuckIn(const AActor& Body) const;
	int32 LooseNow() const { return Loose.Num(); }
	/** Where the first of those in the air is drawn. */
	TOptional<FVector> FirstFlyingAt() const;
	const UInstancedStaticMeshComponent* DrawnWith() const { return Glass; }

	virtual void Tick(float DeltaSeconds) override;

private:
	/** One that stands behind the shoulder. ITS NUMBER SAYS where in the fan, which piece it is and how it is lit, until it breaks. */
	struct FWaiting
	{
		int32 Number = 0;
		double From = 0.0;
		/** Where it was drawn last. */
		TOptional<FTransform> Was;
	};
	struct FFlying
	{
		TWeakObjectPtr<USceneComponent> Shot;
		int32 Number = 0;
		double FlownCm = 0.0;
		/** Where it was behind the shoulder, and how it lay there. */
		FVector From = FVector::ZeroVector;
		FQuat Lay = FQuat::Identity;
		bool bSetsOff = false;
		double At = 0.0;
		FVector Was = FVector::ZeroVector;
		FVector Way = FVector::ForwardVector;
		bool bStruck = false;
		/** It is drawn out of a body it killed before it sets off. */
		bool bPullsOut = false;
		/** How much larger it was where it came from. */
		float Big = 1.0f;
		/** How it was drawn last. */
		FQuat Lies = FQuat::Identity;
	};
	/** One that is held back round the user. ITS PLACE is one of those in the file, until it is loosed. */
	struct FGathered
	{
		int32 Number = 0;
		int32 Place = 0;
		double From = 0.0;
		TOptional<FTransform> Was;
	};
	struct FStuck
	{
		TWeakObjectPtr<AActor> Body;
		TWeakObjectPtr<USceneComponent> On;
		FName Bone;
		/** Its place and direction beside that bone. */
		FVector Place = FVector::ZeroVector;
		FQuat Lay = FQuat::Identity;
		double At = 0.0;
		double DiedAt = -1.0;
		float Big = 1.0f;
		int32 Number = 0;
		int32 Site = 0;
		/** How high its body's feet are. */
		double FloorCm = 0.0;
		/** Where it was last seen, for the moment its body is gone. */
		FTransform Seen;
		/** Where it was drawn as its blow fell, when its shot was far ahead of it. */
		TOptional<FTransform> ComesFrom;
	};
	struct FLoose
	{
		FVector At = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		FQuat Lay = FQuat::Identity;
		FVector About = FVector::UpVector;
		float Long = 0.2f;
		float Wide = 0.3f;
		int32 Number = 0;
		double From = 0.0;
		/** A WHOLE PIECE breaks where it comes down. */
		bool bWhole = false;
		double FloorCm = -UE_BIG_NUMBER;
	};
	struct FFlash
	{
		FVector At = FVector::ZeroVector;
		float Rolled = 0.0f;
		double From = 0.0;
	};

	/** Where this one waits behind the user's shoulder: each at its own place in an uneven fan. */
	bool BehindTheShoulder(int32 Number, FTransform& Out) const;
	/** Breaks here into a few small pieces. */
	void Break(const FVector& At, const FVector& Way, int32 Pieces);
	/** A whole piece falls from here. */
	void Fall(const FTransform& From, const FVector& Speed, float Big, int32 Number, double FloorCm);
	void FallOut(const FStuck& One);
	/** One more is drawn this frame. `Moved` is how far it has come since the frame before: without it whatever is fast leaves a smear behind it. */
	void Write(const FVector& At, const FVector& Moved, const FQuat& Lay, float Long, float Wide, int32 Number, float Stick = 0.0f, float Flash = 0.0f, float SeeThrough = 0.0f);
	void ShowTheWaiting(double Now);
	void ShowTheGathered(double Now, float DeltaSeconds);
	/** THE ONE IN THE BODY IS THE ONE THAT FLIES ON: it is taken out of it. */
	void PullOutOfTheDead(FFlying& One, double Now);
	void ShowTheFlying(double Now);
	void ShowTheStuck(double Now);
	void ShowTheLoose(double Now, float DeltaSeconds);
	void ShowTheFlashes(double Now);
	/** Hands everything that was written to the one drawn thing. */
	void Draw();

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Glass;

	TWeakObjectPtr<const AActor> User;
	TArray<FFlying> Flying;
	TArray<FStuck> Stuck;
	TArray<FLoose> Loose;
	TArray<FFlash> Flashes;
	/** THE FIRST GOES FIRST. */
	TArray<FWaiting> Waiting;
	TArray<FGathered> Gathered;
	/** Whether they are let go now (`FCataclysmVisualPlace::bLetsGo`), so that a shot which begins is one of them. */
	bool bLetsThemGo = false;
	/** Which way the gathered are turned, in degrees: after the user, a little late. */
	double GatheredYaw = 0.0;
	/** How many uses of the skill run now. */
	int32 Uses = 0;
	double ThrewAt = -1.0;
	float EverySeconds = FirstEverySeconds;
	/** Given to one piece after another. */
	int32 NextNumber = 0;
	int32 Struck = 0;

	/** What one piece tells the material, as `tools/shard_rain_texts.py` says. */
	static constexpr int32 NumbersEach = 7;
	TArray<FTransform> Places;
	TArray<FTransform> PlacesBefore;
	TArray<float> Numbers;
};
