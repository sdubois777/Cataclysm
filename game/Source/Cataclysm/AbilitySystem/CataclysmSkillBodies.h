// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACharacter;
class UPoseableMeshComponent;

/**
 * WHAT A SKILL DOES TO THE LOOK OF A BODY ITSELF, which no particle can: a copy of it made of embers, a copy that falls to ash,
 * and a thin glow on its outline. Begun 2026-12-22 with the Demonic Dagger. The materials are our own
 * (`tools/generate_body_materials.py`), and take their time from the world's clock, so nothing here ticks.
 *
 * Asked only for a skill that draws effects of its own (`FCataclysmSkillVisuals::HasOwn`).
 */
struct CATACLYSM_API FCataclysmSkillBodies
{
	/** Echo: `On` shows a copy of `Of` made of embers, in the pose it has now. Null when the body has no mesh. */
	static UPoseableMeshComponent* StandIn(AActor& On, const ACharacter& Of, FName DamageType);

	/** Whether the user of this skill falls to ash where it leaves. */
	static bool FallsToAsh(FName SkillRow);

	/** A copy of `Of` that stands with its middle at `At` and falls to ash within `AshSeconds`. Null as `StandIn`. */
	static AActor* FallToAsh(const ACharacter& Of, const FVector& At, FName DamageType);

	/** Whether this skill lays a glow on its user for as long as it lasts. */
	static bool Heats(FName SkillRow);

	/** The glow begins, or flares when it is there: strong for half a second and thin afterwards. */
	static void Heat(const ACharacter& Body, FName DamageType);

	/** The glow is taken off. */
	static void EndHeat(const ACharacter& Body);

	static constexpr float AshSeconds = 0.8f;

	/** The two materials. */
	static constexpr const TCHAR* EmbersPath = TEXT("/Game/Effects/Materials/M_FX_BodyEmbers.M_FX_BodyEmbers");
	static constexpr const TCHAR* HeatPath = TEXT("/Game/Effects/Materials/M_FX_BodyHeat.M_FX_BodyHeat");
};
