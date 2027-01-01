// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UPointLightComponent;
class UStaticMesh;

/** What a piece of War's battlefield is. */
enum class ECataclysmFieldPieceKind : uint8
{
	/** Boards or wicker against both walls of a trench, one cell long. It and everything of a trench has its origin in the middle of the trench's cell, on the walked ground. */
	TrenchSide,
	/** What lies on the trench's floor. */
	TrenchFloor,
	/** A beam from wall to wall. */
	TrenchStrut,
	/** Where a trench ends at a filled way: `cheek_right` closes its left end and looks to the right, `cheek_left` its right end. Its origin is the end's middle. */
	TrenchCheek,
	/** Planks over an open trench, 270 wide: three of them for two cells. */
	Bridge,
	/** Planks pressed into the mud of a filled way. */
	FilledWay,
	/** Of wicker, filled with earth. On the bank, 122 cm behind the middle and 43 cm up, in threes with gaps. */
	Basket,
	/** On the same bank. */
	Stakes,
	/** Its blade is walked over; its guard and its hilt stop a body. Its point lies away from the camera, over a filled way. */
	GreatSword,
	/** For the middle of a pit of 3 by 3 cells. The trebuchet is 8 m high: 6 m or more beyond the way, never between the camera and walked ground. */
	Engine,
	/** Its origin and its turn are the whole one's. */
	EngineBroken,
	/** Its line stands `PalisadeAsideCm` from its cell's middle toward the walked side. */
	Palisade,
	/** For the side toward the camera. */
	PalisadeLow,
	/** Comes from the left into its post and goes on toward the camera: turned by quarters for the three others. */
	PalisadeCorner,
	PalisadeCornerLow,
	/** Two cells across, 370 cm free between its leaves. */
	Gate,
	/** Stops a body, on its own cells: stores, stones, a smithy, a kitchen, a cart, a standard, what was ridden down. */
	GroupUpright,
	/** With things round it, on 2 by 2 cells; a tent alone takes no cells, for it leaves more than 60 cm of them free. Never between the camera and walked ground. */
	Tent,
	/** Walked over, in any place and any turn. */
	GroupLying,
	/** In the middle of the brow's last strip, its back to the plain. */
	Table,
	/** The plain and the burning city, 65 m below: its origin is the place on the brow where the player looks down, and it is never turned. Nothing of the air's mist may lie between. */
	FarEnd,
	/** Flames and their smoke, for `FCataclysmFieldPieceFire`. Not to be set down by itself. */
	Fire,
	Single,
};

/** A box that stops a body, in the piece's own axes, its foot on the ground. Never lower than 120 cm: a lower one would lift the body. */
struct FCataclysmFieldPieceStop
{
	FVector2D Middle = FVector2D::ZeroVector;
	FVector2D Half = FVector2D::ZeroVector;
	float YawDegrees = 0.0f;
	float HighCm = 0.0f;
};

/** A place of a piece where the game's flames burn. */
struct FCataclysmFieldPieceFire
{
	/** Its foot, in the piece's own axes. */
	FVector At = FVector::ZeroVector;

	/** How many times as wide and as high its model is drawn. */
	float Wide = 1.0f;
	float High = 1.0f;

	/** The row of the flames: `fire`, and below the brow `far_fire` with its long smoke and `street_fire` without any. */
	const TCHAR* Flames = TEXT("fire");

	/** Where its model stands when the piece stands at `Piece`. It is never turned with it, for the wind blows one way for all. */
	FTransform Standing(const FTransform& Piece) const;
};

/** One piece: centimetres, its origin on the ground in the middle of its cells, its front toward -X, which is toward the camera. */
struct FCataclysmFieldPieceRow
{
	/** Its model is SM_War_<Name>. */
	const TCHAR* Name = TEXT("");
	ECataclysmFieldPieceKind Kind = ECataclysmFieldPieceKind::Single;

