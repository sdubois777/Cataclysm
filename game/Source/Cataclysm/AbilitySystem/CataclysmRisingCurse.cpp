// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmRisingCurse.h"

#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmKillFervour.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Cataclysm.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace CataclysmRisingCurseFile
{
	/** ITS ARRIVAL AND WHAT IT WEARS WHILE IT STANDS, as `UCataclysmSkillTemplate::DrawWhatRose` shows what a summon raised. Nobody pressed for it. */
	void ShowWhatRose(AActor& Curser, ACataclysmMinion& Rose, const FCataclysmRiseFigures& Figures)
	{
		// A WISP IS DRESSED BY `FCataclysmDeathLooks::DressARisen`, wherever it comes from, and not twice.
		if (Figures.LooksAs.IsNone() || !FCataclysmSkillVisuals::HasOwn(Figures.LooksAs)
			|| Figures.Kind.Equals(TEXT("Wisp"), ESearchCase::IgnoreCase))
		{
			return;
		}
		const bool bOutOfTheFloor = ACataclysmGroundLook::OpenUnderWhatRises(Curser, Figures.LooksAs, Rose, Figures.DrawnAs) != nullptr;
		FCataclysmVisualPlace Place;
		Place.At = Rose.GetActorLocation();
		Place.Toward = bOutOfTheFloor ? Place.At + Rose.GetActorRightVector() * 100.0 : Place.At;
		Place.RadiusCm = Figures.RadiusCm;
		Place.Body = &Rose;
		Place.bByItself = true;
		FCataclysmSkillVisuals::Play(&Curser, Figures.LooksAs, ECataclysmVisualMoment::Rises, Figures.DrawnAs, Place);
		// NOBODY ENDS IT: it goes with the body it is on.
		FCataclysmSkillVisuals::BeginLasting(&Rose, Figures.LooksAs, Figures.DrawnAs, ECataclysmVisualMoment::Stands, nullptr, NAME_None,
											 FVector::ZeroVector, Figures.RadiusCm);
	}
}

UCataclysmRisingCurse* UCataclysmRisingCurse::MarkOn(AActor* Target, AActor* Curser, const FString& RisesAs,
													 const FString& DamageType, const TArray<FGameplayTag>& Laid,
													 int32 BanksUpTo)
{
	if (!IsValid(Target) || !IsValid(Curser) || RisesAs.IsEmpty())
	{
		return nullptr;
	}

	// THE ROW THAT RAISES THE KIND, READ NOW, while the curse is laid, so the death needs no table. The generator refuses
	// a `RisesAs` no row raises, so missing here means the table was edited outside it, and is said out loud.
	FCataclysmWeaponSkill Row;
	if (!FindTheRowThatRaises(DamageType, RisesAs, Row))
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("'%s' was cursed to rise as a %s, and no %s Summon row raises a %s with a Duration, so nothing will rise "
				 "from it."),
			*GetNameSafe(Target), *RisesAs, *DamageType, *RisesAs);
		return nullptr;
	}

	// REFRESHED RATHER THAN ADDED TO, the one-stack rule `UCataclysmCurseSpread::MarkOn` follows.
	UCataclysmRisingCurse* Mark = Target->FindComponentByClass<UCataclysmRisingCurse>();
	if (!Mark)
	{
		Mark = NewObject<UCataclysmRisingCurse>(Target);
		if (!Mark)
		{
			return nullptr;
		}
		Mark->RegisterComponent();
	}

	Mark->Caster = Curser;
	Mark->Kind = RisesAs;
	Mark->FromRow = Row.Name;
	Mark->LifetimeSeconds = Row.Params.Duration;
	Mark->StatedReserve = Row.Params.FervourReserve;
	Mark->RowTags = Row.Tags;
	Mark->RadiusCm = Row.Params.RadiusCm;
	Mark->bTaunts = Row.Params.bTaunts;
	Mark->bBurns = Row.Params.bBurns;
	Mark->Curses = Laid;
	Mark->BanksUpTo = FMath::Max(0, BanksUpTo);
	return Mark;
}

