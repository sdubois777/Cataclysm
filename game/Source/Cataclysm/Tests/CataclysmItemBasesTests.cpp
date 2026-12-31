// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Items/CataclysmWhipRope.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The 130 item bases. The owner, 2026-12-25: "We also need 4-6 different bases for each type of item that comes with
 * different affixes so bases will matter when gearing." And to the page of all 126 on 2026-12-30: "Yes, all three".
 * The Casque, the Shawl, the Wrappings and the Footwraps are the four they approved that evening: "ok, your
 * recommendations on the bases work for me".
 *
 * THE TABLE BELOW IS THAT PAGE AND THOSE FOUR, typed out: every base's name and its one or two built-in stats as the
 * page shows them, at +0 and at +10, a two-handed weapon's with its doubling counted. So nothing here is worked out
 * from the data it checks: `game/Data/ItemBases.csv` states a +0 figure, the game upgrades it, and these tests hold
 * what a player wears to what the owner read.
 *
 * WHAT THE GAME READS, NOT THE FILE. Every test here asks `UCataclysmItemModifiers::LoadBaseTable`, the table asset the
 * game loads. An asset made before the 130 rows fails the first test by its row count, which says to make the assets
 * again (`tools/generate_datatable_assets.py`).
 */
namespace CataclysmItemBasesTest
{
	/** One built-in stat as the page shows it. `Stat` is null where a base has no second one. */
	struct FBuiltIn
	{
		const TCHAR* Stat = nullptr;
		bool bIncreased = false;
		int32 AtNought = 0;
		int32 AtTen = 0;
	};

	/** One base of the page: its row in the table, the name a player reads, and what is built in. */
	struct FApproved
	{
		const TCHAR* Row = nullptr;
		const TCHAR* Name = nullptr;
		FBuiltIn First;
		FBuiltIn Second;
	};

