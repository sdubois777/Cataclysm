// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/BoxComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The War and Death skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-18 (code only: no item rolls them until the design workbook's rows are written):
 *
 * - WAR-SW-U-1, "Each strike of your Bladestorm also throws a blade at the nearest enemy beyond its reach, within 10
 *   meters". `strike_throws_beyond_reach_metres`.
 * - WAR-WHP-P-3, "Your Entangle ties its target to the nearest other enemy within 6 meters; both share its Cripple and
 *   damage taken". `debuff_ties_to_nearest_metres`.
 * - DTH-GAX-S-3, "Shallow Graves' husks rise at the feet of the 4 enemies nearest the point, holding each in place for 1
 *   second". `summon_rises_at_enemies_pin_seconds`.
 * - WAR-FST-M-3, "When your Bull Rush hits a wall, you rebound and charge 5 metres back in the reflected direction".
 *   `charge_rebounds_metres`.
 * - DTH-XB-S-2, "Your Effigy looses a bolt at the nearest enemy within 14 meters every second for 40%-60% weapon damage".
 *   `deployable_shoots_weapon_percent`.
 *
 * All under `Cataclysm.WarDeathDelivery.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row is
 * scoped by the skill's three tags, as the workbook's row will be. EVERY BODY IS A REAL CHARACTER: the user on the
 * players' side, the enemies on the monsters' side. A skill used with no player controller is aimed along its user's
 * facing, which is +X here. The helpers are `CataclysmDemonicDeliveryTests.cpp`'s, in a namespace of this file's own,
 * since a unity build joins .cpp files.
 */
namespace CataclysmWarDeathDeliveryTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 60.0f * M;

	/** Bladestorm, the War Sword's ultimate, verbatim, and its 57.14%. */
	constexpr const TCHAR* BladestormCell = TEXT("Radius=3; Angle=360; Duration=3; Interval=0.5; Ailment=Bleed; "
												 "ArmourRemoved=20; ArmourRemovedDuration=6; ArmourRemovedCap=5");
	constexpr const TCHAR* BladestormTags = TEXT("Item.Weapon.Sword, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, "
												 "Stat.Defense.Armor, Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* BladestormRowTags = TEXT("Item.Weapon.Sword, Element.War, Slot.Ultimate");
	constexpr float BladestormPercent = 57.14f;

	/** Entangle, the War Whip's support, verbatim. A Support skill states no damage (-1). */
	constexpr const TCHAR* EntangleCell = TEXT("Range=10; MaxTargets=1; Effect=Cripple; EffectMagnitude=50; EffectDuration=5; "
											   "DamageTakenIncreased=20; DamageTakenIncreasedDuration=5");
	constexpr const TCHAR* EntangleTags =
		TEXT("Item.Weapon.Whip, Element.War, Keyword.CC, Stat.Offense.Global, Type.Debuff, Slot.Support");
	constexpr const TCHAR* EntangleRowTags = TEXT("Item.Weapon.Whip, Element.War, Slot.Support");

	/** Shallow Graves, the Death Greataxe's special, verbatim. */
	constexpr const TCHAR* ShallowGravesCell =
		TEXT("Range=10; Radius=4; Count=4; Duration=8; Minions=Husk:4; FervourReserve=3; Taunts=1");
	constexpr const TCHAR* ShallowGravesTags = TEXT("Item.Weapon.Greataxe, Element.Death, Type.Minion, Type.Summon, "
													"Keyword.Summon, Keyword.CC, Slot.Special");
	constexpr const TCHAR* ShallowGravesRowTags = TEXT("Item.Weapon.Greataxe, Element.Death, Slot.Special");

	/** Bull Rush, the War Fist's movement, verbatim. */
	constexpr const TCHAR* BullRushCell =
		TEXT("Mode=Charge; Range=10; Radius=2; Duration=1.1; Knockback=2; Immune=CrowdControl");
	constexpr const TCHAR* BullRushTags =
		TEXT("Item.Weapon.Fist, Element.War, Type.Strike, Type.Melee, Keyword.CC, Keyword.Charge, Slot.Movement");
	constexpr const TCHAR* BullRushRowTags = TEXT("Item.Weapon.Fist, Element.War, Slot.Movement");

	/** Effigy, the Death Crossbow's special, verbatim. */
	constexpr const TCHAR* EffigyCell = TEXT("Range=14; Radius=8; Count=1; Duration=5; Interval=1; Minions=Effigy:1; "
											 "FervourReserve=5; Taunts=1; SiphonsAround=1");
	constexpr const TCHAR* EffigyTags = TEXT("Item.Weapon.Crossbow, Element.Death, Type.Deployable, Type.Minion, Keyword.CC, "
											 "Type.Ranged, Slot.Special");
	constexpr const TCHAR* EffigyRowTags = TEXT("Item.Weapon.Crossbow, Element.Death, Slot.Special");

	/** One flat stat line a body carries, scoped by a tag cell (empty for every skill). */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character on `Team`'s side at `Where`, facing +X, with `Health`, 100 attack damage and a mana pool. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				// AND A CLASS RESOURCE POOL OF 150 FOR THE USER, so a summon has room to reserve, as
				// `CataclysmDeathSkillsTests.cpp`'s summoner has.
				if (Team == ECataclysmTeam::Players)
				{
					if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
					{
						System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
					}
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
													150.0f);
					System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													150.0f);
				}
			}
		}
		return Made;
	}

	ACataclysmEnemyCharacter* UserAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Players);
	}

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		return BodyAt(World, Where, ECataclysmTeam::Monsters);
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	float Apart(const AActor* Actor, const FVector& Where)
	{
		return Actor ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : -1.0f;
	}

	/** Every row in `Rows` on `Who`, at once, since setting the inputs replaces what was set before. No base. */
	void Carry(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FRow& Each : Rows)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Each.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Each.Tags);
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Each.Stat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent = 100.0f)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = DamagePercent;
			// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`), which these bodies have none of; the cost is not
			// what these tests are about. As `CataclysmDemonicDeliveryTests.cpp` grants.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`, as the Demonic tests aim. */
	bool UseAimedAt(const AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UWorld* World = Who ? Who->GetWorld() : nullptr;
		ATargetPoint* There = World ? World->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator) : nullptr;
		if (!Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return Use(Who, Skill);
	}

	/** The Bleed `Carrier` is running, as damage a second, or nought. `CataclysmWarSkillsTests.cpp`'s reading. */
	float BleedPerSecond(AActor* Carrier)
	{
		const FCataclysmAilmentKind* Bleed = UCataclysmAilments::KindNamedInASkillRow(TEXT("Bleed"));
		const FGameplayTag Tag =
			Bleed ? FGameplayTag::RequestGameplayTag(FName(Bleed->TagName), /*ErrorIfNotFound=*/false) : FGameplayTag();
		UCataclysmSkillEffects::FRunningAilment Running;
		return Tag.IsValid() && UCataclysmSkillEffects::RunningAilmentOn(Carrier, Tag, Running) ? Running.DamagePerSecond
																							  : 0.0f;
	}

	/**
	 * THE TEST CLOCK MOVES NO ACTOR, so a flying shot stands still under it. This steps every blade `Skill` has thrown
	 * this use at sixty steps a second, as its tick would, and runs the clock the same sixtieth, for `Seconds`.
	 */
	void RunWithBlades(UWorld* World, const UCataclysmStrikeSkill* Skill, float Seconds)
	{
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += Sixtieth)
		{
			for (const TWeakObjectPtr<ACataclysmProjectile>& Each : Skill->BladesThrownThisUse)
			{
				ACataclysmProjectile* Blade = Each.Get();
				if (IsValid(Blade) && !Blade->bFinished)
				{
					Blade->Step(Sixtieth);
				}
			}
			CataclysmTestWorld::RunClock(World, Sixtieth, Sixtieth);
		}
	}

	/** Whether `Actor` carries the Cripple status. */
	bool Crippled(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple")));
	}

	/** The damage taken increase placed on `Actor`, in per cent. */
	float DamageTakenPlaced(const AActor* Actor)
	{
		return UCataclysmAbilitySystemComponent::PlacedDamageTakenPercentOn(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** Whether `Actor` is pinned. */
	bool Pinned(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillEffects::PinnedTag());
	}

	/** How many of `Skill`'s minions stand within `Cm` of `Where`, along the ground. */
	int32 MinionsWithin(const UCataclysmSummonSkill* Skill, const FVector& Where, float Cm)
	{
		int32 Found = 0;
		for (const ACataclysmMinion* Each : Skill->Minions)
		{
			Found += IsValid(Each) && FVector::Dist2D(Each->GetActorLocation(), Where) <= Cm ? 1 : 0;
		}
		return Found;
	}

	/**
	 * A wall of world geometry, 40 cm thick, 40 m long and 10 m tall, whose near face is the plane through `NearFace`
	 * square to `Facing` (the way the wall's face looks, toward the walker). `CataclysmClearsBodiesTests.cpp`'s wall.
	 */
	AActor* WallFacing(UWorld* World, const FVector& NearFace, const FVector& Facing)
	{
		const FVector Out = Facing.GetSafeNormal2D();
		const FVector Centre = NearFace - Out * 20.0f;
		const FRotator Turned = Out.Rotation();
		AActor* Wall = World->SpawnActor<AActor>(Centre, Turned);
		if (!Wall)
		{
			return nullptr;
		}
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(FVector(20.0f, 20.0f * M, 5.0f * M));
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocationAndRotation(Centre, Turned);
		return Wall;
	}

	/**
	 * A WALKED CHARGE, MOVED BY THE GAME'S OWN ROOT MOTION, as `CataclysmDeathDeliveryTests.cpp`'s `WalkUntilTheUseEnds`
	 * moves one: the walker's own movement component ticked at sixty a second, the clock run each twentieth, until the
	 * use ends or `Seconds` have passed. `Each` is called after every twentieth.
	 */
	template <typename F>
	bool WalkUntilTheUseEnds(UWorld* World, ACharacter* User, UGameplayAbility* Skill, float Seconds, F Each)
	{
		UCharacterMovementComponent* Moves = User ? User->GetCharacterMovement() : nullptr;
		if (!Moves)
		{
			return false;
		}
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += 3.0f * Sixtieth)
		{
			if (!Skill->IsActive())
			{
				return true;
			}
			for (int32 Tick = 0; Tick < 3; ++Tick)
			{
				Moves->TickComponent(Sixtieth, LEVELTICK_All, &Moves->PrimaryComponentTick);
			}
			CataclysmTestWorld::RunClock(World, 3.0f * Sixtieth, 3.0f * Sixtieth);
			Each();
		}
		return !Skill->IsActive();
	}

	/** Step every bolt `Machine` has loosed at sixty steps a second, running the clock with them, for `Seconds`. */
	void RunWithMachineBolts(UWorld* World, const ACataclysmMinion* Machine, float Seconds)
	{
		const float Sixtieth = 1.0f / 60.0f;
		for (float Spent = 0.0f; Spent < Seconds; Spent += Sixtieth)
		{
			for (const TWeakObjectPtr<ACataclysmProjectile>& Each : Machine->WeaponBoltsLoosed)
			{
				ACataclysmProjectile* Bolt = Each.Get();
				if (IsValid(Bolt) && !Bolt->bFinished)
				{
					Bolt->Step(Sixtieth);
				}
			}
			CataclysmTestWorld::RunClock(World, Sixtieth, Sixtieth);
		}
	}

	/** Run the clock in twentieths of a second until `Done` answers true, for at most `Seconds`. */
	template <typename F>
	bool RunUntil(UWorld* World, F Done, float Seconds = 2.0f)
	{
		for (float Spent = 0.0f; Spent < Seconds; Spent += 0.05f)
		{
			if (Done())
			{
				return true;
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Done();
	}
}

// ==========================================================================
// Bladestorm: WAR-SW-U-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBladestormThrowsBeyondReachTest,
	"Cataclysm.WarDeathDelivery.BladestormThrowsOneBladeAtEachEnemyBeyondItsReachNearestFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: an enemy at 2 m, inside the 3 m spin, and three at 5, 6 and 7 m beyond it, and one at 11 m beyond the
 * row's 10 m. The spin throws three blades, one at each of the three, nearest first, and none at the one at 11 m nor at
 * the one inside reach. Each of the three is struck and bleeds -- Bladestorm's own Bleed, laid by a blade that carries the
 * skill's tags. CONTROL, no row, in a second lane: no blade is thrown and the three beyond reach are untouched, while the
 * one inside reach is struck as before.
 */
bool FCataclysmBladestormThrowsBeyondReachTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Inside = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* AtFive = EnemyAt(World, Origin + FVector(-5.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* AtSix = EnemyAt(World, Origin + FVector(0.0f, 6.0f * M, 0.0f));
		ACataclysmEnemyCharacter* AtSeven = EnemyAt(World, Origin + FVector(0.0f, -7.0f * M, 0.0f));
		ACataclysmEnemyCharacter* AtEleven = EnemyAt(World, Origin + FVector(11.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and five enemies"), User && Inside && AtFive && AtSix && AtSeven && AtEleven))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeThrowsBeyondReachMetresStat, 10.0f, BladestormRowTags}});
		}
		UCataclysmStrikeSkill* Storm = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, BladestormCell, BladestormTags, TEXT("Bladestorm"), BladestormPercent);
		if (!TestTrue(TEXT("set-up: Bladestorm is used"), Use(User, Storm)))
		{
			return false;
		}
		// THE FIRST SWING IS MADE AT THE PRESS: one blade, at the nearest beyond reach, the one at 5 m.
		const int32 AfterFirst = Storm->BladesThrownThisUse.Num();
		const AActor* FirstAimedAt = Storm->ThrownAtThisUse.Num() > 0 ? Storm->ThrownAtThisUse[0].Get() : nullptr;
		// READ WHILE IT FLIES: a blade that strikes is destroyed, so its tags are read before the clock runs.
		const ACataclysmProjectile* FirstBlade =
			Storm->BladesThrownThisUse.Num() > 0 ? Storm->BladesThrownThisUse[0].Get() : nullptr;
		const FGameplayTagContainer FirstBladeTags = FirstBlade ? FirstBlade->FiringSkillTags() : FGameplayTagContainer();
		RunWithBlades(World, Storm, 4.0f);
		AddInfo(FString::Printf(TEXT("BLADESTORM %s: %d swings, %d blades; lost inside %.1f, at 5 m %.1f, 6 m %.1f, "
									 "7 m %.1f, 11 m %.1f"),
								bRow ? TEXT("row") : TEXT("control"), Storm->SwingsMade,
								Storm->BladesThrownThisUse.Num(), LostBy(Inside), LostBy(AtFive), LostBy(AtSix),
								LostBy(AtSeven), LostBy(AtEleven)));
		TestFalse(TEXT("set-up: the spin has ended"), Storm->IsActive());
		TestTrue(TEXT("set-up: the spin made more than three swings"), Storm->SwingsMade > 3);
		TestTrue(TEXT("the enemy inside the spin's reach is struck"), LostBy(Inside) > 0.0f);
		TestEqual(TEXT("and the one at 11 m, beyond the row's 10 m, is not"), LostBy(AtEleven), 0.0f, 0.01f);
		if (bRow)
		{
			TestEqual(TEXT("THE FIRST SWING THROWS ONE BLADE"), AfterFirst, 1);
			TestTrue(TEXT("AT THE NEAREST ENEMY BEYOND REACH, THE ONE AT 5 M"), FirstAimedAt == AtFive);
			TestEqual(TEXT("THREE BLADES IN ALL: ONE AT EACH ENEMY BEYOND REACH, NONE TWICE"),
					  Storm->BladesThrownThisUse.Num(), 3);
			for (const ACataclysmEnemyCharacter* Each : {AtFive, AtSix, AtSeven})
			{
				TestTrue(TEXT("EACH ENEMY BEYOND REACH IS STRUCK BY ITS BLADE"), LostBy(Each) > 0.0f);
			}
			TestTrue(TEXT("AND BLEEDS: THE BLADE LAYS BLADESTORM'S OWN BLEED"), BleedPerSecond(AtSix) > 0.0f);
			TestTrue(TEXT("the blade carries Bladestorm's tags, so a row scoped to Bladestorm reaches it"),
					 !FirstBladeTags.IsEmpty() && FirstBladeTags == Storm->SkillTags);
		}
		else
		{
			TestEqual(TEXT("control: without the row no blade is thrown"), Storm->BladesThrownThisUse.Num(), 0);
			TestEqual(TEXT("control: and the enemies beyond reach are untouched"),
					  LostBy(AtFive) + LostBy(AtSix) + LostBy(AtSeven), 0.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBladestormShotgunsTest,
	"Cataclysm.WarDeathDelivery.BladestormThrowsAtTheNearestEverySwingOnlyWhenItCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * One enemy beyond reach, at 5 m. With the row alone, one blade in the whole spin. With the row and `can_shotgun` scoped
 * to Bladestorm, in a second lane, a blade every swing, all at that one enemy, which loses more than in the first lane.
 * And with the row scoped to the War sword's special slot instead, in a third lane, no blade at all: the row reaches
 * Bladestorm only through its own tags.
 */
bool FCataclysmBladestormShotgunsTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float LostOnce = -1.0f;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Far = EnemyAt(World, Origin + FVector(5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Far))
		{
			return false;
		}
		if (Lane == 0)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeThrowsBeyondReachMetresStat, 10.0f, BladestormRowTags}});
		}
		else if (Lane == 1)
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeThrowsBeyondReachMetresStat, 10.0f, BladestormRowTags},
						 {UCataclysmSkillTemplate::CanShotgunStat, 1.0f, BladestormRowTags}});
		}
		else
		{
			Carry(User, {{UCataclysmStrikeSkill::StrikeThrowsBeyondReachMetresStat, 10.0f,
						  TEXT("Item.Weapon.Sword, Element.War, Slot.Special")}});
		}
		UCataclysmStrikeSkill* Storm = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Ultimate, BladestormCell, BladestormTags, TEXT("Bladestorm"), BladestormPercent);
		if (!TestTrue(TEXT("set-up: Bladestorm is used"), Use(User, Storm)))
		{
			return false;
		}
		RunWithBlades(World, Storm, 4.0f);
		AddInfo(FString::Printf(TEXT("BLADESTORM lane %d: %d swings, %d blades, the enemy at 5 m lost %.1f"), Lane,
								Storm->SwingsMade, Storm->BladesThrownThisUse.Num(), LostBy(Far)));
		TestTrue(TEXT("set-up: the spin made more than one swing"), Storm->SwingsMade > 1);
		if (Lane == 0)
		{
			TestEqual(TEXT("ONE ENEMY BEYOND REACH TAKES ONE BLADE IN THE WHOLE USE"), Storm->BladesThrownThisUse.Num(), 1);
			LostOnce = LostBy(Far);
			TestTrue(TEXT("and is struck by it"), LostOnce > 0.0f);
		}
		else if (Lane == 1)
		{
			TestEqual(TEXT("WITH CAN_SHOTGUN, A BLADE EVERY SWING"), Storm->BladesThrownThisUse.Num(), Storm->SwingsMade);
			TestTrue(TEXT("AND THE ENEMY LOSES MORE THAN TO ONE BLADE"), LostBy(Far) > LostOnce);
		}
		else
		{
			TestEqual(TEXT("control: a row on another slot throws nothing"), Storm->BladesThrownThisUse.Num(), 0);
			TestEqual(TEXT("control: and the enemy is untouched"), LostBy(Far), 0.0f, 0.01f);
		}
	}
	return true;
}

