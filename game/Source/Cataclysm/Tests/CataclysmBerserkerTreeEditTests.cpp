// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBerserkerStates.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmFloorObstacle.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Interface/CataclysmPlayerEffects.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * The owner's Berserker tree edit of 2026-12-21: what each changed node does, on a possessed level 100 War player who
 * took it through `SetPassiveAllocation` and wears the weapons it asks for, with a control beside each.
 *
 * NO NODE'S ROW HERE IS WRITTEN BY HAND, so a node whose generated row is missing or wrong fails in play and not only in a
 * row check.
 */
namespace CataclysmBerserkerTreeEditTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	/** One node to take: its points, and the option chosen for a capstone or 0. */
	struct FBerserkerEditPick
	{
		const TCHAR* Node;
		int32 Points;
		int32 Option;
	};

	/** The melee tag a War weapon skill carries, which the tree's melee rows ask for. */
	FGameplayTagContainer BerserkerEditMelee() { return UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee")); }

	/** The middle of the pit Cut and Run is tried against, in metres. */
	constexpr float BerserkerEditPitX = 1.55f;
	constexpr float BerserkerEditPitY = -0.9f;

	/**
	 * The life leech a level 100 Berserker has from its class alone, in per cent: 2.98 on 2026-12-21. A player holding any
	 * node of the tree is a Berserker, so every hit here leeches it besides what the nodes give; one holding none is not.
	 */
	float BerserkerEditClassLeech()
	{
		return UCataclysmClassStats::BaseFor(UCataclysmPlayerClassStats::LoadTable(), TEXT("Berserker"), TEXT("life_leech"),
											 100);
	}

	/** A possessed level 100 War player at the origin, its equipment and its ability system. */
	struct FBerserkerEditPlayer
	{
		explicit FBerserkerEditPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("War")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			Equipment = Character->GetEquipment();
		}
		bool IsUsable() const { return State && Character && System && Equipment; }

		/** Put a War weapon of this base in this slot through the component's own equip. */
		bool Wear(FAutomationTestBase& Test, const TCHAR* Base, ECataclysmGearSlot Slot) const
		{
			FCataclysmItem Item;
			Item.Base = FName(Base);
			Item.GearLevel = 0;
			Item.DamageTypes = {FName(TEXT("War"))};
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result = Equipment->EquipInto(Item, Slot, Removed, AlsoRemoved);
			return Test.TestTrue(*FString::Printf(TEXT("set-up: %s goes on"), Base),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}
		bool WearGreataxe(FAutomationTestBase& Test) const
		{
			return Wear(Test, TEXT("Weapon_Greataxe"), ECataclysmGearSlot::Weapon1);
		}
		bool WearSwordAndAxe(FAutomationTestBase& Test) const
		{
			return Wear(Test, TEXT("Weapon_Sword"), ECataclysmGearSlot::Weapon1)
				&& Wear(Test, TEXT("Weapon_Axe"), ECataclysmGearSlot::Weapon2);
		}

		/** Hold exactly these nodes, at full health and no Fervour, with no defence of its own against a blow. */
		void Take(const TArray<FBerserkerEditPick>& Picks) const
		{
			FCataclysmPassiveAllocation Allocation;
			for (const FBerserkerEditPick& Each : Picks)
			{
				Allocation.Add(FName(Each.Node), Each.Points);
				if (Each.Option > 0)
				{
					Allocation.SetChosenOption(FName(Each.Node), Each.Option);
				}
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			SetFervour(0.0f);
			// AND OUT OF ANY STATE THE NODES BEFORE THESE BEGAN: an empty pool ends Frenzy.
			FCataclysmBerserkerStates::Judge(System);
			SetHealthShare(1.0f);
		}

		float MaxHealth() const { return System->GetNumericAttribute(Vital::GetMaxHealthAttribute()); }
		float Health() const { return System->GetNumericAttribute(Vital::GetHealthAttribute()); }
		void SetHealthShare(float Share) const
		{
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), MaxHealth() * Share);
		}
		float Fervour() const { return System->GetNumericAttribute(Resource::GetClassResourceAttribute()); }
		void SetFervour(float Held) const
		{
			System->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), Held);
		}
		/** Fill the pool, which begins Frenzy for a player holding its node. */
		void FillFervour() const
		{
			SetFervour(System->MaximumClassResource());
			FCataclysmBerserkerStates::Judge(System);
		}

		/** The life still owed by leech, over every payment. */
		float LifeOwed() const
		{
			float Owed = 0.0f;
			for (const FCataclysmLeechPayment& Payment : System->GetLeechPayments())
			{
				Owed += Payment.Pool == ECataclysmLeechPool::Health ? Payment.Remaining : 0.0f;
			}
			return Owed;
		}
		void ForgetLeech() const { System->SetLeechPayments(TArray<FCataclysmLeechPayment>()); }

		/** One melee hit of the player's attack damage on `Target`. Answers what it took from health. */
		float Strike(AActor* Target, FCataclysmDamageResult* OutResolved = nullptr) const
		{
			// `ApplyHit` ANSWERS WHAT WAS SENT, before the target's own figures. Leech is paid on what landed.
			FCataclysmDamageResult Own;
			FCataclysmDamageResult& Resolved = OutResolved ? *OutResolved : Own;
			UCataclysmSkillEffects::ApplyHit(Character, Target, /*DamagePercent=*/100.0f, BerserkerEditMelee(),
											 FCataclysmHitDelivery(), &Resolved);
			return Resolved.DealtToHealth;
		}

		/** A melee swing of 3 metres all the way round, granted as a skill, so `SwingOnce` begins a real attack. */
		UCataclysmStrikeSkill* GrantSwing() const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Swing = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Swing)
			{
				Swing->SkillName = TEXT("Test Swing");
				Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
				Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
				Swing->DamagePercentOverride = 100.0f;
			}
			return Swing;
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/** A creature on the monsters' side at `Where` holding `Health`, with no defences and no attack. */
	ACataclysmEnemyCharacter* BerserkerEditCreatureAt(UWorld* World, const FVector& Where, float Health)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	/** The same at (X, Y) metres on the ground a test world has none of. */
	ACataclysmEnemyCharacter* BerserkerEditCreatureAt(UWorld* World, float X, float Y, float Health)
	{
		return BerserkerEditCreatureAt(World, FVector(X * 100.0f, Y * 100.0f, 0.0f), Health);
	}

	float BerserkerEditHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
	}

	/** The metres between two characters along the ground. */
	float BerserkerEditMetresBetween(const AActor* One, const AActor* Other)
	{
		return static_cast<float>(FVector::Dist2D(One->GetActorLocation(), Other->GetActorLocation())) / 100.0f;
	}

	/**
	 * A box 2 metres square and 6 tall centred at (X, Y) metres, with a collision profile of the dungeon's own: "BlockAll",
	 * a wall's, or `ACataclysmFloorObstacle::PitProfile`, a pit's, which sight passes over and a body does not.
	 */
	AActor* BerserkerEditObstacleAt(UWorld* World, float X, float Y, FName Profile)
	{
		const FVector Where(X * 100.0f, Y * 100.0f, 0.0f);
		AActor* Solid = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		if (Solid)
		{
			UBoxComponent* Body = NewObject<UBoxComponent>(Solid);
			Body->InitBoxExtent(FVector(100.0f, 100.0f, 300.0f));
			Body->SetCollisionProfileName(Profile);
			Solid->SetRootComponent(Body);
			Body->RegisterComponent();
			Solid->SetActorLocation(Where);
		}
		return Solid;
	}

	/**
	 * Floor 2 of a dungeon carrying Those in the Dark, for a move tried beside a chasm, and the same floor without the row.
	 * `Find` looks through 20 seeds for the first with a chasm, a cell beside it to stand on and another beside that one, all
	 * three empty and with nothing between them.
	 */
	struct FBerserkerEditChasmFloor
	{
		FBerserkerEditChasmFloor(UWorld* InWorld, const FBerserkerEditPlayer& InPlayer)
			: World(InWorld), Player(InPlayer), Mode(InWorld->SpawnActor<ACataclysmDungeonGameMode>())
		{
		}

		/** Begin the dungeon and find the three cells. False when no seed has them. */
		bool Find()
		{
			Mode->StartPlay();
			const FIntPoint Sides[4] = {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)};
			for (Seed = 1; Seed <= 20; ++Seed)
			{
				if (!Build(/*bChasms=*/true))
				{
					continue;
				}
				const TArray<FIntPoint> Chasms = Mode->ThoseInTheDarkChasmCellsNow();
				for (const FIntPoint& Chasm : Chasms)
				{
					for (const FIntPoint& Side : Sides)
					{
						for (const FIntPoint& Next : Sides)
						{
							const FIntPoint Here = Chasm + Side;
							const FIntPoint There = Here + Next;
							if (There != Chasm && !Chasms.Contains(Here) && !Chasms.Contains(There) && IsEmpty(Chasm)
								&& IsEmpty(Here) && IsEmpty(There) && IsOpenBetween(Here, Chasm) && IsOpenBetween(Here, There))
							{
								OnChasm = Chasm;
								Stand = Here;
								Elsewhere = There;
								return true;
							}
						}
					}
				}
			}
			return false;
		}

		/** The floor `Find` found, with its chasm or without. False when it did not build, or is not that floor. */
		bool Enter(bool bChasms) const
		{
			if (!Build(bChasms))
			{
				return false;
			}
			const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
			return Plan.IsFloor(OnChasm) && Plan.IsFloor(Stand) && Plan.IsFloor(Elsewhere)
				&& Mode->ThoseInTheDarkChasmCellsNow().Contains(OnChasm) == bChasms;
		}

		/** The middle of a cell, at the height the floor stands the player. */
		FVector MiddleOf(FIntPoint Cell) const
		{
			const FVector Middle = Mode->CurrentFloor->WorldOfCell(Cell);
			return FVector(Middle.X, Middle.Y, Player.Character->GetActorLocation().Z);
		}

		UWorld* World = nullptr;
		const FBerserkerEditPlayer& Player;
		ACataclysmDungeonGameMode* Mode = nullptr;
		int32 Seed = 0;
		FIntPoint OnChasm = FIntPoint(-1, -1);
		FIntPoint Stand = FIntPoint(-1, -1);
		FIntPoint Elsewhere = FIntPoint(-1, -1);

	private:
		/**
		 * The floor of `Seed` with none of its own creatures. THE SAME CHASMS EVERY TIME: a cell the player stands on as a
		 * floor is filled takes no chasm, nor does one the last floor's stairs are on. So the player stands 2 kilometres off
		 * the floor first, and the floor is built twice, which puts the stairs on this floor's own exit before the build that
		 * counts. The build stands the player at the entrance.
		 */
		bool Build(bool bChasms) const
		{
			Mode->DungeonModifiers.Reset();
			if (bChasms)
			{
				Mode->DungeonModifiers.Add(FName(UCataclysmDungeonModifierEffects::ThoseInTheDarkKey));
			}
			Mode->DungeonSeed = Seed;
			bool bThere = true;
			for (int32 Time = 0; Time < 2 && bThere; ++Time)
			{
				Player.Character->SetActorLocation(FVector(-200000.0, -200000.0, 0.0));
				bThere = Mode->GoToFloor(2, Player.Character) && Mode->CurrentFloor && Mode->CurrentFloor->IsBuilt()
					&& Mode->CurrentFloor->CellOfWorld(Player.Character->GetActorLocation())
						== Mode->CurrentFloor->GetPlan().Entrance;
			}
			Mode->ClearFloorEnemies();
			return bThere;
		}

		/** Whether a cell is floor, neither end of the floor, and holds nothing solid at its middle. */
		bool IsEmpty(FIntPoint Cell) const
		{
			const FCataclysmFloorPlan& Plan = Mode->CurrentFloor->GetPlan();
			return Plan.IsFloor(Cell) && Cell != Plan.Entrance && Cell != Plan.Exit
				&& !World->OverlapBlockingTestByChannel(MiddleOf(Cell), FQuat::Identity, ECC_Pawn,
														FCollisionShape::MakeSphere(60.0f));
		}

		/** Whether nothing between the middles of two cells stops sight, or a body 90 cm across. */
		bool IsOpenBetween(FIntPoint From, FIntPoint To) const
		{
			return !World->LineTraceTestByChannel(MiddleOf(From), MiddleOf(To), ECC_Visibility)
				&& !World->SweepTestByChannel(MiddleOf(From), MiddleOf(To), FQuat::Identity, ECC_Pawn,
											  FCollisionShape::MakeSphere(45.0f));
		}
	};

	/** A blow of `Damage` that cannot be evaded, from `Attacker` on `Target`. */
	void BerserkerEditBlow(AActor* Attacker, AActor* Target, float Damage)
	{
		FCataclysmHitDelivery Area;
		Area.bIsArea = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Attacker, Target, Damage, Area);
	}

	/** Every hit announced on one side while this is in scope: how many, how many critical, and what they took. */
	struct FBerserkerEditHits
	{
		FBerserkerEditHits(UWorld* World, const AActor* Attacker) : Events(UCataclysmCombatEvents::In(World))
		{
			if (Events)
			{
				Listening = Events->OnHit.AddLambda([this, Attacker](const FCataclysmHitNotice& Notice)
				{
					if (Notice.Attacker == Attacker && Notice.DealtToHealth > 0.0f)
					{
						++Hits;
						Critical += Notice.bCritical ? 1 : 0;
						Dealt += Notice.DealtToHealth;
					}
				});
			}
		}
		~FBerserkerEditHits()
		{
			if (Events)
			{
				Events->OnHit.Remove(Listening);
			}
		}
		UCataclysmCombatEvents* Events = nullptr;
		FDelegateHandle Listening;
		int32 Hits = 0;
		int32 Critical = 0;
		float Dealt = 0.0f;
	};
}

