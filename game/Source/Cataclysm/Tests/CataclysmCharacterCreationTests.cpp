// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmCharacterCreationWidget.h"
#include "Interface/CataclysmCharacterLookPanel.h"
#include "Interface/CataclysmCharacterSelectWidget.h"
#include "Interface/CataclysmNewCharacterWidget.h"
#include "Player/CataclysmGameInstance.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * Character creation: choosing a starting weapon type and a damage type.
 *
 * WHAT THESE GUARD. Issue #50 and `docs/Cataclysm_GDD_v2.md` section IV. Before
 * this, two hard-coded strings on `UCataclysmWeaponSlotsComponent` were the whole
 * answer -- `StartingWeaponType` was `Greataxe` and `DamageType` was `Demonic` --
 * and both said in their own comments that they were standing in for a character
 * creator that did not exist.
 *
 * THE ONE THAT MATTERS MOST IS THE ONE ABOUT A CHARACTER THAT CHOSE NOTHING.
 * Every other automation test in this project stands a character up without
 * going anywhere near the creator, so if the defaults stopped answering, several
 * hundred tests would change behaviour at once and this feature would be the
 * cause. `ACharacterThatChoseNothingIsExactlyTheCharacterItWasBefore` is that
 * check, and it is deliberately the plainest test in the file.
 *
 * THE SECOND MOST IMPORTANT IS THE ONE THAT USES A REAL POSSESSED PAWN.
 * `TheChoiceReachesARealCharacter` drives `ApplyCreationChoice` on a spawned
 * player and reads what the character is actually holding afterwards. Every
 * other test here works on plain values, and the handoff of 2026-08-24 records
 * why that is not enough on its own: the Enemy Score award was fully covered by
 * tests that computed a score, and deleting the whole award from the one place
 * it happened passed all of them.
 *
 * WHAT IS DELIBERATELY NOT COVERED. Anything a person can see. The automation
 * command in `tools/unreal_build.py` passes `-nullrhi` and runs with no editor,
 * so `WBP_CharacterCreation` cannot be loaded and no widget draws. The screen's
 * logic is reached by constructing `UCataclysmCharacterCreationWidget` with no
 * Blueprint at all, which is why every bound pointer in it is checked before it
 * is used.
 */

namespace CataclysmCreationTest
{
	// BEGUN PLAY, BECAUSE A CHARACTER'S STARTING WEAPON IS PUT ON IN
	// BeginPlay. `ACataclysmPlayerCharacter::GiveStartingWeapon` runs from
	// there rather than from possession, so in a world that has not begun
	// play the character would be holding nothing and every test below
	// about what comes off would be testing an empty hand.
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/**
	 * A weapon skill matrix this test controls.
	 *
	 * BUILT RATHER THAN LOADED, so a case can be set up that the real matrix
	 * does not contain and so a change to the design workbook cannot silently
	 * change what these tests mean. The real matrix is exercised instead by
	 * `tools/tests/test_character_creation_matches_the_design.py`, which
	 * compares it against the design document, and by
	 * `EveryDemonicWeaponSaysAllSixOfItsSkillsWork` below.
	 *
	 * THE SIX SLOTS OF ONE PAIRING ARE THE INTERESTING PART. `Sword` and `War`
	 * has three of its five weapon rows written and two not, and War's Aura
	 * written on the `All` row, so `DesignedSkillCount` has something to count
	 * that is neither nothing nor everything. Only one of those four has a
	 * shape, so `WorkingSkillCount` counts fewer still: the other three are
	 * granted the placeholder, as the real War rows are.
	 *
	 * `Greataxe` and `Demonic` IS ALL SIX, five weapon rows and the Aura on the
	 * `All` row, each with a shape, as every real Demonic weapon is. Every
	 * Demonic weapon read "5 of 6" until the owner's report of 2026-11-24.
	 *
	 * THE AURAS SIT ON `All` ROWS, AS THEY DO IN THE REAL MATRIX. Until
	 * 2026-11-24 War's sat on a `Sword` row here, a row the real matrix has
	 * nothing like, and that is why counting only the weapon's rows passed.
	 */
	UDataTable* MakeWeaponSkillTable(FAutomationTestBase& Test)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmWeaponSkillRow::StaticStruct();

		const TArray<FString> Problems = Table->CreateTableFromCSVString(TEXT(
			"Name,WeaponType,DamageType,Slot,SkillName,SkillDescription,Tags,Shape,ShapeParams,CritChancePercent,DamagePercent,Cooldown,ManaCost,FervourCost\r\n"
			// Sword: War with three weapon skills written, one with a shape, and
			// Death with none.
			"War_Sword_Heavy,Sword,War,Heavy,Precise Cut,Cuts.,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"
			"War_Sword_Special,Sword,War,Special,Wild Swing,Swings.,,,,-1,-1,-1,-1,-1\r\n"
			"War_Sword_Support,Sword,War,Support,Guard,Guards.,,,,-1,-1,-1,-1,-1\r\n"
			"War_Sword_Ultimate,Sword,War,Ultimate,,,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"
			"War_Sword_Movement,Sword,War,Movement,,,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"
			"Death_Sword_Heavy,Sword,Death,Heavy,,,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"
			// Staff: two casters and no War, which is the design's own rule --
			// "Wand and Staff are excluded from War, which has no caster build".
			"Death_Staff_Heavy,Staff,Death,Heavy,Grave Bolt,Bolts.,,Projectile,Range=8,-1,-1,-1,-1,-1\r\n"
			"Demonic_Staff_Heavy,Staff,Demonic,Heavy,Hellfire,Burns.,,Projectile,Range=8,-1,-1,-1,-1,-1\r\n"
			// Greataxe and Demonic: the pair a character has when nobody chose,
			// with all five of its weapon skills written and shaped.
			"Demonic_Greataxe_Support,Greataxe,Demonic,Support,Burning Wrath,Rages.,,SelfBuff,Duration=10,-1,-1,-1,-1,-1\r\n"
			"Demonic_Greataxe_Heavy,Greataxe,Demonic,Heavy,Cleave,Cleaves.,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"
			"Demonic_Greataxe_Ultimate,Greataxe,Demonic,Ultimate,Pyroclasm,Erupts.,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"
			"Demonic_Greataxe_Movement,Greataxe,Demonic,Movement,Infernal Plunge,Leaps.,,Movement,Range=10,-1,-1,-1,-1,-1\r\n"
			"Demonic_Greataxe_Special,Greataxe,Demonic,Special,Emberhurl,Hurls.,,Projectile,Range=8,-1,-1,-1,-1,-1\r\n"
			// Greataxe and War: one skill written and none with a shape.
			"War_Greataxe_Heavy,Greataxe,War,Heavy,Sunder,Sunders.,,,,-1,-1,-1,-1,-1\r\n"
			// A Shield does carry skills. It is excluded for a different reason.
			"War_Shield_Heavy,Shield,War,Heavy,Shield Bash,Bashes.,,Strike,Radius=2,-1,-1,-1,-1,-1\r\n"
			// The auras, which do not care what is held. Counting one of these
			// rows as a weapon would give every weapon every damage type. War's
			// has no shape, as the real War Aura has none.
			"War_All_Aura,All,War,Aura,Banner,Flies.,,,,-1,-1,-1,-1,-1\r\n"
			"Demonic_All_Aura,All,Demonic,Aura,Conflagration,Smoulders.,,Aura,Radius=10,-1,-1,-1,-1,-1\r\n"
			"Death_All_Aura,All,Death,Aura,Pall,Chills.,,Aura,Radius=10,-1,-1,-1,-1,-1\r\n"
			"Void_All_Aura,All,Void,Aura,Dread,Spreads.,,Strike,Radius=4,-1,-1,-1,-1,-1\r\n"));

		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}

	/**
	 * An item bases table this test controls, with four weapon types in it.
	 *
	 * ONE OF THEM IS THE SHIELD, deliberately, so the exclusion is something
	 * this test can watch happen rather than something it assumes.
	 */
	UDataTable* MakeItemBaseTable(FAutomationTestBase& Test)
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FCataclysmItemBaseRow::StaticStruct();

		const TArray<FString> Problems = Table->CreateTableFromCSVString(TEXT(
			"Name,BaseName,Slot,Hands,SubType,WeaponType,MaxDamageTypes,AttackSpeed,BasicShape,BasicShapeParams,CellsWide,CellsHigh,Implicit1Stat,Implicit1Kind,Implicit1Value,Implicit2Stat,Implicit2Kind,Implicit2Value,Implicit1AtZero,Implicit2AtZero\r\n"
			"Weapon_Sword,Sword,Weapon,1,Slashing,Sword,4,1.3,Strike,Radius=1.8,1,3,attack_damage,flat,40.0,,,0.0,16,0\r\n"
			"Weapon_Shield,Shield,Weapon,1,Blunt,Shield,4,1.0,Strike,Radius=1.5,2,3,armor,flat,300.0,,,0.0,120,0\r\n"
			"Weapon_Greataxe,Greataxe,Weapon,2,Slashing,Greataxe,8,1.1,Strike,Radius=2.7,2,6,attack_damage,flat,72.0,,,0.0,29,0\r\n"
			"Weapon_Staff,Staff,Weapon,2,Magic,Staff,8,1.3,Projectile,Range=7.2,2,6,attack_damage,flat,66.0,,,0.0,26,0\r\n"
			"Head_Helm,Helm,Head,0,,,0,0.0,,,2,2,armor,flat,200.0,,,0.0,80,0\r\n"));

		for (const FString& Problem : Problems)
		{
			Test.AddError(Problem);
		}
		return Problems.Num() == 0 ? Table : nullptr;
	}

	/** A choice, in one expression. */
	FCataclysmCreationChoice Choose(const TCHAR* WeaponType, const TCHAR* DamageType)
	{
		FCataclysmCreationChoice Made;
		Made.WeaponType = FName(WeaponType);
		Made.DamageType = FName(DamageType);
		return Made;
	}

	/** A possessed player character in this world, or null if any part failed.
	 *
	 *  THE SAME HELPER `CataclysmLootStatsTest` USES, and for the same reason:
	 *  `AController::Possess` rather than `APawn::PossessedBy`, because only the
	 *  first tells the controller which pawn it has. */
	ACataclysmPlayerCharacter* SpawnPossessedPlayer(UWorld* World,
												   const FVector& At = FVector::ZeroVector)
	{
		ACataclysmPlayerState* PlayerState =
			World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character =
			World->SpawnActor<ACataclysmPlayerCharacter>(At, FRotator::ZeroRotator);

		if (!PlayerState || !Controller || !Character)
		{
			return nullptr;
		}

		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Character);
		return Character;
	}
}

