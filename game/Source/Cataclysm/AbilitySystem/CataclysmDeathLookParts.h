// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

class ACataclysmMinion;

/**
 * WHAT THE LOOKS OF SEVERAL OF DEATH'S WEAPONS SHARE. For `CataclysmSkillVisualsDeath.cpp` and the files of single weapons beside it, and for nobody else.
 */
namespace CataclysmDeathLookParts
{
using FScene = FCataclysmDeathScene;

/** The rows of the weapons that have a file of their own. `CataclysmSkillVisualRows::Death` and `DeathSigns` join them to the others. */
TConstArrayView<FCataclysmSkillVisual> GreatswordEffects();
TConstArrayView<FCataclysmDeathLook> GreatswordSigns();
TConstArrayView<FCataclysmSkillVisual> WandEffects();
TConstArrayView<FCataclysmDeathLook> WandSigns();
TConstArrayView<FCataclysmSkillVisual> StaffEffects();
TConstArrayView<FCataclysmDeathLook> StaffSigns();
TConstArrayView<FCataclysmSkillVisual> SwordEffects();
TConstArrayView<FCataclysmDeathLook> SwordSigns();
TConstArrayView<FCataclysmSkillVisual> FistEffects();
TConstArrayView<FCataclysmDeathLook> FistSigns();
TConstArrayView<FCataclysmSkillVisual> WhipEffects();
TConstArrayView<FCataclysmDeathLook> WhipSigns();
TConstArrayView<FCataclysmSkillVisual> SpearEffects();
TConstArrayView<FCataclysmDeathLook> SpearSigns();
TConstArrayView<FCataclysmSkillVisual> CrossbowEffects();
TConstArrayView<FCataclysmDeathLook> CrossbowSigns();

constexpr const TCHAR* DeathNick = TEXT("/Game/Effects/Systems/Skills/NS_Death_Nick.NS_Death_Nick");
constexpr const TCHAR* DeathFlies = TEXT("/Game/Effects/Systems/Skills/NS_Death_Flies.NS_Death_Flies");
constexpr const TCHAR* DeathReaped = TEXT("/Game/Effects/Systems/Skills/NS_Death_Reaped.NS_Death_Reaped");
constexpr const TCHAR* DeathWake = TEXT("/Game/Effects/Systems/Skills/NS_Death_Wake.NS_Death_Wake");
constexpr const TCHAR* DeathLoose = TEXT("/Game/Effects/Systems/Skills/NS_Death_Loose.NS_Death_Loose");
constexpr const TCHAR* DeathCrumbs = TEXT("/Game/Effects/Systems/Skills/NS_Death_Crumbs.NS_Death_Crumbs");
constexpr const TCHAR* DeathEarth = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");
constexpr const TCHAR* DeathBreath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Breath.NS_Death_Breath");
constexpr const TCHAR* DeathRimeOff = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rime_Off.NS_Death_Rime_Off");

// HOW LARGE EACH IS AT SCALE ONE, as `tools/generate_death_effects.py` builds it.
constexpr float BodyCm = 180.0f;
/** THE CAPSULE OF EVERY SERVANT IS THIS HIGH, whatever its body is: an effect with this number is as large at each as it was made. */
constexpr float ServantCapsuleCm = 90.0f;
constexpr float FliesCm = 400.0f;
constexpr float WakeCm = 100.0f;
constexpr float BreathCm = 400.0f;

/** The game asks for neither of these names itself: they are where Death's files keep effects that they play when a look calls for them. ONE SKILL HAS ONE. */
constexpr ECataclysmVisualMoment RimeCracksOff = ECataclysmVisualMoment::Rupture;
constexpr ECataclysmVisualMoment BreathToTheUser = ECataclysmVisualMoment::Rupture;

inline const FName Death(TEXT("Death"));

/** Of a body as it is SEEN, and at least 80 cm; of nothing, a man's. */
double HeightOf(const AActor* Body);
ACharacter* EnemyOf(const FScene& Scene);

/** One sign by itself, held by this look. */
void ShowSign(const FScene& Scene, const FCataclysmDeathSignAsk& Ask, const FCataclysmModelHold& Holds = {});

/** Grey rot round the wound for as long as this enemy carries Necrosis. */
void RotTheWound(const FScene& Scene, float Share = 0.24f);
/** Dry ash over the whole body for as long as this enemy is weakened. Nothing on a thing, and nothing on what has no skeleton. */
void AshWhileWeakened(const FScene& Scene);
/** Its soul hangs half out for as long as it resists less. */
void SoulOut(const FScene& Scene);
/** Rime at its feet for as long as it is slowed; it cracks off as `RimeCracksOff` of the skill's own row. */
void RimeWhileSlowed(const FScene& Scene, ACharacter& Enemy, float SlowedByPercent);
/** Whoever dies of it gives its breath to the user, as `BreathToTheUser` of the skill's own row. */
void BreathOfTheKilled(const FScene& Scene);
/**
 * Takes the plain cone off one of the user's dead that is seen as an effect alone, for good. HIDING IT IS NOT ENOUGH: a frame after the minion is made
 * `UCataclysmMinionBodyComponent` finds no body for it and shows the cone again.
 */
void NoPlainBody(ACataclysmMinion& Minion);
/** A flat grave under one of the user's own dead that climbs out. */
void GraveUnder(const FScene& Scene);
/** The same with a crumbled edge. */
void BrokenGraveUnder(const FScene& Scene);

/** What stands beside each user from the beginning of a swing until its blow takes it. */
using FStandsForEachUser = TMap<TWeakObjectPtr<const AActor>, TWeakObjectPtr<ACataclysmModelLook>>;
/** WHOEVER CASTS AS A TRAP, A GADGET OR A COPY has nothing standing beside the player: the blow brings its own. */
bool IsTheUsersOwnSwing(const FScene& Scene);
/**
 * It stands until `TakenByTheBlow`. THE LOOK OF A SWING IS ENDED A MOMENT BEFORE THE BLOW IS DRAWN, so that does not hold it: what no blow has taken shortly
 * after goes, because the swing was given up. One that still stood there goes at once. `Standing` LIVES AS LONG AS THE GAME.
 */
void StandsUntilTheBlow(FStandsForEachUser& Standing, const FScene& Scene, ACataclysmModelLook& Look);
/** What stood there for this blow, or null. */
ACataclysmModelLook* TakenByTheBlow(FStandsForEachUser& Standing, const FScene& Scene);
}
