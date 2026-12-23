// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmVoidForm.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/** THE SEVEN FORMS OF THE VOID, each with one meaning (`docs/Skill_Looks.md`, "Void"; approved by the owner on 2026-12-23). */
enum class ECataclysmVoidForm : uint8
{
	/** Thin, wet black strings from an enemy to a place: this enemy is dragged there. */
	Threads,
	/** A slit in the air: something was cut, or someone went through. */
	Tear,
	/** A round black throat in the floor: this ground stays for a while. */
	Hole,
	/** Thick and with suckers: it grips or holds. */
	Arm,
	/** It looks at the enemy it means. */
	Eye,
	/** Rings of teeth without a face: it eats. */
	Mouth,
	/** Black splinters in the body: this enemy has the Void Splinter. */
	Shards,
	Count
};

/** One form at one place. Everything it can be told, so that a skill, an enchantment, a trap and a gadget all ask in the same way. */
struct FCataclysmVoidFormAsk
{
	ECataclysmVoidForm Form = ECataclysmVoidForm::Arm;

	/** An arm's or a hole's place on the floor; the middle of a tear, an eye or of the body shards stick in; the end of a
	 *  mouth's throat, where it leaves the hand; the dragged enemy's middle. */
	FVector At = FVector::ZeroVector;

	/** A PLACE and not a direction: what an arm bends to, where a tear runs to, what an eye or a mouth looks at, where the enemy on threads
	 *  is dragged to. Threads slide along their way by themselves in the time they last, so they need not follow the enemy. */
	FVector Toward = FVector::ZeroVector;

	/** How thick an arm is at its foot or one thread is, how wide a tear opens, how wide a hole, an eye, a mouth or the body with shards is. */
	float SizeCm = 30.0f;

	/** How long an arm or a tear is, how high the body with shards is, how deep a hole is (0 is flat and
	 *  dark), how deep a mouth is. Threads take the way between their two places. */
	float LengthCm = 200.0f;

	/** From its first moment to its last. A mouth snaps shut 0.4 to 0.26 seconds before its end. NOUGHT STAYS UNTIL `Close`. */
	float Seconds = 0.0f;

	/** How much later it comes, so that many do not come at once. */
	float LateSeconds = 0.0f;

	/** How far an arm bends from its foot to its tip, in radians: at 0 it stands nearly upright, at 3 its tip points down. */
	float Bend = 1.8f;

	/** From 0 to 1: how much of it is dissolved in fine dots, where it stands before a warning or an enemy. */
	float SeeThrough = 0.0f;
};

/**
 * ONE OR MANY OF THE VOID'S FORMS, drawn together: twelve arms cost one drawn thing for each form and not twelve. Only the look; what grips,
 * drags and cuts is the skill's own rule, as before.
 *
 * NOTHING HERE TICKS. Each form is told once when it comes, how long it lasts and how large it is, and its material works out the rest
 * from the time (`tools/generate_void_forms.py`). It goes by itself when the last of them has ended.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmVoidForm : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmVoidForm();

	/**
	 * THE ONE FUNCTION THAT SHOWS THEM. Null, and nothing drawn, when none of the forms asked for is built or their files are not here yet;
	 * a form that is not there is left out and the others are drawn.
	 *
	 * @param User     whose skill it is, or the trap or gadget that casts it
	 * @param Follows  what they move with, a struck enemy for example; without it they stay where they are
	 */
	static ACataclysmVoidForm* Show(AActor& User, TConstArrayView<FCataclysmVoidFormAsk> Asks, AActor* Follows = nullptr);

	/** The files these forms are drawn with, for `FCataclysmReadyAssets`; none for a form that is not built. */
	static TArray<FString> FilesOf(TConstArrayView<ECataclysmVoidForm> Forms);

	/** Whether this form has a model and a material yet. */
	static bool IsBuilt(ECataclysmVoidForm Form);

	/** All of them end now, as each would by itself: an arm goes back into the floor, a tear closes from both ends. */
	void Close();

	bool IsClosing() const { return bClosing; }
	/** How many of this form are drawn here. Read by tests. */
	int32 CountOf(ECataclysmVoidForm Form) const;
	/** The component this form is drawn with, or null. Read by tests. */
	const UInstancedStaticMeshComponent* DrawnWith(ECataclysmVoidForm Form) const;

	/** How long the last part of every form takes. `ClosingSeconds` in `tools/generate_void_forms.py` is the same. */
	static constexpr float ClosingSeconds = 0.45f;
	/** What each one is told: late, seconds, its own number, length, size, bend, see through. */
	static constexpr int32 NumbersEach = 7;

private:
	UInstancedStaticMeshComponent* PartFor(ECataclysmVoidForm Form);

	/** One for each form, made when the first of that form is asked for. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Parts;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	bool bClosing = false;
};
