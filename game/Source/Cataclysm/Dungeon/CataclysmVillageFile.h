// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

/** One piece of Death's village, set down. Metres are the plan's: X up the screen, Y across. */
struct FCataclysmVillagePiece
{
	/** Which of `FCataclysmVillageFile::Names`. */
	int32 Name = INDEX_NONE;

	/** Its origin on the plan and how high it lies, in metres. */
	FVector PlaceM = FVector::ZeroVector;

	/** Its turn on the screen, in degrees: in the game a yaw of minus that. */
	float TurnDegrees = 0.0f;

	float Size = 1.0f;

	/** How light its fresh wood is against the same wood elsewhere: 1 everywhere but in the coffin makers' yard. */
	float Light = 1.0f;
};

/** A box on walked ground that stops a body: what stands there, and every open grave. */
struct FCataclysmVillageStop
{
	/** Its origin on the plan, in metres. */
	FVector2D AtM = FVector2D::ZeroVector;

	float TurnDegrees = 0.0f;

	/** From where to where it reaches along its own length, half its width, and its height, in metres. */
	float FromM = 0.0f;
	float ToM = 0.0f;
	float HalfM = 0.0f;
	float HighM = 0.0f;
};

/** A light of the floor. */
struct FCataclysmVillageLamp
{
	enum EWhat : uint8
	{
		/** The lamp in the one lit room. */
		Room = 0,
		/** What that window throws on the ground before it. */
		Window = 1,
		/** Candles at the gate and at the stairs: they shine all round. */
		Candles = 2,
	};

	uint8 What = Room;

	/** Where it is and where it shines to, in the plan's metres. */
	FVector FromM = FVector::ZeroVector;
	FVector ToM = FVector::ZeroVector;
};

/** One layer of the land: a number from 0 to 255 at every point of a grid of its own fineness. */
struct FCataclysmVillageLayer
{
	int32 Side = 0;
	TArray<uint8> Values;
};

/**
 * ONE FLOOR OF DEATH'S SILENT VILLAGE, as `tools/bake_village_floor.py` wrote it: `Content/Dungeons/Village/<outline>_<seed>_<floor>.cvf`.
 *
 * FLOORS ARE BAKED (the coordinating session's ruling of 2026-12-30): Python makes a floor from its seed and checks every rule of
 * `docs/Death_Village_Plan.md` on it, and the game only reads it and sets it down. So nothing here knows a rule of the village.
 *
 * NO ENGINE OBJECT AND NO WORLD: bytes in, numbers out. ANYTHING WRONG WITH A FILE is said in one sentence (`Why`) and gives no
 * floor: a file that is missing, cut off, not such a file, or lacks a part. A part this code does not know is skipped, so a
 * later file with more in it is still read.
 *
 * INDEXING: every grid has X first, so the number at (x, y) is at `x * Side + y`.
 */
struct CATACLYSM_API FCataclysmVillageFile
{
	int32 Seed = 0;
	int32 Floor = 0;

	/** Walked cells a side, and metres a cell. */
	int32 Cells = 0;
	float CellM = 0.0f;

	/** Points of the land a side, and metres between two. */
	int32 Points = 0;
	float StepM = 0.0f;

	float MoundM = 0.0f;
	FString Outline;

	/** `Cells` x `Cells`: 1 where one walks. */
	TArray<uint8> Walked;

	/** One for every metre, `MetresASide()` a side: 1 where something is built. */
	TArray<uint8> Built;

	/** `Points` x `Points`: the land's height in half centimetres. */
	TArray<int16> HighHalfCm;

	/** (`Points` - 1) squared: 1 where a square of the land is left out, because an open grave brings its own ground. */
	TArray<uint8> Holes;

	/** cold, worn, lee, dry, mud, fresh, soot, ice, on, churn. */
	TMap<FName, FCataclysmVillageLayer> Layers;

	/** `Points` x `Points`: centimetres along the road, and half centimetres to its side. 0 where no road is near. */
	TArray<uint16> LaneAlongCm;
	TArray<int16> LaneAsideHalfCm;

	TArray<FString> Names;
	TArray<FCataclysmVillagePiece> Pieces;
	TArray<FCataclysmVillageStop> Stops;
	TArray<FCataclysmVillageLamp> Lamps;

	/** The road from the village's gate, a point about every metre, in metres. */
	TArray<FVector2D> RoadM;

	/** Where the film stands, by name, in metres. */
	TMap<FString, FVector2D> Views;

	/**
	 * WHAT EACH CELL IS TO THE GAME'S RULES (`tools/bake_village_floor.py`, `play`), `Cells` x `Cells`, X first. Empty in a file
	 * baked before 2026-12-31, which can be looked at and not played.
	 *
	 * THE GAME PUTS CREATURES AND OBJECTS ON THE MIDDLE OF A CELL, and here things stand on the walked ground: a grave, a cart, a
	 * heap of coffins. A walked cell whose middle one of them covers is `Taken`: to the rules it is no ground, as a well's cell in
	 * the Void's town is none. One through which the only way leads stays ground and is `Barred` to creatures.
	 */
	enum ECell : uint8
	{
		/** Not walked on, and a shot passes: the land outside, a garden, graves, the pond. */
		Outside = 0,
		Ground = 1,
		/** Not walked on, and it stops a shot: a house, a shed, the chapel, the makers' yard. */
		Solid = 2,
		Taken = 3,
		Barred = 4,
	};
	TArray<uint8> Kinds;

