// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathLooks.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

ACataclysmDeathShown* ACataclysmDeathShown::Begin(UWorld& World, USceneComponent* On, const FVector& At)
{
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.ObjectFlags |= RF_Transient;
	ACataclysmDeathShown* Made = World.SpawnActor<ACataclysmDeathShown>(StaticClass(), FTransform(At), Parameters);
	if (Made && On)
	{
		constexpr float AskEverySeconds = 0.25f;
		Made->HangsOn = On;
		Made->GetWorldTimerManager().SetTimer(Made->Asking, Made, &ACataclysmDeathShown::AskWhatItIsOn, AskEverySeconds, /*bLoop=*/true);
	}
	return Made;
}

void ACataclysmDeathShown::Add(ACataclysmModelLook* Sign)
{
	if (Sign)
	{
		Looks.Add(Sign);
	}
}

void ACataclysmDeathShown::Add(const TArray<ACataclysmModelLook*>& Signs)
{
	for (ACataclysmModelLook* One : Signs)
	{
		Add(One);
	}
}

void ACataclysmDeathShown::AtTheEnd(TFunction<void()> Do)
{
	Ends.Add(MoveTemp(Do));
}

void ACataclysmDeathShown::Every(float Seconds, TFunction<void(ACataclysmDeathShown&)> Do)
{
	FTimerHandle Again;
	const TSharedRef<TFunction<void(ACataclysmDeathShown&)>> Does = MakeShared<TFunction<void(ACataclysmDeathShown&)>>(MoveTemp(Do));
	GetWorldTimerManager().SetTimer(Again, FTimerDelegate::CreateWeakLambda(this, [this, Does]
	{
		if (!bEnding)
		{
			// HELD WHILE IT RUNS: what it does may end this look, which clears the timer and destroys this function.
			const TSharedRef<TFunction<void(ACataclysmDeathShown&)>> Mine = Does;
			(*Mine)(*this);
		}
	}), Seconds, /*bLoop=*/true);
}

void ACataclysmDeathShown::End()
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Looks)
	{
		if (One.IsValid())
		{
			One->Close();
		}
	}
	for (const TFunction<void()>& Do : Ends)
	{
		Do();
	}
	Ends.Reset();
	GetWorldTimerManager().ClearAllTimersForObject(this);
	SetLifeSpan(0.5f);
}

void ACataclysmDeathShown::EndAfter(float Seconds)
{
	GetWorldTimerManager().SetTimer(EndsByItself, this, &ACataclysmDeathShown::End, FMath::Max(Seconds, 0.01f), /*bLoop=*/false);
}

void ACataclysmDeathShown::EndPlay(const EEndPlayReason::Type Reason)
{
	// ONLY WHEN IT ALONE GOES: with the whole world everything it holds goes as well.
	if (Reason == EEndPlayReason::Destroyed)
	{
		End();
	}
	Super::EndPlay(Reason);
}

void ACataclysmDeathShown::AskWhatItIsOn()
{
	if (!HangsOn.IsValid() || !IsValid(HangsOn->GetOwner()))
	{
		End();
	}
}

namespace CataclysmDeathLooksFile
{
	using EMoment = ECataclysmVisualMoment;

	/** Whether it is on an enemy, of which one use may reach forty. */
	bool IsOnAnEnemy(EMoment Moment)
	{
		return Moment == EMoment::Hit || Moment == EMoment::Wound || Moment == EMoment::Cursed || Moment == EMoment::Dragged || Moment == EMoment::Eaten
			|| Moment == EMoment::Nailed;
	}

	/** One that is shown, and since which frame. */
	struct FNow
	{
		TWeakObjectPtr<ACataclysmDeathShown> Shown;
		uint64 InFrame = 0;
	};
	TArray<FNow>& NowOf(const FCataclysmDeathLook& Row)
	{
		static TMap<const FCataclysmDeathLook*, TArray<FNow>> All;
		return All.FindOrAdd(&Row);
	}

	/** As for an effect: with twelve of one row on enemies, or as many as it states, the oldest ends, and none more comes when all are of this frame. */
	bool MakeRoomFor(const FCataclysmDeathLook& Row)
	{
		TArray<FNow>& Now = NowOf(Row);
		Now.RemoveAll([](const FNow& One) { return !One.Shown.IsValid() || One.Shown->IsEnding(); });
		TArray<uint64> Began;
		for (const FNow& One : Now)
		{
			Began.Add(One.InFrame);
		}
		const int32 Ends = FCataclysmSkillVisuals::HowManyToEnd(Began, Row.MostAtOnce > 0 ? Row.MostAtOnce : ACataclysmModelLook::MostEnemies, GFrameCounter);
		for (int32 Index = 0; Index < Ends; ++Index)
		{
			Now[Index].Shown->End();
		}
		Now.RemoveAt(0, FMath::Max(0, Ends));
		return Ends != INDEX_NONE;
	}

