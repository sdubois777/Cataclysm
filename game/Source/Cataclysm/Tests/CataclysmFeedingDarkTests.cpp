// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Interface/CataclysmSkillBar.h"
#include "Misc/ScopeExit.h"
#include "Save/CataclysmSaveApply.h"
#include "Save/CataclysmSaveGather.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * FEEDING DARK, THE VOID'S AURA SINCE 2026-12-22, which the owner chose on 2026-12-21 in place of Undertow: "When an
 * enemy dies within it, you recover 2% of your maximum health and the remaining cooldowns of your skills become 0.5
 * seconds shorter. The same happens each time a Boss within it has lost 2% of its maximum health."
 *
 * EVERY TEST BUT THE ONE OF THE KEYS USES THE GAME'S OWN ROW, so the table has to be rebuilt from
 * `game/Data/WeaponSkills.csv` before they run. THE USER IS A CREATURE'S BODY ON THE PLAYERS' SIDE with 1,000 health of
 * which it holds 100, as `Cataclysm.HiveMind.` builds one, so what it recovers is seen. Nothing here runs the world's
 * clock: a pulse is called by hand, and a cooldown shortened by nothing else keeps all its seconds.
 */
namespace CataclysmFeedingDarkTest
{
	constexpr float FeedingMetre = 100.0f;
	constexpr float FeedingHealth = 1000.0f;
	constexpr float FeedingHealthHeld = 100.0f;
	constexpr float FeedingCooldown = 40.0f;

	using FeedingVital = UCataclysmVitalAttributeSet;

