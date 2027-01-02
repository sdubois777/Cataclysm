// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorBrief.h"

#include "Character/CataclysmEnemyModifiers.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Empire/CataclysmSeedMix.h"
#include "Empire/CataclysmSurge.h"
#include "Math/RandomStream.h"

const TCHAR* FCataclysmDungeonFloorRules::UnstableDimensionsKey =
	TEXT("Chaos_Unstable_Dimensions");

const TCHAR* FCataclysmDungeonFloorRules::RealityTwisterKey =
	TEXT("Chaos_Reality_Twister");

const TCHAR* FCataclysmDungeonFloorRules::RuleOfChaosKey =
	TEXT("Chaos_Rule_of_Chaos");

namespace
{
	/**
	 * The stream a floor's own modifier draws come from.
	 *
	 * NAMED FOR THIS FILE even though it sits in an anonymous namespace, because
	 * Unreal merges a module's `.cpp` files into one translation unit and a
	 * unity build merges those namespaces too.
	 * `tools/tests/test_no_two_files_share_an_anonymous_helper.py` is what fails
	 * when two files declare the same helper.
	 */
	FRandomStream CataclysmFloorBriefStreamFor(int32 DungeonSeed, int32 FloorNumber)
	{
		const int32 FloorSeed =
			FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, FloorNumber);
		return FRandomStream(FCataclysmFloorGenerator::SeedForFloor(
			FloorSeed, FCataclysmDungeonFloorRules::ModifierSalt));
	}

	/**
	 * What a row is worth on this dungeon's floors: its danger score from the
	 * dungeon's pool, or from every built row, or nought when neither holds it.
	 */
	float CataclysmFloorBriefDangerOf(const FCataclysmDungeonIdentity& Dungeon, FName RowKey)
	{
		for (const TArray<FCataclysmDungeonModifier>* Rows : { &Dungeon.ModifierPool, &Dungeon.EveryBuiltModifier })
		{
			for (const FCataclysmDungeonModifier& Row : *Rows)
			{
				if (Row.RowKey == RowKey)
				{
					return Row.Danger;
				}
			}
		}
		return 0.0f;
	}

	/** The pool with everything these row keys name taken out of it. */
	TArray<FCataclysmDungeonModifier> CataclysmFloorBriefPoolWithout(
		const TArray<FCataclysmDungeonModifier>& Pool,
		const TArray<FName>& Already)
	{
		TArray<FCataclysmDungeonModifier> Left;
		Left.Reserve(Pool.Num());
		for (const FCataclysmDungeonModifier& Modifier : Pool)
		{
			if (!Already.Contains(Modifier.RowKey))
			{
				Left.Add(Modifier);
			}
		}
		return Left;
	}
}

// ---------------------------------------------------------------------------
// The rules
// ---------------------------------------------------------------------------

