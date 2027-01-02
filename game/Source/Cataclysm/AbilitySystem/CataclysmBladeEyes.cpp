// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBladeEyes.h"

#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

namespace CataclysmBladeEyesFile
{
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;

	/** An eye's lids need a third of a second to open (`BLADE_EYE` in `tools/void_staff_texts.py`). */
	constexpr float OpensSeconds = 0.34f;
	/** And what it is drawn with is gone so long after it is told to close. */
	constexpr float ClosesSeconds = 0.45f;

	bool IsFor(FName SkillRow, const TCHAR* Row)
	{
		return SkillRow == FName(Row);
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		if (IsFor(SkillRow, FCataclysmBladeEyes::StoresRow))
		{
			return !Moment.IsSet() || *Moment == EMoment::Weapon || *Moment == EMoment::StoreBursts || *Moment == EMoment::Swallows;
		}
		return IsFor(SkillRow, FCataclysmBladeEyes::ReadyRow) && (!Moment.IsSet() || *Moment == EMoment::ReadyAgain);
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		return Has(SkillRow, {}) ? FCataclysmVoidForms::FilesOf({EForm::BladeEye, EForm::Threads}) : TArray<FString>();
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		ACataclysmBladeEyes* const Its = Has(SkillRow, Moment) ? ACataclysmBladeEyes::Of(User, SkillRow) : nullptr;
		if (!Its)
		{
			return;
		}
		if (Moment == EMoment::StoreBursts)
		{
			Its->Bursts();
		}
		else if (Moment == EMoment::Swallows)
		{
			Its->Swallows(Place.At);
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent*)
	{
		if (!Has(SkillRow, Moment) || Place.bFromADevice || Place.bFromACopy)
		{
			return nullptr;
		}
		// NO EYE OPENS HERE: a buff with a store begins with an empty one and says so right after this (`SetStrength`), while `Place.Strength` is full for every buff.
		return ACataclysmBladeEyes::Begin(User, SkillRow, Moment == EMoment::ReadyAgain ? Place.Seconds : 0.0f);
	}

	bool End(AActor& Shown)
	{
		ACataclysmBladeEyes* const Its = Cast<ACataclysmBladeEyes>(&Shown);
		if (Its)
		{
			Its->EndsSoon();
		}
		return Its != nullptr;
	}

	void SetStrength(AActor& Shown, float Strength)
	{
		if (ACataclysmBladeEyes* const Its = Cast<ACataclysmBladeEyes>(&Shown); Its && IsFor(Its->IsFor(), FCataclysmBladeEyes::StoresRow))
		{
			Its->Opens(FCataclysmBladeEyes::OpenFor(Strength));
		}
	}
}

const TCHAR* const FCataclysmBladeEyes::StoresRow = TEXT("Void_Greatsword_Support");
const TCHAR* const FCataclysmBladeEyes::ReadyRow = TEXT("Void_Greatsword_Movement");

const FCataclysmOtherLook FCataclysmBladeEyes::Look = {&CataclysmBladeEyesFile::Has, &CataclysmBladeEyesFile::FilesOf, &CataclysmBladeEyesFile::Play,
													   &CataclysmBladeEyesFile::Begin, &CataclysmBladeEyesFile::End, &CataclysmBladeEyesFile::SetStrength};

int32 FCataclysmBladeEyes::OpenFor(float Full)
{
	// A HAIR LESS, or a store that holds exactly three hits would have a fourth eye.
	return FMath::Clamp(FMath::CeilToInt32(Full * Most - 0.001f), 0, Most);
}

FCataclysmBladeEyes::FPlace FCataclysmBladeEyes::PlaceOn(const UStaticMeshComponent& Weapon, double Share, bool bOtherFlat, double TimesAsLong)
{
	const FTransform& Held = Weapon.GetComponentTransform();
	const FVector Size = Weapon.GetStaticMesh() ? Weapon.GetStaticMesh()->GetBoundingBox().GetSize() : FVector::OneVector;
	// FROM THE HAND TO THE END THAT STRIKES, as the model in it says, and out of its thinner side.
	const double Hand = Weapon.GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	const double Blade = FCataclysmSkillBodies::StrikingEndCm(Weapon);
	FPlace Place;
	Place.WideCm = static_cast<float>(FMath::Abs(Blade) * (WideShare - NarrowsBy * (Share - Along[0])));
	Place.LongCm = static_cast<float>(Place.WideCm * LongTimes * TimesAsLong);
	Place.Out = Held.TransformVectorNoScale((Size.X < Size.Y ? FVector::XAxisVector : FVector::YAxisVector) * (bOtherFlat ? -1.0 : 1.0));
	Place.Along = Held.TransformVectorNoScale(FVector::ZAxisVector * (Blade < 0.0 ? -1.0 : 1.0));
	Place.At = Held.TransformPosition(FVector(0.0, 0.0, Hand + Blade * Share)) + Place.Out * FMath::Max(TimesAsLong - 1.0, 0.0) * FurtherOutCm;
	return Place;
}

ACataclysmBladeEyes::ACataclysmBladeEyes()
{
	PrimaryActorTick.bCanEverTick = false;
}

ACataclysmBladeEyes* ACataclysmBladeEyes::Begin(const AActor& User, FName SkillRow, float Seconds)
{
	UWorld* const World = User.GetWorld();
	const ACharacter* const Body = Cast<ACharacter>(&User);
	UStaticMeshComponent* const Weapon = World && Body && !UCataclysmSkillEffects::IsDead(&User) ? FCataclysmSkillBodies::WeaponInTheHand(*Body, SkillRow) : nullptr;
	if (!Weapon || !Weapon->GetStaticMesh())
	{
		return nullptr;
	}
	// ONE FOR EACH REASON: of an earlier use nothing stays beside the new one.
	if (ACataclysmBladeEyes* const Before = Of(User, SkillRow))
	{
		Before->Destroy();
	}
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmBladeEyes* const Made = World->SpawnActor<ACataclysmBladeEyes>(Always);
	if (!Made)
	{
		return nullptr;
	}
	Made->Skill = SkillRow;
	Made->Whose = &User;
	Made->On = Weapon;
	Made->Model = Weapon->GetStaticMesh();
	if (CataclysmBladeEyesFile::IsFor(SkillRow, FCataclysmBladeEyes::ReadyRow))
	{
		Made->Open.Add(Made->Pair(FCataclysmBladeEyes::LargeAlong, FCataclysmBladeEyes::LargeTimes, /*Seconds=*/0.0f, /*LateSeconds=*/0.0f));
	}
	// TEN TIMES A SECOND: nobody sees an eye hang in the air for longer than that.
	constexpr float AskedEverySeconds = 0.1f;
	Made->GetWorldTimerManager().SetTimer(Made->Asking, Made, &ACataclysmBladeEyes::Ask, AskedEverySeconds, /*bLoop=*/true);
	if (Seconds > 0.0f)
	{
		FTimerHandle Over;
		Made->GetWorldTimerManager().SetTimer(Over, Made, &ACataclysmBladeEyes::EndsSoon, Seconds, /*bLoop=*/false);
	}
	return Made;
}

ACataclysmBladeEyes* ACataclysmBladeEyes::Of(const AActor& User, FName SkillRow)
{
	ACataclysmBladeEyes* Newest = nullptr;
	for (TActorIterator<ACataclysmBladeEyes> It(User.GetWorld()); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && It->Skill == SkillRow && It->Whose.Get() == &User)
		{
			Newest = *It;
		}
	}
	return Newest;
}