	/** A row of the game's own table, or an empty one. */
	FCataclysmWeaponSkill FeedingRowOf(const TCHAR* RowName)
	{
		FCataclysmWeaponSkill Row;
		UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(RowName), Row);
		return Row;
	}

	/** A body of `Team`'s at `Where` with no brain, of this rung and with this greatest health before its rarity's. */
	ACataclysmEnemyCharacter* FeedingBodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team,
											int32 RarityStep = 0)
	{
		FActorSpawnParameters Anywhere;
		Anywhere.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Anywhere);
		check(Made);
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(FeedingHealth);
		if (RarityStep > 0)
		{
			Made->SetRarityStep(RarityStep);
		}
		if (AController* Brain = Made->GetController())
		{
			Brain->UnPossess();
		}
		return Made;
	}

	/** An enemy at `Where`; a Boss when `bBoss`. */
	ACataclysmEnemyCharacter* FeedingEnemyAt(UWorld* World, const FVector& Where, bool bBoss = false)
	{
		return FeedingBodyAt(World, Where, ECataclysmTeam::Monsters, bBoss ? 4 : 0);
	}

	/** Leave `Who` at `Percent` of its greatest health. */
	void FeedingLeaveAt(const AActor* Who, float Percent)
	{
		UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		check(System);
		System->SetNumericAttributeBase(FeedingVital::GetHealthAttribute(),
			System->GetNumericAttribute(FeedingVital::GetMaxHealthAttribute()) * Percent / 100.0f);
	}

	/** The user of the aura: its body, a Heavy skill waiting out a long cooldown, and the aura. */
	struct FFeedingUser
	{
		FFeedingUser(UWorld* World, const FVector& Where)
		{
			Body = FeedingBodyAt(World, Where, ECataclysmTeam::Players);
			System = Cast<UCataclysmAbilitySystemComponent>(Body->GetAbilitySystemComponent());
			check(System);
			System->SetNumericAttributeBase(FeedingVital::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(FeedingVital::GetManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(FeedingVital::GetHealthAttribute(), FeedingHealthHeld);

			Heavy = Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy);
			Aura = Grant<UCataclysmAuraSkill>(ECataclysmAbilitySlot::Aura);
			if (Heavy)
			{
				Heavy->CooldownOverride = FeedingCooldown;
				Heavy->ApplyCooldown(Heavy->GetCurrentAbilitySpecHandle(), Heavy->GetCurrentActorInfo(),
									 FGameplayAbilityActivationInfo());
			}
			if (Aura)
			{
				UCataclysmWeaponSkills::StampOnto(*Aura, FeedingRowOf(TEXT("Void_All_Aura")));
			}
		}

		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Body);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			return Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		}

		bool SwitchOn() const
		{
			return Aura
				&& System->TryActivateAbility(Aura->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		void SwitchOff() const { System->CancelAbilityHandle(Aura->GetCurrentAbilitySpecHandle()); }

		/** What it has recovered since it was made. */
		float Recovered() const
		{
			return System->GetNumericAttribute(FeedingVital::GetHealthAttribute()) - FeedingHealthHeld;
		}

		/** How many seconds have been taken off the cooldown its Heavy skill waits out. */
		float SecondsTaken() const
		{
			const TArray<float> Left =
				System->GetActiveEffectsTimeRemaining(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
					FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Heavy))));
			return FeedingCooldown - (Left.Num() > 0 ? Left[0] : 0.0f);
		}

		/** Replace its stat line with one row on one stat. */
		void Holds(const TCHAR* Stat, ECataclysmStatBucket Bucket, float Value) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = Bucket;
			Row.Source = ECataclysmModifierSource::PassiveKeystone;
			Row.Value = Value;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Row};
			System->SetStatInputs(MoveTemp(Inputs));
		}

		ACataclysmEnemyCharacter* Body = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmStrikeSkill* Heavy = nullptr;
		UCataclysmAuraSkill* Aura = nullptr;
	};

	/** The user holds the row's aura, switched on, and a whole cooldown to shorten. */
	bool FeedingIsSetUp(FAutomationTestBase& Test, const FFeedingUser& User)
	{
		return Test.TestTrue(TEXT("set-up: the user has a skill waiting and the aura"), User.Heavy && User.Aura)
			&& Test.TestEqual(TEXT("set-up: the aura is Feeding Dark"), User.Aura->SkillName,
							  FString(TEXT("Feeding Dark")))
			&& Test.TestEqual(TEXT("set-up: the skill waits its whole cooldown"), User.SecondsTaken(), 0.0f, 0.001f)
			&& Test.TestTrue(TEXT("set-up: the aura switches on"), User.SwitchOn())
			&& Test.TestEqual(TEXT("set-up: which pays nothing by itself"), User.Aura->TimesFed, 0);
	}

	/** An imp of `Commander`'s at `Where` with no brain. */
	ACataclysmMinion* FeedingImpAt(AActor* Commander, const FVector& Where)
	{
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Commander, Where, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Imp"));
		if (Imp)
		{
			Imp->SetOwner(Commander);
			if (AController* Brain = Imp->GetController())
			{
				Brain->UnPossess();
			}
		}
		return Imp;
	}
}

#define CATACLYSM_FEEDING_DARK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

#define CATACLYSM_FEEDING_DARK_WORLD() \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("set-up: a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(false); }

