// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLookRows.h"

/**
 * THE GROUND WAR'S WARHAMMER, GREATSWORD, SPEAR AND FIST BREAK. Built by `tools/generate_war_heavy.py`, and the Spear's two ways by `tools/generate_war_spear.py`; the stones are those of `tools/generate_ground_looks.py` in a material of
 * War's own, which does not glow (`tools/war_heavy_moves.py`). `CataclysmWarHeavyLooks.cpp`, `CataclysmWarGreatswordLooks.cpp` and
 * `CataclysmWarSpearLooks.cpp` say when; the Fist's dent opens under whom Haymaker landed on (`OpenUnderTheStruck`). The Greataxe breaks no ground.
 */
namespace CataclysmWarGroundFile
{
	constexpr const TCHAR* Plates = TEXT("/Game/Effects/Materials/MI_War_Ground_Plates.MI_War_Ground_Plates");
	constexpr const TCHAR* Trench = TEXT("/Game/Effects/Materials/MI_War_Ground_Trench.MI_War_Ground_Trench");
	constexpr const TCHAR* Ruts = TEXT("/Game/Effects/Materials/MI_War_Ground_Ruts.MI_War_Ground_Ruts");
	/** THE SPEAR'S TWO WAYS, each a picture of the whole of it, three in one (`tools/generate_war_spear.py`): what two dragged heels tear, and a split that ran. */
	constexpr const TCHAR* Furrow = TEXT("/Game/Effects/Materials/MI_War_Ground_Furrow.MI_War_Ground_Furrow");
	constexpr const TCHAR* Crack = TEXT("/Game/Effects/Materials/MI_War_Ground_Crack.MI_War_Ground_Crack");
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

	/** Where a machine comes up through the floor: a few slabs that lean away from it on every side, no two the same way apart. */
	constexpr FCataclysmSlabPlace Heaved[] = {
		{0.52f, 0.10f, 12.0f}, {0.14f, 0.56f, 81.0f}, {-0.46f, 0.34f, 146.0f}, {-0.50f, -0.22f, -160.0f}, {-0.06f, -0.58f, -97.0f}, {0.44f, -0.40f, -41.0f}};
	/** Under a body slammed down: the stone breaks away from where it lies. */
	constexpr FCataclysmSlabPlace Slammed[] = {{0.62f, 0.08f, 5.0f}, {0.20f, 0.60f, 74.0f}, {-0.58f, 0.26f, 158.0f}, {-0.30f, -0.56f, -118.0f}, {0.42f, -0.48f, -52.0f}};

	/** Under one that a fist drove into the floor: a few slabs round where it stood, tilted a few degrees and no more. */
	constexpr FCataclysmSlabPlace Dented[] = {{0.50f, 0.14f, 18.0f}, {0.06f, 0.56f, 97.0f}, {-0.50f, 0.18f, 168.0f}, {-0.16f, -0.54f, -106.0f}, {0.42f, -0.40f, -44.0f}};

	/** AS DEEP AS `tools/war_ground_pictures.py` was looked at with. Its stones: none are thrown by the ground itself. */
	const FCataclysmGroundLookRow WarRows[] = {
		// EARTHQUAKE'S MIDDLE, and the three fissures of its enchantment.
		{TEXT("War_Warhammer_Heavy"), Plates, 34.0f, 0, 0.0f, 0.0f, Grinds, false, {}, Crowded, Trench, true, 0.42f},
		// UNDER THE CURSED ABOMINATION WHERE IT FALLS (`FCataclysmAbominationLooks::FallOn`): the same broken floor, opened 3.8 m wide, with slabs
		// that lean 5 to 18 degrees, so that the longest (1.6 m) ends under 50 cm and nothing stands above the knee of who fights in it.
		{TEXT("Abomination_Falls"), Plates, 34.0f, 0, 0.0f, 0.0f, Grinds, false, {}, Crowded, Trench, true, 0.42f, 0.35f},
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
		// THE SPEAR (the coordinating session's order of 2026-12-30). IRON FORTRESS: "THE FLOOR HEAVES: from the butt of the spear a crack runs to each of the five
		// places (no ring); at each place four to six slabs of the floor, 30-60 cm, tilt up and stay slanted until the machine goes". A slab is half the
		// radius long and never under 30 cm, so both sizes of machine get slabs of that length. The Ballista comes up through the floor the same way, alone.
		// ITS CRACK IS ONE PICTURE OF A WHOLE SPLIT, drawn 2.2 m long and 16 cm deep: the trench shrunk to its width was "black barbed wire" (2026-12-30).
		// UNTIL THE READERS OF THAT DAY IT WAS DRAWN 3.5 m LONG, and the cracks of five machines 2.5 m off are 1.6 to 2.7 m long: most were pressed to less
		// than two thirds along their way, and their steps became a saw's teeth. At 2.2 m they are pressed or stretched by 0.71 to 1.2.
		{TEXT("War_Spear_Ultimate"), Plates, 30.0f, 0, 0.0f, 0.0f, nullptr, false, {}, Heaved, Crack, true, 0.5f, 1.15f, 0.0f, true, 220.0f, 16.0f},
		{TEXT("War_Spear_Special"), Plates, 26.0f, 0, 0.0f, 0.0f, nullptr, false, {}, Heaved, nullptr, true, 0.5f, 1.0f, 0.0f, true},
		// IMPALER: the broken earth its plate waits in, and the earth the stakes break through round whoever stepped on it, with clods that lie there.
		// What each stake breaks loose beside those is thrown to one side (`FCataclysmWarSpearLooks`, `ThrowAFew`).
		{TEXT("War_Spear_Heavy"), Plates, 20.0f, 7, 0.0f, 0.0f, nullptr, false, {}, {}, nullptr, true, 0.22f, 1.0f, 0.0f, true},
		// CAVALRY CHARGE: the two furrows that the dragged heels tear, ONE PICTURE OF BOTH, drawn 4 m long and 7 cm deep, and the stone that breaks under the
		// body slammed down.
		{TEXT("War_Spear_Movement"), Plates, 30.0f, 5, 0.0f, 0.0f, nullptr, false, {}, Slammed, Furrow, true, 0.4f, 1.0f, 0.0f, true, 400.0f, 7.0f},
		// THE FIST'S HAYMAKER (the coordinating session's order of 2026-12-30, after a drawn black crack with a white squiggle was sent back as a cartoon): "A
		// punch of this kind leaves a shallow dent of broken slabs: plates tilted a few degrees with lit and shaded edges, gaps from 2 to 14 cm wide." THE
		// WARHAMMER'S PLATES, which the owner accepted, drawn 1.7 m across and 9 cm deep: their widest break is 34 cm in a field of 4 m, so 14 cm here. Five
		// slabs of 30 to 62 cm (a slab is never asked for shorter than 50 cm, then drawn 0.6 to 1.25 of that) lean by a fifth of what one by a pit does, 3 to
		// 10 degrees. Under whom the blow landed on, for nine seconds, and nowhere else. NOTHING OF IT IS THROWN, so the flying stones are not read in for it.
		{TEXT("War_Fist_Heavy"), Plates, 9.0f, 0, 0.0f, 0.0f, nullptr, false, {}, Dented, nullptr, false, 0.42f, 0.2f, 0.0f, true, 0.0f, 0.0f, 85.0f, 9.0f},
	};

	const FCataclysmGroundLookParts Parts = {Settle, StonePaint, Flying, Slabs, {}};
}

CataclysmGroundLookRows::FOfAType CataclysmGroundLookRows::War()
{
	return {CataclysmWarGroundFile::WarRows, &CataclysmWarGroundFile::Parts};
}
