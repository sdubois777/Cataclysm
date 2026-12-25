// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmPlacedThingLook.h"

/**
 * THE THINGS RULES PLACE ON A FLOOR, ONE ROW EACH. Their looks are the owner's four pages of 2026-12-23; the files are made
 * by `tools/models` and named here: `/Game/Models/<Cataclysm>Things/SM_<Cataclysm>_<Thing>_<part>`.
 *
 * A ROW WHOSE FILES ARE NOT IN THE GAME YET CHANGES NOTHING, and `Cataclysm.PlacedThings.EveryThingHasItsModels` names it.
 */
namespace CataclysmPlacedThingRowsFile
{
	using EState = ECataclysmPlacedState;
	using FMove = FCataclysmPlacedMove;
	using EBy = FCataclysmPlacedMove::EBy;

	constexpr uint8 Unused = CataclysmSeenIn(EState::Unused);
	constexpr uint8 Awake = CataclysmSeenIn(EState::Awake);
	constexpr uint8 Damaged = CataclysmSeenIn(EState::Damaged);
	constexpr uint8 Gone = CataclysmSeenIn(EState::Gone);
	constexpr uint8 Other = CataclysmSeenIn(EState::Other);
	constexpr uint8 Always = Unused | Awake | Damaged | Gone | Other;
	constexpr uint8 Whole = Unused | Awake;
	constexpr uint8 Standing = Unused | Awake | Damaged;

	/** A row being written. */
	struct FRow
	{
		FCataclysmPlacedThing Thing;
		FString Begins;

		FRow(const TCHAR* Cataclysm, const TCHAR* Name, float WidthCm, float HeightCm)
		{
			Thing.Name = FName(Name);
			Thing.WidthCm = WidthCm;
			Thing.HeightCm = HeightCm;
			Begins = FString::Printf(TEXT("/Game/Models/%sThings/SM_%s_%s_"), Cataclysm, Cataclysm, Name);
		}

		FRow& Life(float InUnused, float InAwake, float InDamaged, float InGone, float InOther = 0.0f)
		{
			const float Each[] = {InUnused, InAwake, InDamaged, InGone, InOther};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Each); ++Index)
			{
				Thing.Life[Index] = Each[Index];
			}
			return *this;
		}

		FRow& Part(const TCHAR* Name, uint8 SeenIn, const FVector& Place = FVector::ZeroVector,
				   TArray<FMove> Moves = {}, const FQuat& Turned = FQuat::Identity,
				   const FVector& Scaled = FVector::OneVector)
		{
			FCataclysmPlacedPart& One = Thing.Parts.AddDefaulted_GetRef();
			const FString Package = Begins + Name;
			One.Path = Package + TEXT(".") + FPaths::GetCleanFilename(Package);
			One.SeenIn = SeenIn;
			One.Place = Place;
			One.Moves = MoveTemp(Moves);
			One.Turned = Turned;
			One.Scaled = Scaled;
			return *this;
		}

		/** The part just written is seen only while the rule's count is at least `From` and below `To`. */
		FRow& While(float From, float To = 2.0f)
		{
			Thing.Parts.Last().SeenFrom = From;
			Thing.Parts.Last().SeenTo = To;
			return *this;
		}

		/** The part just written is seen only once this sign is there. */
		FRow& Once(int32 Sign)
		{
			Thing.Parts.Last().Sign = Sign;
			return *this;
		}
	};

	FMove Move(EBy By, float Seconds, const FVector& Moved, const FQuat& Turned = FQuat::Identity,
			   const FVector& Scaled = FVector::OneVector)
	{
		FMove One;
		One.By = By;
		One.Seconds = Seconds;
		One.Moved = Moved;
		One.Turned = Turned;
		One.Scaled = Scaled;
		return One;
	}

	/** A movement by the rule's count, from one share of it to another. */
	FMove Counted(float Starts, float Ends, float Seconds, const FVector& Moved, const FVector& Scaled = FVector::OneVector)
	{
		FMove One = Move(EBy::Progress, Seconds, Moved, FQuat::Identity, Scaled);
		One.Starts = Starts;
		One.Ends = Ends;
		return One;
	}

	/**
	 * A PLACE AND A TURN OF THE MODEL'S OWN, as `tools/models/object_places.json` gives them: there left is +Y, and the
	 * degrees are about X, then Y, then Z. `tools/tests/test_object_import.py` holds the rows against that file.
	 */
	FVector ModelAt(double Ahead, double Left, double Up)
	{
		return FVector(Ahead, -Left, Up);
	}
	FQuat ModelTurned(double AboutX, double AboutY, double AboutZ)
	{
		return FRotator(-AboutY, -AboutZ, AboutX).Quaternion();
	}

	/** Where the zero of a part goes that is turned about its pins, `High` over that zero and along X. */
	FVector PinnedAt(double High, double Degrees)
	{
		return ModelAt(0.0, High * FMath::Sin(FMath::DegreesToRadians(Degrees)), High * (1.0 - FMath::Cos(FMath::DegreesToRadians(Degrees))));
	}

	void Demonic(TArray<FCataclysmPlacedRow>& Out);
	void Death(TArray<FCataclysmPlacedRow>& Out);
	void War(TArray<FCataclysmPlacedRow>& Out);
	void TheVoid(TArray<FCataclysmPlacedRow>& Out);

	void Add(TArray<FCataclysmPlacedRow>& Out, FRow& Row)
	{
		Out.Add(MakeShared<const FCataclysmPlacedThing>(MoveTemp(Row.Thing)));
	}
}

