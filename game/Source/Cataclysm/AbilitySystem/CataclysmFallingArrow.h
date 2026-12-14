// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UStaticMesh;

/**
 * The arrow a falling bolt or arrow is drawn as: the Medieval Weapons pack's projectile arrow, ruled by the coordinating
 * session on 2026-12-14 because its folder is already packaged (`DirectoriesToAlwaysCook`).
 *
 * NOT IN `ACataclysmProjectile`, which every projectile skill fires through and so may name no art-pack content
 * (tools/tests/test_projectile_art.py, `test_no_mesh_is_baked_into_the_generic_projectile`). A caller that wants the
 * arrow asks for it here and passes it to `ACataclysmProjectile::FallOnto`.
 */
struct CATACLYSM_API FCataclysmFallingArrow
{
	static const TCHAR* MeshPath;

	/** `MeshPath` loaded, or null where the pack is absent (every worktree): the shot's glow is then drawn alone. */
	static UStaticMesh* Mesh();
};
