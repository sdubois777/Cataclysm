// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/**
 * THE EFFECTS OF WAR'S DAGGER AND WHIP, 2026-12-24. The Dagger's are iron things that lie in wait: a wire, a pot of knives and a mine, each of which goes
 * off in a way of its own. The Whip's are dark leather that never glows. The pot in the hand, the smoke that lies, the lash round an enemy, the blades along
 * the lash, the hook and the signs are models and stand in `CataclysmWarCunningLooks.cpp`; both belong to one look.
 */
namespace CataclysmSkillVisualsWarCunningFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	constexpr const TCHAR* WhileItBleeds = TEXT("Keyword.DoT.Bleed");
	constexpr const TCHAR* WhileItIsSlowed = TEXT("Status.Debuff.Cripple");

	// Made for these two weapons by `tools/generate_war_cunning.py`.
	constexpr const TCHAR* Knives = TEXT("/Game/Effects/Systems/Skills/NS_War_Knives.NS_War_Knives");
	constexpr const TCHAR* Hop = TEXT("/Game/Effects/Systems/Skills/NS_War_Hop.NS_War_Hop");
	constexpr const TCHAR* Mine = TEXT("/Game/Effects/Systems/Skills/NS_War_Mine.NS_War_Mine");
	constexpr const TCHAR* Wire = TEXT("/Game/Effects/Systems/Skills/NS_War_Wire.NS_War_Wire");
	constexpr const TCHAR* Prints = TEXT("/Game/Effects/Systems/Skills/NS_War_Prints.NS_War_Prints");
	constexpr const TCHAR* Clay = TEXT("/Game/Effects/Systems/Skills/NS_War_Clay.NS_War_Clay");
	constexpr const TCHAR* Leather = TEXT("/Game/Effects/Systems/Skills/NS_War_Leather.NS_War_Leather");
	constexpr const TCHAR* Flay = TEXT("/Game/Effects/Systems/Skills/NS_War_Flay.NS_War_Flay");
	constexpr const TCHAR* Bladed = TEXT("/Game/Effects/Systems/Skills/NS_War_Bladed.NS_War_Bladed");
	constexpr const TCHAR* Rut = TEXT("/Game/Effects/Systems/Skills/NS_War_Rut.NS_War_Rut");
	constexpr const TCHAR* Reeled = TEXT("/Game/Effects/Systems/Skills/NS_War_Reeled.NS_War_Reeled");
	constexpr const TCHAR* Taut = TEXT("/Game/Effects/Systems/Skills/NS_War_Taut.NS_War_Taut");

	// Shared with the rest of War, `tools/generate_war_effects.py`, `tools/generate_war_heavy.py` and `tools/generate_war_close.py`.
	constexpr const TCHAR* Drops = TEXT("/Game/Effects/Systems/Skills/NS_War_Drops.NS_War_Drops");
	constexpr const TCHAR* Nick = TEXT("/Game/Effects/Systems/Skills/NS_War_Nick.NS_War_Nick");
	constexpr const TCHAR* Cut = TEXT("/Game/Effects/Systems/Skills/NS_War_Cut.NS_War_Cut");
	constexpr const TCHAR* Round = TEXT("/Game/Effects/Systems/Skills/NS_War_Round.NS_War_Round");
	constexpr const TCHAR* Torn = TEXT("/Game/Effects/Systems/Skills/NS_War_Torn.NS_War_Torn");
	constexpr const TCHAR* Trail = TEXT("/Game/Effects/Systems/Skills/NS_War_Trail.NS_War_Trail");
	constexpr const TCHAR* Drags = TEXT("/Game/Effects/Systems/Skills/NS_War_Drags.NS_War_Drags");
	constexpr const TCHAR* Bash = TEXT("/Game/Effects/Systems/Skills/NS_War_Bash.NS_War_Bash");
	constexpr const TCHAR* Gore = TEXT("/Game/Effects/Systems/Skills/NS_War_Gore.NS_War_Gore");
	constexpr const TCHAR* Slides = TEXT("/Game/Effects/Systems/Skills/NS_War_Slides.NS_War_Slides");
	constexpr const TCHAR* Stamps = TEXT("/Game/Effects/Systems/Skills/NS_War_Stamps.NS_War_Stamps");

	// HOW LARGE EACH IS AT SCALE ONE: what it is built with in those scripts.
	constexpr float BodyCm = 180.0f;
	constexpr float CutLengthCm = 150.0f;
	constexpr float RoundRadiusCm = 250.0f;
	constexpr float TrailLengthCm = 400.0f;
	constexpr float KnivesRadiusCm = 300.0f;
	constexpr float MineRadiusCm = 300.0f;
	constexpr float PrintsLengthCm = 1000.0f;
	constexpr float ClayRadiusCm = 500.0f;
	constexpr float LashLengthCm = 400.0f;
	constexpr float RutRadiusCm = 700.0f;
	/** LARGER THAN THEY ARE BUILT, so that they are drawn smaller: the ring as wide as a belly, the burst as a splash. */
	constexpr float BellyCm = 900.0f;
	constexpr float SplashCm = 500.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// ------------------------------------------------------------------------------------------ THE DAGGER: the trap is already set.
		{TEXT("War_Dagger_Basic"), EMoment::Way, Cut, ESize::Length, CutLengthCm, 2},
		{TEXT("War_Dagger_Basic"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Smoke Bomb: the pot breaks, and the front of the smoke rolls out. What lies afterwards is a model.
		{TEXT("War_Dagger_Support"), EMoment::Rupture, Clay, ESize::Radius, ClayRadiusCm, 2},

		// Gut Wire: it runs in from both pegs and round the belly of each it cuts.
		{TEXT("War_Dagger_Heavy"), EMoment::AtTheDevice, Wire, ESize::Body, BodyCm, 4},
		{TEXT("War_Dagger_Heavy"), EMoment::Hit, Round, ESize::Body, BellyCm, StruckAtOnce},
		{TEXT("War_Dagger_Heavy"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Dagger_Heavy"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Death by a Thousand Cuts: straight knives, low and level. Its pots roll to where they stop when an enchantment sends them.
		{TEXT("War_Dagger_Ultimate"), EMoment::AtTheDevice, Knives, ESize::Radius, KnivesRadiusCm, 6},
		{TEXT("War_Dagger_Ultimate"), EMoment::HopsOut, Hop, ESize::Body, BodyCm, 6},
		{TEXT("War_Dagger_Ultimate"), EMoment::Step, Trail, ESize::Length, TrailLengthCm, 5},
		{TEXT("War_Dagger_Ultimate"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Dagger_Ultimate"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Vanishing Trap: boot prints, and nobody who makes them. The wheel of sickles whips a short ring of steel round itself.
		{TEXT("War_Dagger_Movement"), EMoment::Way, Prints, ESize::Length, PrintsLengthCm, 2},
		{TEXT("War_Dagger_Movement"), EMoment::Arrive, Stamps, ESize::Body, BodyCm, 2},
		{TEXT("War_Dagger_Movement"), EMoment::AtTheDevice, Round, ESize::Radius, RoundRadiusCm, 6},
		{TEXT("War_Dagger_Movement"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Dagger_Movement"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Proximity Mine: one hop to the enemy, hip high, and there it bursts.
		{TEXT("War_Dagger_Special"), EMoment::HopsOut, Hop, ESize::Body, BodyCm, 4},
		{TEXT("War_Dagger_Special"), EMoment::AtTheDevice, Mine, ESize::Radius, MineRadiusCm, 4},
		{TEXT("War_Dagger_Special"), EMoment::Step, Trail, ESize::Length, TrailLengthCm, 2},
		{TEXT("War_Dagger_Special"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Dagger_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// ------------------------------------------------------------------------------------------ THE WHIP: it ties and it tears.
		{TEXT("War_Whip_Basic"), EMoment::Way, Leather, ESize::Length, LashLengthCm, 2},
		{TEXT("War_Whip_Basic"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},

		// Entangle: the lash flies out. Tied to another, leather hangs between the two.
		{TEXT("War_Whip_Support"), EMoment::Cast, Leather, ESize::Length, LashLengthCm, 2},
		{TEXT("War_Whip_Support"), EMoment::Between, Taut, ESize::Length, LashLengthCm, StruckAtOnce},

		// Flaying Lash: a strip of hide flies back over the shoulder. A critical strike with its enchantment empties every wound at once.
		{TEXT("War_Whip_Heavy"), EMoment::Way, Leather, ESize::Length, LashLengthCm, 3},
		{TEXT("War_Whip_Heavy"), EMoment::Hit, Flay, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Whip_Heavy"), EMoment::OnHeavyArmour, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Whip_Heavy"), EMoment::Rupture, Gore, ESize::Body, SplashCm, 3},
		{TEXT("War_Whip_Heavy"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Whirlwind of Steel: one more curved rut for each turn.
		{TEXT("War_Whip_Ultimate"), EMoment::Way, Rut, ESize::Radius, RutRadiusCm, 4},
		{TEXT("War_Whip_Ultimate"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Whip_Ultimate"), EMoment::ReachesOut, Bladed, ESize::Length, LashLengthCm, StruckAtOnce},
		{TEXT("War_Whip_Ultimate"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
		{TEXT("War_Whip_Ultimate"), EMoment::Wound, Drags, ESize::Body, BodyCm, StruckAtOnce, WhileItIsSlowed},

		// Whip Swing: both boots land in dust, and whom they kick away slides.
		{TEXT("War_Whip_Movement"), EMoment::Arrive, Stamps, ESize::Body, BodyCm, 2},
		{TEXT("War_Whip_Movement"), EMoment::Hit, Bash, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Whip_Movement"), EMoment::Pushed, Slides, ESize::Body, BodyCm, StruckAtOnce},

		// Snare Line: one lash to each it seizes, and dust after the heels of each it reels in.
		{TEXT("War_Whip_Special"), EMoment::AtTheDevice, Leather, ESize::Length, LashLengthCm, StruckAtOnce},
		{TEXT("War_Whip_Special"), EMoment::Dragged, Reeled, ESize::Length, LashLengthCm, StruckAtOnce},
		{TEXT("War_Whip_Special"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Whip_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::WarCunning()
{
	return CataclysmSkillVisualsWarCunningFile::Rows;
}
