// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Blueprint/UserWidget.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmCraftActionRow.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmForgeLayout.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "DayClock/CataclysmDayClock.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmTestRun.h"
#include "UObject/Package.h"

/**
 * THE FORGE'S CHANGE BASE. The owner, 2026-12-30, "Yes, all three", to the page of 126 bases whose third question was
 * whether the forge should turn a piece into another base of its type: for days and gold, with its random stats kept.
 *
 * The Crafting sheet's row: Change Base, no material, 10 residue, 2 base days, Base Gold 500. The piece becomes another
 * base of its slot and, for a weapon, of its weapon type; only `FCataclysmItem::Base` changes, so its name and its
 * built-in stats do, at the piece's own upgrade level. The scene is `CataclysmForgeDamageTypesTests.cpp`'s, copied into
 * this file's namespace because the module is built in unity files.
 *
 * THESE TESTS NEED `DT_ItemBases` AND `DT_ForgeOperations` BUILT FROM THE 130 BASES AND THE NEW ROW: with the row
 * missing the forge logs an error and falls back on the constant, and a logged error fails a test.
 */
namespace CataclysmForgeBaseChangeTest
{
	const FName Helm(TEXT("Head_Helm"));
	const FName Hood(TEXT("Head_Hood"));
	const FName Visage(TEXT("Head_Visage"));
	const FName Sword(TEXT("Weapon_Sword"));
	const FName Falchion(TEXT("Weapon_Sword_Falchion"));
	const FName Greatsword(TEXT("Weapon_Greatsword"));
	const FName Claymore(TEXT("Weapon_Greatsword_Claymore"));
	const FName BrutesHeart(TEXT("Positive_Brute_s_Heart_2_Piece_Bonus_You_gain_25_incr"));

	FCataclysmItem Piece(FName Base, int32 GearLevel = 0, float Residue = 0.0f)
	{
		FCataclysmItem Item;
		Item.Base = Base;
		Item.GearLevel = GearLevel;
		Item.Residue = Residue;
		return Item;
	}

	/** A piece with something in every field a craft could lose: affixes, a set's enchantment, sockets and a gem, damage
	 *  types, kills, what it dropped as, the Exalted mark and a Rough Draft affix. */
	FCataclysmItem FullPiece(FName Base, int32 GearLevel)
	{
		FCataclysmItem Item = Piece(Base, GearLevel, 40.0f);
		for (const TPair<const TCHAR*, int32>& Each :
			 {TPair<const TCHAR*, int32>(TEXT("Stat_Flat_evasion"), 2), TPair<const TCHAR*, int32>(TEXT("Stat_Flat_armor"), 4),
			  TPair<const TCHAR*, int32>(TEXT("Stat_Flat_maximum_health"), 3)})
		{
			FCataclysmRolledAffix Affix;
			Affix.Affix = FName(Each.Key);
			Affix.Tier = Each.Value;
			Affix.Roll = 0.37f;
			Item.Affixes.Add(Affix);
		}
		FCataclysmRolledEnchantment Set;
		Set.Positive = BrutesHeart;
		Set.Negative = FName(TEXT("Negative_80_99_of_your_health_is_reserved"));
		Set.PositiveRoll = 0.6f;
		Set.NegativeRoll = 0.2f;
		Item.Enchantments.Add(Set);
		Item.EnchantmentCount = 1;
		FCataclysmSocket Filled;
		Filled.Type = ECataclysmSocketType::Attack;
		Filled.Gem = FName(TEXT("Gem_Of_The_Viper"));
		Filled.GemRarity = ECataclysmRarity::Superb;
		Item.Sockets.Add(Filled);
		Item.Sockets.Add(FCataclysmSocket());
		Item.DamageTypes = {FName(TEXT("War")), FName(TEXT("Death"))};
		Item.Kills = 321;
		Item.GearLevelAtDrop = 2;
		Item.TierAtDrop = 3;
		Item.bExalted = true;
		Item.RoughDraftAffix.Affix = FName(TEXT("Stat_Flat_maximum_mana"));
		Item.RoughDraftAffix.Tier = 5;
		Item.RoughDraftAffix.Roll = 0.81f;
		return Item;
	}

	/** Whether two pieces hold the same in every saved field. */
	bool AreTheSame(const FCataclysmItem& One, const FCataclysmItem& Other)
	{
		return FCataclysmItem::StaticStruct()->CompareScriptStruct(&One, &Other, PPF_None);
	}

	/** What the piece itself grants of a stat in one bucket: its base's built-in stats and its affixes. */
	float Granted(const FCataclysmItem& Item, const TCHAR* Stat, ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat)
	{
		const TMap<FName, TArray<FCataclysmStatModifier>> All = UCataclysmItemModifiers::ModifiersFor(
			Item, UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable());
		float Sum = 0.0f;
		if (const TArray<FCataclysmStatModifier>* Rows = All.Find(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Each : *Rows)
			{
				if (Each.Bucket == Bucket)
				{
					Sum += Each.Value;
				}
			}
		}
		return Sum;
	}

	/** What the wearer's stat line holds for a stat, in the flat additions or the summed increases; nought for none. */
	float HeldBy(const ACataclysmPlayerCharacter& Character, const TCHAR* Stat, bool bIncreased)
	{
		const UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(Character.GetAbilitySystemComponent());
		FCataclysmStatBreakdown Breakdown;
		if (System == nullptr || !System->StatBreakdownForSkill(FName(Stat), FGameplayTagContainer(), Breakdown))
		{
			return 0.0f;
		}
		return bIncreased ? Breakdown.SumOfIncreases : Breakdown.Flat;
	}

	struct FBaseChangePlayer
	{
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;

		bool IsUsable() const { return Character && State && Character->GetInventory() && Character->GetEquipment(); }
	};

