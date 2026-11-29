// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Tests/CataclysmTestWorld.h"
#include "Engine/World.h"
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

#endif // WITH_AUTOMATION_TESTS
