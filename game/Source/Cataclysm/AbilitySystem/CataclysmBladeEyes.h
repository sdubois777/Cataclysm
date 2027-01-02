// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmBladeEyes.generated.h"

class ACataclysmModelLook;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * THE EYES ON THE VOID'S GREATSWORD (`docs/Skill_Looks.md`, "Void"). Swallowed Light: "Eyes open along the blade, one after another, the more damage it stores. Each hit you land
 * closes one." And one large eye above the guard while Fall Inward is ready again. Only what is seen; what is stored and spent is the skill's own rule.
 *
 * An eye lies IN the steel (`ECataclysmVoidForm::BladeEye`), two at one place, one in each flat, so that there is no side from which none is seen. WHERE THEY SIT COMES FROM THE
 * MODEL THAT IS IN THE HAND, because no two greatswords are alike. NOTHING HANGS FROM THE BLADE and nothing stands out of it (the owner, 2027-01-01: nothing that stands for a state sticks
 * out of a body): balls with feelers and strands of slime looked like sea urchins as it swung.
 */
struct CATACLYSM_API FCataclysmBladeEyes
{
	static const TCHAR* const StoresRow;
	static const TCHAR* const ReadyRow;

	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;

	/** AS MANY AS THE STORE HAS HITS IN IT when it is full: `StoreCapPercent` by `StoreSpentPerHit` of the skill's row, so that each hit closes one.
	 *  `tools/tests/test_void_greatsword_look.py` holds the three together. */
	static constexpr int32 Most = 4;
	/** How many are open for a store this full, from 0 to 1. What is left for less than a whole hit has an eye too. */
	static int32 OpenFor(float Full);

	/** How far along the blade, as shares of the way from the hand to its point: over the guard of each of the five, and short of the point. */
	static constexpr double Along[Most] = {0.35, 0.52, 0.69, 0.86};
	static constexpr double LargeAlong = 0.34;
	/** HOW WIDE IT IS ACROSS THE BLADE, as shares of the blade's length: at the first place, and how much less for each share further out, as the blade narrows. Never more than one and a half
	 *  times as wide as the steel is there, on any of the five (`tools/tests/test_void_greatsword_look.py` asks the models' own recipes). */
	static constexpr double WideShare = 0.078;
	static constexpr double NarrowsBy = 0.0408;
	/** It is so many times as long, along the blade. */
	static constexpr double LongTimes = 1.75;
	/** The one that says a skill is ready again is so many times as long as another, and no wider. */
	static constexpr double LargeTimes = 1.35;
	/** HOW MUCH FURTHER OUT OF THE STEEL it lies for each time it is longer than another, so that it is in front of one that is open at its place. */
	static constexpr double FurtherOutCm = 1.5;

	/** One flat of a blade at one place along it. */
	struct FPlace
	{
		/** The middle of the steel. */
		FVector At = FVector::ZeroVector;
		/** Out of the flat. */
		FVector Out = FVector::ForwardVector;
		/** Toward the point. */
		FVector Along = FVector::UpVector;
		float WideCm = 0.0f;
		float LongCm = 0.0f;
	};
	/** Where an eye sits on this weapon as it is held now: at `Share` of its length, on one flat or the other. */
	static FPlace PlaceOn(const UStaticMeshComponent& Weapon, double Share, bool bOtherFlat, double TimesAsLong = 1.0);
};

/** The eyes of one user for one reason. It is gone at once when the weapon is taken out of the hand, when its user dies, and when the floor is left. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmBladeEyes : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmBladeEyes();

	/** Null when nothing is in the hand of whoever uses it. `Seconds` ends it by itself; nought is until `EndsSoon`. */
	static ACataclysmBladeEyes* Begin(const AActor& User, FName SkillRow, float Seconds);
	/** The one this user has for this skill, the newest, also while its eyes close. */
	static ACataclysmBladeEyes* Of(const AActor& User, FName SkillRow);

	/** So many are open from now on. They open from the hand to the point and close the other way. */
	void Opens(int32 HowMany);
	/** All of them at once, wide, and for the last time. */
	void Bursts();
	/** One turns to a shot that is here now, which becomes a thread and is drawn into it. */
	void Swallows(const FVector& Shot);
	/** They close, and it is gone. May be asked twice. */
	void EndsSoon();

	/** The floor is left. Answers how many there were. */
	static int32 EndWithTheFloor(UWorld& World);

	/** Read by tests. */
	int32 OpenNow() const;
	const TArray<TWeakObjectPtr<ACataclysmModelLook>>& Shown() const { return Everything; }
	FName IsFor() const { return Skill; }
	bool IsEndingSoon() const { return bEnding; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** A pair at one place. */
	ACataclysmModelLook* Pair(double Share, double TimesAsLong, float Seconds, float LateSeconds);
	void Ask();
	bool IsStillHeld() const;

	FName Skill;
	TWeakObjectPtr<const AActor> Whose;
	TWeakObjectPtr<UStaticMeshComponent> On;
	TWeakObjectPtr<UStaticMesh> Model;
	/** The pairs that are open, from the hand outward. */
	TArray<TWeakObjectPtr<ACataclysmModelLook>> Open;
	/** All that it ever showed, so that all of it goes with it. */
	TArray<TWeakObjectPtr<ACataclysmModelLook>> Everything;
	bool bEnding = false;
	FTimerHandle Asking;
};