/**
 * Every weapon carrying Void gives Feeding Dark in the Aura slot, with the figures the owner chose, and its pop-up on
 * the skill bar says the text they approved, word for word. CONTROL: a War Greatsword gives another aura.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkGivenTest,
	"Cataclysm.FeedingDark.EveryVoidWeaponGivesItAndItsPopUpSaysTheApprovedText")
{
	using namespace CataclysmFeedingDarkTest;
	const FString Approved = TEXT("Open a hunger in the ground 10 meters around you. When an enemy dies within it, you "
		"recover 2% of your maximum health and the remaining cooldowns of your skills become 0.5 seconds shorter. The "
		"same happens each time a Boss within it has lost 2% of its maximum health. Reserves part of your maximum mana "
		"while active.");

	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	const auto AuraOf = [Table](const TCHAR* Weapon, const TCHAR* DamageType)
	{
		FString Name;
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsFor(Table, Weapon, DamageType))
		{
			if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) == ECataclysmAbilitySlot::Aura)
			{
				Name = Skill.Name;
			}
		}
		return Name;
	};
	for (const TCHAR* Weapon : {TEXT("Greatsword"), TEXT("Staff"), TEXT("Warhammer"), TEXT("Fist"), TEXT("Spear"),
								TEXT("Wand"), TEXT("Whip"), TEXT("Dagger")})
	{
		TestEqual(FString::Printf(TEXT("a Void %s gives"), Weapon), AuraOf(Weapon, TEXT("Void")),
				  FString(TEXT("Feeding Dark")));
	}
	TestNotEqual(TEXT("CONTROL: a War Greatsword gives another"), AuraOf(TEXT("Greatsword"), TEXT("War")),
				 FString(TEXT("Feeding Dark")));

	const FCataclysmWeaponSkill Row = FeedingRowOf(TEXT("Void_All_Aura"));
	TestTrue(TEXT("its cell is read and it has a template"), Row.Params.bValid && UCataclysmWeaponSkills::IsBuilt(Row));
	TestEqual(TEXT("10 metres"), Row.Params.RadiusCm, 1000.0f, 0.01f);
	TestEqual(TEXT("2% of maximum health"), Row.Params.DeathHealthPercent, 2.0f, 0.001f);
	TestEqual(TEXT("half a second"), Row.Params.DeathCooldownSeconds, 0.5f, 0.001f);
	TestEqual(TEXT("for each 2% of a Boss"), Row.Params.BossHealthStepPercent, 2.0f, 0.001f);
	TestTrue(TEXT("and it moves nobody"), Row.Params.ForcedMovement.IsEmpty());

	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: the aura is granted"), User.Aura))
	{
		return false;
	}
	const TArray<FCataclysmSkillBarSlot> Bar = UCataclysmSkillBar::Read(User.Body);
	const FCataclysmSkillBarSlot* Box = Bar.FindByPredicate(
		[](const FCataclysmSkillBarSlot& One) { return One.Slot == ECataclysmAbilitySlot::Aura; });
	if (TestNotNull(TEXT("the skill bar shows a box for it"), Box))
	{
		const TArray<FString> Lines = UCataclysmSkillBar::PopupLinesFor(*Box);
		TestTrue(TEXT("whose pop-up names it"), Lines.Contains(FString(TEXT("Feeding Dark"))));
		// THE POP-UP BREAKS ITS LINES BETWEEN WORDS, so they are joined again.
		TestTrue(TEXT("and says the approved text"), FString::Join(Lines, TEXT(" ")).Contains(Approved));
	}
	return true;
}

/**
 * The three keys are read, a cell with none of them holds nought, and nought, less, and one or two without the rest are
 * each refused by their reason. The generator refuses the same cells: `tools/tests/test_void_skill_keys.py`.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkKeysTest,
	"Cataclysm.FeedingDark.ItsThreeKeysAreReadTogetherAndRefusedApart")
{
	FString Error;
	const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(
		TEXT("Radius=10; Interval=1; DeathHealthPercent=3; DeathCooldownSeconds=0.25; BossHealthStepPercent=4"),
		&Error);
	TestTrue(FString::Printf(TEXT("the cell is read (%s)"), *Error), Read.bValid && Error.IsEmpty());
	TestEqual(TEXT("its health"), Read.DeathHealthPercent, 3.0f, 0.001f);
	TestEqual(TEXT("its seconds"), Read.DeathCooldownSeconds, 0.25f, 0.001f);
	TestEqual(TEXT("its step"), Read.BossHealthStepPercent, 4.0f, 0.001f);
	const FCataclysmSkillShapeParams None = UCataclysmSkillShapes::ParseParams(TEXT("Radius=10; Interval=1"), &Error);
	TestEqual(TEXT("CONTROL: a cell with none holds nought"),
			  None.DeathHealthPercent + None.DeathCooldownSeconds + None.BossHealthStepPercent, 0.0f, 0.001f);

	const auto Refused = [this](const TCHAR* Keys, const TCHAR* Because)
	{
		FString Why;
		const FCataclysmSkillShapeParams Params =
			UCataclysmSkillShapes::ParseParams(FString(TEXT("Radius=10; Interval=1; ")) + Keys, &Why);
		TestFalse(FString::Printf(TEXT("'%s' is refused"), Keys), Params.bValid);
		TestTrue(FString::Printf(TEXT("because %s (%s)"), Because, *Why), Why.Contains(Because));
	};
	Refused(TEXT("DeathHealthPercent=0; DeathCooldownSeconds=0.5; BossHealthStepPercent=2"),
			TEXT("DeathHealthPercent=0 must be above nought"));
	Refused(TEXT("DeathHealthPercent=2; DeathCooldownSeconds=-1; BossHealthStepPercent=2"),
			TEXT("DeathCooldownSeconds=-1 must be above nought"));
	Refused(TEXT("DeathHealthPercent=2; DeathCooldownSeconds=0.5; BossHealthStepPercent=0"),
			TEXT("BossHealthStepPercent=0 must be above nought"));
	Refused(TEXT("DeathHealthPercent=2"), TEXT("are stated together"));
	Refused(TEXT("DeathHealthPercent=2; DeathCooldownSeconds=0.5"), TEXT("are stated together"));
	Refused(TEXT("BossHealthStepPercent=2"), TEXT("are stated together"));
	return true;
}

/**
 * Ten enemies die 5 metres away: 200 of 1,000 health and 5 seconds. CONTROLS, none of which pays: a death 15 metres
 * away, the death of the user's own imp beside it, an ordinary enemy inside that only loses health, and a death once
 * the aura is off.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkDeathsTest,
	"Cataclysm.FeedingDark.TenDeathsInsideGiveTwentyPercentOfHealthAndFiveSecondsAndOneOutsideNothing")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	ACataclysmMinion* Imp = FeedingImpAt(User.Body, FVector(2.0f * FeedingMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = FeedingEnemyAt(World, FVector(-15.0f * FeedingMetre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Hurt = FeedingEnemyAt(World, FVector(-3.0f * FeedingMetre, 0.0f, 0.0f));
	TArray<ACataclysmEnemyCharacter*> Dying;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const float Angle = Index * UE_TWO_PI / 10.0f;
		Dying.Add(FeedingEnemyAt(World, 5.0f * FeedingMetre * FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f)));
	}
	if (!TestNotNull(TEXT("set-up: an imp"), Imp) || !FeedingIsSetUp(*this, User))
	{
		return false;
	}

	TestTrue(TEXT("an enemy outside dies"), UCataclysmSkillEffects::MarkDead(Outside));
	TestTrue(TEXT("the user's own imp dies inside"), UCataclysmSkillEffects::MarkDead(Imp));
	FeedingLeaveAt(Hurt, 40.0f);
	User.Aura->Pulse();
	TestEqual(TEXT("CONTROLS: none of the three has paid"), User.Aura->TimesFed, 0);
	TestEqual(TEXT("no health"), User.Recovered(), 0.0f, 0.01f);
	TestEqual(TEXT("and no second"), User.SecondsTaken(), 0.0f, 0.001f);

	UCataclysmSkillEffects::MarkDead(Dying[0]);
	TestEqual(TEXT("one death gives 2% of 1,000 health"), User.Recovered(), 20.0f, 0.01f);
	TestEqual(TEXT("and takes half a second off the skill that waits"), User.SecondsTaken(), 0.5f, 0.001f);
	for (int32 Index = 1; Index < Dying.Num(); ++Index)
	{
		UCataclysmSkillEffects::MarkDead(Dying[Index]);
	}
	TestEqual(TEXT("TEN DEATHS GIVE 20% OF ITS HEALTH"), User.Recovered(), 200.0f, 0.1f);
	TestEqual(TEXT("AND FIVE SECONDS"), User.SecondsTaken(), 5.0f, 0.001f);

	User.SwitchOff();
	UCataclysmSkillEffects::MarkDead(Hurt);
	TestEqual(TEXT("CONTROL: a death inside once it is off gives no health"), User.Recovered(), 200.0f, 0.1f);
	TestEqual(TEXT("and no second"), User.SecondsTaken(), 5.0f, 0.001f);
	return true;
}

/**
 * A Boss 5 metres away pays once for each 2% of its health it loses inside. What it had lost before the aura was on
 * pays nothing, less than 2% is kept for the next pulse, health it regains and loses again pays nothing, and so does
 * switching the aura off and on.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkBossTest,
	"Cataclysm.FeedingDark.ABossPaysOnceForEachTwoPercentItLosesInsideAndNeverTwiceForTheSame")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	const ACataclysmEnemyCharacter* Boss =
		FeedingEnemyAt(World, FVector(5.0f * FeedingMetre, 0.0f, 0.0f), /*bBoss=*/true);
	FeedingLeaveAt(Boss, 90.0f);
	if (!TestTrue(TEXT("set-up: it is a Boss"), Boss->IsBoss()) || !FeedingIsSetUp(*this, User))
	{
		return false;
	}
	const auto PaidAt = [&User, Boss](float Percent)
	{
		FeedingLeaveAt(Boss, Percent);
		User.Aura->Pulse();
		return User.Aura->TimesFed;
	};
	TestEqual(TEXT("the 10% it had lost before the aura was on pays nothing"), PaidAt(90.0f), 0);
	TestEqual(TEXT("3% lost pays once"), PaidAt(87.0f), 1);
	TestEqual(TEXT("20 health"), User.Recovered(), 20.0f, 0.01f);
	TestEqual(TEXT("and half a second"), User.SecondsTaken(), 0.5f, 0.001f);
	TestEqual(TEXT("1% more makes the second 2%"), PaidAt(86.0f), 2);
	TestEqual(TEXT("healed to 96% it pays nothing"), PaidAt(96.0f), 2);
	TestEqual(TEXT("nor for losing the same 10% again"), PaidAt(86.0f), 2);
	TestEqual(TEXT("and 6% more at once pays three times"), PaidAt(80.0f), 5);
	TestEqual(TEXT("which is 100 health in all"), User.Recovered(), 100.0f, 0.1f);
	TestEqual(TEXT("and two and a half seconds"), User.SecondsTaken(), 2.5f, 0.001f);

	User.SwitchOff();
	FeedingLeaveAt(Boss, 100.0f);
	if (!TestTrue(TEXT("set-up: the aura is switched on again"), User.SwitchOn()))
	{
		return false;
	}
	TestEqual(TEXT("switched off and on, the health it had paid for pays nothing again"), PaidAt(80.0f), 0);
	TestEqual(TEXT("and 2% below that pays once"), PaidAt(78.0f), 1);
	return true;
}

