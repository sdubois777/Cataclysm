// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTriggeredSkill.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "EngineUtils.h"
#include "Items/CataclysmWeaponSlotsComponent.h"

/** Which skill of the pool a held trigger takes. Ruled 2026-10-06. */
static TAutoConsoleVariable<int32> CVarTriggerHeldSkillPick(
	TEXT("Cataclysm.TriggerHeldSkillPick"), -1,
	TEXT("Pins which skill of its pool a trigger-held-skill enchantment takes, by index. Negative picks for real."),
	ECVF_Default);

/**
 * Pins how many times a use that spends kept stacks casts its skill again, for tests. Nought or less, the default,
 * draws for real. Ruled 2026-10-12; the same purpose as `Cataclysm.TriggerHeldSkillPick` above.
 */
static TAutoConsoleVariable<int32> CVarKeptStackCastsDraw(
	TEXT("Cataclysm.KeptStackCastsDraw"), 0,
	TEXT("Pins how many times a use that spends kept stacks casts its skill again. A pinned number is held to "
		 "between 1 and the stacks spent. Nought or less draws for real, each number from 1 to the stacks spent "
		 "equally likely."),
	ECVF_Default);

/**
 * The row of the skill a character used, by the name its use was announced under. Copied into `Out`, because starting
 * a skill may change what the character holds.
 *
 * THE BASIC ATTACK COMES FROM THE WEAPON AND NOT FROM THE TABLE, so its name is looked up among the skills the
 * character holds. Every other name is looked up among the skills of the damage types the character carries.
 *
 * @return whether a skill of that name was found
 */
static bool FindTheSkillUsed(AActor* Character, FName Named, FCataclysmWeaponSkill& Out)
{
	if (Named == FName(UCataclysmWeaponSkills::BasicAttackName))
	{
		const FCataclysmWeaponSkill* Held = UCataclysmTriggeredSkill::HeldBasicAttack(Character);
		if (!Held)
		{
			return false;
		}
		Out = *Held;
		return true;
	}

	// AMONG THE SKILLS OF EVERY TYPE THE CHARACTER CARRIES, since issue #837 layer 2: the pool is the union (ruled
	// 2026-10-25, Q8), so a skill of the second carried type is found as one of the first is. In fill order.
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	for (const FString& Carried : UCataclysmWeaponSlotsComponent::DamageTypesOf(Character))
	{
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsOfDamageType(Table, Carried))
		{
			if (FName(*Skill.Name) == Named)
			{
				Out = Skill;
				return true;
			}
		}
	}
	return false;
}

bool UCataclysmTriggeredSkill::FindSkillRowNamed(FName Named, const FString& DamageType, FCataclysmWeaponSkill& Out)
{
	for (const FCataclysmWeaponSkill& Skill :
		 UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), DamageType))
	{
		// BY THE ROW'S KEY (`War_Warhammer_Heavy`), NOT `Name`, which holds the skill's shown name ("Earthquake"): the
		// first build compared `Name`, and `Cataclysm.WarSkills.` found no row (war-skills-w1, 2026-11-28).
		if (Skill.RowName == Named)
		{
			Out = Skill;
			return true;
		}
	}
	return false;
}