#define CATACLYSM_BERSERKER_EDIT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Thick Skin, and the one barrier
// ---------------------------------------------------------------------------

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerThickSkinTest,
	"Cataclysm.BerserkerEdit.ThickSkinsCriticalStrikesBuildABarrierThatIsLostFourSecondsAfterTheLast")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// THICK SKIN (Berserker_trunk_011): "Each critical strike you deal adds 1% of your Maximum HP to a barrier, up to 20%
	// of your Maximum HP. Damage you take removes the barrier before your health. The barrier is lost 4 seconds after your
	// last critical strike." One critical strike gives 1%; 25 give 20%; a blow the barrier can pay leaves health whole and
	// a larger one takes the rest from health; a strike at the cap still keeps it for 4 seconds more. THE CONTROLS: a blow
	// that is not critical adds nothing, and without the node a critical strike adds nothing.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FBerserkerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearGreataxe(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Struck = BerserkerEditCreatureAt(World, 2.0f, 0.0f, 100000000.0f);
	if (!TestNotNull(TEXT("set-up: a creature"), Struck))
	{
		return false;
	}
	const auto Land = [&Player, Struck](int32 Times, float CritRoll) -> int32
	{
		const CataclysmTestWorld::FScopedCritRoll Pinned(CritRoll);
		int32 Critical = 0;
		for (int32 Index = 0; Index < Times; ++Index)
		{
			FCataclysmDamageResult Resolved;
			Player.Strike(Struck, &Resolved);
			Critical += Resolved.bWasCritical ? 1 : 0;
		}
		return Critical;
	};

	Player.Take({});
	if (!TestEqual(TEXT("set-up: a blow whose roll is pinned at nought is critical"), Land(1, 0.0f), 1))
	{
		return false;
	}
	TestEqual(TEXT("control: without Thick Skin a critical strike adds no barrier"), Player.System->LeechAbsorbHeld(),
			  0.0f, 0.001f);

	Player.Take({{TEXT("Berserker_trunk_011"), 1, 0}});
	const float Max = Player.MaxHealth();
	if (!TestTrue(TEXT("set-up: the player has health"), Max > 100.0f)
		|| !TestEqual(TEXT("set-up: a blow whose roll is pinned at 100 is not critical"), Land(1, 100.0f), 0))
	{
		return false;
	}
	TestEqual(TEXT("control: a blow that is not critical adds nothing"), Player.System->LeechAbsorbHeld(), 0.0f, 0.001f);
	Land(1, 0.0f);
	TestEqual(TEXT("**one critical strike adds 1% of maximum health**"), Player.System->LeechAbsorbHeld(), 0.01f * Max,
			  0.01f);

	BerserkerEditBlow(Struck, Player.Character, 0.005f * Max);
	TestEqual(TEXT("**a blow smaller than the barrier takes nothing from health**"), Player.Health(), Max, 0.01f);
	TestTrue(TEXT("**it is taken from the barrier**"), Player.System->LeechAbsorbHeld() < 0.01f * Max - 0.01f);

	Land(25, 0.0f);
	TestEqual(TEXT("**25 more stop at 20%**"), Player.System->LeechAbsorbHeld(), 0.2f * Max, 0.05f);

	World->TimeSeconds += 3.9;
	UCataclysmRegeneration::ApplyStep(Player.Character, 0.25f, 0.0f);
	TestEqual(TEXT("**3.9 seconds after the last critical strike all of it is held**"), Player.System->LeechAbsorbHeld(),
			  0.2f * Max, 0.05f);
	Land(1, 0.0f);
	World->TimeSeconds += 3.9;
	UCataclysmRegeneration::ApplyStep(Player.Character, 0.25f, 0.0f);
	TestEqual(TEXT("**and a critical strike at the cap keeps it for 4 seconds more**"), Player.System->LeechAbsorbHeld(),
			  0.2f * Max, 0.05f);
	World->TimeSeconds += 0.2;
	UCataclysmRegeneration::ApplyStep(Player.Character, 0.25f, 0.0f);
	TestEqual(TEXT("**4.1 seconds after the last, all of it is lost**"), Player.System->LeechAbsorbHeld(), 0.0f, 0.001f);
	TestEqual(TEXT("and none of it is left in the shield damage takes first"), Player.System->TemporaryAbsorbHeld(), 0.0f,
			  0.001f);

	Land(5, 0.0f);
	BerserkerEditBlow(Struck, Player.Character, 0.5f * Max);
	TestEqual(TEXT("a blow larger than the barrier takes all of it"), Player.System->LeechAbsorbHeld(), 0.0f, 0.001f);
	TestTrue(TEXT("**and the rest from health**"), Player.Health() < Max - 1.0f && Player.Health() > 0.0f);
	return true;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerOneBarrierTest,
	"Cataclysm.BerserkerEdit.ThickSkinAndOpenWoundsFillOneBarrierToThirtyPercentThatThenDecays")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// "With Open Wounds, critical strikes and overleech fill one barrier: it holds up to 30%, and after those 4 seconds it
	// decays as overleech does instead of being lost." Leech of 10% at full health and then 40 critical strikes: one
	// barrier of 30%, not 10% and 20%, and not 50%. It is whole 3.9 seconds after the last critical strike, though no leech
	// has arrived since; past 4 it loses 1% of maximum health a second. OPEN WOUNDS TAKEN OFF AT 30% leaves Thick Skin's
	// 20%, which another critical strike does not pass and which goes whole after its 4 seconds; Thick Skin taken off as
	// well leaves nothing. THE CONTROL: Open Wounds alone, where a critical strike adds nothing and the decay begins a
	// second after the leech.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FBerserkerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearGreataxe(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Struck = BerserkerEditCreatureAt(World, 2.0f, 0.0f, 100000000.0f);
	if (!TestNotNull(TEXT("set-up: a creature"), Struck))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll AlwaysCritical(0.0f);
	const auto Leech = [&Player](float Amount)
	{
		FGameplayTagContainer Leeching;
		Leeching.AddTag(UCataclysmFervour::LeechTag());
		UCataclysmRegeneration::TopUp(*Player.System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(), Amount,
									  Leeching);
	};

	Player.Take({{TEXT("Berserker_trunk_006"), 1, 0}});
	float Max = Player.MaxHealth();
	Leech(0.1f * Max);
	Player.Strike(Struck);
	TestEqual(TEXT("control: with Open Wounds alone the barrier is the overleech, and a critical strike adds nothing"),
			  Player.System->LeechAbsorbHeld(), 0.1f * Max, 0.05f);
	World->TimeSeconds += 1.1;
	UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, 0.0f);
	TestEqual(TEXT("control: and 1.1 seconds after the leech it decays"), Player.System->LeechAbsorbHeld(), 0.09f * Max,
			  0.05f);
	Player.System->SpendTemporaryAbsorb(Player.System->TemporaryAbsorbHeld());

	Player.Take({{TEXT("Berserker_trunk_006"), 1, 0}, {TEXT("Berserker_trunk_011"), 1, 0}});
	Max = Player.MaxHealth();
	Leech(0.1f * Max);
	Player.Strike(Struck);
	TestEqual(TEXT("**with both, one critical strike adds its 1% to the overleech's 10%**"),
			  Player.System->LeechAbsorbHeld(), 0.11f * Max, 0.05f);
	for (int32 Index = 0; Index < 40; ++Index)
	{
		Player.Strike(Struck);
	}
	TestEqual(TEXT("**and 40 more fill the one barrier to 30%**"), Player.System->LeechAbsorbHeld(), 0.3f * Max, 0.1f);
	Leech(0.1f * Max);
	TestEqual(TEXT("which leech does not pass either"), Player.System->LeechAbsorbHeld(), 0.3f * Max, 0.1f);

	World->TimeSeconds += 3.9;
	UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, 0.0f);
	TestEqual(TEXT("**3.9 seconds after the last critical strike, leeching nothing, none of it has gone**"),
			  Player.System->LeechAbsorbHeld(), 0.3f * Max, 0.1f);
	World->TimeSeconds += 0.2;
	UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, 0.0f);
	TestEqual(TEXT("**past 4 seconds a second takes 1% of maximum health and not all of it**"),
			  Player.System->LeechAbsorbHeld(), 0.29f * Max, 0.1f);

	// OPEN WOUNDS TAKEN OFF ABOVE 20%, the coordinating session's case of 2026-12-21.
	const auto FillBoth = [&Player, Struck]()
	{
		Player.Take({{TEXT("Berserker_trunk_006"), 1, 0}, {TEXT("Berserker_trunk_011"), 1, 0}});
		for (int32 Index = 0; Index < 40; ++Index)
		{
			Player.Strike(Struck);
		}
	};
	FillBoth();
	TestEqual(TEXT("set-up: filled to 30% again"), Player.System->LeechAbsorbHeld(), 0.3f * Max, 0.1f);
	Player.Take({{TEXT("Berserker_trunk_011"), 1, 0}});
	Max = Player.MaxHealth();
	UCataclysmRegeneration::ApplyStep(Player.Character, 0.1f, 0.0f);
	TestEqual(TEXT("**Open Wounds taken off: the barrier is cut to Thick Skin's 20%**"), Player.System->LeechAbsorbHeld(),
			  0.2f * Max, 0.1f);
	TestEqual(TEXT("and the whole absorb with it"), Player.System->TemporaryAbsorbHeld(), 0.2f * Max, 0.1f);
	Player.Strike(Struck);
	TestEqual(TEXT("a critical strike does not take it past 20%"), Player.System->LeechAbsorbHeld(), 0.2f * Max, 0.1f);
	World->TimeSeconds += 4.1;
	UCataclysmRegeneration::ApplyStep(Player.Character, 0.1f, 0.0f);
	TestEqual(TEXT("**and it is all lost 4 seconds after that one, as with Thick Skin alone**"),
			  Player.System->LeechAbsorbHeld(), 0.0f, 0.01f);
	FillBoth();
	Player.Take({});
	UCataclysmRegeneration::ApplyStep(Player.Character, 0.1f, 0.0f);
	TestEqual(TEXT("**with both taken off none is left**"), Player.System->LeechAbsorbHeld(), 0.0f, 0.01f);
	TestEqual(TEXT("nor any absorb"), Player.System->TemporaryAbsorbHeld(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Iron Will
// ---------------------------------------------------------------------------

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerIronWillTest,
	"Cataclysm.BerserkerEdit.IronWillLeechesAFifthOfOverkillAndNobodyStunsThePlayerWhileItLeeches")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// IRON WILL (Berserker_leech_002): "20% of the damage your hits deal beyond an enemy's remaining life is leeched as
	// life. While you are leeching life, you cannot be stunned." A player with no leech but its class's kills a creature of
	// 100 health with a blow of 5,000 and is owed 20% of what went past, besides the class's share of the 100. THE CONTROLS:
	// the same kill by a player with no node owes nothing; a hit that does not kill, and a damage over time tick that does,
	// owe the class's share alone. THEN THE STUN: one is refused
	// while the leech is arriving, and takes hold 1.1 seconds after the last of it.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FBerserkerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearGreataxe(*this))
	{
		return false;
	}
	// Each kill is of a creature of its own, 20 metres from the others.
	int32 Made = 0;
	const auto Kill = [&Player, &Made, World](float CreatureHealth, bool bTick) -> FCataclysmDamageResult
	{
		Player.ForgetLeech();
		FCataclysmDamageResult Resolved;
		if (ACataclysmEnemyCharacter* Victim = BerserkerEditCreatureAt(World, 0.0f, 20.0f * ++Made, CreatureHealth))
		{
			FCataclysmHitDelivery Delivery;
			Delivery.bIsArea = true;
			Delivery.bIsDamageOverTime = bTick;
			UCataclysmSkillEffects::ApplyDirectDamage(Player.Character, Victim, 5000.0f, Delivery, &Resolved);
		}
		return Resolved;
	};

	Player.Take({});
	const FCataclysmDamageResult Without = Kill(100.0f, /*bTick=*/false);
	if (!TestTrue(TEXT("set-up: the blow goes past the creature's health"), Without.Overkill > 1000.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: without Iron Will the kill leeches nothing"), Player.LifeOwed(), 0.0f, 0.001f);

	Player.Take({{TEXT("Berserker_leech_002"), 1, 0}});
	const auto StunHolds = [&Player, World, &Made]() -> bool
	{
		ACataclysmEnemyCharacter* Stunner = BerserkerEditCreatureAt(World, 0.0f, 20.0f * ++Made, 100000.0f);
		return UCataclysmSkillEffects::ApplyStun(Stunner, Player.Character, /*DurationSeconds=*/0.5f, /*DamageDealt=*/0.0f,
												 /*bStunIsDesigned=*/true);
	};

	const float ClassShare = BerserkerEditClassLeech() / 100.0f;
	const FCataclysmDamageResult Alive = Kill(100000.0f, /*bTick=*/false);
	TestTrue(TEXT("set-up: the class leeches, and this hit leaves the creature alive"),
			 ClassShare > 0.0f && Alive.DealtToHealth > 1000.0f && Alive.Overkill <= 0.0f);
	TestEqual(TEXT("control: a hit that does not kill leeches the class's share alone"), Player.LifeOwed(),
			  ClassShare * Alive.DealtToHealth, 0.05f);
	const FCataclysmDamageResult Tick = Kill(100.0f, /*bTick=*/true);
	TestTrue(TEXT("set-up: the tick goes past the creature's health"), Tick.Overkill > 1000.0f);
	TestEqual(TEXT("control: a damage over time tick is not a hit, so its overkill leeches nothing"), Player.LifeOwed(),
			  ClassShare * Tick.DealtToHealth, 0.05f);

	const FCataclysmDamageResult With = Kill(100.0f, /*bTick=*/false);
	TestEqual(TEXT("**20% of what the hit dealt past the creature's life is owed as life**"), Player.LifeOwed(),
			  ClassShare * With.DealtToHealth + 0.2f * With.Overkill, 0.05f);

	Player.SetHealthShare(0.1f);
	const float Before = Player.Health();
	UCataclysmLeech::PayOutStep(Player.Character, 0.25f);
	TestTrue(TEXT("**and it arrives as life**"), Player.Health() > Before + 1.0f);
	TestFalse(TEXT("**while it is arriving a stun is refused**"), StunHolds());
	TestFalse(TEXT("and the player is not held"), UCataclysmSkillEffects::IsCrowdControlled(Player.Character));

	Player.ForgetLeech();
	World->TimeSeconds += 1.1;
	TestTrue(TEXT("**1.1 seconds after the last of it, a stun takes hold**"), StunHolds());
	return true;
}

// ---------------------------------------------------------------------------
// The First Oath: Vital Strikes
// ---------------------------------------------------------------------------

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerVitalStrikesTest,
	"Cataclysm.BerserkerEdit.VitalStrikesMakesEveryBlowOfAFullFervourAttackCriticalAndRaisesItsLeech")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// VITAL STRIKES (Berserker_capstone_25, option 3): "Your attack at maximum Fervour is always a critical strike, and
	// its life leech is increased by 1% for every 2 maximum Fervour you have." The critical strike roll is pinned at 99,
	// which only a chance of 100 passes. A swing at maximum Fervour strikes three creatures, all three critically, and
	// leeches half as much again at 100 maximum Fervour. THE CONTROLS: the same swing at half Fervour strikes none
	// critically and leeches the plain share, which is the class's and Bloodthirst's 2%, and so does one at maximum Fervour
	// without the option.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll OnlyACertainOne(99.0f);
	const FBerserkerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearGreataxe(*this))
	{
		return false;
	}
	UCataclysmStrikeSkill* Swing = Player.GrantSwing();
	const bool bThree = BerserkerEditCreatureAt(World, 1.5f, 0.0f, 100000000.0f)
		&& BerserkerEditCreatureAt(World, 0.0f, 1.5f, 100000000.0f)
		&& BerserkerEditCreatureAt(World, 0.0f, -1.5f, 100000000.0f);
	if (!TestNotNull(TEXT("set-up: a swing"), Swing) || !TestTrue(TEXT("set-up: three creatures"), bThree))
	{
		return false;
	}

	/** One swing at this share of the pool: how many hits, how many critical, and the life leeched per 100 dealt. */
	struct FSwung
	{
		int32 Hits = 0;
		int32 Critical = 0;
		float LeechPercent = 0.0f;
	};
	const auto SwingAt = [&Player, Swing, World](float Share) -> FSwung
	{
		Player.ForgetLeech();
		Player.SetFervour(Player.System->MaximumClassResource() * Share);
		FBerserkerEditHits Heard(World, Player.Character);
		Swing->SwingOnce();
		return {Heard.Hits, Heard.Critical, Heard.Dealt > 0.0f ? 100.0f * Player.LifeOwed() / Heard.Dealt : -1.0f};
	};

	const float Plain = BerserkerEditClassLeech() + 2.0f;
	Player.Take({{TEXT("Berserker_trunk_002"), 8, 0}});
	const FSwung Without = SwingAt(1.0f);
	if (!TestEqual(TEXT("set-up: a swing strikes all three"), Without.Hits, 3))
	{
		return false;
	}
	TestEqual(TEXT("control: without Vital Strikes none of the three is critical"), Without.Critical, 0);
	TestEqual(TEXT("control: and Bloodthirst at 8 points leeches 2% on top of the class's"), Without.LeechPercent, Plain,
			  0.01f);

	Player.Take({{TEXT("Berserker_trunk_002"), 8, 0}, {TEXT("Berserker_capstone_25"), 1, 3}});
	const float Maximum = Player.System->MaximumClassResource();
	const FSwung Half = SwingAt(0.5f);
	TestEqual(TEXT("control: at half Fervour the swing strikes three"), Half.Hits, 3);
	TestEqual(TEXT("control: none critically"), Half.Critical, 0);
	TestEqual(TEXT("control: and leeches the plain share"), Half.LeechPercent, Plain, 0.01f);

	const FSwung Full = SwingAt(1.0f);
	TestEqual(TEXT("at maximum Fervour the swing strikes three"), Full.Hits, 3);
	TestEqual(TEXT("**all three critically**"), Full.Critical, 3);
	TestEqual(TEXT("**and leeches 1% more for every 2 maximum Fervour**"), Full.LeechPercent,
			  Plain * (1.0f + FMath::FloorToFloat(Maximum / 2.0f) / 100.0f), 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// The Second Oath: Unstoppable, and Cut and Run
// ---------------------------------------------------------------------------

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerUnstoppableTest,
	"Cataclysm.BerserkerEdit.UnstoppableCountsTheNextAttacksAsAtMaximumFervourAndThenRunsOut")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// UNSTOPPABLE (Berserker_capstone_50, option 1): "Two-handed weapons only. After an attack at maximum Fervour, your
	// next attacks also count as attacks at maximum Fervour: one for every 25 maximum Fervour you have. Attacks counted
	// this way do not add more." SEEN THROUGH SEISMIC SLAM, whose shockwave runs 8 metres only from an attack at maximum
	// Fervour: a creature 6 metres ahead, past the 3 metre swing, is struck by nothing else. One swing at a full pool, and
	// then, at no Fervour, four more at 100 maximum Fervour send the shockwave and the fifth does not. THE CONTROLS:
	// without the option the swing after sends none; a swing that strikes nobody uses none up; a second swing at a full
	// pool stores no more; a one-handed weapon put on ends them, and gives none.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FBerserkerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearGreataxe(*this))
	{
		return false;
	}
	UCataclysmStrikeSkill* Swing = Player.GrantSwing();
	ACataclysmEnemyCharacter* Beside = BerserkerEditCreatureAt(World, 1.5f, 2.0f, 100000000.0f);
	ACataclysmEnemyCharacter* OnTheLine = BerserkerEditCreatureAt(World, 6.0f, 0.0f, 100000000.0f);
	if (!TestNotNull(TEXT("set-up: a swing"), Swing) || !TestTrue(TEXT("set-up: two creatures"), Beside && OnTheLine))
	{
		return false;
	}
	/** Swing once holding this much Fervour. Whether the shockwave struck the creature 6 metres ahead. */
	const auto Shockwave = [&Player, Swing, OnTheLine](float Held) -> bool
	{
		Player.SetFervour(Held);
		const float Before = BerserkerEditHealthOf(OnTheLine);
		Swing->SwingOnce();
		return BerserkerEditHealthOf(OnTheLine) < Before - 0.01f;
	};
	const auto Left = [&Player]() { return Player.System->AttacksCountedAtFullFervourLeft(); };

	Player.Take({{TEXT("Berserker_twoh_012"), 1, 0}});
	if (!TestTrue(TEXT("set-up: at maximum Fervour the shockwave reaches it"),
				  Shockwave(Player.System->MaximumClassResource())))
	{
		return false;
	}
	TestFalse(TEXT("control: without Unstoppable the next swing, at no Fervour, sends none"), Shockwave(0.0f));

	Player.Take({{TEXT("Berserker_twoh_012"), 1, 0}, {TEXT("Berserker_capstone_50"), 1, 1}});
	const float Maximum = Player.System->MaximumClassResource();
	const int32 Expected = FMath::FloorToInt32(Maximum / 25.0f);
	TestFalse(TEXT("control: before any attack at maximum Fervour a swing at none sends none"), Shockwave(0.0f));
	TestTrue(TEXT("a swing at maximum Fervour sends the shockwave"), Shockwave(Maximum));
	TestEqual(TEXT("**and leaves one counted attack for every 25 maximum Fervour**"), Left(), Expected);
	Shockwave(Maximum);
	TestEqual(TEXT("**a second at maximum Fervour uses none and stores no more**"), Left(), Expected);

	const TArray<FCataclysmPlayerEffect> Shown = UCataclysmPlayerEffects::EntriesFor(Player.Character);
	const FCataclysmPlayerEffect* Entry =
		Shown.FindByPredicate([](const FCataclysmPlayerEffect& Each) { return Each.Name == TEXT("Unstoppable"); });
	TestTrue(TEXT("the list above the bars says how many are left"), Entry && Entry->Stacks == Expected);

	// A SWING THAT STRIKES NOBODY, 200 metres away, and back.
	Player.Character->SetActorLocation(FVector(0.0f, -20000.0f, 0.0f));
	Shockwave(0.0f);
	Player.Character->SetActorLocation(FVector::ZeroVector);
	TestEqual(TEXT("control: a swing that strikes nobody uses none up"), Left(), Expected);

	for (int32 Index = 1; Index <= Expected; ++Index)
	{
		TestTrue(*FString::Printf(TEXT("**swing %d after it, at no Fervour, sends the shockwave**"), Index),
				 Shockwave(0.0f));
	}
	TestFalse(TEXT("**and the one after those sends none: counted attacks add no more**"), Shockwave(0.0f));
	TestEqual(TEXT("with none left"), Left(), 0);

	Shockwave(Maximum);
	TestEqual(TEXT("set-up: counted attacks again"), Left(), Expected);
	if (!Player.Wear(*this, TEXT("Weapon_Sword"), ECataclysmGearSlot::Weapon1))
	{
		return false;
	}
	TestEqual(TEXT("**two-handed weapons only: a sword put on ends them**"), Left(), 0);
	Shockwave(Maximum);
	TestEqual(TEXT("control: and a swing of it at maximum Fervour gives none"), Left(), 0);

	if (!Player.WearGreataxe(*this))
	{
		return false;
	}
	TestEqual(TEXT("and after that swing the greataxe put back on brings none back"), Left(), 0);
	Player.Take({{TEXT("Berserker_capstone_50"), 1, 1}, {TEXT("Berserker_capstone_200"), 1, 1}});
	const float Doubled = Player.System->MaximumClassResource();
	TestTrue(TEXT("set-up: Ragnarok doubles maximum Fervour"), Doubled > 1.9f * Maximum);
	Shockwave(Doubled);
	TestEqual(TEXT("**with Ragnarok, twice as many**"), Left(), FMath::FloorToInt32(Doubled / 25.0f));
	return true;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerCutAndRunTest,
	"Cataclysm.BerserkerEdit.CutAndRunMovesThePlayerBesideTheNearestEnemyToTheOneItKilledInFrenzy")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// CUT AND RUN (Berserker_capstone_50, option 2): "Dual wield only. While in Frenzy, each enemy you kill moves you to
	// the nearest other enemy you can see within 6 metres of it." Creatures along a line at 3, 7, 12 and 20 metres.
	// Killing the first moves the player beside the second, 4 metres on, and takes nothing from it; killing the second
	// moves the player on to the third, 5 metres past it; killing the third moves nobody, because the fourth stands 8
	// metres from it. THE CONTROL: the same first kill outside Frenzy moves nobody.
	const auto Run = [this](bool bInFrenzy) -> bool
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
		const FBerserkerEditPlayer Player(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearSwordAndAxe(*this))
		{
			return false;
		}
		Player.Take({{TEXT("Berserker_dw_001"), 1, 0}, {TEXT("Berserker_capstone_50"), 1, 2}});
		if (bInFrenzy)
		{
			Player.FillFervour();
		}
		if (!TestTrue(TEXT("set-up: in Frenzy or not, as asked"),
					  (Player.System->BerserkerState() == ECataclysmBerserkerState::Frenzy) == bInFrenzy))
		{
			return false;
		}
		ACataclysmEnemyCharacter* First = BerserkerEditCreatureAt(World, 3.0f, 0.0f, 100.0f);
		ACataclysmEnemyCharacter* Second = BerserkerEditCreatureAt(World, 7.0f, 0.0f, 100000.0f);
		ACataclysmEnemyCharacter* Third = BerserkerEditCreatureAt(World, 12.0f, 0.0f, 100000.0f);
		ACataclysmEnemyCharacter* Fourth = BerserkerEditCreatureAt(World, 20.0f, 0.0f, 100000.0f);
		if (!TestTrue(TEXT("set-up: four creatures"), First && Second && Third && Fourth))
		{
			return false;
		}
		const FVector Start = Player.Character->GetActorLocation();
		BerserkerEditBlow(Player.Character, First, 10000000.0f);
		if (!TestTrue(TEXT("set-up: the first dies"), UCataclysmSkillEffects::IsDead(First)))
		{
			return false;
		}
		if (!bInFrenzy)
		{
			TestEqual(TEXT("control: outside Frenzy a kill moves nobody"),
					  static_cast<float>(FVector::Dist2D(Start, Player.Character->GetActorLocation())), 0.0f, 1.0f);
			return true;
		}
		TestTrue(*FString::Printf(TEXT("**the player stands beside the second (%.2f m)**"),
								  BerserkerEditMetresBetween(Player.Character, Second)),
				 BerserkerEditMetresBetween(Player.Character, Second) < 2.0f);
		TestEqual(TEXT("and takes nothing from it"), BerserkerEditHealthOf(Second), 100000.0f, 0.01f);

		BerserkerEditBlow(Player.Character, Second, 10000000.0f);
		TestTrue(*FString::Printf(TEXT("**killing the second moves it on to the third (%.2f m)**"),
								  BerserkerEditMetresBetween(Player.Character, Third)),
				 BerserkerEditMetresBetween(Player.Character, Third) < 2.0f);

		const FVector BesideTheThird = Player.Character->GetActorLocation();
		BerserkerEditBlow(Player.Character, Third, 10000000.0f);
		TestTrue(TEXT("set-up: the third dies"), UCataclysmSkillEffects::IsDead(Third));
		TestEqual(TEXT("**and killing the third moves nobody: the fourth is 8 metres from it**"),
				  static_cast<float>(FVector::Dist2D(BesideTheThird, Player.Character->GetActorLocation())), 0.0f, 1.0f);
		return true;
	};
	const bool bControlRan = Run(/*bInFrenzy=*/false);
	const bool bRan = Run(/*bInFrenzy=*/true);
	return bControlRan && bRan;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerCutAndRunBlockedTest,
	"Cataclysm.BerserkerEdit.CutAndRunPassesOverAnEnemyBehindAWallAndNeverEndsInsideAPit")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// "THE NEAREST OTHER ENEMY YOU CAN SEE", the Shadow's two checks, ruled by the coordinating session on 2026-12-21. The
	// player at the origin kills a creature. The one nearest to the slain, 3 metres from it and 3 straight ahead of the
	// player, is behind a wall: it is passed over for the one 4 metres from the slain, and with no other the player stays
	// where it was. THE CONTROL: with no wall the player goes to the nearest. AND A PIT, whose blocker sight passes over,
	// covering the place where that control ends: the player still goes to the creature and stands beside the pit.
	enum class EBetween : uint8 { Nothing, Wall, Pit };
	struct FEnded
	{
		bool bUsable = false;
		FVector At = FVector::ZeroVector;
		float FromNearest = -1.0f;
		float FromOther = -1.0f;
		float BodyRadius = 0.0f;
	};
	const auto Kill = [this](EBetween Between, bool bAnother) -> FEnded
	{
		FEnded Ended;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return Ended;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
		const FBerserkerEditPlayer Player(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearSwordAndAxe(*this))
		{
			return Ended;
		}
		Player.Take({{TEXT("Berserker_dw_001"), 1, 0}, {TEXT("Berserker_capstone_50"), 1, 2}});
		Player.FillFervour();
		ACataclysmEnemyCharacter* Slain = BerserkerEditCreatureAt(World, 3.0f, 3.0f, 100.0f);
		ACataclysmEnemyCharacter* Nearest = BerserkerEditCreatureAt(World, 3.0f, 0.0f, 100000.0f);
		ACataclysmEnemyCharacter* Other = bAnother ? BerserkerEditCreatureAt(World, -1.0f, 3.0f, 100000.0f) : nullptr;
		// A WALL HALF WAY TO THE NEAREST; A PIT WHOSE EDGE LIES JUST PAST THE LINE TO IT, so the way out is to the side.
		const AActor* Obstacle = Between == EBetween::Wall
			? BerserkerEditObstacleAt(World, 1.5f, 0.0f, FName(TEXT("BlockAll")))
			: Between == EBetween::Pit
			? BerserkerEditObstacleAt(World, BerserkerEditPitX, BerserkerEditPitY, ACataclysmFloorObstacle::PitProfile)
			: nullptr;
		if (!TestTrue(TEXT("set-up: the creatures, and the obstacle when there is one"),
					  Slain && Nearest && (Other || !bAnother) && (Obstacle || Between == EBetween::Nothing)))
		{
			return Ended;
		}
		BerserkerEditBlow(Player.Character, Slain, 10000000.0f);
		Ended.bUsable = TestTrue(TEXT("set-up: it dies"), UCataclysmSkillEffects::IsDead(Slain));
		Ended.At = Player.Character->GetActorLocation();
		Ended.FromNearest = BerserkerEditMetresBetween(Player.Character, Nearest);
		Ended.FromOther = Other ? BerserkerEditMetresBetween(Player.Character, Other) : -1.0f;
		Ended.BodyRadius = UCataclysmTargeting::BodyRadiusOf(Player.Character);
		return Ended;
	};

	const FEnded Open = Kill(EBetween::Nothing, /*bAnother=*/true);
	const FEnded Walled = Kill(EBetween::Wall, /*bAnother=*/true);
	const FEnded Alone = Kill(EBetween::Wall, /*bAnother=*/false);
	const FEnded Pitted = Kill(EBetween::Pit, /*bAnother=*/false);
	if (!Open.bUsable || !Walled.bUsable || !Alone.bUsable || !Pitted.bUsable)
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CUT AND RUN: open %.2f m from the nearest; walled %.2f from it and %.2f from the other; "
								 "alone at %s; past the pit at %s, %.2f from the nearest"),
							Open.FromNearest, Walled.FromNearest, Walled.FromOther, *Alone.At.ToCompactString(),
							*Pitted.At.ToCompactString(), Pitted.FromNearest));
	TestTrue(TEXT("control: with no wall the player stands beside the nearest"), Open.FromNearest < 2.0f);
	TestTrue(TEXT("**one behind a wall is passed over for the next nearest**"), Walled.FromOther < 2.0f);
	TestEqual(TEXT("**and with no other the player stays where it was**"), static_cast<float>(Alone.At.Size2D()), 0.0f, 1.0f);
	const auto FromPit = [](const FVector& At) -> float
	{
		const double PastX = FMath::Max(0.0, FMath::Abs(At.X - 100.0 * BerserkerEditPitX) - 100.0);
		const double PastY = FMath::Max(0.0, FMath::Abs(At.Y - 100.0 * BerserkerEditPitY) - 100.0);
		return static_cast<float>(FMath::Sqrt(PastX * PastX + PastY * PastY));
	};
	TestTrue(TEXT("control: the place it goes to with no pit there is inside where the pit is"),
			 FromPit(Open.At) < Open.BodyRadius - 2.0f);
	TestTrue(*FString::Printf(TEXT("**with the pit it goes to the creature all the same (%.2f m from it)**"),
							  Pitted.FromNearest),
			 Pitted.FromNearest < 2.0f);
	TestTrue(*FString::Printf(TEXT("**and does not stand in the pit (%.1f cm from it, its body %.1f)**"), FromPit(Pitted.At),
							  Pitted.BodyRadius),
			 FromPit(Pitted.At) > Pitted.BodyRadius - 2.0f);
	return true;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerCutAndRunChasmTest,
	"Cataclysm.BerserkerEdit.CutAndRunPassesOverAnEnemyBesideWhichThePlayerWouldFallIntoAChasm")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// A MOVE THE PLAYER DID NOT CHOOSE NEVER ENDS IN A CHASM, the coordinating session's ruling of 2026-12-21. On a floor
	// carrying Those in the Dark the player stands on a cell beside a chasm's. The enemy nearest to the one it kills
	// stands on the chasm, where a creature does not fall: it is passed over for the next nearest, and with no other the
	// player stays. THE CONTROL: the same floor from the same seed without the row, where the player goes to that same
	// enemy, and to a place inside the chasm's ring. AND THE RING, NOT THE CELL: the corner of the chasm's cell is allowed.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FBerserkerEditPlayer Player(World);
	FBerserkerEditChasmFloor Floor(World, Player);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Player.IsUsable() && Floor.Mode)
		|| !Player.WearSwordAndAxe(*this)
		|| !TestTrue(TEXT("set-up: one of 20 seeds has a chasm and two empty cells in a row from it"), Floor.Find()))
	{
		return false;
	}

	struct FEnded
	{
		bool bUsable = false;
		FVector Began = FVector::ZeroVector;
		FVector At = FVector::ZeroVector;
		float FromNearest = -1.0f;
		float FromOther = -1.0f;
	};
	const auto Kill = [&](bool bChasms, bool bAnother) -> FEnded
	{
		FEnded Ended;
		if (!TestTrue(TEXT("set-up: the floor, and its chasm when the row is there"), Floor.Enter(bChasms)))
		{
			return Ended;
		}
		Player.Character->SetActorLocation(Floor.MiddleOf(Floor.Stand));
		Player.Take({{TEXT("Berserker_dw_001"), 1, 0}, {TEXT("Berserker_capstone_50"), 1, 2}});
		Player.FillFervour();
		// THE ONE TO KILL IS A METRE FROM THE PLAYER ON THE CHASM'S SIDE, so the enemy on the chasm is the nearer to it.
		const FVector Stood = Floor.MiddleOf(Floor.Stand);
		const FVector Toward = (Floor.MiddleOf(Floor.OnChasm) - Stood).GetSafeNormal2D();
		ACataclysmEnemyCharacter* Slain = BerserkerEditCreatureAt(World, Stood + 100.0f * Toward, 100.0f);
		ACataclysmEnemyCharacter* Nearest = BerserkerEditCreatureAt(World, Floor.MiddleOf(Floor.OnChasm), 100000.0f);
		ACataclysmEnemyCharacter* Other =
			bAnother ? BerserkerEditCreatureAt(World, Floor.MiddleOf(Floor.Elsewhere), 100000.0f) : nullptr;
		if (!TestTrue(TEXT("set-up: the creatures"), Slain && Nearest && (Other || !bAnother)))
		{
			return Ended;
		}
		Ended.Began = Player.Character->GetActorLocation();
		BerserkerEditBlow(Player.Character, Slain, 10000000.0f);
		Ended.bUsable = TestTrue(TEXT("set-up: it dies"), UCataclysmSkillEffects::IsDead(Slain));
		Ended.At = Player.Character->GetActorLocation();
		Ended.FromNearest = BerserkerEditMetresBetween(Player.Character, Nearest);
		Ended.FromOther = Other ? BerserkerEditMetresBetween(Player.Character, Other) : -1.0f;
		for (ACataclysmEnemyCharacter* Made : {Slain, Nearest, Other})
		{
			if (IsValid(Made))
			{
				Made->Destroy();
			}
		}
		return Ended;
	};

	const FEnded Open = Kill(/*bChasms=*/false, /*bAnother=*/true);
	const FEnded Passed = Kill(/*bChasms=*/true, /*bAnother=*/true);
	const FEnded Alone = Kill(/*bChasms=*/true, /*bAnother=*/false);
	if (!Open.bUsable || !Passed.bUsable || !Alone.bUsable)
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CUT AND RUN AND A CHASM: seed %d, chasm cell %s, stands on %s; with no chasm %.2f m from the "
								 "nearest; with it %.2f from it and %.2f from the other; alone it moved %.1f cm"),
							Floor.Seed, *Floor.OnChasm.ToString(), *Floor.Stand.ToString(), Open.FromNearest, Passed.FromNearest,
							Passed.FromOther, FVector::Dist2D(Alone.At, Alone.Began)));
	TestTrue(TEXT("control: with no chasm there the player stands beside the nearest"), Open.FromNearest < 2.0f);
	// THE LAST FLOOR ENTERED CARRIES THE CHASMS, and the places are the same in all three.
	TestTrue(TEXT("control: and that place is one the player would fall from, with the chasm there"),
			 Floor.Mode->APlayerWouldFallAt(Open.At));
	TestTrue(TEXT("**with the chasm there that enemy is passed over for the next nearest**"), Passed.FromOther < 2.0f);
	TestEqual(TEXT("**and with no other the player stays where it was**"),
			  static_cast<float>(FVector::Dist2D(Alone.At, Alone.Began)), 0.0f, 1.0f);
	TestFalse(TEXT("no move the player did not choose may end in the middle of the chasm"),
			  UCataclysmMovement::AutomaticMoveMayEndAt(Player.Character, Floor.MiddleOf(Floor.OnChasm)));
	TestTrue(TEXT("but the corner of its cell, outside the ring, is allowed"),
			 UCataclysmMovement::AutomaticMoveMayEndAt(
				 Player.Character, Floor.MiddleOf(Floor.OnChasm) + FVector(170.0f, 170.0f, 0.0f)));
	return true;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmSoulLashAndPyroclasmChasmTest,
	"Cataclysm.BerserkerEdit.SoulLashAndPyroclasmLeaveTheirUserAtAChasmsEdgeAsAWallWould")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// TWO OLDER MOVES THE PLAYER DOES NOT CHOOSE, by the same ruling: Soul Lash's drag to the farthest enemy it struck, and
	// the step of each of Pyroclasm's turns, each end "at the last point that is not over the chasm, as it does at a wall".
	// The player stands on the cell beside the chasm's and swings; the enemy stands on the chasm. THE CONTROL: the same
	// floor with no chasm, where each move ends inside the chasm's ring. With the chasm each still goes as far as the ring,
	// 2 metres from where the player stood, and no swing leaves the player inside it. THE TWO ROWS ARE WRITTEN HERE: the
	// tests of their delivery batches read what they move and which skill they reach.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FBerserkerEditPlayer Player(World);
	FBerserkerEditChasmFloor Floor(World, Player);
	if (!TestTrue(TEXT("set-up: a possessed player and a dungeon"), Player.IsUsable() && Floor.Mode)
		|| !Player.WearGreataxe(*this)
		|| !TestTrue(TEXT("set-up: one of 20 seeds has a chasm and two empty cells in a row from it"), Floor.Find()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Swing = Player.GrantSwing();
	if (!TestNotNull(TEXT("set-up: a swing"), Swing))
	{
		return false;
	}
	Swing->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=5; Angle=360"));

	struct FEnded
	{
		bool bUsable = false;
		FVector At = FVector::ZeroVector;
		float AlongCm = 0.0f;
		bool bLeftInTheRing = false;
	};
	/** `Swings` swings with a row of `Stat` at `Value`, the enemy `EnemyAtCm` from the player on the line over the chasm. */
	const auto Use = [&](const TCHAR* Stat, float Value, int32 Swings, float EnemyAtCm, bool bChasms) -> FEnded
	{
		FEnded Ended;
		if (!TestTrue(TEXT("set-up: the floor, and its chasm when the row is there"), Floor.Enter(bChasms)))
		{
			return Ended;
		}
		const FVector Stood = Floor.MiddleOf(Floor.Stand);
		const FVector Toward = (Floor.MiddleOf(Floor.OnChasm) - Stood).GetSafeNormal2D();
		Player.Character->SetActorLocation(Stood);
		Player.Take({});
		ACataclysmEnemyCharacter* Enemy = BerserkerEditCreatureAt(World, Stood + EnemyAtCm * Toward, 100000000.0f);
		if (!TestNotNull(TEXT("set-up: the enemy"), Enemy))
		{
			return Ended;
		}
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Value;
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers.Add(Row);
		Player.System->SetStatInputs(MoveTemp(Inputs));
		for (int32 Swung = 0; Swung < Swings; ++Swung)
		{
			Swing->SwingOnce();
			Ended.bLeftInTheRing =
				Ended.bLeftInTheRing || Floor.Mode->APlayerWouldFallAt(Player.Character->GetActorLocation());
		}
		Ended.bUsable = true;
		Ended.At = Player.Character->GetActorLocation();
		Ended.AlongCm = static_cast<float>(FVector::DotProduct(Ended.At - Stood, Toward));
		Enemy->Destroy();
		return Ended;
	};
	/** One of the two moves without the chasm and then with it. */
	const auto Compare = [&](const TCHAR* Named, const TCHAR* Stat, float Value, int32 Swings, float EnemyAtCm) -> bool
	{
		const FEnded Open = Use(Stat, Value, Swings, EnemyAtCm, /*bChasms=*/false);
		const FEnded Stopped = Use(Stat, Value, Swings, EnemyAtCm, /*bChasms=*/true);
		if (!Open.bUsable || !Stopped.bUsable)
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%s: seed %d; with no chasm it ends %.1f cm along; with one %.1f cm along"), Named,
								Floor.Seed, Open.AlongCm, Stopped.AlongCm));
		// THE FLOOR ENTERED LAST CARRIES THE CHASM, and the places are the same in both.
		TestTrue(*FString::Printf(TEXT("%s: control: with no chasm it ends where the player would fall with one"), Named),
				 Floor.Mode->APlayerWouldFallAt(Open.At));
		TestFalse(*FString::Printf(TEXT("%s: **no swing leaves the player where they would fall**"), Named),
				  Stopped.bLeftInTheRing);
		TestTrue(*FString::Printf(TEXT("%s: **and it goes as far as the ring's edge, 200 cm along (%.1f)**"), Named,
								  Stopped.AlongCm),
				 Stopped.AlongCm > 185.0f && Stopped.AlongCm < 201.0f);
		return true;
	};
	// SOUL LASH, one swing: to 150 cm short of an enemy 440 cm off. PYROCLASM, three turns of 150 cm toward one 400 cm off.
	const bool bLash = Compare(TEXT("Soul Lash"), UCataclysmStrikeSkill::StrikePullsYouToFarthestStat, 1.0f, 1, 440.0f);
	const bool bSpin = Compare(TEXT("Pyroclasm"), UCataclysmStrikeSkill::StrikeTurnsCarryYouMetresStat, 1.5f, 3, 400.0f);
	return bLash && bSpin;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerCutAndRunArenaTest,
	"Cataclysm.BerserkerEdit.CutAndRunPassesOverAnEnemyOutsideTheArenaThatHoldsThePlayer")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// NOR DOES IT TAKE THE PLAYER OUT OF A 1 ON 1 ARENA, the same ruling. A carrier 5 metres from the player raises its
	// ring, 8 metres round itself, by its own timed steps. The player kills a creature inside. The enemy nearest to the
	// slain stands outside the ring: it is passed over for the next nearest, which is inside; with no other the player
	// stays, and has not moved at all, so its standing-still clock runs on. The arena stands after both. THE CONTROL: the
	// same creatures in the same places and no arena, where the player goes to that same enemy.
	struct FEnded
	{
		bool bUsable = false;
		FVector At = FVector::ZeroVector;
		float FromOutside = -1.0f;
		float FromInside = -1.0f;
		float StillFor = -1.0f;
		bool bArenaStands = false;
	};
	const auto Kill = [this](bool bArena, bool bAnother) -> FEnded
	{
		FEnded Ended;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return Ended;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
		const FBerserkerEditPlayer Player(World);
		if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearSwordAndAxe(*this))
		{
			return Ended;
		}
		Player.Take({{TEXT("Berserker_dw_001"), 1, 0}, {TEXT("Berserker_capstone_50"), 1, 2}});
		ACataclysmEnemyCharacter* Carrier = BerserkerEditCreatureAt(World, -5.0f, 0.0f, 100000.0f);
		if (!TestNotNull(TEXT("set-up: the carrier"), Carrier))
		{
			return Ended;
		}
		if (bArena)
		{
			// THE CALL ON THE FIRST STEP, AND THE SECOND OF WARNING ON THE FOUR AFTER IT. The other creatures come after, since
			// the forming eats every ally inside.
			Carrier->ModifierRows.Add(FName(UCataclysmEnemyModifiers::OneOnOneRow));
			for (int32 Step = 0; Step < 5; ++Step)
			{
				UCataclysmEnemyModifiers::TimedStep(Carrier, 0.25f);
			}
		}
		if (!TestTrue(TEXT("set-up: an arena holds the player when one is asked for"),
					  (ACataclysmOneOnOneArena::Holding(Player.Character) != nullptr) == bArena))
		{
			return Ended;
		}
		// STILL FOR 5 SECONDS: the first sample remembers the place, and the second finds the player there.
		UCataclysmMovement::SampleStep(Player.Character);
		UCataclysmMovement::SampleStep(Player.Character);
		World->TimeSeconds += 5.0;
		Player.FillFervour();
		ACataclysmEnemyCharacter* Slain = BerserkerEditCreatureAt(World, 2.0f, 2.0f, 100.0f);
		ACataclysmEnemyCharacter* Outside = BerserkerEditCreatureAt(World, 6.0f, 0.0f, 100000.0f);
		ACataclysmEnemyCharacter* Inside = bAnother ? BerserkerEditCreatureAt(World, -2.0f, -1.0f, 100000.0f) : nullptr;
		if (!TestTrue(TEXT("set-up: the creatures"), Slain && Outside && (Inside || !bAnother)))
		{
			return Ended;
		}
		if (bArena)
		{
			// A PLACE INSIDE, 7.5 METRES FROM THE CENTRE: allowed by itself, and not beside a creature that is outside.
			const FVector NearTheRing(250.0f, 0.0f, 0.0f);
			TestTrue(TEXT("control: a move may end at a place inside the arena"),
					 UCataclysmMovement::AutomaticMoveMayEndAt(Player.Character, NearTheRing));
			TestFalse(TEXT("but not at that place beside a creature outside it"),
					  UCataclysmMovement::AutomaticMoveMayEndAt(Player.Character, NearTheRing, Outside));
		}
		BerserkerEditBlow(Player.Character, Slain, 10000000.0f);
		Ended.bUsable = TestTrue(TEXT("set-up: it dies"), UCataclysmSkillEffects::IsDead(Slain));
		Ended.At = Player.Character->GetActorLocation();
		Ended.FromOutside = BerserkerEditMetresBetween(Player.Character, Outside);
		Ended.FromInside = Inside ? BerserkerEditMetresBetween(Player.Character, Inside) : -1.0f;
		Ended.StillFor = Player.System->SecondsSinceMoved();
		// THE STEP THAT ENDS AN ARENA ITS PLAYER HAS LEFT.
		UCataclysmEnemyModifiers::TimedStep(Carrier, 0.25f);
		Ended.bArenaStands = ACataclysmOneOnOneArena::Holding(Player.Character) != nullptr;
		return Ended;
	};

	const FEnded Open = Kill(/*bArena=*/false, /*bAnother=*/true);
	const FEnded Passed = Kill(/*bArena=*/true, /*bAnother=*/true);
	const FEnded Alone = Kill(/*bArena=*/true, /*bAnother=*/false);
	if (!Open.bUsable || !Passed.bUsable || !Alone.bUsable)
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("CUT AND RUN AND AN ARENA: with none %.2f m from the one outside; with one %.2f from it and "
								 "%.2f from the one inside; alone at %s, still for %.2f s"),
							Open.FromOutside, Passed.FromOutside, Passed.FromInside, *Alone.At.ToCompactString(),
							Alone.StillFor));
	TestTrue(TEXT("control: with no arena the player stands beside the nearest, 6 metres off"), Open.FromOutside < 2.0f);
	TestEqual(TEXT("control: and that move begins its standing-still clock again"), Open.StillFor, 0.0f, 0.01f);
	TestTrue(TEXT("**with the arena that enemy is passed over for the next nearest, inside**"), Passed.FromInside < 2.0f);
	TestTrue(TEXT("**and the arena still stands**"), Passed.bArenaStands);
	TestEqual(TEXT("**with no other the player stays where it was**"), static_cast<float>(Alone.At.Size2D()), 0.0f, 1.0f);
	TestEqual(TEXT("**and has stood still for all of the 5 seconds**"), Alone.StillFor, 5.0f, 0.01f);
	TestTrue(TEXT("and the arena still stands"), Alone.bArenaStands);
	return true;
}

