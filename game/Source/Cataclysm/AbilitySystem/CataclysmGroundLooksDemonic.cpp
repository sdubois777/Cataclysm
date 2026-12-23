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
	constexpr const TCHAR* LavaBubbles = TEXT("/Game/Effects/Systems/Skills/NS_Lava_Demonic.NS_Lava_Demonic");
	constexpr const TCHAR* Blazing = TEXT("/Game/Effects/Systems/Skills/NS_Blazing_Demonic.NS_Blazing_Demonic");
	constexpr const TCHAR* Trail = TEXT("/Game/Effects/Systems/Skills/NS_Trail_Demonic.NS_Trail_Demonic");
	constexpr const TCHAR* Settle = TEXT("/Game/Effects/Systems/Skills/NS_Settle_Demonic.NS_Settle_Demonic");
	constexpr const TCHAR* RockPaint = TEXT("/Game/Effects/Materials/M_FX_Rock.M_FX_Rock");
	/** Each one metre high, its foot about half a metre across. */
	const TCHAR* const RockShapes[] = {
		TEXT("/Game/Effects/Meshes/SM_FX_Rock_1.SM_FX_Rock_1"), TEXT("/Game/Effects/Meshes/SM_FX_Rock_2.SM_FX_Rock_2"),
		TEXT("/Game/Effects/Meshes/SM_FX_Rock_3.SM_FX_Rock_3"), TEXT("/Game/Effects/Meshes/SM_FX_Rock_4.SM_FX_Rock_4")};

	/** THE DEPTHS WERE LOOKED AT, 2026-12-23: 80 cm carries from the game's camera, and at 140 a small pit's walls show stripes. */
	constexpr FCataclysmGroundLookRow DemonicRows[] = {
		{TEXT("Demonic_Warhammer_Movement"), Pit, 80.0f, 36, 0.0f, 0.0f},
		{TEXT("Demonic_Warhammer_Ultimate"), Bowl, 110.0f, 60, 0.0f, 0.0f},
		{TEXT("Demonic_Warhammer_Support"), Split, 60.0f, 0, 0.0f, 0.0f, nullptr, false, {SplitTwo, SplitThree}},
		{TEXT("Demonic_Warhammer_Special"), nullptr, 0.0f, 0, 0.0f, 0.0f},
		{TEXT("Demonic_Warhammer_Heavy"), Split, 45.0f, 9, 150.0f, 2.5f, nullptr, false, {SplitTwo, SplitThree}},
		// NO STONES FLY: "rocks only for the Warhammer" (the approved page).
		{TEXT("Demonic_Greataxe_Movement"), Lava, 80.0f, 0, 0.0f, 0.0f, LavaBubbles},
		{TEXT("Demonic_Greataxe_Heavy"), Slag, 25.0f, 0, 0.0f, 0.0f, LavaBubbles},
		// ONLY BURNT: the floor stays whole under these two.
		{TEXT("Demonic_Greataxe_Ultimate"), Burnt, 6.0f, 0, 0.0f, 0.0f, Blazing},
		{TEXT("Demonic_Greataxe_Special"), Burnt, 6.0f, 0, 0.0f, 0.0f, Trail, /*bOneAfterAnother=*/true},
	};

	const FCataclysmGroundLookParts Parts = {Settle, RockPaint, RockShapes};
}

CataclysmGroundLookRows::FOfAType CataclysmGroundLookRows::Demonic()
{
	return {CataclysmGroundLooksDemonicFile::DemonicRows, &CataclysmGroundLooksDemonicFile::Parts};
}
