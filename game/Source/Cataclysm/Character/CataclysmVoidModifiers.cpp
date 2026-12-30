// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmVoidModifiers.h"

#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmEventHorizon.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"

const TCHAR* FCataclysmVoidModifiers::VoidTwinRow = TEXT("Void_Void_Twin");
const TCHAR* FCataclysmVoidModifiers::VoidRiftRow = TEXT("Void_Void_Rift");
const TCHAR* FCataclysmVoidModifiers::NullificationFieldRow = TEXT("Void_Nullification_Field");
const TCHAR* FCataclysmVoidModifiers::CrawlingInsanityRow = TEXT("Void_Crawling_Insanity");
const TCHAR* FCataclysmVoidModifiers::EchoesOfTheVoidRow = TEXT("Void_Echoes_of_the_Void");
const TCHAR* FCataclysmVoidModifiers::AllConsumingRow = TEXT("Void_All_Consuming");
const TCHAR* FCataclysmVoidModifiers::CorruptedRow = TEXT("Void_Corrupted");
const TCHAR* FCataclysmVoidModifiers::EventHorizonRow = TEXT("Void_Event_Horizon");

const FName FCataclysmVoidModifiers::VoidType(TEXT("Void"));

/** What this file keeps to itself. NAMED RATHER THAN ANONYMOUS, because a unity build puts several files into one. */
namespace CataclysmVoidModifierParts
{
	using Modifiers = FCataclysmVoidModifiers;
	using Vital = UCataclysmVitalAttributeSet;

	/** The ring's colour where the table of element colours has no row for the Void: the Psyker's own ring's. */
	const TCHAR* const RingFallbackHex = TEXT("9B30FF");

	/** Whether this creature carries the row and may act on it: hostile by design, and nobody's thrall. */
	bool ActsOn(const ACataclysmEnemyCharacter* Creature, const TCHAR* Row)
	{
		return IsValid(Creature) && UCataclysmEnemyModifiers::Carries(Creature->ModifierRows, Row)
			&& !Creature->TakesNoHostileAction() && UCataclysmCommand::CommanderOf(Creature) == nullptr;
	}

	/** One of the creature's hits, before anybody's defences. */
	float AHitOf(const ACataclysmEnemyCharacter* Creature)
	{
		const UAbilitySystemComponent* Own = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Own
			? FMath::Max(0.0f, Own->GetNumericAttribute(UCataclysmCombatAttributeSet::GetAttackDamageAttribute()))
			: 0.0f;
	}

	/** The nearest player within reach that this creature would attack, or null. */
	AActor* PlayerInReachOf(const ACataclysmEnemyCharacter* Creature)
	{
		for (AActor* Found : UCataclysmTargeting::FindEnemiesInSphere(
				 Creature->GetWorld(), Creature, Creature->GetActorLocation(), Modifiers::ReachCm))
		{
			if (Cast<ACataclysmPlayerCharacter>(Found) != nullptr)
			{
				return Found;
			}
		}
		return nullptr;
	}

	/** Lays one of the two kinds of ground, dealing `HitsPerSecond` of the creature's hits, and remembers it. */
	bool LayGround(ACataclysmEnemyCharacter* Creature, ECataclysmVoidGround Kind, const FVector& Where, float RadiusCm,
				   float Seconds, float HitsPerSecond)
	{
		// A ZONE SWEEPS ONCE A SECOND, so what one sweep deals is what a second deals.
		ACataclysmGroundZone* Zone = ACataclysmGroundZone::Spawn(
			Creature, Where, RadiusCm, Seconds, AHitOf(Creature) * HitsPerSecond, Modifiers::VoidType);
		if (!Zone)
		{
			return false;
		}
		Zone->VoidGround = Kind;
		Zone->LieAs(Kind == ECataclysmVoidGround::Rift ? ECataclysmFloorKind::Rift : ECataclysmFloorKind::Slime);
		TArray<TWeakObjectPtr<ACataclysmGroundZone>>& Ground = Creature->VoidModifierState.Ground;
		Ground.RemoveAll([](const TWeakObjectPtr<ACataclysmGroundZone>& One) { return !One.IsValid(); });
		Ground.Add(Zone);
		return true;
	}

