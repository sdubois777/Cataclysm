// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The four skills no trap and no gadget could cast until 2026-12-23, though an item could turn their slot into one: Echo,
 * Touch Off, Slipstream and Unbroken. The owner that day: "Maybe for specials that get turned into traps/gadgets they become
 * more of an aura on that gadget?" The rules are at `ACataclysmMinion::HeldAsAnAura`. And the two that stay ordinary skills,
 * Trade Places and Under Its Skin (`ACataclysmMinion::StaysAnOrdinarySkill`).
 */
namespace CataclysmDeviceAuraTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** Where the devices stand: far from the player, for the skills that do not ask where the player is. */
	const FVector At(0.0f, 30.0f * M, 0.0f);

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

	bool Burns(const AActor* Who)
	{
		return UCataclysmSkillEffects::HasTag(Who, UCataclysmSkillEffects::BurnTag());
	}

	/** The ground areas that lie in the world now. */
	int32 GroundsIn(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	}

	/** A possessed player holding one weapon, one of whose slots a worn item can turn into a trap or a gadget. */
	struct FRig
	{
		FRig(UWorld* World, const TCHAR* DamageType, const TCHAR* Weapon, ECataclysmAbilitySlot InSlot, const TCHAR* InSlotTag)
			: Slot(InSlot), SlotTag(InSlotTag)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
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
			Slots->SetDamageType(DamageType);
			Slots->EquipWeaponType(Weapon);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			const FCataclysmWeaponSkill* Held = Slots->GetAvailableSkills().FindByPredicate(
				[InSlot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == InSlot; });
			if (Held)
			{
				Skill = *Held;
				bUsable = true;
			}
		}

		/** The slot becomes a trap or a gadget, by the stat the worn row grants, and `Also` is a second row's stat of 1. */
		void Converts(const TCHAR* Stat, const TCHAR* Also = nullptr) const
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			Row.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(SlotTag), /*ErrorIfNotFound=*/false));
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.FindOrAdd(FName(Stat)).Modifiers.Add(Row);
			if (Also)
			{
				Row.RequiredTags = FGameplayTagContainer();
				Stats.FindOrAdd(FName(Also)).Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Stats));
		}

		ACataclysmMinion* Gadget(const FVector& Where) const
		{
			Converts(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat);
			return ACataclysmMinion::PlaceSkillGadget(Player, Slot, Where);
		}

		ACataclysmMinion* Trap(const FVector& Where) const
		{
			Converts(UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat);
			return ACataclysmMinion::PlaceSkillTrap(Player, Slot, Where);
		}

		/** Every running copy of the skill as a buff on the player. */
		TArray<UCataclysmSelfBuffSkill*> Buffs() const
		{
			TArray<UCataclysmSelfBuffSkill*> Running;
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Spec.GetPrimaryInstance());
				if (Buff && Spec.IsActive() && Buff->SkillRow == Skill.RowName)
				{
					Running.Add(Buff);
				}
			}
			return Running;
		}

		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		FCataclysmWeaponSkill Skill;
		ECataclysmAbilitySlot Slot;
		const TCHAR* SlotTag;
		bool bUsable = false;
	};
}

#define CATACLYSM_AURA_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/** A world, a rig and the skill's name, or the test ends. */
#define CATACLYSM_AURA_RIG(Weapon, SlotOfIt, SlotTagOfIt, SkillName) \
	using namespace CataclysmDeviceAuraTest; \
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f); \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay(); \
	if (!TestNotNull(TEXT("set-up: a world"), World)) \
	{ \
		return false; \
	} \
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }; \
	const FRig Rig(World, TEXT("Demonic"), TEXT(Weapon), SlotOfIt, TEXT(SlotTagOfIt)); \
	if (!TestTrue(TEXT("set-up: a player holding a skill in the slot"), Rig.bUsable) \
		|| !TestEqual(TEXT("set-up: the skill"), Rig.Skill.Name, FString(TEXT(SkillName)))) \
	{ \
		return false; \
	}

// ==========================================================================
// 0. What a device is seen to do (`UCataclysmMinionBodyComponent`)
// ==========================================================================

