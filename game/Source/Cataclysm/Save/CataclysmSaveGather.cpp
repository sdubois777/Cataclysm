// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmSaveGather.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmBoneGiants.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "EngineUtils.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Player/CataclysmPlayerState.h"

void FCataclysmSaveGather::VitalsOf(const AActor& Actor, float& OutHealth,
									float& OutMana, float& OutEnergyShield)
{
	OutHealth = 0.0f;
	OutMana = 0.0f;
	OutEnergyShield = 0.0f;

	// THROUGH THE TARGETING HELPER RATHER THAN A CAST, because a player
	// character's ability system belongs to its player state and not to the
	// pawn. `ACataclysmPlayerCharacter::InitAbilityActorInfo` puts it there
	// deliberately, so that it survives death, and a cast to
	// IAbilitySystemInterface on the pawn is what already answers that.
	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(&Actor);
	if (!AbilitySystem)
	{
		return;
	}

	OutHealth = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	OutMana = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetManaAttribute());
	OutEnergyShield = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
}

void FCataclysmSaveGather::MaximumsOf(const AActor& Actor, float& OutMaxHealth,
									  float& OutMaxEnergyShield)
{
	OutMaxHealth = 0.0f;
	OutMaxEnergyShield = 0.0f;

	const UAbilitySystemComponent* AbilitySystem =
		UCataclysmTargeting::AbilitySystemOf(&Actor);
	if (!AbilitySystem)
	{
		return;
	}

	OutMaxHealth = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	OutMaxEnergyShield = AbilitySystem->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
}

FCataclysmSavedCreature FCataclysmSaveGather::CreatureFrom(
	const ACataclysmEnemyCharacter& Creature)
{
	FCataclysmSavedCreature Saved;

	Saved.ArchetypeRow = Creature.ArchetypeRow;
	Saved.RarityStep = Creature.RarityStep;
	Saved.ModifierRows = Creature.ModifierRows;
	Saved.bRisenFromTheDead = Creature.bRisenFromTheDead;
	Saved.bHasSplit = Creature.VoidModifierState.bHasSplit;
	Saved.bIsASplitHalf = Creature.VoidModifierState.bIsASplitHalf;
	Saved.SplitHalfHealthAdded = Creature.VoidModifierState.AddedMaxHealth;
	Saved.AttackDamage = Creature.GetStartingAttackDamage();
	Saved.StartingHealth = Creature.GetStartingMaxHealth();
	Saved.Armour = Creature.GetStartingArmour();
	Saved.PlacedDamageMultiplier = Creature.GetPlacedDamageMultiplier();
	Saved.SightRadiusMultiplier = Creature.SightRadiusMultiplier;
	Saved.FloorRealityRow = Creature.FloorRealityRow;
	Saved.LowestHealthNotedForFeedingDark = Creature.LowestHealthNotedForFeedingDark;
	Saved.WhichBody = Creature.WhichBody;
	// WHERE IT STANDS, which is where it is unless it is part-way into a movement a load does not resume (slice 3c).
	Saved.Location = Creature.LocationToSave();

	// YAW ALONE. A creature does not pitch or roll, and the record says so.
	Saved.Yaw = Creature.GetActorRotation().Yaw;

	float Mana = 0.0f;
	VitalsOf(Creature, Saved.Health, Mana, Saved.EnergyShield);
	MaximumsOf(Creature, Saved.MaxHealth, Saved.MaxEnergyShield);

	return Saved;
}

namespace CataclysmSaveGatherMinion
{
	TArray<FName> TagNamesOf(const FGameplayTagContainer& Tags)
	{
		TArray<FName> Names;
		for (const FGameplayTag& Tag : Tags)
		{
			Names.Add(Tag.GetTagName());
		}
		return Names;
	}

	TArray<FName> TagNamesOf(const TArray<FGameplayTag>& Tags)
	{
		TArray<FName> Names;
		for (const FGameplayTag& Tag : Tags)
		{
			Names.Add(Tag.GetTagName());
		}
		return Names;
	}
}

bool FCataclysmSaveGather::IsAMinionTheSaveKeeps(const ACataclysmMinion& Minion)
{
	if (!IsValid(&Minion) || Minion.IsActorBeingDestroyed() || UCataclysmSkillEffects::IsDead(&Minion)
		|| !Cast<ACataclysmPlayerCharacter>(UCataclysmCommand::CommanderOf(&Minion)))
	{
		return false;
	}
	return !Minion.bIsScrapTrap && !Minion.bIsWarhound && !Minion.bIsTyrantsMinion
		&& !UCataclysmBoneGiants::IsAGiant(&Minion);
}