bool UCataclysmTriggeredSkill::Trigger(AActor* Character, const FCataclysmWeaponSkill& Skill, const FVector& Aim,
									   float DamageShare, bool bPaysCost, const FVector* CastFrom, AActor* CastBy,
									   float RadiusShare, const FCataclysmUseFigures* LaterBlowOf,
									   const FVector* Facing, float TimeShare, bool bMadeByAFigure, float FigureWithinSeconds,
									   bool bRepeatsTheUse)
{
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	const TSubclassOf<UCataclysmGameplayAbility> AbilityClass = UCataclysmWeaponSkills::TemplateFor(Skill.Shape);
	if (!System || !AbilityClass || !System->IsOwnerActorAuthoritative())
	{
		return false;
	}

	// NO SLOT TAG ON THE SPEC, which is the whole of "no key finds it". See the class comment.
	FGameplayAbilitySpec Spec(AbilityClass, /*Level=*/1);
	Spec.SourceObject = Character;
	const FGameplayAbilitySpecHandle Handle = System->GiveAbility(Spec);

	// NO INSTANCE MEANS THE GRANT WAS DEFERRED: this was called inside another ability's activation. The pending
	// grant is taken back, or it would arrive later as a skill nothing stamped and nothing removes.
	FGameplayAbilitySpec* Granted = System->FindAbilitySpecFromHandle(Handle);
	UCataclysmSkillTemplate* Template =
		Granted ? Cast<UCataclysmSkillTemplate>(Granted->GetPrimaryInstance()) : nullptr;
	if (!Template)
	{
		System->ClearAbility(Handle);
		return false;
	}

	Template->Slot = Skill.Slot;
	UCataclysmWeaponSkills::StampOnto(*Template, Skill);
	// AND CHANGED BY THE TAG ROWS THE CHARACTER WEARS, as its own copy of the skill is. Ruled by the owner 2026-12-09.
	Template->ApplySkillTagChanges(System->GetSkillTagChanges());
	Template->bFreeRepeat = true;
	Template->bFreeRepeatPaysCost = bPaysCost;
	Template->FreeRepeatAim = Aim;
	Template->FreeRepeatDamageShare = DamageShare;
	Template->FreeRepeatRadiusShare = RadiusShare;
	// AND WHERE IT IS CAST FROM, when the caller gives a place. Ruled 2026-10-14: a gadget's copy. A fresh instance,
	// so nothing else reads it; see `UCataclysmSkillTemplate::bFreeRepeatHasOrigin`.
	Template->bFreeRepeatHasOrigin = CastFrom != nullptr;
	Template->FreeRepeatOrigin = CastFrom ? *CastFrom : FVector::ZeroVector;
	Template->FreeRepeatFacing = Facing ? *Facing : FVector::ZeroVector;
	Template->FreeRepeatTimeShare = TimeShare;
	// AND THE ACTOR IT IS CAST FROM, when the caller names one: the gadget. Ruled 2026-10-15; see
	// `UCataclysmSkillTemplate::FreeRepeatCastBy`.
	Template->FreeRepeatCastBy = CastBy;
	Template->bMadeByAFigure = bMadeByAFigure;
	Template->FigureWithinSeconds = FigureWithinSeconds;
	Template->bRepeatsTheUse = bRepeatsTheUse;
	// AND THE USE IT IS A LATER BLOW OF, when the caller gives that use's figures (Fault's second blow, 2026-12-21). WHO
	// CAST IT COMES WITH THEM, held weakly, so a trap used up in between is still named as the caster it was.
	if (LaterBlowOf)
	{
		Template->bLaterBlowOfAUse = true;
		Template->FirstBlowsFigures = *LaterBlowOf;
		Template->FreeRepeatCastBy = LaterBlowOf->CastBy;
	}
	if (!System->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/true))
	{
		System->ClearAbility(Handle);
		// AND WHAT WAITED FOR THE ACTIVATION'S END, #2472, as below.
		System->ActOnWhatWaitedForTheAbilityList();
		return false;
	}

	// AFTER THE ACTIVATION AND NOT BEFORE: the engine refuses to activate a spec already marked for removal. A skill
	// that ended inside its own activation is removed here and now; one still running is removed when it ends.
	System->SetRemoveAbilityOnEnd(Handle);
	// AND WHAT WAITED FOR THE ACTIVATION'S END (#2472): a death inside it kept its gadget death casts and its set-off
	// traps, which act now that the list is no longer locked.
	System->ActOnWhatWaitedForTheAbilityList();
	return true;
}

bool UCataclysmTriggeredSkill::RepeatsFromARow(const FCataclysmWeaponSkill& Skill)
{
	return UCataclysmDungeonModifierEffects::WildMagicLeavesOut(Skill) == ECataclysmWildMagicLeftOut::InThePool
		&& Skill.Shape != ECataclysmSkillShape::SelfBuff;
}

int32 UCataclysmTriggeredSkill::EndDevicesStrikes(UWorld& World)
{
	int32 Ended = 0;
	for (TActorIterator<ACataclysmPlayerCharacter> It(&World); It; ++It)
	{
		UAbilitySystemComponent* const Theirs = UCataclysmTargeting::AbilitySystemOf(*It);
		if (!Theirs)
		{
			continue;
		}
		// GATHERED FIRST AND ENDED AFTER: each one's end takes its own grant off the list.
		TArray<FGameplayAbilitySpecHandle> Striking;
		for (const FGameplayAbilitySpec& Spec : Theirs->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* const Copy = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Copy && Spec.IsActive() && Copy->bFreeRepeat && Copy->bFreeRepeatHasOrigin
				&& (Copy->IsA<UCataclysmStrikeSkill>() || Copy->IsA<UCataclysmProjectileSkill>()))
			{
				Striking.Add(Spec.Handle);
			}
		}
		for (const FGameplayAbilitySpecHandle& Handle : Striking)
		{
			Theirs->CancelAbilityHandle(Handle);
			++Ended;
		}
	}
	return Ended;
}

/** Hands a skill to the list of what follows the character's use. See `UCataclysmAbilitySystemComponent::CastAfterTheUse`. */
static bool CastAfterTheUse(UCataclysmAbilitySystemComponent& System, const FCataclysmWeaponSkill& Skill,
							const FVector& Aim, float DamageShare = 1.0f, bool bPaysCost = false, bool bRepeatsTheUse = false)
{
	UCataclysmAbilitySystemComponent::FFollowsTheUse Next;
	Next.Skill = Skill;
	Next.Aim = Aim;
	Next.DamageShare = DamageShare;
	Next.bPaysCost = bPaysCost;
	Next.bRepeatsTheUse = bRepeatsTheUse;
	return System.CastAfterTheUse(MoveTemp(Next));
}