	/** Void Twin: the split a heavy blow asked for. Made here and not inside the blow that asked. */
	int32 StepTheSplit(ACataclysmEnemyCharacter* Creature)
	{
		FCataclysmVoidModifierState& State = Creature->VoidModifierState;
		if (!State.bSplitWaits)
		{
			return 0;
		}
		State.bSplitWaits = false;
		if (State.bHasSplit || !ActsOn(Creature, Modifiers::VoidTwinRow))
		{
			return 0;
		}
		// ONLY THE DUNGEON CAN PLACE A CREATURE. Where it cannot, nothing splits and nothing is spent.
		ACataclysmDungeonGameMode* Floor = ACataclysmDungeonGameMode::InWorld(Creature->GetWorld());
		ACataclysmEnemyCharacter* Half = Floor ? Floor->PlaceACommonBeside(*Creature) : nullptr;
		if (!Half)
		{
			return 0;
		}
		Modifiers::ShareHealthWithASecondHalf(*Creature, *Half);
		UE_LOG(LogCataclysm, Log, TEXT("Void Twin: %s split; each half has %.0f health."), *Creature->GetName(),
			   Half->GetAbilitySystemComponent()
				   ? Half->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute()) : 0.0f);
		return 1;
	}

	/** Void Rift: a circle at the player's feet, and a second later the rift where the circle was drawn. */
	int32 StepTheRift(ACataclysmEnemyCharacter* Creature, float StepSeconds)
	{
		FCataclysmVoidModifierState& State = Creature->VoidModifierState;
		if (State.RiftOpensInSeconds > 0.0f)
		{
			// THE CLOCK RUNS THROUGH THE WARNING, so a circle is drawn every six seconds.
			State.SecondsSinceRift += StepSeconds;
			State.RiftOpensInSeconds -= StepSeconds;
			if (State.RiftOpensInSeconds > KINDA_SMALL_NUMBER)
			{
				return 0;
			}
			State.RiftOpensInSeconds = 0.0f;
			if (ACataclysmTelegraphMarker* Marker = State.RiftMarker.Get())
			{
				Marker->Dismiss();
			}
			State.RiftMarker.Reset();
			return LayGround(Creature, ECataclysmVoidGround::Rift, State.RiftAt, Modifiers::RiftRadiusCm,
							 Modifiers::RiftSeconds, Modifiers::RiftHitsPerSecond) ? 1 : 0;
		}
		if (!ActsOn(Creature, Modifiers::VoidRiftRow))
		{
			return 0;
		}
		State.SecondsSinceRift += StepSeconds;
		if (State.SecondsSinceRift < Modifiers::RiftIntervalSeconds)
		{
			return 0;
		}
		const AActor* Player = PlayerInReachOf(Creature);
		if (!Player)
		{
			return 0;
		}
		State.SecondsSinceRift = 0.0f;
		State.RiftAt = ACataclysmEnemyController::FloorUnder(Creature, Player->GetActorLocation());
		State.RiftOpensInSeconds = Modifiers::RiftWarningSeconds;
		State.RiftMarker = ACataclysmTelegraphMarker::ShowCircle(Creature, State.RiftAt, Modifiers::RiftRadiusCm,
																 Modifiers::RiftWarningSeconds);
		return 1;
	}

	/** Corrupted: a patch where it stands, while a player is near. */
	int32 StepTheCorruption(ACataclysmEnemyCharacter* Creature, float StepSeconds)
	{
		if (!ActsOn(Creature, Modifiers::CorruptedRow))
		{
			return 0;
		}
		FCataclysmVoidModifierState& State = Creature->VoidModifierState;
		State.SecondsSinceCorruptedPatch += StepSeconds;
		if (State.SecondsSinceCorruptedPatch < Modifiers::CorruptedIntervalSeconds || !PlayerInReachOf(Creature))
		{
			return 0;
		}
		State.SecondsSinceCorruptedPatch = 0.0f;
		return LayGround(Creature, ECataclysmVoidGround::Corrupted,
						 ACataclysmEnemyController::FloorUnder(Creature, Creature->GetActorLocation()),
						 Modifiers::CorruptedRadiusCm, Modifiers::CorruptedSeconds,
						 Modifiers::CorruptedHitsPerSecond) ? 1 : 0;
	}

	void TakeTheFieldDown(FCataclysmVoidModifierState& State)
	{
		State.bFieldStands = false;
		if (ACataclysmTelegraphMarker* Ring = State.FieldRing.Get())
		{
			Ring->Dismiss();
		}
		State.FieldRing.Reset();
	}

	/** Nullification Field: its turn, and the ring that follows the creature while it stands. */
	int32 StepTheField(ACataclysmEnemyCharacter* Creature, float StepSeconds)
	{
		FCataclysmVoidModifierState& State = Creature->VoidModifierState;
		if (!ActsOn(Creature, Modifiers::NullificationFieldRow))
		{
			return 0;
		}
		State.FieldClockSeconds += StepSeconds;
		const bool bStands = Modifiers::FieldStandsAt(State.FieldClockSeconds);
		const bool bChanged = bStands != State.bFieldStands;
		if (!bStands)
		{
			TakeTheFieldDown(State);
			return bChanged ? 1 : 0;
		}
		State.bFieldStands = true;
		// DRAWN AGAIN IF SOMETHING TOOK IT AWAY, so a field that locks skills is never one that cannot be seen.
		if (!State.FieldRing.IsValid())
		{
			FLinearColor Primary;
			FLinearColor Secondary;
			const FString Hex = UCataclysmElementVisuals::ColoursFor(Modifiers::VoidType, Primary, Secondary)
				? Primary.ToFColor(/*bSRGB=*/true).ToHex() : FString(RingFallbackHex);
			State.FieldRing = ACataclysmTelegraphMarker::ShowAuraRing(
				Creature, ACataclysmEnemyController::FloorUnder(Creature, Creature->GetActorLocation()),
				Modifiers::FieldRadiusCm, *Hex);
			// CARRIED BY THE CREATURE, so the ring moves every frame and not once a quarter second.
			if (ACataclysmTelegraphMarker* Ring = State.FieldRing.Get())
			{
				Ring->AttachToActor(Creature, FAttachmentTransformRules::KeepWorldTransform);
			}
		}
		return bChanged ? 1 : 0;
	}

	/** Echoes of the Void: every echo on its way to `Dealer` counted down, and each creature's due ones paid as one blow. */
	int32 StepTheEchoes(ACataclysmCharacterBase* Dealer, float StepSeconds)
	{
		TArray<FCataclysmVoidEcho>& Echoes = Dealer->VoidEffectsOnIt.Echoes;
		if (Echoes.IsEmpty())
		{
			return 0;
		}
		TMap<ACataclysmEnemyCharacter*, float> Due;
		for (int32 Index = Echoes.Num() - 1; Index >= 0; --Index)
		{
			FCataclysmVoidEcho& Echo = Echoes[Index];
			ACataclysmEnemyCharacter* From = Echo.From.Get();
			// LOST WITH ITS CREATURE, dead or taken.
			if (!ActsOn(From, Modifiers::EchoesOfTheVoidRow) || UCataclysmSkillEffects::IsDead(From))
			{
				Echoes.RemoveAt(Index);
				continue;
			}
			Echo.SecondsLeft -= StepSeconds;
			if (Echo.SecondsLeft <= KINDA_SMALL_NUMBER)
			{
				Due.FindOrAdd(From) += Echo.Damage;
				Echoes.RemoveAt(Index);
			}
		}

		// PAID AFTER THE LIST IS READ: a blow may kill the dealer or set off what adds another echo to it.
		int32 Paid = 0;
		for (const TPair<ACataclysmEnemyCharacter*, float>& One : Due)
		{
			// DAMAGE GIVEN BACK, AND NOT AN ATTACK: it cannot be evaded, does not crit or leech, sets off none of the
			// creature's own on-hit modifiers, lays no ailment and is not answered. The dealer's defences reduce it.
			FCataclysmHitDelivery Delivery;
			Delivery.DamageType = Modifiers::VoidType;
			Delivery.BlowName = FName(TEXT("Echo of the Void"));
			Delivery.bCannotBeEvaded = true;
			Delivery.bCannotCriticallyStrike = true;
			Delivery.bCannotLeech = true;
			Delivery.bCarriesNoWeaponSubType = true;
			Delivery.bCarriesNoAilmentChance = true;
			Delivery.bAppliesNoOnHitModifiers = true;
			Delivery.bCannotBeRetaliatedAgainst = true;
			Delivery.bCannotKillThePlayer = true;
			if (!UCataclysmSkillEffects::IsDead(Dealer)
				&& UCataclysmSkillEffects::ApplyDirectDamage(One.Key, Dealer, One.Value, Delivery))
			{
				++Paid;
			}
		}
		return Paid;
	}

	/** Where a player stands: in a field, on corrupted ground, in a rift. */
	void SeeWhereThePlayerStands(ACataclysmPlayerCharacter* Player)
	{
		FCataclysmVoidEffectsOnACharacter& On = Player->VoidEffectsOnIt;
		On.bInANullificationField = false;
		On.bOnCorruptedGround = false;
		On.bInAVoidRift = false;
		UWorld* World = Player->GetWorld();
		const FVector Feet = Player->GetActorLocation();
		for (TActorIterator<ACataclysmEnemyCharacter> It(World); It; ++It)
		{
			if (It->VoidModifierState.bFieldStands
				&& FVector::Dist2D(It->GetActorLocation(), Feet) <= Modifiers::FieldRadiusCm)
			{
				On.bInANullificationField = true;
				break;
			}
		}
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->VoidGround != ECataclysmVoidGround::None && It->Covers(Feet))
			{
				bool& bIn = It->VoidGround == ECataclysmVoidGround::Rift ? On.bInAVoidRift : On.bOnCorruptedGround;
				bIn = true;
			}
		}
	}
}