FCataclysmSavedMinion FCataclysmSaveGather::MinionFrom(const ACataclysmMinion& Minion)
{
	using namespace CataclysmSaveGatherMinion;
	FCataclysmSavedMinion Saved;
	const UWorld* World = Minion.GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

	Saved.TypeName = Minion.TypeName;
	Saved.TypeTags = TagNamesOf(Minion.TypeTags);
	Saved.SpawnOrder = Minion.SpawnOrder;
	Saved.BodyNumber = Minion.BodyNumber;
	Saved.Location = Minion.GetActorLocation();
	Saved.Rotation = Minion.GetActorRotation();
	Saved.Scale = Minion.GetActorScale3D();

	float Mana = 0.0f;
	VitalsOf(Minion, Saved.Health, Mana, Saved.EnergyShield);
	MaximumsOf(Minion, Saved.MaxHealth, Saved.MaxEnergyShield);
	Saved.bBurnsWhatItHits = Minion.bBurnsWhatItHits;
	Saved.OwnDamagePerHit = Minion.OwnDamagePerHit;

	Saved.ReservedFervour = Minion.ReservedFervour;
	Saved.ExtraReservedFervour = Minion.ExtraReservedFervour;

	// THE LIFE LEFT, NOT THE LIFE GIVEN: the engine's life span answers the seconds remaining, and nought for one that
	// never expires. Carried as it is, so a load neither shortens nor renews it.
	Saved.LifeSecondsLeft = Minion.GetLifeSpan();
	Saved.GrantedLifetimeSeconds = Minion.GrantedLifetimeSeconds;
	Saved.TimesLifetimeRenewed = Minion.TimesLifetimeRenewed;

	Saved.SummoningSkillRow = Minion.SummoningSkillRow;
	Saved.LevelFactorOnCreatures = Minion.LevelFactorOnCreatures;

	Saved.SkillGadgetSlot = Minion.SkillGadgetSlot;
	if (Minion.SkillGadgetSlot != ECataclysmAbilitySlot::None)
	{
		Saved.SkillGadgetSecondsStanding = FMath::Max(0.0f, Now - Minion.SkillGadgetPlacedAtSeconds);
	}
	Saved.SkillTrapSlot = Minion.SkillTrapSlot;
	Saved.bSkillTrapArmed = Minion.bSkillTrapArmed;
	Saved.SkillTrapSecondsToArm =
		Minion.bSkillTrapArmed ? 0.0f : FMath::Max(0.0f, Minion.SkillTrapArmsAtAgeSeconds - Minion.GetGameTimeSinceCreation());
	Saved.SkillTrapTriggersMade = Minion.SkillTrapTriggersMade;
	Saved.bReinforcedHousingHeld = Minion.bReinforcedHousingHeld;
	Saved.bSkillTrapUnreserved = Minion.bSkillTrapUnreserved;
	Saved.MadeRoomMorePercent = Minion.MadeRoomMorePercent;
	Saved.bIsATrapCopy = Minion.bIsATrapCopy;
	if (Minion.IsWorn())
	{
		Saved.SkillTrapWornRearmSeconds = Minion.WornRearmSeconds;
		Saved.SkillTrapWornHeightCm = Minion.WornHeightAboveWearerCm;
	}
	Saved.bSkillTrapCastsItsOwnRow = Minion.bSkillTrapCastsItsOwnRow;
	if (Minion.bSkillTrapCastsItsOwnRow)
	{
		Saved.SkillTrapOwnRow = Minion.SkillTrapOwnRow.RowName;
		Saved.bSkillTrapOwnRowIsALeftTrap = Minion.bSkillTrapOwnRowIsALeftTrap;
		Saved.bSkillTrapStaysForEach = Minion.bSkillTrapStaysForEach;
	}

	for (const ACataclysmMinion::FBoltedAttack& Attack : Minion.BoltedAttacks)
	{
		Saved.BoltedAttackSlots.Add(Attack.Slot);
		Saved.BoltedAttackFigures.Add(Attack.BlowFigure);
		Saved.BoltedAttackPins.Add(Attack.PinSeconds);
		Saved.BoltedAttackDamageOverTime.AddDefaulted_GetRef().Names = TagNamesOf(Attack.DamageOverTimeTags);
	}
	Saved.GadgetsBoltedIn = Minion.GadgetsBoltedIn;
	Saved.EmpoweredFervour = Minion.EmpoweredFervour;
	Saved.OverclockFervourDrained = Minion.OverclockFervourDrained;
	Saved.bJuryRigged = Minion.bJuryRigged;
	Saved.SpawnedMaxHealth = Minion.SpawnedMaxHealth;

	Saved.ExplosionRadiusCm = Minion.ExplosionRadiusCm;
	Saved.TauntRadiusCm = Minion.TauntRadiusCm;
	Saved.TauntEverySeconds = Minion.TauntEverySeconds;
	Saved.bWidensSummonersSiphon = Minion.bWidensSummonersSiphon;

	Saved.EffectTagsItsBlowsLay = TagNamesOf(Minion.EffectTagsItsBlowsLay);
	Saved.EffectSecondsItsBlowsLay = Minion.EffectSecondsItsBlowsLay;
	Saved.EffectMagnitudeItsBlowsLay = Minion.EffectMagnitudeItsBlowsLay;
	Saved.EffectDamageTypeItsBlowsLay = Minion.EffectDamageTypeItsBlowsLay;
	Saved.DamageOverTimeTagsItsBlowsLay = TagNamesOf(Minion.DamageOverTimeTagsItsBlowsLay);
	Saved.PinSecondsItsBlowsLay = Minion.PinSecondsItsBlowsLay;
	Saved.SkillTrapFacing = Minion.SkillTrapFacing;

	Saved.SecondsSinceRisen = Minion.RisenAtSeconds >= 0.0f ? FMath::Max(0.0f, Now - Minion.RisenAtSeconds) : -1.0f;

	if (const UCataclysmArmyMark* Mark = UCataclysmArmyMark::Of(&Minion))
	{
		Saved.bHasArmyMark = true;
		Saved.bRaisedFromTheDead = Mark->bRaisedFromTheDead;
		Saved.bHealthKeptLive = Mark->bHealthKeptLive;
		Saved.TypeHealth = Mark->TypeHealth;
		Saved.HealthFromRows = Mark->HealthFromRows;
		Saved.HealthShare = Mark->HealthShare;
		Saved.DamageShare = Mark->DamageShare;
		Saved.RaisedAtRarityStep = Mark->RaisedAtRarityStep;
		Saved.ReserveSharedBetween = Mark->ReserveSharedBetween;
	}
	return Saved;
}

