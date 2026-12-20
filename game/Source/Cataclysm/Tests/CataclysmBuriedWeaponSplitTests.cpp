// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/OutputDevice.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A buried weapon splits into several hosts when its host dies. Ruled by the coordinating session 2026-12-10 for two
 * skill enchantments in docs/Skill_Enchantments.md: the Harrower's (DEM-AXE-S-1), "When the enemy holding your Harrower
 * dies, the axe splits and buries itself in the 2 nearest enemies, each split dealing 40% less damage", and Hungering
 * Soul's (DTH-WND-H-1), "When its host dies, your Hungering Soul splits and flies into the 2 nearest enemies, up to 4
 * souls at once". Hungering Soul's two tests are in CataclysmDeathSkillsTests.cpp, under this group's name, where its
 * row's helpers are.
 *
 * THE RULINGS THESE TESTS HOLD (S1-S6 in the plan): a split weapon splits again when its own host dies; the 40% less
 * compounds, so a split of a split deals 0.36 of the weapon thrown; a host already holding a stronger weapon of the same
 * skill keeps it; the limit on weapons at once counts the thrower's weapons of the skill; the stats are read at the
 * throw; and the split count is the largest of its rows, not their sum.
 *
 * THE RIG IS `Cataclysm.HarrowerLeaps.`'s, under this file's own names so the two can share a unity build: a possessed
 * player character with the game's own controller, holding a Demonic Axe, weapon damage 100 by hand, at the origin. THE
 * AXE IS BURIED BY HARROWER'S OWN `BuryInStruck`, as a landing throw buries it, and every death is
 * `UCataclysmSkillEffects::MarkDead`, where the axe tears free. Enemies of the monsters' side with no defences and 50,000
 * health unless a case says otherwise, 20 m north of the player, so none is near enough to be confused with it. A test
 * player's critical strike chance is nought and no defence is left on an enemy, so a blow's size is not rolled.
 *
 * THE ROWS ARE WRITTEN BY HAND onto the player's stat lines (`SetStatInputs`), wholesale, as an item's would be. EVERY
 * WORLD WRITES THEM, a world with no row an empty set, so the lines the blows are priced with are the same in a test and
 * its control.
 */
namespace CataclysmBuriedWeaponSplitTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** The health every enemy here starts with, unless a case says otherwise. */
	constexpr float SplitPool = 50000.0f;

	/** How near two blows' sizes must be to be called the same, in points of health. */
	constexpr float SplitAllowance = 0.5f;

	/** Where the enemies stand: 20 m north of the player. */
	const FVector North(0.0f, 20.0f * M, 0.0f);

	/** A world for one test, destroyed when the test ends. */
	struct FSplitWorld
	{
		FSplitWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FSplitWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** Every line `LogCataclysm` writes while this is alive. */
	struct FSplitLogLines : public FOutputDevice
	{
		FSplitLogLines()
		{
			if (GLog)
			{
				GLog->Flush();
				GLog->AddOutputDevice(this);
			}
		}
		virtual ~FSplitLogLines()
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}
		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			if (Category == FName(TEXT("LogCataclysm")))
			{
				Lines.Add(FString(Text));
			}
		}

		/** How many lines carry the buried weapon's prefix and contain `Needle`. */
		int32 Count(const TCHAR* Needle)
		{
			if (GLog)
			{
				GLog->Flush();
			}
			int32 Found = 0;
			for (const FString& Line : Lines)
			{
				Found += Line.Contains(UCataclysmBuriedWeapon::LogPrefix, ESearchCase::CaseSensitive)
					&& Line.Contains(Needle, ESearchCase::CaseSensitive) ? 1 : 0;
			}
			return Found;
		}

		TArray<FString> Lines;
	};

	/** A creature of the monsters' side, `Offset` from `North`, with `Health` and no defences. */
	ACataclysmEnemyCharacter* SplitEnemy(UWorld* World, const FVector& Offset, float Health = SplitPool)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(North + Offset, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(Health);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Health);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
		return Made;
	}

	/** Metres east (+X) and north (+Y) of `North`. */
	FVector At(float EastMetres, float NorthMetres)
	{
		return FVector(EastMetres * M, NorthMetres * M, 0.0f);
	}

	/** What a creature has lost since it was made at `Health`. */
	float SplitTaken(const AActor* Who, float Health = SplitPool)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		return Its ? Health - Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** The weapon buried in a creature, or null. */
	UCataclysmBuriedWeapon* SplitWeaponIn(const AActor* Who)
	{
		return Who ? Who->FindComponentByClass<UCataclysmBuriedWeapon>() : nullptr;
	}

	/** One row, flat, on `Stat`, reaching skills holding every tag in `Required`. */
	void AddSplitRow(TMap<FName, FCataclysmStatInputs>& Inputs, const TCHAR* Stat, float Value,
					 const FGameplayTagContainer& Required = FGameplayTagContainer())
	{
		FCataclysmStatModifier Flat;
		Flat.Bucket = ECataclysmStatBucket::Flat;
		Flat.Source = ECataclysmModifierSource::PassiveKeystone;
		Flat.Value = Value;
		Flat.RequiredTags = Required;
		FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
		Line.Base = 0.0f;
		Line.Modifiers.Add(Flat);
	}

	/** The Harrower's row as ruled: 2 hosts, each 40% less. Nought for either writes no row on it. */
	TMap<FName, FCataclysmStatInputs> SplitRows(float Hosts, float LessPercent, float MostAtOnce = 0.0f)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		if (Hosts > 0.0f)
		{
			AddSplitRow(Inputs, UCataclysmBuriedWeapon::SplitHostsStat, Hosts);
		}
		if (LessPercent > 0.0f)
		{
			AddSplitRow(Inputs, UCataclysmBuriedWeapon::SplitLessPercentStat, LessPercent);
		}
		if (MostAtOnce > 0.0f)
		{
			AddSplitRow(Inputs, UCataclysmBuriedWeapon::MostAtOnceStat, MostAtOnce);
		}
		return Inputs;
	}

	/** A possessed player character with the game's own controller, holding a Demonic Axe, at the origin. */
	struct FSplitRig
	{
		FSplitRig(UWorld* World, TMap<FName, FCataclysmStatInputs>&& Rows)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmWeaponSlotsComponent* Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Demonic"));
			Slots->EquipWeaponType(TEXT("Axe"));
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			// THE ROWS, AFTER THE WEAPON, so nothing the equipping does writes over them.
			System->SetStatInputs(MoveTemp(Rows));
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				UCataclysmProjectileSkill* Skill = Cast<UCataclysmProjectileSkill>(Spec.GetPrimaryInstance());
				if (Skill && Skill->Slot == ECataclysmAbilitySlot::Special)
				{
					Harrower = Skill;
				}
			}
		}

		/** Whether everything was made and the Special is Harrower with its leap. Reports why not. */
		bool IsUsable(FAutomationTestBase& Test) const
		{
			if (!Player || !Controller || !System || !Harrower)
			{
				Test.AddError(TEXT("set-up: a possessed player with the game's controller, holding a Demonic Axe whose "
								   "Special is a projectile. If the row is missing, DT_WeaponSkills may be older than "
								   "game/Data: run tools/generate_datatable_assets.py"));
				return false;
			}
			return Test.TestTrue(*FString::Printf(TEXT("set-up: the Special is Harrower, OnDeath=Leap, OnDeathRange=10 "
													   "(%s, %s, %.1f cm)"),
												  *Harrower->SkillName, *Harrower->Params.OnDeath,
												  Harrower->Params.OnDeathRangeCm),
				Harrower->SkillName == TEXT("Harrower")
					&& Harrower->Params.OnDeath.Equals(TEXT("Leap"), ESearchCase::IgnoreCase)
					&& FMath::IsNearlyEqual(Harrower->Params.OnDeathRangeCm, 10.0f * M, 0.5f));
		}

		/** Bury the axe in each of `Hosts` as a landing throw does. How many it was buried in. */
		int32 BuryIn(const TArray<ACataclysmEnemyCharacter*>& Hosts) const
		{
			TArray<AActor*> Struck;
			for (ACataclysmEnemyCharacter* One : Hosts)
			{
				Struck.Add(One);
			}
			return Harrower->BuryInStruck(Struck);
		}

		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmProjectileSkill* Harrower = nullptr;
	};

	/**
	 * THE BLOW OF ONE UNSPLIT LEAP, in a world of its own with no row: a host, and one enemy 4 m east of it, which the
	 * axe leaps into when the host dies. What every split's blow here is measured against. Below nought when the set-up
	 * failed, which the caller reports.
	 */
	float UnsplitLeapBlow(FAutomationTestBase& Test)
	{
		FSplitWorld Scope;
		if (!Scope.World)
		{
			return -1.0f;
		}
		FSplitRig Rig(Scope.World, SplitRows(0.0f, 0.0f));
		if (!Rig.IsUsable(Test))
		{
			return -1.0f;
		}
		ACataclysmEnemyCharacter* Host = SplitEnemy(Scope.World, At(0.0f, 0.0f));
		ACataclysmEnemyCharacter* Next = SplitEnemy(Scope.World, At(4.0f, 0.0f));
		if (!Host || !Next || Rig.BuryIn({Host}) != 1 || !UCataclysmSkillEffects::MarkDead(Host))
		{
			return -1.0f;
		}
		return SplitTaken(Next);
	}
}

