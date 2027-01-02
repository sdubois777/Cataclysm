// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmModelLook.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;

/** ONE MODEL AT ONE PLACE. Its material makes it come, live and go, from the time and the seven numbers it is told here. */
struct FCataclysmModelPiece
{
	const TCHAR* Model = nullptr;
	const TCHAR* Material = nullptr;

	/** Where it stands in the world and which way round. */
	FTransform Stands;

	/** So far over the floor under it, whatever height `Stands` says. Unset, or where there is no floor, it stands as high as `Stands` does. */
	TOptional<float> OverTheFloorCm;

	/** How much later it comes, so that many do not come at once. */
	float LateSeconds = 0.0f;
	/** From its first moment to its last. NOUGHT STAYS UNTIL `Close` or `BreakIntoDots`. */
	float Seconds = 0.0f;
	/** From 0 to 1, by which it differs from the others. Unset it is drawn at random. */
	TOptional<float> Own;
	float LengthCm = 100.0f;
	float SizeCm = 100.0f;
	float Bend = 0.0f;
	/** From 0 to 1: how much of it is dissolved in fine dots, where it stands before a warning or an enemy. */
	float SeeThrough = 0.0f;

	/** FOR WHAT STANDS ON THE FLOOR AND IS HIGHER THAN ABOUT HALF A METRE. Nothing flat, nothing in the air and nothing on an enemy's body casts
	 *  one, as no other small effect body of the game does. */
	bool bCastsShadow = false;
};

/** What a look hangs on: a body's root component, or a bone or socket of one. Nothing when it stands on its own. And how it parts from it. */
struct FCataclysmModelHold
{
	USceneComponent* On = nullptr;
	FName Bone;

	/** How long the last part of every piece takes after `Close`. ITS MATERIALS HOLD THE SAME NUMBER. */
	float ClosingSeconds = 0.45f;
	/** It lets go as it begins to end, for what falls off a body and lies where it fell. By `Close` or `BreakIntoDots`, by the body's death or
	 *  destruction, or `ClosingSeconds` before its own time is over. */
	bool bStaysWhereItEnds = false;

	/** It goes along with the middle of what it hangs on, or with the bone, and DOES NOT TURN WITH IT: a ring round one that turns all the
	 *  time, and what hangs straight down from a hand. */
	bool bKeepsItsDirection = false;
};

/** What one drawn thing of a look is made of. Those with the same are drawn together. */
struct FCataclysmModelKind
{
	TWeakObjectPtr<UStaticMesh> Model;
	TWeakObjectPtr<UMaterialInterface> Material;
	bool bCastsShadow = false;

	bool operator==(const FCataclysmModelKind& Other) const
	{
		return Model == Other.Model && Material == Other.Material && bCastsShadow == Other.bCastsShadow;
	}
};

#if !UE_BUILD_SHIPPING
/** WHERE THE TIME OF `Show` GOES, added up in milliseconds until it is set to nothing. Read by the picture run (`CataclysmModelLookShots.cpp`). */
struct CATACLYSM_API FCataclysmModelLookSpent
{
	double Actor = 0.0;
	double PartsAndPaints = 0.0;
	double IntoTheWorld = 0.0;
	double OntoTheBody = 0.0;

	static FCataclysmModelLookSpent Now;
};
#endif

