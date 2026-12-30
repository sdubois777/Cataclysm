// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmConsumptionDoubleCharacter.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerBuild.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Dom/JsonObject.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmDungeonModifierTable.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWearing.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Player/CataclysmPowerScore.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveRecords.h"
#include "Save/CataclysmSaveStorage.h"
#include "Save/CataclysmSaveWriter.h"
#include "Tests/CataclysmSaveFixtures.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * Tests for the corrupted double's build, slice 2a of issue #2688.
 *
 * The double wears a player's build (`FCataclysmPlayerBuild`) through the same gatherer a player's refresh uses
 * (`UCataclysmEquipmentComponent::RefreshAttributesAs`): the player's own numbers, with no tier rescale, re-roll or
 * multiplier (R3, R4, ruled 2026-11-02); none of its gear drops (O2, the owner's decision of 2026-11-02); and its brain
 * skips a held skill with no shape (no War work). The first three tests spawn it themselves.
 *
 * SLICES 2B AND 2C, BELOW THEM: the capture at the crossing and its save, the arrival on the next floor entered, the
 * hunt across floors and across a save, and what the double's death does. See the comment above their namespace.
 *
 * NO TEST HERE SETS A TIER. A world built by a test has no game mode, so the tier is 1.
 */
namespace CataclysmConsumptionDoubleTest
{
	/** A world with a possessed player character and its state. */
	struct FDoubleTestScene
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;

		bool IsUsable() const { return World && State && Character && Character->GetEquipment(); }
	};

	FDoubleTestScene MakeDoubleTestScene()
	{
		FDoubleTestScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
		}
		return Out;
	}

	FCataclysmRolledAffix RolledAffix(const TCHAR* Affix, int32 Tier, float Roll)
	{
		FCataclysmRolledAffix Rolled;
		Rolled.Affix = FName(Affix);
		Rolled.Tier = Tier;
		Rolled.Roll = Roll;
		return Rolled;
	}

	/** A Greataxe carrying `DamageTypes`, at gear level 3, with one rolled damage affix. */
	FCataclysmItem DoubleTestGreataxe(const TArray<FName>& DamageTypes)
	{
		FCataclysmItem Axe;
		Axe.Base = FName(TEXT("Weapon_Greataxe"));
		Axe.GearLevel = 3;
		Axe.DamageTypes = DamageTypes;
		Axe.Affixes = {RolledAffix(TEXT("Stat_Flat_damage"), 2, 0.55f)};
		return Axe;
	}

	ACataclysmConsumptionDoubleCharacter* SpawnDouble(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmConsumptionDoubleCharacter* Double = World->SpawnActor<ACataclysmConsumptionDoubleCharacter>(
			ACataclysmConsumptionDoubleCharacter::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (Double)
		{
			Double->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		}
		return Double;
	}

	float DoubleTestRead(const AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Abilities && Abilities->HasAttributeSetForAttribute(Attribute)
			? Abilities->GetNumericAttribute(Attribute) : -1.0f;
	}

	/** The authored Demonic Stalker entry, or an empty one. */
	FCataclysmStalkerEntry DoubleTestDemonicEntry()
	{
		for (const FCataclysmStalkerEntry& Entry : ACataclysmCorruptedStalkerCharacter::Entries())
		{
			if (Entry.DamageType == FName(TEXT("Demonic")))
			{
				return Entry;
			}
		}
		return FCataclysmStalkerEntry();
	}

	/** A Ravager's build at level 20 with Demonic chosen at creation, wearing only `Worn`. Built by hand, not captured. */
	FCataclysmPlayerBuild HandMadeBuild(const TArray<FCataclysmWornItem>& Worn, const TArray<FCataclysmSkillChoice>& Choices)
	{
		FCataclysmPlayerBuild Build;
		Build.Worn = Worn;
		Build.Level = 20;
		Build.ClassName = TEXT("Ravager");
		Build.CreationDamageType = FName(TEXT("Demonic"));
		Build.SkillAssignment = Choices;
		return Build;
	}

	FCataclysmWornItem WornIn(ECataclysmGearSlot Slot, const FCataclysmItem& Item)
	{
		FCataclysmWornItem Worn;
		Worn.Slot = Slot;
		Worn.Item = Item;
		return Worn;
	}

	int32 DropsOnTheFloor(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	}
}

// THE PLAYER'S OWN NUMBERS, NOT THE STALKER'S: a double built from a live player at tier 1 has the player's maximum
// health, mana, armour and attack damage, walks at the player's speed (the owner's ruling of 2026-12-21), and its worn items
// carry the player's rolls exactly (R3, R4).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleOwnNumbersTest,
	"Cataclysm.ConsumptionDouble.TheDoubleHoldsThePlayersOwnNumbersNotTheStalkers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleOwnNumbersTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmConsumptionDoubleTest;
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	FDoubleTestScene Scene = MakeDoubleTestScene();
	if (!TestTrue(TEXT("set-up: a possessed player with its state"), Scene.IsUsable()))
	{
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// THE PLAYER: level 37, attribute points spent, thirteen passive points in the Ravager's tree, and three items
	// with known rolls. The starting Greataxe comes off first.
	UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();
	Equipment->UnequipEverything();
	if (!TestEqual(TEXT("set-up: nothing worn after taking everything off"), Equipment->NumEquipped(), 0))
	{
		return false;
	}
	Scene.State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Demonic")));
	Scene.State->SetLevelAndExperience(37, 0);
	FCataclysmAttributePoints Points;
	Points.Constitution = 10;
	Points.Ferocity = 6;
	Scene.State->RestoreSpentAttributePoints(Points);
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Ravager_basic_spine_000")), 1);
	Allocation.Add(FName(TEXT("Ravager_basic_spine_001")), 12);
	Scene.State->SetPassiveAllocation(Allocation, TArray<FName>());

	FCataclysmItem Helm;
	Helm.Base = FName(TEXT("Head_Helm"));
	Helm.GearLevel = 2;
	Helm.Affixes = {RolledAffix(TEXT("Stat_Flat_maximum_health"), 2, 0.37f),
					RolledAffix(TEXT("Stat_Increased_armor"), 3, 0.81f)};
	FCataclysmItem Ring;
	Ring.Base = FName(TEXT("Ring_Band"));
	Ring.Affixes = {RolledAffix(TEXT("Stat_Flat_maximum_health"), 1, 0.12f)};
	for (const FCataclysmItem& Item : {DoubleTestGreataxe({FName(TEXT("Demonic"))}), Helm, Ring})
	{
		FCataclysmItem First;
		FCataclysmItem Second;
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		Equipment->Equip(Item, First, Second, Went);
	}
	UAbilitySystemComponent* PlayerAbilities = Scene.Character->GetAbilitySystemComponent();
	if (!TestNotNull(TEXT("set-up: the player has an ability system"), PlayerAbilities))
	{
		return false;
	}
	Equipment->RefreshAttributes(PlayerAbilities);

	const FCataclysmPlayerBuild Build = FCataclysmPlayerBuild::Of(*Scene.Character);
	TestEqual(TEXT("set-up: the build is at the player's level"), Build.Level, 37);
	TestEqual(TEXT("set-up: and wears the three items"), Build.Worn.Num(), 3);
	TestEqual(TEXT("set-up: and holds the thirteen passive points"), Build.PassiveAllocation.Total(), 13);
	TestEqual(TEXT("set-up: and the attribute points"), Build.SpentAttributePoints.Total(), 16);

	// CONTROLS: what the Stalker would have done differs from the player's own. Its level is the tier's reference
	// character's, and its health carries the tier's multiplier.
	TestNotEqual(TEXT("CONTROL: tier 1's reference level is not the player's"),
				 UCataclysmPowerScore::ReferenceCharacter(1).Level, 37);
	// 0.23 SINCE THE STALKER'S RE-FIT OF 2026-11-25 (issues #2883 and #2884, window ar-w1); 0.49 before it.
	TestEqual(TEXT("CONTROL: a tier-1 Corrupted Stalker carries the 0.23 health multiplier"),
			  UCataclysmDungeonModifierEffects::CorruptedStalkerHealthMultiplier(1), 0.23f, 0.0001f);

	ACataclysmConsumptionDoubleCharacter* Double = SpawnDouble(Scene.World, FVector(1000.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a double was spawned"), Double)
		|| !TestTrue(TEXT("set-up: it wears the player's build"), Double->WearThePlayersBuild(Build)))
	{
		return false;
	}
	TestTrue(TEXT("it holds a player's build"), Double->bHoldsAPlayerBuild);

	const float PlayerHealth = DoubleTestRead(Scene.Character, Vital::GetMaxHealthAttribute());
	TestTrue(FString::Printf(TEXT("set-up: the player has a maximum health: %.2f"), PlayerHealth), PlayerHealth > 0.0f);
	TestEqual(TEXT("the double's maximum health is the player's"),
			  DoubleTestRead(Double, Vital::GetMaxHealthAttribute()), PlayerHealth, 0.01f);
	TestEqual(TEXT("the double's maximum mana is the player's"),
			  DoubleTestRead(Double, Vital::GetMaxManaAttribute()),
			  DoubleTestRead(Scene.Character, Vital::GetMaxManaAttribute()), 0.01f);
	TestEqual(TEXT("the double's armour is the player's"), DoubleTestRead(Double, Combat::GetArmorAttribute()),
			  DoubleTestRead(Scene.Character, Combat::GetArmorAttribute()), 0.01f);
	const float PlayerDamage = DoubleTestRead(Scene.Character, Combat::GetAttackDamageAttribute());
	TestTrue(FString::Printf(TEXT("set-up: the player has an attack damage: %.2f"), PlayerDamage), PlayerDamage > 0.0f);
	TestEqual(TEXT("the double's attack damage is the player's"),
			  DoubleTestRead(Double, Combat::GetAttackDamageAttribute()), PlayerDamage, 0.01f);

	// AND IT WALKS AT THE PLAYER'S SPEED, by its own frame and not by a call: the Ravager's 4.6 metres a second here, since
	// nothing this player wears or has spent points on changes it.
	Scene.Character->RefreshMovementSpeed();
	Double->Tick(1.0f / 30.0f);
	const float PlayerWalk = Scene.Character->GetCharacterMovement()->MaxWalkSpeed;
	TestEqual(TEXT("set-up: the player walks at the Ravager's 4.6 metres a second"), PlayerWalk, 460.0f, 0.1f);
	TestEqual(TEXT("**the double walks at the player's speed**"), Double->GetCharacterMovement()->MaxWalkSpeed, PlayerWalk,
			  0.1f);
	TestEqual(TEXT("it starts at full health"), DoubleTestRead(Double, Vital::GetHealthAttribute()),
			  DoubleTestRead(Double, Vital::GetMaxHealthAttribute()), 0.01f);
	TestEqual(TEXT("and with the Stalker's starting Fervour"),
			  DoubleTestRead(Double, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()),
			  UCataclysmDungeonModifierEffects::CorruptedStalkerStartingFervour, 0.01f);

	// NO RE-ROLL: every worn piece is the player's item, its rolls, tiers and gear level as they were.
	const TArray<FCataclysmItem>& Pieces = Double->WornPieces();
	if (!TestEqual(TEXT("it wears as many pieces as the player"), Pieces.Num(), Build.Worn.Num()))
	{
		return false;
	}
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		const FCataclysmItem* Players = Equipment->EquippedAt(Build.Worn[Index].Slot);
		if (!TestNotNull(FString::Printf(TEXT("piece %d: the player wears one in its slot"), Index), Players))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("piece %d: the same base"), Index), Pieces[Index].Base, Players->Base);
		TestEqual(FString::Printf(TEXT("piece %d: the same gear level"), Index), Pieces[Index].GearLevel,
				  Players->GearLevel);
		if (!TestEqual(FString::Printf(TEXT("piece %d: as many affixes"), Index), Pieces[Index].Affixes.Num(),
					   Players->Affixes.Num()))
		{
			continue;
		}
		for (int32 Each = 0; Each < Pieces[Index].Affixes.Num(); ++Each)
		{
			TestEqual(FString::Printf(TEXT("piece %d affix %d: the player's tier"), Index, Each),
					  Pieces[Index].Affixes[Each].Tier, Players->Affixes[Each].Tier);
			TestEqual(FString::Printf(TEXT("piece %d affix %d: the player's roll"), Index, Each),
					  Pieces[Index].Affixes[Each].Roll, Players->Affixes[Each].Roll);
		}
	}
	return true;
}