bool UCataclysmTriggeredSkill::MakePendingRepeat(AActor* Character)
{
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!System || System->PendingRepeatSkill().IsNone())
	{
		return false;
	}

	// TAKEN AND CLEARED BEFORE ANYTHING IS STARTED, so whatever happens next there is one repeat for one use.
	const FName Named = System->PendingRepeatSkill();
	const FVector Aim = System->PendingRepeatAim();
	const float Share = System->PendingRepeatShare();
	System->ClearPendingRepeat();

	// THE SAME LOOKUP THE CASTS BOUGHT WITH KEPT STACKS MAKE, in one place since 2026-10-12: `FindTheSkillUsed`.
	FCataclysmWeaponSkill Skill;
	return FindTheSkillUsed(Character, Named, Skill) && RepeatsFromARow(Skill)
		&& CastAfterTheUse(*System, Skill, Aim, Share, /*bPaysCost=*/false, /*bRepeatsTheUse=*/true);
}

int32 UCataclysmTriggeredSkill::MakePendingKeptStackCasts(AActor* Character)
{
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!System || System->PendingKeptStackCastSkill().IsNone())
	{
		return 0;
	}

	// TAKEN AND CLEARED BEFORE ANYTHING IS STARTED, as a pending repeat is. A copy of the rows, because clearing
	// empties the list they are in.
	const FName Named = System->PendingKeptStackCastSkill();
	const FVector Aim = System->PendingKeptStackCastAim();
	const TArray<UCataclysmAbilitySystemComponent::FPendingKeptStackCast> Rows = System->PendingKeptStackCasts();
	System->ClearPendingKeptStackCasts();

	// A SKILL NO ROW MAY CAST AGAIN SPENDS NOTHING. A judgement of the writing session: see the header.
	FCataclysmWeaponSkill Skill;
	if (!FindTheSkillUsed(Character, Named, Skill) || !RepeatsFromARow(Skill))
	{
		return 0;
	}

	int32 Started = 0;
	for (const UCataclysmAbilitySystemComponent::FPendingKeptStackCast& Row : Rows)
	{
		// READ NOW AND NOT AT THE USE, so stacks that ended in the tick between are not counted.
		const int32 Held = System->KeptStacksHeld(Row.Key);
		if (Held <= 0)
		{
			continue;
		}

		// DRAWN FROM 1 TO THE STACKS HELD, each number equally likely. Drawn before anything is spent.
		const int32 Pinned = CVarKeptStackCastsDraw.GetValueOnAnyThread();
		const int32 Casts = Pinned > 0 ? FMath::Clamp(Pinned, 1, Held) : FMath::RandRange(1, Held);

		// THE FIRST CAST DECIDES WHETHER THE STACKS ARE SPENT: a skill that refuses itself leaves them held, and so does a
		// blow given up before it lands, behind which the first cast waits (2026-12-23).
		for (int32 Cast = 0; Cast < Casts; ++Cast)
		{
			UCataclysmAbilitySystemComponent::FFollowsTheUse Next;
			Next.Skill = Skill;
			Next.Aim = Aim;
			Next.DamageShare = Row.DamageShare;
			Next.bOnlyAfterTheOneBefore = Cast > 0;
			if (Cast == 0)
			{
				Next.Then = [Spending = TWeakObjectPtr<UCataclysmAbilitySystemComponent>(System), Key = Row.Key](bool bStarted)
				{
					if (bStarted && Spending.IsValid())
					{
						Spending->SpendKeptStacks(Key);
					}
				};
			}
			Started += System->CastAfterTheUse(MoveTemp(Next)) ? 1 : 0;
		}
	}
	return Started;
}

bool UCataclysmTriggeredSkill::HeldSkillNamed(const AActor* Character, FName Named, FCataclysmWeaponSkill& Out)
{
	// WHAT THE WEAPON SLOTS HOLD NOW, and not the damage type's table: a skill of a weapon taken off is not held.
	// Ruled 2026-10-14.
	const UCataclysmWeaponSlotsComponent* Slots =
		Character ? Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
	if (!Slots || Named.IsNone())
	{
		return false;
	}
	const FCataclysmWeaponSkill* Held = Slots->GetAvailableSkills().FindByPredicate(
		[Named](const FCataclysmWeaponSkill& Skill) { return FName(*Skill.Name) == Named; });
	if (!Held)
	{
		return false;
	}
	Out = *Held;
	return true;
}