ECataclysmFloorLayout FCataclysmDungeonFloorRules::LayoutFor(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	// THE FLOOR NUMBER IS TAKEN AND NOT USED, and that is deliberate rather
	// than an oversight. Every rule in this file has the same signature so that
	// a rule which later does depend on the depth -- a Horde dungeon whose last
	// wave is fought somewhere else, say -- is a change inside one function
	// rather than a change to how the seam is called.
	(void)FloorNumber;

	// A CATACLYSM DUNGEON'S ARENAS ARE THE ROUND BOSS ROOM, every one but the three named below. Issue #3037,
	// 2026-12-04. Before the Horde rule, because a surge gives a Cataclysm dungeon a sub-type too, Horde among them.
	// DEATH'S ARENA IS THE WALLED GRAVEYARD, the room of its own boss fight (`docs/Proposal_Death_Cataclysm_Boss.md`;
	// the owner, 2026-12-09: "the death room to be a graveyard or something like that"). Asked of the ARENA'S Cataclysm
	// and not of the one that sent the dungeon, which may differ when several Cataclysms are active.
	// WAR'S ARENA IS THE OVAL COLOSSEUM (`docs/Proposal_War_Cataclysm_Boss.md`; the owner, 2026-12-09: "I thought the
	// war room would be like a colleseum or gladiator arena"), asked of the arena's Cataclysm in the same way.
	// THE VOID'S ARENA IS THE ROUND BLACK ROOM WITH FIVE SEALS (step 6 of the Void plan the owner approved on
	// 2026-12-21), asked of the arena's Cataclysm in the same way.
	if (Dungeon.bCataclysmArenas)
	{
		if (Dungeon.ArenaCataclysm == ECataclysmType::Death)
		{
			return ECataclysmFloorLayout::CataclysmGraveyard;
		}
		if (Dungeon.ArenaCataclysm == ECataclysmType::War)
		{
			return ECataclysmFloorLayout::CataclysmColosseum;
		}
		if (Dungeon.ArenaCataclysm == ECataclysmType::Void)
		{
			return ECataclysmFloorLayout::CataclysmNexusRoom;
		}
		return ECataclysmFloorLayout::CataclysmBossRoom;
	}

	// A HORDE DUNGEON'S WAVES ARE FOUGHT IN ONE OPEN ROOM. Slice S3, 2026-12-04, kept it so.
	if (Dungeon.SubType == ECataclysmDungeonSubType::Horde)
	{
		return ECataclysmFloorLayout::Arena;
	}

	// THE VOID'S TOWN, WAR'S FIELD AND DEMONIC'S ISLANDS, for a dungeon marked as one. Two in three of the ordinary dungeons
	// of each of the three are (`FCataclysmDungeon::PlaceItIsMadeAs`).
	if (Dungeon.Place == ECataclysmDungeonPlace::VoidTown)
	{
		return ECataclysmFloorLayout::VoidTown;
	}
	if (Dungeon.Place == ECataclysmDungeonPlace::WarField)
	{
		return ECataclysmFloorLayout::WarField;
	}
	if (Dungeon.Place == ECataclysmDungeonPlace::LavaIslands)
	{
		return ECataclysmFloorLayout::LavaIslands;
	}
	// AND DEATH'S SILENT VILLAGE, for two in three of Death's ordinary dungeons. 2026-12-31.
	if (Dungeon.Place == ECataclysmDungeonPlace::DeathVillage)
	{
		return ECataclysmFloorLayout::DeathVillage;
	}

	// ONE DUNGEON IN THREE IS A CAVERN, from the dungeon's seed, unless the layout was chosen by hand, the dungeon
	// needs Halls, or it was set to something other than Halls already. Issue #3036.
	if (!Dungeon.bLayoutChosenByHand && !Dungeon.bNeedsHalls && Dungeon.Layout == ECataclysmFloorLayout::Halls
		&& FCataclysmFloorGenerator::SeedForFloor(Dungeon.DungeonSeed, FCataclysmFloorBrief::CavernsSalt)
				% FCataclysmFloorBrief::CavernsOneDungeonIn
			== 0)
	{
		return ECataclysmFloorLayout::Caverns;
	}

	return Dungeon.Layout;
}

bool FCataclysmDungeonFloorRules::BossAtTheExit(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	// NO GATEKEEPER ON THE DARK FLOOR, WHATEVER ITS NUMBER AND WHATEVER THE SUB-TYPE. Issues #1820 and #41, ruled
	// 2026-10-09. The dark floor carries the number of the floor its stairs lead to, which may be the dungeon's
	// final floor; the boss stands on that floor and not on this one. The field is false for every other floor.
	if (Dungeon.bTheDarkFloor)
	{
		return false;
	}

	// EVERY ARENA OF A CATACLYSM DUNGEON HOLDS A BOSS, A ONE-ARENA DUNGEON'S INCLUDED: the arena is the boss's room.
	// Slice S3, 2026-12-04.
	if (Dungeon.bCataclysmArenas || Dungeon.SubType == ECataclysmDungeonSubType::Elite)
	{
		return true;
	}

	// THE SANDBOX'S FLOOR HAS NO BOTTOM TO PUT A BOSS ON: a floor opened without a dungeon of the empire counts as one
	// floor deep and its stairs go down for ever (`ACataclysmDungeonGameMode::IsOnTheLastFloor`). A DUNGEON OF THE EMPIRE
	// CUT TO ONE FLOOR HAS ITS FINAL BOSS THERE. The owner, 2026-12-27: "If you reduce the number of floors in a dungeon
	// to 1, they stop spawning bosses."
	if (Dungeon.TotalFloors < 1 || (Dungeon.TotalFloors == 1 && !Dungeon.bOfTheEmpire))
	{
		return false;
	}
	if (FloorNumber >= Dungeon.TotalFloors)
	{
		return true;
	}

	// AND A FALLEN CITY'S OTHER BOSSES, SPREAD EVENLY. Issue #1466, the owner's
	// answer of 2026-10-29: boss i of B at the exit of floor ceil(i x floors / B).
	// The last of them is the final floor, answered above; a count of one asks
	// nothing more. Held to one per floor.
	const int32 Count = FMath::Clamp(Dungeon.Bosses, 1, Dungeon.TotalFloors);
	for (int32 Boss = 1; Boss < Count; ++Boss)
	{
		if (SpreadFloorOf(Boss, Count, Dungeon.TotalFloors) == FloorNumber)
		{
			return true;
		}
	}

	// AND LORDS OF THE DEEP, the empire tree's, 2027-01-01: every other floor has its chance, drawn from the dungeon's own
	// seed and the floor's number, so a floor loaded again ends as it did. NOT IN A QUEST DUNGEON, whose floors end with a
	// goal of their own, nor in a Horde, whose floors are waves in one arena with no way down between them. The Cataclysm
	// boss dungeon and the Elite one have a boss on every floor and were answered above.
	if (Dungeon.FloorBossChance <= 0.0f || Dungeon.bQuest || Dungeon.SubType == ECataclysmDungeonSubType::Horde)
	{
		return false;
	}
	const int32 Seed = Dungeon.EdictSeed != 0 ? Dungeon.EdictSeed : Dungeon.DungeonSeed;
	return FRandomStream(CataclysmSeedMix::Mix(Seed, LordsOfTheDeepSalt, FloorNumber)).FRand() < Dungeon.FloorBossChance;
}