void CataclysmPlacedThingRowsFile::Demonic(TArray<FCataclysmPlacedRow>& Out)
{
	using Effects = UCataclysmDungeonModifierEffects;
	const TCHAR* const Of = TEXT("Demonic");
	{
		// TWO HORNED HEADS ON ITS FRONT. As it breaks one falls off and lies before it, and the other is gone.
		FRow Row(Of, TEXT("RiftAltar"), 240.0f, 145.0f);
		Row.Thing.Creature = TEXT("CataclysmRiftAltarCharacter");
		const FVector HeadAt = ModelAt(62.7, -67.3, 81.0);
		const FQuat HeadTurned = ModelTurned(38.5, 0.0, 60.9);
		Row.Life(0.6f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("whole"), Whole)
			.Part(TEXT("cracked"), Damaged)
			.Part(TEXT("broken"), Gone)
			.Part(TEXT("head_left"), Standing, ModelAt(65.8, 61.4, 84.0), {}, ModelTurned(38.5, 0.0, 116.7))
			.Part(TEXT("head_right"), Always, HeadAt,
				  {Move(EBy::Gone, 0.5f, ModelAt(142.0, -86.0, 39.3) - HeadAt,
						ModelTurned(14.0, 0.0, 56.0) * HeadTurned.Inverse())}, HeadTurned);
		Add(Out, Row);
	}
	{
		// TWO FANGS AND A TEAR THAT WIDENS UNTIL THE RIFT IS AT ITS STRONGEST. Broken, the fangs lie crossed on the scar.
		FRow Row(Of, TEXT("AbyssalRift"), 450.0f, 540.0f);
		Row.Thing.Creature = TEXT("CataclysmRiftCharacter");
		// EACH FANG'S FOOT STAYS WHERE IT BROKE THROUGH THE FLOOR, and the fang turns about it: so many degrees when the tear is
		// narrow, when it is wide, and when the rift is broken.
		const auto Fang = [](double Narrow, double Wide, double Crossed)
		{
			return TArray<FMove>{
				Move(EBy::Progress, 0.5f, FVector::ZeroVector, ModelTurned(Wide - Narrow, 0.0, 0.0)),
				Move(EBy::Gone, 0.9f, FVector::ZeroVector, ModelTurned(Crossed - Narrow, 0.0, 0.0))};
		};
		constexpr double TearNarrow = 0.55;
		constexpr double TearWide = 1.5;
		Row.Life(0.6f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("fang_left"), Always, ModelAt(-12.0, 150.0, 0.0), Fang(6.0, -8.0, 33.0), ModelTurned(6.0, 0.0, 0.0))
			.Part(TEXT("fang_right"), Always, ModelAt(10.0, -146.0, 0.0), Fang(-7.0, 8.0, -30.0), ModelTurned(-7.0, 0.0, 0.0))
			.Part(TEXT("tear"), Standing, FVector::ZeroVector,
				  {Move(EBy::Progress, 0.5f, FVector::ZeroVector, FQuat::Identity, FVector(1.0, TearWide / TearNarrow, 1.0))},
				  FQuat::Identity, FVector(1.0, TearNarrow, 1.0))
			.Part(TEXT("scar"), Gone);
		Add(Out, Row);
	}
	{
		FRow Row(Of, TEXT("SoulAnchor"), 100.0f, 300.0f);
		Row.Thing.Creature = TEXT("CataclysmSoulAnchorCharacter");
		Row.Life(1.0f, 1.0f, 0.6f, 0.0f)
			.Part(TEXT("whole"), Whole)
			.Part(TEXT("cracked"), Damaged)
			.Part(TEXT("broken"), Gone);
		Add(Out, Row);
	}
	{
		// THREE HORNS THAT COME UP THROUGH THE FLOOR and fall outward, each its own way. The floor breaks before they come and stays broken.
		constexpr double Buried = 300.0;
		struct FHorn
		{
			const TCHAR* Name;
			FVector At;
			double Faces;
			double Falls;
			double FallsToward;
		};
		const FHorn Horns[] = {{TEXT("horn1"), ModelAt(-6.1, 69.7, 0.0), 95.0, 88.0, 104.0},
							   {TEXT("horn2"), ModelAt(-64.5, -40.3, 0.0), 212.0, 84.5, 198.0},
							   {TEXT("horn3"), ModelAt(59.7, -30.4, 0.0), 333.0, 83.6, 344.0}};
		FRow Row(Of, TEXT("PsychicConduit"), 200.0f, 300.0f);
		Row.Thing.Creature = TEXT("CataclysmPsychicConduitCharacter");
		Row.Life(1.0f, 1.0f, 0.6f, 0.0f);
		Row.Part(TEXT("floor"), Always, FVector(0.0, 0.0, -30.0), {Move(EBy::Arriving, 0.3f, FVector(0.0, 0.0, 30.0))});
		for (const FHorn& Horn : Horns)
		{
			const FQuat Stands = ModelTurned(0.0, 0.0, Horn.Faces);
			Row.Part(Horn.Name, Always, Horn.At - FVector(0.0, 0.0, Buried),
					 {Move(EBy::Arriving, 1.0f, FVector(0.0, 0.0, Buried)),
					  Move(EBy::Gone, 0.8f, FVector(0.0, 0.0, 20.0), ModelTurned(0.0, Horn.Falls, Horn.FallsToward) * Stands.Inverse())}, Stands);
		}
		Row.Part(TEXT("ember"), Standing, ModelAt(3.0, -4.0, 178.0 - Buried), {Move(EBy::Arriving, 1.0f, FVector(0.0, 0.0, Buried))});
		Add(Out, Row);
	}
	{
		// ITS THREE HANDS CLOSE TO FISTS when a pact is taken, and one dull red line between two fingers is all that still glows.
		FRow Row(Of, TEXT("PactAltar"), 180.0f, 205.0f);
		Row.Thing.Rule = FName(Effects::PactOfTemptationKey);
		Row.Life(1.0f, 1.0f, 1.0f, 0.15f)
			.Part(TEXT("stone"), Always)
			.Part(TEXT("hands_open"), Standing)
			.Part(TEXT("hands_closed"), Gone);
		Add(Out, Row);
	}
	{
		// COLD UNTIL IT IS USED, AND LIT FROM THEN ON.
		FRow Row(Of, TEXT("InfernalBeacon"), 120.0f, 280.0f);
		Row.Thing.Rule = FName(Effects::InfernalBeaconsKey);
		Row.Life(0.0f, 0.0f, 0.0f, 1.0f)
			.Part(TEXT("basket"), Always)
			.Part(TEXT("coal"), Always, ModelAt(3.0, -2.0, 192.0));
		Add(Out, Row);
	}
	{
		// THE BASIN FILLS WITH THE DEATHS, full at the most the rule counts. From near the half some runs over: it comes out of
		// the stone, a little smaller at first than it was made.
		FRow Row(Of, TEXT("BloodAltar"), 240.0f, 134.0f);
		Row.Thing.Rule = FName(Effects::BloodAltarKey);
		constexpr double Dry = 71.0;
		constexpr double Half = 89.0;
		constexpr double Full = 96.0;
		const FVector Shrunk(0.955, 0.955, 0.955);
		const FVector Grown = FVector::OneVector / Shrunk;
		Row.Life(1.0f, 1.0f, 1.0f, 1.0f, 1.0f)
			.Part(TEXT("table"), Always)
			.Part(TEXT("blood"), Always, ModelAt(0.0, 0.0, Dry),
				  {Counted(0.0f, 0.5f, 1.0f, FVector(0.0, 0.0, Half - Dry)), Counted(0.5f, 1.0f, 1.0f, FVector(0.0, 0.0, Full - Half))})
			.While(0.001f, 1.0f)
			.Part(TEXT("blood_full"), Always, ModelAt(0.0, 0.0, Full))
			.While(1.0f)
			.Part(TEXT("overflow"), Always, FVector::ZeroVector, {Counted(0.4f, 0.5f, 0.5f, FVector::ZeroVector, Grown)},
				  FQuat::Identity, Shrunk)
			.While(0.4f, 1.0f)
			.Part(TEXT("overflow_full"), Always)
			.While(1.0f);
		Add(Out, Row);
	}
	{
		// TWO WINGS OVER THE STAIRS. Their groove fills with the deaths that count; then the bolts burst and the wings fall open to
		// both sides like the doors of a cellar, each on its back with its hinges on the frame and its far edge on the floor. NOBODY
		// SHALL WALK THROUGH STANDING IRON, the coordinating session's ruling of 2026-12-24. Sign 0 is "there is ground for the left
		// one", sign 1 for the right (`ACataclysmDungeonGameMode::WingsWithGround`); one without stays upright, at the wall.
		// `Damaged` IS THE GATES UNDER THE INFERNAL SEAL, whose iron lies where the bolts stand up.
		FRow Row(Of, TEXT("BloodGates"), 412.0f, 40.0f);
		Row.Thing.Rule = FName(Effects::BloodGatesKey);
		constexpr double Hinge = 196.0;
		constexpr double Empty = 11.2;
		constexpr double Brimful = 15.0;
		constexpr double Pins = 18.0;
		constexpr double Upright = 90.0;
		constexpr double Opened = 183.0;
		// AND BREAKS INTO THE FLOOR, which hides its lower part: iron as thick as a shin would hide the feet of who walks over it.
		constexpr double Sunk = 21.0;
		const auto Swings = [](double Way, int32 Sign)
		{
			// TWO TURNS, because one of more than half a circle would go round the other way.
			FMove Further = Move(EBy::Gone, 1.2f, PinnedAt(Pins, Way * Opened) - PinnedAt(Pins, Way * Upright) - FVector(0.0, 0.0, Sunk),
								 ModelTurned(Way * (Opened - Upright), 0.0, 0.0));
			Further.OnSign = Sign;
			return TArray<FMove>{Move(EBy::Gone, 1.2f, PinnedAt(Pins, Way * Upright), ModelTurned(Way * Upright, 0.0, 0.0)), Further};
		};
		const auto Rises = TArray<FMove>{Counted(0.0f, 1.0f, 1.0f, FVector(0.0, 0.0, Brimful - Empty))};
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("sill"), Always)
			.Part(TEXT("wing_left"), Always, ModelAt(0.0, Hinge, 0.0), Swings(-1.0, 0))
			.Part(TEXT("wing_right"), Always, ModelAt(0.0, -Hinge, 0.0), Swings(1.0, 1))
			.Part(TEXT("blood_left"), Standing, ModelAt(0.0, Hinge, Empty), Rises)
			.Part(TEXT("blood_right"), Standing, ModelAt(0.0, -Hinge, Empty), Rises)
			.Part(TEXT("bolts"), Whole)
			.Part(TEXT("bolts_burst"), Gone, FVector(0.0, 0.0, 32.0),
				  {Move(EBy::Gone, 0.45f, FVector(0.0, 0.0, -32.0), FQuat::Identity, FVector(2.0, 2.0, 1.0))},
				  FQuat::Identity, FVector(0.5, 0.5, 1.0));
		Add(Out, Row);
	}
	{
		// THE ROUND SEAL WITHOUT ITS QUARTERS. Each falls into its place when its bearer is dead, in any order: a sign each. With
		// the last it breaks along two of its claws (`Other`), and its halves slide off the rising stairs and lean on their blocks
		// (`Gone`). COUNT 1 IS "IT LIES ON THE WINGS OF THE BLOOD GATES", as high as their ribs.
		FRow Row(Of, TEXT("InfernalSeal"), 380.0f, 37.0f);
		Row.Thing.Rule = FName(Effects::InfernalSealsKey);
		constexpr double OnTheWings = 28.0;
		const FMove Raised = Counted(0.0f, 1.0f, 0.8f, FVector(0.0, 0.0, OnTheWings));
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f, 0.0f).Part(TEXT("bed"), Standing, FVector::ZeroVector, {Raised});
		const TCHAR* const Quarters[Effects::InfernalSealsPieces] = {TEXT("quarter1"), TEXT("quarter2"), TEXT("quarter3"),
																	 TEXT("quarter4")};
		for (int32 Index = 0; Index < Effects::InfernalSealsPieces; ++Index)
		{
			Row.Part(Quarters[Index], Standing, FVector(0.0, 0.0, 170.0),
					 {Raised, Move(EBy::Sign, 0.45f, FVector(0.0, 0.0, -170.0))}, ModelTurned(0.0, 0.0, 90.0 * Index))
				.Once(Index);
		}
		const auto Half = [&Raised](const FVector& Cracks, const FVector& Slides, const FQuat& Leans)
		{
			return TArray<FMove>{Raised, Move(EBy::Other, 0.3f, Cracks), Move(EBy::Gone, 0.9f, Slides, Leans)};
		};
		Row.Part(TEXT("half_near"), Gone | Other, FVector::ZeroVector,
				 Half(ModelAt(3.0, 6.0, 0.0), ModelAt(-4.0, 106.0, 58.0), ModelTurned(-21.8, 0.0, 6.0)))
			.Part(TEXT("half_far"), Gone | Other, FVector::ZeroVector,
				  Half(ModelAt(-4.0, -5.0, 0.0), ModelAt(9.0, -114.0, 55.5), ModelTurned(21.8, 0.0, -8.0)));
		Add(Out, Row);
	}
}