FCataclysmSavedCharacterPlacement FCataclysmSaveGather::PlacementFrom(
	const ACataclysmPlayerCharacter& Character, const FGuid& CharacterId)
{
	FCataclysmSavedCharacterPlacement Placed;

	Placed.CharacterId = CharacterId;
	Placed.Location = Character.GetActorLocation();
	Placed.Yaw = Character.GetActorRotation().Yaw;

	VitalsOf(Character, Placed.Health, Placed.Mana, Placed.EnergyShield);

	// AND THE CLASS RESOURCE, Fervour for the Masochist. Issue #753, Group 2.
	if (const UAbilitySystemComponent* Resource = UCataclysmTargeting::AbilitySystemOf(&Character))
	{
		if (Resource->HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()))
		{
			Placed.ClassResource =
				Resource->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}
	}

	// AND THE POTIONS, every slot and the drinks taken. Issue #753, the dungeon step.
	if (const UCataclysmAbilitySystemComponent* Holder = Cast<UCataclysmAbilitySystemComponent>(
			UCataclysmTargeting::AbilitySystemOf(&Character)))
	{
		for (int32 Slot = 0; Slot < UCataclysmPotions::SlotCount; ++Slot)
		{
			Placed.PotionCharges.Add(Holder->GetPotionCharges(Slot));
		}
		Placed.PotionsDrunk = Holder->GetPotionsDrunk();
	}

	return Placed;
}

FCataclysmSavedGroundItem FCataclysmSaveGather::GroundItemFrom(
	const ACataclysmDroppedItem& Drop)
{
	FCataclysmSavedGroundItem Saved;

	Saved.Item = Drop.Item;
	Saved.Material = Drop.Material;
	Saved.MaterialQuantity = Drop.MaterialQuantity;
	Saved.Location = Drop.GetActorLocation();
	Saved.bDroppedByARaisedCreature = Drop.bDroppedByARaisedCreature;

	// AND A GOLD PILE'S AMOUNT, so a save made mid-floor keeps the piles not yet collected. Issue #2742.
	Saved.Gold = Drop.Gold;

	// AND A GEM DROP'S GEM, RARITY AND COUNT, so a save made mid-floor keeps the gems not yet collected. Issue #46,
	// slice G5.
	Saved.Gem = Drop.Gem;
	Saved.GemRarity = Drop.GemRarity;
	Saved.GemQuantity = Drop.GemQuantity;

	// THE NAME, THE COLOUR, THE RARITY AND THE TIER ARE NOT COPIED. All four are
	// worked out from the two fields above plus the game's data tables, so a
	// record holding them would be holding a second copy of something derived --
	// and an old file would carry the OLD name after an item was renamed in the
	// design workbook. `ACataclysmDroppedItem::DescribeItself` works them out
	// again on the way back in.
	return Saved;
}

ACataclysmPlayerCharacter* FCataclysmSaveGather::CharacterIn(const UWorld& World)
{
	// A const world is iterated through a non-const pointer because
	// TActorIterator takes one. Nothing here writes to the world.
	UWorld* Mutable = const_cast<UWorld*>(&World);
	for (TActorIterator<ACataclysmPlayerCharacter> It(Mutable); It; ++It)
	{
		if (IsValid(*It))
		{
			return *It;
		}
	}
	return nullptr;
}