namespace CataclysmDeviceAuraTest
{
	/** A pole, and what hangs on it. The engine's cube is in every checkout. */
	const FCataclysmBodyPart PoleAndLamp[] = {
		{.Mesh = TEXT("/Engine/BasicShapes/Cube.Cube")},
		{.Mesh = TEXT("/Engine/BasicShapes/Cube.Cube"), .OpenAt = FVector(38.0f, 0.0f, 128.0f), .ClosedSize = 0.5f, .Lasts = 0.2f,
		 .Job = ECataclysmBodyPartJob::Head}};
	const FCataclysmBodyPart Frame[] = {{.Mesh = TEXT("/Engine/BasicShapes/Cube.Cube")}};
	const FCataclysmMinionBody GadgetBodies[] = {
		{.TypeName = ACataclysmMinion::SkillGadgetTypeName, .Parts = PoleAndLamp, .SwingsToPitch = 42.0f},
		{.TypeName = ACataclysmMinion::SkillGadgetTypeName, .DamageType = TEXT("War"), .Parts = Frame}};
	const FCataclysmBodyPart NotHere[] = {{.Mesh = TEXT("/Engine/BasicShapes/Cube.Cube")},
										  {.Mesh = TEXT("/Game/Tests/NoSuchFrame.NoSuchFrame")}};
	const FCataclysmMinionBody GadgetBodiesOneNotHere[] = {
		{.TypeName = ACataclysmMinion::SkillGadgetTypeName, .Parts = PoleAndLamp, .SwingsToPitch = 42.0f},
		{.TypeName = ACataclysmMinion::SkillGadgetTypeName, .DamageType = TEXT("War"), .Parts = NotHere}};
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraMovesItsBodyTest,
	"Cataclysm.MinionBodies.AGadgetThatHoldsAnAuraMovesAsItCasts")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Special, "Slot.Special", "Echo");
	const FCataclysmMinionBodies::FScopedRows Scoped(GadgetBodies);
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	CataclysmTestWorld::RunClock(World, 0.05f);
	const UCataclysmMinionBodyComponent* Shown = UCataclysmMinionBodyComponent::Of(Gadget);
	if (!TestTrue(TEXT("set-up: a gadget with a body"), Shown && Shown->GetBody()))
	{
		return false;
	}
	TestTrue(TEXT("control: it has not moved yet"), Shown->GetPose().StruckAt == FCataclysmBodyPose::Never);
	TestTrue(TEXT("set-up: it lays its burning ground"), Gadget->StepSkillGadget());
	TestEqual(TEXT("its lamp swings as it does"), Shown->GetPose().StruckAt, static_cast<double>(World->GetTimeSeconds()), 0.001);
	CataclysmTestWorld::RunClock(World, FCataclysmBodyPose::SwingsInSeconds);
	TestTrue(TEXT("and is on its way"), FMath::Abs(Shown->PartPlaceNow(1).Rotator().Pitch) > 20.0);
	return true;
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraChangesItsBodyTest,
	"Cataclysm.MinionBodies.AGadgetWhoseSlotHoldsASkillOfAnotherDamageTypeShowsIt")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Special, "Slot.Special", "Echo");
	const FCataclysmMinionBodies::FScopedRows Scoped(GadgetBodies);
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	UCataclysmWeaponSlotsComponent* Slots = Rig.Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	CataclysmTestWorld::RunClock(World, 1.0f);
	const UCataclysmMinionBodyComponent* Shown = UCataclysmMinionBodyComponent::Of(Gadget);
	if (!TestTrue(TEXT("set-up: a gadget with a body"), Slots && Shown && Shown->GetBody()))
	{
		return false;
	}
	TestEqual(TEXT("control: a Demonic skill's has two parts"), Shown->GetParts().Num(), 2);
	Slots->SetDamageType(TEXT("War"));
	Slots->EquipWeaponType(TEXT("Dagger"));
	FCataclysmWeaponSkill Now;
	if (!TestTrue(TEXT("set-up: it holds a skill of War"),
				  Gadget->SkillGadgetsSkill(Now) && Now.RowName == FName(TEXT("War_Dagger_Special"))))
	{
		return false;
	}
	Gadget->StepSkillGadget();
	TestTrue(TEXT("it has War's body"), Shown->GetBody() && Shown->GetBody()->DamageType);
	TestEqual(TEXT("and nothing of the other"), Shown->GetParts().Num(), 1);
	TestTrue(TEXT("which stands there already"), Shown->GetPose().PlacedAt == FCataclysmBodyPose::Never);
	TestFalse(TEXT("and no cone is seen"), Gadget->PlaceholderBody->IsVisible());
	return true;
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraKeepsItsBodyTest,
	"Cataclysm.MinionBodies.AGadgetWhoseNewBodyIsNotHereKeepsItsOldOneAndGoesOnTurning")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Special, "Slot.Special", "Echo");
	const FCataclysmMinionBodies::FScopedRows Scoped(GadgetBodiesOneNotHere);
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	UCataclysmWeaponSlotsComponent* Slots = Rig.Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	CataclysmTestWorld::RunClock(World, 1.0f);
	const UCataclysmMinionBodyComponent* Shown = UCataclysmMinionBodyComponent::Of(Gadget);
	if (!TestTrue(TEXT("set-up: a gadget with a body and a brain"),
				  Slots && Shown && Shown->GetBody() && Gadget->GetController() && Gadget->GetCharacterMovement()))
	{
		return false;
	}
	const FCataclysmMinionBody* const Old = Shown->GetBody();
	const UStaticMeshComponent* const Lamp = Shown->GetParts().Num() == 2 ? Shown->GetParts()[1].Get() : nullptr;

	// ITS LAMP HAS TURNED ONE STEP OF THREE as the slot changes.
	const float Began = Shown->GetPose().HeadYaw;
	Gadget->GetCharacterMovement()->bUseControllerDesiredRotation = true;
	Gadget->GetController()->SetControlRotation(FRotator(0.0f, Began + 170.0f, 0.0f));
	Gadget->SetActorRotation(FRotator(0.0f, Began + 10.0f, 0.0f));
	TestEqual(TEXT("set-up: it is turning"), FMath::FindDeltaAngleDegrees(Began, Shown->GetPose().HeadYaw), 60.0f, 0.1f);
	Slots->SetDamageType(TEXT("War"));
	Slots->EquipWeaponType(TEXT("Dagger"));
	Gadget->StepSkillGadget();
	TestTrue(TEXT("its old body stays"), Shown->GetBody() == Old);
	TestFalse(TEXT("and no cone is seen"), Gadget->PlaceholderBody->IsVisible());
	CataclysmTestWorld::RunClock(World, UCataclysmMinionBodyComponent::StepSeconds * 3.0f);
	TestEqual(TEXT("which turns on"), FMath::Abs(FMath::FindDeltaAngleDegrees(Began, Shown->GetPose().HeadYaw)), 170.0f, 0.1f);

	// AND FOR GOOD, once it no longer asks for the file.
	CataclysmTestWorld::RunClock(World, UCataclysmMinionBodyComponent::AskAgainSeconds * (UCataclysmMinionBodyComponent::AsksAtMost + 2));
	if (TestTrue(TEXT("it stands there for good"), IsValid(Shown) && Shown->GetBody() == Old))
	{
		TestTrue(TEXT("whole"), Lamp && Shown->GetParts().Num() == 2 && Shown->GetParts()[1] == Lamp && Lamp->IsVisible());
	}
	TestFalse(TEXT("and still no cone is seen"), Gadget->PlaceholderBody->IsVisible());
	return true;
}

