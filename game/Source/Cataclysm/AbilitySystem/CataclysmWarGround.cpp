// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLookRows.h"

/**
 * THE GROUND WAR'S WARHAMMER AND GREATSWORD BREAK. Built by `tools/generate_war_heavy.py`; the stones are those of `tools/generate_ground_looks.py` in a material of
 * War's own, which does not glow (`tools/war_heavy_moves.py`). `CataclysmWarHeavyLooks.cpp` and `CataclysmWarGreatswordLooks.cpp` say when. The Greataxe breaks no ground.
 */
namespace CataclysmWarGroundFile
{
	constexpr const TCHAR* Plates = TEXT("/Game/Effects/Materials/MI_War_Ground_Plates.MI_War_Ground_Plates");
	constexpr const TCHAR* Trench = TEXT("/Game/Effects/Materials/MI_War_Ground_Trench.MI_War_Ground_Trench");
	constexpr const TCHAR* Ruts = TEXT("/Game/Effects/Materials/MI_War_Ground_Ruts.MI_War_Ground_Ruts");
	constexpr const TCHAR* Grinds = TEXT("/Game/Effects/Systems/Skills/NS_War_Grinds.NS_War_Grinds");
	/** Earth that boots have stamped flat. */
	constexpr const TCHAR* Trodden = TEXT("/Game/Effects/Materials/MI_War_Ground_Trodden.MI_War_Ground_Trodden");
	/** Low dust without a colour of its own type: any stone settles so. */
	constexpr const TCHAR* Settle = TEXT("/Game/Effects/Systems/Skills/NS_Settle_Demonic.NS_Settle_Demonic");
	constexpr const TCHAR* StonePaint = TEXT("/Game/Effects/Materials/M_War_Rock.M_War_Rock");
	const TCHAR* const Flying[] = {
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_1.SM_FX_Stone_Flying_1"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_2.SM_FX_Stone_Flying_2"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_3.SM_FX_Stone_Flying_3"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_4.SM_FX_Stone_Flying_4"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_5.SM_FX_Stone_Flying_5"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Flying_6.SM_FX_Stone_Flying_6")};
	const TCHAR* const Slabs[] = {
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_1.SM_FX_Stone_Slab_1"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_2.SM_FX_Stone_Slab_2"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_3.SM_FX_Stone_Slab_3"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_4.SM_FX_Stone_Slab_4"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_5.SM_FX_Stone_Slab_5"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Slab_6.SM_FX_Stone_Slab_6")};

	/** Slabs that stand crowded over the whole field and grind on each other, facing every way. */
	constexpr FCataclysmSlabPlace Crowded[] = {
		{0.10f, 0.05f, 40.0f}, {-0.30f, 0.12f, 160.0f}, {0.42f, -0.10f, -20.0f}, {0.05f, -0.40f, -95.0f}, {-0.12f, 0.46f, 110.0f},
		{0.38f, 0.40f, 55.0f}, {-0.48f, -0.30f, -150.0f}, {-0.62f, 0.22f, 172.0f}, {0.66f, 0.16f, 5.0f}, {0.34f, -0.58f, -60.0f},
		{-0.36f, 0.62f, 125.0f}, {-0.20f, -0.68f, -108.0f}};
	/** Along both sides of the fissure, which runs along the picture's X. */
	constexpr FCataclysmSlabPlace AlongTheFissure[] = {
		{-0.70f, 0.24f, 80.0f}, {-0.45f, -0.27f, -100.0f}, {-0.15f, 0.22f, 95.0f}, {0.10f, -0.28f, -85.0f}, {0.35f, 0.30f, 100.0f}, {0.62f, -0.24f, -78.0f}};

	/** AS DEEP AS `tools/war_ground_pictures.py` was looked at with. Its stones: none are thrown by the ground itself. */
	const FCataclysmGroundLookRow WarRows[] = {
		// EARTHQUAKE'S MIDDLE, and the three fissures of its enchantment.
		{TEXT("War_Warhammer_Heavy"), Plates, 34.0f, 0, 0.0f, 0.0f, Grinds, false, {}, Crowded, Trench, true, 0.42f},
		// WORLDBREAKER'S FISSURE, which grinds for ten seconds.
		{TEXT("War_Warhammer_Ultimate"), Trench, 60.0f, 0, 0.0f, 0.0f, Grinds, false, {}, AlongTheFissure, nullptr, true, 0.36f},
		// SHOCKWAVE LEAP: a star of ruts, and the trench it ploughs with its enchantment.
		{TEXT("War_Warhammer_Movement"), Ruts, 22.0f, 0, 0.0f, 0.0f, nullptr, false, {}, {}, Trench, true},
		// CATAPULT STONE: the hole the boulder broke out of.
		{TEXT("War_Warhammer_Special"), Plates, 45.0f, 0, 0.0f, 0.0f, nullptr, false, {}, {}, nullptr, true},
		// THE GREATSWORD SPLITS THE FLOOR ALONG LINES AND ROUNDS ALONE: the ring of its Decree, the split of its leap, the rut under its throw, and the
		// ring its shouter treads round the banner, which is no deeper than a boot.
		{TEXT("War_Greatsword_Ultimate"), Trench, 34.0f, 0, 0.0f, 0.0f, nullptr, false, {}, {}, Trench, true},
		{TEXT("War_Greatsword_Movement"), Trench, 48.0f, 0, 0.0f, 0.0f, nullptr, false, {}, {}, Trench, true},
		{TEXT("War_Greatsword_Special"), Trench, 22.0f, 0, 0.0f, 0.0f, nullptr, false, {}, {}, Trench, true},
		{TEXT("War_Greatsword_Support"), Trodden, 6.0f, 0, 0.0f, 0.0f, nullptr, false, {}, {}, Trodden},
	};

	const FCataclysmGroundLookParts Parts = {Settle, StonePaint, Flying, Slabs, {}};
}

CataclysmGroundLookRows::FOfAType CataclysmGroundLookRows::War()
{
	return {CataclysmWarGroundFile::WarRows, &CataclysmWarGroundFile::Parts};
}
