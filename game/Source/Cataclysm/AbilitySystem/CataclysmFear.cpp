// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmNamedTag.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmNeighbourHits.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"

FGameplayTag UCataclysmFear::FearedTag()
{
	static const FCataclysmNamedTag Named(TEXT("State.Feared"));
	return Named.Get();
}

FGameplayTag UCataclysmFear::FearImmuneTag()
{
	static const FCataclysmNamedTag Named(TEXT("State.FearImmune"));
	return Named.Get();
}

bool UCataclysmFear::ApplyFear(AActor* Instigator, AActor* Target, float Seconds,
							   const FVector& From, bool bDrawsIn, const AActor* DrawnTo)
{
	const float SecondsAsked = Seconds;
	ACataclysmCharacterBase* Character = Cast<ACataclysmCharacterBase>(Target);
	if (!Character || Seconds <= 0.0f)
	{
		return false;
	}

	// A HEALTH CEILING THE FRIGHTENING CHARACTER CAN CARRY, as for a stun and
	// asked before every other rule. Ruled 2026-10-07: "You cannot apply CC
	// effects to enemies above 50% HP", and fear asks the crowd-control
	// immunity below, so the row covers it. A refusal sets no source, tags
	// nothing, opens no window and notes no crowd control on the applier.
	if (UCataclysmSkillEffects::CrowdControlRefusedByHealthCeiling(Instigator, Target))
	{
		return false;
	}

	// CROWD-CONTROL RESISTANCE NEXT, AS FOR A STUN: it shortens the fear in
	// proportion, and at 100% or more there is nothing left to apply.
	Seconds = UCataclysmSkillEffects::HeldSecondsAfterCrowdControlResistance(Target, Seconds);
	if (Seconds <= 0.0f)
	{
		UCataclysmSkillEffects::NoteCrowdControlReceived(Instigator, Target, /*bRefused=*/true);
		return false;
	}

	// DIRGE RESONANCE'S "FEAR IMMUNITY", and any skill, node or item that names fear or all crowd control. TOLD TO THE
	// ONE IT WOULD HAVE FRIGHTENED, and asked before the window below as `ApplyStun` asks it, since the Ravager's tree
	// edit of 2026-12-21.
	if (UCataclysmSkillEffects::HasTag(Target, FearImmuneTag())
		|| UCataclysmSkillTemplate::IsImmuneTo(Target, TEXT("Fear")))
	{
		UCataclysmSkillEffects::NoteCrowdControlReceived(Instigator, Target, /*bRefused=*/true);
		return false;
	}

	// THE WINDOW STUN AND KNOCKDOWN SHARE, AND BOSS IMMUNITY, the two rules fear
	// takes as madness does. Diablo III: "Bosses are immune to any kind of Charm,
	// Fear, Hex, Knockback or Taunt effect"; Diablo IV: "Fear has no effect on
	// bosses".
	if (RefusedByTheRedirectionRules(Target))
	{
		return false;
	}

	// THE SOURCE BEFORE THE TAG, so nothing that reacts to the tag reads a stale
	// point.
	Character->FearSource = From;
	Character->bFearDrawsIn = bDrawsIn;
	Character->FearDrawnTo = bDrawsIn ? DrawnTo : nullptr;
	if (!UCataclysmSkillEffects::ApplyTagForDuration(Instigator, Target, FearedTag(), Seconds))
	{
		return false;
	}
	OpenTheSharedWindow(Instigator, Target);
	UCataclysmMadness::NoteFrightened(Instigator, Target);

	// AND IT IS CROWD CONTROL APPLIED, for the rows that read that event.
	if (UCataclysmAbilitySystemComponent* Applier = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(UCataclysmCombatEvents::AttackerOf(Instigator))))
	{
		Applier->NoteCrowdControlApplied();
	}
	// AND THE CHARACTER IT LANDED ON RECEIVED IT, the War trees' slice E1 (2026-11-27).
	UCataclysmSkillEffects::NoteCrowdControlReceived(Instigator, Target, /*bRefused=*/false);
	// COMMON FATE, the Singularity's tree (2026-12-22): every other enemy near it is frightened too, from the same place.
	UCataclysmNeighbourHits::PassTheControlOn(Instigator, Target, [Instigator, SecondsAsked, &From, bDrawsIn, DrawnTo](AActor* Near)
	{
		ApplyFear(Instigator, Near, SecondsAsked, From, bDrawsIn, DrawnTo);
	});
	return true;
}

bool UCataclysmFear::RefusedByTheRedirectionRules(const AActor* Target)
{
	if (UCataclysmSkillEffects::HasTag(Target, UCataclysmSkillEffects::StunImmuneTag()))
	{
		return true;
	}
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Target);
	return Enemy && Enemy->IsBoss();
}

void UCataclysmFear::OpenTheSharedWindow(AActor* Instigator, AActor* Target)
{
	UCataclysmSkillEffects::ApplyTagForDuration(Instigator, Target,
												UCataclysmSkillEffects::StunImmuneTag(),
												UCataclysmSkillEffects::StunImmunityWindowSeconds);
}

bool UCataclysmFear::IsFeared(const AActor* Actor)
{
	return UCataclysmSkillEffects::HasTag(Actor, FearedTag());
}

bool UCataclysmFear::FleeSourceOf(const AActor* Character, FVector& OutFrom)
{
	if (IsFeared(Character))
	{
		if (const ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Character))
		{
			OutFrom = Base->FearSource;
			return true;
		}
	}
	if (const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Character))
	{
		return Enemy->FleeSourceNow(OutFrom);
	}
	return false;
}

FVector UCataclysmFear::FleeGoalFor(const AActor* Character, const FVector& From)
{
	if (!Character)
	{
		return From;
	}
	const FVector Here = Character->GetActorLocation();
	// A FEAR THAT DRAWS IT IN: to whoever it is drawn to, or to where the fear came from. ASKED OF THE FEAR ALONE, so a creature
	// a rule told to flee, whose last fear drew it in, still flees.
	if (const ACataclysmCharacterBase* Base = Cast<ACataclysmCharacterBase>(Character);
		Base && Base->bFearDrawsIn && IsFeared(Character))
	{
		const AActor* To = Base->FearDrawnTo.Get();
		const FVector There = To ? To->GetActorLocation() : Base->FearSource;
		return FVector::Dist2D(Here, There) <= DrawnNearEnoughCm ? Here : FVector(There.X, There.Y, Here.Z);
	}
	FVector Away = Here - From;
	Away.Z = 0.0f;
	if (!Away.Normalize())
	{
		Away = Character->GetActorForwardVector();
		Away.Z = 0.0f;
		Away.Normalize();
	}
	return Here + Away * FleeStepMetres * 100.0f;
}

FVector UCataclysmFear::FleeDirectionFor(const AActor* Character)
{
	FVector From;
	if (!Character || !FleeSourceOf(Character, From))
	{
		return FVector::ZeroVector;
	}
	return (FleeGoalFor(Character, From) - Character->GetActorLocation()).GetSafeNormal2D();
}