// O2: NONE OF ITS GEAR DROPS, AND IT PAYS AS A BOSS. With one stream, the Stalker wearing eighteen pieces drops at
// least one; the double wearing the same eighteen drops none.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleDropsTest,
	"Cataclysm.ConsumptionDouble.ItDropsNoGearAndPaysABossRung",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleDropsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmConsumptionDoubleTest;
	constexpr int32 Seed = 11;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmStalkerEntry Entry = DoubleTestDemonicEntry();
	if (!TestTrue(TEXT("set-up: the Demonic entry is authored"), Entry.IsAuthored()))
	{
		return false;
	}
	FRandomStream Rolls(Seed);
	const TArray<FCataclysmItem> Items = ACataclysmCorruptedStalkerCharacter::PiecesAt(Entry, 1, Rolls);
	TArray<FCataclysmWornItem> Worn;
	for (int32 Index = 0; Index < Items.Num() && Index < Entry.Pieces.Num(); ++Index)
	{
		Worn.Add(WornIn(Entry.Pieces[Index].Slot, Items[Index]));
	}
	FRandomStream Count(Seed);
	if (!TestTrue(TEXT("set-up: the stream drops at least one of eighteen pieces"),
				  ACataclysmCorruptedStalkerCharacter::WornPiecesThatDrop(Worn.Num(), Count).Num() >= 1))
	{
		return false;
	}

	ACataclysmConsumptionDoubleCharacter* Double = SpawnDouble(World, FVector(0.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a double was spawned"), Double)
		|| !TestTrue(TEXT("set-up: it wears the build"), Double->WearThePlayersBuild(HandMadeBuild(Worn, {}))))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it wears eighteen pieces"), Double->WornPieces().Num(), 18);

	// CONTROL: THE STALKER, ON THE SAME STREAM, DROPS WHAT IT WORE.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedStalkerCharacter* Stalker = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(
		ACataclysmCorruptedStalkerCharacter::StaticClass(), FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
	FRandomStream StalkerRolls(Seed);
	if (!TestNotNull(TEXT("set-up: a Stalker was spawned"), Stalker)
		|| !TestTrue(TEXT("set-up: it wears the Demonic entry"), Stalker->WearTheBuild(Entry, 1, StalkerRolls)))
	{
		return false;
	}
	const int32 BeforeStalker = DropsOnTheFloor(World);
	FRandomStream StalkerDrops(Seed);
	Stalker->DropWhatItWore(World, Stalker->GetActorLocation(), StalkerDrops, /*MagicFind=*/0.0f);
	TestTrue(TEXT("CONTROL: the Stalker drops at least one piece it wore"), DropsOnTheFloor(World) - BeforeStalker >= 1);

	const int32 BeforeDouble = DropsOnTheFloor(World);
	FRandomStream DoubleDrops(Seed);
	Double->DropWhatItWore(World, Double->GetActorLocation(), DoubleDrops, /*MagicFind=*/0.0f);
	TestEqual(TEXT("the double drops none of the gear it wore"), DropsOnTheFloor(World) - BeforeDouble, 0);

	// AND ITS DEATH PAYS THE BOSS RUNG'S EXPERIENCE AND MATERIALS, WITH NO RANDOM GEAR, as the Stalker's does.
	TestEqual(TEXT("it pays as a Boss"), Double->RarityStepItPaysAs(), ACataclysmEnemyCharacter::FirstBossRarityStep);
	TestEqual(TEXT("with none of the drop row's random gear"), Double->RandomGearDropsGiven(), 0);
	return true;
}

namespace CataclysmConsumptionDoubleTest
{
	/**
	 * A COPY OF THE LOADED WEAPON SKILL TABLE in which every named row whose key begins `RowPrefix` states no shape and
	 * no shape numbers, for a double (`UseWeaponSkillTableForTests`)
	 * to read: a skill with no shape made in the test, so the test does not depend on a live row staying unshaped.
	 * Null, with the reason reported, when the table does not load or no named row begins so. Issue #2928, the War
	 * weapon skills' window 1, 2026-11-28.
	 */
	UDataTable* DoubleTableWithNoShapeFor(FAutomationTestBase& Test, const TCHAR* RowPrefix)
	{
		const UDataTable* Loaded = UCataclysmWeaponSkills::LoadGeneratedTable();
		UDataTable* Copy = Loaded ? DuplicateObject<UDataTable>(Loaded, GetTransientPackage()) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a copy of the weapon skill table"), Copy))
		{
			return nullptr;
		}
		int32 Emptied = 0;
		for (const TPair<FName, uint8*>& Each : Copy->GetRowMap())
		{
			FCataclysmWeaponSkillRow* Row = reinterpret_cast<FCataclysmWeaponSkillRow*>(Each.Value);
			if (Row && !Row->SkillName.IsEmpty() && Each.Key.ToString().StartsWith(RowPrefix, ESearchCase::CaseSensitive))
			{
				Row->Shape.Reset();
				Row->ShapeParams.Reset();
				++Emptied;
			}
		}
		// THE CONTROL: the prefix names at least one named skill, so the copy is not the table as loaded.
		if (!Test.TestTrue(FString::Printf(TEXT("set-up: the copy empties the shape of %d named row(s) beginning %s"),
										   Emptied, RowPrefix),
						   Emptied > 0))
		{
			return nullptr;
		}
		return Copy;
	}
}