int32 FCataclysmDungeonFloorRules::SpreadFloorOf(int32 One, int32 Count, int32 TotalFloors)
{
	// CEIL(ONE x FLOORS / COUNT), the Fallen City's spread of issue #1466, and since issue #51 a Rift's altars'.
	return Count >= 1 ? FMath::DivideAndRoundUp(One * TotalFloors, Count) : 0;
}

int32 FCataclysmDungeonFloorRules::RiftAltarFloor(int32 TotalFloors, int32 Altar)
{
	// NO FLOOR, OR NO SUCH ALTAR: none. A dungeon with no floor count is the sandbox's, which no Rift is.
	if (TotalFloors < 1 || Altar < 1 || Altar > RiftAltars)
	{
		return 0;
	}

	// AT MOST ONE A FLOOR, SPREAD EVENLY, as the Fallen City's bosses are; THE REST ON THE LAST FLOOR. Issue #51, the
	// owner's ruling of 2026-11-24: see the header for the reading.
	const int32 Spread = FMath::Min(RiftAltars, TotalFloors);
	return Altar <= Spread ? SpreadFloorOf(Altar, Spread, TotalFloors) : TotalFloors;
}

int32 FCataclysmDungeonFloorRules::RiftAltarsOnFloor(int32 TotalFloors, int32 FloorNumber)
{
	int32 Here = 0;
	for (int32 Altar = 1; Altar <= RiftAltars; ++Altar)
	{
		Here += (FloorNumber >= 1 && RiftAltarFloor(TotalFloors, Altar) == FloorNumber) ? 1 : 0;
	}
	return Here;
}

int32 FCataclysmDungeonFloorRules::RiftAltarsAboveFloor(int32 TotalFloors, int32 FloorNumber)
{
	int32 Above = 0;
	for (int32 Altar = 1; Altar <= RiftAltars; ++Altar)
	{
		const int32 Floor = RiftAltarFloor(TotalFloors, Altar);
		Above += (Floor >= 1 && Floor < FloorNumber) ? 1 : 0;
	}
	return Above;
}

int32 FCataclysmDungeonFloorRules::NextRiftAltarFloorAfter(int32 TotalFloors, int32 FloorNumber)
{
	// THE ALTARS ARE IN FLOOR ORDER, altar i never above altar i + 1, so the first one deeper is the next.
	for (int32 Altar = 1; Altar <= RiftAltars; ++Altar)
	{
		const int32 Floor = RiftAltarFloor(TotalFloors, Altar);
		if (Floor > FloorNumber)
		{
			return Floor;
		}
	}
	return 0;
}

int32 FCataclysmDungeonFloorRules::SeedOnTheDarkFloor(int32 DungeonSeed)
{
	return FCataclysmFloorGenerator::SeedForFloor(DungeonSeed, DarkFloorSalt);
}