	ACataclysmDeathShown* ShowOne(const FCataclysmDeathLook& Row, const AActor& User, FName SkillRow, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		UWorld* World = User.GetWorld();
		const bool bCounts = IsOnAnEnemy(Row.Moment) || Place.bFromADevice;
		if (!World || (bCounts && !MakeRoomFor(Row)))
		{
			return nullptr;
		}
		ACataclysmDeathShown* Shown = ACataclysmDeathShown::Begin(*World, On, Place.At);
		if (!Shown)
		{
			return nullptr;
		}
		Row.Compose({User, *World, SkillRow, Place, *Shown});
		if (bCounts)
		{
			NowOf(Row).Add({Shown, GFrameCounter});
		}
		return Shown;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		return FCataclysmDeathLooks::Rows().ContainsByPredicate([&](const FCataclysmDeathLook& Row)
		{ return SkillRow == FName(Row.SkillRow) && (!Moment.IsSet() || *Moment == Row.Moment); });
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		TArray<ECataclysmDeathSign> Signs;
		TArray<FString> Materials;
		for (const FCataclysmDeathLook& Row : FCataclysmDeathLooks::Rows())
		{
			if (SkillRow != FName(Row.SkillRow))
			{
				continue;
			}
			Signs.AddUnique(Row.Sign);
			Signs.AddUnique(Row.AndSign);
			for (const TCHAR* Material : {Row.Material, Row.AndMaterial})
			{
				if (Material)
				{
					Materials.AddUnique(Material);
				}
			}
		}
		TArray<FString> Files = FCataclysmDeathSigns::FilesOf(Signs);
		Files.Append(Materials);
		return Files;
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		for (const FCataclysmDeathLook& Row : FCataclysmDeathLooks::Rows())
		{
			if (Row.Moment != Moment || SkillRow != FName(Row.SkillRow))
			{
				continue;
			}
			// ON NOTHING: a body that is gone does not cut short what is seen of the blow that killed it.
			if (ACataclysmDeathShown* Shown = ShowOne(Row, User, SkillRow, Place, nullptr))
			{
				Shown->EndAfter(Row.Seconds);
			}
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		// ONE ROW FOR EACH MOMENT THAT LASTS, because one actor is answered.
		const FCataclysmDeathLook* Row = FCataclysmDeathLooks::Rows().FindByPredicate(
			[&](const FCataclysmDeathLook& One) { return One.Moment == Moment && SkillRow == FName(One.SkillRow); });
		return Row ? ShowOne(*Row, User, SkillRow, Place, On) : nullptr;
	}

	bool End(AActor& Shown)
	{
		ACataclysmDeathShown* Its = Cast<ACataclysmDeathShown>(&Shown);
		if (Its)
		{
			Its->End();
		}
		return Its != nullptr;
	}
}

const FCataclysmOtherLook FCataclysmDeathLooks::Look = {&CataclysmDeathLooksFile::Has, &CataclysmDeathLooksFile::FilesOf, &CataclysmDeathLooksFile::Play,
														&CataclysmDeathLooksFile::Begin, &CataclysmDeathLooksFile::End, /*SetStrength=*/nullptr,
														// PALL OF ENDING'S GREY FLOOR is laid anew as wide as the aura reaches by then.
														/*bBeginsAnewToResize=*/true};

void FCataclysmDeathLooks::ShowABurst(const AActor& Minion, const FString& Kind, const FVector& At, float RadiusCm)
{
	// THE NAMES OF `game/Data/MinionTypes.csv`: its rows state no damage type.
	static const TSet<FString> OurDead = {TEXT("Shade"), TEXT("Husk"), TEXT("BarrowGuard"), TEXT("BoneReaper"), TEXT("SkeletalMage"), TEXT("Wisp"), TEXT("Effigy")};
	if (OurDead.Contains(Kind))
	{
		ShowRemainsBurst(Minion, At, RadiusCm);
	}
}

void FCataclysmDeathLooks::ShowRemainsBurst(const AActor& Caster, const FVector& At, float RadiusCm)
{
	FCataclysmSkillVisuals::PlayForADevice(&Caster, ECataclysmVisualMoment::DeviceBursts, At, At, RadiusCm, 1.0f, nullptr, FName(TEXT("Death")));
}

TConstArrayView<FCataclysmDeathLook> FCataclysmDeathLooks::Rows()
{
	return CataclysmSkillVisualRows::DeathSigns();
}
