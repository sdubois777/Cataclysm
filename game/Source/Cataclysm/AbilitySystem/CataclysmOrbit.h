// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmOrbit.generated.h"

class ACataclysmCharacterBase;
class ACataclysmProjectile;
class UCataclysmAbilitySystemComponent;

/** The shots that circle a holder of Orbit, and when the next may be caught. Kept on its ability system. */
struct FCataclysmOrbitState
{
	/** One entry for each, seen or not: what is drawn may be missing, and the shot still counts. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> Circling;

	float NextCatchAtSeconds = 0.0f;
};

/**
 * Orbit, a keystone of the Singularity's tree (`Singularity_keystone_d_kB`, 2026-12-22): "An enemy projectile that comes within
 * 2 metres of you is caught and circles you, at most one every 2 seconds and 3 at once. Each deals 100% of your weapon damage
 * to the first enemy within 3 metres of you. This is not a hit."
 *
 * CAUGHT IN ITS OWN STEP AND BEFORE IT CAN STRIKE (`ACataclysmProjectile::Step`), over the whole path of that step, so no
 * speed carries a shot past. It ends as a shot a coil catches does, harming nobody (`EndCaughtByCoils`); what circles is a
 * shot that is only seen. IT CIRCLES UNTIL IT IS SPENT: on the first enemy that is within 3 metres, or with its holder's
 * death, or when the keystone is taken off.
 */
UCLASS()
class CATACLYSM_API UCataclysmOrbit : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** What each caught shot deals, in percent of the holder's weapon damage. Nought for a character without the keystone. */
	static const TCHAR* CaughtShotsWeaponPercentStat;

	static constexpr float CatchMetres = 2.0f;
	static constexpr float CatchEverySeconds = 2.0f;
	static constexpr int32 MostCircling = 3;
	static constexpr float SpentWithinMetres = 3.0f;

	/** How the caught shots are drawn: how far out, and how long one turn takes. Drawing only. */
	static constexpr float DrawnAtCm = 130.0f;
	static constexpr float DrawnTurnSeconds = 2.0f;

	/** Whether a holder of the keystone catches this shot on its way from one point to the other. It is then ended. */
	static bool Catches(ACataclysmProjectile& Shot, const FVector& From, const FVector& To);

	/** One step of a character's: noted as one that may catch, and what circles it is spent on the enemies near. */
	static void Step(ACataclysmCharacterBase* Holder);
};