void CataclysmPlacedThingRowsFile::Death(TArray<FCataclysmPlacedRow>& Out)
{
	using Effects = UCataclysmDungeonModifierEffects;
	const TCHAR* const Of = TEXT("Death");
	/** From one turn of the model to another. */
	const auto Between = [](const FQuat& From, const FQuat& To) { return To * From.Inverse(); };
	{
		// EMBRACED IT IS BURNT OUT; CLEANSED, ITS LANTERN LIES ON THE FLOOR.
		FRow Row(Of, TEXT("GrimTotem"), 80.0f, 290.0f);
		Row.Thing.Rule = FName(Effects::GrimTotemsKey);
		Row.Thing.OtherChoice = FName(Effects::GrimTotemsCleanse);
		const FVector Hangs = ModelAt(8.0, 84.0, 193.0);
		const FQuat Turned = ModelTurned(3.0, -4.0, 0.0);
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f, 0.0f)
			.Part(TEXT("post"), Always)
			.Part(TEXT("lantern"), Always, Hangs,
				  {Move(EBy::Other, 0.55f, ModelAt(38.0, 92.0, 15.0) - Hangs, Between(Turned, ModelTurned(96.0, 9.0, 24.0)))}, Turned);
		Add(Out, Row);
	}
	{
		// FIVE PETALS, EACH ON ITS HINGE. Closed it swells until its wave comes, then it opens and its light is seen between the ribs. Damaged
		// it has lost two petals, which stay where they fell; used up or broken, the others and the skull lie flat too.
		FRow Row(Of, TEXT("NecroticBloom"), 160.0f, 150.0f);
		Row.Thing.Creature = TEXT("CataclysmBloomCharacter");
		Row.Life(0.0f, 1.0f, 0.6f, 0.0f).Part(TEXT("stalk"), Standing).Part(TEXT("stump"), Gone);
		const FVector Heart = ModelAt(0.0, 0.0, 64.0);
		Row.Part(TEXT("heart"), Always, Heart,
				 {Move(EBy::Gone, 0.6f, ModelAt(64.0, -40.0, 11.0) - Heart, ModelTurned(40.0, 45.0, 20.0))});
		constexpr double Closed = -2.0;
		constexpr double TornOpensMore = 12.0;
		struct FPetal
		{
			const TCHAR* Name;
			double Way;
			bool bTornOff;
			FVector Hinge;
			double Opened;
			FVector Lies;
			double LiesTipped;
			double LiesWay;
		};
		const FPetal Petals[] = {
			{TEXT("petal1"), 8.0, true, ModelAt(14.9, 2.1, 47.0), 58.0, ModelAt(74.3, 15.8, 15.0), 97.0, 52.0},
			{TEXT("petal2"), 77.0, false, ModelAt(3.4, 14.6, 47.0), 44.0, ModelAt(5.4, 23.4, 17.0), 94.0, 77.0},
			{TEXT("petal3"), 151.0, false, ModelAt(-13.1, 7.3, 47.0), 63.0, ModelAt(-21.0, 11.6, 17.0), 101.0, 151.0},
			{TEXT("petal4"), 222.0, true, ModelAt(-11.1, -10.0, 47.0), 40.0, ModelAt(-56.2, -62.4, 15.0), 97.0, 168.0},
			{TEXT("petal5"), 290.0, false, ModelAt(5.1, -14.1, 47.0), 54.0, ModelAt(8.2, -22.6, 17.0), 99.0, 290.0},
		};
		for (const FPetal& Petal : Petals)
		{
			const auto Tilted = [&Petal](double Degrees) { return ModelTurned(0.0, Degrees, Petal.Way); };
			const FQuat Lying = ModelTurned(0.0, Petal.LiesTipped, Petal.LiesWay);
			const FVector Falls = Petal.Lies - Petal.Hinge;
			const FQuat Torn = Tilted(Petal.Opened + TornOpensMore);
			TArray<FMove> Moves = {Counted(0.0f, 1.0f, 0.5f, FVector::ZeroVector, FVector(1.10f, 1.10f, 1.06f)),
								   Move(EBy::Awake, 0.9f, FVector::ZeroVector, Between(Tilted(Closed), Tilted(Petal.Opened)))};
			if (Petal.bTornOff)
			{
				Moves.Add(Move(EBy::Broken, 0.5f, Falls, Between(Tilted(Closed), Lying)));
			}
			else
			{
				Moves.Add(Move(EBy::Broken, 0.4f, FVector::ZeroVector, Between(Tilted(Closed), Torn)));
				Moves.Add(Move(EBy::Gone, 0.6f, Falls, Between(Torn, Lying)));
			}
			Row.Part(Petal.Name, Always, Petal.Hinge, MoveTemp(Moves), Tilted(Closed));
		}
		Add(Out, Row);
	}
	{
		// EVERY COUNTED DEATH BREAKS A BAND in the middle, and its halves fall to both sides; the lid slides off as the lord comes.
		FRow Row(Of, TEXT("ObsidianSarcophagus"), 260.0f, 110.0f);
		Row.Thing.Creature = TEXT("CataclysmSarcophagusCharacter");
		Row.Thing.ProgressWhenGone = 1.0f;
		const FVector LidLies = ModelAt(0.0, 0.0, 82.0);
		Row.Life(0.4f, 0.4f, 0.4f, 0.0f)
			.Part(TEXT("box"), Always)
			.Part(TEXT("lid"), Always, LidLies,
				  {Move(EBy::Gone, 0.9f, ModelAt(-104.0, 8.0, 38.0) - LidLies, ModelTurned(0.0, -52.0, 4.0))});
		constexpr float Bands = Effects::ObsidianSarcophagiDeathsForTheLord;
		struct FHalfBand
		{
			const TCHAR* Name;
			/** After how many others it breaks. */
			int32 After;
			FVector Holds;
			FVector Lies;
			double LiesWay;
		};
		const FHalfBand Halves[] = {
			{TEXT("band1_front"), 4, ModelAt(43.0, -105.0, 0.0), ModelAt(69.0, -118.3, 5.0), 172.0},
			{TEXT("band1_back"), 4, ModelAt(-43.0, -105.0, 0.0), ModelAt(-62.0, -124.3, 5.0), 8.0},
			{TEXT("band2_front"), 1, ModelAt(47.3, -75.0, 0.0), ModelAt(91.3, -112.5, 6.0), 200.0},
			{TEXT("band2_back"), 1, ModelAt(-47.3, -75.0, 0.0), ModelAt(-62.3, -122.5, 13.0), 25.0},
			{TEXT("band3_front"), 6, ModelAt(51.5, -45.0, 0.0), ModelAt(71.5, -58.7, 12.0), 158.0},
			{TEXT("band3_back"), 6, ModelAt(-51.5, -45.0, 0.0), ModelAt(-77.5, -68.7, 6.0), -15.0},
			{TEXT("band4_front"), 3, ModelAt(55.8, -15.0, 0.0), ModelAt(93.8, -46.9, 5.0), 188.0},
			{TEXT("band4_back"), 3, ModelAt(-55.8, -15.0, 0.0), ModelAt(-67.8, -58.9, 12.0), 12.0},
			{TEXT("band5_front"), 0, ModelAt(60.1, 15.0, 0.0), ModelAt(90.1, -45.1, 13.0), 205.0},
			{TEXT("band5_back"), 0, ModelAt(-60.1, 15.0, 0.0), ModelAt(-80.1, -11.1, 5.0), -4.0},
			{TEXT("band6_front"), 7, ModelAt(64.4, 45.0, 0.0), ModelAt(116.4, 8.7, 6.0), 165.0},
			{TEXT("band6_back"), 7, ModelAt(-64.4, 45.0, 0.0), ModelAt(-77.4, 10.7, 5.0), -8.0},
			{TEXT("band7_front"), 2, ModelAt(59.5, 75.0, 0.0), ModelAt(83.5, 18.5, 12.0), 192.0},
			{TEXT("band7_back"), 2, ModelAt(-59.5, 75.0, 0.0), ModelAt(-81.5, 16.5, 6.0), 20.0},
			{TEXT("band8_front"), 5, ModelAt(51.8, 105.0, 0.0), ModelAt(91.8, 66.3, 5.0), 176.0},
			{TEXT("band8_back"), 5, ModelAt(-51.8, 105.0, 0.0), ModelAt(-61.8, 70.3, 12.0), -22.0},
		};
		static_assert(UE_ARRAY_COUNT(Halves) == 2 * Effects::ObsidianSarcophagiDeathsForTheLord, "A band breaks with each death.");
		for (const FHalfBand& Half : Halves)
		{
			FMove Falls = Move(EBy::Progress, 0.45f, Half.Lies - Half.Holds, ModelTurned(90.0, 0.0, Half.LiesWay));
			Falls.Starts = Half.After / Bands;
			Falls.Ends = (Half.After + 1) / Bands;
			Row.Part(Half.Name, Always, Half.Holds, {Falls});
		}
		Add(Out, Row);
	}
	{
		// THE BONES PULL TOGETHER WHILE ITS FUSE RUNS and fly apart with it. An enemy makes a new one every eight seconds, so a
		// scattered one goes.
		FRow Row(Of, TEXT("BonePyre"), 120.0f, 180.0f);
		Row.Thing.Creature = TEXT("CataclysmBonePyreCharacter");
		Row.Thing.WreckSeconds = 6.0f;
		Row.Thing.ProgressWhenGone = 1.0f;
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f);
		struct FBundle
		{
			const TCHAR* Name;
			FVector Lies;
			FQuat LiesTurned;
			FVector Stands;
			FQuat StandsTurned;
			FVector Flies;
			FQuat FliesTurned;
		};
		const FBundle Bundles[] = {
			{TEXT("bones1"), ModelAt(66.0, 0.0, 44.2), ModelTurned(0.0, 114.0, 52.0),
			 ModelAt(40.0, 0.0, 0.0), ModelTurned(0.0, 0.0, 0.0),
			 ModelAt(150.0, 0.0, 41.0), ModelTurned(0.0, 113.0, 70.0)},
			{TEXT("bones2"), ModelAt(28.0, 72.8, 23.0), ModelTurned(0.0, 110.0, 5.0),
			 ModelAt(14.3, 37.3, 0.0), ModelTurned(0.0, 0.0, 69.0),
			 ModelAt(42.3, 110.2, 23.0), ModelTurned(0.0, 110.0, -51.0)},
			{TEXT("bones3"), ModelAt(-23.4, 55.2, 49.5), ModelTurned(0.0, 116.0, 191.0),
			 ModelAt(-15.6, 36.8, 0.0), ModelTurned(0.0, 0.0, 113.0),
			 ModelAt(-67.2, 158.3, 47.6), ModelTurned(0.0, 115.0, 158.0)},
			{TEXT("bones4"), ModelAt(-83.7, -7.3, 43.4), ModelTurned(0.0, 112.0, 147.0),
			 ModelAt(-39.8, -3.5, 0.0), ModelTurned(0.0, 0.0, 185.0),
			 ModelAt(-131.5, -11.5, 40.3), ModelTurned(0.0, 111.0, 325.0)},
			{TEXT("bones5"), ModelAt(-45.0, -53.6, 37.6), ModelTurned(0.0, 115.0, 291.0),
			 ModelAt(-25.7, -30.6, 0.0), ModelTurned(0.0, 0.0, 230.0),
			 ModelAt(-102.8, -122.6, 33.5), ModelTurned(0.0, 112.0, 170.0)},
			{TEXT("bones6"), ModelAt(44.7, -61.5, 25.1), ModelTurned(0.0, 109.0, 223.0),
			 ModelAt(23.5, -32.4, 0.0), ModelTurned(0.0, 0.0, 306.0),
			 ModelAt(72.9, -100.3, 32.9), ModelTurned(0.0, 114.0, 156.0)},
		};
		for (const FBundle& Bundle : Bundles)
		{
			Row.Part(Bundle.Name, Always, Bundle.Lies,
					 {Move(EBy::Progress, 0.6f, Bundle.Stands - Bundle.Lies, Between(Bundle.LiesTurned, Bundle.StandsTurned)),
					  Move(EBy::Gone, 0.35f, Bundle.Flies - Bundle.Stands, Between(Bundle.StandsTurned, Bundle.FliesTurned))},
					 Bundle.LiesTurned);
		}
		Add(Out, Row);
	}
}

