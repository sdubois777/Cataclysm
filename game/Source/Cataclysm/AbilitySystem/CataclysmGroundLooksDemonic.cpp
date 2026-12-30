// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmGroundLookRows.h"

/** THE GROUND DEMONIC SKILLS BREAK. Built by `tools/generate_ground_looks.py` and `tools/generate_skill_effects.py`. */
namespace CataclysmGroundLooksDemonicFile
{
	constexpr const TCHAR* Pit = TEXT("/Game/Effects/Materials/MI_FX_Ground_Pit.MI_FX_Ground_Pit");
	constexpr const TCHAR* Bowl = TEXT("/Game/Effects/Materials/MI_FX_Ground_Bowl.MI_FX_Ground_Bowl");
	constexpr const TCHAR* Split = TEXT("/Game/Effects/Materials/MI_FX_Ground_Crack.MI_FX_Ground_Crack");
	constexpr const TCHAR* SplitTwo = TEXT("/Game/Effects/Materials/MI_FX_Ground_Crack_2.MI_FX_Ground_Crack_2");
	constexpr const TCHAR* SplitThree = TEXT("/Game/Effects/Materials/MI_FX_Ground_Crack_3.MI_FX_Ground_Crack_3");
	constexpr const TCHAR* Lava = TEXT("/Game/Effects/Materials/MI_FX_Ground_Lava.MI_FX_Ground_Lava");
	constexpr const TCHAR* Slag = TEXT("/Game/Effects/Materials/MI_FX_Ground_Slag.MI_FX_Ground_Slag");
	constexpr const TCHAR* Burnt = TEXT("/Game/Effects/Materials/MI_FX_Ground_Burnt.MI_FX_Ground_Burnt");
	constexpr const TCHAR* Tear = TEXT("/Game/Effects/Materials/MI_FX_Ground_Tear.MI_FX_Ground_Tear");
	constexpr const TCHAR* Singed = TEXT("/Game/Effects/Materials/MI_FX_Ground_Singed.MI_FX_Ground_Singed");
	constexpr const TCHAR* LavaBubbles = TEXT("/Game/Effects/Systems/Skills/NS_Lava_Demonic.NS_Lava_Demonic");
	constexpr const TCHAR* Blazing = TEXT("/Game/Effects/Systems/Skills/NS_Blazing_Demonic.NS_Blazing_Demonic");
	constexpr const TCHAR* Trail = TEXT("/Game/Effects/Systems/Skills/NS_Trail_Demonic.NS_Trail_Demonic");
	constexpr const TCHAR* TallFire = TEXT("/Game/Effects/Systems/Skills/NS_TallFire_Demonic.NS_TallFire_Demonic");
	constexpr const TCHAR* Simmer = TEXT("/Game/Effects/Systems/Skills/NS_Simmer_Demonic.NS_Simmer_Demonic");
	constexpr const TCHAR* HellGround = TEXT("/Game/Effects/Systems/Skills/NS_HellGround_Demonic.NS_HellGround_Demonic");
	constexpr const TCHAR* WakeGround = TEXT("/Game/Effects/Systems/Skills/NS_WakeGround_Demonic.NS_WakeGround_Demonic");
	constexpr const TCHAR* Settle = TEXT("/Game/Effects/Systems/Skills/NS_Settle_Demonic.NS_Settle_Demonic");
	constexpr const TCHAR* StonePaint = TEXT("/Game/Effects/Materials/M_FX_Rock.M_FX_Rock");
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
	const TCHAR* const Tall[] = {
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Tall_1.SM_FX_Stone_Tall_1"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Tall_2.SM_FX_Stone_Tall_2"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Tall_3.SM_FX_Stone_Tall_3"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Tall_4.SM_FX_Stone_Tall_4"),
		TEXT("/Game/Effects/Meshes/SM_FX_Stone_Tall_5.SM_FX_Stone_Tall_5")};

	/** READ OUT OF THE PICTURES: each stands where the ground falls away steeply, and faces away from the hole. In groups with gaps. */
	constexpr FCataclysmSlabPlace PitSlabs[] = {
		{0.90f, -0.10f, -17.0f}, {0.27f, 0.90f, 76.0f}, {-0.70f, -0.03f, -178.0f}, {-0.69f, -0.20f, -157.0f}, {0.15f, -0.63f, -82.0f},
		{0.58f, 0.33f, 16.0f}, {0.50f, 0.78f, 76.0f}, {-0.62f, 0.31f, 154.0f}, {-0.74f, -0.40f, -153.0f}, {0.31f, -0.58f, -28.0f},
		{0.70f, 0.04f, 25.0f}, {-0.10f, 0.90f, 109.0f}, {-0.54f, 0.46f, 144.0f}};
	constexpr FCataclysmSlabPlace BowlSlabs[] = {
		{0.59f, 0.39f, 51.0f}, {0.35f, 0.62f, 31.0f}, {-0.00f, 0.81f, 1.0f}, {-0.80f, -0.00f, 103.0f}, {-0.62f, -0.37f, 178.0f},
		{0.27f, -0.84f, 7.0f}, {0.60f, -0.31f, 73.0f}, {0.59f, 0.29f, 0.0f}, {0.26f, 0.67f, 65.0f}, {-0.07f, 0.94f, 97.0f},
		{-0.90f, 0.13f, -161.0f}, {-0.70f, -0.30f, 8.0f}, {0.11f, -0.86f, -117.0f}, {0.31f, -0.64f, -73.0f}, {0.62f, -0.11f, -17.0f},
		{0.50f, 0.43f, 107.0f}, {-0.16f, 0.89f, 105.0f}};
	/** The same pit, a third of its slabs: the lava is what is looked at. */
	constexpr FCataclysmSlabPlace LavaSlabs[] = {
		{0.90f, -0.10f, -17.0f}, {0.27f, 0.90f, 76.0f}, {-0.70f, -0.03f, -178.0f}, {-0.74f, -0.40f, -153.0f}};

	/** Along both long sides of the cleft an imp climbs out of, thicker toward its middle. */
	constexpr FCataclysmSlabPlace TearSlabs[] = {
		{0.42f, 0.25f, 82.0f}, {-0.34f, 0.27f, 97.0f}, {0.12f, -0.31f, -88.0f}, {-0.58f, -0.19f, -108.0f}, {0.70f, -0.15f, -70.0f}};

	/** Summon Imp's: hardly raised slabs and nothing thrown. Rocks are the Warhammer's. */
	FCataclysmGroundLookRow TheTear()
	{
		FCataclysmGroundLookRow One{TEXT("Demonic_Staff_Special"), Tear, 60.0f, 0, 0.0f, 0.0f, nullptr, false, {}, TearSlabs};
		One.SlabLeans = 0.3f;
		One.UnderWhatRisesCm = 105.0f;
		return One;
	}

	/** THE DEPTHS WERE LOOKED AT, 2026-12-23: 80 cm carries from the game's camera, and at 140 a small pit's walls show stripes. */
	const FCataclysmGroundLookRow DemonicRows[] = {
		{TEXT("Demonic_Warhammer_Movement"), Pit, 80.0f, 54, 0.0f, 0.0f, nullptr, false, {}, PitSlabs},
		{TEXT("Demonic_Warhammer_Ultimate"), Bowl, 110.0f, 100, 0.0f, 0.0f, nullptr, false, {}, BowlSlabs},
		{TEXT("Demonic_Warhammer_Support"), Split, 60.0f, 16, 0.0f, 0.0f, nullptr, false, {SplitTwo, SplitThree}},
		{TEXT("Demonic_Warhammer_Special"), nullptr, 25.0f, 0, 0.0f, 0.0f, nullptr, false, {Split, SplitTwo}},
		{TEXT("Demonic_Warhammer_Heavy"), Split, 45.0f, 12, 150.0f, 2.5f, nullptr, false, {SplitTwo, SplitThree}},
		// A FEW LEANING SLABS AT THE RIM AND NO STONE THROWN: rocks are the Warhammer's alone, the owner's approved page.
		{TEXT("Demonic_Greataxe_Movement"), Lava, 80.0f, 0, 0.0f, 0.0f, LavaBubbles, false, {}, LavaSlabs},
		{TEXT("Demonic_Greataxe_Heavy"), Slag, 25.0f, 0, 0.0f, 0.0f, LavaBubbles},
		// ONLY BURNT: the floor stays whole under these two.
		{TEXT("Demonic_Greataxe_Ultimate"), Burnt, 6.0f, 0, 0.0f, 0.0f, Blazing},
		{TEXT("Demonic_Greataxe_Special"), Burnt, 6.0f, 0, 0.0f, 0.0f, Trail, /*bOneAfterAnother=*/true},
		// THE AXE AND THE FIST: the lines two skills drag behind them, and the tall fire where the blood fell.
		{TEXT("Demonic_Axe_Movement"), Burnt, 6.0f, 0, 0.0f, 0.0f, Trail, /*bOneAfterAnother=*/true},
		{TEXT("Demonic_Fist_Movement"), Burnt, 6.0f, 0, 0.0f, 0.0f, Trail, /*bOneAfterAnother=*/true},
		{TEXT("Demonic_Fist_Special"), Burnt, 6.0f, 0, 0.0f, 0.0f, TallFire},
		// THE GREATSWORD AND THE SPEAR: CRACKS AND BURNS ONLY, no stone thrown and no slab leaning. Those are the Warhammer's.
		// THE GREATSWORD'S ARE DEEP ENOUGH TO BE CRACKS, since 2026-12-30: at 14 and 16 cm their walls were most of their width from the game's camera, and
		// what was seen was a soft dark red stain (the film of 2026-12-26). The Warhammer's crack is seen at 45. The leap's stay the flattest, as its
		// approved line says; Buried Fire's are what `GlowAs` brightens every second.
		{TEXT("Demonic_Greatsword_Support"), Split, 26.0f, 0, 0.0f, 0.0f, nullptr, false, {SplitTwo, SplitThree}},
		{TEXT("Demonic_Greatsword_Ultimate"), Split, 38.0f, 0, 520.0f, 4.5f, nullptr, false, {SplitTwo, SplitThree}},
		{TEXT("Demonic_Greatsword_Special"), Split, 40.0f, 0, 0.0f, 0.0f, Simmer, false, {SplitTwo, SplitThree}},
		{TEXT("Demonic_Spear_Movement"), Split, 14.0f, 0, 150.0f, 3.0f, nullptr, false, {SplitTwo, SplitThree}},
		{TEXT("Demonic_Spear_Ultimate"), Singed, 6.0f, 0, 0.0f, 0.0f},
		// THE STAFF: both ends of Vesselstep, in the dark fire of a curse.
		{TEXT("Demonic_Staff_Movement"), Singed, 6.0f, 0, 0.0f, 0.0f, HellGround},
		TheTear(),
		// THE WAND: what Foul Wake fled, in low and dirty flames.
		{TEXT("Demonic_Wand_Movement"), Burnt, 6.0f, 0, 0.0f, 0.0f, WakeGround},
	};

	const FCataclysmGroundLookParts Parts = {Settle, StonePaint, Flying, Slabs, Tall};
}

CataclysmGroundLookRows::FOfAType CataclysmGroundLookRows::Demonic()
{
	return {CataclysmGroundLooksDemonicFile::DemonicRows, &CataclysmGroundLooksDemonicFile::Parts};
}
