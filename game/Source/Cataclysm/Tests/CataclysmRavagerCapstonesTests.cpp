// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmDelayedDamage.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmNeverLetsGo.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmReadyUltimate.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

/**
 * The Ravager's six new capstone options of 2026-12-22, whose sentences the owner approved on 2026-12-21: what each does, on
 * a possessed level 100 Demonic player who took it through `SetPassiveAllocation`, with a control beside each.
 *
 * NO ROW HERE IS WRITTEN BY HAND, so an option whose generated row is missing or wrong fails in play and not only in a row
 * check.
 */
namespace CataclysmRavagerCapstonesTest
{
	using Vital = UCataclysmVitalAttributeSet;

	/** Metres to centimetres. */
	constexpr float Cm = 100.0f;

	/** A possessed level 100 Demonic player at the origin, its controller the game's own. */
	struct FCapstonePlayer
	{
		explicit FCapstonePlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(TEXT("Greataxe")), FName(TEXT("Demonic")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			Equipment = Character->GetEquipment();
		}

		bool IsUsable() const { return State && Controller && Character && System && Equipment; }

		/** Hold exactly this option of this capstone, or nothing, at full health with no energy shield. */
		void Take(const TCHAR* Capstone, int32 Option) const
		{
			FCataclysmPassiveAllocation Allocation;
			if (Capstone)
			{
				Allocation.Add(FName(Capstone), 1);
				Allocation.SetChosenOption(FName(Capstone), Option);
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			SetHealth(MaxHealth());
		}

		/** A strike in this slot at the character's whole weapon damage, of `Radius` metres all round. */
		UCataclysmStrikeSkill* GrantStrike(ECataclysmAbilitySlot Slot, float Radius) const
		{
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), Slot, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Strike)
			{
				Strike->SkillName = TEXT("Test Strike");
				Strike->Params = UCataclysmSkillShapes::ParseParams(FString::Printf(TEXT("Radius=%.1f; Angle=360"), Radius));
				Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
				Strike->DamagePercentOverride = 100.0f;
			}
			return Strike;
		}

		/** A charge of a second and a half in the Movement slot, begun now. Null when it did not begin. */
		UCataclysmMovementSkill* BeginACharge() const
		{
			constexpr ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::Movement;
			const FGameplayAbilitySpecHandle Handle =
				System->GiveAbilityInSlot(UCataclysmMovementSkill::StaticClass(), Slot, /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmMovementSkill* Charge = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Charge)
			{
				return nullptr;
			}
			Charge->SkillName = TEXT("Test Charge");
			Charge->Params = UCataclysmSkillShapes::ParseParams(TEXT("Mode=Charge; Range=14; Radius=2.5; Duration=1.5"));
			System->SetNumericAttributeBase(Vital::GetManaAttribute(),
											System->GetNumericAttribute(Vital::GetMaxManaAttribute()));
			System->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(Slot)));
			return System->TryActivateAbility(Handle) && Charge->IsActive() ? Charge : nullptr;
		}

		/** Use `Skill` once from start to end, its cost and its cooldown out of the way. */
		bool Use(UWorld* World, UCataclysmSkillTemplate* Skill, ECataclysmAbilitySlot Slot) const
		{
			System->SetNumericAttributeBase(Vital::GetManaAttribute(),
											System->GetNumericAttribute(Vital::GetMaxManaAttribute()));
			System->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(Slot)));
			const bool bUsed = System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
			CataclysmTestWorld::RunClock(World, 2.0f);
			return bUsed;
		}

		float MaxHealth() const { return System->GetNumericAttribute(Vital::GetMaxHealthAttribute()); }
		float Health() const { return System->GetNumericAttribute(Vital::GetHealthAttribute()); }
		void SetHealth(float Now) const { System->SetNumericAttributeBase(Vital::GetHealthAttribute(), Now); }

		/** The armour the character's hits are met with. */
		float Armour() const
		{
			return System->StatForSkill(FName(TEXT("armor")), FGameplayTagContainer(),
										System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetArmorAttribute()));
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/** A creature on the monsters' side at (X, Y) metres holding `Health`, with no defences and no attack. */
	ACataclysmEnemyCharacter* CapstoneCreatureAt(UWorld* World, float X, float Y, float Health = 1000000.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * Cm, Y * Cm, 0.0f), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	float CapstoneHealthOf(const ACataclysmEnemyCharacter* Who)
	{
		return Who->GetAbilitySystemComponent()->GetNumericAttribute(Vital::GetHealthAttribute());
	}

	/** A melee attack's hit, which always lands and is never critical. Armour and resistance lessen it. */
	void CapstoneMeleeHit(AActor* From, AActor* To, float Damage)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bIsMelee = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeRetaliatedAgainst = true;
		UCataclysmSkillEffects::ApplyHit(From, To, Damage, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee")), Delivery);
	}

	/** A hit nothing lessens, evades, blocks or makes critical, so it takes what it says. */
	void CapstoneHit(AActor* From, AActor* To, float Damage, bool bTick = false)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bCannotBeMitigated = true;
		Delivery.bCannotBeEvaded = true;
		Delivery.bCannotCriticallyStrike = true;
		Delivery.bCannotBeRetaliatedAgainst = true;
		Delivery.bCarriesNoWeaponSubType = true;
		Delivery.bIsDamageOverTime = bTick;
		UCataclysmSkillEffects::ApplyDirectDamage(From, To, Damage, Delivery);
	}
}