FCataclysmSavedFloor FCataclysmSaveGather::FloorFrom(const UWorld& World,
													 FName Dungeon, int32 Floor,
													 const FGuid& SoloCharacterId)
{
	FCataclysmSavedFloor Saved;
	Saved.Dungeon = Dungeon;
	Saved.Floor = Floor;

	UWorld* Mutable = const_cast<UWorld*>(&World);
	const ACataclysmDungeonGameMode* DungeonMode = ACataclysmDungeonGameMode::InWorld(Mutable);

	// THE CREATURE EACH RECORD WAS MADE FROM, in the records' order, for the second pass below.
	TArray<const AActor*> Written;
	for (TActorIterator<ACataclysmEnemyCharacter> It(Mutable); It; ++It)
	{
		ACataclysmEnemyCharacter* Creature = *It;
		if (!IsValid(Creature))
		{
			continue;
		}

		// A CORPSE IS NOT A CREATURE THE PLAYER HAS TO FIGHT AGAIN. A creature
		// killed a moment ago is still an actor while its death clip runs, and
		// writing it into the record would put it back on its feet when the
		// floor was restored -- with the health it had when it died, which is
		// zero, so it would die again immediately. Either way the record would
		// be describing a fight that is over.
		if (UCataclysmSkillEffects::IsDead(Creature))
		{
			continue;
		}

		// NOR IS A CREATURE A FLOOR RULE MADE THAT THE LOAD MAKES AGAIN OR LEAVES OUT: a portal, which the rebuild
		// places where the floor's seed puts it; the Corrupted Stalker, which the floor's rule state raises again where it
		// stood (3d-4b); an echo, not brought back (QC of 3d-3). Written back it would be an ordinary creature of its
		// kind, with a brain, that could be hurt
		// and paid for. `Cataclysm.LoadCharacter` restores a floor since 2026-10-30 (#753); until then
		// this said no path in play did. Issues #1820 and #41.
		//
		// EXCEPT ONE A RULE RAISED IN PLAY AND KNOWS AGAIN, since Group 3d-3a (Q5 of 3d, ruled 2026-10-31): the rule's
		// state is saved now, so the creature is saved as a record with a tag naming the rule, and the load puts it back
		// into the rule's list. `RaisedByOf` answers a tag only for a creature in one of the lists it names; a creature
		// in none of them is skipped here as before.
		FName RaisedBy = NAME_None;
		int32 RaisedGroup = INDEX_NONE;
		if (Creature->bRaisedByARule && !(DungeonMode && DungeonMode->RaisedByOf(*Creature, RaisedBy, RaisedGroup)))
		{
			continue;
		}

		// NOR AN ILLUSION: Illusory Enemies places it as a floor creature that is not real, and the record has no
		// flag for that, so written back it was a real creature. A fault since #751, found by the sweep of
		// 2026-10-30 (#753, Group 2). It is not saved, as a rule-raised creature is not.
		if (Creature->IsAnIllusion())
		{
			continue;
		}

		// A CREATURE THE PLAYER COMMANDS IS SAVED WITH THAT ROLE, since #753's Group 2. Group 1 skipped it, because the
		// record then held no owner and no team and it came back hostile; now the record carries what the load needs
		// to re-link it. And what the walk's rules hold for this creature: Soul Harvest's souls, Nothing Is Forgotten's
		// boss. Ruled 2026-10-30.
		FCataclysmSavedCreature Record = CreatureFrom(*Creature);
		if (Cast<ACataclysmPlayerCharacter>(UCataclysmCommand::CommanderOf(Creature)))
		{
			Record.bCommandedByThePlayer = true;
			Record.bSecondSelf = Creature->bIsSecondSelf;
			Record.ReservedFervour = Creature->ReservedFervour;
			Record.CommanderHealthMultiplier = Creature->GetCommanderHealthMultiplier();
			// AND THE SKILL THAT TOOK IT, read once at the take (issue #2840).
			Record.TakenBySkillRow = Creature->TakenBySkillRow;
			Record.TakenLevelFactorOnCreatures = Creature->TakenLevelFactorOnCreatures;
		}
		if (DungeonMode)
		{
			DungeonMode->SoulHarvestHeldBy(Creature, Record.SoulHarvestSouls, Record.SoulHarvestHealthAdded);
			Record.bFedByNothingIsForgotten = DungeonMode->IsTheVoidsBoss(Creature);
			Record.SoulChainsGate = DungeonMode->SoulChainsGateBorneBy(Creature);
			DungeonMode->CreatureRolesInto(*Creature, Record);
			Record.RaisedBy = RaisedBy;
			Record.RaisedGroup = RaisedGroup;
		}
		Saved.Creatures.Add(Record);
		Written.Add(Creature);
	}

	// AND WHO FOLLOWS A THRALL: a creature on the player's side that the player does not command itself, as the Imps a
	// taken Gatekeeper calls are. AFTER EVERY CREATURE HAS ITS PLACE, because a follower may be met before the
	// one it follows. NOT ONE A RULE RAISED, which its rule puts back by its tag.
	const ACataclysmPlayerCharacter* Player = CharacterIn(World);
	for (int32 Index = 0; Player && Index < Written.Num(); ++Index)
	{
		FCataclysmSavedCreature& Record = Saved.Creatures[Index];
		if (!Record.bCommandedByThePlayer && Record.RaisedBy.IsNone()
			&& UCataclysmTeams::TeamOf(Written[Index]) == UCataclysmTeams::TeamOf(Player))
		{
			Record.bFollowsAThrall = true;
			Record.CommandersRecord = Written.IndexOfByKey(UCataclysmCommand::CommanderOf(Written[Index]));
		}
	}

	for (TActorIterator<ACataclysmDroppedItem> It(Mutable); It; ++It)
	{
		if (!IsValid(*It))
		{
			continue;
		}
		Saved.GroundItems.Add(GroundItemFrom(**It));
	}

	// AND THE MINIONS, GADGETS AND TRAPS THE PLAYER COMMANDS, oldest first. The owner's ruling of 2026-12-04, "Keep them
	// (Recommended)". A dead one is skipped for the reason a dead creature is.
	for (TActorIterator<ACataclysmMinion> It(Mutable); It; ++It)
	{
		if (*It && IsAMinionTheSaveKeeps(**It))
		{
			Saved.Minions.Add(MinionFrom(**It));
		}
	}
	Saved.Minions.Sort([](const FCataclysmSavedMinion& A, const FCataclysmSavedMinion& B)
	{
		return A.SpawnOrder < B.SpawnOrder;
	});

	// AND THE FLOOR OBJECTS THE PLAYER USED, with what else the floor's choices left. Issue #753, Group 3b.
	if (DungeonMode)
	{
		Saved.UsedObjects = DungeonMode->UsedFloorObjectsNow();
		Saved.Choices = DungeonMode->FloorChoicesNow();
		Saved.RuleState = DungeonMode->FloorRuleStateNow();
	}

	PlacementsFrom(World, SoloCharacterId, Saved.Characters);

	return Saved;
}

void FCataclysmSaveGather::PlacementsFrom(const UWorld& World, const FGuid& SoloCharacterId,
										  TArray<FCataclysmSavedCharacterPlacement>& OutPlacements)
{
	UWorld* Mutable = const_cast<UWorld*>(&World);
	for (TActorIterator<ACataclysmPlayerCharacter> It(Mutable); It; ++It)
	{
		ACataclysmPlayerCharacter* Character = *It;
		if (!IsValid(Character))
		{
			continue;
		}

		// A DEAD CHARACTER IS NOT GATHERED, for the reason `FloorFrom` skips a
		// dead creature. What happens to a run when its character dies is the death penalty, which
		// is issue #315's business and not this one's; a placement at zero
		// health would simply restore the moment of death over and over.
		if (UCataclysmSkillEffects::IsDead(Character))
		{
			continue;
		}

		OutPlacements.Add(PlacementFrom(*Character, SoloCharacterId));
	}
}

