// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeExit.h"

/**
 * The owner's Ravager tree edit of 2026-12-21: what each changed node does, on a possessed level 100 Demonic player who
 * took it through `SetPassiveAllocation`, with a control beside each.
 *
 * NO NODE'S ROW HERE IS WRITTEN BY HAND, so a node whose generated row is missing or wrong fails in play and not only in a
 * row check.
 */
namespace CataclysmRavagerTreeEditTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Resource = UCataclysmClassResourceAttributeSet;

	/** One node to take: its points, and the option chosen for a capstone or 0. */
	struct FRavagerEditPick
	{
		const TCHAR* Node;
		int32 Points;
		int32 Option;
	};

	/** A possessed level 100 Demonic player at the origin, its equipment and its ability system. */
	struct FRavagerEditPlayer
	{
		explicit FRavagerEditPlayer(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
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
		bool IsUsable() const { return State && Character && System && Equipment; }

		/** Hold exactly these nodes, at full health and no Fervour, with no defence of its own against a blow. */
		void Take(const TArray<FRavagerEditPick>& Picks) const
		{
			FCataclysmPassiveAllocation Allocation;
			for (const FRavagerEditPick& Each : Picks)
			{
				Allocation.Add(FName(Each.Node), Each.Points);
				if (Each.Option > 0)
				{
					Allocation.SetChosenOption(FName(Each.Node), Each.Option);
				}
			}
			State->SetPassiveAllocation(Allocation, TArray<FName>());
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetMaxEnergyShieldAttribute(), 0.0f);
			System->SetNumericAttributeBase(Vital::GetEnergyShieldAttribute(), 0.0f);
			SetFervour(0.0f);
			SetHealthShare(1.0f);
		}

		float MaxHealth() const { return System->GetNumericAttribute(Vital::GetMaxHealthAttribute()); }
		float Health() const { return System->GetNumericAttribute(Vital::GetHealthAttribute()); }
		void SetHealthShare(float Share) const
		{
			System->SetNumericAttributeBase(Vital::GetHealthAttribute(), MaxHealth() * Share);
		}
		float Fervour() const { return System->GetNumericAttribute(Resource::GetClassResourceAttribute()); }
		void SetFervour(float Held) const
		{
			System->SetNumericAttributeBase(Resource::GetClassResourceAttribute(), Held);
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};
}

#define CATACLYSM_RAVAGER_EDIT_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ---------------------------------------------------------------------------
// Follow Through
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerFollowThroughTest,
	"Cataclysm.RavagerTreeEdit.FollowThroughRepeatsNoMovementSkillAndNoAttackThatHoldsYouInPlace")
{
	using namespace CataclysmRavagerTreeEditTest;
	// FOLLOW THROUGH (Ravager_keystone_b_kB): "Killing an enemy with a melee attack immediately repeats that attack at no
	// cost, no more than once every 3 seconds. Kills by a minion, a Movement skill or an attack that holds you in place
	// repeat nothing." Each skill is the weapon skill table's own row, granted as a weapon grants it. THE CONTROLS: a
	// swing of the Axe, and Pyroclasm's spin, which its user walks through.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable()))
	{
		return false;
	}
	Player.Take({{TEXT("Ravager_keystone_b_kB"), 1, 0}});

	const auto KillRepeats = [this, &Player](const TCHAR* Row, const TCHAR* Name) -> bool
	{
		FCataclysmWeaponSkill Skill;
		if (!TestTrue(*FString::Printf(TEXT("set-up: the row %s exists"), Row),
					  UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(Row), Skill))
			|| !TestEqual(*FString::Printf(TEXT("set-up: the skill of the row %s"), Row), Skill.Name, FString(Name)))
		{
			return false;
		}
		const FGameplayAbilitySpecHandle Handle = Player.System->GiveAbilityInSlot(
			UCataclysmWeaponSkills::TemplateFor(Skill.Shape), Skill.Slot, /*Level=*/100, Player.Character);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? Player.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Held = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestNotNull(*FString::Printf(TEXT("set-up: %s is granted"), Name), Held))
		{
			return false;
		}
		UCataclysmWeaponSkills::StampOnto(*Held, Skill);
		const bool bEarned = UCataclysmFollowThrough::NoteMeleeKill(Player.Character, FName(*Skill.Name));
		TestEqual(*FString::Printf(TEXT("%s: a repeat waits exactly when one was earned"), Name),
				  Player.System->PendingFollowThrough().IsValid(), bEarned);
		Player.System->ClearPendingFollowThrough();
		Player.System->ClearAbility(Handle);
		return bEarned;
	};

	TestTrue(TEXT("control: Cleaving Blow's kill repeats it"), KillRepeats(TEXT("War_Axe_Heavy"), TEXT("Cleaving Blow")));
	TestTrue(TEXT("control: and Pyroclasm's, whose user walks while it spins"),
			 KillRepeats(TEXT("Demonic_Greataxe_Ultimate"), TEXT("Pyroclasm")));

	TestFalse(TEXT("**Everywhere at Once moves you, so its kill repeats nothing**"),
			  KillRepeats(TEXT("Demonic_Dagger_Ultimate"), TEXT("Everywhere at Once")));
	TestFalse(TEXT("**nor does Danse Macabre's**"),
			  KillRepeats(TEXT("Death_Sword_Ultimate"), TEXT("Danse Macabre")));
	TestFalse(TEXT("**nor Pale Rider's**"), KillRepeats(TEXT("Death_Spear_Ultimate"), TEXT("Pale Rider")));

	TestFalse(TEXT("**Backswing holds you in place, so its kill repeats nothing**"),
			  KillRepeats(TEXT("Demonic_Greatsword_Heavy"), TEXT("Backswing")));
	TestFalse(TEXT("**nor does The Whole Weight's**"),
			  KillRepeats(TEXT("Demonic_Greatsword_Ultimate"), TEXT("The Whole Weight")));
	TestFalse(TEXT("**nor Warlord's Decree's**"),
			  KillRepeats(TEXT("War_Greatsword_Ultimate"), TEXT("Warlord's Decree")));
	TestFalse(TEXT("**nor Skull Splitter's**"), KillRepeats(TEXT("War_Axe_Ultimate"), TEXT("Skull Splitter")));

	TestTrue(TEXT("none of them spent the 3 seconds"), Player.System->MayFollowThrough());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
