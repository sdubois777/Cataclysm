// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmHollowSeals.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
struct FCataclysmFloorPlan;

/**
 * ONE SEAL OF THE VOID'S QUEST DUNGEON, without a world: how long it has been held and which of its waves have come. The
 * owner, 2026-12-23, verbatim: "I think I like the idea of having to find and hold seals while waves of enemies come at
 * you. The seals should be pretty small so you have to remain on them, like 4m and then your progress drains while you're
 * off of it."
 *
 * AND LATER THAT EVENING: "Let's make it so you have to hold the seals for 2 minutes each and send a wave every 30 seconds
 * that gets progressively stronger. If they step off and come back on below a previous wave threshold it doesn't trigger it
 * again." And "I agree, 2 seals".
 *
 * RULED BY THE COORDINATING SESSION THE SAME DAY, where the owner stated no number: off a seal its progress falls as fast as
 * it fills, to nought and never below; the four waves' sizes and ranks, from what the owner kills in play; at most
 * `MostAlive` of them alive, the rest waiting below and none lost; voidlings while no creature of a wave is left. A shut
 * seal stays shut.
 *
 * THE DUNGEON GAME MODE OWNS THEM and does what needs a world (`ACataclysmDungeonGameMode::StepTheHollow`).
 */
struct CATACLYSM_API FCataclysmHollowSeal
{
	// THE NUMBERS, BESIDE EACH OTHER, every one but the size the coordinating session's and to be tuned in play.

	static constexpr int32 SealsAFloor = 2;

	/** The owner's 4 m across. Area of effect does not change it. */
	static constexpr float RadiusCm = 200.0f;

	/** How long it is held, the owner's two minutes. `HoldSeconds` is what the game reads. */
	static constexpr float FullHoldSeconds = 120.0f;

	/** The owner's wave every 30 seconds: at equal shares of the hold, the first as the seal is first stepped on. */
	static constexpr int32 WavesASeal = 4;

	/** One wave: how many come, out of how many cracks, and how many of them at least are Heralds and Bosses. */
	struct FWave
	{
		int32 Creatures;
		int32 Cracks;
		int32 LeastHeralds;
		int32 Bosses;
	};
	static constexpr FWave TheWaves[WavesASeal] = {{20, 4, 0, 0}, {30, 6, 2, 0}, {40, 8, 4, 0}, {50, 10, 4, 1}};

	/** How many creatures of the seals' waves are alive or under their marks at once. */
	static constexpr int32 MostAlive = 60;

	/** One creature climbs out of each crack this often, so five out of each within two seconds. */
	static constexpr float SecondsBetweenTurns = 0.5f;

	/** Voidlings, only while the seal is held and no creature of a wave is left. */
	static constexpr float SecondsBetweenVoidlings = 1.0f;
	static constexpr int32 VoidlingsAtMost = 10;

	/** How far from the seal the cracks open, and how long the mark lies there before a creature climbs out. */
	static constexpr float RiseNearestCm = 800.0f;
	static constexpr float RiseFarthestCm = 1200.0f;
	static constexpr float RiseWarningSeconds = 1.5f;

	/** Where they lie: this many cells of walking from each other and from the entrance, and this far from a light. */
	static constexpr int32 ApartCells = 8;
	static constexpr float LightNearestCm = 1000.0f;
	static constexpr float LightFarthestCm = 1600.0f;

	/** The share of an ordinary floor's creatures that stands on a Hollow's floor. The waves come on top of it. */
	static constexpr float FloorsOwnShare = 0.5f;

	/** How long the last floor's boss takes to wake once the last seal is shut. */
	static constexpr float BossWakesSeconds = 2.0f;

	/** `FullHoldSeconds`, or what the console variable `Cataclysm.HollowSealSeconds` says while it is above 0. */
	static float HoldSeconds();

	/** What one step asks of the game mode. */
	struct FAsked
	{
		/** How many waves were called by this step. More than one when the progress passed two marks in it. */
		int32 WavesCalled = 0;
		bool bVoidling = false;
		bool bShutNow = false;
	};

	/**
	 * `Seconds` of play with the player on it or not. `bWaveCreaturesLeft`: whether any creature of a wave is alive or still
	 * to come on this floor. `VoidlingsStanding`: how many voidlings a rule raised are there, those under a mark with them.
	 */
	FAsked Step(bool bPlayerOnIt, float Seconds, bool bWaveCreaturesLeft, int32 VoidlingsStanding);

	/**
	 * The creatures of the called waves that go under their marks now, as places in the seal's list of `CreaturesASeal`: at
	 * most `Room` of them, in the list's order. A turn is one for each crack of its wave.
	 */
	TArray<int32> TakeNext(float Seconds, int32 Room);