void FCataclysmSaveGather::CarriedSlotsFrom(
	const UCataclysmInventoryComponent& Inventory,
	TArray<FCataclysmCarriedSlot>& OutSlots)
{
	// THE WHOLE ARRAY INCLUDING THE EMPTY SLOTS, and that is deliberate. The
	// component holds exactly 48 and never resizes, so which slot an item is in
	// is part of what a player arranged. Copying only the filled ones would
	// shuffle everything up against the left edge on the next load.
	OutSlots = Inventory.GetSlots();
}

void FCataclysmSaveGather::CarriedStacksFrom(const UCataclysmInventoryComponent& Inventory,
											  TArray<FCataclysmCarriedSlot>& OutMaterials,
											  TArray<FCataclysmCarriedSlot>& OutGems)
{
	OutMaterials = Inventory.GetMaterialStacks();
	OutGems = Inventory.GetGemStacks();
}

void FCataclysmSaveGather::WornGearFrom(const UCataclysmEquipmentComponent& Equipment,
										TArray<FCataclysmWornItem>& OutWorn)
{
	// ONLY WHAT IS WORN, EACH WITH ITS SLOT'S NAME. An empty slot has nothing to
	// say, and the slot is carried by name so the file does not depend on the
	// enum's order. Issue #753.
	OutWorn.Reset();
	for (const ECataclysmGearSlot Slot : UCataclysmGearSlots::AllSlots())
	{
		if (const FCataclysmItem* Worn = Equipment.EquippedAt(Slot))
		{
			FCataclysmWornItem& Entry = OutWorn.AddDefaulted_GetRef();
			Entry.Slot = Slot;
			Entry.Item = *Worn;
		}
	}
}

bool FCataclysmSaveGather::RunClockFrom(const UCataclysmEmpireRun& Run,
									   UCataclysmRunSave& Record)
{
	// A RUN THAT HAS NOT BEGUN HAS NO CLOCK. `Begin` is what makes one, so a
	// freshly constructed run answers false and the record keeps whatever it
	// already held rather than being zeroed by a run that knows nothing.
	const UCataclysmDayClock* Clock = Run.Clock;
	if (Clock == nullptr)
	{
		return false;
	}

	Record.Day = Clock->Day;
	Record.PartialDay = Clock->PartialDay;
	Record.DaysOwed = Run.DaysOwed();

	return true;
}

bool FCataclysmSaveGather::SurgeScheduleFrom(const UCataclysmEmpireRun& Run,
											UCataclysmRunSave& Record)
{
	const UCataclysmSurgeScheduler* Surges = Run.Surges;
	if (Surges == nullptr)
	{
		return false;
	}

	Record.SurgeMode = Surges->Mode;
	Record.SurgeLethalityRung = Surges->LethalityRung;
	Record.SurgeIndex = Surges->SurgeIndex;
	Record.SurgesFired = Surges->SurgesFired;
	Record.NextSurgeDay = Surges->NextSurgeDay;

	// THE POSITION REACHED, NOT THE SEED THE RUN STARTED FROM. Saving the stream
	// itself would write only the starting seed, because that is the half of it
	// the engine marks as savable, and a restore would replay every surge
	// already generated. See `UCataclysmRunSave::RandomStreamSeed`.
	Record.RandomStreamSeed = Run.Stream.GetCurrentSeed();

	// AND WHAT A RESTORE NEEDS THAT NOTHING ABOVE HOLDS, issue #753: the day of
	// the last surge, which the empty-board and city-fall surges measure from,
	// and where the run's other two streams had got to, with the Corrupted
	// Stalker's seed. The three were made from the seed the run began with,
	// which is not kept, so none can be worked out again on a restore.
	Record.LastSurgeDay = Surges->LastSurgeDay;
	Record.CataclysmStreamSeed = Run.CataclysmStream.GetCurrentSeed();
	Record.ModifierStreamSeed = Run.ModifierStream.GetCurrentSeed();
	Record.CorruptedStalkerSeed = Run.CorruptedStalkerSeed;
	// AND THE MASK ON ITS DUNGEONS' WALK SEEDS, so a reloaded run's dungeons carve the floors they did. Issue #2749 (B10).
	Record.WalkSeedMask = Run.WalkSeedMask;

	return true;
}

