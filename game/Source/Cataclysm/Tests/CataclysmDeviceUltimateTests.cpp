// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Algo/AnyOf.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The six Ultimates no trap and no gadget could cast until 2026-12-23: the spins that are channels (Pyroclasm,
 * Annihilator, Pandemic), the flickers (Everywhere at Once, Danse Macabre) and the charge (Pale Rider). The page told the
 * player "goes off as a trap" and nothing ever did.
 *
 * Ruled by the coordinating session, 2026-12-23: a copy deals about 400% in all, as the owner ruled for every copy of an
 * Ultimate that strikes many times; it never holds or moves the player; a trap's runs to its end after the trap is used up;
 * a gadget destroyed in the middle ends its own; and so does the end of the floor. The rules are at
 * `ACataclysmMinion::AsADeviceCasts`.
 */
namespace CataclysmDeviceUltimateTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	struct FUltimate
	{
		const TCHAR* DamageType;
		const TCHAR* Weapon;
		const TCHAR* Name;
		/** The strikes of a copy with one enemy in reach all along, a closing blow left out. */
		int32 Strikes;
	};
	const FUltimate Six[] = {
		{TEXT("Demonic"), TEXT("Greataxe"), TEXT("Pyroclasm"), 7},
		{TEXT("War"), TEXT("Greataxe"), TEXT("Annihilator"), 7},
		{TEXT("Pestilence"), TEXT("Fist"), TEXT("Pandemic"), 7},
		{TEXT("Demonic"), TEXT("Dagger"), TEXT("Everywhere at Once"), 13},
		{TEXT("Death"), TEXT("Sword"), TEXT("Danse Macabre"), 13},
		{TEXT("Death"), TEXT("Spear"), TEXT("Pale Rider"), 1},
	};

	/** A creature of the monsters' side with 50,000 health and nothing that lowers a blow. It deals nothing. */
	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(50000.0f);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		return Made;
	}

	float HealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** A possessed player holding one weapon, whose Ultimate slot is a trap, a gadget or neither. */
	struct FRig
	{
		FRig(UWorld* World, const FVector& Where, const TCHAR* DamageType, const TCHAR* Weapon)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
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
			Slots->SetDamageType(DamageType);
			Slots->EquipWeaponType(Weapon);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			const FCataclysmWeaponSkill* Held = Slots->GetAvailableSkills().FindByPredicate(
				[](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == ECataclysmAbilitySlot::Ultimate; });
			if (Held)
			{
				Ultimate = *Held;
				bUsable = true;
			}
		}

		/** The Ultimate slot becomes a trap or a gadget, by the stat the worn row grants. `AndHolds` is a second stat, of 1. */
		void Converts(const TCHAR* Stat, const TCHAR* AndHolds = nullptr) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Ultimate"), /*ErrorIfNotFound=*/false));
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.FindOrAdd(FName(Stat)).Modifiers.Add(Row);
			if (AndHolds)
			{
				Row.RequiredTags.Reset();
				Stats.FindOrAdd(FName(AndHolds)).Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		/** The copy that is striking, or null. */
		UCataclysmStrikeSkill* Copy() const
		{
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				UCataclysmStrikeSkill* Strike = Cast<UCataclysmStrikeSkill>(Spec.GetPrimaryInstance());
				if (Strike && Spec.IsActive() && Strike->bFreeRepeatHasOrigin)
				{
					return Strike;
				}
			}
			return nullptr;
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		FCataclysmWeaponSkill Ultimate;
		bool bUsable = false;
	};

	/** What one blow of 400% weapon damage takes from a creature like the device's, by the same player. Or nought. */
	float OneBlowOfFourHundred(FAutomationTestBase& Test, UWorld* World, const FRig& Rig)
	{
		const FVector At(60.0f * M, 30.0f * M, 0.0f);
		ACataclysmEnemyCharacter* Like = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
		FCataclysmWeaponSkill Blow = Rig.Ultimate;
		Blow.Shape = ECataclysmSkillShape::Strike;
		Blow.Params = FCataclysmSkillShapeParams();
		Blow.Params.RadiusCm = 5.0f * M;
		Blow.Params.AngleDegrees = 360.0f;
		Blow.DamagePercent = 400.0f;
		if (!Test.TestTrue(TEXT("set-up: one blow of 400%"),
						   Like && UCataclysmTriggeredSkill::Trigger(Rig.Player, Blow, Like->GetActorLocation(),
																	 /*DamageShare=*/1.0f, /*bPaysCost=*/false, &At)))
		{
			return 0.0f;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		const float Lost = 50000.0f - HealthOf(Like);
		Like->Destroy();
		return Lost;
	}

	/** A wall 3 metres wide and 40 centimetres thick, across the way east and west. */
	AActor* WallAt(UWorld* World, const FVector& Where)
	{
		AActor* Wall = World->SpawnActor<AActor>();
		if (Wall)
		{
			UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 150.0f, 400.0f));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(Where);
		}
		return Wall;
	}

	/** Cast the rig's Ultimate from a new gadget or a new trap at `At`, at `Enemy`; the device, or null with the reason. */
	ACataclysmMinion* CastFrom(FAutomationTestBase& Test, const FRig& Rig, const TCHAR* Name, bool bTrap, const FVector& At,
							   ACataclysmEnemyCharacter* Enemy)
	{
		Rig.Converts(bTrap ? UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat
						   : UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat);
		ACataclysmMinion* Device = bTrap
			? ACataclysmMinion::PlaceSkillTrap(Rig.Player, ECataclysmAbilitySlot::Ultimate, At)
			: ACataclysmMinion::PlaceSkillGadget(Rig.Player, ECataclysmAbilitySlot::Ultimate, At);
		if (!Test.TestNotNull(FString::Printf(TEXT("set-up: a %s for %s"), bTrap ? TEXT("trap") : TEXT("gadget"), Name),
							  Device))
		{
			return nullptr;
		}
		// A GADGET BY ITS OWN CLOCK, as in play: a cast asked for past the clock starts no wait, and the gadget would cast a
		// second time on its next step.
		const bool bCast = bTrap ? Device->TriggerSkillTrap(Enemy) : Device->StepSkillGadget();
		return Test.TestTrue(FString::Printf(TEXT("**the %s casts %s**"), bTrap ? TEXT("trap") : TEXT("gadget"), Name),
							 bCast) ? Device : nullptr;
	}

	/** Run the clock for `Seconds`, and the most swings the rig's copy was seen to have made meanwhile. */
	int32 RunAndCount(UWorld* World, const FRig& Rig, float Seconds)
	{
		int32 Most = 0;
		for (float Gone = 0.0f; Gone < Seconds; Gone += 0.05f)
		{
			if (const UCataclysmStrikeSkill* Copy = Rig.Copy())
			{
				Most = FMath::Max(Most, Copy->SwingsMade);
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return Most;
	}
}

#define CATACLYSM_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ==========================================================================
// 1. A trap and a gadget cast each of the six, for 400% in all, and the player is neither held nor moved
// ==========================================================================

CATACLYSM_TEST(FCataclysmDeviceUltimatesCastTest,
	"Cataclysm.DeviceUltimates.ATrapAndAGadgetCastEachOfTheSixForFourHundredPercentAndThePlayerIsNeitherHeldNorMoved")
{
	using namespace CataclysmDeviceUltimateTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	for (const FUltimate& Each : Six)
	{
		for (const bool bTrap : {false, true})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!TestNotNull(TEXT("set-up: a world"), World))
			{
				return false;
			}
			ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
			const FRig Rig(World, FVector::ZeroVector, Each.DamageType, Each.Weapon);
			const FVector At(0.0f, 30.0f * M, 0.0f);
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
			if (!TestTrue(FString::Printf(TEXT("set-up: a player holding %s, and an enemy"), Each.Name),
						  Rig.bUsable && Enemy)
				|| !TestEqual(TEXT("set-up: the skill in the Ultimate slot"), Rig.Ultimate.Name, FString(Each.Name)))
			{
				continue;
			}

			// WHAT ONE ENEMY TAKES IN ALL FROM A DEVICE'S COPY.
			const FCataclysmWeaponSkill Copied = ACataclysmMinion::AsADeviceCasts(Rig.Ultimate);
			// GRANTED, because the share asks the character that holds the skill what its rows say.
			const FGameplayAbilitySpecHandle Asked =
				Rig.System->GiveAbility(FGameplayAbilitySpec(UCataclysmStrikeSkill::StaticClass(), 1));
			const FGameplayAbilitySpec* Granted = Rig.System->FindAbilitySpecFromHandle(Asked);
			UCataclysmStrikeSkill* Stamped = Granted ? Cast<UCataclysmStrikeSkill>(Granted->GetPrimaryInstance()) : nullptr;
			if (!TestNotNull(TEXT("set-up: a strike to ask"), Stamped))
			{
				continue;
			}
			UCataclysmWeaponSkills::StampOnto(*Stamped, Copied);
			TestEqual(FString::Printf(TEXT("**a device's %s deals 400%% in all**"), Each.Name),
					  Stamped->PercentOneEnemyTakesInAll() * Stamped->ShareWhenMadeForItsUser(), 400.0f, 0.01f);
			Rig.System->ClearAbility(Asked);

			const FVector Stood = Rig.Player->GetActorLocation();
			// ONLY FOR THE TWO THAT DEAL NOTHING BUT THEIR BLOWS: the other four burn, bleed, poison or leave ground as well.
			const bool bOnlyBlows = Rig.Ultimate.Name == TEXT("Danse Macabre") || Rig.Ultimate.Name == TEXT("Pale Rider");
			const float OneBlow = bOnlyBlows ? OneBlowOfFourHundred(*this, World, Rig) : 0.0f;
			const float Before = HealthOf(Enemy);
			const ACataclysmMinion* const Device = CastFrom(*this, Rig, Each.Name, bTrap, At, Enemy);
			if (!Device)
			{
				continue;
			}
			// WHILE IT RUNS.
			TestFalse(FString::Printf(TEXT("**%s does not count the player as channelling**"), Each.Name),
					  Rig.System->IsChannelling());
			TestFalse(FString::Printf(TEXT("and %s does not make the player untouchable"), Each.Name),
					  UCataclysmSkillEffects::IsUntargetable(Rig.Player));
			TestTrue(FString::Printf(TEXT("**and with %s running the player can use another skill**"), Each.Name),
					 Rig.System->IsReadyToUse(ECataclysmAbilitySlot::Heavy));
			const int32 Swings = RunAndCount(World, Rig, 6.0f);
			if (!bTrap)
			{
				TestEqual(TEXT("set-up: the gadget cast once in that time"), Device->SkillGadgetCastsMade, 1);
			}
			TestEqual(FString::Printf(TEXT("%s leaves the player where they stood"), Each.Name),
					  Rig.Player->GetActorLocation(), Stood, 0.1f);
			TestTrue(FString::Printf(TEXT("**and it struck the enemy: %.1f lost**"), Before - HealthOf(Enemy)),
					 HealthOf(Enemy) < Before);
			if (bOnlyBlows && TestTrue(TEXT("set-up: one blow of 400% hurts"), OneBlow > 0.0f))
			{
				TestEqual(FString::Printf(TEXT("**what the %s's %s took is one blow of 400%%: %.1f and %.1f**"),
										  bTrap ? TEXT("trap") : TEXT("gadget"), Each.Name, Before - HealthOf(Enemy), OneBlow),
						  (Before - HealthOf(Enemy)) / OneBlow, 1.0f, 0.005f);
			}
			if (Each.Strikes > 1)
			{
				TestTrue(FString::Printf(TEXT("%s struck %d times, of %d and a closing blow"), Each.Name, Swings, Each.Strikes),
						 Swings >= Each.Strikes - 1 && Swings <= Each.Strikes + 1);
			}
			TestNull(FString::Printf(TEXT("and %s has ended"), Each.Name), Rig.Copy());
		}
	}
	return true;
}

