// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodyRows.h"

// ITS OWN, and not what a neighbour in the build's group brings along: the rows below name the class's stats and its trap type (2026-12-30).
#include "AbilitySystem/CataclysmMinion.h"

/**
 * War's machines, as "The bodies of War's machines" in `docs/Skill_Looks.md` describes them. `tools/import_machines.py` makes
 * the files. The places are those of the models (`tools/models/war_machine_places.py`), turned from Blender's axes to
 * Unreal's: Y the other way, pitch and yaw the other way, roll as it is.
 */
#define CATACLYSM_WAR(Name) TEXT("/Game/Models/War/SM_War_" Name ".SM_War_" Name)

namespace CataclysmMinionBodiesWarFile
{
	/**
	 * WHERE EACH OF THE IMPALER'S FIVE STAKES COMES UP ROUND THE ENEMY THAT SET IT OFF: which way from it, how far from it, and how far it slants away from
	 * it. NO TWO ALIKE, and no ring of equal things: they stand between a hand and half a step from its feet and slant outward by a fifth to a third of a
	 * right angle. The project owner's order of 2026-12-30: "five stakes, 1.3 m high, 14 cm thick at the foot, pale fresh split wood ... slanting outward,
	 * up within 0.12 s round the one who stepped on it". Until then five dark ones, knee thick, stood a metre off and leaned in, and nobody saw them.
	 */
	struct FStakeStands
	{
		float RoundDegrees;
		float OutCm;
		float SlantsDegrees;
	};
	constexpr FStakeStands StakesStand[] = {{8.0f, 38.0f, 24.0f}, {83.0f, 46.0f, 31.0f}, {149.0f, 34.0f, 19.0f}, {221.0f, 44.0f, 27.0f}, {297.0f, 40.0f, 22.0f}};
	/** How far along itself a stake comes from: the longest is 150 cm over the floor (`LONG` in `tools/models/war_spear_round_2.py`). */
	constexpr float StakesComeFromBelowCm = 156.0f;
	constexpr float StakesRiseInSeconds = 0.1f;
	/** When they sink back, counted from the strike. */
	constexpr float StakesSinkBackAfterSeconds = 0.8f;

	/** One stake of five. Its model stands straight up; it slants here. */
	FCataclysmBodyPart Stake(const TCHAR* Mesh, int32 Index)
	{
		const FStakeStands& Its = StakesStand[Index];
		// THE MODEL'S UP TILTS TOWARD ITS FRONT, which looks away from the enemy.
		const FRotator Slants(-Its.SlantsDegrees, Its.RoundDegrees, 0.0f);
		return {.Mesh = Mesh,
				.OpenAt = FRotator(0.0f, Its.RoundDegrees, 0.0f).RotateVector(FVector(Its.OutCm, 0.0f, 0.0f)),
				.OpenTurned = Slants,
				// ALONG ITSELF, as a thing rammed up through a floor comes.
				.ClosedMoved = Slants.RotateVector(FVector(0.0f, 0.0f, -StakesComeFromBelowCm)),
				.SetOff = ECataclysmBodyPartSetOff::RisesRoundTheEnemy,
				.SetOffSeconds = StakesRiseInSeconds,
				.SetOffHolds = StakesSinkBackAfterSeconds - StakesRiseInSeconds};
	}

	/**
	 * WHERE THE SPEAR'S POINT GOES INTO THE FLOOR in the Impaler's movement, ahead of its user's feet and to the right of them: the plate waits there, "beside
	 * the foot and clear of the body" (the coordinating session, 2026-12-30). Until then it lay under the player. Measured on the clip `PM_Own_Spear_Twist`, whose
	 * point stands 51 cm ahead and 38 cm to the right from 0.28 s on; the plate is 64 cm long, so its middle lies farther out than the point.
	 */
	/**
	 * THE BOLT OF THE SPEAR'S BALLISTAS AS IT FLIES (`tools/models/war_spear_round_2.py`): as long as the one that lies on the bow, twice as thick and pale. The
	 * one that lies there is 5 cm thick and dark oak, and in the air that was not seen from the game's camera (the coordinating session, 2026-12-30: "The bolt in
	 * flight is seen: man-long, pale wood").
	 */
	constexpr const TCHAR* BoltInTheAir = CATACLYSM_WAR("PaleBolt_bolt");

	constexpr double ImpalersPlateLiesAheadCm = 62.0;
	constexpr double ImpalersPlateLiesRightCm = 46.0;
}

