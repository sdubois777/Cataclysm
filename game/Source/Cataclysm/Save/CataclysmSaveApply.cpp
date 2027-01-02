// Copyright Stephen Dubois. All Rights Reserved.

#include "Save/CataclysmSaveApply.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Cataclysm.h"
#include "Data/CataclysmCityUpgradeMapping.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWearing.h"
#include "Character/CataclysmPassiveTree.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmPlayerState.h"
#include "UObject/UObjectIterator.h"

namespace
{
	/**
	 * Every concrete creature class, and the archetype name each one claims.
	 *
	 * BUILT ONCE AND KEPT. Walking every loaded UClass is not something to do
	 * per creature while rebuilding a floor. Nothing loads a new creature class
	 * after start-up in this project -- every one of them is C++ -- so a cache
	 * built on first use is complete.
	 *
	 * SKELETONS AND REINSTANCED CLASSES ARE SKIPPED. The editor keeps
	 * `SKEL_`-prefixed and `REINST_`-prefixed duplicates of a class alive while
	 * it is being recompiled, and each of those claims the same archetype name
	 * as the real one. Without this the map's contents would depend on whether
	 * somebody had just pressed compile.
	 */
	const TMap<FName, TSubclassOf<ACataclysmEnemyCharacter>>& ArchetypeToClass()
	{
		static TMap<FName, TSubclassOf<ACataclysmEnemyCharacter>> Map;
		static bool bBuilt = false;

		if (bBuilt)
		{
			return Map;
		}
		bBuilt = true;

		for (TObjectIterator<UClass> It; It; ++It)
		{
			UClass* Class = *It;
			if (!FCataclysmSaveApply::IsPutBackByItsRow(Class))
			{
				continue;
			}
			const FName Archetype = Class->GetDefaultObject<ACataclysmEnemyCharacter>()->ArchetypeRow;

			// FIRST CLAIM WINS AND THE SECOND IS REPORTED. Two classes answering to one archetype name means a saved floor
			// could come back as either of them, which is a coin toss a player would see as a different monster.
			if (const TSubclassOf<ACataclysmEnemyCharacter>* Already = Map.Find(Archetype))
			{
				UE_LOG(LogCataclysm, Warning,
					TEXT("Two creature classes both claim the archetype '%s': %s and "
						 "%s. A saved floor holding that archetype will come back as "
						 "the first. Give one of them its own row in "
						 "game/Data/EnemyArchetypes.csv."),
					*Archetype.ToString(), *(*Already)->GetName(), *Class->GetName());
				continue;
			}

			Map.Add(Archetype, Class);
		}

		return Map;
	}
}