// ==========================================================================
// Entangle: WAR-WHP-P-3
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEntangleTiesToTheNearestTest,
	"Cataclysm.WarDeathDelivery.EntangleTiesItsTargetToTheNearestOtherEnemyAndBothCarryTheCurse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row: Entangle aimed at an enemy 5 m ahead; another enemy 4 m from it and a third 7 m from it. The target and
 * the one 4 m away both carry Cripple and the same damage taken increase, the third neither, and one tether binds the
 * two. Pulled 9 m apart, the tether drags them back closer. When the tied one is gone, the tether stops holding and the
 * target keeps its Cripple. CONTROL, no row, in a second lane: only the target is cursed and nothing is bound. And in a
 * third lane, with the row and the only other enemy 8 m from the target, beyond the row's 6 m: nothing is tied.
 */
bool FCataclysmEntangleTiesToTheNearestTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 1;
		const bool bTooFar = Lane == 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		const FVector TargetAt = Origin + FVector(5.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, TargetAt);
		ACataclysmEnemyCharacter* Near =
			EnemyAt(World, TargetAt + FVector(0.0f, (bTooFar ? 8.0f : 4.0f) * M, 0.0f));
		ACataclysmEnemyCharacter* Third = bTooFar ? nullptr : EnemyAt(World, TargetAt + FVector(0.0f, -7.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && Target && Near && (bTooFar || Third)))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmDebuffSkill::DebuffTiesToNearestMetresStat, 6.0f, EntangleRowTags}});
		}
		UCataclysmDebuffSkill* Entangle = Grant<UCataclysmDebuffSkill>(
			User, ECataclysmAbilitySlot::Support, EntangleCell, EntangleTags, TEXT("Entangle"), -1.0f);
		if (!TestTrue(TEXT("set-up: Entangle is used at its target"), UseAimedAt(User, Entangle, TargetAt))
			|| !TestTrue(TEXT("set-up: the curse lands"),
						 RunUntil(World, [Entangle]() { return Entangle->EnemiesAffected > 0 && !Entangle->IsActive(); })))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("ENTANGLE lane %d: %d enemies taken, %d ties; target crippled %d with %.1f%% "
									 "damage taken; the near one crippled %d with %.1f%%"),
								Lane, Entangle->EnemiesAffected, Entangle->TiesBoundLastUse.Num(), Crippled(Target) ? 1 : 0,
								DamageTakenPlaced(Target), Crippled(Near) ? 1 : 0, DamageTakenPlaced(Near)));
		TestTrue(TEXT("the target is crippled"), Crippled(Target));
		TestTrue(TEXT("and takes increased damage"), DamageTakenPlaced(Target) > 0.0f);
		if (bRow && !bTooFar)
		{
			TestEqual(TEXT("TWO ENEMIES TAKEN"), Entangle->EnemiesAffected, 2);
			TestTrue(TEXT("THE NEAREST OTHER ENEMY IS CRIPPLED TOO"), Crippled(Near));
			TestEqual(TEXT("AND CARRIES THE SAME DAMAGE TAKEN INCREASE"), DamageTakenPlaced(Near),
					  DamageTakenPlaced(Target), 0.01f);
			TestFalse(TEXT("the third, 7 m from the target, is not"), Crippled(Third));
			if (!TestEqual(TEXT("ONE TETHER BINDS THE TWO"), Entangle->TiesBoundLastUse.Num(), 1))
			{
				continue;
			}
			ACataclysmTether* Tie = Entangle->TiesBoundLastUse[0].Get();
			if (!TestNotNull(TEXT("the tether stands"), Tie))
			{
				continue;
			}
			TestTrue(TEXT("its ends are the target and the near one"),
					 (Tie->First.Get() == Target && Tie->Second.Get() == Near)
						 || (Tie->First.Get() == Near && Tie->Second.Get() == Target));
			// PULLED 9 M APART, beyond the row's 6 m, and one measurement of the line made.
			Near->SetActorLocation(TargetAt + FVector(0.0f, 9.0f * M, 0.0f));
			Tie->Check();
			const float AfterDrag = Apart(Near, Target->GetActorLocation());
			AddInfo(FString::Printf(TEXT("ENTANGLE: pulled to 900 cm apart, after one check they stood %.0f cm apart"),
									AfterDrag));
			TestTrue(TEXT("STRETCHED PAST 6 M, THE TWO ARE DRAGGED BACK CLOSER"), AfterDrag < 9.0f * M - 1.0f);
			TestEqual(TEXT("and the line burns nobody"), Tie->LastCheckLit, 0);
			// THE TIED ONE GONE: the line no longer holds, and the target keeps its curse.
			Near->Destroy();
			TestFalse(TEXT("WITH ONE END GONE THE TETHER DOES NOT HOLD"), IsValid(Tie) && Tie->IsHolding());
			TestTrue(TEXT("AND THE TARGET KEEPS ITS CRIPPLE"), Crippled(Target));
		}
		else
		{
			TestEqual(TEXT("control: one enemy taken"), Entangle->EnemiesAffected, 1);
			TestFalse(TEXT("control: the other is not crippled"), Crippled(Near));
			TestEqual(TEXT("control: and nothing is bound"), Entangle->TiesBoundLastUse.Num(), 0);
		}
	}
	return true;
}