#define CATACLYSM_RAVAGER_CAPSTONE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** The world, the player and the way out, which every test of the group begins with. */
#define CATACLYSM_RAVAGER_CAPSTONE_SETUP() \
	using namespace CataclysmRavagerCapstonesTest; \
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f); \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }; \
	const FCapstonePlayer Player(World); \
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())) \
	{ \
		return false; \
	}

CATACLYSM_RAVAGER_CAPSTONE_TEST(FCataclysmCapstoneNeverLetsGoTest,
	"Cataclysm.RavagerCapstones.NeverLetsGoDragsACrippledEnemyThatYouWalkAwayFrom")
{
	CATACLYSM_RAVAGER_CAPSTONE_SETUP()
	// "Enemies you hit are Crippled for 4 seconds. When you walk away from an enemy within 4 metres that carries your
	// Cripple, it is dragged along at the same distance, unless it is preparing an attack marked on the ground. A Movement
	// skill leaves it behind."
	const TCHAR* const Capstone = TEXT("Ravager_capstone_25");
	ACataclysmEnemyCharacter* Enemy = CapstoneCreatureAt(World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Unhurt = CapstoneCreatureAt(World, 0.0f, 3.0f);
	if (!TestTrue(TEXT("set-up: two creatures"), Enemy && Unhurt))
	{
		return false;
	}
	// ONE METRE WALKED WEST IN ONE SECOND, from the origin, by the figures the controller hands over.
	const FVector Away(-1.0f * Cm, 0.0f, 0.0f);
	const auto WalkAway = [&]()
	{
		Enemy->SetActorLocation(FVector(3.0f * Cm, 0.0f, 0.0f));
		Player.Character->SetActorLocation(Away);
		return UCataclysmNeverLetsGo::Step(Player.Character, Away, 1.0f);
	};
	const auto EnemyMetres = [Enemy]() { return static_cast<float>(Enemy->GetActorLocation().X) / Cm; };

	Player.Take(nullptr, 0);
	CapstoneMeleeHit(Player.Character, Enemy, 100.0f);
	TestFalse(TEXT("control: without the option a hit does not Cripple"),
			  UCataclysmNeverLetsGo::CarriesCrippleOf(Enemy, Player.Character));

	Player.Take(Capstone, 2);
	TestEqual(TEXT("control: an enemy without the Cripple is not dragged"), WalkAway(), 0);
	CapstoneMeleeHit(Player.Character, Enemy, 100.0f);
	if (!TestTrue(TEXT("**an enemy you hit is Crippled**"),
				  UCataclysmNeverLetsGo::CarriesCrippleOf(Enemy, Player.Character)))
	{
		return false;
	}
	TestEqual(TEXT("**walking away drags it**, and not the one without a Cripple"), WalkAway(), 1);
	TestEqual(TEXT("**by the metre walked**, so it stands three metres off again"), EnemyMetres(), 2.0f, 0.02f);
	TestEqual(TEXT("control: the other stands where it stood"),
			  static_cast<float>(Unhurt->GetActorLocation().Y) / Cm, 3.0f, 0.02f);

	Player.Character->SetActorLocation(FVector::ZeroVector);
	Enemy->SetActorLocation(FVector(3.0f * Cm, 0.0f, 0.0f));
	TestEqual(TEXT("walking towards it moves it nowhere"),
			  UCataclysmNeverLetsGo::Step(Player.Character, FVector(1.0f * Cm, 0.0f, 0.0f), 1.0f), 0);
	Enemy->SetActorLocation(FVector(6.0f * Cm, 0.0f, 0.0f));
	TestEqual(TEXT("one six metres away is not dragged"), UCataclysmNeverLetsGo::Step(Player.Character, Away, 1.0f), 0);

	// AN ATTACK MARKED ON THE GROUND, whoever drew the mark: the enemy's own circle, without its brain.
	ACataclysmTelegraphMarker* Shown = ACataclysmTelegraphMarker::ShowCircle(
		Enemy, Enemy->GetActorLocation(), 200.0f, 10.0f, /*bWarnsOfAnAttack=*/false);
	ACataclysmTelegraphMarker* Warning =
		ACataclysmTelegraphMarker::ShowCircle(Enemy, Enemy->GetActorLocation(), 200.0f, 10.0f);
	if (!TestTrue(TEXT("set-up: a circle that warns of nothing and one that does"), Shown && Warning))
	{
		return false;
	}
	TestEqual(TEXT("**one preparing a marked attack is not dragged**"), WalkAway(), 0);
	Warning->Destroy();
	TestEqual(TEXT("control: with only the circle that warns of nothing it is"), WalkAway(), 1);

	// A MOVEMENT SKILL that runs for a while, at the same speed.
	UCataclysmMovementSkill* Charge = Player.BeginACharge();
	if (TestNotNull(TEXT("set-up: a charge that runs"), Charge))
	{
		TestEqual(TEXT("**a Movement skill leaves it behind**"), WalkAway(), 0);
		Player.System->CancelAbilityHandle(Charge->GetCurrentAbilitySpecHandle());
		TestEqual(TEXT("control: with the charge over it is dragged"), WalkAway(), 1);
	}

	// THE CRIPPLE LASTS FOUR SECONDS, and an enemy without it is free.
	CataclysmTestWorld::RunClock(World, 4.2f);
	TestEqual(TEXT("after the four seconds it is not dragged"), WalkAway(), 0);
	return true;
}

CATACLYSM_RAVAGER_CAPSTONE_TEST(FCataclysmCapstoneHeadlongTest,
	"Cataclysm.RavagerCapstones.HeadlongMakesAMeleeAttackReachFurtherByWhatYouRan")
{
	CATACLYSM_RAVAGER_CAPSTONE_SETUP()
	// "Each melee attack reaches 1 metre further for every 2 metres you have moved on foot since your last one, up to 5
	// metres. Movement skills get no extra reach."
	const TCHAR* const Capstone = TEXT("Ravager_capstone_25");
	UCataclysmStrikeSkill* Strike = Player.GrantStrike(ECataclysmAbilitySlot::Heavy, 4.0f);
	ACataclysmEnemyCharacter* Enemy = CapstoneCreatureAt(World, 6.5f, 0.0f);
	if (!TestTrue(TEXT("set-up: a strike of four metres and a creature"), Strike && Enemy))
	{
		return false;
	}
	// Whether one use, after this many metres on foot, takes health from the creature standing at `At` metres.
	const auto Strikes = [&](UCataclysmStrikeSkill* Skill, ECataclysmAbilitySlot Slot, float Moved, float At)
	{
		Player.Character->SetActorLocation(FVector::ZeroVector);
		Enemy->SetActorLocation(FVector(At * Cm, 0.0f, 0.0f));
		const float Before = CapstoneHealthOf(Enemy);
		Player.System->NoteMovedMetres(Moved);
		TestTrue(TEXT("set-up: the strike is used"), Player.Use(World, Skill, Slot));
		return CapstoneHealthOf(Enemy) < Before;
	};
	constexpr ECataclysmAbilitySlot Heavy = ECataclysmAbilitySlot::Heavy;

	Player.Take(nullptr, 0);
	TestTrue(TEXT("control: the strike reaches three metres"), Strikes(Strike, Heavy, 0.0f, 3.0f));
	TestFalse(TEXT("control: without the option ten metres run add nothing"), Strikes(Strike, Heavy, 10.0f, 6.5f));

	Player.Take(Capstone, 3);
	TestFalse(TEXT("control: with it and nothing run, the strike does not reach six and a half metres"),
			  Strikes(Strike, Heavy, 0.0f, 6.5f));
	TestTrue(TEXT("**after six metres it does: three further**"), Strikes(Strike, Heavy, 6.0f, 6.5f));
	TestFalse(TEXT("**and the next one, with nothing run since, does not**"), Strikes(Strike, Heavy, 0.0f, 6.5f));
	TestTrue(TEXT("**after ten it reaches eight and a half: five further**"), Strikes(Strike, Heavy, 10.0f, 8.5f));
	TestFalse(TEXT("**after a hundred it does not reach eleven: five is the most**"), Strikes(Strike, Heavy, 100.0f, 11.0f));

	// WHAT COUNTS AS ON FOOT, by the sampler that watches where the character is.
	const auto MetresOnFootAfter = [&](TFunctionRef<void()> Move)
	{
		UCataclysmMovement::SampleStep(Player.Character);
		const float Before = Player.System->MetresMovedSinceMeleeAttack();
		Move();
		UCataclysmMovement::SampleStep(Player.Character);
		return Player.System->MetresMovedSinceMeleeAttack() - Before;
	};
	const auto Walk = [&](float Metres)
	{
		Player.Character->SetActorLocation(Player.Character->GetActorLocation() + FVector(0.0f, Metres * Cm, 0.0f));
	};
	TestEqual(TEXT("six metres walked are six"), MetresOnFootAfter([&]() { Walk(6.0f); }), 6.0f, 0.02f);
	TestEqual(TEXT("**a leap or a shove of six metres is none**, and the metre walked before it and after it are two"),
			  MetresOnFootAfter([&]()
			  {
				  Walk(1.0f);
				  UCataclysmMovement::MoveWithoutSticking(Player.Character, FVector(0.0f, 6.0f * Cm, 0.0f));
				  Walk(1.0f);
			  }),
			  2.0f, 0.02f);
	TestEqual(TEXT("**nor is a blink**, and the metre walked before it is one"),
			  MetresOnFootAfter([&]()
			  {
				  Walk(1.0f);
				  const FVector From = Player.Character->GetActorLocation();
				  Walk(6.0f);
				  UCataclysmMovement::NoteRelocatedInstantly(Player.Character, From);
			  }),
			  1.0f, 0.02f);
	TestTrue(TEXT("set-up: a strike that uses those metres up"), Player.Use(World, Strike, Heavy));

	// A MOVEMENT SKILL.
	UCataclysmStrikeSkill* Leaping = Player.GrantStrike(ECataclysmAbilitySlot::Movement, 4.0f);
	if (TestNotNull(TEXT("set-up: a melee strike in the Movement slot"), Leaping))
	{
		TestFalse(TEXT("**a Movement skill gets no extra reach**"),
				  Strikes(Leaping, ECataclysmAbilitySlot::Movement, 10.0f, 6.5f));
		TestTrue(TEXT("and it does not use up the metres: the next attack has them"), Strikes(Strike, Heavy, 0.0f, 6.5f));
	}
	return true;
}

CATACLYSM_RAVAGER_CAPSTONE_TEST(FCataclysmCapstoneRenderingBlowsTest,
	"Cataclysm.RavagerCapstones.RenderingBlowsTakesHalfTheArmourOfTheEnemyForYou")
{
	CATACLYSM_RAVAGER_CAPSTONE_SETUP()
	// "Every third melee hit on the same enemy removes half its Armor for 6 seconds, and for those 6 seconds you have that
	// Armor yourself."
	ACataclysmEnemyCharacter* First = CapstoneCreatureAt(World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Second = CapstoneCreatureAt(World, 0.0f, 2.0f);
	if (!TestTrue(TEXT("set-up: two creatures"), First && Second))
	{
		return false;
	}
	First->SetArmour(1000.0f);
	Second->SetArmour(400.0f);
	const auto HitThrice = [&Player](ACataclysmEnemyCharacter* Whom)
	{
		for (int32 Each = 0; Each < 3; ++Each)
		{
			CapstoneMeleeHit(Player.Character, Whom, 100.0f);
		}
	};
	const auto Removed = [](const ACataclysmEnemyCharacter* From)
	{
		return Cast<UCataclysmAbilitySystemComponent>(From->GetAbilitySystemComponent())->ArmourRemovedPercentNow();
	};

	Player.Take(nullptr, 0);
	HitThrice(First);
	TestEqual(TEXT("control: without the option three hits remove nothing"), Removed(First), 0.0f, 0.001f);

	Player.Take(TEXT("Ravager_capstone_50"), 1);
	const float Own = Player.Armour();
	CapstoneMeleeHit(Player.Character, First, 100.0f);
	CapstoneMeleeHit(Player.Character, First, 100.0f);
	TestEqual(TEXT("control: two hits remove nothing"), Removed(First), 0.0f, 0.001f);
	TestEqual(TEXT("and give nothing"), Player.Armour(), Own, 0.01f);
	CapstoneMeleeHit(Player.Character, First, 100.0f);
	TestEqual(TEXT("**the third removes half its Armor**"), Removed(First), 50.0f, 0.001f);
	TestEqual(TEXT("**and that Armor is taken: 500**"), Player.System->ArmourTakenNow(), 500.0f, 0.01f);
	const float WithOne = Player.Armour() - Own;
	TestTrue(*FString::Printf(TEXT("**and you have it, with your increases to Armor: %.1f more**"), WithOne),
			 WithOne >= 500.0f - 0.01f);

	HitThrice(First);
	TestEqual(TEXT("from the same enemy again it is 500 and not more"), Player.System->ArmourTakenNow(), 500.0f, 0.01f);
	World->TimeSeconds += 3.0f;
	HitThrice(Second);
	TestEqual(TEXT("**a second enemy's 200 is added**"), Player.System->ArmourTakenNow(), 700.0f, 0.01f);
	TestEqual(TEXT("and it counts as the first enemy's did"), Player.Armour() - Own, WithOne * 1.4f, 0.1f);

	World->TimeSeconds += 3.1f;
	TestEqual(TEXT("**six seconds after the first enemy's removal its Armor goes back**"),
			  Player.System->ArmourTakenNow(), 200.0f, 0.01f);
	TestEqual(TEXT("to that enemy too"), Removed(First), 0.0f, 0.001f);
	World->TimeSeconds += 3.0f;
	TestEqual(TEXT("**and after the second's nothing is left**"), Player.Armour(), Own, 0.01f);
	return true;
}

CATACLYSM_RAVAGER_CAPSTONE_TEST(FCataclysmCapstoneLongHoldTest,
	"Cataclysm.RavagerCapstones.LongHoldHoldsHalfOfEachHitBackWhileAnEnemyIsNear")
{
	CATACLYSM_RAVAGER_CAPSTONE_SETUP()
	// "While an enemy is within 4 metres of you, half of what each hit would take from your health is held back, up to half
	// your maximum health. Each kill removes held-back damage worth 2% of your maximum health for every enemy within 4
	// metres. Once no enemy is that close, the rest is taken from you over 4 seconds, and that can kill you."
	ACataclysmEnemyCharacter* Enemy = CapstoneCreatureAt(World, 3.0f, 0.0f);
	if (!TestNotNull(TEXT("set-up: a creature"), Enemy))
	{
		return false;
	}
	using Overlay = UCataclysmCombatOverlay;
	const auto TakenBy = [&](float Damage)
	{
		const float Before = Player.Health();
		CapstoneHit(Enemy, Player.Character, Damage);
		return Before - Player.Health();
	};
	const auto Held = [&Player]() { return Player.System->DamageHeldBack(); };

	Player.Take(nullptr, 0);
	const float Maximum = Player.MaxHealth();
	const float Blow = Maximum * 0.2f;
	const float Whole = TakenBy(Blow);
	TestTrue(TEXT("control: without the option the hit takes health"), Whole > 1.0f);
	TestEqual(TEXT("and nothing is held back"), Held(), 0.0f);

	Player.Take(TEXT("Ravager_capstone_50"), 3);
	Enemy->SetActorLocation(FVector(6.0f * Cm, 0.0f, 0.0f));
	TestEqual(TEXT("control: with no enemy within four metres the hit takes the whole"), TakenBy(Blow), Whole, 0.1f);
	Enemy->SetActorLocation(FVector(3.0f * Cm, 0.0f, 0.0f));
	TestEqual(TEXT("**with one within four metres it takes half**"), TakenBy(Blow), Whole * 0.5f, 0.1f);
	TestEqual(TEXT("**and the other half is held back**"), Held(), Whole * 0.5f, 0.1f);
	TestEqual(TEXT("and the health bar says so"), Overlay::HeldBackTextFor(Player.Character),
			  FString::Printf(TEXT("Held back %d"), FMath::CeilToInt(Held())));

	// NEVER MORE THAN HALF THE MAXIMUM.
	for (int32 Each = 0; Each < 8; ++Each)
	{
		Player.SetHealth(Maximum);
		CapstoneHit(Enemy, Player.Character, Blow);
	}
	TestEqual(TEXT("**never more than half the maximum health is held**"), Held(), Maximum * 0.5f, 0.1f);

	// A KILL WITH ANOTHER ENEMY NEAR: the dead one and the living one, two per cent each.
	ACataclysmEnemyCharacter* Victim = CapstoneCreatureAt(World, 0.0f, 2.0f, 10.0f);
	if (!TestNotNull(TEXT("set-up: a creature to kill"), Victim))
	{
		return false;
	}
	CapstoneMeleeHit(Player.Character, Victim, 100000.0f);
	TestTrue(TEXT("set-up: it died"), UCataclysmSkillEffects::IsDead(Victim));
	TestEqual(TEXT("**a kill with two enemies near removes 4% of the maximum**"), Held(), Maximum * 0.46f, 0.1f);

	// NOTHING IS TAKEN WHILE THE ENEMY STANDS NEAR.
	Player.SetHealth(Maximum);
	const auto StepFor = [&](int32 Quarters)
	{
		const float Before = Player.Health();
		for (int32 Each = 0; Each < Quarters; ++Each)
		{
			World->TimeSeconds += 0.25f;
			UCataclysmDelayedDamage::DrainStep(Player.Character);
		}
		return Before - Player.Health();
	};
	TestEqual(TEXT("two seconds beside the enemy take nothing"), StepFor(8), 0.0f, 0.001f);

	// GONE: the first step finds nobody near, and the four seconds count from there.
	const float Rest = Held();
	Enemy->SetActorLocation(FVector(6.0f * Cm, 0.0f, 0.0f));
	StepFor(1);
	TestEqual(TEXT("**two seconds after the enemy left half the rest is taken**"), StepFor(8), Rest * 0.5f, 0.5f);
	StepFor(8);
	TestEqual(TEXT("**and after four all of it**"), Held(), 0.0f, 0.01f);
	TestEqual(TEXT("which is what was held"), Maximum - Player.Health(), Rest, 0.5f);

	// AND IT CAN KILL.
	Player.SetHealth(Maximum);
	Enemy->SetActorLocation(FVector(3.0f * Cm, 0.0f, 0.0f));
	CapstoneHit(Enemy, Player.Character, Blow);
	Player.SetHealth(1.0f);
	Enemy->SetActorLocation(FVector(6.0f * Cm, 0.0f, 0.0f));
	StepFor(20);
	TestEqual(TEXT("**and it can kill**"), Player.Health(), 0.0f, 0.001f);
	return true;
}

CATACLYSM_RAVAGER_CAPSTONE_TEST(FCataclysmCapstoneThrongedTest,
	"Cataclysm.RavagerCapstones.ThrongedLetsOnlyTheEnemiesNearRunTheUltimatesCooldownDown")
{
	CATACLYSM_RAVAGER_CAPSTONE_SETUP()
	// "Your Ultimate's cooldown no longer runs down by itself. Once the Ultimate has ended, every enemy within 4 metres of
	// you takes half a second off it each second, up to 3 seconds for six enemies or more."
	const FGameplayTag Key = UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Ultimate);
	const auto Left = [&Player]() { return CataclysmReadyUltimate::CooldownLeft(Player.System); };
	// What two seconds take off a cooldown of twenty.
	const auto TakenInTwoSeconds = [&]()
	{
		Player.System->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Key));
		UCataclysmGameplayAbility::ApplyCooldownEffect(Player.System, Key, 20.0f);
		Player.System->StepUltimateCooldown();
		const float Before = Left();
		for (int32 Step = 0; Step < 8; ++Step)
		{
			World->TimeSeconds += 0.25f;
			Player.System->StepUltimateCooldown();
		}
		return Before - Left();
	};

	Player.Take(nullptr, 0);
	UCataclysmSelfBuffSkill* Ultimate = CataclysmReadyUltimate::Give(Player.System, Player.Character);
	if (!TestNotNull(TEXT("set-up: an Ultimate"), Ultimate))
	{
		return false;
	}
	TestEqual(TEXT("control: without the option the cooldown runs down by itself"), TakenInTwoSeconds(), 2.0f, 0.01f);

	Player.Take(TEXT("Ravager_capstone_100"), 2);
	TestEqual(TEXT("**with it and nobody near the cooldown stands still**"), TakenInTwoSeconds(), 0.0f, 0.01f);
	CapstoneCreatureAt(World, 6.0f, 0.0f);
	TestEqual(TEXT("an enemy six metres away takes nothing off"), TakenInTwoSeconds(), 0.0f, 0.01f);
	CapstoneCreatureAt(World, 3.0f, 0.0f);
	TestEqual(TEXT("**one within four metres takes half a second off each second**"), TakenInTwoSeconds(), 1.0f, 0.01f);
	CapstoneCreatureAt(World, 0.0f, 3.0f);
	TestEqual(TEXT("**two take a whole one**"), TakenInTwoSeconds(), 2.0f, 0.01f);
	for (int32 More = 0; More < 6; ++More)
	{
		CapstoneCreatureAt(World, -2.0f, -1.5f + 0.6f * More);
	}
	TestEqual(TEXT("**and eight take three, the most**"), TakenInTwoSeconds(), 6.0f, 0.01f);

	// WHILE THE ULTIMATE RUNS NOTHING IS TAKEN OFF.
	Player.System->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Key));
	CataclysmReadyUltimate::FillPools(Player.System);
	TestTrue(TEXT("set-up: the Ultimate is used"),
			 Player.System->TryActivateAbility(Ultimate->GetCurrentAbilitySpecHandle()));
	TestTrue(TEXT("set-up: it is running"), Player.System->IsAnUltimateRunning());
	TestEqual(TEXT("**while the Ultimate runs the enemies take nothing off**"), TakenInTwoSeconds(), 0.0f, 0.01f);
	Player.System->EndRunningBuffs();
	TestEqual(TEXT("**and once it has ended they do**"), TakenInTwoSeconds(), 6.0f, 0.01f);
	return true;
}

