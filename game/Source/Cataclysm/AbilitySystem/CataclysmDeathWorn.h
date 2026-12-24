// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"

#include "CataclysmDeathWorn.generated.h"

class ACharacter;
class UInstancedStaticMeshComponent;

/**
 * WHAT DEATH HANGS ON ENEMIES: grey linen on both arms, and hoarfrost on the floor under the feet of one that rime slows. ONE OF THESE FOR A
 * WHOLE WORLD, with every strip and every patch of frost in two drawn things, because a look of its own for each arm took 2.3 to 3.2 ms of one
 * frame when one strike weakened twelve enemies (measured 2026-12-23). It is made as the first sign is asked for and stays.
 *
 * IT MOVES THEM ITSELF each frame after the bodies have moved, and does nothing while nobody wears any. A sign ends when it is taken off, when its
 * time is over, when its wearer dies or is destroyed; linen also when its wearer is no longer weakened. It lets go then and falls where it hung. A
 * wearer hidden from the player hides it too.
 */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class CATACLYSM_API ACataclysmDeathWorn : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDeathWorn();

	/** The one of this world, made when there is none. Null in a world that is going away. */
	static ACataclysmDeathWorn* In(UWorld* World);
	/** The same without making one. */
	static ACataclysmDeathWorn* Find(const UWorld* World);

	/** Linen on both arms, or at the sides of a body that has no arms. NOUGHT SECONDS: for as long as it is weakened. Nothing new on one that wears it. */
	void PutLinenOn(const ACharacter& Enemy, float Seconds = 0.0f);
	void TakeLinenOff(const AActor& Enemy);
	bool WearsLinen(const AActor& Enemy) const;

	/** Hoarfrost round its feet, which goes along. NOUGHT SECONDS: until it is taken off. Nothing new for one that has it. */
	void PutFrostUnder(const ACharacter& Enemy, float Seconds = 0.0f);
	void TakeFrostOff(const AActor& Enemy);
	bool HasFrost(const AActor& Enemy) const;

	/**
	 * A sign that lies on the body itself, such as rime or rot: it stays for as long as this enemy carries `Tag`, WHOEVER LAID THAT, and `AtTheEnd` is
	 * done once when it no longer does or has died. Not when the body is gone, which takes everything on it along. Asked for again under the same name
	 * it goes on: the newest `AtTheEnd` counts and the one before is dropped. AT MOST TWELVE ENEMIES show one sign at once, because each is drawn over a
	 * whole body: with one more the oldest ends.
	 */
	void KeepWhile(const AActor& Enemy, FName Sign, const FGameplayTag& Tag, TFunction<void()> AtTheEnd);
	bool IsKept(const AActor& Enemy, FName Sign) const;

	/** How many strips and patches move at this moment, for the tests. */
	int32 Moving() const;
	/** The two drawn things, null before the first sign of their kind. */
	const UInstancedStaticMeshComponent* Linen() const { return Drawn[0]; }
	const UInstancedStaticMeshComponent* Frost() const { return Drawn[1]; }

	virtual void Tick(float DeltaSeconds) override;

	/** As long as the materials' own number of that name. */
	static constexpr float ClosingSeconds = 0.45f;

private:
	enum class EKind : uint8 { Linen, Frost };

	/** One wearer's sign: its two strips, or its one patch of frost. */
	struct FWorn
	{
		TWeakObjectPtr<const ACharacter> Body;
		EKind Kind = EKind::Linen;
		/** Which of the drawn ones are its own; the second only for linen. */
		int32 Slots[2] = {INDEX_NONE, INDEX_NONE};
		double CameAt = 0.0;
		/** When it begins to end. Far away for one that waits for something else. */
		double EndsAt = 0.0;
		bool bWhileWeakened = false;
		bool bWasDead = false;
		bool bEnding = false;
	};

	void Put(const ACharacter& Enemy, EKind Kind, float Seconds);
	void TakeOff(const AActor& Enemy, EKind Kind);
	const FWorn* Its(const AActor& Enemy, EKind Kind) const;
	void Begin(FWorn& One);
	void BeginToEnd(FWorn& One, double Now);
	int32 FreeSlot(EKind Kind);
	/** Where that strip or patch belongs now. */
	static FTransform PlaceOf(const ACharacter& Body, EKind Kind, bool bLeft);
	bool MakeSureItIsThere(EKind Kind);

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Drawn[2];
	TArray<FWorn> Worn;
	/** Where every slot stands, and which are taken. */
	TArray<FTransform> Places[2];
	TArray<bool> Taken[2];
	/** Linen is asked about five times a second whether its wearer is still weakened. */
	float SinceAsked = 0.0f;

	/** One sign on a body, and what keeps it. */
	struct FKept
	{
		TWeakObjectPtr<const AActor> Body;
		FName Sign;
		FGameplayTag Tag;
		TFunction<void()> AtTheEnd;
	};
	void AskWhatIsKept();
	TArray<FKept> Kept;
	FTimerHandle Asking;
};
