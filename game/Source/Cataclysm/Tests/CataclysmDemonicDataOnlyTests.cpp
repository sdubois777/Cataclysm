// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmShapeParamRows.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Demonic's data-only batch of skill enchantments, approved by the coordinating session on 2026-12-14
 * (`tools/apply_demonic_data_only_enchantments_2026_12_14.py`): six lines built from rows the game already reads.
 *
 * EVERY ROW HERE IS THE REAL ROW, read from the generated tables by the walk that equips a helm carrying it, and every
 * skill is the real skill, read from the generated Weapon Skills table. So a row that names a stat the game does not
 * read, or a skill whose row stopped stating what the line relies on, fails here.
 *
 * TWO KINDS OF TEST.
 * - `Cataclysm.SkillEnchantmentRows.`: one for each line. Worn, the line changes its one skill as the row says, read
 *   through what a use reads (`UCataclysmShapeParamRows::ParamsFor` for a shape stat, the owner's increases for range,
 *   the stat line for the rest); a CONTROL, another Demonic skill of the same slot, is unchanged.
 * - `Cataclysm.DemonicDataOnly.`: a world for each shape stat no shipped row had used before this batch, which the
 *   coordinating session required because a `ParamsFor`-level test does not show the skill doing it in play:
 *   `shape_mode_leap`, `shape_forced_movement_pull`, `shape_count`, `shape_duration` and `shape_interval`. Each has a
 *   CONTROL: the same world with the row not worn.
 *
 * EACH WORLD IS TICKED WHOLE, sixty times a second, with `GFrameCounter` advanced first (`Wait`), so actors move and
 * timers run. `CataclysmTestWorld::RunClock` ticks timers only and would not move a pulled enemy. NO BLOW CRITS. No
 * creature made here has an AI controller.
 */
namespace CataclysmDemonicDataOnlyTest
{
	constexpr float Metre = 100.0f;
	constexpr float Health = 100000.0f;

	const TCHAR* const NailDownRow = TEXT("Positive_Nail_Down_becomes_a_vault_you_leap_onto_the_nea");
	const TCHAR* const AnathemaRow = TEXT("Positive_Anathema_hauls_every_enemy_it_damns_into_a_heap");
	const TCHAR* const InexorableRow = TEXT("Positive_Inexorable_charges_28_meters_instead_of_14_in_th");
	const TCHAR* const SummonImpRow = TEXT("Positive_Summon_Imp_tears_out_2_imps_at_once_each_lastin");
	const TCHAR* const ButchersBillRow = TEXT("Positive_Your_Butcher_s_Bill_throws_its_axes_twice_as_fas");
	const TCHAR* const CraterRow = TEXT("Positive_Crater_leaps_up_to_18_meters_and_lands_for_60_m");

	/** A drawback with no effect rows, so a helm carrying it with a benefit wears the benefit's rows alone. */
	const TCHAR* const NoDrawback = TEXT("Negative_Can_t_use_a_basic_attack");

