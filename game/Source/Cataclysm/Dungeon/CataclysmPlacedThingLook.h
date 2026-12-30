// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "CataclysmPlacedThingLook.generated.h"

class UStaticMeshComponent;

/** What a thing a rule placed on a floor shows of itself. A break or a use changes it, never the clock alone. */
enum class ECataclysmPlacedState : uint8
{
	/** From the first moment. */
	Unused,
	/** Its rule has begun something at it. */
	Awake,
	/** Below half its health. */
	Damaged,
	/** Broken, or used up. It stays so until the floor is left. */
	Gone,
	/** The second way to be used up, for a thing that has two: a Grim Totem cleansed, a War Banner held long enough. */
	Other,
	Count,
};

/** The states a part is seen in, one bit for each state. */
constexpr uint8 CataclysmSeenIn(ECataclysmPlacedState State)
{
	return static_cast<uint8>(1u << static_cast<uint8>(State));
}

/** One movement of one part. A part's movements add up. */
struct FCataclysmPlacedMove
{
	enum class EBy : uint8
	{
		/** From the moment it is placed. */
		Arriving,
		/** While the thing is awake; back again afterwards. */
		Awake,
		/** With what its rule counts, between `Starts` and `Ends` of 0 to 1. */
		Progress,
		/** Once its part's `Sign` is there: a seal's quarter falls into its place. */
		Sign,
		/** From the moment it is damaged, and in both ways of being used up too: what fell off stays where it fell. */
		Broken,
		Gone,
		Other,
	};

	EBy By = EBy::Gone;
	/** How long the whole movement takes at least. */
	float Seconds = 0.5f;
	float Starts = 0.0f;
	float Ends = 1.0f;
	/** Only while this one of the thing's signs is there (`SetSigns`): a wing falls open to the floor where there is ground for it. */
	int32 OnSign = INDEX_NONE;
	/** The place, the turn and the size it has at the movement's end, seen from where it began. */
	FVector Moved = FVector::ZeroVector;
	FQuat Turned = FQuat::Identity;
	FVector Scaled = FVector::OneVector;
};

/** One file of a thing. */
struct FCataclysmPlacedPart
{
	/** The whole path of the static mesh. */
	FString Path;
	uint8 SeenIn = 0;
	/** Where its zero point stands, from the thing's: on the floor under its middle, its front along +X. In cm. */
	FVector Place = FVector::ZeroVector;
	/** How it is turned there before it moves, and how large: its file holds it upright and at its own size. */
	FQuat Turned = FQuat::Identity;
	FVector Scaled = FVector::OneVector;
	TArray<FCataclysmPlacedMove> Moves;

	/** Seen only while the rule's count, 0 to 1, is at least `SeenFrom` and below `SeenTo`: what runs over a full basin. */
	float SeenFrom = 0.0f;
	float SeenTo = 2.0f;
	/** Seen only while this one of the thing's signs is there (`SetSigns`), for what comes back one by one in any order. */
	int32 Sign = INDEX_NONE;
};

/**
 * ONE THING RULES PLACE ON A FLOOR, AND ONE ROW IS ALL A NEW ONE NEEDS: what places it, its files, what of them is seen in
 * which state, and its size. The rows stand in `CataclysmPlacedThingRows.cpp`.
 */
struct FCataclysmPlacedThing
{
	/** Its name, as in its files' names. */
	FName Name;

	/** The rule that places it as an `ACataclysmFloorObject`, and which of that rule's kinds it is, if it has kinds. */
	FName Rule;
	FName Kind;
	/** Or the class of creature it is, without the A in front. */
	FName Creature;
	/** The choice that leaves it in `ECataclysmPlacedState::Other` instead of `Gone`. */
	FName OtherChoice;

	float HeightCm = 100.0f;
	float WidthCm = 100.0f;

	/** The sign of life in its material in each state, 0 to 1: embers, a small flame, an eye. */
	float Life[static_cast<int32>(ECataclysmPlacedState::Count)] = {};

	/** What `Progress` counts as once it is `Gone`: a coffin whose lord came has lost all its bands. */
	float ProgressWhenGone = 0.0f;

	/** How long it lies there broken; 0 is until the floor is left. */
	float WreckSeconds = 0.0f;

	TArray<FCataclysmPlacedPart> Parts;

	/** Whether every one of its files is in this checkout. One missing, and it looks as it did before it had a row. */
	bool HasItsModels() const;
};

using FCataclysmPlacedRow = TSharedPtr<const FCataclysmPlacedThing>;

struct CATACLYSM_API FCataclysmPlacedThings
{
	static const TArray<FCataclysmPlacedRow>& All();

	/** The row of a floor object's rule and kind, or null. */
	static FCataclysmPlacedRow OfRule(FName Rule, FName Kind = NAME_None);

	/** The widest of a rule's kinds that has its models, or null: what is asked for before the kind is drawn. */
	static FCataclysmPlacedRow WidestOfRule(FName Rule);

	/** The row of a creature's class, or null. */
	static FCataclysmPlacedRow OfCreature(const UClass* Creature);

	/** For a test: these rows and no others, while it lives. */
	struct CATACLYSM_API FScopedRows
	{
		explicit FScopedRows(TArray<FCataclysmPlacedThing> Rows);
		~FScopedRows();
	};
};

/** What is kept of a thing's look when the thing itself goes, so that its wreck begins as it stood. */
struct FCataclysmPlacedMemory
{
	FCataclysmPlacedRow Row;
	TWeakObjectPtr<UWorld> World;
	FVector Floor = FVector::ZeroVector;
	float YawDegrees = 0.0f;
	float Progress = 0.0f;
	float Life = 0.0f;
	TArray<float> Amounts;
	FName Rule;
	int32 PlacementIndex = 0;