	/** The cell the player arrives on, the stairs' cell, and where the last floor's boss is fought: its cells, `Max` one past the last, and the cell it stands on. */
	FIntPoint Start = FIntPoint(-1, -1);
	FIntPoint Stairs = FIntPoint(-1, -1);
	FIntRect BossPlace = FIntRect(0, 0, 0, 0);
	FIntPoint Boss = FIntPoint(-1, -1);

	/** How many quarter turns this floor was turned by after it was read (`Turn`): 0 to 3. */
	int32 Quarters = 0;

	/** Whether the file says what the rules need: what each cell is, and where the start, the stairs and the boss's place lie. */
	bool CanBePlayed() const { return Cells > 0 && Kinds.Num() == Cells * Cells && IsGroundCell(Start.X, Start.Y) && IsGroundCell(Stairs.X, Stairs.Y); }

	uint8 KindOf(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Cells && Y < Cells && Kinds.IsValidIndex(X * Cells + Y) ? Kinds[X * Cells + Y] : static_cast<uint8>(Outside); }

	/** Whether a cell is ground to the rules: walked, and nothing stands on its middle that it could not do without. */
	bool IsGroundCell(int32 X, int32 Y) const { return KindOf(X, Y) == Ground || KindOf(X, Y) == Barred; }

	/**
	 * TURNS THE WHOLE FLOOR by so many quarters about its middle, as a yaw in the world: a place (x, y) of a floor `S` a side goes
	 * to (S - y, x). Every grid, piece, box, lamp, the road, the views and the rules' cells go with it, so that nothing that reads
	 * the floor needs to know it was turned. `ACataclysmVillageGround` turns the moon by the same angle, so the frost still lies
	 * where the shade is.
	 */
	void Turn(int32 InQuarters);

	/** The names of the baked floors that can be chosen, in the alphabet's order: every `.cvf` of `Folder`. */
	static TArray<FString> Floors();

	/**
	 * WHICH FLOOR AND WHICH TURN a floor of a dungeon gets, of `Count` files: by the dungeon's seed and the floor's number, one to
	 * `Count` - 1 further on with every floor, so never the same file twice in a row (`FCataclysmIslandMaker::OutlineOf` does the
	 * same with its outlines). A RUN SAVED INSIDE A VILLAGE comes back to the same floor and turn for as long as `Count` is the same.
	 */
	static void ChoiceOf(int32 DungeonSeed, int32 FloorNumber, int32 Count, int32& OutWhich, int32& OutQuarters);

	/**
	 * The floor a dungeon's floor gets, read and turned, or null and `Why`. THE LAST ONE READ IS KEPT, because the rules ask for
	 * it and then the world does, and a floor's plan is copied too often to carry four megabytes.
	 */
	static TSharedPtr<const FCataclysmVillageFile> FloorOf(int32 DungeonSeed, int32 FloorNumber, FString& Why);

	/** A file by its name in `Folder`, turned, from the same one place kept. */
	static TSharedPtr<const FCataclysmVillageFile> Turned(const FString& Name, int32 InQuarters, FString& Why);

	/** The folder of the baked floors, and the file of one. */
	static FString Folder();
	static FString PathOf(const FString& InOutline, int32 InSeed, int32 InFloor);

	/** The file of the first floor baked for a seed, whatever its outline, or nothing. */
	static FString FindForSeed(int32 InSeed);

	/**
	 * The sum a file's head holds (FNV-1a, 32 bits), worked out from a whole file's bytes: of the four bytes of its unpacked
	 * length and of everything after the sum's own four. `tools/bake_village_floor.py`, `sum_of`, writes it.
	 */
	static uint32 SumOf(TConstArrayView<uint8> Bytes);

	/**
	 * Reads a file's bytes. False, and `Why` says it, for anything that is not a whole floor. The sum is checked before
	 * anything is unpacked, so a file cut off or damaged never reaches the engine's unpacker, which logs an error of its own.
	 */
	static bool Read(TConstArrayView<uint8> Bytes, FCataclysmVillageFile& Out, FString& Why);

	/** Reads a file from the disk or the package's archive. */
	static bool Load(const FString& Path, FCataclysmVillageFile& Out, FString& Why);

	/** The floor's side in metres, and in whole metres. */
	float SideM() const { return Cells * CellM; }
	int32 MetresASide() const { return FMath::RoundToInt32(SideM()); }

	bool IsWalkedCell(int32 X, int32 Y) const { return X >= 0 && Y >= 0 && X < Cells && Y < Cells && Walked[X * Cells + Y] != 0; }

	/** Whether the cell under a place is walked. */
	bool IsWalkedAt(const FVector2D& AtM) const;

	bool IsBuiltAt(const FVector2D& AtM) const;

	/** The land's height in metres at a place, between its four points. Outside the floor: at its nearest edge. */
	float HighAt(const FVector2D& AtM) const;

	/** A layer at a place, 0 to 1, between its four points. 0 for a layer the file does not have. */
	float LayerAt(const FName& Layer, const FVector2D& AtM) const;

	/** The squares of the land that are drawn: all but the holes. */
	int32 SquaresDrawn() const;
};