bool FCataclysmSaveGather::ProgressFrom(const UCataclysmEmpireRun& Run,
										UCataclysmRunSave& Record)
{
	// A RUN THAT HAS NOT BEGUN HAS ACHIEVED NOTHING, and `Begin` is what makes
	// its clock, so the clock is the test `RunClockFrom` uses too.
	if (Run.Clock == nullptr)
	{
		return false;
	}

	Record.QuestObjectives = Run.QuestObjectives;
	Record.QuestObjectivesByCataclysm = Run.QuestObjectivesByCataclysm;
	Record.BasicDungeonsCleared = Run.BasicDungeonsCleared;
	Record.DungeonsCleared = Run.DungeonsCleared;
	Record.DungeonsDetonated = Run.DungeonsDetonated;
	Record.QuestHits = Run.QuestHits;
	Record.SurgesFromEmptyBoard = Run.SurgesFromEmptyBoard;
	// AND WHAT THE EMPIRE UPGRADE TREE'S EVENT RULES COUNT. Issue #2741 slice 3b, run record version 9.
	Record.ClearsSinceLastSurge = Run.ClearsSinceLastSurge;
	Record.CitiesReclaimed = Run.CitiesReclaimed;
	Record.ReclaimedCityIds = Run.ReclaimedCityIds;
	Record.bSanctuaryLastStandSpent = Run.bSanctuaryLastStandSpent;
	// AND SCOUT PARTIES' AND BRIBERY'S, run record version 15. Issue #2741 slice 9.
	Record.BonusDungeonsCleared = Run.BonusDungeonsCleared;
	Record.bBribedThisSurge = Run.bBribedThisSurge;
	// AND WHETHER THE CLEANSE HAS BEEN BOUGHT, run record version 16. Issue #2838.
	Record.bCleanseBoughtThisRun = Run.bCleanseBoughtThisRun;
	// AND RELENTLESS PURSUIT'S CLEARS IN A ROW, run record version 11. Issue #2741 slice 5b.
	Record.ClearsSinceLastDeath = Run.ClearsSinceLastDeath;
	Record.bPopulationFellBelowHalf = Run.bPopulationFellBelowHalf;
	Record.NextDungeonId = Run.NextDungeonId;
	Record.LastHitDay = Run.LastHitDay;
	Record.LastHitCityId = Run.LastHitCityId;
	Record.bLastHitWasAQuestTimer = Run.bLastHitWasAQuestTimer;
	Record.LastMoveDay = Run.LastMoveDay;
	Record.LastMoveFromCityId = Run.LastMoveFromCityId;
	Record.LastMoveToCityId = Run.LastMoveToCityId;
	// WHAT THE LAST DEATH COST, since run record version 3 (issue #41, 2026-11-02).
	Record.LastDeathDay = Run.LastDeathDay;
	Record.LastDeathDungeonName = Run.LastDeathDungeonName;
	Record.LastDeathWalkDays = Run.LastDeathWalkDays;
	Record.LastDeathDaysCost = Run.LastDeathDaysCost;
	Record.LastDeathFallenCityIds = Run.LastDeathFallenCityIds;
	Record.LastDeathCityTook = Run.LastDeathCityTook;
	// THE CATACLYSM BOSS DUNGEON, since run record version 4 (issue #1324 slice 6b, 2026-11-02). Its depth is worked out
	// from the floors it rolled and `BasicDungeonsCleared` above, so it is not written twice.
	Record.bCataclysmDungeonOpened = Run.bCataclysmDungeonOpened;
	Record.CataclysmDungeonOpenedDay = Run.CataclysmDungeonOpenedDay;
	Record.CataclysmDungeonBaseFloors = Run.CataclysmDungeonBaseFloors;
	// AND ITS CONTRIBUTIONS, issue #3037 slice S2. The arenas travel on the boss dungeon itself, in `Dungeons`.
	Record.CataclysmContributions = Run.CataclysmContributions;
	Record.ContributionsTakenByQuests = Run.ContributionsTakenByQuests;
	Record.ContributionsOwedToQuests = Run.ContributionsOwedToQuests;
	// THE WIN OF THE RUN BEFORE THIS ONE, since run record version 5 (issue #1324 slice 6e, 2026-11-03), for the line
	// the new run's map shows.
	Record.LastRunWonDay = Run.LastRunWonDay;
	Record.LastRunWonTier = Run.LastRunWonTier;
	Record.LastRunWonCataclysm = Run.LastRunWonCataclysm;
	Record.LastRunWonPassivePoints = Run.LastRunWonPassivePoints;
	// THE LOSS OF THE RUN BEFORE THIS ONE, issue #3034 (no version raised), for the same reason.
	Record.LastRunLostDay = Run.LastRunLostDay;
	Record.LastRunLostTier = Run.LastRunLostTier;
	Record.LastRunLostArena = Run.LastRunLostArena;
	Record.LastRunLostArenas = Run.LastRunLostArenas;
	Record.bLastRunLostToTheDouble = Run.bLastRunLostToTheDouble; // Issue #2693, with the dungeon's name.
	Record.LastRunLostDungeon = Run.LastRunLostDungeon;
	// THE LAST DEFEAT'S AWARD AND THE LAST CLEAR, since run record version 6 (issue #2733 slice 3, 2026-11-17), for the
	// map a walk's end returns to.
	Record.LastEmpirePointsAwarded = Run.LastEmpirePointsAwarded;
	Record.LastClearDay = Run.LastClearDay;
	Record.LastClearDungeonName = Run.LastClearDungeonName;
	Record.LastClearWalkDays = Run.LastClearWalkDays;
	Record.LastClearWeakenedTheBossOf = Run.LastClearWeakenedTheBossOf;
	Record.LastDaysAway = Run.LastDaysAway;

	return true;
}

bool FCataclysmSaveGather::IdentityFrom(const UCataclysmEmpireRun& Run,
										UCataclysmRunSave& Record)
{
	// A RUN THAT HAS NOT BEGUN IS AT NO TIER AND FACES NOTHING YET. `Begin` sets
	// both, and makes the clock this tests for, as `ProgressFrom` does.
	if (Run.Clock == nullptr)
	{
		return false;
	}

	Record.DifficultyTier = Run.DifficultyTier;
	Record.bOpensWithTheTier = Run.bOpensWithTheTier; // Which tier is open follows from the two (`OpenTier`).
	Record.GoldOfThisRun = Run.GoldOfThisRun;		// What of the balance this run earned and still holds, and
	Record.EarlierGoldUsed = Run.EarlierGoldUsed;	// what it used of the rest (`UsableGoldOf`). 2026-12-30.
	Record.ActiveCataclysms = Run.ActiveCataclysms;
	Record.StoppedCataclysms = Run.StoppedCataclysms;

	return true;
}