bool FCataclysmVoidModifiers::FieldStandsAt(float ClockSeconds)
{
	return FMath::Fmod(FMath::Max(0.0f, ClockSeconds), FieldGoneSeconds + FieldStandsSeconds) >= FieldGoneSeconds;
}

int32 FCataclysmVoidModifiers::Step(AActor* Character, float StepSeconds)
{
	using namespace CataclysmVoidModifierParts;

	ACataclysmCharacterBase* Living = Cast<ACataclysmCharacterBase>(Character);
	if (!Living || !Living->GetWorld() || UCataclysmSkillEffects::IsDead(Living))
	{
		return 0;
	}

	int32 Acted = StepTheEchoes(Living, StepSeconds);
	if (ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(Living))
	{
		SeeWhereThePlayerStands(Player);
		return Acted;
	}

	ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Living);
	if (!Creature || Creature->ModifierRows.IsEmpty())
	{
		return Acted;
	}
	Acted += StepTheSplit(Creature);
	Acted += StepTheRift(Creature, StepSeconds);
	Acted += StepTheCorruption(Creature, StepSeconds);
	Acted += StepTheField(Creature, StepSeconds);
	return Acted;
}

void FCataclysmVoidModifiers::OnHit(AActor* Attacker, AActor* Target)
{
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Attacker);
	if (!Creature || !Target || UCataclysmSkillEffects::IsDead(Target))
	{
		return;
	}

	// MADNESS BY ITS ONE ROUTE, which asks and opens the window stun and fear share, so it cannot be kept up for ever.
	if (CataclysmVoidModifierParts::ActsOn(Creature, CrawlingInsanityRow))
	{
		UCataclysmSkillEffects::ApplyNamedEffect(Attacker, Target, UCataclysmTeams::MadnessTag(),
												 CrawlingInsanitySeconds);
	}

	// VOID SPLINTER BY ITS OWN ROW, whose share and seconds are the status table's.
	if (CataclysmVoidModifierParts::ActsOn(Creature, AllConsumingRow))
	{
		if (const FCataclysmAilmentKind* Splinter = UCataclysmAilments::KindNamed(TEXT("Void Splinter")))
		{
			UCataclysmAilments::Apply(Attacker, Target, *Splinter, AllConsumingStacks);
		}
	}
}