	/** A possessed player, Solo Self-Found with a million gold of its own, wearing and carrying nothing. */
	FBaseChangePlayer MakePlayer(UWorld* World, const TCHAR* Name)
	{
		FBaseChangePlayer Out;
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		Out.Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			FCataclysmCharacterPartition Partition;
			Partition.Lethality = ECataclysmLethality::Standard;
			Partition.Population = ECataclysmPopulation::Offline;
			// SOLO SELF-FOUND, WITH GOLD OF ITS OWN, so every craft can pay (#2830) and no account record is written.
			Partition.bSoloSelfFound = true;
			Out.State->SetIdentity(Name, Partition);
			Out.State->SetOwnGold(1000000);
		}
		if (Out.IsUsable())
		{
			Out.Character->GetInventory()->RemoveEverything();
			Out.Character->GetEquipment()->RestoreWornGear({});
		}
		return Out;
	}

	struct FBaseChangeScene
	{
		UWorld* World = nullptr;
		UCataclysmGameInstance* Instance = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEmpireRun* Run = nullptr;

		bool IsUsable() const
		{
			return World && Instance && Character && State && Character->GetInventory() && Character->GetEquipment()
				&& Run && Run->Clock;
		}
		UCataclysmInventoryComponent* Bag() const { return Character->GetInventory(); }
		UCataclysmEquipmentComponent* Worn() const { return Character->GetEquipment(); }
	};

	/** A world with this project's game instance, a possessed player with a million gold of its own, and a run. */
	FBaseChangeScene MakeScene()
	{
		FBaseChangeScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.Instance = NewObject<UCataclysmGameInstance>();
		Out.World->SetGameInstance(Out.Instance);
		const FBaseChangePlayer Player = MakePlayer(Out.World, TEXT("Rebaser"));
		Out.Character = Player.Character;
		Out.State = Player.State;
		Out.Run = NewObject<UCataclysmEmpireRun>(Out.Instance);
		const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten1; // Issue #2928: the Cataclysms this run faces are named.
		Out.Run->Begin(/* InSeed */ 2847, ECataclysmSurgeMode::Static, /* LethalityRung */ 0);
		Out.Instance->EmpireRun = Out.Run;
		return Out;
	}

	ECataclysmGearSlot Wear(const FBaseChangeScene& Scene, const FCataclysmItem& Item)
	{
		FCataclysmItem First;
		FCataclysmItem Second;
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		Scene.Worn()->Equip(Item, First, Second, Went);
		return Went;
	}

	/** The rule's answer at the lowest tier with a million gold held. */
	FCataclysmForgeBaseChange Rule(const FCataclysmItem& Item, FName To, int64 GoldHeld = 1000000)
	{
		return UCataclysmForge::ChangeBaseOf(Item, To, UCataclysmItemModifiers::LoadBaseTable(), 1, GoldHeld);
	}

	FString Names(const TArray<FName>& Rows)
	{
		return FString::JoinBy(Rows, TEXT(", "), [](const FName& Row) { return Row.ToString(); });
	}
}

// --------------------------------------------------------------------------------------------------------------------
// FB1. The rule: the sheet's row, which bases a piece can become, and every refusal with its words.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeRuleTest,
	"Cataclysm.ForgeBaseChange.ItCostsTwoForgeDaysFiveHundredGoldAndTenResidueAndRefusesWithItsWords",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeRuleTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the base table"), Bases))
	{
		return false;
	}

	// THE SHEET'S ROW AND THE CONSTANTS THAT MIRROR IT.
	TestEqual(TEXT("the row's Base Gold is 500"),
			  UCataclysmForge::BaseGoldOf(UCataclysmForge::ChangeBaseOperationRow, /*IfMissing*/ 0), 500);
	TestEqual(TEXT("which is what its 2 days make at the sheet's gold a craft day"),
			  UCataclysmForge::BaseGoldFor(UCataclysmForge::ChangeBaseBaseDays), 500);
	TestEqual(TEXT("10 residue"), UCataclysmForge::ChangeBaseResidue, 10.0f);

	const FCataclysmForgeBaseChange Fresh = Rule(Piece(Helm), Hood);
	TestTrue(TEXT("a helm can become a hood"), Fresh.bPossible && Fresh.FromBase == Helm && Fresh.ToBase == Hood);
	TestEqual(TEXT("named as a player reads them"), Fresh.FromName + TEXT(" to ") + Fresh.ToName, FString(TEXT("Helm to Hood")));
	TestEqual(TEXT("500 gold with no residue"), Fresh.Gold, static_cast<int64>(500));
	TestEqual(TEXT("2 forge days"), Fresh.Days, 2);
	TestEqual(TEXT("residue 0 becomes 10"), Fresh.ResidueAfter, 10.0f, 0.001f);
	TestEqual(TEXT("the first press's question"), UCataclysmForge::ChangeBaseQuestion(Fresh),
			  FString(TEXT("Press again to change its base from Helm to Hood: 500 gold, residue 0 to 10, 1 day of the "
						   "run. Everything else on the piece is kept.")));

	// THE RESIDUE'S GOLD AND DAYS ACT ON IT AS ON EVERY CRAFT: at 40 the sheet's multiplier is 1.8, at 250 it is 6 and
	// two penalty days join the two.
	const FCataclysmForgeBaseChange At40 = Rule(Piece(Helm, 0, 40.0f), Hood);
	const FCataclysmForgeBaseChange At250 = Rule(Piece(Helm, 0, 250.0f), Hood);
	TestEqual(TEXT("900 gold at 40 residue"), At40.Gold, static_cast<int64>(900));
	TestEqual(TEXT("residue 40 becomes 50"), At40.ResidueAfter, 50.0f, 0.001f);
	TestEqual(TEXT("3,000 gold at 250 residue"), At250.Gold, static_cast<int64>(3000));
	TestEqual(TEXT("and 4 forge days"), At250.Days, 4);
	// A HIGHER TIER'S GOLD, as every forge price.
	TestEqual(TEXT("a higher tier scales the gold as every forge price"),
			  UCataclysmForge::ChangeBaseOf(Piece(Helm), Hood, Bases, 3, 1000000).Gold,
			  UCataclysmForge::GoldFor(500, 0.0f, 3));

	// WHICH BASES: every base of the slot, and for a weapon of the weapon type, the type's first base first.
	AddInfo(FString::Printf(TEXT("KINDS: head: %s; sword: %s; greatsword: %s"),
							*Names(UCataclysmItemModifiers::BasesOfTheKindOf(Bases, Helm)),
							*Names(UCataclysmItemModifiers::BasesOfTheKindOf(Bases, Falchion)),
							*Names(UCataclysmItemModifiers::BasesOfTheKindOf(Bases, Greatsword))));
	TestEqual(TEXT("the head's six"), Names(UCataclysmItemModifiers::BasesOfTheKindOf(Bases, Helm)),
			  FString(TEXT("Head_Casque, Head_Circlet, Head_Diadem, Head_Helm, Head_Hood, Head_Visage")));
	// THE FOUR BASES THE OWNER APPROVED ON THE EVENING OF 2026-12-30 are offered to a piece of before, and the way back.
	const TPair<const TCHAR*, const TCHAR*> ThatEvening[] = {
		{TEXT("Head_Helm"), TEXT("Head_Casque")}, {TEXT("Shoulders_Mantle"), TEXT("Shoulders_Shawl")},
		{TEXT("Pants_Kilt"), TEXT("Pants_Wrappings")}, {TEXT("Boots_Sabatons"), TEXT("Boots_Footwraps")}};
	for (const TPair<const TCHAR*, const TCHAR*>& Each : ThatEvening)
	{
		const FName Before(Each.Key);
		const FName Added(Each.Value);
		TestTrue(*FString::Printf(TEXT("**%s is among the bases of %s, and the forge makes it**"), Each.Value, Each.Key),
				 UCataclysmItemModifiers::BasesOfTheKindOf(Bases, Before).Contains(Added) && Rule(Piece(Before), Added).bPossible);
		TestTrue(*FString::Printf(TEXT("and %s can become %s"), Each.Value, Each.Key), Rule(Piece(Added), Before).bPossible);
	}
	TestEqual(TEXT("the sword's five, asked of any of them"), Names(UCataclysmItemModifiers::BasesOfTheKindOf(Bases, Falchion)),
			  FString(TEXT("Weapon_Sword, Weapon_Sword_Broadsword, Weapon_Sword_Falchion, Weapon_Sword_Flayer, "
						   "Weapon_Sword_Rune_Sword")));
	TestEqual(TEXT("a ring's six"), UCataclysmItemModifiers::BasesOfTheKindOf(Bases, FName(TEXT("Ring_Band"))).Num(), 6);
	TestEqual(TEXT("none for a base the table lacks"),
			  UCataclysmItemModifiers::BasesOfTheKindOf(Bases, FName(TEXT("Head_Nothing"))).Num(), 0);
	TestTrue(TEXT("a sword and a falchion are of one kind"), UCataclysmItemModifiers::AreBasesOfOneKind(Bases, Sword, Falchion));
	TestFalse(TEXT("a sword and a greatsword are not"), UCataclysmItemModifiers::AreBasesOfOneKind(Bases, Sword, Greatsword));
	TestFalse(TEXT("nor a helm and a ring"), UCataclysmItemModifiers::AreBasesOfOneKind(Bases, Helm, FName(TEXT("Ring_Band"))));

	// THE REFUSALS, in the rule's order.
	TestEqual(TEXT("nothing there"), Rule(FCataclysmItem(), Hood).Refusal, FString(TEXT("There is nothing there to craft.")));
	TestEqual(TEXT("a piece the table lacks"), Rule(Piece(FName(TEXT("Head_Nothing"))), Hood).Refusal,
			  FString(TEXT("What that piece is cannot be found.")));
	TestEqual(TEXT("a base the table lacks"), Rule(Piece(Helm), FName(TEXT("Head_Nothing"))).Refusal,
			  FString(TEXT("That base cannot be found.")));
	TestEqual(TEXT("no base named"), Rule(Piece(Helm), NAME_None).Refusal, FString(TEXT("That base cannot be found.")));
	TestEqual(TEXT("the base it has"), Rule(Piece(Helm), Helm).Refusal, FString(TEXT("Its base is Helm already.")));
	TestEqual(TEXT("a base of another slot"), Rule(Piece(Helm), FName(TEXT("Ring_Band"))).Refusal,
			  FString(TEXT("Helm cannot change into Band: a piece changes into another base of its slot, a weapon into "
						   "another of its weapon type.")));
	TestEqual(TEXT("a weapon of another type"), Rule(Piece(Sword), Claymore).Refusal,
			  FString(TEXT("Sword cannot change into Claymore: a piece changes into another base of its slot, a weapon "
						   "into another of its weapon type.")));
	TestEqual(TEXT("too little gold"), Rule(Piece(Helm), Hood, 499).Refusal,
			  FString(TEXT("Changing the base takes 500 gold; 499 gold held.")));
	TestTrue(TEXT("CONTROL: with 500 held it is possible"), Rule(Piece(Helm), Hood, 500).bPossible);
	// THE WEAPON MADE AT CREATION IS TAKEN: it is known by its mark and its weapon type, and both stay.
	FCataclysmItem Creation = Piece(Sword);
	Creation.bMadeAtCreation = true;
	TestTrue(TEXT("the weapon made at creation can change its base"), Rule(Creation, Falchion).bPossible);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB2. A carried one-handed weapon at +0: only the base changes, in its cell; the gold, the day and the residue are the