	bool IsSet() const { return Row.IsValid(); }
};

/**
 * WHAT IS SEEN OF ONE THING A RULE PLACED, on the thing itself or on its wreck. The owner, 2026-12-23: "All dungeon
 * modifiers and enemy modifiers that rely on putting in an asset need to actually have an asset made for them."
 *
 * ONLY A LOOK: it collides with nothing itself and knows no rule. What makes the thing under it as wide as it looks is
 * `FCataclysmPlacedThingRoom`. It keeps the size its files have, whatever the size of the creature under it. It ticks only while a part of it moves or its files are loading.
 */
UCLASS()
class CATACLYSM_API UCataclysmPlacedThingLook : public USceneComponent
{
	GENERATED_BODY()

public:
	UCataclysmPlacedThingLook();

	/** The scalar parameter of a thing's material, and where in the custom primitive data it stands. */
	static constexpr const TCHAR* LifeParameter = TEXT("Life");
	static constexpr int32 LifeDataIndex = 0;
	static constexpr float LifeChangesInSeconds = 0.6f;
	/** How far a thing's front may be turned from the camera, to either side: by where it stands, so a load turns it the same. */
	static constexpr float TurnedAtMostDegrees = 25.0f;
	/** A wreck of the same row this near is in the way of a new thing and goes. */
	static constexpr float ClearsWrecksWithinCm = 100.0f;
	/** How long its files may take before it stays as it was. */
	static constexpr float WaitsForItsFilesSeconds = 30.0f;

	/**
	 * Gives `Thing` the look of `Row`, `FloorBelowCm` under the middle of its root, and hides `StandIn` once all of it is
	 * loaded. Null, and nothing changed, without a row or without its files.
	 */
	static UCataclysmPlacedThingLook* PutOn(AActor& Thing, const FCataclysmPlacedRow& Row, float FloorBelowCm,
											USceneComponent* StandIn = nullptr);

	static UCataclysmPlacedThingLook* Of(const AActor* Thing);

	/** The yaw of a thing that stands here. */
	static float YawAt(const FVector& Where);

	void SetState(ECataclysmPlacedState Now, bool bAtOnce = false);
	void SetProgress(float Now, bool bAtOnce = false);
	/** Which of its signs are there, one bit for each. */
	void SetSigns(uint32 Now, bool bAtOnce = false);

	ECataclysmPlacedState State() const { return Shows; }
	float Progress() const { return RuleProgress; }
	uint32 Signs() const { return SignsThere; }
	float Life() const { return LifeNow; }
	const FCataclysmPlacedRow& Row() const { return Its; }

	/** Whether the thing is as wide as it looks: `FCataclysmPlacedThingRoom::TakeRoom` says so. */
	bool bTakesRoom = false;

	/** Whether its files are here and it is drawn. */
	bool IsShown() const { return bShown; }

	/** Whether nothing of it is on its way to where its state wants it. */
	bool HasSettled() const { return bShown && !IsComponentTickEnabled(); }

	/** The mesh of its part number `Index`, or null while it has none. */
	UStaticMeshComponent* PartMesh(int32 Index) const;

	/** One step of its movements; the tick's. */
	void Advance(float Seconds);

	/** What its wreck begins with. */
	FCataclysmPlacedMemory Remember() const;
	void BeginAs(const FCataclysmPlacedMemory& Was, ECataclysmPlacedState As, bool bAtOnce);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
							   FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Wear(const FCataclysmPlacedRow& Row);
	bool TryToShow();
	void ShowTheParts();
	void Place();
	bool Settle(float Seconds);
	float Target(const FCataclysmPlacedPart& Part, const FCataclysmPlacedMove& Move) const;
	bool IsSeen(const FCataclysmPlacedPart& Part) const;

	FCataclysmPlacedRow Its;
	ECataclysmPlacedState Shows = ECataclysmPlacedState::Unused;
	float RuleProgress = 0.0f;
	uint32 SignsThere = 0;
	float LifeNow = 0.0f;
	float Waited = 0.0f;
	bool bShown = false;

	/** How much of each movement is done, 0 to 1: every part's, one after the other. */
	TArray<float> Amounts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Meshes;

	UPROPERTY(Transient)
	TWeakObjectPtr<USceneComponent> StandsIn;
};

/**
 * WHAT STAYS OF A THING THAT WAS BROKEN OR USED UP, until the floor is left (`UCataclysmFloorContents`). It blocks nobody,
 * is no target and has no name, because it is only a look.
 *
 * NOT SAVED ITSELF: a load leaves it again where the save says a thing was used or broken, so an older save has its wrecks
 * too.
 */
UCLASS(NotPlaceable)
class CATACLYSM_API ACataclysmPlacedWreck : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmPlacedWreck();

	/** Leaves one where `Was` stood. Null when it had no look. `bAtOnce` is a load's: nothing falls or fades. */
	static ACataclysmPlacedWreck* Leave(const FCataclysmPlacedMemory& Was, ECataclysmPlacedState As, bool bAtOnce);

	/** What `Leave` needs to know of a thing that still stands. */
	static FCataclysmPlacedMemory Remember(const AActor* Thing);

	/** The wreck of the thing `Rule` placed as its number `Index`, or null. */
	static ACataclysmPlacedWreck* Of(const UWorld* World, FName Rule, int32 Index);

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UCataclysmPlacedThingLook> Look;

	FName RuleKey;
	int32 PlacementIndex = 0;
};