// ==========================================================================
// 1. Echo
// ==========================================================================

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraEchoGadgetTest,
	"Cataclysm.DeviceAuras.AGadgetHoldingEchoKeepsItsImageAndOneBurningGroundRoundItselfUntilItFalls")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Special, "Slot.Special", "Echo");
	ACataclysmEnemyCharacter* Near = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, At + FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	if (!TestTrue(TEXT("set-up: two enemies and a gadget"), Near && Far && Gadget))
	{
		return false;
	}

	// WHAT A SECOND OF THE GROUND DEALS: the burst's 100% and the ground's 4 seconds of 25%, over the seconds between two uses.
	const float Every = Gadget->SkillGadgetSecondsBetweenCasts(Rig.Skill);
	const FCataclysmWeaponSkill Aura = Gadget->AsItsAura(Rig.Skill);
	TestEqual(TEXT("set-up: seconds between two uses"), Every, 4.8f, 0.01f);
	TestEqual(TEXT("**the ground deals a use's 200% over those seconds**"), Aura.Params.GroundPercent, 200.0f / 4.8f, 0.05f);

	const FVector Stood = Rig.Player->GetActorLocation();
	TestTrue(TEXT("**the gadget puts its aura up**"), Gadget->StepSkillGadget());
	TestTrue(TEXT("**the player's image stands there**"), Gadget->AurasImage.IsValid());
	if (!TestTrue(TEXT("**and ground burns round it**"), Gadget->AurasGround.IsValid()))
	{
		return false;
	}
	TestEqual(TEXT("3 m wide, from its middle"), Gadget->AurasGround->RadiusCm, 3.0f * M, 1.0f);
	const float NearBefore = HealthOf(Near);
	const float FarBefore = HealthOf(Far);

	// THREE USES' TIME: always one patch or, for half a second, the old one under the new; never a wider one.
	int32 Most = 0;
	float LongestWithNone = 0.0f;
	for (float Gone = 0.0f; Gone < 14.0f; Gone += 0.1f)
	{
		CataclysmTestWorld::RunClock(World, 0.1f);
		const int32 Lie = GroundsIn(World);
		Most = FMath::Max(Most, Lie);
		LongestWithNone += Lie == 0 ? 0.1f : 0.0f;
	}
	TestTrue(FString::Printf(TEXT("never more than the old patch and the new: %d"), Most), Most <= 2);
	TestEqual(TEXT("**and never a moment without fire**"), LongestWithNone, 0.0f);
	if (TestTrue(TEXT("it burns still"), Gadget->AurasGround.IsValid()))
	{
		TestEqual(TEXT("**and it has not grown**"), Gadget->AurasGround->RadiusCm, 3.0f * M, 1.0f);
		// ONE SWEEP A SECOND FROM THE FIRST PATCH TO THE LAST: the count is handed on.
		TestTrue(FString::Printf(TEXT("**one sweep a second all along: %d in 14 s**"), Gadget->AurasGround->TicksElapsed),
				 FMath::Abs(Gadget->AurasGround->TicksElapsed - 14) <= 1);
	}
	TestTrue(TEXT("**the enemy in it is hurt**"), HealthOf(Near) < NearBefore);
	TestEqual(TEXT("and the one 6 m away is not"), HealthOf(Far), FarBefore);
	TestEqual(TEXT("and the player has not moved"), Rig.Player->GetActorLocation(), Stood, 0.1f);

	// WHERE THE GADGET GOES, IMAGE AND GROUND GO.
	const FVector There = At + FVector(0.0f, 12.0f * M, 0.0f);
	Gadget->MoveGadgetTo(There);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestTrue(TEXT("**the ground is under the gadget again after it was moved**"),
			 Gadget->AurasGround.IsValid() && FVector::Dist2D(Gadget->AurasGround->GetActorLocation(), There) < 1.0f);
	TestTrue(TEXT("and so is the image"),
			 Gadget->AurasImage.IsValid() && FVector::Dist2D(Gadget->AurasImage->GetActorLocation(), There) < 1.0f);
	TestEqual(TEXT("and none is left where it stood"), GroundsIn(World), 1);

	// AND THEY FALL WITH IT.
	const TWeakObjectPtr<ACataclysmRecallMarker> Image = Gadget->AurasImage;
	Gadget->HandleDeath();
	TestEqual(TEXT("**with the gadget destroyed no ground burns**"), GroundsIn(World), 0);
	TestFalse(TEXT("**and no image stands**"), Image.IsValid());
	return true;
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraEchoTrapTest,
	"Cataclysm.DeviceAuras.ATrapHoldingEchoBurstsOnTheEnemyThatSetItOffAndLeavesItsBurningGround")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Special, "Slot.Special", "Echo");
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
	// 4 m FROM THE TRAP AND 2 m FROM THE ENEMY: in a burst round the enemy, and in none round the trap.
	ACataclysmEnemyCharacter* Beside = EnemyAt(World, At + FVector(4.0f * M, 0.0f, 0.0f));
	ACataclysmMinion* Trap = Rig.Trap(At);
	if (!TestTrue(TEXT("set-up: two enemies and a trap"), Enemy && Beside && Trap))
	{
		return false;
	}
	const FVector Stood = Rig.Player->GetActorLocation();
	const float BesideBefore = HealthOf(Beside);
	TestTrue(TEXT("**the trap goes off**"), Trap->TriggerSkillTrap(Enemy));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("**it bursts round the enemy that set it off**"), HealthOf(Beside) < BesideBefore);
	TestTrue(TEXT("and sets it alight"), Burns(Enemy));
	TestEqual(TEXT("**and leaves its burning ground**"), GroundsIn(World), 1);
	TestEqual(TEXT("and takes the player nowhere"), Rig.Player->GetActorLocation(), Stood, 0.1f);
	CataclysmTestWorld::RunClock(World, 4.5f);
	TestEqual(TEXT("which goes out after its 4 seconds"), GroundsIn(World), 0);
	return true;
}