/** What a Boss loses while it stands outside pays nothing, also after it has come back in. */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkBossOutsideTest,
	"Cataclysm.FeedingDark.WhatABossLosesOutsidePaysNothing")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	const FVector Within(5.0f * FeedingMetre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = FeedingEnemyAt(World, Within, /*bBoss=*/true);
	if (!FeedingIsSetUp(*this, User))
	{
		return false;
	}
	Boss->SetActorLocation(FVector(30.0f * FeedingMetre, 0.0f, 0.0f));
	User.Aura->Pulse();
	FeedingLeaveAt(Boss, 60.0f);
	User.Aura->Pulse();
	TestEqual(TEXT("40% lost outside pays nothing"), User.Aura->TimesFed, 0);
	Boss->SetActorLocation(Within);
	User.Aura->Pulse();
	TestEqual(TEXT("nor when it comes back in"), User.Aura->TimesFed, 0);
	FeedingLeaveAt(Boss, 58.0f);
	User.Aura->Pulse();
	TestEqual(TEXT("CONTROL: 2% lost inside after that pays once"), User.Aura->TimesFed, 1);
	return true;
}

/**
 * A Boss killed inside from 10% of its health pays for those 10%, five times, and once for its death. CONTROL: an
 * ordinary enemy killed from 10% pays once.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkBossDeathTest,
	"Cataclysm.FeedingDark.TheBlowThatKillsABossPaysForTheHealthItTookAndForTheDeath")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Boss = FeedingEnemyAt(World, FVector(5.0f * FeedingMetre, 0.0f, 0.0f), /*bBoss=*/true);
	ACataclysmEnemyCharacter* Ordinary = FeedingEnemyAt(World, FVector(-5.0f * FeedingMetre, 0.0f, 0.0f));
	FeedingLeaveAt(Boss, 10.0f);
	FeedingLeaveAt(Ordinary, 10.0f);
	if (!FeedingIsSetUp(*this, User))
	{
		return false;
	}
	UCataclysmSkillEffects::MarkDead(Ordinary);
	TestEqual(TEXT("CONTROL: an ordinary enemy pays once"), User.Aura->TimesFed, 1);
	UCataclysmSkillEffects::MarkDead(Boss);
	TestEqual(TEXT("the Boss pays five times for 10% and once for its death"), User.Aura->TimesFed, 7);
	TestEqual(TEXT("140 health in all"), User.Recovered(), 140.0f, 0.1f);
	TestEqual(TEXT("and three and a half seconds"), User.SecondsTaken(), 3.5f, 0.001f);
	return true;
}

