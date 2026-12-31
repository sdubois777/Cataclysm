// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisualRows.h"

/**
 * THE EFFECTS OF THE WAR SKILLS, 2026-12-23: steel, brown earth, short sparks, and dark drops that are gone within two seconds. Nothing glows. What a
 * skill puts onto a body or into a hand is a model and stands in `CataclysmWarLooks.cpp`; both belong to one look.
 */
namespace CataclysmSkillVisualsWarFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	using CataclysmSkillVisualRows::StruckAtOnce;

	// A SIGN OF ONE CONDITION stays for as long as the enemy carries that, whoever laid it.
	constexpr const TCHAR* WhileItBleeds = TEXT("Keyword.DoT.Bleed");
	constexpr const TCHAR* WhileItIsSlowed = TEXT("Status.Debuff.Cripple");

	// All of them our own, built by `tools/generate_war_effects.py`.
	constexpr const TCHAR* Drops = TEXT("/Game/Effects/Systems/Skills/NS_War_Drops.NS_War_Drops");
	constexpr const TCHAR* Jump = TEXT("/Game/Effects/Systems/Skills/NS_War_Jump.NS_War_Jump");
	constexpr const TCHAR* DeviceStrike = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Strike.NS_War_Device_Strike");
	constexpr const TCHAR* DeviceFlare = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Flare.NS_War_Device_Flare");
	constexpr const TCHAR* DevicePull = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Pull.NS_War_Device_Pull");
	constexpr const TCHAR* DeviceWave = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Wave.NS_War_Device_Wave");
	constexpr const TCHAR* DeviceBurst = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Burst.NS_War_Device_Burst");
	constexpr const TCHAR* DeviceGives = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Gives.NS_War_Device_Gives");
	constexpr const TCHAR* DeviceGiven = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Given.NS_War_Device_Given");
	constexpr const TCHAR* DeviceHolds = TEXT("/Game/Effects/Systems/Skills/NS_War_Device_Holds.NS_War_Device_Holds");
	constexpr const TCHAR* SweepHalf = TEXT("/Game/Effects/Systems/Skills/NS_War_Half.NS_War_Half");
	constexpr const TCHAR* SweepRound = TEXT("/Game/Effects/Systems/Skills/NS_War_Round.NS_War_Round");
	constexpr const TCHAR* Nick = TEXT("/Game/Effects/Systems/Skills/NS_War_Nick.NS_War_Nick");
	/** Where the Sword's basic attack bites, its own since 2026-12-30: blood torn out the way the blade went, and spots that lie. */
	constexpr const TCHAR* Bites = TEXT("/Game/Effects/Systems/Skills/NS_War_Sword_Bites.NS_War_Sword_Bites");
	/** Where its blade meets the body, since 2026-12-31: a bundle of slivers along the blade's way, and sparks that fly on along it. */
	constexpr const TCHAR* Struck = TEXT("/Game/Effects/Systems/Skills/NS_War_Sword_Struck.NS_War_Sword_Struck");
	constexpr const TCHAR* Thrust = TEXT("/Game/Effects/Systems/Skills/NS_War_Thrust.NS_War_Thrust");
	constexpr const TCHAR* Torn = TEXT("/Game/Effects/Systems/Skills/NS_War_Torn.NS_War_Torn");
	constexpr const TCHAR* Storm = TEXT("/Game/Effects/Systems/Skills/NS_War_Storm.NS_War_Storm");
	constexpr const TCHAR* Trail = TEXT("/Game/Effects/Systems/Skills/NS_War_Trail.NS_War_Trail");
	constexpr const TCHAR* Halt = TEXT("/Game/Effects/Systems/Skills/NS_War_Halt.NS_War_Halt");
	constexpr const TCHAR* Flies = TEXT("/Game/Effects/Systems/Skills/NS_War_Flies.NS_War_Flies");
	constexpr const TCHAR* Drags = TEXT("/Game/Effects/Systems/Skills/NS_War_Drags.NS_War_Drags");
	constexpr const TCHAR* Bash = TEXT("/Game/Effects/Systems/Skills/NS_War_Bash.NS_War_Bash");
	constexpr const TCHAR* Rammed = TEXT("/Game/Effects/Systems/Skills/NS_War_Rammed.NS_War_Rammed");
	constexpr const TCHAR* Ploughs = TEXT("/Game/Effects/Systems/Skills/NS_War_Ploughs.NS_War_Ploughs");
	constexpr const TCHAR* Heaped = TEXT("/Game/Effects/Systems/Skills/NS_War_Heaped.NS_War_Heaped");
	constexpr const TCHAR* Beat = TEXT("/Game/Effects/Systems/Skills/NS_War_Beat.NS_War_Beat");
	constexpr const TCHAR* Stop = TEXT("/Game/Effects/Systems/Skills/NS_War_Stop.NS_War_Stop");
	constexpr const TCHAR* Burst = TEXT("/Game/Effects/Systems/Skills/NS_War_Burst.NS_War_Burst");
	constexpr const TCHAR* Flung = TEXT("/Game/Effects/Systems/Skills/NS_War_Flung.NS_War_Flung");
	constexpr const TCHAR* Shed = TEXT("/Game/Effects/Systems/Skills/NS_War_Shed.NS_War_Shed");
	constexpr const TCHAR* Splinters = TEXT("/Game/Effects/Systems/Skills/NS_War_Splinters.NS_War_Splinters");
	constexpr const TCHAR* Grit = TEXT("/Game/Effects/Systems/Skills/NS_War_Grit.NS_War_Grit");
	constexpr const TCHAR* Slam = TEXT("/Game/Effects/Systems/Skills/NS_War_Slam.NS_War_Slam");

	// HOW LARGE EACH IS AT SCALE ONE: what it is built with in that script.
	constexpr float BodyCm = 180.0f;
	constexpr float ThrustLengthCm = 300.0f;
	constexpr float StormLengthCm = 300.0f;
	constexpr float TrailLengthCm = 400.0f;
	constexpr float GivesLengthCm = 400.0f;
	constexpr float SweepRadiusCm = 250.0f;
	constexpr float BurstRadiusCm = 250.0f;
	constexpr float JumpRadiusCm = 500.0f;
	constexpr float PullRadiusCm = 500.0f;
	constexpr float WaveRadiusCm = 1500.0f;
	constexpr float BeatRadiusCm = 1000.0f;
	constexpr float ShedRadiusCm = 600.0f;
	constexpr float AheadLengthCm = 600.0f;
	constexpr float HoldsRadiusCm = 800.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// THE SWORD, a trained hand. Its basic attack is seen several times a second: ONE BAND ALONG THE BLADE'S PATH and grey flecks off it,
		// WHICH ARE NO ROW HERE: the band goes by the clip's time and begins before the blow lands, so the player's own component shows both
		// (`CataclysmSwingBand.h`). Until 2026-12-31 its `Way` was `NS_War_Cut`, played at the blow. What it meets, white sparks and blood, is below.
		{TEXT("War_Sword_Basic"), EMoment::Hit, Bites, ESize::Body, BodyCm, StruckAtOnce},
		// WHERE THE BLADE MEETS THE BODY: a bundle of slivers along the blade's way, between the body and the camera so that no body hides it,
		// and as large on the screen whatever it struck. The sides of both rows change places for a cut from the left (`DrawItsOwnEffects`).
		{TEXT("War_Sword_Basic"), EMoment::Hit, Struck, ESize::Body, BodyCm, StruckAtOnce, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/false,
		 /*bBeforeTheBody=*/true},

		// Combat Stance: the blade is slapped on the small shield, and at each attack sparks jump from its rim. THOSE ARE SPAWNED IN `CataclysmWarLooks.cpp`,
		// because only that knows where the rim is: on the small shield, or on the one that is in the hand already.
		{TEXT("War_Sword_Support"), EMoment::AllRound, SweepRound, ESize::Radius, SweepRadiusCm, 2},

		// Rending Strike: right through, and torn free again. The plates that hang and the cut are models.
		{TEXT("War_Sword_Heavy"), EMoment::Way, Thrust, ESize::Length, ThrustLengthCm, 2},
		{TEXT("War_Sword_Heavy"), EMoment::Hit, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Sword_Heavy"), EMoment::LineAhead, Splinters, ESize::Length, AheadLengthCm, 4},
		{TEXT("War_Sword_Heavy"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},

		// Bladestorm: one torn wheel of steel for each turn.
		{TEXT("War_Sword_Ultimate"), EMoment::Way, Storm, ESize::Length, StormLengthCm, 3},
		{TEXT("War_Sword_Ultimate"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Sword_Ultimate"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
		{TEXT("War_Sword_Ultimate"), EMoment::Flight, Flies, ESize::Body, BodyCm, 12},

		// Lunge: a trail of dust, and a thrust that stops dead.
		{TEXT("War_Sword_Movement"), EMoment::Way, Trail, ESize::Length, TrailLengthCm, 2},
		{TEXT("War_Sword_Movement"), EMoment::Hit, Halt, ESize::Body, BodyCm, StruckAtOnce},

		// Skirmish: the sword that flies and the one that sticks are models; the foot that drags leaves a groove.
		{TEXT("War_Sword_Special"), EMoment::Flight, Flies, ESize::Body, BodyCm, 12},
		{TEXT("War_Sword_Special"), EMoment::Hit, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Sword_Special"), EMoment::Wound, Drops, ESize::Body, BodyCm, StruckAtOnce, WhileItBleeds},
		{TEXT("War_Sword_Special"), EMoment::Wound, Drags, ESize::Body, BodyCm, StruckAtOnce, WhileItIsSlowed},

		// THE SHIELD. Braced Guard: each blow stops dead, and the next hit lets go what they left.
		{TEXT("War_Shield_Support"), EMoment::Blocked, Stop, ESize::Body, BodyCm, 6},
		{TEXT("War_Shield_Support"), EMoment::Spent, Burst, ESize::Body, BodyCm, StruckAtOnce},

		// Fortress: the ring of shields is a model; each blow stops dead and goes back as scraps.
		{TEXT("War_Shield_Ultimate"), EMoment::While, Rammed, ESize::Body, BodyCm, 2},
		{TEXT("War_Shield_Ultimate"), EMoment::Blocked, Stop, ESize::Body, BodyCm, 6},
		{TEXT("War_Shield_Ultimate"), EMoment::Blocked, Flung, ESize::Body, BodyCm, 6},
		{TEXT("War_Shield_Ultimate"), EMoment::AllRound, Shed, ESize::Radius, ShedRadiusCm, 2},

		// Shield Bash: the rim under the chin. Thrown, the shield draws a streak.
		{TEXT("War_Shield_Heavy"), EMoment::LineAhead, Grit, ESize::Length, AheadLengthCm, 2},
		{TEXT("War_Shield_Heavy"), EMoment::Flight, Flies, ESize::Body, BodyCm, 4},
		{TEXT("War_Shield_Heavy"), EMoment::Hit, Bash, ESize::Body, BodyCm, StruckAtOnce},

		// Shield Charge: earth sprays from under the edge as long as it runs, and the heap bursts over each enemy and at the end. The heap is a model.
		{TEXT("War_Shield_Movement"), EMoment::Carried, Ploughs, ESize::Body, BodyCm, 2},
		{TEXT("War_Shield_Movement"), EMoment::Hit, Heaped, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Shield_Movement"), EMoment::Arrive, Heaped, ESize::Body, BodyCm, 2},

		// Shield Wall: the edge is rammed into the floor. The wall itself is `FCataclysmMinionBodies::ShieldWall`.
		{TEXT("War_Shield_Special"), EMoment::While, Rammed, ESize::Body, BodyCm, 2},
		{TEXT("War_Shield_Special"), EMoment::AllRound, Jump, ESize::Radius, JumpRadiusCm, 2},

		// BLOOD AND IRON: two stamps, and then the floor jumps out to its whole reach.
		{TEXT("War_All_Aura"), EMoment::Cast, Jump, ESize::Radius, JumpRadiusCm, 2},
		{TEXT("War_All_Aura"), EMoment::While, Beat, ESize::Radius, BeatRadiusCm, StruckAtOnce},
		{TEXT("War_All_Aura"), EMoment::Hit, Slam, ESize::Body, BodyCm, 3},

		// WHAT ANY TRAP OR GADGET SHOWS ITSELF, whatever War skill it holds.
		{TEXT("War_Device"), EMoment::DeviceStrikes, DeviceStrike, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_Device"), EMoment::DeviceFlares, DeviceFlare, ESize::Body, BodyCm, 6},
		{TEXT("War_Device"), EMoment::DevicePulls, DevicePull, ESize::Radius, PullRadiusCm, 6},
		{TEXT("War_Device"), EMoment::DeviceWave, DeviceWave, ESize::Radius, WaveRadiusCm, 4},
		{TEXT("War_Device"), EMoment::DeviceBursts, DeviceBurst, ESize::Radius, BurstRadiusCm, 6},
		{TEXT("War_Device"), EMoment::DeviceGives, DeviceGives, ESize::Length, GivesLengthCm, 4},
		{TEXT("War_Device"), EMoment::DeviceGiven, DeviceGiven, ESize::Body, BodyCm, 3},
		{TEXT("War_Device"), EMoment::DeviceHolds, DeviceHolds, ESize::Radius, HoldsRadiusCm, 12},
		{TEXT("War_AnyStrike"), EMoment::HalfRound, SweepHalf, ESize::Radius, SweepRadiusCm, 6},
		{TEXT("War_AnyStrike"), EMoment::AllRound, SweepRound, ESize::Radius, SweepRadiusCm, 6},

		// WHAT FOLLOWS A BLOW WITHOUT A SKILL OF ITS OWN: a second glint of steel, a cut that tears open where no blade is, and a charge of powder.
		{TEXT("War_AnyStrike"), EMoment::StruckAgain, Nick, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_AnyStrike"), EMoment::Phantom, Torn, ESize::Body, BodyCm, StruckAtOnce},
		{TEXT("War_AnyStrike"), EMoment::Blast, DeviceBurst, ESize::Radius, BurstRadiusCm, 6},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::War()
{
	return CataclysmSkillVisualsWarFile::Rows;
}