/** For a player whose worn row reads "You can only have 1 persistent AOE effect active at a time". */
CATACLYSM_AURA_TEST(FCataclysmDeviceAuraEchoWalksTest,
	"Cataclysm.DeviceAuras.AGadgetHoldingEchoGoesOnBurningWhileItWalksThoughOnlyOneAreaMayStand")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Special, "Slot.Special", "Echo");
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	if (!TestNotNull(TEXT("set-up: a gadget"), Gadget))
	{
		return false;
	}
	Rig.Converts(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, UCataclysmDamageCalculation::OnlyOnePersistentAreaStat);
	Gadget->StepSkillGadget();
	if (!TestTrue(TEXT("set-up: ground burns round it"), Gadget->AurasGround.IsValid()))
	{
		return false;
	}

	// 1.2 m EVERY HALF SECOND FOR 6 SECONDS, so no patch lies for a whole second.
	for (int32 Step = 1; Step <= 12; ++Step)
	{
		Gadget->MoveGadgetTo(At + FVector(0.0f, 1.2f * M * Step, 0.0f));
		CataclysmTestWorld::RunClock(World, 0.5f);
	}
	if (TestTrue(TEXT("it burns still"), Gadget->AurasGround.IsValid()))
	{
		TestTrue(TEXT("under the gadget"),
				 FVector::Dist2D(Gadget->AurasGround->GetActorLocation(), Gadget->GetActorLocation()) < 1.0f * M);
		TestTrue(FString::Printf(TEXT("**and has swept once a second all the way: %d in 6 s**"), Gadget->AurasGround->TicksElapsed),
				 FMath::Abs(Gadget->AurasGround->TicksElapsed - 6) <= 1);
	}
	TestEqual(TEXT("and it is the only area"), GroundsIn(World), 1);
	return true;
}