// NO WAR WORK: a held skill whose row has no shape is never offered by the double's brain. A Greataxe carrying Demonic
// and War, with War's Savage Leap chosen for the movement key: its row has no shape IN A COPY OF THE TABLE both doubles
// read (issue #2928, 2026-11-28).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleNoShapeTest,
	"Cataclysm.ConsumptionDouble.ItsBrainSkipsAHeldSkillWithNoShape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleNoShapeTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmConsumptionDoubleTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const int32 MovementIndex =
		ACataclysmCorruptedStalkerCharacter::ChoiceOrder().IndexOfByKey(ECataclysmAbilitySlot::Movement);
	if (!TestTrue(TEXT("set-up: the movement key is in the choice order"), MovementIndex != INDEX_NONE))
	{
		return false;
	}
	// A SKILL WITH NO SHAPE MADE IN THE TEST, since issue #2928 (the War weapon skills' window 1, 2026-11-28): a copy of
	// the loaded table in which War's Greataxe movement row, Savage Leap, states no shape, read by both doubles
	// (`UseWeaponSkillTableForTests`). Until then the test named a live War row as its shapeless example, and each War
	// slice that shaped one broke it (Savage Leap in WS1, then the Dagger's Vanishing Trap waiting on WS3). The copy's
	// row has no shape whatever the real table says, so no later slice can move it. Both doubles read the copy, so the
	// control's key holds Demonic's because a built skill takes a key before one that does nothing, as it did before.
	const FName WarMovementRow(TEXT("War_Greataxe_Movement"));
	UDataTable* Shapeless = DoubleTableWithNoShapeFor(*this, TEXT("War_Greataxe_Movement"));
	if (!Shapeless)
	{
		return false;
	}
	const TArray<FCataclysmWornItem> Worn = {
		WornIn(ECataclysmGearSlot::Weapon1, DoubleTestGreataxe({FName(TEXT("Demonic")), FName(TEXT("War"))}))};

	// CONTROL: WITH NO CHOICE, THE MOVEMENT KEY HOLDS DEMONIC'S INFERNAL PLUNGE, WHICH HAS A SHAPE, AND IS OFFERED.
	ACataclysmConsumptionDoubleCharacter* Plain = SpawnDouble(World, FVector(0.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a double was spawned"), Plain))
	{
		return false;
	}
	Plain->UseWeaponSkillTableForTests(Shapeless);
	if (!TestTrue(TEXT("set-up: it wears the build"), Plain->WearThePlayersBuild(HandMadeBuild(Worn, {}))))
	{
		return false;
	}
	const FCataclysmWeaponSkill* PlainMovement = Plain->SkillIn(ECataclysmAbilitySlot::Movement);
	if (!TestNotNull(TEXT("CONTROL: it holds a movement skill"), PlainMovement))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: Demonic's"), PlainMovement->RowName, FName(TEXT("Demonic_Greataxe_Movement")));
	const FCataclysmEnemyAbility PlainChoice = Plain->EnemyAbilities()[MovementIndex];
	TestTrue(FString::Printf(TEXT("CONTROL: it is offered: %.0f to %.0f cm"), PlainChoice.MinRangeCm,
							 PlainChoice.MaxRangeCm),
			 PlainChoice.MaxRangeCm >= PlainChoice.MinRangeCm);

	// WAR'S SAVAGE LEAP, SHAPELESS IN THE COPY, ON THE MOVEMENT KEY: held, with no shape, and never offered.
	FCataclysmSkillChoice Choice;
	Choice.Slot = ECataclysmAbilitySlot::Movement;
	Choice.SkillRow = WarMovementRow;
	ACataclysmConsumptionDoubleCharacter* Double = SpawnDouble(World, FVector(2000.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a second double was spawned"), Double))
	{
		return false;
	}
	Double->UseWeaponSkillTableForTests(Shapeless);
	if (!TestTrue(TEXT("set-up: it wears the build"), Double->WearThePlayersBuild(HandMadeBuild(Worn, {Choice}))))
	{
		return false;
	}
	const FCataclysmWeaponSkill* Held = Double->SkillIn(ECataclysmAbilitySlot::Movement);
	if (!TestNotNull(TEXT("set-up: it holds a movement skill"), Held))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the chosen War row"), Held->RowName, WarMovementRow);
	TestTrue(TEXT("set-up: whose row has no shape in the copy"), Held->Shape == ECataclysmSkillShape::None);
	const FCataclysmEnemyAbility Skipped = Double->EnemyAbilities()[MovementIndex];
	TestTrue(FString::Printf(TEXT("the skill with no shape is offered nowhere: %.0f to %.0f cm"), Skipped.MinRangeCm,
							 Skipped.MaxRangeCm),
			 Skipped.MaxRangeCm < Skipped.MinRangeCm);
	return true;
}

// ===========================================================================
// Slices 2b and 2c: the capture, the save, the arrival, the hunt and the kill.
// ===========================================================================

/**
 * WHAT THESE COVER: the build captured at the crossing and saved (O4); the character and run records' migrations; the
 * double arriving on the next floor entered and never on the floor of the crossing (R2), following thirty seconds into
 * the floor after with its health (J1), and coming on the next dungeon's first floor after leaving one (R2); a double
 * and a Corrupted Stalker each with its own hunt; killing the double clearing the worn residue, the mark and the
 * build (O1), and the player killed by it where no run can be lost keeping the mark; the double wearing the captured build and not the gear
 * worn when it arrives; and the hunt across a save and load.
 *
 * THE DUNGEON IS A GAME MODE BEGUN IN A TEST WORLD, as the Corrupted Stalker's tests make it, with a possessed player
 * and a game instance. Its `StartPlay` begins the save writer, so each test deletes the two slots it wrote.
 */
namespace CataclysmDoubleHuntTest
{
	using namespace CataclysmConsumptionDoubleTest;

	static constexpr int32 UserIndex = UCataclysmSaveWriter::UserIndex;

	/** A test world with a possessed player, its state, and (when asked) a dungeon game mode begun on floor 1. */
	struct FHuntScene
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmDungeonGameMode* Mode = nullptr;
		UCataclysmSaveWriter* Writer = nullptr;

		bool IsUsable() const
		{
			return World && State && Character && Character->GetInventory() && Character->GetEquipment()
				&& Character->GetAbilitySystemComponent();
		}
	};

	FHuntScene MakeHuntScene(bool bWithADungeon)
	{
		FHuntScene Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!Out.State || !Controller || !Out.Character)
		{
			return Out;
		}
		Controller->SetPlayerState(Out.State);
		Controller->Possess(Out.Character);
		Out.Writer = UCataclysmSaveWriter::In(Out.World);
		if (bWithADungeon)
		{
			Out.Mode = Out.World->SpawnActor<ACataclysmDungeonGameMode>();
			if (Out.Mode)
			{
				Out.Mode->StartPlay();
				Out.Mode->ImpRarityStep = 0;
				Out.Mode->DungeonModifiers = {};
			}
		}
		else if (Out.Writer)
		{
			Out.Writer->BeginRun(FGuid::NewGuid(), FGuid::NewGuid(), FName(TEXT("Sandbox")), 1);
		}
		return Out;
	}

	/** Waits for every write to a slot to finish, then deletes it; a test leaves no save behind. */
	void DeleteSlot(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
		{
			UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
		}
	}

	/** The character record in a slot, once every write to it has finished; null when there is none. */
	UCataclysmCharacterSave* ReadCharacterRecord(const FString& SlotName)
	{
		const double GiveUpAt = FPlatformTime::Seconds() + 20.0;
		while (FCataclysmSaveStorage::HasAWriteInFlight(SlotName) && FPlatformTime::Seconds() < GiveUpAt)
		{
			FPlatformProcess::Sleep(0.01f);
		}
		ECataclysmSaveLoadResult Result = ECataclysmSaveLoadResult::SlotIsEmpty;
		FString Message;
		return Cast<UCataclysmCharacterSave>(FCataclysmSaveStorage::ReadFromSlot(
			SlotName, UserIndex, UCataclysmCharacterSave::StaticClass(), GetTransientPackage(), Result, Message));
	}

	FCataclysmItem WithResidue(const TCHAR* Base, float Residue)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.Residue = Residue;
		return Item;
	}

	/**
	 * The crossing, as the player makes it: a helm of 2100 worn and boots of 2100 carried, the boots put on with a yes.
	 * Past tier 1's 4000 once both are on (the starting Greataxe carries under 950). True when the boots went on and
	 * the character is marked.
	 */
	bool CrossTheThreshold(FHuntScene& Scene)
	{
		FCataclysmItem First;
		FCataclysmItem Second;
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		Scene.Character->GetEquipment()->Equip(WithResidue(TEXT("Head_Helm"), 2100.0f), First, Second, Went);
		const FCataclysmItem Boots = WithResidue(TEXT("Boots_Sabatons"), 2100.0f);
		const int32 Slot = Scene.Character->GetInventory()->AddItem(Boots);
		const ECataclysmWearResult Yes = Scene.Character->WearPastTheThreshold(Slot, &Boots, Went);
		return Yes == ECataclysmWearResult::Worn && Scene.State->IsMarkedByConsumption();
	}

	void Beat(ACataclysmDungeonGameMode* Mode, int32 Times)
	{
		for (int32 Index = 0; Index < Times; ++Index)
		{
			Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
		}
	}

	int32 BeatsFor(float Seconds)
	{
		return FMath::CeilToInt(Seconds / ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/** Go to a floor and clear its own creatures, so nothing but the hunters stands. */
	bool EnterFloor(FAutomationTestBase& Test, ACataclysmDungeonGameMode* Mode, int32 Floor)
	{
		if (!Test.TestTrue(FString::Printf(TEXT("set-up: floor %d was reached"), Floor), Mode->GoToFloor(Floor)))
		{
			return false;
		}
		Mode->ClearFloorEnemies();
		return true;
	}

	int32 DoublesStanding(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmConsumptionDoubleCharacter> It(World); It; ++It)
		{
			Count += IsValid(*It) && !UCataclysmSkillEffects::IsDead(*It) ? 1 : 0;
		}
		return Count;
	}

	float HealthShareOf(const AActor* Actor)
	{
		return DoubleTestRead(Actor, UCataclysmVitalAttributeSet::GetHealthAttribute())
			/ FMath::Max(DoubleTestRead(Actor, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()), 1.0f);
	}

	void SetHealthShare(AActor* Actor, float Share)
	{
		if (UAbilitySystemComponent* Abilities = UCataclysmTargeting::AbilitySystemOf(Actor))
		{
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
				Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Share);
		}
	}

	/** The panel's line for the double, as the panel would draw it, or empty when the panel lists none. */
	FString DoublePanelLine(const ACataclysmDungeonGameMode& Mode)
	{
		using Layout = UCataclysmFloorModifierPanelLayout;
		const TArray<FCataclysmFloorModifierLine> Lines = Layout::LinesFor(
			Mode.RowsTheFloorPanelLists(), UCataclysmDungeonModifierTable::LoadDungeonModifierTable(),
			Mode.LiveCountsForTheFloor());
		for (const FCataclysmFloorModifierLine& Line : Lines)
		{
			if (Line.bIsTheConsumptionDouble)
			{
				return Layout::NameLineFor(Line);
			}
		}
		return FString();
	}
}

// ---------------------------------------------------------------------------
// The capture, and the character record
// ---------------------------------------------------------------------------

/**
 * The confirmed crossing captures the character's build after the equip, so it holds the item that crossed; the
 * character record the crossing wrote holds it; and a fresh character loaded from that record holds it. The owner's
 * decision of 2026-11-02 (O4). Prints "DOUBLE BUILD CAPTURED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleCaptureTest,
	"Cataclysm.ConsumptionDouble.TheCrossingCapturesTheBuildAndTheCharacterRecordKeepsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleCaptureTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/false);
	if (!TestTrue(TEXT("set-up: a possessed player with its state and a writer"), Scene.IsUsable() && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };

	TestFalse(TEXT("CONTROL: before the crossing no build is held"), Scene.State->HoldsConsumptionBuild());
	if (!TestTrue(TEXT("set-up: the crossing puts the boots on and marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	const FCataclysmPlayerBuild& Held = Scene.State->ConsumptionBuild();
	int32 BootsHeld = 0;
	for (const FCataclysmWornItem& Entry : Held.Worn)
	{
		BootsHeld += Entry.Item.Base == FName(TEXT("Boots_Sabatons")) && Entry.Item.Residue == 2100.0f ? 1 : 0;
	}
	const int32 WornNow = Scene.Character->GetEquipment()->NumEquipped();

	const UCataclysmCharacterSave* Record = ReadCharacterRecord(CharacterSlot);
	const int32 RecordWorn = Record ? Record->ConsumptionBuild.Worn.Num() : -1;

	FHuntScene Fresh = MakeHuntScene(/*bWithADungeon=*/false);
	ON_SCOPE_EXIT
	{
		if (Fresh.World)
		{
			if (Fresh.Writer)
			{
				DeleteSlot(Fresh.Writer->RunSlotName());
				DeleteSlot(Fresh.Writer->CharacterSlotName());
			}
			Fresh.World->DestroyWorld(false);
		}
	};
	int32 Refused = 0;
	FString Why;
	const bool bApplied = Record && Fresh.IsUsable()
		&& FCataclysmSaveApply::CharacterInto(*Record, *Fresh.Character, Refused, Why);

	AddInfo(FString::Printf(TEXT("DOUBLE BUILD CAPTURED: held %d items (worn now %d, the boots among them %d), level %d; "
								 "the record %s at version %d with %d items; loaded into a fresh character %s, holding %d"),
							Held.Worn.Num(), WornNow, BootsHeld, Held.Level, Record ? TEXT("read") : TEXT("NOT READ"),
							Record ? Record->SchemaVersion : -1, RecordWorn, bApplied ? TEXT("yes") : TEXT("NO"),
							Fresh.State ? Fresh.State->ConsumptionBuild().Worn.Num() : -1));

	TestTrue(TEXT("the crossing captured a build"), Scene.State->HoldsConsumptionBuild());
	TestEqual(TEXT("holding every item worn after the equip"), Held.Worn.Num(), WornNow);
	TestEqual(TEXT("the boots that crossed among them"), BootsHeld, 1);
	if (!TestNotNull(TEXT("set-up: the crossing wrote the character record"), Record))
	{
		return false;
	}
	TestTrue(TEXT("the record holds the mark"), Record->bMarkedByConsumption);
	TestEqual(TEXT("the record holds the build"), RecordWorn, WornNow);
	TestTrue(TEXT("set-up: a fresh character took the record"), bApplied);
	TestEqual(TEXT("and a fresh character loaded from it holds the build"),
			  Fresh.State ? Fresh.State->ConsumptionBuild().Worn.Num() : -1, WornNow);
	return true;
}

