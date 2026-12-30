// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/**
 * THE EFFECTS OF WAR'S WARHAMMER AND GREATAXE, 2026-12-23. The hammer throws up plates of the floor, the axe tears earth, gravel and splinters; nothing
 * glows. The plates, the stones and the signs are models and stand in `CataclysmWarHeavyLooks.cpp`; both belong to one look.
 */
namespace CataclysmSkillVisualsWarHeavyFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	constexpr const TCHAR* WhileItBleeds = TEXT("Keyword.DoT.Bleed");

	// Made for these two weapons by `tools/generate_war_heavy.py`.
	constexpr const TCHAR* Knock = TEXT("/Game/Effects/Systems/Skills/NS_War_Knock.NS_War_Knock");
	constexpr const TCHAR* Rolls = TEXT("/Game/Effects/Systems/Skills/NS_War_Rolls.NS_War_Rolls");
	constexpr const TCHAR* Grinds = TEXT("/Game/Effects/Systems/Skills/NS_War_Grinds.NS_War_Grinds");
	constexpr const TCHAR* Shoves = TEXT("/Game/Effects/Systems/Skills/NS_War_Shoves.NS_War_Shoves");
	constexpr const TCHAR* Crumbles = TEXT("/Game/Effects/Systems/Skills/NS_War_Crumbles.NS_War_Crumbles");
	constexpr const TCHAR* Boulder = TEXT("/Game/Effects/Systems/Skills/NS_War_Boulder.NS_War_Boulder");
	constexpr const TCHAR* Fan = TEXT("/Game/Effects/Systems/Skills/NS_War_Fan.NS_War_Fan");
	constexpr const TCHAR* World = TEXT("/Game/Effects/Systems/Skills/NS_War_World.NS_War_World");
	constexpr const TCHAR* Hew = TEXT("/Game/Effects/Systems/Skills/NS_War_Hew.NS_War_Hew");
	constexpr const TCHAR* Sunder = TEXT("/Game/Effects/Systems/Skills/NS_War_Sunder.NS_War_Sunder");
	constexpr const TCHAR* Sheaf = TEXT("/Game/Effects/Systems/Skills/NS_War_Sheaf.NS_War_Sheaf");
	constexpr const TCHAR* Chips = TEXT("/Game/Effects/Systems/Skills/NS_War_Chips.NS_War_Chips");
	constexpr const TCHAR* Saw = TEXT("/Game/Effects/Systems/Skills/NS_War_Saw.NS_War_Saw");
	constexpr const TCHAR* Gravel = TEXT("/Game/Effects/Systems/Skills/NS_War_Gravel.NS_War_Gravel");
	constexpr const TCHAR* Heave = TEXT("/Game/Effects/Systems/Skills/NS_War_Heave.NS_War_Heave");

	// Shared with the rest of War, `tools/generate_war_effects.py`.
	constexpr const TCHAR* Drops = TEXT("/Game/Effects/Systems/Skills/NS_War_Drops.NS_War_Drops");
	constexpr const TCHAR* Jump = TEXT("/Game/Effects/Systems/Skills/NS_War_Jump.NS_War_Jump");
	constexpr const TCHAR* Nick = TEXT("/Game/Effects/Systems/Skills/NS_War_Nick.NS_War_Nick");
	constexpr const TCHAR* Torn = TEXT("/Game/Effects/Systems/Skills/NS_War_Torn.NS_War_Torn");
	constexpr const TCHAR* Trail = TEXT("/Game/Effects/Systems/Skills/NS_War_Trail.NS_War_Trail");
	constexpr const TCHAR* Flies = TEXT("/Game/Effects/Systems/Skills/NS_War_Flies.NS_War_Flies");
	constexpr const TCHAR* Bash = TEXT("/Game/Effects/Systems/Skills/NS_War_Bash.NS_War_Bash");
	constexpr const TCHAR* Ploughs = TEXT("/Game/Effects/Systems/Skills/NS_War_Ploughs.NS_War_Ploughs");
	constexpr const TCHAR* Heaped = TEXT("/Game/Effects/Systems/Skills/NS_War_Heaped.NS_War_Heaped");
	constexpr const TCHAR* Grit = TEXT("/Game/Effects/Systems/Skills/NS_War_Grit.NS_War_Grit");
	constexpr const TCHAR* Slam = TEXT("/Game/Effects/Systems/Skills/NS_War_Slam.NS_War_Slam");

	// HOW LARGE EACH IS AT SCALE ONE: what it is built with in those scripts.
	constexpr float BodyCm = 180.0f;
	constexpr float KnockLengthCm = 150.0f;
	constexpr float RollsRadiusCm = 600.0f;
	constexpr float GrindsRadiusCm = 200.0f;
	constexpr float ShovesRadiusCm = 500.0f;
	constexpr float BoulderRadiusCm = 400.0f;
	constexpr float FanLengthCm = 2000.0f;
	constexpr float WorldRadiusCm = 800.0f;
	constexpr float HewLengthCm = 240.0f;
	constexpr float SunderLengthCm = 400.0f;
	constexpr float ChipsRadiusCm = 500.0f;
	constexpr float GravelLengthCm = 350.0f;
	constexpr float HeaveRadiusCm = 350.0f;
	constexpr float JumpRadiusCm = 500.0f;
	constexpr float TrailLengthCm = 400.0f;
	constexpr float AheadLengthCm = 600.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// ------------------------------------------------------------------------------------------ THE WARHAMMER: a weight, then the blow, then dust.
		// Its basic attack has no arc: a hard knock, and grit low to both sides.
		{TEXT("War_Warhammer_Basic"), EMoment::Way, Knock, ESize::Length, KnockLengthCm, 2},
		{TEXT("War_Warhammer_Basic"), EMoment::Hit, Slam, ESize::Body, BodyCm, StruckAtOnce},

		// Earthquake: the dust and clods of the wave. Its plates are stones.
		{TEXT("War_Warhammer_Heavy"), EMoment::Way, Rolls, ESize::Radius, RollsRadiusCm, 3},
		{TEXT("War_Warhammer_Heavy"), EMoment::Hit, Slam, ESize::Body, BodyCm, StruckAtOnce},

		// Shockwave Leap: a boot's worth of earth where it leaves, and dust that shoves everyone outward where the head sinks in.
		{TEXT("War_Warhammer_Movement"), EMoment::Leave, Heaped, ESize::Body, BodyCm, 2},
		{TEXT("War_Warhammer_Movement"), EMoment::Arrive, Shoves, ESize::Radius, ShovesRadiusCm, 2},
		{TEXT("War_Warhammer_Movement"), EMoment::Hit, Bash, ESize::Body, BodyCm, StruckAtOnce},
		// WITH ITS ENCHANTMENT the head rips through the floor all the way there.
		{TEXT("War_Warhammer_Movement"), EMoment::Ploughs, Ploughs, ESize::Body, BodyCm, 2},
		// WITH ANOTHER the ground it struck goes on grinding.
		{TEXT("War_Warhammer_Movement"), EMoment::LeftBehind, Grinds, ESize::Radius, GrindsRadiusCm, 4},

		// Catapult Stone: the boulder crumbles as it turns, and bursts.
		{TEXT("War_Warhammer_Special"), EMoment::Flight, Crumbles, ESize::Body, BodyCm, 4},
		{TEXT("War_Warhammer_Special"), EMoment::Arrive, Boulder, ESize::Radius, BoulderRadiusCm, 2},
		{TEXT("War_Warhammer_Special"), EMoment::Hit, Bash, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Warhammer_Special"), EMoment::LeftBehind, Grinds, ESize::Radius, GrindsRadiusCm, 4},

		// Warcry: the ring of dust any shout of War's sends out, and with its enchantment a fan ahead and nothing else.
		{TEXT("War_Warhammer_Support"), EMoment::Shout, Jump, ESize::Radius, JumpRadiusCm, 2},
		{TEXT("War_Warhammer_Support"), EMoment::LineAhead, Fan, ESize::Length, FanLengthCm, 2},

		// Worldbreaker: grit trembles where it will strike, 2 m wide whatever the blow's own reach, and then the floor slams up.
		{TEXT("War_Warhammer_Ultimate"), EMoment::Readies, Grinds, ESize::Body, GrindsRadiusCm, 2},
		{TEXT("War_Warhammer_Ultimate"), EMoment::Arrive, World, ESize::Radius, WorldRadiusCm, 2},
		{TEXT("War_Warhammer_Ultimate"), EMoment::Hit, Slam, ESize::Body, BodyCm, StruckAtOnce},

		// ------------------------------------------------------------------------------------------ THE GREATAXE: wide, wet, and earth in the air.
		{TEXT("War_Greataxe_Basic"), EMoment::Way, Hew, ESize::Length, HewLengthCm, 2},
		{TEXT("War_Greataxe_Basic"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Sundering Arc: the same cut on everyone in front, and white sparks from heavy armor. AS FAR OUT AS THE AXE WAS that it called back.
		{TEXT("War_Greataxe_Heavy"), EMoment::Way, Sunder, ESize::Length, SunderLengthCm, 2},
		{TEXT("War_Greataxe_Heavy"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greataxe_Heavy"), EMoment::OnHeavyArmour, Sheaf, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greataxe_Heavy"), EMoment::Recalled, Trail, ESize::Length, TrailLengthCm, 2},
		{TEXT("War_Greataxe_Heavy"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Savage Leap: stone splinters shoot out flat, fewer with every leap that follows.
		{TEXT("War_Greataxe_Movement"), EMoment::Leave, Heaped, ESize::Body, BodyCm, 3},
		{TEXT("War_Greataxe_Movement"), EMoment::Arrive, Chips, ESize::Radius, ChipsRadiusCm, 3},
		{TEXT("War_Greataxe_Movement"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greataxe_Movement"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Spinning Axe: upright and sawing on its way out, flat on its way back.
		{TEXT("War_Greataxe_Special"), EMoment::Flight, Saw, ESize::Body, BodyCm, 3},
		{TEXT("War_Greataxe_Special"), EMoment::TurnsBack, Heaped, ESize::Body, BodyCm, 3},
		{TEXT("War_Greataxe_Special"), EMoment::FlightBack, Flies, ESize::Body, BodyCm, 3},
		{TEXT("War_Greataxe_Special"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greataxe_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Blood Frenzy: only cloth on the axe, and with its enchantment the cuts that open on everyone near.
		{TEXT("War_Greataxe_Support"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Annihilator: gravel with every turn, and the torn floor chest-high with the last blow.
		{TEXT("War_Greataxe_Ultimate"), EMoment::Way, Gravel, ESize::Length, GravelLengthCm, 3},
		{TEXT("War_Greataxe_Ultimate"), EMoment::Finish, Heave, ESize::Radius, HeaveRadiusCm, 2},
		{TEXT("War_Greataxe_Ultimate"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		// WITH ITS ENCHANTMENT the last blow runs through the floor to everyone it struck before.
		{TEXT("War_Greataxe_Ultimate"), EMoment::LineAhead, Grit, ESize::Length, AheadLengthCm, StruckAtOnce},
		{TEXT("War_Greataxe_Ultimate"), EMoment::FromBelow, Heaped, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Greataxe_Ultimate"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::WarHeavy()
{
	return CataclysmSkillVisualsWarHeavyFile::Rows;
}