// ==========================================================================
// 2. Touch Off
// ==========================================================================

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraTouchOffGadgetTest,
	"Cataclysm.DeviceAuras.AGadgetHoldingTouchOffWaitsForABurningEnemyAndBurstsOnceInEachInterval")
{
	CATACLYSM_AURA_RIG("Sword", ECataclysmAbilitySlot::Special, "Slot.Special", "Touch Off");
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, At + FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	if (!TestTrue(TEXT("set-up: an enemy and a gadget"), Enemy && Gadget))
	{
		return false;
	}
	const float Before = HealthOf(Enemy);
	// AS IF THE EFFECTS WERE MADE: none is in a test, and then the plain ring stands in for them.
	const FCataclysmSkillVisuals::FScopedTestAnswer Looks(true);
	TestFalse(TEXT("**with nobody burning it casts nothing**"), Gadget->StepSkillGadget());
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("and counts no cast"), Gadget->SkillGadgetCastsMade, 0);
	TestEqual(TEXT("and hurts nobody"), HealthOf(Enemy), Before);
	TestTrue(TEXT("**its reach is drawn all the same**"), Gadget->bAurasLooksBegun);
	TestFalse(TEXT("as its damage type draws it, and not with the plain ring besides"), Gadget->AurasRing.IsValid());

	if (!TestTrue(TEXT("set-up: the enemy burns"),
				  UCataclysmSkillEffects::ApplyBurn(Rig.Player, Enemy, 100.0f, true, /*bBurnIsDesigned=*/true) && Burns(Enemy)))
	{
		return false;
	}
	TestTrue(TEXT("**with one burning it goes off, the player 30 m away**"), Gadget->StepSkillGadget());
	const float AfterOne = HealthOf(Enemy);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("and the burning enemy is hurt"), HealthOf(Enemy) < Before);

	// AT MOST ONCE IN ITS INTERVAL, WITH THE ENEMY BURNING ALL ALONG.
	const float Every = Gadget->SkillGadgetSecondsBetweenCasts(Rig.Skill);
	const int32 Casts = Gadget->SkillGadgetCastsMade;
	for (float Gone = 0.0f; Gone < 3.0f * Every; Gone += 0.1f)
	{
		UCataclysmSkillEffects::ApplyBurn(Rig.Player, Enemy, 100.0f, true, /*bBurnIsDesigned=*/true);
		CataclysmTestWorld::RunClock(World, 0.1f);
	}
	const int32 More = Gadget->SkillGadgetCastsMade - Casts;
	TestTrue(FString::Printf(TEXT("**about once in each of its intervals of %.1f s: %d in three**"), Every, More),
			 More >= 2 && More <= 3);
	TestTrue(TEXT("and each hurts"), HealthOf(Enemy) < AfterOne);
	return true;
}