// ==========================================================================
// Shallow Graves: DTH-GAX-S-3
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShallowGravesRisesAtEnemiesTest,
	"Cataclysm.WarDeathDelivery.ShallowGravesRaisesEachHuskAtTheFeetOfAnEnemyNearestThePointAndPinsIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Shallow Graves raised as a press raises them (`StrikeAndRaiseAtTheRift`), at a point 6 m ahead. LANE 0, with the row:
 * five enemies at 1, 1.5, 2, 2.5 and 5 m from the point and a sixth at 7 m, beyond the 6 m judgement. A husk rises within
 * a metre and a half of each of the four nearest, in order nearest first, and each of the four is pinned; the fifth and
 * the sixth are not, and none is pinned a second and a half later. LANE 1, with the row: two enemies, one of them
 * immune to crowd control (`immune_to_crowd_control`, the immunity `IsImmuneTo` asks): two husks rise at the enemies,
 * two at the point, and only the one that is not immune is pinned. LANE 2, with the row and the count set to six, as a
 * row adding two husks would set it, and six enemies: six husks at six enemies, six pinned. LANE 3, CONTROL, no row: the
 * four husks rise at the point and nobody is pinned.
 */
bool FCataclysmShallowGravesRisesAtEnemiesTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const float Near = 1.5f * M;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector Point = Origin + FVector(6.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		TArray<FVector> Offsets;
		if (Lane == 0)
		{
			Offsets = {FVector(1.0f, 0.0f, 0.0f), FVector(-1.5f, 0.0f, 0.0f), FVector(0.0f, 2.0f, 0.0f),
					   FVector(0.0f, -2.5f, 0.0f), FVector(0.0f, 5.0f, 0.0f), FVector(7.0f, 0.0f, 0.0f)};
		}
		else if (Lane == 1)
		{
			Offsets = {FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 2.0f, 0.0f)};
		}
		else if (Lane == 2)
		{
			Offsets = {FVector(1.0f, 0.0f, 0.0f), FVector(-1.5f, 0.0f, 0.0f), FVector(0.0f, 2.0f, 0.0f),
					   FVector(0.0f, -2.5f, 0.0f), FVector(3.0f, 0.0f, 0.0f), FVector(-3.5f, 0.0f, 0.0f)};
		}
		else
		{
			Offsets = {FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 2.0f, 0.0f)};
		}
		TArray<ACataclysmEnemyCharacter*> Enemies;
		for (const FVector& Offset : Offsets)
		{
			Enemies.Add(EnemyAt(World, Point + Offset * M));
		}
		if (!TestTrue(TEXT("set-up: a user and the enemies"), User && !Enemies.Contains(nullptr)))
		{
			return false;
		}
		if (Lane != 3)
		{
			Carry(User, {{UCataclysmSummonSkill::SummonRisesAtEnemiesPinSecondsStat, 1.0f, ShallowGravesRowTags}});
		}
		if (Lane == 1)
		{
			Carry(Enemies[1], {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		}
		UCataclysmSummonSkill* Graves = Grant<UCataclysmSummonSkill>(
			User, ECataclysmAbilitySlot::Special, ShallowGravesCell, ShallowGravesTags, TEXT("Shallow Graves"), -1.0f);
		if (!TestNotNull(TEXT("set-up: Shallow Graves is granted"), Graves))
		{
			return false;
		}
		if (Lane == 2)
		{
			Graves->Params.Count = 6;
		}
		// USED AS A PLAYER USES IT, aimed at the point 6 m away, inside its 10 m range: the rift opens there and it raises.
		if (!TestTrue(TEXT("set-up: Shallow Graves is used at the point"), UseAimedAt(User, Graves, Point)))
		{
			return false;
		}

		AddInfo(FString::Printf(TEXT("SHALLOW GRAVES lane %d: %d husks stand, %d rose at enemies, %d within 1.5 m of the "
									 "point"),
								Lane, Graves->LivingMinionCount(), Graves->RoseAtEnemiesLastUse.Num(),
								MinionsWithin(Graves, Point, Near)));
		if (Lane == 0)
		{
			TestEqual(TEXT("FOUR HUSKS STAND"), Graves->LivingMinionCount(), 4);
			TestEqual(TEXT("FOUR ROSE AT ENEMIES"), Graves->RoseAtEnemiesLastUse.Num(), 4);
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const AActor* Expected = Enemies[Index];
				TestTrue(FString::Printf(TEXT("HUSK %d ROSE AT THE ENEMY %d NEAREST THE POINT"), Index + 1, Index + 1),
						 Graves->RoseAtEnemiesLastUse.IsValidIndex(Index)
							 && Graves->RoseAtEnemiesLastUse[Index].Get() == Expected);
				TestEqual(TEXT("AND A HUSK STANDS AT ITS FEET"),
						  MinionsWithin(Graves, Expected->GetActorLocation(), Near) >= 1, true);
				TestTrue(TEXT("AND IT IS PINNED"), Pinned(Expected));
			}
			TestFalse(TEXT("the fifth enemy, with no husk left for it, is not pinned"), Pinned(Enemies[4]));
			TestFalse(TEXT("nor the sixth, 7 m from the point"), Pinned(Enemies[5]));
			CataclysmTestWorld::RunClock(World, 1.5f);
			int32 StillPinned = 0;
			for (const ACataclysmEnemyCharacter* Each : Enemies)
			{
				StillPinned += Pinned(Each) ? 1 : 0;
			}
			TestEqual(TEXT("A SECOND AND A HALF LATER NONE IS PINNED: THE PIN IS THE ROW'S 1 SECOND"), StillPinned, 0);
		}
		else if (Lane == 1)
		{
			TestEqual(TEXT("four husks stand"), Graves->LivingMinionCount(), 4);
			TestEqual(TEXT("TWO ROSE AT THE TWO ENEMIES"), Graves->RoseAtEnemiesLastUse.Num(), 2);
			TestTrue(TEXT("AND TWO AT THE POINT"), MinionsWithin(Graves, Point, Near) >= 2);
			TestTrue(TEXT("THE ENEMY THAT IS NOT IMMUNE IS PINNED"), Pinned(Enemies[0]));
			TestFalse(TEXT("THE ONE IMMUNE TO CROWD CONTROL IS NOT"), Pinned(Enemies[1]));
			TestTrue(TEXT("and the record says so"), Graves->PinnedLastUse.Num() == 2 && Graves->PinnedLastUse[0]
						 && !Graves->PinnedLastUse[1]);
		}
		else if (Lane == 2)
		{
			TestEqual(TEXT("six husks stand"), Graves->LivingMinionCount(), 6);
			TestEqual(TEXT("EVERY HUSK A ROW ADDS GOES TO THE NEXT ENEMY: SIX ROSE AT SIX"),
					  Graves->RoseAtEnemiesLastUse.Num(), 6);
			int32 PinnedCount = 0;
			for (const ACataclysmEnemyCharacter* Each : Enemies)
			{
				PinnedCount += Pinned(Each) ? 1 : 0;
			}
			TestEqual(TEXT("AND SIX ARE PINNED"), PinnedCount, 6);
		}
		else
		{
			TestEqual(TEXT("control: four husks stand"), Graves->LivingMinionCount(), 4);
			TestEqual(TEXT("control: none rose at an enemy"), Graves->RoseAtEnemiesLastUse.Num(), 0);
			TestFalse(TEXT("control: and nobody is pinned"), Pinned(Enemies[0]) || Pinned(Enemies[1]));
		}
	}
	return true;
}