bool FCataclysmSaveApply::IsPutBackByItsRow(const UClass* Class)
{
	if (!Class || !Class->IsChildOf(ACataclysmEnemyCharacter::StaticClass())
		|| Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
	{
		return false;
	}

	// NOT A FLOOR SOURCE -- an Eternal Chorus's source, a Necrotic Bloom's flower -- which names no archetype row, as the
	// base class -- the sandbox's training dummy -- names none. Without this they would all claim that empty name and a
	// saved dummy could come back as a source. A source is never saved anyway: it is raised by a rule, and
	// `FCataclysmSaveGather::FloorFrom` skips those. Issues #1820 and #41.
	// NOR A RISEN OF THE DEATH ARENA, for the same reason: it names no row, and the dungeon puts it back by its tag
	// (`ACataclysmDungeonGameMode::ClassToRestore`). Slice 2b of the Death boss.
	// NOR THE CORRUPTED STALKER, nor the corrupted double, which is one: each is raised by a rule and names no row, and the
	// dungeon raises it again where it stood (`FCataclysmSavedFloorRuleState::bCorruptedStalkerStanding`). 2026-12-23.
	if (Class->IsChildOf(ACataclysmFloorSourceCharacter::StaticClass())
		|| Class->IsChildOf(ACataclysmGraveRisenCharacter::StaticClass())
		|| Class->IsChildOf(ACataclysmCorruptedStalkerCharacter::StaticClass()))
	{
		return false;
	}

	const FString Name = Class->GetName();
	const ACataclysmEnemyCharacter* Default = Class->GetDefaultObject<ACataclysmEnemyCharacter>();
	if (!Default || Name.StartsWith(TEXT("SKEL_")) || Name.StartsWith(TEXT("REINST_")))
	{
		return false;
	}

	// NOT A CLASS THAT READS ITS PARENT'S ROW, which the parent answers for: the Psyker reads the Gatekeeper's (ruled
	// 2026-12-04) and is put back by the dungeon that knows which Cataclysm's boss it is
	// (`ACataclysmDungeonGameMode::ClassToRestore`), never by its row. Issue #3037, slice S4.
	const UClass* Parent = Class->GetSuperClass();
	return !(Parent && Parent->IsChildOf(ACataclysmEnemyCharacter::StaticClass())
			 && Parent != ACataclysmEnemyCharacter::StaticClass()
			 && Parent->GetDefaultObject<ACataclysmEnemyCharacter>()->ArchetypeRow == Default->ArchetypeRow);
}

TSubclassOf<ACataclysmEnemyCharacter> FCataclysmSaveApply::ClassForArchetype(
	FName ArchetypeRow)
{
	const TMap<FName, TSubclassOf<ACataclysmEnemyCharacter>>& Map = ArchetypeToClass();
	if (const TSubclassOf<ACataclysmEnemyCharacter>* Found = Map.Find(ArchetypeRow))
	{
		return *Found;
	}
	return nullptr;
}

TArray<FName> FCataclysmSaveApply::KnownArchetypes()
{
	TArray<FName> Names;
	ArchetypeToClass().GetKeys(Names);
	return Names;
}

bool FCataclysmSaveApply::VitalsInto(AActor& Actor, float Health, float Mana,
									 float EnergyShield)
{
	UAbilitySystemComponent* AbilitySystem =
		const_cast<UAbilitySystemComponent*>(UCataclysmTargeting::AbilitySystemOf(&Actor));
	if (!AbilitySystem)
	{
		return false;
	}

	// EACH ATTRIBUTE IS CHECKED BEFORE IT IS WRITTEN. Writing to an attribute
	// the ability system does not hold raises an engine ensure rather than
	// failing quietly, and not every character holds every set -- an enemy has
	// no energy shield unless its archetype gives it one.
	//
	// THE BASE VALUE, NOT A MODIFIER. These are what the character HAS rather
	// than a bonus on top of it, which is the same reason
	// `ACataclysmEnemyCharacter::ApplyStartingAttributes` writes base values
	// rather than applying a gameplay effect.
	bool bWroteAnything = false;

	const FGameplayAttribute HealthAttribute =
		UCataclysmVitalAttributeSet::GetHealthAttribute();
	if (AbilitySystem->HasAttributeSetForAttribute(HealthAttribute))
	{
		AbilitySystem->SetNumericAttributeBase(HealthAttribute, Health);
		bWroteAnything = true;
		// AND HELD TO WHAT IS NOT RESERVED, for a save written before the
		// reservation grew. Issue #1833, ruled 2026-09-30.
		if (UCataclysmAbilitySystemComponent* Holding =
				Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
		{
			Holding->HoldHealthToUnreserved();
		}
	}

	const FGameplayAttribute ManaAttribute =
		UCataclysmVitalAttributeSet::GetManaAttribute();
	if (AbilitySystem->HasAttributeSetForAttribute(ManaAttribute))
	{
		AbilitySystem->SetNumericAttributeBase(ManaAttribute, Mana);
		bWroteAnything = true;
	}

	const FGameplayAttribute ShieldAttribute =
		UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	if (AbilitySystem->HasAttributeSetForAttribute(ShieldAttribute))
	{
		AbilitySystem->SetNumericAttributeBase(ShieldAttribute, EnergyShield);
		bWroteAnything = true;
	}

	return bWroteAnything;
}

bool FCataclysmSaveApply::MaximumsInto(AActor& Actor, float MaxHealth,
									   float MaxEnergyShield)
{
	UAbilitySystemComponent* AbilitySystem =
		const_cast<UAbilitySystemComponent*>(UCataclysmTargeting::AbilitySystemOf(&Actor));
	if (!AbilitySystem)
	{
		return false;
	}

	bool bWroteAnything = false;

	const FGameplayAttribute MaxHealthAttribute =
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (MaxHealth > 0.0f
		&& AbilitySystem->HasAttributeSetForAttribute(MaxHealthAttribute))
	{
		AbilitySystem->SetNumericAttributeBase(MaxHealthAttribute, MaxHealth);
		bWroteAnything = true;
	}

	const FGameplayAttribute MaxShieldAttribute =
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute();
	if (MaxEnergyShield > 0.0f
		&& AbilitySystem->HasAttributeSetForAttribute(MaxShieldAttribute))
	{
		AbilitySystem->SetNumericAttributeBase(MaxShieldAttribute, MaxEnergyShield);
		bWroteAnything = true;
	}

	return bWroteAnything;
}

ACataclysmEnemyCharacter* FCataclysmSaveApply::CreatureInto(
	UWorld& World, const FCataclysmSavedCreature& Saved, TSubclassOf<ACataclysmEnemyCharacter> ClassInstead)
{
	if (Saved.Health <= 0.0f)
	{
		// A RECORD SHOULD NEVER HOLD A DEAD CREATURE, because the gather skips
		// them. One arriving here came from a file somebody edited, and spawning
		// it would put a corpse on the floor that dies again on its first tick.
		UE_LOG(LogCataclysm, Warning,
			TEXT("A saved floor holds a '%s' with %.1f health. A creature with none "
				 "left is not put back."),
			*Saved.ArchetypeRow.ToString(), Saved.Health);
		return nullptr;
	}

	const TSubclassOf<ACataclysmEnemyCharacter> Class =
		ClassInstead ? ClassInstead : ClassForArchetype(Saved.ArchetypeRow);
	if (!Class)
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A saved floor holds the archetype '%s' and no creature class claims "
				 "it, so it is left out of the restored floor rather than replaced "
				 "with a different creature."),
			*Saved.ArchetypeRow.ToString());
		return nullptr;
	}

	FActorSpawnParameters Parameters;
	// ALWAYS SPAWN. The creature stood there before, so the place is one the
	// game already accepted; refusing it now because something else is briefly
	// overlapping would silently thin out a restored floor.
	Parameters.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// WHICH OF ITS KIND'S BODIES IT WORE, before it is dressed, which it is as it is made.
	Parameters.CustomPreSpawnInitialization = [Which = Saved.WhichBody](AActor* Made)
	{
		if (ACataclysmEnemyCharacter* const Its = Cast<ACataclysmEnemyCharacter>(Made))
		{
			Its->WhichBody = Which;
		}
	};

	ACataclysmEnemyCharacter* Creature = World.SpawnActor<ACataclysmEnemyCharacter>(
		Class, Saved.Location, FRotator(0.0f, Saved.Yaw, 0.0f), Parameters);
	if (!Creature)
	{
		return nullptr;
	}

	// RARITY AND MODIFIERS BEFORE HEALTH, because rarity is what a creature is
	// and health is what has happened to it. THE ORDER IS LOAD-BEARING: rarity is
	// part of the stat block since issue #848, so `SetRarityStep` re-applies it
	// through `ApplyStartingAttributes` and refills health to the new maximum.
	// Written after it, the saved figures below are what stand. Issue #1958; this
	// said until then that neither scaled the other.
	Creature->SetRarityStep(Saved.RarityStep);
	Creature->ModifierRows = Saved.ModifierRows;
	// VOID TWIN WAS CALLED VOIDLINGS until 2026-12-22. A row's key is made from its name, so an older save holds the old one.
	for (FName& Row : Creature->ModifierRows)
	{
		if (Row == FName(TEXT("Void_Voidlings")))
		{
			Row = FName(FCataclysmVoidModifiers::VoidTwinRow);
		}
	}
	// A RISEN CREATURE STILL PAYS NOTHING WHEN IT DIES AGAIN, the owner's decision of 2026-09-17.
	Creature->bRisenFromTheDead = Saved.bRisenFromTheDead;
	// AND ONE THAT SPLIT IN TWO DOES NOT SPLIT AGAIN. 2026-12-22.
	Creature->VoidModifierState.bHasSplit = Saved.bHasSplit;
	Creature->VoidModifierState.bIsASplitHalf = Saved.bIsASplitHalf;
	Creature->VoidModifierState.AddedMaxHealth = Saved.SplitHalfHealthAdded;

	// ITS ATTACK DAMAGE, which nothing put back until #753's Group 2. BEFORE THE MAXIMUMS AND VITALS: `SetAttackDamage`
	// runs `ApplyStartingAttributes`, which rewrites the maximum and the health from the creature's figures, and the
	// two writes below put the saved ones back over that.
	if (Saved.StartingHealth > 0.0f)
	{
		Creature->SetHealth(Saved.StartingHealth);
	}
	if (Saved.Armour >= 0.0f)
	{
		Creature->SetArmour(Saved.Armour);
	}
	if (Saved.AttackDamage > 0.0f)
	{
		Creature->SetAttackDamage(Saved.AttackDamage);
	}
	if (!FMath::IsNearlyEqual(Saved.PlacedDamageMultiplier, 1.0f))
	{
		Creature->SetPlacedDamageMultiplier(Saved.PlacedDamageMultiplier);
	}
	// AND HOW FAR IT SEES AND WHICH OF ITS ROWS THE FLOOR GAVE, each its own default when not saved. Issue #753, Group 3a.
	Creature->SightRadiusMultiplier = Saved.SightRadiusMultiplier;
	Creature->FloorRealityRow = Saved.FloorRealityRow;
	// AND WHAT FEEDING DARK HAS PAID FOR, so a load pays nothing twice. 2026-12-22.
	Creature->LowestHealthNotedForFeedingDark = Saved.LowestHealthNotedForFeedingDark;

	// AND THE VITALS LAST, AFTER THE CREATURE HAS APPLIED ITS OWN STAT BLOCK.
	// `ApplyStartingAttributes` runs from BeginPlay and writes the archetype's
	// full health, so writing the saved figures before that would be
	// overwritten by it.
	//
	// THE MAXIMUM BEFORE WHAT IS LEFT OF IT, because the vital attribute set
	// clamps health to the maximum. A creature with 137 health left and a
	// class default maximum of 100 came back with 100 until this order was
	// right. These two lines are what keep the damage: a boss that was down to
	// a tenth comes back down to a tenth.
	MaximumsInto(*Creature, Saved.MaxHealth, Saved.MaxEnergyShield);
	VitalsInto(*Creature, Saved.Health, /*Mana=*/0.0f, Saved.EnergyShield);

	return Creature;
}

ACataclysmDroppedItem* FCataclysmSaveApply::GroundItemInto(
	UWorld& World, const FCataclysmSavedGroundItem& Saved)
{
	// THE BODY OF THIS FUNCTION MOVED, and this is now the save record's half of
	// it. Restoring a floor and dropping an item out of the bag both need to put
	// one KNOWN item on the ground, which nothing else in the project does --
	// every other path rolls a new item. Two copies of that, one of them private
	// to the save system where no other caller could reach it, is what issues
	// #1176 and #1190 both ran into. UCataclysmDropSpawner::PutOnTheFloor is the
	// one copy; what is left here is unpacking the record.
	// A GOLD PILE COMES BACK AS ONE, with its amount: run record version 7, issue #2742. AND A GEM DROP AS ONE, with
	// its gem, rarity and count: issue #46, slice G5.
	ACataclysmDroppedItem* Drop = UCataclysmDropSpawner::PutOnTheFloor(
		&World, Saved.Location, Saved.Item, Saved.Material,
		Saved.MaterialQuantity, Saved.Gold, Saved.Gem, Saved.GemRarity, Saved.GemQuantity);
	// AND WHETHER A RAISED CREATURE DROPPED IT, so Trick or Treat rolls for it no more after a load than before.
	// Issue #753, Group 3d-4a.
	if (Drop)
	{
		Drop->bDroppedByARaisedCreature = Saved.bDroppedByARaisedCreature; // A load's: the raised creature's mark.
	}
	return Drop;
}