/** Auras 50% more effective: one death gives 3% and 0.75 seconds. How much a Boss must lose stays 2%. */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkMoreEffectiveTest,
	"Cataclysm.FeedingDark.AMoreEffectiveAuraGivesMoreHealthAndMoreSecondsForTheSameDeath")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Dying = FeedingEnemyAt(World, FVector(5.0f * FeedingMetre, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Boss =
		FeedingEnemyAt(World, FVector(-5.0f * FeedingMetre, 0.0f, 0.0f), /*bBoss=*/true);
	if (!FeedingIsSetUp(*this, User))
	{
		return false;
	}
	User.Holds(UCataclysmAuraSkill::AuraEffectStat, ECataclysmStatBucket::More, 50.0f);
	const float Before = User.Recovered();
	UCataclysmSkillEffects::MarkDead(Dying);
	TestEqual(TEXT("3% of 1,000 health"), User.Recovered() - Before, 30.0f, 0.01f);
	TestEqual(TEXT("and three quarters of a second"), User.SecondsTaken(), 0.75f, 0.001f);
	FeedingLeaveAt(Boss, 98.5f);
	User.Aura->Pulse();
	TestEqual(TEXT("a Boss that lost 1.5% has paid nothing"), User.Aura->TimesFed, 1);
	FeedingLeaveAt(Boss, 98.0f);
	User.Aura->Pulse();
	TestEqual(TEXT("and one that lost 2% has paid once"), User.Aura->TimesFed, 2);
	return true;
}

/**
 * With Hive Mind the user's minions carry the ring too. An enemy that dies inside the user's ring and two imps' pays
 * once; one that dies 30 metres away inside a third imp's alone pays once; and a Boss inside the first three rings pays
 * once for 2%. CONTROL: without Hive Mind the death 30 metres away pays nothing.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkMinionsTest,
	"Cataclysm.FeedingDark.ADeathInsideAMinionsRingPaysAndOneInsideThreeRingsPaysOnce")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	for (const bool bHiveMind : {true, false})
	{
		const FVector Origin(0.0f, bHiveMind ? 0.0f : 200.0f * FeedingMetre, 0.0f);
		const FFeedingUser User(World, Origin);
		const FVector Near = Origin + FVector(4.0f * FeedingMetre, 0.0f, 0.0f);
		const FVector Far = Origin + FVector(30.0f * FeedingMetre, 0.0f, 0.0f);
		const FVector Aside(0.0f, 2.0f * FeedingMetre, 0.0f);
		ACataclysmEnemyCharacter* InThree = FeedingEnemyAt(World, Near);
		ACataclysmEnemyCharacter* InOne = FeedingEnemyAt(World, Far);
		const ACataclysmEnemyCharacter* Boss =
			FeedingEnemyAt(World, Near - FVector(2.0f * FeedingMetre, 0.0f, 0.0f), /*bBoss=*/true);
		const ACataclysmMinion* First = FeedingImpAt(User.Body, Near + Aside);
		const ACataclysmMinion* Second = FeedingImpAt(User.Body, Near - Aside);
		const ACataclysmMinion* Third = FeedingImpAt(User.Body, Far + Aside);
		if (!TestTrue(TEXT("set-up: three imps"), First && Second && Third))
		{
			return false;
		}
		if (bHiveMind)
		{
			User.Holds(UCataclysmAuraSkill::MinionsReplicateYourAurasStat, ECataclysmStatBucket::Flat, 1.0f);
		}
		if (!FeedingIsSetUp(*this, User))
		{
			return false;
		}
		UCataclysmSkillEffects::MarkDead(InOne);
		if (!bHiveMind)
		{
			TestEqual(TEXT("CONTROL: without Hive Mind a death 30 metres away pays nothing"), User.Aura->TimesFed, 0);
			continue;
		}
		TestEqual(TEXT("a death inside one imp's ring alone pays once"), User.Aura->TimesFed, 1);
		UCataclysmSkillEffects::MarkDead(InThree);
		TestEqual(TEXT("a death inside three rings pays once more, not three times"), User.Aura->TimesFed, 2);
		FeedingLeaveAt(Boss, 98.0f);
		User.Aura->Pulse();
		TestEqual(TEXT("three rings were laid"), User.Aura->ReplicatedRingsLastPulse, 3);
		TestEqual(TEXT("and a Boss inside three of the four rings pays once for 2%"), User.Aura->TimesFed, 3);
	}
	return true;
}