// ==========================================================================
// Bull Rush: WAR-FST-M-3
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBullRushReboundsTest,
	"Cataclysm.WarDeathDelivery.BullRushReboundsOffAWallAlongTheReflectedLineForFiveMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Bull Rush aimed at 45 degrees between +X and +Y, at a wall whose face is 4 m along +X and looks back along -X. LANE 0,
 * with the row: the walk rebounds once, along the direction reflected about the wall's face, -X and +Y at 45 degrees,
 * and runs about 5 m that way: the user ends about 5 m from where it rebounded, nearer the start along X than the wall.
 * LANE 1, CONTROL, no row: the walk stops at the wall and does not rebound. LANE 2, with the row and no wall: the walk is
 * unchanged, about 10 m along its aim, and does not rebound.
 */
bool FCataclysmBullRushReboundsTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FVector Aim = FVector(1.0f, 1.0f, 0.0f).GetSafeNormal();
	const FVector Reflected = FVector(-1.0f, 1.0f, 0.0f).GetSafeNormal();
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bRow = Lane != 1;
		const bool bWall = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		if (bWall && !TestNotNull(TEXT("set-up: a wall"),
								  WallFacing(World, Origin + FVector(4.0f * M, 0.0f, 0.0f), FVector(-1.0f, 0.0f, 0.0f))))
		{
			return false;
		}
		if (bRow)
		{
			Carry(User, {{UCataclysmMovementSkill::ChargeReboundsMetresStat, 5.0f, BullRushRowTags}});
		}
		UCataclysmMovementSkill* Rush = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, BullRushCell, BullRushTags, TEXT("Bull Rush"), -1.0f);
		if (!TestTrue(TEXT("set-up: Bull Rush is used along its 45 degree aim"),
					  UseAimedAt(User, Rush, Origin + Aim * 9.0f * M))
			|| !TestTrue(TEXT("set-up: the walk ends"), WalkUntilTheUseEnds(World, User, Rush, 4.0f, []() {})))
		{
			return false;
		}
		const FVector Ended = User->GetActorLocation();
		AddInfo(FString::Printf(TEXT("BULL RUSH lane %d: rebounded %d at (%.1f, %.1f) along (%.3f, %.3f); ended at "
									 "(%.1f, %.1f), %.1f cm from the rebound"),
								Lane, Rush->bRebounded ? 1 : 0, Rush->ReboundedAt.X - Origin.X,
								Rush->ReboundedAt.Y - Origin.Y, Rush->ReboundedAlong.X, Rush->ReboundedAlong.Y,
								Ended.X - Origin.X, Ended.Y - Origin.Y, Apart(User, Rush->ReboundedAt)));
		if (Lane == 0)
		{
			TestTrue(TEXT("THE WALK REBOUNDS OFF THE WALL"), Rush->bRebounded);
			TestTrue(TEXT("WHERE THE WALL IS: WITHIN A METRE OF ITS FACE"),
					 Rush->ReboundedAt.X - Origin.X > 3.0f * M && Rush->ReboundedAt.X - Origin.X < 4.0f * M);
			TestTrue(TEXT("ALONG THE REFLECTED LINE, -X AND +Y AT 45 DEGREES"),
					 FVector::DotProduct(Rush->ReboundedAlong, Reflected) > 0.99f);
			TestEqual(TEXT("AND RUNS THE ROW'S 5 M THAT WAY"), Apart(User, Rush->ReboundedAt), 5.0f * M, 0.6f * M);
			TestTrue(TEXT("ending back toward the start along X"), Ended.X - Origin.X < Rush->ReboundedAt.X - Origin.X - 3.0f * M);
		}
		else if (Lane == 1)
		{
			TestFalse(TEXT("control: without the row the walk does not rebound"), Rush->bRebounded);
			TestTrue(TEXT("control: and stops against the wall"), Ended.X - Origin.X > 3.0f * M);
		}
		else
		{
			TestFalse(TEXT("control: with no wall there is nothing to rebound off"), Rush->bRebounded);
			TestEqual(TEXT("control: and the walk runs its 10 m along the aim"), Apart(User, Origin), 10.0f * M, 0.6f * M);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBullRushStrikesOnceTest,
	"Cataclysm.WarDeathDelivery.BullRushStrikesAnEnemyAgainOnTheWayBackOnlyWhenItCanShotgun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Bull Rush aimed along +X at a wall square on, whose face is 6 m along; an enemy 3 m along and 1.2 m to the side, inside
 * the charge's 2 m, immune to crowd control so the charge cannot shove it off the line. LANE 0, with the row: the walk
 * strikes it going out, rebounds straight back, passes it again and does not strike it again: one enemy struck. LANE 1,
 * with the row and `can_shotgun` scoped to Bull Rush: it is struck going out and again coming back: two.
 */
bool FCataclysmBullRushStrikesOnceTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bShotguns = Lane == 1;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(3.0f * M, 1.2f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Beside)
			|| !TestNotNull(TEXT("set-up: a wall"),
							WallFacing(World, Origin + FVector(6.0f * M, 0.0f, 0.0f), FVector(-1.0f, 0.0f, 0.0f))))
		{
			return false;
		}
		Carry(Beside, {{TEXT("immune_to_crowd_control"), 1.0f, TEXT("")}});
		if (bShotguns)
		{
			Carry(User, {{UCataclysmMovementSkill::ChargeReboundsMetresStat, 5.0f, BullRushRowTags},
						 {UCataclysmSkillTemplate::CanShotgunStat, 1.0f, BullRushRowTags}});
		}
		else
		{
			Carry(User, {{UCataclysmMovementSkill::ChargeReboundsMetresStat, 5.0f, BullRushRowTags}});
		}
		UCataclysmMovementSkill* Rush = Grant<UCataclysmMovementSkill>(
			User, ECataclysmAbilitySlot::Movement, BullRushCell, BullRushTags, TEXT("Bull Rush"), -1.0f);
		const FVector BesideWas = Beside->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Bull Rush is used along +X"),
					  UseAimedAt(User, Rush, Origin + FVector(9.0f * M, 0.0f, 0.0f)))
			|| !TestTrue(TEXT("set-up: the walk ends"), WalkUntilTheUseEnds(World, User, Rush, 4.0f, []() {})))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("BULL RUSH %s: rebounded %d; struck %d; the user ended %.1f cm along X; the enemy "
									 "moved %.1f cm and lost %.1f"),
								bShotguns ? TEXT("can shotgun") : TEXT("once each"), Rush->bRebounded ? 1 : 0,
								Rush->EnemiesHit, User->GetActorLocation().X - Origin.X, Apart(Beside, BesideWas),
								LostBy(Beside)));
		TestTrue(TEXT("set-up: the walk rebounded"), Rush->bRebounded);
		TestTrue(TEXT("set-up: and came back past the enemy"), User->GetActorLocation().X - Origin.X < 2.5f * M);
		TestTrue(TEXT("set-up: the enemy was not shoved off the line"), Apart(Beside, BesideWas) < 20.0f);
		if (bShotguns)
		{
			TestEqual(TEXT("WITH CAN_SHOTGUN THE ENEMY IS STRUCK GOING OUT AND AGAIN COMING BACK"), Rush->EnemiesHit, 2);
		}
		else
		{
			TestEqual(TEXT("THE ENEMY STRUCK GOING OUT IS NOT STRUCK AGAIN COMING BACK"), Rush->EnemiesHit, 1);
		}
	}
	return true;
}