void CataclysmPlacedThingRowsFile::War(TArray<FCataclysmPlacedRow>& Out)
{
	using Effects = UCataclysmDungeonModifierEffects;
	const TCHAR* const Of = TEXT("War");
	{
		// PLANTED (`Gone`) its wide cloth drops, and once the ground was held (`Other`) the second one before it. Small flags stand
		// where its reach ends, each a sign of its own: it is there where there is floor under it.
		FRow Row(Of, TEXT("WarBanner"), 40.0f, 420.0f);
		Row.Thing.Rule = FName(Effects::WarBannerKey);
		const FVector Wide = ModelAt(12.0, 0.0, 332.0);
		const FVector Second = ModelAt(22.0, 0.0, 333.0);
		// A CLOTH DROPS FROM ITS YARD, where its zero is.
		constexpr double Rolled = 0.10;
		const FVector StillRolled(1.0, 1.0, Rolled);
		const FVector Down(1.0, 1.0, 1.0 / Rolled);
		Row.Life(0.0f, 0.0f, 0.0f, 0.0f, 0.0f)
			.Part(TEXT("pole"), Always)
			.Part(TEXT("cloth_rolled"), Standing, Wide)
			.Part(TEXT("ties"), Standing, Wide)
			.Part(TEXT("cloth_planted"), Gone | Other, Wide,
				  {Move(EBy::Broken, 0.7f, FVector::ZeroVector, FQuat::Identity, Down)}, FQuat::Identity, StillRolled)
			.Part(TEXT("cloth_second"), Standing | Gone, Second)
			.Part(TEXT("ties_second"), Standing | Gone, Second)
			.Part(TEXT("cloth_held"), Other, Second,
				  {Move(EBy::Other, 0.8f, FVector::ZeroVector, FQuat::Identity, Down)}, FQuat::Identity, StillRolled);
		constexpr int32 Flags = 12;
		for (int32 Index = 0; Index < Flags; ++Index)
		{
			const double Way = 2.0 * UE_DOUBLE_PI * Index / Flags;
			const FVector Foot(Effects::WarBannerRadiusCm * FMath::Cos(Way), Effects::WarBannerRadiusCm * FMath::Sin(Way), 0.0);
			const FQuat Turned = ModelTurned(0.0, 0.0, 47.0 * Index);
			// STUCK INTO THE FLOOR FROM ABOVE.
			const FVector Above(0.0, 0.0, 150.0);
			const TArray<FMove> Falls = {Move(EBy::Sign, 0.3f, -Above)};
			Row.Part(TEXT("flag"), Gone | Other, Foot + Above, Falls, Turned).Once(Index);
			Row.Part(TEXT("flag_cloth"), Gone | Other, Foot + ModelAt(0.0, 0.0, 120.0) + Above, Falls, Turned).Once(Index);
		}
		Add(Out, Row);
	}
	// THE SIGN OF LIFE IS ONE SMALL OIL LAMP that goes out when the thing is used.
	const auto Relic = [&Out, Of](const TCHAR* Name, int32 Kind, float WidthCm, float HeightCm)
	{
		FRow Row(Of, Name, WidthCm, HeightCm);
		Row.Thing.Rule = FName(Effects::BattlefieldRelicsKey);
		Row.Thing.Kind = FName(Effects::BattlefieldRelicKindName(Kind));
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("whole"), Standing)
			.Part(TEXT("broken"), Gone);
		Add(Out, Row);
	};
	Relic(TEXT("RelicFury"), Effects::BattlefieldRelicFury, 120.0f, 240.0f);
	Relic(TEXT("RelicHaste"), Effects::BattlefieldRelicHaste, 130.0f, 150.0f);
	Relic(TEXT("RelicBulwark"), Effects::BattlefieldRelicBulwark, 160.0f, 220.0f);
}