	/** The real Demonic weapon skill named `Name`, from the generated table, or none. */
	TOptional<FCataclysmWeaponSkill> RealDemonicSkill(const TCHAR* Name)
	{
		for (const FCataclysmWeaponSkill& Skill :
			 UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("Demonic")))
		{
			if (Skill.Name == Name)
			{
				return Skill;
			}
		}
		return {};
	}

	/**
	 * The control: a real Demonic skill of `Shape` other than `Besides`, of `Slot` when one is, and of any slot when none
	 * is. Summon Imp is the only Demonic special that summons, and Butcher's Bill the only Demonic ultimate that throws,
	 * so theirs are another slot's: Subjugate, the Staff's ultimate, for Summon Imp. Each test names its control.
	 */
	TOptional<FCataclysmWeaponSkill> AnotherDemonicSkill(ECataclysmAbilitySlot Slot, ECataclysmSkillShape Shape,
														 const TCHAR* Besides)
	{
		TOptional<FCataclysmWeaponSkill> OtherSlot;
		for (const FCataclysmWeaponSkill& Skill :
			 UCataclysmWeaponSkills::SkillsOfDamageType(UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("Demonic")))
		{
			if (Skill.Name == Besides || Skill.Shape != Shape)
			{
				continue;
			}
			if (Skill.Slot == Slot)
			{
				return Skill;
			}
			if (!OtherSlot.IsSet())
			{
				OtherSlot = Skill;
			}
		}
		return OtherSlot;
	}

	/**
	 * Give `System` the stat lines a helm carrying the benefit `Row` gives, by the walk equipping it, and nothing else,
	 * each stat with no base. How many modifiers the walk gave.
	 */
	int32 Wear(UCataclysmAbilitySystemComponent* System, const TCHAR* Row)
	{
		FCataclysmItem Helm;
		Helm.Base = FName(TEXT("Head_Helm"));
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(Row);
		Rolled.Negative = FName(NoDrawback);
		Helm.Enchantments.Add(Rolled);
		Helm.EnchantmentCount = 1;
		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		TArray<FCataclysmPoolAction> Actions;
		const int32 Added = UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, {Helm}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
			UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(),
			&Actions);
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
		{
			FCataclysmStatInputs& Stat = Inputs.FindOrAdd(Each.Key);
			Stat.Base = 0.0f;
			Stat.Modifiers = Each.Value;
		}
		System->SetStatInputs(MoveTemp(Inputs));
		return Added;
	}

	/**
	 * A player character with its player state, 100 Fervour, 10000 mana and 100 attack damage, and no stat line, so
	 * nothing but a row worn here changes what its skills do. As the eighth and ninth batches' tests make theirs.
	 */
	struct FPlayer
	{
		FPlayer(UWorld* World, const FVector& Home)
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
			System->SetStatInputs({});
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		bool IsUsable() const { return Character && System; }

		FVector Where() const { return Character->GetActorLocation(); }

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** The real skill `Skill` granted to `Player` on its slot at level 100, as a template of class `T`, or null. */
	template <typename T>
	T* Grant(const FPlayer& Player, const FCataclysmWeaponSkill& Skill)
	{
		const FGameplayAbilitySpecHandle Handle =
			Player.System->GiveAbilityInSlot(T::StaticClass(), Skill.Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Skill.Name;
			Granted->Params = Skill.Params;
			Granted->SkillTags = Skill.Tags;
		}
		return Granted;
	}

	/** Use `Skill` as a key press does, paying and committing; whether the use was made. */
	bool Press(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = false;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Tick the whole world one sixtieth of a second, `GFrameCounter` first. */
	void TickOnce(UWorld* World)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, 1.0f / 60.0f);
	}

	/** Tick the whole world for `Seconds` at 60 a second. `GFrameCounter` first: the timer manager ticks once a frame. */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			TickOnce(World);
		}
	}

	/** A creature on the monsters' side at `At` with its AI controller taken away, so it stands while the clock runs. */
	ACataclysmEnemyCharacter* StillEnemyAt(UWorld* World, const FVector& At)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (!Made)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(Health);
		Made->DetachFromControllerPendingDestroy();
		return Made;
	}

	/** Whether `Creature` carries a running pin: the pin rides on a gameplay effect owning the pinned tag. */
	bool IsPinned(const AActor* Creature)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Creature);
		if (!System)
		{
			return false;
		}
		FGameplayTagContainer Wanted;
		Wanted.AddTag(UCataclysmSkillEffects::PinnedTag());
		return !System->GetActiveEffects(FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Wanted)).IsEmpty();
	}

	/** The imps `Summon` has raised that still stand. */
	TArray<ACataclysmMinion*> ImpsOf(const UCataclysmSummonSkill* Summon)
	{
		TArray<ACataclysmMinion*> Standing;
		for (ACataclysmMinion* Each : Summon->Minions)
		{
			if (IsValid(Each) && !Each->IsActorBeingDestroyed())
			{
				Standing.Add(Each);
			}
		}
		return Standing;
	}

	/**
	 * What a use of `Skill` reads as its parameters for a wearer of `Row`, and the same for a bare wearer, each in a
	 * world of its own player. False, with the reason recorded, when the set-up fails.
	 */
	bool ParamsWornAndBare(FAutomationTestBase& Test, const TCHAR* Row, const FCataclysmWeaponSkill& Skill,
						   FCataclysmSkillShapeParams& Worn, FCataclysmSkillShapeParams& Bare)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FPlayer Player(World, FVector::ZeroVector);
		if (!Test.TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
		{
			return false;
		}
		Bare = UCataclysmShapeParamRows::ParamsFor(Skill.Params, Skill.Shape, Skill.Tags, Player.System);
		if (!Test.TestTrue(TEXT("set-up: the row gives a modifier. If not, DT_EnchantmentEffects may be older than the "
								"CSV: run tools/generate_datatable_assets.py"),
						   Wear(Player.System, Row) > 0))
		{
			return false;
		}
		Worn = UCataclysmShapeParamRows::ParamsFor(Skill.Params, Skill.Shape, Skill.Tags, Player.System);
		return true;
	}

	/** The named skill and a control of its slot and shape, both real; false, with the reason recorded, when not. */
	bool SkillAndControl(FAutomationTestBase& Test, const TCHAR* Name, ECataclysmAbilitySlot Slot,
						 ECataclysmSkillShape Shape, FCataclysmWeaponSkill& Skill, FCataclysmWeaponSkill& Control)
	{
		const TOptional<FCataclysmWeaponSkill> Named = RealDemonicSkill(Name);
		const TOptional<FCataclysmWeaponSkill> Other = AnotherDemonicSkill(Slot, Shape, Name);
		if (!Test.TestTrue(FString::Printf(TEXT("set-up: %s and another Demonic skill of its shape are real skills"),
										   Name),
						   Named.IsSet() && Other.IsSet()))
		{
			return false;
		}
		Skill = Named.GetValue();
		Control = Other.GetValue();
		Test.AddInfo(FString::Printf(TEXT("the control is %s"), *Control.Name));
		return true;
	}

	/** For a wearer of `Row`: the increases on `Stat` the skill holding `Tags` reads, as a fraction. */
	float WornIncreases(FAutomationTestBase& Test, const TCHAR* Row, const TCHAR* Stat, const FGameplayTagContainer& Tags)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("set-up: a world"), World))
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FPlayer Player(World, FVector::ZeroVector);
		if (!Test.TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
		{
			return -1.0f;
		}
		Wear(Player.System, Row);
		return Player.System->IncreasesForStat(FName(Stat), Tags);
	}
}

