// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmVoidLooks.h"
#include "AbilitySystem/CataclysmVoidSlime.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmModelRing.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Algo/AnyOf.h"
#include "Algo/Find.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace CataclysmVoidLooksFile
{
	using EMoment = ECataclysmVisualMoment;

	/** By this an actor is known for one of these, because other damage types show models too. */
	const FName Mine(TEXT("VoidLook"));

	/** Whether it is on an enemy, of which one use may reach forty. */
	bool IsOnAnEnemy(EMoment Moment)
	{
		return Moment == EMoment::Hit || Moment == EMoment::Wound || Moment == EMoment::Dragged || Moment == EMoment::Eaten
			|| Moment == EMoment::Cursed;
	}

	/** One that is shown, and since which frame. */
	struct FShown
	{
		TWeakObjectPtr<ACataclysmModelLook> Look;
		uint64 InFrame = 0;
	};
	TArray<FShown>& ShownOf(const FCataclysmVoidLook& Row)
	{
		static TMap<const FCataclysmVoidLook*, TArray<FShown>> All;
		return All.FindOrAdd(&Row);
	}

	/** As for an effect: with twelve of one row on enemies the oldest closes, and none more comes when all twelve are of this frame. */
	bool MakeRoomFor(const FCataclysmVoidLook& Row)
	{
		TArray<FShown>& Now = ShownOf(Row);
		Now.RemoveAll([](const FShown& One) { return !One.Look.IsValid() || One.Look->IsEnding(); });
		TArray<uint64> Began;
		for (const FShown& One : Now)
		{
			Began.Add(One.InFrame);
		}
		const int32 Ends = FCataclysmSkillVisuals::HowManyToEnd(Began, ACataclysmModelLook::MostEnemies, GFrameCounter);
		for (int32 Index = 0; Index < Ends; ++Index)
		{
			Now[Index].Look->Close();
		}
		Now.RemoveAt(0, FMath::Max(0, Ends));
		return Ends != INDEX_NONE;
	}

	/** Shows everything one row says, and answers the first of it. The others belong to the first, so that they end with it. */
	ACataclysmModelLook* ShowOne(const FCataclysmVoidLook& Row, const FCataclysmVoidScene& Scene)
	{
		const bool bCounts = IsOnAnEnemy(Row.Moment);
		if (bCounts && !MakeRoomFor(Row))
		{
			return nullptr;
		}
		TArray<FCataclysmVoidPart> Parts;
		Row.Compose(Scene, Parts);
		ACataclysmModelLook* First = nullptr;
		for (const FCataclysmVoidPart& Part : Parts)
		{
			ACataclysmModelLook* Made = FCataclysmVoidForms::Show(Scene.User, Part.Asks, Part.Holds);
			if (!Made)
			{
				continue;
			}
			Made->Tags.Add(Mine);
			if (First)
			{
				Made->SetOwner(First);
			}
			else
			{
				First = Made;
			}
		}
		if (bCounts && First)
		{
			ShownOf(Row).Add({First, GFrameCounter});
		}
		return First;
	}

	/** WHAT A MOUTH HAS SWALLOWED IS GONE, and does not play its death to the end beside it: so long after the moment `Eaten` the teeth meet
	 *  (`CataclysmSkillVisualsVoid.cpp` gives the mouths their times). */
	struct FSwallows
	{
		const TCHAR* SkillRow;
		float AfterSeconds;
	};
	constexpr FSwallows Swallows[] = {{TEXT("Void_Fist_Support"), 0.14f}, {TEXT("Void_Fist_Ultimate"), 0.14f}, {TEXT("Void_All_Aura"), 0.34f}};

	void HideWhatIsSwallowed(const UWorld& World, FName SkillRow, const AActor* Body)
	{
		const FSwallows* Its = Algo::FindByPredicate(Swallows, [SkillRow](const FSwallows& One) { return SkillRow == FName(One.SkillRow); });
		if (!Its || !Body)
		{
			return;
		}
		FTimerHandle Shut;
		World.GetTimerManager().SetTimer(Shut, FTimerDelegate::CreateLambda([Whom = TWeakObjectPtr<AActor>(const_cast<AActor*>(Body))]
		{
			// A LIVING BOSS IS ONLY BITTEN by the aura.
			if (AActor* Eaten = Whom.Get(); Eaten && UCataclysmSkillEffects::IsDead(Eaten))
			{
				Eaten->SetActorHiddenInGame(true);
			}
		}), Its->AfterSeconds, /*bLoop=*/false);
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		if (Moment == EMoment::Eaten && Algo::AnyOf(Swallows, [SkillRow](const FSwallows& One) { return SkillRow == FName(One.SkillRow); }))
		{
			return true;
		}
		const bool bSlime = FCataclysmVoidSlime::Rows().ContainsByPredicate([&](const FCataclysmVoidSlimeRow& Row)
		{ return SkillRow == FName(Row.SkillRow) && (!Moment.IsSet() || *Moment == Row.Moment); });
		return bSlime || FCataclysmVoidLooks::Rows().ContainsByPredicate([&](const FCataclysmVoidLook& Row)
		{ return SkillRow == FName(Row.SkillRow) && (!Moment.IsSet() || *Moment == Row.Moment); });
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		TArray<ECataclysmVoidForm> Forms;
		for (const FCataclysmVoidLook& Row : FCataclysmVoidLooks::Rows())
		{
			if (SkillRow == FName(Row.SkillRow))
			{
				Forms.AddUnique(Row.Form);
				Forms.AddUnique(Row.AndForm);
			}
		}
		TArray<FString> Files = FCataclysmVoidForms::FilesOf(Forms);
		if (FCataclysmVoidSlime::Rows().ContainsByPredicate([SkillRow](const FCataclysmVoidSlimeRow& Row) { return SkillRow == FName(Row.SkillRow); }))
		{
			Files.Add(FCataclysmVoidSlime::Material);
		}
		return Files;
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		const UWorld* World = User.GetWorld();
		if (!Place.bFromADevice)
		{
			FCataclysmVoidSlime::Cover(User, SkillRow, Moment, Place.bMirrored);
		}
		if (World && Moment == EMoment::Eaten)
		{
			HideWhatIsSwallowed(*World, SkillRow, Place.Body);
		}
		for (const FCataclysmVoidLook& Row : FCataclysmVoidLooks::Rows())
		{
			if (World && Row.Moment == Moment && SkillRow == FName(Row.SkillRow))
			{
				ShowOne(Row, {User, *World, Place});
			}
		}
		// AND THE EYE ON A TRAP OR A GADGET, whichever of these skills it casts. The game asks a device for its own look only for a skill that
		// draws nothing on the way.
		const FName Device = FCataclysmSkillVisuals::ForType(FCataclysmSkillVisuals::Device, FName(TEXT("Void")));
		if (Place.bFromADevice && Moment == EMoment::Way && SkillRow != Device)
		{
			Play(User, Device, EMoment::DeviceStrikes, FName(TEXT("Void")), Place);
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		UWorld* World = User.GetWorld();
		// ONE ROW FOR EACH MOMENT THAT LASTS, because one actor is answered.
		const FCataclysmVoidLook* Row = FCataclysmVoidLooks::Rows().FindByPredicate(
			[&](const FCataclysmVoidLook& One) { return One.Moment == Moment && SkillRow == FName(One.SkillRow); });
		if (!World || !Row)
		{
			return nullptr;
		}
		if (Row->AgainEverySeconds <= 0.0f)
		{
			ACataclysmModelLook* Made = ShowOne(*Row, {User, *World, Place, On});
			if (Made && !Place.bFromADevice && FCataclysmVoidSlime::Cover(User, SkillRow, Moment, Place.bMirrored))
			{
				Made->WhenItEnds([Whose = TWeakObjectPtr<const AActor>(&User), SkillRow]
				{
					if (const AActor* Its = Whose.Get())
					{
						FCataclysmVoidSlime::Uncover(*Its, SkillRow);
					}
				});
			}
			return Made;
		}
		ACataclysmModelRing* Ring = ACataclysmModelRing::Begin(*World, On, Place.At, Row->AgainEverySeconds,
			[Row, Place, Whose = TWeakObjectPtr<const AActor>(&User)](const FVector& At)
		{
			const AActor* Its = Whose.Get();
			if (const UWorld* Where = Its ? Its->GetWorld() : nullptr)
			{
				// THE BODY OF THE FIRST MOMENT MAY BE GONE, and nothing of a ring is on one.
				FCataclysmVisualPlace Now = Place;
				Now.Body = nullptr;
				Now.At = Now.Toward = At;
				ShowOne(*Row, {*Its, *Where, Now});
			}
		});
		if (Ring)
		{
			Ring->Tags.Add(Mine);
		}
		return Ring;
	}

	bool End(AActor& Shown)
	{
		if (!Shown.ActorHasTag(Mine))
		{
			return false;
		}
		if (ACataclysmModelRing* Ring = Cast<ACataclysmModelRing>(&Shown))
		{
			Ring->End();
		}
		else if (ACataclysmModelLook* First = Cast<ACataclysmModelLook>(&Shown))
		{
			First->Close();
			for (AActor* Other : First->Children)
			{
				if (ACataclysmModelLook* Its = Cast<ACataclysmModelLook>(Other))
				{
					Its->Close();
				}
			}
		}
		return true;
	}
}

const FCataclysmOtherLook FCataclysmVoidLooks::Look = {&CataclysmVoidLooksFile::Has, &CataclysmVoidLooksFile::FilesOf, &CataclysmVoidLooksFile::Play,
													   &CataclysmVoidLooksFile::Begin, &CataclysmVoidLooksFile::End};

TConstArrayView<FCataclysmVoidLook> FCataclysmVoidLooks::Rows()
{
	return CataclysmSkillVisualRows::VoidForms();
}