	/** How many a seal's waves are together. */
	static int32 CreaturesASeal();

	/** Which wave a place in that list belongs to, and its place in the wave. */
	static int32 WaveOf(int32 Place, int32& OutPlaceInWave);

	/** How many the waves called so far are together, how many of them were taken, and how many wait below. */
	int32 Called() const;
	int32 Taken() const { return Gone; }
	int32 Waiting() const { return Called() - Gone; }

	/** For a floor that has no creatures to send: nobody of the waves called waits. */
	void LetNobodyWait() { Gone = Called(); }

	/**
	 * A wave's rungs raised to what the table asks at the least: first its Bosses, then its Heralds, each time the highest
	 * that is still below, and a voidling only when nothing else is left.
	 */
	static void RaiseToTheTable(int32 Wave, TArray<int32>& Rungs, const TArray<bool>& bIsAVoidling);

	bool IsShut() const { return bShut; }
	float SecondsHeld() const { return Held; }
	int32 WavesCome() const { return Waves; }

	/** 0 open to 1 shut. */
	float Progress() const { return bShut ? 1.0f : FMath::Clamp(Held / HoldSeconds(), 0.0f, 1.0f); }

	/** What a save puts back, held to what is possible. */
	void Restore(float HeldThen, int32 WavesThen, int32 TakenThen, bool bShutThen);

	/** What `Cells` had to give up on a floor, for the log and the test. */
	struct FLaid
	{
		/** The cells of walking they were found with, whether each has its surround, and how many lie near a light. */
		int32 Apart = 0;
		bool bRoom = false;
		int32 NearALight = 0;
	};

	/**
	 * Where a floor's seals lie, from the plan's own seed: cells whose whole surround of 3 by 3 is floor, so that the fight
	 * round it has at least 5 m each way, `ApartCells` of walking from each other and from the entrance, not beside the
	 * stairs, and on or beside nothing `Taken` names; as many of them as can be between `LightNearestCm` and
	 * `LightFarthestCm` from one of `Lights`. WHERE A FLOOR HAS NO SUCH CELLS the lights are given up first, then the distance
	 * is halved until it has, and then the surround is given up: a floor must have its seals.
	 */
	static TArray<FIntPoint> Cells(const FCataclysmFloorPlan& Plan, const TSet<FIntPoint>& Taken,
								   const TArray<FIntPoint>& Lights, FLaid& Out);

	/**
	 * `Count` cracks round the seal on `Seal`, spread over all its sides: between `RiseNearestCm` and `RiseFarthestCm` from it
	 * and no longer a walk than twice that. Where the floor has fewer such cells some are named twice, and where it has none
	 * the nearest cells outside the seal are taken. Never the stairs nor a cell beside them.
	 */
	static TArray<FIntPoint> CrackCells(const FCataclysmFloorPlan& Plan, FIntPoint Seal, int32 Count, FRandomStream& Stream);

	/** Mixed into the plan's seed for the cells. The letters "seal". */
	static constexpr int32 CellsSalt = 0x7365616C;

private:
	float Held = 0.0f;
	float SinceVoidlings = 0.0f;
	float ToTheNextTurn = 0.0f;
	int32 Waves = 0;
	int32 Gone = 0;
	bool bShut = false;
};

/**
 * What is seen of a seal: a great stone eye let into the floor, flat, with no collision and no part in navigation. It only
 * draws; the game mode asks where the player stands.
 *
 * STAND-IN SHAPES. The ordered look of 2026-12-23 has two stone lids with teeth that slide together as it is held, over a wet
 * black eye with a violet iris. Until that model is made it is a black disc with a violet rim, and in it a violet eye that
 * narrows to a line as the seal is held and opens again while it is not. Shut, the rim is pale.
 */
UCLASS()
class CATACLYSM_API ACataclysmHollowSeal : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmHollowSeal();

	/** One at `Where` on the floor, open, or null with no world. */
	static ACataclysmHollowSeal* Raise(UWorld* World, const FVector& Where);

	/** How far it is shut, 0 to 1. */
	void ShowProgress(float Share);
	float ShownProgress() const { return Shown; }

	static constexpr float RimWidthCm = 35.0f;
	static constexpr float DrawnHeightCm = 1.0f;
	static const TCHAR* const OpenHex;
	static const TCHAR* const ShutHex;

private:
	void Draw();

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<USceneComponent> Middle;

	/** Section 0 the black stone, 1 the rim. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Slab;

	/** The eye, narrowed by its scale. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UProceduralMeshComponent> Eye;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;

	float Shown = 0.0f;
};