// ---------------------------------------------------------------------------
// The Final Vows: Crimson Pact, and Eternal Hunger
// ---------------------------------------------------------------------------

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerCrimsonPactTest,
	"Cataclysm.BerserkerEdit.CrimsonPactLeechesTwiceFromCriticalStrikesAndNothingFromAnyOtherBlow")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// CRIMSON PACT (Berserker_capstone_100, option 3): "Only your critical strikes leech life, and they leech twice as
	// much." Bloodthirst at 8 points is 2% of a melee hit on top of the class's own. THE CONTROL is the player holding
	// Bloodthirst alone, whose hits leech that sum critical or not. With the option a plain hit starts no payment and a
	// critical one owes twice the sum. AND RETALIATION,
	// which is never a critical strike, leeches nothing for a holder, asked of Feast's leech, which is not melee only.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FBerserkerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Struck = BerserkerEditCreatureAt(World, 2.0f, 0.0f, 100000000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and a creature"), Player.IsUsable() && Struck)
		|| !Player.WearGreataxe(*this))
	{
		return false;
	}
	/** The life one hit owes, in per cent of what it dealt, with its critical strike roll pinned. */
	const auto LeechOf = [this, &Player, Struck](bool bCritical) -> float
	{
		const CataclysmTestWorld::FScopedCritRoll Pinned(bCritical ? 0.0f : 100.0f);
		Player.ForgetLeech();
		FCataclysmDamageResult Resolved;
		const float Dealt = Player.Strike(Struck, &Resolved);
		TestTrue(TEXT("set-up: the hit is critical as asked"), Resolved.bWasCritical == bCritical);
		return Dealt > 0.0f ? 100.0f * Player.LifeOwed() / Dealt : -1.0f;
	};

	Player.Take({{TEXT("Berserker_trunk_002"), 8, 0}});
	const float Plain = BerserkerEditClassLeech() + 2.0f;
	TestEqual(TEXT("control: Bloodthirst alone leeches 2% and the class's share of a plain hit"), LeechOf(false), Plain,
			  0.01f);
	TestEqual(TEXT("control: and the same of a critical one"), LeechOf(true), Plain, 0.01f);
	Player.Take({{TEXT("Berserker_trunk_002"), 8, 0}, {TEXT("Berserker_capstone_100"), 1, 3}});
	TestEqual(TEXT("**with Crimson Pact a plain hit leeches nothing**"), LeechOf(false), 0.0f, 0.001f);
	TestEqual(TEXT("**and a critical one twice as much**"), LeechOf(true), 2.0f * Plain, 0.01f);

	const auto RetaliationLeech = [&Player]() -> float
	{
		Player.SetFervour(Player.System->MaximumClassResource());
		Player.ForgetLeech();
		UCataclysmLeech::NoteRetaliation(Player.System, 1000.0f);
		return Player.LifeOwed();
	};
	Player.Take({{TEXT("Berserker_leech_006"), 10, 0}});
	const float FeastLeech = RetaliationLeech();
	TestTrue(*FString::Printf(TEXT("control: Feast's leech is paid on retaliation, past the class's own (%.1f)"), FeastLeech),
			 FeastLeech > 20.0f * BerserkerEditClassLeech());
	Player.Take({{TEXT("Berserker_leech_006"), 10, 0}, {TEXT("Berserker_capstone_100"), 1, 3}});
	TestEqual(TEXT("**and with Crimson Pact it is not**"), RetaliationLeech(), 0.0f, 0.001f);
	return true;
}

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerEternalHungerTest,
	"Cataclysm.BerserkerEdit.EternalHungerDoublesLeechPaysItAtOnceAndLetsNothingElseRestoreLife")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// ETERNAL HUNGER (Berserker_capstone_200, option 3): "Your life leech is doubled and applied instantly. You cannot
	// recover life in any other way: regeneration, potions, healing and life on kill restore nothing, and neither do
	// Undying, Crimson Tide or Feast." Each line is measured first on the same player without the option, THE CONTROL. A
	// hit owes twice what the class and Bloodthirst owe without it, and one quarter-second step pays all of it. A second of
	// regeneration, a potion's heal and a plain heal restore nothing. Undying still leaves 1 health for all the Fervour, and
	// restores none of the 50% it would.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);
	const FBerserkerEditPlayer Player(World);
	ACataclysmEnemyCharacter* Struck = BerserkerEditCreatureAt(World, 2.0f, 0.0f, 100000000.0f);
	if (!TestTrue(TEXT("set-up: a possessed player and a creature"), Player.IsUsable() && Struck)
		|| !Player.WearGreataxe(*this))
	{
		return false;
	}

	for (const bool bHungry : {false, true})
	{
		const TCHAR* Who = bHungry ? TEXT("with Eternal Hunger") : TEXT("control, without it");
		TArray<FBerserkerEditPick> Picks = {{TEXT("Berserker_trunk_002"), 8, 0}, {TEXT("Berserker_leech_004"), 1, 0}};
		if (bHungry)
		{
			Picks.Add({TEXT("Berserker_capstone_200"), 1, 3});
		}
		Player.Take(Picks);
		const float Max = Player.MaxHealth();

		Player.SetHealthShare(0.1f);
		Player.ForgetLeech();
		const float Dealt = Player.Strike(Struck);
		const float Owed = Player.LifeOwed();
		const float Plain = BerserkerEditClassLeech() + 2.0f;
		TestEqual(*FString::Printf(TEXT("%s: a hit leeches %s"), Who,
								   bHungry ? TEXT("twice the plain share") : TEXT("the plain share")),
				  Dealt > 0.0f ? 100.0f * Owed / Dealt : -1.0f, bHungry ? 2.0f * Plain : Plain, 0.01f);
		float Before = Player.Health();
		UCataclysmLeech::PayOutStep(Player.Character, 0.25f);
		TestEqual(*FString::Printf(TEXT("%s: one quarter-second step pays %s"), Who,
								   bHungry ? TEXT("all of it") : TEXT("a twelfth of it")),
				  Player.Health() - Before, bHungry ? Owed : Owed / 12.0f, 0.05f);
		Player.ForgetLeech();

		const auto Restored = [&Player](TFunctionRef<void()> Heal) -> float
		{
			Player.SetHealthShare(0.1f);
			const float Was = Player.Health();
			Heal();
			return Player.Health() - Was;
		};
		const auto Says = [this, bHungry, Who](const TCHAR* What, float Got)
		{
			if (bHungry)
			{
				TestEqual(*FString::Printf(TEXT("**%s: %s restores nothing**"), Who, What), Got, 0.0f, 0.001f);
			}
			else
			{
				TestTrue(*FString::Printf(TEXT("%s: %s restores life (%.2f)"), Who, What, Got), Got > 1.0f);
			}
		};
		Says(TEXT("a second of regeneration"), Restored([&Player]()
		{
			UCataclysmRegeneration::ApplyStep(Player.Character, 1.0f, 100.0f);
		}));
		Says(TEXT("a potion"), Restored([&Player]()
		{
			UCataclysmRegeneration::TopUp(*Player.System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(), 50.0f,
										  FGameplayTagContainer(), 1.0f, /*bFromAPotion=*/true);
		}));
		Says(TEXT("a plain heal, as life on kill is"), Restored([&Player]()
		{
			UCataclysmRegeneration::TopUp(*Player.System, Vital::GetHealthAttribute(), Vital::GetMaxHealthAttribute(),
										  50.0f);
		}));

		Player.SetHealthShare(0.5f);
		Player.SetFervour(100.0f);
		BerserkerEditBlow(Struck, Player.Character, 100.0f * Max);
		// BELOW HALF RATHER THAN NOUGHT, since being struck can itself give a War player Fervour.
		TestTrue(*FString::Printf(TEXT("%s: Undying spends the Fervour on a killing blow (%.1f left)"), Who,
								  Player.Fervour()), Player.Fervour() < 50.0f);
		if (bHungry)
		{
			TestEqual(TEXT("**with Eternal Hunger: Undying leaves 1 health and restores nothing**"), Player.Health(), 1.0f,
					  0.01f);
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("control: Undying restores life past 1 (%.1f)"), Player.Health()),
					 Player.Health() > 0.4f * Max);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Weaving