// ---------------------------------------------------------------------------
// The arrival
// ---------------------------------------------------------------------------

/**
 * A crossing made on a floor brings the double on the next floor entered, a minute in, at the cell farthest from the
 * player, wearing the build captured at the crossing; never on the floor the crossing was made on (R2, ruled
 * 2026-11-02). The panel says when it comes and that it is here. Prints "DOUBLE ARRIVES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleArrivesTest,
	"Cataclysm.ConsumptionDouble.TheDoubleComesOnTheNextFloorEnteredAndNeverOnTheFloorOfTheCrossing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleArrivesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	// THE CROSSING, ON FLOOR 2, ENTERED UNMARKED.
	if (!EnterFloor(*this, Mode, 2) || !TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	const int32 CapturedItems = Scene.State->ConsumptionBuild().Worn.Num();
	TestFalse(TEXT("CONTROL: the floor of the crossing was entered unmarked"), Mode->ConsumptionDoubleHuntsThisFloor());
	Beat(Mode, BeatsFor(70.0f));
	if (!TestNull(TEXT("no double on the floor the crossing was made on, seventy seconds in"),
				  Mode->ConsumptionDoubleOnTheFloor()))
	{
		return false;
	}

	// THE NEXT FLOOR ENTERED.
	if (!EnterFloor(*this, Mode, 3))
	{
		return false;
	}
	const FString PanelBefore = DoublePanelLine(*Mode);
	const FIntPoint Farthest = ACataclysmDungeonGameMode::FarthestWalkableCellFrom(
		Mode->CurrentFloor->GetPlan(), Mode->CurrentFloor->CellOfWorld(Scene.Character->GetActorLocation()));
	TestTrue(TEXT("the next floor entered is hunted"), Mode->ConsumptionDoubleHuntsThisFloor());
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds) - 1);
	if (!TestNull(TEXT("no double a beat before a minute"), Mode->ConsumptionDoubleOnTheFloor()))
	{
		return false;
	}
	Beat(Mode, 1);
	ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("the double came a minute into the next floor"), Double))
	{
		return false;
	}
	const FString PanelAfter = DoublePanelLine(*Mode);
	AddInfo(FString::Printf(TEXT("DOUBLE ARRIVES: captured %d items; the double wears %d at level %d; %.0f cm from the "
								 "farthest cell, %.0f from the entrance; panel before '%s', after '%s'"),
							CapturedItems, Double->WornBuild().Worn.Num(), Double->WornBuild().Level,
							FVector::Dist2D(Double->GetActorLocation(), Mode->CurrentFloor->WorldOfCell(Farthest)),
							FVector::Dist2D(Double->GetActorLocation(), Mode->CurrentFloor->EntranceWorld()),
							*PanelBefore, *PanelAfter));

	TestEqual(TEXT("the panel said when it comes"), PanelBefore,
			  FString(TEXT("Hunted by your corrupted double (it comes 60 seconds into the floor; if it kills you, the "
						   "run is lost)")));
	TestTrue(TEXT("wearing the build captured at the crossing"), Double->WornBuild().Worn.Num() == CapturedItems
		&& CapturedItems > 0);
	TestTrue(TEXT("holding a player's build"), Double->bHoldsAPlayerBuild);
	TestTrue(TEXT("raised by a rule"), Double->bRaisedByARule);
	TestTrue(TEXT("on the monsters' side"),
			 Double->GetGenericTeamId() == UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	TestEqual(TEXT("noticing the player from across the floor"), Double->SightRadiusMultiplier,
			  Effects::CorruptedStalkerSightMultiplier);
	TestTrue(TEXT("at the walkable cell farthest from the player, within one cell of it"),
			 FVector::Dist2D(Double->GetActorLocation(), Mode->CurrentFloor->WorldOfCell(Farthest))
				 < FCataclysmFloorGenerator::CellSizeCm);
	TestTrue(TEXT("and the panel says it is here"), PanelAfter.StartsWith(TEXT("Hunted by your corrupted double (it is "
																			   "on this floor")));

	// ONCE: another minute raises no second one.
	Beat(Mode, BeatsFor(60.0f));
	TestTrue(TEXT("a minute later it is the same double"), Mode->ConsumptionDoubleOnTheFloor() == Double);
	TestEqual(TEXT("and only one stands"), DoublesStanding(Scene.World), 1);
	return true;
}

/**
 * ISSUE #3227, THE OWNER'S PLAY OF 2026-12-09: "The corrupted double modifier was on my horde dungeon as well, however it
 * wouldn't show up till the final wave". Every Horde wave was a floor change that put its clock back, so it came only on
 * the cleared last wave, the first to last a minute. Ruled by the coordinating session the same day: in a Horde arena
 * its clock is the arena's. THE CONTROL is a real floor change afterwards, which still starts the clock again. Prints
 * "HORDE DOUBLE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleHordeArenaTest,
	"Cataclysm.ConsumptionDouble.InAHordeArenaTheDoublesClockIsTheArenasNotTheWaves",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleHordeArenaTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	// THE CROSSING, ON AN ORDINARY FLOOR 2; THEN A HORDE ARENA, ENTERED MARKED.
	if (!EnterFloor(*this, Mode, 2) || !TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
	const int32 FirstWaveBeats = BeatsFor(40.0f);
	const int32 ArenaBeats = BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds);
	if (!TestTrue(TEXT("set-up: the arena's first wave was reached"), Mode->GoToFloor(3))
		|| !TestTrue(TEXT("set-up: and it is hunted"), Mode->ConsumptionDoubleHuntsThisFloor()))
	{
		return false;
	}
	Beat(Mode, FirstWaveBeats);
	if (!TestNull(TEXT("no double forty seconds into the first wave"), Mode->ConsumptionDoubleOnTheFloor()))
	{
		return false;
	}

	// THE NEXT WAVE INTO THE SAME ARENA: IT COMES AT A MINUTE OF THE ARENA, TWENTY SECONDS INTO THIS WAVE.
	if (!TestTrue(TEXT("set-up: the second wave was reached"), Mode->GoToFloor(4))
		|| !TestTrue(TEXT("set-up: and it is the same arena, kept"), Mode->bKeptTheArena))
	{
		return false;
	}
	Beat(Mode, ArenaBeats - FirstWaveBeats - 1);
	TestNull(TEXT("no double a beat before a minute of the arena"), Mode->ConsumptionDoubleOnTheFloor());
	Beat(Mode, 1);
	ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	AddInfo(FString::Printf(TEXT("HORDE DOUBLE: %d beats on the first wave, %d on the second; the double %s"),
							FirstWaveBeats, ArenaBeats - FirstWaveBeats,
							Double ? *Double->GetName() : TEXT("did not come")));
	if (!TestNotNull(TEXT("**the double came a minute into the arena, twenty seconds into its second wave**"), Double))
	{
		return false;
	}

	// THE THIRD WAVE: THE SAME DOUBLE, which was kept before this issue as well.
	if (!TestTrue(TEXT("set-up: the third wave was reached"), Mode->GoToFloor(5)))
	{
		return false;
	}
	TestTrue(TEXT("the same double stands as the third wave comes in"), Mode->ConsumptionDoubleOnTheFloor() == Double);
	TestEqual(TEXT("and only one stands"), DoublesStanding(Scene.World), 1);

	// THE CONTROL: A REAL FLOOR CHANGE STARTS THE CLOCK AGAIN, at a later floor's thirty seconds.
	Mode->DungeonSubType = ECataclysmDungeonSubType::None;
	if (!EnterFloor(*this, Mode, 6))
	{
		return false;
	}
	TestFalse(TEXT("set-up: it is not the arena"), Mode->bKeptTheArena);
	TestNull(TEXT("CONTROL: no double as the new floor begins"), Mode->ConsumptionDoubleOnTheFloor());
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFollowSeconds) - 1);
	TestNull(TEXT("CONTROL: none a beat before thirty seconds of the new floor"), Mode->ConsumptionDoubleOnTheFloor());
	Beat(Mode, 1);
	TestNotNull(TEXT("CONTROL: and it follows at thirty"), Mode->ConsumptionDoubleOnTheFloor());
	return true;
}

/**
 * On the floor after the first it hunts, the double follows thirty seconds in, at the entrance, with the share of
 * health it had (J1). Prints "DOUBLE FOLLOWS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleFollowsTest,
	"Cataclysm.ConsumptionDouble.TheDoubleFollowsThirtySecondsIntoTheNextFloorWithTheHealthItHad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleFollowsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)) || !EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* First = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came on floor 2"), First))
	{
		return false;
	}
	SetHealthShare(First, 0.4f);
	Beat(Mode, 1);

	if (!TestTrue(TEXT("set-up: floor 3 was reached"), Mode->GoToFloor(3)))
	{
		return false;
	}
	TestNull(TEXT("no double as floor 3 begins"), Mode->ConsumptionDoubleOnTheFloor());
	TestFalse(TEXT("the first went with floor 2"), IsValid(First));
	Mode->ClearFloorEnemies();
	const FString Panel = DoublePanelLine(*Mode);
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFollowSeconds) - 1);
	if (!TestNull(TEXT("no double a beat before thirty seconds"), Mode->ConsumptionDoubleOnTheFloor()))
	{
		return false;
	}
	Beat(Mode, 1);
	ACataclysmConsumptionDoubleCharacter* Second = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("it followed at thirty seconds"), Second))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("DOUBLE FOLLOWS: panel '%s'; %.0f cm from the entrance; health share %.3f"), *Panel,
							FVector::Dist2D(Second->GetActorLocation(), Mode->CurrentFloor->EntranceWorld()),
							HealthShareOf(Second)));
	TestEqual(TEXT("the panel said when it follows"), Panel,
			  FString(TEXT("Hunted by your corrupted double (it comes 30 seconds into the floor; if it kills you, the "
						   "run is lost)")));
	TestTrue(TEXT("at the entrance, within one cell of it"),
			 FVector::Dist2D(Second->GetActorLocation(), Mode->CurrentFloor->EntranceWorld())
				 < FCataclysmFloorGenerator::CellSizeCm);
	TestEqual(TEXT("with the share of its health it had"), HealthShareOf(Second), 0.4f, 0.01f);
	return true;
}

/**
 * Leaving a dungeon alive resets the hunt and not the mark; the next dungeon entered marked is hunted from its first
 * floor, a minute in, at the farthest cell, as a first floor hunted (R2: "the doubles return on the next dungeon").
 * The mark here is set between the two dungeons. Prints "DOUBLE NEXT DUNGEON".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleNextDungeonTest,
	"Cataclysm.ConsumptionDouble.ACharacterMarkedBetweenDungeonsIsHuntedOnTheNextDungeonsFirstFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleNextDungeonTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	// A DUNGEON WALKED UNMARKED AND LEFT; THE CROSSING BETWEEN DUNGEONS.
	if (!EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Mode->LeaveEmpireDungeon();
	if (!TestTrue(TEXT("set-up: the crossing between dungeons marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: nothing hunts between dungeons"), Mode->ConsumptionDoubleHuntsThisFloor());

	// THE NEXT DUNGEON'S FIRST FLOOR, as `EnterEmpireDungeon` enters it.
	if (!EnterFloor(*this, Mode, 1))
	{
		return false;
	}
	TestTrue(TEXT("the next dungeon's first floor is hunted"), Mode->ConsumptionDoubleHuntsThisFloor());
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* First = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("the double came a minute into the next dungeon's first floor"), First))
	{
		return false;
	}

	// LEAVING ALIVE: the hunt resets, the mark stays, and the dungeon after is hunted afresh.
	Mode->LeaveEmpireDungeon();
	const bool bMarkedAfterLeaving = Scene.State->IsMarkedByConsumption();
	const bool bHuntedAfterLeaving = Mode->ConsumptionDoubleHasHunted();
	if (!EnterFloor(*this, Mode, 1))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFollowSeconds) + 1);
	const bool bCameAtThirty = Mode->ConsumptionDoubleOnTheFloor() != nullptr;
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds - Effects::CorruptedStalkerFollowSeconds));
	const ACataclysmConsumptionDoubleCharacter* Again = Mode->ConsumptionDoubleOnTheFloor();
	AddInfo(FString::Printf(TEXT("DOUBLE NEXT DUNGEON: first floor double %s; after leaving marked %s, hunted %s; the "
								 "dungeon after: at thirty seconds %s, at a minute %s"),
							First ? TEXT("came") : TEXT("NONE"), bMarkedAfterLeaving ? TEXT("yes") : TEXT("no"),
							bHuntedAfterLeaving ? TEXT("yes") : TEXT("no"), bCameAtThirty ? TEXT("came") : TEXT("none"),
							Again ? TEXT("came") : TEXT("none")));
	TestTrue(TEXT("leaving alive keeps the mark"), bMarkedAfterLeaving);
	TestFalse(TEXT("and resets the hunt"), bHuntedAfterLeaving);
	TestFalse(TEXT("so the dungeon after is not followed into at thirty seconds"), bCameAtThirty);
	TestNotNull(TEXT("but hunted from a minute in"), Again);
	return true;
}

/**
 * A double and a Corrupted Stalker on one floor, each with its own hunt: each arrives, each carries its own share of
 * health to the next floor, and killing the double ends neither the Stalker nor its hunt. Prints "DOUBLE AND STALKER".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleAndStalkerTest,
	"Cataclysm.ConsumptionDouble.ADoubleAndACorruptedStalkerHuntOneFloorEachWithItsOwnState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleAndStalkerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	Mode->DungeonModifiers = {FName(Effects::CorruptedStalkerKey)};
	if (!EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	ACataclysmCorruptedStalkerCharacter* Stalker = Mode->CorruptedStalkerOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came"), Double) || !TestNotNull(TEXT("set-up: the Stalker came"), Stalker))
	{
		return false;
	}
	TestTrue(TEXT("they are two creatures"), static_cast<AActor*>(Double) != static_cast<AActor*>(Stalker));
	SetHealthShare(Double, 0.3f);
	SetHealthShare(Stalker, 0.7f);
	Beat(Mode, 1);

	if (!EnterFloor(*this, Mode, 3))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFollowSeconds));
	Double = Mode->ConsumptionDoubleOnTheFloor();
	Stalker = Mode->CorruptedStalkerOnTheFloor();
	if (!TestNotNull(TEXT("the double followed"), Double) || !TestNotNull(TEXT("the Stalker followed"), Stalker))
	{
		return false;
	}
	const float DoubleShare = HealthShareOf(Double);
	const float StalkerShare = HealthShareOf(Stalker);

	UCataclysmSkillEffects::ReduceHealthDirectly(Scene.Character, Double, 100000000.0f);
	const bool bDoubleDied = UCataclysmSkillEffects::IsDead(Double);
	AddInfo(FString::Printf(TEXT("DOUBLE AND STALKER: on floor 3 the double at %.3f, the Stalker at %.3f; the double "
								 "killed %s; the Stalker slain %s, standing %s; marked %s"),
							DoubleShare, StalkerShare, bDoubleDied ? TEXT("yes") : TEXT("NO"),
							Mode->CorruptedStalkerSlainInThisDungeon() ? TEXT("yes") : TEXT("no"),
							UCataclysmSkillEffects::IsDead(Stalker) ? TEXT("no") : TEXT("yes"),
							Scene.State->IsMarkedByConsumption() ? TEXT("yes") : TEXT("no")));
	TestEqual(TEXT("the double carried its own share"), DoubleShare, 0.3f, 0.01f);
	TestEqual(TEXT("and the Stalker its own"), StalkerShare, 0.7f, 0.01f);
	TestTrue(TEXT("set-up: the double died"), bDoubleDied);
	TestFalse(TEXT("killing the double does not slay the Stalker"), Mode->CorruptedStalkerSlainInThisDungeon());
	TestFalse(TEXT("which still stands"), UCataclysmSkillEffects::IsDead(Stalker));
	TestTrue(TEXT("and is still the Stalker the floor holds"), Mode->CorruptedStalkerOnTheFloor() == Stalker);
	TestFalse(TEXT("while the double's hunt is over"), Mode->ConsumptionDoubleHasHunted());
	return true;
}

// ---------------------------------------------------------------------------
// The kill, and the player's death
// ---------------------------------------------------------------------------

/**
 * Killing the double sets the residue on every worn item to zero and clears the mark and the captured build, and the
 * character record written then says so; an item carried keeps its residue (O1; the design: "residue is set to zero
 * on every equipped item"). Prints "DOUBLE KILLED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleKilledTest,
	"Cataclysm.ConsumptionDouble.KillingTheDoubleZeroesTheWornResidueAndClearsTheMarkAndTheRecordSaysSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleKilledTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();
	UCataclysmInventoryComponent* Bag = Scene.Character->GetInventory();

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	const int32 CarriedSlot = Bag->AddItem(WithResidue(TEXT("Ring_Band"), 300.0f));
	const float WornBefore = Equipment->WornResidue();
	if (!EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came"), Double))
	{
		return false;
	}

	UCataclysmSkillEffects::ReduceHealthDirectly(Scene.Character, Double, 100000000.0f);
	if (!TestTrue(TEXT("set-up: the double died"), UCataclysmSkillEffects::IsDead(Double)))
	{
		return false;
	}
	const FCataclysmItem* Carried = Bag->ItemAt(CarriedSlot);
	int32 WornWithResidue = 0;
	for (const FCataclysmItem& Worn : Equipment->GetSlots())
	{
		WornWithResidue += !Worn.Base.IsNone() && Worn.Residue != 0.0f ? 1 : 0;
	}
	const UCataclysmCharacterSave* Record = ReadCharacterRecord(CharacterSlot);

	AddInfo(FString::Printf(TEXT("DOUBLE KILLED: worn residue %.0f before, %.0f after (%d of %d worn items still holding "
								 "some); the carried ring %.0f; marked %s, build %d items, hunts %s, has hunted %s; the "
								 "record %s, marked %s, build %d items"),
							WornBefore, Equipment->WornResidue(), WornWithResidue, Equipment->NumEquipped(),
							Carried ? Carried->Residue : -1.0f, Scene.State->IsMarkedByConsumption() ? TEXT("yes") : TEXT("no"),
							Scene.State->ConsumptionBuild().Worn.Num(),
							Mode->ConsumptionDoubleHuntsThisFloor() ? TEXT("yes") : TEXT("no"),
							Mode->ConsumptionDoubleHasHunted() ? TEXT("yes") : TEXT("no"),
							Record ? TEXT("read") : TEXT("NOT READ"),
							Record && Record->bMarkedByConsumption ? TEXT("yes") : TEXT("no"),
							Record ? Record->ConsumptionBuild.Worn.Num() : -1));

	TestTrue(TEXT("set-up: the worn residue was past the threshold"), WornBefore >= UCataclysmEquipmentComponent::ConsumptionThresholdFor(1));
	TestEqual(TEXT("every worn item's residue is zero"), WornWithResidue, 0);
	TestEqual(TEXT("CONTROL: the carried ring keeps its residue"), Carried ? Carried->Residue : -1.0f, 300.0f);
	TestTrue(TEXT("and the character keeps its equipment"), Equipment->NumEquipped() > 0);
	TestFalse(TEXT("the mark is cleared"), Scene.State->IsMarkedByConsumption());
	TestFalse(TEXT("and the build with it"), Scene.State->HoldsConsumptionBuild());
	TestFalse(TEXT("the hunt is over on this floor"), Mode->ConsumptionDoubleHuntsThisFloor());
	TestFalse(TEXT("and reset, so a later crossing brings a fresh double"), Mode->ConsumptionDoubleHasHunted());
	if (!TestNotNull(TEXT("set-up: the character record was written"), Record))
	{
		return false;
	}
	TestFalse(TEXT("the record written is unmarked"), Record->bMarkedByConsumption);
	TestEqual(TEXT("and holds no build"), Record->ConsumptionBuild.Worn.Num(), 0);
	return true;
}

/**
 * A player killed by their double WITH NO RUN BOUND, a dungeon level played on its own, keeps the mark and the build when
 * they stand up: there is no run to lose. In a dungeon of the empire the run is lost and the mark goes, which is
 * `Cataclysm.DoubleEndsTheRun.`'s (issue #2693). Prints "KILLED BY THE DOUBLE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleKillsThePlayerTest,
	"Cataclysm.ConsumptionDouble.APlayerKilledByTheDoubleStaysMarked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleKillsThePlayerTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)) || !EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came"), Double))
	{
		return false;
	}
	const float WornBefore = Scene.Character->GetEquipment()->WornResidue();
	UCataclysmSkillEffects::ReduceHealthDirectly(Double, Scene.Character, 100000000.0f);
	const bool bPlayerDied = UCataclysmSkillEffects::IsDead(Scene.Character);
	Scene.Character->Revive();
	AddInfo(FString::Printf(TEXT("KILLED BY THE DOUBLE: the player died %s; marked %s, build %d items; worn residue %.0f "
								 "before and %.0f after; the double standing %s"),
							bPlayerDied ? TEXT("yes") : TEXT("NO"), Scene.State->IsMarkedByConsumption() ? TEXT("yes") : TEXT("no"),
							Scene.State->ConsumptionBuild().Worn.Num(), WornBefore,
							Scene.Character->GetEquipment()->WornResidue(),
							UCataclysmSkillEffects::IsDead(Double) ? TEXT("no") : TEXT("yes")));
	TestTrue(TEXT("set-up: the double killed the player"), bPlayerDied);
	TestTrue(TEXT("the player killed by the double stays marked"), Scene.State->IsMarkedByConsumption());
	TestTrue(TEXT("and keeps the build"), Scene.State->HoldsConsumptionBuild());
	TestEqual(TEXT("and the worn residue"), Scene.Character->GetEquipment()->WornResidue(), WornBefore);
	return true;
}

// ---------------------------------------------------------------------------
// The build it wears
// ---------------------------------------------------------------------------

/**
 * The double wears the build captured at the crossing, not the gear worn when it arrives: the player strips after
 * the crossing, and the double still wears what was worn then (O4). And a character marked with no build held -- a
 * character marked before version 6 -- gets a double wearing the gear worn when it arrives. Prints "DOUBLE WEARS".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleWearsTheCaptureTest,
	"Cataclysm.ConsumptionDouble.TheDoubleWearsTheBuildCapturedAtTheCrossingNotTheGearWornWhenItArrives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleWearsTheCaptureTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	const int32 Captured = Scene.State->ConsumptionBuild().Worn.Num();
	Equipment->UnequipEverything();
	if (!TestEqual(TEXT("CONTROL: the player wears nothing when the double arrives"), Equipment->NumEquipped(), 0)
		|| !EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	const ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came"), Double))
	{
		return false;
	}
	float DoubleResidue = 0.0f;
	for (const FCataclysmWornItem& Entry : Double->WornBuild().Worn)
	{
		DoubleResidue += Entry.Item.Residue;
	}

	// AND A CHARACTER MARKED WITH NO BUILD HELD: the double wears what is worn when it arrives.
	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Equipment->Equip(WithResidue(TEXT("Ring_Band"), 5.0f), First, Second, Went);
	Scene.State->SetConsumptionBuild(FCataclysmPlayerBuild());
	Mode->LeaveEmpireDungeon();
	if (!EnterFloor(*this, Mode, 1))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	const ACataclysmConsumptionDoubleCharacter* Fallback = Mode->ConsumptionDoubleOnTheFloor();
	AddInfo(FString::Printf(TEXT("DOUBLE WEARS: captured %d items; the stripped player's double wears %d with residue "
								 "%.0f; with no build held, the double wears %d (the player wears %d)"),
							Captured, Double->WornBuild().Worn.Num(), DoubleResidue,
							Fallback ? Fallback->WornBuild().Worn.Num() : -1, Equipment->NumEquipped()));
	TestTrue(TEXT("set-up: the crossing captured the helm, the boots and what was worn before"), Captured >= 2);
	TestEqual(TEXT("the double wears every item captured at the crossing"), Double->WornBuild().Worn.Num(), Captured);
	TestTrue(TEXT("their residue among them, the helm's and the boots' 4200"), DoubleResidue >= 4200.0f);
	if (!TestNotNull(TEXT("set-up: with no build held, a double came"), Fallback))
	{
		return false;
	}
	TestEqual(TEXT("with no build held, the double wears the gear worn when it arrives"),
			  Fallback->WornBuild().Worn.Num(), Equipment->NumEquipped());
	return true;
}

// ---------------------------------------------------------------------------
// The hunt across a save and load
// ---------------------------------------------------------------------------

/**
 * The hunt's state comes back from a save: a double standing at 40% health with a spent potion is raised again at
 * once where it stood, with that health and those charges, and the beat raises no second. Saved and put back in the
 * order `Cataclysm.LoadCharacter` uses: the floor entered, then the walk, then the floor's rule state. Prints "DOUBLE
 * LOADED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleLoadedTest,
	"Cataclysm.ConsumptionDouble.TheHuntComesBackFromASaveWithTheDoubleWhereItStood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleLoadedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)) || !EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* Saved = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came"), Saved))
	{
		return false;
	}
	SetHealthShare(Saved, 0.4f);
	UCataclysmAbilitySystemComponent* SavedPotions =
		Cast<UCataclysmAbilitySystemComponent>(Saved->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the double holds potions"), SavedPotions))
	{
		return false;
	}
	SavedPotions->SetPotionCharges(0, 5.0f);
	const FVector StoodAt = Saved->GetActorLocation();

	// THE SAVE.
	const FCataclysmSavedWalk Walk = Mode->WalkStateNow();
	const FCataclysmSavedFloorRuleState Rules = Mode->FloorRuleStateNow();

	// THE LOAD, IN `Cataclysm.LoadCharacter`'S ORDER, on a mode whose hunt is reset: the floor entered again, the walk,
	// the floor's rule state.
	Mode->LeaveEmpireDungeon();
	if (!TestTrue(TEXT("set-up: floor 2 was entered again"), Mode->GoToFloor(2)))
	{
		return false;
	}
	Mode->ClearFloorEnemies();
	TestFalse(TEXT("CONTROL: the saved double went with the floor"), IsValid(Saved));
	Mode->RestoreWalkState(Walk);
	Mode->RestoreFloorRuleState(Rules);
	ACataclysmConsumptionDoubleCharacter* Loaded = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("the double standing at the save stands again at once"), Loaded))
	{
		return false;
	}
	const UCataclysmAbilitySystemComponent* LoadedPotions =
		Cast<UCataclysmAbilitySystemComponent>(Loaded->GetAbilitySystemComponent());
	const float LoadedShare = HealthShareOf(Loaded);
	const float LoadedCharges = LoadedPotions ? LoadedPotions->GetPotionCharges(0) : -1.0f;
	const float FromWhereItStood = FVector::Dist2D(Loaded->GetActorLocation(), StoodAt);
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds + 1.0f));
	AddInfo(FString::Printf(TEXT("DOUBLE LOADED: saved hunts %s, standing %s, hunted %s, share %.3f; loaded %.1f cm from "
								 "where it stood, share %.3f, first slot's charges %.1f; a minute later the same %s, %d "
								 "standing"),
							Rules.bConsumptionDoubleHuntsThisFloor ? TEXT("yes") : TEXT("no"),
							Rules.bConsumptionDoubleStanding ? TEXT("yes") : TEXT("no"),
							Walk.bConsumptionDoubleHasHunted ? TEXT("yes") : TEXT("no"), Walk.ConsumptionDoubleHealthShare,
							FromWhereItStood, LoadedShare, LoadedCharges,
							Mode->ConsumptionDoubleOnTheFloor() == Loaded ? TEXT("yes") : TEXT("NO"),
							DoublesStanding(Scene.World)));
	TestTrue(TEXT("the save holds that the floor is hunted"), Rules.bConsumptionDoubleHuntsThisFloor);
	TestTrue(TEXT("and that the double stood"), Rules.bConsumptionDoubleStanding);
	TestTrue(TEXT("and the walk that it has hunted"), Walk.bConsumptionDoubleHasHunted);
	TestTrue(TEXT("where it stood"), FromWhereItStood < 1.0f);
	TestEqual(TEXT("with the health it had"), LoadedShare, 0.4f, 0.01f);
	TestEqual(TEXT("and the potion charges it had"), LoadedCharges, 5.0f);
	TestTrue(TEXT("and the floor is hunted after the load"), Mode->ConsumptionDoubleHuntsThisFloor());
	TestTrue(TEXT("a minute later it is the same double"), Mode->ConsumptionDoubleOnTheFloor() == Loaded);
	TestEqual(TEXT("and only one stands"), DoublesStanding(Scene.World), 1);
	return true;
}

/**
 * A load keeps the flag the saved floor was entered with: a crossing made on the saved floor still brings the double
 * on the next floor, never on the loaded one, though the player is marked when the load enters it (R2). Prints
 * "DOUBLE FLAG LOADED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleFlagLoadedTest,
	"Cataclysm.ConsumptionDouble.ALoadKeepsWhetherTheSavedFloorWasHunted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmConsumptionDoubleFlagLoadedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;

	if (!EnterFloor(*this, Mode, 2) || !TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	const FCataclysmSavedWalk Walk = Mode->WalkStateNow();
	const FCataclysmSavedFloorRuleState Rules = Mode->FloorRuleStateNow();

	Mode->LeaveEmpireDungeon();
	if (!EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	const bool bLiveMarkWouldHunt = Mode->ConsumptionDoubleHuntsThisFloor();
	Mode->RestoreWalkState(Walk);
	Mode->RestoreFloorRuleState(Rules);
	const bool bHuntedAfterTheLoad = Mode->ConsumptionDoubleHuntsThisFloor();
	Beat(Mode, BeatsFor(70.0f));
	const bool bCame = Mode->ConsumptionDoubleOnTheFloor() != nullptr;
	AddInfo(FString::Printf(TEXT("DOUBLE FLAG LOADED: saved hunts %s; entered again marked, hunts %s; after the load "
								 "hunts %s; seventy seconds later a double %s"),
							Rules.bConsumptionDoubleHuntsThisFloor ? TEXT("yes") : TEXT("no"),
							bLiveMarkWouldHunt ? TEXT("yes") : TEXT("no"), bHuntedAfterTheLoad ? TEXT("yes") : TEXT("no"),
							bCame ? TEXT("CAME") : TEXT("did not come")));
	TestFalse(TEXT("the save holds that the floor of the crossing is not hunted"), Rules.bConsumptionDoubleHuntsThisFloor);
	TestTrue(TEXT("CONTROL: entered again marked, the floor would be hunted"), bLiveMarkWouldHunt);
	TestFalse(TEXT("the load puts back the saved floor's flag"), bHuntedAfterTheLoad);
	TestFalse(TEXT("so no double comes on the loaded floor"), bCame);
	return true;
}

/**
 * The double's wait, saved part way through a Horde arena -- forty seconds on its first wave and ten on its next, fifty of
 * its sixty -- is kept by a load: it comes ten seconds after the load, not sixty. Issue #3242, ruled by the coordinating
 * session 2026-12-09: a load that started the wait again was a reward gained by loading. Saved and put back in
 * `Cataclysm.LoadCharacter`'s order, as `TheHuntComesBackFromASaveWithTheDoubleWhereItStood` does: the floor entered
 * again, which starts the wait at nought, then the walk, then the floor's rule state. THE BEATS AFTER THE LOAD ARE
 * COUNTED FROM THE WAIT THE TEST BEAT, never from the one the save holds. Prints "DOUBLE WAIT LOADED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleWaitLoadedTest,
	"Cataclysm.ConsumptionDouble.ACorruptedDoublesWaitSavedPartWayThroughAHordeArenaIsKeptByALoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCataclysmConsumptionDoubleWaitLoadedTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;
	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	// THE CROSSING, ON AN ORDINARY FLOOR 2; THEN A HORDE ARENA, ENTERED MARKED, as the arena test does.
	if (!EnterFloor(*this, Mode, 2) || !TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)))
	{
		return false;
	}
	Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
	const float FirstWaveSeconds = 40.0f;
	const float SecondWaveSeconds = 10.0f;
	const float WaitBeaten = FirstWaveSeconds + SecondWaveSeconds;
	const int32 BeatsLeft = BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds - WaitBeaten);
	if (!TestTrue(TEXT("set-up: the arena's first wave was reached"), Mode->GoToFloor(3))
		|| !TestTrue(TEXT("set-up: and it is hunted"), Mode->ConsumptionDoubleHuntsThisFloor()))
	{
		return false;
	}
	Beat(Mode, BeatsFor(FirstWaveSeconds));
	if (!TestTrue(TEXT("set-up: the second wave was reached"), Mode->GoToFloor(4))
		|| !TestTrue(TEXT("set-up: and it is the same arena, kept"), Mode->bKeptTheArena))
	{
		return false;
	}
	Beat(Mode, BeatsFor(SecondWaveSeconds));
	if (!TestNull(TEXT("set-up: no double has come at the save"), Mode->ConsumptionDoubleOnTheFloor()))
	{
		return false;
	}
	// THE SAVE.
	const FCataclysmSavedWalk Walk = Mode->WalkStateNow();
	const FCataclysmSavedFloorRuleState Rules = Mode->FloorRuleStateNow();
	// THE LOAD, IN `Cataclysm.LoadCharacter`'S ORDER: the dungeon left, the saved arena's wave entered again, which starts
	// the wait at nought, then the walk, then the floor's rule state.
	Mode->LeaveEmpireDungeon();
	Mode->DungeonSubType = ECataclysmDungeonSubType::Horde;
	if (!TestTrue(TEXT("set-up: the saved wave was entered again"), Mode->GoToFloor(4)))
	{
		return false;
	}
	Mode->RestoreWalkState(Walk);
	Mode->RestoreFloorRuleState(Rules);
	const bool bHunted = Mode->ConsumptionDoubleHuntsThisFloor();
	Beat(Mode, BeatsLeft - 1);
	const bool bCameABeatEarly = Mode->ConsumptionDoubleOnTheFloor() != nullptr;
	Beat(Mode, 1);
	const bool bCameOnTime = Mode->ConsumptionDoubleOnTheFloor() != nullptr;
	AddInfo(FString::Printf(TEXT("DOUBLE WAIT LOADED: %.2f of %.2f s beaten over two waves, %.2f s saved; hunted after "
								 "the load %s; a beat before the rest (%d beats) it %s, at the rest it %s"),
							WaitBeaten, Effects::CorruptedStalkerFirstFloorSeconds, Rules.ConsumptionDoubleSecondsOnFloor,
							bHunted ? TEXT("yes") : TEXT("NO"), BeatsLeft,
							bCameABeatEarly ? TEXT("HAD COME") : TEXT("had not come"),
							bCameOnTime ? TEXT("came") : TEXT("DID NOT COME")));
	TestEqual(TEXT("the save holds the wait the double had counted"), Rules.ConsumptionDoubleSecondsOnFloor, WaitBeaten,
			  0.001f);
	TestTrue(TEXT("the floor is hunted after the load"), bHunted);
	TestFalse(TEXT("after the load it has not come a beat before the rest of its wait"), bCameABeatEarly);
	TestTrue(TEXT("**after the load it comes when the rest of its wait has passed, not a full wait later**"), bCameOnTime);
	return true;
}

// EACH WEAPON ITS OWN TYPES: the double fills its keys from the pool the player's own slots would build, each worn
// weapon with the damage types that weapon carries (the owner's choice of 2026-12-03).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmConsumptionDoubleOwnTypesTest,
	"Cataclysm.ConsumptionDouble.ItHoldsOnlyTheSkillsEachOfThePlayersWeaponsCarries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A build wearing a Crossbow carrying War and a Fist carrying Death and Chaos, with Carrion Crows (a Death Crossbow
 * skill, row `Death_Crossbow_Support`) chosen on Support, gives a double that holds no Death Crossbow skill and no War
 * Fist skill on any key: the Crossbow does not carry Death and the Fist does not carry War. Its Support key holds
 * something else. Prints "DOUBLE CROSSBOW AND FIST".
 *
 * CONTROL: the same choice with the Crossbow carrying War AND Death gives a double holding Carrion Crows on Support, so
 * the choice is read and the row is one the double can hold when a weapon pools it.
 */