FCataclysmRiseFigures UCataclysmRisingCurse::Figures() const
{
	FCataclysmRiseFigures Out;
	Out.Kind = Kind;
	Out.FromRow = FromRow;
	Out.LifetimeSeconds = LifetimeSeconds;
	Out.StatedReserve = StatedReserve;
	Out.RowTags = RowTags;
	Out.RadiusCm = RadiusCm;
	Out.bTaunts = bTaunts;
	Out.bBurns = bBurns;
	Out.LooksAs = LooksAs;
	Out.DrawnAs = DrawnAs;
	return Out;
}

bool UCataclysmRisingCurse::FindTheRowThatRaises(const FString& DamageType, const FString& RisesAs,
												 FCataclysmWeaponSkill& OutRow)
{
	for (const FCataclysmWeaponSkill& Skill :
		 UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), DamageType))
	{
		if (Skill.Shape != ECataclysmSkillShape::Summon || Skill.Params.bPossess || Skill.Params.Duration <= 0.0f)
		{
			continue;
		}
		for (const FCataclysmMinionSpawn& Spawn : Skill.Params.Minions)
		{
			if (Spawn.Type.Equals(RisesAs, ESearchCase::IgnoreCase))
			{
				OutRow = Skill;
				return true;
			}
		}
	}
	return false;
}

ACataclysmMinion* UCataclysmRisingCurse::RiseFromDying(AActor* Dying)
{
	if (!IsValid(Dying))
	{
		return nullptr;
	}

	const UCataclysmRisingCurse* Mark = Dying->FindComponentByClass<UCataclysmRisingCurse>();
	if (!Mark || Mark->Kind.IsEmpty() || Mark->LifetimeSeconds <= 0.0f)
	{
		// The ordinary case: every creature no rising curse was laid on.
		return nullptr;
	}

	// ITS CURSER, STILL HERE AND ALIVE: a minion fights for somebody.
	AActor* Curser = Mark->Caster.Get();
	if (!IsValid(Curser) || UCataclysmSkillEffects::IsDead(Curser))
	{
		return nullptr;
	}

	// "ANY THAT DIES WHILE IT RATTLES": a curse that ran out or was cleansed raises nothing.
	if (!UCataclysmKillFervour::CarriesACurseLaidBy(Dying, Mark->Curses, Curser))
	{
		return nullptr;
	}

	// HELD RATHER THAN LET LOOSE, when the mark says so (DTH-WND-P-7): into the curser's wisp bank, up to its most, the
	// rest lost. Nothing rises now; the next use of the skill releases what is held. See `UCataclysmWispBank`.
	if (Mark->BanksUpTo > 0)
	{
		UCataclysmWispBank* Bank = UCataclysmWispBank::On(Curser);
		const bool bHeld = Bank && Bank->Hold(Mark->Figures(), Mark->BanksUpTo);
		UE_LOG(LogCataclysm, Display, TEXT("%s died under a rising curse and its %s was %s by %s (%d held)."),
			   *GetNameSafe(Dying), *Mark->Kind, bHeld ? TEXT("held") : TEXT("lost, the bank being full,"),
			   *GetNameSafe(Curser), Bank ? Bank->Held() : 0);
		return nullptr;
	}

	return RaiseAt(Curser, Dying->GetActorLocation(), Mark->Figures(), *FString::Printf(
		TEXT("%s died under a rising curse"), *GetNameSafe(Dying)));
}

