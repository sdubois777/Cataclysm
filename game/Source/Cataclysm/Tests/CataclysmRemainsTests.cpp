// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBoneGiants.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
// For Living Bombs' contact reach, the owner's play test of 2026-11-27.
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
// For whether the controller counts a minion as in reach, the question it walks and swings by.
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmMarkerMaterialTest.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Tests/CataclysmTestRun.h"

/**
 * The Necromancer's remains, its Ossuary limb, the Abomination and the Bone Colossus: the Death finish's slice D
 * (2026-11-26), on the design the coordinating session approved that day.
 *
 * A REAL DEATH CHARACTER HOLDING REAL ROWS wherever a node's rows can be reached: a possessed player character, Death
 * chosen, nothing worn, level 60, its passive allocation set and its equipment refreshed, so `DT_PassiveEffects` as the
 * generator wrote it is what is tested (the shape `Cataclysm.DeathTrees.` uses). EXPECTED FIGURES ARE READ FROM THAT
 * TABLE (`RowValue`), not written here, as the owner asked (issue #2928). Lone Revenant's flag is slice B's and is not
 * on this branch, so its test grants the flag by hand to a bare holder.
 *
 * DEATHS ARE ANNOUNCED through the world's combat events, as a real death is, naming the creature and its killer; the
 * creature is not otherwise hurt. Every creature stands at least 2 m from every other unless a test needs it nearer.
 */
namespace CataclysmRemainsTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	constexpr float M = 100.0f;

	const FName Root(TEXT("Necromancer_basic_spine_000"));
	const FName BoneFuse(TEXT("Necromancer_basic_os_stem0"));
	const FName Gravefinder(TEXT("Necromancer_basic_os_stem1"));
	const FName RaisedOnBones(TEXT("Necromancer_basic_os_stem2"));
	const FName MantleOfBone(TEXT("Necromancer_basic_os_a0"));
	const FName GatheredRemains(TEXT("Necromancer_basic_os_a1"));
	const FName FallenAgain(TEXT("Necromancer_basic_os_a2"));
	const FName BoneBound(TEXT("Necromancer_basic_os_b0"));
	const FName PickedClean(TEXT("Necromancer_basic_os_b1"));
	const FName TwoFromOne(TEXT("Necromancer_basic_os_b2"));
	const FName Festering(TEXT("Necromancer_basic_os_c0"));
	const FName GraveSpores(TEXT("Necromancer_basic_os_c1"));
	const FName GraveRobber(TEXT("Necromancer_keystone_os_kB"));
	const FName PlaguePit(TEXT("Necromancer_keystone_os_kC"));
	const FName ManyMadeOne(TEXT("Necromancer_basic_lg_d0"));
	const FName FirstRite(TEXT("Necromancer_capstone_25"));
	/** The Second Rite: option 2 is Living Bombs. */
	const FName SecondRite(TEXT("Necromancer_capstone_50"));
	const FName FinalRite(TEXT("Necromancer_capstone_200"));

	/** One row's `ValuePerPoint` in the shipped effect table, or -1 when the row is missing. */
	float RowValue(const TCHAR* RowName)
	{
		const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
		const FCataclysmPassiveEffectRow* Row =
			Effects ? Effects->FindRow<FCataclysmPassiveEffectRow>(FName(RowName), TEXT("remains test")) : nullptr;
		return Row ? Row->ValuePerPoint : -1.0f;
	}

	/** A Death character standing at the origin, its tables and pools reachable. */
	struct FRemainsNecromancer
	{
		bool Make(FAutomationTestBase& Test, UWorld* InWorld)
		{
			World = InWorld;
			ACataclysmPlayerState* SpawnedState = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!SpawnedState || !Controller || !Character)
			{
				Test.AddError(TEXT("set-up: a possessed player could not be built"));
				return false;
			}
			Controller->SetPlayerState(SpawnedState);
			Controller->Possess(Character);
			State = Character->GetPlayerState<ACataclysmPlayerState>();
			Equipment = Character->GetEquipment();
			System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
			Events = UCataclysmCombatEvents::In(World);
			if (!Test.TestNotNull(TEXT("set-up: the player state"), State)
				|| !Test.TestNotNull(TEXT("set-up: equipment"), Equipment)
				|| !Test.TestNotNull(TEXT("set-up: the ability system"), System)
				|| !Test.TestNotNull(TEXT("set-up: the combat events"), Events))
			{
				return false;
			}
			State->SetCreationChoice(FName(TEXT("Staff")), FName(TEXT("Death")));
			// THE STARTING WEAPON TAKEN OFF, for the reason `Cataclysm.DeathTrees.` gives: it was made before Death was
			// chosen. With nothing worn the creation type is what the character carries.
			Equipment->UnequipEverything();
			State->SetLevelAndExperience(60, 0);
			Equipment->RefreshAttributes(System);
			return Test.TestTrue(TEXT("set-up: a Death character reaches the Necromancer tree"),
								 State->ReachableTrees().Contains(TEXT("Necromancer")));
		}

		/** The starting node and these nodes, with an optional capstone option chosen. */
		void Hold(const TMap<FName, int32>& Nodes, FName Capstone = NAME_None, int32 Option = 0)
		{
			FCataclysmPassiveAllocation Allocation;
			Allocation.Add(Root, 1);
			for (const TPair<FName, int32>& Node : Nodes)
			{
				Allocation.Add(Node.Key, Node.Value);
			}
			if (!Capstone.IsNone())
			{
				Allocation.Add(Capstone, 1);
				Allocation.SetChosenOption(Capstone, Option);
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
		}

		float Fervour() const
		{
			return System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
		}

		float Health() const
		{
			return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		float MaximumHealth() const
		{
			return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		}

		/** Announce `Victim`'s death, killed by `Killer` (the character when null). */
		void Kill(AActor* Victim, AActor* Killer = nullptr) const
		{
			FCataclysmDeathNotice Notice;
			Notice.Victim = Victim;
			Notice.Killer = Killer ? Killer : Character;
			Notice.KillingCauser = Notice.Killer;
			Notice.Location = Victim->GetActorLocation();
			Events->OnDeath.Broadcast(Notice);
		}

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		ACataclysmPlayerState* State = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmCombatEvents* Events = nullptr;
	};

	/** A skill of the Heavy slot granted to `Player`'s character with these shape parameters, at level 1. */
	UCataclysmStrikeSkill* GrantRemainsSwing(const FRemainsNecromancer& Player, const TCHAR* Shape)
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Swing)
		{
			Swing->SkillName = TEXT("A remains test swing");
			Swing->Params = UCataclysmSkillShapes::ParseParams(Shape);
		}
		return Swing;
	}

	ACataclysmEnemyCharacter* RemainsCreatureAt(UWorld* World, const FVector& Where)
	{
		return World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
	}

	float RemainsHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	float RemainsMaximumHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	}

	TArray<ACataclysmRemainsMarker*> RemainsInWorld(UWorld* World)
	{
		TArray<ACataclysmRemainsMarker*> Found;
		for (TActorIterator<ACataclysmRemainsMarker> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	bool RemainsCarries(const AActor* Actor, const TCHAR* TagName)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(TagName), /*ErrorIfNotFound=*/false);
		return Its && Tag.IsValid() && Its->HasMatchingGameplayTag(Tag);
	}

	/** Pins the roll `UCataclysmRemains` makes, and puts it back. */
	struct FRemainsPinnedRoll
	{
		explicit FRemainsPinnedRoll(float Roll) { UCataclysmRemains::PinnedRollForTests = Roll; }
		~FRemainsPinnedRoll() { UCataclysmRemains::PinnedRollForTests = -1.0f; }
	};

	/** Pins the roll a status row makes against its chance (`Cataclysm.StatusRoll`), and puts it back. */
	struct FRemainsPinnedStatusRoll
	{
		explicit FRemainsPinnedStatusRoll(float Roll)
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.StatusRoll"));
			if (Variable)
			{
				Variable->Set(Roll, ECVF_SetByConsole);
			}
		}
		~FRemainsPinnedStatusRoll()
		{
			if (Variable)
			{
				Variable->Set(-1.0f, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};

	/** Counts one action event raised on an ability system while it lives. */
	struct FRemainsEventCount
	{
		FRemainsEventCount(UCataclysmAbilitySystemComponent* InSystem, const TCHAR* InEvent)
			: System(InSystem)
			, Event(InEvent)
		{
			Handle = System->OnActionEvent.AddLambda([this](FName Raised) { Count += Raised == Event ? 1 : 0; });
		}
		~FRemainsEventCount() { System->OnActionEvent.Remove(Handle); }
		UCataclysmAbilitySystemComponent* System = nullptr;
		FName Event;
		int32 Count = 0;
		FDelegateHandle Handle;
	};
}

// ==========================================================================
// Bone Fuse and Gathered Remains
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsBoneFuseTest,
	"Cataclysm.Remains.BoneFuseLeavesRemainsOfAnEnemysDeathThatOnlyItsHolderOwnsAndSees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Bone Fuse's real row: an enemy's death leaves remains where it fell, left for the character, owned by it, its disc
 * seen by its owner only, recording the creature's maximum health, rarity and kind, lasting `BaseSeconds`; the HUD
 * names it for its owner. CONTROLS: the same death with the starting node alone leaves none, and a minion of the
 * character's own dying leaves none (it is not an enemy).
 */
bool FCataclysmRemainsBoneFuseTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	ACataclysmEnemyCharacter* Second = RemainsCreatureAt(World, FVector(3 * M, 3 * M, 0));
	ACataclysmMinion* Own = ACataclysmMinion::Spawn(Player.Character, FVector(-3 * M, 0, 0), 60.0f, false, TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: two creatures"), First) || !TestNotNull(TEXT("set-up"), Second)
		|| !TestNotNull(TEXT("set-up: a minion"), Own))
	{
		return false;
	}

	Player.Hold({});
	Player.Kill(First);
	const int32 WithoutBoneFuse = RemainsInWorld(World).Num();

	Player.Hold({{BoneFuse, 1}});
	Player.Kill(Own);
	const int32 AfterOwnMinion = RemainsInWorld(World).Num();
	Player.Kill(Second);
	const TArray<ACataclysmRemainsMarker*> Left = RemainsInWorld(World);

	TestEqual(TEXT("CONTROL: with the starting node alone an enemy's death leaves no remains"), WithoutBoneFuse, 0);
	TestEqual(TEXT("CONTROL: with Bone Fuse a minion of the character's own leaves none here"), AfterOwnMinion, 0);
	if (!TestEqual(TEXT("with Bone Fuse an enemy's death leaves one remains"), Left.Num(), 1))
	{
		return false;
	}
	const ACataclysmRemainsMarker* Remains = Left[0];
	TestEqual(TEXT("left for the character"), Remains->LeftFor.Get(), static_cast<AActor*>(Player.Character));
	TestEqual(TEXT("owned by it"), Remains->GetOwner(), static_cast<AActor*>(Player.Character));
	TestTrue(TEXT("its disc is seen by its owner only"), Remains->Disc && Remains->Disc->bOnlyOwnerSee);
	TestTrue(TEXT("where the creature fell"),
			 FVector::Dist2D(Remains->GetActorLocation(), Second->GetActorLocation()) < 1.0f);
	TestEqual(TEXT("recording its maximum health"), Remains->MaximumHealth, RemainsMaximumHealthOf(Second), 0.01f);
	TestEqual(TEXT("its rarity"), Remains->RarityStep, Second->RarityStep);
	TestEqual(TEXT("and its kind"), Remains->Kind, Second->ArchetypeRow);
	TestEqual(TEXT("lasting Bone Fuse's 10 seconds"), Remains->GetLifeSpan(), ACataclysmRemainsMarker::BaseSeconds, 0.01f);

	TArray<ACataclysmRemainsMarker*> Named;
	UCataclysmRemains::RemainsToName(Player.Character, FVector::ZeroVector, 20 * M, Named);
	TestEqual(TEXT("the HUD names it for its owner"), Named.Num(), 1);
	UCataclysmRemains::RemainsToName(Second, FVector::ZeroVector, 20 * M, Named);
	TestEqual(TEXT("and for nobody else"), Named.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsGatheredTest,
	"Cataclysm.Remains.GatheredRemainsLengthensTheirLifeByItsRowsAndTheyAreGoneWhenItEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Gathered Remains' real row at 8 points: remains last `BaseSeconds` times one and the row's 25% a point, 30 seconds.
 * They are there just before that and gone just after. CONTROL: with Bone Fuse alone, 10.
 */
bool FCataclysmRemainsGatheredTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	ACataclysmEnemyCharacter* Second = RemainsCreatureAt(World, FVector(3 * M, 3 * M, 0));
	const float PerPoint = RowValue(TEXT("Necromancer_basic_os_a1#1"));
	if (!TestNotNull(TEXT("set-up: creatures"), First) || !TestNotNull(TEXT("set-up"), Second)
		|| !TestTrue(TEXT("set-up: Gathered Remains' row"), PerPoint > 0.0f))
	{
		return false;
	}

	Player.Hold({{BoneFuse, 1}});
	Player.Kill(First);
	TArray<ACataclysmRemainsMarker*> Left = RemainsInWorld(World);
	const float Plain = Left.Num() == 1 ? Left[0]->GetLifeSpan() : -1.0f;
	for (ACataclysmRemainsMarker* One : Left)
	{
		One->Destroy();
	}

	Player.Hold({{BoneFuse, 1}, {GatheredRemains, 8}});
	Player.Kill(Second);
	Left = RemainsInWorld(World);
	if (!TestEqual(TEXT("one remains"), Left.Num(), 1))
	{
		return false;
	}
	const float Expected = ACataclysmRemainsMarker::BaseSeconds * (1.0f + PerPoint * 8.0f / 100.0f);
	TestEqual(TEXT("CONTROL: with Bone Fuse alone they last 10 seconds"), Plain, ACataclysmRemainsMarker::BaseSeconds, 0.01f);
	TestEqual(TEXT("with 8 points of Gathered Remains, three times as long (30)"), Left[0]->GetLifeSpan(), Expected, 0.01f);
	TestEqual(TEXT("which is the sentence's 30 seconds"), Expected, 30.0f, 0.01f);

	CataclysmTestWorld::RunClock(World, Expected - 0.5f);
	TestEqual(TEXT("still there half a second before it ends"), RemainsInWorld(World).Num(), 1);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("and gone half a second after"), RemainsInWorld(World).Num(), 0);
	return true;
}

