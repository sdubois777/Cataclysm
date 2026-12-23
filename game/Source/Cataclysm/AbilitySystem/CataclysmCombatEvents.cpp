// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmCombatEvents.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
// For the stamp of a point-blank skill's share struck at an ally. Ruled 2026-10-15.
#include "AbilitySystem/CataclysmAreaShareOnAllies.h"
// For whose blow a follower's blow counts as, under Conduit: `CommanderCountedFor`. Ruled 2026-12-20.
#include "AbilitySystem/CataclysmCommand.h"
// For the one question this file asks about a minion: whether its summoner
// holds the keystone that makes its blows the summoner's. See NoteBlow.
#include "AbilitySystem/CataclysmMinion.h"
// For the name a blow gives itself, which its own effect carries. 2026-12-05.
#include "AbilitySystem/CataclysmRuntimeEffect.h"
// For the name a blow that is the consequence of a death is stamped under.
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmCharacterBase.h"
// For the enemy that notices who struck it. 2026-12-23.
#include "Character/CataclysmEnemyController.h"
// For Death's Final Curse, paid where a skill use is announced. 2026-11-24.
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmMinionThreat.h"
#include "Engine/World.h"
#include "GameplayEffectExtension.h"

namespace
{
	/**
	 * The actor a blow was dealt by.
	 *
	 * THE CONTEXT'S SOURCE OBJECT WHEN IT IS AN ACTOR, which is how a minion is
	 * recorded -- `UCataclysmSkillEffects` puts `FCataclysmHitDelivery::DealtBy`
	 * there -- and otherwise the causer, which for every other blow in the game
	 * is the instigator itself. The causer is not changed for a minion because
	 * eight places in `UCataclysmVitalAttributeSet` read it to decide how a blow
	 * resolves, and slice 4 announces blows without changing how any resolves.
	 */
	AActor* CombatEventsDealtBy(const FGameplayEffectContextHandle& Context)
	{
		if (AActor* Source = Cast<AActor>(Context.GetSourceObject()))
		{
			return Source;
		}
		return Context.GetEffectCauser();
	}

	/**
	 * The skill a blow came from, read from the effect context's INSTANCE.
	 *
	 * NOT `GetAbility`, which returns the class default object the context
	 * also keeps. Every player skill is an instance of one of the eight
	 * template classes with its name and tags set on the instance, so the
	 * class default names no skill. See `FCataclysmHitDelivery::Skill`.
	 */
	const UCataclysmSkillTemplate* CombatEventsSkillOf(
		const FGameplayEffectContextHandle& Context)
	{
		return Cast<UCataclysmSkillTemplate>(Context.GetAbilityInstance_NotReplicated());
	}

}

bool FCataclysmHitNotice::HasTag(const FGameplayTag& Tag) const
{
	return (EffectTags && EffectTags->HasTag(Tag))
		|| (GrantedTags && GrantedTags->HasTag(Tag));
}

UCataclysmCombatEvents* UCataclysmCombatEvents::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmCombatEvents>() : nullptr;
}

AActor* UCataclysmCombatEvents::AttackerOf(
	const FGameplayEffectContextHandle& Context)
{
	AActor* Attacker = Context.GetInstigator();
	AActor* DealtBy = CombatEventsDealtBy(Context);

	// A MINION'S BLOW IS THE MINION'S OWN, UNLESS ITS SUMMONER HOLDS CONDUIT.
	// Issue #1515. The project owner ruled on 2026-09-17 that a minion's blow
	// carries only the minion's own stats and minion affixes, and that the
	// Ritualist keystone Conduit is what turns the summoner's side of it back
	// on: its on-hit and on-kill effects and its kill credit all ask "was this
	// hit mine" and read the answer from here. THE DUNGEON FLOOR RULES THAT
	// COUNT THE PLAYER'S KILLS ARE NO LONGER AMONG THEM: since the owner's
	// ruling of 2026-12-03, "All ten count", they follow the killer's chain
	// of command (`UCataclysmTeams::IsOwnedBy`), so a minion's kill counts for them
	// whether or not the summoner holds Conduit.
	//
	// BOTH ANSWERS ARE STATED, AND THAT IS NOT VERBOSITY. This chose between the
	// minion and the INSTIGATOR while a minion struck in its summoner's name, so
	// leaving the instigator alone was the same as naming the summoner. The
	// minion is its own instigator now, so the untouched case would name the
	// minion twice and the keystone would quietly stop working.
	// `Cataclysm.CombatEvents.TheConduitKeystoneCreditsAMinionsHitAndKillToItsSummoner`
	// is the case that fails if this is ever collapsed back to one branch.
	//
	// HERE, AND IN ONE PLACE, BECAUSE THIS IS WHERE A BLOW BECOMES A RECORD.
	// `NoteDeath` reads the killer out of the record `NoteBlow` writes rather
	// than working it out again, so a kill follows a hit without a second
	// decision. IT LIVES IN ITS OWN FUNCTION SINCE `UCataclysmVitalAttributeSet`
	// gained a second reason to ask -- the window a Boss strike opens on the
	// attacker -- because a second copy is how the keystone would come to apply
	// to the kill credit and not to the window, with nothing to say so.
	// THE MINION RULE LIVES IN THE ACTOR VERSION BELOW, and only a follower
	// changes the answer, so anything else keeps the effect's instigator. A
	// minion is always asked, as it was; a thrall, a floor rule's captured
	// ally and a thrall's own creatures change it only under Conduit, ruled
	// 2026-12-20 ("anything that fights for you"), so without the keystone
	// their blows keep the instigator they always had.
	if (Cast<ACataclysmMinion>(DealtBy))
	{
		Attacker = AttackerOf(DealtBy);
	}
	else if (AActor* Commander = UCataclysmCommand::CommanderCountedFor(DealtBy))
	{
		Attacker = Commander;
	}

	return Attacker;
}