// ---------------------------------------------------------------------------

CATACLYSM_BERSERKER_EDIT_TEST(FCataclysmBerserkerWeavingTest,
	"Cataclysm.BerserkerEdit.WeavingsStackInFrenzyCostsThreeFervourWhateverItsPoints")
{
	using namespace CataclysmBerserkerTreeEditTest;
	// WEAVING (Berserker_dw_003): "While in Frenzy, each stack you gain costs 3 Fervour". Its row paid 3 A POINT until
	// 2026-12-21, so 8 points cost 24. A dual wielder in Frenzy holding 90 Fervour uses a different melee skill: 87 are
	// left at 1 point and at 8. THE CONTROL: outside Frenzy the stack costs nothing.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FBerserkerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()) || !Player.WearSwordAndAxe(*this))
	{
		return false;
	}
	const FGameplayTagContainer Melee = BerserkerEditMelee();
	const auto CostOfAStack = [&Player, &Melee]() -> float
	{
		Player.SetFervour(90.0f);
		Player.System->ActOnEvent(FName(TEXT("different_melee_skill_used")), &Melee);
		return 90.0f - Player.Fervour();
	};
	for (const int32 Points : {1, 8})
	{
		Player.Take({{TEXT("Berserker_dw_001"), 1, 0}, {TEXT("Berserker_dw_003"), Points, 0}});
		TestEqual(*FString::Printf(TEXT("control: at %d points a stack outside Frenzy costs nothing"), Points),
				  CostOfAStack(), 0.0f, 0.001f);
		Player.FillFervour();
		if (!TestTrue(TEXT("set-up: in Frenzy"), Player.System->BerserkerState() == ECataclysmBerserkerState::Frenzy))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("**at %d points a stack in Frenzy costs 3**"), Points), CostOfAStack(), 3.0f,
				  0.001f);
	}
	return true;
}

#undef CATACLYSM_BERSERKER_EDIT_TEST

#endif // WITH_AUTOMATION_TESTS