	const TArray<FApproved>& Approved()
	{
		static const TArray<FApproved> Rows = {
			{TEXT("Head_Helm"), TEXT("Helm"), {TEXT("armor"), false, 80, 200}, {}},
			{TEXT("Head_Hood"), TEXT("Hood"), {TEXT("evasion"), false, 2, 5}, {}},
			{TEXT("Head_Circlet"), TEXT("Circlet"), {TEXT("max_energy_shield"), false, 22, 55}, {TEXT("energy_shield_regen"), false, 4, 10}},
			{TEXT("Head_Visage"), TEXT("Visage"), {TEXT("max_health"), false, 28, 70}, {TEXT("crowd_control_resistance"), false, 2, 5}},
			{TEXT("Head_Diadem"), TEXT("Diadem"), {TEXT("cooldown_reduction"), false, 3, 8}, {TEXT("max_mana"), false, 10, 25}},
			{TEXT("Head_Casque"), TEXT("Casque"), {TEXT("armor"), false, 40, 100}, {TEXT("max_health"), false, 14, 35}},
			{TEXT("Chest_Cuirass"), TEXT("Cuirass"), {TEXT("armor"), false, 176, 440}, {}},
			{TEXT("Chest_Jerkin"), TEXT("Jerkin"), {TEXT("evasion"), false, 3, 8}, {}},
			{TEXT("Chest_Vestment"), TEXT("Vestment"), {TEXT("max_energy_shield"), false, 48, 120}, {TEXT("energy_shield_regen"), false, 10, 25}},
			{TEXT("Chest_Hauberk"), TEXT("Hauberk"), {TEXT("max_health"), false, 72, 180}, {}},
			{TEXT("Chest_Carapace"), TEXT("Carapace"), {TEXT("armor"), false, 88, 220}, {TEXT("max_health"), false, 36, 90}},
			{TEXT("Chest_Bonecoat"), TEXT("Bonecoat"), {TEXT("max_health"), false, 36, 90}, {TEXT("minion_health"), true, 6, 15}},
			{TEXT("Shoulders_Pauldrons"), TEXT("Pauldrons"), {TEXT("armor"), false, 66, 165}, {}},
			{TEXT("Shoulders_Mantle"), TEXT("Mantle"), {TEXT("evasion"), false, 2, 5}, {}},
			{TEXT("Shoulders_Epaulets"), TEXT("Epaulets"), {TEXT("health_regen"), false, 3, 8}, {}},
			{TEXT("Shoulders_Spaulders"), TEXT("Spaulders"), {TEXT("retaliation"), false, 4, 10}, {}},
			{TEXT("Shoulders_Amice"), TEXT("Amice"), {TEXT("max_energy_shield"), false, 20, 50}, {TEXT("energy_shield_regen"), false, 4, 10}},
			{TEXT("Shoulders_Shawl"), TEXT("Shawl"), {TEXT("minion_damage"), true, 10, 25}, {}},
			{TEXT("Gloves_Gauntlets"), TEXT("Gauntlets"), {TEXT("armor"), false, 52, 130}, {}},
			{TEXT("Gloves_Grips"), TEXT("Grips"), {TEXT("attack_speed"), true, 4, 10}, {}},
			{TEXT("Gloves_Handwraps"), TEXT("Handwraps"), {TEXT("crit_chance"), false, 2, 5}, {}},
			{TEXT("Gloves_Vambraces"), TEXT("Vambraces"), {TEXT("attack_damage"), false, 5, 13}, {}},
			{TEXT("Gloves_Bindings"), TEXT("Bindings"), {TEXT("minion_damage"), true, 10, 25}, {}},
			{TEXT("Gloves_Cerements"), TEXT("Cerements"), {TEXT("dot_damage"), true, 4, 10}, {}},
			{TEXT("Pants_Greaves"), TEXT("Greaves"), {TEXT("armor"), false, 100, 250}, {}},
			{TEXT("Pants_Leggings"), TEXT("Leggings"), {TEXT("evasion"), false, 2, 5}, {}},
			{TEXT("Pants_Kilt"), TEXT("Kilt"), {TEXT("max_health"), false, 52, 130}, {}},
			{TEXT("Pants_Trousers"), TEXT("Trousers"), {TEXT("max_energy_shield"), false, 26, 65}, {TEXT("energy_shield_regen"), false, 5, 13}},
			{TEXT("Pants_Faulds"), TEXT("Faulds"), {TEXT("damage_reduction"), false, 2, 5}, {}},
			{TEXT("Pants_Wrappings"), TEXT("Wrappings"), {TEXT("max_health"), false, 26, 65}, {TEXT("minion_health"), true, 6, 15}},
			{TEXT("Boots_Sabatons"), TEXT("Sabatons"), {TEXT("armor"), false, 58, 145}, {TEXT("movement_speed"), true, 2, 5}},
			{TEXT("Boots_Treads"), TEXT("Treads"), {TEXT("movement_speed"), true, 5, 13}, {}},
			{TEXT("Boots_Striders"), TEXT("Striders"), {TEXT("evasion"), false, 1, 3}, {TEXT("movement_speed"), true, 3, 8}},
			{TEXT("Boots_Sollerets"), TEXT("Sollerets"), {TEXT("max_health"), false, 32, 80}, {TEXT("movement_speed"), true, 2, 5}},
			{TEXT("Boots_Slippers"), TEXT("Slippers"), {TEXT("max_mana"), false, 16, 40}, {TEXT("movement_speed"), true, 3, 8}},
			{TEXT("Boots_Footwraps"), TEXT("Footwraps"), {TEXT("movement_speed"), true, 2, 5}, {TEXT("minion_attack_speed"), true, 3, 8}},
			{TEXT("Belt_Girdle"), TEXT("Girdle"), {TEXT("max_health"), false, 52, 130}, {}},
			{TEXT("Belt_Sash"), TEXT("Sash"), {TEXT("max_mana"), false, 24, 60}, {}},
			{TEXT("Belt_Cord"), TEXT("Cord"), {TEXT("health_regen"), false, 4, 10}, {}},
			{TEXT("Belt_Cinch"), TEXT("Cinch"), {TEXT("armor"), false, 60, 150}, {}},
			{TEXT("Belt_Baldric"), TEXT("Baldric"), {TEXT("block_chance"), false, 3, 8}, {}},
			{TEXT("Belt_Purse"), TEXT("Purse"), {TEXT("magic_find"), false, 6, 15}, {}},
			{TEXT("Ring_Band"), TEXT("Band"), {TEXT("attack_damage"), false, 4, 10}, {}},
			{TEXT("Ring_Signet"), TEXT("Signet"), {TEXT("crit_multiplier"), false, 6, 15}, {}},
			{TEXT("Ring_Loop"), TEXT("Loop"), {TEXT("max_health"), false, 24, 60}, {}},
			{TEXT("Ring_Circle"), TEXT("Circle"), {TEXT("max_mana"), false, 12, 30}, {TEXT("mana_regen"), false, 1, 3}},
			{TEXT("Ring_Coil"), TEXT("Coil"), {TEXT("minion_damage"), true, 8, 20}, {}},
			{TEXT("Ring_Halo"), TEXT("Halo"), {TEXT("max_energy_shield"), false, 16, 40}, {TEXT("energy_shield_regen"), false, 3, 8}},
			{TEXT("Necklace_Amulet"), TEXT("Amulet"), {TEXT("max_mana"), false, 24, 60}, {}},
			{TEXT("Necklace_Pendant"), TEXT("Pendant"), {TEXT("crit_chance"), false, 2, 5}, {}},
			{TEXT("Necklace_Torc"), TEXT("Torc"), {TEXT("max_health"), false, 38, 95}, {}},
			{TEXT("Necklace_Locket"), TEXT("Locket"), {TEXT("max_energy_shield"), false, 22, 55}, {TEXT("energy_shield_regen"), false, 4, 10}},
			{TEXT("Necklace_Talisman"), TEXT("Talisman"), {TEXT("minion_attack_speed"), true, 4, 10}, {}},
			{TEXT("Necklace_Charm"), TEXT("Charm"), {TEXT("dot_duration"), true, 4, 10}, {}},
			{TEXT("Relic_Idol"), TEXT("Idol"), {TEXT("crit_multiplier"), false, 11, 28}, {}},
			{TEXT("Relic_Fetish"), TEXT("Fetish"), {TEXT("area_of_effect"), true, 4, 10}, {}},
			{TEXT("Relic_Reliquary"), TEXT("Reliquary"), {TEXT("cooldown_reduction"), false, 4, 10}, {}},
			{TEXT("Relic_Effigy"), TEXT("Effigy"), {TEXT("dot_frequency"), true, 4, 10}, {}},
			{TEXT("Relic_Totem"), TEXT("Totem"), {TEXT("minion_damage"), true, 14, 35}, {}},
			{TEXT("Relic_Codex"), TEXT("Codex"), {TEXT("spell_damage"), true, 14, 35}, {}},
			{TEXT("Weapon_Sword"), TEXT("Sword"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("attack_speed"), true, 2, 5}},
			{TEXT("Weapon_Sword_Broadsword"), TEXT("Broadsword"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("area_of_effect"), true, 3, 8}},
			{TEXT("Weapon_Sword_Falchion"), TEXT("Falchion"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("crit_multiplier"), false, 4, 10}},
			{TEXT("Weapon_Sword_Flayer"), TEXT("Flayer"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("dot_damage"), true, 3, 8}},
			{TEXT("Weapon_Sword_Rune_Sword"), TEXT("Rune Sword"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("cooldown_reduction"), false, 2, 5}},
			{TEXT("Weapon_Dagger"), TEXT("Dagger"), {TEXT("attack_damage"), false, 10, 25}, {TEXT("crit_chance"), false, 3, 8}},
			{TEXT("Weapon_Dagger_Stiletto"), TEXT("Stiletto"), {TEXT("attack_damage"), false, 10, 25}, {TEXT("penetration"), false, 2, 5}},
			{TEXT("Weapon_Dagger_Kris"), TEXT("Kris"), {TEXT("attack_damage"), false, 10, 25}, {TEXT("dot_damage"), true, 6, 15}},
			{TEXT("Weapon_Dagger_Dirk"), TEXT("Dirk"), {TEXT("attack_damage"), false, 10, 25}, {TEXT("attack_speed"), true, 4, 10}},
			{TEXT("Weapon_Dagger_Athame"), TEXT("Athame"), {TEXT("attack_damage"), false, 10, 25}, {TEXT("cooldown_reduction"), false, 4, 10}},
			{TEXT("Weapon_Axe"), TEXT("Axe"), {TEXT("attack_damage"), false, 18, 45}, {}},
			{TEXT("Weapon_Axe_Hatchet"), TEXT("Hatchet"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("attack_speed"), true, 2, 5}},
			{TEXT("Weapon_Axe_Cleaver"), TEXT("Cleaver"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("dot_damage"), true, 3, 8}},
			{TEXT("Weapon_Axe_Bearded_Axe"), TEXT("Bearded Axe"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("penetration"), false, 1, 3}},
			{TEXT("Weapon_Axe_Reaver"), TEXT("Reaver"), {TEXT("attack_damage"), false, 16, 40}, {TEXT("life_leech"), false, 1, 3}},
			{TEXT("Weapon_Fist"), TEXT("Fist"), {TEXT("attack_damage"), false, 12, 30}, {TEXT("attack_speed"), true, 4, 10}},
			{TEXT("Weapon_Fist_Knuckles"), TEXT("Knuckles"), {TEXT("attack_damage"), false, 12, 30}, {TEXT("crit_multiplier"), false, 8, 20}},
			{TEXT("Weapon_Fist_Claws"), TEXT("Claws"), {TEXT("attack_damage"), false, 12, 30}, {TEXT("dot_damage"), true, 5, 13}},
			{TEXT("Weapon_Fist_Cestus"), TEXT("Cestus"), {TEXT("attack_damage"), false, 12, 30}, {TEXT("area_of_effect"), true, 4, 10}},
			{TEXT("Weapon_Fist_Blood_Wraps"), TEXT("Blood Wraps"), {TEXT("attack_damage"), false, 12, 30}, {TEXT("life_leech"), false, 1, 3}},
			{TEXT("Weapon_Wand"), TEXT("Wand"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("spell_damage"), true, 7, 18}},
			{TEXT("Weapon_Wand_Bone_Wand"), TEXT("Bone Wand"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("minion_damage"), true, 8, 20}},
			{TEXT("Weapon_Wand_Focus_Wand"), TEXT("Focus Wand"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("crit_multiplier"), false, 8, 20}},
			{TEXT("Weapon_Wand_Ember_Wand"), TEXT("Ember Wand"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("dot_damage"), true, 5, 13}},
			{TEXT("Weapon_Wand_Siphon_Wand"), TEXT("Siphon Wand"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("mana_leech"), false, 1, 3}},
			{TEXT("Weapon_Whip"), TEXT("Whip"), {TEXT("attack_damage"), false, 13, 33}, {TEXT("area_of_effect"), true, 5, 13}},
			{TEXT("Weapon_Whip_Scourge"), TEXT("Scourge"), {TEXT("attack_damage"), false, 13, 33}, {TEXT("dot_damage"), true, 5, 13}},
			{TEXT("Weapon_Whip_Barbed_Lash"), TEXT("Barbed Lash"), {TEXT("attack_damage"), false, 13, 33}, {TEXT("life_leech"), false, 1, 3}},
			{TEXT("Weapon_Whip_Chain_Whip"), TEXT("Chain Whip"), {TEXT("attack_damage"), false, 13, 33}, {TEXT("penetration"), false, 2, 5}},
			{TEXT("Weapon_Whip_Quicklash"), TEXT("Quicklash"), {TEXT("attack_damage"), false, 13, 33}, {TEXT("attack_speed"), true, 4, 10}},
			{TEXT("Weapon_Shield"), TEXT("Shield"), {TEXT("block_chance"), false, 5, 13}, {TEXT("armor"), false, 104, 260}},
			{TEXT("Weapon_Shield_Tower_Shield"), TEXT("Tower Shield"), {TEXT("block_chance"), false, 3, 8}, {TEXT("armor"), false, 160, 400}},
			{TEXT("Weapon_Shield_Buckler"), TEXT("Buckler"), {TEXT("block_chance"), false, 4, 10}, {TEXT("evasion"), false, 3, 8}},
			{TEXT("Weapon_Shield_Spiked_Shield"), TEXT("Spiked Shield"), {TEXT("block_chance"), false, 4, 10}, {TEXT("retaliation"), false, 6, 15}},
			{TEXT("Weapon_Shield_Kite_Shield"), TEXT("Kite Shield"), {TEXT("block_chance"), false, 4, 10}, {TEXT("max_health"), false, 40, 100}},
			{TEXT("Weapon_Crossbow"), TEXT("Crossbow"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("crit_multiplier"), false, 8, 20}},
			{TEXT("Weapon_Crossbow_Repeater"), TEXT("Repeater"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("attack_speed"), true, 3, 8}},
			{TEXT("Weapon_Crossbow_Arbalest"), TEXT("Arbalest"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("penetration"), false, 2, 5}},
			{TEXT("Weapon_Crossbow_Barbed_Crossbow"), TEXT("Barbed Crossbow"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("dot_damage"), true, 5, 13}},
			{TEXT("Weapon_Crossbow_Trappers_Crossbow"), TEXT("Trapper's Crossbow"), {TEXT("attack_damage"), false, 15, 38}, {TEXT("cooldown_reduction"), false, 3, 8}},
			{TEXT("Weapon_Greatsword"), TEXT("Greatsword"), {TEXT("attack_damage"), false, 62, 155}, {}},
			{TEXT("Weapon_Greatsword_Claymore"), TEXT("Claymore"), {TEXT("attack_damage"), false, 54, 135}, {TEXT("area_of_effect"), true, 6, 15}},
			{TEXT("Weapon_Greatsword_Flamberge"), TEXT("Flamberge"), {TEXT("attack_damage"), false, 54, 135}, {TEXT("dot_damage"), true, 6, 15}},
			{TEXT("Weapon_Greatsword_Executioners_Sword"), TEXT("Executioner's Sword"), {TEXT("attack_damage"), false, 54, 135}, {TEXT("crit_multiplier"), false, 8, 20}},
			{TEXT("Weapon_Greatsword_Zweihander"), TEXT("Zweihander"), {TEXT("attack_damage"), false, 54, 135}, {TEXT("attack_speed"), true, 4, 10}},
			{TEXT("Weapon_Greataxe"), TEXT("Greataxe"), {TEXT("attack_damage"), false, 58, 145}, {TEXT("crit_multiplier"), false, 18, 45}},
			{TEXT("Weapon_Greataxe_Headsmans_Axe"), TEXT("Headsman's Axe"), {TEXT("attack_damage"), false, 58, 145}, {TEXT("penetration"), false, 4, 10}},
			{TEXT("Weapon_Greataxe_Moon_Axe"), TEXT("Moon Axe"), {TEXT("attack_damage"), false, 58, 145}, {TEXT("area_of_effect"), true, 10, 25}},
			{TEXT("Weapon_Greataxe_Bonecleaver"), TEXT("Bonecleaver"), {TEXT("attack_damage"), false, 58, 145}, {TEXT("minion_damage"), true, 16, 40}},
			{TEXT("Weapon_Greataxe_Gorefeast"), TEXT("Gorefeast"), {TEXT("attack_damage"), false, 58, 145}, {TEXT("life_leech"), false, 2, 5}},
			{TEXT("Weapon_Spear"), TEXT("Spear"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("penetration"), false, 4, 10}},
			{TEXT("Weapon_Spear_Partisan"), TEXT("Partisan"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("area_of_effect"), true, 10, 25}},
			{TEXT("Weapon_Spear_Harpoon"), TEXT("Harpoon"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("dot_damage"), true, 10, 25}},
			{TEXT("Weapon_Spear_Pike"), TEXT("Pike"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("crit_multiplier"), false, 16, 40}},
			{TEXT("Weapon_Spear_Glaive"), TEXT("Glaive"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("attack_speed"), true, 6, 15}},
			{TEXT("Weapon_Staff"), TEXT("Staff"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("spell_damage"), true, 26, 65}},
			{TEXT("Weapon_Staff_Crook"), TEXT("Crook"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("minion_damage"), true, 20, 50}},
			{TEXT("Weapon_Staff_Censer_Staff"), TEXT("Censer Staff"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("dot_damage"), true, 12, 30}},
			{TEXT("Weapon_Staff_Crosier"), TEXT("Crosier"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("area_of_effect"), true, 10, 25}},
			{TEXT("Weapon_Staff_Runestaff"), TEXT("Runestaff"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("cooldown_reduction"), false, 8, 20}},
			{TEXT("Weapon_Two_Handed_Crossbow"), TEXT("Two-Handed Crossbow"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("crit_chance"), false, 6, 15}},
			{TEXT("Weapon_Two_Handed_Crossbow_Windlass_Crossbow"), TEXT("Windlass Crossbow"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("attack_speed"), true, 6, 15}},
			{TEXT("Weapon_Two_Handed_Crossbow_Siege_Crossbow"), TEXT("Siege Crossbow"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("area_of_effect"), true, 10, 25}},
			{TEXT("Weapon_Two_Handed_Crossbow_Rampart_Crossbow"), TEXT("Rampart Crossbow"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("penetration"), false, 4, 10}},
			{TEXT("Weapon_Two_Handed_Crossbow_Wallbow"), TEXT("Wallbow"), {TEXT("attack_damage"), false, 52, 130}, {TEXT("crit_multiplier"), false, 16, 40}},
			{TEXT("Weapon_Warhammer"), TEXT("Warhammer"), {TEXT("attack_damage"), false, 68, 170}, {}},
			{TEXT("Weapon_Warhammer_Maul"), TEXT("Maul"), {TEXT("attack_damage"), false, 60, 150}, {TEXT("area_of_effect"), true, 6, 15}},
			{TEXT("Weapon_Warhammer_Rams_Head"), TEXT("Ram's Head"), {TEXT("attack_damage"), false, 60, 150}, {TEXT("penetration"), false, 2, 5}},
			{TEXT("Weapon_Warhammer_Morning_Star"), TEXT("Morning Star"), {TEXT("attack_damage"), false, 60, 150}, {TEXT("dot_damage"), true, 6, 15}},
			{TEXT("Weapon_Warhammer_Bell_Hammer"), TEXT("Bell Hammer"), {TEXT("attack_damage"), false, 60, 150}, {TEXT("cooldown_reduction"), false, 4, 10}},
		};
		return Rows;
	}