CATACLYSM_RAVAGER_CAPSTONE_TEST(FCataclysmCapstoneNothingStopsItTest,
	"Cataclysm.RavagerCapstones.NothingStopsItUsesTheUltimateOnThePlayersNextFrame")
{
	CATACLYSM_RAVAGER_CAPSTONE_SETUP()
	// "If your Ultimate is ready and you can pay for it, a single hit that would kill you uses it at once instead: you are
	// left at 1 health and take no damage for 3 seconds."
	ACataclysmEnemyCharacter* Enemy = CapstoneCreatureAt(World, 3.0f, 0.0f);
	Player.Take(TEXT("Ravager_capstone_200"), 3);
	UCataclysmSelfBuffSkill* Ultimate = CataclysmReadyUltimate::Give(Player.System, Player.Character);
	if (!TestTrue(TEXT("set-up: a creature and an Ultimate"), Enemy && Ultimate))
	{
		return false;
	}
	TestEqual(TEXT("control: with no hit nothing is used"), Player.Controller->UseWhatUsesItselfWhenReady(false), 0);
	CapstoneHit(Enemy, Player.Character, Player.MaxHealth() * 0.5f);
	TestEqual(TEXT("control: nor after a hit that does not kill"), Player.Controller->UseWhatUsesItselfWhenReady(false), 0);

	// A SKILL IN USE, which must not keep the Ultimate waiting.
	UCataclysmMovementSkill* Charge = Player.BeginACharge();
	TestNotNull(TEXT("set-up: a charge is running"), Charge);
	CataclysmReadyUltimate::FillPools(Player.System);
	CapstoneHit(Enemy, Player.Character, Player.MaxHealth() * 10.0f);
	TestEqual(TEXT("**a hit that would kill leaves one health**"), Player.Health(), 1.0f, 0.001f);
	// `false` IS WHAT A STUNNED PLAYER'S FRAME PASSES.
	TestEqual(TEXT("**and the next frame uses the Ultimate**"), Player.Controller->UseWhatUsesItselfWhenReady(false), 1);
	TestTrue(TEXT("**which runs**"), Ultimate->IsActive());
	TestFalse(TEXT("**and the skill in use has ended**"), Charge && Charge->IsActive());
	TestTrue(TEXT("and is on cooldown"), CataclysmReadyUltimate::CooldownLeft(Player.System) > 3.1f);

	World->TimeSeconds += 2.9f;
	CapstoneHit(Enemy, Player.Character, 500.0f);
	CapstoneHit(Enemy, Player.Character, 500.0f, /*bTick=*/true);
	TestEqual(TEXT("**for three seconds nothing takes health**"), Player.Health(), 1.0f, 0.001f);
	World->TimeSeconds += 0.2f;
	CapstoneHit(Enemy, Player.Character, 500.0f);
	TestEqual(TEXT("**after them the next lethal hit kills**, the Ultimate not being ready"), Player.Health(), 0.0f, 0.001f);
	return true;
}

#undef CATACLYSM_RAVAGER_CAPSTONE_SETUP
#undef CATACLYSM_RAVAGER_CAPSTONE_TEST

#endif // WITH_AUTOMATION_TESTS