// ==========================================================================
// Raising on remains
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsRaiseTest,
	"Cataclysm.Remains.AMinionRaisedOnOwnRemainsWithinGravefindersReachGainsRaisedOnBonesAndFervour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Gravefinder at 2 points chooses the nearest of the character's own remains within 2 m of where a minion rises, and
 * no other's; a minion raised on them carries `Minion.RaisedOnRemains`, its health raised by Raised on Bones' real
 * rows at 6 points; the remains are consumed; Bone Fuse's real row pays its Fervour, and Grave Robber, which paid 5 more
 * until the tree edit of 2026-12-21, pays none and leaves a minion on a Common creature's remains as it is.
 * CONTROLS: remains 2.5 m off and another player's remains 0.5 m off are not chosen; before the raise the minion has
 * no tag.
 */
bool FCataclysmRemainsRaiseTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({{BoneFuse, 1}, {Gravefinder, 2}, {RaisedOnBones, 6}, {GraveRobber, 1}});
	const float FuseFervour = RowValue(TEXT("Necromancer_basic_os_stem0#2"));
	const float BonesPercent = RowValue(TEXT("Necromancer_basic_os_stem2#2"));
	ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(8 * M, 8 * M, 0));
	if (!TestNotNull(TEXT("set-up: a creature"), Dead) || !TestTrue(TEXT("set-up: the rows"), FuseFervour > 0.0f
			&& BonesPercent > 0.0f))
	{
		return false;
	}

	const FVector Rise(0, 5 * M, 0);
	ACataclysmRemainsMarker* Near = UCataclysmRemains::LeaveFor(Player.Character, Dead, Rise + FVector(1.5f * M, 0, 0));
	ACataclysmRemainsMarker* Far = UCataclysmRemains::LeaveFor(Player.Character, Dead, Rise + FVector(-2.5f * M, 0, 0));
	ACataclysmRemainsMarker* Foreign = UCataclysmRemains::LeaveFor(Player.Character, Dead, Rise + FVector(0, 0.5f * M, 0));
	if (!TestNotNull(TEXT("set-up: near"), Near) || !TestNotNull(TEXT("set-up: far"), Far)
		|| !TestNotNull(TEXT("set-up: foreign"), Foreign))
	{
		return false;
	}
	Foreign->LeftFor = Dead;

	TestEqual(TEXT("Gravefinder chooses the own remains 1.5 m off, not the other's at 0.5 or its own at 2.5"),
			  UCataclysmRemains::ChooseToRaiseOn(Player.Character, Rise), Near);

	ACataclysmMinion* Raised = ACataclysmMinion::Spawn(Player.Character, Near->GetActorLocation(), 60.0f, false,
													   TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: an Imp"), Raised))
	{
		return false;
	}
	const FGameplayTagContainer Before = Raised->TypeTags;
	const float HealthBefore = RemainsMaximumHealthOf(Raised);
	const float Without = UCataclysmCommand::SummonerMultiplierFor(Player.Character, TEXT("minion_health"), Before);
	const float FervourBefore = Player.Fervour();

	const bool bConsumed = UCataclysmRemains::RaiseOn(Player.Character, Raised, Near);

	TestFalse(TEXT("CONTROL: before the raise the Imp has no Raised on Remains tag"),
			  Before.HasTagExact(UCataclysmRemains::RaisedOnRemainsTag()));
	TestTrue(TEXT("raised on them, it carries the tag"),
			 Raised->TypeTags.HasTagExact(UCataclysmRemains::RaisedOnRemainsTag()));
	TestTrue(TEXT("and the remains are consumed"), bConsumed && !IsValid(Near));
	TestTrue(TEXT("CONTROL: the remains not chosen are still there"), IsValid(Far) && IsValid(Foreign));
	TestEqual(TEXT("its health raised by Raised on Bones' 6 points of 5% increased"),
			  RemainsMaximumHealthOf(Raised), HealthBefore * (Without + BonesPercent * 6.0f / 100.0f) / Without, 0.5f);
	TestEqual(TEXT("and Bone Fuse's Fervour paid, 3, with none for Grave Robber"), Player.Fervour() - FervourBefore,
			  FuseFervour, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsTwoFromOneTest,
	"Cataclysm.Remains.TwoFromOneKeepsTheRemainsOnItsRollAndBoneBoundLowersTheReserve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two From One's real row at 8 points (32%): a roll below the chance keeps the remains; at the chance they are
 * consumed. Bone-Bound's real row at 8 points: a reserve of 10 raised on remains is 10 less 32%. CONTROL: without
 * Two From One a winning roll still consumes them, and without Bone-Bound the reserve is unchanged.
 */
bool FCataclysmRemainsTwoFromOneTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(8 * M, 8 * M, 0));
	const float Chance = RowValue(TEXT("Necromancer_basic_os_b2#1")) * 8.0f;
	const float Less = RowValue(TEXT("Necromancer_basic_os_b0#1")) * 8.0f;
	if (!TestNotNull(TEXT("set-up: a creature"), Dead) || !TestTrue(TEXT("set-up: the rows"), Chance > 0 && Less > 0))
	{
		return false;
	}
	const auto RaiseOne = [&Player, Dead]()
	{
		ACataclysmRemainsMarker* Remains = UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(0, 3 * M, 0), true);
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(0, 3 * M, 0), 60.0f, false,
														TEXT("Imp"));
		return UCataclysmRemains::RaiseOn(Player.Character, Imp, Remains);
	};

	Player.Hold({});
	bool bControlConsumed = false;
	{
		FRemainsPinnedRoll Pinned(0.0f);
		bControlConsumed = RaiseOne();
	}
	const float PlainReserve = UCataclysmRemains::ReserveOnRemains(Player.Character, 10.0f);

	Player.Hold({{TwoFromOne, 8}, {BoneBound, 8}});
	bool bKept = false;
	bool bAtTheChance = false;
	{
		FRemainsPinnedRoll Pinned(Chance - 1.0f);
		bKept = !RaiseOne();
	}
	{
		FRemainsPinnedRoll Pinned(Chance);
		bAtTheChance = RaiseOne();
	}

	TestTrue(TEXT("CONTROL: without Two From One a raise consumes its remains"), bControlConsumed);
	TestTrue(TEXT("with 8 points a roll below 32 keeps them"), bKept);
	TestTrue(TEXT("and a roll of 32 consumes them"), bAtTheChance);
	TestEqual(TEXT("CONTROL: without Bone-Bound a reserve of 10 stays 10"), PlainReserve, 10.0f, 0.001f);
	TestEqual(TEXT("with 8 points of Bone-Bound it is 32% less"),
			  UCataclysmRemains::ReserveOnRemains(Player.Character, 10.0f), 10.0f * (1.0f - Less / 100.0f), 0.001f);
	return true;
}

// ==========================================================================
// Detonating remains
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsMantleTest,
	"Cataclysm.Remains.MantleOfBoneDetonatesOwnRemainsInsideASkillsAreaForAShareOfTheirCreaturesHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Mantle of Bone's and Festering's real rows at 12 and 8 points: a detonation deals 6% and 2% of the creature's maximum
 * health (Festering's own share is the tree edit's of 2026-12-21), 16% more for each ailment it died with; only the character's own remains inside the area go off; an enemy within 3 m
 * of them is struck and one 4 m off is not; the remains are consumed and Picked Clean's event is raised. CONTROLS: the
 * same area with the starting node alone detonates nothing; another player's remains inside it stay.
 */
bool FCataclysmRemainsMantleTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(-8 * M, 8 * M, 0));
	ACataclysmEnemyCharacter* Within = RemainsCreatureAt(World, FVector(10 * M, 2.5f * M, 0));
	ACataclysmEnemyCharacter* Beyond = RemainsCreatureAt(World, FVector(10 * M, -4 * M, 0));
	// 0.5% A POINT SINCE THE "EVERY POINT PAYS" BATCH (2026-12-20), where it was 1% for every 2 points: 6% at 12 either way.
	const float PerPoint = RowValue(TEXT("Necromancer_basic_os_a0#2"));
	const float PerAilment = RowValue(TEXT("Necromancer_basic_os_c0#1")) * 8.0f;
	const float FesteringPerPoint = RowValue(TEXT("Necromancer_basic_os_c0#3"));
	if (!TestNotNull(TEXT("set-up: creatures"), Dead) || !TestNotNull(TEXT("set-up"), Within)
		|| !TestNotNull(TEXT("set-up"), Beyond) || !TestTrue(TEXT("set-up: the rows"), PerPoint > 0 && PerAilment > 0 && FesteringPerPoint > 0))
	{
		return false;
	}
	const auto Everything = [](const AActor&) { return true; };

	ACataclysmRemainsMarker* Own = UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(10 * M, 0, 0), true);
	ACataclysmRemainsMarker* Foreign = UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(12 * M, 0, 0), true);
	if (!TestNotNull(TEXT("set-up: own"), Own) || !TestNotNull(TEXT("set-up: foreign"), Foreign))
	{
		return false;
	}
	Foreign->LeftFor = Dead;
	Own->Ailments.AddDefaulted(2);

	Player.Hold({});
	const int32 Plain = UCataclysmRemains::DetonateWhere(Player.Character, Everything);

	Player.Hold({{MantleOfBone, 12}, {Festering, 8}});
	const float Expected = Own->MaximumHealth * (PerPoint * 12.0f + FesteringPerPoint * 8.0f) / 100.0f
		* (1.0f + PerAilment * 2.0f / 100.0f);
	const float Stated = UCataclysmRemains::DetonationDamage(Player.Character, Own);
	const float WithinBefore = RemainsHealthOf(Within);
	const float BeyondBefore = RemainsHealthOf(Beyond);
	FRemainsEventCount Consumed(Player.System, TEXT("remains_consumed"));
	const int32 Detonated = UCataclysmRemains::DetonateWhere(Player.Character, Everything);

	TestEqual(TEXT("CONTROL: without Mantle of Bone nothing is detonated"), Plain, 0);
	TestEqual(TEXT("a detonation deals 6% and 2% of the creature's maximum health, 16% more for each of its two ailments"),
			  Stated, Expected, 0.01f);
	TestEqual(TEXT("with Mantle of Bone the character's own remains go off, and only they"), Detonated, 1);
	TestFalse(TEXT("they are consumed"), IsValid(Own));
	TestTrue(TEXT("CONTROL: another player's remains inside the area stay"), IsValid(Foreign));
	TestEqual(TEXT("and Picked Clean's event is raised once"), Consumed.Count, 1);
	TestTrue(TEXT("an enemy 2.5 m from them is struck"), RemainsHealthOf(Within) < WithinBefore);
	TestEqual(TEXT("CONTROL: one 4 m from them is not"), RemainsHealthOf(Beyond), BeyondBefore, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsArmourTest,
	"Cataclysm.Remains.MantleOfBonesArmourCountsOwnRemainsWithinSixMetresUpToTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Mantle of Bone's armour row at 12 points, on the scale `remains_in_reach`: 0.5% increased armour a point for each of
 * the character's own remains within 6 m, up to 10 -- since the "every point pays" batch (2026-12-20), where it was a
 * row of 1% for every 2 points. Three within 6 m add 18%; eleven add 60%, the cap.
 * CONTROLS: none near adds nothing; remains 7 m off and another player's within 6 m add nothing.
 */
bool FCataclysmRemainsArmourTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(-20 * M, 20 * M, 0));
	const float PerPoint = RowValue(TEXT("Necromancer_basic_os_a0#3"));
	if (!TestNotNull(TEXT("set-up: a creature"), Dead) || !TestTrue(TEXT("set-up: the armour row"), PerPoint > 0.0f))
	{
		return false;
	}
	Player.Hold({{MantleOfBone, 12}});
	const auto Armour = [&Player]()
	{
		return Player.System->IncreasesForStat(FName(TEXT("armor")), FGameplayTagContainer());
	};

	const float None = Armour();
	UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(7 * M, 0, 0), true);
	ACataclysmRemainsMarker* Foreign = UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(0, 1 * M, 0), true);
	if (!TestNotNull(TEXT("set-up: foreign"), Foreign))
	{
		return false;
	}
	Foreign->LeftFor = Dead;
	const float NoneNear = Armour();
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(2 * M, Index * M, 0), true);
	}
	const float Three = Armour();
	for (int32 Index = 0; Index < 8; ++Index)
	{
		UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(-2 * M, Index * 0.5f * M, 0), true);
	}
	const float Eleven = Armour();

	TestEqual(TEXT("CONTROL: remains 7 m off and another player's add nothing"), NoneNear, None, 0.0001f);
	TestEqual(TEXT("three own remains within 6 m add 12 points of 0.5% each, 18%"), Three - None,
			  PerPoint * 12.0f * 3.0f / 100.0f, 0.0001f);
	TestEqual(TEXT("eleven add only ten's worth, 60%"), Eleven - None, PerPoint * 12.0f * 10.0f / 100.0f, 0.0001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsPlaguePitTest,
	"Cataclysm.Remains.PlaguePitPassesTheAilmentsTheirCreatureDiedWithAndGraveSporesInflictsNecrosis",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Remains record a Necrosis the creature died carrying, with its seconds left. Plague Pit's real row passes it to an
 * enemy the detonation strikes; Grave Spores' real row at 6 points, its status roll pinned at nought, inflicts
 * Necrosis on each enemy struck BY A BLAST THAT DEALT IT MORE THAN NOUGHT, as every row applying an ailment does since
 * the owner's ruling of 2026-11-26: a blast of a fifth of the struck creature's maximum health and one of a twentieth
 * both inflict it. Until that ruling the second, below a tenth, inflicted none (#917). CONTROLS: with Mantle of Bone
 * alone the enemy struck carries no Necrosis; Grave Spores with its roll pinned at 99 inflicts none; and pinned at
 * nought, `remains_detonation_hit` RAISED BY HAND CARRYING NOUGHT inflicts none. By hand because a blast that deals
 * nought raises no event at all, so a control through `Detonate` could not fail; a counting row on the same event
 * proves the event was heard, so only the rule can refuse the Necrosis.
 */
bool FCataclysmRemainsPlaguePitTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	const FCataclysmAilmentKind* Necrosis = UCataclysmAilments::KindNamed(TEXT("Necrosis"));
	ACataclysmEnemyCharacter* Dying = RemainsCreatureAt(World, FVector(-8 * M, 8 * M, 0));
	if (!TestNotNull(TEXT("set-up: Necrosis"), Necrosis) || !TestNotNull(TEXT("set-up: a creature"), Dying))
	{
		return false;
	}
	UCataclysmAilments::Apply(Player.Character, Dying, *Necrosis, UCataclysmAilments::NormalMagnitude);
	const auto LeaveAt = [&Player, Dying](const FVector& Where)
	{
		return UCataclysmRemains::LeaveFor(Player.Character, Dying, Where, true);
	};
	ACataclysmRemainsMarker* Recorded = LeaveAt(FVector(0, 30 * M, 0));
	if (!TestNotNull(TEXT("set-up: remains"), Recorded))
	{
		return false;
	}
	const FCataclysmRemainsAilment* Held = Recorded->Ailments.FindByPredicate(
		[](const FCataclysmRemainsAilment& One) { return One.Ailment == TEXT("Necrosis"); });
	if (!TestNotNull(TEXT("the remains record the Necrosis the creature died with"), Held))
	{
		return false;
	}
	TestTrue(TEXT("with seconds left and what it dealt a second"), Held->SecondsLeft > 0.0f && Held->DamagePerSecond > 0.0f);

	const auto StruckCarriesNecrosis = [&](const FVector& Where)
	{
		ACataclysmEnemyCharacter* Struck = RemainsCreatureAt(World, Where + FVector(1.5f * M, 0, 0));
		ACataclysmRemainsMarker* Remains = LeaveAt(Where);
		UCataclysmRemains::Detonate(Player.Character, Remains);
		return RemainsCarries(Struck, TEXT("Keyword.DoT.Necrosis"));
	};

	Player.Hold({{MantleOfBone, 2}});
	const bool bPlain = StruckCarriesNecrosis(FVector(10 * M, 0, 0));
	Player.Hold({{MantleOfBone, 2}, {PlaguePit, 1}});
	const bool bPassed = StruckCarriesNecrosis(FVector(10 * M, 10 * M, 0));

	// GRAVE SPORES ON REMAINS WHOSE CREATURE DIED CARRYING NOTHING: a large one, twenty times an ordinary creature's
	// health, whose blast is a fifth of the struck creature's; and a smaller one, five times, whose blast is a twentieth.
	const float Ordinary = RemainsMaximumHealthOf(Dying);
	const auto CleanOf = [&](const FVector& Where, float Times)
	{
		ACataclysmEnemyCharacter* Clean = RemainsCreatureAt(World, Where);
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Clean))
		{
			// THE MAXIMUM FIRST: health is held to it.
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Ordinary * Times);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Ordinary * Times);
		}
		return Clean;
	};
	ACataclysmEnemyCharacter* Large = CleanOf(FVector(-8 * M, -8 * M, 0), 20.0f);
	ACataclysmEnemyCharacter* Smaller = CleanOf(FVector(-8 * M, -16 * M, 0), 5.0f);
	float Share = 0.0f;
	const auto SporesStrike = [&](ACataclysmEnemyCharacter* Dead, const FVector& Where, float Roll)
	{
		FRemainsPinnedStatusRoll Pinned(Roll);
		ACataclysmEnemyCharacter* Struck = RemainsCreatureAt(World, Where + FVector(1.5f * M, 0, 0));
		const float Before = RemainsHealthOf(Struck);
		ACataclysmRemainsMarker* Remains = UCataclysmRemains::LeaveFor(Player.Character, Dead, Where, true);
		UCataclysmRemains::Detonate(Player.Character, Remains);
		const float Maximum = RemainsMaximumHealthOf(Struck);
		Share = Maximum > 0.0f ? (Before - RemainsHealthOf(Struck)) / Maximum : 0.0f;
		return RemainsCarries(Struck, TEXT("Keyword.DoT.Necrosis"));
	};
	Player.Hold({{MantleOfBone, 2}, {GraveSpores, 6}});
	const bool bSporesMiss = SporesStrike(Large, FVector(-10 * M, 0, 0), 99.0f);
	const bool bSporesHit = SporesStrike(Large, FVector(-10 * M, 10 * M, 0), 0.0f);
	const float LargeShare = Share;
	const bool bSporesSmall = SporesStrike(Smaller, FVector(-10 * M, 20 * M, 0), 0.0f);
	const float SmallShare = Share;
	AddInfo(FString::Printf(TEXT("GRAVE SPORES: the large remains' blast took %.3f of the struck creature's maximum health, "
								 "the smaller remains' %.3f"), LargeShare, SmallShare));

	// THE CONTROL: THE EVENT RAISED BY HAND CARRYING NOUGHT, beside Grave Spores' real row, its roll still pinned at
	// nought. A counting row on the same event is added to the rows the allocation wrote, so the event is shown heard.
	const FName DetonationsHeard(TEXT("Test:count:remains_detonation_hit"));
	FCataclysmPoolAction CountDetonations;
	CountDetonations.Event = FName(TEXT("remains_detonation_hit"));
	CountDetonations.StackKey = DetonationsHeard;
	CountDetonations.StackSeconds = 60.0f;
	CountDetonations.StackCap = 10;
	CountDetonations.TriggerKey = DetonationsHeard;
	TArray<FCataclysmPoolAction> WithCount = Player.System->GetPoolActions();
	const int32 RowsWritten = WithCount.Num();
	WithCount.Add(CountDetonations);
	Player.System->SetPoolActions(MoveTemp(WithCount));
	ACataclysmEnemyCharacter* Untouched = RemainsCreatureAt(World, FVector(-10 * M, 30 * M, 0));
	// A SECOND ON, so no wait a row's trigger keeps after the strikes above can be what refuses the Necrosis. The row's
	// Trigger Cooldown cell is 0 in `PassiveEffects.csv`; this does not lean on that.
	World->TimeSeconds += 1.0f;
	bool bNoughtInflicts = true;
	{
		FRemainsPinnedStatusRoll Pinned(0.0f);
		Player.System->ActOnEvent(FName(TEXT("remains_detonation_hit")), /*EventTags=*/nullptr, /*EventAmount=*/0.0f,
								  /*bLanded=*/true, Untouched);
		bNoughtInflicts = RemainsCarries(Untouched, TEXT("Keyword.DoT.Necrosis"));
	}

	TestFalse(TEXT("CONTROL: with Mantle of Bone alone the enemy struck carries no Necrosis"), bPlain);
	TestTrue(TEXT("with Plague Pit it carries the Necrosis the creature died with"), bPassed);
	TestFalse(TEXT("CONTROL: Grave Spores' roll pinned at 99 inflicts none"), bSporesMiss);
	TestTrue(TEXT("set-up: the large remains' blast is at least a tenth of the struck creature's maximum health"),
			 LargeShare >= 0.1f);
	TestTrue(TEXT("and pinned at nought it inflicts Necrosis"), bSporesHit);
	TestTrue(TEXT("set-up: the smaller remains' blast is above nought and below a tenth"),
			 SmallShare > 0.0f && SmallShare < 0.1f);
	TestTrue(TEXT("and pinned at nought a blast below a tenth inflicts Necrosis too, since 2026-11-26"), bSporesSmall);
	TestTrue(TEXT("control set-up: the allocation wrote rows to add the counting row to"), RowsWritten > 0);
	TestEqual(TEXT("control set-up: remains_detonation_hit carrying nought was heard"),
			  Player.System->OwnStacksHeld(DetonationsHeard), 1);
	TestFalse(TEXT("CONTROL: pinned at nought, remains_detonation_hit carrying nought inflicts none"), bNoughtInflicts);
	return true;
}

// ==========================================================================
// Plague Pit passes an ailment that deals no damage as a plain application
// ==========================================================================

/**
 * THE FOUR TESTS BELOW, the coordinating session's ruling of 2026-12-03: Plague Pit passes an ailment that deals no
 * damage at a magnitude of one, a plain application, for the seconds its creature's had left. Until then it passed
 * `UCataclysmAilments::NormalMagnitude`, which is 100, so a passed Cripple slowed by 80% for 37.5 times its seconds,
 * a Weaken took 80%, a Shred stated 1000 and took the whole resistance, and Weaken, Madness and Shred ignored the
 * seconds and ran their rows' durations times their magnitudes.
 *
 * THE REMAINS' RECORD IS WRITTEN BY HAND: one ailment with 2 seconds left, a figure no row's own duration is and no
 * reading at a magnitude of 100 gives, so a reading of the row's duration or of the old magnitude cannot pass. That the
 * record is taken from the creature at its death is `PlaguePitPassesTheAilmentsTheirCreatureDiedWith...`'s.
 *
 * TWO CONTROLS IN EACH. Without Plague Pit the enemy struck carries nothing (the pass is Plague Pit's). And the same
 * ailment laid by hand at a magnitude of 100 for the same 2 seconds, on another creature, read the same way: so each
 * reading is shown to tell a magnitude of one from a magnitude of 100.
 */
namespace CataclysmRemainsTest
{
	constexpr float PassedSecondsLeft = 2.0f;

	/** What one ailment left on a creature: whether it carries it, what the running application stated (or -1), and the
	 *  longest time left on anything granting it. */
	struct FPassedReading
	{
		bool bCarries = false;
		float Stated = -1.0f;
		float Seconds = 0.0f;
	};

