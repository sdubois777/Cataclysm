// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/**
 * THE EFFECTS OF WAR'S AXE AND FIST, 2026-12-24. The axe's arc stands upright and is as wide as one enemy; the Fist has none, and what it does is seen
 * behind the enemy and at its feet. Nothing glows, and neither breaks the stone of the floor: that is the Warhammer's. The strip, the bands, the chain,
 * the bolas and the signs are models and stand in `CataclysmWarCloseLooks.cpp`; both belong to one look.
 */
namespace CataclysmSkillVisualsWarCloseFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	constexpr const TCHAR* WhileItBleeds = TEXT("Keyword.DoT.Bleed");

	// Made for these two weapons by `tools/generate_war_close.py`.
	constexpr const TCHAR* Chop = TEXT("/Game/Effects/Systems/Skills/NS_War_Chop.NS_War_Chop");
	constexpr const TCHAR* Splits = TEXT("/Game/Effects/Systems/Skills/NS_War_Splits.NS_War_Splits");
	constexpr const TCHAR* Gore = TEXT("/Game/Effects/Systems/Skills/NS_War_Gore.NS_War_Gore");
	constexpr const TCHAR* Furrow = TEXT("/Game/Effects/Systems/Skills/NS_War_Furrow.NS_War_Furrow");
	constexpr const TCHAR* Rings = TEXT("/Game/Effects/Systems/Skills/NS_War_Rings.NS_War_Rings");
	constexpr const TCHAR* Punch = TEXT("/Game/Effects/Systems/Skills/NS_War_Punch.NS_War_Punch");
	/** Haymaker's own blow since 2026-12-30: until then it was the basic punch again, larger. */
	constexpr const TCHAR* Haymaker = TEXT("/Game/Effects/Systems/Skills/NS_War_Haymaker.NS_War_Haymaker");
	constexpr const TCHAR* Slides = TEXT("/Game/Effects/Systems/Skills/NS_War_Slides.NS_War_Slides");
	constexpr const TCHAR* Crash = TEXT("/Game/Effects/Systems/Skills/NS_War_Crash.NS_War_Crash");
	constexpr const TCHAR* Lash = TEXT("/Game/Effects/Systems/Skills/NS_War_Lash.NS_War_Lash");
	constexpr const TCHAR* Stamps = TEXT("/Game/Effects/Systems/Skills/NS_War_Stamps.NS_War_Stamps");

	// Shared with the rest of War, `tools/generate_war_effects.py` and `tools/generate_war_heavy.py`.
	constexpr const TCHAR* Drops = TEXT("/Game/Effects/Systems/Skills/NS_War_Drops.NS_War_Drops");
	constexpr const TCHAR* Jump = TEXT("/Game/Effects/Systems/Skills/NS_War_Jump.NS_War_Jump");
	constexpr const TCHAR* Stop = TEXT("/Game/Effects/Systems/Skills/NS_War_Stop.NS_War_Stop");
	constexpr const TCHAR* Nick = TEXT("/Game/Effects/Systems/Skills/NS_War_Nick.NS_War_Nick");
	constexpr const TCHAR* Torn = TEXT("/Game/Effects/Systems/Skills/NS_War_Torn.NS_War_Torn");
	constexpr const TCHAR* Flies = TEXT("/Game/Effects/Systems/Skills/NS_War_Flies.NS_War_Flies");
	constexpr const TCHAR* Bash = TEXT("/Game/Effects/Systems/Skills/NS_War_Bash.NS_War_Bash");
	constexpr const TCHAR* Slam = TEXT("/Game/Effects/Systems/Skills/NS_War_Slam.NS_War_Slam");
	constexpr const TCHAR* Sheaf = TEXT("/Game/Effects/Systems/Skills/NS_War_Sheaf.NS_War_Sheaf");
	constexpr const TCHAR* Heave = TEXT("/Game/Effects/Systems/Skills/NS_War_Heave.NS_War_Heave");

	// HOW LARGE EACH IS AT SCALE ONE: what it is built with in those scripts.
	constexpr float BodyCm = 180.0f;
	constexpr float ChopLengthCm = 180.0f;
	constexpr float SplitsLengthCm = 250.0f;
	constexpr float GoreRadiusCm = 500.0f;
	constexpr float LashLengthCm = 400.0f;
	constexpr float HeaveRadiusCm = 350.0f;
	constexpr float JumpRadiusCm = 500.0f;
	/** SMALLER THAN IT IS BUILT, so that the same punch is drawn this much larger: Haymaker's. */
	constexpr float HaymakerCm = BodyCm / 1.4f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// ------------------------------------------------------------------------------------------ THE AXE tears things loose.
		{TEXT("War_Axe_Basic"), EMoment::Way, Chop, ESize::Length, ChopLengthCm, 2},
		{TEXT("War_Axe_Basic"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Battle Rage: a stamp. The strip is a model; torn off it is one chop, and sparks for as long as cloth was still wound.
		{TEXT("War_Axe_Support"), EMoment::Cast, Stamps, ESize::Body, BodyCm, 2},
		// Given by a trap or a gadget, it is stamped out of the ground there.
		{TEXT("War_Axe_Support"), EMoment::Stamp, Stamps, ESize::Body, BodyCm, 2},
		{TEXT("War_Axe_Support"), EMoment::Way, Chop, ESize::Length, ChopLengthCm, 2},
		{TEXT("War_Axe_Support"), EMoment::Spent, Sheaf, ESize::Body, BodyCm, 2},

		// Cleaving Blow: a plate torn half off.
		{TEXT("War_Axe_Heavy"), EMoment::Way, Chop, ESize::Length, ChopLengthCm, 2},
		// Thrown with an enchantment.
		{TEXT("War_Axe_Heavy"), EMoment::Flight, Flies, ESize::Body, BodyCm, 2},
		{TEXT("War_Axe_Heavy"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Axe_Heavy"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Skull Splitter: from over the head to the floor; whom it kills bursts.
		{TEXT("War_Axe_Ultimate"), EMoment::Way, Splits, ESize::Length, SplitsLengthCm, 2},
		{TEXT("War_Axe_Ultimate"), EMoment::Hit, Slam, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Axe_Ultimate"), EMoment::Gore, Gore, ESize::Radius, GoreRadiusCm, 3},
		{TEXT("War_Axe_Ultimate"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Headlong Charge: gravel from the side the axe drags on, higher with every meter.
		{TEXT("War_Axe_Movement"), EMoment::Carried, Furrow, ESize::Body, BodyCm, 2},
		{TEXT("War_Axe_Movement"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Axe_Movement"), EMoment::ThrownInto, Rings, ESize::Body, BodyCm, 6},
		{TEXT("War_Axe_Movement"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Thrown Axe: it rings off each body it turns at.
		{TEXT("War_Axe_Special"), EMoment::Flight, Flies, ESize::Body, BodyCm, 12},
		{TEXT("War_Axe_Special"), EMoment::Hit, Rings, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Axe_Special"), EMoment::TurnsBack, Torn, ESize::Body, BodyCm, 3},
		{TEXT("War_Axe_Special"), EMoment::FlightBack, Flies, ESize::Body, BodyCm, 6},
		{TEXT("War_Axe_Special"), EMoment::Skips, Heave, ESize::Radius, HeaveRadiusCm, 6},
		{TEXT("War_Axe_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// ------------------------------------------------------------------------------------------ THE FIST: no arc, one short burst where it lands.
		{TEXT("War_Fist_Basic"), EMoment::Hit, Punch, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Fist_Basic"), EMoment::OnHeavyArmour, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Iron Skin: sparks where a stagger is turned aside, and with its enchantment the dust jumps all round.
		{TEXT("War_Fist_Support"), EMoment::TurnedAside, Stop, ESize::Body, BodyCm, 2},
		{TEXT("War_Fist_Support"), EMoment::AllRound, Jump, ESize::Radius, JumpRadiusCm, 2},

		// Haymaker: the enemy ploughs away on its heels, and a wall it meets cracks.
		{TEXT("War_Fist_Heavy"), EMoment::Hit, Haymaker, ESize::Body, HaymakerCm, StruckAtOnce},
		{TEXT("War_Fist_Heavy"), EMoment::OnHeavyArmour, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Fist_Heavy"), EMoment::Pushed, Slides, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Fist_Heavy"), EMoment::AtTheWall, Crash, ESize::Body, BodyCm, 4},

		// Unchained Fury: the chain is a model. Its loose end flies on to a second enemy with its enchantment.
		{TEXT("War_Fist_Ultimate"), EMoment::Step, Lash, ESize::Length, LashLengthCm, 4},
		{TEXT("War_Fist_Ultimate"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Bull Rush: every step jolts the floor.
		{TEXT("War_Fist_Movement"), EMoment::Stride, Stamps, ESize::Body, BodyCm, 5},
		{TEXT("War_Fist_Movement"), EMoment::Hit, Punch, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Fist_Movement"), EMoment::AtTheWall, Crash, ESize::Body, BodyCm, 2},

		// Bolas: models, but for where they strike.
		{TEXT("War_Fist_Special"), EMoment::Hit, Bash, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Fist_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::WarClose()
{
	return CataclysmSkillVisualsWarCloseFile::Rows;
}