AActor* UCataclysmCombatEvents::AttackerOf(AActor* DealtBy)
{
	// ANYTHING THAT FIGHTS FOR YOU, under Conduit: the top of its chain of
	// command, which is the summoner for a summoned minion and the player for
	// a thrall or a thrall's own creature (`UCataclysmCommand::CommanderCountedFor`).
	// Everything else, and every follower without the keystone, is its own.
	if (AActor* Commander = UCataclysmCommand::CommanderCountedFor(DealtBy))
	{
		return Commander;
	}

	return DealtBy;
}

bool UCataclysmCombatEvents::IsACountedFollowersBlow(const AActor* Attacker, const AActor* DealtBy)
{
	// DEALT BY ONE AND CREDITED TO ANOTHER, AND THE DEALER FOLLOWS SOMEBODY: exactly what `AttackerOf` turns over.
	return DealtBy && Attacker && DealtBy != Attacker && UCataclysmCommand::CommanderOf(DealtBy) != nullptr;
}

bool UCataclysmCombatEvents::IsAKillByAFollowerOf(const AActor* Commander, const FCataclysmDeathNotice& Notice)
{
	if (!Commander || !Notice.Killer)
	{
		return false;
	}
	// CREDITED TO THE FOLLOWER, as every follower's kill is without Conduit: up its chain of command, so a thrall's own
	// creature counts as it does for Conduit.
	if (Notice.Killer != Commander)
	{
		return UCataclysmCommand::TopCommanderOf(Notice.Killer) == Commander;
	}
	// CREDITED TO THE CHARACTER: a follower's blow under Conduit, or a minion's detonation.
	return Notice.bByAMinionsDetonation || IsACountedFollowersBlow(Notice.Killer, Notice.KillingCauser);
}

FGameplayTagContainer UCataclysmCombatEvents::FollowerBlowTags(const AActor* DealtBy, bool bArea, bool bIsMelee,
															   bool bIsRanged)
{
	FGameplayTagContainer Tags;
	const auto Add = [&Tags](const FGameplayTag& Tag)
	{
		if (Tag.IsValid())
		{
			Tags.AddTag(Tag);
		}
	};
	if (bArea)
	{
		Add(UCataclysmDamageCalculation::AreaDamageTag());
		return Tags;
	}
	// A THRALL'S SWING SAYS WHAT IT IS ON THE BLOW, from the creature's own attack tags.
	if (bIsRanged)
	{
		Add(UCataclysmDamageCalculation::RangedTag());
		return Tags;
	}
	if (bIsMelee)
	{
		Add(UCataclysmDamageCalculation::MeleeTag());
		return Tags;
	}
	// A MINION'S BLOW SAYS NEITHER, so its type row is read: a bolt is ranged, and a creature's blow is a swing or a
	// touch. A machine without a bolt, a spike trap's spikes and the machines that cast your skills, is neither.
	if (const ACataclysmMinion* Minion = Cast<const ACataclysmMinion>(DealtBy))
	{
		static const FGameplayTag Creature =
			FGameplayTag::RequestGameplayTag(FName(TEXT("Minion.Creature")), /*ErrorIfNotFound=*/false);
		if (Minion->BoltSpeedCmPerSecond > 0.0f)
		{
			Add(UCataclysmDamageCalculation::RangedTag());
		}
		else if (Creature.IsValid() && Minion->TypeTags.HasTag(Creature))
		{
			Add(UCataclysmDamageCalculation::MeleeTag());
		}
	}
	return Tags;
}

