// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAreaShareOnAllies.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * THE WAR WEAPON SKILLS (issue #2972), slice WS1 (2026-11-28): the five on-hit keys W1 to W5, Earthquake's row, and
 * Colossus's share. See the decisions entry "The War weapon skills, slice WS1".
 */
namespace CataclysmWarSkillsTest
{
	using CataclysmTestWorld::MakeWorldThatHasBegunPlay;

	/** A creature with a class resource pool of 100 holding `Held`. */
	struct FWarSkillsCreature
	{
		FWarSkillsCreature(UWorld* World, const FVector& At, float Held = 0.0f)
		{
			Body = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
			System = Body ? Cast<UCataclysmAbilitySystemComponent>(Body->GetAbilitySystemComponent()) : nullptr;
			if (System)
			{
				System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Body));
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												100.0f);
				System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Held);
				System->SetStatInputs({});
			}
		}
		bool IsUsable() const { return Body && System; }
		ACataclysmEnemyCharacter* Body = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A strike of the War skills' tests, its parameters read from `Text` as the generated table's cell is. */
	UCataclysmStrikeSkill* WarSkillsStrike(UObject* Outer, const FString& Text)
	{
		UCataclysmStrikeSkill* Strike = NewObject<UCataclysmStrikeSkill>(Outer);
		Strike->SkillName = TEXT("War Skills Test Strike");
		Strike->Params = UCataclysmSkillShapes::ParseParams(Text);
		return Strike;
	}

	/**
	 * BATTLE RAGE'S CELL, AS `game/Data/WeaponSkills.csv` HOLDS IT for `War_Axe_Support` (W6, issue #2972).
	 * `tools/tests/test_war_skills_grants.py` compares this text with the generated table's, because these tests read
	 * the cell and not the DataTable asset, which only the editor regenerates.
	 */
	const TCHAR* const BattleRageCell =
		TEXT("Duration=8; Grants=damage:increased:15,attack_speed:increased:20; KillRefreshesDuration=1");

	/**
	 * A character whose stat line the gear refresh writes: an actor with all five attribute sets, an equipment component
	 * wearing a +0 Axe (1.25 swings a second, no attack speed implicit), refreshed once, with mana to spare. The rig of
	 * `CataclysmEquipmentTests.cpp`'s `FScopedCharacter`, because a self buff's `Grants` on an attribute reach it
	 * through that refresh (`UCataclysmAbilitySystemComponent::AddSkillBuffStatLine`), and a character with no
	 * equipment component gets no line.
	 */
	struct FWarSkillsWearer
	{
		explicit FWarSkillsWearer(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>();
			if (!Actor)
			{
				return;
			}
			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			// Raw pointers, not TObjectPtr: AddAttributeSetSubobject deduces its type from the argument.
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmPrimaryAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);

			Equipment = NewObject<UCataclysmEquipmentComponent>(Actor);
			Equipment->RegisterComponent();
			FCataclysmItem Axe;
			Axe.Base = FName(TEXT("Weapon_Axe"));
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
			bArmed = Equipment->Equip(Axe, Removed, AlsoRemoved, Went) == ECataclysmEquipResult::Equipped;
			Equipment->RefreshAttributes(System);

			// AFTER THE REFRESH, which writes the maximum; the maximum first, which the pool is held to.
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		~FWarSkillsWearer()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		bool IsUsable() const { return Actor && System && Equipment && bArmed; }

		float Read(const FGameplayAttribute& Attribute) const { return System->GetNumericAttribute(Attribute); }

		float AttackSpeed() const { return Read(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute()); }

		/** A hundred damage after the skill-scoped modifiers the character carries, asked with no skill's tags. */
		float HundredDamage() const
		{
			return UCataclysmStatPipeline::Evaluate(100.0f, System->GetStatModifiers(), FGameplayTagContainer()).Final;
		}

		/** Grant a self buff reading `Cell` into the Support slot, at level 100, and return its live instance. */
		UCataclysmSelfBuffSkill* GrantBuff(const FString& Cell, const FString& Name = TEXT("Battle Rage"))
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/100, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSelfBuffSkill* Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Buff)
			{
				Buff->SkillName = Name;
				Buff->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Buff->SkillTags = UCataclysmSkillShapes::TagsFromCell(
					TEXT("Item.Weapon.Axe, Element.War, Stat.Offense.Global, Stat.Offense.Speed, Slot.Support"));
			}
			return Buff;
		}

		bool Use(UCataclysmSelfBuffSkill* Buff) const
		{
			return Buff && System->TryActivateAbility(Buff->GetCurrentAbilitySpecHandle(),
													  /*bAllowRemoteActivation=*/false)
				&& Buff->IsActive();
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
		bool bArmed = false;
	};

	// -----------------------------------------------------------------------
	// Slice WS2's rigs for W11, Haymaker's impact and Sundering Throw's recall (issue #2972, 2026-11-28).
	// -----------------------------------------------------------------------

	constexpr float WarSkillsMetre = 100.0f;

	/** What a fighter's weapon deals, so damage figures compare exactly. */
	constexpr float WarSkillsWeaponDamage = 100.0f;

	/**
	 * THE THREE CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_Spear_Movement`, `War_Fist_Heavy` and
	 * `War_Greatsword_Special`. `tools/tests/test_war_skills_ws2_keys.py` compares each with the generated table's, as
	 * `BattleRageCell` above is compared, because these tests read the cell and not the DataTable asset.
	 */
	const TCHAR* const CavalryChargeCell =
		TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; ForcedMovement=Drag; SetsOffTrapsWithin=3");
	const TCHAR* const HaymakerCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; WallImpactPercent=100");
	const TCHAR* const SunderingThrowCell =
		TEXT("Range=12; Radius=1.5; Pierce=99; Speed=1800; LandsAtAim=1; GroundRadius=2; GroundDuration=5; "
			 "GroundPercent=20; GroundAilment=Bleed; DisarmsUntilRecalled=1");

	/**
	 * A fighter a sphere search finds, carrying health, mana and a weapon's damage: the rig of
	 * `CataclysmSkillTemplateTests.cpp`'s `FScopedFighter`, named for this file because a unity build joins test files.
	 * `bStoppedByWalls` makes its sphere block the world's static geometry, so a swept shove stops at a wall; it
	 * overlaps everything else, so fighters pass through one another as they do in that file.
	 */
	struct FWarSkillsFighter
	{
		FWarSkillsFighter(UWorld* World, const FVector& Where, bool bStoppedByWalls = false)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			if (!Actor)
			{
				return;
			}
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			if (bStoppedByWalls)
			{
				Sphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
			}
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			// Raw pointers, not TObjectPtr: AddAttributeSetSubobject deduces its type from the argument.
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);

			// THE MAXIMUM FIRST, which the pool is held to. Big enough that nothing here dies part way through.
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), WarSkillsWeaponDamage);
		}

		~FWarSkillsFighter()
		{
			if (Actor)
			{
				Actor->Destroy();
			}
		}

		bool IsUsable() const { return Actor && System; }

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/** Grant `T` reading `Cell` into `Slot`, at level 100, and return its live instance. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const FString& Cell, const FString& Name) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = Name;
				Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
			}
			return Instance;
		}

		bool Use(UGameplayAbility* Ability) const
		{
			return Ability && System->TryActivateAbility(Ability->GetCurrentAbilitySpecHandle(),
														 /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A block of the world's static geometry centred at `At`, blocking everything, as a dungeon wall does. */
	AActor* WarSkillsWall(UWorld* World, const FVector& At, const FVector& HalfExtent)
	{
		AActor* Wall = World->SpawnActor<AActor>(At, FRotator::ZeroRotator);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(HalfExtent);
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(At);
		return Wall;
	}

	/**
	 * A player standing at `Home` that can place skill traps: a pool of 100 holding 100, every slot a trap's. The rig
	 * of `CataclysmSaboteurTrapTimingTests.cpp`'s `FTrapTimingPlayer`, named for this file.
	 */
	struct FWarSkillsTrapper
	{
		FWarSkillsTrapper(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = 1.0f;
			FCataclysmStatInputs Line;
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.Add(FName(TEXT("skill_slot_is_a_trap")), Line);
			System->SetStatInputs(MoveTemp(Stats));
		}

		bool IsUsable() const { return Character && System; }

		/** A Heavy trap placed `Ahead` metres east of home, or null. */
		ACataclysmMinion* Place(float Ahead) const
		{
			return ACataclysmMinion::PlaceSkillTrap(Character, ECataclysmAbilitySlot::Heavy,
													Character->GetActorLocation()
														+ FVector(Ahead * WarSkillsMetre, 0.0f, 0.0f));
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** The only ground zone `Owner` left in `World`, or null when it left none or more than one. */
	ACataclysmGroundZone* WarSkillsOnlyZoneOf(UWorld* World, const AActor* Owner)
	{
		ACataclysmGroundZone* Found = nullptr;
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner)
			{
				Found = *It;
				++Count;
			}
		}
		return Count == 1 ? Found : nullptr;
	}

	// -----------------------------------------------------------------------
	// Slice WS2's last two rows, Warcry and Sundering Arc (issue #2972, ruled by the coordinating session 2026-11-28).
	// -----------------------------------------------------------------------

	/**
	 * THE TWO CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_Warhammer_Support` and `War_Greataxe_Heavy`.
	 * `tools/tests/test_war_skills_warcry_and_sundering_arc.py` compares each with the generated table's.
	 */
	const TCHAR* const WarcryCell =
		TEXT("Radius=10; Taunts=5; Duration=5; Grants=damage_taken:more:-20,damage:increased:25");
	const TCHAR* const SunderingArcCell = TEXT("Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20");

	/**
	 * A creature on the monsters' side at `At`, with health to spare, its archetype row set to `Row`, and the three
	 * defences a blow's size could otherwise depend on set by hand: `Armour` (armour mitigates a bigger hit by a smaller
	 * share, so two targets compared for a ratio must carry the same), no evasion and no block. The row is set after the
	 * spawn, as only the name is read by `UCataclysmEnemyStrength::IsHeavilyArmoured`.
	 */
	ACataclysmEnemyCharacter* WarSkillsMonsterAt(UWorld* World, const FVector& At, FName Row, float Armour = 0.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (!Made)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(100000.0f);
		Made->ArchetypeRow = Row;
		if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
		{
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), Armour);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		}
		return Made;
	}

	/** Health `Creature` has lost from the 100000 `WarSkillsMonsterAt` gave it. */
	float WarSkillsHealthLost(const ACataclysmEnemyCharacter* Creature)
	{
		const UAbilitySystemComponent* System = Creature ? Creature->GetAbilitySystemComponent() : nullptr;
		return System ? 100000.0f - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsKeysParseTest,
	"Cataclysm.WarSkills.TheFiveOnHitKeysAreReadFromTheCell",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** W1 to W5 read from one cell, and each one's default when absent: chance 100, magnitude 1, cap 1, the rest nought. */
bool FCataclysmWarSkillsKeysParseTest::RunTest(const FString&)
{
	FString Error;
	const FCataclysmSkillShapeParams Stated = UCataclysmSkillShapes::ParseParams(
		TEXT("Radius=3; Ailment=Bleed; AilmentChance=30; AilmentMagnitude=2; ArmourRemoved=20; ArmourRemovedDuration=8; "
			 "ArmourRemovedCap=0; DamageTakenIncreased=40; DamageTakenIncreasedDuration=6; Stagger=0.5"),
		&Error);
	TestTrue(TEXT("the cell reads with no error"), Error.IsEmpty());
	TestEqual(TEXT("AilmentChance"), Stated.AilmentChancePercent, 30.0f);
	TestEqual(TEXT("AilmentMagnitude"), Stated.AilmentMagnitude, 2.0f);
	TestEqual(TEXT("ArmourRemoved"), Stated.ArmourRemovedPercent, 20.0f);
	TestEqual(TEXT("ArmourRemovedDuration"), Stated.ArmourRemovedSeconds, 8.0f);
	TestEqual(TEXT("ArmourRemovedCap"), Stated.ArmourRemovedCap, 0);
	TestEqual(TEXT("DamageTakenIncreased"), Stated.DamageTakenIncreasedPercent, 40.0f);
	TestEqual(TEXT("DamageTakenIncreasedDuration"), Stated.DamageTakenIncreasedSeconds, 6.0f);
	TestEqual(TEXT("Stagger"), Stated.StaggerSeconds, 0.5f);
	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3"));
	TestEqual(TEXT("control: no AilmentChance is always"), Plain.AilmentChancePercent, 100.0f);
	TestEqual(TEXT("control: no AilmentMagnitude is one"), Plain.AilmentMagnitude, 1.0f);
	TestEqual(TEXT("control: no ArmourRemovedCap is one stack"), Plain.ArmourRemovedCap, 1);
	TestEqual(TEXT("control: no Stagger is none"), Plain.StaggerSeconds, 0.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsMarksTest,
	"Cataclysm.WarSkills.ALandedBlowLaysTheArmourRemovedTheDamageTakenAndTheStagger",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `ApplyStatedHitMarksTo`, on two targets: one struck by a strike stating none of the marks (the control), one by a strike
 * stating Earthquake's armour removed and stagger and Warlord's Decree's damage taken. Then a second blow of a capped
 * strike leaves one stack, and of an uncapped one (Annihilator's `ArmourRemovedCap=0`) two.
 */
bool FCataclysmWarSkillsMarksTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsCreature Player(World, FVector::ZeroVector);
	FWarSkillsCreature Plain(World, FVector(300.0f, 0.0f, 0.0f));
	FWarSkillsCreature Marked(World, FVector(-300.0f, 0.0f, 0.0f));
	FWarSkillsCreature Spun(World, FVector(0.0f, 300.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: four creatures"),
				  Player.IsUsable() && Plain.IsUsable() && Marked.IsUsable() && Spun.IsUsable()))
	{
		return false;
	}
	WarSkillsStrike(Player.Body, TEXT("Radius=3"))->ApplyStatedHitMarksTo(Player.Body, Plain.Body);
	TestEqual(TEXT("control: a strike stating no mark removes no armour"), Plain.System->ArmourRemovedPercentNow(), 0.0f);
	TestEqual(TEXT("control: and adds no damage taken"),
			  UCataclysmAbilitySystemComponent::PlacedDamageTakenPercentOn(Plain.System), 0.0f);
	TestFalse(TEXT("control: and staggers nothing"), UCataclysmSkillEffects::IsStaggered(Plain.Body));

	UCataclysmStrikeSkill* Quake = WarSkillsStrike(Player.Body,
		TEXT("Radius=6; ArmourRemoved=20; ArmourRemovedDuration=6; Stagger=0.5; DamageTakenIncreased=40; "
			 "DamageTakenIncreasedDuration=8"));
	Quake->ApplyStatedHitMarksTo(Player.Body, Marked.Body);
	TestEqual(TEXT("ArmourRemoved=20 removes 20% of its armour"), Marked.System->ArmourRemovedPercentNow(), 20.0f, 0.001f);
	TestEqual(TEXT("DamageTakenIncreased=40 adds 40% damage taken"),
			  UCataclysmAbilitySystemComponent::PlacedDamageTakenPercentOn(Marked.System), 40.0f, 0.001f);
	TestTrue(TEXT("Stagger=0.5 leaves it Staggered"), UCataclysmSkillEffects::IsStaggered(Marked.Body));
	Quake->ApplyStatedHitMarksTo(Player.Body, Marked.Body);
	TestEqual(TEXT("a second blow of the same strike holds one stack, 20%"), Marked.System->ArmourRemovedPercentNow(),
			  20.0f, 0.001f);

	UCataclysmStrikeSkill* Annihilator =
		WarSkillsStrike(Player.Body, TEXT("Radius=3.5; ArmourRemoved=5; ArmourRemovedDuration=6; ArmourRemovedCap=0"));
	Annihilator->SkillName = TEXT("War Skills Test Spin");
	Annihilator->ApplyStatedHitMarksTo(Player.Body, Spun.Body);
	Annihilator->ApplyStatedHitMarksTo(Player.Body, Spun.Body);
	TestEqual(TEXT("ArmourRemovedCap=0: two revolutions remove 10%"), Spun.System->ArmourRemovedPercentNow(), 10.0f,
			  0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsAilmentChanceTest,
	"Cataclysm.WarSkills.AnAilmentChanceRollsAndARollAboveItLaysNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `AilmentChance=30` with the roll pinned at 50 lays no bleed and at 10 lays one; with no chance stated a roll pinned at
 * 99 still lays it (the control: a row with no chance is always). `Cataclysm.SkillAilmentRoll`, at console priority.
 * The target's health is asked for the bleed (`DealtToHealth` 10).
 */
bool FCataclysmWarSkillsAilmentChanceTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SkillAilmentRoll"));
	if (!TestNotNull(TEXT("set-up: the roll's console variable"), Roll))
	{
		return false;
	}
	ON_SCOPE_EXIT { Roll->Set(-1.0f, ECVF_SetByConsole); };
	FWarSkillsCreature Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Chancy = WarSkillsStrike(Player.Body, TEXT("Radius=3; Ailment=Bleed; AilmentChance=30"));
	UCataclysmStrikeSkill* Always = WarSkillsStrike(Player.Body, TEXT("Radius=3; Ailment=Bleed"));
	const auto Lays = [World, &Player](UCataclysmStrikeSkill* Strike, float Pinned, float Y)
	{
		IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SkillAilmentRoll"))->Set(Pinned, ECVF_SetByConsole);
		FWarSkillsCreature Target(World, FVector(300.0f, Y, 0.0f));
		return Target.IsUsable() && Strike->ApplyStatedAilmentTo(Player.Body, Target.Body, /*DealtToHealth=*/10.0f);
	};
	TestFalse(TEXT("AilmentChance=30 with the roll at 50 lays nothing"), Lays(Chancy, 50.0f, 300.0f));
	TestTrue(TEXT("and with the roll at 10 lays the bleed"), Lays(Chancy, 10.0f, 600.0f));
	TestTrue(TEXT("control: no AilmentChance lays it with the roll at 99"), Lays(Always, 99.0f, 900.0f));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsColossusTest,
	"Cataclysm.WarSkills.ColossusFindsEarthquakeAndScalesItByTheFervourHeld",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Colossus's share, 25 at an empty pool rising in a straight line to 100 at a full one: 0.25, 0.625 and 1 at 0, 50 and
 * 100 Fervour. And the row it casts, found whatever weapon is held: `War_Warhammer_Heavy`, a Strike stating its 6 m, its
 * stagger and its armour removed.
 */
bool FCataclysmWarSkillsColossusTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsCreature Empty(World, FVector::ZeroVector, 0.0f);
	FWarSkillsCreature Half(World, FVector(300.0f, 0.0f, 0.0f), 50.0f);
	FWarSkillsCreature Full(World, FVector(600.0f, 0.0f, 0.0f), 100.0f);
	if (!TestTrue(TEXT("set-up: three creatures"), Empty.IsUsable() && Half.IsUsable() && Full.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("an empty pool casts at 25%"), Empty.System->ColossusShare(25.0f), 0.25f, 0.0001f);
	TestEqual(TEXT("half a pool at 62.5%"), Half.System->ColossusShare(25.0f), 0.625f, 0.0001f);
	TestEqual(TEXT("a full pool at 100%"), Full.System->ColossusShare(25.0f), 1.0f, 0.0001f);

	FCataclysmWeaponSkill Earthquake;
	if (!TestTrue(TEXT("Earthquake is found by its row's name"),
				  UCataclysmTriggeredSkill::FindSkillRowNamed(
					  FName(UCataclysmAbilitySystemComponent::ColossusSkillRow), TEXT("War"), Earthquake)))
	{
		return false;
	}
	TestEqual(TEXT("it is a Strike"), Earthquake.Shape, ECataclysmSkillShape::Strike);
	TestEqual(TEXT("of 6 metres"), Earthquake.Params.RadiusCm, 600.0f, 0.01f);
	TestEqual(TEXT("staggering for 0.5 s"), Earthquake.Params.StaggerSeconds, 0.5f, 0.0001f);
	TestEqual(TEXT("removing 20% armour"), Earthquake.Params.ArmourRemovedPercent, 20.0f, 0.0001f);
	FCataclysmWeaponSkill Missing;
	TestFalse(TEXT("control: a name no row has is not found"),
			  UCataclysmTriggeredSkill::FindSkillRowNamed(FName(TEXT("War_No_Such_Row")), TEXT("War"), Missing));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsBackwardTest,
	"Cataclysm.WarSkills.ABackwardBlinkLandsItsRangeAwayFromTheAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * W12, Recoil Dash (accepted 2026-11-28): `Backward=1` is read from the cell, and a backward move from the origin aimed
 * 5 m east lands 6 m WEST, further from the aim than it started; aimed at its own feet, it goes away from where it
 * faces. Recoil Dash's own row states it. THE CONTROL: a row with no `Backward` reads false.
 */
bool FCataclysmWarSkillsBackwardTest::RunTest(const FString&)
{
	TestTrue(TEXT("Backward=1 is read"), UCataclysmSkillShapes::ParseParams(TEXT("Mode=Blink; Range=6; Backward=1")).bBackward);
	TestFalse(TEXT("control: no Backward is a forward blink"),
			  UCataclysmSkillShapes::ParseParams(TEXT("Mode=Blink; Range=6")).bBackward);
	const FVector Start(0.0f, 0.0f, 50.0f);
	const FVector Aimed(500.0f, 0.0f, 0.0f);
	const FVector Landed = UCataclysmMovementSkill::BackwardDestination(Start, Aimed, 600.0f, FVector::ForwardVector);
	TestEqual(TEXT("aimed 5 m east, it lands 6 m west"), Landed, FVector(-600.0f, 0.0f, 50.0f), 0.01f);
	TestTrue(TEXT("further from the aim than it started"),
			 FVector::Dist2D(Landed, Aimed) > FVector::Dist2D(Start, Aimed));
	TestEqual(TEXT("aimed at its own feet, it goes away from its facing"),
			  UCataclysmMovementSkill::BackwardDestination(Start, Start, 600.0f, FVector::ForwardVector),
			  FVector(-600.0f, 0.0f, 50.0f), 0.01f);

	FCataclysmWeaponSkill RecoilDash;
	if (TestTrue(TEXT("Recoil Dash's row is found"),
				 UCataclysmTriggeredSkill::FindSkillRowNamed(FName(TEXT("War_2H_Crossbow_Movement")), TEXT("War"),
															 RecoilDash)))
	{
		TestTrue(TEXT("and states Backward"), RecoilDash.Params.bBackward);
	}
	return true;
}

// ---------------------------------------------------------------------------
// W6, a self buff's `Grants`, and Battle Rage (issue #2972, slice WS2, ruled by the coordinating session 2026-11-28).
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsGrantsParseTest,
	"Cataclysm.WarSkills.GrantsIsReadEntryByEntryAndAnUnknownStatKindOrFigureIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `Grants=stat:kind:value, ...` reads each entry's stat, bucket and figure, and `KillRefreshesDuration=1` reads true.
 * Refused, each with the reason in the error and the cell marked unreadable: an unknown stat, an unknown kind, a figure
 * that is not a number, an entry not of three parts, and a figure of nought. THE CONTROLS: Battle Rage's own cell reads
 * with no error, and a cell with no `KillRefreshesDuration` reads false.
 */
bool FCataclysmWarSkillsGrantsParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	FString Error;
	const FCataclysmSkillShapeParams Rage = UCataclysmSkillShapes::ParseParams(BattleRageCell, &Error);
	TestTrue(TEXT("control: Battle Rage's cell reads with no error"), Rage.bValid && Error.IsEmpty());
	if (TestEqual(TEXT("it grants two things"), Rage.Grants.Num(), 2))
	{
		TestEqual(TEXT("the first is damage"), Rage.Grants[0].Stat, FName(TEXT("damage")));
		TestTrue(TEXT("increased"), Rage.Grants[0].Bucket == ECataclysmStatBucket::Increased);
		TestEqual(TEXT("by 15"), Rage.Grants[0].Value, 15.0f);
		TestEqual(TEXT("the second is attack speed"), Rage.Grants[1].Stat, FName(TEXT("attack_speed")));
		TestTrue(TEXT("increased"), Rage.Grants[1].Bucket == ECataclysmStatBucket::Increased);
		TestEqual(TEXT("by 20"), Rage.Grants[1].Value, 20.0f);
	}
	TestTrue(TEXT("KillRefreshesDuration=1 is read"), Rage.bKillRefreshesDuration);
	TestEqual(TEXT("and the duration beside it"), Rage.Duration, 8.0f);

	const FCataclysmSkillShapeParams Mixed =
		UCataclysmSkillShapes::ParseParams(TEXT("Duration=6; Grants=armor:flat:50, damage_taken:more:-20"), &Error);
	TestTrue(TEXT("a flat and a more below nought read"), Mixed.bValid && Error.IsEmpty() && Mixed.Grants.Num() == 2);
	if (Mixed.Grants.Num() == 2)
	{
		TestTrue(TEXT("armor:flat is the flat bucket"), Mixed.Grants[0].Bucket == ECataclysmStatBucket::Flat);
		TestEqual(TEXT("of 50"), Mixed.Grants[0].Value, 50.0f);
		TestTrue(TEXT("damage_taken:more is the more bucket"), Mixed.Grants[1].Bucket == ECataclysmStatBucket::More);
		TestEqual(TEXT("of -20"), Mixed.Grants[1].Value, -20.0f);
	}
	TestFalse(TEXT("control: no KillRefreshesDuration reads false"), Mixed.bKillRefreshesDuration);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
		TestEqual(FString::Printf(TEXT("'%s' grants nothing it refused"), Cell), Read.Grants.Num(), 0);
	};
	Refuses(TEXT("Duration=8; Grants=strength:flat:5"), TEXT("names no stat"));
	Refuses(TEXT("Duration=8; Grants=armor:lots:5"), TEXT("names no kind"));
	Refuses(TEXT("Duration=8; Grants=armor:flat:five"), TEXT("is not a number"));
	Refuses(TEXT("Duration=8; Grants=armor:flat"), TEXT("is not stat:kind:value"));
	Refuses(TEXT("Duration=8; Grants=armor:flat:0"), TEXT("grants nothing"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsBattleRageGrantsTest,
	"Cataclysm.WarSkills.BattleRageRaisesDamageAndAttackSpeedWhileItRunsAndNotAfter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Battle Rage cast by a character wearing an Axe. THE CONTROL IS READ BEFORE THE CAST: its attack speed, and a hundred
 * damage through the skill-scoped modifiers it carries. While the rage runs, attack speed is 1.2 times the control (20%
 * increased, the Axe carrying no other increase) and a hundred damage is 115 (15% increased). After its 8 seconds both
 * are the control again, and the rage has ended.
 */
bool FCataclysmWarSkillsBattleRageGrantsTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Raging(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Raging.IsUsable()))
	{
		return false;
	}
	const float BareSpeed = Raging.AttackSpeed();
	const float BareDamage = Raging.HundredDamage();
	if (!TestTrue(TEXT("set-up: the Axe gives a swing rate to raise"), BareSpeed > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: a hundred damage is a hundred before the cast"), BareDamage, 100.0f, 0.001f);

	UCataclysmSelfBuffSkill* Rage = Raging.GrantBuff(BattleRageCell);
	if (!TestTrue(TEXT("Battle Rage is cast"), Raging.Use(Rage)))
	{
		return false;
	}
	TestEqual(TEXT("while it runs attack speed is 20% increased"), Raging.AttackSpeed(), BareSpeed * 1.2f, 0.001f);
	TestEqual(TEXT("and a hundred damage is 115"), Raging.HundredDamage(), 115.0f, 0.001f);

	// HALF-SECOND MARGINS EITHER SIDE OF THE END, because `RunClock` rounds each span up to whole 0.05 s steps.
	CataclysmTestWorld::RunClock(World, 7.5f);
	TestTrue(TEXT("at 7.5 seconds it still runs"), Rage->IsActive());
	TestEqual(TEXT("and still raises attack speed"), Raging.AttackSpeed(), BareSpeed * 1.2f, 0.001f);

	CataclysmTestWorld::RunClock(World, 1.0f);
	TestFalse(TEXT("by 8.5 seconds it has ended"), Rage->IsActive());
	TestEqual(TEXT("and attack speed is the control again"), Raging.AttackSpeed(), BareSpeed, 0.001f);
	TestEqual(TEXT("and a hundred damage is a hundred again"), Raging.HundredDamage(), 100.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsBattleRageRefillTest,
	"Cataclysm.WarSkills.AKillDuringBattleRagePutsItsTimeBackToEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two characters cast Battle Rage together. Five seconds in, one kills, told through `UCataclysmSkillTemplate::NoteKill`,
 * the route the enemy death path takes. THE CONTROL IS THE OTHER: its rage has 3 seconds left and ends at 8. The killer's
 * has 8 seconds left again, runs past the control's end, and ends at 13; its total is 13 seconds.
 */
bool FCataclysmWarSkillsBattleRageRefillTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Plain(World);
	FWarSkillsWearer Killer(World);
	if (!TestTrue(TEXT("set-up: two characters"), Plain.IsUsable() && Killer.IsUsable()))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* PlainRage = Plain.GrantBuff(BattleRageCell);
	UCataclysmSelfBuffSkill* KillerRage = Killer.GrantBuff(BattleRageCell);
	if (!TestTrue(TEXT("both rages are cast"), Plain.Use(PlainRage) && Killer.Use(KillerRage)))
	{
		return false;
	}
	TestEqual(TEXT("each starts with 8 seconds"), KillerRage->SecondsLeft(), 8.0f, 0.01f);

	CataclysmTestWorld::RunClock(World, 5.0f);
	TestEqual(TEXT("one running buff hears the kill"), UCataclysmSkillTemplate::NoteKill(Killer.Actor), 1);
	TestEqual(TEXT("the kill put the killer's rage back to 8 seconds"), KillerRage->SecondsLeft(), 8.0f, 0.06f);
	TestEqual(TEXT("once"), KillerRage->KillRefreshes, 1);
	TestEqual(TEXT("and its total is now 13 seconds"), KillerRage->TotalDuration, 13.0f, 0.06f);
	TestEqual(TEXT("control: the rage with no kill has 3 seconds left"), PlainRage->SecondsLeft(), 3.0f, 0.06f);
	TestEqual(TEXT("control: and was refreshed no times"), PlainRage->KillRefreshes, 0);

	// HALF-SECOND MARGINS EITHER SIDE OF EACH END, because `RunClock` rounds each span up to whole 0.05 s steps.
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestFalse(TEXT("control: the rage with no kill has ended by 8.5 seconds"), PlainRage->IsActive());
	TestTrue(TEXT("the killer's still runs at 8.5"), KillerRage->IsActive());
	TestTrue(TEXT("and still raises its attack speed"), Killer.AttackSpeed() > Plain.AttackSpeed() + 0.001f);

	CataclysmTestWorld::RunClock(World, 4.0f);
	TestTrue(TEXT("the killer's still runs at 12.5"), KillerRage->IsActive());
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestFalse(TEXT("and has ended by 13.5"), KillerRage->IsActive());
	TestEqual(TEXT("and its attack speed is the plain one's again"), Killer.AttackSpeed(), Plain.AttackSpeed(), 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsGrantPotencyTest,
	"Cataclysm.WarSkills.BuffPotencyRaisesWhatGrantsGives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's words: "Test it with one row: a potency of 0 against 20%". Two characters wearing an Axe
 * cast Battle Rage; one carries a `more` row of 20 on `buff_potency`, written onto its stat line by hand after its
 * refresh, as `CataclysmBuffPotencySharedTests.cpp` writes it. THE CONTROL IS THE ONE WITH NO ROW: the attack speed its
 * rage grants, read against its own speed before the cast. The other's grant is 1.2 times that, and its damage 18%
 * increased against the control's 15%.
 */
bool FCataclysmWarSkillsGrantPotencyTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Plain(World);
	FWarSkillsWearer Potent(World);
	if (!TestTrue(TEXT("set-up: two characters"), Plain.IsUsable() && Potent.IsUsable()))
	{
		return false;
	}
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::More;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = 20.0f;
		FCataclysmStatInputs Line;
		Line.Base = 0.0f;
		Line.Modifiers.Add(Row);
		TMap<FName, FCataclysmStatInputs> Inputs;
		Inputs.Add(FName(UCataclysmSelfBuffSkill::BuffPotencyStat), Line);
		Potent.System->SetStatInputs(MoveTemp(Inputs));
	}
	const float PlainBare = Plain.AttackSpeed();
	const float PotentBare = Potent.AttackSpeed();
	UCataclysmSelfBuffSkill* PlainRage = Plain.GrantBuff(BattleRageCell);
	UCataclysmSelfBuffSkill* PotentRage = Potent.GrantBuff(BattleRageCell);
	if (!TestTrue(TEXT("both rages are cast"), Plain.Use(PlainRage) && Potent.Use(PotentRage)))
	{
		return false;
	}
	const float PlainGrant = Plain.AttackSpeed() - PlainBare;
	const float PotentGrant = Potent.AttackSpeed() - PotentBare;
	if (!TestTrue(TEXT("control: with no row the rage grants attack speed"), PlainGrant > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: 20% of the swing rate"), PlainGrant, PlainBare * 0.2f, 0.001f);
	TestEqual(TEXT("with a more row of 20 the grant is 1.2 times the control's"), PotentGrant, PlainGrant * 1.2f, 0.001f);
	TestEqual(TEXT("control: a hundred damage is 115 with no row"), Plain.HundredDamage(), 115.0f, 0.001f);
	TestEqual(TEXT("and 118 with it"), Potent.HundredDamage(), 118.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsGrantedArmourTest,
	"Cataclysm.WarSkills.AGrantOnAnAttributeReachesItAndIsTakenOffWhenTheBuffEnds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A test-made row, `Duration=8; Grants=armor:flat:50`, on a character wearing an Axe. THE CONTROL IS ITS ARMOUR BEFORE
 * THE CAST, and the pipeline's figure for its armour line then. While the buff runs the line carries a flat 50 from a
 * skill buff and the armour is the pipeline's figure for the line with that 50 added (50 more when nothing increases
 * armour). Cancelled, the line carries no skill buff's figure and the armour is the control again: `EndAbility` takes it
 * off whichever way the buff ends.
 */
bool FCataclysmWarSkillsGrantedArmourTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Wearer(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Wearer.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Armour = UCataclysmCombatAttributeSet::GetArmorAttribute();
	const FName ArmourStat(TEXT("armor"));
	const float BareArmour = Wearer.Read(Armour);
	const FCataclysmStatInputs* BeforeLine = Wearer.System->GetStatInputs(ArmourStat);
	const float BeforeBase = BeforeLine ? BeforeLine->Base : 0.0f;
	TArray<FCataclysmStatModifier> WithFifty = BeforeLine ? BeforeLine->Modifiers : TArray<FCataclysmStatModifier>();
	TestEqual(TEXT("control: the armour is the pipeline's figure for its line"),
			  UCataclysmStatPipeline::Evaluate(BeforeBase, WithFifty, FGameplayTagContainer()).Final, BareArmour, 0.01f);
	FCataclysmStatModifier Fifty;
	Fifty.Bucket = ECataclysmStatBucket::Flat;
	Fifty.Source = ECataclysmModifierSource::SkillBuff;
	Fifty.Value = 50.0f;
	WithFifty.Add(Fifty);
	const float Expected = UCataclysmStatPipeline::Evaluate(BeforeBase, WithFifty, FGameplayTagContainer()).Final;

	const auto SkillBuffFlatOnTheLine = [&Wearer, &ArmourStat]()
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Line = Wearer.System->GetStatInputs(ArmourStat))
		{
			for (const FCataclysmStatModifier& Modifier : Line->Modifiers)
			{
				if (Modifier.Source == ECataclysmModifierSource::SkillBuff && Modifier.Bucket == ECataclysmStatBucket::Flat)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	};
	TestEqual(TEXT("control: no skill buff's figure on the line before the cast"), SkillBuffFlatOnTheLine(), 0.0f);

	UCataclysmSelfBuffSkill* Guard = Wearer.GrantBuff(TEXT("Duration=8; Grants=armor:flat:50"), TEXT("War Skills Test Guard"));
	if (!TestTrue(TEXT("the buff is cast"), Wearer.Use(Guard)))
	{
		return false;
	}
	TestEqual(TEXT("while it runs the armour line carries a flat 50 from it"), SkillBuffFlatOnTheLine(), 50.0f, 0.001f);
	TestEqual(TEXT("and the armour is the line's figure with the 50"), Wearer.Read(Armour), Expected, 0.01f);
	TestTrue(TEXT("which is above the control"), Wearer.Read(Armour) >= BareArmour + 50.0f - 0.01f);

	Wearer.System->CancelAbilityHandle(Guard->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Guard->IsActive());
	TestEqual(TEXT("and its figure is off the line"), SkillBuffFlatOnTheLine(), 0.0f);
	TestEqual(TEXT("and the armour is the control again"), Wearer.Read(Armour), BareArmour, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// W11, Haymaker's impact and Sundering Throw's recall (issue #2972, slice WS2, the plan's readings 10 and 11 accepted by
// the coordinating session 2026-11-28).
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWS2KeysParseTest,
	"Cataclysm.WarSkills.SetsOffTrapsWallImpactAndGroundAilmentAreReadAndABadValueIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three rows' cells read with no error: Cavalry Charge's `SetsOffTrapsWithin=3` is 300 cm beside its charge, its
 * cap of one and its drag; Haymaker's `WallImpactPercent=100` beside its 4 m knockback; Sundering Throw's
 * `GroundAilment=Bleed` and `DisarmsUntilRecalled=1` on a Projectile. Refused, each with the reason and the cell marked
 * unreadable: a reach or an impact of nought, below nought or not a number, and a ground ailment no ailment has or
 * naming two. THE CONTROLS: a cell stating none of the three reads nought, nought and empty.
 */
bool FCataclysmWarSkillsWS2KeysParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	FString Error;
	const FCataclysmSkillShapeParams Charge = UCataclysmSkillShapes::ParseParams(CavalryChargeCell, &Error);
	TestTrue(TEXT("Cavalry Charge's cell reads with no error"), Charge.bValid && Error.IsEmpty());
	TestTrue(TEXT("it is a charge"), Charge.MovementMode == ECataclysmMovementMode::Charge);
	TestEqual(TEXT("of 8 metres"), Charge.RangeCm, 800.0f, 0.01f);
	TestEqual(TEXT("capped at the first enemy"), Charge.MaxTargets, 1);
	TestTrue(TEXT("which it drags"), Charge.ForcedMovement.Contains(TEXT("Drag")));
	TestEqual(TEXT("SetsOffTrapsWithin=3 is 300 cm"), Charge.SetsOffTrapsWithinCm, 300.0f, 0.01f);
	TestEqual(TEXT("and arrives at once, stating no Duration"), Charge.Duration, 0.0f);

	const FCataclysmSkillShapeParams Hook = UCataclysmSkillShapes::ParseParams(HaymakerCell, &Error);
	TestTrue(TEXT("Haymaker's cell reads with no error"), Hook.bValid && Error.IsEmpty());
	TestEqual(TEXT("one target"), Hook.MaxTargets, 1);
	TestEqual(TEXT("knocked back 4 metres"), Hook.KnockbackCm, 400.0f, 0.01f);
	TestEqual(TEXT("WallImpactPercent=100"), Hook.WallImpactPercent, 100.0f, 0.001f);

	const FCataclysmSkillShapeParams Throw = UCataclysmSkillShapes::ParseParams(SunderingThrowCell, &Error);
	TestTrue(TEXT("Sundering Throw's cell reads with no error"), Throw.bValid && Error.IsEmpty());
	TestEqual(TEXT("GroundAilment=Bleed"), Throw.GroundAilment, FString(TEXT("Bleed")));
	TestTrue(TEXT("DisarmsUntilRecalled=1"), Throw.bDisarmsUntilRecalled);
	TestEqual(TEXT("its ground and its recall last 5 seconds"), Throw.GroundDuration, 5.0f, 0.001f);
	TestTrue(TEXT("and it leaves ground"), Throw.LeavesGround());

	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Knockback=2"), &Error);
	TestTrue(TEXT("control: a cell stating none reads"), Plain.bValid && Error.IsEmpty());
	TestEqual(TEXT("control: no SetsOffTrapsWithin is nought"), Plain.SetsOffTrapsWithinCm, 0.0f);
	TestEqual(TEXT("control: no WallImpactPercent is nought"), Plain.WallImpactPercent, 0.0f);
	TestTrue(TEXT("control: no GroundAilment is empty"), Plain.GroundAilment.IsEmpty());

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Mode=Charge; Range=8; SetsOffTrapsWithin=0"), TEXT("must be above nought"));
	Refuses(TEXT("Mode=Charge; Range=8; SetsOffTrapsWithin=-3"), TEXT("must be above nought"));
	Refuses(TEXT("Mode=Charge; Range=8; SetsOffTrapsWithin=far"), TEXT("is not a number"));
	Refuses(TEXT("Radius=2.5; Knockback=4; WallImpactPercent=0"), TEXT("must be above nought"));
	Refuses(TEXT("Radius=2.5; Knockback=4; WallImpactPercent=lots"), TEXT("is not a number"));
	Refuses(TEXT("Range=12; GroundRadius=2; GroundDuration=5; GroundPercent=20; GroundAilment=Rot"),
			TEXT("names no ailment"));
	Refuses(TEXT("Range=12; GroundRadius=2; GroundDuration=5; GroundPercent=20; GroundAilment=Bleed, Poison"),
			TEXT("names no ailment"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsCavalryChargeTest,
	"Cataclysm.WarSkills.CavalryChargeCarriesTheFirstEnemyAndCentresItsTrapSetOffOnIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Cavalry Charge's own cell, cast. "Impaling the first enemy in your path and carrying them with you": the nearer of two
 * enemies 3 m ahead is dragged to within a metre of where the charge stopped, 8 m on. THE CONTROL IS THE ONE BESIDE IT,
 * which the cap of one leaves where it stood. "Centered on the slammed enemy": the set-off's centre is where the carried
 * enemy lies; and a second caster charging with nothing in its path centres it on its own landing point. Neither has a
 * trap, so neither sets any off: the traps are the next test's.
 */
bool FCataclysmWarSkillsCavalryChargeTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsFighter Rider(World, FVector::ZeroVector);
	FWarSkillsFighter Impaled(World, FVector(3.0f * WarSkillsMetre, 0.0f, 0.0f));
	FWarSkillsFighter Beside(World, FVector(3.0f * WarSkillsMetre, 100.0f, 0.0f));
	FWarSkillsFighter Alone(World, FVector(0.0f, 50.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: four fighters"),
				  Rider.IsUsable() && Impaled.IsUsable() && Beside.IsUsable() && Alone.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Charge =
		Rider.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, CavalryChargeCell, TEXT("Cavalry Charge"));
	UCataclysmMovementSkill* EmptyCharge =
		Alone.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, CavalryChargeCell, TEXT("Cavalry Charge"));
	if (!TestTrue(TEXT("set-up: both charges are granted"), Charge && EmptyCharge))
	{
		return false;
	}
	const FVector BesideWas = Beside.Actor->GetActorLocation();

	TestTrue(TEXT("the charge is cast"), Rider.Use(Charge));
	const FVector Landed = Rider.Actor->GetActorLocation();
	TestTrue(FString::Printf(TEXT("it charged about 8 m (to x %.0f)"), Landed.X), Landed.X > 7.5f * WarSkillsMetre);
	const FVector CarriedTo = Impaled.Actor->GetActorLocation();
	// AHEAD, at the spear's point, since the ruling of 2026-12-24. Until then it lay at the runner's feet, on the side it came from.
	TestTrue(FString::Printf(TEXT("the impaled enemy was laid ahead of where it stopped, inside the blow's 1.5 m (%.0f cm)"),
							 CarriedTo.X - Landed.X),
			 CarriedTo.X > Landed.X && FVector::Dist2D(CarriedTo, Landed) < 1.5f * WarSkillsMetre);
	TestEqual(TEXT("control: the enemy beside it, past the cap of one, stayed where it stood"),
			  Beside.Actor->GetActorLocation(), BesideWas, 1.0f);
	TestEqual(TEXT("the set-off is centred on the slammed enemy"), Charge->TrapSetOffCentre, CarriedTo, 1.0f);
	TestEqual(TEXT("and with no trap standing sets none off"), Charge->TrapsSetOff, 0);

	TestTrue(TEXT("the charge with nothing in its path is cast"), Alone.Use(EmptyCharge));
	TestEqual(TEXT("and centres its set-off on its own landing point"), EmptyCharge->TrapSetOffCentre,
			  Alone.Actor->GetActorLocation(), 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsTrapSetOffTest,
	"Cataclysm.WarSkills.AnArrivalSetsOffOnlyTheSkillTrapsWithinItsReachOfTheSlammedEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmMovementSkill::SetOffTrapsOnArrival`, driven with the caster passed, on a player holding three Heavy traps
 * 12, 15 and 21 m east of home. Landing 10 m east with nothing struck, a reach of 3 m sets off one (the trap 2 m away)
 * and not the one 5 m away; THE CONTROL OF THE REACH: 6 m sets off both. Landing at the same place with an enemy slammed
 * 20 m east, 3 m sets off the trap 1 m from the enemy and neither of the two near the landing point: the centre is the
 * enemy. THE CONTROL OF THE KEY: a move stating no `SetsOffTrapsWithin` sets off none.
 */
bool FCataclysmWarSkillsTrapSetOffTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player who places skill traps"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Near = Player.Place(12.0f);
	ACataclysmMinion* Farther = Player.Place(15.0f);
	ACataclysmMinion* ByTheEnemy = Player.Place(21.0f);
	if (!TestTrue(TEXT("set-up: three traps placed"), Near && Farther && ByTheEnemy))
	{
		return false;
	}
	FWarSkillsCreature Slammed(World, Player.Character->GetActorLocation() + FVector(20.0f * WarSkillsMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: an enemy to slam"), Slammed.IsUsable()))
	{
		return false;
	}
	const FVector Landing = Player.Character->GetActorLocation() + FVector(10.0f * WarSkillsMetre, 0.0f, 0.0f);
	const auto Charge = [&Player](const TCHAR* Cell)
	{
		UCataclysmMovementSkill* Move = NewObject<UCataclysmMovementSkill>(Player.Character);
		Move->SkillName = TEXT("War Skills Test Charge");
		Move->Params = UCataclysmSkillShapes::ParseParams(Cell);
		return Move;
	};

	UCataclysmMovementSkill* Three = Charge(TEXT("Mode=Charge; Range=8; SetsOffTrapsWithin=3"));
	TestEqual(TEXT("landing 10 m east with nothing struck, 3 m sets off the trap 2 m away and not the one 5 m away"),
			  Three->SetOffTrapsOnArrival(Player.Character, TArray<AActor*>(), Landing), 1);
	TestEqual(TEXT("centred on the landing point"), Three->TrapSetOffCentre, Landing, 0.01f);

	// THE TRAP THAT ARRIVAL SET OFF IS SPENT, AND THE CHAIN IS EMPTY AGAIN. Window ws2-w1 found the 6 m control below
	// reading 1 when it ran on the same three traps: the 12 m trap had gone off in the call above. Two causes were
	// possible, and these checks say which. (1) SPENT: `ACataclysmMinion::TriggerSkillTrap` destroys a skill trap once it
	// goes off unless Reinforced Housing's reuse cost or a re-arm roll arms it again, and this player has neither. (2)
	// STILL IN THE CHAIN: `SkillTrapsSetOffThisChain` keeps every trap set off in one chain, so none goes off twice, and is
	// cleared only at the end of the outermost `DrainQueuedSkillTrapSetOffs`. That drain returns at once while the ability
	// list is locked or inside an event; in play the arrival's own activation holds the lock, and
	// `ActOnWhatWaitedForTheAbilityList` drains the records when that activation ends and empties the chain, so a later
	// arrival is not blocked by it. Here nothing holds the lock, so the drain runs in the call: the trap is destroyed (1)
	// and the chain is empty, which the checks below confirm. So the 6 m control is run against a fresh trap at 12 m.
	UCataclysmAbilitySystemComponent* Theirs =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player.Character));
	TestTrue(TEXT("the 12 m trap that arrival set off is spent: a trap with no reuse is destroyed once it goes off"),
			 !IsValid(Near) || Near->IsActorBeingDestroyed());
	TestTrue(TEXT("and the chain of set-offs was emptied when it was drained, so a later arrival is not blocked by it"),
			 Theirs && Theirs->SkillTrapsSetOffThisChain.IsEmpty());
	ACataclysmMinion* NearAgain = Player.Place(12.0f);
	if (!TestNotNull(TEXT("set-up: a fresh trap at 12 m for the control of the reach"), NearAgain))
	{
		return false;
	}

	UCataclysmMovementSkill* Six = Charge(TEXT("Mode=Charge; Range=8; SetsOffTrapsWithin=6"));
	TestEqual(TEXT("control of the reach: 6 m sets off both"),
			  Six->SetOffTrapsOnArrival(Player.Character, TArray<AActor*>(), Landing), 2);

	TArray<AActor*> Struck;
	Struck.Add(Slammed.Body);
	TestEqual(TEXT("with an enemy slammed 20 m east, 3 m sets off only the trap 1 m from it"),
			  Three->SetOffTrapsOnArrival(Player.Character, Struck, Landing), 1);
	TestEqual(TEXT("centred on the slammed enemy"), Three->TrapSetOffCentre, Slammed.Body->GetActorLocation(), 0.01f);

	UCataclysmMovementSkill* Unstated = Charge(TEXT("Mode=Charge; Range=8"));
	TestEqual(TEXT("control of the key: a move stating none sets off none"),
			  Unstated->SetOffTrapsOnArrival(Player.Character, Struck, Landing), 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsHaymakerTest,
	"Cataclysm.WarSkills.HaymakerStrikesItsImpactOnlyWhenAWallStopsItsKnockback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Haymaker's own cell, cast by two fighters on two targets 1 m ahead of them. THE CONTROL IS THE OPEN ONE: its target is
 * knocked back its whole 4 m and no impact is struck. The other's target has a wall 2 m behind it: it stops at the
 * wall, one impact is struck, and it lost more health than the open one by exactly what a plain 100% hit of the same
 * fighter takes from a third, staggered as the walled target is when the impact lands. AND A SHOVE SHORTENED BY THE
 * HALVING RULE IS NO WALL: a second 4 m knockback on the open target inside 5 seconds moves it 2 m and says it was not
 * stopped short.
 */
bool FCataclysmWarSkillsHaymakerTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float WalledY = 30.0f * WarSkillsMetre;
	FWarSkillsFighter OpenPuncher(World, FVector::ZeroVector);
	FWarSkillsFighter OpenTarget(World, FVector(WarSkillsMetre, 0.0f, 0.0f), /*bStoppedByWalls=*/true);
	FWarSkillsFighter WalledPuncher(World, FVector(0.0f, WalledY, 0.0f));
	FWarSkillsFighter WalledTarget(World, FVector(WarSkillsMetre, WalledY, 0.0f), /*bStoppedByWalls=*/true);
	FWarSkillsFighter Reference(World, FVector(0.0f, 2.0f * WalledY, 0.0f));
	AActor* Wall = WarSkillsWall(World, FVector(3.0f * WarSkillsMetre, WalledY, 0.0f),
								 FVector(20.0f, 3.0f * WarSkillsMetre, 3.0f * WarSkillsMetre));
	if (!TestTrue(TEXT("set-up: five fighters and a wall"),
				  OpenPuncher.IsUsable() && OpenTarget.IsUsable() && WalledPuncher.IsUsable()
					  && WalledTarget.IsUsable() && Reference.IsUsable() && Wall))
	{
		return false;
	}
	UCataclysmStrikeSkill* OpenHook =
		OpenPuncher.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, HaymakerCell, TEXT("Haymaker"));
	UCataclysmStrikeSkill* WalledHook =
		WalledPuncher.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, HaymakerCell, TEXT("Haymaker"));
	if (!TestTrue(TEXT("set-up: both hooks are granted"), OpenHook && WalledHook))
	{
		return false;
	}
	const FVector OpenWas = OpenTarget.Actor->GetActorLocation();
	const FVector WalledWas = WalledTarget.Actor->GetActorLocation();
	const float OpenBefore = OpenTarget.Health();
	const float WalledBefore = WalledTarget.Health();

	TestTrue(TEXT("the open hook is thrown"), OpenPuncher.Use(OpenHook));
	TestTrue(TEXT("the walled hook is thrown"), WalledPuncher.Use(WalledHook));

	const float OpenMoved = static_cast<float>(FVector::Dist2D(OpenTarget.Actor->GetActorLocation(), OpenWas));
	const float WalledMoved = static_cast<float>(FVector::Dist2D(WalledTarget.Actor->GetActorLocation(), WalledWas));
	TestEqual(TEXT("control: in the open the target is knocked back its whole 4 m"), OpenMoved, 400.0f, 1.0f);
	TestEqual(TEXT("control: and no impact is struck"), OpenHook->WallImpactsStruck, 0);
	TestTrue(FString::Printf(TEXT("against the wall it stops short (moved %.0f cm)"), WalledMoved), WalledMoved < 200.0f);
	TestEqual(TEXT("and one impact is struck"), WalledHook->WallImpactsStruck, 1);

	UCataclysmSkillEffects::ApplyStagger(OpenPuncher.Actor, Reference.Actor);
	const float ReferenceBefore = Reference.Health();
	UCataclysmSkillEffects::ApplyHit(OpenPuncher.Actor, Reference.Actor, 100.0f);
	const float OneHundredPercent = ReferenceBefore - Reference.Health();
	const float OpenLost = OpenBefore - OpenTarget.Health();
	const float WalledLost = WalledBefore - WalledTarget.Health();
	if (TestTrue(TEXT("set-up: a plain 100% hit takes health"), OneHundredPercent > 0.0f))
	{
		TestTrue(TEXT("control: the open target took the hook"), OpenLost > 0.0f);
		TestEqual(TEXT("the walled target lost the hook and one more 100% weapon damage hit"), WalledLost - OpenLost,
				  OneHundredPercent, 0.5f);
	}

	bool bStoppedShort = true;
	const FVector OpenThen = OpenTarget.Actor->GetActorLocation();
	UCataclysmSkillEffects::ApplyKnockback(OpenPuncher.Actor, OpenTarget.Actor, 400.0f, &bStoppedShort);
	TestEqual(TEXT("a second shove inside 5 seconds moves half as far, 2 m"),
			  static_cast<float>(FVector::Dist2D(OpenTarget.Actor->GetActorLocation(), OpenThen)), 200.0f, 1.0f);
	TestFalse(TEXT("and the halving is not a wall"), bStoppedShort);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSunderingThrowTest,
	"Cataclysm.WarSkills.SunderingThrowEmbedsItsSwordWhereItLandsAndItComesBackByItselfAtFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Sundering Throw's own cell, landing at once (`Speed=0`, the same `LeaveGroundForFlight` a flown throw reaches), thrown
 * 12 m east. The sword stands where it landed and the thrower fights unarmed: a Heavy strike of the same character is
 * refused. Its ground is round the sword and not along the flight (the middle of the line is not covered), it lays
 * Bleed, and a sweep lays it on an enemy standing over the sword that the throw's line itself left unbleeding. At 4.5
 * seconds the sword still stands and the strike is still refused; by 5.5 it has come back by itself and the strike is
 * used. THE CONTROL IS A SECOND THROWER with the same cell less `DisarmsUntilRecalled` and `GroundAilment`: no sword
 * stands, its strike is used at once, and its ground lays no ailment.
 */
bool FCataclysmWarSkillsSunderingThrowTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Thrower(World, FVector::ZeroVector);
	FWarSkillsFighter OverTheSword(World, FVector(12.0f * WarSkillsMetre, 50.0f, 0.0f));
	FWarSkillsFighter Plain(World, FVector(0.0f, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: three fighters"), Thrower.IsUsable() && OverTheSword.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
	const FGameplayTag Bleeding = Bleed
		? FGameplayTag::RequestGameplayTag(FName(Bleed->TagName), /*ErrorIfNotFound=*/false)
		: FGameplayTag();
	if (!TestTrue(TEXT("set-up: the Bleed ailment and its tag"), Bleeding.IsValid()))
	{
		return false;
	}
	FString Landing(SunderingThrowCell);
	Landing.ReplaceInline(TEXT("Speed=1800"), TEXT("Speed=0"));
	FString Undisarming = Landing;
	Undisarming.ReplaceInline(TEXT("; GroundAilment=Bleed; DisarmsUntilRecalled=1"), TEXT(""));
	UCataclysmProjectileSkill* Throw =
		Thrower.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, Landing, TEXT("Sundering Throw"));
	UCataclysmStrikeSkill* Swing =
		Thrower.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=3"), TEXT("War Skills Test Swing"));
	UCataclysmProjectileSkill* PlainThrow =
		Plain.Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Special, Undisarming, TEXT("A Throw That Stays"));
	UCataclysmStrikeSkill* PlainSwing =
		Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=3"), TEXT("War Skills Test Swing"));
	if (!TestTrue(TEXT("set-up: the four skills are granted"), Throw && Swing && PlainThrow && PlainSwing)
		|| !TestFalse(TEXT("set-up: the control's cell embeds nothing"), PlainThrow->Params.bDisarmsUntilRecalled))
	{
		return false;
	}

	TestTrue(TEXT("the sword is thrown"), Thrower.Use(Throw));
	const ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::HeldBy(Thrower.Actor);
	if (!TestNotNull(TEXT("the sword stands in the ground"), Sword))
	{
		return false;
	}
	const FVector Where = Sword->GetActorLocation();
	TestEqual(TEXT("where the throw landed, 12 m east"),
			  static_cast<float>(FVector::Dist2D(Where, FVector(12.0f * WarSkillsMetre, 0.0f, 0.0f))), 0.0f, 1.0f);
	TestTrue(TEXT("and comes back by itself"), Sword->ComesBackByItself());
	TestTrue(TEXT("the thrower fights unarmed"), ACataclysmPlantedWeapon::LeavesUnarmed(Thrower.Actor));
	TestFalse(TEXT("and the weapon's Heavy strike is refused"), Thrower.Use(Swing));

	ACataclysmGroundZone* Ground = WarSkillsOnlyZoneOf(World, Thrower.Actor);
	if (TestNotNull(TEXT("one patch of ground is left"), Ground))
	{
		TestTrue(TEXT("round the sword"), Ground->Covers(Where));
		TestFalse(TEXT("and not along the flight"), Ground->Covers(FVector(6.0f * WarSkillsMetre, 0.0f, Where.Z)));
		TestEqual(TEXT("it lays Bleed"), Ground->OwnAilment, FName(TEXT("Bleed")));
		TestFalse(TEXT("control: the throw's line left the enemy over the sword unbleeding"),
				  UCataclysmSkillEffects::HasTag(OverTheSword.Actor, Bleeding));
		Ground->Sweep();
		TestTrue(TEXT("a sweep of the ground makes it bleed"), UCataclysmSkillEffects::HasTag(OverTheSword.Actor, Bleeding));
	}

	TestTrue(TEXT("control: the throw that embeds nothing is thrown"), Plain.Use(PlainThrow));
	TestNull(TEXT("control: no sword of its stands"), ACataclysmPlantedWeapon::HeldBy(Plain.Actor));
	TestTrue(TEXT("control: its Heavy strike is used at once"), Plain.Use(PlainSwing));
	if (ACataclysmGroundZone* PlainGround = WarSkillsOnlyZoneOf(World, Plain.Actor))
	{
		TestTrue(TEXT("control: its ground lays no ailment"), PlainGround->OwnAilment.IsNone());
	}

	// HALF-SECOND MARGINS EITHER SIDE OF THE RECALL, because `RunClock` rounds each span up to whole 0.05 s steps.
	CataclysmTestWorld::RunClock(World, 4.5f);
	TestNotNull(TEXT("at 4.5 seconds the sword still stands"), ACataclysmPlantedWeapon::HeldBy(Thrower.Actor));
	TestFalse(TEXT("and the strike is still refused"), Thrower.Use(Swing));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestNull(TEXT("by 5.5 seconds it has come back by itself"), ACataclysmPlantedWeapon::HeldBy(Thrower.Actor));
	TestFalse(TEXT("the thrower is armed again"), ACataclysmPlantedWeapon::LeavesUnarmed(Thrower.Actor));
	TestTrue(TEXT("and the strike is used"), Thrower.Use(Swing));
	return true;
}

// ---------------------------------------------------------------------------
// W9 on a self buff (Warcry) and Sundering Arc's more against the heavily armoured (issue #2972, slice WS2, ruled by
// the coordinating session 2026-11-28).
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWarcryAndArcParseTest,
	"Cataclysm.WarSkills.WarcrysTauntAndSunderingArcsArmouredBonusAreReadAndABadValueIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Warcry's cell reads with no error: a 10 m radius, a taunt of 5 seconds beside a 5 second duration, and its two grants
 * (damage taken `more` -20, damage increased 25). Sundering Arc's reads its 4 m, 120 degree cone and a 20% more against
 * the heavily armoured. Refused, each with the reason and the cell marked unreadable: a taunt with no radius, or a
 * radius of nought, and an armoured bonus of nought, below nought, or not a number. THE CONTROLS: a Summon's
 * `Radius=4; Taunts=1` still reads (a switch, with its figure 1), and a cell stating neither key reads nought for both.
 */
bool FCataclysmWarSkillsWarcryAndArcParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	FString Error;
	const FCataclysmSkillShapeParams Cry = UCataclysmSkillShapes::ParseParams(WarcryCell, &Error);
	TestTrue(TEXT("Warcry's cell reads with no error"), Cry.bValid && Error.IsEmpty());
	TestEqual(TEXT("its radius is 10 m"), Cry.RadiusCm, 1000.0f, 0.01f);
	TestTrue(TEXT("it taunts"), Cry.bTaunts);
	TestEqual(TEXT("for 5 seconds"), Cry.TauntSeconds, 5.0f, 0.001f);
	TestEqual(TEXT("and lasts 5 seconds"), Cry.Duration, 5.0f, 0.001f);
	if (TestEqual(TEXT("it grants two things"), Cry.Grants.Num(), 2))
	{
		TestEqual(TEXT("the first is damage taken"), Cry.Grants[0].Stat, FName(TEXT("damage_taken")));
		TestTrue(TEXT("a more"), Cry.Grants[0].Bucket == ECataclysmStatBucket::More);
		TestEqual(TEXT("of -20"), Cry.Grants[0].Value, -20.0f);
		TestEqual(TEXT("the second is damage"), Cry.Grants[1].Stat, FName(TEXT("damage")));
		TestTrue(TEXT("increased"), Cry.Grants[1].Bucket == ECataclysmStatBucket::Increased);
		TestEqual(TEXT("by 25"), Cry.Grants[1].Value, 25.0f);
	}

	const FCataclysmSkillShapeParams Arc = UCataclysmSkillShapes::ParseParams(SunderingArcCell, &Error);
	TestTrue(TEXT("Sundering Arc's cell reads with no error"), Arc.bValid && Error.IsEmpty());
	TestEqual(TEXT("a 4 m reach"), Arc.RadiusCm, 400.0f, 0.01f);
	TestEqual(TEXT("in a 120 degree cone"), Arc.AngleDegrees, 120.0f, 0.001f);
	TestEqual(TEXT("MoreAgainstHeavilyArmoured=20"), Arc.MoreAgainstHeavilyArmouredPercent, 20.0f, 0.001f);

	const FCataclysmSkillShapeParams Summoned =
		UCataclysmSkillShapes::ParseParams(TEXT("Count=1; Duration=8; Radius=4; Minions=Imp:1; Taunts=1"), &Error);
	TestTrue(TEXT("control: a Summon's taunt still reads"), Summoned.bValid && Error.IsEmpty() && Summoned.bTaunts);
	TestEqual(TEXT("control: with its figure 1"), Summoned.TauntSeconds, 1.0f, 0.001f);
	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Duration=5"), &Error);
	TestTrue(TEXT("control: a cell stating neither reads"), Plain.bValid && Error.IsEmpty());
	TestFalse(TEXT("control: no Taunts is no taunt"), Plain.bTaunts);
	TestEqual(TEXT("control: of nought seconds"), Plain.TauntSeconds, 0.0f);
	TestEqual(TEXT("control: no MoreAgainstHeavilyArmoured is nought"), Plain.MoreAgainstHeavilyArmouredPercent, 0.0f);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Taunts=5; Duration=5"), TEXT("needs a Radius above nought"));
	Refuses(TEXT("Radius=0; Taunts=5; Duration=5"), TEXT("needs a Radius above nought"));
	// AND THE RADIUS MAY FOLLOW THE TAUNT IN THE CELL: the check is made after every entry, so this one reads.
	const FCataclysmSkillShapeParams RadiusAfter =
		UCataclysmSkillShapes::ParseParams(TEXT("Taunts=5; Duration=5; Radius=10"), &Error);
	TestTrue(TEXT("control: a radius stated after the taunt is seen"), RadiusAfter.bValid && Error.IsEmpty());
	Refuses(TEXT("Radius=4; Angle=120; MoreAgainstHeavilyArmoured=0"), TEXT("must be above nought"));
	Refuses(TEXT("Radius=4; Angle=120; MoreAgainstHeavilyArmoured=-20"), TEXT("must be above nought"));
	Refuses(TEXT("Radius=4; Angle=120; MoreAgainstHeavilyArmoured=lots"), TEXT("is not a number"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWarcryTauntTest,
	"Cataclysm.WarSkills.WarcryTauntsTheEnemiesWithinTenMetresForFiveSecondsAndNotAfter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Warcry's own cell, cast by a character at the origin. The creature 5 m away is taunted toward the caster, with 5
 * seconds on it. THE CONTROL IS THE CREATURE 15 M AWAY, outside the 10 m radius: not taunted. At 4.5 seconds the taunt
 * and the buff still run; by 5.5 the taunt has ended, the creature has no taunter, and the buff has ended.
 */
bool FCataclysmWarSkillsWarcryTauntTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Crier(World);
	if (!TestTrue(TEXT("set-up: a character to cry"), Crier.IsUsable()))
	{
		return false;
	}
	const FVector Home = Crier.Actor->GetActorLocation();
	ACataclysmEnemyCharacter* Near = WarSkillsMonsterAt(World, Home + FVector(5.0f * WarSkillsMetre, 0.0f, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* Far = WarSkillsMonsterAt(World, Home + FVector(15.0f * WarSkillsMetre, 0.0f, 0.0f), NAME_None);
	if (!TestTrue(TEXT("set-up: two creatures"), Near && Far)
		|| !TestNull(TEXT("set-up: neither is taunted before the cry"), UCataclysmTaunt::TaunterOf(Near)))
	{
		return false;
	}

	UCataclysmSelfBuffSkill* Cry = Crier.GrantBuff(WarcryCell, TEXT("Warcry"));
	if (!TestTrue(TEXT("Warcry is cast"), Crier.Use(Cry)))
	{
		return false;
	}
	TestTrue(TEXT("the creature 5 m away is taunted toward the crier"), UCataclysmTaunt::TaunterOf(Near) == Crier.Actor);
	TestEqual(TEXT("for 5 seconds"), UCataclysmTaunt::SecondsLeftOn(Near), 5.0f, 0.06f);
	TestNull(TEXT("control: the creature 15 m away, outside the 10 m, is not"), UCataclysmTaunt::TaunterOf(Far));
	TestEqual(TEXT("one taunt landed"), Cry->TauntsLandedAtCast, 1);

	// HALF-SECOND MARGINS EITHER SIDE OF THE END, because `RunClock` rounds each span up to whole 0.05 s steps.
	CataclysmTestWorld::RunClock(World, 4.5f);
	TestTrue(TEXT("at 4.5 seconds the creature is still taunted"), UCataclysmTaunt::TaunterOf(Near) == Crier.Actor);
	TestTrue(TEXT("and the cry still runs"), Cry->IsActive());
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestNull(TEXT("by 5.5 seconds the taunt has ended"), UCataclysmTaunt::TaunterOf(Near));
	TestFalse(TEXT("and so has the cry"), Cry->IsActive());
	TestNull(TEXT("control: the far creature was never taunted"), UCataclysmTaunt::TaunterOf(Far));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWarcryBuffTest,
	"Cataclysm.WarSkills.WarcryTakesTwentyPercentLessAndDealsTwentyFivePercentIncreasedForItsFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Warcry's own cell, cast by a character wearing an Axe, struck by a fighter with a plain 100% hit. THE CONTROL IS READ
 * BEFORE THE CAST: the health one hit takes, the damage-taken attribute, and a hundred damage through the skill-scoped
 * modifiers it carries. While the cry runs the hit takes 0.8 of the control, the attribute is 0.8 of its control, and a
 * hundred damage is 125. By 5.5 seconds the cry has ended and all three are the control again.
 *
 * EACH HIT IS STRUCK FROM THE SAME STATE: the health, no energy shield, no evasion and no block set by hand before it,
 * after any refresh the buff ran; and a hit the target evaded, blocked or negated, or that struck critically, is struck
 * again (the striker's critical strike chance is nought; the rest is the wearer's gear refresh's to say).
 */
bool FCataclysmWarSkillsWarcryBuffTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Crier(World);
	FWarSkillsFighter Striker(World, FVector(0.0f, 30.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: a character to cry and one to strike it"), Crier.IsUsable() && Striker.IsUsable()))
	{
		return false;
	}
	Striker.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);

	const auto HitTaken = [&Crier, &Striker]() -> float
	{
		for (int32 Try = 0; Try < 20; ++Try)
		{
			UCataclysmAbilitySystemComponent* System = Crier.System;
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			FCataclysmDamageResult Resolved;
			UCataclysmSkillEffects::ApplyHit(Striker.Actor, Crier.Actor, 100.0f, FGameplayTagContainer(),
											 FCataclysmHitDelivery(), &Resolved);
			if (!Resolved.bEvaded && !Resolved.bBlocked && !Resolved.bNegated && !Resolved.bWasCritical)
			{
				return 100000.0f - Crier.Read(UCataclysmVitalAttributeSet::GetHealthAttribute());
			}
		}
		return -1.0f;
	};

	const FGameplayAttribute DamageTaken = UCataclysmCombatAttributeSet::GetDamageTakenAttribute();
	const float BareTaken = HitTaken();
	const float BareFactor = Crier.Read(DamageTaken);
	if (!TestTrue(FString::Printf(TEXT("set-up: a plain hit takes health before the cry (%.2f)"), BareTaken),
				  BareTaken > 0.0f)
		|| !TestTrue(TEXT("set-up: the damage-taken attribute has a figure to lower"), BareFactor > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: a hundred damage is a hundred before the cry"), Crier.HundredDamage(), 100.0f, 0.001f);

	UCataclysmSelfBuffSkill* Cry = Crier.GrantBuff(WarcryCell, TEXT("Warcry"));
	if (!TestTrue(TEXT("Warcry is cast"), Crier.Use(Cry)))
	{
		return false;
	}
	TestEqual(TEXT("while it runs the damage-taken attribute is 0.8 of the control"), Crier.Read(DamageTaken),
			  BareFactor * 0.8f, 0.01f);
	TestEqual(TEXT("and a hit takes 0.8 of the control's health"), HitTaken(), BareTaken * 0.8f, BareTaken * 0.005f);
	TestEqual(TEXT("and a hundred damage is 125"), Crier.HundredDamage(), 125.0f, 0.001f);

	// HALF-SECOND MARGIN PAST THE END, because `RunClock` rounds each span up to whole 0.05 s steps.
	CataclysmTestWorld::RunClock(World, 5.5f);
	TestFalse(TEXT("by 5.5 seconds the cry has ended"), Cry->IsActive());
	TestEqual(TEXT("and the damage-taken attribute is the control again"), Crier.Read(DamageTaken), BareFactor, 0.01f);
	TestEqual(TEXT("and a hit takes the control's health again"), HitTaken(), BareTaken, BareTaken * 0.005f);
	TestEqual(TEXT("and a hundred damage is a hundred again"), Crier.HundredDamage(), 100.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsHeavilyArmouredTest,
	"Cataclysm.WarSkills.HeavilyArmouredIsTheArchetypesShareAboveOneAndNotTheLiveArmour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `UCataclysmEnemyStrength::IsHeavilyArmoured`, against `DT_EnemyArchetypes`. A creature with the Brute's row (3.0) is
 * heavily armoured with no armour at all; one with the Hellhound's row (0.3) is not, with 500 armour or with none. THE
 * CONTROLS: a creature with no row, the fighter rig (no enemy character) and nothing are not; and the row test answers
 * the four rows above 1.0 yes and Baseline (1.0, at the line and not above it) no.
 */
bool FCataclysmWarSkillsHeavilyArmouredTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const UDataTable* Kinds = UCataclysmEnemyStrength::LoadEnemyArchetypeTable();
	ACataclysmEnemyCharacter* Brute = WarSkillsMonsterAt(World, FVector(0.0f, 0.0f, 0.0f), FName(TEXT("Brute")), 0.0f);
	ACataclysmEnemyCharacter* Hound =
		WarSkillsMonsterAt(World, FVector(0.0f, 5.0f * WarSkillsMetre, 0.0f), FName(TEXT("Hellhound")), 0.0f);
	ACataclysmEnemyCharacter* ArmouredHound =
		WarSkillsMonsterAt(World, FVector(0.0f, 10.0f * WarSkillsMetre, 0.0f), FName(TEXT("Hellhound")), 500.0f);
	ACataclysmEnemyCharacter* Dummy = WarSkillsMonsterAt(World, FVector(0.0f, 15.0f * WarSkillsMetre, 0.0f), NAME_None);
	FWarSkillsFighter Fighter(World, FVector(0.0f, 20.0f * WarSkillsMetre, 0.0f));
	if (!TestNotNull(TEXT("set-up: DT_EnemyArchetypes"), Kinds)
		|| !TestTrue(TEXT("set-up: four creatures and a fighter"),
					 Brute && Hound && ArmouredHound && Dummy && Fighter.IsUsable()))
	{
		return false;
	}
	const UAbilitySystemComponent* ArmouredSystem = ArmouredHound->GetAbilitySystemComponent();
	TestEqual(TEXT("set-up: the armoured hound carries 500 armour"),
			  ArmouredSystem->GetNumericAttribute(UCataclysmCombatAttributeSet::GetArmorAttribute()), 500.0f, 0.01f);

	TestTrue(TEXT("the Brute's row is heavily armoured with no armour at all"),
			 UCataclysmEnemyStrength::IsHeavilyArmoured(Brute));
	TestFalse(TEXT("the Hellhound's row is not"), UCataclysmEnemyStrength::IsHeavilyArmoured(Hound));
	TestFalse(TEXT("and is not with 500 armour either: the live armour is not asked"),
			  UCataclysmEnemyStrength::IsHeavilyArmoured(ArmouredHound));
	TestFalse(TEXT("control: a creature with no row is not"), UCataclysmEnemyStrength::IsHeavilyArmoured(Dummy));
	TestFalse(TEXT("control: what is not an enemy character is not"),
			  UCataclysmEnemyStrength::IsHeavilyArmoured(Fighter.Actor));
	TestFalse(TEXT("control: nothing is not"), UCataclysmEnemyStrength::IsHeavilyArmoured(nullptr));

	static const TCHAR* const HeavyRows[] = {
		TEXT("Brute"), TEXT("Corrupted_Sentinel"), TEXT("Abyssal_Warden"), TEXT("Gatekeeper"),
	};
	static const TCHAR* const LightRows[] = {
		TEXT("Baseline"), TEXT("Imp"), TEXT("Succubus"), TEXT("Lich"), TEXT("Hellhound"), TEXT("Wraith"),
		TEXT("Rift_Duelist"), TEXT("Voidling"),
	};
	for (const TCHAR* const Heavy : HeavyRows)
	{
		TestTrue(FString::Printf(TEXT("%s's row is heavily armoured"), Heavy),
				 UCataclysmEnemyStrength::IsHeavilyArmouredRow(Kinds, FName(Heavy)));
	}
	for (const TCHAR* const Light : LightRows)
	{
		TestFalse(FString::Printf(TEXT("%s's row is not"), Light),
				  UCataclysmEnemyStrength::IsHeavilyArmouredRow(Kinds, FName(Light)));
	}
	TestFalse(TEXT("control: a row the table does not have is not"),
			  UCataclysmEnemyStrength::IsHeavilyArmouredRow(Kinds, FName(TEXT("No_Such_Kind"))));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSunderingArcTest,
	"Cataclysm.WarSkills.SunderingArcDealsTwentyPercentMoreToAHeavilyArmouredArchetypeAndTheLiveArmourDoesNotDecide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two fighters swing the Heavy slot's strike at three creatures 2 m ahead of each, all in the 120 degree cone: a
 * Brute-row creature and a Hellhound-row creature, both with no armour, and a Hellhound-row creature with 500 armour.
 * One swings Sundering Arc's own cell; THE CONTROL SWINGS THE SAME CELL LESS `MoreAgainstHeavilyArmoured`.
 *
 * Sundering Arc's Brute-row creature loses 1.2 times what its Hellhound-row creature loses (the same defences, so the
 * same share mitigated). The control's two lose the same, and the same as the arc's Hellhound-row creature: the key adds
 * nothing to a light row. AND THE LIVE ARMOUR DOES NOT DECIDE: the armoured Hellhound-row creature loses the same to the
 * arc as to the control, its 500 armour making it no heavily armoured kind.
 */
bool FCataclysmWarSkillsSunderingArcTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Swinger(World, FVector::ZeroVector);
	FWarSkillsFighter Plain(World, FVector(0.0f, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: two fighters"), Swinger.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	Swinger.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	const FName BruteRow(TEXT("Brute"));
	const FName HoundRow(TEXT("Hellhound"));
	const auto Three = [World, BruteRow, HoundRow](float Y, ACataclysmEnemyCharacter*& OutBrute,
												  ACataclysmEnemyCharacter*& OutHound,
												  ACataclysmEnemyCharacter*& OutArmouredHound)
	{
		// 1.5 m APART ACROSS THE SWING, so no two bodies overlap where they are spawned: the outer two are 37 degrees
		// off the facing and 2.5 m away, inside the 60 degrees either side and the 4 m the cell states.
		OutBrute = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, Y - 150.0f, 0.0f), BruteRow, 0.0f);
		OutHound = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, Y, 0.0f), HoundRow, 0.0f);
		OutArmouredHound = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, Y + 150.0f, 0.0f), HoundRow, 500.0f);
	};
	ACataclysmEnemyCharacter* ArcBrute = nullptr;
	ACataclysmEnemyCharacter* ArcHound = nullptr;
	ACataclysmEnemyCharacter* ArcArmoured = nullptr;
	ACataclysmEnemyCharacter* PlainBrute = nullptr;
	ACataclysmEnemyCharacter* PlainHound = nullptr;
	ACataclysmEnemyCharacter* PlainArmoured = nullptr;
	Three(0.0f, ArcBrute, ArcHound, ArcArmoured);
	Three(ControlY, PlainBrute, PlainHound, PlainArmoured);
	if (!TestTrue(TEXT("set-up: six creatures"),
				  ArcBrute && ArcHound && ArcArmoured && PlainBrute && PlainHound && PlainArmoured)
		|| !TestTrue(TEXT("set-up: DT_EnemyArchetypes calls the Brute's row heavily armoured"),
					 UCataclysmEnemyStrength::IsHeavilyArmoured(ArcBrute)))
	{
		return false;
	}

	FString Unkeyed(SunderingArcCell);
	Unkeyed.ReplaceInline(TEXT("; MoreAgainstHeavilyArmoured=20"), TEXT(""));
	UCataclysmStrikeSkill* Arc =
		Swinger.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SunderingArcCell, TEXT("Sundering Arc"));
	UCataclysmStrikeSkill* PlainArc =
		Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, Unkeyed, TEXT("A Plain Arc"));
	if (!TestTrue(TEXT("set-up: both strikes are granted"), Arc && PlainArc)
		|| !TestEqual(TEXT("set-up: the control's cell states no armoured bonus"),
					  PlainArc->Params.MoreAgainstHeavilyArmouredPercent, 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("Sundering Arc is swung"), Swinger.Use(Arc));
	TestTrue(TEXT("the control is swung"), Plain.Use(PlainArc));

	const float ArcBruteLost = WarSkillsHealthLost(ArcBrute);
	const float ArcHoundLost = WarSkillsHealthLost(ArcHound);
	const float ArcArmouredLost = WarSkillsHealthLost(ArcArmoured);
	const float PlainBruteLost = WarSkillsHealthLost(PlainBrute);
	const float PlainHoundLost = WarSkillsHealthLost(PlainHound);
	const float PlainArmouredLost = WarSkillsHealthLost(PlainArmoured);
	if (!TestTrue(FString::Printf(TEXT("set-up: each swing hurt its light creature (%.2f, %.2f)"), ArcHoundLost,
								  PlainHoundLost),
				  ArcHoundLost > 0.0f && PlainHoundLost > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the Brute-row creature loses 1.2 times the Hellhound-row creature to Sundering Arc"), ArcBruteLost,
			  ArcHoundLost * 1.2f, ArcHoundLost * 0.005f);
	TestEqual(TEXT("control: the plain arc's Brute-row and Hellhound-row creatures lose the same"), PlainBruteLost,
			  PlainHoundLost, PlainHoundLost * 0.005f);
	TestEqual(TEXT("control: and the key adds nothing to a light row"), ArcHoundLost, PlainHoundLost,
			  PlainHoundLost * 0.005f);
	TestTrue(FString::Printf(TEXT("set-up: 500 armour does mitigate (%.2f against %.2f)"), PlainArmouredLost,
							 PlainHoundLost),
			 PlainArmouredLost < PlainHoundLost);
	TestEqual(TEXT("the armoured Hellhound-row creature loses the same to the arc as to the control"), ArcArmouredLost,
			  PlainArmouredLost, FMath::Max(0.01f, PlainArmouredLost * 0.005f));
	return true;
}

// ---------------------------------------------------------------------------
// W8, a trap that casts its own row (issue #2972, slice WS3): Bolt Trap, Proximity Mine, Snare Line, Impaler, Gut Wire.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * THE FIVE CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_2H_Crossbow_Special`, `War_Dagger_Special`,
	 * `War_Whip_Special`, `War_Spear_Heavy` and `War_Dagger_Heavy`. `tools/tests/test_war_skills_row_traps.py` compares
	 * each with the generated table's, because these tests read the cell and not the DataTable asset.
	 */
	const TCHAR* const BoltTrapCell =
		TEXT("PlacesTrap=1; TriggerRadius=3; Range=14; Radius=0.5; Speed=3000; ForcedMovement=Pin; "
			 "ForcedMovementDuration=2");
	const TCHAR* const ProximityMineCell = TEXT("PlacesTrap=1; ArmingSeconds=0.5; Radius=3; Angle=360; Ailment=Bleed");
	// SNARE LINE AND IMPALER AS THE RULINGS OF 2026-11-28 MADE THEM DISTINCT.
	const TCHAR* const SnareLineCell =
		TEXT("PlacesTrap=1; TriggerRadius=4; Radius=4; Angle=360; MaxTargets=1; ForcedMovement=Pull,Pin; "
			 "ForcedMovementDuration=3; Ailment=Bleed");
	const TCHAR* const ImpalerCell =
		TEXT("PlacesTrap=1; TriggerRadius=1.5; Radius=2; Angle=360; ForcedMovement=Pin; ForcedMovementDuration=2");
	const TCHAR* const GutWireCell =
		TEXT("PlacesTrap=1; ArmingSeconds=0; LaidAsWire=1; LaidAhead=1; TriggerRadius=1.25; Radius=1; Angle=360; "
			 "MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2");

	/** A War row of `Shape` reading `Cell`, made for and sitting on `Slot`, as the weapon slots hand one over. */
	FCataclysmWeaponSkill WarSkillsTrapRow(const TCHAR* Cell, ECataclysmSkillShape Shape, ECataclysmAbilitySlot Slot,
										   const TCHAR* Name)
	{
		FCataclysmWeaponSkill Row;
		Row.Slot = Slot;
		Row.DesignedSlot = Slot;
		Row.Name = Name;
		Row.Shape = Shape;
		Row.Params = UCataclysmSkillShapes::ParseParams(Cell);
		Row.Tags = UCataclysmSkillShapes::TagsFromCell(
			TEXT("Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, Type.Trap, Slot.Heavy"));
		return Row;
	}

	/**
	 * `FWarSkillsTrapper` WITH NO SLOT CONVERTED INTO A TRAP: its stat line emptied, so nothing but a W8 row places a
	 * trap that goes off, a weapon's damage of 100, and mana to spare for a press.
	 */
	struct FWarSkillsRowTrapper : public FWarSkillsTrapper
	{
		FWarSkillsRowTrapper(UWorld* World, const FVector& Home) : FWarSkillsTrapper(World, Home)
		{
			if (!System)
			{
				return;
			}
			System->SetStatInputs({});
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(),
											WarSkillsWeaponDamage);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		/** The point `Metres` east of home. */
		FVector East(float Metres) const
		{
			return Character->GetActorLocation() + FVector(Metres * WarSkillsMetre, 0.0f, 0.0f);
		}

		/** Impaler's trap placed `Metres` east of home, or null. */
		ACataclysmMinion* PlaceImpaler(float Metres) const
		{
			return ACataclysmMinion::PlaceRowTrap(
				Character, WarSkillsTrapRow(ImpalerCell, ECataclysmSkillShape::Strike, ECataclysmAbilitySlot::Heavy,
											TEXT("Impaler")),
				East(Metres));
		}
	};

	/** Whether `Trap` is gone or going: a trap used up is destroyed by `ACataclysmMinion::TriggerSkillTrap`. */
	bool WarSkillsTrapIsSpent(const ACataclysmMinion* Trap)
	{
		return !IsValid(Trap) || Trap->IsActorBeingDestroyed();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsRowTrapParseTest,
	"Cataclysm.WarSkills.RowTrapKeysAreReadAndABadValueIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The five rows' cells read with no error and say what their sentences say: each places a trap; Bolt Trap's 3 m detection
 * radius and its 2 s pin; Proximity Mine's 0.5 s arming and 3 m blast; Gut Wire's instant arming and double bleed;
 * Impaler's 1.5 m trigger, 2 m circle and 2 s pin; Snare Line's 4 m trigger and strike and its 3 s hold (the rulings
 * of 2026-11-28). Refused, each with the reason: `PlacesTrap` of
 * nought or 2, a radius of nought or below, an arming time below nought, and either figure on a row that places no trap.
 * THE CONTROL: a cell stating none of the three places no trap and keeps the machinery's figures (nought, minus one).
 */
bool FCataclysmWarSkillsRowTrapParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	FString Error;
	const FCataclysmSkillShapeParams Bolt = UCataclysmSkillShapes::ParseParams(BoltTrapCell, &Error);
	TestTrue(TEXT("Bolt Trap's cell reads with no error"), Bolt.bValid && Error.IsEmpty());
	TestTrue(TEXT("it places a trap"), Bolt.bPlacesTrap);
	TestEqual(TEXT("with a 3 m detection radius"), Bolt.TrapTriggerRadiusCm, 300.0f, 0.01f);
	TestEqual(TEXT("and the machinery's arming time, stating none"), Bolt.TrapArmingSeconds, -1.0f);
	TestTrue(TEXT("which pins"), Bolt.ForcedMovement.Contains(TEXT("Pin")));
	TestEqual(TEXT("for 2 seconds"), Bolt.ForcedMovementDuration, 2.0f, 0.001f);

	const FCataclysmSkillShapeParams Mine = UCataclysmSkillShapes::ParseParams(ProximityMineCell, &Error);
	TestTrue(TEXT("Proximity Mine's cell reads with no error"), Mine.bValid && Error.IsEmpty());
	TestEqual(TEXT("it arms after 0.5 seconds"), Mine.TrapArmingSeconds, 0.5f, 0.001f);
	TestEqual(TEXT("with the machinery's trigger radius, stating none"), Mine.TrapTriggerRadiusCm, 0.0f);
	TestEqual(TEXT("in a 3 m blast"), Mine.RadiusCm, 300.0f, 0.01f);

	const FCataclysmSkillShapeParams Wire = UCataclysmSkillShapes::ParseParams(GutWireCell, &Error);
	TestTrue(TEXT("Gut Wire's cell reads with no error"), Wire.bValid && Error.IsEmpty());
	TestEqual(TEXT("it arms at once"), Wire.TrapArmingSeconds, 0.0f);
	TestEqual(TEXT("its bleed is at double its normal damage"), Wire.AilmentMagnitude, 2.0f, 0.001f);

	const FCataclysmSkillShapeParams Impaler = UCataclysmSkillShapes::ParseParams(ImpalerCell, &Error);
	TestTrue(TEXT("Impaler's cell reads with no error"), Impaler.bValid && Error.IsEmpty());
	TestEqual(TEXT("its trap is set off within 1.5 m"), Impaler.TrapTriggerRadiusCm, 150.0f, 0.01f);
	TestEqual(TEXT("its spikes erupt in a 2 m circle"), Impaler.RadiusCm, 200.0f, 0.01f);
	TestEqual(TEXT("striking every enemy in it, no cap"), Impaler.MaxTargets, 0);
	TestEqual(TEXT("and pins for 2 seconds"), Impaler.ForcedMovementDuration, 2.0f, 0.001f);

	const FCataclysmSkillShapeParams Snare = UCataclysmSkillShapes::ParseParams(SnareLineCell, &Error);
	TestTrue(TEXT("Snare Line's cell reads with no error"), Snare.bValid && Error.IsEmpty());
	TestEqual(TEXT("its trap is set off within 4 m"), Snare.TrapTriggerRadiusCm, 400.0f, 0.01f);
	TestEqual(TEXT("and its lash reaches 4 m"), Snare.RadiusCm, 400.0f, 0.01f);
	TestTrue(TEXT("it drags"), Snare.ForcedMovement.Contains(TEXT("Pull")));
	TestEqual(TEXT("the whole way, stating no distance"), Snare.ForcedMovementDistanceCm, 0.0f);
	TestEqual(TEXT("it holds its enemy for 3 seconds"), Snare.ForcedMovementDuration, 3.0f, 0.001f);

	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Radius=1; Angle=360"), &Error);
	TestTrue(TEXT("control: a cell stating none reads"), Plain.bValid && Error.IsEmpty());
	TestFalse(TEXT("control: and places no trap"), Plain.bPlacesTrap);
	TestEqual(TEXT("control: no TriggerRadius is nought"), Plain.TrapTriggerRadiusCm, 0.0f);
	TestEqual(TEXT("control: no ArmingSeconds is minus one"), Plain.TrapArmingSeconds, -1.0f);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Radius=1; Angle=360; PlacesTrap=0"), TEXT("PlacesTrap=0 must be 1"));
	Refuses(TEXT("Radius=1; Angle=360; PlacesTrap=2"), TEXT("PlacesTrap=2 must be 1"));
	Refuses(TEXT("Radius=1; Angle=360; PlacesTrap=1; TriggerRadius=0"), TEXT("must be above nought"));
	Refuses(TEXT("Radius=1; Angle=360; PlacesTrap=1; TriggerRadius=-2"), TEXT("must be above nought"));
	Refuses(TEXT("Radius=1; Angle=360; PlacesTrap=1; ArmingSeconds=-1"), TEXT("must not be below nought"));
	Refuses(TEXT("Radius=1; Angle=360; TriggerRadius=2"), TEXT("need PlacesTrap=1"));
	Refuses(TEXT("Radius=1; Angle=360; ArmingSeconds=0"), TEXT("need PlacesTrap=1"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsRowTrapTriggerTest,
	"Cataclysm.WarSkills.ARowTrapCastsItsRowOnceAtTheEnemyThatComesWithinItsRadiusAfterArmingAndIsSpent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Impaler's trap, on a player with NO SLOT CONVERTED into a trap, so only W8 can make it go off. THE FIRST CONTROL: placed
 * with an enemy half a metre from it, its step does nothing while it arms (its 1 s, the machinery's), and the enemy is
 * neither hurt nor pinned. Armed, the next step sets it off: the enemy is hurt and pinned (the row's rider), the trap went
 * off once and is spent, and a second enemy 3 m beyond the first, outside the 2 m circle centred on it (Impaler as ruled
 * on 2026-11-28; it stood 1.4 m on the trap's other side while the strike was 1 m), is untouched. THE SECOND CONTROL, on a
 * fresh trap: armed with an enemy 2.5 m away -- outside the
 * row's 1.5 m, inside the machinery's 3 m -- its step does nothing, the enemy is untouched, and the trap stands.
 */
bool FCataclysmWarSkillsRowTrapTriggerTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player with no slot converted"), Player.IsUsable()))
	{
		return false;
	}
	TestFalse(TEXT("set-up: the Heavy slot is not converted into a trap"),
			  Player.System->SlotIsASkillTrap(ECataclysmAbilitySlot::Heavy));

	ACataclysmMinion* Trap = Player.PlaceImpaler(10.0f);
	ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(10.5f), NAME_None);
	ACataclysmEnemyCharacter* OtherSide = WarSkillsMonsterAt(World, Player.East(13.5f), NAME_None);
	if (!TestTrue(TEXT("set-up: a trap and two enemies"), Trap && Triggering && OtherSide))
	{
		return false;
	}
	TestTrue(TEXT("it is a skill trap"), Trap->IsSkillTrap());
	TestTrue(TEXT("that casts its own row"), Trap->bSkillTrapCastsItsOwnRow);
	TestFalse(TEXT("which places no trap again"), Trap->SkillTrapOwnRow.Params.bPlacesTrap);

	// THE FIRST CONTROL: NOTHING WHILE IT ARMS.
	TestFalse(TEXT("control: placed, it is still arming"), Trap->bSkillTrapArmed);
	TestFalse(TEXT("control: its step does nothing while it arms, an enemy half a metre away"), Trap->StepSkillTrap());
	TestEqual(TEXT("control: the enemy is not hurt"), WarSkillsHealthLost(Triggering), 0.0f, 0.01f);
	TestFalse(TEXT("control: nor pinned"), UCataclysmSkillEffects::IsPinned(Triggering));
	TestFalse(TEXT("control: and the trap stands"), WarSkillsTrapIsSpent(Trap));

	// ARMED: THE ENEMY WITHIN ITS RADIUS SETS IT OFF.
	Trap->BeginSkillTrapArming(0.0f);
	TestTrue(TEXT("armed"), Trap->bSkillTrapArmed);
	TestTrue(TEXT("its step sets it off"), Trap->StepSkillTrap());
	TestEqual(TEXT("it went off once"), Trap->SkillTrapTriggersMade, 1);
	TestTrue(FString::Printf(TEXT("the enemy that set it off is hurt (%.1f)"), WarSkillsHealthLost(Triggering)),
			 WarSkillsHealthLost(Triggering) > 0.0f);
	TestTrue(TEXT("and pinned, the row's rider"), UCataclysmSkillEffects::IsPinned(Triggering));
	TestEqual(TEXT("the enemy 3 m beyond it, outside the 2 m circle centred on the first, is untouched"),
			  WarSkillsHealthLost(OtherSide), 0.0f, 0.01f);
	TestFalse(TEXT("nor pinned"), UCataclysmSkillEffects::IsPinned(OtherSide));
	TestTrue(TEXT("and the trap is spent"), WarSkillsTrapIsSpent(Trap));

	// THE SECOND CONTROL, ON A FRESH TRAP: AN ENEMY OUTSIDE THE ROW'S RADIUS.
	ACataclysmMinion* Fresh = Player.PlaceImpaler(30.0f);
	ACataclysmEnemyCharacter* Outside = WarSkillsMonsterAt(World, Player.East(32.5f), NAME_None);
	if (!TestTrue(TEXT("set-up: a fresh trap and an enemy 2.5 m from it"), Fresh && Outside))
	{
		return false;
	}
	Fresh->BeginSkillTrapArming(0.0f);
	TestFalse(TEXT("control: armed, its step does nothing for an enemy outside its 1.5 m"), Fresh->StepSkillTrap());
	TestEqual(TEXT("control: that enemy is untouched"), WarSkillsHealthLost(Outside), 0.0f, 0.01f);
	TestEqual(TEXT("control: the trap has not gone off"), Fresh->SkillTrapTriggersMade, 0);
	TestFalse(TEXT("control: and stands"), WarSkillsTrapIsSpent(Fresh));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsRowTrapFiguresTest,
	"Cataclysm.WarSkills.ARowTrapTakesItsRowsArmingAndRadiusAndTheTrapTreeSetsItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The figures each row gives its trap, and the trap tree reaching it. Gut Wire's trap is armed the moment it is placed;
 * Proximity Mine's arms 0.5 s after; Bolt Trap's, stating none, after the machinery's 1 s. Impaler's trigger radius is its
 * 1.5 m; Proximity Mine's, stating none, the machinery's 3 m. A Projectile's trap fires from the trap and a Strike's casts
 * from its enemy. THE CONTROL OF THE KEY: a row stating no `PlacesTrap` places nothing. And a forced set-off -- Cavalry
 * Charge's `SetsOffTrapsWithin`, the trap tree's set-offs -- records Impaler's trap for this player with no slot converted,
 * and not the converted Heavy slot's trap standing beside it, which waits while its slot is not converted.
 */
bool FCataclysmWarSkillsRowTrapFiguresTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player with no slot converted"), Player.IsUsable()))
	{
		return false;
	}
	const FCataclysmWeaponSkill Wire =
		WarSkillsTrapRow(GutWireCell, ECataclysmSkillShape::Strike, ECataclysmAbilitySlot::Heavy, TEXT("Gut Wire"));
	const FCataclysmWeaponSkill Mine = WarSkillsTrapRow(ProximityMineCell, ECataclysmSkillShape::Strike,
														ECataclysmAbilitySlot::Special, TEXT("Proximity Mine"));
	const FCataclysmWeaponSkill Bolt = WarSkillsTrapRow(BoltTrapCell, ECataclysmSkillShape::Projectile,
														ECataclysmAbilitySlot::Special, TEXT("Bolt Trap"));
	ACataclysmMinion* WireTrap = ACataclysmMinion::PlaceRowTrap(Player.Character, Wire, Player.East(10.0f));
	ACataclysmMinion* MineTrap = ACataclysmMinion::PlaceRowTrap(Player.Character, Mine, Player.East(20.0f));
	ACataclysmMinion* BoltTrap = ACataclysmMinion::PlaceRowTrap(Player.Character, Bolt, Player.East(30.0f));
	ACataclysmMinion* ImpalerTrap = Player.PlaceImpaler(40.0f);
	if (!TestTrue(TEXT("set-up: four traps placed"), WireTrap && MineTrap && BoltTrap && ImpalerTrap))
	{
		return false;
	}

	TestTrue(TEXT("Gut Wire's trap is armed the moment it is placed"), WireTrap->bSkillTrapArmed);
	TestFalse(TEXT("Proximity Mine's is not"), MineTrap->bSkillTrapArmed);
	TestEqual(TEXT("it arms 0.5 s after placing"),
			  MineTrap->SkillTrapArmsAtAgeSeconds - MineTrap->GetGameTimeSinceCreation(), 0.5f, 0.01f);
	TestEqual(TEXT("Bolt Trap's, stating none, after the machinery's 1 s"),
			  BoltTrap->SkillTrapArmsAtAgeSeconds - BoltTrap->GetGameTimeSinceCreation(),
			  ACataclysmMinion::SkillTrapArmSeconds, 0.01f);
	TestEqual(TEXT("Impaler's trigger radius is its 1.5 m"), ImpalerTrap->SkillTrapBaseTriggerRadiusCm(), 150.0f, 0.01f);
	TestEqual(TEXT("Bolt Trap's is its stated 3 m"), BoltTrap->SkillTrapBaseTriggerRadiusCm(), 300.0f, 0.01f);
	TestEqual(TEXT("Proximity Mine's, stating none, the machinery's 3 m"), MineTrap->SkillTrapBaseTriggerRadiusCm(),
			  ACataclysmMinion::SkillTrapTriggerRadiusCm, 0.01f);
	TestFalse(TEXT("a Projectile's trap fires from the trap"), ACataclysmMinion::RowTrapCastsFromItsEnemy(Bolt));
	TestTrue(TEXT("a Strike's casts from its enemy"), ACataclysmMinion::RowTrapCastsFromItsEnemy(Mine));
	TestFalse(TEXT("but a Strike that pulls, Snare Line's, casts from the trap (ruled 2026-11-28)"),
			  ACataclysmMinion::RowTrapCastsFromItsEnemy(WarSkillsTrapRow(
				  SnareLineCell, ECataclysmSkillShape::Strike, ECataclysmAbilitySlot::Special, TEXT("Snare Line"))));
	TestTrue(TEXT("and Impaler, which only pins, casts from its enemy"),
			 ACataclysmMinion::RowTrapCastsFromItsEnemy(WarSkillsTrapRow(
				 ImpalerCell, ECataclysmSkillShape::Strike, ECataclysmAbilitySlot::Heavy, TEXT("Impaler"))));
	TestEqual(TEXT("all four count among the player's skill traps"),
			  ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 4);

	const FCataclysmWeaponSkill Unstated = WarSkillsTrapRow(TEXT("Radius=1; Angle=360"), ECataclysmSkillShape::Strike,
															ECataclysmAbilitySlot::Heavy, TEXT("Plain"));
	TestNull(TEXT("control of the key: a row stating no PlacesTrap places nothing"),
			 ACataclysmMinion::PlaceRowTrap(Player.Character, Unstated, Player.East(50.0f)));

	// A FORCED SET-OFF, 60 M EAST, WHERE A FRESH IMPALER TRAP AND A CONVERTED HEAVY SLOT'S TRAP STAND A METRE APART.
	ACataclysmMinion* SetOff = Player.PlaceImpaler(60.0f);
	ACataclysmMinion* Converted =
		ACataclysmMinion::PlaceSkillTrap(Player.Character, ECataclysmAbilitySlot::Heavy, Player.East(61.0f));
	if (!TestTrue(TEXT("set-up: the two traps 60 m east"), SetOff && Converted))
	{
		return false;
	}
	const FVector Place = Player.East(60.5f);
	TestEqual(TEXT("a set-off within 3 m records Impaler's trap and not the unconverted slot's"),
			  ACataclysmMinion::SetOffSkillTrapsNear(Player.Character, &Place, 300.0f, /*bNearestOnly=*/false,
													 /*Except=*/nullptr, /*bEvenForADeadPlayer=*/false),
			  1);
	TestFalse(TEXT("control: the converted slot's trap was not set off and stands"), WarSkillsTrapIsSpent(Converted));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsRowTrapPressTest,
	"Cataclysm.WarSkills.UsingARowThatPlacesATrapPlacesItAtTheFeetAndSwingsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Impaler granted on the Heavy key and used: the use places one trap, at the player's feet, holding Impaler's row with
 * `PlacesTrap` off, and an enemy a metre away is not struck (the trap is still arming). THE CONTROL: the same strike with
 * the trap keys taken out, granted on the Special key and used, places no trap.
 */
bool FCataclysmWarSkillsRowTrapPressTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Near = WarSkillsMonsterAt(World, Player.East(1.0f), NAME_None);
	if (!TestNotNull(TEXT("set-up: an enemy a metre away"), Near))
	{
		return false;
	}
	const auto Grant = [&Player](ECataclysmAbilitySlot Slot, const TCHAR* Cell) -> UCataclysmStrikeSkill*
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Strike)
		{
			Strike->SkillName = TEXT("Impaler");
			Strike->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(
				TEXT("Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, Type.Trap, Slot.Heavy"));
		}
		return Strike;
	};
	UCataclysmStrikeSkill* Impaler = Grant(ECataclysmAbilitySlot::Heavy, ImpalerCell);
	UCataclysmStrikeSkill* Plain = Grant(ECataclysmAbilitySlot::Special,
										 TEXT("Radius=1; Angle=360; MaxTargets=1; ForcedMovement=Pin; "
											  "ForcedMovementDuration=2"));
	if (!TestTrue(TEXT("set-up: both strikes granted"), Impaler && Plain))
	{
		return false;
	}

	TestTrue(TEXT("Impaler is used"), Player.System->TryActivateAbility(Impaler->GetCurrentAbilitySpecHandle(),
																		 /*bAllowRemoteActivation=*/false));
	const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(Player.Character);
	if (!TestEqual(TEXT("the use placed one trap"), Placed.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("which casts its own row"), Placed[0]->bSkillTrapCastsItsOwnRow);
	TestEqual(TEXT("Impaler's"), Placed[0]->SkillTrapOwnRow.Name, FString(TEXT("Impaler")));
	TestFalse(TEXT("with PlacesTrap off"), Placed[0]->SkillTrapOwnRow.Params.bPlacesTrap);
	TestTrue(TEXT("on the Heavy slot"), Placed[0]->SkillTrapSlot == ECataclysmAbilitySlot::Heavy);
	TestTrue(TEXT("at the player's feet, within a metre"),
			 FVector::Dist2D(Placed[0]->GetActorLocation(), Player.Character->GetActorLocation()) < WarSkillsMetre);
	TestEqual(TEXT("and the use swung at nothing: the enemy a metre away is not hurt"), WarSkillsHealthLost(Near), 0.0f,
			  0.01f);
	TestFalse(TEXT("nor pinned"), UCataclysmSkillEffects::IsPinned(Near));

	Player.System->TryActivateAbility(Plain->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	TestEqual(TEXT("control: the same strike without the trap keys places no trap"),
			  ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsRowTrapReservesTest,
	"Cataclysm.WarSkills.ATrapSkillsTrapReservesASkillTrapsFervourAndAPressWithNoRoomIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE SABOTEUR REWORK'S SLICE (a), 2026-12-02: a trap skill's trap reserves what a skill trap of its slot does
 * (`ACataclysmMinion::SkillTrapReserveFor`), and a press whose trap has no room in the pool is refused before it is paid
 * for. Impaler granted on the Heavy key, as in the test above, used by a player whose pool of 100 is empty of reserves:
 * one trap placed, reserving that figure. A second player whose pool is half that figure: the press is refused, no trap
 * is placed and no mana is taken. THE CONTROL is the first player, the same press with room.
 */
bool FCataclysmWarSkillsRowTrapReservesTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const auto Impaler = [](FWarSkillsRowTrapper& Player) -> UCataclysmStrikeSkill*
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Strike)
		{
			Strike->SkillName = TEXT("Impaler");
			Strike->Params = UCataclysmSkillShapes::ParseParams(ImpalerCell);
			Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(
				TEXT("Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, Type.Trap, Slot.Heavy"));
		}
		return Strike;
	};
	const auto Press = [](FWarSkillsRowTrapper& Player, UCataclysmStrikeSkill* Skill)
	{
		return Player.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
												 /*bAllowRemoteActivation=*/false);
	};

	FWarSkillsRowTrapper Roomy(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Cramped(World, FVector(5000.0f, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Roomy.IsUsable() && Cramped.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* RoomyImpaler = Impaler(Roomy);
	UCataclysmStrikeSkill* CrampedImpaler = Impaler(Cramped);
	if (!TestTrue(TEXT("set-up: Impaler granted to both"), RoomyImpaler && CrampedImpaler))
	{
		return false;
	}
	const float Reserve = ACataclysmMinion::SkillTrapReserveFor(Roomy.Character, ECataclysmAbilitySlot::Heavy);
	if (!TestTrue(TEXT("set-up: a skill trap of the Heavy slot reserves some Fervour"), Reserve > 0.0f))
	{
		return false;
	}

	TestTrue(TEXT("control: with room, Impaler is used"), Press(Roomy, RoomyImpaler));
	TestEqual(TEXT("control: and places one trap"), ACataclysmMinion::SkillTrapsOf(Roomy.Character).Num(), 1);
	TestEqual(*FString::Printf(TEXT("which reserves %.2f Fervour"), Reserve),
			  UCataclysmCommand::ReservedFervourOf(Roomy.Character), Reserve, 0.001f);

	Cramped.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
											Reserve * 0.5f);
	Cramped.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
											Reserve * 0.5f);
	const float ManaBefore = Cramped.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
	TestFalse(TEXT("with no room for the trap's reserve, the press is refused"), Press(Cramped, CrampedImpaler));
	TestEqual(TEXT("no trap is placed"), ACataclysmMinion::SkillTrapsOf(Cramped.Character).Num(), 0);
	TestEqual(TEXT("and no mana is taken"),
			  Cramped.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()), ManaBefore, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------
// Snare Line and Impaler made distinct: the owner's "Yes, make them distinct (Rec.)" and the coordinating session's
// rulings of 2026-11-28. A row trap that pulls or drags casts from the trap (`ACataclysmMinion::RowTrapCastsFromItsEnemy`).
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/** The seconds `Creature`'s longest running pin has left, or nought: the pin rides on a gameplay effect. */
	float WarSkillsPinSecondsLeft(const AActor* Creature)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Creature);
		if (!System)
		{
			return 0.0f;
		}
		FGameplayTagContainer Wanted;
		Wanted.AddTag(UCataclysmSkillEffects::PinnedTag());
		float Longest = 0.0f;
		for (const float Seconds :
			 System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Wanted)))
		{
			Longest = FMath::Max(Longest, Seconds);
		}
		return Longest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsImpalerCircleTest,
	"Cataclysm.WarSkills.ImpalersSpikesPinEveryEnemyWithinTwoMetresOfTheEnemyThatSetItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Impaler as ruled: "When an enemy walks over it, spikes erupt in a 2 meter circle, dealing heavy physical damage to every
 * enemy in it and pinning them in place for 2 seconds." Its trap, armed, set off by an enemy half a metre from it: that
 * enemy and a second 1.5 m beyond it -- inside the 2 m circle centred on the first, outside the trap's 1.5 m trigger --
 * are both hurt and both pinned for 2 s, 2 of 2. THE CONTROL: a third enemy 3 m beyond the first, outside the circle (a
 * body of 48 cm reaches 2.48 m at most), is neither hurt nor pinned. Its own world and trap.
 */
bool FCataclysmWarSkillsImpalerCircleTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player with no slot converted"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Trap = Player.PlaceImpaler(10.0f);
	ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(10.5f), NAME_None);
	ACataclysmEnemyCharacter* Beside = WarSkillsMonsterAt(World, Player.East(12.0f), NAME_None);
	ACataclysmEnemyCharacter* Beyond = WarSkillsMonsterAt(World, Player.East(13.5f), NAME_None);
	if (!TestTrue(TEXT("set-up: Impaler's trap and three enemies"), Trap && Triggering && Beside && Beyond))
	{
		return false;
	}
	TestTrue(TEXT("set-up: Impaler's row casts from its enemy"),
			 ACataclysmMinion::RowTrapCastsFromItsEnemy(Trap->SkillTrapOwnRow));

	Trap->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("armed, its step sets it off"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestTrue(TEXT("set off by the enemy half a metre from it"), Trap->SkillTrapTriggeringEnemy.Get() == Triggering);

	const int32 PinnedInside = (UCataclysmSkillEffects::IsPinned(Triggering) ? 1 : 0)
		+ (UCataclysmSkillEffects::IsPinned(Beside) ? 1 : 0);
	TestEqual(TEXT("2 of the 2 enemies inside the 2 m circle are pinned"), PinnedInside, 2);
	TestEqual(TEXT("the enemy that set it off, for 2 seconds"), WarSkillsPinSecondsLeft(Triggering), 2.0f, 0.05f);
	TestEqual(TEXT("and the one 1.5 m beyond it, for 2 seconds"), WarSkillsPinSecondsLeft(Beside), 2.0f, 0.05f);
	TestTrue(FString::Printf(TEXT("both are hurt (%.1f and %.1f)"), WarSkillsHealthLost(Triggering),
							 WarSkillsHealthLost(Beside)),
			 WarSkillsHealthLost(Triggering) > 0.0f && WarSkillsHealthLost(Beside) > 0.0f);

	// THE CONTROL: 3 M BEYOND THE FIRST, OUTSIDE THE CIRCLE.
	TestFalse(TEXT("control: the enemy 3 m beyond the first is not pinned"), UCataclysmSkillEffects::IsPinned(Beyond));
	TestEqual(TEXT("control: nor hurt"), WarSkillsHealthLost(Beyond), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSnareLineDragTest,
	"Cataclysm.WarSkills.SnareLineDragsTheEnemyThatSetItOffToTheTrapAndHoldsItThere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Snare Line as ruled: "When an enemy comes within 4 meters, the whip lashes out, drags it back to the trap and holds it
 * there for 3 seconds". Its trap, armed, with two enemies inside its 4 m: the one that sets it off 2.5 m east of it, the
 * nearer, and another 3 m west. After the trigger the enemy that set it off -- shown by identity, the trap's own record of
 * its triggering enemy -- stands within a metre of the trap, is hurt, and is pinned for 3 s. THE CONTROL: the farther
 * enemy, inside the trap's 4 m and the lash's 4 m but past the cap of one, has not moved, is not pinned and is not hurt.
 * The trap and the farther enemy's place are read before the trigger, as a trap used up is destroyed. Its own world.
 */
bool FCataclysmWarSkillsSnareLineDragTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player with no slot converted"), Player.IsUsable()))
	{
		return false;
	}
	const FCataclysmWeaponSkill Snare = WarSkillsTrapRow(SnareLineCell, ECataclysmSkillShape::Strike,
														 ECataclysmAbilitySlot::Special, TEXT("Snare Line"));
	ACataclysmMinion* Trap = ACataclysmMinion::PlaceRowTrap(Player.Character, Snare, Player.East(10.0f));
	ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(12.5f), NAME_None);
	ACataclysmEnemyCharacter* Farther = WarSkillsMonsterAt(World, Player.East(7.0f), NAME_None);
	if (!TestTrue(TEXT("set-up: Snare Line's trap and two enemies"), Trap && Triggering && Farther))
	{
		return false;
	}
	const FVector TrapPlace = Trap->GetActorLocation();
	const FVector FartherBefore = Farther->GetActorLocation();
	const float TriggeringFrom = FVector::Dist2D(Triggering->GetActorLocation(), TrapPlace);
	TestTrue(FString::Printf(TEXT("set-up: both inside the trap's 4 m, the one to set it off nearer (%.0f and %.0f cm)"),
							 TriggeringFrom, FVector::Dist2D(FartherBefore, TrapPlace)),
			 TriggeringFrom < FVector::Dist2D(FartherBefore, TrapPlace)
				 && FVector::Dist2D(FartherBefore, TrapPlace) < 4.0f * WarSkillsMetre);
	TestFalse(TEXT("set-up: Snare Line's row casts from the trap"),
			  ACataclysmMinion::RowTrapCastsFromItsEnemy(Trap->SkillTrapOwnRow));

	Trap->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("armed, its step sets it off"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestTrue(TEXT("set off by the nearer enemy"), Trap->SkillTrapTriggeringEnemy.Get() == Triggering);

	// THE ONE DRAGGED IS THE ONE THAT SET IT OFF.
	const float Dragged = FVector::Dist2D(Triggering->GetActorLocation(), TrapPlace);
	TestTrue(FString::Printf(TEXT("it is dragged from %.0f cm to within a metre of the trap (%.0f cm)"), TriggeringFrom,
							 Dragged),
			 Dragged < WarSkillsMetre);
	TestTrue(TEXT("and held there, pinned"), UCataclysmSkillEffects::IsPinned(Triggering));
	TestEqual(TEXT("for 3 seconds"), WarSkillsPinSecondsLeft(Triggering), 3.0f, 0.05f);
	TestTrue(FString::Printf(TEXT("and hurt (%.1f)"), WarSkillsHealthLost(Triggering)),
			 WarSkillsHealthLost(Triggering) > 0.0f);

	// THE CONTROL: THE FARTHER ENEMY, PAST THE CAP OF ONE.
	TestEqual(TEXT("control: the farther enemy has not moved"),
			  FVector::Dist(FartherBefore, Farther->GetActorLocation()), 0.0, 1.0);
	TestFalse(TEXT("control: is not pinned"), UCataclysmSkillEffects::IsPinned(Farther));
	TestEqual(TEXT("control: and is not hurt"), WarSkillsHealthLost(Farther), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsRowTrapStrikeCentreTest,
	"Cataclysm.WarSkills.ARowTrapThatDoesNotPullStillStrikesAroundTheEnemyThatSetItOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE GUARD ON THE CONDITION, so it cannot widen silently: a Strike row trap that does not pull, Proximity Mine's 3 m
 * blast, still casts from the enemy that set it off. Its trap, armed, with the enemy that sets it off 2.5 m east of it; a
 * second enemy 2.5 m beyond that one (5 m from the trap) and a third 2.8 m west of the trap (5.3 m from the first). The
 * blast centred on the first hurts the second and not the third; a blast centred on the trap would do the opposite.
 * Bodies of 48 cm reach 3.48 m at most. Its own world and trap.
 */
bool FCataclysmWarSkillsRowTrapStrikeCentreTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player with no slot converted"), Player.IsUsable()))
	{
		return false;
	}
	const FCataclysmWeaponSkill Mine = WarSkillsTrapRow(ProximityMineCell, ECataclysmSkillShape::Strike,
														ECataclysmAbilitySlot::Special, TEXT("Proximity Mine"));
	ACataclysmMinion* Trap = ACataclysmMinion::PlaceRowTrap(Player.Character, Mine, Player.East(10.0f));
	ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(12.5f), NAME_None);
	ACataclysmEnemyCharacter* BeyondIt = WarSkillsMonsterAt(World, Player.East(15.0f), NAME_None);
	ACataclysmEnemyCharacter* BesideTheTrap = WarSkillsMonsterAt(World, Player.East(7.2f), NAME_None);
	if (!TestTrue(TEXT("set-up: Proximity Mine's trap and three enemies"),
				  Trap && Triggering && BeyondIt && BesideTheTrap))
	{
		return false;
	}

	Trap->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("armed, its step sets it off"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestTrue(TEXT("set off by the nearer enemy, 2.5 m east"), Trap->SkillTrapTriggeringEnemy.Get() == Triggering);
	TestTrue(FString::Printf(TEXT("that enemy is hurt (%.1f)"), WarSkillsHealthLost(Triggering)),
			 WarSkillsHealthLost(Triggering) > 0.0f);
	TestTrue(FString::Printf(TEXT("the blast is centred on it: the enemy 2.5 m beyond it, 5 m from the trap, is hurt (%.1f)"),
							 WarSkillsHealthLost(BeyondIt)),
			 WarSkillsHealthLost(BeyondIt) > 0.0f);
	TestEqual(TEXT("and not on the trap: the enemy 2.8 m from the trap, 5.3 m from it, is untouched"),
			  WarSkillsHealthLost(BesideTheTrap), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// The rest of slice WS3 (issue #2972), by the owner's rulings of 2026-11-28: shared piece A, a trap left at a move's
// departure point; shared piece B, a delayed cast at a marked point; Grapple; Artillery Barrage.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * THE TWO CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_Crossbow_Movement` and `War_Crossbow_Ultimate`.
	 * `tools/tests/test_war_skills_left_trap_and_delay.py` compares each with the generated table's, because these tests
	 * read the cell and not the DataTable asset.
	 */
	const TCHAR* const GrappleCell =
		TEXT("Mode=Charge; Range=14; Radius=1.5; LeavesTrapAtDeparture=1; TrapBlastRadius=3; PassesThroughEnemies=1");
	const TCHAR* const ArtilleryBarrageCell =
		TEXT("Range=14; Radius=1.5; Speed=0; CastDelay=1; Count=18; Duration=3; Interval=0.166; ScatterRadius=6; "
			 "LeavesTrapWhereItLands=1; TrapBlastRadius=3; ArmingSeconds=0");

	/** The tags of the two Crossbow rows, from the same file. */
	const TCHAR* const GrappleTags = TEXT("Item.Weapon.Crossbow, Element.War, Keyword.CC, Type.Trap, Slot.Movement");
	const TCHAR* const ArtilleryBarrageTags =
		TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.AOE.PointBlank, Stat.Offense.Global, Type.Trap, "
			 "Type.Ranged, Slot.Ultimate");

	/** Grant `T` reading `Cell` into `Slot` of `System`, at level 100, with `Tags`, and return its live instance. */
	template <typename T>
	T* WarSkillsGrantRowOn(UCataclysmAbilitySystemComponent* System, AActor* Avatar, ECataclysmAbilitySlot Slot,
						   const FString& Cell, const TCHAR* Name, const TCHAR* Tags)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Avatar);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Instance)
		{
			Instance->SkillName = Name;
			Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Instance->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Instance;
	}

	/** Use `Skill` aimed at `Aim`, as a free repeat aims (`AimPoint` answers `FreeRepeatAim`), since a test has no cursor. */
	bool WarSkillsUseAimedAt(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill, const FVector& Aim)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = true;
		Skill->FreeRepeatAim = Aim;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/**
	 * `WarSkillsMonsterAt` with its AI controller taken away, for a test that runs the world's clock: an enemy spawned
	 * into a world that has begun play is possessed by its AI (`AutoPossessAI`), which would walk it and swing at the
	 * player while the clock runs.
	 */
	ACataclysmEnemyCharacter* WarSkillsStillMonsterAt(UWorld* World, const FVector& At)
	{
		ACataclysmEnemyCharacter* Made = WarSkillsMonsterAt(World, At, NAME_None);
		if (Made)
		{
			Made->DetachFromControllerPendingDestroy();
		}
		return Made;
	}

	/** The fewest centimetres between any two of `Traps`, along the floor; a large figure for fewer than two. */
	float WarSkillsClosestTwo(const TArray<ACataclysmMinion*>& Traps)
	{
		float Closest = 1.0e9f;
		for (int32 First = 0; First < Traps.Num(); ++First)
		{
			for (int32 Second = First + 1; Second < Traps.Num(); ++Second)
			{
				Closest = FMath::Min(Closest, static_cast<float>(FVector::Dist2D(Traps[First]->GetActorLocation(),
																				 Traps[Second]->GetActorLocation())));
			}
		}
		return Closest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsLeftTrapParseTest,
	"Cataclysm.WarSkills.LeftTrapAndCastDelayKeysAreReadAndABadValueIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Grapple's and Artillery Barrage's cells read with no error and say what their sentences say: Grapple leaves a trap at
 * its departure of a 3 m blast and pulls 14 m; the Barrage marks a point up to 14 m away, waits 1 s, scatters 18 throws
 * over 6 m and leaves a mine of a 3 m blast, armed at once, where each lands. Refused, each with the reason: either switch
 * at nought or 2, a blast radius, a delay or a scatter of nought or below, a left trap with no blast radius, a blast radius
 * with no left trap, a left trap beside `PlacesTrap`, both switches together, a scatter with no rack, a landing trap with
 * no scatter, and W8's two figures with no trap at all. THE CONTROL: a cell stating none of the five keys leaves no trap,
 * waits for nothing and scatters nothing.
 */
bool FCataclysmWarSkillsLeftTrapParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	FString Error;
	const FCataclysmSkillShapeParams Grapple = UCataclysmSkillShapes::ParseParams(GrappleCell, &Error);
	TestTrue(TEXT("Grapple's cell reads with no error"), Grapple.bValid && Error.IsEmpty());
	TestTrue(TEXT("it leaves a trap at its departure"), Grapple.bLeavesTrapAtDeparture);
	TestFalse(TEXT("and not where anything lands"), Grapple.bLeavesTrapWhereItLands);
	TestEqual(TEXT("whose blast is 3 m"), Grapple.TrapBlastRadiusCm, 300.0f, 0.01f);
	TestTrue(TEXT("a charge"), Grapple.MovementMode == ECataclysmMovementMode::Charge);
	TestEqual(TEXT("of 14 m"), Grapple.RangeCm, 1400.0f, 0.01f);
	TestFalse(TEXT("that places no trap instead of moving"), Grapple.bPlacesTrap);

	const FCataclysmSkillShapeParams Barrage = UCataclysmSkillShapes::ParseParams(ArtilleryBarrageCell, &Error);
	TestTrue(TEXT("Artillery Barrage's cell reads with no error"), Barrage.bValid && Error.IsEmpty());
	TestEqual(TEXT("it marks a point up to 14 m away"), Barrage.RangeCm, 1400.0f, 0.01f);
	TestEqual(TEXT("and waits 1 second"), Barrage.CastDelaySeconds, 1.0f, 0.001f);
	TestEqual(TEXT("then throws 18"), Barrage.Count, 18);
	TestTrue(TEXT("over no more than 3 seconds"), Barrage.Interval * static_cast<float>(Barrage.Count - 1) <= 3.0f);
	TestEqual(TEXT("scattered over 6 m"), Barrage.ScatterRadiusCm, 600.0f, 0.01f);
	TestTrue(TEXT("each leaving a trap where it lands"), Barrage.bLeavesTrapWhereItLands);
	TestEqual(TEXT("of a 3 m blast"), Barrage.TrapBlastRadiusCm, 300.0f, 0.01f);
	TestEqual(TEXT("armed at once"), Barrage.TrapArmingSeconds, 0.0f);

	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Range=14; Radius=1.5; Speed=0"),
																				&Error);
	TestTrue(TEXT("control: a cell stating none reads"), Plain.bValid && Error.IsEmpty());
	TestFalse(TEXT("control: and leaves no trap"), Plain.LeavesATrap());
	TestEqual(TEXT("control: waits for nothing"), Plain.CastDelaySeconds, 0.0f);
	TestEqual(TEXT("control: and scatters nothing"), Plain.ScatterRadiusCm, 0.0f);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=0; TrapBlastRadius=3"),
			TEXT("LeavesTrapAtDeparture=0 must be 1"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=2; TrapBlastRadius=3"),
			TEXT("LeavesTrapAtDeparture=2 must be 1"));
	Refuses(TEXT("Range=14; Count=2; Interval=1; ScatterRadius=6; LeavesTrapWhereItLands=0; TrapBlastRadius=3"),
			TEXT("LeavesTrapWhereItLands=0 must be 1"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=0"),
			TEXT("TrapBlastRadius=0 must be above nought"));
	Refuses(TEXT("Range=14; Radius=1; CastDelay=0"), TEXT("CastDelay=0 must be above nought"));
	Refuses(TEXT("Range=14; Radius=1; CastDelay=-1"), TEXT("must be above nought"));
	Refuses(TEXT("Range=14; Radius=1; Count=2; Interval=1; ScatterRadius=0"), TEXT("ScatterRadius=0 must be above nought"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1"), TEXT("needs a TrapBlastRadius above nought"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; TrapBlastRadius=3"), TEXT("TrapBlastRadius needs LeavesTrapAtDeparture=1"));
	Refuses(TEXT("Radius=1; Angle=360; PlacesTrap=1; LeavesTrapAtDeparture=1; TrapBlastRadius=3"),
			TEXT("cannot also leave one"));
	Refuses(TEXT("Range=14; Count=2; Interval=1; ScatterRadius=6; LeavesTrapAtDeparture=1; LeavesTrapWhereItLands=1; "
				 "TrapBlastRadius=3"),
			TEXT("a row states one"));
	Refuses(TEXT("Range=14; Radius=1; ScatterRadius=6"), TEXT("ScatterRadius needs a rack"));
	Refuses(TEXT("Range=14; Radius=1; Count=18; ScatterRadius=6"), TEXT("ScatterRadius needs a rack"));
	Refuses(TEXT("Range=14; Radius=1; Count=2; Interval=1; LeavesTrapWhereItLands=1; TrapBlastRadius=3"),
			TEXT("LeavesTrapWhereItLands needs a ScatterRadius"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; ArmingSeconds=0"), TEXT("need PlacesTrap=1 or a trap the row leaves"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsDepartureTrapTest,
	"Cataclysm.WarSkills.AMoveLeavesItsTrapWhereItSetOutFromAndTheTrapStrikesTheFirstEnemyToComeNear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SHARED PIECE A on a plain leap, so the piece is shown apart from Grapple's charge: a 10 m leap stating
 * `LeavesTrapAtDeparture=1; TrapBlastRadius=2`, used aimed 10 m east by a player with no slot converted into a trap. The
 * player arrives about 10 m east, and one trap stands -- WHERE IT SET OUT FROM, within half a metre of its start, and
 * not where it arrived. The trap casts its own row: a Strike of a 2 m blast all round that places no trap again, with
 * the machinery's 3 m trigger radius, not yet armed (the machinery's 1 s). Armed, its step does nothing for an enemy by
 * the arrival point (THE FIRST CONTROL: the trap is not there); then an enemy a metre from the departure point sets it
 * off: it is hurt, and the trap is spent. THE CONTROL OF THE KEY: a second player's same leap without the two keys leaves
 * no trap at all.
 */
bool FCataclysmWarSkillsDepartureTrapTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Other(World, FVector(0.0f, 60.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players with no slot converted"), Player.IsUsable() && Other.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Leap = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement,
		TEXT("Mode=Leap; Range=10; Radius=1; LeavesTrapAtDeparture=1; TrapBlastRadius=2"), TEXT("A Leaving Leap"),
		GrappleTags);
	UCataclysmMovementSkill* PlainLeap = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Other.System, Other.Character, ECataclysmAbilitySlot::Movement, TEXT("Mode=Leap; Range=10; Radius=1"),
		TEXT("A Plain Leap"), GrappleTags);
	if (!TestTrue(TEXT("set-up: both leaps granted"), Leap && PlainLeap))
	{
		return false;
	}

	const FVector Start = Player.Character->GetActorLocation();
	TestTrue(TEXT("the leap is used"), WarSkillsUseAimedAt(Player.System, Leap, Player.East(10.0f)));
	// A PLAYER'S LEAP TAKES ITS TIME IN THE AIR (2026-12-23).
	CataclysmTestWorld::RunClock(World, 0.5f);
	const FVector Arrived = Player.Character->GetActorLocation();
	TestTrue(FString::Printf(TEXT("the player arrived about 10 m east (%.0f cm)"), FVector::Dist2D(Start, Arrived)),
			 FVector::Dist2D(Start, Arrived) > 9.0f * WarSkillsMetre);
	const TArray<ACataclysmMinion*> Left = ACataclysmMinion::SkillTrapsOf(Player.Character);
	if (!TestEqual(TEXT("one trap stands"), Left.Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Trap = Left[0];
	TestTrue(TEXT("the one the leap records"), Leap->DepartureTrapLeft.Get() == Trap);
	TestTrue(FString::Printf(TEXT("where the player set out from (%.0f cm off)"),
							 FVector::Dist2D(Trap->GetActorLocation(), Start)),
			 FVector::Dist2D(Trap->GetActorLocation(), Start) < 50.0f);
	TestTrue(TEXT("and not where it arrived"), FVector::Dist2D(Trap->GetActorLocation(), Arrived) > 9.0f * WarSkillsMetre);
	TestTrue(TEXT("it casts its own row"), Trap->bSkillTrapCastsItsOwnRow);
	TestTrue(TEXT("a Strike"), Trap->SkillTrapOwnRow.Shape == ECataclysmSkillShape::Strike);
	TestEqual(TEXT("of a 2 m blast"), Trap->SkillTrapOwnRow.Params.RadiusCm, 200.0f, 0.01f);
	TestEqual(TEXT("all round"), Trap->SkillTrapOwnRow.Params.AngleDegrees, 360.0f, 0.01f);
	TestFalse(TEXT("that places no trap again"), Trap->SkillTrapOwnRow.Params.bPlacesTrap);
	TestFalse(TEXT("and leaves none"), Trap->SkillTrapOwnRow.Params.LeavesATrap());
	TestTrue(TEXT("on the Movement slot"), Trap->SkillTrapSlot == ECataclysmAbilitySlot::Movement);
	TestEqual(TEXT("with the machinery's trigger radius"), Trap->SkillTrapBaseTriggerRadiusCm(),
			  ACataclysmMinion::SkillTrapTriggerRadiusCm, 0.01f);
	TestFalse(TEXT("and still arming, the machinery's second"), Trap->bSkillTrapArmed);

	Trap->BeginSkillTrapArming(0.0f);
	ACataclysmEnemyCharacter* ByTheArrival = WarSkillsMonsterAt(World, Arrived + FVector(100.0f, 0.0f, 0.0f), NAME_None);
	if (!TestNotNull(TEXT("set-up: an enemy by the arrival point"), ByTheArrival))
	{
		return false;
	}
	TestFalse(TEXT("control: armed, its step does nothing for an enemy by the arrival point"), Trap->StepSkillTrap());
	TestEqual(TEXT("control: that enemy is untouched"), WarSkillsHealthLost(ByTheArrival), 0.0f, 0.01f);

	ACataclysmEnemyCharacter* ByTheStart = WarSkillsMonsterAt(World, Start + FVector(0.0f, 100.0f, 0.0f), NAME_None);
	if (!TestNotNull(TEXT("set-up: an enemy a metre from the departure point"), ByTheStart))
	{
		return false;
	}
	TestTrue(TEXT("an enemy a metre from the departure point sets it off"), Trap->StepSkillTrap());
	TestTrue(FString::Printf(TEXT("and is hurt (%.1f)"), WarSkillsHealthLost(ByTheStart)),
			 WarSkillsHealthLost(ByTheStart) > 0.0f);
	TestTrue(TEXT("and the trap is spent"), WarSkillsTrapIsSpent(Trap));

	TestTrue(TEXT("control: the plain leap is used"),
			 WarSkillsUseAimedAt(Other.System, PlainLeap, Other.East(10.0f)));
	// ONCE IT HAS LANDED: a leap leaves its trap then.
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("control of the key: a move without it leaves no trap"),
			  ACataclysmMinion::SkillTrapsOf(Other.Character).Num(), 0);
	TestNull(TEXT("control of the key: and records none"), PlainLeap->DepartureTrapLeft.Get());
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsCastDelayTest,
	"Cataclysm.WarSkills.ADelayedCastResolvesAtTheMarkedPointAfterItsDelayAndAnAimBeyondRangeIsClamped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * SHARED PIECE B on a plain landing throw, `Range=14; Radius=2; Speed=0; CastDelay=1`, aimed 8 m east. At the press the
 * point is marked 8 m east and the use is waiting; NOTHING HAPPENS BEFORE THE DELAY: the enemy standing on the marked
 * point is untouched at once and at 0.5 seconds. By 1.1 seconds it has been struck, and an enemy a metre from the
 * thrower -- inside the throw's radius of the THROWER, not of the point -- is untouched (THE FIRST CONTROL: it lands at
 * the point, not at the caster). AIMED 30 M EAST, the point is marked at 14 m, the row's range: by 1.1 seconds the
 * enemy at 14 m is struck and the one at 30 m is not. THE CONTROL OF THE KEY: the same throw with no `CastDelay`, aimed
 * at an enemy 8 m off, strikes it in the same call and is not left waiting.
 */
bool FCataclysmWarSkillsCastDelayTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 60.0f * WarSkillsMetre;
	FWarSkillsFighter Thrower(World, FVector::ZeroVector);
	FWarSkillsFighter OnThePoint(World, FVector(8.0f * WarSkillsMetre, 0.0f, 0.0f));
	FWarSkillsFighter BesideTheThrower(World, FVector(0.0f, -1.0f * WarSkillsMetre, 0.0f));
	FWarSkillsFighter AtTheRange(World, FVector(14.0f * WarSkillsMetre, 0.0f, 0.0f));
	FWarSkillsFighter BeyondTheRange(World, FVector(30.0f * WarSkillsMetre, 0.0f, 0.0f));
	FWarSkillsFighter PlainThrower(World, FVector(0.0f, ControlY, 0.0f));
	FWarSkillsFighter PlainTarget(World, FVector(8.0f * WarSkillsMetre, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: seven fighters"),
				  Thrower.IsUsable() && OnThePoint.IsUsable() && BesideTheThrower.IsUsable() && AtTheRange.IsUsable()
					  && BeyondTheRange.IsUsable() && PlainThrower.IsUsable() && PlainTarget.IsUsable()))
	{
		return false;
	}
	const FString Delayed(TEXT("Range=14; Radius=2; Speed=0; CastDelay=1"));
	UCataclysmProjectileSkill* Throw = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, Delayed, TEXT("A Delayed Throw"),
		TEXT("Element.War, Type.Projectile, Slot.Special"));
	UCataclysmProjectileSkill* PlainThrow = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		PlainThrower.System, PlainThrower.Actor, ECataclysmAbilitySlot::Special, TEXT("Range=14; Radius=2; Speed=0"),
		TEXT("A Throw At Once"), TEXT("Element.War, Type.Projectile, Slot.Special"));
	if (!TestTrue(TEXT("set-up: both throws granted"), Throw && PlainThrow))
	{
		return false;
	}
	const float Full = OnThePoint.Health();

	TestTrue(TEXT("the throw is used"),
			 WarSkillsUseAimedAt(Thrower.System, Throw, FVector(8.0f * WarSkillsMetre, 0.0f, 0.0f)));
	TestEqual(TEXT("the point is marked 8 m east"),
			  static_cast<float>(FVector::Dist2D(Throw->MarkedPoint, FVector(8.0f * WarSkillsMetre, 0.0f, 0.0f))), 0.0f,
			  1.0f);
	TestTrue(TEXT("and the use waits out its delay"), Throw->IsWaitingOutItsCastDelay());
	TestEqual(TEXT("nothing happens at once: the enemy on the point is untouched"), OnThePoint.Health(), Full, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("nor at 0.5 seconds"), OnThePoint.Health(), Full, 0.01f);
	TestTrue(TEXT("which is still waiting"), Throw->IsWaitingOutItsCastDelay());
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestTrue(FString::Printf(TEXT("by 1.1 seconds the enemy on the point is struck (%.1f lost)"),
							 Full - OnThePoint.Health()),
			 OnThePoint.Health() < Full);
	TestEqual(TEXT("control: the enemy a metre from the thrower is untouched: it landed at the point, not the caster"),
			  BesideTheThrower.Health(), Full, 0.01f);
	TestFalse(TEXT("and the use is over"), Throw->IsActive());

	const float AtTheRangeWas = AtTheRange.Health();
	TestTrue(TEXT("the throw is used aimed 30 m east"),
			 WarSkillsUseAimedAt(Thrower.System, Throw, FVector(30.0f * WarSkillsMetre, 0.0f, 0.0f)));
	TestEqual(TEXT("the point is marked at 14 m, the row's range"),
			  static_cast<float>(FVector::Dist2D(Throw->MarkedPoint, FVector(14.0f * WarSkillsMetre, 0.0f, 0.0f))), 0.0f,
			  1.0f);
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("by 1.1 seconds the enemy at 14 m is struck"), AtTheRange.Health() < AtTheRangeWas);
	TestEqual(TEXT("and the one at 30 m is not"), BeyondTheRange.Health(), Full, 0.01f);

	const float PlainWas = PlainTarget.Health();
	TestTrue(TEXT("control: the throw with no delay is used"),
			 WarSkillsUseAimedAt(PlainThrower.System, PlainThrow, FVector(8.0f * WarSkillsMetre, ControlY, 0.0f)));
	TestTrue(TEXT("control of the key: it strikes in the same call"), PlainTarget.Health() < PlainWas);
	TestFalse(TEXT("control of the key: and waits for nothing"), PlainThrow->IsWaitingOutItsCastDelay());
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsGrappleTest,
	"Cataclysm.WarSkills.GrapplePullsItsUserToTheAimWithinFourteenMetresAndLeavesATripMineWhereItSetOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Grapple's own cell, granted on the Movement key and used aimed 20 m east: "Fire a grappling bolt at a location within
 * 14 meters and pull yourself there, striking every enemy on your way and leaving a trip mine at your departure point." The player is pulled to about 14 m
 * east (the aim clamped to the range), and one trip mine stands where it set out, holding Grapple's row made a 3 m
 * blast, Grapple's name and its Crossbow tags, with the machinery's trigger radius. THE CONTROL: aimed 6 m east, within
 * the range, it is pulled 6 m and not 14, and leaves a second mine where that pull began.
 */
bool FCataclysmWarSkillsGrappleTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Grapple = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, GrappleCell, TEXT("Grapple"), GrappleTags);
	if (!TestNotNull(TEXT("set-up: Grapple granted"), Grapple))
	{
		return false;
	}

	const FVector Start = Player.Character->GetActorLocation();
	TestTrue(TEXT("Grapple is used aimed 20 m east"), WarSkillsUseAimedAt(Player.System, Grapple, Player.East(20.0f)));
	const FVector Arrived = Player.Character->GetActorLocation();
	TestEqual(TEXT("the player is pulled to 14 m east, the aim clamped to the range"),
			  static_cast<float>(FVector::Dist2D(Start, Arrived)), 1400.0f, 50.0f);
	TestNull(TEXT("no mine lies there while the body is on its way"), Grapple->DepartureTrapLeft.Get());
	CataclysmTestWorld::RunClock(World, 0.5f);
	ACataclysmMinion* Mine = Grapple->DepartureTrapLeft.Get();
	if (!TestNotNull(TEXT("a trip mine was left"), Mine))
	{
		return false;
	}
	TestTrue(TEXT("where the pull began"), FVector::Dist2D(Mine->GetActorLocation(), Start) < 50.0f);
	TestEqual(TEXT("Grapple's"), Mine->SkillTrapOwnRow.Name, FString(TEXT("Grapple")));
	TestEqual(TEXT("a 3 m blast"), Mine->SkillTrapOwnRow.Params.RadiusCm, 300.0f, 0.01f);
	TestTrue(TEXT("carrying the Crossbow's tag"),
			 Mine->SkillTrapOwnRow.Tags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Item.Weapon.Crossbow")),
																					/*ErrorIfNotFound=*/false)));
	TestEqual(TEXT("with the machinery's trigger radius"), Mine->SkillTrapBaseTriggerRadiusCm(),
			  ACataclysmMinion::SkillTrapTriggerRadiusCm, 0.01f);

	const FVector SecondStart = Player.Character->GetActorLocation();
	TestTrue(TEXT("control: Grapple is used aimed 6 m on"),
			 WarSkillsUseAimedAt(Player.System, Grapple, SecondStart + FVector(6.0f * WarSkillsMetre, 0.0f, 0.0f)));
	TestEqual(TEXT("control: it is pulled 6 m, not 14"),
			  static_cast<float>(FVector::Dist2D(SecondStart, Player.Character->GetActorLocation())), 600.0f, 50.0f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("control: and a second mine stands"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 2);
	ACataclysmMinion* SecondMine = Grapple->DepartureTrapLeft.Get();
	TestTrue(TEXT("control: where that pull began"),
			 SecondMine && FVector::Dist2D(SecondMine->GetActorLocation(), SecondStart) < 50.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsLeftTrapIsNoMeleeBlowTest,
	"Cataclysm.WarSkills.TheMineGrappleLeavesIsNoMeleeBlowAndLeavesTheStoreForTheNextMeleeAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #3260. Grapple is a charge tagged `Type.Melee`, as its row has been since 2026-12-10, and the mine it leaves
 * carries none of the delivery tags, keeping `Type.Trap` and the Crossbow's. A player holding Nothing Wasted ("Damage your
 * Armor and Damage Reduction remove is added to your next melee attack") has 50 in its store: an enemy sets the mine off
 * and is hurt, and the store still holds 50. CONTROL: Impaler's trap, which the skill places and which is the skill's own
 * melee blow, keeps `Type.Melee` and spends the store.
 */
bool FCataclysmWarSkillsLeftTrapIsNoMeleeBlowTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Grapple = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, GrappleCell, TEXT("Grapple"),
		TEXT("Item.Weapon.Crossbow, Element.War, Keyword.CC, Type.Trap, Type.Melee, Keyword.Charge, Slot.Movement"));
	if (!TestNotNull(TEXT("set-up: Grapple granted"), Grapple))
	{
		return false;
	}
	FCataclysmStatModifier Cap;
	Cap.Bucket = ECataclysmStatBucket::Flat;
	Cap.Source = ECataclysmModifierSource::PassiveKeystone;
	Cap.Value = 100.0f;
	TMap<FName, FCataclysmStatInputs> Stats;
	Stats.FindOrAdd(FName(UCataclysmAbilitySystemComponent::MitigatedAddedCapStat)).Modifiers.Add(Cap);
	Player.System->SetStatInputs(MoveTemp(Stats));

	const FVector Start = Player.Character->GetActorLocation();
	TestTrue(TEXT("Grapple is used aimed 14 m east"), WarSkillsUseAimedAt(Player.System, Grapple, Player.East(14.0f)));
	CataclysmTestWorld::RunClock(World, 0.5f);
	ACataclysmMinion* Mine = Grapple->DepartureTrapLeft.Get();
	if (!TestNotNull(TEXT("set-up: a mine was left"), Mine))
	{
		return false;
	}
	const auto Tag = [](const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	};
	TestFalse(TEXT("**THE MINE CARRIES NO Type.Melee**"), Mine->SkillTrapOwnRow.Tags.HasTag(Tag(TEXT("Type.Melee"))));
	TestTrue(TEXT("and keeps Type.Trap"), Mine->SkillTrapOwnRow.Tags.HasTagExact(Tag(TEXT("Type.Trap"))));
	TestTrue(TEXT("and the Crossbow's"), Mine->SkillTrapOwnRow.Tags.HasTagExact(Tag(TEXT("Item.Weapon.Crossbow"))));
	TestTrue(TEXT("control: Grapple itself keeps Type.Melee"), Grapple->SkillTags.HasTagExact(Tag(TEXT("Type.Melee"))));

	Player.System->NoteMitigatedDamage(50.0f);
	if (!TestEqual(TEXT("set-up: the store holds 50"), Player.System->StoredMitigatedDamageNow(), 50.0f, 0.01f))
	{
		return false;
	}
	ACataclysmEnemyCharacter* ByTheMine = WarSkillsMonsterAt(World, Start + FVector(0.0f, 100.0f, 0.0f), NAME_None);
	Mine->BeginSkillTrapArming(0.0f);
	if (!TestNotNull(TEXT("set-up: an enemy a metre from the mine"), ByTheMine)
		|| !TestTrue(TEXT("set-up: it sets the mine off"), Mine->StepSkillTrap())
		|| !TestTrue(FString::Printf(TEXT("set-up: and is hurt (%.1f)"), WarSkillsHealthLost(ByTheMine)),
					 WarSkillsHealthLost(ByTheMine) > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("**THE MINE'S BLAST LEAVES THE STORE WHOLE**"), Player.System->StoredMitigatedDamageNow(), 50.0f, 0.01f);

	ACataclysmMinion* Impaler = Player.PlaceImpaler(10.0f);
	ACataclysmEnemyCharacter* OnTheSpikes =
		Impaler ? WarSkillsMonsterAt(World, Impaler->GetActorLocation() + FVector(0.0f, 100.0f, 0.0f), NAME_None) : nullptr;
	if (!TestTrue(TEXT("set-up: an Impaler trap and an enemy a metre from it"), Impaler && OnTheSpikes))
	{
		return false;
	}
	TestTrue(TEXT("control: a trap the skill places keeps the skill's Type.Melee"),
			 Impaler->SkillTrapOwnRow.Tags.HasTagExact(Tag(TEXT("Type.Melee"))));
	Impaler->BeginSkillTrapArming(0.0f);
	TestTrue(TEXT("control: the enemy sets it off"), Impaler->StepSkillTrap());
	TestEqual(TEXT("control: and Impaler's own melee blow spends the store"), Player.System->StoredMitigatedDamageNow(),
			  0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * Runs the clock a tick at a time until every skill given is waiting out its `CastDelay`, at most `MostSeconds`, and
	 * returns the seconds that took, MEASURED: the swing's wind-up, since the delay begins only when the swing connects
	 * (the coordinating session's ruling, window ws3-w1: "the 1 s delay counts from when the swing connects, the way every
	 * delayed hit in the game waits on its swing"). -1 when the bound is reached first.
	 */
	float WarSkillsRunUntilTheDelayBegins(UWorld* World, const TArray<UCataclysmProjectileSkill*>& Skills,
										  float MostSeconds = 3.0f, float Step = 0.05f)
	{
		float Waited = 0.0f;
		const auto AllWaiting = [&Skills]()
		{
			for (const UCataclysmProjectileSkill* Skill : Skills)
			{
				if (!Skill || !Skill->IsWaitingOutItsCastDelay())
				{
					return false;
				}
			}
			return true;
		};
		while (!AllWaiting())
		{
			if (Waited >= MostSeconds)
			{
				return -1.0f;
			}
			CataclysmTestWorld::RunClock(World, Step, Step);
			Waited += Step;
		}
		return Waited;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsArtilleryBarrageTest,
	"Cataclysm.WarSkills.ArtilleryBarrageWaitsASecondThenRainsEighteenBoltsOnTheMarkedAreaEachLeavingAnArmedMine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Artillery Barrage's own cell, granted on the Ultimate key and used aimed 20 m east, with no enemy near: the point is
 * marked 14 m east. THE SECOND'S DELAY BEGINS WHEN THE SWING CONNECTS (ruled, window ws3-w1), so the swing's wind-up is
 * MEASURED first, by running the clock until the use is waiting out its delay, and logged; nothing is thrown before the
 * delay ends (at the wind-up plus 0.9 seconds no bolt and no mine). By the wind-up plus 4.2 seconds
 * all 18 bolts have landed and 18 mines stand, every one armed (armed at once: their steps have run four times a second
 * since), every one within the 6 m marked area, no two on the same spot, each holding the Barrage's row made a 3 m
 * blast, and the use is over. THE CONTROL: a second player's same cell without its three mine keys, aimed at an enemy 10
 * m off, strikes that enemy with its bolts and leaves no mine.
 */
bool FCataclysmWarSkillsArtilleryBarrageTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Other(World, FVector(0.0f, 80.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Player.IsUsable() && Other.IsUsable()))
	{
		return false;
	}
	FString NoMines(ArtilleryBarrageCell);
	NoMines.ReplaceInline(TEXT("; LeavesTrapWhereItLands=1; TrapBlastRadius=3; ArmingSeconds=0"), TEXT(""));
	UCataclysmProjectileSkill* Barrage = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ArtilleryBarrageCell,
		TEXT("Artillery Barrage"), ArtilleryBarrageTags);
	UCataclysmProjectileSkill* Volley = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Other.System, Other.Character, ECataclysmAbilitySlot::Ultimate, NoMines, TEXT("A Barrage Without Mines"),
		ArtilleryBarrageTags);
	ACataclysmEnemyCharacter* Target = WarSkillsStillMonsterAt(World, Other.East(10.0f));
	if (!TestTrue(TEXT("set-up: both barrages granted, and an enemy for the control"), Barrage && Volley && Target)
		|| !TestFalse(TEXT("set-up: the control's cell leaves no trap"), Volley->Params.LeavesATrap()))
	{
		return false;
	}

	TestTrue(TEXT("the Barrage is used aimed 20 m east"), WarSkillsUseAimedAt(Player.System, Barrage, Player.East(20.0f)));
	TestTrue(TEXT("the control is used aimed at its enemy"),
			 WarSkillsUseAimedAt(Other.System, Volley, Target->GetActorLocation()));
	TestEqual(TEXT("the point is marked 14 m east, the aim clamped to the range"),
			  static_cast<float>(FVector::Dist2D(Barrage->MarkedPoint, Player.East(14.0f))), 0.0f, 1.0f);
	const float WindUp = WarSkillsRunUntilTheDelayBegins(World, {Barrage, Volley});
	AddInfo(FString::Printf(TEXT("Artillery Barrage: the swing's wind-up, measured, before the delay began: %.2f s"),
							WindUp));
	if (!TestTrue(TEXT("the swing connected and both uses began waiting out their second within 3 s"), WindUp >= 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("and no bolt is thrown while the swing winds up"), Barrage->ThrowsMade, 0);

	CataclysmTestWorld::RunClock(World, 0.9f);
	TestEqual(TEXT("at the wind-up plus 0.9 seconds no bolt has been thrown"), Barrage->ThrowsMade, 0);
	TestEqual(TEXT("and no mine stands"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 0);
	TestEqual(TEXT("and the control's enemy is untouched"), WarSkillsHealthLost(Target), 0.0f, 0.01f);

	CataclysmTestWorld::RunClock(World, 3.3f);
	TestEqual(TEXT("by the wind-up plus 4.2 seconds all 18 bolts have landed"), Barrage->ThrowsMade, 18);
	TestEqual(TEXT("each leaving a mine"), Barrage->TrapsLeftThisUse, 18);
	const TArray<ACataclysmMinion*> Mines = ACataclysmMinion::SkillTrapsOf(Player.Character);
	TestEqual(TEXT("and 18 mines stand"), Mines.Num(), 18);
	int32 Armed = 0;
	int32 InTheArea = 0;
	int32 BlastsOfThree = 0;
	for (const ACataclysmMinion* Mine : Mines)
	{
		Armed += Mine->bSkillTrapArmed ? 1 : 0;
		InTheArea += FVector::Dist2D(Mine->GetActorLocation(), Barrage->MarkedPoint) <= 600.0f + 1.0f ? 1 : 0;
		BlastsOfThree += Mine->bSkillTrapCastsItsOwnRow && Mine->SkillTrapOwnRow.Shape == ECataclysmSkillShape::Strike
				&& FMath::IsNearlyEqual(Mine->SkillTrapOwnRow.Params.RadiusCm, 300.0f)
				&& !Mine->SkillTrapOwnRow.Params.bPlacesTrap
			? 1
			: 0;
	}
	TestEqual(TEXT("every one armed"), Armed, Mines.Num());
	TestEqual(TEXT("every one within the 6 m marked area"), InTheArea, Mines.Num());
	TestEqual(TEXT("every one the Barrage's row made a 3 m blast"), BlastsOfThree, Mines.Num());
	TestTrue(FString::Printf(TEXT("no two on the same spot (closest %.0f cm)"), WarSkillsClosestTwo(Mines)),
			 WarSkillsClosestTwo(Mines) > 50.0f);
	TestFalse(TEXT("and the use is over"), Barrage->IsActive());

	TestEqual(TEXT("control: the barrage without mines threw its 18 too"), Volley->ThrowsMade, 18);
	TestTrue(FString::Printf(TEXT("control: its bolts struck the enemy on its marked point (%.1f lost)"),
							 WarSkillsHealthLost(Target)),
			 WarSkillsHealthLost(Target) > 0.0f);
	TestEqual(TEXT("control of the keys: and it left no mine"), ACataclysmMinion::SkillTrapsOf(Other.Character).Num(), 0);
	TestEqual(TEXT("control of the keys: nor counted one"), Volley->TrapsLeftThisUse, 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsArtilleryBarrageCostTest,
	"Cataclysm.WarSkills.ArtilleryBarrageLogsTheTrapsStandingAndWhatTheirStepsCost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE LOGGING TEST the coordinating session accepted (slice WS3): Artillery Barrage's own cell cast in a test world aimed
 * 14 m east with no enemy near; the swing's wind-up MEASURED (the clock run until the use waits out its delay, which
 * begins when the swing connects) and logged, and the clock then run 4.2 seconds. It ASSERTS ONLY WHAT THE BEHAVIOUR
 * MUST BE -- 18 traps
 * placed, 18 standing, every one armed -- and LOGS, with no threshold, two timings by `FPlatformTime::Seconds`, with one
 * enemy standing 40 m off so each step searches and finds nothing in reach:
 * (1) 240 rounds of `ACataclysmMinion::StepSkillTrap` called directly on each standing trap, the trap's own step and
 *     nothing else: 240 rounds is 60 seconds of play at the 0.25 s device step;
 * (2) `CataclysmTestWorld::RunClock` over 10 seconds of world time, 200 timer ticks of 0.05 s: every timer of the world,
 *     the 0.25 s step of every character (both players and the enemy as well as the 18 mines, 40 steps each) among them.
 * The count standing after (2) is logged too: the mines live 20 seconds, so all 18 should still stand at 14.2.
 */
bool FCataclysmWarSkillsArtilleryBarrageCostTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmProjectileSkill* Barrage = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, ArtilleryBarrageCell,
		TEXT("Artillery Barrage"), ArtilleryBarrageTags);
	if (!TestNotNull(TEXT("set-up: the Barrage granted"), Barrage))
	{
		return false;
	}
	TestTrue(TEXT("the Barrage is used"), WarSkillsUseAimedAt(Player.System, Barrage, Player.East(14.0f)));
	const float WindUp = WarSkillsRunUntilTheDelayBegins(World, {Barrage});
	AddInfo(FString::Printf(TEXT("Artillery Barrage: the swing's wind-up, measured, before the delay began: %.2f s"),
							WindUp));
	if (!TestTrue(TEXT("the swing connected and the use began waiting out its second within 3 s"), WindUp >= 0.0f))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 4.2f);

	TestEqual(TEXT("18 traps were placed"), Barrage->TrapsLeftThisUse, 18);
	TArray<ACataclysmMinion*> Traps = ACataclysmMinion::SkillTrapsOf(Player.Character);
	TestEqual(TEXT("18 stand after the 3 seconds"), Traps.Num(), 18);
	int32 Armed = 0;
	for (const ACataclysmMinion* Trap : Traps)
	{
		Armed += Trap->bSkillTrapArmed ? 1 : 0;
	}
	TestEqual(TEXT("every one armed at once"), Armed, Traps.Num());
	AddInfo(FString::Printf(TEXT("Artillery Barrage: %d traps placed, %d standing after the 3 s, %d of them armed."),
							Barrage->TrapsLeftThisUse, Traps.Num(), Armed));

	ACataclysmEnemyCharacter* FarOff = WarSkillsStillMonsterAt(World, Player.East(54.0f));
	TestNotNull(TEXT("set-up: an enemy 40 m beyond the marked point, for the steps to search past"), FarOff);

	// (1) THE TRAPS' OWN STEPS, CALLED DIRECTLY.
	static constexpr int32 Rounds = 240;
	int32 WentOff = 0;
	const double StepsBegan = FPlatformTime::Seconds();
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		for (ACataclysmMinion* Trap : Traps)
		{
			WentOff += Trap->StepSkillTrap() ? 1 : 0;
		}
	}
	const double StepSeconds = FPlatformTime::Seconds() - StepsBegan;
	AddInfo(FString::Printf(TEXT("Artillery Barrage: %d rounds of StepSkillTrap on %d traps (%d calls, 60 s of play at "
								 "the 0.25 s device step) took %.3f ms in all, %.4f ms a round, %.5f ms a call; %d went "
								 "off."),
							Rounds, Traps.Num(), Rounds * Traps.Num(), StepSeconds * 1000.0,
							StepSeconds * 1000.0 / Rounds,
							Traps.Num() > 0 ? StepSeconds * 1000.0 / (Rounds * Traps.Num()) : 0.0, WentOff));

	// (2) TEN SECONDS OF THE WORLD'S TIMERS.
	const double ClockBegan = FPlatformTime::Seconds();
	CataclysmTestWorld::RunClock(World, 10.0f);
	const double ClockSeconds = FPlatformTime::Seconds() - ClockBegan;
	AddInfo(FString::Printf(TEXT("Artillery Barrage: RunClock over 10 s of world time (200 timer ticks of 0.05 s, the "
								 "0.25 s step of every character among them) took %.3f ms with %d traps standing at "
								 "the start; %d stand at the end."),
							ClockSeconds * 1000.0, Traps.Num(), ACataclysmMinion::SkillTrapsOf(Player.Character).Num()));
	return true;
}

// ---------------------------------------------------------------------------
// Slice WS4a (issue #2972, the WS4 plan accepted by the coordinating session 2026-11-29): Fortify, Combat Stance, Iron
// Skin, Executioner's Arc, Armor Piercing Bolt and Flaying Lash, with the plan's pieces P1, P2, P3, P4, P10 and P11.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * THE SIX CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_2H_Crossbow_Support`, `War_Sword_Support`,
	 * `War_Fist_Support`, `War_Greatsword_Heavy`, `War_Crossbow_Heavy` and `War_Whip_Heavy`.
	 * `tools/tests/test_war_skills_ws4a.py` compares each with the generated table's, because these tests read the cell
	 * and not the DataTable asset, which only the editor regenerates.
	 */
	const TCHAR* const FortifyCell =
		TEXT("Duration=10; Grants=armor:increased:25,damage:increased:20:scope=Element.War,attack_speed:increased:50,"
			 "cannot_walk:flat:1");
	const TCHAR* const CombatStanceCell =
		TEXT("Duration=8; Grants=block_chance:flat:20,damage_taken:more:-10,damage:increased:1:per=block_chance");
	const TCHAR* const IronSkinCell =
		TEXT("Duration=10; Grants=armor:increased:30,debuff_duration_taken:increased:-60:scope=State.Staggered; "
			 "StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=3");
	const TCHAR* const ExecutionersArcCell =
		TEXT("Radius=4; Angle=180; KillsBelowPercent=5; Stagger=1.5; StaggerAbovePercent=90");
	const TCHAR* const ArmorPiercingBoltCell = TEXT("Range=14; Radius=0.5; Speed=3000; ArmourIgnored=40");
	const TCHAR* const FlayingLashCell =
		TEXT("Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed; AilmentMagnitude=2; Effect=Weaken; EffectDuration=2");

	/** The sum of the `SkillBuff` figures of `Bucket` on `Stat`'s line of `Wearer`. Nought when the line has none. */
	float WarSkillsBuffFigureOnLine(const FWarSkillsWearer& Wearer, const TCHAR* Stat, ECataclysmStatBucket Bucket)
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Line = Wearer.System->GetStatInputs(FName(Stat)))
		{
			for (const FCataclysmStatModifier& Modifier : Line->Modifiers)
			{
				if (Modifier.Source == ECataclysmModifierSource::SkillBuff && Modifier.Bucket == Bucket)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	}

	/** The longest time left on any effect `System` carries that grants the Staggered tag, or nought. */
	float WarSkillsStaggerSecondsLeft(const UAbilitySystemComponent* System)
	{
		float Longest = 0.0f;
		if (System)
		{
			for (const float Seconds : System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
					 FGameplayTagContainer(UCataclysmSkillEffects::StaggeredTag()))))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
		}
		return Longest;
	}

	/** Put `Creature`'s health at `Percent` of its maximum, read back rather than assumed (`SetHealth` scales it). */
	void WarSkillsSetHealthShare(ACataclysmEnemyCharacter* Creature, float Percent)
	{
		if (UAbilitySystemComponent* System = Creature ? Creature->GetAbilitySystemComponent() : nullptr)
		{
			const float Maximum = System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Maximum * Percent / 100.0f);
		}
	}

	/** `Creature`'s health as a percent of its maximum, or -1. */
	float WarSkillsHealthShare(const ACataclysmEnemyCharacter* Creature)
	{
		const UAbilitySystemComponent* System = Creature ? Creature->GetAbilitySystemComponent() : nullptr;
		const float Maximum =
			System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
		return Maximum > 0.0f
			? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) / Maximum * 100.0f
			: -1.0f;
	}

	/** The running bleed's damage a second on `Carrier`, or nought. */
	float WarSkillsBleedPerSecond(AActor* Carrier)
	{
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamedInASkillRow(TEXT("Bleed"));
		const FGameplayTag Tag =
			Bleed ? FGameplayTag::RequestGameplayTag(FName(Bleed->TagName), /*ErrorIfNotFound=*/false) : FGameplayTag();
		UCataclysmSkillEffects::FRunningAilment Running;
		return Tag.IsValid() && UCataclysmSkillEffects::RunningAilmentOn(Carrier, Tag, Running) ? Running.DamagePerSecond
																							  : 0.0f;
	}

	/** The longest time left on any effect `System` carries that grants `Tag`, or nought. */
	float WarSkillsSecondsLeftOnTag(const UAbilitySystemComponent* System, const FGameplayTag& Tag)
	{
		float Longest = 0.0f;
		if (System && Tag.IsValid())
		{
			const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
			for (const float Seconds : System->GetActiveEffectsTimeRemaining(Query))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
		}
		return Longest;
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWS4aKeysParseTest,
	"Cataclysm.WarSkills.TheWS4aKeysAndAGrantsFourthPartAreReadAndABadValueIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The six cells read with no error and say what their sentences say: Fortify's War-scoped damage and `cannot_walk`,
 * Combat Stance's damage per point of block chance, Iron Skin's stagger duration scoped to `State.Staggered` and its
 * stagger bonus, Executioner's Arc's execute and gate, Armor Piercing Bolt's 40% armour ignored. A `when=` part reads
 * its condition, with and without a value. Refused, each with its reason and the cell marked unreadable: every bad
 * fourth part and every bad value of the five new keys. THE CONTROLS: a three-part entry carries no scale, condition
 * or tag, and a cell stating none of the keys reads nought for each.
 */
bool FCataclysmWarSkillsWS4aKeysParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const auto Reads = [this](const TCHAR* Cell) -> FCataclysmSkillShapeParams
	{
		FString Error;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' reads with no error (it said '%s')"), Cell, *Error),
				 Read.bValid && Error.IsEmpty());
		return Read;
	};
	const FGameplayTag War = FGameplayTag::RequestGameplayTag(FName(TEXT("Element.War")), /*ErrorIfNotFound=*/false);

	const FCataclysmSkillShapeParams Fortify = Reads(FortifyCell);
	if (TestEqual(TEXT("Fortify grants four things"), Fortify.Grants.Num(), 4))
	{
		TestTrue(TEXT("its damage grant is scoped to Element.War"), Fortify.Grants[1].Scope == War);
		TestTrue(TEXT("set-up: Element.War is a registered tag"), War.IsValid());
		TestEqual(TEXT("its fourth grant is cannot_walk"), Fortify.Grants[3].Stat, FName(TEXT("cannot_walk")));
		TestTrue(TEXT("control: its armour grant has no scope"), !Fortify.Grants[0].Scope.IsValid());
		TestTrue(TEXT("control: and no scale"), Fortify.Grants[0].Scale == ECataclysmStatScale::Fixed);
		TestTrue(TEXT("control: and no condition"), Fortify.Grants[0].Condition == ECataclysmStatCondition::Always);
	}
	const FCataclysmSkillShapeParams Stance = Reads(CombatStanceCell);
	if (TestEqual(TEXT("Combat Stance grants three things"), Stance.Grants.Num(), 3))
	{
		TestTrue(TEXT("its damage grant scales per point of block chance"),
				 Stance.Grants[2].Scale == ECataclysmStatScale::PerPercentOfBlockChance);
		TestEqual(TEXT("a step of 1"), Stance.Grants[2].ScaleStep, 1.0f);
		TestEqual(TEXT("worth 1 a step"), Stance.Grants[2].Value, 1.0f);
	}
	const FCataclysmSkillShapeParams Iron = Reads(IronSkinCell);
	if (TestEqual(TEXT("Iron Skin grants two things"), Iron.Grants.Num(), 2))
	{
		TestEqual(TEXT("the second is debuff_duration_taken"), Iron.Grants[1].Stat, FName(TEXT("debuff_duration_taken")));
		TestEqual(TEXT("at -60"), Iron.Grants[1].Value, -60.0f);
		TestTrue(TEXT("scoped to State.Staggered"),
				 Iron.Grants[1].Scope.IsValid() && Iron.Grants[1].Scope == UCataclysmSkillEffects::StaggeredTag());
	}
	TestEqual(TEXT("Iron Skin's stagger becomes 10% damage"), Iron.StaggerBecomesDamagePercent, 10.0f);
	TestEqual(TEXT("for 3 seconds"), Iron.StaggerBecomesDamageSeconds, 3.0f);
	const FCataclysmSkillShapeParams Arc = Reads(ExecutionersArcCell);
	TestEqual(TEXT("Executioner's Arc kills below 5%"), Arc.KillsBelowPercent, 5.0f);
	TestEqual(TEXT("and staggers above 90%"), Arc.StaggerAbovePercent, 90.0f);
	TestEqual(TEXT("for 1.5 seconds"), Arc.StaggerSeconds, 1.5f);
	TestEqual(TEXT("Armor Piercing Bolt ignores 40% of armour"), Reads(ArmorPiercingBoltCell).ArmourIgnoredPercent, 40.0f);
	TestEqual(TEXT("Flaying Lash's bleed is at double"), Reads(FlayingLashCell).AilmentMagnitude, 2.0f);

	const FCataclysmSkillShapeParams Melee = Reads(TEXT("Duration=8; Grants=damage_taken:more:-25:when=hit_is_melee_attack"));
	TestTrue(TEXT("when= reads its condition"),
			 Melee.Grants.Num() == 1 && Melee.Grants[0].Condition == ECataclysmStatCondition::HitIsMeleeAttack);
	const FCataclysmSkillShapeParams Low = Reads(TEXT("Duration=8; Grants=damage:increased:5:when=health_below/50"));
	TestTrue(TEXT("and a value after the slash"), Low.Grants.Num() == 1
		&& Low.Grants[0].Condition == ECataclysmStatCondition::HealthBelowPercent && Low.Grants[0].ConditionValue == 50.0f);

	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Stagger=1"));
	TestEqual(TEXT("control: no ArmourIgnored is nought"), Plain.ArmourIgnoredPercent, 0.0f);
	TestEqual(TEXT("control: no KillsBelowPercent is nought"), Plain.KillsBelowPercent, 0.0f);
	TestEqual(TEXT("control: no StaggerAbovePercent is nought"), Plain.StaggerAbovePercent, 0.0f);
	TestEqual(TEXT("control: no StaggerBecomesDamage is nought"), Plain.StaggerBecomesDamagePercent, 0.0f);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:per=no_such_scale"), TEXT("names no scale"));
	Refuses(TEXT("Duration=8; Grants=armor:increased:1:per=block_chance"), TEXT("per= scales damage alone"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:per=own_stacks"), TEXT("the stat pipeline refuses it"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:when=no_such_condition"), TEXT("names no condition"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:when=health_below/lots"), TEXT("is not a number"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:when=health_below/150"), TEXT("the stat pipeline refuses it"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:scope=No.Such.Tag.Anywhere"), TEXT("is not a registered tag"));
	Refuses(TEXT("Duration=8; Grants=armor:increased:1:scope=Element.War"),
			TEXT("scope= narrows damage and debuff_duration_taken alone"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:sideways=1"), TEXT("its fourth part is not"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:6"), TEXT("its fourth part is not"));
	Refuses(TEXT("Duration=8; Grants=damage:increased:1:per=block_chance:x"), TEXT("is not stat:kind:value"));
	Refuses(TEXT("Radius=3; ArmourIgnored=0"), TEXT("ArmourIgnored=0 must be above nought and at most 100"));
	Refuses(TEXT("Radius=3; ArmourIgnored=150"), TEXT("ArmourIgnored=150 must be above nought and at most 100"));
	Refuses(TEXT("Radius=3; KillsBelowPercent=0"), TEXT("KillsBelowPercent=0 must be above nought and below 100"));
	Refuses(TEXT("Radius=3; KillsBelowPercent=100"), TEXT("KillsBelowPercent=100 must be above nought and below 100"));
	Refuses(TEXT("Radius=3; Stagger=1; StaggerAbovePercent=0"), TEXT("StaggerAbovePercent=0 must be above nought"));
	Refuses(TEXT("Radius=3; Stagger=1; StaggerAbovePercent=100"), TEXT("StaggerAbovePercent=100 must be above nought"));
	Refuses(TEXT("Radius=3; StaggerAbovePercent=90"), TEXT("StaggerAbovePercent needs a Stagger above nought"));
	Refuses(TEXT("Duration=8; StaggerBecomesDamage=0; StaggerBecomesDamageSeconds=3"),
			TEXT("StaggerBecomesDamage=0 must be above nought"));
	Refuses(TEXT("Duration=8; StaggerBecomesDamage=10; StaggerBecomesDamageSeconds=-1"),
			TEXT("StaggerBecomesDamageSeconds=-1 must be above nought"));
	Refuses(TEXT("Duration=8; StaggerBecomesDamage=10"), TEXT("are stated together"));
	Refuses(TEXT("Duration=8; StaggerBecomesDamageSeconds=3"), TEXT("are stated together"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsFortifyTest,
	"Cataclysm.WarSkills.FortifyRootsRaisesArmourAndAttackSpeedAndRaisesOnlyWarDamageWhileItRuns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fortify's own cell, cast by a character wearing an Axe. THE CONTROL IS READ BEFORE THE CAST: the character may walk
 * (`UCataclysmSkillEffects::CannotWalkByARow` false), its attack speed, its armour line with no skill buff's increase,
 * and a hundred damage priced by `UCataclysmSkillEffects::ModifiedDamage` for a War skill and for a skill with no
 * element. While Fortify runs: it may not walk, attack speed is 1.5 times the control, the armour line carries 25
 * increased, and a hundred damage is 120 for the War skill and STILL 100 for the other (the grant is scoped to
 * Element.War). Cancelled, all of it is the control again.
 *
 * WHAT THIS CANNOT REACH: `ACataclysmPlayerController::PawnCannotWalk`, which refuses the step and asks
 * `CannotWalkByARow`, has no automation coverage. That the braced character's click does not move it is judged by
 * pressing a key.
 */
bool FCataclysmWarSkillsFortifyTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Braced(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Braced.IsUsable()))
	{
		return false;
	}
	const FGameplayTagContainer WarSkill = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.War, Slot.Heavy"));
	const FGameplayTagContainer OtherSkill = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Slot.Heavy"));
	const auto Hundred = [&Braced](const FGameplayTagContainer& Tags)
	{
		return UCataclysmSkillEffects::ModifiedDamage(Braced.System, 100.0f, Tags);
	};
	const float BareSpeed = Braced.AttackSpeed();
	TestFalse(TEXT("control: before the cast it may walk"), UCataclysmSkillEffects::CannotWalkByARow(Braced.Actor));
	TestEqual(TEXT("control: no skill buff's armour increase"),
			  WarSkillsBuffFigureOnLine(Braced, TEXT("armor"), ECataclysmStatBucket::Increased), 0.0f);
	TestEqual(TEXT("control: a War skill's hundred is 100"), Hundred(WarSkill), 100.0f, 0.001f);
	if (!TestTrue(TEXT("set-up: the Axe gives a swing rate to raise"), BareSpeed > 0.0f))
	{
		return false;
	}

	UCataclysmSelfBuffSkill* Fortify = Braced.GrantBuff(FortifyCell, TEXT("Fortify"));
	if (!TestTrue(TEXT("Fortify is cast"), Braced.Use(Fortify)))
	{
		return false;
	}
	TestTrue(TEXT("while it runs it may not walk"), UCataclysmSkillEffects::CannotWalkByARow(Braced.Actor));
	TestEqual(TEXT("its attack speed is 50% increased"), Braced.AttackSpeed(), BareSpeed * 1.5f, 0.001f);
	TestEqual(TEXT("its armour line carries 25 increased"),
			  WarSkillsBuffFigureOnLine(Braced, TEXT("armor"), ECataclysmStatBucket::Increased), 25.0f, 0.001f);
	TestEqual(TEXT("a War skill's hundred is 120"), Hundred(WarSkill), 120.0f, 0.001f);
	TestEqual(TEXT("and a skill of another element's is still 100: the grant is scoped to War"), Hundred(OtherSkill),
			  100.0f, 0.001f);

	Braced.System->CancelAbilityHandle(Fortify->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Fortify->IsActive());
	TestFalse(TEXT("and it may walk again"), UCataclysmSkillEffects::CannotWalkByARow(Braced.Actor));
	TestEqual(TEXT("and its attack speed is the control again"), Braced.AttackSpeed(), BareSpeed, 0.001f);
	TestEqual(TEXT("and a War skill's hundred is 100 again"), Hundred(WarSkill), 100.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsCombatStanceTest,
	"Cataclysm.WarSkills.CombatStanceAddsBlockCutsDamageTakenAndDealsDamageThatFollowsTheBlockChance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Combat Stance's own cell, cast by a character wearing an Axe. THE CONTROL IS READ BEFORE THE CAST: the Block Chance
 * attribute, the Damage Taken attribute, and a hundred damage priced by `ModifiedDamage`, which is 100 whatever the block
 * chance. While the stance runs: block chance is 20 points higher, damage taken is 0.9 of the control, and a hundred is
 * 100 plus one for each whole point of the block chance, its own 20 included. READ AT EACH BLOW: with the attribute
 * set by hand to 35 a hundred is 135, and to 50 it is 150. Cancelled, the hundred is 100 again.
 */
bool FCataclysmWarSkillsCombatStanceTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Guard(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Guard.IsUsable()))
	{
		return false;
	}
	const FGameplayAttribute Block = UCataclysmCombatAttributeSet::GetBlockChanceAttribute();
	const FGameplayAttribute Taken = UCataclysmCombatAttributeSet::GetDamageTakenAttribute();
	const FGameplayTagContainer Sword = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Sword, Element.War"));
	const auto Hundred = [&Guard, &Sword]() { return UCataclysmSkillEffects::ModifiedDamage(Guard.System, 100.0f, Sword); };
	const float BareBlock = Guard.Read(Block);
	const float BareTaken = Guard.Read(Taken);
	TestEqual(TEXT("control: a hundred is 100 before the stance"), Hundred(), 100.0f, 0.001f);
	if (!TestTrue(TEXT("set-up: the damage-taken attribute has a figure to lower"), BareTaken > 0.0f))
	{
		return false;
	}

	UCataclysmSelfBuffSkill* Stance = Guard.GrantBuff(CombatStanceCell, TEXT("Combat Stance"));
	if (!TestTrue(TEXT("Combat Stance is cast"), Guard.Use(Stance)))
	{
		return false;
	}
	const float StanceBlock = Guard.Read(Block);
	TestEqual(TEXT("block chance is 20 points higher"), StanceBlock, BareBlock + 20.0f, 0.01f);
	TestEqual(TEXT("damage taken is 0.9 of the control"), Guard.Read(Taken), BareTaken * 0.9f, 0.01f);
	TestEqual(TEXT("a hundred is 100 plus a point for each whole point of block chance, the stance's 20 included"),
			  Hundred(), 100.0f + FMath::FloorToFloat(StanceBlock), 0.01f);

	Guard.System->SetNumericAttributeBase(Block, 35.0f);
	TestEqual(TEXT("read at each blow: at 35 block chance a hundred is 135"), Hundred(), 135.0f, 0.01f);
	Guard.System->SetNumericAttributeBase(Block, 50.0f);
	TestEqual(TEXT("and at 50 it is 150"), Hundred(), 150.0f, 0.01f);

	Guard.System->CancelAbilityHandle(Stance->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Stance->IsActive());
	Guard.System->SetNumericAttributeBase(Block, 50.0f);
	TestEqual(TEXT("and a hundred is 100 again, even at 50 block chance"), Hundred(), 100.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsIronSkinTest,
	"Cataclysm.WarSkills.IronSkinTurnsAStaggerIntoDamageOnlyWhileThatBonusIsNotRunningAndShortensTheRest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Iron Skin's own cell, as the coordinating session ruled on 2026-11-29. A fighter staggers two characters wearing an
 * Axe for 1 second. THE CONTROL IS THE ONE WITH NO BUFF: the stagger lands for 1 second and a hundred damage stays 100.
 *
 * The one under Iron Skin, whose armour line carries 30 increased: the FIRST stagger does not land (`ApplyStagger`
 * answers false), and becomes 10% increased damage, a hundred being 110. A SECOND stagger while that bonus runs lands,
 * for 0.4 of a second (60% shorter), and does not refresh or add to the bonus: still one conversion, still 110. By
 * 3.1 seconds the bonus has ended (a hundred is 100) and the shortened stagger with it; the buff still runs, and a
 * THIRD stagger is turned into the bonus again.
 */
bool FCataclysmWarSkillsIronSkinTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Plain(World);
	FWarSkillsWearer Hardened(World);
	FWarSkillsFighter Staggerer(World, FVector(0.0f, 30.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: two characters and one to stagger them"),
				  Plain.IsUsable() && Hardened.IsUsable() && Staggerer.IsUsable()))
	{
		return false;
	}

	TestTrue(TEXT("control: with no buff the stagger lands"),
			 UCataclysmSkillEffects::ApplyStagger(Staggerer.Actor, Plain.Actor, 1.0f));
	TestEqual(TEXT("control: for 1 second"), WarSkillsStaggerSecondsLeft(Plain.System), 1.0f, 0.02f);
	TestEqual(TEXT("control: and a hundred damage stays 100"), Plain.HundredDamage(), 100.0f, 0.001f);

	UCataclysmSelfBuffSkill* Iron = Hardened.GrantBuff(IronSkinCell, TEXT("Iron Skin"));
	if (!TestTrue(TEXT("Iron Skin is cast"), Hardened.Use(Iron)))
	{
		return false;
	}
	TestEqual(TEXT("its armour line carries 30 increased"),
			  WarSkillsBuffFigureOnLine(Hardened, TEXT("armor"), ECataclysmStatBucket::Increased), 30.0f, 0.001f);

	TestFalse(TEXT("the first stagger does not land"),
			  UCataclysmSkillEffects::ApplyStagger(Staggerer.Actor, Hardened.Actor, 1.0f));
	TestFalse(TEXT("it is not staggered"), UCataclysmSkillEffects::IsStaggered(Hardened.Actor));
	TestEqual(TEXT("one stagger was turned into damage"), Iron->StaggersTurnedIntoDamage, 1);
	TestTrue(TEXT("the bonus runs"), Iron->IsStaggerBonusRunning());
	TestEqual(TEXT("and a hundred damage is 110"), Hardened.HundredDamage(), 110.0f, 0.001f);

	TestTrue(TEXT("a second stagger while the bonus runs lands"),
			 UCataclysmSkillEffects::ApplyStagger(Staggerer.Actor, Hardened.Actor, 1.0f));
	TestTrue(TEXT("it is staggered"), UCataclysmSkillEffects::IsStaggered(Hardened.Actor));
	TestEqual(TEXT("for 0.4 of a second, 60% shorter"), WarSkillsStaggerSecondsLeft(Hardened.System), 0.4f, 0.02f);
	TestEqual(TEXT("and it was not turned into damage: still one"), Iron->StaggersTurnedIntoDamage, 1);
	TestEqual(TEXT("nor added to the bonus: a hundred is still 110"), Hardened.HundredDamage(), 110.0f, 0.001f);

	// A TENTH OF A SECOND PAST THE BONUS'S 3, because `RunClock` rounds each span up to whole 0.05 s steps.
	CataclysmTestWorld::RunClock(World, 3.1f);
	TestFalse(TEXT("by 3.1 seconds the bonus has ended"), Iron->IsStaggerBonusRunning());
	TestEqual(TEXT("and a hundred is 100 again"), Hardened.HundredDamage(), 100.0f, 0.001f);
	TestFalse(TEXT("and the shortened stagger is over"), UCataclysmSkillEffects::IsStaggered(Hardened.Actor));
	TestTrue(TEXT("the buff still runs"), Iron->IsActive());
	TestFalse(TEXT("so a third stagger is turned into the bonus again"),
			  UCataclysmSkillEffects::ApplyStagger(Staggerer.Actor, Hardened.Actor, 1.0f));
	TestEqual(TEXT("two conversions now"), Iron->StaggersTurnedIntoDamage, 2);
	TestEqual(TEXT("and a hundred is 110 again"), Hardened.HundredDamage(), 110.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsExecutionersArcTest,
	"Cataclysm.WarSkills.ExecutionersArcKillsWhatItLeavesBelowFivePercentSparesABossAndStaggersOnlyAboveNinety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two fighters swing the Heavy slot's strike at five creatures each, 2 m ahead and spread across the 180 degree cone,
 * their health set by hand before the swing: 4%, 10%, a boss (rarity step 4) at 4%, 100% and 80%. One swings Executioner's
 * Arc's own cell; THE CONTROL SWINGS `Radius=4; Angle=180; Stagger=1.5`, the same cell less the execute and the gate.
 *
 * Executioner's Arc: the 4% creature is killed (the blow leaves it below 5%); the 10% one lives; the boss at 4% lives
 * (reading 9, "Bosses are exempt"); the full creature is staggered and the 80% one is not. The control: its 4% creature
 * lives, and its 80% creature IS staggered -- the key and the gate are what made the difference.
 */
bool FCataclysmWarSkillsExecutionersArcTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Executioner(World, FVector::ZeroVector);
	FWarSkillsFighter Plain(World, FVector(0.0f, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: two fighters"), Executioner.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	Executioner.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);

	// FIVE ACROSS THE SWING, 1.5 m APART, 2 m AHEAD: the outer two are 56 degrees off the facing and 3.6 m away, inside the
	// 90 degrees either side and the 4 m the cell states.
	struct FFive
	{
		ACataclysmEnemyCharacter* Low = nullptr;
		ACataclysmEnemyCharacter* Tenth = nullptr;
		ACataclysmEnemyCharacter* Boss = nullptr;
		ACataclysmEnemyCharacter* Full = nullptr;
		ACataclysmEnemyCharacter* Eighty = nullptr;
		bool IsUsable() const { return Low && Tenth && Boss && Full && Eighty; }
	};
	const auto Make = [World](float Y)
	{
		FFive Five;
		const auto At = [World, Y](float Across)
		{
			return WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, Y + Across, 0.0f), NAME_None);
		};
		Five.Low = At(-300.0f);
		Five.Tenth = At(-150.0f);
		Five.Boss = At(0.0f);
		Five.Full = At(150.0f);
		Five.Eighty = At(300.0f);
		if (Five.Boss)
		{
			Five.Boss->SetRarityStep(4);
		}
		WarSkillsSetHealthShare(Five.Low, 4.0f);
		WarSkillsSetHealthShare(Five.Tenth, 10.0f);
		WarSkillsSetHealthShare(Five.Boss, 4.0f);
		WarSkillsSetHealthShare(Five.Full, 100.0f);
		WarSkillsSetHealthShare(Five.Eighty, 80.0f);
		return Five;
	};
	const FFive Arcs = Make(0.0f);
	const FFive Plains = Make(ControlY);
	if (!TestTrue(TEXT("set-up: ten creatures"), Arcs.IsUsable() && Plains.IsUsable())
		|| !TestTrue(TEXT("set-up: the rarity step 4 creature is a boss"), Arcs.Boss->IsBoss() && Plains.Boss->IsBoss())
		|| !TestEqual(TEXT("set-up: the low creature is at 4%"), WarSkillsHealthShare(Arcs.Low), 4.0f, 0.01f)
		|| !TestEqual(TEXT("set-up: the boss is at 4%"), WarSkillsHealthShare(Arcs.Boss), 4.0f, 0.01f))
	{
		return false;
	}

	UCataclysmStrikeSkill* Arc =
		Executioner.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, ExecutionersArcCell, TEXT("Executioner's Arc"));
	UCataclysmStrikeSkill* PlainArc = Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=4; Angle=180; Stagger=1.5"), TEXT("A Plain Wide Arc"));
	if (!TestTrue(TEXT("set-up: both strikes are granted"), Arc && PlainArc))
	{
		return false;
	}
	TestTrue(TEXT("Executioner's Arc is swung"), Executioner.Use(Arc));
	TestTrue(TEXT("the control is swung"), Plain.Use(PlainArc));

	TestTrue(FString::Printf(TEXT("set-up: the swing hurt the 10%% creature (now %.3f%%)"), WarSkillsHealthShare(Arcs.Tenth)),
			 WarSkillsHealthShare(Arcs.Tenth) < 10.0f);
	TestTrue(TEXT("the creature the blow left below 5% is killed"), UCataclysmSkillEffects::IsDead(Arcs.Low));
	TestFalse(TEXT("the one at 10% lives"), UCataclysmSkillEffects::IsDead(Arcs.Tenth));
	TestFalse(TEXT("the boss at 4% lives: bosses are exempt"), UCataclysmSkillEffects::IsDead(Arcs.Boss));
	TestTrue(TEXT("the boss was struck all the same"), WarSkillsHealthShare(Arcs.Boss) < 4.0f);
	TestTrue(TEXT("the full creature is staggered"), UCataclysmSkillEffects::IsStaggered(Arcs.Full));
	TestFalse(TEXT("the one at 80% is not"), UCataclysmSkillEffects::IsStaggered(Arcs.Eighty));

	TestFalse(TEXT("control: the plain arc's 4% creature lives"), UCataclysmSkillEffects::IsDead(Plains.Low));
	TestTrue(TEXT("control: the plain arc staggers its 80% creature"), UCataclysmSkillEffects::IsStaggered(Plains.Eighty));
	TestTrue(TEXT("control: and its full one"), UCataclysmSkillEffects::IsStaggered(Plains.Full));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsIronSkinScopeTest,
	"Cataclysm.WarSkills.IronSkinShortensOnlyStaggersAndNotOtherDebuffs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Iron Skin's `debuff_duration_taken:increased:-60:scope=State.Staggered`, read through the route every timed debuff
 * takes: `UCataclysmSkillEffects::ApplyTagForDuration`, which asks `UCataclysmDebuffs::DurationOn` with the tag being
 * laid (and which `ApplyStagger` ends in, past its gates and Iron Skin's conversion). Each check is its own world.
 *
 * THE CONTROL IS A CHARACTER WEARING AN AXE WITH NO BUFF: a fighter lays Cripple for 2 seconds and it runs 2 seconds,
 * and the Staggered tag for 2 seconds and it runs 2 seconds. UNDER IRON SKIN, the same fighter's Cripple for 2 seconds
 * STILL runs 2 seconds -- the cut is scoped to staggers -- and the Staggered tag for 2 seconds runs 0.8 of a second (60%
 * shorter), which is what shows this check can see a cut at all.
 */
bool FCataclysmWarSkillsIronSkinScopeTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	const FGameplayTag Staggered = UCataclysmSkillEffects::StaggeredTag();
	if (!TestTrue(TEXT("set-up: Cripple has a status tag"), Cripple.IsValid())
		|| !TestTrue(TEXT("set-up: and so does a stagger"), Staggered.IsValid()))
	{
		return false;
	}

	// ONE CHECK, IN ITS OWN WORLD: a character wearing an Axe, under Iron Skin when `bIronSkin`, laid with `Tag` for 2
	// seconds by a fighter. Answers the seconds the tag has left, or -1 when the rig or the cast failed.
	const auto SecondsLaid = [this, &Cripple](bool bIronSkin, const FGameplayTag& Tag) -> float
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWarSkillsWearer Laid(World);
		FWarSkillsFighter Layer(World, FVector(0.0f, 30.0f * WarSkillsMetre, 0.0f));
		if (!TestTrue(TEXT("set-up: a character and a fighter to lay a debuff on it"), Laid.IsUsable() && Layer.IsUsable()))
		{
			return -1.0f;
		}
		if (bIronSkin)
		{
			UCataclysmSelfBuffSkill* Iron = Laid.GrantBuff(IronSkinCell, TEXT("Iron Skin"));
			if (!TestTrue(TEXT("Iron Skin is cast"), Laid.Use(Iron)))
			{
				return -1.0f;
			}
		}
		TestTrue(FString::Printf(TEXT("%s is laid%s"), Tag == Cripple ? TEXT("Cripple") : TEXT("the stagger"),
								 bIronSkin ? TEXT(" under Iron Skin") : TEXT(" with no buff")),
				 UCataclysmSkillEffects::ApplyTagForDuration(Layer.Actor, Laid.Actor, Tag, 2.0f));
		return WarSkillsSecondsLeftOnTag(Laid.System, Tag);
	};

	TestEqual(TEXT("control: with no buff, Cripple runs its 2 seconds"), SecondsLaid(false, Cripple), 2.0f, 0.02f);
	TestEqual(TEXT("control: and a stagger its 2 seconds"), SecondsLaid(false, Staggered), 2.0f, 0.02f);
	TestEqual(TEXT("under Iron Skin, Cripple STILL runs 2 seconds: the cut is scoped to staggers"),
			  SecondsLaid(true, Cripple), 2.0f, 0.02f);
	TestEqual(TEXT("and a stagger runs 0.8 of a second, 60% shorter"), SecondsLaid(true, Staggered), 0.8f, 0.02f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsExecutionersArcGateTest,
	"Cataclysm.WarSkills.ExecutionersArcGatesItsStaggerOnTheHealthBeforeTheBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Executioner's Arc's `StaggerAbovePercent=90` asks the target's share of its health BEFORE the blow. Each check is its
 * own world: a fighter first swings the plain `Radius=4; Angle=180; Stagger=1.5` at a creature with 100000 health to
 * measure one blow, then a creature 2 m ahead of a second fighter is given five blows' worth of health -- so one blow is
 * about a fifth of it -- and set by hand to a share before that fighter swings Executioner's Arc's own cell.
 *
 * At 95% before the blow, the blow takes it below 90% (asserted as a set-up, or the check could not tell the two
 * readings apart) and it IS staggered: the gate read 95, not what the blow left. THE CONTROL: at 85% before the blow it
 * is struck and NOT staggered.
 */
bool FCataclysmWarSkillsExecutionersArcGateTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	struct FWarSkillsGateOutcome
	{
		bool bSwung = false;
		float Before = -1.0f;
		float After = -1.0f;
		bool bAlive = false;
		bool bStaggered = false;
	};

	// ONE CHECK, IN ITS OWN WORLD, at `SharePercent` before the blow.
	const auto SwingAt = [this](float SharePercent) -> FWarSkillsGateOutcome
	{
		FWarSkillsGateOutcome Outcome;
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return Outcome;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const float GaugeY = 40.0f * WarSkillsMetre;
		FWarSkillsFighter Gauger(World, FVector(0.0f, GaugeY, 0.0f));
		FWarSkillsFighter Executioner(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Gauged = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, GaugeY, 0.0f), NAME_None);
		ACataclysmEnemyCharacter* Struck = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, 0.0f, 0.0f), NAME_None);
		if (!TestTrue(TEXT("set-up: two fighters and two creatures"),
					  Gauger.IsUsable() && Executioner.IsUsable() && Gauged && Struck))
		{
			return Outcome;
		}
		Gauger.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
		Executioner.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);

		UCataclysmStrikeSkill* Gauge = Gauger.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
			TEXT("Radius=4; Angle=180; Stagger=1.5"), TEXT("A Plain Wide Arc"));
		if (!TestTrue(TEXT("set-up: the gauging arc is granted"), Gauge != nullptr)
			|| !TestTrue(TEXT("set-up: and swung"), Gauger.Use(Gauge)))
		{
			return Outcome;
		}
		const float Blow = WarSkillsHealthLost(Gauged);
		if (!TestTrue(FString::Printf(TEXT("set-up: one blow was measured (%.2f)"), Blow), Blow > 0.0f))
		{
			return Outcome;
		}

		Struck->SetHealth(Blow * 5.0f);
		WarSkillsSetHealthShare(Struck, SharePercent);
		Outcome.Before = WarSkillsHealthShare(Struck);

		UCataclysmStrikeSkill* Arc =
			Executioner.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, ExecutionersArcCell, TEXT("Executioner's Arc"));
		if (!TestTrue(TEXT("set-up: Executioner's Arc is granted"), Arc != nullptr))
		{
			return Outcome;
		}
		Outcome.bSwung = Executioner.Use(Arc);
		Outcome.After = WarSkillsHealthShare(Struck);
		Outcome.bAlive = !UCataclysmSkillEffects::IsDead(Struck);
		Outcome.bStaggered = UCataclysmSkillEffects::IsStaggered(Struck);
		return Outcome;
	};

	const FWarSkillsGateOutcome High = SwingAt(95.0f);
	TestTrue(TEXT("Executioner's Arc is swung at the 95% creature"), High.bSwung);
	TestEqual(TEXT("set-up: it was at 95% before the blow"), High.Before, 95.0f, 0.01f);
	TestTrue(FString::Printf(TEXT("set-up: the blow took it below 90%% (now %.3f%%)"), High.After),
			 High.After >= 0.0f && High.After < 90.0f);
	TestTrue(TEXT("set-up: and it lives"), High.bAlive);
	TestTrue(TEXT("it IS staggered: the gate read its health before the blow"), High.bStaggered);

	const FWarSkillsGateOutcome Low = SwingAt(85.0f);
	TestTrue(TEXT("control: Executioner's Arc is swung at the 85% creature"), Low.bSwung);
	TestEqual(TEXT("control: it was at 85% before the blow"), Low.Before, 85.0f, 0.01f);
	TestTrue(FString::Printf(TEXT("control: the blow struck it (now %.3f%%)"), Low.After),
			 Low.After >= 0.0f && Low.After < 85.0f);
	TestTrue(TEXT("control: and it lives"), Low.bAlive);
	TestFalse(TEXT("control: it is not staggered"), Low.bStaggered);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsArmorPiercingBoltTest,
	"Cataclysm.WarSkills.ArmorPiercingBoltIgnoresFortyPercentOfItsTargetsArmour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A shot fired by a skill holding Armor Piercing Bolt's own cell copies its 40% (`ACataclysmProjectile::
 * ArmourIgnoredPercent`). Stepped into a fighter carrying 500 armour, it takes what a shot from the same cell LESS
 * `ArmourIgnored` takes from a fighter carrying 300 (500 less 40%); THE CONTROL, the plain shot into a second 500-armour
 * fighter, takes less than the bolt. The same comparison through a Strike's blows (`HitTargets`), the key on its other
 * shape: a strike stating `ArmourIgnored=40` into 500 armour takes what the plain strike takes from 300.
 */
bool FCataclysmWarSkillsArmorPiercingBoltTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Lane = 15.0f * WarSkillsMetre;
	FWarSkillsFighter Bowman(World, FVector::ZeroVector);
	FWarSkillsFighter PlainBowman(World, FVector(0.0f, Lane, 0.0f));
	FWarSkillsFighter LighterBowman(World, FVector(0.0f, 2.0f * Lane, 0.0f));
	if (!TestTrue(TEXT("set-up: three bowmen"), Bowman.IsUsable() && PlainBowman.IsUsable() && LighterBowman.IsUsable()))
	{
		return false;
	}
	Bowman.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	PlainBowman.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	LighterBowman.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	const FString PlainCell(TEXT("Range=14; Radius=0.5; Speed=3000"));
	const TCHAR* const BoltTags = TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.Ranged, Slot.Heavy");
	UCataclysmProjectileSkill* Bolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Bowman.System, Bowman.Actor, ECataclysmAbilitySlot::Heavy, ArmorPiercingBoltCell, TEXT("Armor Piercing Bolt"),
		BoltTags);
	UCataclysmProjectileSkill* PlainBolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		PlainBowman.System, PlainBowman.Actor, ECataclysmAbilitySlot::Heavy, PlainCell, TEXT("A Plain Bolt"), BoltTags);
	UCataclysmProjectileSkill* LighterBolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		LighterBowman.System, LighterBowman.Actor, ECataclysmAbilitySlot::Heavy, PlainCell, TEXT("A Plain Bolt"), BoltTags);
	// THE TARGETS ARE FIGHTERS, the rig `CataclysmSkillTemplateTests.cpp`'s projectile tests step their shots into, each
	// with its armour, no evasion and no block set by hand.
	FWarSkillsFighter Armoured(World, FVector(3.0f * WarSkillsMetre, 0.0f, 0.0f));
	FWarSkillsFighter PlainArmoured(World, FVector(3.0f * WarSkillsMetre, Lane, 0.0f));
	FWarSkillsFighter Lighter(World, FVector(3.0f * WarSkillsMetre, 2.0f * Lane, 0.0f));
	if (!TestTrue(TEXT("set-up: three bolts and three targets"), Bolt && PlainBolt && LighterBolt && Armoured.IsUsable()
					  && PlainArmoured.IsUsable() && Lighter.IsUsable()))
	{
		return false;
	}
	const auto Defences = [](const FWarSkillsFighter& Target, float Armour)
	{
		Target.Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Target.Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Target.Set(UCataclysmCombatAttributeSet::GetArmorAttribute(), Armour);
	};
	Defences(Armoured, 500.0f);
	Defences(PlainArmoured, 500.0f);
	Defences(Lighter, 300.0f);
	const float Full = Armoured.Health();

	// FIRED AS THE SKILL'S OWN THROW FIRES IT, the firing skill handed over so the shot copies its row; STEPPED until the
	// target is hurt, as `CataclysmSkillTemplateTests.cpp`'s projectile tests step theirs. Answers the share copied, read
	// at once, or -1 when nothing was fired.
	const auto Shoot = [](const FWarSkillsFighter& From, UCataclysmProjectileSkill* Skill, const FWarSkillsFighter& At)
	{
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(
			From.Actor, From.Actor->GetActorLocation(), At.Actor->GetActorLocation(), Skill->Params.RadiusCm,
			Skill->Params.SpeedCmPerSecond, /*InPierce=*/0, /*bInReturns=*/false, /*InDamagePercent=*/100.0f,
			Skill->SkillTags, /*bInBurns=*/false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.0f,
			/*InCritChancePercent=*/-1.0f, /*InSkillHealthCostPercent=*/-1.0f, /*InFiringSkill=*/Skill);
		if (!Shot)
		{
			return -1.0f;
		}
		const float Copied = Shot->ArmourIgnoredPercent;
		const float Before = At.Health();
		for (int32 Steps = 0; Steps < 40 && IsValid(Shot) && At.Health() >= Before; ++Steps)
		{
			Shot->Step(0.05f);
		}
		return Copied;
	};
	TestEqual(TEXT("the bolt's shot copied its row's 40%"), Shoot(Bowman, Bolt, Armoured), 40.0f);
	TestEqual(TEXT("control: the plain shot ignores none"), Shoot(PlainBowman, PlainBolt, PlainArmoured), 0.0f);
	Shoot(LighterBowman, LighterBolt, Lighter);

	const float BoltLost = Full - Armoured.Health();
	const float PlainLost = Full - PlainArmoured.Health();
	const float LighterLost = Full - Lighter.Health();
	if (!TestTrue(FString::Printf(TEXT("set-up: every shot landed (%.2f, %.2f, %.2f)"), BoltLost, PlainLost, LighterLost),
				  BoltLost > 0.0f && PlainLost > 0.0f && LighterLost > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the bolt into 500 armour takes what a plain shot into 300 takes"), BoltLost, LighterLost,
			  LighterLost * 0.005f);
	TestTrue(FString::Printf(TEXT("control: a plain shot into 500 armour takes less (%.2f against %.2f)"), PlainLost,
							 BoltLost),
			 PlainLost < BoltLost);

	// AND ON A STRIKE, through `HitTargets`: three fighters swing at three more creatures 2 m ahead.
	const float StrikeY = 3.0f * Lane;
	FWarSkillsFighter Piercer(World, FVector(0.0f, StrikeY, 0.0f));
	FWarSkillsFighter LighterSwinger(World, FVector(0.0f, StrikeY + Lane, 0.0f));
	ACataclysmEnemyCharacter* StruckArmoured =
		WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, StrikeY, 0.0f), NAME_None, 500.0f);
	ACataclysmEnemyCharacter* StruckLighter =
		WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, StrikeY + Lane, 0.0f), NAME_None, 300.0f);
	if (!TestTrue(TEXT("set-up: two swingers and two creatures"),
				  Piercer.IsUsable() && LighterSwinger.IsUsable() && StruckArmoured && StruckLighter))
	{
		return false;
	}
	Piercer.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	LighterSwinger.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	UCataclysmStrikeSkill* Piercing = Piercer.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=3; Angle=60; MaxTargets=1; ArmourIgnored=40"), TEXT("A Piercing Strike"));
	UCataclysmStrikeSkill* PlainStrike = LighterSwinger.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=3; Angle=60; MaxTargets=1"), TEXT("A Plain Strike"));
	if (!TestTrue(TEXT("set-up: both strikes granted"), Piercing && PlainStrike))
	{
		return false;
	}
	TestTrue(TEXT("the piercing strike is swung"), Piercer.Use(Piercing));
	TestTrue(TEXT("the plain strike is swung"), LighterSwinger.Use(PlainStrike));
	const float PiercedLost = WarSkillsHealthLost(StruckArmoured);
	const float StruckLighterLost = WarSkillsHealthLost(StruckLighter);
	TestTrue(TEXT("set-up: both strikes landed"), PiercedLost > 0.0f && StruckLighterLost > 0.0f);
	TestEqual(TEXT("a strike ignoring 40% into 500 armour takes what a plain strike into 300 takes"), PiercedLost,
			  StruckLighterLost, StruckLighterLost * 0.005f);
	return true;
}

// ---------------------------------------------------------------------------
// The owner's rulings of 2026-12-02: a straight-flying player projectile flies its whole range along the aim, while a
// lob and a placed area still land at it; and a charge stating `PassesThroughEnemies=1` arrives past an enemy body.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/** The shot `Firer` has in the world, or null: run the clock a step at a time, at most two seconds, until it is out. */
	ACataclysmProjectile* WarSkillsShotLeaving(UWorld* World, const AActor* Firer)
	{
		for (int32 Step = 0; Step < 40; ++Step)
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetOwner() == Firer)
				{
					return *It;
				}
			}
			CataclysmTestWorld::RunClock(World, 0.05f, 0.05f);
		}
		return nullptr;
	}

	/** Step `Shot` until it stops, and answer how far out it got along the floor: from where it started to the furthest. */
	float WarSkillsFlownOut(ACataclysmProjectile* Shot)
	{
		for (int32 Step = 0; Step < 400 && Shot->Step(0.05f); ++Step)
		{
		}
		return static_cast<float>(FVector::Dist2D(Shot->StartedAt, Shot->FurthestReached));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsStraightShotFullRangeTest,
	"Cataclysm.WarSkills.AStraightBoltAimedNearerThanItsRangeFliesItsWholeRangeWhileALobAndAPlacedShotLandAtTheAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-02, after "Armor piercing bolt seems to have an incredibly short range": "Every straight-flying
 * player projectile flies its full range in the aimed direction ... Lobbed shots, traps and placed areas still land at
 * the cursor." Armor Piercing Bolt's own cell, aimed 4 m east, flies its whole 14 m and stops because it reached the end
 * of its range, its skill's range of 14 m beside it. THE TWO CONTROLS, each aimed 4 m east by a player of its own: a
 * straight shot stating `LandsAtAim=1` (Bile Flask's figures) and a lob (Catapult Stone's) both stop 4 m out.
 */
bool FCataclysmWarSkillsStraightShotFullRangeTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Lane = 15.0f * WarSkillsMetre;
	FWarSkillsRowTrapper Bowman(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Placer(World, FVector(0.0f, Lane, 0.0f));
	FWarSkillsRowTrapper Lobber(World, FVector(0.0f, 2.0f * Lane, 0.0f));
	if (!TestTrue(TEXT("set-up: three players"), Bowman.IsUsable() && Placer.IsUsable() && Lobber.IsUsable()))
	{
		return false;
	}
	const TCHAR* const Tags = TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.Ranged, Slot.Heavy");
	UCataclysmProjectileSkill* Bolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Bowman.System, Bowman.Character, ECataclysmAbilitySlot::Heavy, ArmorPiercingBoltCell, TEXT("Armor Piercing Bolt"),
		Tags);
	UCataclysmProjectileSkill* Placed = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Placer.System, Placer.Character, ECataclysmAbilitySlot::Heavy,
		TEXT("Range=12; Radius=3; Speed=1400; LandsAtAim=1"), TEXT("A Placed Flask"), Tags);
	UCataclysmProjectileSkill* Lob = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Lobber.System, Lobber.Character, ECataclysmAbilitySlot::Heavy, TEXT("Range=12; Radius=4; Speed=1400; Arc=0.25"),
		TEXT("A Lobbed Stone"), Tags);
	if (!TestTrue(TEXT("set-up: three skills granted"), Bolt && Placed && Lob))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the bolt flies straight"), Bolt->Params.FliesItsWholeRange());
	TestFalse(TEXT("set-up: the placed flask does not"), Placed->Params.FliesItsWholeRange());
	TestFalse(TEXT("set-up: nor does the lob"), Lob->Params.FliesItsWholeRange());

	TestTrue(TEXT("the bolt is fired aimed 4 m east"), WarSkillsUseAimedAt(Bowman.System, Bolt, Bowman.East(4.0f)));
	ACataclysmProjectile* BoltShot = WarSkillsShotLeaving(World, Bowman.Character);
	if (TestNotNull(TEXT("the bolt is in the air"), BoltShot))
	{
		const float Flown = WarSkillsFlownOut(BoltShot);
		UE_LOG(LogTemp, Display, TEXT("FULL RANGE: the bolt aimed 4 m flew %.0f cm and stopped because %s"), Flown,
			   BoltShot->WhyItStopped());
		TestEqual(TEXT("it flies its whole 14 m, not the 4 m it was aimed at"), Flown, 1400.0f, 5.0f);
		TestEqual(TEXT("and stops because it reached the end of its range"), FString(BoltShot->WhyItStopped()),
				  FString(TEXT("it reached the end of its range")));
		TestEqual(TEXT("its skill's range, read when it was fired, is 14 m"), BoltShot->SkillRangeWhenFiredCm(), 1400.0f,
				  0.5f);
	}

	TestTrue(TEXT("control: the placed flask is thrown aimed 4 m east"),
			 WarSkillsUseAimedAt(Placer.System, Placed, Placer.East(4.0f)));
	ACataclysmProjectile* PlacedShot = WarSkillsShotLeaving(World, Placer.Character);
	if (TestNotNull(TEXT("control: the flask is in the air"), PlacedShot))
	{
		TestEqual(TEXT("control: it lands 4 m out, at its aim"), WarSkillsFlownOut(PlacedShot), 400.0f, 5.0f);
	}

	TestTrue(TEXT("control: the stone is lobbed aimed 4 m east"),
			 WarSkillsUseAimedAt(Lobber.System, Lob, Lobber.East(4.0f)));
	ACataclysmProjectile* LobShot = WarSkillsShotLeaving(World, Lobber.Character);
	if (TestNotNull(TEXT("control: the stone is in the air"), LobShot))
	{
		TestEqual(TEXT("control: it lands 4 m out, at its aim"), WarSkillsFlownOut(LobShot), 400.0f, 5.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The owner, 2026-12-03: "my projectile attacks are being effected by my movement. So if i'm strafing right and I
// shoot, the projectiles misses the target." A shot that flies its whole range leaves when the throw is released and
// is aimed when the button is pressed; the character may move between the two.
//
// THE LANES ARE 30 M APART, AND NO SHOT COMES WITHIN 11.5 M OF ANOTHER LANE. A bolt flies at most 14 m and is 0.5 m
// wide, from a release point at most 4 m north of its own lane's line, so it reaches at most 18.5 m north of its lane
// and 14.5 m south of it, at whatever angle it leaves; the next lane's caster and creature stand 30 m away.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/** A worn row giving every blow of `Who` a wait of `Seconds` before it lands: a flat `blow_delay_seconds`, no tag. */
	void WarSkillsWearsABlowDelay(const FWarSkillsRowTrapper& Who, float Seconds)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Seconds;
		TMap<FName, FCataclysmStatInputs> Stats;
		FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(UCataclysmSkillTemplate::BlowDelaySecondsStat));
		Line.Base = 0.0f;
		Line.Modifiers.Add(Row);
		Who.System->SetStatInputs(MoveTemp(Stats));
		// THE FIGURES `FWarSkillsRowTrapper` SET, set again in case the new inputs recomputed them.
		Who.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(),
											WarSkillsWeaponDamage);
		Who.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
		Who.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
	}

	/**
	 * Use `Skill` aimed at `Aim`; while it waits for its swing, move its caster by `Step`; and answer the shot it then
	 * fires, or null. `bWaited` says whether the use was waiting when the caster moved, which is what puts the move
	 * between the press and the release.
	 */
	ACataclysmProjectile* WarSkillsShotAfterAStep(UWorld* World, const FWarSkillsRowTrapper& Who,
												  UCataclysmProjectileSkill* Skill, const FVector& Aim,
												  const FVector& Step, bool& bWaited)
	{
		bWaited = false;
		if (!WarSkillsUseAimedAt(Who.System, Skill, Aim))
		{
			return nullptr;
		}
		bWaited = Skill->IsWaitingForTheSwingToConnect();
		Who.Character->SetActorLocation(Who.Character->GetActorLocation() + Step, /*bSweep=*/false,
										/*OutSweepHitResult=*/nullptr, ETeleportType::TeleportPhysics);
		return WarSkillsShotLeaving(World, Who.Character);
	}

	/** How far `Point` lies from the line `Shot` flew, along the floor. */
	float WarSkillsLineMisses(const ACataclysmProjectile* Shot, const FVector& Point)
	{
		const FVector2D Start(Shot->StartedAt.X, Shot->StartedAt.Y);
		const FVector2D Along = (FVector2D(Shot->FurthestReached.X, Shot->FurthestReached.Y) - Start).GetSafeNormal();
		const FVector2D ToPoint = FVector2D(Point.X, Point.Y) - Start;
		return static_cast<float>(FMath::Abs(FVector2D::CrossProduct(Along, ToPoint)));
	}

	/** Degrees between the line `Shot` flew, along the floor, and due east. */
	float WarSkillsDegreesFromEast(const ACataclysmProjectile* Shot)
	{
		FVector Flown = Shot->FurthestReached - Shot->StartedAt;
		Flown.Z = 0.0f;
		const FVector Unit = Flown.GetSafeNormal();
		return static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Unit.X, -1.0, 1.0))));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsShotFromAStrafeTest,
	"Cataclysm.WarSkills.AFullRangeShotWhoseCasterStepsSidewaysDuringItsWindUpStillPassesThroughTheAimedPoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner's report of 2026-12-03, as two players with Armor Piercing Bolt's own cell, each with a worn one-second wait
 * before its blows land so the step falls between the press and the release. Each aims 6 m east and steps 4 m north
 * while the bolt waits. THE BOWMAN'S BOLT leaves from where it stepped to, passes through the point aimed at, and still
 * flies its whole 14 m. THE HUNTER'S, aimed at a creature standing 6 m east, hits it. Until the release read the aim
 * again, both bolts flew toward a point 14 m east of where the button was pressed and passed about 220 cm north of the
 * point aimed at.
 */
bool FCataclysmWarSkillsShotFromAStrafeTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Lane = 30.0f * WarSkillsMetre;
	FWarSkillsRowTrapper Bowman(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Hunter(World, FVector(0.0f, Lane, 0.0f));
	ACataclysmEnemyCharacter* Quarry = WarSkillsStillMonsterAt(World, FVector(6.0f * WarSkillsMetre, Lane, 0.0f));
	if (!TestTrue(TEXT("set-up: two players and a creature"), Bowman.IsUsable() && Hunter.IsUsable() && Quarry))
	{
		return false;
	}
	const TCHAR* const Tags = TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.Ranged, Slot.Heavy");
	UCataclysmProjectileSkill* Bolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Bowman.System, Bowman.Character, ECataclysmAbilitySlot::Heavy, ArmorPiercingBoltCell, TEXT("Armor Piercing Bolt"),
		Tags);
	UCataclysmProjectileSkill* HuntersBolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Hunter.System, Hunter.Character, ECataclysmAbilitySlot::Heavy, ArmorPiercingBoltCell,
		TEXT("Armor Piercing Bolt"), Tags);
	if (!TestTrue(TEXT("set-up: both granted"), Bolt && HuntersBolt)
		|| !TestTrue(TEXT("set-up: the bolt flies its whole range"), Bolt->Params.FliesItsWholeRange()))
	{
		return false;
	}
	WarSkillsWearsABlowDelay(Bowman, 1.0f);
	WarSkillsWearsABlowDelay(Hunter, 1.0f);
	const FVector Strafe(0.0f, 4.0f * WarSkillsMetre, 0.0f);

	const FVector Aimed = Bowman.East(6.0f);
	const FVector SteppedTo = Bowman.Character->GetActorLocation() + Strafe;
	bool bWaited = false;
	ACataclysmProjectile* Shot = WarSkillsShotAfterAStep(World, Bowman, Bolt, Aimed, Strafe, bWaited);
	TestTrue(TEXT("set-up: the bolt was waiting for its swing when the bowman stepped"), bWaited);
	if (TestNotNull(TEXT("the bolt is in the air"), Shot))
	{
		TestEqual(TEXT("control: it leaves from where the bowman stepped to, 4 m north"),
				  static_cast<float>(FVector::Dist2D(Shot->StartedAt, SteppedTo)), 0.0f, 5.0f);
		const float Flown = WarSkillsFlownOut(Shot);
		const float Misses = WarSkillsLineMisses(Shot, Aimed);
		UE_LOG(LogTemp, Display, TEXT("STRAFED SHOT: flew %.0f cm, its line %.1f cm from the aimed point, stopped because %s"),
			   Flown, Misses, Shot->WhyItStopped());
		TestTrue(FString::Printf(TEXT("its line passes through the point aimed at the press (%.1f cm from it)"), Misses),
				 Misses <= 5.0f);
		TestEqual(TEXT("and it still flies its whole 14 m"), Flown, 1400.0f, 5.0f);
		TestEqual(TEXT("and stops because it reached the end of its range"), FString(Shot->WhyItStopped()),
				  FString(TEXT("it reached the end of its range")));
	}

	bool bHunterWaited = false;
	ACataclysmProjectile* HuntersShot = WarSkillsShotAfterAStep(World, Hunter, HuntersBolt, Quarry->GetActorLocation(),
																 Strafe, bHunterWaited);
	TestTrue(TEXT("set-up: the hunter's bolt was waiting for its swing when the hunter stepped"), bHunterWaited);
	if (TestNotNull(TEXT("the hunter's bolt is in the air"), HuntersShot))
	{
		WarSkillsFlownOut(HuntersShot);
		const float Lost = WarSkillsHealthLost(Quarry);
		UE_LOG(LogTemp, Display, TEXT("STRAFED SHOT AT A CREATURE: it lost %.0f health; the bolt stopped because %s"),
			   Lost, HuntersShot->WhyItStopped());
		TestTrue(FString::Printf(TEXT("the creature standing where the hunter aimed is hit (it lost %.0f health)"), Lost),
				 Lost > 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsShotKeepsItsPressDirectionTest,
	"Cataclysm.WarSkills.AFullRangeShotWhoseAimedPointIsNotAheadOfItsReleaseFliesTheDirectionChosenAtThePress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The fallback the coordinating session ruled on 2026-12-03 (`UCataclysmProjectileSkill::FullRangeDirectionAtRelease`):
 * a shot whose aimed point was not a real aim, or no longer lies 1 m ahead of where it leaves, flies the direction chosen
 * at the press. Three players with Armor Piercing Bolt's cell and a one-second wait, each aiming east and moving while
 * the bolt waits: (a) aimed 20 cm east, at its own feet, then 3 m north; (b) aimed 1.5 m east, then 3 m east, past the
 * point; (c) aimed 3 m east, then to 60 cm north of the point. Each bolt flies due east, its whole 14 m. A line through
 * the aimed point would have sent (a) and (c) about south and (b) west.
 */
bool FCataclysmWarSkillsShotKeepsItsPressDirectionTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Lane = 30.0f * WarSkillsMetre;
	FWarSkillsRowTrapper AtItsFeet(World, FVector::ZeroVector);
	FWarSkillsRowTrapper WalksPast(World, FVector(0.0f, Lane, 0.0f));
	FWarSkillsRowTrapper BesideIt(World, FVector(0.0f, 2.0f * Lane, 0.0f));
	if (!TestTrue(TEXT("set-up: three players"), AtItsFeet.IsUsable() && WalksPast.IsUsable() && BesideIt.IsUsable()))
	{
		return false;
	}

	struct FCase
	{
		const TCHAR* What;
		const FWarSkillsRowTrapper* Who;
		float AimMetres;
		FVector Step;
	};
	const FCase Cases[] = {
		{TEXT("(a) aimed 20 cm east, at its feet, then stepping 3 m north"), &AtItsFeet, 0.2f,
		 FVector(0.0f, 3.0f * WarSkillsMetre, 0.0f)},
		{TEXT("(b) aimed 1.5 m east, then walking 3 m east, past the point"), &WalksPast, 1.5f,
		 FVector(3.0f * WarSkillsMetre, 0.0f, 0.0f)},
		{TEXT("(c) aimed 3 m east, then moving to 60 cm north of the point"), &BesideIt, 3.0f,
		 FVector(3.0f * WarSkillsMetre, 60.0f, 0.0f)},
	};
	const TCHAR* const Tags = TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.Ranged, Slot.Heavy");
	for (const FCase& Case : Cases)
	{
		UCataclysmProjectileSkill* Bolt = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
			Case.Who->System, Case.Who->Character, ECataclysmAbilitySlot::Heavy, ArmorPiercingBoltCell,
			TEXT("Armor Piercing Bolt"), Tags);
		if (!TestNotNull(FString::Printf(TEXT("set-up %s: granted"), Case.What), Bolt))
		{
			continue;
		}
		WarSkillsWearsABlowDelay(*Case.Who, 1.0f);
		bool bWaited = false;
		ACataclysmProjectile* Shot =
			WarSkillsShotAfterAStep(World, *Case.Who, Bolt, Case.Who->East(Case.AimMetres), Case.Step, bWaited);
		TestTrue(FString::Printf(TEXT("set-up %s: the bolt was waiting for its swing when it moved"), Case.What),
				 bWaited);
		if (!TestNotNull(FString::Printf(TEXT("%s: the bolt is in the air"), Case.What), Shot))
		{
			continue;
		}
		const float Flown = WarSkillsFlownOut(Shot);
		const float Degrees = WarSkillsDegreesFromEast(Shot);
		UE_LOG(LogTemp, Display, TEXT("PRESS DIRECTION KEPT %s: flew %.0f cm, %.2f degrees from east"), Case.What, Flown,
			   Degrees);
		TestTrue(FString::Printf(TEXT("%s: it flies due east, the direction chosen at the press (%.2f degrees off)"),
								 Case.What, Degrees),
				 Degrees <= 1.0f);
		TestEqual(FString::Printf(TEXT("%s: and its whole 14 m"), Case.What), Flown, 1400.0f, 5.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsGrapplePassesEnemiesTest,
	"Cataclysm.WarSkills.GrappleAimedPastACreatureOnItsLineArrivesAtTheAimAndACellStatingNoPassingStopsAtIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The owner, 2026-12-02: "Grapple doesn't let you move past enemies, you just get stuck on the first one you hit."
 * Grapple's own cell, which states `PassesThroughEnemies=1` since that day, used aimed 10 m east with a creature standing
 * 5 m east on the line: the player arrives 10 m east, past it. THE CONTROL, a second player in a lane of its own with a
 * creature at the same distance, uses Grapple's cell with that key taken out and stops short of the creature, which is
 * what every Grapple did before.
 */
bool FCataclysmWarSkillsGrapplePassesEnemiesTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Lane = 15.0f * WarSkillsMetre;
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Stopped(World, FVector(0.0f, Lane, 0.0f));
	ACataclysmEnemyCharacter* OnTheLine = WarSkillsStillMonsterAt(World, FVector(5.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OnTheOtherLine =
		WarSkillsStillMonsterAt(World, FVector(5.0f * WarSkillsMetre, Lane, 0.0f));
	if (!TestTrue(TEXT("set-up: two players and two creatures"),
				  Player.IsUsable() && Stopped.IsUsable() && OnTheLine && OnTheOtherLine))
	{
		return false;
	}
	FString NoPassing(GrappleCell);
	NoPassing.ReplaceInline(TEXT("; PassesThroughEnemies=1"), TEXT(""));
	UCataclysmMovementSkill* Grapple = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, GrappleCell, TEXT("Grapple"), GrappleTags);
	UCataclysmMovementSkill* Stuck = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Stopped.System, Stopped.Character, ECataclysmAbilitySlot::Movement, NoPassing, TEXT("Grapple"), GrappleTags);
	if (!TestTrue(TEXT("set-up: both granted"), Grapple && Stuck)
		|| !TestTrue(TEXT("set-up: Grapple's cell passes through enemies"), Grapple->Params.bPassesThroughEnemies)
		|| !TestFalse(TEXT("set-up: the control's does not"), Stuck->Params.bPassesThroughEnemies))
	{
		return false;
	}

	const FVector Start = Player.Character->GetActorLocation();
	TestTrue(TEXT("Grapple is used aimed 10 m east"), WarSkillsUseAimedAt(Player.System, Grapple, Player.East(10.0f)));
	const float Moved = static_cast<float>(FVector::Dist2D(Start, Player.Character->GetActorLocation()));
	UE_LOG(LogTemp, Display, TEXT("GRAPPLE PAST A CREATURE: moved %.0f cm"), Moved);
	TestEqual(TEXT("the player arrives 10 m east, past the creature 5 m east"), Moved, 1000.0f, 50.0f);

	const FVector StoppedStart = Stopped.Character->GetActorLocation();
	TestTrue(TEXT("control: the cell with no passing is used aimed 10 m east"),
			 WarSkillsUseAimedAt(Stopped.System, Stuck, Stopped.East(10.0f)));
	const float StoppedMoved = static_cast<float>(FVector::Dist2D(StoppedStart, Stopped.Character->GetActorLocation()));
	UE_LOG(LogTemp, Display, TEXT("GRAPPLE CONTROL: moved %.0f cm"), StoppedMoved);
	TestTrue(FString::Printf(TEXT("control: it stops short of the creature 5 m east (moved %.0f cm)"), StoppedMoved),
			 StoppedMoved < 500.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsFlayingLashTest,
	"Cataclysm.WarSkills.FlayingLashBleedsAtDoubleAndWeakensItsTargetForTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two fighters lash a creature 4 m ahead of each, inside the 6 m and the 30 degree cone. One swings Flaying Lash's own
 * cell; THE CONTROL SWINGS `Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed`, the same cell less the magnitude and the
 * Weaken. The lashed creature's bleed deals twice the control's a second, and it carries Weaken for 2 seconds; the
 * control's carries a bleed and no Weaken.
 */
bool FCataclysmWarSkillsFlayingLashTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Lasher(World, FVector::ZeroVector);
	FWarSkillsFighter Plain(World, FVector(0.0f, ControlY, 0.0f));
	ACataclysmEnemyCharacter* Lashed = WarSkillsMonsterAt(World, FVector(4.0f * WarSkillsMetre, 0.0f, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* PlainLashed =
		WarSkillsMonsterAt(World, FVector(4.0f * WarSkillsMetre, ControlY, 0.0f), NAME_None);
	if (!TestTrue(TEXT("set-up: two fighters and two creatures"),
				  Lasher.IsUsable() && Plain.IsUsable() && Lashed && PlainLashed))
	{
		return false;
	}
	Lasher.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	UCataclysmStrikeSkill* Lash =
		Lasher.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, FlayingLashCell, TEXT("Flaying Lash"));
	UCataclysmStrikeSkill* PlainLash = Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=6; Angle=30; MaxTargets=1; Ailment=Bleed"), TEXT("A Plain Lash"));
	if (!TestTrue(TEXT("set-up: both lashes granted"), Lash && PlainLash))
	{
		return false;
	}
	TestTrue(TEXT("Flaying Lash is swung"), Lasher.Use(Lash));
	TestTrue(TEXT("the control is swung"), Plain.Use(PlainLash));

	const float Bleeding = WarSkillsBleedPerSecond(Lashed);
	const float PlainBleeding = WarSkillsBleedPerSecond(PlainLashed);
	if (!TestTrue(FString::Printf(TEXT("set-up: both creatures bleed (%.3f, %.3f a second)"), Bleeding, PlainBleeding),
				  Bleeding > 0.0f && PlainBleeding > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the lashed creature bleeds twice the control's a second"), Bleeding, PlainBleeding * 2.0f,
			  PlainBleeding * 0.01f);
	const FGameplayTag Weaken = UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"));
	if (!TestTrue(TEXT("set-up: Weaken has a status tag"), Weaken.IsValid()))
	{
		return false;
	}
	float WeakenLeft = 0.0f;
	for (const float Seconds : Lashed->GetAbilitySystemComponent()->GetActiveEffectsTimeRemaining(
			 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Weaken))))
	{
		WeakenLeft = FMath::Max(WeakenLeft, Seconds);
	}
	TestEqual(TEXT("it carries Weaken for 2 seconds"), WeakenLeft, 2.0f, 0.02f);
	TestFalse(TEXT("control: the plain lash's creature carries no Weaken"),
			  PlainLashed->GetAbilitySystemComponent()->HasMatchingGameplayTag(Weaken));
	return true;
}

// ---------------------------------------------------------------------------
// Slice WS4b (issue #2972, 2026-11-29): War Shout, Fortress, Phalanx Stance, Braced Guard and Unchained Fury.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * THE FIVE CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_Greatsword_Support`, `War_Shield_Ultimate`,
	 * `War_Spear_Support`, `War_Shield_Support` and `War_Fist_Ultimate`. `tools/tests/test_war_skills_ws4b.py` compares
	 * each with the generated table's, because these tests read the cell and not the DataTable asset.
	 */
	const TCHAR* const WarShoutCell =
		TEXT("Duration=10; Grants=damage:increased:20,armor:increased:15; AllyRadius=10; AllySharePercent=50");
	const TCHAR* const FortressCell =
		TEXT("Duration=5; Immune=Displacement; Grants=damage_taken:more:-60,cannot_walk:flat:1; ReflectsBlockedPercent=500; "
			 "AllyRadius=6; AllyDamageTakenLess=30");
	const TCHAR* const PhalanxStanceCell =
		TEXT("Duration=8; Grants=damage_taken:more:-25:when=hit_is_melee_attack; AllyRadius=10; AllyGadgetsOnly=1; "
			 "AllyIncreasedDamage=15; GadgetHealthPercent=20");
	const TCHAR* const BracedGuardCell =
		TEXT("Duration=3; Grants=block_chance:flat:100; StoresBlockedDamage=1; StoreCapPercent=200");
	const TCHAR* const UnchainedFuryCell =
		TEXT("Duration=6; Immune=Stun, Slow, Displacement; EveryBlow=1; Ailment=Bleed; AilmentChance=50; "
			 "HitBonusOfMaximumHealth=10");

	/** `Actor`'s own ability system as this project's, or null. */
	UCataclysmAbilitySystemComponent* WarSkillsSystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** The increased damage of the `SkillBuff` modifiers `Actor`'s own ability system carries, summed; -1 with none. */
	float WarSkillsBuffIncreaseOn(const AActor* Actor)
	{
		const UCataclysmAbilitySystemComponent* Its = WarSkillsSystemOf(Actor);
		if (!Its)
		{
			return -1.0f;
		}
		float Sum = 0.0f;
		for (const FCataclysmStatModifier& Modifier : Its->GetStatModifiers())
		{
			if (Modifier.Source == ECataclysmModifierSource::SkillBuff && Modifier.Bucket == ECataclysmStatBucket::Increased)
			{
				Sum += Modifier.Value;
			}
		}
		return Sum;
	}

	/** `Actor`'s maximum health, or -1. */
	float WarSkillsMaximumOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : -1.0f;
	}

	/** `Actor`'s health, or -1. */
	float WarSkillsHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Actor);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/**
	 * A player at `Home` whose minions are its allies: a player pawn with its ability system on a player state, holding
	 * mana for every cast, the rig of `CataclysmAllyBuffsRefusedTests.cpp`'s player, named for this file.
	 */
	struct FWarSkillsCommander
	{
		FWarSkillsCommander(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			System = State->GetCataclysmAbilitySystemComponent();
			if (System)
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			}
		}

		bool IsUsable() const { return Character && System; }

		/** A minion of `Type` (a row of the minion type table) of this player's, `X` and `Y` metres from home. */
		ACataclysmMinion* Summon(const TCHAR* Type, float X, float Y) const
		{
			return ACataclysmMinion::Spawn(Character, Character->GetActorLocation() + FVector(X, Y, 0.0f) * WarSkillsMetre,
										   /*Lifetime=*/600.0f, /*bBurns=*/false, Type);
		}

		/** Grant a self buff reading `Cell` into the Support slot, at level 100, use it, and return it if it runs. */
		UCataclysmSelfBuffSkill* Raise(const TCHAR* Cell, const TCHAR* Name) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSelfBuffSkill* Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Buff)
			{
				return nullptr;
			}
			Buff->SkillName = Name;
			Buff->Params = UCataclysmSkillShapes::ParseParams(Cell);
			return System->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false) && Buff->IsActive() ? Buff : nullptr;
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** The delivery a reflected block is dealt with: the worn row "Reflect 20%-100% of damage blocked"'s, and Fortress's. */
	FCataclysmHitDelivery WarSkillsReflectedDelivery()
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeRetaliatedAgainst = true;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCarriesNoWeaponSubType = true;
		Delivery.bCannotLeech = true;
		Delivery.bIsRetaliation = true;
		return Delivery;
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWS4bKeysParseTest,
	"Cataclysm.WarSkills.TheWS4bKeysAreReadAndABadValueIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The five cells read with no error and say what their sentences say: War Shout's 10 m and half share, Fortress's
 * 500% reflection, 6 m and 30% less, Phalanx Stance's gadgets only, 15% damage and 20% health, Braced Guard's store
 * capped at 200, Unchained Fury's 10% of maximum health beside its 50% bleed. War Shout's two grants are shared and
 * Fortress's are not. Refused, each with its reason and the cell marked unreadable: every bad value of the eight new
 * keys, and each key without what it needs. THE CONTROL: a cell stating none of the keys reads nought for each.
 */
bool FCataclysmWarSkillsWS4bKeysParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const auto Reads = [this](const TCHAR* Cell) -> FCataclysmSkillShapeParams
	{
		FString Error;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' reads with no error (it said '%s')"), Cell, *Error),
				 Read.bValid && Error.IsEmpty());
		return Read;
	};

	const FCataclysmSkillShapeParams Shout = Reads(WarShoutCell);
	TestEqual(TEXT("War Shout finds allies within 10 m"), Shout.AllyRadiusCm, 1000.0f);
	TestEqual(TEXT("and gives them half"), Shout.AllySharePercent, 50.0f);
	TestTrue(TEXT("both its grants are shared"), Shout.Grants.Num() == 2 && Shout.Grants[0].IsSharedWithAllies()
		&& Shout.Grants[1].IsSharedWithAllies());
	const FCataclysmSkillShapeParams Fortress = Reads(FortressCell);
	TestEqual(TEXT("Fortress reflects 500%"), Fortress.ReflectsBlockedPercent, 500.0f);
	TestEqual(TEXT("its allies are within 6 m"), Fortress.AllyRadiusCm, 600.0f);
	TestEqual(TEXT("and take 30% less"), Fortress.AllyDamageTakenLess, 30.0f);
	TestTrue(TEXT("control: neither of its grants is shared"), Fortress.Grants.Num() == 2
		&& !Fortress.Grants[0].IsSharedWithAllies() && !Fortress.Grants[1].IsSharedWithAllies());
	const FCataclysmSkillShapeParams Phalanx = Reads(PhalanxStanceCell);
	TestTrue(TEXT("Phalanx Stance's allies are gadgets only"), Phalanx.bAllyGadgetsOnly);
	TestEqual(TEXT("given 15% damage"), Phalanx.AllyIncreasedDamage, 15.0f);
	TestEqual(TEXT("and 20% health"), Phalanx.GadgetHealthPercent, 20.0f);
	TestTrue(TEXT("its damage taken is cut for melee blows"),
			 Phalanx.Grants.Num() == 1 && Phalanx.Grants[0].Condition == ECataclysmStatCondition::HitIsMeleeAttack);
	const FCataclysmSkillShapeParams Braced = Reads(BracedGuardCell);
	TestTrue(TEXT("Braced Guard stores blocked damage"), Braced.bStoresBlockedDamage);
	TestEqual(TEXT("capped at 200% of weapon damage"), Braced.StoreCapPercent, 200.0f);
	const FCataclysmSkillShapeParams Fury = Reads(UnchainedFuryCell);
	TestEqual(TEXT("Unchained Fury adds 10% of maximum health to each hit"), Fury.HitBonusOfMaximumHealthPercent, 10.0f);
	TestEqual(TEXT("and rolls a 50% bleed"), Fury.AilmentChancePercent, 50.0f);

	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Duration=8; Grants=armor:flat:5"));
	TestEqual(TEXT("control: no AllyRadius is nought"), Plain.AllyRadiusCm, 0.0f);
	TestEqual(TEXT("control: no AllySharePercent is nought"), Plain.AllySharePercent, 0.0f);
	TestEqual(TEXT("control: no AllyDamageTakenLess is nought"), Plain.AllyDamageTakenLess, 0.0f);
	TestFalse(TEXT("control: no AllyGadgetsOnly is off"), Plain.bAllyGadgetsOnly);
	TestEqual(TEXT("control: no GadgetHealthPercent is nought"), Plain.GadgetHealthPercent, 0.0f);
	TestFalse(TEXT("control: no StoresBlockedDamage is off"), Plain.bStoresBlockedDamage);
	TestEqual(TEXT("control: no ReflectsBlockedPercent is nought"), Plain.ReflectsBlockedPercent, 0.0f);
	TestEqual(TEXT("control: no HitBonusOfMaximumHealth is nought"), Plain.HitBonusOfMaximumHealthPercent, 0.0f);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Duration=5; AllyRadius=0; AllyDamageTakenLess=30"), TEXT("AllyRadius=0 must be above nought"));
	Refuses(TEXT("Duration=5; AllyRadius=6; AllyDamageTakenLess=0"),
			TEXT("AllyDamageTakenLess=0 must be above nought and below 100"));
	Refuses(TEXT("Duration=5; AllyRadius=6; AllyDamageTakenLess=100"),
			TEXT("AllyDamageTakenLess=100 must be above nought and below 100"));
	Refuses(TEXT("Duration=5; Grants=armor:increased:5; AllyRadius=6; AllySharePercent=0"),
			TEXT("AllySharePercent=0 must be above nought and at most 100"));
	Refuses(TEXT("Duration=5; Grants=armor:increased:5; AllyRadius=6; AllySharePercent=150"),
			TEXT("AllySharePercent=150 must be above nought and at most 100"));
	Refuses(TEXT("Duration=5; AllyRadius=6; AllyGadgetsOnly=1; GadgetHealthPercent=-5"),
			TEXT("GadgetHealthPercent=-5 must be above nought"));
	Refuses(TEXT("Duration=5; ReflectsBlockedPercent=0"), TEXT("ReflectsBlockedPercent=0 must be above nought"));
	Refuses(TEXT("Duration=5; HitBonusOfMaximumHealth=0"), TEXT("HitBonusOfMaximumHealth=0 must be above nought"));
	Refuses(TEXT("Duration=5; AllyRadius=6"), TEXT("AllyRadius gives its allies nothing"));
	Refuses(TEXT("Duration=5; AllyDamageTakenLess=30"), TEXT("need an AllyRadius above nought"));
	Refuses(TEXT("Duration=5; AllyGadgetsOnly=1"), TEXT("need an AllyRadius above nought"));
	Refuses(TEXT("Duration=5; AllyRadius=6; GadgetHealthPercent=20"), TEXT("GadgetHealthPercent needs AllyGadgetsOnly=1"));
	Refuses(TEXT("Duration=5; Grants=armor:flat:5; AllyRadius=6; AllySharePercent=50"),
			TEXT("AllySharePercent shares the row's damage and armor grants of kind increased"));
	Refuses(TEXT("Duration=5; Grants=damage:increased:5:scope=Element.War; AllyRadius=6; AllySharePercent=50"),
			TEXT("AllySharePercent shares the row's damage and armor grants of kind increased"));
	Refuses(TEXT("Duration=5; StoresBlockedDamage=1"), TEXT("StoresBlockedDamage needs a StoreCapPercent above nought"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWarShoutTest,
	"Cataclysm.WarSkills.WarShoutGivesAMinionWithinTenMetresHalfTheBonusAndOneFartherNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * War Shout's own cell, cast by a player with two Imps of its own, 5 m and 12 m away. THE CONTROL IS READ BEFORE THE CAST:
 * neither Imp carries a skill buff's increased damage or an armour increase. While it runs: the caster has its whole 20
 * increased damage; the Imp within 10 m carries half of each figure, 10 increased damage on its own ability system and
 * 7.5% more armour (a placed stack); the Imp 12 m away carries neither. Cancelled, the near Imp carries neither again.
 */
bool FCataclysmWarSkillsWarShoutTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWarSkillsCommander Shouter(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Shouter.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Near = Shouter.Summon(TEXT("Imp"), 5.0f, 0.0f);
	ACataclysmMinion* Far = Shouter.Summon(TEXT("Imp"), 12.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: two Imps"), Near && Far))
	{
		return false;
	}
	const TArray<AActor*> Found = UCataclysmTargeting::FindAlliesInSphere(World, Shouter.Character,
		Shouter.Character->GetActorLocation(), 10.0f * WarSkillsMetre);
	if (!TestTrue(TEXT("set-up: the near Imp is an ally within 10 m, the far one is not"),
				  Found.Contains(Near) && !Found.Contains(Far)))
	{
		return false;
	}
	const float NearBefore = WarSkillsBuffIncreaseOn(Near);
	const float FarBefore = WarSkillsBuffIncreaseOn(Far);
	const float CasterBefore = WarSkillsBuffIncreaseOn(Shouter.Character);
	TestEqual(TEXT("control: the near Imp's armour is not increased"), WarSkillsSystemOf(Near)->ArmourIncreasedPercentNow(),
			  0.0f);

	UCataclysmSelfBuffSkill* Shout = Shouter.Raise(WarShoutCell, TEXT("War Shout"));
	if (!TestNotNull(TEXT("War Shout is cast"), Shout))
	{
		return false;
	}
	TestEqual(TEXT("the caster has the whole 20 increased damage"), WarSkillsBuffIncreaseOn(Shouter.Character) - CasterBefore,
			  20.0f, 0.001f);
	TestEqual(TEXT("one ally was helped"), Shout->AlliesHelpedAtCast, 1);
	TestTrue(TEXT("the near Imp"), Shout->IsHelpingAtTheCast(Near));
	TestEqual(TEXT("the near Imp carries half the damage, 10 increased"), WarSkillsBuffIncreaseOn(Near) - NearBefore, 10.0f,
			  0.001f);
	TestEqual(TEXT("and half the armour, 7.5% more"), WarSkillsSystemOf(Near)->ArmourIncreasedPercentNow(), 7.5f, 0.001f);
	TestFalse(TEXT("the far Imp is not helped"), Shout->IsHelpingAtTheCast(Far));
	TestEqual(TEXT("and carries no damage"), WarSkillsBuffIncreaseOn(Far) - FarBefore, 0.0f, 0.001f);
	TestEqual(TEXT("and no armour"), WarSkillsSystemOf(Far)->ArmourIncreasedPercentNow(), 0.0f);

	Shouter.System->CancelAbilityHandle(Shout->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Shout->IsActive());
	TestEqual(TEXT("and the near Imp's damage is taken back"), WarSkillsBuffIncreaseOn(Near) - NearBefore, 0.0f, 0.001f);
	TestEqual(TEXT("and its armour"), WarSkillsSystemOf(Near)->ArmourIncreasedPercentNow(), 0.0f);
	TestFalse(TEXT("and it is helped no more"), Shout->IsHelpingAtTheCast(Near));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsFortressAlliesTest,
	"Cataclysm.WarSkills.FortressCutsTheDamageAnAllyWithinSixMetresTakesAndNotAFartherOnesOrTheCasters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Fortress's own cell, cast by a player with two Imps of its own, 3 m and 9 m away; a creature strikes each Imp for 100
 * after the cast. The Imp within 6 m carries 30% less damage taken and loses 0.7 of what THE CONTROL, the Imp 9 m away,
 * loses; the caster carries none of that share (it has the 60%); and it cannot be displaced, nor before the cast. Cancelled,
 * the near Imp carries none.
 */
bool FCataclysmWarSkillsFortressAlliesTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWarSkillsCommander Planted(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Planted.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Near = Planted.Summon(TEXT("Imp"), 3.0f, 0.0f);
	ACataclysmMinion* Far = Planted.Summon(TEXT("Imp"), 9.0f, 0.0f);
	ACataclysmEnemyCharacter* Striker = WarSkillsMonsterAt(World, FVector(0.0f, 30.0f * WarSkillsMetre, 0.0f), NAME_None);
	if (!TestTrue(TEXT("set-up: two Imps and a creature"), Near && Far && Striker))
	{
		return false;
	}
	TestFalse(TEXT("control: before the cast the caster can be displaced"),
			  UCataclysmSkillTemplate::IsImmuneTo(Planted.Character, TEXT("Displacement")));

	UCataclysmSelfBuffSkill* Fortress = Planted.Raise(FortressCell, TEXT("Fortress"));
	if (!TestNotNull(TEXT("Fortress is cast"), Fortress))
	{
		return false;
	}
	TestTrue(TEXT("the caster cannot be displaced"), UCataclysmSkillTemplate::IsImmuneTo(Planted.Character,
																							TEXT("Displacement")));
	TestEqual(TEXT("one ally was helped"), Fortress->AlliesHelpedAtCast, 1);
	TestEqual(TEXT("the near Imp takes 30% less"), WarSkillsSystemOf(Near)->DamageTakenLessPercentNow(), 30.0f, 0.001f);
	TestEqual(TEXT("the far Imp takes no less"), WarSkillsSystemOf(Far)->DamageTakenLessPercentNow(), 0.0f);
	TestEqual(TEXT("the caster carries none of the allies' share"), Planted.System->DamageTakenLessPercentNow(), 0.0f);

	FCataclysmHitDelivery Plain;
	Plain.bCannotCriticallyStrike = true;
	const float NearHealth = WarSkillsHealthOf(Near);
	const float FarHealth = WarSkillsHealthOf(Far);
	UCataclysmSkillEffects::ApplyDirectDamage(Striker, Near, 100.0f, Plain);
	UCataclysmSkillEffects::ApplyDirectDamage(Striker, Far, 100.0f, Plain);
	const float NearLost = NearHealth - WarSkillsHealthOf(Near);
	const float FarLost = FarHealth - WarSkillsHealthOf(Far);
	if (!TestTrue(FString::Printf(TEXT("set-up: the far Imp lost something (%.2f)"), FarLost), FarLost > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the near Imp loses 0.7 of what the far one loses"), NearLost, FarLost * 0.7f, FarLost * 0.01f);

	Planted.System->CancelAbilityHandle(Fortress->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Fortress->IsActive());
	TestEqual(TEXT("and the near Imp takes no less"), WarSkillsSystemOf(Near)->DamageTakenLessPercentNow(), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsFortressReflectTest,
	"Cataclysm.WarSkills.FortressReflectsFiveTimesWhatABlockRemovedAtTheAttacker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two players, one under Fortress's own cell. Each is told it blocked 40 of a creature's blow, through
 * `UCataclysmAbilitySystemComponent::NoteBlocked`, the call a resolved blow's block makes. Fortress sends 200 back (500%),
 * and the attacker loses what a third creature loses when struck for 200 with the same delivery by the same player. A
 * block that removed nothing sends nothing more. THE CONTROL: the player with no Fortress sends nothing, and its
 * attacker loses nothing.
 */
bool FCataclysmWarSkillsFortressReflectTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Apart = 40.0f * WarSkillsMetre;
	const FWarSkillsCommander Planted(World, FVector::ZeroVector);
	const FWarSkillsCommander Plain(World, FVector(0.0f, Apart, 0.0f));
	ACataclysmEnemyCharacter* Attacker = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, 0.0f, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* PlainAttacker =
		WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, Apart, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* Measure = WarSkillsMonsterAt(World, FVector(0.0f, -Apart, 0.0f), NAME_None);
	if (!TestTrue(TEXT("set-up: two players and three creatures"),
				  Planted.IsUsable() && Plain.IsUsable() && Attacker && PlainAttacker && Measure))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Fortress = Planted.Raise(FortressCell, TEXT("Fortress"));
	if (!TestNotNull(TEXT("Fortress is cast"), Fortress))
	{
		return false;
	}

	Planted.System->NoteBlocked(Attacker, 40.0f);
	TestEqual(TEXT("Fortress sent 500% of the 40 blocked"), Fortress->BlockedDamageReflected, 200.0f, 0.001f);
	UCataclysmSkillEffects::ApplyDirectDamage(Planted.Character, Measure, 200.0f, WarSkillsReflectedDelivery());
	const float Measured = WarSkillsHealthLost(Measure);
	if (!TestTrue(FString::Printf(TEXT("set-up: 200 with that delivery takes something (%.2f)"), Measured),
				  Measured > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("and the attacker lost what 200 with that delivery takes"), WarSkillsHealthLost(Attacker), Measured,
			  Measured * 0.01f);
	Planted.System->NoteBlocked(Attacker, 0.0f);
	TestEqual(TEXT("a block that removed nothing sends nothing more"), Fortress->BlockedDamageReflected, 200.0f, 0.001f);

	Plain.System->NoteBlocked(PlainAttacker, 40.0f);
	TestEqual(TEXT("control: the player with no Fortress sends nothing back"), WarSkillsHealthLost(PlainAttacker), 0.0f,
			  0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsPhalanxGadgetsTest,
	"Cataclysm.WarSkills.PhalanxStanceRaisesOnlyItsGadgetsNearAndRestoresTheirHealthWithoutKillingOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Phalanx Stance's own cell, as the coordinating session ruled on 2026-11-29, cast by a player with two Bolt Turrets
 * 5 m away (one full, one at 10 health), a Bolt Turret 12 m away, a Spike Trap and an Imp 5 m away.
 *
 * At the cast, each near turret's maximum health is 1.2 times what it was and its health is raised by the same amount
 * (the full one stays full, the hurt one has 10 plus the amount); each carries 15 increased damage. THE CONTROLS: the far
 * turret, the trap (a trap is not a gadget) and the Imp (a creature) are not raised and carry nothing. Cancelled, each
 * near turret's maximum is back where it was: the full one's health is held to it, and the hurt one, set to 12 meanwhile,
 * keeps its 12 -- neither is killed -- and the damage is taken back.
 */
bool FCataclysmWarSkillsPhalanxGadgetsTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWarSkillsCommander Braced(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Braced.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Full = Braced.Summon(TEXT("BoltTurret"), 5.0f, 0.0f);
	ACataclysmMinion* Hurt = Braced.Summon(TEXT("BoltTurret"), -5.0f, 0.0f);
	ACataclysmMinion* Far = Braced.Summon(TEXT("BoltTurret"), 12.0f, 0.0f);
	ACataclysmMinion* Trap = Braced.Summon(TEXT("SpikeTrap"), 0.0f, 5.0f);
	ACataclysmMinion* Imp = Braced.Summon(TEXT("Imp"), 0.0f, -5.0f);
	if (!TestTrue(TEXT("set-up: three turrets, a trap and an Imp"), Full && Hurt && Far && Trap && Imp)
		|| !TestTrue(TEXT("set-up: the turrets are gadgets"), Full->IsGadget() && Hurt->IsGadget() && Far->IsGadget())
		|| !TestFalse(TEXT("set-up: the trap is not"), Trap->IsGadget())
		|| !TestFalse(TEXT("set-up: nor is the Imp"), Imp->IsGadget()))
	{
		return false;
	}
	const float TurretMaximum = WarSkillsMaximumOf(Full);
	const float FarMaximum = WarSkillsMaximumOf(Far);
	const float TrapMaximum = WarSkillsMaximumOf(Trap);
	const float ImpMaximum = WarSkillsMaximumOf(Imp);
	WarSkillsSystemOf(Hurt)->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10.0f);
	if (!TestTrue(TEXT("set-up: a turret has health to raise"), TurretMaximum > 12.0f)
		|| !TestEqual(TEXT("set-up: the full turret is full"), WarSkillsHealthOf(Full), TurretMaximum, 0.001f)
		|| !TestEqual(TEXT("set-up: the hurt turret has 10"), WarSkillsHealthOf(Hurt), 10.0f, 0.001f))
	{
		return false;
	}
	const float FullBefore = WarSkillsBuffIncreaseOn(Full);
	const float HurtBefore = WarSkillsBuffIncreaseOn(Hurt);
	const float TrapBefore = WarSkillsBuffIncreaseOn(Trap);
	const float ImpBefore = WarSkillsBuffIncreaseOn(Imp);

	UCataclysmSelfBuffSkill* Phalanx = Braced.Raise(PhalanxStanceCell, TEXT("Phalanx Stance"));
	if (!TestNotNull(TEXT("Phalanx Stance is cast"), Phalanx))
	{
		return false;
	}
	const float Added = TurretMaximum * 0.2f;
	TestEqual(TEXT("two gadgets were helped"), Phalanx->AlliesHelpedAtCast, 2);
	TestEqual(TEXT("the full turret's maximum is 1.2 times"), WarSkillsMaximumOf(Full), TurretMaximum * 1.2f, 0.01f);
	TestEqual(TEXT("and it stays full"), WarSkillsHealthOf(Full), TurretMaximum * 1.2f, 0.01f);
	TestEqual(TEXT("the amount added is recorded"), Phalanx->HealthAddedTo(Full), Added, 0.01f);
	TestEqual(TEXT("the hurt turret's maximum is 1.2 times"), WarSkillsMaximumOf(Hurt), TurretMaximum * 1.2f, 0.01f);
	TestEqual(TEXT("and its health is 10 plus the amount"), WarSkillsHealthOf(Hurt), 10.0f + Added, 0.01f);
	TestEqual(TEXT("the full turret carries 15 increased damage"), WarSkillsBuffIncreaseOn(Full) - FullBefore, 15.0f,
			  0.001f);
	TestEqual(TEXT("and so does the hurt one"), WarSkillsBuffIncreaseOn(Hurt) - HurtBefore, 15.0f, 0.001f);
	TestEqual(TEXT("control: the far turret is not raised"), WarSkillsMaximumOf(Far), FarMaximum, 0.001f);
	TestFalse(TEXT("control: nor helped"), Phalanx->IsHelpingAtTheCast(Far));
	TestEqual(TEXT("control: the trap is not raised"), WarSkillsMaximumOf(Trap), TrapMaximum, 0.001f);
	TestEqual(TEXT("control: and carries no damage"), WarSkillsBuffIncreaseOn(Trap) - TrapBefore, 0.0f, 0.001f);
	TestEqual(TEXT("control: the Imp is not raised"), WarSkillsMaximumOf(Imp), ImpMaximum, 0.001f);
	TestEqual(TEXT("control: and carries no damage"), WarSkillsBuffIncreaseOn(Imp) - ImpBefore, 0.0f, 0.001f);

	WarSkillsSystemOf(Hurt)->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 12.0f);
	Braced.System->CancelAbilityHandle(Phalanx->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Phalanx->IsActive());
	TestEqual(TEXT("the full turret's maximum is back"), WarSkillsMaximumOf(Full), TurretMaximum, 0.01f);
	TestEqual(TEXT("and its health is held to it"), WarSkillsHealthOf(Full), TurretMaximum, 0.01f);
	TestEqual(TEXT("the hurt turret's maximum is back"), WarSkillsMaximumOf(Hurt), TurretMaximum, 0.01f);
	TestEqual(TEXT("and it keeps its 12"), WarSkillsHealthOf(Hurt), 12.0f, 0.01f);
	TestFalse(TEXT("neither is killed"), UCataclysmSkillEffects::IsDead(Full) || UCataclysmSkillEffects::IsDead(Hurt));
	TestEqual(TEXT("and the damage is taken back"), WarSkillsBuffIncreaseOn(Full) - FullBefore, 0.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsPhalanxMeleeTest,
	"Cataclysm.WarSkills.PhalanxStanceCutsAMeleeBlowTakenByAQuarterAndNotARangedOne",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Phalanx Stance's own cell, cast by a character wearing an Axe. Its damage-taken line carries one skill buff's figure,
 * -25 `more` under `hit_is_melee_attack`, and the pipeline prices 100 damage taken with it at 75 for a melee blow and
 * 100 for a ranged one. THE CONTROL: before the cast the line carries no skill buff's figure; and with no blow at all the
 * figure is withheld (100).
 */
bool FCataclysmWarSkillsPhalanxMeleeTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Spearman(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Spearman.IsUsable()))
	{
		return false;
	}
	const auto BuffFigures = [&Spearman]()
	{
		TArray<FCataclysmStatModifier> Figures;
		if (const FCataclysmStatInputs* Line = Spearman.System->GetStatInputs(FName(TEXT("damage_taken"))))
		{
			for (const FCataclysmStatModifier& Modifier : Line->Modifiers)
			{
				if (Modifier.Source == ECataclysmModifierSource::SkillBuff)
				{
					Figures.Add(Modifier);
				}
			}
		}
		return Figures;
	};
	TestEqual(TEXT("control: before the cast the line carries no skill buff's figure"), BuffFigures().Num(), 0);

	UCataclysmSelfBuffSkill* Phalanx = Spearman.GrantBuff(PhalanxStanceCell, TEXT("Phalanx Stance"));
	if (!TestTrue(TEXT("Phalanx Stance is cast"), Spearman.Use(Phalanx)))
	{
		return false;
	}
	const TArray<FCataclysmStatModifier> Figures = BuffFigures();
	if (!TestEqual(TEXT("the damage-taken line carries one skill buff's figure"), Figures.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("under hit_is_melee_attack"), Figures[0].Condition == ECataclysmStatCondition::HitIsMeleeAttack);
	FCataclysmStatConditions Melee;
	Melee.Blow.bIsMelee = true;
	FCataclysmStatConditions Ranged;
	Ranged.Blow.bIsRanged = true;
	const FGameplayTagContainer NoTags;
	TestEqual(TEXT("a melee blow's 100 is 75"), UCataclysmStatPipeline::Evaluate(100.0f, Figures, NoTags, Melee).Final,
			  75.0f, 0.001f);
	TestEqual(TEXT("a ranged blow's 100 is still 100"),
			  UCataclysmStatPipeline::Evaluate(100.0f, Figures, NoTags, Ranged).Final, 100.0f, 0.001f);
	TestEqual(TEXT("control: with no blow the figure is withheld"),
			  UCataclysmStatPipeline::Evaluate(100.0f, Figures, NoTags).Final, 100.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsBracedGuardTest,
	"Cataclysm.WarSkills.BracedGuardStoresWhatItsBlocksRemoveToTwiceWeaponDamageAndTheNextHitSpendsItAfterTheBuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Braced Guard's own cell, cast by a character wearing an Axe, its blocks told through
 * `UCataclysmAbilitySystemComponent::NoteBlocked`, the call a resolved blow's block makes. THE CONTROL: a block before
 * the cast stores nothing. While it runs: block chance carries 100 flat points (every blow is blocked: the roll is drawn
 * below 100); a block of half a weapon's damage stores half, a second of 0.7 makes 1.2, and a block of ten times is held
 * to the ceiling, twice weapon damage. Cancelled, the store is still held; the next hit spends the whole of it, and
 * nothing is left; a block after the buff stores nothing.
 */
bool FCataclysmWarSkillsBracedGuardTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Guard(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Guard.IsUsable()))
	{
		return false;
	}
	const float Weapon = UCataclysmSkillEffects::WeaponDamageOf(Guard.System);
	if (!TestTrue(FString::Printf(TEXT("set-up: the Axe deals something (%.2f)"), Weapon), Weapon > 0.0f))
	{
		return false;
	}
	Guard.System->NoteBlocked(nullptr, Weapon * 0.5f);
	TestEqual(TEXT("control: a block before the cast stores nothing"), Guard.System->BlockedDamageForNextAttackStored(),
			  0.0f);

	UCataclysmSelfBuffSkill* Braced = Guard.GrantBuff(BracedGuardCell, TEXT("Braced Guard"));
	if (!TestTrue(TEXT("Braced Guard is cast"), Guard.Use(Braced)))
	{
		return false;
	}
	TestEqual(TEXT("its block chance line carries 100 flat"),
			  WarSkillsBuffFigureOnLine(Guard, TEXT("block_chance"), ECataclysmStatBucket::Flat), 100.0f, 0.001f);
	TestTrue(TEXT("so block chance is at least 100"),
			 Guard.Read(UCataclysmCombatAttributeSet::GetBlockChanceAttribute()) >= 100.0f);
	TestEqual(TEXT("its ceiling is twice weapon damage"), Braced->StoreCeiling(), Weapon * 2.0f, 0.01f);
	Guard.System->NoteBlocked(nullptr, Weapon * 0.5f);
	TestEqual(TEXT("a block of half a weapon's damage stores half"), Guard.System->BlockedDamageForNextAttackStored(),
			  Weapon * 0.5f, 0.01f);
	Guard.System->NoteBlocked(nullptr, Weapon * 0.7f);
	TestEqual(TEXT("a second of 0.7 makes 1.2"), Guard.System->BlockedDamageForNextAttackStored(), Weapon * 1.2f, 0.01f);
	Guard.System->NoteBlocked(nullptr, Weapon * 10.0f);
	TestEqual(TEXT("a block of ten times is held to twice weapon damage"),
			  Guard.System->BlockedDamageForNextAttackStored(), Weapon * 2.0f, 0.01f);

	Guard.System->CancelAbilityHandle(Braced->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Braced->IsActive());
	TestEqual(TEXT("and the store is still held"), Guard.System->BlockedDamageForNextAttackStored(), Weapon * 2.0f, 0.01f);
	TestEqual(TEXT("the next hit spends the whole of it"), Guard.System->SpendStoredAbsorbedDamage(1.0f), Weapon * 2.0f,
			  0.01f);
	TestEqual(TEXT("and nothing is left"), Guard.System->BlockedDamageForNextAttackStored(), 0.0f);
	Guard.System->NoteBlocked(nullptr, Weapon * 0.5f);
	TestEqual(TEXT("a block after the buff stores nothing"), Guard.System->BlockedDamageForNextAttackStored(), 0.0f);
	TestEqual(TEXT("so the hit after spends nothing"), Guard.System->SpendStoredAbsorbedDamage(1.0f), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsUnchainedFuryTest,
	"Cataclysm.WarSkills.UnchainedFuryAddsATenthOfMaximumHealthToEveryHitRollsItsBleedAndRefusesItsThreeKinds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two fighters with 100000 maximum health and a weapon of 100, one under Unchained Fury's own cell. Each strikes a
 * creature for 100% of its weapon. THE CONTROL IS THE PLAIN FIGHTER'S CREATURE: the raging fighter's creature loses the
 * control's loss plus 10000 (10% of 100000) times the same mitigation, so the extra is 100 times the control's loss.
 * Each punch's bleed rolls 50%: with the roll pinned at 49 a fresh creature bleeds, at 51 another does not. The rage
 * refuses a stun, a slow and a displacement and not madness, and refused none before the cast. Cancelled, the bonus is
 * nought and a stun is no longer refused.
 */
bool FCataclysmWarSkillsUnchainedFuryTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SkillAilmentRoll"));
	if (!TestNotNull(TEXT("set-up: the roll's console variable"), Roll))
	{
		return false;
	}
	ON_SCOPE_EXIT { Roll->Set(-1.0f, ECVF_SetByConsole); };
	const float Apart = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Raging(World, FVector::ZeroVector);
	FWarSkillsFighter Plain(World, FVector(0.0f, Apart, 0.0f));
	ACataclysmEnemyCharacter* Struck = WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, 0.0f, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* PlainStruck =
		WarSkillsMonsterAt(World, FVector(2.0f * WarSkillsMetre, Apart, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* Bled = WarSkillsMonsterAt(World, FVector(0.0f, -Apart, 0.0f), NAME_None);
	ACataclysmEnemyCharacter* Spared = WarSkillsMonsterAt(World, FVector(0.0f, -2.0f * Apart, 0.0f), NAME_None);
	if (!TestTrue(TEXT("set-up: two fighters and four creatures"),
				  Raging.IsUsable() && Plain.IsUsable() && Struck && PlainStruck && Bled && Spared))
	{
		return false;
	}
	Raging.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	TestFalse(TEXT("control: before the cast a stun is not refused"), UCataclysmSkillTemplate::IsImmuneTo(Raging.Actor,
																										   TEXT("Stun")));

	UCataclysmSelfBuffSkill* Rage =
		Raging.Grant<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Support, UnchainedFuryCell, TEXT("Unchained Fury"));
	if (!TestTrue(TEXT("Unchained Fury is cast"), Rage && Raging.Use(Rage) && Rage->IsActive()))
	{
		return false;
	}
	const TCHAR* const Refused[] = {TEXT("Stun"), TEXT("Slow"), TEXT("Displacement")};
	for (const TCHAR* Kind : Refused)
	{
		TestTrue(FString::Printf(TEXT("the rage refuses %s"), Kind), UCataclysmSkillTemplate::IsImmuneTo(Raging.Actor, Kind));
	}
	TestFalse(TEXT("control: and not madness"), UCataclysmSkillTemplate::IsImmuneTo(Raging.Actor, TEXT("Madness")));
	TestEqual(TEXT("each hit carries 10% of 100000"), UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(Raging.System),
			  10000.0f, 0.01f);
	TestEqual(TEXT("control: the plain fighter's carry nothing"),
			  UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(Plain.System), 0.0f);

	const FGameplayTagContainer Fist = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Fist, Element.War, Slot.Heavy"));
	UCataclysmSkillEffects::ApplyHit(Raging.Actor, Struck, 100.0f, Fist);
	UCataclysmSkillEffects::ApplyHit(Plain.Actor, PlainStruck, 100.0f, Fist);
	const float Lost = WarSkillsHealthLost(Struck);
	const float PlainLost = WarSkillsHealthLost(PlainStruck);
	if (!TestTrue(FString::Printf(TEXT("set-up: the plain blow takes something (%.2f)"), PlainLost), PlainLost > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the raging blow's extra is 100 times the plain blow's loss"), (Lost - PlainLost) / PlainLost, 100.0f,
			  0.5f);

	Roll->Set(49.0f, ECVF_SetByConsole);
	Rage->NoteBlowLanded(Bled, Bled->GetActorLocation());
	TestTrue(TEXT("with the roll at 49 the punch lays a bleed"), WarSkillsBleedPerSecond(Bled) > 0.0f);
	Roll->Set(51.0f, ECVF_SetByConsole);
	Rage->NoteBlowLanded(Spared, Spared->GetActorLocation());
	TestEqual(TEXT("with the roll at 51 it lays none"), WarSkillsBleedPerSecond(Spared), 0.0f);

	Raging.System->CancelAbilityHandle(Rage->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled, it has ended"), Rage->IsActive());
	TestEqual(TEXT("and a hit carries nothing more"), UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(Raging.System),
			  0.0f);
	TestFalse(TEXT("and a stun is not refused"), UCataclysmSkillTemplate::IsImmuneTo(Raging.Actor, TEXT("Stun")));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsUnchainedFuryRefusalsTest,
	"Cataclysm.WarSkills.UnchainedFuryAddsNothingToATickToAShareStruckAtAnAllyOrToAUseCastByAnother",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE THREE KINDS OF HIT `UCataclysmSkillEffects::ApplyHit` REFUSES UNCHAINED FURY'S BONUS, each struck once by a fighter
 * under the rage and once by a plain one, on targets of their own: (1) a damage-over-time tick; (2) a share of an area
 * skill's blow struck at an ally, marked by `UCataclysmAreaShareOnAllies::MarkAsShare`, as every share in the game is;
 * and (3) a use cast in the fighter's name by another (`FCataclysmHitDelivery::CastBy`). Each sends and takes exactly
 * what the plain fighter's same hit does. THE CONTROL, struck first, is an ordinary blow: the raging fighter's sends
 * 10000 (10% of its 100000 maximum health) more than the plain one's, so a refusal is not a bonus that never applies.
 *
 * THE DELIVERIES ARE BUILT HERE, a judgement of the writing session: no tick in the game reaches `ApplyHit` (every one
 * is dealt through `ApplyDirectDamage`), and the real callers of the other two (`ShareTheBlowWithAllies`, which is
 * protected, and a gadget's or a trap's cast) need a player and its machines. Each flag is set as those callers set it.
 */
bool FCataclysmWarSkillsUnchainedFuryRefusalsTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Apart = 40.0f * WarSkillsMetre;
	const FVector RagingHome = FVector::ZeroVector;
	const FVector PlainHome(0.0f, Apart, 0.0f);
	FWarSkillsFighter Raging(World, RagingHome);
	FWarSkillsFighter Plain(World, PlainHome);

	// EACH CHECK STRIKES A TARGET OF ITS OWN, at the same place beside each fighter, so the two blows of one check meet
	// the same distance and the same defences. The control (0), the tick (1) and the use cast by another (2) strike a
	// creature each; the share (3) strikes an ally of each fighter's.
	const FVector Beside[] = {FVector(2.0f * WarSkillsMetre, 0.0f, 0.0f), FVector(0.0f, 2.0f * WarSkillsMetre, 0.0f),
							  FVector(-2.0f * WarSkillsMetre, 0.0f, 0.0f), FVector(0.0f, -2.0f * WarSkillsMetre, 0.0f)};
	ACataclysmEnemyCharacter* RagingsCreature[3] = {};
	ACataclysmEnemyCharacter* PlainsCreature[3] = {};
	bool bCreaturesMade = true;
	for (int32 Check = 0; Check < 3; ++Check)
	{
		RagingsCreature[Check] = WarSkillsMonsterAt(World, RagingHome + Beside[Check], NAME_None);
		PlainsCreature[Check] = WarSkillsMonsterAt(World, PlainHome + Beside[Check], NAME_None);
		bCreaturesMade = bCreaturesMade && RagingsCreature[Check] && PlainsCreature[Check];
	}
	FWarSkillsFighter RagingsAlly(World, RagingHome + Beside[3]);
	FWarSkillsFighter PlainsAlly(World, PlainHome + Beside[3]);
	AActor* Another = World->SpawnActor<AActor>(FVector(0.0f, -Apart, 0.0f), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: two fighters, six creatures, two allies and the other caster"),
				  Raging.IsUsable() && Plain.IsUsable() && bCreaturesMade && RagingsAlly.IsUsable()
					  && PlainsAlly.IsUsable() && Another))
	{
		return false;
	}
	Raging.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	RagingsAlly.Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	RagingsAlly.Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
	PlainsAlly.Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	PlainsAlly.Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);

	UCataclysmSelfBuffSkill* Rage =
		Raging.Grant<UCataclysmSelfBuffSkill>(ECataclysmAbilitySlot::Support, UnchainedFuryCell, TEXT("Unchained Fury"));
	if (!TestTrue(TEXT("Unchained Fury is cast"), Rage && Raging.Use(Rage) && Rage->IsActive()))
	{
		return false;
	}
	TestEqual(TEXT("set-up: each hit of the raging fighter's carries 10% of 100000"),
			  UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(Raging.System), 10000.0f, 0.01f);

	const FGameplayTagContainer Fist = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Fist, Element.War, Slot.Heavy"));
	const auto Strike = [&Fist](const FWarSkillsFighter& Fighter, AActor* Target, const FCataclysmHitDelivery& Delivery)
	{
		return UCataclysmSkillEffects::ApplyHit(Fighter.Actor, Target, 100.0f, Fist, Delivery);
	};
	// ONE KIND'S TWO BLOWS, the raging fighter's and the plain one's: the same figure sent and the same health taken.
	const auto NoBonusFor = [this](const TCHAR* Kind, float RagingSent, float PlainSent, float RagingLost,
								   float PlainLost)
	{
		if (!TestTrue(FString::Printf(TEXT("set-up: the plain fighter's %s sends and takes something (%.2f sent, %.2f "
										   "taken)"), Kind, PlainSent, PlainLost),
					  PlainSent > 0.0f && PlainLost > 0.0f))
		{
			return;
		}
		TestEqual(*FString::Printf(TEXT("%s from the raging fighter sends what the plain fighter's sends (%.2f against "
									   "%.2f)"), Kind, RagingSent, PlainSent),
				  RagingSent, PlainSent, 0.01f);
		TestEqual(*FString::Printf(TEXT("and %s from the raging fighter takes what the plain fighter's takes (%.2f "
									   "against %.2f)"), Kind, RagingLost, PlainLost),
				  RagingLost, PlainLost, 0.01f);
	};

	// THE CONTROL: AN ORDINARY BLOW CARRIES THE BONUS.
	const FCataclysmHitDelivery Ordinary;
	const float RagingSent = Strike(Raging, RagingsCreature[0], Ordinary);
	const float PlainSent = Strike(Plain, PlainsCreature[0], Ordinary);
	const float RagingLost = WarSkillsHealthLost(RagingsCreature[0]);
	const float PlainLost = WarSkillsHealthLost(PlainsCreature[0]);
	if (!TestTrue(FString::Printf(TEXT("set-up: the plain ordinary blow sends and takes something (%.2f sent, %.2f "
									   "taken)"), PlainSent, PlainLost),
				  PlainSent > 0.0f && PlainLost > 0.0f))
	{
		return false;
	}
	TestEqual(*FString::Printf(TEXT("control: the raging ordinary blow sends 10000 more than the plain one (%.2f against "
								   "%.2f)"), RagingSent, PlainSent),
			  RagingSent - PlainSent, 10000.0f, 0.5f);
	TestEqual(*FString::Printf(TEXT("control: and its extra loss is 100 times the plain blow's (%.2f against %.2f)"),
							  RagingLost, PlainLost),
			  (RagingLost - PlainLost) / PlainLost, 100.0f, 0.5f);

	// (1) A TICK.
	FCataclysmHitDelivery Tick;
	Tick.bIsDamageOverTime = true;
	const float RagingTickSent = Strike(Raging, RagingsCreature[1], Tick);
	const float PlainTickSent = Strike(Plain, PlainsCreature[1], Tick);
	NoBonusFor(TEXT("a tick"), RagingTickSent, PlainTickSent, WarSkillsHealthLost(RagingsCreature[1]),
			   WarSkillsHealthLost(PlainsCreature[1]));

	// (2) A SHARE OF AN AREA SKILL'S BLOW STRUCK AT AN ALLY, half the blow.
	FCataclysmHitDelivery Share;
	UCataclysmAreaShareOnAllies::MarkAsShare(Share, 50.0f);
	const float RagingShareSent = Strike(Raging, RagingsAlly.Actor, Share);
	const float PlainShareSent = Strike(Plain, PlainsAlly.Actor, Share);
	NoBonusFor(TEXT("a share struck at an ally"), RagingShareSent, PlainShareSent, 100000.0f - RagingsAlly.Health(),
			   100000.0f - PlainsAlly.Health());
	TestEqual(*FString::Printf(TEXT("and the share is half the plain ordinary blow (%.2f against %.2f)"), PlainShareSent,
							  PlainSent),
			  PlainShareSent, PlainSent * 0.5f, 0.01f);

	// (3) A USE CAST IN THE FIGHTER'S NAME BY ANOTHER.
	FCataclysmHitDelivery CastByAnother;
	CastByAnother.CastBy = Another;
	const float RagingCastSent = Strike(Raging, RagingsCreature[2], CastByAnother);
	const float PlainCastSent = Strike(Plain, PlainsCreature[2], CastByAnother);
	NoBonusFor(TEXT("a use cast by another"), RagingCastSent, PlainCastSent, WarSkillsHealthLost(RagingsCreature[2]),
			   WarSkillsHealthLost(PlainsCreature[2]));

	// AND THE RAGE STILL RAN THROUGH ALL THREE, so none was refused because it had ended.
	TestTrue(TEXT("the rage is still running after the three"), Rage->IsActive());
	TestEqual(TEXT("and each hit of the raging fighter's still carries 10000"),
			  UCataclysmSelfBuffSkill::HitBonusOfMaximumHealthFor(Raging.System), 10000.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// Slice WS4c (issue #2972, 2026-11-29): Skull Splitter, Vanishing Trap, Death by a Thousand Cuts and Bladestorm, with the
// WS4 plan's pieces P9 and P15 to P20.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * THE FOUR CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_Axe_Ultimate`, `War_Dagger_Movement`,
	 * `War_Dagger_Ultimate` and `War_Sword_Ultimate`. `tools/tests/test_war_skills_ws4c.py` compares each with the
	 * generated table's, because these tests read the cell and not the DataTable asset.
	 */
	const TCHAR* const SkullSplitterCell =
		TEXT("ChargeTime=0.5; Radius=2.5; Angle=60; MaxTargets=1; OnDeath=Gore; OnDeathAilment=Bleed; "
			 "OnDeathAilmentMagnitude=15; OnDeathRange=5");
	const TCHAR* const VanishingTrapCell =
		TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; DepartureTrapNeedsEnemyWithin=1.5; TrapBlastRadius=1; "
			 "TriggerRadius=1.5; ArmingSeconds=0; TrapLifeSeconds=4; TrapStrikesEach=1; TrapAilment=Bleed");
	const TCHAR* const DeathByAThousandCutsCell =
		TEXT("Duration=5; Grants=evasion:increased:30; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; "
			 "ArmingSeconds=0.5; TrapAilment=Bleed; TrapAilmentMagnitude=2; TrapMagnitudeWhileBuffRuns=1; "
			 "TrapsGoOffAtEnd=1");
	const TCHAR* const BladestormCell =
		TEXT("Radius=3; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; ArmourRemoved=20; ArmourRemovedDuration=6; "
			 "ArmourRemovedCap=5");

	/** The tags of the two Dagger rows, from the same file. */
	const TCHAR* const VanishingTrapTags =
		TEXT("Item.Weapon.Dagger, Element.War, Keyword.DoT.Bleed, Type.Trap, Slot.Movement");
	const TCHAR* const DeathByAThousandCutsTags =
		TEXT("Item.Weapon.Dagger, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, Stat.Defense.Evasion, Type.Trap, "
			 "Slot.Ultimate");

	/** `WarSkillsStillMonsterAt` with its health set to `Health`, its maximum left at 100000. */
	ACataclysmEnemyCharacter* WarSkillsStillMonsterWithHealth(UWorld* World, const FVector& At, float Health)
	{
		ACataclysmEnemyCharacter* Made = WarSkillsStillMonsterAt(World, At);
		if (Made && Made->GetAbilitySystemComponent())
		{
			Made->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
																	   Health);
		}
		return Made;
	}

	/**
	 * Move `World`'s clock on a twentieth of a second at a time until `Skill` neither holds a swing nor waits for one to
	 * connect, for at most `MostSeconds`, and answer how long that took: THE WAIT MEASURED, NOT ASSUMED, since a held
	 * swing's wind-up comes before its blow.
	 */
	float WarSkillsRunUntilTheSwingLands(UWorld* World, const UCataclysmStrikeSkill* Skill, float MostSeconds)
	{
		const double Began = World->GetTimeSeconds();
		const int32 MostSteps = FMath::CeilToInt(MostSeconds / 0.05f);
		for (int32 Step = 0; Step < MostSteps && (Skill->IsHoldingASwing() || Skill->IsWaitingForTheSwingToConnect());
			 ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return static_cast<float>(World->GetTimeSeconds() - Began);
	}

	/** The point `Metres` further out from `Centre` than `Trap`, along the floor: just outside a ring trap. */
	FVector WarSkillsOutsideARingTrap(const FVector& Centre, const AActor* Trap, float Metres)
	{
		const FVector Out = (Trap->GetActorLocation() - Centre).GetSafeNormal2D();
		return Trap->GetActorLocation() + Out * (Metres * WarSkillsMetre);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWS4cKeysParseTest,
	"Cataclysm.WarSkills.TheWS4cKeysAreReadAndABadValueOrAMissingPartnerIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The four cells read with no error and say what their sentences say: Skull Splitter's 0.5 s wind-up, one target, and a
 * gore of bleed at 15 times within 5 m; Vanishing Trap's 12 m blink, its trap left only past an enemy within 1.5 m,
 * striking each enemy once with a 1 m blast for 4 s, armed at once, laying bleed; Death by a Thousand Cuts' five mines on
 * a 3 m ring, Proximity Mine's 3 m blast and 0.5 s arming, bleed at double while the buff runs and the rest set off at its
 * end; Bladestorm's 20% armour a strike for 6 s to five stacks. `RingTrapPoint` puts the first trap along the facing and
 * spaces five a fifth of a turn apart. Refused, each with the reason: every new key's bad value, and every new key
 * without the partner it needs. THE CONTROL: a cell stating none of them gores nothing, holds no departure trap, leaves
 * no ring and keeps the defaults.
 */
bool FCataclysmWarSkillsWS4cKeysParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	FString Error;
	const FCataclysmSkillShapeParams Split = UCataclysmSkillShapes::ParseParams(SkullSplitterCell, &Error);
	TestTrue(TEXT("Skull Splitter's cell reads with no error"), Split.bValid && Error.IsEmpty());
	TestEqual(TEXT("it winds up for 0.5 seconds"), Split.ChargeTime, 0.5f, 0.001f);
	TestEqual(TEXT("with no floor, so it cannot be let go early"), Split.MinDamagePercent, 0.0f);
	TestEqual(TEXT("against a single target"), Split.MaxTargets, 1);
	TestTrue(TEXT("a kill explodes in gore"), Split.OnDeath.Equals(TEXT("Gore")));
	TestTrue(TEXT("laying bleed"), Split.OnDeathAilment.Equals(TEXT("Bleed")));
	TestEqual(TEXT("at 15 times its normal damage"), Split.OnDeathAilmentMagnitude, 15.0f, 0.001f);
	TestEqual(TEXT("within 5 m"), Split.OnDeathRangeCm, 500.0f, 0.01f);
	TestTrue(TEXT("and the blow itself lays no ailment"), Split.Ailment.IsEmpty());

	const FCataclysmSkillShapeParams Vanish = UCataclysmSkillShapes::ParseParams(VanishingTrapCell, &Error);
	TestTrue(TEXT("Vanishing Trap's cell reads with no error"), Vanish.bValid && Error.IsEmpty());
	TestTrue(TEXT("a blink"), Vanish.MovementMode == ECataclysmMovementMode::Blink);
	TestEqual(TEXT("of 12 m"), Vanish.RangeCm, 1200.0f, 0.01f);
	TestEqual(TEXT("that strikes nobody itself, stating no radius"), Vanish.RadiusCm, 0.0f);
	TestTrue(TEXT("leaving a trap where it set out"), Vanish.bLeavesTrapAtDeparture);
	TestEqual(TEXT("only past an enemy within 1.5 m of its path"), Vanish.DepartureTrapNeedsEnemyWithinCm, 150.0f, 0.01f);
	TestEqual(TEXT("whose blast is 1 m"), Vanish.TrapBlastRadiusCm, 100.0f, 0.01f);
	TestEqual(TEXT("set off within 1.5 m"), Vanish.TrapTriggerRadiusCm, 150.0f, 0.01f);
	TestEqual(TEXT("armed at once"), Vanish.TrapArmingSeconds, 0.0f);
	TestEqual(TEXT("standing 4 seconds"), Vanish.TrapLifeSeconds, 4.0f, 0.001f);
	TestTrue(TEXT("striking each enemy once"), Vanish.bTrapStrikesEach);
	TestTrue(TEXT("and laying bleed"), Vanish.TrapAilment.Equals(TEXT("Bleed")));

	const FCataclysmSkillShapeParams Cuts = UCataclysmSkillShapes::ParseParams(DeathByAThousandCutsCell, &Error);
	TestTrue(TEXT("Death by a Thousand Cuts' cell reads with no error"), Cuts.bValid && Error.IsEmpty());
	TestEqual(TEXT("a frenzy of 5 seconds"), Cuts.Duration, 5.0f, 0.001f);
	TestEqual(TEXT("five mines"), Cuts.LeavesTrapsInARing, 5);
	TestEqual(TEXT("on a ring of 3 m"), Cuts.RingRadiusCm, 300.0f, 0.01f);
	TestTrue(TEXT("which leaves traps"), Cuts.LeavesATrap());
	TestEqual(TEXT("each a 3 m blast"), Cuts.TrapBlastRadiusCm, 300.0f, 0.01f);
	TestEqual(TEXT("armed after 0.5 seconds"), Cuts.TrapArmingSeconds, 0.5f, 0.001f);
	TestTrue(TEXT("laying bleed"), Cuts.TrapAilment.Equals(TEXT("Bleed")));
	TestEqual(TEXT("at double"), Cuts.TrapAilmentMagnitude, 2.0f, 0.001f);
	TestTrue(TEXT("only while the frenzy runs"), Cuts.bTrapMagnitudeWhileBuffRuns);
	TestTrue(TEXT("and the rest go off at its end"), Cuts.bTrapsGoOffAtEnd);
	TestEqual(TEXT("granting one thing"), Cuts.Grants.Num(), 1);

	const FCataclysmSkillShapeParams Storm = UCataclysmSkillShapes::ParseParams(BladestormCell, &Error);
	TestTrue(TEXT("Bladestorm's cell reads with no error"), Storm.bValid && Error.IsEmpty());
	TestEqual(TEXT("each strike removes 20% of armour"), Storm.ArmourRemovedPercent, 20.0f, 0.001f);
	TestEqual(TEXT("for 6 seconds"), Storm.ArmourRemovedSeconds, 6.0f, 0.001f);
	TestEqual(TEXT("up to five stacks, 100%"), Storm.ArmourRemovedCap, 5);

	// THE RING'S POINTS: the first along the facing, five a fifth of a turn apart, all on the radius.
	const FVector Centre(100.0f, 200.0f, 50.0f);
	const FVector First = UCataclysmSelfBuffSkill::RingTrapPoint(Centre, FVector(0.0f, 2.0f, 0.0f), 300.0f, 0, 5);
	TestTrue(FString::Printf(TEXT("the first trap lies 3 m along the facing (%s)"), *First.ToString()),
			 First.Equals(Centre + FVector(0.0f, 300.0f, 0.0f), 0.1f));
	const FVector Second = UCataclysmSelfBuffSkill::RingTrapPoint(Centre, FVector(0.0f, 2.0f, 0.0f), 300.0f, 1, 5);
	TestEqual(TEXT("the second lies on the same radius"), static_cast<float>(FVector::Dist2D(Second, Centre)), 300.0f,
			  0.1f);
	TestEqual(TEXT("a fifth of a turn from the first"), static_cast<float>(FVector::Dist2D(First, Second)),
			  2.0f * 300.0f * FMath::Sin(UE_PI / 5.0f), 0.1f);
	TestTrue(TEXT("a facing of no length is read as +X"),
			 UCataclysmSelfBuffSkill::RingTrapPoint(Centre, FVector::ZeroVector, 300.0f, 0, 5)
				 .Equals(Centre + FVector(300.0f, 0.0f, 0.0f), 0.1f));

	const FCataclysmSkillShapeParams Plain = UCataclysmSkillShapes::ParseParams(TEXT("Radius=2; Angle=360"), &Error);
	TestTrue(TEXT("control: a cell stating none reads"), Plain.bValid && Error.IsEmpty());
	TestTrue(TEXT("control: gores nothing"), Plain.OnDeathAilment.IsEmpty());
	TestEqual(TEXT("control: holds no departure trap"), Plain.DepartureTrapNeedsEnemyWithinCm, 0.0f);
	TestEqual(TEXT("control: leaves no ring"), Plain.LeavesTrapsInARing, 0);
	TestFalse(TEXT("control: and leaves no trap"), Plain.LeavesATrap());
	TestFalse(TEXT("control: strikes each enemy as any trap does"), Plain.bTrapStrikesEach);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	// EVERY NEW KEY'S BAD VALUE.
	Refuses(TEXT("Radius=1; Angle=60; OnDeath=Gore; OnDeathAilment=Nothing; OnDeathRange=5"),
			TEXT("OnDeathAilment=Nothing names no ailment"));
	Refuses(TEXT("Radius=1; Angle=60; OnDeath=Gore; OnDeathAilment=Bleed; OnDeathAilmentMagnitude=0; OnDeathRange=5"),
			TEXT("OnDeathAilmentMagnitude=0 must be above nought"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; DepartureTrapNeedsEnemyWithin=0"),
			TEXT("DepartureTrapNeedsEnemyWithin=0 must be above nought"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; TrapLifeSeconds=0"),
			TEXT("TrapLifeSeconds=0 must be above nought"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; TrapLifeSeconds=4; TrapStrikesEach=2"),
			TEXT("TrapStrikesEach=2 must be 1"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; TrapAilment=Nothing"),
			TEXT("TrapAilment=Nothing names no ailment"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; TrapAilment=Bleed; "
				 "TrapAilmentMagnitude=-1"),
			TEXT("TrapAilmentMagnitude=-1 must be above nought"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=1; RingRadius=3; TrapBlastRadius=3"),
			TEXT("LeavesTrapsInARing=1 must be a whole number of 2 or more"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=2.5; RingRadius=3; TrapBlastRadius=3"),
			TEXT("LeavesTrapsInARing=2.5 must be a whole number of 2 or more"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=5; RingRadius=0; TrapBlastRadius=3"),
			TEXT("RingRadius=0 must be above nought"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; TrapMagnitudeWhileBuffRuns=0"),
			TEXT("TrapMagnitudeWhileBuffRuns=0 must be 1"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; TrapsGoOffAtEnd=2"),
			TEXT("TrapsGoOffAtEnd=2 must be 1"));
	// EVERY NEW KEY WITHOUT ITS PARTNER.
	Refuses(TEXT("Radius=1; Angle=60; OnDeath=Gore; OnDeathRange=5"), TEXT("OnDeath=Gore needs an OnDeathAilment"));
	Refuses(TEXT("Radius=1; Angle=60; OnDeath=Gore; OnDeathAilment=Bleed"), TEXT("OnDeath=Gore needs an OnDeathAilment"));
	Refuses(TEXT("Radius=1; Angle=60; OnDeathAilment=Bleed"), TEXT("OnDeathAilment needs OnDeath=Gore"));
	Refuses(TEXT("Radius=1; Angle=60; OnDeathAilmentMagnitude=15"), TEXT("OnDeathAilmentMagnitude needs an OnDeathAilment"));
	Refuses(TEXT("Mode=Blink; Range=12; DepartureTrapNeedsEnemyWithin=1.5"),
			TEXT("DepartureTrapNeedsEnemyWithin needs LeavesTrapAtDeparture=1"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; TrapLifeSeconds=4"), TEXT("need a trap the row leaves"));
	Refuses(TEXT("Mode=Leap; Range=10; Radius=1; TrapAilment=Bleed"), TEXT("need a trap the row leaves"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; TrapStrikesEach=1"),
			TEXT("TrapStrikesEach needs a TrapLifeSeconds"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; TrapBlastRadius=1; TrapAilmentMagnitude=2"),
			TEXT("TrapAilmentMagnitude needs a TrapAilment"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=5; TrapBlastRadius=3"), TEXT("LeavesTrapsInARing needs a RingRadius"));
	Refuses(TEXT("Duration=5; RingRadius=3"), TEXT("RingRadius needs LeavesTrapsInARing"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=5; RingRadius=3"), TEXT("needs a TrapBlastRadius above nought"));
	Refuses(TEXT("Mode=Blink; Range=12; LeavesTrapAtDeparture=1; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=1"),
			TEXT("LeavesTrapsInARing is a self buff's"));
	Refuses(TEXT("Duration=5; TrapsGoOffAtEnd=1"), TEXT("need LeavesTrapsInARing"));
	Refuses(TEXT("Duration=5; TrapMagnitudeWhileBuffRuns=1"), TEXT("need LeavesTrapsInARing"));
	Refuses(TEXT("Duration=5; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; TrapMagnitudeWhileBuffRuns=1"),
			TEXT("TrapMagnitudeWhileBuffRuns needs a TrapAilmentMagnitude"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSkullSplitterGoreTest,
	"Cataclysm.WarSkills.SkullSplittersKillingBlowBleedsTheEnemiesWithinFiveMetresAtFifteenTimesAndNotTheCorpse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The WS4 plan's section 3, assertions (a) and (d), as the coordinating session ruled the test plan on 2026-11-29. A
 * fighter swings Skull Splitter's own cell at a creature 1.5 m ahead left at 1 health. NOTHING LANDS AT THE PRESS: the
 * swing is held, the target untouched; the clock is run until the swing lands, and THE WAIT IS MEASURED, about 0.5 s.
 * The blow kills its target. Two enemies 3 m and 4.5 m from it, outside the blow's 2.5 m, now bleed at 15 times what a
 * plain bleed of the same rig deals a second (THE CONTROL: a second fighter 60 m off swings
 * `Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed` at a full-health creature, a bleed at its normal damage). An enemy
 * 6 m from the dead target bleeds not at all. The dead target carries no bleed: excluded by name (d). NOT ASSERTED: that
 * the killed target carries the blow's bleed, which the order of one blow rules out (the plan's section 3).
 */
bool FCataclysmWarSkillsSkullSplitterGoreTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 60.0f * WarSkillsMetre;
	FWarSkillsFighter Splitter(World, FVector::ZeroVector);
	FWarSkillsFighter Plain(World, FVector(0.0f, ControlY, 0.0f));
	const FVector TargetAt(1.5f * WarSkillsMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Target = WarSkillsStillMonsterWithHealth(World, TargetAt, 1.0f);
	ACataclysmEnemyCharacter* AtThree = WarSkillsStillMonsterAt(World, TargetAt + FVector(0.0f, 3.0f * WarSkillsMetre, 0.0f));
	ACataclysmEnemyCharacter* AtFourAndAHalf =
		WarSkillsStillMonsterAt(World, TargetAt + FVector(0.0f, -4.5f * WarSkillsMetre, 0.0f));
	ACataclysmEnemyCharacter* AtSix = WarSkillsStillMonsterAt(World, TargetAt + FVector(6.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* PlainTarget = WarSkillsStillMonsterAt(World, TargetAt + FVector(0.0f, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: two fighters and five creatures"),
				  Splitter.IsUsable() && Plain.IsUsable() && Target && AtThree && AtFourAndAHalf && AtSix && PlainTarget))
	{
		return false;
	}
	Splitter.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	Plain.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	// ON THE HEAVY KEY, here and in the WS4c strikes below: a fighter holds no Fervour for an Ultimate's cost, and the key
	// changes only the slot's default damage figure, which no assertion reads (both blows here share it).
	UCataclysmStrikeSkill* Split =
		Splitter.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SkullSplitterCell, TEXT("Skull Splitter"));
	UCataclysmStrikeSkill* PlainStrike = Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed"), TEXT("A Plain Bleeding Blow"));
	if (!TestTrue(TEXT("set-up: both strikes granted"), Split && PlainStrike))
	{
		return false;
	}

	TestTrue(TEXT("Skull Splitter is swung"), Splitter.Use(Split));
	TestTrue(TEXT("at the press it winds up"), Split->IsHoldingASwing());
	TestFalse(TEXT("and nothing has landed yet"), UCataclysmSkillEffects::IsDead(Target));
	const float Waited = WarSkillsRunUntilTheSwingLands(World, Split, 2.0f);
	TestTrue(FString::Printf(TEXT("the blow lands after the 0.5 s wind-up (%.2f s)"), Waited),
			 Waited >= 0.45f && Waited <= 0.65f);
	TestTrue(TEXT("the blow killed its target"), UCataclysmSkillEffects::IsDead(Target));

	TestTrue(TEXT("control: the plain blow is swung"), Plain.Use(PlainStrike));
	WarSkillsRunUntilTheSwingLands(World, PlainStrike, 2.0f);
	const float Normal = WarSkillsBleedPerSecond(PlainTarget);
	if (!TestTrue(FString::Printf(TEXT("control: a plain bleed deals %.3f a second"), Normal), Normal > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the enemy 3 m from the dead target bleeds at 15 times"), WarSkillsBleedPerSecond(AtThree),
			  Normal * 15.0f, Normal * 0.15f);
	TestEqual(TEXT("and the one 4.5 m from it"), WarSkillsBleedPerSecond(AtFourAndAHalf), Normal * 15.0f, Normal * 0.15f);
	TestEqual(TEXT("the enemy 6 m from it does not bleed"), WarSkillsBleedPerSecond(AtSix), 0.0f);
	TestEqual(TEXT("the gore deals no damage of its own to an enemy it bleeds"), WarSkillsHealthLost(AtThree), 0.0f, 0.01f);
	TestEqual(TEXT("the dead target is not among those bled"), WarSkillsBleedPerSecond(Target), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSkullSplitterSurvivorTest,
	"Cataclysm.WarSkills.ASkullSplitterBlowThatDoesNotKillExplodesNothingAndBleedsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Assertion (b) of the plan's section 3. Skull Splitter's own cell swung at a creature at full health, 1.5 m ahead: the
 * swing lands (the target is hurt) and the target lives. It carries no bleed -- the row states no `Ailment` -- and an
 * enemy 3 m from it, inside the gore's 5 m, bleeds not at all.
 */
bool FCataclysmWarSkillsSkullSplitterSurvivorTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsFighter Splitter(World, FVector::ZeroVector);
	const FVector TargetAt(1.5f * WarSkillsMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Target = WarSkillsStillMonsterAt(World, TargetAt);
	ACataclysmEnemyCharacter* Near = WarSkillsStillMonsterAt(World, TargetAt + FVector(0.0f, 3.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: a fighter and two creatures"), Splitter.IsUsable() && Target && Near))
	{
		return false;
	}
	Splitter.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	UCataclysmStrikeSkill* Split =
		Splitter.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SkullSplitterCell, TEXT("Skull Splitter"));
	if (!TestNotNull(TEXT("set-up: Skull Splitter granted"), Split))
	{
		return false;
	}
	TestTrue(TEXT("Skull Splitter is swung"), Splitter.Use(Split));
	const float Waited = WarSkillsRunUntilTheSwingLands(World, Split, 2.0f);
	TestTrue(FString::Printf(TEXT("set-up: the swing landed (%.2f s)"), Waited), !Split->IsHoldingASwing());
	TestTrue(FString::Printf(TEXT("the target is hurt (%.1f)"), WarSkillsHealthLost(Target)),
			 WarSkillsHealthLost(Target) > 0.0f);
	TestFalse(TEXT("and lives"), UCataclysmSkillEffects::IsDead(Target));
	TestEqual(TEXT("it carries no bleed: the blow states none"), WarSkillsBleedPerSecond(Target), 0.0f);
	TestEqual(TEXT("and nothing near it was bled: no gore without a kill"), WarSkillsBleedPerSecond(Near), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSkullSplitterNoChainTest,
	"Cataclysm.WarSkills.AnEnemyTheGoresBleedKillsSetsOffNoSecondGore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Assertion (c) of the plan's section 3. Skull Splitter kills a creature left at 1 health; a second creature 4 m from it,
 * also at 1 health, is bled by the gore. A third stands 7.5 m from the dead target -- outside the first gore -- and 3.5 m
 * from the second. The clock is run until the bleed kills the second where it stands, the wait bounded and measured. Its
 * killing blow is a TICK, which the killing-blow lookup passes over,
 * so the third creature is never bled: no second gore. THE SET-UP CONTROLS: the third carried no bleed before, and the
 * second did die.
 */
bool FCataclysmWarSkillsSkullSplitterNoChainTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsFighter Splitter(World, FVector::ZeroVector);
	const FVector TargetAt(1.5f * WarSkillsMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Target = WarSkillsStillMonsterWithHealth(World, TargetAt, 1.0f);
	ACataclysmEnemyCharacter* Bled =
		WarSkillsStillMonsterWithHealth(World, TargetAt + FVector(0.0f, 4.0f * WarSkillsMetre, 0.0f), 1.0f);
	ACataclysmEnemyCharacter* Beyond = WarSkillsStillMonsterAt(World, TargetAt + FVector(0.0f, 7.5f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: a fighter and three creatures"), Splitter.IsUsable() && Target && Bled && Beyond))
	{
		return false;
	}
	Splitter.Set(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);
	UCataclysmStrikeSkill* Split =
		Splitter.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SkullSplitterCell, TEXT("Skull Splitter"));
	if (!TestNotNull(TEXT("set-up: Skull Splitter granted"), Split))
	{
		return false;
	}
	TestTrue(TEXT("Skull Splitter is swung"), Splitter.Use(Split));
	WarSkillsRunUntilTheSwingLands(World, Split, 2.0f);
	if (!TestTrue(TEXT("set-up: the blow killed its target"), UCataclysmSkillEffects::IsDead(Target))
		|| !TestTrue(TEXT("set-up: the gore bled the creature 4 m off"), WarSkillsBleedPerSecond(Bled) > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the creature 7.5 m off, outside the first gore, does not bleed"),
			  WarSkillsBleedPerSecond(Beyond), 0.0f);

	const double Began = World->GetTimeSeconds();
	for (int32 Step = 0; Step < 60 && !UCataclysmSkillEffects::IsDead(Bled); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f, 0.05f);
	}
	const float Took = static_cast<float>(World->GetTimeSeconds() - Began);
	if (!TestTrue(FString::Printf(TEXT("set-up: the gore's bleed killed the creature (%.2f s)"), Took),
				  UCataclysmSkillEffects::IsDead(Bled)))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("set-up: the third creature was within 5 m of where it fell (%.0f cm)"),
							 FVector::Dist2D(Bled->GetActorLocation(), Beyond->GetActorLocation())),
			 FVector::Dist2D(Bled->GetActorLocation(), Beyond->GetActorLocation()) < 4.9f * WarSkillsMetre);
	TestEqual(TEXT("a death by the gore's bleed sets off no second gore: the third creature does not bleed"),
			  WarSkillsBleedPerSecond(Beyond), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsVanishingTrapPathTest,
	"Cataclysm.WarSkills.VanishingTrapLeavesItsTrapOnlyWhenTheBlinkPassedAnEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * P15, the coordinating session's ruled reading of "through or past an enemy": an enemy within 1.5 m of the line from
 * departure to arrival. Three players blink Vanishing Trap's own cell 10 m east, each on its own lane. The first passes
 * an enemy standing 1.2 m to the side of its path, half way (clear of the blink's sweep, inside the 1.5 m): it arrives about 10 m east, and one trap stands where it set
 * out. THE CONTROLS: the second passes an enemy 2 m to the side of its path and leaves no trap; the third passes nobody
 * and leaves none. Nobody is hurt by the blink itself: it states no radius.
 */
bool FCataclysmWarSkillsVanishingTrapPathTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Passing(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Wide(World, FVector(0.0f, 40.0f * WarSkillsMetre, 0.0f));
	FWarSkillsRowTrapper Alone(World, FVector(0.0f, 80.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: three players"), Passing.IsUsable() && Wide.IsUsable() && Alone.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Beside =
		WarSkillsStillMonsterAt(World, Passing.East(5.0f) + FVector(0.0f, 1.2f * WarSkillsMetre, 0.0f));
	ACataclysmEnemyCharacter* TooFar =
		WarSkillsStillMonsterAt(World, Wide.East(5.0f) + FVector(0.0f, 2.0f * WarSkillsMetre, 0.0f));
	UCataclysmMovementSkill* Vanish = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Passing.System, Passing.Character, ECataclysmAbilitySlot::Movement, VanishingTrapCell, TEXT("Vanishing Trap"),
		VanishingTrapTags);
	UCataclysmMovementSkill* WideVanish = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Wide.System, Wide.Character, ECataclysmAbilitySlot::Movement, VanishingTrapCell, TEXT("Vanishing Trap"),
		VanishingTrapTags);
	UCataclysmMovementSkill* AloneVanish = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Alone.System, Alone.Character, ECataclysmAbilitySlot::Movement, VanishingTrapCell, TEXT("Vanishing Trap"),
		VanishingTrapTags);
	if (!TestTrue(TEXT("set-up: two enemies and three blinks"), Beside && TooFar && Vanish && WideVanish && AloneVanish))
	{
		return false;
	}

	const FVector Start = Passing.Character->GetActorLocation();
	TestTrue(TEXT("the first blink is used"), WarSkillsUseAimedAt(Passing.System, Vanish, Passing.East(10.0f)));
	TestTrue(FString::Printf(TEXT("it arrived about 10 m east (%.0f cm)"),
							 FVector::Dist2D(Start, Passing.Character->GetActorLocation())),
			 FVector::Dist2D(Start, Passing.Character->GetActorLocation()) > 9.0f * WarSkillsMetre);
	const TArray<ACataclysmMinion*> Left = ACataclysmMinion::SkillTrapsOf(Passing.Character);
	if (TestEqual(TEXT("past an enemy 1.2 m from its path, one trap stands"), Left.Num(), 1))
	{
		TestTrue(TEXT("the one the blink records"), Vanish->DepartureTrapLeft.Get() == Left[0]);
		TestTrue(FString::Printf(TEXT("where it set out (%.0f cm off)"), FVector::Dist2D(Left[0]->GetActorLocation(), Start)),
				 FVector::Dist2D(Left[0]->GetActorLocation(), Start) < 50.0f);
	}
	TestEqual(TEXT("the blink itself struck nobody"), WarSkillsHealthLost(Beside), 0.0f, 0.01f);

	TestTrue(TEXT("control: the second blink is used"), WarSkillsUseAimedAt(Wide.System, WideVanish, Wide.East(10.0f)));
	TestEqual(TEXT("control: past an enemy 2 m from its path, no trap stands"),
			  ACataclysmMinion::SkillTrapsOf(Wide.Character).Num(), 0);
	TestNull(TEXT("control: and none is recorded"), WideVanish->DepartureTrapLeft.Get());

	TestTrue(TEXT("control: the third blink is used"), WarSkillsUseAimedAt(Alone.System, AloneVanish, Alone.East(10.0f)));
	TestEqual(TEXT("control: past nobody, no trap stands"), ACataclysmMinion::SkillTrapsOf(Alone.Character).Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsVanishingTrapStrikesEachTest,
	"Cataclysm.WarSkills.VanishingTrapsTrapStrikesEachEnemyOnceStandsAndIsGoneAtFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * P16 and P17, the coordinating session's ruled readings: the trap stands 4 s from placement and arms at once; each enemy
 * that walks over it is struck once, by a 1 m blast centred on it and capped to it, and the trap stays until its 4 s end.
 * A player blinks Vanishing Trap's own cell past an enemy. The trap left casts a Strike of a 1 m blast, one target, that
 * lays bleed, and is armed at once. Two enemies come within its 1.5 m together: one step strikes BOTH, each hurt and
 * bleeding, and the trap STANDS (THE CONTROL OF THE KEY: an ordinary trap is spent on its first). A second step strikes
 * neither again. A third enemy arriving later is struck too. Then the clock is run until the trap is gone, bounded and
 * measured from the placing: about 4 s, and none of the three was struck again meanwhile.
 */
bool FCataclysmWarSkillsVanishingTrapStrikesEachTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* OnThePath =
		WarSkillsStillMonsterAt(World, Player.East(5.0f) + FVector(0.0f, 1.2f * WarSkillsMetre, 0.0f));
	UCataclysmMovementSkill* Vanish = WarSkillsGrantRowOn<UCataclysmMovementSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Movement, VanishingTrapCell, TEXT("Vanishing Trap"),
		VanishingTrapTags);
	if (!TestTrue(TEXT("set-up: an enemy on the path and the blink"), OnThePath && Vanish))
	{
		return false;
	}
	TestTrue(TEXT("the blink is used"), WarSkillsUseAimedAt(Player.System, Vanish, Player.East(10.0f)));
	const double PlacedAt = World->GetTimeSeconds();
	ACataclysmMinion* Trap = Vanish->DepartureTrapLeft.Get();
	if (!TestNotNull(TEXT("set-up: it left its trap"), Trap))
	{
		return false;
	}
	TestTrue(TEXT("the trap casts a Strike"), Trap->SkillTrapOwnRow.Shape == ECataclysmSkillShape::Strike);
	TestEqual(TEXT("of a 1 m blast"), Trap->SkillTrapOwnRow.Params.RadiusCm, 100.0f, 0.01f);
	TestEqual(TEXT("capped to the one enemy at its centre"), Trap->SkillTrapOwnRow.Params.MaxTargets, 1);
	TestTrue(TEXT("laying bleed"), Trap->SkillTrapOwnRow.Params.Ailment.Equals(TEXT("Bleed")));
	TestEqual(TEXT("at its normal damage"), Trap->SkillTrapOwnRow.Params.AilmentMagnitude, 1.0f, 0.001f);
	TestTrue(TEXT("it strikes each enemy once"), Trap->SkillTrapStrikesEachEnemyOnce());
	TestTrue(TEXT("armed at once"), Trap->bSkillTrapArmed);
	TestEqual(TEXT("set off within 1.5 m"), Trap->SkillTrapBaseTriggerRadiusCm(), 150.0f, 0.01f);
	TestEqual(TEXT("and it has 4 seconds to stand"), Trap->GetLifeSpan(), 4.0f, 0.06f);

	const FVector TrapAt = Trap->GetActorLocation();
	ACataclysmEnemyCharacter* First = WarSkillsStillMonsterAt(World, TrapAt + FVector(0.0f, 60.0f, 0.0f));
	ACataclysmEnemyCharacter* Second = WarSkillsStillMonsterAt(World, TrapAt + FVector(0.0f, -90.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two enemies within its 1.5 m"), First && Second))
	{
		return false;
	}
	TestTrue(TEXT("one step sets it off"), Trap->StepSkillTrap());
	const float FirstLost = WarSkillsHealthLost(First);
	const float SecondLost = WarSkillsHealthLost(Second);
	TestTrue(FString::Printf(TEXT("it struck the first (%.1f)"), FirstLost), FirstLost > 0.0f);
	TestTrue(FString::Printf(TEXT("and the second, in the same step (%.1f)"), SecondLost), SecondLost > 0.0f);
	TestTrue(TEXT("each bleeds"), WarSkillsBleedPerSecond(First) > 0.0f && WarSkillsBleedPerSecond(Second) > 0.0f);
	TestEqual(TEXT("it has struck two"), Trap->SkillTrapEnemiesStruck.Num(), 2);
	TestFalse(TEXT("and it stands"), WarSkillsTrapIsSpent(Trap));

	TestFalse(TEXT("a second step strikes neither again"), Trap->StepSkillTrap());
	TestEqual(TEXT("the first lost nothing more"), WarSkillsHealthLost(First), FirstLost, 0.01f);
	TestEqual(TEXT("nor the second"), WarSkillsHealthLost(Second), SecondLost, 0.01f);

	ACataclysmEnemyCharacter* Third = WarSkillsStillMonsterAt(World, TrapAt + FVector(-80.0f, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a third enemy arriving later"), Third))
	{
		return false;
	}
	TestTrue(TEXT("an enemy arriving later sets it off"), Trap->StepSkillTrap());
	const float ThirdLost = WarSkillsHealthLost(Third);
	TestTrue(FString::Printf(TEXT("and is struck (%.1f)"), ThirdLost), ThirdLost > 0.0f);
	TestEqual(TEXT("it has struck three"), Trap->SkillTrapEnemiesStruck.Num(), 3);

	// THE BLEEDS TAKEN OFF, since they tick on an enemy that stands still (issue #2929) and only the trap's own blows are
	// asked about below. No time has passed since the three were struck, so none has ticked.
	for (ACataclysmEnemyCharacter* One : {First, Second, Third})
	{
		WarSkillsSystemOf(One)->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmDebuffs::BleedTag()));
		TestEqual(TEXT("set-up: it no longer bleeds"), WarSkillsBleedPerSecond(One), 0.0f);
	}

	// THE LIFE, MEASURED: the clock run a twentieth at a time until the trap is gone, at most 7 seconds.
	for (int32 Step = 0; Step < 140 && !WarSkillsTrapIsSpent(Trap); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	const float Stood = static_cast<float>(World->GetTimeSeconds() - PlacedAt);
	TestTrue(TEXT("the trap is gone"), WarSkillsTrapIsSpent(Trap));
	TestTrue(FString::Printf(TEXT("after standing about 4 seconds (%.2f s)"), Stood), Stood >= 3.95f && Stood <= 4.15f);
	TestEqual(TEXT("none was struck again while it stood: the first"), WarSkillsHealthLost(First), FirstLost, 0.01f);
	TestEqual(TEXT("the second"), WarSkillsHealthLost(Second), SecondLost, 0.01f);
	TestEqual(TEXT("the third"), WarSkillsHealthLost(Third), ThirdLost, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsDeathByAThousandCutsRingTest,
	"Cataclysm.WarSkills.DeathByAThousandCutsLeavesFiveMinesInARingWhichBleedAtDoubleDuringTheFrenzyAndNormalAtItsEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * P17 to P20, the coordinating session's ruling on Death by a Thousand Cuts. A player casts its own cell. Five traps
 * stand, each 3 m from the player, evenly spaced (the closest two a fifth of a turn apart, about 3.53 m), each the row's
 * 3 m blast laying bleed at double, arming in 0.5 s. DURING THE FRENZY an enemy just outside the first trap sets it off:
 * it bleeds, and four traps stand. An enemy just outside a third trap carries nothing while the frenzy runs. THE FRENZY
 * ENDS -- cancelled, which is one way it ends (the natural end is the next test), and the clock moved one step, since a
 * cancel's lock puts the set-off on the next tick -- and every trap still standing goes off at once: none stands, the second enemy is hurt and bleeds, and the first enemy's bleed is TWICE the second's.
 */
bool FCataclysmWarSkillsDeathByAThousandCutsRingTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Cuts = WarSkillsGrantRowOn<UCataclysmSelfBuffSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, DeathByAThousandCutsCell,
		TEXT("Death by a Thousand Cuts"), DeathByAThousandCutsTags);
	if (!TestNotNull(TEXT("set-up: the frenzy granted"), Cuts))
	{
		return false;
	}
	TestTrue(TEXT("the frenzy is cast"),
			 Player.System->TryActivateAbility(Cuts->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)
				 && Cuts->IsActive());

	const FVector Home = Player.Character->GetActorLocation();
	TArray<ACataclysmMinion*> Ring;
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Cuts->RingTrapsThisCast)
	{
		if (Each.IsValid())
		{
			Ring.Add(Each.Get());
		}
	}
	if (!TestEqual(TEXT("five traps were left in the ring"), Ring.Num(), 5))
	{
		return false;
	}
	TestEqual(TEXT("all five are the player's traps"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 5);
	for (const ACataclysmMinion* Trap : Ring)
	{
		TestEqual(TEXT("a trap lies 3 m from the player"), static_cast<float>(FVector::Dist2D(Trap->GetActorLocation(), Home)),
				  300.0f, 10.0f);
	}
	TestEqual(TEXT("evenly spaced: the closest two a fifth of a turn apart"), WarSkillsClosestTwo(Ring),
			  2.0f * 300.0f * FMath::Sin(UE_PI / 5.0f), 10.0f);
	const ACataclysmMinion* AnyTrap = Ring[0];
	TestTrue(TEXT("each casts a Strike"), AnyTrap->SkillTrapOwnRow.Shape == ECataclysmSkillShape::Strike);
	TestEqual(TEXT("of a 3 m blast"), AnyTrap->SkillTrapOwnRow.Params.RadiusCm, 300.0f, 0.01f);
	TestTrue(TEXT("laying bleed"), AnyTrap->SkillTrapOwnRow.Params.Ailment.Equals(TEXT("Bleed")));
	TestEqual(TEXT("at double while the frenzy runs"), AnyTrap->SkillTrapOwnRow.Params.AilmentMagnitude, 2.0f, 0.001f);
	TestFalse(TEXT("still arming, its 0.5 s"), AnyTrap->bSkillTrapArmed);

	// DURING THE FRENZY.
	ACataclysmEnemyCharacter* During = WarSkillsStillMonsterAt(World, WarSkillsOutsideARingTrap(Home, Ring[0], 1.0f));
	ACataclysmEnemyCharacter* AtTheEnd = WarSkillsStillMonsterAt(World, WarSkillsOutsideARingTrap(Home, Ring[2], 1.0f));
	if (!TestTrue(TEXT("set-up: two enemies, each outside one trap"), During && AtTheEnd))
	{
		return false;
	}
	Ring[0]->BeginSkillTrapArming(0.0f);
	TestTrue(TEXT("during the frenzy the first trap is set off"), Ring[0]->StepSkillTrap());
	const float Double = WarSkillsBleedPerSecond(During);
	TestTrue(FString::Printf(TEXT("its enemy bleeds (%.3f a second)"), Double), Double > 0.0f);
	TestTrue(TEXT("the trap is spent"), WarSkillsTrapIsSpent(Ring[0]));
	TestEqual(TEXT("four stand"), Cuts->RingTrapsStanding(), 4);
	TestEqual(TEXT("the enemy by the third trap carries nothing yet"), WarSkillsBleedPerSecond(AtTheEnd), 0.0f);

	// THE FRENZY ENDS, BY A CANCEL. A cancel holds the engine's ability-list lock, under which a trap's cast is refused,
	// so the ring goes off together on the next tick (`UCataclysmSelfBuffSkill::EndTheRing`): one twentieth of a second,
	// too short for any mine's 0.5 s arming, so no enemy sets one off in between.
	Player.System->CancelAbilityHandle(Cuts->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("the frenzy has ended"), Cuts->IsActive());
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestEqual(TEXT("every remaining trap went off: none stands"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(),
			  0);
	TestTrue(FString::Printf(TEXT("the enemy by the third trap is hurt (%.1f)"), WarSkillsHealthLost(AtTheEnd)),
			 WarSkillsHealthLost(AtTheEnd) > 0.0f);
	const float Normal = WarSkillsBleedPerSecond(AtTheEnd);
	if (!TestTrue(FString::Printf(TEXT("and bleeds (%.3f a second)"), Normal), Normal > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("a mine set off during the frenzy bled at twice what the mines going off at its end bleed"), Double,
			  Normal * 2.0f, Normal * 0.02f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsDeathByAThousandCutsCancelTest,
	"Cataclysm.WarSkills.DeathByAThousandCutsCancelledSetsOffAllFiveMinesTogetherOnTheNextTick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-11-29 on slice WS4c's judgement: a cancel holds the caster's ability-list
 * lock, under which a trap's cast is refused, so the mines go off together ONE TICK LATER. A player casts Death by a
 * Thousand Cuts' own cell; five traps stand, an enemy just outside each one (each inside only its own trap's 3 m blast).
 * The frenzy is cancelled: straight after, before any tick, all five still stand and no enemy is hurt -- the set-off was
 * put off, not done and not dropped. One step of the clock (a twentieth of a second, too short for any trap's 0.5 s
 * arming, so no enemy sets one off): none stands, and all five enemies are hurt, so each of the five went off.
 */
bool FCataclysmWarSkillsDeathByAThousandCutsCancelTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Cuts = WarSkillsGrantRowOn<UCataclysmSelfBuffSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, DeathByAThousandCutsCell,
		TEXT("Death by a Thousand Cuts"), DeathByAThousandCutsTags);
	if (!TestNotNull(TEXT("set-up: the frenzy granted"), Cuts))
	{
		return false;
	}
	TestTrue(TEXT("the frenzy is cast"),
			 Player.System->TryActivateAbility(Cuts->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)
				 && Cuts->IsActive());

	const FVector Home = Player.Character->GetActorLocation();
	TArray<ACataclysmMinion*> Ring;
	for (const TWeakObjectPtr<ACataclysmMinion>& Each : Cuts->RingTrapsThisCast)
	{
		if (Each.IsValid())
		{
			Ring.Add(Each.Get());
		}
	}
	if (!TestEqual(TEXT("five traps were left in the ring"), Ring.Num(), 5))
	{
		return false;
	}
	TArray<ACataclysmEnemyCharacter*> Beside;
	for (const ACataclysmMinion* Trap : Ring)
	{
		Beside.Add(WarSkillsStillMonsterAt(World, WarSkillsOutsideARingTrap(Home, Trap, 1.0f)));
	}
	for (const ACataclysmEnemyCharacter* Enemy : Beside)
	{
		if (!TestNotNull(TEXT("set-up: an enemy just outside each trap"), Enemy))
		{
			return false;
		}
	}

	Player.System->CancelAbilityHandle(Cuts->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("the frenzy has ended"), Cuts->IsActive());
	TestEqual(TEXT("straight after the cancel, before any tick, all five still stand"),
			  ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 5);
	for (const ACataclysmEnemyCharacter* Enemy : Beside)
	{
		TestEqual(TEXT("and no enemy is hurt yet"), WarSkillsHealthLost(Enemy), 0.0f);
	}

	CataclysmTestWorld::RunClock(World, 0.05f);
	TestEqual(TEXT("on the next tick all five went off: none stands"),
			  ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 0);
	int32 Hurt = 0;
	for (const ACataclysmEnemyCharacter* Enemy : Beside)
	{
		Hurt += WarSkillsHealthLost(Enemy) > 0.0f ? 1 : 0;
	}
	TestEqual(TEXT("and the enemy beside each of the five is hurt"), Hurt, 5);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsDeathByAThousandCutsEndTest,
	"Cataclysm.WarSkills.DeathByAThousandCutsMinesStillStandingGoOffWhenItsFiveSecondsEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * P20 at the frenzy's natural end. A player casts Death by a Thousand Cuts' own cell with nobody near: five traps stand.
 * The clock is run until the frenzy ends, bounded and measured: about 5 s, and the five traps still stood just before
 * (no enemy set any off). As it ends, all five go off where they stand, with no enemy to set them off, and none is left.
 * THE CONTROL OF THE KEY: a second player's same cell without `TrapsGoOffAtEnd=1` keeps its five traps after its frenzy.
 */
bool FCataclysmWarSkillsDeathByAThousandCutsEndTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Other(World, FVector(0.0f, 60.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Player.IsUsable() && Other.IsUsable()))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Cuts = WarSkillsGrantRowOn<UCataclysmSelfBuffSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, DeathByAThousandCutsCell,
		TEXT("Death by a Thousand Cuts"), DeathByAThousandCutsTags);
	UCataclysmSelfBuffSkill* Kept = WarSkillsGrantRowOn<UCataclysmSelfBuffSkill>(
		Other.System, Other.Character, ECataclysmAbilitySlot::Ultimate,
		TEXT("Duration=5; Grants=evasion:increased:30; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; "
			 "ArmingSeconds=0.5; TrapAilment=Bleed; TrapAilmentMagnitude=2; TrapMagnitudeWhileBuffRuns=1"),
		TEXT("A Frenzy Keeping Its Mines"), DeathByAThousandCutsTags);
	if (!TestTrue(TEXT("set-up: both frenzies granted"), Cuts && Kept))
	{
		return false;
	}
	TestTrue(TEXT("the frenzy is cast"),
			 Player.System->TryActivateAbility(Cuts->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)
				 && Cuts->IsActive());
	TestTrue(TEXT("control: the other frenzy is cast"),
			 Other.System->TryActivateAbility(Kept->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)
				 && Kept->IsActive());
	TestEqual(TEXT("five traps stand"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 5);

	// THE FIVE SECONDS, MEASURED: a twentieth at a time until the frenzy ends, at most 7 seconds, the traps counted on
	// the step before it ends.
	const double Began = World->GetTimeSeconds();
	int32 StandingJustBefore = 0;
	for (int32 Step = 0; Step < 140 && Cuts->IsActive(); ++Step)
	{
		StandingJustBefore = Cuts->RingTrapsStanding();
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	const float Lasted = static_cast<float>(World->GetTimeSeconds() - Began);
	TestFalse(TEXT("the frenzy has ended"), Cuts->IsActive());
	TestTrue(FString::Printf(TEXT("after about 5 seconds (%.2f s)"), Lasted), Lasted >= 4.95f && Lasted <= 5.15f);
	TestEqual(TEXT("all five still stood just before it ended"), StandingJustBefore, 5);
	TestEqual(TEXT("as it ended they went off: none is left"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 0);
	TestFalse(TEXT("control: the other frenzy has ended too"), Kept->IsActive());
	TestEqual(TEXT("control of the key: a frenzy without TrapsGoOffAtEnd keeps its five"),
			  ACataclysmMinion::SkillTrapsOf(Other.Character).Num(), 5);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsBladestormTest,
	"Cataclysm.WarSkills.BladestormsStrikesBleedAndEachRemovesTwentyPercentArmourUpToAHundred",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's confirmed sentence: "Each strike applies bleed and removes 20% of the target's armor for 6
 * seconds, up to 100%." A fighter spins Bladestorm's own cell beside a creature 2 m off; the clock is run for 3.5 s, past
 * the 3 s spin, the creature's armour removed read at every step, and the spin has ended. It climbs a strike at a time -- 20, 40, 60 and 80 are
 * each seen -- and stops at 100, never above. The creature bleeds. An enemy 4.5 m off, outside the melee range, is
 * untouched. THE CONTROL OF THE CAP: a second fighter's same spin with no `ArmourRemovedCap` (one stack) leaves its
 * creature at 20.
 */
bool FCataclysmWarSkillsBladestormTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Spinner(World, FVector::ZeroVector);
	FWarSkillsFighter Plain(World, FVector(0.0f, ControlY, 0.0f));
	ACataclysmEnemyCharacter* Spun = WarSkillsStillMonsterAt(World, FVector(2.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OutOfReach = WarSkillsStillMonsterAt(World, FVector(-4.5f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* PlainSpun = WarSkillsStillMonsterAt(World, FVector(2.0f * WarSkillsMetre, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: two fighters and three creatures"),
				  Spinner.IsUsable() && Plain.IsUsable() && Spun && OutOfReach && PlainSpun))
	{
		return false;
	}
	UCataclysmStrikeSkill* Storm =
		Spinner.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, BladestormCell, TEXT("Bladestorm"));
	UCataclysmStrikeSkill* PlainStorm = Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy,
		TEXT("Radius=3; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; ArmourRemoved=20; ArmourRemovedDuration=6"),
		TEXT("A One-Stack Storm"));
	const UCataclysmAbilitySystemComponent* SpunSystem = WarSkillsSystemOf(Spun);
	const UCataclysmAbilitySystemComponent* PlainSpunSystem = WarSkillsSystemOf(PlainSpun);
	if (!TestTrue(TEXT("set-up: both spins granted"), Storm && PlainStorm && SpunSystem && PlainSpunSystem))
	{
		return false;
	}
	TestTrue(TEXT("Bladestorm is spun"), Spinner.Use(Storm));
	TestTrue(TEXT("control: the one-stack spin is spun"), Plain.Use(PlainStorm));

	TSet<int32> Seen;
	float Most = 0.0f;
	// THREE AND A HALF SECONDS, past the 3 s spin, a twentieth at a time, read at every step.
	for (int32 Step = 0; Step < 70; ++Step)
	{
		const float Now = SpunSystem->ArmourRemovedPercentNow();
		Seen.Add(FMath::RoundToInt(Now));
		Most = FMath::Max(Most, Now);
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	Most = FMath::Max(Most, SpunSystem->ArmourRemovedPercentNow());
	Seen.Add(FMath::RoundToInt(SpunSystem->ArmourRemovedPercentNow()));
	TestFalse(TEXT("the spin has ended"), Storm->IsActive());
	for (const int32 Step : {20, 40, 60, 80})
	{
		TestTrue(FString::Printf(TEXT("the armour removed climbed a strike at a time: %d%% was seen"), Step),
				 Seen.Contains(Step));
	}
	TestEqual(TEXT("it stands at 100% as the spin ends"), SpunSystem->ArmourRemovedPercentNow(), 100.0f, 0.01f);
	TestTrue(FString::Printf(TEXT("and never went above (%.1f)"), Most), Most <= 100.0f + 0.01f);
	TestTrue(TEXT("the creature bleeds"), WarSkillsBleedPerSecond(Spun) > 0.0f);
	TestEqual(TEXT("the enemy outside the melee range is untouched"), WarSkillsHealthLost(OutOfReach), 0.0f, 0.01f);
	TestEqual(TEXT("control of the cap: one stack leaves its creature at 20%"),
			  PlainSpunSystem->ArmourRemovedPercentNow(), 20.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// The War weapon skills' slice WS4d (issue #2972, 2026-11-29): Worldbreaker (P21), Smoke Bomb (P14), Shield Wall (P13)
// and Whirlwind of Steel.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/**
	 * THE FOUR CELLS, AS `game/Data/WeaponSkills.csv` HOLDS THEM for `War_Warhammer_Ultimate`, `War_Dagger_Support`,
	 * `War_Shield_Special` and `War_Whip_Ultimate`. `tools/tests/test_war_skills_ws4d.py` compares each with the
	 * generated table's, because these tests read the cell and not the DataTable asset.
	 */
	const TCHAR* const WorldbreakerCell =
		TEXT("Range=8; Radius=8; Speed=0; CastDelay=1.5; HoldsDuringDelay=1; ForcedMovement=Knockdown; "
			 "ForcedMovementDuration=3; ArmourRemoved=100; ArmourRemovedDuration=6; GroundRadius=2; GroundDuration=10; "
			 "GroundPercent=10");
	const TCHAR* const SmokeBombCell =
		TEXT("Duration=3; GroundRadius=5; GroundDuration=3; GroundPercent=33.3; Effect=Cripple; EffectMagnitude=40; "
			 "EffectDuration=3; Grants=evasion:flat:20");
	const TCHAR* const ShieldWallCell =
		TEXT("Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50");
	const TCHAR* const WhirlwindOfSteelCell =
		TEXT("Radius=7; Angle=360; Duration=4; Interval=0.5; Ailment=Bleed; Effect=Cripple; EffectMagnitude=30; "
			 "EffectDuration=1");

	/** Worldbreaker's tags, from the same file. */
	const TCHAR* const WorldbreakerTags =
		TEXT("Item.Weapon.Warhammer, Element.War, Type.AOE.PointBlank, Type.AOE.Persistent, Keyword.CC, "
			 "Stat.Defense.Armor, Slot.Ultimate");

	/** The Cripple status's tag, as a skill row's `Effect=Cripple` names it. */
	FGameplayTag WarSkillsCrippleTag()
	{
		return UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	}

	/** How many ground zones `Owner` has standing in `World`. */
	int32 WarSkillsZonesOf(UWorld* World, const AActor* Owner)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Count += It->GetOwner() == Owner && !It->IsActorBeingDestroyed() ? 1 : 0;
		}
		return Count;
	}

	/**
	 * Move `World`'s clock on a twentieth of a second at a time until `Skill` is waiting out its `CastDelay` or has
	 * ended, for at most `MostSeconds`, and answer how long that took: THE WIND-UP MEASURED, NOT ASSUMED, since a swing's
	 * wind-up comes before the delay begins.
	 */
	float WarSkillsRunUntilTheDelayBegins(UWorld* World, const UCataclysmProjectileSkill* Skill, float MostSeconds)
	{
		const double Began = World->GetTimeSeconds();
		const int32 MostSteps = FMath::CeilToInt(MostSeconds / 0.05f);
		for (int32 Step = 0; Step < MostSteps && Skill->IsActive() && !Skill->IsWaitingOutItsCastDelay(); ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return static_cast<float>(World->GetTimeSeconds() - Began);
	}

	/** What a blow of 100 from `Striker` lands on `Target`, through its defences, as `ApplyDirectDamage` resolves it. */
	float WarSkillsLandedFrom(AActor* Striker, AActor* Target)
	{
		FCataclysmHitDelivery Plain;
		Plain.bCannotCriticallyStrike = true;
		FCataclysmDamageResult Resolved;
		UCataclysmSkillEffects::ApplyDirectDamage(Striker, Target, 100.0f, Plain, &Resolved);
		return Resolved.bEvaded ? -1.0f : Resolved.Landed();
	}

	/** Give `Minion` health to spare, the maximum first, which the pool is held to, so no blow here kills it. */
	void WarSkillsHealthToSpare(ACataclysmMinion* Minion)
	{
		if (UCataclysmAbilitySystemComponent* Its = WarSkillsSystemOf(Minion))
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}
	}

	/** Fly `Shot` a sixtieth of a second at a time until it finishes, for at most ten seconds. */
	void WarSkillsFlyOut(ACataclysmProjectile* Shot)
	{
		for (int32 Frame = 0; Frame < 600 && Shot && !Shot->bFinished; ++Frame)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWS4dKeysParseTest,
	"Cataclysm.WarSkills.TheWS4dKeysAreReadAndABadValueOrAMissingPartnerIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The four cells read with no error and say what their sentences say: Worldbreaker marks a point up to 8 m away, waits
 * 1.5 s holding its caster, strikes 8 m round the point, knocks down for 3 s, removes all armour for 6 s and leaves a
 * 2 m fissure for 10 s at 10% a second; Smoke Bomb lays a 5 m cloud for 3 s carrying a Cripple of 40 for 3 s, and grants
 * one figure for its 3 s; Shield Wall raises a 4 m wall for 8 s sheltering 50%; Whirlwind of Steel spins 7 m all round
 * for 4 s every half second, laying bleed and a Cripple of 30. Refused, each with its reason: both new keys' bad values,
 * and each without its partner. THE CONTROL: a cell stating neither holds nobody and shelters nobody.
 */
bool FCataclysmWarSkillsWS4dKeysParseTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const auto Reads = [this](const TCHAR* Cell) -> FCataclysmSkillShapeParams
	{
		FString Error;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' reads with no error (it said '%s')"), Cell, *Error),
				 Read.bValid && Error.IsEmpty());
		return Read;
	};

	const FCataclysmSkillShapeParams Breaker = Reads(WorldbreakerCell);
	TestEqual(TEXT("Worldbreaker marks a point up to 8 m away"), Breaker.RangeCm, 800.0f, 0.01f);
	TestEqual(TEXT("lands at once"), Breaker.SpeedCmPerSecond, 0.0f);
	TestEqual(TEXT("after 1.5 seconds"), Breaker.CastDelaySeconds, 1.5f, 0.001f);
	TestTrue(TEXT("holding its caster through them"), Breaker.bHoldsDuringDelay);
	TestEqual(TEXT("strikes 8 m round the point"), Breaker.RadiusCm, 800.0f, 0.01f);
	TestTrue(TEXT("knocks down"), Breaker.ForcedMovement.Equals(TEXT("Knockdown")));
	TestEqual(TEXT("for 3 seconds"), Breaker.ForcedMovementDuration, 3.0f, 0.001f);
	TestEqual(TEXT("removes all armour"), Breaker.ArmourRemovedPercent, 100.0f, 0.001f);
	TestEqual(TEXT("for 6 seconds"), Breaker.ArmourRemovedSeconds, 6.0f, 0.001f);
	TestEqual(TEXT("leaves a 2 m fissure"), Breaker.GroundRadiusCm, 200.0f, 0.01f);
	TestEqual(TEXT("for 10 seconds"), Breaker.GroundDuration, 10.0f, 0.001f);
	TestEqual(TEXT("at 10% a second"), Breaker.GroundPercent, 10.0f, 0.001f);

	const FCataclysmSkillShapeParams Smoke = Reads(SmokeBombCell);
	TestTrue(TEXT("Smoke Bomb leaves ground"), Smoke.LeavesGround());
	TestEqual(TEXT("a cloud of 5 m"), Smoke.GroundRadiusCm, 500.0f, 0.01f);
	TestEqual(TEXT("lasting 3 seconds"), Smoke.GroundDuration, 3.0f, 0.001f);
	TestEqual(TEXT("as long as the buff"), Smoke.Duration, Smoke.GroundDuration, 0.001f);
	TestTrue(TEXT("carrying Cripple"), Smoke.Effect.Equals(TEXT("Cripple")));
	TestEqual(TEXT("of 40"), Smoke.EffectMagnitude, 40.0f, 0.001f);
	TestEqual(TEXT("for 3 seconds"), Smoke.EffectDuration, 3.0f, 0.001f);
	TestEqual(TEXT("and granting one figure"), Smoke.Grants.Num(), 1);

	const FCataclysmSkillShapeParams Wall = Reads(ShieldWallCell);
	TestTrue(TEXT("Shield Wall raises a wall"), Wall.Terrain.Equals(TEXT("Wall")));
	TestEqual(TEXT("4 m long"), Wall.TerrainSizeCm, 400.0f, 0.01f);
	TestEqual(TEXT("standing 8 seconds"), Wall.TerrainDuration, 8.0f, 0.001f);
	TestEqual(TEXT("sheltering 50%"), Wall.WallSheltersPercent, 50.0f, 0.001f);

	const FCataclysmSkillShapeParams Whirl = Reads(WhirlwindOfSteelCell);
	TestEqual(TEXT("Whirlwind of Steel reaches 7 m"), Whirl.RadiusCm, 700.0f, 0.01f);
	TestEqual(TEXT("all round"), Whirl.AngleDegrees, 360.0f, 0.01f);
	TestEqual(TEXT("for 4 seconds"), Whirl.Duration, 4.0f, 0.001f);
	TestEqual(TEXT("every half second"), Whirl.Interval, 0.5f, 0.001f);
	TestTrue(TEXT("laying bleed"), Whirl.Ailment.Equals(TEXT("Bleed")));
	TestTrue(TEXT("and Cripple"), Whirl.Effect.Equals(TEXT("Cripple")));
	TestEqual(TEXT("of 30"), Whirl.EffectMagnitude, 30.0f, 0.001f);

	const FCataclysmSkillShapeParams Plain =
		UCataclysmSkillShapes::ParseParams(TEXT("Range=14; Radius=2; Speed=0; CastDelay=1"));
	TestFalse(TEXT("control: a delayed cast stating no HoldsDuringDelay holds nobody"), Plain.bHoldsDuringDelay);
	TestEqual(TEXT("control: and shelters nobody"), Plain.WallSheltersPercent, 0.0f);

	const auto Refuses = [this](const TCHAR* Cell, const TCHAR* Reason)
	{
		FString Why;
		const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(Cell, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Cell), Read.bValid);
		TestTrue(FString::Printf(TEXT("'%s' says '%s' (it said '%s')"), Cell, Reason, *Why), Why.Contains(Reason));
	};
	Refuses(TEXT("Range=8; Radius=8; Speed=0; CastDelay=1.5; HoldsDuringDelay=0"), TEXT("HoldsDuringDelay=0 must be 1"));
	Refuses(TEXT("Range=8; Radius=8; Speed=0; CastDelay=1.5; HoldsDuringDelay=2"), TEXT("HoldsDuringDelay=2 must be 1"));
	Refuses(TEXT("Range=8; Radius=8; Speed=0; HoldsDuringDelay=1"), TEXT("HoldsDuringDelay needs a CastDelay above nought"));
	Refuses(TEXT("Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=0"),
			TEXT("WallSheltersPercent=0 must be above nought and below 100"));
	Refuses(TEXT("Duration=8; Terrain=Wall; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=100"),
			TEXT("WallSheltersPercent=100 must be above nought and below 100"));
	Refuses(TEXT("Duration=8; WallSheltersPercent=50"), TEXT("WallSheltersPercent needs Terrain=Wall"));
	Refuses(TEXT("Duration=8; Terrain=Pit; TerrainSize=4; TerrainDuration=8; WallSheltersPercent=50"),
			TEXT("WallSheltersPercent needs Terrain=Wall"));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWorldbreakerImpactTest,
	"Cataclysm.WarSkills.WorldbreakerHoldsItsCasterOneAndAHalfSecondsThenKnocksDownStripsArmourAndOpensAFissureAtThePoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE WS4 PLAN'S LESSON 14, FIRST: a `Speed=0` Projectile after a `CastDelay` lays its knockdown, its armour removal and
 * its ground. A fighter uses Worldbreaker's own cell aimed 6 m east. Before the cast it holds no cast. The swing's
 * wind-up is MEASURED (the clock run until the delay begins, bounded); from there the caster IS HELD
 * (`IsHoldingACast`, the static `PawnCannotWalk` asks), and NOTHING HAPPENS AT THE POINT: the creature on it is
 * untouched at once and 1.4 s in, still held. The delay is measured to its end, about 1.5 s; then the creature on the
 * point and one 6 m beyond it (inside the 8 m blast) are struck, knocked down, and carry 100% armour removed; a 2 m
 * fissure of the caster's stands at the point for about 10 s; and the hold is over. A creature 9 m from the point, behind
 * the caster, is untouched (THE FIRST CONTROL: it lands at the point, not round the caster). THE CONTROL OF THE KEY: a
 * second fighter's same delayed cast without `HoldsDuringDelay` waits out its delay holding nobody.
 */
bool FCataclysmWarSkillsWorldbreakerImpactTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 60.0f * WarSkillsMetre;
	FWarSkillsFighter Caster(World, FVector::ZeroVector);
	FWarSkillsFighter Other(World, FVector(0.0f, ControlY, 0.0f));
	const FVector Point(6.0f * WarSkillsMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* OnThePoint = WarSkillsStillMonsterAt(World, Point);
	ACataclysmEnemyCharacter* InTheBlast = WarSkillsStillMonsterAt(World, FVector(12.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OutsideIt = WarSkillsStillMonsterAt(World, FVector(-3.0f * WarSkillsMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two fighters and three creatures"),
				  Caster.IsUsable() && Other.IsUsable() && OnThePoint && InTheBlast && OutsideIt))
	{
		return false;
	}
	UCataclysmProjectileSkill* Breaker = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Caster.System, Caster.Actor, ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, TEXT("Worldbreaker"),
		WorldbreakerTags);
	UCataclysmProjectileSkill* Unheld = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Other.System, Other.Actor, ECataclysmAbilitySlot::Ultimate, TEXT("Range=8; Radius=8; Speed=0; CastDelay=1.5"),
		TEXT("A Delay That Holds Nobody"), WorldbreakerTags);
	if (!TestTrue(TEXT("set-up: both casts granted"), Breaker && Unheld))
	{
		return false;
	}
	TestFalse(TEXT("control: before the cast the caster holds no cast"), UCataclysmProjectileSkill::IsHoldingACast(Caster.Actor));

	TestTrue(TEXT("Worldbreaker is used aimed 6 m east"), WarSkillsUseAimedAt(Caster.System, Breaker, Point));
	const float WindUp = WarSkillsRunUntilTheDelayBegins(World, Breaker, 2.0f);
	if (!TestTrue(FString::Printf(TEXT("after the wind-up (%.2f s) it waits out its delay"), WindUp),
				  Breaker->IsWaitingOutItsCastDelay()))
	{
		return false;
	}
	TestTrue(TEXT("the point is marked 6 m east"), FVector::Dist2D(Breaker->MarkedPoint, Point) < 1.0f);
	TestTrue(TEXT("the caster is held: IsHoldingACast, which PawnCannotWalk asks"),
			 UCataclysmProjectileSkill::IsHoldingACast(Caster.Actor));
	TestTrue(TEXT("by this cast"), UCataclysmProjectileSkill::HeldCastOn(Caster.Actor) == Breaker);
	TestEqual(TEXT("nothing at the point at once"), WarSkillsHealthLost(OnThePoint), 0.0f, 0.01f);
	TestFalse(TEXT("nor knocked down"), UCataclysmSkillEffects::IsKnockedDown(OnThePoint));

	const double DelayBegan = World->GetTimeSeconds();
	CataclysmTestWorld::RunClock(World, 1.4f);
	TestEqual(TEXT("nothing at the point 1.4 s into the delay"), WarSkillsHealthLost(OnThePoint), 0.0f, 0.01f);
	TestTrue(TEXT("and the caster is still held"), UCataclysmProjectileSkill::IsHoldingACast(Caster.Actor));

	for (int32 Step = 0; Step < 10 && Breaker->IsActive(); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	const float Delay = static_cast<float>(World->GetTimeSeconds() - DelayBegan);
	TestFalse(TEXT("the cast has resolved and ended"), Breaker->IsActive());
	TestTrue(FString::Printf(TEXT("about 1.5 s after the delay began (%.2f s)"), Delay), Delay >= 1.45f && Delay <= 1.6f);
	TestFalse(TEXT("and the hold is over"), UCataclysmProjectileSkill::IsHoldingACast(Caster.Actor));

	TestTrue(FString::Printf(TEXT("the creature on the point is struck (%.1f)"), WarSkillsHealthLost(OnThePoint)),
			 WarSkillsHealthLost(OnThePoint) > 0.0f);
	TestTrue(TEXT("and knocked down"), UCataclysmSkillEffects::IsKnockedDown(OnThePoint));
	TestEqual(TEXT("and its armour is all removed"), WarSkillsSystemOf(OnThePoint)->ArmourRemovedPercentNow(), 100.0f, 0.01f);
	TestTrue(TEXT("the creature 6 m beyond, inside the 8 m blast, is struck"), WarSkillsHealthLost(InTheBlast) > 0.0f);
	TestTrue(TEXT("and knocked down"), UCataclysmSkillEffects::IsKnockedDown(InTheBlast));
	TestEqual(TEXT("and its armour is all removed"), WarSkillsSystemOf(InTheBlast)->ArmourRemovedPercentNow(), 100.0f, 0.01f);
	TestEqual(TEXT("control: the creature 9 m from the point is untouched"), WarSkillsHealthLost(OutsideIt), 0.0f, 0.01f);
	TestFalse(TEXT("control: and not knocked down"), UCataclysmSkillEffects::IsKnockedDown(OutsideIt));

	ACataclysmGroundZone* Fissure = WarSkillsOnlyZoneOf(World, Caster.Actor);
	if (TestNotNull(TEXT("one fissure of the caster's stands"), Fissure))
	{
		TestTrue(TEXT("at the point"), FVector::Dist2D(Fissure->GetActorLocation(), Point) < 50.0f);
		TestEqual(TEXT("2 m round"), Fissure->RadiusCm, 200.0f, 0.5f);
		TestEqual(TEXT("for about 10 seconds"), Fissure->GetLifeSpan(), 10.0f, 0.2f);
	}

	TestTrue(TEXT("control: the cast with no HoldsDuringDelay is used"),
			 WarSkillsUseAimedAt(Other.System, Unheld, FVector(6.0f * WarSkillsMetre, ControlY, 0.0f)));
	WarSkillsRunUntilTheDelayBegins(World, Unheld, 2.0f);
	TestTrue(TEXT("control: it waits out its delay"), Unheld->IsWaitingOutItsCastDelay());
	TestFalse(TEXT("control of the key: and holds nobody"), UCataclysmProjectileSkill::IsHoldingACast(Other.Actor));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWorldbreakerBrokenTest,
	"Cataclysm.WarSkills.AWorldbreakerCancelledOrWhoseCasterDiesDuringTheHoldResolvesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The ruling's "a death or a cancel resolves nothing". Three fighters, 40 m apart, each use Worldbreaker's own cell at a
 * creature 6 m east, and each wind-up is measured until the delay begins. The first is CANCELLED during the hold, the
 * second's caster DIES during it (`UCataclysmSkillEffects::MarkDead`); each use ends at once, holding nobody, and after
 * 2 s more neither creature has been touched and neither caster left a fissure. THE CONTROL: the third, left alone,
 * strikes its creature and leaves its fissure, so the rig resolves when nothing breaks the hold.
 */
bool FCataclysmWarSkillsWorldbreakerBrokenTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Apart = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Cancelled(World, FVector::ZeroVector);
	FWarSkillsFighter Dying(World, FVector(0.0f, Apart, 0.0f));
	FWarSkillsFighter Kept(World, FVector(0.0f, 2.0f * Apart, 0.0f));
	ACataclysmEnemyCharacter* CancelledsTarget = WarSkillsStillMonsterAt(World, FVector(6.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* DyingsTarget = WarSkillsStillMonsterAt(World, FVector(6.0f * WarSkillsMetre, Apart, 0.0f));
	ACataclysmEnemyCharacter* KeptsTarget =
		WarSkillsStillMonsterAt(World, FVector(6.0f * WarSkillsMetre, 2.0f * Apart, 0.0f));
	if (!TestTrue(TEXT("set-up: three fighters and three creatures"),
				  Cancelled.IsUsable() && Dying.IsUsable() && Kept.IsUsable() && CancelledsTarget && DyingsTarget
					  && KeptsTarget))
	{
		return false;
	}
	UCataclysmProjectileSkill* First = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Cancelled.System, Cancelled.Actor, ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, TEXT("Worldbreaker"),
		WorldbreakerTags);
	UCataclysmProjectileSkill* Second = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Dying.System, Dying.Actor, ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, TEXT("Worldbreaker"),
		WorldbreakerTags);
	UCataclysmProjectileSkill* Third = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Kept.System, Kept.Actor, ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, TEXT("Worldbreaker"),
		WorldbreakerTags);
	if (!TestTrue(TEXT("set-up: three casts granted"), First && Second && Third))
	{
		return false;
	}
	TestTrue(TEXT("the first is used"),
			 WarSkillsUseAimedAt(Cancelled.System, First, CancelledsTarget->GetActorLocation()));
	TestTrue(TEXT("the second is used"), WarSkillsUseAimedAt(Dying.System, Second, DyingsTarget->GetActorLocation()));
	TestTrue(TEXT("the third is used"), WarSkillsUseAimedAt(Kept.System, Third, KeptsTarget->GetActorLocation()));
	WarSkillsRunUntilTheDelayBegins(World, First, 2.0f);
	WarSkillsRunUntilTheDelayBegins(World, Second, 2.0f);
	WarSkillsRunUntilTheDelayBegins(World, Third, 2.0f);
	if (!TestTrue(TEXT("set-up: all three wait out their delay, holding their casters"),
				  UCataclysmProjectileSkill::IsHoldingACast(Cancelled.Actor)
					  && UCataclysmProjectileSkill::IsHoldingACast(Dying.Actor)
					  && UCataclysmProjectileSkill::IsHoldingACast(Kept.Actor)))
	{
		return false;
	}

	Cancelled.System->CancelAbilityHandle(First->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("cancelled during the hold, the first has ended"), First->IsActive());
	TestFalse(TEXT("and holds its caster no more"), UCataclysmProjectileSkill::IsHoldingACast(Cancelled.Actor));

	TestTrue(TEXT("the second's caster dies during the hold"), UCataclysmSkillEffects::MarkDead(Dying.Actor));
	TestFalse(TEXT("and its cast has ended"), Second->IsActive());
	TestFalse(TEXT("holding nobody"), UCataclysmProjectileSkill::IsHoldingACast(Dying.Actor));

	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("2 s on, the cancelled cast's creature is untouched"), WarSkillsHealthLost(CancelledsTarget), 0.0f, 0.01f);
	TestEqual(TEXT("and the dead caster's creature is untouched"), WarSkillsHealthLost(DyingsTarget), 0.0f, 0.01f);
	TestEqual(TEXT("the cancelled cast left no fissure"), WarSkillsZonesOf(World, Cancelled.Actor), 0);
	TestEqual(TEXT("nor did the dead caster's"), WarSkillsZonesOf(World, Dying.Actor), 0);
	TestFalse(TEXT("control: the cast left alone has resolved"), Third->IsActive());
	TestTrue(TEXT("control: and struck its creature"), WarSkillsHealthLost(KeptsTarget) > 0.0f);
	TestEqual(TEXT("control: and left its fissure"), WarSkillsZonesOf(World, Kept.Actor), 1);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWorldbreakerDeathTest,
	"Cataclysm.WarSkills.ACasterDyingDuringWorldbreakersHoldLandsNothingWhileArtilleryBarragesRainStillFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-11-29: `UCataclysmSkillEffects::MarkDead` ending a held cast is accepted,
 * and it needs its own test with a control. A fighter uses Worldbreaker's own cell at a creature 6 m east; the wind-up
 * is measured until the delay begins, and the caster DIES during the 1.5 s hold. 2 s on, nothing has landed: the
 * creature is untouched and there is no fissure. THE CONTROL: a player 40 m off uses Artillery Barrage's own cell (a
 * `CastDelay` with no `HoldsDuringDelay`) and DIES during its 1 s delay; its rain still falls, all 18 bolts each leaving
 * a mine, so the death breaks only a cast whose row holds its caster.
 */
bool FCataclysmWarSkillsWorldbreakerDeathTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float Apart = 40.0f * WarSkillsMetre;
	FWarSkillsFighter Dying(World, FVector::ZeroVector);
	FWarSkillsRowTrapper Raining(World, FVector(0.0f, Apart, 0.0f));
	ACataclysmEnemyCharacter* Target = WarSkillsStillMonsterAt(World, FVector(6.0f * WarSkillsMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a fighter, a player and a creature"), Dying.IsUsable() && Raining.IsUsable() && Target))
	{
		return false;
	}
	UCataclysmProjectileSkill* Breaker = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Dying.System, Dying.Actor, ECataclysmAbilitySlot::Ultimate, WorldbreakerCell, TEXT("Worldbreaker"),
		WorldbreakerTags);
	UCataclysmProjectileSkill* Barrage = WarSkillsGrantRowOn<UCataclysmProjectileSkill>(
		Raining.System, Raining.Character, ECataclysmAbilitySlot::Ultimate, ArtilleryBarrageCell,
		TEXT("Artillery Barrage"), ArtilleryBarrageTags);
	if (!TestTrue(TEXT("set-up: both casts granted"), Breaker && Barrage))
	{
		return false;
	}
	TestTrue(TEXT("Worldbreaker is used"), WarSkillsUseAimedAt(Dying.System, Breaker, Target->GetActorLocation()));
	TestTrue(TEXT("control: the Barrage is used"), WarSkillsUseAimedAt(Raining.System, Barrage, Raining.East(14.0f)));
	const float WindUp = WarSkillsRunUntilTheDelayBegins(World, {Breaker, Barrage});
	if (!TestTrue(FString::Printf(TEXT("both swings connected and both delays began within 3 s (%.2f s)"), WindUp),
				  WindUp >= 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("Worldbreaker holds its caster"), UCataclysmProjectileSkill::IsHoldingACast(Dying.Actor));
	TestFalse(TEXT("control: the Barrage holds nobody"), UCataclysmProjectileSkill::IsHoldingACast(Raining.Character));

	TestTrue(TEXT("Worldbreaker's caster dies during the hold"), UCataclysmSkillEffects::MarkDead(Dying.Actor));
	TestFalse(TEXT("and its cast has ended"), Breaker->IsActive());
	TestTrue(TEXT("control: the Barrage's caster dies during its delay"), UCataclysmSkillEffects::MarkDead(Raining.Character));

	CataclysmTestWorld::RunClock(World, 4.2f);
	TestEqual(TEXT("2 s and more on, Worldbreaker's creature is untouched"), WarSkillsHealthLost(Target), 0.0f, 0.01f);
	TestEqual(TEXT("and it left no fissure"), WarSkillsZonesOf(World, Dying.Actor), 0);
	TestEqual(TEXT("control: the dead player's rain still fell, 18 bolts each leaving a mine"), Barrage->TrapsLeftThisUse,
			  18);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSmokeBombCloudTest,
	"Cataclysm.WarSkills.SmokeBombsCloudCripplesTheEnemiesInItByFortyAndNotItsCasterOrAnAlly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * P14, the confirmed sentence's "creating a cloud that Cripples enemies in it by 40% for 3 seconds". A player with an
 * Imp 2 m off casts Smoke Bomb's own cell; a creature stands 3 m off, inside the 5 m cloud, and another 7 m off,
 * outside it. The cast lays one cloud of the player's at its feet, 5 m round, for about 3 s, carrying Cripple at 40, and
 * THE PLAYER IS NOT CRIPPLED by its own buff. Before the cloud's first sweep the creature inside is not crippled; after
 * it, it carries a Cripple stated at 40 and keeps 0.6 of its speed, while the creature outside, the Imp and the player
 * carry none. THE CONTROL OF THE KEY: a second player's same buff with no ground grants the Cripple to its holder, as a
 * self buff naming an effect always has, so it is the ground that keeps it off the player.
 */
bool FCataclysmWarSkillsSmokeBombCloudTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWarSkillsCommander Bomber(World, FVector::ZeroVector);
	const FWarSkillsCommander Other(World, FVector(0.0f, 60.0f * WarSkillsMetre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Bomber.IsUsable() && Other.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Imp = Bomber.Summon(TEXT("Imp"), 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Inside = WarSkillsStillMonsterAt(World, FVector(3.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = WarSkillsStillMonsterAt(World, FVector(0.0f, -7.0f * WarSkillsMetre, 0.0f));
	const FGameplayTag Cripple = WarSkillsCrippleTag();
	if (!TestTrue(TEXT("set-up: an Imp, two creatures and the Cripple tag"), Imp && Inside && Outside && Cripple.IsValid()))
	{
		return false;
	}

	UCataclysmSelfBuffSkill* Bomb = Bomber.Raise(SmokeBombCell, TEXT("Smoke Bomb"));
	if (!TestNotNull(TEXT("Smoke Bomb is cast"), Bomb))
	{
		return false;
	}
	ACataclysmGroundZone* Cloud = Bomb->CloudLaidThisCast();
	if (!TestNotNull(TEXT("it laid a cloud"), Cloud))
	{
		return false;
	}
	TestEqual(TEXT("one cloud of the player's"), WarSkillsZonesOf(World, Bomber.Character), 1);
	TestTrue(TEXT("at its feet"), FVector::Dist2D(Cloud->GetActorLocation(), Bomber.Character->GetActorLocation()) < 1.0f);
	TestEqual(TEXT("5 m round"), Cloud->RadiusCm, 500.0f, 0.5f);
	TestEqual(TEXT("for about 3 seconds"), Cloud->GetLifeSpan(), 3.0f, 0.1f);
	TestTrue(TEXT("carrying Cripple"), Cloud->AppliedEffect == Cripple);
	TestEqual(TEXT("at 40"), Cloud->AppliedEffectMagnitude, 40.0f, 0.001f);
	TestFalse(TEXT("the player is not crippled by its own buff"), UCataclysmSkillEffects::HasTag(Bomber.Character, Cripple));
	TestFalse(TEXT("control: before the cloud sweeps, the creature inside is not crippled"),
			  UCataclysmSkillEffects::HasTag(Inside, Cripple));

	Cloud->Sweep();
	TestTrue(TEXT("swept, the creature inside is crippled"), UCataclysmSkillEffects::HasTag(Inside, Cripple));
	TestEqual(TEXT("stated at 40"), UCataclysmSkillEffects::StatedStrengthOn(Inside, Cripple), 40.0f, 0.01f);
	TestEqual(TEXT("so it keeps 0.6 of its speed"), UCataclysmSkillEffects::CrippleMultiplierOn(Inside), 0.6f, 0.001f);
	TestFalse(TEXT("the creature outside the cloud is not"), UCataclysmSkillEffects::HasTag(Outside, Cripple));
	TestFalse(TEXT("nor the player's Imp, an ally"), UCataclysmSkillEffects::HasTag(Imp, Cripple));
	TestFalse(TEXT("nor the player"), UCataclysmSkillEffects::HasTag(Bomber.Character, Cripple));
	TestEqual(TEXT("and the player keeps its whole speed"), UCataclysmSkillEffects::CrippleMultiplierOn(Bomber.Character),
			  1.0f, 0.001f);

	UCataclysmSelfBuffSkill* NoCloud = Other.Raise(
		TEXT("Duration=3; Effect=Cripple; EffectMagnitude=40; EffectDuration=3; Grants=evasion:flat:20"),
		TEXT("A Bomb With No Cloud"));
	if (!TestNotNull(TEXT("control: the buff with no ground is cast"), NoCloud))
	{
		return false;
	}
	TestNull(TEXT("control: it lays no cloud"), NoCloud->CloudLaidThisCast());
	TestTrue(TEXT("control of the key: with no ground, the Cripple goes on its holder"),
			 UCataclysmSkillEffects::HasTag(Other.Character, Cripple));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSmokeBombEvasionTest,
	"Cataclysm.WarSkills.SmokeBombGrantsTwentyEvasionForAsLongAsItsCloudLasts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The confirmed sentence's "and you gain +20% evasion chance while the cloud lasts", flat points (the coordinating
 * session's ruling of 2026-11-28). A character wearing an Axe casts Smoke Bomb's own cell. THE CONTROL IS READ BEFORE THE
 * CAST: its evasion line carries no skill buff's figure. While it runs the line carries a flat 20 from it and the cloud
 * stands. The clock is run until the buff ends, bounded and measured: about 3 s; by then the line carries nothing and the
 * cloud is gone too, so the evasion lasted as long as the cloud.
 */
bool FCataclysmWarSkillsSmokeBombEvasionTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsWearer Wearer(World);
	if (!TestTrue(TEXT("set-up: a character wearing an Axe"), Wearer.IsUsable()))
	{
		return false;
	}
	const FName EvasionStat(TEXT("evasion"));
	const auto SkillBuffFlatOnTheLine = [&Wearer, &EvasionStat]()
	{
		float Sum = 0.0f;
		if (const FCataclysmStatInputs* Line = Wearer.System->GetStatInputs(EvasionStat))
		{
			for (const FCataclysmStatModifier& Modifier : Line->Modifiers)
			{
				if (Modifier.Source == ECataclysmModifierSource::SkillBuff && Modifier.Bucket == ECataclysmStatBucket::Flat)
				{
					Sum += Modifier.Value;
				}
			}
		}
		return Sum;
	};
	TestEqual(TEXT("control: no skill buff's figure on the evasion line before the cast"), SkillBuffFlatOnTheLine(), 0.0f);

	UCataclysmSelfBuffSkill* Bomb = Wearer.GrantBuff(SmokeBombCell, TEXT("Smoke Bomb"));
	if (!TestTrue(TEXT("Smoke Bomb is cast"), Wearer.Use(Bomb)))
	{
		return false;
	}
	TestEqual(TEXT("while it runs the evasion line carries a flat 20 from it"), SkillBuffFlatOnTheLine(), 20.0f, 0.001f);
	TestNotNull(TEXT("and the cloud stands"), Bomb->CloudLaidThisCast());

	const double Began = World->GetTimeSeconds();
	for (int32 Step = 0; Step < 80 && Bomb->IsActive(); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	const float Lasted = static_cast<float>(World->GetTimeSeconds() - Began);
	TestFalse(TEXT("the buff has ended"), Bomb->IsActive());
	TestTrue(FString::Printf(TEXT("after about 3 seconds (%.2f s)"), Lasted), Lasted >= 2.95f && Lasted <= 3.1f);
	TestEqual(TEXT("and the evasion line carries nothing from it"), SkillBuffFlatOnTheLine(), 0.0f);
	CataclysmTestWorld::RunClock(World, 0.05f);
	TestEqual(TEXT("and the cloud is gone with it"), WarSkillsZonesOf(World, Wearer.Actor), 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsShieldWallShelterTest,
	"Cataclysm.WarSkills.ShieldWallHalvesABlowFromInFrontOfItOnTheMinionAndThePlayerBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * P13, the owner's ruling: "allies (minions) behind it, and the player if behind it, take 50% less damage from the
 * front". A player facing east casts Shield Wall's own cell: one wall of the player's stands, 4 m long ACROSS the aim,
 * its middle 1 m east of the player, sheltering 50%, solid. Two creatures stand 8 m east (IN FRONT) and 12 m west
 * (BEHIND). Each strikes for 100 (`ApplyDirectDamage`, its landed figure compared, so energy shield and health alike
 * count):
 *   - the Imp 2 m behind the wall takes from the creature in front half what it takes from the one behind;
 *   - the player, behind its own wall, likewise;
 *   - THE CONTROLS OF "BEHIND": an Imp 3.5 m to the side, past the wall's end, and one 8 m behind it, past the 5 m the
 *     shelter reaches, take the same from both creatures.
 * Before the cast the Imp behind takes the same from both (THE CONTROL OF THE KEY).
 */
bool FCataclysmWarSkillsShieldWallShelterTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWarSkillsCommander Shielder(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Shielder.IsUsable()))
	{
		return false;
	}
	// THE PLAYER'S OWN BODY STRUCK FROM THE SAME STATE EACH TIME: health to spare, no evasion and no block.
	Shielder.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
	Shielder.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
	Shielder.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
	Shielder.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
	ACataclysmMinion* Behind = Shielder.Summon(TEXT("Imp"), -2.0f, 0.0f);
	ACataclysmMinion* Aside = Shielder.Summon(TEXT("Imp"), -2.0f, 3.5f);
	ACataclysmMinion* TooDeep = Shielder.Summon(TEXT("Imp"), -7.0f, 0.0f);
	ACataclysmEnemyCharacter* InFront = WarSkillsStillMonsterAt(World, FVector(8.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtTheBack = WarSkillsStillMonsterAt(World, FVector(-12.0f * WarSkillsMetre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: three Imps and two creatures"), Behind && Aside && TooDeep && InFront && AtTheBack))
	{
		return false;
	}
	WarSkillsHealthToSpare(Behind);
	WarSkillsHealthToSpare(Aside);
	WarSkillsHealthToSpare(TooDeep);
	const float BeforeFront = WarSkillsLandedFrom(InFront, Behind);
	const float BeforeBack = WarSkillsLandedFrom(AtTheBack, Behind);
	if (!TestTrue(FString::Printf(TEXT("set-up: a blow lands on the Imp (%.2f)"), BeforeBack), BeforeBack > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control of the key: before the cast the Imp takes the same from the front and the back"), BeforeFront,
			  BeforeBack, BeforeBack * 0.01f);

	UCataclysmSelfBuffSkill* Shield = Shielder.Raise(ShieldWallCell, TEXT("Shield Wall"));
	if (!TestNotNull(TEXT("Shield Wall is cast"), Shield))
	{
		return false;
	}
	ACataclysmTerrain* Wall = Shield->WallRaisedThisCast();
	if (!TestNotNull(TEXT("it raised a wall"), Wall))
	{
		return false;
	}
	TestTrue(TEXT("a wall"), Wall->Kind == ECataclysmTerrainKind::Wall);
	TestTrue(TEXT("the player's"), Wall->GetOwner() == Shielder.Character);
	const FVector Home = Shielder.Character->GetActorLocation();
	const FVector NearEnd = Wall->GetActorLocation();
	const FVector FarEnd = Wall->FarEnd;
	TestEqual(TEXT("4 m long"), static_cast<float>(FVector::Dist2D(NearEnd, FarEnd)), 400.0f, 1.0f);
	TestEqual(TEXT("across the aim: both ends 1 m east of the player"), static_cast<float>(NearEnd.X - Home.X), 100.0f, 1.0f);
	TestEqual(TEXT("both ends"), static_cast<float>(FarEnd.X - Home.X), 100.0f, 1.0f);
	TestEqual(TEXT("its middle in line with the player"), static_cast<float>((NearEnd.Y + FarEnd.Y) * 0.5f - Home.Y), 0.0f,
			  1.0f);
	TestEqual(TEXT("sheltering 50%"), Wall->ShelterLessPercent, 50.0f, 0.001f);
	TestTrue(TEXT("facing east, the aim"), Wall->ShelterFront.Equals(FVector(1.0f, 0.0f, 0.0f), 0.01f));
	const UInstancedStaticMeshComponent* Blocks = Wall->FindComponentByClass<UInstancedStaticMeshComponent>();
	TestTrue(TEXT("solid: one block that collides"), Blocks && Blocks->GetInstanceCount() == 1
		&& Blocks->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics);

	const float BehindFront = WarSkillsLandedFrom(InFront, Behind);
	const float BehindBack = WarSkillsLandedFrom(AtTheBack, Behind);
	TestEqual(TEXT("the Imp behind the wall takes half from the creature in front"), BehindFront, BehindBack * 0.5f,
			  BehindBack * 0.01f);
	TestTrue(TEXT("and the whole from the creature behind"), FMath::IsNearlyEqual(BehindBack, BeforeBack, BeforeBack * 0.01f));
	const float PlayerFront = WarSkillsLandedFrom(InFront, Shielder.Character);
	const float PlayerBack = WarSkillsLandedFrom(AtTheBack, Shielder.Character);
	if (TestTrue(FString::Printf(TEXT("set-up: a blow lands on the player (%.2f)"), PlayerBack), PlayerBack > 0.0f))
	{
		TestEqual(TEXT("the player behind its own wall takes half from the front"), PlayerFront, PlayerBack * 0.5f,
				  PlayerBack * 0.01f);
	}
	TestEqual(TEXT("control: the Imp past the wall's end takes the same from both"), WarSkillsLandedFrom(InFront, Aside),
			  WarSkillsLandedFrom(AtTheBack, Aside), BeforeBack * 0.01f);
	TestEqual(TEXT("control: the Imp 8 m behind, past the shelter's 5 m, takes the same from both"),
			  WarSkillsLandedFrom(InFront, TooDeep), WarSkillsLandedFrom(AtTheBack, TooDeep), BeforeBack * 0.01f);
	TestTrue(TEXT("the shelter itself: the Imp behind is sheltered from the front"),
			 Wall->Shelters(Behind, InFront->GetActorLocation()));
	TestFalse(TEXT("and not from the back"), Wall->Shelters(Behind, AtTheBack->GetActorLocation()));
	TestFalse(TEXT("and a creature is never sheltered by the player's wall"), Wall->Shelters(AtTheBack,
		InFront->GetActorLocation()));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsShieldWallProjectileTest,
	"Cataclysm.WarSkills.ShieldWallStopsAProjectileFromInFrontBeforeItReachesTheMinionBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The sentence's "a physical barrier that blocks projectiles". A player facing east casts Shield Wall's own cell with an
 * Imp 2 m behind it and 1.5 m to the side, inside the wall's length; a creature 8 m east, in line with the Imp, throws a
 * flying shot at it. The shot is stopped by geometry about the wall, and the Imp is untouched. THE CONTROL: the same
 * throw at a second player's Imp, 60 m north, with no wall raised, reaches it.
 */
bool FCataclysmWarSkillsShieldWallProjectileTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const float ControlY = 60.0f * WarSkillsMetre;
	const FWarSkillsCommander Shielder(World, FVector::ZeroVector);
	const FWarSkillsCommander Open(World, FVector(0.0f, ControlY, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Shielder.IsUsable() && Open.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Sheltered = Shielder.Summon(TEXT("Imp"), -2.0f, 1.5f);
	ACataclysmMinion* Exposed = Open.Summon(TEXT("Imp"), -2.0f, 1.5f);
	ACataclysmEnemyCharacter* Thrower =
		WarSkillsStillMonsterAt(World, Shielder.Character->GetActorLocation() + FVector(8.0f, 1.5f, 0.0f) * WarSkillsMetre);
	ACataclysmEnemyCharacter* OpenThrower =
		WarSkillsStillMonsterAt(World, Open.Character->GetActorLocation() + FVector(8.0f, 1.5f, 0.0f) * WarSkillsMetre);
	if (!TestTrue(TEXT("set-up: two Imps and two creatures"), Sheltered && Exposed && Thrower && OpenThrower))
	{
		return false;
	}
	WarSkillsHealthToSpare(Sheltered);
	WarSkillsHealthToSpare(Exposed);
	UCataclysmSelfBuffSkill* Shield = Shielder.Raise(ShieldWallCell, TEXT("Shield Wall"));
	if (!TestTrue(TEXT("Shield Wall is cast and raised its wall"), Shield && Shield->WallRaisedThisCast()))
	{
		return false;
	}
	const float WallX = static_cast<float>(Shield->WallRaisedThisCast()->GetActorLocation().X);

	const FGameplayTagContainer NoTags;
	const float ShelteredWas = WarSkillsHealthOf(Sheltered);
	ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(Thrower, Thrower->GetActorLocation(),
															Sheltered->GetActorLocation(), /*InRadiusCm=*/30.0f,
															/*InSpeed=*/2000.0f, /*InPierce=*/0, /*bInReturns=*/false,
															/*InDamagePercent=*/100.0f, NoTags, /*bInBurns=*/false);
	if (!TestNotNull(TEXT("the creature throws a shot at the sheltered Imp"), Shot))
	{
		return false;
	}
	WarSkillsFlyOut(Shot);
	TestTrue(TEXT("the shot is stopped by geometry"), Shot->bBlockedByGeometry);
	TestTrue(FString::Printf(TEXT("about the wall (stopped at %.0f, the wall at %.0f)"), Shot->GetActorLocation().X, WallX),
			 FMath::Abs(static_cast<float>(Shot->GetActorLocation().X) - WallX) < 100.0f);
	// WHAT THE SHOT REACHED, READ FROM ITS OWN RECORD AND NOT FROM HEALTH. In window ws4d-w1 the control below failed on
	// health: the open shot reached its Imp and took nothing. The cause is this rig, found by reading the code: these
	// creatures are never given `SetAttackDamage`, so their attack damage is 0, and `UCataclysmSkillEffects::ApplyHit`
	// prices a creature's projectile as a share of it, 100% of 0, before any defence is rolled. Every creature play
	// spawns is given its attack damage, so it is not a game fault. An unchanged health cannot show whether a shot
	// arrived; the record can.
	TestTrue(TEXT("and it never reached the Imp behind the wall"), Shot->LastEnemyTouched() != Sheltered);
	TestEqual(TEXT("which is untouched"), WarSkillsHealthOf(Sheltered), ShelteredWas, 0.01f);

	const float ExposedWas = WarSkillsHealthOf(Exposed);
	ACataclysmProjectile* OpenShot = ACataclysmProjectile::Fire(OpenThrower, OpenThrower->GetActorLocation(),
																Exposed->GetActorLocation(), 30.0f, 2000.0f, 0, false,
																100.0f, NoTags, false);
	if (!TestNotNull(TEXT("control: the same throw at an Imp with no wall"), OpenShot))
	{
		return false;
	}
	WarSkillsFlyOut(OpenShot);
	TestFalse(TEXT("control: nothing stops it"), OpenShot->bBlockedByGeometry);
	TestTrue(TEXT("control: and it reaches the Imp"), OpenShot->LastEnemyTouched() == Exposed);
	AddInfo(FString::Printf(TEXT("Shield Wall's control: the open Imp lost %.2f to the shot (the reach is read from the "
								 "shot's record, not from health)"),
							ExposedWas - WarSkillsHealthOf(Exposed)));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsWhirlwindOfSteelTest,
	"Cataclysm.WarSkills.WhirlwindOfSteelBleedsAndCripplesByThirtyEveryEnemyWithinSevenMetresForFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The confirmed sentence: "Spin your whip in a frenzy for 4 seconds, creating a zone of lashing cuts up to 7 meters
 * around you. Every enemy in range is struck repeatedly, each hit applying bleed. Enemies in the zone are Crippled by
 * 30%." A fighter spins Whirlwind of Steel's own cell with a creature 5 m east, inside the zone, and one 8.5 m west,
 * outside it. The clock is run a twentieth at a time until the spin ends, bounded and measured: about 4 s. Throughout,
 * the creature inside is struck more than once, carries a Cripple stated at 30, and bleeds; the creature outside is
 * never struck nor crippled. THE CONTROL OF "IN THE ZONE": 1.5 s after the spin the Cripple, laid for a second each
 * strike, has gone.
 */
bool FCataclysmWarSkillsWhirlwindOfSteelTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsFighter Spinner(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Inside = WarSkillsStillMonsterAt(World, FVector(5.0f * WarSkillsMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = WarSkillsStillMonsterAt(World, FVector(-8.5f * WarSkillsMetre, 0.0f, 0.0f));
	const FGameplayTag Cripple = WarSkillsCrippleTag();
	if (!TestTrue(TEXT("set-up: a fighter, two creatures and the Cripple tag"),
				  Spinner.IsUsable() && Inside && Outside && Cripple.IsValid()))
	{
		return false;
	}
	// ON THE HEAVY KEY, as Bladestorm's test grants its Ultimate cell: this fighter cannot use its Ultimate key (window
	// ws4d-w1: "Whirlwind of Steel is spun" failed there). The test is of the cell, which is the same on either key.
	UCataclysmStrikeSkill* Whirl =
		Spinner.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, WhirlwindOfSteelCell,
											 TEXT("Whirlwind of Steel"));
	if (!TestNotNull(TEXT("set-up: the spin is granted"), Whirl))
	{
		return false;
	}
	// THE BLOWS ALONE, from the notice each sends, and not every loss of health: a creature that stands still bleeds too
	// (#2929), so its bleeding alone would be counted as being struck again.
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the world announces hits"), Events))
	{
		return false;
	}
	int32 TimesStruck = 0;
	const FDelegateHandle Listening = Events->OnHit.AddLambda([&TimesStruck, Inside](const FCataclysmHitNotice& Notice)
	{
		TimesStruck += Notice.Target == Inside && !Notice.bDamageOverTime && Notice.DealtToHealth > 0.0f ? 1 : 0;
	});
	TestTrue(TEXT("Whirlwind of Steel is spun"), Spinner.Use(Whirl));

	const double Began = World->GetTimeSeconds();
	float MostStated = 0.0f;
	bool bOutsideEverCrippled = false;
	for (int32 Step = 0; Step < 100 && Whirl->IsActive(); ++Step)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
		MostStated = FMath::Max(MostStated, UCataclysmSkillEffects::StatedStrengthOn(Inside, Cripple));
		bOutsideEverCrippled = bOutsideEverCrippled || UCataclysmSkillEffects::HasTag(Outside, Cripple);
	}
	Events->OnHit.Remove(Listening);
	const float Lasted = static_cast<float>(World->GetTimeSeconds() - Began);
	TestFalse(TEXT("the spin has ended"), Whirl->IsActive());
	TestTrue(FString::Printf(TEXT("after about 4 seconds (%.2f s)"), Lasted), Lasted >= 3.9f && Lasted <= 4.2f);
	TestTrue(FString::Printf(TEXT("the creature inside was struck repeatedly (%d blows)"), TimesStruck),
			 TimesStruck >= 2);
	TestEqual(TEXT("and Crippled, stated at 30"), MostStated, 30.0f, 0.01f);
	TestTrue(TEXT("and it bleeds"), WarSkillsBleedPerSecond(Inside) > 0.0f);
	TestEqual(TEXT("the creature outside the zone is never struck"), WarSkillsHealthLost(Outside), 0.0f, 0.01f);
	TestFalse(TEXT("nor crippled"), bOutsideEverCrippled);

	CataclysmTestWorld::RunClock(World, 1.5f);
	TestFalse(TEXT("control of 'in the zone': 1.5 s after the spin the Cripple has gone"),
			  UCataclysmSkillEffects::HasTag(Inside, Cripple));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSnareLineWidenedTest,
	"Cataclysm.WarSkills.SnareLineWidenedDragsEveryEnemyWithinItsReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Snare Line seizes every enemy within 4 meters, all 360 degrees round it, and drags them all to the trap" (issue
 * #2882, PR 1): the layout of `SnareLineDragsTheEnemyThatSetItOffToTheTrapAndHoldsItThere`, the enemy that sets it off
 * 2.5 m east of the trap and a farther one 3 m west, with Snare Line's own tags from `game/Data/WeaponSkills.csv`.
 * Granted `strike_arc_at_least_degrees` 360 requiring the row's three tags, as the row's effect states it (that the real
 * row grants it is `Cataclysm.SkillEnchantmentRows.TheSnareLineRowWidensSnareLineToEveryEnemyAndNoOtherSkill`), both
 * enemies are pinned, hurt and dragged at least a metre toward the trap. THE CONTROL, the same layout in its own world
 * with the line granted to another War Special's tags instead: the farther enemy is not moved, pinned or hurt.
 */
bool FCataclysmWarSkillsSnareLineWidenedTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;

	struct FOutcome
	{
		bool bMade = false;
		float TriggeringFrom = 0.0f, TriggeringTo = 0.0f, FartherFrom = 0.0f, FartherTo = 0.0f;
		bool bTriggeringPinned = false, bFartherPinned = false;
		float TriggeringLost = 0.0f, FartherLost = 0.0f;
	};
	const auto Trigger = [](const TCHAR* GrantedTo) -> FOutcome
	{
		FOutcome Out;
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Out;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
		if (!Player.IsUsable())
		{
			return Out;
		}
		FCataclysmStatModifier Widened;
		Widened.Bucket = ECataclysmStatBucket::Flat;
		Widened.Source = ECataclysmModifierSource::Enchantment;
		Widened.Value = 360.0f;
		Widened.RequiredTags = UCataclysmSkillShapes::TagsFromCell(GrantedTo);
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat));
		Line.Base = 0.0f;
		Line.Modifiers = {Widened};
		Player.System->SetStatInputs(MoveTemp(Inputs));

		FCataclysmWeaponSkill Snare = WarSkillsTrapRow(SnareLineCell, ECataclysmSkillShape::Strike,
													   ECataclysmAbilitySlot::Special, TEXT("Snare Line"));
		Snare.Tags = UCataclysmSkillShapes::TagsFromCell(
			TEXT("Item.Weapon.Whip, Element.War, Type.Trap, Keyword.CC, Keyword.DoT.Bleed, Slot.Special"));
		ACataclysmMinion* Trap = ACataclysmMinion::PlaceRowTrap(Player.Character, Snare, Player.East(10.0f));
		ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(12.5f), NAME_None);
		ACataclysmEnemyCharacter* Farther = WarSkillsMonsterAt(World, Player.East(7.0f), NAME_None);
		if (!Trap || !Triggering || !Farther)
		{
			return Out;
		}
		const FVector TrapPlace = Trap->GetActorLocation();
		Out.TriggeringFrom = FVector::Dist2D(Triggering->GetActorLocation(), TrapPlace);
		Out.FartherFrom = FVector::Dist2D(Farther->GetActorLocation(), TrapPlace);
		Trap->BeginSkillTrapArming(0.0f);
		if (!Trap->StepSkillTrap())
		{
			return Out;
		}
		Out.bMade = true;
		Out.TriggeringTo = FVector::Dist2D(Triggering->GetActorLocation(), TrapPlace);
		Out.FartherTo = FVector::Dist2D(Farther->GetActorLocation(), TrapPlace);
		Out.bTriggeringPinned = UCataclysmSkillEffects::IsPinned(Triggering);
		Out.bFartherPinned = UCataclysmSkillEffects::IsPinned(Farther);
		Out.TriggeringLost = WarSkillsHealthLost(Triggering);
		Out.FartherLost = WarSkillsHealthLost(Farther);
		return Out;
	};

	const FOutcome Widened = Trigger(TEXT("Item.Weapon.Whip, Element.War, Slot.Special"));
	const FOutcome Control = Trigger(TEXT("Item.Weapon.2HCrossbow, Element.War, Slot.Special"));
	if (!TestTrue(TEXT("set-up: both traps were placed and set off"), Widened.bMade && Control.bMade))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("WIDENED: the one that set it off %.0f -> %.0f cm from the trap, the farther %.0f -> "
								 "%.0f cm; CONTROL: %.0f -> %.0f and %.0f -> %.0f"),
							Widened.TriggeringFrom, Widened.TriggeringTo, Widened.FartherFrom, Widened.FartherTo,
							Control.TriggeringFrom, Control.TriggeringTo, Control.FartherFrom, Control.FartherTo));
	TestTrue(TEXT("set-up: both enemies start inside the trap's 4 m"),
			 Widened.TriggeringFrom < 4.0f * WarSkillsMetre && Widened.FartherFrom < 4.0f * WarSkillsMetre);

	TestTrue(TEXT("widened: the one that set it off is pinned"), Widened.bTriggeringPinned);
	TestTrue(TEXT("widened: and so is the farther one"), Widened.bFartherPinned);
	TestTrue(TEXT("widened: both are hurt"), Widened.TriggeringLost > 0.0f && Widened.FartherLost > 0.0f);
	TestTrue(TEXT("widened: the one that set it off is dragged a metre or more toward the trap"),
			 Widened.TriggeringFrom - Widened.TriggeringTo >= WarSkillsMetre);
	TestTrue(TEXT("widened: and so is the farther one"), Widened.FartherFrom - Widened.FartherTo >= WarSkillsMetre);

	TestTrue(TEXT("CONTROL: the one that set it off is still seized"), Control.bTriggeringPinned);
	TestFalse(TEXT("CONTROL: the farther one is not pinned"), Control.bFartherPinned);
	TestEqual(TEXT("CONTROL: is not moved"), Control.FartherTo, Control.FartherFrom, 1.0f);
	TestEqual(TEXT("CONTROL: and is not hurt"), Control.FartherLost, 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// THE SHOTGUN STAT, ruled 2026-12-05: the traps of a ring set off together are one group, so an enemy in reach of two of
// them is struck by one; a skill holding `can_shotgun` strikes it with each. The owner: "Generally the idea is, anything
// that sends multiple projectiles/explosions/fissures/etc can only hit the same target once. But that's boring and I
// think we should have the work around".

namespace CataclysmShotgunRingTest
{
	using namespace CataclysmWarSkillsTest;

	/** Pins `Cataclysm.CritRoll` at 100, which never critically strikes, for the life of this object. */
	struct FNeverCritical
	{
		FNeverCritical()
		{
			Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
			if (Variable)
			{
				Variable->Set(100.0f, ECVF_SetByConsole);
			}
		}
		~FNeverCritical()
		{
			if (Variable)
			{
				Variable->Set(-1.0f, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
	};

	/** What the ring's end took from two enemies: one between two neighbouring traps, and one beside a third alone. */
	struct FRingLosses
	{
		bool bSetUp = false;
		float Between = -1.0f;
		float Lone = -1.0f;
	};

	/**
	 * Death by a Thousand Cuts' own cell is cast by a player at the origin and cancelled at once, so the five traps go
	 * off together on the next tick (`UCataclysmSelfBuffSkill::EndTheRing`). `ShotgunEnchantment`, when given, is the
	 * row name of a shotgun enchantment the player's helm carries, and `ShotgunTags` the tags its `can_shotgun` row
	 * requires (`game/Data/EnchantmentEffects.csv`); null for both wears the helm with no enchantment.
	 *
	 * THE GEOMETRY. The traps stand on a 3 m ring a fifth of a turn apart, each blasting 3 m; a monster's capsule is
	 * 48 cm, so a blast reaches a monster whose centre is within 3.48 m. BETWEEN stands at the middle of the chord from
	 * the first trap to the second: 1.76 m from each, and 4.4 m from the other three. LONE stands 1 m outside the fourth
	 * trap, 4 m from the centre: 1 m from it and 4.19 m from its neighbours, the cancel test's placement.
	 */
	FRingLosses SetTheRingOff(FAutomationTestBase& Test, const TCHAR* ShotgunTags, const TCHAR* ShotgunEnchantment)
	{
		FRingLosses Out;
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return Out;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FNeverCritical Pinned;
		FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
		if (!Test.TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
		{
			return Out;
		}
		// THE ROW FROM A WORN HELM, THROUGH THE GAME'S OWN REFRESH, and never a line written by hand: the frenzy's own
		// evasion line is added at the cast and lifted at the end (`AddSkillBuffStatLine`, `RemoveSkillBuffStatLine`),
		// and each rewrites the player's stat lines from what is worn (`RefreshWornStatLine`), so a hand-written line
		// was gone before the ring ended (measured 2026-12-05). A HELM IN EVERY RUN, the enchantment only where a row is
		// named, so the three players differ by that one row. The pools and the weapon damage the refresh writes are put
		// back as `FWarSkillsRowTrapper` set them.
		{
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			if (ShotgunEnchantment)
			{
				FCataclysmRolledEnchantment Rolled;
				Rolled.Positive = FName(ShotgunEnchantment);
				Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
				Helm.Enchantments.Add(Rolled);
				Helm.EnchantmentCount = 1;
			}
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
			UCataclysmEquipmentComponent* Equipment = Player.Character->GetEquipment();
			const ECataclysmEquipResult Worn = Equipment
				? Equipment->Equip(Helm, Removed, AlsoRemoved, Went)
				: ECataclysmEquipResult::NotAnItem;
			if (!Test.TestTrue(TEXT("set-up: the helm goes on"),
							   Worn == ECataclysmEquipResult::Equipped || Worn == ECataclysmEquipResult::Swapped))
			{
				return Out;
			}
			Equipment->RefreshAttributes(Player.System);
			Player.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			Player.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(),
												   WarSkillsWeaponDamage);
			Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Player.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}
		UCataclysmSelfBuffSkill* Cuts = WarSkillsGrantRowOn<UCataclysmSelfBuffSkill>(
			Player.System, Player.Character, ECataclysmAbilitySlot::Ultimate, DeathByAThousandCutsCell,
			TEXT("Death by a Thousand Cuts"), DeathByAThousandCutsTags);
		if (!Test.TestNotNull(TEXT("set-up: the frenzy granted"), Cuts)
			|| !Test.TestTrue(TEXT("set-up: the frenzy is cast"),
							  Player.System->TryActivateAbility(Cuts->GetCurrentAbilitySpecHandle(),
															   /*bAllowRemoteActivation=*/false)))
		{
			return Out;
		}
		const FVector Home = Player.Character->GetActorLocation();
		TArray<ACataclysmMinion*> Ring;
		for (const TWeakObjectPtr<ACataclysmMinion>& Each : Cuts->RingTrapsThisCast)
		{
			if (Each.IsValid())
			{
				Ring.Add(Each.Get());
			}
		}
		if (!Test.TestEqual(TEXT("set-up: five traps were left in the ring"), Ring.Num(), 5))
		{
			return Out;
		}
		const FVector Midway = (Ring[0]->GetActorLocation() + Ring[1]->GetActorLocation()) * 0.5f;
		ACataclysmEnemyCharacter* Between = WarSkillsStillMonsterAt(World, FVector(Midway.X, Midway.Y, Home.Z));
		ACataclysmEnemyCharacter* Lone = WarSkillsStillMonsterAt(World, WarSkillsOutsideARingTrap(Home, Ring[3], 1.0f));
		if (!Test.TestNotNull(TEXT("set-up: the enemy between two traps"), Between)
			|| !Test.TestNotNull(TEXT("set-up: the enemy beside a third alone"), Lone))
		{
			return Out;
		}
		for (int32 Index = 0; Index < Ring.Num(); ++Index)
		{
			const float Metres = FVector::Dist2D(Between->GetActorLocation(), Ring[Index]->GetActorLocation()) / 100.0f;
			Test.AddInfo(FString::Printf(TEXT("the enemy between is %.2f m from trap %d"), Metres, Index));
		}

		// AND STILL HELD AS THE FRENZY ENDS, so a row lost on the way fails here and is not read as the limit.
		const bool bFrenzyCanShotgun = ShotgunTags && FCString::Strcmp(ShotgunTags, TEXT("Type.Trap")) == 0;
		if (!Test.TestEqual(TEXT("set-up: the frenzy can shotgun exactly when the trap row is worn"),
							 Cuts->CanShotgun(), bFrenzyCanShotgun))
		{
			return Out;
		}
		Player.System->CancelAbilityHandle(Cuts->GetCurrentAbilitySpecHandle());
		CataclysmTestWorld::RunClock(World, 0.05f);
		Test.TestEqual(TEXT("set-up: all five went off"), ACataclysmMinion::SkillTrapsOf(Player.Character).Num(), 0);
		Out.Between = WarSkillsHealthLost(Between);
		Out.Lone = WarSkillsHealthLost(Lone);
		Out.bSetUp = Out.Lone > 0.0f;
		Test.AddInfo(FString::Printf(TEXT("%s: between lost %.2f, lone lost %.2f"),
									 ShotgunTags ? ShotgunTags : TEXT("no row"), Out.Between, Out.Lone));
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotgunRingTest,
	"Cataclysm.Shotgun.ARingSetOffTogetherStrikesAnEnemyInReachOfTwoTrapsOnceUnlessItsTrapsCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Death by a Thousand Cuts' ring is set off together three times: with no row, with a `can_shotgun` row requiring
 * `Type.Trap` (the trap row), and with one requiring `Type.Projectile` (the projectile row, which the frenzy does not
 * carry). An enemy between two traps loses what an enemy beside one trap alone loses, unless the trap row is worn, when
 * it loses twice that. THE LONE ENEMY IS THE CONTROL: one trap's blast, the same in every run.
 */
bool FCataclysmShotgunRingTest::RunTest(const FString&)
{
	using namespace CataclysmShotgunRingTest;
	const FRingLosses Plain = SetTheRingOff(*this, nullptr, nullptr);
	const FRingLosses Traps = SetTheRingOff(*this, TEXT("Type.Trap"),
										 TEXT("Positive_Your_trap_skills_can_shotgun_everything_one_use"));
	const FRingLosses Projectiles = SetTheRingOff(*this, TEXT("Type.Projectile"),
											   TEXT("Positive_Your_projectile_skills_can_shotgun_everything_o"));
	if (!TestTrue(TEXT("set-up: every lone enemy was hurt"), Plain.bSetUp && Traps.bSetUp && Projectiles.bSetUp))
	{
		return false;
	}
	TestEqual(TEXT("control: one trap's blast is the same in every run"), Traps.Lone, Plain.Lone, Plain.Lone * 0.01f);
	TestEqual(TEXT("control: and with the projectile row"), Projectiles.Lone, Plain.Lone, Plain.Lone * 0.01f);
	TestEqual(TEXT("with no row, the enemy in reach of two traps is struck by one: it loses one blast"),
			  Plain.Between, Plain.Lone, Plain.Lone * 0.01f);
	TestEqual(TEXT("with the trap row, it is struck by both: it loses two blasts"),
			  Traps.Between, Traps.Lone * 2.0f, Traps.Lone * 0.02f);
	TestEqual(TEXT("with only the projectile row, which the frenzy's tags do not meet, it is struck by one"),
			  Projectiles.Between, Projectiles.Lone, Projectiles.Lone * 0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// WAR'S BATCH 1 OF SKILL ENCHANTMENTS, 2026-12-09 (issue #2882): Bolt Trap's three bolts, set off in a world. The row's
// reading is `Cataclysm.SkillEnchantmentRows.BoltTrapFiresTwoMoreBoltsAndNoOtherWarSpecialDoes`.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsBoltTrapThreeBoltsTest,
	"Cataclysm.SkillEnchantmentRows.BoltTrapWornFiresThreeBoltsAtTheEnemyThatSetsItOffAndOneUnworn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Bolt Trap fires 3 bolts in a fan at the enemy that sets it off, each bolt pinning the enemy it hits", WORN AS THE
 * REAL ROW: the stat lines the walk equipping a helm carrying it gives (`UCataclysmItemModifiers::
 * AccumulateEnchantmentsInto`, from the generated tables) set on the player, Bolt Trap's own cell and tags placed as its
 * trap, and an enemy 2 m from it. Set off, the trap puts 3 bolts in the air. THE CONTROL, the same layout in its own world
 * with no row: 1 bolt. Bolts are counted by name over the first second, so one that lands and goes is still counted.
 */
bool FCataclysmWarSkillsBoltTrapThreeBoltsTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;

	const auto BoltsFired = [](bool bWorn) -> int32
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return -1;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
		if (!Player.IsUsable())
		{
			return -1;
		}
		if (bWorn)
		{
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = FName(TEXT("Positive_Your_Bolt_Trap_fires_3_bolts_in_a_fan_at_the_ene"));
			Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
			Helm.Enchantments.Add(Rolled);
			Helm.EnchantmentCount = 1;
			TMap<FName, TArray<FCataclysmStatModifier>> Totals;
			UCataclysmItemModifiers::AccumulateEnchantmentsInto(
				Totals, {Helm}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
				UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
			if (!Totals.Contains(FName(UCataclysmProjectileSkill::ProjectileCountStat)))
			{
				return -1;
			}
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
			{
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(Each.Key);
				Line.Base = 0.0f;
				Line.Modifiers = Each.Value;
			}
			Player.System->SetStatInputs(MoveTemp(Inputs));
		}

		FCataclysmWeaponSkill Bolt = WarSkillsTrapRow(BoltTrapCell, ECataclysmSkillShape::Projectile,
													  ECataclysmAbilitySlot::Special, TEXT("Bolt Trap"));
		Bolt.Tags = UCataclysmSkillShapes::TagsFromCell(
			TEXT("Item.Weapon.2HCrossbow, Element.War, Keyword.CC, Type.Trap, Slot.Special"));
		ACataclysmMinion* Trap = ACataclysmMinion::PlaceRowTrap(Player.Character, Bolt, Player.East(10.0f));
		ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(12.0f), NAME_None);
		if (!Trap || !Triggering)
		{
			return -1;
		}
		Trap->BeginSkillTrapArming(0.0f);
		if (!Trap->StepSkillTrap())
		{
			return -1;
		}
		TSet<FName> Seen;
		for (int32 Step = 0; Step <= 20; ++Step)
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It))
				{
					Seen.Add(It->GetFName());
				}
			}
			CataclysmTestWorld::RunClock(World, 0.05f, 0.05f);
		}
		return Seen.Num();
	};

	const int32 Worn = BoltsFired(/*bWorn=*/true);
	const int32 Unworn = BoltsFired(/*bWorn=*/false);
	if (!TestTrue(TEXT("set-up: both traps were placed and set off, and the row gives a projectile count"),
				  Worn >= 0 && Unworn >= 0))
	{
		return false;
	}
	TestEqual(TEXT("worn: the trap fires 3 bolts"), Worn, 3);
	TestEqual(TEXT("CONTROL: unworn, it fires 1"), Unworn, 1);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsSnareLineTripleBleedTest,
	"Cataclysm.SkillEnchantmentRows.SnareLineWornBleedsAtTripleStrengthAndItsOwnBleedRefreshesIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Enemies your Snare Line catches bleed at triple strength", WORN AS THE REAL ROW: its one action, from the walk
 * equipping a helm carrying it, set on the player; Snare Line's own cell and tags placed as its trap, and an enemy 2.5 m
 * from it. Set off, the enemy carries one bleed ticking at three times what the same trap's own bleed ticks at unworn,
 * THE CONTROL, read in its own world first.
 *
 * AND THE TRAP'S OWN BLEED REFRESHES THE TRIPLE ONE RATHER THAN REPLACING IT, which the coordinating session required on
 * 2026-12-14: a target carries one bleed, and a weaker one refreshes how long a stronger one runs and leaves its strength
 * alone (`Cataclysm.ApplyStatus.ASecondBleedRefreshesAnEqualOrWeakerOneAndAStrongerOneReplacesIt`). In the worn world
 * the row is then taken off, 1.5 s pass, and a second Snare Line trap is set off on the same enemy, so only the trap's
 * own bleed lands: one bleed, still at the triple tick, its seconds back to whole.
 */
bool FCataclysmWarSkillsSnareLineTripleBleedTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const FGameplayTag Bleed = FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.Bleed")), false);
	if (!TestTrue(TEXT("set-up: the bleed tag exists"), Bleed.IsValid()))
	{
		return false;
	}

	// THE ROW'S ACTIONS, as the walk equipping a helm carrying it gives them, from the generated tables.
	TArray<FCataclysmPoolAction> Actions;
	{
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(TEXT("Positive_Enemies_your_Snare_Line_catches_bleed_at_triple"));
		Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
		Helm.Enchantments.Add(Rolled);
		Helm.EnchantmentCount = 1;
		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, {Helm}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
			UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(),
			&Actions);
	}
	if (!TestEqual(TEXT("set-up: the row gives one action. If not, DT_EnchantmentEffects may be older than the CSV: run "
						"tools/generate_datatable_assets.py"),
				   Actions.Num(), 1)
		|| !TestTrue(TEXT("set-up: it is a bleed of 3 times its ordinary size on a hit dealt"),
					 Actions[0].ApplyStatus == ECataclysmApplyStatus::Sized && Actions[0].StatusName == TEXT("Bleed")
						 && FMath::IsNearlyEqual(Actions[0].Percent, 3.0f)
						 && Actions[0].Event == FName(TEXT("hit_dealt"))))
	{
		return false;
	}

	FCataclysmWeaponSkill Snare = WarSkillsTrapRow(SnareLineCell, ECataclysmSkillShape::Strike,
												   ECataclysmAbilitySlot::Special, TEXT("Snare Line"));
	Snare.Tags = UCataclysmSkillShapes::TagsFromCell(
		TEXT("Item.Weapon.Whip, Element.War, Type.Trap, Keyword.CC, Keyword.DoT.Bleed, Slot.Special"));

	const auto BleedsOn = [&Bleed](const AActor* Enemy) -> int32
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Enemy);
		return Theirs ? Theirs->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
							FGameplayTagContainer(Bleed))).Num()
					  : -1;
	};
	// What one tick of the one bleed on `Enemy` deals, before defences, or -1 when there is not exactly one.
	const auto TickOf = [&Bleed](const AActor* Enemy) -> float
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Enemy);
		if (!Theirs)
		{
			return -1.0f;
		}
		const TArray<FActiveGameplayEffectHandle> Found = Theirs->GetActiveEffects(
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Bleed)));
		const FActiveGameplayEffect* Active = Found.Num() == 1 ? Theirs->GetActiveGameplayEffect(Found[0]) : nullptr;
		return Active && Active->Spec.Def && Active->Spec.Def->Modifiers.Num() == 1
			? Active->Spec.GetModifierMagnitude(0)
			: -1.0f;
	};
	const auto SecondsLeftOf = [&Bleed](const AActor* Enemy) -> float
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Enemy);
		float Longest = 0.0f;
		if (Theirs)
		{
			for (const float Seconds : Theirs->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Bleed))))
			{
				Longest = FMath::Max(Longest, Seconds);
			}
		}
		return Longest;
	};

	// THE CONTROL, IN ITS OWN WORLD: the same trap and enemy with no row.
	float Ordinary = -1.0f;
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: the control's world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
		ACataclysmMinion* Trap = Player.IsUsable()
			? ACataclysmMinion::PlaceRowTrap(Player.Character, Snare, Player.East(10.0f))
			: nullptr;
		ACataclysmEnemyCharacter* Enemy = WarSkillsMonsterAt(World, Player.East(12.5f), NAME_None);
		if (!TestTrue(TEXT("set-up: the control's player, trap and enemy"), Trap && Enemy))
		{
			return false;
		}
		Trap->BeginSkillTrapArming(0.0f);
		if (!TestTrue(TEXT("set-up: the control's trap is set off"), Trap->StepSkillTrap()))
		{
			return false;
		}
		TestEqual(TEXT("CONTROL: unworn, the enemy carries the trap's own bleed"), BleedsOn(Enemy), 1);
		Ordinary = TickOf(Enemy);
		if (!TestTrue(FString::Printf(TEXT("set-up: it ticks for something (%.3f)"), Ordinary), Ordinary > 0.0f))
		{
			return false;
		}
	}

	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player with no slot converted"), Player.IsUsable()))
	{
		return false;
	}
	Player.System->SetPoolActions(TArray<FCataclysmPoolAction>(Actions));
	ACataclysmMinion* Trap = ACataclysmMinion::PlaceRowTrap(Player.Character, Snare, Player.East(10.0f));
	ACataclysmEnemyCharacter* Enemy = WarSkillsMonsterAt(World, Player.East(12.5f), NAME_None);
	if (!TestTrue(TEXT("set-up: Snare Line's trap and an enemy"), Trap && Enemy))
	{
		return false;
	}
	Trap->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("armed, its step sets it off"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestEqual(TEXT("worn: the enemy carries one bleed"), BleedsOn(Enemy), 1);
	const float Triple = TickOf(Enemy);
	TestEqual(FString::Printf(TEXT("worn: it ticks at 3 times the trap's own bleed's %.3f"), Ordinary), Triple,
			  3.0f * Ordinary, 0.01f * Ordinary);
	const float Whole = SecondsLeftOf(Enemy);

	// THE ROW TAKEN OFF, SO THE SECOND TRAP LANDS ONLY ITS OWN BLEED.
	Player.System->SetPoolActions({});
	CataclysmTestWorld::RunClock(World, 1.5f);
	const float Later = SecondsLeftOf(Enemy);
	if (!TestTrue(FString::Printf(TEXT("set-up: 1.5 s later the bleed has %.2f s of %.2f left"), Later, Whole),
				  Later < Whole - 1.0f && BleedsOn(Enemy) == 1))
	{
		return false;
	}
	ACataclysmMinion* Second = ACataclysmMinion::PlaceRowTrap(
		Player.Character, Snare, Enemy->GetActorLocation() + FVector(2.0f * WarSkillsMetre, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a second Snare Line trap 2 m from the enemy"), Second))
	{
		return false;
	}
	Second->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("set-up: the second trap is set off"), Second->StepSkillTrap())
		|| !TestTrue(TEXT("set-up: by the same enemy"), Second->SkillTrapTriggeringEnemy.Get() == Enemy))
	{
		return false;
	}
	TestEqual(TEXT("the trap's own bleed on top leaves one bleed"), BleedsOn(Enemy), 1);
	TestEqual(FString::Printf(TEXT("and does not replace it: it still ticks at the triple %.3f, not the ordinary %.3f"),
							  Triple, Ordinary),
			  TickOf(Enemy), Triple, 0.01f * Ordinary);
	TestEqual(TEXT("it refreshes how long it runs"), SecondsLeftOf(Enemy), Whole, 0.05f);
	return true;
}

// ---------------------------------------------------------------------------
// BATCH 2 OF SKILL ENCHANTMENTS, 2026-12-09 (issue #2882): Impaler's bleed, laid by its trap in a world. The row's
// reading is `Cataclysm.SkillEnchantmentRows.ImpalersBleedLandsEveryTimeAtTwiceItsStrengthOrMore`. A bleed chance is
// read when the blow lands, from whoever the blow is credited to, so only a world shows that the trap's blow reads the
// player's chance and not the trap's.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsImpalerBleedTest,
	"Cataclysm.SkillEnchantmentRows.ImpalersTrapWornLaysItsBleedAtTwiceTheStrengthOfACertainBleed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Impaler has +200% bleed chance, so its bleed lands at twice its strength or more", WORN AS THE REAL ROW: the stat
 * lines the walk equipping a helm carrying it gives, set on the player; Impaler's trap placed and set off by an enemy.
 * The enemy bleeds, and the bleed's stated damage a second is TWICE what the control's is. THE CONTROL, the same layout in
 * its own world with no row and the player's bleed chance at exactly 100: the trap lays a bleed of strength 1. The roll is
 * pinned at 99.9, so only a chance of 100 or more lands, and both do.
 */
bool FCataclysmWarSkillsImpalerBleedTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
	if (!TestNotNull(TEXT("set-up: Bleed is an ailment"), Bleed))
	{
		return false;
	}

	// The bleed's stated damage a second on the enemy that set the trap off, -1 for none, or -2 for a failed set-up.
	const auto BleedLaid = [Bleed](bool bWorn) -> float
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return -2.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedAilmentRoll AlmostNever(99.9f);
		FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
		if (!Player.IsUsable())
		{
			return -2.0f;
		}
		if (bWorn)
		{
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = FName(TEXT("Positive_Your_Impaler_has_200_bleed_chance_so_its_blee"));
			Rolled.Negative = FName(TEXT("Negative_Can_t_use_a_basic_attack"));
			Helm.Enchantments.Add(Rolled);
			Helm.EnchantmentCount = 1;
			TMap<FName, TArray<FCataclysmStatModifier>> Totals;
			UCataclysmItemModifiers::AccumulateEnchantmentsInto(
				Totals, {Helm}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
				UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
			if (!Totals.Contains(FName(Bleed->Stat)))
			{
				return -2.0f;
			}
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
			{
				FCataclysmStatInputs& Line = Inputs.FindOrAdd(Each.Key);
				Line.Base = 0.0f;
				Line.Modifiers = Each.Value;
			}
			Player.System->SetStatInputs(MoveTemp(Inputs));
		}
		else
		{
			Player.System->SetNumericAttributeBase(Bleed->Attribute(), 100.0f);
		}

		ACataclysmMinion* Trap = Player.PlaceImpaler(10.0f);
		ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(10.5f), NAME_None);
		if (!Trap || !Triggering)
		{
			return -2.0f;
		}
		Trap->BeginSkillTrapArming(0.0f);
		if (!Trap->StepSkillTrap())
		{
			return -2.0f;
		}
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Triggering);
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(Bleed->TagName), /*ErrorIfNotFound=*/false);
		if (!Theirs || !Tag.IsValid())
		{
			return -2.0f;
		}
		float Stated = -1.0f;
		for (const FActiveGameplayEffectHandle& Handle : Theirs->GetActiveEffects(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			if (const FActiveGameplayEffect* Active = Theirs->GetActiveGameplayEffect(Handle))
			{
				Stated = FMath::Max(Stated, Active->Spec.GetSetByCallerMagnitude(
												FName(UCataclysmSkillEffects::StatedMagnitudeDataName),
												/*WarnIfNotFound=*/false, -1.0f));
			}
		}
		return Stated;
	};

	const float Worn = BleedLaid(/*bWorn=*/true);
	const float Certain = BleedLaid(/*bWorn=*/false);
	if (!TestTrue(FString::Printf(TEXT("set-up: both traps were placed and set off, and the row gives a bleed chance "
										"(worn %g, control %g)"), Worn, Certain),
				  Worn > -2.0f && Certain > -2.0f))
	{
		return false;
	}
	if (!TestTrue(FString::Printf(TEXT("CONTROL: at a bleed chance of 100 the trap lays a bleed (%g a second)"), Certain),
				  Certain > 0.0f))
	{
		return false;
	}
	TestEqual(FString::Printf(TEXT("worn: the trap's bleed states twice the control's %g a second"), Certain), Worn,
			  2.0f * Certain, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWarSkillsTrapsStatedBleedTest,
	"Cataclysm.WarSkills.ATrapsStatedBleedTakesItsOwnersBleedChance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * PROXIMITY MINE'S OWN CELL, "Ailment=Bleed", placed and set off by an enemy, with the player's bleed chance at nought and
 * at 45: the second bleed is 1.45 times the first (`UCataclysmAilments::LayStated`; the owner's rule of 2026-12-03). The
 * character's own roll is pinned to land, so a bleed rolled apart from the mine's would be the plain one.
 */
bool FCataclysmWarSkillsTrapsStatedBleedTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	const FCataclysmAilmentKind* const Bleed = UCataclysmAilments::KindNamed(TEXT("Bleed"));
	if (!TestNotNull(TEXT("set-up: Bleed is an ailment"), Bleed))
	{
		return false;
	}
	const auto BleedLaid = [Bleed](float OwnChance) -> float
	{
		UWorld* World = MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
		const CataclysmTestWorld::FScopedAilmentRoll OwnLands(0.0f);
		FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
		if (!Player.IsUsable())
		{
			return -1.0f;
		}
		Player.System->SetNumericAttributeBase(Bleed->Attribute(), OwnChance);
		ACataclysmMinion* Mine = ACataclysmMinion::PlaceRowTrap(
			Player.Character, WarSkillsTrapRow(ProximityMineCell, ECataclysmSkillShape::Strike, ECataclysmAbilitySlot::Special,
											   TEXT("Proximity Mine")),
			Player.East(10.0f));
		ACataclysmEnemyCharacter* Triggering = WarSkillsMonsterAt(World, Player.East(10.5f), NAME_None);
		if (!Mine || !Triggering)
		{
			return -1.0f;
		}
		Mine->BeginSkillTrapArming(0.0f);
		return Mine->StepSkillTrap() ? WarSkillsBleedPerSecond(Triggering) : -1.0f;
	};
	const float Plain = BleedLaid(0.0f);
	if (!TestTrue(FString::Printf(TEXT("control: the mine lays its bleed (%g a second)"), Plain), Plain > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("with 45% from the player, 1.45 times"), BleedLaid(45.0f), 1.45f * Plain, 0.001f * Plain);
	return true;
}

// ---------------------------------------------------------------------------
// PROXIMITY MINE THROWN (WAR-DAG-S-3, ruled by the coordinating session 2026-12-09): "Your Proximity Mine can be thrown
// up to 10 metres instead of planted at your feet". `trap_thrown_metres`, read by `UCataclysmSkillTemplate::TrapThrownCm`
// where `PlaceItsTrapInstead` places the trap.
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/** Proximity Mine's tags, as `game/Data/WeaponSkills.csv` holds them for `War_Dagger_Special`. */
	const TCHAR* const ThrownTrapMineTags = TEXT("Item.Weapon.Dagger, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, "
												 "Stat.Offense.Global, Type.Trap, Slot.Special");

	/** The scope the enchantment row states: Proximity Mine's weapon, damage type and slot. */
	const TCHAR* const ThrownTrapMineScope = TEXT("Item.Weapon.Dagger, Element.War, Slot.Special");

	/** Impaler's tags, a trap row of another weapon on another slot, as the W8 tests above give it. */
	const TCHAR* const ThrownTrapImpalerTags =
		TEXT("Item.Weapon.Spear, Element.War, Type.Strike, Type.Melee, Keyword.CC, Type.Trap, Slot.Heavy");

	/** `trap_thrown_metres` of `Metres` on `Player`, scoped as the row is, and no other stat line. */
	void ThrownTrapCarry(const FWarSkillsRowTrapper& Player, float Metres)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Metres;
		Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(ThrownTrapMineScope);
		FCataclysmStatInputs Line;
		Line.Base = 0.0f;
		Line.Modifiers.Add(Row);
		TMap<FName, FCataclysmStatInputs> Stats;
		Stats.Add(FName(UCataclysmSkillTemplate::TrapThrownMetresStat), Line);
		Player.System->SetStatInputs(MoveTemp(Stats));
	}

	/** A strike reading `Cell` with `Tags`, granted on `Slot` and named `Name`, or null. */
	UCataclysmStrikeSkill* ThrownTrapGrant(const FWarSkillsRowTrapper& Player, ECataclysmAbilitySlot Slot,
										   const TCHAR* Name, const TCHAR* Cell, const TCHAR* Tags)
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Strike)
		{
			Strike->SkillName = Name;
			Strike->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Strike;
	}

	/** Proximity Mine, granted on the Special key. */
	UCataclysmStrikeSkill* ThrownTrapMine(const FWarSkillsRowTrapper& Player)
	{
		return ThrownTrapGrant(Player, ECataclysmAbilitySlot::Special, TEXT("Proximity Mine"), ProximityMineCell,
							   ThrownTrapMineTags);
	}

	/**
	 * `Player`'s one standing skill trap after a use of `Skill` aimed at `Aim`, or null when the use did not place
	 * exactly one.
	 */
	ACataclysmMinion* ThrownTrapPlacedBy(FAutomationTestBase& Test, const FWarSkillsRowTrapper& Player,
										 UCataclysmSkillTemplate* Skill, const FVector& Aim)
	{
		Test.TestTrue(TEXT("the use is made"), WarSkillsUseAimedAt(Player.System, Skill, Aim));
		const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(Player.Character);
		return Test.TestEqual(TEXT("the use placed one trap"), Placed.Num(), 1) ? Placed[0] : nullptr;
	}

	/** Metres along the ground from `Player`'s place to `Trap`'s. */
	float ThrownTrapMetresOut(const FWarSkillsRowTrapper& Player, const ACataclysmMinion* Trap)
	{
		return FVector::Dist2D(Trap->GetActorLocation(), Player.Character->GetActorLocation()) / WarSkillsMetre;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownTrapReachTest,
	"Cataclysm.ThrownTrap.AMineGoesToTheAimOnlyWithItsStatAndNeverPastTheStatsReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Four players, each using one trap row once, aimed east. THE CONTROL: Proximity Mine with no `trap_thrown_metres` aimed
 * 6 m out is planted at the feet, within half a metre. With 10 metres scoped to Proximity Mine: aimed 6 m out, the mine
 * lands 6 m out, on the line to the aim; aimed 20 m out, it lands 10 m out, the stat's reach and no further. THE
 * SECOND CONTROL: Impaler, a trap row of another weapon and slot, on a player carrying the same row, aimed 6 m out, is
 * planted at the feet, because the row's scope does not reach it.
 */
bool FCataclysmThrownTrapReachTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Planter(World, FVector(0.0f, 0.0f, 0.0f));
	FWarSkillsRowTrapper Near(World, FVector(0.0f, 3000.0f, 0.0f));
	FWarSkillsRowTrapper Far(World, FVector(0.0f, 6000.0f, 0.0f));
	FWarSkillsRowTrapper Other(World, FVector(0.0f, 9000.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: four players"),
				  Planter.IsUsable() && Near.IsUsable() && Far.IsUsable() && Other.IsUsable()))
	{
		return false;
	}
	ThrownTrapCarry(Near, 10.0f);
	ThrownTrapCarry(Far, 10.0f);
	ThrownTrapCarry(Other, 10.0f);
	UCataclysmStrikeSkill* PlanterMine = ThrownTrapMine(Planter);
	UCataclysmStrikeSkill* NearMine = ThrownTrapMine(Near);
	UCataclysmStrikeSkill* FarMine = ThrownTrapMine(Far);
	UCataclysmStrikeSkill* Impaler = ThrownTrapGrant(Other, ECataclysmAbilitySlot::Heavy, TEXT("Impaler"), ImpalerCell,
													 ThrownTrapImpalerTags);
	if (!TestTrue(TEXT("set-up: the four strikes granted"), PlanterMine && NearMine && FarMine && Impaler))
	{
		return false;
	}
	TestEqual(TEXT("set-up: no row, no throw"), PlanterMine->TrapThrownCm(), 0.0f, 0.01f);
	TestEqual(TEXT("set-up: the row gives Proximity Mine 10 m"), NearMine->TrapThrownCm(), 1000.0f, 0.01f);
	TestEqual(TEXT("set-up: and Impaler nothing"), Impaler->TrapThrownCm(), 0.0f, 0.01f);

	if (const ACataclysmMinion* Planted = ThrownTrapPlacedBy(*this, Planter, PlanterMine, Planter.East(6.0f)))
	{
		TestTrue(FString::Printf(TEXT("control: with no row the mine is planted at the feet (%.2f m out)"),
								 ThrownTrapMetresOut(Planter, Planted)),
				 ThrownTrapMetresOut(Planter, Planted) < 0.5f);
	}
	if (const ACataclysmMinion* Thrown = ThrownTrapPlacedBy(*this, Near, NearMine, Near.East(6.0f)))
	{
		TestEqual(TEXT("aimed 6 m out, the mine lands 6 m out"), ThrownTrapMetresOut(Near, Thrown), 6.0f, 0.01f);
		TestEqual(TEXT("on the line to the aim"), Thrown->GetActorLocation().Y, Near.Character->GetActorLocation().Y,
				  0.1);
	}
	if (const ACataclysmMinion* Thrown = ThrownTrapPlacedBy(*this, Far, FarMine, Far.East(20.0f)))
	{
		TestEqual(TEXT("aimed 20 m out, the mine lands at the stat's 10 m and no further"),
				  ThrownTrapMetresOut(Far, Thrown), 10.0f, 0.01f);
	}
	if (const ACataclysmMinion* Planted = ThrownTrapPlacedBy(*this, Other, Impaler, Other.East(6.0f)))
	{
		TestTrue(FString::Printf(TEXT("control: Impaler, outside the row's scope, is planted at the feet (%.2f m out)"),
								 ThrownTrapMetresOut(Other, Planted)),
				 ThrownTrapMetresOut(Other, Planted) < 0.5f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownTrapFloorTest,
	"Cataclysm.ThrownTrap.AThrownMineLandsOnTheFloorUnderWhereItFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor 40 m square with its top at nought, and on it a raised block 6 m square whose top is 60 cm higher, centred
 * 10 m east of the first player. THE CONTROL: a mine planted at the feet, its height noted. Thrown 10 m east, onto the
 * block, the mine stands 60 cm higher than the planted one, as high above the block as the planted one is above the
 * floor. Thrown 10 m east from 15 m east of the floor's centre, past the floor's edge at 20 m where there is no
 * floor, it is left at the planted one's height.
 */
bool FCataclysmThrownTrapFloorTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	constexpr float RaisedCm = 60.0f;
	AActor* Floor = WarSkillsWall(World, FVector(0.0f, 0.0f, -20.0f), FVector(2000.0f, 2000.0f, 20.0f));
	AActor* Block = WarSkillsWall(World, FVector(1000.0f, 0.0f, RaisedCm / 2.0f), FVector(300.0f, 300.0f, RaisedCm / 2.0f));
	if (!TestTrue(TEXT("set-up: the floor and the raised block"), Floor && Block))
	{
		return false;
	}
	FWarSkillsRowTrapper Planter(World, FVector(0.0f, -1000.0f, 100.0f));
	FWarSkillsRowTrapper Thrower(World, FVector(0.0f, 0.0f, 100.0f));
	FWarSkillsRowTrapper Edge(World, FVector(1500.0f, 1000.0f, 100.0f));
	if (!TestTrue(TEXT("set-up: three players"), Planter.IsUsable() && Thrower.IsUsable() && Edge.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the three stand at one height"), Thrower.Character->GetActorLocation().Z,
			  Planter.Character->GetActorLocation().Z, 0.1);
	TestEqual(TEXT("set-up: the three stand at one height, the third too"), Edge.Character->GetActorLocation().Z,
			  Planter.Character->GetActorLocation().Z, 0.1);
	ThrownTrapCarry(Thrower, 10.0f);
	ThrownTrapCarry(Edge, 10.0f);
	UCataclysmStrikeSkill* PlanterMine = ThrownTrapMine(Planter);
	UCataclysmStrikeSkill* ThrowerMine = ThrownTrapMine(Thrower);
	UCataclysmStrikeSkill* EdgeMine = ThrownTrapMine(Edge);
	if (!TestTrue(TEXT("set-up: the three mines granted"), PlanterMine && ThrowerMine && EdgeMine))
	{
		return false;
	}

	const ACataclysmMinion* Planted = ThrownTrapPlacedBy(*this, Planter, PlanterMine, Planter.East(10.0f));
	const ACataclysmMinion* OnTheBlock = ThrownTrapPlacedBy(*this, Thrower, ThrowerMine, Thrower.East(10.0f));
	const ACataclysmMinion* PastTheEdge = ThrownTrapPlacedBy(*this, Edge, EdgeMine, Edge.East(10.0f));
	if (!Planted || !OnTheBlock || !PastTheEdge)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the control was planted at the feet"), ThrownTrapMetresOut(Planter, Planted) < 0.5f);
	TestEqual(TEXT("set-up: the mine thrown onto the block is over it, 10 m out"),
			  ThrownTrapMetresOut(Thrower, OnTheBlock), 10.0f, 0.01f);
	TestEqual(TEXT("set-up: the mine thrown past the edge is 10 m out, at 25 m, past the floor's 20 m"),
			  ThrownTrapMetresOut(Edge, PastTheEdge), 10.0f, 0.01f);
	TestEqual(TEXT("thrown onto the block, the mine stands 60 cm higher than one planted at the feet"),
			  OnTheBlock->GetActorLocation().Z - Planted->GetActorLocation().Z, static_cast<double>(RaisedCm), 0.5);
	TestEqual(TEXT("thrown past the floor's edge, it is left at the planted mine's height"),
			  PastTheEdge->GetActorLocation().Z, Planted->GetActorLocation().Z, 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownTrapGoesOffTest,
	"Cataclysm.ThrownTrap.AThrownMineArmsAndGoesOffWhereItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Proximity Mine thrown 6 m east with 10 metres scoped to it, an enemy standing 6.5 m east and another 1 m east, where
 * a planted mine would have gone off. Placed, the mine is still arming: its step does nothing and neither enemy is
 * hurt. After 0.6 seconds, past the row's 0.5 s arming, its step sets it off once: the enemy by where it landed is
 * hurt, and the enemy by the feet, 5 m from the mine and outside its 3 m blast, is untouched.
 */
bool FCataclysmThrownTrapGoesOffTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	ThrownTrapCarry(Player, 10.0f);
	UCataclysmStrikeSkill* Mine = ThrownTrapMine(Player);
	ACataclysmEnemyCharacter* ByTheLanding = WarSkillsStillMonsterAt(World, Player.East(6.5f));
	ACataclysmEnemyCharacter* ByTheFeet = WarSkillsStillMonsterAt(World, Player.East(1.0f));
	if (!TestTrue(TEXT("set-up: the mine and two enemies"), Mine && ByTheLanding && ByTheFeet))
	{
		return false;
	}
	ACataclysmMinion* Thrown = ThrownTrapPlacedBy(*this, Player, Mine, Player.East(6.0f));
	if (!Thrown)
	{
		return false;
	}
	TestEqual(TEXT("set-up: the mine landed 6 m out"), ThrownTrapMetresOut(Player, Thrown), 6.0f, 0.01f);
	TestTrue(TEXT("it casts Proximity Mine's row"), Thrown->bSkillTrapCastsItsOwnRow
				 && Thrown->SkillTrapOwnRow.Name == TEXT("Proximity Mine"));

	TestFalse(TEXT("placed, it is still arming"), Thrown->bSkillTrapArmed);
	TestFalse(TEXT("its step does nothing while it arms"), Thrown->StepSkillTrap());
	TestEqual(TEXT("the enemy by where it landed is not hurt yet"), WarSkillsHealthLost(ByTheLanding), 0.0f, 0.01f);

	World->TimeSeconds += 0.6f;
	TestTrue(TEXT("0.6 s later its step sets it off"), Thrown->StepSkillTrap());
	TestTrue(TEXT("it armed"), Thrown->bSkillTrapArmed);
	TestEqual(TEXT("it went off once"), Thrown->SkillTrapTriggersMade, 1);
	TestTrue(FString::Printf(TEXT("the enemy by where it landed is hurt (%.1f)"), WarSkillsHealthLost(ByTheLanding)),
			 WarSkillsHealthLost(ByTheLanding) > 0.0f);
	TestEqual(TEXT("the enemy by the feet, 5 m from the mine, is untouched"), WarSkillsHealthLost(ByTheFeet), 0.0f,
			  0.01f);
	return true;
}

// ---------------------------------------------------------------------------
// SMOKE BOMB THROWN (WAR-DAG-P-4, issue #3115, accepted by the coordinating session 2026-12-10): "Your Smoke Bomb is
// thrown up to 10 metres and you blink into the cloud". `buff_ground_thrown_metres`, read by
// `UCataclysmSkillTemplate::BuffGroundThrownCm` where `UCataclysmSelfBuffSkill::ActivateAbility` lays its ground. A wall
// stops the blink and not the cloud (ruled 2026-12-10, option (a)).
// ---------------------------------------------------------------------------

namespace CataclysmWarSkillsTest
{
	/** Smoke Bomb's tags, as `game/Data/WeaponSkills.csv` holds them for `War_Dagger_Support`. */
	const TCHAR* const ThrownSmokeTags = TEXT("Item.Weapon.Dagger, Element.War, Type.AOE.PointBlank, "
											  "Stat.Defense.Evasion, Keyword.CC, Slot.Support");

	/** The scope the enchantment row states: Smoke Bomb's weapon, damage type and slot. */
	const TCHAR* const ThrownSmokeScope = TEXT("Item.Weapon.Dagger, Element.War, Slot.Support");

	/** A support self buff of another weapon, for the control the row's scope must not reach. */
	const TCHAR* const ThrownSmokeAxeTags = TEXT("Item.Weapon.Axe, Element.War, Slot.Support");

	/**
	 * `buff_ground_thrown_metres` of `Metres` on `Player`, scoped as the row is.
	 *
	 * AS A LINE THE GEAR REFRESH GATHERS (`AddSkillBuffStatLine`), AND NOT BY `SetStatInputs`. Smoke Bomb's cell grants
	 * `evasion:flat:20`, and laying that grant at the cast refreshes the whole stat line from what the refresh gathers
	 * (`UCataclysmEquipmentComponent::RefreshAttributes`), BEFORE the throw reads its stat: the window of 2026-12-10 at
	 * 66f8f9881 gave the row by `SetStatInputs`, the refresh erased it, and every cloud landed at the feet. In play the
	 * row is an enchantment on worn gear, which the refresh also gathers; no hand-built item can carry this row until
	 * its line is in the design workbook, so worn gear is NOT what these tests measure.
	 */
	void ThrownSmokeCarry(const FWarSkillsRowTrapper& Player, float Metres)
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Metres;
		Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(ThrownSmokeScope);
		Player.System->AddSkillBuffStatLine(FName(UCataclysmSkillTemplate::BuffGroundThrownMetresStat), Row);
	}

	/** A self buff reading Smoke Bomb's cell with `Tags`, granted on the Support key, or null. */
	UCataclysmSelfBuffSkill* ThrownSmokeGrant(const FWarSkillsRowTrapper& Player, const TCHAR* Tags = ThrownSmokeTags)
	{
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSelfBuffSkill* Buff = Spec ? Cast<UCataclysmSelfBuffSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Buff)
		{
			Buff->SkillName = TEXT("Smoke Bomb");
			Buff->Params = UCataclysmSkillShapes::ParseParams(SmokeBombCell);
			Buff->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Buff;
	}

	/**
	 * The cloud a use of `Bomb` aimed at `Aim` laid, or null when the use was not made or laid none. AND, AFTER THE USE,
	 * `Bomb` STILL READS `ReachCm`: the cast's own grant refreshes the stat line before the throw reads it, so a row the
	 * refresh does not gather is gone by then, and this says so by name rather than as a cloud at the feet.
	 */
	ACataclysmGroundZone* ThrownSmokeCloud(FAutomationTestBase& Test, const FWarSkillsRowTrapper& Player,
										   UCataclysmSelfBuffSkill* Bomb, const FVector& Aim, float ReachCm)
	{
		Test.TestTrue(TEXT("the use is made"), WarSkillsUseAimedAt(Player.System, Bomb, Aim));
		if (Bomb)
		{
			Test.TestEqual(FString::Printf(TEXT("set-up: after the use, the bomb still reads %.0f cm of reach"), ReachCm),
						   Bomb->BuffGroundThrownCm(), ReachCm, 0.01f);
		}
		ACataclysmGroundZone* Cloud = Bomb ? Bomb->CloudLaidThisCast() : nullptr;
		Test.TestNotNull(TEXT("the use laid a cloud"), Cloud);
		return Cloud;
	}

	/** Metres along the ground from `From` to `Actor`'s place. */
	float ThrownSmokeMetresFrom(const FVector& From, const AActor* Actor)
	{
		return FVector::Dist2D(Actor->GetActorLocation(), From) / WarSkillsMetre;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownSmokeReachTest,
	"Cataclysm.ThrownSmoke.ASmokeBombGoesToTheAimAndTheThrowerBlinksIntoIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Four players, each using one support self buff that lays Smoke Bomb's cloud, aimed east, with nothing in the way.
 * THE CONTROL: Smoke Bomb with no `buff_ground_thrown_metres`, aimed 6 m out, lays its cloud at the feet and the player
 * does not move. With 10 metres scoped to Smoke Bomb: aimed 6 m out, the cloud lands 6 m out, on the line to the aim,
 * and the player stands in it, one cloud only; aimed 20 m out, cloud and player are 10 m out, the stat's reach and no
 * further. THE SECOND CONTROL: the same cell with an Axe's tags, on a player carrying the same row, is not thrown.
 */
bool FCataclysmThrownSmokeReachTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Planter(World, FVector(0.0f, 0.0f, 0.0f));
	FWarSkillsRowTrapper Near(World, FVector(0.0f, 3000.0f, 0.0f));
	FWarSkillsRowTrapper Far(World, FVector(0.0f, 6000.0f, 0.0f));
	FWarSkillsRowTrapper Other(World, FVector(0.0f, 9000.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: four players"),
				  Planter.IsUsable() && Near.IsUsable() && Far.IsUsable() && Other.IsUsable()))
	{
		return false;
	}
	ThrownSmokeCarry(Near, 10.0f);
	ThrownSmokeCarry(Far, 10.0f);
	ThrownSmokeCarry(Other, 10.0f);
	UCataclysmSelfBuffSkill* PlanterBomb = ThrownSmokeGrant(Planter);
	UCataclysmSelfBuffSkill* NearBomb = ThrownSmokeGrant(Near);
	UCataclysmSelfBuffSkill* FarBomb = ThrownSmokeGrant(Far);
	UCataclysmSelfBuffSkill* AxeBomb = ThrownSmokeGrant(Other, ThrownSmokeAxeTags);
	if (!TestTrue(TEXT("set-up: the four buffs granted"), PlanterBomb && NearBomb && FarBomb && AxeBomb))
	{
		return false;
	}
	TestEqual(TEXT("set-up: no row, no throw"), PlanterBomb->BuffGroundThrownCm(), 0.0f, 0.01f);
	TestEqual(TEXT("set-up: the row gives Smoke Bomb 10 m"), NearBomb->BuffGroundThrownCm(), 1000.0f, 0.01f);
	TestEqual(TEXT("set-up: and the Axe's buff nothing"), AxeBomb->BuffGroundThrownCm(), 0.0f, 0.01f);

	const FVector PlanterHome = Planter.Character->GetActorLocation();
	if (const ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Planter, PlanterBomb, Planter.East(6.0f), 0.0f))
	{
		TestTrue(FString::Printf(TEXT("control: with no row the cloud is at the feet (%.2f m out)"),
								 ThrownSmokeMetresFrom(PlanterHome, Cloud)),
				 ThrownSmokeMetresFrom(PlanterHome, Cloud) < 0.5f);
		TestTrue(FString::Printf(TEXT("control: and the player has not moved (%.2f m)"),
								 ThrownSmokeMetresFrom(PlanterHome, Planter.Character)),
				 ThrownSmokeMetresFrom(PlanterHome, Planter.Character) < 0.01f);
	}

	const FVector NearHome = Near.Character->GetActorLocation();
	if (const ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Near, NearBomb, Near.East(6.0f), 1000.0f))
	{
		TestEqual(TEXT("aimed 6 m out, the cloud lands 6 m out"), ThrownSmokeMetresFrom(NearHome, Cloud), 6.0f, 0.01f);
		TestEqual(TEXT("on the line to the aim"), Cloud->GetActorLocation().Y, NearHome.Y, 0.1);
		TestTrue(FString::Printf(TEXT("and the player blinked into it (%.2f m from its centre)"),
								 FVector::Dist2D(Cloud->GetActorLocation(), Near.Character->GetActorLocation())
									 / WarSkillsMetre),
				 FVector::Dist2D(Cloud->GetActorLocation(), Near.Character->GetActorLocation()) < 0.1f * WarSkillsMetre);
		TestEqual(TEXT("one cloud, moved and not copied"), WarSkillsZonesOf(World, Near.Character), 1);
	}

	const FVector FarHome = Far.Character->GetActorLocation();
	if (const ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Far, FarBomb, Far.East(20.0f), 1000.0f))
	{
		TestEqual(TEXT("aimed 20 m out, the cloud lands at the stat's 10 m and no further"),
				  ThrownSmokeMetresFrom(FarHome, Cloud), 10.0f, 0.01f);
		TestEqual(TEXT("and the player is 10 m out with it"), ThrownSmokeMetresFrom(FarHome, Far.Character), 10.0f,
				  0.1f);
	}

	const FVector OtherHome = Other.Character->GetActorLocation();
	if (const ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Other, AxeBomb, Other.East(6.0f), 0.0f))
	{
		TestTrue(FString::Printf(TEXT("control: an Axe's buff, outside the row's scope, lays its cloud at the feet "
									  "(%.2f m out)"),
								 ThrownSmokeMetresFrom(OtherHome, Cloud)),
				 ThrownSmokeMetresFrom(OtherHome, Cloud) < 0.5f);
		TestTrue(TEXT("control: and its player has not moved"),
				 ThrownSmokeMetresFrom(OtherHome, Other.Character) < 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownSmokeWallTest,
	"Cataclysm.ThrownSmoke.AWallStopsTheBlinkButNotTheCloud",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-12-10, option (a). A wall 40 cm thick whose near face is 2.8 m east of the
 * player, and Smoke Bomb carrying 10 metres aimed 6 m east, past it. The cloud lands 6 m out, on the far side, as a throw
 * goes over what stands between; the player moved east, so the blink was made, and stopped on the near side of the wall.
 */
bool FCataclysmThrownSmokeWallTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	AActor* Wall = WarSkillsWall(World, FVector(300.0f, 0.0f, 0.0f), FVector(20.0f, 400.0f, 400.0f));
	if (!TestTrue(TEXT("set-up: a player and a wall"), Player.IsUsable() && Wall))
	{
		return false;
	}
	ThrownSmokeCarry(Player, 10.0f);
	UCataclysmSelfBuffSkill* Bomb = ThrownSmokeGrant(Player);
	if (!TestNotNull(TEXT("set-up: Smoke Bomb granted"), Bomb))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the row gives Smoke Bomb 10 m"), Bomb->BuffGroundThrownCm(), 1000.0f, 0.01f);
	const FVector Home = Player.Character->GetActorLocation();
	const ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Player, Bomb, Player.East(6.0f), 1000.0f);
	if (!Cloud)
	{
		return false;
	}
	const double ArrivedX = Player.Character->GetActorLocation().X - Home.X;
	TestEqual(TEXT("the cloud lands 6 m out, past the wall"), ThrownSmokeMetresFrom(Home, Cloud), 6.0f, 0.01f);
	TestTrue(FString::Printf(TEXT("the player blinked east (%.0f cm)"), ArrivedX), ArrivedX > 50.0);
	TestTrue(FString::Printf(TEXT("and stopped on the near side of the wall, whose face is at 280 cm (%.0f cm)"),
							 ArrivedX),
			 ArrivedX < 280.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownSmokeThroughACreatureTest,
	"Cataclysm.ClearsBodies.ASmokeBombsBlinkPassesThroughACreature",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "A Leap and a Blink clear a ring of bodies" (the design, section XI, built 2026-12-13), and Smoke Bomb's thrown blink is
 * a Blink (the coordinating session, 2026-12-13). A creature stands on the line 3 m east of the player, and Smoke Bomb
 * carrying 10 metres is aimed 6 m east, past it: the cloud lands 6 m out, and the player blinks through the creature
 * into it. `Cataclysm.ThrownSmoke.AWallStopsTheBlinkButNotTheCloud` is the wall that still stops it. Prints "SMOKE BLINK
 * THROUGH".
 */
bool FCataclysmThrownSmokeThroughACreatureTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* InTheWay = Player.IsUsable() ? WarSkillsStillMonsterAt(World, Player.East(3.0f)) : nullptr;
	if (!TestTrue(TEXT("set-up: a player and a creature on the line"), Player.IsUsable() && InTheWay))
	{
		return false;
	}
	ThrownSmokeCarry(Player, 10.0f);
	UCataclysmSelfBuffSkill* Bomb = ThrownSmokeGrant(Player);
	if (!TestNotNull(TEXT("set-up: Smoke Bomb granted"), Bomb))
	{
		return false;
	}
	const FVector Home = Player.Character->GetActorLocation();
	const ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Player, Bomb, Player.East(6.0f), 1000.0f);
	if (!Cloud)
	{
		return false;
	}
	const float Blinked = ThrownSmokeMetresFrom(Home, Player.Character);
	AddInfo(FString::Printf(TEXT("SMOKE BLINK THROUGH: the cloud %.2f m out; the player blinked %.2f m, through the "
								 "creature at 3 m"),
							ThrownSmokeMetresFrom(Home, Cloud), Blinked));
	TestEqual(TEXT("the cloud lands 6 m out"), ThrownSmokeMetresFrom(Home, Cloud), 6.0f, 0.01f);
	TestEqual(TEXT("**the player blinks through the creature into the cloud, 6 m out**"), Blinked, 6.0f, 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownSmokeFloorTest,
	"Cataclysm.ThrownSmoke.AThrownCloudLandsOnTheFloorUnderWhereItFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A floor 40 m square with its top at nought, and on it a raised block 6 m square whose top is 60 cm higher, centred
 * 10 m east of the thrower. THE CONTROL: a Smoke Bomb with no row lays its cloud at the feet, its height noted. Thrown
 * 10 m east, onto the block, the cloud stands 60 cm higher than the control's, through the landing rule the thrown mine
 * shares (`ThrownLandingWithin`). Where the thrower's blink ends does not matter here: the block's side may stop it.
 */
bool FCataclysmThrownSmokeFloorTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	constexpr float RaisedCm = 60.0f;
	AActor* Floor = WarSkillsWall(World, FVector(0.0f, 0.0f, -20.0f), FVector(2000.0f, 2000.0f, 20.0f));
	AActor* Block = WarSkillsWall(World, FVector(1000.0f, 0.0f, RaisedCm / 2.0f), FVector(300.0f, 300.0f, RaisedCm / 2.0f));
	if (!TestTrue(TEXT("set-up: the floor and the raised block"), Floor && Block))
	{
		return false;
	}
	FWarSkillsRowTrapper Planter(World, FVector(0.0f, -1000.0f, 100.0f));
	FWarSkillsRowTrapper Thrower(World, FVector(0.0f, 0.0f, 100.0f));
	if (!TestTrue(TEXT("set-up: two players"), Planter.IsUsable() && Thrower.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the two stand at one height"), Thrower.Character->GetActorLocation().Z,
			  Planter.Character->GetActorLocation().Z, 0.1);
	ThrownSmokeCarry(Thrower, 10.0f);
	UCataclysmSelfBuffSkill* PlanterBomb = ThrownSmokeGrant(Planter);
	UCataclysmSelfBuffSkill* ThrowerBomb = ThrownSmokeGrant(Thrower);
	if (!TestTrue(TEXT("set-up: the two buffs granted"), PlanterBomb && ThrowerBomb))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the row gives the thrower's Smoke Bomb 10 m"), ThrowerBomb->BuffGroundThrownCm(), 1000.0f,
			  0.01f);
	const FVector PlanterHome = Planter.Character->GetActorLocation();
	const FVector ThrowerHome = Thrower.Character->GetActorLocation();
	const ACataclysmGroundZone* AtTheFeet = ThrownSmokeCloud(*this, Planter, PlanterBomb, Planter.East(10.0f), 0.0f);
	const ACataclysmGroundZone* OnTheBlock = ThrownSmokeCloud(*this, Thrower, ThrowerBomb, Thrower.East(10.0f), 1000.0f);
	if (!AtTheFeet || !OnTheBlock)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the control's cloud is at the feet"), ThrownSmokeMetresFrom(PlanterHome, AtTheFeet) < 0.5f);
	TestEqual(TEXT("set-up: the thrown cloud is over the block, 10 m out"), ThrownSmokeMetresFrom(ThrowerHome, OnTheBlock),
			  10.0f, 0.01f);
	TestEqual(TEXT("thrown onto the block, the cloud stands 60 cm higher than one laid at the feet"),
			  OnTheBlock->GetActorLocation().Z - AtTheFeet->GetActorLocation().Z, static_cast<double>(RaisedCm), 0.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownSmokeCrippleTest,
	"Cataclysm.ThrownSmoke.TheThrownCloudCripplesWhereItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Smoke Bomb carrying 10 metres, aimed 6 m east. An enemy stands 6 m east and 2 m north, inside the 5 m cloud where it
 * lands and off the blink's line; another stands 2 m west of the start, 8 m from the cloud, where a cloud laid at the
 * feet would have reached it. Swept once, the cloud cripples the enemy where it landed and not the one by the start.
 */
bool FCataclysmThrownSmokeCrippleTest::RunTest(const FString&)
{
	using namespace CataclysmWarSkillsTest;
	UWorld* World = MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FWarSkillsRowTrapper Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	ThrownSmokeCarry(Player, 10.0f);
	UCataclysmSelfBuffSkill* Bomb = ThrownSmokeGrant(Player);
	ACataclysmEnemyCharacter* ByTheLanding =
		WarSkillsStillMonsterAt(World, Player.East(6.0f) + FVector(0.0f, 2.0f * WarSkillsMetre, 0.0f));
	ACataclysmEnemyCharacter* ByTheStart = WarSkillsStillMonsterAt(World, Player.East(-2.0f));
	const FGameplayTag Cripple = WarSkillsCrippleTag();
	if (!TestTrue(TEXT("set-up: the buff, two enemies and the Cripple tag"),
				  Bomb && ByTheLanding && ByTheStart && Cripple.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the row gives Smoke Bomb 10 m"), Bomb->BuffGroundThrownCm(), 1000.0f, 0.01f);
	ACataclysmGroundZone* Cloud = ThrownSmokeCloud(*this, Player, Bomb, Player.East(6.0f), 1000.0f);
	if (!Cloud)
	{
		return false;
	}
	TestFalse(TEXT("control: before the cloud sweeps, the enemy by the landing is not crippled"),
			  UCataclysmSkillEffects::HasTag(ByTheLanding, Cripple));
	Cloud->Sweep();
	TestTrue(TEXT("swept, the enemy by where the cloud landed is crippled"),
			 UCataclysmSkillEffects::HasTag(ByTheLanding, Cripple));
	TestFalse(TEXT("and the enemy by the start, 8 m from the cloud, is not"),
			  UCataclysmSkillEffects::HasTag(ByTheStart, Cripple));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
