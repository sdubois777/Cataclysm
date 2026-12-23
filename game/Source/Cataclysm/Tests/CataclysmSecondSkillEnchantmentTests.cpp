// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmContagion.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The second batch of skill enchantments for skills that had none an item could roll (2026-12-21):
 *
 * - DEM-SW-P-1, "While Ashen Edge lasts, every third hit you land on a burning enemy consumes its fire for 50% more
 *   damage". `buff_third_burning_hit_consumes_more_percent`.
 * - DEM-WND-P-6, "Each burn tick on a hexed enemy splashes 20% of its damage to enemies within 3 meters".
 *   `debuff_burn_ticks_splash_percent`.
 * - WAR-GAX-P-1, "Casting Blood Frenzy rolls 100% bleed chance on every enemy within 15 metres". A
 *   `roll_skill_ailments` row on `skill_use`; no stat of its own.
 * - DTH-SW-P-4, "While Cold Blood lasts your kills give no Fervour; instead each adds 1 second to Cold Blood, up to 12
 *   seconds". `buff_kills_add_seconds_not_fervour`.
 * - DTH-GAX-U-3, "Exhume raises 2 Bone Reapers for the Fervour of one, each with 40% less health and damage".
 *   `shape_count`, `summon_health_and_damage` and `summon_reserve_shared_with`.
 * - DTH-SPR-P-4, "When Grim Reach ends, your grip slides back: for 5 seconds your attacks reach 2 meters less and are 40%
 *   faster". `buff_end_quick_short_grip_seconds`.
 *
 * All under `Cataclysm.SecondSkillEnchantment.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row
 * is scoped by the skill's three tags, as the workbook's row will be. The helpers are
 * `CataclysmFirstSkillEnchantmentTests.cpp`'s, in a namespace of this file's own, since a unity build joins .cpp files.
 */
namespace CataclysmSecondSkillEnchantmentTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Ashen Edge, the Demonic Sword's support, verbatim. */
	constexpr const TCHAR* AshenEdgeCell = TEXT("Duration=10; ConsumeRadius=4");
	constexpr const TCHAR* AshenEdgeTags = TEXT("Item.Weapon.Sword, Element.Demonic, Type.Buff, Keyword.Consume, "
												"Keyword.DoT.Burn, Type.AOE.PointBlank, Slot.Support");
	constexpr const TCHAR* AshenEdgeRowTags = TEXT("Item.Weapon.Sword, Element.Demonic, Slot.Support");

	/** Hex of Cinders, the Demonic Wand's support, verbatim. */
	constexpr const TCHAR* HexCell =
		TEXT("Range=12; MaxTargets=1; EffectDuration=6; Effect=Shred; SpreadWhen=Burning; SpreadRadius=4");
	constexpr const TCHAR* HexTags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.Spell, Type.Debuff, "
										  "Stat.Defense.Resist, Keyword.DoT.Burn, Type.Ranged, Slot.Support");
	constexpr const TCHAR* HexRowTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Support");

	/** Malefice, the Demonic Wand's heavy, verbatim: it copies what the hexed enemy carries. */
	constexpr const TCHAR* MaleficeCell = TEXT("Range=14; Radius=1; Speed=2600; Burn=1; SpreadCurses=2");
	constexpr const TCHAR* MaleficeTags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.Spell, Type.Projectile, "
											   "Type.Debuff, Keyword.DoT.Burn, Type.Ranged, Slot.Heavy");

	/** Blood Frenzy, the War Greataxe's support, verbatim. */
	constexpr const TCHAR* BloodFrenzyCell = TEXT("Duration=10; Radius=15; MoreDamagePer=5; ScalingSource=Bleeding");
	constexpr const TCHAR* BloodFrenzyTags = TEXT("Item.Weapon.Greataxe, Element.War, Stat.Offense.Global, "
												  "Keyword.DoT.Bleed, Type.Buff, Slot.Support");
	constexpr const TCHAR* BloodFrenzyRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Support");

	/** Cold Blood, the Death Sword's support, verbatim. */
	constexpr const TCHAR* ColdBloodCell = TEXT("Duration=6; MoreDamagePer=0.25; ScalingSource=Fervour; HoldsFervour=1");
	constexpr const TCHAR* ColdBloodTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Buff, Stat.Offense.Global, "
												"Stat.Resource.ClassResource, Slot.Support");
	constexpr const TCHAR* ColdBloodRowTags = TEXT("Item.Weapon.Sword, Element.Death, Slot.Support");

	/** Exhume, the Death Greataxe's ultimate, verbatim, and its 400%. */
	constexpr const TCHAR* ExhumeCell =
		TEXT("Range=4; Radius=2.5; MaxTargets=1; Count=1; Minions=BoneReaper:1; FervourReserve=15; Permanent=1");
	constexpr const TCHAR* ExhumeTags =
		TEXT("Item.Weapon.Greataxe, Element.Death, Type.Strike, Type.Melee, Type.Minion, Type.Summon, Keyword.Summon, "
			 "Stat.Resource.ClassResource, Slot.Ultimate");
	constexpr const TCHAR* ExhumeRowTags = TEXT("Item.Weapon.Greataxe, Element.Death, Slot.Ultimate");

	/** Grim Reach, the Death Spear's support, verbatim. */
	constexpr const TCHAR* GrimReachCell =
		TEXT("Duration=10; MeleeReachMetres=3; Effect=Cripple; EffectMagnitude=30; EffectDuration=4; EveryBlow=1");
	constexpr const TCHAR* GrimReachTags = TEXT("Item.Weapon.Spear, Element.Death, Type.Buff, Stat.Offense.Range, "
												"Type.Debuff, Trigger.OnHit, Keyword.CC, Slot.Support");
	constexpr const TCHAR* GrimReachRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Support");

	/** One line of a worn enchantment, scoped by a tag cell, or by nothing. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags = TEXT("");
		ECataclysmStatBucket Bucket = ECataclysmStatBucket::Flat;
	};

	FCataclysmStatModifier LineOf(const FRow& Row)
	{
		FCataclysmStatModifier Line;
		Line.Bucket = Row.Bucket;
		Line.Source = ECataclysmModifierSource::Enchantment;
		Line.Value = Row.Value;
		Line.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
		return Line;
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	void Set(const AActor* Who, const FGameplayAttribute& Attribute, float Value)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
	}

	float Read(const AActor* Who, const FGameplayAttribute& Attribute)
	{
		const UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System ? System->GetNumericAttribute(Attribute) : -1.0f;
	}

	/**
	 * A character on `Team`'s side at `Where`, facing +X, with no defence of any kind, 100 attack damage for a user, mana
	 * and 150 Fervour. ITS BRAIN'S TIMER STOPPED, so no blow lands that no skill dealt.
	 */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		UAbilitySystemComponent* System = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
		Made->SetHealth(Health);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
		if (const AController* Brain = Made->GetController())
		{
			World->GetTimerManager().ClearAllTimersForObject(Brain);
		}
		Set(Made, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Set(Made, UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Set(Made, UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), 0.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Set(Made, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
		{
			System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Made));
		}
		Set(Made, UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Set(Made, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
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

	/** A possessed player character at the origin, its ability system on its player state, as the game wires one. */
	ACataclysmPlayerCharacter* PlayerIn(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Player =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!State || !Controller || !Player)
		{
			return nullptr;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(Player);
		return SystemOf(Player) ? Player : nullptr;
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		return Read(Actor, UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
			- Read(Actor, UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	float FervourOf(const AActor* Actor)
	{
		return Read(Actor, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
	}

	/** Every row in `Rows` on a creature, at once, since setting the inputs replaces what was set before. No base. */
	void Wear(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FRow& Row : Rows)
			{
				Inputs.FindOrAdd(FName(Row.Stat)).Modifiers.Add(LineOf(Row));
			}
			System->SetStatInputs(MoveTemp(Inputs));
		}
	}

	/**
	 * The same on a player, AS LINES THE GEAR REFRESH GATHERS (`AddSkillBuffStatLine`), as `Cataclysm.ThrownSmoke.`'s
	 * are: Grim Reach's end lays two lines, which refreshes the whole stat line and erases rows set as inputs. In play the
	 * row is an enchantment on worn gear, which the refresh gathers too; no item can carry it until its workbook row is
	 * written.
	 */
	void WearOnAPlayer(const AActor* Who, std::initializer_list<FRow> Rows)
	{
		if (UCataclysmAbilitySystemComponent* System = SystemOf(Who))
		{
			for (const FRow& Row : Rows)
			{
				System->AddSkillBuffStatLine(FName(Row.Stat), LineOf(Row));
			}
		}
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent = -1.0f)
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
			// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`); the cost is not what these tests are about.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Use `Skill` with its mana paid for and no cooldown standing in the way, so a second use is not refused. */
	bool UseAfresh(AActor* Who, const UGameplayAbility* Skill, ECataclysmAbilitySlot Slot)
	{
		Set(Who, UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		Set(Who, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		UCataclysmSkillEffects::RemoveEffectsGranting(Who, UCataclysmSkillSlots::CooldownTag(Slot));
		return Use(Who, Skill);
	}

	/** Use `Skill` aimed at `Point`, through an `ATargetPoint` set as its `ClickedTarget`. */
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

	/** Set `Target` alight, as a skill whose own sentence says it burns does. */
	bool SetAlight(AActor* User, AActor* Target)
	{
		return UCataclysmSkillEffects::ApplyBurn(User, Target, 100.0f, /*bScalesWithInstigator=*/true,
												 /*bBurnIsDesigned=*/true);
	}

	bool Burns(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillEffects::BurnTag());
	}

	bool Bleeds(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmDebuffs::BleedTag());
	}
}