void FCataclysmVoidModifiers::OnHealthLost(AActor* Struck, AActor* Striker, float HealthLost, bool bAHit)
{
	using namespace CataclysmVoidModifierParts;

	ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Struck);
	if (!Creature || HealthLost <= 0.0f)
	{
		return;
	}

	// NOTED HERE AND MADE ON ITS NEXT STEP: this runs inside the creature's own damage.
	if (bAHit && ActsOn(Creature, VoidTwinRow) && !Creature->VoidModifierState.bHasSplit)
	{
		const UAbilitySystemComponent* Own = Creature->GetAbilitySystemComponent();
		const float Most = Own ? Own->GetNumericAttribute(Vital::GetMaxHealthAttribute()) : 0.0f;
		if (Most > 0.0f && HealthLost > Most * SplitAtShareOfMaxHealth)
		{
			Creature->VoidModifierState.bSplitWaits = true;
		}
	}

	// THE BODY THAT DEALT IT: a player's ability system is owned by its player state and stands in its character.
	const UAbilitySystemComponent* DealersOwn = UCataclysmTargeting::AbilitySystemOf(Striker);
	ACataclysmCharacterBase* Dealer = Cast<ACataclysmCharacterBase>(DealersOwn ? DealersOwn->GetAvatarActor() : nullptr);
	if (!Dealer || Dealer == Creature || !ActsOn(Creature, EchoesOfTheVoidRow) || UCataclysmSkillEffects::IsDead(Dealer)
		|| !UCataclysmTargeting::IsHostileTo(Dealer, Creature))
	{
		return;
	}
	// WHAT IS LOST BEFORE THE NEXT STEP COMES BACK TOGETHER, so many small ticks do not make a long list.
	TArray<FCataclysmVoidEcho>& Echoes = Dealer->VoidEffectsOnIt.Echoes;
	FCataclysmVoidEcho* Now = Echoes.FindByPredicate([Creature](const FCataclysmVoidEcho& One)
	{
		return One.From.Get() == Creature && One.SecondsLeft >= EchoDelaySeconds;
	});
	if (!Now)
	{
		Now = &Echoes.AddDefaulted_GetRef();
		Now->From = Creature;
		Now->SecondsLeft = EchoDelaySeconds;
	}
	Now->Damage += HealthLost * EchoShareOfHealthLost;
}