bool FCataclysmConsumptionDoubleOwnTypesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmConsumptionDoubleTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FName War(TEXT("War"));
	const FName Death(TEXT("Death"));
	const FName Chaos(TEXT("Chaos"));
	const FName CarrionCrowsRow(TEXT("Death_Crossbow_Support"));
	const auto Weapon = [](const TCHAR* Base, const TArray<FName>& Types)
	{
		FCataclysmItem Made;
		Made.Base = FName(Base);
		Made.GearLevel = 0;
		Made.DamageTypes = Types;
		return Made;
	};
	FCataclysmSkillChoice Choice;
	Choice.Slot = ECataclysmAbilitySlot::Support;
	Choice.SkillRow = CarrionCrowsRow;

	// CONTROL: A CROSSBOW THAT CARRIES DEATH POOLS CARRION CROWS, AND THE CHOICE PUTS IT ON SUPPORT.
	ACataclysmConsumptionDoubleCharacter* Control = SpawnDouble(World, FVector(0.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a double was spawned"), Control)
		|| !TestTrue(TEXT("set-up: it wears the build"),
					 Control->WearThePlayersBuild(HandMadeBuild(
						 {WornIn(ECataclysmGearSlot::Weapon1, Weapon(TEXT("Weapon_Crossbow"), {War, Death})),
						  WornIn(ECataclysmGearSlot::Weapon2, Weapon(TEXT("Weapon_Fist"), {Death, Chaos}))},
						 {Choice}))))
	{
		return false;
	}
	const FCataclysmWeaponSkill* ControlSupport = Control->SkillIn(ECataclysmAbilitySlot::Support);
	TestTrue(TEXT("CONTROL: with the Crossbow carrying Death, Carrion Crows is on Support"),
			 ControlSupport && ControlSupport->RowName == CarrionCrowsRow);

	// THE OWNER'S GEAR: THE CROSSBOW CARRIES WAR ALONE.
	ACataclysmConsumptionDoubleCharacter* Double = SpawnDouble(World, FVector(2000.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a second double was spawned"), Double)
		|| !TestTrue(TEXT("set-up: it wears the build"),
					 Double->WearThePlayersBuild(HandMadeBuild(
						 {WornIn(ECataclysmGearSlot::Weapon1, Weapon(TEXT("Weapon_Crossbow"), {War})),
						  WornIn(ECataclysmGearSlot::Weapon2, Weapon(TEXT("Weapon_Fist"), {Death, Chaos}))},
						 {Choice}))))
	{
		return false;
	}
	TArray<FString> Held;
	int32 FromAPairNotCarried = 0;
	for (const ECataclysmAbilitySlot Key : ACataclysmCorruptedStalkerCharacter::ChoiceOrder())
	{
		const FCataclysmWeaponSkill* Skill = Double->SkillIn(Key);
		if (!Skill)
		{
			continue;
		}
		const FString Row = Skill->RowName.ToString();
		Held.Add(Row);
		FromAPairNotCarried += Row.StartsWith(TEXT("Death_Crossbow_")) || Row.StartsWith(TEXT("War_Fist_")) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("DOUBLE CROSSBOW AND FIST: holds %s"), *FString::Join(Held, TEXT(", "))));
	TestTrue(TEXT("set-up: it holds skills"), !Held.IsEmpty());
	TestEqual(TEXT("**no key holds a Death Crossbow or War Fist skill**"), FromAPairNotCarried, 0);
	const FCataclysmWeaponSkill* Support = Double->SkillIn(ECataclysmAbilitySlot::Support);
	TestTrue(TEXT("**its Support key holds something other than Carrion Crows**"),
			 Support && Support->RowName != CarrionCrowsRow);
	return true;
}

