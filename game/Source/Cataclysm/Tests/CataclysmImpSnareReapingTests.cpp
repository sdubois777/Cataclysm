// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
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
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The seventh batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-13 with its six rulings (Q1 to Q6):
 *
 * - DEM-STF-S-6, "Summon Imp is thrown: the imp lands at the aimed point up to 12 meters away and bursts for 80% weapon
 *   damage in 3 meters as it arrives". `summon_thrown_metres` and `summon_arrival_damage_percent`:
 *   `Cataclysm.ThrownImp.`.
 * - WAR-WHP-S-2, "Your Snare Line is worn instead of placed: it follows you and lashes out at the first enemy to come
 *   within 4 meters of you, once every 3 seconds". `trap_worn_rearm_seconds`: `Cataclysm.WornSnare.`.
 * - DTH-DAG-U-1, "Reaping Hour can be cast on the enemy you aim at within 20 meters: the shadows strike 8 meters around
 *   it instead of around you". `strike_cast_on_aimed_enemy_metres`: `Cataclysm.ReapingAtAnEnemy.`.
 *
 * EVERY TEST HAS ITS OWN WORLD. Each skill is its Weapon Skills cell, verbatim, with its tag cell, and each line is
 * scoped as the workbook's row is, so the line reaches the skill as the worn row will. A use is aimed by a free start's
 * aim (`bFreeRepeat` and `FreeRepeatAim`), which is how a test with no player controller points a skill. NO BLOW CRITS.
 * A projectile is stepped a sixtieth of a second at a time. The world is ticked only where a test waits: a Reaping Hour
 * test waits 1.5 seconds after the use, for a swing's wind-up, which a character asks before its blow lands. No creature
 * a test makes has an AI controller, so nothing walks or attacks while it waits.
 */
namespace CataclysmImpSnareReapingTest
{
	constexpr float Metre = 100.0f;
	constexpr float Health = 100000.0f;

	/** Summon Imp, the Demonic Staff's special, verbatim from the Weapon Skills sheet. It states no damage of its own. */
	constexpr const TCHAR* SummonImpCell = TEXT("Count=1; Duration=20; Radius=3; Burn=1; Minions=Imp:1; "
												"FervourReserve=10");
	constexpr const TCHAR* SummonImpTags = TEXT("Item.Weapon.Staff, Element.Demonic, Type.Minion, Type.Summon, "
												"Keyword.Summon, Keyword.DoT.Burn, Slot.Special");
	constexpr const TCHAR* SummonImpRowTags = TEXT("Item.Weapon.Staff, Element.Demonic, Slot.Special");

	/** Snare Line, the War Whip's special, verbatim. */
	constexpr const TCHAR* SnareLineCell = TEXT("PlacesTrap=1; TriggerRadius=4; Radius=4; Angle=360; MaxTargets=1; "
												"ForcedMovement=Pull,Pin; ForcedMovementDuration=3; Ailment=Bleed");
	constexpr const TCHAR* SnareLineTags = TEXT("Item.Weapon.Whip, Element.War, Type.Trap, Keyword.CC, "
												"Keyword.DoT.Bleed, Slot.Special");
	constexpr const TCHAR* SnareLineRowTags = TEXT("Item.Weapon.Whip, Element.War, Slot.Special");

