// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UNiagaraComponent;
class USceneComponent;
enum class ECataclysmSiegeWeapon : uint8;

/** When one of a siege weapon's effects is drawn. */
enum class ECataclysmSiegeMoment : uint8
{
	/** As its shot leaves it. */
	Fires,
	/** On what it fired, for as long as that is in the air. */
	Flight,
	/** Where that comes down. */
	Strikes,
	/** On the ground there, while it burns. */
	Burns,
	/** As the weapon itself is destroyed. */
	Bursts,
};

/**
 * WHAT WAR'S SIEGE WEAPONS SHOW, as `docs/Enemy_Looks.md` (War, "The siege's weapons") says: the files of the effects and of the
 * moving parts, asked for while the floor is built so that no shot waits for its picture. `tools/generate_siege_effects.py` makes the
 * first and `tools/models/war_siege_parts.py` the second.
 */
struct CATACLYSM_API FCataclysmSiegeEffects
{
	/** How large the catapult's three stones are in its bowl, of what they are in the air. */
	static constexpr double StoneInTheBowl = 0.72;

	/** The effect's file, or null where this weapon shows nothing of its own then. */
	static const TCHAR* Of(ECataclysmSiegeWeapon Weapon, ECataclysmSiegeMoment Moment);

	/** The file of a part, by its name in `war_siege_parts.py`. */
	static FString Model(const TCHAR* Part);

	/** Everything one weapon shows, and its parts. */
	static TArray<FString> FilesOf(ECataclysmSiegeWeapon Weapon);
	static void LoadAhead(ECataclysmSiegeWeapon Weapon, bool bWait);

	/** Draws one, looking along `Yaw`, or on `On` and turned with it. `FloorZ` is the ground under it. Null where there is none to draw. */
	static UNiagaraComponent* Play(const UObject& World, ECataclysmSiegeWeapon Weapon, ECataclysmSiegeMoment Moment, const FVector& At, double Yaw, double FloorZ,
								   double Scale = 1.0, USceneComponent* On = nullptr);

	/** Tells one that moves how high it is over the ground: the shadow under it follows from that. */
	static void TellItsHeight(UNiagaraComponent& Effect, double HeightCm);
};