// table's; the built-in stats are the new base's.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeCarriedTest,
	"Cataclysm.ForgeBaseChange.ACarriedSwordBecomesAFalchionInItsCellAndKeepsEverythingElse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeCarriedTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	FBaseChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// SOMETHING ELSE BEFORE IT IN THE BAG, so "its own cell" is not the first free one.
	const int32 First = Scene.Bag()->AddItem(Piece(Helm));
	const FCataclysmItem Before = FullPiece(Sword, 0);
	const int32 Cell = Scene.Bag()->AddItem(Before);
	if (!TestTrue(TEXT("set-up: both pieces are in the bag, in two cells"), First != INDEX_NONE && Cell != INDEX_NONE && First != Cell))
	{
		return false;
	}
	const FCataclysmForgeTarget Target = FCataclysmForgeTarget::Carried(Cell);
	const FCataclysmForgeBaseChange Plan = UCataclysmForgeCraft::ChangeBasePlanFor(Scene.World, Target, Falchion);
	TestTrue(TEXT("set-up: the plan is possible"), Plan.bPossible);
	TestEqual(TEXT("900 gold at the sword's 40 residue"), Plan.Gold, static_cast<int64>(900));
	TestEqual(TEXT("CONTROL: the sword grants 2% increased attack speed"),
			  Granted(Before, TEXT("attack_speed"), ECataclysmStatBucket::Increased), 2.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and no critical strike multiplier"), Granted(Before, TEXT("crit_multiplier")), 0.0f, 0.001f);

	const int64 GoldBefore = Scene.State->GetOwnGold();
	const int32 DayBefore = Scene.Run->Day();
	FCataclysmForgeBaseChange Done;
	FString Message;
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::ChangeBase(Scene.World, Target, Falchion, false, Done, Message);
	TestEqual(TEXT("the change is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	if (!TestNotNull(TEXT("the piece is still in its cell"), After))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CARRIED: %s to %s in cell %d; residue %.0f to %.0f; %lld gold paid; day %d to %d; '%s'"),
							*Before.Base.ToString(), *After->Base.ToString(), Cell, Before.Residue, After->Residue,
							GoldBefore - Scene.State->GetOwnGold(), DayBefore, Scene.Run->Day(), *Message));
	TestEqual(TEXT("it is a Falchion"), After->Base, Falchion);
	TestEqual(TEXT("residue 40 becomes 50"), After->Residue, 50.0f, 0.001f);
	FCataclysmItem Expected = Before;
	Expected.Base = Falchion;
	Expected.Residue = After->Residue;
	TestTrue(TEXT("**and nothing else on it changed**: affixes with tier and roll, the set's enchantment, sockets and the "
				  "gem, damage types, level, kills, what it dropped as, the Exalted mark, the Rough Draft affix"),
			 AreTheSame(Expected, *After));
	TestTrue(TEXT("the set's enchantment is on it still"),
			 After->Enchantments.Num() == 1 && After->Enchantments[0].Positive == BrutesHeart);
	TestEqual(TEXT("the price the plan named was paid"), GoldBefore - Scene.State->GetOwnGold(), Plan.Gold);
	TestEqual(TEXT("and reported"), Done.Gold, Plan.Gold);
	TestEqual(TEXT("one day of the run passed: two forge days are a fifth each, at least one"), Scene.Run->Day(), DayBefore + 1);
	TestEqual(TEXT("and reported"), Done.Days, 1);
	TestTrue(TEXT("the helm before it is where it was"),
			 Scene.Bag()->ItemAt(First) != nullptr && Scene.Bag()->ItemAt(First)->Base == Helm);

	// THE BUILT-IN STATS ARE THE FALCHION'S AT +0: the same 16 damage, 4% critical strike multiplier, no attack speed.
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	TestEqual(TEXT("16 attack damage, as a sword's"), UCataclysmItemModifiers::WeaponDamageForItem(*After, Bases), 16.0f, 0.001f);
	TestEqual(TEXT("4 critical strike multiplier"), Granted(*After, TEXT("crit_multiplier")), 4.0f, 0.001f);
	TestEqual(TEXT("and no attack speed"), Granted(*After, TEXT("attack_speed"), ECataclysmStatBucket::Increased), 0.0f, 0.001f);

	// TOO LITTLE GOLD: refused with the words, and nothing changes.
	Scene.State->SetOwnGold(10);
	const int32 DayNow = Scene.Run->Day();
	const ECataclysmForgeResult Poor = UCataclysmForgeCraft::ChangeBase(Scene.World, Target, Sword, false, Done, Message);
	TestEqual(TEXT("too little gold is refused"), static_cast<int32>(Poor), static_cast<int32>(ECataclysmForgeResult::Refused));
	TestEqual(TEXT("with the price and what is held"), Message,
			  FString(TEXT("Changing the base takes 1,000 gold; 10 gold held.")));
	TestEqual(TEXT("the piece is a Falchion still"), Scene.Bag()->ItemAt(Cell)->Base, Falchion);
	TestEqual(TEXT("no gold left"), Scene.State->GetOwnGold(), static_cast<int64>(10));
	TestEqual(TEXT("and no day passed"), Scene.Run->Day(), DayNow);
	// A BASE OF ANOTHER KIND THROUGH THE CRAFT ITSELF.
	Scene.State->SetOwnGold(1000000);
	const ECataclysmForgeResult Wrong = UCataclysmForgeCraft::ChangeBase(Scene.World, Target, Claymore, false, Done, Message);
	TestEqual(TEXT("a greatsword's base is refused"), static_cast<int32>(Wrong), static_cast<int32>(ECataclysmForgeResult::Refused));
	TestTrue(TEXT("with the rule's words"), Message.StartsWith(TEXT("Falchion cannot change into Claymore:")));
	TestEqual(TEXT("and the piece is a Falchion still"), Scene.Bag()->ItemAt(Cell)->Base, Falchion);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB3. A worn two-handed weapon at +10: it stays worn in its slot, the wearer's stats are refreshed once, and the
