// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmFollowThrough.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarFervour.h"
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

		/** Put a Greataxe carrying these damage types in the first hand, so the trees of each are within reach. */
		bool WearGreataxeOf(FAutomationTestBase& Test, const TArray<FName>& DamageTypes) const
		{
			FCataclysmItem Item;
			Item.Base = FName(TEXT("Weapon_Greataxe"));
			Item.GearLevel = 0;
			Item.DamageTypes = DamageTypes;
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Equipment->EquipInto(Item, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
			return Test.TestTrue(TEXT("set-up: the Greataxe goes on"),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}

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

	/** A creature on the monsters' side at (X, Y) metres holding `Health`, with no defences and no attack. */
	ACataclysmEnemyCharacter* RavagerEditCreatureAt(UWorld* World, float X, float Y, float Health)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * 100.0f, Y * 100.0f, 0.0f), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetArmour(0.0f);
			Made->SetAttackDamage(0.0f);
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Made;
	}

	/** What one second of each class's Fervour decay takes from a player holding 50. */
	struct FRavagerEditDecays
	{
		float OutOfContact = 0.0f; // The Ravager's, 5 a second.
		float AfterAKill = 0.0f;   // The Shadow's, 10 a second.
		float OutOfCombat = 0.0f;  // The Berserker's, 10 a second.
	};
	FRavagerEditDecays RavagerEditDecaysOf(const FRavagerEditPlayer& Player)
	{
		const auto Taken = [&Player](TFunctionRef<void()> Step)
		{
			Player.SetFervour(50.0f);
			Step();
			return 50.0f - Player.Fervour();
		};
		FRavagerEditDecays Found;
		Found.OutOfContact = Taken([&Player] { UCataclysmFervour::DecayStep(Player.Character, 1.0f); });
		Found.AfterAKill = Taken([&Player] { UCataclysmFervour::KillDecayStep(Player.System, 1.0f); });
		Found.OutOfCombat = Taken([&Player] { FCataclysmWarFervour::OutOfCombatDecayStep(Player.Character, 1.0f); });
		return Found;
	}

	/** The three starting nodes whose Fervour decays, and `Others`. Their trees need Demonic, Death and War. */
	TArray<FRavagerEditPick> RavagerEditStartingNodesAnd(const TArray<FRavagerEditPick>& Others)
	{
		TArray<FRavagerEditPick> Picks = {{TEXT("Ravager_basic_spine_000"), 1, 0},
										  {TEXT("Shadow_basic_spine_000"), 1, 0},
										  {TEXT("Berserker_trunk_000"), 1, 0}};
		Picks.Append(Others);
		return Picks;
	}
	const TArray<FName> RavagerEditThreeTypes = {FName(TEXT("Demonic")), FName(TEXT("Death")), FName(TEXT("War"))};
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

