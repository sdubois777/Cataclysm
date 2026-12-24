// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Character/CataclysmPlayerCharacter.h"

/** What the picture run shows of the Void: its seven forms (`CataclysmVoidForm.h`), each as a skill will use it, and then what lasts: the hands of
 *  Appetite, the hold of Grasping Dark, the ring of Feeding Dark with one it swallows, and Pounce's slime over the whole body. */
namespace CataclysmVoidFormShots
{
	using namespace CataclysmModelLookShots;

	FCataclysmVoidFormAsk ArmAt(const FStage& Stage, const FVector2D& At, const FVector2D& Toward, float LongCm, float ThickCm, float SeeThrough)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = ECataclysmVoidForm::Arm;
		Ask.At = Stage.Spot(At);
		Ask.Toward = Stage.Spot(Toward);
		Ask.LengthCm = LongCm;
		Ask.SizeCm = ThickCm;
		Ask.SeeThrough = SeeThrough;
		return Ask;
	}

	FCataclysmVoidFormAsk TearFrom(const FVector& From, const FVector& To, float WideCm)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = ECataclysmVoidForm::Tear;
		Ask.At = (From + To) * 0.5;
		Ask.Toward = To;
		Ask.LengthCm = static_cast<float>(FVector::Dist(From, To));
		Ask.SizeCm = WideCm;
		return Ask;
	}

	void Arms(FStage& Stage)
	{
		// ONE SOLID AND ONE DISSOLVED, both tall and before the warning, and three low ones at an enemy's feet.
		TArray<FCataclysmVoidFormAsk> Asks;
		Asks.Add(ArmAt(Stage, FVector2D(60.0, 110.0), EnemiesAt[0], 260.0f, 34.0f, 0.0f));
		Asks.Add(ArmAt(Stage, FVector2D(60.0, -120.0), EnemiesAt[1], 260.0f, 34.0f, 0.55f));
		for (int32 Low = 0; Low < 3; ++Low)
		{
			const FVector2D Out = FVector2D(45.0, 0.0).GetRotated(Low * 120.0 + 20.0);
			Asks.Add(ArmAt(Stage, EnemiesAt[2] + Out, EnemiesAt[2], 95.0f, 18.0f, 0.0f));
			Asks.Last().LateSeconds = Low * 0.06f;
			Asks.Last().Bend = 2.4f;
		}
		for (FCataclysmVoidFormAsk& Ask : Asks)
		{
			Ask.Seconds = 1.6f;
		}
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("the Void's forms"));
		Stage.SayWhere(TEXT("arm"), Asks[0].At, Asks[0].At + FVector(60.0, 40.0, 190.0));
		Stage.SayWhere(TEXT("arm_dissolved"), Asks[1].At, Asks[1].At + FVector(60.0, -40.0, 190.0));
		Stage.SayWhere(TEXT("arms_low"), Asks[2].At - FVector(60.0, 70.0, 0.0), Asks[2].At + FVector(0.0, 50.0, 70.0));
	}

	void Tears(FStage& Stage)
	{
		// ONE WIDE AND LEVEL BEFORE THE PLAYER, as Erasure leaves it, and a small one through an enemy.
		const FVector From = Stage.Spot(FVector2D(75.0, -140.0), 110.0f);
		const FVector To = Stage.Spot(FVector2D(75.0, 140.0), 110.0f);
		const FVector Struck = Stage.Spot(EnemiesAt[2], 90.0f);
		TArray<FCataclysmVoidFormAsk> Asks = {TearFrom(From, To, 55.0f),
											  TearFrom(Struck + FVector(-35.0, -45.0, 30.0), Struck + FVector(-35.0, 40.0, -25.0), 22.0f)};
		Asks[0].Seconds = 0.9f;
		Asks[1].Seconds = 0.7f;
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("the Void's forms"));
		Stage.SayWhere(TEXT("tear"), From - FVector(0.0, 0.0, 25.0), To + FVector(0.0, 0.0, 25.0));
	}

	void ThreadsAndShards(FStage& Stage)
	{
		// TWO ENEMIES ON THREADS TO THE PLAYER'S FEET, and the third with shards in it. Nobody is moved: only the look is judged.
		TArray<FCataclysmVoidFormAsk> Asks;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
			Ask.Form = ECataclysmVoidForm::Threads;
			Ask.At = Stage.Spot(EnemiesAt[Index], 70.0f);
			Ask.Toward = Stage.Spot(FVector2D(30.0, 0.0), 25.0f);
			Ask.SizeCm = 4.5f;
			Ask.Seconds = 1.1f;
		}
		FCataclysmVoidFormAsk& Shards = Asks.AddDefaulted_GetRef();
		Shards.Form = ECataclysmVoidForm::Shards;
		Shards.At = Stage.Spot(EnemiesAt[2], 75.0f);
		Shards.SizeCm = 60.0f;
		Shards.LengthCm = 130.0f;
		Shards.Seconds = 1.6f;
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("the Void's forms"));
		Stage.SayWhere(TEXT("threads"), Asks[0].Toward, Asks[0].At);
		Stage.SayWhere(TEXT("shards"), Asks[2].At - FVector(0.0, 30.0, 50.0), Asks[2].At + FVector(0.0, 30.0, 50.0));
	}

	void Holes(FStage& Stage)
	{
		// A DEEP ONE HALF UNDER THE WARNING'S EDGE, which must stay whole over it, and a small flat one under an enemy.
		TArray<FCataclysmVoidFormAsk> Asks;
		for (const bool bDeep : {true, false})
		{
			FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
			Ask.Form = ECataclysmVoidForm::Hole;
			Ask.At = Stage.Spot(bDeep ? FVector2D(-60.0, 130.0) : EnemiesAt[1]);
			Ask.SizeCm = bDeep ? 220.0f : 90.0f;
			Ask.LengthCm = bDeep ? 420.0f : 0.0f;
			Ask.Seconds = 1.5f;
		}
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("the Void's forms"));
		Stage.SayWhere(TEXT("hole"), Asks[0].At - FVector(110.0, 110.0, 0.0), Asks[0].At + FVector(110.0, 110.0, 0.0));
		Stage.SayWhere(TEXT("hole_flat"), Asks[1].At - FVector(45.0, 45.0, 0.0), Asks[1].At + FVector(45.0, 45.0, 0.0));
	}

	void MouthAndEye(FStage& Stage)
	{
		// FROM THE PLAYER'S FIST over the enemy at the right, as Swallow will do it.
		TArray<FCataclysmVoidFormAsk> Asks;
		FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
		Ask.Form = ECataclysmVoidForm::Mouth;
		Ask.At = Stage.Spot(FVector2D(40.0, 45.0), 105.0f);
		Ask.Toward = Stage.Spot(EnemiesAt[0], 90.0f);
		Ask.SizeCm = 170.0f;
		Ask.LengthCm = 190.0f;
		Ask.Seconds = 1.0f;
		// AND AN EYE ABOVE THE ENEMY AT THE LEFT, once its model is there.
		FCataclysmVoidFormAsk& Eye = Asks.AddDefaulted_GetRef();
		Eye.Form = ECataclysmVoidForm::Eye;
		Eye.At = Stage.Spot(EnemiesAt[1], 250.0f);
		Eye.Toward = Stage.Spot(EnemiesAt[1], 90.0f);
		Eye.SizeCm = 80.0f;
		Eye.Seconds = 1.1f;
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("the Void's forms"));
		Stage.SayWhere(TEXT("mouth"), Asks[0].At - FVector(40.0, 60.0, 20.0), Asks[0].Toward + FVector(40.0, 60.0, 90.0));
		Stage.SayWhere(TEXT("eye"), Asks[1].At - FVector(0.0, 45.0, 45.0), Asks[1].At + FVector(0.0, 45.0, 45.0));
	}

	const TCHAR* const Appetite = TEXT("Void_Fist_Support");
	const TCHAR* const GraspingDark = TEXT("Void_Whip_Support");
	const TCHAR* const FeedingDark = TEXT("Void_All_Aura");
	const TCHAR* const Pounce = TEXT("Void_Fist_Movement");
	const TCHAR* const Type = TEXT("Void");
	TArray<TWeakObjectPtr<UObject>> Lasting;

	/** AS THE SKILLS ASK FOR THEM, so that their rows are what is seen. */
	void WhatLasts(FStage& Stage)
	{
		Lasting = FCataclysmSkillVisuals::BeginLasting(Stage.Player.Get(), Appetite, Type);
		Lasting.Append(FCataclysmSkillVisuals::BeginLasting(Stage.Player.Get(), FeedingDark, Type, ECataclysmVisualMoment::While, /*On=*/nullptr,
															/*Socket=*/NAME_None, FVector::ZeroVector, /*RadiusCm=*/1000.0f));
		const FVector Feet = Stage.Spot(EnemiesAt[0]);
		if (const TWeakObjectPtr<AActor> Held = Stage.Staged[0]; Held.IsValid())
		{
			// NOT AS A WOUND, which ends by itself on an enemy that carries no condition, and nobody has cursed this one.
			Lasting.Append(FCataclysmSkillVisuals::BeginLasting(Held.Get(), GraspingDark, Type, ECataclysmVisualMoment::Cursed));
		}
		UE_LOG(LogTemp, Display, TEXT("MODEL LOOKS: %d of what lasts are shown"), Lasting.Num());
		Stage.SayWhere(TEXT("hands"), Stage.Spot(FVector2D(-20.0, -50.0), 70.0f), Stage.Spot(FVector2D(30.0, 50.0), 130.0f));
		Stage.SayWhere(TEXT("hold"), Feet - FVector(60.0, 60.0, 0.0), Feet + FVector(60.0, 60.0, 60.0));
		// WHERE THE MOUTHS OF THE FAR LEFT OF THE RING ARE IN THE PICTURE: the ring is wider than that to both sides.
		Stage.SayWhere(TEXT("ring"), Stage.Spot(FVector2D(740.0, -720.0)), Stage.Spot(FVector2D(500.0, -960.0)));
	}

	void OneIsSwallowed(FStage& Stage)
	{
		FCataclysmVisualPlace Place;
		Place.At = Stage.Spot(EnemiesAt[2]);
		Place.Toward = Stage.Spot(FVector2D::ZeroVector);
		Place.Body = Stage.Staged[2].Get();
		FCataclysmSkillVisuals::Play(Stage.Player.Get(), FeedingDark, ECataclysmVisualMoment::Eaten, Type, Place);
		Stage.SayWhere(TEXT("swallowed"), Place.At - FVector(70.0, 70.0, 0.0), Place.At + FVector(70.0, 70.0, 80.0));
	}

	void WhatLastsEnds(FStage&)
	{
		FCataclysmSkillVisuals::EndLasting(Lasting);
	}

	void TheWholeBody(FStage& Stage)
	{
		FCataclysmVisualPlace Place;
		Place.At = Stage.Spot(FVector2D::ZeroVector);
		Place.Toward = Stage.Spot(EnemiesAt[0]);
		Place.Body = Stage.Player.Get();
		FCataclysmSkillVisuals::Play(Stage.Player.Get(), Pounce, ECataclysmVisualMoment::Leave, Type, Place);
		Stage.SayWhere(TEXT("whole_body"), Stage.Spot(FVector2D(-30.0, -45.0)), Stage.Spot(FVector2D(30.0, 45.0), 185.0f));
	}

	/** What Grasping Dark and Erasure would cost together. */
	void Costliest(FStage& Stage)
	{
		TArray<FCataclysmVoidFormAsk> Asks;
		for (int32 Index = 0; Index < 12; ++Index)
		{
			const FVector2D Out = FVector2D(1.0, 0.0).GetRotated(Index * 30.0);
			Asks.Add(ArmAt(Stage, Out * 220.0, Out * 400.0, 300.0f, 34.0f, 0.0f));
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Asks.Add(TearFrom(Stage.Spot(FVector2D(-150.0 + 150.0 * Index, -140.0), 110.0f),
							  Stage.Spot(FVector2D(-150.0 + 150.0 * Index, 140.0), 110.0f), 55.0f));
		}
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("the Void's forms"));
	}

	/** Three low arms round an enemy's feet, as Pounce holds everyone it lands among. */
	ACataclysmModelLook* RoundTheFeet(FStage& Stage, AActor& Body)
	{
		TArray<FCataclysmVoidFormAsk> Asks;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FCataclysmVoidFormAsk& Ask = Asks.AddDefaulted_GetRef();
			Ask.Form = ECataclysmVoidForm::Arm;
			Ask.At = Body.GetActorLocation() + FVector(45.0, 0.0, 0.0).RotateAngleAxis(Index * 120.0, FVector::UpVector);
			Ask.Toward = Body.GetActorLocation();
			Ask.LengthCm = 85.0f;
			Ask.SizeCm = 13.0f;
			Ask.Bend = 2.4f;
			Ask.Seconds = 0.8f;
		}
		return FCataclysmVoidForms::Show(*Stage.Player, Asks, {Body.GetRootComponent()});
	}

	TArray<FString> Files()
	{
		TArray<ECataclysmVoidForm> All;
		for (int32 Index = 0; Index < static_cast<int32>(ECataclysmVoidForm::Count); ++Index)
		{
			All.Add(static_cast<ECataclysmVoidForm>(Index));
		}
		TArray<FString> Every = FCataclysmVoidForms::FilesOf(All);
		Every.Append(FCataclysmSkillVisuals::FilesOf({FName(Appetite), FName(GraspingDark), FName(FeedingDark), FName(Pounce)}));
		return Every;
	}

	const FMoment Moments[] = {{0.2f, &Arms}, {1.9f, &Tears}, {3.2f, &ThreadsAndShards}, {5.0f, &Holes}, {6.7f, &MouthAndEye},
							   {8.0f, &WhatLasts}, {9.6f, &OneIsSwallowed}, {10.4f, &WhatLastsEnds}, {10.8f, &TheWholeBody}};

	const FAdds TheVoids(FList{TEXT("Void"), &Files, Moments, 11.6f, &Costliest, TEXT("twelve arms and three tears"),
									&RoundTheFeet, TEXT("three low arms")});
}

#endif // !UE_BUILD_SHIPPING