// ---------------------------------------------------------------------------
// A change of gear that changes no skill keeps the granted skills. Issue #3215
// ---------------------------------------------------------------------------

namespace CataclysmDoubleHuntTest
{
	/** Every ability the player's weapon slots granted, by slot, with its spec handle. */
	TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle> SlotSkillHandles(const ACataclysmPlayerCharacter* Player)
	{
		TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle> Out;
		const UAbilitySystemComponent* Abilities = Player ? Player->GetAbilitySystemComponent() : nullptr;
		const UCataclysmWeaponSlotsComponent* Slots =
			Player ? Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
		if (!Abilities || !Slots)
		{
			return Out;
		}
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			const UCataclysmGameplayAbility* Instance = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
			if (Instance && Spec.SourceObject.Get() == Slots && Instance->Slot != ECataclysmAbilitySlot::None)
			{
				Out.Add(Instance->Slot, Spec.Handle);
			}
		}
		return Out;
	}

	/** How many slots hold the same handle in both. */
	int32 SlotsKeptTheirHandle(const TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle>& Before,
							   const TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle>& After)
	{
		int32 Kept = 0;
		for (const TPair<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle>& Each : Before)
		{
			const FGameplayAbilitySpecHandle* Now = After.Find(Each.Key);
			Kept += Now && *Now == Each.Value ? 1 : 0;
		}
		return Kept;
	}
}