// ==========================================================================
// Effigy: DTH-XB-S-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEffigyShootsTest,
	"Cataclysm.WarDeathDelivery.EffigyLoosesABoltOfTheUsersWeaponDamageWithEachAttackItsBrainChooses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Effigy placed 3 m ahead of its user, and an enemy with no armour 5 m beyond it, each attack the machine's brain
 * chooses made by calling `AttackChosenByItsBrain`, as `CataclysmBallistaFanTests.cpp` makes one. LANE 0, the row at 50:
 * one attack looses one bolt, which strikes the enemy and carries the Effigy skill's tags; a second attack looses a
 * second bolt, which strikes the same enemy again (each bolt is fired alone), for the same again. LANE 1, the row at
 * 100: one bolt takes twice what one bolt took in lane 0 -- the percent is of the user's weapon damage. LANE 2, the row
 * at 50 and the enemy 16 m from the Effigy, beyond its 14 m: no bolt. LANE 3, CONTROL, no row: no bolt, and the
 * Effigy's own blow leaves the enemy untouched, as it always has. The machine's own brain also attacks while the clock
 * runs, so each attack by hand is counted by the bolts it adds before the clock runs, and the damage bolt for bolt.
 */
bool FCataclysmEffigyShootsTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float OneBoltAtFifty = -1.0f;
	for (int32 Lane = 0; Lane < 4; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector PlacedAt = Origin + FVector(3.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Enemy =
			EnemyAt(World, PlacedAt + FVector((Lane == 2 ? 16.0f : 5.0f) * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Enemy))
		{
			return false;
		}
		Enemy->SetArmour(0.0f);
		if (Lane != 3)
		{
			Carry(User, {{ACataclysmMinion::DeployableShootsWeaponPercentStat, Lane == 1 ? 100.0f : 50.0f, EffigyRowTags}});
		}
		UCataclysmDeployableSkill* Effigy = Grant<UCataclysmDeployableSkill>(
			User, ECataclysmAbilitySlot::Special, EffigyCell, EffigyTags, TEXT("Effigy"), -1.0f);
		if (!TestTrue(TEXT("set-up: Effigy is placed"), UseAimedAt(User, Effigy, PlacedAt))
			|| !TestTrue(TEXT("set-up: one Effigy stands"), Effigy->Deployed.Num() == 1 && IsValid(Effigy->Deployed[0])))
		{
			return false;
		}
		ACataclysmMinion* Machine = Effigy->Deployed[0];
		// THE BOLTS THAT HAVE LANDED: a bolt that strikes is destroyed. The machine's own brain also attacks while the
		// clock runs (the first window showed it: two bolts after one attack by hand), so each attack by hand is counted
		// by what it adds before the clock runs, and the damage is compared bolt for bolt.
		const auto Landed = [Machine]()
		{
			int32 Count = 0;
			for (const TWeakObjectPtr<ACataclysmProjectile>& Each : Machine->WeaponBoltsLoosed)
			{
				Count += Each.IsValid() ? 0 : 1;
			}
			return Count;
		};
		const int32 BeforeOne = Machine->WeaponBoltsLoosed.Num();
		Machine->AttackChosenByItsBrain(Enemy);
		const int32 ByTheFirst = Machine->WeaponBoltsLoosed.Num() - BeforeOne;
		// READ WHILE IT FLIES, before the clock runs and it strikes.
		const ACataclysmProjectile* Newest =
			ByTheFirst > 0 ? Machine->WeaponBoltsLoosed.Last().Get() : nullptr;
		const FGameplayTagContainer BoltTags = Newest ? Newest->FiringSkillTags() : FGameplayTagContainer();
		RunWithMachineBolts(World, Machine, 0.5f);
		const float AfterOne = LostBy(Enemy);
		const int32 LandedOne = Landed();
		const int32 BeforeTwo = Machine->WeaponBoltsLoosed.Num();
		Machine->AttackChosenByItsBrain(Enemy);
		const int32 ByTheSecond = Machine->WeaponBoltsLoosed.Num() - BeforeTwo;
		RunWithMachineBolts(World, Machine, 0.5f);
		const float AfterTwo = LostBy(Enemy);
		const int32 LandedTwo = Landed();
		const float PerBoltOne = LandedOne > 0 ? AfterOne / LandedOne : 0.0f;
		const float PerBoltTwo = LandedTwo > 0 ? AfterTwo / LandedTwo : 0.0f;
		AddInfo(FString::Printf(TEXT("EFFIGY lane %d: attacks by hand loosed %d and %d; %d bolt(s) in all; %d landed after "
									 "one, %d after two; the enemy lost %.2f after one (%.2f a bolt), %.2f after two "
									 "(%.2f a bolt)"),
								Lane, ByTheFirst, ByTheSecond, Machine->WeaponBoltsLoosed.Num(), LandedOne, LandedTwo,
								AfterOne, PerBoltOne, AfterTwo, PerBoltTwo));
		if (Lane == 0)
		{
			TestEqual(TEXT("ONE ATTACK LOOSES ONE BOLT"), ByTheFirst, 1);
			TestTrue(TEXT("WHICH STRIKES THE ENEMY"), LandedOne >= 1 && AfterOne > 0.0f);
			TestTrue(TEXT("and carries the Effigy skill's tags, so a row scoped to the Effigy reaches it"),
					 BoltTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Slot.Special"))))
						 && BoltTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName(TEXT("Item.Weapon.Crossbow")))));
			TestEqual(TEXT("A SECOND ATTACK LOOSES A SECOND BOLT"), ByTheSecond, 1);
			TestTrue(TEXT("WHICH ALSO STRIKES THE SAME ENEMY: EACH BOLT IS FIRED ALONE"), LandedTwo > LandedOne);
			TestEqual(TEXT("AND EVERY BOLT THAT LANDED TOOK THE SAME"), PerBoltTwo, PerBoltOne, 0.02f * PerBoltOne + 0.01f);
			OneBoltAtFifty = PerBoltOne;
		}
		else if (Lane == 1)
		{
			TestEqual(TEXT("one attack looses one bolt"), ByTheFirst, 1);
			TestEqual(TEXT("AT 100 A BOLT TAKES TWICE WHAT ONE TOOK AT 50: A PERCENT OF THE USER'S WEAPON DAMAGE"),
					  PerBoltOne, 2.0f * OneBoltAtFifty, 0.02f * OneBoltAtFifty + 0.01f);
		}
		else if (Lane == 2)
		{
			TestEqual(TEXT("control: an enemy beyond the Effigy's 14 m is not shot"), Machine->WeaponBoltsLoosed.Num(), 0);
			TestEqual(TEXT("control: and is untouched"), AfterTwo, 0.0f, 0.01f);
		}
		else
		{
			TestEqual(TEXT("control: without the row no bolt is loosed"), Machine->WeaponBoltsLoosed.Num(), 0);
			TestEqual(TEXT("control: and the Effigy's own blow leaves the enemy untouched"), AfterTwo, 0.0f, 0.01f);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEffigyShootsOnItsBrainsClockTest,
	"Cataclysm.WarDeathDelivery.EffigyShootsAboutOnceASecondWhenItsBrainRuns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The same Effigy with the row at 50, its brain run as play runs it: `Think` four times a second, the clock with it, for
 * three seconds, an enemy 5 m beyond the machine. The Effigy's type attacks once a second (`AttackIntervalSeconds` 1.0
 * in `game/Data/MinionTypes.csv`), so between two and four bolts are loosed, and the enemy is struck.
 */