#define CATACLYSM_BURIED_WEAPON_SPLIT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ==========================================================================
// 1. With the row, the axe splits into the two nearest; without it, it leaps into the one nearest
// ==========================================================================

CATACLYSM_BURIED_WEAPON_SPLIT_TEST(FCataclysmBuriedWeaponSplitTwoNearestTest,
	"Cataclysm.BuriedWeaponSplit.AHarrowerWithTheRowSplitsIntoTheTwoNearestAndWithoutItLeapsIntoOne")
{
	using namespace CataclysmBuriedWeaponSplitTest;

	// THE HOST; THE NEAREST 3 m east of it; THE SECOND NEAREST 4 m west; THE THIRD 6 m north. All within the axe's 10 m.
	for (const bool bWithTheRow : {true, false})
	{
		FSplitWorld Scope;
		if (!TestNotNull(TEXT("a world"), Scope.World))
		{
			return false;
		}
		FSplitLogLines Log;
		FSplitRig Rig(Scope.World, bWithTheRow ? SplitRows(2.0f, 40.0f) : SplitRows(0.0f, 0.0f));
		if (!Rig.IsUsable(*this))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Host = SplitEnemy(Scope.World, At(0.0f, 0.0f));
		ACataclysmEnemyCharacter* Nearest = SplitEnemy(Scope.World, At(3.0f, 0.0f));
		ACataclysmEnemyCharacter* Second = SplitEnemy(Scope.World, At(-4.0f, 0.0f));
		ACataclysmEnemyCharacter* Third = SplitEnemy(Scope.World, At(0.0f, 6.0f));
		if (!TestTrue(TEXT("set-up: four enemies"), Host && Nearest && Second && Third)
			|| !TestEqual(TEXT("set-up: the axe is buried in the host"), Rig.BuryIn({Host}), 1))
		{
			return false;
		}
		const TCHAR* Case = bWithTheRow ? TEXT("WITH THE ROW") : TEXT("CONTROL, NO ROW");
		const UCataclysmBuriedWeapon* InHost = SplitWeaponIn(Host);
		TestEqual(*FString::Printf(TEXT("%s: the throw carries the split count it read, %d"), Case,
								   InHost ? InHost->SplitHosts : -1),
			InHost ? InHost->SplitHosts : -1, bWithTheRow ? 2 : 1);

		TestTrue(TEXT("set-up: the host dies"), UCataclysmSkillEffects::MarkDead(Host));
		const UCataclysmBuriedWeapon* InNearest = SplitWeaponIn(Nearest);
		const UCataclysmBuriedWeapon* InSecond = SplitWeaponIn(Second);
		TestTrue(*FString::Printf(TEXT("%s: the nearest, 3 m away, was struck and holds the axe, one leap on (%.1f)"),
								  Case, SplitTaken(Nearest)),
			SplitTaken(Nearest) > 0.0f && InNearest && InNearest->Leaps == 1);
		if (bWithTheRow)
		{
			TestTrue(*FString::Printf(TEXT("WITH THE ROW: THE SECOND NEAREST, 4 m away, WAS STRUCK AND HOLDS AN AXE TOO, "
										   "one leap on (%.1f)"), SplitTaken(Second)),
				SplitTaken(Second) > 0.0f && InSecond && InSecond->Leaps == 1);
			TestEqual(TEXT("two lines say it tore free"), Log.Count(TEXT("tore free of")), 2);
		}
		else
		{
			TestEqual(TEXT("CONTROL, NO ROW: the second nearest is untouched"), SplitTaken(Second), 0.0f, 0.001f);
			TestNull(TEXT("and holds nothing"), InSecond);
			TestEqual(TEXT("one line says it tore free"), Log.Count(TEXT("tore free of")), 1);
		}
		TestEqual(*FString::Printf(TEXT("%s: the third, 6 m away, is untouched"), Case), SplitTaken(Third), 0.0f,
			0.001f);
		TestNull(*FString::Printf(TEXT("%s: and the host holds nothing"), Case), SplitWeaponIn(Host));
	}
	return true;
}

