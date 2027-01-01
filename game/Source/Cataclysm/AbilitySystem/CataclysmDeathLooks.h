// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "CataclysmDeathLooks.generated.h"

class ACataclysmMinion;
class ACataclysmProjectile;

/**
 * ONE LOOK OF DEATH'S, MADE OF SEVERAL SIGNS: it holds them, does what has to be done again and again while it lasts, and ends all of them
 * together. It draws nothing itself.
 *
 * IT ENDS when it is told to, when its time is over, and when what it is on is gone. Each sign then goes in its own way.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmDeathShown : public AActor
{
	GENERATED_BODY()

public:
	/** Null without a world. `On` may be null for one that is at a place. */
	static ACataclysmDeathShown* Begin(UWorld& World, USceneComponent* On, const FVector& At);

	void Add(ACataclysmModelLook* Sign);
	void Add(const TArray<ACataclysmModelLook*>& Signs);

	/** Done once as this look ends. */
	void AtTheEnd(TFunction<void()> Do);

	/** Done every so many seconds until it ends, the first time after as many. */
	void Every(float Seconds, TFunction<void(ACataclysmDeathShown&)> Do);

	/** Ends all of it. Asked again it does nothing. */
	void End();
	bool IsEnding() const { return bEnding; }

	/** For one that is shown once: it ends by itself after so many seconds. */
	void EndAfter(float Seconds);

	/** What it is on, or null when that is gone or it is on nothing. */
	USceneComponent* On() const { return HangsOn.Get(); }

	/** How many signs it holds. Read by tests. */
	int32 Signs() const { return Looks.Num(); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void AskWhatItIsOn();

	TArray<TWeakObjectPtr<ACataclysmModelLook>> Looks;
	TArray<TFunction<void()>> Ends;
	TWeakObjectPtr<USceneComponent> HangsOn;
	bool bEnding = false;
	FTimerHandle Asking;
	FTimerHandle EndsByItself;
};

/** What a look of Death's is made from: who, where, and the body it is on. */
struct FCataclysmDeathScene
{
	const AActor& User;
	UWorld& World;
	FName SkillRow;
	const FCataclysmVisualPlace& Place;
	/** Holds what is shown. Never gone while the look is composed. */
	ACataclysmDeathShown& Shown;
};

/** THE SIGNS ONE SKILL SHOWS AT ONE MOMENT, beside its effects. The rows are in `CataclysmSkillVisualsDeath.cpp`. */
struct FCataclysmDeathLook
{
	/** The row of `game/Data/WeaponSkills.csv`, or `Death_Device`. */
	const TCHAR* SkillRow;
	ECataclysmVisualMoment Moment;
	/** Shows them. Never null. IT MAY SHOW NONE. */
	void (*Compose)(const FCataclysmDeathScene& Scene);
	/** What it may show, for the files: signs, and any other two: a material of a body, a body of its own, a clip of that body. */
	ECataclysmDeathSign Sign = ECataclysmDeathSign::Count;
	const TCHAR* Material = nullptr;
	const TCHAR* AndMaterial = nullptr;
	/** For one that is shown once. */
	float Seconds = 2.0f;
	/** A second sign the same function shows. */
	ECataclysmDeathSign AndSign = ECataclysmDeathSign::Count;
	/** On how many enemies at once. Nought is twelve (`ACataclysmModelLook::MostEnemies`). */
	int32 MostAtOnce = 0;
};

/** DEATH'S LOOKS MADE OF MODELS AND OF BODIES, asked for beside the effects of the table at the same moments. */
struct CATACLYSM_API FCataclysmDeathLooks
{
	static TConstArrayView<FCataclysmDeathLook> Rows();
	/**
	 * ONE OF DEATH'S OWN DEAD BURSTS, whatever set it off: drawn together for a blink, then bone splinters as far as it strikes, and one small cold light.
	 * Nothing for a minion of another kind.
	 */
	static void ShowABurst(const AActor& Minion, const FString& Kind, const FVector& At, float RadiusCm);
	/** REMAINS THAT A SKILL DETONATES burst as those do, whatever weapon the skill belongs to: only the Necromancer's tree leaves any. */
	static void ShowRemainsBurst(const AActor& Caster, const FVector& At, float RadiusCm);
	/** A wisp rose where a cursed enemy died, or from the wand that held it: a small cold light in the place of its plain body. Nothing for another kind. */
	static void DressARisen(AActor& Curser, ACataclysmMinion& Risen, const FString& Kind);
	/** So many small cold lights hang still at the wand of whoever holds that many wisps. Nought for none. */
	static void ShowHeldWisps(AActor& Curser, int32 Count);
	/** One of them flies to where it rises. */
	static void ShowAHeldWispFly(AActor& Curser, const FVector& To);
	/** A soul that found no other host comes back: once it is there its face waits behind the shoulder, until it lodges or its wait is over. */
	static void SoulComesBackTo(AActor& Thrower, FName SkillRow);
	/** What a Skeletal Mage throws is a splinter of old bone in a thin breath, WHOEVER RAISED THE MAGE and though the skill is no longer held. Nothing for a
	 *  bolt of another kind of minion. */
	static void DressABolt(ACataclysmMinion& Thrower, ACataclysmProjectile& Bolt);
	/** Whether that minion's bolt shows by itself what it does to whom it strikes, in place of the general burst. */
	static bool BreaksABolt(const ACataclysmMinion& Thrower);
	/** It breaks there, and rime sits on whom it slowed. ASKED FOR AFTER THE BLOW, which lays the slow. `Flew` is the way it came. */
	static void ShowABoltBreak(const ACataclysmMinion& Thrower, const AActor& Struck, const FVector& Flew);
	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;
};