TConstArrayView<FCataclysmMinionBody> CataclysmMinionBodyRows::War()
{
	using namespace CataclysmMinionBodiesWarFile;
	using EJob = ECataclysmBodyPartJob;
	using EOpens = ECataclysmBodyPartOpens;
	using ESetOff = ECataclysmBodyPartSetOff;

	// ---- Turrets ----
	const auto BallistaBase = [](const TCHAR* Mesh) -> FCataclysmBodyPart
	{
		return {.Mesh = Mesh, .ClosedMoved = FVector(0.0f, 0.0f, -46.0f), .Lasts = 0.12f};
	};
	const auto BallistaHead = [](const TCHAR* Mesh) -> FCataclysmBodyPart
	{
		return {.Mesh = Mesh, .OpenAt = FVector(0.0f, 0.0f, 49.5f), .ClosedMoved = FVector(0.0f, 0.0f, -34.0f),
				.ClosedTurned = FRotator(0.0f, -90.0f, 0.0f), .ClosedSize = 0.85f, .Starts = 0.08f, .Lasts = 0.27f, .Job = EJob::Head};
	};
	const auto BallistaBolt = [](const TCHAR* Mesh) -> FCataclysmBodyPart
	{
		return {.Mesh = Mesh, .OpenAt = FVector(-34.0f, 0.0f, 77.6f), .ClosedMoved = FVector(-40.0f, 0.0f, 0.0f), .Starts = 0.32f,
				.Lasts = 0.12f, .Job = EJob::ShotWithHead};
	};
	static const FCataclysmBodyPart Ballista[] = {BallistaBase(CATACLYSM_WAR("Ballista_base")), BallistaHead(CATACLYSM_WAR("Ballista_head")),
												  BallistaBolt(CATACLYSM_WAR("Ballista_bolt"))};
	// WITH THREE, FOUR OR FIVE BOLTS side by side on a wider bow (WAR-SPR-S-1), each in a groove of its own and turned outward by 5 degrees. IN THE ORDER IN
	// WHICH THEY ARE FIRED (`ACataclysmMinion::ExtraBoltDegrees`): the middle one, then one to the left and one to the right, then the two outside. Four leave
	// the outer right groove empty. SEVEN PARTS, one more than any other machine: allowed by the coordinating session, 2026-12-30, below 8,000 triangles.
	const auto BoltInAGroove = [](int32 Order) -> FCataclysmBodyPart
	{
		const float Groove = Order == 0 ? 0.0f : (Order % 2 ? -1.0f : 1.0f) * static_cast<float>((Order + 1) / 2);
		return {.Mesh = CATACLYSM_WAR("LightBolt_bolt"), .OpenAt = FVector(-34.0f, 15.5f * Groove, 77.6f), .OpenTurned = FRotator(0.0f, 5.0f * Groove, 0.0f),
				.ClosedMoved = FVector(-40.0f, 0.0f, 0.0f), .Starts = 0.32f - 0.02f * Order, .Lasts = 0.12f, .Job = EJob::ShotWithHead};
	};
	static const FCataclysmBodyPart WideBallista[] = {BallistaBase(CATACLYSM_WAR("Ballista_base")), BallistaHead(CATACLYSM_WAR("WideBallista_head")),
													  BoltInAGroove(0), BoltInAGroove(1), BoltInAGroove(2), BoltInAGroove(3), BoltInAGroove(4)};
	const auto Wide = [](int32 Bolts, const FCataclysmMinionBody* More) -> FCataclysmMinionBody
	{
		return {.SkillRow = TEXT("War_Spear_Special"), .TypeName = TEXT("Ballista"), .Parts = MakeArrayView(WideBallista, 2 + Bolts), .RocksBackCm = 14.0f,
				.bComesWithTheBlow = true, .BreaksTheFloorCm = 70.0f, .bShowsItsHits = true, .ShotFliesAs = BoltInTheAir, .With = More,
				.WithStat = ACataclysmMinion::MachineExtraBoltsStat,
				// ROUNDED AS `ExtraBoltsOfAShot` ROUNDS IT: the next body is for one bolt more than this one shows.
				.WithAtLeast = static_cast<float>(Bolts) - 0.5f};
	};
	static const FCataclysmMinionBody FiveBolts = Wide(5, nullptr), FourBolts = Wide(4, &FiveBolts), ThreeBolts = Wide(3, &FourBolts);
	static const FCataclysmBodyPart PlatedBallista[] = {
		BallistaBase(CATACLYSM_WAR("PlatedBallista_base")), BallistaHead(CATACLYSM_WAR("PlatedBallista_head")),
		BallistaBolt(CATACLYSM_WAR("PlatedBallista_bolt")),
		{.Mesh = CATACLYSM_WAR("PlatedBallista_plates"), .OpenAt = FVector(0.0f, 0.0f, 49.5f), .Job = EJob::WithHead}};
	static const FCataclysmBodyPart BoltTurret[] = {
		{.Mesh = CATACLYSM_WAR("BoltTurret_post"), .OpenAt = FVector(0.0f, 0.0f, 20.0f), .ClosedMoved = FVector(0.0f, 0.0f, -16.0f),
		 .Starts = 0.05f, .Lasts = 0.15f},
		{.Mesh = CATACLYSM_WAR("BoltTurret_leg1"), .OpenAt = FVector(2.3f, -3.98f, 25.0f), .ClosedMoved = FVector(0.0f, 0.0f, -16.0f),
		 .ClosedSize = 0.35f, .Starts = 0.05f, .Lasts = 0.2f},
		{.Mesh = CATACLYSM_WAR("BoltTurret_leg2"), .OpenAt = FVector(-4.6f, 0.0f, 25.0f), .ClosedMoved = FVector(0.0f, 0.0f, -16.0f),
		 .ClosedSize = 0.35f, .Starts = 0.08f, .Lasts = 0.2f},
		{.Mesh = CATACLYSM_WAR("BoltTurret_leg3"), .OpenAt = FVector(2.3f, 3.98f, 25.0f), .ClosedMoved = FVector(0.0f, 0.0f, -16.0f),
		 .ClosedSize = 0.35f, .Starts = 0.11f, .Lasts = 0.2f},
		{.Mesh = CATACLYSM_WAR("BoltTurret_head"), .OpenAt = FVector(0.0f, 0.0f, 35.0f), .ClosedMoved = FVector(0.0f, 0.0f, -28.0f),
		 .ClosedTurned = FRotator(80.0f, 0.0f, 0.0f), .ClosedSize = 0.6f, .Starts = 0.15f, .Lasts = 0.22f, .Job = EJob::Head},
		{.Mesh = CATACLYSM_WAR("BoltTurret_bolt"), .OpenAt = FVector(-8.0f, 0.0f, 46.0f), .ClosedMoved = FVector(-14.0f, 0.0f, 0.0f),
		 .Starts = 0.34f, .Lasts = 0.08f, .Job = EJob::ShotWithHead},
	};
	// THE SPIKE GROWS OUT OF THE POST rather than sliding through it: it is longer than the post is wide, so slid back whole it
	// would stick out behind.
	static const FCataclysmBodyPart SpikePost[] = {
		{.Mesh = CATACLYSM_WAR("SpikePost_post"), .ClosedMoved = FVector(0.0f, 0.0f, -104.0f), .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("SpikePost_spike"), .OpenAt = FVector(0.0f, 0.0f, 50.0f), .ClosedMoved = FVector(-6.0f, 0.0f, 0.0f),
		 .ClosedSize = 0.17f, .Job = EJob::Stabs},
	};

	// ---- Traps a skill of War places or leaves ----
	// THE IMPALER'S: a dented plate in broken earth, and five split stakes as long as a man (`tools/models/war_spear_round_2.py`). The plate drops the last
	// hand's width into the earth, tilted, as the spear is torn free.
	static const TCHAR* const Stakes[] = {CATACLYSM_WAR("SplitStake1_stake"), CATACLYSM_WAR("SplitStake2_stake"), CATACLYSM_WAR("SplitStake3_stake")};
	static const FCataclysmBodyPart StakePlate[] = {
		{.Mesh = CATACLYSM_WAR("DentedPlate_plate"), .ClosedMoved = FVector(0.0f, 0.0f, 14.0f), .ClosedTurned = FRotator(-9.0f, 0.0f, 0.0f),
		 .Lasts = 0.1f},
		Stake(Stakes[0], 0), Stake(Stakes[1], 1), Stake(Stakes[2], 2), Stake(Stakes[0], 3), Stake(Stakes[1], 4)};
	// WITH BARBS once its bleed lands at twice its strength (WAR-SPR-H-7).
	static const TCHAR* const Barbed[] = {CATACLYSM_WAR("SplitBarbed1_stake"), CATACLYSM_WAR("SplitBarbed2_stake"), CATACLYSM_WAR("SplitBarbed3_stake")};
	static const FCataclysmBodyPart BarbedPlate[] = {StakePlate[0], Stake(Barbed[0], 0), Stake(Barbed[1], 1), Stake(Barbed[2], 2), Stake(Barbed[0], 3), Stake(Barbed[1], 4)};
	static const FCataclysmMinionBody Barbs = {.SkillRow = TEXT("War_Spear_Heavy"), .TypeName = ACataclysmMinion::SkillTrapTypeName, .Parts = BarbedPlate, .EndSeconds = 1.0f,
											   .bComesWithTheBlow = true, .BreaksTheFloorCm = 60.0f};
	// THE FIRST TO CROSS RIPS BOTH PEGS OUT, AND WHERE THE WIRE STAYS THE PEGS HOLD. How far apart they stand is the skill's.
	static const FCataclysmBodyPart GutWire[] = {
		{.Mesh = CATACLYSM_WAR("GutWire_peg1"), .OpenAt = FVector(0.0f, 150.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, 60.0f), .Lasts = 0.1f,
		 .SetOff = ESetOff::Moves, .SetOffTurned = FRotator(0.0f, 0.0f, 80.0f), .SetOffSeconds = 0.2f},
		{.Mesh = CATACLYSM_WAR("GutWire_peg2"), .OpenAt = FVector(0.0f, -150.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, 60.0f),
		 .Starts = 0.06f, .Lasts = 0.1f, .SetOff = ESetOff::Moves, .SetOffTurned = FRotator(0.0f, 0.0f, -80.0f), .SetOffSeconds = 0.2f},
		{.Mesh = CATACLYSM_WAR("GutWire_wire"), .OpenAt = FVector(0.0f, 0.0f, 80.0f), .ClosedMoved = FVector(0.0f, 0.0f, -60.0f),
		 .Starts = 0.14f, .Lasts = 0.08f, .SetOff = ESetOff::Hidden, .bLongAsTheWire = true},
	};
	// A POT HOPS TO THE ENEMY IT STRIKES ROUND, hip high, and bursts there (`ECataclysmVisualMoment::HopsOut`); its lid and its earth stay at the hole. Its
	// burst waits as long: `HOPS` in `tools/generate_war_cunning.py`.
	static constexpr float HopsInSeconds = 0.1f;
	// THE LID IS LIFTED A LITTLE ONCE THE MINE IS ARMED, as the page says.
	static const FCataclysmBodyPart Mine[] = {
		{.Mesh = CATACLYSM_WAR("Mine_earth"), .ClosedMoved = FVector(0.0f, 0.0f, -6.0f), .ClosedSize = 0.6f, .Lasts = 0.15f},
		{.Mesh = CATACLYSM_WAR("Mine_pot"), .OpenAt = FVector(0.0f, 0.0f, -14.0f), .SetOff = ESetOff::MovesAndIsHidden,
		 .SetOffMoved = FVector(0.0f, 0.0f, 90.0f), .SetOffTurned = FRotator(0.0f, 60.0f, 0.0f), .SetOffSeconds = HopsInSeconds, .bSetOffToTheEnemy = true},
		{.Mesh = CATACLYSM_WAR("Mine_lid"), .OpenAt = FVector(0.0f, 0.0f, 4.5f), .ClosedMoved = FVector(0.0f, 0.0f, -3.5f),
		 .ClosedTurned = FRotator(0.0f, 40.0f, 0.0f), .Lasts = 0.12f, .Opens = EOpens::AsArmed, .SetOff = ESetOff::Moves,
		 .SetOffMoved = FVector(-24.0f, 7.0f, 0.0f), .SetOffTurned = FRotator(170.0f, 0.0f, 0.0f), .SetOffSeconds = 0.25f},
	};
	static const FCataclysmBodyPart KnifePot[] = {
		{.Mesh = CATACLYSM_WAR("KnifePot_pot"), .ClosedMoved = FVector(0.0f, 0.0f, 40.0f), .ClosedTurned = FRotator(0.0f, -120.0f, 0.0f),
		 .Lasts = 0.12f, .SetOff = ESetOff::MovesAndIsHidden, .SetOffMoved = FVector(0.0f, 0.0f, 45.0f), .SetOffSeconds = HopsInSeconds,
		 .bSetOffToTheEnemy = true},
		{.Mesh = CATACLYSM_WAR("KnifePot_knives"), .OpenAt = FVector(0.0f, 0.0f, 15.0f), .ClosedSize = 0.62f, .Lasts = 0.1f,
		 .Opens = EOpens::AsArmed, .SetOff = ESetOff::MovesAndIsHidden, .SetOffMoved = FVector(0.0f, 0.0f, 45.0f), .SetOffSeconds = HopsInSeconds,
		 .bSetOffToTheEnemy = true},
		{.Mesh = CATACLYSM_WAR("KnifePot_lid"), .OpenAt = FVector(-18.0f, 0.0f, 33.0f), .ClosedMoved = FVector(0.0f, 0.0f, 40.0f),
		 .Lasts = 0.12f, .SetOff = ESetOff::Moves, .SetOffMoved = FVector(-14.0f, 0.0f, -28.0f),
		 .SetOffTurned = FRotator(165.0f, 0.0f, 0.0f), .SetOffSeconds = 0.3f},
	};
	static const FCataclysmBodyPart BladeTrap[] = {
		{.Mesh = CATACLYSM_WAR("BladeTrap_base"), .ClosedMoved = FVector(0.0f, 0.0f, 30.0f), .Lasts = 0.1f},
		{.Mesh = CATACLYSM_WAR("BladeTrap_wheel"), .OpenAt = FVector(0.0f, 0.0f, 4.0f), .ClosedMoved = FVector(0.0f, 0.0f, 30.0f),
		 .ClosedTurned = FRotator(0.0f, 160.0f, 0.0f), .ClosedSize = 0.8f, .Lasts = 0.2f, .Job = EJob::Head},
		{.Mesh = CATACLYSM_WAR("BladeTrap_sickle1"), .OpenAt = FVector(32.909f, -19.0f, 7.6f), .ClosedTurned = FRotator(0.0f, -110.0f, 0.0f),
		 .Starts = 0.18f, .Lasts = 0.15f, .Job = EJob::WithHead, .SetOff = ESetOff::Moves, .SetOffTurned = FRotator(0.0f, 40.0f, 0.0f),
		 .SetOffSeconds = 0.08f, .SetOffHolds = 0.08f},
		{.Mesh = CATACLYSM_WAR("BladeTrap_sickle2"), .OpenAt = FVector(-32.909f, -19.0f, 7.6f), .ClosedTurned = FRotator(0.0f, -110.0f, 0.0f),
		 .Starts = 0.2f, .Lasts = 0.15f, .Job = EJob::WithHead, .SetOff = ESetOff::Moves, .SetOffTurned = FRotator(0.0f, 40.0f, 0.0f),
		 .SetOffSeconds = 0.08f, .SetOffHolds = 0.08f},
		{.Mesh = CATACLYSM_WAR("BladeTrap_sickle3"), .OpenAt = FVector(0.0f, 38.0f, 7.6f), .ClosedTurned = FRotator(0.0f, -110.0f, 0.0f),
		 .Starts = 0.22f, .Lasts = 0.15f, .Job = EJob::WithHead, .SetOff = ESetOff::Moves, .SetOffTurned = FRotator(0.0f, 40.0f, 0.0f),
		 .SetOffSeconds = 0.08f, .SetOffHolds = 0.08f},
	};
	static const FCataclysmBodyPart Winch[] = {
		{.Mesh = CATACLYSM_WAR("Winch_frame"), .ClosedMoved = FVector(0.0f, 0.0f, 34.0f), .Lasts = 0.12f},
		{.Mesh = CATACLYSM_WAR("Winch_drum"), .OpenAt = FVector(0.0f, 0.0f, 36.0f), .ClosedMoved = FVector(0.0f, 0.0f, 34.0f),
		 .ClosedTurned = FRotator(-200.0f, 0.0f, 0.0f), .Lasts = 0.4f, .SetOff = ESetOff::Moves,
		 .SetOffTurned = FRotator(-900.0f, 0.0f, 0.0f), .SetOffSeconds = 1.0f},
	};
	static const FCataclysmBodyPart TripMine[] = {
		{.Mesh = CATACLYSM_WAR("TripMine_box"), .OpenAt = FVector(0.0f, 0.0f, 8.5f), .ClosedMoved = FVector(0.0f, 0.0f, 24.0f), .Lasts = 0.1f,
		 .SetOff = ESetOff::Hidden},
		{.Mesh = CATACLYSM_WAR("TripMine_pegs"), .OpenAt = FVector(0.0f, 0.0f, 6.5f), .ClosedMoved = FVector(0.0f, 0.0f, 24.0f),
		 .ClosedSize = 0.75f, .Lasts = 0.16f},
	};
	static const FCataclysmBodyPart TailMine[] = {
		{.Mesh = CATACLYSM_WAR("TailMine_tail"), .OpenAt = FVector(0.0f, 0.0f, 9.0f), .SetOff = ESetOff::Hidden},
		{.Mesh = CATACLYSM_WAR("TailMine_leg1"), .OpenAt = FVector(5.826f, -2.121f, 22.0f), .ClosedSize = 0.25f, .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("TailMine_leg2"), .OpenAt = FVector(-4.749f, -3.985f, 22.0f), .ClosedSize = 0.25f, .Starts = 0.03f,
		 .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("TailMine_leg3"), .OpenAt = FVector(-1.077f, 6.106f, 22.0f), .ClosedSize = 0.25f, .Starts = 0.06f,
		 .Lasts = 0.14f},
	};
	static const FCataclysmBodyPart BoltTrap[] = {
		{.Mesh = CATACLYSM_WAR("BoltTrap_base"), .ClosedMoved = FVector(0.0f, 0.0f, 20.0f), .Lasts = 0.1f},
		{.Mesh = CATACLYSM_WAR("BoltTrap_table"), .OpenAt = FVector(0.0f, 0.0f, 4.0f), .ClosedMoved = FVector(0.0f, 0.0f, 20.0f),
		 .ClosedTurned = FRotator(0.0f, 90.0f, 0.0f), .Lasts = 0.3f, .Job = EJob::Head},
		{.Mesh = CATACLYSM_WAR("BoltTrap_bow"), .OpenAt = FVector(28.0f, 0.0f, 15.0f), .ClosedMoved = FVector(-9.0f, 0.0f, 0.0f),
		 .ClosedSize = 0.8f, .Lasts = 0.15f, .Job = EJob::WithHead, .Opens = EOpens::AsArmed, .SetOff = ESetOff::Closes},
		{.Mesh = CATACLYSM_WAR("BoltTrap_bolt"), .OpenAt = FVector(-11.0f, 0.0f, 17.0f), .ClosedMoved = FVector(-22.0f, 0.0f, 0.0f),
		 .Starts = 0.1f, .Lasts = 0.08f, .Job = EJob::WithHead, .Opens = EOpens::AsArmed, .SetOff = ESetOff::Hidden},
	};

	// ---- What any skill of War is turned into ----
	static const FCataclysmBodyPart TrapLid[] = {
		{.Mesh = CATACLYSM_WAR("TrapLid_frame"), .ClosedMoved = FVector(0.0f, 0.0f, 14.0f), .Lasts = 0.12f},
		{.Mesh = CATACLYSM_WAR("TrapLid_lid"), .OpenAt = FVector(-37.0f, 0.0f, 4.6f), .ClosedMoved = FVector(0.0f, 0.0f, 14.0f),
		 .Lasts = 0.12f, .SetOff = ESetOff::Moves, .SetOffTurned = FRotator(115.0f, 0.0f, 0.0f), .SetOffSeconds = 0.08f,
		 .SetOffHolds = 0.42f},
		{.Mesh = CATACLYSM_WAR("TrapLid_bolts"), .OpenAt = FVector(36.0f, 0.0f, 7.6f), .ClosedMoved = FVector(9.0f, 0.0f, 0.0f),
		 .Lasts = 0.1f, .Opens = EOpens::AsArmed, .SetOff = ESetOff::Closes},
	};
	static const FCataclysmBodyPart Gadget[] = {
		{.Mesh = CATACLYSM_WAR("Gadget_frame"), .ClosedMoved = FVector(0.0f, 0.0f, -30.0f), .ClosedSize = 0.7f, .Lasts = 0.2f},
		{.Mesh = CATACLYSM_WAR("Gadget_arm"), .OpenAt = FVector(0.0f, 0.0f, 40.0f), .ClosedMoved = FVector(0.0f, 0.0f, -30.0f),
		 .ClosedTurned = FRotator(-75.0f, 0.0f, 0.0f), .ClosedSize = 0.7f, .Starts = 0.1f, .Lasts = 0.25f, .Job = EJob::Head},
		{.Mesh = CATACLYSM_WAR("Gadget_weapon"), .OpenAt = FVector(62.0f, -10.4f, 102.6f), .Job = EJob::WithHead},
	};

	// ---- What is no minion ----
	static const FCataclysmBodyPart ShieldWall[] = {
		{.Mesh = CATACLYSM_WAR("ShieldWall_shield"), .OpenAt = FVector(8.0f, 0.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, 30.0f),
		 .Lasts = 0.1f},
		{.Mesh = CATACLYSM_WAR("ShieldWall_left"), .OpenAt = FVector(-2.0f, -36.0f, 0.0f), .ClosedTurned = FRotator(0.0f, -88.0f, 0.0f),
		 .Starts = 0.1f, .Lasts = 0.25f},
		{.Mesh = CATACLYSM_WAR("ShieldWall_right"), .OpenAt = FVector(-2.0f, 36.0f, 0.0f), .ClosedTurned = FRotator(0.0f, 88.0f, 0.0f),
		 .Starts = 0.14f, .Lasts = 0.25f},
	};
	// THE SAME AS A HALF CIRCLE round the caster, who stands at its foot. Three panels a side fold out one after another, each round its own hinge.
	static const FCataclysmBodyPart ShieldWallRound[] = {
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_shield"), .OpenAt = FVector(262.6f, 0.0f, 0.0f), .ClosedMoved = FVector(0.0f, 0.0f, 30.0f),
		 .Lasts = 0.1f},
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_left1"), .OpenAt = FVector(252.1f, -36.0f, 0.0f),
		 .ClosedTurned = FRotator(0.0f, -88.0f, 0.0f), .Starts = 0.08f, .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_left2"), .OpenAt = FVector(207.5f, -147.6f, 0.0f),
		 .ClosedTurned = FRotator(0.0f, -152.7f, 0.0f), .ClosedSize = 0.1f, .Starts = 0.22f, .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_left3"), .OpenAt = FVector(116.8f, -226.3f, 0.0f),
		 .ClosedTurned = FRotator(0.0f, -152.7f, 0.0f), .ClosedSize = 0.1f, .Starts = 0.36f, .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_right1"), .OpenAt = FVector(252.1f, 36.0f, 0.0f),
		 .ClosedTurned = FRotator(0.0f, 88.0f, 0.0f), .Starts = 0.08f, .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_right2"), .OpenAt = FVector(207.5f, 147.6f, 0.0f),
		 .ClosedTurned = FRotator(0.0f, 152.7f, 0.0f), .ClosedSize = 0.1f, .Starts = 0.22f, .Lasts = 0.14f},
		{.Mesh = CATACLYSM_WAR("ShieldWallRound_right3"), .OpenAt = FVector(116.8f, 226.3f, 0.0f),
		 .ClosedTurned = FRotator(0.0f, 152.7f, 0.0f), .ClosedSize = 0.1f, .Starts = 0.36f, .Lasts = 0.14f},
	};
	// THE SWORD LEAVES FOR THE HAND; what it broke sinks away.
	static const FCataclysmBodyPart StandingSword[] = {
		{.Mesh = CATACLYSM_WAR("StandingSword_sword"), .OpenAt = FVector(6.0f, 0.0f, -14.0f), .SetOff = ESetOff::Hidden},
		{.Mesh = CATACLYSM_WAR("StandingSword_rut"), .ClosedMoved = FVector(0.0f, 0.0f, -8.0f), .Lasts = 0.1f},
		{.Mesh = CATACLYSM_WAR("StandingSword_splinters"), .ClosedMoved = FVector(0.0f, 0.0f, -30.0f), .Starts = 0.05f, .Lasts = 0.15f,
		 .MadeForGroundCm = 200.0f},
	};
	static const FCataclysmBodyPart StandingSplinters[] = {
		{.Mesh = CATACLYSM_WAR("StandingSword_splinters"), .ClosedMoved = FVector(0.0f, 0.0f, -30.0f), .Lasts = 0.15f, .MadeForGroundCm = 200.0f},
	};
	// RAMMED DOWN FROM ABOVE, and its cloth drops open. As `tools/models/war_machine_places.py` has it.
	static const FCataclysmBodyPart PlantedBanner[] = {
		{.Mesh = CATACLYSM_WAR("Banner_pole"), .ClosedMoved = FVector(0.0f, 0.0f, 90.0f), .Lasts = 0.1f},
		{.Mesh = CATACLYSM_WAR("Banner_cloth"), .OpenAt = FVector(5.6f, 0.0f, 215.0f), .ClosedMoved = FVector(0.0f, 0.0f, 90.0f), .ClosedSize = 0.3f, .Lasts = 0.3f},
	};
	// THE WHIP'S HANDLE, rammed upright into the floor. The bladed lash that turns round it is `CataclysmWarCunningLooks.cpp`'s.
	static const FCataclysmBodyPart WhipPost[] = {
		{.Mesh = CATACLYSM_WAR("WhipPost_post"), .ClosedMoved = FVector(0.0f, 0.0f, 40.0f), .Lasts = 0.08f},
	};

	static const TCHAR* const ATrap = TEXT("SkillTrap");
	static const FCataclysmMinionBody Rows[] = {
		{.TypeName = TEXT("Ballista"), .Parts = Ballista, .RocksBackCm = 14.0f},
		// THE SPEAR'S USER DRIVES THE STAKE IN, STABS THE PLATE DOWN OR LEVERS THE EARTH UP, and with that it is there.
		{.SkillRow = TEXT("War_Spear_Special"), .TypeName = TEXT("Ballista"), .Parts = Ballista, .RocksBackCm = 14.0f, .bComesWithTheBlow = true,
		 .BreaksTheFloorCm = 70.0f, .bShowsItsHits = true, .ShotFliesAs = BoltInTheAir, .With = &ThreeBolts, .WithStat = ACataclysmMinion::MachineExtraBoltsStat,
		 .WithAtLeast = 1.5f},
		{.SkillRow = TEXT("War_Spear_Ultimate"), .TypeName = TEXT("Ballista"), .Parts = PlatedBallista, .RocksBackCm = 14.0f,
		 .bComesWithTheBlow = true, .BreaksTheFloorCm = 95.0f, .ComesWithinSeconds = 0.2f, .bShowsItsHits = true, .bIsDraggedWhenMoved = true,
		 .ShotFliesAs = BoltInTheAir},
		{.SkillRow = TEXT("War_Spear_Ultimate"), .TypeName = TEXT("SpikeTrap"), .Parts = SpikePost, .bComesWithTheBlow = true, .BreaksTheFloorCm = 60.0f,
		 .ComesWithinSeconds = 0.2f, .bShowsItsHits = true},
		{.TypeName = TEXT("SpikeTrap"), .Parts = SpikePost},
		{.TypeName = TEXT("BoltTurret"), .Parts = BoltTurret, .RocksBackCm = 5.0f, .RocksForSeconds = 0.3f},
		{.SkillRow = TEXT("War_Spear_Heavy"), .TypeName = ATrap, .Parts = StakePlate, .EndSeconds = 1.0f, .bComesWithTheBlow = true, .BreaksTheFloorCm = 60.0f,
		 .PutDownAtCm = FVector2D(ImpalersPlateLiesAheadCm, ImpalersPlateLiesRightCm), .With = &Barbs, .WithStat = TEXT("bleed_chance"), .WithAtLeast = 200.0f},
		{.SkillRow = TEXT("War_Dagger_Heavy"), .TypeName = ATrap, .Parts = GutWire, .WireHalfCm = 150.0f},
		{.SkillRow = TEXT("War_Dagger_Special"), .TypeName = ATrap, .Parts = Mine},
		{.SkillRow = TEXT("War_Dagger_Ultimate"), .TypeName = ATrap, .Parts = KnifePot, .EndSeconds = 0.8f},
		{.SkillRow = TEXT("War_Dagger_Movement"), .TypeName = ATrap, .Parts = BladeTrap, .HeadSpinsDegrees = 360.0f},
		{.SkillRow = TEXT("War_Whip_Special"), .TypeName = ATrap, .Parts = Winch, .EndSeconds = 1.0f},
		{.SkillRow = TEXT("War_Crossbow_Movement"), .TypeName = ATrap, .Parts = TripMine},
		{.SkillRow = TEXT("War_Crossbow_Ultimate"), .TypeName = ATrap, .Parts = TailMine},
		{.SkillRow = TEXT("War_2H_Crossbow_Special"), .TypeName = ATrap, .Parts = BoltTrap, .bHeadWhipsRound = true},
		{.TypeName = ATrap, .DamageType = TEXT("War"), .Parts = TrapLid, .EndSeconds = 0.9f},
		{.TypeName = TEXT("SkillGadget"), .DamageType = TEXT("War"), .Parts = Gadget, .SwingsFromPitch = 50.0f, .SwingsToPitch = -35.0f},
		{.SkillRow = TEXT("War_Shield_Special"), .TypeName = FCataclysmMinionBodies::ShieldWall, .Parts = ShieldWall},
		{.SkillRow = TEXT("War_Shield_Special"), .TypeName = FCataclysmMinionBodies::ShieldWallRound, .Parts = ShieldWallRound},
		{.SkillRow = TEXT("War_Greatsword_Special"), .TypeName = FCataclysmMinionBodies::StandingSword, .Parts = StandingSword},
		{.SkillRow = TEXT("War_Greatsword_Special"), .TypeName = FCataclysmMinionBodies::StandingSplinters, .Parts = StandingSplinters},
		{.SkillRow = TEXT("War_Greatsword_Support"), .TypeName = FCataclysmMinionBodies::PlantedBanner, .Parts = PlantedBanner},
		{.SkillRow = TEXT("War_Whip_Ultimate"), .TypeName = FCataclysmMinionBodies::WhipPost, .Parts = WhipPost},
	};
	return Rows;
}

#undef CATACLYSM_WAR