/** It reserves 25% of 1,000 maximum mana at skill level 1, as every aura does, and gives it back when it is off. */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkReservesTest,
	"Cataclysm.FeedingDark.ItReservesAQuarterOfMaximumManaAndGivesItBack")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	const FFeedingUser User(World, FVector::ZeroVector);
	TestEqual(TEXT("CONTROL: before it is on nothing is reserved"), User.System->ManaReserved(), 0.0f, 0.001f);
	if (!FeedingIsSetUp(*this, User))
	{
		return false;
	}
	TestEqual(TEXT("on, it reserves 250"), User.System->ManaReserved(), 250.0f, 0.01f);
	User.SwitchOff();
	TestEqual(TEXT("off, nothing"), User.System->ManaReserved(), 0.0f, 0.001f);
	return true;
}

/**
 * A Boss paid for 10% of its health, healed, was saved and was loaded: losing the same 10% again pays nothing and 2%
 * below it pays once. CONTROL: the same record without the share it had noted, as an older save holds it, pays five
 * times.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkSavedTest,
	"Cataclysm.FeedingDark.ABossThatWasSavedAndLoadedPaysNothingTwice")
{
	using namespace CataclysmFeedingDarkTest;
	CATACLYSM_FEEDING_DARK_WORLD();
	FCataclysmSavedCreature Saved;
	{
		const FFeedingUser User(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Boss =
			FeedingEnemyAt(World, FVector(5.0f * FeedingMetre, 0.0f, 0.0f), /*bBoss=*/true);
		if (!FeedingIsSetUp(*this, User))
		{
			return false;
		}
		FeedingLeaveAt(Boss, 90.0f);
		User.Aura->Pulse();
		TestEqual(TEXT("set-up: 10% lost pays five times"), User.Aura->TimesFed, 5);
		FeedingLeaveAt(Boss, 100.0f);
		Saved = FCataclysmSaveGather::CreatureFrom(*Boss);
		TestEqual(TEXT("the save holds the share it was paid down to"), Saved.LowestHealthNotedForFeedingDark,
				  90.0f, 0.01f);
		User.SwitchOff();
		Boss->Destroy();
		User.Body->Destroy();
	}
	for (const bool bOlderSave : {false, true})
	{
		FCataclysmSavedCreature Record = Saved;
		const FVector Origin(0.0f, bOlderSave ? 200.0f * FeedingMetre : 0.0f, 0.0f);
		Record.Location = Saved.Location + Origin;
		if (bOlderSave)
		{
			Record.LowestHealthNotedForFeedingDark = FCataclysmSavedCreature().LowestHealthNotedForFeedingDark;
		}
		const ACataclysmEnemyCharacter* Loaded = FCataclysmSaveApply::CreatureInto(*World, Record);
		const FFeedingUser User(World, Origin);
		if (!TestNotNull(TEXT("it comes back from its save"), Loaded)
			|| !TestTrue(TEXT("a Boss still"), Loaded->IsBoss()) || !FeedingIsSetUp(*this, User))
		{
			return false;
		}
		FeedingLeaveAt(Loaded, 90.0f);
		User.Aura->Pulse();
		if (bOlderSave)
		{
			TestEqual(TEXT("CONTROL: a save without the share pays for the 10% again"), User.Aura->TimesFed, 5);
			continue;
		}
		TestEqual(TEXT("loaded, the same 10% pays nothing"), User.Aura->TimesFed, 0);
		FeedingLeaveAt(Loaded, 88.0f);
		User.Aura->Pulse();
		TestEqual(TEXT("and 2% below it pays once"), User.Aura->TimesFed, 1);
	}
	return true;
}

