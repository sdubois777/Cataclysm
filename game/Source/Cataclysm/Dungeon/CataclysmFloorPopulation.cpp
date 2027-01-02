// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorPopulation.h"

#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmSiege.h"
#include "Math/RandomStream.h"

const TCHAR* CataclysmDungeonCreatureName(ECataclysmDungeonCreature Creature)
{
	switch (Creature)
	{
	case ECataclysmDungeonCreature::Imp:				return TEXT("Imp");
	case ECataclysmDungeonCreature::Hellhound:			return TEXT("Hellhound");
	case ECataclysmDungeonCreature::Brute:				return TEXT("Brute");
	case ECataclysmDungeonCreature::AbyssalWarden:		return TEXT("AbyssalWarden");
	case ECataclysmDungeonCreature::CorruptedSentinel:	return TEXT("CorruptedSentinel");
	case ECataclysmDungeonCreature::Succubus:			return TEXT("Succubus");
	case ECataclysmDungeonCreature::Lich:				return TEXT("Lich");
	case ECataclysmDungeonCreature::Gatekeeper:			return TEXT("Gatekeeper");
	case ECataclysmDungeonCreature::Wraith:				return TEXT("Wraith");
	case ECataclysmDungeonCreature::Shieldbearer:		return TEXT("Shieldbearer");
	case ECataclysmDungeonCreature::Archer:				return TEXT("Archer");
	case ECataclysmDungeonCreature::Legionary:			return TEXT("Legionary");
	case ECataclysmDungeonCreature::Gunner:				return TEXT("Gunner");
	case ECataclysmDungeonCreature::Diver:				return TEXT("Diver");
	case ECataclysmDungeonCreature::Centurion:			return TEXT("Centurion");
	case ECataclysmDungeonCreature::RiftDuelist:		return TEXT("RiftDuelist");
	case ECataclysmDungeonCreature::Voidling:			return TEXT("Voidling");
	case ECataclysmDungeonCreature::Angler:				return TEXT("Angler");
	case ECataclysmDungeonCreature::Gorge:				return TEXT("Gorge");
	case ECataclysmDungeonCreature::Splinterer:			return TEXT("Splinterer");
	case ECataclysmDungeonCreature::Unburied:			return TEXT("Unburied");
	case ECataclysmDungeonCreature::Pallbearer:			return TEXT("Pallbearer");
	case ECataclysmDungeonCreature::Nailer:				return TEXT("Nailer");
	case ECataclysmDungeonCreature::WalkingGrave:		return TEXT("Walking Grave");
	default:											return TEXT("Unknown");
	}
}

int32 FCataclysmFloorPopulator::LeastCellsFromEntranceOn(ECataclysmFloorLayout Layout)
{
	// SEE THE HEADER. Issue #3020.
	return Layout == ECataclysmFloorLayout::Arena
		? FMath::RoundToInt(static_cast<float>(LeastCellsFromEntrance) * FCataclysmFloorGenerator::ArenaSideShare)
		: LeastCellsFromEntrance;
}

ECataclysmDungeonCreature FCataclysmFloorPopulator::EscortFor(ECataclysmType Cataclysm)
{
	switch (Cataclysm)
	{
	case ECataclysmType::Death:
		return ECataclysmDungeonCreature::Lich;
	case ECataclysmType::Void:
		return ECataclysmDungeonCreature::Angler;
	default:
		return ECataclysmDungeonCreature::Succubus;
	}
}

FCataclysmFloorPopulator::FWarSquadShape FCataclysmFloorPopulator::WarSquadShapeFor(int32 SquadRung)
{
	// THE PROPOSAL'S TABLE ("The recommendation: squads of five roles, led by a sixth"), ruled Q1 by the coordinating
	// session on 2026-12-12: the sizes 9, 6, 5 and 4 are the owner's of 2026-12-06, and the split is the proposal's
	// judgement, to be priced in the simulation (`WAR_SQUADS` in `sim/cataclysm_sim/enemy_abilities.py`).
	FWarSquadShape Shape;
	switch (FMath::Clamp(SquadRung, 0, HighestWarSquadRung()))
	{
	case 0:
		Shape = { 3, 2, 1, 2, 1 };
		break;
	case 1:
		Shape = { 2, 2, 1, 1, 0 };
		break;
	case 2:
		Shape = { 2, 1, 1, 1, 0 };
		break;
	default:
		Shape = { 1, 1, 1, 1, 0 };
		break;
	}
	return Shape;
}

TArray<ECataclysmDungeonCreature> FCataclysmFloorPopulator::WarSquadMembers(int32 SquadRung)
{
	const FWarSquadShape Shape = WarSquadShapeFor(SquadRung);
	TArray<ECataclysmDungeonCreature> Members;
	Members.Reserve(1 + Shape.Members());
	// LEADER FIRST, THEN THE TRIM ORDER OF RULING Q7: the shield line, the ranged creatures behind it, the flankers.
	Members.Add(ECataclysmDungeonCreature::Centurion);
	const auto AddMany = [&Members](ECataclysmDungeonCreature Creature, int32 Count)
	{
		for (int32 One = 0; One < Count; ++One)
		{
			Members.Add(Creature);
		}
	};
	AddMany(ECataclysmDungeonCreature::Shieldbearer, Shape.Shieldbearers);
	AddMany(ECataclysmDungeonCreature::Archer, Shape.Archers);
	AddMany(ECataclysmDungeonCreature::Gunner, Shape.Gunners);
	AddMany(ECataclysmDungeonCreature::Legionary, Shape.Legionaries);
	AddMany(ECataclysmDungeonCreature::Diver, Shape.Divers);
	return Members;
}

int32 FCataclysmFloorPopulator::HighestWarSquadRung()
{
	return ACataclysmEnemyCharacter::FirstBossRarityStep - 1;
}

int32 FCataclysmFloorPopulator::WarSquadLeaderRung(int32 SquadRung)
{
	return FMath::Min(SquadRung + 1, HighestWarSquadRung());
}

int32 FCataclysmFloorPopulator::DrawWarSquadRung(int32 FloorSeed, int32 Squad, float CommonsRaised)
{
	FRandomStream Stream(FCataclysmFloorGenerator::SeedForFloor(
		static_cast<int32>(HashCombine(GetTypeHash(FloorSeed), GetTypeHash(Squad))), WarSquadRaritySalt));
	// HELD BELOW THE BOSS RUNGS as well as weighted away from them: a table edited to weight a boss rung must not put a
	// squad of bosses on a floor.
	return FMath::Clamp(
		UCataclysmEnemyRarity::RollRarityStep(UCataclysmEnemyRarity::LoadEnemyRarityTable(), Stream, CommonsRaised), 0,
		HighestWarSquadRung());
}

int32 FCataclysmFloorPopulator::WarSquadInAWave(int32 FullHere)
{
	return FullHere <= 0 ? 0 : 1 + FMath::DivideAndRoundUp(FullHere - 1, 2);
}

int32 FCataclysmFloorPopulation::HowMany(ECataclysmDungeonCreature Creature) const
{
	int32 Count = 0;
	for (const FCataclysmEnemyPlacement& Enemy : Enemies)
	{
		if (Enemy.Creature == Creature)
		{
			++Count;
		}
	}
	return Count;
}

int32 FCataclysmFloorPopulation::KindsPresent() const
{
	int32 Kinds = 0;
	for (uint8 Which = 0; Which < static_cast<uint8>(ECataclysmDungeonCreature::Count); ++Which)
	{
		if (HowMany(static_cast<ECataclysmDungeonCreature>(Which)) > 0)
		{
			++Kinds;
		}
	}
	return Kinds;
}