	FPassedReading PassedReadingOf(const AActor* Actor, const FCataclysmAilmentKind& Kind)
	{
		FPassedReading Reading;
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(Kind.TagName), /*ErrorIfNotFound=*/false);
		if (!Its || !Tag.IsValid())
		{
			return Reading;
		}
		Reading.bCarries = Its->HasMatchingGameplayTag(Tag);
		const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
		for (const float Seconds : Its->GetActiveEffectsTimeRemaining(Query))
		{
			Reading.Seconds = FMath::Max(Reading.Seconds, Seconds);
		}
		for (const FActiveGameplayEffectHandle& Handle : Its->GetActiveEffects(Query))
		{
			if (const FActiveGameplayEffect* Active = Its->GetActiveGameplayEffect(Handle))
			{
				Reading.Stated = FMath::Max(Reading.Stated, Active->Spec.GetSetByCallerMagnitude(
					FName(UCataclysmSkillEffects::StatedMagnitudeDataName), /*WarnIfNotFound=*/false, -1.0f));
			}
		}
		return Reading;
	}

	/** The three creatures one Plague Pit test reads, and what the ailment left on each. */
	struct FPlaguePitPass
	{
		ACataclysmEnemyCharacter* Passed = nullptr;
		ACataclysmEnemyCharacter* Unheld = nullptr;
		ACataclysmEnemyCharacter* AtAHundred = nullptr;
		FPassedReading OnPassed;
		FPassedReading OnUnheld;
		FPassedReading OnAtAHundred;
	};

	/**
	 * Remains holding `Kind` with `PassedSecondsLeft` detonated beside a fresh creature, with Mantle of Bone alone and
	 * then with Plague Pit too; and the same ailment laid by hand at `NormalMagnitude` for the same seconds on a third.
	 * `Prepare` runs on each of the three before anything touches it. False when the scene could not be built.
	 */
	bool PassThroughPlaguePit(FAutomationTestBase& Test, UWorld* World, FRemainsNecromancer& Player,
							  const FCataclysmAilmentKind& Kind, const TFunctionRef<void(AActor*)> Prepare,
							  FPlaguePitPass& Out)
	{
		ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(-8 * M, 8 * M, 0));
		if (!Test.TestNotNull(TEXT("set-up: a creature to leave remains"), Dead))
		{
			return false;
		}
		const auto Detonated = [&](const FVector& Where)
		{
			ACataclysmEnemyCharacter* Struck = RemainsCreatureAt(World, Where + FVector(1.5f * M, 0, 0));
			ACataclysmRemainsMarker* Remains = UCataclysmRemains::LeaveFor(Player.Character, Dead, Where, true);
			if (!Struck || !Remains)
			{
				return static_cast<ACataclysmEnemyCharacter*>(nullptr);
			}
			Prepare(Struck);
			FCataclysmRemainsAilment Held;
			Held.Ailment = Kind.Ailment;
			Held.Tag = FGameplayTag::RequestGameplayTag(FName(Kind.TagName), /*ErrorIfNotFound=*/false);
			Held.SecondsLeft = PassedSecondsLeft;
			Remains->Ailments = {Held};
			UCataclysmRemains::Detonate(Player.Character, Remains);
			return Struck;
		};

		Player.Hold({{MantleOfBone, 2}});
		Out.Unheld = Detonated(FVector(10 * M, 0, 0));
		Player.Hold({{MantleOfBone, 2}, {PlaguePit, 1}});
		Out.Passed = Detonated(FVector(10 * M, 10 * M, 0));
		Out.AtAHundred = RemainsCreatureAt(World, FVector(-10 * M, -10 * M, 0));
		if (!Test.TestNotNull(TEXT("set-up: the creature struck without Plague Pit"), Out.Unheld)
			|| !Test.TestNotNull(TEXT("set-up: the creature struck with Plague Pit"), Out.Passed)
			|| !Test.TestNotNull(TEXT("control set-up: a creature to lay it on at 100"), Out.AtAHundred))
		{
			return false;
		}
		Prepare(Out.AtAHundred);
		UCataclysmAilments::Apply(Player.Character, Out.AtAHundred, Kind, UCataclysmAilments::NormalMagnitude,
								  /*Skill=*/nullptr, NAME_None, PassedSecondsLeft);

		Out.OnUnheld = PassedReadingOf(Out.Unheld, Kind);
		Out.OnPassed = PassedReadingOf(Out.Passed, Kind);
		Out.OnAtAHundred = PassedReadingOf(Out.AtAHundred, Kind);
		Test.AddInfo(FString::Printf(TEXT("PLAGUE PIT, %s: passed carries %d stating %.2f for %.2f s; without Plague Pit "
										  "carries %d; laid at 100 stating %.2f for %.2f s"),
									 Kind.Ailment, Out.OnPassed.bCarries ? 1 : 0, Out.OnPassed.Stated,
									 Out.OnPassed.Seconds, Out.OnUnheld.bCarries ? 1 : 0, Out.OnAtAHundred.Stated,
									 Out.OnAtAHundred.Seconds));
		Test.TestFalse(FString::Printf(TEXT("CONTROL: without Plague Pit the creature struck carries no %s"),
									   Kind.Ailment), Out.OnUnheld.bCarries);
		Test.TestTrue(FString::Printf(TEXT("with Plague Pit it carries the %s"), Kind.Ailment), Out.OnPassed.bCarries);
		return true;
	}

	/** The kind named, its caster made, and a check that no increase lengthens what it lays. */
	const FCataclysmAilmentKind* PlaguePitSetUp(FAutomationTestBase& Test, UWorld* World, FRemainsNecromancer& Player,
												const TCHAR* Ailment)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamed(Ailment);
		if (!Test.TestNotNull(TEXT("set-up: the ailment"), Kind) || !Player.Make(Test, World))
		{
			return nullptr;
		}
		Player.Hold({{MantleOfBone, 2}, {PlaguePit, 1}});
		Test.TestEqual(TEXT("set-up: the caster holds no increase to Cripple's and Weaken's duration"),
					   Player.System->IncreasesForStat(FName(UCataclysmAilments::CrippleAndWeakenDurationStat),
													   FGameplayTagContainer()),
					   0.0f, 0.0001f);
		return Kind;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsPlaguePitCrippleTest,
	"Cataclysm.Remains.PlaguePitPassesACrippleAtItsRowsThirtyForTheSecondsItHadLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Cripple passed slows by its row's 30% for the 2 seconds it had left. At 100 it slows by the cap's 80%, and the
 * rest of the 100 lengthens the 2 seconds by 100 / (80 / 30), 37.5 times.
 */
bool FCataclysmRemainsPlaguePitCrippleTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	const FCataclysmAilmentKind* Cripple = PlaguePitSetUp(*this, World, Player, TEXT("Cripple"));
	FPlaguePitPass Pass;
	if (!Cripple || !PassThroughPlaguePit(*this, World, Player, *Cripple, [](AActor*) {}, Pass))
	{
		return false;
	}
	TestEqual(TEXT("**the passed Cripple slows by its row's 30%**"), Pass.OnPassed.Stated, 30.0f, 0.01f);
	TestEqual(TEXT("so the creature moves at 70%"), UCataclysmSkillEffects::CrippleMultiplierOn(Pass.Passed), 0.7f,
			  0.001f);
	TestEqual(TEXT("**for the 2 seconds it had left**"), Pass.OnPassed.Seconds, PassedSecondsLeft, 0.05f);
	TestEqual(TEXT("CONTROL: laid at 100 it slows by the cap's 80%"), Pass.OnAtAHundred.Stated, 80.0f, 0.01f);
	TestEqual(TEXT("CONTROL: so that creature moves at 20%"), UCataclysmSkillEffects::CrippleMultiplierOn(Pass.AtAHundred),
			  0.2f, 0.001f);
	TestEqual(TEXT("CONTROL: for 2 seconds x 37.5, 75"), Pass.OnAtAHundred.Seconds, 75.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsPlaguePitWeakenTest,
	"Cataclysm.Remains.PlaguePitPassesAWeakenAtItsRowsTwentyForTheSecondsItHadLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Weaken passed takes its row's 20% of a creature's attack damage for the 2 seconds it had left: a creature whose
 * attack damage is set to 100 reads 80. At 100 it takes the cap's 80% for 2 x 25 seconds. Until 2026-12-03 it also
 * ignored the seconds and ran 5 x 25.
 */
bool FCataclysmRemainsPlaguePitWeakenTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	const FCataclysmAilmentKind* Weaken = PlaguePitSetUp(*this, World, Player, TEXT("Weaken"));
	const FGameplayAttribute AttackDamage = UCataclysmCombatAttributeSet::GetAttackDamageAttribute();
	const auto AHundredToHit = [&AttackDamage](AActor* Creature)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			Its->SetNumericAttributeBase(AttackDamage, 100.0f);
		}
	};
	FPlaguePitPass Pass;
	if (!Weaken || !PassThroughPlaguePit(*this, World, Player, *Weaken, AHundredToHit, Pass))
	{
		return false;
	}
	const auto HitsFor = [&AttackDamage](const AActor* Creature)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Its ? Its->GetNumericAttribute(AttackDamage) : -1.0f;
	};
	TestEqual(TEXT("**the passed Weaken states its row's 20%**"), Pass.OnPassed.Stated, 20.0f, 0.01f);
	TestEqual(TEXT("so an attack damage of 100 reads 80"), HitsFor(Pass.Passed), 80.0f, 0.01f);
	TestEqual(TEXT("**for the 2 seconds it had left**"), Pass.OnPassed.Seconds, PassedSecondsLeft, 0.05f);
	TestEqual(TEXT("CONTROL: laid at 100 it states the cap's 80%"), Pass.OnAtAHundred.Stated, 80.0f, 0.01f);
	TestEqual(TEXT("CONTROL: so that creature's 100 reads 20"), HitsFor(Pass.AtAHundred), 20.0f, 0.01f);
	TestEqual(TEXT("CONTROL: for 2 seconds x 25, 50"), Pass.OnAtAHundred.Seconds, 50.0f, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsPlaguePitMadnessTest,
	"Cataclysm.Remains.PlaguePitPassesAMadnessForTheSecondsItHadLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Madness passed runs the 2 seconds it had left, at a magnitude of 100 too: no magnitude lengthens a madness, the Avatar of
 * Madness' rule of 2026-12-22. Until then it ran 2 x 100 at 100, and until 2026-12-03 its row's 3 x 100.
 */
bool FCataclysmRemainsPlaguePitMadnessTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	const FCataclysmAilmentKind* Madness = PlaguePitSetUp(*this, World, Player, TEXT("Madness"));
	FPlaguePitPass Pass;
	if (!Madness || !PassThroughPlaguePit(*this, World, Player, *Madness, [](AActor*) {}, Pass))
	{
		return false;
	}
	TestEqual(TEXT("**the passed Madness runs the 2 seconds it had left**"), Pass.OnPassed.Seconds, PassedSecondsLeft,
			  0.05f);
	TestEqual(TEXT("**and laid at 100 it runs the same 2**"), Pass.OnAtAHundred.Seconds, PassedSecondsLeft, 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsPlaguePitShredTest,
	"Cataclysm.Remains.PlaguePitPassesAShredAtItsRowsTenForTheSecondsItHadLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Shred passed states its row's 10 and takes 10 of a resistance set to 40, for the 2 seconds it had left. At 100 it
 * states 1000 and takes the whole 40. Until 2026-12-03 it also ignored the seconds and ran its row's 6.
 */
bool FCataclysmRemainsPlaguePitShredTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	const FCataclysmAilmentKind* Shred = PlaguePitSetUp(*this, World, Player, TEXT("Shred"));
	const FGameplayAttribute Resistance = UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute();
	const auto FortyResistance = [&Resistance](AActor* Creature)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			Its->SetNumericAttributeBase(Resistance, 40.0f);
		}
	};
	FPlaguePitPass Pass;
	if (!Shred || !PassThroughPlaguePit(*this, World, Player, *Shred, FortyResistance, Pass))
	{
		return false;
	}
	const auto ResistanceOf = [&Resistance](const AActor* Creature)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Its ? Its->GetNumericAttribute(Resistance) : -1.0f;
	};
	TestEqual(TEXT("**the passed Shred states its row's 10**"), Pass.OnPassed.Stated, 10.0f, 0.01f);
	TestEqual(TEXT("so a resistance of 40 reads 30"), ResistanceOf(Pass.Passed), 30.0f, 0.01f);
	TestEqual(TEXT("**for the 2 seconds it had left**"), Pass.OnPassed.Seconds, PassedSecondsLeft, 0.05f);
	TestEqual(TEXT("CONTROL: laid at 100 it states 1000"), Pass.OnAtAHundred.Stated, 1000.0f, 0.1f);
	TestEqual(TEXT("CONTROL: and that creature's 40 reads 0"), ResistanceOf(Pass.AtAHundred), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsPickedCleanTest,
	"Cataclysm.Remains.PickedCleanRestoresHealthForEveryPointWhenRemainsAreConsumed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Picked Clean's real row: consuming remains restores 0.25% of maximum health a point, 0.5% at 2 points and 2% at its 8
 * -- since the "every point pays" batch (2026-12-20), where it was 1% for every 3 points and 2 points restored nothing.
 * CONTROL: without the node it restores nothing.
 */
bool FCataclysmRemainsPickedCleanTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(8 * M, 8 * M, 0));
	const float PerPoint = RowValue(TEXT("Necromancer_basic_os_b1#1"));
	if (!TestNotNull(TEXT("set-up: a creature"), Dead) || !TestTrue(TEXT("set-up: the row"), PerPoint > 0.0f))
	{
		return false;
	}
	const auto ConsumeOne = [&Player, Dead]()
	{
		Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											   Player.MaximumHealth() * 0.5f);
		const float Before = Player.Health();
		UCataclysmRemains::Consume(Player.Character,
								   UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(0, 3 * M, 0), true));
		return Player.Health() - Before;
	};

	Player.Hold({});
	const float Without = ConsumeOne();
	Player.Hold({{PickedClean, 2}});
	const float AtTwo = ConsumeOne();
	Player.Hold({{PickedClean, 8}});
	const float AtEight = ConsumeOne();

	TestEqual(TEXT("CONTROL: without Picked Clean consuming remains restores nothing"), Without, 0.0f, 0.01f);
	TestEqual(TEXT("at 2 points it restores 0.5% of maximum health"), AtTwo,
			  Player.MaximumHealth() * PerPoint * 2.0f / 100.0f, 0.5f);
	TestEqual(TEXT("at 8 points it restores 2% of maximum health"), AtEight,
			  Player.MaximumHealth() * PerPoint * 8.0f / 100.0f, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsFallenAgainTest,
	"Cataclysm.Remains.FallenAgainLeavesRemainsForAMinionKilledOnItsRollAndNoneForAMachine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fallen Again's real row at 8 points (48%), through the commander's death hook: an Imp killed with the roll below the
 * chance leaves remains for its commander; with the roll at the chance it leaves none; a Bolt Turret killed with the
 * roll at nought leaves none, since a machine is placed and not raised.
 */
bool FCataclysmRemainsFallenAgainTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({{FallenAgain, 8}});
	const float Chance = RowValue(TEXT("Necromancer_basic_os_a2#1")) * 8.0f;
	ACataclysmMinion* Lucky = ACataclysmMinion::Spawn(Player.Character, FVector(3 * M, 0, 0), 60.0f, false, TEXT("Imp"));
	ACataclysmMinion* Unlucky =
		ACataclysmMinion::Spawn(Player.Character, FVector(0, 3 * M, 0), 60.0f, false, TEXT("Imp"));
	ACataclysmMinion* Machine =
		ACataclysmMinion::Spawn(Player.Character, FVector(-3 * M, 0, 0), 60.0f, false, TEXT("BoltTurret"));
	if (!TestNotNull(TEXT("set-up"), Lucky) || !TestNotNull(TEXT("set-up"), Unlucky)
		|| !TestNotNull(TEXT("set-up"), Machine) || !TestTrue(TEXT("set-up: the row"), Chance > 0.0f))
	{
		return false;
	}
	const auto KillIt = [](ACataclysmMinion* Minion)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Minion))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		}
	};
	int32 AfterUnlucky = 0;
	int32 AfterMachine = 0;
	{
		FRemainsPinnedRoll Pinned(Chance);
		KillIt(Unlucky);
		AfterUnlucky = RemainsInWorld(World).Num();
	}
	{
		FRemainsPinnedRoll Pinned(0.0f);
		KillIt(Machine);
		AfterMachine = RemainsInWorld(World).Num();
		KillIt(Lucky);
	}
	const TArray<ACataclysmRemainsMarker*> Left = RemainsInWorld(World);

	TestEqual(TEXT("CONTROL: a roll at the 48% chance leaves no remains"), AfterUnlucky, 0);
	TestEqual(TEXT("CONTROL: a machine killed leaves none"), AfterMachine, 0);
	if (TestEqual(TEXT("an Imp killed with the roll below the chance leaves one"), Left.Num(), 1))
	{
		TestEqual(TEXT("for its commander"), Left[0]->LeftFor.Get(), static_cast<AActor*>(Player.Character));
		TestEqual(TEXT("recording the Imp"), Left[0]->Kind, FName(TEXT("Imp")));
	}
	return true;
}

