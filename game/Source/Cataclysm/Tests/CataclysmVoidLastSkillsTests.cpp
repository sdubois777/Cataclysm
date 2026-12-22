// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSilence.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * THE LAST VOID WEAPON SKILLS, PLAYED (2026-12-21): the Fist's and the Spear's in the group
 * `Cataclysm.VoidFistAndSpear`, the Wand's and the Whip's in `Cataclysm.VoidWandWhipDagger`. The Staff's and the
 * Warhammer's are in `CataclysmVoidSkillCodeTests.cpp`. Every test but the ones of the row keys grants a row of the
 * game's own table and uses it, so the table has to be rebuilt from `game/Data/WeaponSkills.csv` before they run. NO
 * TEST STATES A DAMAGE FIGURE OF A ROW but the ones that read the table: the others compare blows with one another.
 */
namespace CataclysmVoidLastSkillsTest
{
	constexpr float LastVoidMetre = 100.0f;

	/** How near a place a body has to end to count as brought to it: two bodies brought there stand side by side. */
	constexpr float LastVoidHeapedCm = 200.0f;

	/**
	 * Somebody who can use a skill and whom an overlap finds: the rig of `CataclysmVoidSkillCodeTests.cpp`'s
	 * `FVoidFighter`, under its own name so the files can share a unity build, with a full Fervour pool for an
	 * Ultimate. On no team, which is hostile to all.
	 */
	struct FLastVoidFighter
	{
		FLastVoidFighter(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocation(Where);

			System = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			System->RegisterComponent();
			System->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			System->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			System->InitAbilityActorInfo(Actor, Actor);

			// EACH MAXIMUM FIRST, which its pool is held to.
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FLastVoidFighter()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/**
		 * Give it the component gear is worn on, wearing nothing, which writes its stat line as it writes a player's. A
		 * buff's line on any stat but damage (`damage_taken`) reaches a character through that component alone. EACH
		 * LINE LAID OR LIFTED WRITES THE WHOLE STAT LINE AGAIN, weapon damage and maximum health included, so a test
		 * sets the figures it needs before each blow.
		 */
		void AddEquipment() const
		{
			UCataclysmEquipmentComponent* Equipment = NewObject<UCataclysmEquipmentComponent>(Actor);
			Equipment->RegisterComponent();
			Equipment->RefreshAttributes(System);
		}

		/** Give it a body a creature cannot walk through, as a player's is. */
		void BlockBodies() const
		{
			if (USphereComponent* Sphere = Cast<USphereComponent>(Actor->GetRootComponent()))
			{
				Sphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			}
		}

		/** Grant `T` reading `Cell` into `Slot` and return its live instance. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const FString& Cell, const FString& Name) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Instance)
			{
				Instance->SkillName = Name;
				Instance->Params = UCataclysmSkillShapes::ParseParams(Cell);
			}
			return Instance;
		}

		/** The row `RowName` of the game's own table, granted in the slot it is written for, or null. */
		template <typename T>
		T* GrantRow(const TCHAR* RowName) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row))
			{
				return nullptr;
			}
			T* Skill = Grant<T>(UCataclysmWeaponSkills::DesignedSlotOf(Row), FString(), Row.Name);
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		/** Press `Ability`: it pays, it waits out its cooldown, and with no cursor it aims where its user faces, +X. */
		bool Use(UGameplayAbility* Ability) const
		{
			return Ability
				&& System->TryActivateAbility(Ability->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		/** Use `Skill` aimed at `Aim`, as a free start aims, since a test has no cursor. It pays nothing, waits not. */
		bool UseAimedAt(UCataclysmSkillTemplate* Skill, const FVector& Aim) const
		{
			if (!Skill)
			{
				return false;
			}
			Skill->bFreeRepeat = true;
			Skill->FreeRepeatAim = Aim;
			Skill->FreeRepeatDamageShare = 1.0f;
			return Use(Skill);
		}

		/** Whether the skill in `Slot` is waiting out its cooldown. */
		bool WaitsFor(ECataclysmAbilitySlot Slot) const
		{
			return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A creature on the monsters' side that stands still, with health to spare and no defences. */
	struct FLastVoidCreature
	{
		FLastVoidCreature(UWorld* World, const FVector& Where, int32 RarityStep = 0)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			if (RarityStep > 0)
			{
				Actor->SetRarityStep(RarityStep);
			}
			Actor->SetHealth(100000.0f);
			Actor->SetArmour(0.0f);
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 0.0f);
			Began = Health();
			// ITS BRAIN TAKEN AWAY, or it would walk and swing while a test runs the clock.
			Actor->DetachFromControllerPendingDestroy();
		}

		~FLastVoidCreature()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		/** Leave it `Percent` of its greatest health, and count what it loses from there. */
		void LeaveAt(float Percent)
		{
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(),
				System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Percent / 100.0f);
			Began = Health();
		}

		/** What it has lost of what it began with, which for a boss is not 100,000: its rarity multiplies its health. */
		float Lost() const { return Began - Health(); }

		bool IsDead() const { return Health() <= 0.0f || UCataclysmSkillEffects::IsDead(Actor); }

		/** How far from `Point` it stands, along the floor. */
		float From(const FVector& Point) const
		{
			return static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Point));
		}

		/** Whether it carries the tag a skill's cell calls `TagName`. */
		bool Carries(const TCHAR* TagName) const
		{
			const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TagName);
			return !Tags.IsEmpty() && System->HasAllMatchingGameplayTags(Tags);
		}

		/** Its health once it was made, or once it was last left at a share of it. */
		float Began = 0.0f;

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	const TCHAR* const LastVoidSplinter = TEXT("Keyword.DoT.VoidSplinter");

	/** The one ground zone `Owner` has standing, or null when it has none or more than one. */
	ACataclysmGroundZone* LastVoidOnlyZoneOf(UWorld* World, const AActor* Owner)
	{
		ACataclysmGroundZone* Found = nullptr;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (It->GetOwner() == Owner && !It->IsActorBeingDestroyed())
			{
				if (Found)
				{
					return nullptr;
				}
				Found = *It;
			}
		}
		return Found;
	}

	/** Fly every projectile in `World` to its end, at 60 steps a second. */
	void LastVoidFlyEveryShot(UWorld* World)
	{
		TArray<ACataclysmProjectile*> InTheAir;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (!It->IsActorBeingDestroyed())
			{
				InTheAir.Add(*It);
			}
		}
		for (ACataclysmProjectile* Shot : InTheAir)
		{
			for (int32 Frame = 0; Frame < 120 && IsValid(Shot) && !Shot->bFinished; ++Frame)
			{
				Shot->Step(1.0f / 60.0f);
			}
		}
	}

	/** A block of the world's static geometry centred at `At`, blocking everything, as a dungeon wall does. */
	void LastVoidWall(UWorld* World, const FVector& At, const FVector& HalfExtent)
	{
		AActor* Wall = World->SpawnActor<AActor>(At, FRotator::ZeroRotator);
		check(Wall);
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(HalfExtent);
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(At);
	}

	/** The class line a stat line is written from, `Cataclysm.PlayerClass`, for as long as it is in scope. */
	struct FLastVoidClassLine
	{
		explicit FLastVoidClassLine(const TCHAR* ClassName)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.PlayerClass")))
		{
			check(Variable);
			Previous = Variable->GetString();
			Variable->Set(ClassName, ECVF_SetByConsole);
		}

		~FLastVoidClassLine() { Variable->Set(*Previous, ECVF_SetByConsole); }

		IConsoleVariable* Variable = nullptr;
		FString Previous;
	};

	/** One plain hit of `By` on `Struck` at 100% of its attack damage, and what `Lost` says it took. */
	float LastVoidPlainHit(AActor* By, AActor* Struck, TFunctionRef<float()> Lost)
	{
		const float Before = Lost();
		UCataclysmSkillEffects::ApplyHit(By, Struck, /*DamagePercent=*/100.0f);
		return Lost() - Before;
	}

	/** A row the table has to hold, as the owner's list of 2026-12-21 gives it. -1 is the slot's figure. */
	struct FLastVoidRow
	{
		const TCHAR* Weapon;
		ECataclysmAbilitySlot Slot;
		const TCHAR* Name;
		ECataclysmSkillShape Shape;
		float DamagePercent;
		float Cooldown;
		float ManaCost;
	};

	/** Whether a weapon of `Each`'s kind carrying Void gives the skill, in its slot, built, read and at its figures. */
	void LastVoidRowIsGiven(FAutomationTestBase& Test, const UDataTable* Table, const FLastVoidRow& Each)
	{
		const TArray<FCataclysmWeaponSkill> Given = UCataclysmWeaponSkills::SkillsFor(Table, Each.Weapon, TEXT("Void"));
		const FCataclysmWeaponSkill* Skill = Given.FindByPredicate(
			[&Each](const FCataclysmWeaponSkill& One) { return One.Name == Each.Name; });
		if (!Test.TestNotNull(FString::Printf(TEXT("a Void %s gives %s"), Each.Weapon, Each.Name), Skill))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("%s is in its slot"), Each.Name),
					  UCataclysmWeaponSkills::DesignedSlotOf(*Skill) == Each.Slot);
		Test.TestTrue(FString::Printf(TEXT("%s has its shape, which has a template"), Each.Name),
					  Skill->Shape == Each.Shape && UCataclysmWeaponSkills::IsBuilt(*Skill));
		Test.TestTrue(FString::Printf(TEXT("%s's cell is read"), Each.Name), Skill->Params.bValid);
		Test.TestEqual(FString::Printf(TEXT("%s's damage"), Each.Name), Skill->DamagePercent, Each.DamagePercent, 0.01f);
		Test.TestEqual(FString::Printf(TEXT("%s's cooldown"), Each.Name), Skill->Cooldown, Each.Cooldown, 0.01f);
		Test.TestEqual(FString::Printf(TEXT("%s's mana"), Each.Name), Skill->ManaCost, Each.ManaCost, 0.01f);
	}
}

// ---------------------------------------------------------------------------
// THE FIST AND THE SPEAR
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistAndSpearGivenTest,
	"Cataclysm.VoidFistAndSpear.AVoidFistAndAVoidSpearEachGiveTheirFiveSkillsAndTheVoidsAuraAllOfThemBuilt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A weapon carrying Void gives the skills its rows name: five and the Void's Aura for each of the two, in the slots the
 * owner's list of 2026-12-21 gives them, each with a template, a cell the game reads, and its own damage, cooldown and
 * mana. THE CONTROL: a Void Sword, a pairing the design does not have, gives none.
 */