/**
 * A LOOK MADE OF MODELS, one or many, for what no particle effect can show: a damage type's arms, bones, holes and signs. The Void's forms
 * (`CataclysmVoidForm.h`) are the first. Only the look; what strikes, grips and drags is the skill's own rule. The same model with the same
 * material is one drawn thing, however many of it there are.
 *
 * NOTHING HERE TICKS. A material is told once when it came, how long it lasts and how large it is, and works out the rest from the time.
 * Only while a look grows or breaks into dots are its numbers told anew each frame, and only while it is drawn in is it moved. What the material must read is said at `NumbersEach`,
 * `BornAt` and `ClosesAt`.
 *
 * IT IS SEEN ONLY WHILE WHAT IT HANGS ON IS: a creature hidden from the player hides its signs too.
 *
 * IT ENDS when the last piece's time is over, when it is told to, when what it hangs on dies or is destroyed, and when the floor is left. WHAT IT WAS
 * DRAWN WITH IS KEPT for the next one with the same models (`CataclysmModelLookStore.h`).
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmModelLook : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmModelLook();

	/**
	 * THE ONE FUNCTION THAT SHOWS A LOOK. A piece whose files are not here yet is left out and the others are drawn; null when none is left.
	 *
	 * @param User   whose skill it is, or the trap or gadget that casts it. It may be gone the next moment.
	 * @param Holds  what the look moves with. The pieces are placed in the world either way.
	 */
	static ACataclysmModelLook* Show(const AActor& User, TConstArrayView<FCataclysmModelPiece> Pieces, const FCataclysmModelHold& Holds = {});

	/** One use shows itself on at most so many enemies. */
	static constexpr int32 MostEnemies = 12;
	/** Those of the struck it is shown on: at most `MostEnemies`, the nearest to where the strike happens first. */
	static TArray<AActor*> NearestOf(TConstArrayView<AActor*> Struck, const FVector& StrikesAt);

	/** For a sign that lies flat: over the floor, and under every enemy's warning, which must never be hidden. */
	static constexpr float FlatCm = 1.0f;

	/** The first piece goes here and all others with it, over the floor under the new place if it stands on one. Nothing opens again. */
	void MoveTo(const FVector& At);

	/** THE FIRST PIECE IS DRAWN TO THIS PLACE and all others with it: it waits so long, and is there so long after that, slowly at first and then faster and faster, as the
	 *  square of the time. For what hangs on a thread that is pulled in. It lets go of what it hung on. */
	void DrawInTo(const FVector& There, float AfterSeconds, float WithinSeconds);

	/** Every piece is so long from now on, and as wide as it was: for threads whose two ends come nearer. Nothing opens again. */
	void SetLength(float Cm);

	/** So much of every piece is dissolved in fine dots from now on, from 0 to 1, because something to be seen has come to stand behind it. */
	void SeeThrough(float Share);

	/** Every piece becomes so many times as long and as wide as it was asked for, within so many seconds. Nothing opens again. */
	void GrowTo(float TimesAsLarge, float OverSeconds = 0.25f);

	/** All of them end now, each as its material ends it. */
	void Close();

	/** All of them dissolve in fine dots until nothing is left. */
	void BreakIntoDots(float OverSeconds = 0.4f);

	/** Whether it is on its way out, in either way. A look that is stays so: both may be asked again and do nothing. */
	bool IsEnding() const { return bEnding; }

	/** What else is to end with it, once: as it begins to end, in whichever way. */
	void WhenItEnds(TFunction<void()> Also) { AlsoEnds = MoveTemp(Also); }

	/** A colour of the materials: every one that has a parameter of this name takes it. */
	void Paint(FName Parameter, const FLinearColor& Colour);
	/** And a number of them, for this look alone. */
	void Paint(FName Parameter, float Number);

	/** FOR ONE WITH A SEE-THROUGH MATERIAL: the lower the number, the sooner it is drawn, and all of a higher one lie over it. 0 when nobody says. */
	void SortAt(int32 Priority);

	/**
	 * The floor is left: every look goes at once, because the next one is built at the same place. ONE ON A BODY THAT GOES ALONG STAYS, for
	 * the aura a player wears down the stairs. Called when everything else of the floor is gone, because a look may hang on any of it. Answers
	 * how many went.
	 */
	static int32 EndWithTheFloor(UWorld& World);

	/** The component a model is drawn with, or null. One that still waits for its turn is drawn now. Read by tests. */
	const UInstancedStaticMeshComponent* DrawnWith(const TCHAR* Model) const;
	/** How many of a model are drawn. Read by tests. */
	int32 CountOf(const TCHAR* Model) const;

	/** What a material reads of each piece, in this order: late, seconds, its own number, length, size, bend, see through. */
	static constexpr int32 NumbersEach = 7;
	/** The world's time at which the look was made, and the one at which it began to close: scalar parameters of the materials. */
	static const FName BornAt;
	static const FName ClosesAt;

	/** Whether it has been shown and not been drawn yet. For `UCataclysmModelLookStore`, as the next. */
	bool IsWaiting() const { return !ToDraw.IsEmpty(); }
	void Draw();

	/** WHAT IT IS DRAWN WITH BELONGS TO ANOTHER ACTOR, so it is told as well. */
	virtual void SetActorHiddenInGame(bool bNewHidden) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	bool TakeParts();
	/** To the store, for the next look. */
	void GiveBackParts();
	/** It is on its way out from now on. */
	void BeginToEnd();
	void AskWhatItHangsOn();
	/** From now on it stays where it is, if it was made to. */
	void LetGo();
	/** Tells the pieces how far they have grown and dissolved by now. */
	void Step();
	void BeginToStep();
	/** Puts it where it is on its way by now. */
	void GoOnIn();

	/** One for each model with its material, and with its shadow or without. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Parts;

	/** The material of each of those. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	/** What each of those is made of. */
	TArray<FCataclysmModelKind> Kinds;

	/** The pieces it was shown with, until they are drawn: which kind, where from its first one, and the numbers its material is told. */
	struct FToDraw
	{
		int32 Kind = 0;
		FTransform Stands;
		float Told[NumbersEach] = {};
	};
	TArray<FToDraw> ToDraw;
	float Born = 0.0f;
	TArray<TPair<FName, FLinearColor>> Colours;
	TArray<TPair<FName, float>> Numbers;
	int32 SortsAt = 0;
	TFunction<void()> AlsoEnds;

	/** A number that goes from one value to another. */
	struct FGoes
	{
		float From = 0.0f;
		float To = 0.0f;
		float Now = 0.0f;
		double Since = 0.0;
		float Over = 0.0f;
	};
	FGoes Times{1.0f, 1.0f, 1.0f};
	FGoes Dots;

	/** The way it is drawn in, and from when to when. */
	FVector InFrom = FVector::ZeroVector;
	FVector InTo = FVector::ZeroVector;
	double InSince = 0.0;
	float InWithin = 0.0f;

	/** The first piece's height over the floor, if it stands on one. */
	TOptional<float> OverTheFloorCm;

	TWeakObjectPtr<USceneComponent> HangsOn;
	/** Whether that body was dead when the look was hung on it: such a one ends only when the body goes. */
	bool bHungOnTheDead = false;
	bool bEnding = false;
	float ClosingSeconds = 0.45f;
	bool bStaysWhereItEnds = false;

	FTimerHandle Asking;
	FTimerHandle LettingGo;
	FTimerHandle Stepping;
	FTimerHandle GoingIn;
};