void FCataclysmVoidModifiers::LetGoOfWhatItPutDown(ACataclysmEnemyCharacter* Creature)
{
	if (!Creature)
	{
		return;
	}
	for (const TWeakObjectPtr<ACataclysmGroundZone>& One : Creature->VoidModifierState.Ground)
	{
		if (ACataclysmGroundZone* Zone = One.Get())
		{
			Zone->BelongToTheFloor();
		}
	}
	// NO LONGER ITS OWN, so the end below leaves it where it lies.
	Creature->VoidModifierState.Ground.Reset();
	EndWhatItPutDown(Creature);
}

void FCataclysmVoidModifiers::EndWhatItPutDown(ACataclysmEnemyCharacter* Creature)
{
	if (!Creature)
	{
		return;
	}
	FCataclysmVoidModifierState& State = Creature->VoidModifierState;
	State.bSplitWaits = false;
	State.RiftOpensInSeconds = 0.0f;
	if (ACataclysmTelegraphMarker* Marker = State.RiftMarker.Get())
	{
		Marker->Dismiss();
	}
	State.RiftMarker.Reset();
	CataclysmVoidModifierParts::TakeTheFieldDown(State);
	for (const TWeakObjectPtr<ACataclysmGroundZone>& One : State.Ground)
	{
		if (ACataclysmGroundZone* Zone = One.Get())
		{
			Zone->Destroy();
		}
	}
	State.Ground.Reset();
}