bool FCataclysmSaveApply::PlacementInto(
	ACataclysmPlayerCharacter& Character,
	const FCataclysmSavedCharacterPlacement& Saved, bool bPutInPlace)
{
	// TELEPORTED RATHER THAN MOVED. `SetActorLocation` with sweeping on would
	// drag the character along the floor from wherever it happens to be
	// standing, and stop it against the first thing in the way.
	//
	// NOT AT ALL FOR A RECORD WITH NO FLOOR, whose place belongs to another level: the capital's start, or a
	// dungeon's entrance once its walk begins, is where the character arrives. Issue #2733 slice 3.
	//
	// BESIDE A THING THAT STANDS THERE NOW, because what a rule places has been as wide as it looks only since 2026-12-23,
	// and an older save may hold a place inside one. The things stand already: the character is put back last.
	if (bPutInPlace)
	{
		const FVector Was = Character.GetActorLocation();
		Character.SetActorLocationAndRotation(FCataclysmPlacedThingRoom::PlaceFor(Character, Saved.Location),
											  FRotator(0.0f, Saved.Yaw, 0.0f),
											  /*bSweep=*/false, nullptr,
											  ETeleportType::TeleportPhysics);

		// AN INSTANT RELOCATION, not ground walked. Issue #2388.
		UCataclysmMovement::NoteRelocatedInstantly(&Character, Was);
	}

	// THE CLASS RESOURCE, BEFORE THE VITALS for the potions' reason below. Its write is clamped to the maximum less
	// the Fervour the thralls hold back (`PreAttributeChange`); the loader re-links the thralls first, so the clamp
	// meets the reserve the save met. Issue #753, Group 2.
	if (UAbilitySystemComponent* Resource = UCataclysmTargeting::AbilitySystemOf(&Character))
	{
		if (Resource->HasAttributeSetForAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()))
		{
			const FCataclysmFervourSource FervourLogSource(Resource, TEXT("loaded"));
			Resource->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
											  Saved.ClassResource);
		}
	}

	// THE POTIONS BEFORE THE VITALS, because a placement at no health dies in `VitalsInto`, and the death's own
	// write must find the saved charges. A list of the wrong length was not saved and is left alone. Issue #753.
	if (Saved.PotionCharges.Num() == UCataclysmPotions::SlotCount)
	{
		if (UCataclysmAbilitySystemComponent* Holder = Cast<UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(&Character)))
		{
			for (int32 Slot = 0; Slot < UCataclysmPotions::SlotCount; ++Slot)
			{
				Holder->SetPotionCharges(Slot, Saved.PotionCharges[Slot]);
			}
			Holder->SetPotionsDrunk(Saved.PotionsDrunk);
		}
	}

	return VitalsInto(Character, Saved.Health, Saved.Mana, Saved.EnergyShield);
}

int32 FCataclysmSaveApply::PlacesOutOfTheRock(const ACataclysmDungeonFloor& Floor, FCataclysmSavedFloor& Saved)
{
	int32 Moved = 0;
	const auto Out = [&Floor, &Moved](FVector& Where)
	{
		const FVector To = Floor.OutOfTheRock(Where);
		Moved += To.Equals(Where) ? 0 : 1;
		Where = To;
	};
	for (FCataclysmSavedCreature& Creature : Saved.Creatures)
	{
		Out(Creature.Location);
	}
	for (FCataclysmSavedMinion& Minion : Saved.Minions)
	{
		Out(Minion.Location);
	}
	for (FCataclysmSavedGroundItem& Drop : Saved.GroundItems)
	{
		Out(Drop.Location);
	}
	for (FVector& Carcass : Saved.RuleState.CarrionCarcasses)
	{
		Out(Carcass);
	}
	for (FCataclysmSavedPandoraWaves& Waves : Saved.RuleState.PandoraWaves)
	{
		Out(Waves.At);
	}
	if (Saved.RuleState.bCorruptedStalkerStanding)
	{
		Out(Saved.RuleState.CorruptedStalkerLocation);
	}
	if (Saved.RuleState.bConsumptionDoubleStanding)
	{
		Out(Saved.RuleState.ConsumptionDoubleLocation);
	}
	return Moved;
}

FCataclysmFloorRestored FCataclysmSaveApply::DungeonFloorInto(
	ACataclysmDungeonGameMode& Dungeon, const FCataclysmSavedFloor& Saved)
{
	FCataclysmFloorRestored Restored;
	UWorld* World = Dungeon.GetWorld();
	if (!World)
	{
		return Restored;
	}

	// EVERY CREATURE BUT THE ONES THE FLOOR'S RULES RAISED, AND EVERY DROP. The rebuilt floor placed those fresh, and
	// the save holds none of them (`FCataclysmSaveGather::FloorFrom` skips them), so clearing them would leave the
	// floor without them. Ruled 2026-10-30.
	Restored.Removed = UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/false,
															  /*bKeepTheRulesCreatures=*/true);
	Dungeon.FloorEnemies.RemoveAll([](const TObjectPtr<ACataclysmEnemyCharacter>& Enemy)
	{
		return !IsValid(Enemy);
	});

	// EACH ONE PUT BACK IS THE FLOOR'S, in `FloorEnemies`, which is what the stairs, the clear and a kill's payout
	// count. One spawned beside the list would let the stairs open with it standing.
	for (const FCataclysmSavedCreature& Creature : Saved.Creatures)
	{
		if (ACataclysmEnemyCharacter* Back = CreatureInto(*World, Creature, Dungeon.ClassToRestore(Creature)))
		{
			// OF THE CATACLYSM THAT SENT THE DUNGEON, as it was when it was saved: the record holds no damage type, and
			// the dungeon bound again before this (`ResumeEmpireDungeon`) holds the saved sender. Its modifiers came
			// back as drawn. Slice B3, 2026-11-25. A THRALL TOO: one is taken in the dungeon it fights in, save for one
			// carried into another dungeon entered from inside a walk, which comes back as the dungeon's.
			Dungeon.GiveTheDungeonsCataclysm(Back);

			// A THRALL IS THE PLAYER'S, not one of the floor's own: kept out of the list the stairs count. SO IS WHAT
			// FOLLOWS A THRALL, the Imps a taken Gatekeeper called.
			if (!Creature.bCommandedByThePlayer && !Creature.bFollowsAThrall)
			{
				Dungeon.FloorEnemies.Add(Back);
			}
			Restored.Spawned.Emplace(Back, static_cast<int32>(&Creature - Saved.Creatures.GetData()));
			++Restored.Creatures;
		}
		else
		{
			++Restored.Refused;
		}
	}

	for (const FCataclysmSavedGroundItem& Drop : Saved.GroundItems)
	{
		if (GroundItemInto(*World, Drop))
		{
			++Restored.GroundItems;
		}
		else
		{
			++Restored.Refused;
		}
	}

	// NO CHARACTER IS PLACED HERE. The loader places the character once, last.
	return Restored;
}

bool FCataclysmSaveApply::ThrallInto(ACataclysmEnemyCharacter& Creature, const FCataclysmSavedCreature& Saved,
									ACataclysmPlayerCharacter& Player)
{
	if (!Saved.bCommandedByThePlayer)
	{
		return false;
	}
	// SUBJUGATE'S TWO WRITES FOR OWNER AND SIDE, in its order: `UCataclysmTeams::TeamOf` walks the owner chain.
	Creature.SetOwner(&Player);
	Creature.SetGenericTeamId(UCataclysmTeams::TeamOf(&Player));
	if (const UWorld* World = Creature.GetWorld())
	{
		Creature.CommandedSinceSeconds = World->GetTimeSeconds();
	}
	Creature.bIsSecondSelf = Saved.bSecondSelf;
	Creature.ReservedFervour = Saved.ReservedFervour;
	// AND THE SKILL THAT TOOK IT, as `UCataclysmSummonSkill::Possess` set them at the take (issue #2840): the row its
	// blows credit and its reserve follows, and the level factor its blows on creatures carry.
	Creature.TakenBySkillRow = Saved.TakenBySkillRow;
	Creature.TakenLevelFactorOnCreatures = Saved.TakenLevelFactorOnCreatures;

	// THE MULTIPLIER, SO A LATER `ApplyStartingAttributes` KEEPS IT; that call rewrites the maximum and the health,
	// so the saved figures are written back after it.
	Creature.SetCommanderHealthMultiplier(Saved.CommanderHealthMultiplier);
	MaximumsInto(Creature, Saved.MaxHealth, Saved.MaxEnergyShield);
	float Mana = 0.0f;
	VitalsInto(Creature, Saved.Health, Mana, Saved.EnergyShield);
	return true;
}