bool FCataclysmFloorPopulator::bTheGorgeIsPlaced = true;
bool FCataclysmFloorPopulator::bTheSplintererIsPlaced = true;
bool FCataclysmFloorPopulator::bTheUnburiedIsPlaced = true;
bool FCataclysmFloorPopulator::bThePallbearerIsPlaced = true;
bool FCataclysmFloorPopulator::bTheNailerIsPlaced = true;
bool FCataclysmFloorPopulator::bTheWalkingGraveIsPlaced = true;

const TArray<FCataclysmFloorPopulator::FPackKind>& FCataclysmFloorPopulator::PackKinds()
{
	// A FUNCTION-LOCAL STATIC RATHER THAN A FILE-SCOPE ONE. Unreal merges a
	// module's `.cpp` files into one translation unit, so a file-scope name here
	// collides with the same name in another file, and only once both are
	// committed. The dungeon's console variables next door carry the same note.
	static const TArray<FPackKind> Kinds = {
		{ ECataclysmDungeonCreature::Imp,				10, 1.0f },
		{ ECataclysmDungeonCreature::Hellhound,			 3, 1.0f },
		{ ECataclysmDungeonCreature::Brute,				 2, 1.0f },
		{ ECataclysmDungeonCreature::AbyssalWarden,		 1, 1.0f },
		{ ECataclysmDungeonCreature::CorruptedSentinel,	 1, 1.0f },
	};
	return Kinds;
}

const TArray<FCataclysmFloorPopulator::FPackKind>& FCataclysmFloorPopulator::PackKindsFor(ECataclysmType Cataclysm, int32 FloorNumber)
{
	// THE DEMONIC GROUPS WITH THE HELLHOUND'S GIVEN TO ANOTHER CREATURE: the same sizes, the same weights and the same
	// order, so such a floor draws exactly the floor any other Cataclysm would with that one kind changed.
	const auto WithTheHellhoundsGroupGivenTo = [](ECataclysmDungeonCreature Instead)
	{
		TArray<FPackKind> Kinds = PackKinds();
		for (FPackKind& Kind : Kinds)
		{
			if (Kind.Creature == ECataclysmDungeonCreature::Hellhound)
			{
				Kind.Creature = Instead;
			}
		}
		return Kinds;
	};
	// AND THOSE GROUPS WITH ONE MORE AFTER THEM, whose weight is its share of all of them.
	const auto AndAGroupOf = [](TArray<FPackKind> Kinds, const FPackKind& OneMore)
	{
		Kinds.Add(OneMore);
		return Kinds;
	};

	// DEATH HAS THE WRAITH WHERE THE OTHERS HAVE THE HELLHOUND, a group of three, the project owner's ruling of
	// 2026-11-26 ("for 4. yes use the wraith"). Every Cataclysm with no creature of its own still points at the Demonic
	// seven until its own roster exists. FUNCTION-LOCAL STATICS, for the unity-build reason `PackKinds` gives.
	if (Cataclysm == ECataclysmType::Death)
	{
		static const TArray<FPackKind> DeathKinds = WithTheHellhoundsGroupGivenTo(ECataclysmDungeonCreature::Wraith);
		// AND SINCE 2026-12-24 EACH OF ITS OWN CREATURES WHERE THE OTHERS HAVE A DEMON, once its switch is on: as many of
		// them, as often. ONE LIST FOR EACH WAY THE SWITCHES CAN STAND, the first with all of them off.
		using ECreature = ECataclysmDungeonCreature;
		static const TPair<ECreature, ECreature> Instead[] = {
			{ ECreature::Imp, ECreature::Unburied }, { ECreature::Brute, ECreature::Pallbearer },
			{ ECreature::CorruptedSentinel, ECreature::Nailer }, { ECreature::AbyssalWarden, ECreature::WalkingGrave } };
		static const TArray<TArray<FPackKind>> WithThoseWhoWait = []
		{
			TArray<TArray<FPackKind>> Every;
			constexpr int32 Many = UE_ARRAY_COUNT(Instead);
			for (int32 On = 0; On < (1 << Many); ++On)
			{
				TArray<FPackKind>& Kinds = Every.Add_GetRef(DeathKinds);
				for (FPackKind& Kind : Kinds)
				{
					for (int32 Which = 0; Which < Many; ++Which)
					{
						if ((On & (1 << Which)) != 0 && Kind.Creature == Instead[Which].Key)
						{
							Kind.Creature = Instead[Which].Value;
							break;
						}
					}
				}
			}
			return Every;
		}();
		return WithThoseWhoWait[(bTheUnburiedIsPlaced ? 1 : 0) + (bThePallbearerIsPlaced ? 2 : 0) + (bTheNailerIsPlaced ? 4 : 0)
								 + (bTheWalkingGraveIsPlaced && FloorNumber >= WalkingGraveFromFloor ? 8 : 0)];
	}
	// THE VOID HAS THE RIFT DUELIST THERE, since 2026-12-21: the first of its three creatures, "and Demonic creatures fill
	// the rest" (the Void plan the owner approved that day). ITS PLACE IN THE HELLHOUND'S GROUP is a judgement: it is
	// what the Hellhound is there, a fast creature that comes at the player out of the pack.
	//
	// AND A SIXTH KIND, THREE VOIDLINGS, since step 5b the same day, the coordinating session's ruling: the owner's plan
	// names a small voidling among the Void's own creatures, and it takes no other kind's place. THREE, because five that
	// cling is the most there can be: one group left alone costs the player 18% and not everything at once.
	if (Cataclysm == ECataclysmType::Void)
	{
		static const TArray<FPackKind> VoidKinds =
			AndAGroupOf(WithTheHellhoundsGroupGivenTo(ECataclysmDungeonCreature::RiftDuelist),
						{ ECataclysmDungeonCreature::Voidling, 3, 1.0f });
		// AND SINCE 2026-12-24 THE GORGE AND THE SPLINTERER, each only where its switch is on (`bTheGorgeIsPlaced`).
		const auto WithTheTwo = [](bool bGorge, bool bSplinterer)
		{
			using ECreature = ECataclysmDungeonCreature;
			TArray<FPackKind> Kinds = VoidKinds;
			for (FPackKind& Kind : Kinds)
			{
				if (bGorge && Kind.Creature == ECreature::Brute)
				{
					Kind = { ECreature::Gorge, 1, Kind.Weight };
				}
				else if (bSplinterer && Kind.Creature == ECreature::CorruptedSentinel)
				{
					Kind = { ECreature::Splinterer, 1, Kind.Weight };
				}
				else if (bGorge && bSplinterer && Kind.Creature == ECreature::AbyssalWarden)
				{
					Kind = { ECreature::Gorge, 2, Kind.Weight, ECreature::Splinterer };
				}
				else if (bGorge && bSplinterer && Kind.Creature == ECreature::Imp)
				{
					// TWO GROUPS OF THREE, at two spots of one room.
					Kind = { ECreature::Voidling, 3, Kind.Weight, ECreature::Count, 2 };
				}
			}
			return Kinds;
		};
		static const TArray<FPackKind> WithThoseWhoWait[] = {
			VoidKinds, WithTheTwo(true, false), WithTheTwo(false, true), WithTheTwo(true, true) };
		return WithThoseWhoWait[(bTheGorgeIsPlaced ? 1 : 0) + (bTheSplintererIsPlaced ? 2 : 0)];
	}
	// WAR DRAWS SQUADS, NOT KINDS OF GROUP (`WarSquadMembers`), since War creature squads slice S1 (2026-12-12). Its
	// roster is empty so nothing can draw a Demonic group for a War floor by asking here.
	if (Cataclysm == ECataclysmType::War)
	{
		static const TArray<FPackKind> NoKinds;
		return NoKinds;
	}
	return PackKinds();
}