/** The shot a row asks a gadget for, the charge of Power Surge, and the trap the gadget leaves when it is gone. */
CATACLYSM_AURA_TEST(FCataclysmDeviceAuraTouchOffKeepsTest,
	"Cataclysm.DeviceAuras.WithNobodyBurningTouchOffsGadgetTakesNoShotAndKeepsItsChargeAndItsScrapTrapStays")
{
	CATACLYSM_AURA_RIG("Sword", ECataclysmAbilitySlot::Special, "Slot.Special", "Touch Off");
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, At + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmMinion* Gadget = Rig.Gadget(At);
	if (!TestTrue(TEXT("set-up: an enemy and a gadget"), Enemy && Gadget))
	{
		return false;
	}
	Rig.Converts(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat, ACataclysmMinion::GadgetPowerSurgeStat);
	Gadget->PowerSurgeStacks = ACataclysmMinion::PowerSurgeMostStacks;
	TestFalse(TEXT("**with nobody burning it is no gadget that can fire at the enemy**"), Gadget->CanFireAShotAt(Enemy));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**and its full charge is kept**"), Gadget->PowerSurgeStacks, ACataclysmMinion::PowerSurgeMostStacks);

	const TWeakObjectPtr<ACataclysmMinion> Scrap = ACataclysmMinion::LeaveScrapTrapOf(Gadget, 1.0f, 3.0f * M);
	if (!TestTrue(TEXT("set-up: a scrap trap 2 m from the enemy"), Scrap.IsValid()))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestTrue(TEXT("**the enemy that does not burn does not use the scrap trap up**"), Scrap.IsValid());
	TestFalse(TEXT("nor does a shot asked of it"), Scrap.IsValid() && Scrap->FireScrapTrapAt(Enemy));
	TestTrue(TEXT("so it stands"), Scrap.IsValid());

	UCataclysmSkillEffects::ApplyBurn(Rig.Player, Enemy, 100.0f, true, /*bBurnIsDesigned=*/true);
	TestTrue(TEXT("control: with the enemy burning the gadget can fire at it"), Gadget->CanFireAShotAt(Enemy));
	// LIT AGAIN ALL ALONG, because a burst may use the burn up before the next device asks.
	for (int32 Step = 0; Step < 10; ++Step)
	{
		UCataclysmSkillEffects::ApplyBurn(Rig.Player, Enemy, 100.0f, true, /*bBurnIsDesigned=*/true);
		CataclysmTestWorld::RunClock(World, 0.1f);
	}
	TestTrue(TEXT("control: and the charge is spent"), Gadget->PowerSurgeStacks < ACataclysmMinion::PowerSurgeMostStacks);
	TestFalse(TEXT("control: and the scrap trap goes off"), Scrap.IsValid());
	return true;
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraTouchOffTrapTest,
	"Cataclysm.DeviceAuras.ATrapHoldingTouchOffIsSetOffOnlyByAnEnemyThatBurns")
{
	CATACLYSM_AURA_RIG("Sword", ECataclysmAbilitySlot::Special, "Slot.Special", "Touch Off");
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, At + FVector(1.0f * M, 0.0f, 0.0f));
	const TWeakObjectPtr<ACataclysmMinion> Trap = Rig.Trap(At);
	if (!TestTrue(TEXT("set-up: an enemy and a trap"), Enemy && Trap.IsValid()))
	{
		return false;
	}
	const float Before = HealthOf(Enemy);
	CataclysmTestWorld::RunClock(World, 3.0f);
	if (!TestTrue(TEXT("**an enemy that does not burn stands on the armed trap and nothing happens**"),
				  Trap.IsValid() && Trap->SkillTrapTriggersMade == 0)
		|| !TestFalse(TEXT("nor when it is told to go off at that enemy"), Trap->TriggerSkillTrap(Enemy)))
	{
		return false;
	}
	TestEqual(TEXT("and nobody is hurt"), HealthOf(Enemy), Before);
	UCataclysmSkillEffects::ApplyBurn(Rig.Player, Enemy, 100.0f, true, /*bBurnIsDesigned=*/true);
	const float Burning = HealthOf(Enemy);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestTrue(TEXT("**and when it burns the trap goes off**"), !Trap.IsValid() || Trap->SkillTrapTriggersMade == 1);
	TestTrue(TEXT("and hurts it more than the burn does"), Burning - HealthOf(Enemy) > 50.0f);
	return true;
}