int32 FCataclysmSaveApply::ThrallsFollowersInto(const FCataclysmFloorRestored& Floor, const FCataclysmSavedFloor& Saved,
											   const ACataclysmPlayerCharacter& Player)
{
	int32 PutBack = 0;
	for (const TPair<ACataclysmEnemyCharacter*, int32>& One : Floor.Spawned)
	{
		ACataclysmEnemyCharacter* Follower = One.Key;
		if (!IsValid(Follower) || !Saved.Creatures.IsValidIndex(One.Value)
			|| !Saved.Creatures[One.Value].bFollowsAThrall)
		{
			continue;
		}

		// AS CALL THE DAMNED LEFT IT (`ACataclysmGatekeeperCharacter::UseEnemyAbility`).
		Follower->SetGenericTeamId(UCataclysmTeams::TeamOf(&Player));
		Follower->bDiesUnpaid = true;
		++PutBack;

		// AND ITS GATEKEEPER'S AGAIN, when that one came back. -1 names no record.
		const int32 CommandersRecord = Saved.Creatures[One.Value].CommandersRecord;
		const TPair<ACataclysmEnemyCharacter*, int32>* Followed = Floor.Spawned.FindByPredicate(
			[CommandersRecord](const TPair<ACataclysmEnemyCharacter*, int32>& Other)
			{
				return Other.Value == CommandersRecord;
			});
		if (!Followed || !IsValid(Followed->Key))
		{
			continue;
		}
		Follower->SetOwner(Followed->Key);
		ACataclysmGatekeeperCharacter* Caller = Cast<ACataclysmGatekeeperCharacter>(Followed->Key);
		ACataclysmImpCharacter* Imp = Cast<ACataclysmImpCharacter>(Follower);
		if (Caller && Imp)
		{
			Caller->CalledImps.AddUnique(Imp);
		}
	}
	return PutBack;
}

namespace CataclysmSaveApplyMinion
{
	FGameplayTagContainer TagsNamed(const TArray<FName>& Names)
	{
		FGameplayTagContainer Tags;
		for (const FName& Name : Names)
		{
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Name, /*ErrorIfNotFound=*/false);
			if (Tag.IsValid())
			{
				Tags.AddTag(Tag);
			}
		}
		return Tags;
	}

	TArray<FGameplayTag> TagListNamed(const TArray<FName>& Names)
	{
		TArray<FGameplayTag> Tags;
		for (const FName& Name : Names)
		{
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(Name, /*ErrorIfNotFound=*/false);
			if (Tag.IsValid())
			{
				Tags.Add(Tag);
			}
		}
		return Tags;
	}

	/** The player's held skill whose row is `Row`, its per-actor instance, or null. */
	UCataclysmSkillTemplate* HeldSkillOfRow(const ACataclysmPlayerCharacter& Player, FName Row)
	{
		UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(&Player);
		if (!Abilities || Row.IsNone())
		{
			return nullptr;
		}
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Skill;
			}
		}
		return nullptr;
	}
}