/**
 * Issue #3215. Clearing the worn residue announces a change of gear, and before this every announcement took every
 * slot skill back and granted it again, though nothing about the skills had changed; in the owner's game of
 * 2026-12-08 that happened inside a Strike's own blow and crashed the game. Now the fill keeps the grants when it
 * would grant the same skills, so every slot keeps its spec handle. CONTROL: putting on a different weapon still
 * grants anew. Prints "RESIDUE CLEARED".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmResidueClearedKeepsTheSkillsTest,
	"Cataclysm.ConsumptionDouble.ClearingTheWornResidueKeepsEverySlotSkillGranted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmResidueClearedKeepsTheSkillsTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/false);
	if (!TestTrue(TEXT("set-up: a possessed player"), Scene.IsUsable()))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer ? Scene.Writer->RunSlotName() : FString();
	const FString CharacterSlot = Scene.Writer ? Scene.Writer->CharacterSlotName() : FString();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();

	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Equipment->Equip(WithResidue(TEXT("Head_Helm"), 1000.0f), First, Second, Went);
	const TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle> Before = SlotSkillHandles(Scene.Character);

	// THE CASE: THE RESIDUE CLEARED, AS THE DOUBLE'S DEATH CLEARS IT.
	const int32 Cleared = Equipment->ClearResidueOnEveryWornItem();
	const TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle> AfterTheClear = SlotSkillHandles(Scene.Character);
	const int32 Kept = SlotsKeptTheirHandle(Before, AfterTheClear);

	// THE CONTROL: A DIFFERENT WEAPON PUT ON.
	Equipment->Equip(WithResidue(TEXT("Weapon_Whip"), 0.0f), First, Second, Went);
	const TMap<ECataclysmAbilitySlot, FGameplayAbilitySpecHandle> AfterTheWhip = SlotSkillHandles(Scene.Character);
	const int32 KeptByTheWhip = SlotsKeptTheirHandle(AfterTheClear, AfterTheWhip);

	AddInfo(FString::Printf(TEXT("RESIDUE CLEARED: %d worn items cleared; %d slot skills before, %d after the clear, %d of "
								 "them with the same handle; a whip put on: %d slot skills, %d with a handle from before"),
							Cleared, Before.Num(), AfterTheClear.Num(), Kept, AfterTheWhip.Num(), KeptByTheWhip));

	TestTrue(TEXT("set-up: the player's weapon granted slot skills"), Before.Num() > 1);
	TestTrue(TEXT("set-up: some worn residue was cleared, so the change of gear was announced"), Cleared > 0);
	TestEqual(TEXT("every slot skill is still granted after the clear"), AfterTheClear.Num(), Before.Num());
	TestEqual(TEXT("AND EVERY ONE KEEPS ITS SPEC HANDLE: NONE WAS TAKEN BACK AND GRANTED AGAIN"), Kept, Before.Num());
	TestTrue(TEXT("CONTROL: a different weapon grants slot skills"), AfterTheWhip.Num() > 0);
	TestEqual(TEXT("CONTROL: and grants them anew, under new handles"), KeptByTheWhip, 0);
	return true;
}

/**
 * Issue #3215, the owner's crash of 2026-12-08 as it happened: the player's own Strike waits for its swing, the swing
 * connects, and the blow kills the corrupted double, whose death clears the worn residue. The game goes on: the double
 * died of the blow, the Strike finished, and it is still granted under the handle it swung with. Prints "STRIKE KILLS
 * THE DOUBLE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmStrikeKillsTheDoubleTest,
	"Cataclysm.ConsumptionDouble.AStrikeWhoseBlowKillsTheDoubleFinishesAndKeepsItsGrant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmStrikeKillsTheDoubleTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDoubleHuntTest;
	using Effects = UCataclysmDungeonModifierEffects;

	FHuntScene Scene = MakeHuntScene(/*bWithADungeon=*/true);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Scene.IsUsable() && Scene.Mode && Scene.Writer))
	{
		if (Scene.World)
		{
			Scene.World->DestroyWorld(false);
		}
		return false;
	}
	ON_SCOPE_EXIT { Scene.World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FString RunSlot = Scene.Writer->RunSlotName();
	const FString CharacterSlot = Scene.Writer->CharacterSlotName();
	ON_SCOPE_EXIT { DeleteSlot(RunSlot); DeleteSlot(CharacterSlot); };
	ACataclysmDungeonGameMode* Mode = Scene.Mode;
	UCataclysmEquipmentComponent* Equipment = Scene.Character->GetEquipment();
	UAbilitySystemComponent* Abilities = Scene.Character->GetAbilitySystemComponent();

	if (!TestTrue(TEXT("set-up: the crossing marks"), CrossTheThreshold(Scene)) || !EnterFloor(*this, Mode, 2))
	{
		return false;
	}
	Beat(Mode, BeatsFor(Effects::CorruptedStalkerFirstFloorSeconds));
	ACataclysmConsumptionDoubleCharacter* Double = Mode->ConsumptionDoubleOnTheFloor();
	if (!TestNotNull(TEXT("set-up: the double came"), Double))
	{
		return false;
	}

	// THE PLAYER'S STRIKE, AND ITS HANDLE.
	UCataclysmStrikeSkill* Strike = nullptr;
	FGameplayAbilitySpecHandle StrikeHandle;
	for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
	{
		if (UCataclysmStrikeSkill* Each = Cast<UCataclysmStrikeSkill>(Spec.GetPrimaryInstance());
			Each && Each->Slot == ECataclysmAbilitySlot::BasicAttack)
		{
			Strike = Each;
			StrikeHandle = Spec.Handle;
		}
	}
	if (!TestNotNull(TEXT("set-up: the player's basic attack is a Strike"), Strike))
	{
		return false;
	}

	// THE DOUBLE JUST AHEAD OF THE PLAYER, ON ONE HEALTH, so the blow kills it; the player able to take its blows.
	Scene.Character->SetActorLocation(FVector::ZeroVector);
	Scene.Character->SetActorRotation(FRotator::ZeroRotator);
	Double->SetActorLocation(FVector(100.0f, 0.0f, 0.0f));
	Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000000.0f);
	Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000000.0f);
	if (UAbilitySystemComponent* Its = Double->GetAbilitySystemComponent())
	{
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	}
	const float WornBefore = Equipment->WornResidue();

	const bool bActivated = Abilities->TryActivateAbility(StrikeHandle);
	const bool bWaited = Strike->IsWaitingForTheSwingToConnect();
	for (int32 Step = 0; Step < 100 && Strike->IsWaitingForTheSwingToConnect(); ++Step)
	{
		CataclysmTestWorld::RunClock(Scene.World, 0.05f);
	}
	const bool bConnected = !Strike->IsWaitingForTheSwingToConnect();
	const bool bDoubleDied = !IsValid(Double) || UCataclysmSkillEffects::IsDead(Double);
	const FGameplayAbilitySpec* After = Abilities->FindAbilitySpecFromHandle(StrikeHandle);

	AddInfo(FString::Printf(TEXT("STRIKE KILLS THE DOUBLE: activated %s, waited for its swing %s, connected %s; the double "
								 "died %s; worn residue %.0f before, %.0f after; the Strike %s under its handle, active %s"),
							bActivated ? TEXT("yes") : TEXT("no"), bWaited ? TEXT("yes") : TEXT("no"),
							bConnected ? TEXT("yes") : TEXT("no"), bDoubleDied ? TEXT("yes") : TEXT("no"), WornBefore,
							Equipment->WornResidue(), After ? TEXT("is still granted") : TEXT("IS NOT GRANTED"),
							After && After->IsActive() ? TEXT("yes") : TEXT("no")));

	TestTrue(TEXT("set-up: the Strike was activated"), bActivated);
	TestTrue(TEXT("set-up: and waited for its swing, so the blow came from the timer"), bWaited);
	TestTrue(TEXT("set-up: the worn residue was past zero"), WornBefore > 0.0f);
	TestTrue(TEXT("the swing connected"), bConnected);
	TestTrue(TEXT("and its blow killed the double"), bDoubleDied);
	TestEqual(TEXT("whose death cleared the worn residue"), Equipment->WornResidue(), 0.0f);
	TestNotNull(TEXT("AND THE STRIKE IS STILL GRANTED UNDER THE HANDLE IT SWUNG WITH"), After);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