// built-in stats are the new base's at +10, doubled for its two hands.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeWornTest,
	"Cataclysm.ForgeBaseChange.AWornGreatswordAtPlusTenBecomesAClaymoreAndIsWornOnWithItsStatsRefreshedOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeWornTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	FBaseChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();

	FCataclysmItem Blade = Piece(Greatsword, 10);
	Blade.DamageTypes = {FName(TEXT("War"))};
	const ECataclysmGearSlot Hand = Wear(Scene, Blade);
	if (!TestTrue(TEXT("set-up: the greatsword is worn"), Scene.Worn()->EquippedAt(Hand) != nullptr))
	{
		return false;
	}
	const UCataclysmWeaponSlotsComponent* Slots = Scene.Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	const TArray<FString> TypesBefore = Slots ? Slots->GetWornWeaponTypes() : TArray<FString>();
	TestEqual(TEXT("CONTROL: a +10 greatsword deals 155"),
			  UCataclysmItemModifiers::WeaponDamageForItem(*Scene.Worn()->EquippedAt(Hand), Bases), 155.0f, 0.001f);
	const float AreaBefore = HeldBy(*Scene.Character, TEXT("area_of_effect"), /*bIncreased*/ true);
	const int32 ChangesBefore = Scene.Worn()->ChangeCount();
	const int32 DayBefore = Scene.Run->Day();

	FCataclysmForgeBaseChange Done;
	FString Message;
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::ChangeBase(Scene.World, FCataclysmForgeTarget::Worn(Hand), Claymore, false, Done, Message);
	TestEqual(TEXT("the change is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	const FCataclysmItem* After = Scene.Worn()->EquippedAt(Hand);
	if (!TestNotNull(TEXT("**the piece is worn still, in its slot**"), After))
	{
		return false;
	}
	const float AreaAfter = HeldBy(*Scene.Character, TEXT("area_of_effect"), /*bIncreased*/ true);
	AddInfo(FString::Printf(TEXT("WORN: %s; damage %.0f; area of effect increases %.1f to %.1f; %d announcement(s); day %d to "
								 "%d"),
							*After->Base.ToString(), UCataclysmItemModifiers::WeaponDamageForItem(*After, Bases), AreaBefore,
							AreaAfter, Scene.Worn()->ChangeCount() - ChangesBefore, DayBefore, Scene.Run->Day()));
	TestEqual(TEXT("it is a Claymore"), After->Base, Claymore);
	TestEqual(TEXT("at +10 still"), After->GearLevel, 10);
	TestTrue(TEXT("with its damage type"), After->DamageTypes.Num() == 1 && After->DamageTypes[0] == FName(TEXT("War")));
	TestEqual(TEXT("**a +10 claymore deals 135: 27 at +0, upgraded and doubled for its two hands**"),
			  UCataclysmItemModifiers::WeaponDamageForItem(*After, Bases), 135.0f, 0.001f);
	TestEqual(TEXT("and grants 15% increased area of effect: 3 at +0, upgraded and doubled"),
			  Granted(*After, TEXT("area_of_effect"), ECataclysmStatBucket::Increased), 15.0f, 0.001f);
	TestEqual(TEXT("**the wearer's stat line holds those 15 more**"), AreaAfter - AreaBefore, 15.0f, 0.001f);
	TestEqual(TEXT("**the gear changed once, so the stats were refreshed once**"), Scene.Worn()->ChangeCount() - ChangesBefore, 1);
	TestEqual(TEXT("residue 0 becomes 10"), After->Residue, 10.0f, 0.001f);
	TestEqual(TEXT("one day of the run passed"), Scene.Run->Day(), DayBefore + 1);
	if (TestNotNull(TEXT("the character's weapon slots"), Slots))
	{
		TestTrue(TEXT("the weapon types worn are the same, so the skills are"), Slots->GetWornWeaponTypes() == TypesBefore);
	}

	// A WORN PIECE WHOSE CHANGE WOULD CROSS THE CONSUMPTION THRESHOLD ASKS FIRST, as every craft on a worn piece.
	const float Threshold =
		UCataclysmEquipmentComponent::ConsumptionThresholdFor(ACataclysmGameMode::DifficultyTierIn(Scene.World));
	const ECataclysmGearSlot Head = Wear(Scene, Piece(Helm, 0, Threshold - 5.0f - Scene.Worn()->WornResidue()));
	if (!TestTrue(TEXT("set-up: a helm is worn 5 below the threshold"), Scene.Worn()->EquippedAt(Head) != nullptr))
	{
		return false;
	}
	const ECataclysmForgeResult Asked =
		UCataclysmForgeCraft::ChangeBase(Scene.World, FCataclysmForgeTarget::Worn(Head), Hood, false, Done, Message);
	TestEqual(TEXT("a change that would cross the threshold asks first"), static_cast<int32>(Asked),
			  static_cast<int32>(ECataclysmForgeResult::AsksAboutTheThreshold));
	TestTrue(TEXT("saying what the craft is and naming the threshold"),
			 Message.StartsWith(TEXT("Changing the base of ")) && Message.Contains(TEXT("Consumption Threshold")));
	TestEqual(TEXT("asking changes nothing"), Scene.Worn()->EquippedAt(Head)->Base, Helm);
	const ECataclysmForgeResult Confirmed =
		UCataclysmForgeCraft::ChangeBase(Scene.World, FCataclysmForgeTarget::Worn(Head), Hood, true, Done, Message);
	TestEqual(TEXT("confirmed, it is done"), static_cast<int32>(Confirmed), static_cast<int32>(ECataclysmForgeResult::Done));
	TestEqual(TEXT("and the helm is a hood"), Scene.Worn()->EquippedAt(Head)->Base, Hood);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB4. A set piece at +10, carried: it keeps its set, and its built-in stats are the new base's at +10.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeSetPieceTest,
	"Cataclysm.ForgeBaseChange.ASetPieceAtPlusTenKeepsItsSetAndTakesTheNewBasesStatsAtPlusTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeSetPieceTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	FBaseChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FCataclysmItem Before = FullPiece(Helm, 10);
	Before.DamageTypes.Reset();
	const int32 Cell = Scene.Bag()->AddItem(Before);
	// THE HELM'S OWN 200 ARMOUR AT +10 BESIDE ITS ARMOUR AFFIX'S, read as a difference so the affix's figure is not pinned.
	const float ArmorBefore = Granted(Before, TEXT("armor"));
	const float HealthBefore = Granted(Before, TEXT("max_health"));
	FCataclysmForgeBaseChange Done;
	FString Message;
	const ECataclysmForgeResult Result = UCataclysmForgeCraft::ChangeBase(
		Scene.World, FCataclysmForgeTarget::Carried(Cell), Visage, false, Done, Message);
	TestEqual(TEXT("the change is done"), static_cast<int32>(Result), static_cast<int32>(ECataclysmForgeResult::Done));
	const FCataclysmItem* After = Scene.Bag()->ItemAt(Cell);
	if (!TestNotNull(TEXT("the piece is still in its cell"), After))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("SET PIECE: %s; armour %.0f to %.0f; health %.0f to %.0f; crowd control resistance %.0f"),
							*After->Base.ToString(), ArmorBefore, Granted(*After, TEXT("armor")), HealthBefore,
							Granted(*After, TEXT("max_health")), Granted(*After, TEXT("crowd_control_resistance"))));
	TestEqual(TEXT("it is a Visage"), After->Base, Visage);
	FCataclysmItem Expected = Before;
	Expected.Base = Visage;
	Expected.Residue = After->Residue;
	TestTrue(TEXT("**nothing else on it changed**"), AreTheSame(Expected, *After));
	TestTrue(TEXT("**it keeps its set: the set's enchantment with both rolls**"),
			 After->Enchantments.Num() == 1 && After->Enchantments[0].Positive == BrutesHeart
				 && After->Enchantments[0].PositiveRoll == Before.Enchantments[0].PositiveRoll
				 && After->Enchantments[0].Negative == Before.Enchantments[0].Negative && After->EnchantmentCount == 1);
	TestEqual(TEXT("the helm's 200 armour at +10 is gone, its affix's kept"), ArmorBefore - Granted(*After, TEXT("armor")), 200.0f,
			  0.001f);
	TestEqual(TEXT("the visage's 70 health at +10 joins its affix's"), Granted(*After, TEXT("max_health")) - HealthBefore, 70.0f,
			  0.001f);
	TestEqual(TEXT("and its 5 crowd control resistance at +10"), Granted(*After, TEXT("crowd_control_resistance")), 5.0f, 0.001f);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB5. Saved and loaded: a worn and a carried piece the forge changed are the new bases in a character put back from