// ---------------------------------------------------------------------------
// The rows, one test for each line
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNailDownLeapRowTest,
	"Cataclysm.SkillEnchantmentRows.NailDownLeapsAndStrikesUpToFourAndNoOtherDemonicMovementDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Nail Down becomes a vault: you leap onto the nearest enemy to your cursor within 12 meters, ... pinning it and up to 3 more enemies
 * within 1.5 meters of it for 3 seconds" (DEM-SPR-M-3), worn: a use of Nail Down reads Mode Leap and MaxTargets 4 where
 * its row states Charge and 1, and keeps its pin. Another Demonic movement skill reads its own mode and cap.
 */
bool FCataclysmNailDownLeapRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	FCataclysmWeaponSkill Skill;
	FCataclysmWeaponSkill Control;
	if (!SkillAndControl(*this, TEXT("Nail Down"), ECataclysmAbilitySlot::Movement, ECataclysmSkillShape::Movement,
						 Skill, Control))
	{
		return false;
	}
	TestTrue(TEXT("set-up: Nail Down's own row is a charge at one enemy"),
			 Skill.Params.MovementMode == ECataclysmMovementMode::Charge && Skill.Params.MaxTargets == 1);
	FCataclysmSkillShapeParams Worn;
	FCataclysmSkillShapeParams Bare;
	if (!ParamsWornAndBare(*this, NailDownRow, Skill, Worn, Bare))
	{
		return false;
	}
	TestTrue(TEXT("WORN, NAIL DOWN LEAPS"), Worn.MovementMode == ECataclysmMovementMode::Leap);
	TestEqual(TEXT("AND STRIKES UP TO 4: ITS 1 AND 3 MORE"), Worn.MaxTargets, 4);
	TestTrue(TEXT("and still pins"), UCataclysmShapeParamRows::ListHolds(Worn.ForcedMovement, TEXT("Pin")));
	TestTrue(TEXT("CONTROL: bare, it charges at 1"),
			 Bare.MovementMode == ECataclysmMovementMode::Charge && Bare.MaxTargets == 1);
	FCataclysmSkillShapeParams ControlWorn;
	FCataclysmSkillShapeParams ControlBare;
	if (ParamsWornAndBare(*this, NailDownRow, Control, ControlWorn, ControlBare))
	{
		TestTrue(FString::Printf(TEXT("CONTROL: %s keeps its own mode"), *Control.Name),
				 ControlWorn.MovementMode == Control.Params.MovementMode);
		TestEqual(FString::Printf(TEXT("CONTROL: %s keeps its own cap"), *Control.Name), ControlWorn.MaxTargets,
				  Control.Params.MaxTargets);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAnathemaPullRowTest,
	"Cataclysm.SkillEnchantmentRows.AnathemaPullsAndNoOtherDemonicUltimateDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Anathema hauls every enemy it damns into a heap at your feet, so the mad attack one another" (DEM-WND-U-3), worn: a
 * use of Anathema reads Pull among its forced movement, which its row does not state. Another Demonic ultimate strike
 * reads its own.
 */
bool FCataclysmAnathemaPullRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	FCataclysmWeaponSkill Skill;
	FCataclysmWeaponSkill Control;
	if (!SkillAndControl(*this, TEXT("Anathema"), ECataclysmAbilitySlot::Ultimate, ECataclysmSkillShape::Strike, Skill,
						 Control))
	{
		return false;
	}
	FCataclysmSkillShapeParams Worn;
	FCataclysmSkillShapeParams Bare;
	if (!ParamsWornAndBare(*this, AnathemaRow, Skill, Worn, Bare))
	{
		return false;
	}
	TestTrue(TEXT("WORN, ANATHEMA PULLS"), UCataclysmShapeParamRows::ListHolds(Worn.ForcedMovement, TEXT("Pull")));
	TestFalse(TEXT("CONTROL: bare, it does not"), UCataclysmShapeParamRows::ListHolds(Bare.ForcedMovement, TEXT("Pull")));
	FCataclysmSkillShapeParams ControlWorn;
	FCataclysmSkillShapeParams ControlBare;
	if (ParamsWornAndBare(*this, AnathemaRow, Control, ControlWorn, ControlBare))
	{
		TestEqual(FString::Printf(TEXT("CONTROL: %s keeps its own forced movement"), *Control.Name),
				  ControlWorn.ForcedMovement, Control.Params.ForcedMovement);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmInexorableRangeRowTest,
	"Cataclysm.SkillEnchantmentRows.InexorableReachesTwiceAsFarAndNoOtherDemonicMovementDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Inexorable charges 28 meters instead of 14 in the same 1.5 seconds, still gaining 3% more damage for every meter it
 * runs" (DEM-GS-M-3), worn: Inexorable's range carries 100% increased, which `ScaledRangeCm` multiplies its 14 metres
 * by; another Demonic movement skill carries none. Its row states 14 metres over 1.5 seconds.
 */
bool FCataclysmInexorableRangeRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	FCataclysmWeaponSkill Skill;
	FCataclysmWeaponSkill Control;
	if (!SkillAndControl(*this, TEXT("Inexorable"), ECataclysmAbilitySlot::Movement, ECataclysmSkillShape::Movement,
						 Skill, Control))
	{
		return false;
	}
	TestEqual(TEXT("set-up: Inexorable's row states 14 metres"), Skill.Params.RangeCm, 14.0f * Metre, 0.5f);
	TestEqual(TEXT("set-up: over 1.5 seconds"), Skill.Params.Duration, 1.5f, 0.001f);
	TestEqual(TEXT("WORN, ITS RANGE IS 100% INCREASED: 28 METRES"),
			  WornIncreases(*this, InexorableRow, UCataclysmSkillTemplate::SkillRangeStat, Skill.Tags), 1.0f, 0.001f);
	TestEqual(FString::Printf(TEXT("CONTROL: %s's is not"), *Control.Name),
			  WornIncreases(*this, InexorableRow, UCataclysmSkillTemplate::SkillRangeStat, Control.Tags), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSummonImpTwoRowTest,
	"Cataclysm.SkillEnchantmentRows.SummonImpRaisesTwoForTwelveSecondsAndNoOtherDemonicSpecialDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Summon Imp tears out 2 imps at once, each lasting 12 seconds" (DEM-STF-S-1), worn: a use of Summon Imp reads Count 2
 * and Duration 12 where its row states 1 and 20. Another Demonic summon special reads its own.
 */
bool FCataclysmSummonImpTwoRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	FCataclysmWeaponSkill Skill;
	FCataclysmWeaponSkill Control;
	if (!SkillAndControl(*this, TEXT("Summon Imp"), ECataclysmAbilitySlot::Special, ECataclysmSkillShape::Summon, Skill,
						 Control))
	{
		return false;
	}
	FCataclysmSkillShapeParams Worn;
	FCataclysmSkillShapeParams Bare;
	if (!ParamsWornAndBare(*this, SummonImpRow, Skill, Worn, Bare))
	{
		return false;
	}
	TestEqual(TEXT("set-up and CONTROL: bare, it raises 1"), Bare.Count, 1);
	TestEqual(TEXT("bare, for 20 seconds"), Bare.Duration, 20.0f, 0.001f);
	TestEqual(TEXT("WORN, IT RAISES 2"), Worn.Count, 2);
	TestEqual(TEXT("WORN, FOR 12 SECONDS: 40% LESS"), Worn.Duration, 12.0f, 0.001f);
	FCataclysmSkillShapeParams ControlWorn;
	FCataclysmSkillShapeParams ControlBare;
	if (ParamsWornAndBare(*this, SummonImpRow, Control, ControlWorn, ControlBare))
	{
		TestEqual(FString::Printf(TEXT("CONTROL: %s keeps its count"), *Control.Name), ControlWorn.Count,
				  ControlBare.Count);
		TestEqual(FString::Printf(TEXT("CONTROL: %s keeps its duration"), *Control.Name), ControlWorn.Duration,
				  ControlBare.Duration, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmButchersBillIntervalRowTest,
	"Cataclysm.SkillEnchantmentRows.ButchersBillThrowsAtHalfTheGapAndNoOtherDemonicProjectileUltimateDoes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Butcher's Bill throws its axes twice as fast, emptying its rack in half the time" (DEM-AXE-U-2), worn: a use of
 * Butcher's Bill reads half its row's Interval between throws and the same 30 axes. Another Demonic projectile ultimate
 * reads its own interval.
 */
bool FCataclysmButchersBillIntervalRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	FCataclysmWeaponSkill Skill;
	FCataclysmWeaponSkill Control;
	if (!SkillAndControl(*this, TEXT("Butcher's Bill"), ECataclysmAbilitySlot::Ultimate,
						 ECataclysmSkillShape::Projectile, Skill, Control))
	{
		return false;
	}
	FCataclysmSkillShapeParams Worn;
	FCataclysmSkillShapeParams Bare;
	if (!ParamsWornAndBare(*this, ButchersBillRow, Skill, Worn, Bare))
	{
		return false;
	}
	TestTrue(TEXT("set-up: its row throws a rack"), Bare.Count > 1 && Bare.Interval > 0.0f);
	TestEqual(TEXT("WORN, THE GAP BETWEEN THROWS IS HALVED"), Worn.Interval, Bare.Interval * 0.5f, 0.0001f);
	TestEqual(TEXT("and the rack holds as many axes"), Worn.Count, Bare.Count);
	FCataclysmSkillShapeParams ControlWorn;
	FCataclysmSkillShapeParams ControlBare;
	if (ParamsWornAndBare(*this, ButchersBillRow, Control, ControlWorn, ControlBare))
	{
		TestEqual(FString::Printf(TEXT("CONTROL: %s keeps its interval"), *Control.Name), ControlWorn.Interval,
				  ControlBare.Interval, 0.0001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCraterRowTest,
	"Cataclysm.SkillEnchantmentRows.CraterReachesTwiceAsFarDealsSixtyMoreAndCostsTenPerCentOfCurrentHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Crater leaps up to 18 meters and lands for 60% more damage, but costs 10% of your current health" (DEM-HAM-M-2),
 * worn: Crater's range carries 100% increased over its row's 9 metres, its attack damage 60% more, and it costs 10% of
 * current health. Another Demonic movement skill carries none of the three.
 */
bool FCataclysmCraterRowTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	FCataclysmWeaponSkill Skill;
	FCataclysmWeaponSkill Control;
	if (!SkillAndControl(*this, TEXT("Crater"), ECataclysmAbilitySlot::Movement, ECataclysmSkillShape::Movement, Skill,
						 Control))
	{
		return false;
	}
	TestEqual(TEXT("set-up: Crater's row states 9 metres"), Skill.Params.RangeCm, 9.0f * Metre, 0.5f);
	TestEqual(TEXT("WORN, ITS RANGE IS 100% INCREASED: 18 METRES"),
			  WornIncreases(*this, CraterRow, UCataclysmSkillTemplate::SkillRangeStat, Skill.Tags), 1.0f, 0.001f);
	TestEqual(FString::Printf(TEXT("CONTROL: %s's is not"), *Control.Name),
			  WornIncreases(*this, CraterRow, UCataclysmSkillTemplate::SkillRangeStat, Control.Tags), 0.0f, 0.001f);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
	{
		return false;
	}
	Wear(Player.System, CraterRow);
	TestEqual(TEXT("WORN, CRATER DEALS 60% MORE ATTACK DAMAGE"), Player.System->AttackDamageMoreForSkill(Skill.Tags),
			  1.6f, 0.001f);
	TestEqual(FString::Printf(TEXT("CONTROL: %s deals no more"), *Control.Name),
			  Player.System->AttackDamageMoreForSkill(Control.Tags), 1.0f, 0.001f);
	const FName Cost(TEXT("added_health_cost_of_current"));
	TestEqual(TEXT("WORN, CRATER COSTS 10% OF CURRENT HEALTH"), Player.System->StatForSkill(Cost, Skill.Tags, 0.0f),
			  10.0f, 0.001f);
	TestEqual(FString::Printf(TEXT("CONTROL: %s costs none"), *Control.Name),
			  Player.System->StatForSkill(Cost, Control.Tags, 0.0f), 0.0f, 0.001f);
	// AND THE SPELL HALF OF THE PAIR: one "more" line of 60 on `spell_damage`, scoped so Crater's tags hold it and the
	// control's do not. Read as the line, because no reader of a spell's "more" takes a skill's tags alone.
	const FCataclysmStatInputs* Spell = Player.System->GetStatInputs(FName(TEXT("spell_damage")));
	if (TestTrue(TEXT("WORN, ONE SPELL DAMAGE LINE"), Spell && Spell->Modifiers.Num() == 1))
	{
		const FCataclysmStatModifier& Line = Spell->Modifiers[0];
		TestTrue(TEXT("60 MORE"), Line.Bucket == ECataclysmStatBucket::More && FMath::IsNearlyEqual(Line.Value, 60.0f));
		TestTrue(TEXT("held by Crater's tags"), Skill.Tags.HasAll(Line.RequiredTags));
		TestFalse(FString::Printf(TEXT("CONTROL: not by %s's"), *Control.Name), Control.Tags.HasAll(Line.RequiredTags));
	}
	return true;
}

// ---------------------------------------------------------------------------
// The worlds, one for each shape stat no shipped row had used
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNailDownLeapWorldTest,
	"Cataclysm.DemonicDataOnly.NailDownWornLeapsOntoTheNearestEnemyAndPinsFourOfFive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `shape_mode_leap` IN PLAY. Five enemies stand within 1.5 m of a point 6 m east of the player: one on the point, the
 * nearest to the player, and four 1.05 m from it on the far side, at 90, 30, -30 and -90 degrees, every body at least a
 * metre from every other. Worn, Nail Down pressed leaps: the player ends within 1.5 m of the point, where the nearest
 * enemy stood, and exactly 4 of the 5 are pinned, its cap of 1 and 3 more. Measured from the point and not from the
 * enemy, because Nail Down's own Drag hauls what it strikes toward the player. THE CONTROL, the same world unworn: the
 * charge pins exactly 1.
 */
bool FCataclysmNailDownLeapWorldTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	const TOptional<FCataclysmWeaponSkill> NailDown = RealDemonicSkill(TEXT("Nail Down"));
	if (!TestTrue(TEXT("set-up: Nail Down is a real skill"), NailDown.IsSet()))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// How many of the five are pinned, and how far the player ends from the one on the point, or -1s.
	const auto Leap = [this, &NailDown](bool bWorn, int32& Pinned, float& MetresFromNearest) -> bool
	{
		Pinned = -1;
		MetresFromNearest = -1.0f;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FPlayer Player(World, FVector::ZeroVector);
		if (!TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
		{
			return false;
		}
		const FVector Point(6.0f * Metre, 0.0f, 0.0f);
		TArray<ACataclysmEnemyCharacter*> Five = {StillEnemyAt(World, Point)};
		for (const float Degrees : {90.0f, 30.0f, -30.0f, -90.0f})
		{
			const float Radians = FMath::DegreesToRadians(Degrees);
			Five.Add(StillEnemyAt(World, Point + FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0f) * 1.05f * Metre));
		}
		if (!TestFalse(TEXT("set-up: five enemies stand"), Five.Contains(nullptr)))
		{
			return false;
		}
		if (bWorn && !TestTrue(TEXT("set-up: the row is worn"), Wear(Player.System, NailDownRow) > 0))
		{
			return false;
		}
		UCataclysmMovementSkill* Skill = Grant<UCataclysmMovementSkill>(Player, NailDown.GetValue());
		if (!TestNotNull(TEXT("set-up: Nail Down is granted"), Skill)
			|| !TestTrue(TEXT("set-up: Nail Down was pressed"), Press(Player.System, Skill)))
		{
			return false;
		}
		TestTrue(bWorn ? TEXT("worn, the use leaps") : TEXT("unworn, the use charges"),
				 Skill->Params.MovementMode
					 == (bWorn ? ECataclysmMovementMode::Leap : ECataclysmMovementMode::Charge));
		Wait(World, 1.0f);
		Pinned = 0;
		for (const ACataclysmEnemyCharacter* Each : Five)
		{
			Pinned += IsPinned(Each) ? 1 : 0;
		}
		MetresFromNearest = FVector::Dist2D(Player.Where(), Point) / Metre;
		return true;
	};

	int32 WornPinned = -1;
	float WornMetres = -1.0f;
	int32 BarePinned = -1;
	float BareMetres = -1.0f;
	if (!Leap(/*bWorn=*/true, WornPinned, WornMetres) || !Leap(/*bWorn=*/false, BarePinned, BareMetres))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("WORN, THE PLAYER ENDS WHERE THE NEAREST ENEMY STOOD (%.2f m from it)"), WornMetres),
			 WornMetres >= 0.0f && WornMetres <= 1.5f);
	TestEqual(TEXT("WORN, 4 OF THE 5 ARE PINNED, NOT 5"), WornPinned, 4);
	TestEqual(TEXT("CONTROL: unworn, the charge pins 1"), BarePinned, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAnathemaPullWorldTest,
	"Cataclysm.DemonicDataOnly.AnathemaWornHaulsAnEnemyEightMetresAwayToYourFeet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `shape_forced_movement_pull` IN PLAY. An enemy stands 8 m east of the player, inside Anathema's 12. Worn, Anathema
 * pressed and two seconds run: the enemy is within 2 m of the player. THE CONTROL, the same world unworn: the enemy is
 * still more than 7 m away.
 */
bool FCataclysmAnathemaPullWorldTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	const TOptional<FCataclysmWeaponSkill> Anathema = RealDemonicSkill(TEXT("Anathema"));
	if (!TestTrue(TEXT("set-up: Anathema is a real skill"), Anathema.IsSet()))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// How far the enemy ends from the player, in metres, or -1.
	const auto MetresApart = [this, &Anathema](bool bWorn) -> float
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FPlayer Player(World, FVector::ZeroVector);
		ACataclysmEnemyCharacter* Enemy = Player.IsUsable() ? StillEnemyAt(World, FVector(8.0f * Metre, 0.0f, 0.0f))
															: nullptr;
		if (!TestTrue(TEXT("set-up: the player and the enemy"), Enemy != nullptr))
		{
			return -1.0f;
		}
		if (bWorn && !TestTrue(TEXT("set-up: the row is worn"), Wear(Player.System, AnathemaRow) > 0))
		{
			return -1.0f;
		}
		UCataclysmStrikeSkill* Skill = Grant<UCataclysmStrikeSkill>(Player, Anathema.GetValue());
		if (!TestNotNull(TEXT("set-up: Anathema is granted"), Skill)
			|| !TestTrue(TEXT("set-up: Anathema was pressed"), Press(Player.System, Skill)))
		{
			return -1.0f;
		}
		Wait(World, 2.0f);
		return FVector::Dist2D(Player.Where(), Enemy->GetActorLocation()) / Metre;
	};

	const float Worn = MetresApart(/*bWorn=*/true);
	const float Bare = MetresApart(/*bWorn=*/false);
	TestTrue(FString::Printf(TEXT("WORN, THE ENEMY IS AT THE PLAYER'S FEET (%.2f m away)"), Worn),
			 Worn >= 0.0f && Worn <= 2.0f);
	TestTrue(FString::Printf(TEXT("CONTROL: unworn, it is where it stood (%.2f m away)"), Bare), Bare > 7.0f);
	return true;
}

namespace CataclysmDemonicDataOnlyTest
{
	/**
	 * Summon Imp pressed in a world of its own, worn with its row or not, then `Seconds` run: how many imps it has
	 * standing, or -1. A second figure is read `MoreSeconds` later when that is above nought, into `Later`.
	 */
	int32 ImpsStanding(FAutomationTestBase& Test, bool bWorn, float Seconds, float MoreSeconds, int32& Later)
	{
		Later = -1;
		const TOptional<FCataclysmWeaponSkill> SummonImp = RealDemonicSkill(TEXT("Summon Imp"));
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestTrue(TEXT("set-up: Summon Imp is a real skill, and a world"), SummonImp.IsSet() && World))
		{
			return -1;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FPlayer Player(World, FVector::ZeroVector);
		if (!Test.TestTrue(TEXT("set-up: the player is usable"), Player.IsUsable()))
		{
			return -1;
		}
		if (bWorn && !Test.TestTrue(TEXT("set-up: the row is worn"), Wear(Player.System, SummonImpRow) > 0))
		{
			return -1;
		}
		UCataclysmSummonSkill* Skill = Grant<UCataclysmSummonSkill>(Player, SummonImp.GetValue());
		if (!Test.TestNotNull(TEXT("set-up: Summon Imp is granted"), Skill)
			|| !Test.TestTrue(TEXT("set-up: Summon Imp was pressed"), Press(Player.System, Skill)))
		{
			return -1;
		}
		Wait(World, Seconds);
		const int32 Standing = ImpsOf(Skill).Num();
		if (MoreSeconds > 0.0f)
		{
			Wait(World, MoreSeconds);
			Later = ImpsOf(Skill).Num();
		}
		return Standing;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSummonImpCountWorldTest,
	"Cataclysm.DemonicDataOnly.SummonImpWornRaisesTwoImps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `shape_count` IN PLAY. Worn, Summon Imp pressed once and half a second run: 2 imps stand. THE CONTROL, unworn: 1.
 */
bool FCataclysmSummonImpCountWorldTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	int32 Unused = -1;
	TestEqual(TEXT("WORN, 2 IMPS STAND"), ImpsStanding(*this, /*bWorn=*/true, 0.5f, 0.0f, Unused), 2);
	TestEqual(TEXT("CONTROL: unworn, 1"), ImpsStanding(*this, /*bWorn=*/false, 0.5f, 0.0f, Unused), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSummonImpDurationWorldTest,
	"Cataclysm.DemonicDataOnly.SummonImpWornImpsStandAtElevenAndAHalfSecondsAndAreGoneByTwelveAndAHalf",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `shape_duration` IN PLAY. Worn, Summon Imp pressed once: at 11.5 s both imps stand, and by 12.5 s neither does. THE
 * CONTROL, unworn: its one imp still stands at 12.5 s, inside its row's 20 seconds. ALL COUNTED FROM WHEN THEY HAVE RISEN,
 * for their time begins then (`ACataclysmMinion::SecondsToRise`).
 */
bool FCataclysmSummonImpDurationWorldTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	const float Rises = ACataclysmMinion::SecondsToRise(TEXT("Imp"));
	int32 WornLater = -1;
	const int32 WornEarly = ImpsStanding(*this, /*bWorn=*/true, Rises + 11.5f, 1.0f, WornLater);
	TestEqual(TEXT("WORN, AT 11.5 S BOTH IMPS STAND"), WornEarly, 2);
	TestEqual(TEXT("WORN, BY 12.5 S NEITHER DOES"), WornLater, 0);
	int32 Unused = -1;
	TestEqual(TEXT("CONTROL: unworn, its imp stands at 12.5 s"),
			  ImpsStanding(*this, /*bWorn=*/false, Rises + 12.5f, 0.0f, Unused), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmButchersBillIntervalWorldTest,
	"Cataclysm.DemonicDataOnly.ButchersBillWornThrowsAtHalfTheGap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `shape_interval` IN PLAY. Butcher's Bill pressed with an enemy 4 m east, the world run a sixtieth of a second at a
 * time, and the moment of each throw taken from its count of throws. Worn, the mean gap between its second and sixth
 * throws is half the unworn gap, THE CONTROL, to a frame; and each is the gap the skill says it waits
 * (`SecondsBetweenThrows`), to a frame.
 */
bool FCataclysmButchersBillIntervalWorldTest::RunTest(const FString&)
{
	using namespace CataclysmDemonicDataOnlyTest;
	const TOptional<FCataclysmWeaponSkill> Bill = RealDemonicSkill(TEXT("Butcher's Bill"));
	if (!TestTrue(TEXT("set-up: Butcher's Bill is a real skill"), Bill.IsSet()))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	constexpr float Frame = 1.0f / 60.0f;

	// The mean seconds between throws 2 and 6, and the gap the skill says it waits, or -1s.
	const auto Gaps = [this, &Bill](bool bWorn, float& Measured, float& Stated) -> bool
	{
		Measured = -1.0f;
		Stated = -1.0f;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FPlayer Player(World, FVector::ZeroVector);
		if (!TestTrue(TEXT("set-up: the player and the enemy"),
					  Player.IsUsable() && StillEnemyAt(World, FVector(4.0f * Metre, 0.0f, 0.0f)) != nullptr))
		{
			return false;
		}
		if (bWorn && !TestTrue(TEXT("set-up: the row is worn"), Wear(Player.System, ButchersBillRow) > 0))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Grant<UCataclysmProjectileSkill>(Player, Bill.GetValue());
		if (!TestNotNull(TEXT("set-up: Butcher's Bill is granted"), Skill)
			|| !TestTrue(TEXT("set-up: Butcher's Bill was pressed"), Press(Player.System, Skill)))
		{
			return false;
		}
		Stated = Skill->SecondsBetweenThrows();
		TArray<float> ThrownAt;
		int32 Seen = Skill->ThrowsMade;
		for (int32 Step = 1; Step <= 3 * 60 && ThrownAt.Num() < 6; ++Step)
		{
			TickOnce(World);
			if (Skill->ThrowsMade > Seen)
			{
				Seen = Skill->ThrowsMade;
				ThrownAt.Add(static_cast<float>(Step) * Frame);
			}
		}
		if (!TestTrue(FString::Printf(TEXT("set-up: six throws were seen (%d)"), ThrownAt.Num()), ThrownAt.Num() >= 6))
		{
			return false;
		}
		Measured = (ThrownAt[5] - ThrownAt[1]) / 4.0f;
		return true;
	};

	float WornGap = -1.0f;
	float WornStated = -1.0f;
	float BareGap = -1.0f;
	float BareStated = -1.0f;
	if (!Gaps(/*bWorn=*/true, WornGap, WornStated) || !Gaps(/*bWorn=*/false, BareGap, BareStated))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("worn: %.4f s between throws, %.4f stated; unworn: %.4f, %.4f stated"), WornGap,
							WornStated, BareGap, BareStated));
	TestEqual(TEXT("WORN, THE THROWS COME AT HALF THE UNWORN GAP"), WornGap, BareGap * 0.5f, Frame);
	TestEqual(TEXT("worn, at the gap the skill says it waits"), WornGap, WornStated, Frame);
	TestEqual(TEXT("CONTROL: unworn, at its own"), BareGap, BareStated, Frame);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
