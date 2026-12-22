// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Data/CataclysmCityUpgradeMapping.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmGems.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/AutomationTest.h"
#include "Player/CataclysmEmpireTree.h"

#if WITH_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeldTablesTest,
	"Cataclysm.HeldTables.EveryTableTheGameLoadsStaysInMemoryForTheGamesLife",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #2969. A packaged game holds a data table only while something refers to it, and garbage collection frees the
 * rest, so a loader that keeps nothing reads its table from disk again on its next call. Every loader the game has is
 * called and its table asked whether it is rooted, which is what keeps it. CONTROL: a table nothing holds says no. THE
 * EDITOR KEEPS EVERY ASSET LOADED, so freeing one cannot be shown here.
 */
bool FCataclysmHeldTablesTest::RunTest(const FString&)
{
	const UDataTable* Loose = NewObject<UDataTable>();
	TestFalse(TEXT("control: a table nothing holds is not held"), Loose->IsRooted());

	const TArray<TPair<const TCHAR*, const UDataTable*>> Tables = {
		{TEXT("minion types"), ACataclysmMinion::LoadTypeTable()},
		{TEXT("status effects"), UCataclysmSkillEffects::LoadStatusEffectTable()},
		{TEXT("skill slots"), UCataclysmSkillSlots::LoadGeneratedTable()},
		{TEXT("weapon skills"), UCataclysmWeaponSkills::LoadGeneratedTable()},
		{TEXT("enemy modifiers"), UCataclysmEnemyModifiers::LoadEnemyModifierTable()},
		{TEXT("enemy rarities"), UCataclysmEnemyRarity::LoadEnemyRarityTable()},
		{TEXT("city upgrades"), UCataclysmCityUpgradeMapping::LoadGeneratedTable()},
		{TEXT("dungeon modifiers"), UCataclysmDungeonModifierTable::LoadDungeonModifierTable()},
		{TEXT("enemy archetypes"), UCataclysmEnemyStrength::LoadEnemyArchetypeTable()},
		{TEXT("gear rarity"), UCataclysmDropRoll::LoadGearRarityTable()},
		{TEXT("item sockets"), UCataclysmDropRoll::LoadItemSocketTable()},
		{TEXT("affix tiers"), UCataclysmDropRoll::LoadAffixTierTable()},
		{TEXT("affixes"), UCataclysmDropRoll::LoadAffixTable()},
		{TEXT("positive enchantments"), UCataclysmDropRoll::LoadPositiveEnchantmentTable()},
		{TEXT("negative enchantments"), UCataclysmDropRoll::LoadNegativeEnchantmentTable()},
		{TEXT("enemy drops"), UCataclysmDropRoll::LoadEnemyDropTable()},
		{TEXT("material tiers"), UCataclysmDropRoll::LoadMaterialTierTable()},
		{TEXT("gold"), UCataclysmDropRoll::LoadGoldTable()},
		{TEXT("crafting materials"), UCataclysmDropRoll::LoadCraftingMaterialTable()},
		{TEXT("forge operations"), UCataclysmForge::LoadOperationsTable()},
		{TEXT("gems"), UCataclysmGems::LoadGeneratedTable()},
		{TEXT("item bases"), UCataclysmItemModifiers::LoadBaseTable()},
		{TEXT("enchantment effects"), UCataclysmItemModifiers::LoadEnchantmentEffectTable()},
		{TEXT("weapon meshes"), UCataclysmWeaponMeshes::LoadTable()},
		// THE ONES THAT ALREADY HELD THEIRS, which must go on doing so.
		{TEXT("element visuals"), UCataclysmElementVisuals::LoadTable()},
		{TEXT("passive nodes"), UCataclysmPassiveTree::LoadNodeTable()},
		{TEXT("passive edges"), UCataclysmPassiveTree::LoadEdgeTable()},
		{TEXT("passive effects"), UCataclysmPassiveTree::LoadEffectTable()},
		{TEXT("class stats"), UCataclysmPlayerClassStats::LoadTable()},
		{TEXT("attributes"), UCataclysmPlayerClassStats::LoadAttributeTable()},
		{TEXT("minion scaling"), UCataclysmPlayerClassStats::LoadMinionScalingTable()},
		{TEXT("empire tree nodes"), UCataclysmEmpireTree::LoadNodeTable()},
		{TEXT("empire tree edges"), UCataclysmEmpireTree::LoadEdgeTable()},
		{TEXT("empire tree decorations"), UCataclysmEmpireTree::LoadDecorationTable()},
		{TEXT("empire tree effects"), UCataclysmEmpireTree::LoadEffectTable()},
	};
	for (const TPair<const TCHAR*, const UDataTable*>& Named : Tables)
	{
		if (TestNotNull(FString::Printf(TEXT("set-up: the %s table"), Named.Key), Named.Value))
		{
			TestTrue(FString::Printf(TEXT("the %s table is held"), Named.Key), Named.Value->IsRooted());
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
