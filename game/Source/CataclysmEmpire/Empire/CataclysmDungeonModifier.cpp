// Copyright Stephen Dubois. All Rights Reserved.

#include "Empire/CataclysmDungeonModifier.h"
#include "Empire/CataclysmSeedMix.h"
#include "Empire/CataclysmSurge.h"

#include "HAL/IConsoleManager.h"

/** Pins the Corrupted Stalker's roll, 0 to 100: below 5 a dungeon carries it. Issue #1308. */
static TAutoConsoleVariable<float> CVarCorruptedStalkerRoll(
	TEXT("Cataclysm.CorruptedStalkerRoll"),
	-1.0f,
	TEXT("Pin the roll that decides whether a dungeon carries the Corrupted Stalker, 0 to 100: below 5 it does. ")
	TEXT("-1 rolls normally."),
	ECVF_Cheat);

int32 UCataclysmDungeonModifierRules::CountFor(
	int32 DifficultyTier, ECataclysmDungeonSubType SubType)
{
	// NOT CLAMPED FROM ABOVE. Eight is the highest tier the design has, and a
	// tier above it is a caller's mistake rather than a rung; clamping here as
	// well would hide it.
	//
	// THIS USED TO SAY `Begin` WAS WHERE A RUN'S TIER IS BOUNDED. It is not, and
	// never was: `UCataclysmEmpireRun::Begin` stores what it is given. The tier a
	// run takes FROM THE GAME is bounded, because
	// `ACataclysmGameMode::DifficultyTierFor` clamps before
	// `UCataclysmGameInstance::BeginEmpireRun` hands it over, and
	// `Cataclysm.EmpireBegin` clamps an argument typed at the console. A caller
	// that calls `Begin` directly can still pass anything, which is what the
	// clamp from below on the next line answers.
	const int32 Tier = FMath::Max(0, DifficultyTier);
	const int32 Base = Tier * ModifiersPerTier;

	return SubType == ECataclysmDungeonSubType::Sacrificial
		? Base * SacrificialMultiplier
		: Base;
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::PoolFor(
	const TArray<FCataclysmDungeonModifier>& All,
	const TArray<ECataclysmType>& Active)
{
	TArray<FCataclysmDungeonModifier> Pool;

	for (const FCataclysmDungeonModifier& Modifier : All)
	{
		// THE `Generic` COLUMN IS EXCLUDED BY THIS TEST AND NOT BY A SECOND ONE.
		// Its rows carry `None`, which is never in an active set. See the header.
		if (Active.Contains(Modifier.Cataclysm))
		{
			Pool.Add(Modifier);
		}
	}

	// SORTED, BECAUSE A `UDataTable` IS A MAP and the caller built this by
	// walking one. See the header.
	Pool.Sort([](const FCataclysmDungeonModifier& A,
				 const FCataclysmDungeonModifier& B)
	{
		return A.RowKey.LexicalLess(B.RowKey);
	});

	return Pool;
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::Draw(
	const TArray<FCataclysmDungeonModifier>& Pool, int32 Count,
	FRandomStream& Stream)
{
	TArray<FCataclysmDungeonModifier> Drawn;
	if (Count <= 0)
	{
		return Drawn;
	}

	// A COPY, SO THE CALLER'S POOL IS NOT REORDERED. The run holds one pool for
	// its whole length and draws from it once per dungeon; a draw that emptied
	// it would leave the second dungeon with nothing.
	TArray<FCataclysmDungeonModifier> Remaining = Pool;

	while (Drawn.Num() < Count && Remaining.Num() > 0)
	{
		const int32 Index = Stream.RandRange(0, Remaining.Num() - 1);
		Drawn.Add(Remaining[Index]);

		// `RemoveAt` AND NOT `RemoveAtSwap`. Swapping is cheaper and reorders
		// what is left, which makes the draw depend on the order things were
		// removed in as well as on the stream. `UCataclysmEnemyModifiers::Draw`
		// says the same thing about the same choice.
		Remaining.RemoveAt(Index);
	}

	return Drawn;
}

float UCataclysmDungeonModifierRules::DangerOf(
	const TArray<FCataclysmDungeonModifier>& Drawn)
{
	float Total = 0.0f;
	for (const FCataclysmDungeonModifier& Modifier : Drawn)
	{
		Total += Modifier.Danger;
	}

	return Total;
}

FName UCataclysmDungeonModifierRules::CorruptedStalkerKey()
{
	return FName(TEXT("Generic_Corrupted_Stalker"));
}

FName UCataclysmDungeonModifierRules::DemonicGuideKey()
{
	return FName(TEXT("Demonic_Demonic_Guide"));
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::RiftPoolFor(
	const TArray<FCataclysmDungeonModifier>& Pool, int32 DifficultyTier)
{
	// ABOVE THE TIER THE OWNER NAMED, THE POOL AS IT IS: "at least not on t1", the owner, 2026-11-25. Issue #51.
	if (DifficultyTier > RiftWithoutTheGuideUpToTier)
	{
		return Pool;
	}
	const FName Guide = DemonicGuideKey();
	return Pool.FilterByPredicate([&Guide](const FCataclysmDungeonModifier& Row) { return Row.RowKey != Guide; });
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::HollowPoolFor(
	const TArray<FCataclysmDungeonModifier>& Pool, int32 DifficultyTier)
{
	static const TArray<FName> Never = { FName(TEXT("Celestial_Lightforged_Walls")), FName(TEXT("Void_Those_in_the_Dark")),
										 FName(TEXT("War_Supply_Lines")), FName(TEXT("Death_The_Reaper")) };
	return PoolWithout(RiftPoolFor(Pool, DifficultyTier), Never);
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::SiegePoolFor(
	const TArray<FCataclysmDungeonModifier>& Pool)
{
	static const TArray<FName> Never = { FName(TEXT("Void_Those_in_the_Dark")), FName(TEXT("War_Morale_Break")) };
	return PoolWithout(Pool, Never);
}

const TArray<FName>& UCataclysmDungeonModifierRules::RowsThatNeedHalls()
{
	static const TArray<FName> Rows = { FName(TEXT("Celestial_Lightforged_Walls")), FName(TEXT("Chaos_Fragmented_Reality")),
										FName(TEXT("Death_Soul_Chains")), FName(TEXT("Chaos_The_Labrynth")),
										FName(TEXT("War_Siege_Lines")) };
	return Rows;
}

const TArray<FName>& UCataclysmDungeonModifierRules::RowsTheCommandersFieldNeverHas()
{
	// ALL THAT PLACE SOMETHING 20 METRES FROM THE ENTRANCE, and two that raise a pillar or open a pit before the player.
	static const TArray<FName> Rows = {
		FName(TEXT("Celestial_Eternal_Chorus")), FName(TEXT("Celestial_Angelic_Wardens")),
		FName(TEXT("Celestial_Golden_Spires")), FName(TEXT("Celestial_Heaven_s_Quake")),
		FName(TEXT("Chaos_Pandora_s_Box")), FName(TEXT("Chaos_Reality_Rifts")),
		FName(TEXT("Death_Cryptquake")), FName(TEXT("Death_Grim_Totems")),
		FName(TEXT("Death_Necrotic_Bloom")), FName(TEXT("Death_Obsidian_Sarcophagi")),
		FName(TEXT("Demonic_Abyssal_Rifts")), FName(TEXT("Demonic_Infernal_Beacons")),
		FName(TEXT("Famine_Luxury_Hoarders")), FName(TEXT("Famine_Swarm_of_Locusts")),
		FName(TEXT("Pestilence_Carrion_Feast")), FName(TEXT("Pestilence_Infection_Bloom")),
		FName(TEXT("Pestilence_Infested_Veins")), FName(TEXT("Pestilence_Pestilent_Empowerment")),
		FName(TEXT("Pestilence_Quarantine_Breach")), FName(TEXT("Pestilence_Raw_Sewage")),
		FName(TEXT("Void_Portal_Unleashing")), FName(TEXT("Void_Void_Parasite")),
		FName(TEXT("War_Battlefield_Relics")), FName(TEXT("War_Siege_Lines")),
		FName(TEXT("War_War_Banner")), FName(TEXT("War_Warzone_Control_Points")) };
	return Rows;
}

const TArray<FName>& UCataclysmDungeonModifierRules::RowsAHordeNeverHas()
{
	static const TArray<FName> Rows = []()
	{
		TArray<FName> All = RowsThatNeedHalls();
		All.Append({
			// A WAY TO GO, which an arena has none of.
			FName(TEXT("War_Supply_Lines")), FName(TEXT("Demonic_Demonic_Guide")), FName(TEXT("Death_Funereal_Procession")),
			// AN ENEMY THAT CANNOT DIE, where the last wave ends when every enemy of it is dead.
			FName(TEXT("Demonic_Blood_Bond")),
			// STAIRS TO SHUT OR TO CHANGE, which come only after the last wave.
			FName(TEXT("Demonic_Blood_Gates")), FName(TEXT("Demonic_Infernal_Seals")),
			FName(TEXT("Celestial_Sanctioned_Passage")), FName(TEXT("Chaos_Unstable_Portal")),
			// ROOM FOR THEIR OBJECTS, or a floor that is cleared: none of the four is placed or runs in an arena of waves.
			FName(TEXT("Demonic_Abyssal_Rifts")), FName(TEXT("Void_Those_in_the_Dark")),
			FName(TEXT("Celestial_Trial_of_Endurance")), FName(TEXT("Pestilence_Plague_Convergence")) });
		return All;
	}();
	return Rows;
}

const TArray<FName>& UCataclysmDungeonModifierRules::LeftOutOf(ECataclysmDungeonPlace Place)
{
	static const TArray<FName> None;
	static const TArray<FName> Field = { FName(TEXT("Celestial_Lightforged_Walls")), FName(TEXT("Chaos_Fragmented_Reality")),
										 FName(TEXT("Death_Soul_Chains")), FName(TEXT("Chaos_The_Labrynth")) };
	switch (Place)
	{
	case ECataclysmDungeonPlace::VoidTown:
	case ECataclysmDungeonPlace::LavaIslands:
	case ECataclysmDungeonPlace::DeathVillage:
		return RowsThatNeedHalls();
	case ECataclysmDungeonPlace::WarField:
		return Field;
	case ECataclysmDungeonPlace::Carved:
		break;
	}
	return None;
}

const TArray<FName>& UCataclysmDungeonModifierRules::LeftOutOf(const FCataclysmDungeon& Dungeon)
{
	return Dungeon.SubType == ECataclysmDungeonSubType::Horde ? RowsAHordeNeverHas() : LeftOutOf(Dungeon.Place);
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::PoolThatWorksIn(
	const FCataclysmDungeon& Dungeon, const TArray<FCataclysmDungeonModifier>& Pool, int32 DifficultyTier)
{
	// THE LAST BOSS'S ARENAS HOLD NONE (`FCataclysmDungeonFloorRules::ModifiersFor`), so its dungeon carries none.
	if (Dungeon.Type == ECataclysmDungeonType::Cataclysm)
	{
		return {};
	}
	return PoolWithout(Dungeon.IsHollow() ? HollowPoolFor(Pool, DifficultyTier)
						   : Dungeon.IsTheSiege() ? SiegePoolFor(Pool) : Pool,
					   LeftOutOf(Dungeon));
}

TArray<FCataclysmDungeonModifier> UCataclysmDungeonModifierRules::PoolWithout(
	const TArray<FCataclysmDungeonModifier>& Pool, const TArray<FName>& LeftOut)
{
	return Pool.FilterByPredicate(
		[&LeftOut](const FCataclysmDungeonModifier& Row) { return !LeftOut.Contains(Row.RowKey); });
}

bool UCataclysmDungeonModifierRules::CarriesTheCorruptedStalker(int32 RunStalkerSeed, int32 WalkSeed)
{
	const float Pinned = CVarCorruptedStalkerRoll.GetValueOnAnyThread();
	const float Roll = Pinned >= 0.0f
		? Pinned
		// The run's Stalker seed with the dungeon's walk seed as the index, through the mix since issue #2749's placement
		// seeding slice: until it this was `MixedSeed(RunStalkerSeed, WalkSeed)`, which is linear, so one run's dungeons
		// drew related rolls.
		: FRandomStream(CataclysmSeedMix::Mix(RunStalkerSeed, CorruptedStalkerSalt, WalkSeed)).FRandRange(0.0f, 100.0f);
	return Roll < CorruptedStalkerChance * 100.0f;
}

TArray<FName> UCataclysmDungeonModifierRules::KeysOf(
	const TArray<FCataclysmDungeonModifier>& Drawn)
{
	TArray<FName> Keys;
	Keys.Reserve(Drawn.Num());
	for (const FCataclysmDungeonModifier& Modifier : Drawn)
	{
		Keys.Add(Modifier.RowKey);
	}

	return Keys;
}

// ---------------------------------------------------------------------------
// The Divine Edicts and the Ascendant -- 2026-10-22
// ---------------------------------------------------------------------------

const TArray<FName>& UCataclysmDungeonModifierRules::EdictKeys()
{
	// ALL EIGHT THE DESIGN NAMES, in the design's order: its table runs Silence, Temperance, Patience,
	// Abstinence, Stillness, Vigil, Humility, Tithe. Temperance, Patience and Stillness became rows on 2026-10-22
	// (G7b); Abstinence, Vigil and Humility on 2026-10-23 (G7c).
	//
	// THE ORDER IS READ BY THE DRAW, so adding a key moves every Ascendant's order: `EdictOrderFor` shuffles this
	// list on the walk seed's stream, and the same seed shuffles a longer list differently.
	static const TArray<FName> Keys = {
		FName(TEXT("Celestial_Edict_of_Silence")),
		FName(TEXT("Celestial_Edict_of_Temperance")),
		FName(TEXT("Celestial_Edict_of_Patience")),
		FName(TEXT("Celestial_Edict_of_Abstinence")),
		FName(TEXT("Celestial_Edict_of_Stillness")),
		FName(TEXT("Celestial_Edict_of_Vigil")),
		FName(TEXT("Celestial_Edict_of_Humility")),
		FName(TEXT("Celestial_Forced_Tithes")),
	};
	return Keys;
}

bool UCataclysmDungeonModifierRules::IsEdict(FName RowKey)
{
	return EdictKeys().Contains(RowKey);
}

FString UCataclysmDungeonModifierRules::EdictName(FName RowKey)
{
	if (RowKey == FName(TEXT("Celestial_Edict_of_Silence")))
	{
		return TEXT("Edict of Silence");
	}
	if (RowKey == FName(TEXT("Celestial_Edict_of_Temperance")))
	{
		return TEXT("Edict of Temperance");
	}
	if (RowKey == FName(TEXT("Celestial_Edict_of_Patience")))
	{
		return TEXT("Edict of Patience");
	}
	if (RowKey == FName(TEXT("Celestial_Edict_of_Abstinence")))
	{
		return TEXT("Edict of Abstinence");
	}
	if (RowKey == FName(TEXT("Celestial_Edict_of_Stillness")))
	{
		return TEXT("Edict of Stillness");
	}
	if (RowKey == FName(TEXT("Celestial_Edict_of_Vigil")))
	{
		return TEXT("Edict of Vigil");
	}
	if (RowKey == FName(TEXT("Celestial_Edict_of_Humility")))
	{
		return TEXT("Edict of Humility");
	}
	if (RowKey == FName(TEXT("Celestial_Forced_Tithes")))
	{
		return TEXT("Edict of Tithe");
	}
	return FString();
}

TArray<FName> UCataclysmDungeonModifierRules::EdictOrderFor(int32 WalkSeed)
{
	// EVERY EDICT AS A ROW, and the draw reads nothing of a row but its key.
	TArray<FCataclysmDungeonModifier> All;
	for (const FName& Key : EdictKeys())
	{
		FCataclysmDungeonModifier Edict;
		Edict.RowKey = Key;
		Edict.Cataclysm = ECataclysmType::Celestial;
		All.Add(Edict);
	}

	// THE DUNGEON'S OWN STREAM, from its walk seed alone, so the order is the
	// same whoever asks and nothing the run draws moves it.
	// Through the mix since issue #2749's placement seeding slice; it was `MixedSeed(WalkSeed, EdictSalt)`, linear.
	FRandomStream Stream(CataclysmSeedMix::Mix(WalkSeed, EdictSalt, 0));
	return KeysOf(Draw(All, All.Num(), Stream));
}

TArray<FName> UCataclysmDungeonModifierRules::EdictsOnFloor(
	int32 WalkSeed, const TArray<FName>& AlreadyActive, int32 FloorNumber)
{
	const int32 Wanted = FMath::Clamp(FloorNumber, 0, AscendantMostEdicts);

	TArray<FName> Added;
	for (const FName& Edict : EdictOrderFor(WalkSeed))
	{
		if (Added.Num() >= Wanted)
		{
			break;
		}

		// ALREADY IN FORCE IS ALREADY ACTIVE, AND NOT DRAWN AGAIN.
		if (!AlreadyActive.Contains(Edict))
		{
			Added.Add(Edict);
		}
	}

	return Added;
}

FName UCataclysmDungeonModifierRules::EdictLeftBy(
	int32 WalkSeed, const TArray<FName>& AlreadyActive, int32 Day)
{
	const TArray<FName> Held =
		EdictsOnFloor(WalkSeed, AlreadyActive, AscendantMostEdicts);
	if (Held.IsEmpty())
	{
		return NAME_None;
	}

	// The day as the index, through the mix since issue #2749's placement seeding slice; it was
	// `MixedSeed(MixedSeed(WalkSeed, LeftEdictSalt), Day)`, linear, so one dungeon's days drew related Edicts.
	FRandomStream Stream(CataclysmSeedMix::Mix(WalkSeed, LeftEdictSalt, Day));
	return Held[Stream.RandRange(0, Held.Num() - 1)];
}

float UCataclysmDungeonModifierRules::EdictStrengthOn(int32 FloorNumber,
													  bool bTheCoreStandsOnIt)
{
	const int32 Floor = FMath::Max(1, FloorNumber);
	const float Deeper = 1.0f + EdictStrongerPerFloor * (Floor - 1);
	return bTheCoreStandsOnIt ? Deeper * EdictStrongerWhileTheCoreStands : Deeper;
}