// ==========================================================================
// The Abomination
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsAbominationTest,
	"Cataclysm.Remains.TheAbominationRisesAtHalfTheFloorsStartingCreaturesFromAShareOfEveryKill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Final Rite's real option 1. Four creatures the floor started with and one a rule sent. Killing the rule's creature
 * and one starting creature raises nothing; the second starting creature, half of four, raises the Abomination where it
 * fell, releasing the Imp holding 10 of the 100 Fervour, reserving 100, its health 10% of the three killed creatures'
 * maximum health (with the character's minion health rows) and its blow 5% of their blows. A kill after it rises grows
 * it by the same share. CONTROLS: before the count nothing stands; the rule's creature's kill did not count toward it.
 */
bool FCataclysmRemainsAbominationTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({}, FinalRite, 1);
	if (!TestTrue(TEXT("set-up: the pool holds 100"), Player.System->MaximumClassResource() >= 100.0f))
	{
		return false;
	}
	TArray<ACataclysmEnemyCharacter*> Started;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		ACataclysmEnemyCharacter* Creature = RemainsCreatureAt(World, FVector(6 * M, (Index - 2) * 3 * M, 0));
		if (!TestNotNull(TEXT("set-up: a creature"), Creature))
		{
			return false;
		}
		UCataclysmBoneGiants::NoteStartedWith(Creature);
		Started.Add(Creature);
	}
	ACataclysmEnemyCharacter* Sent = RemainsCreatureAt(World, FVector(-6 * M, 0, 0));
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(0, -6 * M, 0), 60.0f, false, TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: a rule's creature"), Sent) || !TestNotNull(TEXT("set-up: an Imp"), Imp))
	{
		return false;
	}
	Sent->bRaisedByARule = true;
	UCataclysmCommand::HoldReserve(Player.Character, Imp, 10.0f);

	float SummedHealth = 0.0f;
	float SummedBlows = 0.0f;
	const auto KillAndSum = [&](ACataclysmEnemyCharacter* Victim)
	{
		SummedHealth += RemainsMaximumHealthOf(Victim);
		SummedBlows += Victim->OwnAttackDamage();
		Player.Kill(Victim);
	};

	KillAndSum(Sent);
	KillAndSum(Started[0]);
	const bool bBefore = UCataclysmBoneGiants::AbominationOf(Player.Character) != nullptr;
	const int32 CountedBefore = UCataclysmBoneGiants::KilledOfStartBy(Player.Character);
	KillAndSum(Started[1]);
	ACataclysmMinion* Abomination = UCataclysmBoneGiants::AbominationOf(Player.Character);

	TestFalse(TEXT("CONTROL: one starting creature and a rule's killed raise nothing"), bBefore);
	TestEqual(TEXT("CONTROL: the rule's creature did not count"), CountedBefore, 1);
	TestEqual(TEXT("half of four is two"), UCataclysmBoneGiants::KillsNeededFor(Player.Character), 2);
	if (!TestNotNull(TEXT("the second starting creature killed raises the Abomination"), Abomination))
	{
		return false;
	}
	TestTrue(TEXT("where it fell"), FVector::Dist2D(Abomination->GetActorLocation(), Started[1]->GetActorLocation()) < 1.0f);
	TestFalse(TEXT("the Imp holding 10 Fervour was released to make room"), IsValid(Imp));
	TestEqual(TEXT("it reserves 100"), Abomination->ReservedFervour, UCataclysmBoneGiants::AbominationReserve, 0.01f);
	const float Rows = UCataclysmCommand::SummonerMultiplierFor(Player.Character, TEXT("minion_health"),
																Abomination->TypeTags);
	TestEqual(TEXT("its health 10% of the three killed creatures' maximum health"), RemainsMaximumHealthOf(Abomination),
			  SummedHealth * UCataclysmBoneGiants::AbominationHealthSharePercent / 100.0f * Rows, 0.5f);
	TestEqual(TEXT("its blow 5% of their blows"), Abomination->OwnDamagePerHit,
			  SummedBlows * UCataclysmBoneGiants::AbominationDamageSharePercent / 100.0f, 0.01f);

	const float HealthRisen = RemainsMaximumHealthOf(Abomination);
	const float Third = RemainsMaximumHealthOf(Started[2]);
	Player.Kill(Started[2]);
	TestEqual(TEXT("a kill after it rises grows it by 10% of that creature's health"),
			  RemainsMaximumHealthOf(Abomination) - HealthRisen,
			  Third * UCataclysmBoneGiants::AbominationHealthSharePercent / 100.0f * Rows, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsManyMadeOneTest,
	"Cataclysm.Remains.ManyMadeOneTakesTwoOffTheAbominationsShareForEachPoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Many Made One's real row at 8 points: of ten starting creatures, 34% rounded up, 4, must be killed. CONTROL: without
 * it, 50%, 5.
 */
bool FCataclysmRemainsManyMadeOneTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	for (int32 Index = 0; Index < 10; ++Index)
	{
		if (ACataclysmEnemyCharacter* Creature = RemainsCreatureAt(World, FVector(6 * M, (Index - 5) * 3 * M, 0)))
		{
			UCataclysmBoneGiants::NoteStartedWith(Creature);
		}
	}
	const float Less = RowValue(TEXT("Necromancer_basic_lg_d0#1")) * 8.0f;
	Player.Hold({}, FinalRite, 1);
	const int32 Plain = UCataclysmBoneGiants::KillsNeededFor(Player.Character);
	Player.Hold({{ManyMadeOne, 8}}, FinalRite, 1);
	const int32 With = UCataclysmBoneGiants::KillsNeededFor(Player.Character);

	TestEqual(TEXT("set-up: ten starting creatures"), UCataclysmBoneGiants::StartedWithCount(World), 10);
	TestEqual(TEXT("CONTROL: without Many Made One, half of ten"), Plain, 5);
	TestEqual(TEXT("with 8 points, 34% of ten rounded up"), With,
			  FMath::CeilToInt(10.0f * (UCataclysmBoneGiants::AbominationKillPercent - Less) / 100.0f));
	TestEqual(TEXT("which is 4"), With, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsLoneRevenantTest,
	"Cataclysm.Remains.LoneRevenantsFlagGivesTheAbominationFourHundredPercentMoreAndNoMoreReserve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Lone Revenant's flag (slice B's `lone_revenant_held`, granted by hand, alone, without the node's other rows) gives the
 * Abomination 400% more health and damage, and it still reserves 100. Two bare holders, each with a pool of 200, each
 * killing the same kind of creature, one with the flag. CONTROL: the one without it.
 */
bool FCataclysmRemainsLoneRevenantTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const auto MakeHolder = [World](const FVector& Where, bool bRevenant)
	{
		AActor* Holder = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		UCataclysmAbilitySystemComponent* System = NewObject<UCataclysmAbilitySystemComponent>(Holder);
		System->RegisterComponent();
		UCataclysmVitalAttributeSet* Vitals = NewObject<UCataclysmVitalAttributeSet>(Holder);
		UCataclysmCombatAttributeSet* Combat = NewObject<UCataclysmCombatAttributeSet>(Holder);
		UCataclysmClassResourceAttributeSet* Resource = NewObject<UCataclysmClassResourceAttributeSet>(Holder);
		System->AddAttributeSetSubobject(Vitals);
		System->AddAttributeSetSubobject(Combat);
		System->AddAttributeSetSubobject(Resource);
		System->InitAbilityActorInfo(Holder, Holder);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
		TMap<FName, FCataclysmStatInputs> Inputs;
		const auto Flag = [&Inputs](const TCHAR* Stat)
		{
			FCataclysmStatModifier One;
			One.Bucket = ECataclysmStatBucket::Flat;
			One.Source = ECataclysmModifierSource::PassiveKeystone;
			One.Value = 1.0f;
			Inputs.FindOrAdd(FName(Stat)).Modifiers = {One};
		};
		Flag(UCataclysmBoneGiants::AbominationRisesStat);
		if (bRevenant)
		{
			Flag(UCataclysmNecromancerArmy::LoneRevenantHeldStat);
		}
		System->SetStatInputs(MoveTemp(Inputs));
		return Holder;
	};
	AActor* Plain = MakeHolder(FVector(0, -20 * M, 0), false);
	AActor* Revenant = MakeHolder(FVector(0, 20 * M, 0), true);
	ACataclysmEnemyCharacter* ForPlain = RemainsCreatureAt(World, FVector(5 * M, -20 * M, 0));
	ACataclysmEnemyCharacter* ForRevenant = RemainsCreatureAt(World, FVector(5 * M, 20 * M, 0));
	if (!TestNotNull(TEXT("set-up"), ForPlain) || !TestNotNull(TEXT("set-up"), ForRevenant))
	{
		return false;
	}
	UCataclysmBoneGiants::NoteStartedWith(ForPlain);
	UCataclysmBoneGiants::NoteStartedWith(ForRevenant);
	const auto KillFor = [](AActor* Holder, AActor* Victim)
	{
		FCataclysmDeathNotice Notice;
		Notice.Victim = Victim;
		Notice.Killer = Holder;
		Notice.Location = Victim->GetActorLocation();
		UCataclysmBoneGiants::NoteDeath(Holder, Notice);
	};
	KillFor(Plain, ForPlain);
	KillFor(Revenant, ForRevenant);
	ACataclysmMinion* PlainOne = UCataclysmBoneGiants::AbominationOf(Plain);
	ACataclysmMinion* RevenantOne = UCataclysmBoneGiants::AbominationOf(Revenant);
	if (!TestNotNull(TEXT("CONTROL: the holder without the flag raises one"), PlainOne)
		|| !TestNotNull(TEXT("the holder with it raises one"), RevenantOne))
	{
		return false;
	}
	// EACH AGAINST ITS OWN VICTIM, so a difference between the two creatures cannot read as the flag's.
	const float More = 1.0f + UCataclysmBoneGiants::LoneRevenantMorePercent / 100.0f;
	const float Health = UCataclysmBoneGiants::AbominationHealthSharePercent / 100.0f;
	const float Blow = UCataclysmBoneGiants::AbominationDamageSharePercent / 100.0f;
	TestEqual(TEXT("CONTROL: without the flag, 10% of its creature's health"), RemainsMaximumHealthOf(PlainOne),
			  RemainsMaximumHealthOf(ForPlain) * Health, 0.5f);
	TestEqual(TEXT("CONTROL: and 5% of its blow"), PlainOne->OwnDamagePerHit, ForPlain->OwnAttackDamage() * Blow, 0.01f);
	TestEqual(TEXT("with it, 400% more health"), RemainsMaximumHealthOf(RevenantOne),
			  RemainsMaximumHealthOf(ForRevenant) * Health * More, 0.5f);
	TestEqual(TEXT("and 400% more damage"), RevenantOne->OwnDamagePerHit, ForRevenant->OwnAttackDamage() * Blow * More,
			  0.01f);
	TestEqual(TEXT("and it still reserves 100"), RevenantOne->ReservedFervour, PlainOne->ReservedFervour, 0.01f);
	TestEqual(TEXT("which is 100"), RevenantOne->ReservedFervour, UCataclysmBoneGiants::AbominationReserve, 0.01f);
	return true;
}

// ==========================================================================
// The Bone Colossus, and the floor's end
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsColossusTest,
	"Cataclysm.Remains.TheBoneColossusRisesOnTheFirstRemainsIsFedWithinSixMetresAndShrinksWhenHurt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The First Rite's real option 2. The first enemy's death leaves remains the Colossus rises on (consuming them, holding
 * 20 Fervour). A death 4 m from it feeds it: its maximum health grows by 10% of that creature's. A death 8 m from it
 * does not, and those remains stay. Brought to half the health it rose with, its blow halves and it is drawn smaller.
 * CONTROL: before the first death no Colossus stands.
 */
bool FCataclysmRemainsColossusTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({}, FirstRite, 2);
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	ACataclysmEnemyCharacter* Fed = RemainsCreatureAt(World, FVector(3 * M, 4 * M, 0));
	ACataclysmEnemyCharacter* TooFar = RemainsCreatureAt(World, FVector(3 * M, -8 * M, 0));
	if (!TestNotNull(TEXT("set-up"), First) || !TestNotNull(TEXT("set-up"), Fed) || !TestNotNull(TEXT("set-up"), TooFar))
	{
		return false;
	}

	const bool bBefore = UCataclysmBoneGiants::ColossusOf(Player.Character) != nullptr;
	Player.Kill(First);
	ACataclysmMinion* Colossus = UCataclysmBoneGiants::ColossusOf(Player.Character);
	TestFalse(TEXT("CONTROL: before the first death no Colossus stands"), bBefore);
	if (!TestNotNull(TEXT("the first remains raise the Colossus"), Colossus))
	{
		return false;
	}
	TestEqual(TEXT("consuming them"), RemainsInWorld(World).Num(), 0);
	TestEqual(TEXT("holding 20 Fervour"), Colossus->ReservedFervour, UCataclysmBoneGiants::ColossusReserve, 0.01f);

	const float Risen = RemainsMaximumHealthOf(Colossus);
	const float StartBlow = Colossus->OwnDamagePerHit;
	const float RoseScale = Colossus->GetActorScale3D().X;
	const float FedHealth = RemainsMaximumHealthOf(Fed);
	Player.Kill(Fed);
	const float AfterFed = RemainsMaximumHealthOf(Colossus);
	Player.Kill(TooFar);

	// A COMMON'S REMAINS: 2% OF THE HEALTH IT ROSE WITH (the owner, 2026-11-27); the rarity half is
	// `TheBoneColossusIsFedTwoPercentOfItsStartHealthTimesTheRungsMultiple`.
	TestEqual(TEXT("a Common's death 4 m from it feeds it 2% of the health it rose with"), AfterFed - Risen,
			  Risen * UCataclysmBoneGiants::ColossusFedStartHealthPercent / 100.0f, 0.5f);
	TestTrue(TEXT("and the creature's own health is still read, for the control in the test named above"),
			 FedHealth > 0.0f);
	TestEqual(TEXT("CONTROL: a death 8 m from it does not, and its remains stay"), RemainsInWorld(World).Num(), 1);
	TestEqual(TEXT("and it was not fed"), RemainsMaximumHealthOf(Colossus), AfterFed, 0.01f);

	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Colossus);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Risen * 0.5f);
	UCataclysmBoneGiants::StepColossusOf(Player.Character);
	TestEqual(TEXT("at half the health it rose with its blow is half"), Colossus->OwnDamagePerHit, StartBlow * 0.5f, 0.01f);
	// SMALLER THAN IT ROSE, which since 2026-11-27 is larger than a normal minion: the size test is
	// `TheBoneColossusRisesAtALegendarysSizeAndShrinksOnTheEnemiesLadder`.
	TestTrue(TEXT("and it is drawn smaller than it rose"), Colossus->GetActorScale3D().X < RoseScale - 0.01f);

	// AND LEAVING THE FLOOR ENDS IT, as a floor change clears the floor (followers carried), with the remains left.
	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/true);
	TestFalse(TEXT("leaving the floor ends the Colossus"), IsValid(Colossus));
	TestEqual(TEXT("and the remains"), RemainsInWorld(World).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsFloorEndTest,
	"Cataclysm.Remains.LeavingTheFloorEndsTheRemainsTheGiantsAndTheTally",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmFloorContents::ClearTheFloor`, as a floor change calls it (followers carried): every remains and the
 * Abomination are destroyed and the tally of starting creatures is forgotten (the Bone Colossus's end is in its own
 * test, since the Necromancer's pool of 100 cannot hold both giants). CONTROL: an Imp of the character's, a follower,
 * is carried and stands.
 */
bool FCataclysmRemainsFloorEndTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({{BoneFuse, 1}}, FinalRite, 1);
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	ACataclysmEnemyCharacter* Third = RemainsCreatureAt(World, FVector(3 * M, -10 * M, 0));
	if (!TestNotNull(TEXT("set-up"), First) || !TestNotNull(TEXT("set-up"), Third))
	{
		return false;
	}
	UCataclysmBoneGiants::NoteStartedWith(Third);
	Player.Kill(First);
	ACataclysmMinion* Abomination = UCataclysmBoneGiants::RaiseAbomination(Player.Character, FVector(-6 * M, 6 * M, 0));
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(-3 * M, 0, 0), 60.0f, false, TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: an Abomination"), Abomination) || !TestNotNull(TEXT("set-up: an Imp"), Imp)
		|| !TestEqual(TEXT("set-up: remains lie"), RemainsInWorld(World).Num(), 1)
		|| !TestEqual(TEXT("set-up: a starting creature noted"), UCataclysmBoneGiants::StartedWithCount(World), 1))
	{
		return false;
	}

	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/true);

	TestEqual(TEXT("every remains is gone"), RemainsInWorld(World).Num(), 0);
	TestFalse(TEXT("the Abomination is gone"), IsValid(Abomination));
	TestEqual(TEXT("and the floor's tally is forgotten"), UCataclysmBoneGiants::StartedWithCount(World), 0);
	TestTrue(TEXT("CONTROL: an Imp, a follower, is carried"), IsValid(Imp));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsMantleFromAnyWeaponSkillTest,
	"Cataclysm.Remains.MantleOfBoneDetonatesRemainsFromAWeaponSkillWithNoDetonatesKeyAndBurstingRanksHearsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The bundle's assembly (2026-11-26): slice C removed the `Detonates` gate from every weapon skill's landing, so Mantle
 * of Bone ("Your weapon skills that land on remains detonate them") reaches remains from a skill whose row states no
 * `Detonates=1`; and slice C's `NoteDetonation` is wired into a remains detonation, for Bursting Ranks. A 4 m, 90 degree
 * swing stating neither key, with the character's own remains 2 m ahead and its own Imp beside them: with Mantle of Bone
 * held, the remains are consumed, the caster's `minion_detonated` event is raised once, and the Imp STANDS (no
 * `Detonates=1`, no Lit Fuse). THE CONTROL: the starting node alone, the same swing, and the remains stay.
 */
bool FCataclysmRemainsMantleFromAnyWeaponSkillTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	bool bConsumed[2] = {false, false};
	int32 Heard[2] = {-1, -1};
	bool bImpStands = false;
	for (int32 WithMantle = 0; WithMantle < 2; ++WithMantle)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FRemainsNecromancer Player;
		if (!Player.Make(*this, World))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, FVector(-8 * M, 8 * M, 0));
		ACataclysmRemainsMarker* Own =
			Dead ? UCataclysmRemains::LeaveFor(Player.Character, Dead, FVector(2 * M, 0, 0), true) : nullptr;
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(2 * M, 0.5f * M, 0), /*Lifetime=*/20.0f,
														/*bBurns=*/false, TEXT("Imp"));
		if (!TestNotNull(TEXT("set-up: the remains"), Own) || !TestNotNull(TEXT("set-up: the Imp"), Imp))
		{
			return false;
		}
		Imp->RecordExplosionRadius(3 * M);
		Player.Hold(WithMantle == 1 ? TMap<FName, int32>{{MantleOfBone, 12}} : TMap<FName, int32>());
		UCataclysmStrikeSkill* Swing = GrantRemainsSwing(Player, TEXT("Radius=4; Angle=90"));
		if (!TestNotNull(TEXT("set-up: the swing"), Swing))
		{
			return false;
		}
		FRemainsEventCount Detonations(Player.System, TEXT("minion_detonated"));
		Swing->SwingOnce();
		bConsumed[WithMantle] = !IsValid(Own);
		Heard[WithMantle] = Detonations.Count;
		if (WithMantle == 1)
		{
			bImpStands = IsValid(Imp) && !UCataclysmSkillEffects::IsDead(Imp);
		}
		if (IsValid(Imp))
		{
			Imp->Destroy();
		}
	}

	TestFalse(TEXT("CONTROL: without Mantle of Bone the swing leaves the remains"), bConsumed[0]);
	TestEqual(TEXT("CONTROL: and no detonation is heard"), Heard[0], 0);
	TestTrue(TEXT("WITH MANTLE OF BONE A SWING WITH NO DETONATES KEY DETONATES THE REMAINS"), bConsumed[1]);
	TestEqual(TEXT("AND BURSTING RANKS' EVENT IS RAISED ONCE, for the remains"), Heard[1], 1);
	TestTrue(TEXT("and the caster's Imp in the same arc stands: no Detonates key and no Lit Fuse"), bImpStands);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsGiantsAreNotDetonatedTest,
	"Cataclysm.Remains.NeitherGiantIsDetonatedByALitFuseSwingWhileAnOrdinaryMinionBesideItIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-11-26 at the bundle's assembly: the Abomination and the Bone Colossus are
 * exempt from every detonation of their summoner's own minions (`UCataclysmBoneGiants::IsAGiant`, asked by
 * `UCataclysmDetonation`'s one filter). For each giant a character holding Lit Fuse (every weapon skill detonates its
 * own minions in the area) and the giant's vow swings a 4 m, 90 degree skill over the giant with an ordinary Imp of its
 * beside it: THE IMP EXPLODES (the control that the swing detonates), THE GIANT STANDS.
 */
bool FCataclysmRemainsGiantsAreNotDetonatedTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;
	const FName LitFuse(TEXT("Necromancer_basic_ch_stem0"));

	for (int32 Which = 0; Which < 2; ++Which)
	{
		const TCHAR* Name = Which == 0 ? TEXT("the Abomination") : TEXT("the Bone Colossus");
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FRemainsNecromancer Player;
		if (!Player.Make(*this, World))
		{
			return false;
		}
		ACataclysmMinion* Giant = nullptr;
		if (Which == 0)
		{
			Player.Hold({{LitFuse, 1}}, FinalRite, 1);
			// ONE KILL FIRST, far from the swing: the Abomination's health is a share of the floor's summed kills.
			if (ACataclysmEnemyCharacter* Fed = RemainsCreatureAt(World, FVector(-30 * M, 30 * M, 0)))
			{
				Player.Kill(Fed);
			}
			Giant = UCataclysmBoneGiants::RaiseAbomination(Player.Character, FVector(3 * M, 0, 0));
		}
		else
		{
			Player.Hold({{LitFuse, 1}}, FirstRite, 2);
			ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
			if (First)
			{
				Player.Kill(First);
			}
			Giant = UCataclysmBoneGiants::ColossusOf(Player.Character);
		}
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(2 * M, 0.5f * M, 0), /*Lifetime=*/20.0f,
														/*bBurns=*/false, TEXT("Imp"));
		if (!TestNotNull(*FString::Printf(TEXT("set-up: %s rises"), Name), Giant)
			|| !TestNotNull(TEXT("set-up: the Imp"), Imp))
		{
			return false;
		}
		Imp->RecordExplosionRadius(3 * M);
		TestTrue(*FString::Printf(TEXT("set-up: %s is known as a giant"), Name), UCataclysmBoneGiants::IsAGiant(Giant));
		TestFalse(TEXT("set-up: the Imp is not"), UCataclysmBoneGiants::IsAGiant(Imp));
		UCataclysmStrikeSkill* Swing = GrantRemainsSwing(Player, TEXT("Radius=4; Angle=90"));
		if (!TestNotNull(TEXT("set-up: the swing"), Swing))
		{
			return false;
		}
		Swing->SwingOnce();
		TestFalse(*FString::Printf(TEXT("with %s: the Imp beside it explodes"), Name), IsValid(Imp));
		TestTrue(*FString::Printf(TEXT("%s STANDS"), Name),
				 IsValid(Giant) && !UCataclysmSkillEffects::IsDead(Giant));
	}
	return true;
}

// ==========================================================================
// Living Bombs beside the Bone Colossus: the owner's play test of 2026-11-27
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsLivingBombsReachTest,
	"Cataclysm.Remains.UnderLivingBombsAMinionTouchingAnEnemyIsInReachAndTheColossusKeepsItsOwnReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner held the First Rite's Bone Colossus and the Second Rite's Living Bombs, and saw Skeletal Mages "run into an
 * enemies face and sit there" and the Colossus "sitting at the front getting attacked, not doing any damage". Living
 * Bombs cuts a minion's reach to `UCataclysmDetonation::ContactAllowanceCm`; the controller asked it centre to centre
 * (`ACataclysmEnemyController::IsInReach`), so two bodies touching were never in reach and the minion never struck or
 * went off. And the Colossus, which never detonates, had its reach cut too.
 *
 * WITH BOTH RITES HELD: a Skeletal Mage 10 cm from an enemy, body to body, is in reach, and attacking it detonates the
 * mage and strikes the enemy; the Colossus keeps its own reach, is not a living bomb, is in reach of an enemy 10 cm
 * from its body, and strikes it and stands. CONTROL: a Skeletal Mage 2 m from an enemy, body to body, is not in
 * reach, so the vow still keeps a minion from striking from across the room.
 */
bool FCataclysmRemainsLivingBombsReachTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}

	// BOTH RITES, AS THE OWNER TOOK THEM: the First's option 2, the Bone Colossus; the Second's option 2, Living Bombs.
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(Root, 1);
	Allocation.Add(FirstRite, 1);
	Allocation.SetChosenOption(FirstRite, 2);
	Allocation.Add(SecondRite, 1);
	Allocation.SetChosenOption(SecondRite, 2);
	Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Player.Equipment->RefreshAttributes(Player.System);

	// AN ENEMY STOOD BESIDE A MINION, this far between their bodies: spawned well clear, then put in place without a
	// sweep, so neither is pushed.
	const auto Beside = [World](const ACataclysmMinion* Minion, float GapCm) -> ACataclysmEnemyCharacter*
	{
		ACataclysmEnemyCharacter* Foe = RemainsCreatureAt(World, Minion->GetActorLocation() + FVector(0, 40 * M, 0));
		if (Foe)
		{
			const float Apart =
				UCataclysmTargeting::BodyRadiusOf(Minion) + UCataclysmTargeting::BodyRadiusOf(Foe) + GapCm;
			Foe->SetActorLocation(Minion->GetActorLocation() + FVector(Apart, 0, 0), /*bSweep=*/false, nullptr,
								  ETeleportType::TeleportPhysics);
		}
		return Foe;
	};

	// THE COLOSSUS RISES ON THE FIRST REMAINS.
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	if (!TestNotNull(TEXT("set-up: the first creature"), First))
	{
		return false;
	}
	Player.Kill(First);
	ACataclysmMinion* Colossus = UCataclysmBoneGiants::ColossusOf(Player.Character);
	ACataclysmMinion* Mage = ACataclysmMinion::Spawn(Player.Character, FVector(0, -20 * M, 0), 20.0f,
													 /*bBurns=*/false, FString(TEXT("SkeletalMage")));
	ACataclysmMinion* FarMage = ACataclysmMinion::Spawn(Player.Character, FVector(0, -60 * M, 0), 20.0f,
														/*bBurns=*/false, FString(TEXT("SkeletalMage")));
	if (!TestNotNull(TEXT("set-up: the Colossus rose"), Colossus) || !TestNotNull(TEXT("set-up: a Skeletal Mage"), Mage)
		|| !TestNotNull(TEXT("set-up: a second Skeletal Mage"), FarMage))
	{
		return false;
	}
	// A BLAST'S REACH, as the skill that raises a minion records it (`RecordExplosionRadius`); a minion spawned by hand
	// has none, and its detonation would strike nothing.
	Mage->RecordExplosionRadius(3.0f * M);
	FarMage->RecordExplosionRadius(3.0f * M);
	TestTrue(TEXT("set-up: under the vow the Skeletal Mage is a living bomb"),
			 UCataclysmDetonation::IsALivingBomb(Mage));
	TestEqual(TEXT("set-up: and its reach is cut to contact"), Mage->AttackReachCm(),
			  FMath::Min(Mage->ReachCm, UCataclysmDetonation::ContactAllowanceCm), 0.001f);

	// CONTROL FIRST: 2 m between the bodies is out of reach.
	ACataclysmEnemyCharacter* FarFoe = Beside(FarMage, 2 * M);
	if (!TestNotNull(TEXT("set-up: the far enemy"), FarFoe))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: a Skeletal Mage 2 m from an enemy's body is not in reach under the vow"),
			  ACataclysmEnemyController::IsInReach(FarMage, FarFoe));

	// THE SKELETAL MAGE TOUCHING AN ENEMY.
	ACataclysmEnemyCharacter* MagesFoe = Beside(Mage, 10.0f);
	if (!TestNotNull(TEXT("set-up: the mage's enemy"), MagesFoe))
	{
		return false;
	}
	TestTrue(TEXT("A SKELETAL MAGE 10 CM FROM AN ENEMY'S BODY IS IN REACH, so its controller strikes"),
			 ACataclysmEnemyController::IsInReach(Mage, MagesFoe));
	const float MagesFoeBefore = RemainsHealthOf(MagesFoe);
	// THE ATTACK ITS BRAIN CHOOSES, which throws a bolt for a Skeletal Mage since 2026-12-16 and still detonates a living
	// bomb at once (`ACataclysmMinion::AttackChosenByItsBrain`).
	Mage->AttackChosenByItsBrain(MagesFoe);
	TestFalse(TEXT("and its attack detonates it"), IsValid(Mage) && !Mage->IsActorBeingDestroyed());
	TestTrue(TEXT("and strikes the enemy"), RemainsHealthOf(MagesFoe) < MagesFoeBefore);

	// THE COLOSSUS.
	TestFalse(TEXT("THE COLOSSUS IS NO LIVING BOMB"), UCataclysmDetonation::IsALivingBomb(Colossus));
	TestEqual(TEXT("and keeps its own reach"), Colossus->AttackReachCm(), Colossus->ReachCm, 0.001f);
	ACataclysmEnemyCharacter* ColossusFoe = Beside(Colossus, 10.0f);
	if (!TestNotNull(TEXT("set-up: the Colossus's enemy"), ColossusFoe))
	{
		return false;
	}
	AddInfo(FString::Printf(
		TEXT("LIVING BOMBS REACH: the Colossus's body %.1f cm, reach %.1f cm; the mage's body %.1f cm"),
							UCataclysmTargeting::BodyRadiusOf(Colossus), Colossus->AttackReachCm(),
							UCataclysmTargeting::BodyRadiusOf(FarMage)));
	TestTrue(TEXT("the Colossus 10 cm from an enemy's body is in reach"),
			 ACataclysmEnemyController::IsInReach(Colossus, ColossusFoe));
	const float ColossusFoeBefore = RemainsHealthOf(ColossusFoe);
	Colossus->AttackTarget(ColossusFoe);
	TestTrue(TEXT("and its blow strikes the enemy"), RemainsHealthOf(ColossusFoe) < ColossusFoeBefore);
	TestTrue(TEXT("and it stands"), IsValid(Colossus) && !Colossus->IsActorBeingDestroyed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsColossusSizeTest,
	"Cataclysm.Remains.TheBoneColossusRisesAtALegendarysSizeAndShrinksOnTheEnemiesLadder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-11-27: "it should start larger, and grow with the same scale as enemies". The Colossus rises drawn at
 * a `ColossusStartsAtStep` creature's size (Legendary, 1.44), and at half the health it rose with it is drawn at the
 * size an enemy with half a Legendary's health multiple would be. CONTROL: an ordinary Barrow Guard, the body the
 * Colossus is drawn with, stands at a normal minion's size.
 */
bool FCataclysmRemainsColossusSizeTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	const UDataTable* Rarities = UCataclysmEnemyRarity::LoadEnemyRarityTable();
	if (!TestNotNull(TEXT("the enemy rarity table loads"), Rarities))
	{
		return false;
	}
	Player.Hold({}, FirstRite, 2);
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	if (!TestNotNull(TEXT("set-up"), First))
	{
		return false;
	}
	Player.Kill(First);
	ACataclysmMinion* Colossus = UCataclysmBoneGiants::ColossusOf(Player.Character);
	if (!TestNotNull(TEXT("the first remains raise the Colossus"), Colossus))
	{
		return false;
	}

	// AT ONCE, NOT A STEP LATER: the size it rises with is drawn as it rises.
	const float Legendary = UCataclysmEnemyRarity::BodyScaleForStep(Rarities, UCataclysmBoneGiants::ColossusStartsAtStep);
	TestEqual(TEXT("it rises drawn at a Legendary creature's size"), static_cast<float>(Colossus->GetActorScale3D().X), Legendary, 0.001f);
	ACataclysmMinion* Ordinary =
		ACataclysmMinion::Spawn(Player.Character, FVector(-3 * M, 0, 0), 60.0f, false, UCataclysmBoneGiants::GiantTypeName);
	if (TestNotNull(TEXT("set-up: an ordinary Barrow Guard"), Ordinary))
	{
		TestEqual(TEXT("CONTROL: an ordinary Barrow Guard is a normal minion's size"), static_cast<float>(Ordinary->GetActorScale3D().X), 1.0f,
				  0.001f);
		TestTrue(TEXT("so the Colossus is drawn larger than it"), Colossus->GetActorScale3D().X > 1.3f);
	}

	// ITS REACH GROWS WITH ITS BODY, measured from its edge (the coordinating session, 2026-11-27). CONTROL: the ordinary
	// Barrow Guard at a normal minion's size reaches its type's reach from its centre, and that is the edge reach both keep.
	float EdgeReach = 0.0f;
	if (Ordinary)
	{
		EdgeReach = Ordinary->ReachCm - Ordinary->GetCapsuleComponent()->GetScaledCapsuleRadius();
		TestTrue(TEXT("CONTROL: the ordinary one's capsule is a normal minion's"),
				 FMath::IsNearlyEqual(Ordinary->GetCapsuleComponent()->GetScaledCapsuleRadius(),
									  Ordinary->GetCapsuleComponent()->GetUnscaledCapsuleRadius()));
		TestEqual(TEXT("the Colossus reaches as far beyond its body's edge as the ordinary one does"),
				  Colossus->ReachCm - Colossus->GetCapsuleComponent()->GetScaledCapsuleRadius(), EdgeReach, 0.01f);
		TestTrue(TEXT("so from its centre it reaches further"), Colossus->ReachCm > Ordinary->ReachCm + 1.0f);
	}

	// HURT TO HALF, it is drawn at the size an enemy with half a Legendary's health multiple is.
	float StartMultiple = 1.0f;
	float UnusedDamage = 1.0f;
	float UnusedArmour = 1.0f;
	UCataclysmEnemyRarity::ScalingFromCommon(Rarities, UCataclysmBoneGiants::ColossusStartsAtStep, StartMultiple,
											 UnusedDamage, UnusedArmour);
	UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Colossus);
	const float Risen = RemainsMaximumHealthOf(Colossus);
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Risen * 0.5f);
	UCataclysmBoneGiants::StepColossusOf(Player.Character);
	TestEqual(TEXT("at half its health it is drawn at the enemies' size for half a Legendary's health"),
		static_cast<float>(Colossus->GetActorScale3D().X),
		UCataclysmEnemyRarity::BodyScaleForHealthMultiple(Rarities, StartMultiple * 0.5f), 0.001f);
	TestTrue(TEXT("which is smaller than it rose"), Colossus->GetActorScale3D().X < Legendary - 0.1f);
	TestEqual(TEXT("and at its smaller size its reach from its body's edge is still a normal minion's"),
			  Colossus->ReachCm - Colossus->GetCapsuleComponent()->GetScaledCapsuleRadius(), EdgeReach, 0.01f);

	// AND NEVER SMALLER THAN ITS LEAST, however hurt.
	Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Risen * 0.001f);
	UCataclysmBoneGiants::StepColossusOf(Player.Character);
	TestEqual(TEXT("at a thousandth of its health it is drawn at its least"), static_cast<float>(Colossus->GetActorScale3D().X),
			  UCataclysmBoneGiants::ColossusSmallestScale, 0.001f);
	return true;
}


// ==========================================================================
// The Bone Colossus: what a feed adds, and a Horde dungeon's next floor. The owner's choice and the coordinating
// session's ruling of 2026-11-27.
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsColossusFeedTest,
	"Cataclysm.Remains.TheBoneColossusIsFedTwoPercentOfItsStartHealthTimesTheRungsMultiple",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-11-27, choosing the recommended option: each remains fed adds 2% of the health the Colossus ROSE
 * with, times the dead creature's rarity health multiple. A Common's adds 2%, an Elite's 2% times 1.85. CONTROL: the
 * rule it replaced, 10% of the dead creature's maximum health, no longer holds.
 */
bool FCataclysmRemainsColossusFeedTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({}, FirstRite, 2);
	ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
	ACataclysmEnemyCharacter* Common = RemainsCreatureAt(World, FVector(3 * M, 2 * M, 0));
	ACataclysmEnemyCharacter* Elite = RemainsCreatureAt(World, FVector(3 * M, -2 * M, 0));
	if (!TestNotNull(TEXT("set-up"), First) || !TestNotNull(TEXT("set-up"), Common) || !TestNotNull(TEXT("set-up"), Elite))
	{
		return false;
	}
	Elite->SetRarityStep(1);
	Player.Kill(First);
	ACataclysmMinion* Colossus = UCataclysmBoneGiants::ColossusOf(Player.Character);
	if (!TestNotNull(TEXT("the first remains raise the Colossus"), Colossus))
	{
		return false;
	}
	const float Risen = RemainsMaximumHealthOf(Colossus);

	const float CommonsHealth = RemainsMaximumHealthOf(Common);
	Player.Kill(Common);
	const float AfterCommon = RemainsMaximumHealthOf(Colossus);
	TestEqual(TEXT("a Common's remains add 2% of the health it rose with"), AfterCommon - Risen, Risen * 0.02f,
			  Risen * 0.0001f + 0.01f);
	TestEqual(TEXT("to its current health as well"), RemainsHealthOf(Colossus), AfterCommon, 0.5f);

	float EliteMultiple = 1.0f;
	float UnusedDamage = 1.0f;
	float UnusedArmour = 1.0f;
	UCataclysmEnemyRarity::ScalingFromCommon(UCataclysmEnemyRarity::LoadEnemyRarityTable(), 1, EliteMultiple,
											 UnusedDamage, UnusedArmour);
	Player.Kill(Elite);
	const float EliteAdded = RemainsMaximumHealthOf(Colossus) - AfterCommon;
	TestEqual(TEXT("an Elite's remains add 2% of it times an Elite's health multiple"), EliteAdded,
			  Risen * 0.02f * EliteMultiple, Risen * 0.0001f + 0.01f);
	TestTrue(FString::Printf(TEXT("which is more than a Common's (multiple %.3f)"), EliteMultiple),
			 EliteAdded > (AfterCommon - Risen) * 1.5f);

	// CONTROL: the rule this replaced.
	TestFalse(TEXT("CONTROL: a Common's remains no longer add 10% of that creature's maximum health"),
			  FMath::IsNearlyEqual(AfterCommon - Risen, CommonsHealth * 0.10f, 0.5f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsColossusHordeFloorTest,
	"Cataclysm.Remains.AHordeDungeonsNextFloorEndsTheBoneColossusAndKeepsTheRest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's play log of 2026-11-27: one Colossus carried from floor 1 to floor 6 of a seven-floor Horde dungeon. A
 * Horde dungeon's floors are waves into one kept arena, and `GoToFloor` clears nothing on a kept arena, so nothing
 * ended it. It is "gone when the floor changes". CONTROL: on the same floor change the player's ordinary minion is
 * carried, as a kept arena keeps its followers, so only the Colossus is ended.
 */
bool FCataclysmRemainsColossusHordeFloorTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}

	// A HORDE DUNGEON OF FOUR FLOORS, entered: floor 2 is the next wave in floor 1's arena.
	ACataclysmDungeonGameMode* Mode = World->SpawnActor<ACataclysmDungeonGameMode>();
	UCataclysmEmpireRun* Run = NewObject<UCataclysmEmpireRun>();
	if (!TestNotNull(TEXT("set-up: a dungeon game mode"), Mode) || !TestNotNull(TEXT("set-up: a run"), Run))
	{
		return false;
	}
	const CataclysmTestRun::FBuiltAsWritten BuiltAsWritten; // Issue #2928: the Cataclysms this run faces are named.
	Run->Begin(1);
	Run->AdvanceDay();
	Mode->SetEmpireRunForTests(Run);
	Mode->EnemyScale = 0.0f;
	int32 Chosen = INDEX_NONE;
	for (int32 Index = 0; Index < Run->Dungeons.Num() && Chosen == INDEX_NONE; ++Index)
	{
		Chosen = Run->Dungeons[Index].SubType != ECataclysmDungeonSubType::CowLevel ? Index : INDEX_NONE;
	}
	if (!TestTrue(TEXT("set-up: the run has a dungeon to walk"), Chosen != INDEX_NONE))
	{
		return false;
	}
	FCataclysmDungeon& Dungeon = Run->Dungeons[Chosen];
	Dungeon.Floors = 4;
	Dungeon.SubType = ECataclysmDungeonSubType::Horde;
	Dungeon.Modifiers.Reset();
	Dungeon.ModifierScore = 0.0f;
	if (!TestTrue(TEXT("set-up: the Horde dungeon was entered"), Mode->EnterEmpireDungeon(Dungeon.DungeonId)))
	{
		return false;
	}

	// ITS COLOSSUS, AND AN ORDINARY MINION OF THE PLAYER'S BESIDE IT. THE CREATURES ARE SPAWNED WHATEVER STANDS THERE:
	// the arena's own geometry refused one at 3 m in window bc-w1, which `RemainsCreatureAt` does not ask about.
	const auto CreatureOnTheArena = [World](const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ACataclysmEnemyCharacter>(ACataclysmEnemyCharacter::StaticClass(), Where,
														  FRotator::ZeroRotator, Spawn);
	};
	Player.Hold({}, FirstRite, 2);
	ACataclysmEnemyCharacter* First = CreatureOnTheArena(FVector(3 * M, 0, 0));
	if (!TestNotNull(TEXT("set-up"), First))
	{
		return false;
	}
	Player.Kill(First);
	ACataclysmMinion* Colossus = UCataclysmBoneGiants::ColossusOf(Player.Character);
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(-3 * M, 0, 0), 600.0f, false, TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: the Colossus rose on floor 1"), Colossus) || !TestNotNull(TEXT("set-up: an Imp"), Imp))
	{
		return false;
	}

	if (!TestTrue(TEXT("set-up: floor 2 was reached"), Mode->GoToFloor(2)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: and it is the same arena, kept"), Mode->bKeptTheArena);
	TestFalse(TEXT("THE NEXT FLOOR OF A HORDE DUNGEON ENDS THE COLOSSUS"),
			  IsValid(Colossus) && !Colossus->IsActorBeingDestroyed());
	TestNull(TEXT("and none stands for the player"), UCataclysmBoneGiants::ColossusOf(Player.Character));
	TestTrue(TEXT("CONTROL: the player's Imp is carried to the next wave"),
			 IsValid(Imp) && !Imp->IsActorBeingDestroyed());

	// AND THE NEXT REMAINS RAISE A NEW ONE ON THAT FLOOR.
	ACataclysmEnemyCharacter* OnFloorTwo = CreatureOnTheArena(FVector(3 * M, 3 * M, 0));
	if (TestNotNull(TEXT("set-up"), OnFloorTwo))
	{
		Player.Kill(OnFloorTwo);
		TestNotNull(TEXT("the first remains on floor 2 raise a new Colossus"),
					UCataclysmBoneGiants::ColossusOf(Player.Character));
	}
	return true;
}

// ==========================================================================
// The giants' reserves take the Necromancer's reserve rows (ruled 2026-11-27)
// ==========================================================================

namespace CataclysmRemainsTest
{
	/** Cheap Bones, "Your minions reserve 4% reduced Fervour per point". */
	const FName CheapBones(TEXT("Necromancer_basic_ch_c1"));

	/**
	 * The Fervour the Bone Colossus holds when it rises, for a player holding `CheapBonesPoints` of Cheap Bones, or -1
	 * when it does not rise. A world of its own.
	 */
	float ColossusReserveWith(FAutomationTestBase& Test, int32 CheapBonesPoints)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FRemainsNecromancer Player;
		if (!Player.Make(Test, World))
		{
			return -1.0f;
		}
		TMap<FName, int32> Nodes;
		if (CheapBonesPoints > 0)
		{
			Nodes.Add(CheapBones, CheapBonesPoints);
		}
		Player.Hold(Nodes, FirstRite, 2);
		ACataclysmEnemyCharacter* First = RemainsCreatureAt(World, FVector(3 * M, 0, 0));
		if (!First)
		{
			return -1.0f;
		}
		Player.Kill(First);
		const ACataclysmMinion* Colossus = UCataclysmBoneGiants::ColossusOf(Player.Character);
		return Colossus ? Colossus->ReservedFervour : -1.0f;
	}

	/** The Fervour the Abomination holds when it rises, as `ColossusReserveWith` asks, or -1. */
	float AbominationReserveWith(FAutomationTestBase& Test, int32 CheapBonesPoints)
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FRemainsNecromancer Player;
		if (!Player.Make(Test, World))
		{
			return -1.0f;
		}
		TMap<FName, int32> Nodes;
		if (CheapBonesPoints > 0)
		{
			Nodes.Add(CheapBones, CheapBonesPoints);
		}
		Player.Hold(Nodes, FinalRite, 1);
		TArray<ACataclysmEnemyCharacter*> Started;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			ACataclysmEnemyCharacter* Creature = RemainsCreatureAt(World, FVector(6 * M, (Index - 2) * 3 * M, 0));
			if (!Creature)
			{
				return -1.0f;
			}
			UCataclysmBoneGiants::NoteStartedWith(Creature);
			Started.Add(Creature);
		}
		Player.Kill(Started[0]);
		Player.Kill(Started[1]);
		const ACataclysmMinion* Abomination = UCataclysmBoneGiants::AbominationOf(Player.Character);
		return Abomination ? Abomination->ReservedFervour : -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsGiantsReserveRowsTest,
	"Cataclysm.Remains.TheBoneColossusAndTheAbominationReserveLessUnderTheReserveRows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled 2026-11-27 by the coordinating session: "Route the Bone Colossus and the Abomination through ReserveFor, so
 * reductions reach them. Test it, with a control." Until then each reserved a flat figure no row reached.
 *
 * CONTROL: a player with no reserve row raises a Colossus holding 20 and an Abomination holding 100. The same player
 * holding 5 points of Cheap Bones, 4% a point from the shipped effect table (20% less), raises a Colossus holding 16 and
 * an Abomination holding 80. Each in a world of its own.
 */
bool FCataclysmRemainsGiantsReserveRowsTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	const float PerPoint = RowValue(TEXT("Necromancer_basic_ch_c1#1"));
	if (!TestEqual(TEXT("set-up: Cheap Bones is 4% reduced Fervour a point in the shipped table"), PerPoint, 4.0f,
				   0.001f))
	{
		return false;
	}
	const float Less = 1.0f - 5.0f * PerPoint / 100.0f;

	TestEqual(TEXT("CONTROL: with no reserve row the Colossus holds its 20"), ColossusReserveWith(*this, 0),
			  UCataclysmBoneGiants::ColossusReserve, 0.01f);
	TestEqual(TEXT("with 5 points of Cheap Bones it holds 20% less: 16"), ColossusReserveWith(*this, 5),
			  UCataclysmBoneGiants::ColossusReserve * Less, 0.01f);
	TestEqual(TEXT("CONTROL: with no reserve row the Abomination holds its 100"), AbominationReserveWith(*this, 0),
			  UCataclysmBoneGiants::AbominationReserve, 0.01f);
	TestEqual(TEXT("with 5 points of Cheap Bones it holds 20% less: 80"), AbominationReserveWith(*this, 5),
			  UCataclysmBoneGiants::AbominationReserve * Less, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsBurstSeenTest,
	"Cataclysm.Remains.ADetonationIsSeenToBurstAsWideAsItStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** One burst where the remains lay, 3 metres wide, which is how far a detonation strikes, and none for remains that are not the caster's. */
bool FCataclysmRemainsBurstSeenTest::RunTest(const FString&)
{
	using namespace CataclysmRemainsTest;

	UWorld* World = MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FRemainsNecromancer Player;
	if (!Player.Make(*this, World))
	{
		return false;
	}
	Player.Hold({{MantleOfBone, 2}});
	const FVector At(6 * M, 2 * M, 0);
	ACataclysmEnemyCharacter* Dead = RemainsCreatureAt(World, At);
	ACataclysmRemainsMarker* Remains = UCataclysmRemains::LeaveFor(Player.Character, Dead, At, true);
	if (!TestNotNull(TEXT("set-up: remains"), Remains)
		|| !TestTrue(TEXT("set-up: whose detonation deals something"), UCataclysmRemains::DetonationDamage(Player.Character, Remains) > 0.0f))
	{
		return false;
	}
	const FVector Lay = Remains->GetActorLocation();
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const auto Bursts = [&Answer]
	{
		return Answer.Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == ECataclysmVisualMoment::DeviceBursts; });
	};
	UCataclysmRemains::Detonate(Dead, Remains);
	TestEqual(TEXT("CONTROL: another's detonation of them does nothing and shows nothing"), Bursts().Num(), 0);
	UCataclysmRemains::Detonate(Player.Character, Remains);
	const auto Seen = Bursts();
	if (TestEqual(TEXT("**ONE BURST IS SEEN**"), Seen.Num(), 1))
	{
		TestEqual(TEXT("where they lay"), Seen[0].At, Lay, 1.0f);
		TestEqual(TEXT("as wide as it strikes"), Seen[0].DrawnCm, UCataclysmRemains::DetonationRadiusCm, 0.5f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemainsDiscDrawnTest,
	"Cataclysm.Remains.TheDiscIsDrawnOnceTheWorldClockRuns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The remains disc is drawn with `/Game/Effects/M_TelegraphMarker`, as the Demonic Guide's prints are. Until 2026-12-02
 * `ShowDisc` told it only a colour and an opacity, and the material's band test then draws the mesh fully transparent
 * once the world clock passes a ten-thousandth of a second: every disc a player has ever been left was invisible in
 * play, and every test read it with the test world's clock at nought. Ruled by the coordinating session on 2026-12-02:
 * every mesh drawn with that material is drawn whole (`ACataclysmTelegraphMarker::DrawWhole`), each with a test at a
 * clock past nought. Read here at 100 s, the disc's middle shows its whole opacity. CONTROLS, on an instance of the same
 * material told only the disc's colour and opacity, as `ShowDisc` was: nothing at 100 s, its opacity at nought. Prints
 * "REMAINS DRAWN".
 */
bool FCataclysmRemainsDiscDrawnTest::RunTest(const FString&)
{
	using namespace CataclysmMarkerMaterialTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmRemainsMarker* Remains = World->SpawnActor<ACataclysmRemainsMarker>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: remains"), Remains) || !TestNotNull(TEXT("set-up: with a disc"), Remains->Disc.Get()))
	{
		return false;
	}
	Remains->ShowDisc(0.0f);
	const UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Remains->Disc->GetMaterial(0));
	if (!TestNotNull(TEXT("set-up: the disc was painted with its own instance of the marker material"), Paint))
	{
		return false;
	}
	const float Shown = MarkerMaterialShows(Paint, FVector::ZeroVector, WellIntoAFloorSeconds);

	UMaterialInstanceDynamic* AsBefore = UMaterialInstanceDynamic::Create(Paint->Parent, GetTransientPackage());
	if (!TestNotNull(TEXT("set-up: an instance as the disc's was"), AsBefore))
	{
		return false;
	}
	AsBefore->SetVectorParameterValue(TEXT("Colour"), ACataclysmRemainsMarker::NameColour());
	AsBefore->SetScalarParameterValue(TEXT("Opacity"), 1.0f);
	const float BeforeAtAHundred = MarkerMaterialShows(AsBefore, FVector::ZeroVector, WellIntoAFloorSeconds);
	const float BeforeAtNought = MarkerMaterialShows(AsBefore, FVector::ZeroVector, 0.0);

	AddInfo(FString::Printf(TEXT("REMAINS DRAWN: at %.0f s the disc's middle shows %.2f; CONTROL, colour and opacity only: "
								 "%.2f at %.0f s, %.2f at nought"),
							WellIntoAFloorSeconds, Shown, BeforeAtAHundred, WellIntoAFloorSeconds, BeforeAtNought));
	TestEqual(TEXT("**the disc shows whole once the world clock runs**"), Shown, 1.0f, 0.001f);
	TestEqual(TEXT("CONTROL: told only a colour and an opacity, the material shows nothing once its clock runs"),
			  BeforeAtAHundred, 0.0f, 0.001f);
	TestEqual(TEXT("CONTROL: and its opacity at nought, which is what a test world's clock reads"), BeforeAtNought, 1.0f,
			  0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
