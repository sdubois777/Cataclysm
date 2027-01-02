// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Algo/IsSorted.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Components/EditableTextBox.h"
#include "Components/PanelWidget.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Layout/ArrangedChildren.h"
#include "Widgets/SWidget.h"
#include "Interface/CataclysmCraftActionRow.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestRun.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * LEARNING ENCHANTMENTS BY DISMANTLING. Crafting slice 4, issue #2919: "Learning Recipes by Dismantling" in
 * `docs/Cataclysm_GDD_v2.md`, and the rulings recorded in `docs/DECISIONS.md` on 2026-12-17.
 *
 * - Dismantling a piece teaches every enchantment on it, a set's as well since the owner's words of 2026-12-27 ("Finding
 *   useful set pieces this way would be nearly impossible and infuriating"), keyed by its benefit row alone; the drawback
 *   is not taught (the coordinating session, 2026-12-17).
 * - The chosen-enchantment craft, at the Enchanter, offers learned enchantments only: one Aetherial Shard, 10 CR and 4
 *   base days, so 1,000 base gold at the sheet's 250 a day. The benefit is chosen and the drawback is drawn as a drop draws it. It takes
 *   exactly the pieces Imprint takes. A piece is offered any learned row a drop on it could roll. The random Imprint stays.
 * - The record is kept per lethality mode beside the gold, a Solo Self-Found character's its own; old saves start empty,
 *   with no version raised, as slice 3's affix record.
 *
 * The scene is `CataclysmLearnedAffixesTests.cpp`'s, copied into this file's namespace because the module is built in
 * unity files.
 */
namespace CataclysmLearnedEnchantmentsTest
{
	const FName Shard(UCataclysmForge::AetherialShardRow);

	/** Rows as `tools/generate_datatables.py` names them. */
	// THE SLOTS IN THESE COMMENTS ARE SINCE SLOT-SPECIFIC ENCHANTMENTS (2026-12-17), which `tools/enchantment_slots.py`
	// derives: until then the health and shield rows named no slot and the socket row named Weapon alone.
	const FName MoreHealth(TEXT("Positive_Gain_10_30_increased_health"));		// weight 3, the armour slots and Ring
	const FName DoubleShield(TEXT("Positive_Double_your_energy_shield"));		// weight 1, the energy shield slots
	const FName FitsAny(TEXT("Positive_Sockets_on_this_equipment_fit_any_gem_type"));				// weight 3, every slot
	const FName LeechMore(TEXT("Positive_Leech_50_100_more"));										// weight 3, Weapon only
	const FName ArchonsAegis(TEXT("Positive_Archon_s_Aegis_2_Piece_Bonus_Your_block_chanc"));		// a set's row
	const FName ArchonsSix(TEXT("Positive_Archon_s_Aegis_6_Piece_Bonus_When_you_block_a"));		// the same set's, held by none
	const FName ArchonsDrawback(TEXT("Negative_Your_movement_speed_is_reduced_by_20"));				// the set's own drawback
	const FName SwordSkill(TEXT("Positive_When_Combat_Stance_ends_you_sweep_your_sword_ar"));		// Sword, War, weight 3
	const FName AxeSkill(TEXT("Positive_Your_Thrown_Axe_returns_to_your_hand_after_its_l"));		// Axe, War, weight 3
	const FName NoArmour(TEXT("Negative_You_have_no_armor"));										// weight 1
	const FName HealthReserved(TEXT("Negative_80_99_of_your_health_is_reserved"));					// weight 1

	FCataclysmRolledAffix Affix(const TCHAR* Row)
	{
		FCataclysmRolledAffix Out;
		Out.Affix = FName(Row);
		Out.Tier = 2;
		Out.Roll = 0.5f;
		return Out;
	}

	FCataclysmRolledEnchantment Pair(FName Positive, FName Negative)
	{
		FCataclysmRolledEnchantment Out;
		Out.Positive = Positive;
		Out.Negative = Negative;
		Out.PositiveRoll = 0.5f;
		Out.NegativeRoll = 0.5f;
		return Out;
	}

	/** A Masterful War sword at gear level 4: four affixes, no enchantment, the residue given. */
	FCataclysmItem MasterfulSword(float Residue = 0.0f)
	{
		FCataclysmItem Out;
		Out.Base = FName(TEXT("Weapon_Sword"));
		Out.GearLevel = 4;
		Out.Residue = Residue;
		Out.DamageTypes = {FName(TEXT("War"))};
		Out.Affixes = {Affix(TEXT("Stat_Flat_damage")), Affix(TEXT("Stat_Increased_damage")),
					   Affix(TEXT("Stat_Flat_critical_strike_chance")), Affix(TEXT("Stat_Increased_attack_speed"))};
		return Out;
	}

	/** A piece of the base given with four affixes, gear level 4 and nothing else: what the candidates read. */
	FCataclysmItem PieceOf(const TCHAR* Base)
	{
		FCataclysmItem Out = MasterfulSword();
		Out.Base = FName(Base);
		Out.DamageTypes.Reset();
		return Out;
	}

	/** A Legendary helm at gear level 6: three affixes and the pairs given. */
	FCataclysmItem EnchantedHelm(TArray<FCataclysmRolledEnchantment> Held)
	{
		FCataclysmItem Out;
		Out.Base = FName(TEXT("Head_Helm"));
		Out.GearLevel = 6;
		Out.Affixes = {Affix(TEXT("Stat_Flat_maximum_health")), Affix(TEXT("Stat_Flat_armor")),
					   Affix(TEXT("Stat_Flat_block_chance"))};
		Out.EnchantmentCount = Held.Num();
		Out.Enchantments = MoveTemp(Held);
		return Out;
	}

	/** A row's sheet weight, or 0 when the table does not hold it. */
	float WeightOf(const UDataTable* Table, FName Row)
	{
		const FCataclysmEnchantmentRow* Found = Table != nullptr
			? Table->FindRow<FCataclysmEnchantmentRow>(Row, TEXT("CataclysmLearnedEnchantmentsTest"), false)
			: nullptr;
		return Found != nullptr ? Found->Weight : 0.0f;
	}

	/** "A, B": a list of rows as text for a log line. */
	FString Describe(const TArray<FName>& Rows)
	{
		return Rows.IsEmpty() ? FString(TEXT("nothing"))
							  : FString::JoinBy(Rows, TEXT(", "), [](const FName& Row) { return Row.ToString(); });
	}

	struct FLearnedScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;
		FCataclysmCharacterPartition Partition;

		bool IsUsable() const
		{
			return World && Instance && Character && State && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
		UCataclysmAccountSave* Account() const { return Instance != nullptr ? Instance->AccountFor(Partition) : nullptr; }
		void Destroy() const
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/**
	 * A world with this project's game instance, a possessed player of the partition given with a million gold, and a
	 * run. A Solo Self-Found player's gold and learning are its own; any other's are its lethality mode's account's.
	 */
	FLearnedScene MakeScene(ECataclysmLethality Lethality, bool bSoloSelfFound)
	{
		FLearnedScene Out;
		Out.Partition.Lethality = Lethality;
		Out.Partition.Population = ECataclysmPopulation::Offline;
		Out.Partition.bSoloSelfFound = bSoloSelfFound;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			Out.State->SetIdentity(TEXT("Enchanter"), Out.Partition);
			Out.State->SetOwnGold(1000000);
		}
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2919, ECataclysmSurgeMode::Static, /* LethalityRung */ static_cast<int32>(Lethality));
		Out.Instance->EmpireRun = Out.Run;
		if (Out.Character && Out.Character->GetInventory() && Out.Character->GetEquipment())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// LE1. The dismantling rule: every benefit on the piece, a set's as well, once, and never a drawback.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A helm holding "Gain 10%-30% increased health", Archon's Aegis (a set's) and "Double your energy shield" against
 * "Double your energy shield" learned teaches the health row and the set's. The same row on two pairs is taught once. A
 * set's row is learnable where a piece can carry it, its 2-piece one; its 6-piece row, which counts what is worn and is
 * on no piece, is not, and nor is a drawback. The play loop's words name the enchantments. CONTROL: a piece whose every
 * enchantment is learned teaches nothing. Prints "ENCHANTMENT RULE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsRuleTest,
	"Cataclysm.LearnedEnchantments.ADismantleTeachesEveryBenefitASetsTooOnceAndNeverTheDrawback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsRuleTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	if (!TestNotNull(TEXT("set-up: the positive enchantment table"), Positives))
	{
		return false;
	}
	const FCataclysmItem Helm = EnchantedHelm(
		{Pair(MoreHealth, NoArmour), Pair(ArchonsAegis, HealthReserved), Pair(DoubleShield, NoArmour)});
	const TArray<FName> Taught = UCataclysmForge::EnchantmentsTaughtByDismantling(Helm, {DoubleShield}, Positives);
	const TArray<FName> Twice = UCataclysmForge::EnchantmentsTaughtByDismantling(
		EnchantedHelm({Pair(MoreHealth, NoArmour), Pair(MoreHealth, HealthReserved)}), {}, Positives);
	const TArray<FName> Nothing =
		UCataclysmForge::EnchantmentsTaughtByDismantling(Helm, {MoreHealth, ArchonsAegis, DoubleShield}, Positives);
	const FString Words = UCataclysmForge::TaughtText({}, UCataclysmDropRoll::LoadAffixTable(), Taught, Positives);
	AddInfo(FString::Printf(TEXT("ENCHANTMENT RULE: taught %s, \"%s\"; twice %s; all learned %s"), *Describe(Taught),
							*Words, *Describe(Twice), *Describe(Nothing)));

	TestTrue(TEXT("**the health row and the set's are taught, and only they**"),
			 Taught.Num() == 2 && Taught.Contains(MoreHealth) && Taught.Contains(ArchonsAegis));
	TestTrue(TEXT("**a set's row is learnable**"), UCataclysmForge::IsLearnableEnchantment(ArchonsAegis, Positives));
	TestTrue(TEXT("set-up: the set's 6-piece row is in the table"), WeightOf(Positives, ArchonsSix) > 0.0f);
	TestFalse(TEXT("**its 6-piece row, on no piece, is not**"),
			  UCataclysmForge::IsLearnableEnchantment(ArchonsSix, Positives));
	TestFalse(TEXT("**a drawback row is not learnable**"), UCataclysmForge::IsLearnableEnchantment(NoArmour, Positives));
	TestTrue(TEXT("CONTROL: a generic row is"), UCataclysmForge::IsLearnableEnchantment(MoreHealth, Positives));
	TestTrue(TEXT("and a skill row is"), UCataclysmForge::IsLearnableEnchantment(SwordSkill, Positives));
	TestTrue(TEXT("**the same row on two pairs is taught once**"), Twice.Num() == 1 && Twice[0] == MoreHealth);
	TestEqual(TEXT("CONTROL: everything learned teaches nothing"), Nothing.Num(), 0);
	TestTrue(TEXT("**in the play loop's words, the health row**"),
			 Words.Contains(TEXT("\"Gain 10%-30% increased health\"")));
	TestTrue(TEXT("**and the set's**"), Words.Contains(UCataclysmForge::EnchantmentTextOf(ArchonsAegis, Positives)));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE2. A dismantle in the world teaches the enchantments on the piece, says so, and a refused one teaches nothing.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A Solo Self-Found player who knows "Double your energy shield" dismantles a helm holding the health row, Archon's Aegis
 * and the energy shield row: the plan says it teaches the health row and the set's, and once done the character knows all
 * three. CONTROL: the same helm worn is refused and teaches nothing. Prints "DISMANTLE TAUGHT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsDismantleTest,
	"Cataclysm.LearnedEnchantments.ADismantleInTheWorldTeachesTheEnchantmentsOnThePieceAndSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsDismantleTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.State->SetOwnLearnedEnchantments({DoubleShield});
	const FCataclysmItem Piece = EnchantedHelm(
		{Pair(MoreHealth, NoArmour), Pair(ArchonsAegis, HealthReserved), Pair(DoubleShield, NoArmour)});

	// THE CONTROL FIRST: a worn piece is refused, and nothing is learned.
	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Head = ECataclysmGearSlot::Count;
	Scene.Character->GetEquipment()->Equip(Piece, First, Second, Head);
	if (!TestTrue(TEXT("set-up: the helm is worn"), Scene.Character->GetEquipment()->EquippedAt(Head) != nullptr))
	{
		return false;
	}
	FCataclysmForgeDismantle Done;
	FString Message;
	const ECataclysmForgeResult Worn =
		UCataclysmForgeCraft::Dismantle(Scene.World, FCataclysmForgeTarget::Worn(Head), Done, Message);
	TestEqual(TEXT("CONTROL: a worn piece is refused"), static_cast<int32>(Worn),
			  static_cast<int32>(ECataclysmForgeResult::Refused));
	TestEqual(TEXT("CONTROL: and teaches nothing"), Describe(UCataclysmForgeCraft::LearnedEnchantmentsFor(Scene.World)),
			  DoubleShield.ToString());

	const int32 Cell = Scene.Bag()->AddItem(Piece);
	const FCataclysmForgeDismantle Plan =
		UCataclysmForgeCraft::DismantlePlanFor(Scene.World, FCataclysmForgeTarget::Carried(Cell));
	TestTrue(TEXT("**the plan says what it teaches: the health row and the set's**"),
			 Plan.TeachesEnchantments.Num() == 2 && Plan.TeachesEnchantments.Contains(MoreHealth)
				 && Plan.TeachesEnchantments.Contains(ArchonsAegis));
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::Dismantle(Scene.World, FCataclysmForgeTarget::Carried(Cell), Done, Message);
	const TArray<FName> After = UCataclysmForgeCraft::LearnedEnchantmentsFor(Scene.World);
	const FString Line = FCataclysmPlayLoopLog::ForgeLearnedLine(
		TEXT("Legendary Helm"),
		UCataclysmForge::TaughtText(Done.Teaches, UCataclysmDropRoll::LoadAffixTable(), Done.TeachesEnchantments,
									UCataclysmDropRoll::LoadPositiveEnchantmentTable()));
	AddInfo(FString::Printf(TEXT("DISMANTLE TAUGHT: %s; learned now %s; line \"%s\""),
							Result == ECataclysmForgeResult::Done ? TEXT("done") : *Message, *Describe(After), *Line));
	TestEqual(TEXT("the dismantle is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	TestTrue(TEXT("**the health row is learned**"), After.Contains(MoreHealth));
	TestTrue(TEXT("and the shield row still"), After.Contains(DoubleShield));
	TestTrue(TEXT("**the set's row is learned**"), After.Contains(ArchonsAegis));
	TestFalse(TEXT("**nor a drawback**"), After.Contains(NoArmour) || After.Contains(HealthReserved));
	TestTrue(TEXT("the play loop line names the enchantment"), Line.Contains(TEXT("\"Gain 10%-30% increased health\"")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE3. Each lethality mode keeps its own enchantments, and a Solo Self-Found character its own.
// --------------------------------------------------------------------------------------------------------------------
/**
 * The health row learned by a Standard character lands in the Standard account record, once however often it is taught;
 * a Hardcore character of the same session knows nothing; a Solo Self-Found Standard character knows nothing and learns
 * into its own record. Prints "PER MODE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsModesTest,
	"Cataclysm.LearnedEnchantments.EachLethalityModeKeepsItsOwnAndASoloSelfFoundCharacterItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsModesTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	FLearnedScene Standard = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ false);
	FLearnedScene Hardcore = MakeScene(ECataclysmLethality::Hardcore, /*bSoloSelfFound*/ false);
	FLearnedScene Solo = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT
	{
		Standard.Destroy();
		Hardcore.Destroy();
		Solo.Destroy();
	};
	if (!TestTrue(TEXT("set-up: the three scenes"), Standard.IsUsable() && Hardcore.IsUsable() && Solo.IsUsable())
		|| !TestNotNull(TEXT("set-up: the Standard account record"), Standard.Account()))
	{
		return false;
	}
	Standard.Account()->LearnedEnchantments.Reset();
	if (Hardcore.Account() != nullptr)
	{
		Hardcore.Account()->LearnedEnchantments.Reset();
	}

	bool bStandardIntoTheAccount = false;
	bool bSoloIntoTheAccount = true;
	bool bIgnored = false;
	UCataclysmGameInstance::LearnEnchantmentFor(Standard.World, MoreHealth, bStandardIntoTheAccount);
	UCataclysmGameInstance::LearnEnchantmentFor(Standard.World, MoreHealth, bIgnored);
	UCataclysmGameInstance::LearnEnchantmentFor(Solo.World, DoubleShield, bSoloIntoTheAccount);
	AddInfo(FString::Printf(TEXT("PER MODE: Standard %s (account %s); Hardcore %s; Solo Self-Found %s (own %s)"),
							*Describe(UCataclysmForgeCraft::LearnedEnchantmentsFor(Standard.World)),
							*Describe(Standard.Account()->LearnedEnchantments),
							*Describe(UCataclysmForgeCraft::LearnedEnchantmentsFor(Hardcore.World)),
							*Describe(UCataclysmForgeCraft::LearnedEnchantmentsFor(Solo.World)),
							*Describe(Solo.State->GetOwnLearnedEnchantments())));

	TestTrue(TEXT("**the Standard character learned into its mode's account**"),
			 bStandardIntoTheAccount && Standard.Account()->LearnedEnchantments.Contains(MoreHealth));
	TestEqual(TEXT("**once, though taught twice**"), Standard.Account()->LearnedEnchantments.Num(), 1);
	TestEqual(TEXT("**the Hardcore character knows nothing**"),
			  UCataclysmForgeCraft::LearnedEnchantmentsFor(Hardcore.World).Num(), 0);
	TestFalse(TEXT("**the Solo Self-Found character learned into its own record**"), bSoloIntoTheAccount);
	TestEqual(TEXT("and knows only that"), Describe(UCataclysmForgeCraft::LearnedEnchantmentsFor(Solo.World)),
			  DoubleShield.ToString());
	TestTrue(TEXT("which is its own"), Solo.State->GetOwnLearnedEnchantments().Contains(DoubleShield));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE4. The record through a save and a load, and an older file without it, which loads with nothing learned.
// --------------------------------------------------------------------------------------------------------------------
/**
 * An account record holding the health row comes back from its JSON holding it. A Solo Self-Found character's own
 * record goes into its character record (`FCataclysmSaveGather::CharacterFrom`) and back onto a player state
 * (`FCataclysmSaveApply::CharacterInto`). The committed account and character files, with their `LearnedEnchantments`
 * taken out as a file written before this slice would be, still load, with nothing learned: no version is raised.
 * CONTROL: the files as committed hold their field and load it. Prints "LEARNED SAVE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsSaveTest,
	"Cataclysm.LearnedEnchantments.TheRecordIsSavedAndLoadedAndAnOlderFileWithoutItLoadsWithNothingLearned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsSaveTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const FName InTheFiles(TEXT("Positive_This_weapon_has_5_20_more_damage_for_every_100"));

	// THE ACCOUNT RECORD THROUGH ITS JSON.
	UCataclysmAccountSave* Written = NewObject<UCataclysmAccountSave>();
	Written->SchemaVersion = UCataclysmAccountSave::SchemaVersionNow;
	Written->LearnedEnchantments = {MoreHealth};
	FString Json;
	FString Error;
	if (!TestTrue(TEXT("set-up: the account record converts to JSON"), FCataclysmSaveStorage::ToJson(Written, Json, Error)))
	{
		AddError(Error);
		return false;
	}
	ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::NotValidJson;
	FString Message;
	const UCataclysmAccountSave* Read = Cast<UCataclysmAccountSave>(FCataclysmSaveStorage::FromJson(
		Json, UCataclysmAccountSave::StaticClass(), GetTransientPackage(), Result, Message));
	TestTrue(TEXT("**the account record keeps the health row**"),
			 Read != nullptr && Read->LearnedEnchantments.Num() == 1 && Read->LearnedEnchantments[0] == MoreHealth);

	// A SOLO SELF-FOUND CHARACTER'S OWN, GATHERED AND APPLIED.
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.State->SetOwnLearnedEnchantments({DoubleShield});
	UCataclysmCharacterSave* Gathered = NewObject<UCataclysmCharacterSave>();
	const bool bGathered = FCataclysmSaveGather::CharacterFrom(*Scene.Character, *Gathered);
	TestTrue(TEXT("**the character record holds the character's own enchantments**"),
			 bGathered && Gathered->LearnedEnchantments.Contains(DoubleShield));
	Scene.State->SetOwnLearnedEnchantments({});
	int32 SkillsRefused = 0;
	FString Why;
	FCataclysmSaveApply::CharacterInto(*Gathered, *Scene.Character, SkillsRefused, Why);
	TestTrue(TEXT("**and a load puts it back on the player state**"),
			 Scene.State->GetOwnLearnedEnchantments().Contains(DoubleShield));

	// THE COMMITTED FILES, WITH AND WITHOUT THE FIELD.
	struct FOlder
	{
		const TCHAR* FileName;
		UClass* Class;
	};
	const FOlder Files[] = {
		{TEXT("Account_v8.json"), UCataclysmAccountSave::StaticClass()},
		{TEXT("Character_v19.json"), UCataclysmCharacterSave::StaticClass()},
	};
	for (const FOlder& File : Files)
	{
		FString Text;
		FString Reason;
		if (!CataclysmSaveFixtures::Read(File.FileName, Text, Reason))
		{
			AddError(Reason);
			return false;
		}
		auto LearnedOf = [](const UCataclysmSaveRecord* Record) -> const TArray<FName>*
		{
			if (const UCataclysmAccountSave* Account = Cast<UCataclysmAccountSave>(Record))
			{
				return &Account->LearnedEnchantments;
			}
			if (const UCataclysmCharacterSave* Character = Cast<UCataclysmCharacterSave>(Record))
			{
				return &Character->LearnedEnchantments;
			}
			return nullptr;
		};
		const UCataclysmSaveRecord* AsCommitted =
			FCataclysmSaveStorage::FromJson(Text, File.Class, GetTransientPackage(), Result, Message);
		const TArray<FName>* Committed = LearnedOf(AsCommitted);
		TestTrue(FString::Printf(TEXT("CONTROL: %s as committed holds its enchantment"), File.FileName),
				 Committed != nullptr && Committed->Contains(InTheFiles));

		// THE OLDER SHAPE: the field's block taken out, from its key to the closing bracket and comma.
		const int32 Start = Text.Find(TEXT("\t\"LearnedEnchantments\": ["));
		const int32 End = Start == INDEX_NONE ? INDEX_NONE : Text.Find(TEXT("],"), ESearchCase::CaseSensitive,
																	   ESearchDir::FromStart, Start);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s carries a LearnedEnchantments block to take out"), File.FileName),
					  Start != INDEX_NONE && End != INDEX_NONE))
		{
			return false;
		}
		int32 Cut = End + 2;
		while (Cut < Text.Len() && (Text[Cut] == TCHAR('\r') || Text[Cut] == TCHAR('\n')))
		{
			++Cut;
		}
		const FString Older = Text.Left(Start) + Text.Mid(Cut);
		if (!TestFalse(FString::Printf(TEXT("the older %s really is missing the field"), File.FileName),
					   Older.Contains(TEXT("LearnedEnchantments"))))
		{
			return false;
		}
		const UCataclysmSaveRecord* Loaded =
			FCataclysmSaveStorage::FromJson(Older, File.Class, GetTransientPackage(), Result, Message);
		const TArray<FName>* Learned = LearnedOf(Loaded);
		AddInfo(FString::Printf(TEXT("LEARNED SAVE: %s without the field: %s, %s"), File.FileName,
								Loaded != nullptr ? TEXT("loads") : *Message,
								Learned != nullptr ? *Describe(*Learned) : TEXT("no record")));
		TestNotNull(*FString::Printf(TEXT("**%s without the field still loads**"), File.FileName), Loaded);
		TestTrue(TEXT("**with nothing learned**"), Learned != nullptr && Learned->IsEmpty());
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE5. What a piece is offered: what is learned that a drop on it could roll.
// --------------------------------------------------------------------------------------------------------------------
/**
 * With the health row, the any-slot socket row, the weapons-only leech row, the War Sword's Combat Stance row and the War
 * Axe's Thrown Axe row learned: a War sword is offered the socket row, the leech row and its own skill's row, not the
 * axe's and not the health row, which rolls on no weapon; a ring with no weapon held is offered the health row, the
 * socket row and both skill rows, not the weapons-only row; a chest is offered the health and socket rows only. Archon's
 * Aegis, learned too, is offered on all three, as a set's piece can be any (2026-12-30). A row
 * the sword already carries is not offered, and nothing learned offers nothing. Prints "OFFERED". The slots are those of
 * slot-specific enchantments (2026-12-17); until then the health row named no slot and the socket row named Weapon.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsOfferedTest,
	"Cataclysm.LearnedEnchantments.AWeaponIsOfferedItsOwnSkillsARingAnySkillAndOtherSlotsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsOfferedTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestTrue(TEXT("set-up: the tables"), Positives != nullptr && Bases != nullptr))
	{
		return false;
	}
	const TArray<FName> Learned = {MoreHealth, FitsAny, LeechMore, SwordSkill, AxeSkill, ArchonsAegis};
	const TArray<FName> Sword = UCataclysmForge::ChosenEnchantmentCandidatesFor(MasterfulSword(), Learned, Bases, Positives);
	const TArray<FName> Ring = UCataclysmForge::ChosenEnchantmentCandidatesFor(PieceOf(TEXT("Ring_Band")), Learned, Bases,
																			   Positives);
	const TArray<FName> Chest = UCataclysmForge::ChosenEnchantmentCandidatesFor(PieceOf(TEXT("Chest_Cuirass")), Learned,
																				Bases, Positives);
	FCataclysmItem Carrying = MasterfulSword();
	Carrying.Enchantments = {Pair(FitsAny, NoArmour)};
	Carrying.EnchantmentCount = 1;
	const TArray<FName> Already = UCataclysmForge::ChosenEnchantmentCandidatesFor(Carrying, Learned, Bases, Positives);
	const TArray<FName> NothingLearned = UCataclysmForge::ChosenEnchantmentCandidatesFor(MasterfulSword(), {}, Bases, Positives);
	AddInfo(FString::Printf(TEXT("OFFERED: sword %s; ring %s; chest %s; sword carrying the socket row %s"),
							*Describe(Sword), *Describe(Ring), *Describe(Chest), *Describe(Already)));

	TestTrue(TEXT("**the sword: the socket row, the leech row, its own skill's row and the set's**"),
			 Sword.Num() == 4 && Sword.Contains(FitsAny) && Sword.Contains(LeechMore) && Sword.Contains(SwordSkill));
	TestFalse(TEXT("**not the axe's**"), Sword.Contains(AxeSkill));
	TestFalse(TEXT("**not the health row, which rolls on no weapon**"), Sword.Contains(MoreHealth));
	TestTrue(TEXT("**the ring: the health row, the socket row, both skills' rows and the set's**"),
			 Ring.Num() == 5 && Ring.Contains(MoreHealth) && Ring.Contains(FitsAny) && Ring.Contains(SwordSkill)
				 && Ring.Contains(AxeSkill));
	TestFalse(TEXT("**not the weapons-only row**"), Ring.Contains(LeechMore));
	TestTrue(TEXT("**the chest: the health row, the socket row and the set's only**"),
			 Chest.Num() == 3 && Chest.Contains(MoreHealth) && Chest.Contains(FitsAny));
	TestTrue(TEXT("**a set's row, learned, is offered on every slot**"),
			 Sword.Contains(ArchonsAegis) && Ring.Contains(ArchonsAegis) && Chest.Contains(ArchonsAegis));
	TestFalse(TEXT("**a row the piece carries is not offered again**"), Already.Contains(FitsAny));
	TestEqual(TEXT("CONTROL: nothing learned offers nothing"), NothingLearned.Num(), 0);
	TestTrue(TEXT("sorted by row name"), Algo::IsSorted(Sword, FNameLexicalLess()));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE6. What the chosen craft takes, and what it refuses.
// --------------------------------------------------------------------------------------------------------------------
/**
 * On a Masterful War sword with no residue and the health row learned: one Aetherial Shard, residue 0 to 10, 4 days, and
 * the gold Imprint asks of the same piece. Refused: a row not learned, a learned row the piece cannot take, no shard.
 * And for the pieces Imprint refuses, with Imprint's own words: a sword with three affixes, one holding four
 * enchantments, one below the gear level a Legendary needs. Prints "CHOSEN COST".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsCostTest,
	"Cataclysm.LearnedEnchantments.TheChosenCraftTakesAShardTenResidueFourDaysAndRefusesWhatImprintRefuses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsCostTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Rarity = UCataclysmDropRoll::LoadGearRarityTable();
	if (!TestNotNull(TEXT("set-up: the gear rarity table"), Rarity))
	{
		return false;
	}
	const FCataclysmItem Sword = MasterfulSword();
	const TArray<FName> Learned = {MoreHealth, AxeSkill};
	const TArray<FName> Offered = {MoreHealth};
	const FCataclysmForgeEnchantmentWork Plan =
		UCataclysmForge::ChosenEnchantmentOf(Sword, MoreHealth, Learned, Offered, 1, Rarity, 1, 1000000);
	const FCataclysmForgeEnchantmentWork Imprint = UCataclysmForge::ImprintOf(Sword, 1, Rarity, 1, 1000000);
	AddInfo(FString::Printf(TEXT("CHOSEN COST: %s; %s, residue %.0f to %.0f, %d days, %lld gold (Imprint %lld gold, %d days)"),
							Plan.bPossible ? TEXT("possible") : *Plan.Refusal, *Plan.Material.ToString(),
							Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Imprint.Gold, Imprint.Days));
	TestTrue(TEXT("**possible**"), Plan.bPossible);
	TestTrue(TEXT("an imprint of a chosen enchantment, naming it"), Plan.bImprint && Plan.bChosen && Plan.Chosen == MoreHealth);
	TestEqual(TEXT("**one Aetherial Shard**"), Plan.Material, Shard);
	TestEqual(TEXT("**10 residue**"), Plan.ResidueAfter - Plan.ResidueBefore, 10.0f, 0.001f);
	TestEqual(TEXT("**4 days**"), Plan.Days, 4);
	// 1,000 GOLD: its 4 base days at the sheet's 250 a day, as every forge row is priced (the coordinating session,
	// 2026-12-17). The sword carries no residue and the tier is 1, so no multiplier applies.
	TestEqual(TEXT("**1,000 gold, its 4 days' price**"), Plan.Gold, static_cast<int64>(1000));
	TestEqual(TEXT("CONTROL: Imprint asks 500 of the same piece, its 2 days' price"), Imprint.Gold, static_cast<int64>(500));
	TestEqual(TEXT("CONTROL: Imprint takes 2 days"), Imprint.Days, 2);
	TestEqual(TEXT("and becomes Legendary"), static_cast<int32>(Plan.RarityAfter), static_cast<int32>(ECataclysmRarity::Legendary));

	const FCataclysmForgeEnchantmentWork NotLearned =
		UCataclysmForge::ChosenEnchantmentOf(Sword, DoubleShield, Learned, Offered, 1, Rarity, 1, 1000000);
	const FCataclysmForgeEnchantmentWork NotOffered =
		UCataclysmForge::ChosenEnchantmentOf(Sword, AxeSkill, Learned, Offered, 1, Rarity, 1, 1000000);
	const FCataclysmForgeEnchantmentWork NoShard =
		UCataclysmForge::ChosenEnchantmentOf(Sword, MoreHealth, Learned, Offered, 0, Rarity, 1, 1000000);
	TestEqual(TEXT("**a row not learned is refused**"), NotLearned.Refusal,
			  FString(TEXT("That enchantment is not learned. Dismantle a piece that has it.")));
	TestEqual(TEXT("**a learned row the piece cannot take is refused**"), NotOffered.Refusal,
			  FString(TEXT("That piece cannot take that enchantment.")));
	TestEqual(TEXT("**no shard: refused**"), NoShard.Refusal,
			  FString(TEXT("Imprinting a chosen enchantment takes an Aetherial Shard; 0 held.")));

	// THE PIECES IMPRINT REFUSES, REFUSED IN IMPRINT'S WORDS: the one check both call.
	FCataclysmItem ThreeAffixes = MasterfulSword();
	ThreeAffixes.Affixes.SetNum(3);
	FCataclysmItem FourEnchantments = MasterfulSword();
	FourEnchantments.EnchantmentCount = UCataclysmItemValues::EnchantmentSlotsPerPiece;
	FCataclysmItem TooLow = MasterfulSword();
	TooLow.GearLevel = 1;
	for (const FCataclysmItem& Refused : {ThreeAffixes, FourEnchantments, TooLow})
	{
		const FCataclysmForgeEnchantmentWork Chosen =
			UCataclysmForge::ChosenEnchantmentOf(Refused, MoreHealth, Learned, Offered, 1, Rarity, 1, 1000000);
		const FCataclysmForgeEnchantmentWork Random = UCataclysmForge::ImprintOf(Refused, 1, Rarity, 1, 1000000);
		AddInfo(FString::Printf(TEXT("CHOSEN COST: refused \"%s\"; Imprint \"%s\""), *Chosen.Refusal, *Random.Refusal));
		TestFalse(TEXT("**a piece Imprint refuses is refused**"), Chosen.bPossible);
		TestEqual(TEXT("**in Imprint's words**"), Chosen.Refusal, Random.Refusal);
		TestFalse(TEXT("CONTROL: and Imprint refuses it"), Random.bPossible || Random.Refusal.IsEmpty());
	}
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE7. The chosen craft in the world: the benefit chosen, the drawback drawn at or below its weight.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A Solo Self-Found player with the War Sword's Combat Stance row and the health row learned imprints Combat Stance on a
 * carried Masterful War sword with 150 residue: one shard leaves the bag, 5 days pass (4 base and 1 for the residue), the
 * residue rises by 10, and the sword holds one pair whose benefit is Combat Stance and whose drawback is the one `UCataclysmForge::DrawChosenEnchantment` draws
 * from the sword as it stood on that day, at or below weight 3. Over the first 60 days, the energy shield row, at weight
 * 1, is never paired with a drawback above weight 1. CONTROL: the axe's row, learned too, is refused on the sword. Prints
 * "CHOSEN IMPRINT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsImprintTest,
	"Cataclysm.LearnedEnchantments.TheChosenCraftAddsTheBenefitChosenWithADrawbackAtOrBelowItsWeight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsImprintTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negatives = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the tables"), Scene.IsUsable() && Positives && Negatives && Bases))
	{
		return false;
	}
	Scene.State->SetOwnLearnedEnchantments({MoreHealth, SwordSkill, AxeSkill});
	const int32 Cell = Scene.Bag()->AddItem(MasterfulSword(150.0f));
	Scene.Bag()->AddMaterial(Shard, 1);
	const FCataclysmItem Before = *Scene.Bag()->ItemAt(Cell);
	const FCataclysmForgeTarget Target = FCataclysmForgeTarget::Carried(Cell);

	const FCataclysmForgeEnchantmentWork Axe = UCataclysmForgeCraft::ChosenEnchantmentPlanFor(Scene.World, Target, AxeSkill);
	TestEqual(TEXT("CONTROL: the axe's row, learned, is refused on the sword"), Axe.Refusal,
			  FString(TEXT("That piece cannot take that enchantment.")));

	// THE PAIR PREDICTED, FROM THE SWORD AS IT STANDS AND THE DAY NOW, as the craft draws it.
	FCataclysmRolledEnchantment Predicted;
	FRandomStream Ignored;
	const bool bPredicted = UCataclysmForge::DrawChosenEnchantment(Before, SwordSkill, Bases, Positives, Negatives,
																   Scene.Run->WalkSeedMask, Scene.Run->Day(), Predicted,
																   Ignored);
	const int32 DayBefore = Scene.Run->Day();
	FCataclysmForgeEnchantmentWork Done;
	FString Message;
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::ImprintChosen(Scene.World, Target, SwordSkill, false, Done, Message);
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	AddInfo(FString::Printf(TEXT("CHOSEN IMPRINT: %s; drawn %s / %s (predicted %s); days %d; residue %.0f; shards %d"),
							Result == ECataclysmForgeResult::Done ? TEXT("done") : *Message,
							*Done.Drawn.Positive.ToString(), *Done.Drawn.Negative.ToString(),
							*Predicted.Negative.ToString(), Scene.Run->Day() - DayBefore,
							After != nullptr ? After->Residue : -1.0f, Scene.Bag()->CountOfMaterial(Shard)));
	TestTrue(TEXT("set-up: the pair was predicted"), bPredicted);
	TestEqual(TEXT("the craft is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	if (!TestNotNull(TEXT("the sword is still in the bag"), After))
	{
		return false;
	}
	// THE PAIR IS READ ONLY WHEN THERE IS ONE, so a refused craft fails this test rather than stopping the run (a
	// guard proof of the learned check found that on 2026-12-17).
	const bool bOnePair = After->Enchantments.Num() == 1;
	TestTrue(TEXT("**one pair, its benefit the one chosen**"), bOnePair && After->Enchantments[0].Positive == SwordSkill);
	if (bOnePair)
	{
		TestEqual(TEXT("**its drawback the one drawn from the sword as it stood, on that day**"),
				  After->Enchantments[0].Negative, Predicted.Negative);
		TestTrue(TEXT("**at or below the benefit's weight**"),
				 WeightOf(Negatives, After->Enchantments[0].Negative) > 0.0f
					 && WeightOf(Negatives, After->Enchantments[0].Negative) <= WeightOf(Positives, SwordSkill));
	}
	TestEqual(TEXT("the enchantment count"), After->EnchantmentCount, 1);
	TestEqual(TEXT("**4 base days and 1 for the 150 residue: 5 forge days, one day of the run**"), Scene.Run->Day(),
			  DayBefore + 1);
	TestEqual(TEXT("**the residue rose by 10**"), After->Residue, 160.0f, 0.001f);
	TestEqual(TEXT("**the shard left the bag**"), Scene.Bag()->CountOfMaterial(Shard), 0);

	// THE WEIGHT FLOOR, OVER DAYS: a weight 1 benefit is never paired above weight 1.
	int32 AboveTheFloor = 0;
	int32 Drawn = 0;
	for (int32 Day = 1; Day <= 60; ++Day)
	{
		FCataclysmRolledEnchantment Each;
		if (UCataclysmForge::DrawChosenEnchantment(MasterfulSword(), DoubleShield, Bases, Positives, Negatives,
												   Scene.Run->WalkSeedMask, Day, Each, Ignored))
		{
			++Drawn;
			AboveTheFloor += WeightOf(Negatives, Each.Negative) > 1.0f ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("CHOSEN IMPRINT: weight 1 benefit, 60 days: %d drawn, %d above weight 1"), Drawn,
							AboveTheFloor));
	TestEqual(TEXT("set-up: a drawback was drawn on every day"), Drawn, 60);
	TestEqual(TEXT("**never above the benefit's weight**"), AboveTheFloor, 0);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE7b. A set's enchantment, learned and chosen, comes with the set's own drawback.
// --------------------------------------------------------------------------------------------------------------------
/**
 * "Set equipment's drawbacks should be tied to the set" (`docs/Cataclysm_GDD_v2.md`), so a chosen Archon's Aegis is
 * paired with the set's drawback on every one of 30 days and never with a drawn one. The craft in the world puts that
 * pair on the sword, the plan says the drawback is the set's before it is paid for, and the question says so in words.
 * CONTROL: the plan for a general row says its drawback is drawn. Prints "SET IMPRINT".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsSetImprintTest,
	"Cataclysm.LearnedEnchantments.ALearnedSetsEnchantmentIsImprintedWithTheSetsOwnDrawback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsSetImprintTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negatives = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the tables"), Scene.IsUsable() && Positives && Negatives && Bases))
	{
		return false;
	}
	int32 Own = 0;
	FRandomStream Ignored;
	for (int32 Day = 1; Day <= 30; ++Day)
	{
		FCataclysmRolledEnchantment Each;
		Own += UCataclysmForge::DrawChosenEnchantment(MasterfulSword(), ArchonsAegis, Bases, Positives, Negatives,
													  Scene.Run->WalkSeedMask, Day, Each, Ignored)
				&& Each.Positive == ArchonsAegis && Each.Negative == ArchonsDrawback
			? 1 : 0;
	}
	TestEqual(TEXT("**the set's own drawback on each of 30 days**"), Own, 30);

	Scene.State->SetOwnLearnedEnchantments({ArchonsAegis, SwordSkill});
	const int32 Cell = Scene.Bag()->AddItem(MasterfulSword());
	Scene.Bag()->AddMaterial(Shard, 1);
	const FCataclysmForgeTarget Target = FCataclysmForgeTarget::Carried(Cell);
	const FCataclysmForgeEnchantmentWork General =
		UCataclysmForgeCraft::ChosenEnchantmentPlanFor(Scene.World, Target, SwordSkill);
	const FCataclysmForgeEnchantmentWork Plan =
		UCataclysmForgeCraft::ChosenEnchantmentPlanFor(Scene.World, Target, ArchonsAegis);
	TestTrue(TEXT("**the set's is possible, and its plan says the drawback is the set's**"),
			 Plan.bPossible && Plan.bSetsDrawback);
	TestFalse(TEXT("CONTROL: a general row's is drawn"), General.bSetsDrawback);

	FCataclysmForgeEnchantmentWork Done;
	FString Message;
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::ImprintChosen(Scene.World, Target, ArchonsAegis, false, Done, Message);
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	const bool bOnePair = After != nullptr && After->Enchantments.Num() == 1;
	AddInfo(FString::Printf(TEXT("SET IMPRINT: %s; %s / %s; preview \"%s\""),
							Result == ECataclysmForgeResult::Done ? TEXT("done") : *Message,
							bOnePair ? *After->Enchantments[0].Positive.ToString() : TEXT("no pair"),
							bOnePair ? *After->Enchantments[0].Negative.ToString() : TEXT("no pair"),
							*UCataclysmForgeLayout::ChosenEnchantmentPreview(ArchonsAegis, Positives, Negatives)));
	TestTrue(TEXT("**the sword holds the set's pair**"),
			 bOnePair && After->Enchantments[0].Positive == ArchonsAegis
				 && After->Enchantments[0].Negative == ArchonsDrawback);
	TestTrue(TEXT("**the screen names the set's drawback before it is paid for**"),
			 UCataclysmForgeLayout::ChosenEnchantmentPreview(ArchonsAegis, Positives, Negatives)
				 .EndsWith(TEXT(". Drawback: ") + UCataclysmForge::EnchantmentTextOf(ArchonsDrawback, Negatives)));
	TestTrue(TEXT("CONTROL: and says a general row's is drawn"),
			 UCataclysmForgeLayout::ChosenEnchantmentPreview(SwordSkill, Positives, Negatives)
				 .EndsWith(TEXT(". Drawback: drawn at random")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE8. The random Imprint stays, and learning does not gate it.
// --------------------------------------------------------------------------------------------------------------------
/**
 * With nothing learned, a Masterful War sword is offered the random Imprint and it is possible; the chosen craft is
 * refused as not learned. The random Imprint then draws the pair `UCataclysmForge::DrawImprint` draws, from every
 * enchantment, learned or not. Prints "RANDOM STAYS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsRandomTest,
	"Cataclysm.LearnedEnchantments.TheRandomImprintStaysAndLearningDoesNotGateIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsRandomTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	const UDataTable* Negatives = UCataclysmDropRoll::LoadNegativeEnchantmentTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the tables"), Scene.IsUsable() && Positives && Negatives && Bases))
	{
		return false;
	}
	const int32 Cell = Scene.Bag()->AddItem(MasterfulSword());
	Scene.Bag()->AddMaterial(Shard, 1);
	const FCataclysmItem Before = *Scene.Bag()->ItemAt(Cell);
	const FCataclysmForgeTarget Target = FCataclysmForgeTarget::Carried(Cell);
	const FCataclysmForgeEnchantmentWork Random = UCataclysmForgeCraft::ImprintPlanFor(Scene.World, Target);
	const FCataclysmForgeEnchantmentWork Chosen = UCataclysmForgeCraft::ChosenEnchantmentPlanFor(Scene.World, Target, MoreHealth);
	TestTrue(TEXT("**nothing learned: the random Imprint is possible**"), Random.bPossible);
	TestEqual(TEXT("**and the chosen craft is refused as not learned**"), Chosen.Refusal,
			  FString(TEXT("That enchantment is not learned. Dismantle a piece that has it.")));

	FCataclysmRolledEnchantment Predicted;
	FRandomStream Ignored;
	const bool bPredicted = UCataclysmForge::DrawImprint(Before, Bases, Positives, Negatives, Scene.Run->WalkSeedMask,
														 Scene.Run->Day(), Predicted, Ignored);
	FCataclysmForgeEnchantmentWork Done;
	FString Message;
	const ECataclysmForgeResult Result = UCataclysmForgeCraft::Imprint(Scene.World, Target, false, Done, Message);
	AddInfo(FString::Printf(TEXT("RANDOM STAYS: %s; drawn %s (predicted %s)"),
							Result == ECataclysmForgeResult::Done ? TEXT("done") : *Message,
							*Done.Drawn.Positive.ToString(), *Predicted.Positive.ToString()));
	TestTrue(TEXT("set-up: the pair was predicted"), bPredicted);
	TestEqual(TEXT("the random Imprint is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	TestEqual(TEXT("**the pair DrawImprint draws, learned or not**"), Done.Drawn.Positive, Predicted.Positive);
	TestFalse(TEXT("and it is not a chosen imprint"), Done.bChosen);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE9. The Learned tab's list: every enchantment that can be learned, with what is learned marked.
// --------------------------------------------------------------------------------------------------------------------
/**
 * With the health row and the War Sword's Combat Stance row learned: the list holds every row of the positive table a piece
 * can carry, so of a set's rows the one its pieces have and not the two that count them, in the table's order; the health row is marked learned, Generic and tagged for its seven slots; Combat Stance is learned, a skill's,
 * of the Sword and War, and names no slot; the socket row is not learned and carries all eleven slot tags; Archon's Aegis
 * is listed and its 6-piece row is not. Prints "LEARNED LIST". The slot tags are those of slot-specific enchantments (2026-12-17).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsListTest,
	"Cataclysm.LearnedEnchantments.TheLearnedListHoldsEveryRowAPieceCanCarryWithTheLearnedMarked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsListTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the table"), Scene.IsUsable() && Positives))
	{
		return false;
	}
	Scene.State->SetOwnLearnedEnchantments({MoreHealth, SwordSkill});
	const TArray<FCataclysmLearnedEnchantment> List = UCataclysmForgeCraft::LearnedEnchantmentListFor(Scene.World);
	int32 Sets = 0;
	TSet<int32> SetIds;
	int32 Waiting = 0;
	for (const FName Row : Positives->GetRowNames())
	{
		const FCataclysmEnchantmentRow* Found = Positives->FindRow<FCataclysmEnchantmentRow>(Row, TEXT("LE9"), false);
		if (Found != nullptr && UCataclysmDropRoll::EnchantmentSetId(*Found) > 0)
		{
			++Sets;
			SetIds.Add(UCataclysmDropRoll::EnchantmentSetId(*Found));
		}
		Waiting += Found != nullptr && Found->WaitsForItsLook ? 1 : 0;
	}
	auto Find = [&List](FName Row) { return List.FindByPredicate([Row](const FCataclysmLearnedEnchantment& Line)
		{ return Line.Positive == Row; }); };
	const FCataclysmLearnedEnchantment* Health = Find(MoreHealth);
	const FCataclysmLearnedEnchantment* Stance = Find(SwordSkill);
	const FCataclysmLearnedEnchantment* Sockets = Find(FitsAny);
	int32 LearnedCount = 0;
	for (const FCataclysmLearnedEnchantment& Line : List)
	{
		LearnedCount += Line.bLearned ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("LEARNED LIST: %d rows of %d, %d rows of %d sets, %d that wait for their look; %d learned"),
							List.Num(), Positives->GetRowNames().Num(), Sets, SetIds.Num(), Waiting, LearnedCount));
	TestEqual(TEXT("**every row but those that wait for their look, and one for each set**"), List.Num(),
			  Positives->GetRowNames().Num() - Sets + SetIds.Num() - Waiting);
	// 502 SINCE DEMONIC'S SECOND DELIVERY BATCH (2026-12-18): four benefit rows, none of them a set's. It was 498.
	// 503 SINCE MOLTEN CLEAVE'S LINE ACROSS ITS ARC (2026-12-18): that batch's fifth row, DEM-GAX-H-1, not a set's.
	// 504 SINCE PALE VAULT'S FISSURE (2026-12-19): one row, DTH-SPR-M-5, not a set's. PREDICTED, not yet measured.
	// 509 SINCE DEMONIC'S FIFTH DELIVERY BATCH (2026-12-19): five rows, DEM-HAM-U-4, DEM-FST-S-5, DEM-WND-M-1,
	// DEM-GS-H-5 and DEM-FST-P-3, none of them a set's. PREDICTED, not yet measured.
	// 514 SINCE DEMONIC'S FOURTH DELIVERY BATCH (2026-12-19): five rows, DEM-SW-S-6, DEM-DAG-H-2, DEM-DAG-U-1,
	// DEM-GAX-P-5 and DEM-STF-U-5, none of them a set's. PREDICTED, not yet measured.
	// 547 SINCE THE WORKBOOK ROWS OF THIRTY-THREE CODE-BUILT SKILL ENCHANTMENTS (2026-12-19,
	// `apply_code_built_rows_batch10_2026_12_19`), none of them a set's. MEASURED by the narrow run on `b06e19434`.
	// 554 SINCE THE WORKBOOK ROWS OF WAR'S AND DEATH'S FIFTH DELIVERY BATCHES (2026-12-20,
	// `apply_code_built_rows_batch11_2026_12_20`): seven rows, none of them a set's. MEASURED by the narrow run on `1aaa455ee`.
	// 568 SINCE THE ROWS FOR SKILLS NO ITEM COULD ENCHANT (2026-12-21,
	// `apply_code_built_rows_batch12_2026_12_21`): fourteen rows, none of them a set's. PREDICTED, not yet measured.
	// 575 SINCE A SECOND ENCHANTMENT FOR SEVEN SKILLS THAT HAD ONE (2026-12-21,
	// `apply_code_built_rows_batch13_2026_12_21`): seven rows, none of them a set's. PREDICTED, not yet measured.
	// 585 SINCE A SECOND ENCHANTMENT FOR TEN HEAVY SKILLS THAT HAD ONE (2026-12-22,
	// `apply_code_built_rows_batch14_2026_12_22`): ten rows, none of them a set's. PREDICTED, not yet measured.
	// STILL 585 WITH THE ENCHANTMENTS FOR SINGLE VOID SKILLS (2026-12-23, `apply_void_skill_enchantments_2026_12_23`): each
	// waits for its look and joins this list when that is in the game (`FCataclysmEnchantmentRow::WaitsForItsLook`).
	// 623 SINCE 24 OF THE VOID'S ROWS HAVE THEIR LOOKS (2027-01-01), as the run counted them; 599 before, with one row for each of the fourteen sets.
	// 645 SINCE 22 MORE OF THEM HAVE THEIRS (2027-01-02), as the run counted them.
	TestEqual(TEXT("as counted: 645"), List.Num(), 645);
	TestEqual(TEXT("**two learned**"), LearnedCount, 2);
	// THE SLOT TAGS ARE SINCE SLOT-SPECIFIC ENCHANTMENTS (2026-12-17): until then the health row named none and the
	// socket row named Weapon alone.
	TestTrue(TEXT("**the health row: learned, Generic, its seven slots, its sentence**"),
			 Health != nullptr && Health->bLearned && !Health->bSkill && !Health->bAura
				 && Health->SlotTags == TArray<FString>({TEXT("Head"), TEXT("Chest"), TEXT("Shoulders"), TEXT("Pants"),
														 TEXT("Boots"), TEXT("Belt"), TEXT("Ring")})
				 && Health->Text == TEXT("Gain 10%-30% increased health"));
	TestTrue(TEXT("**Combat Stance: learned, a skill's, the Sword and War**"),
			 Stance != nullptr && Stance->bLearned && Stance->bSkill && Stance->WeaponTag == TEXT("Item.Weapon.Sword")
				 && Stance->DamageType == TEXT("War"));
	TestTrue(TEXT("**the socket row: not learned, all eleven slot tags**"),
			 Sockets != nullptr && !Sockets->bLearned && Sockets->SlotTags.Num() == 11);
	TestTrue(TEXT("**Combat Stance names no slot: the scope rule holds it to weapons and rings**"),
			 Stance != nullptr && Stance->SlotTags.IsEmpty());
	TestTrue(TEXT("**a set's row is listed, not yet learned**"),
			 Find(ArchonsAegis) != nullptr && !Find(ArchonsAegis)->bLearned);
	TestNull(TEXT("**and its 6-piece row is not**"), Find(ArchonsSix));
	TestTrue(TEXT("in the table's order"), List.Num() > 1 && List[0].Positive == Positives->GetRowNames()[0]);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE9b. The Learned tab lists an enchantment only under a slot it can roll on.
// --------------------------------------------------------------------------------------------------------------------
/**
 * The Learned tab asks the drop's own rule (`UCataclysmDropRoll::EnchantmentCanBeOnSlot`, through
 * `UCataclysmForgeLayout::LearnedEnchantmentsOn`), the coordinating session's ruling of 2026-12-17. The War Sword's
 * Combat Stance row names no slot and is a skill's, so it is listed under Weapon and Ring and not under Chest, where no
 * drop can roll it; until that day the tab listed it under every slot. CONTROLS, generic rows by their slot tags: the
 * health row is listed under Chest and Ring and not Weapon; the weapons-only leech row under Weapon alone. And every row
 * listed under a slot is one the drop's rule allows there, on all eleven. Prints "LEARNED TAB SLOTS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsTabSlotsTest,
	"Cataclysm.LearnedEnchantments.TheLearnedTabListsAnEnchantmentOnlyUnderTheSlotsItCanRollOn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsTabSlotsTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the table"), Scene.IsUsable() && Positives))
	{
		return false;
	}
	const TArray<FCataclysmLearnedEnchantment> List = UCataclysmForgeCraft::LearnedEnchantmentListFor(Scene.World);
	auto ListedOn = [&List](FName Row, const TCHAR* Slot)
	{
		return UCataclysmForgeLayout::LearnedEnchantmentsOn(List, Slot).ContainsByPredicate(
			[Row](const FCataclysmLearnedEnchantment& Line) { return Line.Positive == Row; });
	};
	AddInfo(FString::Printf(TEXT("LEARNED TAB SLOTS: Combat Stance under Weapon %d, Ring %d, Chest %d; the health row "
								 "under Weapon %d, Chest %d; the leech row under Weapon %d, Chest %d"),
							static_cast<int32>(ListedOn(SwordSkill, TEXT("Weapon"))),
							static_cast<int32>(ListedOn(SwordSkill, TEXT("Ring"))),
							static_cast<int32>(ListedOn(SwordSkill, TEXT("Chest"))),
							static_cast<int32>(ListedOn(MoreHealth, TEXT("Weapon"))),
							static_cast<int32>(ListedOn(MoreHealth, TEXT("Chest"))),
							static_cast<int32>(ListedOn(LeechMore, TEXT("Weapon"))),
							static_cast<int32>(ListedOn(LeechMore, TEXT("Chest")))));
	TestTrue(TEXT("**Combat Stance is listed under Weapon**"), ListedOn(SwordSkill, TEXT("Weapon")));
	TestTrue(TEXT("**and under Ring**"), ListedOn(SwordSkill, TEXT("Ring")));
	TestFalse(TEXT("**and not under Chest, where no drop rolls it**"), ListedOn(SwordSkill, TEXT("Chest")));
	TestTrue(TEXT("CONTROL: the health row is listed under Chest"), ListedOn(MoreHealth, TEXT("Chest")));
	TestTrue(TEXT("CONTROL: and under Ring"), ListedOn(MoreHealth, TEXT("Ring")));
	TestFalse(TEXT("CONTROL: and not under Weapon"), ListedOn(MoreHealth, TEXT("Weapon")));
	TestTrue(TEXT("CONTROL: the leech row is listed under Weapon"), ListedOn(LeechMore, TEXT("Weapon")));
	TestFalse(TEXT("CONTROL: and not under Chest"), ListedOn(LeechMore, TEXT("Chest")));

	// EVERY LINE LISTED UNDER EVERY SLOT IS ONE THE DROP'S RULE ALLOWS THERE, read from the table's own row.
	const TCHAR* Slots[] = {TEXT("Weapon"), TEXT("Head"), TEXT("Chest"), TEXT("Shoulders"), TEXT("Gloves"), TEXT("Pants"),
							TEXT("Boots"), TEXT("Belt"), TEXT("Ring"), TEXT("Necklace"), TEXT("Relic")};
	int32 Listed = 0;
	int32 Refused = 0;
	for (const TCHAR* Slot : Slots)
	{
		for (const FCataclysmLearnedEnchantment& Line : UCataclysmForgeLayout::LearnedEnchantmentsOn(List, Slot))
		{
			const FCataclysmEnchantmentRow* Row =
				Positives->FindRow<FCataclysmEnchantmentRow>(Line.Positive, TEXT("LE9b"), /*bWarnIfMissing=*/false);
			++Listed;
			Refused += Row == nullptr || !UCataclysmDropRoll::EnchantmentCanBeOnSlot(*Row, Slot) ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("LEARNED TAB SLOTS: %d lines listed over eleven slots, %d the drop's rule refuses"),
							Listed, Refused));
	TestTrue(TEXT("lines were listed"), Listed > 0);
	TestEqual(TEXT("**no line is listed under a slot the drop's rule refuses**"), Refused, 0);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE10. The Enchanter's row for a chosen enchantment.
// --------------------------------------------------------------------------------------------------------------------
/**
 * On a Masterful War sword offered the health row and Combat Stance there is ONE row, not two steps and an imprint (the
 * owner, 2026-12-27: "Right now you have to click through the entire list to find the one you want and that's terrible"):
 * "Imprint an enchantment you have learned..." until one is chosen, then "Imprint <its sentence>", a chosen imprint of
 * that row. The line says how many fit. A row not offered is no choice. Offered nothing: no row, and the line says so. A
 * sword with three affixes, which the random Imprint is not offered on, shows neither. Prints "CHOOSER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsChooserTest,
	"Cataclysm.LearnedEnchantments.TheEnchanterHasOneRowForALearnedEnchantmentAndItNamesTheOneChosen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsChooserTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	if (!TestNotNull(TEXT("set-up: the positive table"), Positives))
	{
		return false;
	}
	const FString Stance = UCataclysmForge::EnchantmentTextOf(SwordSkill, Positives);
	const TArray<FName> Offered = {MoreHealth, SwordSkill};
	const TArray<FCataclysmForgeEnchantmentAction> Before =
		UCataclysmForgeLayout::ChosenEnchantmentActionsFor(MasterfulSword(), Offered, NAME_None, Positives);
	const TArray<FCataclysmForgeEnchantmentAction> Shown =
		UCataclysmForgeLayout::ChosenEnchantmentActionsFor(MasterfulSword(), Offered, SwordSkill, Positives);
	const FString Line = UCataclysmForgeLayout::ChosenEnchantmentDetailFor(MasterfulSword(), Offered);
	const FString Empty = UCataclysmForgeLayout::ChosenEnchantmentDetailFor(MasterfulSword(), {});
	FCataclysmItem Three = MasterfulSword();
	Three.Affixes.SetNum(3);
	if (!TestTrue(TEXT("**one row, before a choice and after it**"), Before.Num() == 1 && Shown.Num() == 1))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CHOOSER: \"%s\"; \"%s\"; \"%s\"; offered nothing \"%s\""), *Before[0].Label,
							*Shown[0].Label, *Line, *Empty));
	TestEqual(TEXT("before a choice"), Before[0].Label, FString(TEXT("Imprint an enchantment you have learned...")));
	TestTrue(TEXT("which names none"), Before[0].Positive.IsNone());
	TestEqual(TEXT("**after it, the one chosen**"), Shown[0].Label, TEXT("Imprint ") + Stance);
	TestTrue(TEXT("**a chosen imprint of that row**"),
			 Shown[0].bImprint && Shown[0].bChosen && Shown[0].Positive == SwordSkill);
	TestEqual(TEXT("**the line**"), Line, FString(TEXT("You have learned 2 enchantments that fit that piece.")));
	TestTrue(TEXT("CONTROL: a row that is not offered is no choice"),
			 UCataclysmForgeLayout::ChosenEnchantmentActionsFor(MasterfulSword(), Offered, AxeSkill, Positives)[0]
				 .Positive.IsNone());
	TestEqual(TEXT("**offered nothing: no row**"),
			  UCataclysmForgeLayout::ChosenEnchantmentActionsFor(MasterfulSword(), {}, NAME_None, Positives).Num(), 0);
	TestEqual(TEXT("and the line says so"), Empty,
			  FString(TEXT("No enchantment you have learned fits that piece. Dismantling a piece teaches the enchantments "
						   "on it.")));
	TestEqual(TEXT("CONTROL: three affixes, no row"),
			  UCataclysmForgeLayout::ChosenEnchantmentActionsFor(Three, Offered, NAME_None, Positives).Num(), 0);
	TestTrue(TEXT("CONTROL: and no line"), UCataclysmForgeLayout::ChosenEnchantmentDetailFor(Three, Offered).IsEmpty());
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE10b. The list: what is in it, the filters and the search.
// --------------------------------------------------------------------------------------------------------------------
/**
 * The list for the health row, the leech row, the War Sword's and War Axe's rows and Archon's Aegis: by sentence, each with
 * its kind and note. The filters are All, General, One skill and Sets, no Auras since there is none; a list of one kind has
 * no filter. The search finds by a word of the sentence, by a word of the note, by all of several words in any order and
 * case, and by a tag that the sentence does not say; a word that is nowhere finds nothing. Prints "LIST".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsChoicesTest,
	"Cataclysm.LearnedEnchantments.TheEnchantersListIsSearchedByEveryWordTypedAndFilteredByKind",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsChoicesTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	using EFilter = ECataclysmEnchantmentFilter;
	const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
	if (!TestNotNull(TEXT("set-up: the positive table"), Positives))
	{
		return false;
	}
	const TArray<FCataclysmEnchantmentChoice> All = UCataclysmForgeLayout::EnchantmentChoicesFor(
		{SwordSkill, MoreHealth, ArchonsAegis, LeechMore, AxeSkill}, Positives);
	const auto Found = [&All](EFilter Filter, const TCHAR* Search)
	{
		TArray<FName> Rows;
		for (const FCataclysmEnchantmentChoice& Each :
			 UCataclysmForgeLayout::EnchantmentChoicesMatching(All, Filter, Search))
		{
			Rows.Add(Each.Positive);
		}
		return Rows;
	};
	const auto Of = [&All](FName Row)
	{ return All.FindByPredicate([Row](const FCataclysmEnchantmentChoice& Each) { return Each.Positive == Row; }); };
	for (const FCataclysmEnchantmentChoice& Each : All)
	{
		AddInfo(FString::Printf(TEXT("LIST: \"%s\" [%s] searched in \"%s\""), *Each.Text, *Each.Note, *Each.SearchWords));
	}
	if (!TestTrue(TEXT("set-up: all five are listed"),
				  All.Num() == 5 && Of(SwordSkill) && Of(AxeSkill) && Of(MoreHealth) && Of(LeechMore) && Of(ArchonsAegis)))
	{
		return false;
	}
	TestTrue(TEXT("**by sentence**"), Algo::IsSortedBy(All, [](const FCataclysmEnchantmentChoice& Each)
													   { return Each.Text.ToLower(); }));
	TestEqual(TEXT("**a skill's note names its weapon and damage type**"), Of(SwordSkill)->Note, FString(TEXT("War Sword")));
	TestEqual(TEXT("a set's says so"), Of(ArchonsAegis)->Note, FString(TEXT("Set")));
	TestTrue(TEXT("a general one has none"), Of(MoreHealth)->Note.IsEmpty());

	TestTrue(TEXT("**the filters: All, General, One skill, Sets**"),
			 UCataclysmForgeLayout::EnchantmentFiltersFor(All)
				 == TArray<EFilter>({EFilter::All, EFilter::General, EFilter::Skill, EFilter::Set}));
	TestEqual(TEXT("**one kind alone has no filter**"),
			  UCataclysmForgeLayout::EnchantmentFiltersFor(
				  UCataclysmForgeLayout::EnchantmentChoicesFor({MoreHealth, LeechMore}, Positives)).Num(), 0);
	TestEqual(TEXT("**One skill leaves the two skills' rows**"), Found(EFilter::Skill, TEXT("")).Num(), 2);
	TestTrue(TEXT("**Sets leaves the set's**"), Found(EFilter::Set, TEXT("")) == TArray<FName>({ArchonsAegis}));
	EFilter Back = EFilter::All;
	TestTrue(TEXT("a filter's button says which it is"),
			 UCataclysmForgeLayout::EnchantmentFilterForButton(
				 UCataclysmForgeLayout::EnchantmentFilterButtonNameFor(EFilter::Skill), Back) && Back == EFilter::Skill);
	FName Row;
	TestTrue(TEXT("and an enchantment's row which it is"),
			 UCataclysmForgeLayout::EnchantmentChoiceForButton(
				 UCataclysmForgeLayout::EnchantmentChoiceButtonNameFor(LeechMore), Row) && Row == LeechMore);

	TestEqual(TEXT("nothing typed keeps all"), Found(EFilter::All, TEXT("  ")).Num(), 5);
	TestTrue(TEXT("**a word of the sentence**"), Found(EFilter::All, TEXT("LEECH")) == TArray<FName>({LeechMore}));
	TestTrue(TEXT("**a word of the note, with a word of the sentence, in any order**"),
			 Found(EFilter::All, TEXT("stance war")) == TArray<FName>({SwordSkill}));
	TestTrue(TEXT("**two words of which only one is there find nothing**"),
			 Found(EFilter::All, TEXT("leech stance")).IsEmpty());
	TestTrue(TEXT("**the search and the filter together**"), Found(EFilter::General, TEXT("stance")).IsEmpty());
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE10c. The list on the crafting screen.
// --------------------------------------------------------------------------------------------------------------------
/**
 * The screen itself, on a Masterful War sword with the socket row, the leech row, Combat Stance and Archon's Aegis
 * learned. The Enchanter's row opens the list, one row each; typing "leech" leaves one, the filter Sets the set's; one press
 * of an enchantment closes the list, names it on the row and asks for the confirm, with nothing crafted yet; the confirm
 * imprints THAT one. Back closes the list and keeps the piece; leaving the tab closes it. CONTROL: before a choice the
 * confirm has nothing to do. Prints "LIST ON SCREEN".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsListOnScreenTest,
	"Cataclysm.LearnedEnchantments.OnePressInTheEnchantersListChoosesAndTheConfirmImprintsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsListOnScreenTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	using FLayout = UCataclysmForgeLayout;
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		return false;
	}
	Scene.State->SetOwnLearnedEnchantments({FitsAny, LeechMore, SwordSkill, ArchonsAegis});
	const int32 Cell = Scene.Bag()->AddItem(MasterfulSword());
	Scene.Bag()->AddMaterial(Shard, 1);
	UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	Screen->ClickPieceForTests(FLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
	const FName Opens = FLayout::ChosenEnchantmentButtonName();
	const auto RowNamed = [Screen](FName Name)
	{
		return Screen->RowsShown().FindByPredicate([Name](const FCataclysmCraftRow& Row) { return Row.ButtonName == Name; });
	};
	TestTrue(TEXT("set-up: the Enchanter offers the row, with the list closed"),
			 RowNamed(Opens) != nullptr && !Screen->IsEnchantmentListOpen());

	Screen->ClickActionForTests(Opens);
	AddInfo(FString::Printf(TEXT("LIST ON SCREEN: '%s', '%s', %d rows"), *Screen->ViewTitleText(), *Screen->ViewNoteText(),
							Screen->RowsShown().Num()));
	TestTrue(TEXT("**its press opens the list**"), Screen->IsEnchantmentListOpen());
	TestEqual(TEXT("**one row for each of the four, and nothing else**"), Screen->RowsShown().Num(), 4);
	TestTrue(TEXT("with a way back"), Screen->IsViewBackOffered());
	TestTrue(TEXT("CONTROL: and nothing waits for the confirm"), Screen->EnchantmentPickedForTests().IsNone());

	Screen->TypeEnchantmentSearchForTests(TEXT("leech"));
	TestTrue(TEXT("**typing leaves what matches**"),
			 Screen->RowsShown().Num() == 1 && RowNamed(FLayout::EnchantmentChoiceButtonNameFor(LeechMore)) != nullptr);
	TestEqual(TEXT("and the note counts it"), Screen->ViewNoteText(), FString(TEXT("1 of 4 learned enchantments")));
	Screen->TypeEnchantmentSearchForTests(TEXT("nowhere at all"));
	TestTrue(TEXT("**nothing found is said in one row**"),
			 Screen->RowsShown().Num() == 1 && !Screen->RowsShown()[0].bAvailable
				 && Screen->RowsShown()[0].Label == FLayout::EnchantmentListNothingText());
	Screen->TypeEnchantmentSearchForTests(FString());
	Screen->ClickActionForTests(FLayout::EnchantmentFilterButtonNameFor(ECataclysmEnchantmentFilter::Set));
	TestTrue(TEXT("**the filter leaves the set's**"),
			 Screen->RowsShown().Num() == 1 && RowNamed(FLayout::EnchantmentChoiceButtonNameFor(ArchonsAegis)) != nullptr);

	Screen->ClickActionForTests(FLayout::ViewBackButtonName());
	TestTrue(TEXT("**Back closes the list and keeps the piece**"),
			 !Screen->IsEnchantmentListOpen() && Screen->HasChosen() && RowNamed(Opens) != nullptr);
	Screen->ClickActionForTests(Opens);
	TestEqual(TEXT("**opened again, it is whole**"), Screen->RowsShown().Num(), 4);

	Screen->ClickActionForTests(FLayout::EnchantmentChoiceButtonNameFor(LeechMore));
	const FCataclysmCraftRow* Chosen = RowNamed(Opens);
	AddInfo(FString::Printf(TEXT("LIST ON SCREEN: chosen, row '%s', confirm '%s', message '%s'"),
							Chosen != nullptr ? *Chosen->Label : TEXT("none"), *Screen->ConfirmText(), *Screen->MessageText()));
	TestTrue(TEXT("**one press chooses and closes the list**"),
			 !Screen->IsEnchantmentListOpen() && Screen->EnchantmentPickedForTests() == LeechMore);
	TestTrue(TEXT("**the row names it**"),
			 Chosen != nullptr
				 && Chosen->Label.Contains(UCataclysmForge::EnchantmentTextOf(
					 LeechMore, UCataclysmDropRoll::LoadPositiveEnchantmentTable())));
	TestTrue(TEXT("**the confirm waits, on one word**"), Screen->ConfirmText().StartsWith(TEXT("Imprint")));
	TestEqual(TEXT("**and nothing is crafted yet**"), Scene.Bag()->ItemAt(Cell)->Enchantments.Num(), 0);

	Screen->ConfirmForTests();
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	TestTrue(TEXT("**the confirm imprints the one chosen**"),
			 After != nullptr && After->Enchantments.Num() == 1 && After->Enchantments[0].Positive == LeechMore);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE10d. The search box and the filters on the generated screen.
// --------------------------------------------------------------------------------------------------------------------
namespace CataclysmEnchanterListRowTest
{
	/** The actions column's width on the generated screen, measured in the packaged game's picture of 2026-12-30. */
	constexpr float RowWidePx = 696.0f;

	/** Where `Wanted` begins and ends, left to right, when `Within` is given `Room`; nought when it is not laid out. */
	static FVector2D FromAndTo(const TSharedRef<SWidget>& Within, const FGeometry& Room, const TSharedPtr<SWidget>& Wanted)
	{
		if (Wanted == Within)
		{
			const double From = Room.GetAbsolutePosition().X;
			return FVector2D(From, From + Room.GetLocalSize().X);
		}
		FArrangedChildren Held(EVisibility::Visible);
		Within->ArrangeChildren(Room, Held);
		for (int32 Index = 0; Index < Held.Num(); ++Index)
		{
			const FVector2D Found = FromAndTo(Held[Index].Widget, Held[Index].Geometry, Wanted);
			if (!Found.IsNearlyZero())
			{
				return Found;
			}
		}
		return FVector2D::ZeroVector;
	}
}

/**
 * On the generated `WBP_CraftingScreen` the search box and the filters are made once, right under the actions column's
 * head, and are shown only while the list is open. The box's own signal narrows the list, and an opening empties it.
 * Prints "FINDER" and "LIST ROW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsFinderTest,
	"Cataclysm.LearnedEnchantments.TheSearchBoxSitsUnderTheHeadAndShowsOnlyWithTheList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsFinderTest::RunTest(const FString&)
{
	using namespace CataclysmEnchanterListRowTest;
	using namespace CataclysmLearnedEnchantmentsTest;
	using FLayout = UCataclysmForgeLayout;
	UClass* ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ true);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	if (!TestTrue(TEXT("set-up: the scene and the generated screen"), Scene.IsUsable() && ScreenClass != nullptr))
	{
		return false;
	}
	Scene.State->SetOwnLearnedEnchantments({FitsAny, LeechMore, SwordSkill, ArchonsAegis});
	const int32 Cell = Scene.Bag()->AddItem(MasterfulSword());
	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	UEditableTextBox* Box = Screen != nullptr ? Screen->EnchantmentSearchBoxForTests() : nullptr;
	UWidget* Head = Screen != nullptr ? Screen->GetWidgetFromName(TEXT("ViewHead")) : nullptr;
	if (!TestTrue(TEXT("**the screen has its search box**"), Box != nullptr && Head != nullptr && Head->GetParent() != nullptr))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("FINDER: the head is child %d of its column, the finder child %d"),
							Head->GetParent()->GetChildIndex(Head), Head->GetParent()->GetChildIndex(Box->GetParent())));
	TestEqual(TEXT("**right under the head**"), Head->GetParent()->GetChildIndex(Box->GetParent()),
			  Head->GetParent()->GetChildIndex(Head) + 1);
	TestFalse(TEXT("**Enter leaves it typed into**"), Box->GetClearKeyboardFocusOnCommit());
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	Screen->ClickPieceForTests(FLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	Screen->SelectTabForTests(ECataclysmCraftTab::Enchanter);
	TestFalse(TEXT("**hidden while the list is closed**"), Screen->IsEnchantmentFinderShownForTests());
	Screen->ClickActionForTests(FLayout::ChosenEnchantmentButtonName());
	TestTrue(TEXT("**shown while it is open**"), Screen->IsEnchantmentFinderShownForTests());

	// THE LIST'S WORDS RUN ACROSS THE COLUMN, up to the note at its right edge (2026-12-30). A row laid out as wide as the
	// actions column is on this screen, 696.
	const auto LaidOut = [Screen](FName Button, const TCHAR* Part)
	{
		UCataclysmCraftActionRow* const Row = const_cast<UCataclysmCraftActionRow*>(Screen->ActionRowForTests(Button));
		UWidget* const Wanted = Row != nullptr ? Row->GetWidgetFromName(Part) : nullptr;
		if (Wanted == nullptr)
		{
			return FVector2D::ZeroVector;
		}
		const TSharedRef<SWidget> Drawn = Row->TakeWidget();
		Drawn->SlatePrepass(1.0f);
		return FromAndTo(Drawn, FGeometry::MakeRoot(FVector2f(RowWidePx, 60.0f), FSlateLayoutTransform()),
						 Wanted->GetCachedWidget());
	};
	const float Edge = RowWidePx - CataclysmCraftingLook::ActionPaddingXPx - CataclysmCraftingLook::ScrollTextInsetPx;
	for (const FName Listed : {FitsAny, LeechMore, SwordSkill, ArchonsAegis})
	{
		const FName Button = FLayout::EnchantmentChoiceButtonNameFor(Listed);
		const FVector2D Words = LaidOut(Button, TEXT("ChoiceLabel"));
		const FVector2D Note = LaidOut(Button, TEXT("MaterialLabel"));
		AddInfo(FString::Printf(TEXT("LIST ROW: %s, words from %.0f to %.0f, note from %.0f to %.0f, of %.0f"),
								*Listed.ToString(), Words.X, Words.Y, Note.X, Note.Y, RowWidePx));
		if (Listed != SwordSkill)
		{
			TestTrue(TEXT("**the words have at least 80% of the row**"), Words.Y - Words.X >= RowWidePx * 0.8f);
		}
		if (Listed == ArchonsAegis || Listed == SwordSkill)
		{
			TestEqual(TEXT("**its note ends at the right edge**"), static_cast<float>(Note.Y), Edge, 1.0f);
			TestTrue(TEXT("**and the words end before it**"), Words.Y > Words.X && Words.Y < Note.X && Note.X < Note.Y);
		}
	}

	Box->SetText(FText::FromString(TEXT("leech")));
	Box->OnTextChanged.Broadcast(Box->GetText());
	TestEqual(TEXT("**the box's own signal narrows the list**"), Screen->EnchantmentChoicesShown().Num(), 1);
	Screen->ClickActionForTests(FLayout::ViewBackButtonName());
	TestFalse(TEXT("hidden again after Back"), Screen->IsEnchantmentFinderShownForTests());
	const FVector2D Action = LaidOut(FLayout::ChosenEnchantmentButtonName(), TEXT("ChoiceLabel"));
	TestTrue(TEXT("CONTROL: an action's row keeps its cost columns, so its words have less than half"),
			 Action.Y > Action.X && Action.Y - Action.X < RowWidePx * 0.5f);
	Screen->ClickActionForTests(FLayout::ChosenEnchantmentButtonName());
	TestTrue(TEXT("**and the next opening starts with an empty box and the whole list**"),
			 Box->GetText().IsEmpty() && Screen->EnchantmentChoicesShown().Num() == 4);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// LE11. A dismantle that teaches raises the account save once, for affixes and for enchantments.
// --------------------------------------------------------------------------------------------------------------------
/**
 * A Standard character, whose learning is its mode's account's, dismantles the same helm four times, with only what it
 * already knows changed: nothing (the helm teaches affixes and an enchantment), its three affixes at tier 7 (an
 * enchantment only), its enchantment (affixes only), and everything (nothing taught, the control). The save writer has
 * begun no run, so it writes nothing and counts every trigger as having nowhere to write
 * (`UCataclysmSaveWriter::TriggersWithNowhereToWrite`). Each dismantle that teaches counts exactly one trigger more than
 * the control. A Solo Self-Found character's learning is in its character record, which the craft's own `ForgeCrafted`
 * saves, so it is not this test's. Prints "ACCOUNT SAVED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLearnedEnchantmentsAccountSavedTest,
	"Cataclysm.LearnedEnchantments.ADismantleThatTeachesRaisesTheAccountSaveOnceForAffixesAndForEnchantments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLearnedEnchantmentsAccountSavedTest::RunTest(const FString&)
{
	using namespace CataclysmLearnedEnchantmentsTest;
	FLearnedScene Scene = MakeScene(ECataclysmLethality::Standard, /*bSoloSelfFound*/ false);
	ON_SCOPE_EXIT { Scene.Destroy(); };
	UCataclysmSaveWriter* Writer = Scene.World ? UCataclysmSaveWriter::In(Scene.World) : nullptr;
	if (!TestTrue(TEXT("set-up: the scene and its account record"), Scene.IsUsable() && Scene.Account() != nullptr)
		|| !TestTrue(TEXT("set-up: a save writer that has begun no run, so nothing is written"),
					 Writer != nullptr && !Writer->IsWriting()))
	{
		return false;
	}
	const TMap<FName, int32> AffixesKnown = {{FName(TEXT("Stat_Flat_maximum_health")), 7},
											 {FName(TEXT("Stat_Flat_armor")), 7},
											 {FName(TEXT("Stat_Flat_block_chance")), 7}};
	const TArray<FName> EnchantmentKnown = {MoreHealth};

	// ONE DISMANTLE OF THE SAME HELM, with the account knowing what is given: the triggers it counted, and whether done.
	auto Dismantle = [&](const TMap<FName, int32>& Affixes, const TArray<FName>& Enchantments, bool& bOutDone)
	{
		Scene.Account()->LearnedAffixTiers = Affixes;
		Scene.Account()->LearnedEnchantments = Enchantments;
		Scene.Bag()->RemoveEverything();
		const int32 Cell = Scene.Bag()->AddItem(EnchantedHelm({Pair(MoreHealth, NoArmour)}));
		const int32 Before = Writer->TriggersWithNowhereToWrite();
		FCataclysmForgeDismantle Done;
		FString Message;
		bOutDone = UCataclysmForgeCraft::Dismantle(Scene.World, FCataclysmForgeTarget::Carried(Cell), Done, Message)
			== ECataclysmForgeResult::Done;
		if (!bOutDone)
		{
			AddInfo(FString::Printf(TEXT("ACCOUNT SAVED: a dismantle was refused: %s"), *Message));
		}
		return Writer->TriggersWithNowhereToWrite() - Before;
	};
	bool bBoth = false;
	bool bEnchantment = false;
	bool bAffixes = false;
	bool bNothing = false;
	const int32 Both = Dismantle({}, {}, bBoth);
	const int32 EnchantmentOnly = Dismantle(AffixesKnown, {}, bEnchantment);
	const int32 AffixesOnly = Dismantle({}, EnchantmentKnown, bAffixes);
	const int32 Control = Dismantle(AffixesKnown, EnchantmentKnown, bNothing);
	AddInfo(FString::Printf(TEXT("ACCOUNT SAVED: triggers counted: both %d, an enchantment only %d, affixes only %d, "
								 "nothing taught %d"),
							Both, EnchantmentOnly, AffixesOnly, Control));
	TestTrue(TEXT("set-up: all four dismantles are done"), bBoth && bEnchantment && bAffixes && bNothing);
	TestEqual(TEXT("**affixes and an enchantment taught: one trigger more than the control**"), Both - Control, 1);
	TestEqual(TEXT("**an enchantment only: one more**"), EnchantmentOnly - Control, 1);
	TestEqual(TEXT("**affixes only: one more**"), AffixesOnly - Control, 1);
	TestTrue(TEXT("and the enchantment is in the account"), Scene.Account()->LearnedEnchantments.Contains(MoreHealth));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