// ---------------------------------------------------------------------------
// What the creator offers
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationOffersEveryWeaponButTheShieldTest,
	"Cataclysm.Creation.EveryWeaponTypeExceptTheShieldIsOffered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationOffersEveryWeaponButTheShieldTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Bases = MakeItemBaseTable(*this);
	if (!Bases)
	{
		return false;
	}

	const TArray<FName> Offered =
		UCataclysmCharacterCreation::StartingWeaponTypes(Bases);

	// THE HELM IS NOT A WEAPON AND IS NOT COUNTED. Its WeaponType column is
	// empty, which is how the table says "this is armour".
	TestEqual(TEXT("three of the four weapon rows are offered"), Offered.Num(), 3);
	TestFalse(TEXT("the Shield is not offered"),
			  Offered.Contains(FName(TEXT("Shield"))));
	TestTrue(TEXT("the Sword is"), Offered.Contains(FName(TEXT("Sword"))));
	TestTrue(TEXT("the Greataxe is"), Offered.Contains(FName(TEXT("Greataxe"))));
	TestTrue(TEXT("the Staff is"), Offered.Contains(FName(TEXT("Staff"))));

	// ONE-HANDED FIRST, THEN TWO-HANDED, ALPHABETICAL WITHIN EACH. The order is
	// what a screen draws its buttons in, so it has to be stable rather than
	// whatever a TMap happens to hand back.
	TestEqual(TEXT("the one-handed weapon comes first"), Offered[0],
			  FName(TEXT("Sword")));
	TestEqual(TEXT("then the two-handed ones, alphabetically"), Offered[1],
			  FName(TEXT("Greataxe")));
	TestEqual(TEXT("Staff after Greataxe"), Offered[2], FName(TEXT("Staff")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationShieldRefusalSaysWhyTest,
	"Cataclysm.Creation.AShieldIsRefusedAndTheRefusalSaysWhy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationShieldRefusalSaysWhyTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Bases = MakeItemBaseTable(*this);
	UDataTable* Skills = MakeWeaponSkillTable(*this);
	if (!Bases || !Skills)
	{
		return false;
	}

	// THE MATRIX DOES GIVE A SHIELD WAR SKILLS, so this is refused by the
	// creator's own rule rather than by the pairing being illegal. That is what
	// makes the test worth writing: the two refusals are different and the
	// message has to be the right one.
	const FString Refusal = UCataclysmCharacterCreation::RefusalFor(
		Skills, Bases, Choose(TEXT("Shield"), TEXT("War")));

	TestFalse(TEXT("a Shield is refused as a starting weapon"),
			  Refusal.IsEmpty());
	TestTrue(TEXT("and the refusal says it grants no attack damage"),
			 Refusal.Contains(TEXT("no attack damage")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationDamageTypesComeFromTheMatrixTest,
	"Cataclysm.Creation.AWeaponOffersOnlyTheDamageTypesTheMatrixGivesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationDamageTypesComeFromTheMatrixTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	if (!Skills || !Bases)
	{
		return false;
	}

	const TArray<FName> OnASword =
		UCataclysmCharacterCreation::DamageTypesFor(Skills, FName(TEXT("Sword")));
	TestEqual(TEXT("a Sword carries the two the matrix gives it"),
			  OnASword.Num(), 2);

	// IN THE DESIGN'S ORDER, WHICH IS WAR THEN DEATH, and not in the order the
	// rows happen to sit in the table.
	TestEqual(TEXT("War first"), OnASword[0], FName(TEXT("War")));
	TestEqual(TEXT("then Death"), OnASword[1], FName(TEXT("Death")));

	const TArray<FName> OnAStaff =
		UCataclysmCharacterCreation::DamageTypesFor(Skills, FName(TEXT("Staff")));
	TestFalse(TEXT("a Staff cannot carry War, which the design excludes"),
			  OnAStaff.Contains(FName(TEXT("War"))));
	TestTrue(TEXT("a Staff carries Death"),
			 OnAStaff.Contains(FName(TEXT("Death"))));

	// THE AURA ROW MUST NOT LEAK. It has WeaponType `All`, and counting it would
	// give every weapon Void.
	TestFalse(TEXT("the weapon-independent aura row gives a Sword no Void"),
			  OnASword.Contains(FName(TEXT("Void"))));
	TestEqual(TEXT("and asking about `All` itself answers nothing"),
			  UCataclysmCharacterCreation::DamageTypesFor(
				  Skills, FName(TEXT("All"))).Num(), 0);

	// AND THE SAME QUESTION FROM THE OTHER SIDE AGREES WITH IT.
	const TArray<FName> CarryWar =
		UCataclysmCharacterCreation::WeaponTypesFor(Skills, Bases,
													FName(TEXT("War")));
	TestTrue(TEXT("a Sword is among the weapons that carry War"),
			 CarryWar.Contains(FName(TEXT("Sword"))));
	TestFalse(TEXT("and the Shield is not, because it is never offered"),
			  CarryWar.Contains(FName(TEXT("Shield"))));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationCountsDesignedSkillsTest,
	"Cataclysm.Creation.TheDesignedSkillCountIsCountedFromTheMatrix",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationCountsDesignedSkillsTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	if (!Skills)
	{
		return false;
	}

	// A ROW WITH NO SKILL NAME IS A PAIRING THE DESIGN ALLOWS AND NOBODY HAS
	// WRITTEN. A pairing that counts 0 is not offered by the creator:
	// `ADamageTypeWithNoSkillWrittenForTheWeaponIsNotOffered`.
	//
	// FOUR, AND THE FOURTH IS WAR'S AURA ON THE `All` ROW. Three of the Sword's
	// five War rows are written; counting only rows that name the Sword gave 3,
	// which is the "5 of 6" the owner saw on every Demonic weapon (2026-11-24).
	TestEqual(TEXT("Sword and War has four of its six written, its Aura among them"),
			  UCataclysmCharacterCreation::DesignedSkillCount(
				  Skills, FName(TEXT("Sword")), FName(TEXT("War"))), 4);

	// NONE, ALTHOUGH DEATH'S AURA IS WRITTEN. A weapon with no written skill of
	// its own is given no Aura either (`UCataclysmWeaponSkills::SkillsFor`), so
	// counting the Aura here would promise a skill the character never gets.
	TestEqual(TEXT("Sword and Death has none, though the pairing is legal and Death's Aura is written"),
			  UCataclysmCharacterCreation::DesignedSkillCount(
				  Skills, FName(TEXT("Sword")), FName(TEXT("Death"))), 0);

	TestEqual(TEXT("`All` is not a weapon, so it is given nothing"),
			  UCataclysmCharacterCreation::DesignedSkillCount(
				  Skills, FName(TEXT("All")), FName(TEXT("Void"))), 0);

	const FString Summary = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Sword"), TEXT("Death")));
	AddInfo(FString::Printf(TEXT("SWORD AND DEATH: '%s'"), *Summary));
	TestEqual(TEXT("and the summary line says so in words"), Summary,
			  FString(TEXT("Death, Sword    no skills are designed for this pairing yet")));

	return true;
}

/**
 * A pairing's sixth skill is its damage type's Aura, on the matrix's `All` row,
 * and the line counts it.
 *
 * THE OWNER'S REPORT, 2026-11-24: "no matter what weapon you select if you pick
 * demonic it says there's one skill not built for all of them." Every Demonic
 * weapon read "5 of 6 skills designed" while the character was given all six,
 * because the count matched only rows that name the weapon. Prints "DEMONIC
 * LINES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationCountsTheAuraTest,
	"Cataclysm.Creation.TheDamageTypesAuraIsCountedAsTheSixthSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationCountsTheAuraTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	if (!Skills)
	{
		return false;
	}

	const FName Greataxe(TEXT("Greataxe"));
	const FName Staff(TEXT("Staff"));
	const FName Demonic(TEXT("Demonic"));

	const FString Whole = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Greataxe"), TEXT("Demonic")));
	const FString Partial = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Staff"), TEXT("Demonic")));
	AddInfo(FString::Printf(TEXT("DEMONIC LINES: '%s'; '%s'"), *Whole, *Partial));

	// FIVE WEAPON ROWS AND THE AURA. Without the Aura this is 5.
	TestEqual(TEXT("Greataxe and Demonic has all six written"),
			  UCataclysmCharacterCreation::DesignedSkillCount(Skills, Greataxe, Demonic), 6);
	TestEqual(TEXT("and all six work, each having a shape with a template"),
			  UCataclysmCharacterCreation::WorkingSkillCount(Skills, Greataxe, Demonic), 6);
	TestEqual(TEXT("so the line says six of six work and nothing else"), Whole,
			  FString(TEXT("Demonic, Greataxe    6 of 6 skills work")));

	// ONE WEAPON ROW AND THE AURA. The four slots with nothing written are said
	// to be not designed, rather than left out of a line that says "2 of 6".
	TestEqual(TEXT("Staff and Demonic has its Hellfire and the Aura written"),
			  UCataclysmCharacterCreation::DesignedSkillCount(Skills, Staff, Demonic), 2);
	TestEqual(TEXT("and both work"),
			  UCataclysmCharacterCreation::WorkingSkillCount(Skills, Staff, Demonic), 2);
	TestEqual(TEXT("so the line names the four slots not designed"), Partial,
			  FString(TEXT("Demonic, Staff    2 of 6 skills work; 4 are not designed yet")));

	return true;
}

/**
 * A written skill with no shape is granted the placeholder and does nothing, and
 * the line says how many of those there are rather than counting them as built.
 *
 * WHAT THE LINE SAID BEFORE. "%d of 6 skills designed" counted a row with a skill
 * name, so every War weapon read "5 of 6 skills designed" while all but two at
 * most of its skills were granted `UCataclysmUndesignedSkill`: 7 of War's 61 rows
 * have a shape (measured 2026-11-24). Prints "PLACEHOLDER LINES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationReportsPlaceholderSkillsTest,
	"Cataclysm.Creation.AWrittenSkillWithNoShapeIsSaidToDoNothingYet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationReportsPlaceholderSkillsTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	if (!Skills)
	{
		return false;
	}

	const FName Sword(TEXT("Sword"));
	const FName Greataxe(TEXT("Greataxe"));
	const FName War(TEXT("War"));

	const FString SomeWork = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Sword"), TEXT("War")));
	const FString NoneWork = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Greataxe"), TEXT("War")));
	AddInfo(FString::Printf(TEXT("PLACEHOLDER LINES: '%s'; '%s'"), *SomeWork, *NoneWork));

	// FOUR WRITTEN AND ONE WORKING: the Heavy has a shape; the Special, the
	// Support and War's Aura have none.
	TestEqual(TEXT("Sword and War has four written"),
			  UCataclysmCharacterCreation::DesignedSkillCount(Skills, Sword, War), 4);
	TestEqual(TEXT("of which one works"),
			  UCataclysmCharacterCreation::WorkingSkillCount(Skills, Sword, War), 1);
	TestEqual(TEXT("and the line says all three kinds"), SomeWork,
			  FString(TEXT("War, Sword    1 of 6 skills work; 3 more are designed and do "
						   "nothing yet; 2 are not designed yet")));

	// NONE WORKING. "Are designed", not "more are designed": there is nothing
	// for them to be more than.
	TestEqual(TEXT("Greataxe and War has two written, its Sunder and War's Aura"),
			  UCataclysmCharacterCreation::DesignedSkillCount(Skills, Greataxe, War), 2);
	TestEqual(TEXT("and neither works"),
			  UCataclysmCharacterCreation::WorkingSkillCount(Skills, Greataxe, War), 0);
	TestEqual(TEXT("so the line says none work and why"), NoneWork,
			  FString(TEXT("War, Greataxe    0 of 6 skills work; 2 are designed and do "
						   "nothing yet; 4 are not designed yet")));

	return true;
}

/**
 * Every weapon that carries Demonic says all six of its skills work, on the real
 * weapon skill matrix.
 *
 * THE OWNER'S REPORT ITSELF, read off the table the game ships rather than one
 * built here: "no matter what weapon you select if you pick demonic it says
 * there's one skill not built for all of them" (2026-11-24). Every Demonic row has
 * a shape (`tools/tests/test_demonic_skills.py` holds that), so every Demonic
 * weapon has six skills that work.
 *
 * ALSO PRINTS TWO LINES IT DOES NOT ASSERT, War and a Crossbow and Death and a
 * Sword, so a run shows what a player sees for a War weapon and for a pairing
 * with nothing written: War's shapes and the other damage types' weapons are
 * still being written, and pinning those lines would fail each time one is.
 * Prints "CREATION LINES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationEveryDemonicWeaponWorksTest,
	"Cataclysm.Creation.EveryDemonicWeaponSaysAllSixOfItsSkillsWork",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationEveryDemonicWeaponWorksTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!Skills || !Bases)
	{
		AddError(TEXT("The real weapon skill matrix or item bases table did not load."));
		return false;
	}

	const FName Demonic(TEXT("Demonic"));
	const TArray<FName> Weapons =
		UCataclysmCharacterCreation::WeaponTypesFor(Skills, Bases, Demonic);

	// NOT VACUOUS: a matrix that offered Demonic on nothing would pass the loop.
	TestTrue(TEXT("some weapon carries Demonic"), Weapons.Num() > 0);

	TArray<FString> Lines;
	for (const FName& Weapon : Weapons)
	{
		FCataclysmCreationChoice Choice;
		Choice.WeaponType = Weapon;
		Choice.DamageType = Demonic;

		const FString Line = UCataclysmCharacterCreation::SummaryFor(Skills, Choice);
		Lines.Add(Line);
		TestEqual(*FString::Printf(TEXT("%s and Demonic says all six work"),
								   *Weapon.ToString()),
				  Line,
				  FString::Printf(TEXT("Demonic, %s    6 of 6 skills work"),
								  *Weapon.ToString()));
	}

	const FString DeathSword = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Sword"), TEXT("Death")));
	const FString WarCrossbow = UCataclysmCharacterCreation::SummaryFor(
		Skills, Choose(TEXT("Crossbow"), TEXT("War")));
	AddInfo(FString::Printf(
		TEXT("CREATION LINES: %d Demonic weapons: %s. Not asserted: '%s'; '%s'"),
		Weapons.Num(), *FString::Join(Lines, TEXT("; ")), *DeathSword, *WarCrossbow));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationClassesPerDamageTypeTest,
	"Cataclysm.Creation.EveryDamageTypeUnlocksThreeNamedClasses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationClassesPerDamageTypeTest::RunTest(const FString&)
{
	const TMap<FName, TArray<FName>>& Map =
		UCataclysmCharacterCreation::ClassesByDamageType();

	TestEqual(TEXT("eight damage types"), Map.Num(), 8);

	TSet<FName> EveryClass;
	for (const TPair<FName, TArray<FName>>& Pair : Map)
	{
		TestEqual(*FString::Printf(TEXT("%s unlocks three classes"),
								   *Pair.Key.ToString()),
				  Pair.Value.Num(), 3);
		for (const FName& Class : Pair.Value)
		{
			EveryClass.Add(Class);
		}
	}

	// TWENTY-FOUR DISTINCT NAMES. A class belongs to exactly one damage type, so
	// a repeat here is a copying mistake rather than a design.
	TestEqual(TEXT("twenty-four distinct classes"), EveryClass.Num(), 24);

	// THE VERTICAL SLICE'S OWN THREE, BY NAME, and in their order: the first is
	// the class a new Demonic character stands on before it spends a point
	// (`UCataclysmPlayerClassStats::ClassFor`).
	const TArray<FName>& Demonic =
		UCataclysmCharacterCreation::ClassesFor(FName(TEXT("Demonic")));
	TestEqual(TEXT("Demonic unlocks the Ravager first"), Demonic[0],
			  FName(TEXT("Ravager")));
	TestEqual(TEXT("then the Ritualist"), Demonic[1], FName(TEXT("Ritualist")));
	TestEqual(TEXT("then the Masochist"), Demonic[2], FName(TEXT("Masochist")));

	TestEqual(TEXT("a name that is not a damage type unlocks nothing"),
			  UCataclysmCharacterCreation::ClassesFor(FName(TEXT("Slashing")))
				  .Num(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// The screen's state, with no Blueprint and therefore no widgets at all
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationScreenDropsAnImpossibleDamageTypeTest,
	"Cataclysm.Creation.ChangingWeaponDropsADamageTypeItCannotCarry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationScreenDropsAnImpossibleDamageTypeTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	if (!Skills || !Bases)
	{
		return false;
	}

	UCataclysmCharacterCreationWidget* Screen =
		NewObject<UCataclysmCharacterCreationWidget>();
	Screen->SetTables(Skills, Bases);

	TestFalse(TEXT("no damage type is available before a weapon is chosen"),
			  Screen->DamageTypeIsAvailable(FName(TEXT("War"))));
	TestFalse(TEXT("and choosing one is refused"),
			  Screen->ChooseDamageType(FName(TEXT("War"))));

	TestTrue(TEXT("a Sword can be chosen"),
			 Screen->ChooseWeaponType(FName(TEXT("Sword"))));
	TestTrue(TEXT("and then War is available"),
			 Screen->DamageTypeIsAvailable(FName(TEXT("War"))));
	TestTrue(TEXT("and can be chosen"),
			 Screen->ChooseDamageType(FName(TEXT("War"))));
	TestTrue(TEXT("which is enough to confirm"), Screen->CanConfirm());

	// THE POINT OF THE TEST. A Staff cannot carry War, so changing to one has to
	// let War go. Keeping it would leave the screen saying War is chosen, War is
	// unavailable, and the choice is refused -- three statements of one fact,
	// two of which contradict the third.
	TestTrue(TEXT("changing to a Staff is allowed"),
			 Screen->ChooseWeaponType(FName(TEXT("Staff"))));
	TestEqual(TEXT("and War was let go"), Screen->GetChoice().DamageType,
			  FName(NAME_None));
	TestFalse(TEXT("so the choice can no longer be confirmed"),
			  Screen->CanConfirm());
	TestTrue(TEXT("and the refusal asks for a damage type"),
			 Screen->RefusalText().ToString().Contains(TEXT("damage type")));

	// A DAMAGE TYPE THE NEW WEAPON CAN START WITH IS KEPT. The rule is "drop
	// what cannot be chosen", not "drop it every time".
	TestTrue(TEXT("Demonic is available on a Staff"),
			 Screen->ChooseDamageType(FName(TEXT("Demonic"))));
	TestTrue(TEXT("and a Greataxe has Demonic skills too"),
			 Screen->ChooseWeaponType(FName(TEXT("Greataxe"))));
	TestEqual(TEXT("so Demonic was kept across the change"),
			  Screen->GetChoice().DamageType, FName(TEXT("Demonic")));

	// THE SHIELD IS NOT OFFERED, so the screen refuses it before any table is
	// consulted about damage types.
	TestFalse(TEXT("the screen will not take a Shield"),
			  Screen->ChooseWeaponType(FName(TEXT("Shield"))));
	TestEqual(TEXT("and the Greataxe is still chosen"),
			  Screen->GetChoice().WeaponType, FName(TEXT("Greataxe")));

	return true;
}

/**
 * A damage type the chosen weapon carries and no skill is written for is left off the list, cannot be chosen, and is
 * refused with its own sentence. Ruled by the coordinating session on 2026-12-21: "hide the choice, do not show it
 * disabled". Until then the button was there and could be pressed, and the character made from it had only its basic
 * attack: 40 of the 77 pairs the creator offered.
 *
 * IN THE TABLE ABOVE a Sword carries War, with three skills written, and Death, with none; a Staff carries Death with one.
 * So the same damage type is hidden on one weapon and offered on the other. Prints "CREATION HIDES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationHidesATypeWithNoSkillTest,
	"Cataclysm.Creation.ADamageTypeWithNoSkillWrittenForTheWeaponIsNotOffered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationHidesATypeWithNoSkillTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	if (!Skills || !Bases)
	{
		return false;
	}

	const FName Sword(TEXT("Sword"));
	const FName Staff(TEXT("Staff"));
	const FName War(TEXT("War"));
	const FName Death(TEXT("Death"));
	const FName Void(TEXT("Void"));

	UCataclysmCharacterCreationWidget* Screen = NewObject<UCataclysmCharacterCreationWidget>();
	Screen->SetTables(Skills, Bases);
	const TArray<FName> BeforeAWeapon = Screen->OfferedDamageTypes();

	TestTrue(TEXT("set-up: a Staff can be chosen"), Screen->ChooseWeaponType(Staff));
	const TArray<FName> OnAStaff = Screen->OfferedDamageTypes();
	TestTrue(TEXT("CONTROL: a Staff has a Death skill, so Death can be chosen on it"), Screen->ChooseDamageType(Death));

	TestTrue(TEXT("set-up: then a Sword"), Screen->ChooseWeaponType(Sword));
	const TArray<FName> OnASword = Screen->OfferedDamageTypes();
	const FName KeptOnTheSword = Screen->GetChoice().DamageType;
	const bool bDeathTaken = Screen->ChooseDamageType(Death);
	const bool bWarTaken = Screen->ChooseDamageType(War);
	const TArray<FName> AfterWar = Screen->OfferedDamageTypes();

	const FString DeathRefusal =
		UCataclysmCharacterCreation::RefusalFor(Skills, Bases, Choose(TEXT("Sword"), TEXT("Death")));
	const FString VoidRefusal =
		UCataclysmCharacterCreation::RefusalFor(Skills, Bases, Choose(TEXT("Sword"), TEXT("Void")));

	const auto Joined = [](const TArray<FName>& Names)
	{
		return FString::JoinBy(Names, TEXT(" "), [](const FName& Name) { return Name.ToString(); });
	};
	AddInfo(FString::Printf(TEXT("CREATION HIDES: no weapon [%s]; Staff [%s]; Sword [%s]; Death on a Sword %s, '%s'; Void on a "
								 "Sword '%s'"),
							*Joined(BeforeAWeapon), *Joined(OnAStaff), *Joined(OnASword),
							bDeathTaken ? TEXT("TAKEN") : TEXT("not taken"), *DeathRefusal, *VoidRefusal));

	TestEqual(TEXT("with no weapon chosen all eight are listed"), BeforeAWeapon.Num(), 8);
	TestTrue(TEXT("CONTROL: a Staff has a Death skill, so Death is listed for it"), OnAStaff.Contains(Death));
	TestFalse(TEXT("**A SWORD CARRIES DEATH AND HAS NO DEATH SKILL, SO DEATH IS NOT LISTED**"), OnASword.Contains(Death));
	TestTrue(TEXT("CONTROL: War, with skills, is listed"), OnASword.Contains(War));

	// A TYPE THE WEAPON CAN NEVER CARRY IS STILL LISTED AND CANNOT BE PRESSED, as it was: it says something about the
	// weapon, where a type nobody has written skills for says something about how much of the game is made.
	TestTrue(TEXT("a type a Sword can never carry is still listed"), OnASword.Contains(Void));
	TestFalse(TEXT("and cannot be chosen"), Screen->DamageTypeIsAvailable(Void));

	TestEqual(TEXT("the Death chosen on the Staff was let go when the Sword was chosen"), KeptOnTheSword, FName(NAME_None));
	TestFalse(TEXT("**AND DEATH CANNOT BE CHOSEN ON THE SWORD BY ANY OTHER ROUTE**"), bDeathTaken);
	TestTrue(TEXT("CONTROL: War can"), bWarTaken);

	// THE SCREEN REBUILDS A LIST THAT CHANGED, and a list may not be rebuilt from inside a press on one of its own
	// buttons (`FillChoicePanel`). So choosing a damage type may never change which damage types are listed.
	TestTrue(TEXT("choosing a damage type leaves the list as it was"), AfterWar == OnASword);

	TestTrue(TEXT("the refusal says no skill is written"), DeathRefusal.Contains(TEXT("no skills are written")));
	TestTrue(TEXT("CONTROL: a type it can never carry keeps its own sentence"), VoidRefusal.Contains(TEXT("cannot carry")));
	return true;
}

/**
 * On the tables the game ships, every pair the creator lets a player choose has a skill written, every weapon type has a
 * damage type to choose, and every damage type has a weapon. So no button leads to a character with only its basic
 * attack, and no weapon leads to an empty list. Prints "CREATION OFFERS", one line a weapon.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationEveryOfferHasASkillTest,
	"Cataclysm.Creation.EveryPairAPlayerCanChooseHasASkillAndEveryWeaponHasAPair",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationEveryOfferHasASkillTest::RunTest(const FString&)
{
	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table loads"), Skills)
		|| !TestNotNull(TEXT("set-up: the item base table loads"), Bases))
	{
		return false;
	}

	UCataclysmCharacterCreationWidget* Screen = NewObject<UCataclysmCharacterCreationWidget>();
	Screen->SetTables(Skills, Bases);
	const TArray<FName> Weapons = Screen->OfferedWeaponTypes();
	TestTrue(TEXT("set-up: some weapon types are offered"), Weapons.Num() > 0);

	TSet<FName> TypesWithAWeapon;
	int32 Pairs = 0;
	int32 WithNoSkill = 0;
	for (const FName& Weapon : Weapons)
	{
		Screen->ChooseWeaponType(Weapon);
		const TArray<FName> Listed = Screen->OfferedDamageTypes();
		TArray<FString> Choosable;
		TArray<FString> Greyed;
		for (const FName& Type : Listed)
		{
			if (!Screen->DamageTypeIsAvailable(Type))
			{
				Greyed.Add(Type.ToString());
				continue;
			}
			const int32 Written = UCataclysmCharacterCreation::DesignedSkillCount(Skills, Weapon, Type);
			Choosable.Add(FString::Printf(TEXT("%s %d"), *Type.ToString(), Written));
			TypesWithAWeapon.Add(Type);
			++Pairs;
			WithNoSkill += Written == 0 ? 1 : 0;
		}

		AddInfo(FString::Printf(TEXT("CREATION OFFERS: %s: %s; greyed: %s; not listed: %d"), *Weapon.ToString(),
								*FString::Join(Choosable, TEXT(", ")), *FString::Join(Greyed, TEXT(", ")),
								UCataclysmItemModifiers::DamageTypeNames().Num() - Listed.Num()));
		TestTrue(*FString::Printf(TEXT("%s has a damage type to choose"), *Weapon.ToString()), Choosable.Num() > 0);
	}

	TestTrue(TEXT("some pair can be chosen"), Pairs > 0);
	TestEqual(TEXT("**NO PAIR THAT CAN BE CHOSEN HAS NO SKILL WRITTEN**"), WithNoSkill, 0);
	TestEqual(TEXT("and every damage type can be chosen on some weapon"), TypesWithAWeapon.Num(),
			  UCataclysmItemModifiers::DamageTypeNames().Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationScreenSaysWhatIsUnlockedTest,
	"Cataclysm.Creation.TheScreenNamesTheThreeClassTreesTheChoiceUnlocks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationScreenSaysWhatIsUnlockedTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	if (!Skills || !Bases)
	{
		return false;
	}

	UCataclysmCharacterCreationWidget* Screen =
		NewObject<UCataclysmCharacterCreationWidget>();
	Screen->SetTables(Skills, Bases);

	TestTrue(TEXT("nothing is said before anything is chosen"),
			 Screen->UnlockedClassesText().IsEmpty());

	Screen->ChooseWeaponType(FName(TEXT("Staff")));
	Screen->ChooseDamageType(FName(TEXT("Demonic")));

	const FString Unlocked = Screen->UnlockedClassesText().ToString();
	TestTrue(TEXT("the Ravager is named"), Unlocked.Contains(TEXT("Ravager")));
	TestTrue(TEXT("the Ritualist is named"), Unlocked.Contains(TEXT("Ritualist")));
	TestTrue(TEXT("the Masochist is named"), Unlocked.Contains(TEXT("Masochist")));

	// THE TYPES A STAFF CAN NEVER CARRY ARE LISTED BESIDE THE TWO IT CAN START
	// WITH, which is what teaches a player the relationship between a weapon and
	// a damage type. The one kind left off the list is a type the weapon carries
	// and no skill is written for, and a Staff has none of those here:
	// `ADamageTypeWithNoSkillWrittenForTheWeaponIsNotOffered`.
	TestEqual(TEXT("all eight are listed"), Screen->OfferedDamageTypes().Num(), 8);

	return true;
}

// ---------------------------------------------------------------------------
// Recording the choice, and what a character that chose nothing has
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationDefaultsAreUnchangedTest,
	"Cataclysm.Creation.ACharacterThatChoseNothingIsExactlyTheCharacterItWasBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationDefaultsAreUnchangedTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("a player state was spawned"), State))
	{
		return false;
	}

	// THIS IS THE TEST EVERY OTHER TEST IN THE PROJECT DEPENDS ON. Several
	// hundred automation tests stand a character up without going near the
	// creator, and all of them expect a Greataxe carrying Demonic skills. If
	// these two answers ever move, this feature is the reason.
	TestFalse(TEXT("nobody has chosen"), State->HasChosenAtCreation());
	TestEqual(TEXT("the weapon type is still the Greataxe"),
			  State->GetChosenWeaponType(), FName(TEXT("Greataxe")));
	TestEqual(TEXT("the damage type is still Demonic"),
			  State->GetChosenDamageType(), FName(TEXT("Demonic")));

	// AND THE TWO CONSTANTS THE REST OF THE PROJECT READS AGREE WITH THAT. The
	// weapon slots component's own defaults were the whole answer before the
	// creator existed and are still what a character has.
	TestEqual(TEXT("and they are the constants the creator names"),
			  State->GetChosenWeaponType(),
			  UCataclysmCharacterCreation::DefaultWeaponType);
	TestEqual(TEXT("both of them"), State->GetChosenDamageType(),
			  UCataclysmCharacterCreation::DefaultDamageType);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationPlayerStateRefusesAnIllegalPairTest,
	"Cataclysm.Creation.APlayerStateRefusesAnIllegalPairAndKeepsWhatItHad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationPlayerStateRefusesAnIllegalPairTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	if (!Skills || !Bases || !State)
	{
		return false;
	}

	FString Reason;
	TestTrue(TEXT("a Sword carrying War is taken"),
			 State->ChooseAtCreation(Skills, Bases, FName(TEXT("Sword")),
									 FName(TEXT("War")), Reason));
	TestTrue(TEXT("and somebody has now chosen"), State->HasChosenAtCreation());

	// REFUSED WHOLE, AND WHAT WAS THERE STAYS. A Staff cannot carry War, so this
	// is a pairing the design forbids rather than a weapon that does not exist.
	TestFalse(TEXT("a Staff carrying War is refused"),
			  State->ChooseAtCreation(Skills, Bases, FName(TEXT("Staff")),
									  FName(TEXT("War")), Reason));
	TestTrue(TEXT("and the reason says a Staff cannot carry War"),
			 Reason.Contains(TEXT("cannot carry")));
	TestEqual(TEXT("the Sword is still what was chosen"),
			  State->GetChosenWeaponType(), FName(TEXT("Sword")));
	TestEqual(TEXT("and War with it"), State->GetChosenDamageType(),
			  FName(TEXT("War")));

	// AND SO IS A PAIR NO SKILL IS WRITTEN FOR, which a Sword does carry.
	TestFalse(TEXT("a Sword carrying Death, with no skill written, is refused"),
			  State->ChooseAtCreation(Skills, Bases, FName(TEXT("Sword")),
									  FName(TEXT("Death")), Reason));
	TestTrue(TEXT("and the reason says no skills are written"),
			 Reason.Contains(TEXT("no skills are written")));
	TestEqual(TEXT("and War is still what was chosen"),
			  State->GetChosenDamageType(), FName(TEXT("War")));

	// A SAVED CHOICE IS PUT BACK WITHOUT BEING JUDGED, which is the difference
	// between loading a record and making a choice. A record holds whatever was
	// last written to it, and refusing it would load a different character.
	State->SetCreationChoice(FName(TEXT("Staff")), FName(TEXT("War")));
	TestEqual(TEXT("a loaded record is taken as it is"),
			  State->GetChosenWeaponType(), FName(TEXT("Staff")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationReachesTheSaveRecordTest,
	"Cataclysm.Creation.AChosenPairIsWrittenToTheSaveRecordAndAnUnchosenOneIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationReachesTheSaveRecordTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!Skills || !Bases || !Character)
	{
		return false;
	}

	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();

	// NOBODY CHOSE, SO NOTHING IS WRITTEN, and that is the interesting half.
	// `GetChosenWeaponType` answers the default for such a character, and
	// writing that would turn "nobody chose" into "chose the Greataxe" on the
	// first save -- a decision the player never made, recorded permanently, on
	// every character an automation test has ever stood up.
	TestTrue(TEXT("the record was gathered"),
			 FCataclysmSaveGather::CharacterFrom(*Character, *Record));
	TestTrue(TEXT("and the weapon type field is still empty"),
			 Record->StartingWeaponType.IsNone());
	TestTrue(TEXT("and the damage type field with it"),
			 Record->StartingDamageType.IsNone());

	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	if (!TestNotNull(TEXT("the character has a player state"), State))
	{
		return false;
	}

	FString Reason;
	if (!TestTrue(TEXT("a choice is taken"),
				  State->ChooseAtCreation(Skills, Bases, FName(TEXT("Staff")),
										  FName(TEXT("Death")), Reason)))
	{
		AddError(Reason);
		return false;
	}

	TestTrue(TEXT("the record was gathered again"),
			 FCataclysmSaveGather::CharacterFrom(*Character, *Record));
	TestEqual(TEXT("and now carries the chosen weapon type"),
			  Record->StartingWeaponType, FName(TEXT("Staff")));
	TestEqual(TEXT("and the chosen damage type"), Record->StartingDamageType,
			  FName(TEXT("Death")));

	return true;
}

/**
 * A character saved with a pair the creator no longer offers loads with that pair, its weapon still in hand and still
 * carrying the damage type. The coordinating session's ruling of 2026-12-21: "a saved character must still load". Until
 * that day the creator let a player choose such a pair, so characters hold one.
 *
 * ON THE REAL TABLES, with the first pair of theirs that has no skill written, because that is what such a save holds.
 * When every pair has skills written there is nothing to check, and the test says so. Prints "CREATION OLD PAIR LOADED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationOldPairStillLoadsTest,
	"Cataclysm.Creation.ACharacterSavedWithAPairNoLongerOfferedStillLoadsWithIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationOldPairStillLoadsTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
	if (!TestNotNull(TEXT("set-up: the weapon skill table loads"), Skills)
		|| !TestNotNull(TEXT("set-up: the item base table loads"), Bases))
	{
		return false;
	}

	FCataclysmCreationChoice Old;
	for (const FName& Weapon : UCataclysmCharacterCreation::StartingWeaponTypes(Bases))
	{
		for (const FName& Type : UCataclysmCharacterCreation::DamageTypesFor(Skills, Weapon))
		{
			if (!Old.IsComplete() && UCataclysmCharacterCreation::DesignedSkillCount(Skills, Weapon, Type) == 0)
			{
				Old.WeaponType = Weapon;
				Old.DamageType = Type;
			}
		}
	}
	if (!Old.IsComplete())
	{
		AddInfo(TEXT("CREATION OLD PAIR LOADED: every pair has a skill written, so no save can hold a pair the creator "
					 "does not offer. Nothing to check."));
		return true;
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Saved = SpawnPossessedPlayer(World);
	ACataclysmPlayerCharacter* Loaded = SpawnPossessedPlayer(World, FVector(2000.0f, 0.0f, 0.0f));
	ACataclysmPlayerState* SavedState = Saved ? Saved->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	ACataclysmPlayerState* LoadedState = Loaded ? Loaded->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("set-up: the character to save has a player state"), SavedState)
		|| !TestNotNull(TEXT("set-up: so does the character to load into"), LoadedState))
	{
		return false;
	}

	// AS THE NEW CHARACTER SCREEN'S CHARACTER IS MADE (`ACataclysmGameMode::MakeThePendingCharacter`): the pair put on the
	// player state unjudged, then the weapon put in hand.
	SavedState->SetCreationChoice(Old.WeaponType, Old.DamageType);
	Saved->ApplyCreationChoice();
	UCataclysmCharacterSave* Record = NewObject<UCataclysmCharacterSave>();
	int32 SkillsRefused = 0;
	FString Why;
	if (!TestTrue(TEXT("set-up: the character is gathered"), FCataclysmSaveGather::CharacterFrom(*Saved, *Record))
		|| !TestFalse(TEXT("CONTROL: the second character holds another pair before the load"),
					  LoadedState->GetCreationChoice() == Old)
		|| !TestTrue(TEXT("**THE RECORD LOADS**"),
					 FCataclysmSaveApply::CharacterInto(*Record, *Loaded, SkillsRefused, Why)))
	{
		AddInfo(FString::Printf(TEXT("CREATION OLD PAIR LOADED: stopped before the end; the load said '%s'"), *Why));
		return false;
	}

	const FCataclysmItem* Held = Loaded->GetEquipment()->EquippedAt(ECataclysmGearSlot::Weapon1);
	AddInfo(FString::Printf(
		TEXT("CREATION OLD PAIR LOADED: %s and %s, refused at creation with '%s'; loaded %s and %s, holding %s carrying %s"),
		*Old.WeaponType.ToString(), *Old.DamageType.ToString(),
		*UCataclysmCharacterCreation::RefusalFor(Skills, Bases, Old), *LoadedState->GetChosenWeaponType().ToString(),
		*LoadedState->GetChosenDamageType().ToString(), *Loaded->GetEquipment()->EquippedWeaponType(),
		Held ? *FString::JoinBy(Held->DamageTypes, TEXT(" "), [](const FName& Name) { return Name.ToString(); })
			 : TEXT("nothing")));

	TestFalse(TEXT("CONTROL: the creator refuses this pair"), UCataclysmCharacterCreation::IsLegalChoice(Skills, Bases, Old));
	TestTrue(TEXT("**THE LOADED CHARACTER HOLDS THE PAIR IT WAS SAVED WITH**"), LoadedState->GetCreationChoice() == Old);
	TestEqual(TEXT("its weapon is in hand"), Loaded->GetEquipment()->EquippedWeaponType(), Old.WeaponType.ToString());
	TestTrue(TEXT("and carries the damage type"), Held && Held->DamageTypes.Contains(Old.DamageType));
	return true;
}

// ---------------------------------------------------------------------------
// The one real entry point: a possessed character actually changing
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationReachesARealCharacterTest,
	"Cataclysm.Creation.TheChoiceReachesARealCharacterAndChangesWhatItHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationReachesARealCharacterTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}

	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmInventoryComponent* Inventory = Character->GetInventory();
	UCataclysmWeaponSlotsComponent* Slots =
		Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	ACataclysmPlayerState* State =
		Character->GetPlayerState<ACataclysmPlayerState>();
	if (!Equipment || !Inventory || !Slots || !State)
	{
		AddError(TEXT("The spawned character is missing one of its components."));
		return false;
	}

	// WHERE IT STARTS. A character wears a real Greataxe since issue #840, and
	// nothing has chosen anything.
	TestEqual(TEXT("it starts holding a Greataxe"),
			  Equipment->EquippedWeaponType(), FString(TEXT("Greataxe")));
	TestFalse(TEXT("applying a choice nobody made does nothing"),
			  Character->ApplyCreationChoice());
	TestEqual(TEXT("so it is still holding the Greataxe"),
			  Equipment->EquippedWeaponType(), FString(TEXT("Greataxe")));

	const int32 FreeBefore = Inventory->NumFreeSlots();

	// THE REAL TABLES HERE, not built ones, because this is the end-to-end
	// path and the item it wears has to be a row the game actually has.
	FString Reason;
	if (!TestTrue(TEXT("a Staff carrying Demonic is a legal choice"),
				  State->ChooseAtCreation(
					  UCataclysmWeaponSkills::LoadGeneratedTable(),
					  UCataclysmItemModifiers::LoadBaseTable(),
					  FName(TEXT("Staff")), FName(TEXT("Demonic")), Reason)))
	{
		AddError(Reason);
		return false;
	}

	if (!TestTrue(TEXT("the choice is applied to the character"),
				  Character->ApplyCreationChoice()))
	{
		return false;
	}

	// WHAT THE PLAYER WOULD SEE. A different weapon in hand, drawn by the gear
	// panel and listed by `Cataclysm.ShowEquipment`.
	TestEqual(TEXT("the character is now holding a Staff"),
			  Equipment->EquippedWeaponType(), FString(TEXT("Staff")));

	// AND THE SIX SKILLS FOLLOW THE DAMAGE TYPE, not only the weapon.
	TestEqual(TEXT("the weapon slots component carries the chosen damage type"),
			  Slots->GetDamageType(), FString(TEXT("Demonic")));

	// THE STARTING GREATAXE DID NOT GO INTO THE BAG. It was the weapon made at
	// creation (`bMadeAtCreation`), put on at `BeginPlay` before anybody chose,
	// and a choice replaces it. Until the project owner's report of 2026-12-03
	// ("every character I start gets a greataxe still") this asserted the axe
	// went into the bag; a weapon not made at creation still does, which
	// `AWeaponTheCharacterDidNotGetAtCreationStillGoesIntoTheBag` holds.
	TestEqual(TEXT("no carried slot was used: the starting axe is not kept"),
			  Inventory->NumFreeSlots(), FreeBefore);

	bool bFoundTheAxe = false;
	for (const FCataclysmCarriedSlot& Slot : Inventory->GetSlots())
	{
		if (Slot.Item.Base == FName(TEXT("Weapon_Greataxe")))
		{
			bFoundTheAxe = true;
			break;
		}
	}
	TestFalse(TEXT("and no Greataxe is in the bag"), bFoundTheAxe);

	// APPLYING THE SAME CHOICE AGAIN CHANGES NOTHING. Possession runs more than
	// once on a listen server and the confirm button can be pressed twice, so
	// this must not fill the bag with staves.
	TestTrue(TEXT("applying it a second time succeeds"),
			 Character->ApplyCreationChoice());
	TestEqual(TEXT("and put no second Staff anywhere"),
			  Inventory->NumFreeSlots(), FreeBefore);
	TestEqual(TEXT("and the character still holds one Staff"),
			  Equipment->EquippedWeaponType(), FString(TEXT("Staff")));

	return true;
}

/**
 * A WEAPON THE CHARACTER DID NOT GET AT CREATION STILL GOES INTO THE BAG. The control for the change made after the
 * project owner's report of 2026-12-03: a creation drops only a weapon made at creation (`bMadeAtCreation`), and every
 * other weapon that comes off is kept, which is the rule `UCataclysmWearing` keeps. A plain Sword is worn in place of
 * the starting Greataxe, then a Staff is chosen.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationKeepsAFoundWeaponTest,
	"Cataclysm.Creation.AWeaponTheCharacterDidNotGetAtCreationStillGoesIntoTheBag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationKeepsAFoundWeaponTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Character = SpawnPossessedPlayer(World);
	if (!TestNotNull(TEXT("a possessed player character"), Character))
	{
		return false;
	}
	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmInventoryComponent* Inventory = Character->GetInventory();
	ACataclysmPlayerState* State = Character->GetPlayerState<ACataclysmPlayerState>();
	if (!Equipment || !Inventory || !State)
	{
		AddError(TEXT("The spawned character is missing one of its components."));
		return false;
	}

	// A SWORD THE CHARACTER FOUND, worn in place of the starting Greataxe, which is set aside and not bagged so the bag
	// holds nothing before the choice.
	FCataclysmItem Found;
	Found.Base = FName(TEXT("Weapon_Sword"));
	Found.DamageTypes = {FName(TEXT("Demonic"))};
	FCataclysmItem CameOff;
	FCataclysmItem AlsoCameOff;
	ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
	Equipment->Equip(Found, CameOff, AlsoCameOff, WentTo);
	if (!TestEqual(TEXT("set-up: the found Sword is worn"), Equipment->EquippedWeaponType(), FString(TEXT("Sword")))
		|| !TestFalse(TEXT("set-up: the Sword was not made at creation"), Found.bMadeAtCreation))
	{
		return false;
	}
	const int32 FreeBefore = Inventory->NumFreeSlots();

	FString Reason;
	if (!TestTrue(TEXT("a Staff carrying Demonic is a legal choice"),
				  State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(),
										  UCataclysmItemModifiers::LoadBaseTable(),
										  FName(TEXT("Staff")), FName(TEXT("Demonic")), Reason)))
	{
		AddError(Reason);
		return false;
	}
	if (!TestTrue(TEXT("the choice is applied"), Character->ApplyCreationChoice()))
	{
		return false;
	}

	TestEqual(TEXT("the character now holds the Staff"), Equipment->EquippedWeaponType(), FString(TEXT("Staff")));
	TestEqual(TEXT("one carried slot was used by the Sword that came off"), Inventory->NumFreeSlots(), FreeBefore - 1);
	int32 Swords = 0;
	for (const FCataclysmCarriedSlot& Slot : Inventory->GetSlots())
	{
		Swords += Slot.Item.Base == FName(TEXT("Weapon_Sword")) ? 1 : 0;
	}
	TestEqual(TEXT("and the found Sword is the item in it"), Swords, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreationSurvivesPossessionTest,
	"Cataclysm.Creation.ACharacterComingBackGetsItsChoiceWithoutAnybodyAskingAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreationSurvivesPossessionTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THE CHOICE IS ON THE PLAYER STATE BEFORE THE PAWN EXISTS, which is the
	// situation this test is about. A character that dies respawns at the
	// capital as a new pawn, and a character loaded from a save is a new pawn
	// too; in both the player state is what carried the choice across, and
	// possession is where it has to reach the new body.
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	if (!State || !Controller)
	{
		return false;
	}

	State->SetCreationChoice(FName(TEXT("Staff")), FName(TEXT("Demonic")));
	Controller->SetPlayerState(State);

	ACataclysmPlayerCharacter* Character =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector,
													 FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("a player character was spawned"), Character))
	{
		return false;
	}

	// NOTHING IS CALLED BY HAND AFTER THIS LINE. That is the whole point: this
	// is the one real entry point on the path a player actually walks, and a
	// test that called `ApplyCreationChoice` itself would pass even if
	// `PossessedBy` had stopped calling it. The 2026-08-24 handoff records the
	// Enemy Score award being fully covered and completely uncalled for exactly
	// this reason.
	Controller->Possess(Character);

	UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
	UCataclysmWeaponSlotsComponent* Slots =
		Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	if (!Equipment || !Slots)
	{
		AddError(TEXT("The spawned character is missing a component."));
		return false;
	}

	TestEqual(TEXT("possession alone put the chosen weapon in its hands"),
			  Equipment->EquippedWeaponType(), FString(TEXT("Staff")));
	TestEqual(TEXT("and gave it the chosen damage type"), Slots->GetDamageType(),
			  FString(TEXT("Demonic")));

	return true;
}

/**
 * A new character's name follows the rules ruled 2026-11-01, a judgement: trimmed at both ends; 2 to 16 characters;
 * letters of any alphabet, Ö, Ł and Cyrillic among them; single spaces, apostrophes and hyphens only between two letters.
 * A refusal names the rule that failed. Duplicates are not checked: the design lets two characters share a name. Issue
 * #753, select-screen step 4a. Prints "NAME RULES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNewCharacterNameTest,
	"Cataclysm.Creation.ANewCharactersNameFollowsTheRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNewCharacterNameTest::RunTest(const FString&)
{
	using FScreen = UCataclysmNewCharacterWidget;
	FString Report;
	auto Check = [this, &Report](const TCHAR* What, const FString& Typed, bool bAllowed, const TCHAR* WhyHolds,
								 const FString& Becomes = FString())
	{
		FString Name;
		FString Why;
		const bool bResult = FScreen::NameIsAllowed(Typed, Name, Why);
		Report += FString::Printf(TEXT("['%s' %s%s] "), *Typed, bResult ? TEXT("allowed as '") : TEXT("refused: "),
								  bResult ? *(Name + TEXT("'")) : *Why);
		TestEqual(What, bResult, bAllowed);
		if (bAllowed && !Becomes.IsEmpty())
		{
			TestEqual(FString::Printf(TEXT("%s, trimmed"), What), Name, Becomes);
		}
		if (!bAllowed && WhyHolds)
		{
			TestTrue(FString::Printf(TEXT("%s, and the refusal says '%s'"), What, WhyHolds), Why.Contains(WhyHolds));
		}
	};

	Check(TEXT("a plain name is allowed"), TEXT("Vesper"), true, nullptr);
	Check(TEXT("letters of other alphabets are allowed"), TEXT("Öda Łuk"), true, nullptr);
	Check(TEXT("Cyrillic letters are allowed"), TEXT("Жанна"), true, nullptr);
	Check(TEXT("an apostrophe between letters is allowed"), TEXT("O'Rourke"), true, nullptr);
	Check(TEXT("a hyphen between letters is allowed"), TEXT("Anne-Marie"), true, nullptr);
	Check(TEXT("the spaces at either end are trimmed"), TEXT("  Ash  "), true, nullptr, TEXT("Ash"));
	Check(TEXT("2 letters are allowed"), TEXT("Ab"), true, nullptr);
	Check(TEXT("16 letters are allowed"), TEXT("Abcdefghijklmnop"), true, nullptr);
	Check(TEXT("1 letter is refused"), TEXT("A"), false, TEXT("at least"));
	Check(TEXT("17 letters are refused"), TEXT("Abcdefghijklmnopq"), false, TEXT("at most"));
	Check(TEXT("a digit is refused"), TEXT("Ash2"), false, TEXT("letters"));
	Check(TEXT("an underscore is refused"), TEXT("Ash_Vale"), false, TEXT("letters"));
	Check(TEXT("a hyphen at the start is refused"), TEXT("-Ash"), false, TEXT("between two letters"));
	Check(TEXT("two spaces together are refused"), TEXT("Ash  Vale"), false, TEXT("between two letters"));
	Check(TEXT("an empty name is refused"), TEXT("   "), false, TEXT("at least"));
	AddInfo(FString::Printf(TEXT("NAME RULES: %s"), *Report));
	return true;
}

/**
 * The new-character screen hands its character to the game instance at Confirm -- the name, trimmed; the lethality and
 * the Solo Self-Found flag; offline; the weapon type and damage type -- and asks for the capital (the sandbox until
 * issue #2733 slice 2). It refuses a name the
 * rules refuse, and refuses Online with the reason, ruled 2026-11-01. Issue #753, select-screen step 4a. Prints "NEW
 * CHARACTER HANDED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNewCharacterHandOverTest,
	"Cataclysm.Creation.TheNewCharacterScreenHandsTheCharacterOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNewCharacterHandOverTest::RunTest(const FString&)
{
	using namespace CataclysmCreationTest;

	UDataTable* Skills = MakeWeaponSkillTable(*this);
	UDataTable* Bases = MakeItemBaseTable(*this);
	if (!Skills || !Bases)
	{
		return false;
	}
	UCataclysmNewCharacterWidget* Screen = NewObject<UCataclysmNewCharacterWidget>();
	Screen->SetTables(Skills, Bases);
	UCataclysmGameInstance* Instance = NewObject<UCataclysmGameInstance>();

	TestTrue(TEXT("set-up: a Sword can be chosen"), Screen->ChooseWeaponType(FName(TEXT("Sword"))));
	TestTrue(TEXT("set-up: and War"), Screen->ChooseDamageType(FName(TEXT("War"))));
	Screen->SetName(TEXT("A"));
	const bool bBadName = Screen->ConfirmInto(Instance);
	const FString BadNameWhy = Screen->CreationRefusalText();
	const bool bPendingAfterBadName = Instance->PendingCreation.bPending;

	Screen->SetName(TEXT("  Vesper Ash "));
	Screen->ChooseLethality(ECataclysmLethality::Hardcore);
	Screen->SetSoloSelfFound(true);
	const bool bOnline = Screen->ChoosePopulation(ECataclysmPopulation::Online);
	const FString OnlineWhy = Screen->CreationRefusalText();
	// THE LOOK, chosen as the panel at the right chooses it, 2026-12-30.
	TestTrue(TEXT("set-up: a woman"), Screen->LookChoices()->Choose(ECataclysmLookGroup::Sex, FName(TEXT("Woman"))));
	TestTrue(TEXT("set-up: with long hair"), Screen->LookChoices()->Choose(ECataclysmLookGroup::Hair, FName(TEXT("L_Straight"))));
	Screen->LookChoices()->SetHeightCm(166);
	const bool bConfirmed = Screen->ConfirmInto(Instance);
	const FCataclysmPendingCreation& Handed = Instance->PendingCreation;

	AddInfo(FString::Printf(TEXT("NEW CHARACTER HANDED: a bad name %s (%s); Online %s (%s); Confirm %s: pending %s, '%s', "
								 "lethality %d, %s, population %d, %s and %s; asked for %s"),
							bBadName ? TEXT("CONFIRMED") : TEXT("refused"), *BadNameWhy, bOnline ? TEXT("CHOSEN") : TEXT("refused"),
							*OnlineWhy, bConfirmed ? TEXT("went") : TEXT("REFUSED"), Handed.bPending ? TEXT("yes") : TEXT("NO"),
							*Handed.Name, static_cast<int32>(Handed.Partition.Lethality),
							Handed.Partition.bSoloSelfFound ? TEXT("Solo Self-Found") : TEXT("shared"),
							static_cast<int32>(Handed.Partition.Population), *Handed.WeaponType.ToString(),
							*Handed.DamageType.ToString(), *Screen->LevelRequested()));

	TestFalse(TEXT("a name the rules refuse cannot be confirmed"), bBadName);
	TestFalse(TEXT("and says why"), BadNameWhy.IsEmpty());
	TestFalse(TEXT("and hands nothing over"), bPendingAfterBadName);
	TestFalse(TEXT("Online cannot be chosen"), bOnline);
	TestEqual(TEXT("and says why"), OnlineWhy, FString(UCataclysmNewCharacterWidget::OnlineIsNotBuilt));
	TestTrue(TEXT("Confirm goes"), bConfirmed);
	TestTrue(TEXT("the new character is handed over"), Handed.bPending);
	TestEqual(TEXT("its name, trimmed"), Handed.Name, FString(TEXT("Vesper Ash")));
	TestEqual(TEXT("its lethality"), static_cast<int32>(Handed.Partition.Lethality),
			  static_cast<int32>(ECataclysmLethality::Hardcore));
	TestTrue(TEXT("its Solo Self-Found flag"), Handed.Partition.bSoloSelfFound);
	TestEqual(TEXT("offline"), static_cast<int32>(Handed.Partition.Population), static_cast<int32>(ECataclysmPopulation::Offline));
	TestTrue(TEXT("its look, the one chosen"), Handed.Look == Screen->LookChoices()->GetLook());
	TestTrue(TEXT("a woman of 166 cm with long hair"), Handed.Look.IsWoman() && Handed.Look.HeightCm == 166
				 && Handed.Look.Hair == FName(TEXT("L_Straight")));
	TestEqual(TEXT("its weapon type"), Handed.WeaponType, FName(TEXT("Sword")));
	TestEqual(TEXT("its damage type"), Handed.DamageType, FName(TEXT("War")));
	// THE CAPITAL SINCE ISSUE #2733 SLICE 2, the sandbox until then: "Character select's Start and Continue go there"
	// (the project owner, 2026-11-17).
	TestEqual(TEXT("and the capital is asked for"), Screen->LevelRequested(), FString(UCataclysmCharacterSelectWidget::CapitalMap));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