// ---------------------------------------------------------------------------
// What stops or slows the decay of every class's Fervour
// ---------------------------------------------------------------------------

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerNoGroundGivenTest,
	"Cataclysm.RavagerTreeEdit.NoGroundGivenAndNowhereToRunStopTheDecayOfEveryClass")
{
	using namespace CataclysmRavagerTreeEditTest;
	// NO GROUND GIVEN (Ravager_keystone_d_kC): "Your Fervour does not decay." NOWHERE TO RUN (Ravager_capstone_200, option
	// 1): "Your Fervour does not decay while any enemy is held this way", within 8 metres. A player with a Demonic, Death
	// and War weapon holds three starting nodes whose Fervour decays: the Ravager's out of contact, the Shadow's after a
	// kill and the Berserker's out of combat. This one has met, killed and fought nobody for ten seconds. THE CONTROLS:
	// without either node all three take their rate, and with the enemy at 9 metres they do again.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}
	World->TimeSeconds += 10.0f;

	const auto Expect = [this, &Player](const TCHAR* Case, float Contact, float Kill, float Combat)
	{
		const FRavagerEditDecays Found = RavagerEditDecaysOf(Player);
		TestEqual(*FString::Printf(TEXT("%s: the Ravager's decay, out of contact"), Case), Found.OutOfContact, Contact,
				  0.001f);
		TestEqual(*FString::Printf(TEXT("%s: the Shadow's, after a kill"), Case), Found.AfterAKill, Kill, 0.001f);
		TestEqual(*FString::Printf(TEXT("%s: the Berserker's, out of combat"), Case), Found.OutOfCombat, Combat, 0.001f);
	};

	Player.Take(RavagerEditStartingNodesAnd({}));
	Expect(TEXT("control, the starting nodes alone"), 5.0f, 10.0f, 10.0f);

	Player.Take(RavagerEditStartingNodesAnd({{TEXT("Ravager_keystone_d_kC"), 1, 0}}));
	Expect(TEXT("**No Ground Given**"), 0.0f, 0.0f, 0.0f);

	Player.Take(RavagerEditStartingNodesAnd({{TEXT("Ravager_capstone_200"), 1, 1}}));
	Expect(TEXT("control, Nowhere to Run with nobody there"), 5.0f, 10.0f, 10.0f);
	ACataclysmEnemyCharacter* Enemy = RavagerEditCreatureAt(World, 6.0f, 0.0f, 100000.0f);
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	Expect(TEXT("**Nowhere to Run with an enemy at 6 metres**"), 0.0f, 0.0f, 0.0f);

	// AT 9 METRES IT IS HELD NO MORE. The Shadow's and the Berserker's decays go on at once, from the last kill and the last
	// blow; the Ravager's own counts its 3 seconds from the contact it has just lost.
	Enemy->SetActorLocation(FVector(900.0f, 0.0f, 0.0f));
	Expect(TEXT("with it at 9 metres"), 0.0f, 10.0f, 10.0f);
	World->TimeSeconds += 3.5f;
	Expect(TEXT("and 3.5 seconds later"), 5.0f, 10.0f, 10.0f);
	return true;
}

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerStokedTest,
	"Cataclysm.RavagerTreeEdit.StokedDelaysTheDecayOfEveryClass")
{
	using namespace CataclysmRavagerTreeEditTest;
	// STOKED (Ravager_basic_spine_009): "Your Fervour starts to decay 1 second later per point." At 3 points the Shadow's
	// decay starts 7 seconds after a kill and not 4, the Berserker's 6 seconds after the last blow and not 3, and the
	// Ravager's own 6 seconds after contact is lost and not 3. THE CONTROL: the same moments without Stoked.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}

	for (const int32 Points : {0, 3})
	{
		TArray<FRavagerEditPick> Others;
		if (Points > 0)
		{
			Others.Add({TEXT("Ravager_basic_spine_009"), Points, 0});
		}
		Player.Take(RavagerEditStartingNodesAnd(Others));
		// A KILL, A BLOW AND AN ENEMY IN REACH, ALL NOW. The slain creature is not named, so the grace is the plain 4.
		World->TimeSeconds += 60.0f;
		UCataclysmFervour::NoteOwnKill(Player.System, nullptr);
		Player.System->NoteHitDealt();
		Player.System->NoteEnemyInReach();

		const FString Case = FString::Printf(TEXT("%d points of Stoked"), Points);
		const float Later = static_cast<float>(Points);
		World->TimeSeconds += 2.9f + Later;
		FRavagerEditDecays Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 2.9 seconds and a second a point, the Ravager's has not begun")), Found.OutOfContact, 0.0f,
				  0.001f);
		TestEqual(*(Case + TEXT(": nor the Berserker's")), Found.OutOfCombat, 0.0f, 0.001f);
		World->TimeSeconds += 0.3f;
		Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 3.2 seconds and a second a point, the Ravager's takes 5")), Found.OutOfContact, 5.0f,
				  0.001f);
		TestEqual(*(Case + TEXT(": and the Berserker's 10")), Found.OutOfCombat, 10.0f, 0.001f);
		World->TimeSeconds += 0.7f;
		Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 3.9 seconds and a second a point, the Shadow's has not begun")), Found.AfterAKill, 0.0f,
				  0.001f);
		World->TimeSeconds += 0.3f;
		Found = RavagerEditDecaysOf(Player);
		TestEqual(*(Case + TEXT(": 4.2 seconds and a second a point, the Shadow's takes 10")), Found.AfterAKill, 10.0f,
				  0.001f);
	}
	return true;
}

CATACLYSM_RAVAGER_EDIT_TEST(FCataclysmRavagerSiegeOfOneTest,
	"Cataclysm.RavagerTreeEdit.SiegeOfOneSlowsTheRavagersDecayToo")
{
	using namespace CataclysmRavagerTreeEditTest;
	// SIEGE OF ONE (Shadow_basic_b_c1): "While you have hit a Boss in the last 2 seconds, Fervour decays 8% slower per
	// point." Five points make the Shadow's 10 a second 6 and the Ravager's 5 a second 3. The Berserker's cannot run then: a
	// hit begins combat. THE CONTROL: 2.5 seconds after the hit both take their whole rate.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FRavagerEditPlayer Player(World);
	if (!TestTrue(TEXT("set-up: a possessed player"), Player.IsUsable())
		|| !Player.WearGreataxeOf(*this, RavagerEditThreeTypes))
	{
		return false;
	}
	World->TimeSeconds += 10.0f;
	Player.Take(RavagerEditStartingNodesAnd({{TEXT("Shadow_basic_b_c1"), 5, 0}}));

	Player.System->NoteStruckABoss();
	FRavagerEditDecays Found = RavagerEditDecaysOf(Player);
	TestEqual(TEXT("the Shadow's takes 6 a second, 40% slower"), Found.AfterAKill, 6.0f, 0.001f);
	TestEqual(TEXT("**and the Ravager's 3**"), Found.OutOfContact, 3.0f, 0.001f);
	World->TimeSeconds += 2.5f;
	Found = RavagerEditDecaysOf(Player);
	TestEqual(TEXT("control: 2.5 seconds after the hit the Shadow's takes 10"), Found.AfterAKill, 10.0f, 0.001f);
	TestEqual(TEXT("control: and the Ravager's 5"), Found.OutOfContact, 5.0f, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
