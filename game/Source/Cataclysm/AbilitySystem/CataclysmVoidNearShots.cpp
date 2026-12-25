// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"

/** THE VOID'S FORMS ONE BY ONE, in the light chosen for the dungeons, on dark grey bodies and without a warning, to judge the forms themselves. How
 *  they stand beside a warning and on five floors is shown by `CataclysmVoidFormShots.cpp`. */
namespace CataclysmVoidNearShots
{
	using namespace CataclysmModelLookShots;

	const TCHAR* const Pounce = TEXT("Void_Fist_Movement");
	const TCHAR* const GraspingDark = TEXT("Void_Whip_Support");
	const TCHAR* const Type = TEXT("Void");
	TArray<TWeakObjectPtr<UObject>> Slowing;

	FCataclysmVoidFormAsk Ask(ECataclysmVoidForm Form, const FVector& At, const FVector& Toward, float LengthCm, float SizeCm, float Seconds)
	{
		FCataclysmVoidFormAsk Made;
		Made.Form = Form;
		Made.At = At;
		Made.Toward = Toward;
		Made.LengthCm = LengthCm;
		Made.SizeCm = SizeCm;
		Made.Seconds = Seconds;
		return Made;
	}

	void OneArm(FStage& Stage)
	{
		const FVector At = Stage.Spot(FVector2D(40.0, 70.0));
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, {Ask(ECataclysmVoidForm::Arm, At, Stage.Spot(EnemiesAt[0]), 250.0f, 28.0f, 1.7f)}),
					 TEXT("the arm"));
		Stage.SayWhere(TEXT("arm"), At - FVector(30.0, 30.0, 0.0), At + FVector(80.0, 90.0, 170.0));
	}

	/** One held as Pounce holds it, one slowed as Grasping Dark slows it. AS THE SKILLS ASK, so that their rows are what is seen. */
	void Gripped(FStage& Stage)
	{
		AActor* Held = Stage.Staged[1].Get();
		AActor* Slowed = Stage.Staged[2].Get();
		if (!Held || !Slowed || !UCataclysmSkillEffects::ApplyPin(Stage.Player.Get(), Held, 2.0f))
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: nobody could be pinned, so no grip is shown"));
			return;
		}
		const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
		FCataclysmSkillVisuals::BeginWound(*Stage.Player, *Held, Pounce, Type, Stage.Spot(FVector2D::ZeroVector), MakeArrayView(&Pin, 1),
										   ECataclysmVisualMoment::Pinned);
		Slowing = FCataclysmSkillVisuals::BeginLasting(Slowed, GraspingDark, Type, ECataclysmVisualMoment::Cursed);
		const FVector Round(60.0, 60.0, 0.0);
		const FVector Up(0.0, 0.0, 100.0);
		Stage.SayWhere(TEXT("held"), Stage.Spot(EnemiesAt[1]) - Round, Stage.Spot(EnemiesAt[1]) + Round + Up);
		Stage.SayWhere(TEXT("slowed"), Stage.Spot(EnemiesAt[2]) - Round, Stage.Spot(EnemiesAt[2]) + Round + Up);
	}

	void NoLongerSlowed(FStage&)
	{
		FCataclysmSkillVisuals::EndLasting(Slowing);
	}

	void Ropes(FStage& Stage)
	{
		const FVector At = Stage.Spot(EnemiesAt[0], 95.0f);
		const FVector To = Stage.Spot(FVector2D(20.0, 20.0), 100.0f);
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, {Ask(ECataclysmVoidForm::Threads, At, To, 0.0f, 9.0f, 1.0f)}), TEXT("the threads"));
		Stage.SayWhere(TEXT("threads"), To, At);
	}

	/** WHAT A SKILL'S OWN ROW SAYS about one body, for so long, or until it is ended at 0. Answers the last of it. */
	ACataclysmModelLook* AsItsRowSays(FStage& Stage, const TCHAR* Skill, ECataclysmVisualMoment Moment, AActor& Body, float Seconds)
	{
		const FCataclysmVoidLook* Row = FCataclysmVoidLooks::Rows().FindByPredicate(
			[&](const FCataclysmVoidLook& One) { return FCString::Strcmp(One.SkillRow, Skill) == 0 && One.Moment == Moment; });
		if (!Row)
		{
			return nullptr;
		}
		FCataclysmVisualPlace Place;
		Place.At = Body.GetActorLocation();
		Place.Toward = Place.At;
		Place.Body = &Body;
		TArray<FCataclysmVoidPart> Parts;
		Row->Compose({*Stage.Player, *Body.GetWorld(), Place, Body.GetRootComponent()}, Parts);
		ACataclysmModelLook* Last = nullptr;
		for (FCataclysmVoidPart& Part : Parts)
		{
			for (FCataclysmVoidFormAsk& One : Part.Asks)
			{
				One.Seconds = Seconds;
			}
			Last = FCataclysmVoidForms::Show(*Stage.Player, Part.Asks, Part.Holds);
		}
		return Last;
	}

	void Glass(FStage& Stage)
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			if (AActor* Body = Stage.Staged[Index].Get())
			{
				Stage.Expect(AsItsRowSays(Stage, GraspingDark, ECataclysmVisualMoment::Wound, *Body, 1.7f), TEXT("the shards"));
			}
		}
		const FVector Wide(20.0, 60.0, 80.0);
		Stage.SayWhere(TEXT("shards"), Stage.Spot(EnemiesAt[0], 90.0f) - Wide, Stage.Spot(EnemiesAt[0], 90.0f) + Wide);
		Stage.SayWhere(TEXT("shards_other"), Stage.Spot(EnemiesAt[1], 90.0f) - Wide, Stage.Spot(EnemiesAt[1], 90.0f) + Wide);
	}

	void OneTear(FStage& Stage)
	{
		const FVector From = Stage.Spot(FVector2D(75.0, -140.0), 110.0f);
		const FVector To = Stage.Spot(FVector2D(75.0, 140.0), 110.0f);
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, {Ask(ECataclysmVoidForm::Tear, (From + To) * 0.5, To, 280.0f, 55.0f, 0.9f)}), TEXT("the tear"));
		Stage.SayWhere(TEXT("tear"), From - FVector(0.0, 0.0, 25.0), To + FVector(0.0, 0.0, 25.0));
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

	void OneHole(FStage& Stage)
	{
		const FVector At = Stage.Spot(FVector2D(-60.0, 130.0));
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, {Ask(ECataclysmVoidForm::Hole, At, At, 420.0f, 220.0f, 1.5f)}), TEXT("the hole"));
		Stage.SayWhere(TEXT("hole"), At - FVector(110.0, 110.0, 0.0), At + FVector(110.0, 110.0, 0.0));
	}

	void MouthAndEye(FStage& Stage)
	{
		const FVector Mouth = Stage.Spot(FVector2D(40.0, 45.0), 105.0f);
		const FVector Bitten = Stage.Spot(EnemiesAt[0], 90.0f);
		const FVector Eye = Stage.Spot(FVector2D(-20.0, -170.0), 130.0f);
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, {Ask(ECataclysmVoidForm::Mouth, Mouth, Bitten, 190.0f, 170.0f, 1.0f),
															   Ask(ECataclysmVoidForm::Eye, Eye, Stage.Spot(EnemiesAt[1], 90.0f), 0.0f, 80.0f, 1.3f)}),
					 TEXT("the mouth and the eye"));
		Stage.SayWhere(TEXT("mouth"), Mouth - FVector(40.0, 60.0, 20.0), Bitten + FVector(40.0, 60.0, 90.0));
		Stage.SayWhere(TEXT("eye"), Eye - FVector(0.0, 45.0, 45.0), Eye + FVector(0.0, 45.0, 45.0));
	}

	void TwelveArms(FStage& Stage)
	{
		TArray<FCataclysmVoidFormAsk> Asks;
		for (int32 Index = 0; Index < 12; ++Index)
		{
			const FVector2D Out = FVector2D(1.0, 0.0).GetRotated(Index * 30.0);
			Asks.Add(Ask(ECataclysmVoidForm::Arm, Stage.Spot(Out * 220.0), Stage.Spot(Out * 400.0), 300.0f, 34.0f, 0.0f));
		}
		Stage.Expect(FCataclysmVoidForms::Show(*Stage.Player, Asks), TEXT("twelve arms"));
	}

	/** As Pounce holds everyone it lands among. */
	ACataclysmModelLook* TwoArmsThatGrip(FStage& Stage, AActor& Body)
	{
		return AsItsRowSays(Stage, Pounce, ECataclysmVisualMoment::Pinned, Body, 0.8f);
	}

	TArray<FString> Files()
	{
		TArray<FString> Every = FCataclysmVoidForms::FilesOf({ECataclysmVoidForm::Arm, ECataclysmVoidForm::Threads, ECataclysmVoidForm::Shards, ECataclysmVoidForm::Tear,
															   ECataclysmVoidForm::Hole, ECataclysmVoidForm::Mouth, ECataclysmVoidForm::Eye});
		Every.Append(FCataclysmSkillVisuals::FilesOf({FName(GraspingDark), FName(Pounce)}));
		return Every;
	}

	const FMoment Moments[] = {{0.2f, &OneArm}, {2.4f, &Gripped}, {4.0f, &NoLongerSlowed}, {5.2f, &Ropes}, {6.6f, &Glass}, {8.8f, &OneTear}, {10.2f, &TheWholeBody},
								{11.6f, &OneHole}, {13.4f, &MouthAndEye}};

	const FAdds TheVoidsNear(FList{TEXT("VoidNear"), &Files, Moments, 15.0f, &TwelveArms, TEXT("twelve arms"), &TwoArmsThatGrip, TEXT("two arms that grip"),
								   /*WhoStandsAt=*/nullptr, /*bInTheDungeonsLight=*/true});
}

#endif // !UE_BUILD_SHIPPING
