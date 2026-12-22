// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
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
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmEnemyStrength.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameplayEffect.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The fourth batch of skill enchantments (2026-12-21): a second one for each of ten Heavy skills of the War, Death and
 * Demonic elements, accepted by the coordinating session that day. The sentence each player reads is above its test.
 *
 * All under `Cataclysm.FourthSkillEnchantment.`. EACH SKILL IS ITS WEAPON SKILLS CELL AND TAG CELL, VERBATIM, and each row
 * is scoped by the skill's three tags, as the workbook's row will be. The helpers are
 * `CataclysmThirdSkillEnchantmentTests.cpp`'s, in a namespace of this file's own, since a unity build joins .cpp files.
 * AN ENEMY'S BODY IS 48 CM IN RADIUS, and some searches reach to its near edge and some to its centre, so every distance
 * below that must be inside or outside a reach is so by both measures.
 */
namespace CataclysmFourthSkillEnchantmentTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 80.0f * M;

	/** Sundering Arc, the War Greataxe's heavy, verbatim, and its 307%. */
	constexpr const TCHAR* SunderingArcCell = TEXT("Radius=4; Angle=120; Ailment=Bleed; MoreAgainstHeavilyArmoured=20");
	constexpr const TCHAR* SunderingArcTags =
		TEXT("Item.Weapon.Greataxe, Element.War, Type.AOE.PointBlank, Type.Strike, Type.Melee, Keyword.DoT.Bleed, "
			 "Stat.Defense.Armor, Slot.Heavy");
	constexpr const TCHAR* SunderingArcRowTags = TEXT("Item.Weapon.Greataxe, Element.War, Slot.Heavy");

	/** Gut Wire, the War Dagger's heavy, verbatim, and its 288%. */
	constexpr const TCHAR* GutWireCell =
		TEXT("PlacesTrap=1; ArmingSeconds=0; TriggerRadius=1.5; Radius=1; Angle=360; MaxTargets=1; Ailment=Bleed; "
			 "AilmentMagnitude=2");
	constexpr const TCHAR* GutWireTags =
		TEXT("Item.Weapon.Dagger, Element.War, Type.Strike, Type.Melee, Keyword.DoT.Bleed, Stat.Offense.Global, Type.Trap, "
			 "Slot.Heavy");
	constexpr const TCHAR* GutWireRowTags = TEXT("Item.Weapon.Dagger, Element.War, Slot.Heavy");

	/** Molten Crush, the Demonic Warhammer's heavy, verbatim, and its 300%. */
	constexpr const TCHAR* MoltenCrushCell = TEXT("Radius=3.5; Angle=80; Knockback=3; Burn=1");
	constexpr const TCHAR* MoltenCrushTags =
		TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.Strike, Type.Melee, Keyword.Stagger, Keyword.DoT.Burn, "
			 "Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* MoltenCrushRowTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Heavy");

	/** One line of a worn enchantment, scoped by a tag cell. Flat, as every row of this batch is. */
	struct FRow
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	FCataclysmStatModifier LineOf(const FRow& Row)
	{
		FCataclysmStatModifier Line;
		Line.Bucket = ECataclysmStatBucket::Flat;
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

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		return Read(Actor, UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
			- Read(Actor, UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** How far `Actor` stands from `Where` along the ground, in centimetres; a very large figure for none. */
	float Apart(const AActor* Actor, const FVector& Where)
	{
		return IsValid(Actor) ? static_cast<float>(FVector::Dist2D(Actor->GetActorLocation(), Where)) : 1.0e9f;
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

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags, this name and this percent, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name,
			 float DamagePercent)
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
		}
		return Granted;
	}

	/** Use `Skill` with its mana paid for and no cooldown standing in the way, so a second use is not refused. */
	bool UseAfresh(AActor* Who, const UGameplayAbility* Skill, ECataclysmAbilitySlot Slot)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		Set(Who, UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		UCataclysmSkillEffects::RemoveEffectsGranting(Who, UCataclysmSkillSlots::CooldownTag(Slot));
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	bool Burns(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillEffects::BurnTag());
	}

	/** Whether `Actor` carries the ailment a skill row writes as `Name`. */
	bool Carries(const AActor* Actor, const TCHAR* Name)
	{
		const FCataclysmAilmentKind* Kind = UCataclysmAilments::KindNamedInASkillRow(Name);
		return Kind
			&& UCataclysmSkillEffects::HasTag(
				Actor, FGameplayTag::RequestGameplayTag(FName(Kind->TagName), /*ErrorIfNotFound=*/false));
	}

	/** How long the longest effect granting `Tag` on `Actor` still runs, in seconds; nought for none. */
	float SecondsLeftOf(const AActor* Actor, const FGameplayTag& Tag)
	{
		float Longest = 0.0f;
		if (const UCataclysmAbilitySystemComponent* System = SystemOf(Actor))
		{
			for (const float Left : System->GetActiveEffectsTimeRemaining(
					 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
			{
				Longest = FMath::Max(Longest, Left);
			}
		}
		return Longest;
	}
}

// ==========================================================================
// Sundering Arc: WAR-GAX-H-6
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSunderingArcOntoOneTest,
	"Cataclysm.FourthSkillEnchantment.SunderingArcStrikesTheNearestHeavilyArmouredEnemyAloneFor25PercentMoreForEachOther",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "When a heavily armoured enemy stands in your Sundering Arc, the arc strikes only that enemy, for 25% more damage for each
 * other enemy in it": `strike_onto_one_armoured_percent_per_other`, 25.
 *
 * Four places in the arc, at 1.5 m, 2.6 m to either side, and 2.8 m. LANE 0, CONTROL, no row, a heavily armoured enemy (the
 * Brute's archetype row) farthest away and three light ones (the Hellhound's): all four are struck and bleed, the armoured
 * one for the arc's own 20% more. LANE 1, the row, the same four: the armoured one alone is struck, for 75% more than that,
 * and nobody else loses anything or bleeds. LANE 2, the row and two armoured: the nearer one alone, for the same 75% more,
 * so the other counts as one of the others. LANE 3, the row and nobody armoured: all four as in lane 0. LANE 4, the row and
 * the armoured one with nobody beside it: as in lane 0.
 */
bool FCataclysmSunderingArcOntoOneTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	constexpr int32 Places = 4;
	const FVector Offsets[Places] = {FVector(1.5f * M, 0.0f, 0.0f), FVector(2.0f * M, 1.6f * M, 0.0f),
									 FVector(2.0f * M, -1.6f * M, 0.0f), FVector(2.8f * M, 0.0f, 0.0f)};
	enum class EKind : uint8 { Nobody, Light, Armoured };
	struct FLane
	{
		const TCHAR* What;
		bool bRow;
		EKind Kinds[Places];
		/** The place of the one enemy struck, or -1 when every enemy is. */
		int32 Alone;
		/** What that one loses, as a multiple of a light enemy's loss in lane 0. */
		float Times;
	};
	const FLane Lanes[] = {
		{TEXT("CONTROL without the row"), false, {EKind::Light, EKind::Light, EKind::Light, EKind::Armoured}, -1, 0.0f},
		{TEXT("an armoured enemy and three others"), true,
		 {EKind::Light, EKind::Light, EKind::Light, EKind::Armoured}, 3, 1.2f * 1.75f},
		{TEXT("two armoured enemies and two others"), true,
		 {EKind::Light, EKind::Armoured, EKind::Light, EKind::Armoured}, 1, 1.2f * 1.75f},
		{TEXT("nobody armoured"), true, {EKind::Light, EKind::Light, EKind::Light, EKind::Light}, -1, 0.0f},
		{TEXT("an armoured enemy alone"), true, {EKind::Nobody, EKind::Nobody, EKind::Nobody, EKind::Armoured}, 3, 1.2f},
	};
	float Blow = 0.0f;
	for (int32 Lane = 0; Lane < static_cast<int32>(UE_ARRAY_COUNT(Lanes)); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		ACataclysmEnemyCharacter* Stood[Places] = {};
		// THE FARTHEST PLACED FIRST, so the order they were made in is not the order of their distance.
		for (int32 Place = Places - 1; Place >= 0; --Place)
		{
			if (This.Kinds[Place] == EKind::Nobody)
			{
				continue;
			}
			const bool bArmoured = This.Kinds[Place] == EKind::Armoured;
			Stood[Place] = EnemyAt(World, Origin + Offsets[Place]);
			if (!TestNotNull(TEXT("set-up: an enemy"), Stood[Place]))
			{
				return false;
			}
			Stood[Place]->ArchetypeRow = FName(bArmoured ? TEXT("Brute") : TEXT("Hellhound"));
			if (!TestEqual(TEXT("set-up: it is heavily armoured as its archetype is"),
						   UCataclysmEnemyStrength::IsHeavilyArmoured(Stood[Place]), bArmoured))
			{
				return false;
			}
		}
		if (This.bRow)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeOntoOneArmouredPercentPerOtherStat, 25.0f, SunderingArcRowTags}});
		}
		UCataclysmStrikeSkill* Arc = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, SunderingArcCell,
																  SunderingArcTags, TEXT("Sundering Arc"), 307.0f);
		if (!TestTrue(TEXT("set-up: Sundering Arc is used"), UseAfresh(User, Arc, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("SUNDERING ARC lane %d, %s: lost %.1f, %.1f, %.1f, %.1f"), Lane, This.What,
								Stood[0] ? LostBy(Stood[0]) : -1.0f, Stood[1] ? LostBy(Stood[1]) : -1.0f,
								Stood[2] ? LostBy(Stood[2]) : -1.0f, Stood[3] ? LostBy(Stood[3]) : -1.0f));
		if (Lane == 0)
		{
			Blow = LostBy(Stood[0]);
			if (!TestTrue(TEXT("control: the arc strikes a light enemy"), Blow > 0.0f))
			{
				return false;
			}
		}
		for (int32 Place = 0; Place < Places; ++Place)
		{
			if (!Stood[Place])
			{
				continue;
			}
			const bool bStruck = This.Alone < 0 || This.Alone == Place;
			const float Wanted = !bStruck ? 0.0f
				: This.Alone == Place	  ? This.Times
				: This.Kinds[Place] == EKind::Armoured ? 1.2f
													   : 1.0f;
			TestEqual(*FString::Printf(TEXT("%s: WHAT THE ENEMY AT PLACE %d LOSES, IN LIGHT ENEMIES' BLOWS"), This.What, Place),
					  LostBy(Stood[Place]) / Blow, Wanted, 0.01f);
			TestEqual(*FString::Printf(TEXT("%s: and whether it bleeds, place %d"), This.What, Place),
					  Carries(Stood[Place], TEXT("Bleed")), bStruck);
		}
	}
	return true;
}

