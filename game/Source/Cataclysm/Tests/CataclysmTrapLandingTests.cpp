// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * WHERE A TRAP'S CAST COMES DOWN. "Centered on the triggering enemy", says the row that makes a Special, a Support or an
 * Ultimate a trap. A skill placed at a point came down a whole range past that enemy until 2026-12-23, because the trap casts
 * it from the enemy's place and aims at the same place, and an aim of no length was answered with the whole range.
 *
 * In every case below one more enemy stands where the skill came down before, and must be left alone.
 */
namespace CataclysmTrapLandingTest
{
	using namespace CataclysmVoidLastSkillsTest;

	FVector TrapMetres(float East, float North) { return FVector(East * LastVoidMetre, North * LastVoidMetre, 0.0f); }

	/** A possessed player holding one weapon, one slot of which is a trap or a gadget. */
	struct FTrapper
	{
		FTrapper(UWorld* World, const TCHAR* DamageType, const TCHAR* Weapon, ECataclysmAbilitySlot InSlot,
				 const TCHAR* SlotTag, const TCHAR* ConvertsStat)
			: Slot(InSlot)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(TrapMetres(0.0f, -40.0f), FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			UCataclysmAbilitySystemComponent* const System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmWeaponSlotsComponent* const Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(DamageType);
			Slots->EquipWeaponType(Weapon);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);

			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(SlotTag), /*ErrorIfNotFound=*/false));
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.FindOrAdd(FName(ConvertsStat)).Modifiers.Add(Row);
			System->SetStatInputs(MoveTemp(Stats));

			if (const FCataclysmWeaponSkill* const Held = Slots->GetAvailableSkills().FindByPredicate(
					[InSlot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == InSlot; }))
			{
				Holds = Held->Name;
			}
		}

		~FTrapper()
		{
			if (IsValid(Player))
			{
				Player->Destroy();
			}
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::None;
		/** The name of the skill the slot holds. */
		FString Holds;
	};

	/** Let the cast land: a delay of 1.5 seconds runs out, and whatever flies arrives. */
	void TrapCastLands(UWorld* World)
	{
		LastVoidFlyEveryShot(World);
		CataclysmTestWorld::RunClock(World, 1.7f);
		LastVoidFlyEveryShot(World);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTrapLandsOnItsEnemyTest,
	"Cataclysm.TrapLanding.ASkillPlacedAtAPointComesDownOnTheEnemyThatSetTheTrapOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Snatch, No Way Out and Fallen Moon strike at once or after a delay; Dark Star flies and bursts; Catapult Stone is lobbed;
 * Gravity Well leaves ground. Each from a trap 2.5 m west of the enemy that sets it off. The second enemy stands the skill's
 * whole range farther east.
 */
bool FCataclysmTrapLandsOnItsEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmTrapLandingTest;
	struct FCase
	{
		const TCHAR* Name;
		const TCHAR* DamageType;
		const TCHAR* Weapon;
		ECataclysmAbilitySlot Slot;
		const TCHAR* SlotTag;
		float RangeMetres;
	};
	for (const FCase& Each : {
			 FCase{TEXT("Snatch"), TEXT("Void"), TEXT("Whip"), ECataclysmAbilitySlot::Special, TEXT("Slot.Special"), 14.0f},
			 FCase{TEXT("No Way Out"), TEXT("Void"), TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, TEXT("Slot.Ultimate"), 14.0f},
			 FCase{TEXT("Fallen Moon"), TEXT("Void"), TEXT("Warhammer"), ECataclysmAbilitySlot::Ultimate, TEXT("Slot.Ultimate"), 8.0f},
			 FCase{TEXT("Dark Star"), TEXT("Void"), TEXT("Greatsword"), ECataclysmAbilitySlot::Special, TEXT("Slot.Special"), 12.0f},
			 FCase{TEXT("Catapult Stone"), TEXT("War"), TEXT("Warhammer"), ECataclysmAbilitySlot::Special, TEXT("Slot.Special"), 12.0f},
			 FCase{TEXT("Gravity Well"), TEXT("Void"), TEXT("Staff"), ECataclysmAbilitySlot::Support, TEXT("Slot.Support"), 14.0f}})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FTrapper Who(World, Each.DamageType, Each.Weapon, Each.Slot, Each.SlotTag,
					 UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat);
		if (!TestEqual(TEXT("set-up: the skill the slot holds"), Who.Holds, FString(Each.Name)))
		{
			continue;
		}
		const FVector SetsItOff = TrapMetres(2.5f, 0.0f);
		FLastVoidCreature Struck(World, SetsItOff);
		FLastVoidCreature Beyond(World, SetsItOff + TrapMetres(Each.RangeMetres, 0.0f));
		ACataclysmMinion* const Trap = ACataclysmMinion::PlaceSkillTrap(Who.Player, Each.Slot, FVector::ZeroVector);
		if (!TestNotNull(FString::Printf(TEXT("set-up: a trap for %s"), Each.Name), Trap))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: the trap casts it"), Each.Name), Trap->TriggerSkillTrap(Struck.Actor));
		TrapCastLands(World);
		// GRAVITY WELL DEALS NO DAMAGE, it draws and slows: whom it reaches is slowed.
		const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(TEXT("Cripple"));
		const bool bSlowsOnly = Each.Slot == ECataclysmAbilitySlot::Support;
		const bool bReached = bSlowsOnly ? Cripple.IsValid() && Struck.System->HasMatchingGameplayTag(Cripple) : Struck.Lost() > 0.0f;
		TestTrue(FString::Printf(TEXT("**%s reaches the enemy that set it off**"), Each.Name), bReached);
		TestFalse(FString::Printf(TEXT("%s: and slows not the one a whole range farther"), Each.Name),
				  bSlowsOnly && Beyond.System->HasMatchingGameplayTag(Cripple));
		TestEqual(FString::Printf(TEXT("**%s leaves the one a whole range farther alone**"), Each.Name), Beyond.Lost(), 0.0f, 0.01f);
		TestTrue(FString::Printf(TEXT("%s: and moves it nowhere"), Each.Name),
				 Beyond.From(SetsItOff + TrapMetres(Each.RangeMetres, 0.0f)) < 1.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTrapLandsAtItsOwnPlaceTest,
	"Cataclysm.TrapLanding.WithNoEnemyNamedItComesDownOnTheTrap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Set off by something else than an enemy, a trap casts at its own place: Snatch strikes one 2 m from it, not one 14 m east. */
bool FCataclysmTrapLandsAtItsOwnPlaceTest::RunTest(const FString&)
{
	using namespace CataclysmTrapLandingTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FTrapper Who(World, TEXT("Void"), TEXT("Whip"), ECataclysmAbilitySlot::Special, TEXT("Slot.Special"),
				 UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat);
	FLastVoidCreature Beside(World, TrapMetres(0.0f, 2.0f));
	FLastVoidCreature Beyond(World, TrapMetres(14.0f, 0.0f));
	ACataclysmMinion* const Trap =
		ACataclysmMinion::PlaceSkillTrap(Who.Player, ECataclysmAbilitySlot::Special, FVector::ZeroVector);
	if (!TestNotNull(TEXT("set-up: a trap"), Trap))
	{
		return false;
	}
	TestTrue(TEXT("the trap casts it"), Trap->TriggerSkillTrap(nullptr));
	TrapCastLands(World);
	TestTrue(TEXT("**the one beside the trap is struck**"), Beside.Lost() > 0.0f);
	TestEqual(TEXT("**and the one 14 m east is not**"), Beyond.Lost(), 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTrapLandingLeavesDirectionsTest,
	"Cataclysm.TrapLanding.AGadgetStillAimsAtItsEnemyAndAThrowFromATrapStillFliesItsWholeRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT DOES NOT CHANGE. A gadget's Snatch comes down on an enemy 8 m from the gadget and not on the gadget. Soul Lance, which
 * flies its whole 14 m through everything, still does from a trap: past the enemy that set it off, away from the trap.
 */
bool FCataclysmTrapLandingLeavesDirectionsTest::RunTest(const FString&)
{
	using namespace CataclysmTrapLandingTest;
	for (const bool bGadget : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		FTrapper Who(World, bGadget ? TEXT("Void") : TEXT("Death"), bGadget ? TEXT("Whip") : TEXT("Spear"),
					 ECataclysmAbilitySlot::Special, TEXT("Slot.Special"),
					 bGadget ? UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat
							 : UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat);
		if (!TestEqual(TEXT("set-up: the skill the slot holds"), Who.Holds, FString(bGadget ? TEXT("Snatch") : TEXT("Soul Lance"))))
		{
			continue;
		}
		if (bGadget)
		{
			FLastVoidCreature Aimed(World, TrapMetres(8.0f, 0.0f));
			ACataclysmMinion* const Gadget =
				ACataclysmMinion::PlaceSkillGadget(Who.Player, ECataclysmAbilitySlot::Special, FVector::ZeroVector);
			if (TestNotNull(TEXT("set-up: a gadget"), Gadget))
			{
				TestTrue(TEXT("the gadget casts it"), Gadget->StepSkillGadget());
				TrapCastLands(World);
				TestTrue(TEXT("**its enemy 8 m away is struck**"), Aimed.Lost() > 0.0f);
				TestTrue(TEXT("and held where it stood"), Aimed.From(TrapMetres(8.0f, 0.0f)) < 50.0f);
			}
			continue;
		}
		FLastVoidCreature SetsItOff(World, TrapMetres(2.5f, 0.0f));
		FLastVoidCreature Past(World, TrapMetres(12.0f, 0.0f));
		ACataclysmMinion* const Trap =
			ACataclysmMinion::PlaceSkillTrap(Who.Player, ECataclysmAbilitySlot::Special, FVector::ZeroVector);
		if (TestNotNull(TEXT("set-up: a trap"), Trap))
		{
			TestTrue(TEXT("the trap casts it"), Trap->TriggerSkillTrap(SetsItOff.Actor));
			TrapCastLands(World);
			TestTrue(TEXT("**the enemy 9.5 m past it, away from the trap, is struck**"), Past.Lost() > 0.0f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