bool FCataclysmDungeonFloorRules::OneWave(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	(void)FloorNumber;
	// AN ARENA HOLDS ITS BOSS AND NO WAVE, whatever sub-type the dungeon carries. Slice S3, 2026-12-04.
	return !Dungeon.bCataclysmArenas && Dungeon.SubType == ECataclysmDungeonSubType::Horde;
}

bool FCataclysmDungeonFloorRules::WaveWalksIn(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	(void)FloorNumber;

	// EVERY WAVE OF A HORDE DUNGEON WALKS IN, THE FIRST INCLUDED. The owner's
	// rule names no exception, and a first wave that stood waiting while every
	// later one arrived would read as two different dungeons. NONE ON AN ARENA, which holds no wave. Slice S3.
	return !Dungeon.bCataclysmArenas && Dungeon.SubType == ECataclysmDungeonSubType::Horde;
}

bool FCataclysmDungeonFloorRules::SameArenaAsLastFloor(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	// FLOOR 1 CARVES THE ARENA AND THE REST ARE WAVES INTO IT. There is no
	// floor before the first for it to be the same space as, so the rule is
	// false there however deep the dungeon is. AND EACH ARENA OF A CATACLYSM DUNGEON IS ITS OWN ROOM, reached by the
	// stairs of the one before. Slice S3, 2026-12-04.
	return !Dungeon.bCataclysmArenas && Dungeon.SubType == ECataclysmDungeonSubType::Horde && FloorNumber > 1;
}

int32 FCataclysmDungeonFloorRules::CarvedAsFloorNumber(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	// EVERY FLOOR OF A HORDE DUNGEON IS FLOOR 1'S ARENA. The floor number still
	// decides the modifiers, the wave and the day spent; it decides nothing
	// about the shape of the space, because there is only one space. A CATACLYSM DUNGEON'S ARENAS ARE EACH CARVED FOR
	// THEIR OWN FLOOR. Slice S3, 2026-12-04.
	if (!Dungeon.bCataclysmArenas && Dungeon.SubType == ECataclysmDungeonSubType::Horde)
	{
		return 1;
	}

	return FloorNumber;
}

float FCataclysmDungeonFloorRules::SightRadiusMultiplierFor(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	(void)FloorNumber;

	// NOT ON AN ARENA, which holds its boss and no wave. Slice S3, 2026-12-04.
	if (!Dungeon.bCataclysmArenas && Dungeon.SubType == ECataclysmDungeonSubType::Horde)
	{
		return HordeSightRadiusMultiplier;
	}

	// ONE AND NOT ZERO. A multiplier of zero would mean a creature that notices
	// nothing at all, which is what every other dungeon would get if this
	// answered with a default-constructed float.
	return 1.0f;
}

int32 FCataclysmDungeonFloorRules::NextWaveArrivesAtOrBelow(int32 WaveSpawned)
{
	if (WaveSpawned <= 0)
	{
		return 0;
	}

	// FLOORED, WHICH IS WHAT "10% OR LESS REMAINING" MEANS. See the header: for
	// seven creatures a tenth is 0.7, one survivor is 14.3% of the wave, and
	// 14.3% is not 10% or less -- so the answer is zero and the wave has to be
	// finished off. `FloorToInt` on a non-negative number is the same as
	// truncation, and the guard above is what keeps it non-negative.
	const int32 Threshold = FMath::FloorToInt(
		static_cast<float>(WaveSpawned) * NextWaveAtFractionRemaining);

	// NEVER MORE THAN THE WAVE ITSELF. A fraction above 1 would otherwise mean
	// a wave that is finished the moment it arrives, and every wave of the
	// dungeon would cascade in one frame.
	return FMath::Clamp(Threshold, 0, WaveSpawned);
}

FName FCataclysmDungeonFloorRules::RoomModifierOf(ECataclysmType ArenaCataclysm)
{
	return ArenaCataclysm == ECataclysmType::Death ? FName(UCataclysmDungeonModifierEffects::NecroticGroundKey)
												   : FName(NAME_None);
}

TArray<FName> FCataclysmFloorBrief::ModifiersTheRunRolled() const
{
	TArray<FName> Out = Modifiers;
	if (bArena)
	{
		const FName Room = FCataclysmDungeonFloorRules::RoomModifierOf(ArenaCataclysm);
		if (!Room.IsNone())
		{
			Out.Remove(Room);
		}
	}
	return Out;
}