void FCataclysmVoidModifiers::OnDeath(ACataclysmEnemyCharacter* Fallen)
{
	if (!Fallen)
	{
		return;
	}
	LetGoOfWhatItPutDown(Fallen);
	if (CataclysmVoidModifierParts::ActsOn(Fallen, EventHorizonRow))
	{
		ACataclysmEventHorizon::Open(
			Fallen->GetWorld(), ACataclysmEnemyController::FloorUnder(Fallen, Fallen->GetActorLocation()));
	}
}

ECataclysmVoidLock FCataclysmVoidModifiers::LockOn(const AActor* Who)
{
	const ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(Who);
	if (!IsValid(Player) || UCataclysmSkillEffects::IsDead(Player))
	{
		return ECataclysmVoidLock::None;
	}
	if (Player->VoidEffectsOnIt.bInANullificationField)
	{
		return ECataclysmVoidLock::NullificationField;
	}
	if (Player->VoidEffectsOnIt.bOnCorruptedGround)
	{
		return ECataclysmVoidLock::CorruptedGround;
	}
	// MADNESS ON A PLAYER HAS ONE MEANING, WHATEVER LAID IT: their minions turn on them, or, with none, only the basic
	// attack is left. The owner's rule for Insanity Bursts, 2026-09-26, is that madness with no minion must do something.
	return UCataclysmTeams::IsMaddened(Player) && !HasALivingMinion(Player)
		? ECataclysmVoidLock::Madness : ECataclysmVoidLock::None;
}

bool FCataclysmVoidModifiers::HasALivingMinion(const AActor* Player)
{
	UWorld* World = Player ? Player->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	// THE SUMMONER, NOT THE OWNER CHAIN. A minion is possessed by its AI controller as it spawns, and the engine's
	// `APawn::PossessedBy` makes that controller its owner, so no minion's owner chain reaches the player.
	for (TActorIterator<ACataclysmMinion> It(World); It; ++It)
	{
		if (IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) && It->Summoner == Player)
		{
			return true;
		}
	}
	return false;
}

void FCataclysmVoidModifiers::ShareHealthWithASecondHalf(ACataclysmEnemyCharacter& Original,
														 ACataclysmEnemyCharacter& Half)
{
	using Vital = UCataclysmVitalAttributeSet;

	// PAYS NOTHING, by the mark a save keeps: the creature it came from pays.
	Half.bRisenFromTheDead = true;
	// AND COUNTS AMONG THE MOST ALIVE of a Hollow's waves as the one it came from does.
	Half.bFromAHollowsWave = Original.bFromAHollowsWave;
	Half.VoidModifierState.bIsASplitHalf = true;
	Half.VoidModifierState.bHasSplit = true;
	Original.VoidModifierState.bHasSplit = true;

	UAbilitySystemComponent* Its = Original.GetAbilitySystemComponent();
	UAbilitySystemComponent* Second = Half.GetAbilitySystemComponent();
	if (!Its || !Second)
	{
		return;
	}
	const float Each = Its->GetNumericAttribute(Vital::GetHealthAttribute()) * SplitHalfShare;
	// A COMMON'S MAXIMUM MAY BE BELOW HALF OF WHAT AN ELITE HAD LEFT, so it is raised to hold it.
	const float Most = Second->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	if (Each > Most)
	{
		Half.VoidModifierState.AddedMaxHealth = Each - Most;
		Half.ApplyStartingAttributes(TEXT("the second half of a creature that split"));
	}
	Second->SetNumericAttributeBase(Vital::GetHealthAttribute(), Each);
	Its->SetNumericAttributeBase(Vital::GetHealthAttribute(), Each);
}