ACataclysmMinion* UCataclysmRisingCurse::RaiseAt(AActor* Curser, const FVector& At, const FCataclysmRiseFigures& Figures,
												 const TCHAR* Why)
{
	if (!IsValid(Curser) || Figures.Kind.IsEmpty() || Figures.LifetimeSeconds <= 0.0f)
	{
		return nullptr;
	}

	// THE POOL MUST HOLD ITS RESERVE, the row's, after Crowned, as a risen imp's must. When it cannot, nothing rises
	// and nothing is destroyed. Issue #2787.
	const float Reserve = UCataclysmCommand::ReserveFor(Curser, Figures.StatedReserve, Figures.RowTags);
	if (!UCataclysmCommand::HasRoomToReserve(Curser, Reserve))
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("%s, and its curser's pool has no room for a %s reserving %.0f Fervour, so nothing rose."), Why,
			*Figures.Kind, Reserve);
		return nullptr;
	}

	// HERE, FOR THE ROW'S SECONDS FROM NOW. The lifetime is the row's own, as a risen imp's is Summon Imp's, AS THE
	// CURSER'S ROWS CHANGE IT WHEN IT RISES (issue #3098), as its reserve above is asked then.
	const float Lasts = UCataclysmShapeParamRows::SummonDurationFor(Figures.LifetimeSeconds, Figures.RowTags, Curser);
	ACataclysmMinion* Risen = ACataclysmMinion::Spawn(Curser, At, Lasts, Figures.bBurns, Figures.Kind);
	if (!Risen)
	{
		return nullptr;
	}

	// WHAT ITS EXPLOSION REACHES, THE "RISEN" LABEL, ITS RESERVE, AND ITS TAUNT, each as the row's own raise has them:
	// "turns the enemies around it on itself", C3, once a second from the moment it rises.
	Risen->RecordExplosionRadius(Figures.RadiusCm);
	Risen->HasRisen();
	FCataclysmDeathLooks::DressARisen(*Curser, *Risen, Figures.Kind);
	UCataclysmCommand::HoldReserve(Curser, Risen, Reserve);
	if (Figures.bTaunts)
	{
		Risen->BeginTaunting(Figures.RadiusCm, ACataclysmMinion::RowTauntEverySeconds);
	}

	UE_LOG(LogCataclysm, Display, TEXT("%s and rose as %s's %s for %s, lasting %.1f s and reserving %.0f Fervour."), Why,
		   *Figures.FromRow, *Figures.Kind, *GetNameSafe(Curser), Lasts, Reserve);
	CataclysmRisingCurseFile::ShowWhatRose(*Curser, *Risen, Figures);
	return Risen;
}

UCataclysmWispBank* UCataclysmWispBank::On(AActor* Curser)
{
	if (!IsValid(Curser))
	{
		return nullptr;
	}
	UCataclysmWispBank* Bank = Curser->FindComponentByClass<UCataclysmWispBank>();
	if (!Bank)
	{
		Bank = NewObject<UCataclysmWispBank>(Curser);
		if (!Bank)
		{
			return nullptr;
		}
		Bank->RegisterComponent();
	}
	return Bank;
}

UCataclysmWispBank* UCataclysmWispBank::Find(const AActor* Curser)
{
	return IsValid(Curser) ? Curser->FindComponentByClass<UCataclysmWispBank>() : nullptr;
}

int32 UCataclysmWispBank::HeldBy(const AActor* Curser)
{
	const UCataclysmWispBank* Bank = Find(Curser);
	return Bank ? Bank->Held() : 0;
}

void UCataclysmWispBank::EmptyOn(AActor* Curser)
{
	if (UCataclysmWispBank* Bank = Find(Curser))
	{
		Bank->Banked.Reset();
		FCataclysmDeathLooks::ShowHeldWisps(*Curser, 0);
	}
}

bool UCataclysmWispBank::Hold(const FCataclysmRiseFigures& Figures, int32 Most)
{
	if (Banked.Num() >= Most)
	{
		return false;
	}
	Banked.Add(Figures);
	if (AActor* Curser = GetOwner())
	{
		FCataclysmDeathLooks::ShowHeldWisps(*Curser, Banked.Num());
	}
	return true;
}

TArray<ACataclysmMinion*> UCataclysmWispBank::ReleaseAt(const FVector& Point)
{
	TArray<ACataclysmMinion*> Rose;
	AActor* Curser = GetOwner();
	// EMPTIED FIRST, so nothing a rise sets off can find the same wisps still held.
	const TArray<FCataclysmRiseFigures> Releasing = MoveTemp(Banked);
	Banked.Reset();
	const int32 Count = Releasing.Num();
	if (Curser)
	{
		FCataclysmDeathLooks::ShowHeldWisps(*Curser, 0);
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Yaw = 360.0f * static_cast<float>(Index) / static_cast<float>(Count);
		const FVector At = Count > 1 ? Point + FRotator(0.0f, Yaw, 0.0f).Vector() * SpreadCm : Point;
		if (ACataclysmMinion* Risen = UCataclysmRisingCurse::RaiseAt(Curser, At, Releasing[Index],
																	  TEXT("A held wisp was released")))
		{
			FCataclysmDeathLooks::ShowAHeldWispFly(*Curser, Risen->GetActorLocation());
			Rose.Add(Risen);
		}
	}
	return Rose;
}