// ==========================================================================
// 2. Each split deals 40% less than the weapon it split from
// ==========================================================================

CATACLYSM_BURIED_WEAPON_SPLIT_TEST(FCataclysmBuriedWeaponSplitLessTest,
	"Cataclysm.BuriedWeaponSplit.EachSplitDealsFortyPercentLessThanAnUnsplitLeap")
{
	using namespace CataclysmBuriedWeaponSplitTest;

	const float Unsplit = UnsplitLeapBlow(*this);
	if (!TestTrue(*FString::Printf(TEXT("set-up: an unsplit leap's blow was measured, %.1f"), Unsplit), Unsplit > 1.0f))
	{
		return false;
	}

	// THE HOST, AND ONE ENEMY 4 m EAST AND ONE 4 m WEST OF IT, as the unsplit leap's one enemy stood.
	FSplitWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	FSplitRig Rig(Scope.World, SplitRows(2.0f, 40.0f));
	if (!Rig.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Host = SplitEnemy(Scope.World, At(0.0f, 0.0f));
	ACataclysmEnemyCharacter* East = SplitEnemy(Scope.World, At(4.0f, 0.0f));
	ACataclysmEnemyCharacter* West = SplitEnemy(Scope.World, At(-4.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: three enemies"), Host && East && West)
		|| !TestEqual(TEXT("set-up: the axe is buried in the host"), Rig.BuryIn({Host}), 1))
	{
		return false;
	}
	const float Thrown = SplitWeaponIn(Host)->DamagePercent;
	TestTrue(TEXT("set-up: the host dies"), UCataclysmSkillEffects::MarkDead(Host));

	for (const ACataclysmEnemyCharacter* One : {East, West})
	{
		TestEqual(*FString::Printf(TEXT("EACH SPLIT'S BLOW IS 0.6 OF THE UNSPLIT LEAP'S: %.1f against %.1f x 0.6"),
								   SplitTaken(One), Unsplit),
			SplitTaken(One), Unsplit * 0.6f, SplitAllowance);
		const UCataclysmBuriedWeapon* In = SplitWeaponIn(One);
		TestEqual(TEXT("and the axe it holds deals 0.6 of the thrown percent"), In ? In->DamagePercent : -1.0f,
			Thrown * 0.6f, 0.01f);
	}
	return true;
}

// ==========================================================================
// 3. A split weapon splits again when its own host dies, and the 40% compounds
// ==========================================================================

CATACLYSM_BURIED_WEAPON_SPLIT_TEST(FCataclysmBuriedWeaponSplitAgainTest,
	"Cataclysm.BuriedWeaponSplit.ASplitWeaponSplitsAgainWhenItsHostDiesAndTheLessCompounds")
{
	using namespace CataclysmBuriedWeaponSplitTest;

	const float Unsplit = UnsplitLeapBlow(*this);
	if (!TestTrue(*FString::Printf(TEXT("set-up: an unsplit leap's blow was measured, %.1f"), Unsplit), Unsplit > 1.0f))
	{
		return false;
	}

	// THE HOST. EAST, 4 m east of it, and WEST, 4 m west: its two nearest. BEYOND, 4 m east of East, and BESIDE, 4 m
	// north of East: East's two nearest once the host is dead (West is 8 m from East). From the host they are 8 m and
	// 5.7 m, behind East and West.
	FSplitWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	FSplitRig Rig(Scope.World, SplitRows(2.0f, 40.0f));
	if (!Rig.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Host = SplitEnemy(Scope.World, At(0.0f, 0.0f));
	ACataclysmEnemyCharacter* East = SplitEnemy(Scope.World, At(4.0f, 0.0f));
	ACataclysmEnemyCharacter* West = SplitEnemy(Scope.World, At(-4.0f, 0.0f));
	ACataclysmEnemyCharacter* Beyond = SplitEnemy(Scope.World, At(8.0f, 0.0f));
	ACataclysmEnemyCharacter* Beside = SplitEnemy(Scope.World, At(4.0f, 4.0f));
	if (!TestTrue(TEXT("set-up: five enemies"), Host && East && West && Beyond && Beside)
		|| !TestEqual(TEXT("set-up: the axe is buried in the host"), Rig.BuryIn({Host}), 1))
	{
		return false;
	}
	const float Thrown = SplitWeaponIn(Host)->DamagePercent;
	TestTrue(TEXT("set-up: the host dies"), UCataclysmSkillEffects::MarkDead(Host));
	TestTrue(TEXT("set-up: it split into East and West"), SplitWeaponIn(East) && SplitWeaponIn(West));
	TestEqual(TEXT("set-up: Beyond and Beside are untouched so far"), SplitTaken(Beyond) + SplitTaken(Beside), 0.0f,
		0.001f);
	const UCataclysmBuriedWeapon* InEast = SplitWeaponIn(East);
	TestEqual(TEXT("the split in East carries the split count on"), InEast ? InEast->SplitHosts : -1, 2);

	TestTrue(TEXT("set-up: East dies"), UCataclysmSkillEffects::MarkDead(East));
	for (const ACataclysmEnemyCharacter* One : {Beyond, Beside})
	{
		TestEqual(*FString::Printf(TEXT("THE SPLIT SPLIT AGAIN: A SPLIT OF A SPLIT'S BLOW IS 0.36 OF THE UNSPLIT LEAP'S: "
										 "%.1f against %.1f x 0.36"), SplitTaken(One), Unsplit),
			SplitTaken(One), Unsplit * 0.36f, SplitAllowance);
		const UCataclysmBuriedWeapon* In = SplitWeaponIn(One);
		TestTrue(TEXT("and holds an axe two leaps on, of 0.36 of the thrown percent"),
			In && In->Leaps == 2 && FMath::IsNearlyEqual(In->DamagePercent, Thrown * 0.36f, 0.01f));
	}
	TestEqual(TEXT("control: West, 8 m from East, was struck once only, by the first split"), SplitTaken(West),
		Unsplit * 0.6f, SplitAllowance);
	return true;
}

// ==========================================================================
// 4. A split whose blow kills goes on from that body, and no body is struck twice by one death
// ==========================================================================

CATACLYSM_BURIED_WEAPON_SPLIT_TEST(FCataclysmBuriedWeaponSplitKillGoesOnTest,
	"Cataclysm.BuriedWeaponSplit.ASplitWhoseBlowKillsGoesOnFromThatBodyAndStrikesNoBodyTwice")
{
	using namespace CataclysmBuriedWeaponSplitTest;

	const float Unsplit = UnsplitLeapBlow(*this);
	if (!TestTrue(*FString::Printf(TEXT("set-up: an unsplit leap's blow was measured, %.1f"), Unsplit), Unsplit > 1.0f))
	{
		return false;
	}

	// THE HOST. DOOMED, of 10 health, 4 m east of it, and OTHER 4 m west: its two nearest. From Doomed, once it is dead:
	// AHEAD 4 m east of it, OTHER 8 m west, and ASIDE 9 m north. So OTHER IS AMONG DOOMED'S TWO NEAREST, and is left out
	// only because this death has already struck it.
	FSplitWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	FSplitLogLines Log;
	FSplitRig Rig(Scope.World, SplitRows(2.0f, 40.0f));
	if (!Rig.IsUsable(*this))
	{
		return false;
	}
	constexpr float Brittle = 10.0f;
	ACataclysmEnemyCharacter* Host = SplitEnemy(Scope.World, At(0.0f, 0.0f));
	ACataclysmEnemyCharacter* Doomed = SplitEnemy(Scope.World, At(4.0f, 0.0f), Brittle);
	ACataclysmEnemyCharacter* Other = SplitEnemy(Scope.World, At(-4.0f, 0.0f));
	ACataclysmEnemyCharacter* Ahead = SplitEnemy(Scope.World, At(8.0f, 0.0f));
	ACataclysmEnemyCharacter* Aside = SplitEnemy(Scope.World, At(4.0f, 9.0f));
	if (!TestTrue(TEXT("set-up: five enemies"), Host && Doomed && Other && Ahead && Aside)
		|| !TestEqual(TEXT("set-up: the axe is buried in the host"), Rig.BuryIn({Host}), 1))
	{
		return false;
	}

	TestTrue(TEXT("set-up: the host dies"), UCataclysmSkillEffects::MarkDead(Host));
	TestTrue(TEXT("set-up: a split struck Doomed and its blow killed it"), UCataclysmSkillEffects::IsDead(Doomed));
	TestNull(TEXT("and Doomed holds nothing"), SplitWeaponIn(Doomed));
	TestEqual(TEXT("one line says the blow killed what it struck"), Log.Count(TEXT("the blow killed it")), 1);
	for (const ACataclysmEnemyCharacter* One : {Ahead, Aside})
	{
		TestEqual(*FString::Printf(TEXT("THE SPLIT WENT ON FROM THE BODY IT KILLED, SPLITTING AGAIN: %.1f against %.1f x "
										 "0.36"), SplitTaken(One), Unsplit),
			SplitTaken(One), Unsplit * 0.36f, SplitAllowance);
		const UCataclysmBuriedWeapon* In = SplitWeaponIn(One);
		TestTrue(TEXT("and holds an axe two leaps on"), In && In->Leaps == 2);
	}
	TestEqual(*FString::Printf(TEXT("NO BODY IS STRUCK TWICE BY ONE DEATH: Other took one split's blow, %.1f against "
									 "%.1f x 0.6"), SplitTaken(Other), Unsplit),
		SplitTaken(Other), Unsplit * 0.6f, SplitAllowance);
	return true;
}

// ==========================================================================
// 5. A host already holding a stronger axe keeps it; one holding a weaker axe takes the split
// ==========================================================================

CATACLYSM_BURIED_WEAPON_SPLIT_TEST(FCataclysmBuriedWeaponSplitStrongerTest,
	"Cataclysm.BuriedWeaponSplit.AHostHoldingAStrongerAxeKeepsItAndOneHoldingAWeakerTakesTheSplit")
{
	using namespace CataclysmBuriedWeaponSplitTest;

	// THE HOST, and STRONG 4 m west of it, both given the thrown axe. WEAK, 4 m east, given an axe of the same skill and
	// thrower dealing 1%, by hand.
	FSplitWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	FSplitLogLines Log;
	FSplitRig Rig(Scope.World, SplitRows(2.0f, 40.0f));
	if (!Rig.IsUsable(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Host = SplitEnemy(Scope.World, At(0.0f, 0.0f));
	ACataclysmEnemyCharacter* Strong = SplitEnemy(Scope.World, At(-4.0f, 0.0f));
	ACataclysmEnemyCharacter* Weak = SplitEnemy(Scope.World, At(4.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: three enemies"), Host && Strong && Weak)
		|| !TestEqual(TEXT("set-up: the axe is buried in the host and in Strong"), Rig.BuryIn({Host, Strong}), 2))
	{
		return false;
	}
	const UCataclysmBuriedWeapon* InHost = SplitWeaponIn(Host);
	const float Thrown = InHost->DamagePercent;
	if (!TestNotNull(TEXT("set-up: a 1% axe is buried in Weak"),
			UCataclysmBuriedWeapon::BuryIn(Weak, InHost->Caster.Get(), InHost->RangeCm, 1.0f, InHost->SkillTags,
										   InHost->bBurns, InHost->CastBy, InHost->SkillRow)))
	{
		return false;
	}

	TestTrue(TEXT("set-up: the host dies"), UCataclysmSkillEffects::MarkDead(Host));
	TestTrue(*FString::Printf(TEXT("set-up: both were struck (%.1f, %.1f)"), SplitTaken(Strong), SplitTaken(Weak)),
		SplitTaken(Strong) > 0.0f && SplitTaken(Weak) > 0.0f);
	const UCataclysmBuriedWeapon* InStrong = SplitWeaponIn(Strong);
	TestEqual(TEXT("STRONG KEPT ITS STRONGER AXE, the thrown percent, not the split's 0.6 of it"),
		InStrong ? InStrong->DamagePercent : -1.0f, Thrown, 0.01f);
	TestTrue(TEXT("still in its first host, no leap on"), InStrong && InStrong->Leaps == 0);
	const UCataclysmBuriedWeapon* InWeak = SplitWeaponIn(Weak);
	TestEqual(TEXT("CONTROL: WEAK TOOK THE SPLIT, 0.6 of the thrown percent, in place of its 1%"),
		InWeak ? InWeak->DamagePercent : -1.0f, Thrown * 0.6f, 0.01f);
	TestEqual(TEXT("one line says a host kept the stronger"), Log.Count(TEXT("keeps the stronger weapon")), 1);
	return true;
}

// ==========================================================================
// 6. The split count is the largest row, not the sum, and only a row reaching the skill counts
// ==========================================================================

CATACLYSM_BURIED_WEAPON_SPLIT_TEST(FCataclysmBuriedWeaponSplitLargestRowTest,
	"Cataclysm.BuriedWeaponSplit.TheSplitCountIsTheLargestRowReachingTheSkillAndNotTheirSum")
{
	using namespace CataclysmBuriedWeaponSplitTest;

	const FGameplayTag Axe = FGameplayTag::RequestGameplayTag(TEXT("Item.Weapon.Axe"), /*ErrorIfNotFound=*/false);
	const FGameplayTag Wand = FGameplayTag::RequestGameplayTag(TEXT("Item.Weapon.Wand"), /*ErrorIfNotFound=*/false);
	FSplitWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World)
		|| !TestTrue(TEXT("set-up: the vocabulary has the axe's and the wand's tags"), Axe.IsValid() && Wand.IsValid()))
	{
		return false;
	}
	FSplitRig Rig(Scope.World, SplitRows(0.0f, 0.0f));
	if (!Rig.IsUsable(*this)
		|| !TestTrue(TEXT("set-up: Harrower carries the axe's tag and not the wand's"),
			   Rig.Harrower->SkillTags.HasTag(Axe) && !Rig.Harrower->SkillTags.HasTag(Wand)))
	{
		return false;
	}
	TestEqual(TEXT("no row: one host"), Rig.Harrower->SplitHostsWithRows(), 1);

	TMap<FName, FCataclysmStatInputs> Two;
	AddSplitRow(Two, UCataclysmBuriedWeapon::SplitHostsStat, 2.0f);
	AddSplitRow(Two, UCataclysmBuriedWeapon::SplitHostsStat, 3.0f);
	Rig.System->SetStatInputs(MoveTemp(Two));
	TestEqual(TEXT("ROWS OF 2 AND 3: THE LARGEST, 3, not their sum, 5"), Rig.Harrower->SplitHostsWithRows(), 3);

	TMap<FName, FCataclysmStatInputs> Scoped;
	AddSplitRow(Scoped, UCataclysmBuriedWeapon::SplitHostsStat, 2.0f, FGameplayTagContainer(Axe));
	AddSplitRow(Scoped, UCataclysmBuriedWeapon::SplitHostsStat, 4.0f, FGameplayTagContainer(Wand));
	Rig.System->SetStatInputs(MoveTemp(Scoped));
	TestEqual(TEXT("A ROW REACHING ONLY WANDS DOES NOT COUNT for the axe: 2 from the axe's row, not 4"),
		Rig.Harrower->SplitHostsWithRows(), 2);
	return true;
}

#undef CATACLYSM_BURIED_WEAPON_SPLIT_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