namespace
{
	/**
	 * How far a Succubus's aura reaches, in cells.
	 *
	 * DERIVED FROM THE TWO NUMBERS IT DEPENDS ON rather than written down. The
	 * aura is 800 cm and a cell is 400 cm, so it reaches two cells; changing
	 * either constant moves this without anyone remembering to.
	 *
	 * NAMED FOR THIS FILE even though it sits in an anonymous namespace, because
	 * a unity build merges those into one namespace too and two files declaring
	 * `AuraCells` would collide.
	 */
	constexpr int32 CataclysmPopulationSuccubusAuraCells = static_cast<int32>(
		ACataclysmSuccubusCharacter::DominionRadiusCm
			/ FCataclysmFloorGenerator::CellSizeCm);

	static_assert(CataclysmPopulationSuccubusAuraCells >= 1,
		"A Succubus that cannot reach the next cell cannot buff anything, and "
		"the escort rule below would have nowhere legal to stand.");

	/** Draws one kind of group, by weight, from the roster of the dungeon's Cataclysm. */
	const FCataclysmFloorPopulator::FPackKind& CataclysmDrawPackKind(
		const TArray<FCataclysmFloorPopulator::FPackKind>& Kinds, FRandomStream& Stream)
	{
		float Total = 0.0f;
		for (const FCataclysmFloorPopulator::FPackKind& Kind : Kinds)
		{
			Total += FMath::Max(0.0f, Kind.Weight);
		}

		float Roll = Stream.FRandRange(0.0f, Total);
		for (const FCataclysmFloorPopulator::FPackKind& Kind : Kinds)
		{
			Roll -= FMath::Max(0.0f, Kind.Weight);
			if (Roll <= 0.0f)
			{
				return Kind;
			}
		}

		// Only reachable when every weight is zero, or when the roll lands
		// exactly on the end. The last entry is as good an answer as any.
		return Kinds.Last();
	}

	/**
	 * The free walkable cells nearest a group's middle, nearest first, each with
	 * how far it is.
	 *
	 * NEAREST BY WALKING, not by straight line, because the distances handed in
	 * came from a breadth-first search across walkable cells. So a cell on the
	 * far side of a wall is far away even when it is one metre off, and a group
	 * never has a member standing in the next room.
	 *
	 * SORTED BY DISTANCE AND THEN BY CELL INDEX. `TArray::Sort` is not stable, so
	 * two cells at the same distance would otherwise come out in an order that
	 * depends on the sort rather than on the floor, and the same seed would stop
	 * giving the same floor.
	 */
	TArray<TPair<int32, int32>> CataclysmCellsNear(const TArray<int32>& FromSite,
												   const TArray<int32>& FromEntrance,
												   const TSet<int32>& Occupied,
												   int32 MostCellsAway,
												   int32 LeastCellsFromEntrance)
	{
		TArray<TPair<int32, int32>> Found;
		for (int32 Index = 0; Index < FromSite.Num(); ++Index)
		{
			const int32 Away = FromSite[Index];
			if (Away == INDEX_NONE || Away > MostCellsAway || Occupied.Contains(Index))
			{
				continue;
			}

			// THE KEEP-OUT AROUND THE ENTRANCE APPLIES TO EVERY CREATURE, not
			// only to the middle of its group. A group whose middle is eight
			// cells from the entrance could otherwise reach back to five, which
			// is inside the distance these creatures notice a target from.
			const int32 FromWayIn = FromEntrance[Index];
			if (FromWayIn == INDEX_NONE || FromWayIn < LeastCellsFromEntrance)
			{
				continue;
			}

			Found.Add(TPair<int32, int32>(Away, Index));
		}

		Found.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B)
		{
			return (A.Key != B.Key) ? (A.Key < B.Key) : (A.Value < B.Value);
		});

		return Found;
	}

	/**
	 * The walkable cell a wave gathers on: the one furthest from the entrance,
	 * walked.
	 *
	 * THE FURTHEST RATHER THAN A DRAWN ONE, so the wave stands at the far end of
	 * the arena and the player walks in to meet it. On an Arena floor -- which
	 * is what a Horde dungeon carves, see `FCataclysmDungeonFloorRules::LayoutFor`
	 * -- that is at or beside the way down, so clearing the wave and taking the
	 * stairs are the same walk.
	 *
	 * TIES GO TO THE LOWER CELL INDEX, which is why the comparison is strict.
	 * Several cells are usually equally far on an open floor, and taking a
	 * different one on a different run would break the promise that the same
	 * seed gives the same floor.
	 */
	int32 CataclysmPopulationWaveSite(const TArray<int32>& FromEntrance)
	{
		int32 Site = INDEX_NONE;
		int32 Furthest = -1;
		for (int32 Index = 0; Index < FromEntrance.Num(); ++Index)
		{
			if (FromEntrance[Index] != INDEX_NONE && FromEntrance[Index] > Furthest)
			{
				Furthest = FromEntrance[Index];
				Site = Index;
			}
		}
		return Site;
	}
}

bool FCataclysmFloorPopulator::IsOpenFloorBetween(const FCataclysmFloorPlan& Plan, FIntPoint From, FIntPoint To)
{
	// EIGHT LOOKS A CELL, so a corner that is only just cut is seen.
	const FIntPoint Way = To - From;
	const int32 Looks = 8 * FMath::Max3(FMath::Abs(Way.X), FMath::Abs(Way.Y), 1);
	for (int32 Look = 0; Look <= Looks; ++Look)
	{
		const double Along = static_cast<double>(Look) / Looks;
		if (!Plan.IsFloor(From + FIntPoint(FMath::RoundToInt(Way.X * Along), FMath::RoundToInt(Way.Y * Along))))
		{
			return false;
		}
	}
	return true;
}

int32 FCataclysmFloorPopulator::FindsASecondSpot(const FCataclysmFloorPlan& Plan, int32 Site, const TArray<int32>& FromSite,
												 const TArray<int32>& FromEntrance, TFunctionRef<bool(int32)> MayHoldAGroup)
{
	int32 Best = INDEX_NONE;
	int32 BestDiffers = -1;
	for (int32 Index = 0; Index < FromSite.Num(); ++Index)
	{
		if (FromSite[Index] < LeastCellsBetweenPacks || FromSite[Index] > MostCellsToTheSecondSpot
			|| FromEntrance[Index] < LeastCellsFromEntranceOn(Plan.Layout))
		{
			// `INDEX_NONE`, which is nowhere to walk to, is less than both.
			continue;
		}
		// TIES GO TO THE LOWER CELL INDEX, so the same seed gives the same floor.
		const int32 Differs = FMath::Abs(FromEntrance[Index] - FromEntrance[Site]);
		if (Differs > BestDiffers && MayHoldAGroup(Index) && IsOpenFloorBetween(Plan, Plan.CellAt(Site), Plan.CellAt(Index)))
		{
			Best = Index;
			BestDiffers = Differs;
		}
	}
	return Best;
}

