// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UFXSystemAsset;
class UFXSystemComponent;
class USceneComponent;

/**
 * ONE WAY TO ATTACH A PACK'S EFFECT, CASCADE OR NIAGARA, by its asset path. The Death boss's visuals pass (the owner's
 * picks of 2026-12-11) uses Sevarog's Cascade effects (`P_Ult_GreenFlames`, `P_SoulStageEmbers`) and a Niagara one
 * (`NS_MagicalGlowRays`); until then the game played no Cascade effect at all.
 *
 * IT RETURNS NULL WHEN THE ASSET DOES NOT LOAD, and logs that once per path, so the caller keeps its plain shape: a
 * worktree without the art packs, and a package that did not cook the folder, still draw the fight.
 *
 * NO NIAGARA TYPE IN THIS HEADER, so the module's private dependency on Niagara stays private (`Cataclysm.Build.cs`):
 * both kinds are handed back as `UFXSystemComponent`, the engine's common base.
 */
struct CATACLYSM_API FCataclysmParticleEffect
{
	/**
	 * Attaches the effect at `Path` to `To`, `Offset` from it and `Scale` times its made size, and starts it when
	 * `bActivate`. The component stays until its owner goes, so it can be stopped and started again. Null when the asset
	 * does not load, or `To` has no world.
	 */
	static UFXSystemComponent* Attach(USceneComponent* To, const TCHAR* Path, const FVector& Offset,
									  float Scale = 1.0f, bool bActivate = true);

	/** The asset at `Path`, Cascade or Niagara, or null. */
	static UFXSystemAsset* Load(const TCHAR* Path);

	/** The asset a component plays, by its path name, or empty. Read by tests. */
	static FString AssetOf(const UFXSystemComponent* Component);
};
