// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmWarSign.h"
#include "Character/CataclysmPlayerCharacter.h"

/** What the picture run shows of War: those of its signs that are models (`CataclysmWarSign.h`), on the enemies and on the player. */
namespace CataclysmWarSignShots
{
	using namespace CataclysmModelLookShots;

	/** One sign on one body, struck from where the player stands. Answers the first of its looks. */
	ACataclysmModelLook* Put(FStage& Stage, AActor* On, ECataclysmWarSign Sign, int32 Steps, float Seconds)
	{
		if (!On)
		{
			return nullptr;
		}
		FCataclysmWarSignAsk Ask;
		Ask.Sign = Sign;
		Ask.Steps = Steps;
		Ask.Seconds = Seconds;
		Ask.From = Stage.Player->GetActorLocation();
		const TArray<ACataclysmModelLook*> Shown = FCataclysmWarSigns::Show(*Stage.Player, *On, Ask);
		return Shown.IsEmpty() ? nullptr : Shown[0];
	}

	void OnEnemy(FStage& Stage, int32 Which, ECataclysmWarSign Sign, int32 Steps, float Seconds)
	{
		Stage.Expect(Put(Stage, Stage.Staged[Which].Get(), Sign, Steps, Seconds), TEXT("War's signs"));
	}

	/** Where on the picture a sign on one of the three enemies is: at the legs, or above them. */
	void SayWhere(const TCHAR* Name, const FStage& Stage, int32 Which, bool bLegs)
	{
		Stage.SayWhere(Name, Stage.Spot(EnemiesAt[Which] - FVector2D(0.0, 45.0), bLegs ? 0.0f : 60.0f),
					   Stage.Spot(EnemiesAt[Which] + FVector2D(0.0, 45.0), bLegs ? 80.0f : 150.0f));
	}

	void First(FStage& Stage)
	{
		OnEnemy(Stage, 0, ECataclysmWarSign::Plates, 8, 2.8f);
		SayWhere(TEXT("plates"), Stage, 0, false);
		OnEnemy(Stage, 1, ECataclysmWarSign::Earth, 1, 2.8f);
		SayWhere(TEXT("clay_ankles"), Stage, 1, true);
		OnEnemy(Stage, 2, ECataclysmWarSign::Bolt, 1, 2.8f);
		SayWhere(TEXT("bolt"), Stage, 2, true);
	}

	void Second(FStage& Stage)
	{
		OnEnemy(Stage, 0, ECataclysmWarSign::LeatherEnds, 1, 2.6f);
		SayWhere(TEXT("leather"), Stage, 0, false);
		OnEnemy(Stage, 1, ECataclysmWarSign::Earth, 3, 2.6f);
		SayWhere(TEXT("clay_hips"), Stage, 1, true);
		OnEnemy(Stage, 2, ECataclysmWarSign::Stake, 1, 2.6f);
		SayWhere(TEXT("stake"), Stage, 2, true);
		Stage.Expect(Put(Stage, Stage.Player.Get(), ECataclysmWarSign::BannerCloth, 1, 5.2f), TEXT("War's cloth"));
		Stage.SayWhere(TEXT("cloth"), Stage.Spot(FVector2D(0.0, -60.0), 20.0f), Stage.Spot(FVector2D(0.0, 60.0), 140.0f));
	}

	void Third(FStage& Stage)
	{
		// PAIRS THAT SKILLS LAY TOGETHER must still be told apart: a spike in clay, a cut between plates.
		OnEnemy(Stage, 0, ECataclysmWarSign::OpenCut, 3, 2.4f);
		SayWhere(TEXT("cut"), Stage, 0, false);
		OnEnemy(Stage, 1, ECataclysmWarSign::Earth, 2, 2.4f);
		SayWhere(TEXT("clay_knees"), Stage, 1, true);
		OnEnemy(Stage, 1, ECataclysmWarSign::Spike, 1, 2.4f);
		SayWhere(TEXT("spike"), Stage, 1, true);
		OnEnemy(Stage, 2, ECataclysmWarSign::OpenCut, 1, 2.4f);
		SayWhere(TEXT("cut_small"), Stage, 2, false);
		OnEnemy(Stage, 2, ECataclysmWarSign::Plates, 3, 2.4f);
		SayWhere(TEXT("plates_three"), Stage, 2, false);
	}

	/** As much as twelve enemies wear at worst, four times over on each of the three that stand here. */
	void Costliest(FStage& Stage)
	{
		for (int32 Index = 0; Index < 12; ++Index)
		{
			AActor* On = Stage.Staged[Index % 3].Get();
			Stage.Expect(Put(Stage, On, ECataclysmWarSign::Earth, 3, 3.0f), TEXT("War's signs"));
			Stage.Expect(Put(Stage, On, ECataclysmWarSign::Plates, 8, 3.0f), TEXT("War's signs"));
			Stage.Expect(Put(Stage, On, ECataclysmWarSign::LeatherEnds, 1, 3.0f), TEXT("War's signs"));
		}
	}

	/** Four looks on one enemy, the most that one sign is. */
	ACataclysmModelLook* ClayToTheHips(FStage& Stage, AActor& Body)
	{
		return Put(Stage, &Body, ECataclysmWarSign::Earth, 3, 0.9f);
	}

	TArray<FString> Files()
	{
		TArray<ECataclysmWarSign> All;
		for (int32 Index = 0; Index < static_cast<int32>(ECataclysmWarSign::Count); ++Index)
		{
			All.Add(static_cast<ECataclysmWarSign>(Index));
		}
		return FCataclysmWarSigns::FilesOf(All);
	}

	const FMoment Moments[] = {{0.2f, &First}, {3.2f, &Second}, {6.0f, &Third}};

	const FAdds Wars(FList{TEXT("War"), &Files, Moments, 9.0f, &Costliest, TEXT("clay to the hips, eight plates and leather, twelve times"), &ClayToTheHips,
						   TEXT("clay to the hips, four looks")});
}

#endif // !UE_BUILD_SHIPPING