void CataclysmPlacedThingRowsFile::TheVoid(TArray<FCataclysmPlacedRow>& Out)
{
	// ITS COUNT IS THE LAST SECONDS BEFORE A CREATURE COMES: first an eye looks out of the tear, then two arms push it apart. Then its
	// skin draws shut again. It is never destroyed.
	FRow Row(TEXT("Void"), TEXT("Portal"), 300.0f, 300.0f);
	Row.Thing.Creature = TEXT("CataclysmPortalCharacter");
	Row.Life(0.5f, 1.0f, 0.5f, 0.0f)
		.Part(TEXT("arch"), Always)
		.Part(TEXT("dark"), Always);
	constexpr float Looks = 0.01f;
	constexpr float Pushes = 0.55f;
	constexpr float JustBefore = Pushes - 0.01f;
	// EACH HALF OF THE SKIN hangs from its root in the stone and is drawn in toward it.
	const auto Skin = [&Row](const TCHAR* Left, const TCHAR* Right, float From, float To, double Begins, const FMove& Draws)
	{
		Row.Part(Left, Always, ModelAt(0.0, 100.0, 0.0), {Draws}, FQuat::Identity, FVector(1.0, Begins, 1.0)).While(From, To);
		Row.Part(Right, Always, ModelAt(0.0, -100.0, 0.0), {Draws}, FQuat::Identity, FVector(1.0, Begins, 1.0)).While(From, To);
	};
	const auto Drawn = [](float From, float To, float Seconds, double Share)
	{
		return Counted(From, To, Seconds, FVector::ZeroVector, FVector(1.0, Share, 1.0));
	};
	Skin(TEXT("skin_shut_left"), TEXT("skin_shut_right"), 0.0f, Looks, 1.0, Drawn(0.0f, Looks, 0.6f, 0.55));
	Skin(TEXT("skin_bulged_left"), TEXT("skin_bulged_right"), Looks, Pushes, 1.25, Drawn(0.0f, Looks, 0.4f, 1.0 / 1.25));
	Skin(TEXT("skin_pushed_left"), TEXT("skin_pushed_right"), Pushes, 2.0f, 1.8, Drawn(JustBefore, Pushes, 0.35f, 1.0 / 1.8));
	const FVector OutOfTheDark = ModelAt(46.0, 0.0, 0.0);
	Row.Part(TEXT("eye"), Always, ModelAt(-9.0, 0.0, 164.0) - OutOfTheDark,
			 {Counted(0.0f, Looks, 0.5f, OutOfTheDark), Counted(JustBefore, Pushes, 0.2f, -OutOfTheDark)}, ModelTurned(0.0, -47.0, 0.0))
		.While(Looks, 0.8f);
	const FVector Reaches = ModelAt(70.0, 0.0, 0.0);
	Row.Part(TEXT("arm_left"), Always, ModelAt(9.0, 61.0, 176.0) - Reaches, {Counted(JustBefore, Pushes, 0.35f, Reaches)}).While(Pushes);
	Row.Part(TEXT("arm_right"), Always, ModelAt(9.0, -61.0, 138.0) - Reaches, {Counted(JustBefore, Pushes, 0.35f, Reaches)}).While(Pushes);
	Add(Out, Row);

	// THE CRACK of Grasping Tentacles bursts: its slabs are thrown up one after the other. The arms that come out of it are
	// `CataclysmGraspingArms.cpp`'s.
	FRow Crack(TEXT("Void"), TEXT("GraspingTentacles"), 120.0f, 16.0f);
	Crack.Thing.Rule = FName(UCataclysmDungeonModifierEffects::GraspingTentaclesKey);
	Crack.Part(TEXT("inside"), Always, FVector::ZeroVector, {Move(EBy::Arriving, 0.12f, FVector::ZeroVector, FQuat::Identity, FVector(20.0, 20.0, 1.0))},
			   FQuat::Identity, FVector(0.05, 0.05, 1.0));
	const auto Slab = [&Crack](const TCHAR* Name, const FVector& At, double Degrees, float Seconds)
	{
		const FVector Below(0.0, 0.0, -At.Z - 6.0);
		Crack.Part(Name, Always, At + Below, {Move(EBy::Arriving, Seconds, -Below)}, ModelTurned(0.0, 0.0, Degrees));
	};
	Slab(TEXT("slab1"), ModelAt(47.0, -21.0, 8.0), -24.1, 0.14f);
	Slab(TEXT("slab2"), ModelAt(8.0, 40.0, 9.0), 78.7, 0.20f);
	Slab(TEXT("slab3"), ModelAt(-43.0, 27.0, 5.0), 147.9, 0.11f);
	Slab(TEXT("slab4"), ModelAt(-49.0, -20.0, 9.0), -157.8, 0.26f);
	Slab(TEXT("slab5"), ModelAt(9.0, -40.0, 6.0), -77.3, 0.17f);
	Add(Out, Crack);
}

const TArray<FCataclysmPlacedRow>& CataclysmPlacedThingRows()
{
	static const TArray<FCataclysmPlacedRow> Rows = []()
	{
		TArray<FCataclysmPlacedRow> Out;
		CataclysmPlacedThingRowsFile::Demonic(Out);
		CataclysmPlacedThingRowsFile::Death(Out);
		CataclysmPlacedThingRowsFile::War(Out);
		CataclysmPlacedThingRowsFile::TheVoid(Out);
		return Out;
	}();
	return Rows;
}