ACataclysmMinion* FCataclysmSaveApply::MinionInto(UWorld& World, const FCataclysmSavedMinion& Saved,
												  ACataclysmPlayerCharacter& Player)
{
	using namespace CataclysmSaveApplyMinion;

	// A TRAP THAT CASTS ITS SKILL'S OWN ROW HAS THAT ROW REBUILT FROM THE WEAPON-SKILLS TABLE by its saved name, so it
	// comes back whether or not the skill is still held. A granted skill holds its row's figures unchanged
	// (`UCataclysmWeaponSkills::StampOnto`), so the table's row is the one the placing used. Only a name the table no
	// longer holds leaves it out, logged: a build that renamed or removed the row.
	FCataclysmWeaponSkill OwnRow;
	const bool bOwnRowFound = Saved.bSkillTrapCastsItsOwnRow
		&& UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Saved.SkillTrapOwnRow, OwnRow);
	if (Saved.bSkillTrapCastsItsOwnRow && !bOwnRowFound)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("Cataclysm.LoadCharacter: a trap casting '%s' was not put back, because the weapon-skills table "
					"holds no such row."),
			   *Saved.SkillTrapOwnRow.ToString());
		return nullptr;
	}

	// MADE AS A NEW ONE IS, so its summoner, owner and side are the player's. The life given here is replaced below.
	ACataclysmMinion* Minion = ACataclysmMinion::Spawn(&Player, Saved.Location, /*Lifetime=*/1.0f,
													   Saved.bBurnsWhatItHits, Saved.TypeName);
	if (!Minion)
	{
		return nullptr;
	}
	const float Now = World.GetTimeSeconds();

	// THE BODY IT WORE, before it is dressed, which it is with the next tick. A file without the number holds the order it was chosen by.
	Minion->BodyNumber = FMath::Max<int64>(0, Saved.BodyNumber > 0 ? Saved.BodyNumber : Saved.SpawnOrder);
	Minion->SetActorRotation(Saved.Rotation);
	Minion->SetActorScale3D(Saved.Scale);
	Minion->TypeTags = TagsNamed(Saved.TypeTags);

	// IT DOES NOT RISE AGAIN: it strikes at once.
	Minion->StandsReady();
	// THE LIFE IT HAD LEFT, and nought for one that never expires: not lengthened again by the player's rows.
	Minion->SetLifeSpan(FMath::Max(0.0f, Saved.LifeSecondsLeft));
	Minion->GrantedLifetimeSeconds = Saved.GrantedLifetimeSeconds;
	Minion->TimesLifetimeRenewed = Saved.TimesLifetimeRenewed;

	Minion->SummoningSkillRow = Saved.SummoningSkillRow;
	// AND THE ROW TAGS OF THE DEPLOYABLE SKILL THAT PLACED IT, read again from that row, which is not saved (Ballista's
	// fan, 2026-12-10). A Deployable row only, as `UCataclysmDeployableSkill::DeployOne` alone writes them; a summon
	// skill's minion records its row too and carries no tags. A row the table no longer holds leaves none.
	FCataclysmWeaponSkill PlacedBy;
	if (!Saved.SummoningSkillRow.IsNone()
		&& UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Saved.SummoningSkillRow,
											  PlacedBy)
		&& PlacedBy.Shape == ECataclysmSkillShape::Deployable)
	{
		Minion->SummoningSkillTags = PlacedBy.Tags;
		// AND THE SHARE OF ITS TYPE'S HEALTH THAT ROW STATES, for the live re-read (issue #2927); the maximum it was saved
		// with is written below.
		Minion->DeployedHealthPercent = PlacedBy.Params.MinionHealthPercent;
		// AND THE PIN THAT ROW STATES, for a Ballista of a file written before the pin was saved (2026-12-23).
		Minion->PinSecondsItsBlowsLay = UCataclysmSkillTemplate::PinSecondsStatedBy(PlacedBy.Params);
	}
	Minion->LevelFactorOnCreatures = Saved.LevelFactorOnCreatures;
	Minion->OwnDamagePerHit = Saved.OwnDamagePerHit;

	Minion->SkillGadgetSlot = Saved.SkillGadgetSlot;
	if (Saved.SkillGadgetSlot != ECataclysmAbilitySlot::None)
	{
		Minion->SkillGadgetPlacedAtSeconds = Now - Saved.SkillGadgetSecondsStanding;
	}

	Minion->bSkillTrapUnreserved = Saved.bSkillTrapUnreserved;
	Minion->MadeRoomMorePercent = Saved.MadeRoomMorePercent;
	Minion->bIsATrapCopy = Saved.bIsATrapCopy;
	Minion->bSkillTrapCastsItsOwnRow = Saved.bSkillTrapCastsItsOwnRow;
	if (bOwnRowFound)
	{
		// AS `ACataclysmMinion::PlaceRowTrap` HOLDS IT: the blast a move or a volley leaves made as its skill makes
		// it, the slot it was made for, and never a trap again.
		Minion->SkillTrapOwnRow =
			Saved.bSkillTrapOwnRowIsALeftTrap ? UCataclysmSkillTemplate::LeftTrapRowFrom(OwnRow) : OwnRow;
		Minion->SkillTrapOwnRow.Slot = Saved.SkillTrapSlot;
		Minion->SkillTrapOwnRow.Params.bPlacesTrap = false;
		Minion->bSkillTrapOwnRowIsALeftTrap = Saved.bSkillTrapOwnRowIsALeftTrap;
		// AND STILL STANDING FOR EACH ENEMY ONCE, when a worn row had it stand so (WAR-DAG-H-2, 2026-12-21).
		if (Saved.bSkillTrapStaysForEach)
		{
			Minion->StayForEachEnemyOnce();
		}
	}
	Minion->SkillTrapSlot = Saved.SkillTrapSlot;
	if (Saved.SkillTrapSlot != ECataclysmAbilitySlot::None)
	{
		// HOW OFTEN IT HAS GONE OFF BEFORE ITS ARMING BELOW, so one saved in its 3 seconds after a trigger still waits them
		// out, and what Reinforced Housing holds on it, whose Fervour is in the extra reserve put back with every minion's.
		Minion->SkillTrapTriggersMade = Saved.SkillTrapTriggersMade;
		Minion->bReinforcedHousingHeld = Saved.bReinforcedHousingHeld;
		if (Saved.bSkillTrapArmed)
		{
			// ARMED ALREADY, WITH NOTHING ANNOUNCED: `trap_armed` was raised when it armed, before the save.
			Minion->bSkillTrapArmed = true;
			Minion->SkillTrapArmsAtAgeSeconds = 0.0f;
			Minion->ShowSkillTrapTint();
		}
		else
		{
			Minion->BeginSkillTrapArming(Saved.SkillTrapSecondsToArm);
		}
		// AND WORN AGAIN BY THE PLAYER WHO WORE IT. The height it was kept at is the saved one: what `WearOn` measures here is
		// from wherever the player stands at this moment of the load.
		if (Saved.SkillTrapWornRearmSeconds > 0.0f)
		{
			Minion->WearOn(&Player, Saved.SkillTrapWornRearmSeconds);
			Minion->WornHeightAboveWearerCm = Saved.SkillTrapWornHeightCm;
			Minion->KeepOnItsWearer();
		}
	}

	Minion->BoltedAttacks.Reset();
	for (int32 Index = 0; Index < Saved.BoltedAttackSlots.Num() && Index < Saved.BoltedAttackFigures.Num(); ++Index)
	{
		ACataclysmMinion::FBoltedAttack Attack;
		Attack.Slot = Saved.BoltedAttackSlots[Index];
		Attack.BlowFigure = Saved.BoltedAttackFigures[Index];
		Attack.PinSeconds = Saved.BoltedAttackPins.IsValidIndex(Index) ? Saved.BoltedAttackPins[Index] : 0.0f;
		if (Saved.BoltedAttackDamageOverTime.IsValidIndex(Index))
		{
			Attack.DamageOverTimeTags = TagListNamed(Saved.BoltedAttackDamageOverTime[Index].Names);
		}
		Minion->BoltedAttacks.Add(Attack);
	}
	Minion->GadgetsBoltedIn = FMath::Max(1, Saved.GadgetsBoltedIn);
	Minion->EmpoweredFervour = Saved.EmpoweredFervour;
	Minion->OverclockFervourDrained = Saved.OverclockFervourDrained;
	Minion->bJuryRigged = Saved.bJuryRigged;

	Minion->ExplosionRadiusCm = Saved.ExplosionRadiusCm;
	Minion->TauntRadiusCm = Saved.TauntRadiusCm;
	Minion->TauntEverySeconds = Saved.TauntEverySeconds;
	Minion->bWidensSummonersSiphon = Saved.bWidensSummonersSiphon;

	Minion->EffectTagsItsBlowsLay = TagListNamed(Saved.EffectTagsItsBlowsLay);
	Minion->EffectSecondsItsBlowsLay = Saved.EffectSecondsItsBlowsLay;
	Minion->EffectMagnitudeItsBlowsLay = Saved.EffectMagnitudeItsBlowsLay;
	Minion->EffectDamageTypeItsBlowsLay = Saved.EffectDamageTypeItsBlowsLay;
	Minion->DamageOverTimeTagsItsBlowsLay = TagListNamed(Saved.DamageOverTimeTagsItsBlowsLay);
	Minion->PinSecondsItsBlowsLay = FMath::Max(Minion->PinSecondsItsBlowsLay, Saved.PinSecondsItsBlowsLay);
	Minion->SkillTrapFacing = Saved.SkillTrapFacing;
	// A WIRE OF A FILE WRITTEN BEFORE THE WAY IT LIES WAS SAVED lies across the way its player faces now: no row and no other
	// figure of the file holds the way it was aimed (2026-12-23).
	if (Minion->SkillTrapFacing.IsNearlyZero() && Minion->IsAWire())
	{
		Minion->SkillTrapFacing = Player.GetActorForwardVector().GetSafeNormal2D();
	}

	if (Saved.SecondsSinceRisen >= 0.0f)
	{
		Minion->RisenAtSeconds = Now - Saved.SecondsSinceRisen;
	}

	// THE ARMY MARK BEFORE THE HEALTH, because a mark that keeps health live rewrites the maximum from its figures.
	if (Saved.bHasArmyMark)
	{
		if (UCataclysmArmyMark* Mark = UCataclysmArmyMark::On(Minion))
		{
			Mark->bRaisedFromTheDead = Saved.bRaisedFromTheDead;
			Mark->bHealthKeptLive = Saved.bHealthKeptLive;
			Mark->TypeHealth = Saved.TypeHealth;
			Mark->HealthFromRows = Saved.HealthFromRows;
			Mark->HealthShare = Saved.HealthShare;
			Mark->DamageShare = Saved.DamageShare;
			Mark->RaisedAtRarityStep = Saved.RaisedAtRarityStep;
			Mark->ReserveSharedBetween = Saved.ReserveSharedBetween;
		}
	}

	// THE MAXIMUMS FIRST, then the health, as a thrall's: the vital set clamps health to its maximum.
	MaximumsInto(*Minion, Saved.MaxHealth, Saved.MaxEnergyShield);
	float Mana = 0.0f;
	VitalsInto(*Minion, Saved.Health, Mana, Saved.EnergyShield);
	Minion->SpawnedMaxHealth = Saved.SpawnedMaxHealth;

	// THE RESERVE, WRITTEN STRAIGHT ON: `UCataclysmCommand::HoldReserve` would spend again under Bound Offering.
	Minion->ReservedFervour = Saved.ReservedFervour;
	Minion->ExtraReservedFervour = Saved.ExtraReservedFervour;

	// AND BACK IN THE LIST OF THE SKILL THAT MADE IT, when the player holds that skill.
	if (UCataclysmSkillTemplate* Maker = HeldSkillOfRow(Player, Saved.SummoningSkillRow))
	{
		if (UCataclysmSummonSkill* Summoner = Cast<UCataclysmSummonSkill>(Maker))
		{
			Minion->SummonedBy = Summoner;
			Summoner->Minions.Add(Minion);
		}
		else if (UCataclysmDeployableSkill* Deployer = Cast<UCataclysmDeployableSkill>(Maker))
		{
			Deployer->Deployed.Add(Minion);
		}
	}
	UCataclysmMinionBodyComponent::StandsAlready(*Minion);
	return Minion;
}

FCataclysmFloorRestored FCataclysmSaveApply::FloorInto(
	UWorld& World, const FCataclysmSavedFloor& Saved)
{
	FCataclysmFloorRestored Restored;

	// EMPTIED BY THE DUNGEON RATHER THAN HERE, since issue #1176. What a floor
	// holds is the dungeon's question, and going down a flight of stairs asks it
	// too -- `UCataclysmFloorContents` is where the one answer now lives.
	Restored.Removed = UCataclysmFloorContents::ClearTheFloor(World);

	for (const FCataclysmSavedCreature& Creature : Saved.Creatures)
	{
		if (ACataclysmEnemyCharacter* Back = CreatureInto(World, Creature))
		{
			Restored.Spawned.Emplace(Back, static_cast<int32>(&Creature - Saved.Creatures.GetData()));
			++Restored.Creatures;
		}
		else
		{
			++Restored.Refused;
		}
	}

	for (const FCataclysmSavedGroundItem& Drop : Saved.GroundItems)
	{
		if (GroundItemInto(World, Drop))
		{
			++Restored.GroundItems;
		}
		else
		{
			++Restored.Refused;
		}
	}

	// THE CHARACTER IS MOVED, NOT SPAWNED. It is already in the world -- it is
	// the thing the player is driving -- so a placement puts it back where it
	// was rather than making a second one.
	//
	// SOLO PLAY IS WHAT EXISTS, so the first placement is applied to the one
	// character. Co-operative play will have to match each placement to the
	// character record its identifier names, which is why the record holds an
	// array and an identifier rather than one position.
	for (TActorIterator<ACataclysmPlayerCharacter> It(&World); It; ++It)
	{
		ACataclysmPlayerCharacter* Character = *It;
		if (!IsValid(Character) || Restored.Characters >= Saved.Characters.Num())
		{
			continue;
		}

		if (PlacementInto(*Character, Saved.Characters[Restored.Characters]))
		{
			++Restored.Characters;
		}
		else
		{
			++Restored.Refused;
		}
	}

	return Restored;
}