ACataclysmModelLook* ACataclysmBladeEyes::Pair(double Share, double TimesAsLong, float Seconds, float LateSeconds)
{
	const AActor* const User = Whose.Get();
	UStaticMeshComponent* const Weapon = On.Get();
	if (!User || !Weapon)
	{
		return nullptr;
	}
	TArray<FCataclysmVoidFormAsk, TInlineAllocator<2>> Asks;
	for (const bool bOther : {false, true})
	{
		const FCataclysmBladeEyes::FPlace Place = FCataclysmBladeEyes::PlaceOn(*Weapon, Share, bOther, TimesAsLong);
		FCataclysmVoidFormAsk& Eye = Asks.AddDefaulted_GetRef();
		Eye.Form = ECataclysmVoidForm::BladeEye;
		Eye.At = Place.At;
		Eye.Toward = Place.At + Place.Out * 100.0;
		Eye.LiesAlong = Place.Along;
		Eye.SizeCm = Place.WideCm;
		Eye.LengthCm = Place.LongCm;
		Eye.Bend = 0.0f;
		Eye.Seconds = Seconds;
		Eye.LateSeconds = LateSeconds;
	}
	FCataclysmModelHold Holds;
	Holds.On = Weapon;
	ACataclysmModelLook* const Made = FCataclysmVoidForms::Show(*User, Asks, Holds);
	Everything.Add(Made);
	return Made;
}

int32 ACataclysmBladeEyes::OpenNow() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Open)
	{
		Count += One.IsValid() && !One->IsEnding() ? 1 : 0;
	}
	return Count;
}

void ACataclysmBladeEyes::Opens(int32 HowMany)
{
	if (bEnding || !IsStillHeld())
	{
		return;
	}
	while (Open.Num() > FMath::Max(HowMany, 0))
	{
		if (ACataclysmModelLook* const Last = Open.Pop().Get())
		{
			Last->Close();
		}
	}
	// ONE AFTER ANOTHER, also when one heavy blow fills it at once.
	constexpr float BetweenSeconds = 0.09f;
	for (float Late = 0.0f; Open.Num() < FMath::Min(HowMany, FCataclysmBladeEyes::Most); Late += BetweenSeconds)
	{
		Open.Add(Pair(FCataclysmBladeEyes::Along[Open.Num()], 1.0, /*Seconds=*/0.0f, Late));
	}
}