// ==========================================================================
// 3. Slipstream and Unbroken
// ==========================================================================

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraSlipstreamGadgetTest,
	"Cataclysm.DeviceAuras.AGadgetHoldingSlipstreamGivesItWhileThePlayerIsWithinEightMetresAndOnlyOnce")
{
	CATACLYSM_AURA_RIG("Dagger", ECataclysmAbilitySlot::Support, "Slot.Support", "Slipstream");
	ACataclysmMinion* Gadget = Rig.Gadget(FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a gadget 5 m from the player"), Gadget))
	{
		return false;
	}
	const FCataclysmSkillVisuals::FScopedTestAnswer Looks(true);
	TestTrue(TEXT("**the gadget gives the buff**"), Gadget->StepSkillGadget());
	const auto Drawn = [&Looks](ECataclysmVisualMoment Moment)
	{
		return Looks.Asked.FilterByPredicate([Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	};
	const TArray<FCataclysmSkillVisuals::FAsked> Circle = Drawn(ECataclysmVisualMoment::DeviceHolds);
	if (TestEqual(TEXT("**its circle is drawn once**"), Circle.Num(), 1))
	{
		TestTrue(TEXT("round the gadget"), FVector::Dist2D(Circle[0].At, Gadget->GetActorLocation()) < 1.0f);
		TestEqual(TEXT("**as wide as the buff reaches, 8 m**"), Circle[0].Scale, 1.0f, 0.001f);
	}
	TestFalse(TEXT("and not with the plain ring besides"), Gadget->AurasRing.IsValid());
	const auto OnThePlayer = [&Looks, &Rig]
	{
		return Looks.Asked.FilterByPredicate([&Rig](const FCataclysmSkillVisuals::FAsked& One)
											 { return FVector::Dist2D(One.At, Rig.Player->GetActorLocation()) < 1.0f * M; });
	};
	if (TestEqual(TEXT("**one thing is drawn on the player**"), OnThePlayer().Num(), 1))
	{
		TestTrue(TEXT("and that is the buff's arrival"), OnThePlayer()[0].Moment == ECataclysmVisualMoment::DeviceGiven);
	}
	CataclysmTestWorld::RunClock(World, 12.0f);
	if (!TestEqual(TEXT("**it runs past its 8 seconds, once**"), Rig.Buffs().Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("and it is the same one"), Rig.Buffs()[0]->Params.bHeldByItsGadget);
	TestEqual(TEXT("**twelve seconds in it draw nothing more on the player**"), OnThePlayer().Num(), 1);
	TestEqual(TEXT("and no second circle"), Drawn(ECataclysmVisualMoment::DeviceHolds).Num(), 1);
	TestTrue(TEXT("**and still asks for a blow from behind**"), Rig.Buffs()[0]->Params.Requires.Contains(TEXT("RearHit")));

	// A SECOND GADGET OF THE SAME SKILL ADDS NOTHING.
	const ACataclysmMinion* const Second = Rig.Gadget(FVector(0.0f, 5.0f * M, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("**a second gadget of it gives no second one**"), Rig.Buffs().Num(), Second ? 1 : -1);

	// OUT OF BOTH CIRCLES AND BACK.
	Rig.Player->SetActorLocation(FVector(-10.0f * M, -10.0f * M, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**beyond 8 m it is gone**"), Rig.Buffs().Num(), 0);
	Rig.Player->SetActorLocation(FVector::ZeroVector);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**and back within 8 m it is there again**"), Rig.Buffs().Num(), 1);
	TestEqual(TEXT("and is seen to arrive again"), Drawn(ECataclysmVisualMoment::DeviceGiven).Num(), 2);

	// AND WITH THE GADGETS GONE IT IS GONE.
	Gadget->HandleDeath();
	const_cast<ACataclysmMinion*>(Second)->HandleDeath();
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**with both destroyed it is gone**"), Rig.Buffs().Num(), 0);
	TestFalse(TEXT("and so is the circle"), Gadget->bAurasLooksBegun);
	return true;
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraUnbrokenGadgetTest,
	"Cataclysm.DeviceAuras.AGadgetHoldingUnbrokenGrowsTenSecondsLongAndLosesItOnlyWhenThePlayerLeaves")
{
	CATACLYSM_AURA_RIG("Greatsword", ECataclysmAbilitySlot::Support, "Slot.Support", "Unbroken");
	ACataclysmMinion* Gadget = Rig.Gadget(FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a gadget 5 m from the player"), Gadget && Gadget->StepSkillGadget())
		|| !TestEqual(TEXT("**the gadget gives the buff**"), Rig.Buffs().Num(), 1))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 4.1f);
	if (!TestEqual(TEXT("still one"), Rig.Buffs().Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("it has grown for 4 seconds, to its 50%"), Rig.Buffs()[0]->GrantedIncrease, 50.0f, 0.01f);

	// A STEP INSIDE THE CIRCLE COSTS NOTHING.
	Rig.Player->GetCharacterMovement()->Velocity = FVector(300.0f, 0.0f, 0.0f);
	Rig.Buffs()[0]->StandingBeat();
	TestEqual(TEXT("**a step inside the circle costs nothing**"), Rig.Buffs()[0]->GrantedIncrease, 50.0f, 0.01f);
	Rig.Player->GetCharacterMovement()->Velocity = FVector::ZeroVector;

	// AND IT GROWS NO FURTHER THAN THE SKILL'S OWN MOST.
	CataclysmTestWorld::RunClock(World, 9.0f);
	if (TestEqual(TEXT("it runs past its 10 seconds"), Rig.Buffs().Num(), 1))
	{
		TestEqual(TEXT("**and holds its 50%**"), Rig.Buffs()[0]->GrantedIncrease, 50.0f, 0.01f);
	}

	Rig.Player->SetActorLocation(FVector(-10.0f * M, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**beyond 8 m it is gone**"), Rig.Buffs().Num(), 0);
	Rig.Player->SetActorLocation(FVector::ZeroVector);
	CataclysmTestWorld::RunClock(World, 0.6f);
	if (TestEqual(TEXT("back within 8 m it is there again"), Rig.Buffs().Num(), 1))
	{
		TestTrue(TEXT("**and starts from nothing**"), Rig.Buffs()[0]->GrantedIncrease < 10.0f);
	}
	return true;
}

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraBuffTrapTest,
	"Cataclysm.DeviceAuras.ATrapHoldingSlipstreamOrUnbrokenGivesItForItsOwnTimeWhereverThePlayerIs")
{
	struct FBuffTrap
	{
		const TCHAR* Weapon;
		const TCHAR* Name;
		float Seconds;
	};
	for (const FBuffTrap& Each : {FBuffTrap{TEXT("Dagger"), TEXT("Slipstream"), 8.0f},
								  FBuffTrap{TEXT("Greatsword"), TEXT("Unbroken"), 10.0f}})
	{
		using namespace CataclysmDeviceAuraTest;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FRig Rig(World, TEXT("Demonic"), Each.Weapon, ECataclysmAbilitySlot::Support, TEXT("Slot.Support"));
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, At + FVector(1.0f * M, 0.0f, 0.0f));
		ACataclysmMinion* Trap = Rig.bUsable ? Rig.Trap(At) : nullptr;
		if (!TestTrue(FString::Printf(TEXT("set-up: a trap of %s 30 m from the player, and an enemy"), Each.Name), Enemy && Trap)
			|| !TestEqual(TEXT("set-up: the skill"), Rig.Skill.Name, FString(Each.Name)))
		{
			continue;
		}
		// THE PLAYER RUNS AS THE ENEMY SETS IT OFF: Unbroken's own press would be refused.
		Rig.Player->GetCharacterMovement()->Velocity = FVector(300.0f, 0.0f, 0.0f);
		TestTrue(FString::Printf(TEXT("**the trap gives %s to a running player 30 m away**"), Each.Name),
				 Trap->TriggerSkillTrap(Enemy));
		Rig.Player->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		CataclysmTestWorld::RunClock(World, Each.Seconds - 0.5f);
		if (TestEqual(FString::Printf(TEXT("**%s runs until just before its end**"), Each.Name), Rig.Buffs().Num(), 1)
			&& Each.Seconds > 9.0f)
		{
			TestEqual(TEXT("it has grown"), Rig.Buffs()[0]->GrantedIncrease, 50.0f, 0.01f);
			Rig.Player->GetCharacterMovement()->Velocity = FVector(300.0f, 0.0f, 0.0f);
			Rig.Buffs()[0]->StandingBeat();
			TestEqual(TEXT("**and a tenth of a second of walking costs 1%, as the skill says**"),
					  Rig.Buffs()[0]->GrantedIncrease, 49.0f, 0.01f);
			Rig.Player->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(FString::Printf(TEXT("**and ends after its %.0f seconds**"), Each.Seconds), Rig.Buffs().Num(), 0);
	}
	return true;
}

// ==========================================================================
// 4. The two that stay ordinary skills
// ==========================================================================

CATACLYSM_AURA_TEST(FCataclysmDeviceAuraOrdinarySkillsTest,
	"Cataclysm.DeviceAuras.TradePlacesAndUnderItsSkinStayOrdinarySkillsWhateverTheItemSays")
{
	using namespace CataclysmDeviceAuraTest;
	struct FHeld
	{
		const TCHAR* DamageType;
		ECataclysmAbilitySlot Slot;
		const TCHAR* SlotTag;
		const TCHAR* Name;
		bool bConverts;
	};
	const FHeld Rows[] = {
		{TEXT("Void"), ECataclysmAbilitySlot::Special, TEXT("Slot.Special"), TEXT("Trade Places"), false},
		{TEXT("Void"), ECataclysmAbilitySlot::Ultimate, TEXT("Slot.Ultimate"), TEXT("Under Its Skin"), false},
		{TEXT("Demonic"), ECataclysmAbilitySlot::Special, TEXT("Slot.Special"), TEXT("Echo"), true},
		{TEXT("Demonic"), ECataclysmAbilitySlot::Ultimate, TEXT("Slot.Ultimate"), TEXT("Everywhere at Once"), true},
	};
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	for (const FHeld& Each : Rows)
	{
		const FRig Rig(World, Each.DamageType, TEXT("Dagger"), Each.Slot, Each.SlotTag);
		if (!TestTrue(TEXT("set-up: a player holding a skill in the slot"), Rig.bUsable)
			|| !TestEqual(TEXT("set-up: the skill"), Rig.Skill.Name, FString(Each.Name)))
		{
			continue;
		}
		Rig.Converts(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat);
		TestEqual(FString(Each.Name) + (Each.bConverts ? TEXT(", control: a gadget") : TEXT(": **no gadget**")),
				  Rig.System->SlotIsASkillGadget(Each.Slot), Each.bConverts);
		Rig.Converts(UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat);
		TestEqual(FString(Each.Name) + (Each.bConverts ? TEXT(", control: a trap") : TEXT(": **no trap**")),
				  Rig.System->SlotIsASkillTrap(Each.Slot), Each.bConverts);
	}
	return true;
}

#undef CATACLYSM_AURA_RIG
#undef CATACLYSM_AURA_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