bool FCataclysmSaveGather::DungeonsFrom(const UCataclysmEmpireRun& Run,
									   UCataclysmRunSave& Record,
									   FString& OutWhy)
{
	const UCataclysmDayClock* Clock = Run.Clock;
	if (Clock == nullptr)
	{
		OutWhy = TEXT("the run has no clock, so it has not begun");
		return false;
	}

	// CHECKED BEFORE ANYTHING IS COPIED, so a pair that disagrees leaves the
	// record exactly as it was rather than half written.
	if (!UCataclysmEmpireRun::DungeonsAgreeWithTimers(
			Run.Dungeons, Clock->Timers, OutWhy))
	{
		return false;
	}

	Record.Dungeons = Run.Dungeons;
	Record.DungeonTimers = Clock->Timers;
	Record.CurrentDungeonId = Clock->CurrentDungeonId;

	return true;
}

bool FCataclysmSaveGather::CitiesFrom(const UCataclysmEmpireRun& Run,
									 UCataclysmRunSave& Record)
{
	// A RUN THAT HAS NOT BEGUN HAS NO MAP. `Begin` is what builds one, so a
	// freshly constructed run answers false and the record keeps whatever it
	// already held rather than being emptied by a run that knows nothing.
	const UCataclysmEmpireMap* Map = Run.Map;
	if (Map == nullptr)
	{
		return false;
	}

	Record.Cities = Map->Cities;
	Record.CityUpgradeSlots = Map->UpgradeSlots;

	return true;
}