// ==========================================================================
// Gut Wire: WAR-DAG-H-2
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGutWireStandsForEachTest,
	"Cataclysm.FourthSkillEnchantment.GutWireCutsEachEnemyThatCrossesItOnceForFiveSecondsAndIsNotUsedUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Your Gut Wire is not used up: it cuts each enemy that crosses it, once each, for 5 seconds": `trap_cuts_each_for_seconds`,
 * 5. The wire is placed at the user's feet and armed at once; enemies within its 1.5 m cross it.
 *
 * LANE 0, the row: A is cut, bleeds, and is not cut again while it stands there; B, coming next, is cut as A was; C comes
 * four seconds later and is cut; five seconds after it was placed the wire has gone, and the Fervour it reserved is free.
 * LANE 1, the row with the enchantment already built for this skill (every enemy within 1 meter of the one that sets it
 * off): A and B, 0.9 m apart, are both cut by the one crossing, and B sets nothing off by itself afterwards; C, coming
 * beside them, is cut alone. LANE 2, CONTROL, no row: A uses the wire up, and B crosses nothing.
 */
bool FCataclysmGutWireStandsForEachTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float Cut = 0.0f;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		if (!TestNotNull(TEXT("set-up: a user"), User))
		{
			return false;
		}
		const FRow Stands = {UCataclysmSkillTemplate::TrapCutsEachForSecondsStat, 5.0f, GutWireRowTags};
		if (Lane == 0)
		{
			Wear(User, {Stands});
		}
		else if (Lane == 1)
		{
			Wear(User, {Stands, {UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 360.0f, GutWireRowTags}});
		}
		UCataclysmStrikeSkill* Wire = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, GutWireCell,
																   GutWireTags, TEXT("Gut Wire"), 288.0f);
		if (!TestTrue(TEXT("set-up: Gut Wire is used"), UseAfresh(User, Wire, ECataclysmAbilitySlot::Heavy)))
		{
			return false;
		}
		const TArray<ACataclysmMinion*> Placed = ACataclysmMinion::SkillTrapsOf(User);
		if (!TestEqual(TEXT("set-up: one wire is placed"), Placed.Num(), 1)
			|| !TestTrue(TEXT("set-up: armed at once"), Placed[0]->bSkillTrapArmed))
		{
			return false;
		}
		ACataclysmMinion* const Trap = Placed[0];
		const auto Stands_ = [Trap]() { return IsValid(Trap) && !Trap->IsActorBeingDestroyed(); };
		const float Reserved = UCataclysmCommand::ReservedFervourOf(User);
		TestTrue(TEXT("set-up: it reserves Fervour while it stands"), Reserved > 0.0f);

		// A STEPS OVER IT. A test world does not run a trap's own quarter-second step, so it is stepped by hand.
		ACataclysmEnemyCharacter* A = EnemyAt(World, Origin + FVector(1.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* B = Lane == 1 ? EnemyAt(World, Origin + FVector(1.0f * M, 0.9f * M, 0.0f)) : nullptr;
		if (!TestTrue(TEXT("set-up: the first enemies"), A && (B || Lane != 1))
			|| !TestTrue(TEXT("an enemy crossing it sets it off"), Trap->StepSkillTrap()))
		{
			return false;
		}
		const float OnA = LostBy(A);
		if (Lane == 0)
		{
			Cut = OnA;
		}
		TestTrue(TEXT("it is cut"), OnA > 0.0f);
		TestEqual(TEXT("for what the wire deals"), OnA / Cut, 1.0f, 0.01f);
		TestTrue(TEXT("and bleeds"), Carries(A, TEXT("Bleed")));

		if (Lane == 2)
		{
			TestFalse(TEXT("control: without the row the first enemy uses it up"), Stands_());
			TestEqual(TEXT("control: and its Fervour is free"), UCataclysmCommand::ReservedFervourOf(User), 0.0f, 0.01f);
			TestEqual(TEXT("control: no wire stands for the next enemy"), ACataclysmMinion::SkillTrapsOf(User).Num(), 0);
			continue;
		}
		if (!TestTrue(TEXT("THE WIRE IS NOT USED UP"), Stands_()))
		{
			return false;
		}
		TestEqual(TEXT("and still reserves what it did"), UCataclysmCommand::ReservedFervourOf(User), Reserved, 0.01f);

		if (Lane == 1)
		{
			TestEqual(TEXT("with the other enchantment the enemy beside it is cut as well"), LostBy(B) / Cut, 1.0f, 0.01f);
			TestFalse(TEXT("AND AN ENEMY CUT BESIDE ANOTHER SETS NOTHING OFF ITSELF"), Trap->StepSkillTrap());
			TestEqual(TEXT("the wire has gone off once"), Trap->SkillTrapTriggersMade, 1);
			ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(1.0f * M, -0.9f * M, 0.0f));
			if (!TestTrue(TEXT("a third enemy sets it off"), C && Trap->StepSkillTrap()))
			{
				return false;
			}
			TestEqual(TEXT("and is cut"), LostBy(C) / Cut, 1.0f, 0.01f);
			TestEqual(TEXT("THE FIRST, WITHIN A METRE OF IT, IS NOT CUT AGAIN"), LostBy(A), OnA, 0.01f);
			TestEqual(TEXT("nor the second"), LostBy(B) / Cut, 1.0f, 0.01f);
			continue;
		}

		TestFalse(TEXT("AN ENEMY IT HAS CUT DOES NOT SET IT OFF AGAIN"), Trap->StepSkillTrap());
		TestEqual(TEXT("and loses nothing more"), LostBy(A), OnA, 0.01f);
		B = EnemyAt(World, Origin + FVector(0.0f, 1.2f * M, 0.0f));
		if (!TestTrue(TEXT("THE NEXT ENEMY SETS IT OFF"), B && Trap->StepSkillTrap()))
		{
			return false;
		}
		TestEqual(TEXT("and is cut as the first was"), LostBy(B) / Cut, 1.0f, 0.01f);
		CataclysmTestWorld::RunClock(World, 4.0f);
		ACataclysmEnemyCharacter* C = EnemyAt(World, Origin + FVector(0.0f, -1.2f * M, 0.0f));
		if (!TestTrue(TEXT("four seconds later it still stands"), Stands_())
			|| !TestTrue(TEXT("and a third enemy sets it off"), C && Trap->StepSkillTrap()))
		{
			return false;
		}
		TestEqual(TEXT("and is cut as the first was"), LostBy(C) / Cut, 1.0f, 0.01f);
		CataclysmTestWorld::RunClock(World, 1.2f);
		TestFalse(TEXT("FIVE SECONDS AFTER IT WAS PLACED IT IS GONE"), Stands_());
		TestEqual(TEXT("and its Fervour is free"), UCataclysmCommand::ReservedFervourOf(User), 0.0f, 0.01f);
	}
	return true;
}

