// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarWorn.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace CataclysmWarWornFile
{
	using ESign = ECataclysmWarSign;
	using FLooks = TArray<TWeakObjectPtr<ACataclysmModelLook>>;

	constexpr float AskEverySeconds = 0.2f;
	/** An aura is seen on an enemy before its first pulse has laid anything: so long a sign waits for its condition. */
	constexpr double WaitsSeconds = 1.5;
	/** Long enough ago that nothing of it still moves into its place. */
	constexpr float SettledSeconds = -10.0f;

	/** The stacks War's skills place on an enemy's armour, by the key `UCataclysmSkillTemplate::ApplyStatedHitMarksTo` gives them. */
	struct FSource
	{
		const TCHAR* StackKey;
		int32 PlatesEach;
	};
	constexpr FSource Sources[] = {
		{TEXT("Rending Strike_ArmourRemoved"), FCataclysmWarWorn::PlatesOfRendingStrike},
		{TEXT("Bladestorm_ArmourRemoved"), FCataclysmWarWorn::PlatesOfOneBladestormBlow},
		// WORLDBREAKER HAS NONE: it takes all the armor there is, and every plate drops off at once.
		{TEXT("Earthquake_ArmourRemoved"), FCataclysmWarWorn::PlatesOfEarthquake},
		{TEXT("Catapult Stone_ArmourRemoved"), FCataclysmWarWorn::PlatesOfCatapultStone},
		{TEXT("Annihilator_ArmourRemoved"), FCataclysmWarWorn::PlatesOfOneAnnihilatorTurn},
	};
	/** CLEAVING BLOW IS NOT AMONG THEM: its one plate is a sign of its own. */
	constexpr const TCHAR* TornHalfOff = TEXT("Cleaving Blow_ArmourRemoved");

	/** Plates that came together: from the first number to before the last. */
	struct FPlates
	{
		int32 From = 0;
		int32 To = 0;
		FLooks Looks;
	};

	/** A sign with one condition: how strong it was asked for, and how strong it is seen. */
	struct FSign
	{
		int32 Asked = 0;
		int32 Seen = 0;
		double AskedAt = 0.0;
		TOptional<FVector> From;
		FLooks Looks;
	};

	struct FWearer
	{
		TArray<FPlates> Plates;
		int32 PlatesSeen = 0;
		double PlatesAskedAt = 0.0;
		FSign Clods;
		FSign Cut;
		FSign Sword;
		FSign Torn;
		double SwordUntil = 0.0;
		/** One number for all its plates, so that a piece that is drawn anew sways on as it did. */
		float Own = 0.0f;
		FTimerHandle Asking;
	};

	TMap<TWeakObjectPtr<const AActor>, FWearer>& All()
	{
		static TMap<TWeakObjectPtr<const AActor>, FWearer> Now;
		return Now;
	}

	void CloseAll(FLooks& Looks)
	{
		for (const TWeakObjectPtr<ACataclysmModelLook>& One : Looks)
		{
			if (One.IsValid())
			{
				One->Close();
			}
		}
		Looks.Reset();
	}

	FLooks ShowIt(const AActor& Enemy, const FCataclysmWarSignAsk& Ask)
	{
		FLooks Looks;
		for (ACataclysmModelLook* const One : FCataclysmWarSigns::Show(Enemy, Enemy, Ask))
		{
			Looks.Add(One);
		}
		return Looks;
	}

	FLooks ShowPlates(const AActor& Enemy, float Own, int32 From, int32 To, bool bSettled)
	{
		FCataclysmWarSignAsk Ask;
		Ask.Sign = ESign::Plates;
		Ask.Had = From;
		Ask.Steps = To;
		Ask.LateSeconds = bSettled ? SettledSeconds : 0.0f;
		Ask.Own = Own;
		return ShowIt(Enemy, Ask);
	}

	void SetPlates(const AActor& Enemy, FWearer& Its, int32 Said)
	{
		if (Said > Its.PlatesSeen)
		{
			// ONLY WHAT IS NEW TEARS LOOSE. With no file here yet it is tried again at the next look.
			if (FLooks New = ShowPlates(Enemy, Its.Own, Its.PlatesSeen, Said, /*bSettled=*/false); !New.IsEmpty())
			{
				Its.Plates.Add({Its.PlatesSeen, Said, MoveTemp(New)});
				Its.PlatesSeen = Said;
			}
			return;
		}
		// THE LAST THAT CAME FALL FIRST. Of those that came together some may stay: then they are drawn anew in two parts, both at rest, and one falls.
		while (!Its.Plates.IsEmpty() && Its.Plates.Last().To > Said)
		{
			FPlates Last = Its.Plates.Pop();
			if (Last.From >= Said)
			{
				CloseAll(Last.Looks);
				continue;
			}
			for (const TWeakObjectPtr<ACataclysmModelLook>& One : Last.Looks)
			{
				if (One.IsValid())
				{
					One->Destroy();
				}
			}
			FLooks Falls = ShowPlates(Enemy, Its.Own, Said, Last.To, /*bSettled=*/true);
			CloseAll(Falls);
			Its.Plates.Add({Last.From, Said, ShowPlates(Enemy, Its.Own, Last.From, Said, /*bSettled=*/true)});
			break;
		}
		Its.PlatesSeen = Said;
	}

	/** As strong as it was asked for while its condition holds, and off with it. */
	void SetSign(const AActor& Enemy, FSign& Its, ESign Sign, bool bHolds, double Now)
	{
		if (!bHolds)
		{
			if (Its.Seen > 0 || Now - Its.AskedAt > WaitsSeconds)
			{
				Its.Asked = 0;
			}
			Its.Seen = 0;
			CloseAll(Its.Looks);
			return;
		}
		if (Its.Asked <= Its.Seen)
		{
			return;
		}
		FCataclysmWarSignAsk Ask;
		Ask.Sign = Sign;
		Ask.Steps = Its.Asked;
		Ask.From = Its.From;
		// CLAY GOES ON from where it reaches already; a deeper cut takes the place of the one before.
		Ask.Had = Sign == ESign::Earth ? Its.Seen : 0;
		FLooks New = ShowIt(Enemy, Ask);
		if (New.IsEmpty())
		{
			return;
		}
		if (Sign != ESign::Earth)
		{
			CloseAll(Its.Looks);
		}
		Its.Looks.Append(New);
		Its.Seen = Its.Asked;
	}

	bool IsSlowed(const AActor& Enemy, const UCataclysmAbilitySystemComponent& Its)
	{
		const ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(&Enemy);
		return UCataclysmSkillEffects::HasTag(&Enemy, UCataclysmDebuffs::CrippleTag())
			|| Its.AuraSharePercentNow(ECataclysmAuraShareKind::MovementReduced) > 0.0f || (Creature && Creature->GroundDownPercentNow() > 0.0f);
	}

	/** Whether anything is left to look at. */
	bool Step(const AActor& Enemy, FWearer& Its)
	{
		const UWorld* const World = Enemy.GetWorld();
		const UCataclysmAbilitySystemComponent* const Theirs = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(&Enemy));
		if (!World || !Theirs || UCataclysmSkillEffects::IsDead(&Enemy))
		{
			SetPlates(Enemy, Its, 0);
			for (FSign* const Each : {&Its.Clods, &Its.Cut, &Its.Sword, &Its.Torn})
			{
				CloseAll(Each->Looks);
			}
			return false;
		}
		const double Now = World->GetTimeSeconds();
		SetPlates(Enemy, Its, FCataclysmWarWorn::PlatesSaid(Enemy));
		SetSign(Enemy, Its.Clods, ESign::Earth, IsSlowed(Enemy, *Theirs), Now);
		SetSign(Enemy, Its.Cut, ESign::OpenCut, UCataclysmSkillEffects::HasTag(&Enemy, UCataclysmDebuffs::BleedTag()), Now);
		SetSign(Enemy, Its.Sword, ESign::StuckSword,
				Now < Its.SwordUntil && UCataclysmSkillEffects::HasTag(&Enemy, UCataclysmDebuffs::CrippleTag()), Now);
		SetSign(Enemy, Its.Torn, ESign::OnePlate, Theirs->PlacedStacksNow(FName(TornHalfOff)) > 0 && Theirs->ArmourRemovedPercentNow() < 100.0f, Now);
		// WITH NO ARMOR LEFT NOTHING HANGS, and some may be back before the last of it has run out.
		return Its.PlatesSeen > 0 || Theirs->ArmourRemovedPercentNow() > 0.0f || Now - Its.PlatesAskedAt <= WaitsSeconds || Its.Clods.Asked > 0
			|| Its.Cut.Asked > 0 || Its.Sword.Asked > 0 || Its.Torn.Asked > 0;
	}
}