	/** Reaping Hour, the Death Dagger's ultimate, verbatim, at its sheet's 350% weapon damage. */
	constexpr const TCHAR* ReapingHourCell = TEXT("Radius=8; Angle=360; Ailment=Necrosis; Effect=Weaken; "
												  "EffectMagnitude=40; EffectDuration=8");
	constexpr const TCHAR* ReapingHourTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.AOE.PointBlank, "
												  "Type.Strike, Type.Melee, Type.Debuff, Keyword.DoT.Necrosis, "
												  "Slot.Ultimate");
	constexpr const TCHAR* ReapingHourRowTags = TEXT("Item.Weapon.Dagger, Element.Death, Slot.Ultimate");

	/** One stat line of a row: which stat, how much, and the tag cell that scopes it. Flat. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** Replace `System`'s stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
	void Carry(UCataclysmAbilitySystemComponent* System, const TArray<FLine>& Lines)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FLine& Line : Lines)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Line.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
			FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
			Stat.Base = 0.0f;
			Stat.Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/**
	 * A creature at `Where` on `Team`, with health to spare, no armour, no evasion, no block, 100 attack damage and
	 * 150 Fervour, as the Death skills' tests make theirs. A summoner or a striker is one on the players' team. ITS AI
	 * CONTROLLER IS TAKEN AWAY, so it neither walks nor attacks while a test ticks the world.
	 */
	struct FCreature
	{
		FCreature(UWorld* World, const FVector& Where, ECataclysmTeam Team)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Actor->SetHealth(Health);
			Actor->SetArmour(0.0f);
			Actor->DetachFromControllerPendingDestroy();
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
			{
				System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			}
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FCreature()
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

		/** Health lost from the `Health` it was given. */
		float Lost() const
		{
			return Health - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		FVector Where() const
		{
			return Actor->GetActorLocation();
		}

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A template of class `T` granted to `System` on `Slot` at level 100, reading `Cell` with `Tags`, or null. */
	template <typename T>
	T* Grant(UCataclysmAbilitySystemComponent* System, AActor* Owner, ECataclysmAbilitySlot Slot, const TCHAR* Cell,
			 const TCHAR* Tags, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Owner);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Granted;
	}

	/** Use `Skill` aimed at `Aim`, as a free start's aim points a use; whether the use was made. */
	bool UseAimedAt(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill, const FVector& Aim)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = true;
		Skill->FreeRepeatAim = Aim;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Step `Shot` at 60 a second until it says it has finished. */
	void FlyOut(ACataclysmProjectile* Shot)
	{
		for (int32 Steps = 0; IsValid(Shot) && Steps < 900 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}

	/**
	 * Tick the whole world for `Seconds` at 60 a second, so its clock and its timers run. `GFrameCounter` first, for the
	 * reason `CataclysmThrowAndReturnTests.cpp`'s `Wait` gives: the timer manager ticks at most once a frame number.
	 */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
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
	 * A player character with its player state, 100 Fervour, 10000 mana and 100 attack damage, and no stat line, so
	 * nothing but a row given here changes what its skills do. As the War trap tests make theirs.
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
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		bool IsUsable() const { return Character && System; }

		/** The point `Metres` east of where the player stands now. */
		FVector East(float Metres) const
		{
			return Character->GetActorLocation() + FVector(Metres * Metre, 0.0f, 0.0f);
		}

		/** Snare Line, granted on the Special key. */
		UCataclysmStrikeSkill* GrantSnareLine() const
		{
			return Grant<UCataclysmStrikeSkill>(System, Character, ECataclysmAbilitySlot::Special, SnareLineCell,
												SnareLineTags, TEXT("Snare Line"));
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** Snare Line's row as its trap holds it, on the Special key. */
	FCataclysmWeaponSkill SnareLineRow()
	{
		FCataclysmWeaponSkill Row;
		Row.Slot = ECataclysmAbilitySlot::Special;
		Row.DesignedSlot = ECataclysmAbilitySlot::Special;
		Row.Name = TEXT("Snare Line");
		Row.Shape = ECataclysmSkillShape::Strike;
		Row.Params = UCataclysmSkillShapes::ParseParams(SnareLineCell);
		Row.Tags = UCataclysmSkillShapes::TagsFromCell(SnareLineTags);
		return Row;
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

	/** The seconds `Creature`'s longest running pin has left, or nought: the pin rides on a gameplay effect. */
	float PinSecondsLeft(const AActor* Creature)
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

	/** Whether `Trap` is gone or going: a trap used up is destroyed by `ACataclysmMinion::TriggerSkillTrap`. */
	bool IsSpent(const ACataclysmMinion* Trap)
	{
		return !IsValid(Trap) || Trap->IsActorBeingDestroyed();
	}
}

// ---------------------------------------------------------------------------
// Summon Imp is thrown (DEM-STF-S-6)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownImpLandsTest,
	"Cataclysm.ThrownImp.TheImpLandsAtTheAimedPointAndBurstsThereOnlyWhenItLands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the lines, Summon Imp aimed 10 m east is thrown. Before the shot lands no imp has risen and the enemy beside the
 * aimed point is unhurt (ruled Q1: the burst waits for the landing). Once it lands, one imp stands within a metre of the
 * aimed point, and the enemy 1.4 m from that point, inside the burst's 3 m, is hurt. The enemy 5 m from the point and the
 * enemy 1 m from the caster are not: the burst is where the imp lands, and it is 3 m wide.
 */
bool FCataclysmThrownImpLandsTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Caster(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature AtThePoint(World, FVector(11.0f * Metre, 1.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature AwayFromThePoint(World, FVector(10.0f * Metre, 5.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature ByTheCaster(World, FVector(1.0f * Metre, -1.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	Carry(Caster.System, {{UCataclysmSummonSkill::SummonThrownMetresStat, 12.0f, SummonImpRowTags},
						  {UCataclysmSummonSkill::SummonArrivalDamagePercentStat, 80.0f, SummonImpRowTags}});
	UCataclysmSummonSkill* Summon = Grant<UCataclysmSummonSkill>(
		Caster.System, Caster.Actor, ECataclysmAbilitySlot::Special, SummonImpCell, SummonImpTags, TEXT("Summon Imp"));
	if (!TestNotNull(TEXT("set-up: Summon Imp is granted"), Summon))
	{
		return false;
	}
	Summon->DamagePercentOverride = -1.0f;
	TestEqual(TEXT("set-up: the line throws it 12 m"), Summon->ThrownCm(), 12.0f * Metre, 0.01f);

	const FVector Aimed(10.0f * Metre, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: Summon Imp was used"), UseAimedAt(Caster.System, Summon, Aimed)))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Summon->LastThrownSummon.Get();
	if (!TestNotNull(TEXT("A SHOT IS THROWN"), Shot))
	{
		return false;
	}
	TestEqual(TEXT("BEFORE IT LANDS NO IMP HAS RISEN"), ImpsOf(Summon).Num(), 0);
	TestEqual(TEXT("and the enemy beside the aimed point is unhurt"), AtThePoint.Lost(), 0.0f);

	FlyOut(Shot);

	const TArray<ACataclysmMinion*> Imps = ImpsOf(Summon);
	if (!TestEqual(TEXT("ONCE IT LANDS ONE IMP STANDS"), Imps.Num(), 1))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("within a metre of the aimed point (%.0f cm)"),
							 FVector::Dist2D(Imps[0]->GetActorLocation(), Aimed)),
			 FVector::Dist2D(Imps[0]->GetActorLocation(), Aimed) < Metre);
	TestTrue(FString::Printf(TEXT("THE ENEMY 1.4 M FROM THE POINT IS HURT BY THE BURST (%.1f)"), AtThePoint.Lost()),
			 AtThePoint.Lost() > 0.0f);
	TestEqual(TEXT("the burst struck one enemy"), Summon->StruckAsItRose, 1);
	TestEqual(TEXT("the enemy 5 m from the point, beyond the 3 m burst, is not"), AwayFromThePoint.Lost(), 0.0f);
	TestEqual(TEXT("nor the enemy 1 m from the caster"), ByTheCaster.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownImpReachTest,
	"Cataclysm.ThrownImp.AnAimEighteenMetresOutIsHeldToTwelveAndTheBurstIsTheRowsFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two casters 60 m apart. The first carries the lines with the row's 80% and aims 18 m east: the imp lands 12 m out, the
 * line's reach and no further. The second carries the same throw with 160% and aims 10 m out. An enemy half a metre past
 * each landing is hurt, and the second loses twice what the first loses, within a hundredth: the burst is the figure
 * the line states, priced the same way for both.
 */
bool FCataclysmThrownImpReachTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector Apart(0.0f, 60.0f * Metre, 0.0f);
	FCreature Eighty(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature Doubled(World, Apart, ECataclysmTeam::Players);
	FCreature PastTwelve(World, FVector(12.5f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature PastTen(World, Apart + FVector(10.5f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(Eighty.System, {{UCataclysmSummonSkill::SummonThrownMetresStat, 12.0f, SummonImpRowTags},
						  {UCataclysmSummonSkill::SummonArrivalDamagePercentStat, 80.0f, SummonImpRowTags}});
	Carry(Doubled.System, {{UCataclysmSummonSkill::SummonThrownMetresStat, 12.0f, SummonImpRowTags},
						   {UCataclysmSummonSkill::SummonArrivalDamagePercentStat, 160.0f, SummonImpRowTags}});
	UCataclysmSummonSkill* First = Grant<UCataclysmSummonSkill>(
		Eighty.System, Eighty.Actor, ECataclysmAbilitySlot::Special, SummonImpCell, SummonImpTags, TEXT("Summon Imp"));
	UCataclysmSummonSkill* Second = Grant<UCataclysmSummonSkill>(
		Doubled.System, Doubled.Actor, ECataclysmAbilitySlot::Special, SummonImpCell, SummonImpTags, TEXT("Summon Imp"));
	if (!TestTrue(TEXT("set-up: both summons are granted"), First && Second))
	{
		return false;
	}
	First->DamagePercentOverride = -1.0f;
	Second->DamagePercentOverride = -1.0f;

	if (!TestTrue(TEXT("set-up: both were used"),
				  UseAimedAt(Eighty.System, First, FVector(18.0f * Metre, 0.0f, 0.0f))
					  && UseAimedAt(Doubled.System, Second, Apart + FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	FlyOut(First->LastThrownSummon.Get());
	FlyOut(Second->LastThrownSummon.Get());

	const TArray<ACataclysmMinion*> Imps = ImpsOf(First);
	if (!TestEqual(TEXT("the first imp stands"), Imps.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("AIMED 18 M OUT, IT LANDS AT THE LINE'S 12 M"),
			  static_cast<float>(FVector::Dist2D(Imps[0]->GetActorLocation(), Eighty.Where())), 12.0f * Metre, 50.0f);
	const float AtEighty = PastTwelve.Lost();
	const float AtDoubled = PastTen.Lost();
	if (!TestTrue(FString::Printf(TEXT("both enemies past a landing are hurt (%.1f and %.1f)"), AtEighty, AtDoubled),
				  AtEighty > 0.0f && AtDoubled > 0.0f))
	{
		return false;
	}
	TestEqual(FString::Printf(TEXT("THE 160%% BURST TAKES TWICE WHAT THE 80%% BURST TAKES (%.1f against %.1f)"), AtDoubled,
							  AtEighty),
			  AtDoubled / AtEighty, 2.0f, 0.02f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownImpControlTest,
	"Cataclysm.ThrownImp.WithoutTheLinesTheImpRisesAtTheCasterAndStrikesNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL: Summon Imp with no line, aimed 10 m east, throws nothing. Its imp rises at once, within a metre of the
 * caster, and its raise strikes nothing: the enemy 1.5 m from the caster, inside the row's own 3 m radius, is unhurt.
 */
bool FCataclysmThrownImpControlTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Caster(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature Near(World, FVector(1.5f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmSummonSkill* Summon = Grant<UCataclysmSummonSkill>(
		Caster.System, Caster.Actor, ECataclysmAbilitySlot::Special, SummonImpCell, SummonImpTags, TEXT("Summon Imp"));
	if (!TestNotNull(TEXT("set-up: Summon Imp is granted"), Summon))
	{
		return false;
	}
	Summon->DamagePercentOverride = -1.0f;
	if (!TestTrue(TEXT("set-up: Summon Imp was used"),
				  UseAimedAt(Caster.System, Summon, FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}

	TestFalse(TEXT("control: nothing is thrown"), Summon->LastThrownSummon.IsValid());
	TestEqual(TEXT("control: no use was thrown"), Summon->SummonsThrown, 0);
	const TArray<ACataclysmMinion*> Imps = ImpsOf(Summon);
	if (!TestEqual(TEXT("control: one imp has risen at once"), Imps.Num(), 1))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("control: within a metre of the caster (%.0f cm)"),
							 FVector::Dist2D(Imps[0]->GetActorLocation(), Caster.Where())),
			 FVector::Dist2D(Imps[0]->GetActorLocation(), Caster.Where()) < Metre);
	TestEqual(TEXT("control: the raise struck nothing"), Summon->StruckAsItRose, 0);
	TestEqual(TEXT("control: the enemy 1.5 m off is unhurt"), Near.Lost(), 0.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Snare Line is worn (WAR-WHP-S-2)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWornSnareFollowsTest,
	"Cataclysm.WornSnare.ThePressPutsTheTrapOnThePlayerAndItLashesFromWhereThePlayerHasWalked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, a press of Snare Line places one trap, worn, on the player. The player then stands 6 m east. The enemy
 * 2.5 m beyond the player's new place, 8.5 m from where the press was made and so far outside 4 m of it, sets the trap
 * off: the trap stands where the player stands, and the enemy is dragged to within 1.5 m of the player and pinned
 * there for the row's 3 seconds (ruled Q4).
 */
bool FCataclysmWornSnareFollowsTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	Carry(Player.System, {{UCataclysmSkillTemplate::TrapWornRearmSecondsStat, 3.0f, SnareLineRowTags}});
	UCataclysmStrikeSkill* Snare = Player.GrantSnareLine();
	if (!TestNotNull(TEXT("set-up: Snare Line is granted"), Snare))
	{
		return false;
	}
	TestEqual(TEXT("set-up: the line gives Snare Line 3 seconds"), Snare->TrapWornRearmSeconds(), 3.0f, 0.001f);
	if (!TestTrue(TEXT("set-up: Snare Line was used"), UseAimedAt(Player.System, Snare, Player.East(6.0f))))
	{
		return false;
	}
	const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(Player.Character);
	if (!TestEqual(TEXT("the press placed one trap"), Placed.Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Trap = Placed[0];
	TestTrue(TEXT("IT IS WORN"), Trap->IsWorn());

	Player.Character->SetActorLocation(Player.East(6.0f), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	ACataclysmEnemyCharacter* Enemy = StillEnemyAt(World, Player.East(2.5f));
	if (!TestNotNull(TEXT("set-up: an enemy 2.5 m beyond the player's new place"), Enemy))
	{
		return false;
	}
	Trap->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("ARMED, ITS STEP SETS IT OFF FROM WHERE THE PLAYER STANDS NOW"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("the trap stands where the player stands (%.0f cm apart)"),
							 FVector::Dist2D(Trap->GetActorLocation(), Player.Character->GetActorLocation())),
			 FVector::Dist2D(Trap->GetActorLocation(), Player.Character->GetActorLocation()) < 1.0f);
	TestTrue(TEXT("set off by that enemy"), Trap->SkillTrapTriggeringEnemy.Get() == Enemy);
	const float Dragged = FVector::Dist2D(Enemy->GetActorLocation(), Player.Character->GetActorLocation());
	TestTrue(FString::Printf(TEXT("THE ENEMY IS DRAGGED FROM 2.5 M TO WITHIN 1.5 M OF THE PLAYER (%.0f cm)"), Dragged),
			 Dragged < 1.5f * Metre);
	TestTrue(TEXT("and pinned"), UCataclysmSkillEffects::IsPinned(Enemy));
	TestEqual(TEXT("for 3 seconds"), PinSecondsLeft(Enemy), 3.0f, 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWornSnareRearmsTest,
	"Cataclysm.WornSnare.ItLashesOnceEveryThreeSecondsAndIsNotUsedUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Snare Line trap worn with 3 seconds. Armed, it lashes the enemy 2 m east and is NOT used up: it still stands, and it
 * is no longer armed. That enemy is then taken 30 m away and a second enemy stands 3 m west of the player: a step at once
 * lashes nothing and the second enemy is not pinned. After 3.2 seconds of the world's clock the trap has armed again and
 * lashed the second enemy, which is pinned: two lashes in all.
 */
bool FCataclysmWornSnareRearmsTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	ACataclysmMinion* Trap =
		ACataclysmMinion::PlaceRowTrap(Player.Character, SnareLineRow(), Player.Character->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: Snare Line's trap"), Trap))
	{
		return false;
	}
	Trap->WearOn(Player.Character, 3.0f);
	TestTrue(TEXT("set-up: it is worn"), Trap->IsWorn());
	ACataclysmEnemyCharacter* First = StillEnemyAt(World, Player.East(2.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 2 m east"), First))
	{
		return false;
	}

	Trap->BeginSkillTrapArming(0.0f);
	if (!TestTrue(TEXT("armed, its step sets it off"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestTrue(TEXT("it lashed the first enemy"), Trap->SkillTrapTriggeringEnemy.Get() == First);
	TestFalse(TEXT("IT IS NOT USED UP"), IsSpent(Trap));
	TestFalse(TEXT("and it is not armed"), Trap->bSkillTrapArmed);

	First->SetActorLocation(Player.East(30.0f), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	ACataclysmEnemyCharacter* Second = StillEnemyAt(World, Player.East(-3.0f));
	if (!TestNotNull(TEXT("set-up: a second enemy 3 m west"), Second))
	{
		return false;
	}
	TestFalse(TEXT("A STEP AT ONCE LASHES NOTHING"), Trap->StepSkillTrap());
	TestFalse(TEXT("and the second enemy is not pinned"), UCataclysmSkillEffects::IsPinned(Second));

	Wait(World, 3.2f);
	if (!TestFalse(TEXT("set-up: the trap still stands after 3.2 seconds"), IsSpent(Trap)))
	{
		return false;
	}
	TestEqual(TEXT("AFTER 3 SECONDS IT HAS LASHED AGAIN: two lashes in all"), Trap->SkillTrapTriggersMade, 2);
	TestTrue(TEXT("at the second enemy"), Trap->SkillTrapTriggeringEnemy.Get() == Second);
	TestTrue(TEXT("which is pinned"), UCataclysmSkillEffects::IsPinned(Second));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWornSnareEveryFrameTest,
	"Cataclysm.WornSnare.ItIsWithThePlayerInTheNextFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A worn trap is where the player is in the frame after the player has moved, and not at its next step, which comes four
 * times a second. The player stands 3 m east, and one frame of 0.02 seconds passes. CONTROL: a trap nobody wears stays.
 */
bool FCataclysmWornSnareEveryFrameTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	const FVector Start = Player.Character->GetActorLocation();
	ACataclysmMinion* Worn = ACataclysmMinion::PlaceRowTrap(Player.Character, SnareLineRow(), Start);
	ACataclysmMinion* Placed = ACataclysmMinion::PlaceRowTrap(Player.Character, SnareLineRow(), Start);
	if (!TestTrue(TEXT("set-up: two traps"), Worn && Placed))
	{
		return false;
	}
	Worn->WearOn(Player.Character, 3.0f);
	Player.Character->SetActorLocation(Player.East(3.0f), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	World->Tick(LEVELTICK_All, 0.02f);
	const float Behind = FVector::Dist2D(Worn->GetActorLocation(), Player.Character->GetActorLocation());
	TestTrue(FString::Printf(TEXT("ONE FRAME ON, THE WORN TRAP IS ON THE PLAYER (%.0f cm apart)"), Behind), Behind < 1.0f);
	TestTrue(TEXT("control: the placed trap has not moved"), FVector::Dist2D(Placed->GetActorLocation(), Start) < 50.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWornSnareReplacedTest,
	"Cataclysm.WornSnare.ANewPressTakesOffTheTrapAlreadyWorn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled Q3: with the line, a second press of Snare Line 2.2 seconds after the first takes off the trap the first put on.
 * After it the player has one trap, it is worn, and it is not the first.
 */
bool FCataclysmWornSnareReplacedTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	Carry(Player.System, {{UCataclysmSkillTemplate::TrapWornRearmSecondsStat, 3.0f, SnareLineRowTags}});
	UCataclysmStrikeSkill* Snare = Player.GrantSnareLine();
	if (!TestNotNull(TEXT("set-up: Snare Line is granted"), Snare)
		|| !TestTrue(TEXT("set-up: the first press"), UseAimedAt(Player.System, Snare, Player.East(6.0f))))
	{
		return false;
	}
	const TArray<ACataclysmMinion*> AfterFirst = ACataclysmMinion::SkillTrapsOf(Player.Character);
	if (!TestEqual(TEXT("set-up: the first press placed one trap"), AfterFirst.Num(), 1))
	{
		return false;
	}
	const ACataclysmMinion* FirstTrap = AfterFirst[0];

	Wait(World, 2.2f);
	if (!TestTrue(TEXT("set-up: the second press"), UseAimedAt(Player.System, Snare, Player.East(6.0f))))
	{
		return false;
	}
	TestTrue(TEXT("THE FIRST TRAP IS TAKEN OFF"), IsSpent(FirstTrap));
	TArray<ACataclysmMinion*> Standing = ACataclysmMinion::SkillTrapsOf(Player.Character);
	Standing.RemoveAll([](const ACataclysmMinion* Each) { return IsSpent(Each); });
	if (!TestEqual(TEXT("one trap stands"), Standing.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("and it is worn"), Standing[0]->IsWorn());
	TestTrue(TEXT("and it is the second"), Standing[0] != FirstTrap);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmWornSnareControlTest,
	"Cataclysm.WornSnare.WithoutTheLineTheTrapStaysWhereItWasPlacedAndIsUsedUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL: a press of Snare Line with no line places a trap that is not worn. The player then stands 6 m east, and
 * the trap is still where the press was made, within half a metre. Armed, it lashes the enemy 2 m from it and is used up.
 */
bool FCataclysmWornSnareControlTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Snare = Player.GrantSnareLine();
	const FVector PressedAt = Player.Character->GetActorLocation();
	if (!TestNotNull(TEXT("set-up: Snare Line is granted"), Snare)
		|| !TestTrue(TEXT("set-up: Snare Line was used"), UseAimedAt(Player.System, Snare, Player.East(6.0f))))
	{
		return false;
	}
	const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(Player.Character);
	if (!TestEqual(TEXT("set-up: the press placed one trap"), Placed.Num(), 1))
	{
		return false;
	}
	ACataclysmMinion* Trap = Placed[0];
	TestFalse(TEXT("control: it is not worn"), Trap->IsWorn());

	Player.Character->SetActorLocation(Player.East(6.0f), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	ACataclysmEnemyCharacter* Enemy = StillEnemyAt(World, PressedAt + FVector(0.0f, 2.0f * Metre, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 2 m from where the press was made"), Enemy))
	{
		return false;
	}
	Trap->BeginSkillTrapArming(0.0f);
	const FVector TrapPlace = Trap->GetActorLocation();
	TestTrue(FString::Printf(TEXT("control: the trap stays where the press was made (%.0f cm off)"),
							 FVector::Dist2D(TrapPlace, PressedAt)),
			 FVector::Dist2D(TrapPlace, PressedAt) < 0.5f * Metre);
	if (!TestTrue(TEXT("control: armed, its step sets it off"), Trap->StepSkillTrap()))
	{
		return false;
	}
	TestTrue(TEXT("control: it lashed that enemy"), UCataclysmSkillEffects::IsPinned(Enemy));
	TestTrue(TEXT("control: and it is used up"), IsSpent(Trap));
	return true;
}

// ---------------------------------------------------------------------------
// Reaping Hour is cast on the aimed enemy (DTH-DAG-U-1)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReapingAtAnEnemyTest,
	"Cataclysm.ReapingAtAnEnemy.TheShadowsStrikeEightMetresRoundTheAimedEnemyAndNotRoundThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Reaping Hour aimed at an enemy 15 m east is centred on it (ruled Q6: the enemy nearest the aimed point,
 * not the enemy nearest the player). That enemy, and the one 5 m from it, are struck and Weakened at the row's 40. The
 * enemy 3 m from the player, 12 m from the aimed enemy, is not: the 8 m circle is round the aimed enemy.
 */
bool FCataclysmReapingAtAnEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature User(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature Aimed(World, FVector(15.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature BesideIt(World, FVector(15.0f * Metre, 5.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature ByTheUser(World, FVector(3.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(User.System, {{UCataclysmStrikeSkill::StrikeCastOnAimedEnemyMetresStat, 20.0f, ReapingHourRowTags}});
	UCataclysmStrikeSkill* Reaping = Grant<UCataclysmStrikeSkill>(
		User.System, User.Actor, ECataclysmAbilitySlot::Ultimate, ReapingHourCell, ReapingHourTags,
		TEXT("Reaping Hour"));
	if (!TestNotNull(TEXT("set-up: Reaping Hour is granted"), Reaping))
	{
		return false;
	}
	Reaping->DamagePercentOverride = 350.0f;
	TestEqual(TEXT("set-up: the line gives it 20 m"), Reaping->CastOnAimedEnemyCm(), 20.0f * Metre, 0.01f);
	if (!TestTrue(TEXT("set-up: Reaping Hour was used"), UseAimedAt(User.System, Reaping, Aimed.Where())))
	{
		return false;
	}
	Wait(World, 1.5f);

	TestTrue(TEXT("IT IS CENTRED ON AN ENEMY"), Reaping->bCentredOnAnEnemy);
	TestTrue(TEXT("on the enemy at the aimed point"), Reaping->LastEnemyCastOn.Get() == Aimed.Actor);
	TestTrue(FString::Printf(TEXT("THAT ENEMY IS STRUCK (%.1f)"), Aimed.Lost()), Aimed.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("AND THE ONE 5 M FROM IT (%.1f)"), BesideIt.Lost()), BesideIt.Lost() > 0.0f);
	TestEqual(TEXT("which is Weakened at the row's 40"),
			  UCataclysmSkillEffects::StatedStrengthOn(BesideIt.Actor, UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"))),
			  40.0f, 0.01f);
	TestEqual(TEXT("THE ENEMY 3 M FROM THE PLAYER, 12 M FROM THE AIMED ONE, IS NOT"), ByTheUser.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReapingAtNoEnemyTest,
	"Cataclysm.ReapingAtAnEnemy.WithNoEnemyWithinTwentyMetresItStrikesRoundThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Ruled Q5: with the line and no enemy within 20 m, Reaping Hour aimed at the enemy 25 m away is not centred on it. It
 * strikes round the player, as it does unworn: it swings, it is centred on no enemy, and the enemy 25 m away is unhurt.
 */
bool FCataclysmReapingAtNoEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature User(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature FarAway(World, FVector(25.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	Carry(User.System, {{UCataclysmStrikeSkill::StrikeCastOnAimedEnemyMetresStat, 20.0f, ReapingHourRowTags}});
	UCataclysmStrikeSkill* Reaping = Grant<UCataclysmStrikeSkill>(
		User.System, User.Actor, ECataclysmAbilitySlot::Ultimate, ReapingHourCell, ReapingHourTags,
		TEXT("Reaping Hour"));
	if (!TestNotNull(TEXT("set-up: Reaping Hour is granted"), Reaping))
	{
		return false;
	}
	Reaping->DamagePercentOverride = 350.0f;
	if (!TestTrue(TEXT("set-up: Reaping Hour was used"), UseAimedAt(User.System, Reaping, FarAway.Where())))
	{
		return false;
	}
	Wait(World, 1.5f);

	TestTrue(TEXT("it swung"), Reaping->SwingsMade > 0);
	TestFalse(TEXT("IT IS CENTRED ON NO ENEMY"), Reaping->bCentredOnAnEnemy);
	TestFalse(TEXT("and names none"), Reaping->LastEnemyCastOn.IsValid());
	TestEqual(TEXT("the enemy 25 m away is unhurt"), FarAway.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReapingAtAnEnemyControlTest,
	"Cataclysm.ReapingAtAnEnemy.WithoutTheLineTheShadowsStrikeRoundThePlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL: Reaping Hour with no line, aimed at the enemy 15 m east, strikes round the player: the enemy 3 m from the
 * player is struck, and the aimed enemy and the one 5 m from it are not.
 */
bool FCataclysmReapingAtAnEnemyControlTest::RunTest(const FString&)
{
	using namespace CataclysmImpSnareReapingTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature User(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature Aimed(World, FVector(15.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature BesideIt(World, FVector(15.0f * Metre, 5.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature ByTheUser(World, FVector(3.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmStrikeSkill* Reaping = Grant<UCataclysmStrikeSkill>(
		User.System, User.Actor, ECataclysmAbilitySlot::Ultimate, ReapingHourCell, ReapingHourTags,
		TEXT("Reaping Hour"));
	if (!TestNotNull(TEXT("set-up: Reaping Hour is granted"), Reaping))
	{
		return false;
	}
	Reaping->DamagePercentOverride = 350.0f;
	if (!TestTrue(TEXT("set-up: Reaping Hour was used"), UseAimedAt(User.System, Reaping, Aimed.Where())))
	{
		return false;
	}
	Wait(World, 1.5f);

	TestFalse(TEXT("control: it is centred on no enemy"), Reaping->bCentredOnAnEnemy);
	TestTrue(FString::Printf(TEXT("control: the enemy 3 m from the player is struck (%.1f)"), ByTheUser.Lost()),
			 ByTheUser.Lost() > 0.0f);
	TestEqual(TEXT("control: the aimed enemy 15 m away is not"), Aimed.Lost(), 0.0f);
	TestEqual(TEXT("control: nor the one 5 m from it"), BesideIt.Lost(), 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