FCataclysmFloorPopulation FCataclysmFloorPopulator::Populate(
	const FCataclysmFloorPlan& Plan, float Scale,
	const FCataclysmFloorBrief& Brief, const TSet<FIntPoint>& AlsoNoCreatureOn)
{
	FCataclysmFloorPopulation Out;

	// AND NONE ON A ROAD BETWEEN TWO ISLANDS: a road is for walking and an island for fighting, the coordinating session's
	// rule of 2026-12-25. It allows three on one; none is the simpler and keeps every group together. No other layout has
	// such a road.
	TSet<FIntPoint> NoCreatureOn = AlsoNoCreatureOn;
	for (int32 Index = 0; Index < Plan.Islands.Cells.Num(); ++Index)
	{
		if (Plan.Islands.Cells[Index] == ECataclysmIslandCell::Road)
		{
			NoCreatureOn.Add(Plan.CellAt(Index));
		}
	}
	// NOR ON A CELL OF DEATH'S VILLAGE ON WHOSE MIDDLE SOMETHING STANDS and through which the only way leads: it stays ground,
	// and whoever was put there would stand in a grave or a cart. 2026-12-31.
	for (int32 Index = 0; Index < Plan.Village.Cells.Num(); ++Index)
	{
		if (Plan.Village.Cells[Index] == ECataclysmVillageCell::Barred)
		{
			NoCreatureOn.Add(Plan.CellAt(Index));
		}
	}
	// NOR WHERE THE WIDEST WOULD STAND IN SOMETHING of the Void's town: in a group on its open ground, in a barrel at a wall; or in a group on War's field. 2027-01-01.
	NoCreatureOn.Append(Plan.BarredCells);

	if (!Plan.IsBuilt())
	{
		// A floor with nothing to stand on holds nothing. Answering with an empty
		// population rather than failing is what lets a caller populate without
		// first asking whether there is a floor.
		return Out;
	}

	// A HORDE WAVE KEEPS ITS SIZE IN THE SMALLER ARENA, issue #3020: an arena
	// floor is about half the area of an ordinary one, so a wave placed on it
	// asks for `FCataclysmFloorGenerator::ArenaWaveDensityMultiplier` times the
	// ordinary density. A WAVE ON AN ARENA AND NOTHING ELSE, the coordinating
	// session's ruling of 2026-12-02 (option C): in play an arena is only ever a
	// Horde floor, whose wave walks in, so this is the whole of what play crowds.
	// ANY WAVE, walking in or gathered, so a Horde wave and the same arena's
	// gathered wave ask for the same count, which
	// `Cataclysm.DungeonMode.AHordeWaveIsHalfWhatTheArenaWouldPlaceOtherwise`
	// compares. An arena populated as separate encounters, which only the console
	// and the tests make, is not crowded: with its pack spacing on it cannot hold
	// twice the density (a copy of this function measured 120 of 120 such arenas
	// short, the worst at 0.370). An ordinary floor is not crowded.
	const float Crowding = (Plan.Layout == ECataclysmFloorLayout::Arena && Brief.bOneWave)
		? FCataclysmFloorGenerator::ArenaWaveDensityMultiplier
		: 1.0f;
	// LAVA ISLANDS HAVE FEWER WALKED CELLS THAN HALLS and hold as many creatures, so they stand a little closer. 2026-12-26.
	// AND SO DOES DEATH'S VILLAGE, which has fewer still. 2026-12-31. AND WAR'S BATTLEFIELD, 876 of them. 2027-01-01.
	const float OnIslands = Plan.Layout == ECataclysmFloorLayout::LavaIslands ? LavaIslandsCrowding
		: Plan.Layout == ECataclysmFloorLayout::DeathVillage ? DeathVillageCrowding
		: Plan.Layout == ECataclysmFloorLayout::WarField ? WarFieldCrowding : 1.0f;
	// THE ENTRANCE KEEP-OUT FOR THIS LAYOUT: six cells on an arena, eight elsewhere. Issue #3020; see the header.
	const int32 KeepOut = LeastCellsFromEntranceOn(Plan.Layout);
	// AND MORE OR FEWER BY THE EMPIRE TREE AND THE CITY, `FCataclysmFloorBrief::EnemiesTimes`: HERE AND NOWHERE ELSE, for a
	// floor and for a Horde's wave. An outdoor floor takes what it has room for, as it always has (`FullSize`). 2027-01-01.
	const float Density =
		EnemiesPerWalkableCell * OnIslands * FMath::Max(0.0f, Scale) * Crowding * FMath::Max(0.0f, Brief.EnemiesTimes);
	// AS MANY AS THE SAME FIELD HAS WITHOUT THE SIEGE: the gun pits a weapons' floor opens are ground and hold nobody.
	const bool bOpenPits = Plan.Field.Siege == ECataclysmSiegePart::Weapons;
	int32 CellsOfPits = 0;
	for (const FIntRect& Pit : Plan.Field.Pits)
	{
		CellsOfPits += bOpenPits ? Pit.Area() : 0;
	}
	Out.Wanted = FMath::RoundToInt(static_cast<float>(Plan.FloorCount() - CellsOfPits) * Density);

	// HOW FAR EVERY CELL IS FROM WHERE THE PLAYER ARRIVES, walked. It answers two
	// questions at once: which cells are far enough from the entrance to put a
	// creature on, and which cells can be reached from the entrance at all. A
	// creature on a walkable cell the player cannot reach never enters the game.
	const TArray<int32> FromEntrance =
		CataclysmFloorDistancesFrom(Plan, Plan.Entrance);

	/** Cells with a creature standing on them. No cell holds two. */
	TSet<int32> Occupied;
	for (int32 Index = 0; bOpenPits && Index < Plan.Field.Cells.Num(); ++Index)
	{
		if (Plan.Field.Cells[Index] == ECataclysmFieldCell::Pit)
		{
			Occupied.Add(Index);
		}
	}

	// THE BOSS GOES DOWN FIRST, AND IT IS NOT PART OF THE DENSITY. "Every floor
	// ends with a boss fight" and "every dungeon has a boss on the final floor"
	// both put it at the way down, so it stands on the exit cell and that cell
	// is then taken -- no ordinary creature is placed on top of it.
	//
	// BEFORE THE EARLY RETURN BELOW, so a floor whose density asks for nothing
	// still gets its boss. `Cataclysm.DungeonEnemyScale 0` empties a floor and
	// walking a boss fight with nothing else on the floor is what that should
	// give on a boss floor.
	//
	// IT DRAWS NO NUMBERS. The stream is created after this, so an Elite
	// dungeon's ordinary creatures are drawn from the same numbers a plain
	// dungeon's are.
	//
	// IN ITS BOSS ROOM WHEN THE FLOOR HAS ONE, issue #3047: on the room's boss spot, which is the stairs, against the
	// room's far wall. A plan with no boss room puts it on the exit, as before.
	//
	// ON WAR IT IS THE CHAMPION, A CENTURION AT THE BOSS RUNG, AND A SQUAD GUARDS IT (War creature squads slice S2,
	// 2026-12-12). `docs/Proposal_War_Creatures.md`, "The boss floor's guard": "a squad whose leader is a Champion at the
	// Boss rung". Not on War's Cataclysm boss arena, which is the Warlord's. The guard is placed below.
	const bool bWarFloorBoss = Brief.bBossAtTheExit && !Brief.bArena && Brief.Cataclysm == ECataclysmType::War;
	FIntPoint BossCell(-1, -1);
	int32 WarBossAt = INDEX_NONE;
	if (Brief.bBossAtTheExit)
	{
		BossCell = (Plan.HasBossRoom() && Plan.IsFloor(Plan.BossSpot)) ? Plan.BossSpot : Plan.Exit;
		const int32 BossIndex = Plan.IndexOf(BossCell);
		if (BossIndex != INDEX_NONE && Plan.IsFloor(BossCell))
		{
			FCataclysmEnemyPlacement Boss;
			Boss.Cell = BossCell;
			Boss.Creature = ECataclysmDungeonCreature::Gatekeeper;
			Boss.bFloorBoss = true;
			if (bWarFloorBoss)
			{
				Boss.Creature = ECataclysmDungeonCreature::Centurion;
				Boss.Rung = ACataclysmEnemyCharacter::FirstBossRarityStep;
				WarBossAt = Out.Enemies.Num();
			}
			// ON THE DEMONIC CATACLYSM IT IS THE ABYSSAL WARDEN AT THE BOSS RUNG, approved by the owner on 2026-12-23. Not in
			// the arena, which is the Psyker's. The other Cataclysms keep the Gatekeeper until their own bosses are built.
			else if (!Brief.bArena && Brief.Cataclysm == ECataclysmType::Demonic)
			{
				Boss.Creature = ECataclysmDungeonCreature::AbyssalWarden;
				Boss.Rung = ACataclysmEnemyCharacter::FirstBossRarityStep;
			}

			// `Pack` IS `INDEX_NONE` HERE. A boss is not one of the groups the
			// floor is made of, so it is in no group and `PackCount` does not
			// count it -- EXCEPT ON WAR, where the guard's pack is given it below, so the guard's alert reaches it.
			Out.Enemies.Add(Boss);
			Occupied.Add(BossIndex);
		}
	}

	// AN ARENA OF A CATACLYSM DUNGEON HOLDS ITS BOSS AND NOTHING ELSE. Slice S3 of
	// `docs/Proposal_Cataclysm_Boss_Room.md`, 2026-12-04: one sealed room per active Cataclysm with its boss in it.
	// No group is placed and none is wanted, so this draws no numbers.
	if (Brief.bArena)
	{
		Out.Wanted = 0;
		return Out;
	}

	// THE BOSS ROOM HOLDS THE BOSS AND NOTHING ELSE, issue #3047, BUT ON WAR, WHERE ITS GUARD STANDS IN IT TOO (below):
	// its cells and its doorway are held as though a creature stood there, so no group and no Succubus is placed in it. IT DRAWS NO NUMBERS, and a plan with no boss
	// room adds nothing, so every other floor is placed exactly as before.
	if (Plan.HasBossRoom())
	{
		for (int32 Index = 0; Index < Plan.Cells.Num(); ++Index)
		{
			if (Plan.IsInBossRoomOrItsWall(Plan.CellAt(Index)))
			{
				Occupied.Add(Index);
			}
		}
	}

	// THE WAR CHAMPION'S GUARD, War creature squads slice S2 (2026-12-12), the coordinating session's rulings:
	// - A SQUAD DRAWN AS ANY SQUAD IS (Q3): its rung from `DrawWarSquadRung` under the next squad's index, its members
	//   and their rungs from `WarSquadMembers` as slice S1 places them, its own Centurion one rung up.
	// - IN THE BOSS ROOM, ON ITS FREE CELLS NEAREST THE BOSS (Q1). This changes the room for War only: #3047's "holds the
	//   boss and nothing else" was an implementation choice, the owner's words being "a boss room at the end of every
	//   floor guarding the stairs". A floor with no boss room puts the guard on the free cells nearest the exit, as close
	//   as a squad stands to its middle.
	// - THE FULL SQUAD, TRIMMED from the back only where too few cells are free (Q4); A WAVE places its leader and half
	//   its members, rounded up, as S1 halves a squad (Q5); the Champion is always placed.
	// - IT COUNTS TOWARD THE FLOOR'S CREATURES (Q2): its full size is the first thing `Budget` counts, so the floor's
	//   other squads are fewer by it. So a floor that wants none gets none: no guard where the density asks nothing.
	// - THE CHAMPION JOINS ITS PACK, so the squad's alert (S1) reaches it and its own reaches them.
	// Before the barred cells are held below, so it reads them itself; after the boss room is held, so it frees the
	// room's cells (not its doorway) for itself alone. IT DRAWS ONLY THE SQUAD'S RUNG, from `DrawWarSquadRung`'s own
	// stream, so the floor's main stream is untouched. It takes squad index 0, so a War boss floor's other squads draw
	// under indices one higher than before this slice.
	int32 GuardBudget = 0;
	int32 GuardPlaced = 0;
	if (WarBossAt != INDEX_NONE && Out.Wanted > 0)
	{
		TSet<int32> GuardMayNotStand;
		for (const int32 Taken : Occupied)
		{
			if (!Plan.IsInBossRoom(Plan.CellAt(Taken)) || Taken == Plan.IndexOf(BossCell))
			{
				GuardMayNotStand.Add(Taken);
			}
		}
		for (const FIntPoint& Barred : NoCreatureOn)
		{
			const int32 BarredIndex = Plan.IndexOf(Barred);
			if (BarredIndex != INDEX_NONE)
			{
				GuardMayNotStand.Add(BarredIndex);
			}
		}
		const TArray<int32> FromBoss = CataclysmFloorDistancesFrom(Plan, BossCell);
		TArray<TPair<int32, int32>> GuardCells;
		for (const TPair<int32, int32>& Cell :
			 CataclysmCellsNear(FromBoss, FromEntrance, GuardMayNotStand,
								Plan.HasBossRoom() ? Plan.Cells.Num() : MostCellsFromPackSite, KeepOut))
		{
			if (!Plan.HasBossRoom() || Plan.IsInBossRoom(Plan.CellAt(Cell.Value)))
			{
				GuardCells.Add(Cell);
			}
		}
		const int32 GuardRung = DrawWarSquadRung(Plan.Seed, Out.PackCount, Brief.CommonEnemiesRaised);
		const TArray<ECataclysmDungeonCreature> Guard = WarSquadMembers(GuardRung);
		const int32 GuardHere = FMath::Min(Guard.Num(), GuardCells.Num());
		const int32 GuardPack = Out.PackCount++;
		Out.PackSites.Add(BossCell);
		Out.Enemies[WarBossAt].Pack = GuardPack;
		GuardBudget = GuardHere;
		const int32 GuardStanding = Brief.bWaveWalksIn ? WarSquadInAWave(GuardHere) : GuardHere;
		for (int32 Member = 0; Member < GuardStanding; ++Member)
		{
			FCataclysmEnemyPlacement Placement;
			Placement.Cell = Plan.CellAt(GuardCells[Member].Value);
			Placement.Creature = Guard[Member];
			Placement.Pack = GuardPack;
			Placement.Rung = Member == 0 ? WarSquadLeaderRung(GuardRung) : GuardRung;
			Out.Enemies.Add(Placement);
			Occupied.Add(GuardCells[Member].Value);
			++GuardPlaced;
		}
	}

	// CELLS NO CREATURE MAY BE PLACED ON ARE HELD AS THOUGH ONE STOOD THERE. `CataclysmCellsNear` leaves out every
	// cell in `Occupied`, so no member of a group and no Succubus lands on one, and nothing else about the floor
	// changes: the plan is not touched, so the count wanted and the walking distances are what they were.
	//
	// AFTER THE BOSS, which stands on the exit whatever this set holds. IT DRAWS NO NUMBERS, and with an empty set
	// this loop does nothing, so an ordinary floor is placed exactly as before. Issues #1820 and #41.
	for (const FIntPoint& Barred : NoCreatureOn)
	{
		const int32 BarredIndex = Plan.IndexOf(Barred);
		if (BarredIndex != INDEX_NONE)
		{
			Occupied.Add(BarredIndex);
		}
	}

	if (Out.Wanted <= 0)
	{
		return Out;
	}

	FRandomStream Stream(
		FCataclysmFloorGenerator::SeedForFloor(Plan.Seed, PopulationSalt));

	TArray<int32> Candidates;
	Candidates.Reserve(Plan.FloorCount());
	for (int32 Index = 0; Index < FromEntrance.Num(); ++Index)
	{
		if (FromEntrance[Index] != INDEX_NONE
			&& FromEntrance[Index] >= KeepOut)
		{
			Candidates.Add(Index);
		}
	}

	// A WAVE IS ONE CROWD AND AN ORDINARY FLOOR IS SEVERAL ENCOUNTERS, and the
	// order the candidate cells are taken in is what decides which. Taken
	// nearest-the-wave-site first, the groups fill outward from one point and
	// stand together; taken shuffled, they land all over the floor.
	//
	// `LeastCellsBetweenPacks` IS THE OTHER HALF AND IT IS TURNED OFF BELOW.
	// Its own comment says it exists so "a floor reads as a series of encounters
	// rather than as one crowd that arrives together" -- a wave is that crowd,
	// so the rule that prevents one does not apply to it.
	// **AND A WAVE FORMS IN ONE OF TWO PLACES.** Around the outside of the floor
	// when it walks in, which is the project owner's rule for a Horde dungeon --
	// "all of the enemies spawning around the outside and rushing you" -- and
	// gathered at the far end when it does not. Both are one crowd; they differ
	// in where the crowd is, which is why they are two flags and not one.
	bool bOrdered = false;

	if (Brief.bOneWave && Brief.bWaveWalksIn)
	{
		// NEAREST THE RIM FIRST. The groups are filled in this order, so the
		// wave fills the outside of the floor and works inward, and a wave
		// smaller than the rim can hold never reaches the middle at all.
		//
		// `CataclysmFloorRimDistances` DEFINES THE OUTSIDE and nothing here
		// does. An arena is an ellipse with a wobbled edge, so the rim is not
		// a rectangle and cannot be read off the width and the height.
		const TArray<int32> FromRim = CataclysmFloorRimDistances(Plan);

		// **SHUFFLED FIRST, AND THE TIEBREAK IS THE SHUFFLE RATHER THAN THE
		// CELL INDEX.** Every cell on the rim is at distance zero, so breaking
		// the tie by index would take them in row-major order: a wave smaller
		// than the rim can hold would be placed along the TOP edge of the arena
		// and the rest of the rim would be empty. That is the same fault the
		// ordinary floor's shuffle exists to avoid, in its own words, and it is
		// not visible in a measurement of how far the wave stands from the rim
		// -- a wave bunched along one edge is on the rim too.
		//
		// STILL DETERMINISTIC. The stream comes from the floor's own seed, so
		// the same seed puts the same wave in the same places, and every rank is
		// distinct so the sort is total.
		for (int32 Last = Candidates.Num() - 1; Last > 0; --Last)
		{
			Candidates.Swap(Last, Stream.RandRange(0, Last));
		}

		TMap<int32, int32> Rank;
		Rank.Reserve(Candidates.Num());
		for (int32 Where = 0; Where < Candidates.Num(); ++Where)
		{
			Rank.Add(Candidates[Where], Where);
		}

		Candidates.Sort([&FromRim, &Rank](int32 A, int32 B)
		{
			const int32 OutA = FromRim[A] == INDEX_NONE ? MAX_int32 : FromRim[A];
			const int32 OutB = FromRim[B] == INDEX_NONE ? MAX_int32 : FromRim[B];
			return (OutA != OutB) ? (OutA < OutB) : (Rank[A] < Rank[B]);
		});

		bOrdered = true;
	}
	else if (Brief.bOneWave)
	{
		const int32 WaveIndex = CataclysmPopulationWaveSite(FromEntrance);
		if (WaveIndex != INDEX_NONE)
		{
			Out.WaveSite = Plan.CellAt(WaveIndex);
			const TArray<int32> FromWave =
				CataclysmFloorDistancesFrom(Plan, Out.WaveSite);

			// SORTED BY DISTANCE AND THEN BY CELL INDEX, because `TArray::Sort`
			// is not stable and a floor is full of cells that are equally far
			// from one point. Without the tiebreak the same seed would stop
			// giving the same floor.
			Candidates.Sort([&FromWave](int32 A, int32 B)
			{
				const int32 FarA = FromWave[A] == INDEX_NONE ? MAX_int32 : FromWave[A];
				const int32 FarB = FromWave[B] == INDEX_NONE ? MAX_int32 : FromWave[B];
				return (FarA != FarB) ? (FarA < FarB) : (A < B);
			});

			bOrdered = true;
		}
	}

	if (!bOrdered)
	{
		// SHUFFLED, AND NOT AS A FLOURISH. Taken in index order the candidates run
		// left to right and top to bottom, so every group would be placed in the top
		// rows until the count was met and the bottom of every floor would be empty.
		for (int32 Last = Candidates.Num() - 1; Last > 0; --Last)
		{
			Candidates.Swap(Last, Stream.RandRange(0, Last));
		}
	}

	// ON A FLOOR WITH AN OPEN EDGE, a town, a War field or lava islands, A GROUP STANDS WHERE THERE IS ROOM FOR A FIGHT: a free circle
	// of 12 metres, which is the cell and the eight round it. Those cells are asked first, in the order the shuffle gave
	// them, and a narrow place holds only a small group (below). 2026-12-23. IT DRAWS NO NUMBERS, and on every other layout nothing changes.
	const bool bOpenEdge = Plan.HasOpenEdge();
	const auto HasAFreeCircle = [&Plan](int32 Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				if (!Plan.IsFloor(Cell + FIntPoint(X, Y)))
				{
					return false;
				}
			}
		}
		return true;
	};
	// IN DEATH'S VILLAGE A CELL CAN BE FLOOR WITH A GRAVE OR A CART ON ITS MIDDLE (`ECataclysmVillageCell::Barred`), because the only way leads
	// through it: a Walking Grave, up to 3.5 metres wide, does not fit beside it. No other layout has such a cell. 2026-12-31.
	const auto SomethingStandsRound = [&Plan](int32 Index)
	{
		const FIntPoint Cell = Plan.CellAt(Index);
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			for (int32 X = -1; X <= 1; ++X)
			{
				if (Plan.Village.IsBarredAt(Plan.IndexOf(Cell + FIntPoint(X, Y))))
				{
					return true;
				}
			}
		}
		return false;
	};
	if (bOpenEdge && !bOrdered)
	{
		TArray<int32> InTheOpen;
		TArray<int32> InAStreet;
		for (const int32 Index : Candidates)
		{
			(HasAFreeCircle(Index) ? InTheOpen : InAStreet).Add(Index);
		}
		Candidates = MoveTemp(InTheOpen);
		Candidates.Append(InAStreet);
	}

	// ON A FLOOR OF WAR'S SIEGE THE FIRST SQUADS STAND WHERE THEY BELONG: on the ground kept for them in each strip, or, where the
	// weapons are, beside each weapon. The rest as on any field. IT DRAWS NO NUMBERS.
	if (Plan.Field.Siege == ECataclysmSiegePart::Army || bOpenPits)
	{
		TArray<FIntPoint> First;
		if (bOpenPits)
		{
			First = FCataclysmSiege::CrewSites(Plan, LeastCellsBetweenPacks);
		}
		else
		{
			for (const FIntRect& Squad : Plan.Field.Squads)
			{
				First.Add(FIntPoint((Squad.Min.X + Squad.Max.X) / 2, (Squad.Min.Y + Squad.Max.Y) / 2));
			}
		}
		for (int32 Which = First.Num() - 1; Which >= 0; --Which)
		{
			const int32 Index = Plan.IndexOf(First[Which]);
			if (Candidates.Remove(Index) > 0)
			{
				Candidates.Insert(Index, 0);
			}
		}
	}

	/** Cells too close to a group already placed to hold the middle of another. */
	TSet<int32> Claimed;

	// THE BRIEF AND NOT THE WAVE SITE. It was read off `WaveSite` until the
	// owner's rule of 2026-09-07 gave a wave a second place to form: a wave that
	// rings the rim has no single site, so a floor that asked for one would have
	// had the spacing rule turned back on and would have come out as separate
	// encounters after all.
	const bool bSpreadOut = !Brief.bOneWave;

	// A HORDE WAVE'S PACKS ARE HALF AS BIG, AND AS MANY. The owner's ruling of 2026-11-28, "Halve pack size (Rec.)"
	// (issue #2992; see `FCataclysmFloorBrief::HordeWavePackShare`). `Budget` counts what each pack would have placed at
	// its full size and is what stops the loop, so a wave has as many packs, on as many points of the rim, as a full
	// one; `Placed` counts the creatures put down. On every other floor the two are the same number.
	const bool bHalvePacks = Brief.bWaveWalksIn;
	// A WAR CHAMPION'S GUARD IS COUNTED FIRST (S2 ruling Q2); both are 0 on every other floor.
	int32 Placed = GuardPlaced;
	int32 Budget = GuardBudget;

	/** A group with room round it: what may still join it when the floor has no place for a further group. On lava islands, in
	 *  Death's village and on any floor that is given more enemies. */
	struct FRoomyGroup
	{
		int32 Site = 0;
		int32 Pack = 0;
		ECataclysmDungeonCreature Creature = ECataclysmDungeonCreature::Imp;
		int32 MayJoin = 0;
	};
	TArray<FRoomyGroup> Roomy;
	for (int32 Which = 0; Which < Candidates.Num() && Budget < Out.Wanted; ++Which)
	{
		const int32 SiteIndex = Candidates[Which];

		// NO GROUP'S MIDDLE ON A CELL NO CREATURE MAY STAND ON. Skipped before anything is claimed or drawn. The
		// candidates are shuffled exactly as they would be without the set, because the set is not read until here.
		// A floor with cells in the set is the same as the floor without them up to the first group that would
		// have stood on one, and may differ in every group after it. `Nearby[0]` below is still the site itself,
		// which the Succubus rule relies on.
		if (!NoCreatureOn.IsEmpty() && NoCreatureOn.Contains(Plan.CellAt(SiteIndex)))
		{
			continue;
		}

		// NOR IN THE BOSS ROOM OR ITS DOORWAY, which hold the boss alone, and on War its guard. Issue #3047. False on a
		// floor with none.
		if (Plan.IsInBossRoomOrItsWall(Plan.CellAt(SiteIndex)))
		{
			continue;
		}

		// ON AN ORDINARY FLOOR a group's middle may not stand within
		// `LeastCellsBetweenPacks` of one already placed, which is what spreads
		// the encounters out. IN A WAVE that rule is off and the only cell a
		// group may not start on is one that already holds a creature -- which
		// is also what keeps this loop cheap, because the crowd's own cells are
		// what it skips over as it grows outward.
		if (bSpreadOut ? Claimed.Contains(SiteIndex) : Occupied.Contains(SiteIndex))
		{
			continue;
		}

		// ONE BREADTH-FIRST SEARCH ANSWERS BOTH QUESTIONS this site raises: which
		// cells its own creatures stand on, and which cells are now too close for
		// the next group. Doing it twice would be two chances to disagree, which
		// is why `CataclysmFloorDistancesFrom` has one implementation and two
		// callers in the first place.
		const TArray<int32> FromSite =
			CataclysmFloorDistancesFrom(Plan, Plan.CellAt(SiteIndex));

		/** What this group alone claims: a group that moves takes it along. */
		TSet<int32> ItsOwnClaim;
		const auto ClaimRound = [&](const TArray<int32>& FromMiddle)
		{
			for (int32 Index = 0; Index < FromMiddle.Num(); ++Index)
			{
				if (FromMiddle[Index] != INDEX_NONE
					&& FromMiddle[Index] < LeastCellsBetweenPacks && !Claimed.Contains(Index))
				{
					Claimed.Add(Index);
					ItsOwnClaim.Add(Index);
				}
			}
		};
		if (bSpreadOut)
		{
			ClaimRound(FromSite);
		}

		TArray<TPair<int32, int32>> Nearby = CataclysmCellsNear(
			FromSite, FromEntrance, Occupied,
			MostCellsFromPackSite, KeepOut);

		// A WAR FLOOR'S GROUP IS A SQUAD (War creature squads slice S1, 2026-12-12): one rung drawn for the squad, its
		// size and make-up from that rung, the leader one rung up. Its full size counts toward the floor's creatures as
		// any group's does (ruling Q7), it is trimmed from the back of `WarSquadMembers` where fewer cells are free, a
		// wave places its leader and half its members (Q9), and no escort joins it (Q8).
		if (Brief.Cataclysm == ECataclysmType::War)
		{
			const int32 SquadRung = DrawWarSquadRung(Plan.Seed, Out.PackCount, Brief.CommonEnemiesRaised);
			const TArray<ECataclysmDungeonCreature> Squad = WarSquadMembers(SquadRung);
			const int32 SquadHere = FMath::Min(Squad.Num(), Nearby.Num());
			if (SquadHere <= 0)
			{
				continue;
			}
			const int32 SquadPlaced = bHalvePacks ? WarSquadInAWave(SquadHere) : SquadHere;
			Budget += SquadHere;
			const int32 SquadPack = Out.PackCount++;
			Out.PackSites.Add(Plan.CellAt(SiteIndex));
			for (int32 Member = 0; Member < SquadPlaced; ++Member)
			{
				FCataclysmEnemyPlacement Placement;
				Placement.Cell = Plan.CellAt(Nearby[Member].Value);
				Placement.Creature = Squad[Member];
				Placement.Pack = SquadPack;
				Placement.Rung = Member == 0 ? WarSquadLeaderRung(SquadRung) : SquadRung;
				// IN THE SIEGE'S ARMY NOBODY IS A COMMON: each of them is an Elite, and nobody else changes.
				Placement.Rung = Brief.Siege == ECataclysmSiegePart::Army ? FMath::Max(1, Placement.Rung) : Placement.Rung;
				Out.Enemies.Add(Placement);
				Occupied.Add(Nearby[Member].Value);
				++Placed;
			}
			continue;
		}

		// FROM THE ROSTER OF THE CATACLYSM THAT SENT THE DUNGEON, which is the Demonic seven for every one but Death and
		// War: `PackKindsFor`. Slice B3, 2026-11-25.
		const FPackKind& Kind = CataclysmDrawPackKind(PackKindsFor(Brief.Cataclysm, Brief.FloorNumber), Stream);

		// A WALKING GRAVE STANDS WHERE IT HAS ROOM, on the nearest cell of its group whose eight round it are floor: 6 metres to
		// each side, so at least 4 beside its body. WHERE THE GROUP HAS NO SUCH CELL A PALLBEARER STANDS ALONE IN ITS PLACE. It draws no numbers.
		// NOT A CELL TOO NEAR ANOTHER GROUP. The cell it takes is the group's middle from then on: Morale Break brings who fled back there.
		ECataclysmDungeonCreature Leads = Kind.Creature;
		int32 MiddleIndex = SiteIndex;
		if (Leads == ECataclysmDungeonCreature::WalkingGrave)
		{
			const int32 HasRoom = Nearby.IndexOfByPredicate([&](const TPair<int32, int32>& Near)
			{
				return HasAFreeCircle(Near.Value) && !SomethingStandsRound(Near.Value) && (!bSpreadOut || ItsOwnClaim.Contains(Near.Value));
			});
			if (HasRoom == INDEX_NONE)
			{
				Leads = ECataclysmDungeonCreature::Pallbearer;
			}
			else
			{
				// WHO JOINS IT STANDS NEAR IT, and not near where it did not fit.
				MiddleIndex = Nearby[HasRoom].Value;
				const TArray<int32> FromMiddle = CataclysmFloorDistancesFrom(Plan, Plan.CellAt(MiddleIndex));
				Nearby = CataclysmCellsNear(FromMiddle, FromEntrance, Occupied, MostCellsFromPackSite, KeepOut);
				if (bSpreadOut)
				{
					Claimed = Claimed.Difference(ItsOwnClaim);
					ItsOwnClaim.Reset();
					ClaimRound(FromMiddle);
				}
			}
		}
		// FEWER CELLS THAN THE GROUP WANTS MEANS A SMALLER GROUP. It does not
		// mean a creature standing in rock, and it does not mean the group is
		// abandoned: two Brutes in a corridor that fits one is one Brute.
		// NOR MORE THAN `MostInANarrowPlace` WHERE A FLOOR WITH AN OPEN EDGE HAS NO FREE CIRCLE.
		const int32 Asked = bOpenEdge && !HasAFreeCircle(SiteIndex) ? FMath::Min(Kind.Count, MostInANarrowPlace) : Kind.Count;
		const int32 FullHere = FMath::Min(Asked, Nearby.Num());
		if (FullHere <= 0)
		{
			continue;
		}
		// ROUNDED DOWN, AND NEVER BELOW ONE. The roster's packs are 10, 3, 2, 1 and 1, drawn with equal weight; the two
		// packs of one cannot be halved, so rounding the others down gives 5, 1, 1, 1 and 1, nine of seventeen, where
		// rounding half up would give ten of seventeen. Down is the nearer to half.
		// NOT ONE THAT HAS LOST HALF OF ITSELF ALREADY, its second group, nor a pair of two kinds, which would be one of them:
		// the coordinating session's ruling of 2026-12-24.
		const bool bHalved = bHalvePacks && (Kind.Groups == 1 || bSpreadOut) && Kind.LastOne == ECataclysmDungeonCreature::Count;
		const int32 HowManyHere = bHalved
			? FMath::Max(1, FMath::FloorToInt(static_cast<float>(FullHere) * FCataclysmFloorBrief::HordeWavePackShare))
			: FullHere;
		Budget += FullHere;

		const int32 Pack = Out.PackCount++;
		Out.PackSites.Add(Plan.CellAt(MiddleIndex));
		// IN DEATH'S VILLAGE TOO, whose courts and open places are what its islands are. 2026-12-31.
		// AND ON ANY FLOOR THE TREE OR THE CITY GIVES MORE ENEMIES, the halls included: groups stand four cells apart there, and
		// twelve such floors asked for half again as many had places for 1.35 times. A floor with no more is what it was. 2027-01-01.
		const bool bGroupsMayGrow = Plan.Layout == ECataclysmFloorLayout::LavaIslands
			|| Plan.Layout == ECataclysmFloorLayout::DeathVillage || (bSpreadOut && Brief.EnemiesTimes > 1.0f);
		if (bGroupsMayGrow && Kind.Count > 1 && HasAFreeCircle(SiteIndex))
		{
			Roomy.Add({SiteIndex, Pack, Kind.Creature, Kind.Count / 2});
		}

		for (int32 Member = 0; Member < HowManyHere; ++Member)
		{
			FCataclysmEnemyPlacement Placement;
			Placement.Cell = Plan.CellAt(Nearby[Member].Value);
			// THE OTHER KIND ONLY IN A WHOLE GROUP: one that is trimmed is of the first alone.
			Placement.Creature = Kind.LastOne != ECataclysmDungeonCreature::Count && Member == Kind.Count - 1
				? Kind.LastOne
				: Leads;
			Placement.Pack = Pack;

			Out.Enemies.Add(Placement);
			Occupied.Add(Nearby[Member].Value);
			++Placed;
		}

		// AND ITS SECOND GROUP AT ANOTHER SPOT OF THE SAME ROOM, for a kind that stands as two. With no such spot the first
		// stands alone and only it is counted, so another group is drawn for what is missing. NOT IN A WAVE, which is one
		// crowd with no two spots in it, for the same reason.
		if (Kind.Groups > 1 && bSpreadOut)
		{
			const int32 Second = FindsASecondSpot(Plan, SiteIndex, FromSite, FromEntrance, [&](int32 Index)
			{
				return !Claimed.Contains(Index) && !Occupied.Contains(Index)
					&& !Plan.IsInBossRoomOrItsWall(Plan.CellAt(Index));
			});
			if (Second != INDEX_NONE)
			{
				const TArray<int32> FromSecond = CataclysmFloorDistancesFrom(Plan, Plan.CellAt(Second));
				for (int32 Index = 0; Index < FromSecond.Num(); ++Index)
				{
					if (FromSecond[Index] != INDEX_NONE && FromSecond[Index] < LeastCellsBetweenPacks)
					{
						Claimed.Add(Index);
					}
				}
				const TArray<TPair<int32, int32>> There = CataclysmCellsNear(
					FromSecond, FromEntrance, Occupied, MostCellsFromPackSite, KeepOut);
				const int32 SecondPack = Out.PackCount++;
				Out.PackSites.Add(Plan.CellAt(Second));
				for (int32 Member = 0; Member < FMath::Min(Kind.Count, There.Num()); ++Member)
				{
					FCataclysmEnemyPlacement Placement;
					Placement.Cell = Plan.CellAt(There[Member].Value);
					Placement.Creature = Kind.Creature;
					Placement.Pack = SecondPack;
					Out.Enemies.Add(Placement);
					Occupied.Add(There[Member].Value);
					++Placed;
					++Budget;
				}
			}
		}

		// AND ONE GROUP IN FOUR IS JOINED BY A SUCCUBUS. See
		// `SuccubusEscortsOnePackIn` for why one is never placed on its own.
		if (Stream.RandRange(0, SuccubusEscortsOnePackIn - 1) != 0)
		{
			continue;
		}

		// IT MUST STAND WHERE ITS AURA COVERS THE GROUP, and that is a guarantee
		// rather than a hope. `Nearby[0]` is the middle of the group itself, at a
		// walking distance of zero, and a creature is always standing on it --
		// `HowManyHere` is at least one. Straight-line distance is never longer
		// than walking distance, so any cell within two steps of that middle is
		// within the aura's 8 metres of the creature standing there.
		//
		// TAKING THE NEXT FREE CELL WITHOUT THIS CHECK WOULD USUALLY WORK AND
		// SOMETIMES NOT. A group may spread three cells from its middle, which is
		// 12 metres, and the aura reaches 8.
		//
		// ONE CELL IS LOOKED AT AND NOT A RANGE OF THEM, because `Nearby` is
		// sorted by distance: the first cell the group did not take is the
		// nearest one left, so if that is beyond the aura then every later one is
		// too, and this group goes without.
		const int32 Spare = HowManyHere;
		if (Nearby.IsValidIndex(Spare) && !Occupied.Contains(Nearby[Spare].Value)
			&& Nearby[Spare].Key <= CataclysmPopulationSuccubusAuraCells)
		{
			FCataclysmEnemyPlacement Escort;
			Escort.Cell = Plan.CellAt(Nearby[Spare].Value);
			// THE SENDING CATACLYSM'S ESCORT: `EscortFor`. 2026-11-26.
			Escort.Creature = EscortFor(Brief.Cataclysm);
			Escort.Pack = Pack;

			Out.Enemies.Add(Escort);
			Occupied.Add(Nearby[Spare].Value);
			++Placed;
			++Budget;
		}
	}

	// WHO FOUND NO PLACE JOINS A GROUP THAT HAS ROOM, where groups may grow (`bGroupsMayGrow`, above). Ordered 2026-12-25 for lava islands. One more for each group in turn, of the group's own kind and as near its middle as the
	// others, until the floor has its number or each group has half as many again. One that stands alone stays alone, and so do the few in a narrow place. IT DRAWS NO NUMBERS.
	for (bool bJoined = true; bJoined && Budget < Out.Wanted;)
	{
		bJoined = false;
		for (FRoomyGroup& Group : Roomy)
		{
			if (Group.MayJoin <= 0 || Budget >= Out.Wanted)
			{
				continue;
			}
			const TArray<TPair<int32, int32>> Nearby = CataclysmCellsNear(
				CataclysmFloorDistancesFrom(Plan, Plan.CellAt(Group.Site)), FromEntrance, Occupied, MostCellsFromPackSite, KeepOut);
			if (Nearby.IsEmpty())
			{
				Group.MayJoin = 0;
				continue;
			}
			FCataclysmEnemyPlacement One;
			One.Cell = Plan.CellAt(Nearby[0].Value);
			One.Creature = Group.Creature;
			One.Pack = Group.Pack;
			Out.Enemies.Add(One);
			Occupied.Add(Nearby[0].Value);
			--Group.MayJoin;
			++Placed;
			++Budget;
			bJoined = true;
		}
	}

	// WHAT THE LOOP REACHED, NOT WHAT IT AIMED AT. Below `Out.Wanted` exactly when the loop ran out of candidates first.
	Out.FullSize = Budget;
	return Out;
}
