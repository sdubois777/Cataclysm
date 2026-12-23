// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/** THE EFFECTS OF THE DEMONIC SKILLS. Each damage type has a file of its own, so that two people never change the same lines. */
namespace CataclysmSkillVisualsDemonicFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	// Our own, which `tools/generate_skill_effects.py` builds.
	constexpr const TCHAR* DeviceStrike = TEXT("/Game/Effects/Systems/Skills/NS_Device_Strike.NS_Device_Strike");
	constexpr const TCHAR* DeviceFlare = TEXT("/Game/Effects/Systems/Skills/NS_Device_Flare.NS_Device_Flare");
	constexpr const TCHAR* DevicePull = TEXT("/Game/Effects/Systems/Skills/NS_Device_Pull.NS_Device_Pull");
	constexpr const TCHAR* DeviceWave = TEXT("/Game/Effects/Systems/Skills/NS_Device_Wave.NS_Device_Wave");
	constexpr const TCHAR* DeviceGiven = TEXT("/Game/Effects/Systems/Skills/NS_Device_Given.NS_Device_Given");
	constexpr const TCHAR* DeviceHolds = TEXT("/Game/Effects/Systems/Skills/NS_Device_Holds.NS_Device_Holds");
	/** Made for the 8 m of a buff that a gadget holds round itself. */
	constexpr float HoldsRadiusCm = 800.0f;
	constexpr const TCHAR* SweepHalf = TEXT("/Game/Effects/Systems/Skills/NS_Sweep_Half.NS_Sweep_Half");
	constexpr const TCHAR* SweepRound = TEXT("/Game/Effects/Systems/Skills/NS_Sweep_Round.NS_Sweep_Round");
	constexpr const TCHAR* DemonicLayer = TEXT("/Game/Effects/Systems/Skills/NS_Layer_Demonic.NS_Layer_Demonic");
	constexpr const TCHAR* DemonicWay = TEXT("/Game/Effects/Systems/Skills/NS_Way_Demonic.NS_Way_Demonic");
	constexpr const TCHAR* DemonicCut = TEXT("/Game/Effects/Systems/Skills/NS_Cut_Demonic.NS_Cut_Demonic");
	constexpr const TCHAR* DemonicNick = TEXT("/Game/Effects/Systems/Skills/NS_Nick_Demonic.NS_Nick_Demonic");
	constexpr const TCHAR* DemonicLow = TEXT("/Game/Effects/Systems/Skills/NS_Low_Demonic.NS_Low_Demonic");
	constexpr const TCHAR* DemonicRend = TEXT("/Game/Effects/Systems/Skills/NS_Rend_Demonic.NS_Rend_Demonic");
	constexpr const TCHAR* DemonicGash = TEXT("/Game/Effects/Systems/Skills/NS_Gash_Demonic.NS_Gash_Demonic");
	constexpr const TCHAR* DemonicFlare = TEXT("/Game/Effects/Systems/Skills/NS_Flare_Demonic.NS_Flare_Demonic");
	constexpr const TCHAR* DemonicImage = TEXT("/Game/Effects/Systems/Skills/NS_Image_Demonic.NS_Image_Demonic");
	constexpr const TCHAR* DemonicWound = TEXT("/Game/Effects/Systems/Skills/NS_Wound_Demonic.NS_Wound_Demonic");
	constexpr const TCHAR* DemonicThump = TEXT("/Game/Effects/Systems/Skills/NS_Thump_Demonic.NS_Thump_Demonic");
	constexpr const TCHAR* DemonicMolten = TEXT("/Game/Effects/Systems/Skills/NS_Molten_Demonic.NS_Molten_Demonic");
	constexpr const TCHAR* DemonicSlam = TEXT("/Game/Effects/Systems/Skills/NS_Slam_Demonic.NS_Slam_Demonic");
	constexpr const TCHAR* DemonicCollapse = TEXT("/Game/Effects/Systems/Skills/NS_Collapse_Demonic.NS_Collapse_Demonic");
	constexpr const TCHAR* DemonicRidge = TEXT("/Game/Effects/Systems/Skills/NS_Ridge_Demonic.NS_Ridge_Demonic");
	constexpr const TCHAR* DemonicSplit = TEXT("/Game/Effects/Systems/Skills/NS_Split_Demonic.NS_Split_Demonic");
	constexpr const TCHAR* DemonicHew = TEXT("/Game/Effects/Systems/Skills/NS_Hew_Demonic.NS_Hew_Demonic");
	constexpr const TCHAR* DemonicCleave = TEXT("/Game/Effects/Systems/Skills/NS_Cleave_Demonic.NS_Cleave_Demonic");
	constexpr const TCHAR* DemonicWheel = TEXT("/Game/Effects/Systems/Skills/NS_Wheel_Demonic.NS_Wheel_Demonic");
	constexpr const TCHAR* DemonicBlast = TEXT("/Game/Effects/Systems/Skills/NS_Blast_Demonic.NS_Blast_Demonic");
	constexpr const TCHAR* DemonicPlunge = TEXT("/Game/Effects/Systems/Skills/NS_Plunge_Demonic.NS_Plunge_Demonic");
	constexpr const TCHAR* DemonicFlight = TEXT("/Game/Effects/Systems/Skills/NS_Flight_Demonic.NS_Flight_Demonic");
	constexpr const TCHAR* DemonicBlaze = TEXT("/Game/Effects/Systems/Skills/NS_Blaze_Demonic.NS_Blaze_Demonic");
	// The skill enchantments', 2026-12-23.
	constexpr const TCHAR* DemonicAshCloud = TEXT("/Game/Effects/Systems/Skills/NS_AshCloud_Demonic.NS_AshCloud_Demonic");
	constexpr const TCHAR* DemonicAshTrail = TEXT("/Game/Effects/Systems/Skills/NS_AshTrail_Demonic.NS_AshTrail_Demonic");
	constexpr const TCHAR* DemonicFester = TEXT("/Game/Effects/Systems/Skills/NS_Fester_Demonic.NS_Fester_Demonic");
	constexpr const TCHAR* DemonicRupture = TEXT("/Game/Effects/Systems/Skills/NS_Rupture_Demonic.NS_Rupture_Demonic");
	constexpr const TCHAR* DemonicRidgeRing = TEXT("/Game/Effects/Systems/Skills/NS_RidgeRing_Demonic.NS_RidgeRing_Demonic");
	constexpr const TCHAR* DemonicReturn = TEXT("/Game/Effects/Systems/Skills/NS_Return_Demonic.NS_Return_Demonic");
	constexpr const TCHAR* BodyGlow = TEXT("/Game/Effects/Systems/Skills/NS_Body_Glow.NS_Body_Glow");

	// HOW LARGE EACH IS AT SCALE ONE, measured in pictures at the game's camera on 2026-12-22 (`tools/effect_shots.py`).
	// The flames reach 130 cm from their middle; on a body they are drawn at about four fifths of that, so that they cover
	// what was struck and not its neighbours.
	constexpr float LayerRadiusCm = 130.0f;
	constexpr float LayerBodyCm = 240.0f;
	constexpr float WayLengthCm = 400.0f;
	constexpr float GlowBodyCm = 180.0f;
	constexpr float CutLengthCm = 150.0f;
	constexpr float NickBodyCm = 180.0f;
	/** A low ring round one body, half as wide as round a circle of 2 m. */
	constexpr float LowBodyCm = 240.0f;
	/** The Warhammer's, by the sizes they are built with (`tools/generate_skill_effects.py`). */
	constexpr float MoltenLengthCm = 350.0f;
	constexpr float SlamRadiusCm = 500.0f;
	constexpr float RidgeLengthCm = 1000.0f;
	constexpr float SplitRadiusCm = 200.0f;
	/** The Greataxe's. */
	constexpr float HewLengthCm = 240.0f;
	constexpr float CleaveLengthCm = 400.0f;
	constexpr float WheelLengthCm = 350.0f;
	constexpr float PlungeRadiusCm = 500.0f;
	constexpr float FlightBodyCm = 180.0f;
	constexpr float FlightRadiusCm = 150.0f;
	/** The skill enchantments'. */
	constexpr float RuptureRadiusCm = 250.0f;
	/** Echo's burst. OUR OWN since 2026-12-23: the pack's stayed 3 m wide however far Echo struck. */
	constexpr float ReturnRadiusCm = 300.0f;
	constexpr float PullRadiusCm = 500.0f;
	constexpr float WaveRadiusCm = 1500.0f;
	constexpr float RingRadiusCm = 500.0f;
	constexpr float SweepRadiusCm = 250.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// THE BASIC ATTACK, seen several times a second and so much quieter than the five skills: a thin arc of light where
		// the blade went, and a few sparks on what it struck.
		{TEXT("Demonic_Dagger_Basic"), EMoment::Way, DemonicCut, ESize::Length, CutLengthCm, 2},
		{TEXT("Demonic_Dagger_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Emberpierce: a line of flame as long as the stab reaches, and fire on the enemy it struck. WITHOUT THE PACK'S CUT:
		// narrowed to the skill's 60 degrees it leaves pale streaks beside and behind the user (seen in play, 2026-12-22).
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, StruckAtOnce},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Wound, DemonicWound, ESize::Body, GlowBodyCm, StruckAtOnce},
		// ITS SKILL ENCHANTMENTS: the wound glows and smokes, stronger to the end, and bursts; and a streak of ash where the user
		// steps behind the next enemy.
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Fester, DemonicFester, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Rupture, DemonicRupture, ESize::Radius, RuptureRadiusCm, 4},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Step, DemonicAshTrail, ESize::Length, WayLengthCm, 2},

		// Everywhere at Once: at each arrival two broad strokes before the user, and fire that is driven out of the enemy's far
		// side, so that the user's own body stays free. Low fire where the user goes and comes back; its body falls to ash
		// (`FCataclysmSkillBodies`).
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Leave, DemonicLow, ESize::Body, LowBodyCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Way, DemonicRend, ESize::Length, CutLengthCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Hit, DemonicGash, ESize::Body, NickBodyCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Arrive, DemonicLow, ESize::Body, LowBodyCm, 2},

		// Ashwalk: the body falls to ash and rises from it, in the middle of a low ring of fire as large as the circle it
		// strikes, and a line of fire runs between the two.
		{TEXT("Demonic_Dagger_Movement"), EMoment::Leave, DemonicLow, ESize::Radius, LayerRadiusCm, 3},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Arrive, DemonicLow, ESize::Radius, LayerRadiusCm, 3},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},
		// AS A FLIGHT, its skill enchantment: the fire where it leaves comes at the start, a cloud of ash flies the way, and whom it
		// crosses catches fire.
		{TEXT("Demonic_Dagger_Movement"), EMoment::Carried, DemonicAshCloud, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Crossed, DemonicLayer, ESize::Body, LayerBodyCm, StruckAtOnce},

		// Echo: embers rise from the burning image while it stands. On the return the line back to it, and its burst.
		{TEXT("Demonic_Dagger_Special"), EMoment::Mark, DemonicImage, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, DemonicReturn, ESize::Radius, ReturnRadiusCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, DemonicLow, ESize::Radius, LayerRadiusCm, 3},
		{TEXT("Demonic_Dagger_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},
		// AN IMAGE PLACED WHERE THE USER AIMS, its skill enchantment: ash flies from the body to it.
		{TEXT("Demonic_Dagger_Special"), EMoment::Step, DemonicAshTrail, ESize::Length, WayLengthCm, 2},

		// Slipstream: catches fire, then a few embers and small tongues at the feet while the outline glows
		// (`FCataclysmSkillBodies`), and a flare at every blow from behind.
		{TEXT("Demonic_Dagger_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Support"), EMoment::Hit, DemonicFlare, ESize::Body, GlowBodyCm, 2},

		// THE WARHAMMER, 2026-12-23: the ground takes the blow. What stays, the pit, the bowl, the cracks and the rocks, is
		// `ACataclysmGroundLook`; these are what bursts out as it breaks. NO ARC for its basic attack, as the approved page says:
		// a short thump of dust and a few glowing splinters where it hits.
		{TEXT("Demonic_Warhammer_Basic"), EMoment::Hit, DemonicThump, ESize::Body, NickBodyCm, StruckAtOnce},

		// Molten Crush: molten drops spray forward from the blow, and the floor under it cracks.
		{TEXT("Demonic_Warhammer_Heavy"), EMoment::Way, DemonicMolten, ESize::Length, MoltenLengthCm, 2},
		{TEXT("Demonic_Warhammer_Heavy"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Break the World: the floor falls in. Three bowls at once for the skill enchantment that opens a row of them.
		{TEXT("Demonic_Warhammer_Ultimate"), EMoment::Ground, DemonicCollapse, ESize::Radius, SlamRadiusCm, 3},
		{TEXT("Demonic_Warhammer_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Crater: dust where the user leaps off, and the ground bursts where it lands.
		{TEXT("Demonic_Warhammer_Movement"), EMoment::Leave, DemonicThump, ESize::Body, NickBodyCm, 3},
		{TEXT("Demonic_Warhammer_Movement"), EMoment::Ground, DemonicSlam, ESize::Radius, SlamRadiusCm, 2},
		{TEXT("Demonic_Warhammer_Movement"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Upthrust: dust and sparks run along the line with the rocks.
		{TEXT("Demonic_Warhammer_Special"), EMoment::Ground, DemonicRidge, ESize::Length, RidgeLengthCm, 2},
		{TEXT("Demonic_Warhammer_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},
		// AS A RING, its skill enchantment: the same dust and sparks, all round.
		{TEXT("Demonic_Warhammer_Special"), EMoment::Round, DemonicRidgeRing, ESize::Radius, RingRadiusCm, 2},

		// Groundbreaker: the stamp of a foot, and then every blow's crack throws up a little dust and embers.
		{TEXT("Demonic_Warhammer_Support"), EMoment::While, DemonicThump, ESize::Body, NickBodyCm, 3},
		{TEXT("Demonic_Warhammer_Support"), EMoment::Stamp, DemonicThump, ESize::Body, NickBodyCm, 3},
		{TEXT("Demonic_Warhammer_Support"), EMoment::Ground, DemonicSplit, ESize::Radius, SplitRadiusCm, 4},

		// THE GREATAXE, 2026-12-23: wide arcs of heavy, dark fire. Its basic attack is a dark red arc with a ragged edge, sparks out to
		// the side, and no light on the floor, because it is seen several times a second.
		{TEXT("Demonic_Greataxe_Basic"), EMoment::Way, DemonicHew, ESize::Length, HewLengthCm, 2},
		{TEXT("Demonic_Greataxe_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Molten Cleave: a wide cut that throws molten metal. The slag behind it is `ACataclysmGroundLook`.
		// SIX AT ONCE, because a skill enchantment makes every patch of its slag swing as well.
		{TEXT("Demonic_Greataxe_Heavy"), EMoment::Way, DemonicCleave, ESize::Length, CleaveLengthCm, 6},
		{TEXT("Demonic_Greataxe_Heavy"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Pyroclasm: every blow drives the wheel of fire once more round the user, each a little longer than the time to the next, and
		// the last one bursts outward.
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Way, DemonicWheel, ESize::Length, WheelLengthCm, 3},
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Finish, DemonicBlast, ESize::Length, WheelLengthCm, 2},
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Infernal Plunge: low fire where the user leaps off, and it comes down in a trail of fire. The pool is `ACataclysmGroundLook`.
		{TEXT("Demonic_Greataxe_Movement"), EMoment::Leave, DemonicLow, ESize::Body, LowBodyCm, 3},
		{TEXT("Demonic_Greataxe_Movement"), EMoment::Arrive, DemonicPlunge, ESize::Radius, PlungeRadiusCm, 2},
		{TEXT("Demonic_Greataxe_Movement"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},
		// THROWN INSTEAD, its skill enchantment: the axe burns as Emberhurl's does, and comes down as the user would.
		{TEXT("Demonic_Greataxe_Movement"), EMoment::Flight, DemonicFlight, ESize::Body, FlightBodyCm, 6},

		// Emberhurl: the axe is a burning wheel, as wide as the line it strikes.
		{TEXT("Demonic_Greataxe_Special"), EMoment::Flight, DemonicFlight, ESize::Radius, FlightRadiusCm, 6},
		{TEXT("Demonic_Greataxe_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// WHAT ANY TRAP OR GADGET SHOWS ITSELF, whatever skill it holds.
		{TEXT("Demonic_Device"), EMoment::DeviceStrikes, DeviceStrike, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Device"), EMoment::DeviceFlares, DeviceFlare, ESize::Body, NickBodyCm, 6},
		{TEXT("Demonic_Device"), EMoment::DevicePulls, DevicePull, ESize::Radius, PullRadiusCm, 6},
		{TEXT("Demonic_Device"), EMoment::DeviceWave, DeviceWave, ESize::Radius, WaveRadiusCm, 4},
		{TEXT("Demonic_Device"), EMoment::DeviceBursts, DemonicRupture, ESize::Radius, RuptureRadiusCm, 6},
		{TEXT("Demonic_Device"), EMoment::DeviceGives, DemonicWay, ESize::Length, WayLengthCm, 4},
		{TEXT("Demonic_Device"), EMoment::DeviceGiven, DeviceGiven, ESize::Body, GlowBodyCm, 3},
		{TEXT("Demonic_Device"), EMoment::DeviceHolds, DeviceHolds, ESize::Radius, HoldsRadiusCm, 12},
		// AND WHAT ANY STRIKE SHOWS that an enchantment or a node has widened. SIX, as many as Molten Cleave's own arcs from its slag.
		{TEXT("Demonic_AnyStrike"), EMoment::HalfRound, SweepHalf, ESize::Radius, SweepRadiusCm, 6},
		{TEXT("Demonic_AnyStrike"), EMoment::AllRound, SweepRound, ESize::Radius, SweepRadiusCm, 6},
		{TEXT("Demonic_AnyStrike"), EMoment::StruckAgain, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_AnyStrike"), EMoment::Phantom, DemonicGash, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_AnyStrike"), EMoment::Blast, DemonicRupture, ESize::Radius, RuptureRadiusCm, 6},

		// Burning Wrath: flames break out of the axe and the shoulders, larger for every enemy that burned near the user.
		{TEXT("Demonic_Greataxe_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greataxe_Support"), EMoment::Weapon, DemonicBlaze, ESize::Body, GlowBodyCm, 6},
		{TEXT("Demonic_Greataxe_Support"), EMoment::Shoulders, DemonicBlaze, ESize::Body, GlowBodyCm, 6},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::Demonic()
{
	return CataclysmSkillVisualsDemonicFile::Rows;
}
