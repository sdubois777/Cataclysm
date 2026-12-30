// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/**
 * THE EFFECTS OF WAR'S SPEAR, 2026-12-30: dust, clods and stones; nothing glows and nothing is red but blood. The machines are bodies
 * (`CataclysmMinionBodiesWar.cpp`), and the stakes and bolts through a foot, the cloth and the shields are models (`CataclysmWarSpearLooks.cpp`).
 *
 * `Ground` IS PLAYED BY EACH MACHINE AS IT COMES (`FCataclysmMinionBody::BreaksTheFloorCm`), and the `Hit` of Ballista and Iron Fortress by their machines' blows
 * (`bShowsItsHits`).
 */
namespace CataclysmSkillVisualsWarSpearFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	// Made for this weapon by `tools/generate_war_spear.py`.
	constexpr const TCHAR* Jab = TEXT("/Game/Effects/Systems/Skills/NS_War_Jab.NS_War_Jab");
	constexpr const TCHAR* Stakes = TEXT("/Game/Effects/Systems/Skills/NS_War_Stakes.NS_War_Stakes");
	constexpr const TCHAR* Upheaved = TEXT("/Game/Effects/Systems/Skills/NS_War_Upheaved.NS_War_Upheaved");
	constexpr const TCHAR* Gallop = TEXT("/Game/Effects/Systems/Skills/NS_War_Gallop.NS_War_Gallop");
	constexpr const TCHAR* HeelMarks = TEXT("/Game/Effects/Systems/Skills/NS_War_Heel_Marks.NS_War_Heel_Marks");
	constexpr const TCHAR* Clap = TEXT("/Game/Effects/Systems/Skills/NS_War_Clap.NS_War_Clap");
	constexpr const TCHAR* ThrownDown = TEXT("/Game/Effects/Systems/Skills/NS_War_Thrown_Down.NS_War_Thrown_Down");

	// THE GREATSWORD'S HIT of steel on a body, which has no ball of light.
	constexpr const TCHAR* Nick = TEXT("/Game/Effects/Systems/Skills/NS_War_Blade_Nick.NS_War_Blade_Nick");

	// Shared with the rest of War.
	constexpr const TCHAR* Heaped = TEXT("/Game/Effects/Systems/Skills/NS_War_Heaped.NS_War_Heaped");
	constexpr const TCHAR* Rope = TEXT("/Game/Effects/Systems/Skills/NS_War_Taut.NS_War_Taut");
	constexpr const TCHAR* Drops = TEXT("/Game/Effects/Systems/Skills/NS_War_Drops.NS_War_Drops");
	constexpr const TCHAR* WhileItBleeds = TEXT("Keyword.DoT.Bleed");

	// HOW LARGE EACH IS AT SCALE ONE: what it is built with in those scripts.
	constexpr float BodyCm = 180.0f;
	constexpr float JabLengthCm = 300.0f;
	constexpr float StakesRadiusCm = 200.0f;
	constexpr float UpheavedRadiusCm = 100.0f;
	constexpr float ClapRadiusCm = 40.0f;
	constexpr float HeelMarksLengthCm = 800.0f;
	constexpr float RopeLengthCm = 400.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		{TEXT("War_Spear_Basic"), EMoment::Way, Jab, ESize::Length, JabLengthCm, 2},
		{TEXT("War_Spear_Basic"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Phalanx Stance: dust under each plank shield as it claps up. `ACataclysmSpearPiece` plays it.
		{TEXT("War_Spear_Support"), EMoment::Rises, Clap, ESize::Radius, ClapRadiusCm, 12},

		// Impaler: earth jumps where the plate is levered up, and heaps of it where the stakes come out round whoever stepped on it.
		{TEXT("War_Spear_Heavy"), EMoment::Ground, Upheaved, ESize::Radius, UpheavedRadiusCm, 4},
		{TEXT("War_Spear_Heavy"), EMoment::AtTheDevice, Stakes, ESize::Radius, StakesRadiusCm, 6},
		{TEXT("War_Spear_Heavy"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		// WITH ITS ENCHANTMENT the barbs leave it bleeding.
		{TEXT("War_Spear_Heavy"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Iron Fortress: the floor heaves at each of the five.
		{TEXT("War_Spear_Ultimate"), EMoment::Ground, Upheaved, ESize::Radius, UpheavedRadiusCm, 10},
		{TEXT("War_Spear_Ultimate"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		// WITH ITS ENCHANTMENT both ballistas are dragged to the user on ropes (`ACataclysmSpearPiece`).
		{TEXT("War_Spear_Ultimate"), EMoment::Between, Rope, ESize::Length, RopeLengthCm, 6},

		// Cavalry Charge.
		{TEXT("War_Spear_Movement"), EMoment::Leave, Heaped, ESize::Body, BodyCm, 2},
		{TEXT("War_Spear_Movement"), EMoment::Carried, Gallop, ESize::Body, BodyCm, 2},
		{TEXT("War_Spear_Movement"), EMoment::Dragged, HeelMarks, ESize::Length, HeelMarksLengthCm, 3},
		{TEXT("War_Spear_Movement"), EMoment::Hit, ThrownDown, ESize::Body, BodyCm, StruckAtOnce},

		// Ballista: chips jump round the stake that is hammered in.
		{TEXT("War_Spear_Special"), EMoment::Ground, Upheaved, ESize::Radius, UpheavedRadiusCm, 4},
		{TEXT("War_Spear_Special"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::WarSpear()
{
	return CataclysmSkillVisualsWarSpearFile::Rows;
}