// ==========================================================================
// Ashen Edge: DEM-SW-P-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAshenEdgeThirdHitTest,
	"Cataclysm.SecondSkillEnchantment.EveryThirdHitOnABurningEnemyWhileAshenEdgeLastsConsumesItsFireForHalfMoreDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy A 2 m along +X, B 2 m beyond it, and C 10 m to the side. A and C burn. The user swings at A, strikes C, and
 * swings at A again: the third hit on a burning enemy. LANE 0, with the row: it deals half more than the first, A's fire
 * is out, and B, within Ashen Edge's 4 m of A, is alight; C still burns. A fourth swing, at A which no longer burns, deals
 * what the first did and is not counted; nor are a tick and a retaliation on C, which are not such hits. LANE 1, CONTROL,
 * no row: the third hit deals what the first did, A still burns and B does not.
 *
 * FOUR MORE LANES, all with the row, A set alight before each hit: the third deals half more and leaves no fire. A swing
 * that puts the fire out itself before it lands, as Quench does, and one at A when it does not burn counts nothing. The
 * user's Imp, and an enemy the user has taken, under the Ritualist's Conduit keystone, which makes their hits the user's.
 * CONTROL, the Imp without Conduit: its three blows deal the same, none is counted and A burns on.
 */
bool FCataclysmAshenEdgeThirdHitTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* B = EnemyAt(World, Origin + FVector(4.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(0.0f, 10.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && A && B && C))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, {{UCataclysmSelfBuffSkill::BuffThirdBurningHitConsumesStat, 50.0f, AshenEdgeRowTags}});
		}
		UCataclysmSelfBuffSkill* Edge = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, AshenEdgeCell, AshenEdgeTags, TEXT("Ashen Edge"));
		UCataclysmStrikeSkill* Swing = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, TEXT("Radius=3; Angle=60; MaxTargets=1"), TEXT("Type.Melee, Slot.Heavy"),
			TEXT("A swing"), 100.0f);
		if (!TestTrue(TEXT("set-up: two skills"), Edge && Swing)
			|| !TestTrue(TEXT("set-up: Ashen Edge goes up"), Use(User, Edge) && Edge->IsActive())
			|| !TestTrue(TEXT("set-up: A and C burn"), SetAlight(User, A) && SetAlight(User, C) && Burns(A) && Burns(C))
			|| !TestFalse(TEXT("set-up: and B does not"), Burns(B)))
		{
			return false;
		}
		const auto SwingAtA = [&]()
		{
			const float Before = LostBy(A);
			TestEqual(TEXT("set-up: the swing strikes one"), Swing->SwingOnce(), 1);
			return LostBy(A) - Before;
		};

		const float First = SwingAtA();
		const float Second = UCataclysmSkillEffects::ApplyHit(User, C, 100.0f);
		// NEITHER OF THESE IS A HIT THE ROW COUNTS, or the next would be the fourth and fifth and deal its plain damage.
		FCataclysmHitDelivery Tick;
		Tick.bIsDamageOverTime = true;
		UCataclysmSkillEffects::ApplyHit(User, C, 1.0f, FGameplayTagContainer(), Tick);
		FCataclysmHitDelivery Answer;
		Answer.bIsRetaliation = true;
		UCataclysmSkillEffects::ApplyHit(User, C, 1.0f, FGameplayTagContainer(), Answer);
		TestEqual(TEXT("two hits on burning enemies are counted, whichever enemies they are"), Edge->BurningHitsCounted,
				  bRow ? 2 : 0);
		const float Third = SwingAtA();
		const bool bAStillBurns = Burns(A);
		const bool bBAlight = Burns(B);
		const float Fourth = SwingAtA();
		AddInfo(FString::Printf(TEXT("ASHEN EDGE lane %d: hits %.1f, %.1f, %.1f, %.1f; A burns %d, B burns %d, C burns %d; "
									 "fires consumed %d, lit %d"),
								Lane, First, Second, Third, Fourth, bAStillBurns, bBAlight, Burns(C),
								Edge->FiresConsumedByHits, Edge->LastConsumedFireLit));
		if (!TestTrue(TEXT("set-up: the hits land"), First > 0.0f && Second > 0.0f))
		{
			return false;
		}
		TestEqual(bRow ? TEXT("THE THIRD HIT ON A BURNING ENEMY DEALS 50% MORE")
					   : TEXT("control: without the row the third hit deals what the first did"),
				  Third / First, bRow ? 1.5f : 1.0f, 0.01f);
		TestEqual(bRow ? TEXT("AND CONSUMES ITS FIRE") : TEXT("control: and its fire burns on"), bAStillBurns, !bRow);
		TestEqual(bRow ? TEXT("which sets alight an enemy within Ashen Edge's 4 metres, as any fire consumed then does")
					   : TEXT("control: and nobody else is set alight"),
				  bBAlight, bRow);
		TestTrue(TEXT("the other burning enemy still burns"), Burns(C));
		TestEqual(TEXT("one fire is consumed"), Edge->FiresConsumedByHits, bRow ? 1 : 0);
		if (bRow)
		{
			TestEqual(TEXT("a hit on an enemy that does not burn deals its plain damage"), Fourth / First, 1.0f, 0.01f);
			TestEqual(TEXT("and is not counted"), Edge->BurningHitsCounted, 0);
		}
	}

	struct FStriker
	{
		const TCHAR* What;
		bool bQuenches;
		bool bTaken;
		bool bCounts;
	};
	const FStriker Strikers[] = {
		{TEXT("a swing that puts the fire out itself"), true, false, true},
		{TEXT("the user's Imp under Conduit"), false, false, true},
		{TEXT("an enemy the user has taken, under Conduit"), false, true, true},
		{TEXT("control: the user's Imp without Conduit"), false, false, false},
	};
	for (int32 Which = 0; Which < static_cast<int32>(UE_ARRAY_COUNT(Strikers)); ++Which)
	{
		const FStriker& Striker = Strikers[Which];
		const bool bConduit = Striker.bCounts && !Striker.bQuenches;
		const FVector Origin(0.0f, LaneApart * (2 + Which), 0.0f);
		const FVector Beside = Origin + FVector(1.0f * M, 1.0f * M, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && A))
		{
			return false;
		}
		Wear(User, {{UCataclysmSelfBuffSkill::BuffThirdBurningHitConsumesStat, 50.0f, AshenEdgeRowTags},
					{TEXT("minion_hits_count_as_yours"), bConduit ? 1.0f : 0.0f}});
		UCataclysmSelfBuffSkill* Edge = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, AshenEdgeCell, AshenEdgeTags, TEXT("Ashen Edge"));
		UCataclysmStrikeSkill* Quench = Grant<UCataclysmStrikeSkill>(
			User, ECataclysmAbilitySlot::Heavy, TEXT("Radius=3; Angle=60; MaxTargets=1; ConsumeBurn=1"),
			TEXT("Type.Melee, Slot.Heavy"), TEXT("A swing that puts fires out"), 100.0f);
		ACataclysmMinion* Imp = nullptr;
		ACataclysmEnemyCharacter* Taken = nullptr;
		if (Striker.bTaken)
		{
			Taken = EnemyAt(World, Beside);
			if (!TestTrue(TEXT("set-up: the user takes an enemy"), Taken && UCataclysmCommand::Subjugate(User, Taken)))
			{
				return false;
			}
			Taken->SetAttackDamage(100.0f);
		}
		else if (!Striker.bQuenches)
		{
			Imp = ACataclysmMinion::Spawn(User, Beside, /*Lifetime=*/600.0f, /*bBurns=*/false, TEXT("Imp"));
		}
		const AActor* Follower = Taken ? static_cast<const AActor*>(Taken) : static_cast<const AActor*>(Imp);
		if (!TestTrue(TEXT("set-up: Ashen Edge goes up, and somebody to strike"),
					  Edge && Quench && (Follower || Striker.bQuenches) && Use(User, Edge) && Edge->IsActive())
			|| !TestEqual(TEXT("set-up: whether the follower's blows count as the user's"),
						  UCataclysmCommand::BlowsCountAsTheCommanders(Follower), bConduit))
		{
			return false;
		}
		const auto Strike = [&]()
		{
			const float Before = LostBy(A);
			if (Taken)
			{
				UCataclysmSkillEffects::ApplyHit(Taken, A, 100.0f);
			}
			else if (Imp)
			{
				Imp->AttackTarget(A);
			}
			else
			{
				TestEqual(TEXT("set-up: the swing strikes one"), Quench->SwingOnce(), 1);
			}
			return LostBy(A) - Before;
		};
		const auto AlightThenStruck = [&]()
		{
			TestTrue(TEXT("set-up: the enemy burns"), (Burns(A) || SetAlight(User, A)) && Burns(A));
			return Strike();
		};

		const float First = AlightThenStruck();
		TestEqual(TEXT("whether the first hit left the fire burning"), Burns(A), !Striker.bQuenches);
		float OnNoFire = 0.0f;
		if (Striker.bQuenches)
		{
			OnNoFire = Strike();
			TestEqual(TEXT("A HIT THAT PUTS THE FIRE OUT ITSELF COUNTS, and the next, on no fire, does not"),
					  Edge->BurningHitsCounted, 1);
		}
		const float Second = AlightThenStruck();
		const int32 Counted = Edge->BurningHitsCounted;
		const float Third = AlightThenStruck();
		AddInfo(FString::Printf(TEXT("ASHEN EDGE, %s: hits %.2f, %.2f, %.2f, on no fire %.2f; counted %d before the third, "
									 "%d after; the enemy burns %d"),
								Striker.What, First, Second, Third, OnNoFire, Counted, Edge->BurningHitsCounted, Burns(A)));
		if (!TestTrue(TEXT("set-up: the hits land"), First > 0.0f && Second > 0.0f))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("OF THE FIRST TWO HITS ON A BURNING ENEMY, THIS MANY ARE COUNTED: %s"), Striker.What),
				  Counted, Striker.bCounts ? 2 : 0);
		TestEqual(*FString::Printf(TEXT("THE THIRD AGAINST THE FIRST: %s"), Striker.What), Third / First,
				  Striker.bCounts ? 1.5f : 1.0f, 0.01f);
		TestEqual(*FString::Printf(TEXT("whether the enemy burns after the third: %s"), Striker.What), Burns(A),
				  !Striker.bCounts);
		TestEqual(TEXT("and the count stands at nought"), Edge->BurningHitsCounted, 0);
	}
	return true;
}