const FCataclysmWeaponSkill* UCataclysmTriggeredSkill::HeldBasicAttack(const AActor* Character)
{
	const UCataclysmWeaponSlotsComponent* Slots =
		Character ? Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
	return Slots ? Slots->GetAvailableSkills().FindByPredicate([](const FCataclysmWeaponSkill& Skill)
	{
		return Skill.Slot == ECataclysmAbilitySlot::BasicAttack;
	}) : nullptr;
}

FGameplayTagContainer UCataclysmTriggeredSkill::BasicAttackUseTags(const AActor* Character,
																   const FGameplayTagContainer* OwnTags)
{
	FGameplayTagContainer Asked = OwnTags ? *OwnTags : FGameplayTagContainer();
	const FCataclysmWeaponSkill* Held = HeldBasicAttack(Character);
	FGameplayTag ByShape;
	if (Held && Held->Shape == ECataclysmSkillShape::Strike)
	{
		ByShape = UCataclysmDamageCalculation::MeleeTag();
	}
	else if (Held && Held->Shape == ECataclysmSkillShape::Projectile)
	{
		ByShape = UCataclysmDamageCalculation::RangedTag();
	}
	if (ByShape.IsValid())
	{
		Asked.AddTag(ByShape);
	}
	return Asked;
}

TArray<FCataclysmWeaponSkill> UCataclysmTriggeredSkill::HeldSkillsToTrigger(const AActor* Character, FName UsedSkill,
																			 bool bSpells)
{
	TArray<FCataclysmWeaponSkill> Pool;
	const UCataclysmWeaponSlotsComponent* Slots =
		Character ? Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
	if (!Slots)
	{
		return Pool;
	}

	for (const FCataclysmWeaponSkill& Skill : Slots->GetAvailableSkills())
	{
		if (FName(*Skill.Name) == UsedSkill || !RepeatsFromARow(Skill))
		{
			continue;
		}
		if (bSpells)
		{
			// BY ITS EFFECTIVE TAGS, which a worn tag row changes. Ruled by the owner 2026-12-09.
			if (UCataclysmSkillEffects::IsSpell(UCataclysmAbilitySystemComponent::EffectiveTagsFor(Skill.Tags, Character)))
			{
				Pool.Add(Skill);
			}
			continue;
		}
		// EVERY SKILL BUT THE BASIC ATTACK AND AN AURA, by the slot it was MADE for, wherever it sits (Q7, issue #837
		// layer 3). Until 2026-12-16 this asked for a cooldown above nought, which left out the same two; that day Heavy
		// skills lost their cooldowns and were ruled to stay in the pool.
		const ECataclysmAbilitySlot Designed = UCataclysmWeaponSkills::DesignedSlotOf(Skill);
		if (Designed != ECataclysmAbilitySlot::BasicAttack && Designed != ECataclysmAbilitySlot::Aura)
		{
			Pool.Add(Skill);
		}
	}
	return Pool;
}

bool UCataclysmTriggeredSkill::MakePendingHeldTrigger(AActor* Character)
{
	UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Character));
	if (!System || System->PendingHeldTriggerUsedSkill().IsNone())
	{
		return false;
	}

	// TAKEN AND CLEARED BEFORE ANYTHING IS STARTED, so whatever happens next there is one trigger for one use.
	const FName Used = System->PendingHeldTriggerUsedSkill();
	const FVector Aim = System->PendingHeldTriggerAim();
	const bool bSpell = System->PendingHeldTriggerWantsASpell();
	const bool bCooldownSkill = System->PendingHeldTriggerWantsACooldownSkill();
	System->ClearPendingHeldTrigger();

	const auto PickFrom = [](const TArray<FCataclysmWeaponSkill>& Pool)
	{
		const int32 Pinned = CVarTriggerHeldSkillPick.GetValueOnAnyThread();
		return Pool[Pinned >= 0 ? Pinned % Pool.Num() : FMath::RandRange(0, Pool.Num() - 1)];
	};

	// THE SPELL ROW WINS WHEN A SPELL IS HELD, and then it is the only trigger of this use: one it cannot pay for is
	// refused and nothing else happens. Ruled 2026-10-06.
	if (bSpell)
	{
		const TArray<FCataclysmWeaponSkill> Spells = HeldSkillsToTrigger(Character, Used, /*bSpells=*/true);
		if (!Spells.IsEmpty())
		{
			return CastAfterTheUse(*System, PickFrom(Spells), Aim, /*DamageShare=*/1.0f, /*bPaysCost=*/true);
		}
	}
	if (bCooldownSkill)
	{
		const TArray<FCataclysmWeaponSkill> WithACooldown = HeldSkillsToTrigger(Character, Used, /*bSpells=*/false);
		if (!WithACooldown.IsEmpty())
		{
			return CastAfterTheUse(*System, PickFrom(WithACooldown), Aim);
		}
	}
	return false;
}