// ==========================================================================
// Molten Crush: DEM-HAM-H-5
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMoltenCrushOnTheDownedTest,
	"Cataclysm.FourthSkillEnchantment.MoltenCrushKeepsADownedEnemyDownTwoSecondsLongerForSixtyPercentMoreOnceAKnockdown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Molten Crush on an enemy that is knocked down does not knock it back: it deals 60% more damage and keeps it down 2 seconds
 * longer, once each time it is knocked down": `strike_more_to_the_downed_percent`, 60, and `strike_keeps_down_longer_seconds`,
 * 2. The enemy stands 2 m ahead of the user; where it is knocked down, something else did that first, for 3 seconds.
 *
 * LANE 0, CONTROL, no row, on the floor: struck, knocked back 3 m, and up again after its 3 seconds. LANE 1, the rows: 60%
 * more, not moved, down for 5 seconds from the start and immune to the next knockdown for 7, two more as well. A second
 * crush on the same knockdown is an ordinary one: no more damage, no longer, and it knocks it back. Knocked down anew once
 * the immunity has ended, it is struck for 60% more again. LANE 2, the rows and an enemy on its feet: struck as in lane 0 and
 * knocked back. LANE 3, the rows and 50 crowd control resistance, which halves the knockdown and what is added. LANE 4, the
 * rows, and the blow is evaded: nothing is added, and the next crush, which lands, still has the 60%.
 */