// ==========================================================================
// 2. A flicker's copy strikes the enemies in turn, and none behind a wall; a charge's strikes a line
// ==========================================================================

CATACLYSM_TEST(FCataclysmDeviceUltimatesWhomTest,
	"Cataclysm.DeviceUltimates.AFlickersCopyStrikesTheEnemiesInTurnButNoneBehindAWallAndAChargesStrikesOneLine")
{
	using namespace CataclysmDeviceUltimateTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	// DANSE MACABRE, FROM A GADGET: one enemy 2 m east, one 6 m north, and one 4 m west behind a wall.
	const FRig Dancer(World, FVector::ZeroVector, TEXT("Death"), TEXT("Sword"));
	const FVector At(0.0f, 30.0f * M, 0.0f);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, At + FVector(0.0f, 6.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Hidden = EnemyAt(World, At + FVector(-4.0f * M, 0.0f, 0.0f));
	AActor* Wall = WallAt(World, At + FVector(-2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a player, three enemies and a wall"), Dancer.bUsable && Near && Far && Hidden && Wall))
	{
		return false;
	}
	if (!CastFrom(*this, Dancer, TEXT("Danse Macabre"), /*bTrap=*/false, At, Near))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 5.0f);
	const float NearLost = 50000.0f - HealthOf(Near);
	const float FarLost = 50000.0f - HealthOf(Far);
	// THIRTEEN STRIKES, THE NEARER FIRST: SEVEN AND SIX.
	TestTrue(FString::Printf(TEXT("the near enemy was struck: %.2f"), NearLost), NearLost > 0.0f);
	TestEqual(FString::Printf(TEXT("**and the far one six times for its seven: %.2f**"), FarLost), FarLost,
			  NearLost * 6.0f / 7.0f, 0.5f);
	TestEqual(TEXT("**the one behind the wall was not struck**"), HealthOf(Hidden), 50000.0f, 0.001f);

	// PALE RIDER, FROM A TRAP: 14 m from the trap toward the enemy that set it off, 2.5 m to each side.
	const FVector Home(100.0f * M, 0.0f, 0.0f);
	const FRig Rider(World, Home, TEXT("Death"), TEXT("Spear"));
	const FVector Trap = Home + FVector(0.0f, 30.0f * M, 0.0f);
	ACataclysmEnemyCharacter* First = EnemyAt(World, Trap + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Last = EnemyAt(World, Trap + FVector(13.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beside = EnemyAt(World, Trap + FVector(6.0f * M, 5.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Behind = EnemyAt(World, Trap + FVector(-5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the rider and four enemies"), Rider.bUsable && First && Last && Beside && Behind)
		|| !CastFrom(*this, Rider, TEXT("Pale Rider"), /*bTrap=*/true, Trap, First))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("**the enemy 2 m along the line is struck**"), HealthOf(First) < 50000.0f);
	TestEqual(TEXT("**and the one 13 m along it as hard**"), HealthOf(Last), HealthOf(First), 0.01f);
	TestEqual(TEXT("one 5 m beside the line is not"), HealthOf(Beside), 50000.0f, 0.001f);
	TestEqual(TEXT("nor one behind the trap"), HealthOf(Behind), 50000.0f, 0.001f);
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	TestTrue(TEXT("**both on the line are Crippled**"), UCataclysmSkillEffects::HasTag(First, Cripple)
			 && UCataclysmSkillEffects::HasTag(Last, Cripple));
	TestFalse(TEXT("control: the one beside it is not"), UCataclysmSkillEffects::HasTag(Beside, Cripple));
	return true;
}

// ==========================================================================
// 2b. A flicker's copy is cast only at an enemy no wall hides, and with none a gadget keeps its cast
// ==========================================================================

CATACLYSM_TEST(FCataclysmDeviceUltimatesWallTest,
	"Cataclysm.DeviceUltimates.AGadgetHoldingAFlickerCastsAtNobodyBehindAWallAndWaitsWithItsCastReady")
{
	using namespace CataclysmDeviceUltimateTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FRig Rig(World, FVector::ZeroVector, TEXT("Death"), TEXT("Sword"));
	const FVector At(0.0f, 30.0f * M, 0.0f);
	ACataclysmEnemyCharacter* Hidden = EnemyAt(World, At + FVector(-4.0f * M, 0.0f, 0.0f));
	AActor* Wall = WallAt(World, At + FVector(-2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a player, an enemy and a wall"), Rig.bUsable && Hidden && Wall))
	{
		return false;
	}
	// AND THE ROW "Your gadgets prioritize the highest HP enemy within their range", so both choices are asked.
	Rig.Converts(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, ACataclysmMinion::GadgetsTargetMostHealthStat);
	ACataclysmMinion* Gadget = ACataclysmMinion::PlaceSkillGadget(Rig.Player, ECataclysmAbilitySlot::Ultimate, At);
	if (!TestNotNull(TEXT("set-up: a gadget"), Gadget))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the enemy is within the skill's reach"),
			 Gadget->MostHealthWithin(Gadget->SkillGadgetReachCm(Rig.Ultimate)) == Hidden);
	TestFalse(TEXT("**with its only enemy behind a wall it casts nothing**"), Gadget->StepSkillGadget());
	TestTrue(TEXT("**and a volley would be fired at nobody**"), Gadget->VolleyTargets().IsEmpty());
	TestEqual(TEXT("no cast is counted"), Gadget->SkillGadgetCastsMade, 0);
	// AND NEITHER DOES A FLICKER BOLTED ONTO A GADGET that aims at the hidden enemy: what `AbsorbGadget` adds for one.
	Gadget->BoltedAttacks.Add({ECataclysmAbilitySlot::Ultimate, 0.0f});
	TestEqual(TEXT("**a bolted flicker is not cast at the hidden enemy**"), Gadget->FireBoltedAttacksAt(Hidden), 0);

	// ONE IN SIGHT, further off and with less health: it is the one, and at once, because no wait was spent.
	ACataclysmEnemyCharacter* Seen = EnemyAt(World, At + FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a second enemy"), Seen))
	{
		return false;
	}
	Seen->SetHealth(20000.0f);
	TestEqual(TEXT("**a volley would be fired at the one in sight**"), Gadget->VolleyTargets().Num(), 1);
	TestTrue(TEXT("**and on the next step it casts**"), Gadget->StepSkillGadget());
	TestTrue(TEXT("**at the one in sight**"), Gadget->LastSkillStartedAt.Get() == Seen);
	Gadget->LastSkillStartedAt = nullptr;
	TestEqual(TEXT("**and a bolted flicker told to aim at the hidden enemy is cast**"), Gadget->FireBoltedAttacksAt(Hidden), 1);
	TestTrue(TEXT("**at the one in sight instead**"), Gadget->LastSkillStartedAt.Get() == Seen);
	return true;
}

// ==========================================================================
// 3. What ends a copy: its gadget destroyed, or the floor's end, and not the trap being used up
// ==========================================================================

CATACLYSM_TEST(FCataclysmDeviceUltimatesEndTest,
	"Cataclysm.DeviceUltimates.ADestroyedGadgetEndsItsCopyATrapsRunsOnAndTheFloorsEndEndsBoth")
{
	using namespace CataclysmDeviceUltimateTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FRig Rig(World, FVector::ZeroVector, TEXT("War"), TEXT("Greataxe"));
	const FVector At(0.0f, 30.0f * M, 0.0f);
	const FVector Beside = At + FVector(2.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Beside);
	if (!TestTrue(TEXT("set-up: a player holding Annihilator, and an enemy"), Rig.bUsable && Enemy))
	{
		return false;
	}

	// A GADGET, DESTROYED AFTER A SECOND.
	ACataclysmMinion* Gadget = CastFrom(*this, Rig, TEXT("Annihilator"), /*bTrap=*/false, At, Enemy);
	if (!Gadget)
	{
		return false;
	}
	const int32 WhileItStood = RunAndCount(World, Rig, 1.1f);
	TestTrue(FString::Printf(TEXT("set-up: %d swings in 1.1 s"), WhileItStood), WhileItStood >= 2 && Rig.Copy());
	Gadget->Destroy();
	const int32 AfterIt = RunAndCount(World, Rig, 0.6f);
	TestTrue(TEXT("**and with the gadget destroyed no swing more is made**"), AfterIt <= WhileItStood);
	TestNull(TEXT("**and its copy has ended**"), Rig.Copy());

	// A TRAP, USED UP BY THE CAST ITSELF.
	ACataclysmMinion* Trap = CastFrom(*this, Rig, TEXT("Annihilator"), /*bTrap=*/true, At, Enemy);
	if (!Trap)
	{
		return false;
	}
	const TWeakObjectPtr<ACataclysmMinion> WasTheTrap = Trap;
	const int32 Whole = RunAndCount(World, Rig, 5.0f);
	TestTrue(TEXT("set-up: the trap is used up"), !WasTheTrap.IsValid() || WasTheTrap->IsActorBeingDestroyed());
	TestTrue(FString::Printf(TEXT("**and its copy ran on to its end: %d swings**"), Whole), Whole >= 6);

	// AND THE FLOOR'S END, in the middle of a trap's copy.
	if (!CastFrom(*this, Rig, TEXT("Annihilator"), /*bTrap=*/true, At, Enemy))
	{
		return false;
	}
	RunAndCount(World, Rig, 1.1f);
	TestNotNull(TEXT("set-up: the third copy is striking"), Rig.Copy());
	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/true);
	TestNull(TEXT("**the floor's end ends it**"), Rig.Copy());

	// AND A RACK OF THROWS, WHICH IS NO STRIKE: Butcher's Bill, thirty axes over eight seconds.
	const FVector Away(100.0f * M, 0.0f, 0.0f);
	const FRig Thrower(World, Away, TEXT("Demonic"), TEXT("Axe"));
	ACataclysmEnemyCharacter* Target = EnemyAt(World, Away + Beside);
	const auto Throws = [&Thrower]()
	{
		for (const FGameplayAbilitySpec& Spec : Thrower.System->GetActivatableAbilities())
		{
			const UCataclysmProjectileSkill* Rack = Cast<UCataclysmProjectileSkill>(Spec.GetPrimaryInstance());
			if (Rack && Spec.IsActive() && Rack->bFreeRepeatHasOrigin)
			{
				return true;
			}
		}
		return false;
	};
	if (!TestTrue(TEXT("set-up: a player holding Butcher's Bill, and an enemy"),
				  Thrower.bUsable && Target && Thrower.Ultimate.Name == TEXT("Butcher's Bill")))
	{
		return false;
	}
	ACataclysmMinion* Throwing = CastFrom(*this, Thrower, TEXT("Butcher's Bill"), /*bTrap=*/false, Away + At, Target);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("set-up: the gadget's rack is throwing"), Throwing && Throws());
	if (Throwing)
	{
		Throwing->Destroy();
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestFalse(TEXT("**a destroyed gadget's rack throws no more**"), Throws());
	CastFrom(*this, Thrower, TEXT("Butcher's Bill"), /*bTrap=*/true, Away + At, Target);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("set-up: the trap's rack is throwing"), Throws());
	UCataclysmFloorContents::ClearTheFloor(*World, /*bCarryFollowers=*/true);
	TestFalse(TEXT("**and the floor's end ends a trap's**"), Throws());
	return true;
}

// ==========================================================================
// "Your ultimate ability applies its effect twice", for the eleven no row may cast a second time (2026-12-23)
// ==========================================================================

namespace CataclysmDeviceUltimateTest
{
	const FUltimate MadeTwice[] = {
		{TEXT("Demonic"), TEXT("Greataxe"), TEXT("Pyroclasm"), 7},
		{TEXT("War"), TEXT("Greataxe"), TEXT("Annihilator"), 7},
		{TEXT("Pestilence"), TEXT("Fist"), TEXT("Pandemic"), 7},
		{TEXT("Demonic"), TEXT("Dagger"), TEXT("Everywhere at Once"), 13},
		{TEXT("Death"), TEXT("Sword"), TEXT("Danse Macabre"), 13},
		{TEXT("Death"), TEXT("Spear"), TEXT("Pale Rider"), 1},
		{TEXT("Demonic"), TEXT("Fist"), TEXT("Living Pyre"), 6},
		{TEXT("Demonic"), TEXT("Greatsword"), TEXT("The Whole Weight"), 1},
		{TEXT("War"), TEXT("Greatsword"), TEXT("Warlord's Decree"), 1},
		{TEXT("War"), TEXT("Axe"), TEXT("Skull Splitter"), 1},
		{TEXT("War"), TEXT("Warhammer"), TEXT("Worldbreaker"), 1},
	};

	/** What one enemy 2 m ahead loses to one use of the Ultimate, with the row worn or not. Negative when it was not used. */
	float LostToOneUse(FAutomationTestBase& Test, const FUltimate& Each, bool bTwice)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return -1.0f;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FRig Rig(World, FVector::ZeroVector, Each.DamageType, Each.Weapon);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
		if (!Rig.bUsable || !Enemy || Rig.Ultimate.Name != Each.Name)
		{
			return -1.0f;
		}
		if (bTwice)
		{
			FCataclysmPoolAction Row;
			Row.Event = FName(TEXT("skill_use"));
			Row.Percent = 100.0f;
			Row.bRepeatSkill = true;
			Row.RepeatSharePercent = 100.0f;
			Row.TriggerKey = FName(TEXT("Test:ultimate twice"));
			Row.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Ultimate"), /*ErrorIfNotFound=*/false));
			Rig.System->SetPoolActions({Row});
		}
		UCataclysmSkillTemplate* Held = nullptr;
		FGameplayAbilitySpecHandle Handle;
		for (const FGameplayAbilitySpec& Spec : Rig.System->GetActivatableAbilities())
		{
			UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillName == Each.Name)
			{
				Held = Skill;
				Handle = Spec.Handle;
			}
		}
		if (!Held)
		{
			return -1.0f;
		}
		Test.TestTrue(FString::Printf(TEXT("%s makes its repeat itself"), Each.Name), Held->MakesItsRepeatItself());
		Held->FervourCostOverride = 0.0f;
		Held->ManaCostOverride = 0.0f;
		const float Before = HealthOf(Enemy);
		if (!Rig.System->TryActivateAbility(Handle))
		{
			return -1.0f;
		}
		Test.TestEqual(FString::Printf(TEXT("%s: the use takes the repeat as its own"), Each.Name), Held->MadeTwiceShare,
					   bTwice ? 1.0f : 0.0f);
		// NOTHING MOVES A CHARACTER IN A WORLD THAT IS NOT TICKED, so a charge is carried here at its own speed.
		const bool bRides = Held->Params.MovementMode == ECataclysmMovementMode::Charge && Held->Params.Duration > 0.0f;
		const float RideCmPerSecond = bRides ? Held->Params.RangeCm / Held->Params.Duration : 0.0f;
		for (float Gone = 0.0f; Gone < 12.0f; Gone += 0.05f)
		{
			if (bRides && Held->IsActive())
			{
				Rig.Player->SetActorLocation(Rig.Player->GetActorLocation() + FVector(RideCmPerSecond * 0.05f, 0.0f, 0.0f));
			}
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		Test.TestFalse(FString::Printf(TEXT("%s has ended"), Each.Name), Held->IsActive());
		return Before - HealthOf(Enemy);
	}
}

/**
 * The row did nothing for these eleven until 2026-12-23: it asked for a second use, and none of them may be used a second
 * time by a row, because it would hold or move the player again. Now each makes the second effect within its own use.
 * Measured on one enemy in reach all along: about twice the damage. Not exactly, because the first of two blows leaves a
 * burn, a wound, an armour loss or "takes 40% more damage" that the second one meets. LIVING PYRE'S BURN IS NOT DOUBLED,
 * because an enemy carries one burn of a player, which every strike only renews: 12 strikes for 6, and the same burn beside
 * them, which is about a third of what it deals to one enemy.
 */
CATACLYSM_TEST(FCataclysmUltimatesTwiceTest,
	"Cataclysm.UltimatesTwice.ElevenUltimatesThatHoldOrMoveTheirUserDealAboutTwiceAsMuchWhenTheirEffectAppliesTwice")
{
	using namespace CataclysmDeviceUltimateTest;
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	for (const FUltimate& Each : MadeTwice)
	{
		const float Once = LostToOneUse(*this, Each, /*bTwice=*/false);
		const float Twice = LostToOneUse(*this, Each, /*bTwice=*/true);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s was used and hurt (%.1f and %.1f)"), Each.Name, Once, Twice),
					  Once > 0.0f && Twice > 0.0f))
		{
			continue;
		}
		const float Ratio = Twice / Once;
		TestTrue(FString::Printf(TEXT("**%s made twice takes about twice as much: %.1f and %.1f, %.2f times**"), Each.Name,
								 Once, Twice, Ratio),
				 Ratio >= (FCString::Strcmp(Each.Name, TEXT("Living Pyre")) == 0 ? 1.6f : 1.75f) && Ratio <= 2.6f);
	}

	// AND NO OTHER SKILL OF THE GAME DOES SO: each either repeats as a use of its own or is one the owner has yet to rule on.
	int32 Found = 0;
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	for (const TCHAR* Type : {TEXT("Demonic"), TEXT("War"), TEXT("Death"), TEXT("Pestilence"), TEXT("Void")})
	{
		for (const FCataclysmWeaponSkill& Skill : UCataclysmWeaponSkills::SkillsOfDamageType(Table, Type))
		{
			const TSubclassOf<UCataclysmGameplayAbility> Class = UCataclysmWeaponSkills::TemplateFor(Skill.Shape);
			UCataclysmSkillTemplate* Made =
				Class ? NewObject<UCataclysmSkillTemplate>(GetTransientPackage(), Class.Get()) : nullptr;
			if (!Made)
			{
				continue;
			}
			UCataclysmWeaponSkills::StampOnto(*Made, Skill);
			if (Made->MakesItsRepeatItself())
			{
				++Found;
				TestTrue(FString::Printf(TEXT("%s is one of the eleven"), *Skill.Name),
						 Algo::AnyOf(MadeTwice, [&Skill](const FUltimate& One) { return Skill.Name == One.Name; }));
			}
		}
	}
	TestEqual(TEXT("eleven of them"), Found, static_cast<int32>(UE_ARRAY_COUNT(MadeTwice)));
	return true;
}

#undef CATACLYSM_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
