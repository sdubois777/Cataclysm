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
				   TArray<FMove> Moves = {})
		{
			FCataclysmPlacedPart& One = Thing.Parts.AddDefaulted_GetRef();
			const FString Package = Begins + Name;
			One.Path = Package + TEXT(".") + FPaths::GetCleanFilename(Package);
			One.SeenIn = SeenIn;
			One.Place = Place;
			One.Moves = MoveTemp(Moves);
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
		FRow Row(Of, TEXT("RiftAltar"), 240.0f, 130.0f);
		Row.Thing.Creature = TEXT("CataclysmRiftAltarCharacter");
		Row.Life(0.6f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("whole"), Whole)
			.Part(TEXT("cracked"), Damaged)
			.Part(TEXT("broken"), Gone);
		Add(Out, Row);
	}
	{
		// TWO FANGS AND A TEAR THAT WIDENS UNTIL THE RIFT IS AT ITS STRONGEST. Broken, the fangs lie crossed on the scar.
		FRow Row(Of, TEXT("AbyssalRift"), 450.0f, 540.0f);
		Row.Thing.Creature = TEXT("CataclysmRiftCharacter");
		const auto Fang = [](float Side)
		{
			return TArray<FMove>{
				Move(EBy::Progress, 0.5f, FVector(0.0f, 60.0f * Side, 0.0f)),
				Move(EBy::Gone, 0.9f, FVector(0.0f, 0.0f, 20.0f), Tipped(FVector(0.0f, -Side, 0.0f), 75.0f))};
		};
		Row.Life(0.6f, 1.0f, 1.0f, 0.0f)
			.Part(TEXT("fang_left"), Always, FVector(0.0f, -100.0f, 0.0f), Fang(-1.0f))
			.Part(TEXT("fang_right"), Always, FVector(0.0f, 100.0f, 0.0f), Fang(1.0f))
			.Part(TEXT("tear"), Standing, FVector::ZeroVector,
				  {Move(EBy::Progress, 0.5f, FVector::ZeroVector, FQuat::Identity, FVector(1.0f, 2.0f, 1.0f))})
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
		// THREE HORNS THAT COME UP THROUGH THE FLOOR and fall outward.
		FRow Row(Of, TEXT("PsychicConduit"), 200.0f, 300.0f);
		Row.Thing.Creature = TEXT("CataclysmPsychicConduitCharacter");
		Row.Life(1.0f, 1.0f, 0.6f, 0.0f);
		const TCHAR* const Horns[] = {TEXT("horn1"), TEXT("horn2"), TEXT("horn3")};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Horns); ++Index)
		{
			const FVector Outward = FRotator(0.0f, 120.0f * Index, 0.0f).Vector();
			Row.Part(Horns[Index], Always, Outward * 70.0f - FVector(0.0f, 0.0f, 300.0f),
					 {Move(EBy::Arriving, 1.0f, FVector(0.0f, 0.0f, 300.0f)),
					  Move(EBy::Gone, 0.8f, FVector::ZeroVector, Tipped(Outward, 82.0f))});
		}
		Row.Part(TEXT("ember"), Standing, FVector(0.0f, 0.0f, -120.0f),
				 {Move(EBy::Arriving, 1.0f, FVector(0.0f, 0.0f, 300.0f))});
		Add(Out, Row);
	}
	{
		FRow Row(Of, TEXT("PactAltar"), 180.0f, 170.0f);
		Row.Thing.Rule = FName(Effects::PactOfTemptationKey);
		Row.Life(1.0f, 1.0f, 1.0f, 0.0f)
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
			.Part(TEXT("coal"), Always);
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