void FCataclysmDungeonFloorRules::ModifiersFor(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber,
	TArray<FName>& OutModifiers, float& OutScore, FName* OutTwistedIn, FName* OutEveryCreatureModifier,
	int32* OutRuleOfChaosChange)
{
	// RULE 1. An ordinary dungeon's floor carries the dungeon's own modifiers,
	// and so does every floor of a dungeon whose pools were never filled.
	OutModifiers = Dungeon.Modifiers;
	OutScore = Dungeon.ModifierScore;
	if (OutTwistedIn)
	{
		*OutTwistedIn = NAME_None;
	}
	if (OutEveryCreatureModifier)
	{
		*OutEveryCreatureModifier = NAME_None;
	}
	if (OutRuleOfChaosChange)
	{
		*OutRuleOfChaosChange = RuleOfChaosNoChange;
	}

	// AN ARENA CARRIES NO MODIFIER, the dungeon's own included, and so no floor object, which every modifier row that
	// has one places. The coordinating session's ruling of 2026-12-04 for slice S3: the boss's own objects are part of
	// the boss, and the run's counters (Starvation Curse's stacks and the like) stay as they are, because nothing here
	// touches them.
	//
	// BUT THE DEATH ARENA'S ROOM CARRIES NECROTIC GROUND OF ITSELF, at a score of 0: the owner's ruling of 2026-12-09
	// (`RoomModifierOf`). It is the one row, so it is the only floor rule the room runs.
	if (Dungeon.bCataclysmArenas)
	{
		OutModifiers.Reset();
		OutScore = 0.0f;
		const FName Room = RoomModifierOf(Dungeon.ArenaCataclysm);
		if (!Room.IsNone())
		{
			OutModifiers.Add(Room);
		}
		return;
	}

	FRandomStream Stream =
		CataclysmFloorBriefStreamFor(Dungeon.DungeonSeed, FloorNumber);

	// RULES 2 AND 4 DRAW DUNGEON ROWS, SO A DUNGEON WHOSE POOLS WERE NEVER FILLED SKIPS THEM; rule 3 draws an enemy
	// modifier from its own table and still runs. Until 2026-10-01 this was a `return`, when rule 3 drew a dungeon row
	// too.
	const bool bAnyDungeonPool = Dungeon.ModifierPool.Num() > 0 || Dungeon.EveryBuiltModifier.Num() > 0;

	// RULE 2. "Dungeon modifiers change every floor." The same number of them a
	// dungeon of this tier and sub-type carries, drawn again for this floor.
	if (bAnyDungeonPool && Dungeon.SubType == ECataclysmDungeonSubType::Volatile)
	{
		const int32 Count = UCataclysmDungeonModifierRules::CountFor(
			Dungeon.DifficultyTier, Dungeon.SubType);

		const TArray<FCataclysmDungeonModifier> Drawn =
			UCataclysmDungeonModifierRules::Draw(
				Dungeon.ModifierPool, Count, Stream);

		// A POOL THAT GAVE NOTHING LEAVES THE DUNGEON'S OWN LIST STANDING. It
		// can only happen when the count is zero or the pool is empty, and a
		// floor with no modifiers at all is a worse answer than the dungeon's.
		if (Drawn.Num() > 0)
		{
			OutModifiers = UCataclysmDungeonModifierRules::KeysOf(Drawn);
			OutScore = UCataclysmDungeonModifierRules::DangerOf(Drawn);
		}
	}

	// RULE 3, UNSTABLE DIMENSIONS, IS DRAWN LAST, BELOW, since 2026-10-01.

	// RULE 7. WHAT FINDS NO PLACE ON THE LAST FLOOR IS NOT ON IT, and is not paid for there. Before rule 4, which draws none of
	// them either.
	const bool bLeavesSomeOut = !Dungeon.NeverOnTheLastFloor.IsEmpty() && FloorNumber >= Dungeon.TotalFloors;
	if (bLeavesSomeOut)
	{
		for (const FName& Row : Dungeon.NeverOnTheLastFloor)
		{
			if (OutModifiers.Remove(Row) > 0)
			{
				OutScore = FMath::Max(0.0f, OutScore - CataclysmFloorBriefDangerOf(Dungeon, Row));
			}
		}
	}

	// RULE 6. AN ASCENDANT'S DIVINE EDICTS, since 2026-10-22: one on floor 1, one
	// more a floor, four from floor 4, never one already in force, each drawn
	// evenly on the dungeon's own stream so floor N holds floor N-1's. See
	// `UCataclysmDungeonModifierRules::EdictsOnFloor`. Here, before rule 4, so
	// Reality Twister leaves them out of what it may add.
	if (Dungeon.SubType == ECataclysmDungeonSubType::Ascendant)
	{
		const int32 EdictSeed = Dungeon.EdictSeed != 0 ? Dungeon.EdictSeed : Dungeon.DungeonSeed;
		for (const FName& Edict : UCataclysmDungeonModifierRules::EdictsOnFloor(EdictSeed, OutModifiers, FloorNumber))
		{
			OutModifiers.Add(Edict);
			OutScore += CataclysmFloorBriefDangerOf(Dungeon, Edict);
		}
	}

	// RULE 4. REALITY TWISTER, AS THE OWNER DECIDED ON 2026-09-26: "Each floor, one
	// random dungeon modifier from any Cataclysm is added, even one this dungeon
	// could not otherwise draw. It is replaced on the next floor."
	//
	// FROM EVERY ROW THAT DOES SOMETHING IN PLAY, not the dungeon's own pool, so
	// a Cataclysm this run is not facing can be drawn. NEVER REALITY TWISTER ITSELF
	// AND NEVER A ROW ALREADY IN FORCE, including rule 3's extra: this floor
	// carries Reality Twister, so leaving out what it carries leaves out both.
	// AFTER RULE 2 AND READING ITS RESULT, so a Volatile floor that drew this row is
	// twisted and one that did not is not.
	// ON THE SAME STREAM, so a floor always draws the same row and the next floor
	// draws again. ITS DANGER IS ADDED, so it counts toward this floor's creatures.
	if (bAnyDungeonPool && OutModifiers.Contains(FName(RealityTwisterKey)))
	{
		const TArray<FCataclysmDungeonModifier> Left =
			CataclysmFloorBriefPoolWithout(bLeavesSomeOut ? CataclysmFloorBriefPoolWithout(Dungeon.EveryBuiltModifier, Dungeon.NeverOnTheLastFloor)
														  : Dungeon.EveryBuiltModifier, OutModifiers);

		const TArray<FCataclysmDungeonModifier> Twisted =
			UCataclysmDungeonModifierRules::Draw(Left, 1, Stream);

		if (Twisted.Num() > 0)
		{
			OutModifiers.Append(UCataclysmDungeonModifierRules::KeysOf(Twisted));
			OutScore += UCataclysmDungeonModifierRules::DangerOf(Twisted);
			if (OutTwistedIn)
			{
				*OutTwistedIn = Twisted[0].RowKey;
			}
		}
	}

	// RULE 5. RULE OF CHAOS DRAWS ONE OF ITS THREE RULE CHANGES FOR THIS FLOOR. Issues #1820 and #41. The three were
	// approved by the owner on 2026-10-08 "for now"; see `RuleOfChaosKey`.
	// - FROM THE FLOOR'S FINAL LIST, after rules 2 and 4, so a Volatile floor that re-drew the row and a floor Reality
	//   Twister added it to both draw a change, and a floor without the row draws none.
	// - ON THE FLOOR'S OWN STREAM, as rule 4 draws, so the same dungeon seed and floor give the same change.
	// - EVEN BETWEEN THE THREE: one whole number from 1 to `RuleOfChaosChanges`.
	// - BEFORE RULE 3 AND WHETHER OR NOT THE CALLER ASKED FOR THE ANSWER, so the draw never depends on which pointers a
	//   caller passed. Rule 3 draws only when its pointer is given; a draw placed after it would move with that.
	//   ON A FLOOR CARRYING BOTH ROWS, rule 3's reality is therefore the stream's next draw after this one, and not
	//   the draw it was before this rule existed.
	// - NOT A DUNGEON ROW, so a dungeon whose pools were never filled still draws, as rule 3 does.
	// - IT ADDS NOTHING TO THE SCORE: the row's own danger is already in it.
	if (OutModifiers.Contains(FName(RuleOfChaosKey)))
	{
		const int32 ChangeDrawn = Stream.RandRange(1, RuleOfChaosChanges);
		if (OutRuleOfChaosChange)
		{
			*OutRuleOfChaosChange = ChangeDrawn;
		}
	}

	// RULE 3. "A new 'reality' is imposed, granting a new, random modifier to all enemies on the next floor." Corrected
	// 2026-10-01, as ruled under the owner's delegation:
	// - AN ENEMY MODIFIER, FROM THE GENERIC COLUMN ONLY: ten rows, all with behaviour, the same meaning on any creature.
	//   Given to every creature the floor places, by `ACataclysmDungeonGameMode::SpawnPlacedCreature`.
	// - NONE ON FLOOR 1, where no floor has been cleared; one on every floor from 2, a Horde wave included.
	// - DRAWN LAST, from the floor's final list, so an Unstable Dimensions that Reality Twister added imposes a reality
	//   too: the old judgement that it "adds nothing on that floor" held only while this rule added a dungeon row before
	//   rule 4. On the floor's own stream, so a floor always draws the same reality.
	// - IT ADDS NOTHING TO THE SCORE: a stronger creature, not more of them.
	if (OutEveryCreatureModifier && FloorNumber > 1 && OutModifiers.Contains(FName(UnstableDimensionsKey)))
	{
		const TArray<FName> Reality = UCataclysmEnemyModifiers::Draw(
			UCataclysmEnemyModifiers::LoadEnemyModifierTable(), FName(TEXT("Generic")), 1, Stream, TArray<FName>());
		if (Reality.Num() > 0)
		{
			*OutEveryCreatureModifier = Reality[0];
		}
	}
}