	/** The 14 weapon types and the base each had before 2026-12-30, which is still the one a type stands for. */
	struct FTypeAndItsBase
	{
		const TCHAR* WeaponType;
		const TCHAR* Base;
	};

	const TArray<FTypeAndItsBase>& TypesAndTheirBases()
	{
		static const TArray<FTypeAndItsBase> Types = {
			{TEXT("Sword"), TEXT("Weapon_Sword")},
			{TEXT("Dagger"), TEXT("Weapon_Dagger")},
			{TEXT("Axe"), TEXT("Weapon_Axe")},
			{TEXT("Fist"), TEXT("Weapon_Fist")},
			{TEXT("Wand"), TEXT("Weapon_Wand")},
			{TEXT("Whip"), TEXT("Weapon_Whip")},
			{TEXT("Shield"), TEXT("Weapon_Shield")},
			{TEXT("Crossbow"), TEXT("Weapon_Crossbow")},
			{TEXT("Greatsword"), TEXT("Weapon_Greatsword")},
			{TEXT("Greataxe"), TEXT("Weapon_Greataxe")},
			{TEXT("Spear"), TEXT("Weapon_Spear")},
			{TEXT("Staff"), TEXT("Weapon_Staff")},
			{TEXT("2H Crossbow"), TEXT("Weapon_Two_Handed_Crossbow")},
			{TEXT("Warhammer"), TEXT("Weapon_Warhammer")},
		};
		return Types;
	}