	/** The cells of 4 m it takes along X and Y when it is not turned. None for what follows no cells. */
	FIntPoint Cells = FIntPoint::ZeroValue;

	/** What is drawn reaches from here to there. */
	FVector Low = FVector::ZeroVector;
	FVector High = FVector::ZeroVector;

	/** None: it is walked over, or stands where no body comes. */
	TArray<FCataclysmFieldPieceStop> Stops;

	TArray<FCataclysmFieldPieceFire> Fires;

	int32 Triangles = 0;
};

/**
 * The pieces that stand on War's battlefield. The rows are made from the pieces themselves by `tools/models/war_field_export.py table`, and the models and
 * materials by `tools/generate_war_pieces.py`. Every material may be worn by instances.
 */
namespace CataclysmFieldPieces
{
	/** Half a cell less half a palisade and a hand's breadth: a body on the next cell stops at the wood and not before it. */
	constexpr float PalisadeAsideCm = 170.0f;

	CATACLYSM_API TConstArrayView<FCataclysmFieldPieceRow> All();

	/** The row of that name, or null. */
	CATACLYSM_API const FCataclysmFieldPieceRow* Find(const TCHAR* Name);

	/** Every row of a kind that takes just these cells: "an upright group of 2 by 2". */
	CATACLYSM_API TArray<const FCataclysmFieldPieceRow*> Fitting(ECataclysmFieldPieceKind Kind, const FIntPoint& Cells);

	/** Its model, which wears its materials already, or null where it was not imported. */
	CATACLYSM_API UStaticMesh* ModelOf(const FCataclysmFieldPieceRow& Row);
}

/**
 * THE LIGHT OF THE FIRES: four lamps for all of them, which are always at the four nearest to the player. They cast no shadow. Only `fire` gets one, never the
 * plain's. A lamp grows weaker as its fire comes to be the fifth nearest, so none is seen to go out or to come on.
 */
class CATACLYSM_API FCataclysmFieldFires
{
public:
	static constexpr int32 LampCount = 4;
	static constexpr float ReachCm = 350.0f;
	/** Measured in camp_1 and camp_5 of 2027-01-01: 26 added 8.3 x (1 - (d / reach)^2)^3 x height / d of the mud's daylight; 2.3 in this redder colour adds 0.26 at 1 m, so the screen shows 1.19 times as much (its red 1.37). */
	static constexpr float Strength = 2.3f;
	/** The most it goes over and under that: fifteen of a hundred from its weakest to its strongest. */
	static constexpr float Flicker = 0.075f;
	static constexpr float Exponent = 3.0f;
	/** How high over its fire's foot it hangs. */
	static constexpr float HangsCm = 55.0f;
	/** From here to there a fire's light goes out, for it is out of the picture. */
	static constexpr float WeakerFromCm = 1700.0f;
	static constexpr float DarkFromCm = 2200.0f;
	/** How much nearer than the next one without a lamp a fire has to be for its lamp's whole light. */
	static constexpr float GivesWayCm = 200.0f;

	struct FLit
	{
		int32 Fire = INDEX_NONE;
		/** From 0 to 1. */
		float Share = 0.0f;
	};

	/** Which fires have a lamp for a player who stands there, the nearest first, and how much of its light each has. */
	static TArray<FLit, TInlineAllocator<LampCount>> Lit(TConstArrayView<FVector> Places, const FVector& Player);

	/** Puts the lamps up for the fires at these places in the world. To be called again when the places change. */
	void Begin(AActor& Owner, TArray<FVector> InPlaces);

	/** Once a frame, with where the player stands and the world's time. */
	void Follow(const FVector& Player, double Seconds);

	TConstArrayView<TWeakObjectPtr<UPointLightComponent>> GetLamps() const { return Lamps; }

private:
	TArray<FVector> Places;
	TArray<TWeakObjectPtr<UPointLightComponent>> Lamps;
};
