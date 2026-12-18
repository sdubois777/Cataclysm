// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The data-only drawbacks approved on 2026-12-18 (`tools/apply_data_only_drawbacks_2026_12_18.py`): eight drawback rows
 * built from stats, conditions, scales and actions the game already reads. One test for each.
 *
 * EVERY DRAWBACK HERE IS THE REAL ROW, read from the generated tables by the walk equipping gear reads
 * (`UCataclysmItemModifiers::AccumulateEnchantmentsInto`), paired with a benefit that has no effect rows (Your HP
 * regeneration continues at 50% effectiveness during combat), so the piece wears the drawback's rows alone. No test
 * builds a modifier or an action for the row it tests. A row the game does not read, or one whose generated table was
 * not regenerated from `game/Data`, fails its set-up check, which says so.
 *
 * WHAT THE WEAR IS. The worn rows' stat lines are written with `SetStatInputs` and their actions with `SetPoolActions`,
 * as `UCataclysmEquipmentComponent::RefreshAttributesAs` writes them, without that refresh's class stats, so nothing but
 * the row differs between a test and its control. A recorded stat line replaces the attribute it stands for, so each
 * line is given the base the attribute holds (`LineBaseFor`).
 *
 * EVERY TEST HAS A CONTROL: the same scene with the drawback not worn, or the same character before the row's trigger.
 * No blow crits unless a test pins the roll; none is evaded. No world is ticked: time is moved by `TimeSeconds`.
 */
namespace CataclysmDataOnlyDrawbackTest
{
	constexpr float Metre = 100.0f;

	/** The benefit each piece carries: a real row with no effect rows, so the piece wears its drawback's alone. */
	const TCHAR* const NoEffectBenefit = TEXT("Positive_Your_HP_regeneration_continues_at_50_effectiven");

	const TCHAR* const SilencedRow = TEXT("Negative_When_your_health_falls_below_50_you_are_silenc");
	const TCHAR* const NeverCritRow = TEXT("Negative_You_never_deal_critical_strikes");
	const TCHAR* const SlowedBySkillsRow = TEXT("Negative_Each_skill_you_use_reduces_your_attack_speed_by");
	const TCHAR* const ManaDrainRow = TEXT("Negative_Hits_you_take_drain_10_20_of_your_current_mana");
	const TCHAR* const HealthCostRow = TEXT("Negative_Your_skills_cost_health_instead_of_mana");
	const TCHAR* const SmallerAreaRow = TEXT("Negative_Your_area_skills_cover_30_50_less_area");
	const TCHAR* const RangeFalloffRow = TEXT("Negative_Your_ranged_skills_deal_3_5_less_damage_for_ea");
	const TCHAR* const ExposedRow = TEXT("Negative_For_4_seconds_after_you_take_a_hit_you_take_20");

	/** Item bases each drawback's own slot list names: a ring for seven of them, a chest for the eighth. */
	const TCHAR* const RingBase = TEXT("Ring_Band");
	const TCHAR* const ChestBase = TEXT("Chest_Hauberk");

	/** What a piece wore: its stat modifiers and its actions. */
	struct FDrawbackWorn
	{
		int32 Modifiers = 0;
		int32 Actions = 0;
	};

	/**
	 * The base a recorded line needs so that the line alone changes nothing: the attribute's own default for a stat
	 * whose reader falls back to its attribute, and nothing for a flag or a figure read as a modifier on a caller's own.
	 */
	float LineBaseFor(FName Stat)
	{
		static const TCHAR* const AtAHundred[] = {
			TEXT("area_of_effect"), TEXT("damage_taken"), TEXT("attack_damage"), TEXT("spell_damage")};
		for (const TCHAR* Each : AtAHundred)
		{
			if (Stat == FName(Each))
			{
				return 100.0f;
			}
		}
		return 0.0f;
	}