bool FCataclysmSaveApply::RunInto(const UCataclysmRunSave& Record, UCataclysmEmpireRun& Run, FString& OutWhy)
{
	// REFUSED BEFORE ANYTHING IS TOUCHED. A record that cannot be put back whole
	// is not put back in part: the run a caller handed over stays as it was.
	if (Record.Cities.Num() != UCataclysmEmpireMap::CityCount)
	{
		OutWhy = FString::Printf(TEXT("the record holds %d cities and the map has %d"),
								 Record.Cities.Num(), UCataclysmEmpireMap::CityCount);
		return false;
	}
	for (int32 Index = 0; Index < Record.Cities.Num(); ++Index)
	{
		if (Record.Cities[Index].CityId != Index)
		{
			OutWhy = FString::Printf(TEXT("the record's city at %d says it is city %d"),
									 Index, Record.Cities[Index].CityId);
			return false;
		}
	}
	if (!UCataclysmEmpireRun::DungeonsAgreeWithTimers(Record.Dungeons, Record.DungeonTimers, OutWhy))
	{
		return false;
	}

	// THE POOL, AS `UCataclysmGameInstance::BeginEmpireRun` FILLS IT, before
	// `Begin`, which does not clear it. The empire module cannot load the table.
	Run.ModifierPool = UCataclysmDungeonModifierTable::LoadPool();

	// THE RUN'S OWN OBJECTS, built by `Begin` with the record's mode, rung and
	// tier. Everything it draws from the seed of 0 is written over below.
	Run.Begin(0, Record.SurgeMode, Record.SurgeLethalityRung, Record.DifficultyTier);

	// AND WHETHER WHAT THE PLAYER OWNS OPENS WITH THAT TIER. A record written before 2026-12-30 holds none and reads
	// false: its run keeps everything open (`UCataclysmEmpireRun::OpenTier`).
	Run.bOpensWithTheTier = Record.bOpensWithTheTier;

	// AND THE RUN'S COUNT OF ITS GOLD: what it earned and still holds, and what it used of the gold of earlier runs. A
	// record written before 2026-12-30 holds neither and reads 0 for both. Never below nought, whatever a file says.
	Run.GoldOfThisRun = FMath::Max<int64>(0, Record.GoldOfThisRun);
	Run.EarlierGoldUsed = FMath::Max<int64>(0, Record.EarlierGoldUsed);

	// THE CITIES: each saved field onto the rebuilt map, by id.
	Run.Map->UpgradeSlots = Record.CityUpgradeSlots;
	for (const FCataclysmCity& Saved : Record.Cities)
	{
		FCataclysmCity* City = Run.Map->FindMutable(Saved.CityId);
		City->MaxDefence = Saved.MaxDefence;
		City->MaxPopulation = Saved.MaxPopulation;
		City->Defence = Saved.Defence;
		City->Population = Saved.Population;
		City->bFallen = Saved.bFallen;
		City->bDoomed = Saved.bDoomed;
		City->bErased = Saved.bErased;
		City->bTookSurgeDamage = Saved.bTookSurgeDamage;
		City->bBailedOut = Saved.bBailedOut; // Economic Bailout's once a run. Issue #2741 slice 9.
		City->VoidStacks = Saved.VoidStacks;
		City->LeftEdict = Saved.LeftEdict;
		City->LeftEdictUntilDay = Saved.LeftEdictUntilDay;
		City->Upgrades = Saved.Upgrades;
		// AND WHAT IT IS BUILDING, with the days left on it, run record version 13. Issue #2825.
		City->Building = Saved.Building;
		// WHAT EACH DOES IS ITS ROW'S, READ NOW, and only which it is and how far it has come are the save's: three rows do
		// something else since 2027-01-01, and a city that holds one of them has the new effect. A row the table no longer has
		// keeps what the save says.
		for (TArray<FCataclysmCityUpgrade>* Held : {&City->Upgrades, &City->Building})
		{
			for (FCataclysmCityUpgrade& Upgrade : *Held)
			{
				const FCataclysmCityUpgrade Now = UCataclysmCityUpgradeMapping::MakeAtTier(Upgrade.RowName, Upgrade.Tier);
				if (Now.Effect != ECataclysmCityUpgradeEffect::None)
				{
					Upgrade.Effect = Now.Effect;
					Upgrade.Value = Now.Value;
					Upgrade.IntervalDays = Now.IntervalDays;
				}
			}
		}
	}

	// THE CLOCK, THE DUNGEONS AND THE DAYS OWED.
	Run.Clock->Day = Record.Day;
	Run.Clock->PartialDay = Record.PartialDay;
	Run.Clock->CurrentDungeonId = Record.CurrentDungeonId;
	Run.Clock->Timers = Record.DungeonTimers;
	Run.Dungeons = Record.Dungeons;

	// A QUEST DUNGEON OF WAR MADE BEFORE 2027-01-01, of 20 floors or more, IS GIVEN THE SIEGE'S EIGHT, as a Hollow is given its four
	// below. BEFORE ITS MODIFIERS ARE ASKED, for some cannot work in the siege; after the cities and the clock, which it reads.
	for (const int32 SiegeId : Run.GiveOldSiegesEightFloors())
	{
		const FCataclysmDungeon* Now = Run.FindDungeon(SiegeId);
		UE_LOG(LogCataclysm, Log,
			   TEXT("Save: War's Quest dungeon %d was saved with the floors it had before 2027-01-01. It is a siege of %d now, "
					"and %.0f days until it bites."),
			   SiegeId, Now->Floors, Run.Clock->DaysUntilResolveFor(SiegeId));
	}
	if (const int32 Dropped = Run.DropModifiersThatCannotWork(); Dropped > 0)
	{
		UE_LOG(LogCataclysm, Log, TEXT("The saved dungeons carried %d modifiers that cannot work in them; they are gone."), Dropped);
	}
	Run.OwedDays = Record.DaysOwed;

	// THE SCHEDULER. Its mode and rung came through `Begin`.
	Run.Surges->SurgeIndex = Record.SurgeIndex;
	Run.Surges->SurgesFired = Record.SurgesFired;
	Run.Surges->NextSurgeDay = Record.NextSurgeDay;
	Run.Surges->LastSurgeDay = Record.LastSurgeDay;

	// THE STREAMS, FROM WHERE EACH HAD GOT TO, and the Corrupted Stalker's seed.
	Run.Stream.Initialize(Record.RandomStreamSeed);
	Run.CataclysmStream.Initialize(Record.CataclysmStreamSeed);
	Run.ModifierStream.Initialize(Record.ModifierStreamSeed);
	Run.CorruptedStalkerSeed = Record.CorruptedStalkerSeed;
	// AND THE MASK ON ITS DUNGEONS' WALK SEEDS, so a dungeon walked after a load carves the floors it did before it.
	// Issue #2749 (B10).
	Run.WalkSeedMask = Record.WalkSeedMask;

	// WHAT THE PLAYER HAS ACHIEVED (#1374) AND WHAT THE RUN IS (#1471). The
	// objectives by Cataclysm REPLACE the keys `Begin` drew from the seed of 0;
	// they are not added into them. The tier came through `Begin`.
	Run.QuestObjectives = Record.QuestObjectives;
	Run.QuestObjectivesByCataclysm = Record.QuestObjectivesByCataclysm;
	Run.BasicDungeonsCleared = Record.BasicDungeonsCleared;
	Run.DungeonsCleared = Record.DungeonsCleared;
	Run.DungeonsDetonated = Record.DungeonsDetonated;
	Run.QuestHits = Record.QuestHits;
	Run.SurgesFromEmptyBoard = Record.SurgesFromEmptyBoard;
	// AND WHAT THE EMPIRE UPGRADE TREE'S EVENT RULES COUNT. Issue #2741 slice 3b, run record version 9.
	Run.ClearsSinceLastSurge = Record.ClearsSinceLastSurge;
	Run.CitiesReclaimed = Record.CitiesReclaimed;
	Run.ReclaimedCityIds = Record.ReclaimedCityIds;
	Run.bSanctuaryLastStandSpent = Record.bSanctuaryLastStandSpent;
	// AND SCOUT PARTIES' AND BRIBERY'S, run record version 15. Issue #2741 slice 9.
	Run.BonusDungeonsCleared = Record.BonusDungeonsCleared;
	Run.bBribedThisSurge = Record.bBribedThisSurge;
	// AND WHETHER THE CLEANSE HAS BEEN BOUGHT, run record version 16. Issue #2838.
	Run.bCleanseBoughtThisRun = Record.bCleanseBoughtThisRun;
	// AND RELENTLESS PURSUIT'S CLEARS IN A ROW, run record version 11. Issue #2741 slice 5b.
	Run.ClearsSinceLastDeath = Record.ClearsSinceLastDeath;
	Run.bPopulationFellBelowHalf = Record.bPopulationFellBelowHalf;
	Run.NextDungeonId = Record.NextDungeonId;
	Run.LastHitDay = Record.LastHitDay;
	Run.LastHitCityId = Record.LastHitCityId;
	Run.bLastHitWasAQuestTimer = Record.bLastHitWasAQuestTimer;
	Run.LastMoveDay = Record.LastMoveDay;
	Run.LastMoveFromCityId = Record.LastMoveFromCityId;
	Run.LastMoveToCityId = Record.LastMoveToCityId;
	// WHAT THE LAST DEATH COST, since run record version 3 (issue #41, 2026-11-02), so a restored run shows its line.
	Run.LastDeathDay = Record.LastDeathDay;
	Run.LastDeathDungeonName = Record.LastDeathDungeonName;
	Run.LastDeathWalkDays = Record.LastDeathWalkDays;
	Run.LastDeathDaysCost = Record.LastDeathDaysCost;
	Run.LastDeathFallenCityIds = Record.LastDeathFallenCityIds;
	Run.LastDeathCityTook = Record.LastDeathCityTook;
	// THE CATACLYSM BOSS DUNGEON, since run record version 4 (issue #1324 slice 6b, 2026-11-02), so a restored run that
	// had opened it does not open a second, and its depth is the floors it rolled plus the ordinary dungeons above.
	Run.bCataclysmDungeonOpened = Record.bCataclysmDungeonOpened;
	Run.CataclysmDungeonOpenedDay = Record.CataclysmDungeonOpenedDay;
	Run.CataclysmDungeonBaseFloors = Record.CataclysmDungeonBaseFloors;
	// THE WIN OF THE RUN BEFORE THIS ONE, since run record version 5 (issue #1324 slice 6e, 2026-11-03), so a restored
	// run still shows the win line it began with. `NoteLastRunWon` is the one writer of the four.
	Run.NoteLastRunWon(Record.LastRunWonDay, Record.LastRunWonTier, Record.LastRunWonCataclysm,
					   Record.LastRunWonPassivePoints);
	// AND THE LOSS OF THE RUN BEFORE THIS ONE, issue #3034, so a restored run still shows the lost-run line it began
	// with. `NoteLastRunLost` is the one writer of them, whether it was the corrupted double and where (#2693) included.
	Run.NoteLastRunLost(Record.LastRunLostDay, Record.LastRunLostTier, Record.LastRunLostArena,
						Record.LastRunLostArenas, Record.bLastRunLostToTheDouble, Record.LastRunLostDungeon);
	// THE LAST DEFEAT'S AWARD AND THE LAST CLEAR, since run record version 6 (issue #2733 slice 3, 2026-11-17), so the
	// map a walk's end returns to shows the "+x" and the clear line: the return is a load. `NoteClear` is the one
	// writer of the clear's three.
	Run.LastEmpirePointsAwarded = Record.LastEmpirePointsAwarded;
	Run.NoteClear(Record.LastClearDay, Record.LastClearDungeonName, Record.LastClearWalkDays);
	Run.LastClearWeakenedTheBossOf = Record.LastClearWeakenedTheBossOf;
	Run.LastDaysAway = Record.LastDaysAway;
	Run.ActiveCataclysms = Record.ActiveCataclysms;
	Run.StoppedCataclysms = Record.StoppedCataclysms; // Empty from a file written before 2026-12-09.

	// THE BOSS DUNGEON'S CONTRIBUTIONS AND ARENAS, issue #3037 slice S2, AND THE CONVERSION OF A FILE WRITTEN BEFORE
	// THEM. No version was raised for either, by the save rule of 2026-12-04, so a file without them is converted
	// here, after `ActiveCataclysms` and `Dungeons` are in place, and the new shape reaches disk at the next ordinary
	// save (`docs/Save_System_Design.md` rule 6: nothing is written back on a read). Both steps leave a record already
	// in the new shape as it is.
	//
	// (a) ONE CONTRIBUTION FOR EVERY ORDINARY DUNGEON DEFEATED THAT THE FILE DOES NOT NAME, with no sender and no
	// sub-type: an older file counted them in `BasicDungeonsCleared` and recorded nothing else, so the fight spreads
	// them evenly over every arena (`Simulation.arena_contributions`). THOSE A QUEST DUNGEON TOOK OFF ARE NOT MISSING,
	// so they are not given back.
	Run.CataclysmContributions = Record.CataclysmContributions;
	Run.ContributionsTakenByQuests = Record.ContributionsTakenByQuests;
	Run.ContributionsOwedToQuests = Record.ContributionsOwedToQuests;
	while (Run.CataclysmContributions.Num() + Run.ContributionsTakenByQuests < Run.BasicDungeonsCleared)
	{
		Run.CataclysmContributions.Add(FCataclysmContribution());
	}

	// (b) A BOSS DUNGEON WITH NO ARENAS IS GIVEN ONE PER ACTIVE CATACLYSM, in order, as it would have opened with.
	// Its floors, walk and timer are left as they are; since slice S3 the game walks it as these arenas.
	for (FCataclysmDungeon& Standing : Run.Dungeons)
	{
		if (Standing.Type == ECataclysmDungeonType::Cataclysm && Standing.Arenas.Num() == 0)
		{
			Standing.Arenas = Run.ActiveCataclysms;
		}
	}

	// (c) A HOLLOW MADE BEFORE 2026-12-23, of 20 to 50 floors, IS GIVEN ITS FOUR. A no version raise as above, and a file
	// written since holds none. After the clock, the cities and the dungeons, which it reads.
	for (const int32 HollowId : Run.GiveOldHollowsFourFloors())
	{
		const FCataclysmDungeon* Now = Run.FindDungeon(HollowId);
		UE_LOG(LogCataclysm, Log,
			   TEXT("Save: Hollow %d was saved with the floors it had before 2026-12-23. It has %d now, "
					"and %.0f days until it bites."),
			   HollowId, Now->Floors, Run.Clock->DaysUntilResolveFor(HollowId));
	}

	// (d) AND EVERY DUNGEON MADE BEFORE 2027-01-01 THE DEPTH OF TODAY, but the one being walked. Again no version raise.
	const TArray<int32> Shortened = Run.GiveOldDungeonsTodaysDepth();
	for (const int32 DungeonId : Shortened)
	{
		UE_LOG(LogCataclysm, Log, TEXT("Save: dungeon %d was made before 2027-01-01. It has %d floors now, and %.0f days left."),
			   DungeonId, Run.FindDungeon(DungeonId)->Floors, Run.Clock->DaysUntilResolveFor(DungeonId));
	}

	OutWhy.Reset();
	return true;
}