void ACataclysmBladeEyes::Bursts()
{
	if (!IsStillHeld())
	{
		return;
	}
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Everything)
	{
		if (One.IsValid())
		{
			One->Destroy();
		}
	}
	Everything.Reset();
	Open.Reset();
	// WIDE OPEN WITHIN A TENTH OF A SECOND and longer than they were, for the blow falls now.
	constexpr float Seconds = 0.75f;
	constexpr double LongerBy = 1.2;
	for (const double Share : FCataclysmBladeEyes::Along)
	{
		Open.Add(Pair(Share, LongerBy, Seconds, /*LateSeconds=*/-0.2f));
	}
	bEnding = true;
	SetLifeSpan(Seconds);
}

void ACataclysmBladeEyes::Swallows(const FVector& Shot)
{
	const AActor* const User = Whose.Get();
	UStaticMeshComponent* const Weapon = On.Get();
	if (bEnding || !User || !Weapon || !IsStillHeld())
	{
		return;
	}
	// THE ONE NEAREST THE SHOT, in the flat that is turned to it. Longer than those that sit there, so that it is in front of one that is open.
	constexpr double LongerBy = 1.35;
	FCataclysmBladeEyes::FPlace Nearest;
	double Least = TNumericLimits<double>::Max();
	for (const double Share : FCataclysmBladeEyes::Along)
	{
		for (const bool bOther : {false, true})
		{
			const FCataclysmBladeEyes::FPlace Place = FCataclysmBladeEyes::PlaceOn(*Weapon, Share, bOther, LongerBy);
			if (const double Far = FVector::DistSquared(Place.At, Shot); Far < Least)
			{
				Least = Far;
				Nearest = Place;
			}
		}
	}
	FCataclysmModelHold Holds;
	Holds.On = Weapon;
	FCataclysmVoidFormAsk Eye;
	Eye.Form = ECataclysmVoidForm::BladeEye;
	Eye.At = Nearest.At;
	Eye.Toward = Nearest.At + Nearest.Out * 100.0;
	Eye.LiesAlong = Nearest.Along;
	Eye.SizeCm = Nearest.WideCm;
	Eye.LengthCm = Nearest.LongCm;
	// IT STAYS IN THE STEEL, and its iris turns to the shot: to the blade's point or to the hand.
	constexpr float LooksAside = 0.8f;
	Eye.Bend = ((Shot - Nearest.At) | Nearest.Along) < 0.0 ? -LooksAside : LooksAside;
	Eye.Seconds = 0.8f;
	Eye.LateSeconds = -0.12f;
	Everything.Add(FCataclysmVoidForms::Show(*User, MakeArrayView(&Eye, 1), Holds));
	FCataclysmVoidFormAsk Strings;
	Strings.Form = ECataclysmVoidForm::Threads;
	Strings.At = Shot;
	Strings.Toward = Nearest.At;
	Strings.SizeCm = 9.0f;
	Strings.Seconds = 0.35f;
	Everything.Add(FCataclysmVoidForms::Show(*User, MakeArrayView(&Strings, 1)));
}

void ACataclysmBladeEyes::EndsSoon()
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Everything)
	{
		if (One.IsValid())
		{
			One->Close();
		}
	}
	SetLifeSpan(CataclysmBladeEyesFile::ClosesSeconds);
}

bool ACataclysmBladeEyes::IsStillHeld() const
{
	const ACharacter* const Body = Cast<ACharacter>(Whose.Get());
	const UStaticMeshComponent* const Weapon = On.Get();
	return Body && Weapon && Model.IsValid() && !UCataclysmSkillEffects::IsDead(Body) && Weapon->GetStaticMesh() == Model.Get()
		&& FCataclysmSkillBodies::WeaponInTheHand(*Body, Skill) == Weapon;
}

void ACataclysmBladeEyes::Ask()
{
	if (!IsStillHeld())
	{
		Destroy();
	}
}

int32 ACataclysmBladeEyes::EndWithTheFloor(UWorld& World)
{
	TArray<ACataclysmBladeEyes*> Going;
	for (TActorIterator<ACataclysmBladeEyes> It(&World); It; ++It)
	{
		Going.Add(*It);
	}
	for (ACataclysmBladeEyes* const One : Going)
	{
		One->Destroy();
	}
	return Going.Num();
}

void ACataclysmBladeEyes::EndPlay(const EEndPlayReason::Type Reason)
{
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Everything)
	{
		if (One.IsValid() && Reason == EEndPlayReason::Destroyed)
		{
			One->Destroy();
		}
	}
	Everything.Reset();
	Open.Reset();
	Super::EndPlay(Reason);
}