// ==========================================================================
// Hex of Cinders: DEM-WND-P-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHexOfCindersSplashTest,
	"Cataclysm.SecondSkillEnchantment.EachBurnTickOnAnEnemyUnderHexOfCindersSplashesAFifthOfItWithinThreeMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 8 m along +X is hexed and then set alight; one stands 2 m from it and one 3.6 m. LANE 0, with the row: while
 * the hex lasts the near one loses a fifth of what the ticks take from the hexed one, and does not burn, and the far one
 * loses nothing. Once the hex's 6 seconds are over the hexed one is set alight again: it loses health, and the near one no
 * more. LANE 1, CONTROL, no row: neither of the others ever loses anything.
 */
bool FCataclysmHexOfCindersSplashTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector At = Origin + FVector(8.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Hexed = EnemyAt(World, At);
		ACataclysmEnemyCharacter* Near = EnemyAt(World, At + FVector(0.0f, 2.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Far = EnemyAt(World, At + FVector(0.0f, -3.6f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && Hexed && Near && Far))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, {{UCataclysmDebuffSkill::DebuffBurnTicksSplashPercentStat, 20.0f, HexRowTags}});
		}
		UCataclysmDebuffSkill* Hex = Grant<UCataclysmDebuffSkill>(
			User, ECataclysmAbilitySlot::Support, HexCell, HexTags, TEXT("Hex of Cinders"));
		if (!TestTrue(TEXT("set-up: the hex is laid"), UseAimedAt(User, Hex, At))
			|| !TestTrue(TEXT("set-up: on the enemy aimed at"), UCataclysmSkillEffects::HasTag(Hexed, Shred))
			|| !TestFalse(TEXT("set-up: and, since it does not burn, on nobody else"),
						  UCataclysmSkillEffects::HasTag(Near, Shred) || UCataclysmSkillEffects::HasTag(Far, Shred))
			|| !TestTrue(TEXT("set-up: it is set alight"), SetAlight(User, Hexed)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 2.2f);
		const float Ticked = LostBy(Hexed);
		const float Splashed = LostBy(Near);
		AddInfo(FString::Printf(TEXT("HEX OF CINDERS lane %d: the ticks took %.2f; the near enemy lost %.2f, the far %.2f"),
								Lane, Ticked, Splashed, LostBy(Far)));
		if (!TestTrue(TEXT("set-up: the burn has ticked"), Ticked > 0.0f))
		{
			return false;
		}
		TestEqual(bRow ? TEXT("AN ENEMY WITHIN 3 METRES LOSES A FIFTH OF WHAT THE TICKS TOOK")
					   : TEXT("control: without the row it loses nothing"),
				  Splashed / Ticked, bRow ? 0.2f : 0.0f, 0.005f);
		TestFalse(TEXT("which is not set alight"), Burns(Near));
		TestEqual(TEXT("and one 3.6 metres away loses nothing"), LostBy(Far), 0.0f, 0.01f);

		// AND ONLY WHILE THE HEX LASTS: six seconds after it was laid it has gone, and a fresh burn ticks on its own.
		CataclysmTestWorld::RunClock(World, 4.1f);
		if (!TestFalse(TEXT("set-up: the hex is over"), UCataclysmSkillEffects::HasTag(Hexed, Shred))
			|| !TestTrue(TEXT("set-up: and it is set alight again"), SetAlight(User, Hexed)))
		{
			return false;
		}
		const float TickedBefore = LostBy(Hexed);
		const float SplashedBefore = LostBy(Near);
		CataclysmTestWorld::RunClock(World, 2.2f);
		TestTrue(TEXT("set-up: the second burn has ticked"), LostBy(Hexed) > TickedBefore);
		TestEqual(TEXT("ONCE THE HEX IS OVER NO TICK SPLASHES"), LostBy(Near), SplashedBefore, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHexOfCindersCopySplashTest,
	"Cataclysm.SecondSkillEnchantment.ACopyOfHexOfCindersSplashesBurnTicksTooAndSoDoesAHexWhoseSkillIsGone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * HOW THE HEX CAME TO BE ON THE ENEMY THAT BURNS, one lane each (ruled 2026-12-21: "a copy of Hex of Cinders splashes too").
 * An enemy 8 m along +X is hexed. The one that is then set alight, the holder, has one enemy 2.5 m from it, which loses a
 * fifth of what the ticks take from the holder.
 *
 * LANE 0: Malefice copies the hexed enemy's curses to the two nearest others, 5 m and 7 m away; the first is the holder.
 * LANE 1: the hexed enemy dies and a passive passes what it carried to the only enemy within its 6 m, the holder.
 * LANE 2: the hexed enemy is the holder, and the hex was cast by a free start, as a gadget's cast is: its skill is removed
 * as its use ends. LANE 3, CONTROL: lane 0 without the row, where the copy is laid and nothing splashes.
 */
bool FCataclysmHexOfCindersCopySplashTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	enum class EWay : uint8 { Malefice, Passive, FreeStart };
	struct FLane
	{
		const TCHAR* What;
		EWay Way;
		bool bRow;
	};
	const FLane Lanes[] = {
		{TEXT("copied by Malefice"), EWay::Malefice, true},
		{TEXT("passed on by a passive at a death"), EWay::Passive, true},
		{TEXT("cast by a free start whose skill is gone"), EWay::FreeStart, true},
		{TEXT("CONTROL, copied by Malefice without the row"), EWay::Malefice, false},
	};
	FCataclysmWeaponSkill HexRow;
	if (!TestTrue(TEXT("set-up: Hex of Cinders is found by its row's key"),
				  UCataclysmTriggeredSkill::FindSkillRowNamed(FName(TEXT("Demonic_Wand_Support")), TEXT("Demonic"), HexRow)))
	{
		return false;
	}
	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const bool bCopied = This.Way != EWay::FreeStart;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector At = Origin + FVector(8.0f * M, 0.0f, 0.0f);
		const FVector HolderAt = bCopied ? At + FVector(0.0f, 5.0f * M, 0.0f) : At;
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Hexed = EnemyAt(World, At);
		ACataclysmEnemyCharacter* Holder = bCopied ? EnemyAt(World, HolderAt) : Hexed;
		// MALEFICE'S SECOND COPY GOES TO THIS ONE, nearer the hexed enemy than the one whose loss is measured.
		ACataclysmEnemyCharacter* Second =
			This.Way == EWay::Malefice ? EnemyAt(World, At + FVector(0.0f, -7.0f * M, 0.0f)) : nullptr;
		ACataclysmEnemyCharacter* Near = EnemyAt(World, HolderAt + FVector(0.0f, 2.5f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and its enemies"),
					  User && Hexed && Holder && Near && (Second || This.Way != EWay::Malefice)))
		{
			return false;
		}
		const FRow PassesOn = {UCataclysmContagion::DeathChanceStat, 50.0f};
		if (This.bRow)
		{
			Wear(User, {{UCataclysmDebuffSkill::DebuffBurnTicksSplashPercentStat, 20.0f, HexRowTags}, PassesOn});
		}
		else
		{
			Wear(User, {PassesOn});
		}

		// THE HEX, by a key's use or by a start that leaves no skill behind.
		const int32 HeldBefore = SystemOf(User)->GetActivatableAbilities().Num();
		if (bCopied)
		{
			UCataclysmDebuffSkill* Hex = Grant<UCataclysmDebuffSkill>(
				User, ECataclysmAbilitySlot::Support, HexCell, HexTags, TEXT("Hex of Cinders"));
			if (!TestTrue(TEXT("set-up: the hex is laid"), UseAimedAt(User, Hex, At)))
			{
				return false;
			}
		}
		else if (!TestTrue(TEXT("set-up: the hex is started free"), UCataclysmTriggeredSkill::Trigger(User, HexRow, At))
				 || !TestEqual(TEXT("set-up: and its skill has been taken away again"),
							   SystemOf(User)->GetActivatableAbilities().Num(), HeldBefore))
		{
			return false;
		}
		if (!TestTrue(TEXT("set-up: the enemy aimed at is hexed"), UCataclysmSkillEffects::HasTag(Hexed, Shred))
			|| !TestFalse(TEXT("set-up: and no other enemy yet"),
						  (bCopied && UCataclysmSkillEffects::HasTag(Holder, Shred))
							  || UCataclysmSkillEffects::HasTag(Near, Shred)))
		{
			return false;
		}

		// AND THE COPY.
		if (This.Way == EWay::Malefice)
		{
			UCataclysmProjectileSkill* Malefice = Grant<UCataclysmProjectileSkill>(
				User, ECataclysmAbilitySlot::Heavy, MaleficeCell, MaleficeTags, TEXT("Malefice"), 258.0f);
			if (!TestNotNull(TEXT("set-up: Malefice"), Malefice)
				|| !TestEqual(TEXT("set-up: it copies the one curse to two enemies"), Malefice->SpreadCursesFrom({Hexed}), 2))
			{
				return false;
			}
		}
		else if (This.Way == EWay::Passive)
		{
			UCataclysmSkillEffects::MarkDead(Hexed);
			if (!TestEqual(TEXT("set-up: the passive passes one debuff on"),
						   UCataclysmContagion::SpreadOnDeath(Hexed, User, /*PinnedRoll=*/0.0f), 1))
			{
				return false;
			}
		}
		if (!TestTrue(TEXT("set-up: the enemy that will burn carries the hex"), UCataclysmSkillEffects::HasTag(Holder, Shred))
			|| !TestFalse(TEXT("set-up: and the one beside it does not"), UCataclysmSkillEffects::HasTag(Near, Shred))
			|| !TestTrue(TEXT("set-up: it is set alight"), SetAlight(User, Holder)))
		{
			return false;
		}

		CataclysmTestWorld::RunClock(World, 2.2f);
		const float Ticked = LostBy(Holder);
		const float Splashed = LostBy(Near);
		AddInfo(FString::Printf(TEXT("HEX COPY lane %d, %s: the ticks took %.2f; the enemy beside it lost %.2f"), Lane,
								This.What, Ticked, Splashed));
		if (!TestTrue(TEXT("set-up: the burn has ticked"), Ticked > 0.0f)
			|| !TestTrue(TEXT("set-up: and the hex still holds"), UCataclysmSkillEffects::HasTag(Holder, Shred)))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("THE SHARE OF THE TICKS THE ENEMY BESIDE IT LOSES: %s"), This.What),
				  Splashed / Ticked, This.bRow ? 0.2f : 0.0f, 0.005f);
	}
	return true;
}

