// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmWarFervour.h"
#include "AbilitySystem/CataclysmWarCunningLooks.h"
#include "AbilitySystem/CataclysmChanceRolls.h"
// For ON_SCOPE_EXIT, which drains the queued deaths after the depth guard ends.
#include "Misc/ScopeExit.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmNeighbours.h"
#include "AbilitySystem/CataclysmMinion.h"
// For Colossus's Earthquake, cast through the free start (the War weapon skills' slice WS1, issue #2972).
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmDeviceWire.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmPassiveTree.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmVoidAura.h"
// For the blast an action deals from an enemy that died.
#include "AbilitySystem/CataclysmContagion.h"
#include "AbilitySystem/CataclysmAilments.h"
// For the zones a target may stand in, which one target-side condition asks. Ruled 2026-10-06.
#include "AbilitySystem/CataclysmGroundZone.h"
#include "EngineUtils.h"
// For the class resource a scaling bonus counts points of. Issue #980.
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
// For the two ailment chances a condition asks whether this character has at
// all, which is what Spreading Hurt widens. Issue #1718.
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For the minions a scaling bonus counts. Issue #1518.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDetonation.h"
// For Thousand Cuts' move beside the enemy it strikes (the Death trees' slice C6e).
#include "AbilitySystem/CataclysmMovement.h"
// For the damage reduction cap, which a reading counted by a scaling bonus
// stops at, the same cap a hit stops at. Issue #1515.
#include "AbilitySystem/CataclysmDamageCalculation.h"
// For the debuffs a conditional or scaling bonus asks about. Issue #962.
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmSiphon.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmBerserkerStates.h"
// For the cooldown tags and the self buffs a respawn tells apart. Issue #1535.
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmRowAreas.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Animation/AnimInstance.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
// For the skill-used notice a skill trap's press sends, the press being the skill use. Ruled 2026-10-19 (T19).
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "Player/CataclysmPlayerState.h"
// For AbilitySystemOf, which `WithTargetState` uses to read the health of the
// character being hit. Issue #1515. An actor with no ability system is the
// "cannot be read" case the condition refuses on.
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
// For TopUp, which is how a worn row restores a pool: it clamps to the
// maximum, and for health it is the healing path, so the nodes that boost
// healing reach it and the Masochist's rule that healing removes Fervour
// applies to it. Issue #1815.
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmRetaliation.h"
// For whether the character being hit carries a curse the asker laid, which
// `target_carries_your_curse` reads. The demonic tree rework of 2026-11-24.
#include "AbilitySystem/CataclysmRisenImps.h"
// For the health a conditional bonus is judged against. Issue #959.
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Cataclysm.h"
// For the character the nearby enemies are measured from. Issue #1597.
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmEnemyCharacter.h"
// For the nearby enemies a conditional or scaling bonus counts. Issue
// #1597. The lists it keeps are the same ones a creature's target search
// reads, so counting enemies near a character costs no second walk of the
// level.
#include "Character/CataclysmMinionThreat.h"
#include "Character/CataclysmTargetCandidates.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "AbilitySystem/CataclysmTaunt.h"
// For the one spelling of "attack_damage" that ApplyTo records the stat under.
// Issue #958.
#include "Items/CataclysmItem.h"
// For the gear refresh that writes a buff a row drew onto the stat line.
#include "Items/CataclysmEquipmentComponent.h"
// For which dungeon of the empire is being walked, which a kept stack remembers. See `DungeonBeingWalked`.
#include "Dungeon/CataclysmDungeonGameMode.h"
// For a random reachable point near a character. See `TeleportTheWearerRandomly`.
#include "NavigationSystem.h"
// For the swing interval and the swing's gate, which a basic attack's trap is placed by. Ruled 2026-10-21.
#include "AbilitySystem/CataclysmBasicAttack.h"
// For the effect rows a random buff wears, found in the loaded effect table. Issue #2538, batch 2.
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"

UCataclysmAbilitySystemComponent::UCataclysmAbilitySystemComponent()
{
	SetIsReplicatedByDefault(true);
}

const TCHAR* UCataclysmAbilitySystemComponent::AuraSharesImmunitiesStat =
	TEXT("aura_shares_immunities_with_allies");

const TCHAR* UCataclysmAbilitySystemComponent::AllyBuffsRefusedStat = TEXT("ally_buffs_refused");

// The three drawbacks of the new-code drawbacks' slice 1 (2026-12-18). See the header.
const TCHAR* UCataclysmAbilitySystemComponent::OneEnemyPerUseStat = TEXT("one_enemy_per_use");
const TCHAR* UCataclysmAbilitySystemComponent::SameSkillTwiceRefusedStat = TEXT("same_skill_twice_refused");
const TCHAR* UCataclysmAbilitySystemComponent::AimOffsetDegreesStat = TEXT("aim_offset_degrees");

bool UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies(const AActor* Receiver)
{
	const UCataclysmAbilitySystemComponent* ReceiverSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Receiver));
	// THE FALLBACK IS NOUGHT: there is no gameplay attribute, and a character
	// with no such row answers nought. NO TAGS: the row is about every buff,
	// whoever gives it, and the giver's skill is not the receiver's.
	return ReceiverSystem
		&& ReceiverSystem->StatForSkill(FName(AllyBuffsRefusedStat), FGameplayTagContainer(), 0.0f) > 0.0f;
}

void UCataclysmAbilitySystemComponent::GrantImmunity(FName Kind, const UObject* From,
													 float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Kind.IsNone() || Seconds <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	GrantedImmunities.RemoveAll([Now](const FCataclysmGrantedImmunity& Held)
	{
		return Held.UntilSeconds <= Now;
	});
	for (FCataclysmGrantedImmunity& Held : GrantedImmunities)
	{
		if (Held.Kind == Kind && Held.From.Get() == From)
		{
			Held.UntilSeconds = Now + Seconds;
			return;
		}
	}
	FCataclysmGrantedImmunity Granted;
	Granted.Kind = Kind;
	Granted.From = From;
	Granted.UntilSeconds = Now + Seconds;
	GrantedImmunities.Add(Granted);
}

int32 UCataclysmAbilitySystemComponent::RevokeImmunitiesFrom(const UObject* From)
{
	return GrantedImmunities.RemoveAll([From](const FCataclysmGrantedImmunity& Held)
	{
		return Held.From.Get() == From;
	});
}

bool UCataclysmAbilitySystemComponent::HasGrantedImmunityTo(const FString& Effect) const
{
	const UWorld* World = GetWorld();
	if (!World || Effect.IsEmpty())
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	for (const FCataclysmGrantedImmunity& Held : GrantedImmunities)
	{
		if (Held.UntilSeconds <= Now)
		{
			continue;
		}
		const FString Kind = Held.Kind.ToString();
		if (Kind.Equals(Effect, ESearchCase::IgnoreCase)
			|| Kind.Equals(TEXT("CrowdControl"), ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

void UCataclysmAbilitySystemComponent::HoldAuraShare(ECataclysmAuraShareKind Kind, const UObject* From, float Percent,
													 float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Percent <= 0.0f || Seconds <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	PruneLapsedAuraShares();
	for (FCataclysmAuraShare& Held : AuraShares)
	{
		if (Held.Kind == Kind && Held.From.Get() == From)
		{
			Held.Percent = Percent;
			Held.UntilSeconds = Now + Seconds;
			return;
		}
	}
	FCataclysmAuraShare Share;
	Share.Kind = Kind;
	Share.From = From;
	Share.Percent = Percent;
	Share.UntilSeconds = Now + Seconds;
	AuraShares.Add(Share);
}

int32 UCataclysmAbilitySystemComponent::ReleaseAuraSharesFrom(const UObject* From)
{
	// LAPSED NOW RATHER THAN REMOVED, so `HoldsAnyAuraShare` stays true until the next refresh of this character's
	// speed prunes it: a player's speed has no event for a share ending, and removing it here would leave the raised
	// speed standing.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	int32 Released = 0;
	for (FCataclysmAuraShare& Held : AuraShares)
	{
		if (Held.From.Get() == From && Held.UntilSeconds > Now)
		{
			Held.UntilSeconds = Now;
			++Released;
		}
	}
	return Released;
}

float UCataclysmAbilitySystemComponent::AuraSharePercentNow(ECataclysmAuraShareKind Kind) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	float Largest = 0.0f;
	for (const FCataclysmAuraShare& Held : AuraShares)
	{
		if (Held.Kind == Kind && Held.UntilSeconds > Now)
		{
			Largest = FMath::Max(Largest, Held.Percent);
		}
	}
	return Largest;
}

void UCataclysmAbilitySystemComponent::PruneLapsedAuraShares()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	AuraShares.RemoveAll([Now](const FCataclysmAuraShare& Held) { return Held.UntilSeconds <= Now; });
}

int32 UCataclysmAbilitySystemComponent::ClearPendingResummons()
{
	int32 Running = 0;
	if (const UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		for (FTimerHandle& Handle : PendingResummons)
		{
			Running += Timers.IsTimerActive(Handle) ? 1 : 0;
			Timers.ClearTimer(Handle);
		}
	}
	PendingResummons.Reset();
	return Running;
}

int32 UCataclysmAbilitySystemComponent::DisplacementsInWindow() const
{
	const UWorld* World = GetWorld();
	if (!World || LastDisplacedAtSeconds < 0.0f)
	{
		return 0;
	}

	// REPORTED RATHER THAN STORED, so asking does not reset anything. The count
	// held in the field is only meaningful inside the window; outside it the
	// answer is zero, and the field is corrected on the next displacement.
	const float Since = World->GetTimeSeconds() - LastDisplacedAtSeconds;
	return Since > UCataclysmSkillEffects::StunImmunityWindowSeconds
		? 0
		: DisplacementCount;
}

float UCataclysmAbilitySystemComponent::TakeNextDisplacementShare()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// No world means no clock to measure a window against. The full distance
		// is the safe answer: it is what the skill asked for, and halving it
		// would silently shorten a shove in a context that cannot have had a
		// previous one.
		return 1.0f;
	}

	const float Now = World->GetTimeSeconds();

	// THE SAME 5 SECONDS THE STUN IMMUNITY WINDOW USES, read from that constant
	// rather than written again. The design says so in as many words: "It is the
	// stun immunity window, reused rather than a second number to remember." Two
	// copies of a number that measure different things which happen to be equal
	// are exactly the kind that drift with nothing noticing.
	const float Window = UCataclysmSkillEffects::StunImmunityWindowSeconds;

	if (LastDisplacedAtSeconds < 0.0f || Now - LastDisplacedAtSeconds > Window)
	{
		DisplacementCount = 0;
	}

	LastDisplacedAtSeconds = Now;

	// Full, then half, then a quarter. Capped so a target shoved a great many
	// times inside one window cannot shift the exponent past what a float holds;
	// by the thirtieth the distance is far below anything visible anyway.
	const int32 Halvings = FMath::Min(DisplacementCount, 30);
	++DisplacementCount;

	return 1.0f / static_cast<float>(1 << Halvings);
}

void UCataclysmAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag, const FVector* AimAt)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	// A SLOT CONVERTED INTO A SKILL TRAP PLACES ONE AS A PAID USE AND QUEUES NOTHING, so the skill itself is never
	// started from the player. Ruled 2026-10-19 (T5, T19). First, because a slot converted both ways makes a trap (T17).
	if (PressOfASkillTrapSlot(InputTag, AimAt))
	{
		return;
	}

	// A SLOT CONVERTED INTO A SKILL GADGET PLACES OR MOVES ITS GADGET AND QUEUES NOTHING, so the player's skill is
	// never tried: no mana, no cooldown, no lock and no skill-used notice. Ruled 2026-10-16 (S7).
	if (PressOfASkillGadgetSlot(InputTag, AimAt))
	{
		return;
	}

	// WHETHER THE KEY HAS JUST GONE DOWN: the binding calls this on every frame it is held. See `KeysJustDown`.
	bool bWasDown = false;
	SlotKeysDown.Add(InputTag, &bWasDown);
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		// HasTagExact, not HasTag. Slot.Heavy must not be matched by a press of
		// Slot, and a parent tag press must not fire every child. The slot names
		// are flat today, but the tag vocabulary is generated from the workbook
		// and a designer adding Slot.Heavy.Charged later would otherwise make one
		// key press activate two abilities.
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			InputPressedSpecHandles.AddUnique(Spec.Handle);
			// WHICH KEY ASKED, so a refusal can be said once per press of it. See `ProcessAbilityInput`.
			KeyOfPressedSpec.Add(Spec.Handle, InputTag);
			if (!bWasDown)
			{
				KeysJustDown.Add(Spec.Handle);
			}
		}
	}
}

void UCataclysmAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	// THE KEY IS UP, so a refusal of its next press is said again. See `ProcessAbilityInput`.
	SlotKeysRefusalSaid.Remove(InputTag);
	SlotKeysDown.Remove(InputTag);

	// THE KEY IS UP, so the next press of a converted slot may place or move its gadget again. Ruled 2026-10-16 (S7).
	ReleaseOfASkillGadgetSlot(InputTag);
	// AND A TRAP SLOT'S NEXT PRESS MAY PLACE A TRAP AGAIN. Ruled 2026-10-19.
	ReleaseOfASkillTrapSlot(InputTag);

	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			InputReleasedSpecHandles.AddUnique(Spec.Handle);
		}
	}
}

void UCataclysmAbilitySystemComponent::KeepThePress(const FGameplayAbilitySpecHandle Handle, const FString& Name)
{
	// ONLY A KEY THAT HAS JUST GONE DOWN TAKES THE PLACE OF A PRESS THAT WAITS. The owner, 2026-12-12: "Save the latest press", and a key
	// that is held makes no new one. Until 2026-12-23 it counted as pressed again on each frame, and wiped whatever was tapped beside it.
	if (!KeysJustDown.Contains(Handle)
		&& (HasASavedPress() || UCataclysmMovementSkill::ItsOwnKeyWaitsInTheAir(GetAvatarActor())))
	{
		return;
	}
	if (SavedPress != Handle)
	{
		UE_LOG(LogCataclysm, Log, TEXT("PRESS SAVED: %s waits for the skill in use"), *Name);
		UCataclysmMovementSkill::ForgetItsOwnKeyInTheAir(GetAvatarActor());
	}
	SavedPress = Handle;
	SavedPlacing.Reset();
}

bool UCataclysmAbilitySystemComponent::EndAUseNothingWillEnd(const FGameplayAbilitySpecHandle Handle)
{
	const FGameplayAbilitySpec* const Spec = FindAbilitySpecFromHandle(Handle);
	const UCataclysmSkillTemplate* const Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
	if (!Skill || !Spec->IsActive())
	{
		return false;
	}
	const bool bOnlyCounted = !Skill->IsActive();
	if (!bOnlyCounted && !Skill->NothingWillEndThisUse())
	{
		return false;
	}

	++PressesUnanswered;
	const FString Line = bOnlyCounted
		? FString::Printf(TEXT("PRESS UNANSWERED: %s in %s is counted as running and does not run"), *Skill->SkillName,
						  *CataclysmAbilitySlots::Tag(Skill->Slot).ToString())
		: TEXT("PRESS UNANSWERED: ") + Skill->PressUnansweredLine();
	if (GIsAutomationTesting)
	{
		UE_LOG(LogCataclysm, Error, TEXT("%s"), *Line);
	}
	else
	{
		UE_LOG(LogCataclysm, Warning, TEXT("%s"), *Line);
	}

	if (!bOnlyCounted)
	{
		CancelAbilityHandle(Handle);
	}
	if (FGameplayAbilitySpec* const Left = FindAbilitySpecFromHandle(Handle); Left && Left->IsActive())
	{
		const UGameplayAbility* const Instance = Left->GetPrimaryInstance();
		if (Instance && !Instance->IsActive())
		{
			Left->ActiveCount = 0;
			MarkAbilitySpecDirty(*Left);
		}
	}
	return true;
}

void UCataclysmAbilitySystemComponent::EndUsesNothingWillEnd(const FGameplayAbilitySpecHandle Asked)
{
	EndAUseNothingWillEnd(Asked);
	if (!WholeRunsInUse.IsEmpty())
	{
		for (const FGameplayAbilitySpecHandle& Running : WholeRunsInUse.Array())
		{
			EndAUseNothingWillEnd(Running);
		}
	}
}

void UCataclysmAbilitySystemComponent::ProcessAbilityInput()
{
	TArray<FGameplayAbilitySpecHandle> ToActivate;
	ToActivate.Reserve(InputPressedSpecHandles.Num());

	// A USE THAT NOTHING IS LEFT TO END ENDS AS A KEY ASKS FOR IT, or for a skill that waits for it.
	if (!InputPressedSpecHandles.IsEmpty() || SavedPress.IsValid())
	{
		EndUsesNothingWillEnd();
	}

	for (const FGameplayAbilitySpecHandle& Handle : InputPressedSpecHandles)
	{
		EndAUseNothingWillEnd(Handle);
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (!Spec || !Spec->Ability)
		{
			continue;
		}

		Spec->InputPressed = true;

		// A HELD KEY IS NO PRESS OF AN AURA, neither to switch it on nor off (`AnswersOnlyAFreshPress`). A press kept for a
		// leap's landing is one, whether or not its key is still down.
		if (const UCataclysmSkillTemplate* const Switched = Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance());
			Switched && !KeysJustDown.Contains(Handle) && SavedPress != Handle && Switched->AnswersOnlyAFreshPress(this))
		{
			continue;
		}

		if (Spec->IsActive())
		{
			// IN THE AIR OF A LEAP ONLY THE LEAP'S OWN KEY IS ANSWERED. Another running skill's second press, a thrown knife gone to or a
			// lance recalled, is kept for the landing as any other key's, and only when the key has just gone down: a held one asks for nothing.
			const UCataclysmMovementSkill* const Leap = Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance());
			if (UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()) && !(Leap && Leap->bInTheAir))
			{
				if (KeysJustDown.Contains(Handle))
				{
					KeepThePress(Handle, GetNameSafe(Spec->GetPrimaryInstance()));
				}
				continue;
			}
			// ANSWERED NOW, so not once more below.
			if (SavedPress == Handle)
			{
				ForgetTheSavedPress();
			}
			// Already running. Tell it the key went down again rather than
			// starting a second copy, which is what an ability that reacts to a
			// second press while active -- a charge, a stance -- needs.
			AbilitySpecInputPressed(*Spec);
		}
		else
		{
			ToActivate.AddUnique(Handle);
		}
	}

	// THE SAVED PRESS IS TRIED FIRST, ON THE FIRST FRAME NOTHING KEEPS IT WAITING, before any press made this frame. The
	// owner, 2026-12-12: "Save the latest press (Recommended)": the last skill pressed while another was in use fires
	// when that use ends, and pays nothing until then. A pause or a stun keeps it (this function is not called on
	// those frames); a death and the controller letting go of the pawn forget it (`ForgetTheSavedPress`).
	FGameplayAbilitySpecHandle WaitedToStart;
	if (SavedPress.IsValid())
	{
		FGameplayAbilitySpec* const Waiting = FindAbilitySpecFromHandle(SavedPress);
		if (!Waiting)
		{
			ForgetTheSavedPress();
		}
		// A RUNNING SKILL'S SECOND PRESS, KEPT IN THE AIR: told to it as a tap, for its key is up by now. One still down was answered above.
		else if (Waiting->IsActive() && !UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()))
		{
			const FGameplayAbilitySpecHandle Handle = SavedPress;
			ForgetTheSavedPress();
			AbilitySpecInputPressed(*Waiting);
			if (FGameplayAbilitySpec* const Told = FindAbilitySpecFromHandle(Handle))
			{
				Told->InputPressed = false;
				if (Told->IsActive())
				{
					AbilitySpecInputReleased(*Told);
				}
			}
		}
		// NOR WHILE ITS OWN CHARGE DELAY RUNS, which would refuse it once tried and lose it. It stays saved. NOR IN THE AIR of a leap,
		// which keeps the gadget skills of a Field Engineer waiting too.
		else if (!ASkillInUseBlocks(SavedPress) && !SavedPressIsInsideItsChargeDelay()
				 && !UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()))
		{
			ToActivate.Remove(SavedPress);
			ToActivate.Insert(SavedPress, 0);
			WaitedToStart = SavedPress;
			ForgetTheSavedPress();
		}
	}

	// AND A TRAP OR A GADGET WHOSE KEY WENT DOWN IN THE AIR.
	PlaceWhatWasKeptForTheLanding();

	for (const FGameplayAbilitySpecHandle& Handle : ToActivate)
	{
		// NOT TWO USES OF A SKILL WITH CHARGES INSIDE THE DELAY BETWEEN THEM, held key or fresh press. The owner,
		// 2026-12-12: "it's fine if the player wants to hold down an ability to cast it off cooldown. But there should
		// be some kind of internal delay between presses for things with multiple charges." A key is pressed again on
		// every frame it is held, and Grapple, whose pull then ended in the frame it started, spent three uses on three frames
		// in a row. Asked before the skill is tried, so before its charges and the borrowed step, which would otherwise
		// let the frame after the last charge borrow a use; and asked here rather than in `CheckCooldown`, so a use no
		// key made is not held to it. The key's slot, which keys the charges. See `SkillChargeDelaySecondsLeft`.
		const FGameplayAbilitySpec* Trying = FindAbilitySpecFromHandle(Handle);
		const UCataclysmGameplayAbility* Ability = Trying
			? Cast<UCataclysmGameplayAbility>(Trying->GetPrimaryInstance()
												  ? Trying->GetPrimaryInstance() : Trying->Ability.Get())
			: nullptr;
		const bool bInsideTheDelay = Ability && SkillChargeDelaySecondsLeft(Ability->Slot) > 0.0f;

		// ONE ACTIVE SKILL AT A TIME. The owner, 2026-12-12: "all abilities should be prevented from being used while
		// another ability is in use", and "Movement and aura (Recommended)": a movement skill and an aura may be used
		// at any time, and every other skill waits. A press that must wait is saved, replacing any press saved before
		// it, and is not tried: it pays nothing now. The basic attack waits in `ACataclysmPlayerController::TrySwingAt`.
		const UCataclysmSkillTemplate* Pressed = Cast<UCataclysmSkillTemplate>(Ability);
		// AND EVERY SKILL WAITS FOR A LEAP TO LAND, and for a charge of the same length to arrive, a movement skill, an aura and a Field Engineer's gadget too: 0.3 seconds (2026-12-23).
		if (Pressed && (UCataclysmMovementSkill::IsInTheAir(GetAvatarActor())
						|| (ASkillInUseBlocks(Handle) && !Pressed->NeverWaitsForAnotherSkill())))
		{
			KeepThePress(Handle, Pressed->SkillName);
			continue;
		}
		// NOR DOES A HELD KEY BEGIN ITS SKILL AGAIN INSIDE THAT SKILL'S OWN SWING WHILE ANOTHER SKILL'S PRESS WAITS FOR IT. A cooldown no
		// longer than the swing let it, each time before the swing was over, and the other key stayed without an answer: Thrown Axe
		// beside a Heavy, three uses in a row (2026-12-24). When nobody waits it begins as its cooldown ends, as before.
		if (Pressed && SavedPress.IsValid() && SavedPress != Handle && !KeysJustDown.Contains(Handle)
			&& !Pressed->NeverWaitsForAnotherSkill())
		{
			const UWorld* const World = GetWorld();
			const float* const ItsOwnEnds = SwingsInUse.Find(Handle);
			if (World && ItsOwnEnds && World->GetTimeSeconds() < *ItsOwnEnds)
			{
				continue;
			}
		}

		// Remote activation is left on, which is what makes this work off the
		// server. Abilities in this project default to ServerInitiated, and the
		// engine turns a client's TryActivateAbility on such an ability into a
		// server remote call rather than refusing it. With it off, every ability
		// press on a client would be silently dropped.
		if (bInsideTheDelay || !TryActivateAbility(Handle, /*bAllowRemoteActivation=*/true))
		{
			// A REFUSED PRESS SAYS WHY, WITH EVERY CHECK'S FIGURES. Issue #2801: "subjugate constantly says I can't
			// use it even when I have enough resources and it's off cd", and no check that refuses a press wrote
			// anything, so the play log could not say which one did. Once per press, at `Log`, which is what a play
			// log holds. THIS SAID "ONCE PER FRESH PRESS" WHILE EVERY FRAME OF A HELD KEY ARRIVED HERE, so a held key
			// wrote one line a frame (Grapple's and Bolt Turret's, in the owner's logs of 2026-12-12); since then
			// `SlotKeysRefusalSaid` makes it true. Never for the basic attack. The granted instance, not the class default
			// object, holds the skill's name and row; see `UCataclysmSkillBar::Read`.
			const FGameplayAbilitySpec* Refused = FindAbilitySpecFromHandle(Handle);
			const UCataclysmSkillTemplate* Skill = Refused
				? Cast<UCataclysmSkillTemplate>(Refused->GetPrimaryInstance()
													? Refused->GetPrimaryInstance() : Refused->Ability.Get())
				: nullptr;
			// ONCE PER PRESS: the first refused frame of a held key says why, and the rest of that press says nothing,
			// until the key comes up (`AbilityInputTagReleased`). A held key that casts, waits out its cooldown and
			// casts again is still one press, so it says why once.
			const FGameplayTag* Key = KeyOfPressedSpec.Find(Handle);
			const bool bSaidThisPress = Key && SlotKeysRefusalSaid.Contains(*Key);
			if (Skill && Skill->GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack && !bSaidThisPress)
			{
				UE_LOG(LogCataclysm, Log, TEXT("PRESS REFUSED: %s"), *Skill->PressRefusalLine(this));
				++PressRefusalsSaid;
				if (Key)
				{
					SlotKeysRefusalSaid.Add(*Key);
				}
			}
		}
		// AND WHAT WAITED FOR ITS END, #2472.
		ActOnWhatWaitedForTheAbilityList();
	}

	// ONE THAT WAITED AND WHOSE KEY CAME UP MEANWHILE IS TOLD SO AS IT STARTS, for no release will come: a tapped Shard Rain
	// (2026-12-23), or any other skill that goes on until its key is let go, would otherwise start as one that is held.
	if (FGameplayAbilitySpec* Waited = FindAbilitySpecFromHandle(WaitedToStart);
		Waited && Waited->IsActive() && !Waited->InputPressed)
	{
		AbilitySpecInputReleased(*Waited);
	}

	for (const FGameplayAbilitySpecHandle& Handle : InputReleasedSpecHandles)
	{
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (!Spec || !Spec->Ability)
		{
			continue;
		}

		Spec->InputPressed = false;

		if (Spec->IsActive())
		{
			AbilitySpecInputReleased(*Spec);
		}
	}

	InputPressedSpecHandles.Reset();
	InputReleasedSpecHandles.Reset();
	KeyOfPressedSpec.Reset();
	KeysJustDown.Reset();
}

void UCataclysmAbilitySystemComponent::ClearAbilityInput()
{
	// Release anything currently held before dropping the record, so an ability
	// waiting on a key release is not left waiting forever.
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.InputPressed)
		{
			Spec.InputPressed = false;

			if (Spec.IsActive())
			{
				AbilitySpecInputReleased(Spec);
			}
		}
	}

	InputPressedSpecHandles.Reset();
	InputReleasedSpecHandles.Reset();
	KeyOfPressedSpec.Reset();
	KeysJustDown.Reset();
}

void UCataclysmAbilitySystemComponent::ForgetHeldSlotKeys()
{
	// NO RELEASE WILL COME for a key held as the pawn is let go, so the record that its press already said why it was
	// refused would outlast it, and the next press of that key would say nothing. See `ProcessAbilityInput`.
	SlotKeysRefusalSaid.Reset();
	// NOR WOULD IT COUNT AS A KEY THAT HAS JUST GONE DOWN.
	SlotKeysDown.Reset();
}

FGameplayAbilitySpecHandle UCataclysmAbilitySystemComponent::GiveAbilityInSlot(
	TSubclassOf<UGameplayAbility> AbilityClass,
	ECataclysmAbilitySlot Slot,
	int32 Level,
	UObject* SourceObject)
{
	if (!IsValid(AbilityClass))
	{
		return FGameplayAbilitySpecHandle();
	}

	// Granting is server-only, exactly as UCataclysmAbilitySet requires. On a
	// client this would appear to work and then have no effect, so it returns an
	// invalid handle the caller can notice instead.
	if (!IsOwnerActorAuthoritative())
	{
		return FGameplayAbilitySpecHandle();
	}

	const FGameplayTag SlotTag = CataclysmAbilitySlots::Tag(Slot);
	if (!SlotTag.IsValid())
	{
		// A slot of None has no key and no tag, so a granted ability would sit
		// there unreachable. Refusing is better than granting something no input
		// can ever reach.
		return FGameplayAbilitySpecHandle();
	}

	FGameplayAbilitySpec Spec(AbilityClass, Level);
	Spec.SourceObject = SourceObject;
	Spec.GetDynamicSpecSourceTags().AddTag(SlotTag);

	const FGameplayAbilitySpecHandle Handle = GiveAbility(Spec);

	// STAMPED ON THE INSTANCE, AND NOTHING DID THIS BEFORE. Adding the slot TAG
	// is what lets a key press find the ability; setting the slot PROPERTY is
	// what lets the ability find its own numbers. Issue #155 put the cooldown,
	// the mana cost and the damage multiplier in a table keyed by slot, and
	// UCataclysmGameplayAbility reads them from `Slot` -- which stayed at None
	// on every granted ability, so all three read as zero.
	//
	// Nothing reported it because a slot with no row logs a warning at Verbose
	// and returns zeros, and the only ability that existed was the placeholder,
	// which spends nothing and waits for nothing anyway.
	// Cataclysm.Skills.UsingASkillSpendsManaAndStartsItsCooldown fails without
	// this line.
	if (FGameplayAbilitySpec* Granted = FindAbilitySpecFromHandle(Handle))
	{
		if (UCataclysmGameplayAbility* Instance =
				Cast<UCataclysmGameplayAbility>(Granted->GetPrimaryInstance()))
		{
			Instance->Slot = Slot;
		}
		else if (UCataclysmGameplayAbility* Shared =
					Cast<UCataclysmGameplayAbility>(Granted->Ability))
		{
			// A non-instanced ability has no per-grant object to write to, so
			// this writes the class default and two grants into different slots
			// would fight. Every ability in this project is InstancedPerActor,
			// which is why that is a warning rather than a supported path.
			UE_LOG(LogCataclysm, Warning,
				TEXT("%s is not instanced, so its slot is being written on the "
					 "class default. Two weapons granting it into different "
					 "slots will disagree."), *Shared->GetName());
			Shared->Slot = Slot;
		}
	}

	return Handle;
}

// ==========================================================================
// The three-bucket stat pipeline's modifiers
// ==========================================================================

int32 UCataclysmAbilitySystemComponent::AddStatModifier(
	const FCataclysmStatModifier& Modifier)
{
	// REFUSED HERE RATHER THAN IGNORED AT EVALUATION TIME. Accumulate skips a
	// More multiplier from a source that may not grant one and counts it in
	// RejectedMoreCount, which is right for gear the player is wearing: the
	// character sheet can then say a modifier is doing nothing. A skill asking
	// for one it is not allowed is a mistake in the skill, and returning an
	// invalid handle is what makes it visible at the point it is made.
	const FString Refusal = UCataclysmStatPipeline::ValidateModifier(Modifier);
	if (!Refusal.IsEmpty())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s refused a stat modifier: %s"),
			*GetNameSafe(GetOwner()), *Refusal);
		return 0;
	}

	const int32 Handle = NextStatModifierHandle++;
	StatModifiers.Add(Modifier);
	StatModifierHandles.Add(Handle);
	return Handle;
}

float UCataclysmAbilitySystemComponent::StatForSkill(
	FName Stat, const FGameplayTagContainer& SkillTags, float Fallback,
	float SkillHealthCostPercent, const FCataclysmBlowContext& Blow,
	float MetresMovedBeforeBlow, float TargetDistanceMetres,
	bool bTargetIsStaggered, const AActor* Target,
	int32 EnemiesStruckTogether, float MetresCharged,
	float ChargeRangeMetres) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		// NOTHING WAS RECORDED FOR THIS STAT, which is ordinary rather than a
		// fault: an enemy's ability system is never given a character stat line,
		// and a player's has none until the first refresh. The caller's own
		// attribute read is the right answer in both cases.
		return Fallback;
	}

	// THE WHOLE LIST THROUGH ONE PIPELINE PASS, rather than the scoped part
	// applied on top of a finished attribute. Increases have to sum into one
	// bracket: a base of 100 carrying an unscoped +50% and a scoped +50% is 200
	// through one pass and 225 through two. FCataclysmStatInputs quotes the
	// design's own words on it.
	return UCataclysmStatPipeline::Evaluate(
			   Inputs->Base, Inputs->Modifiers, SkillTags,
			   WithEnemiesInReach(
				   Inputs->Modifiers,
				   WithTargetState(
					   Inputs->Modifiers, Target,
					   CurrentConditions(SkillHealthCostPercent, Blow,
										 MetresMovedBeforeBlow,
										 TargetDistanceMetres,
										 bTargetIsStaggered,
										 EnemiesStruckTogether,
										 MetresCharged,
										 ChargeRangeMetres)))).Final;
}

bool UCataclysmAbilitySystemComponent::StatBreakdownForSkill(
	FName Stat, const FGameplayTagContainer& SkillTags,
	FCataclysmStatBreakdown& Out) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		return false;
	}

	// EXACTLY WHAT `StatForSkill` RUNS WITH EVERY DEFAULT, written out, so the
	// two cannot answer differently for the same stat. A test compares them.
	Out = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Inputs->Modifiers, SkillTags,
		WithEnemiesInReach(
			Inputs->Modifiers,
			WithTargetState(
				Inputs->Modifiers, /*Target=*/nullptr,
				CurrentConditions(/*SkillHealthCostPercent=*/-1.0f,
								  FCataclysmBlowContext(),
								  /*MetresMovedBeforeBlow=*/-1.0f,
								  /*TargetDistanceMetres=*/-1.0f,
								  /*bTargetIsStaggered=*/false,
								  /*EnemiesStruckTogether=*/-1))));
	return true;
}

float UCataclysmAbilitySystemComponent::StatAppliedTo(
	FName Stat, const FGameplayTagContainer& SkillTags, float Figure) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		// NOTHING RECORDED FOR THIS STAT, so the figure stands as it came in.
		// That is every enemy, and a player before its first refresh.
		return Figure;
	}

	// THE CALLER'S FIGURE IS THE BASE, and `Inputs->Base` is deliberately not
	// added to it: the recorded base belongs to a stat the character holds, and
	// this asks about a figure the caller holds. See the header.
	return UCataclysmStatPipeline::Evaluate(Figure, Inputs->Modifiers, SkillTags,
											CurrentConditions())
		.Final;
}

float UCataclysmAbilitySystemComponent::MaximumEnergyShield() const
{
	const FGameplayAttribute Maximum =
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute();

	// THE ATTRIBUTE-SET CHECK IS NOT OPTIONAL. Reading an attribute whose set
	// the component does not hold raises an engine ensure rather than answering
	// zero, and plenty of ability systems in this game have no vital set.
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}

	// THE ATTRIBUTE PLUS WHAT THE REFRESH COULD NOT FOLD INTO IT, so a scaled
	// row reaches play, nothing written straight to the attribute is lost, and
	// no unconditioned row is counted twice. Until 2026-09-23 this ran every row
	// over the attribute through `StatAppliedTo`, which applied the flat rows and
	// increases already inside it a second time. The helper's header says how.
	return AttributePlusWhatWasNotFolded(FName(TEXT("max_energy_shield")),
										 GetNumericAttribute(Maximum));
}

const TCHAR* UCataclysmAbilitySystemComponent::HealthReservedStat = TEXT("health_reserved");
const TCHAR* UCataclysmAbilitySystemComponent::HealthReservedPercentStat =
	TEXT("health_reserved_percent");

float UCataclysmAbilitySystemComponent::HealthReservedByRows() const
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}

	// ASKED WITH NO TAGS AND A FIGURE OF NOUGHT, so each is exactly what its rows
	// add: the points summed, the share summed, each with the character's state,
	// which is what lets "each minion" count the minions held now.
	const float Points =
		StatAppliedTo(FName(HealthReservedStat), FGameplayTagContainer(), 0.0f);
	const float Share =
		StatAppliedTo(FName(HealthReservedPercentStat), FGameplayTagContainer(), 0.0f);
	return Points + GetNumericAttribute(Maximum) * Share / 100.0f;
}

float UCataclysmAbilitySystemComponent::HealthReserved() const
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}

	// AT LEAST ONE POINT STAYS UNRESERVED, so "99% reserved" on a small maximum,
	// or four minions at 500 each, never leaves a character that cannot hold any
	// health at all. A judgement under the owner's delegation, 2026-09-30.
	// AND WHAT AURAS HOLD UNDER WATER TO BLOOD, ruled 2026-11-27: with no mana pool an aura reserves health, as every
	// cost converts (`UCataclysmGameplayAbility::CostPool`). The same PERCENTAGE of maximum health since 2026-12-21.
	return FMath::Clamp(HealthReservedByRows() + HealthReservedByAuras(), 0.0f,
						FMath::Max(0.0f, GetNumericAttribute(Maximum) - 1.0f));
}

void UCataclysmAbilitySystemComponent::HoldAuraReservation(const UObject* Holder, FGameplayAbilitySpecHandle Handle,
														   float Amount, bool bFromHealth)
{
	if (!Holder)
	{
		return;
	}
	ReleaseAuraReservation(Holder);
	if (Amount <= 0.0f)
	{
		return;
	}
	FAuraReservation& Held = AuraReservations.AddDefaulted_GetRef();
	Held.Holder = Holder;
	Held.Handle = Handle;
	Held.Amount = Amount;
	Held.bFromHealth = bFromHealth;

	// THE EXCESS IS LOST AT ONCE, as a Fervour reserve's is.
	if (bFromHealth)
	{
		HoldHealthToUnreserved();
	}
	else
	{
		HoldManaToUnreserved();
	}
}

void UCataclysmAbilitySystemComponent::ReleaseAuraReservation(const UObject* Holder)
{
	// AND ANY HOLD WHOSE HOLDER IS GONE, which can no longer release its own.
	AuraReservations.RemoveAll([Holder](const FAuraReservation& Held)
	{
		return !Held.Holder.IsValid() || Held.Holder.Get() == Holder;
	});
}

int32 UCataclysmAbilitySystemComponent::RepriceAuraReservations()
{
	if (AuraReservations.IsEmpty())
	{
		return 0;
	}
	// EACH HOLD ASKED AGAIN, by the ability that holds it, the way it was asked at switch-on: its designed slot's
	// figure, its skill's level now, the reduction rows now, the maximum now. AND THE POOL AGAIN, so Water to Blood
	// taken or given up moves the hold to the pool every cost of the character now comes from.
	const bool bHealthPool = UCataclysmSkillTemplate::ManaPoolBecomesHealth(this);
	for (FAuraReservation& Held : AuraReservations)
	{
		if (const UCataclysmGameplayAbility* Ability = Cast<const UCataclysmGameplayAbility>(Held.Holder.Get()))
		{
			Held.Amount = Ability->ManaReservationFor(this);
			Held.bFromHealth = bHealthPool;
		}
	}
	const int32 LetGo = ReleaseAurasThatNoLongerFit();
	HoldManaToUnreserved();
	HoldHealthToUnreserved();
	return LetGo;
}

TArray<const UObject*> UCataclysmAbilitySystemComponent::AuraReservationHolders() const
{
	TArray<const UObject*> Holders;
	for (const FAuraReservation& Held : AuraReservations)
	{
		if (const UObject* Holder = Held.Holder.Get())
		{
			Holders.AddUnique(Holder);
		}
	}
	return Holders;
}

float UCataclysmAbilitySystemComponent::AuraReservationOf(const UObject* Holder) const
{
	const FAuraReservation* Held = AuraReservations.FindByPredicate([Holder](const FAuraReservation& Each)
	{
		return Holder && Each.Holder.Get() == Holder;
	});
	return Held ? Held->Amount : 0.0f;
}

bool UCataclysmAbilitySystemComponent::HoldsAuraReservation(const UObject* Holder) const
{
	return Holder && AuraReservations.ContainsByPredicate([Holder](const FAuraReservation& Held)
	{
		return Held.Holder.Get() == Holder;
	});
}

float UCataclysmAbilitySystemComponent::SumOfAuraReservations(bool bFromHealth) const
{
	float Sum = 0.0f;
	for (const FAuraReservation& Held : AuraReservations)
	{
		if (Held.Holder.IsValid() && Held.bFromHealth == bFromHealth)
		{
			Sum += Held.Amount;
		}
	}
	return Sum;
}

float UCataclysmAbilitySystemComponent::HealthReservedByAuras() const
{
	return SumOfAuraReservations(/*bFromHealth=*/true);
}

float UCataclysmAbilitySystemComponent::ManaReserved() const
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxManaAttribute();
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}
	return FMath::Clamp(SumOfAuraReservations(/*bFromHealth=*/false), 0.0f,
						FMath::Max(0.0f, GetNumericAttribute(Maximum)));
}

float UCataclysmAbilitySystemComponent::UnreservedMaximumMana() const
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxManaAttribute();
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, GetNumericAttribute(Maximum) - ManaReserved());
}

void UCataclysmAbilitySystemComponent::HoldManaToUnreserved()
{
	const FGameplayAttribute Mana = UCataclysmVitalAttributeSet::GetManaAttribute();
	if (!HasAttributeSetForAttribute(Mana))
	{
		return;
	}
	const float Ceiling = UnreservedMaximumMana();
	if (GetNumericAttribute(Mana) > Ceiling)
	{
		SetNumericAttributeBase(Mana, Ceiling);
	}
}

int32 UCataclysmAbilitySystemComponent::ReleaseAurasThatNoLongerFit()
{
	int32 Cancelled = 0;
	for (const bool bFromHealth : {false, true})
	{
		const FGameplayAttribute Maximum = bFromHealth ? UCataclysmVitalAttributeSet::GetMaxHealthAttribute()
													   : UCataclysmVitalAttributeSet::GetMaxManaAttribute();
		if (!HasAttributeSetForAttribute(Maximum))
		{
			continue;
		}
		// HEALTH KEEPS ONE POINT UNRESERVED, as `HealthReserved` holds it; mana may be reserved whole.
		// AND WHAT WORN ROWS RESERVE OF HEALTH IS NOT ROOM FOR AN AURA, ruled 2026-12-21 by the coordinating session:
		// "80%-99% of your health is reserved" refused an aura switched on after it, and an aura already on stayed on
		// beside it and left one point of health. Now both orders end with the aura off.
		const float ByRows = bFromHealth ? HealthReservedByRows() : 0.0f;
		const float Room = GetNumericAttribute(Maximum) - ByRows - (bFromHealth ? 1.0f : 0.0f);
		while (SumOfAuraReservations(bFromHealth) > Room + KINDA_SMALL_NUMBER)
		{
			const int32 Newest = AuraReservations.FindLastByPredicate([bFromHealth](const FAuraReservation& Held)
			{
				return Held.Holder.IsValid() && Held.bFromHealth == bFromHealth;
			});
			if (Newest == INDEX_NONE)
			{
				break;
			}
			const FAuraReservation Held = AuraReservations[Newest];
			// THE HOLD GOES FIRST, so an aura whose end does not reach its own release cannot hold this loop.
			AuraReservations.RemoveAt(Newest);
			// SAID, at `Log`, because nothing else on screen says why an aura went out. Ruled 2026-11-27.
			UE_LOG(LogCataclysm, Log,
				   TEXT("AURA LET GO: %s's %s no longer fits: its auras reserve %.1f %s with this one, of a maximum of "
						"%.1f of which worn rows reserve %.1f."),
				   *GetNameSafe(GetOwner()), *GetNameSafe(Held.Holder.Get()), SumOfAuraReservations(bFromHealth) + Held.Amount,
				   bFromHealth ? TEXT("health") : TEXT("mana"), GetNumericAttribute(Maximum), ByRows);
			CancelAbilityHandle(Held.Handle);
			++Cancelled;
		}
	}
	return Cancelled;
}

float UCataclysmAbilitySystemComponent::UnreservedMaximumHealth() const
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}
	return GetNumericAttribute(Maximum) - HealthReserved();
}

void UCataclysmAbilitySystemComponent::HoldHealthToUnreserved()
{
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	if (!HasAttributeSetForAttribute(Health))
	{
		return;
	}
	const float Ceiling = UnreservedMaximumHealth();
	if (GetNumericAttribute(Health) > Ceiling)
	{
		SetNumericAttributeBase(Health, Ceiling);
	}
}

float UCataclysmAbilitySystemComponent::MaximumClassResource() const
{
	const FGameplayAttribute Maximum =
		UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute();

	// THE ATTRIBUTE-SET CHECK IS NOT OPTIONAL, for the reason
	// `MaximumEnergyShield` gives: reading an attribute whose set the component
	// does not hold raises an engine ensure, and every enemy in the game has no
	// class resource set.
	if (!HasAttributeSetForAttribute(Maximum))
	{
		return 0.0f;
	}

	// THE SAME HELPER AS THE SHIELD'S LOOKUP ABOVE, for its reasons. Room for
	// One More's flat +30 and the increased-maximum-Fervour points are already
	// inside the attribute; Vessel's scaled row is not, and is all this adds.
	return AttributePlusWhatWasNotFolded(FName(TEXT("class_resource")),
										 GetNumericAttribute(Maximum));
}

float UCataclysmAbilitySystemComponent::AttributePlusWhatWasNotFolded(
	FName Stat, float Attribute) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		// NOTHING RECORDED, SO THE ATTRIBUTE IS THE WHOLE ANSWER.
		return Attribute;
	}

	// WHAT THE REFRESH WROTE, WORKED OUT AGAIN RATHER THAN REMEMBERED: the same
	// line, no skill tags and a default reading, which is exactly the call
	// `UCataclysmPlayerClassStats::ApplyTo` makes. Taken from the same list as
	// the figure below, so a character whose rows are all unconditioned gets a
	// difference of exactly nothing.
	const float Folded = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
		FCataclysmStatConditions()).Final;

	// AND WHAT THE LINE COMES TO WITH THE CHARACTER'S READINGS NOW.
	const float Now = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
		CurrentConditions()).Final;

	return Attribute + (Now - Folded);
}

float UCataclysmAbilitySystemComponent::AttributeWithWhatWasNotFolded(
	FName Stat, float Attribute) const
{
	// THE HELPER ITSELF, UNCHANGED. Ruled 2026-10-18: a public door to it rather
	// than the helper made public.
	return AttributePlusWhatWasNotFolded(Stat, Attribute);
}

float UCataclysmAbilitySystemComponent::AttackDamageIncreasesForSkill(
	const FGameplayTagContainer& SkillTags,
	float SkillHealthCostPercent, float MetresMovedBeforeBlow,
	float TargetDistanceMetres, bool bTargetIsStaggered,
	const AActor* Target, int32 EnemiesStruckTogether,
	float MetresCharged, float ChargeRangeMetres) const
{
	// THE SAME KEY `UCataclysmPlayerClassStats::ApplyTo` RECORDED IT UNDER, and
	// the shared constant rather than a second spelling of the name, because a
	// name that does not match falls back silently and reads as a character with
	// no increases rather than as a fault.
	const FCataclysmStatInputs* Inputs =
		StatInputs.Find(FName(UCataclysmItemModifiers::AttackDamageStat));
	if (!Inputs)
	{
		// NOTHING RECORDED, so the stored figure is the whole answer. Ordinary
		// for an enemy, whose attack damage is written straight onto the
		// attribute, and for a player before its first stat refresh.
		return AttackDamageIncreases;
	}

	// PERCENTAGE POINTS OUT OF THE PIPELINE AND A FRACTION OUT OF HERE, which is
	// the conversion issue #963 was about. The two figures a hit uses have to be
	// in the same units or one cannot be undone and the other applied.
	return UCataclysmStatPipeline::Evaluate(
			   Inputs->Base, Inputs->Modifiers, SkillTags,
			   WithEnemiesInReach(
				   Inputs->Modifiers,
				   WithTargetState(
					   Inputs->Modifiers, Target,
					   CurrentConditions(SkillHealthCostPercent,
										 FCataclysmBlowContext(),
										 MetresMovedBeforeBlow,
										 TargetDistanceMetres,
										 bTargetIsStaggered,
										 EnemiesStruckTogether,
										 MetresCharged,
										 ChargeRangeMetres))))
			   .SumOfIncreases / 100.0f;
}

float UCataclysmAbilitySystemComponent::IncreasesForStat(
	FName Stat, const FGameplayTagContainer& Tags, const AActor* AskingMinion) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		// NOTHING RECORDED FOR THIS STAT. Ordinary rather than a fault: an
		// enemy's ability system is never given a character stat line, and a
		// player's has none until the first refresh. Nothing recorded means
		// nothing to add.
		return 0.0f;
	}

	// PERCENTAGE POINTS OUT OF THE PIPELINE AND A FRACTION OUT OF HERE, the same
	// conversion `AttackDamageIncreasesForSkill` makes and for the same reason:
	// `SumOfIncreases` is 25 for +25% and every caller wants 0.25.
	//
	// THE BASE IS NOT READ AND MUST NOT BE. A stat reaching this function has no
	// base by definition, so `Evaluate(...).Final` would be zero. Only the
	// increases are asked for.
	FCataclysmStatConditions State = WithEnemiesInReach(Inputs->Modifiers, CurrentConditions());
	// AND A GADGET ASKING, ITS OWN READINGS, as `MultiplierForStatAgainst` fills them. The Saboteur tree edit, 2026-12-21.
	if (const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(AskingMinion))
	{
		Gadget->FillGadgetReadings(State);
	}
	return UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers, Tags, State).SumOfIncreases / 100.0f;
}

bool UCataclysmAbilitySystemComponent::RaisesAWholeSpellHit(const FCataclysmStatModifier& Row)
{
	return Row.bStandsAlone && Row.Bucket == ECataclysmStatBucket::Increased;
}

void UCataclysmAbilitySystemComponent::SpellDamagePartsForSkill(
	const FGameplayTagContainer& SkillTags, float Fallback, float SkillHealthCostPercent, float TargetDistanceMetres,
	bool bTargetIsStaggered, const AActor* Target, int32 EnemiesStruckTogether, float MetresCharged,
	float ChargeRangeMetres, float& OutAdded, float& OutWholeHitIncreases) const
{
	OutAdded = FMath::Max(0.0f, Fallback);
	OutWholeHitIncreases = 0.0f;

	const FCataclysmStatInputs* Inputs = StatInputs.Find(FName(TEXT("spell_damage")));
	if (!Inputs)
	{
		// NOTHING RECORDED, so the caller's attribute is the whole answer, as `StatForSkill` answers it.
		return;
	}

	// THE STATE `StatForSkill` BUILDS FOR `UCataclysmSkillEffects::SpellDamageOf`, fact for fact: the skill's cost, no
	// blow context and no metres moved before the blow, the target's distance, stagger and ailments, the count struck
	// and the charge. Built from the WHOLE line, so a row reading the enemies in reach is judged as it was.
	const FCataclysmStatConditions State = WithEnemiesInReach(
		Inputs->Modifiers,
		WithTargetState(
			Inputs->Modifiers, Target,
			CurrentConditions(SkillHealthCostPercent, FCataclysmBlowContext(),
							  /*MetresMovedBeforeBlow=*/-1.0f, TargetDistanceMetres, bTargetIsStaggered,
							  EnemiesStruckTogether, MetresCharged, ChargeRangeMetres)));

	TArray<FCataclysmStatModifier> Added;
	TArray<FCataclysmStatModifier> Whole;
	for (const FCataclysmStatModifier& Row : Inputs->Modifiers)
	{
		(RaisesAWholeSpellHit(Row) ? Whole : Added).Add(Row);
	}

	// THE ADDED PART IS THE LINE'S OWN PIPELINE PASS WITH THE WHOLE-HIT ROWS LEFT OUT, its base, flat rows, other
	// increases, "more" rows and removals all as `StatForSkill` reads them.
	const FCataclysmStatBreakdown AddedPart = UCataclysmStatPipeline::Evaluate(Inputs->Base, Added, SkillTags, State);
	OutAdded = FMath::Max(0.0f, AddedPart.Final);
	if (AddedPart.RemovedCount > 0 || Whole.IsEmpty())
	{
		return;
	}

	// PERCENTAGE POINTS OUT OF THE PIPELINE AND A FRACTION OUT OF HERE, as `IncreasesForStat` converts them. A base of
	// nought: only the increases are asked for.
	OutWholeHitIncreases = UCataclysmStatPipeline::Evaluate(0.0f, Whole, SkillTags, State).SumOfIncreases / 100.0f;
}

bool UCataclysmAbilitySystemComponent::IsStatRemoved(
	FName Stat, const FGameplayTagContainer& Tags) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		// NOTHING RECORDED, SO NOTHING REMOVED. Ordinary rather than a fault,
		// for the reason `IncreasesForStat` gives above.
		return false;
	}

	// THE SAME PASS AND THE SAME CONDITIONS AS `IncreasesForStat`, reading the
	// count the pipeline keeps rather than the figure. Issue #1791.
	return UCataclysmStatPipeline::Evaluate(
			   Inputs->Base, Inputs->Modifiers, Tags,
			   WithEnemiesInReach(Inputs->Modifiers, CurrentConditions()))
			   .RemovedCount > 0;
}

void UCataclysmAbilitySystemComponent::NoteMinionFiguresMayHaveMoved()
{
	++MinionFiguresCount;
}

float UCataclysmAbilitySystemComponent::MultiplierForStatAgainst(
	FName Stat, const FGameplayTagContainer& Tags, const AActor* Target, const AActor* AskingMinion,
	const FCataclysmStatConditions* SharedConditions) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		// NOTHING RECORDED, SO NOTHING CHANGES, for the reason
		// `IncreasesForStat` gives.
		return 1.0f;
	}

	// THE STATE `IncreasesForStat` BUILDS, WITH THE TARGET ADDED, nested the
	// way `AttackDamageMoreForSkill` nests it. `WithTargetState` only adds the
	// target's readings, so every other condition is judged as it is there.
	FCataclysmStatConditions State = WithEnemiesInReach(
		Inputs->Modifiers,
		WithTargetState(Inputs->Modifiers, Target, SharedConditions ? *SharedConditions : CurrentConditions()));
	// AND HOW FAR THE MINION ASKING STANDS FROM THIS CHARACTER, for Marshal's `minion_within_metres_of_you` (the Death
	// trees' slice C6d2, 2026-11-25). -1, which refuses, when no minion is named.
	const AActor* Self = GetAvatarActor();
	State.AskingMinionMetres = (AskingMinion && Self) ? UCataclysmTargeting::MetresBetween(Self, AskingMinion) : -1.0f;
	// AND, FOR THE MINION ASKING, ITS AGE AND WHERE ITS FELLOWS STAND. The finishing of the Death Cataclysm, slice C
	// (2026-11-26): Swollen reads `minion_seconds_active` ("for each full second it has stood") and Close Packed
	// `minions_near_the_minion` ("for each other minion of yours within 3 metres of it") off the minion being detonated.
	// The fellows are walked only when a row on this stat asks, as `WithEnemiesInReach` walks only for a row that asks.
	if (AskingMinion)
	{
		const bool bAsksForFellows = Inputs->Modifiers.ContainsByPredicate([](const FCataclysmStatModifier& Row)
		{
			return Row.Scale == ECataclysmStatScale::PerOtherMinionNearTheMinion;
		});
		if (bAsksForFellows && Self)
		{
			for (AActor* Fellow : UCataclysmCommand::ThingsCommandedBy(Self))
			{
				const ACataclysmMinion* Machine = Cast<ACataclysmMinion>(Fellow);
				if (Fellow != AskingMinion && !(Machine && Machine->bIsMachine))
				{
					State.OtherMinionMetresFromAskingMinion.Add(UCataclysmTargeting::MetresBetween(AskingMinion, Fellow));
				}
			}
		}
	}
	// AND HOW LONG IT HAS STOOD AND WHETHER IT IS THE COMMANDER'S BIGGEST PERMANENT MINION, for Old Bones and First Among
	// the Dead (the Death line's finishing slice B, 2026-11-26).
	UCataclysmNecromancerArmy::FillAskingMinionState(State, Self, AskingMinion);
	// AND A GADGET ASKING, ITS OWN READINGS (the War trees' window 2, 2026-11-28).
	if (const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(AskingMinion))
	{
		Gadget->FillGadgetReadings(State);
	}
	// AND, FOR A MINION SLICE B'S FILL GAVE NO AGE, ITS TIME SINCE IT WAS MADE: slice C's figure for Swollen, AFTER the
	// fill, which writes the age from when the minion came under command only while the age is still unset. Before the
	// bundle (window dfb-w1) slice C's line ran first and always won, so Old Bones never read a back-dated command time.
	// For a summoned minion the two agree: `ACataclysmMinion::Spawn` sets the command time to the moment it is made.
	if (AskingMinion && State.MinionSecondsActive < 0.0f)
	{
		State.MinionSecondsActive = AskingMinion->GetGameTimeSinceCreation();
	}
	const FCataclysmStatBreakdown Result = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Inputs->Modifiers, Tags, State);

	// NOTHING IS FOLDED INTO AN ATTRIBUTE FOR A STAT THAT HAS NONE, so the
	// "more" product is the whole of it and is divided by nothing, unlike
	// `AttackDamageMoreForSkill`.
	return FMath::Max(0.0f, 1.0f + Result.SumOfIncreases / 100.0f)
		* Result.MoreMultiplier;
}

float UCataclysmAbilitySystemComponent::StatNamingTagAppliedTo(
	FName Stat, const FGameplayTag& Named, float Figure,
	const FGameplayTagContainer& Tags, const AActor* Target,
	float MinionSecondsActive, const AActor* AskingMinion) const
{
	return Named.IsValid()
		? StatNamingTagAppliedTo(Stat, FGameplayTagContainer(Named), Figure, Tags, Target, MinionSecondsActive,
								 AskingMinion)
		: Figure;
}

float UCataclysmAbilitySystemComponent::StatNamingTagAppliedTo(
	FName Stat, const FGameplayTagContainer& Named, float Figure,
	const FGameplayTagContainer& Tags, const AActor* Target,
	float MinionSecondsActive, const AActor* AskingMinion) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs || Named.IsEmpty())
	{
		return Figure;
	}
	// A ROW NAMING ANY OF THEM, ONCE: `Type.Deployable` or `Type.Gadget` for a machine's blow since 2026-11-25.
	TArray<FCataclysmStatModifier> Naming;
	for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
	{
		if (Modifier.RequiredTags.HasAnyExact(Named))
		{
			Naming.Add(Modifier);
		}
	}
	if (Naming.IsEmpty())
	{
		return Figure;
	}
	// AND THE STRIKING MINION'S AGE, SET LAST, because each builder above
	// returns a whole state. Issue #1833, deployable Part 2.
	FCataclysmStatConditions State =
		WithEnemiesInReach(Naming, WithTargetState(Naming, Target, CurrentConditions()));
	State.MinionSecondsActive = MinionSecondsActive;
	// AND A GADGET STRIKING, ITS OWN READINGS (the Saboteur tree edit, 2026-12-21): what Overcharge holds on it, its
	// health and its fall below a quarter, which its summoner's rows naming `Type.Gadget` ask about.
	if (const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(AskingMinion))
	{
		Gadget->FillGadgetReadings(State);
	}
	return FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(
		Figure, Naming, Tags, State).Final);
}

float UCataclysmAbilitySystemComponent::AttackDamageMoreForSkill(
	const FGameplayTagContainer& SkillTags,
	float SkillHealthCostPercent, float MetresMovedBeforeBlow,
	float TargetDistanceMetres, bool bTargetIsStaggered,
	const AActor* Target, int32 EnemiesStruckTogether,
	float MetresCharged, float ChargeRangeMetres) const
{
	// THE SAME KEY `AttackDamageIncreasesForSkill` READS, for the reason it
	// gives: a name that did not match would fall back in silence and read as a
	// character with no "more" multipliers rather than as a fault.
	const FCataclysmStatInputs* Inputs =
		StatInputs.Find(FName(UCataclysmItemModifiers::AttackDamageStat));
	if (!Inputs)
	{
		// NOTHING RECORDED, SO THE ATTRIBUTE IS THE WHOLE ANSWER. Ordinary for an
		// enemy, whose attack damage is written straight onto the attribute, and
		// for a player before its first stat refresh.
		return 1.0f;
	}

	// WHAT THE ATTRIBUTE WAS BUILT WITH, WORKED OUT AGAIN RATHER THAN
	// REMEMBERED. `UCataclysmPlayerClassStats::ApplyTo` folds in the "more"
	// multipliers it can judge with no skill in hand and nothing known about the
	// character, which is exactly this call. Taking it from the same list as the
	// product below means the two cannot disagree: a character whose "more"
	// modifiers are all unconditional divides a product by itself.
	const float Folded = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
		FCataclysmStatConditions()).MoreMultiplier;

	// AND WHAT THIS SKILL, AT THIS INSTANT, SHOULD CARRY. The distance the
	// character had walked before this use travels here too, for the reason
	// the skill's cost does: it belongs to the blow. Issue #41, slice 2. The
	// call above is deliberately left without it, because that one is what
	// went into the attribute with nothing known about the character.
	//
	// AND SO DOES HOW FAR AWAY THE TARGET STOOD. Issue #1596. THE "MORE" BUCKET
	// IS THE WHOLE REASON THAT READING IS A CONDITION ON A ROW RATHER THAN A
	// VALUE ADDED IN CODE: Demon King's Regalia's 2-piece bonus is "You deal 25%
	// MORE damage to enemies that are within 5 meters of you", and a value added
	// into the increases sum could not express it. So this call must carry it,
	// and a version of this function that took the reading without passing it
	// would leave that row silently worth nothing.
	const float Applying = UCataclysmStatPipeline::Evaluate(
		Inputs->Base, Inputs->Modifiers, SkillTags,
		WithEnemiesInReach(
			Inputs->Modifiers,
			WithTargetState(
				Inputs->Modifiers, Target,
				CurrentConditions(SkillHealthCostPercent,
								  FCataclysmBlowContext(),
								  MetresMovedBeforeBlow,
								  TargetDistanceMetres,
								  bTargetIsStaggered,
								  EnemiesStruckTogether,
								  MetresCharged,
								  ChargeRangeMetres)))).MoreMultiplier;

	// THE FLOOR ONLY GUARDS A LIST BUILT BY HAND. The pipeline clamps every
	// "less" at -99 per cent, so a product of them cannot reach zero.
	return Applying / FMath::Max(Folded, UE_SMALL_NUMBER);
}

FCataclysmStatConditions UCataclysmAbilitySystemComponent::CurrentConditions(
	float SkillHealthCostPercent, const FCataclysmBlowContext& Blow,
	float MetresMovedBeforeBlow, float TargetDistanceMetres,
	bool bTargetIsStaggered, int32 EnemiesStruckTogether,
	float MetresCharged, float ChargeRangeMetres) const
{
	// BUILT HERE SO NO CALLER HAS TO KNOW A STAT HAS A CONDITION ON IT.
	// Issue #959. A skill asking what its critical strike chance is should not
	// have to fetch the character's health first, and every caller doing that
	// separately is a place the answer can drift.
	//
	// ASKED FRESH EVERY TIME, not cached. That is the point of a condition: it
	// is true at this instant and may be false at the next, which is why a
	// conditional bonus cannot be folded into a gameplay attribute.
	//
	// NO VITAL ATTRIBUTE SET MEANS THE HEALTH READING IS UNKNOWN, and an unknown
	// reading refuses the conditions that depend on it. That is the ordinary
	// answer for an ability system built without one, not a fault.
	//
	// EACH READING IS INDEPENDENT OF THE OTHERS, which is why this no longer
	// returns early. Issue #962. A component with no vital attribute set can
	// still have paid a health cost, and answering "nothing is known" for every
	// condition because one of them cannot be read would shut a window that is
	// genuinely open.
	FCataclysmStatConditions State;

	if (const UCataclysmVitalAttributeSet* Vitals =
			GetSet<UCataclysmVitalAttributeSet>())
	{
		// THE HEALTH THE CHARACTER COUNTS AS HAVING, which leaves out what it owes under Deficit.
		// AND 1 WHILE AN ULTIMATE IS ASKED WHETHER IT CAN ANSWER A LETHAL HIT, which is what is left when it is used.
		State = FCataclysmStatConditions::FromHealth(
			bAskedForALethalHit ? 1.0f : UCataclysmHealthDebt::HealthCounted(this), Vitals->GetMaxHealth());

		// AND THE MAXIMUM ITSELF, WHICH `FromHealth` DOES NOT KEEP. Issue
		// #1515. It divides the health in hand by the maximum and stores the
		// share, so a row asking how BIG the bar is -- Weight Bearing's "1 Armor
		// for every 10 maximum health" -- has nothing to read without this.
		//
		// AFTER THE ASSIGNMENT ABOVE AND NOT BEFORE IT, for the reason the
		// energy shield readings give: `FromHealth` returns a whole state and
		// replaces every field, so a reading taken first would be discarded.
		State.MaximumHealth = Vitals->GetMaxHealth();

		// AND THE ARMOUR TAKEN FROM ENEMIES, for Rendering Blows (2026-12-22). After the assignment, as the maximum is.
		State.ArmourTaken = ArmourTakenNow();

		// AND THE ARMOR ATTRIBUTE, for "for every 100 points of armor you have".
		// Issue #1833. The attribute, as the maximum above is, so no row can scale
		// armour by armour.
		if (const UCataclysmCombatAttributeSet* Combat = GetSet<UCataclysmCombatAttributeSet>())
		{
			State.Armor = Combat->GetArmor();
			// AND THE EVASION ATTRIBUTE, for Callous Setup (the War trees' window 2, 2026-11-28).
			State.Evasion = Combat->GetEvasion();
			// AND THE BLOCK CHANCE ATTRIBUTE, for Bastion's "for every 1% Block Chance you have". The War vow options'
			// second slice, 2026-11-25. The attribute, as ruled that day; `FCataclysmStatConditions::BlockChance` says why.
			State.BlockChance = Combat->GetBlockChance();
		}

		// AND HOW MUCH ENERGY SHIELD IS IN HAND, WITH THE TOP OF THAT BAR.
		// Issue #1515. Cold Reading asks for it: "+2% increased Spell Damage per
		// point while your Energy Shield is full."
		//
		// AFTER THE ASSIGNMENT ABOVE AND NOT BEFORE IT. `FromHealth` returns a
		// whole state and this line replaces every field of `State`, so a
		// reading taken first would be silently discarded and the condition
		// would refuse for every character in the game.
		//
		// NO VITAL ATTRIBUTE SET MEANS UNKNOWN, which is why both live inside
		// this block rather than beside it. Skipping the write is what leaves
		// the negative defaults standing, and those defaults are what
		// `EnergyShieldAtMaximum` reads as "there is no shield to ask about".
		// Writing zero here instead would erase the difference between an
		// ability system that has no shield attributes and a character whose
		// shield is simply empty.
		//
		// FLOORED AT ZERO AND NOT CAPPED AT THE MAXIMUM, the same shape as the
		// class resource pair below. The attribute set clamps both ends
		// already, so the floor guards only a value written before that ran;
		// capping the held value here would hide a pool pushed above its top
		// rather than answer "full" for it.
		State.EnergyShieldHeld = FMath::Max(0.0f, Vitals->GetEnergyShield());

		// THE ATTRIBUTE, AND THIS IS THE ONE READER THAT MAY NOT ASK FOR IT.
		// Issue #1973 gave the maximum a lookup, `MaximumEnergyShield` above,
		// so a row that scales it reaches play. This line cannot call it: that
		// lookup asks `AttributePlusWhatWasNotFolded`, which asks this very
		// function for the readings a conditional row needs, so the call would
		// not be slow, it would not return.
		//
		// WHAT IT COSTS, STATED RATHER THAN LEFT TO BE FOUND: a row conditioned
		// on the shield being full compares against the unscaled maximum. One
		// shipped row does -- `Ritualist_basic_c_a2` Cold Reading, "+2%
		// increased Spell Damage per point while your Energy Shield is full" --
		// so a Ritualist holding Hollow Crown with minions out reads full a
		// little before its bar is. The alternative is a stat evaluated while
		// gathering the readings it depends on, which has no answer at all.
		State.EnergyShieldMaximum =
			FMath::Max(0.0f, Vitals->GetMaxEnergyShield());
	}

	State.SecondsSinceHealthCost = SecondsSinceHealthCostPaid();
	State.SecondsSinceChargeSkill = SecondsSinceChargeSkillUsed();
	State.SecondsSinceBasicAttack = SecondsSinceBasicAttackUsed();
	State.SecondsSinceBlock = SecondsSinceBlocked();
	State.SecondsSinceSummon = SecondsSinceSummonUsed();
	State.SecondsSinceEvade = SecondsSinceEvaded();
	State.SecondsSinceHitTaken = SecondsSinceHitTaken();
	State.SecondsBetweenLastTwoHitsTaken = SecondsBetweenLastTwoHitsTaken;
	State.SecondsSinceClassResourceFull = SecondsSinceClassResourceFull();
	State.SecondsSinceClassResourceEmpty = SecondsSinceClassResourceEmptied();
	State.SecondsSinceStruckABoss = SecondsSinceStruckABoss();
	State.SecondsSinceOwnKill = SecondsSinceOwnKill();

	// AND WHETHER THE KILL WHOSE ROWS ARE ACTING WAS MADE BY A HIT, for Passed On's `killing_blow_was_a_hit`. The Death
	// trees' slice C4c1 (2026-11-25).
	State.bKillingBlowWasAHit = bActingOnAKillByAHit;
	// AND WHETHER IT WAS MADE BY A TICK OF A BLEED OR A POISON, for Relentless (the Shadow tree's slice S6,
	// 2026-12-20).
	State.bKillingBlowWasBleedOrPoison = bActingOnAKillByBleedOrPoison;

	// AND WHETHER THAT KILL WAS AN EXECUTE, for Reaper's Edge's `kill_was_an_execute`. The Death trees' slice C4d1
	// (2026-11-25).
	State.bKillWasAnExecute = bActingOnAKillByAnExecute;

	// AND THE ENEMY MODIFIERS IT WEARS, for Wearer of the Dead's `wearing_enemy_modifier`. The Death trees' slice C4d3
	// (2026-11-25).
	State.WornEnemyModifierPlaces = WornEnemyModifierPlacesNow();

	// AND WHETHER IT HOLDS A NEXT-HIT CRITICAL CHARGE, for Brim's `next_hit_is_critical`. The Death trees' slice C6a
	// (2026-11-25).
	State.bHoldsNextHitCritical = HoldsNextHitCritical();

	// AND HOW MANY ENEMIES ARE IN ITS SIPHON, for `enemies_in_siphon`. The Death trees' slice C2 (2026-11-25).
	State.EnemiesInSiphon = EnemiesInSiphon();

	// AND HOW LONG AGO IT LAST SPENT FERVOUR, for `seconds_after_fervour_spent`. The Death trees' slice C3a.
	State.SecondsSinceFervourSpent = SecondsSinceFervourSpent();
	State.SecondsSinceSupportSkill = SecondsSinceSupportSkillUsed();
	State.SecondsSinceMovementSkill = SecondsSinceMovementSkillUsed();
	// AND SINCE IT ENDED, for Arrival. The Death trees' slice C6b2 (2026-11-25).
	State.SecondsSinceMovementSkillEnded = SecondsSinceMovementSkillEnded();
	State.SecondsSinceMinionDied = SecondsSinceMinionDied();
	State.HitTakenPercentOfMaxHealth = HitBeingAnnouncedPercentOfMaxHealth;
	if (const UWorld* World = GetWorld(); World && RecentMinionDeaths.Num() > 0)
	{
		for (const FMinionDeathRecord& Death : RecentMinionDeaths)
		{
			State.RecentMinionDeathSecondsAgo.Add(FMath::Max(0.0f, World->GetTimeSeconds() - Death.AtSeconds));
			State.RecentMinionDeathMetres.Add(Death.Metres);
		}
	}
	State.SecondsSinceSpell = SecondsSinceSpellCast();
	State.SecondsSinceMeleeHitTaken = SecondsSinceMeleeHitTaken();
	State.SecondsSinceCrowdControl = SecondsSinceCrowdControlApplied();
	State.SecondsSinceEnemyMoved = SecondsSinceEnemyMoved();
	State.SecondsSinceEnemyEaten = UCataclysmEating::SecondsSinceEaten(this);
	State.SecondsSinceEliteEaten = UCataclysmEating::SecondsSinceEliteEaten(this);
	State.SecondsSinceEnemyMaddened = UCataclysmMadness::SecondsSinceMaddened(this);
	State.SecondsSinceMealDigested = UCataclysmBelly::SecondsSinceDigested(this);
	State.MealsHeld = UCataclysmBelly::MealsHeld(this);
	State.MealsDigestedByUltimate = Belly.DigestedByUltimate;
	// AND THE SABOTEUR'S "UNDER ATTACK", 2026-11-25: since one of this character's gadgets took a landed blow.
	State.SecondsSinceGadgetStruck = SecondsSinceGadgetStruck();
	State.SecondsInCombat = SecondsInCombat();
	// AND THE SECONDS OF COMBAT HELD, for `combat_seconds_held` (Grinding Advance, the War trees' engine slice E3).
	State.CombatSecondsHeld = CombatSecondsHeld();
	State.SecondsOutOfCombat = SecondsOutOfCombat();

	// AND WHETHER A CHANNELLED SKILL OF ITS OWN IS RUNNING, AND FOR HOW LONG.
	// Ruled 2026-10-08. THE ONE PLACE THE STATE IS READ FOR A CONDITION: every
	// asker of a stat, a timed row's `PoolActionAllowed` and the lock a skill
	// asks before it activates all build their state here, so none of them can
	// hold a different answer. The seconds are -1 while it is not channelling.
	State.bIsChannelling = IsChannelling();
	State.SecondsChannelling = SecondsChannelling();

	// AND HOW MUCH OF THE CLASS RESOURCE IS IN HAND. Issue #980. The Bulwark's
	// Endless Spite grows with it: "+1% retaliation damage per point for every 10
	// Fervour currently held."
	//
	// NO CLASS RESOURCE ATTRIBUTE SET MEANS UNKNOWN, which is every enemy in the
	// game, and a bonus that counts points of a pool the character does not have
	// is correctly worth nothing to it. The reading is left at its negative
	// default rather than set to zero, so that "there is no bar" stays
	// distinguishable from "the bar is empty".
	if (const UCataclysmClassResourceAttributeSet* Resource =
			GetSet<UCataclysmClassResourceAttributeSet>())
	{
		// FLOORED AT ZERO. The attribute set already clamps the pool, so this
		// guards only a value written before that ran, the same way
		// `AddedHealthCostPercent` guards its own.
		State.ClassResourceHeld = FMath::Max(0.0f, Resource->GetClassResource());

		// AND THE TOP OF THAT BAR, for a condition that asks whether the pool is
		// full. Issue #1026. "When your Fervour is full, your movement speed is
		// increased" is one row that asks.
		//
		// READ BESIDE THE POOL AND NOT DERIVED FROM IT, so the two cannot be a
		// frame apart. It is floored at zero for the same reason the pool above
		// is; `ConditionHolds` then refuses a maximum of zero outright, because a
		// bar that cannot hold anything is not full.
		//
		// NOTHING LEAVES IT UNKNOWN ANY MORE, though `ConditionHolds` still
		// accepts a negative as "unknown" and refuses on it. Issue #1029 gave
		// The Final Vow a second option, Apotheosis, that removed the pool's
		// maximum, and this read reported the maximum as unknown for such a
		// character so that "at maximum" refused rather than holding for ever.
		// Issue #1031 rewrote all twelve Masochist capstone options and that one
		// is gone, so every character's pool has a real top again.
		State.ClassResourceMaximum =
			FMath::Max(0.0f, Resource->GetMaxClassResource());

		// THE ATTRIBUTE HERE, AND REPLACED NEAR THE END OF THIS FUNCTION.
		// Issue #1515 gave the maximum a lookup, `MaximumClassResource` above,
		// so a row that scales it reaches play, and every other reader in the
		// game goes through it. This line cannot: that lookup asks
		// `AttributePlusWhatWasNotFolded`, which asks this very function for
		// the readings a conditional row needs, so the call would not return.
		//
		// UNTIL 2026-11-25 THAT WAS THE WHOLE ANSWER, and its cost was written
		// here: a row conditioned on the class resource -- the share
		// `class_resource_above` reads, or a full bar -- compared against the
		// maximum without its conditioned or scaled rows. A few points for
		// Vessel; half the bar once Ragnarok's doubling (the War vow options'
		// second slice) made a bar of 200 over an attribute of 100. So the
		// `class_resource` line is now evaluated once, with the state this
		// function has built, just before it returns. See there.

		// AND HOW MUCH HEALTH THE CHARACTER OWES, AS A SHARE OF ITS MAXIMUM.
		// Issue #994. Compound Interest grows with it: "+1% increased damage per
		// point for every 5% of your maximum health you currently owe."
		//
		// BOTH SETS ARE NEEDED, WHICH IS WHY IT IS NESTED HERE. The amount owed
		// is on the class resource set and the maximum it is measured against is
		// on the vital set, and a component missing either cannot answer at all.
		// An absent vital set and a maximum health of nothing both leave the
		// reading at its negative default rather than dividing by nothing.
		if (const UCataclysmVitalAttributeSet* ForOwed =
				GetSet<UCataclysmVitalAttributeSet>())
		{
			if (ForOwed->GetMaxHealth() > 0.0f)
			{
				// FLOORED AT ZERO AND NOT CAPPED. The attribute set already
				// floors what is owed; there is no ceiling to apply, because a
				// debt larger than the character's whole pool is exactly what
				// The Reckoning is about.
				State.HealthOwedPercent =
					FMath::Max(0.0f, Resource->GetHealthOwed())
					/ ForOwed->GetMaxHealth() * 100.0f;
			}
		}
	}

	// AND HOW MUCH LIFE LEECH THE CHARACTER HAS. Issue #1045. The Masochist's
	// Glutton capstone option grows with it: "Your retaliation damage is
	// increased by 1% for every 1% of life leech you have."
	//
	// A STAT AND NOT A STATE, which is what makes it unlike every reading above.
	// Those change from moment to moment as a character is hurt or spends its
	// pool; this changes only when its gear or its passive points change. It is
	// still read here rather than folded into the retaliation attribute, because
	// a scaled bonus never is -- and reading it here is what lets one stat's
	// value decide another stat's size at all.
	//
	// LEFT UNKNOWN WITHOUT A VITAL ATTRIBUTE SET, which is where life leech
	// lives. Ordinary rather than a fault, and the same shape as the readings
	// above.
	if (const UCataclysmVitalAttributeSet* ForLeech =
			GetSet<UCataclysmVitalAttributeSet>())
	{
		// FLOORED AT ZERO. Nothing states negative life leech, and a negative
		// reading would make a bonus counting it worth a negative amount.
		//
		// AND THIS ONE STAYS A PLAIN ATTRIBUTE READ, DELIBERATELY, WHILE THE
		// THREE IN `UCataclysmLeech` BECAME ASKS UNDER ISSUE #947. Asking the
		// pipeline for `life_leech` here would be circular: this value is an
		// INPUT to the pipeline -- it is what `PerPercentOfLifeLeech` scales a
		// modifier by -- so resolving it through the pipeline would mean
		// evaluating the stat in order to build the state the evaluation needs.
		//
		// THE CONSEQUENCE IS REAL AND IS THE RIGHT ONE: a conditioned life leech
		// row changes what the character leeches and does NOT change what a
		// bonus scaled per point of life leech is worth. Glutton reads the
		// investment a character has made, not the figure it happens to have
		// while standing in the right place.
		State.LifeLeechPercent = FMath::Max(0.0f, ForLeech->GetLifeLeech());
	}

	// AND HOW MUCH DAMAGE REDUCTION THE CHARACTER HAS. Issue #1515. Weight
	// Against Them grows with it: "+1% increased Attack Damage for every 2% of
	// Damage Reduction you have."
	//
	// A PLAIN ATTRIBUTE READ, FOR THE REASON THE LIFE LEECH READING ABOVE GIVES.
	// This value is an input to the pipeline, so asking the pipeline for it
	// would evaluate a stat in order to build the state the evaluation needs.
	// A damage reduction row that holds only in a situation changes what a hit
	// takes and does NOT change what this bonus is worth.
	//
	// THROUGH THE FUNCTION A HIT USES, so the reading stops at the cap the
	// protection stops at. A judgement ruled on 2026-09-17: "the Damage
	// Reduction you have" is the figure that reduces damage.
	//
	// LEFT UNKNOWN WITHOUT A COMBAT ATTRIBUTE SET, where damage reduction lives.
	if (const UCataclysmCombatAttributeSet* ForReduction =
			GetSet<UCataclysmCombatAttributeSet>())
	{
		State.DamageReductionPercent =
			UCataclysmDamageCalculation::EffectiveDamageReduction(
				ForReduction->GetDamageReduction());
	}

	// AND HOW MUCH MAXIMUM MANA THE CHARACTER HAS. Issue #1515. Drawn Deep grows
	// with it: "+1% increased Spell Damage per point for every full 200 maximum
	// mana you have."
	//
	// THE MAXIMUM AND NOT THE MANA IN HAND, which is what the sentence says. A
	// spell that spends mana does not shrink the bonus of the spell after it.
	//
	// A PLAIN ATTRIBUTE READ, FLOORED AT ZERO, for the reasons the readings above
	// give. Left unknown without a vital attribute set.
	if (const UCataclysmVitalAttributeSet* ForMana =
			GetSet<UCataclysmVitalAttributeSet>())
	{
		State.MaximumMana = FMath::Max(0.0f, ForMana->GetMaxMana());

		// AND HOW FULL IT IS, as a share of that maximum. Issues #1820 and #41.
		// Read by `mana_below`. A maximum of zero leaves it unknown rather than
		// at zero percent: a character with no mana pool has nothing to run low
		// on, and every cost it pays already comes from health.
		//
		// AGAINST THE UNRESERVED MAXIMUM SINCE 2026-11-27, ruled by the coordinating session: "Conditions that read a
		// mana percentage read the unreserved maximum." Mana an aura holds can never be filled, so a character holding
		// auras and full of what it may hold reads full, as in Path of Exile 1. The maximum itself, above, is unchanged.
		const float MaxMana = UnreservedMaximumMana();
		State.ManaPercent = MaxMana > 0.0f
			? FMath::Clamp(ForMana->GetMana() / MaxMana * 100.0f, 0.0f, 100.0f)
			: -1.0f;

		// AND THE MANA IN HAND. Issue #1815, "10%-30% of your current mana".
		State.ManaHeld = FMath::Max(0.0f, ForMana->GetMana());
	}

	// AND HOW MANY STACKS OF EACH KIND ARE STANDING. Issues #1002, #1003 and
	// #1004. Three Masochist nodes grow with one of these counts.
	//
	// OUTSIDE THE CLASS RESOURCE BRANCH ABOVE, because a stack count is not on
	// any attribute set. It is plain state on this component, so every character
	// has one whether or not it has ever earned a stack, and the answer for one
	// that has not is zero.
	//
	// THE WINDOW IS APPLIED HERE, BY ASKING. A stack that expired two seconds
	// ago answers zero without anything having run in the meantime, which is
	// what makes the whole mechanic need no timer.
	State.SanguineMomentumStacks =
		UCataclysmStacks::Held(this, ECataclysmStackKind::SanguineMomentum);
	State.BloodlustStacks =
		UCataclysmStacks::Held(this, ECataclysmStackKind::Bloodlust);
	State.CarnageStacks =
		UCataclysmStacks::Held(this, ECataclysmStackKind::Carnage);

	// AND HOW MANY HARMFUL EFFECTS THE CHARACTER IS UNDER. Issue #962. Masochist
	// nodes count the debuffs. (A second reading, whether the character was
	// Bleeding, was removed on 2026-12-21 with the `while_bleeding` condition,
	// which no row used.)
	//
	// READ FROM THE ABILITY SYSTEM'S OWN TAG LIST, so there is no state here to
	// keep and nothing to cancel when a character dies. A lasting effect grants
	// its target a tag for exactly as long as it runs, so an effect that expired
	// a moment ago has already taken its tag off and both readings are right
	// with nothing having run in the meantime. That is the same argument the
	// stack counts above make for themselves.
	// TWICE OVER FOR A HOLDER OF VESSEL OF PLAGUES, approved by the project
	// owner on 2026-11-24: "each debuff on you counts twice for everything that
	// counts the debuffs on you". This reading is what every node paying per
	// debuff on you scales by, so doubling it here doubles each of them.
	State.DebuffsCarried = UCataclysmDebuffs::CountCarriedOn(this);

	// AND WHETHER IT IS UNDER ANY DAMAGE OVER TIME AT ALL. Ruled 2026-10-07. The
	// parent of the bleed tag, asked of the same tag list, so a burn, a poison
	// or the character's own converted bleed answers yes. An invalid tag is a
	// vocabulary that has lost the parent, and answers no.
	const FGameplayTag AnyDamageOverTime = UCataclysmDebuffs::DamageOverTimeTag();
	State.bIsUnderDamageOverTime = AnyDamageOverTime.IsValid()
		&& HasMatchingGameplayTag(AnyDamageOverTime);

	// AND WHETHER THIS CHARACTER'S ATTACKS CAN CRIPPLE OR WEAKEN AT ALL. Issue
	// #1718. Spreading Hurt asks it: "+4% increased Area of Effect per point for
	// attacks that Cripple or Weaken."
	//
	// A FACT ABOUT THE ATTACKER, WHICH THE NODE'S OWN WORDING FORCES. An area of
	// effect shapes an attack before it lands, so whether a blow applied a
	// Cripple cannot be known when the bonus is worked out. Whether this
	// character's attacks are ones that cripple is knowable, and the two chance
	// stats are what say so.
	//
	// READ OFF THE ATTRIBUTES AND NOT THROUGH `StatForSkill`, because this runs
	// while the pipeline is being set up and asking the pipeline here would
	// re-enter it. The cost is that a chance carried only by a row scoped to a
	// required tag is not in the attribute; every authored chance row today is
	// unscoped, so the reading is complete for the rows that exist.
	//
	// NO COMBAT ATTRIBUTE SET LEAVES IT FALSE, which is the same answer as two
	// zeroes and is the right one: neither character can apply either ailment.
	if (const UCataclysmCombatAttributeSet* Combat =
			GetSet<UCataclysmCombatAttributeSet>())
	{
		State.bCanCrippleOrWeaken = Combat->GetCrippleChance() > 0.0f
			|| Combat->GetWeakenChance() > 0.0f;
	}

	// AND HOW MANY MINIONS THE CHARACTER IS COMMANDING. Issue #1518. The
	// Ritualist's generator grows with it: "1 per second for each minion you
	// have".
	//
	// ASKED OF THE WORLD RATHER THAN TALLIED, the same shape the thrall cap
	// already uses. `ThingsCommandedBy` walks what is alive and owned right
	// now, so a minion that died or expired a moment ago is already gone from
	// the answer with nothing having run in the meantime. That is the argument
	// the stack counts above make for themselves, and it is why neither half of
	// this generator needs a timer or a tally to keep in step.
	//
	// IMPS AND THRALLS TOGETHER, WHICH IS WHY IT IS NOT `ThrallCountOf`. That
	// function deliberately counts only the taken ones, because a reservation
	// is per thrall. The generator says "minion", which the decision of
	// 2026-09-08 settled as meaning both.
	//
	// THE AVATAR AND NOT THE OWNER. A player's ability system is owned by the
	// player state, which survives death, while the pawn is what commands
	// anything. `UCataclysmVitalAttributeSet` makes the same distinction for
	// the same reason, and asking the owner here would count nothing for every
	// player in the game.
	const TArray<AActor*> Commanded = UCataclysmCommand::ThingsCommandedBy(GetAvatarActor());
	State.MinionsHeld = Commanded.Num();
	// AND HOW MANY KINDS BEYOND THE FIRST, for Motley Host (the Death line's finishing slice B, 2026-11-26).
	State.MinionKindsBeyondTheFirst = UCataclysmNecromancerArmy::KindsBeyondTheFirst(Commanded);

	// AND WHAT THEY HOLD BACK OF THE CLASS RESOURCE, from the same list, for
	// the full bar `ClassResourceAtMaximum` judges against the maximum less it.
	// Ruled 2026-11-25 (the Death trees' slice C).
	// NOT FROM INSIDE THAT COUNT: it asks the Second Self's flag, a stat, which reads this function again. See
	// `bCountingFervourReserve`.
	if (!bCountingFervourReserve)
	{
		TGuardValue<bool> Counting(bCountingFervourReserve, true);
		State.ClassResourceReserved = UCataclysmCommand::ReservedFervourAmong(GetAvatarActor(), Commanded);
	}

	// AND HOW MANY OF THEM ARE DEPLOYABLE MACHINES. Issue #1833, deployable
	// Part 3: "Each active gadget increases your evasion chance by 5%-10%".
	// AND WHAT THE GADGETS AMONG THEM RESERVE, base and extra, for Hot Deploy (the Saboteur rework's slice (b),
	// 2026-12-03): nought, not unread, for a character commanding none.
	State.GadgetsReservedFervour = 0.0f;
	for (const AActor* Each : Commanded)
	{
		const ACataclysmMinion* Minion = Cast<ACataclysmMinion>(Each);
		State.DeployablesActive += Minion && Minion->IsDeployable() ? 1 : 0;
		State.GadgetsReservedFervour += Minion && Minion->IsGadget() ? Minion->ReservedFervourInAll() : 0.0f;

		// AND WHICH OF THE MACHINES ARE TRAPS. Ruled 2026-10-07. A trap is not
		// a gadget for `gadgets_active`; the count above is unchanged and still
		// holds both, so the two below add up to it.
		const bool bIsATrap = Minion && Minion->IsTrap();
		State.TrapsActive += bIsATrap ? 1 : 0;
		// BY THE ONE TEST OF WHAT A GADGET IS, `ACataclysmMinion::IsGadget`, which the behaviours a summoner's
		// row gives "your gadgets" also ask. Ruled 2026-10-13. It answers what this line computed before.
		State.GadgetsActive += Minion && Minion->IsGadget() ? 1 : 0;

		// AND HOW FAR THE NEAREST GADGET STANDS FROM THE AVATAR, in metres. The Saboteur's device conditions, 2026-11-25,
		// for Sentry Network's "while within 15 meters of at least one active gadget". -1 while none is commanded.
		if (Minion && Minion->IsGadget() && GetAvatarActor())
		{
			const float Metres =
				FVector::Dist(Minion->GetActorLocation(), GetAvatarActor()->GetActorLocation()) / 100.0f;
			State.MetresToNearestOwnGadget = State.MetresToNearestOwnGadget < 0.0f
				? Metres
				: FMath::Min(State.MetresToNearestOwnGadget, Metres);
		}
	}
	// AND HOW MANY ARE NEITHER TRAP NOR GADGET, for the Ritualist's rows (2026-12-21): `DeployablesActive` holds both.
	State.MinionsHeldBesidesDevices = State.MinionsHeld - State.DeployablesActive;

	// AND THE SELF-BUFF SKILLS RUNNING. Issue #1815. The same test
	// `ClearWhatDeathEnds` uses to find the buffs a death ends, so "a buff"
	// means one thing in both places.
	//
	// AND THE AURAS RUNNING, IN THE SAME WALK. Issue #1686. An aura is not a
	// self buff, so each class is counted by its own name.
	State.BuffsHeld = 0;
	State.AurasHeld = 0;
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (!Spec.IsActive())
		{
			continue;
		}
		if (Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()))
		{
			++State.BuffsHeld;
		}
		else if (Cast<UCataclysmAuraSkill>(Spec.GetPrimaryInstance()))
		{
			++State.AurasHeld;
		}
	}

	// AND THE POOLS BEING LEECHED INTO. Issue #1833, ruled 2026-10-07: one for
	// each pool with a payment still owed, however many payments it has.
	//
	// ONLY A POOL THE CHARACTER HAS, a maximum above nought. Ruled the same day.
	// A payment is started from the leech stat and what the hit took, so one is
	// owed into an energy shield a character does not have; that is not leech
	// in any sense a player would mean. A pool that is FULL still counts while
	// a payment is owed to it.
	//
	// `HasLeechPool` IS THAT RULE, a member since 2026-10-07 so that the clock
	// of unbroken leeching below asks the same question.
	uint32 PoolsSeen = 0;
	for (const FCataclysmLeechPayment& Payment : LeechPayments)
	{
		if (Payment.Remaining > 0.0f && HasLeechPool(Payment.Pool))
		{
			PoolsSeen |= 1u << static_cast<uint32>(Payment.Pool);
		}
	}
	// THE 32-BIT OVERLOAD, since `PoolsSeen` is a uint32. Unreal Engine 5.8
	// deprecated `CountBits` of a 64-bit value (warning C4996), which this line
	// called through a cast until issue #2756.
	State.LeechPoolsInFlight = FMath::CountBits(PoolsSeen);

	// AND HOW LONG THAT HAS GONE ON WITHOUT A BREAK. Ruled 2026-10-07.
	State.SecondsLeeching = SecondsLeeching();

	// AND THE PASSIVE POINTS SPENT, WHICH ONLY A PLAYER HAS. Issue #1686. A
	// player's ability system is owned by its player state, which holds the
	// allocation; anything else keeps the -1 that gives a class point row
	// nothing.
	if (const ACataclysmPlayerState* Player =
			Cast<ACataclysmPlayerState>(GetOwnerActor()))
	{
		State.ClassPointsSpent = Player->GetPassiveAllocation().Total();

		// AND THE KILLS, WHICH ONLY A PLAYER COUNTS. Issue #1833.
		State.RunKills = Player->GetRunKills();
		State.CharacterKills = Player->GetLifetimeKills();

		// AND THE DUNGEON'S TWO RECORDS AND THE BOSSES BEATEN. Issue #1833 group
		// C part 3c. The floor clock reads the world this character is in.
		State.FloorsCleared = Player->GetFloorsClearedThisRun();
		State.CataclysmBossesDefeated = Player->GetDefeatedCataclysmBosses().Num();
		if (const UWorld* World = GetWorld())
		{
			State.SecondsOnFloor = Player->SecondsOnFloor(World->GetTimeSeconds());
		}
	}

	// AND WHAT THE SKILL IN HAND COST, WHICH IS THE ONE READING HERE THAT IS NOT
	// A PROPERTY OF THE CHARACTER. Issue #983. The Masochist's Grand Tithe node
	// asks about "a skill whose health cost is above 10% of your maximum
	// health", so two blows an instant apart from the same character can answer
	// it differently and nothing built from the character alone could tell them
	// apart. Whoever has the blow in hand passes it in.
	//
	// PASSED THROUGH UNCHANGED, INCLUDING ITS NEGATIVE DEFAULT. A caller with no
	// skill in hand -- the character sheet, an enemy's plain attack, a burning
	// patch of ground -- leaves it at -1 and the condition refuses, which is the
	// same rule the readings above follow.
	State.SkillHealthCostPercent = SkillHealthCostPercent;

	// AND WHAT THE BLOW BEING TAKEN IS, the second reading that is not a
	// property of the character. Issue #666. Passed through unchanged: only the
	// damage taken lookup has a hit in hand, and every other caller's facts are
	// all false, which the four conditions reading them refuse.
	State.Blow = Blow;

	// AND WHAT THIS CHARACTER'S MOVEMENT IS DOING. Issue #41, slice 2. Three
	// readings from this component's own clocks, which the 0.25-second step on
	// `ACataclysmCharacterBase` keeps. A component that has never been sampled
	// answers -1 and the movement conditions refuse, the same rule the readings
	// above follow.
	State.bIsMoving = IsMoving();
	State.SecondsSinceMoved = SecondsSinceMoved();
	// AND THE CHARACTER'S OWN, WHICH NOTHING BELOW REPLACES: Siege Mode (the War trees' window 2, 2026-11-28).
	State.PlayerSecondsSinceMoved = State.SecondsSinceMoved;
	State.SecondsSinceOwnAttack = SecondsSinceOwnAttack();

	// AND THE TWO FACTS OF THE ATTACK AND THE HIT IN HAND, for `attack_at_full_fervour`, `blow_was_critical` and
	// `blow_was_not_critical`. The War trees' slice E1 (2026-11-27). Copied whatever the caller, because the members
	// are set only while an attack or a hit is in hand and are their "none" otherwise.
	State.bAttackBeganAtFullFervour = bAttackBeganAtFullFervour;
	// AND WHETHER THIS CHARACTER IS HELD BY CROWD CONTROL NOW, for `while_crowd_controlled` (Dead Weight, R27). The War
	// trees' slice E1 (2026-11-27). The one reading every "is held" question uses.
	State.bSelfCrowdControlled = UCataclysmSkillEffects::IsCrowdControlled(GetAvatarActor());
	// AND WHETHER IT IS LEECHING LIFE, for `leeching_life` (Iron Will, the Berserker tree edit of 2026-12-21).
	State.bLeechingLife = IsLeechingLife();
	// AND WHETHER THE HIT TAKEN IN HAND WAS BLOCKED, for `hit_taken_was_unblocked` (the War trees' engine slice E2).
	State.HitTakenBlocked = HitTakenBlockedNow;

	// AND HOW MANY CHARACTERS STRUCK THIS ONE IN THE LAST 10 SECONDS, from its own record, for
	// `enemies_that_struck_you_recently` (Outnumbered). The War trees' slice E1 (2026-11-27). A gone striker is not
	// counted.
	if (const UWorld* World = GetWorld())
	{
		const float Now = World->GetTimeSeconds();
		State.EnemiesThatStruckYouRecently = 0;
		for (const TPair<TWeakObjectPtr<const UAbilitySystemComponent>, float>& Strike : StruckBy)
		{
			if (Strike.Key.IsValid() && Strike.Value >= 0.0f && Now - Strike.Value <= StruckYouRecentlySeconds)
			{
				++State.EnemiesThatStruckYouRecently;
			}
		}
	}

	// AND THE MAXIMUM HEALTH FROM OTHER SOURCES, only when some row asks, for `max_health_from_other_sources` (Colossus,
	// R3). The War trees' slice E3 (2026-11-27). The line evaluated with an empty state, so no scaled row -- this scale's
	// own included -- is in it.
	// AND THE SABOTEUR'S READINGS, the War trees' window 2 (2026-11-28). The trap kinds: distinct slots among the traps
	// standing, only when some row asks. Evasion before removal is read at this function's end.
	State.FervourSpentRecently = FervourSpentRecently();
	// AND THE MAXIMUM ENERGY SHIELD BEFORE REMOVAL: the `max_energy_shield` line with its removal rows left out, evaluated with
	// an empty state, for For the Horde's
	// "maximum Fervour equal to half the maximum Energy Shield you would otherwise have" (the owner's Ritualist tree edit
	// of 2026-12-20). With no line, the attribute: nothing removed it.
	if (bSomeRowAsksEnergyShieldBeforeRemoval)
	{
		const FCataclysmStatInputs* Line = StatInputs.Find(FName(TEXT("max_energy_shield")));
		TArray<FCataclysmStatModifier> Kept;
		if (Line)
		{
			for (const FCataclysmStatModifier& Row : Line->Modifiers)
			{
				if (Row.Bucket != ECataclysmStatBucket::Removed)
				{
					Kept.Add(Row);
				}
			}
		}
		const UCataclysmVitalAttributeSet* Vital = GetSet<UCataclysmVitalAttributeSet>();
		State.EnergyShieldBeforeRemoval = Line
			? FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(Line->Base, Kept, FGameplayTagContainer(),
																FCataclysmStatConditions())
								   .Final)
			: (Vital ? Vital->GetMaxEnergyShield() : 0.0f);
	}
	if (bSomeRowAsksTrapKindsActive)
	{
		TSet<ECataclysmAbilitySlot> Kinds;
		for (const ACataclysmMinion* Trap : ACataclysmMinion::SkillTrapsOf(GetAvatarActor()))
		{
			Kinds.Add(Trap->SkillTrapSlot);
		}
		State.TrapKindsActive = Kinds.Num();
	}
	if (bSomeRowAsksMaximumHealthFromOtherSources)
	{
		const FCataclysmStatInputs* Health = StatInputs.Find(FName(TEXT("max_health")));
		State.MaximumHealthFromOtherSources = Health
			? FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(Health->Base, Health->Modifiers,
																FGameplayTagContainer(), FCataclysmStatConditions())
								   .Final)
			: 0.0f;
	}
	State.HitInHandCritical = HitBeingAnnouncedCritical;

	// AND HOW MANY HANDS THE EQUIPPED WEAPON TAKES. Issue #1515, for
	// `wielding_two_handed_weapon` and the Two Hands node. Off the avatar's
	// weapon slots, which read the item base table; an avatar with none -- every
	// enemy -- leaves it at -1 and the condition refuses.
	if (const AActor* Avatar = GetAvatarActor())
	{
		if (const UCataclysmWeaponSlotsComponent* Slots =
				Avatar->FindComponentByClass<UCataclysmWeaponSlotsComponent>())
		{
			State.WeaponHands = Slots->GetEquippedWeaponHands();
		}

		// AND HOW MANY ITEMS ITS TWO WEAPON SLOTS HOLD, for `dual_wielding`. The Berserker's states, 2026-11-25. Off
		// the avatar's equipment, which every player has and no enemy does; without it the reading stays -1 and the
		// condition refuses. The two slots asked by name rather than `WornWeapons`, which copies both items, because
		// this runs on every stat a character asks for.
		if (const UCataclysmEquipmentComponent* Equipment =
				Avatar->FindComponentByClass<UCataclysmEquipmentComponent>())
		{
			State.WeaponsWorn = (Equipment->EquippedAt(ECataclysmGearSlot::Weapon1) ? 1 : 0)
				+ (Equipment->EquippedAt(ECataclysmGearSlot::Weapon2) ? 1 : 0);

			// AND HOW MANY OF THEM ARE SHIELDS, for `holding_shield` and `not_holding_shield`. The War trees' slice E1
			// (2026-11-27). A Shield is an item whose base row's weapon type is `Shield`; a missing base table leaves
			// the reading -1, which refuses both conditions rather than guessing either.
			if (const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable())
			{
				State.ShieldsHeld = 0;
				for (const ECataclysmGearSlot Slot : {ECataclysmGearSlot::Weapon1, ECataclysmGearSlot::Weapon2})
				{
					const FCataclysmItem* Item = Equipment->EquippedAt(Slot);
					const FCataclysmItemBaseRow* Base = Item
						? Bases->FindRow<FCataclysmItemBaseRow>(Item->Base, TEXT("ShieldsHeld"), false)
						: nullptr;
					if (Base && Base->WeaponType.Equals(TEXT("Shield"), ESearchCase::IgnoreCase))
					{
						++State.ShieldsHeld;
					}
				}
			}
		}
	}

	// AND THE BERSERKER'S STATE, for `in_wrath` and `in_frenzy`. The Berserker's states, 2026-11-25.
	State.bInWrath = HeldBerserkerState == ECataclysmBerserkerState::Wrath;
	State.bInFrenzy = HeldBerserkerState == ECataclysmBerserkerState::Frenzy;

	// AND HOW FAR IT MOVED BEFORE THE BLOW IN HAND, which is the third reading
	// here that is not a state of the character. Passed through unchanged,
	// including its negative default: only a skill that has just been paid for
	// has a distance to hand, and "your first melee attack after moving 5 metres"
	// is a question about that blow rather than about this instant.
	State.MetresMovedBeforeBlow = MetresMovedBeforeBlow;

	// AND HOW MANY ENEMIES THE ATTACK IN HAND STRUCK TOGETHER, by the same
	// argument: a fact about the blow being dealt, passed in by the one caller
	// that has the blow and -1 from every caller that does not. Issue #1515.
	State.EnemiesStruckTogether = EnemiesStruckTogether;

	// AND HOW FAR A CHARGE HAD GONE WHEN THE BLOW IN HAND LANDED, WITH THE RANGE
	// IT USED. Ruled 2026-10-08. Two more facts about the blow being dealt,
	// passed straight through with their negative defaults: only a charge's own
	// blow has them, and the scale `share_of_range_moved` is worth nothing
	// without both. NOT THE DISTANCE MOVED BEFORE THE BLOW, set just above,
	// which is the walk before the skill was pressed.
	State.MetresCharged = MetresCharged;
	State.ChargeRangeMetres = ChargeRangeMetres;

	// AND HOW FAR AWAY THE CHARACTER BEING HIT STOOD, passed straight through for
	// the same reason, including its negative default. Issue #1596. Only a lookup
	// with a target in hand has one, which is the attacker's own attack damage and
	// spell damage; every other caller leaves it unknown and the condition reading
	// it refuses.
	State.TargetDistanceMetres = TargetDistanceMetres;

	// AND WHETHER THAT CHARACTER IS STAGGERED, the second reading of the target
	// and passed through for the same reasons. Issue #45. Only a lookup with a
	// target in hand has one; every other caller leaves it false, and false is
	// what the condition reading it refuses on.
	//
	// NO THIRD VALUE FOR "NOT KNOWN", unlike the distance above, and none is
	// needed. The distance needs -1 because zero is a real distance, so "no
	// target" and "touching" would otherwise be the same reading. A bool has no
	// such collision: "not staggered" and "no target" both mean no bonus.
	State.bTargetIsStaggered = bTargetIsStaggered;

	// AND WHILE A SKILL GADGET'S BLOW IS PRICED, THE GADGET'S AGE AND THE GADGET'S STILLNESS. Ruled 2026-10-16 (S5 b
	// and c): the two gadget-age rows read the real age of the gadget casting, and "while stationary" is judged on the
	// gadget, which stands still, not on the player. Set only inside `UCataclysmSkillEffects::ApplyHit`'s pricing,
	// through `FPricingASkillGadgetsBlow`; every other asker finds nothing here and reads what it read before.
	if (const ACataclysmMinion* PricedFor = SkillGadgetBeingPriced.Get())
	{
		State.MinionSecondsActive = PricedFor->GetGameTimeSinceCreation();
		State.bIsMoving = false;
		State.SecondsSinceMoved = PricedFor->SecondsSinceSkillGadgetPlaced();
		// AND ITS OWN READINGS (the War trees' window 2, 2026-11-28).
		PricedFor->FillGadgetReadings(State);
	}
	// AND PRECISION PLACEMENT'S READING, taken at the last trap's placing (window 2, 2026-11-28).
	State.TrapsMaximumFervourCouldHold = TrapsMaximumFervourCouldHoldAtPlacing;

	// THE CLASS RESOURCE'S MAXIMUM WITH ITS ROWS THAT HOLD NOW, IN ONE PASS, LAST BUT ONE. The War vow options' second
	// slice, V2b, 2026-11-25, ruled in by the coordinating session: with Ragnarok's "Your maximum Fervour is doubled"
	// the bar is 200 over an attribute of 100, and "above 75% Fervour" must mean 151 of 200, not 76.
	//
	// THE ARITHMETIC `AttributePlusWhatWasNotFolded` DOES -- the attribute plus what the line comes to now less what it
	// came to when folded -- with the state built above rather than through `MaximumClassResource`, which asks this
	// function and would not return. Only a line with a row that a state can move is evaluated: an unconditioned,
	// unscaled row comes to the same figure both times.
	//
	// ONE PASS, AND ITS LIMIT. A `class_resource` row that itself asks a Fervour share or a full bar is judged here
	// against the attribute, not against this maximum. No row is written that way.
	//
	// THE FULL BAR AND WHAT MINIONS RESERVE. The Death line's slice C1 judges "full" against `ClassResourceMaximum` less
	// what minions hold back (`ClassResourceReserved`). Both are kept since the Death trees' bundle 3 merge (obligation
	// 8): `ClassResourceAtMaximum` reads this maximum, less that reserve.
	if (State.ClassResourceMaximum >= 0.0f)
	{
		if (const FCataclysmStatInputs* Line = StatInputs.Find(FName(TEXT("class_resource"))))
		{
			bool bMoves = false;
			for (const FCataclysmStatModifier& Row : Line->Modifiers)
			{
				if (Row.Scale != ECataclysmStatScale::Fixed || Row.Condition != ECataclysmStatCondition::Always
					|| Row.Condition2 != ECataclysmStatCondition::Always)
				{
					bMoves = true;
					break;
				}
			}
			if (bMoves)
			{
				const float Folded = UCataclysmStatPipeline::Evaluate(
					Line->Base, Line->Modifiers, FGameplayTagContainer(), FCataclysmStatConditions()).Final;
				const float Now = UCataclysmStatPipeline::Evaluate(
					Line->Base, Line->Modifiers, FGameplayTagContainer(), State).Final;
				State.ClassResourceMaximum = FMath::Max(0.0f, State.ClassResourceMaximum + (Now - Folded));
			}
		}
	}

	// WHO IS ASKING, SET LAST. Issue #1815. `FromHealth` near the top of this
	// function replaces the whole struct, so a field set before it is lost:
	// that is how the first A2 build left this null for every character with a
	// vital set, and both first-hit conditions refused for everyone. Only the
	// strike-history fill in `WithTargetState` reads it.
	State.AskingAbilitySystem = this;

	// AND CHAINED SOULS' SHARE OF WHAT FOLLOWERS HOLD BACK, counted as held, from the reserve filled above (the Death
	// trees' slice C3e, 2026-11-25).
	State.ClassResourceCountedAsHeld = ReservedFervourCountedAsHeld(State.ClassResourceReserved);

	// AND LOW LIFE'S SECOND COUNT OF THE FIRST 100 HELD (the owner's Masochist tree edit, 2026-12-21). EVALUATED ON THE
	// READINGS IN HAND, health's among them, because asking for the stat would fill the conditions again.
	if (const FCataclysmStatInputs* Twice = StatInputs.Find(FName(FervourCountsTwiceStat)))
	{
		const float UpTo =
			UCataclysmStatPipeline::Evaluate(Twice->Base, Twice->Modifiers, FGameplayTagContainer(), State).Final;
		State.ClassResourceCountedAsHeld += FMath::Clamp(State.ClassResourceHeld, 0.0f, FMath::Max(0.0f, UpTo));
	}

	// AND THE SOUL COLLECTOR'S FERVOUR THRESHOLDS REACHED, worked out once from the Fervour counted as held and the points
	// spent, all filled above. The Death trees' slices C3d and C3e (2026-11-25).
	State.FervourThresholdsReached =
		FervourThresholdsReachedFor(UCataclysmStatPipeline::FervourHeldCounted(State), State.ClassPointsSpent);

	// AND WHETHER THE FERVOUR HELD ADDS DAMAGE: not while the Soul Collector holds Death Made Flesh, issue #2951. With no
	// reading, as the thresholds' stats are, because the conditions are being filled and the stat names no condition.
	State.bFervourHeldAddsDamage = StatWithNoReading(FName(UCataclysmFervour::FervourHeldAddsNoDamageStat)) <= 0.0f;

	// AND CALCULATED RISK'S "FOR EVERY 1% OF EVASION CHANCE YOU WOULD HAVE HAD FROM ALL SOURCES", LAST: the `evasion` line with
	// its removal rows left out, ON THE READINGS IN HAND, so evasion that a condition or a count gives now is in it. Until
	// 2026-12-23 it was evaluated with an empty state, and seven rows of the Saboteur's own tree gave it nothing. Not asked
	// for as a stat, because that would fill the conditions again.
	if (bSomeRowAsksEvasionBeforeRemoval)
	{
		const FCataclysmStatInputs* Line = StatInputs.Find(FName(TEXT("evasion")));
		TArray<FCataclysmStatModifier> Kept;
		if (Line)
		{
			for (const FCataclysmStatModifier& Row : Line->Modifiers)
			{
				if (Row.Bucket != ECataclysmStatBucket::Removed)
				{
					Kept.Add(Row);
				}
			}
		}
		// AND WITH THE MAD ENEMIES NEAR COUNTED WHEN ONE OF ITS ROWS ASKS (the Avatar of Madness, for a character in both
		// trees). COUNTED HERE and not by `WithEnemiesInReach`, which fills some of its readings by filling the conditions
		// again and would come back to this place without end; the count itself asks no stat.
		FCataclysmStatConditions ForEvasion = State;
		if (Kept.ContainsByPredicate([](const FCataclysmStatModifier& Row)
			{
				return Row.Condition == ECataclysmStatCondition::MadEnemyNear
					|| Row.Condition2 == ECataclysmStatCondition::MadEnemyNear
					|| Row.Scale == ECataclysmStatScale::PerMadEnemyNear;
			}))
		{
			ForEvasion.MadEnemiesNear = UCataclysmMadness::MadEnemiesNear(GetAvatarActor());
		}
		const UCataclysmCombatAttributeSet* Combat = GetSet<UCataclysmCombatAttributeSet>();
		State.EvasionBeforeRemoval = Line
			? FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(Line->Base, Kept, FGameplayTagContainer(), ForEvasion).Final)
			: (Combat ? Combat->GetEvasion() : 0.0f);
	}
	return State;
}

FCataclysmStatConditions UCataclysmAbilitySystemComponent::WithEnemiesInReach(
	const TArray<FCataclysmStatModifier>& Modifiers,
	FCataclysmStatConditions State) const
{
	// THE WIDEST REACH ANY ROW ASKS ABOUT, and nothing at all if none does.
	// Issue #1597. This loop is the whole cost to a lookup that counts no
	// enemies, which is almost every lookup in the game.
	float Widest = -1.0f;
	// AND SEPARATELY THE WIDEST REACH A CRIPPLED-ENEMY ROW ASKS ABOUT. Issue
	// #1515. Kept apart from `Widest` because it is filled by a different walk
	// -- one that returns the characters, so each can be asked whether it is
	// crippled -- and a lookup asking only about crippled enemies must not pay
	// for the distances-only walk, nor the reverse.
	float WidestCrippled = -1.0f;
	// AND THE WIDEST REACH A BLEEDING-ENEMY ROW ASKS ABOUT, walked with the bodies as the crippled walk is. The War
	// trees' slice E1 (2026-11-27).
	float WidestBleeding = -1.0f;
	// AND THE WIDEST REACH AN `EnemyOfRarityInReach` ROW ASKS ABOUT, walked with the bodies so each can be asked its
	// rung, as the crippled walk is. The Death trees' slice C6b3 (2026-11-25).
	float WidestRarity = -1.0f;
	// AND THE WIDEST REACH A `MinionsInReachAtLeast` ROW ASKS ABOUT, walked over the character's own followers. The Death
	// trees' slice C6d1 (2026-11-25).
	float WidestMinions = -1.0f;
	// AND THE WIDEST REACH A `PerOwnRemainsInReach` ROW ASKS ABOUT, walked over the character's own remains. The Death
	// finish's slice D (2026-11-26), Mantle of Bone.
	float WidestRemains = -1.0f;
	// AND WHETHER A ROW SCALES BY INCREASED MOVEMENT SPEED. The Ravager tree rework of 2026-11-24, Relentless. Filled
	// here, beside the other readings a row has to ask for, so every lookup that builds its state through this function
	// -- `StatForSkill` and the rest -- answers the scale without a change of its own.
	bool bWantsIncreasedMovementSpeed = false;
	// AND WHETHER A ROW SCALES BY THE CLASS RESOURCE'S MAXIMUM. The War vow options' second slice, 2026-11-25, Titan and
	// Unbridled. Filled here for the movement speed reading's reason: the maximum is a pipeline pass of its own.
	bool bWantsMaximumClassResource = false;
	// AND WHETHER A ROW ASKS FOR THE MAD ENEMIES NEAR. The Avatar of Madness, 2026-12-22.
	bool bWantsMadEnemies = false;
	for (const FCataclysmStatModifier& Modifier : Modifiers)
	{
		if (Modifier.Condition == ECataclysmStatCondition::MadEnemyNear
			|| Modifier.Condition2 == ECataclysmStatCondition::MadEnemyNear
			|| Modifier.Scale == ECataclysmStatScale::PerMadEnemyNear)
		{
			bWantsMadEnemies = true;
		}
		if (Modifier.Scale == ECataclysmStatScale::PerPercentOfIncreasedMovementSpeed)
		{
			bWantsIncreasedMovementSpeed = true;
		}
		if (Modifier.Scale == ECataclysmStatScale::PerPointOfMaximumClassResource)
		{
			bWantsMaximumClassResource = true;
		}

		// EITHER CONDITION MAY ASK, since issue #1833 gave a row a second one.
		if (Modifier.Condition == ECataclysmStatCondition::EnemiesInReachAtLeast
			|| Modifier.Condition2 == ECataclysmStatCondition::EnemiesInReachAtLeast
			|| Modifier.Scale == ECataclysmStatScale::PerEnemyInReach
			// AND THE COUNT THAT HOLDS ONLY WHILE ANOTHER ROW'S STACK IS HELD.
			// Ruled by the project owner on 2026-10-17. The same list, read
			// by the same count; the stack is asked by the scale itself.
			|| Modifier.Scale == ECataclysmStatScale::PerEnemyInReachWhileOwnStackHeld)
		{
			Widest = FMath::Max(Widest, Modifier.ReachMetres);
		}
		if (Modifier.Scale == ECataclysmStatScale::PerCrippledEnemyInReach)
		{
			WidestCrippled = FMath::Max(WidestCrippled, Modifier.ReachMetres);
		}
		if (Modifier.Scale == ECataclysmStatScale::PerBleedingEnemyInReach)
		{
			WidestBleeding = FMath::Max(WidestBleeding, Modifier.ReachMetres);
		}
		if (Modifier.Scale == ECataclysmStatScale::PerOwnRemainsInReach)
		{
			WidestRemains = FMath::Max(WidestRemains, Modifier.ReachMetres);
		}
		// AND THE DEATH TREES' SLICE C6b3 (2026-11-25), on either condition: an enemy of a rung within the reach walks
		// the bodies.
		for (const ECataclysmStatCondition Asked : {Modifier.Condition, Modifier.Condition2})
		{
			if (Asked == ECataclysmStatCondition::EnemyOfRarityInReach)
			{
				WidestRarity = FMath::Max(WidestRarity, Modifier.ReachMetres);
			}
			else if (Asked == ECataclysmStatCondition::MinionsInReachAtLeast)
			{
				WidestMinions = FMath::Max(WidestMinions, Modifier.ReachMetres);
			}
		}
	}

	if (bWantsMadEnemies)
	{
		State.MadEnemiesNear = UCataclysmMadness::MadEnemiesNear(GetAvatarActor());
	}

	// THE CLASS RESOURCE'S MAXIMUM WITH ITS ROWS COUNTED, ONLY WHEN A ROW ASKS: Ragnarok's doubling, under "Two-handed
	// weapons only", raises what Titan reads, as ruled on 2026-11-25. `MaximumClassResource` evaluates the
	// `class_resource` line with `CurrentConditions` and not through this function, so it never asks for this reading
	// and cannot ask without end. No class resource set leaves it unknown, which is every enemy.
	if (bWantsMaximumClassResource
		&& HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()))
	{
		State.ClassResourceMaximumNow = MaximumClassResource();
	}

	// THE INCREASES OF THIS CHARACTER'S OWN MOVEMENT SPEED LINE, ONLY WHEN A ROW
	// ASKS. One pipeline pass over that line with the state built the same way,
	// so a conditioned movement row counts while it holds. THE ROWS THAT
	// THEMSELVES ASK FOR THIS SCALE ARE LEFT OUT OF THAT PASS, so a movement row
	// scaled by its own increases cannot ask for itself without end. No line
	// recorded means nothing increased, which is nought rather than unknown: a
	// character with no movement rows has no increased movement speed.
	// AND THE ENEMIES THIS CHARACTER STRUCK IN THE LAST 3 SECONDS, for `enemies_struck_recently` (Dancing Blades). The
	// War trees' slice E1 (2026-11-27). Every hostile within the search radius whose own record says this character
	// struck it inside the window.
	bool bWantsStruckRecently = false;
	for (const FCataclysmStatModifier& Modifier : Modifiers)
	{
		if (Modifier.Scale == ECataclysmStatScale::PerEnemyStruckRecently)
		{
			bWantsStruckRecently = true;
			break;
		}
	}
	if (bWantsStruckRecently)
	{
		State.EnemiesStruckRecently = 0;
		const ACataclysmCharacterBase* Self = Cast<ACataclysmCharacterBase>(GetAvatarActor());
		if (UCataclysmTargetCandidates* Nearby = Self ? UCataclysmTargetCandidates::In(GetWorld()) : nullptr)
		{
			TArray<float> Distances;
			TArray<ACataclysmCharacterBase*> Bodies;
			Nearby->HostileActorsWithinMetres(Self, Self->GetActorLocation(),
											  StruckRecentlySearchMetres, Distances, Bodies);
			for (const ACataclysmCharacterBase* Body : Bodies)
			{
				const UCataclysmAbilitySystemComponent* Theirs =
					Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Body));
				const float Ago = Theirs ? Theirs->SecondsSinceStruckBy(this) : -1.0f;
				if (Ago >= 0.0f && Ago <= StruckRecentlySeconds)
				{
					++State.EnemiesStruckRecently;
				}
			}
		}
	}

	if (bWantsIncreasedMovementSpeed)
	{
		const FCataclysmStatInputs* Movement = StatInputs.Find(FName(TEXT("movement_speed")));
		float Increased = 0.0f;
		if (Movement)
		{
			TArray<FCataclysmStatModifier> NotAskingForItself;
			NotAskingForItself.Reserve(Movement->Modifiers.Num());
			for (const FCataclysmStatModifier& Row : Movement->Modifiers)
			{
				if (Row.Scale != ECataclysmStatScale::PerPercentOfIncreasedMovementSpeed)
				{
					NotAskingForItself.Add(Row);
				}
			}
			Increased = UCataclysmStatPipeline::Evaluate(
				Movement->Base, NotAskingForItself, FGameplayTagContainer(),
				WithEnemiesInReach(NotAskingForItself, CurrentConditions())).SumOfIncreases;
		}
		State.IncreasedMovementSpeedPercent = FMath::Max(0.0f, Increased);
	}

	// A ROW THAT ASKS WITHOUT A REACH IS STILL NOTHING TO WALK. Its own
	// reach is -1, so it counts nobody either way, and a list of such rows
	// leaves both reaches negative and walks no characters.
	//
	// BOTH, NOT EITHER. This returned early on `Widest` alone before issue
	// #1515, which was right while it was the only list. Left that way, a
	// character whose only nearby-enemy row is a crippled one would return
	// here with the crippled list empty, and Grinding Halt would grant nothing
	// with nothing reporting why.
	// AND THE CHARACTER'S OWN REMAINS WITHIN THE WIDEST REACH A ROW ASKS ABOUT, BEFORE THE RETURN BELOW, for the reason the
	// followers' walk is: Mantle of Bone, the Death finish's slice D (2026-11-26). Measured from the avatar along the floor.
	if (WidestRemains > 0.0f)
	{
		UCataclysmRemains::DistancesOfOwnRemains(GetAvatarActor(), WidestRemains * 100.0f,
												 State.OwnRemainsDistancesMetres);
	}

	if (Widest <= 0.0f && WidestCrippled <= 0.0f && WidestBleeding <= 0.0f && WidestRarity <= 0.0f
		&& WidestMinions <= 0.0f)
	{
		return State;
	}

	// MEASURED FROM THE AVATAR AND NOT FROM THIS COMPONENT'S OWNER. A
	// player's ability system lives on its player state, which stands
	// nowhere; the avatar is the body the rows are about. An ability system
	// with no avatar has no position, so there is nothing near it.
	// AND THE COMMANDER'S OWN FOLLOWERS WITHIN THE WIDEST REACH A ROW ASKS ABOUT, for `MinionsInReachAtLeast`. The Death
	// trees' slice C6d1 (2026-11-25). `UCataclysmCommand::ThingsCommandedBy` is the one list of a commander's minions,
	// imps and thralls. FROM THE AVATAR, WHATEVER ITS CLASS, and before the character-only return below: a commander
	// need not be a character, and window death3-w2 found this count never ran for one that was not.
	if (WidestMinions > 0.0f)
	{
		if (const AActor* Commander = GetAvatarActor())
		{
			const FVector From = Commander->GetActorLocation();
			for (const AActor* Follower : UCataclysmCommand::ThingsCommandedBy(Commander, WidestMinions * 100.0f))
			{
				if (IsValid(Follower))
				{
					State.OwnMinionDistancesMetres.Add(FVector::Dist(From, Follower->GetActorLocation()) / 100.0f);
				}
			}
		}
	}

	const ACataclysmCharacterBase* Character =
		Cast<ACataclysmCharacterBase>(GetAvatarActor());
	if (!Character)
	{
		return State;
	}

	// NO SUBSYSTEM MEANS NO LISTS, which is what a world built without
	// subsystems gives. The conditions keep their empty list and every row
	// that counts enemies grants nothing, which is the same answer an empty
	// room gives.
	if (UCataclysmTargetCandidates* Candidates =
			UCataclysmTargetCandidates::In(GetWorld()))
	{
		if (Widest > 0.0f)
		{
			Candidates->HostileDistancesWithinMetres(
				Character, Character->GetActorLocation(), Widest,
				State.HostileDistancesMetres);
		}

		// AND EACH HOSTILE'S RARITY RUNG, WHILE ITS BODY IS IN HAND, for `EnemyOfRarityInReach`. The Death trees'
		// slice C6b3 (2026-11-25). Only a creature has a rung; anything else is kept as -1, which no rung reaches.
		if (WidestRarity > 0.0f)
		{
			TArray<ACataclysmCharacterBase*> Bodies;
			Candidates->HostileActorsWithinMetres(
				Character, Character->GetActorLocation(), WidestRarity,
				State.HostileRarityDistancesMetres, Bodies);
			State.HostileRarityRungs.Reset(Bodies.Num());
			for (const ACataclysmCharacterBase* Body : Bodies)
			{
				const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Body);
				State.HostileRarityRungs.Add(Creature ? Creature->RarityStep : -1);
			}
		}

		// AND THE CRIPPLED ONES, ASKED WHILE EACH BODY IS IN HAND. Issue #1515.
		// A distance cannot be tested for a gameplay tag, which is the whole
		// reason `HostileActorsWithinMetres` exists beside the walk above.
		if (WidestCrippled > 0.0f)
		{
			TArray<float> Distances;
			TArray<ACataclysmCharacterBase*> Bodies;
			Candidates->HostileActorsWithinMetres(
				Character, Character->GetActorLocation(), WidestCrippled,
				Distances, Bodies);

			// A TAG THE TABLE DOES NOT HOLD MATCHES NOTHING, so a renamed or
			// missing Cripple effect counts nobody rather than everybody. The
			// same refusal `UCataclysmDebuffs::CrippleTag` documents.
			const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
			if (Cripple.IsValid())
			{
				for (int32 Index = 0; Index < Bodies.Num(); ++Index)
				{
					// `HasTag` AND NOT `HasTagExact`, so an effect granting a
					// child of the Cripple tag still counts. `TagsOnActor`
					// returns explicit tags, and `HasTag` reads their implied
					// parents when it compares.
					if (Bodies[Index]
						&& UCataclysmDebuffs::TagsOnActor(Bodies[Index])
							   .HasTag(Cripple))
					{
						State.CrippledHostileDistancesMetres.Add(Distances[Index]);
					}
				}
			}
		}

		// AND THE BLEEDING ONES, THE SAME WALK ON THE BLEED'S TAG. The War trees' slice E1 (2026-11-27). A tag the
		// vocabulary does not hold matches nobody, as the Cripple's does.
		if (WidestBleeding > 0.0f)
		{
			TArray<float> Distances;
			TArray<ACataclysmCharacterBase*> Bodies;
			Candidates->HostileActorsWithinMetres(
				Character, Character->GetActorLocation(), WidestBleeding, Distances, Bodies);
			const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
			if (Bleed.IsValid())
			{
				for (int32 Index = 0; Index < Bodies.Num(); ++Index)
				{
					if (Bodies[Index] && UCataclysmDebuffs::TagsOnActor(Bodies[Index]).HasTag(Bleed))
					{
						State.BleedingHostileDistancesMetres.Add(Distances[Index]);
					}
				}
			}
		}
	}

	return State;
}

FCataclysmStatConditions UCataclysmAbilitySystemComponent::WithTargetState(
	const TArray<FCataclysmStatModifier>& Modifiers, const AActor* Target,
	FCataclysmStatConditions State)
{
	// WHO THE LOOKUP IS ABOUT, ALWAYS, AND BEFORE THE EARLY RETURN BELOW. Issue
	// #1833, phase 2. A pointer costs nothing to copy, which is why it is not
	// held back until some row asks as the readings below are. Only
	// `PerConsecutiveHit` reads it.
	State.LookupTarget = Target;

	// NOTHING UNLESS A ROW ACTUALLY ASKS, the shape `WithEnemiesInReach` above
	// uses and for a cost this project has already measured and named. Issue
	// #1515. `UCataclysmDebuffs::DamageAgainstSharedDebuff` reads its stat before
	// comparing anything and says why in its own words: "asking the other way
	// round would walk two tag containers on every blow anybody strikes." A walk
	// here would be a third, on every blow every creature in the game throws.
	//
	// ONE PASS ANSWERS BOTH QUESTIONS, which is why the health reading was added
	// here rather than in a second wrapper beside this one. A lookup asking about
	// neither pays one walk of its own modifier list and nothing else.
	bool bWantsAilments = false;
	bool bWantsHealth = false;
	bool bWantsBoss = false;
	bool bWantsHistory = false;
	bool bWantsZone = false;
	bool bWantsSiphon = false;
	bool bWantsSilence = false;
	bool bWantsMoving = false;
	bool bWantsYourCurse = false;
	bool bWantsYourPoisonOrBleed = false;
	bool bWantsNearKill = false;
	bool bWantsBehind = false;
	bool bWantsMovementSkillHit = false;
	bool bWantsNecrosis = false;
	bool bWantsShadowMark = false;
	bool bWantsThreatAgainstYou = false;
	bool bWantsRarity = false;
	bool bWantsTrapHistory = false;
	bool bWantsNeighbours = false;
	bool bWantsAlone = false;
	bool bWantsInnerHalf = false;
	bool bWantsCannotMove = false;
	bool bWantsMadness = false;
	bool bWantsNearestOther = false;
	for (const FCataclysmStatModifier& Modifier : Modifiers)
	{
		// BOTH CONDITIONS ASK, the second as the first does. Issue #1833, ruled
		// 2026-09-30: a row naming two states must gather what either needs, or
		// the one this switch never saw is judged against an empty field.
		for (const ECataclysmStatCondition Asked : {Modifier.Condition, Modifier.Condition2})
		{
			switch (Asked)
			{
			case ECataclysmStatCondition::TargetCarriesCripple:
			case ECataclysmStatCondition::TargetCarriesCrippleAndWeaken:
			// AND THE VOID SPLINTER, WHICH MUST BE LISTED HERE OR IT READS NOTHING.
			// Issue #1642. `TargetDebuffs` is filled only when some modifier in this
			// lookup asks about an ailment, so a condition missing from this switch
			// is judged against an empty container, answers false every time, and
			// the row grants nothing with no error anywhere.
			case ECataclysmStatCondition::TargetCarriesVoidSplinter:
			// AND THE TWO THAT ASK ABOUT ANY DEBUFF. Issue #1815.
			case ECataclysmStatCondition::TargetCarriesAnyDebuff:
			case ECataclysmStatCondition::TargetCarriesADot:
			// AND A BLEED, the War trees' slice E1 (2026-11-27).
			case ECataclysmStatCondition::TargetCarriesBleed:
				bWantsAilments = true;
				break;
			case ECataclysmStatCondition::TargetHealthBelowPercent:
			// AND FULL HEALTH, the Death trees' slice C6b1: the same health share.
			case ECataclysmStatCondition::TargetAtFullHealth:
				bWantsHealth = true;
				break;
			// AND WHETHER IT IS STRUCK FROM BEHIND, the Death trees' slice C6b1.
			case ECataclysmStatCondition::TargetStruckFromBehind:
				bWantsBehind = true;
				break;
			// AND WHETHER THE TARGET IS A BOSS, LISTED HERE FOR THE REASON THE
			// AILMENT COMMENT ABOVE GIVES. Issue #1815. A condition missing from
			// this switch is judged against a field nothing filled, answers false
			// every time, and the row grants nothing with no error anywhere.
			case ECataclysmStatCondition::TargetIsBoss:
			case ECataclysmStatCondition::TargetIsNotBoss:
				bWantsBoss = true;
				break;
			case ECataclysmStatCondition::TargetNotYetStruckByYou:
			case ECataclysmStatCondition::TargetNotYetCritByYou:
			// AND HOW LONG AGO, from the same record. Issue #1515, Set Upon.
			case ECataclysmStatCondition::TargetDamagedByYouWithinSeconds:
				bWantsHistory = true;
				break;
			// AND WHETHER THE TARGET STOOD NEAR A KILL OF THE ASKER'S, Grim Wake, the Death trees' slice C4c2.
			case ECataclysmStatCondition::TargetNearYourKillWithinSeconds:
				bWantsNearKill = true;
				break;
			// AND WHETHER THE ASKER'S MOVEMENT SKILL STRUCK THE TARGET, Glancing Cuts, the Death trees' slice C6b2.
			case ECataclysmStatCondition::TargetStruckByYourMovementSkillWithinSeconds:
				bWantsMovementSkillHit = true;
				break;
			// AND WHETHER THE TARGET CARRIES NECROSIS, Grave Cold, the Death trees' slice C6d1.
			case ECataclysmStatCondition::TargetCarriesNecrosis:
				bWantsNecrosis = true;
				break;
			// AND WHETHER IT CARRIES THE ASKER'S OWN MARK, the Shadow's Deathmark (the Death trees' slice C6e).
			case ECataclysmStatCondition::TargetMarkedByYou:
				bWantsShadowMark = true;
				break;
			// AND WHETHER IT HOLDS THREAT AGAINST THE ASKER, Guard the Master (slice M3 of the minion threat build).
			case ECataclysmStatCondition::TargetHasThreatAgainstYou:
				bWantsThreatAgainstYou = true;
				break;
			// AND WHETHER THE TARGET STANDS IN ONE OF THE ASKER'S ZONES, LISTED HERE FOR THE REASON THE
			// AILMENT COMMENT ABOVE GIVES. Ruled 2026-10-06.
			case ECataclysmStatCondition::TargetStandsInYourZone:
				bWantsZone = true;
				break;
			// AND WHETHER THE TARGET IS IN THE ASKER'S SIPHON. The Death trees' slice C2 (2026-11-25).
			case ECataclysmStatCondition::TargetInYourSiphon:
				bWantsSiphon = true;
				break;
			// AND WHETHER THE TARGET IS SILENCED, LISTED HERE FOR THE REASON THE AILMENT COMMENT ABOVE GIVES. Ruled
			// 2026-10-17, for the Null Emperor 6-piece's gain of Void.
			case ECataclysmStatCondition::TargetIsSilenced:
				bWantsSilence = true;
				break;
			// AND WHETHER THE TARGET IS MOVING, LISTED HERE FOR THE REASON THE AILMENT COMMENT ABOVE GIVES. Ruled
			// 2026-10-23 (#2235), for a damage over time tick worth more while the enemy it lands on moves.
			case ECataclysmStatCondition::TargetIsMoving:
				bWantsMoving = true;
				break;
			// AND WHETHER THE TARGET CARRIES A CURSE THE ASKER LAID, LISTED HERE FOR THE REASON THE AILMENT COMMENT
			// ABOVE GIVES. The demonic tree rework of 2026-11-24: Subjugator and Long Servitude.
			case ECataclysmStatCondition::TargetCarriesYourCurse:
				bWantsYourCurse = true;
				break;
			// AND WHETHER IT CARRIES THE ASKER'S POISON OR BLEED, the Death trees' slice C4a (2026-11-25): Death's
			// Patience, asked at a kill against the slain creature.
			case ECataclysmStatCondition::TargetCarriesYourPoisonOrBleed:
			// AND YOUR POISON ALONE, the Death trees' slice C6b1, filled beside it.
			case ECataclysmStatCondition::TargetCarriesYourPoison:
				bWantsYourPoisonOrBleed = true;
				break;
			// AND THE TARGET'S RARITY RUNG, the Death trees of 2026-11-24: "Elite or stronger", and the Soul
			// Collector's Fervour a kill by the slain creature's rung.
			case ECataclysmStatCondition::TargetRarityAtLeast:
			case ECataclysmStatCondition::TargetRarityIs:
				bWantsRarity = true;
				break;
			// AND WHETHER THE TARGET HAS SET OFF A TRAP OF THE ASKER'S, LISTED HERE FOR THE REASON THE AILMENT COMMENT
			// ABOVE GIVES. The Saboteur's device conditions, 2026-11-25 (Ambush).
			case ECataclysmStatCondition::TargetNotYetTriggeredYourTrap:
				bWantsTrapHistory = true;
				break;
			// AND WHO STANDS NEAR THE TARGET, WHETHER NOBODY DOES, AND WHERE IT STANDS IN THE AREA STRUCK: the Singularity's
			// tree, stage 2 (2026-12-21).
			case ECataclysmStatCondition::TargetNeighboursAtLeast:
				bWantsNeighbours = true;
				break;
			case ECataclysmStatCondition::TargetStandsAlone:
				bWantsAlone = true;
				break;
			case ECataclysmStatCondition::TargetInInnerHalfOfArea:
				bWantsInnerHalf = true;
				break;
			// AND WHETHER IT CANNOT MOVE: The Maw's Nowhere Quick (2026-12-22).
			case ECataclysmStatCondition::TargetCannotMove:
				bWantsCannotMove = true;
				break;
			// AND ITS MADNESS AND FEAR, AND WHO OF ITS OWN SIDE STANDS NEAREST: the Avatar of Madness (2026-12-22).
			case ECataclysmStatCondition::TargetIsMadOrFrightened:
			case ECataclysmStatCondition::TargetIsFrightened:
			case ECataclysmStatCondition::TargetStruckByAnEnemyWithinSeconds:
			case ECataclysmStatCondition::TargetMadnessOrFearEndedWithinSeconds:
				bWantsMadness = true;
				break;
			case ECataclysmStatCondition::TargetHasAnotherEnemyWithinMetres:
				bWantsNearestOther = true;
				break;
			default:
				break;
			}
		}

		// A SCALE ASKS TOO, and asks separately from the condition. Issue
		// #1815: "Each unique debuff on an enemy increases your crit chance
		// against them" carries no condition at all, so the switch above never
		// sees it, and without this its count would read an empty container.
		if (Modifier.Scale == ECataclysmStatScale::PerTargetDebuff)
		{
			bWantsAilments = true;
		}
		// AND THE TARGET'S MISSING HEALTH, the War trees' slice E1 (2026-11-27): the same health share the condition
		// `target_health_below` reads.
		if (Modifier.Scale == ECataclysmStatScale::PerPercentOfTargetHealthMissing)
		{
			bWantsHealth = true;
		}

		// AND THE OTHER ENEMIES NEAR THE TARGET, the count the condition above reads.
		if (Modifier.Scale == ECataclysmStatScale::PerTargetNeighbour)
		{
			bWantsNeighbours = true;
		}

		// AND WHERE THE TARGET STANDS IN THE AREA STRUCK, as the inner-half condition above asks.
		if (Modifier.Scale == ECataclysmStatScale::PerPercentNearerTheCentreOfArea)
		{
			bWantsInnerHalf = true;
		}

		// AND ITS STACKS OF MADNESS, which the same reading gives.
		if (Modifier.Scale == ECataclysmStatScale::PerTargetMadnessStack)
		{
			bWantsMadness = true;
		}

		// EVERY FLAG DECLARED ABOVE IS IN THIS LIST AND THE ONE BELOW. The Death trees' slice C4c2 (2026-11-25) found
		// three that were in neither -- the Siphon's of slice C2, the poison-or-bleed of C4a and its own near kill -- so
		// a stat line whose only question about the target was one of them returned below before the fill, and the
		// condition refused. `tools/tests/test_charge_and_placed_action_names_match_the_engine.py` holds the lists
		// to the declarations. AND THE TRAP HISTORY, which both tests left out until window war2-w1 found Ambush's row
		// refused: a row whose only condition is `TargetNotYetTriggeredYourTrap` returned below before the history was
		// read.
		if (bWantsAilments && bWantsHealth && bWantsBoss && bWantsHistory && bWantsZone && bWantsSiphon
			&& bWantsSilence && bWantsMoving && bWantsYourCurse && bWantsYourPoisonOrBleed && bWantsNearKill
			&& bWantsBehind && bWantsMovementSkillHit && bWantsRarity && bWantsNecrosis && bWantsShadowMark
			&& bWantsThreatAgainstYou && bWantsTrapHistory && bWantsNeighbours && bWantsAlone && bWantsInnerHalf
			&& bWantsCannotMove && bWantsMadness && bWantsNearestOther)
		{
			// NOTHING LEFT TO LEARN, so stop rather than walking the rest.
			break;
		}
	}

	// NO ROW ASKING AND NO TARGET BOTH LEAVE EVERYTHING UNREAD, and unread is
	// what the conditions refuse on -- an empty container for the ailments and a
	// negative percentage for the health. The two cases are not distinguished
	// because nothing could do anything differently with the distinction: a
	// lookup with no row asking has no condition to answer.
	if (!Target
		|| (!bWantsAilments && !bWantsHealth && !bWantsBoss && !bWantsHistory && !bWantsZone && !bWantsSiphon
			&& !bWantsSilence && !bWantsMoving && !bWantsYourCurse && !bWantsYourPoisonOrBleed && !bWantsNearKill
			&& !bWantsBehind && !bWantsMovementSkillHit && !bWantsRarity && !bWantsNecrosis && !bWantsShadowMark
			&& !bWantsThreatAgainstYou && !bWantsTrapHistory && !bWantsNeighbours && !bWantsAlone && !bWantsInnerHalf
			&& !bWantsCannotMove && !bWantsMadness && !bWantsNearestOther))
	{
		return State;
	}

	// WHETHER IT CANNOT MOVE: "held, rooted, stunned or knocked down" (The Maw, 2026-12-22). A root is a pin.
	if (bWantsCannotMove)
	{
		State.bTargetCannotMove = UCataclysmSkillEffects::IsPinned(Target) || UCataclysmSkillEffects::CannotAct(Target);
	}

	// WHO STANDS NEAR THE TARGET, AND WHETHER NOBODY DOES: the Singularity's tree, stage 2 (2026-12-21). THE ASKER'S OWN
	// ENEMIES, counted by the one function that counts them.
	if (bWantsNeighbours && State.AskingAbilitySystem)
	{
		State.TargetNeighbours = UCataclysmNeighbours::Count(State.AskingAbilitySystem, Target);
	}
	if (bWantsAlone && State.AskingAbilitySystem)
	{
		State.bTargetStandsAlone = UCataclysmNeighbours::RealCount(
			State.AskingAbilitySystem->GetAvatarActor(), Target, UCataclysmNeighbours::AloneMetres) == 0;
	}

	// AND ITS MADNESS AND FEAR, AND THE ENEMY NEAREST TO IT (the Avatar of Madness, 2026-12-22).
	if (bWantsMadness)
	{
		const FCataclysmMadnessReading Reading = UCataclysmMadness::ReadingOf(Target);
		State.bTargetIsMad = Reading.bMad;
		State.bTargetIsFrightened = Reading.bFrightened;
		State.SecondsSinceTargetStruckByAnEnemy = Reading.SecondsSinceStruckByAnEnemy;
		State.SecondsSinceTargetMadnessEnded = Reading.SecondsSinceEnded;
		State.TargetMadnessStacks = Reading.Stacks;
	}
	if (bWantsNearestOther && State.AskingAbilitySystem)
	{
		TArray<float> Metres;
		UCataclysmNeighbours::Around(State.AskingAbilitySystem->GetAvatarActor(), Target,
									 UCataclysmMadness::MadEnemiesNearMetres, &Metres);
		State.NearestOtherEnemyToTargetMetres = Metres.IsEmpty() ? -1.0f : Metres[0];
	}

	// AND WHERE IT STANDS IN THE AREA THE BLOW BEING PRICED STRIKES, which `ApplyHit` puts on the striker.
	if (bWantsInnerHalf)
	{
		const UCataclysmAbilitySystemComponent* Asker =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		State.bTargetInInnerHalfOfArea = Asker && Asker->StrikingArea().IsSet()
			&& Asker->StrikingArea()->InnerHalfHolds(Target->GetActorLocation());
		State.TargetPercentOfTheWayToTheCentre = Asker && Asker->StrikingArea().IsSet()
			? FMath::RoundToInt32(100.0f * (1.0f - Asker->StrikingArea()->ShareOfTheWayToTheEdge(Target->GetActorLocation())))
			: 0;
	}

	// WHETHER THE TARGET CARRIES A CURSE THE ASKER LAID. The demonic tree rework of 2026-11-24. THE ASKER IS THE
	// ABILITY SYSTEM'S AVATAR, the character a curse names as its instigator; for a minion's blow that is its
	// summoner, whose component the minion's damage is read through. No asker in hand leaves it false, which refuses.
	if (bWantsYourCurse && State.AskingAbilitySystem)
	{
		State.bTargetCarriesYourCurse = UCataclysmRisenImps::CarriesCurseLaidBy(
			Target, State.AskingAbilitySystem->GetAvatarActor());
	}

	// AND HOW LONG AGO IT STOOD NEAR A KILL OF THE ASKER'S, from the record kept on it (the Death trees' slice C4c2).
	if (bWantsNearKill && State.AskingAbilitySystem)
	{
		if (const UCataclysmAbilitySystemComponent* Marked =
				Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target)))
		{
			State.SecondsSinceNearYourKill = Marked->SecondsSinceNearKillBy(State.AskingAbilitySystem);
		}
	}

	// AND WHETHER IT CARRIES NECROSIS, from anyone (the Death trees' slice C6d1, 2026-11-25).
	if (bWantsNecrosis)
	{
		const FGameplayTag Necrosis = UCataclysmDebuffs::NecrosisTag();
		const UAbilitySystemComponent* Carrier = UCataclysmTargeting::AbilitySystemOf(Target);
		State.bTargetCarriesNecrosis = Necrosis.IsValid() && Carrier && Carrier->HasMatchingGameplayTag(Necrosis);
	}

	// AND WHETHER IT CARRIES THE ASKER'S OWN MARK (the Death trees' slice C6e, 2026-11-25).
	if (bWantsShadowMark)
	{
		const UCataclysmAbilitySystemComponent* Marker =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		State.bTargetMarkedByYou = Marker && Marker->HoldsShadowMarkOn(Target);
	}

	// AND WHETHER IT HOLDS THREAT AGAINST THE ASKER, in the asker's own minion threat table (slice M3 of the minion threat
	// build, 2026-12-09): for a minion's blow the asker is its summoner, the player whose table it is.
	if (bWantsThreatAgainstYou)
	{
		const UAbilitySystemComponent* Asker = State.AskingAbilitySystem;
		const AActor* Player = Asker ? Asker->GetAvatarActor() : nullptr;
		const UCataclysmMinionThreat* Threat = Player ? UCataclysmMinionThreat::In(Player->GetWorld()) : nullptr;
		State.bTargetHasThreatAgainstYou = Threat
			&& Threat->ThreatOf(Player, Target).AgainstPlayer > UCataclysmMinionThreat::CountsAgainstYouAbove;
	}

	// AND HOW LONG AGO THE ASKER'S MOVEMENT SKILL STRUCK IT, from the record kept on it (the Death trees' slice C6b2).
	if (bWantsMovementSkillHit && State.AskingAbilitySystem)
	{
		if (const UCataclysmAbilitySystemComponent* Struck =
				Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target)))
		{
			State.SecondsSinceStruckByYourMovementSkill =
				Struck->SecondsSinceStruckByMovementSkillOf(State.AskingAbilitySystem);
		}
	}

	// AND WHETHER IT CARRIES A POISON OR A BLEED THE ASKER APPLIED, the same way (the Death trees' slice C4a).
	if (bWantsYourPoisonOrBleed && State.AskingAbilitySystem)
	{
		State.bTargetCarriesYourPoisonOrBleed = UCataclysmDebuffs::CarriesPoisonOrBleedLaidBy(
			Target, State.AskingAbilitySystem->GetAvatarActor());
		// AND A POISON ALONE, the Death trees' slice C6b1 (2026-11-25).
		State.bTargetCarriesYourPoison =
			UCataclysmDebuffs::CarriesPoisonLaidBy(Target, State.AskingAbilitySystem->GetAvatarActor());
	}

	// AND WHETHER IT IS STRUCK FROM BEHIND: the asker inside the rear arc of the target's facing, or the asker's skill
	// counting every hit as from behind (`RearHits=1`, marked on the asker around the hit). The Death trees' slice C6b1.
	// FROM WHERE THE BLOW IS STRUCK, when that is another place (`SetStrikingFrom`, 2026-12-21).
	if (bWantsBehind && State.AskingAbilitySystem)
	{
		const UCataclysmAbilitySystemComponent* Asker =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		const AActor* Striker = State.AskingAbilitySystem->GetAvatarActor();
		State.bTargetStruckFromBehind = (Asker && Asker->IsStrikingFromBehindByRule())
			|| (Asker && Asker->StrikingFrom().IsSet()
					? UCataclysmSkillEffects::IsBehindFrom(Asker->StrikingFrom().GetValue(), Target)
						|| UCataclysmSkillEffects::CountsEveryHitAsFromBehind(Striker)
					: UCataclysmSkillEffects::IsBehind(Striker, Target));
	}

	// THE TARGET'S RARITY RUNG, the Death trees of 2026-11-24: the rung the spawner set, as `IsBoss` reads it below.
	// ANYTHING THAT IS NOT A CREATURE LEAVES -1, which both rarity conditions refuse.
	if (bWantsRarity)
	{
		if (const ACataclysmEnemyCharacter* Creature = Cast<const ACataclysmEnemyCharacter>(Target))
		{
			State.TargetRarityStep = UCataclysmEating::RungCounted(
				Cast<UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem), Target, Creature->RarityStep);
		}
	}

	// WHETHER THE TARGET IS SILENCED NOW. Ruled 2026-10-17. Its tag, read through `UCataclysmSilence`, the one place
	// that names it.
	if (bWantsSilence)
	{
		State.bTargetIsSilenced = UCataclysmSilence::IsSilenced(Target);
	}

	// WHETHER THE TARGET IS MOVING NOW. Ruled 2026-10-23 (#2235). What its own ability system's last movement sample
	// saw, the reading `while_moving` takes from the asker's; a target with no ability system of this project's is
	// read as standing, which refuses.
	if (bWantsMoving)
	{
		const UCataclysmAbilitySystemComponent* Walking =
			Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target));
		State.bTargetIsMoving = Walking && Walking->IsMoving();
	}

	// WHETHER "YOU" HAVE STRUCK IT YET. Issue #1815, the first hit against each
	// enemy. The target keeps the record and the state says who is asking; both
	// are needed, so a lookup missing either leaves the reading unknown and the
	// two conditions refuse.
	if (bWantsHistory && State.AskingAbilitySystem)
	{
		if (const UCataclysmAbilitySystemComponent* Struck =
				Cast<const UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Target)))
		{
			// A BLOW THAT IS NO HIT IS NEVER THE FIRST HIT, whether or not one has landed (`FPricingABlow`, 2026-12-23).
			const UCataclysmAbilitySystemComponent* const Dealing =
				Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
			State.bTargetStruckByYou =
				Struck->WasHitBy(State.AskingAbilitySystem) || (Dealing && Dealing->bBlowInHandIsNoHit);
			State.bTargetCritByYou =
				Struck->WasCriticallyStruckBy(State.AskingAbilitySystem);
			State.SecondsSinceStruckByYou =
				Struck->SecondsSinceStruckBy(State.AskingAbilitySystem);
			State.bTargetStrikeHistoryKnown = true;
		}
	}

	// WHETHER THE TARGET HAS SET OFF A TRAP OF THE ASKER'S OTHER THAN THE ONE WHOSE BLOW THIS IS. The Saboteur's device
	// conditions, 2026-11-25 (Ambush). The target keeps the record, as it keeps who has struck it; the trap is the one
	// `TrapDamageNamingTrap` is pricing on the asker's component, and none for any other lookup. Read through the state's
	// asker because this function is static.
	if (bWantsTrapHistory && State.AskingAbilitySystem)
	{
		const UCataclysmAbilitySystemComponent* Asker =
			Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem);
		if (const UCataclysmAbilitySystemComponent* Struck =
				Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target)))
		{
			State.bTargetTriggeredAnotherTrapOfYours = Struck->TriggeredATrapOfOtherThan(
				State.AskingAbilitySystem, Asker ? Asker->TrapWhoseBlowIsPriced : TWeakObjectPtr<const AActor>(),
				Asker ? Asker->TrapTriggeringWhoseBlowIsPriced : 0);
			State.bTargetTrapHistoryKnown = true;
		}
	}

	// `OpponentCarriesWeaken` IS DELIBERATELY NOT IN THAT SWITCH. It reads
	// `State.Blow.OpponentDebuffs`, which is the other end of the blow and is
	// filled where the incoming hit is built, not here. A row carrying it is
	// asking about whoever struck this character, and this function has the
	// character this one is striking. Answering it from here would read the
	// ailments of the wrong character, which is the exact fault the separate
	// names exist to prevent.
	// WHETHER IT STANDS IN A ZONE THE ASKER'S SKILL LEFT. Ruled 2026-10-06. The world's ground zones are walked,
	// as the zone's own regeneration rule walks them: no list of a character's zones is kept. Only when a row asks,
	// so a character with no such row pays nothing. THE ASKER IS THE ABILITY SYSTEM'S AVATAR, which is the owner a
	// skill's zone is given.
	if (bWantsZone && State.AskingAbilitySystem)
	{
		const AActor* Asker = State.AskingAbilitySystem->GetAvatarActor();
		const FVector Standing = Target->GetActorLocation();
		for (TActorIterator<ACataclysmGroundZone> Zone(Target->GetWorld()); Asker && Zone; ++Zone)
		{
			// NOT A ZONE THAT IS NONE OF ITS OWNER'S PERSISTENT AREAS: the temporal rift, 2026-10-19.
			if (Zone->GetOwner() == Asker && !Zone->bIsNotAPersistentArea && Zone->Covers(Standing))
			{
				State.bTargetStandsInYourZone = true;
				break;
			}
		}
	}

	// WHETHER IT IS IN THE ASKER'S SIPHON, from the asker's own record. The Death trees' slice C2 (2026-11-25). Only
	// when a row asks, as the zone above.
	if (bWantsSiphon && State.AskingAbilitySystem)
	{
		if (const UCataclysmAbilitySystemComponent* Asker =
				Cast<const UCataclysmAbilitySystemComponent>(State.AskingAbilitySystem))
		{
			State.bTargetInYourSiphon = Asker->HasInSiphon(Target);
		}
	}

	if (bWantsAilments)
	{
		State.TargetDebuffs = UCataclysmDebuffs::TagsOnActor(Target);
	}

	if (bWantsBoss)
	{
		// THE SAME TEST THE STUN RULE USES, so "a boss" means one thing in the
		// game. `ACataclysmEnemyCharacter::IsBoss` derives it from the rarity the
		// spawner set rather than from a flag or a tag. Issue #1815.
		//
		// ANYTHING THAT IS NOT AN ENEMY CHARACTER IS NOT A BOSS, which is
		// ordinary rather than a fault: a patch of burning ground and a piece of
		// terrain are both actors and neither is a boss. The cast failing leaves
		// this false, which is the refusing direction.
		if (const ACataclysmEnemyCharacter* Enemy =
				Cast<const ACataclysmEnemyCharacter>(Target))
		{
			State.bTargetIsBoss = Enemy->IsBoss();
		}

		// AND THAT IT WAS LOOKED AT, WHICH BOTH HALVES OF THE PAIR ASK FIRST.
		// Set even when the cast failed: "this is not an enemy character" is a
		// read answer of "not a boss", not an absence of one. Issue #1815.
		State.bTargetIsBossKnown = true;
	}

	if (bWantsHealth)
	{
		// THE SHARED ARITHMETIC, so the two ends of a blow cannot compute a
		// share differently. `FromHealth` clamps to 0-100 and leaves the
		// reading negative when the maximum is not positive, which is the
		// "cannot be read" case the condition refuses on.
		//
		// A TARGET WITH NO ABILITY SYSTEM IS THAT CASE TOO, and it is ordinary
		// rather than a fault: a patch of burning ground and a piece of terrain
		// are both actors and neither has health.
		if (const UAbilitySystemComponent* Struck =
				UCataclysmTargeting::AbilitySystemOf(Target))
		{
			State.TargetHealthPercent =
				FCataclysmStatConditions::FromHealth(
					UCataclysmHealthDebt::HealthCounted(Struck),
					Struck->GetNumericAttribute(
						UCataclysmVitalAttributeSet::GetMaxHealthAttribute()))
					.HealthPercent;
		}
	}

	return State;
}

const TCHAR* UCataclysmAbilitySystemComponent::HealthCostStrikeStat = TEXT("health_cost_strike_damage_per_percent");
const TCHAR* UCataclysmAbilitySystemComponent::HealthCostCooldownSecondsStat =
	TEXT("health_cost_takes_off_cooldowns_seconds");

void UCataclysmAbilitySystemComponent::NoteHealthCostPaid(float HealthSpent, ECataclysmAbilitySlot PaidFor)
{
	// NO WORLD MEANS NO CLOCK, so there is nothing to record and nothing that
	// could read it back. Leaving the stamp at its "never" value is right: a
	// window whose start cannot be timed must not be treated as open.
	if (const UWorld* World = GetWorld())
	{
		LastHealthCostAtSeconds = World->GetTimeSeconds();
	}

	// THE AMOUNT GOES ACROSS, because one authored row restores THAT AMOUNT as
	// mana rather than a fraction of a pool.
	ActOnEvent(FName(TEXT("health_cost")), /*EventTags=*/nullptr, HealthSpent);

	ShortenCooldownsForAHealthCost(HealthSpent, PaidFor);
	StrikeForAHealthCost(HealthSpent);
}

int32 UCataclysmAbilitySystemComponent::StrikeForAHealthCost(float HealthSpent)
{
	AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	const float Maximum = MaximumHealthNow();
	if (HealthSpent <= 0.0f || Maximum <= 0.0f || !Self || UCataclysmSkillEffects::IsDead(Self))
	{
		return 0;
	}
	const float Percent = FMath::Min(
		StatForSkill(FName(HealthCostStrikeStat), FGameplayTagContainer(), 0.0f) * HealthSpent / Maximum * 100.0f,
		HealthCostStrikeMostPercent);
	if (Percent <= 0.0f)
	{
		return 0;
	}

	// AS `strike_nearest_near` STRIKES: a full hit of the character's own with no skill's tags, so not a melee one, that is
	// not evaded and is not the character's first blow on its target. The sphere search answers nearest first.
	FCataclysmHitDelivery Delivery;
	Delivery.bCannotBeEvaded = true;
	Delivery.bIsARowsAnswerToAnEvent = true;
	int32 Struck = 0;
	for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Self->GetActorLocation(),
																 HealthCostStrikeReachCm))
	{
		if (Struck >= HealthCostStrikeEnemies)
		{
			break;
		}
		if (IsValid(Near) && !UCataclysmSkillEffects::IsDead(Near))
		{
			UCataclysmSkillEffects::ApplyHit(Self, Near, Percent, FGameplayTagContainer(), Delivery);
			++Struck;
		}
	}
	return Struck;
}

float UCataclysmAbilitySystemComponent::ShortenCooldownsForAHealthCost(float HealthSpent, ECataclysmAbilitySlot PaidFor)
{
	const float SecondsEach = StatForSkill(FName(HealthCostCooldownSecondsStat), FGameplayTagContainer(), 0.0f);
	const float Maximum = MaximumHealthNow();
	if (SecondsEach <= 0.0f || Maximum <= 0.0f)
	{
		// EVERY CHARACTER WITHOUT BLOOD TITHE, so nothing is counted toward it before it is taken.
		HealthCostTowardACooldownCut = 0.0f;
		return 0.0f;
	}

	// WHAT IS LEFT OVER IS KEPT FOR THE NEXT COST, and one cost of several tenths takes off that many times.
	HealthCostTowardACooldownCut += FMath::Max(0.0f, HealthSpent) / Maximum * 100.0f;
	const int32 Times = FMath::FloorToInt32(
		(HealthCostTowardACooldownCut + KINDA_SMALL_NUMBER) / HealthCostPerCooldownCutPercent);
	if (Times <= 0)
	{
		return 0.0f;
	}
	HealthCostTowardACooldownCut =
		FMath::Max(0.0f, HealthCostTowardACooldownCut - Times * HealthCostPerCooldownCutPercent);

	FCataclysmPoolAction Cut;
	Cut.CooldownReduce = ECataclysmCooldownReset::Others;
	Cut.Percent = Times * SecondsEach;
	// THE PAYING SKILL'S OWN COOLDOWN IS RUNNING ALREADY, since a skill commits before it pays, so it is named to be left.
	FGameplayTagContainer JustUsed;
	const FGameplayTag ItsSlot = CataclysmAbilitySlots::Tag(PaidFor);
	if (ItsSlot.IsValid())
	{
		JustUsed.AddTag(ItsSlot);
	}
	ReduceCooldowns(Cut, &JustUsed);
	return Cut.Percent;
}

float UCataclysmAbilitySystemComponent::SecondsSinceHealthCostPaid() const
{
	const UWorld* World = GetWorld();
	if (!World || LastHealthCostAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	// CLAMPED AT ZERO RATHER THAN ALLOWED NEGATIVE. World time does not run
	// backwards in play, but a test that sets it by hand can, and a negative
	// answer would read as "never paid" and shut a window that had just opened.
	return FMath::Max(0.0f, World->GetTimeSeconds() - LastHealthCostAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteMovedMetres(float Metres, bool bOnFoot)
{
	bMovedInLastSample = true;

	// THE DISTANCE IS COUNTED WHETHER OR NOT THERE IS A WORLD, because it needs
	// no clock. A negative distance is refused rather than subtracted: a sampler
	// measures a length, and a length is not negative.
	MetresMovedSinceMeleeAttackSoFar += bOnFoot ? FMath::Max(0.0f, Metres) : 0.0f;

	// AND THE TOTAL, WHICH NO ATTACK RESETS. Issue #41, slice 2.
	MetresWalkedTotalSoFar += FMath::Max(0.0f, Metres);

	// NO WORLD MEANS NO CLOCK, so the stamp keeps its "never" value, which is the
	// same answer the three timestamps beside it give.
	if (const UWorld* World = GetWorld())
	{
		LastMovedAtSeconds = World->GetTimeSeconds();
	}
}

void UCataclysmAbilitySystemComponent::NoteDidNotMove()
{
	bMovedInLastSample = false;

	// THE FIRST SAMPLE STARTS THE CLOCK EVEN THOUGH NOTHING MOVED. Without this a
	// character that has never moved would read "never", the stationary
	// conditions would refuse it, and a bonus for standing still would never
	// reach the one character most obviously standing still. A character is
	// watched from its first sample, so that is when standing still begins.
	if (LastMovedAtSeconds < 0.0f)
	{
		if (const UWorld* World = GetWorld())
		{
			LastMovedAtSeconds = World->GetTimeSeconds();
		}
	}
}

void UCataclysmAbilitySystemComponent::NoteSampledAt(const FVector& Where)
{
	LastSampledLocation = Where;
	bHasSampledLocation = true;
}

void UCataclysmAbilitySystemComponent::NoteTravelSampleAt(const FVector& Where)
{
	// NO WORLD MEANS NO CLOCK, and a step that cannot be timed cannot be a speed.
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();

	// THE FIRST SAMPLE ONLY REMEMBERS THE PLACE AND THE TIME: there is no step yet.
	if (bHasTravelSampleLocation)
	{
		FCataclysmTravelStep Step;
		Step.EndedAtSeconds = Now;
		// FLAT, as the walk is measured: a fall is not getting away.
		Step.Cm = static_cast<float>(FVector::Dist2D(LastTravelSampleLocation, Where));
		Step.Seconds = static_cast<float>(FMath::Max(0.0, Now - LastTravelSampleAtSeconds));
		TravelSteps.Add(Step);
	}
	LastTravelSampleLocation = Where;
	LastTravelSampleAtSeconds = Now;
	bHasTravelSampleLocation = true;

	// AND NOTHING OLDER THAN THE LONGEST WINDOW IS KEPT, so the list stays at about forty steps.
	int32 Stale = 0;
	while (Stale < TravelSteps.Num() && Now - TravelSteps[Stale].EndedAtSeconds >= LongestTravelWindowSeconds)
	{
		++Stale;
	}
	if (Stale > 0)
	{
		TravelSteps.RemoveAt(0, Stale);
	}
}

float UCataclysmAbilitySystemComponent::TravelSpeedCmPerSecond(float WindowSeconds) const
{
	const UWorld* World = GetWorld();
	const float Window = FMath::Min(WindowSeconds, LongestTravelWindowSeconds);
	if (!World || Window <= 0.0f)
	{
		return 0.0f;
	}
	const double Now = World->GetTimeSeconds();

	double Cm = 0.0;
	double Seconds = 0.0;
	for (const FCataclysmTravelStep& Step : TravelSteps)
	{
		if (Now - Step.EndedAtSeconds < Window)
		{
			Cm += Step.Cm;
			Seconds += Step.Seconds;
		}
	}
	return Seconds > 0.0 ? static_cast<float>(Cm / Seconds) : 0.0f;
}

void UCataclysmAbilitySystemComponent::CountStepsTo(const FVector& Location, const bool bOnFoot)
{
	if (bOnFoot && StepsCountedTo.IsSet())
	{
		// FLAT, as the sampler measures: a fall is not walked.
		MetresMovedSinceMeleeAttackSoFar +=
			static_cast<float>(FVector::Dist2D(StepsCountedTo.GetValue(), Location)) / 100.0f;
	}
	StepsCountedTo = Location;
}

void UCataclysmAbilitySystemComponent::NoteRelocatedInstantly(const FVector& Displacement)
{
	// THE STEPS UP TO WHERE IT WAS TAKEN FROM ARE COUNTED, AND NONE OF THE RELOCATION.
	if (const AActor* Body = GetAvatarActor(); Body && AreStepsCounted())
	{
		const FVector Now = Body->GetActorLocation();
		CountStepsTo(Now - Displacement, !bCarriedAtTheLastSample && !bMovedNotOnFootSinceTheLastSample);
		CountStepsTo(Now, /*bOnFoot=*/false);
	}

	// NOT GROUND WALKED. Until issue #2388 nothing in the game called this, and it stamped the clock only, so the
	// sampler's next step counted the whole relocation as walked. The place it last saw the character moves with the
	// character, so that step measures only what was walked since the last one. Nothing is moved when there has been
	// no sample: the first one only remembers where the character is.
	if (bHasSampledLocation)
	{
		NoteSampledAt(LastSampledLocation + Displacement);
	}

	// AND THE STANDING-STILL CLOCK STARTS AGAIN, ruled 2026-10-24 for issue #2388. Whether the character is moving
	// is left as the last sample found it.
	if (const UWorld* World = GetWorld())
	{
		LastMovedAtSeconds = World->GetTimeSeconds();
	}
}

void UCataclysmAbilitySystemComponent::NoteOwnAttack()
{
	if (const UWorld* World = GetWorld())
	{
		LastOwnAttackAtSeconds = World->GetTimeSeconds();
	}
}

float UCataclysmAbilitySystemComponent::SecondsSinceMoved() const
{
	const UWorld* World = GetWorld();
	if (!World || LastMovedAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	// CLAMPED AT ZERO for the reason `SecondsSinceHealthCostPaid` is: a test that
	// sets world time by hand can move it backwards, and a negative answer would
	// read as "never moved" and hand a standing-still bonus to a character that
	// had just moved.
	return FMath::Max(0.0f, World->GetTimeSeconds() - LastMovedAtSeconds);
}

float UCataclysmAbilitySystemComponent::SecondsSinceOwnAttack() const
{
	const UWorld* World = GetWorld();
	if (!World || LastOwnAttackAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	// CLAMPED AT ZERO FOR THE SAME REASON AS THE READING ABOVE.
	return FMath::Max(0.0f, World->GetTimeSeconds() - LastOwnAttackAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteHealthDebtDueIn(float Seconds)
{
	// NO WORLD MEANS NO CLOCK, so nothing is recorded and the debt never falls
	// due. The same reasoning as the two timestamps above, and the safe
	// direction here too: a debt whose due time cannot be timed must not be
	// taken at an arbitrary moment. Issue #991.
	if (const UWorld* World = GetWorld())
	{
		// THE EARLIER OF THE TWO WHEN SOMETHING IS ALREADY OWED, so a second
		// cast cannot push an existing debt further away by accident. Making
		// it later is what the Rolling Debt node is for, and that node is not
		// built yet; until it is, the debt falls due when the first deferral
		// said it would.
		const float Due = World->GetTimeSeconds() + FMath::Max(0.0f, Seconds);
		HealthDebtDueAtSeconds = HealthDebtDueAtSeconds < 0.0f
			? Due
			: FMath::Min(HealthDebtDueAtSeconds, Due);
	}
}

bool UCataclysmAbilitySystemComponent::IsHealthDebtDue() const
{
	const UWorld* World = GetWorld();
	if (!World || HealthDebtDueAtSeconds < 0.0f)
	{
		return false;
	}
	return World->GetTimeSeconds() >= HealthDebtDueAtSeconds;
}

void UCataclysmAbilitySystemComponent::ClearHealthDebtDue()
{
	HealthDebtDueAtSeconds = -1.0f;

	// AND THE NEXT DEBT GETS ITS WHOLE ALLOWANCE. Issue #995. The cap Rolling
	// Debt states is how far ONE debt may be pushed out; a debt that has been
	// settled or cleared is finished, and what is incurred afterwards is a new
	// one. Leaving the total behind would make the second debt of a fight
	// unextendable for no reason a player could see.
	HealthDebtExtensionAppliedSeconds = 0.0f;
	HealthDebtExceedsSinceSeconds = -1.0f;
}

float UCataclysmAbilitySystemComponent::NoteHealthDebtExceedsHealth(bool bExceeds)
{
	const UWorld* World = GetWorld();
	if (!bExceeds || !World)
	{
		HealthDebtExceedsSinceSeconds = -1.0f;
		return 0.0f;
	}
	if (HealthDebtExceedsSinceSeconds < 0.0f)
	{
		HealthDebtExceedsSinceSeconds = World->GetTimeSeconds();
	}
	return World->GetTimeSeconds() - HealthDebtExceedsSinceSeconds;
}

bool UCataclysmAbilitySystemComponent::IsConvertingDamageToBleeding() const
{
	const UWorld* World = GetWorld();
	if (!World || DamageToBleedingUntilSeconds < 0.0f)
	{
		return false;
	}

	// STRICTLY BEFORE, so the window is over at the instant it says it ends
	// rather than one frame later. The debt's own comparison above is the other
	// way round because a debt falls due AT its time; a window runs UNTIL its
	// time. The two are opposite questions and the boundary belongs to the debt.
	return World->GetTimeSeconds() < DamageToBleedingUntilSeconds;
}

bool UCataclysmAbilitySystemComponent::MayStartDamageConversion() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK MEANS NO CONVERSION, which is the safe direction: a window
		// that cannot be timed would never close.
		return false;
	}

	// NEVER HAPPENED IS ALLOWED. A negative time means no conversion has ever
	// begun, so there is nothing to wait for.
	return DamageToBleedingNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= DamageToBleedingNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteDamageConversionStarted(
	float WindowSeconds, float CooldownSeconds)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// A WINDOW OF NOTHING OPENS NOTHING. A character whose window stat somehow
	// resolved to zero or less would otherwise be marked as converting for an
	// instant and start its cooldown for no benefit at all.
	if (WindowSeconds <= 0.0f)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	DamageToBleedingUntilSeconds = Now + WindowSeconds;

	// FROM THE START AND NOT FROM THE END. See the header: "cannot happen more
	// than once every 10 seconds" is one occurrence per ten second period.
	DamageToBleedingNextAllowedSeconds = Now + CooldownSeconds;
}

bool UCataclysmAbilitySystemComponent::MayReleaseNova() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK MEANS NO NOVA, the same refusal MayStartDamageConversion
		// makes and the safe direction: an interval that cannot be timed would
		// let a nova fire on every step of the timer instead of every third
		// second.
		return false;
	}

	// NEVER RELEASED ONE IS ALLOWED. A negative time means no nova has ever
	// come, so there is nothing to wait for and the first arrives as soon as
	// the character is hurt enough for the node's condition.
	return NovaNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= NovaNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteEnemyInReach()
{
	if (const UWorld* World = GetWorld())
	{
		EnemyLastInReachSeconds = World->GetTimeSeconds();
	}
}

bool UCataclysmAbilitySystemComponent::OutOfContactFor(float Seconds) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK MEANS NO DECAY. A lapse that cannot be timed would otherwise
		// read as "out of contact for ever" and empty the pool of any character
		// whose world is gone, which is every character in a test that never
		// began play.
		return false;
	}

	if (EnemyLastInReachSeconds < 0.0f)
	{
		// NEVER IN CONTACT IS OUT OF CONTACT. See the header: this asks whether
		// contact has lapsed rather than whether an event has recurred. It costs
		// nothing today because a character that has never been near an enemy
		// has an empty pool to drain, and it is the answer the node's sentence
		// gives rather than the one that happens to be harmless.
		return true;
	}

	return World->GetTimeSeconds() - EnemyLastInReachSeconds >= Seconds;
}

bool UCataclysmAbilitySystemComponent::MayRenewMinionLifetime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	return MinionLifetimeRenewalNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= MinionLifetimeRenewalNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteMinionLifetimeRenewed(float IntervalSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || IntervalSeconds <= 0.0f)
	{
		return;
	}
	MinionLifetimeRenewalNextAllowedSeconds = World->GetTimeSeconds() + IntervalSeconds;
}

const TCHAR* UCataclysmAbilitySystemComponent::LethalHitSurvivedAboveHealthStat =
	TEXT("lethal_hit_survived_above_health");
const TCHAR* UCataclysmAbilitySystemComponent::MaxHealthIncreasesCountTwiceStat =
	TEXT("max_health_increases_count_twice");
const TCHAR* UCataclysmAbilitySystemComponent::LethalHitUsesUltimateStat = TEXT("lethal_hit_uses_ultimate");
const TCHAR* UCataclysmAbilitySystemComponent::ImmuneAfterLethalHitSecondsStat =
	TEXT("damage_immunity_after_lethal_hit_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::BlockedLethalHitSurvivedEverySecondsStat =
	TEXT("blocked_lethal_hit_survived_every_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::ImmuneAfterBlockedLethalHitSecondsStat =
	TEXT("damage_immunity_after_blocked_lethal_hit_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::FervourOnBlockedLethalHitSurvivedStat =
	TEXT("fervour_on_blocked_lethal_hit_survived");

bool UCataclysmAbilitySystemComponent::MayShoulderThrough(const AActor* Enemy) const
{
	const UWorld* World = GetWorld();
	if (!World || !Enemy)
	{
		return false;
	}
	const float* Until = ShoulderedThroughUntil.Find(Enemy);
	return !Until || World->GetTimeSeconds() >= *Until;
}

void UCataclysmAbilitySystemComponent::NoteShoulderedThrough(const AActor* Enemy,
															 float UntilSeconds)
{
	if (!Enemy)
	{
		return;
	}
	for (auto It = ShoulderedThroughUntil.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	ShoulderedThroughUntil.Add(Enemy, UntilSeconds);
}

bool UCataclysmAbilitySystemComponent::MaySurviveBlockedLethalHit() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	return BlockedLethalHitSurvivalNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= BlockedLethalHitSurvivalNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteBlockedLethalHitSurvived(float IntervalSeconds, float ImmuneSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || IntervalSeconds <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	BlockedLethalHitSurvivalNextAllowedSeconds = Now + IntervalSeconds;
	if (ImmuneSeconds > 0.0f)
	{
		DamageImmuneUntilSeconds = FMath::Max(DamageImmuneUntilSeconds, Now + ImmuneSeconds);
	}
}

bool UCataclysmAbilitySystemComponent::MayFollowThrough() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	return FollowThroughNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= FollowThroughNextAllowedSeconds;
}

float UCataclysmAbilitySystemComponent::NoteFollowedThrough(float IntervalSeconds)
{
	const float Before = FollowThroughNextAllowedSeconds;
	const UWorld* World = GetWorld();
	if (World && IntervalSeconds > 0.0f)
	{
		FollowThroughNextAllowedSeconds = World->GetTimeSeconds() + IntervalSeconds;
	}
	return Before;
}

float UCataclysmAbilitySystemComponent::FollowThroughSecondsLeft() const
{
	const UWorld* World = GetWorld();
	if (!World || FollowThroughNextAllowedSeconds < 0.0f)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, FollowThroughNextAllowedSeconds - World->GetTimeSeconds());
}

const TCHAR* UCataclysmAbilitySystemComponent::ShieldBreakDestroysMinionEverySecondsStat =
	TEXT("shield_break_destroys_minion_every_seconds");

bool UCataclysmAbilitySystemComponent::MaySpendMinionForShield() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	return ShieldWardNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= ShieldWardNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteMinionSpentForShield(float IntervalSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || IntervalSeconds <= 0.0f)
	{
		return;
	}

	ShieldWardNextAllowedSeconds = World->GetTimeSeconds() + IntervalSeconds;
}

void UCataclysmAbilitySystemComponent::GrantDamageImmunity(float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	// THE LATER OF THE TWO ENDS, so a short window never cuts a longer one short.
	DamageImmuneUntilSeconds =
		FMath::Max(DamageImmuneUntilSeconds, World->GetTimeSeconds() + Seconds);
}

bool UCataclysmAbilitySystemComponent::IsDamageImmune() const
{
	const UWorld* World = GetWorld();
	return World && DamageImmuneUntilSeconds >= 0.0f
		&& World->GetTimeSeconds() < DamageImmuneUntilSeconds;
}

const TCHAR* UCataclysmAbilitySystemComponent::LethalHitReprieveEverySecondsStat =
	TEXT("lethal_hit_reprieve_every_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::LethalHitReprieveSecondsStat =
	TEXT("lethal_hit_reprieve_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::LethalHitReprieveKillRarityStat =
	TEXT("lethal_hit_reprieve_kill_rarity_at_least");

float UCataclysmAbilitySystemComponent::LethalHitReprieveFigure(const TCHAR* Stat) const
{
	// WITH NO TAGS, because the rule is about any blow, and with the character's state now, which is what lets the
	// interval's row count the Demonic Rage's own stack.
	return StatForSkill(FName(Stat), FGameplayTagContainer(), 0.0f);
}

bool UCataclysmAbilitySystemComponent::MayReprieveLethalHit() const
{
	const UWorld* World = GetWorld();
	if (!World || LethalHitReprieveFigure(LethalHitReprieveEverySecondsStat) <= 0.0f)
	{
		return false;
	}
	return LethalHitReprieveNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= LethalHitReprieveNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteLethalHitReprieved()
{
	const UWorld* World = GetWorld();
	const float Every = LethalHitReprieveFigure(LethalHitReprieveEverySecondsStat);
	if (!World || Every <= 0.0f)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	LethalHitReprieveNextAllowedSeconds = Now + Every;

	// THE SAME WINDOW NOTHING STOPS IT AND ARCHON'S AEGIS OPEN, and never cut short by this.
	const float Seconds = LethalHitReprieveFigure(LethalHitReprieveSecondsStat);
	// TOUCH OF NOTHING REFUSES THE IMMUNITY WINDOW, a set row's (Demon King's Regalia, 10-piece). The lethal blow
	// is still cut to one point above, so the player lives through it, but takes the next blow with no window.
	// Issue #1722, the project owner's "immunity windows".
	if (!UCataclysmStacks::NegatesTheNextBuff(this))
	{
		GrantDamageImmunity(Seconds);
	}

	// AND THE SENTENCE, ONLY WHEN A ROW ASKS FOR ONE AND THERE ARE SECONDS TO MAKE THE KILL IN. Ruled 2026-10-17: the
	// window to make the kill is the window of immunity.
	const int32 Rarity = FMath::RoundToInt(LethalHitReprieveFigure(LethalHitReprieveKillRarityStat));
	if (Seconds > 0.0f && Rarity > 0)
	{
		DeathSentenceDueAtSeconds = Now + Seconds;
		DeathSentenceLiftingRarity = Rarity;
		// WHOSE BLOW IT WAS, known here because this runs inside the write that took the health. Issue #2693.
		bDeathSentenceIsTheDoubles = HealthTaker == ECataclysmHealthTaker::TheDouble;
	}

	// AND THE EVENT THE CRITICAL STRIKE ROWS ARE GRANTED ON, LAST, so a row acting on it reads the window above.
	ActOnEvent(FName(TEXT("lethal_hit_reprieved")));
}

bool UCataclysmAbilitySystemComponent::IsUnderDeathSentence() const
{
	const UWorld* World = GetWorld();
	return World && DeathSentenceDueAtSeconds >= 0.0f && World->GetTimeSeconds() < DeathSentenceDueAtSeconds;
}

int32 UCataclysmAbilitySystemComponent::DeathSentenceLiftedByRarity() const
{
	return IsUnderDeathSentence() ? DeathSentenceLiftingRarity : 0;
}

bool UCataclysmAbilitySystemComponent::NoteKillUnderDeathSentence(const AActor* Slain)
{
	// ONLY AN ENEMY CREATURE HAS A RARITY RUNG, `ACataclysmEnemyCharacter::RarityStep`. A minion, a gadget or a bare
	// actor has none and lifts nothing. "Rare or higher" is Elite and above, ruled 2026-10-17; the rung is the row's.
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Slain);
	if (!IsUnderDeathSentence() || !Enemy || Enemy->RarityStep < DeathSentenceLiftingRarity)
	{
		return false;
	}

	DeathSentenceDueAtSeconds = -1.0f;
	DeathSentenceLiftingRarity = 0;
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (HasAttributeSetForAttribute(Health))
	{
		// "HEALS YOU TO FULL": THE WHOLE MAXIMUM OFFERED TO THE ORDINARY HEAL, with no tags, as an item's restore is.
		UCataclysmRegeneration::TopUp(*this, Health, Maximum, GetNumericAttribute(Maximum), FGameplayTagContainer());
	}
	return true;
}

bool UCataclysmAbilitySystemComponent::CarryOutDueDeathSentence()
{
	const UWorld* World = GetWorld();
	if (!World || DeathSentenceDueAtSeconds < 0.0f || World->GetTimeSeconds() < DeathSentenceDueAtSeconds)
	{
		return false;
	}

	// TAKEN BEFORE THE HEALTH IS WRITTEN, so nothing the write reaches can find it running.
	DeathSentenceDueAtSeconds = -1.0f;
	DeathSentenceLiftingRarity = 0;

	AActor* Avatar = GetAvatarActor();
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	if (!Avatar || UCataclysmSkillEffects::IsDead(Avatar) || !HasAttributeSetForAttribute(Health))
	{
		return false;
	}

	UE_LOG(LogCataclysm, Log, TEXT("%s made no qualifying kill in its reprieve and died of its death sentence."),
		   *Avatar->GetName());
	// THE WRITE ITSELF RUNS THE DEATH: a direct write of health reaches
	// `UCataclysmVitalAttributeSet::PostAttributeBaseChange`, whose `NotifyIfHealthReachedZero` calls the avatar's
	// `HandleDeath` once. NOT CALLED AGAIN HERE, because a player's `HandleDeath` notes the save trigger before its
	// once-only guard, and a second call would write the death's save twice.
	// AND THE DEATH IS WHOEVER'S BLOW WAS REPRIEVED, not the double's for having struck shortly before it. Issue #2693.
	const FCataclysmHealthTakenBy TakenBy(this, bDeathSentenceIsTheDoubles ? ECataclysmHealthTaker::TheDouble
																		  : ECataclysmHealthTaker::SomebodyElse);
	SetNumericAttributeBase(Health, 0.0f);
	return true;
}

const TCHAR* UCataclysmAbilitySystemComponent::DamageTypeImmunityOnHitChanceStat =
	TEXT("damage_type_immunity_on_hit_chance");
const TCHAR* UCataclysmAbilitySystemComponent::DamageTypeImmunityOnHitSecondsStat =
	TEXT("damage_type_immunity_on_hit_seconds");

/**
 * Pins the roll `RollDamageTypeImmunityOnHit` makes against its chance, 0 to 100, for tests. Negative, the default,
 * rolls for real. Ruled 2026-10-12; the same shape as `Cataclysm.StatusRoll`. A chance of 100 or more is not
 * compared with the roll, so it succeeds whatever is pinned here, 100 included. Issue #2201.
 */
static TAutoConsoleVariable<float> CVarDamageTypeImmunityRoll(
	TEXT("Cataclysm.DamageTypeImmunityRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a hit makes against its wearer's chance to become immune to that hit's damage type. "
		 "Negative rolls for real. A chance of 100 or more is not rolled."),
	ECVF_Default);

bool UCataclysmAbilitySystemComponent::RollDamageTypeImmunityOnHit(FName DamageType)
{
	// A HIT WITH NO TYPE OPENS NOTHING, as ruled. A player's hit on an enemy is such a hit.
	if (DamageType.IsNone())
	{
		return false;
	}

	// BOTH FIGURES ARE THE ROW'S, asked with no tags: the chance and the time belong to the wearer and not to a
	// skill, and the hit that rolls is the attacker's. Either at nought or less opens nothing, so a character with
	// no such row stops here.
	const float Chance = StatForSkill(FName(DamageTypeImmunityOnHitChanceStat), FGameplayTagContainer(), 0.0f);
	const float Seconds = StatForSkill(FName(DamageTypeImmunityOnHitSecondsStat), FGameplayTagContainer(), 0.0f);
	if (Chance <= 0.0f || Seconds <= 0.0f)
	{
		return false;
	}

	// A CHANCE OF 100 OR MORE IS NOT ROLLED. Issue #2201. The roll is drawn with `FMath::FRandRange(0.0f, 100.0f)`,
	// which can return exactly 100, and 100 is not below 100; `CataclysmAilments.cpp` guards its rolls the same
	// way. A chance below 100 is compared with the roll: a roll equal to the chance fails.
	if (Chance < 100.0f)
	{
		const float Pinned = CVarDamageTypeImmunityRoll.GetValueOnAnyThread();
		const float Roll = Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f);
		if (Roll >= Chance)
		{
			return false;
		}
	}

	// TOUCH OF NOTHING REFUSES THE WINDOW, a set row's (Shard of Anarchy, 6-piece). Issue #1722.
	if (UCataclysmStacks::NegatesTheNextBuff(this))
	{
		return false;
	}
	GrantDamageTypeImmunity(DamageType, Seconds);
	return true;
}

void UCataclysmAbilitySystemComponent::GrantDamageTypeImmunity(FName DamageType, float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || DamageType.IsNone() || Seconds <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();

	// LAPSED WINDOWS ARE DROPPED HERE, so the map holds at most one entry for each type that was ever hit.
	for (auto It = DamageTypeImmuneUntilSeconds.CreateIterator(); It; ++It)
	{
		if (Now >= It.Value())
		{
			It.RemoveCurrent();
		}
	}

	// ONE WINDOW A TYPE, AND THE LATER OF THE TWO ENDS, so a short window never cuts a longer one short. Another
	// type's window is another entry and is not touched.
	const float End = Now + Seconds;
	if (float* Until = DamageTypeImmuneUntilSeconds.Find(DamageType))
	{
		*Until = FMath::Max(*Until, End);
	}
	else
	{
		DamageTypeImmuneUntilSeconds.Add(DamageType, End);
	}
}

bool UCataclysmAbilitySystemComponent::IsImmuneToDamageType(FName DamageType) const
{
	return DamageTypeImmunitySecondsLeft(DamageType) > 0.0f;
}

float UCataclysmAbilitySystemComponent::DamageTypeImmunitySecondsLeft(FName DamageType) const
{
	const UWorld* World = GetWorld();
	const float* Until = DamageType.IsNone() ? nullptr : DamageTypeImmuneUntilSeconds.Find(DamageType);
	return World && Until ? FMath::Max(0.0f, *Until - World->GetTimeSeconds()) : 0.0f;
}

TArray<FName> UCataclysmAbilitySystemComponent::DamageTypesImmuneTo() const
{
	// THE EIGHT IN THEIR OWN ORDER FIRST, so the answer does not depend on which window opened first.
	TArray<FName> Open;
	for (const FName& DamageType : UCataclysmItemModifiers::DamageTypeNames())
	{
		if (IsImmuneToDamageType(DamageType))
		{
			Open.Add(DamageType);
		}
	}

	// AND ANY OTHER TYPE AFTER THEM, by name. No blow carries one today.
	TArray<FName> Others;
	for (const TPair<FName, float>& Window : DamageTypeImmuneUntilSeconds)
	{
		if (!Open.Contains(Window.Key) && IsImmuneToDamageType(Window.Key))
		{
			Others.Add(Window.Key);
		}
	}
	Others.Sort(FNameLexicalLess());
	Open.Append(Others);
	return Open;
}

void UCataclysmAbilitySystemComponent::NoteNovaReleased(float IntervalSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || IntervalSeconds <= 0.0f)
	{
		// AN INTERVAL OF NOTHING RECORDS NOTHING, rather than allowing the next
		// nova immediately. The one caller passes a constant above zero, so this
		// guards a future one rather than anything that happens today.
		return;
	}

	// FROM THIS NOVA AND NOT FROM THE LAST ONE. "Every 3 seconds" measured
	// from the moment one is released is what keeps the rate steady when a
	// character leaves the health condition and comes back into it.
	NovaNextAllowedSeconds = World->GetTimeSeconds() + IntervalSeconds;
}

bool UCataclysmAbilitySystemComponent::MayTakeLowHealthRelief() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK MEANS NO RELIEF, the same refusal `MayReleaseNova` makes and
		// the safe direction: a cooldown that cannot be timed would let the
		// relief fire on every crossing instead of once every thirty seconds.
		return false;
	}

	// NEVER TAKEN IS ALLOWED. A negative time means no crossing has ever been
	// honoured, so there is nothing to wait for and the first is taken at once.
	return LowHealthReliefNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= LowHealthReliefNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteLowHealthReliefTaken(
	float CooldownSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || CooldownSeconds <= 0.0f)
	{
		// A COOLDOWN OF NOTHING RECORDS NOTHING, rather than allowing the next
		// crossing immediately. The one caller passes a constant above zero, so
		// this guards a future one rather than anything that happens today.
		return;
	}

	LowHealthReliefNextAllowedSeconds =
		World->GetTimeSeconds() + CooldownSeconds;
}

bool UCataclysmAbilitySystemComponent::MayApplyAura() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK MEANS NO PULSE, the same refusal `MayReleaseNova` makes just
		// above and the same safe direction: an interval that cannot be timed
		// would apply the aura on every step of the regeneration timer instead
		// of every third second.
		return false;
	}

	// NEVER PULSED IS ALLOWED, so the aura starts the moment the first point is
	// spent rather than three seconds afterwards.
	return AuraNextAllowedSeconds < 0.0f
		|| World->GetTimeSeconds() >= AuraNextAllowedSeconds;
}

void UCataclysmAbilitySystemComponent::NoteAuraApplied(float IntervalSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || IntervalSeconds <= 0.0f)
	{
		return;
	}

	AuraNextAllowedSeconds = World->GetTimeSeconds() + IntervalSeconds;
}

int32 UCataclysmAbilitySystemComponent::StacksHeld(ECataclysmStackKind Kind,
												   float WindowSeconds) const
{
	const int32 Index = static_cast<int32>(Kind);
	if (Index < 0 || Index >= UCataclysmStacks::KindCount)
	{
		return 0;
	}

	// A COUNT OF NOTHING IS THE ANSWER BEFORE THE CLOCK IS ASKED. Issue #1002.
	// It is also what lets the timestamp need no "never" sentinel: a character
	// that has earned no stack of this kind returns here.
	if (StackCounts[Index] <= 0)
	{
		return 0;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO WORLD MEANS NO CLOCK, so the window cannot be judged. Zero is the
		// safe direction, the same one every other unreadable state takes: a
		// bonus nobody can time must not be granted for ever.
		return 0;
	}

	// REPORTED RATHER THAN STORED, so asking does not reset anything. The count
	// held in the field is only meaningful inside the window; outside it the
	// answer is zero, and the field is corrected on the next grant.
	//
	// AND THE EXTRA THE LAST GRANT DECIDED ON, nought for every kind but
	// Carnivore's Carnage. See `GrantStack`.
	const float Since = World->GetTimeSeconds() - StackGrantedAtSeconds[Index];
	return Since > FMath::Max(0.0f, WindowSeconds + StackExtraWindowSeconds[Index])
		? 0 : StackCounts[Index];
}

void UCataclysmAbilitySystemComponent::GrantStack(ECataclysmStackKind Kind,
												  float WindowSeconds,
												  int32 Cap,
												  float ExtraWindowSeconds)
{
	const int32 Index = static_cast<int32>(Kind);
	if (Index < 0 || Index >= UCataclysmStacks::KindCount)
	{
		return;
	}

	// A CAP OF NOTHING GRANTS NOTHING, AND NOW SAYS SO. Issue #1534. The refusal
	// is as old as this function; the silence was the fault. Infernal Brand
	// passed a cap of zero meaning "clear the count", was refused without a
	// word, and exploded on every hit after the fifth. Stacks are removed by
	// `ClearStacks`, never by a grant.
	if (Cap <= 0)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("%s was asked to grant a stack of %s with a cap of %d, which "
					"grants nothing and removes nothing. Stacks are removed by "
					"ClearStacks."),
			   *GetNameSafe(GetOwner()), UCataclysmStacks::NameOf(Kind), Cap);
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		// Nothing is recorded rather than recorded at an arbitrary time, the
		// same refusal `NoteHealthCostPaid` and `NoteHealthDebtDueIn` make.
		return;
	}

	// A LAPSED COUNT RESTARTS AT ONE. Asked through `StacksHeld` rather than
	// read off the field, so the window is applied exactly once and in one
	// place: a character whose stacks ran out has one again, not one more than
	// it had before they ran out.
	const int32 Standing = StacksHeld(Kind, WindowSeconds);

	StackCounts[Index] = FMath::Min(Standing + 1, Cap);

	// AND THE WHOLE LOT'S EXPIRY MOVES WITH IT. See the header for why this is
	// one timestamp per kind rather than one per stack.
	StackGrantedAtSeconds[Index] = World->GetTimeSeconds();

	// AND SO DOES HOW MUCH LONGER THAN ITS WINDOW IT LASTS, AFTER `Standing` WAS
	// READ: whether the count had lapsed is judged on what the last grant
	// decided, and this grant decides for the next. Floored at nought, so no
	// grant shortens a kind's own window.
	StackExtraWindowSeconds[Index] = FMath::Max(0.0f, ExtraWindowSeconds);
}

void UCataclysmAbilitySystemComponent::NoteBuffNegated()
{
	if (const UWorld* World = GetWorld())
	{
		BuffNegatedAtSeconds = World->GetTimeSeconds();
	}
}

bool UCataclysmAbilitySystemComponent::RefusedByTouchOfNothing(const FCataclysmPoolAction& Action)
{
	// A DRAWBACK IS NO BUFF, so a curse's timed stack arrives whatever is held. Ruled 2026-10-30 (#1722).
	return !Action.bFromADrawback && UCataclysmStacks::NegatesTheNextBuff(this);
}

float UCataclysmAbilitySystemComponent::SecondsSinceBuffNegated() const
{
	const UWorld* World = GetWorld();
	return World && BuffNegatedAtSeconds >= 0.0f ? World->GetTimeSeconds() - BuffNegatedAtSeconds : -1.0f;
}

void UCataclysmAbilitySystemComponent::ClearStacks(ECataclysmStackKind Kind)
{
	const int32 Index = static_cast<int32>(Kind);
	if (Index < 0 || Index >= UCataclysmStacks::KindCount)
	{
		return;
	}

	// BACK TO WHAT A CHARACTER THAT NEVER EARNED ONE HOLDS, timestamp and all,
	// so a cleared kind cannot be told apart from one never touched. The next
	// grant starts again at one, because `StacksHeld` answers a count of zero
	// with nothing before it looks at the clock.
	StackCounts[Index] = 0;
	StackGrantedAtSeconds[Index] = 0.0f;
	StackExtraWindowSeconds[Index] = 0.0f;
}

bool UCataclysmAbilitySystemComponent::SpendStack(ECataclysmStackKind Kind,
												  float WindowSeconds)
{
	const int32 Index = static_cast<int32>(Kind);
	if (Index < 0 || Index >= UCataclysmStacks::KindCount)
	{
		return false;
	}

	// ASKED THROUGH `StacksHeld` RATHER THAN READ OFF THE FIELD, which is the
	// same choice `GrantStack` makes and for the same reason: the window is
	// applied in one place. A count that lapsed two seconds ago holds nothing,
	// so there is nothing to spend, and this must not take one off a number
	// nobody can still see. It also covers the no-world case without a branch
	// of its own, because `StacksHeld` answers nothing when it cannot read a
	// clock.
	const int32 Standing = StacksHeld(Kind, WindowSeconds);

	// NOTHING TO SPEND IS AN ANSWER, NOT A FAULT. No warning: see the header.
	// This is also the floor. `Standing` cannot be negative -- `StacksHeld`
	// returns a stored count that only `GrantStack` writes, and it writes
	// `Min(Standing + 1, Cap)` -- so refusing at zero is what keeps the count
	// off negative numbers, rather than a clamp after the subtraction.
	if (Standing <= 0)
	{
		return false;
	}

	// AND THE EXPIRY IS LEFT EXACTLY WHERE IT WAS. Spending is not gaining, so
	// the stacks that remain go on expiring when they always would have. A
	// version that refreshed here would let a debuff be held open for ever by
	// something that is supposed to be using it up.
	StackCounts[Index] = Standing - 1;

	UE_LOG(LogCataclysm, Verbose,
		   TEXT("%s spent a stack of %s, %d left."),
		   *GetNameSafe(GetOwner()), UCataclysmStacks::NameOf(Kind),
		   StackCounts[Index]);

	return true;
}

int32 UCataclysmAbilitySystemComponent::EndRunningAbilitiesOf(const UClass* SkillClass)
{
	// COLLECTED FIRST AND CANCELLED AFTER, because cancelling changes the list being walked.
	TArray<FGameplayAbilitySpecHandle> Running;
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
		if (Spec.IsActive() && Instance && SkillClass && Instance->IsA(SkillClass))
		{
			Running.Add(Spec.Handle);
		}
	}
	for (const FGameplayAbilitySpecHandle& Handle : Running)
	{
		CancelAbilityHandle(Handle);
	}
	return Running.Num();
}

int32 UCataclysmAbilitySystemComponent::EndRunningBuffs()
{
	// THE TWO SKILL CLASSES THE OWNER'S "BUFFS" COVER, and nothing else: issue #3201, "time self buffs too", for the
	// auras the row already ended at a death. Each is ended as its own skill ends it, so a self buff takes its
	// bonus back and an aura gives back its reservation.
	return EndRunningAbilitiesOf(UCataclysmSelfBuffSkill::StaticClass())
		+ EndRunningAbilitiesOf(UCataclysmAuraSkill::StaticClass());
}

FCataclysmWhatDeathEnded UCataclysmAbilitySystemComponent::ClearWhatDeathEnds()
{
	FCataclysmWhatDeathEnded Ended;

	// A PRESS SAVED WHILE ANOTHER SKILL WAS IN USE IS FORGOTTEN, and so is the swing in use: a death ends the use, and
	// the press must not fire on the far side of it (the coordinating session, J2, 2026-12-12).
	ForgetTheSavedPress();
	SwingsInUse.Reset();
	DropWhatFollowsTheUse();

	// THE RUNNING SELF BUFFS FIRST, AND ENDED RATHER THAN STRIPPED. Their own
	// `EndAbility` takes the bonus back and stops their repeating timers.
	// Removing the modifier from the list instead would leave the skill running,
	// and Butcher's Heat puts its bonus straight back on at the next kill.
	//
	Ended.BuffsEnded = EndRunningAbilitiesOf(UCataclysmSelfBuffSkill::StaticClass());

	// AND WHAT A BUFF LEFT ON ITS HOLDER AS IT ENDED, the ending just above included: Grim Reach's short grip
	// (DTH-SPR-P-4, 2026-12-21) is a temporary figure like any other, so a death takes it off. COLLECTED FIRST, as the
	// running skills are, because taking a line off refreshes the whole stat line while the list is being walked.
	TArray<UCataclysmSelfBuffSkill*> Buffs;
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance()))
		{
			Buffs.Add(Buff);
		}
	}
	for (UCataclysmSelfBuffSkill* Buff : Buffs)
	{
		Buff->LetTheShortGripGo();
	}

	// A DEATH LEAVES RUNNING AURAS ALONE. An aura is its own skill class and not a self buff. Until issue #3201
	// (2026-12-09) the drawback "When you die all your buffs are removed" ended them here too, through the stat
	// `auras_end_at_death`; that row now ends self buffs and auras when health falls below 50%, through the action
	// `end_buffs` (`EndRunningBuffs`), and the stat is gone.

	// EVERY TIMED GAMEPLAY EFFECT, A SKILL'S COOLDOWN INCLUDED. Nothing permanent
	// is at risk here: every effect that can reach a player today is built at run
	// time with a duration or is instant, and the passive tree and gear are
	// written as attribute values rather than applied as effects.
	//
	// COOLDOWNS GO WITH THE REST, WHICH IS THE PROJECT OWNER'S ANSWER OF
	// 2026-09-10, recorded in `docs/DECISIONS.md`. They are counted apart for the
	// log line, known by the tag each grants, and the tags are asked of the one
	// function that names them -- the tag the skill bar reads -- rather than
	// spelled here.
	//
	// THE DURATION IS CHECKED, THOUGH NOTHING TODAY IS INFINITE, so that an
	// effect somebody later makes permanent is kept rather than cleared.
	FGameplayTagContainer CooldownTags;
	for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
	{
		const FGameplayTag Cooldown = UCataclysmSkillSlots::CooldownTag(Slot);
		if (Cooldown.IsValid())
		{
			CooldownTags.AddTag(Cooldown);
		}
	}

	// EVERY SPENT CHARGE RETURNED FIRST, so that ending the cooldowns below
	// starts no further recharge. Issue #1833, skill charges: a death refills.
	RefillSkillCharges(CooldownTags);
	// AND A SKILL HELD OFF THE KEYS KEEPS NO COOLDOWN PAST A DEATH, as the ones on the keys keep none. Issue #2528.
	ForgetCooldownsOffTheKeys();

	FGameplayEffectQuery Timed;
	Timed.CustomMatchDelegate.BindLambda(
		[](const FActiveGameplayEffect& Effect)
		{
			return Effect.Spec.Def != nullptr
				&& Effect.Spec.Def->DurationPolicy
					   == EGameplayEffectDurationType::HasDuration;
		});

	for (const FActiveGameplayEffectHandle& Handle : GetActiveEffects(Timed))
	{
		// ASKED BEFORE IT GOES, because an effect that has been removed can no
		// longer say what it granted.
		bool bCooldown = false;
		if (const FActiveGameplayEffect* Effect = GetActiveGameplayEffect(Handle))
		{
			FGameplayTagContainer Granted;
			Effect->Spec.GetAllGrantedTags(Granted);
			bCooldown = Granted.HasAny(CooldownTags);
		}

		if (RemoveActiveGameplayEffect(Handle))
		{
			++Ended.TimedEffects;
			if (bCooldown)
			{
				++Ended.Cooldowns;
			}
		}
	}

	// EVERY STACK OF EVERY KIND, through `ClearStacks`, the one function that
	// empties a count. Counted first through `Held`, so the log line says how
	// many were standing rather than how many had already lapsed.
	for (int32 Index = 0; Index < UCataclysmStacks::KindCount; ++Index)
	{
		const ECataclysmStackKind Kind = static_cast<ECataclysmStackKind>(Index);
		Ended.Stacks += UCataclysmStacks::Held(this, Kind);
		ClearStacks(Kind);
	}

	// AND EVERY ROW'S OWN STACKS, for the same reason. Issue #1833.
	for (const TPair<FName, FOwnStack>& Held : OwnStacks)
	{
		Ended.Stacks += OwnStacksHeld(Held.Key);
	}
	OwnStacks.Empty();
	OwnStacksLastingAlone.Empty();
	LateSkillTrapSlows.Empty();
	SpentSkillTraps.Empty();

	// AND EVERY ROW'S KEPT STACKS. Ruled 2026-10-12. They have no lifetime, and a death is one of the four things
	// that end them: see `GainKeptStack`. Counted as held now, so stacks of a dungeon already left add nothing.
	for (const TPair<FName, FKeptStack>& Held : KeptStacks)
	{
		Ended.Stacks += KeptStacksHeld(Held.Key);
	}
	KeptStacks.Empty();
	// AND THE SECONDS COUNTED TOWARDS THE NEXT ONE. Ruled 2026-10-12: cleared where the stacks are cleared.
	KeptStackClocks.Empty();

	// AND EVERY ROW'S HITS IN A ROW, ruled 2026-09-24. Issue #1833, phase 2.
	for (const TPair<FName, FConsecutiveHits>& Held : ConsecutiveHits)
	{
		Ended.Stacks += Held.Value.Count;
	}
	ConsecutiveHits.Empty();

	// AND EVERY STACK OTHERS PLACED ON IT, ruled 2026-09-24. Issue #1833,
	// phase 2: an enemy's lost armour and cut damage end with it.
	for (const TPair<FName, FPlacedStack>& Held : PlacedStacks)
	{
		Ended.Stacks += Held.Value.Count;
	}
	PlacedStacks.Empty();

	// AND THE ARMOUR TAKEN FROM ENEMIES, Rendering Blows.
	ArmourTakenFrom.Reset();

	// AND WHAT RODE ON ITS AILMENTS. Issue #1833, 2026-10-06. A maximum one of
	// them held down returns with them, since 2026-10-08.
	AilmentRiders.Empty();
	RewriteMaximumHealthForAilments();

	// AND THE CUTS THE DEBUFFS IT CARRIED HELD ON WHAT IT DEALS. Ruled 2026-10-13.
	DebuffDamageCuts.Empty();

	// AND EVERY "EVERY Nth" COUNT, ruled 2026-09-24. Issue #1833, phase 2.
	NthCounts.Empty();
	// AND THE COUNT OF TRAPS TRIGGERED TOWARDS A GADGET'S SHOT, emptied at death as the counts above are (traps layer 6, J4).
	// Only that action's: a nearby action's count of events in quick succession is left as it was.
	for (const FCataclysmPoolAction& Counting : PoolActions)
	{
		if (Counting.bGadgetFiresAtTrapEnemy)
		{
			EventCountTimes.Remove(Counting.TriggerKey);
		}
	}

	// AND EVERY HELD NEXT-USE CHARGE, ruled 2026-09-24. Issue #1833, phase 2.
	for (const TPair<FName, FNextUseCharge>& Held : NextUseCharges)
	{
		Ended.Stacks += Held.Value.Count;
	}
	NextUseCharges.Empty();

	// AND NOTHING WASTED'S STORE, which waits, like a charge, until a melee
	// blow spends it or the character dies. Issue #1515.
	StoredMitigatedDamage = 0.0f;
	// AND FLESH OATH'S RECORD OF HITS, which a death ends as it ends the fight. 2026-12-21.
	MitigatedFromHits.Reset();

	// AND THE TWO STORES OF ABSORBED DAMAGE, which wait the same way for the
	// next attack. Ruled 2026-10-07.
	StoredShieldAbsorbedDamage = 0.0f;
	StoredSpellAbsorbedDamage = 0.0f;

	// AND TITANFALL'S STORE AND WINDOW (ruled T4: death clears the store). Its clock is left running.
	TitanfallStore = 0.0f;
	TitanfallUnkillableUntilSeconds = -1.0f;

	// AND SPITEFUL GUARD'S STORE OF BLOCKED DAMAGE, which waits for the next retaliation payment (V2b, 2026-11-25).
	StoredBlockedDamage = 0.0f;

	// AND BRACED GUARD'S, which waits for the next attack (the War weapon skills' slice WS4b, issue #2972): a judgement,
	// as Spiteful Guard's above, that a store waiting for the next blow does not outlive its holder's death.
	BlockedDamageForNextAttack = 0.0f;
	BlockedDamageHitsLeft = 0;

	// AND THE TEMPORARY ABSORB. Ruled 2026-10-07: it has no duration and lasts
	// until damage removes it. A judgement by the writing session that a respawn
	// empties it: it is temporary, and this function removes what is temporary.
	TemporaryAbsorb = 0.0f;
	// AND THE BARRIER, WHICH IS PART OF IT, with it (V3a, 2026-11-25), and what kept it.
	LeechAbsorb = 0.0f;
	LastLeechHealedAtSeconds = -1.0f;
	LastCriticalStrikeBarrierAtSeconds = -1.0f;
	LastHealingOverflowAtSeconds = -1.0f;
	// AND THE ATTACKS UNSTOPPABLE STILL COUNTED, earned in the life that ended (the Berserker tree edit, 2026-12-21).
	AttacksCountedAtFullFervour = 0;
	// AND THE LAST TRAP PLACED, ruled 2026-11-25: the record clears at death (V4a).
	LastTrap = FCataclysmPlacedTrap();

	// AND THE RESISTANCE A ROW WAS HOLDING AT NOUGHT. Ruled 2026-10-12. A judgement by the writing session: the hold
	// is a temporary thing laid on the character, and this function removes what is temporary. The revived
	// character holds none until the row fires again, which is its period into the next combat.
	ResistanceHeldAtNoughtType = NAME_None;

	// THE HEALTH DEBT, WHAT IS OWED AND WHEN IT FALLS DUE TOGETHER, the pair
	// `UCataclysmHealthDebt::ClearOnKill` writes. Issue #1013, answered by the
	// same ruling: every character, The Reckoning included. That keystone's debt
	// "is cleared by killing an enemy and never by time", which says what clears
	// it in play and does not say it survives a death.
	const FGameplayAttribute Owed =
		UCataclysmClassResourceAttributeSet::GetHealthOwedAttribute();
	if (HasAttributeSetForAttribute(Owed))
	{
		Ended.HealthOwed = FMath::Max(0.0f, GetNumericAttribute(Owed));
		SetNumericAttributeBase(Owed, 0.0f);
	}
	ClearHealthDebtDue();
	// AND WHAT SKILLS HAD COST TOWARD BLOOD TITHE'S NEXT SECOND, a judgement: it was paid in the life that ended. And what
	// Flesh Craver would have given back, for the same reason.
	HealthCostTowardACooldownCut = 0.0f;
	HealthTakenByEnemyHits.Reset();

	// AND WHEN THE CORRUPTED DOUBLE LAST TOOK HEALTH, which is asked only of a death. Issue #2693.
	TheDoubleLastTookHealthAtSeconds = -1.0;

	// AND THE DELAYED DAMAGE STILL TO BE DRAINED. Ruled 2026-10-12, for "25%-50% of damage taken is dealt over 4-8
	// seconds": a death clears the store. HERE, WHERE THE HEALTH DEBT IS CLEARED, which is the revival and not the
	// moment of death. Between the two nothing is drained: `UCataclysmDelayedDamage::DrainStep` skips a corpse.
	Ended.DelayedDamageOwed = ClearDelayedDamage();

	// THE WINDOWS A RECENT EVENT OPENED, back to the "never" every character
	// starts with. Each is a bonus or a protection that lasts a few seconds after
	// something happened, which is a temporary buff by another name. The health
	// cost timestamp's own comment already said that carrying it across a respawn
	// "would only let a character keep a window it did not earn".
	LastHealthCostAtSeconds = -1.0f;
	LastChargeSkillAtSeconds = -1.0f;
	LastBasicAttackAtSeconds = -1.0f;
	LastBlockAtSeconds = -1.0f;
	AmountsBlocked.Reset();
	LastSummonAtSeconds = -1.0f;
	LastEvadeAtSeconds = -1.0f;
	// AND THE SABOTEUR'S GADGET-STRUCK WINDOW, 2026-11-25, a window like the rest.
	LastGadgetStruckAtSeconds = -1.0f;
	// AND BLOOD PRICE'S HELD DAMAGE AND A DEATHMARK, 2026-11-25: each lasts a few seconds after something happened.
	BloodPriceDamage = 0.0f;
	BloodPriceUntilSeconds = -1.0f;
	DeathmarkedPercent = 0.0f;
	DeathmarkedUntilSeconds = -1.0f;
	LastHitTakenAtSeconds = -1.0f;
	LastLandedHitTakenAtSeconds = -1.0f;
	// AND WHO LAST LANDED A HIT, 2026-12-21, beside the times of the hits.
	LastToLandAHitOnThis.Reset();
	LastNonTickHitTakenAtSeconds = -1.0f;
	SecondsBetweenLastTwoHitsTaken = -1.0f;
	LastClassResourceFullAtSeconds = -1.0f;
	LastClassResourceEmptyAtSeconds = -1.0f;
	// THE BOSS WINDOW TOO, which issue #2010 added without adding it here, so a
	// window opened by striking a Boss survived the character's revival. Found
	// while adding the five below; the respawn test now opens every window.
	LastStruckABossAtSeconds = -1.0f;
	// AND THE DEATH TREES' TWO CLOCKS: the last kill, with the decay's hold after it (slice B left both out of here,
	// so a kill before a death held the decay and opened `seconds_after_kill` after the revival), and the last spend
	// of Fervour (slice C3a, 2026-11-25).
	LastOwnKillAtSeconds = -1.0f;
	KillDecayHeldUntilSeconds = -1.0f;
	LastFervourSpentAtSeconds = -1.0f;
	// AND CINDERS KEPT'S SHARES STILL TO RETURN, as every wait is cleared (slice C3c, 2026-11-25). A share
	// spent before a death does not arrive after the revival. Phylactery's wait was cleared here too until the Soul
	// Collector tree's slice 8a (2026-12-20) replaced that save with a revival once per dungeon, which a death does not
	// reset.
	FervourToReturn.Reset();
	// AND WHO HAS STRUCK IT, so a revived character is "not yet struck" by
	// everyone again. Issue #1815.
	StruckBy.Reset();
	CriticallyStruckBy.Reset();
	// AND WHEN EACH FIRST STRUCK IT, cleared with the record it is written
	// beside. Ruled 2026-10-12.
	FirstStruckBy.Reset();
	// AND WHEN EACH FIRST STRUCK IT IN ITS CURRENT COMBAT, so a revived
	// character is immune to nobody. Ruled 2026-10-12.
	EngagedBy.Reset();
	// AND THE COMBAT CLOCK: a revived character starts out of combat, counted
	// from its revival. Issue #1815.
	LastCombatEventAtSeconds = -1.0f;
	CombatStartedAtSeconds = -1.0f;
	if (const UWorld* World = GetWorld())
	{
		RevivedAtSeconds = World->GetTimeSeconds();
	}
	LastSupportSkillAtSeconds = -1.0f;
	LastMovementSkillAtSeconds = -1.0f;
	LastMovementSkillEndedAtSeconds = -1.0f;
	LastMinionDiedAtSeconds = -1.0f;
	RecentMinionDeaths.Reset();
	LastSpellAtSeconds = -1.0f;
	LastMeleeHitTakenAtSeconds = -1.0f;
	LastCrowdControlAtSeconds = -1.0f;
	// AND WHAT THE SINGULARITY'S MOVES LEFT (2026-12-21): the two clocks, the second each enemy moved was waiting out, the
	// second of each limited row, and any move still waiting for its event.
	LastEnemyMovedAtSeconds = -1.0f;
	LastMoveDecayRestartAtSeconds = -1.0f;
	EnemyMovePaysAgainAtSeconds.Reset();
	EnemyMovedRowActedAtSeconds.Reset();
	QueuedEnemiesMoved.Reset();
	EnemyMoves = FCataclysmEnemyMoveState();
	// AND WHAT THE MAW'S EATING LEFT (2026-12-22): its two clocks, and any enemy eaten still waiting for its event. NOT WHO IS
	// EATING THIS CHARACTER, which is another's and stands only while a hit is written.
	Eating.LastEatenAtSeconds = -1.0f;
	Eating.LastEliteEatenAtSeconds = -1.0f;
	Eating.Waiting.Reset();
	// AND WHAT THE AVATAR OF MADNESS HAD RUNNING. The watch on the two tags stands, or it would be set up twice.
	const bool bMadnessIsWatched = Madness.bEndIsWatched;
	Madness = FCataclysmMadnessState();
	Madness.bEndIsWatched = bMadnessIsWatched;
	// AND ITS BELLY: the meals are gone, and none of them is digested.
	Belly.Meals.Reset();
	Belly.DigestsWaiting = 0;
	Belly.LastDigestedAtSeconds = -1.0;
	Belly.DigestedByUltimate = 0;
	Belly.SecondsTowardJaws = 0.0f;
	Belly.SecondsTowardHungerDigest = 0.0f;
	// AND THE REST OF ITS KEYSTONES AND CHOICES: what is pulled, the open mouths, the bites off a Boss, what cannot be suffered
	// again, and a bite made ready by a full bar.
	UCataclysmMawPrey::Clear(this);
	// ITS WAITS, THE PAIR OF FOLIE À DEUX, WHOM IT FRIGHTENED AND A FALL OF THE BAR AS WELL. A look at this frame's hits that is
	// already set for the next frame still comes, and finds none.
	const bool bSettleIsDue = MadnessSpread.bSettleIsDue;
	MadnessSpread = FCataclysmMadnessSpreadState();
	MadnessSpread.bSettleIsDue = bSettleIsDue;
	MadnessFear = FCataclysmMadnessFearState();
	DamageToBleedingUntilSeconds = -1.0f;
	DisplacementCount = 0;
	LastDisplacedAtSeconds = -1.0f;

	// AND THE WAITS PASSIVE NODES KEEP, BY THE SAME ANSWER AS THE COOLDOWNS: The
	// Breaking Point's cooldown, Rock Bottom's cooldown, and the intervals of the
	// Unstable Aura's nova and Beacon of Despair. Back to "never" as well, so the
	// first of each after the respawn is allowed at once, as it is for a
	// character that has never had one.
	DamageToBleedingNextAllowedSeconds = -1.0f;
	LowHealthReliefNextAllowedSeconds = -1.0f;
	NovaNextAllowedSeconds = -1.0f;
	AuraNextAllowedSeconds = -1.0f;
	UltimateOwedOnKey = ECataclysmAbilitySlot::None;
	DamageImmuneUntilSeconds = -1.0f;
	// AND THE WINDOWS AGAINST ONE DAMAGE TYPE, as the no-damage window above. Ruled 2026-10-12.
	DamageTypeImmuneUntilSeconds.Reset();
	ShieldWardNextAllowedSeconds = -1.0f;
	// AND THE REPRIEVE'S CLOCK AND ITS DEATH SENTENCE. Ruled 2026-10-18.
	LethalHitReprieveNextAllowedSeconds = -1.0f;
	DeathSentenceDueAtSeconds = -1.0f;
	DeathSentenceLiftingRarity = 0;

	// AND LEECH NOT YET PAID. `UCataclysmLeech::PayOutStep` skips a corpse, so a
	// payment promised by a hit before the death would resume paying out after
	// the respawn.
	LeechPayments.Reset();
	NoteLeechPaymentsChanged();

	// AND A HEAL HELD BACK BY "Healing you receive arrives over 4 seconds", for the same reason (H5, ruled 2026-12-18).
	DelayedHeals.Reset();

	// AND A POTION HEAL NOT YET PAID, for the same reason: `UCataclysmPotions::
	// HealStep` skips a corpse, so a drink taken just before the death would
	// finish healing after the respawn. The slots' charges are kept; a death
	// does not refill them and does not empty them. Issue #806.
	PotionHeal = FCataclysmPotionHeal();

	// AND THE LAST SKILL ITS GADGETS COPY. Ruled 2026-10-14: a death clears the record. See `SkillGadgetsCopy`.
	bHoldsSkillGadgetsCopy = false;

	// AND THE DOUBLINGS OF THE ULTIMATE'S COST. Ruled 2026-10-14: a death clears the count. See
	// `UltimateCostDoublingsHeld`.
	UltimateCostDoublings = 0;

	// AND THE BUFF A ROW DREW, with a gear refresh so the stat line is written without its lines. Ruled 2026-10-12;
	// a judgement by the writing session, as the held resistance above is. LAST, so the refresh reads a component
	// this function has finished with. Nothing, and no refresh, for a character holding no such buff.
	EndHeldRandomBuff();

	return Ended;
}

float UCataclysmAbilitySystemComponent::ExtendHealthDebtDueBy(
	float Seconds, float MostAltogether)
{
	// NOTHING OUTSTANDING MEANS NOTHING TO PUSH. Issue #995. The node says
	// "paying a health cost WHILE ONE IS STILL OWED", so a payment made with no
	// debt in hand does nothing at all, and setting a due time here would invent
	// a debt of nothing that then had to be cleared.
	//
	// NO WORLD MEANS NO CLOCK, the same refusal `NoteHealthDebtDueIn` makes.
	if (!GetWorld() || HealthDebtDueAtSeconds < 0.0f || Seconds <= 0.0f)
	{
		return 0.0f;
	}

	// AND NO MORE THAN THE ALLOWANCE THIS DEBT HAS LEFT. The design caps how
	// far a debt may be pushed out altogether rather than how far one payment
	// may push it, so the remaining allowance is the cap minus what previous
	// payments already used. Issue #996 carries the reading and its sources.
	const float Remaining =
		FMath::Max(0.0f, MostAltogether) - HealthDebtExtensionAppliedSeconds;
	const float Moved = FMath::Min(Seconds, Remaining);
	if (Moved <= 0.0f)
	{
		return 0.0f;
	}

	HealthDebtDueAtSeconds += Moved;
	HealthDebtExtensionAppliedSeconds += Moved;
	return Moved;
}

void UCataclysmAbilitySystemComponent::NoteChargeSkillUsed()
{
	// NO WORLD MEANS NO CLOCK, the same reasoning as the two stamps above.
	if (const UWorld* World = GetWorld())
	{
		LastChargeSkillAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("charge_skill")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceChargeSkillUsed() const
{
	const UWorld* World = GetWorld();
	if (!World || LastChargeSkillAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	// Clamped at zero for the reason the two readings above are: a test that
	// sets world time by hand can move it backwards, and a negative answer
	// would read as "never" and shut a window that had just opened.
	return FMath::Max(
		0.0f, World->GetTimeSeconds() - LastChargeSkillAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteBasicAttackUsed()
{
	if (const UWorld* World = GetWorld())
	{
		LastBasicAttackAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("basic_attack")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceBasicAttackUsed() const
{
	const UWorld* World = GetWorld();
	if (!World || LastBasicAttackAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(
		0.0f, World->GetTimeSeconds() - LastBasicAttackAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteEnergyShieldBroken()
{
	ActOnEvent(FName(TEXT("energy_shield_broken")));
}

void UCataclysmAbilitySystemComponent::NoteEnergyShieldRecharged()
{
	ActOnEvent(FName(TEXT("energy_shield_recharged")));
}

void UCataclysmAbilitySystemComponent::NotePlayerDeath()
{
	ActOnEvent(FName(TEXT("player_death")));
}

void UCataclysmAbilitySystemComponent::NoteGadgetDestroyed(const AActor* Gadget,
														   const FGameplayTagContainer& GadgetTags)
{
	ActOnEvent(FName(TEXT("gadget_destroyed")), &GadgetTags, /*EventAmount=*/0.0f,
			   /*bLanded=*/true, Gadget);
}

void UCataclysmAbilitySystemComponent::NoteGadgetStruck()
{
	if (const UWorld* World = GetWorld())
	{
		LastGadgetStruckAtSeconds = World->GetTimeSeconds();
	}

	// AND THE EVENT OF THE SAME NAME, as `NoteBlocked` raises `block` beside its clock: every `seconds_after_<event>`
	// clock is an event a row may act on, which `tools/tests/test_pool_action_names_match_the_engine.py` holds.
	ActOnEvent(FName(TEXT("gadget_struck")));
}

const TCHAR* UCataclysmAbilitySystemComponent::CannotBeTargetedBeyondMetresWhileMovingStat =
	TEXT("cannot_be_targeted_beyond_metres_while_moving");

float UCataclysmAbilitySystemComponent::SecondsSinceLandedHitTaken() const
{
	const UWorld* World = GetWorld();
	if (!World || LastLandedHitTakenAtSeconds < 0.0f)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, World->GetTimeSeconds() - LastLandedHitTakenAtSeconds);
}

float UCataclysmAbilitySystemComponent::ThinAirHidesBeyondMetres() const
{
	// MOVING FIRST, a flag: a character standing still is never hidden, and the pipeline is not asked for it.
	if (!IsMoving())
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, StatForSkill(FName(CannotBeTargetedBeyondMetresWhileMovingStat), FGameplayTagContainer(),
										 /*Fallback=*/0.0f));
}

bool UCataclysmAbilitySystemComponent::IsHiddenByThinAirFrom(double DistanceSquaredCm) const
{
	const double BeyondCm = static_cast<double>(ThinAirHidesBeyondMetres()) * 100.0;
	return BeyondCm > 0.0 && DistanceSquaredCm > BeyondCm * BeyondCm;
}

void UCataclysmAbilitySystemComponent::MarkWithDeathmark(float Percent, float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	DeathmarkedPercent = FMath::Max(0.0f, Percent);
	DeathmarkedUntilSeconds = World->GetTimeSeconds() + Seconds;
}

bool UCataclysmAbilitySystemComponent::IsDeathmarked() const
{
	const UWorld* World = GetWorld();
	return World && DeathmarkedUntilSeconds >= 0.0f && World->GetTimeSeconds() < DeathmarkedUntilSeconds;
}

float UCataclysmAbilitySystemComponent::DeathmarkPercentNow() const
{
	return IsDeathmarked() ? DeathmarkedPercent : 0.0f;
}

float UCataclysmAbilitySystemComponent::PlacedDamageTakenPercentOn(const UAbilitySystemComponent* Carrier)
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Carrier);
	return Cataclysm ? Cataclysm->PlacedPercentNow(EPlacedStackKind::DamageTaken) : 0.0f;
}

float UCataclysmAbilitySystemComponent::PlacedDamageReductionRemovedOn(const UAbilitySystemComponent* Carrier)
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Carrier);
	return Cataclysm ? Cataclysm->PlacedPercentNow(EPlacedStackKind::DamageReductionRemoved) : 0.0f;
}

float UCataclysmAbilitySystemComponent::DeathmarkPercentOn(const UAbilitySystemComponent* Carrier)
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Carrier);
	return Cataclysm ? Cataclysm->DeathmarkPercentNow() : 0.0f;
}

void UCataclysmAbilitySystemComponent::HoldBloodPrice(float Damage, float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Damage <= 0.0f || Seconds <= 0.0f)
	{
		return;
	}
	BloodPriceDamage = Damage;
	BloodPriceUntilSeconds = World->GetTimeSeconds() + Seconds;
}

float UCataclysmAbilitySystemComponent::BloodPriceHeldNow() const
{
	return BloodPriceSecondsLeft() > 0.0f ? BloodPriceDamage : 0.0f;
}

float UCataclysmAbilitySystemComponent::BloodPriceSecondsLeft() const
{
	const UWorld* World = GetWorld();
	if (!World || BloodPriceDamage <= 0.0f || BloodPriceUntilSeconds < 0.0f)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, BloodPriceUntilSeconds - World->GetTimeSeconds());
}

void UCataclysmAbilitySystemComponent::SpendBloodPrice()
{
	BloodPriceDamage = 0.0f;
	BloodPriceUntilSeconds = -1.0f;
}

float UCataclysmAbilitySystemComponent::SecondsSinceGadgetStruck() const
{
	const UWorld* World = GetWorld();
	if (!World || LastGadgetStruckAtSeconds < 0.0f)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, World->GetTimeSeconds() - LastGadgetStruckAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteTriggeredATrapOf(const UAbilitySystemComponent* TrapsPlayer,
														   const AActor* Trap, int32 Triggering)
{
	// THE FIRST ONLY: a later triggering, of another trap or of the same one rearmed, leaves the record naming the first.
	if (TrapsPlayer && Trap && !FirstTrapTriggeredOf.Contains(TrapsPlayer))
	{
		FTrapTriggering First;
		First.Trap = Trap;
		First.Triggering = Triggering;
		FirstTrapTriggeredOf.Add(TrapsPlayer, First);
	}
}

bool UCataclysmAbilitySystemComponent::TriggeredATrapOfOtherThan(const UAbilitySystemComponent* TrapsPlayer,
																 const TWeakObjectPtr<const AActor>& Trap,
																 int32 Triggering) const
{
	// THE TRAP COMPARED BY IDENTITY, which a weak pointer keeps after its trap is used up and gone, AND THE TRIGGERING BY
	// ITS COUNT, so every blow of the first triggering, a late one included, is that triggering's, and a second
	// triggering of the same trap is not (the coordinating session's ruling of 2026-11-25).
	const FTrapTriggering* First = TrapsPlayer ? FirstTrapTriggeredOf.Find(TrapsPlayer) : nullptr;
	return First && !(First->Trap == Trap && First->Triggering == Triggering);
}

void UCataclysmAbilitySystemComponent::NoteResourceConsumed(float Amount,
															const FGameplayTagContainer* Tags,
															int32 Times)
{
	for (int32 Each = 0; Each < Times; ++Each)
	{
		ActOnEvent(FName(TEXT("resource_consumed")), Tags, Amount);
	}
}

void UCataclysmAbilitySystemComponent::NoteBlocked()
{
	if (const UWorld* World = GetWorld())
	{
		LastBlockAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("block")));
}

void UCataclysmAbilitySystemComponent::NoteBlocked(const AActor* Attacker, float DamageBlocked)
{
	if (const UWorld* World = GetWorld())
	{
		LastBlockAtSeconds = World->GetTimeSeconds();
	}
	KeepTheAmountBlocked(DamageBlocked);

	// AND SPITEFUL GUARD'S STORE, before the block's rows act (V2b, 2026-11-25).
	NoteBlockedDamageForRetaliation(DamageBlocked);

	// AND THE RUNNING SELF BUFFS THAT HEAR A BLOCK, beside it and before the block's rows act: Braced Guard's store for the
	// next attack and Fortress's reflection (the War weapon skills' slice WS4b, issue #2972, P5 and P6).
	UCataclysmSelfBuffSkill::NoteBlockedByHolder(this, Attacker, DamageBlocked);

	ActOnEvent(FName(TEXT("block")), /*EventTags=*/nullptr,
			   /*EventAmount=*/FMath::Max(0.0f, DamageBlocked), /*bLanded=*/true, Attacker);
}

bool UCataclysmAbilitySystemComponent::CountedToNth(const FCataclysmPoolAction& Action)
{
	if (Action.EveryNth <= 1)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	TArray<float>& Times = EventCountTimes.FindOrAdd(Action.TriggerKey);
	// ONLY THE EVENTS INSIDE THE WINDOW COUNT, so "in quick succession" means
	// the last N fell within it, however many came before.
	Times.RemoveAll([Now, &Action](float At)
	{
		return Action.CountWindowSeconds > 0.0f && Now - At > Action.CountWindowSeconds;
	});
	Times.Add(Now);
	if (Times.Num() < Action.EveryNth)
	{
		return false;
	}
	// AND THE COUNT STARTS AGAIN once it acts, ruled 2026-10-02.
	Times.Reset();
	return true;
}

void UCataclysmAbilitySystemComponent::KeepTheCountFull(const FCataclysmPoolAction& Action)
{
	if (Action.EveryNth > 1)
	{
		const UWorld* World = GetWorld();
		EventCountTimes.FindOrAdd(Action.TriggerKey).Init(World ? World->GetTimeSeconds() : 0.0f, Action.EveryNth - 1);
	}
}

float UCataclysmAbilitySystemComponent::SecondsSinceBlocked() const
{
	const UWorld* World = GetWorld();
	if (!World || LastBlockAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastBlockAtSeconds);
}

float UCataclysmAbilitySystemComponent::DamageBlockedWithin(float Seconds) const
{
	const UWorld* World = GetWorld();
	const FAmountBlocked* const Largest = World ? AmountsBlocked.FindByPredicate([&](const FAmountBlocked& Each)
	{
		return World->GetTimeSeconds() - Each.AtSeconds <= Seconds;
	}) : nullptr;
	return Largest ? Largest->Amount : 0.0f;
}

void UCataclysmAbilitySystemComponent::KeepTheAmountBlocked(float Amount)
{
	const UWorld* World = GetWorld();
	if (!World || Amount <= 0.0f)
	{
		return;
	}
	while (!AmountsBlocked.IsEmpty() && AmountsBlocked.Last().Amount <= Amount)
	{
		AmountsBlocked.Pop();
	}
	// A FULL LIST LETS GO OF THE SMALLEST IT HOLDS, the last, and the new block takes its place: the largest is what is asked
	// for, and a new block refused would leave a list of old ones that never empties.
	if (AmountsBlocked.Num() >= MostAmountsBlockedKept)
	{
		AmountsBlocked.Pop();
	}
	AmountsBlocked.Add({World->GetTimeSeconds(), Amount});
}

void UCataclysmAbilitySystemComponent::NoteSummonUsed()
{
	if (const UWorld* World = GetWorld())
	{
		LastSummonAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("summon")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceSummonUsed() const
{
	const UWorld* World = GetWorld();
	if (!World || LastSummonAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastSummonAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteEvaded()
{
	if (const UWorld* World = GetWorld())
	{
		LastEvadeAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("dodge")));
}

void UCataclysmAbilitySystemComponent::NoteEvaded(const AActor* Attacker, bool bMelee)
{
	if (const UWorld* World = GetWorld())
	{
		LastEvadeAtSeconds = World->GetTimeSeconds();
	}

	// ONE TAG, AND ALWAYS ONE OF THE TWO. Ruled 2026-10-07: "ranged" is any attack
	// that is not melee, spells included. So the event says melee when the blow
	// carried `Type.Melee` and ranged otherwise, and a row scopes itself with
	// Required Tags. `PoolActionAllowed` refuses a scoped row on an event with no
	// tags, which is what the form above still is.
	FGameplayTagContainer KindOfBlow;
	const FGameplayTag MeleeOrRanged = bMelee ? UCataclysmDamageCalculation::MeleeTag()
											  : UCataclysmDamageCalculation::RangedTag();
	if (MeleeOrRanged.IsValid())
	{
		KindOfBlow.AddTag(MeleeOrRanged);
	}

	// AND SEEN, for one who stands in smoke of its own: the blow tears a hole in that.
	if (const AActor* const Self = GetAvatarActor(); Self && Attacker)
	{
		FCataclysmWarCunningLooks::TearTheSmoke(*Self, *Attacker);
	}

	ActOnEvent(FName(TEXT("dodge")), &KindOfBlow, /*EventAmount=*/0.0f, /*bLanded=*/true, Attacker);
}

bool UCataclysmAbilitySystemComponent::NoteEvadedByAGadget(const AActor* Attacker, bool bMelee)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (!World
		|| (LastGadgetEvadeCountedAtSeconds >= 0.0
			&& Now - LastGadgetEvadeCountedAtSeconds < GadgetEvadeCountsEverySeconds - UE_KINDA_SMALL_NUMBER))
	{
		return false;
	}
	LastGadgetEvadeCountedAtSeconds = Now;
	NoteEvaded(Attacker, bMelee);
	return true;
}

float UCataclysmAbilitySystemComponent::SecondsSinceEvaded() const
{
	const UWorld* World = GetWorld();
	if (!World || LastEvadeAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastEvadeAtSeconds);
}

const TCHAR* UCataclysmAbilitySystemComponent::HitTakenCancelsSkillsStat = TEXT("hit_taken_cancels_skills");

void UCataclysmAbilitySystemComponent::NoteHitTaken(bool bLanded)
{
	// NOBODY NAMED AND A HIT. A blow nobody is named for interrupts as any
	// other landed blow does; see the form below.
	NoteHitTaken(bLanded, /*Attacker=*/nullptr, /*bNotAHit=*/false);
}

void UCataclysmAbilitySystemComponent::NoteHitTaken(bool bLanded, const AActor* Attacker, bool bNotAHit,
												float PercentOfMaxHealthLost, bool bBlocked)
{
	// THE LANDED BLOWS, TICKS INCLUDED, for Thin Air's "Taking damage" (2026-11-25): damage includes a tick, and an
	// evaded blow is not damage. The one reading here that a tick still moves; left as it is on 2026-12-21, when the
	// owner's "yes, ignore dot" was ruled for hits.
	const UWorld* World = GetWorld();
	if (World && bLanded)
	{
		LastLandedHitTakenAtSeconds = World->GetTimeSeconds();
	}

	// AND A BLOW TAKEN, TICK OR NOT, IS HALF OF WHAT "IN COMBAT" MEANS. Issue #1815.
	NoteCombatEvent();

	// A DAMAGE-OVER-TIME TICK OR AN AURA'S PULSE IS NOT A HIT, AND NOTHING BELOW ANSWERS IT. The owner, 2026-12-21:
	// "yes, ignore dot", for the `hit_taken` event and the `seconds_after_hit_taken` condition, with an aura's pulse
	// read as a tick is, as the owner's ruling of 2026-12-16 reads them for whatever answers being struck. Until then
	// both counted a tick, and five readers below refused one each on their own.
	if (bNotAHit)
	{
		return;
	}

	// WHETHER A LANDED HIT WAS BLOCKED, HELD WHILE THE ROWS ACT, for `hit_taken_was_unblocked` (Consecutive Blocks, the
	// War trees' engine slice E2, 2026-11-27). -1 for an evaded blow, which refuses.
	TGuardValue<int32> SaysWhetherBlocked(HitTakenBlockedNow, bLanded ? (bBlocked ? 1 : 0) : -1);
	if (World)
	{
		LastHitTakenAtSeconds = World->GetTimeSeconds();
		// AND THE GAP BETWEEN THE LAST TWO LANDED HITS, for `two_hits_taken_within_seconds` (Counter Stance, the War
		// trees' engine slice E2, 2026-11-27). Set before the rows below act, so the second hit counts.
		if (bLanded)
		{
			SecondsBetweenLastTwoHitsTaken = LastNonTickHitTakenAtSeconds >= 0.0f
				? LastHitTakenAtSeconds - LastNonTickHitTakenAtSeconds
				: -1.0f;
			LastNonTickHitTakenAtSeconds = LastHitTakenAtSeconds;
		}
	}

	// AND A GADGET'S LANDED HIT IS ITS SUMMONER'S "UNDER ATTACK". The Saboteur's device conditions, 2026-11-25
	// (Overcautious): a landed hit on a gadget (`ACataclysmMinion::IsGadget`), told to the summoner's ability system.
	if (bLanded)
	{
		const ACataclysmMinion* Gadget = Cast<ACataclysmMinion>(GetAvatarActor());
		if (Gadget && Gadget->IsGadget())
		{
			if (UCataclysmAbilitySystemComponent* Summoners = Cast<UCataclysmAbilitySystemComponent>(
					UCataclysmTargeting::AbilitySystemOf(Gadget->Summoner.Get())))
			{
				Summoners->NoteGadgetStruck();
			}
		}
	}

	// AND IT CUTS SHORT THE SKILLS THIS CHARACTER IS USING, IF A ROW SAYS SO.
	// Ruled 2026-10-08. A LANDED HIT, AND NOT THE CHARACTER'S OWN.
	//
	// THE CHARACTER'S OWN IS ITS BODY OR ITS OWNER. A player's ability system is
	// owned by the player state and worn by the pawn, and a blow may name
	// either as its instigator.
	const bool bOwnBlow = Attacker && (Attacker == GetAvatarActor() || Attacker == GetOwnerActor());
	if (bLanded && !bOwnBlow && Attacker)
	{
		// AND WHO LANDED IT IS KEPT, for "the enemy that last hit you" (2026-12-21). See `LastToLandAHit`.
		LastToLandAHitOnThis = const_cast<AActor*>(Attacker);
	}
	if (bLanded && !bOwnBlow)
	{
		// ASKED FOR EACH RUNNING SKILL WITH ITS OWN TAGS, so a row requiring
		// `Type.Channel` reaches a channelled skill and no other, and a row with
		// no tags reaches them all. The skill is asked first whether a hit could
		// cut it short at all, which is what leaves a self buff, an aura and a
		// planted weapon alone and saves the lookup for every skill not running.
		//
		// COLLECTED FIRST AND CANCELLED AFTER, because cancelling changes the
		// list being walked, as `ClearWhatDeathEnds` says of its own.
		TArray<FGameplayAbilitySpecHandle> CutShort;
		for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
		{
			if (!Spec.IsActive())
			{
				continue;
			}

			const UCataclysmSkillTemplate* Running = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Running && Running->CanBeInterruptedByAHit()
				&& StatForSkill(FName(HitTakenCancelsSkillsStat), Running->SkillTags, 0.0f) > 0.0f)
			{
				CutShort.Add(Spec.Handle);
			}
		}

		// CANCELLED, WHICH REFUNDS NOTHING: the cost and the cooldown were
		// committed when the skill was used. Each skill's own `EndAbility` stops
		// what it had still to do.
		for (const FGameplayAbilitySpecHandle& Handle : CutShort)
		{
			CancelAbilityHandle(Handle);
		}
	}

	// AFTER THE CANCEL, AND THE ORDER IS DELIBERATE. A row that answers a hit by
	// starting something was not running when the hit landed, so what it starts
	// here is not among the skills collected above.
	// AND HOW MUCH OF MAXIMUM HEALTH IT TOOK, for Avenging Dead (the Death trees' slice C6d2), as ruled (Q2): held while
	// announced, for the condition, and carried as the event's amount, nought when unknown. No row on `hit_taken` read
	// the amount before (it was nought): its pool actions take a share of the maximum, its own stacks count, and its
	// status lands on the wearer, none of them sized by the amount.
	TGuardValue<float> SaysHowMuchItTook(HitBeingAnnouncedPercentOfMaxHealth, PercentOfMaxHealthLost);
	// AND WHO STRUCK, since the War vow options' third slice, V3a (2026-11-25), ruled "any hit: pass the attacker on
	// hit taken" for Thornwall's stack. Not for the character's own blow, which has no other character to place
	// anything on (a tick never reaches here: see the return above). A row that places a
	// stack acts only on a landed event naming a character, so an evaded blow places nothing either. NO SHIPPED ROW
	// ON `hit_taken` READ A TARGET BEFORE THIS: its three action rows (`health`, `apply_status_to_self`,
	// `teleport_randomly`) and Feasting's own-stack row all act on the wearer, and none carries a target condition.
	ActOnEvent(FName(TEXT("hit_taken")), nullptr, FMath::Max(0.0f, PercentOfMaxHealthLost), bLanded,
			   bOwnBlow ? nullptr : Attacker);

	// AND A LANDED HIT MAY SUMMON A WARHOUND, Warlord's Will's six-piece. Ruled 2026-10-18 (Q4): "10% per blow taken
	// through hit_taken with its 0.25 s trigger cooldown; damage-over-time ticks do not count". The blows that raise
	// `hit_taken` above as landed. The roll, the quarter second and the summon are
	// `ACataclysmMinion::RollForWarhoundOnHitTaken`'s; a character with no such row stops at its first stat.
	if (bLanded)
	{
		ACataclysmMinion::RollForWarhoundOnHitTaken(GetAvatarActor());
	}
}

float UCataclysmAbilitySystemComponent::SecondsSinceHitTaken() const
{
	const UWorld* World = GetWorld();
	if (!World || LastHitTakenAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastHitTakenAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteHitDealt()
{
	// THE OTHER HALF. Issue #1815.
	NoteCombatEvent();
}

void UCataclysmAbilitySystemComponent::NoteCombatEvent()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// A NEW COMBAT BEGINS WHEN THE LAST ONE HAD LAPSED, or there was none. The
	// same boundary `SecondsInCombat` draws: an event exactly the lapse after
	// the one before is still the same combat.
	const float Now = World->GetTimeSeconds();
	if (LastCombatEventAtSeconds < 0.0f
		|| Now - LastCombatEventAtSeconds > CombatLapseSeconds)
	{
		// WHAT IS STILL HELD FROM THE LAST COMBAT IS CARRIED INTO THIS ONE, asked before the clocks move (Grinding
		// Advance, the War trees' engine slice E3).
		CombatSecondsCarriedIn = FMath::Max(0.0f, CombatSecondsHeld());
		CombatStartedAtSeconds = Now;
	}
	LastCombatEventAtSeconds = Now;
}

const TCHAR* UCataclysmAbilitySystemComponent::CombatSecondsFallSlowerStat = TEXT("combat_seconds_fall_slower");

float UCataclysmAbilitySystemComponent::CombatSecondsHeld() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return -1.0f;
	}
	if (LastCombatEventAtSeconds < 0.0f || CombatStartedAtSeconds < 0.0f)
	{
		return 0.0f;
	}
	const float InCombat = SecondsInCombat();
	if (InCombat >= 0.0f)
	{
		return CombatSecondsCarriedIn + InCombat;
	}
	// OUT OF COMBAT: what was held when the combat lapsed, falling. THE FLAG IS READ WITHOUT A STATE, so asking it never
	// asks `CurrentConditions`, which asks this.
	const float AtLapse =
		CombatSecondsCarriedIn + FMath::Max(0.0f, LastCombatEventAtSeconds + CombatLapseSeconds - CombatStartedAtSeconds);
	const FCataclysmStatInputs* Slower = StatInputs.Find(FName(CombatSecondsFallSlowerStat));
	const float Rate = Slower
			&& UCataclysmStatPipeline::Evaluate(0.0f, Slower->Modifiers, FGameplayTagContainer()).Final > 0.0f
		? 0.5f
		: 1.0f;
	const float Since = FMath::Max(0.0f, World->GetTimeSeconds() - LastCombatEventAtSeconds - CombatLapseSeconds);
	return FMath::Max(0.0f, AtLapse - Rate * Since);
}

float UCataclysmAbilitySystemComponent::SecondsInCombat() const
{
	const UWorld* World = GetWorld();
	if (!World || LastCombatEventAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	const float Now = World->GetTimeSeconds();
	if (Now - LastCombatEventAtSeconds > CombatLapseSeconds)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, Now - CombatStartedAtSeconds);
}

bool UCataclysmAbilitySystemComponent::HasLeechPool(ECataclysmLeechPool LeechPool) const
{
	switch (LeechPool)
	{
	case ECataclysmLeechPool::Health:
		return GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) > 0.0f;
	case ECataclysmLeechPool::Mana:
		return GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()) > 0.0f;
	case ECataclysmLeechPool::EnergyShield:
		return GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()) > 0.0f;
	}
	return false;
}

void UCataclysmAbilitySystemComponent::NoteLeechPaymentsChanged()
{
	// LEECHING IS A PAYMENT STILL OWED INTO A POOL THE CHARACTER HAS, the rule
	// the count of pools being leeched into follows. Ruled 2026-10-07.
	bool bLeeching = false;
	for (const FCataclysmLeechPayment& Owed : LeechPayments)
	{
		if (Owed.Remaining > 0.0f && HasLeechPool(Owed.Pool))
		{
			bLeeching = true;
			break;
		}
	}

	if (!bLeeching)
	{
		// NOTHING OWED, SO THE CLOCK RETURNS TO NOUGHT and the next payment
		// starts it again.
		LeechingSinceSeconds = -1.0f;
		return;
	}

	// STARTED ONCE AND LEFT ALONE WHILE ANYTHING IS OWED, so a second hit
	// landing during a payout does not restart it. With no world there is no
	// time to stamp, and the clock stays unstarted.
	if (LeechingSinceSeconds < 0.0f)
	{
		if (const UWorld* World = GetWorld())
		{
			LeechingSinceSeconds = World->GetTimeSeconds();
		}
	}
}

float UCataclysmAbilitySystemComponent::SecondsLeeching() const
{
	const UWorld* World = GetWorld();
	if (!World || LeechingSinceSeconds < 0.0f)
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LeechingSinceSeconds);
}

int32 UCataclysmAbilitySystemComponent::BeginAUse()
{
	// NEVER 0, which every blow that names no use carries. A character would need two thousand million uses to wrap.
	LastUseNumber = LastUseNumber >= MAX_int32 - 1 ? 1 : LastUseNumber + 1;

	// THE OLDEST RECORD GOES as each new use begins, so the map holds at most the last few dozen uses.
	EnemyStruckByUse.Remove(LastUseNumber - UsesWhoseEnemyIsKept);
	return LastUseNumber;
}

bool UCataclysmAbilitySystemComponent::MayStrikeInThisUse(
	int32 UseNumber, const AActor* Target, const FGameplayTagContainer& SkillTags)
{
	// NOT ONE ANOTHER CAST OF ITS VOLLEY HAS STRUCK, FIRST, so such an enemy never becomes this use's one enemy.
	if (!MayStrikeInItsVolley(UseNumber, Target))
	{
		return false;
	}
	if (UseNumber <= 0 || !Target || StatForSkill(FName(OneEnemyPerUseStat), SkillTags, 0.0f) <= 0.0f)
	{
		return true;
	}

	// THE FIRST BLOW OF THE USE NAMES ITS ENEMY. A record whose enemy has since gone still refuses every other enemy:
	// the row says at most one enemy per use, and one that died has been the one.
	if (const TWeakObjectPtr<const AActor>* Struck = EnemyStruckByUse.Find(UseNumber))
	{
		return Struck->Get() == Target;
	}
	EnemyStruckByUse.Add(UseNumber, Target);
	return true;
}

bool UCataclysmAbilitySystemComponent::StrikesOneEnemyAtATime(const AActor* Striker,
															 const FGameplayTagContainer& SkillTags)
{
	const UCataclysmAbilitySystemComponent* Holder =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Striker));
	return Holder && Holder->StatForSkill(FName(OneEnemyPerUseStat), SkillTags, 0.0f) > 0.0f;
}

AActor* UCataclysmAbilitySystemComponent::NearestEnemyOf(const TArray<AActor*>& Candidates, const FVector& From,
														 const AActor* Striker)
{
	AActor* Nearest = nullptr;
	double NearestDistanceSquared = TNumericLimits<double>::Max();
	for (AActor* Candidate : Candidates)
	{
		if (!Candidate || !UCataclysmTargeting::IsHostileTo(Candidate, Striker))
		{
			continue;
		}
		const double DistanceSquared = FVector::DistSquared(From, Candidate->GetActorLocation());
		if (DistanceSquared < NearestDistanceSquared)
		{
			NearestDistanceSquared = DistanceSquared;
			Nearest = Candidate;
		}
	}
	return Nearest;
}

const AActor* UCataclysmAbilitySystemComponent::EnemyStruckInUse(int32 UseNumber) const
{
	const TWeakObjectPtr<const AActor>* Struck = EnemyStruckByUse.Find(UseNumber);
	return Struck ? Struck->Get() : nullptr;
}

void UCataclysmAbilitySystemComponent::NoteCastOfAVolley(int32 UseNumber, const FCataclysmCastOfAVolley& Which)
{
	const UWorld* World = GetWorld();
	if (UseNumber <= 0 || !Which.Volley.IsValid() || !World)
	{
		return;
	}
	// THE OLD ONES GO, ONCE A SECOND AT MOST: a volley at thirty enemies notes thirty casts in one frame.
	const double Now = World->GetTimeSeconds();
	if (Now - CastsOfVolleysLookedThroughAtSeconds >= 1.0)
	{
		CastsOfVolleysLookedThroughAtSeconds = Now;
		for (auto Each = CastsOfVolleys.CreateIterator(); Each; ++Each)
		{
			if (Now - Each.Value().BeganAtSeconds > CastsOfVolleysAreKeptSeconds)
			{
				Each.RemoveCurrent();
			}
		}
	}
	FKeptCastOfAVolley& Kept = CastsOfVolleys.FindOrAdd(UseNumber);
	Kept.Which = Which;
	Kept.BeganAtSeconds = Now;
}

const FCataclysmCastOfAVolley* UCataclysmAbilitySystemComponent::CastOfAVolley(int32 UseNumber) const
{
	const FKeptCastOfAVolley* Kept = CastsOfVolleys.Find(UseNumber);
	return Kept ? &Kept->Which : nullptr;
}

bool UCataclysmAbilitySystemComponent::MayStrikeInItsVolley(int32 UseNumber, const AActor* Target) const
{
	const FCataclysmCastOfAVolley* Which = CastOfAVolley(UseNumber);
	return !Which || Which->Volley->MayStrike(Target, Which->CastNumber);
}

void UCataclysmAbilitySystemComponent::NoteStruckInItsVolley(int32 UseNumber, const AActor* Target)
{
	if (const FCataclysmCastOfAVolley* Which = CastOfAVolley(UseNumber))
	{
		Which->Volley->NoteStruck(Target, Which->CastNumber);
	}
}

void UCataclysmAbilitySystemComponent::NoteBlowOfAUse(int32 UseNumber, const AActor* Target, bool bCritical)
{
	if (UseNumber <= 0 || !Target)
	{
		return;
	}
	if (UseNumber != CriticalRecordUse)
	{
		CriticalRecordUse = UseNumber;
		CriticalByTargetInUse.Reset();
	}
	CriticalByTargetInUse.Add(TWeakObjectPtr<const AActor>(Target), bCritical);
}

bool UCataclysmAbilitySystemComponent::BlowOfUseWasCritical(int32 UseNumber, const AActor* Target) const
{
	if (UseNumber <= 0 || UseNumber != CriticalRecordUse || !Target)
	{
		return false;
	}
	const bool* Critical = CriticalByTargetInUse.Find(TWeakObjectPtr<const AActor>(Target));
	return Critical && *Critical;
}

void UCataclysmAbilitySystemComponent::NoteSkillUsedLast(FGameplayAbilitySpecHandle Handle)
{
	LastSkillUsedHandle = Handle;
}

bool UCataclysmAbilitySystemComponent::IsTheLastSkillUsed(FGameplayAbilitySpecHandle Handle) const
{
	return Handle.IsValid() && Handle == LastSkillUsedHandle;
}

void UCataclysmAbilitySystemComponent::NoteChannelBegan()
{
	++ChannelsRunning;
	if (ChannelsRunning != 1)
	{
		// A SECOND CHANNELLED SKILL BEGUN WHILE ONE RUNS. The character was
		// channelling already, so the clock is left where it is and nothing is
		// announced: "the first 2 seconds of channeling" are not begun again.
		return;
	}

	// THE FIRST: THE CLOCK IS STAMPED. With no world there is no time to stamp
	// and it is stamped at nought, so the state is still set;
	// `SecondsChannelling` then answers -1 for the want of a world.
	const UWorld* World = GetWorld();
	ChannellingSinceSeconds = World ? World->GetTimeSeconds() : 0.0f;

	// ANNOUNCED AFTER THE STATE IS WRITTEN, so a listener that asks reads it.
	OnChannellingChanged.Broadcast(true);
}

void UCataclysmAbilitySystemComponent::NoteChannelEnded()
{
	if (ChannelsRunning <= 0)
	{
		// NOTHING WAS COUNTED, SO NOTHING IS TAKEN AWAY. See the header.
		return;
	}

	--ChannelsRunning;
	if (ChannelsRunning > 0)
	{
		// ANOTHER CHANNELLED SKILL IS STILL RUNNING, so the character still is.
		return;
	}

	ChannellingSinceSeconds = -1.0f;
	OnChannellingChanged.Broadcast(false);
}

bool UCataclysmAbilitySystemComponent::IsChannelling() const
{
	return ChannelsRunning > 0;
}

float UCataclysmAbilitySystemComponent::SecondsChannelling() const
{
	const UWorld* World = GetWorld();
	if (!World || ChannelsRunning <= 0 || ChannellingSinceSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - ChannellingSinceSeconds);
}

int32 UCataclysmAbilitySystemComponent::NoteSlowedUseBegan()
{
	++SlowedUsesRunning;
	if (SlowedUsesRunning == 1)
	{
		// ANNOUNCED AFTER THE STATE IS WRITTEN, so a listener that asks reads it.
		OnSkillUseSlowChanged.Broadcast(true);
	}
	return SkillUseSlowEpochNow;
}

void UCataclysmAbilitySystemComponent::NoteSlowedUseEnded(int32 Epoch)
{
	if (Epoch != SkillUseSlowEpochNow || SlowedUsesRunning <= 0)
	{
		// RELEASED ALREADY BY A MOVEMENT SKILL'S PRESS, or nothing was counted. See the header.
		return;
	}

	--SlowedUsesRunning;
	if (SlowedUsesRunning == 0)
	{
		OnSkillUseSlowChanged.Broadcast(false);
	}
}

void UCataclysmAbilitySystemComponent::EndTheSkillUseSlow()
{
	++SkillUseSlowEpochNow;
	if (SlowedUsesRunning <= 0)
	{
		return;
	}

	SlowedUsesRunning = 0;
	OnSkillUseSlowChanged.Broadcast(false);
}

void UCataclysmAbilitySystemComponent::NoteSkillUseBegan(const FGameplayAbilitySpecHandle Handle,
														 const float SwingSeconds, const bool bWholeRunBlocks)
{
	const UWorld* World = GetWorld();
	if (SwingSeconds > 0.0f && World)
	{
		const float Now = World->GetTimeSeconds();
		// A HELD KEY LOSES NO TIME TO WHOLE FRAMES. A skill that waits out its own swing begins again in the first frame
		// after that swing was over, and its next was counted from that frame, so every use of a held Heavy took up to a
		// frame longer than its use time states. It is counted from when the last swing was over, if that was within
		// this frame: the basic attack's rule of 2026-12-21 (`ACataclysmPlayerController::TrySwing`), the owner's of
		// 2026-12-30 for every skill with no cooldown. One over earlier than that, because no key was held, is counted
		// from now, so no time is ever owed.
		//
		// WITH TWO MILLISECONDS MORE THAN THE FRAME. A swing of a whole number of frames ends on a frame, and the clock can
		// stand a rounding error short of that end: the use then begins one frame later, and what it lies behind is a frame
		// and that error. Asked for the bare frame it was counted from now, and a held Gravebell lost a frame at every use
		// (109, 109 and 108 frames for swings of 108; 2026-12-30).
		constexpr float RoundingSeconds = 0.002f;
		float From = Now;
		if (const float* const LastWasOver = SwingsInUse.Find(Handle);
			LastWasOver && *LastWasOver <= Now && Now - *LastWasOver <= World->GetDeltaSeconds() + RoundingSeconds
			&& WaitsOutItsOwnSwing(Handle))
		{
			From = *LastWasOver;
		}
		for (auto Swing = SwingsInUse.CreateIterator(); Swing; ++Swing)
		{
			if (Swing.Value() <= Now)
			{
				Swing.RemoveCurrent();
			}
		}
		SwingsInUse.Add(Handle, From + SwingSeconds);
	}
	if (bWholeRunBlocks)
	{
		WholeRunsInUse.Add(Handle);
	}
}

void UCataclysmAbilitySystemComponent::NoteSkillUseEnded(const FGameplayAbilitySpecHandle Handle)
{
	WholeRunsInUse.Remove(Handle);
}

bool UCataclysmAbilitySystemComponent::ASkillInUseBlocks(const FGameplayAbilitySpecHandle Pressing) const
{
	// ITS OWN SWING, WHEN IT HAS NO COOLDOWN to keep its next use waiting (a Heavy since 2026-12-16): without this a held
	// key started it again in the frame after its blow landed, partway through its own swing.
	const UWorld* World = GetWorld();
	const float* const ItsOwnEnds = SwingsInUse.Find(Pressing);
	if (World && ItsOwnEnds && World->GetTimeSeconds() < *ItsOwnEnds && WaitsOutItsOwnSwing(Pressing))
	{
		return true;
	}

	// OR ANOTHER SKILL IN USE, for every skill but one that places a gadget in the hands of a Field Engineer.
	return AnotherSkillIsInUse(Pressing) && !MayBeginBesideAnother(Pressing);
}

bool UCataclysmAbilitySystemComponent::IsInsideItsOwnSwing(const FGameplayAbilitySpecHandle Of) const
{
	const UWorld* World = GetWorld();
	const float* const ItsOwnEnds = SwingsInUse.Find(Of);
	return World && ItsOwnEnds && World->GetTimeSeconds() < *ItsOwnEnds;
}

bool UCataclysmAbilitySystemComponent::AnotherSkillIsInUse(const FGameplayAbilitySpecHandle Than) const
{
	// A SWING OF ANOTHER SKILL WHOSE TIME HAS NOT PASSED, by the world's clock.
	const UWorld* World = GetWorld();
	for (const TPair<FGameplayAbilitySpecHandle, float>& Swing : SwingsInUse)
	{
		if (World && Swing.Key != Than && World->GetTimeSeconds() < Swing.Value)
		{
			return true;
		}
	}

	// OR ANOTHER SKILL WHOSE WHOLE RUN BLOCKS, STILL RUNNING. Asked of the spec, so a run whose ability ended without
	// telling `NoteSkillUseEnded` (its spec taken away) keeps nobody waiting.
	for (const FGameplayAbilitySpecHandle& Running : WholeRunsInUse)
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Running);
		if (Running != Than && Spec && Spec->IsActive())
		{
			return true;
		}
	}
	return false;
}

const TCHAR* UCataclysmAbilitySystemComponent::GadgetSkillsNeverWaitStat = TEXT("gadget_skills_never_wait");

bool UCataclysmAbilitySystemComponent::MayBeginBesideAnother(const FGameplayAbilitySpecHandle Pressing) const
{
	const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Pressing);
	const UCataclysmSkillTemplate* Skill = Spec
		? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance() ? Spec->GetPrimaryInstance() : Spec->Ability.Get())
		: nullptr;
	return Skill && Skill->PlacesAGadget()
		&& StatForSkill(FName(GadgetSkillsNeverWaitStat), Skill->SkillTags, 0.0f) > 0.0f;
}

const TCHAR* UCataclysmAbilitySystemComponent::MovementSkillUsesItselfStat =
	TEXT("movement_skill_uses_itself_when_ready");
const TCHAR* UCataclysmAbilitySystemComponent::UltimateUsesItselfStat = TEXT("ultimate_uses_itself_when_ready");

bool UCataclysmAbilitySystemComponent::HoldsTheSlotThatUsesItself(ECataclysmAbilitySlot Slot) const
{
	const TCHAR* Flag = Slot == ECataclysmAbilitySlot::Movement ? MovementSkillUsesItselfStat
		: Slot == ECataclysmAbilitySlot::Ultimate ? UltimateUsesItselfStat
		: nullptr;
	return Flag && StatForSkill(FName(Flag), FGameplayTagContainer(), 0.0f) > 0.0f;
}

bool UCataclysmAbilitySystemComponent::IsReadyToUse(ECataclysmAbilitySlot Slot) const
{
	return IsReadyFor(Slot, /*bForALethalHit=*/false);
}

ECataclysmAbilitySlot UCataclysmAbilitySystemComponent::UltimateReadyForALethalHit() const
{
	const TGuardValue<bool> Asking(bAskedForALethalHit, true);
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		const UCataclysmGameplayAbility* Ability = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
		Ability = Ability ? Ability : Cast<UCataclysmGameplayAbility>(Spec.Ability);
		// ONLY A SKILL A KEY REACHES, which carries its key's tag on the spec: a free start has none.
		if (Ability && Ability->GetDesignedSlot() == ECataclysmAbilitySlot::Ultimate
			&& Ability->Slot != ECataclysmAbilitySlot::None
			&& Spec.GetDynamicSpecSourceTags().HasTagExact(CataclysmAbilitySlots::Tag(Ability->Slot))
			&& IsReadyFor(Ability->Slot, /*bForALethalHit=*/true))
		{
			return Ability->Slot;
		}
	}
	return ECataclysmAbilitySlot::None;
}

void UCataclysmAbilitySystemComponent::NoteLethalHitStoppedByUltimate(const ECataclysmAbilitySlot Key,
																	  const float ImmuneSeconds)
{
	UltimateOwedOnKey = Key;
	GrantDamageImmunity(ImmuneSeconds);
}

bool UCataclysmAbilitySystemComponent::UseTheUltimateOwed(const FVector* AimAt)
{
	const ECataclysmAbilitySlot Key = UltimateOwedOnKey;
	const FGameplayTag KeyTag = CataclysmAbilitySlots::Tag(Key);
	UltimateOwedOnKey = ECataclysmAbilitySlot::None;
	if (!KeyTag.IsValid() || UCataclysmSkillEffects::IsDead(GetAvatarActor()))
	{
		return false;
	}
	// WHAT IS IN USE ENDS FIRST: no Ultimate starts beside a running skill (the owner, 2026-12-12), and this one is used
	// "at once".
	EndSkillsInUse();
	// A KEY MADE INTO A TRAP OR A GADGET PLACES ONE EACH TIME IT GOES DOWN, and does nothing more while it is held. So a key
	// the player is holding counts as up for this press, and as held again after it.
	const bool bTrapKeyIsHeld = SkillTrapSlotsHeldDown.Remove(Key) > 0;
	const bool bGadgetKeyIsHeld = SkillGadgetSlotsHeldDown.Remove(Key) > 0;
	const bool bKeyIsDown = SlotKeysDown.Remove(KeyTag) > 0;
	const TGuardValue<bool> Using(bUsedForALethalHit, true);
	AbilityInputTagPressed(KeyTag, AimAt);
	ProcessAbilityInput();
	if (!bTrapKeyIsHeld)
	{
		SkillTrapSlotsHeldDown.Remove(Key);
	}
	if (!bGadgetKeyIsHeld)
	{
		SkillGadgetSlotsHeldDown.Remove(Key);
	}
	if (!bKeyIsDown)
	{
		SlotKeysDown.Remove(KeyTag);
	}
	return true;
}

void UCataclysmAbilitySystemComponent::EndSkillsInUse()
{
	CancelTheSwingInUse();
	// A COPY, because ending a skill takes it off the list.
	for (const FGameplayAbilitySpecHandle& Running : WholeRunsInUse.Array())
	{
		CancelAbilityHandle(Running);
	}
	WholeRunsInUse.Reset();
	// AND A MOVEMENT SKILL THAT IS STILL RUNNING, which no other skill waits for and so is in neither list: a leap held sunk
	// uses no other skill until it bursts, and a flight would carry the character on.
	TArray<FGameplayAbilitySpecHandle> Moving;
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.IsActive() && Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()))
		{
			Moving.Add(Spec.Handle);
		}
	}
	for (const FGameplayAbilitySpecHandle& Running : Moving)
	{
		CancelAbilityHandle(Running);
	}
	// AND THE PRESS THAT WAITED FOR ONE OF THEM, which would start before what this makes room for.
	ForgetTheSavedPress();
}

bool UCataclysmAbilitySystemComponent::IsReadyFor(const ECataclysmAbilitySlot Slot, const bool bForALethalHit) const
{
	// THE BASIC ATTACK IS NOT ONE OF "YOUR SKILLS" (ruling Q1), and a slot of None holds nothing.
	if (Slot == ECataclysmAbilitySlot::None || Slot == ECataclysmAbilitySlot::BasicAttack)
	{
		return false;
	}

	// A SLOT MADE INTO A TRAP OR A GADGET IS PRESSED WITHOUT ACTIVATING ITS SKILL, so it is asked what its own press
	// asks. Ruled by the coordinating session on 2026-12-18: ready means a press would start a use now.
	if (SlotIsASkillTrap(Slot))
	{
		return SkillTrapMayBePlacedNow(Slot);
	}
	if (SlotIsASkillGadget(Slot))
	{
		return SkillGadgetMayBePlacedNow(Slot);
	}

	const FGameplayTag SlotTag = CataclysmAbilitySlots::Tag(Slot);
	const FGameplayAbilityActorInfo* Info = AbilityActorInfo.Get();
	if (!SlotTag.IsValid() || !Info)
	{
		return false;
	}
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(SlotTag))
		{
			continue;
		}
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get();

		// A SWITCHED-ON AURA: a press would switch it off rather than use it (ruling Q3).
		if (Spec.IsActive() && Cast<UCataclysmAuraSkill>(Instance))
		{
			return false;
		}

		// THE QUESTIONS A PRESS MEETS, in `ProcessAbilityInput`'s order: a use of another skill keeping it waiting
		// (which a skill that never waits does not ask), the delay between two charges, and the activation test.
		const UCataclysmSkillTemplate* Template = Cast<UCataclysmSkillTemplate>(Instance);
		if (!bForALethalHit && Template && !Template->NeverWaitsForAnotherSkill() && ASkillInUseBlocks(Spec.Handle))
		{
			return false;
		}
		// NOR A SKILL WHOSE OWN RUN IS STILL GOING: the engine refuses a second start of it. Its cooldown answered this
		// until a flicker's cooldown began to wait for its end (2026-12-22).
		if (Template && Spec.IsActive() && (bForALethalHit || Template->ItsWholeRunBlocksOtherSkills()))
		{
			return false;
		}
		if (SkillChargeDelaySecondsLeft(Slot) > 0.0f)
		{
			return false;
		}
		return Instance->CanActivateAbility(Spec.Handle, Info);
	}
	return false;
}

int32 UCataclysmAbilitySystemComponent::CountSkillsReady() const
{
	int32 Ready = 0;
	// EVERY SLOT BUT THE BASIC ATTACK (ruling Q1), as `ECataclysmAbilitySlot` lists them.
	static constexpr ECataclysmAbilitySlot Slots[] = {
		ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
		ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement};
	for (const ECataclysmAbilitySlot Slot : Slots)
	{
		Ready += IsReadyToUse(Slot) ? 1 : 0;
	}
	return Ready;
}

bool UCataclysmAbilitySystemComponent::WaitsOutItsOwnSwing(const FGameplayAbilitySpecHandle Pressing) const
{
	// THE INSTANCE WHEN THERE IS ONE, as `PressOfASkillTrapSlot` finds it, so a worn row setting a cooldown is read.
	const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Pressing);
	if (!Spec || !Spec->Ability)
	{
		return false;
	}
	const UCataclysmGameplayAbility* Ability = Cast<UCataclysmGameplayAbility>(Spec->GetPrimaryInstance());
	Ability = Ability ? Ability : Cast<UCataclysmGameplayAbility>(Spec->Ability);
	return Ability && Ability->GetDesignedSlot() != ECataclysmAbilitySlot::BasicAttack
		&& Ability->GetBaseCooldown() <= 0.0f;
}

void UCataclysmAbilitySystemComponent::CancelTheSwingInUse()
{
	const UWorld* World = GetWorld();
	bool bCutASwingShort = false;
	for (const TPair<FGameplayAbilitySpecHandle, float>& Swing : SwingsInUse)
	{
		bCutASwingShort = bCutASwingShort || (World && World->GetTimeSeconds() < Swing.Value);
	}
	SwingsInUse.Reset();

	// EVERY SKILL WHOSE BLOW STILL WAITS FOR ITS SWING IS CANCELLED, and a cancelled end clears the blow's timer
	// (`UCataclysmSkillTemplate::EndAbility`), so the blow never lands. Collected first: cancelling an ability may
	// change the list being walked. A use whose whole run blocks is never cancelled here (J1).
	TArray<FGameplayAbilitySpecHandle> Waiting;
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Skill && Skill->IsActive() && Skill->IsWaitingForTheSwingToConnect() && !WholeRunsInUse.Contains(Spec.Handle))
		{
			Waiting.Add(Spec.Handle);
		}
	}
	for (const FGameplayAbilitySpecHandle& Handle : Waiting)
	{
		CancelAbilityHandle(Handle);
		bCutASwingShort = true;
	}

	// AND THE BODY TURNS WITH THE WALK AGAIN (2026-12-22): it faced the aim of the swing that ends here. AND THE SWING'S CLIP
	// STOPS, the coordinating session's answer J3 of 2026-12-12: "stop that swing's attack clip as well, so the body does not
	// keep swinging while it moves". HERE FOR A SWING WHOSE BLOW HAS LANDED ALREADY; the end of a use whose blow still waited
	// has done it (`UCataclysmSkillTemplate::EndAbility`, 2026-12-23).
	if (ACataclysmPlayerCharacter* Swinger = Cast<ACataclysmPlayerCharacter>(GetAvatarActor()))
	{
		if (bCutASwingShort)
		{
			Swinger->BreakOffTheSwing();
		}
		else
		{
			Swinger->StopFacingTheAim();
		}
	}
}

void UCataclysmAbilitySystemComponent::SaveTheLatestPress(const FGameplayAbilitySpecHandle& Handle)
{
	ForgetTheSavedPress();
	SavedPress = Handle;
}

void UCataclysmAbilitySystemComponent::ForgetTheSavedPress()
{
	SavedPress = FGameplayAbilitySpecHandle();
	SavedPlacing.Reset();
}

bool UCataclysmAbilitySystemComponent::KeptForTheLanding(const FGameplayTag& SlotTag, const FVector* AimAt)
{
	if (!UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()))
	{
		return false;
	}
	ForgetTheSavedPress();
	UCataclysmMovementSkill::ForgetItsOwnKeyInTheAir(GetAvatarActor());
	SavedPlacing = FSavedPlacing{SlotTag, AimAt ? TOptional<FVector>(*AimAt) : TOptional<FVector>()};
	return true;
}

void UCataclysmAbilitySystemComponent::PlaceWhatWasKeptForTheLanding()
{
	if (!SavedPlacing.IsSet() || UCataclysmMovementSkill::IsInTheAir(GetAvatarActor()))
	{
		return;
	}
	const FSavedPlacing Kept = *SavedPlacing;
	ForgetTheSavedPress();
	// THE PRESS WAS COUNTED AS ANSWERED WHEN IT WAS MADE, so that a held key kept it once. It is made again here, and the key's record left
	// as it was: a key that came up in the air may be pressed again at once.
	const TSet<ECataclysmAbilitySlot> TrapsDown = SkillTrapSlotsHeldDown;
	const TSet<ECataclysmAbilitySlot> GadgetsDown = SkillGadgetSlotsHeldDown;
	SkillTrapSlotsHeldDown.Reset();
	SkillGadgetSlotsHeldDown.Reset();
	const FVector* const AimAt = Kept.AimAt.GetPtrOrNull();
	if (!PressOfASkillTrapSlot(Kept.Slot, AimAt))
	{
		PressOfASkillGadgetSlot(Kept.Slot, AimAt);
	}
	SkillTrapSlotsHeldDown = TrapsDown;
	SkillGadgetSlotsHeldDown = GadgetsDown;
}

bool UCataclysmAbilitySystemComponent::SavedPressIsInsideItsChargeDelay() const
{
	const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(SavedPress);
	const UCataclysmGameplayAbility* Ability = Spec
		? Cast<UCataclysmGameplayAbility>(Spec->GetPrimaryInstance() ? Spec->GetPrimaryInstance() : Spec->Ability.Get())
		: nullptr;
	return Ability && SkillChargeDelaySecondsLeft(Ability->Slot) > 0.0f;
}

void UCataclysmAbilitySystemComponent::RefreshLiveMaximumHealth()
{
	const FName Stat(TEXT("max_health"));
	const FGameplayAttribute MaxHealth =
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!StatInputs.Contains(Stat) || !HasAttributeSetForAttribute(MaxHealth))
	{
		return;
	}

	// THE WHOLE LINE WITH THE STATE NOW, which the fold could not do, and the
	// converted mana on top, which the stat line does not know about.
	const float Live =
		StatForSkill(Stat, FGameplayTagContainer(), GetNumericAttributeBase(MaxHealth))
		+ ConvertedManaToHealth;

	// ONLY A CHANGE IS WRITTEN, so a step that finds nothing new sends nothing.
	if (!FMath::IsNearlyEqual(Live, GetNumericAttributeBase(MaxHealth), 0.001f))
	{
		SetNumericAttributeBase(MaxHealth, Live);
	}
}

bool UCataclysmAbilitySystemComponent::MaximumHealthMovesWithState() const
{
	const FCataclysmStatInputs* Line = StatInputs.Find(FName(TEXT("max_health")));
	if (!Line)
	{
		return false;
	}

	for (const FCataclysmStatModifier& Modifier : Line->Modifiers)
	{
		if (Modifier.Scale != ECataclysmStatScale::Fixed
			|| Modifier.Condition != ECataclysmStatCondition::Always
			// OR A SECOND CONDITION, which moves the line as the first does. #1833.
			|| Modifier.Condition2 != ECataclysmStatCondition::Always)
		{
			return true;
		}
	}
	return false;
}

float UCataclysmAbilitySystemComponent::SecondsOutOfCombat() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return -1.0f;
	}

	const float Now = World->GetTimeSeconds();
	if (LastCombatEventAtSeconds >= 0.0f)
	{
		// FROM THE MOMENT THE LAST COMBAT LAPSED, not from its last hit.
		const float SinceLapse =
			Now - LastCombatEventAtSeconds - CombatLapseSeconds;
		return SinceLapse > 0.0f ? SinceLapse : -1.0f;
	}

	// NO COMBAT SINCE A REVIVAL, OR SINCE THE CHARACTER SPAWNED. Out of combat
	// for as long as it has existed, judged under the owner's delegation on
	// 2026-09-23. No avatar is no character to read.
	if (RevivedAtSeconds >= 0.0f)
	{
		return FMath::Max(0.0f, Now - RevivedAtSeconds);
	}

	const AActor* Avatar = GetAvatarActor_Direct();
	return Avatar ? FMath::Max(0.0f, Avatar->GetGameTimeSinceCreation()) : -1.0f;
}

void UCataclysmAbilitySystemComponent::NoteClassResourceFull()
{
	if (const UWorld* World = GetWorld())
	{
		LastClassResourceFullAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("resource_full")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceClassResourceFull() const
{
	const UWorld* World = GetWorld();
	if (!World || LastClassResourceFullAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(
		0.0f, World->GetTimeSeconds() - LastClassResourceFullAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteClassResourceEmptied()
{
	if (const UWorld* World = GetWorld())
	{
		LastClassResourceEmptyAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("resource_empty")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceClassResourceEmptied() const
{
	const UWorld* World = GetWorld();
	if (!World || LastClassResourceEmptyAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(
		0.0f, World->GetTimeSeconds() - LastClassResourceEmptyAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteStruckABoss()
{
	if (const UWorld* World = GetWorld())
	{
		LastStruckABossAtSeconds = World->GetTimeSeconds();
	}

	// AND THE ACTION EVENT FIRES, WHICH IS NOT OPTIONAL. `action_events()` in
	// `tools/generate_datatables.py` builds the vocabulary an action row may
	// name from every condition called `seconds_after_<event>`, so adding the
	// clock added `striking_a_boss` to that vocabulary whether or not anything
	// raised it. A row naming an event nothing raises grants nothing and says
	// so nowhere, which is the silent failure that file warns about elsewhere.
	ActOnEvent(FName(TEXT("striking_a_boss")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceStruckABoss() const
{
	const UWorld* World = GetWorld();
	if (!World || LastStruckABossAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastStruckABossAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteOwnKill(float GraceSeconds)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK, NO STAMP, as every other clock on this component does.
		return;
	}

	const float Now = World->GetTimeSeconds();
	LastOwnKillAtSeconds = Now;

	// THE HOLD NEVER SHORTENS: see the header. A grace of nothing still holds until now, which is "decays from now".
	KillDecayHeldUntilSeconds = FMath::Max(KillDecayHeldUntilSeconds, Now + FMath::Max(0.0f, GraceSeconds));
}

float UCataclysmAbilitySystemComponent::SecondsSinceOwnKill() const
{
	const UWorld* World = GetWorld();
	if (!World || LastOwnKillAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastOwnKillAtSeconds);
}

bool UCataclysmAbilitySystemComponent::KillDecayIsHeld() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		// NO CLOCK MEANS NO DECAY, the reading `OutOfContactFor` takes and for its reason: a character whose world is
		// gone would otherwise be judged out of every grace for ever.
		return true;
	}

	return KillDecayHeldUntilSeconds >= 0.0f && World->GetTimeSeconds() < KillDecayHeldUntilSeconds;
}

void UCataclysmAbilitySystemComponent::NoteNearKillBy(const UAbilitySystemComponent* Killer)
{
	const UWorld* World = GetWorld();
	if (!World || !Killer)
	{
		return;
	}
	NearKillBy.Add(Killer, World->GetTimeSeconds());
}

float UCataclysmAbilitySystemComponent::SecondsSinceNearKillBy(const UAbilitySystemComponent* Killer) const
{
	const UWorld* World = GetWorld();
	const float* At = Killer ? NearKillBy.Find(Killer) : nullptr;
	if (!World || !At || *At < 0.0f)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, World->GetTimeSeconds() - *At);
}

void UCataclysmAbilitySystemComponent::NoteStruckByMovementSkillOf(const UAbilitySystemComponent* Striker)
{
	const UWorld* World = GetWorld();
	if (!World || !Striker)
	{
		return;
	}
	StruckByMovementSkillOf.Add(Striker, World->GetTimeSeconds());
}

float UCataclysmAbilitySystemComponent::SecondsSinceStruckByMovementSkillOf(const UAbilitySystemComponent* Striker) const
{
	const UWorld* World = GetWorld();
	const float* At = Striker ? StruckByMovementSkillOf.Find(Striker) : nullptr;
	if (!World || !At || *At < 0.0f)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, World->GetTimeSeconds() - *At);
}

void UCataclysmAbilitySystemComponent::NoteWornEnemyModifier(int32 Place, float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Place < 1 || Seconds <= 0.0f)
	{
		return;
	}
	WornEnemyModifierUntil.Add(Place, World->GetTimeSeconds() + Seconds);
}

float UCataclysmAbilitySystemComponent::WornEnemyModifierSecondsLeft(int32 Place) const
{
	const UWorld* World = GetWorld();
	const float* Until = WornEnemyModifierUntil.Find(Place);
	return World && Until ? FMath::Max(0.0f, *Until - World->GetTimeSeconds()) : 0.0f;
}

TArray<int32> UCataclysmAbilitySystemComponent::WornEnemyModifierPlacesNow() const
{
	TArray<int32> Places;
	for (const TPair<int32, float>& Worn : WornEnemyModifierUntil)
	{
		if (Worn.Key >= 1 && WornEnemyModifierSecondsLeft(Worn.Key) > 0.0f)
		{
			Places.Add(Worn.Key);
		}
	}
	return Places;
}

void UCataclysmAbilitySystemComponent::NoteLentModifier(FName Row, float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Row.IsNone() || Seconds <= 0.0f)
	{
		return;
	}
	LentModifierUntil.Add(Row, World->GetTimeSeconds() + Seconds);
}

float UCataclysmAbilitySystemComponent::LentModifierSecondsLeft(FName Row) const
{
	const UWorld* World = GetWorld();
	const float* Until = LentModifierUntil.Find(Row);
	return World && Until ? FMath::Max(0.0f, *Until - World->GetTimeSeconds()) : 0.0f;
}

bool UCataclysmAbilitySystemComponent::HoldsAnyRowWearing() const
{
	for (const TPair<FName, FCataclysmStatInputs>& Line : StatInputs)
	{
		for (const FCataclysmStatModifier& Row : Line.Value.Modifiers)
		{
			if (Row.Condition == ECataclysmStatCondition::WearingEnemyModifier
				|| Row.Condition2 == ECataclysmStatCondition::WearingEnemyModifier)
			{
				return true;
			}
		}
	}
	return false;
}

bool UCataclysmAbilitySystemComponent::HoldsARowWearing(int32 Place) const
{
	for (const TPair<FName, FCataclysmStatInputs>& Line : StatInputs)
	{
		for (const FCataclysmStatModifier& Row : Line.Value.Modifiers)
		{
			if ((Row.Condition == ECataclysmStatCondition::WearingEnemyModifier
				 && FMath::RoundToInt(Row.ConditionValue) == Place)
				|| (Row.Condition2 == ECataclysmStatCondition::WearingEnemyModifier
					&& FMath::RoundToInt(Row.ConditionValue2) == Place))
			{
				return true;
			}
		}
	}
	return false;
}

void UCataclysmAbilitySystemComponent::NoteBossTickPaid()
{
	if (const UWorld* World = GetWorld())
	{
		BossTickPaidAtSeconds = World->GetTimeSeconds();
	}
}

float UCataclysmAbilitySystemComponent::SecondsSinceBossTickPaid() const
{
	const UWorld* World = GetWorld();
	return World && BossTickPaidAtSeconds >= 0.0f ? World->GetTimeSeconds() - BossTickPaidAtSeconds : -1.0f;
}

int32 UCataclysmAbilitySystemComponent::CountBossHit(const AActor* Boss)
{
	if (!Boss)
	{
		return 0;
	}
	return ++BossHitsCounted.FindOrAdd(Boss);
}

bool UCataclysmAbilitySystemComponent::HoldsNextHitCritical() const
{
	const UWorld* World = GetWorld();
	return World && NextHitCriticalCharges > 0 && NextHitCriticalUntilSeconds >= 0.0f
		&& World->GetTimeSeconds() <= NextHitCriticalUntilSeconds;
}

float UCataclysmAbilitySystemComponent::KillChainSecondsHeld() const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(FName(UCataclysmFervour::KillChainSecondsStat));
	return Inputs ? FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers,
		FGameplayTagContainer(), FCataclysmStatConditions()).Final) : 0.0f;
}

void UCataclysmAbilitySystemComponent::NoteFervourOverflow(float Overflow, float WindowSeconds)
{
	const UWorld* World = GetWorld();
	const int32 Whole = FMath::FloorToInt(Overflow + 1.0e-4f);
	if (!World || Whole <= 0 || WindowSeconds <= 0.0f)
	{
		return;
	}
	// A WINDOW THAT HAS RUN OUT HOLDS NONE, so the count starts again rather than adding to stacks already gone.
	if (FervourOverflowStacksHeld() == 0)
	{
		FervourOverflowStacks = 0;
	}
	FervourOverflowStacks += Whole;
	FervourOverflowUntilSeconds = World->GetTimeSeconds() + WindowSeconds;
}

int32 UCataclysmAbilitySystemComponent::FervourOverflowStacksHeld() const
{
	const UWorld* World = GetWorld();
	return World && FervourOverflowStacks > 0 && World->GetTimeSeconds() <= FervourOverflowUntilSeconds
		? FervourOverflowStacks
		: 0;
}

void UCataclysmAbilitySystemComponent::NotePoisonBeganBy(const AActor* Applier)
{
	const UWorld* World = GetWorld();
	if (!World || !Applier)
	{
		return;
	}
	PoisonedByFrom.Add(Applier, World->GetTimeSeconds());
}

float UCataclysmAbilitySystemComponent::SecondsPoisonedBy(const AActor* Applier) const
{
	const UWorld* World = GetWorld();
	const float* From = Applier ? PoisonedByFrom.Find(Applier) : nullptr;
	// NOT CARRYING IT NOW IS NOT POISONED, whatever the record says: the record is restarted only when a Poison is next
	// laid, so between a break and that it still holds the old time.
	if (!World || !From || !UCataclysmDebuffs::CarriesPoisonLaidBy(GetAvatarActor(), Applier))
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, World->GetTimeSeconds() - *From);
}

float UCataclysmAbilitySystemComponent::SecondsPoisonedByAsker(const UAbilitySystemComponent* Asker,
																 const AActor* Carrier)
{
	const UCataclysmAbilitySystemComponent* Carried =
		Cast<const UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Carrier));
	const AActor* Applier = Asker ? Asker->GetAvatarActor() : nullptr;
	return Carried && Applier ? Carried->SecondsPoisonedBy(Applier) : -1.0f;
}

float UCataclysmAbilitySystemComponent::WidestReachOfCondition(ECataclysmStatCondition Condition) const
{
	float Widest = 0.0f;
	for (const TPair<FName, FCataclysmStatInputs>& Line : StatInputs)
	{
		for (const FCataclysmStatModifier& Row : Line.Value.Modifiers)
		{
			if (Row.Condition == Condition || Row.Condition2 == Condition)
			{
				Widest = FMath::Max(Widest, Row.ReachMetres);
			}
		}
	}
	return Widest;
}

float UCataclysmAbilitySystemComponent::TakePendingOverkillExplosionRadiusCm()
{
	// DEFINED HERE AND NOT IN THE HEADER, which does not include `CataclysmSkillEffects.h` for the old radius.
	if (PoolActionDepth > 0 || PendingOverkillExplosionRadiusCm <= 0.0f)
	{
		return UCataclysmSkillEffects::OverkillExplosionRadiusCm;
	}
	const float Was = PendingOverkillExplosionRadiusCm;
	PendingOverkillExplosionRadiusCm = 0.0f;
	return Was;
}

void UCataclysmAbilitySystemComponent::NoteFrenzyDrained(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}
	// ONE EVENT FOR EACH 10 TAKEN, counted across steps, with the allowance `NoteFervourDecayed` gives. The War trees'
	// engine slice E2 (2026-11-27). THE NAME WRITTEN OUT, as every raise spells its event.
	FrenzyDrainedTowardAnEvent += Amount;
	while (FrenzyDrainedTowardAnEvent >= FrenzyDrainedPerEvent - KINDA_SMALL_NUMBER)
	{
		FrenzyDrainedTowardAnEvent = FMath::Max(0.0f, FrenzyDrainedTowardAnEvent - FrenzyDrainedPerEvent);
		ActOnEvent(FName(TEXT("frenzy_drained")), nullptr, FrenzyDrainedPerEvent);
	}
}

void UCataclysmAbilitySystemComponent::NoteFervourDecayed(float Amount)
{
	const UWorld* World = GetWorld();
	if (!World || Amount <= 0.0f)
	{
		return;
	}
	// ONE EVENT FOR EACH 5 TAKEN, counted across the steps that took them: Unquiet Souls and Grave Patience, issue
	// #2951. The small allowance keeps four steps of 1.25 from summing to just under 5.
	FervourDecayedTowardAnEvent += Amount;
	while (FervourDecayedTowardAnEvent >= FervourDecayedPerEvent - KINDA_SMALL_NUMBER)
	{
		FervourDecayedTowardAnEvent = FMath::Max(0.0f, FervourDecayedTowardAnEvent - FervourDecayedPerEvent);
		// THE NAME WRITTEN OUT, as every raise spells its event: `tools/tests/test_pool_action_names_match_the_engine.py`
		// reads the calls as text. `FervourDecayedEvent` holds the same name for the tests.
		ActOnEvent(FName(TEXT("fervour_decayed")), nullptr, FervourDecayedPerEvent);
	}
}

FString UCataclysmAbilitySystemComponent::NodeOfRowName(const FString& RowName)
{
	// THE PASSIVE TREE ADDS `_From<N>` FOR A ROW FROM N POINTS AND `_Row<N>` FOR A SECOND ACTION ROW OF ONE NODE
	// (`UCataclysmPassiveTree`); each is cut where it begins. A name with neither is the node's own.
	FString Node = RowName;
	for (const TCHAR* Suffix : {TEXT("_Row"), TEXT("_From")})
	{
		const int32 At = Node.Find(Suffix, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (At != INDEX_NONE)
		{
			const FString Digits = Node.Mid(At + FCString::Strlen(Suffix));
			if (!Digits.IsEmpty() && Digits.IsNumeric())
			{
				Node.LeftInline(At);
			}
		}
	}
	return Node;
}

void UCataclysmAbilitySystemComponent::RemoveOwnStacksOf(const FString& Node)
{
	if (Node.IsEmpty())
	{
		return;
	}
	const auto Belongs = [&Node](const FName& Key)
	{
		const FString Text = Key.ToString();
		return Text.StartsWith(Node + TEXT(":")) || Text.StartsWith(Node + TEXT("_From"))
			|| Text.StartsWith(Node + TEXT("_Row"));
	};
	for (auto It = OwnStacks.CreateIterator(); It; ++It)
	{
		if (Belongs(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = OwnStacksLastingAlone.CreateIterator(); It; ++It)
	{
		if (Belongs(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

void UCataclysmAbilitySystemComponent::NoteWhatTheRowsAsk()
{
	bSomeRowAsksMaximumHealthFromOtherSources = false;
	bSomeRowAsksEvasionBeforeRemoval = false;
	bSomeRowAsksTrapKindsActive = false;
	bSomeRowAsksEnergyShieldBeforeRemoval = false;

	const FCataclysmStatInputs* Owed = StatInputs.Find(FName(UCataclysmHealthDebt::OwedCountsAsMissingStat));
	bHealthOwedCountsAsMissing = Owed
		&& UCataclysmStatPipeline::Evaluate(Owed->Base, Owed->Modifiers, FGameplayTagContainer(),
											FCataclysmStatConditions()).Final > 0.0f;

	for (const TPair<FName, FCataclysmStatInputs>& Line : StatInputs)
	{
		for (const FCataclysmStatModifier& Row : Line.Value.Modifiers)
		{
			bSomeRowAsksMaximumHealthFromOtherSources |=
				Row.Scale == ECataclysmStatScale::PerPointOfMaximumHealthFromOtherSources;
			bSomeRowAsksEvasionBeforeRemoval |= Row.Scale == ECataclysmStatScale::PerPercentOfEvasionBeforeRemoval;
			bSomeRowAsksTrapKindsActive |= Row.Scale == ECataclysmStatScale::PerTrapKindActive;
			bSomeRowAsksEnergyShieldBeforeRemoval |=
				Row.Scale == ECataclysmStatScale::PerPointOfEnergyShieldBeforeRemoval;
		}
	}
}

void UCataclysmAbilitySystemComponent::NoteLifeLeechPromised(const FCataclysmLeechPayment& Payment)
{
	// THE NAME WRITTEN OUT, as every raise spells its event. The War trees' slice E1 (2026-11-27).
	if (Payment.Pool == ECataclysmLeechPool::Health && Payment.Remaining > 0.0f)
	{
		ActOnEvent(FName(TEXT("life_leeched")), nullptr, Payment.Remaining);
	}
}

bool UCataclysmAbilitySystemComponent::IsClassResourceFull() const
{
	// THE FULL-BAR JUDGEMENT `ClassResourceAtMaximum` MAKES: against the maximum less what an army reserves, which is
	// what every gain stops at. The War trees' slice E1 (2026-11-27).
	const UCataclysmClassResourceAttributeSet* Resource = GetSet<UCataclysmClassResourceAttributeSet>();
	if (!Resource)
	{
		return false;
	}
	const float Ceiling = Resource->MaximumClassResourceAsked();
	return Ceiling > 0.0f
		&& GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute())
			>= Ceiling - KINDA_SMALL_NUMBER;
}

// DEFINED WITH THE OTHER CHANCE ROLLS BELOW; declared here for Unspent's roll in `NoteFervourSpent`.
static bool ChancePercentComesUp(float ChancePercent, const AActor* HitOf);

void UCataclysmAbilitySystemComponent::NoteFervourSpent(float Amount, const FGameplayTagContainer* SpendingTags,
														 bool bTakenFromThePool)
{
	if (Amount <= 0.0f)
	{
		return;
	}
	// THE STAMP FIRST, then the event, as `NoteHealthCostPaid` does: a row on the event under the clock would read
	// nought and always hold, which the generator refuses.
	if (const UWorld* World = GetWorld())
	{
		LastFervourSpentAtSeconds = World->GetTimeSeconds();
		// AND THE AMOUNT, FOR HOT DEPLOY'S "Fervour spent in the last 5 seconds" (the War trees' window 2).
		const float SpentAt = LastFervourSpentAtSeconds;
		RecentFervourSpent.RemoveAll([SpentAt](const TPair<float, float>& Spent) { return SpentAt - Spent.Key > 5.0f; });
		RecentFervourSpent.Emplace(SpentAt, Amount);

		// CINDERS KEPT: a share of every spend TAKEN FROM THE POOL comes back later. Not of
		// Bound Offering's share of a reserve, which is only counted as spent: nothing was taken, so there is nothing
		// to return, and returning it would make every summon a source of Fervour, which no node says. Ruled by the
		// coordinating session on 2026-11-25. Asked with the spending skill's tags, as a stat about a skill's use is.
		const FGameplayTagContainer& Tags = SpendingTags ? *SpendingTags : FGameplayTagContainer::EmptyContainer;
		// UNSPENT FIRST: a chance to regain the whole spend at once, of Fervour taken from the pool only, through
		// `RaisePool` as Cinders Kept's return is (a gain, the Death trees' slice C4b1), and not multiplied by
		// generation, as that return is not. A regained spend cost nothing, so Cinders Kept returns nothing of it.
		const float RegainChance =
			bTakenFromThePool ? StatForSkill(FName(FervourSpentRegainedChancePercentStat), Tags, 0.0f) : 0.0f;
		const bool bRegained = RegainChance > 0.0f && ChancePercentComesUp(RegainChance, nullptr);
		if (bRegained)
		{
			UCataclysmFervour::RaisePool(this, Amount);
		}
		const float Returned = bTakenFromThePool && !bRegained
			? StatForSkill(FName(FervourSpentReturnedPercentStat), Tags, 0.0f) : 0.0f;
		if (Returned > 0.0f)
		{
			FervourToReturn.Emplace(World->GetTimeSeconds() + FervourReturnedAfterSeconds,
									Amount * Returned / 100.0f);
		}
		// SPENT SOULS RISE: a husk for each whole 10 taken from the pool in this spend, the remainder dropped (the Soul
		// Collector tree's slice 8b). After the pool has paid, so a husk's reserve finds the room the spend made.
		const float HusksPerTen =
			bTakenFromThePool ? StatForSkill(FName(HusksPerTenFervourSpentStat), Tags, 0.0f) : 0.0f;
		const int32 Husks = HusksPerTen > 0.0f
			? FMath::FloorToInt(Amount / 10.0f + KINDA_SMALL_NUMBER) * FMath::Max(1, FMath::RoundToInt(HusksPerTen))
			: 0;
		if (Husks > 0)
		{
			RaiseSpentSoulsHusks(Husks);
		}
	}
	ActOnEvent(FName(TEXT("fervour_spent")), SpendingTags, Amount);
}

int32 UCataclysmAbilitySystemComponent::RaiseSpentSoulsHusks(int32 Count)
{
	AActor* Player = GetAvatarActor();
	UWorld* World = GetWorld();
	if (!IsValid(Player) || !World || Count <= 0)
	{
		return 0;
	}
	const FVector From = Player->GetActorLocation();
	const float OutCm = 150.0f;
	const float FirstDegrees = FMath::FRandRange(0.0f, 360.0f);
	FCollisionQueryParams Ignoring(SCENE_QUERY_STAT(SpentSoulsRise), /*bTraceComplex=*/false, Player);
	// WALLS ONLY. The node says "Every 10 Fervour you spend creates a Risen minion." and names no creature in the way.
	// Until 2026-12-23 every character on the line stopped it too, with its capsule and with its arms.
	FCollisionResponseParams PastCharacters;
	PastCharacters.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	int32 Rose = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Radians = FMath::DegreesToRadians(FirstDegrees + 360.0f * static_cast<float>(Index) / Count);
		FVector Where = From + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * OutCm;
		// SHORT OF THE FIRST WALL ON THE WAY, half a metre back from it, so no husk rises inside one.
		FHitResult Wall;
		if (World->LineTraceSingleByChannel(Wall, From, Where, ECC_WorldStatic, Ignoring, PastCharacters))
		{
			Where = From + (Wall.Location - From).GetSafeNormal2D() * FMath::Max(0.0f, Wall.Distance - 50.0f);
		}
		if (UCataclysmDetonation::RaiseHuskAt(Player, Where, SpentSoulsRiseHuskSeconds))
		{
			++Rose;
		}
	}
	UE_LOG(LogCataclysm, Display, TEXT("SPENT SOULS RISE: %d of %d husks rose for %s."), Rose, Count,
		   *GetNameSafe(Player));
	return Rose;
}

const TCHAR* UCataclysmAbilitySystemComponent::FervourSpentReturnedPercentStat = TEXT("fervour_spent_returned_percent");
const TCHAR* UCataclysmAbilitySystemComponent::FervourSpentRegainedChancePercentStat =
	TEXT("fervour_spent_regained_chance_percent");
const TCHAR* UCataclysmAbilitySystemComponent::HusksPerTenFervourSpentStat = TEXT("husks_per_ten_fervour_spent");
const TCHAR* UCataclysmAbilitySystemComponent::WearModifiersAboveFervourPointsStat =
	TEXT("wear_modifiers_above_fervour_points");

bool UCataclysmAbilitySystemComponent::HoldsTheFervourToWearModifiers() const
{
	const float Above = StatForSkill(FName(WearModifiersAboveFervourPointsStat), FGameplayTagContainer(), 0.0f);
	return Above <= 0.0f || UCataclysmStatPipeline::FervourHeldCounted(CurrentConditions()) > Above;
}
const TCHAR* UCataclysmAbilitySystemComponent::FervourThresholdReductionPercentStat =
	TEXT("fervour_threshold_reduction_percent");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownsRecoverFasterPercentStat =
	TEXT("cooldowns_recover_faster_percent");
const TCHAR* UCataclysmAbilitySystemComponent::ReservedFervourCountsAsHeldPercentStat =
	TEXT("reserved_fervour_counts_as_held_percent");

float UCataclysmAbilitySystemComponent::ReservedFervourCountedAsHeld(float Reserved) const
{
	// AT MOST THE WHOLE RESERVE: the reserve counts as held once (the Soul Collector tree's slice 5, 2026-12-20).
	const float Percent = FMath::Min(StatWithNoReading(FName(ReservedFervourCountsAsHeldPercentStat)), 100.0f);
	return Reserved > 0.0f && Percent > 0.0f ? Reserved * Percent / 100.0f : 0.0f;
}

const TCHAR* UCataclysmAbilitySystemComponent::FervourCountsTwiceStat = TEXT("fervour_held_counts_twice_up_to");

float UCataclysmAbilitySystemComponent::FervourCountedAsHeld() const
{
	return GetSet<UCataclysmClassResourceAttributeSet>()
		? FMath::Max(0.0f, UCataclysmStatPipeline::FervourHeldCounted(CurrentConditions()))
		: 0.0f;
}

const TCHAR* UCataclysmAbilitySystemComponent::AttributesAtFullFervourStat = TEXT("attributes_at_full_fervour");

bool UCataclysmAbilitySystemComponent::FervourBarIsFull() const
{
	using FResource = UCataclysmClassResourceAttributeSet;
	if (!HasAttributeSetForAttribute(FResource::GetClassResourceAttribute()))
	{
		return false;
	}
	const float Held = GetNumericAttribute(FResource::GetClassResourceAttribute());
	const float Maximum = GetNumericAttribute(FResource::GetMaxClassResourceAttribute());
	const float Reserved = FMath::Max(0.0f, UCataclysmCommand::ReservedFervourOf(GetAvatarActor()));
	const float Fillable = Maximum - Reserved;
	return Maximum > 0.0f && Fillable > 0.0f && Held >= Fillable;
}

float UCataclysmAbilitySystemComponent::StatWithNoReading(FName Stat) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	return Inputs
		? UCataclysmStatPipeline::Evaluate(Inputs->Base, Inputs->Modifiers, FGameplayTagContainer(),
										   FCataclysmStatConditions()).Final
		: 0.0f;
}

int32 UCataclysmAbilitySystemComponent::FervourThresholdsReachedFor(float Held, int32 PointsSpent) const
{
	const UWorld* World = GetWorld();
	if (Held < 0.0f || PointsSpent < 0 || !World)
	{
		return -1;
	}
	// GENEROUS COUNT'S SHARE OFF EVERY FIGURE, "10% less Fervour per point", held from none to the whole figure. The
	// Soul Collector tree's slice 4 (2026-12-20); a flat amount before it.
	const float Share =
		FMath::Clamp(StatWithNoReading(FName(FervourThresholdReductionPercentStat)), 0.0f, 100.0f) / 100.0f;
	int32 Reached = 0;
	for (int32 Index = 0; Index < CataclysmFervourThresholds::Count(); ++Index)
	{
		if (PointsSpent < CataclysmFervourThresholds::OpensAtPoints(Index))
		{
			continue;
		}
		if (Held >= CataclysmFervourThresholds::Figure(Index) * (1.0f - Share))
		{
			Reached |= 1 << Index;
		}
	}
	return Reached;
}

int32 UCataclysmAbilitySystemComponent::RaiseFervourThresholdsReached()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	// WHAT IS REACHED NOW, EXACTLY AS EVERY ROW READS IT: the conditions' own answer, opened by points spent and reached
	// by the Fervour counted as held. A lookup with no answer counts as none reached.
	const int32 Reached = FMath::Max(0, CurrentConditions().FervourThresholdsReached);
	const int32 Before = FervourThresholdsReachedAtLastStep;
	FervourThresholdsReachedAtLastStep = Reached;
	if (Before < 0)
	{
		return 0;
	}
	if (FervourThresholdRaisedAtSeconds.Num() < CataclysmFervourThresholds::Count())
	{
		FervourThresholdRaisedAtSeconds.Init(-1.0f, CataclysmFervourThresholds::Count());
	}
	const float Now = World->GetTimeSeconds();
	int32 Raised = 0;
	for (int32 Index = 0; Index < CataclysmFervourThresholds::Count(); ++Index)
	{
		const int32 Bit = 1 << Index;
		const bool bRoseToIt = (Reached & Bit) && !(Before & Bit);
		const float Last = FervourThresholdRaisedAtSeconds[Index];
		if (!bRoseToIt || (Last >= 0.0f && Now - Last < FervourThresholdReachedEverySeconds))
		{
			continue;
		}
		FervourThresholdRaisedAtSeconds[Index] = Now;
		++Raised;
		// THE NAME WRITTEN OUT, as every raise spells its event. `FervourThresholdReachedEvent` holds the same name.
		ActOnEvent(FName(TEXT("fervour_threshold_reached")));
	}
	return Raised;
}

const TCHAR* UCataclysmAbilitySystemComponent::FervourThresholdSpiritWeaponPercentStat =
	TEXT("fervour_threshold_spirit_weapon_percent");

int32 UCataclysmAbilitySystemComponent::SendFervourThresholdSpirits()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	const int32 Count = CataclysmFervourThresholds::Count();
	if (FervourThresholdSpiritDueAtSeconds.Num() < Count)
	{
		FervourThresholdSpiritDueAtSeconds.Init(-1.0f, Count);
	}
	const float Percent =
		StatForSkill(FName(FervourThresholdSpiritWeaponPercentStat), FGameplayTagContainer(), 0.0f);
	// WITHOUT THE NODE EVERY CLOCK STANDS STILL, so taking Tolling Count later starts each from the beginning.
	const int32 Reached = Percent > 0.0f ? FMath::Max(0, CurrentConditions().FervourThresholdsReached) : 0;
	const float Now = World->GetTimeSeconds();
	AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	int32 Struck = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		float& Due = FervourThresholdSpiritDueAtSeconds[Index];
		if (!(Reached & (1 << Index)))
		{
			Due = -1.0f;
			continue;
		}
		if (Due < 0.0f)
		{
			Due = Now + FervourThresholdSpiritEverySeconds;
			continue;
		}
		if (Now < Due)
		{
			continue;
		}
		// ONE SPIRIT A THRESHOLD A STEP. The next is due a period after this one was, or a period from now when the steps
		// fell more than a period behind, so a long pause sends one spirit, not a backlog.
		Due += FervourThresholdSpiritEverySeconds;
		if (Due <= Now)
		{
			Due = Now + FervourThresholdSpiritEverySeconds;
		}
		if (!Self || UCataclysmSkillEffects::IsDead(Self))
		{
			continue;
		}
		// THE NEAREST LIVING ENEMY THAT NEAR: the sphere search answers nearest first, as `strike_nearest_near` reads it.
		AActor* Nearest = nullptr;
		for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Self, Self->GetActorLocation(),
																	 StrongestNearReachCm))
		{
			if (Near && !UCataclysmSkillEffects::IsDead(Near))
			{
				Nearest = Near;
				break;
			}
		}
		if (!Nearest)
		{
			continue;
		}
		FCataclysmHitDelivery Delivery;
		Delivery.DamageType = FName(TEXT("Death"));
		UCataclysmSkillEffects::ApplyHit(Self, Nearest, Percent, FGameplayTagContainer(), Delivery);
		++Struck;
	}
	if (Struck > 0)
	{
		UE_LOG(LogCataclysm, Verbose, TEXT("TOLLING COUNT: %d spirits struck the nearest enemy, each for %.0f%% of weapon damage."),
			   Struck, Percent);
	}
	return Struck;
}

const TCHAR* UCataclysmAbilitySystemComponent::UltimateCooldownStandsStillStat =
	TEXT("ultimate_cooldown_stands_still");
const TCHAR* UCataclysmAbilitySystemComponent::UltimateCooldownTakenOffPerSecondStat =
	TEXT("ultimate_cooldown_taken_off_per_second");

bool UCataclysmAbilitySystemComponent::IsAnUltimateRunning() const
{
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		const UCataclysmGameplayAbility* Ability = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
		Ability = Ability ? Ability : Cast<UCataclysmGameplayAbility>(Spec.Ability);
		if (Ability && Spec.IsActive() && Ability->GetDesignedSlot() == ECataclysmAbilitySlot::Ultimate)
		{
			return true;
		}
	}
	return false;
}

float UCataclysmAbilitySystemComponent::StepUltimateCooldown()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	const float Since = UltimateCooldownSteppedAtSeconds;
	UltimateCooldownSteppedAtSeconds = Now;
	const float Passed = Since < 0.0f ? 0.0f : Now - Since;
	if (Passed <= 0.0f || StatForSkill(FName(UltimateCooldownStandsStillStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return 0.0f;
	}

	// IT STANDS STILL: what ran since the last call is put back. NO MORE THAN HAS RUN, so a cooldown begun in between is not
	// made longer than it began.
	const FGameplayTagContainer Keys = CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Ultimate);
	bool bAnyRuns = false;
	for (const FActiveGameplayEffectHandle& Handle :
		 GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Keys)))
	{
		if (const FActiveGameplayEffect* Running = GetActiveGameplayEffect(Handle))
		{
			bAnyRuns = true;
			ModifyActiveEffectStartTime(Handle, FMath::Clamp(Now - Running->StartWorldTime, 0.0f, Passed));
		}
	}
	for (TPair<FName, TPair<float, FSkillCharges>>& Kept : CooldownsOffTheKeys)
	{
		if (Kept.Value.Value.bOfAnUltimate && Kept.Value.Key > Since)
		{
			bAnyRuns = true;
			Kept.Value.Key += Passed;
		}
	}

	// AND THE ENEMIES NEAR TAKE THEIR SECONDS OFF, once the Ultimate has ended.
	if (!bAnyRuns || IsAnUltimateRunning())
	{
		return 0.0f;
	}
	const float Taken =
		Passed * StatForSkill(FName(UltimateCooldownTakenOffPerSecondStat), FGameplayTagContainer(), 0.0f);
	if (Taken <= 0.0f)
	{
		return 0.0f;
	}
	ShortenRunningCooldowns(Keys, Taken, /*bShare=*/false);
	for (TPair<FName, TPair<float, FSkillCharges>>& Kept : CooldownsOffTheKeys)
	{
		Kept.Value.Key -= Kept.Value.Value.bOfAnUltimate ? Taken : 0.0f;
	}
	return Taken;
}

float UCataclysmAbilitySystemComponent::FervourThresholdStep(float StepSeconds)
{
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	if (HasAttributeSetForAttribute(Pool))
	{
		RaiseFervourThresholdsReached();
		SendFervourThresholdSpirits();
	}

	// THE FOURTH VOW'S RATE: each step, that share of the step's seconds off every running cooldown once more, through
	// the same reduction a row's `cooldown_reduce_all` makes, so a cooldown kept off the keys recovers too.
	const float Faster = StatForSkill(FName(CooldownsRecoverFasterPercentStat), FGameplayTagContainer(), 0.0f);
	if (Faster <= 0.0f || StepSeconds <= 0.0f)
	{
		return 0.0f;
	}
	FCataclysmPoolAction Recovery;
	Recovery.CooldownReduce = ECataclysmCooldownReset::All;
	Recovery.Percent = StepSeconds * Faster / 100.0f;
	ReduceCooldowns(Recovery);
	return Recovery.Percent;
}
const TCHAR* UCataclysmAbilitySystemComponent::PhylacteryStat =
	TEXT("revive_at_full_fervour_maximums_less_percent");

float UCataclysmAbilitySystemComponent::ReturnFervourDue()
{
	const UWorld* World = GetWorld();
	if (!World || FervourToReturn.IsEmpty())
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	float Due = 0.0f;
	FervourToReturn.RemoveAll([Now, &Due](const TPair<float, float>& Share)
	{
		if (Share.Key <= Now)
		{
			Due += Share.Value;
			return true;
		}
		return false;
	});
	const UCataclysmClassResourceAttributeSet* Resource = GetSet<UCataclysmClassResourceAttributeSet>();
	if (Due <= 0.0f || !Resource)
	{
		return 0.0f;
	}
	// HELD TO WHAT MAY BE HELD BY `RaisePool`: a share returning to a full bar is lost, as a gain to a full bar is, and
	// the whole GAIN TO `RaisePool`, NOT ONLY WHAT FITS, since window death3-w1's second pass (2026-11-25, as ruled):
	// `RaisePool` holds the pool to the full bar after reserves, and what did not fit is Overflow's.
	const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
	const float Before = GetNumericAttribute(Pool);
	if (Due <= 0.0f)
	{
		return 0.0f;
	}
	// A GAIN, THROUGH THE ONE HELPER EVERY GAIN TO THE POOL TAKES (the Death trees' slice C4b1, as ruled: Cinders Kept's
	// return is a gain).
	UCataclysmFervour::RaisePool(this, Due);
	return GetNumericAttribute(Pool) - Before;
}

float UCataclysmAbilitySystemComponent::FervourWaitingToReturn() const
{
	float Waiting = 0.0f;
	for (const TPair<float, float>& Share : FervourToReturn)
	{
		Waiting += Share.Value;
	}
	return Waiting;
}

float UCataclysmAbilitySystemComponent::SecondsSinceFervourSpent() const
{
	const UWorld* World = GetWorld();
	if (!World || LastFervourSpentAtSeconds < 0.0f)
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, World->GetTimeSeconds() - LastFervourSpentAtSeconds);
}

int32 UCataclysmAbilitySystemComponent::EnemiesInSiphon() const
{
	// THE ONES STILL IN THE WORLD AND ALIVE. A creature killed or removed between two steps is still in the record
	// until the next step clears it, and is no longer in anybody's Siphon.
	int32 Count = 0;
	for (const TPair<TWeakObjectPtr<AActor>, FSiphonMember>& Each : SiphonMemberRecord)
	{
		const AActor* Member = Each.Key.Get();
		Count += Member && !UCataclysmSkillEffects::IsDead(Member) ? 1 : 0;
	}
	return Count;
}

bool UCataclysmAbilitySystemComponent::HasInSiphon(const AActor* Target) const
{
	if (!Target || UCataclysmSkillEffects::IsDead(Target))
	{
		return false;
	}
	return SiphonMemberRecord.Contains(TWeakObjectPtr<AActor>(const_cast<AActor*>(Target)));
}

void UCataclysmAbilitySystemComponent::NoteSiphonDamageCut(float Percent, float UntilSeconds)
{
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	// THE LARGEST WHILE IT RUNS, THEN THE NEW ONE. Several Siphons do not stack, as several holders of Ground Down do
	// not (ruled 2026-09-24): the strongest holds, and the later end time is kept.
	if (SiphonDamageCutUntilSeconds < Now)
	{
		SiphonDamageCutPercent = 0.0f;
	}
	SiphonDamageCutPercent = FMath::Max(SiphonDamageCutPercent, FMath::Clamp(Percent, 0.0f, 100.0f));
	SiphonDamageCutUntilSeconds = FMath::Max(SiphonDamageCutUntilSeconds, UntilSeconds);
}

float UCataclysmAbilitySystemComponent::SiphonDamageCutPercentNow() const
{
	const UWorld* World = GetWorld();
	if (!World || SiphonDamageCutUntilSeconds < World->GetTimeSeconds())
	{
		return 0.0f;
	}
	return SiphonDamageCutPercent;
}

const TCHAR* UCataclysmAbilitySystemComponent::RendPercentStat =
	TEXT("third_melee_hit_armour_removed_percent");
const TCHAR* UCataclysmAbilitySystemComponent::RendSecondsStat =
	TEXT("third_melee_hit_armour_removed_seconds");

void UCataclysmAbilitySystemComponent::NoteLandedMeleeHitFrom(
	UCataclysmAbilitySystemComponent* Striker)
{
	if (!Striker || Striker == this)
	{
		return;
	}
	const float Percent =
		Striker->StatForSkill(FName(RendPercentStat), FGameplayTagContainer(), 0.0f);
	if (Percent <= 0.0f)
	{
		return;
	}

	int32& Count = LandedMeleeHitsFrom.FindOrAdd(Striker);
	++Count;
	if (Count < RendEveryHits)
	{
		return;
	}
	Count = 0;

	const float Seconds =
		Striker->StatForSkill(FName(RendSecondsStat), FGameplayTagContainer(), 0.0f);
	const UWorld* World = GetWorld();
	if (Seconds <= 0.0f || !World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const bool bRunning = Now < ArmourRemovedUntil;
	ArmourRemovedPercent = bRunning ? FMath::Max(ArmourRemovedPercent, Percent) : Percent;
	ArmourRemovedUntil = Now + Seconds;

	// AND THE STRIKER HAS THAT ARMOUR FOR THE SAME SECONDS: its share of the armour a blow would meet with nothing removed.
	// The owner, 2026-12-21.
	const UCataclysmCombatAttributeSet* Combat = GetSet<UCataclysmCombatAttributeSet>();
	const float Armour =
		StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(), Combat ? Combat->GetArmor() : 0.0f);
	Striker->TakeArmourFrom(this, Armour * FMath::Clamp(Percent, 0.0f, 100.0f) / 100.0f, Seconds);
}

void UCataclysmAbilitySystemComponent::TakeArmourFrom(const UAbilitySystemComponent* Enemy, float Amount, float Seconds)
{
	const UWorld* World = GetWorld();
	if (!Enemy || !World || Seconds <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	for (auto It = ArmourTakenFrom.CreateIterator(); It; ++It)
	{
		if (It.Value().UntilSeconds <= Now)
		{
			It.RemoveCurrent();
		}
	}
	FArmourTaken& Taken = ArmourTakenFrom.FindOrAdd(FObjectKey(Enemy));
	Taken.Amount = FMath::Max(0.0f, Amount);
	Taken.UntilSeconds = Now + Seconds;
}

float UCataclysmAbilitySystemComponent::ArmourTakenNow() const
{
	const UWorld* World = GetWorld();
	float Sum = 0.0f;
	for (const TPair<FObjectKey, FArmourTaken>& Taken : ArmourTakenFrom)
	{
		Sum += World && World->GetTimeSeconds() < Taken.Value.UntilSeconds ? Taken.Value.Amount : 0.0f;
	}
	return Sum;
}

float UCataclysmAbilitySystemComponent::ArmourTakenSecondsLeft() const
{
	const UWorld* World = GetWorld();
	float Left = 0.0f;
	for (const TPair<FObjectKey, FArmourTaken>& Taken : ArmourTakenFrom)
	{
		Left = FMath::Max(Left, World ? Taken.Value.UntilSeconds - World->GetTimeSeconds() : 0.0f);
	}
	return Left;
}

float UCataclysmAbilitySystemComponent::ArmourRemovedPercentNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	// RENDING BLOWS' SHARE, while it runs, AND THE STACKS PLACED ON THIS
	// CHARACTER, SUMMED AND CLAMPED AT 100. Issue #1833, phase 2, ruled
	// 2026-09-24: all armour removed, from every source, stops at all of it.
	const float Rending = World->GetTimeSeconds() < ArmourRemovedUntil
		? FMath::Max(0.0f, ArmourRemovedPercent) : 0.0f;
	// AND WHAT RIDES ON THE AILMENTS IT CARRIES, in the same sum. Issue #1833,
	// ruled 2026-10-06: every armour reduction on a character adds in one place.
	// AND AN AURA'S SHARE, War's Blood and Iron's 10%, in the same sum. 2026-11-25.
	return FMath::Clamp(Rending + PlacedPercentNow(EPlacedStackKind::ArmourRemoved)
							+ AilmentRiderPercentNow(ECataclysmAilmentRider::ArmourRemoved)
							+ AuraSharePercentNow(ECataclysmAuraShareKind::ArmourRemoved),
						0.0f, 100.0f);
}

int32 UCataclysmAbilitySystemComponent::StandingNthCount(FName Key) const
{
	const FNthCount* Held = NthCounts.Find(Key);
	if (!Held)
	{
		return 0;
	}
	// LEAVING A COMBAT THE COUNT WAS TAKEN IN ENDS IT, ruled 2026-09-24. A count
	// taken out of combat is kept, so spells cast before a fight still count,
	// and entering combat does not end it.
	if (Held->bInCombat
		&& (SecondsInCombat() < 0.0f
			|| CombatStartedAtSeconds != Held->CombatStartedAtSeconds))
	{
		return 0;
	}
	return Held->Count;
}

float UCataclysmAbilitySystemComponent::NthPercentDue(ECataclysmEveryNth Kind) const
{
	float Due = 0.0f;
	TSet<FName> Asked;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.NthKind != Kind || Action.EveryNth < 1 || Action.NthKey.IsNone()
			|| Asked.Contains(Action.NthKey))
		{
			continue;
		}
		Asked.Add(Action.NthKey);
		if (StandingNthCount(Action.NthKey) + 1 >= Action.EveryNth)
		{
			Due += FMath::Max(0.0f, Action.Percent);
		}
	}
	return Due;
}

float UCataclysmAbilitySystemComponent::NthHitTakenBonusPercent() const
{
	return NthPercentDue(ECataclysmEveryNth::HitTaken);
}

float UCataclysmAbilitySystemComponent::NthAttackMorePercent() const
{
	return NthPercentDue(ECataclysmEveryNth::AttackMore);
}

float UCataclysmAbilitySystemComponent::NthSpellExtraManaPercent() const
{
	return NthPercentDue(ECataclysmEveryNth::SpellCast);
}

bool UCataclysmAbilitySystemComponent::NextAttackIsNth() const
{
	// AN ATTACK ROW'S PERCENT IS NOT READ, so it asks whether any is due rather
	// than what they are worth.
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.NthKind == ECataclysmEveryNth::Attack && Action.EveryNth >= 1
			&& !Action.NthKey.IsNone()
			&& StandingNthCount(Action.NthKey) + 1 >= Action.EveryNth)
		{
			return true;
		}
	}
	return false;
}

void UCataclysmAbilitySystemComponent::NoteNthEvent(ECataclysmEveryNth Kind)
{
	TSet<FName> Counted;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.NthKind != Kind || Action.EveryNth < 1 || Action.NthKey.IsNone()
			|| Counted.Contains(Action.NthKey))
		{
			continue;
		}
		// ONE COUNT PER ROW, however many copies are worn, for the reason the
		// own stacks give.
		Counted.Add(Action.NthKey);
		const int32 Next = StandingNthCount(Action.NthKey) + 1;
		FNthCount& Held = NthCounts.FindOrAdd(Action.NthKey);
		Held.Count = Next >= Action.EveryNth ? 0 : Next;
		Held.bInCombat = SecondsInCombat() >= 0.0f;
		Held.CombatStartedAtSeconds = CombatStartedAtSeconds;
	}
}

TArray<UCataclysmAbilitySystemComponent::FHeldNthCount>
UCataclysmAbilitySystemComponent::NthCountsForDisplay() const
{
	TArray<FHeldNthCount> Out;
	TSet<FName> Shown;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.NthKind == ECataclysmEveryNth::None || Action.NthKey.IsNone()
			|| Shown.Contains(Action.NthKey))
		{
			continue;
		}
		Shown.Add(Action.NthKey);
		const int32 Count = StandingNthCount(Action.NthKey);
		if (Count > 0)
		{
			FHeldNthCount Entry;
			Entry.Kind = Action.NthKind;
			Entry.Count = Count;
			Entry.EveryNth = Action.EveryNth;
			Out.Add(Entry);
		}
	}
	return Out;
}

float UCataclysmAbilitySystemComponent::DamageCutPercentNow() const
{
	return FMath::Clamp(PlacedPercentNow(EPlacedStackKind::DamageCut), 0.0f, 100.0f);
}

float UCataclysmAbilitySystemComponent::ArmourIncreasedPercentNow() const
{
	// NO CEILING, as an increase to armour has none; never below nought. The War weapon skills' slice WS4b.
	return FMath::Max(0.0f, PlacedPercentNow(EPlacedStackKind::ArmourIncreased));
}

float UCataclysmAbilitySystemComponent::DamageTakenLessPercentNow() const
{
	// HELD SHORT OF ALL OF IT, as `UCataclysmStatPipeline::LessMultiplierFloor` holds every other "less" at 99. Slice WS4b.
	return FMath::Clamp(PlacedPercentNow(EPlacedStackKind::DamageTakenLess), 0.0f, 99.0f);
}

float UCataclysmAbilitySystemComponent::PlacedArmourIncreasedPercentOn(const UAbilitySystemComponent* Carrier)
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Carrier);
	return Cataclysm ? Cataclysm->ArmourIncreasedPercentNow() : 0.0f;
}

float UCataclysmAbilitySystemComponent::PlacedDamageTakenLessPercentOn(const UAbilitySystemComponent* Carrier)
{
	const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Carrier);
	return Cataclysm ? Cataclysm->DamageTakenLessPercentNow() : 0.0f;
}

void UCataclysmAbilitySystemComponent::RemovePlacedStack(FName Key)
{
	PlacedStacks.Remove(Key);
}

int32 UCataclysmAbilitySystemComponent::PlacedStacksNow(FName Key) const
{
	const UWorld* World = GetWorld();
	const FPlacedStack* const Held = World ? PlacedStacks.Find(Key) : nullptr;
	return Held && World->GetTimeSeconds() - Held->GrantedAtSeconds <= Held->WindowSeconds ? Held->Count : 0;
}

float UCataclysmAbilitySystemComponent::RetaliationTakenPercentNow() const
{
	// NO CEILING: Thornwall's cap of ten stacks is the row's, held where a stack is placed. Never below nought.
	return FMath::Max(0.0f, PlacedPercentNow(EPlacedStackKind::RetaliationTaken));
}

float UCataclysmAbilitySystemComponent::PlacedPercentNow(EPlacedStackKind Kind) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	float Total = 0.0f;
	for (const TPair<FName, FPlacedStack>& Each : PlacedStacks)
	{
		const FPlacedStack& Held = Each.Value;
		if (Held.Kind == Kind && Held.Count > 0
			&& World->GetTimeSeconds() - Held.GrantedAtSeconds <= Held.WindowSeconds)
		{
			Total += Held.Count * Held.PercentPerStack;
		}
	}
	return Total;
}

void UCataclysmAbilitySystemComponent::ReceivePlacedStack(FName Key,
	float PercentPerStack, float WindowSeconds, int32 Cap, bool bCutsDamage)
{
	ReceivePlacedStack(Key, PercentPerStack, WindowSeconds, Cap,
					   bCutsDamage ? EPlacedStackKind::DamageCut : EPlacedStackKind::ArmourRemoved);
}

void UCataclysmAbilitySystemComponent::ReceivePlacedStack(FName Key,
	float PercentPerStack, float WindowSeconds, int32 Cap, EPlacedStackKind Kind)
{
	const UWorld* World = GetWorld();
	if (Key.IsNone() || PercentPerStack <= 0.0f || WindowSeconds <= 0.0f || !World)
	{
		return;
	}
	// THE OWN-STACK RULE, ruled 2026-09-24: a grant restarts the window and the
	// whole count lapses together, so a count whose window has passed starts
	// again at one. A CAP OF NOUGHT IS NONE: "stacking indefinitely".
	FPlacedStack& Held = PlacedStacks.FindOrAdd(Key);
	const float Now = World->GetTimeSeconds();
	const bool bStanding =
		Held.Count > 0 && Now - Held.GrantedAtSeconds <= Held.WindowSeconds;
	const int32 Next = bStanding ? Held.Count + 1 : 1;
	Held.Count = Cap > 0 ? FMath::Min(Next, Cap) : Next;
	Held.GrantedAtSeconds = Now;
	Held.WindowSeconds = WindowSeconds;
	Held.PercentPerStack = PercentPerStack;
	Held.Kind = Kind;
}

bool UCataclysmAbilitySystemComponent::LengthenPlacedStack(FName Key, float Seconds)
{
	const UWorld* World = GetWorld();
	FPlacedStack* Held = PlacedStacks.Find(Key);
	if (!World || !Held || Held->Count <= 0 || World->GetTimeSeconds() - Held->GrantedAtSeconds > Held->WindowSeconds)
	{
		return false;
	}
	Held->WindowSeconds += FMath::Max(0.0f, Seconds);
	return true;
}

bool UCataclysmAbilitySystemComponent::NoteStruckBy(
	const UAbilitySystemComponent* Striker, bool bCritical, bool bAHit)
{
	if (!Striker)
	{
		return false;
	}
	// ASKED BEFORE THE WRITE BELOW, so the answer is about the hits before this
	// one. Issue #1833 group E part 1. ONLY A HIT IS ONE, since 2026-12-23.
	const bool bFirst = bAHit && !FirstStruckBy.Contains(Striker);
	// WITH THE TIME, which Set Upon reads. Issue #1515. A later blow from the
	// same striker overwrites it, so the entry is always the most recent.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : -1.0f;
	StruckBy.Add(Striker, Now);
	// AND THE TIME OF THE FIRST IS KEPT APART, WRITTEN ONCE. Ruled 2026-10-12, for
	// "Enemies that survive more than 5 seconds after first being hit". On the
	// same answer this function returns, so the blow that is announced as the
	// striker's first is the one whose time is kept.
	if (bFirst)
	{
		FirstStruckBy.Add(Striker, Now);
	}
	// AND THE TIME OF THE STRIKER'S FIRST BLOW OF ITS CURRENT COMBAT, WRITTEN
	// WHEN NONE STANDS. Ruled 2026-10-12, for "Enemies that have been alive for
	// more than 15 seconds become immune to your damage until you disengage for
	// 3 seconds". A time written in a combat of the striker's that has since
	// lapsed no longer stands, so this blow starts a fresh one.
	//
	// THIS RUNS BEFORE THE STRIKER'S OWN `NoteHitDealt` FOR THE SAME BLOW, so
	// when this blow is the one that begins the striker's combat the striker
	// still reads as out of combat here and the time is written; the combat
	// then begins at this same world time, and the time stands from then on.
	//
	// AND ONLY A HIT WRITES IT, as only a hit is a first hit (2026-12-23).
	const float* Engaged = EngagedBy.Find(Striker);
	if (bAHit && (!Engaged || !EngagementStands(*Engaged, Striker, Now)))
	{
		EngagedBy.Add(Striker, Now);
	}
	if (bCritical)
	{
		CriticallyStruckBy.Add(Striker);
	}
	return bFirst;
}

bool UCataclysmAbilitySystemComponent::WasHitBy(
	const UAbilitySystemComponent* Striker) const
{
	return Striker && FirstStruckBy.Contains(Striker);
}

bool UCataclysmAbilitySystemComponent::WasCriticallyStruckBy(
	const UAbilitySystemComponent* Striker) const
{
	return Striker && CriticallyStruckBy.Contains(Striker);
}

float UCataclysmAbilitySystemComponent::SecondsSinceStruckBy(
	const UAbilitySystemComponent* Striker) const
{
	const UWorld* World = GetWorld();
	const float* At = Striker ? StruckBy.Find(Striker) : nullptr;
	if (!World || !At || *At < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - *At);
}

float UCataclysmAbilitySystemComponent::SecondsSinceFirstStruckBy(
	const UAbilitySystemComponent* Striker) const
{
	// THE SHAPE OF `SecondsSinceStruckBy` DIRECTLY ABOVE, ON THE OTHER RECORD.
	const UWorld* World = GetWorld();
	const float* At = Striker ? FirstStruckBy.Find(Striker) : nullptr;
	if (!World || !At || *At < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - *At);
}

const TCHAR* UCataclysmAbilitySystemComponent::EnemiesImmuneAfterSecondsStat =
	TEXT("enemies_immune_to_you_after_seconds");

bool UCataclysmAbilitySystemComponent::EngagementStands(
	float At, const UAbilitySystemComponent* Striker, float Now)
{
	const UCataclysmAbilitySystemComponent* Its =
		Cast<const UCataclysmAbilitySystemComponent>(Striker);
	if (!Its || At < 0.0f || Its->LastCombatEventAtSeconds < 0.0f)
	{
		return false;
	}
	// OUT OF COMBAT BY THE COMPARISON `NoteCombatEvent` AND `SecondsInCombat`
	// MAKE, so "disengaged" here is the moment those two call the combat lapsed
	// and no other: an event exactly the lapse after the one before is still the
	// same combat.
	if (Now - Its->LastCombatEventAtSeconds > CombatLapseSeconds)
	{
		return false;
	}
	// AND NOT FROM AN EARLIER COMBAT. Both figures are the world's time stored
	// as a float, so the blow that began the combat compares equal and stands.
	return At >= Its->CombatStartedAtSeconds;
}

float UCataclysmAbilitySystemComponent::SecondsSinceEngagedBy(
	const UAbilitySystemComponent* Striker) const
{
	const UWorld* World = GetWorld();
	const float* At = Striker ? EngagedBy.Find(Striker) : nullptr;
	if (!World || !At)
	{
		return -1.0f;
	}

	const float Now = World->GetTimeSeconds();
	if (!EngagementStands(*At, Striker, Now))
	{
		return -1.0f;
	}
	return FMath::Max(0.0f, Now - *At);
}

bool UCataclysmAbilitySystemComponent::IsImmuneToDamageOf(
	const UAbilitySystemComponent* Attacker) const
{
	// NEVER TO ITSELF. The sentence is about enemies, and a character's blow on
	// itself writes the same records a blow on another does.
	if (!Attacker || Attacker == this)
	{
		return false;
	}
	// THE RECORD FIRST, because it is one lookup and is empty for an attacker
	// that has never struck this character.
	const float Engaged = SecondsSinceEngagedBy(Attacker);
	if (Engaged < 0.0f)
	{
		return false;
	}
	// AND THE ATTACKER'S OWN STAT CARRIES THE SECONDS. Asked with no tags and no
	// blow: the rule is the attacker's whatever it strikes with. A fallback of
	// nought, so a character with no row has no such rule.
	const UCataclysmAbilitySystemComponent* Its =
		Cast<const UCataclysmAbilitySystemComponent>(Attacker);
	const float After = Its
		? Its->StatForSkill(FName(EnemiesImmuneAfterSecondsStat), FGameplayTagContainer(), 0.0f)
		: 0.0f;
	// AT LEAST THAT LONG, so exactly 15 seconds after the first hit is immune.
	return After > 0.0f && Engaged >= After;
}

void UCataclysmAbilitySystemComponent::NoteBlowRefusedAsImmune()
{
	// THE WHOLE SUM AGAIN, which leaves out every applier this character is
	// immune to now. It writes only a change, so a character carrying no such
	// rider is not written at all.
	RewriteMaximumHealthForAilments();
}

void UCataclysmAbilitySystemComponent::NoteSupportSkillUsed()
{
	if (const UWorld* World = GetWorld())
	{
		LastSupportSkillAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("support_skill")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceSupportSkillUsed() const
{
	const UWorld* World = GetWorld();
	if (!World || LastSupportSkillAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastSupportSkillAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteMovementSkillUsed()
{
	if (const UWorld* World = GetWorld())
	{
		LastMovementSkillAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("movement_skill")));
	// SLIP AWAY OF THE AVATAR OF MADNESS (2026-12-22): asked here, where the character still stands at the place it leaves.
	UCataclysmMadnessFear::NoteMovementSkill(this);
}

float UCataclysmAbilitySystemComponent::SecondsSinceMovementSkillUsed() const
{
	const UWorld* World = GetWorld();
	if (!World || LastMovementSkillAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastMovementSkillAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteMovementSkillEnded()
{
	if (const UWorld* World = GetWorld())
	{
		LastMovementSkillEndedAtSeconds = World->GetTimeSeconds();
	}

	// JAWS FIRST OF THE MAW'S TREE EATS WHERE IT ENDED (2026-12-22), and then the rows hear that it did.
	UCataclysmMawPrey::NoteMovementSkillEnded(this);

	// AND FLAMES STREAM OFF THE USER for the second in which each hit counts as from behind (Slipstream's skill enchantment, 2026-12-23).
	UCataclysmSelfBuffSkill::ShowItStrikesFromBehindNow(GetAvatarActor());

	ActOnEvent(FName(TEXT("movement_skill_ends")));
}

const TCHAR* UCataclysmAbilitySystemComponent::ShadowMarksStat = TEXT("death_marks_held");

void UCataclysmAbilitySystemComponent::AddShadowMark(AActor* Creature)
{
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Creature));
	if (!Creature || HoldsShadowMarkOn(Creature))
	{
		return;
	}
	ShadowMarks.Add(Creature);
	if (Theirs)
	{
		Theirs->ShadowMarkedBy.AddUnique(this);
	}
}

void UCataclysmAbilitySystemComponent::LiftShadowMark(AActor* Creature)
{
	ShadowMarks.RemoveAll([Creature](const TWeakObjectPtr<AActor>& Held) { return Held.Get() == Creature; });
	if (UCataclysmAbilitySystemComponent* Theirs =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Creature)))
	{
		Theirs->ShadowMarkedBy.RemoveAll(
			[this](const TWeakObjectPtr<UCataclysmAbilitySystemComponent>& By) { return By.Get() == this; });
	}
}

bool UCataclysmAbilitySystemComponent::HoldsShadowMarkOn(const AActor* Creature) const
{
	return Creature && ShadowMarks.ContainsByPredicate(
		[Creature](const TWeakObjectPtr<AActor>& Held) { return Held.Get() == Creature; });
}

int32 UCataclysmAbilitySystemComponent::ShadowMarksHeld() const
{
	int32 Held = 0;
	for (const TWeakObjectPtr<AActor>& Mark : ShadowMarks)
	{
		Held += Mark.IsValid() ? 1 : 0;
	}
	return Held;
}

bool UCataclysmAbilitySystemComponent::IsShadowMarked() const
{
	return ShadowMarkedBy.ContainsByPredicate(
		[](const TWeakObjectPtr<UCataclysmAbilitySystemComponent>& By) { return By.IsValid(); });
}

void UCataclysmAbilitySystemComponent::MaintainShadowMarks()
{
	// NOTHING TO DO FOR A CHARACTER WITH NO LINE FOR THE STAT AND NO MARK, which is every character but a Shadow
	// holding Deathmark: one lookup of the line and no stat asked.
	if (!GetStatInputs(FName(ShadowMarksStat)) && ShadowMarks.IsEmpty())
	{
		return;
	}
	const AActor* Self = GetAvatarActor();
	const int32 Count = Self && !UCataclysmSkillEffects::IsDead(Self)
		? FMath::Max(0, FMath::FloorToInt(StatForSkill(FName(ShadowMarksStat), FGameplayTagContainer(), 0.0f)))
		: 0;

	// THE DEAD AND THE GONE ARE DROPPED, then any over the count, last marked first.
	TArray<AActor*> Lifted;
	for (const TWeakObjectPtr<AActor>& Mark : ShadowMarks)
	{
		AActor* Held = Mark.Get();
		if (!Held || UCataclysmSkillEffects::IsDead(Held))
		{
			Lifted.Add(Held);
		}
	}
	for (AActor* Each : Lifted)
	{
		if (Each)
		{
			LiftShadowMark(Each);
		}
	}
	ShadowMarks.RemoveAll([](const TWeakObjectPtr<AActor>& Held) { return !Held.IsValid(); });
	while (ShadowMarks.Num() > Count)
	{
		LiftShadowMark(ShadowMarks.Last().Get());
	}

	// EACH EMPTY MARK IS GIVEN THE STRONGEST ENEMY WITHIN 15 METRES NOT ALREADY MARKED.
	while (Self && ShadowMarks.Num() < Count)
	{
		TArray<const AActor*> Marked;
		for (const TWeakObjectPtr<AActor>& Mark : ShadowMarks)
		{
			Marked.Add(Mark.Get());
		}
		AActor* Next = UCataclysmDebuffs::StrongestEnemyNear(Self, Self, ShadowMarkReachCm, Marked);
		if (!Next)
		{
			break;
		}
		AddShadowMark(Next);
	}
}

void UCataclysmAbilitySystemComponent::MoveShadowMarkFrom(const AActor* Dying)
{
	if (!HoldsShadowMarkOn(Dying))
	{
		return;
	}
	LiftShadowMark(const_cast<AActor*>(Dying));
	const AActor* Self = GetAvatarActor();
	if (!Self)
	{
		return;
	}
	TArray<const AActor*> Marked = {Dying};
	for (const TWeakObjectPtr<AActor>& Mark : ShadowMarks)
	{
		Marked.Add(Mark.Get());
	}
	// THE STRONGEST WITHIN 10 METRES OF THE ONE THAT DIED, as an enemy of this character's. None near: the next
	// regeneration step chooses within 15 metres of this character.
	if (AActor* Next = UCataclysmDebuffs::StrongestEnemyNear(Dying, Self, ShadowMarkMoveCm, Marked))
	{
		AddShadowMark(Next);
	}
}

void UCataclysmAbilitySystemComponent::MoveShadowMarksOff(const AActor* Dying)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Dying));
	if (!Theirs || Theirs->ShadowMarkedBy.IsEmpty())
	{
		return;
	}
	// COPIED FIRST, because moving a mark changes the list being walked.
	const TArray<TWeakObjectPtr<UCataclysmAbilitySystemComponent>> Markers = Theirs->ShadowMarkedBy;
	for (const TWeakObjectPtr<UCataclysmAbilitySystemComponent>& Marker : Markers)
	{
		if (UCataclysmAbilitySystemComponent* By = Marker.Get())
		{
			By->MoveShadowMarkFrom(Dying);
		}
	}
}

void UCataclysmAbilitySystemComponent::NoteMinionDied(const AActor* Body, const FGameplayTagContainer& FollowerTags)
{
	if (const UWorld* World = GetWorld())
	{
		const float Now = World->GetTimeSeconds();
		LastMinionDiedAtSeconds = Now;
		// KEPT A MINUTE, with how far from this character it fell, for Death Ward's reach.
		RecentMinionDeaths.RemoveAll([Now](const FMinionDeathRecord& Old)
		{
			return Now - Old.AtSeconds > MinionDeathKeptSeconds;
		});
		FMinionDeathRecord Death;
		Death.AtSeconds = Now;
		const AActor* Self = GetAvatarActor();
		Death.Metres = (Self && Body) ? UCataclysmTargeting::MetresBetween(Self, Body) : -1.0f;
		RecentMinionDeaths.Add(Death);
	}

	ActOnEvent(FName(TEXT("minion_death")), &FollowerTags, 0.0f, /*bLanded=*/true, Body);
}

float UCataclysmAbilitySystemComponent::SecondsSinceMinionDied() const
{
	const UWorld* World = GetWorld();
	if (!World || LastMinionDiedAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastMinionDiedAtSeconds);
}

float UCataclysmAbilitySystemComponent::SecondsSinceMovementSkillEnded() const
{
	const UWorld* World = GetWorld();
	if (!World || LastMovementSkillEndedAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastMovementSkillEndedAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteSpellCast()
{
	if (const UWorld* World = GetWorld())
	{
		LastSpellAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("spell")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceSpellCast() const
{
	const UWorld* World = GetWorld();
	if (!World || LastSpellAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastSpellAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteMeleeHitTaken(bool bLanded)
{
	NoteMeleeHitTaken(bLanded, nullptr);
}

void UCataclysmAbilitySystemComponent::NoteMeleeHitTaken(bool bLanded,
														 const AActor* Attacker)
{
	if (const UWorld* World = GetWorld())
	{
		LastMeleeHitTakenAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("melee_hit_taken")), nullptr, 0.0f, bLanded, Attacker);
}

float UCataclysmAbilitySystemComponent::SecondsSinceMeleeHitTaken() const
{
	const UWorld* World = GetWorld();
	if (!World || LastMeleeHitTakenAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastMeleeHitTakenAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteCrowdControlReceived(AActor* From, bool bRefused)
{
	// THE NAMES WRITTEN OUT, as every raise spells its event (`tools/tests/test_pool_action_names_match_the_engine.py`
	// reads the calls as text). The War trees' slice E1 (2026-11-27).
	if (bRefused)
	{
		ActOnEvent(FName(TEXT("crowd_control_refused")), nullptr, 0.0f, /*bLanded=*/true, From);
	}
	else
	{
		ActOnEvent(FName(TEXT("crowd_control_taken")), nullptr, 0.0f, /*bLanded=*/true, From);
	}
}

void UCataclysmAbilitySystemComponent::NoteCrowdControlApplied()
{
	if (const UWorld* World = GetWorld())
	{
		LastCrowdControlAtSeconds = World->GetTimeSeconds();
	}

	ActOnEvent(FName(TEXT("crowd_control")));
}

float UCataclysmAbilitySystemComponent::SecondsSinceCrowdControlApplied() const
{
	const UWorld* World = GetWorld();
	if (!World || LastCrowdControlAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastCrowdControlAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteEnemyMoved(AActor* Enemy)
{
	const UWorld* World = GetWorld();
	if (!World || !Enemy)
	{
		return;
	}

	// BOTH CLOCKS FIRST, AND FOR EVERY MOVE: four seconds "after you move an enemy" are counted from the last move, not
	// from the last one that paid.
	const float Now = World->GetTimeSeconds();
	LastEnemyMovedAtSeconds = Now;
	NoteMoveDecayRestarted();
	// AND LONG HORIZON'S 3 SECONDS, which are counted from the last move too.
	UCataclysmEnemyMoves::SlowAMovedEnemy(this, Enemy);

	// THE REST AT MOST ONCE A SECOND FOR EACH ENEMY.
	const TWeakObjectPtr<const AActor> Moved(Enemy);
	if (const float* PaysAgainAt = EnemyMovePaysAgainAtSeconds.Find(Moved); PaysAgainAt && Now < *PaysAgainAt)
	{
		return;
	}
	// THE ENEMIES WHOSE SECOND IS OVER ARE LET GO, so the record holds one second of moves and not a floor of them.
	for (auto Each = EnemyMovePaysAgainAtSeconds.CreateIterator(); Each; ++Each)
	{
		if (Now >= Each.Value())
		{
			Each.RemoveCurrent();
		}
	}
	EnemyMovePaysAgainAtSeconds.Add(Moved, Now + EnemyMovePaysEverySeconds);

	UCataclysmFervour::GainOnEnemyMoved(this, Enemy);

	// AND THE EVENT, at once unless this character is acting on another: then after that one. See `PoolActionDepth`.
	QueuedEnemiesMoved.Add(Enemy);
	DrainQueuedEnemiesMoved();
}

float UCataclysmAbilitySystemComponent::SecondsSinceEnemyMoved() const
{
	const UWorld* World = GetWorld();
	if (!World || LastEnemyMovedAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastEnemyMovedAtSeconds);
}

void UCataclysmAbilitySystemComponent::NoteMoveDecayRestarted()
{
	if (const UWorld* World = GetWorld())
	{
		LastMoveDecayRestartAtSeconds = World->GetTimeSeconds();
	}
}

float UCataclysmAbilitySystemComponent::SecondsSinceMoveDecayRestarted() const
{
	const UWorld* World = GetWorld();
	if (!World || LastMoveDecayRestartAtSeconds < 0.0f)
	{
		return -1.0f;
	}

	return FMath::Max(0.0f, World->GetTimeSeconds() - LastMoveDecayRestartAtSeconds);
}

namespace
{
	// THE FOUR POOL NAMES, spelled as `POOL_ACTIONS` in
	// `tools/generate_datatables.py` spells them. The generator refuses any
	// other, so a name reaching here that is not one of these means the CSV was
	// hand-edited or the build is older than the data.
	const FName HealthPoolName(TEXT("health"));
	const FName ManaPoolName(TEXT("mana"));
	const FName EnergyShieldPoolName(TEXT("energy_shield"));
	const FName ClassResourcePoolName(TEXT("class_resource"));
}

bool UCataclysmAbilitySystemComponent::PoolAttributesFor(
	FName Pool, FGameplayAttribute& Held, FGameplayAttribute& Maximum)
{
	if (Pool == HealthPoolName)
	{
		Held = UCataclysmVitalAttributeSet::GetHealthAttribute();
		Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
		return true;
	}
	if (Pool == ManaPoolName)
	{
		Held = UCataclysmVitalAttributeSet::GetManaAttribute();
		Maximum = UCataclysmVitalAttributeSet::GetMaxManaAttribute();
		return true;
	}
	if (Pool == EnergyShieldPoolName)
	{
		Held = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
		Maximum = UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute();
		return true;
	}
	if (Pool == ClassResourcePoolName)
	{
		Held = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
		Maximum =
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute();
		return true;
	}
	return false;
}

const TCHAR* UCataclysmAbilitySystemComponent::NextSkillDamageAction =
	TEXT("next_skill_damage");
const TCHAR* UCataclysmAbilitySystemComponent::NextAttackDamageAction =
	TEXT("next_attack_damage");
const TCHAR* UCataclysmAbilitySystemComponent::NextSkillEffectivenessAction =
	TEXT("next_skill_effectiveness");
const TCHAR* UCataclysmAbilitySystemComponent::EnemyArmorRemovedAction =
	TEXT("enemy_armor_removed");
const TCHAR* UCataclysmAbilitySystemComponent::EnemyArmorRemovedNearbyAction =
	TEXT("enemy_armor_removed_nearby");
const TCHAR* UCataclysmAbilitySystemComponent::AttackerDamageRemovedAction =
	TEXT("attacker_damage_removed");
const TCHAR* UCataclysmAbilitySystemComponent::AttackerRetaliationTakenAction =
	TEXT("attacker_retaliation_taken");
const TCHAR* UCataclysmAbilitySystemComponent::EnemyDamageTakenAction =
	TEXT("enemy_damage_taken");
const TCHAR* UCataclysmAbilitySystemComponent::EnemyDamageReductionRemovedAction =
	TEXT("enemy_damage_reduction_removed");
const TCHAR* UCataclysmAbilitySystemComponent::NthHitTakenDamageAction =
	TEXT("nth_hit_taken_damage");
const TCHAR* UCataclysmAbilitySystemComponent::NthSpellManaCostAction =
	TEXT("nth_spell_mana_cost");
const TCHAR* UCataclysmAbilitySystemComponent::ClassResourceGenerationStat =
	TEXT("class_resource_generation");
const TCHAR* UCataclysmAbilitySystemComponent::SelfBuffSharedWithinMetresStat =
	TEXT("self_buff_shared_within_metres");
const TCHAR* UCataclysmAbilitySystemComponent::SupportBuffSharedWithinMetresStat =
	TEXT("support_buff_shared_within_metres");
const TCHAR* UCataclysmAbilitySystemComponent::NearbyAlliesMoreDamageStat =
	TEXT("nearby_allies_more_damage");
const TCHAR* UCataclysmAbilitySystemComponent::NthAttackNoDamageAction =
	TEXT("nth_attack_no_damage");
const TCHAR* UCataclysmAbilitySystemComponent::NthAttackMoreDamageAction =
	TEXT("nth_attack_more_damage");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownResetAllAction =
	TEXT("cooldown_reset_all");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownResetOthersAction =
	TEXT("cooldown_reset_others");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownResetHeavyAction =
	TEXT("cooldown_reset_heavy");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownResetSpecialAction =
	TEXT("cooldown_reset_special");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownResetMovementAction =
	TEXT("cooldown_reset_movement");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownResetEventSkillAction =
	TEXT("cooldown_reset_event_skill");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownReduceAllAction =
	TEXT("cooldown_reduce_all");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownReduceHeavyAction =
	TEXT("cooldown_reduce_heavy");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownReduceOthersAction =
	TEXT("cooldown_reduce_others");
const TCHAR* UCataclysmAbilitySystemComponent::NextSpellCooldownReducedAction =
	TEXT("next_spell_cooldown_reduced");
const TCHAR* UCataclysmAbilitySystemComponent::CleanseAction = TEXT("cleanse");
const TCHAR* UCataclysmAbilitySystemComponent::EndBuffsAction = TEXT("end_buffs");
const TCHAR* UCataclysmAbilitySystemComponent::ApplyRandomDotAction =
	TEXT("apply_random_dot");
const TCHAR* UCataclysmAbilitySystemComponent::HealthCappedAtAction =
	TEXT("health_capped_at");
const TCHAR* UCataclysmAbilitySystemComponent::SmiteNearbyAction = TEXT("smite_nearby");
const TCHAR* UCataclysmAbilitySystemComponent::HealNearbyEnemiesAction =
	TEXT("heal_nearby_enemies");
const TCHAR* UCataclysmAbilitySystemComponent::RemainingDamageNearbyAction =
	TEXT("dot_remaining_nearby");
const TCHAR* UCataclysmAbilitySystemComponent::RemainingDamageTargetAction =
	TEXT("dot_remaining_target");
const TCHAR* UCataclysmAbilitySystemComponent::ApplyStatusAction = TEXT("apply_status");
const TCHAR* UCataclysmAbilitySystemComponent::ApplyStatusSecondsAction =
	TEXT("apply_status_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::StaggerStatus = TEXT("Stagger");
const TCHAR* UCataclysmAbilitySystemComponent::RandomDebuffStatus = TEXT("Random Debuff");
const TCHAR* UCataclysmAbilitySystemComponent::AllDotsStatus = TEXT("All DoTs");
const TCHAR* UCataclysmAbilitySystemComponent::SilenceStatus = TEXT("Silence");
const TCHAR* UCataclysmAbilitySystemComponent::ApplyStatusToSelfAction = TEXT("apply_status_to_self");
const TCHAR* UCataclysmAbilitySystemComponent::ApplyStatusToSelfSecondsAction = TEXT("apply_status_to_self_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::ApplyStatusToSelfSizedAction = TEXT("apply_status_to_self_sized");
const TCHAR* UCataclysmAbilitySystemComponent::StunStatus = TEXT("Stun");
const TCHAR* UCataclysmAbilitySystemComponent::AppliedDotStatus = TEXT("Applied DoT");
const TCHAR* UCataclysmAbilitySystemComponent::RandomResistanceAtNoughtStatus = TEXT("Random Resistance At Nought");
const TCHAR* UCataclysmAbilitySystemComponent::RandomBuffOrDebuffStatus = TEXT("Random Buff or Debuff");
const TCHAR* UCataclysmAbilitySystemComponent::RandomBuffStatus = TEXT("Random Buff");
const TCHAR* UCataclysmAbilitySystemComponent::SkillEndEvent = TEXT("skill_end");
const TCHAR* UCataclysmAbilitySystemComponent::DamageImmunityAction = TEXT("damage_immunity");
const TCHAR* UCataclysmAbilitySystemComponent::ReflectBlockedAction = TEXT("reflect_blocked");
const TCHAR* UCataclysmAbilitySystemComponent::BlastFromTheDyingAction = TEXT("blast_from_the_dying");
const TCHAR* UCataclysmAbilitySystemComponent::StunNearTheDyingAction = TEXT("stun_near_the_dying");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentDamageTakenAction = TEXT("ailment_damage_taken");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentArmorRiderAction = TEXT("ailment_armor_removed");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentDamageDealtAction = TEXT("ailment_damage_dealt");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentHealingReceivedAction =
	TEXT("ailment_healing_received");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentSpeedAction = TEXT("ailment_speed");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentMovementSpeedAction =
	TEXT("ailment_movement_speed");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentSpreadOnDeathAction =
	TEXT("ailment_spread_on_death");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentDetonatesWhenReappliedAction =
	TEXT("ailment_detonates_when_reapplied");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentSpreadOnApplicationAction =
	TEXT("ailment_spread_on_application");
const TCHAR* UCataclysmAbilitySystemComponent::AilmentMaxHealthRiderAction =
	TEXT("ailment_max_health_removed");

ECataclysmAilmentRider UCataclysmAbilitySystemComponent::AilmentRiderNamed(const FString& Action)
{
	if (Action.Equals(AilmentDamageTakenAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::DamageTaken;
	}
	if (Action.Equals(AilmentArmorRiderAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::ArmourRemoved;
	}
	if (Action.Equals(AilmentDamageDealtAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::DamageDealt;
	}
	if (Action.Equals(AilmentHealingReceivedAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::HealingReceived;
	}
	if (Action.Equals(AilmentSpeedAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::Speed;
	}
	if (Action.Equals(AilmentMovementSpeedAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::MovementSpeed;
	}
	if (Action.Equals(AilmentSpreadOnDeathAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::SpreadOnDeath;
	}
	if (Action.Equals(AilmentDetonatesWhenReappliedAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::DetonatesWhenReapplied;
	}
	if (Action.Equals(AilmentSpreadOnApplicationAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::SpreadOnApplication;
	}
	if (Action.Equals(AilmentMaxHealthRiderAction, ESearchCase::IgnoreCase))
	{
		return ECataclysmAilmentRider::MaxHealthRemoved;
	}
	return ECataclysmAilmentRider::None;
}

float UCataclysmAbilitySystemComponent::AilmentRiderPercentFor(
	const FGameplayTag& Ailment, ECataclysmAilmentRider Kind) const
{
	float Total = 0.0f;
	if (Kind == ECataclysmAilmentRider::None || !Ailment.IsValid())
	{
		return Total;
	}
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.Rider == Kind && Action.Ailment == Ailment)
		{
			Total += FMath::Max(0.0f, Action.Percent);
		}
	}
	return Total;
}

void UCataclysmAbilitySystemComponent::ReceiveAilmentRiders(
	const FGameplayTag& Ailment, const UCataclysmAbilitySystemComponent* Applier)
{
	if (!Ailment.IsValid() || !Applier || Applier == this)
	{
		return;
	}
	// A FRESH APPLICATION STARTS WITH NOTHING. The riders of an ailment that has
	// ended are still on record, because nothing announces an ailment ending,
	// and they must not come back when somebody else applies it again.
	if (!HasMatchingGameplayTag(Ailment))
	{
		AilmentRiders.Remove(Ailment);
	}

	TMap<ECataclysmAilmentRider, float> Asked;
	for (const FCataclysmPoolAction& Action : Applier->GetPoolActions())
	{
		if (Action.Rider != ECataclysmAilmentRider::None && Action.Ailment == Ailment
			&& Action.Percent > 0.0f)
		{
			Asked.FindOrAdd(Action.Rider) += Action.Percent;
		}
	}
	if (Asked.IsEmpty())
	{
		// AN APPLIER WITH NOTHING TO HANG TAKES DOWN ONLY ITS OWN.
		const FCarriedRiders* Held = AilmentRiders.Find(Ailment);
		if (Held && Held->Applier.Get() == Applier)
		{
			AilmentRiders.Remove(Ailment);
		}
		// AND A MAXIMUM ITS NUMBER HELD DOWN RETURNS, here and not at the
		// ailment's end, because its number has stopped counting now.
		RewriteMaximumHealthForAilments();
		return;
	}
	FCarriedRiders& Now = AilmentRiders.FindOrAdd(Ailment);
	Now.Applier = Applier;
	Now.Percent = MoveTemp(Asked);

	// A NUMBER THAT LOWERS MAXIMUM HEALTH IS NOT READ WHEN A BLOW IS WORKED
	// OUT, AS THE REST ARE. Ruled 2026-10-08. The maximum is written when the
	// ailment's tag comes and when it goes, so the tag is watched from the
	// first time such a number is received for it, once.
	if (Now.Percent.Contains(ECataclysmAilmentRider::MaxHealthRemoved)
		&& !MaxHealthRiderAilmentsWatched.Contains(Ailment))
	{
		RegisterGameplayTagEvent(Ailment, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this,
						&UCataclysmAbilitySystemComponent::OnMaxHealthRiderAilmentTagChanged);
		MaxHealthRiderAilmentsWatched.Add(Ailment);
	}

	// AND WRITTEN NOW FOR AN AILMENT ALREADY CARRIED, which is a number
	// received on a running ailment or one applier's replaced by another's. An
	// ailment not carried yet contributes nothing here; its tag's arrival is
	// what lowers the maximum. The same number again changes nothing.
	RewriteMaximumHealthForAilments();
}

void UCataclysmAbilitySystemComponent::OnMaxHealthRiderAilmentTagChanged(
	const FGameplayTag Tag, int32 NewCount)
{
	RewriteMaximumHealthForAilments(Tag, NewCount);
}

void UCataclysmAbilitySystemComponent::RewriteMaximumHealthForAilments(
	const FGameplayTag& Changed, int32 ChangedCount)
{
	// WHAT THE AILMENTS CARRIED NOW ASK FOR, summed and held to the bound. One
	// ailment holds one applier's number, so two wearers of a row for the same
	// ailment never add; two rows on two different ailments do.
	float Wanted = 0.0f;
	for (const TPair<FGameplayTag, FCarriedRiders>& Held : AilmentRiders)
	{
		// THE AILMENT WHOSE TAG HAS JUST MOVED IS JUDGED BY THE COUNT HANDED
		// OVER, and every other by asking.
		const bool bCarried = (Changed.IsValid() && Held.Key == Changed)
			? ChangedCount > 0
			: HasMatchingGameplayTag(Held.Key);
		if (!bCarried)
		{
			continue;
		}
		// AND AN APPLIER THIS CHARACTER IS IMMUNE TO TAKES NOTHING BY ITS RIDER. Ruled
		// 2026-10-12: on an enemy immune to the wearer, the wearer's ailments and their
		// riders take nothing, this one included. Judged when the maximum is written
		// and not between writes; see `NoteBlowRefusedAsImmune` for when that is.
		if (IsImmuneToDamageOf(Held.Value.Applier.Get()))
		{
			continue;
		}
		if (const float* Percent = Held.Value.Percent.Find(ECataclysmAilmentRider::MaxHealthRemoved))
		{
			Wanted += FMath::Max(0.0f, *Percent);
		}
	}
	Wanted = FMath::Clamp(Wanted, 0.0f, MaxAilmentMaxHealthRemovedPercent);

	// ONLY A CHANGE IS WRITTEN. A refresh of an ailment already carried, by the
	// applier whose number it holds, arrives here with the same figure and
	// writes nothing, so it cannot lower health a second time.
	if (FMath::IsNearlyEqual(Wanted, AilmentMaxHealthRemovedInForce, 0.0001f))
	{
		return;
	}

	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!HasAttributeSetForAttribute(MaxHealth))
	{
		return;
	}

	// THE UNLOWERED MAXIMUM. With nothing in force it is the base as it stands.
	// With something in force it is the figure remembered when the base was
	// lowered, plus whatever something else has added to the lowered base
	// since, which is nothing unless the base no longer holds what was written.
	const float Base = GetNumericAttributeBase(MaxHealth);
	float Unlowered = Base;
	if (AilmentMaxHealthRemovedInForce > 0.0f)
	{
		Unlowered = Base == LoweredMaximumHealthWritten
			? UnloweredMaximumHealth
			: UnloweredMaximumHealth + (Base - LoweredMaximumHealthWritten);
	}

	AilmentMaxHealthRemovedInForce = Wanted;
	if (Wanted <= 0.0f)
	{
		// THE AILMENT HAS ENDED, OR ITS NUMBER HAS GONE: THE MAXIMUM RETURNS.
		// Raising a maximum raises no health, so what was taken stays taken.
		UnloweredMaximumHealth = 0.0f;
		LoweredMaximumHealthWritten = 0.0f;
		SetNumericAttributeBase(MaxHealth, Unlowered);
		return;
	}

	// LOWERED. `UCataclysmVitalAttributeSet::PostAttributeChange` brings health
	// above the new maximum down to it, by a write and not by a blow: no hit,
	// no event of damage, nobody credited. The record is kept before the write,
	// because that write can run rows of the carrier's own.
	const float Lowered = Unlowered * (100.0f - Wanted) / 100.0f;
	UnloweredMaximumHealth = Unlowered;
	LoweredMaximumHealthWritten = Lowered;
	SetNumericAttributeBase(MaxHealth, Lowered);
	// AS THE ENGINE STORED IT, which is what a later call compares with.
	LoweredMaximumHealthWritten = GetNumericAttributeBase(MaxHealth);
}

float UCataclysmAbilitySystemComponent::AilmentRiderPercentNow(ECataclysmAilmentRider Kind) const
{
	float Total = 0.0f;
	for (const TPair<FGameplayTag, FCarriedRiders>& Held : AilmentRiders)
	{
		// WHILE IT CARRIES THE AILMENT, asked now and not remembered.
		if (!HasMatchingGameplayTag(Held.Key))
		{
			continue;
		}
		if (const float* Percent = Held.Value.Percent.Find(Kind))
		{
			Total += *Percent;
		}
	}
	return FMath::Max(0.0f, Total);
}

float UCataclysmAbilitySystemComponent::AilmentRiderPercentCarriedOn(
	const FGameplayTag& Ailment, ECataclysmAilmentRider Kind) const
{
	// WHILE IT CARRIES THE AILMENT, asked now and not remembered, as the sum is.
	const FCarriedRiders* Held = AilmentRiders.Find(Ailment);
	if (!Held || !HasMatchingGameplayTag(Ailment))
	{
		return 0.0f;
	}
	const float* Percent = Held->Percent.Find(Kind);
	return Percent ? FMath::Max(0.0f, *Percent) : 0.0f;
}

float UCataclysmAbilitySystemComponent::AilmentRiderPercentOn(
	const UAbilitySystemComponent* Carrier, ECataclysmAilmentRider Kind)
{
	const UCataclysmAbilitySystemComponent* Cataclysm =
		Cast<const UCataclysmAbilitySystemComponent>(Carrier);
	return Cataclysm ? Cataclysm->AilmentRiderPercentNow(Kind) : 0.0f;
}

void UCataclysmAbilitySystemComponent::ReceiveDebuffDamageCut(
	const FGameplayTag& Debuff, const UCataclysmAbilitySystemComponent* Applier, float Percent)
{
	if (!Debuff.IsValid() || Applier == this)
	{
		return;
	}
	// A FRESH APPLICATION STARTS WITH NOTHING, as an ailment's riders do: nothing
	// announces a debuff ending, so the record of one that has ended is taken
	// down here, whoever is applying it now.
	if (!HasMatchingGameplayTag(Debuff))
	{
		DebuffDamageCuts.Remove(Debuff);
	}
	if (!Applier || Percent <= 0.0f)
	{
		// AN APPLIER WITH NOTHING TO HANG TAKES DOWN ONLY ITS OWN, and nobody
		// takes down nothing.
		const FDebuffDamageCut* Held = DebuffDamageCuts.Find(Debuff);
		if (Applier && Held && Held->Applier.Get() == Applier)
		{
			DebuffDamageCuts.Remove(Debuff);
		}
		return;
	}
	FDebuffDamageCut& Now = DebuffDamageCuts.FindOrAdd(Debuff);
	Now.Applier = Applier;
	Now.Percent = Percent;
}

float UCataclysmAbilitySystemComponent::DebuffDamageCutPercentNow() const
{
	// ONE CUT HOWEVER MANY DEBUFFS, ruled 2026-10-13: the largest and not the sum.
	float Largest = 0.0f;
	for (const TPair<FGameplayTag, FDebuffDamageCut>& Held : DebuffDamageCuts)
	{
		// WHILE IT CARRIES THE DEBUFF, asked now and not remembered.
		if (HasMatchingGameplayTag(Held.Key))
		{
			Largest = FMath::Max(Largest, Held.Value.Percent);
		}
	}
	return FMath::Clamp(Largest, 0.0f, 100.0f);
}

FString UCataclysmAbilitySystemComponent::DamageCutsDescription() const
{
	TArray<FString> Cuts;
	const auto NameOf = [](const TWeakObjectPtr<const UCataclysmAbilitySystemComponent>& Applier)
	{
		return GetNameSafe(Applier.IsValid() ? Applier->GetOwner() : nullptr);
	};

	// EACH DEBUFF'S CUT IT STILL CARRIES, IN THE TAGS' ORDER so the same cuts always read the same. Only the largest
	// counts (`DebuffDamageCutPercentNow`); every one is named, so a reader can see which.
	TArray<FGameplayTag> Debuffs;
	DebuffDamageCuts.GenerateKeyArray(Debuffs);
	Debuffs.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.ToString() < B.ToString(); });
	for (const FGameplayTag& Debuff : Debuffs)
	{
		const FDebuffDamageCut& Held = DebuffDamageCuts[Debuff];
		if (HasMatchingGameplayTag(Debuff) && Held.Percent > 0.0f)
		{
			Cuts.Add(FString::Printf(TEXT("%s %.1f%% less (%s, laid by %s)"), *Debuff.ToString(), Held.Percent,
									   UCataclysmDebuffs::DebuffedEnemiesDealLessPercentStat, *NameOf(Held.Applier)));
		}
	}

	// A SIPHON'S, while it runs.
	const float Siphon = SiphonDamageCutPercentNow();
	if (Siphon > 0.0f)
	{
		Cuts.Add(FString::Printf(TEXT("Siphon %.1f%% less (%s)"), Siphon, FCataclysmSiphon::EnemiesDealLessStat));
	}

	// AN AILMENT'S DAMAGE-DEALT RIDER, each it still carries, in the tags' order. These add (`AilmentRiderPercentNow`).
	TArray<FGameplayTag> Ailments;
	AilmentRiders.GenerateKeyArray(Ailments);
	Ailments.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.ToString() < B.ToString(); });
	for (const FGameplayTag& Ailment : Ailments)
	{
		const FCarriedRiders& Held = AilmentRiders[Ailment];
		const float* Percent = Held.Percent.Find(ECataclysmAilmentRider::DamageDealt);
		if (HasMatchingGameplayTag(Ailment) && Percent && *Percent > 0.0f)
		{
			Cuts.Add(FString::Printf(TEXT("%s rider %.1f%% less (laid by %s)"), *Ailment.ToString(), *Percent,
									   *NameOf(Held.Applier)));
		}
	}

	// THE ATTACK DAMAGE HELD BELOW ITS BASE, which is where Weaken works: its cut is in the attribute itself.
	const float Base = GetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
	const float Current = GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute());
	if (Base > 0.0f && Current < Base * 0.9995f)
	{
		Cuts.Add(FString::Printf(TEXT("attack damage %.1f%% below its base (Weaken, or another effect on it)"),
								   100.0f * (1.0f - Current / Base)));
	}

	if (Cuts.IsEmpty())
	{
		return FString();
	}
	const float Sends = Base > 0.0f ? UCataclysmSkillEffects::WeaponDamageOf(this) / Base : 0.0f;
	return FString::Printf(TEXT("a blow sends %.3f of its attack damage's base. %s"), Sends,
						   *FString::Join(Cuts, TEXT("; ")));
}
const TCHAR* UCataclysmAbilitySystemComponent::RepeatSkillAction = TEXT("repeat_skill");
const TCHAR* UCataclysmAbilitySystemComponent::KeptStacksRepeatSkillAction = TEXT("kept_stacks_repeat_skill");
const TCHAR* UCataclysmAbilitySystemComponent::KeptStacksFreeNextAbilityAction = TEXT("kept_stacks_free_next_ability");
const TCHAR* UCataclysmAbilitySystemComponent::KeptStacksSpreadDotsAction = TEXT("kept_stacks_spread_dots");
const TCHAR* UCataclysmAbilitySystemComponent::TriggerHeldSkillAction = TEXT("trigger_held_skill");
const TCHAR* UCataclysmAbilitySystemComponent::TriggerHeldSpellAction = TEXT("trigger_held_spell");
const TCHAR* UCataclysmAbilitySystemComponent::UseNoDamageAction = TEXT("use_no_damage");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownUseNoDamageAction = TEXT("cooldown_use_no_damage");
const TCHAR* UCataclysmAbilitySystemComponent::UseIncreasedDamageAction = TEXT("use_increased_damage");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownUseIncreasedDamageAction =
	TEXT("cooldown_use_increased_damage");
const TCHAR* UCataclysmAbilitySystemComponent::UseHitsAllNearbyAction = TEXT("use_hits_all_nearby");
const TCHAR* UCataclysmAbilitySystemComponent::UseHitsItsUserAction = TEXT("use_hits_its_user");
const TCHAR* UCataclysmAbilitySystemComponent::UseBackfiresAction = TEXT("use_backfires");
const TCHAR* UCataclysmAbilitySystemComponent::ExplodeVictimForOverkillAction =
	TEXT("explode_victim_for_overkill");
const TCHAR* UCataclysmAbilitySystemComponent::BurstSlainForMaximumHealthAction =
	TEXT("burst_slain_for_share_of_maximum_health");
const TCHAR* UCataclysmAbilitySystemComponent::BurstSlainLayingBleedAndPoisonAction =
	TEXT("burst_slain_laying_bleed_and_poison");

bool UCataclysmAbilitySystemComponent::KilledByBleedOrPoison(const FCataclysmDeathNotice& Notice)
{
	// A TICK, WHOSE KILLING TAGS HOLD THE AILMENT IT GRANTS (`FCataclysmLastBlow::KillingTags`). Exact tags, so the
	// bare `Keyword.DoT` parent every tick carries matches neither.
	static const FGameplayTag Bleed =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Bleed")), /*ErrorIfNotFound=*/false);
	static const FGameplayTag Poison =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Poison")), /*ErrorIfNotFound=*/false);
	return Notice.bByDamageOverTime && Notice.KillingTags
		&& ((Bleed.IsValid() && Notice.KillingTags->HasTagExact(Bleed))
			|| (Poison.IsValid() && Notice.KillingTags->HasTagExact(Poison)));
}
const TCHAR* UCataclysmAbilitySystemComponent::OverkillExplosionRadiusMetresStat =
	TEXT("overkill_explosion_radius_metres");
const TCHAR* UCataclysmAbilitySystemComponent::PassBleedLeftToStrongestAction = TEXT("pass_bleed_left_to_strongest");
const TCHAR* UCataclysmAbilitySystemComponent::CriticalNextHitAction = TEXT("next_hit_critical");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownReduceMovementAction = TEXT("cooldown_reduce_movement");
const TCHAR* UCataclysmAbilitySystemComponent::ShieldRechargeStartsAction = TEXT("shield_recharge_starts");
const TCHAR* UCataclysmAbilitySystemComponent::CriticalTwiceOnEvasionAction = TEXT("next_hit_critical_twice");
const TCHAR* UCataclysmAbilitySystemComponent::StrikeTargetAction = TEXT("strike_target");
const TCHAR* UCataclysmAbilitySystemComponent::StrikeStrongestNearAction = TEXT("strike_strongest_near");
const TCHAR* UCataclysmAbilitySystemComponent::StrikeNearestNearAction = TEXT("strike_nearest_near");
const TCHAR* UCataclysmAbilitySystemComponent::DashToStrongestAndStrikeAction = TEXT("dash_to_strongest_and_strike");
const TCHAR* UCataclysmAbilitySystemComponent::DashToStrongestStrikeIfMarkedAction =
	TEXT("dash_to_strongest_strike_if_marked");
const TCHAR* UCataclysmAbilitySystemComponent::MoveToNearestOfTheSlainAction = TEXT("move_to_nearest_of_the_slain");
const TCHAR* UCataclysmAbilitySystemComponent::CriticalStrikeBarrierAction = TEXT("critical_strike_barrier");
const TCHAR* UCataclysmAbilitySystemComponent::AttacksCountedAtFullFervourStat =
	TEXT("attacks_counted_at_full_fervour");
const TCHAR* UCataclysmAbilitySystemComponent::EveryBlowIsCriticalStat = TEXT("every_blow_is_critical");
const TCHAR* UCataclysmAbilitySystemComponent::CritIncreasesToAilmentsStat =
	TEXT("crit_multiplier_increases_to_poison_and_bleed_percent");
const TCHAR* UCataclysmAbilitySystemComponent::InterposeChanceStat = TEXT("interpose_chance");

float UCataclysmAbilitySystemComponent::LethalDoseLentBy(const UCataclysmAbilitySystemComponent* Lender)
{
	const float Share = Lender
		? Lender->StatForSkill(FName(CritIncreasesToAilmentsStat), FGameplayTagContainer(), 0.0f)
		: 0.0f;
	return Share > 0.0f
		? FMath::Max(0.0f, Lender->IncreasesForStat(FName(TEXT("crit_multiplier")), FGameplayTagContainer())) * 100.0f
			* Share / 100.0f
		: 0.0f;
}

AActor* UCataclysmAbilitySystemComponent::MoveBesideTheStrongestNear(AActor* Self, const AActor* Slain,
																	 bool bOwnMarkFirst)
{
	TArray<AActor*> Choices =
		UCataclysmDebuffs::EnemiesNearStrongestFirst(Self, Self, StrongestNearReachCm, {Slain});
	if (bOwnMarkFirst)
	{
		// AND AMONG THE MARKED, AND AMONG THE REST, STILL THE STRONGEST FIRST.
		Choices.StableSort([this](const AActor& A, const AActor& B)
		{
			return HoldsShadowMarkOn(&A) && !HoldsShadowMarkOn(&B);
		});
	}
	for (AActor* Choice : Choices)
	{
		if (UCataclysmMovement::PlaceBesideInSight(Self, Choice))
		{
			return Choice;
		}
	}
	return nullptr;
}
const TCHAR* UCataclysmAbilitySystemComponent::ExecuteTargetAction = TEXT("execute_target");
const TCHAR* UCataclysmAbilitySystemComponent::TemporaryAbsorbAction = TEXT("temporary_absorb");
const TCHAR* UCataclysmAbilitySystemComponent::SmiteNearbyByArmourAction =
	TEXT("smite_nearby_by_armor");
const TCHAR* UCataclysmAbilitySystemComponent::SmiteNearbyByHitAction =
	TEXT("smite_nearby_by_hit");
const TCHAR* UCataclysmAbilitySystemComponent::SmiteNearbyOfMaximumHealthAction =
	TEXT("smite_nearby_of_max_health");
const TCHAR* UCataclysmAbilitySystemComponent::SmiteNearbyOfRecentDamageTakenAction =
	TEXT("smite_nearby_of_recent_damage_taken");
const TCHAR* UCataclysmAbilitySystemComponent::SmiteLineByHitAction = TEXT("smite_line_by_hit");

float UCataclysmAbilitySystemComponent::FervourSpentRecently() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return -1.0f;
	}
	const float Now = World->GetTimeSeconds();
	float Sum = 0.0f;
	for (const TPair<float, float>& Spent : RecentFervourSpent)
	{
		if (Now - Spent.Key <= 5.0f)
		{
			Sum += Spent.Value;
		}
	}
	return Sum;
}

void UCataclysmAbilitySystemComponent::NoteDamageTakenAmount(float Amount)
{
	const UWorld* World = GetWorld();
	if (!World || Amount <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	RecentDamageTaken.RemoveAll([Now](const TPair<float, float>& Taken)
	{
		return Now - Taken.Key > RecentDamageTakenSeconds;
	});
	RecentDamageTaken.Emplace(Now, Amount);
}

float UCataclysmAbilitySystemComponent::DamageTakenRecently() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	float Sum = 0.0f;
	for (const TPair<float, float>& Taken : RecentDamageTaken)
	{
		if (Now - Taken.Key <= RecentDamageTakenSeconds)
		{
			Sum += Taken.Value;
		}
	}
	return Sum;
}
const TCHAR* UCataclysmAbilitySystemComponent::StrikeTargetOfMaximumHealthAction =
	TEXT("strike_target_of_max_health");
const TCHAR* UCataclysmAbilitySystemComponent::NextAttackBonusOfArmourAction =
	TEXT("next_attack_bonus_of_armor");
const TCHAR* UCataclysmAbilitySystemComponent::CooldownReduceAllPercentAction =
	TEXT("cooldown_reduce_all_percent");
const TCHAR* UCataclysmAbilitySystemComponent::StrikeTargetOfTargetMissingHealthAction =
	TEXT("strike_target_of_target_missing_health");
const TCHAR* UCataclysmAbilitySystemComponent::KnockBackTargetAction =
	TEXT("knock_back_target");
const TCHAR* UCataclysmAbilitySystemComponent::OwnStacksRemovedAction =
	TEXT("own_stacks_removed");
const TCHAR* UCataclysmAbilitySystemComponent::NextRetaliationMoreAction =
	TEXT("next_retaliation_more");
const TCHAR* UCataclysmAbilitySystemComponent::FervourPerPercentOfMaxHealthLeechedAction =
	TEXT("fervour_per_percent_of_max_health_leeched");
const TCHAR* UCataclysmAbilitySystemComponent::FervourOfFrenzyDrainSecondsAction = TEXT("fervour_of_frenzy_drain_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::RetaliationBurstOnKillAction = TEXT("retaliation_burst_on_kill");
const TCHAR* UCataclysmAbilitySystemComponent::EchoStrikeLaterAction = TEXT("echo_strike_later");
const TCHAR* UCataclysmAbilitySystemComponent::EchoHitLaterAction = TEXT("echo_hit_later");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetsPulledToPlacedAction = TEXT("gadgets_pulled_to_placed");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetEmpoweredAction = TEXT("gadget_empowered");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetOverclockedAction = TEXT("gadget_overclocked");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetExplodesAction = TEXT("gadget_explodes_for_share_of_maximum_health");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetsAttackHitEnemyAction = TEXT("gadgets_attack_hit_enemy");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetMoveCooldownCutAction = TEXT("gadget_move_cooldown_cut");
const TCHAR* UCataclysmAbilitySystemComponent::CastEarthquakeByFervourAction = TEXT("cast_earthquake_by_fervour");
const TCHAR* UCataclysmAbilitySystemComponent::ColossusSkillRow = TEXT("War_Warhammer_Heavy");

float UCataclysmAbilitySystemComponent::ColossusShare(float EmptySharePercent) const
{
	const float Empty = FMath::Clamp(EmptySharePercent / 100.0f, 0.0f, 1.0f);
	if (!GetSet<UCataclysmClassResourceAttributeSet>())
	{
		return 1.0f;
	}
	const float Maximum = GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
	const float Full = Maximum > 0.0f ? FMath::Clamp(FervourCountedAsHeld() / Maximum, 0.0f, 1.0f) : 0.0f;
	return Empty + (1.0f - Empty) * Full;
}

bool UCataclysmAbilitySystemComponent::CastEarthquakeByFervour(float EmptySharePercent)
{
	AActor* Self = GetAvatarActor();
	UWorld* World = GetWorld();
	if (!Self || !World)
	{
		return false;
	}
	const float Share = ColossusShare(EmptySharePercent);
	const FVector Landing = Self->GetActorLocation();
	const TWeakObjectPtr<AActor> Caster(Self);
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [Caster, Landing, Share]()
	{
		AActor* const Player = Caster.Get();
		FCataclysmWeaponSkill Earthquake;
		if (!Player || UCataclysmSkillEffects::IsDead(Player)
			|| !UCataclysmTriggeredSkill::FindSkillRowNamed(FName(ColossusSkillRow), TEXT("War"), Earthquake))
		{
			return;
		}
		UCataclysmTriggeredSkill::Trigger(Player, Earthquake, Landing, /*DamageShare=*/Share, /*bPaysCost=*/false,
										  /*CastFrom=*/&Landing, /*CastBy=*/nullptr, /*RadiusShare=*/Share);
	}));
	return true;
}

const TCHAR* UCataclysmAbilitySystemComponent::TrapLastSurpriseStat = TEXT("trap_last_surprise");

void UCataclysmAbilitySystemComponent::NoteTrapDamageDealt(float Amount)
{
	const UWorld* World = GetWorld();
	if (!World || Amount <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	RecentTrapDamage.RemoveAll([Now](const TPair<float, float>& Each)
	{
		return Now - Each.Key > LastSurpriseWindowSeconds;
	});
	RecentTrapDamage.Emplace(Now, Amount);
}

float UCataclysmAbilitySystemComponent::TrapDamageDealtWithin(float Seconds) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	float Total = 0.0f;
	for (const TPair<float, float>& Each : RecentTrapDamage)
	{
		if (Now - Each.Key <= Seconds)
		{
			Total += Each.Value;
		}
	}
	return Total;
}

bool UCataclysmAbilitySystemComponent::ArmLastSurprise(const AActor* Trap)
{
	const UWorld* World = GetWorld();
	if (!World || !Trap || StatForSkill(FName(TrapLastSurpriseStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	if (LastSurpriseReadyAtSeconds >= 0.0f && Now < LastSurpriseReadyAtSeconds)
	{
		return false;
	}
	const float Total = TrapDamageDealtWithin(LastSurpriseWindowSeconds);
	if (Total <= 0.0f)
	{
		return false;
	}
	LastSurpriseTrap = Trap;
	LastSurpriseTotal = Total;
	LastSurpriseEndsAtSeconds = Now + LastSurpriseBlowSeconds;
	LastSurpriseReadyBefore = LastSurpriseReadyAtSeconds;
	LastSurpriseReadyAtSeconds = Now + LastSurpriseEverySeconds;
	LastSurpriseStruck.Reset();
	return true;
}

void UCataclysmAbilitySystemComponent::DisarmLastSurprise()
{
	LastSurpriseTrap.Reset();
	LastSurpriseTotal = 0.0f;
	LastSurpriseReadyAtSeconds = LastSurpriseReadyBefore;
}

float UCataclysmAbilitySystemComponent::TakeLastSurpriseFor(TWeakObjectPtr<const AActor> Trap, const AActor* Target)
{
	const UWorld* World = GetWorld();
	if (!World || !Target || LastSurpriseTotal <= 0.0f || LastSurpriseTrap.IsExplicitlyNull() || Trap != LastSurpriseTrap
		|| World->GetTimeSeconds() > LastSurpriseEndsAtSeconds || LastSurpriseStruck.Contains(Target))
	{
		return 0.0f;
	}
	LastSurpriseStruck.Add(Target);
	return LastSurpriseTotal;
}

void UCataclysmAbilitySystemComponent::CutNextGadgetMoveCooldown(float Seconds)
{
	const UWorld* World = GetWorld();
	if (!World || Seconds <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	bool bCut = false;
	for (TPair<ECataclysmAbilitySlot, float>& Ready : SkillGadgetMoveReadyAtSeconds)
	{
		if (Ready.Value > Now)
		{
			Ready.Value = FMath::Max(Now, Ready.Value - Seconds);
			bCut = true;
		}
	}
	// AND A MOVE MADE WITH A SKILL THAT PLACES MACHINES, whose cooldown is the skill's own (2026-12-21). The keys are read
	// first and shortened after, because one that ends changes the record read here.
	FGameplayTagContainer Moving;
	for (const TPair<ECataclysmAbilitySlot, FSkillCharges>& Each : SkillCharges)
	{
		if (Each.Value.bBegunByAGadgetMove)
		{
			Moving.AddTag(UCataclysmSkillSlots::CooldownTag(Each.Key));
		}
	}
	bCut |= ShortenRunningCooldowns(Moving, Seconds, /*bShare=*/false) > 0;
	// NONE RUNS: THE NEXT MOVE'S IS CUT, as "your next gadget move" reads (a judgement of window 2).
	if (!bCut)
	{
		PendingGadgetMoveCooldownCut += Seconds;
	}
}

void UCataclysmAbilitySystemComponent::NoteGadgetMoveBeganCooldown(ECataclysmAbilitySlot Slot)
{
	const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
	if (!Tag.IsValid() || !HasMatchingGameplayTag(Tag))
	{
		return;
	}
	SkillCharges.FindOrAdd(Slot).bBegunByAGadgetMove = true;
	const float Held = PendingGadgetMoveCooldownCut;
	PendingGadgetMoveCooldownCut = 0.0f;
	ShortenRunningCooldowns(FGameplayTagContainer(Tag), Held, /*bShare=*/false);
}

void UCataclysmAbilitySystemComponent::QueueGadgetShot(ACataclysmMinion* Gadget, AActor* Enemy, float DamageMultiplier)
{
	if (!IsValid(Gadget) || !IsValid(Enemy) || UCataclysmSkillEffects::IsDead(Enemy) || DamageMultiplier <= 0.0f)
	{
		return;
	}
	FQueuedGadgetShotAtTrapEnemy& Queued = QueuedGadgetShotsAtTrapEnemies.AddDefaulted_GetRef();
	Queued.Gadget = Gadget;
	Queued.Enemy = Enemy;
	Queued.DamageMultiplier = DamageMultiplier;
}

bool UCataclysmAbilitySystemComponent::IsEmpowermentFree(const AActor* Gadget)
{
	const UWorld* World = GetWorld();
	if (!World || !Gadget)
	{
		return false;
	}
	if (FreeEmpowerGadget.Get() == Gadget)
	{
		return true;
	}
	const float Every = StatForSkill(FName(ACataclysmMinion::GadgetEmpowerFreeEverySecondsStat),
									 FGameplayTagContainer(), 0.0f);
	const float Now = World->GetTimeSeconds();
	if (Every <= 0.0f || (NextFreeEmpowerAtSeconds >= 0.0f && Now < NextFreeEmpowerAtSeconds))
	{
		return false;
	}
	NextFreeEmpowerAtSeconds = Now + Every;
	FreeEmpowerGadget = Gadget;
	return true;
}
const TCHAR* UCataclysmAbilitySystemComponent::NextAttackBonusOfBlockedDamageAction =
	TEXT("next_attack_bonus_of_blocked_damage");
const TCHAR* UCataclysmAbilitySystemComponent::NextAttackBonusOfRetaliationDealtAction =
	TEXT("next_attack_bonus_of_retaliation_dealt");
const TCHAR* UCataclysmAbilitySystemComponent::BloodForBloodReflectPercentStat = TEXT("blood_for_blood_reflect_percent");

void UCataclysmAbilitySystemComponent::ReflectBloodForBlood(float Taken, AActor* Attacker)
{
	AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!Self || !Attacker || Attacker == Self || Taken <= 0.0f)
	{
		return;
	}
	float Percent = StatForSkill(FName(BloodForBloodReflectPercentStat), FGameplayTagContainer(), 0.0f);
	if (Percent <= 0.0f)
	{
		return;
	}
	const float Held = FervourCountedAsHeld();
	const float Most = GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
	if (Most > 0.0f)
	{
		Percent += FMath::FloorToFloat(FMath::Clamp(Held / Most * 100.0f, 0.0f, 100.0f) / 2.0f);
	}
	Percent = FMath::Min(Percent, 100.0f);
	FCataclysmHitDelivery Reflected;
	Reflected.bIsRetaliation = true;
	Reflected.bCannotBeMitigated = true;
	Reflected.bCannotBeEvaded = true;
	// AND THE FOUR A RETURNED BLOW CARRIES, as retaliation's payment and a reflected block do (ruled 2026-12-03, A):
	// never retaliated against, never a critical strike, no weapon sub-type, never a leech.
	Reflected.bCannotBeRetaliatedAgainst = true;
	Reflected.bCannotCriticallyStrike = true;
	Reflected.bCarriesNoWeaponSubType = true;
	Reflected.bCannotLeech = true;
	UCataclysmSkillEffects::ApplyDirectDamage(Self, Attacker, Taken * Percent / 100.0f, Reflected);
}

void UCataclysmAbilitySystemComponent::HoldAnEchoOfThisHit(const AActor* Target, float Share, float AfterSeconds,
															const FGameplayTagContainer* EventTags,
															const UCataclysmSkillTemplate* SeenAs, float PassesOnWithinCm, FName OpensAs,
															FName DrawnAsType)
{
	const UWorld* World = GetWorld();
	if (!World || !Target || Share <= 0.0f)
	{
		return;
	}
	FPendingEcho Echo;
	Echo.Target = const_cast<AActor*>(Target);
	Echo.DueAtSeconds = World->GetTimeSeconds() + FMath::Max(0.0f, AfterSeconds);
	Echo.SentShare = Share;
	Echo.bCritical = HitBeingAnnouncedCritical == 1;
	Echo.CritMultiplier = Echo.bCritical ? HitBeingAnnouncedCritMultiplier : 0.0f;
	Echo.SeenAs = SeenAs;
	if (EventTags)
	{
		Echo.Tags = *EventTags;
	}
	Echo.PassesOnWithinCm = PassesOnWithinCm;
	Echo.LastSeenAt = Target->GetActorLocation();
	Echo.OpensAs = OpensAs;
	Echo.DrawnAsType = DrawnAsType;
	PendingEchoes.Add(Echo);
	// THE WOUND CLOSES, and is seen on the enemy until then. Not on one this very hit killed.
	if (const AActor* const Self = GetAvatarActor(); Self && !OpensAs.IsNone() && !UCataclysmSkillEffects::IsDead(Target))
	{
		FCataclysmVisualPlace Wound;
		Wound.At = Target->GetActorLocation();
		Wound.Toward = Self->GetActorLocation();
		Wound.Body = Target;
		Wound.Seconds = AfterSeconds;
		FCataclysmSkillVisuals::Play(Self, OpensAs, ECataclysmVisualMoment::WoundShuts, DrawnAsType, Wound);
	}
}

void UCataclysmAbilitySystemComponent::RepeatThisHitLater(const AActor* Target, const FGameplayTagContainer* EventTags)
{
	if (bStrikingAnEcho)
	{
		return;
	}
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		const UCataclysmSkillTemplate* Running =
			Spec.IsActive() ? Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance()) : nullptr;
		if (Running && Running->Shape() == ECataclysmSkillShape::SelfBuff && Running->Params.HitsAgainPercent > 0.0f)
		{
			HoldAnEchoOfThisHit(Target, HitBeingAnnouncedSent * Running->Params.HitsAgainPercent / 100.0f,
								Running->Params.HitsAgainAfterSeconds, EventTags, /*SeenAs=*/nullptr,
								Running->FromWornRows(UCataclysmSelfBuffSkill::HitsAgainPassesOnWithinMetresStat) * 100.0f,
								Running->LooksAs(), Running->TypeItsEffectsAreDrawnAs());
		}
	}
}

void UCataclysmAbilitySystemComponent::BindTogether(const TArray<AActor*>& Members, float Seconds, float Percent,
													FName Named, FName LooksAs, FName DrawnAsType)
{
	const UWorld* World = GetWorld();
	if (!World || Members.Num() < 2 || Seconds <= 0.0f || Percent <= 0.0f)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	FBoundTogether Bond;
	Bond.EndsAtSeconds = Now + Seconds;
	Bond.Percent = Percent;
	Bond.Named = Named;
	Bond.LooksAs = LooksAs;
	Bond.DrawnAsType = DrawnAsType;
	for (AActor* Each : Members)
	{
		// OUT OF ANY EARLIER BOND, which goes on between those left in it.
		for (FBoundTogether& Earlier : Bonds)
		{
			Earlier.Members.Remove(Each);
		}
		Bond.Members.Add(Each);
	}
	// WHAT SHOWED THE EARLIER ONES GOES FIRST, so that nobody wears two.
	ShowTheBonds();
	for (AActor* Each : Members)
	{
		if (TArray<TWeakObjectPtr<UObject>> Its = FCataclysmSkillVisuals::BeginLasting(Each, LooksAs, DrawnAsType, ECataclysmVisualMoment::Cursed);
			!Its.IsEmpty())
		{
			Bond.Shown.Add(Each, MoveTemp(Its));
		}
	}
	if (!Bond.Shown.IsEmpty())
	{
		World->GetTimerManager().SetTimer(BondsShownTimer, this, &UCataclysmAbilitySystemComponent::ShowTheBonds, 0.2f, /*bLoop=*/true);
	}
	Bonds.Add(MoveTemp(Bond));
}

void UCataclysmAbilitySystemComponent::ShowTheBonds()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	bool bAnyShown = false;
	for (FBoundTogether& Bond : Bonds)
	{
		int32 Living = 0;
		for (const TWeakObjectPtr<AActor>& Each : Bond.Members)
		{
			Living += Each.IsValid() && !UCataclysmSkillEffects::IsDead(Each.Get()) ? 1 : 0;
		}
		const bool bHolds = Bond.EndsAtSeconds > Now && Living > 1;
		for (auto It = Bond.Shown.CreateIterator(); It; ++It)
		{
			if (!bHolds || !It.Key().IsValid() || !Bond.Members.Contains(It.Key()) || UCataclysmSkillEffects::IsDead(It.Key().Get()))
			{
				FCataclysmSkillVisuals::EndLasting(It.Value());
				It.RemoveCurrent();
			}
		}
		bAnyShown |= !Bond.Shown.IsEmpty();
	}
	Bonds.RemoveAll([Now](const FBoundTogether& Each) { return Each.EndsAtSeconds <= Now; });
	if (!bAnyShown)
	{
		World->GetTimerManager().ClearTimer(BondsShownTimer);
	}
}

void UCataclysmAbilitySystemComponent::PassOnToTheBound(const AActor* Struck, float Damage)
{
	const UWorld* World = GetWorld();
	AActor* const Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!World || !Self || !Struck || Damage <= 0.0f)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	FBoundTogether* const Found = Bonds.FindByPredicate([Struck, Now](const FBoundTogether& Each)
	{
		return Each.EndsAtSeconds > Now
			&& Each.Members.ContainsByPredicate([Struck](const TWeakObjectPtr<AActor>& Who) { return Who.Get() == Struck; });
	});
	if (!Found)
	{
		return;
	}
	// WHERE IT GOES IS SEEN FIRST, while everybody is still there, and at most so often on each.
	for (const TWeakObjectPtr<AActor>& Each : Found->Members)
	{
		const AActor* const Other = Each.Get();
		if (!Other || Other == Struck || UCataclysmSkillEffects::IsDead(Other))
		{
			continue;
		}
		double* const Lit = Found->LitAtSeconds.Find(Each);
		if (Lit && Now - *Lit < PassedOnIsShownEverySeconds)
		{
			continue;
		}
		Found->LitAtSeconds.Add(Each, Now);
		FCataclysmVisualPlace Place;
		Place.At = Struck->GetActorLocation();
		Place.Toward = Other->GetActorLocation();
		Place.Body = Other;
		FCataclysmSkillVisuals::Play(Self, Found->LooksAs, ECataclysmVisualMoment::HandedOn, Found->DrawnAsType, Place);
	}
	// A COPY: a death below may set off what binds others.
	const FBoundTogether Bond = *Found;
	for (const TWeakObjectPtr<AActor>& Each : Bond.Members)
	{
		AActor* const Other = Each.Get();
		if (Other && Other != Struck && !UCataclysmSkillEffects::IsDead(Other))
		{
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, Damage * Bond.Percent / 100.0f,
													  FCataclysmHitDelivery::NotAHit(Bond.Named));
		}
	}
}

void UCataclysmAbilitySystemComponent::StrikeDueEchoes()
{
	const UWorld* World = GetWorld();
	AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!World || PendingEchoes.IsEmpty())
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	TArray<FPendingEcho> Due;
	for (int32 Index = PendingEchoes.Num() - 1; Index >= 0; --Index)
	{
		const AActor* Awaited = PendingEchoes[Index].Target.Get();
		if (Awaited && !UCataclysmSkillEffects::IsDead(Awaited))
		{
			PendingEchoes[Index].LastSeenAt = Awaited->GetActorLocation();
		}
		// ONE THAT PASSES ON WAITS OUT ITS TIME, whether or not its first target is still there.
		if ((!Awaited && PendingEchoes[Index].PassesOnWithinCm <= 0.0f) || PendingEchoes[Index].DueAtSeconds <= Now)
		{
			Due.Add(PendingEchoes[Index]);
			PendingEchoes.RemoveAt(Index);
		}
	}
	for (int32 Index = Due.Num() - 1; Index >= 0; --Index)
	{
		AActor* Target = Due[Index].Target.Get();
		const AActor* const First = Target;
		if (Self && Due[Index].PassesOnWithinCm > 0.0f && (!Target || UCataclysmSkillEffects::IsDead(Target)))
		{
			// NEAREST FIRST, as the search answers, and it answers the living.
			const TArray<AActor*> Near = UCataclysmTargeting::FindEnemiesInSphere(
				GetWorld(), Self, Due[Index].LastSeenAt, Due[Index].PassesOnWithinCm, /*MaxTargets=*/1);
			Target = Near.IsEmpty() ? nullptr : Near[0];
		}
		if (!Self || !Target || UCataclysmSkillEffects::IsDead(Target))
		{
			continue;
		}
		// AT DEPTH ONE, SO THE HIT IT RAISES FIRES NO ROW, and marked, so the hit notice pays no Fervour for it.
		TGuardValue<int32> NoRows(PoolActionDepth, PoolActionDepth + 1);
		TGuardValue<bool> Echoing(bStrikingAnEcho, true);
		// A SKILL'S OWN SECOND BLOW, Shield Bash's and Flaying Lash's, is seen as its first was: the clang, the crack (the coordinating session,
		// 2026-12-23). Any other echo is THE GHOST OF A BLADE, where the damage type has one, in place of the general burst.
		const UCataclysmSkillTemplate* const Again = Due[Index].SentShare > 0.0f ? Due[Index].SeenAs.Get() : nullptr;
		const bool bAsItsSkill = Again && Again->ShowsWhomItStrikes();
		// AND HOLLOW EDGE'S IS ITS WOUND THAT OPENS AGAIN, on the same enemy or on the one it went over to.
		const bool bOpensAgain = !bAsItsSkill && FCataclysmSkillVisuals::HasFor(Due[Index].OpensAs, ECataclysmVisualMoment::OpensAgain);
		if (bOpensAgain)
		{
			FCataclysmVisualPlace Wound;
			Wound.At = Target->GetActorLocation();
			Wound.Toward = Self->GetActorLocation();
			Wound.Body = Target;
			Wound.bByItself = Target != First;
			Wound.StruckFrom = Due[Index].LastSeenAt;
			FCataclysmSkillVisuals::Play(Self, Due[Index].OpensAs, ECataclysmVisualMoment::OpensAgain, Due[Index].DrawnAsType, Wound);
		}
		const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(bAsItsSkill || bOpensAgain || FCataclysmSkillVisuals::PlayForAnyStrike(
			Self, ECataclysmVisualMoment::Phantom, Target->GetActorLocation(), Self->GetActorLocation(), 0.0f, Target), Target);
		FCataclysmHitDelivery Echo;
		Echo.bIsARowsAnswerToAnEvent = true;
		// AN `echo_hit_later`: THE SHARE OF WHAT ITS HIT SENT, AS A DIRECT BLOW. Flaying Lash's second crack (WAR-WHP-H-4,
		// ruled 2026-12-10). Damage only, as Crossfire's repeat is: it lays no ailment and no effect (J2). It cannot leech
		// and cannot be retaliated against (J3). IT COPIES ITS HIT'S CRITICAL STRIKE (J1c): the share was taken before
		// any critical strike multiplied the hit, so the echo of a critical hit is a certain critical strike, at the
		// multiplier a direct blow is given, and the echo of a plain one cannot be critical. The event's tags only NAME
		// the blow as the skill's on its hit and death notices; they do not price it.
		if (Due[Index].SentShare > 0.0f)
		{
			Echo.bCannotLeech = true;
			Echo.bCannotBeRetaliatedAgainst = true;
			Echo.bCertainCritical = Due[Index].bCritical;
			// AND AT THE MULTIPLIER ITS HIT WAS DEALT AT, issue #3258 (ruled 2026-12-11, Option 2), so the echo of a
			// critical crack is its share of that crack's critical strike. Asked again for this direct blow, the
			// multiplier would miss every row scoped to `Type.Melee`, which a direct blow does not carry.
			Echo.CarriedCritMultiplier = Due[Index].bCritical ? Due[Index].CritMultiplier : 0.0f;
			Echo.bCannotCriticallyStrike = !Due[Index].bCritical;
			Echo.SkillTagsWithNoSkill = &Due[Index].Tags;
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Target, Due[Index].SentShare, Echo, &Resolved);
			if (bAsItsSkill && Resolved.Landed() > 0.0f)
			{
				Again->DrawWhomAnAddedStrikeHit({Target}, Self->GetActorLocation());
			}
			continue;
		}
		UCataclysmSkillEffects::ApplyHit(Self, Target, Due[Index].Percent, Due[Index].Tags, Echo);
	}
}

void UCataclysmAbilitySystemComponent::StrikeSettingOffNothing(AActor* Target, float Damage, FName BlowName)
{
	AActor* const Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!Self || !Target || Damage <= 0.0f)
	{
		return;
	}
	// AS AN ECHO IS STRUCK (`StrikeDueEchoes`): at depth one, so no row acts on the hit or on its kill, and marked, so what
	// listens to this character's hits raises no event and pays no Fervour for it.
	TGuardValue<int32> NoRows(PoolActionDepth, PoolActionDepth + 1);
	TGuardValue<bool> Echoing(bStrikingAnEcho, true);
	FCataclysmHitDelivery Strike;
	Strike.bIsARowsAnswerToAnEvent = true;
	Strike.bCannotCriticallyStrike = true;
	Strike.bCarriesNoWeaponSubType = true;
	Strike.bCarriesNoAilmentChance = true;
	Strike.bCannotLeech = true;
	Strike.bCannotBeRetaliatedAgainst = true;
	Strike.BlowName = BlowName;
	UCataclysmSkillEffects::ApplyDirectDamage(Self, Target, Damage, Strike);
}

const TCHAR* UCataclysmAbilitySystemComponent::ExecuteNearbyBelowAction =
	TEXT("execute_nearby_below");
const TCHAR* UCataclysmAbilitySystemComponent::RetaliationPulseAction =
	TEXT("retaliation_pulse");
const TCHAR* UCataclysmAbilitySystemComponent::FrenzyChainAction =
	TEXT("frenzy_chain");
const TCHAR* UCataclysmAbilitySystemComponent::TauntEnemiesNearTrapAction =
	TEXT("taunt_enemies_near_trap");
const TCHAR* UCataclysmAbilitySystemComponent::CounterfireAction =
	TEXT("counterfire");
const TCHAR* UCataclysmAbilitySystemComponent::CopyLastTrapAction =
	TEXT("copy_last_trap");
const TCHAR* UCataclysmAbilitySystemComponent::CrossfireAction =
	TEXT("crossfire");
const TCHAR* UCataclysmAbilitySystemComponent::ScrapMineAction =
	TEXT("scrap_mine");
const TCHAR* UCataclysmAbilitySystemComponent::TitanfallAction =
	TEXT("titanfall");
const TCHAR* UCataclysmAbilitySystemComponent::BlowToDeviceChancePerDeviceStat =
	TEXT("blow_to_device_chance_per_device");

static TAutoConsoleVariable<float> CVarLightningRodRoll(
	TEXT("Cataclysm.LightningRodRoll"), -1.0f,
	TEXT("Pins the 0-100 roll Lightning Rod makes to send a blow to a device instead. Negative rolls for real."),
	ECVF_Default);

namespace
{
	/** The event a health crossing raises. Issue #1833 group D part 2. */
	const FName HealthFallsBelowEvent(TEXT("health_falls_below"));

	/** The event a move of an enemy raises: `UCataclysmAbilitySystemComponent::NoteEnemyMoved`. */
	const FName EnemyMovedEvent(TEXT("enemy_moved"));

	/** The length of time an `enemy_moved` row's Event Value counts enemies in: "at most 5 enemies A SECOND". */
	constexpr float EnemyMovedRowCountsSeconds = 1.0f;
}

float UCataclysmAbilitySystemComponent::HealthPercentNow() const
{
	return UCataclysmHealthDebt::HealthCountedPercent(this);
}

bool UCataclysmAbilitySystemComponent::EventThresholdCrossed(
	const FCataclysmPoolAction& Action, float EventAmount) const
{
	// "10 OR MORE FERVOUR AT ONCE": a row on `fervour_spent` with an Event Value acts only when that much or more was
	// spent by the one payment. With none it acts on every spend. The Death trees' slice C3a (2026-11-25).
	if (Action.Event == FName(TEXT("fervour_spent")))
	{
		return Action.EventValue <= 0.0f || EventAmount >= Action.EventValue;
	}
	// "AN ENEMY THAT DIES WITHIN 6 METRES OF YOU": a row on `nearby_death` reaches its Event Value in metres, and 3 with
	// none, which is where every such row stood before rows could say. The event carries the death's distance. Gathered
	// Souls, the Soul Collector keystone rework (issue #2951, 2026-11-27).
	if (Action.Event == FName(TEXT("nearby_death")))
	{
		return EventAmount <= (Action.EventValue > 0.0f ? Action.EventValue : NearbyDeathDefaultMetres);
	}
	// "FOR AT MOST 5 ENEMIES A SECOND": a row on `enemy_moved` with an Event Value acts for that many enemies in any one
	// second, and with none for every enemy. The Singularity's Slingshot (2026-12-21).
	if (Action.Event == EnemyMovedEvent && Action.EventValue > 0.0f)
	{
		const UWorld* World = GetWorld();
		const TArray<float>* ActedAt = EnemyMovedRowActedAtSeconds.Find(Action.ResetKey);
		if (!World || !ActedAt)
		{
			return true;
		}
		int32 InTheLastSecond = 0;
		for (const float At : *ActedAt)
		{
			InTheLastSecond += World->GetTimeSeconds() - At < EnemyMovedRowCountsSeconds ? 1 : 0;
		}
		return InTheLastSecond < FMath::RoundToInt32(Action.EventValue);
	}
	if (Action.Event != HealthFallsBelowEvent)
	{
		return true;
	}
	return Action.EventValue > 0.0f && EventAmount >= Action.EventValue
		&& HealthPercentNow() >= 0.0f && HealthPercentNow() < Action.EventValue;
}

void UCataclysmAbilitySystemComponent::NoteEnemyMovedRowActed(const FCataclysmPoolAction& Action)
{
	const UWorld* World = GetWorld();
	if (!World || Action.Event != EnemyMovedEvent || Action.EventValue <= 0.0f)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	TArray<float>& ActedAt = EnemyMovedRowActedAtSeconds.FindOrAdd(Action.ResetKey);
	ActedAt.RemoveAll([Now](float At) { return Now - At >= EnemyMovedRowCountsSeconds; });
	ActedAt.Add(Now);
}

void UCataclysmAbilitySystemComponent::NoteHealthForCrossing()
{
	const float Now = HealthPercentNow();
	const float Before = LastHealthPercentNoted;
	// NOTED FIRST, so a heal a row makes while this event is handled is seen as
	// the next starting point rather than as the drop being handled again.
	LastHealthPercentNoted = Now;
	if (Now < 0.0f || Before < 0.0f || Now >= Before)
	{
		return;
	}
	ActOnEvent(FName(TEXT("health_falls_below")), /*EventTags=*/nullptr,
			   /*EventAmount=*/Before, /*bLanded=*/true);
}

bool UCataclysmAbilitySystemComponent::SavesLethalBlowByCrossing(
	float HealthPercentBefore) const
{
	// ONLY WHEN THE HEAL CAN RESTORE SOMETHING, a labelled judgement ruled
	// 2026-10-01: the save exists because of the heal. The heal goes through
	// `TopUp`, which stops at `HealthHealingCeiling`, so with a ceiling at or
	// below the one point the save would leave, the wearer would survive on one
	// health and be healed by nothing.
	if (UCataclysmRegeneration::HealthHealingCeiling(*this) <= 1.0f)
	{
		return false;
	}
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		const bool bHeals = Action.Pool == FName(TEXT("health")) && Action.Percent > 0.0f
			&& !Action.bHealthCap && !Action.bRandomDamageOverTime && !Action.bCleanse
			&& Action.StackKey.IsNone() && Action.NextUseKey.IsNone()
			&& Action.PlacedKey.IsNone() && Action.NthKind == ECataclysmEveryNth::None
			&& Action.CooldownReset == ECataclysmCooldownReset::None
			&& Action.CooldownReduce == ECataclysmCooldownReset::None;
		// A HEAL SIZED BY FERVOUR SPENT RESTORES NOTHING WITHOUT FERVOUR, so it saves nothing then, for the reason
		// above: Last Resort, the owner's Bulwark tree edit (2026-12-21).
		const bool bHasSomethingToSpend = Action.Base != ECataclysmPoolActionBase::ForEachFervourHeldSpent
			|| (GetSet<UCataclysmClassResourceAttributeSet>()
				&& GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()) > 0.0f);
		if (Action.Event == HealthFallsBelowEvent && bHeals && Action.EventValue > 0.0f && bHasSomethingToSpend
			&& HealthPercentBefore >= Action.EventValue && TriggerReady(Action)
			&& PoolActionAllowed(Action, nullptr))
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmAbilitySystemComponent::CountTowardTheNextSecond(float StepSeconds)
{
	SecondsTowardTheNext += FMath::Max(0.0f, StepSeconds);
	if (SecondsTowardTheNext < 1.0f - KINDA_SMALL_NUMBER)
	{
		return false;
	}
	SecondsTowardTheNext = FMath::Max(0.0f, SecondsTowardTheNext - 1.0f);
	return true;
}

bool UCataclysmAbilitySystemComponent::TriggerCoolingDown(FName TriggerKey) const
{
	const UWorld* World = GetWorld();
	const float* ReadyAt = TriggerReadyAtSeconds.Find(TriggerKey);
	return World && ReadyAt && World->GetTimeSeconds() < *ReadyAt;
}

bool UCataclysmAbilitySystemComponent::TriggerReady(const FCataclysmPoolAction& Action) const
{
	return Action.TriggerCooldownSeconds <= 0.0f || Action.TriggerKey.IsNone()
		|| !TriggerCoolingDown(Action.TriggerKey);
}

void UCataclysmAbilitySystemComponent::NoteTriggerFired(const FCataclysmPoolAction& Action)
{
	StartWait(Action.TriggerKey, Action.TriggerCooldownSeconds);
}

void UCataclysmAbilitySystemComponent::StartWait(FName TriggerKey, float Seconds)
{
	const UWorld* World = GetWorld();
	if (World && Seconds > 0.0f && !TriggerKey.IsNone())
	{
		TriggerReadyAtSeconds.Add(TriggerKey, World->GetTimeSeconds() + Seconds);
	}
}

int32 UCataclysmAbilitySystemComponent::ReduceCooldowns(const FCataclysmPoolAction& Action,
													   const FGameplayTagContainer* EventTags)
{
	const UWorld* World = GetWorld();
	if (!World || Action.Percent <= 0.0f)
	{
		return 0;
	}
	FGameplayTagContainer Reducing;
	if (Action.CooldownReduce == ECataclysmCooldownReset::All)
	{
		for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
		{
			const FGameplayTag Cooldown = UCataclysmSkillSlots::CooldownTag(Slot);
			if (Cooldown.IsValid())
			{
				Reducing.AddTag(Cooldown);
			}
		}
	}
	if (Action.CooldownReduce == ECataclysmCooldownReset::All && !Action.bCooldownReduceShare)
	{
		// AND THE KEPT COOLDOWN OF EVERY SKILL OFF THE KEYS, by the same seconds. Issue #2528. NOT FOR A SHARE (the War
		// trees' engine slice E2): Apex Predator reduces the cooldowns running on the keys.
		ShortenCooldownsOffTheKeys(Action.Percent);
	}
	else if (Action.CooldownReduce == ECataclysmCooldownReset::Heavy)
	{
		// THE SKILL MADE FOR THE HEAVY SLOT, ON WHICHEVER KEY IT SITS (O1, issue #837 layer 3).
		Reducing.AppendTags(CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Heavy));
	}
	// AND THE MOVEMENT SKILL'S, the Death trees' slice C6a (2026-11-25): Find the Rhythm, and Sidestep until the Shadow
	// tree's slice S3 (2026-12-20) removed it.
	else if (Action.CooldownReduce == ECataclysmCooldownReset::Movement)
	{
		Reducing.AppendTags(CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Movement));
	}
	else if (Action.CooldownReduce == ECataclysmCooldownReset::Others)
	{
		// EVERY SKILL BUT THE ONE THAT RAISED THE EVENT, ON WHICHEVER KEY EACH SITS: Turn of the Wheel, "takes 1 second
		// off the cooldowns of your skills that did not spend it". The Death trees' slice C3b. Read off the event's
		// `Slot.*` tag, as a reset of every other reads it.
		//
		// A SPEND NAMING NO SKILL LEAVES NOTHING OUT, ruled by the coordinating session on 2026-11-25: none of the
		// skills spent it. Bound Offering's reserve held for a warhound or a risen imp is such a spend. A reset of every
		// other clears nothing then (ruled 2026-09-25), and the two read differently ON PURPOSE: "reset all other skill
		// cooldowns" is said of one skill's use, and "your skills that did not spend it" of every skill but a spender.
		const ECataclysmAbilitySlot Spender = SlotOfTheEventsSkill(EventTags);
		for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
		{
			if (Slot != Spender)
			{
				Reducing.AppendTags(CooldownTagsOfSkillsDesignedFor(Slot));
			}
		}
		if (Spender != ECataclysmAbilitySlot::None)
		{
			Reducing.RemoveTags(CooldownTagsOfSkillsDesignedFor(Spender));
		}
		// AND THE KEPT COOLDOWN OF EVERY SKILL OFF THE KEYS, none of which spent it. Issue #2528.
		ShortenCooldownsOffTheKeys(Action.Percent);
	}
	return ShortenRunningCooldowns(Reducing, Action.Percent, Action.bCooldownReduceShare);
}

void UCataclysmAbilitySystemComponent::ShortenOtherSkillsCooldowns(const FGameplayTagContainer& SkillTags,
																	float SharePercent)
{
	const ECataclysmAbilitySlot Mine = SlotOfTheEventsSkill(&SkillTags);
	if (Mine == ECataclysmAbilitySlot::None || Mine == ECataclysmAbilitySlot::BasicAttack)
	{
		return;
	}
	FGameplayTagContainer Others;
	for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
	{
		if (Slot != Mine)
		{
			Others.AppendTags(CooldownTagsOfSkillsDesignedFor(Slot));
		}
	}
	Others.RemoveTags(CooldownTagsOfSkillsDesignedFor(Mine));
	// THE COOLDOWNS RUNNING ON THE KEYS, as every other share of one takes (`ReduceCooldowns`).
	ShortenRunningCooldowns(Others, SharePercent, /*bShare=*/true);
}

int32 UCataclysmAbilitySystemComponent::ShortenRunningCooldowns(const FGameplayTagContainer& Keys, float Taken,
																bool bShare)
{
	const UWorld* World = GetWorld();
	if (!World || Keys.IsEmpty() || Taken <= 0.0f)
	{
		return 0;
	}

	// THE SAME QUERY `RemoveActiveEffectsWithGrantedTags` MAKES, so what is
	// shortened here is exactly what a reset would remove.
	const float Now = World->GetTimeSeconds();
	int32 Changed = 0;
	for (const FActiveGameplayEffectHandle& Handle : GetActiveEffects(
			 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Keys)))
	{
		const FActiveGameplayEffect* Running = GetActiveGameplayEffect(Handle);
		if (!Running)
		{
			continue;
		}
		// SECONDS, OR A SHARE OF WHAT IS LEFT for `cooldown_reduce_all_percent` (the War trees' engine slice E2). A share
		// of 100 or more ends it.
		const float Remaining = Running->GetTimeRemaining(Now);
		const float Less = bShare ? (Taken >= 100.0f ? Remaining : Remaining * Taken / 100.0f) : Taken;
		if (Remaining <= Less)
		{
			RemoveActiveGameplayEffect(Handle);
		}
		else
		{
			ModifyActiveEffectStartTime(Handle, -Less);
		}
		++Changed;
	}
	return Changed;
}

float UCataclysmAbilitySystemComponent::SpendNextSpellCooldownSeconds()
{
	float Seconds = 0.0f;
	int32 Spent = 0;
	for (auto It = NextUseCharges.CreateIterator(); It; ++It)
	{
		if (It.Value().bSpellCooldown)
		{
			Seconds += It.Value().Count * It.Value().Percent;
			Spent += It.Value().Count;
			It.RemoveCurrent();
		}
	}
	// EACH CHARGE SPENT IS A CHARGE CONSUMED, raised once the spend is done so a
	// row granting a charge on the event cannot change the list being read.
	// Issue #1833 group D part 5.
	NoteResourceConsumed(0.0f, nullptr, Spent);
	return Seconds;
}

float UCataclysmAbilitySystemComponent::NextSpellCooldownSecondsHeld() const
{
	float Seconds = 0.0f;
	for (const TPair<FName, FNextUseCharge>& Held : NextUseCharges)
	{
		if (Held.Value.bSpellCooldown)
		{
			Seconds += Held.Value.Count * Held.Value.Percent;
		}
	}
	return Seconds;
}

/**
 * Pins the roll a cooldown reset action makes, 0 to 100, for tests. Negative,
 * the default, rolls for real. Issue #1833, the cooldown reset action; the same
 * shape as `Cataclysm.CooldownSkipRoll`.
 */
static TAutoConsoleVariable<float> CVarCooldownResetRoll(
	TEXT("Cataclysm.CooldownResetRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a cooldown reset enchantment makes. Negative rolls for real."),
	ECVF_Default);

/**
 * Pins the roll a status action makes against its chance, 0 to 100, for tests.
 * Negative, the default, rolls for real. Issue #1833 group E part 1; the same
 * shape as `Cataclysm.CooldownResetRoll` above.
 */
static TAutoConsoleVariable<float> CVarStatusRoll(
	TEXT("Cataclysm.StatusRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a status enchantment makes against its chance. Negative rolls for real."),
	ECVF_Default);

/**
 * Pins which per-type resistance `HoldARandomResistanceAtNought` draws, by its place in
 * `UCataclysmItemModifiers::DamageTypeNames`, for tests. -1, the default, draws each equally likely. Ruled
 * 2026-10-12; the same shape as `Cataclysm.RandomDebuffPick`.
 */
static TAutoConsoleVariable<int32> CVarRandomResistancePick(
	TEXT("Cataclysm.RandomResistancePick"), -1,
	TEXT("Pins the resistance a row holds at nought, by its place among the damage types: 0 War, 1 Demonic, "
		 "2 Death, 3 Pestilence, 4 Famine, 5 Celestial, 6 Chaos, 7 Void. -1 picks at random."),
	ECVF_Default);

/**
 * Pins whether `ApplyRandomBuffOrDebuff` lays a buff or a debuff, for tests. -1, the default, picks at even odds.
 * Ruled 2026-10-12.
 */
static TAutoConsoleVariable<int32> CVarRandomBuffOrDebuffPick(
	TEXT("Cataclysm.RandomBuffOrDebuffPick"), -1,
	TEXT("Pins whether a random buff or debuff is a buff or a debuff: 0 a buff, 1 a debuff. -1 picks at random, "
		 "each equally likely."),
	ECVF_Default);

/**
 * Pins which buff `HoldARandomBuff` draws, by its place in `RandomBuffTable`, for tests. -1, the default, draws
 * each equally likely. Ruled 2026-10-12. `tools/tests/test_the_random_buff_table_names_buff_rows.py` compares the
 * places named here with the table's order.
 */
static TAutoConsoleVariable<int32> CVarRandomBuffPick(
	TEXT("Cataclysm.RandomBuffPick"), -1,
	TEXT("Pins the buff a random buff is, by its place in the table: 0 Mana Surge, 1 Tactical Advantage, "
		 "2 Famished, 3 Commander, 4 Divine Aegis, 5 Spellslinger, 6 Dervish, 7 Warhound, 8 Sanctified Power, "
		 "9 Demonic Rage, 10 Temporal Flux, 11 Void, 12 Death, 13 Feasting, 14 The Ascended, 15 Plague, "
		 "16 Chaotic Barrier, 17 Drums of War. -1 picks at random."),
	ECVF_Default);

/**
 * Pins the roll a repeat action makes against its chance, 0 to 100, for tests. Negative, the default, rolls for
 * real. Mechanism B2; the same shape as `Cataclysm.StatusRoll` above.
 */
static TAutoConsoleVariable<float> CVarRepeatSkillRoll(
	TEXT("Cataclysm.RepeatSkillRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a repeat-skill enchantment makes against its chance. Negative rolls for real."),
	ECVF_Default);

/** The same, for a row that triggers a different held skill. Ruled 2026-10-06. */
/** The same, for a row that rolls whether a use deals no damage or increased damage. Ruled 2026-10-06. */
static TAutoConsoleVariable<float> CVarUseOutcomeRoll(
	TEXT("Cataclysm.UseOutcomeRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a use-outcome enchantment makes against its chance. Negative rolls for real."),
	ECVF_Default);

static TAutoConsoleVariable<float> CVarTriggerHeldSkillRoll(
	TEXT("Cataclysm.TriggerHeldSkillRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a trigger-held-skill enchantment makes against its chance. Negative rolls for real."),
	ECVF_Default);

/**
 * Pins the roll an execute action makes against its chance, 0 to 100, for tests. Negative, the default, rolls for
 * real. Ruled 2026-10-12; the same shape as `Cataclysm.StatusRoll` above.
 */
static TAutoConsoleVariable<float> CVarExecuteRoll(
	TEXT("Cataclysm.ExecuteRoll"), -1.0f,
	TEXT("Pins the 0-100 roll an execute enchantment makes against its chance. Negative rolls for real."),
	ECVF_Default);

/**
 * Pins the roll a class resource row with a chance makes, 0 to 100, for tests. Negative, the default, rolls for real.
 * The Death trees' slice C6b3 (2026-11-25), for Tear Loose; the same shape as `Cataclysm.ExecuteRoll` above.
 */
static TAutoConsoleVariable<float> CVarClassResourceChanceRoll(
	TEXT("Cataclysm.ClassResourceChanceRoll"), -1.0f,
	TEXT("Pins the 0-100 roll a class resource row with a chance makes. Negative rolls for real."),
	ECVF_Default);

/**
 * Whether a pool action pays this time: always, unless it is a class resource row with a chance below 100, which
 * pays on a roll under its chance. The Death trees' slice C6b3 (2026-11-25), as ruled for Tear Loose. A chance of 0
 * is "always", the value every row written before the column carries. A chance of 100 is compared rather than rolled,
 * because `FRandRange` can return 100 itself, as every chance here is (issue #2201).
 */
static bool ChancePercentComesUp(float ChancePercent, const AActor* HitOf = nullptr)
{
	if (ChancePercent <= 0.0f || ChancePercent >= 100.0f)
	{
		return true;
	}
	// THE SAME PINNED ROLL FOR EVERY ROW WITH A CHANCE PERCENT: a class resource row and, since the Death trees' slice
	// C6b4 (2026-11-25), Twice Answered's doubled evasion. The console variable keeps the name it was given first.
	// DRAWN TWICE, THE HIGHER KEPT, on a hit of a holder of "Chance rolls on your hits are made twice and the worse result
	// kept" (D2-5, the new-code drawbacks' slice 5). `HitOf` is null on every other event and from a timer.
	const float Pinned = CVarClassResourceChanceRoll.GetValueOnAnyThread();
	const float Roll = CataclysmChanceRolls::WorseOfTwo(HitOf, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f));
	return Roll < ChancePercent;
}

static bool PoolActionChanceComesUp(const FCataclysmPoolAction& Action, const AActor* HitOf = nullptr)
{
	return Action.Pool != ClassResourcePoolName || ChancePercentComesUp(Action.ChancePercent, HitOf);
}

int32 UCataclysmAbilitySystemComponent::RollAndResetCooldowns(
	const FCataclysmPoolAction& Action, const FGameplayTagContainer* EventTags,
	bool* bOutRollSucceeded, const AActor* HitOf)
{
	using EReset = ECataclysmCooldownReset;
	if (bOutRollSucceeded)
	{
		*bOutRollSucceeded = false;
	}
	if (Action.CooldownReset == EReset::None || Action.Percent <= 0.0f)
	{
		return 0;
	}
	const float Pinned = CVarCooldownResetRoll.GetValueOnAnyThread();
	// Drawn twice, the higher kept, on a hit of a holder of "Chance rolls on your hits are made twice and the worse
	// result kept" (D2-5). `HitOf` is null from a timer and on every other event.
	const float Roll = CataclysmChanceRolls::WorseOfTwo(HitOf, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f));
	// A CHANCE OF 100 IS ALWAYS, compared rather than rolled, because
	// `FRandRange` can return 100 itself and a roll equal to the chance fails.
	// Four authored rows state no chance and are written as 100. Issue #2201.
	// The same guard is on a use's outcome and on a held skill triggered, in
	// `ActOnEvent`, and it is the one a repeated skill's roll has there.
	//
	// A CHANCE BELOW 100 IS AS IT WAS: a roll equal to it fails, so a chance of
	// 40 succeeds on rolls from 0 up to but not 40.
	if (Action.Percent < 100.0f && Roll >= Action.Percent)
	{
		return 0;
	}
	// WHAT STARTS A TRIGGER COOLDOWN: the roll coming up, whether or not any
	// cooldown was running to clear. Issue #1833 group D.
	if (bOutRollSucceeded)
	{
		*bOutRollSucceeded = true;
	}

	// THE SLOT THE EVENT'S SKILL IS IN, read off its `Slot.*` tag, for the two
	// kinds that ask. None when the event names no slot.
	const ECataclysmAbilitySlot EventSlot = SlotOfTheEventsSkill(EventTags);

	// A SLOT NAMED BY A ROW OR BY THE EVENT'S SKILL IS THE SLOT A SKILL WAS MADE FOR, and its cooldown is kept on the
	// key that skill sits on: `CooldownTagsOfSkillsDesignedFor`. Issue #837 layer 3 (O1, and the owner's "Each skill
	// its own cooldown"). For a character nothing moved it is the slot's own tag, as before.
	FGameplayTagContainer Clearing;
	const auto Add = [this, &Clearing](ECataclysmAbilitySlot Slot)
	{
		Clearing.AppendTags(CooldownTagsOfSkillsDesignedFor(Slot));
	};
	switch (Action.CooldownReset)
	{
	case EReset::All:
	case EReset::Others:
		for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
		{
			// "ALL OTHER" LEAVES OUT ONLY THE SLOT THAT FIRED, ruled 2026-09-25.
			// With no slot named there is nothing to leave out, and nothing is
			// cleared: an "other" with no "one" is not what the row says.
			if (Action.CooldownReset == EReset::Others
				&& (EventSlot == ECataclysmAbilitySlot::None || Slot == EventSlot))
			{
				continue;
			}
			Add(Slot);
		}
		// AND NOT THE ONE THAT FIRED, ON WHICHEVER KEY IT SITS: a moved skill's key tag is another slot's.
		if (Action.CooldownReset == EReset::Others && EventSlot != ECataclysmAbilitySlot::None)
		{
			Clearing.RemoveTags(CooldownTagsOfSkillsDesignedFor(EventSlot));
		}
		break;
	case EReset::Heavy:
		Add(ECataclysmAbilitySlot::Heavy);
		break;
	case EReset::Special:
		Add(ECataclysmAbilitySlot::Special);
		break;
	case EReset::Movement:
		Add(ECataclysmAbilitySlot::Movement);
		break;
	case EReset::EventSkill:
		if (EventSlot != ECataclysmAbilitySlot::None)
		{
			Add(EventSlot);
		}
		break;
	default:
		break;
	}
	if (Clearing.IsEmpty())
	{
		UE_LOG(LogCataclysm, Verbose,
			TEXT("A cooldown reset from '%s' succeeded and named no slot to clear."),
			*Action.ResetKey.ToString());
		return 0;
	}
	// EVERY CHARGE OF A CLEARED SLOT, ruled 2026-09-25 under the owner's
	// delegation: a reset refills, rather than returning the one use recharging.
	RefillSkillCharges(Clearing);
	// A RESET OF EVERY COOLDOWN, OR OF EVERY OTHER, REACHES A SKILL HELD OFF THE KEYS too: it is never the skill that
	// fired. A reset of one slot does not, since a kept cooldown records no slot. Issue #2528.
	if (Action.CooldownReset == EReset::All || Action.CooldownReset == EReset::Others)
	{
		ForgetCooldownsOffTheKeys();
	}
	return RemoveActiveEffectsWithGrantedTags(Clearing);
}

int32 UCataclysmAbilitySystemComponent::MakeSkillsReadyButTheUltimate()
{
	FGameplayTagContainer Clearing;
	for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
	{
		if (Slot != ECataclysmAbilitySlot::Ultimate)
		{
			Clearing.AppendTags(CooldownTagsOfSkillsDesignedFor(Slot));
		}
	}
	// AN ULTIMATE ON ANOTHER SLOT'S KEY KEEPS ITS COOLDOWN, as "all other" leaves out the skill that fired.
	Clearing.RemoveTags(CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Ultimate));
	for (auto Kept = CooldownsOffTheKeys.CreateIterator(); Kept; ++Kept)
	{
		if (!Kept.Value().Value.bOfAnUltimate)
		{
			Kept.RemoveCurrent();
		}
	}
	RefillSkillCharges(Clearing);
	return Clearing.IsEmpty() ? 0 : RemoveActiveEffectsWithGrantedTags(Clearing);
}

ECataclysmAbilitySlot UCataclysmAbilitySystemComponent::SlotOfTheEventsSkill(const FGameplayTagContainer* EventTags)
{
	if (EventTags)
	{
		for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
		{
			const FGameplayTag Named = CataclysmAbilitySlots::Tag(Slot);
			if (Named.IsValid() && EventTags->HasTagExact(Named))
			{
				return Slot;
			}
		}
	}
	return ECataclysmAbilitySlot::None;
}

float UCataclysmAbilitySystemComponent::TimesSizedByEventAmount(ECataclysmPoolActionBase Base, float EventAmount)
{
	// A TEN-THOUSANDTH ABOVE, so 2.9999998 is three. See the declaration.
	constexpr float Allowance = 1.0e-4f;
	switch (Base)
	{
	case ECataclysmPoolActionBase::ForEachOfEventAmount:
		return FMath::Max(0.0f, FMath::FloorToFloat(EventAmount + Allowance));
	case ECataclysmPoolActionBase::ForEachTenOfEventAmount:
		return FMath::Max(0.0f, FMath::FloorToFloat(EventAmount / 10.0f + Allowance));
	default:
		return 1.0f;
	}
}

void UCataclysmAbilitySystemComponent::ForgetCooldownsOffTheKeys()
{
	CooldownsOffTheKeys.Empty();
}

void UCataclysmAbilitySystemComponent::ShortenCooldownsOffTheKeys(float Seconds)
{
	for (TPair<FName, TPair<float, FSkillCharges>>& Kept : CooldownsOffTheKeys)
	{
		Kept.Value.Key -= Seconds;
	}
}

const TCHAR* UCataclysmAbilitySystemComponent::SkillChargesBonusStat =
	TEXT("skill_charges_bonus");

int32 UCataclysmAbilitySystemComponent::SkillChargesMaximum(
	const FGameplayTagContainer& SkillTags) const
{
	// ROUNDED, because every row states whole uses and a roll lands on one
	// (`UCataclysmItemValues::EnchantmentValue`), so a sum is whole too and the
	// rounding only keeps 2.9999 from reading as 2.
	const float Bonus = StatForSkill(FName(SkillChargesBonusStat), SkillTags, 0.0f);
	return 1 + FMath::Max(0, FMath::RoundToInt(Bonus));
}

int32 UCataclysmAbilitySystemComponent::SkillChargesSpent(
	ECataclysmAbilitySlot Slot, int32 Maximum) const
{
	const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
	const bool bRecharging = Tag.IsValid() && HasMatchingGameplayTag(Tag);
	const FSkillCharges* Charges = SkillCharges.Find(Slot);
	const int32 Spent = FMath::Max(Charges ? Charges->Spent : 0, bRecharging ? 1 : 0);
	return FMath::Clamp(Spent, 0, Maximum);
}

int32 UCataclysmAbilitySystemComponent::SkillChargesHeld(
	ECataclysmAbilitySlot Slot, const FGameplayTagContainer& SkillTags) const
{
	const int32 Maximum = SkillChargesMaximum(SkillTags);
	return Maximum - SkillChargesSpent(Slot, Maximum);
}

// 0.8 SECONDS, A JUDGEMENT ON RESEARCH THAT GAVE NO FIXED FIGURE (DECISIONS.md, 2026-12-12). Both Path of Exile games
// space the uses of a skill with several by its own cast time, and only a skill with a cast time may hold more than one use; a
// skill here such as Grapple has no cast time, so the delay is a fixed figure: Flame Dash's 0.8 s cast time, which Path
// of Exile 1 takes on each use after the first made in a row (poedb.tw, Flame_Dash; Jatin_GGG, pathofexile.com forum
// thread 2537995). Not shortened by attack speed, unlike Path of Exile's.
const float UCataclysmAbilitySystemComponent::SkillChargeUseDelaySeconds = 0.8f;

void UCataclysmAbilitySystemComponent::NoteSkillChargeUsed(ECataclysmAbilitySlot Slot)
{
	const UWorld* World = GetWorld();
	SkillChargeUsedAtSeconds.Add(Slot, World ? World->GetTimeSeconds() : 0.0f);
}

float UCataclysmAbilitySystemComponent::SkillChargeDelaySecondsLeft(ECataclysmAbilitySlot Slot) const
{
	const float* UsedAt = SkillChargeUsedAtSeconds.Find(Slot);
	const UWorld* World = GetWorld();
	if (!UsedAt || !World)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, *UsedAt + SkillChargeUseDelaySeconds - World->GetTimeSeconds());
}

void UCataclysmAbilitySystemComponent::SpendSkillCharge(
	ECataclysmAbilitySlot Slot, const FGameplayTagContainer& SkillTags, float Seconds)
{
	const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
	if (!Tag.IsValid() || Seconds <= 0.0f)
	{
		return;
	}
	const int32 Maximum = SkillChargesMaximum(SkillTags);
	const int32 Spent = FMath::Min(SkillChargesSpent(Slot, Maximum) + 1, Maximum);

	FSkillCharges& Charges = SkillCharges.FindOrAdd(Slot);
	Charges.Spent = Spent;
	Charges.RechargeSeconds = Seconds;
	Charges.SkillTags = SkillTags;
	Charges.bOfAnUltimate = CooldownTagsOfSkillsDesignedFor(ECataclysmAbilitySlot::Ultimate).HasTagExact(Tag);
	if (!Charges.bWatching)
	{
		RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UCataclysmAbilitySystemComponent::OnSkillRechargeTagChanged,
						Slot);
		Charges.bWatching = true;
	}
	if (!HasMatchingGameplayTag(Tag))
	{
		UCataclysmGameplayAbility::ApplyCooldownEffect(this, Tag, Seconds);
	}
}

void UCataclysmAbilitySystemComponent::OnSkillRechargeTagChanged(
	const FGameplayTag Tag, int32 NewCount, ECataclysmAbilitySlot Slot)
{
	if (NewCount > 0)
	{
		return;
	}
	FSkillCharges* Charges = SkillCharges.Find(Slot);
	if (Charges)
	{
		// THE COOLDOWN THAT ENDED IS NO GADGET MOVE'S ANY MORE, whatever begins the next one.
		Charges->bBegunByAGadgetMove = false;
	}
	if (!Charges || Charges->Spent <= 0)
	{
		return;
	}

	// ONE USE BACK, out of what the maximum allows now, so uses a lapsed row
	// took are not returned by the recharge that was running when it lapsed.
	const int32 Maximum = SkillChargesMaximum(Charges->SkillTags);
	Charges->Spent = FMath::Max(0, FMath::Min(Charges->Spent, Maximum) - 1);

	// AND THE NEXT RECHARGE, STARTED FROM HERE, which is safe inside a removal:
	// the ability system holds a new effect aside until the removal finishes,
	// and `RemoveActiveEffects` walks only the effects there were when it began.
	if (Charges->Spent > 0 && Charges->RechargeSeconds > 0.0f)
	{
		const float Seconds = Charges->RechargeSeconds;
		UCataclysmGameplayAbility::ApplyCooldownEffect(this, Tag, Seconds);
	}
}

void UCataclysmAbilitySystemComponent::RefillSkillCharges(
	const FGameplayTagContainer& CooldownTags)
{
	for (TPair<ECataclysmAbilitySlot, FSkillCharges>& Held : SkillCharges)
	{
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Held.Key);
		if (Tag.IsValid() && CooldownTags.HasTagExact(Tag))
		{
			Held.Value.Spent = 0;
		}
	}
}

FGameplayTagContainer UCataclysmAbilitySystemComponent::CooldownTagsOfSkillsDesignedFor(
	ECataclysmAbilitySlot Designed) const
{
	// EACH GRANTED SKILL MADE FOR THE SLOT GIVES ITS KEY'S TAG, and the slot's own key keeps its tag unless a skill made
	// for another slot sits there. Issue #837 layer 3; see the header.
	FGameplayTagContainer Tags;
	bool bItsOwnKeyHoldsAnotherSlotsSkill = false;
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		const UCataclysmGameplayAbility* Ability = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
		Ability = Ability ? Ability : Cast<UCataclysmGameplayAbility>(Spec.Ability);
		// ONLY A SKILL A KEY REACHES, which carries its key's tag on the spec: a free start has none and waits for none.
		if (!Ability || Ability->Slot == ECataclysmAbilitySlot::None
			|| !Spec.GetDynamicSpecSourceTags().HasTagExact(CataclysmAbilitySlots::Tag(Ability->Slot)))
		{
			continue;
		}
		if (Ability->GetDesignedSlot() == Designed)
		{
			const FGameplayTag OnItsKey = UCataclysmSkillSlots::CooldownTag(Ability->Slot);
			if (OnItsKey.IsValid())
			{
				Tags.AddTag(OnItsKey);
			}
		}
		else if (Ability->Slot == Designed)
		{
			bItsOwnKeyHoldsAnotherSlotsSkill = true;
		}
	}
	const FGameplayTag OwnKey = UCataclysmSkillSlots::CooldownTag(Designed);
	if (OwnKey.IsValid() && !bItsOwnKeyHoldsAnotherSlotsSkill)
	{
		Tags.AddTag(OwnKey);
	}
	return Tags;
}

void UCataclysmAbilitySystemComponent::CarryCooldownsToNewKeys(const TMap<ECataclysmAbilitySlot, FName>& KeysBefore,
															   const TMap<ECataclysmAbilitySlot, FName>& KeysAfter)
{
	// EVERY KEY READ BEFORE ANY IS ENDED, so two skills that traded keys each take their own time. Issue #837 layer 4,
	// ruled Q3a; see the header. The time left is the longest cooldown running, as the skill bar reads it.
	const auto TimeLeftOn = [this](const FGameplayTag& Tag)
	{
		float Left = 0.0f;
		for (const float Each : GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Left = FMath::Max(Left, Each);
		}
		return Left;
	};
	const UWorld* World = GetWorld();
	const float Clock = World ? World->GetTimeSeconds() : 0.0f;

	// A SKILL A CHOICE TAKES OFF THE KEYS KEEPS WHAT IT HAD LEFT, as the world clock's end time, so it waits only the
	// rest when it returns (issue #2524). Read before any key is ended, as the moves below are.
	for (const TPair<ECataclysmAbilitySlot, FName>& Was : KeysBefore)
	{
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Was.Key);
		const float Left = Tag.IsValid() && !Was.Value.IsNone() && !KeysAfter.FindKey(Was.Value) ? TimeLeftOn(Tag) : 0.0f;
		if (Left > 0.0f)
		{
			CooldownsOffTheKeys.Add(Was.Value, TPair<float, FSkillCharges>(Clock + Left, SkillCharges.FindRef(Was.Key)));
		}
	}

	TMap<ECataclysmAbilitySlot, TPair<float, FSkillCharges>> Carried;
	FGameplayTagContainer Ending;
	for (const ECataclysmAbilitySlot Key : CataclysmAbilitySlots::All())
	{
		const FName Now = KeysAfter.FindRef(Key);
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Key);
		if (KeysBefore.FindRef(Key) == Now || !Tag.IsValid())
		{
			continue;
		}
		Ending.AddTag(Tag);
		const ECataclysmAbilitySlot* From = Now.IsNone() ? nullptr : KeysBefore.FindKey(Now);
		const FGameplayTag FromTag = From ? UCataclysmSkillSlots::CooldownTag(*From) : FGameplayTag();
		if (FromTag.IsValid())
		{
			Carried.Add(Key, TPair<float, FSkillCharges>(TimeLeftOn(FromTag), SkillCharges.FindRef(*From)));
		}
		// RETURNING FROM OFF THE KEYS: what is left of the time it kept, and its record is spent (issue #2524).
		else if (TPair<float, FSkillCharges> Kept; !From && !Now.IsNone() && CooldownsOffTheKeys.RemoveAndCopyValue(Now, Kept))
		{
			Carried.Add(Key, TPair<float, FSkillCharges>(Kept.Key - Clock, Kept.Value));
		}
	}

	// THE OLD KEYS END, their charges first, so the removal starts no next recharge (as a reset ends them).
	RefillSkillCharges(Ending);
	RemoveActiveEffectsWithGrantedTags(Ending);

	// AND THE NEW KEY RUNS WHAT WAS LEFT, through the charge spend a use makes, then the uses still spent.
	for (const TPair<ECataclysmAbilitySlot, TPair<float, FSkillCharges>>& Move : Carried)
	{
		if (Move.Value.Key > 0.0f)
		{
			SpendSkillCharge(Move.Key, Move.Value.Value.SkillTags, Move.Value.Key);
			FSkillCharges& Charges = SkillCharges.FindOrAdd(Move.Key);
			Charges.Spent = FMath::Max(Move.Value.Value.Spent, 1);
			Charges.RechargeSeconds = Move.Value.Value.RechargeSeconds;
			Charges.bBegunByAGadgetMove = Move.Value.Value.bBegunByAGadgetMove;
			Charges.bOfAnUltimate = Move.Value.Value.bOfAnUltimate;
		}
	}
}
const TCHAR* UCataclysmAbilitySystemComponent::TimedEvent =
	TEXT("every_seconds");

FName UCataclysmAbilitySystemComponent::TimedGrantKeyOf(const FCataclysmPoolAction& Action)
{
	if (!Action.NextUseKey.IsNone())
	{
		return Action.NextUseKey;
	}
	if (!Action.StackKey.IsNone())
	{
		return Action.StackKey;
	}

	// THE ROW'S OWN KEY, SO TWO ROWS ON ONE POOL AND PERIOD COUNT APART. Ruled
	// 2026-10-08. See the header for why this key and what it is built from.
	if (!Action.TriggerKey.IsNone())
	{
		return Action.TriggerKey;
	}

	// AN ACTION BUILT BY HAND WITH NO KEY AT ALL, counted as every pool row was
	// before that ruling.
	return FName(*FString::Printf(TEXT("%s@%g"), *Action.Pool.ToString(), Action.EverySeconds));
}

void UCataclysmAbilitySystemComponent::StepTimedGrants()
{
	// AND A BUFF A ROW DREW ENDS WHEN ITS SECONDS HAVE PASSED, in combat or out of it. Ruled 2026-10-12. Here because
	// this step already runs several times a second for every living character.
	//
	// AS THE STEP RETURNS, WHICHEVER RETURN THAT IS, AND AFTER THE ROWS HAVE FIRED. A row whose period is the buff's
	// own length fires at the step the buff's time ends on. Fired first, a new buff takes the old one's place with
	// one gear refresh; and ending the old one first would run a refresh of its own before the rows are read.
	ON_SCOPE_EXIT { EndHeldRandomBuffIfItsTimeHasPassed(); };

	// AND A KEPT STACK OF A DUNGEON THAT IS NOT THE ONE WALKED NOW IS REMOVED, in combat or out of it. Ruled
	// 2026-10-12. `KeptStacksHeld` already answers nought for one; this takes it out of the map, so that walking the
	// same dungeon again later does not find it.
	ForgetKeptStacksOfAnotherDungeon();

	// AND EVERY PHANTOM BLADES ECHO WHOSE TIME HAS COME, in combat or out of it (2026-11-27).
	StrikeDueEchoes();

	const float InCombat = SecondsInCombat();

	// AND THE CLOCK OF EVERY ROW THAT GAINS KEPT STACKS, WHICH IS NOT THE CLOCK BELOW. Ruled 2026-10-12. The rows
	// below count whole periods of the current combat and start again with each combat. A kept stack's seconds
	// are carried from one fight to the next. Before the returns below, so that a step out of combat is seen.
	StepKeptStackClocks(InCombat);

	// A NEW COMBAT, OR NONE, STARTS EVERY COUNT AGAIN, ruled 2026-09-24.
	if (InCombat < 0.0f || CombatStartedAtSeconds != TimedGrantsCombatStartedAt)
	{
		TimedGrantsGiven.Reset();
		TimedGrantsCombatStartedAt = CombatStartedAtSeconds;
	}
	if (InCombat < 0.0f || PoolActions.IsEmpty())
	{
		return;
	}

	// A COPY, for the reason `ActOnEvent` gives: a grant can reach the
	// equipment refresh that replaces this very list.
	const FName Timed(TimedEvent);
	const TArray<FCataclysmPoolAction> Firing = PoolActions;
	for (const FCataclysmPoolAction& Action : Firing)
	{
		// AN ACTION THAT GAINS KEPT STACKS IS NOT COUNTED HERE, whatever its event is. `StepKeptStackClocks` counts
		// it, above. Ruled 2026-10-12.
		if (Action.Event != Timed || Action.EverySeconds <= 0.0f || !Action.KeptStackKey.IsNone())
		{
			continue;
		}
		const FName Key = TimedGrantKeyOf(Action);

		// ONCE FOR EVERY WHOLE PERIOD OF THIS COMBAT, N seconds in first.
		const int32 Due = FMath::FloorToInt(InCombat / Action.EverySeconds);
		int32& Given = TimedGrantsGiven.FindOrAdd(Key);

		// A PERIOD THAT ENDS WHILE THE ROW IS REFUSED IS PASSED OVER, NOT OWED.
		// Ruled 2026-10-07 with the first timed row to carry a condition, a
		// drain that begins "after 10 seconds in combat". Until then a refused
		// row was skipped before its periods were counted, so the ten periods
		// of those ten seconds would all have been paid in the eleventh. No
		// timed row carried a condition or required tags before that one,
		// measured the same day, so no row that existed changes.
		if (!PoolActionAllowed(Action, nullptr))
		{
			Given = FMath::Max(Given, Due);
			continue;
		}
		while (Given < Due)
		{
			++Given;
			if (!Action.NextUseKey.IsNone())
			{
				if (!RefusedByTouchOfNothing(Action))
					GrantNextUseCharge(Action.NextUseKey, Action.bNextUseIsAttack,
								   Action.Percent, Action.NextUseCap,
								   Action.bNextUseIsEffectiveness,
								   Action.bNextUseIsSpellCooldown);
			}
			else if (!Action.StackKey.IsNone())
			{
				// AND A ROW WITH NO CAP, WHOSE STACKS LAPSE ALONE (traps layer 3, M4).
				if (Action.bOwnStacksLapseAlone)
				{
					if (!RefusedByTouchOfNothing(Action))
					{
						GrantOwnStackLastingAlone(Action.StackKey, Action.StackSeconds);
					}
				}
				else
				{
					if (!RefusedByTouchOfNothing(Action))
					{
						GrantOwnStack(Action.StackKey, Action.StackSeconds, Action.StackCap);
					}
				}
			}
			// A CLEANSE ON A CLOCK: "You are cleansed every 5 seconds". Ruled 2026-09-26. Its wearer is the
			// avatar, which is what the effects are on and what the dungeon game mode compares with its player.
			else if (Action.bCleanse)
			{
				UCataclysmDebuffs::Cleanse(GetAvatarActor());
			}
			else if (Action.ApplyStatus != ECataclysmApplyStatus::None && Action.bStatusOnTheWearer)
			{
				// "EVERY 15 SECONDS A RANDOM DEBUFF IS APPLIED TO YOU". Ruled 2026-10-06. The chance form rolls
				// here as it does on an event; a row written for a timer states 100.
				const float Pinned = CVarStatusRoll.GetValueOnAnyThread();
				if (Action.ApplyStatus != ECataclysmApplyStatus::Chance || Action.Percent >= 100.0f
					|| (Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f)) < Action.Percent)
				{
					ApplyStatusToTheWearer(Action);
				}
			}
			// A COOLDOWN RESET ON A CLOCK. Issue #1833: "Every 20 seconds all
			// your skill cooldowns are instantly reset".
			else if (Action.CooldownReset != ECataclysmCooldownReset::None)
			{
				RollAndResetCooldowns(Action, nullptr);
			}
			// AND A REDUCTION ON ONE, which no row asks for yet and which is
			// handled rather than dropped. Issue #1833.
			else if (Action.CooldownReduce != ECataclysmCooldownReset::None)
			{
				ReduceCooldowns(Action);
			}
			// A NOVA SIZED BY MAXIMUM HEALTH ON A CLOCK: The Inevitable's "flat damage per second to all enemies within
			// 4 metres" (the War trees' engine slice E2, 2026-11-27).
			else if (Action.Nearby == ECataclysmNearbyAction::SmiteByMaximumHealth
				|| Action.Nearby == ECataclysmNearbyAction::SmiteByRecentDamageTaken)
			{
				// AND ONE SIZED BY DAMAGE TAKEN RECENTLY: Wrathful Presence's pulse each second (the War trees' engine
				// slice E3, 2026-11-27).
				ActOnNearby(Action, 0.0f);
			}
			// AND A NEXT-ATTACK BONUS OF ARMOUR ON ONE (the same slice), the larger of it and what is held. Mountain's
			// Wrath's share of maximum health was the row that used this until the owner's Bulwark tree edit of
			// 2026-12-21, which removed that bonus; no row uses it now, and it is the event path's rule on a clock.
			else if (Action.NextAttackBonusOf == 2)
			{
				const UCataclysmCombatAttributeSet* Combat = GetSet<UCataclysmCombatAttributeSet>();
				const float Of =
					StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(), Combat ? Combat->GetArmor() : 0.0f);
				NextAttackBonusStore = FMath::Max(NextAttackBonusStore, Of * Action.Percent / 100.0f);
			}
			// AND A ROW WITH A CHANCE PAYS ON ITS ROLL (the Death trees' slice C6b3).
			else if (PoolActionChanceComesUp(Action))
			{
				ApplyPoolAction(Action, nullptr, 0.0f);
			}
		}
	}
}

void UCataclysmAbilitySystemComponent::StepKeptStackClocks(float InCombat)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = World->GetTimeSeconds();
	const int32 Dungeon = DungeonBeingWalked();

	// A COPY, for the reason `ActOnEvent` gives. ONE CLOCK A KEY, however many copies of the row are worn.
	const TArray<FCataclysmPoolAction> Counting = PoolActions;
	TSet<FName> Stepped;
	for (const FCataclysmPoolAction& Action : Counting)
	{
		const FName Key = Action.KeptStackKey;
		if (Key.IsNone() || Action.EverySeconds <= 0.0f || Stepped.Contains(Key))
		{
			continue;
		}
		Stepped.Add(Key);

		// A CLOCK SEEN FOR THE FIRST TIME COUNTS FROM NOW. A judgement of the writing session: a row put on part
		// way through a combat is not owed that combat's earlier seconds. Taking the row off forgets its clock, so
		// otherwise taking it off and putting it on would pay a long combat's seconds a second time.
		const bool bKnown = KeptStackClocks.Contains(Key);
		FKeptStackClock& Clock = KeptStackClocks.FindOrAdd(Key);
		Clock.DungeonId = Dungeon;

		// OUT OF COMBAT NOTHING IS COUNTED AND NOTHING IS LOST. And a step on which the row is refused counts
		// nothing, as a period that ends while a timed row is refused is passed over.
		if (InCombat < 0.0f || !PoolActionAllowed(Action, nullptr))
		{
			Clock.LastCountedAtSeconds = InCombat < 0.0f ? -1.0f : Now;
			continue;
		}

		// THE SECONDS OF COMBAT SINCE THE LAST STEP THAT COUNTED, and for the first step of a combat the seconds
		// since that combat began. `LastCountedAtSeconds` is -1 after a step out of combat, and is earlier than
		// the combat's start when the combat before lapsed with no step in between.
		const float From = bKnown ? FMath::Max(Clock.LastCountedAtSeconds, CombatStartedAtSeconds) : Now;
		Clock.Seconds += FMath::Max(0.0f, Now - From);
		Clock.LastCountedAtSeconds = Now;

		// ONE STACK FOR EACH WHOLE PERIOD COUNTED, and what is left over is kept towards the next. At the cap the
		// seconds go on being counted and the stack is not gained.
		while (Clock.Seconds >= Action.EverySeconds)
		{
			Clock.Seconds -= Action.EverySeconds;
			if (!RefusedByTouchOfNothing(Action))
			{
				GainKeptStack(Key, Action.KeptStackCap);
			}
		}
	}
}

float UCataclysmAbilitySystemComponent::KeptStackSecondsTowardsNext(FName Key) const
{
	const FKeptStackClock* Clock = KeptStackClocks.Find(Key);
	return Clock && Clock->DungeonId == DungeonBeingWalked() ? Clock->Seconds : 0.0f;
}

void UCataclysmAbilitySystemComponent::GrantNextUseCharge(FName Key, bool bAttack,
													   float Percent, int32 Cap,
													   bool bEffectiveness,
													   bool bSpellCooldown)
{
	if (Key.IsNone() || Cap <= 0)
	{
		return;
	}
	FNextUseCharge& Held = NextUseCharges.FindOrAdd(Key);
	Held.Count = FMath::Min(Held.Count + 1, Cap);
	Held.Cap = Cap;
	Held.Percent = Percent;
	Held.bAttack = bAttack;
	Held.bEffectiveness = bEffectiveness;
	Held.bSpellCooldown = bSpellCooldown;
}

const TCHAR* UCataclysmAbilitySystemComponent::MitigatedAddedCapStat =
	TEXT("mitigated_damage_added_to_next_melee_cap_percent");

void UCataclysmAbilitySystemComponent::NoteMitigatedDamage(float Removed)
{
	if (Removed <= 0.0f
		|| StatForSkill(FName(MitigatedAddedCapStat), FGameplayTagContainer(), 0.0f)
			   <= 0.0f)
	{
		return;
	}
	StoredMitigatedDamage += Removed;
}

void UCataclysmAbilitySystemComponent::NoteBlockedDamageForRetaliation(float DamageBlocked)
{
	// ONLY WHILE THE FLAG HOLDS, asked with no tags and a fallback of nought, so every character without Spiteful
	// Guard stores nothing.
	if (DamageBlocked > 0.0f
		&& StatForSkill(FName(UCataclysmRetaliation::BlockedDamageAddedStat), FGameplayTagContainer(), 0.0f) > 0.0f)
	{
		StoredBlockedDamage += DamageBlocked;
	}
}

float UCataclysmAbilitySystemComponent::SpendStoredBlockedDamage()
{
	const float Spent = FMath::Max(0.0f, StoredBlockedDamage);
	StoredBlockedDamage = 0.0f;
	return Spent;
}

float UCataclysmAbilitySystemComponent::SpendStoredMitigatedDamage(float HitDamage)
{
	if (StoredMitigatedDamage <= 0.0f || HitDamage <= 0.0f)
	{
		return 0.0f;
	}
	const float CapPercent =
		StatForSkill(FName(MitigatedAddedCapStat), FGameplayTagContainer(), 0.0f);
	if (CapPercent <= 0.0f)
	{
		return 0.0f;
	}
	const float Added = FMath::Min(StoredMitigatedDamage, HitDamage * CapPercent / 100.0f);
	StoredMitigatedDamage = 0.0f;
	return Added;
}

void UCataclysmAbilitySystemComponent::NoteMitigatedFromHit(float Removed)
{
	const UWorld* World = GetWorld();
	if (Removed <= 0.0f || !World
		|| StatForSkill(FName(UCataclysmRegeneration::RegenerationOfMitigatedFromHitsStat), FGameplayTagContainer(),
						0.0f) <= 0.0f)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	const double Window = UCataclysmRegeneration::MitigatedFromHitsWindowSeconds;
	MitigatedFromHits.RemoveAll([Now, Window](const TPair<double, float>& Each) { return Now - Each.Key > Window; });
	MitigatedFromHits.Emplace(Now, Removed);
}

float UCataclysmAbilitySystemComponent::MitigatedFromHitsInWindow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	const double Now = World->GetTimeSeconds();
	float Sum = 0.0f;
	for (const TPair<double, float>& Each : MitigatedFromHits)
	{
		if (Now - Each.Key <= UCataclysmRegeneration::MitigatedFromHitsWindowSeconds)
		{
			Sum += Each.Value;
		}
	}
	return Sum;
}

const TCHAR* UCataclysmAbilitySystemComponent::ShieldAbsorbedAddedCapStat =
	TEXT("shield_absorbed_damage_added_to_next_attack_cap_percent");
const TCHAR* UCataclysmAbilitySystemComponent::SpellAbsorbedAddedCapStat =
	TEXT("spell_absorbed_damage_added_to_next_attack_cap_percent");

void UCataclysmAbilitySystemComponent::NoteShieldAbsorbedDamage(float Absorbed)
{
	if (Absorbed <= 0.0f
		|| StatForSkill(FName(ShieldAbsorbedAddedCapStat), FGameplayTagContainer(), 0.0f)
			   <= 0.0f)
	{
		return;
	}
	StoredShieldAbsorbedDamage += Absorbed;
}

void UCataclysmAbilitySystemComponent::NoteSpellAbsorbedDamage(float WouldHaveDealt)
{
	if (WouldHaveDealt <= 0.0f
		|| StatForSkill(FName(SpellAbsorbedAddedCapStat), FGameplayTagContainer(), 0.0f)
			   <= 0.0f)
	{
		return;
	}
	StoredSpellAbsorbedDamage += WouldHaveDealt;
}

void UCataclysmAbilitySystemComponent::GrantTemporaryAbsorb(float Amount)
{
	// REFRESHED, NEVER ADDED. Ruled 2026-10-07. The larger of the two, so a
	// grant never lowers what is held.
	if (Amount > 0.0f)
	{
		TemporaryAbsorb = FMath::Max(TemporaryAbsorb, Amount);
	}
}

void UCataclysmAbilitySystemComponent::AddTemporaryAbsorbUpTo(float Amount, float Cap)
{
	if (Amount > 0.0f && Cap > 0.0f)
	{
		TemporaryAbsorb =
			FMath::Max(TemporaryAbsorb, FMath::Min(TemporaryAbsorb + Amount, Cap));
	}
}

const TCHAR* UCataclysmAbilitySystemComponent::OverhealAbsorbCapStat =
	TEXT("overheal_absorb_percent_of_maximum_health");

float UCataclysmAbilitySystemComponent::OverhealAbsorbCapPercent() const
{
	// THE ROW'S VALUE IS THE MOST THE ABSORB CAN HOLD FROM OVERHEAL, as a
	// percentage of maximum health. Ruled 2026-10-07. NO TAGS: a heal is not a
	// skill. THE FALLBACK IS NOUGHT, so a character with no such row gains
	// nothing.
	return StatForSkill(FName(OverhealAbsorbCapStat), FGameplayTagContainer(), 0.0f);
}

const TCHAR* UCataclysmAbilitySystemComponent::HealingOverflowBarrierCapStat =
	TEXT("healing_overflow_barrier_cap_percent");

float UCataclysmAbilitySystemComponent::NoteOverheal(float Overheal)
{
	const FGameplayAttribute MaxHealthAttribute = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (Overheal <= 0.0f || !HasAttributeSetForAttribute(MaxHealthAttribute))
	{
		return 0.0f;
	}
	const float HeldBefore = TemporaryAbsorb;

	// THE ENCHANTMENT'S SHIELD FIRST. OF THE WHOLE MAXIMUM, as the clock's grant in `ApplyPoolAction` is, and
	// not of what a reservation leaves. ADDED, UP TO THE CAP, AND NEVER LOWERED:
	// holding the cap or more from any source, this changes nothing.
	AddTemporaryAbsorbUpTo(Overheal, GetNumericAttribute(MaxHealthAttribute) * OverhealAbsorbCapPercent() / 100.0f);

	// AND WHAT IT LEAVES FILLS GLUTTON'S BARRIER. THE TIME IS STAMPED AT THE LIMIT TOO: "lost 4 seconds after such healing
	// stops", full or not.
	if (HealingBarrierSeconds() > 0.0f)
	{
		if (const UWorld* World = GetWorld())
		{
			LastHealingOverflowAtSeconds = World->GetTimeSeconds();
		}
		AddToTheBarrier(Overheal - (TemporaryAbsorb - HeldBefore));
	}
	return TemporaryAbsorb - HeldBefore;
}

void UCataclysmAbilitySystemComponent::SpendTemporaryAbsorb(float Taken)
{
	TemporaryAbsorb = FMath::Max(0.0f, TemporaryAbsorb - FMath::Max(0.0f, Taken));
	// AND THE BARRIER IS CUT TO WHAT REMAINS, ruled 2026-11-25 ("its own count cut by damage"): damage takes the absorb
	// as one pool, and the part can never be more than the whole.
	LeechAbsorb = FMath::Min(LeechAbsorb, TemporaryAbsorb);
}

float UCataclysmAbilitySystemComponent::LargestOfItsRows(FName Stat) const
{
	return LargestOfItsRows(Stat, FGameplayTagContainer());
}

float UCataclysmAbilitySystemComponent::LargestOfItsRows(FName Stat, const FGameplayTagContainer& SkillTags) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		return 0.0f;
	}
	// EACH ROW ALONE, ON THE LINE'S BASE, WITH EVERY READING ITS OWN CONDITIONS AND SCALE ASK FOR, as `StatForSkill`
	// asks the whole line; the largest answer is kept. The War trees' engine slice E3 (2026-11-27).
	float Largest = 0.0f;
	for (const FCataclysmStatModifier& Row : Inputs->Modifiers)
	{
		const TArray<FCataclysmStatModifier> Alone = {Row};
		Largest = FMath::Max(Largest,
			UCataclysmStatPipeline::Evaluate(Inputs->Base, Alone, SkillTags,
				WithEnemiesInReach(Alone, WithTargetState(Alone, nullptr, CurrentConditions()))).Final);
	}
	return Largest;
}

const TCHAR* UCataclysmAbilitySystemComponent::LeechOverhealAbsorbCapStat =
	TEXT("leech_overheal_absorb_percent_of_maximum_health");
const TCHAR* UCataclysmAbilitySystemComponent::LeechOverhealAbsorbDecayStat =
	TEXT("leech_overheal_absorb_decay_percent_per_second");

void UCataclysmAbilitySystemComponent::NoteLeechHealed(float Overheal)
{
	// THE PAYMENT'S TIME, WHETHER OR NOT ANYTHING OVERFLOWED: a payment that all fitted is still leeching.
	if (const UWorld* World = GetWorld())
	{
		LastLeechHealedAtSeconds = World->GetTimeSeconds();
	}
	// ONLY A CHARACTER HOLDING OPEN WOUNDS' ROW OVERFLOWS INTO THE BARRIER HERE. Thick Skin's row lets critical strikes
	// fill it and says nothing of leech, and what Glutton takes `NoteOverheal` has already added.
	if (Overheal > 0.0f && LargestOfItsRows(FName(LeechOverhealAbsorbCapStat)) > 0.0f)
	{
		AddToTheBarrier(Overheal);
	}
}

float UCataclysmAbilitySystemComponent::BarrierRoom() const
{
	const FGameplayAttribute MaxHealthAttribute = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!HasAttributeSetForAttribute(MaxHealthAttribute))
	{
		return 0.0f;
	}
	const float MaximumHealth = GetNumericAttribute(MaxHealthAttribute);
	const float TheRest = FMath::Max(0.0f, TemporaryAbsorb - LeechAbsorb);
	return MaximumHealth * BarrierCapPercent() / 100.0f - LeechAbsorb
		- FMath::Min(TheRest, MaximumHealth * OverhealAbsorbCapPercent() / 100.0f);
}

void UCataclysmAbilitySystemComponent::AddToTheBarrier(float Amount)
{
	// ADDED TO THE ONE ABSORB, which damage takes first, and counted in the barrier so the decay can find it.
	const float Added = FMath::Min(Amount, BarrierRoom());
	if (Added > 0.0f)
	{
		LeechAbsorb += Added;
		TemporaryAbsorb += Added;
	}
}

namespace CataclysmBarrier
{
	/** The Thick Skin row among `Actions` with the largest cap, or null when none is held. */
	const FCataclysmPoolAction* CriticalStrikeRowOf(const TArray<FCataclysmPoolAction>& Actions)
	{
		const FCataclysmPoolAction* Largest = nullptr;
		for (const FCataclysmPoolAction& Action : Actions)
		{
			if (Action.bCriticalStrikeBarrier && (!Largest || Action.EventValue > Largest->EventValue))
			{
				Largest = &Action;
			}
		}
		return Largest;
	}
}

float UCataclysmAbilitySystemComponent::BarrierCapPercent() const
{
	// THE LARGEST, NEVER THE SUM: the owner's answers of 2026-12-21. Each source's own largest row, as R14
	// ruled for the leech rows on 2026-11-27.
	const FCataclysmPoolAction* const CriticalRow = CataclysmBarrier::CriticalStrikeRowOf(PoolActions);
	return FMath::Max3(CriticalRow ? CriticalRow->EventValue : 0.0f, OverhealAbsorbCapPercent(),
					   FMath::Max(LargestOfItsRows(FName(LeechOverhealAbsorbCapStat)),
								  LargestOfItsRows(FName(HealingOverflowBarrierCapStat))));
}

float UCataclysmAbilitySystemComponent::HealingBarrierSeconds() const
{
	return LargestOfItsRows(FName(HealingOverflowBarrierCapStat)) > 0.0f ? HealingBarrierKeptSeconds : 0.0f;
}

float UCataclysmAbilitySystemComponent::CriticalStrikeBarrierSeconds() const
{
	const FCataclysmPoolAction* const CriticalRow = CataclysmBarrier::CriticalStrikeRowOf(PoolActions);
	return CriticalRow ? CriticalRow->StackSeconds : 0.0f;
}

void UCataclysmAbilitySystemComponent::AddCriticalStrikeBarrier(const FCataclysmPoolAction& Row)
{
	const FGameplayAttribute MaxHealthAttribute = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (!HasAttributeSetForAttribute(MaxHealthAttribute))
	{
		return;
	}
	// THE TIME FIRST, AT THE CAP TOO: "The barrier is lost 4 seconds after your last critical strike", full or not.
	if (const UWorld* World = GetWorld())
	{
		LastCriticalStrikeBarrierAtSeconds = World->GetTimeSeconds();
	}
	AddToTheBarrier(GetNumericAttribute(MaxHealthAttribute) * Row.Percent / 100.0f);
}

bool UCataclysmAbilitySystemComponent::IsLeechingLife() const
{
	const UWorld* World = GetWorld();
	return World && LastLeechHealedAtSeconds >= 0.0f && World->GetTimeSeconds() - LastLeechHealedAtSeconds < 1.0f;
}

void UCataclysmAbilitySystemComponent::GrantAttacksCountedAtFullFervour(const FGameplayTagContainer& SkillTags)
{
	// SET, NEVER ADDED TO, and whole attacks only: "one for every 25 maximum Fervour you have". Nought for a character
	// without the row, and for one whose attack its condition does not hold for, which ends any it had left as
	// `TakeAttackCountedAtFullFervour` does.
	AttacksCountedAtFullFervour = FMath::Max(
		0, FMath::FloorToInt32(StatForSkill(FName(AttacksCountedAtFullFervourStat), SkillTags, 0.0f) + KINDA_SMALL_NUMBER));
}

bool UCataclysmAbilitySystemComponent::TakeAttackCountedAtFullFervour(const FGameplayTagContainer& SkillTags)
{
	if (AttacksCountedAtFullFervourLeft(SkillTags) <= 0)
	{
		AttacksCountedAtFullFervour = 0;
		return false;
	}
	--AttacksCountedAtFullFervour;
	return true;
}

int32 UCataclysmAbilitySystemComponent::AttacksCountedAtFullFervourLeft(const FGameplayTagContainer& SkillTags) const
{
	return AttacksCountedAtFullFervour > 0
			&& StatForSkill(FName(AttacksCountedAtFullFervourStat), SkillTags, 0.0f) > 0.0f
		? AttacksCountedAtFullFervour
		: 0;
}

void UCataclysmAbilitySystemComponent::DecayLeechAbsorb(float Seconds)
{
	const UWorld* World = GetWorld();
	const FGameplayAttribute MaxHealthAttribute = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (LeechAbsorb <= 0.0f || Seconds <= 0.0f || !World || !HasAttributeSetForAttribute(MaxHealthAttribute))
	{
		return;
	}
	// ONLY THE BARRIER, AND THE WHOLE ABSORB BY THE SAME AMOUNT, so another source's shield keeps what it held.
	const auto Lose = [this](float Amount)
	{
		const float Lost = FMath::Clamp(Amount, 0.0f, LeechAbsorb);
		LeechAbsorb -= Lost;
		TemporaryAbsorb = FMath::Max(0.0f, TemporaryAbsorb - Lost);
	};
	// NEVER MORE THAN IT MAY HOLD NOW, first of all: Open Wounds taken off leaves Thick Skin's 20%, and both taken off
	// leave nothing. The coordinating session's ruling of 2026-12-21. And Glutton's limit "falls with your Fervour".
	Lose(-BarrierRoom());
	// THICK SKIN KEEPS ALL OF IT FOR ITS SECONDS AFTER A CRITICAL STRIKE, and Glutton for its own after healing without
	// room, whichever source put it there: one barrier (the owner's answer of 2026-12-21).
	const auto KeptSince = [World](float AtSeconds, float ForSeconds)
	{
		return AtSeconds >= 0.0f && World->GetTimeSeconds() - AtSeconds < ForSeconds;
	};
	if (KeptSince(LastCriticalStrikeBarrierAtSeconds, CriticalStrikeBarrierSeconds())
		|| KeptSince(LastHealingOverflowAtSeconds, HealingBarrierSeconds()))
	{
		return;
	}
	// AND WITH NO ROW LETTING LEECH FILL IT, NOTHING ELSE KEEPS IT: all of it is lost at once. Thick Skin's own sentence,
	// and Glutton's.
	if (LargestOfItsRows(FName(LeechOverhealAbsorbCapStat)) <= 0.0f)
	{
		Lose(LeechAbsorb);
		return;
	}
	// "WHEN YOU ARE NOT LEECHING", ruled 2026-11-25.
	if (IsLeechingLife())
	{
		return;
	}
	// THE LARGEST ROW, as the ceiling above is: two 1%-a-second decays are 1% a second (the War trees' engine slice E3).
	const float PercentPerSecond = LargestOfItsRows(FName(LeechOverhealAbsorbDecayStat));
	if (PercentPerSecond <= 0.0f)
	{
		return;
	}
	Lose(GetNumericAttribute(MaxHealthAttribute) * PercentPerSecond / 100.0f * Seconds);
}

int32 UCataclysmAbilitySystemComponent::TauntEnemiesNearTrap(const FCataclysmPoolAction& Action, AActor* Trap)
{
	AActor* Self = GetAvatarActor();
	UWorld* World = GetWorld();
	if (!Self || !World || !IsValid(Trap) || Action.Percent <= 0.0f || Action.EventValue <= 0.0f)
	{
		return 0;
	}
	int32 Taunted = 0;
	for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Trap->GetActorLocation(),
																	Action.EventValue * 100.0f))
	{
		Taunted += UCataclysmTaunt::ApplyTaunt(Trap, Enemy, Action.Percent) ? 1 : 0;
	}
	return Taunted;
}

int32 UCataclysmAbilitySystemComponent::QueueCounterfire(const FCataclysmPoolAction& Action, const AActor* Attacker)
{
	AActor* const Wearer = GetAvatarActor();
	if (!Wearer || !IsValid(Attacker) || UCataclysmSkillEffects::IsDead(Attacker) || Action.EventValue < 1.0f)
	{
		return 0;
	}
	// EVERY LIVING TRAP AND GADGET THE WEARER COMMANDS, skill traps included, once each (`DevicesOf`, out of this
	// function since V5a).
	TArray<ACataclysmMinion*> Devices = ACataclysmMinion::DevicesOf(Wearer);
	// "ONE FOR EVERY 2", ROUNDED DOWN, THE NEAREST THE ATTACKER FIRST, the earlier placed of two at one distance. A TRAP
	// WAITING AFTER A TRIGGER IS COUNTED AND CANNOT ANSWER (line 13 of the Saboteur's changes, approved 2026-12-21), so the
	// next nearest answers in its place.
	const int32 Owed = FMath::FloorToInt(static_cast<float>(Devices.Num()) / Action.EventValue);
	Devices.RemoveAll([](const ACataclysmMinion* Each) { return Each->WaitsAfterATrigger(); });
	const int32 Answers = FMath::Min(Owed, Devices.Num());
	if (Answers <= 0)
	{
		return 0;
	}
	const FVector At = Attacker->GetActorLocation();
	Devices.Sort([&At](const ACataclysmMinion& A, const ACataclysmMinion& B)
	{
		const float ToA = FVector::DistSquared(A.GetActorLocation(), At);
		const float ToB = FVector::DistSquared(B.GetActorLocation(), At);
		return ToA != ToB ? ToA < ToB : A.SpawnOrder < B.SpawnOrder;
	});
	for (int32 Index = 0; Index < Answers; ++Index)
	{
		QueueDeviceAnswer(Devices[Index], const_cast<AActor*>(Attacker), FMath::Max(0.0f, Action.Percent) / 100.0f);
	}
	return Answers;
}

void UCataclysmAbilitySystemComponent::QueueDeviceAnswer(ACataclysmMinion* Device, AActor* Enemy,
														 float DamageMultiplier)
{
	if (!IsValid(Device) || !IsValid(Enemy))
	{
		return;
	}
	if (Device->IsSkillTrap())
	{
		QueueSkillTrapSetOff(Device, /*bEvenForADeadPlayer=*/false);
		return;
	}
	FQueuedGadgetShotAtTrapEnemy& Queued = QueuedGadgetShotsAtTrapEnemies.AddDefaulted_GetRef();
	Queued.Gadget = Device;
	Queued.Enemy = Enemy;
	Queued.DamageMultiplier = DamageMultiplier;
}

int32 UCataclysmAbilitySystemComponent::StepCatsCradle()
{
	AActor* const Player = GetAvatarActor();
	UWorld* const World = GetWorld();
	const float ReachCm = Player && World && !UCataclysmSkillEffects::IsDead(Player)
		? ACataclysmMinion::DeviceWireReachCmFor(Player) : 0.0f;

	// THE WIRES: every pair within the reach along the floor, the earlier placed first, each pair once.
	TArray<TPair<ACataclysmMinion*, ACataclysmMinion*>> Pairs;
	if (ReachCm > 0.0f)
	{
		TArray<ACataclysmMinion*> Devices = ACataclysmMinion::DevicesOf(Player);
		Devices.Sort([](const ACataclysmMinion& A, const ACataclysmMinion& B) { return A.SpawnOrder < B.SpawnOrder; });
		for (int32 First = 0; First < Devices.Num(); ++First)
		{
			for (int32 Second = First + 1; Second < Devices.Num(); ++Second)
			{
				if (FVector::Dist2D(Devices[First]->GetActorLocation(), Devices[Second]->GetActorLocation()) <= ReachCm)
				{
					Pairs.Emplace(Devices[First], Devices[Second]);
				}
			}
		}
	}

	// SEEN (ruled C2): one wire for each pair, which goes with its two devices; what is left over taken down.
	DeviceWires.RemoveAll([](const TObjectPtr<ACataclysmDeviceWire>& Wire) { return !IsValid(Wire); });
	while (DeviceWires.Num() > Pairs.Num())
	{
		DeviceWires.Pop()->Destroy();
	}
	for (int32 Index = 0; Index < Pairs.Num(); ++Index)
	{
		const FVector From = Pairs[Index].Key->GetActorLocation();
		const FVector To = Pairs[Index].Value->GetActorLocation();
		if (DeviceWires.IsValidIndex(Index))
		{
			DeviceWires[Index]->HangBetween(Pairs[Index].Key, Pairs[Index].Value);
		}
		else if (ACataclysmDeviceWire* Made = ACataclysmDeviceWire::Stretch(World, Player, From, To))
		{
			Made->HangBetween(Pairs[Index].Key, Pairs[Index].Value);
			DeviceWires.Add(Made);
		}
	}
	if (Pairs.IsEmpty())
	{
		return 0;
	}

	// CROSSING (ruled C1): an enemy's centre within 50 cm of a wire at this step, caught once a step, and not again for
	// the repin seconds.
	const float Now = World->GetTimeSeconds();
	const float PinSeconds = ACataclysmMinion::DeviceWirePinSecondsFor(Player);
	const float RepinSeconds = ACataclysmMinion::DeviceWireRepinSecondsFor(Player);
	for (auto It = DeviceWireCaughtAtSeconds.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || Now - It.Value() >= RepinSeconds)
		{
			It.RemoveCurrent();
		}
	}
	int32 Caught = 0;
	for (const TPair<ACataclysmMinion*, ACataclysmMinion*>& Pair : Pairs)
	{
		const FVector From = Pair.Key->GetActorLocation();
		const FVector To = Pair.Value->GetActorLocation();
		for (AActor* Enemy : UCataclysmTargeting::FindEnemiesInLine(World, Player, From, To, DeviceWireCrossingCm))
		{
			if (DeviceWireCaughtAtSeconds.Contains(Enemy))
			{
				continue;
			}
			DeviceWireCaughtAtSeconds.Add(Enemy, Now);
			++Caught;
			UCataclysmSkillEffects::ApplyPin(Player, Enemy, PinSeconds);
			// THE NEARER END ANSWERS, the earlier placed of two at one distance.
			const FVector At = Enemy->GetActorLocation();
			ACataclysmMinion* Nearer =
				FVector::Dist2D(To, At) < FVector::Dist2D(From, At) ? Pair.Value : Pair.Key;
			QueueDeviceAnswer(Nearer, Enemy, 1.0f);
		}
	}
	if (Caught > 0)
	{
		DrainQueuedSkillTrapSetOffs();
		DrainQueuedGadgetShotsAtTrapEnemies();
	}
	return Caught;
}

void UCataclysmAbilitySystemComponent::NoteTrapsMaximumFervourCouldHold(float ReserveOfOne)
{
	TrapsMaximumFervourCouldHoldAtPlacing =
		ReserveOfOne > 0.0f ? FMath::FloorToFloat(MaximumClassResource() / ReserveOfOne) : -1.0f;
}

bool UCataclysmAbilitySystemComponent::QueueLastTrapCopy(const FCataclysmPoolAction& Action, const AActor* Struck)
{
	AActor* const Avatar = GetAvatarActor();
	UWorld* const World = GetWorld();
	if (!Avatar || !World || !LastTrap.IsSet() || Action.Percent <= 0.0f)
	{
		return false;
	}

	// WHERE THE AVATAR STANDS, taken now, before a dash has moved it.
	FVector Where = Avatar->GetActorLocation();
	if (Action.EventValue > 0.0f)
	{
		if (!IsValid(Struck))
		{
			return false;
		}
		// KILLED WITHIN THE ROW'S METRES OF ONE OF THE PLAYER'S DEVICES, measured along the floor.
		Where = Struck->GetActorLocation();
		const float Within = Action.EventValue * 100.0f;
		const bool bNearADevice = ACataclysmMinion::DevicesOf(Avatar).ContainsByPredicate(
			[&Where, Within](const ACataclysmMinion* Each)
			{
				return FVector::Dist2D(Each->GetActorLocation(), Where) <= Within;
			});
		if (!bNearADevice)
		{
			return false;
		}
	}

	// "WITH NO ROOM, NONE APPEARS": asked here, for the row's wait, and again as the copy is laid.
	if (!UCataclysmCommand::HasRoomToReserve(Avatar, TrapCopyReserve)
		|| !ACataclysmMinion::CountsForScattershotAndCopies(Avatar, LastTrap))
	{
		return false;
	}
	const TWeakObjectPtr<AActor> Placer(Avatar);
	World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(
		this, [Placer, Trap = LastTrap, Where, Seconds = Action.Percent]()
		{
			AActor* const Player = Placer.Get();
			if (Player && !UCataclysmSkillEffects::IsDead(Player))
			{
				ACataclysmMinion::PlaceSkillTrapCopy(Player, Trap, Where, TrapCopyReserve, Seconds);
			}
		}));
	return true;
}

int32 UCataclysmAbilitySystemComponent::RepeatFromDevices(const FCataclysmPoolAction& Action, const AActor* Struck)
{
	AActor* Self = GetAvatarActor();
	const float Share = HitBeingAnnouncedSent * Action.Percent / 100.0f;
	if (!Self || !IsValid(Struck) || Share <= 0.0f || Action.EventValue <= 0.0f)
	{
		return 0;
	}
	const FVector At = Struck->GetActorLocation();
	const float Within = Action.EventValue * 100.0f;
	TArray<ACataclysmMinion*> Devices = ACataclysmMinion::DevicesOf(Self);
	Devices.RemoveAll([&At, Within](const ACataclysmMinion* Each)
	{
		return FVector::Dist2D(Each->GetActorLocation(), At) > Within;
	});
	Devices.Sort([&At](const ACataclysmMinion& A, const ACataclysmMinion& B)
	{
		const float ToA = FVector::DistSquared(A.GetActorLocation(), At);
		const float ToB = FVector::DistSquared(B.GetActorLocation(), At);
		return ToA != ToB ? ToA < ToB : A.SpawnOrder < B.SpawnOrder;
	});
	int32 Repeated = 0;
	// EACH DEVICE IS SEEN TO DO IT, a flash and sparks that leave it toward the enemy, with one mark on that in place of a general burst for
	// each (2026-12-23).
	const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(!Devices.IsEmpty() && FCataclysmSkillVisuals::PlayForAnyStrike(
		Self, ECataclysmVisualMoment::StruckAgain, At, Devices[0]->GetActorLocation(), 0.0f, Struck), Struck);
	for (const ACataclysmMinion* Device : Devices)
	{
		if (Repeated >= CrossfireMostDevices || UCataclysmSkillEffects::IsDead(Struck))
		{
			break;
		}
		// THE PLAYER'S BLOW, STRUCK FROM THE DEVICE'S PLACE. A trap repeating it does not go off: nothing here sets one.
		FCataclysmHitDelivery Delivery;
		Delivery.bStruckFromAPoint = true;
		Delivery.StruckFromPoint = Device->GetActorLocation();
		FCataclysmSkillVisuals::PlayForADevice(
			Self, ECataclysmVisualMoment::DeviceStrikes,
			Device->GetActorLocation() + FVector(0.0, 0.0, Device->GetSimpleCollisionHalfHeight() * 0.5), At);
		UCataclysmSkillEffects::ApplyDirectDamage(Self, const_cast<AActor*>(Struck), Share, Delivery);
		++Repeated;
	}
	return Repeated;
}

float UCataclysmAbilitySystemComponent::BlowToDeviceChanceFor(const AActor* Player, int32 Devices)
{
	const UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	const float Each = Theirs
		? FMath::Max(0.0f, Theirs->StatForSkill(FName(BlowToDeviceChancePerDeviceStat), FGameplayTagContainer(), 0.0f))
		: 0.0f;
	return FMath::Min(Each * FMath::Max(0, Devices), BlowToDeviceMostChancePercent);
}

ACataclysmMinion* UCataclysmAbilitySystemComponent::DeviceToTakeABlow() const
{
	const AActor* Body = GetAvatarActor();
	if (!Body)
	{
		return nullptr;
	}
	const TArray<ACataclysmMinion*> Devices = ACataclysmMinion::DevicesOf(Body);
	const float Chance = BlowToDeviceChanceFor(Body, Devices.Num());
	if (Chance <= 0.0f)
	{
		return nullptr;
	}
	// THE NEAREST WITHIN 10 METRES, AND NO ROLL WITHOUT ONE (ruled L2).
	const FVector Here = Body->GetActorLocation();
	ACataclysmMinion* Nearest = nullptr;
	for (ACataclysmMinion* Each : Devices)
	{
		const float Distance = FVector::Dist2D(Each->GetActorLocation(), Here);
		if (Distance <= BlowToDeviceReachCm
			&& (!Nearest || Distance < FVector::Dist2D(Nearest->GetActorLocation(), Here)))
		{
			Nearest = Each;
		}
	}
	if (!Nearest)
	{
		return nullptr;
	}
	const float Pinned = CVarLightningRodRoll.GetValueOnAnyThread();
	const float Roll = Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f);
	return Roll < Chance ? Nearest : nullptr;
}

void UCataclysmAbilitySystemComponent::SendBlowToDevice(ACataclysmMinion* Device, AActor* Attacker, float Damage)
{
	if (!IsValid(Device) || !IsValid(Attacker) || Damage <= 0.0f)
	{
		return;
	}
	UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Device, Damage);
	// "A TRAP STRUCK THIS WAY GOES OFF" (ruled L3): a skill trap by the forced set-off, a War trap by its ordinary blow
	// at the attacker. A gadget only takes the blow. A TRAP THE BLOW KILLS STILL GOES OFF: L3 states no survival
	// condition, and a Spike Trap's 40 health is killed by almost any blow (the coordinating session's ruling after
	// window war2-w1). Only one already gone does not.
	if (!IsValid(Device) || Device->IsActorBeingDestroyed())
	{
		return;
	}
	if (Device->IsSkillTrap())
	{
		QueueSkillTrapSetOff(Device, /*bEvenForADeadPlayer=*/false);
		DrainQueuedSkillTrapSetOffs();
	}
	// A SCRAP TRAP GOES OFF WITH ITS ONE SHOT, at the attacker (V5b1).
	else if (Device->IsScrapTrap())
	{
		Device->FireScrapTrapAt(Attacker);
	}
	else if (Device->IsTrap() && !UCataclysmSkillEffects::CannotAct(Device))
	{
		Device->AttackTarget(Attacker);
	}
}

/**
 * THE DELIVERY OF A BLOW A ROW DEALS IN ANSWER TO AN EVENT, with nothing else said of it. Ruled for every such blow on
 * 2026-12-23: it does not use the wearer's first hit up, and it sets off none of the wearer's on-hit effects.
 */
static FCataclysmHitDelivery ARowsAnswerDelivery()
{
	FCataclysmHitDelivery Delivery;
	Delivery.bIsARowsAnswerToAnEvent = true;
	return Delivery;
}

int32 UCataclysmAbilitySystemComponent::ChainFromStruck(const FCataclysmPoolAction& Action, const AActor* Struck)
{
	AActor* Self = GetAvatarActor();
	UWorld* World = GetWorld();
	const float Share = AttackBeingAnnouncedSent * Action.Percent / 100.0f;
	if (!Self || !World || !Struck || Share <= 0.0f || Action.EventValue <= 0.0f)
	{
		return 0;
	}
	// "ONE ADDITIONAL NEARBY ENEMY", AND ONE MORE FOR EACH KILL IN THIS FRENZY. Around the enemy struck, as a chain runs
	// from what it hit; the nearest first, the struck one and the dead left out.
	const int32 Wanted = 1 + FrenzyKills;
	int32 Chained = 0;
	for (AActor* Other : UCataclysmTargeting::FindEnemiesInSphere(World, Self, Struck->GetActorLocation(),
																	Action.EventValue * 100.0f))
	{
		if (Other == Struck || UCataclysmSkillEffects::IsDead(Other))
		{
			continue;
		}
		// A BLOW OF THE SHARE, MEETING THIS ENEMY'S DEFENCES as a blow does. ACT ON EVENT IS DEPTH ONE, so it raises none
		// of this character's rows, this chain included.
		UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, Share, ARowsAnswerDelivery());
		if (++Chained >= Wanted)
		{
			break;
		}
	}
	return Chained;
}

bool UCataclysmAbilitySystemComponent::IsBigHit(float GotThrough, float MaximumHealth)
{
	return MaximumHealth > 0.0f && GotThrough > MaximumHealth * BigHitShareOfMaximumHealthPercent / 100.0f;
}

void UCataclysmAbilitySystemComponent::NoteBigHitTaken(float GotThrough, float BlowWorth, const AActor* Attacker)
{
	// THE BLOW'S WORTH AND "PAID FOR A BIG HIT" HELD WHILE THE ROWS ACT, for Wrath Incarnate's pulse and Absorb and
	// Return's share, and put back when they are done.
	TGuardValue<float> Worth(BigHitBlowWorth, BlowWorth);
	TGuardValue<bool> Big(bPayingForABigHit, true);
	ActOnEvent(FName(TEXT("big_hit_taken")), nullptr, GotThrough, /*bLanded=*/true, Attacker);
}

float UCataclysmAbilitySystemComponent::SpendStoredAbsorbedDamage(float HitDamage, const AActor* StruckByIt)
{
	if (HitDamage <= 0.0f)
	{
		return 0.0f;
	}

	// EACH STORE UNDER ITS OWN CAP, AND EACH CAP AGAINST THE HIT'S OWN DAMAGE,
	// so wearing both adds up to twice the hit and neither cap grows with what
	// the other added. A store whose row is no longer worn is left as it is,
	// as Nothing Wasted's is.
	float Added = 0.0f;
	if (StoredShieldAbsorbedDamage > 0.0f)
	{
		const float CapPercent =
			StatForSkill(FName(ShieldAbsorbedAddedCapStat), FGameplayTagContainer(), 0.0f);
		if (CapPercent > 0.0f)
		{
			Added += FMath::Min(StoredShieldAbsorbedDamage, HitDamage * CapPercent / 100.0f);
			StoredShieldAbsorbedDamage = 0.0f;
		}
	}
	if (StoredSpellAbsorbedDamage > 0.0f)
	{
		const float CapPercent =
			StatForSkill(FName(SpellAbsorbedAddedCapStat), FGameplayTagContainer(), 0.0f);
		if (CapPercent > 0.0f)
		{
			Added += FMath::Min(StoredSpellAbsorbedDamage, HitDamage * CapPercent / 100.0f);
			StoredSpellAbsorbedDamage = 0.0f;
		}
	}
	// AND TITANFALL'S, WHOLE AND WITH NO CAP (ruled T4), on the same next attack.
	if (TitanfallStore > 0.0f)
	{
		Added += TitanfallStore;
		TitanfallStore = 0.0f;
	}
	// AND THE NEXT-ATTACK BONUS, WHOLE AND WITH NO CAP, as Titanfall's is: Shield Slam's share of armour (the War
	// trees' engine slice E2, 2026-11-27), Unbreakable Will's blocked damage, and Blood Oath's retaliation dealt
	// (2026-12-21). Mountain's Wrath's share of maximum health was here until that edit removed it.
	if (NextAttackBonusStore > 0.0f)
	{
		Added += NextAttackBonusStore;
		NextAttackBonusStore = 0.0f;
	}
	// AND BRACED GUARD'S STORE OF BLOCKED DAMAGE, WHOLE, its cap applied as it filled (the War weapon skills' slice WS4b,
	// issue #2972): "added to your next attack as bonus damage up to a cap of 200% weapon damage".
	//
	// OR A SHARE OF IT, when it filled under `buff_store_spread_over_hits` (Braced Guard's skill enchantment, WAR-SHD-P-2,
	// approved by the coordinating session 2026-12-19): "spread over your next 3 non-spell hits, a third on each". Each
	// hit pays what the store holds divided by the hits still due, 3, 2 and then 1, so a store that stopped filling before
	// the first is paid a third on each, and a block landing between those hits joins the shares still due.
	if (BlockedDamageForNextAttack > 0.0f)
	{
		const int32 Due = FMath::Max(1, BlockedDamageHitsLeft);
		const float Share = BlockedDamageForNextAttack / static_cast<float>(Due);
		Added += Share;
		// AND IT IS SEEN, larger the more of what the store could hold is spent now.
		if (const AActor* const Self = GetAvatarActor(); Self && StruckByIt && !BlockedDamageStoredBy.IsNone() && BlockedDamageCeiling > 0.0f)
		{
			FCataclysmSkillVisuals::PlaySpent(*Self, *StruckByIt, BlockedDamageStoredBy, BlockedDamageDrawnAs, Share / BlockedDamageCeiling);
		}
		BlockedDamageHitsLeft = Due - 1;
		BlockedDamageForNextAttack = BlockedDamageHitsLeft > 0 ? BlockedDamageForNextAttack - Share : 0.0f;
	}
	return Added;
}

void UCataclysmAbilitySystemComponent::StoreBlockedDamageForNextAttack(float DamageBlocked, float Ceiling,
																	   int32 SpreadOverHits, FName StoringSkill,
																	   FName StoringType)
{
	if (DamageBlocked <= 0.0f || Ceiling <= 0.0f || BlockedDamageForNextAttack >= Ceiling)
	{
		return;
	}
	// A STORE BEGUN FROM EMPTY IS PAID OVER THE BUFF'S HITS (WAR-SHD-P-2): 1, whole, with no row. A store already being
	// paid keeps the hits it still has due.
	if (BlockedDamageForNextAttack <= 0.0f)
	{
		BlockedDamageHitsLeft = FMath::Max(1, SpreadOverHits);
	}
	BlockedDamageForNextAttack = FMath::Min(BlockedDamageForNextAttack + DamageBlocked, Ceiling);
	BlockedDamageStoredBy = StoringSkill;
	BlockedDamageDrawnAs = StoringType;
	BlockedDamageCeiling = Ceiling;
}

float UCataclysmAbilitySystemComponent::MaximumHealthNow() const
{
	const FGameplayAttribute Maximum = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	return HasAttributeSetForAttribute(Maximum) ? FMath::Max(0.0f, GetNumericAttribute(Maximum)) : 0.0f;
}

bool UCataclysmAbilitySystemComponent::TryTitanfall(float GotThrough)
{
	const UWorld* World = GetWorld();
	const FCataclysmPoolAction* Row =
		PoolActions.FindByPredicate([](const FCataclysmPoolAction& Each) { return Each.bTitanfall; });
	if (!World || !Row || GotThrough <= 0.0f)
	{
		return false;
	}
	const float Maximum = GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	if (Maximum <= 0.0f || GotThrough <= Maximum * Row->EventValue / 100.0f)
	{
		return false;
	}
	// ITS OWN CLOCK, the row's Trigger Cooldown, so the lethal-blow branch and the event after it fire it once.
	const float Now = World->GetTimeSeconds();
	if (bTitanfallHasFired && Now < TitanfallReadyAtSeconds)
	{
		return false;
	}
	bTitanfallHasFired = true;
	TitanfallReadyAtSeconds = Now + Row->TriggerCooldownSeconds;
	TitanfallUnkillableUntilSeconds = Now + Row->Percent;
	TitanfallStore = GotThrough;
	UE_LOG(LogCataclysm, Log, TEXT("TITANFALL: a hit took %.0f of %.0f maximum health; unkillable for %.1f s, and the next "
								   "attack deals %.0f more."), GotThrough, Maximum, Row->Percent, GotThrough);
	return true;
}

bool UCataclysmAbilitySystemComponent::IsTitanfallUnkillable() const
{
	return TitanfallUnkillableSecondsLeft() > 0.0f;
}

float UCataclysmAbilitySystemComponent::TitanfallUnkillableSecondsLeft() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, TitanfallUnkillableUntilSeconds - World->GetTimeSeconds()) : 0.0f;
}

float UCataclysmAbilitySystemComponent::SpendNextUseCharges(bool bUseIsSpell,
															float* OutMoreMultiplier)
{
	float Spent = 0.0f;
	float More = 1.0f;
	int32 ChargesSpent = 0;
	for (auto It = NextUseCharges.CreateIterator(); It; ++It)
	{
		const FNextUseCharge& Held = It.Value();
		// A SPELL LEAVES A "NEXT ATTACK" CHARGE WHERE IT IS, for the next use
		// that is an attack. Ruled 2026-09-24.
		if (Held.bAttack && bUseIsSpell)
		{
			continue;
		}
		// A NEXT-SPELL COOLDOWN CHARGE IS NOT DAMAGE. `ApplyCooldown` spends it.
		// Issue #1833, the cooldown reduction action.
		if (Held.bSpellCooldown)
		{
			continue;
		}
		// AN EFFECTIVENESS CHARGE MULTIPLIES, A DAMAGE CHARGE ADDS. Issue #1833:
		// 300% effectiveness is three times the use's damage, a "more".
		if (Held.bEffectiveness)
		{
			More *= FMath::Pow(FMath::Max(0.0f, Held.Percent) / 100.0f, Held.Count);
		}
		else
		{
			Spent += Held.Count * Held.Percent;
		}
		ChargesSpent += Held.Count;
		It.RemoveCurrent();
	}
	if (OutMoreMultiplier)
	{
		*OutMoreMultiplier = More;
	}
	// EACH CHARGE SPENT IS A CHARGE CONSUMED, raised once the spend is done so a
	// row granting a charge on the event cannot change the list being read.
	// Issue #1833 group D part 5.
	NoteResourceConsumed(0.0f, nullptr, ChargesSpent);
	return Spent;
}

float UCataclysmAbilitySystemComponent::NextUseEffectivenessHeld() const
{
	float Multiplier = 1.0f;
	bool bAny = false;
	for (const TPair<FName, FNextUseCharge>& Each : NextUseCharges)
	{
		if (Each.Value.bEffectiveness && Each.Value.Count > 0)
		{
			Multiplier *= FMath::Pow(Each.Value.Percent / 100.0f, Each.Value.Count);
			bAny = true;
		}
	}
	return bAny ? Multiplier * 100.0f : 0.0f;
}

TArray<UCataclysmAbilitySystemComponent::FHeldOwnStacks>
UCataclysmAbilitySystemComponent::OwnStacksByEnchantment() const
{
	// KEYED "ENCHANTMENT:STAT" by `UCataclysmItemModifiers::OwnStackKeyFor`, so
	// the part before the colon groups one enchantment's rows together. THE LAST
	// COLON, because a random buff's rows are worn under "RandomBuff:<name>"
	// (issue #2538, batch 2), and a stat's name holds none.
	TMap<FString, FHeldOwnStacks> ByEnchantment;
	for (const TPair<FName, FOwnStack>& Each : OwnStacks)
	{
		const int32 Held = OwnStacksHeld(Each.Key);
		if (Held <= 0)
		{
			continue;
		}
		FString Enchantment;
		FString Stat;
		if (!Each.Key.ToString().Split(TEXT(":"), &Enchantment, &Stat, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			Stat = Each.Key.ToString();
		}
		FHeldOwnStacks& Entry = ByEnchantment.FindOrAdd(Enchantment);
		Entry.Stats.AddUnique(FName(*Stat));
		Entry.Held = FMath::Max(Entry.Held, Held);
		for (const FCataclysmPoolAction& Action : PoolActions)
		{
			if (Action.StackKey == Each.Key)
			{
				Entry.Cap = FMath::Max(Entry.Cap, Action.StackCap);
			}
		}
	}

	// AND EVERY ROW'S HITS IN A ROW, on whichever enemy it is counting. Issue
	// #1833, phase 2: the owner's rule that every system has a basic interface.
	// The count shown is what the next hit on that enemy reads.
	for (const TPair<FName, FConsecutiveHits>& Each : ConsecutiveHits)
	{
		if (!ConsecutiveHitsStanding(Each.Value) || !Each.Value.Target.IsValid())
		{
			continue;
		}
		FString Enchantment;
		FString Stat;
		if (!Each.Key.ToString().Split(TEXT(":"), &Enchantment, &Stat, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
		{
			Stat = Each.Key.ToString();
		}
		FHeldOwnStacks& Entry = ByEnchantment.FindOrAdd(Enchantment);
		Entry.Stats.AddUnique(FName(*Stat));
		Entry.Held = FMath::Max(Entry.Held, Each.Value.Count);
		Entry.bConsecutiveHits = true;
		for (const FCataclysmPoolAction& Action : PoolActions)
		{
			if (Action.StackKey == Each.Key)
			{
				Entry.Cap = FMath::Max(Entry.Cap, Action.StackCap);
			}
		}
	}

	// IN A FIXED ORDER, by enchantment name, so the line does not reorder
	// itself from one frame to the next.
	TArray<FString> Order;
	ByEnchantment.GetKeys(Order);
	Order.Sort();
	TArray<FHeldOwnStacks> Out;
	for (const FString& Enchantment : Order)
	{
		FHeldOwnStacks Entry = ByEnchantment[Enchantment];
		Entry.Stats.Sort(FNameLexicalLess());
		Out.Add(MoveTemp(Entry));
	}
	return Out;
}

int32 UCataclysmAbilitySystemComponent::NextUseChargesHeld(FName Key) const
{
	const FNextUseCharge* Held = NextUseCharges.Find(Key);
	return Held ? Held->Count : 0;
}

void UCataclysmAbilitySystemComponent::NextUseChargesByKind(
	float& OutSkillPercent, int32& OutSkillCount,
	float& OutAttackPercent, int32& OutAttackCount) const
{
	OutSkillPercent = OutAttackPercent = 0.0f;
	OutSkillCount = OutAttackCount = 0;
	for (const TPair<FName, FNextUseCharge>& Held : NextUseCharges)
	{
		// AN EFFECTIVENESS CHARGE IS SHOWN ON ITS OWN, by
		// `NextUseEffectivenessHeld`, not added into a damage percentage.
		if (Held.Value.bEffectiveness || Held.Value.bSpellCooldown)
		{
			continue;
		}
		float& Percent = Held.Value.bAttack ? OutAttackPercent : OutSkillPercent;
		int32& Count = Held.Value.bAttack ? OutAttackCount : OutSkillCount;
		Percent += Held.Value.Count * Held.Value.Percent;
		Count += Held.Value.Count;
	}
}

int32 UCataclysmAbilitySystemComponent::OwnStacksHeld(FName StackKey) const
{
	const FOwnStack* Held = OwnStacks.Find(StackKey);
	const UWorld* World = GetWorld();
	if (!Held || Held->Count <= 0 || !World)
	{
		return 0;
	}
	// A ROW WHOSE STACKS LAPSE ALONE COUNTS THOSE STILL INSIDE THEIR OWN WINDOWS (traps layer 3, M4).
	if (const TArray<float>* Alone = OwnStacksLastingAlone.Find(StackKey))
	{
		const float Now = World->GetTimeSeconds();
		int32 Standing = 0;
		for (const float At : *Alone)
		{
			Standing += Now - At > Held->WindowSeconds ? 0 : 1;
		}
		return Standing;
	}
	const float Since = World->GetTimeSeconds() - Held->GrantedAtSeconds;
	return Since > Held->WindowSeconds ? 0 : Held->Count;
}

bool UCataclysmAbilitySystemComponent::ConsecutiveHitsStanding(
	const FConsecutiveHits& Held) const
{
	// OUT OF COMBAT ENDS THE COUNT, ruled 2026-09-24, and so does a count begun
	// before this combat did. The second catches a count left from a fight
	// that lapsed when the next fight was begun by the enemy: the character is
	// in combat again, and the count is still not this combat's.
	//
	// "BEGUN BEFORE" IS STRICTLY BEFORE. A fight begun by this character's own
	// hit is counted a moment before that hit puts it in combat, at the same
	// world time, and that count is this combat's.
	return Held.Count > 0 && SecondsInCombat() >= 0.0f
		&& Held.LastAtSeconds >= CombatStartedAtSeconds;
}

int32 UCataclysmAbilitySystemComponent::ConsecutiveHitsOn(FName StackKey,
														  const AActor* Target) const
{
	const FConsecutiveHits* Held = ConsecutiveHits.Find(StackKey);
	if (!Held || !Target || Held->Target.Get() != Target
		|| !ConsecutiveHitsStanding(*Held))
	{
		return 0;
	}
	return Held->Count;
}

void UCataclysmAbilitySystemComponent::GrantConsecutiveHit(FName StackKey,
	const AActor* Target, int32 Cap)
{
	const UWorld* World = GetWorld();
	if (StackKey.IsNone() || !Target || Cap <= 0 || !World)
	{
		return;
	}

	// THE SAME QUESTION `ConsecutiveHitsOn` ASKS, and it is asked of the count
	// standing BEFORE this hit. The first hit of a fight is counted a moment
	// before it puts this character in combat, so it always finds nothing
	// standing and starts at one, which is right: it is the first.
	FConsecutiveHits& Held = ConsecutiveHits.FindOrAdd(StackKey);
	const bool bContinues =
		ConsecutiveHitsStanding(Held) && Held.Target.Get() == Target;
	Held.Count = bContinues ? FMath::Min(Held.Count + 1, Cap) : 1;
	Held.Target = Target;
	Held.LastAtSeconds = World->GetTimeSeconds();
}

void UCataclysmAbilitySystemComponent::GrantOwnStack(FName StackKey,
													 float WindowSeconds, int32 Cap)
{
	const UWorld* World = GetWorld();
	if (StackKey.IsNone() || WindowSeconds <= 0.0f || Cap <= 0 || !World)
	{
		return;
	}
	const int32 Standing = OwnStacksHeld(StackKey);
	FOwnStack& Held = OwnStacks.FindOrAdd(StackKey);
	Held.Count = FMath::Min(Standing + 1, Cap);
	Held.GrantedAtSeconds = World->GetTimeSeconds();
	Held.WindowSeconds = WindowSeconds;
}

int32 UCataclysmAbilitySystemComponent::DungeonBeingWalked() const
{
	// FOUND BY WALKING THE LEVEL, as the player's revival finds it: a world built for a test has no authority game
	// mode, and a test spawns a dungeon game mode into it to say which dungeon is walked.
	const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	return Mode ? Mode->EmpireDungeonId : INDEX_NONE;
}

const FCataclysmWeaponSkill* UCataclysmAbilitySystemComponent::SkillGadgetsCopy() const
{
	// NONE FOR A RECORD OF ANOTHER DUNGEON, the comparison a kept stack makes. Ruled 2026-10-14.
	return bHoldsSkillGadgetsCopy && SkillGadgetsCopyDungeonId == DungeonBeingWalked() ? &SkillGadgetsCopyRow : nullptr;
}

void UCataclysmAbilitySystemComponent::NoteSkillGadgetsCopy(const FCataclysmWeaponSkill& Skill)
{
	SkillGadgetsCopyRow = Skill;
	bHoldsSkillGadgetsCopy = true;
	SkillGadgetsCopyDungeonId = DungeonBeingWalked();
}

int32 UCataclysmAbilitySystemComponent::UltimateCostDoublingsHeld() const
{
	// NOUGHT FOR A COUNT OF ANOTHER DUNGEON, the comparison the gadgets' record above makes. Ruled 2026-10-14.
	return UltimateCostDoublingsDungeonId == DungeonBeingWalked() ? UltimateCostDoublings : 0;
}

void UCataclysmAbilitySystemComponent::NoteUltimateCostDoubled()
{
	// FROM WHAT IS HELD NOW, so a count of another dungeon reads nought and this one starts again at one.
	UltimateCostDoublings = FMath::Min(UltimateCostDoublingsHeld() + 1, MostUltimateCostDoublings);
	UltimateCostDoublingsDungeonId = DungeonBeingWalked();
}

int32 UCataclysmAbilitySystemComponent::KeptStacksHeld(FName Key) const
{
	const FKeptStack* Held = KeptStacks.Find(Key);
	if (!Held || Held->Count <= 0)
	{
		return 0;
	}
	return Held->DungeonId == DungeonBeingWalked() ? Held->Count : 0;
}

void UCataclysmAbilitySystemComponent::GainKeptStack(FName Key, int32 Cap)
{
	if (Key.IsNone() || Cap <= 0)
	{
		return;
	}

	// WHAT IS HELD NOW, which is nought for stacks of another dungeon, so the first stack of a new dungeon is one.
	const int32 HeldNow = KeptStacksHeld(Key);
	FKeptStack& Held = KeptStacks.FindOrAdd(Key);
	Held.Count = FMath::Min(HeldNow + 1, Cap);
	Held.DungeonId = DungeonBeingWalked();

	// AND THIS CHARACTER MAY NOW HOLD THE NULL EMPEROR TEN-PIECE'S AURA, which a shot in flight asks of the characters
	// noted here. A gain is the one way a count reaches ten. Ruled 2026-10-17 (O9).
	UCataclysmVoidAura::NoteMayHoldIt(this);
}

int32 UCataclysmAbilitySystemComponent::SpendKeptStacks(FName Key)
{
	const int32 Spent = KeptStacksHeld(Key);
	KeptStacks.Remove(Key);
	return Spent;
}

TArray<UCataclysmAbilitySystemComponent::FHeldKeptStacks>
UCataclysmAbilitySystemComponent::KeptStacksForDisplay() const
{
	TArray<FHeldKeptStacks> Out;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		const FName Key = Action.KeptStackKey;
		if (Key.IsNone() || Out.ContainsByPredicate([Key](const FHeldKeptStacks& Each) { return Each.Key == Key; }))
		{
			continue;
		}
		FHeldKeptStacks Entry;
		Entry.Key = Key;
		Entry.Name = Action.StatusName;
		Entry.Held = KeptStacksHeld(Key);
		Entry.Cap = Action.KeptStackCap;
		// AND WHAT THEY BUY AT THE CAP, for the words the line shows there. Ruled 2026-10-17.
		Entry.bFreeNextAbility = Action.bKeptStacksFreeNextAbility;
		Entry.MorePercent = Action.bKeptStacksFreeNextAbility ? Action.Percent : 0.0f;
		Out.Add(Entry);
	}
	return Out;
}

bool UCataclysmAbilitySystemComponent::NextAbilityIsFree() const
{
	// ANY WORN ROW OF THE KIND HOLDING ITS CAP, read now, so stacks of a dungeon already left hold nothing.
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.bKeptStacksFreeNextAbility && !Action.KeptStackKey.IsNone() && Action.KeptStackCap > 0
			&& KeptStacksHeld(Action.KeptStackKey) >= Action.KeptStackCap)
		{
			return true;
		}
	}
	return false;
}

float UCataclysmAbilitySystemComponent::SpendFreeNextAbility()
{
	// EVERY SUCH ROW AT ITS CAP IS SPENT WHOLE, and the largest "more" among them is what the use is worth: one use,
	// one doubling, as one use spends one next-use charge of each row. A row below its cap keeps its stacks.
	float More = 1.0f;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.bKeptStacksFreeNextAbility && !Action.KeptStackKey.IsNone() && Action.KeptStackCap > 0
			&& KeptStacksHeld(Action.KeptStackKey) >= Action.KeptStackCap)
		{
			SpendKeptStacks(Action.KeptStackKey);
			More = FMath::Max(More, 1.0f + FMath::Max(0.0f, Action.Percent) / 100.0f);
		}
	}
	return More;
}

int32 UCataclysmAbilitySystemComponent::KeptStacksHeldNamed(const FString& Name) const
{
	// THE MOST ANY WORN ROW HOLDS UNDER THAT NAME, by `KeptStacksHeld`, so a stack of another dungeon is nought here.
	int32 Most = 0;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (!Action.KeptStackKey.IsNone() && !Name.IsEmpty() && Action.StatusName.Equals(Name, ESearchCase::IgnoreCase))
		{
			Most = FMath::Max(Most, KeptStacksHeld(Action.KeptStackKey));
		}
	}
	return Most;
}

void UCataclysmAbilitySystemComponent::ForgetKeptStacksNoWornActionCarries()
{
	if (KeptStacks.IsEmpty() && KeptStackClocks.IsEmpty())
	{
		return;
	}
	const auto bWorn = [this](FName Key)
	{
		return PoolActions.ContainsByPredicate(
			[Key](const FCataclysmPoolAction& Action) { return Action.KeptStackKey == Key; });
	};
	for (auto It = KeptStacks.CreateIterator(); It; ++It)
	{
		if (!bWorn(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	// AND THE SECONDS COUNTED TOWARDS THE NEXT ONE, with them.
	for (auto It = KeptStackClocks.CreateIterator(); It; ++It)
	{
		if (!bWorn(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}

void UCataclysmAbilitySystemComponent::ForgetKeptStacksOfAnotherDungeon()
{
	if (KeptStacks.IsEmpty() && KeptStackClocks.IsEmpty())
	{
		return;
	}
	const int32 Now = DungeonBeingWalked();
	for (auto It = KeptStacks.CreateIterator(); It; ++It)
	{
		if (It.Value().DungeonId != Now)
		{
			It.RemoveCurrent();
		}
	}
	// AND THE SECONDS COUNTED TOWARDS THE NEXT ONE, with them.
	for (auto It = KeptStackClocks.CreateIterator(); It; ++It)
	{
		if (It.Value().DungeonId != Now)
		{
			It.RemoveCurrent();
		}
	}
}

bool UCataclysmAbilitySystemComponent::HoldDelayedDamage(float Amount, float Seconds, bool bSwallowed)
{
	const UWorld* World = GetWorld();
	if (!World || Amount <= 0.0f || Seconds <= 0.0f)
	{
		// NO CLOCK, NO PARCEL. The caller then delays nothing and the blow lands whole, which is the direction that
		// loses no damage.
		return false;
	}

	FDelayedDamageParcel Parcel;
	Parcel.Amount = Amount;
	Parcel.TakenAtSeconds = World->GetTimeSeconds();
	Parcel.Seconds = Seconds;
	Parcel.DungeonId = DungeonBeingWalked();
	// AND WHETHER THE BLOW BEING TAKEN NOW IS THE CORRUPTED DOUBLE'S, since the parcel names nobody. Issue #2693.
	Parcel.bTheDoubles = HealthTaker == ECataclysmHealthTaker::TheDouble;
	Parcel.bSwallowed = bSwallowed;
	DelayedDamageParcels.Add(Parcel);
	return true;
}

void UCataclysmAbilitySystemComponent::ForgetSwallowedDamage()
{
	DelayedDamageParcels.RemoveAll([](const FDelayedDamageParcel& Parcel) { return Parcel.bSwallowed; });
}

float UCataclysmAbilitySystemComponent::DelayedDamageOwed() const
{
	if (DelayedDamageParcels.IsEmpty())
	{
		return 0.0f;
	}

	// ONLY THE PARCELS OF THE DUNGEON WALKED NOW, as `KeptStacksHeld` counts only its stacks.
	const int32 Now = DungeonBeingWalked();
	float Owed = 0.0f;
	for (const FDelayedDamageParcel& Parcel : DelayedDamageParcels)
	{
		if (Parcel.DungeonId == Now)
		{
			Owed += FMath::Max(0.0f, Parcel.Amount - Parcel.Paid);
		}
	}
	return Owed;
}

float UCataclysmAbilitySystemComponent::DelayedDamageOwedBy(float Amount, float SecondsSinceTaken, float Seconds)
{
	if (Amount <= 0.0f)
	{
		return 0.0f;
	}
	if (Seconds <= 0.0f || SecondsSinceTaken >= Seconds)
	{
		return Amount;
	}
	return SecondsSinceTaken <= 0.0f ? 0.0f : Amount * SecondsSinceTaken / Seconds;
}

float UCataclysmAbilitySystemComponent::TakeDelayedDamageDue(bool* bOutTheDoubles)
{
	if (bOutTheDoubles)
	{
		*bOutTheDoubles = false;
	}
	const UWorld* World = GetWorld();
	if (!World || DelayedDamageParcels.IsEmpty())
	{
		return 0.0f;
	}

	const double NowSeconds = World->GetTimeSeconds();
	const int32 Dungeon = DungeonBeingWalked();
	const bool bTakesNoDamage = IsDamageImmune();
	float Due = 0.0f;
	// FROM THE LAST TO THE FIRST, because a parcel may be removed as it is read.
	for (int32 Index = DelayedDamageParcels.Num() - 1; Index >= 0; --Index)
	{
		FDelayedDamageParcel& Parcel = DelayedDamageParcels[Index];
		// TAKEN IN ANOTHER DUNGEON, OR IN ONE WHEN NONE IS WALKED NOW: forgotten, and nothing of it is taken.
		// Ruled 2026-10-12: leaving the dungeon clears the store.
		if (Parcel.DungeonId != Dungeon)
		{
			DelayedDamageParcels.RemoveAt(Index);
			continue;
		}

		// WHILE THE CHARACTER TAKES NO DAMAGE THE PARCEL WAITS, 2026-12-22: "take no damage" is about all damage, and this
		// is damage. Its start is moved so that by now it owes what it has paid, and it goes on from there afterwards.
		if (bTakesNoDamage)
		{
			Parcel.TakenAtSeconds = NowSeconds - Parcel.Paid / Parcel.Amount * Parcel.Seconds;
			continue;
		}

		// THE DIFFERENCE OF THE TWO TIMES IS NARROWED TO A FLOAT BEFORE IT IS COMPARED. The clock is a double, and
		// a difference that should be exactly the parcel's seconds can come out under them by the last digit a
		// double holds. Narrowed to a float it is the seconds, so the parcel is emptied at its seconds and not a
		// step later.
		const float SecondsSinceTaken = static_cast<float>(NowSeconds - Parcel.TakenAtSeconds);
		const float OwedByNow = DelayedDamageOwedBy(Parcel.Amount, SecondsSinceTaken, Parcel.Seconds);
		if (OwedByNow > Parcel.Paid)
		{
			Due += OwedByNow - Parcel.Paid;
			Parcel.Paid = OwedByNow;
			if (bOutTheDoubles && Parcel.bTheDoubles)
			{
				*bOutTheDoubles = true;
			}
		}
		if (Parcel.Paid >= Parcel.Amount)
		{
			DelayedDamageParcels.RemoveAt(Index);
		}
	}
	return Due;
}

float UCataclysmAbilitySystemComponent::ClearDelayedDamage()
{
	float Owed = 0.0f;
	for (const FDelayedDamageParcel& Parcel : DelayedDamageParcels)
	{
		Owed += FMath::Max(0.0f, Parcel.Amount - Parcel.Paid);
	}
	DelayedDamageParcels.Reset();
	Owed += HeldBack.Amount;
	HeldBack = FHeldBackDamage();
	return Owed;
}

const TCHAR* UCataclysmAbilitySystemComponent::DamageHeldWhileEnemiesNearPercentStat =
	TEXT("damage_held_while_enemies_near_percent");
const TCHAR* UCataclysmAbilitySystemComponent::DamageHeldWithinMetresStat = TEXT("damage_held_within_metres");
const TCHAR* UCataclysmAbilitySystemComponent::DamageHeldMostHealthPercentStat =
	TEXT("damage_held_most_health_percent");
const TCHAR* UCataclysmAbilitySystemComponent::DamageHeldReleasedSecondsStat = TEXT("damage_held_released_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::DamageHeldRemovedOnKillHealthPercentStat =
	TEXT("damage_held_removed_on_kill_health_percent");

int32 UCataclysmAbilitySystemComponent::LivingEnemiesWithinMetres(const float Metres, const AActor* Slain) const
{
	const ACataclysmCharacterBase* Character = Cast<ACataclysmCharacterBase>(GetAvatarActor());
	UCataclysmTargetCandidates* Candidates = UCataclysmTargetCandidates::In(GetWorld());
	if (!Character || !Candidates || Metres <= 0.0f)
	{
		return 0;
	}
	TArray<float> Distances;
	TArray<ACataclysmCharacterBase*> Bodies;
	Candidates->HostileActorsWithinMetres(Character, Character->GetActorLocation(), Metres, Distances, Bodies);
	int32 Count = 0;
	for (const ACataclysmCharacterBase* Body : Bodies)
	{
		Count += Body && Body != Slain && !UCataclysmSkillEffects::IsDead(Body) ? 1 : 0;
	}
	// THE ONE THAT JUST DIED APART, because whether the walk still finds it depends on how far its death has gone.
	if (Slain && UCataclysmTargeting::MetresBetween(Character, Slain) <= Metres)
	{
		++Count;
	}
	return Count;
}

float UCataclysmAbilitySystemComponent::DamageThatWouldBeHeldBack(const float ToHealth) const
{
	if (ToHealth <= 0.0f || !GetWorld())
	{
		return 0.0f;
	}
	// THE SHARE FIRST, so a character without the choice is asked for one stat and no more.
	const float Share = StatForSkill(FName(DamageHeldWhileEnemiesNearPercentStat), FGameplayTagContainer(), 0.0f);
	if (Share <= 0.0f
		|| LivingEnemiesWithinMetres(StatForSkill(FName(DamageHeldWithinMetresStat), FGameplayTagContainer(), 0.0f)) <= 0
		|| StatForSkill(FName(DamageHeldReleasedSecondsStat), FGameplayTagContainer(), 0.0f) <= 0.0f)
	{
		return 0.0f;
	}
	const float Most = GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
		* StatForSkill(FName(DamageHeldMostHealthPercentStat), FGameplayTagContainer(), 0.0f) / 100.0f;
	return FMath::Clamp(Most - DamageHeldBack(), 0.0f, ToHealth * FMath::Min(Share, 100.0f) / 100.0f);
}

bool UCataclysmAbilitySystemComponent::HoldBackDamage(const float Amount)
{
	const UWorld* World = GetWorld();
	if (!World || Amount <= 0.0f)
	{
		return false;
	}
	// WHAT WAS HELD IN ANOTHER DUNGEON IS FORGOTTEN, as its parcels are.
	const int32 Dungeon = DungeonBeingWalked();
	if (HeldBack.DungeonId != Dungeon)
	{
		HeldBack = FHeldBackDamage();
		HeldBack.DungeonId = Dungeon;
	}
	HeldBack.Amount += Amount;
	HeldBack.PerSecond = 0.0f;
	HeldBack.SteppedAtSeconds = World->GetTimeSeconds();
	HeldBack.Seconds = StatForSkill(FName(DamageHeldReleasedSecondsStat), FGameplayTagContainer(), 0.0f);
	HeldBack.WithinMetres = StatForSkill(FName(DamageHeldWithinMetresStat), FGameplayTagContainer(), 0.0f);
	HeldBack.bTheDoubles = HeldBack.bTheDoubles || HealthTaker == ECataclysmHealthTaker::TheDouble;
	return true;
}

float UCataclysmAbilitySystemComponent::DamageHeldBack() const
{
	return HeldBack.Amount > 0.0f && HeldBack.DungeonId == DungeonBeingWalked() ? HeldBack.Amount : 0.0f;
}

float UCataclysmAbilitySystemComponent::TakeHeldBackDamageDue(bool* bOutTheDoubles)
{
	if (bOutTheDoubles)
	{
		*bOutTheDoubles = false;
	}
	const UWorld* World = GetWorld();
	if (!World || HeldBack.Amount <= 0.0f)
	{
		return 0.0f;
	}
	if (HeldBack.DungeonId != DungeonBeingWalked())
	{
		HeldBack = FHeldBackDamage();
		return 0.0f;
	}

	const double Now = World->GetTimeSeconds();
	const float Passed = static_cast<float>(Now - HeldBack.SteppedAtSeconds);
	HeldBack.SteppedAtSeconds = Now;
	if (LivingEnemiesWithinMetres(HeldBack.WithinMetres) > 0)
	{
		HeldBack.PerSecond = 0.0f;
		return 0.0f;
	}
	if (HeldBack.PerSecond <= 0.0f)
	{
		// THE STRETCH BEGINS WITH THIS STEP, so its first part is taken at the next.
		HeldBack.PerSecond = HeldBack.Amount / FMath::Max(HeldBack.Seconds, UE_KINDA_SMALL_NUMBER);
		return 0.0f;
	}
	if (IsDamageImmune())
	{
		return 0.0f;
	}

	// A REST TOO SMALL TO SEE GOES WITH THE LAST PART, so the sum of many steps ends at the seconds and not a step later.
	float Due = FMath::Min(HeldBack.Amount, HeldBack.PerSecond * Passed);
	if (HeldBack.Amount - Due < 0.01f)
	{
		Due = HeldBack.Amount;
	}
	if (bOutTheDoubles)
	{
		*bOutTheDoubles = Due > 0.0f && HeldBack.bTheDoubles;
	}
	HeldBack.Amount -= Due;
	if (HeldBack.Amount <= 0.0f)
	{
		HeldBack = FHeldBackDamage();
	}
	return Due;
}

float UCataclysmAbilitySystemComponent::RemoveHeldBackDamageForAKill(const AActor* Slain)
{
	const float Held = DamageHeldBack();
	if (Held <= 0.0f)
	{
		return 0.0f;
	}
	const float ForEach = GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
		* StatForSkill(FName(DamageHeldRemovedOnKillHealthPercentStat), FGameplayTagContainer(), 0.0f) / 100.0f;
	if (ForEach <= 0.0f)
	{
		return 0.0f;
	}
	const float Removed = FMath::Min(Held, ForEach * LivingEnemiesWithinMetres(HeldBack.WithinMetres, Slain));
	HeldBack.Amount -= Removed;
	if (HeldBack.Amount <= 0.0f)
	{
		HeldBack = FHeldBackDamage();
	}
	return Removed;
}

bool UCataclysmAbilitySystemComponent::CastAfterTheUse(FFollowsTheUse&& Next)
{
	// A STUNNED, KNOCKED-DOWN OR FEARED CHARACTER IS REFUSED NOW, not when the blow it would wait behind has landed: the stun
	// may be over by then, and the cast it refused would be made after all. The question `CanActivateAbility` asks.
	const AActor* const Who = GetAvatarActor();
	if (UCataclysmSkillEffects::CannotAct(Who) || UCataclysmFear::IsFeared(Who))
	{
		if (Next.Then)
		{
			Next.Then(false);
		}
		return false;
	}
	WhatFollows.Add(MoveTemp(Next));
	StartWhatFollowsTheUse();
	return !WhatFollows.IsEmpty() || bLastFollowerStarted;
}

void UCataclysmAbilitySystemComponent::StartWhatFollowsTheUse()
{
	// NOT FROM INSIDE ITSELF: a skill started below may land its blow at once, and the loop goes on with the next.
	if (bStartingWhatFollows)
	{
		return;
	}
	const TGuardValue<bool> Starting(bStartingWhatFollows, true);
	const auto ABlowWaits = [this]()
	{
		// OF THE CHARACTER'S OWN BODY: one cast from a trap or a gadget is nothing its movement waits for.
		return ActivatableAbilities.Items.ContainsByPredicate([](const FGameplayAbilitySpec& Spec)
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			// HELD BACK BY ITS PLAYER COUNTS AS WAITING: the blow comes when it is let go.
			return Skill && Skill->IsActive()
				&& (Skill->ItsBodysBlowIsToCome() || (!Skill->bFreeRepeatHasOrigin && Skill->HoldsItsBlowBack()));
		});
	};
	while (!WhatFollows.IsEmpty() && !ABlowWaits())
	{
		if (FollowersSharingTheUse <= 0)
		{
			for (const FFollowsTheUse& Each : WhatFollows)
			{
				FollowersSharingTheUse += Each.bWithoutTheBody ? 0 : 1;
			}
		}
		const FFollowsTheUse Next = MoveTemp(WhatFollows[0]);
		WhatFollows.RemoveAt(0);
		AActor* Self = GetAvatarActor();
		const FVector From = Self ? Self->GetActorLocation() : FVector::ZeroVector;
		// A FIGURE OF EMBERS MAKES IT IN THE BODY'S PLACE, so that it is seen which way it goes: for a skill that has effects of its own.
		const ACataclysmPlayerCharacter* const Body = Next.bWithoutTheBody && FCataclysmSkillVisuals::HasOwn(Next.Skill.RowName)
			? Cast<ACataclysmPlayerCharacter>(Self) : nullptr;
		bLastFollowerStarted = Self && (bLastFollowerStarted || !Next.bOnlyAfterTheOneBefore)
			&& UCataclysmTriggeredSkill::Trigger(Self, Next.Skill, Next.bWithoutTheBody ? From + Next.Aim : Next.Aim,
												 Next.DamageShare, Next.bPaysCost, Next.bWithoutTheBody ? &From : nullptr,
												 /*CastBy=*/nullptr, /*RadiusShare=*/1.0f, /*LaterBlowOf=*/nullptr,
												 /*Facing=*/nullptr, 0.5f / FMath::Max(1, FollowersSharingTheUse),
												 /*bMadeByAFigure=*/Body != nullptr, /*FigureWithinSeconds=*/0.0f, Next.bRepeatsTheUse);
		if (Body && bLastFollowerStarted)
		{
			FCataclysmSkillBodies::Ghost(*Body, From + Next.Aim, Next.Skill.RowName, FName(Next.Skill.DamageType));
		}
		if (Next.Then)
		{
			Next.Then(bLastFollowerStarted);
		}
	}
	if (WhatFollows.IsEmpty())
	{
		FollowersSharingTheUse = 0;
	}
}

void UCataclysmAbilitySystemComponent::DropWhatFollowsTheUse()
{
	const TArray<FFollowsTheUse> Dropped = MoveTemp(WhatFollows);
	WhatFollows.Reset();
	FollowersSharingTheUse = 0;
	for (const FFollowsTheUse& Each : Dropped)
	{
		if (Each.Then)
		{
			Each.Then(false);
		}
	}
}

void UCataclysmAbilitySystemComponent::ActOnSkillUse(FName SkillName, const FGameplayTagContainer* SkillTags,
													 const FVector& Aim, bool bBasicAttack, bool bHasCooldown)
{
	// A NEW USE BEGINS WITH NOTHING PENDING: a repeat nobody made belongs to the use before, and is let go.
	ClearPendingRepeat();
	ClearPendingHeldTrigger();
	// AND NO CASTS ASKED FOR BY SPENDING KEPT STACKS. Nothing was spent when such a request was recorded, so the
	// stacks of one nobody made are still held.
	ClearPendingKeptStackCasts();
	bPendingUseNoDamage = false;
	PendingUseIncreasePercent = 0.0f;
	PendingUseHitsAllCm = 0.0f;
	PendingUseSelfHitSharePercent = 0.0f;
	SkillInHandName = SkillName;
	SkillInHandAim = Aim;
	bSkillInHandHasCooldown = bHasCooldown;
	// LICH FORM: a skill used within its seconds of the bar filling raises a husk where it lands (the Death line's
	// finishing slice B, 2026-11-26). Nothing for the basic attack, which is no skill (ruled 2026-09-14).
	UCataclysmNecromancerArmy::RaiseLichHusk(GetAvatarActor(), Aim, bBasicAttack);
	// NOT `skill_use` FOR THE BASIC ATTACK, as ruled 2026-09-14. `attack_use` is for every paid use.
	if (!bBasicAttack)
	{
		// THE MAW'S BELLY FIRST: "Your Ultimate FIRST digests every meal" (2026-12-22).
		UCataclysmBelly::NoteSkillUse(this, SkillTags);
		ActOnEvent(FName(TEXT("skill_use")), SkillTags);

		// AND `healing_skill_use`, ONLY FOR A SKILL CARRYING A TAG UNDER `Stat.Recovery`. Ruled 2026-10-10, for
		// "Using a healing skill grants 10%-20% increased damage for 5 seconds": see "The use of a healing skill
		// raises an event of its own" in docs/DECISIONS.md. A row scaled by its own stacks is granted on every
		// event of its name whatever tags it requires, so a row cannot ask `skill_use` for healing skills only; the
		// event is what narrows the grant. Raised after `skill_use` has returned, so it is acted on at the same
		// depth, and never for the basic attack, as `skill_use` is not. A use with no tags raises nothing.
		//
		// THE PARENT TAG IS ASKED FOR BY NAME. `CataclysmTags.ini` declares `Stat.Recovery.Leech` and
		// `Stat.Recovery.Regen` and not `Stat.Recovery`; the engine registers every parent of a declared tag, and
		// `HasTag` matches a held tag's parents, so either child answers true.
		const FGameplayTag Recovery = FGameplayTag::RequestGameplayTag(
			FName(TEXT("Stat.Recovery")), /*ErrorIfNotFound=*/false);
		if (SkillTags && SkillTags->HasTag(Recovery))
		{
			ActOnEvent(FName(TEXT("healing_skill_use")), SkillTags);
		}
	}
	ActOnEvent(FName(TEXT("attack_use")), SkillTags);

	// AND `melee_attack_use`, ONLY FOR A USE WHOSE TAGS HOLD `Type.Melee`, THE BASIC ATTACK INCLUDED. Ruled 2026-10-17
	// (R1) for Spellblade's Will's six-piece bonus, "When you use a melee attack, you gain a stack of Spellslinger": the
	// 2026-10-06 ruling reads "melee attacks" as every paid use that is melee, the basic attack included. A row scaled by
	// its own stacks is granted on every event of its name whatever tags it requires, so such a row on `attack_use` would
	// be granted by every paid use, spells included; the event is what narrows the grant, as `healing_skill_use` narrows
	// `skill_use` above. AN ATTACK EVENT AND NOT A SKILL EVENT, so the 2026-09-14 ruling still holds: a basic attack
	// raises no skill event. Raised after `attack_use` has returned, so it is acted on at the same depth, with the skill
	// in hand still noted. A use with no tags raises nothing.
	const FGameplayTag Melee = FGameplayTag::RequestGameplayTag(
		FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false);
	if (SkillTags && SkillTags->HasTag(Melee))
	{
		ActOnEvent(FName(TEXT("melee_attack_use")), SkillTags);

		// AND WHETHER IT IS A DIFFERENT MELEE SKILL FROM THE LAST ONE OR THE SAME AGAIN, for Weaving (R12, the War trees'
		// engine slice E2, 2026-11-27): "Using a different melee skill from the one you used last ... Using the same
		// melee skill twice in a row removes the stacks." The first melee use raises neither: there was no last one.
		if (!SkillInHandName.IsNone())
		{
			if (!LastMeleeSkillName.IsNone() && SkillInHandName == LastMeleeSkillName)
			{
				ActOnEvent(FName(TEXT("same_melee_skill_used")), SkillTags);
			}
			else if (!LastMeleeSkillName.IsNone())
			{
				ActOnEvent(FName(TEXT("different_melee_skill_used")), SkillTags);
			}
			LastMeleeSkillName = SkillInHandName;
		}
	}
	SkillInHandName = NAME_None;
}

/**
 * A death heard at depth one, kept for its blast. Ruled 2026-10-07. Everything
 * here was read at the death; nothing is read from the dead enemy afterwards.
 */
struct FCataclysmQueuedAfflictedDeath
{
	/** The dead enemy's maximum health, the event's amount. */
	float Maximum = 0.0f;

	/** Where the body was and what of the wearer's it carried. */
	FCataclysmBlastRead Read;

	/** The worn blast rows that were allowed to fire on this death, judged then. */
	TArray<FCataclysmPoolAction> Blasts;
};

void UCataclysmAbilitySystemComponent::QueueAfflictedDeath(
	FName Event, const FGameplayTagContainer* EventTags, float EventAmount,
	const AActor* EventTarget)
{
	AActor* Dead = const_cast<AActor*>(EventTarget);
	AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!Dead || !Self || EventAmount <= 0.0f)
	{
		return;
	}
	TSharedPtr<FCataclysmQueuedAfflictedDeath> Queued;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (!Action.bBlastFromTheDying || Action.Event != Event
			|| !PoolActionAllowed(Action, EventTags, EventTarget)
			|| !EventThresholdCrossed(Action, EventAmount))
		{
			continue;
		}
		if (!Queued)
		{
			Queued = MakeShared<FCataclysmQueuedAfflictedDeath>();
			Queued->Maximum = EventAmount;
			Queued->Read = UCataclysmContagion::ReadForABlast(Self, Dead, EventTags);
		}
		Queued->Blasts.Add(Action);
	}
	if (Queued)
	{
		QueuedAfflictedDeaths.Add(Queued);
	}
}

void UCataclysmAbilitySystemComponent::DrainQueuedAfflictedDeaths()
{
	// ONLY THE OUTERMOST CALL DRAINS, after its depth guard has ended.
	while (PoolActionDepth == 0 && !QueuedAfflictedDeaths.IsEmpty())
	{
		AActor* Self = GetAvatarActor();
		if (!Self)
		{
			// THE WEARER IS GONE: what waited is dropped. Ruled 2026-10-07.
			QueuedAfflictedDeaths.Reset();
			return;
		}
		const TSharedPtr<FCataclysmQueuedAfflictedDeath> Next = QueuedAfflictedDeaths[0];
		QueuedAfflictedDeaths.RemoveAt(0);

		// AT DEPTH ONE AGAIN, so a death this blast causes joins the queue
		// rather than blasting inside it.
		TGuardValue<int32> Depth(PoolActionDepth, 1);
		TSet<FName> FiredThisDeath;
		for (const FCataclysmPoolAction& Action : Next->Blasts)
		{
			const float Blast = Next->Maximum * Action.Percent / 100.0f;
			if (Blast > 0.0f && !FiredThisDeath.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				FiredThisDeath.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				UCataclysmContagion::BlastAt(Self, Next->Read, Blast);
			}
		}
	}
}

void UCataclysmAbilitySystemComponent::DrainQueuedEnemiesMoved()
{
	// ONLY THE OUTERMOST CALL, AT DEPTH NOUGHT: the event raised below ends by calling this again, which returns at once,
	// and the loop takes up what that event's rows moved.
	if (PoolActionDepth > 0 || bDrainingQueuedEnemiesMoved)
	{
		return;
	}
	TGuardValue<bool> Draining(bDrainingQueuedEnemiesMoved, true);
	while (!QueuedEnemiesMoved.IsEmpty())
	{
		if (!GetAvatarActor())
		{
			// THE WEARER IS GONE: what waited is dropped, as a queued death is.
			QueuedEnemiesMoved.Reset();
			return;
		}
		// AN ENEMY GONE SINCE WAS MOVED ALL THE SAME, so its event is raised naming nobody.
		const TWeakObjectPtr<const AActor> Next = QueuedEnemiesMoved[0];
		QueuedEnemiesMoved.RemoveAt(0);
		ActOnEvent(FName(TEXT("enemy_moved")), /*EventTags=*/nullptr, 0.0f, /*bLanded=*/true, Next.Get());
	}
}

void UCataclysmAbilitySystemComponent::DrainEnemiesEaten()
{
	// ONLY THE OUTERMOST CALL, AT DEPTH NOUGHT, as `DrainQueuedEnemiesMoved` says of itself.
	if (PoolActionDepth > 0 || Eating.bDraining)
	{
		return;
	}
	TGuardValue<bool> Draining(Eating.bDraining, true);
	while (!Eating.Waiting.IsEmpty())
	{
		if (!GetAvatarActor())
		{
			Eating.Waiting.Reset();
			return;
		}
		// ONE GONE SINCE WAS EATEN ALL THE SAME, so its event is raised naming nobody.
		const FCataclysmEatenWaiting Next = Eating.Waiting[0];
		Eating.Waiting.RemoveAt(0);
		if (Next.MoveTo)
		{
			UCataclysmEating::MoveToWhatWasEaten(this, *Next.MoveTo);
		}
		// A PIECE OF A BOSS COUNTS AS AN ELITE FOR THE ROWS TOO.
		const TGuardValue<TWeakObjectPtr<const AActor>> Whom(Eating.CountsAs, Next.Enemy);
		const TGuardValue<int32> As(Eating.CountsAsRung, Next.CountsAsRung);
		ActOnEvent(FName(TEXT("enemy_eaten")), Next.SkillTags.GetPtrOrNull(), 0.0f, /*bLanded=*/true,
				   Next.Enemy.Get());
	}
}

void UCataclysmAbilitySystemComponent::DrainMealsDigested()
{
	// ONLY THE OUTERMOST CALL, AT DEPTH NOUGHT, as `DrainQueuedEnemiesMoved` says of itself.
	if (PoolActionDepth > 0 || Belly.bDraining)
	{
		return;
	}
	TGuardValue<bool> Draining(Belly.bDraining, true);
	while (Belly.DigestsWaiting > 0)
	{
		if (!GetAvatarActor() || UCataclysmSkillEffects::IsDead(GetAvatarActor()))
		{
			Belly.DigestsWaiting = 0;
			return;
		}
		--Belly.DigestsWaiting;
		UCataclysmBelly::DealDigestDamage(this);
		ActOnEvent(FName(TEXT("meal_digested")), /*EventTags=*/nullptr, 0.0f, /*bLanded=*/true,
				   /*EventActor=*/nullptr);
	}
}

/**
 * Whether a status a row names is an ailment of the ailment table: the stun, a random debuff and all five damage over
 * time draw from it, and a name of the table is one. Stagger and silence are not. For the two drawbacks that change the
 * chance rolls made for a hit (`CataclysmChanceRolls`, the new-code drawbacks' slice 5, 2026-12-18).
 */
static bool StatusIsAnAilmentOfTheTable(const FString& StatusName)
{
	using ASC = UCataclysmAbilitySystemComponent;
	return StatusName.Equals(ASC::StunStatus, ESearchCase::IgnoreCase)
		|| StatusName.Equals(ASC::RandomDebuffStatus, ESearchCase::IgnoreCase)
		|| StatusName.Equals(ASC::AllDotsStatus, ESearchCase::IgnoreCase)
		|| UCataclysmAilments::KindNamed(StatusName) != nullptr;
}

const AActor* UCataclysmAbilitySystemComponent::HitOfTheWearerFor(FName Event) const
{
	if (HitBeingAnnouncedAsTheWearers < 0)
	{
		return nullptr;
	}
	static const FName HitsOfTheWearer[] = {FName(TEXT("hit_dealt")), FName(TEXT("first_hit_dealt")),
											FName(TEXT("critical_strike")), FName(TEXT("striking_a_boss"))};
	for (const FName& Each : HitsOfTheWearer)
	{
		if (Event == Each)
		{
			return GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
		}
	}
	return nullptr;
}

void UCataclysmAbilitySystemComponent::ActOnEvent(
	FName Event, const FGameplayTagContainer* EventTags, float EventAmount,
	bool bLanded, const AActor* EventTarget, const TCHAR* OnlyRowsWhoseKeyBegins)
{
	// ANNOUNCED FIRST, before either early return below. Issue #1821: a
	// listener asking again for a cached stat needs every event, and most
	// characters carry no action to fire.
	OnActionEvent.Broadcast(Event);

	// WHETHER THIS EVENT IS A HIT OF THE WEARER'S, for the two drawbacks that change the chance rolls made for a hit
	// (`CataclysmChanceRolls`, the new-code drawbacks' slice 5, 2026-12-18). Null on every other event, so every roll
	// below that is handed it is unchanged there. `bHitMayInflictAilments` is false only for a non-critical hit of a
	// holder of "Non-critical hits cannot inflict ailments".
	const AActor* const HitOfTheWearer = HitOfTheWearerFor(Event);
	const bool bHitMayInflictAilments =
		CataclysmChanceRolls::HitMayInflictAilments(HitOfTheWearer, HitBeingAnnouncedAsTheWearers == 1);

	// WHAT A RETALIATION PAYMENT TOOK FROM ONE ENEMY, kept for Spreading Thorns (2026-11-27), at any depth.
	if (Event == FName(TEXT("retaliation_dealt")) && bLanded && EventAmount > 0.0f)
	{
		LastRetaliationTaken = EventAmount;
	}

	// DEPTH ONE, BY CONSTRUCTION. See `PoolActionDepth` for why this is stated
	// rather than left to hold by accident.
	if (PoolActionDepth > 0 || PoolActions.IsEmpty())
	{
		// ONE EVENT IS KEPT RATHER THAN DROPPED: the death of an enemy carrying
		// this character's ailment, for a row that blasts on it. An enemy a
		// blast kills dies inside the call that blasts, and the sentence says
		// it explodes too. See `PoolActionDepth`.
		if (PoolActionDepth > 0 && bLanded && Event == FName(TEXT("afflicted_death")))
		{
			QueueAfflictedDeath(Event, EventTags, EventAmount, EventTarget);
		}
		return;
	}
	// AND THE SHOTS A ROW ASKED OF THE WEARER'S SKILL GADGETS (traps layer 6), DECLARED FIRST SO IT RUNS LAST: after the
	// guard below has put the depth back to nought, and after the queued deaths and the set-off traps, whose own events may
	// record shots of their own.
	// AND THEN THE VOLLEYS THAT WAITED FOR AN ACTIVATION THIS EVENT MADE (2026-12-21): `ActOnWhatWaitedForTheAbilityList`
	// leaves what waits to the event's end.
	ON_SCOPE_EXIT
	{
		DrainQueuedGadgetShotsAtTrapEnemies();
		DrainWaitingGadgetVolleys();
	};
	// DECLARED BEFORE THE GUARD SO IT RUNS AFTER IT: the queued deaths are
	// acted on once this call is at depth nought again, then the enemies a row's action moved, and then the traps a row
	// chose to set off (traps layer 5).
	ON_SCOPE_EXIT
	{
		DrainQueuedAfflictedDeaths();
		DrainQueuedEnemiesMoved();
		DrainEnemiesEaten();
		DrainMealsDigested();
		DrainQueuedSkillTrapSetOffs();
	};
	TGuardValue<int32> Depth(PoolActionDepth, 1);

	// A NEW KILL BEGINS WITH NO EXPLOSION PENDING, as a new use begins with nothing pending in `ActOnSkillUse`.
	// Ruled 2026-10-07. Only at the top level, which is the only place this line is reached, so a kill made
	// from inside the loop cannot clear what the kill before it recorded.
	static const FName KillEventName(TEXT("kill"));
	if (Event == KillEventName)
	{
		PendingOverkillExplosionSharePercent = 0.0f;
		// AND THE TRAP KILL'S EXPLOSION, for the same reason (traps layer 4, F10 to F12).
		PendingKillingBlowExplosionSharePercent = 0.0f;
		PendingKillingBlowExplosionRadiusCm = 0.0f;
		// AND THE OVERKILL EXPLOSION'S RADIUS AND THE FERRYMAN'S BURST, for the same reason (the Death trees' slice C4c1).
		PendingOverkillExplosionRadiusCm = 0.0f;
		PendingSlainBurstSharePercent = 0.0f;
		bPendingSlainBurstLaysBleedAndPoison = false;
	}

	// A COPY, because applying one writes an attribute, and an attribute write
	// can reach the equipment refresh that replaces this very list.
	const TArray<FCataclysmPoolAction> Firing = PoolActions;
	// ONE STACK PER ROW PER EVENT, however many copies of the row are worn.
	// Issue #1833: two copies share the row's count, and would otherwise each
	// grant one and double the rate the sentence states.
	TSet<FName> StackedThisEvent;
	// WHETHER THIS EVASION'S CRITICAL STRIKE CHARGE HOLDS TWO: Twice Answered, the Death trees' slice C6b4
	// (2026-11-25), as ruled. ROLLED HERE, BEFORE ANY ROW ACTS, so the charge granted below reads it whatever the
	// table's order; once for each row that may roll, and the first success is enough. No wait of its own: it only
	// changes the charge the same evasion grants, and an evasion granting none is given nothing.
	bool bCriticalStrikesTwice = false;
	if (bLanded)
	{
		for (const FCataclysmPoolAction& Listed : Firing)
		{
			if (Listed.bNextHitCriticalTwice && Listed.Event == Event
				&& PoolActionAllowed(Listed, EventTags, EventTarget)
				&& (!OnlyRowsWhoseKeyBegins || Listed.TriggerKey.ToString().StartsWith(OnlyRowsWhoseKeyBegins))
				&& ChancePercentComesUp(Listed.ChancePercent, HitOfTheWearer))
			{
				bCriticalStrikesTwice = true;
				break;
			}
		}
	}
	for (const FCataclysmPoolAction& Listed : Firing)
	{
		if (Listed.Event != Event || !PoolActionAllowed(Listed, EventTags, EventTarget)
			|| !EventThresholdCrossed(Listed, EventAmount))
		{
			continue;
		}
		// ONLY ONE TREE'S ROWS, WHEN THE CALLER NAMES IT: Death's Toll raises `kill` for a follower's kill to the Soul
		// Collector's own rows alone. The Death trees' slice C4b2 (2026-11-25), as ruled, with no new column: a row's
		// trigger key begins with its enchantment's name, `Passive_<node>` for a passive row.
		if (OnlyRowsWhoseKeyBegins && !Listed.TriggerKey.ToString().StartsWith(OnlyRowsWhoseKeyBegins))
		{
			continue;
		}
		// A ROW SIZED BY ITS EVENT'S AMOUNT acts as a copy whose value is multiplied by the whole units, or whole tens,
		// the event carried, and whose base is the maximum again, so everything below reads an ordinary row: Feast's
		// heal, Spirit to Mana's mana, Soul Furnace's smite and Turn of the Wheel's seconds. The Death trees' slice C3b.
		// NONE TO MULTIPLY IS NOTHING DONE, and starts no wait: a spend of 9 against "every 10".
		const float Times = TimesSizedByEventAmount(Listed.Base, EventAmount);
		if (Times <= 0.0f)
		{
			continue;
		}
		TOptional<FCataclysmPoolAction> Sized;
		if (Listed.Base == ECataclysmPoolActionBase::ForEachOfEventAmount
			|| Listed.Base == ECataclysmPoolActionBase::ForEachTenOfEventAmount)
		{
			Sized.Emplace(Listed);
			Sized->Percent *= Times;
			Sized->Base = ECataclysmPoolActionBase::Maximum;
		}
		const FCataclysmPoolAction& Action = Sized.IsSet() ? Sized.GetValue() : Listed;
		// A COOLDOWN REDUCTION, once per row per event, on an event that landed.
		// Issue #1833, the cooldown reduction action.
		if (Action.CooldownReduce != ECataclysmCooldownReset::None)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.ResetKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.ResetKey);
				// ONE THAT SHORTENED A COOLDOWN COUNTS TOWARDS "AT MOST 5 ENEMIES A SECOND", and one that found none running
				// does not: it took nothing off.
				if (ReduceCooldowns(Action, EventTags) > 0)
				{
					NoteEnemyMovedRowActed(Action);
				}
				NoteTriggerFired(Action);
			}
			continue;
		}
		// A COOLDOWN RESET, rolled once per row per event, and only on an event
		// that landed. Issue #1833, the cooldown reset action.
		if (Action.CooldownReset != ECataclysmCooldownReset::None)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.ResetKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.ResetKey);
				bool bRollSucceeded = false;
				RollAndResetCooldowns(Action, EventTags, &bRollSucceeded, HitOfTheWearer);
				if (bRollSucceeded)
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// A CHARGE THE NEXT USE SPENDS. Issue #1833, phase 2. Landed only, and
		// once per row per event, for the reasons the stacks below give.
		if (!Action.NextUseKey.IsNone())
		{
			if (bLanded && !StackedThisEvent.Contains(Action.NextUseKey))
			{
				StackedThisEvent.Add(Action.NextUseKey);
				// AND WHETHER IT IS AN EFFECTIVENESS CHARGE, which this call
				// dropped until issue #1833's consecutive hits: an event-granted
				// "next skill at 300% effectiveness" was held as +300% increased
				// damage. Only the timed grant passed it, and the one authored
				// effectiveness row is timed, so no worn row was affected.
				if (!RefusedByTouchOfNothing(Action))
					GrantNextUseCharge(Action.NextUseKey, Action.bNextUseIsAttack,
								   Action.Percent, Action.NextUseCap,
								   Action.bNextUseIsEffectiveness,
								   Action.bNextUseIsSpellCooldown);
			}
			continue;
		}
		// A STACK PLACED ON THE OTHER CHARACTER OF THE EVENT: the enemy
		// struck, or the attacker that struck. Issue #1833, phase 2. Landed
		// only, once per row per event, and only for an event naming that
		// character. `PoolActionAllowed` above has judged the row's tags.
		// NOT A STACK PLACED ON EVERY ENEMY NEARBY, which carries the same key
		// and is acted on with the nearby actions below (V2b, 2026-11-25).
		if (!Action.PlacedKey.IsNone() && Action.Nearby == ECataclysmNearbyAction::None)
		{
			if (bLanded && EventTarget && !StackedThisEvent.Contains(Action.PlacedKey))
			{
				if (UCataclysmAbilitySystemComponent* Other =
						Cast<UCataclysmAbilitySystemComponent>(
							UCataclysmTargeting::AbilitySystemOf(EventTarget)))
				{
					StackedThisEvent.Add(Action.PlacedKey);
					// THORNWALL'S IS THE THIRD KIND, V3a (2026-11-25): it raises the retaliation the attacker takes.
					Other->ReceivePlacedStack(Action.PlacedKey, Action.Percent,
						Action.StackSeconds, Action.StackCap,
						Action.bPlacedRaisesRetaliationTaken	 ? EPlacedStackKind::RetaliationTaken
						: Action.bPlacedCutsDamage				 ? EPlacedStackKind::DamageCut
						// AND THE WAR TREES' TWO, engine slice E2 (2026-11-27).
						: Action.bPlacedRaisesDamageTaken		 ? EPlacedStackKind::DamageTaken
						: Action.bPlacedRemovesDamageReduction	 ? EPlacedStackKind::DamageReductionRemoved
																 : EPlacedStackKind::ArmourRemoved);
				}
			}
			continue;
		}
		// HITS IN A ROW ON ONE ENEMY. Issue #1833, phase 2. Before the own
		// stacks below, because the row carries a stack key too. Landed only,
		// once per row per event, and only for an event naming who was struck.
		// `PoolActionAllowed` above has already judged the row's tags, so a
		// hit outside its scope neither counts nor starts the count again.
		if (Action.bConsecutiveHits)
		{
			if (bLanded && EventTarget && !Action.StackKey.IsNone()
				&& !StackedThisEvent.Contains(Action.StackKey))
			{
				StackedThisEvent.Add(Action.StackKey);
				GrantConsecutiveHit(Action.StackKey, EventTarget, Action.StackCap);
			}
			continue;
		}
		if (!Action.StackKey.IsNone())
		{
			// ONLY A LANDED EVENT GRANTS A STACK, ruled 2026-09-23. A pool
			// action refuses one too, since issue #1833's small engine halves:
			// see below.
			// AND A COOLDOWN, WHEN THE ROW'S SENTENCE STATES ONE. Issue #1833
			// group D part 2, ruled 2026-09-30: an own stack takes none by
			// default, and an explicit one starts when the stack is granted.
			// A TICK TAKEN GRANTS NO STACK ON `hit_taken` (Feasting's random buff, ruled 2026-10-26, issue #2538 batch
			// 3) because `NoteHitTaken` no longer raises the event for a tick, since 2026-12-21.
			if (bLanded && !StackedThisEvent.Contains(Action.StackKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.StackKey);
				// AND A ROW WITH NO CAP, WHOSE STACKS LAPSE ALONE (traps layer 3, M4).
				if (Action.bOwnStacksLapseAlone)
				{
					if (!RefusedByTouchOfNothing(Action))
					{
						GrantOwnStackLastingAlone(Action.StackKey, Action.StackSeconds);
					}
				}
				else
				{
					if (!RefusedByTouchOfNothing(Action))
					{
						// A MARKED PASSIVE ROW'S STACK GRANTED BY A KILL LASTS THE CHAIN'S EXTRA SECONDS LONGER: Unbroken
						// Chain, "Kills in a chain may be 0.25 seconds further apart per point". Since the Soul Collector
						// tree's slice 5 (2026-12-20), ruled B, only the rows marked in the data (`KillChainStackKeys`):
						// the Death trees' slice C6c lengthened every passive row's kill stack, by the "Passive_" key
						// prefix, which reached Trophy of the Strong too. An enchantment's kill stack keeps its window.
						const float ChainSeconds =
							Event == FName(TEXT("kill")) && KillChainStackKeys.Contains(Action.StackKey)
							? KillChainSecondsHeld()
							: 0.0f;
						GrantOwnStack(Action.StackKey, Action.StackSeconds + ChainSeconds, Action.StackCap);
					}
				}
				NoteTriggerFired(Action);
			}
			continue;
		}
		// HEALTH LOWERED TO A SHARE OF ITS MAXIMUM, never raised. Issue #1833
		// group D part 2, ruled 2026-09-30: "You start every dungeon floor at
		// 30%-50% of your maximum HP". A player already below it keeps its health.
		if (Action.bHealthCap)
		{
			if (bLanded && TriggerReady(Action))
			{
				if (UCataclysmVitalAttributeSet* Vitals =
						const_cast<UCataclysmVitalAttributeSet*>(
							GetSet<UCataclysmVitalAttributeSet>()))
				{
					const float Cap = Vitals->GetMaxHealth() * Action.Percent / 100.0f;
					if (Cap > 0.0f && Vitals->GetHealth() > Cap)
					{
						SetNumericAttributeBase(
							UCataclysmVitalAttributeSet::GetHealthAttribute(), Cap);
					}
				}
				NoteTriggerFired(Action);
			}
			continue;
		}
		// A SMITE OR A HEAL OF EVERY ENEMY NEARBY. Issue #1833 group D part 3,
		// ruled 2026-10-01. Landed only, once per row per event. Its cooldown
		// starts when it is released, whether or not anything stood in reach,
		// as the Nova's interval does: "you smite all nearby enemies" does not
		// make the smite depend on there being one.
		if (Action.Nearby != ECataclysmNearbyAction::None)
		{
			// AND, FOR A ROW THAT COUNTS, ONLY ON THE Nth OF ITS EVENTS INSIDE ITS
			// WINDOW. Issue #1833 group E part 3. Asked last, so only an event that
			// could act is counted.
			// AND A ROW WITH A CHANCE ROLLS LAST, so a failed roll starts no wait (Seismic Slam, the War trees' engine
			// slice E2, 2026-11-27). A row with none always passes.
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action) && CountedToNth(Action) && ChancePercentComesUp(Action.ChancePercent, HitOfTheWearer))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				ActOnNearby(Action, EventAmount);
				NoteTriggerFired(Action);
			}
			continue;
		}
		// THE REMAINING DAMAGE OF THE WEARER'S OWN DAMAGE OVER TIME. Issue #1833
		// group D part 4, ruled 2026-10-01. Landed only, once per row per event.
		// Around the wearer, every effect ends once dealt, and the cooldown starts
		// whether or not anything stood in reach, as a nearby action's does. On
		// the event's target, only for an event naming one, and nothing ends.
		if (Action.RemainingDamage != ECataclysmRemainingDamage::None)
		{
			AActor* Self = GetAvatarActor();
			const bool bNearby = Action.RemainingDamage == ECataclysmRemainingDamage::Nearby;
			if (bLanded && Self && (bNearby || EventTarget)
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (bNearby)
				{
					for (AActor* Other : UCataclysmTargeting::FindEnemiesInSphere(
							 Self->GetWorld(), Self, Self->GetActorLocation(),
							 NearbyActionRadiusCm * FCataclysmRowAreas::OfTheSkillARowNames(this, Action.RequiredTags)))
					{
						UCataclysmSkillEffects::DealRemainingDamageOverTime(
							Self, Other, Action.Percent, Action.Ailment, /*bEndEach=*/true);
					}
				}
				else
				{
					// AND SEEN (2026-12-23): what it still had to suffer bursts out of it.
					const FVector Stood = EventTarget->GetActorLocation();
					if (UCataclysmSkillEffects::DealRemainingDamageOverTime(
							Self, const_cast<AActor*>(EventTarget), Action.Percent, Action.Ailment, /*bEndEach=*/false) > 0)
					{
						const UCataclysmSkillTemplate* const Its = SkillARowNames(Action);
						if (!Its || !Its->DrawWhatBurstOut(*EventTarget, Stood))
						{
							FCataclysmSkillVisuals::PlayForAnyStrike(Self, ECataclysmVisualMoment::Blast, Stood, Stood, PaidAtOnceSeenCm);
						}
					}
				}
				NoteTriggerFired(Action);
			}
			continue;
		}
		// A BLAST FROM AN ENEMY THAT DIED CARRYING THE WEARER'S AILMENT. Ruled
		// 2026-10-07. Landed only, once per row per event, and only for an event
		// that names who died and carries its maximum health. What the blast and
		// the copies are is `UCataclysmContagion::BlastFromTheDying`'s.
		if (Action.bBlastFromTheDying)
		{
			AActor* Dead = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			const float Blast = EventAmount * Action.Percent / 100.0f;
			if (bLanded && Dead && Self && Blast > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				UCataclysmContagion::BlastFromTheDying(Self, Dead, Blast, EventTags);
			}
			continue;
		}
		// A STUN ON EVERY ENEMY NEAR AN ENEMY THAT DIED CARRYING THE WEARER'S
		// AILMENT. Ruled 2026-10-08, for "Chronomancer's Time-Lock (6-Piece
		// Bonus)". Landed only, once per row per event, and only for an event
		// that names who died.
		//
		// ONE ROLL FOR THE DEATH, and then every enemy in reach is stunned or
		// none is; not a roll for each enemy. The value is the chance, where 100
		// is always, compared as the status actions compare theirs.
		//
		// NOT REACHED AT DEPTH ONE. An afflicted enemy that dies to a row's own
		// action is heard while this character is already acting, and only a
		// blast is kept then; see `PoolActionDepth`.
		if (Action.bStunNearTheDying)
		{
			AActor* Dead = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Dead && Self && Action.StackSeconds > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Pinned = CVarStatusRoll.GetValueOnAnyThread();
				const bool bTimeLockComesUp = Action.Percent >= 100.0f
					|| (Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f))
						< Action.Percent;
				if (bTimeLockComesUp)
				{
					NoteTriggerFired(Action);
					UCataclysmContagion::StunNearTheDying(Self, Dead, Action.StackSeconds);
				}
			}
			continue;
		}
		// A SHARE OF WHAT A BLOCK REMOVED, PAID BACK TO THE ATTACKER. Issue #1833
		// group E part 3, ruled 2026-10-02: as retaliation pays, through the
		// attacker's armour and resistance, never retaliated against, never a
		// critical strike or a leech, and scaled by none of the wearer's
		// increases. Landed only, once per row per event, and only for a block
		// that names its attacker and removed something.
		if (Action.bReflectBlocked)
		{
			AActor* Attacker = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			const float Reflected = EventAmount * Action.Percent / 100.0f;
			if (bLanded && Attacker && Self && Reflected > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				FCataclysmHitDelivery Delivery;
				Delivery.bCannotBeRetaliatedAgainst = true;
				Delivery.bCannotCriticallyStrike = true;
				Delivery.bCarriesNoWeaponSubType = true;
				Delivery.bCannotLeech = true;
				// AND MARKED AS A BLOW RETURNED FOR A BLOW TAKEN, as a retaliation payment is. Issue #2749 (B1).
				Delivery.bIsRetaliation = true;
				UCataclysmSkillEffects::ApplyDirectDamage(Self, Attacker, Reflected, Delivery);
				NoteTriggerFired(Action);
			}
			continue;
		}
		// A DIRECT HIT ON THE EVENT'S OTHER CHARACTER, at the row's value as a percentage of the wearer's attack
		// damage. Ruled 2026-10-07 for "When you evade a ranged attack, throw an attack dealing 20-70% of your
		// attack damage at that enemy": a direct hit and not a projectile. Landed only, once per row per event,
		// and only for an event that names a character other than the wearer who is still alive.
		//
		// PRICED BY `ApplyHit`, as a skill's damage percentage is and as a nearby smite's is: weapon damage times
		// the percentage, through the wearer's own increases. With no skill tags, so only unscoped rows reach it.
		//
		// IT CANNOT BE EVADED, so the character struck never evades it and never raises a `dodge` for it. AND IT IS
		// MARKED A ROW'S ANSWER TO AN EVENT, so it is not recorded as the wearer's first blow on that character.
		// Everything else about it is an ordinary hit of the wearer's.
		//
		// DEALT INSIDE THIS LOOP, which runs one level deep. The hit's own announcements reach `ActOnEvent`
		// while this call is running and are dropped: it acts on none of the wearer's `hit_dealt`,
		// `first_hit_dealt`, `critical_strike` or `kill` rows.
		// BLADE ECHO AND THOUSAND CUTS, the Death trees' slice C6e (2026-11-25), as ruled (Q6): on a kill, an instant hit
		// of the row's per cent of weapon damage on the strongest enemy within 10 metres, the one just slain left out;
		// Thousand Cuts puts the wearer beside it first. Dealt inside this loop, as the strike below is, so its own
		// kill acts on none of the wearer's rows and cannot chain. SINCE THE SHADOW TREE'S SLICE S5 (2026-12-20)
		// neither prefers the wearer's own mark; only the Lunge enchantment's `dash_to_strongest_and_strike` still
		// does, as its sentence says. AND SINCE 2026-12-21 THE TWO THAT MOVE THE WEARER GO ONLY WHERE A MOVE THE PLAYER
		// DID NOT CHOOSE MAY GO (`MoveBesideTheStrongestNear`), the checks Cut and Run makes below.
		if (Action.bStrikeStrongestNear || Action.bDashToStrongestAndStrike || Action.bStrikeNearestNear
			|| Action.bDashToStrongestStrikeIfMarked)
		{
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			const bool bMayAct = bLanded && Self && Action.Percent > 0.0f && !UCataclysmSkillEffects::IsDead(Self);
			AActor* Struck =
				bMayAct ? UCataclysmDebuffs::StrongestEnemyNear(Self, Self, StrongestNearReachCm) : nullptr;
			// OR THE NEAREST LIVING ENEMY THAT NEAR, for `strike_nearest_near` (the War trees' engine slice E2,
			// 2026-11-27). The sphere search answers nearest first; the event's own character, dead on a kill, is passed
			// over.
			if (Action.bStrikeNearestNear)
			{
				Struck = nullptr;
				if (bLanded && Self && Action.Percent > 0.0f && !UCataclysmSkillEffects::IsDead(Self))
				{
					for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(
							 GetWorld(), Self, Self->GetActorLocation(), StrongestNearReachCm))
					{
						if (Near && Near != EventTarget && !UCataclysmSkillEffects::IsDead(Near))
						{
							Struck = Near;
							break;
						}
					}
				}
			}
			// AND ON A ROLL OF ITS CHANCE, WHEN THE ROW STATES ONE: the Soul Collector's Gleaning, "Each kill has a 5% chance
			// per point to strike the strongest enemy within 10 metres" (issue #2951). A row stating none strikes every time.
			if (Struck && Struck != EventTarget && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action)
				&& ChancePercentComesUp(Action.ChancePercent, HitOfTheWearer))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				// THE MOVE FIRST, AND THE STRIKE IS FOR THE ONE IT WENT TO. With no enemy it may go to, the wearer stays where
				// it is and strikes nobody, and no wait begins.
				const FVector StepsFrom = Self->GetActorLocation();
				if (Action.bDashToStrongestAndStrike || Action.bDashToStrongestStrikeIfMarked)
				{
					Struck = MoveBesideTheStrongestNear(Self, EventTarget, Action.bDashToStrongestAndStrike);
					if (!Struck)
					{
						continue;
					}
				}
				NoteTriggerFired(Action);
				// THOUSAND CUTS STRIKES ONLY AN ENEMY THE WEARER HAS MARKED, and has moved the wearer either way (J10
				// (a)).
				if (Action.bDashToStrongestStrikeIfMarked && !HoldsShadowMarkOn(Struck))
				{
					continue;
				}
				// AND BLADE ECHO'S BLADE IS CERTAIN TO BLEED AN ENEMY THE WEARER HAS MARKED: the blow's own Bleed
				// chance is raised to 100 for this one hit, so the Bleed is laid and sized as any Bleed of that hit is
				// (J7 (a)), and a higher chance is kept as it was. A Soul Collector's Gleaning holds no mark and is
				// unchanged.
				const bool bCertainBleed = Action.bStrikeStrongestNear && HoldsShadowMarkOn(Struck);
				if (bCertainBleed)
				{
					UCataclysmAilments::SetChanceAtLeastOn(Struck, this, TEXT("Bleed"), BladeEchoBleedChancePercent);
				}
				FCataclysmHitDelivery Delivery;
				Delivery.bCannotBeEvaded = true;
				Delivery.bIsARowsAnswerToAnEvent = true;
				// AS MANY STRIKES AS THE ROW'S EVENT VALUE SAYS, for the nearest enemy's (one when it says none):
				// Unstoppable Force's "strikes the nearest enemy three times" (the War trees' engine slice E2). Each its
				// own hit, so each rolls its own critical strike and pays its own leech; the struck may die between.
				const int32 Strikes = Action.bStrikeNearestNear ? FMath::Clamp(FMath::RoundToInt32(Action.EventValue), 1, 10)
																: 1;
				// SEEN AS THE SKILL THE ROW NAMES, and then without the general burst: the Lunge enchantment's second step.
				const UCataclysmSkillTemplate* const SeenAs = Action.bDashToStrongestAndStrike ? SkillARowNames(Action) : nullptr;
				const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(SeenAs && SeenAs->ShowsWhomItStrikes(), Struck);
				for (int32 Strike = 0; Strike < Strikes && !UCataclysmSkillEffects::IsDead(Struck); ++Strike)
				{
					UCataclysmSkillEffects::ApplyHit(Self, Struck, Action.Percent, FGameplayTagContainer(), Delivery);
				}
				if (bCertainBleed)
				{
					UCataclysmAilments::ClearChanceSetBy(this);
				}
				if (SeenAs && IsValid(Struck))
				{
					SeenAs->DrawAnAddedStep(StepsFrom, *Struck);
				}
			}
			continue;
		}
		// CUT AND RUN, the owner's Berserker tree edit of 2026-12-21: "each enemy you kill moves you to the nearest other
		// enemy you can see within 6 metres of it". Measured from the SLAIN enemy, not the wearer, as the sentence says; the
		// sphere search answers nearest first and the slain is passed over. SEEN FROM WHERE THE WEARER STANDS, and with
		// room beside it, the Shadow's checks (`PlaceBesideInSight`), so no kill, one by damage over time from another
		// room included, carries the wearer through a wall or into a pit. NOR INTO A CHASM NOR OUT OF A 1 ON 1 ARENA, which
		// a move the player pressed a button for may do (`AutomaticMoveMayEndAt`). One that fails is passed over for the
		// next nearest. It strikes nothing. No wait of its own: "each enemy you kill", so two kills of one attack move the
		// wearer twice.
		if (Action.bMoveToNearestOfTheSlain)
		{
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Self && EventTarget && Action.Percent > 0.0f && !UCataclysmSkillEffects::IsDead(Self)
				&& !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(
						 GetWorld(), Self, EventTarget->GetActorLocation(), Action.Percent * 100.0f))
				{
					if (Near && Near != EventTarget && !UCataclysmSkillEffects::IsDead(Near)
						&& UCataclysmMovement::PlaceBesideInSight(Self, Near))
					{
						break;
					}
				}
			}
			continue;
		}
		// A DIRECT BLOW OF A SHARE OF THE WEARER'S MAXIMUM HEALTH ON THE EVENT'S OTHER CHARACTER, once per row per event,
		// landed only, with the row's own trigger clock. The War trees' engine slice E2 (2026-11-27): Dead Weight and
		// Immovable Object strike the character whose crowd control was received or refused, Fortified Mind the
		// attacker whose blow was blocked, Seismic Slam the enemy struck.
		if (Action.bStrikeTargetOfMaximumHealth)
		{
			AActor* Other = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			const float Amount = MaximumHealthNow() * Action.Percent / 100.0f;
			// AND A ROW WITH A CHANCE ROLLS LAST (Seismic Slam, the War trees' engine slice E2, 2026-11-27).
			if (bLanded && Other && Self && Other != Self && Amount > 0.0f && !UCataclysmSkillEffects::IsDead(Other)
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action)
				&& ChancePercentComesUp(Action.ChancePercent, HitOfTheWearer))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, Amount, ARowsAnswerDelivery());
			}
			continue;
		}
		// EVERY ENEMY THAT NEAR AND THAT LOW, EXECUTED: Killing Blow (the War trees' engine slice E2, 2026-11-27). A direct
		// loss of the health left, as an execute's is, sent by the wearer; never a Boss. Once per row per event.
		if (Action.bExecuteNearbyBelow)
		{
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Self && Action.Percent > 0.0f && Action.EventValue > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(
						 GetWorld(), Self, Self->GetActorLocation(), Action.EventValue * 100.0f))
				{
					const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Near);
					if (!Theirs || !CanBeExecuted(Near))
					{
						continue;
					}
					const float Health = Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
					const float Maximum = Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
					if (Health > 0.0f && Maximum > 0.0f && Health < Maximum * Action.Percent / 100.0f)
					{
						UCataclysmSkillEffects::ReduceHealthDirectly(Self, Near, Health);
					}
				}
			}
			continue;
		}
		// FERVOUR FOR EACH 1% OF MAXIMUM HEALTH THE EVENT CARRIED, never above the maximum: Vampiric Fury (the War trees'
		// engine slice E2, 2026-11-27). Paid as every gain is, through `GainStated`, then held to the maximum, so neither
		// the gain nor `class_resource_generation` takes the pool past it.
		if (Action.bFervourPerPercentOfMaxHealth)
		{
			const float Maximum = MaximumHealthNow();
			const FGameplayAttribute Pool = UCataclysmClassResourceAttributeSet::GetClassResourceAttribute();
			const FGameplayAttribute Top = UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute();
			if (bLanded && EventAmount > 0.0f && Maximum > 0.0f && Action.Percent > 0.0f && HasAttributeSetForAttribute(Pool)
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Before = GetNumericAttribute(Pool);
				const float Ceiling = GetNumericAttribute(Top);
				if (Before < Ceiling)
				{
					NoteTriggerFired(Action);
					const FCataclysmFervourSource FervourLogSource(this, TEXT("gain on an event, held to the bar"));
					UCataclysmFervour::GainStated(
						this, FMath::Min(Ceiling - Before, Action.Percent * EventAmount / Maximum * 100.0f));
					if (GetNumericAttribute(Pool) > Ceiling)
					{
						SetNumericAttributeBase(Pool, Ceiling);
					}
				}
			}
			continue;
		}
		// FERVOUR OF SO MANY SECONDS OF FRENZY'S DRAIN: Carnage (2026-11-27). Its one second is the row's cooldown.
		if (Action.bFrenzyDrainFervour)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				const float PerSecond = StatForSkill(FName(FCataclysmBerserkerStates::DrainPerSecondStat),
													 FGameplayTagContainer(), 0.0f);
				if (PerSecond > 0.0f && Action.Percent > 0.0f)
				{
					StackedThisEvent.Add(Action.TriggerKey);
					NoteTriggerFired(Action);
					UCataclysmFervour::GainStated(this, PerSecond * Action.Percent, /*bForAKill=*/true);
				}
			}
			continue;
		}
		// A KILL INSIDE THE RETALIATION RADIUS BURSTS FOR THE LAST RETALIATION PAYMENT: Spreading Thorns (2026-11-27).
		if (Action.bRetaliationBurstOnKill)
		{
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			const AActor* Slain = EventTarget;
			const float Radius = UCataclysmRetaliation::RadiusMetresFor(this);
			if (bLanded && Self && Slain && LastRetaliationTaken > 0.0f && Action.EventValue > 0.0f
				&& Action.Percent > 0.0f && Radius > 0.0f
				&& FVector::Dist(Self->GetActorLocation(), Slain->GetActorLocation()) <= Radius * 100.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				FCataclysmHitDelivery Burst;
				Burst.bIsRetaliation = true;
				// AND THE FOUR A RETURNED BLOW CARRIES, as Blood for Blood's does (ruled 2026-12-03, A').
				Burst.bCannotBeRetaliatedAgainst = true;
				Burst.bCannotCriticallyStrike = true;
				Burst.bCarriesNoWeaponSubType = true;
				Burst.bCannotLeech = true;
				for (AActor* Near : UCataclysmTargeting::FindEnemiesInSphere(
						 GetWorld(), Self, Slain->GetActorLocation(), Action.EventValue * 100.0f))
				{
					if (Near != Slain)
					{
						UCataclysmSkillEffects::ApplyDirectDamage(
							Self, Near, LastRetaliationTaken * Action.Percent / 100.0f, Burst);
					}
				}
			}
			continue;
		}
		// COLOSSUS CASTS EARTHQUAKE WHERE THE WEARER LANDS (the War weapon skills' slice WS1, issue #2972). The row's
		// conditions (in Wrath, a two-handed weapon) are judged before this, as every row's are.
		if (Action.bCastsEarthquakeByFervour)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (CastEarthquakeByFervour(Action.Percent))
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// THE GADGET DESTROYED BURSTS: Volatile Construction (the War trees' window 2, 2026-11-28), its maximum health at
		// the row's share to the enemies within 4 m, through the Ferryman's burst.
		if (Action.bGadgetExplodes)
		{
			const ACataclysmMinion* Gone = Cast<ACataclysmMinion>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			const UAbilitySystemComponent* Its = Gone ? UCataclysmTargeting::AbilitySystemOf(Gone) : nullptr;
			const float Maximum = Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
			if (bLanded && Gone && Gone->IsGadget() && Self && Maximum > 0.0f && Action.Percent > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				UCataclysmFervour::BurstTheSlain(Self, Gone, Gone->GetActorLocation(), Maximum, Action.Percent);
			}
			continue;
		}
		// THE WEARER'S GADGETS ATTACK WHAT THE WEARER HIT: Coordinated Strike (window 2). The wearer's own blow only.
		if (Action.bGadgetsAttackHitEnemy)
		{
			AActor* Self = GetAvatarActor();
			AActor* Enemy = const_cast<AActor*>(EventTarget);
			static const FGameplayTag ByAGadget =
				FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Gadget")), /*ErrorIfNotFound=*/false);
			static const FGameplayTag ByATrap =
				FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false);
			static const FGameplayTag ByADeployable =
				FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Deployable")), /*ErrorIfNotFound=*/false);
			static const FGameplayTag ByAMinion =
				FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Minion")), /*ErrorIfNotFound=*/false);
			const bool bNotTheWearersOwn = EventTags
				&& ((ByAGadget.IsValid() && EventTags->HasTag(ByAGadget)) || (ByATrap.IsValid() && EventTags->HasTag(ByATrap))
					|| (ByADeployable.IsValid() && EventTags->HasTag(ByADeployable))
					|| (ByAMinion.IsValid() && EventTags->HasTag(ByAMinion)));
			if (bLanded && Self && IsValid(Enemy) && !UCataclysmSkillEffects::IsDead(Enemy) && !bNotTheWearersOwn
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Multiplier = 1.0f + FMath::Max(0.0f, Action.Percent) / 100.0f;
				bool bAny = false;
				if (ACataclysmMinion::CoordinatedStrikeReachesEveryGadgetFor(Self))
				{
					for (ACataclysmMinion* Each : ACataclysmMinion::DevicesOf(Self))
					{
						if (Each && Each->CanFireAShotAt(Enemy))
						{
							QueueGadgetShot(Each, Enemy, Multiplier);
							bAny = true;
						}
					}
				}
				else if (ACataclysmMinion* Nearest =
							 ACataclysmMinion::GadgetThatCanFireNearestTo(Self, Self->GetActorLocation(), 0.0f, Enemy))
				{
					QueueGadgetShot(Nearest, Enemy, Multiplier);
					bAny = true;
				}
				if (bAny)
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// THE GADGET MOVE COOLDOWN CUT FOR A GADGET DESTROYED: Scrap and Rebuild (ruled 2026-11-28), window 2.
		if (Action.bGadgetMoveCooldownCut)
		{
			const ACataclysmMinion* Gone = Cast<ACataclysmMinion>(EventTarget);
			if (bLanded && Gone && Gone->IsGadget() && Action.Percent > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				CutNextGadgetMoveCooldown(Action.Percent);
			}
			continue;
		}
		// THE GADGET JUST PLACED, EMPOWERED OR OVERCLOCKED: Overcharge and Overclock (the War trees' window 2, 2026-11-28).
		if (Action.bGadgetEmpowered || Action.bGadgetOverclocked)
		{
			ACataclysmMinion* Placed = Cast<ACataclysmMinion>(const_cast<AActor*>(EventTarget));
			if (bLanded && Placed && Placed->IsGadget() && Action.Percent > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				const bool bFree = IsEmpowermentFree(Placed);
				if (Action.bGadgetEmpowered)
				{
					Placed->Empower(Action.Percent, Action.EventValue, bFree);
				}
				else
				{
					Placed->BeginOverclock(Action.Percent, bFree);
				}
			}
			continue;
		}
		// EVERY OTHER GADGET PULLED TO THE ONE JUST PLACED: Forward Operating Base (the War trees' window 2, 2026-11-28).
		if (Action.bGadgetsPulledToPlaced)
		{
			ACataclysmMinion* Placed = Cast<ACataclysmMinion>(const_cast<AActor*>(EventTarget));
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Placed && Self && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				ACataclysmMinion::PullOtherGadgetsTo(Self, Placed);
			}
			continue;
		}
		// THE HIT STRUCK AGAIN LATER: Phantom Blades (2026-11-27). Never for an echo's own hit.
		if (Action.bEchoStrikeLater)
		{
			const UWorld* World = GetWorld();
			if (bLanded && EventTarget && World && !bStrikingAnEcho && Action.Percent > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				FPendingEcho Echo;
				Echo.Target = const_cast<AActor*>(EventTarget);
				Echo.DueAtSeconds = World->GetTimeSeconds() + FMath::Max(0.0f, Action.EventValue);
				Echo.Percent = Action.Percent;
				if (EventTags)
				{
					Echo.Tags = *EventTags;
				}
				PendingEchoes.Add(Echo);
			}
			continue;
		}
		// OR STRUCK AGAIN FOR A SHARE OF WHAT IT SENT: Flaying Lash's second crack (WAR-WHP-H-4, ruled 2026-12-10). The
		// share is taken now, of `HitBeingAnnouncedSent`, which is nought for a tick, a retaliation payment and a minion's
		// own blow, so none of those makes an echo. Struck by `StrikeDueEchoes` when its time comes.
		if (Action.bEchoHitLater)
		{
			const UWorld* World = GetWorld();
			const float Share = HitBeingAnnouncedSent * Action.Percent / 100.0f;
			if (bLanded && EventTarget && World && !bStrikingAnEcho && Share > 0.0f
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				HoldAnEchoOfThisHit(EventTarget, Share, Action.EventValue, EventTags, SkillARowNames(Action));
			}
			continue;
		}
		// THE NEXT RETALIATION DEALS MORE, the larger of it and what is held: Spiteful (the War trees' engine slice E2).
		if (Action.bNextRetaliationMore)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				NextRetaliationMorePercent = FMath::Max(NextRetaliationMorePercent, Action.Percent);
			}
			continue;
		}
		// THE OWN STACKS OF EVERY ROW OF THE ROW'S NODE, REMOVED: Killing Rhythm and Consecutive Blocks (the War trees'
		// engine slice E2, 2026-11-27). Landed only, once per row per event.
		if (Action.bRemoveOwnStacks)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				RemoveOwnStacksOf(Action.OwnStacksRemovedOf);
			}
			continue;
		}
		// A DIRECT BLOW OF A SHARE OF THE HEALTH THE EVENT'S OTHER CHARACTER IS MISSING (Coup de Grace), and a knockback
		// of it (Whirlwind). Once per row per event, landed only. The War trees' engine slice E2 (2026-11-27).
		if (Action.bStrikeTargetOfTargetMissingHealth || Action.bKnockBackTarget)
		{
			AActor* Other = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Other && Self && Other != Self && Action.Percent > 0.0f
				&& !UCataclysmSkillEffects::IsDead(Other) && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				if (Action.bKnockBackTarget)
				{
					const FVector Stood = Other->GetActorLocation();
					UCataclysmSkillEffects::ApplyKnockback(Self, Other, Action.Percent * 100.0f);
					if (const UCataclysmSkillTemplate* const Its = SkillARowNames(Action))
					{
						Its->ShowWhomARowPushed(*Other, Stood);
					}
				}
				else if (const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Other))
				{
					const float Missing = FMath::Max(0.0f,
						Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
						- Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()));
					if (Missing > 0.0f)
					{
						UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, Missing * Action.Percent / 100.0f,
																  ARowsAnswerDelivery());
					}
				}
			}
			continue;
		}
		// A NEXT-ATTACK BONUS OF A SHARE OF ARMOUR, the larger of it and what is held. The same slice. (A share of
		// maximum health was the other until the owner's Bulwark tree edit of 2026-12-21 removed Mountain's Wrath's.)
		if (Action.NextAttackBonusOf > 0)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				// THE EVENT'S AMOUNT IS ADDED TO WHAT IS HELD: the blocked damage, Unbreakable Will (2026-11-27), and
				// the retaliation dealt, Blood Oath (the owner's Bulwark tree edit, 2026-12-21).
				if (Action.NextAttackBonusOf == 3)
				{
					NextAttackBonusStore += FMath::Max(0.0f, EventAmount) * Action.Percent / 100.0f;
					continue;
				}
				const UCataclysmCombatAttributeSet* Combat = GetSet<UCataclysmCombatAttributeSet>();
				const float Of =
					StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(), Combat ? Combat->GetArmor() : 0.0f);
				NextAttackBonusStore = FMath::Max(NextAttackBonusStore, Of * Action.Percent / 100.0f);
			}
			continue;
		}
		if (Action.bStrikeTarget)
		{
			AActor* Other = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Other && Self && Other != Self && Action.Percent > 0.0f
				&& !UCataclysmSkillEffects::IsDead(Other)
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NoteTriggerFired(Action);
				FCataclysmHitDelivery Delivery;
				Delivery.bCannotBeEvaded = true;
				// AND IT IS NOT RECORDED AS THE WEARER'S FIRST BLOW ON THAT CHARACTER. Ruled 2026-10-07: recorded
				// here, while no row of the wearer's can act, it would remove a `first_hit_dealt` row's effect
				// for every enemy this row strikes first.
				Delivery.bIsARowsAnswerToAnEvent = true;
				UCataclysmSkillEffects::ApplyHit(Self, Other, Action.Percent, FGameplayTagContainer(), Delivery);
			}
			continue;
		}
		// AN EXECUTE OF THE ENEMY THE HIT LEAVES BELOW A SHARE OF ITS HEALTH. Ruled 2026-10-12 under the owner's
		// delegation, for "Strike skills have a 10%-20% chance to execute enemies below 15% HP". Landed only, once
		// per row per event, only for an event that names a character other than the wearer and carries what reached
		// its health, and only for a character that may be executed: never a Boss or a Cataclysm Boss, and never a
		// creature no damage reaches. See `CanBeExecuted`.
		//
		// ONLY A HIT THAT TOOK SOMETHING FROM HEALTH. A judgement of the writing session. The death is credited by
		// the record the hit leaves on the enemy, and a hit that took nothing from health leaves none.
		//
		// THE ROLL IS MADE HERE AND THE SHARE OF HEALTH IS JUDGED LATER. This loop runs before the hit's damage is
		// written, so the enemy still holds what it held before the hit. A row whose roll comes up leaves a request
		// on the enemy, and the enemy's attribute set acts on it when the damage is written. See `AskToBeExecuted`.
		// The row's trigger cooldown is asked here and is started only when the execute kills.
		if (Action.bExecuteTarget)
		{
			AActor* Other = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Other && Self && Other != Self && EventAmount > 0.0f
				&& Action.Condition == ECataclysmStatCondition::TargetHealthBelowPercent
				&& Action.ConditionValue > 0.0f && CanBeExecuted(Other)
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Pinned = CVarExecuteRoll.GetValueOnAnyThread();
				const float Roll =
					CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f));
				// A CHANCE OF 100 IS ALWAYS, compared rather than rolled, because `FRandRange` can return 100 itself.
				// Issue #2201; as a repeated skill's is above. A chance below 100 fails on a roll equal to it.
				if (Action.Percent >= 100.0f || Roll < Action.Percent)
				{
					if (UCataclysmAbilitySystemComponent* Struck = Cast<UCataclysmAbilitySystemComponent>(
							UCataclysmTargeting::AbilitySystemOf(Other)))
					{
						Struck->AskToBeExecuted(Self, Action.ConditionValue, Action.TriggerKey,
												Action.TriggerCooldownSeconds);
					}
				}
			}
			continue;
		}
		// A REPEAT OF THE SKILL JUST USED. Mechanism B2, ruled 2026-10-05. Only when the event names a skill, once
		// per row per event, rolled against the row's value, or against that value for each enemy near the wearer when
		// the row counts them (In Among Them, the owner's Ravager tree edit, 2026-12-21). ONE REPEAT FOR ONE USE: every
		// row that passes is counted here, and what is kept is the highest share among them.
		if (Action.bRepeatSkill)
		{
			if (bLanded && !SkillInHandName.IsNone() && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Chance = ScaledByItsRow(Action, Action.Percent);
				const float Pinned = CVarRepeatSkillRoll.GetValueOnAnyThread();
				const float Roll =
					CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f));
				// A CHANCE OF 100 IS ALWAYS, compared rather than rolled, because `FRandRange` can return 100
				// itself. Three authored rows state no chance and are written as 100. As a status row's is.
				if (Chance >= 100.0f || Roll < Chance)
				{
					const float Share = Action.RepeatSharePercent / 100.0f;
					if (PendingRepeatName.IsNone() || Share > PendingRepeatDamageShare)
					{
						PendingRepeatName = SkillInHandName;
						PendingRepeatAimPoint = SkillInHandAim;
						PendingRepeatDamageShare = Share;
					}
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// A USE THAT SPENDS THE ROW'S KEPT STACKS TO CAST ITS SKILL AGAIN. Ruled 2026-10-12 under the owner's
		// delegation. Only when the event names a skill, once per row per event, and only while the row holds at
		// least one stack: with none held a use does nothing extra. NO ROLL: the sentence states no chance.
		//
		// ONLY RECORDED HERE. Nothing is spent and nothing is drawn. This runs inside the used skill's activation,
		// where a skill cannot be granted, and whether the skill may be cast again by a row at all is a question
		// about its row in the skill table, which this component does not read. So
		// `UCataclysmTriggeredSkill::MakePendingKeptStackCasts` spends, draws and casts on the next tick, and
		// spends nothing for a skill no row may cast again.
		//
		// BESIDE A `repeat_skill` ROW AND NOT IN ITS PLACE. That row's one repeat is recorded above in its own
		// fields and this in others, so a wearer of both gets both.
		if (Action.bKeptStacksRepeatSkill)
		{
			if (bLanded && !SkillInHandName.IsNone() && !Action.KeptStackKey.IsNone()
				&& !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action)
				&& KeptStacksHeld(Action.KeptStackKey) > 0)
			{
				StackedThisEvent.Add(Action.TriggerKey);
				PendingKeptStackCastName = SkillInHandName;
				PendingKeptStackCastAimPoint = SkillInHandAim;
				FPendingKeptStackCast Asked;
				Asked.Key = Action.KeptStackKey;
				Asked.DamageShare = Action.Percent / 100.0f;
				PendingKeptStackCastRows.Add(Asked);
				NoteTriggerFired(Action);
			}
			continue;
		}
		// A KEPT STACK GAINED ON THE ROW'S EVENT, TOWARDS A FREE AND EMPOWERED NEXT ABILITY. Ruled 2026-10-17 (O7, O8),
		// for the Null Emperor 6-piece: "Every time you hit a silenced enemy, you gain a stack of 'Void.' At 10 stacks,
		// your next ability costs no mana and deals 100% more damage". Landed only, and once per row per event, as an
		// own stack is; to at most the row's cap, where the next gain changes nothing. NO TRIGGER COOLDOWN: a row that
		// counts never waits (ruled 2026-09-30). The row's condition, `target_is_silenced` on the shipped row, was
		// judged by `PoolActionAllowed` above, against the enemy struck. What the stacks buy is asked elsewhere: see
		// `NextAbilityIsFree` and `SpendFreeNextAbility`.
		if (Action.bKeptStacksFreeNextAbility)
		{
			if (bLanded && !Action.KeptStackKey.IsNone() && !StackedThisEvent.Contains(Action.KeptStackKey))
			{
				StackedThisEvent.Add(Action.KeptStackKey);
				if (!RefusedByTouchOfNothing(Action))
				{
					GainKeptStack(Action.KeptStackKey, Action.KeptStackCap);
				}
			}
			continue;
		}
		// A KEPT STACK GAINED ON THE ROW'S EVENT, TOWARDS A SPREAD OF EVERY DAMAGE OVER TIME. Ruled 2026-10-26 for the random
		// buff Plague (issue #2538, batch 4): "A stack each time the wearer lays a damage-over-time effect." Gained as the
		// row above gains, landed only, once per row per event, to the cap, with no trigger cooldown. What the stacks buy is
		// asked where an application is laid, after `dot_applied` returns: see `UCataclysmSkillEffects::ApplyDamageOverTime`.
		if (Action.bKeptStacksSpreadDots)
		{
			if (bLanded && !Action.KeptStackKey.IsNone() && !StackedThisEvent.Contains(Action.KeptStackKey))
			{
				StackedThisEvent.Add(Action.KeptStackKey);
				if (!RefusedByTouchOfNothing(Action))
				{
					GainKeptStack(Action.KeptStackKey, Action.KeptStackCap);
				}
			}
			continue;
		}
		// A ROLL FOR THE USE IN HAND: IT DEALS NO DAMAGE, OR INCREASED DAMAGE. Ruled 2026-10-06. Asked as a repeat
		// is: only when the event names a skill, once per row per event, rolled against the row's value. A row for
		// cooldown abilities is not rolled at all for a skill without one. The use takes the answer as it is paid
		// for; see `TakePendingUseNoDamage`.
		if (Action.bUseDealsNoDamage || Action.bUseDealsIncreasedDamage || Action.bUseHitsAllNearby
			|| Action.bUseHitsItsUser)
		{
			if (bLanded && !SkillInHandName.IsNone() && !StackedThisEvent.Contains(Action.TriggerKey)
				&& (!Action.bOnlyASkillWithACooldown || bSkillInHandHasCooldown) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Pinned = CVarUseOutcomeRoll.GetValueOnAnyThread();
				// A USE THAT DEALS NO DAMAGE OR HITS ITS USER IS BAD FOR THE WEARER, so a holder of "Chance rolls on your
				// hits are made twice and the worse result kept" keeps the LOWER draw for it, which makes it likelier;
				// the higher for the two outcomes that help. The coordinating session's ruling R1, 2026-12-18: "worse"
				// means worse for you.
				const bool bOutcomeHelpsTheWearer = !Action.bUseDealsNoDamage && !Action.bUseHitsItsUser;
				const float Roll = CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer,
					Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f), bOutcomeHelpsTheWearer);
				// A CHANCE OF 100 IS ALWAYS, compared rather than rolled, as a repeated skill's is above and for
				// the reason given there. No authored row states 100 here yet. Issue #2201; see also
				// `RollAndResetCooldowns`. A chance below 100 is as it was: a roll equal to it fails.
				if (Action.Percent >= 100.0f || Roll < Action.Percent)
				{
					if (Action.bUseDealsNoDamage)
					{
						bPendingUseNoDamage = true;
					}
					else if (Action.bUseHitsItsUser)
					{
						// THE LARGEST SHARE OF THE ROWS THAT PASSED. The use takes it and deals nobody else anything.
						PendingUseSelfHitSharePercent =
							FMath::Max(PendingUseSelfHitSharePercent, Action.UseSelfHitSharePercent);
					}
					else if (Action.bUseHitsAllNearby)
					{
						// THE FURTHEST OF THE ROWS THAT PASSED, in centimetres.
						PendingUseHitsAllCm = FMath::Max(PendingUseHitsAllCm, Action.UseHitsAllMetres * 100.0f
							* FCataclysmRowAreas::OfTheSkillARowNames(this, Action.RequiredTags));
					}
					else
					{
						PendingUseIncreasePercent += Action.UseIncreasePercent;
					}
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// AN ENEMY KILLED EXPLODES FOR ITS OVERKILL. Ruled 2026-10-07. ONLY RECORDED HERE, once per row per
		// event: the largest share of the rows that asked. The explosion can kill, and that kill has to reach
		// the rows again, which it could not from inside this loop's one level; so whoever raised the event
		// takes the share when this returns and makes the explosion then. See
		// `TakePendingOverkillExplosionSharePercent`. No roll and no trigger cooldown: the sentence has neither.
		if (Action.bExplodeVictimForOverkill)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				PendingOverkillExplosionSharePercent =
					FMath::Max(PendingOverkillExplosionSharePercent, Action.Percent);
				// AND ITS RADIUS, THE LARGEST ANY ROW THAT ASKED GIVES, as the coordinating session ruled for Passed On
				// (the Death trees' slice C4c1, 2026-11-25). A passive node's row, whose trigger key begins `Passive_`,
				// reaches `OverkillExplosionRadiusMetresStat` when the character holds it; an item's row, and a passive
				// row without the stat, the old radius. So holding Passed On never shrinks an item's explosion.
				const bool bPassiveRow =
					Action.TriggerKey.ToString().StartsWith(UCataclysmPassiveTree::PassiveEnchantmentPrefix);
				const float StatedMetres = bPassiveRow
					? StatForSkill(FName(OverkillExplosionRadiusMetresStat), FGameplayTagContainer(), 0.0f)
					: 0.0f;
				const float RowRadiusCm = StatedMetres > 0.0f ? StatedMetres * 100.0f
															  : UCataclysmSkillEffects::OverkillExplosionRadiusCm;
				PendingOverkillExplosionRadiusCm = FMath::Max(PendingOverkillExplosionRadiusCm, RowRadiusCm);
			}
			continue;
		}
		// AN ENEMY KILLED BURSTS FOR A SHARE OF ITS MAXIMUM HEALTH: The Ferryman, the Death trees' slice C4c1
		// (2026-11-25). ONLY RECORDED HERE, once per row per event, the largest share of the rows that asked, as the
		// overkill explosion is above and for its reason; the kill handler takes it and makes the burst. See
		// `TakePendingSlainBurstSharePercent`. No roll and no trigger cooldown: the sentence has neither.
		// AND RELENTLESS'S, which lays a Bleed and a Poison on what it lands on (the Shadow tree's slice S6,
		// 2026-12-20): one burst still, of the largest share, laying them if any row that asked lays them.
		if (Action.bBurstSlainForMaximumHealth || Action.bBurstSlainLayingBleedAndPoison)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				PendingSlainBurstSharePercent = FMath::Max(PendingSlainBurstSharePercent, Action.Percent);
				bPendingSlainBurstLaysBleedAndPoison |= Action.bBurstSlainLayingBleedAndPoison;
			}
			continue;
		}
		// THE WEARER'S BLEED LEFT ON AN ENEMY THAT DIED, PASSED TO THE STRONGEST ENEMY NEAR IT: Blood Debt, the Death
		// trees' slice C4c2 (2026-11-25). Landed only, once per row per event, for an event naming who died; the row's
		// required tag keeps it to a death carrying the wearer's Bleed. `Percent` is the seconds it is dealt over.
		if (Action.bPassBleedLeftToStrongest)
		{
			AActor* Dead = const_cast<AActor*>(EventTarget);
			AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Dead && Self && Action.Percent > 0.0f && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				UCataclysmDebuffs::PassBleedLeftToStrongest(Self, Dead, Action.Percent);
			}
			continue;
		}
		// THE EVENT MAKES THE NEXT LANDED HIT WITHIN `Percent` SECONDS A CRITICAL STRIKE: the Shadow's Slip on an
		// evasion and Brim at a full bar; Chain Execution on a kill from the Death trees' slice C4d1 (2026-11-25) until
		// the Shadow tree's slice S4, 2026-12-20, which made it an own stack of critical strike multiplier. Once per
		// row per event, landed only; a grant inside the window sets it to the full window again rather than adding a
		// second charge, as ruled.
		// TWICE ANSWERED'S OWN ROW DOES NOTHING HERE: it was rolled before the loop.
		if (Action.bNextHitCriticalTwice)
		{
			continue;
		}
		if (Action.bNextHitCritical)
		{
			const UWorld* World = GetWorld();
			// A VALUE OF NOUGHT IS "UNTIL USED": Brim's "your next hit", which states no time. The Death trees' slice C6a
			// (2026-11-25), a judgement recorded there.
			if (bLanded && World && Action.Percent >= 0.0f && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				NextHitCriticalUntilSeconds = Action.Percent > 0.0f ? World->GetTimeSeconds() + Action.Percent
																	 : TNumericLimits<float>::Max();
				// AND HOW MANY CRITICAL STRIKES IT HOLDS: the larger of what it held and this grant, two when this
				// evasion was doubled above, never more (the Death trees' slice C6b4, as ruled). Only an evasion can be
				// doubled: only `dodge` rolls the doubling.
				NextHitCriticalCharges = FMath::Max(NextHitCriticalCharges, bCriticalStrikesTwice ? 2 : 1);
			}
			continue;
		}
		// THE ENERGY SHIELD'S RECHARGE STARTED AT ONCE: Quick Ward, the Shadow tree's slice S3 (2026-12-20). Once per
		// row per event, landed only.
		if (Action.bStartShieldRecharge)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (ACataclysmCharacterBase* Wearer = Cast<ACataclysmCharacterBase>(GetAvatarActor()))
				{
					Wearer->StartShieldRechargeNow();
				}
			}
			continue;
		}
		// AN ENEMY KILLED EXPLODES FOR A SHARE OF THE BLOW THAT KILLED IT. Ruled 2026-10-21 (traps layer 4, F10 to F12), for
		// "Enemies killed by traps explode", whose row requires `Type.Trap`. ONLY RECORDED HERE, once per row per event,
		// the largest share of the rows that asked, as the overkill explosion is above and for its reason; the kill site
		// takes it. See `TakePendingKillingBlowExplosionSharePercent`. No roll and no trigger cooldown.
		if (Action.bExplodeVictimForKillingBlow)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				PendingKillingBlowExplosionSharePercent =
					FMath::Max(PendingKillingBlowExplosionSharePercent, Action.Percent);
				PendingKillingBlowExplosionRadiusCm = FMath::Max(PendingKillingBlowExplosionRadiusCm,
					UCataclysmSkillEffects::KillingBlowExplosionRadiusCm
						* FCataclysmRowAreas::OfTheSkillARowNames(this, Action.RequiredTags));
			}
			continue;
		}
		// A TRIGGER OF A DIFFERENT HELD SKILL. Ruled 2026-10-06. Asked as a repeat is: only when the event names a
		// skill, once per row per event, rolled against the row's value. What is kept is which kind of row passed;
		// one trigger is made for the use, and `UCataclysmTriggeredSkill::MakePendingHeldTrigger` picks the skill.
		if (Action.bTriggerHeldSkill || Action.bTriggerHeldSpell)
		{
			if (bLanded && !SkillInHandName.IsNone() && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Pinned = CVarTriggerHeldSkillRoll.GetValueOnAnyThread();
				const float Roll =
					CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer, Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f));
				// A CHANCE OF 100 IS ALWAYS, compared rather than rolled, as a repeated skill's is above and for
				// the reason given there. No authored row states 100 here yet. Issue #2201; see also
				// `RollAndResetCooldowns`. A chance below 100 is as it was: a roll equal to it fails.
				if (Action.Percent >= 100.0f || Roll < Action.Percent)
				{
					PendingHeldTriggerUsedName = SkillInHandName;
					PendingHeldTriggerAimPoint = SkillInHandAim;
					if (Action.bTriggerHeldSpell)
					{
						bPendingHeldTriggerSpell = true;
					}
					else
					{
						bPendingHeldTriggerCooldownSkill = true;
					}
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// THE WEARER'S NO-DAMAGE WINDOW, for the row's seconds. Issue #1833 group
		// E part 2, ruled 2026-10-02. Landed only, once per row per event, and
		// its cooldown starts when it opens: "(10s cd)".
		if (Action.bDamageImmunity)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (!RefusedByTouchOfNothing(Action))
				{
					GrantDamageImmunity(Action.Percent);
				}
				NoteTriggerFired(Action);
			}
			continue;
		}
		// THE WEARER IS MOVED TO A RANDOM REACHABLE POINT NEARBY. Ruled 2026-10-12 under the owner's delegation, for
		// "Teleport to a random location within 4 meters when hit". Landed only, once per row per event. Not on a tick
		// of damage over time, which since 2026-12-21 does not raise `hit_taken` at all. The row's value is the furthest
		// it may be moved, in metres.
		//
		// ITS COOLDOWN STARTS ONLY WHEN THE WEARER WAS MOVED. A hit that finds no point starts no wait.
		//
		// THE HIT IS ALREADY TAKEN. `hit_taken` is raised by the attribute set after the hit's damage is written to
		// health, so the hit that moves the wearer is taken in full where the wearer stood.
		if (Action.bTeleportRandomly)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (TeleportTheWearerRandomly(Action.Percent))
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// A STATUS ON THE OTHER CHARACTER OF THE EVENT. Issue #1833 group E part
		// 1, ruled 2026-10-01. Landed only, once per row per event, and only for
		// an event naming that character. A chance row rolls its value; a
		// seconds row always applies. The cooldown starts only when the status
		// was applied, as a random damage over time's does below.
		// A STATUS LAID ON THE WEARER NEEDS NO OTHER CHARACTER. Ruled 2026-10-06. Only the chance form rolls; the
		// seconds form and the times form always apply.
		if (Action.ApplyStatus != ECataclysmApplyStatus::None && Action.bStatusOnTheWearer)
		{
			// A TICK TAKEN DRAWS NO STATUS ON `hit_taken` (Chaotic Barrier's random buff, ruled 2026-10-26, issue #2538
			// batch 4, and since 2026-12-21 the "Random Debuff" row too), because `NoteHitTaken` no longer raises the
			// event for a tick.
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				const float Pinned = CVarStatusRoll.GetValueOnAnyThread();
				// AN AILMENT ON THE WEARER IS BAD FOR THE WEARER, so a holder of "Chance rolls on your hits are made twice
				// and the worse result kept" keeps the LOWER draw for it; any other status, the higher. Ruling R1.
				const bool bComesUp = Action.ApplyStatus != ECataclysmApplyStatus::Chance
					|| Action.Percent >= 100.0f
					|| CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer,
						   Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f),
						   /*bSuccessIsGoodForTheRoller=*/!StatusIsAnAilmentOfTheTable(Action.StatusName))
						< Action.Percent;
				if (bComesUp && ApplyStatusToTheWearer(Action))
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		if (Action.ApplyStatus != ECataclysmApplyStatus::None)
		{
			AActor* Other = const_cast<AActor*>(EventTarget);
			if (bLanded && Other && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				// THE CHANCE, where 100 is always. Compared as at most rather than
				// rolled, because `FRandRange` can return 100 itself.
				const float Pinned = CVarStatusRoll.GetValueOnAnyThread();
				// A SIZED ROW ALWAYS APPLIES: its value is a size and not a chance (traps layer 3).
				const bool bComesUp = Action.ApplyStatus == ECataclysmApplyStatus::Seconds
					|| Action.ApplyStatus == ECataclysmApplyStatus::Sized
					|| Action.Percent >= 100.0f
					|| CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer,
						   Pinned >= 0.0f ? Pinned : FMath::FRandRange(0.0f, 100.0f))
						< Action.Percent;
				// APPLIED BY THE AVATAR, as a random damage over time is below.
				AActor* Applier = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
				// "Non-critical hits cannot inflict ailments" (D2-4): a status of the ailment table is not laid by a
				// non-critical hit of a holder's. Stagger and silence are not ailments and are laid as before.
				const bool bMayLayIt = bHitMayInflictAilments || !StatusIsAnAilmentOfTheTable(Action.StatusName);
				if (bComesUp && bMayLayIt
					&& ApplyStatusOf(Action, Applier, Other, EventAmount, DealtForAnAilment(EventAmount)))
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// A RANDOM DAMAGE OVER TIME ON THE OTHER CHARACTER OF THE EVENT. Issue
		// #1833 group D, ruled 2026-09-30. Landed only, once per row per event,
		// only for an event naming that character and carrying what reached its
		// health, and only past the owner's ruling of 2026-11-26: the blow dealt
		// more than nought, its shield's part counted (`DealtForAnAilment`), and
		// left the target alive. The tenth of maximum health #917 asked is gone.
		if (Action.bRandomDamageOverTime)
		{
			AActor* Other = const_cast<AActor*>(EventTarget);
			if (bLanded && Other && !StackedThisEvent.Contains(Action.TriggerKey)
				&& TriggerReady(Action)
				&& UCataclysmAilments::BlowCanCarryAnAilment(Other, DealtForAnAilment(EventAmount)))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				// THE CHANCE, where 100 is always. Compared as at most rather than
				// rolled, because `FRandRange` can return 100 itself.
				const bool bComesUp = Action.Percent >= 100.0f
					|| CataclysmChanceRolls::WorseOfTwo(HitOfTheWearer, FMath::FRandRange(0.0f, 100.0f)) < Action.Percent;
				// APPLIED BY THE AVATAR, the actor a blow of this character is
				// credited to, which for the player is the character and not
				// the player state that owns this component.
				AActor* Applier = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
				// A BLEED ONLY WHEN THE BLOW REACHED HEALTH, which is what the event's amount is for a hit.
				if (bComesUp && bHitMayInflictAilments
					&& UCataclysmAilments::ApplyRandomDamageOverTime(Applier, Other,
						UCataclysmAilments::BlowCanCarryABleed(Other, EventAmount)))
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// EVERY GADGET THE WEARER COMMANDS FIRES ONCE, AT ONCE. Ruled 2026-10-19 (C1-C4), for "When you die, all your
		// active traps and gadgets immediately trigger simultaneously"; the trap half is `trigger_traps_nearby`. SINCE
		// ISSUE #3201 (2026-12-09) THE ROW HANGS ON `health_falls_below` AT 25%, "When your health falls below 25%, all
		// your active traps and gadgets immediately trigger. (1 minute cd)", and no row hangs on `player_death`; the
		// action still answers either. Landed only, once per row per event. ALL INSIDE THIS ONE CALL (C3). Each
		// gadget's cast is the player's skill, so its blows' own events on the wearer reach this function at depth one
		// and are dropped. A TRIGGER COOLDOWN SINCE #3201: a health line can be crossed again after a heal, where a
		// death could not, so the row states 60 seconds.
		if (Action.bGadgetsCastNow)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				ACataclysmMinion::FireEveryGadgetAtTheDeathOf(GetAvatarActor());
				NoteTriggerFired(Action);
			}
			continue;
		}
		// THE WEARER'S RUNNING BUFFS END: every running timed self buff and every running aura (`EndRunningBuffs`).
		// Issue #3201 (2026-12-09), for "When your health falls below 50%, all your buffs are removed. (1 minute cd)".
		// Landed only, once per row per event, and the row's trigger cooldown starts whether or not anything was
		// running, because the line was crossed either way.
		if (Action.bEndBuffs)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				EndRunningBuffs();
				NoteTriggerFired(Action);
			}
			continue;
		}
		// THE OTHER CHARACTER OF THE EVENT IS SLOWED BY THE ROW'S PER CENT FOR ITS STACK SECONDS. Ruled 2026-10-21 (traps
		// layer 3, M3 (b)), for "Traps apply a 20%-35% slow to triggered enemies for 2-4 seconds" on `trap_triggered`,
		// whose other character is the enemy that set the trap off. Landed only, once per row per event; applied by the
		// avatar, as a status is above. AND THE OWNER'S RULE FOR EVERY AILMENT A ROW LAYS ON ANOTHER CHARACTER, against the
		// event's amount (what the trap's cast took from that enemy in its largest blow) or the announced hit's landed
		// figure: more than nought dealt, its shield's part counted, on a living target (the owner's ruling of 2026-11-26).
		// From 2026-10-21 ("Follow the tenth rule") until then it was the tenth of maximum health of #917.
		if (Action.bSlowForSeconds)
		{
			AActor* Slowed = const_cast<AActor*>(EventTarget);
			if (bLanded && Slowed && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				AActor* Slower = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
				if (UCataclysmAilments::BlowCanCarryAnAilment(Slowed, DealtForAnAilment(EventAmount)))
				{
					if (Slower && UCataclysmAilments::ApplySlowOfStrength(Slower, Slowed, Action.Percent, Action.StackSeconds))
					{
						NoteTriggerFired(Action);
					}
				}
				// NO BLOW HAS QUALIFIED YET: THE SLOW WAITS FOR A LATER BLOW OF THE SAME CAST (brief 60c), at these figures.
				else if (GetWorld() && SkillTrapRaisingItsTrigger.IsValid())
				{
					FLateSkillTrapSlow Late;
					Late.Trap = SkillTrapRaisingItsTrigger;
					Late.Enemy = Slowed;
					Late.StrengthPercent = Action.Percent;
					Late.Seconds = Action.StackSeconds;
					Late.UntilSeconds = GetWorld()->GetTimeSeconds() + SkillTrapLateSlowSeconds;
					LateSkillTrapSlows.Add(Late);
				}
			}
			continue;
		}
		// THE EVENT SKILL'S AILMENT CHANCES, ROLLED WITH NO BLOW. Issue #3098, Part 4(b). Landed only, once per row per
		// event. The wearer's chances with the event's tags, the row's value added to its ailment's, on every enemy within
		// the row's Event Value in metres, or on the event's other character. See `RollSkillAilmentsAction`.
		if (Action.bRollSkillAilments)
		{
			AActor* Roller = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
			if (bLanded && Roller && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				TMap<FName, float> Chances =
					UCataclysmAilments::ChancesFor(this, EventTags ? *EventTags : FGameplayTagContainer());
				if (const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindWithTag(Action.Ailment))
				{
					Chances.FindOrAdd(FName(Kind->DataName)) += Action.Percent;
				}
				TArray<AActor*> Rolled;
				if (Action.EventValue > 0.0f)
				{
					Rolled = UCataclysmTargeting::FindEnemiesInSphere(GetWorld(), Roller, Roller->GetActorLocation(),
																	  Action.EventValue * 100.0f
							* FCataclysmRowAreas::OfTheSkillARowNames(this, Action.RequiredTags));
				}
				else if (EventTarget)
				{
					Rolled.Add(const_cast<AActor*>(EventTarget));
				}
				bool bRolledOnAny = false;
				for (AActor* Target : Rolled)
				{
					if (IsValid(Target) && Target != Roller && !UCataclysmSkillEffects::IsDead(Target))
					{
						bRolledOnAny = true;
						// A NEGATIVE FIGURE: no blow, so a bleed asks whether the target's shield is down.
						// NOTHING FOR A NON-CRITICAL HIT OF A HOLDER of "Non-critical hits cannot inflict ailments"
						// (D2-4), and each chance drawn twice for a hit of a holder of "Chance rolls on your hits are
						// made twice and the worse result kept" (D2-5). The new-code drawbacks' slice 5.
						if (bHitMayInflictAilments)
						{
							TMap<FName, float> AgainstIt = Chances;
							UCataclysmAilments::AddWhatTheTargetGives(
								this, EventTags ? *EventTags : FGameplayTagContainer(), Target, AgainstIt);
							UCataclysmAilments::RollChancesOn(AgainstIt, Roller, Target, /*DealtToHealth=*/-1.0f,
															  /*bIsBlunt=*/false, /*bCritical=*/false, /*Skill=*/nullptr,
															  /*LaidByAMinion=*/nullptr, /*RolledForAHitOf=*/HitOfTheWearer);
						}
					}
				}
				if (bRolledOnAny)
				{
					NoteTriggerFired(Action);
				}
				// AND IT IS SEEN ON THEM AS THE SKILL'S OWN WOUND, where a use of a skill the row names rolled it (Blood Frenzy's).
				if (const FCataclysmAilmentKind* const Kind = !EventTarget && !Action.RequiredTags.IsEmpty() ? UCataclysmAilments::KindWithTag(Action.Ailment) : nullptr)
				{
					for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
					{
						if (const UCataclysmSkillTemplate* const Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
							Skill && Skill->IsActive() && Skill->SkillTags.HasAll(Action.RequiredTags))
						{
							Skill->DrawWhatARowLaid(Rolled, FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
						}
					}
				}
			}
			continue;
		}
		// THE PLAYER'S OTHER TRAPS ARMED, OR SET OFF. Ruled 2026-10-22 (traps layer 5, H1 to H11). Landed only, once per
		// row per event; NO TRIGGER COOLDOWN BY DEFAULT (H9): each event is bounded by the chain guard and the cap on
		// standing traps. A ROW MAY STATE ONE SINCE ISSUE #3201 (2026-12-09): the trap half on `health_falls_below`
		// states 60 seconds. A row with none is always ready.
		if (Action.bArmTrapsNearby || Action.bSetOffTrapsNearby)
		{
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (ActOnSkillTrapsNearby(Action, Event, EventTarget) > 0)
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// THE WEARER'S NEAREST GADGET FIRES AT THE ENEMY THAT SET THE TRAP OFF. Ruled 2026-10-22 (traps layer 6, J1 to
		// J10). Landed only, once per row per event; NO MORE OFTEN THAN ITS OWN TRIGGER COOLDOWN SAYS, for a row that states
		// one (2026-12-21). FOR A ROW THAT COUNTS, ONLY ON THE Nth TRAP
		// TRIGGERED, with no window (J4). A THIRD TRIGGER WITH NO ENEMY, OR WITH NO GADGET WHOSE SHOT REACHES IT, SPENDS NOTHING
		// (ruled 2026-12-23, in place of J5's "still starts the count again"): the next trap triggered asks again. RECORDED HERE AND FIRED AT DEPTH NOUGHT, by the drain above.
		if (Action.bGadgetFiresAtTrapEnemy)
		{
			// THE KEY TAKEN BEFORE THE COUNT, so two copies of the row count one trap once: one count per player (J4).
			if (bLanded && !StackedThisEvent.Contains(Action.TriggerKey) && TriggerReady(Action))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (CountedToNth(Action))
				{
					if (QueueGadgetShotAtTrapEnemy(Action, EventTarget))
					{
						NoteTriggerFired(Action);
					}
					else
					{
						KeepTheCountFull(Action);
					}
				}
			}
			continue;
		}
		// TITANFALL (2026-11-25): on a landed big hit, with what got through. Its own clock (`TryTitanfall`), not the
		// trigger's, because the lethal-blow branch may already have fired it for this hit.
		if (Action.bTitanfall)
		{
			if (bLanded)
			{
				TryTitanfall(EventAmount);
			}
			continue;
		}
		// SCRAP MINES, V5b1 (2026-11-25): on an event naming the gadget gone, a scrap trap where it stood.
		if (Action.bScrapMine)
		{
			if (bLanded && EventTarget && TriggerReady(Action)
				&& ACataclysmMinion::LeaveScrapTrapOf(Cast<ACataclysmMinion>(EventTarget), Action.Percent / 100.0f,
													  Action.EventValue * 100.0f))
			{
				NoteTriggerFired(Action);
			}
			continue;
		}
		// SATURATION, TRAIL OF WIRE AND WHERE THEY FALL (V5a, 2026-11-25, and the owner's approval of 2026-12-21): a copy of
		// the last trap placed, queued for the next tick.
		if (Action.bCopyLastTrap)
		{
			if (bLanded && TriggerReady(Action) && QueueLastTrapCopy(Action, EventTarget))
			{
				NoteTriggerFired(Action);
			}
			continue;
		}
		// CROSSFIRE, V5a (2026-11-25): landed only, on an event naming the enemy struck.
		if (Action.bCrossfire)
		{
			if (bLanded && EventTarget && TriggerReady(Action) && RepeatFromDevices(Action, EventTarget) > 0)
			{
				NoteTriggerFired(Action);
			}
			continue;
		}
		// COUNTERFIRE, V4b (2026-11-25): landed only, on an event naming the attacker, with the row's second.
		if (Action.bCounterfire)
		{
			if (bLanded && EventTarget && TriggerReady(Action) && QueueCounterfire(Action, EventTarget) > 0)
			{
				NoteTriggerFired(Action);
			}
			continue;
		}
		// BAITED'S TAUNT, V4a (2026-11-25): landed only, on an event naming the trap, with the row's trigger cooldown.
		if (Action.bTauntNearTrap)
		{
			if (bLanded && EventTarget && TriggerReady(Action))
			{
				if (TauntEnemiesNearTrap(Action, const_cast<AActor*>(EventTarget)) > 0)
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// THOUSAND DEATHS' CHAIN, V3b (2026-11-25): landed only, on an event naming the enemy struck, once per row per
		// event, with the row's trigger cooldown. `PoolActionAllowed` above has judged its two conditions.
		if (Action.bFrenzyChain)
		{
			if (bLanded && EventTarget && TriggerReady(Action) && !StackedThisEvent.Contains(Action.TriggerKey))
			{
				StackedThisEvent.Add(Action.TriggerKey);
				if (ChainFromStruck(Action, EventTarget) > 0)
				{
					NoteTriggerFired(Action);
				}
			}
			continue;
		}
		// AND ONLY A LANDED EVENT MOVES A POOL, since issue #1833's small engine
		// halves. "Every hit you take deals an additional 5%-10% of your maximum
		// HP as bonus damage" is a pool action on `hit_taken`, and an evaded blow
		// is not a hit: ruled 2026-09-23. Only `hit_taken` and `melee_hit_taken`
		// pass an unlanded event, and no pool row named either before that row,
		// measured 2026-09-25, so no row that existed changes.
		if (!bLanded || !TriggerReady(Action))
		{
			continue;
		}
		// A KILL PAYS NO FERVOUR WHILE A BUFF TAKES ITS HOLDER'S KILLS FOR TIME (Cold Blood's skill enchantment,
		// DTH-SW-P-4, 2026-12-21): "your kills give no Fervour". A row that spends Fervour on a kill is not a payment and
		// still acts. BEFORE THE CHANCE BELOW, so a refused payment rolls nothing. The buff was lengthened where the kill was
		// credited (`UCataclysmFervour::GainOnOwnKill`).
		static const FName KillEvent(TEXT("kill"));
		static const FName ClassResourcePool(TEXT("class_resource"));
		if (Event == KillEvent && Action.Pool == ClassResourcePool && Action.Percent > 0.0f
			&& UCataclysmSelfBuffSkill::TakingKillsForTime(this))
		{
			continue;
		}
		// A ROW WITH A CHANCE ROLLS FIRST, so a failed roll pays nothing and starts no wait (the Death trees' slice
		// C6b3, 2026-11-25, for Tear Loose).
		if (!PoolActionChanceComesUp(Action, HitOfTheWearer))
		{
			continue;
		}
		ApplyPoolAction(Action, EventTags, EventAmount);
		NoteTriggerFired(Action);
	}
}

const TCHAR* UCataclysmAbilitySystemComponent::TeleportRandomlyAction = TEXT("teleport_randomly");
const TCHAR* UCataclysmAbilitySystemComponent::GadgetsCastNowAction = TEXT("gadgets_cast_now");

/**
 * Pins the direction `TeleportTheWearerRandomly` moves its character in, for tests: degrees from the world's X axis
 * towards its Y axis. Negative, the default, asks the navigation system for a random reachable point. Ruled
 * 2026-10-12. A PINNED POINT IS TAKEN AS REACHABLE: the navigation system is not asked, because a world made for an
 * automation test has none.
 */
static TAutoConsoleVariable<float> CVarTeleportRandomlyDegrees(
	TEXT("Cataclysm.TeleportRandomlyDegrees"), -1.0f,
	TEXT("Pins the direction, in degrees, a teleport-when-hit enchantment moves its wearer in. Negative asks the navigation system."),
	ECVF_Default);

/**
 * With the direction pinned, how far `TeleportTheWearerRandomly` moves its character, as a share of the row's metres
 * from 0 to 1. Read only while `Cataclysm.TeleportRandomlyDegrees` is nought or above. Held to 0 to 1, so no pin
 * moves a character further than its row states.
 */
static TAutoConsoleVariable<float> CVarTeleportRandomlyShare(
	TEXT("Cataclysm.TeleportRandomlyShare"), 1.0f,
	TEXT("With Cataclysm.TeleportRandomlyDegrees pinned, the share of the row's metres the wearer is moved, 0 to 1."),
	ECVF_Default);

/**
 * With the direction pinned, how far round each draw of `TeleportTheWearerRandomly` after the first is turned from the
 * one before, in degrees. Nought, the default, draws the pinned point every time, so a pinned point that fails leaves the
 * character where it stands. A test of a point being drawn again sets it.
 */
static TAutoConsoleVariable<float> CVarTeleportRandomlyTurnDegrees(
	TEXT("Cataclysm.TeleportRandomlyTurnDegrees"), 0.0f,
	TEXT("With Cataclysm.TeleportRandomlyDegrees pinned, the degrees each later draw is turned from the one before."),
	ECVF_Default);

bool UCataclysmAbilitySystemComponent::TeleportTheWearerRandomly(float Metres)
{
	AActor* Self = GetAvatarActor();
	UWorld* World = GetWorld();
	if (!Self || !World || Metres <= 0.0f || UCataclysmSkillEffects::IsDead(Self))
	{
		return false;
	}

	// NOT WHILE A MOVEMENT SKILL OF THE CHARACTER'S IS RUNNING. A lasting charge adds up its walk from where its
	// last search ended to where the character is now, and strikes what lies on that line; moved from outside, it
	// would count the move as ground walked and strike along it. A Flicker between arrivals is moved by its own
	// timer. A blink, a leap, a recall and a swap have ended by the time anything can hit, and are not running.
	// A judgement of the writing session: the character stays put and the skill goes on.
	//
	// BUT IN THE 0.3 SECONDS OF A LEAP OR A CHARGE IT IS MOVED, as a push moves it, and the blow falls where it then stands (ruled
	// 2026-12-23): until those took time, an item's move before the landing and one after it were the same.
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		const UCataclysmMovementSkill* const Running =
			Spec.IsActive() ? Cast<UCataclysmMovementSkill>(Spec.GetPrimaryInstance()) : nullptr;
		if (Running && !Running->bInTheAir)
		{
			return false;
		}
	}

	const FVector From = Self->GetActorLocation();
	const float ReachCm = Metres * 100.0f;
	const float PinnedDegrees = CVarTeleportRandomlyDegrees.GetValueOnAnyThread();
	UNavigationSystemV1* Navigation =
		PinnedDegrees >= 0.0f ? nullptr : FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);

	// ONE POINT AT A TIME, AND THE FIRST THAT PASSES EVERY CHECK IS TAKEN. One that fails is thrown away and another is
	// drawn, a fixed small number of times, and then the character stays. Ruled by the coordinating session on
	// 2026-12-21; until then only a point past the metres was drawn again.
	for (int32 Draw = 0; Draw < TeleportRandomlyDraws; ++Draw)
	{
		FVector Fitted = From;
		if (PinnedDegrees >= 0.0f)
		{
			// PINNED FOR A TEST, AND TAKEN AS REACHABLE. Along the ground, at the character's own height.
			const float Share = FMath::Clamp(CVarTeleportRandomlyShare.GetValueOnAnyThread(), 0.0f, 1.0f);
			const float Radians = FMath::DegreesToRadians(
				PinnedDegrees + CVarTeleportRandomlyTurnDegrees.GetValueOnAnyThread() * static_cast<float>(Draw));
			Fitted = From + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * (ReachCm * Share);
		}
		else
		{
			// THE NAVIGATION SYSTEM'S ANSWER, as `ACataclysmEnemyController` asks it for a place to roam to: a point on
			// the navigation mesh that a path exists to from here. NOT A const UWorld* above, for the reason given there.
			//
			// WITH NO NAVIGATION SYSTEM, OR NO POINT IN REACH, THE CHARACTER STAYS PUT. No fallback to an unchecked point:
			// a point nothing has said is reachable may be behind a wall or off the floor.
			FNavLocation Reachable;
			if (!Navigation || !Navigation->GetRandomReachablePointInRadius(From, ReachCm, Reachable))
			{
				return false;
			}

			// THE POINT IS ON THE GROUND AND THE CHARACTER'S PLACE IS ITS MIDDLE, so it stands half its own height
			// above the point. AND NO FURTHER THAN THE ROW'S METRES ALONG THE GROUND: see `TeleportRandomlyDraws`.
			Fitted = Reachable.Location + FVector(0.0f, 0.0f, Self->GetSimpleCollisionHalfHeight());
			if (FVector::Dist2D(From, Fitted) > ReachCm)
			{
				continue;
			}
		}

		// AND WHERE THE CHARACTER FITS. `FindTeleportSpot` moves the point out of anything that blocks the character's
		// collision, by the little a point on the navigation mesh can sit inside the floor, and refuses a point it
		// cannot make fit. A point it had to move past the row's metres is refused here.
		//
		// PAST THE METRES BY MORE THAN A HUNDREDTH OF A CENTIMETRE, AND NOT BY LESS. Corrected 2026-10-13. The pinned
		// point is built from a cosine and a sine held as floats, and the two do not make a vector of length exactly
		// one: at 90 degrees the cosine is -0.0000000437 and not nought, so a point pinned at the whole of 4 metres
		// measures 400.0000000000004 centimetres from the character, and at 180 degrees a row of 2 metres measures
		// 200.0000000000008. Compared with no allowance, both were past the metres and the character stayed put, which
		// the first compiled run of the tests showed. Over every whole degree the excess is at most 0.00007 centimetres
		// for the 20 metres the generator allows a row. The allowance is 0.01 centimetres, a tenth of a millimetre.
		// IT APPLIES TO A POINT THE NAVIGATION SYSTEM GAVE AS WELL, after the fit: such a point may now stand up to a
		// tenth of a millimetre past the row's metres.
		//
		// A POINT WITHIN ONE CENTIMETRE OF WHERE IT STANDS IS NO MOVE.
		//
		// AND THE PLAYER DID NOT CHOOSE THIS MOVE, so it never ends in a chasm and never takes them out of a 1 On 1 arena
		// they are inside.
		const double ReachAllowanceCm = 0.01;
		if (!World->FindTeleportSpot(Self, Fitted, Self->GetActorRotation())
			|| FVector::Dist2D(From, Fitted) > ReachCm + ReachAllowanceCm
			|| FVector::DistSquared(From, Fitted) <= 1.0f
			|| !UCataclysmMovement::AutomaticMoveMayEndAt(Self, Fitted))
		{
			continue;
		}

		// UNSWEPT AND UNCHECKED, as the dungeon's own relocations are: the fit was asked above, and a swept move would
		// stop at whatever stands between the two points, which a teleport does not cross.
		if (!Self->TeleportTo(Fitted, Self->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true))
		{
			return false;
		}

		// AND IT IS NOT MOVEMENT, and the standing-still clock starts again, as for every instant relocation since
		// issue #2388 (ruled 2026-10-24; until then this move left that clock alone). See `NoteRelocatedInstantly`.
		NoteRelocatedInstantly(Self->GetActorLocation() - From);
		return true;
	}

	// NO DRAW PASSED, SO THE CHARACTER STAYS PUT.
	return false;
}

bool UCataclysmAbilitySystemComponent::PoolActionAllowed(
	const FCataclysmPoolAction& Action,
	const FGameplayTagContainer* EventTags, const AActor* EventTarget) const
{
	// THE SAME TAG RULE THE STAT PIPELINE APPLIES, copied as a rule rather than
	// re-derived: `HasTag` matches a held tag against the required tag's children
	// as well, so a skill tagged `Type.AOE.PointBlank` satisfies a requirement of
	// `Type.AOE`. That hierarchy is why the design's tags are dotted.
	//
	// AN EVENT WITH NO TAGS CANNOT SATISFY A SCOPED ROW. A row scoped to melee
	// must not fire on an event that cannot say whether it was melee, so the
	// absence is a refusal rather than a pass.
	if (!Action.RequiredTags.IsEmpty())
	{
		if (!EventTags)
		{
			return false;
		}
		for (const FGameplayTag& Required : Action.RequiredTags)
		{
			if (!EventTags->HasTag(Required))
			{
				return false;
			}
		}
	}

	// "NOT A SPELL" IS JUDGED FROM THE EVENT'S OWN TAGS, AND ONLY HERE. Ruled 2026-10-17 (O6), for the Null Emperor's
	// "Your attacks": the event's skill is not a spell. An event with no tags is a hit no skill dealt, and that is not
	// a spell either. The stat pipeline is not asked: it is handed no event's tags.
	//
	// EITHER OF THE TWO CONDITIONS MAY BE IT since an action carries a second (V2b, 2026-11-25); judged here for both
	// and passed over below.
	const bool bIsASpell = EventTags && UCataclysmSkillEffects::IsSpell(*EventTags);
	if ((Action.Condition == ECataclysmStatCondition::HitDealtIsNotSpell
		 || Action.Condition2 == ECataclysmStatCondition::HitDealtIsNotSpell)
		&& bIsASpell)
	{
		return false;
	}

	// AND THE CONDITION IS JUDGED NOW, which is the whole difference from a stat
	// row: the pipeline asks a stat row's condition when something reads the
	// stat, and a pool moves at a moment instead.
	//
	// AND AGAINST THE EVENT'S OTHER CHARACTER, since issue #1833's cooldown reset
	// action: "Hitting a staggered enemy resets your heavy attack cooldown" asks
	// whether the enemy struck is staggered. The state is built the way a stat
	// row's is, through `WithTargetState` for whatever this condition asks of a
	// target. With no target it refuses, as every target condition does.
	// Measured 2026-09-25: the one action row with a condition before this asked
	// `health_below`, which reads the wearer, so it judges as it did.
	//
	// AN EXECUTE ROW'S SHARE OF HEALTH IS NOT JUDGED HERE. Ruled 2026-10-12. This runs before the hit's damage is
	// written to the enemy's health, and "below 15%" is judged on the health the hit leaves:
	// `ExecuteIfLeftBelow` judges it, by the same strict comparison, once the damage is written. Any other
	// condition on such a row is judged here as before; the generator accepts no other.
	//
	// AND THE SECOND CONDITION, IF ANY, JUDGED BESIDE THE FIRST against the same state (V2b, 2026-11-25). The generator
	// refuses a second condition on an execute row, whose one condition is judged after the hit.
	const bool bJudgedAfterTheHit = Action.bExecuteTarget
		&& Action.Condition == ECataclysmStatCondition::TargetHealthBelowPercent;
	const bool bAsksTheFirst = Action.Condition != ECataclysmStatCondition::Always
		&& Action.Condition != ECataclysmStatCondition::HitDealtIsNotSpell && !bJudgedAfterTheHit;
	const bool bAsksTheSecond = Action.Condition2 != ECataclysmStatCondition::Always
		&& Action.Condition2 != ECataclysmStatCondition::HitDealtIsNotSpell;
	if (bAsksTheFirst || bAsksTheSecond)
	{
		TArray<FCataclysmStatModifier> Asking;
		if (bAsksTheFirst)
		{
			FCataclysmStatModifier& First = Asking.AddDefaulted_GetRef();
			First.Condition = Action.Condition;
			First.ConditionValue = Action.ConditionValue;
		}
		if (bAsksTheSecond)
		{
			FCataclysmStatModifier& Second = Asking.AddDefaulted_GetRef();
			Second.Condition = Action.Condition2;
			Second.ConditionValue = Action.ConditionValue2;
		}
		const FCataclysmStatConditions State = WithTargetState(
			Asking, EventTarget,
			CurrentConditions(/*SkillHealthCostPercent=*/-1.0f,
							  FCataclysmBlowContext(),
							  /*MetresMovedBeforeBlow=*/-1.0f,
							  /*TargetDistanceMetres=*/-1.0f,
							  EventTarget && UCataclysmSkillEffects::IsStaggered(EventTarget)));
		if (bAsksTheFirst
			&& !UCataclysmStatPipeline::ConditionHolds(Action.Condition, Action.ConditionValue, State))
		{
			return false;
		}
		if (bAsksTheSecond
			&& !UCataclysmStatPipeline::ConditionHolds(Action.Condition2, Action.ConditionValue2, State))
		{
			return false;
		}
	}
	return true;
}

bool UCataclysmAbilitySystemComponent::CanBeExecuted(const AActor* Target)
{
	if (!Target || UCataclysmSkillEffects::IsDead(Target))
	{
		return false;
	}
	// NEVER A BOSS OR A CATACLYSM BOSS, AND NOTHING IS DONE TO A CREATURE THAT TAKES NO DAMAGE. `IsBoss` is the two
	// rungs from Boss up; a Herald is below it and may be executed. `TakesNoDamage` is The Reaper, and a creature
	// phased out or asleep. A character that is not an enemy character is neither.
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Target);
	return !Enemy || (!Enemy->IsBoss() && !Enemy->TakesNoDamage());
}

void UCataclysmAbilitySystemComponent::AskToBeExecuted(
	AActor* By, float BelowPercent, FName TriggerKey, float TriggerCooldownSeconds)
{
	if (!By || BelowPercent <= 0.0f)
	{
		return;
	}
	// THE LARGEST SHARE ASKED IS KEPT. A second row asking a smaller share changes nothing.
	if (ExecuteAsked.IsAsked() && ExecuteAsked.BelowPercent >= BelowPercent)
	{
		return;
	}
	ExecuteAsked.By = By;
	ExecuteAsked.BelowPercent = BelowPercent;
	ExecuteAsked.TriggerKey = TriggerKey;
	ExecuteAsked.TriggerCooldownSeconds = TriggerCooldownSeconds;
}

bool UCataclysmAbilitySystemComponent::ExecuteIfLeftBelow(const FExecuteAsked& Asked)
{
	// THE EXECUTION IS `KillIfLeftBelow`, which a cull shares. Factored out on 2026-10-19 for Reaper's Embrace's
	// ten-piece (C1), judging and killing exactly as before; what is left here is the request and the row's trigger
	// cooldown.
	AActor* By = Asked.By.Get();
	if (!Asked.IsAsked() || !By)
	{
		return false;
	}
	if (!ExecuteWithNoRow(By, Asked.BelowPercent))
	{
		return false;
	}
	if (UCataclysmAbilitySystemComponent* Asker = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(By)))
	{
		Asker->NoteExecuteMade(Asked.TriggerKey, Asked.TriggerCooldownSeconds);
	}
	return true;
}

bool UCataclysmAbilitySystemComponent::ExecuteWithNoRow(AActor* By, float BelowPercent)
{
	// MARKED AS AN EXECUTE WHILE IT KILLS, so the death notice built inside the kill says so: Reaper's Edge's double
	// Fervour reads it (the Death trees' slice C4d1, 2026-11-25). A cull, which shares `KillIfLeftBelow`, is not marked.
	TGuardValue<bool> Executing(bBeingExecuted, true);
	return KillIfLeftBelow(By, BelowPercent);
}

bool UCataclysmAbilitySystemComponent::KillIfLeftBelow(AActor* By, float BelowPercent)
{
	AActor* Struck = GetAvatarActor();
	if (!Struck || !By || BelowPercent <= 0.0f || !CanBeExecuted(Struck))
	{
		return false;
	}

	// ONLY WHEN THE DEATH WOULD BE CREDITED TO WHOEVER ASKED. `UCataclysmCombatEvents::NoteDeath` names the attacker
	// of the last blow on this record as the killer. The hit that asked wrote that record a moment ago; this refuses
	// if anything has written over it since.
	if (!LastBlow.IsOnRecord() || LastBlow.Attacker.Get() != By)
	{
		return false;
	}

	// STRICTLY BELOW THE SHARE, OF THE HEALTH HELD NOW, judged by the pipeline's own rule for
	// `target_health_below` and built as `WithTargetState` builds it, so the row's condition means here what it
	// means on every other row.
	const float Health = GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	FCataclysmStatConditions State;
	State.TargetHealthPercent = FCataclysmStatConditions::FromHealth(
		UCataclysmHealthDebt::HealthCounted(this),
		GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())).HealthPercent;
	if (Health <= 0.0f || !UCataclysmStatPipeline::ConditionHolds(
			ECataclysmStatCondition::TargetHealthBelowPercent, BelowPercent, State))
	{
		return false;
	}

	// THE HEALTH LEFT AND NO MORE, so there is nothing past it to report as overkill.
	UCataclysmSkillEffects::ReduceHealthDirectly(By, Struck, Health);
	// HELD WHEN STILL ALIVE: an enemy in a friendly Unholy Sigil keeps one health.
	return UCataclysmSkillEffects::IsDead(Struck);
}

void UCataclysmAbilitySystemComponent::NoteExecuteMade(FName TriggerKey, float TriggerCooldownSeconds)
{
	FCataclysmPoolAction Row;
	Row.TriggerKey = TriggerKey;
	Row.TriggerCooldownSeconds = TriggerCooldownSeconds;
	NoteTriggerFired(Row);
}

const TCHAR* UCataclysmAbilitySystemComponent::CullPercentPerSoulStrikeStackStat =
	TEXT("cull_percent_per_soul_strike_stack");
const TCHAR* UCataclysmAbilitySystemComponent::SoulPickedUpEvent = TEXT("soul_picked_up");
const TCHAR* UCataclysmAbilitySystemComponent::FervourDecayedEvent = TEXT("fervour_decayed");
const TCHAR* UCataclysmAbilitySystemComponent::FervourThresholdReachedEvent = TEXT("fervour_threshold_reached");

int32 UCataclysmAbilitySystemComponent::SoulStrikeStacksHeld() const
{
	// THE SIX-PIECE'S OWN ROWS, BY THE EVENT THAT GRANTS THEM. Each own-stack row's grant is a worn action on its event
	// carrying the row's key, `UCataclysmItemModifiers::OwnStackKeyFor` ("enchantment:stat"), the one `ActOnEvent`
	// grants under. Soul Strike's two rows grant on the same event in the same instant, so they hold the same count;
	// the most is read. A row counting hits in a row carries a key too and is not an own stack.
	static const FName SoulPicked(SoulPickedUpEvent);
	int32 Most = 0;
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.Event == SoulPicked && !Action.StackKey.IsNone() && !Action.bConsecutiveHits)
		{
			Most = FMath::Max(Most, OwnStacksHeld(Action.StackKey));
		}
	}
	return Most;
}

float UCataclysmAbilitySystemComponent::CullCapPercentFor(const AActor* Struck)
{
	// BY RUNG: 0 Common, 1 Elite, 2 Legendary, 3 Herald, and from `FirstBossRarityStep` up a boss
	// (`game/Data/EnemyRarities.csv`). A character that is not an enemy character has no rung and is Common (C3).
	const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Struck);
	if (!Enemy || Enemy->RarityStep <= 0)
	{
		return CommonCullCapPercent;
	}
	if (Enemy->IsBoss())
	{
		return 0.0f;
	}
	switch (Enemy->RarityStep)
	{
	case 1:
		return EliteCullCapPercent;
	case 2:
		return LegendaryCullCapPercent;
	default:
		return HeraldCullCapPercent;
	}
}

float UCataclysmAbilitySystemComponent::CullSharePercentAgainst(const AActor* Struck) const
{
	const AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!Struck || Struck == Self || !CanBeExecuted(Struck))
	{
		return 0.0f;
	}
	// THE ROW'S FIGURE TIMES THE STACKS, NO MORE THAN THE CAP (C3): min(5 x stacks, cap). With no tags, as every set
	// bonus's stat is asked: the ruled row states none, and the generator refuses one.
	const float PerStack = StatForSkill(FName(CullPercentPerSoulStrikeStackStat), FGameplayTagContainer(), 0.0f);
	const int32 Stacks = SoulStrikeStacksHeld();
	if (PerStack <= 0.0f || Stacks <= 0)
	{
		return 0.0f;
	}
	return FMath::Min(PerStack * static_cast<float>(Stacks), CullCapPercentFor(Struck));
}

float UCataclysmAbilitySystemComponent::AskToCullOnHit(AActor* Struck)
{
	AActor* Self = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	const float Share = CullSharePercentAgainst(Struck);
	if (Share <= 0.0f || !Self)
	{
		return 0.0f;
	}
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Struck));
	if (!Theirs)
	{
		return 0.0f;
	}
	Theirs->AskToBeCulled(Self, Share);
	return Share;
}

void UCataclysmAbilitySystemComponent::AskToBeCulled(AActor* By, float BelowPercent)
{
	if (!By || BelowPercent <= 0.0f)
	{
		return;
	}
	// THE LARGER SHARE IS KEPT, as `AskToBeExecuted` keeps it.
	if (CullAsked.IsAsked() && CullAsked.BelowPercent >= BelowPercent)
	{
		return;
	}
	CullAsked.By = By;
	CullAsked.BelowPercent = BelowPercent;
}

bool UCataclysmAbilitySystemComponent::CullIfLeftBelow(const FExecuteAsked& Asked)
{
	AActor* By = Asked.By.Get();
	return Asked.IsAsked() && By && KillIfLeftBelow(By, Asked.BelowPercent);
}

bool UCataclysmAbilitySystemComponent::ApplyStatusToTheWearer(const FCataclysmPoolAction& Action)
{
	AActor* Wearer = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!Wearer)
	{
		return false;
	}

	// THE AILMENT JUST APPLIED TO ANOTHER, ONCE, AT THE VALUE'S MULTIPLE OF ITS ORDINARY SIZE. "When you apply a
	// DOT, 1-4 stacks are applied to you". Ruled 2026-10-06.
	//
	// ONE APPLICATION AND NOT SEVERAL, because no ailment in this game stacks: a character carries one effect for
	// each, and a second of the same size only refreshes the first. Four applications would leave what one
	// leaves, and the row's roll would change nothing. The size is the magnitude `UCataclysmAilments::Apply`
	// already takes, which scales a damage over time's damage a tick.
	//
	// BY THE WEARER, ON THE WEARER. It raises no `dot_applied`, which is raised for another character only.
	if (Action.ApplyStatus == ECataclysmApplyStatus::Sized)
	{
		const FCataclysmAilmentKind* Applied = UCataclysmAilments::KindNamed(LastAppliedDotAilment);
		return Applied && Action.Percent > 0.0f
			&& UCataclysmAilments::Apply(Wearer, Wearer, *Applied, /*Magnitude=*/Action.Percent);
	}

	const bool bSeconds = Action.ApplyStatus == ECataclysmApplyStatus::Seconds;
	if (Action.StatusName.Equals(StaggerStatus, ESearchCase::IgnoreCase))
	{
		return UCataclysmSkillEffects::ApplyStagger(Wearer, Wearer,
			bSeconds ? Action.Percent : UCataclysmSkillEffects::StaggerSeconds);
	}
	if (Action.StatusName.Equals(StunStatus, ESearchCase::IgnoreCase))
	{
		// A DESIGNED STUN, which skips the stun's own threshold of damage and keeps its immunity window. For the
		// row's seconds; the generator accepts Stun on the seconds action only.
		return bSeconds && UCataclysmSkillEffects::ApplyStun(Wearer, Wearer, Action.Percent,
			/*DamageDealt=*/0.0f, /*bStunIsDesigned=*/true);
	}
	if (Action.StatusName.Equals(RandomDebuffStatus, ESearchCase::IgnoreCase))
	{
		return UCataclysmAilments::ApplyRandomDebuff(Wearer, Wearer, /*DealtToHealth=*/0.0f,
			/*bWithoutABlow=*/true) != nullptr;
	}
	// ONE OF THE WEARER'S RESISTANCES, DRAWN AND HELD AT NOUGHT UNTIL THIS FIRES AGAIN. Ruled 2026-10-12, for "Every 5
	// seconds, one of your resistances is reduced to 0 until this triggers again". Each firing draws again, and
	// the new draw takes the place of the last one. The row's period is the timer's and is not read here.
	if (Action.StatusName.Equals(RandomResistanceAtNoughtStatus, ESearchCase::IgnoreCase))
	{
		return HoldARandomResistanceAtNought();
	}
	// A RANDOM BUFF OR A RANDOM DEBUFF, AT EVEN ODDS. Ruled 2026-10-12, for "Shard of Anarchy (2-Piece Bonus): Every 30
	// seconds, a random buff or debuff is applied to you".
	if (Action.StatusName.Equals(RandomBuffOrDebuffStatus, ESearchCase::IgnoreCase))
	{
		return ApplyRandomBuffOrDebuff();
	}
	// A RANDOM BUFF, NEVER CHAOTIC BARRIER, WHICH REPLACES THE BUFF HELD. Ruled 2026-10-26 for the random buff Chaotic
	// Barrier (issue #2538, batch 4): "draw another random buff other than itself, which replaces it".
	if (Action.StatusName.Equals(RandomBuffStatus, ESearchCase::IgnoreCase))
	{
		return HoldARandomBuff(FName(TEXT("Chaotic Barrier")));
	}
	const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamed(Action.StatusName);
	if (!Kind)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A status action names %s, which is not a status the game has."), *Action.StatusName);
		return false;
	}
	return UCataclysmAilments::Apply(Wearer, Wearer, *Kind, /*Magnitude=*/1.0f,
		/*Skill=*/nullptr, NAME_None, bSeconds ? Action.Percent : 0.0f);
}

bool UCataclysmAbilitySystemComponent::HoldARandomResistanceAtNought()
{
	// EVERY PER-TYPE RESISTANCE THIS CHARACTER HOLDS IS IN THE DRAW, whatever it reads: one at nought or under it can
	// be drawn, and the draw then changes nothing a blow meets. In the order of the damage type names, which is the
	// order the pin counts in.
	TArray<FName> InTheDraw;
	for (const FName& DamageType : UCataclysmItemModifiers::DamageTypeNames())
	{
		const FGameplayAttribute Slot = UCataclysmDamageCalculation::ResistanceAttributeFor(DamageType);
		if (Slot.IsValid() && HasAttributeSetForAttribute(Slot))
		{
			InTheDraw.Add(DamageType);
		}
	}

	// NONE OF THE EIGHT, which is an enemy: it holds one all-resistance figure. Nothing is held, and what was held
	// is let go, so the answer is the same whatever came before.
	if (InTheDraw.IsEmpty())
	{
		ResistanceHeldAtNoughtType = NAME_None;
		return false;
	}

	// A PLAIN DRAW, so the one held before may come up again.
	const int32 Pinned = CVarRandomResistancePick.GetValueOnAnyThread();
	ResistanceHeldAtNoughtType = InTheDraw[InTheDraw.IsValidIndex(Pinned)
		? Pinned
		: FMath::RandRange(0, InTheDraw.Num() - 1)];
	return true;
}

void UCataclysmAbilitySystemComponent::SetSkillTagChanges(TArray<FCataclysmSkillTagChange>&& Changes)
{
	if (Changes == SkillTagChanges)
	{
		return;
	}
	SkillTagChanges = MoveTemp(Changes);

	// EVERY INSTANCE OF EVERY GRANTED SKILL, made again from its row tags. A skill granted later is made with the list
	// where it is granted (`UCataclysmWeaponSlotsComponent`, `UCataclysmTriggeredSkill`).
	for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		for (UGameplayAbility* Instance : Spec.GetAbilityInstances())
		{
			if (UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Instance))
			{
				Skill->ApplySkillTagChanges(SkillTagChanges);
			}
		}
	}
	UE_LOG(LogCataclysm, Display, TEXT("%s wears %d tag row(s); its skills' tags were made again from their rows."),
		   *GetNameSafe(GetOwner()), SkillTagChanges.Num());
}

FGameplayTagContainer UCataclysmAbilitySystemComponent::EffectiveTagsFor(const FGameplayTagContainer& RowTags,
																		 const AActor* Holder)
{
	return EffectiveTagsIn(RowTags, UCataclysmTargeting::AbilitySystemOf(Holder));
}

FGameplayTagContainer UCataclysmAbilitySystemComponent::EffectiveTagsIn(const FGameplayTagContainer& RowTags,
																		const UAbilitySystemComponent* System)
{
	const UCataclysmAbilitySystemComponent* Theirs = Cast<const UCataclysmAbilitySystemComponent>(System);
	return Theirs ? UCataclysmStatPipeline::EffectiveSkillTags(RowTags, Theirs->SkillTagChanges) : RowTags;
}

void UCataclysmAbilitySystemComponent::ReleaseHeldResistanceUnlessARowHoldsIt()
{
	if (ResistanceHeldAtNoughtType.IsNone())
	{
		return;
	}
	for (const FCataclysmPoolAction& Action : PoolActions)
	{
		if (Action.bStatusOnTheWearer
			&& Action.StatusName.Equals(RandomResistanceAtNoughtStatus, ESearchCase::IgnoreCase))
		{
			return;
		}
	}
	ResistanceHeldAtNoughtType = NAME_None;
}

const TArray<UCataclysmAbilitySystemComponent::FRandomBuff>& UCataclysmAbilitySystemComponent::RandomBuffTable()
{
	// BUILT ONCE ON FIRST USE. Every line is from an enchantment, which is the source a row's own lines carry and
	// one that may grant a "more" multiplier. Each entry's lines are what its own description in the status
	// table states; the description is quoted above each. AN ENTRY MAY INSTEAD NAME SET ROWS TO WEAR, since batch 2
	// of issue #2538: see `HeldRandomBuffEffectRows`. AND AN ENTRY MAY WEAR ROWS OF ITS OWN, written in code, since batch
	// 3: see `RandomBuffRowsOfItsOwn`. Since batch 4 it holds every Buff row of the status table.
	static const TArray<FRandomBuff> Table = []
	{
		using EBucket = ECataclysmStatBucket;
		using ECondition = ECataclysmStatCondition;
		using FLine = TPair<FName, FCataclysmStatModifier>;

		const auto Line = [](const TCHAR* Stat, EBucket Bucket, float Value)
		{
			FCataclysmStatModifier Modifier;
			Modifier.Bucket = Bucket;
			Modifier.Source = ECataclysmModifierSource::Enchantment;
			Modifier.Value = Value;
			return FLine(FName(Stat), Modifier);
		};
		const auto LineUnder = [&Line](const TCHAR* Stat, EBucket Bucket, float Value, ECondition Condition,
									   float ConditionValue)
		{
			FLine Made = Line(Stat, Bucket, Value);
			Made.Value.Condition = Condition;
			Made.Value.ConditionValue = ConditionValue;
			return Made;
		};

		TArray<FRandomBuff> Buffs;

		// "Increases spell damage by 1% for 5 seconds for every 100 maximum mana." One increased for every full 100
		// of maximum mana, which is the line of Mana Weaver's six-piece row. Its 5 seconds are not kept: a buff of
		// this table is held for `RandomBuffSeconds`.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Mana Surge");
			FLine PerHundred = Line(TEXT("spell_damage"), EBucket::Increased, 1.0f);
			PerHundred.Value.Scale = ECataclysmStatScale::PerPointOfMaximumMana;
			PerHundred.Value.ScaleStep = 100.0f;
			Buff.Lines.Add(PerHundred);
			Buffs.Add(Buff);
		}

		// "Increases movement speed and damage by 35% after using a movement ability." Damage is attack damage and
		// spell damage, as the merged rows on that word are written. "AFTER" IS 5 SECONDS, A JUDGEMENT: the
		// description states no length, and the one sentence that names this buff, Warlord's Will's ten-piece
		// bonus, gives its bonus "for 5 seconds" after a movement ability.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Tactical Advantage");
			for (const TCHAR* Stat : {TEXT("movement_speed"), UCataclysmItemModifiers::AttackDamageStat, TEXT("spell_damage")})
			{
				Buff.Lines.Add(LineUnder(Stat, EBucket::Increased, 35.0f, ECondition::WithinSecondsOfMovementSkill, 5.0f));
			}
			Buffs.Add(Buff);
		}

		// "Increases all of your leech by 5%." An increase on each of the three leech stats, as the row that names
		// this buff is written, Starvation's ten-piece bonus.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Famished");
			for (const TCHAR* Stat : {TEXT("life_leech"), TEXT("mana_leech"), TEXT("energy_shield_leech")})
			{
				Buff.Lines.Add(Line(Stat, EBucket::Increased, 5.0f));
			}
			Buffs.Add(Buff);
		}

		// "All nearby allies gain 20% increased movement speed and attack speed." Laid on its holder, as ruled; no
		// ally is read.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Commander");
			Buff.Lines.Add(Line(TEXT("movement_speed"), EBucket::Increased, 20.0f));
			Buff.Lines.Add(Line(UCataclysmItemModifiers::AttackSpeedStat, EBucket::Increased, 20.0f));
			Buffs.Add(Buff);
		}

		// "Gain a divine shield when below 50% HP, reducing all damage taken by 75%." 75 less damage taken while
		// health is below half, as "While below 25% HP you take 30%-50% less damage" is written.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Divine Aegis");
			Buff.Lines.Add(LineUnder(UCataclysmDamageCalculation::DamageTakenStat, EBucket::More, -75.0f,
									 ECondition::HealthBelowPercent, 50.0f));
			Buffs.Add(Buff);
		}

		// "Each stack reduces the mana cost of your abilities by 10%." One stack, as ruled. Unscoped, because the
		// description says abilities; 10 less, as "Your spells cost 10%-20% less mana" is written.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Spellslinger");
			Buff.Lines.Add(Line(UCataclysmSkillSlots::ManaCostStat, EBucket::More, -10.0f));
			Buffs.Add(Buff);
		}

		// "Increases your attack speed by 10% per stack." Joined 2026-10-26, the owner's "Add everything" (issue
		// #2538). One stack, as Spellslinger is, and unscoped, as ruled ("Dervish raises every swing"): 10, the figure
		// of Spellblade's Will's six-piece row `Positive_Spellblade_s_Will_6_Piece_Bonus_When_you_use#2`.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Dervish");
			Buff.Lines.Add(Line(UCataclysmItemModifiers::AttackSpeedStat, EBucket::Increased, 10.0f));
			Buffs.Add(Buff);
		}

		// "A temporary minion that taunts enemies and deals damage." Joined 2026-10-26, the owner's "Add everything"
		// (issue #2538). The four flat lines of Warlord's Will's six-piece rows,
		// `Positive_Warlord_s_Will_6_Piece_Bonus_When_you_take_da#1` to `#4`: while it is held, a landed blow taken has
		// a 10% chance to summon a Warhound for 10 seconds, which hits for 20% of the holder's armour and taunts for 3.
		// `ACataclysmMinion` reads the four off the stat line, so the lines are the whole of it.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Warhound");
			Buff.Lines.Add(Line(ACataclysmMinion::WarhoundChanceStat, EBucket::Flat, 10.0f));
			Buff.Lines.Add(Line(ACataclysmMinion::WarhoundSecondsStat, EBucket::Flat, 10.0f));
			Buff.Lines.Add(Line(ACataclysmMinion::WarhoundArmourPercentStat, EBucket::Flat, 20.0f));
			Buff.Lines.Add(Line(ACataclysmMinion::WarhoundTauntSecondsStat, EBucket::Flat, 3.0f));
			Buffs.Add(Buff);
		}

		// BATCH 2 OF ISSUE #2538, joined 2026-10-26: each wears the set rows that build it, by name, renamed under its
		// own enchantment name, so every figure is the row's. EACH DESCRIPTION DESCRIBES THE BUFF AS ITS SET GRANTS IT,
		// as ruled 2026-10-26; how the drawn form differs is said above each.
		//
		// "A stack gained every 5 seconds. When an attack is blocked, all of your skills are instantly refreshed."
		// Divine Retribution's ten-piece row: while it is held, a block refreshes every skill, at most once in 5
		// seconds. AS DRAWN IT COUNTS NO STACK, as the worn row counts none: "a stack every 5 seconds" is built as
		// the row's 5-second trigger cooldown.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Sanctified Power");
			Buff.WornRows.Add(FName(TEXT("Positive_Divine_Retribution_10_Piece_Bonus_Every_5_sec#1")));
			Buffs.Add(Buff);
		}

		// "When your health falls below 25%, you become immune to crowd control and deal 100% more damage for 10
		// seconds." Demon King's Regalia's three six-piece rows: while it is held, health falling below a quarter
		// gives immunity to crowd control and 100 more attack and spell damage for 10 seconds, at most once in
		// 300 seconds, the rows' cooldown, counted under the buff's own keys.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Demonic Rage");
			Buff.WornRows.Add(FName(TEXT("Positive_Demon_King_s_Regalia_6_Piece_Bonus_When_your#1")));
			Buff.WornRows.Add(FName(TEXT("Positive_Demon_King_s_Regalia_6_Piece_Bonus_When_your#2")));
			Buff.WornRows.Add(FName(TEXT("Positive_Demon_King_s_Regalia_6_Piece_Bonus_When_your#3")));
			Buffs.Add(Buff);
		}

		// "A stack gained every 30 seconds. When a skill is used, it is cast a random number of times." Shard of
		// Anarchy's ten-piece row, whose stacks are "Temporal Flux": a use spends them all and is cast again from 1 to
		// the stacks held. AS DRAWN IT LAYS ITS CAP, 5, AT THE DRAW, the coordinating session's judgement of
		// 2026-10-26: the row's clock gains one for each 30 seconds of fighting, which a 30-second hold would rarely see.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Temporal Flux");
			Buff.WornRows.Add(FName(TEXT("Positive_Shard_of_Anarchy_10_Piece_Bonus_Every_30_seco#1")));
			Buff.KeptStacksAtDraw = 5;
			Buffs.Add(Buff);
		}

		// "At 10 stacks, your next ability costs no mana and deals 100% more damage." Null Emperor's six-piece row,
		// whose stacks are "Void". AS DRAWN IT LAYS ITS CAP, 10, AT THE DRAW, the coordinating session's judgement of
		// 2026-10-26: the row gains one only on a hit on a silenced enemy, which a 30-second hold would rarely see.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Void");
			Buff.WornRows.Add(FName(TEXT("Positive_Null_Emperor_6_Piece_Bonus_Every_time_you_hit#1")));
			Buff.KeptStacksAtDraw = 10;
			Buffs.Add(Buff);
		}

		// BATCH 3 OF ISSUE #2538, joined 2026-10-26: each wears rows of its own, which no row of the effect table states,
		// written in code by `RandomBuffRowsOfItsOwn` and renamed under its own enchantment name as a worn row is. The
		// figures are said above each.
		//
		// "Every 10 seconds, when a skill is used, it has a 25% chance to instantly kill an enemy below 50% health." An
		// execute on every landed hit, the basic attack's included, as ruled: a 25% chance on a hit that leaves the enemy
		// below 50% of its health, at most once in 10 seconds counted from an execute. Never a Boss or a Cataclysm Boss,
		// which no execute kills.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Death");
			Buffs.Add(Buff);
		}

		// "This enemy gains a stack of "Feasting" every time it is hit, up to 5 stacks, and for every stack its attack speed
		// is increased by 4%. A stack lasts 5 seconds." THE DESCRIPTION IS THE ENEMY'S FORM, as ruled. As drawn, the
		// holder gains a stack for each landed blow taken, 4 increased attack speed a stack, up to 5, and the stacks are
		// held 5 seconds from the last one gained, as an own stack's window is.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Feasting");
			Buffs.Add(Buff);
		}

		// "When you kill an enemy, your minions deal 10% more damage and have 10% increased attack speed for 5 seconds."
		// The player's form, as ruled; the enemy's, after "(planned)" in the description, is not built. A kill inside
		// the 5 seconds starts them again and adds nothing. Every minion of the holder's, wherever it stands.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("The Ascended");
			Buffs.Add(Buff);
		}

		// BATCH 4 OF ISSUE #2538, joined 2026-10-26, the last two: each wears a row of its own, as batch 3's do.
		//
		// "At 10 stacks, spreads all DoTs to nearby enemies." A stack for each damage over time the holder lays, kept with
		// no lifetime of its own, at most 10, shown as "Plague". The application that gains the tenth spreads every damage
		// over time of the holder's on its target, itself included, to every enemy within 3 m with the time each has left,
		// and spends the stacks. They end with the buff otherwise, as ruled.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Plague");
			Buffs.Add(Buff);
		}

		// "Temporarily grants a random buff when attacked." A landed blow taken, not a tick and not an evaded blow, draws
		// another buff of this table, never Chaotic Barrier, which replaces it, at most once in 10 seconds.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Chaotic Barrier");
			Buffs.Add(Buff);
		}

		// "All allies within 4 meters gain 50% increased movement speed and attack speed." Joined 2026-11-25 with its row,
		// which War's Drums of War enemy modifier added to the Buffs sheet, by the owner's "Add everything" of 2026-10-26
		// (issue #2538): every Buff row joins once it is built as a buff the holder can hold. Laid on its holder, as
		// Commander's is, and no ally is read: 50 increased movement speed and attack speed. Appended, so places 0 to 16
		// keep their buffs.
		{
			FRandomBuff Buff;
			Buff.Name = TEXT("Drums of War");
			Buff.Lines.Add(Line(TEXT("movement_speed"), EBucket::Increased, 50.0f));
			Buff.Lines.Add(Line(UCataclysmItemModifiers::AttackSpeedStat, EBucket::Increased, 50.0f));
			Buffs.Add(Buff);
		}

		// A LINE STANDS ALONE UNLESS ITS BUFF ALSO HAS AN `attack_damage` LINE IN THE SAME BUCKET. Issue #3019, ruled
		// 2026-12-02: Mana Surge's spell damage is a sentence of its own and raises the whole hit of a spell; Tactical
		// Advantage's "damage" is an attack line and a spell line, and its spell half keeps raising the flat spell
		// damage alone. Read only for a `spell_damage` increase.
		for (FRandomBuff& Each : Buffs)
		{
			for (FLine& Made : Each.Lines)
			{
				const ECataclysmStatBucket MyBucket = Made.Value.Bucket;
				const bool bPaired = Each.Lines.ContainsByPredicate([&Made, MyBucket](const FLine& Other)
				{
					return &Other != &Made && Other.Key == FName(UCataclysmItemModifiers::AttackDamageStat)
						&& Other.Value.Bucket == MyBucket;
				});
				Made.Value.bStandsAlone = !bPaired;
			}
		}

		return Buffs;
	}();
	return Table;
}

bool UCataclysmAbilitySystemComponent::ApplyRandomBuffOrDebuff()
{
	AActor* Wearer = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	if (!Wearer)
	{
		return false;
	}

	// EVEN ODDS, unless the pin says which.
	const int32 Pinned = CVarRandomBuffOrDebuffPick.GetValueOnAnyThread();
	const bool bDrawsABuff = Pinned == 0 || (Pinned != 1 && FMath::RandBool());
	if (bDrawsABuff)
	{
		return HoldARandomBuff();
	}

	// THE MERGED DRAW, CALLED AS `RandomDebuffStatus` CALLS IT FOR A WEARER in `ApplyStatusToTheWearer`: by the
	// wearer, on the wearer, with no blow, so a stun that is drawn lands though nothing was dealt.
	return UCataclysmAilments::ApplyRandomDebuff(Wearer, Wearer, /*DealtToHealth=*/0.0f,
		/*bWithoutABlow=*/true) != nullptr;
}

bool UCataclysmAbilitySystemComponent::HoldARandomBuff(FName Excluded, float Seconds)
{
	// TOUCH OF NOTHING REFUSES THE DRAW, before anything is drawn. Issue #1722, "Buffs + gear procs".
	if (UCataclysmStacks::NegatesTheNextBuff(this))
	{
		return false;
	}

	const UWorld* World = GetWorld();
	const TArray<FRandomBuff>& Table = RandomBuffTable();

	// EVERY PLACE BUT THE ONE LEFT OUT, in the table's order. Issue #2538, batch 4: Chaotic Barrier's draw leaves itself
	// out. With none left out this is every place, and the draw below is the one it always was.
	TArray<int32> Drawable;
	for (int32 Place = 0; Place < Table.Num(); ++Place)
	{
		if (FName(Table[Place].Name) != Excluded)
		{
			Drawable.Add(Place);
		}
	}
	if (!World || Drawable.IsEmpty())
	{
		// NO WORLD MEANS NO CLOCK to end the buff by, so none is held.
		return false;
	}

	// ONE NAME IS KEPT, so a new buff takes the place of the one held, and its seconds are counted from now. A PIN
	// NAMING THE PLACE LEFT OUT DRAWS AMONG THE OTHERS.
	const int32 Pinned = CVarRandomBuffPick.GetValueOnAnyThread();
	const bool bThePinIsDrawable = Table.IsValidIndex(Pinned) && FName(Table[Pinned].Name) != Excluded;
	const FRandomBuff& Drawn =
		Table[bThePinIsDrawable ? Pinned : Drawable[FMath::RandRange(0, Drawable.Num() - 1)]];
	HeldRandomBuffName = FName(Drawn.Name);
	HeldRandomBuffUntilSeconds = World->GetTimeSeconds() + (Seconds > 0.0f ? Seconds : RandomBuffSeconds);

	// AND THE STAT LINE IS WRITTEN WITH IT. The refresh reads `HeldRandomBuffStatModifiers`.
	RefreshWornStatLine();

	// AND THE KEPT STACKS IT LAYS AT THE DRAW, on each row it wears that keeps them, found by the buff's own name at
	// the start of the key. Issue #2538, batch 2. Each gain is capped by the row, so a draw of a buff already held
	// tops it up to the cap and no further.
	if (Drawn.KeptStacksAtDraw > 0)
	{
		const FString Prefix = RandomBuffEnchantmentName(Drawn.Name) + TEXT(":");
		for (const FCataclysmPoolAction& Action : PoolActions)
		{
			if (Action.KeptStackKey.ToString().StartsWith(Prefix, ESearchCase::CaseSensitive))
			{
				for (int32 Laid = 0; Laid < Drawn.KeptStacksAtDraw; ++Laid)
				{
					GainKeptStack(Action.KeptStackKey, Action.KeptStackCap);
				}
			}
		}
	}
	return true;
}

FString UCataclysmAbilitySystemComponent::RandomBuffEnchantmentName(const TCHAR* BuffName)
{
	return FString::Printf(TEXT("RandomBuff:%s"), BuffName);
}

namespace
{
	/**
	 * The effect rows a buff of `RandomBuffTable` wears that no row of `game/Data/EnchantmentEffects.csv` states, by the
	 * buff's name, or none. Issue #2538, batches 3 and 4, 2026-10-26. Written in this file so that the header need not
	 * know the row; `HeldRandomBuffEffectRows` renames each as it renames a worn row.
	 *
	 * NO GENERATOR REFUSES THESE. A row the builder cannot read is left out with a warning in the log and nothing
	 * else, so each is pinned by an automation test that fails when it is left out.
	 */
	TArray<FCataclysmEnchantmentEffectRow> RandomBuffRowsOfItsOwn(FName Buff)
	{
		TArray<FCataclysmEnchantmentEffectRow> Rows;
		if (Buff == FName(TEXT("Death")))
		{
			// `execute_target` on `hit_dealt`, unscoped, as the Strike execute row is written: the chance 25, below 50% of
			// health, and a Trigger Cooldown of 10, which the action starts only when an execute kills.
			FCataclysmEnchantmentEffectRow& Row = Rows.AddDefaulted_GetRef();
			Row.Action = UCataclysmAbilitySystemComponent::ExecuteTargetAction;
			Row.ActionEvent = TEXT("hit_dealt");
			Row.ValueLow = Row.ValueHigh = 25.0f;
			Row.Condition = TEXT("target_health_below");
			Row.ConditionValue = 50.0f;
			Row.TriggerCooldown = 10.0f;
		}
		else if (Buff == FName(TEXT("Feasting")))
		{
			// An own-stack row on `hit_taken`, as Spellblade's Will's six-piece attack speed row is one on `spell`: 4
			// increased attack speed a stack, at most 5 stacks, held 5 seconds.
			FCataclysmEnchantmentEffectRow& Row = Rows.AddDefaulted_GetRef();
			Row.Stat = UCataclysmItemModifiers::AttackSpeedStat;
			Row.ValueKind = TEXT("increased");
			Row.ValueLow = Row.ValueHigh = 4.0f;
			Row.Scale = TEXT("own_stacks");
			Row.ScaleStep = 1.0f;
			Row.ActionEvent = TEXT("hit_taken");
			Row.ScaleMaxSteps = 5;
			Row.StackSeconds = 5.0f;
		}
		else if (Buff == FName(TEXT("The Ascended")))
		{
			// Two own-stack rows on `kill`, as Starvation's ten-piece rows are: 10 more minion damage and 10 increased
			// minion attack speed, at most one stack each, held 5 seconds.
			struct FAscendedLine
			{
				const TCHAR* Stat;
				const TCHAR* Kind;
			};
			const FAscendedLine AscendedLines[] = {{TEXT("minion_damage"), TEXT("more")},
				{TEXT("minion_attack_speed"), TEXT("increased")}};
			for (const FAscendedLine& Each : AscendedLines)
			{
				FCataclysmEnchantmentEffectRow& Row = Rows.AddDefaulted_GetRef();
				Row.Stat = Each.Stat;
				Row.ValueKind = Each.Kind;
				Row.ValueLow = Row.ValueHigh = 10.0f;
				Row.Scale = TEXT("own_stacks");
				Row.ScaleStep = 1.0f;
				Row.ActionEvent = TEXT("kill");
				Row.ScaleMaxSteps = 1;
				Row.StackSeconds = 5.0f;
			}
		}
		else if (Buff == FName(TEXT("Plague")))
		{
			// A kept-stack row on `dot_applied`, gaining as Null Emperor's six-piece row gains on `hit_dealt`: at most 10
			// stacks, named "Plague". What they buy is asked in `UCataclysmSkillEffects::ApplyDamageOverTime`.
			FCataclysmEnchantmentEffectRow& Row = Rows.AddDefaulted_GetRef();
			Row.Action = UCataclysmAbilitySystemComponent::KeptStacksSpreadDotsAction;
			Row.ActionEvent = TEXT("dot_applied");
			Row.ScaleMaxSteps = 10;
			Row.Ailment = TEXT("Plague");
		}
		else if (Buff == FName(TEXT("Chaotic Barrier")))
		{
			// The wearer's status on `hit_taken`, always, with a Trigger Cooldown of 10: a random buff other than itself.
			FCataclysmEnchantmentEffectRow& Row = Rows.AddDefaulted_GetRef();
			Row.Action = UCataclysmAbilitySystemComponent::ApplyStatusToSelfAction;
			Row.ActionEvent = TEXT("hit_taken");
			Row.ValueLow = Row.ValueHigh = 100.0f;
			Row.Ailment = UCataclysmAbilitySystemComponent::RandomBuffStatus;
			Row.TriggerCooldown = 10.0f;
		}
		return Rows;
	}
}

TArray<FCataclysmEnchantmentEffectRow> UCataclysmAbilitySystemComponent::HeldRandomBuffEffectRows() const
{
	TArray<FCataclysmEnchantmentEffectRow> Rows;
	const FName Held = HeldRandomBuff();
	const UDataTable* Effects = Held.IsNone() ? nullptr : UCataclysmItemModifiers::LoadEnchantmentEffectTable();
	if (!Effects)
	{
		return Rows;
	}
	for (const FRandomBuff& Buff : RandomBuffTable())
	{
		if (Held != FName(Buff.Name))
		{
			continue;
		}
		for (const FName& RowName : Buff.WornRows)
		{
			if (const FCataclysmEnchantmentEffectRow* Row =
					Effects->FindRow<FCataclysmEnchantmentEffectRow>(RowName, TEXT("HeldRandomBuffEffectRows")))
			{
				FCataclysmEnchantmentEffectRow& Copy = Rows.Add_GetRef(*Row);
				Copy.Enchantment = RandomBuffEnchantmentName(Buff.Name);
			}
		}
		// AND THE ROWS OF ITS OWN, written in code, renamed the same way. Issue #2538, batch 3.
		for (const FCataclysmEnchantmentEffectRow& Own : RandomBuffRowsOfItsOwn(Held))
		{
			Rows.Add_GetRef(Own).Enchantment = RandomBuffEnchantmentName(Buff.Name);
		}
	}
	return Rows;
}

FName UCataclysmAbilitySystemComponent::HeldRandomBuff() const
{
	const UWorld* World = GetWorld();
	return !HeldRandomBuffName.IsNone() && World && World->GetTimeSeconds() < HeldRandomBuffUntilSeconds
		? HeldRandomBuffName
		: FName();
}

float UCataclysmAbilitySystemComponent::HeldRandomBuffSecondsLeft() const
{
	const UWorld* World = GetWorld();
	return HeldRandomBuff().IsNone() || !World
		? 0.0f
		: FMath::Max(0.0f, HeldRandomBuffUntilSeconds - World->GetTimeSeconds());
}

TMap<FName, TArray<FCataclysmStatModifier>> UCataclysmAbilitySystemComponent::HeldRandomBuffStatModifiers() const
{
	TMap<FName, TArray<FCataclysmStatModifier>> ByStat;
	const FName Held = HeldRandomBuff();
	if (Held.IsNone())
	{
		return ByStat;
	}
	for (const FRandomBuff& Buff : RandomBuffTable())
	{
		if (Held == FName(Buff.Name))
		{
			for (const TPair<FName, FCataclysmStatModifier>& Laid : Buff.Lines)
			{
				FCataclysmStatModifier& Line = ByStat.FindOrAdd(Laid.Key).Add_GetRef(Laid.Value);
				// THE NAME ITS EFFECT ROWS CARRY, so the character sheet names the buff for both. 2026-12-21.
				Line.GivenBy = FName(*RandomBuffEnchantmentName(Buff.Name));
			}
		}
	}
	return ByStat;
}

void UCataclysmAbilitySystemComponent::EndHeldRandomBuff()
{
	if (HeldRandomBuffName.IsNone())
	{
		return;
	}
	HeldRandomBuffName = NAME_None;
	HeldRandomBuffUntilSeconds = -1.0f;
	RefreshWornStatLine();
}

void UCataclysmAbilitySystemComponent::EndHeldRandomBuffIfItsTimeHasPassed()
{
	// ASKED OF THE NAME KEPT AND NOT OF `HeldRandomBuff`, which already answers none once the time has passed: this
	// is what clears the name then and writes the stat line without the buff's lines.
	const UWorld* World = GetWorld();
	if (!HeldRandomBuffName.IsNone() && World && World->GetTimeSeconds() >= HeldRandomBuffUntilSeconds)
	{
		EndHeldRandomBuff();
	}
}

void UCataclysmAbilitySystemComponent::RefreshWornStatLine()
{
	// THE EQUIPMENT COMPONENT'S OWN REFRESH, FOUND BY CLASS ON THE AVATAR, as a planted weapon finds it
	// (`ACataclysmPlantedWeapon::RefreshTheStatsOf`): the avatar is the pawn that wears the gear, and anything that
	// wears equipment is served. Nothing for a character that wears none.
	const AActor* Wearer = GetAvatarActor();
	const UCataclysmEquipmentComponent* Equipment =
		Wearer ? Wearer->FindComponentByClass<UCataclysmEquipmentComponent>() : nullptr;
	if (Equipment)
	{
		Equipment->RefreshAttributes(this);
	}
}

void UCataclysmAbilitySystemComponent::NoteHexThatSplashesBurnTicks(const FSplashingHex& Hex)
{
	const UWorld* World = GetWorld();
	if (!Hex.Hexer.IsValid() || !World || !Hex.HexTag.IsValid())
	{
		return;
	}
	// THE TIME THE EFFECT REALLY HAS, read back from what was just laid: the hexer's debuff duration and this
	// character's own have both been met by then. The longest of the effects granting the tag, as a cooldown is read.
	float Left = 0.0f;
	for (const float Each : GetActiveEffectsTimeRemaining(
			 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Hex.HexTag))))
	{
		Left = FMath::Max(Left, Each);
	}
	if (Left <= 0.0f)
	{
		return;
	}
	BurnTickHex = Hex;
	BurnTickHex.UntilSeconds = World->GetTimeSeconds() + Left;
}

const UCataclysmAbilitySystemComponent::FSplashingHex*
UCataclysmAbilitySystemComponent::HexThatSplashesBurnTicks() const
{
	const UWorld* World = GetWorld();
	// BOTH THE CLOCK AND THE TAG: a hex cleansed early has lost its tag, and one that ran out while something else's Shred
	// still stands has run out of time.
	return World && BurnTickHex.HexTag.IsValid() && World->GetTimeSeconds() <= BurnTickHex.UntilSeconds
			&& HasMatchingGameplayTag(BurnTickHex.HexTag)
		? &BurnTickHex
		: nullptr;
}

void UCataclysmAbilitySystemComponent::LengthenHexThatSplashesBurnTicks(const AActor* Hexer,
																		const TArray<FGameplayTag>& Curses, float Seconds)
{
	if (HexThatSplashesBurnTicks() && BurnTickHex.Hexer.Get() == Hexer && Curses.Contains(BurnTickHex.HexTag))
	{
		BurnTickHex.UntilSeconds += Seconds;
	}
}

int32 UCataclysmAbilitySystemComponent::AddSkillBuffStatLine(FName Stat, const FCataclysmStatModifier& Modifier)
{
	// REFUSED AS `AddStatModifier` REFUSES, for its reason: a buff asking for a line it may not grant is a mistake in
	// the buff, made visible by the handle of nought.
	const FString Refusal = UCataclysmStatPipeline::ValidateModifier(Modifier);
	if (Stat.IsNone() || !Refusal.IsEmpty())
	{
		UE_LOG(LogCataclysm, Warning, TEXT("%s refused a self buff's line on '%s': %s"),
			*GetNameSafe(GetOwner()), *Stat.ToString(), Refusal.IsEmpty() ? TEXT("it names no stat") : *Refusal);
		return 0;
	}
	const int32 Handle = NextSkillBuffStatLineHandle++;
	FSkillBuffStatLine Line;
	Line.Stat = Stat;
	Line.Modifier = Modifier;
	SkillBuffStatLines.Add(Handle, MoveTemp(Line));
	// AND THE STAT LINE IS WRITTEN WITH IT, as holding a random buff writes it. The refresh reads `SkillBuffStatModifiers`.
	RefreshWornStatLine();
	return Handle;
}

bool UCataclysmAbilitySystemComponent::RemoveSkillBuffStatLine(int32 Handle)
{
	if (Handle == 0 || SkillBuffStatLines.Remove(Handle) == 0)
	{
		return false;
	}
	RefreshWornStatLine();
	return true;
}

TMap<FName, TArray<FCataclysmStatModifier>> UCataclysmAbilitySystemComponent::SkillBuffStatModifiers() const
{
	TMap<FName, TArray<FCataclysmStatModifier>> ByStat;
	for (const TPair<int32, FSkillBuffStatLine>& Laid : SkillBuffStatLines)
	{
		ByStat.FindOrAdd(Laid.Value.Stat).Add(Laid.Value.Modifier);
	}
	return ByStat;
}

bool UCataclysmAbilitySystemComponent::ApplyStatusOf(const FCataclysmPoolAction& Action,
	AActor* Applier, AActor* Other, float EventAmount, float DealtForAilment)
{
	if (!Applier || !Other)
	{
		return false;
	}
	const bool bSeconds = Action.ApplyStatus == ECataclysmApplyStatus::Seconds;

	// A STAGGER IS NOT AN AILMENT, and the owner's rule of #917 is not asked of
	// it: no path that staggers asks it. `ApplyStagger` keeps its own health
	// ceiling, and the target's debuff duration still applies. A chance row
	// staggers for the normal second.
	if (Action.StatusName.Equals(StaggerStatus, ESearchCase::IgnoreCase))
	{
		return UCataclysmSkillEffects::ApplyStagger(Applier, Other,
			bSeconds ? Action.Percent : UCataclysmSkillEffects::StaggerSeconds);
	}

	// A SILENCE IS NOT AN AILMENT EITHER, and is crowd control: the owner's rule of #917 is not asked of it, as it is
	// not of a stagger. `ApplySilence` keeps the health ceiling and crowd-control resistance (ruled 2026-10-17, O4).
	// THE CHANCE FORM ONLY, for the Null Emperor's one second: the generator refuses this name on
	// `apply_status_seconds`, and a row that reached here with it applies nothing.
	if (Action.StatusName.Equals(SilenceStatus, ESearchCase::IgnoreCase))
	{
		return !bSeconds
			&& UCataclysmSilence::ApplySilence(Applier, Other, UCataclysmSilence::SilenceSeconds);
	}

	// A STUN ON THE EVENT'S OTHER CHARACTER, for the row's seconds: the coordinating session's ruling of 2026-11-25, made
	// general for Riposte's stun and the Saboteur's Concealed (R20). A DESIGNED STUN, as the wearer's own seconds stun is:
	// it skips the stun's threshold of damage and keeps its immunity window. Seconds only; the generator accepts Stun on
	// `apply_status_seconds` alone.
	if (Action.StatusName.Equals(StunStatus, ESearchCase::IgnoreCase))
	{
		return bSeconds
			&& UCataclysmSkillEffects::ApplyStun(Applier, Other, Action.Percent, /*DamageDealt=*/0.0f,
												 /*bStunIsDesigned=*/true);
	}

	// EVERY OTHER STATUS IS AN AILMENT A BLOW CARRIES, and the code classifies
	// those one way: `RollOnLandedBlow` asks `BlowCanCarryAnAilment` before any
	// of the eleven, Cripple and Stun included, and so does a random damage over
	// time on an event. A blow that dealt more than nought, its shield's part
	// counted, and a target still alive: the owner's ruling of 2026-11-26.
	if (!UCataclysmAilments::BlowCanCarryAnAilment(Other, DealtForAilment))
	{
		return false;
	}
	// AND A BLEED ONLY FROM A BLOW THAT REACHED HEALTH, which is what the event's amount is for a hit.
	const bool bBleedMayLand = UCataclysmAilments::BlowCanCarryABleed(Other, EventAmount);
	if (Action.StatusName.Equals(RandomDebuffStatus, ESearchCase::IgnoreCase))
	{
		return UCataclysmAilments::ApplyRandomDebuff(Applier, Other, EventAmount)
			!= nullptr;
	}
	// EACH OF THE FIVE DAMAGE OVER TIME AILMENTS, IN TURN. The owner, 2026-10-08,
	// for "Your first hit against each enemy applies all your active DoTs
	// instantly". Each through the call a single name makes below, at the normal
	// magnitude and its own row's duration.
	//
	// THE LOOP DOES NOT STOP AT A REFUSAL, so a target unaffected by one of the
	// five still takes the other four. APPLIED WHEN AT LEAST ONE LANDED, which
	// is what starts the row's trigger cooldown. The chance was rolled once by
	// the caller, for all five.
	//
	// THE CHANCE FORM ONLY. The generator refuses this name on
	// `apply_status_seconds`; a row that reached here with it applies nothing.
	if (Action.StatusName.Equals(AllDotsStatus, ESearchCase::IgnoreCase))
	{
		bool bAnyOfTheFiveLanded = false;
		if (!bSeconds)
		{
			for (const FCataclysmAilmentKind* Each : UCataclysmAilments::RandomDamageOverTimePool())
			{
				if (Each && (bBleedMayLand || !UCataclysmAilments::IsBleed(*Each))
					&& UCataclysmAilments::Apply(Applier, Other, *Each, /*Magnitude=*/1.0f,
						/*Skill=*/nullptr, NAME_None, /*Seconds=*/0.0f))
				{
					bAnyOfTheFiveLanded = true;
				}
			}
		}
		return bAnyOfTheFiveLanded;
	}
	const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamed(Action.StatusName);
	if (!Kind)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A status action names %s, which is not a status the game has."),
			*Action.StatusName);
		return false;
	}
	// AT THE NORMAL MAGNITUDE, because no sentence states one, and for the row's
	// seconds in place of the status row's when it states them. AND AT THE ROW'S
	// MULTIPLE OF ITS ORDINARY SIZE FOR A SIZED ROW, "1-2 bleed stacks" (traps
	// layer 3; ruling 8 of 2026-10-07), once, since no ailment stacks.
	if (UCataclysmAilments::IsBleed(*Kind) && !bBleedMayLand)
	{
		return false;
	}
	const float Magnitude = Action.ApplyStatus == ECataclysmApplyStatus::Sized ? Action.Percent : 1.0f;
	return UCataclysmAilments::Apply(Applier, Other, *Kind, Magnitude,
		/*Skill=*/nullptr, NAME_None, bSeconds ? Action.Percent : 0.0f);
}

/**
 * THE DELIVERY OF EVERY BLOW `ActOnNearby` SENDS THAT IS NOT THE WEAPON'S OWN SWING: the smite sized by a hit
 * (Ragnarok's shockwaves, Pure Carnage), the line sized by a hit (Seismic Slam, Reaping Arc's line), the smite sized by
 * the wearer's maximum health (The Inevitable, Seismic Slam's Bulwark node) and the smite sized by damage taken recently
 * (Wrathful Presence). The four flags every returned blow carries (a reflected block, Spreading Thorns, the retaliation
 * payments): never retaliated against, never a critical strike, no weapon sub-type, never a leech.
 *
 * WHY, FOR A SHARE OF A HIT. Its size is a share of what the hit took from health, and that figure already holds
 * everything the attacker's side gave the hit. The design's table of sub-types gives "Slashing | 10% more damage vs.
 * HP", read from the attacker's weapon at the last step of the defender's calculation; a share sent without this
 * delivery met it a second time, so Seismic Slam's "30% per point of the hit's damage" landed 33%. A critical strike
 * is the same: a share of a critical hit already holds the multiplier, and a direct blow rolls the attacker's chance
 * again. And a leech would take life from damage already leeched. The coordinating session's ruling, 2026-12-05.
 *
 * WHY, FOR THE TWO SIZED BY THE WEARER. Neither is a swing of the weapon. The one sized by damage taken answers damage
 * taken, as the retaliation payments do; the one sized by maximum health is sized by the wearer, not by a weapon. So one
 * rule covers every blow here that is not the weapon's own swing. The coordinating session's judgement under the owner's
 * delegation, 2026-12-05. `docs/DECISIONS.md` carries both.
 *
 * NOT `bIsRetaliation`: the hit log names these as blows the wearer dealt, not as blows returned for blows taken.
 */
static FCataclysmHitDelivery ActOnNearbyNotTheWeaponsOwnBlowDelivery()
{
	FCataclysmHitDelivery Delivery = ARowsAnswerDelivery();
	Delivery.bCannotBeRetaliatedAgainst = true;
	Delivery.bCannotCriticallyStrike = true;
	Delivery.bCarriesNoWeaponSubType = true;
	Delivery.bCannotLeech = true;
	return Delivery;
}

const UCataclysmSkillTemplate* UCataclysmAbilitySystemComponent::SkillARowNames(const FCataclysmPoolAction& Action)
{
	static const FGameplayTag Slots = FGameplayTag::RequestGameplayTag(TEXT("Slot"), /*ErrorIfNotFound=*/false);
	if (!Slots.IsValid() || !Action.RequiredTags.HasTag(Slots))
	{
		return nullptr;
	}
	// THE ONE USED LAST, when more than one has what the row asks for: what a row adds follows a use, and that is the use it follows. The
	// first in the list was taken until 2026-12-23, so a strike could be drawn as a skill that lay on another key.
	const UCataclysmSkillTemplate* First = nullptr;
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		const UCataclysmSkillTemplate* const Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (!Skill || !Skill->SkillTagsForStats().HasAll(Action.RequiredTags))
		{
			continue;
		}
		if (IsTheLastSkillUsed(Spec.Handle))
		{
			return Skill;
		}
		First = First ? First : Skill;
	}
	return First;
}

void UCataclysmAbilitySystemComponent::DrawAnAddedStrikeOf(const FCataclysmPoolAction& Action, const FVector& At,
															const FVector& Toward, float RadiusCm, bool bAlongALine)
{
	if (const UCataclysmSkillTemplate* const Skill = SkillARowNames(Action))
	{
		Skill->DrawAnAddedStrike(At, Toward, RadiusCm, bAlongALine);
	}
}

void UCataclysmAbilitySystemComponent::ActOnNearby(const FCataclysmPoolAction& Action, float EventAmount)
{
	// FROM THE CHARACTER, NOT THE PLAYER STATE THAT OWNS THIS COMPONENT: the
	// avatar is where the wearer stands and the side it is on.
	AActor* Self = GetAvatarActor();
	UWorld* World = Self ? Self->GetWorld() : nullptr;
	if (!World || Action.Percent <= 0.0f)
	{
		return;
	}

	// A ROW OF ONE SKILL REACHES WITH THAT SKILL'S AREA OF EFFECT, and a line is that much wider; a row of no single skill as
	// it is written. Ruled 2026-12-23; see `FCataclysmRowAreas`.
	const float Area = FCataclysmRowAreas::OfTheSkillARowNames(this, Action.RequiredTags);

	// A SMITE SIZED BY A HIT NEEDS A HIT THAT TOOK SOMETHING, AND REACHES ITS OWN RADIUS. The War vow options' second
	// slice, V2b, 2026-11-25: the row's Event Value in metres, which the generator requires. A hit that took nothing
	// from health, or a row with no radius, does nothing and searches nothing.
	const bool bByHit = Action.Nearby == ECataclysmNearbyAction::SmiteByHit;
	const float ByHit = bByHit ? EventAmount * Action.Percent / 100.0f : 0.0f;
	if (bByHit && (ByHit <= 0.0f || Action.EventValue <= 0.0f))
	{
		return;
	}
	// WHOM ITS BLOWS LAND ON SHOWS THE HIT OF THE SKILL THE ROW NAMES, or the mark of its damage type, and then not the general burst as well.
	const UCataclysmSkillTemplate* const SeenAs = SkillARowNames(Action);
	const bool bOwnLook = SeenAs && SeenAs->ShowsWhomItStrikes();
	// AND ONE ALONG A LINE, sized the same way: Seismic Slam (the War trees' engine slice E2, 2026-11-27). Its own search,
	// from the wearer along the way it faces, 2 metres wide; nothing below is asked of it.
	if (Action.Nearby == ECataclysmNearbyAction::SmiteLineByHit)
	{
		const float AlongLine = EventAmount * Action.Percent / 100.0f;
		if (AlongLine <= 0.0f || Action.EventValue <= 0.0f)
		{
			return;
		}
		const FVector Start = Self->GetActorLocation();
		const FVector End = Start + Self->GetActorForwardVector() * Action.EventValue * 100.0f;
		DrawAnAddedStrikeOf(Action, Start, End, Action.EventValue * 100.0f, /*bAlongALine=*/true);
		// DELIVERED AS A SHARE OF A BLOW, so what the first hit already counted is not counted again. See
		// `ActOnNearbyNotTheWeaponsOwnBlowDelivery`.
		const FCataclysmHitDelivery NotTheWeaponsOwnBlow = ActOnNearbyNotTheWeaponsOwnBlowDelivery();
		TArray<AActor*> SeenStruck;
		for (AActor* Other : UCataclysmTargeting::FindEnemiesInLine(World, Self, Start, End, /*HalfWidthCm=*/100.0f * Area))
		{
			const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(bOwnLook, Other);
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, AlongLine, NotTheWeaponsOwnBlow, &Resolved);
			if (bOwnLook && Resolved.Landed() > 0.0f)
			{
				SeenStruck.Add(Other);
			}
		}
		if (bOwnLook)
		{
			SeenAs->DrawWhomAnAddedStrikeHit(SeenStruck, Start);
		}
		return;
	}
	// AND ONE SIZED BY THE WEARER'S MAXIMUM HEALTH, reaching its own Event Value in metres, which the generator requires.
	// The War trees' engine slice E2 (2026-11-27).
	const bool bByMaximumHealth = Action.Nearby == ECataclysmNearbyAction::SmiteByMaximumHealth;
	const float ByMaximumHealth = bByMaximumHealth ? MaximumHealthNow() * Action.Percent / 100.0f : 0.0f;
	if (bByMaximumHealth && (ByMaximumHealth <= 0.0f || Action.EventValue <= 0.0f))
	{
		return;
	}
	// AND ONE SIZED BY THE DAMAGE THE WEARER TOOK IN THE LAST 5 SECONDS, reaching the larger of its Event Value and the
	// wearer's retaliation radius: "your retaliation aura now pulses". The War trees' engine slice E3 (2026-11-27). A
	// wearer that took nothing does nothing and searches nothing.
	const bool bByRecentDamage = Action.Nearby == ECataclysmNearbyAction::SmiteByRecentDamageTaken;
	const float ByRecentDamage = bByRecentDamage ? DamageTakenRecently() * Action.Percent / 100.0f : 0.0f;
	if (bByRecentDamage && ByRecentDamage <= 0.0f)
	{
		return;
	}
	const float RadiusCm = bByRecentDamage
		? FMath::Max(Action.EventValue * Area, UCataclysmRetaliation::RadiusMetresFor(this)) * 100.0f
		: ((bByHit || bByMaximumHealth) ? Action.EventValue * 100.0f : NearbyActionRadiusCm) * Area;

	// THE SEARCH THE PLAYER'S OWN NOVAS MAKE (`UCataclysmNova`): every living
	// character with an ability system that the wearer's side counts as an
	// enemy, floor sources included, nearest first. A dead wearer still
	// searches, because "On death" fires after the death is marked.
	const TArray<AActor*> Nearby = UCataclysmTargeting::FindEnemiesInSphere(
		World, Self, Self->GetActorLocation(), RadiusCm);

	// AND A BLOW IS SEEN, whether or not anyone is there to take it, as a swing at nobody is. A heal and a lowered armour are no blow.
	if (Action.Nearby != ECataclysmNearbyAction::HealEnemies && Action.Nearby != ECataclysmNearbyAction::ArmourRemoved)
	{
		const FVector Here = Self->GetActorLocation();
		DrawAnAddedStrikeOf(Action, Here, Here + Self->GetActorForwardVector() * RadiusCm, RadiusCm, /*bAlongALine=*/false);
	}

	TArray<AActor*> SeenStruck;
	ON_SCOPE_EXIT
	{
		if (!SeenStruck.IsEmpty())
		{
			SeenAs->DrawWhomAnAddedStrikeHit(SeenStruck, Self->GetActorLocation());
		}
	};
	for (AActor* Other : Nearby)
	{
		const UCataclysmImpactEffect::FDrawnOtherwise Otherwise(bOwnLook, Other);
		FCataclysmDamageResult Resolved;
		ON_SCOPE_EXIT
		{
			if (bOwnLook && Resolved.Landed() > 0.0f)
			{
				SeenStruck.Add(Other);
			}
		};
		if (bByRecentDamage)
		{
			// A DIRECT BLOW OF THE SHARE OF DAMAGE TAKEN ON EACH ONE, as the maximum health one below. War trees E3.
			// NOT THE WEAPON'S OWN BLOW. See `ActOnNearbyNotTheWeaponsOwnBlowDelivery`.
			UCataclysmSkillEffects::ApplyDirectDamage(
				Self, Other, ByRecentDamage, ActOnNearbyNotTheWeaponsOwnBlowDelivery(), &Resolved);
			continue;
		}
		if (bByMaximumHealth)
		{
			// A DIRECT BLOW OF THE SHARE OF MAXIMUM HEALTH ON EACH ONE, as the hit-sized one below. War trees E2.
			// NOT THE WEAPON'S OWN BLOW. See `ActOnNearbyNotTheWeaponsOwnBlowDelivery`.
			UCataclysmSkillEffects::ApplyDirectDamage(
				Self, Other, ByMaximumHealth, ActOnNearbyNotTheWeaponsOwnBlowDelivery(), &Resolved);
			continue;
		}
		if (bByHit)
		{
			// A BLOW OF THE SHARE OF WHAT THE HIT TOOK FROM HEALTH, meeting each enemy's mitigation as a blow does, the
			// struck one included: "all enemies within". ACT ON EVENT IS DEPTH ONE, so these blows fire none of the
			// wearer's own rows, this one included.
			// DELIVERED AS A SHARE OF A BLOW, as the line above is. See `ActOnNearbyNotTheWeaponsOwnBlowDelivery`.
			UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, ByHit, ActOnNearbyNotTheWeaponsOwnBlowDelivery(), &Resolved);
			continue;
		}
		if (Action.Nearby == ECataclysmNearbyAction::ArmourRemoved)
		{
			// THE ROW'S ARMOUR STACK ON EACH ONE, as `EnemyArmorRemovedAction` places it on the enemy struck: its
			// window restarts at each placing and its cap holds. Warlord (V2b, 2026-11-25).
			if (UCataclysmAbilitySystemComponent* Theirs =
					Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Other)))
			{
				Theirs->ReceivePlacedStack(Action.PlacedKey, Action.Percent, Action.StackSeconds, Action.StackCap,
										   /*bCutsDamage=*/false);
			}
			continue;
		}
		if (Action.Nearby == ECataclysmNearbyAction::Smite)
		{
			// A REAL HIT OF THE STATED SHARE OF WEAPON DAMAGE, as the Nova's
			// is: "Smite ... a nova at 100% of weapon damage", the judgement of
			// 2026-09-11. ACT ON EVENT IS DEPTH ONE, so these hits fire none of
			// the wearer's own `hit_dealt` or `critical_strike` rows.
			UCataclysmSkillEffects::ApplyHit(Self, Other, Action.Percent, FGameplayTagContainer(), ARowsAnswerDelivery(), &Resolved);
			continue;
		}
		if (Action.Nearby == ECataclysmNearbyAction::SmiteByArmour)
		{
			// A BLOW OF THE STATED SHARE OF THE WEARER'S ARMOUR, meeting each
			// enemy's mitigation as a blow does. Issue #1833 group E part 3, ruled
			// 2026-10-02. The armour is the wearer's own, asked as a blow asks it.
			const UCataclysmCombatAttributeSet* Combat = GetSet<UCataclysmCombatAttributeSet>();
			const float Armour = StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(),
				Combat ? Combat->GetArmor() : 0.0f);
			// AND WITHERED TOUCH ON THE WEARER, ruled 2026-10-26 (#2541): the curse cuts a share of one of the
			// player's own stats, and this is a share of its own armour. `Self` is the avatar, which the curse
			// lands on; a minion's rows are its own and it carries no curse.
			const float Amount = Armour * Action.Percent / 100.0f
				* UCataclysmSkillEffects::KeptUnderWitheredTouch(Self);
			if (Amount > 0.0f)
			{
				UCataclysmSkillEffects::ApplyDirectDamage(Self, Other, Amount, ARowsAnswerDelivery(), &Resolved);
			}
			continue;
		}

		// A HEAL NEVER REACHES THE WEARER'S OWN SIDE, maddened or not. See
		// `UCataclysmTeams::ShareSideIgnoringMadness`: `FindEnemiesInSphere`
		// returns a maddened player's thralls and imps, and this must not heal
		// them.
		if (UCataclysmTeams::ShareSideIgnoringMadness(Self, Other))
		{
			continue;
		}
		UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Other);
		if (!Theirs)
		{
			continue;
		}
		// EACH BY ITS OWN MAXIMUM, through `TopUp`, the one route every heal of
		// health takes (#2187), so its healing ceiling and anything reducing the
		// healing it receives apply.
		const float Gain = Theirs->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Action.Percent / 100.0f;
		UCataclysmRegeneration::TopUp(*Theirs,
			UCataclysmVitalAttributeSet::GetHealthAttribute(),
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute(),
			Gain, FGameplayTagContainer());
	}
}

float UCataclysmAbilitySystemComponent::ClassResourceGainScaled(
	const UAbilitySystemComponent* AbilitySystem, float Change)
{
	// ONLY A GAIN. Ruled 2026-10-07: "generates faster" and "generates slower"
	// are about what arrives, so a loss, a spend and a decay leave as they came.
	if (Change <= 0.0f)
	{
		return Change;
	}

	const UCataclysmAbilitySystemComponent* Asking =
		Cast<const UCataclysmAbilitySystemComponent>(AbilitySystem);
	if (!Asking)
	{
		return Change;
	}

	// NO TAGS: a generation rate is the character's and not a skill's. THE
	// FALLBACK IS THE BASE, so a character nothing was recorded for gains at
	// the normal rate rather than at none.
	const float Percent = Asking->StatForSkill(
		FName(ClassResourceGenerationStat), FGameplayTagContainer(), NormalClassResourceGeneration);

	// NEVER BELOW NOUGHT: generating slower than not at all is not a loss.
	return Change * FMath::Max(0.0f, Percent) / 100.0f;
}

float UCataclysmAbilitySystemComponent::ScaledByItsRow(const FCataclysmPoolAction& Action, float Amount) const
{
	if (Action.Scale == ECataclysmStatScale::Fixed)
	{
		return Amount;
	}
	FCataclysmStatModifier PerStep;
	PerStep.Value = Amount;
	PerStep.Scale = Action.Scale;
	PerStep.ScaleStep = Action.ScaleStep;
	PerStep.ScaleMaxSteps = Action.ScaleMaxSteps;
	FCataclysmStatConditions State = CurrentConditions();
	if (Action.Scale == ECataclysmStatScale::PerSkillReady)
	{
		State.SkillsReady = CountSkillsReady();
	}
	else if (Action.Scale == ECataclysmStatScale::PerEnemyInReach)
	{
		PerStep.ReachMetres = Action.EventValue;
		State = WithEnemiesInReach({PerStep}, State);
	}
	return UCataclysmStatPipeline::ScaledValue(PerStep, State);
}

void UCataclysmAbilitySystemComponent::ApplyPoolAction(
	const FCataclysmPoolAction& Action, const FGameplayTagContainer* EventTags,
	float EventAmount)
{
	// A TEMPORARY ABSORB IS NOT A POOL OF TWO ATTRIBUTES, so it is granted here,
	// before the pair is asked for. The project owner, 2026-10-07: it is separate
	// from the energy shield. The row's value is a percentage of MAXIMUM HEALTH,
	// whatever its Fraction Of would say; the generator refuses a row that states
	// one. See `GrantTemporaryAbsorb`.
	// WRATH INCARNATE'S PULSE, V3a (2026-11-25): the row's share of the retaliation the big hit earns, to every enemy
	// within its Event Value in metres. Only while a big hit's rows act, which the generator makes its one event; at
	// any other time there is no blow to size it by, and nothing is paid.
	if (Action.bRetaliationPulse)
	{
		if (bPayingForABigHit && BigHitBlowWorth > 0.0f)
		{
			UCataclysmRetaliation::PayPulseFor(this, GetAvatarActor(), Action.EventValue, BigHitBlowWorth,
											   Action.Percent, /*bApplyBleed=*/false);
		}
		return;
	}

	if (Action.bCriticalStrikeBarrier)
	{
		// TOUCH OF NOTHING REFUSES IT, as it refuses the absorb below. Issue #1722.
		if (!RefusedByTouchOfNothing(Action))
		{
			AddCriticalStrikeBarrier(Action);
		}
		return;
	}

	if (Action.bTemporaryAbsorb)
	{
		// TOUCH OF NOTHING REFUSES THE ABSORB, unless a drawback granted it. Issue #1722.
		if (!RefusedByTouchOfNothing(Action))
		GrantTemporaryAbsorb(
			GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				* Action.Percent / 100.0f);
		return;
	}

	FGameplayAttribute Held;
	FGameplayAttribute Maximum;
	if (!PoolAttributesFor(Action.Pool, Held, Maximum))
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("A worn enchantment moves the pool '%s', which this build has "
					"no attributes for, so it does nothing. Regenerate "
					"game/Data/EnchantmentEffects.csv from the workbook."),
			   *Action.Pool.ToString());
		return;
	}

	// THREE THINGS THE PERCENTAGE CAN BE OF, and they differ: the maximum and
	// what is held differ on a hurt character, and the amount the event carried
	// is not a property of the pool at all.
	float Base = 0.0f;
	switch (Action.Base)
	{
	case ECataclysmPoolActionBase::Current:
		Base = GetNumericAttribute(Held);
		break;
	case ECataclysmPoolActionBase::EventAmount:
		Base = EventAmount;
		break;
	// LAST RESORT: every Fervour held is spent (a spend, through `FCataclysmWarFervour::SpendAllHeld`, as Undying's
	// is) and the maximum is paid once for each. Health only. The owner's Bulwark tree edit, 2026-12-21.
	case ECataclysmPoolActionBase::ForEachFervourHeldSpent:
		if (Action.Pool != HealthPoolName || !GetSet<UCataclysmClassResourceAttributeSet>())
		{
			return;
		}
		Base = GetNumericAttribute(Maximum) * FCataclysmWarFervour::SpendAllHeld(this);
		break;
	case ECataclysmPoolActionBase::Maximum:
	default:
		Base = GetNumericAttribute(Maximum);
		break;
	}
	(void)EventTags;
	float Amount = Base * Action.Percent / 100.0f;
	// "UP TO 30% OF YOUR MAXIMUM HP": the cap is a stat row, asked with no tags.
	if (Action.Base == ECataclysmPoolActionBase::ForEachFervourHeldSpent)
	{
		const float CapPercent =
			StatForSkill(FName(FCataclysmWarFervour::FervourSpentHealCapStat), FGameplayTagContainer(), 0.0f);
		if (CapPercent > 0.0f)
		{
			Amount = FMath::Min(Amount, GetNumericAttribute(Maximum) * CapPercent / 100.0f);
		}
	}

	// A FLAT AMOUNT, THE CLASS RESOURCE AND HEALTH ONLY: the value itself (the Death trees' slice C6b3, 2026-11-25),
	// and health since the Shadow tree's slice S3 (2026-12-20) for Slow Exhale, "Evading a hit restores 5 health per
	// point". A health amount is healing, through `TopUp` below, as a share of the maximum is. Any other pool pays
	// nothing for it; the generator refuses one.
	if (Action.Base == ECataclysmPoolActionBase::Points)
	{
		if (Action.Pool != ClassResourcePoolName && Action.Pool != HealthPoolName)
		{
			return;
		}
		Amount = Action.Percent;
	}

	// "FOR EACH X": the amount times the scale's count. The new-code drawbacks' slice 3 (2026-12-18).
	Amount = ScaledByItsRow(Action, Amount);

	// A ROW THAT GRANTS CLASS RESOURCE IS GENERATION TOO. Ruled 2026-10-07: the
	// eighth place the pool is filled, beside the seven in `UCataclysmFervour`.
	// Only this pool, and only a positive amount -- the helper leaves a row that
	// takes class resource away exactly as it was.
	if (Action.Pool == ClassResourcePoolName)
	{
		Amount = ClassResourceGainScaled(this, Amount);
	}
	if (FMath::IsNearlyZero(Amount))
	{
		return;
	}

	// A GAIN OF CLASS RESOURCE REACHES `UCataclysmFervour::RaisePool` THROUGH `TopUp` BELOW, as every other gain to that
	// pool does: `TopUp` hands the whole gain of that pool to `RaisePool` (since commit 61a254cbe, Overflow hears every
	// gain), which holds it to the full bar after reserves (`MaximumClassResourceAsked`). As ruled by the coordinating session in the Death trees' slice C6b3 (2026-11-25), for a
	// `points` row and the three enchantment rows that grant class resource; scaled by `class_resource_generation` above.
	// THIS FUNCTION HAD A BRANCH OF ITS OWN THAT CALLED `RaisePool` until issue #2936: it did what `TopUp` does, so a
	// guard break on it changed nothing any test could see. The one difference its removal makes is `TopUp`'s own first
	// refusal, a held swing that forbids healing (The Whole Weight), which refuses every pool, Fervour included.

	if (Amount > 0.0f)
	{
		// A RESTORE GOES THROUGH `TopUp`, WHICH IS THE HEALING PATH. Ruled
		// 2026-09-14: a restore of health IS healing, so the nodes that boost
		// healing reach it and the Masochist's rule that healing removes Fervour
		// applies to it. Both of those are written about "healing" with no
		// exception for an item, and `TopUp` is what makes both true.
		//
		// NO TAGS. `Keyword.Regeneration` is for a regeneration step and leech
		// carries none; an item's restore is neither, so it carries nothing and a
		// node scoped to one source does not reach it while an unscoped one does.
		UCataclysmRegeneration::TopUp(*this, Held, Maximum, Amount,
									  FGameplayTagContainer());
		return;
	}

	// A DRAIN TAKES THE RULE OF A COST AND NOT THE PATH OF ONE. Ruled
	// 2026-09-14. It writes the pool and nothing else: no on-damage effect
	// fires, no Sanguine Momentum stack is granted, and the health-cost clock is
	// not stamped. Those last two are what
	// `UCataclysmSkillTemplate::PayHealthCost` does beside moving health, and
	// they are about paying for a skill rather than about an item taking
	// something.
	//
	// AND IT CANNOT KILL. Health floors at one and every other pool at zero. A
	// percentage of what is currently held cannot reach zero by itself anyway,
	// which is why the two bases are not the same question.
	// A DRAIN OF MANA FROM A CHARACTER WHOSE SHIELD PROTECTS ITS MANA comes from the shield first, through the one
	// helper a cost uses (D1-5 and H2, the new-code drawbacks' slice 4, 2026-12-18). The whole drain is offered, so
	// the shield is not limited to the mana held; neither pool goes below nought.
	if (Action.Pool == ManaPoolName && Amount < 0.0f && UCataclysmRegeneration::EnergyShieldProtectsMana(this))
	{
		UCataclysmRegeneration::LoseMana(*this, -Amount);
		return;
	}

	const float Floor = (Action.Pool == HealthPoolName) ? 1.0f : 0.0f;
	const float Current = GetNumericAttribute(Held);
	const float Change = FMath::Max(Floor, Current + Amount) - Current;
	if (!FMath::IsNearlyZero(Change))
	{
		const FCataclysmFervourSource FervourLogSource(this, TEXT("pool action"));
		ApplyModToAttribute(Held, EGameplayModOp::Additive, Change);

		// A DRAIN OF FERVOUR, for Crimson Tide's heal for every 10 Fervour drained (2026-11-25).
		if (Held == UCataclysmClassResourceAttributeSet::GetClassResourceAttribute())
		{
			FCataclysmWarFervour::NoteFervourSpentOrDrained(this, -Change);
		}
	}
}
void UCataclysmAbilitySystemComponent::NoteBlowTakenForRetaliation(float DamageTaken)
{
	const UWorld* World = GetWorld();
	if (DamageTaken <= 0.0f || !World)
	{
		return;
	}
	LastBlowTakenForRetaliation = DamageTaken;
	LastBlowTakenAtSeconds = World->GetTimeSeconds();
}

float UCataclysmAbilitySystemComponent::LastBlowTakenThisFloor() const
{
	const UWorld* World = GetWorld();
	if (LastBlowTakenForRetaliation <= 0.0f || LastBlowTakenAtSeconds < 0.0f || !World)
	{
		return 0.0f;
	}
	// TAKEN BEFORE THIS FLOOR BEGAN IS NOT "THIS FLOOR", read off the same floor clock `CurrentConditions` reads. A floor
	// that has not begun (-1) leaves the blow as it is.
	if (const ACataclysmPlayerState* Player = Cast<ACataclysmPlayerState>(GetOwnerActor()))
	{
		const float Now = World->GetTimeSeconds();
		const float OnFloor = Player->SecondsOnFloor(Now);
		if (OnFloor >= 0.0f && Now - LastBlowTakenAtSeconds > OnFloor)
		{
			return 0.0f;
		}
	}
	return LastBlowTakenForRetaliation;
}

bool UCataclysmAbilitySystemComponent::RemoveStatModifier(int32 Handle)
{
	const int32 Index = StatModifierHandles.IndexOfByKey(Handle);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	// RemoveAt rather than RemoveAtSwap, so the two arrays stay aligned and the
	// order a character's modifiers were added in is the order they apply in.
	// Order does not change the arithmetic -- increases sum and More multipliers
	// commute -- but it does change what a breakdown reads like.
	StatModifiers.RemoveAt(Index);
	StatModifierHandles.RemoveAt(Index);
	return true;
}

bool UCataclysmAbilitySystemComponent::SetStatModifierValue(int32 Handle,
															float NewValue)
{
	const int32 Index = StatModifierHandles.IndexOfByKey(Handle);
	if (Index == INDEX_NONE)
	{
		return false;
	}

	StatModifiers[Index].Value = NewValue;
	return true;
}

float UCataclysmAbilitySystemComponent::GetStatModifierValue(int32 Handle) const
{
	const int32 Index = StatModifierHandles.IndexOfByKey(Handle);
	return Index == INDEX_NONE ? 0.0f : StatModifiers[Index].Value;
}

int32 UCataclysmAbilitySystemComponent::ExecutePeriodicEffectsGrantingForTests(
	const FGameplayTag& GrantedTag)
{
	if (!GrantedTag.IsValid())
	{
		return 0;
	}

	// FOUND THE WAY `UCataclysmSkillEffects::RemoveEffectsGranting` FINDS THEM:
	// by the tag the effect grants this character, which for a damage-over-time
	// effect is its ailment.
	FGameplayTagContainer Granted;
	Granted.AddTag(GrantedTag);
	const TArray<FActiveGameplayEffectHandle> Running = GetActiveEffects(
		FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Granted));

	for (const FActiveGameplayEffectHandle& Handle : Running)
	{
		ExecutePeriodicEffect(Handle);
	}
	return Running.Num();
}

// ==========================================================================
// Skill gadgets. Ruled 2026-10-16 (S1-S14).
// ==========================================================================

const TCHAR* UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat = TEXT("skill_slot_is_a_gadget");

namespace
{
	/** The slot a `Slot.*` tag names, or `None`. The one direction `CataclysmAbilitySlots` does not give. */
	ECataclysmAbilitySlot SkillGadgetSlotNamedBy(const FGameplayTag& SlotTag)
	{
		if (SlotTag.IsValid())
		{
			for (const ECataclysmAbilitySlot Slot : CataclysmAbilitySlots::All())
			{
				if (CataclysmAbilitySlots::Tag(Slot) == SlotTag)
				{
					return Slot;
				}
			}
		}
		return ECataclysmAbilitySlot::None;
	}

	/** Whether the skill `Avatar` holds in `Slot` is one no item turns into a trap or a gadget. See `StaysAnOrdinarySkill`. */
	bool HoldsAnOrdinarySkillIn(const AActor* Avatar, ECataclysmAbilitySlot Slot)
	{
		const UCataclysmWeaponSlotsComponent* const Slots =
			Avatar ? Avatar->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		const FCataclysmWeaponSkill* const Held = Slots
			? Slots->GetAvailableSkills().FindByPredicate(
				  [Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; })
			: nullptr;
		return Held && ACataclysmMinion::StaysAnOrdinarySkill(*Held);
	}
}

FGameplayTagContainer UCataclysmAbilitySystemComponent::SkillGadgetSlotTags(ECataclysmAbilitySlot Slot) const
{
	// THE HELD SKILL'S OWN TAGS, which carry its `Slot.*` tag on every row, as the lock is asked with a skill's tags.
	// And the slot's tag added, so a slot whose weapon holds no skill for it is still answered by its row.
	// ONLY THEN, since issue #837 layer 3: a held skill's own tags carry the slot it was MADE for, which decides its
	// conversion wherever it sits (O1, 2026-10-25), so the key's tag is not added beside them. For a skill on its own key
	// the tag was in its tags already, so nothing changes for a character nothing moved.
	FGameplayTagContainer Tags;
	bool bHoldsASkill = false;
	const AActor* Avatar = GetAvatarActor();
	const UCataclysmWeaponSlotsComponent* Slots =
		Avatar ? Avatar->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
	if (Slots)
	{
		if (const FCataclysmWeaponSkill* Held = Slots->GetAvailableSkills().FindByPredicate(
				[Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; }))
		{
			// ITS EFFECTIVE TAGS, so a worn tag row reaches the gadget's lock as it reaches the skill. Ruled by the owner
			// 2026-12-09.
			Tags = UCataclysmStatPipeline::EffectiveSkillTags(Held->Tags, SkillTagChanges);
			bHoldsASkill = true;
		}
	}
	const FGameplayTag SlotTag = CataclysmAbilitySlots::Tag(Slot);
	if (SlotTag.IsValid() && !bHoldsASkill)
	{
		Tags.AddTag(SlotTag);
	}
	return Tags;
}

bool UCataclysmAbilitySystemComponent::SlotIsASkillGadget(ECataclysmAbilitySlot Slot) const
{
	// A FALLBACK OF NOUGHT: a character with no stat line, which is every enemy and a player before its first
	// refresh, has no slot converted.
	return Slot != ECataclysmAbilitySlot::None
		&& StatForSkill(FName(SkillSlotIsAGadgetStat), SkillGadgetSlotTags(Slot), 0.0f) > 0.0f
		// NOR A SLOT WHOSE SKILL STAYS AN ORDINARY ONE, Trade Places and Under Its Skin (2026-12-23): the press casts it.
		&& !HoldsAnOrdinarySkillIn(GetAvatarActor(), Slot);
}

namespace
{
	/**
	 * Where a press of `Slot` puts the gadget or trap an item turned it into: the player's feet, or those of the minion the
	 * slot's skill would start from for this aim (Gathering Dark, 2026-12-21), so that what the skill would have done from
	 * there is done there.
	 */
	FVector FeetForAConvertedSlot(const UCataclysmAbilitySystemComponent& System, AActor* Player, ECataclysmAbilitySlot Slot,
								  const FVector* AimAt)
	{
		const AActor* Minion = AimAt
			? UCataclysmNecromancerArmy::MinionASkillStartsFrom(Player, System.SkillGadgetSlotTags(Slot), *AimAt)
			: nullptr;
		return Minion ? Minion->GetActorLocation() : Player->GetActorLocation();
	}
}

namespace
{
	/**
	 * The player bends down and sets a trap or a gadget on the floor (2026-12-23). `End`, because a blow that still waits is not this one's.
	 * NOT WHILE ANOTHER SKILL IS IN USE: it would cut that skill's movement short, and its blow still falls at its own moment.
	 */
	void ShowSettingDown(const UCataclysmAbilitySystemComponent& System, AActor* Player)
	{
		if (ACataclysmPlayerCharacter* const Body = Cast<ACataclysmPlayerCharacter>(Player);
			Body && !System.AnotherSkillIsInUse(FGameplayAbilitySpecHandle()))
		{
			Body->PlaySkillMovement(FName(FCataclysmSkillVisuals::Device), ECataclysmMovementPart::End);
		}
	}
}

bool UCataclysmAbilitySystemComponent::PressOfASkillGadgetSlot(const FGameplayTag& SlotTag, const FVector* AimAt)
{
	const ECataclysmAbilitySlot Slot = SkillGadgetSlotNamedBy(SlotTag);
	// A SLOT CONVERTED INTO A TRAP AS WELL MAKES A TRAP (ruled 2026-10-19, T17), so it is left to the trap's press: the
	// player controller offers the press here first, before its stun check.
	if (!SlotIsASkillGadget(Slot) || SlotIsASkillTrap(Slot))
	{
		return false;
	}

	// ONCE PER PRESS AND NOT ONCE PER FRAME. The binding fires every frame the key is held, as issue #1016 found for
	// a click on a screen; the release clears it.
	if (SkillGadgetSlotsHeldDown.Contains(Slot))
	{
		return true;
	}
	SkillGadgetSlotsHeldDown.Add(Slot);
	if (KeptForTheLanding(SlotTag, AimAt))
	{
		return true;
	}

	// AND A DEAD PLAYER PLACES AND MOVES NOTHING, as a dead player's trap press places nothing (below, since the traps'
	// first layer). Issue #3216, ruled 2026-12-09 by the coordinating session: a key acting after death is the same
	// fault whatever the slot holds. A STUN STILL REFUSES NOTHING HERE (S7), and this does not ask about one. The press
	// is still taken, so it queues no skill either.
	AActor* Player = GetAvatarActor();
	if (!IsValid(Player) || !IsOwnerActorAuthoritative() || UCataclysmSkillEffects::IsDead(Player))
	{
		return true;
	}

	// AT THE CHARACTER'S FEET, as a deployable with no range is put down: its own location.
	const FVector At = Player->GetActorLocation();

	// THE GADGET RULE (V5g, the owner's second message, 2026-11-25): "no moving unless you don't have enough fervour to
	// put out another ... then they all move to where you select". ANOTHER GADGET WHENEVER THE POOL CAN HOLD ITS RESERVE;
	// there is no longer one per slot.
	if (SkillGadgetMayBePlacedNow(Slot))
	{
		if (ACataclysmMinion::PlaceSkillGadget(Player, Slot, FeetForAConvertedSlot(*this, Player, Slot, AimAt)))
		{
			ShowSettingDown(*this, Player);
		}
		return true;
	}
	// AND WITH NO ROOM, EVERY GADGET MOVES TO WHERE THE PLAYER AIMS (G1), keeping each one's health and clock, at the
	// player's own height. Nothing is placed. THE MOVE STARTS THE SKILL'S COOLDOWN (G3 as revised after window war2-w1):
	// for a converted slot, the interval its gadgets cast on; a move press while it runs does nothing.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	if (SkillGadgetMoveSecondsLeft(Slot) > 0.0f)
	{
		return true;
	}
	const FVector MoveTo = AimAt ? FVector(AimAt->X, AimAt->Y, At.Z) : At;
	ACataclysmMinion::MoveEveryGadgetOf(Player, MoveTo);
	float Cooldown = 0.0f;
	if (const ACataclysmMinion* Newest = SkillGadgetIn(Slot))
	{
		FCataclysmWeaponSkill Skill;
		if (Newest->SkillGadgetsSkill(Skill))
		{
			Cooldown = Newest->SkillGadgetSecondsBetweenCasts(Skill);
		}
	}
	// LESS WHAT SCRAP AND REBUILD HELD FOR THE NEXT MOVE (window 2, 2026-11-28), taken by this one.
	SkillGadgetMoveReadyAtSeconds.Add(Slot, Now + FMath::Max(0.0f, Cooldown - PendingGadgetMoveCooldownCut));
	PendingGadgetMoveCooldownCut = 0.0f;
	return true;
}

bool UCataclysmAbilitySystemComponent::SkillGadgetMayBePlacedNow(ECataclysmAbilitySlot Slot) const
{
	AActor* Player = GetAvatarActor();
	return SlotIsASkillGadget(Slot) && !SlotIsASkillTrap(Slot) && IsValid(Player) && IsOwnerActorAuthoritative()
		&& !UCataclysmSkillEffects::IsDead(Player)
		&& UCataclysmCommand::HasRoomToReserve(Player, ACataclysmMinion::SkillGadgetReserveFor(Player, Slot));
}

float UCataclysmAbilitySystemComponent::SkillGadgetMoveSecondsLeft(ECataclysmAbilitySlot Slot) const
{
	const UWorld* World = GetWorld();
	const float* Ready = SkillGadgetMoveReadyAtSeconds.Find(Slot);
	return World && Ready ? FMath::Max(0.0f, *Ready - World->GetTimeSeconds()) : 0.0f;
}

void UCataclysmAbilitySystemComponent::ReleaseOfASkillGadgetSlot(const FGameplayTag& SlotTag)
{
	SkillGadgetSlotsHeldDown.Remove(SkillGadgetSlotNamedBy(SlotTag));
}

ACataclysmMinion* UCataclysmAbilitySystemComponent::SkillGadgetIn(ECataclysmAbilitySlot Slot) const
{
	// THE NEWEST LIVING ONE (G4), out of every device the character commands. `DevicesOf` leaves out the dead.
	ACataclysmMinion* Newest = nullptr;
	if (Slot == ECataclysmAbilitySlot::None)
	{
		return nullptr;
	}
	for (ACataclysmMinion* Each : ACataclysmMinion::DevicesOf(GetAvatarActor()))
	{
		if (Each->IsSkillGadget() && Each->SkillGadgetSlot == Slot && (!Newest || Each->SpawnOrder > Newest->SpawnOrder))
		{
			Newest = Each;
		}
	}
	return Newest;
}

UCataclysmAbilitySystemComponent::FPricingASkillGadgetsBlow::FPricingASkillGadgetsBlow(
	UCataclysmAbilitySystemComponent* InSystem, const ACataclysmMinion* Gadget)
	: System(Gadget ? InSystem : nullptr)
{
	if (System)
	{
		Before = System->SkillGadgetBeingPriced;
		System->SkillGadgetBeingPriced = Gadget;
		bActive = true;
	}
}

UCataclysmAbilitySystemComponent::FPricingASkillGadgetsBlow::~FPricingASkillGadgetsBlow()
{
	End();
}

void UCataclysmAbilitySystemComponent::FPricingASkillGadgetsBlow::End()
{
	if (bActive && System)
	{
		System->SkillGadgetBeingPriced = Before;
	}
	bActive = false;
}

float UCataclysmAbilitySystemComponent::FlatOfStatNamingTag(
	FName Stat, const FGameplayTag& Named, const FGameplayTagContainer& Tags, const AActor* Target) const
{
	return Named.IsValid() ? FlatOfStatNamingTag(Stat, FGameplayTagContainer(Named), Tags, Target) : 0.0f;
}

float UCataclysmAbilitySystemComponent::FlatOfStatNamingTag(
	FName Stat, const FGameplayTagContainer& Named, const FGameplayTagContainer& Tags, const AActor* Target) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs || Named.IsEmpty())
	{
		return 0.0f;
	}
	// THE ROWS NAMING ANY OF THE TAGS, as `StatNamingTagAppliedTo` keeps them, on a base of nought, and only the Flat bucket
	// read back: the increases among them are the caller's to apply where it applies every other increase.
	TArray<FCataclysmStatModifier> Naming;
	for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
	{
		if (Modifier.RequiredTags.HasAnyExact(Named))
		{
			Naming.Add(Modifier);
		}
	}
	if (Naming.IsEmpty())
	{
		return 0.0f;
	}
	const FCataclysmStatConditions State =
		WithEnemiesInReach(Naming, WithTargetState(Naming, Target, CurrentConditions()));
	return FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(0.0f, Naming, Tags, State).Flat);
}

float UCataclysmAbilitySystemComponent::FlatTheAttributeCannotCarry(
	FName Stat, const FGameplayTag& LeavingOut, const FGameplayTagContainer& Tags, const AActor* Target) const
{
	return FlatTheAttributeCannotCarry(
		Stat, LeavingOut.IsValid() ? FGameplayTagContainer(LeavingOut) : FGameplayTagContainer(), Tags, Target);
}

float UCataclysmAbilitySystemComponent::FlatTheAttributeCannotCarry(
	FName Stat, const FGameplayTagContainer& LeavingOut, const FGameplayTagContainer& Tags, const AActor* Target) const
{
	const FCataclysmStatInputs* Inputs = StatInputs.Find(Stat);
	if (!Inputs)
	{
		return 0.0f;
	}
	// THE FLAT ROWS WITH A TAG, A CONDITION OR A SCALE, and not those naming `LeavingOut`. Issue #2499. The global scope
	// tag constrains nothing (`UCataclysmStatPipeline::ModifierApplies`), so a row requiring only it is plain.
	const FGameplayTag Global = UCataclysmStatPipeline::GlobalScopeTag();
	TArray<FCataclysmStatModifier> Uncarried;
	for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
	{
		if (Modifier.Bucket != ECataclysmStatBucket::Flat || Modifier.RequiredTags.HasAnyExact(LeavingOut))
		{
			continue;
		}
		bool bScopedByTag = false;
		for (const FGameplayTag& Required : Modifier.RequiredTags)
		{
			bScopedByTag = bScopedByTag || !(Global.IsValid() && Required == Global);
		}
		if (bScopedByTag || Modifier.Condition != ECataclysmStatCondition::Always
			|| Modifier.Condition2 != ECataclysmStatCondition::Always || Modifier.Scale != ECataclysmStatScale::Fixed)
		{
			Uncarried.Add(Modifier);
		}
	}
	if (Uncarried.IsEmpty())
	{
		return 0.0f;
	}
	// NOW, LESS WHAT THE ATTRIBUTE ALREADY HOLDS OF THEM: the attribute is worked out with an empty tag container and
	// an empty state (`UCataclysmPlayerClassStats`), and the Flat bucket is a sum, so this is those rows' share of it.
	const FCataclysmStatConditions State =
		WithEnemiesInReach(Uncarried, WithTargetState(Uncarried, Target, CurrentConditions()));
	const float Holding = UCataclysmStatPipeline::Evaluate(0.0f, Uncarried, Tags, State).Flat;
	const float InTheAttribute = UCataclysmStatPipeline::Evaluate(0.0f, Uncarried, FGameplayTagContainer()).Flat;
	return FMath::Max(0.0f, Holding - InTheAttribute);
}

// ==========================================================================
// Skill traps. Ruled 2026-10-19 (T1-T19).
// ==========================================================================

const TCHAR* UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat = TEXT("skill_slot_is_a_trap");

bool UCataclysmAbilitySystemComponent::SlotIsASkillTrap(ECataclysmAbilitySlot Slot) const
{
	// ASKED AS `SlotIsASkillGadget` ASKS ITS FLAG, with a fallback of nought: a character with no stat line has no
	// slot converted.
	return Slot != ECataclysmAbilitySlot::None
		&& StatForSkill(FName(SkillSlotIsATrapStat), SkillGadgetSlotTags(Slot), 0.0f) > 0.0f
		&& !HoldsAnOrdinarySkillIn(GetAvatarActor(), Slot);
}

bool UCataclysmAbilitySystemComponent::PressOfASkillTrapSlot(const FGameplayTag& SlotTag, const FVector* AimAt)
{
	const ECataclysmAbilitySlot Slot = SkillGadgetSlotNamedBy(SlotTag);
	if (!SlotIsASkillTrap(Slot))
	{
		return false;
	}

	// ONCE PER PRESS AND NOT ONCE PER FRAME, as the skill gadget's press; the release clears it.
	if (SkillTrapSlotsHeldDown.Contains(Slot))
	{
		return true;
	}
	SkillTrapSlotsHeldDown.Add(Slot);
	if (KeptForTheLanding(SlotTag, AimAt))
	{
		return true;
	}

	AActor* Player = GetAvatarActor();
	if (!IsValid(Player) || !IsOwnerActorAuthoritative() || UCataclysmSkillEffects::IsDead(Player))
	{
		return true;
	}

	// THE SKILL THE KEY WOULD HAVE STARTED: the spec carrying the slot's tag, as `AbilityInputTagPressed` finds it, and
	// its instance. A SLOT HOLDING NO SKILL STILL PLACES A TRAP, which never triggers (T8) and costs nothing, as a slot
	// holding none still places a skill gadget.
	FGameplayAbilitySpecHandle Handle;
	UCataclysmGameplayAbility* Ability = nullptr;
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(SlotTag))
		{
			Handle = Spec.Handle;
			Ability = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
			Ability = Ability ? Ability : Cast<UCataclysmGameplayAbility>(Spec.Ability);
			break;
		}
	}
	const FGameplayAbilityActorInfo* Info = AbilityActorInfo.Get();

	// EVERY QUESTION THE PRESS ASKS BEFORE IT PLACES, in one function that `IsReadyToUse` asks too, so a slot is "ready"
	// exactly when its press would place a trap (the new-code drawbacks' slice 3, 2026-12-18).
	if (!SkillTrapMayBePlacedNow(Slot))
	{
		return true;
	}

	const bool bBasicTrap = Slot == ECataclysmAbilitySlot::BasicAttack;
	const bool bTimedByItsUse = !bBasicTrap && Ability && Ability->GetBaseCooldown() <= 0.0f;

	// AT THE CHARACTER'S FEET (T3), or at those of the minion the slot's skill would start from; AND POINTING THE WAY THE
	// PLAYER AIMS from there, for a cast with no enemy near (2026-12-23).
	const FVector Feet = FeetForAConvertedSlot(*this, Player, Slot, AimAt);
	const FVector Way = AimAt ? *AimAt - Feet : FVector::ZeroVector;
	const ACataclysmMinion* Placed =
		ACataclysmMinion::PlaceSkillTrap(Player, Slot, Feet, /*Beside=*/nullptr, AimAt ? &Way : nullptr);
	if (Placed)
	{
		ShowSettingDown(*this, Player);
	}
	if (Placed && bBasicTrap)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		BasicSkillTrapPlacedAtSeconds = Now;
	}
	if (Placed && bTimedByItsUse)
	{
		SkillTrapPlacedAtSeconds.Add(Slot, GetWorld()->GetTimeSeconds());
	}
	if (!Placed || !Ability || !Info)
	{
		return true;
	}

	// THE PRESS IS THE SKILL USE (T19): THE COST PAID AND THE COOLDOWN STARTED by the skill's own two calls, which a
	// commit makes, and the skill-used notice sent, so `skill_use` is raised for the press. The trap's cast later is a
	// free start and raises none. WHAT A USE DOES BESIDES, AND THE PRESS DOES NOT: a health cost (a skill with one is
	// never cast by a trap), the next-use charges, the Nth-attack count and the windows a use opens. But what this
	// character pays from health IN PLACE of the skill's own cost is that cost, and is taken last, as a use takes it.
	const FGameplayAbilityActivationInfo Activation;
	Ability->ApplyCost(Handle, Info, Activation);
	Ability->ApplyCooldown(Handle, Info, Activation);
	const FVector At = Placed->GetActorLocation();
	UCataclysmCombatEvents::NoteSkillUsed(Player, Ability->DisplayedName(), Ability->SkillTagsForStats(), Slot, &At,
										  /*bHasCooldown=*/Ability->GetBaseCooldown() > 0.0f);
	if (UCataclysmSkillTemplate* Pressed = Cast<UCataclysmSkillTemplate>(Ability))
	{
		Pressed->PayTheCostMovedOntoHealth(this);
	}
	return true;
}

bool UCataclysmAbilitySystemComponent::SkillTrapMayBePlacedNow(ECataclysmAbilitySlot Slot) const
{
	// THE SKILL THE SLOT'S KEY WOULD HAVE STARTED, found as the press finds it, by the slot's tag.
	const FGameplayTag SlotTag = CataclysmAbilitySlots::Tag(Slot);
	FGameplayAbilitySpecHandle Handle;
	const UCataclysmGameplayAbility* Ability = nullptr;
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (SlotTag.IsValid() && Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(SlotTag))
		{
			Handle = Spec.Handle;
			Ability = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
			Ability = Ability ? Ability : Cast<UCataclysmGameplayAbility>(Spec.Ability);
			break;
		}
	}
	const FGameplayAbilityActorInfo* Info = AbilityActorInfo.Get();

	// ONLY WHEN THE SLOT'S COOLDOWN IS READY, THE COST CAN BE PAID AND NO LOCK HOLDS THE SKILL (T5): the questions a
	// press of the skill asks, by the same calls, so a trap is refused exactly when the skill would be. A refused press
	// places nothing and pays nothing.
	if (Ability && Info)
	{
		// THE BASIC ATTACK IS NEVER LOCKED, as `UCataclysmSkillTemplate::CanActivateAbility` exempts it by name ("Only
		// basic attacks function during this period"), so neither is its trap. Ruled 2026-10-21 (L1).
		const UCataclysmSkillTemplate* Template = Cast<UCataclysmSkillTemplate>(Ability);
		const bool bLocked = Template && Slot != ECataclysmAbilitySlot::BasicAttack
			&& (StatForSkill(FName(UCataclysmSkillSlots::LockedStat), Template->SkillTags, 0.0f) > 0.0f
				|| FCataclysmVoidModifiers::OnlyTheBasicAttackFor(GetAvatarActor()));
		// AND NOT INSIDE THE DELAY BETWEEN TWO USES OF A SKILL WITH CHARGES, which a key's press asks in
		// `ProcessAbilityInput` (the owner, 2026-12-12) and this press never reaches; `ApplyCooldown` below notes it.
		if (bLocked || SkillChargeDelaySecondsLeft(Slot) > 0.0f || !Ability->CheckCooldown(Handle, Info, nullptr)
			|| !Ability->CheckCost(Handle, Info, nullptr))
		{
			return false;
		}
	}

	// THE BASIC ATTACK'S TRAP, AT MOST ONCE PER SWING INTERVAL ON ONE CLOCK FOR EVERY BASIC TRAP, and only while the
	// player could swing (ruled 2026-10-21, L2). Its slot has no cooldown and costs nothing, so the questions above pass.
	const bool bBasicTrap = Slot == ECataclysmAbilitySlot::BasicAttack;
	if (bBasicTrap && !BasicSkillTrapMayBePlacedNow())
	{
		return false;
	}

	// A SLOT WHOSE SKILL HAS NO COOLDOWN, a Heavy since 2026-12-16, AT MOST ONCE PER ITS USE TIME, on its own clock
	// (`SkillTrapUseSeconds`). Its cooldown question above passes every press, so without this a trap went down on each.
	const bool bTimedByItsUse = !bBasicTrap && Ability && Ability->GetBaseCooldown() <= 0.0f;
	if (bTimedByItsUse)
	{
		const float UseSeconds = SkillTrapUseSeconds(*Ability);
		const float* Last = SkillTrapPlacedAtSeconds.Find(Slot);
		if (UseSeconds <= 0.0f || (Last && GetWorld()->GetTimeSeconds() < *Last + UseSeconds))
		{
			return false;
		}
	}

	return true;
}

float UCataclysmAbilitySystemComponent::SkillTrapUseSeconds(const UCataclysmGameplayAbility& Ability) const
{
	const float Swing = UCataclysmBasicAttack::SecondsBetweenSwingsForTags(this, Ability.SkillTagsForStats());
	return Swing > 0.0f ? Swing * Ability.GetUseTime() : 0.0f;
}

void UCataclysmAbilitySystemComponent::ReleaseOfASkillTrapSlot(const FGameplayTag& SlotTag)
{
	SkillTrapSlotsHeldDown.Remove(SkillGadgetSlotNamedBy(SlotTag));
}

void UCataclysmAbilitySystemComponent::TrapDamageNamingTrap(const FGameplayTagContainer& Tags, const AActor* Target,
															 float& OutIncreases, float& OutMore,
															 TWeakObjectPtr<const AActor> BlowsTrap,
															 int32 BlowsTriggering,
															 float BlowsMadeRoomMorePercent) const
{
	OutIncreases = 0.0f;
	OutMore = 1.0f;
	// THE TRAP WHOSE BLOW THIS IS, AND WHICH OF ITS TRIGGERINGS, held while the rows are judged and put back after, for
	// Ambush's `TargetNotYetTriggeredYourTrap` (the Saboteur's device conditions, 2026-11-25).
	TGuardValue<TWeakObjectPtr<const AActor>> PricingItsBlow(TrapWhoseBlowIsPriced, BlowsTrap);
	TGuardValue<int32> PricingItsTriggering(TrapTriggeringWhoseBlowIsPriced, BlowsTriggering);
	// AND REINFORCED HOUSING'S "Each earlier trigger gives it 20% more damage, up to 100% more" (the owner's approval of
	// 2026-12-21): one "more", the row's figure for each triggering of this trap before this one, added up and never past
	// `TrapReuseMostMorePercent`, on every blow of the trap whatever rows name it. Until then each multiplied the last.
	const float MorePerTrigger = StatForSkill(FName(ACataclysmMinion::TrapReuseMorePercentStat), FGameplayTagContainer(), 0.0f);
	const float Escalation = (MorePerTrigger > 0.0f && BlowsTriggering > 1)
		? 1.0f + FMath::Min(ACataclysmMinion::TrapReuseMostMorePercent,
							MorePerTrigger * static_cast<float>(BlowsTriggering - 1)) / 100.0f
		: 1.0f;
	// AND OVERWHELMING PRESENCE'S, a "more" beside it: "the new trap deals 50% more damage", fixed on the trap as the oldest
	// made room for it (the same approval, line 2).
	const float TheTrapsOwn = Escalation * (1.0f + FMath::Max(0.0f, BlowsMadeRoomMorePercent) / 100.0f);
	OutMore = TheTrapsOwn;
	const FCataclysmStatInputs* Inputs = StatInputs.Find(FName(TEXT("minion_damage")));
	const FGameplayTag Trap = FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Trap")), /*ErrorIfNotFound=*/false);
	if (!Inputs || !Trap.IsValid())
	{
		return;
	}

	// THE ROWS NAMING `Type.Trap` AND NO OTHER `minion_damage` ROW (T10), as `FlatOfStatNamingTag` keeps the rows naming
	// a tag: a row on every minion's damage is not trap damage.
	TArray<FCataclysmStatModifier> Naming;
	for (const FCataclysmStatModifier& Modifier : Inputs->Modifiers)
	{
		if (Modifier.RequiredTags.HasTagExact(Trap))
		{
			Naming.Add(Modifier);
		}
	}
	if (Naming.IsEmpty())
	{
		return;
	}
	const FCataclysmStatConditions State =
		WithEnemiesInReach(Naming, WithTargetState(Naming, Target, CurrentConditions()));
	const FCataclysmStatBreakdown Result = UCataclysmStatPipeline::Evaluate(0.0f, Naming, Tags, State);
	OutIncreases = Result.SumOfIncreases / 100.0f;
	OutMore = FMath::Max(0.0f, Result.MoreMultiplier) * TheTrapsOwn;
}

// ==========================================================================
// Traps, layer 2: the basic attack's trap clock. Ruled 2026-10-21 (L1, L2).
// ==========================================================================

bool UCataclysmAbilitySystemComponent::BasicSkillTrapMayBePlacedNow() const
{
	// THE SWING'S OWN TWO QUESTIONS, by the calls `ACataclysmPlayerController::TrySwingAt` makes: whether the player could
	// swing, and whether one swing interval has passed since the last basic trap. AN INTERVAL OF NOUGHT ANSWERS NO.
	const UWorld* World = GetWorld();
	if (!World || !UCataclysmBasicAttack::MaySwing(GetAvatarActor()))
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	return UCataclysmBasicAttack::IntervalHasPassed(BasicSkillTrapPlacedAtSeconds, Now,
													UCataclysmBasicAttack::SecondsBetweenSwingsFor(this));
}

float UCataclysmAbilitySystemComponent::BasicSkillTrapSecondsLeft() const
{
	const UWorld* World = GetWorld();
	const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(this);
	if (!World || Interval <= 0.0f)
	{
		return 0.0f;
	}
	const float Now = World->GetTimeSeconds();
	return FMath::Max(0.0f, BasicSkillTrapPlacedAtSeconds + Interval - Now);
}

// ==========================================================================
// Traps, layer 3: a damage over time at a size and a slow at a strength on another character, and own stacks that
// lapse alone. Ruled 2026-10-21 (M3, M4).
// ==========================================================================

const TCHAR* UCataclysmAbilitySystemComponent::ApplyStatusSizedAction = TEXT("apply_status_sized");
const TCHAR* UCataclysmAbilitySystemComponent::SlowForSecondsAction = TEXT("slow_for_seconds");
const TCHAR* UCataclysmAbilitySystemComponent::RollSkillAilmentsAction = TEXT("roll_skill_ailments");

void UCataclysmAbilitySystemComponent::GrantOwnStackLastingAlone(FName StackKey, float WindowSeconds)
{
	const UWorld* World = GetWorld();
	if (StackKey.IsNone() || WindowSeconds <= 0.0f || !World)
	{
		return;
	}

	// EACH STACK ITS OWN GRANT TIME, the lapsed ones let go, and NO CAP (M4 (a): the sentence names none). The count
	// and the window are written into `OwnStacks` too, so the line above the skill bar finds the row as it finds every
	// own stack; `OwnStacksHeld` counts from the grant times.
	const float Now = World->GetTimeSeconds();
	TArray<float>& Granted = OwnStacksLastingAlone.FindOrAdd(StackKey);
	Granted.RemoveAll([Now, WindowSeconds](float At) { return Now - At > WindowSeconds; });
	Granted.Add(Now);
	FOwnStack& Held = OwnStacks.FindOrAdd(StackKey);
	Held.Count = Granted.Num();
	Held.GrantedAtSeconds = Now;
	Held.WindowSeconds = WindowSeconds;
}

bool UCataclysmAbilitySystemComponent::LayALateSkillTrapSlow(const TWeakObjectPtr<AActor>& CastBy, AActor* Struck,
															  float DealtToHealth, float Landed)
{
	const UWorld* World = GetWorld();
	if (!World || !Struck)
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	LateSkillTrapSlows.RemoveAll([Now](const FLateSkillTrapSlow& Late) { return Now > Late.UntilSeconds; });
	const int32 Waiting = LateSkillTrapSlows.IndexOfByPredicate([&CastBy, Struck](const FLateSkillTrapSlow& Late)
	{
		return Late.Trap.HasSameIndexAndSerialNumber(CastBy) && Late.Enemy.Get() == Struck;
	});
	// THE OWNER'S AILMENT RULE AGAINST THIS BLOW: more than nought dealt on a living target (the owner's ruling of
	// 2026-11-26; from 2026-10-21, "Follow the tenth rule", until then, a tenth of maximum health). A blow short of it
	// leaves the slow waiting for the next.
	// WHAT THE BLOW LANDED, its shield's part included (the owner's ruling of 2026-11-26); the health figure when the
	// caller gave none.
	if (Waiting == INDEX_NONE
		|| !UCataclysmAilments::BlowCanCarryAnAilment(Struck, Landed >= 0.0f ? Landed : DealtToHealth))
	{
		return false;
	}
	const FLateSkillTrapSlow Late = LateSkillTrapSlows[Waiting];
	// ONCE PER TRAP: no longer waiting, whether or not it took.
	LateSkillTrapSlows.RemoveAt(Waiting);
	AActor* Slower = GetAvatarActor() ? GetAvatarActor() : GetOwnerActor();
	return Slower && UCataclysmAilments::ApplySlowOfStrength(Slower, Struck, Late.StrengthPercent, Late.Seconds);
}

// ==========================================================================
// Traps, layer 3b: a trap's late blows, priced and announced as the trap's. Ruled 2026-10-21 (#2462, Z1).
// ==========================================================================

void UCataclysmAbilitySystemComponent::NoteSkillTrapSpent(AActor* Trap, const FGameplayTagContainer& TrapTypeTags)
{
	if (!Trap)
	{
		return;
	}

	// THE OLDEST LET GO FIRST, past the delegated count: the record has no clock, so a buried weapon's leap is the
	// trap's however late it comes, and the list would otherwise grow by one with every trap a long floor triggers.
	while (SpentSkillTraps.Num() >= SpentSkillTrapsKept)
	{
		SpentSkillTraps.RemoveAt(0);
	}
	FSpentSkillTrap& Kept = SpentSkillTraps.AddDefaulted_GetRef();
	Kept.Trap = Trap;
	Kept.TypeTags = TrapTypeTags;
	// AND, SINCE TRAPS LAYER 4, THE ENEMY THAT SET IT OFF AND WHETHER ITS TRIGGER'S SHARE OF THAT ENEMY'S HEALTH WAS
	// ADDED (F4, F6), read off the trap, so a late blow of its cast on that enemy is priced as an instant one is.
	if (const ACataclysmMinion* AsTrap = Cast<const ACataclysmMinion>(Trap))
	{
		Kept.TriggeringEnemy = AsTrap->SkillTrapTriggeringEnemy;
		Kept.bGaveItsEnemysHealthShare = AsTrap->bSkillTrapGaveItsEnemysHealthShare;
		Kept.Triggering = AsTrap->SkillTrapTriggersMade;
		Kept.MadeRoomMorePercent = AsTrap->MadeRoomMorePercent;
	}
}

bool UCataclysmAbilitySystemComponent::SpentSkillTrapNamed(const TWeakObjectPtr<AActor>& CastBy,
														   FSpentSkillTrap& OutSpent) const
{
	// BY THE TRAP'S IDENTITY, AS THE LATE SLOW MATCHES IT (`LayALateSkillTrapSlow`): `HasSameIndexAndSerialNumber`
	// answers whether two weak pointers named one actor although it is gone, where `==` answers yes for any two stale ones.
	if (CastBy.IsExplicitlyNull())
	{
		return false;
	}
	const FSpentSkillTrap* Found = SpentSkillTraps.FindByPredicate([&CastBy](const FSpentSkillTrap& Spent)
	{
		return Spent.Trap.HasSameIndexAndSerialNumber(CastBy);
	});
	if (!Found)
	{
		return false;
	}
	OutSpent = *Found;
	return true;
}

// ==========================================================================
// Traps, layer 4: a used-up trap's share of its enemy's health, and an enemy a trap kills exploding. Ruled 2026-10-21
// (F6, F10 to F12).
// ==========================================================================

const TCHAR* UCataclysmAbilitySystemComponent::ExplodeVictimForKillingBlowAction = TEXT("explode_victim_for_killing_blow");

void UCataclysmAbilitySystemComponent::NoteSpentSkillTrapGaveItsEnemysHealthShare(const TWeakObjectPtr<AActor>& CastBy)
{
	// BY THE TRAP'S IDENTITY, as `SpentSkillTrapNamed` finds it.
	if (CastBy.IsExplicitlyNull())
	{
		return;
	}
	if (FSpentSkillTrap* Found = SpentSkillTraps.FindByPredicate([&CastBy](const FSpentSkillTrap& Spent)
		{
			return Spent.Trap.HasSameIndexAndSerialNumber(CastBy);
		}))
	{
		Found->bGaveItsEnemysHealthShare = true;
	}
}

// ==========================================================================
// Traps, layer 5: the player's other traps armed or set off, the queue and the chain guard. Ruled 2026-10-22 (H1 to
// H11; H5 (b) by the owner). The header carries the rulings.
// ==========================================================================

const TCHAR* UCataclysmAbilitySystemComponent::ArmTrapsNearbyAction = TEXT("arm_traps_nearby");
const TCHAR* UCataclysmAbilitySystemComponent::TriggerTrapsNearbyAction = TEXT("trigger_traps_nearby");

void UCataclysmAbilitySystemComponent::QueueSkillTrapSetOff(AActor* Trap, bool bEvenForADeadPlayer)
{
	if (!Trap)
	{
		return;
	}
	FQueuedSkillTrapSetOff& Queued = QueuedSkillTrapSetOffs.AddDefaulted_GetRef();
	Queued.Trap = Trap;
	Queued.bEvenForADeadPlayer = bEvenForADeadPlayer;
}

void UCataclysmAbilitySystemComponent::DrainQueuedSkillTrapSetOffs()
{
	// ONLY THE OUTERMOST CALL, AT DEPTH NOUGHT: a drain reached from inside a trap it sets off (its blows' events, its own
	// `trap_triggered`) returns at once, and the loop below takes up whatever that trap's event recorded, at the end, in
	// the order recorded.
	// AND NOT WHILE THE ABILITY LIST IS LOCKED (#2472): a trap set off under the lock would be refused at `Trigger` and
	// lost. The records and the chain wait, since this returns before the chain is emptied, and the end of the activation
	// that locked the list sets them off (`ActOnWhatWaitedForTheAbilityList`).
	if (PoolActionDepth > 0 || bDrainingQueuedSkillTrapSetOffs || AbilityListIsLocked())
	{
		return;
	}
	{
		TGuardValue<bool> Draining(bDrainingQueuedSkillTrapSetOffs, true);
		while (!QueuedSkillTrapSetOffs.IsEmpty())
		{
			// THE WEARER GONE: what waited is dropped, as a queued death is.
			if (!GetAvatarActor())
			{
				QueuedSkillTrapSetOffs.Reset();
				break;
			}
			const FQueuedSkillTrapSetOff Next = QueuedSkillTrapSetOffs[0];
			QueuedSkillTrapSetOffs.RemoveAt(0);

			// A TRAP GONE SINCE IT WAS RECORDED IS SKIPPED, and a dead one `TriggerSkillTrap` refuses. ITS TRIGGERING ENEMY
			// IS CHOSEN NOW, as it goes off (H6). A WHOLE TRIGGER (G-1 (a)): its cast, its blows' events and its own
			// `trap_triggered` are all at depth nought, so every row answers them.
			ACataclysmMinion* Trap = Cast<ACataclysmMinion>(Next.Trap.Get());
			if (!IsValid(Trap) || Trap->IsActorBeingDestroyed())
			{
				continue;
			}
			Trap->TriggerSkillTrap(Trap->SkillTrapEnemyForAForcedTrigger(), Next.bEvenForADeadPlayer);
		}
	}
	// THE CHAIN ENDS HERE: the event that began it and every trap it set off have been answered.
	SkillTrapsSetOffThisChain.Reset();
}

int32 UCataclysmAbilitySystemComponent::ActOnSkillTrapsNearby(const FCataclysmPoolAction& Action, FName Event,
															  const AActor* EventTarget)
{
	AActor* Wearer = GetAvatarActor();
	if (!Wearer)
	{
		return 0;
	}
	static const FName TrapTriggeredName(TEXT("trap_triggered"));
	static const FName GadgetDestroyedName(TEXT("gadget_destroyed"));
	static const FName PlayerDeathName(TEXT("player_death"));
	static const FName HealthFallsBelowName(TEXT("health_falls_below"));

	// MEASURED FROM THE TRAP THAT TRIGGERED, WHICH IS NEVER ONE OF THEM, OR FROM THE GADGET DESTROYED (H3); EVERY TRAP AT
	// THE PLAYER'S DEATH (H8), AND WHEN THE PLAYER'S HEALTH FALLS BELOW THE ROW'S LINE (issue #3201, 2026-12-09), since
	// neither event names a place. The trap that triggered stands while its event is raised, since every trap a row sets off
	// is set off by the drain, at depth nought, by its own `TriggerSkillTrap` (G-1 (a)).
	FVector From = FVector::ZeroVector;
	const AActor* TrapThatTriggered = nullptr;
	if (Event == TrapTriggeredName && SkillTrapRaisingItsTrigger.IsValid())
	{
		TrapThatTriggered = SkillTrapRaisingItsTrigger.Get();
		From = TrapThatTriggered->GetActorLocation();
	}
	else if (Event == GadgetDestroyedName)
	{
		// A GADGET KILLED, which is what raises `gadget_destroyed` (H7, T14). A Spike Trap killed raises it too (T15), and
		// that is a trap's death and not a gadget's (H7), so it arms and sets off nothing.
		const ACataclysmMinion* Destroyed = Cast<const ACataclysmMinion>(EventTarget);
		if (!Destroyed || !Destroyed->IsGadget())
		{
			return 0;
		}
		From = Destroyed->GetActorLocation();
	}
	else if (Event != PlayerDeathName && Event != HealthFallsBelowName)
	{
		return 0;
	}
	// EVERY TRAP, ON EITHER EVENT, AND FOR A DEAD PLAYER ON EITHER. A killing blow from above the line raises
	// `health_falls_below` AFTER the death: `UCataclysmVitalAttributeSet` calls `NotifyIfHealthReachedZero`, whose
	// `HandleDeath` marks the player dead, before `NotifyHealthChanged`, which raises the crossing. The gadget half
	// casts for a dead player (`ACataclysmMinion::FireEveryGadgetAtTheDeathOf`), so the trap half does too, and one
	// sentence's two halves act on the same blows. For a living player the permission changes nothing.
	const bool bEveryTrap = Event == PlayerDeathName || Event == HealthFallsBelowName;
	// THE ROW'S METRES, IN CENTIMETRES (H10).
	const float RadiusCm = Action.Percent * 100.0f;
	if (Action.bArmTrapsNearby)
	{
		return bEveryTrap || RadiusCm <= 0.0f
			? 0
			: ACataclysmMinion::ArmSkillTrapsNear(Wearer, From, RadiusCm, Action.bNearestTrapOnly, TrapThatTriggered);
	}

	// THE TRAP THAT BEGAN THE CHAIN IS IN IT (H5 (b)), so nothing this sets in motion sets it off again, though it may
	// stand, rearming.
	if (TrapThatTriggered
		&& !SkillTrapsSetOffThisChain.ContainsByPredicate([TrapThatTriggered](const TWeakObjectPtr<AActor>& Fired)
		{
			return Fired.Get() == TrapThatTriggered;
		}))
	{
		SkillTrapsSetOffThisChain.Add(SkillTrapRaisingItsTrigger);
	}
	if (!bEveryTrap && RadiusCm <= 0.0f)
	{
		return 0;
	}
	return ACataclysmMinion::SetOffSkillTrapsNear(Wearer, bEveryTrap ? nullptr : &From, RadiusCm,
												  Action.bNearestTrapOnly, TrapThatTriggered,
												  /*bEvenForADeadPlayer=*/bEveryTrap);
}

// ==========================================================================
// Traps, layer 6: the wearer's nearest gadget fires at a trap's enemy, recorded by the row and fired at depth nought.
// Ruled 2026-10-22 (J1 to J10), every gadget since 2026-12-21. The header carries the rulings.
// ==========================================================================

const TCHAR* UCataclysmAbilitySystemComponent::GadgetFiresAtTrapEnemyAction = TEXT("gadget_fires_at_trap_enemy");

bool UCataclysmAbilitySystemComponent::QueueGadgetShotAtTrapEnemy(const FCataclysmPoolAction& Action,
																  const AActor* EventTarget)
{
	// AT THE ENEMY THAT SET THE TRAP OFF, LIVING (J3), FROM THE TRAP WHOSE EVENT THIS IS, WHICH STANDS WHILE IT IS RAISED.
	AActor* Wearer = GetAvatarActor();
	const AActor* TrapThatTriggered = SkillTrapRaisingItsTrigger.Get();
	if (!Wearer || !TrapThatTriggered || !IsValid(EventTarget) || UCataclysmSkillEffects::IsDead(EventTarget))
	{
		return false;
	}

	// THE NEAREST GADGET TO THAT TRAP WHOSE SHOT REACHES THE ENEMY (2026-12-23), within the row's metres of the trap or at
	// any distance from it for nought (J1, J5).
	ACataclysmMinion* Gadget = ACataclysmMinion::GadgetThatCanFireNearestTo(
		Wearer, TrapThatTriggered->GetActorLocation(), Action.EventValue * 100.0f, EventTarget);
	if (!Gadget)
	{
		return false;
	}

	// THE ROW'S PER CENT AS A MULTIPLIER OF THE WHOLE SHOT (J6): 100 is its normal blow, 300 three times it.
	FQueuedGadgetShotAtTrapEnemy& Queued = QueuedGadgetShotsAtTrapEnemies.AddDefaulted_GetRef();
	Queued.Gadget = Gadget;
	Queued.Enemy = const_cast<AActor*>(EventTarget);
	Queued.DamageMultiplier = FMath::Max(0.0f, Action.Percent) / 100.0f;
	return true;
}

void UCataclysmAbilitySystemComponent::DrainQueuedGadgetShotsAtTrapEnemies()
{
	// ONLY THE OUTERMOST CALL, AT DEPTH NOUGHT: a drain reached from inside a shot (its blows' events) returns at once, and
	// the loop below takes up whatever those events recorded, at the end.
	// AND NOT WHILE AN ABILITY OF THIS CHARACTER IS ACTIVATING (traps layer 6b, #2471): the engine locks the ability list
	// then (`ABILITYLIST_SCOPE_LOCK` in `UAbilitySystemComponent::InternalTryActivateAbility`), a grant made under that
	// lock is only deferred, and `UCataclysmTriggeredSkill::Trigger` refuses a deferred grant, so a shot fired from a
	// blow's event inside another trap's cast would be taken off the queue and lost. It waits instead, and the end of the
	// event that recorded it, which is raised outside any activation, fires it.
	if (PoolActionDepth > 0 || bDrainingQueuedGadgetShotsAtTrapEnemies || AbilityScopeLockCount > 0)
	{
		return;
	}
	TGuardValue<bool> Draining(bDrainingQueuedGadgetShotsAtTrapEnemies, true);
	while (!QueuedGadgetShotsAtTrapEnemies.IsEmpty())
	{
		// THE WEARER GONE: what waited is dropped, as a queued death is.
		if (!GetAvatarActor())
		{
			QueuedGadgetShotsAtTrapEnemies.Reset();
			return;
		}
		const FQueuedGadgetShotAtTrapEnemy Next = QueuedGadgetShotsAtTrapEnemies[0];
		QueuedGadgetShotsAtTrapEnemies.RemoveAt(0);

		// A GADGET GONE SINCE IT WAS CHOSEN FIRES NOTHING, and no other is chosen in its place; an enemy gone or dead takes
		// no shot (J3). AT DEPTH NOUGHT, so every event of its blows is answered (J2).
		ACataclysmMinion* Shooter = Cast<ACataclysmMinion>(Next.Gadget.Get());
		if (!IsValid(Shooter) || Shooter->IsActorBeingDestroyed())
		{
			continue;
		}
		// A MACHINE, a gadget or a trap, ANSWERS WITH ITS OWN BLOW AT THE ENEMY, at the row's share of it: Counterfire's
		// answer (V4b, ruled 2026-11-25, Q8) and Cat's Cradle's at the whole of it, and every other shot queued here since
		// 2026-12-21. A skill gadget fires its shot, as every shot here did before.
		// A SCRAP TRAP ANSWERS WITH ITS ONE SHOT AND IS USED UP (V5b1): "a trap goes off".
		if (Shooter->IsScrapTrap())
		{
			Shooter->FireScrapTrapAt(Next.Enemy.Get());
			continue;
		}
		if (!Shooter->IsSkillGadget())
		{
			Shooter->AnswerWithItsOwnBlow(Next.Enemy.Get(), Next.DamageMultiplier);
			continue;
		}
		Shooter->FireSkillGadgetAtTrapEnemy(Next.Enemy.Get(), Next.DamageMultiplier);
	}
}

// ==========================================================================
// #2472: a player's death inside one of its own ability activations. Ruled 2026-10-22; the header carries the ruling.
// ==========================================================================

bool UCataclysmAbilitySystemComponent::AbilityListIsLocked() const
{
	return AbilityScopeLockCount > 0;
}

bool UCataclysmAbilitySystemComponent::KeepGadgetDeathCastsWhileLocked()
{
	if (!AbilityListIsLocked())
	{
		return false;
	}
	bGadgetDeathCastsWaiting = true;
	return true;
}

void UCataclysmAbilitySystemComponent::DrainWaitingGadgetDeathCasts()
{
	if (!bGadgetDeathCastsWaiting || AbilityListIsLocked())
	{
		return;
	}
	// ONCE: cleared before anything fires, so a cast made below cannot fire the kept casts again.
	bGadgetDeathCastsWaiting = false;
	AActor* Self = GetAvatarActor();
	if (!Self)
	{
		return;
	}
	// AT DEPTH ONE, as the death's row action fires them when the list is free (#15): each cast's blows raise their events
	// on the wearer, and those are dropped, exactly as they are there.
	TGuardValue<int32> Depth(PoolActionDepth, 1);
	ACataclysmMinion::FireEveryGadgetAtTheDeathOf(Self);
}

bool UCataclysmAbilitySystemComponent::KeepGadgetVolleyWhileLocked(ACataclysmMinion* Gadget)
{
	if (!AbilityListIsLocked())
	{
		return false;
	}
	GadgetVolleysWaiting.Add(Gadget);
	return true;
}

void UCataclysmAbilitySystemComponent::DrainWaitingGadgetVolleys()
{
	if (GadgetVolleysWaiting.IsEmpty() || PoolActionDepth > 0 || AbilityListIsLocked())
	{
		return;
	}
	// TAKEN OUT WHOLE BEFORE ANY FIRES: each cast below is an activation of its own, whose end comes back here.
	const TArray<TWeakObjectPtr<ACataclysmMinion>> Waiting = MoveTemp(GadgetVolleysWaiting);
	GadgetVolleysWaiting.Reset();
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Waiting)
	{
		ACataclysmMinion* Gadget = Each.Get();
		if (IsValid(Gadget) && !Gadget->IsActorBeingDestroyed() && !UCataclysmSkillEffects::IsDead(Gadget)
			&& !UCataclysmSkillEffects::CannotAct(Gadget))
		{
			Gadget->FireVolley();
		}
	}
}

void UCataclysmAbilitySystemComponent::ActOnWhatWaitedForTheAbilityList()
{
	// ONLY ONCE THE ACTIVATION THAT LOCKED THE LIST HAS ENDED, and not inside an event: one inside an event leaves its
	// own drains to that event's end, as every drain does.
	if (PoolActionDepth > 0 || AbilityListIsLocked())
	{
		return;
	}
	// IN THE ORDER THE DEATH'S OWN EVENT ACTS WHEN THE LIST IS FREE: the death casts inside its row loop, then its two
	// `ON_SCOPE_EXIT`s, the queued deaths, the moved enemies and the set-off traps, and last the gadgets' shots.
	DrainWaitingGadgetDeathCasts();
	DrainQueuedAfflictedDeaths();
	DrainQueuedEnemiesMoved();
	DrainEnemiesEaten();
	DrainMealsDigested();
	DrainQueuedSkillTrapSetOffs();
	DrainQueuedGadgetShotsAtTrapEnemies();
	// AND THE VOLLEYS THE ACTIVATION CALLED FOR, Phalanx Stance's. 2026-12-21.
	DrainWaitingGadgetVolleys();
}
