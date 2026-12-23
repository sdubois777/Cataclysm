// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Components/ActorComponent.h"
#include "Containers/StaticArray.h"
#include "CoreMinimal.h"

#include "CataclysmClingingVoidlings.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;

/**
 * THE VOIDLINGS THE PLAYER CARRIES, DRAWN ON THE PLAYER'S BODY. Drawing only: the dungeon game mode counts them, takes the
 * creature off the floor and slows the player (`ACataclysmDungeonGameMode::StepVoidParasite`), exactly as before; this
 * reads that count each frame and shows as many bodies. The coordinating session, 2026-12-23: "Make it seen, and change no
 * rule: the count goes up at the same moment as today, and from that moment a body that is only drawn springs at the
 * player".
 *
 * WHAT IS SEEN. One that clings springs from where it stood, mouth first, in 0.25 seconds, and holds one of five places on
 * the player's bones. There it is drawn in to 0.4 of its size and gnaws. In a light, and wherever else the game takes them
 * off, all let go at once, curl up, turn grey and fall apart.
 *
 * IT FOLLOWS THE COUNT AND KEEPS NONE OF ITS OWN, so it is right after a loaded save, where nobody sprang (they hold at
 * once), and when a floor ends (they are gone at once, because nobody took them off). A sixth that clings while five hold
 * takes the oldest one's place, since the count stays five.
 *
 * WITHOUT THE BODY'S FILES, and while `Cataclysm.OwnBodies` is 0, nothing is drawn.
 */
UCLASS()
class CATACLYSM_API UCataclysmClingingVoidlings : public UActorComponent
{
	GENERATED_BODY()

public:
	UCataclysmClingingVoidlings();

	/** The most that hold at once: `UCataclysmDungeonModifierEffects::VoidParasiteMostStacks`, which the .cpp compares. */
	static constexpr int32 Places = 5;

	static constexpr float SpringSeconds = 0.25f;
	static constexpr float LetGoSeconds = 0.7f;
	/** How long it lies there grey and falls apart after it has let go. */
	static constexpr float FallsApartSeconds = 1.1f;
	/** Its size while it holds, as a share of the size it runs at. */
	static constexpr float DrawnIn = 0.4f;
	/** How far above the player's own height of flight the spring rises in its middle, in cm. */
	static constexpr float SpringRiseCm = 35.0f;

	/** The skin of one that has let go: it turns grey and falls apart (`tools/models/voidling_import.py`). */
	static const TCHAR* DryingSkinPath;

	/** Every file that is needed from the spring to the falling apart, but the bodies: the one that springs has its own. */
	static TArray<FString> WhatClings();

	/** One of them is off the floor now and clings: where its body stood, and which body it wore. */
	void Springs(const FTransform& From, class USkeletalMesh* Body);

	/** The game took all of them off the player: they let go instead of being gone. */
	void LetGo();

	/** Shows as many as `Count`. Called each frame with the game mode's own count; the tests call it with theirs. */
	void Follow(int32 Count, float DeltaSeconds);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

	/** How many spring or hold now, and how many of the places are taken. For the tests. */
	int32 Holding() const;
	/** How many let go and have not fallen apart yet. */
	int32 Falling() const;

	/** Which bone a place is on, for the tests and the film. */
	static FName BoneOf(int32 Place);

private:
	enum class EDoes : uint8 { Springs, Holds, LetsGo };

	struct FOne
	{
		TWeakObjectPtr<USkeletalMeshComponent> Body;
		EDoes Does = EDoes::Holds;
		int32 Place = 0;
		float Seconds = 0.0f;
		FTransform From = FTransform::Identity;
		/** How it falls once it has let go, in cm a second. */
		FVector Falls = FVector::ZeroVector;
	};

	struct FSpring
	{
		FTransform From;
		TWeakObjectPtr<USkeletalMesh> Body;
	};

	bool LoadClips();
	USkeletalMeshComponent* PlayersBody() const;
	/** Where a body holds a place now, in the world. */
	FTransform HeldAt(int32 Place) const;
	/** The same on its bone in the pose the player's body was made in, worked out once for each body. */
	bool FindThePlaces();
	bool Add(const FSpring* Spring);
	int32 NextPlace();
	void Hold(FOne& One);
	void Remove(int32 Index);

	TArray<FOne> All;
	TArray<FSpring> Waiting;
	bool bToldToLetGo = false;
	int32 Turn = 0;
	int32 BodiesMade = 0;

	TStaticArray<FTransform, Places> OnTheBone{InPlace, FTransform::Identity};
	TWeakObjectPtr<USkeletalMesh> PlacesFoundOn;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> SpringClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HoldClip;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> LetGoClip;
};