// ==========================================================================
// Blood Frenzy: WAR-GAX-P-1
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBloodFrenzyBleedsAroundTest,
	"Cataclysm.SecondSkillEnchantment.CastingBloodFrenzyBleedsEveryEnemyWithinFifteenMetresAndCountsThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Enemies 3 m, 14 m and 17 m away, none bleeding, and the ailment roll pinned at 99, which only a chance above 99 beats.
 * LANE 0, with the row: another skill's use bleeds nobody; Blood Frenzy's cast bleeds the two within 15 m and not the
 * third, and counts the two for its own damage. LANE 1, CONTROL, no row: its cast bleeds nobody and counts none.
 */
bool FCataclysmBloodFrenzyBleedsAroundTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedAilmentRoll Pinned(99.0f);
	// A CREATURE'S USE REACHES NO ROW BY ITSELF: only the player character hands its uses to its rows
	// (`ACataclysmPlayerCharacter::OnSkillWasUsed`), so each use's notice is handed on here, inside the use, as that does.
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: the world's announcer"), Events))
	{
		return false;
	}
	Events->OnSkillUsed.AddLambda([](const FCataclysmSkillUsedNotice& Notice)
	{
		if (UCataclysmAbilitySystemComponent* Acting = SystemOf(Notice.User))
		{
			Acting->ActOnSkillUse(Notice.SkillName, Notice.SkillTags, Notice.Aim,
								  Notice.Slot == ECataclysmAbilitySlot::BasicAttack, Notice.bHasCooldown);
		}
	});

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Beside = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Within = EnemyAt(World, Origin + FVector(0.0f, 14.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Beyond = EnemyAt(World, Origin + FVector(-17.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and three enemies"), User && Beside && Within && Beyond))
		{
			return false;
		}
		if (bRow)
		{
			FCataclysmPoolAction Rolls;
			Rolls.Event = FName(TEXT("skill_use"));
			Rolls.Pool = FName(UCataclysmAbilitySystemComponent::RollSkillAilmentsAction);
			Rolls.bRollSkillAilments = true;
			Rolls.Percent = 100.0f;
			Rolls.EventValue = 15.0f;
			Rolls.Ailment = UCataclysmDebuffs::BleedTag();
			Rolls.RequiredTags = UCataclysmSkillShapes::TagsFromCell(BloodFrenzyRowTags);
			Rolls.TriggerKey = FName(TEXT("Positive_Casting_Blood_Frenzy:roll_skill_ailments:Bleed:skill_use"));
			SystemOf(User)->SetPoolActions({Rolls});
		}
		const auto Bleeding = [&]()
		{
			return FString::Printf(TEXT("%d%d%d"), Bleeds(Beside), Bleeds(Within), Bleeds(Beyond));
		};
		UCataclysmSelfBuffSkill* Another = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Special, TEXT("Duration=1"),
			TEXT("Item.Weapon.Greataxe, Element.War, Type.Buff, Slot.Special"), TEXT("Another shout"));
		UCataclysmSelfBuffSkill* Frenzy = Grant<UCataclysmSelfBuffSkill>(
			User, ECataclysmAbilitySlot::Support, BloodFrenzyCell, BloodFrenzyTags, TEXT("Blood Frenzy"));
		if (!TestTrue(TEXT("set-up: another of its skills is used"), Use(User, Another)))
		{
			return false;
		}
		TestEqual(TEXT("which bleeds nobody"), Bleeding(), FString(TEXT("000")));
		if (!TestTrue(TEXT("set-up: Blood Frenzy is cast"), Use(User, Frenzy)))
		{
			return false;
		}
		TestEqual(bRow ? TEXT("THE CAST BLEEDS EVERY ENEMY WITHIN 15 METRES AND NONE BEYOND")
					   : TEXT("control: without the row the cast bleeds nobody"),
				  Bleeding(), FString(bRow ? TEXT("110") : TEXT("000")));
		TestEqual(bRow ? TEXT("AND COUNTS THEM FOR ITS OWN DAMAGE") : TEXT("control: and counts none"),
				  Frenzy->BleedingEnemiesAtCast, bRow ? 2 : 0);
	}
	return true;
}

// ==========================================================================
// Cold Blood: DTH-SW-P-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmColdBloodKillsAddTimeTest,
	"Cataclysm.SecondSkillEnchantment.WhileColdBloodLastsAKillPaysNoFervourAndAddsASecondToItUpToTwelve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A real player whose kills pay 5 Fervour each by the kill generator, 2 by a row on the `kill` event and 3 by the row
 * that pays for an enemy dying within 10 m, with Cold Blood running. LANE 0, with the row: an enemy the player kills 3 m
 * away pays nothing and makes the buff 7 seconds; one that dies there to nobody pays its 3 and adds nothing; a skill's
 * own payment for a kill pays nothing and adds nothing, and one not for a kill is paid; a row that takes Fervour on a kill
 * still takes it. Six more kills stop at 12 seconds, and it ends then, after which a kill pays again. LANE 1, CONTROL, no
 * row: the kill pays its 10 and Cold Blood ends after 6 seconds.
 *
 * IN BOTH, A WEAPON BURIED IN A HOST THAT PAYS 2 FOR ITS DEATH, as Hungering Soul's does whoever killed the host: with the
 * row a host the player killed pays nothing, one an ally killed pays its 2, and one the player's own Imp killed pays its
 * 2 until a row makes its followers' kills the player's, and nothing after. CONTROL: without the row every one pays.
 */
bool FCataclysmColdBloodKillsAddTimeTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmPlayerCharacter* Player = PlayerIn(World);
		ACataclysmEnemyCharacter* Killed = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* DiesToNobody = EnemyAt(World, FVector(0.0f, 3.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: a player and two enemies"), Player && Killed && DiesToNobody))
		{
			return false;
		}
		UCataclysmAbilitySystemComponent* System = SystemOf(Player);
		WearOnAPlayer(Player, {{UCataclysmFervour::PerKillStat, 5.0f}, {UCataclysmFervour::OnEnemyDeathNearbyStat, 3.0f}});
		if (bRow)
		{
			WearOnAPlayer(Player, {{UCataclysmSelfBuffSkill::BuffKillsAddSecondsNotFervourStat, 1.0f, ColdBloodRowTags}});
		}
		FCataclysmPoolAction Pays;
		Pays.Event = FName(TEXT("kill"));
		Pays.Pool = FName(TEXT("class_resource"));
		Pays.Base = ECataclysmPoolActionBase::Points;
		Pays.Percent = 2.0f;
		Pays.TriggerKey = FName(TEXT("A_row:class_resource:kill"));
		System->SetPoolActions({Pays});

		UCataclysmSelfBuffSkill* ColdBlood = Grant<UCataclysmSelfBuffSkill>(
			Player, ECataclysmAbilitySlot::Support, ColdBloodCell, ColdBloodTags, TEXT("Cold Blood"));
		if (!TestTrue(TEXT("set-up: Cold Blood goes up"),
					  UseAfresh(Player, ColdBlood, ECataclysmAbilitySlot::Support) && ColdBlood->IsActive())
			|| !TestEqual(TEXT("set-up: for its 6 seconds"), ColdBlood->TotalDuration, 6.0f, 0.01f))
		{
			return false;
		}
		// ROOM FOR EVERY GAIN BELOW, so a full pool cannot read as a kill that paid nothing.
		Set(Player, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 20.0f);

		// A REAL BLOW FIRST, which puts the player on record as the killer, and then the death.
		UCataclysmSkillEffects::ApplyHit(Player, Killed, 100.0f, FGameplayTagContainer());
		if (!TestTrue(TEXT("set-up: the blow is on record as the player's"),
					  SystemOf(Killed)->GetLastBlow().Attacker.Get() == Player))
		{
			return false;
		}
		float Before = FervourOf(Player);
		UCataclysmCombatEvents::NoteDeath(Killed);
		TestEqual(bRow ? TEXT("A KILL PAYS NO FERVOUR, FROM ANY OF THE THREE THAT PAY FOR IT")
					   : TEXT("control: without the row the kill pays 5, 2 and 3"),
				  FervourOf(Player) - Before, bRow ? 0.0f : 10.0f, 0.01f);
		TestEqual(bRow ? TEXT("AND ADDS A SECOND TO COLD BLOOD") : TEXT("control: and Cold Blood is no longer"),
				  ColdBlood->TotalDuration, bRow ? 7.0f : 6.0f, 0.01f);

		Before = FervourOf(Player);
		UCataclysmCombatEvents::NoteDeath(DiesToNobody);
		TestEqual(TEXT("an enemy the player did not kill still pays for dying near it"), FervourOf(Player) - Before, 3.0f,
				  0.01f);
		TestEqual(TEXT("and adds no time"), ColdBlood->TotalDuration, bRow ? 7.0f : 6.0f, 0.01f);

		TestEqual(TEXT("what a skill's own row pays for a kill"),
				  UCataclysmFervour::GainStated(System, 5.0f, /*bForAKill=*/true), bRow ? 0.0f : 5.0f, 0.01f);
		TestEqual(TEXT("which adds no second of its own"), ColdBlood->TotalDuration, bRow ? 7.0f : 6.0f, 0.01f);
		TestEqual(TEXT("and what one pays for something else is paid"), UCataclysmFervour::GainStated(System, 5.0f), 5.0f,
				  0.01f);

		// A PAYMENT FOR A DEATH WHOEVER DEALT IT. Each host stands by itself 20 m off, so its weapon reaches nobody else.
		ACataclysmEnemyCharacter* Ally = UserAt(World, FVector(-3.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player, FVector(0.0f, -3.0f * M, 0.0f), /*Lifetime=*/600.0f,
														/*bBurns=*/false, TEXT("Imp"));
		if (!TestTrue(TEXT("set-up: an ally and an Imp"), Ally && Imp))
		{
			return false;
		}
		const auto PaidForAHostKilledBy = [&](AActor* Killer, float Along)
		{
			ACataclysmEnemyCharacter* Host = EnemyAt(World, FVector(-20.0f * M, Along * M, 0.0f));
			UCataclysmBuriedWeapon* Soul =
				Host ? UCataclysmBuriedWeapon::BuryIn(Host, Player, /*RangeCm=*/50.0f, /*InDamagePercent=*/100.0f,
													  FGameplayTagContainer(), /*bInBurns=*/false)
					 : nullptr;
			if (!TestNotNull(TEXT("set-up: a weapon buried in a host"), Soul))
			{
				return -1.0f;
			}
			Soul->KillFervour = 2.0f;
			UCataclysmSkillEffects::ApplyDirectDamage(Killer, Host, 10.0f);
			TestTrue(TEXT("set-up: the host's last blow is the killer's"),
					 SystemOf(Host)->GetLastBlow().Attacker.Get() == Killer);
			const float Held = FervourOf(Player);
			UCataclysmBuriedWeapon::LeapFromDying(Host);
			return FervourOf(Player) - Held;
		};
		TestEqual(bRow ? TEXT("A MARK'S PAYMENT FOR A KILL OF THE PLAYER'S OWN IS TAKEN TOO")
					   : TEXT("control: without the row a mark pays for the player's own kill"),
				  PaidForAHostKilledBy(Player, 0.0f), bRow ? 0.0f : 2.0f, 0.01f);
		TestEqual(TEXT("ONE FOR A KILL AN ALLY MADE IS PAID"), PaidForAHostKilledBy(Ally, 10.0f), 2.0f, 0.01f);
		TestEqual(TEXT("AND ONE FOR A KILL OF AN IMP WHOSE KILLS ARE ITS OWN"), PaidForAHostKilledBy(Imp, 20.0f), 2.0f,
				  0.01f);
		WearOnAPlayer(Player, {{UCataclysmFervour::FollowerKillsCountAsYoursStat, 1.0f}});
		TestEqual(bRow ? TEXT("AND NOT ONE FOR AN IMP'S KILL THAT COUNTS AS THE PLAYER'S")
					   : TEXT("control: without the row that one pays too"),
				  PaidForAHostKilledBy(Imp, 30.0f), bRow ? 0.0f : 2.0f, 0.01f);
		TestEqual(TEXT("none of which adds a second"), ColdBlood->TotalDuration, bRow ? 7.0f : 6.0f, 0.01f);
		// GONE BEFORE THE CLOCK RUNS BELOW, so it attacks nobody.
		Imp->Destroy();

		Pays.Percent = -4.0f;
		System->SetPoolActions({Pays});
		Before = FervourOf(Player);
		System->ActOnEvent(FName(TEXT("kill")));
		TestEqual(TEXT("a row that takes Fervour on a kill still takes it"), FervourOf(Player) - Before, -4.0f, 0.01f);

		if (bRow)
		{
			for (int32 Kill = 0; Kill < 6; ++Kill)
			{
				UCataclysmFervour::GainOnOwnKill(System, nullptr);
			}
			TestEqual(TEXT("SIX MORE KILLS STOP AT 12 SECONDS"), ColdBlood->TotalDuration, 12.0f, 0.01f);
		}
		const float Lasts = bRow ? 12.0f : 6.0f;
		CataclysmTestWorld::RunClock(World, Lasts - 0.2f);
		TestTrue(TEXT("it still runs just before its last second is out"), ColdBlood->IsActive());
		CataclysmTestWorld::RunClock(World, 0.4f);
		TestFalse(TEXT("AND IS OVER JUST AFTER"), ColdBlood->IsActive());
		TestEqual(TEXT("after which a kill pays its 5"), UCataclysmFervour::GainOnOwnKill(System, nullptr), 5.0f, 0.01f);
	}
	return true;
}

// ==========================================================================
// Exhume: DTH-GAX-U-3
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmExhumeTwoReapersTest,
	"Cataclysm.SecondSkillEnchantment.ExhumeRaisesTwoReapersAtSixtyPercentHealthAndDamageForOneReserve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * TWO LANES FOR EACH OF THREE CHARACTERS. FIRST LANE, CONTROL, none of Exhume's rows: used on an enemy 3 m away it raises
 * one Bone Reaper, whose health, blow and reserve, and what the enemy lost, are kept. SECOND LANE, with the three rows:
 * two rise, each at 60% of that health and blow, the health standing after each Reaper's own health step; between them they
 * reserve what the one did, each half of it; and the enemy lost what it lost before, struck once and not once for each. A
 * row of 50% increased minion health worn after they rose then reaches each at the same 60%.
 *
 * THE THREE CHARACTERS DIFFER IN WHAT ELSE LOWERS A MINION'S RESERVE (ruled 2026-12-21: "exactly what one reserves, also
 * with another source of less reserve"). One has nothing else, and the Reaper raised without the rows reserves the skill's
 * 15. One has 60% less, so one reserves 6: rows that ADDED to it would be held to 75% and give 7.5 for two. One has 14.5
 * points less, which leaves half a point and is lifted to the floor of 1, the only rounding a reserve has: two each at the
 * floor would be 2.
 */
bool FCataclysmExhumeTwoReapersTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	struct FCharacter
	{
		const TCHAR* What;
		FRow Else;
		float OneReserves;
	};
	const FCharacter Characters[] = {
		{TEXT("nothing else"), {UCataclysmCommand::MinionReservePercentLessStat, 0.0f, TEXT("")}, 15.0f},
		{TEXT("60 percent less"), {UCataclysmCommand::MinionReservePercentLessStat, 60.0f, TEXT("")}, 6.0f},
		{TEXT("14.5 points less"), {UCataclysmCommand::MinionReserveReductionStat, 14.5f, TEXT("")}, 1.0f},
	};
	float WholeHealth = 0.0f;
	float WholeBlow = 0.0f;
	float OneReserve = 0.0f;
	float HewnFor = 0.0f;
	const int32 Lanes = 2 * static_cast<int32>(UE_ARRAY_COUNT(Characters));
	for (int32 Lane = 0; Lane < Lanes; ++Lane)
	{
		const bool bRow = Lane % 2 == 1;
		const FCharacter& Character = Characters[Lane / 2];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Hewn = EnemyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Hewn))
		{
			return false;
		}
		if (bRow)
		{
			Wear(User, {Character.Else,
						{TEXT("shape_count"), 1.0f, ExhumeRowTags},
						{UCataclysmSummonSkill::SummonHealthAndDamageStat, -40.0f, ExhumeRowTags, ECataclysmStatBucket::More},
						{UCataclysmSummonSkill::SummonReserveSharedWithStat, 1.0f, ExhumeRowTags}});
		}
		else
		{
			Wear(User, {Character.Else});
		}
		UCataclysmSummonSkill* Exhume = Grant<UCataclysmSummonSkill>(
			User, ECataclysmAbilitySlot::Ultimate, ExhumeCell, ExhumeTags, TEXT("Exhume"), 400.0f);
		if (!TestTrue(TEXT("set-up: Exhume is used"), UseAimedAt(User, Exhume, Hewn->GetActorLocation()))
			|| !TestEqual(TEXT("HOW MANY REAPERS ROSE. If none, DT_MinionTypes is older than the CSV"),
						  Exhume->Minions.Num(), bRow ? 2 : 1))
		{
			return false;
		}
		// THE LIVE HEALTH STEP IS A FOLLOWER'S, so each Reaper is given it, as the quarter-second step gives it.
		for (ACataclysmMinion* Reaper : Exhume->Minions)
		{
			UCataclysmNecromancerArmy::HealthStep(Reaper);
		}
		float Reserved = 0.0f;
		for (const ACataclysmMinion* Reaper : Exhume->Minions)
		{
			if (!TestNotNull(TEXT("set-up: a Reaper"), Reaper))
			{
				return false;
			}
			const float ItsHealth = Read(Reaper, UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
			AddInfo(FString::Printf(TEXT("EXHUME lane %d, %s: a %s of %.2f health, %.2f a blow, reserving %.2f; the enemy lost %.2f"),
									Lane, Character.What, *Reaper->TypeName, ItsHealth, Reaper->OwnDamagePerHit,
									Reaper->ReservedFervour, LostBy(Hewn)));
			TestEqual(TEXT("it is a Bone Reaper"), Reaper->TypeName, FString(TEXT("BoneReaper")));
			TestTrue(TEXT("that stands until it is destroyed"), UCataclysmNecromancerArmy::IsPermanentMinion(Reaper));
			TestEqual(TEXT("and is full of health"), LostBy(Reaper), 0.0f, 0.01f);
			Reserved += Reaper->ReservedFervour;
			if (bRow)
			{
				TestEqual(TEXT("EACH HAS 40% LESS HEALTH"), ItsHealth / WholeHealth, 0.6f, 0.001f);
				TestEqual(TEXT("AND DEALS 40% LESS"), Reaper->OwnDamagePerHit / WholeBlow, 0.6f, 0.001f);
				TestEqual(TEXT("AND RESERVES HALF OF WHAT ONE DOES"), Reaper->ReservedFervour, OneReserve / 2.0f, 0.001f);
			}
			else
			{
				WholeHealth = ItsHealth;
				WholeBlow = Reaper->OwnDamagePerHit;
			}
		}
		if (bRow)
		{
			TestEqual(*FString::Printf(TEXT("WITH %s, THE TWO RESERVE EXACTLY WHAT THE ONE DID"), Character.What), Reserved,
					  OneReserve, 0.001f);
			TestEqual(TEXT("and so does the commander, counted over everything it commands"),
					  UCataclysmCommand::ReservedFervourOf(User), OneReserve, 0.001f);
			TestEqual(TEXT("AND THE ENEMY IS HEWN ONCE"), LostBy(Hewn), HewnFor, 0.01f);
			Wear(User, {Character.Else, {TEXT("minion_health"), 50.0f, TEXT(""), ECataclysmStatBucket::Increased}});
			for (ACataclysmMinion* Reaper : Exhume->Minions)
			{
				UCataclysmNecromancerArmy::HealthStep(Reaper);
				TestEqual(TEXT("AND A LATER MINION HEALTH ROW REACHES IT AT THE SAME SHARE: 60% OF 150%"),
						  Read(Reaper, UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) / WholeHealth, 0.9f, 0.001f);
			}
		}
		else
		{
			TestEqual(*FString::Printf(TEXT("CONTROL, with %s: a Reaper raised without the rows reserves this"),
									   Character.What), Reserved, Character.OneReserves, 0.001f);
			OneReserve = Reserved;
			HewnFor = LostBy(Hewn);
			if (!TestTrue(TEXT("set-up: the one Reaper has health, a blow and a reserve, and the enemy was hewn"),
						  WholeHealth > 0.0f && WholeBlow > 0.0f && OneReserve > 0.0f && HewnFor > 0.0f))
			{
				return false;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmExhumeKeepsItsShareTest,
	"Cataclysm.SecondSkillEnchantment.ABoneReaperKeepsTheShareOfTheReserveItRoseWithWhenExhumeGainsALevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * ONE PLAYER, TWO USES OF EXHUME, TWO LEVELS OF IT (ruled 2026-12-21: "a Reaper raised before the row was worn keeps the
 * right share of the reserve"). The first use, with no row, raises one Reaper reserving the skill's 15. The second, with
 * the rows for two, raises two reserving 7.5 each. THE ROWS STILL WORN, Exhume reaches level 10: the first reserves 15 at
 * that level's price and not half of it, and each of the two half. THE ROWS TAKEN OFF, it reaches level 11: the first the
 * whole of that level's price and each of the two still half.
 */
bool FCataclysmExhumeKeepsItsShareTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;
	using Levels = UCataclysmSkillLevels;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FName ExhumeRow(TEXT("Death_Greataxe_Ultimate"));
	ACataclysmPlayerCharacter* Player = PlayerIn(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	UCataclysmAbilitySystemComponent* System = SystemOf(Player);
	ACataclysmEnemyCharacter* Hewn = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmSummonSkill* Exhume = Player ? Grant<UCataclysmSummonSkill>(
		Player, ECataclysmAbilitySlot::Ultimate, ExhumeCell, ExhumeTags, TEXT("Exhume"), 400.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Exhume, and an enemy"),
				  State && System && Hewn && Exhume))
	{
		return false;
	}
	// ITS ROW, so its level is the one the player's experience in that row gives it.
	Exhume->SkillRow = ExhumeRow;
	// LEVEL 36 IS WHAT A SKILL'S LEVEL 11 IS PAIRED WITH, so the skill can reach it.
	State->SetLevelAndExperience(36, 0);

	// THE POOL A RITUALIST HAS, before each use: laying a stat line writes the player's figures again.
	const auto Fill = [Player]()
	{
		Set(Player, UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		Set(Player, UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		Set(Player, UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
	};
	const auto Raise = [Player, Exhume, Hewn, World, &Fill]()
	{
		Fill();
		Exhume->ClickedTarget = World->SpawnActor<ATargetPoint>(Hewn->GetActorLocation(), FRotator::ZeroRotator);
		const bool bUsed = UseAfresh(Player, Exhume, ECataclysmAbilitySlot::Ultimate);
		// THEY RISE AS THE USER'S BODY STRIKES.
		CataclysmTestWorld::RunClock(World, 2.0f);
		return bUsed;
	};

	if (!TestTrue(TEXT("set-up: Exhume is used with no row worn"), Raise())
		|| !TestEqual(TEXT("set-up: one Reaper rose"), Exhume->Minions.Num(), 1))
	{
		return false;
	}
	const ACataclysmMinion* Whole = Exhume->Minions[0];

	TArray<int32> Lines;
	for (const FRow& Row : {FRow{TEXT("shape_count"), 1.0f, ExhumeRowTags},
							FRow{UCataclysmSummonSkill::SummonReserveSharedWithStat, 1.0f, ExhumeRowTags}})
	{
		Lines.Add(System->AddSkillBuffStatLine(FName(Row.Stat), LineOf(Row)));
	}
	if (!TestTrue(TEXT("set-up: Exhume is used with the rows for two worn"), Raise())
		|| !TestEqual(TEXT("set-up: two more rose beside the first"), Exhume->Minions.Num(), 3))
	{
		return false;
	}
	const ACataclysmMinion* Halves[] = {Exhume->Minions[1], Exhume->Minions[2]};
	if (!TestTrue(TEXT("set-up: three Reapers stand"), Whole && Halves[0] && Halves[1])
		|| !TestEqual(TEXT("set-up: the first reserves the skill's 15"), Whole->ReservedFervour, 15.0f, 0.001f)
		|| !TestEqual(TEXT("set-up: and each of the two half of it"), Halves[0]->ReservedFervour, 7.5f, 0.001f)
		|| !TestEqual(TEXT("set-up: the other as well"), Halves[1]->ReservedFervour, 7.5f, 0.001f))
	{
		return false;
	}

	const auto CheckAt = [&](int32 Level, const TCHAR* Worn)
	{
		State->SetSkillExperience(ExhumeRow, Levels::ExperienceToReach(Level));
		if (!TestEqual(TEXT("set-up: Exhume's level"), State->SkillLevelOf(ExhumeRow), Level))
		{
			return;
		}
		// WHAT ONE RESERVES AT THIS LEVEL, 0.9642 a level written out rather than read back from the code under test.
		const float One = 15.0f * FMath::Pow(0.9642f, static_cast<float>(Level - 1));
		AddInfo(FString::Printf(TEXT("EXHUME SHARE at level %d, %s: one reserves %.3f; the first holds %.3f, the two %.3f and %.3f"),
								Level, Worn, One, Whole->ReservedFervour, Halves[0]->ReservedFervour,
								Halves[1]->ReservedFervour));
		TestEqual(*FString::Printf(TEXT("AT LEVEL %d, %s, THE ONE RAISED WITHOUT THEM RESERVES THE WHOLE"), Level, Worn),
				  Whole->ReservedFervour, One, 0.01f);
		for (const ACataclysmMinion* Half : Halves)
		{
			TestEqual(*FString::Printf(TEXT("AND EACH RAISED AS ONE OF TWO RESERVES HALF, at level %d, %s"), Level, Worn),
					  Half->ReservedFervour, One / 2.0f, 0.01f);
		}
	};
	CheckAt(10, TEXT("the rows worn"));
	for (const int32 Line : Lines)
	{
		TestTrue(TEXT("set-up: a row is taken off"), System->RemoveSkillBuffStatLine(Line));
	}
	CheckAt(11, TEXT("the rows taken off"));
	return true;
}

// ==========================================================================
// Grim Reach: DTH-SPR-P-4
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGrimReachSlidesBackTest,
	"Cataclysm.SecondSkillEnchantment.WhenGrimReachEndsAttacksReachTwoMetresLessAndAreQuickerForFiveSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A real player, whose melee swing reaches 5 m, and 8 while Grim Reach runs. LANE 0, with the row: when its 10 seconds
 * are over the swing reaches 3 m and attack speed is up by 40%, a spell's strike reaches what it did, and 5 seconds later
 * both are back. Ended early twice inside the 5 seconds, it is still 3 m and 40%, not twice that. What a death clears
 * takes it off at once, on its own and with the buff still running. LANE 1, CONTROL, no row: the swing reaches 5 m again
 * the moment the buff ends, at the same speed.
 */
bool FCataclysmGrimReachSlidesBackTest::RunTest(const FString&)
{
	using namespace CataclysmSecondSkillEnchantmentTest;

	for (int32 Lane = 0; Lane < 2; ++Lane)
	{
		const bool bRow = Lane == 0;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmPlayerCharacter* Player = PlayerIn(World);
		if (!TestNotNull(TEXT("set-up: a player"), Player))
		{
			return false;
		}
		if (bRow)
		{
			WearOnAPlayer(Player, {{UCataclysmSelfBuffSkill::BuffEndQuickShortGripSecondsStat, 5.0f, GrimReachRowTags}});
		}
		UCataclysmSelfBuffSkill* Reach = Grant<UCataclysmSelfBuffSkill>(
			Player, ECataclysmAbilitySlot::Support, GrimReachCell, GrimReachTags, TEXT("Grim Reach"));
		UCataclysmStrikeSkill* Swing = Grant<UCataclysmStrikeSkill>(
			Player, ECataclysmAbilitySlot::Heavy, TEXT("Radius=5; Angle=40"), TEXT("Type.Melee, Slot.Heavy"),
			TEXT("A spear's swing"));
		UCataclysmStrikeSkill* Spell = Grant<UCataclysmStrikeSkill>(
			Player, ECataclysmAbilitySlot::Special, TEXT("Radius=5; Angle=40"), TEXT("Type.Spell, Slot.Special"),
			TEXT("A spell's strike"));
		const auto Speed = [Player]() { return Read(Player, UCataclysmCombatAttributeSet::GetAttackSpeedAttribute()); };
		const float PlainSpeed = Speed();
		if (!TestTrue(TEXT("set-up: three skills"), Reach && Swing && Spell)
			|| !TestTrue(TEXT("set-up: the player has an attack speed"), PlainSpeed > 0.0f)
			|| !TestEqual(TEXT("set-up: the swing reaches 5 m"), Swing->ScaledRadiusCm(), 5.0f * M, 0.1f)
			|| !TestTrue(TEXT("set-up: Grim Reach goes up"), UseAfresh(Player, Reach, ECataclysmAbilitySlot::Support))
			|| !TestEqual(TEXT("set-up: and the swing reaches 8"), Swing->ScaledRadiusCm(), 8.0f * M, 0.1f))
		{
			return false;
		}

		CataclysmTestWorld::RunClock(World, 10.2f);
		TestFalse(TEXT("set-up: its 10 seconds are over"), Reach->IsActive());
		AddInfo(FString::Printf(TEXT("GRIM REACH lane %d: after it ended the swing reaches %.1f cm, attack speed %.4f of %.4f"),
								Lane, Swing->ScaledRadiusCm(), Speed(), PlainSpeed));
		TestEqual(bRow ? TEXT("ONCE IT ENDS THE SWING REACHES 2 METRES LESS")
					   : TEXT("control: without the row it reaches its own 5 m"),
				  Swing->ScaledRadiusCm(), (bRow ? 3.0f : 5.0f) * M, 0.1f);
		TestEqual(bRow ? TEXT("AND ATTACKS ARE 40% FASTER") : TEXT("control: at its own speed"), Speed() / PlainSpeed,
				  bRow ? 1.4f : 1.0f, 0.005f);
		TestEqual(TEXT("a spell's strike reaches what it did"), Spell->ScaledRadiusCm(), 5.0f * M, 0.1f);
		if (!bRow)
		{
			TestEqual(TEXT("control: no line is laid"), Reach->ShortGripLines.Num(), 0);
			continue;
		}
		CataclysmTestWorld::RunClock(World, 4.5f);
		TestEqual(TEXT("still so 4.7 seconds after"), Swing->ScaledRadiusCm(), 3.0f * M, 0.1f);
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestEqual(TEXT("AND FIVE SECONDS AFTER THE REACH IS BACK"), Swing->ScaledRadiusCm(), 5.0f * M, 0.1f);
		TestEqual(TEXT("AND THE SPEED"), Speed(), PlainSpeed, 0.001f);

		// ENDED EARLY, AND TWICE: one short grip and not two, whose 4 m less would stop at half the swing's reach, 2.5 m.
		for (int32 Time = 0; Time < 2; ++Time)
		{
			TestTrue(TEXT("set-up: it goes up again"), UseAfresh(Player, Reach, ECataclysmAbilitySlot::Support));
			SystemOf(Player)->CancelAbilityHandle(Reach->GetCurrentAbilitySpecHandle());
			TestFalse(TEXT("set-up: and is ended early"), Reach->IsActive());
		}
		TestEqual(TEXT("ended early it slides back too, and a second end adds nothing"), Swing->ScaledRadiusCm(), 3.0f * M,
				  0.1f);
		TestEqual(TEXT("at the same 40%"), Speed() / PlainSpeed, 1.4f, 0.005f);

		SystemOf(Player)->ClearWhatDeathEnds();
		TestEqual(TEXT("WHAT A DEATH CLEARS TAKES IT OFF"), Swing->ScaledRadiusCm(), 5.0f * M, 0.1f);
		TestTrue(TEXT("set-up: it goes up once more"), UseAfresh(Player, Reach, ECataclysmAbilitySlot::Support));
		SystemOf(Player)->ClearWhatDeathEnds();
		TestFalse(TEXT("set-up: a death ends the buff"), Reach->IsActive());
		TestEqual(TEXT("and leaves no short grip behind"), Swing->ScaledRadiusCm(), 5.0f * M, 0.1f);
		TestEqual(TEXT("nor any speed"), Speed(), PlainSpeed, 0.001f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