void UCataclysmCombatEvents::NoteBlow(const FGameplayEffectModCallbackData& Data,
									  const FCataclysmIncomingHit& Hit,
									  const FCataclysmDamageResult& Outcome,
									  const FGameplayTagContainer& EffectTags,
									  bool bLethal, bool bFirstFromAttacker)
{
	UAbilitySystemComponent* TargetSystem = &Data.Target;

	// THE AVATAR, NOT THE OWNER, for the reason the attribute set gives at every
	// such lookup: the player's ability system is owned by the player state,
	// which is not a character and has no location.
	AActor* Target = TargetSystem->GetAvatarActor();
	if (!Target)
	{
		return;
	}

	UWorld* World = Target->GetWorld();
	UCataclysmCombatEvents* Events = In(World);
	const bool bListening = Events && Events->OnHit.IsBound();
	const bool bReachedHealth = Outcome.DealtToHealth > 0.0f;

	// THE MINION THREAT TABLE HEARS EVERY BLOW, landed, blocked or evaded, so it is told before the return below, which
	// skips a blow that reached no health in a world nobody listens to. The owner's ruling of 2026-12-09
	// (`docs/Proposal_Minion_Threat.md`). NOT A DAMAGE OVER TIME TICK, which would weigh as many blows a second as it
	// ticks, and not converted damage, which names nobody.
	if (!Hit.bIsDamageOverTime && !Hit.bIsConvertedDamage)
	{
		UCataclysmMinionThreat::NoteBlow(AttackerOf(Data.EffectSpec.GetContext()), Target);
	}

	// AN ENEMY THAT LOSES ANYTHING TO DAMAGE NOTICES WHO DEALT IT, wherever that one stands: the owner's ruling of
	// 2026-12-06 (issue #3188), and the coordinating session's of 2026-12-23 that a tick counts too, or a group burning from
	// afar would stand still until it is dead. Not an evaded blow and not one that took nothing. A BLOW THAT KILLS COUNTS:
	// the creatures beside the dead one are called. The dealer when it is a character, so the minion and not its
	// commander; the effect's instigator for a projectile or burning ground.
	if (!Hit.bIsConvertedDamage && !Outcome.bEvaded
		&& Outcome.DealtToHealth + Outcome.AbsorbedByShield + Outcome.AbsorbedByMana + Outcome.AbsorbedByTemporary > 0.0f)
	{
		const FGameplayEffectContextHandle& From = Data.EffectSpec.GetContext();
		AActor* const Dealer = CombatEventsDealtBy(From);
		ACataclysmEnemyController::NoteDamage(Target, Cast<ACataclysmCharacterBase>(Dealer) ? Dealer
																							: From.GetInstigator());
	}

	// NOTHING TO DO FOR MOST BLOWS IN A WORLD NOBODY LISTENS TO. A blow that did
	// not reach health cannot be the one that killed, so it leaves no record,
	// and with no listener it is announced to nobody.
	if (!bReachedHealth && !bListening)
	{
		return;
	}

	const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();
	// A TICK OF CONVERTED DAMAGE NAMES NO ATTACKER AND NO DEALER. Issue #2664, ruled by the coordinating session
	// 2026-11-01. The Masochist's converted bleed is laid by the Masochist on itself, so its context names the
	// character that took the blow; it is damage taken, deferred, and nobody dealt it. So the last blow it records
	// names nobody, and a Masochist it kills dies uncredited, as a death by an area skill's share on an ally does,
	// rather than being credited with killing itself. The hit notice names nobody either.
	const bool bNobodyDealtIt = Hit.bIsConvertedDamage;
	AActor* Attacker = bNobodyDealtIt ? nullptr : AttackerOf(Context);
	AActor* DealtBy = bNobodyDealtIt ? nullptr : CombatEventsDealtBy(Context);

	// WHAT A DAMAGE-OVER-TIME TICK GRANTS IS WHERE ITS AILMENT IS, and gathering
	// it costs a container, so it is gathered only for a tick that is either
	// listened for or lethal. See `FCataclysmHitNotice::GrantedTags`.
	FGameplayTagContainer Granted;
	if (Hit.bIsDamageOverTime && (bListening || bLethal))
	{
		Data.EffectSpec.GetAllGrantedTags(Granted);
	}

	const auto PutOnRecord = [&]
	{
		if (UCataclysmAbilitySystemComponent* Cataclysm =
				Cast<UCataclysmAbilitySystemComponent>(TargetSystem))
		{
			FCataclysmLastBlow Blow;
			Blow.Attacker = Attacker;
			Blow.DealtBy = DealtBy;
			Blow.Skill = Context.GetAbilityInstance_NotReplicated();
			Blow.bDamageOverTime = Hit.bIsDamageOverTime;
			Blow.bIsMelee = Hit.bIsMelee;
			Blow.bIsRanged = Hit.bIsRanged;
			Blow.bIsSpell = Hit.bIsSpell;
			Blow.bFromBoss = Hit.bFromBoss;
			Blow.WorldSeconds = World ? World->GetTimeSeconds() : 0.0;
			// AND WHAT IT TOOK FROM HEALTH, AND WHETHER IT WAS RETURNED FOR A BLOW TAKEN, for the MINION DIED line.
			// The coordinating session, 2026-12-20: the owner's tier 2 play could not say what killed a minion.
			Blow.DealtToHealth = Outcome.DealtToHealth;
			Blow.bRetaliation = Data.EffectSpec.GetSetByCallerMagnitude(
				FName(UCataclysmSkillEffects::RetaliationDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
			// AND WHETHER IT IS A MINION'S DETONATION, so a death it causes can be told to be a minion's. 2026-12-21.
			Blow.bAMinionsDetonation = Data.EffectSpec.GetSetByCallerMagnitude(
				FName(UCataclysmSkillEffects::MinionsDetonationDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
			// AND WHETHER IT IS THE SHARE OF A POINT-BLANK SKILL'S BLOW STRUCK AT AN ALLY, so a death it causes raises
			// none of its striker's rows. Ruled 2026-10-15.
			Blow.bAreaSkillShareOnAnAlly = UCataclysmAreaShareOnAllies::IsAShare(Data.EffectSpec);
			// AND, FOR A BLOW NAMING NO SKILL OBJECT, THE TAGS OF THE SKILL IT IS A BLOW OF: a buried weapon's leap's, or a
			// shot's whose firing skill has gone (#2475). Ruled 2026-10-22 (#2465, N2 (a)). AND A DAMAGE OVER TIME TICK
			// NAMING NO SKILL THAT STILL EXISTS, whose effect carries them: a buried weapon's burn, a ground zone's own
			// ailment, a burn whose skill has gone (#2683). A COPY, kept for every such
			// blow on record as `Skill` is, so the death notice can point at it after the skill and the leap's component
			// are gone. Empty for every other blow.
			if (const FGameplayTagContainer* WithNoSkill =
					UCataclysmSkillEffects::SkillTagsOfABlowWithNoSkill(Data.EffectSpec))
			{
				Blow.SkillTagsWithNoSkill = *WithNoSkill;
			}

			// THE TAGS ONLY FOR THE BLOW THAT KILLS. See `FCataclysmLastBlow`.
			if (bLethal)
			{
				Blow.KillingTags = EffectTags;
				Blow.KillingTags.AppendTags(Granted);
				// AND HOW FAR IT WENT PAST THE HEALTH HELD, for the same blow only. Ruled 2026-10-07.
				Blow.Overkill = Outcome.Overkill;
				// AND ITS FIGURE BEFORE THE VICTIM'S MITIGATION, for the same blow only. Ruled 2026-10-21 (traps layer 4).
				Blow.KillingBlowDamage = Hit.Damage;
				// AND WHETHER IT WAS A CRITICAL STRIKE, for the same blow only (the Death trees' slice C4a).
				Blow.bKillingBlowWasCritical = Outcome.bWasCritical;
			}

			// AND A TICK'S HEALTH IS ADDED TO THE CHARACTER'S RUNNING TOTAL, here because this is the one place every
			// damage over time tick that reaches health passes. Read by the MINION DIED line, 2026-12-20.
			if (Hit.bIsDamageOverTime)
			{
				Cataclysm->NoteHealthLostToDamageOverTime(Outcome.DealtToHealth);
			}
			Cataclysm->RecordLastBlow(MoveTemp(Blow));
		}
	};
	if (bReachedHealth)
	{
		PutOnRecord();
	}

	if (!bListening)
	{
		return;
	}

	FCataclysmHitNotice Notice;
	Notice.Attacker = Attacker;
	Notice.DealtBy = DealtBy;
	Notice.Target = Target;
	if (const UCataclysmSkillTemplate* Skill = CombatEventsSkillOf(Context))
	{
		Notice.SkillName = FName(*Skill->SkillName);
		Notice.SkillTags = &Skill->SkillTags;
	}
	// AND A BLOW NAMING NO SKILL OBJECT NAMES THE TAGS ITS DELIVERY NAMED FOR THE SKILL IT IS A BLOW OF, as its kill does,
	// and no skill's name: a buried weapon's leap, and a shot whose firing skill has gone. #2475, under #2465's ruling N1.
	// THE DELIVERY'S OWN POINTER, NOT A COPY: it is valid for the whole of `ApplyDirectDamage`'s application of this blow,
	// and this notice is handed out and read inside it, the broadcast below being synchronous. AND A DAMAGE OVER TIME
	// TICK NAMING NO SKILL THAT STILL EXISTS NAMES THE TAGS ITS EFFECT CARRIES, a pointer into that effect, which runs
	// for the whole of the tick (#2683). Null for every other blow.
	else
	{
		Notice.SkillTags = UCataclysmSkillEffects::SkillTagsOfABlowWithNoSkill(Data.EffectSpec);
	}
	// AND WHAT THE BLOW IS CALLED WHEN IT NAMES NO SKILL, off its own effect. Ruled by the coordinating session on 2026-12-05.
	if (const UCataclysmRuntimeEffect* Runtime = Cast<UCataclysmRuntimeEffect>(Data.EffectSpec.Def.Get()))
	{
		Notice.BlowName = Runtime->BlowName;
		Notice.UseNumber = Runtime->UseNumber;
		Notice.bOnlyRepeatsAHit = Runtime->bOnlyRepeatsAHit;
		Notice.SkillRowToCredit = Runtime->SkillRowToCredit;
	}
	Notice.Landed = Outcome.Landed();
	Notice.DealtToHealth = Outcome.DealtToHealth;
	// AND WHAT THE SHIELD AND THE TEMPORARY ABSORB TOOK, so a listener can say what they held before it. Issue #3016.
	Notice.AbsorbedByShield = Outcome.AbsorbedByShield;
	Notice.AbsorbedByTemporary = Outcome.AbsorbedByTemporary;
	// AND WHAT WAS SENT: the figure the defender's calculation was given, which nothing changes after it. Issue #2749.
	Notice.Sent = Hit.Damage;
	Notice.bCritical = Outcome.bWasCritical;
	// OF THE WHOLE HIT, since an echo and a hit passed on multiply the whole of `Sent` by it (2026-12-23).
	Notice.CritMultiplier = Outcome.bWasCritical ? Hit.CritMultiplierOfTheWhole() : 0.0f;
	Notice.bBlocked = Outcome.bBlocked;
	Notice.bEvaded = Outcome.bEvaded;
	Notice.bFirstFromAttacker = bFirstFromAttacker;
	Notice.bDamageOverTime = Hit.bIsDamageOverTime;
	Notice.bArea = Hit.bIsArea;
	Notice.bIsMelee = Hit.bIsMelee;
	Notice.bIsRanged = Hit.bIsRanged;
	Notice.bIsSpell = Hit.bIsSpell;
	Notice.bFromBoss = Hit.bFromBoss;
	// THE STAMP THE DELIVERY LEFT, read off the effect. Ruled 2026-10-07.
	Notice.bConsequenceOfADeath = Data.EffectSpec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::ConsequenceOfADeathDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
	// AND WHETHER IT IS A BLOW RETURNED FOR A BLOW TAKEN, by the stamp its delivery left. Issue #2749 (B1).
	Notice.bRetaliation = Data.EffectSpec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::RetaliationDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
	Notice.bReturnedAsAHit = UCataclysmSkillEffects::IsReturnedAsAHit(Data.EffectSpec);
	// THE SHARED READING, NOT A COPY KEPT HERE. Until this was moved, this file
	// held its own `CombatEventsMetresBetween` and the passive tree had no
	// distance at all. Adding one to the hit would have made two definitions of
	// the same measurement, and a passive row and this announcement could then
	// have disagreed about one strike. Issue #1581 was that fault one layer up.
	// AND WHETHER THE TARGET REFUSED IT AS IMMUNE TO THIS ATTACKER. Ruled 2026-10-12.
	Notice.bRefusedByImmunityToAttacker = Outcome.bRefusedByImmunityToAttacker;
	// AND WHETHER IT IS THE EXPLOSION AT AN AILMENT'S END, by the stamp its delivery left. Ruled 2026-10-13.
	Notice.bExplosionAtAnAilmentsEnd = Data.EffectSpec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::ExplosionAtAnAilmentsEndDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
	// AND WHETHER IT IS NOT A HIT AT ALL, by the stamp its delivery left. The owner's Masochist tree edit, 2026-12-21.
	Notice.bNotAHit = UCataclysmSkillEffects::IsStampedNotAHit(Data.EffectSpec);
	// AND WHETHER IT IS ONE OF FLURRY OF THE DEAD'S EXTRA STRIKES, by the stamp its delivery left. Ruled 2026-11-26.
	Notice.bExtraStrike = Data.EffectSpec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::ExtraStrikeDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
	// AND WHETHER IT IS A MINION'S STRIKE AT AN ENEMY ITS SUMMONER HIT, by the stamp its delivery left. 2026-12-21.
	Notice.bStrikeWithTheSummoner = Data.EffectSpec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::StrikeWithTheSummonerDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
	// AND WHETHER IT IS A WEARER'S SHARE OF AN ALLY'S BLOW, by the stamp its delivery left. Ruled 2026-10-15.
	Notice.bShareOfDamageDoneToAnAlly = Data.EffectSpec.GetSetByCallerMagnitude(
		FName(UCataclysmSkillEffects::ShareOfDamageDoneToAnAllyDataName), /*WarnIfNotFound=*/false, 0.0f) > 0.0f;
	// AND WHETHER IT IS THE SHARE OF A POINT-BLANK SKILL'S BLOW STRUCK AT AN ALLY, by the same stamp. Ruled 2026-10-15.
	Notice.bAreaSkillShareOnAnAlly = UCataclysmAreaShareOnAllies::IsAShare(Data.EffectSpec);
	// FROM WHERE THE BLOW WAS STRUCK when its effect says it was struck from a point, as `ApplyHit` measures it: a
	// gadget's copy of its summoner's skill. Ruled 2026-10-14.
	Notice.DistanceMetres = UCataclysmSkillEffects::MetresFromWhereItWasStruck(Data.EffectSpec, DealtBy, Target);
	Notice.Location = Target->GetActorLocation();
	Notice.EffectTags = &EffectTags;
	Notice.GrantedTags = Hit.bIsDamageOverTime ? &Granted : nullptr;

	++Events->Hits;
	Events->OnHit.Broadcast(Notice);

	// AND A BLOW THAT REACHED NO HEALTH, WHEN ITS STRIKER ASKED TO EAT WHAT IT STRUCK (The Maw, 2026-12-22): an enemy behind an
	// energy shield is eaten if it is below the limit, and only a blow on record is credited with a death.
	if (const UCataclysmAbilitySystemComponent* Eaten = Cast<UCataclysmAbilitySystemComponent>(TargetSystem);
		!bReachedHealth && Eaten && Eaten->Eating.Asked.IsAsked())
	{
		PutOnRecord();
	}
}

void UCataclysmCombatEvents::NoteDeath(AActor* Victim)
{
	UWorld* World = Victim ? Victim->GetWorld() : nullptr;
	UCataclysmCombatEvents* Events = In(World);
	if (!Events || !Events->OnDeath.IsBound())
	{
		return;
	}

	// NEVER NULL, SO NO LISTENER HAS TO ASK. A death with no blow on record points
	// here, at nothing.
	static const FGameplayTagContainer NoTags;

	FCataclysmDeathNotice Notice;
	Notice.Victim = Victim;
	Notice.Location = Victim->GetActorLocation();
	Notice.KillingTags = &NoTags;

	const UCataclysmAbilitySystemComponent* System =
		Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(Victim));
	if (System && System->GetLastBlow().IsOnRecord())
	{
		const FCataclysmLastBlow& Blow = System->GetLastBlow();
		Notice.Killer = Blow.Attacker.Get();
		Notice.KillingCauser = Blow.DealtBy.Get();
		// AND THE SKILL OBJECT ITSELF, so two uses of one skill running at once are told apart (None Spared's rack,
		// DTH-XB-U-1). See `FCataclysmDeathNotice::KillingSkill`.
		Notice.KillingSkill = Blow.Skill.Get();
		if (const UCataclysmSkillTemplate* Skill =
				Cast<UCataclysmSkillTemplate>(Blow.Skill.Get()))
		{
			Notice.KillingSkillName = FName(*Skill->SkillName);
			Notice.KillingSkillTags = &Skill->SkillTags;
		}
		// AND A LAST BLOW THAT NAMED NO SKILL OBJECT NAMES THE TAGS OF THE SKILL IT WAS A BLOW OF, the copy on the record,
		// and no skill's name: a buried weapon's leap, or a shot whose firing skill has gone (#2475). Ruled 2026-10-22
		// (#2465, N1 (a), N2 (a)).
		else if (!Blow.SkillTagsWithNoSkill.IsEmpty())
		{
			Notice.KillingSkillTags = &Blow.SkillTagsWithNoSkill;
		}
		Notice.bByDamageOverTime = Blow.bDamageOverTime;
		Notice.bIsMelee = Blow.bIsMelee;
		Notice.bIsRanged = Blow.bIsRanged;
		Notice.bIsSpell = Blow.bIsSpell;
		Notice.bFromBoss = Blow.bFromBoss;
		Notice.SecondsSinceLastBlow =
			static_cast<float>(World->GetTimeSeconds() - Blow.WorldSeconds);
		Notice.KillingTags = &Blow.KillingTags;
		Notice.Overkill = Blow.Overkill;
		// AND WHETHER THAT BLOW WAS THE SHARE OF A POINT-BLANK SKILL'S BLOW STRUCK AT THIS ALLY. Ruled 2026-10-15.
		Notice.bByAnAreaSkillShareOnAnAlly = Blow.bAreaSkillShareOnAnAlly;
		// AND WHETHER IT WAS A MINION'S DETONATION. 2026-12-21.
		Notice.bByAMinionsDetonation = Blow.bAMinionsDetonation;
		// AND THE KILLING BLOW'S FIGURE BEFORE MITIGATION. Ruled 2026-10-21 (traps layer 4, F10).
		Notice.KillingBlowDamage = Blow.KillingBlowDamage;
		// AND WHETHER IT WAS A CRITICAL STRIKE. A TICK IS NEVER ONE, as ruled on 2026-11-25 (the Death trees' slice C4a).
		Notice.bByACriticalStrike = Blow.bKillingBlowWasCritical && !Blow.bDamageOverTime;
	}
	// AND WHETHER AN EXECUTE IS KILLING IT NOW, the Death trees' slice C4d1 (2026-11-25). Read while the execute's
	// health loss is being written, which is when this notice is built.
	if (System)
	{
		Notice.bByAnExecute = System->IsBeingExecuted();
		Notice.bEatenByTheKiller = UCataclysmEating::IsBeingEatenBy(System, Notice.Killer);
	}

	++Events->Deaths;

	// WHETHER THE KILLER'S ROWS WERE ACTING, read now, while they still are. See `bWhileTheKillersRowsActed`.
	if (const UCataclysmAbilitySystemComponent* KillersRows =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Notice.Killer)))
	{
		Notice.bWhileTheKillersRowsActed = KillersRows->IsActingOnAnEvent();
	}

	// A DEATH RAISED DURING ANOTHER'S ANNOUNCEMENT WAITS FOR IT, with its own copies of what its notice points at:
	// the victim's record may change before it is heard. Issue #2482. See `NoteDeath`.
	if (Events->DeathsBeingAnnounced > 0)
	{
		const FGameplayTagContainer KillingTags = *Notice.KillingTags;
		const bool bHasSkillTags = Notice.KillingSkillTags != nullptr;
		const FGameplayTagContainer SkillTags = bHasSkillTags ? *Notice.KillingSkillTags : FGameplayTagContainer();
		const TWeakObjectPtr<UCataclysmCombatEvents> Announcer(Events);
		Events->WorkAfterDeaths.Add([Announcer, Notice, KillingTags, bHasSkillTags, SkillTags]()
		{
			if (UCataclysmCombatEvents* Still = Announcer.Get())
			{
				FCataclysmDeathNotice Heard = Notice;
				Heard.KillingTags = &KillingTags;
				Heard.KillingSkillTags = bHasSkillTags ? &SkillTags : nullptr;
				Still->Announce(Heard);
			}
		});
		return;
	}
	Events->Announce(Notice);
}

void UCataclysmCombatEvents::Announce(const FCataclysmDeathNotice& Notice)
{
	// COUNTED WHILE IT IS IN PROGRESS, so work a listener hands over, and a death a listener causes, waits until every
	// listener has heard this death. See `AfterThisDeathIsHeard` and `NoteDeath`.
	++DeathsBeingAnnounced;
	OnDeath.Broadcast(Notice);
	--DeathsBeingAnnounced;
	DoWorkAfterDeaths();
}

void UCataclysmCombatEvents::AfterThisDeathIsHeard(TFunction<void()> Work)
{
	if (!Work)
	{
		return;
	}
	if (DeathsBeingAnnounced == 0)
	{
		Work();
		return;
	}
	WorkAfterDeaths.Add(MoveTemp(Work));
}

void UCataclysmCombatEvents::DoWorkAfterDeaths()
{
	// TAKEN OFF THE LIST BEFORE IT IS DONE, because the work may kill, and that death's own announcement comes
	// back through here. It finds this piece already gone and does whatever is left.
	while (DeathsBeingAnnounced == 0 && !WorkAfterDeaths.IsEmpty())
	{
		const TFunction<void()> Work = MoveTemp(WorkAfterDeaths[0]);
		WorkAfterDeaths.RemoveAt(0);
		Work();
	}
}

void UCataclysmCombatEvents::NoteSkillUsed(AActor* User, const FString& SkillName,
										   const FGameplayTagContainer& SkillTags,
										   ECataclysmAbilitySlot Slot, const FVector* Aim, bool bHasCooldown,
										   bool bOnlySwitchedOn)
{
	// DEATH'S FINAL CURSE IS PAID HERE, BEFORE THE ANNOUNCEMENT AND WHETHER OR NOT ANYTHING LISTENS, 2026-11-24, ahead of
	// its window: "causing them to take damage when using abilities". This is the one place every skill paid for is
	// announced -- the eight shapes, the basic attack and a trap's press -- so one call reaches every use, and the
	// basic attack is told apart by its slot. It does nothing for a user who is not cursed.
	// AND NOTHING FOR AN AURA SWITCHED ON, which is no use of a skill (2026-12-23).
	if (!bOnlySwitchedOn)
	{
		UCataclysmEnemyModifiers::FinalCurseOnSkillUse(User, Slot == ECataclysmAbilitySlot::BasicAttack);
	}

	// AND DEATH'S SHADOW STEP ON A USER WEARING IT: an attack has begun, so it is seen now and for a second after.
	// Issue #2899 (2026-11-26), a player wearing it: every skill used is an attack here, the basic attack included,
	// because the row's "when not attacking" names none. A creature is also revealed by its brain, as before. Nothing for
	// a user not wearing it, and nothing for an aura switched on, which is no attack.
	if (!bOnlySwitchedOn)
	{
		UCataclysmEnemyModifiers::RevealForShadowStep(User);
	}

	UCataclysmCombatEvents* Events = User ? In(User->GetWorld()) : nullptr;
	if (!Events || !Events->OnSkillUsed.IsBound())
	{
		return;
	}

	FCataclysmSkillUsedNotice Notice;
	Notice.User = User;
	Notice.SkillName = FName(*SkillName);
	Notice.SkillTags = &SkillTags;
	Notice.Slot = Slot;
	Notice.Location = User->GetActorLocation();
	Notice.Aim = Aim ? *Aim : Notice.Location;
	Notice.bHasCooldown = bHasCooldown;
	Notice.bOnlySwitchedOn = bOnlySwitchedOn;

	Events->SkillUses += bOnlySwitchedOn ? 0 : 1;
	Events->OnSkillUsed.Broadcast(Notice);
}

void UCataclysmCombatEvents::NoteCreatureAbility(ACataclysmCharacterBase* Creature,
												 int32 AbilityIndex)
{
	UCataclysmCombatEvents* Events = Creature ? In(Creature->GetWorld()) : nullptr;
	if (!Events || !Events->OnSkillUsed.IsBound())
	{
		return;
	}

	FCataclysmSkillUsedNotice Notice;
	Notice.User = Creature;
	Notice.Location = Creature->GetActorLocation();

	// ASKED FOR ONLY WHEN SOMETHING LISTENS, because `EnemyAbilities` answers
	// with a fresh array. A creature's ability has a name and no tags, so the
	// name is all there is to carry.
	const TArray<FCataclysmEnemyAbility> Abilities = Creature->EnemyAbilities();
	if (Abilities.IsValidIndex(AbilityIndex))
	{
		Notice.SkillName = Abilities[AbilityIndex].Name;
	}

	++Events->SkillUses;
	Events->OnSkillUsed.Broadcast(Notice);
}

void UCataclysmCombatEvents::NoteLootTaken(AActor* Taker, const FVector& Where, bool bByHand,
										   bool bMarked, bool bInfested)
{
	UCataclysmCombatEvents* Events = Taker ? In(Taker->GetWorld()) : nullptr;
	if (!Events || !Events->OnLootTaken.IsBound())
	{
		return;
	}

	FCataclysmLootTakenNotice Notice;
	Notice.Taker = Taker;
	Notice.Where = Where;
	Notice.bByHand = bByHand;
	Notice.bMarked = bMarked;
	Notice.bInfested = bInfested;
	Events->OnLootTaken.Broadcast(Notice);
}

void UCataclysmCombatEvents::NoteWarning(const AActor* Source, const bool bOnTheGround)
{
	UCataclysmCombatEvents* Events = Source ? In(Source->GetWorld()) : nullptr;
	if (Events && bOnTheGround)
	{
		++Events->GroundWarnings;
	}
	if (Events && Events->OnWarning.IsBound())
	{
		Events->OnWarning.Broadcast({Source, bOnTheGround});
	}
}

void UCataclysmCombatEvents::NoteCreatureBeginsAttack(const AActor* Creature)
{
	UCataclysmCombatEvents* Events = Creature ? In(Creature->GetWorld()) : nullptr;
	if (Events)
	{
		Events->OnCreatureBeginsAttack.Broadcast(Creature);
	}
}

void UCataclysmCombatEvents::NoteCleansed(AActor* Character)
{
	UCataclysmCombatEvents* Events = Character ? In(Character->GetWorld()) : nullptr;
	if (Events && Events->OnCleansed.IsBound())
	{
		Events->OnCleansed.Broadcast(Character);
	}
}
