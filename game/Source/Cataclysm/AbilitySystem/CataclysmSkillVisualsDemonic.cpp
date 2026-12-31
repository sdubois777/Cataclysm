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
	// The Axe's and the Fist's, 2026-12-23.
	constexpr const TCHAR* DemonicChop = TEXT("/Game/Effects/Systems/Skills/NS_Chop_Demonic.NS_Chop_Demonic");
	constexpr const TCHAR* DemonicButcher = TEXT("/Game/Effects/Systems/Skills/NS_Butcher_Demonic.NS_Butcher_Demonic");
	constexpr const TCHAR* DemonicWhirl = TEXT("/Game/Effects/Systems/Skills/NS_Whirl_Demonic.NS_Whirl_Demonic");
	constexpr const TCHAR* DemonicRack = TEXT("/Game/Effects/Systems/Skills/NS_Rack_Demonic.NS_Rack_Demonic");
	constexpr const TCHAR* DemonicBite = TEXT("/Game/Effects/Systems/Skills/NS_Bite_Demonic.NS_Bite_Demonic");
	constexpr const TCHAR* DemonicCord = TEXT("/Game/Effects/Systems/Skills/NS_Cord_Demonic.NS_Cord_Demonic");
	constexpr const TCHAR* DemonicSkid = TEXT("/Game/Effects/Systems/Skills/NS_Skid_Demonic.NS_Skid_Demonic");
	constexpr const TCHAR* DemonicLodged = TEXT("/Game/Effects/Systems/Skills/NS_Lodged_Demonic.NS_Lodged_Demonic");
	constexpr const TCHAR* DemonicSkewered = TEXT("/Game/Effects/Systems/Skills/NS_Skewered_Demonic.NS_Skewered_Demonic");
	constexpr const TCHAR* DemonicKillCut = TEXT("/Game/Effects/Systems/Skills/NS_KillCut_Demonic.NS_KillCut_Demonic");
	constexpr const TCHAR* DemonicKnuckle = TEXT("/Game/Effects/Systems/Skills/NS_Knuckle_Demonic.NS_Knuckle_Demonic");
	constexpr const TCHAR* DemonicCoal = TEXT("/Game/Effects/Systems/Skills/NS_Coal_Demonic.NS_Coal_Demonic");
	constexpr const TCHAR* DemonicHook = TEXT("/Game/Effects/Systems/Skills/NS_Hook_Demonic.NS_Hook_Demonic");
	constexpr const TCHAR* DemonicPyre = TEXT("/Game/Effects/Systems/Skills/NS_Pyre_Demonic.NS_Pyre_Demonic");
	constexpr const TCHAR* DemonicWedge = TEXT("/Game/Effects/Systems/Skills/NS_Wedge_Demonic.NS_Wedge_Demonic");
	constexpr const TCHAR* DemonicBlood = TEXT("/Game/Effects/Systems/Skills/NS_Blood_Demonic.NS_Blood_Demonic");
	constexpr const TCHAR* DemonicSplash = TEXT("/Game/Effects/Systems/Skills/NS_Splash_Demonic.NS_Splash_Demonic");
	constexpr const TCHAR* DemonicStreak = TEXT("/Game/Effects/Systems/Skills/NS_Streak_Demonic.NS_Streak_Demonic");
	constexpr const TCHAR* DemonicHeldFire = TEXT("/Game/Effects/Systems/Skills/NS_HeldFire_Demonic.NS_HeldFire_Demonic");
	constexpr const TCHAR* DemonicPrimed = TEXT("/Game/Effects/Systems/Skills/NS_Primed_Demonic.NS_Primed_Demonic");
	constexpr const TCHAR* DemonicComet = TEXT("/Game/Effects/Systems/Skills/NS_Comet_Demonic.NS_Comet_Demonic");
	// The Greatsword's and the Spear's, 2026-12-23.
	constexpr const TCHAR* DemonicSlant = TEXT("/Game/Effects/Systems/Skills/NS_Slant_Demonic.NS_Slant_Demonic");
	constexpr const TCHAR* DemonicHeft = TEXT("/Game/Effects/Systems/Skills/NS_Heft_Demonic.NS_Heft_Demonic");
	constexpr const TCHAR* DemonicReap = TEXT("/Game/Effects/Systems/Skills/NS_Reap_Demonic.NS_Reap_Demonic");
	constexpr const TCHAR* DemonicAnswer = TEXT("/Game/Effects/Systems/Skills/NS_Answer_Demonic.NS_Answer_Demonic");
	constexpr const TCHAR* DemonicBurden = TEXT("/Game/Effects/Systems/Skills/NS_Burden_Demonic.NS_Burden_Demonic");
	constexpr const TCHAR* DemonicTopple = TEXT("/Game/Effects/Systems/Skills/NS_Topple_Demonic.NS_Topple_Demonic");
	constexpr const TCHAR* DemonicToppleRound = TEXT("/Game/Effects/Systems/Skills/NS_ToppleRound_Demonic.NS_ToppleRound_Demonic");
	constexpr const TCHAR* DemonicBulwark = TEXT("/Game/Effects/Systems/Skills/NS_Bulwark_Demonic.NS_Bulwark_Demonic");
	constexpr const TCHAR* DemonicSmoulder = TEXT("/Game/Effects/Systems/Skills/NS_Smoulder_Demonic.NS_Smoulder_Demonic");
	constexpr const TCHAR* DemonicPillar = TEXT("/Game/Effects/Systems/Skills/NS_Pillar_Demonic.NS_Pillar_Demonic");
	constexpr const TCHAR* DemonicShatter = TEXT("/Game/Effects/Systems/Skills/NS_Shatter_Demonic.NS_Shatter_Demonic");
	constexpr const TCHAR* DemonicRooted = TEXT("/Game/Effects/Systems/Skills/NS_Rooted_Demonic.NS_Rooted_Demonic");
	constexpr const TCHAR* DemonicLeapTrail = TEXT("/Game/Effects/Systems/Skills/NS_LeapTrail_Demonic.NS_LeapTrail_Demonic");
	constexpr const TCHAR* DemonicCalledBack = TEXT("/Game/Effects/Systems/Skills/NS_CalledBack_Demonic.NS_CalledBack_Demonic");
	constexpr const TCHAR* DemonicThrust = TEXT("/Game/Effects/Systems/Skills/NS_Thrust_Demonic.NS_Thrust_Demonic");
	constexpr const TCHAR* DemonicPierce = TEXT("/Game/Effects/Systems/Skills/NS_Pierce_Demonic.NS_Pierce_Demonic");
	constexpr const TCHAR* DemonicLance = TEXT("/Game/Effects/Systems/Skills/NS_Lance_Demonic.NS_Lance_Demonic");
	constexpr const TCHAR* DemonicSkewer = TEXT("/Game/Effects/Systems/Skills/NS_Skewer_Demonic.NS_Skewer_Demonic");
	constexpr const TCHAR* DemonicBar = TEXT("/Game/Effects/Systems/Skills/NS_Bar_Demonic.NS_Bar_Demonic");
	constexpr const TCHAR* DemonicSpearhead = TEXT("/Game/Effects/Systems/Skills/NS_Spearhead_Demonic.NS_Spearhead_Demonic");
	constexpr const TCHAR* DemonicThicket = TEXT("/Game/Effects/Systems/Skills/NS_Thicket_Demonic.NS_Thicket_Demonic");
	constexpr const TCHAR* DemonicThicketLine = TEXT("/Game/Effects/Systems/Skills/NS_ThicketLine_Demonic.NS_ThicketLine_Demonic");
	constexpr const TCHAR* DemonicMadness = TEXT("/Game/Effects/Systems/Skills/NS_Madness_Demonic.NS_Madness_Demonic");
	constexpr const TCHAR* DemonicFence = TEXT("/Game/Effects/Systems/Skills/NS_Fence_Demonic.NS_Fence_Demonic");
	constexpr const TCHAR* DemonicAshes = TEXT("/Game/Effects/Systems/Skills/NS_Ashes_Demonic.NS_Ashes_Demonic");
	constexpr const TCHAR* DemonicTaken = TEXT("/Game/Effects/Systems/Skills/NS_Taken_Demonic.NS_Taken_Demonic");
	constexpr const TCHAR* DemonicLeap = TEXT("/Game/Effects/Systems/Skills/NS_Leap_Demonic.NS_Leap_Demonic");
	constexpr const TCHAR* DemonicQuench = TEXT("/Game/Effects/Systems/Skills/NS_Quench_Demonic.NS_Quench_Demonic");
	constexpr const TCHAR* DemonicExtinguish = TEXT("/Game/Effects/Systems/Skills/NS_Extinguish_Demonic.NS_Extinguish_Demonic");
	constexpr const TCHAR* DemonicWhiten = TEXT("/Game/Effects/Systems/Skills/NS_Whiten_Demonic.NS_Whiten_Demonic");
	constexpr const TCHAR* DemonicWhiteout = TEXT("/Game/Effects/Systems/Skills/NS_Whiteout_Demonic.NS_Whiteout_Demonic");
	constexpr const TCHAR* DemonicDart = TEXT("/Game/Effects/Systems/Skills/NS_Dart_Demonic.NS_Dart_Demonic");
	constexpr const TCHAR* DemonicInrush = TEXT("/Game/Effects/Systems/Skills/NS_Inrush_Demonic.NS_Inrush_Demonic");
	constexpr const TCHAR* DemonicFuse = TEXT("/Game/Effects/Systems/Skills/NS_Fuse_Demonic.NS_Fuse_Demonic");
	constexpr const TCHAR* DemonicKindle = TEXT("/Game/Effects/Systems/Skills/NS_Kindle_Demonic.NS_Kindle_Demonic");
	constexpr const TCHAR* DemonicConeBurst = TEXT("/Game/Effects/Systems/Skills/NS_ConeBurst_Demonic.NS_ConeBurst_Demonic");
	constexpr const TCHAR* DemonicCoalBall = TEXT("/Game/Effects/Systems/Skills/NS_CoalBall_Demonic.NS_CoalBall_Demonic");
	constexpr const TCHAR* DemonicPuff = TEXT("/Game/Effects/Systems/Skills/NS_Puff_Demonic.NS_Puff_Demonic");
	constexpr const TCHAR* DemonicHellBite = TEXT("/Game/Effects/Systems/Skills/NS_HellBite_Demonic.NS_HellBite_Demonic");
	constexpr const TCHAR* DemonicClaws = TEXT("/Game/Effects/Systems/Skills/NS_Claws_Demonic.NS_Claws_Demonic");
	constexpr const TCHAR* DemonicClawJump = TEXT("/Game/Effects/Systems/Skills/NS_ClawJump_Demonic.NS_ClawJump_Demonic");
	constexpr const TCHAR* DemonicCinders = TEXT("/Game/Effects/Systems/Skills/NS_Cinders_Demonic.NS_Cinders_Demonic");
	constexpr const TCHAR* DemonicHellLance = TEXT("/Game/Effects/Systems/Skills/NS_HellLance_Demonic.NS_HellLance_Demonic");
	constexpr const TCHAR* DemonicObeys = TEXT("/Game/Effects/Systems/Skills/NS_Obeys_Demonic.NS_Obeys_Demonic");
	constexpr const TCHAR* DemonicChains = TEXT("/Game/Effects/Systems/Skills/NS_Chains_Demonic.NS_Chains_Demonic");
	constexpr const TCHAR* DemonicThrall = TEXT("/Game/Effects/Systems/Skills/NS_Thrall_Demonic.NS_Thrall_Demonic");
	constexpr const TCHAR* DemonicHellPillar = TEXT("/Game/Effects/Systems/Skills/NS_HellPillar_Demonic.NS_HellPillar_Demonic");
	constexpr const TCHAR* DemonicTear = TEXT("/Game/Effects/Systems/Skills/NS_Tear_Demonic.NS_Tear_Demonic");
	constexpr const TCHAR* DemonicBundle = TEXT("/Game/Effects/Systems/Skills/NS_Bundle_Demonic.NS_Bundle_Demonic");
	constexpr const TCHAR* DemonicHellBurst = TEXT("/Game/Effects/Systems/Skills/NS_HellBurst_Demonic.NS_HellBurst_Demonic");
	constexpr const TCHAR* DemonicSpark = TEXT("/Game/Effects/Systems/Skills/NS_Spark_Demonic.NS_Spark_Demonic");
	constexpr const TCHAR* DemonicPrick = TEXT("/Game/Effects/Systems/Skills/NS_Prick_Demonic.NS_Prick_Demonic");
	constexpr const TCHAR* DemonicSign = TEXT("/Game/Effects/Systems/Skills/NS_Sign_Demonic.NS_Sign_Demonic");
	constexpr const TCHAR* DemonicHex = TEXT("/Game/Effects/Systems/Skills/NS_Hex_Demonic.NS_Hex_Demonic");
	constexpr const TCHAR* DemonicHexSpark = TEXT("/Game/Effects/Systems/Skills/NS_HexSpark_Demonic.NS_HexSpark_Demonic");
	constexpr const TCHAR* DemonicCrooked = TEXT("/Game/Effects/Systems/Skills/NS_Crooked_Demonic.NS_Crooked_Demonic");
	constexpr const TCHAR* DemonicBlackThread = TEXT("/Game/Effects/Systems/Skills/NS_BlackThread_Demonic.NS_BlackThread_Demonic");
	constexpr const TCHAR* DemonicThreadsPull = TEXT("/Game/Effects/Systems/Skills/NS_ThreadsPull_Demonic.NS_ThreadsPull_Demonic");
	constexpr const TCHAR* DemonicBrandFall = TEXT("/Game/Effects/Systems/Skills/NS_BrandFall_Demonic.NS_BrandFall_Demonic");
	constexpr const TCHAR* DemonicBranded = TEXT("/Game/Effects/Systems/Skills/NS_Branded_Demonic.NS_Branded_Demonic");
	constexpr const TCHAR* DemonicSmokeShape = TEXT("/Game/Effects/Systems/Skills/NS_SmokeShape_Demonic.NS_SmokeShape_Demonic");
	constexpr const TCHAR* DemonicDecoy = TEXT("/Game/Effects/Systems/Skills/NS_Decoy_Demonic.NS_Decoy_Demonic");
	constexpr const TCHAR* DemonicWhisper = TEXT("/Game/Effects/Systems/Skills/NS_Whisper_Demonic.NS_Whisper_Demonic");
	constexpr const TCHAR* DemonicCrack = TEXT("/Game/Effects/Systems/Skills/NS_Crack_Demonic.NS_Crack_Demonic");
	constexpr const TCHAR* DemonicLongLash = TEXT("/Game/Effects/Systems/Skills/NS_LongLash_Demonic.NS_LongLash_Demonic");
	constexpr const TCHAR* DemonicWelt = TEXT("/Game/Effects/Systems/Skills/NS_Welt_Demonic.NS_Welt_Demonic");
	constexpr const TCHAR* DemonicCoils = TEXT("/Game/Effects/Systems/Skills/NS_Coils_Demonic.NS_Coils_Demonic");
	constexpr const TCHAR* DemonicCoilSnap = TEXT("/Game/Effects/Systems/Skills/NS_CoilSnap_Demonic.NS_CoilSnap_Demonic");
	constexpr const TCHAR* DemonicCoilCatch = TEXT("/Game/Effects/Systems/Skills/NS_CoilCatch_Demonic.NS_CoilCatch_Demonic");
	constexpr const TCHAR* DemonicHaulCord = TEXT("/Game/Effects/Systems/Skills/NS_HaulCord_Demonic.NS_HaulCord_Demonic");
	constexpr const TCHAR* DemonicHeap = TEXT("/Game/Effects/Systems/Skills/NS_Heap_Demonic.NS_Heap_Demonic");
	constexpr const TCHAR* DemonicReelLine = TEXT("/Game/Effects/Systems/Skills/NS_ReelLine_Demonic.NS_ReelLine_Demonic");
	constexpr const TCHAR* DemonicTether = TEXT("/Game/Effects/Systems/Skills/NS_Tether_Demonic.NS_Tether_Demonic");
	constexpr const TCHAR* DemonicLashTip = TEXT("/Game/Effects/Systems/Skills/NS_LashTip_Demonic.NS_LashTip_Demonic");
	constexpr const TCHAR* DemonicHellRing = TEXT("/Game/Effects/Systems/Skills/NS_HellRing_Demonic.NS_HellRing_Demonic");
	constexpr const TCHAR* DemonicInside = TEXT("/Game/Effects/Systems/Skills/NS_Inside_Demonic.NS_Inside_Demonic");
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
	/** The Axe's and the Fist's. */
	constexpr float ChopLengthCm = 180.0f;
	constexpr float CordLengthCm = 1000.0f;
	constexpr float KillCutRadiusCm = 100.0f;
	constexpr float SkeweredRadiusCm = 150.0f;
	constexpr float HookLengthCm = 250.0f;
	constexpr float PyreRadiusCm = 400.0f;
	constexpr float WedgeHalfWidthCm = 90.0f;
	constexpr float SplashRadiusCm = 300.0f;
	/** The Greatsword's and the Spear's. */
	/** The basic attack's own reach (`ItemBases.csv`, Radius=2.7): its arc is made for it and drawn at it. */
	constexpr float SlantReachCm = 270.0f;
	constexpr float ReapLengthCm = 450.0f;
	constexpr float AnswerLengthCm = 200.0f;
	constexpr float ToppleCm = 900.0f;
	constexpr float BuriedRadiusCm = 400.0f;
	constexpr float ThrustLengthCm = 330.0f;
	constexpr float PierceLengthCm = 400.0f;
	constexpr float ThicketRadiusCm = 1200.0f;
	constexpr float ThicketLengthCm = 1000.0f;
	/** The Sword's and the Staff's. */
	constexpr float FenceLengthCm = 180.0f;
	constexpr float QuenchLengthCm = 300.0f;
	constexpr float InrushRadiusCm = 300.0f;
	constexpr float ConeBurstLengthCm = 600.0f;
	constexpr float HellPillarRadiusCm = 300.0f;
	/** The imp's body, which stands 90 cm high. */
	constexpr float ImpBodyCm = 90.0f;
	/** The Wand's, the Whip's and the aura's. */
	constexpr float CrackLengthCm = 300.0f;
	constexpr float LashLengthCm = 500.0f;
	constexpr float AuraRadiusCm = 400.0f;
	/** From the middle of the player's body to its feet: Foul Wake's figure is as high as the player, whatever a minion's own body is. */
	constexpr float FigureHalfCm = 96.0f;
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
		{TEXT("Demonic_Dagger_Support"), EMoment::AsItLands, DemonicFlare, ESize::Body, GlowBodyCm, 2},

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
		// AND AN ENEMY THAT ANY DEMONIC SKILL HAS DRIVEN MAD: red smoke out of its eyes, for as long as it is.
		{TEXT("Demonic_AnyStrike"), EMoment::Mad, DemonicMadness, ESize::Body, GlowBodyCm, StruckAtOnce},
		// AND FIRE THAT ANY DEMONIC SKILL SENDS ON from one enemy to the next: a bow of flame through the air.
		{TEXT("Demonic_AnyStrike"), EMoment::FireLeaps, DemonicLeap, ESize::Length, WayLengthCm, StruckAtOnce},

		// Burning Wrath: flames break out of the axe and the shoulders, larger for every enemy that burned near the user.
		{TEXT("Demonic_Greataxe_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greataxe_Support"), EMoment::Weapon, DemonicBlaze, ESize::Body, GlowBodyCm, 6},
		{TEXT("Demonic_Greataxe_Support"), EMoment::Shoulders, DemonicBlaze, ESize::Body, GlowBodyCm, 6},

		// THE AXE, 2026-12-23. Its basic attack: a short, thick arc and sparks that fall to the floor.
		{TEXT("Demonic_Axe_Basic"), EMoment::Way, DemonicChop, ESize::Length, ChopLengthCm, 2},
		{TEXT("Demonic_Axe_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Butcher's Heat: dark red heat off the axe and the arms, higher and brighter with every kill. ITS SKILL ENCHANTMENT'S burning cut lies
		// where an enemy fell, and runs into the user who walks over it.
		{TEXT("Demonic_Axe_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Axe_Support"), EMoment::Weapon, DemonicButcher, ESize::Body, GlowBodyCm, 6},
		{TEXT("Demonic_Axe_Support"), EMoment::Shoulders, DemonicButcher, ESize::Body, GlowBodyCm, 6},
		{TEXT("Demonic_Axe_Support"), EMoment::LeftBehind, DemonicKillCut, ESize::Radius, KillCutRadiusCm, 8},
		{TEXT("Demonic_Axe_Support"), EMoment::Step, DemonicStreak, ESize::Length, WayLengthCm, 3},

		// Carom: the axe spins from one enemy to the next, and each blow is brighter than the last.
		{TEXT("Demonic_Axe_Heavy"), EMoment::Flight, DemonicWhirl, ESize::Body, FlightBodyCm, 18},
		{TEXT("Demonic_Axe_Heavy"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},

		// Butcher's Bill: a short tail of flame on each axe and no more, because thirty are thrown in eight seconds.
		{TEXT("Demonic_Axe_Ultimate"), EMoment::Flight, DemonicRack, ESize::Body, FlightBodyCm, 30},
		{TEXT("Demonic_Axe_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Emberhaul: the burning cord to where the axe bit, and the feet that are dragged there. INTO A WALL OR THE FLOOR, its skill enchantment:
		// splinters of stone and no wound.
		{TEXT("Demonic_Axe_Movement"), EMoment::Leave, DemonicCord, ESize::Length, CordLengthCm, 2},
		{TEXT("Demonic_Axe_Movement"), EMoment::Carried, DemonicSkid, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Axe_Movement"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Axe_Movement"), EMoment::AtAPlace, DemonicThump, ESize::Body, NickBodyCm, 2},

		// Harrower: the axe stays in the enemy and burns there, and a streak of fire goes with it into the next.
		{TEXT("Demonic_Axe_Special"), EMoment::Flight, DemonicWhirl, ESize::Body, FlightBodyCm, 12},
		{TEXT("Demonic_Axe_Special"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Axe_Special"), EMoment::Buried, DemonicLodged, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Axe_Special"), EMoment::TornFree, DemonicStreak, ESize::Length, WayLengthCm, 4},

		// THE FIST, 2026-12-23. NO ARC for its basic attack, as the approved page says: a small, hard flash at the knuckles.
		{TEXT("Demonic_Fist_Basic"), EMoment::Hit, DemonicKnuckle, ESize::Body, NickBodyCm, StruckAtOnce},

		// Martyr's Ember: a coal in the chest, as bright as the store is full, and every blow that spends from it lets fire out. ITS SKILL
		// ENCHANTMENT: a tongue of fire from the one struck to the enemy nearest it.
		{TEXT("Demonic_Fist_Support"), EMoment::While, DemonicCoal, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Fist_Support"), EMoment::Spent, DemonicGash, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Fist_Support"), EMoment::Step, DemonicStreak, ESize::Length, WayLengthCm, 4},

		// Searing Hook: half a circle of fire, thicker and hotter the more health is missing. THE STREAK is the skill enchantment that carries the
		// user to whoever struck last.
		{TEXT("Demonic_Fist_Heavy"), EMoment::Way, DemonicHook, ESize::Length, HookLengthCm, 2},
		{TEXT("Demonic_Fist_Heavy"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Fist_Heavy"), EMoment::Step, DemonicStreak, ESize::Length, WayLengthCm, 2},

		// Living Pyre: flames out of the whole body and to the edge of its circle, higher with every hit taken.
		{TEXT("Demonic_Fist_Ultimate"), EMoment::While, DemonicPyre, ESize::Radius, PyreRadiusCm, 3},

		// Cinder Rush: a wedge of fire before the shoulder. SENT AHEAD, its skill enchantment: the wedge alone.
		{TEXT("Demonic_Fist_Movement"), EMoment::Carried, DemonicWedge, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Fist_Movement"), EMoment::Flight, DemonicWedge, ESize::Radius, WedgeHalfWidthCm, 3},
		{TEXT("Demonic_Fist_Movement"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},

		// Blood Pyre: dark blood that burns as it flies, and splashes. The tall fire that stands there is `ACataclysmGroundLook`'s. SIX, because a
		// skill enchantment makes it splash three times more.
		{TEXT("Demonic_Fist_Special"), EMoment::Flight, DemonicBlood, ESize::Body, FlightBodyCm, 4},
		{TEXT("Demonic_Fist_Special"), EMoment::Arrive, DemonicSplash, ESize::Radius, SplashRadiusCm, 6},
		{TEXT("Demonic_Fist_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// THE GREATSWORD, 2026-12-23. Its basic attack: the longest and thinnest arc of all, and hardly a spark. BY ITS REACH and not by the way to
		// the one enemy it strikes (2026-12-30): against an enemy at arm's length the arc was half as large as the attack.
		{TEXT("Demonic_Greatsword_Basic"), EMoment::Way, DemonicSlant, ESize::Radius, SlantReachCm, 2},
		{TEXT("Demonic_Greatsword_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Unbroken: plates of stone on the legs (`ACataclysmSkillModel`), and what is left of them bursts at the end. Its skill enchantment: a burning
		// way through the air, and the floor breaks where it plants the user.
		{TEXT("Demonic_Greatsword_Support"), EMoment::Finish, DemonicShatter, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greatsword_Support"), EMoment::While, DemonicRooted, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greatsword_Support"), EMoment::Step, DemonicLeapTrail, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Greatsword_Support"), EMoment::Ground, DemonicThump, ESize::Body, NickBodyCm, 2},

		// Backswing: hot on the blade while it is held, and an arc as strong as that was long. Its skill enchantment: whoever strikes is cut for it.
		{TEXT("Demonic_Greatsword_Heavy"), EMoment::Weapon, DemonicHeft, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greatsword_Heavy"), EMoment::Way, DemonicReap, ESize::Length, ReapLengthCm, 2},
		{TEXT("Demonic_Greatsword_Heavy"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Greatsword_Heavy"), EMoment::Answers, DemonicAnswer, ESize::Length, AnswerLengthCm, 4},

		// The Whole Weight: fire climbs from the raised sword and comes down as half a circle, or with its skill enchantment as a whole one.
		{TEXT("Demonic_Greatsword_Ultimate"), EMoment::Weapon, DemonicBurden, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greatsword_Ultimate"), EMoment::Way, DemonicTopple, ESize::Length, ToppleCm, 2},
		{TEXT("Demonic_Greatsword_Ultimate"), EMoment::AllRound, DemonicToppleRound, ESize::Radius, ToppleCm, 2},
		{TEXT("Demonic_Greatsword_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Inexorable: a wall of fire curved before the body, brighter with every metre.
		{TEXT("Demonic_Greatsword_Movement"), EMoment::Carried, DemonicBulwark, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greatsword_Movement"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},

		// Buried Fire: the standing sword among cracks that brighten, and the column as it is torn out. Its skill enchantment: it flies back burning.
		{TEXT("Demonic_Greatsword_Special"), EMoment::Open, DemonicSmoulder, ESize::Radius, BuriedRadiusCm, 2},
		{TEXT("Demonic_Greatsword_Special"), EMoment::Arrive, DemonicPillar, ESize::Radius, BuriedRadiusCm, 2},
		{TEXT("Demonic_Greatsword_Special"), EMoment::Way, DemonicCalledBack, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Greatsword_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// THE SPEAR, 2026-12-23. Its basic attack: one thin straight streak, and one spark at its end.
		{TEXT("Demonic_Spear_Basic"), EMoment::Way, DemonicThrust, ESize::Length, ThrustLengthCm, 2},
		{TEXT("Demonic_Spear_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Impale: the spear stays in the enemy (`ACataclysmSkillModel`) with fire on its shaft. Its skill enchantment: torn out of one already nailed.
		{TEXT("Demonic_Spear_Heavy"), EMoment::Way, DemonicPierce, ESize::Length, PierceLengthCm, 2},
		{TEXT("Demonic_Spear_Heavy"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Spear_Heavy"), EMoment::Pinned, DemonicLodged, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Spear_Heavy"), EMoment::Rupture, DemonicRupture, ESize::Radius, RuptureRadiusCm, 2},

		// Nail Down: fire off the level spear as it runs, a long streak where it ran, and the enemy nailed into cracked ground.
		{TEXT("Demonic_Spear_Movement"), EMoment::Carried, DemonicLance, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Spear_Movement"), EMoment::Way, DemonicPierce, ESize::Length, PierceLengthCm, 2},
		{TEXT("Demonic_Spear_Movement"), EMoment::Arrive, DemonicThump, ESize::Body, NickBodyCm, 2},
		{TEXT("Demonic_Spear_Movement"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Spear_Movement"), EMoment::Pinned, DemonicLodged, ESize::Body, NickBodyCm, StruckAtOnce},

		// Skewer: a burning spear through all of them, and one bar that holds the line. Its skill enchantments: it stands in its own patch of fire,
		// and its tail grows with each one it runs through.
		{TEXT("Demonic_Spear_Special"), EMoment::Flight, DemonicSkewer, ESize::Body, FlightBodyCm, 6},
		{TEXT("Demonic_Spear_Special"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Spear_Special"), EMoment::HeldLine, DemonicBar, ESize::Length, WayLengthCm, 4},
		{TEXT("Demonic_Spear_Special"), EMoment::LeftBehind, DemonicSkewered, ESize::Radius, SkeweredRadiusCm, 4},

		// Held Fast: over each one that is nailed a small burning spearhead gathers and strikes down, once a second.
		{TEXT("Demonic_Spear_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Spear_Support"), EMoment::Pinned, DemonicSpearhead, ESize::Body, NickBodyCm, StruckAtOnce},

		// Thicket: spears out of the ground everywhere, or as a wall with its skill enchantment, and dust and fire at the foot of each as it breaks out.
		{TEXT("Demonic_Spear_Ultimate"), EMoment::Ground, DemonicThicket, ESize::Radius, ThicketRadiusCm, 2},
		{TEXT("Demonic_Spear_Ultimate"), EMoment::LineAhead, DemonicThicketLine, ESize::Length, ThicketLengthCm, 2},
		{TEXT("Demonic_Spear_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// THE SWORD, 2026-12-23. Its basic attack: a narrow bright arc and a few sparks.
		{TEXT("Demonic_Sword_Basic"), EMoment::Way, DemonicFence, ESize::Length, FenceLengthCm, 2},
		{TEXT("Demonic_Sword_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Ashen Edge: the blade is ash with glowing edges (`FCataclysmSkillBodies::HeatWeapon`) and crumbles. ITS SKILL ENCHANTMENT: the third hit pulls
		// the enemy's fire into it.
		{TEXT("Demonic_Sword_Support"), EMoment::Weapon, DemonicAshes, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Sword_Support"), EMoment::FireTaken, DemonicTaken, ESize::Body, GlowBodyCm, 4},

		// Quench: the flames go off the enemies toward the blade with steam, and the arc burns anew.
		{TEXT("Demonic_Sword_Heavy"), EMoment::Way, DemonicQuench, ESize::Length, QuenchLengthCm, 2},
		{TEXT("Demonic_Sword_Heavy"), EMoment::FireTaken, DemonicTaken, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Heavy"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},

		// Extinction: each fire goes dark on its own enemy for a tenth of a second and bursts white. ALL OF THEM IN ONE, its skill enchantment: they fly
		// there, and one large burst follows.
		{TEXT("Demonic_Sword_Ultimate"), EMoment::FireTaken, DemonicExtinguish, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Ultimate"), EMoment::Hit, DemonicWhiten, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Ultimate"), EMoment::Spent, DemonicWhiteout, ESize::Body, GlowBodyCm, 2},

		// Flashpoint: a streak of sparks, and the enemy's flames are sucked in and burst round both. ITS SKILL ENCHANTMENT: the fire of the one it
		// killed flies into the sword.
		{TEXT("Demonic_Sword_Movement"), EMoment::Way, DemonicDart, ESize::Length, WayLengthCm, 4},
		{TEXT("Demonic_Sword_Movement"), EMoment::Arrive, DemonicInrush, ESize::Radius, InrushRadiusCm, 4},
		{TEXT("Demonic_Sword_Movement"), EMoment::Hit, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Movement"), EMoment::Eaten, DemonicTaken, ESize::Body, GlowBodyCm, 2},

		// Touch Off: a spark runs over the ground to every fire, and each bursts there. ITS SKILL ENCHANTMENT: as a cone away from the user.
		{TEXT("Demonic_Sword_Special"), EMoment::FireLeaps, DemonicFuse, ESize::Length, WayLengthCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Special"), EMoment::Rupture, DemonicKindle, ESize::Radius, RuptureRadiusCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Special"), EMoment::LineAhead, DemonicConeBurst, ESize::Length, ConeBurstLengthCm, StruckAtOnce},
		{TEXT("Demonic_Sword_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// THE STAFF, 2026-12-23, in darker and redder fire with black smoke, as curses and summons burn. Its basic attack: a slow, closed ball that goes
		// out with a soft puff, on the enemy it struck or where its way ended.
		{TEXT("Demonic_Staff_Basic"), EMoment::Flight, DemonicCoalBall, ESize::Body, FlightBodyCm, 8},
		{TEXT("Demonic_Staff_Basic"), EMoment::Hit, DemonicPuff, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Staff_Basic"), EMoment::Arrive, DemonicPuff, ESize::Body, NickBodyCm, 4},

		// Quarry: three claw marks over the prey, which jump to the next as it dies. ITS SKILL ENCHANTMENT: the user's creatures go up in embers and
		// come out of them beside the prey.
		{TEXT("Demonic_Staff_Support"), EMoment::Cursed, DemonicClaws, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Staff_Support"), EMoment::TornFree, DemonicClawJump, ESize::Length, WayLengthCm, 4},
		// TWELVE CREATURES GO AND COME IN ONE FRAME WITH THE SAME EFFECT, which counts both.
		{TEXT("Demonic_Staff_Support"), EMoment::Leave, DemonicCinders, ESize::Body, GlowBodyCm, 2 * StruckAtOnce},
		{TEXT("Demonic_Staff_Support"), EMoment::Arrive, DemonicCinders, ESize::Body, GlowBodyCm, 2 * StruckAtOnce},

		// Compel: a thin straight lance, and a thread of the same fire from each creature that strikes by it. ITS SKILL ENCHANTMENTS: the lance bends on
		// to others; and it goes into a creature of the user's and out of that.
		{TEXT("Demonic_Staff_Heavy"), EMoment::Way, DemonicHellLance, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Staff_Heavy"), EMoment::Arrive, DemonicPuff, ESize::Body, NickBodyCm, 4},
		{TEXT("Demonic_Staff_Heavy"), EMoment::Hit, DemonicHellBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Staff_Heavy"), EMoment::Ordered, DemonicObeys, ESize::Length, WayLengthCm, StruckAtOnce},
		{TEXT("Demonic_Staff_Heavy"), EMoment::FireLeaps, DemonicHellLance, ESize::Length, WayLengthCm, 6},
		{TEXT("Demonic_Staff_Heavy"), EMoment::Step, DemonicHellLance, ESize::Length, WayLengthCm, 2},

		// Subjugate: chains whip round the enemy. If it is the user's from then on, they sink into its skin: dark while its old pack still takes it for
		// one of theirs, which is its skill enchantment, and glowing after that.
		{TEXT("Demonic_Staff_Ultimate"), EMoment::Hit, DemonicChains, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Staff_Ultimate"), EMoment::Commanded, DemonicThrall, ESize::Body, GlowBodyCm, StruckAtOnce},

		// Vesselstep: a column of hellfire at both ends. The ground that burns there is `ACataclysmGroundLook`'s.
		{TEXT("Demonic_Staff_Movement"), EMoment::Leave, DemonicHellPillar, ESize::Radius, HellPillarRadiusCm, 2},
		{TEXT("Demonic_Staff_Movement"), EMoment::Arrive, DemonicHellPillar, ESize::Radius, HellPillarRadiusCm, 2},
		{TEXT("Demonic_Staff_Movement"), EMoment::Hit, DemonicHellBite, ESize::Body, NickBodyCm, StruckAtOnce},

		// Summon Imp: a burning slit in the floor under the imp that climbs out. THROWN, its skill enchantment: it flies as a burning bundle and
		// bursts out of it, as wide as that strikes.
		{TEXT("Demonic_Staff_Special"), EMoment::Rises, DemonicTear, ESize::Body, ImpBodyCm, 4},
		{TEXT("Demonic_Staff_Special"), EMoment::Flight, DemonicBundle, ESize::Body, FlightBodyCm, 4},
		{TEXT("Demonic_Staff_Special"), EMoment::Arrive, DemonicHellBurst, ESize::Radius, RuptureRadiusCm, 4},
		{TEXT("Demonic_Staff_Special"), EMoment::Hit, DemonicHellBite, ESize::Body, NickBodyCm, StruckAtOnce},

		// THE WAND, 2026-12-23, in the darker and redder fire of a curse. Its basic attack: a thin fast spark and a small prick.
		{TEXT("Demonic_Wand_Basic"), EMoment::Flight, DemonicSpark, ESize::Body, FlightBodyCm, 8},
		{TEXT("Demonic_Wand_Basic"), EMoment::Hit, DemonicPrick, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Basic"), EMoment::Arrive, DemonicPrick, ESize::Body, NickBodyCm, 4},

		// Hex of Cinders: a sign drawn in the air, and burning letters that circle the enemy and close on it; what stays are glowing flakes. A burning one's
		// fire leaps to those near it. ITS SKILL ENCHANTMENT: at each tick a spark flies to each enemy the splash reaches.
		{TEXT("Demonic_Wand_Support"), EMoment::Cast, DemonicSign, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Wand_Support"), EMoment::Cursed, DemonicHex, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Support"), EMoment::FireLeaps, DemonicLeap, ESize::Length, WayLengthCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Support"), EMoment::Splashes, DemonicHexSpark, ESize::Length, WayLengthCm, StruckAtOnce},

		// Malefice: a thin, crooked bolt, whose trail draws the bend when it seeks, and black threads that carry the struck one's curses to others.
		{TEXT("Demonic_Wand_Heavy"), EMoment::Flight, DemonicCrooked, ESize::Body, FlightBodyCm, 12},
		{TEXT("Demonic_Wand_Heavy"), EMoment::Hit, DemonicHellBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Heavy"), EMoment::Arrive, DemonicPuff, ESize::Body, NickBodyCm, 4},
		{TEXT("Demonic_Wand_Heavy"), EMoment::HandedOn, DemonicBlackThread, ESize::Length, WayLengthCm, StruckAtOnce},

		// Anathema: a burning letter falls on each enemy and burns on over its head, whoever the curse goes on to as well; its eyes are `Mad`'s. ITS SKILL
		// ENCHANTMENT: black threads haul them all to one place.
		{TEXT("Demonic_Wand_Ultimate"), EMoment::Hit, DemonicBrandFall, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Ultimate"), EMoment::Wound, DemonicBranded, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Ultimate"), EMoment::Cursed, DemonicBranded, ESize::Body, GlowBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Ultimate"), EMoment::TornFree, DemonicBlackThread, ESize::Length, WayLengthCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Ultimate"), EMoment::Dragged, DemonicThreadsPull, ESize::Length, WayLengthCm, StruckAtOnce},

		// Foul Wake: a smoky shape of the user (`FCataclysmSkillBodies::FallsToAsh`) sinks into low, dirty flames, which are `ACataclysmGroundLook`'s. ITS
		// SKILL ENCHANTMENT: the shape stands, burns brighter and bursts as wide as that strikes.
		{TEXT("Demonic_Wand_Movement"), EMoment::Leave, DemonicSmokeShape, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Wand_Movement"), EMoment::Hit, DemonicPrick, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Wand_Movement"), EMoment::Stands, DemonicDecoy, ESize::Radius, FigureHalfCm, 3},
		{TEXT("Demonic_Wand_Movement"), EMoment::Rupture, DemonicHellBurst, ESize::Radius, RuptureRadiusCm, 3},

		// Whisper of Madness: a thread of red smoke to the enemy's ear; the smoke from its eyes is `Mad`'s. ITS SKILL ENCHANTMENT: it goes on from ear to ear.
		{TEXT("Demonic_Wand_Special"), EMoment::Cast, DemonicWhisper, ESize::Length, WayLengthCm, 4},
		{TEXT("Demonic_Wand_Special"), EMoment::HandedOn, DemonicWhisper, ESize::Length, WayLengthCm, 6},

		// THE WHIP, 2026-12-23: a burning lash. Its basic attack: a thin line that runs out along it and one small snap at its end.
		{TEXT("Demonic_Whip_Basic"), EMoment::Way, DemonicCrack, ESize::Length, CrackLengthCm, 3},
		{TEXT("Demonic_Whip_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Coil of Embers: two slow coils round the body, bright as they come and quiet afterwards, and one that snaps out at whom it throws away. ITS SKILL
		// ENCHANTMENT: one closes round a shot, which flies back.
		{TEXT("Demonic_Whip_Support"), EMoment::While, DemonicCoils, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Whip_Support"), EMoment::ThrownOut, DemonicCoilSnap, ESize::Length, WayLengthCm, StruckAtOnce},
		{TEXT("Demonic_Whip_Support"), EMoment::Caught, DemonicCoilCatch, ESize::Body, GlowBodyCm, 6},

		// Searing Lash: one long, bent line of fire with a bright snap at its end, and a glowing welt. ITS SKILL ENCHANTMENT: a second one behind the user.
		{TEXT("Demonic_Whip_Heavy"), EMoment::Way, DemonicLongLash, ESize::Length, LashLengthCm, 4},
		{TEXT("Demonic_Whip_Heavy"), EMoment::Hit, DemonicWelt, ESize::Body, NickBodyCm, StruckAtOnce},

		// The Gathering: a burning cord to each enemy it drags in, and the heap they lie in, as large as that is however far it reached. ITS SKILL
		// ENCHANTMENT: both at the aimed place.
		{TEXT("Demonic_Whip_Ultimate"), EMoment::Way, DemonicHeap, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Whip_Ultimate"), EMoment::Dragged, DemonicHaulCord, ESize::Length, CordLengthCm, StruckAtOnce},
		{TEXT("Demonic_Whip_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},

		// Reel: the whip bites into the ground far ahead, and its taut line gets shorter as the user is pulled along it. The same cord hauls whoever it
		// sweeps along, and the one enemy of its skill enchantment.
		{TEXT("Demonic_Whip_Movement"), EMoment::Leave, DemonicReelLine, ESize::Length, CordLengthCm, 2},
		{TEXT("Demonic_Whip_Movement"), EMoment::Carried, DemonicSkid, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Whip_Movement"), EMoment::Arrive, DemonicThump, ESize::Body, NickBodyCm, 3},
		{TEXT("Demonic_Whip_Movement"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Whip_Movement"), EMoment::Dragged, DemonicHaulCord, ESize::Length, CordLengthCm, StruckAtOnce},

		// Tether: the lash's tip flies there, and a burning chain hangs between the two for as long as it holds them (`FCataclysmLineBetween`).
		// TWENTY-FOUR CHAINS: with its enchantment a use binds four enemies with six, and four uses' may hold at once.
		{TEXT("Demonic_Whip_Special"), EMoment::Flight, DemonicLashTip, ESize::Body, FlightBodyCm, 4},
		{TEXT("Demonic_Whip_Special"), EMoment::Hit, DemonicWelt, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Whip_Special"), EMoment::Between, DemonicTether, ESize::Length, WayLengthCm, 24},

		// THE AURA, Conflagration: a ring of burnt ground as wide as it reaches, and small dark flames at the feet of whoever stands in it.
		{TEXT("Demonic_All_Aura"), EMoment::While, DemonicHellRing, ESize::Radius, AuraRadiusCm, 4},
		{TEXT("Demonic_All_Aura"), EMoment::Cursed, DemonicInside, ESize::Body, GlowBodyCm, StruckAtOnce, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/true},
		{TEXT("Demonic_All_Aura"), EMoment::FireLeaps, DemonicLeap, ESize::Length, WayLengthCm, StruckAtOnce},

		// THE LAST SEVEN SKILL ENCHANTMENTS of the Dagger, the Warhammer and the Greataxe that looked as the skill does without them, 2026-12-23:
		// a burning line to where the player points; flames off the body while each hit counts as from behind; feet dragged behind the thrown
		// axe; a low fire round one who holds Burning Wrath; a burning line for each step of Pyroclasm; fire where two thrown enemies meet;
		// and a trail through the air behind Crater's long leap.
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Step, DemonicStreak, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Support"), EMoment::Arrive, DemonicPrimed, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greataxe_Special"), EMoment::Carried, DemonicSkid, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greataxe_Support"), EMoment::HeldOn, DemonicHeldFire, ESize::Body, GlowBodyCm, 2, /*KeptByTag=*/nullptr, /*bOnTheFloor=*/true},
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Step, DemonicStreak, ESize::Length, WayLengthCm, 3},
		{TEXT("Demonic_Warhammer_Heavy"), EMoment::ThrownInto, DemonicBite, ESize::Body, NickBodyCm, StruckAtOnce},
		{TEXT("Demonic_Warhammer_Movement"), EMoment::Carried, DemonicComet, ESize::Body, GlowBodyCm, 2},
	};
}

TConstArrayView<FCataclysmSkillVisual> CataclysmSkillVisualRows::Demonic()
{
	return CataclysmSkillVisualsDemonicFile::Rows;
}