/**
 * Ysolde the Starless keeps Undertow, from a row of her own: her kit is the six skills of a Void Greatsword with
 * Undertow in place of Feeding Dark. No list a player's skills come from holds it: a Void weapon's, and every Void
 * skill, which the random draws read.
 */
CATACLYSM_FEEDING_DARK_TEST(FCataclysmFeedingDarkYsoldeTest,
	"Cataclysm.FeedingDark.YsoldeKeepsUndertowAndNoPlayersListHoldsIt")
{
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	const auto Holds = [](const TArray<FCataclysmWeaponSkill>& Skills, const TCHAR* Name)
	{
		return Skills.ContainsByPredicate([Name](const FCataclysmWeaponSkill& Skill) { return Skill.Name == Name; });
	};
	const TCHAR* const Undertow = TEXT("Undertow");
	const TCHAR* const FeedingDark = TEXT("Feeding Dark");
	const TArray<FCataclysmWeaponSkill> Players =
		UCataclysmWeaponSkills::SkillsFor(Table, TEXT("Greatsword"), TEXT("Void"));
	const TArray<FCataclysmWeaponSkill> Hers = UCataclysmWeaponSkills::WithAStalkersOwn(Table, TEXT("Void"), Players);
	TestEqual(TEXT("she wears six skills"), Hers.Num(), 6);
	TestTrue(TEXT("Undertow is one"), Holds(Hers, Undertow));
	TestFalse(TEXT("Feeding Dark is not"), Holds(Hers, FeedingDark));
	const FCataclysmWeaponSkill* Aura =
		Hers.FindByPredicate([](const FCataclysmWeaponSkill& Skill) { return Skill.Name == TEXT("Undertow"); });
	if (Aura)
	{
		TestTrue(TEXT("in her Aura slot"),
				 UCataclysmWeaponSkills::DesignedSlotOf(*Aura) == ECataclysmAbilitySlot::Aura);
		TestTrue(TEXT("and it pulls"), Aura->Params.ForcedMovement.Equals(TEXT("Pull")));
	}

	TestFalse(TEXT("a player's Void Greatsword gives no Undertow"), Holds(Players, Undertow));
	const TArray<FCataclysmWeaponSkill> EveryVoid = UCataclysmWeaponSkills::SkillsOfDamageType(Table, TEXT("Void"));
	TestFalse(TEXT("nor is it among every Void skill"), Holds(EveryVoid, Undertow));
	TestTrue(TEXT("CONTROL: Feeding Dark is"), Holds(EveryVoid, FeedingDark));

	const TArray<FCataclysmWeaponSkill> War = UCataclysmWeaponSkills::SkillsFor(Table, TEXT("Greatsword"), TEXT("War"));
	const TArray<FCataclysmWeaponSkill> WarStalker = UCataclysmWeaponSkills::WithAStalkersOwn(Table, TEXT("War"), War);
	bool bSame = War.Num() == WarStalker.Num();
	for (int32 Index = 0; bSame && Index < War.Num(); ++Index)
	{
		bSame = War[Index].Name == WarStalker[Index].Name;
	}
	TestTrue(TEXT("CONTROL: a damage type with no row of a Stalker's own keeps its weapon's skills"),
			 bSame && War.Num() > 0);
	return true;
}

#undef CATACLYSM_FEEDING_DARK_WORLD
#undef CATACLYSM_FEEDING_DARK_TEST

#endif // WITH_AUTOMATION_TESTS