	/**
	 * Wear one piece of `ItemBase` carrying the no-effect benefit and the drawback `Drawback` rolled at `Roll` (0 is the
	 * sentence's first figure, 1 its second), by the walk equipping it, and nothing else.
	 */
	FDrawbackWorn WearDrawback(UCataclysmAbilitySystemComponent* System, const TCHAR* Drawback, float Roll,
							   const TCHAR* ItemBase)
	{
		FCataclysmItem Piece;
		Piece.Base = FName(ItemBase);
		FCataclysmRolledEnchantment Rolled;
		Rolled.Positive = FName(NoEffectBenefit);
		Rolled.Negative = FName(Drawback);
		Rolled.PositiveRoll = 0.0f;
		Rolled.NegativeRoll = Roll;
		Piece.Enchantments.Add(Rolled);
		Piece.EnchantmentCount = 1;

		TMap<FName, TArray<FCataclysmStatModifier>> Totals;
		TArray<FCataclysmPoolAction> Actions;
		FDrawbackWorn Worn;
		Worn.Modifiers = UCataclysmItemModifiers::AccumulateEnchantmentsInto(
			Totals, {Piece}, UCataclysmItemModifiers::LoadEnchantmentEffectTable(),
			UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable(),
			&Actions);
		Worn.Actions = Actions.Num();

		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Each : Totals)
		{
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(Each.Key);
			Line.Base = LineBaseFor(Each.Key);
			Line.Modifiers = Each.Value;
		}
		System->SetStatInputs(MoveTemp(Inputs));
		System->SetPoolActions(MoveTemp(Actions));
		return Worn;
	}

	/** Take every worn row off again. */
	void WearNothing(UCataclysmAbilitySystemComponent* System)
	{
		System->SetStatInputs({});
		System->SetPoolActions({});
	}

	/** The set-up check every test makes of its wear: the counts the row's effect rows give, or a message saying why not. */
	bool WoreTheRow(FAutomationTestBase& Test, const TCHAR* Drawback, const FDrawbackWorn& Worn, int32 Modifiers,
					int32 Actions)
	{
		const FString Why = FString::Printf(
			TEXT("set-up: %s gave %d modifiers and %d actions, expected %d and %d. Fewer means the row is missing from ")
			TEXT("DT_EnchantmentEffects or DT_EnchantmentsNegative: run tools/generate_datatable_assets.py"),
			Drawback, Worn.Modifiers, Worn.Actions, Modifiers, Actions);
		return Test.TestTrue(*Why, Worn.Modifiers == Modifiers && Worn.Actions == Actions);
	}

	/**
	 * A real player character on a real player state at `Home`, with 100 attack damage, 1000 health, 10000 mana, no
	 * regeneration, no defences and no stat line, so nothing but a row worn here changes what happens to it.
	 */
	struct FDrawbackPlayer
	{
		FDrawbackPlayer(UWorld* World, const FVector& Home)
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
			WearNothing(System);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDamageReductionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthRegenAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 0.0f);
			SetHealth(1000.0f, 1000.0f);
			SetMana(10000.0f, 10000.0f);
		}

		bool IsUsable() const { return Character && System; }

		/** The maximum first, so the held figure is not clamped to the old maximum. */
		void SetHealth(float Maximum, float Held) const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Maximum);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Held);
		}

		void SetMana(float Maximum, float Held) const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), Maximum);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), Held);
		}

		float Health() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()); }

		float Mana() const { return System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()); }

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/**
	 * A creature on the monsters' side at `At` with health to spare, no defences, `AttackDamage` and no AI controller.
	 */
	ACataclysmEnemyCharacter* DrawbackCreatureAt(UWorld* World, const FVector& At, float AttackDamage = 100.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (!Made)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(1000000.0f);
		Made->DetachFromControllerPendingDestroy();
		if (UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Made))
		{
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetDamageReductionAttribute(), 0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), AttackDamage);
		}
		return Made;
	}

	float CreatureHealth(const AActor* Creature)
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Theirs ? Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/**
	 * One blow of the player's at 100% on `Creature`, by a skill carrying the tags in `TagsCell`, stating a critical
	 * strike chance of `CritChance`; what it took.
	 */
	float PlayerBlow(const FDrawbackPlayer& Player, ACataclysmEnemyCharacter* Creature, const TCHAR* TagsCell,
					 float CritChance = 0.0f)
	{
		UCataclysmStrikeSkill* Swing = NewObject<UCataclysmStrikeSkill>(Player.Character);
		Swing->SkillName = TEXT("Test Blow");
		Swing->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagsCell);
		FCataclysmHitDelivery Delivery;
		Delivery.CritChancePercent = CritChance;
		Delivery.Skill = Swing;
		const float Before = CreatureHealth(Creature);
		UCataclysmSkillEffects::ApplyHit(Player.Character, Creature, /*DamagePercent=*/100.0f, Swing->SkillTags,
										 Delivery);
		return Before - CreatureHealth(Creature);
	}

	/** One blow of `Creature`'s at 100% on the player; the health it took. */
	float CreatureBlow(ACataclysmEnemyCharacter* Creature, const FDrawbackPlayer& Player)
	{
		const float Before = Player.Health();
		UCataclysmSkillEffects::ApplyHit(Creature, Player.Character, /*DamagePercent=*/100.0f);
		return Before - Player.Health();
	}

	/** A skill template of class `T` granted to the player on `Slot` at level 100, with the row figures given. */
	template <typename T>
	T* GrantDrawbackSkill(const FDrawbackPlayer& Player, ECataclysmAbilitySlot Slot, const TCHAR* ParamsText,
						  const TCHAR* TagsCell, float ManaCost)
	{
		const FGameplayAbilitySpecHandle Handle =
			Player.System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = TEXT("Test Skill");
			Granted->Params = UCataclysmSkillShapes::ParseParams(ParamsText);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(TagsCell);
			Granted->CooldownOverride = 0.0f;
			Granted->ManaCostOverride = ManaCost;
		}
		return Granted;
	}

	/** Whether the player may use `Skill` now, asked as a key press asks it, without using it. */
	bool DrawbackMayUse(const FDrawbackPlayer& Player, const UCataclysmSkillTemplate* Skill)
	{
		return Skill != nullptr
			&& Skill->CanActivateAbility(Skill->GetCurrentAbilitySpecHandle(), Player.System->AbilityActorInfo.Get());
	}

	/** Use `Skill` as a key press does, paying and committing; whether the use was made. */
	bool DrawbackPress(const FDrawbackPlayer& Player, UCataclysmSkillTemplate* Skill)
	{
		Skill->bFreeRepeat = false;
		return Player.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
												 /*bAllowRemoteActivation=*/false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// D1-6. "When your health falls below 50%, you are silenced for 2-3 seconds and cannot use skills (at most once every
// 10 seconds)."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackSilencedTest,
	"Cataclysm.DataOnlyDrawbacks.FallingBelowHalfHealthLocksSkillsForTheRolledSecondsAtMostOnceInTen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Worn at its harsher end (3 seconds), a fall from full health to 40% locks a skill: it may not be used 2.5 seconds
 * later, which a 2 second lock would have released, and may be at 3.5. A second fall at 3.5 seconds, inside the 10
 * second wait, locks nothing; a third at 11 seconds locks again.
 *
 * CONTROLS: the same skill may be used before the first fall, and a player not wearing the row may use its skill after
 * the same fall.
 */
bool FCataclysmDataOnlyDrawbackSilencedTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FDrawbackPlayer Wearer(World, FVector::ZeroVector);
	const FDrawbackPlayer Bare(World, FVector(0.0f, 20.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Wearer.IsUsable() && Bare.IsUsable()))
	{
		return false;
	}
	const TCHAR* const Cleave = TEXT("Radius=2.4; Angle=120; MaxTargets=1");
	const TCHAR* const CleaveTags = TEXT("Type.Strike, Slot.Special");
	const UCataclysmStrikeSkill* WearersSkill =
		GrantDrawbackSkill<UCataclysmStrikeSkill>(Wearer, ECataclysmAbilitySlot::Special, Cleave, CleaveTags, 0.0f);
	const UCataclysmStrikeSkill* BaresSkill =
		GrantDrawbackSkill<UCataclysmStrikeSkill>(Bare, ECataclysmAbilitySlot::Special, Cleave, CleaveTags, 0.0f);
	if (!TestTrue(TEXT("set-up: a special skill each"), WearersSkill && BaresSkill))
	{
		return false;
	}
	if (!WoreTheRow(*this, SilencedRow, WearDrawback(Wearer.System, SilencedRow, /*Roll=*/1.0f, RingBase), 1, 1))
	{
		return false;
	}

	// THE CONTROL BEFORE THE TRIGGER: full health, nothing fallen.
	Wearer.SetHealth(1000.0f, 1000.0f);
	Bare.SetHealth(1000.0f, 1000.0f);
	TestTrue(TEXT("before any fall the wearer may use its skill"), DrawbackMayUse(Wearer, WearersSkill));

	Wearer.SetHealth(1000.0f, 400.0f);
	Bare.SetHealth(1000.0f, 400.0f);
	TestFalse(TEXT("a fall below 50% locks the wearer's skill"), DrawbackMayUse(Wearer, WearersSkill));
	TestTrue(TEXT("CONTROL: the same fall locks nothing on a player not wearing the row"),
			 DrawbackMayUse(Bare, BaresSkill));

	World->TimeSeconds += 2.5;
	TestFalse(TEXT("2.5 seconds on, the harsher roll's 3 second lock still holds"), DrawbackMayUse(Wearer, WearersSkill));

	World->TimeSeconds += 1.0;
	TestTrue(TEXT("3.5 seconds on, the lock has ended"), DrawbackMayUse(Wearer, WearersSkill));

	// A SECOND FALL INSIDE THE 10 SECOND WAIT.
	Wearer.SetHealth(1000.0f, 1000.0f);
	Wearer.SetHealth(1000.0f, 400.0f);
	TestTrue(TEXT("a second fall 3.5 seconds after the first locks nothing: at most once every 10 seconds"),
			 DrawbackMayUse(Wearer, WearersSkill));

	World->TimeSeconds += 7.5;
	Wearer.SetHealth(1000.0f, 1000.0f);
	Wearer.SetHealth(1000.0f, 400.0f);
	TestFalse(TEXT("and a fall 11 seconds after the first locks again"), DrawbackMayUse(Wearer, WearersSkill));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D1-7. "You never deal critical strikes."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackNeverCritTest,
	"Cataclysm.DataOnlyDrawbacks.NeverDealingCriticalStrikesStopsABlowStatingAHundredPercentChance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A blow stating a 100% critical strike chance, with the roll pinned at 0 so any chance above nothing lands, takes what a
 * plain blow takes while the row is worn. A "next hit is a critical strike" charge under a cap of 0 is tested in
 * `Cataclysm.CriticalCap.`.
 *
 * CONTROL: the same blow with the row not worn is critical, more than 1.2 times a plain blow.
 */
bool FCataclysmDataOnlyDrawbackNeverCritTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvades(100.0f);

	const FDrawbackPlayer Player(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Creature = DrawbackCreatureAt(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a player and a creature"), Player.IsUsable() && Creature))
	{
		return false;
	}
	const TCHAR* const Tags = TEXT("Type.Strike");

	float Plain = 0.0f;
	{
		const CataclysmTestWorld::FScopedCritRoll Misses(100.0f);
		Plain = PlayerBlow(Player, Creature, Tags, /*CritChance=*/100.0f);
	}
	if (!TestTrue(TEXT("set-up: a plain blow takes something"), Plain > 1.0f))
	{
		return false;
	}

	const CataclysmTestWorld::FScopedCritRoll AnyChanceLands(0.0f);
	const float Unworn = PlayerBlow(Player, Creature, Tags, /*CritChance=*/100.0f);
	TestTrue(*FString::Printf(TEXT("CONTROL: not worn, a blow stating 100%% is critical: %.2f against a plain %.2f"), Unworn,
							  Plain),
			 Unworn > Plain * 1.2f);

	if (!WoreTheRow(*this, NeverCritRow, WearDrawback(Player.System, NeverCritRow, /*Roll=*/0.0f, RingBase), 1, 0))
	{
		return false;
	}
	const float Worn = PlayerBlow(Player, Creature, Tags, /*CritChance=*/100.0f);
	TestEqual(*FString::Printf(TEXT("worn, the same blow is not critical: %.2f against a plain %.2f"), Worn, Plain),
			  Worn, Plain, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D2-3. "Each skill you use reduces your attack speed by 4%-6% for 4 seconds, stacking up to 8 times."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackSlowedBySkillsTest,
	"Cataclysm.DataOnlyDrawbacks.EachSkillUseCutsAttackSpeedStackingToEightForFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Worn at its gentler end (4%), the attack speed increases read by the basic attack's interval
 * (`UCataclysmBasicAttack::AttackSpeedIncreasesFor`) fall by 4 points for one skill use and by 32 for ten, the eight
 * stack cap, and come back to nothing 4.5 seconds after the last use.
 *
 * CONTROLS: nothing before any use; a basic attack, which is not a skill use, stacks nothing; and a player not wearing
 * the row has nothing after the same uses.
 */
bool FCataclysmDataOnlyDrawbackSlowedBySkillsTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FDrawbackPlayer Wearer(World, FVector::ZeroVector);
	const FDrawbackPlayer Bare(World, FVector(0.0f, 20.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Wearer.IsUsable() && Bare.IsUsable()))
	{
		return false;
	}
	if (!WoreTheRow(*this, SlowedBySkillsRow, WearDrawback(Wearer.System, SlowedBySkillsRow, /*Roll=*/0.0f, RingBase),
					1, 1))
	{
		return false;
	}

	const FGameplayTagContainer SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Strike, Slot.Special"));
	const FGameplayTagContainer BasicTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Strike, Slot.Basic"));
	const FGameplayTagContainer Swing = UCataclysmSkillShapes::TagsFromCell(TEXT("Slot.Basic"));
	const auto Increases = [&Swing](const FDrawbackPlayer& Player)
	{
		return UCataclysmBasicAttack::AttackSpeedIncreasesFor(Player.System, Swing);
	};

	TestEqual(TEXT("CONTROL: before any use, no attack speed is lost"), Increases(Wearer), 0.0f, 0.0001f);

	Wearer.System->ActOnSkillUse(FName(TEXT("Test Basic")), &BasicTags, FVector::ZeroVector, /*bBasicAttack=*/true);
	TestEqual(TEXT("CONTROL: a basic attack is not a skill use and stacks nothing"), Increases(Wearer), 0.0f, 0.0001f);

	Wearer.System->ActOnSkillUse(FName(TEXT("Test Skill")), &SkillTags, FVector::ZeroVector);
	TestEqual(TEXT("one skill use: 4% less attack speed"), Increases(Wearer), -0.04f, 0.0001f);

	for (int32 Use = 0; Use < 9; ++Use)
	{
		Wearer.System->ActOnSkillUse(FName(TEXT("Test Skill")), &SkillTags, FVector::ZeroVector);
		Bare.System->ActOnSkillUse(FName(TEXT("Test Skill")), &SkillTags, FVector::ZeroVector);
	}
	TestEqual(TEXT("ten skill uses stack to the cap of eight: 32% less"), Increases(Wearer), -0.32f, 0.0001f);
	TestEqual(TEXT("CONTROL: a player not wearing the row loses nothing to the same uses"), Increases(Bare), 0.0f,
			  0.0001f);

	World->TimeSeconds += 3.5;
	TestEqual(TEXT("3.5 seconds after the last use the stacks still stand"), Increases(Wearer), -0.32f, 0.0001f);

	World->TimeSeconds += 1.0;
	TestEqual(TEXT("4.5 seconds after the last use they have lapsed"), Increases(Wearer), 0.0f, 0.0001f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D2-7. "Hits you take drain 10%-20% of your current mana."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackManaDrainTest,
	"Cataclysm.DataOnlyDrawbacks.AHitTakenDrainsAShareOfCurrentManaNotOfMaximum",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Worn at its harsher end (20%), with 5000 of 10000 mana: a creature's blow leaves 4000, a fifth of what was HELD (a
 * fifth of the maximum would leave 3000), and a second blow at once leaves 3200, because the row has no wait.
 *
 * CONTROL: the same blow on a player not wearing the row leaves its 5000 mana alone, and each blow takes health from
 * both, so each landed.
 */
bool FCataclysmDataOnlyDrawbackManaDrainTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvades(100.0f);

	const FDrawbackPlayer Wearer(World, FVector::ZeroVector);
	const FDrawbackPlayer Bare(World, FVector(0.0f, 20.0f * Metre, 0.0f));
	ACataclysmEnemyCharacter* AtWearer = DrawbackCreatureAt(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtBare = DrawbackCreatureAt(World, FVector(3.0f * Metre, 20.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players and two creatures"),
				  Wearer.IsUsable() && Bare.IsUsable() && AtWearer && AtBare))
	{
		return false;
	}
	if (!WoreTheRow(*this, ManaDrainRow, WearDrawback(Wearer.System, ManaDrainRow, /*Roll=*/1.0f, RingBase), 0, 1))
	{
		return false;
	}
	Wearer.SetHealth(1000000.0f, 1000000.0f);
	Bare.SetHealth(1000000.0f, 1000000.0f);
	Wearer.SetMana(10000.0f, 5000.0f);
	Bare.SetMana(10000.0f, 5000.0f);

	const float BareTook = CreatureBlow(AtBare, Bare);
	TestTrue(TEXT("set-up: the blow on the bare player landed"), BareTook > 1.0f);
	TestEqual(TEXT("CONTROL: a player not wearing the row keeps its mana"), Bare.Mana(), 5000.0f, 0.01f);

	const float WearerTook = CreatureBlow(AtWearer, Wearer);
	TestTrue(TEXT("set-up: the blow on the wearer landed"), WearerTook > 1.0f);
	TestEqual(TEXT("a hit taken drains 20% of the 5000 mana held, leaving 4000"), Wearer.Mana(), 4000.0f, 0.01f);

	CreatureBlow(AtWearer, Wearer);
	TestEqual(TEXT("and a second hit at once drains 20% of the 4000 then held, leaving 3200"), Wearer.Mana(), 3200.0f,
			  0.01f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D2-8. "Your skills cost health instead of mana."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackHealthCostTest,
	"Cataclysm.DataOnlyDrawbacks.SkillsCostHealthInsteadOfMana",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A skill costing 40 mana, used by a key press while the row is worn, takes its cost from health and none from mana,
 * and the pool a cost is paid from (`UCataclysmGameplayAbility::CostPool`) is health.
 *
 * CONTROL: the same skill used by a player not wearing the row takes its cost from mana and none from health.
 */
bool FCataclysmDataOnlyDrawbackHealthCostTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FDrawbackPlayer Wearer(World, FVector::ZeroVector);
	const FDrawbackPlayer Bare(World, FVector(0.0f, 20.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players"), Wearer.IsUsable() && Bare.IsUsable()))
	{
		return false;
	}
	const TCHAR* const Cleave = TEXT("Radius=2.4; Angle=120; MaxTargets=1");
	const TCHAR* const CleaveTags = TEXT("Type.Strike, Slot.Special");
	UCataclysmStrikeSkill* WearersSkill =
		GrantDrawbackSkill<UCataclysmStrikeSkill>(Wearer, ECataclysmAbilitySlot::Special, Cleave, CleaveTags, 40.0f);
	UCataclysmStrikeSkill* BaresSkill =
		GrantDrawbackSkill<UCataclysmStrikeSkill>(Bare, ECataclysmAbilitySlot::Special, Cleave, CleaveTags, 40.0f);
	if (!TestTrue(TEXT("set-up: a special skill each"), WearersSkill && BaresSkill))
	{
		return false;
	}
	if (!WoreTheRow(*this, HealthCostRow, WearDrawback(Wearer.System, HealthCostRow, /*Roll=*/0.0f, RingBase), 1, 0))
	{
		return false;
	}

	const float BaresCost = BaresSkill->ManaCostFor(Bare.System);
	const float WearersCost = WearersSkill->ManaCostFor(Wearer.System);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the skill costs something: %.2f and %.2f"), BaresCost, WearersCost),
				  BaresCost > 0.0f && WearersCost > 0.0f))
	{
		return false;
	}

	TestTrue(TEXT("CONTROL: not worn, a cost is paid from mana"),
			 UCataclysmGameplayAbility::CostPool(Bare.System) == UCataclysmVitalAttributeSet::GetManaAttribute());
	TestTrue(TEXT("CONTROL: the bare player's press is made"), DrawbackPress(Bare, BaresSkill));
	TestEqual(TEXT("CONTROL: and its cost came from mana"), Bare.Mana(), 10000.0f - BaresCost, 0.01f);
	TestEqual(TEXT("CONTROL: and none from health"), Bare.Health(), 1000.0f, 0.01f);

	TestTrue(TEXT("worn, a cost is paid from health"),
			 UCataclysmGameplayAbility::CostPool(Wearer.System) == UCataclysmVitalAttributeSet::GetHealthAttribute());
	TestTrue(TEXT("the wearer's press is made"), DrawbackPress(Wearer, WearersSkill));
	TestEqual(TEXT("and its cost came from health"), Wearer.Health(), 1000.0f - WearersCost, 0.01f);
	TestEqual(TEXT("and none from mana"), Wearer.Mana(), 10000.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D3-1. "Your area skills cover 30%-50% less area."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackSmallerAreaTest,
	"Cataclysm.DataOnlyDrawbacks.AreaSkillsCoverLessAreaAndAStrikesReachDoesNotShrink",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The radius an area skill reaches (`UCataclysmSkillTemplate::ScaledRadiusCm`), 4 metres with nothing worn, is 2.8 with
 * the row at its gentler end (30% less) and 2 at its harsher (50% less).
 *
 * CONTROLS: the same skill with nothing worn; and a strike with no area tag, whose 2.4 metre radius is its reach rather
 * than an area, keeps it with the row worn.
 */
bool FCataclysmDataOnlyDrawbackSmallerAreaTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FDrawbackPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	const UCataclysmStrikeSkill* Burst = GrantDrawbackSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Special, TEXT("Radius=4; Angle=360"),
		TEXT("Type.Strike, Type.AOE.PointBlank, Slot.Special"), 0.0f);
	const UCataclysmStrikeSkill* Cleave = GrantDrawbackSkill<UCataclysmStrikeSkill>(
		Player, ECataclysmAbilitySlot::Heavy, TEXT("Radius=2.4; Angle=120; MaxTargets=1"),
		TEXT("Type.Strike, Slot.Heavy"), 0.0f);
	if (!TestTrue(TEXT("set-up: an area skill and a strike"), Burst && Cleave))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: nothing worn, the area skill reaches 4 metres"), Burst->ScaledRadiusCm(), 400.0f, 0.1f);
	TestEqual(TEXT("CONTROL: nothing worn, the strike reaches 2.4 metres"), Cleave->ScaledRadiusCm(), 240.0f, 0.1f);

	if (!WoreTheRow(*this, SmallerAreaRow, WearDrawback(Player.System, SmallerAreaRow, /*Roll=*/0.0f, RingBase), 1, 0))
	{
		return false;
	}
	TestEqual(TEXT("worn at 30% less, the area skill reaches 2.8 metres"), Burst->ScaledRadiusCm(), 280.0f, 0.1f);
	TestEqual(TEXT("CONTROL: and the strike with no area tag still reaches 2.4"), Cleave->ScaledRadiusCm(), 240.0f,
			  0.1f);

	WearDrawback(Player.System, SmallerAreaRow, /*Roll=*/1.0f, RingBase);
	TestEqual(TEXT("worn at 50% less, the area skill reaches 2 metres"), Burst->ScaledRadiusCm(), 200.0f, 0.1f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D3-3. "Your ranged skills deal 3%-5% less damage for each metre to the target, up to 30%-50% less."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackRangeFalloffTest,
	"Cataclysm.DataOnlyDrawbacks.RangedBlowsLoseDamageForEachMetreToTheTargetUpToTheCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Worn at its gentler end (3% a metre, up to 30%), a ranged blow on a creature 5.5 metres away takes 0.85 of what it
 * took unworn (five whole metres), one 8.5 metres away 0.76 (eight), and one 15.5 metres away 0.70 (fifteen metres,
 * held at the cap of ten).
 *
 * CONTROLS: each ratio is against the same blow on the same creature with nothing worn; and a melee strike on the
 * creature 5.5 metres away takes the same worn as unworn, because the row names ranged skills.
 */
bool FCataclysmDataOnlyDrawbackRangeFalloffTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvades(100.0f);

	const FDrawbackPlayer Player(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Near = DrawbackCreatureAt(World, FVector(5.5f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = DrawbackCreatureAt(World, FVector(0.0f, 8.5f * Metre, 0.0f));
	ACataclysmEnemyCharacter* Farthest = DrawbackCreatureAt(World, FVector(-15.5f * Metre, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a player and three creatures"), Player.IsUsable() && Near && Far && Farthest))
	{
		return false;
	}
	const TCHAR* const Bolt = TEXT("Type.Ranged, Type.Projectile");
	const TCHAR* const Swing = TEXT("Type.Strike, Type.Melee");

	const float NearUnworn = PlayerBlow(Player, Near, Bolt);
	const float FarUnworn = PlayerBlow(Player, Far, Bolt);
	const float FarthestUnworn = PlayerBlow(Player, Farthest, Bolt);
	const float SwingUnworn = PlayerBlow(Player, Near, Swing);
	if (!TestTrue(TEXT("set-up: every unworn blow takes something"),
				  NearUnworn > 1.0f && FarUnworn > 1.0f && FarthestUnworn > 1.0f && SwingUnworn > 1.0f))
	{
		return false;
	}

	if (!WoreTheRow(*this, RangeFalloffRow, WearDrawback(Player.System, RangeFalloffRow, /*Roll=*/0.0f, RingBase), 2,
					0))
	{
		return false;
	}
	const float NearWorn = PlayerBlow(Player, Near, Bolt);
	const float FarWorn = PlayerBlow(Player, Far, Bolt);
	const float FarthestWorn = PlayerBlow(Player, Farthest, Bolt);
	const float SwingWorn = PlayerBlow(Player, Near, Swing);

	TestEqual(*FString::Printf(TEXT("5.5 metres: five whole metres at 3%% less each, 0.85 (%.2f against %.2f)"), NearWorn,
							   NearUnworn),
			  NearWorn / NearUnworn, 0.85f, 0.001f);
	TestEqual(*FString::Printf(TEXT("8.5 metres: eight, 0.76 (%.2f against %.2f)"), FarWorn, FarUnworn),
			  FarWorn / FarUnworn, 0.76f, 0.001f);
	TestEqual(*FString::Printf(TEXT("15.5 metres: held at the cap of 30%% less, 0.70 (%.2f against %.2f)"), FarthestWorn,
							   FarthestUnworn),
			  FarthestWorn / FarthestUnworn, 0.70f, 0.001f);
	TestEqual(*FString::Printf(TEXT("CONTROL: a melee strike 5.5 metres away loses nothing (%.2f against %.2f)"),
							   SwingWorn, SwingUnworn),
			  SwingWorn, SwingUnworn, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// D3-6. "For 4 seconds after you take a hit, you take 20%-35% more damage."
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDataOnlyDrawbackExposedTest,
	"Cataclysm.DataOnlyDrawbacks.AHitTakenRaisesDamageTakenForFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Worn at its gentler end (20% more): a creature's first blow takes what it would take anyway, since no hit came before
 * it; a second blow at once takes 1.2 times as much; a third 3.5 seconds after the second still 1.2 times; and a fourth
 * 4.5 seconds after the third takes the first blow's figure again.
 *
 * CONTROL: a player not wearing the row takes the same from two blows at once.
 */
bool FCataclysmDataOnlyDrawbackExposedTest::RunTest(const FString&)
{
	using namespace CataclysmDataOnlyDrawbackTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvades(100.0f);

	const FDrawbackPlayer Wearer(World, FVector::ZeroVector);
	const FDrawbackPlayer Bare(World, FVector(0.0f, 20.0f * Metre, 0.0f));
	ACataclysmEnemyCharacter* AtWearer = DrawbackCreatureAt(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtBare = DrawbackCreatureAt(World, FVector(3.0f * Metre, 20.0f * Metre, 0.0f));
	if (!TestTrue(TEXT("set-up: two players and two creatures"),
				  Wearer.IsUsable() && Bare.IsUsable() && AtWearer && AtBare))
	{
		return false;
	}
	if (!WoreTheRow(*this, ExposedRow, WearDrawback(Wearer.System, ExposedRow, /*Roll=*/0.0f, ChestBase), 1, 0))
	{
		return false;
	}
	Wearer.SetHealth(1000000.0f, 1000000.0f);
	Bare.SetHealth(1000000.0f, 1000000.0f);

	const float BareFirst = CreatureBlow(AtBare, Bare);
	const float BareSecond = CreatureBlow(AtBare, Bare);
	if (!TestTrue(TEXT("set-up: a blow takes something"), BareFirst > 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: not worn, a second blow at once takes what the first did"), BareSecond, BareFirst, 0.01f);

	const float First = CreatureBlow(AtWearer, Wearer);
	TestEqual(TEXT("worn, the first blow takes what it takes unworn: no hit came before it"), First, BareFirst, 0.01f);

	const float Second = CreatureBlow(AtWearer, Wearer);
	TestEqual(*FString::Printf(TEXT("a second blow at once takes 20%% more (%.2f against %.2f)"), Second, First),
			  Second / First, 1.2f, 0.001f);

	World->TimeSeconds += 3.5;
	const float Third = CreatureBlow(AtWearer, Wearer);
	TestEqual(*FString::Printf(TEXT("3.5 seconds after a hit, still 20%% more (%.2f against %.2f)"), Third, First),
			  Third / First, 1.2f, 0.001f);

	World->TimeSeconds += 4.5;
	const float Fourth = CreatureBlow(AtWearer, Wearer);
	TestEqual(*FString::Printf(TEXT("4.5 seconds after the last hit, back to the first blow's (%.2f against %.2f)"),
							   Fourth, First),
			  Fourth, First, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