bool FCataclysmWarWorn::Follows(ECataclysmWarSign Sign)
{
	return Sign == ECataclysmWarSign::Plates || Sign == ECataclysmWarSign::Earth || Sign == ECataclysmWarSign::OpenCut || Sign == ECataclysmWarSign::StuckSword
		|| Sign == ECataclysmWarSign::OnePlate;
}

int32 FCataclysmWarWorn::PlatesSaid(const AActor& Enemy)
{
	using namespace CataclysmWarWornFile;
	const UCataclysmAbilitySystemComponent* const Its = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(&Enemy));
	if (!Its || Its->ArmourRemovedPercentNow() >= 100.0f)
	{
		return 0;
	}
	int32 Said = Its->AuraSharePercentNow(ECataclysmAuraShareKind::ArmourRemoved) > 0.0f ? PlatesOfTheAura : 0;
	for (const FSource& Source : Sources)
	{
		Said += Source.PlatesEach * Its->PlacedStacksNow(FName(Source.StackKey));
	}
	return FMath::Min(Said, MostPlates);
}

void FCataclysmWarWorn::PutOn(AActor& Enemy, const FCataclysmWarSignAsk& Ask, float Seconds)
{
	using namespace CataclysmWarWornFile;
	UWorld* const World = Enemy.GetWorld();
	if (!World || !Follows(Ask.Sign) || UCataclysmSkillEffects::IsDead(&Enemy))
	{
		return;
	}
	for (auto It = All().CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	FWearer& Its = All().FindOrAdd(&Enemy);
	const double Now = World->GetTimeSeconds();
	if (!Its.Asking.IsValid())
	{
		Its.Own = FMath::FRand();
		World->GetTimerManager().SetTimer(Its.Asking, FTimerDelegate::CreateWeakLambda(&Enemy, [&Enemy]() { Refresh(Enemy); }), AskEverySeconds, /*bLoop=*/true);
	}
	if (Ask.Sign == ESign::Plates)
	{
		Its.PlatesAskedAt = Now;
	}
	else
	{
		FSign& Sign = Ask.Sign == ESign::Earth ? Its.Clods : Ask.Sign == ESign::OpenCut ? Its.Cut
			: Ask.Sign == ESign::OnePlate ? Its.Torn : Its.Sword;
		if (Ask.Sign == ESign::StuckSword)
		{
			// A SECOND SWORD STICKS where the first fell out.
			CloseAll(Sign.Looks);
			Sign.Seen = 0;
			Its.SwordUntil = Now + (Seconds > 0.0f ? Seconds : SwordSeconds);
		}
		if (Ask.Steps > Sign.Asked)
		{
			Sign.From = Ask.From;
		}
		Sign.Asked = FMath::Max(Sign.Asked, Ask.Steps);
		Sign.AskedAt = Now;
	}
	Refresh(Enemy);
}

void FCataclysmWarWorn::Refresh(AActor& Enemy)
{
	using namespace CataclysmWarWornFile;
	FWearer* const Its = All().Find(&Enemy);
	if (Its && !Step(Enemy, *Its))
	{
		// A COPY OF THE HANDLE, AND NOTHING AFTER IT: clearing the timer may destroy the function this is called from.
		FTimerHandle Mine = Its->Asking;
		UWorld* const World = Enemy.GetWorld();
		All().Remove(&Enemy);
		if (World)
		{
			World->GetTimerManager().ClearTimer(Mine);
		}
	}
}

FCataclysmWarWorn::FHangs FCataclysmWarWorn::On(const AActor& Enemy)
{
	FHangs Now;
	if (const CataclysmWarWornFile::FWearer* const Its = CataclysmWarWornFile::All().Find(&Enemy))
	{
		Now.Plates = Its->PlatesSeen;
		Now.Clods = Its->Clods.Seen;
		Now.Cut = Its->Cut.Seen;
		Now.bSword = Its->Sword.Seen > 0;
		Now.bOnePlate = Its->Torn.Seen > 0;
	}
	return Now;
}