// its record.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeSavedTest,
	"Cataclysm.ForgeBaseChange.AChangedPieceIsItsNewBaseAfterTheCharacterIsSavedAndLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeSavedTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	FBaseChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const ECataclysmGearSlot Head = Wear(Scene, Piece(Helm, 4));
	const int32 Cell = Scene.Bag()->AddItem(FullPiece(Sword, 7));
	FCataclysmForgeBaseChange Done;
	FString Message;
	const bool bWornDone = UCataclysmForgeCraft::ChangeBase(Scene.World, FCataclysmForgeTarget::Worn(Head), Hood, false, Done,
															Message) == ECataclysmForgeResult::Done;
	const bool bCarriedDone = UCataclysmForgeCraft::ChangeBase(Scene.World, FCataclysmForgeTarget::Carried(Cell), Falchion,
															   false, Done, Message) == ECataclysmForgeResult::Done;
	if (!TestTrue(TEXT("set-up: both pieces were changed"), bWornDone && bCarriedDone))
	{
		AddError(Message);
		return false;
	}
	const FCataclysmItem WornNow = *Scene.Worn()->EquippedAt(Head);
	const FCataclysmItem CarriedNow = *Scene.Bag()->ItemAt(Cell);

	// THE RECORD THE WRITER WOULD MAKE, written to JSON, read back and put into a second player.
	FString Why;
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	Record->SchemaVersion = UCataclysmCharacterSave::SchemaVersionNow;
	FString Json;
	if (!TestTrue(TEXT("set-up: the character is gathered"), FCataclysmSaveGather::CharacterFrom(*Scene.Character, *Record))
		|| !TestTrue(TEXT("set-up: and written"), FCataclysmSaveStorage::ToJson(Record, Json, Why)))
	{
		AddError(Why);
		return false;
	}
	ECataclysmSaveLoadResult Read = ECataclysmSaveLoadResult::NotValidJson;
	const UCataclysmCharacterSave* Back = Cast<UCataclysmCharacterSave>(
		FCataclysmSaveStorage::FromJson(Json, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Read, Why));
	const FBaseChangePlayer Loaded = MakePlayer(Scene.World, TEXT("Loaded"));
	int32 Refused = 0;
	if (!TestNotNull(TEXT("set-up: the record is read back"), Back)
		|| !TestTrue(TEXT("set-up: a second player"), Loaded.IsUsable())
		|| !TestTrue(TEXT("set-up: the record is put into it"),
					 FCataclysmSaveApply::CharacterInto(*Back, *Loaded.Character, Refused, Why)))
	{
		AddError(Why);
		return false;
	}
	const FCataclysmItem* WornBack = Loaded.Character->GetEquipment()->EquippedAt(Head);
	const FCataclysmItem* CarriedBack = Loaded.Character->GetInventory()->ItemAt(Cell);
	AddInfo(FString::Printf(TEXT("SAVED AND LOADED: worn %s, carried %s in cell %d; record schema %d"),
							WornBack ? *WornBack->Base.ToString() : TEXT("nothing"),
							CarriedBack ? *CarriedBack->Base.ToString() : TEXT("nothing"), Cell, Back->SchemaVersion));
	TestTrue(TEXT("**the worn piece is a Hood in the loaded character, in every field as it was saved**"),
			 WornBack != nullptr && WornBack->Base == Hood && AreTheSame(WornNow, *WornBack));
	TestTrue(TEXT("**the carried piece is a Falchion in its cell, in every field as it was saved**"),
			 CarriedBack != nullptr && CarriedBack->Base == Falchion && AreTheSame(CarriedNow, *CarriedBack));
	// THE RECORD ITSELF: it names the new base and not the one the piece had.
	TestTrue(TEXT("CONTROL: the record names the worn piece's new base"), Json.Contains(TEXT("Head_Hood")));
	TestFalse(TEXT("and not the base it had before"), Json.Contains(TEXT("Head_Helm")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB6. The screen: every base of the piece's kind is on the Forge tab at once with its built-in stats beside today's;
// one press chooses a base, the confirm makes it, and the price the row shows is the price paid.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeScreenTest,
	"Cataclysm.ForgeBaseChange.EveryBaseOfTheKindIsOnTheScreenAtOnceOnePressChoosesAndThePriceShownIsThePricePaid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeScreenTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	if (!TestNotNull(TEXT("set-up: the base table"), Bases) || !TestNotNull(TEXT("set-up: the affix table"), Affixes))
	{
		return false;
	}

	// THE WORDS, from plain data: a base's built-in stats at the piece's level beside today's.
	const auto Beside = [&](FName From, FName To, int32 Level)
	{
		const FCataclysmItemBaseRow* Now = Bases->FindRow<FCataclysmItemBaseRow>(From, TEXT("FB6"), false);
		const FCataclysmItemBaseRow* With = Bases->FindRow<FCataclysmItemBaseRow>(To, TEXT("FB6"), false);
		return Now && With ? UCataclysmForgeLayout::BaseStatsBeside(*Now, *With, Level, Affixes) : FString(TEXT("missing"));
	};
	AddInfo(FString::Printf(TEXT("WORDS: helm to hood '%s'; greatsword to claymore '%s', at +10 '%s'; back '%s'; sword to "
								 "falchion '%s'"),
							*Beside(Helm, Hood, 0), *Beside(Greatsword, Claymore, 0), *Beside(Greatsword, Claymore, 10),
							*Beside(Claymore, Greatsword, 0), *Beside(Sword, Falchion, 0)));
	TestEqual(TEXT("a stat the piece gains and one it gives up"), Beside(Helm, Hood, 0),
			  FString(TEXT("+2% to evasion, new; loses +80 to armor")));
	TestEqual(TEXT("**a lower figure reads down, at the piece's level and for its two hands**"), Beside(Greatsword, Claymore, 0),
			  FString(TEXT("+54 to attack damage, down 8; 6% increased area of effect, new")));
	TestEqual(TEXT("at +10"), Beside(Greatsword, Claymore, 10),
			  FString(TEXT("+135 to attack damage, down 20; 15% increased area of effect, new")));
	TestEqual(TEXT("**a higher figure reads up**"), Beside(Claymore, Greatsword, 0),
			  FString(TEXT("+62 to attack damage, up 8; loses 6% increased area of effect")));
	TestEqual(TEXT("an equal figure reads as now"), Beside(Sword, Falchion, 0),
			  FString(TEXT("+16 to attack damage, as now; +4% to critical strike multiplier, new; loses 2% increased attack "
						   "speed")));

	FBaseChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(Piece(Helm, 0, 40.0f));
	UCataclysmForgeWidget* Screen = NewObject<UCataclysmForgeWidget>();
	if (!TestNotNull(TEXT("set-up: the screen was made"), Screen))
	{
		return false;
	}
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	TestEqual(TEXT("with nothing chosen no base is listed"), Screen->BaseActionsShown().Num(), 0);
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	TestEqual(TEXT("CONTROL: the Forge tab is shown"), Screen->Tab(), ECataclysmCraftTab::Forge);

	// EVERY BASE OF THE HEAD, the helm's own first.
	const TArray<FCataclysmForgeBaseAction> Shown = Screen->BaseActionsShown();
	const FString ShownNames =
		FString::JoinBy(Shown, TEXT(" | "), [](const FCataclysmForgeBaseAction& Each) { return Each.Label; });
	TestEqual(TEXT("**all six bases of the head, today's first**"), ShownNames,
			  FString(TEXT("Helm | Casque | Circlet | Diadem | Hood | Visage")));
	TestTrue(TEXT("the first is marked as the piece's own"), Shown.Num() == 6 && Shown[0].bToday && !Shown[1].bToday);

	// ON THE SCREEN AT ONCE: the heading, the line for today's base, then for each other base its row and its stats.
	const TArray<FCataclysmCraftRow> Rows = Screen->RowsShown();
	const int32 Heading = Rows.IndexOfByPredicate(
		[](const FCataclysmCraftRow& Row) { return Row.bHeading && Row.Family == ECataclysmCraftFamily::Base; });
	TArray<FString> Under;
	for (int32 Index = Heading + 1; Heading != INDEX_NONE && Index < Rows.Num() && Rows[Index].Family == ECataclysmCraftFamily::Base;
		 ++Index)
	{
		Under.Add((Rows[Index].bAvailable ? TEXT("[") + Rows[Index].Label + TEXT("]") : Rows[Index].Label));
	}
	AddInfo(FString::Printf(TEXT("SCREEN: %s"), *FString::Join(Under, TEXT(" / "))));
	TestTrue(TEXT("the family's heading"), Heading != INDEX_NONE && Rows[Heading].Label == TEXT("CHANGE BASE"));
	if (!TestEqual(TEXT("**eleven lines under it: today's, and a row and its stats for each of the five**"), Under.Num(), 11))
	{
		return false;
	}
	TestEqual(TEXT("today's base and what it grants"), Under[0], FString(TEXT("Base now: Helm: +80 to armor")));
	TestEqual(TEXT("a row a press reaches"), Under[7], FString(TEXT("[Hood]")));
	TestEqual(TEXT("and its stats beside today's under it"), Under[8], FString(TEXT("+2% to evasion, new; loses +80 to armor")));
	const FCataclysmCraftRow& TodayLine = Rows[Heading + 1];
	const FCataclysmCraftRow& HoodStats = Rows[Heading + 9];
	TestTrue(TEXT("today's line is a line of words in the ink colour"), TodayLine.bDetail && TodayLine.bInInk);
	TestTrue(TEXT("a base's stats are a quiet one"), HoodStats.bDetail && !HoodStats.bInInk);
	int64 GoldShown = 0;
	for (const FCataclysmForgeBaseAction& Each : Shown)
	{
		const FCataclysmCraftRow* Row = Rows.FindByPredicate(
			[&Each](const FCataclysmCraftRow& Candidate) { return !Each.bToday && Candidate.ButtonName == Each.ButtonName; });
		if (Each.bToday)
		{
			continue;
		}
		if (!TestNotNull(*FString::Printf(TEXT("%s has a row"), *Each.Label), Row))
		{
			return false;
		}
		TestTrue(*FString::Printf(TEXT("%s's row is costed and possible, with no material"), *Each.Label),
				 Row->Cost.bCosted && Row->Cost.bPossible && Row->Cost.Material.IsNone());
		TestEqual(*FString::Printf(TEXT("%s costs 900 gold at the helm's 40 residue"), *Each.Label), Row->Cost.Gold,
				  static_cast<int64>(900));
		TestEqual(*FString::Printf(TEXT("%s costs 1 day"), *Each.Label), Row->Cost.Days, 1);
		GoldShown = Row->Cost.Gold;
	}

	// ONE PRESS CHOOSES; nothing changes until the confirm.
	const int64 GoldBefore = Scene.State->GetOwnGold();
	const int32 DayBefore = Scene.Run->Day();
	Screen->ClickActionForTests(UCataclysmForgeLayout::ChangeBaseButtonNameFor(Hood));
	TestTrue(TEXT("**one press chooses the hood and waits on the confirm**"), Screen->IsConfirmWaiting());
	TestEqual(TEXT("the confirm names it and the price"), Screen->ConfirmText(), FString(TEXT("Change to Hood: 900 gold, 1 day")));
	TestTrue(TEXT("the message asks"), Screen->MessageText().StartsWith(TEXT("Press again to change its base from Helm to Hood: 900 gold")));
	const FCataclysmCraftRow* Chosen = Screen->RowsShown().FindByPredicate(
		[](const FCataclysmCraftRow& Row) { return Row.ButtonName == UCataclysmForgeLayout::ChangeBaseButtonNameFor(Hood); });
	TestTrue(TEXT("its row is on the chosen ground"), Chosen != nullptr && Chosen->bChosen);
	const TArray<FCataclysmForgePreviewRow> Foot = Screen->Preview();
	TestTrue(TEXT("the foot names the craft and the base, and then what it costs"),
			 Foot.Num() >= 2 && Foot[0].Key == TEXT("Change base") && Foot[0].Value == TEXT("Hood")
				 && Foot.Last().Key == TEXT("Cost"));
	TestEqual(TEXT("the first press changes nothing"), Scene.Bag()->ItemAt(Cell)->Base, Helm);
	TestEqual(TEXT("and takes no gold"), Scene.State->GetOwnGold(), GoldBefore);

	// ANOTHER BASE'S PRESS CHOOSES THAT ONE INSTEAD: no list to go back through.
	Screen->ClickActionForTests(UCataclysmForgeLayout::ChangeBaseButtonNameFor(Visage));
	TestEqual(TEXT("another base's press chooses it instead"), Screen->ConfirmText(),
			  FString(TEXT("Change to Visage: 900 gold, 1 day")));
	TestEqual(TEXT("still nothing changed"), Scene.Bag()->ItemAt(Cell)->Base, Helm);

	Screen->ConfirmForTests();
	AddInfo(FString::Printf(TEXT("CONFIRMED: %s; %lld gold paid; day %d to %d; '%s'"), *Scene.Bag()->ItemAt(Cell)->Base.ToString(),
							GoldBefore - Scene.State->GetOwnGold(), DayBefore, Scene.Run->Day(), *Screen->MessageText()));
	TestEqual(TEXT("**the confirm makes it a Visage**"), Scene.Bag()->ItemAt(Cell)->Base, Visage);
	TestEqual(TEXT("**the price the rows showed is the price paid**"), GoldBefore - Scene.State->GetOwnGold(), GoldShown);
	TestEqual(TEXT("and one day passed"), Scene.Run->Day(), DayBefore + 1);
	TestTrue(TEXT("the screen says so"),
			 Screen->MessageText().StartsWith(TEXT("Its base is Visage now, from Helm. It cost 900 gold and 1 day of the run.")));
	TestFalse(TEXT("nothing waits"), Screen->IsConfirmWaiting());
	// THE LIST FOLLOWS THE PIECE: the visage is today's, and the helm is one it can become.
	const TArray<FCataclysmForgeBaseAction> Now = Screen->BaseActionsShown();
	TestEqual(TEXT("the list follows the piece"),
			  FString::JoinBy(Now, TEXT(" | "), [](const FCataclysmForgeBaseAction& Each) { return Each.Label; }),
			  FString(TEXT("Visage | Casque | Circlet | Diadem | Helm | Hood")));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB7. The words: no text of this craft puts "a" or "an" before a base's name, for each of the 130 bases.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeNoArticleTest,
	"Cataclysm.ForgeBaseChange.NoTextPutsAnArticleBeforeABasesName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeNoArticleTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	if (!TestNotNull(TEXT("set-up: the base table"), Bases) || !TestNotNull(TEXT("set-up: the affix table"), Affixes))
	{
		return false;
	}
	const auto HasArticleBefore = [](const FString& Text, const FString& Name)
	{
		const FString Padded = TEXT(" ") + Text;
		return Padded.Contains(TEXT(" a ") + Name, ESearchCase::IgnoreCase)
			|| Padded.Contains(TEXT(" an ") + Name, ESearchCase::IgnoreCase);
	};
	TestTrue(TEXT("CONTROL: an article is found inside a text"),
			 HasArticleBefore(TEXT("This piece is a Gauntlets."), TEXT("Gauntlets")));
	TestTrue(TEXT("CONTROL: and at its start"), HasArticleBefore(TEXT("An Amulet cannot"), TEXT("Amulet")));

	const TArray<FName> All = Bases->GetRowNames();
	TestEqual(TEXT("130 bases are read"), All.Num(), 130);
	int32 Read = 0;
	for (const FName& From : All)
	{
		FCataclysmItem Item = Piece(From);
		// ITS TODAY'S LINE, with its built-in stats and without.
		TArray<FString> Texts;
		for (const FCataclysmForgeBaseAction& Each : UCataclysmForgeLayout::BaseActionsFor(Item, Bases, Affixes))
		{
			if (Each.bToday)
			{
				Texts.Add(UCataclysmForgeLayout::BaseTodayLine(Each));
				FCataclysmForgeBaseAction Bare = Each;
				Bare.Stats.Reset();
				Texts.Add(UCataclysmForgeLayout::BaseTodayLine(Bare));
			}
		}
		// THE NEXT BASE OF ITS KIND, so each base is named once as the old one and once as the new one.
		const TArray<FName> Kind = UCataclysmItemModifiers::BasesOfTheKindOf(Bases, From);
		const FName To = Kind.IsEmpty() ? NAME_None : Kind[(Kind.IndexOfByKey(From) + 1) % Kind.Num()];
		const FCataclysmForgeBaseChange Plan = Rule(Item, To);
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s can become %s"), *From.ToString(), *To.ToString()), Plan.bPossible))
		{
			continue;
		}
		Texts.Add(UCataclysmForge::ChangeBaseQuestion(Plan));
		Texts.Add(UCataclysmForge::ChangeBaseDoneText(Plan));
		Texts.Add(FCataclysmPlayLoopLog::ForgeBaseChangeLine(Plan.FromName, Plan.ToName, Plan.Gold, 0, 10, 1, 20, 21));
		// AND THE REFUSALS THAT NAME A BASE: the one it has, and one of another kind each way round.
		const FName Other = Kind.Contains(Helm) ? Sword : Helm;
		const FCataclysmForgeBaseChange Away = Rule(Item, Other);
		const FCataclysmForgeBaseChange Back = Rule(Piece(Other), From);
		Texts.Add(Rule(Item, From).Refusal);
		Texts.Add(Away.Refusal);
		Texts.Add(Back.Refusal);
		TestTrue(*FString::Printf(TEXT("set-up: %s has all eight texts"), *From.ToString()),
				 Texts.Num() == 8 && !Texts.ContainsByPredicate([](const FString& Text) { return Text.IsEmpty(); }));
		for (const FString& Text : Texts)
		{
			for (const FString& Name : {Plan.FromName, Plan.ToName, Away.ToName})
			{
				TestFalse(*FString::Printf(TEXT("an article before %s in '%s'"), *Name, *Text), HasArticleBefore(Text, Name));
			}
			++Read;
		}
	}
	AddInfo(FString::Printf(TEXT("NO ARTICLE: %d texts of %d bases read"), Read, All.Num()));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// FB8. Too little gold: said once under the heading, and each base's row keeps its price, greyed, with no reason of its
// own. On the generated screen, so what is drawn is read.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmForgeBaseChangeTooLittleGoldTest,
	"Cataclysm.ForgeBaseChange.TooLittleGoldIsSaidOnceUnderTheHeadingAndTheRowsKeepTheirPriceGreyed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmForgeBaseChangeTooLittleGoldTest::RunTest(const FString&)
{
	using namespace CataclysmForgeBaseChangeTest;
	const TSubclassOf<UCataclysmForgeWidget> ScreenClass = TSoftClassPtr<UCataclysmForgeWidget>(
		FSoftObjectPath(TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C"))).LoadSynchronous();
	if (!TestNotNull(TEXT("set-up: WBP_CraftingScreen loads"), ScreenClass.Get()))
	{
		return false;
	}
	FBaseChangeScene Scene = MakeScene();
	if (!TestTrue(TEXT("set-up: the scene was built"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 Cell = Scene.Bag()->AddItem(Piece(Helm));
	UCataclysmForgeWidget* Screen = CreateWidget<UCataclysmForgeWidget>(Scene.World, ScreenClass);
	if (!TestNotNull(TEXT("set-up: the screen was made from the asset"), Screen))
	{
		return false;
	}
	const FString Why = TEXT("Changing the base takes 500 gold; 120 gold held.");
	const FName HoodButton = UCataclysmForgeLayout::ChangeBaseButtonNameFor(Hood);
	const auto TimesSaid = [Screen, &Why]()
	{
		int32 Times = 0;
		for (const FCataclysmCraftRow& Row : Screen->RowsShown())
		{
			Times += (Row.Label == Why ? 1 : 0) + (Row.Cost.Refusal == Why ? 1 : 0);
		}
		return Times;
	};
	Screen->SetWorldContextForTests(Scene.World);
	Screen->RefreshDisplay();
	Screen->ClickPieceForTests(UCataclysmForgeLayout::ButtonNameFor(FCataclysmForgeTarget::Carried(Cell)));
	const UCataclysmCraftActionRow* Drawn = Screen->ActionRowForTests(HoodButton);
	TestTrue(TEXT("CONTROL: with enough gold the hood's row is drawn in the ink"),
			 Drawn != nullptr && Drawn->ActionColourShown() == CataclysmCraftingLook::Ink());
	TestEqual(TEXT("CONTROL: and nothing is said"), TimesSaid(), 0);

	Scene.State->SetOwnGold(120);
	Screen->RefreshDisplay();
	const TArray<FCataclysmCraftRow> Rows = Screen->RowsShown();
	const int32 Heading = Rows.IndexOfByPredicate(
		[](const FCataclysmCraftRow& Row) { return Row.bHeading && Row.Family == ECataclysmCraftFamily::Base; });
	if (!TestTrue(TEXT("set-up: the group is listed"), Heading != INDEX_NONE && Rows.IsValidIndex(Heading + 2)))
	{
		return false;
	}
	TestEqual(TEXT("**it is said once**"), TimesSaid(), 1);
	TestEqual(TEXT("**right under the heading**"), Rows[Heading + 1].Label, Why);
	TestEqual(TEXT("then today's base"), Rows[Heading + 2].Label, FString(TEXT("Base now: Helm: +80 to armor")));
	int32 Offered = 0;
	for (const FCataclysmForgeBaseAction& Each : Screen->BaseActionsShown())
	{
		if (Each.bToday)
		{
			continue;
		}
		const UCataclysmCraftActionRow* Row = Screen->ActionRowForTests(Each.ButtonName);
		if (!TestNotNull(*FString::Printf(TEXT("%s's row is drawn"), *Each.Label), Row))
		{
			continue;
		}
		++Offered;
		TestEqual(*FString::Printf(TEXT("%s keeps its gold"), *Each.Label), Row->GoldShown(), FString(TEXT("500")));
		TestEqual(*FString::Printf(TEXT("%s keeps its days"), *Each.Label), Row->DaysShown(), FString(TEXT("1")));
		TestFalse(*FString::Printf(TEXT("%s has no reason of its own"), *Each.Label), Row->IsReasonShown());
		TestEqual(*FString::Printf(TEXT("%s is greyed"), *Each.Label), Row->ActionColourShown(), CataclysmCraftingLook::Greyed());
	}
	TestEqual(TEXT("five bases are offered"), Offered, 5);
	// A PRESS STILL SAYS WHY, and asks nothing.
	Screen->ClickActionForTests(HoodButton);
	TestEqual(TEXT("a press says why"), Screen->MessageText(), Why);
	TestFalse(TEXT("and nothing waits"), Screen->IsConfirmWaiting());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
