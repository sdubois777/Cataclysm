// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmHollowSeals.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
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
 * AND AFTER PLAYING IT, 2026-12-27: "make the seals in void quest dungeons only require 90 seconds. Still 3 waves, but the
 * third wave will happen at the end". SO A WAVE AFTER EACH 30 SECONDS OF PROGRESS, THREE, AND NONE AS IT IS STEPPED ON. Until
 * 2026-12-30 a seal was held for 120 seconds and had four waves, at 0, 30, 60 and 90 seconds.
 *
 * RULED BY THE COORDINATING SESSION ON 2026-12-23, where the owner stated no number: off a seal its progress falls as fast as
 * it fills, to nought and never below; the waves' sizes and ranks, from what the owner kills in play; at most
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

	/** How long it is held, the owner's 90 seconds of 2026-12-27. `HoldSeconds` is what the game reads. */
	static constexpr float FullHoldSeconds = 90.0f;

	/** The owner's wave every 30 seconds: one after each equal share of the hold, so the last as the seal shuts. */
	static constexpr int32 WavesASeal = 3;

	/** One wave: how many come, out of how many cracks, and how many of them at least are Heralds and Bosses. */
	struct FWave
	{
		int32 Creatures;
		int32 Cracks;
		int32 LeastHeralds;
		int32 Bosses;
	};
	/**
	 * THE THREE STRONGEST OF THE FOUR THERE WERE, a judgement of 2026-12-30: the wave of 20 that came as a seal was stepped on
	 * is the one that went. 70 come while the seal is held, in its last 60 seconds, which is what the owner kills in that
	 * time, and the 50 with their Boss as it shuts.
	 */
	static constexpr FWave TheWaves[WavesASeal] = {{30, 6, 2, 0}, {40, 8, 4, 0}, {50, 10, 4, 1}};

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
		/**
		 * How many waves were called by this step. More than one when the progress passed two marks in it. THE LAST IS
		 * CALLED BY THE STEP THAT SHUTS THE SEAL, and comes though its seal is shut.
		 */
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
 * What is seen of a seal: A SLAB OF BLACK, WORN STONE LET INTO THE FLOOR, with lines carved into it, flat, with no collision
 * and no part in navigation. It only draws; the game mode asks where the player stands. The owner, 2026-12-26: "The seals
 * in the void quest dungeons look pretty bad, they're just some super bright purple spot. I think we can do better and
 * create an actual texture for it."
 *
 * THE LINES FILL WITH VIOLET LIGHT AS THE SEAL IS HELD, from its rim inward, and empty again while it is not: three rings
 * joined by channels at uneven bearings, and in the middle a shut eye. THE LIGHT REACHES A RING AS A WAVE COMES, the eye as
 * the seal shuts, and then every line stays lit, paler. Until 2026-12-30 it was a black disc with a violet rim and a violet
 * eye in the red warnings' material; that disc and rim are still what is drawn while the slab's file is missing.
 *
 * `tools/generate_void_dungeons.py` makes the slab (`FCataclysmVoidFloorLooks::SealDecal`).
 */
UCLASS()
class CATACLYSM_API ACataclysmHollowSeal : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmHollowSeal();

	/** One at `Where` on the floor, open, or null with no world. */
	static ACataclysmHollowSeal* Raise(UWorld* World, const FVector& Where);

	/** How far it is shut, 0 to 1. Asked on every beat, so a slab whose file was still loading is laid by it. */
	void ShowProgress(float Share);
	float ShownProgress() const { return Shown; }

	const UDecalComponent* GetSlab() const { return Slab; }
	/** Whether it is marked flat for want of the slab's file. */
	bool IsMarkedFlat() const { return Flat != nullptr; }

	/** The slab's chipped rim is drawn this far past the 2 m that hold. */
	static constexpr float PastTheEdgeCm = 12.0f;
	/** The bar over the game, and the rim of a seal that is marked flat: violet while open, pale once shut. */
	static const TCHAR* const OpenHex;
	static const TCHAR* const ShutHex;

private:
	void Draw();

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<USceneComponent> Middle;

	UPROPERTY()
	TObjectPtr<UDecalComponent> Slab;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Flat;

	float Shown = 0.0f;
};