	const FCataclysmItemBaseRow* RowOf(const UDataTable* Bases, FName Key)
	{
		return Bases ? Bases->FindRow<FCataclysmItemBaseRow>(Key, TEXT("CataclysmItemBasesTest"), /*bWarnIfMissing=*/false)
					 : nullptr;
	}

	FCataclysmItem Plain(const TCHAR* Base, int32 GearLevel)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = GearLevel;
		return Item;
	}

	/** An actor with the five attribute sets and an equipment component, as `CataclysmEquipmentTest::FScopedCharacter` is. */
	struct FWearer
	{
		explicit FWearer(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			check(Actor);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmPrimaryAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);

			Equipment = NewObject<UCataclysmEquipmentComponent>(Actor);
			Equipment->RegisterComponent();
		}

		~FWearer()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		FWearer(const FWearer&) = delete;
		FWearer& operator=(const FWearer&) = delete;

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/**
	 * What the character's stat line holds for a stat, in the bucket a built-in stat of this kind enters: the flat
	 * additions or the summed increases. Nought when the line has nothing for the stat. It is the pass `StatForSkill`
	 * makes, so it is what every reader of the stat is answered from.
	 */
	float HeldFor(const UCataclysmAbilitySystemComponent* AbilitySystem, const TCHAR* Stat, bool bIncreased)
	{
		FCataclysmStatBreakdown Breakdown;
		if (!AbilitySystem->StatBreakdownForSkill(FName(Stat), FGameplayTagContainer(), Breakdown))
		{
			return 0.0f;
		}
		return bIncreased ? Breakdown.SumOfIncreases : Breakdown.Flat;
	}

	/** Whether a count drawn `Rolls` times at an even chance of one in `Of` lies within six standard deviations. */
	bool IsEven(int32 Count, int32 Rolls, int32 Of)
	{
		const double Chance = 1.0 / Of;
		const double Expected = Rolls * Chance;
		const double Deviation = FMath::Sqrt(Rolls * Chance * (1.0 - Chance));
		return FMath::Abs(Count - Expected) <= 6.0 * Deviation;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemBasesTableTest,
	"Cataclysm.ItemBases.TheTableHoldsEveryApprovedBaseAndNoOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The table the game loads holds each base of the page under its row name, with the name a player reads and the page's
 * stats, and its +0 figure upgrades to the page's two numbers. And it holds no row the page does not.
 */
bool FCataclysmItemBasesTableTest::RunTest(const FString&)
{
	using namespace CataclysmItemBasesTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the item base table"), Bases))
	{
		return false;
	}
	if (!TestEqual(TEXT("**the table the game loads holds 130 bases** (make the table assets again with "
						"tools/generate_datatable_assets.py if this says 126 or 55)"),
				   Bases->GetRowMap().Num(), 130))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the page is typed out whole"), Approved().Num(), 130);

	TSet<FName> OfThePage;
	int32 Right = 0;
	for (const FApproved& Base : Approved())
	{
		OfThePage.Add(FName(Base.Row));
		const FCataclysmItemBaseRow* Row = RowOf(Bases, FName(Base.Row));
		if (!Row)
		{
			AddError(FString::Printf(TEXT("the table has no row %s (%s)"), Base.Row, Base.Name));
			continue;
		}
		const bool bTwoHanded = Row->Hands == 2;
		const FBuiltIn* const Wanted[] = {&Base.First, &Base.Second};
		const FString Stats[] = {Row->Implicit1Stat, Row->Implicit2Stat};
		const FString Kinds[] = {Row->Implicit1Kind, Row->Implicit2Kind};
		const int32 AtZero[] = {Row->Implicit1AtZero, Row->Implicit2AtZero};
		bool bRight = Row->BaseName == Base.Name;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			if (!Wanted[Index]->Stat)
			{
				bRight = bRight && Stats[Index].IsEmpty();
				continue;
			}
			bRight = bRight && Stats[Index] == Wanted[Index]->Stat
				&& Kinds[Index] == (Wanted[Index]->bIncreased ? TEXT("increased") : TEXT("flat"))
				&& FMath::IsNearlyEqual(UCataclysmItemValues::ImplicitValueAtLevel(AtZero[Index], 0, bTwoHanded),
										static_cast<float>(Wanted[Index]->AtNought))
				&& FMath::IsNearlyEqual(UCataclysmItemValues::ImplicitValueAtLevel(
											AtZero[Index], UCataclysmItemValues::MaxGearLevel, bTwoHanded),
										static_cast<float>(Wanted[Index]->AtTen));
		}
		if (!bRight)
		{
			AddError(FString::Printf(TEXT("%s is not as the page has it: named '%s'; %s %s %d at +0, %s %s %d at +0"),
									 Base.Row, *Row->BaseName, *Stats[0], *Kinds[0], AtZero[0], *Stats[1], *Kinds[1],
									 AtZero[1]));
			continue;
		}
		++Right;
	}
	TestEqual(TEXT("**every base of the page is in the table with its name, its stats and its two numbers**"), Right, 130);
	for (const TPair<FName, uint8*>& Held : Bases->GetRowMap())
	{
		TestTrue(*FString::Printf(TEXT("the table's row %s is a base of the page"), *Held.Key.ToString()),
				 OfThePage.Contains(Held.Key));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemBasesWornAloneTest,
	"Cataclysm.ItemBases.EveryBaseWornAloneGivesItsBuiltInStatsAtPlusNoughtAndPlusTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each of the 130 bases is worn alone, at +0 and at +10, by a character wearing nothing else, and each built-in stat is
 * looked for in three places:
 *
 * 1. WHAT THE ITEM GIVES (`GatherModifiers`): one line of the stat, from the base, flat or increased as the page says,
 *    worth the page's number. A two-handed weapon's is the doubled one.
 * 2. THE CHARACTER'S STAT LINE after `RefreshAttributes`: the flat additions or the summed increases of the stat are
 *    larger than a bare character's by exactly that number. This is the pass `StatForSkill` makes, which every reader
 *    of a stat is answered from, so it holds for a stat its slot never carried before: cooldown reduction on a helmet,
 *    block chance on a belt, magic find, less damage taken.
 * 3. THE READER. A stat with a gameplay attribute: on armor and jewelry the attribute is larger than the bare
 *    character's (not asked of a weapon, which changes the bases the bare hand has, and not of an increase of a base
 *    of nought). A stat with none -- the three minion stats -- is one `StatsWithNoAttribute` names, and
 *    `IncreasesForStat`, which a minion asks at its summoning and its blow, answers the number.
 */
bool FCataclysmItemBasesWornAloneTest::RunTest(const FString&)
{
	using namespace CataclysmItemBasesTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the item base table"), Bases))
	{
		return false;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FWearer Bare(World);
	Bare.Equipment->RefreshAttributes(Bare.AbilitySystem);

	const TMap<FString, FGameplayAttribute>& Attributes = UCataclysmPlayerClassStats::StatToAttribute();
	int32 Worn = 0;
	int32 Given = 0;
	int32 OnTheLine = 0;
	int32 AttributesAsked = 0;
	int32 AttributesLarger = 0;
	int32 MinionStatsAnswered = 0;
	int32 BuiltIns = 0;
	for (const FApproved& Base : Approved())
	{
		const FCataclysmItemBaseRow* Row = RowOf(Bases, FName(Base.Row));
		if (!Row)
		{
			AddError(FString::Printf(TEXT("the table has no row %s"), Base.Row));
			continue;
		}
		const bool bWeapon = Row->Slot.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase);
		for (const int32 GearLevel : {0, UCataclysmItemValues::MaxGearLevel})
		{
			FWearer Character(World);
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
			if (Character.Equipment->Equip(Plain(Base.Row, GearLevel), Removed, AlsoRemoved, Went)
				!= ECataclysmEquipResult::Equipped)
			{
				AddError(FString::Printf(TEXT("%s +%d could not be worn"), Base.Name, GearLevel));
				continue;
			}
			++Worn;
			const TMap<FName, TArray<FCataclysmStatModifier>> Gathered = Character.Equipment->GatherModifiers();
			Character.Equipment->RefreshAttributes(Character.AbilitySystem);

			for (const FBuiltIn* BuiltIn : {&Base.First, &Base.Second})
			{
				if (!BuiltIn->Stat)
				{
					continue;
				}
				++BuiltIns;
				const float Expected = static_cast<float>(GearLevel == 0 ? BuiltIn->AtNought : BuiltIn->AtTen);
				const ECataclysmStatBucket Bucket =
					BuiltIn->bIncreased ? ECataclysmStatBucket::Increased : ECataclysmStatBucket::Flat;
				const FString What = FString::Printf(TEXT("%s +%d, %s %s"), Base.Name, GearLevel,
													 BuiltIn->bIncreased ? TEXT("increased") : TEXT("flat"), BuiltIn->Stat);

				// 1. WHAT THE ITEM GIVES.
				const TArray<FCataclysmStatModifier>* Lines = Gathered.Find(FName(BuiltIn->Stat));
				const bool bGiven = Lines && Lines->Num() == 1 && (*Lines)[0].Bucket == Bucket
					&& (*Lines)[0].Source == ECataclysmModifierSource::GearImplicit
					&& FMath::IsNearlyEqual((*Lines)[0].Value, Expected, 0.001f);
				if (!bGiven)
				{
					AddError(FString::Printf(TEXT("%s: the item gives %s, the page says %.0f"), *What,
											 Lines && Lines->Num() > 0 ? *FString::SanitizeFloat((*Lines)[0].Value)
																	  : TEXT("no line of it"),
											 Expected));
				}
				Given += bGiven ? 1 : 0;

				// 2. THE CHARACTER'S STAT LINE.
				const float Held = HeldFor(Character.AbilitySystem, BuiltIn->Stat, BuiltIn->bIncreased)
					- HeldFor(Bare.AbilitySystem, BuiltIn->Stat, BuiltIn->bIncreased);
				const bool bOnTheLine = FMath::IsNearlyEqual(Held, Expected, 0.01f);
				if (!bOnTheLine)
				{
					AddError(FString::Printf(TEXT("%s: the character's stat line holds %.3f more than a bare "
												  "character's, the page says %.0f"), *What, Held, Expected));
				}
				OnTheLine += bOnTheLine ? 1 : 0;

				// 3. THE READER.
				if (const FGameplayAttribute* Attribute = Attributes.Find(FString(BuiltIn->Stat)))
				{
					const float Before = Bare.AbilitySystem->GetNumericAttribute(*Attribute);
					const float After = Character.AbilitySystem->GetNumericAttribute(*Attribute);
					if (!bWeapon && (!BuiltIn->bIncreased || Before > 0.0f))
					{
						++AttributesAsked;
						if (After > Before)
						{
							++AttributesLarger;
						}
						else
						{
							AddError(FString::Printf(TEXT("%s: the attribute is %.3f, and %.3f on a bare character"),
													 *What, After, Before));
						}
					}
				}
				else
				{
					const bool bNamed = UCataclysmPlayerClassStats::StatsWithNoAttribute().Contains(FString(BuiltIn->Stat));
					const float Answered = Character.AbilitySystem->IncreasesForStat(
						FName(BuiltIn->Stat), FGameplayTagContainer());
					const bool bAnswered = bNamed && BuiltIn->bIncreased
						&& FMath::IsNearlyEqual(Answered, Expected / 100.0f, 0.0001f);
					if (!bAnswered)
					{
						AddError(FString::Printf(TEXT("%s has no gameplay attribute, %s among the stats read without "
													  "one, and IncreasesForStat answers %.4f"), *What,
												 bNamed ? TEXT("is") : TEXT("IS NOT"), Answered));
					}
					MinionStatsAnswered += bAnswered ? 1 : 0;
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("ITEM BASES WORN ALONE: %d pieces worn; %d built-in stats, %d given by the item, %d on "
								 "the stat line; %d of %d attributes larger; %d minion stats answered"),
							Worn, BuiltIns, Given, OnTheLine, AttributesLarger, AttributesAsked, MinionStatsAnswered));
	TestEqual(TEXT("each of the 130 bases was worn at +0 and at +10"), Worn, 260);
	// 45 BASES WITH ONE BUILT-IN STAT AND 85 WITH TWO, each at two levels.
	TestEqual(TEXT("set-up: 430 built-in stats were looked for"), BuiltIns, 430);
	TestEqual(TEXT("**every built-in stat is given by its item at the page's number**"), Given, BuiltIns);
	TestEqual(TEXT("**and stands on the character's stat line at that number**"), OnTheLine, BuiltIns);
	TestEqual(TEXT("**and every attribute asked of is larger than a bare character's**"), AttributesLarger, AttributesAsked);
	TestTrue(TEXT("CONTROL: attributes were asked of, and minion stats too"), AttributesAsked > 100 && MinionStatsAnswered > 0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemBasesSavedItemsTest,
	"Cataclysm.ItemBases.ASavedMantleAndASavedSwordKeepTheirBaseAndAreAtLeastAsGood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's page, decision 5: "Everything you own keeps its base and is at least as good as before."
 *
 * A SAVED ITEM HOLDS ITS BASE'S ROW NAME AND NOT ITS BUILT-IN VALUES: `FCataclysmItem` has no field for them, and the
 * written record names none (checked below, on the text). They are read from the table when the item is asked what it
 * gives. So a Mantle saved before 2026-12-30 gives the stronger evasion the moment the table holds it, with no step
 * that upgrades a file, and a Sword saved before gives what it gave. THE NUMBERS OF BEFORE ARE TYPED HERE: a Mantle gave
 * 1 evasion at +0 and 3 at +10; a Sword 16 damage and 2% attack speed at +0, 40 and 5% at +10.
 */
bool FCataclysmItemBasesSavedItemsTest::RunTest(const FString&)
{
	using namespace CataclysmItemBasesTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	if (!TestNotNull(TEXT("set-up: the item base table"), Bases) || !TestNotNull(TEXT("set-up: the affix table"), Affixes))
	{
		return false;
	}

	UCataclysmCharacterSave* Written = NewObject<UCataclysmCharacterSave>();
	Written->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	FCataclysmWornItem WornMantle;
	WornMantle.Slot = ECataclysmGearSlot::Shoulders;
	WornMantle.Item = Plain(TEXT("Shoulders_Mantle"), 10);
	Written->WornGear.Add(WornMantle);
	FCataclysmWornItem WornSword;
	WornSword.Slot = ECataclysmGearSlot::Weapon1;
	WornSword.Item = Plain(TEXT("Weapon_Sword"), 10);
	Written->WornGear.Add(WornSword);
	FCataclysmCarriedSlot CarriedMantle;
	CarriedMantle.Item = Plain(TEXT("Shoulders_Mantle"), 0);
	Written->CarriedSlots.Add(CarriedMantle);
	FCataclysmCarriedSlot CarriedSword;
	CarriedSword.Item = Plain(TEXT("Weapon_Sword"), 0);
	Written->CarriedSlots.Add(CarriedSword);

	FString Json;
	FString Error;
	if (!FCataclysmSaveStorage::ToJson(Written, Json, Error))
	{
		AddError(FString::Printf(TEXT("the character record would not be written: %s"), *Error));
		return false;
	}
	TestTrue(TEXT("set-up: the written record names both bases"),
			 Json.Contains(TEXT("Shoulders_Mantle")) && Json.Contains(TEXT("Weapon_Sword")));
	TestFalse(TEXT("**the written record holds no built-in value: nothing in it is named Implicit**"),
			  Json.Contains(TEXT("Implicit")));

	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmCharacterSave* Read = Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::FromJson(
		Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	if (!Read || Read->WornGear.Num() != 2 || Read->CarriedSlots.Num() != 2)
	{
		AddError(FString::Printf(TEXT("the character record would not be read back whole: %s -- %s"),
								 FCataclysmSaveStorage::Describe(Result), *Message));
		return false;
	}

	/** The one line a saved item gives of a stat, or -1 when it gives none or several. */
	const auto Gives = [Bases, Affixes](const FCataclysmItem& Item, const TCHAR* Stat, ECataclysmStatBucket Bucket)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> Lines = UCataclysmItemModifiers::ModifiersFor(Item, Bases, Affixes);
		const TArray<FCataclysmStatModifier>* Found = Lines.Find(FName(Stat));
		return Found && Found->Num() == 1 && (*Found)[0].Bucket == Bucket ? (*Found)[0].Value : -1.0f;
	};

	const FCataclysmItem& MantleAtTen = Read->WornGear[0].Item;
	const FCataclysmItem& SwordAtTen = Read->WornGear[1].Item;
	const FCataclysmItem& MantleAtNought = Read->CarriedSlots[0].Item;
	const FCataclysmItem& SwordAtNought = Read->CarriedSlots[1].Item;
	TestTrue(TEXT("**the saved Mantles are Mantles still, at their levels**"),
			 MantleAtTen.Base == FName(TEXT("Shoulders_Mantle")) && MantleAtTen.GearLevel == 10
				 && MantleAtNought.Base == FName(TEXT("Shoulders_Mantle")) && MantleAtNought.GearLevel == 0);
	TestTrue(TEXT("**the saved Swords are Swords still, at their levels**"),
			 SwordAtTen.Base == FName(TEXT("Weapon_Sword")) && SwordAtTen.GearLevel == 10
				 && SwordAtNought.Base == FName(TEXT("Weapon_Sword")) && SwordAtNought.GearLevel == 0);

	const float MantleNought = Gives(MantleAtNought, TEXT("evasion"), ECataclysmStatBucket::Flat);
	const float MantleTen = Gives(MantleAtTen, TEXT("evasion"), ECataclysmStatBucket::Flat);
	AddInfo(FString::Printf(TEXT("SAVED ITEMS: a Mantle gives %.0f evasion at +0 and %.0f at +10 (1 and 3 before)"),
							MantleNought, MantleTen));
	TestEqual(TEXT("**a saved Mantle gives 2 evasion at +0, where it gave 1**"), MantleNought, 2.0f);
	TestEqual(TEXT("**and 5 at +10, where it gave 3**"), MantleTen, 5.0f);
	TestEqual(TEXT("a Mantle gives evasion and nothing else"),
			  UCataclysmItemModifiers::ModifiersFor(MantleAtTen, Bases, Affixes).Num(), 1);

	TestEqual(TEXT("**a saved Sword gives 16 damage at +0, as before**"),
			  Gives(SwordAtNought, TEXT("attack_damage"), ECataclysmStatBucket::Flat), 16.0f);
	TestEqual(TEXT("**and 2% attack speed, as before**"),
			  Gives(SwordAtNought, TEXT("attack_speed"), ECataclysmStatBucket::Increased), 2.0f);
	TestEqual(TEXT("**a saved Sword gives 40 damage at +10, as before**"),
			  Gives(SwordAtTen, TEXT("attack_damage"), ECataclysmStatBucket::Flat), 40.0f);
	TestEqual(TEXT("**and 5% attack speed, as before**"),
			  Gives(SwordAtTen, TEXT("attack_speed"), ECataclysmStatBucket::Increased), 5.0f);
	TestEqual(TEXT("a Sword gives those two and nothing else"),
			  UCataclysmItemModifiers::ModifiersFor(SwordAtTen, Bases, Affixes).Num(), 2);

	// THE RUN RECORD'S VERSION DID NOT MOVE FOR THE BASES: no saved field was added, renamed or re-read.
	TestEqual(TEXT("the run record is still version 23"), UCataclysmRunSave::SchemaVersionNow, 23);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemBasesDropTest,
	"Cataclysm.ItemBases.ADropPicksTheSlotThenTheWeaponTypeThenTheBase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's page, decisions 3 and 4: "every base drops from tier 1 on", and "the game picks the item slot first, for
 * a weapon then the weapon type, and only then the base. Each step is an even pick, so all 14 weapon types stay equally
 * common."
 *
 * COUNTED, each count held within six standard deviations of an even pick: the 11 slots over 22,000 `RollSlot` draws;
 * the 14 weapon types and the 70 weapon bases over 28,000 `RollBase` draws of a weapon; the bases of every other slot
 * over 6,000 draws each. THE CONTROL is what an even pick among all 70 weapon bases would not give if the types had
 * unequal numbers of bases; here they all have five, so the control is the typed draw: asked for a Sword, every roll is
 * one of the five swords and all five come. LAST, whole items rolled at difficulty tier 1 through `RollItem`, as a kill,
 * a chest, a merchant and a hoard roll them: every one of the 130 bases comes.
 */
bool FCataclysmItemBasesDropTest::RunTest(const FString&)
{
	using namespace CataclysmItemBasesTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the item base table"), Bases))
	{
		return false;
	}

	TMap<FString, TArray<FName>> BasesOfSlot;
	TMap<FString, TArray<FName>> BasesOfType;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("CataclysmItemBasesTest"),
		[&](const FName& Key, const FCataclysmItemBaseRow& Row)
		{
			BasesOfSlot.FindOrAdd(Row.Slot).Add(Key);
			if (!Row.WeaponType.IsEmpty())
			{
				BasesOfType.FindOrAdd(Row.WeaponType).Add(Key);
			}
		});
	TestEqual(TEXT("set-up: 11 slots"), BasesOfSlot.Num(), 11);
	TestEqual(TEXT("set-up: 14 weapon types"), BasesOfType.Num(), 14);
	for (const TPair<FString, TArray<FName>>& OfType : BasesOfType)
	{
		TestEqual(*FString::Printf(TEXT("**the %s has five bases**"), *OfType.Key), OfType.Value.Num(), 5);
	}

	// THE SLOT.
	FRandomStream Stream(20261230);
	constexpr int32 SlotRolls = 22000;
	TMap<FString, int32> SlotCounts;
	for (int32 Roll = 0; Roll < SlotRolls; ++Roll)
	{
		++SlotCounts.FindOrAdd(UCataclysmDropRoll::RollSlot(Bases, Stream));
	}
	int32 EvenSlots = 0;
	for (const TPair<FString, TArray<FName>>& OfSlot : BasesOfSlot)
	{
		EvenSlots += IsEven(SlotCounts.FindRef(OfSlot.Key), SlotRolls, BasesOfSlot.Num()) ? 1 : 0;
	}
	TestEqual(TEXT("**each of the 11 slots is an even pick, however many bases it has**"), EvenSlots, 11);

	// A WEAPON: ITS TYPE, THEN ITS BASE.
	constexpr int32 WeaponRolls = 28000;
	TMap<FName, int32> BaseCounts;
	TMap<FString, int32> TypeCounts;
	for (int32 Roll = 0; Roll < WeaponRolls; ++Roll)
	{
		const FName Rolled = UCataclysmDropRoll::RollBase(Bases, TEXT("Weapon"), Stream);
		const FCataclysmItemBaseRow* Row = RowOf(Bases, Rolled);
		if (!Row || !Row->Slot.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase))
		{
			AddError(FString::Printf(TEXT("a weapon rolled as %s, which is no weapon base"), *Rolled.ToString()));
			return false;
		}
		++BaseCounts.FindOrAdd(Rolled);
		++TypeCounts.FindOrAdd(Row->WeaponType);
	}
	int32 EvenTypes = 0;
	int32 EvenWeaponBases = 0;
	for (const TPair<FString, TArray<FName>>& OfType : BasesOfType)
	{
		EvenTypes += IsEven(TypeCounts.FindRef(OfType.Key), WeaponRolls, 14) ? 1 : 0;
		for (const FName& Base : OfType.Value)
		{
			EvenWeaponBases += IsEven(BaseCounts.FindRef(Base), WeaponRolls, 70) ? 1 : 0;
		}
	}
	TestEqual(TEXT("**each of the 14 weapon types is an even pick**"), EvenTypes, 14);
	TestEqual(TEXT("**and each of a type's five bases an even pick within it**"), EvenWeaponBases, 70);

	// EVERY OTHER SLOT: ITS BASES.
	constexpr int32 PieceRolls = 6000;
	int32 OtherBases = 0;
	int32 EvenOtherBases = 0;
	for (const TPair<FString, TArray<FName>>& OfSlot : BasesOfSlot)
	{
		if (OfSlot.Key.Equals(TEXT("Weapon"), ESearchCase::IgnoreCase))
		{
			continue;
		}
		TMap<FName, int32> Counts;
		for (int32 Roll = 0; Roll < PieceRolls; ++Roll)
		{
			++Counts.FindOrAdd(UCataclysmDropRoll::RollBase(Bases, OfSlot.Key, Stream));
		}
		for (const FName& Base : OfSlot.Value)
		{
			++OtherBases;
			EvenOtherBases += IsEven(Counts.FindRef(Base), PieceRolls, OfSlot.Value.Num()) ? 1 : 0;
		}
	}
	TestEqual(TEXT("set-up: 60 bases of armor and jewelry"), OtherBases, 60);
	TestEqual(TEXT("**each base of a slot of armor or jewelry is an even pick within it**"), EvenOtherBases, 60);

	// ASKED FOR A TYPE: ONLY THAT TYPE, AND ALL OF IT.
	TSet<FName> Swords;
	int32 SwordsRolled = 0;
	for (int32 Roll = 0; Roll < 500; ++Roll)
	{
		const FName Rolled = UCataclysmDropRoll::RollBase(Bases, TEXT("Weapon"), Stream, TEXT("Sword"));
		const FCataclysmItemBaseRow* Row = RowOf(Bases, Rolled);
		SwordsRolled += Row && Row->WeaponType == TEXT("Sword") ? 1 : 0;
		Swords.Add(Rolled);
	}
	TestEqual(TEXT("**asked for a Sword, every roll is a sword**"), SwordsRolled, 500);
	TestEqual(TEXT("**and all five swords come**"), Swords.Num(), 5);

	// WHOLE ITEMS AT TIER 1.
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const UDataTable* Sockets = UCataclysmDropRoll::LoadItemSocketTable();
	const UDataTable* Tiers = UCataclysmDropRoll::LoadAffixTierTable();
	const UDataTable* WeaponSkills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negatives = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	if (!TestTrue(TEXT("set-up: the tables a drop is rolled from"),
				  Rarities && Affixes && Sockets && Tiers && WeaponSkills && Positives && Negatives))
	{
		return false;
	}
	constexpr int32 Items = 20000;
	TSet<FName> Dropped;
	int32 Rolled = 0;
	for (int32 Roll = 0; Roll < Items; ++Roll)
	{
		FCataclysmItem Item;
		if (UCataclysmDropRoll::RollItem(Bases, Affixes, Rarities, Sockets, Tiers, WeaponSkills, Positives, Negatives,
										 UCataclysmDropRoll::RollSlot(Bases, Stream), /*DifficultyTier=*/1,
										 /*MagicFind=*/0.0f, Stream, Item))
		{
			++Rolled;
			Dropped.Add(Item.Base);
		}
	}
	AddInfo(FString::Printf(TEXT("ITEM BASES DROPPED: %d of %d items rolled at tier 1, %d bases among them"), Rolled, Items,
							Dropped.Num()));
	TestEqual(TEXT("every item at tier 1 rolled"), Rolled, Items);
	TestEqual(TEXT("**every one of the 130 bases drops at difficulty tier 1**"), Dropped.Num(), 130);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemBasesTypeTest,
	"Cataclysm.ItemBases.AWeaponTypeStandsForTheBaseItHadAndAWornWeaponForItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Whatever asks for "a" weapon of a type gets the base the type had before 2026-12-30, and a worn weapon's damage is its
 * own.
 *
 * `FirstBaseOfWeaponType`, a new character's weapon (`UCataclysmCharacterCreation::ItemBaseFor`) and
 * `WeaponDamageForType` name the 14 bases of before. An Axe gives 45 at +10 and a Hatchet 40: `WeaponDamageForType` of
 * the Axe's type answers 45, `WeaponDamageForItem` of a worn Hatchet answers 40; a Greatsword 155 and a Claymore 135. AND EVERY BASE OF A TYPE HAS ITS TYPE'S
 * hands, sub-type, damage type limit, rate, basic attack and cells, because the game reads those of a type from
 * whichever of its rows it meets first.
 */
bool FCataclysmItemBasesTypeTest::RunTest(const FString&)
{
	using namespace CataclysmItemBasesTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the item base table"), Bases))
	{
		return false;
	}

	int32 Named = 0;
	for (const FTypeAndItsBase& Type : TypesAndTheirBases())
	{
		const FName First = UCataclysmItemModifiers::FirstBaseOfWeaponType(Bases, Type.WeaponType);
		const FName ForANewCharacter = UCataclysmCharacterCreation::ItemBaseFor(Bases, FName(Type.WeaponType));
		const float OfTheType =
			UCataclysmItemModifiers::WeaponDamageForType(Bases, Type.WeaponType, UCataclysmItemValues::MaxGearLevel);
		const float OfTheBase = UCataclysmItemModifiers::WeaponDamageForItem(
			Plain(Type.Base, UCataclysmItemValues::MaxGearLevel), Bases);
		const FCataclysmItemBaseRow* FirstRow = RowOf(Bases, FName(Type.Base));
		const bool bNamed = First == FName(Type.Base) && ForANewCharacter == FName(Type.Base)
			&& FMath::IsNearlyEqual(OfTheType, OfTheBase) && FirstRow
			&& FMath::IsNearlyEqual(UCataclysmItemModifiers::WeaponAttackSpeedForType(Bases, Type.WeaponType),
									FirstRow->AttackSpeed);
		if (!bNamed)
		{
			AddError(FString::Printf(TEXT("a %s stands for %s (a new character's: %s), damage %.1f against the %s's %.1f"),
									 Type.WeaponType, *First.ToString(), *ForANewCharacter.ToString(), OfTheType,
									 Type.Base, OfTheBase));
		}
		Named += bNamed ? 1 : 0;
	}
	TestEqual(TEXT("**each of the 14 weapon types stands for the base it had before**"), Named, 14);
	TestTrue(TEXT("no weapon type, no base"),
			 UCataclysmItemModifiers::FirstBaseOfWeaponType(Bases, TEXT("Halberd")).IsNone()
				 && UCataclysmItemModifiers::FirstBaseOfWeaponType(Bases, FString()).IsNone());

	// A WORN WEAPON'S OWN DAMAGE, NEVER A SIBLING'S.
	TestEqual(TEXT("**a worn Hatchet's damage at +10 is its own 40**"),
			  UCataclysmItemModifiers::WeaponDamageForItem(Plain(TEXT("Weapon_Axe_Hatchet"), 10), Bases), 40.0f);
	TestEqual(TEXT("**a worn Axe's is its own 45**"),
			  UCataclysmItemModifiers::WeaponDamageForItem(Plain(TEXT("Weapon_Axe"), 10), Bases), 45.0f);
	TestEqual(TEXT("**and an axe with no item behind it is the Axe: 45**"),
			  UCataclysmItemModifiers::WeaponDamageForType(Bases, TEXT("Axe"), 10), 45.0f);
	TestEqual(TEXT("**a worn Claymore's damage at +10 is its own 135, doubled as a two-handed weapon's is**"),
			  UCataclysmItemModifiers::WeaponDamageForItem(Plain(TEXT("Weapon_Greatsword_Claymore"), 10), Bases), 135.0f);
	TestEqual(TEXT("**and a worn Greatsword's its own 155**"),
			  UCataclysmItemModifiers::WeaponDamageForItem(Plain(TEXT("Weapon_Greatsword"), 10), Bases), 155.0f);

	// WHAT BELONGS TO THE TYPE IS THE SAME ON EACH OF ITS BASES.
	int32 OfATypeAlike = 0;
	int32 WeaponBases = 0;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("CataclysmItemBasesTest"),
		[&](const FName& Key, const FCataclysmItemBaseRow& Row)
		{
			if (Row.WeaponType.IsEmpty())
			{
				return;
			}
			++WeaponBases;
			const FCataclysmItemBaseRow* First =
				RowOf(Bases, UCataclysmItemModifiers::FirstBaseOfWeaponType(Bases, Row.WeaponType));
			const bool bAlike = First && Row.Slot == First->Slot && Row.Hands == First->Hands
				&& Row.SubType == First->SubType && Row.MaxDamageTypes == First->MaxDamageTypes
				&& Row.AttackSpeed == First->AttackSpeed && Row.BasicShape == First->BasicShape
				&& Row.BasicShapeParams == First->BasicShapeParams && Row.CellsWide == First->CellsWide
				&& Row.CellsHigh == First->CellsHigh;
			if (!bAlike)
			{
				AddError(FString::Printf(TEXT("%s differs from its type's first base in what belongs to the type"),
										 *Key.ToString()));
			}
			OfATypeAlike += bAlike ? 1 : 0;
		});
	TestEqual(TEXT("set-up: 70 weapon bases"), WeaponBases, 70);
	TestEqual(TEXT("**every weapon base has its type's hands, sub-type, limit, rate, basic attack and cells**"),
			  OfATypeAlike, 70);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmItemBasesInTheHandTest,
	"Cataclysm.ItemBases.EveryWeaponBaseIsHeldAsItsTypeIsAndThrownWhenItsTypeIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's order of 2026-12-30: "A new weapon base is held with the model of its type's present base and is thrown
 * when its type is thrown ... No base may end up without a model in the hand."
 *
 * EVERY WEAPON BASE HAS A ROW IN THE WEAPON MESH TABLE, and a later base's row is its type's: the same model at the same
 * scale, held by the same grip. SINCE 2026-12-31 a base that has a model of its own is held as that was made, and nothing of
 * its type's row is asked of it but that it is a model of our own and loads. THE THROWN WEAPONS are named by their type's present base, and each name the list holds
 * is such a base; which weapon of the type flies is `UCataclysmWeaponMeshes::WornAs`'s to say. THE WHIP'S ROPE is drawn for every
 * base of the Whip's type and for no other.
 */
bool FCataclysmItemBasesInTheHandTest::RunTest(const FString&)
{
	using namespace CataclysmItemBasesTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Meshes = UCataclysmWeaponMeshes::LoadTable();
	if (!TestNotNull(TEXT("set-up: the item base table"), Bases) || !TestNotNull(TEXT("set-up: the weapon mesh table"), Meshes))
	{
		return false;
	}
	TestEqual(TEXT("**the weapon mesh table holds a row for each of the 70 weapon bases** (14 until 2026-12-30: make the "
				   "table assets again if this says 14)"), Meshes->GetRowMap().Num(), 70);

	int32 Held = 0;
	int32 Whips = 0;
	int32 WeaponBases = 0;
	Bases->ForeachRow<FCataclysmItemBaseRow>(TEXT("CataclysmItemBasesTest"),
		[&](const FName& Key, const FCataclysmItemBaseRow& Row)
		{
			const bool bWhip = Row.WeaponType == TEXT("Whip");
			if (UCataclysmWhipRopeComponent::IsAWhip(Key) != bWhip)
			{
				AddError(FString::Printf(TEXT("%s %s drawn with the whip's rope"), *Key.ToString(),
										 bWhip ? TEXT("is a whip and is not") : TEXT("is no whip and is")));
			}
			Whips += bWhip ? 1 : 0;
			if (Row.WeaponType.IsEmpty())
			{
				return;
			}
			++WeaponBases;
			const FName First = UCataclysmItemModifiers::FirstBaseOfWeaponType(Bases, Row.WeaponType);
			float Scale = 1.0f;
			float FirstScale = 1.0f;
			const UStaticMesh* Mesh = UCataclysmWeaponMeshes::MeshFor(Meshes, Key, Scale);
			const UStaticMesh* FirstMesh = UCataclysmWeaponMeshes::MeshFor(Meshes, First, FirstScale);
			const bool bItsOwn = Key != First && UCataclysmWeaponMeshes::HasAModelOfItsOwn(Meshes, Key);
			const bool bHeld = bItsOwn ? Mesh && Mesh != FirstMesh : UCataclysmWeaponMeshes::HasRowFor(Meshes, Key) && Mesh == FirstMesh
				&& FMath::IsNearlyEqual(Scale, FirstScale)
				&& UCataclysmWeaponMeshes::GripFor(Meshes, Key, Scale).Equals(
					UCataclysmWeaponMeshes::GripFor(Meshes, First, FirstScale));
			if (!bHeld)
			{
				AddError(FString::Printf(TEXT("%s is held neither with a model of its own nor as %s is"), *Key.ToString(), *First.ToString()));
			}
			Held += bHeld ? 1 : 0;
		});
	TestEqual(TEXT("set-up: 70 weapon bases"), WeaponBases, 70);
	TestEqual(TEXT("**every weapon base is held with a model of its own, or with its type's at its scale, by its grip**"), Held, 70);
	TestEqual(TEXT("**five bases are whips**"), Whips, 5);
	TestFalse(TEXT("no base is no whip"), UCataclysmWhipRopeComponent::IsAWhip(NAME_None));

	int32 ThrownByType = 0;
	for (const FName& Thrown : UCataclysmProjectileSkill::ThrownWeaponBases())
	{
		const FCataclysmItemBaseRow* Row = RowOf(Bases, Thrown);
		ThrownByType += Row && UCataclysmItemModifiers::FirstBaseOfWeaponType(Bases, Row->WeaponType) == Thrown ? 1 : 0;
	}
	TestEqual(TEXT("**each thrown weapon is named by its type's present base**"), ThrownByType,
			  UCataclysmProjectileSkill::ThrownWeaponBases().Num());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