bool FCataclysmSaveApply::CharacterInto(const UCataclysmCharacterSave& Record, ACataclysmPlayerCharacter& Character,
										int32& OutSkillsRefused, FString& OutWhy)
{
	OutSkillsRefused = 0;

	// REFUSED BEFORE ANYTHING IS TOUCHED, as `RunInto` refuses: a record that
	// cannot be put back whole is not put back in part.
	ACataclysmPlayerState* State = Character.GetPlayerState<ACataclysmPlayerState>();
	UCataclysmInventoryComponent* Inventory = Character.GetInventory();
	UCataclysmEquipmentComponent* Equipment = Character.GetEquipment();
	if (!State || !Inventory || !Equipment)
	{
		OutWhy = TEXT("the character has no player state, inventory or equipment to restore into");
		return false;
	}
	TArray<TPair<ECataclysmGearSlot, FCataclysmItem>> Worn;
	TSet<ECataclysmGearSlot> Named;
	for (const FCataclysmWornItem& Saved : Record.WornGear)
	{
		if (static_cast<int32>(Saved.Slot) >= static_cast<int32>(ECataclysmGearSlot::Count) || Named.Contains(Saved.Slot))
		{
			OutWhy = FString::Printf(TEXT("the record names worn slot %d, which does not exist or is named twice"),
									 static_cast<int32>(Saved.Slot));
			return false;
		}
		Named.Add(Saved.Slot);
		Worn.Add(TPair<ECataclysmGearSlot, FCataclysmItem>(Saved.Slot, Saved.Item));
	}

	// THE LEVEL, THE EXPERIENCE AND THE KILLS.
	State->SetLevelAndExperience(Record.Level, Record.Experience);
	State->SetLifetimeKills(Record.LifetimeKills);

	// THE CREATION CHOICE, when one was made. It refreshes the stat line on the
	// gear possession put on; the gear below replaces that.
	if (!Record.StartingWeaponType.IsNone() || !Record.StartingDamageType.IsNone())
	{
		State->SetCreationChoice(Record.StartingWeaponType, Record.StartingDamageType);
	}

	// THE LOOK, brought into its limits; a record written before it existed holds the middle man. The standing character wears it.
	State->SetLook(Record.Look); // A load's: the character's look.

	// THE NAME AND PARTITION, as the record holds them, so the next save writes them back. Select-screen step 1 (#753).
	State->SetIdentity(Record.CharacterName, Record.Partition); // A load's: the name and partition.
	State->SetDifficultyTier(Record.DifficultyTier); // A load's: the character's tier. Issue #1472.
	State->SetCataclysmOrderSeed(Record.CataclysmOrderSeed); // A load's: the character's draw. Issue #1324 slice 6a.
	State->SetOwnGold(Record.Gold); // A load's: a Solo Self-Found character's own gold. Issue #2742.
	State->SetOwnGoldOwed(Record.GoldOwed, Record.GoldOwedEachDay); // And its own debt. Issue #2741 slice 6e.
	State->SetOwnGoldSpentOnCityUpgrades(Record.GoldSpentOnCityUpgrades); // And Reinvestment's count. Slice 9.
	State->SetOwnGoldSpentAtTheForge(Record.GoldSpentAtTheForge); // And Treasury Synergy's. #47 slice F6a.
	State->SetOwnLearnedAffixTiers(Record.LearnedAffixTiers); // And its own learned affixes. Issue #2919.
	State->SetOwnLearnedEnchantments(Record.LearnedEnchantments); // And its own learned enchantments (slice 4).
	// The merchant's stock, its tier and its seed (crafting slice 5).
	State->SetMerchantStock(Record.MerchantStock, Record.MerchantStockTier, Record.MerchantStockSeed);
	State->SetMerchantBuyBack(Record.MerchantBuyBack); // And the recent sales it can sell back.
	// A load's: a Solo Self-Found character's own empire upgrade points and tree. Issue #2741 slice 1c.
	State->SetOwnEmpireTree(Record.PrivateEmpireUpgradePoints, Record.PrivateEmpireTree);
	// And its free respecs: 1 from a file saved before 2026-12-30, which does not hold the field.
	State->SetOwnFreeEmpireTreeRespecs(Record.PrivateFreeEmpireTreeRespecs);
	// And one again for a tree saved before 2027-01-01, whose changed nodes do something else now.
	int32 NodesMade = Record.PrivateEmpireTreeNodesMade;
	UCataclysmEmpireTree::GiveAFreeRespecForOlderNodes(NodesMade, State->EditOwnFreeEmpireTreeRespecs());
	// And a retired node's points back to its bank, free (the coordinating session, 2026-12-06).
	UCataclysmEmpireTree::ReturnPointsOfRetiredNodes(UCataclysmEmpireTree::LoadNodeTable(), State->EditOwnEmpireTree(),
													 State->EditOwnEmpireUpgradePoints());
	if (Record.bMarkedByConsumption) // A load's: the Consumption mark. Issue #2688.
	{
		State->MarkByConsumption();
		State->SetConsumptionBuild(Record.ConsumptionBuild); // A load's: the build captured at the crossing (O4).
	}
	else
	{
		State->ClearConsumptionMark();
	}

	// THE ATTRIBUTE POINTS, AS SPENT.
	State->RestoreSpentAttributePoints(Record.SpentAttributePoints);
	// AND THOSE THE MAW ATE.
	State->RestoreEatenAttributePoints(Record.EatenAttributePoints);

	// AND EACH SKILL'S EXPERIENCE, kept for a skill whose weapon is off as its choice is. Issue #2764. Its level is read
	// from this and the character's level whenever it is asked, so nothing else is put back.
	State->RestoreSkillExperience(Record.SkillExperience);

	// THE WORN GEAR AND THE BAG, EACH IN ITS SAVED PLACE. The bag replaces the
	// weapon possession put into it when the creation choice swapped weapons.
	Equipment->RestoreWornGear(Worn);

	// A MARK FROM THE LIMITS BEFORE 2026-12-30 GOES, ONCE, when the gear just put back is under the limit of today: the hunt
	// reads the mark and not the residue. Only for a record no save has written since; every later mark is taken off by the
	// double's death alone (the owner's rule O1). `UCataclysmCharacterSave::bMarkIsOfTheLimitsOf20261230`.
	if (State->IsMarkedByConsumption() && !Record.bMarkIsOfTheLimitsOf20261230)
	{
		const float Residue = UCataclysmWearing::CountedWornResidue(Equipment, Equipment->WornResidue());
		const float Limit = UCataclysmEquipmentComponent::ConsumptionThresholdFor(State->GetDifficultyTier());
		if (Residue < Limit)
		{
			State->ClearConsumptionMark();
			UE_LOG(LogCataclysm, Log, TEXT("Consumption mark of the old limits taken off: worn residue %.0f of %.0f."),
				   Residue, Limit);
		}
	}

	// THE TWO TABS FIRST (#2849, record version 16), because `RestoreSlots` adds to them any stack a saved gear slot
	// still holds, and `RestoreStacks` empties them before it fills them.
	Inventory->RestoreStacks(Record.CarriedMaterials, Record.CarriedGems);
	Inventory->RestoreSlots(Record.CarriedSlots);

	// THE PASSIVE ALLOCATION, THE BOSSES AND THE FIGURE, after the gear, and not
	// computed again. A NODE THE TREE NO LONGER HAS IS FORGOTTEN, WHICH RETURNS ITS POINTS: the Shadow's Sidestep, the
	// Shadow tree's slice S3 (2026-12-20), as the empire tree's retired nodes are below.
	FCataclysmPassiveAllocation Allocation = Record.PassiveAllocation;
	UCataclysmPassiveTree::ReturnPointsOfRetiredNodes(UCataclysmPassiveTree::LoadNodeTable(), Allocation);
	State->RestorePassiveAllocation(Allocation, Record.DefeatedCataclysmBosses,
									Record.PassivePointsAnAllocationWasHandedWith);

	// THE SKILL CHOICES AND THE REMEMBERED DEFAULTS, AS DATA, BEFORE THE ANNOUNCEMENT, so its one fill reads both
	// (issue #837 slice 1). Checked against the skill table and not the pool worn now: a choice whose weapon was off
	// at saving is kept (the owner's Q7 of 2026-11-24), as it is kept in play (Q5 of 2026-10-25).
	State->RestoreSkillChoices(Record.SkillAssignment, Record.RememberedDefaults,
							   UCataclysmWeaponSkills::LoadGeneratedTable(), OutSkillsRefused);
	// AND THE BASIC ATTACK'S WEAPON, the skills page item (version 19), as data for the same fill. Not checked against
	// the weapons worn now: a choice whose weapon is off is kept, and the fill falls back while it is.
	State->SetBasicAttackWeaponType(Record.BasicAttackWeaponType);

	// ONE ANNOUNCEMENT, NOW THAT EVERYTHING IS BACK: the stat line, the second
	// two-handed weapon's permission, and the skill slots from the worn weapons, the choices and the defaults.
	Equipment->AnnounceRestored();

	OutWhy.Reset();
	return true;
}