// ---------------------------------------------------------------------------
// The whole answer
// ---------------------------------------------------------------------------

FCataclysmFloorBrief FCataclysmDungeonFloorRules::BriefFor(
	const FCataclysmDungeonIdentity& Dungeon, int32 FloorNumber)
{
	const int32 Floor = FMath::Max(1, FloorNumber);

	FCataclysmFloorBrief Brief;
	Brief.FloorNumber = Floor;
	Brief.Layout = LayoutFor(Dungeon, Floor);
	// ONLY ON WAR'S FIELD, whose squads' places and gun pits it is about: a siege begun before it had one goes on as it was.
	Brief.Siege = Dungeon.bTheSiege && !Dungeon.bTheDarkFloor && Brief.Layout == ECataclysmFloorLayout::WarField
		? UCataclysmSurgeScheduler::SiegePartOfFloor(Floor) : ECataclysmSiegePart::None;
	Brief.bBossAtTheExit = BossAtTheExit(Dungeon, Floor);
	Brief.bOneWave = OneWave(Dungeon, Floor);
	Brief.bWaveWalksIn = WaveWalksIn(Dungeon, Floor);
	Brief.bSameArenaAsLastFloor = SameArenaAsLastFloor(Dungeon, Floor);
	Brief.CarvedAsFloorNumber = CarvedAsFloorNumber(Dungeon, Floor);
	Brief.SightRadiusMultiplier = SightRadiusMultiplierFor(Dungeon, Floor);
	ModifiersFor(Dungeon, Floor, Brief.Modifiers, Brief.ModifierScore, &Brief.TwistedIn,
				 &Brief.EveryCreatureModifier, &Brief.RuleOfChaosChange);
	// AND WHO SENT THE DUNGEON, for the roster the population pass draws from. Slice B3, 2026-11-25.
	Brief.Cataclysm = Dungeon.Cataclysm;
	// AND WHETHER IT IS AN ARENA, for the population pass. Slice S3, 2026-12-04.
	Brief.bArena = Dungeon.bCataclysmArenas;
	// AND WHOSE ARENA, on an arena only (`docs/Proposal_Death_Cataclysm_Boss.md`, 2026-12-10).
	Brief.ArenaCataclysm = Dungeon.bCataclysmArenas ? Dungeon.ArenaCataclysm : ECataclysmType::None;
	// AND THE SHARE OF ITS COMMONS THE TREE RAISES (Hunting Grounds, 2026-12-30), for every rank rolled on the floor.
	Brief.CommonEnemiesRaised = FMath::Clamp(Dungeon.CommonEnemiesRaised, 0.0f, 1.0f);
	// AND HOW MANY MORE OR FEWER ENEMIES IT HOLDS. 2027-01-01.
	Brief.EnemiesTimes = FMath::Max(0.0f, Dungeon.EnemiesTimes);

	return Brief;
}

FName FCataclysmDungeonFloorRules::CreatureDamageTypeFor(ECataclysmType Cataclysm)
{
	// NOBODY SENT IT: the creature keeps its class's own type. See the header for why "None" must not be written.
	if (Cataclysm == ECataclysmType::None)
	{
		return NAME_None;
	}
	return UCataclysmRoster::NameFor(Cataclysm);
}