bool FCataclysmEffigyShootsOnItsBrainsClockTest::RunTest(const FString&)
{
	using namespace CataclysmWarDeathDeliveryTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FVector PlacedAt(3.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* User = UserAt(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, PlacedAt + FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Enemy))
	{
		return false;
	}
	Carry(User, {{ACataclysmMinion::DeployableShootsWeaponPercentStat, 50.0f, EffigyRowTags}});
	UCataclysmDeployableSkill* Effigy = Grant<UCataclysmDeployableSkill>(
		User, ECataclysmAbilitySlot::Special, EffigyCell, EffigyTags, TEXT("Effigy"), -1.0f);
	if (!TestTrue(TEXT("set-up: Effigy is placed"), UseAimedAt(User, Effigy, PlacedAt))
		|| !TestTrue(TEXT("set-up: one Effigy stands"), Effigy->Deployed.Num() == 1 && IsValid(Effigy->Deployed[0])))
	{
		return false;
	}
	ACataclysmMinion* Machine = Effigy->Deployed[0];
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Machine->GetController());
	if (!TestNotNull(TEXT("set-up: the Effigy has a brain"), Brain))
	{
		return false;
	}
	for (int32 Pass = 0; Pass < 12; ++Pass)
	{
		Brain->Think();
		RunWithMachineBolts(World, Machine, 0.25f);
	}
	AddInfo(FString::Printf(TEXT("EFFIGY ON ITS BRAIN'S CLOCK: %d bolts in 3 s; the enemy lost %.2f"),
							Machine->WeaponBoltsLoosed.Num(), LostBy(Enemy)));
	TestTrue(TEXT("BETWEEN TWO AND FOUR BOLTS IN THREE SECONDS: ABOUT ONE A SECOND"),
			 Machine->WeaponBoltsLoosed.Num() >= 2 && Machine->WeaponBoltsLoosed.Num() <= 4);
	TestTrue(TEXT("and the enemy is struck"), LostBy(Enemy) > 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