bool FCataclysmVoidFistAndSpearGivenTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	using ESlot = ECataclysmAbilitySlot;
	using EShape = ECataclysmSkillShape;

	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table loads"), Table))
	{
		return false;
	}
	const FLastVoidRow Expected[] = {
		{TEXT("Fist"), ESlot::Support, TEXT("Appetite"), EShape::SelfBuff, -1.0f, 8.0f, 24.0f},
		{TEXT("Fist"), ESlot::Heavy, TEXT("Beckon"), EShape::Strike, 268.0f, 0.0f, 10.0f},
		{TEXT("Fist"), ESlot::Ultimate, TEXT("Swallow"), EShape::Strike, 400.0f, 12.0f, 75.0f},
		{TEXT("Fist"), ESlot::Movement, TEXT("Pounce"), EShape::Movement, -1.0f, 3.6f, 17.0f},
		{TEXT("Fist"), ESlot::Special, TEXT("Rip Away"), EShape::Strike, -1.0f, 1.5f, 15.0f},
		{TEXT("Spear"), ESlot::Support, TEXT("Long Dark"), EShape::SelfBuff, -1.0f, 8.0f, 24.0f},
		{TEXT("Spear"), ESlot::Heavy, TEXT("Lance of Nothing"), EShape::Projectile, 137.0f, 0.0f, 11.0f},
		{TEXT("Spear"), ESlot::Ultimate, TEXT("Axis"), EShape::Projectile, 300.0f, 28.1f, 211.0f},
		{TEXT("Spear"), ESlot::Movement, TEXT("Vanishing Point"), EShape::Movement, -1.0f, 4.0f, 21.0f},
		{TEXT("Spear"), ESlot::Special, TEXT("Anchor"), EShape::Projectile, -1.0f, 0.9f, 9.0f},
	};
	for (const TCHAR* Weapon : {TEXT("Fist"), TEXT("Spear")})
	{
		TestEqual(FString::Printf(TEXT("a Void %s gives five skills and the Aura"), Weapon),
				  UCataclysmWeaponSkills::SkillsFor(Table, Weapon, TEXT("Void")).Num(), 6);
	}
	for (const FLastVoidRow& Each : Expected)
	{
		LastVoidRowIsGiven(*this, Table, Each);
	}
	TestEqual(TEXT("control: a Void Sword, a pairing the design does not have, gives none"),
			  UCataclysmWeaponSkills::SkillsFor(Table, TEXT("Sword"), TEXT("Void")).Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistAndSpearKeysTest,
	"Cataclysm.VoidFistAndSpear.TheNewKeysAreReadAndABadValueOrAMissingPartnerIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The cells of the two new keys, `PullsToStart` and `LifeLeech`, and of the two older keys on a new kind of skill read
 * with no error and hold their figures in the game's units, and a cell with none of them holds each key's nothing. Then
 * every refusal, each said by its reason. The generator refuses the same cells: `tools/tests/test_void_skill_keys.py`.
 */
bool FCataclysmVoidFistAndSpearKeysTest::RunTest(const FString&)
{
	const auto Reads = [this](const TCHAR* Cell)
	{
		FString Error;
		const FCataclysmSkillShapeParams Params = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' reads with no error (%s)"), Cell, *Error), Error.IsEmpty());
		return Params;
	};
	TestTrue(TEXT("Vanishing Point pulls to where it began"),
			 Reads(TEXT("Mode=Blink; Range=10; Radius=5; ForcedMovement=Pull; PullsToStart=1")).bPullsToStart);
	TestEqual(TEXT("Rip Away leeches 20%"),
			  Reads(TEXT("Radius=2.5; Angle=60; MaxTargets=1; LifeLeech=20")).LifeLeechPercent, 20.0f, 0.001f);
	TestEqual(TEXT("Anchor's shot draws the neighbours within 4 m"),
			  Reads(TEXT("Range=14; Radius=0.5; Speed=2400; ForcedMovement=Pull, Pin; ForcedMovementDuration=2; "
						 "PullsNeighboursWithin=4")).PullsNeighboursWithinCm, 400.0f, 0.01f);
	TestEqual(TEXT("Appetite's blows kill below 10%"),
			  Reads(TEXT("Duration=8; EveryBlow=1; KillsBelowPercent=10")).KillsBelowPercent, 10.0f, 0.001f);
	const FCataclysmSkillShapeParams Lance =
		Reads(TEXT("Range=14; Radius=1; Pierce=99; Speed=2600; MoreDamagePer=20; ScalingSource=Pierced"));
	TestEqual(TEXT("Lance of Nothing counts what it pierced"), Lance.ScalingSource, FString(TEXT("Pierced")));

	const FCataclysmSkillShapeParams Plain = Reads(TEXT("Mode=Blink; Range=10; Radius=5"));
	TestFalse(TEXT("control: a cell with neither key pulls to no start"), Plain.bPullsToStart);
	TestEqual(TEXT("control: and leeches nothing"), Plain.LifeLeechPercent, 0.0f);

	struct FRefusal
	{
		const TCHAR* Cell;
		const TCHAR* Says;
	};
	const FRefusal Refused[] = {
		{TEXT("Mode=Blink; Range=10; Radius=5; ForcedMovement=Pull; PullsToStart=2"), TEXT("PullsToStart=2 must be 1")},
		{TEXT("Mode=Leap; Range=10; Radius=5; ForcedMovement=Pull; PullsToStart=1"),
		 TEXT("PullsToStart needs Mode=Blink and a ForcedMovement naming Pull")},
		{TEXT("Mode=Blink; Range=10; Radius=5; ForcedMovement=Pin; ForcedMovementDuration=2; PullsToStart=1"),
		 TEXT("PullsToStart needs Mode=Blink and a ForcedMovement naming Pull")},
		{TEXT("Radius=2.5; LifeLeech=0"), TEXT("LifeLeech=0 must be above nought and at most 100")},
		{TEXT("Radius=2.5; LifeLeech=101"), TEXT("LifeLeech=101 must be above nought and at most 100")},
		{TEXT("Range=14; Radius=1; Speed=0; ForcedMovement=Pull; PullsNeighboursWithin=4"),
		 TEXT("PullsNeighboursWithin needs a ForcedMovement naming Pull, and EveryBlow=1 or a Speed above nought")},
		{TEXT("Range=14; Radius=1; Speed=2400; ForcedMovement=Pin; ForcedMovementDuration=2; PullsNeighboursWithin=4"),
		 TEXT("PullsNeighboursWithin needs a ForcedMovement naming Pull")},
		{TEXT("Range=14; Radius=1; Speed=2600; MoreDamagePer=20; ScalingSource=Pierced"),
		 TEXT("ScalingSource=Pierced needs a MoreDamagePer, a Speed and a Pierce above nought")},
		{TEXT("Range=14; Radius=1; Speed=2600; Pierce=99; ScalingSource=Pierced"),
		 TEXT("ScalingSource=Pierced needs a MoreDamagePer")},
	};
	for (const FRefusal& Each : Refused)
	{
		FString Error;
		UCataclysmSkillShapes::ParseParams(Each.Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' is refused with '%s' (said '%s')"), Each.Cell, Each.Says, *Error),
				 Error.Contains(Each.Says));
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistAppetiteTest,
	"Cataclysm.VoidFistAndSpear.AppetiteKillsWhatAHitLeavesBelowATenthAndABossLivesAndTakesATenthMoreInstead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Appetite: while it runs, an enemy a hit leaves below 10% of its health dies. THE CONTROL first: before the buff a
 * swing leaves a creature at 5% of its health alive. With it the same swing kills that creature, and one at half its
 * health lives. A boss at 5% lives through the buff, and each hit takes a tenth more from it than before; the hits on
 * the creature at half its health take what they took.
 */
bool FCataclysmVoidFistAppetiteTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector InReach(2.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);
	const TCHAR* const SwingCell = TEXT("Radius=2.6; Angle=360; MaxTargets=1");

	FLastVoidFighter Holder(World, FVector::ZeroVector);
	FLastVoidCreature Hurt(World, InReach);
	FLastVoidCreature Half(World, InReach * 20.0f);
	FLastVoidFighter BossFighter(World, Elsewhere);
	FLastVoidCreature Boss(World, Elsewhere + InReach, ACataclysmEnemyCharacter::FirstBossRarityStep);
	UCataclysmStrikeSkill* Swing =
		Holder.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SwingCell, TEXT("A fist's swing"));
	UCataclysmStrikeSkill* SwingAtBoss =
		BossFighter.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, SwingCell, TEXT("A swing at a boss"));
	UCataclysmSelfBuffSkill* Appetite = Holder.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	UCataclysmSelfBuffSkill* ForTheBoss = BossFighter.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Fist_Support"));
	if (!TestTrue(TEXT("set-up: two swings and the row twice"), Swing && SwingAtBoss && Appetite && ForTheBoss))
	{
		return false;
	}

	Hurt.LeaveAt(5.0f);
	Swing->SwingOnce();
	const float Plain = Hurt.Lost();
	TestTrue(TEXT("control: before the buff the swing strikes the creature at 5%"), Plain > 0.0f);
	TestFalse(TEXT("control: and leaves it alive"), Hurt.IsDead());
	SwingAtBoss->SwingOnce();
	const float PlainOnBoss = Boss.Lost();
	TestTrue(TEXT("control: and the other strikes the boss"), PlainOnBoss > 0.0f);

	TestTrue(TEXT("both take the buff"), Holder.Use(Appetite) && BossFighter.Use(ForTheBoss));
	Swing->SwingOnce();
	TestTrue(TEXT("the same swing now kills it"), Hurt.IsDead());

	Hurt.Actor->SetActorLocation(InReach * -20.0f);
	Half.Actor->SetActorLocation(InReach);
	Half.LeaveAt(50.0f);
	Swing->SwingOnce();
	TestFalse(TEXT("a creature it leaves at half its health lives"), Half.IsDead());
	TestEqual(TEXT("and loses what a hit took before the buff"), Half.Lost(), Plain, 0.1f);

	Boss.LeaveAt(5.0f);
	SwingAtBoss->SwingOnce();
	TestFalse(TEXT("a boss at 5% lives"), Boss.IsDead());
	TestEqual(TEXT("and the hit takes a tenth more from it"), Boss.Lost(), PlainOnBoss * 1.1f, 0.1f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistBeckonTest,
	"Cataclysm.VoidFistAndSpear.BeckonStrikesOneEnemyWithinFiveMetresDragsItThreeMetresInAndSplintersIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Beckon: a creature 4.4 m away and one 4.8 m away stand in the blow's arc. The nearer is struck, ends 3 m nearer the
 * fighter, and carries a splinter. THE CONTROLS: the farther one is neither struck, moved nor splintered, for the blow
 * is one enemy's; and used with only a creature 7 m away ahead, it strikes nobody.
 */
bool FCataclysmVoidFistBeckonTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector FartherAt = FVector(4.8f * LastVoidMetre, 0.0f, 0.0f).RotateAngleAxis(9.0f, FVector::UpVector);
	const FVector NearerAt = FVector(4.4f * LastVoidMetre, 0.0f, 0.0f).RotateAngleAxis(-9.0f, FVector::UpVector);
	const FVector Elsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);
	const FVector TooFarAt = Elsewhere + FVector(7.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Nearer(World, NearerAt);
	FLastVoidCreature Farther(World, FartherAt);
	FLastVoidFighter OutOfReach(World, Elsewhere);
	FLastVoidCreature TooFar(World, TooFarAt);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
	UCataclysmStrikeSkill* Short = OutOfReach.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Heavy"));
	if (!TestTrue(TEXT("set-up: the row is granted twice"), Skill && Short))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, FVector(5.0f * LastVoidMetre, 0.0f, 0.0f)));
	TestTrue(TEXT("the nearer enemy is struck"), Nearer.Lost() > 0.0f);
	TestEqual(TEXT("and dragged 3 m in"), Nearer.From(FVector::ZeroVector), 1.4f * LastVoidMetre, 5.0f);
	TestTrue(TEXT("and splintered"), Nearer.Carries(LastVoidSplinter));
	TestEqual(TEXT("control: the farther one is not struck"), Farther.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Farther.From(FartherAt), 0.0f, 1.0f);
	TestFalse(TEXT("control: nor splintered"), Farther.Carries(LastVoidSplinter));

	OutOfReach.UseAimedAt(Short, TooFarAt);
	TestEqual(TEXT("control: an enemy 7 m away is out of reach"), TooFar.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: and stays"), TooFar.From(TooFarAt), 0.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistSwallowTest,
	"Cataclysm.VoidFistAndSpear.SwallowKillsWhatItsBlowLeavesBelowAQuarterAndIsReadyAgainAndABossOrAHealthyEnemyLives",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Swallow, pressed by three fighters 80 m apart, so each pays and its cooldown runs. One's enemy has a fifth of its
 * health: the blow kills it, a second enemy beside it is not touched, and Swallow is ready again at once. THE CONTROLS:
 * an enemy at half its health lives, and a boss at a fifth of its health lives, and for both the cooldown runs.
 */
bool FCataclysmVoidFistSwallowTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector InReach(1.8f * LastVoidMetre, -0.4f * LastVoidMetre, 0.0f);
	const FVector Beside(2.2f * LastVoidMetre, 0.8f * LastVoidMetre, 0.0f);
	const FVector Second(0.0f, 80.0f * LastVoidMetre, 0.0f);
	const FVector Third(0.0f, 160.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter Eats(World, FVector::ZeroVector);
	FLastVoidCreature Weak(World, InReach);
	FLastVoidCreature Bystander(World, Beside);
	FLastVoidFighter EatsNot(World, Second);
	FLastVoidCreature Healthy(World, Second + InReach);
	FLastVoidFighter FacesABoss(World, Third);
	FLastVoidCreature Boss(World, Third + InReach, ACataclysmEnemyCharacter::FirstBossRarityStep);
	UCataclysmStrikeSkill* OnWeak = Eats.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
	UCataclysmStrikeSkill* OnHealthy = EatsNot.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
	UCataclysmStrikeSkill* OnBoss = FacesABoss.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Ultimate"));
	if (!TestTrue(TEXT("set-up: the row is granted three times"), OnWeak && OnHealthy && OnBoss))
	{
		return false;
	}
	Weak.LeaveAt(20.0f);
	Bystander.LeaveAt(20.0f);
	Healthy.LeaveAt(50.0f);
	Boss.LeaveAt(20.0f);

	TestTrue(TEXT("all three press it"), Eats.Use(OnWeak) && EatsNot.Use(OnHealthy) && FacesABoss.Use(OnBoss));
	TestTrue(TEXT("the enemy at a fifth of its health dies"), Weak.IsDead());
	TestEqual(TEXT("the one beside it is not touched"), Bystander.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("and Swallow is ready again at once"), Eats.WaitsFor(ECataclysmAbilitySlot::Ultimate));

	TestTrue(TEXT("control: the enemy at half its health is struck"), Healthy.Lost() > 0.0f);
	TestFalse(TEXT("control: and lives"), Healthy.IsDead());
	TestTrue(TEXT("control: and the cooldown runs"), EatsNot.WaitsFor(ECataclysmAbilitySlot::Ultimate));
	TestTrue(TEXT("a boss at a fifth of its health is struck"), Boss.Lost() > 0.0f);
	TestFalse(TEXT("and lives"), Boss.IsDead());
	TestTrue(TEXT("and the cooldown runs"), FacesABoss.WaitsFor(ECataclysmAbilitySlot::Ultimate));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistPounceTest,
	"Cataclysm.VoidFistAndSpear.PounceStrikesAndHoldsForTwoSecondsWhoeverStandsWithinTwoAndAHalfMetresOfItsLanding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Pounce: a fighter leaps 8 m east. A creature 2 m north of the landing and a boss 2 m south of it are struck and held,
 * and neither is moved. 2.3 seconds later both are free. THE CONTROLS: a creature 5 m beyond the landing and one beside
 * where the leap began are neither struck nor held.
 */
bool FCataclysmVoidFistPounceTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Landing(8.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature North(World, Landing + FVector(0.0f, 2.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature Boss(World, Landing - FVector(0.0f, 2.0f * LastVoidMetre, 0.0f),
						   ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Beyond(World, Landing + FVector(5.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature LeftBehind(World, FVector(0.0f, 2.0f * LastVoidMetre, 0.0f));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Fist_Movement"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Held = [](const FLastVoidCreature& Creature) { return UCataclysmSkillEffects::IsPinned(Creature.Actor); };

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Landing));
	TestTrue(TEXT("its user lands 8 m away"), FVector::Dist2D(User.Actor->GetActorLocation(), Landing) < 5.0f);
	TestTrue(TEXT("the creature and the boss are struck"), North.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(TEXT("and both are held"), Held(North) && Held(Boss));
	TestEqual(TEXT("and stay where they stood"), North.From(Landing), 2.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("the boss too"), Boss.From(Landing), 2.0f * LastVoidMetre, 1.0f);
	TestEqual(TEXT("control: an enemy 5 m beyond is not struck"), Beyond.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor one where the leap began"), LeftBehind.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: and neither is held"), Held(Beyond) || Held(LeftBehind));
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestTrue(TEXT("1.7 seconds on they are still held"), Held(North) && Held(Boss));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 2.3 seconds on neither is"), Held(North) || Held(Boss));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFistRipAwayTest,
	"Cataclysm.VoidFistAndSpear.RipAwayStrikesOneEnemyAndAFifthOfWhatItTookComesBackAsHealthOverThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Rip Away: a fighter at half their health strikes one of two enemies in front of them. A fifth of what the enemy lost
 * is owed as health: a third of it is back after one second and all of it after three. The second enemy is not struck.
 * BESIDE THEIR OWN: a fighter with 5% life leech is owed a quarter. WHAT WAS TAKEN AND NOT WHAT WAS SWUNG: a blow on an
 * enemy with 10 health left owes 2. THE CONTROL: the same strike without the key owes nothing.
 */
bool FCataclysmVoidFistRipAwayTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector InReach(1.8f * LastVoidMetre, -0.4f * LastVoidMetre, 0.0f);
	const FVector Beside(2.2f * LastVoidMetre, 0.8f * LastVoidMetre, 0.0f);
	const FVector Apart(0.0f, 80.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Struck(World, InReach);
	FLastVoidCreature Bystander(World, Beside);
	FLastVoidFighter Leecher(World, Apart);
	FLastVoidCreature Second(World, Apart + InReach);
	FLastVoidFighter Finisher(World, Apart * 2.0f);
	FLastVoidCreature Dying(World, Apart * 2.0f + InReach);
	FLastVoidFighter Plain(World, Apart * 3.0f);
	FLastVoidCreature Fourth(World, Apart * 3.0f + InReach);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
	UCataclysmStrikeSkill* BesideTheirOwn = Leecher.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
	UCataclysmStrikeSkill* Finishing = Finisher.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Fist_Special"));
	UCataclysmStrikeSkill* WithoutTheKey = Plain.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Special, TEXT("Radius=2.5; Angle=60; MaxTargets=1"), TEXT("A blow that owes nothing"));
	if (!TestTrue(TEXT("set-up: the four skills are granted"), Skill && BesideTheirOwn && Finishing && WithoutTheKey))
	{
		return false;
	}
	const auto Owed = [](const FLastVoidFighter& Who)
	{
		float Sum = 0.0f;
		for (const FCataclysmLeechPayment& Payment : Who.System->GetLeechPayments())
		{
			Sum += Payment.Pool == ECataclysmLeechPool::Health ? Payment.Remaining : 0.0f;
		}
		return Sum;
	};
	const float Half = 50000.0f;
	User.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), Half);
	Leecher.Set(UCataclysmVitalAttributeSet::GetLifeLeechAttribute(), 5.0f);
	Dying.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10.0f);

	TestTrue(TEXT("it is used"), User.Use(Skill));
	const float Took = Struck.Lost();
	TestTrue(TEXT("one enemy is struck"), Took > 0.0f);
	TestEqual(TEXT("and the one beside it is not"), Bystander.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("a fifth of what it lost is owed"), Owed(User), Took * 0.2f, 0.01f);
	UCataclysmLeech::PayOutStep(User.Actor, 1.0f);
	TestEqual(TEXT("a third of that is back after a second"), User.Health() - Half, Took * 0.2f / 3.0f, 0.02f);
	UCataclysmLeech::PayOutStep(User.Actor, 1.0f);
	UCataclysmLeech::PayOutStep(User.Actor, 1.0f);
	TestEqual(TEXT("and all of it after three"), User.Health() - Half, Took * 0.2f, 0.02f);
	TestEqual(TEXT("where nothing more is owed"), Owed(User), 0.0f, 0.001f);

	TestTrue(TEXT("a fighter with life leech of their own uses it"), Leecher.Use(BesideTheirOwn));
	TestEqual(TEXT("and is owed a quarter, the two added"), Owed(Leecher), Second.Lost() * 0.25f, 0.01f);
	TestTrue(TEXT("one uses it on an enemy with 10 health"), Finisher.Use(Finishing));
	TestTrue(TEXT("which dies"), Dying.IsDead());
	TestEqual(TEXT("and is owed a fifth of the 10 it had"), Owed(Finisher), 2.0f, 0.01f);
	TestTrue(TEXT("control: the strike without the key is used"), Plain.Use(WithoutTheKey));
	TestTrue(TEXT("control: and strikes"), Fourth.Lost() > 0.0f);
	TestEqual(TEXT("control: and owes nothing"), Owed(Plain), 0.0f, 0.001f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSpearLongDarkTest,
	"Cataclysm.VoidFistAndSpear.LongDarkGivesAQuarterMoreAndTakesAQuarterLessBeyondFiveMetresAndNothingNearer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Long Dark: a creature stands 7 m from a fighter and another 4 m. With the buff the fighter's hit takes a quarter more
 * from the far one than before it, and the far one's hit takes a quarter less from the fighter. THE CONTROL: neither
 * figure moves for the creature 4 m away. Eight seconds later the far one's figures are what they were. The fighter
 * carries the component gear is worn on, as a player does, and the class line that has no armour, evasion or block.
 */
bool FCataclysmVoidSpearLongDarkTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FLastVoidClassLine NoDefences(TEXT("Default"));
	FLastVoidFighter User(World, FVector::ZeroVector);
	User.AddEquipment();
	FLastVoidCreature Far(World, FVector(7.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature Near(World, FVector(0.0f, 4.0f * LastVoidMetre, 0.0f));
	Far.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 20.0f);
	Near.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 20.0f);
	UCataclysmSelfBuffSkill* Skill = User.GrantRow<UCataclysmSelfBuffSkill>(TEXT("Void_Spear_Support"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Deals = [&User](const FLastVoidCreature& To)
	{
		User.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		return LastVoidPlainHit(User.Actor, To.Actor, [&To]() { return To.Lost(); });
	};
	const auto Takes = [&User](const FLastVoidCreature& From)
	{
		User.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(),
				 User.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		return LastVoidPlainHit(From.Actor, User.Actor, [&User]() { return -User.Health(); });
	};
	const float ToFar = Deals(Far);
	const float ToNear = Deals(Near);
	const float FromFar = Takes(Far);
	const float FromNear = Takes(Near);
	if (!TestTrue(TEXT("set-up: each of the four hits takes something"),
				  ToFar > 0.0f && ToNear > 0.0f && FromFar > 0.0f && FromNear > 0.0f))
	{
		return false;
	}

	TestTrue(TEXT("the buff is taken"), User.Use(Skill));
	TestEqual(TEXT("a hit on the enemy 7 m away takes a quarter more"), Deals(Far), ToFar * 1.25f, 0.1f);
	TestEqual(TEXT("and its hit takes a quarter less"), Takes(Far), FromFar * 0.75f, 0.1f);
	TestEqual(TEXT("control: a hit on the enemy 4 m away takes what it took"), Deals(Near), ToNear, 0.1f);
	TestEqual(TEXT("control: and so does its hit"), Takes(Near), FromNear, 0.1f);
	CataclysmTestWorld::RunClock(World, 8.2f);
	TestEqual(TEXT("when it is over a hit on the far enemy takes what it took"), Deals(Far), ToFar, 0.1f);
	TestEqual(TEXT("and so does the far enemy's"), Takes(Far), FromFar, 0.1f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSpearLanceTest,
	"Cataclysm.VoidFistAndSpear.LanceOfNothingRunsThroughALineOfEnemiesEachTakingAFifthMoreUpToTwiceTheFirst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Lance of Nothing: seven creatures stand 2 m apart in a line. One shot strikes them all; each takes a fifth of the
 * first's damage more than the one before it, and from the sixth on twice the first's, the most. THE CONTROL: a
 * creature 3 m beside the line is not struck. A SECOND LANCE BEGINS AGAIN: the first creature takes from it what it
 * took from the first.
 */
bool FCataclysmVoidSpearLanceTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	TArray<TUniquePtr<FLastVoidCreature>> Line;
	for (int32 Place = 0; Place < 7; ++Place)
	{
		Line.Add(MakeUnique<FLastVoidCreature>(World, FVector((1.6f + 2.0f * Place) * LastVoidMetre, 0.0f, 0.0f)));
	}
	FLastVoidCreature Aside(World, FVector(6.0f * LastVoidMetre, 3.0f * LastVoidMetre, 0.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Heavy"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	const FVector Ahead(14.0f * LastVoidMetre, 0.0f, 0.0f);
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Ahead));
	LastVoidFlyEveryShot(World);
	const float First = Line[0]->Lost();
	if (!TestTrue(TEXT("the first enemy is struck"), First > 0.0f))
	{
		return false;
	}
	for (int32 Place = 1; Place < Line.Num(); ++Place)
	{
		TestEqual(FString::Printf(TEXT("enemy %d takes %d%% of what the first took"), Place + 1,
								  100 + 20 * FMath::Min(Place, 5)),
				  Line[Place]->Lost(), First * (1.0f + 0.2f * FMath::Min(Place, 5)), 0.1f);
	}
	TestEqual(TEXT("control: the enemy 3 m beside the line is not struck"), Aside.Lost(), 0.0f, 0.01f);

	TestTrue(TEXT("it is used again"), User.UseAimedAt(Skill, Ahead));
	LastVoidFlyEveryShot(World);
	TestEqual(TEXT("and the first enemy takes from it what it took before"), Line[0]->Lost(), First * 2.0f, 0.1f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSpearAxisTest,
	"Cataclysm.VoidFistAndSpear.AxisStrikesRoundWhereItLandsThenDrawsHurtsAndSlowsEveryEnemyAndBossThereForSixSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Axis: a fighter throws it 10 m east. A creature 7 m south of the point and a boss 7 m north of it are struck as it
 * lands; the ground then draws both 3 m nearer in the first second and 3 m more in the next, which leaves them 2 m
 * apart, on either side of it, where their bodies do not meet. It hurts and slows whoever stands in it, and is gone
 * after six seconds. THE CONTROL: a creature 10 m beyond the point is neither struck, drawn nor hurt.
 */
bool FCataclysmVoidSpearAxisTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector OutsideAt = Point + FVector(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector SevenNorth(0.0f, 7.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature South(World, Point - SevenNorth);
	FLastVoidCreature Boss(World, Point + SevenNorth, ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Outside(World, OutsideAt);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Ultimate"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("the creature and the boss are struck"), South.Lost() > 0.0f && Boss.Lost() > 0.0f);
	ACataclysmGroundZone* Ground = LastVoidOnlyZoneOf(World, User.Actor);
	if (!TestNotNull(TEXT("one patch of ground stands"), Ground))
	{
		return false;
	}
	TestTrue(TEXT("at the point"), FVector::Dist2D(Ground->GetActorLocation(), Point) < 1.0f);
	TestEqual(TEXT("two enemies are drawn in the first second"), Ground->PullStep(1.0f), 2);
	TestEqual(TEXT("the creature 3 m nearer"), South.From(Point), 4.0f * LastVoidMetre, 3.0f);
	TestEqual(TEXT("and the boss too"), Boss.From(Point), 4.0f * LastVoidMetre, 3.0f);
	Ground->PullStep(1.0f);
	TestEqual(TEXT("and 3 m nearer again in the next"), South.From(Point), 1.0f * LastVoidMetre, 3.0f);
	TestEqual(TEXT("and the boss"), Boss.From(Point), 1.0f * LastVoidMetre, 3.0f);

	const float AfterTheLanding = South.Lost();
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("the ground hurts who stands in it"), South.Lost() > AfterTheLanding);
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
	TestTrue(TEXT("and slows them"), Cripple.IsValid() && South.System->HasMatchingGameplayTag(Cripple)
										 && Boss.System->HasMatchingGameplayTag(Cripple));
	TestEqual(TEXT("control: the enemy 10 m from the point is neither struck nor hurt"), Outside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor drawn"), Outside.From(OutsideAt), 0.0f, 1.0f);
	CataclysmTestWorld::RunClock(World, 5.2f);
	TestNull(TEXT("and 6.3 seconds after the throw the ground is gone"), LastVoidOnlyZoneOf(World, User.Actor));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSpearVanishingPointTest,
	"Cataclysm.VoidFistAndSpear.VanishingPointStrikesRoundBothItsEndsAndDragsEveryEnemyToThePlaceItsUserLeft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Vanishing Point: a fighter blinks 10 m east. A creature 3 m north of where they left and a boss 4 m north of where
 * they arrive are struck, and both end where the fighter LEFT. THE CONTROL: a creature 7 m from both ends is neither
 * struck nor moved. AND PAST ITS USER: 80 m away one whose body stops a creature blinks the same way, and a creature 2
 * m beyond their arrival, whose way back leads through that body, is brought all the way.
 */
bool FCataclysmVoidSpearVanishingPointTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Arrival(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector BesideTheWay(5.0f * LastVoidMetre, -5.0f * LastVoidMetre, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature LeftBehind(World, FVector(0.0f, 3.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature Boss(World, Arrival + FVector(0.0f, 4.0f * LastVoidMetre, 0.0f),
						   ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Neither(World, BesideTheWay);
	FLastVoidFighter Solid(World, Elsewhere);
	FLastVoidCreature Behind(World, Elsewhere + Arrival + FVector(2.0f * LastVoidMetre, 0.0f, 0.0f));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Spear_Movement"));
	UCataclysmMovementSkill* PastThem = Solid.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Spear_Movement"));
	if (!TestTrue(TEXT("set-up: the row is granted twice"), Skill && PastThem))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Arrival));
	TestTrue(TEXT("its user arrives 10 m away"), FVector::Dist2D(User.Actor->GetActorLocation(), Arrival) < 5.0f);
	TestTrue(TEXT("the enemy where they left and the boss where they arrived are struck"),
			 LeftBehind.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("the enemy is brought to the place they left (%.0f cm from it)"),
							 LeftBehind.From(FVector::ZeroVector)),
			 LeftBehind.From(FVector::ZeroVector) < 5.0f);
	TestTrue(FString::Printf(TEXT("and so is the boss, beside it (%.0f cm)"), Boss.From(FVector::ZeroVector)),
			 Boss.From(FVector::ZeroVector) < LastVoidHeapedCm);
	TestEqual(TEXT("control: the enemy 7 m from both ends is not struck"), Neither.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Neither.From(BesideTheWay), 0.0f, 1.0f);

	Solid.BlockBodies();
	TestTrue(TEXT("one with a solid body uses it"), Solid.UseAimedAt(PastThem, Elsewhere + Arrival));
	TestTrue(TEXT("and arrives"), FVector::Dist2D(Solid.Actor->GetActorLocation(), Elsewhere + Arrival) < 5.0f);
	TestTrue(FString::Printf(TEXT("an enemy behind them is brought past them to the place they left (%.0f cm from it)"),
							 Behind.From(Elsewhere)),
			 Behind.From(Elsewhere) < 5.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSpearAnchorTest,
	"Cataclysm.VoidFistAndSpear.AnchorHoldsTheFirstEnemyItReachesAndDragsTheOthersWithinFourMetresToIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Anchor: a fighter throws at a creature 8 m east. It is struck, held and stays where it is. One 3.5 m north of it and
 * one 3 m behind it are dragged to it and take no damage: the spear stops at the first enemy it reaches. 2.3 seconds
 * later it is free. THE CONTROL: a creature 6 m south of it stays. AND A BLOW THAT KILLS DRAWS THEM TOO: 80 m away the
 * same with a creature on its last health.
 */
bool FCataclysmVoidSpearAnchorTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector StruckAt(8.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector ToTheNorth(0.0f, 3.5f * LastVoidMetre, 0.0f);
	const FVector OutsideAt = StruckAt - FVector(0.0f, 6.0f * LastVoidMetre, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Struck(World, StruckAt);
	FLastVoidCreature North(World, StruckAt + ToTheNorth);
	FLastVoidCreature Behind(World, StruckAt + FVector(3.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature Outside(World, OutsideAt);
	FLastVoidFighter Killer(World, Elsewhere);
	FLastVoidCreature Dying(World, Elsewhere + StruckAt);
	FLastVoidCreature Mourner(World, Elsewhere + StruckAt + ToTheNorth);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
	UCataclysmProjectileSkill* Killing = Killer.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Special"));
	if (!TestTrue(TEXT("set-up: the row is granted twice"), Skill && Killing))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, StruckAt));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("the first enemy it reaches is struck"), Struck.Lost() > 0.0f);
	TestTrue(TEXT("and held"), UCataclysmSkillEffects::IsPinned(Struck.Actor));
	TestTrue(FString::Printf(TEXT("and stays where it was (moved %.0f cm)"), Struck.From(StruckAt)),
			 Struck.From(StruckAt) < 5.0f);
	TestTrue(FString::Printf(TEXT("the enemy 3.5 m north is dragged to it (%.0f cm away)"), North.From(StruckAt)),
			 North.From(StruckAt) < LastVoidHeapedCm);
	TestTrue(FString::Printf(TEXT("and so is the one behind it (%.0f cm away)"), Behind.From(StruckAt)),
			 Behind.From(StruckAt) < LastVoidHeapedCm);
	TestEqual(TEXT("neither takes damage"), North.Lost() + Behind.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("nor is held"), UCataclysmSkillEffects::IsPinned(North.Actor)
									   || UCataclysmSkillEffects::IsPinned(Behind.Actor));
	TestEqual(TEXT("control: the enemy 6 m away stays"), Outside.From(OutsideAt), 0.0f, 1.0f);
	CataclysmTestWorld::RunClock(World, 2.3f);
	TestFalse(TEXT("2.3 seconds later the struck one is free"), UCataclysmSkillEffects::IsPinned(Struck.Actor));

	Dying.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	TestTrue(TEXT("one is thrown at an enemy on its last health"), Killer.UseAimedAt(Killing, Elsewhere + StruckAt));
	LastVoidFlyEveryShot(World);
	TestTrue(TEXT("which dies"), Dying.IsDead());
	TestTrue(FString::Printf(TEXT("and its neighbour is dragged to where it stood (%.0f cm away)"),
							 Mourner.From(Elsewhere + StruckAt)),
			 Mourner.From(Elsewhere + StruckAt) < LastVoidHeapedCm);
	return true;
}

// ---------------------------------------------------------------------------
// THE WAND AND THE WHIP
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandAndWhipGivenTest,
	"Cataclysm.VoidWandWhipDagger.AVoidWandAndAVoidWhipEachGiveTheirFiveSkillsAndTheVoidsAuraAllOfThemBuilt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A weapon carrying Void gives the skills its rows name: five and the Void's Aura for each of the two, in the slots the
 * owner's list of 2026-12-21 gives them, each with a template, a cell the game reads, and its own damage, cooldown and
 * mana. MANY ARMS' 200 IS ONE LASH OF NINE, the owner's ruling of that evening for an Ultimate that strikes many times
 * and keeps its user from attacking: 450% for every second it lasts, at the price of one hit of 400%.
 */
bool FCataclysmVoidWandAndWhipGivenTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	using ESlot = ECataclysmAbilitySlot;
	using EShape = ECataclysmSkillShape;

	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("the weapon skill table loads"), Table))
	{
		return false;
	}
	const FLastVoidRow Expected[] = {
		{TEXT("Wand"), ESlot::Support, TEXT("Unmaking"), EShape::Debuff, -1.0f, 8.0f, 36.0f},
		{TEXT("Wand"), ESlot::Heavy, TEXT("Null Bolt"), EShape::Projectile, 151.0f, 0.0f, 9.0f},
		{TEXT("Wand"), ESlot::Ultimate, TEXT("Silence"), EShape::Strike, 350.0f, 21.9f, 164.0f},
		{TEXT("Wand"), ESlot::Movement, TEXT("Step Between"), EShape::Movement, -1.0f, 4.0f, 16.0f},
		{TEXT("Wand"), ESlot::Special, TEXT("Dread Whisper"), EShape::Debuff, 150.0f, 3.0f, 14.0f},
		{TEXT("Whip"), ESlot::Support, TEXT("Grasping Dark"), EShape::Aura, -1.0f, 8.0f, 24.0f},
		{TEXT("Whip"), ESlot::Heavy, TEXT("Crack Together"), EShape::Strike, 224.0f, 0.0f, 9.0f},
		{TEXT("Whip"), ESlot::Ultimate, TEXT("Many Arms"), EShape::Strike, 200.0f, 31.3f, 234.0f},
		{TEXT("Whip"), ESlot::Movement, TEXT("Dragged Under"), EShape::Movement, -1.0f, 4.4f, 16.0f},
		{TEXT("Whip"), ESlot::Special, TEXT("Snatch"), EShape::Projectile, -1.0f, 1.4f, 14.0f},
	};
	for (const TCHAR* Weapon : {TEXT("Wand"), TEXT("Whip")})
	{
		TestEqual(FString::Printf(TEXT("a Void %s gives five skills and the Aura"), Weapon),
				  UCataclysmWeaponSkills::SkillsFor(Table, Weapon, TEXT("Void")).Num(), 6);
	}
	for (const FLastVoidRow& Each : Expected)
	{
		LastVoidRowIsGiven(*this, Table, Each);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandAndWhipKeysTest,
	"Cataclysm.VoidWandWhipDagger.TheFourNewKeysAreReadAndABadValueOrAMissingPartnerIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The cells of the four new keys, `SilenceSeconds`, `FearSeconds`, `PullsToFarthest` and `TakesEnemiesAlong`, read with
 * no error and hold their figures, and a cell with none of them holds each key's nothing. Then every refusal, each said
 * by its reason. The generator refuses the same cells: `tools/tests/test_void_skill_keys.py`.
 */
bool FCataclysmVoidWandAndWhipKeysTest::RunTest(const FString&)
{
	const auto Reads = [this](const TCHAR* Cell)
	{
		FString Error;
		const FCataclysmSkillShapeParams Params = UCataclysmSkillShapes::ParseParams(Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' reads with no error (%s)"), Cell, *Error), Error.IsEmpty());
		return Params;
	};
	TestEqual(TEXT("Silence silences for 4 seconds"),
			  Reads(TEXT("Radius=12; Angle=360; SilenceSeconds=4")).SilenceSeconds, 4.0f, 0.001f);
	TestEqual(TEXT("Step Between for a second and a half"),
			  Reads(TEXT("Mode=Blink; Range=10; Radius=3; SilenceSeconds=1.5")).SilenceSeconds, 1.5f, 0.001f);
	TestEqual(TEXT("Dread Whisper frightens for 3 seconds"),
			  Reads(TEXT("Range=14; Radius=4; MaxTargets=4; FearSeconds=3")).FearSeconds, 3.0f, 0.001f);
	TestTrue(TEXT("Crack Together pulls to the farthest"),
			 Reads(TEXT("Radius=5; Angle=45; Ailment=VoidSplinter; ForcedMovement=Pull; PullsToFarthest=1"))
				 .bPullsToFarthest);
	TestTrue(TEXT("Dragged Under takes enemies along"),
			 Reads(TEXT("Mode=Blink; Range=12; Radius=3; TakesEnemiesAlong=1")).bTakesEnemiesAlong);

	const FCataclysmSkillShapeParams Plain = Reads(TEXT("Mode=Blink; Range=10; Radius=3"));
	TestEqual(TEXT("control: a cell with none of them silences nobody"), Plain.SilenceSeconds, 0.0f);
	TestEqual(TEXT("control: and frightens nobody"), Plain.FearSeconds, 0.0f);
	TestFalse(TEXT("control: pulls to no farthest and takes nobody along"),
			  Plain.bPullsToFarthest || Plain.bTakesEnemiesAlong);

	struct FRefusal
	{
		const TCHAR* Cell;
		const TCHAR* Says;
	};
	const FRefusal Refused[] = {
		{TEXT("Radius=12; SilenceSeconds=0"), TEXT("SilenceSeconds=0 must be above nought")},
		{TEXT("Range=14; Radius=4; MaxTargets=4; FearSeconds=0"), TEXT("FearSeconds=0 must be above nought")},
		{TEXT("Radius=5; ForcedMovement=Pull; PullsToFarthest=2"), TEXT("PullsToFarthest=2 must be 1")},
		{TEXT("Radius=5; PullsToFarthest=1"),
		 TEXT("PullsToFarthest needs a ForcedMovement naming Pull and more than one target")},
		{TEXT("Radius=5; MaxTargets=1; ForcedMovement=Pull; PullsToFarthest=1"),
		 TEXT("PullsToFarthest needs a ForcedMovement naming Pull and more than one target")},
		{TEXT("Mode=Blink; Range=10; Radius=5; TakesEnemiesAlong=0"), TEXT("TakesEnemiesAlong=0 must be 1")},
		{TEXT("Mode=Leap; Range=10; Radius=5; TakesEnemiesAlong=1"),
		 TEXT("TakesEnemiesAlong needs Mode=Blink and a Radius above nought")},
		{TEXT("Mode=Blink; Range=10; TakesEnemiesAlong=1"),
		 TEXT("TakesEnemiesAlong needs Mode=Blink and a Radius above nought")},
	};
	for (const FRefusal& Each : Refused)
	{
		FString Error;
		UCataclysmSkillShapes::ParseParams(Each.Cell, &Error);
		TestTrue(FString::Printf(TEXT("'%s' is refused with '%s' (said '%s')"), Each.Cell, Each.Says, *Error),
				 Error.Contains(Each.Says));
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandUnmakingTest,
	"Cataclysm.VoidWandWhipDagger.UnmakingMakesSixEnemiesStandingTogetherTakeMoreFromAnybodyAndDealLessForEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Unmaking: seven enemies stand together, one of them a boss, and a fighter curses at the middle of them. The curse
 * itself hurts nobody. SOMEBODY ELSE'S hit then takes 15% more than before from each of the six nearest the aim, and
 * their hits take a fifth less. THE CONTROLS: the seventh deals and takes what it did, and 80 m away one that stands 5
 * m from the enemy pointed at is not cursed. Eight seconds later every figure is what it was.
 */
bool FCataclysmVoidWandUnmakingTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Middle(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);
	const FVector North(0.0f, 1.0f * LastVoidMetre, 0.0f);
	const FVector East(1.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter SomebodyElse(World, FVector(-20.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature First(World, Middle);
	FLastVoidCreature Second(World, Middle + North * 1.6f);
	FLastVoidCreature Third(World, Middle - North * 1.6f);
	FLastVoidCreature Fourth(World, Middle + East * 1.7f);
	FLastVoidCreature Fifth(World, Middle - East * 1.7f);
	FLastVoidCreature Boss(World, Middle + North * 2.2f + East * 2.2f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Seventh(World, Middle - North * 2.6f - East * 2.6f);
	FLastVoidFighter Another(World, Elsewhere);
	FLastVoidCreature PointedAt(World, Elsewhere + Middle);
	FLastVoidCreature Apart(World, Elsewhere + Middle + North * 5.0f);
	UCataclysmDebuffSkill* Skill = User.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Support"));
	UCataclysmDebuffSkill* Elsewheres = Another.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Support"));
	if (!TestTrue(TEXT("set-up: the row is granted twice"), Skill && Elsewheres))
	{
		return false;
	}
	const auto Deals = [&SomebodyElse](const FLastVoidCreature& To)
	{
		return LastVoidPlainHit(SomebodyElse.Actor, To.Actor, [&To]() { return To.Lost(); });
	};
	const auto Takes = [&SomebodyElse](const FLastVoidCreature& From)
	{
		return LastVoidPlainHit(From.Actor, SomebodyElse.Actor,
								[&SomebodyElse]() { return 100000.0f - SomebodyElse.Health(); });
	};
	const FLastVoidCreature* const Cursed[] = {&First, &Second, &Third, &Fourth, &Fifth, &Boss};
	const int32 CursedCount = UE_ARRAY_COUNT(Cursed);
	float DealtBefore[UE_ARRAY_COUNT(Cursed)];
	float TakenBefore[UE_ARRAY_COUNT(Cursed)];
	for (int32 Each = 0; Each < CursedCount; ++Each)
	{
		Cursed[Each]->Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		DealtBefore[Each] = Deals(*Cursed[Each]);
		TakenBefore[Each] = Takes(*Cursed[Each]);
		if (!TestTrue(FString::Printf(TEXT("set-up: hits on and by enemy %d take something"), Each + 1),
					  DealtBefore[Each] > 0.0f && TakenBefore[Each] > 0.0f))
		{
			return false;
		}
	}
	Seventh.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	const float ToSeventh = Deals(Seventh);
	const float FromSeventh = Takes(Seventh);

	const float FirstHadLost = First.Lost();
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Middle));
	TestEqual(TEXT("the curse itself takes nothing"), First.Lost(), FirstHadLost, 0.01f);
	for (int32 Each = 0; Each < CursedCount; ++Each)
	{
		TestEqual(FString::Printf(TEXT("a hit of somebody else on cursed enemy %d takes 15%% more"), Each + 1),
				  Deals(*Cursed[Each]), DealtBefore[Each] * 1.15f, 0.1f);
		TestEqual(FString::Printf(TEXT("and enemy %d's hit takes a fifth less"), Each + 1), Takes(*Cursed[Each]),
				  TakenBefore[Each] * 0.8f, 0.1f);
	}
	TestEqual(TEXT("control: a hit on the seventh takes what it took"), Deals(Seventh), ToSeventh, 0.1f);
	TestEqual(TEXT("control: and so does its hit"), Takes(Seventh), FromSeventh, 0.1f);

	const FGameplayTag Weaken = UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"));
	TestTrue(TEXT("another uses it with only two enemies near"), Another.UseAimedAt(Elsewheres, Elsewhere + Middle));
	TestTrue(TEXT("the one pointed at is cursed"),
			 Weaken.IsValid() && PointedAt.System->HasMatchingGameplayTag(Weaken));
	TestFalse(TEXT("control: the one 5 m from it is not"), Apart.System->HasMatchingGameplayTag(Weaken));

	CataclysmTestWorld::RunClock(World, 8.2f);
	TestEqual(TEXT("when it is over a hit takes what it took"), Deals(First), DealtBefore[0], 0.1f);
	TestEqual(TEXT("and the enemy's hit too"), Takes(First), TakenBefore[0], 0.1f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandNullBoltTest,
	"Cataclysm.VoidWandWhipDagger.NullBoltFliesThroughEveryEnemyInItsLineAndGivesEachOneVoidSplinter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Null Bolt: four creatures and a boss stand 2.5 m apart in a line. One bolt strikes all five; the four creatures lose
 * the same, and each of the five carries a splinter. THE CONTROLS: a creature 3 m beside the line, and one 16.5 m away
 * in it when the bolt flies 14, are neither struck nor splintered.
 */
bool FCataclysmVoidWandNullBoltTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	TArray<TUniquePtr<FLastVoidCreature>> Line;
	for (int32 Place = 0; Place < 5; ++Place)
	{
		// THE THIRD IS A BOSS, so two stand behind one.
		Line.Add(MakeUnique<FLastVoidCreature>(World, FVector((2.0f + 2.5f * Place) * LastVoidMetre, 0.0f, 0.0f),
											   Place == 2 ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0));
	}
	FLastVoidCreature Aside(World, FVector(6.0f * LastVoidMetre, 3.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature Beyond(World, FVector(16.5f * LastVoidMetre, 0.0f, 0.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, FVector(20.0f * LastVoidMetre, 0.0f, 0.0f)));
	LastVoidFlyEveryShot(World);
	const float First = Line[0]->Lost();
	TestTrue(TEXT("the first enemy is struck"), First > 0.0f);
	for (int32 Place = 0; Place < Line.Num(); ++Place)
	{
		TestTrue(FString::Printf(TEXT("enemy %d in the line is struck"), Place + 1), Line[Place]->Lost() > 0.0f);
		TestTrue(FString::Printf(TEXT("and carries a splinter (enemy %d)"), Place + 1),
				 Line[Place]->Carries(LastVoidSplinter));
		if (Place != 2)
		{
			TestEqual(FString::Printf(TEXT("and lost what the first did (enemy %d)"), Place + 1), Line[Place]->Lost(),
					  First, 0.1f);
		}
	}
	TestEqual(TEXT("control: the enemy 3 m beside the line is not struck"), Aside.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: nor splintered"), Aside.Carries(LastVoidSplinter));
	TestEqual(TEXT("control: nor is the one 16.5 m away, beyond its 14 m"), Beyond.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: which is not splintered either"), Beyond.Carries(LastVoidSplinter));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandSilenceTest,
	"Cataclysm.VoidWandWhipDagger.SilenceStrikesEveryEnemyWithinTwelveMetresAndSilencesThemAndABossForFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Silence: a creature 11 m in front of a fighter, one 3 m beside them and a boss 11 m behind them are struck and
 * silenced, and four seconds later none of them is. What a silence takes from a creature and leaves it, its basic
 * attack, is `CataclysmSilenceTests.cpp`'s subject. THE CONTROL: a creature 14 m away is neither struck nor silenced.
 */
bool FCataclysmVoidWandSilenceTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Ahead(World, FVector(11.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature Beside(World, FVector(0.0f, 3.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature Boss(World, FVector(-11.0f * LastVoidMetre, 0.0f, 0.0f),
						   ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature TooFar(World, FVector(0.0f, -14.0f * LastVoidMetre, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Wand_Ultimate"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Silenced = [](const FLastVoidCreature& Creature)
	{
		return UCataclysmSilence::IsSilenced(Creature.Actor);
	};

	TestTrue(TEXT("it is used"), User.Use(Skill));
	TestTrue(TEXT("the enemy 11 m ahead, the one beside and the boss behind are struck"),
			 Ahead.Lost() > 0.0f && Beside.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(TEXT("both creatures are silenced"), Silenced(Ahead) && Silenced(Beside));
	TestTrue(TEXT("and the boss too"), Silenced(Boss));
	TestEqual(TEXT("control: the enemy 14 m away is not struck"), TooFar.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: nor silenced"), Silenced(TooFar));
	CataclysmTestWorld::RunClock(World, 3.7f);
	TestTrue(TEXT("3.7 seconds on all three are silenced"), Silenced(Ahead) && Silenced(Beside) && Silenced(Boss));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 4.3 seconds on none is"), Silenced(Ahead) || Silenced(Beside) || Silenced(Boss));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandStepBetweenTest,
	"Cataclysm.VoidWandWhipDagger.StepBetweenStrikesRoundBothItsEndsAndSilencesWhoeverItStrikesForASecondAndAHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Step Between: a fighter blinks 10 m east. A creature 2 m north of where they left and a boss 2.4 m north of where
 * they arrive are struck and silenced, stay where they stand, and are free 1.8 seconds later. THE CONTROL: a creature 7
 * m from both ends is neither struck nor silenced.
 */
bool FCataclysmVoidWandStepBetweenTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Arrival(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector LeftBehindAt(0.0f, 2.0f * LastVoidMetre, 0.0f);
	const FVector BossAt = Arrival + FVector(0.0f, 2.4f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature LeftBehind(World, LeftBehindAt);
	FLastVoidCreature Boss(World, BossAt, ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Neither(World, FVector(5.0f * LastVoidMetre, -5.0f * LastVoidMetre, 0.0f));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Wand_Movement"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Silenced = [](const FLastVoidCreature& Creature)
	{
		return UCataclysmSilence::IsSilenced(Creature.Actor);
	};

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Arrival));
	TestTrue(TEXT("its user arrives 10 m away"), FVector::Dist2D(User.Actor->GetActorLocation(), Arrival) < 5.0f);
	TestTrue(TEXT("the enemy where they left and the boss where they arrived are struck"),
			 LeftBehind.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(TEXT("and both are silenced"), Silenced(LeftBehind) && Silenced(Boss));
	TestEqual(TEXT("and neither is moved"), FMath::Max(LeftBehind.From(LeftBehindAt), Boss.From(BossAt)), 0.0f, 1.0f);
	TestEqual(TEXT("control: the enemy 7 m from both ends is not struck"), Neither.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: nor silenced"), Silenced(Neither));
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestTrue(TEXT("1.2 seconds on both are silenced"), Silenced(LeftBehind) && Silenced(Boss));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 1.8 seconds on neither is"), Silenced(LeftBehind) || Silenced(Boss));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWandDreadWhisperTest,
	"Cataclysm.VoidWandWhipDagger.DreadWhisperStrikesFourEnemiesStandingTogetherWhoRunFromItsUserThoughABossStands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Dread Whisper: a fighter aims at the first of five enemies standing together 10 m away. The four nearest the aim are
 * struck: three creatures, which run from the fighter's place for three seconds, and a boss, which is hurt and does
 * not. THE CONTROL: the fifth is neither struck nor frightened.
 */
bool FCataclysmVoidWandDreadWhisperTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector PointedAt(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector Home(0.0f, 1.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, Home);
	FLastVoidCreature First(World, PointedAt);
	FLastVoidCreature North(World, PointedAt + FVector(0.0f, 1.8f * LastVoidMetre, 0.0f));
	FLastVoidCreature South(World, PointedAt - FVector(0.0f, 1.8f * LastVoidMetre, 0.0f));
	FLastVoidCreature Boss(World, PointedAt + FVector(2.4f * LastVoidMetre, 0.0f, 0.0f),
						   ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Fifth(World, PointedAt - FVector(3.4f * LastVoidMetre, 0.0f, 0.0f));
	UCataclysmDebuffSkill* Skill = User.GrantRow<UCataclysmDebuffSkill>(TEXT("Void_Wand_Special"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Afraid = [](const FLastVoidCreature& Creature) { return UCataclysmFear::IsFeared(Creature.Actor); };

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, PointedAt));
	TestTrue(TEXT("the enemy pointed at and the two beside it are struck"),
			 First.Lost() > 0.0f && North.Lost() > 0.0f && South.Lost() > 0.0f);
	TestTrue(TEXT("and all three are afraid"), Afraid(First) && Afraid(North) && Afraid(South));
	FVector From = FVector::ZeroVector;
	TestTrue(TEXT("and run from where its user stands"),
			 UCataclysmFear::FleeSourceOf(First.Actor, From) && FVector::Dist2D(From, Home) < 1.0f);
	TestTrue(TEXT("the boss is struck"), Boss.Lost() > 0.0f);
	TestFalse(TEXT("and is not afraid"), Afraid(Boss));
	TestEqual(TEXT("control: the fifth is not struck"), Fifth.Lost(), 0.0f, 0.01f);
	TestFalse(TEXT("control: nor afraid"), Afraid(Fifth));
	CataclysmTestWorld::RunClock(World, 2.7f);
	TestTrue(TEXT("2.7 seconds on they are still afraid"), Afraid(First) && Afraid(North) && Afraid(South));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 3.3 seconds on none is"), Afraid(First) || Afraid(North) || Afraid(South));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWhipGraspingDarkTest,
	"Cataclysm.VoidWandWhipDagger.GraspingDarkSlowsAndSplintersWhoeverIsWithinFiveMetresEverySecondForEightSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Grasping Dark: a creature and a boss stand 4 m from a fighter. A second after the fighter uses it both carry a
 * splinter and are slowed by 40%. EVERY SECOND, because a splinter lasts four: six seconds after the use the creature
 * still carries one, and one that was taken away after the first second does not. A creature that comes near once the
 * eight seconds are over is not touched. THE CONTROL: neither is a creature 7 m away while the arms are out.
 */
bool FCataclysmVoidWhipGraspingDarkTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector FarAway(0.0f, 40.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Stays(World, FVector(4.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature Leaves(World, FVector(0.0f, 4.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature Boss(World, FVector(-4.0f * LastVoidMetre, 0.0f, 0.0f),
						   ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Outside(World, FVector(0.0f, -7.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature ComesLate(World, FarAway);
	UCataclysmAuraSkill* Skill = User.GrantRow<UCataclysmAuraSkill>(TEXT("Void_Whip_Support"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Speed = [](const FLastVoidCreature& Creature) { return Creature.Actor->CrippleMultiplier(); };

	TestTrue(TEXT("it is used"), User.Use(Skill));
	CataclysmTestWorld::RunClock(World, 1.1f);
	TestTrue(TEXT("a second on the creature and the boss carry a splinter"),
			 Stays.Carries(LastVoidSplinter) && Boss.Carries(LastVoidSplinter));
	TestEqual(TEXT("the creature keeps 60% of its speed"), Speed(Stays), 0.6f, 0.001f);
	TestEqual(TEXT("and the boss too"), Speed(Boss), 0.6f, 0.001f);
	TestTrue(TEXT("set-up: the one that is about to leave carries a splinter"), Leaves.Carries(LastVoidSplinter));
	Leaves.Actor->SetActorLocation(-FarAway);

	CataclysmTestWorld::RunClock(World, 4.9f);
	TestTrue(TEXT("six seconds on the creature that stayed carries one"), Stays.Carries(LastVoidSplinter));
	TestFalse(TEXT("and the one that left after the first second does not"), Leaves.Carries(LastVoidSplinter));
	TestFalse(TEXT("control: the enemy 7 m away was never splintered"), Outside.Carries(LastVoidSplinter));
	TestEqual(TEXT("control: nor slowed"), Speed(Outside), 1.0f, 0.001f);
	TestEqual(TEXT("control: nor hurt"), Outside.Lost(), 0.0f, 0.01f);

	CataclysmTestWorld::RunClock(World, 2.4f);
	ComesLate.Actor->SetActorLocation(FVector(3.0f * LastVoidMetre, 3.0f * LastVoidMetre, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestFalse(TEXT("one that comes near after eight seconds is not splintered"), ComesLate.Carries(LastVoidSplinter));
	TestEqual(TEXT("nor slowed"), Speed(ComesLate), 1.0f, 0.001f);
	// 9.9 SECONDS ON, and a splinter lasts four: this one was laid after the sixth second.
	TestTrue(TEXT("and the creature that stayed was splintered to the end"), Stays.Carries(LastVoidSplinter));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWhipCrackTogetherTest,
	"Cataclysm.VoidWandWhipDagger.CrackTogetherDragsEverythingItStrikesToTheFarthestEnemyItStruckAndSplintersThemAll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Crack Together: three creatures stand in the narrow cone, the farthest 4.8 m away. All are struck and splintered; the
 * farthest stays and the other two end touching it. THE CONTROL: a creature 4 m away outside the cone is neither struck
 * nor moved. A FARTHEST THAT DIES of the blow still says where the others go, 80 m away, where the other is a boss, and
 * a boss is dragged too, onto the very place, for the dead one's body is in nobody's way. AND A LONE ENEMY STAYS, 160 m
 * away, for it is the farthest itself: nothing is pulled toward the user.
 */
bool FCataclysmVoidWhipCrackTogetherTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const auto At = [](float Metres, float Degrees)
	{
		return FVector(Metres * LastVoidMetre, 0.0f, 0.0f).RotateAngleAxis(Degrees, FVector::UpVector);
	};
	const FVector Ahead = At(5.0f, 0.0f);
	const FVector FarthestAt = At(4.8f, 0.0f);
	const FVector AsideAt = At(4.0f, 70.0f);
	const FVector Second(0.0f, 80.0f * LastVoidMetre, 0.0f);
	const FVector Third(0.0f, 160.0f * LastVoidMetre, 0.0f);
	// TWO CREATURES TOUCH WHEN THEIR MIDDLES ARE 96 CM APART. The one to the left begins 156 cm from the farthest and
	// comes to it from the side, so that it is not in the way of the nearest, which begins 300 cm from it.
	constexpr float TouchingCm = 120.0f;
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Farthest(World, FarthestAt);
	FLastVoidCreature Near(World, At(1.8f, 0.0f));
	FLastVoidCreature Left(World, At(4.5f, 19.0f));
	FLastVoidCreature Aside(World, AsideAt);
	FLastVoidFighter Killer(World, Second);
	FLastVoidCreature Dying(World, Second + FarthestAt);
	FLastVoidCreature Boss(World, Second + At(1.8f, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidFighter Duellist(World, Third);
	FLastVoidCreature Lone(World, Third + At(3.0f, 0.0f));
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Heavy"));
	UCataclysmStrikeSkill* Killing = Killer.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Heavy"));
	UCataclysmStrikeSkill* OnOne = Duellist.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Heavy"));
	if (!TestTrue(TEXT("set-up: the row is granted three times"), Skill && Killing && OnOne))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Ahead));
	TestTrue(TEXT("all three in the cone are struck"),
			 Farthest.Lost() > 0.0f && Near.Lost() > 0.0f && Left.Lost() > 0.0f);
	TestTrue(TEXT("and splintered"), Farthest.Carries(LastVoidSplinter) && Near.Carries(LastVoidSplinter)
										 && Left.Carries(LastVoidSplinter));
	TestEqual(TEXT("the farthest stays where it stood"), Farthest.From(FarthestAt), 0.0f, 1.0f);
	TestTrue(FString::Printf(TEXT("the nearest is dragged to it (%.0f cm away)"), Near.From(FarthestAt)),
			 Near.From(FarthestAt) < TouchingCm);
	TestTrue(FString::Printf(TEXT("and so is the one to the left (%.0f cm away)"), Left.From(FarthestAt)),
			 Left.From(FarthestAt) < TouchingCm);
	TestEqual(TEXT("control: the enemy outside the cone is not struck"), Aside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Aside.From(AsideAt), 0.0f, 1.0f);

	Dying.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
	TestTrue(TEXT("one is used on a farthest enemy with its last health"), Killer.UseAimedAt(Killing, Second + Ahead));
	TestTrue(TEXT("which dies"), Dying.IsDead());
	TestTrue(TEXT("the boss before it is struck"), Boss.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("and dragged to where the other stood (%.0f cm away)"),
							 Boss.From(Second + FarthestAt)),
			 Boss.From(Second + FarthestAt) < 20.0f);

	TestTrue(TEXT("one is used on a lone enemy"), Duellist.UseAimedAt(OnOne, Third + Ahead));
	TestTrue(TEXT("which is struck"), Lone.Lost() > 0.0f);
	TestEqual(TEXT("and stays"), Lone.From(Third + At(3.0f, 0.0f)), 0.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWhipManyArmsTest,
	"Cataclysm.VoidWandWhipDagger.ManyArmsLashesNineTimesInFourSecondsAndEachLashDragsWhatItHitsCloserABossToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Many Arms: a creature and a boss stand 7 m from a fighter, on two sides. The first lash falls at the press and drags
 * both 2 m nearer, the second half a second later 1 m, each half as far as the one before (the rule for a second pull
 * within five seconds). In four seconds the creature loses nine times what the first lash took, stands about 3 m away,
 * and is lashed no more after that. THE CONTROL: a creature 10 m away is neither struck nor moved.
 */
bool FCataclysmVoidWhipManyArmsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Home = FVector::ZeroVector;
	const FVector OutsideAt(0.0f, 10.0f * LastVoidMetre, 0.0f);
	FLastVoidFighter User(World, Home);
	FLastVoidCreature East(World, FVector(7.0f * LastVoidMetre, 0.0f, 0.0f));
	FLastVoidCreature Boss(World, FVector(-7.0f * LastVoidMetre, 0.0f, 0.0f),
						   ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Outside(World, OutsideAt);
	UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Whip_Ultimate"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.Use(Skill));
	const float OneLash = East.Lost();
	TestTrue(TEXT("the first lash strikes the creature and the boss"), OneLash > 0.0f && Boss.Lost() > 0.0f);
	TestEqual(TEXT("and drags the creature 2 m nearer"), East.From(Home), 5.0f * LastVoidMetre, 5.0f);
	TestEqual(TEXT("and the boss"), Boss.From(Home), 5.0f * LastVoidMetre, 5.0f);
	CataclysmTestWorld::RunClock(World, 0.7f);
	TestEqual(TEXT("the second takes the same"), East.Lost(), OneLash * 2.0f, 0.1f);
	TestEqual(TEXT("and drags it 1 m"), East.From(Home), 4.0f * LastVoidMetre, 5.0f);
	CataclysmTestWorld::RunClock(World, 3.6f);
	TestEqual(TEXT("after four seconds it has been lashed nine times"), East.Lost(), OneLash * 9.0f, 0.5f);
	TestEqual(TEXT("and stands 3 m away"), East.From(Home), 3.0f * LastVoidMetre, 10.0f);
	TestEqual(TEXT("and so does the boss"), Boss.From(Home), 3.0f * LastVoidMetre, 10.0f);
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("and it is lashed no more"), East.Lost(), OneLash * 9.0f, 0.5f);
	TestEqual(TEXT("control: the enemy 10 m away is not struck"), Outside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Outside.From(OutsideAt), 0.0f, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWhipDraggedUnderTest,
	"Cataclysm.VoidWandWhipDagger.DraggedUnderTakesTheEnemiesBesideItsUserAlongButNoBossAndPutsNobodyBehindAWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Dragged Under: a fighter goes 12 m east. Two creatures 2 m from where they stood arrive with them, each 2 m from
 * them, and are struck there. A boss 2.5 m from where they stood stays and is struck where it stands. THE CONTROL: a
 * creature 5 m from where they stood stays and is not struck. BEFORE A WALL, 80 m away: the wall stands 1 m beyond
 * where they arrive, and a creature taken along is put down on their side of it.
 */
bool FCataclysmVoidWhipDraggedUnderTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Arrival(12.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector BossAt(-2.5f * LastVoidMetre, 0.0f, 0.0f);
	const FVector FartherAt(0.0f, 5.0f * LastVoidMetre, 0.0f);
	const FVector Elsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);
	const FVector WallAt = Elsewhere + Arrival + FVector(1.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature North(World, FVector(0.0f, 2.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature South(World, FVector(0.0f, -2.0f * LastVoidMetre, 0.0f));
	FLastVoidCreature Boss(World, BossAt, ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Farther(World, FartherAt);
	FLastVoidFighter BeforeTheWall(World, Elsewhere);
	FLastVoidCreature Taken(World, Elsewhere + FVector(0.0f, 2.0f * LastVoidMetre, 0.0f));
	LastVoidWall(World, WallAt, FVector(20.0f, 6.0f * LastVoidMetre, 3.0f * LastVoidMetre));
	UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Whip_Movement"));
	UCataclysmMovementSkill* ToTheWall = BeforeTheWall.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Whip_Movement"));
	if (!TestTrue(TEXT("set-up: the row is granted twice"), Skill && ToTheWall))
	{
		return false;
	}

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Arrival));
	TestTrue(TEXT("its user arrives 12 m away"), FVector::Dist2D(User.Actor->GetActorLocation(), Arrival) < 5.0f);
	TestEqual(TEXT("the first creature beside them arrives 2 m from them"), North.From(Arrival), 2.0f * LastVoidMetre,
			  10.0f);
	TestEqual(TEXT("and so does the second"), South.From(Arrival), 2.0f * LastVoidMetre, 10.0f);
	TestTrue(TEXT("and both are struck"), North.Lost() > 0.0f && South.Lost() > 0.0f);
	TestEqual(TEXT("the boss stays"), Boss.From(BossAt), 0.0f, 1.0f);
	TestTrue(TEXT("and is struck where it stands"), Boss.Lost() > 0.0f);
	TestEqual(TEXT("control: the enemy 5 m away stays"), Farther.From(FartherAt), 0.0f, 1.0f);
	TestEqual(TEXT("control: and is not struck"), Farther.Lost(), 0.0f, 0.01f);

	TestTrue(TEXT("one is used toward a wall"), BeforeTheWall.UseAimedAt(ToTheWall, Elsewhere + Arrival));
	TestTrue(TEXT("its user arrives before it"),
			 FVector::Dist2D(BeforeTheWall.Actor->GetActorLocation(), Elsewhere + Arrival) < 5.0f);
	TestTrue(FString::Printf(TEXT("the creature beside them comes along (%.0f cm away)"),
							 Taken.From(Elsewhere + Arrival)),
			 Taken.From(Elsewhere + Arrival) < 2.6f * LastVoidMetre);
	TestTrue(FString::Printf(TEXT("and is put down on their side of the wall (%.0f cm before it)"),
							 WallAt.X - Taken.Actor->GetActorLocation().X),
			 Taken.Actor->GetActorLocation().X < WallAt.X);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidWhipSnatchTest,
	"Cataclysm.VoidWandWhipDagger.SnatchPullsTheEnemiesWithinThreeMetresOfThePointIntoItAndHoldsThemThereTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Snatch: a fighter aims it 10 m east. A creature 2.7 m north of the point and a boss 2.7 m south of it are struck and
 * splintered, end at the point, and are held there; 2.3 seconds later both are free. THE CONTROL: a creature 5 m beyond
 * the point is neither struck, moved nor held.
 */
bool FCataclysmVoidWhipSnatchTest::RunTest(const FString&)
{
	using namespace CataclysmVoidLastSkillsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point(10.0f * LastVoidMetre, 0.0f, 0.0f);
	const FVector ToTheNorth(0.0f, 2.7f * LastVoidMetre, 0.0f);
	const FVector OutsideAt = Point + FVector(5.0f * LastVoidMetre, 0.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature North(World, Point + ToTheNorth);
	FLastVoidCreature Boss(World, Point - ToTheNorth, ACataclysmEnemyCharacter::FirstBossRarityStep);
	FLastVoidCreature Outside(World, OutsideAt);
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
	if (!TestNotNull(TEXT("set-up: the row is granted"), Skill))
	{
		return false;
	}
	const auto Held = [](const FLastVoidCreature& Who) { return UCataclysmSkillEffects::IsPinned(Who.Actor); };

	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	TestTrue(TEXT("the creature and the boss are struck"), North.Lost() > 0.0f && Boss.Lost() > 0.0f);
	TestTrue(TEXT("and splintered"), North.Carries(LastVoidSplinter) && Boss.Carries(LastVoidSplinter));
	// THE FIRST OF THE TWO ENDS ON THE POINT AND THE OTHER TOUCHING IT, 148 cm from middle to middle. Each began 270 cm
	// from the point.
	const float Nearer = FMath::Min(North.From(Point), Boss.From(Point));
	const float Farther = FMath::Max(North.From(Point), Boss.From(Point));
	TestTrue(FString::Printf(TEXT("one of them is pulled onto the point (%.0f cm from it)"), Nearer), Nearer < 20.0f);
	TestTrue(FString::Printf(TEXT("and the other beside it (%.0f cm)"), Farther), Farther < 170.0f);
	TestTrue(TEXT("and both are held"), Held(North) && Held(Boss));
	TestEqual(TEXT("control: the enemy 5 m beyond is not struck"), Outside.Lost(), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor moved"), Outside.From(OutsideAt), 0.0f, 1.0f);
	TestFalse(TEXT("control: nor held"), Held(Outside));
	CataclysmTestWorld::RunClock(World, 1.7f);
	TestTrue(TEXT("1.7 seconds on both are still held"), Held(North) && Held(Boss));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("and 2.3 seconds on neither is"), Held(North) || Held(Boss));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