bool FCataclysmMoltenCrushOnTheDownedTest::RunTest(const FString&)
{
	using namespace CataclysmFourthSkillEnchantmentTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FGameplayTag Down = UCataclysmSkillEffects::KnockedDownTag();
	const FGameplayTag Immune = UCataclysmSkillEffects::StunImmuneTag();
	float Blow = 0.0f;
	for (int32 Lane = 0; Lane < 5; ++Lane)
	{
		const bool bRows = Lane != 0;
		const bool bDown = Lane != 2;
		const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
		const FVector At = Origin + FVector(2.0f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = UserAt(World, Origin);
		ACataclysmEnemyCharacter* Target = EnemyAt(World, At);
		if (!TestTrue(TEXT("set-up: a user and an enemy"), User && Target))
		{
			return false;
		}
		if (bRows)
		{
			Wear(User, {{UCataclysmStrikeSkill::StrikeMoreToTheDownedPercentStat, 60.0f, MoltenCrushRowTags},
						{UCataclysmStrikeSkill::StrikeKeepsDownLongerSecondsStat, 2.0f, MoltenCrushRowTags}});
		}
		if (Lane == 3)
		{
			Set(Target, UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(), 50.0f);
		}
		if (Lane == 4)
		{
			Set(Target, UCataclysmCombatAttributeSet::GetEvasionAttribute(), 50.0f);
		}
		UCataclysmStrikeSkill* Crush = Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, MoltenCrushCell,
																	MoltenCrushTags, TEXT("Molten Crush"), 300.0f);
		const auto KnockDown = [User, Target]()
		{
			return UCataclysmSkillEffects::ApplyKnockdown(User, Target, /*DurationSeconds=*/3.0f, /*DamageDealt=*/0.0f,
														  /*bKnockdownIsDesigned=*/true);
		};
		if (bDown && !TestTrue(TEXT("set-up: something else knocks it down"), KnockDown()))
		{
			return false;
		}
		const float DownFor = SecondsLeftOf(Target, Down);
		const float ImmuneFor = SecondsLeftOf(Target, Immune);
		{
			const CataclysmTestWorld::FScopedEvasionRoll Evasion(Lane == 4 ? 0.0f : 100.0f);
			if (!TestTrue(TEXT("set-up: Molten Crush is used"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
		}
		const float First = LostBy(Target);
		const float Moved = Apart(Target, At);
		const float DownAfter = SecondsLeftOf(Target, Down);
		const float ImmuneAfter = SecondsLeftOf(Target, Immune);
		AddInfo(FString::Printf(TEXT("MOLTEN CRUSH lane %d: lost %.1f, moved %.1f cm; down for %.2f s, then %.2f s; immune for "
									 "%.2f s, then %.2f s"),
								Lane, First, Moved, DownFor, DownAfter, ImmuneFor, ImmuneAfter));
		switch (Lane)
		{
		case 0:
			Blow = First;
			if (!TestTrue(TEXT("control: the blow lands"), Blow > 0.0f))
			{
				return false;
			}
			TestTrue(TEXT("control: it is knocked back"), Moved > 2.5f * M);
			TestEqual(TEXT("control: and is down no longer than it was"), DownAfter, 3.0f, 0.01f);
			TestEqual(TEXT("control: nor immune for longer"), ImmuneAfter, ImmuneFor, 0.01f);
			CataclysmTestWorld::RunClock(World, 3.1f);
			TestFalse(TEXT("control: it is up after its three seconds"), UCataclysmSkillEffects::IsKnockedDown(Target));
			break;
		case 1:
		{
			TestEqual(TEXT("AN ENEMY ON THE FLOOR TAKES 60% MORE"), First / Blow, 1.6f, 0.01f);
			TestTrue(TEXT("AND IS NOT KNOCKED BACK"), Moved < 5.0f);
			TestTrue(TEXT("it is set alight as anybody is"), Burns(Target));
			TestEqual(TEXT("IT STAYS DOWN TWO SECONDS LONGER"), DownAfter, 5.0f, 0.01f);
			TestEqual(TEXT("AND IS IMMUNE TO THE NEXT FOR TWO SECONDS LONGER"), ImmuneAfter, ImmuneFor + 2.0f, 0.01f);

			// THE SECOND CRUSH ON THE SAME KNOCKDOWN, in the same frame, so its fire has not ticked.
			if (!TestTrue(TEXT("set-up: Molten Crush is used again"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
			TestEqual(TEXT("A SECOND CRUSH ON THE SAME KNOCKDOWN TAKES NO MORE THAN AN ORDINARY ONE"),
					  (LostBy(Target) - First) / Blow, 1.0f, 0.01f);
			TestTrue(TEXT("and knocks it back"), Apart(Target, At) > 2.5f * M);
			TestEqual(TEXT("and keeps it down no longer"), SecondsLeftOf(Target, Down), 5.0f, 0.01f);

			CataclysmTestWorld::RunClock(World, 4.8f);
			TestTrue(TEXT("it is still down almost five seconds after it fell"),
					 UCataclysmSkillEffects::IsKnockedDown(Target));
			CataclysmTestWorld::RunClock(World, 0.4f);
			TestFalse(TEXT("and up after five"), UCataclysmSkillEffects::IsKnockedDown(Target));
			TestFalse(TEXT("and it cannot be knocked down again yet"), KnockDown());

			// AND A KNOCKDOWN LAID LATER IS ANOTHER ONE.
			CataclysmTestWorld::RunClock(World, 2.0f);
			Target->SetActorLocation(At);
			if (!TestTrue(TEXT("set-up: seven seconds after the first it is knocked down again"), KnockDown()))
			{
				return false;
			}
			const float Before = LostBy(Target);
			if (!TestTrue(TEXT("set-up: and struck again"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
			TestEqual(TEXT("THE NEXT KNOCKDOWN TAKES 60% MORE AGAIN"), (LostBy(Target) - Before) / Blow, 1.6f, 0.01f);
			TestEqual(TEXT("and lasts two seconds longer"), SecondsLeftOf(Target, Down), 5.0f, 0.01f);
			break;
		}
		case 2:
			TestEqual(TEXT("AN ENEMY ON ITS FEET IS STRUCK AS WITHOUT THE ROWS"), First / Blow, 1.0f, 0.01f);
			TestTrue(TEXT("and knocked back"), Moved > 2.5f * M);
			TestFalse(TEXT("and not knocked down"), UCataclysmSkillEffects::IsKnockedDown(Target));
			break;
		case 3:
			TestEqual(TEXT("set-up: half of its 3 seconds, by its resistance"), DownFor, 1.5f, 0.01f);
			TestEqual(TEXT("AND HALF OF THE TWO SECONDS IS ADDED"), DownAfter, 2.5f, 0.01f);
			TestEqual(TEXT("with the whole 60% more"), First / Blow, 1.6f, 0.01f);
			break;
		default:
			TestEqual(TEXT("set-up: the blow is evaded"), First, 0.0f, 0.01f);
			TestEqual(TEXT("AN EVADED BLOW ADDS NOTHING"), DownAfter, 3.0f, 0.01f);
			if (!TestTrue(TEXT("set-up: Molten Crush is used again"), UseAfresh(User, Crush, ECataclysmAbilitySlot::Heavy)))
			{
				return false;
			}
			TestEqual(TEXT("and the next, which lands, still deals the 60% more"), LostBy(Target) / Blow, 1.6f, 0.01f);
			TestEqual(TEXT("and still keeps it down"), SecondsLeftOf(Target, Down), 5.0f, 0.01f);
			break;
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
