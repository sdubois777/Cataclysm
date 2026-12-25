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

	/** Tipped over toward `Out`, a direction along the floor. */
	FQuat Tipped(const FVector& Out, float Degrees)
	{
		return FQuat(FVector(-Out.Y, Out.X, 0.0f).GetSafeNormal(), FMath::DegreesToRadians(Degrees));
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
	{
		// EMBRACED IT IS BURNT OUT; CLEANSED, ITS LANTERN LIES ON THE FLOOR.
		FRow Row(Of, TEXT("GrimTotem"), 80.0f, 260.0f);
		Row.Thing.Rule = FName(Effects::GrimTotemsKey);
		Row.Thing.OtherChoice = FName(Effects::GrimTotemsCleanse);
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f, 0.0f)
			.Part(TEXT("post"), Always)
			.Part(TEXT("lantern"), Always, FVector(0.0f, 40.0f, 190.0f),
				  {Move(EBy::Other, 0.5f, FVector(25.0f, 15.0f, -180.0f), Tipped(FVector(1.0f, 0.0f, 0.0f), 80.0f))});
		Add(Out, Row);
	}
	{
		FRow Row(Of, TEXT("NecroticBloom"), 160.0f, 130.0f);
		Row.Thing.Creature = TEXT("CataclysmBloomCharacter");
		Row.Life(0.4f, 1.0f, 0.6f, 0.0f)
			.Part(TEXT("closed"), Unused)
			.Part(TEXT("open"), Awake)
			.Part(TEXT("torn"), Damaged)
			.Part(TEXT("flat"), Gone);
		Add(Out, Row);
	}
	{
		// EVERY COUNTED DEATH BREAKS A BAND, and the lid slides off as the lord comes.
		FRow Row(Of, TEXT("ObsidianSarcophagus"), 260.0f, 110.0f);
		Row.Thing.Creature = TEXT("CataclysmSarcophagusCharacter");
		Row.Thing.ProgressWhenGone = 1.0f;
		Row.Life(0.4f, 0.4f, 0.4f, 0.0f)
			.Part(TEXT("box"), Always)
			.Part(TEXT("lid"), Always, FVector(0.0f, 0.0f, 85.0f),
				  {Move(EBy::Gone, 0.9f, FVector(-95.0f, 0.0f, -45.0f), Tipped(FVector(-1.0f, 0.0f, 0.0f), 50.0f))});
		constexpr int32 Bands = Effects::ObsidianSarcophagiDeathsForTheLord;
		for (int32 Index = 0; Index < Bands; ++Index)
		{
			FMove Falls = Move(EBy::Progress, 0.4f, FVector(75.0f, 0.0f, -50.0f), Tipped(FVector(1.0f, 0.0f, 0.0f), 85.0f));
			Falls.Starts = static_cast<float>(Index) / Bands;
			Falls.Ends = static_cast<float>(Index + 1) / Bands;
			Row.Part(*FString::Printf(TEXT("band%d"), Index + 1), Always,
					 FVector(0.0f, (Index - 0.5f * (Bands - 1)) * 30.0f, 55.0f), {Falls});
		}
		Add(Out, Row);
	}
	{
		// THE HEAP PULLS TOGETHER WHILE ITS FUSE RUNS. An enemy makes a new one every eight seconds, so a scattered one goes.
		FRow Row(Of, TEXT("BonePyre"), 120.0f, 140.0f);
		Row.Thing.Creature = TEXT("CataclysmBonePyreCharacter");
		Row.Thing.WreckSeconds = 6.0f;
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("heap"), Standing, FVector::ZeroVector,
				  {Move(EBy::Progress, 0.1f, FVector::ZeroVector, FQuat::Identity, FVector(0.75f, 0.75f, 1.1f))})
			.Part(TEXT("scattered"), Gone);
		Add(Out, Row);
	}
}

void CataclysmPlacedThingRowsFile::War(TArray<FCataclysmPlacedRow>& Out)
{
	using Effects = UCataclysmDungeonModifierEffects;
	const TCHAR* const Of = TEXT("War");
	// THE SIGN OF LIFE IS ONE SMALL OIL LAMP that goes out when the thing is used.
	{
		FRow Row(Of, TEXT("WarBanner"), 40.0f, 400.0f);
		Row.Thing.Rule = FName(Effects::WarBannerKey);
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f, 0.0f)
			.Part(TEXT("pole"), Always)
			.Part(TEXT("cloth_rolled"), Standing)
			.Part(TEXT("cloth_planted"), Gone | Other)
			.Part(TEXT("cloth_held"), Other);
		Add(Out, Row);
	}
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
	// AN EYE LOOKS OUT OF THE TEAR BEFORE A CREATURE COMES. It is never destroyed.
	FRow Row(TEXT("Void"), TEXT("Portal"), 300.0f, 300.0f);
	Row.Thing.Creature = TEXT("CataclysmPortalCharacter");
	Row.Life(0.5f, 1.0f, 0.5f, 0.0f)
		.Part(TEXT("arch"), Always)
		.Part(TEXT("tear"), Always)
		.Part(TEXT("eye"), Awake, FVector(-30.0f, 0.0f, 150.0f),
			  {Move(EBy::Awake, 1.2f, FVector(45.0f, 0.0f, 0.0f))});
	Add(Out, Row);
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