bool FCataclysmSaveGather::CharacterFrom(const ACataclysmPlayerCharacter& Character,
										 UCataclysmCharacterSave& Record)
{
	const UCataclysmInventoryComponent* Inventory =
		Character.FindComponentByClass<UCataclysmInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}

	CarriedSlotsFrom(*Inventory, Record.CarriedSlots);

	// AND THE TWO TABS, since record version 16 (#2849): every material stack and every gem stack carried.
	CarriedStacksFrom(*Inventory, Record.CarriedMaterials, Record.CarriedGems);

	// AND WHAT IS WORN, since 2026-09-24. Recorded on issue #753 as a
	// precondition for loading: the record had no field for it. WRITTEN ONLY
	// WHEN THERE IS EQUIPMENT TO READ, for the reason the attribute allocation
	// below gives: emptying the field for want of a source would throw away what
	// a loaded record held.
	if (const UCataclysmEquipmentComponent* Equipment =
			Character.FindComponentByClass<UCataclysmEquipmentComponent>())
	{
		WornGearFrom(*Equipment, Record.WornGear);
	}

	// THE ATTRIBUTE ALLOCATION, SINCE 2026-08-24, and it is the second field
	// here with a runtime source. Issue #50.
	//
	// WRITTEN ONLY WHEN THERE IS A PLAYER STATE TO READ IT FROM, on exactly the
	// reasoning the comment below gives. A character with no player state has no
	// allocation, and zeroing the field would throw away one that was loaded off
	// disk a moment earlier.
	if (const ACataclysmPlayerState* State =
			Character.GetPlayerState<ACataclysmPlayerState>())
	{
		Record.SpentAttributePoints = State->GetSpentAttributePoints();
		Record.EatenAttributePoints = State->GetEatenAttributePoints();

		// AND THE LEVEL AND THE PROGRESS INTO IT, since 2026-08-24. Issue #50.
		//
		// BOTH OR NEITHER, WHICH IS WHY THEY ARE WRITTEN TOGETHER. The pair
		// describes one thing -- how far the character has climbed -- and a
		// record holding a level from one moment beside progress from another
		// would put the character somewhere it has never been.
		//
		// THE LEVEL WRITTEN IS WHAT `GetCharacterLevel` ANSWERS, which for a
		// character that has neither gained a level nor loaded a save is
		// `Cataclysm.PlayerLevel`. That is deliberate: the console variable is
		// the starting level, so a character stood up at level 40 to test
		// something saves as level 40 rather than as level 1.
		Record.Level = State->GetCharacterLevel();
		Record.Experience = State->GetExperienceIntoLevel();

		// AND EVERY KILL IT HAS MADE. Issue #1833, the kill counter.
		Record.LifetimeKills = State->GetLifetimeKills();

		// AND WHAT WAS CHOSEN WHEN THE CHARACTER WAS CREATED, since 2026-08-25.
		// Issue #50.
		//
		// WRITTEN ONLY WHEN SOMEBODY ACTUALLY CHOSE, which is the difference
		// from the level above. `GetChosenWeaponType` answers the default for a
		// character that has not chosen, and writing that would turn "nobody
		// chose" into "chose the Greataxe" on the first save -- a decision the
		// player never made, recorded permanently, on every character an
		// automation test has ever stood up.
		if (State->HasChosenAtCreation())
		{
			Record.StartingWeaponType = State->GetChosenWeaponType();
			Record.StartingDamageType = State->GetChosenDamageType();
		}

		// AND ITS LOOK, since 2026-12-30. WRITTEN ONLY WHEN SET, for the creation choice's reason; what is not written is the
		// record's own default, the middle man.
		if (State->HasLook())
		{
			Record.Look = State->GetLook();
		}

		// AND THE NAME AND PARTITION, since the select screen's first step (#753). Until then nothing in play wrote
		// either, and every record held an empty name and the default mode. WRITTEN ONLY WHEN SET, for the creation
		// choice's reason: the defaults would record a choice nobody made, and would empty a name a loaded record held.
		if (State->HasIdentity())
		{
			Record.CharacterName = State->GetCharacterName(); // A save's: the character's name.
			Record.Partition = State->GetPartition(); // A save's: the character's partition.
		}

		// AND THE DIFFICULTY TIER, ALWAYS: a character without one set is at tier 1, which is the truth. Issue #1472.
		Record.DifficultyTier = State->GetDifficultyTier(); // A save's: the character's tier.
		Record.bMarkedByConsumption = State->IsMarkedByConsumption(); // A save's: the Consumption mark. Issue #2688.
		Record.bMarkIsOfTheLimitsOf20261230 = true; // A save's, always: a load has taken off a mark of the old limits.
		Record.ConsumptionBuild = State->ConsumptionBuild(); // A save's: the build captured at the crossing (O4).
		Record.Gold = State->GetOwnGold(); // A save's: a Solo Self-Found character's own gold, 0 for any other. #2742.
		Record.GoldOwed = State->GetOwnGoldOwed(); // A save's: its own debt (#2741 slice 6e), 0 for any other.
		Record.GoldOwedEachDay = State->GetOwnGoldOwedEachDay(); // And the part taken each day.
		Record.GoldSpentOnCityUpgrades = State->GetOwnGoldSpentOnCityUpgrades(); // Reinvestment's count (#2741 slice 9).
		Record.GoldSpentAtTheForge = State->GetOwnGoldSpentAtTheForge(); // Treasury Synergy's count (#47 slice F6a).
		Record.LearnedAffixTiers = State->GetOwnLearnedAffixTiers(); // Its own learned affixes (#2919).
		Record.LearnedEnchantments = State->GetOwnLearnedEnchantments(); // And enchantments (#2919, slice 4).
		Record.MerchantStock = State->GetMerchantStock(); // A save's: the merchant's stock (crafting slice 5).
		Record.MerchantStockTier = State->GetMerchantStockTier(); // And the tier it was rolled at, 0 for none.
		Record.MerchantStockSeed = State->GetMerchantStockSeed(); // And the seed it was rolled from.
		Record.MerchantBuyBack = State->GetMerchantBuyBack(); // And the recent sales it can sell back.
		// AND ITS OWN EMPIRE UPGRADE POINTS AND TREE, 0 and empty for any other character. Issue #2741 slice 1c.
		Record.PrivateEmpireUpgradePoints = State->GetOwnEmpireUpgradePoints(); // A save's: its own bank.
		Record.PrivateEmpireTree = State->GetOwnEmpireTree(); // A save's: its own tree.
		Record.PrivateFreeEmpireTreeRespecs = State->GetOwnFreeEmpireTreeRespecs(); // And its free respecs (2026-12-30).

		// AND THE CATACLYSM ORDER SEED, ALWAYS, issue #1324 slice 6a: the one the creator drew or a load set, and for a
		// character that never had one the seed its identifier gives, the rule a version 6 file migrates by. The writer
		// sets `CharacterId` before it calls this.
		Record.CataclysmOrderSeed = State->HasCataclysmOrderSeed()
			? State->GetCataclysmOrderSeed() // A save's: the character's own seed.
			: UCataclysmCharacterSave::CataclysmOrderSeedFor(Record.CharacterId);

		// AND THE PASSIVE TREE, since 2026-08-25. Issue #50.
		//
		// WRITTEN UNCONDITIONALLY, UNLIKE THE CREATION CHOICE ABOVE, and the
		// difference is what an empty value means. An empty creation choice
		// means "nobody chose" and the getters answer a default instead; an
		// empty allocation means exactly "no points are spent", which is the
		// truth about a character that has spent none. There is no default to
		// mistake it for.
		Record.PassiveAllocation = State->GetPassiveAllocation();
		Record.DefeatedCataclysmBosses = State->GetDefeatedCataclysmBosses();
		// AND THE FIGURE AN ALLOCATION WAS HANDED WITH, which nothing can work out
		// again from the rest. Issue #753, the character step.
		Record.PassivePointsAnAllocationWasHandedWith = State->PassivePointsAnAllocationWasHandedWith();

		// AND THE CHOSEN SKILLS, since issue #837 layer 3 (Q6: one field, no version bump). UNCONDITIONALLY, for the
		// passive tree's reason: an empty list means exactly "nothing chosen", the default fill.
		Record.SkillAssignment = State->GetSkillAssignment();
		// AND WHAT EACH OTHER KEY HELD BY DEFAULT, since issue #837 slice 1 (version 17), so a loaded character's keys are
		// the keys it was saved with. UNCONDITIONALLY, as above: an empty list means nothing remembered.
		Record.RememberedDefaults = State->GetRememberedDefaults();
		// AND WHICH HELD WEAPON GIVES THE BASIC ATTACK, the skills page item (version 19). UNCONDITIONALLY, as above:
		// None means no choice.
		Record.BasicAttackWeaponType = State->GetBasicAttackWeaponType();

		// AND EACH SKILL'S TOTAL EXPERIENCE, since issue #2764 (version 10). UNCONDITIONALLY, as above: an empty list
		// means every skill stands at level 1. The levels are not written: they are read from these on load.
		Record.SkillExperience = State->GetSkillExperienceRecord();
	}

	// EVERY OTHER FIELD IS LEFT ALONE RATHER THAN ZEROED. The residue and a Solo
	// Self-Found character's private stash have no runtime source at all --
	// issues #38 and #42 -- so writing a zero over each would turn a record
	// loaded from disk into an empty one every time it was refreshed. This
	// list named the passive tree and the equipped slots too until each gained a
	// source: the passive allocation above, and the worn gear since 2026-09-24.
	return true;
}

bool FCataclysmSaveGather::RunKillsFrom(const ACataclysmPlayerCharacter& Character,
										UCataclysmRunSave& Record)
{
	const ACataclysmPlayerState* State = Character.GetPlayerState<ACataclysmPlayerState>();
	if (!State)
	{
		return false;
	}
	Record.RunKills = State->GetRunKills();
	return true;
}
