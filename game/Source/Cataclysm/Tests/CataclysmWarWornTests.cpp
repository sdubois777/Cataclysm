// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarLooks.h"
#include "AbilitySystem/CataclysmWarWorn.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT AN ENEMY WEARS OF WAR'S FOLLOWS WHAT IT CARRIES, and the two things of War's Shield that went wrong before anybody played them: a ring that turned
 * with the user, and a second blow drawn as another weapon's. Each on the game's own path: the skill is learned and used. 2026-12-23.
 */
namespace CataclysmWarWornTest
{
	using EMoment = ECataclysmVisualMoment;

	struct FWarUser
	{
		FWarUser(UWorld* World, const TCHAR* Weapon)
		{
			ACataclysmPlayerState* const State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* const Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			UCataclysmEquipmentComponent* const Equipment = Character ? Character->GetEquipment() : nullptr;
			if (!State || !Controller || !Equipment)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(Weapon), FName(TEXT("War")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(FString(TEXT("Weapon_")) + Weapon));
			Held.DamageTypes = {FName(TEXT("War"))};
			FCataclysmItem Off, AlsoOff;
			if (FCString::Strcmp(Weapon, TEXT("Shield")) == 0)
			{
				// BESIDE A SWORD: a shield alone has no damage, and a blow without damage is not struck a second time.
				Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon2, Off, AlsoOff);
				Held.Base = TEXT("Weapon_Sword");
			}
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			for (const FGameplayAttribute& Pool : {UCataclysmVitalAttributeSet::GetMaxManaAttribute(), UCataclysmVitalAttributeSet::GetManaAttribute(),
												   UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 10000.0f);
			}
		}

		/** Learns the skill of this row and uses it, at an enemy when one is given. */
		bool Uses(FName SkillRow, const AActor* At) const
		{
			FCataclysmWeaponSkill Row;
			if (!System || !UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return false;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(UCataclysmWeaponSkills::TemplateFor(Row.Shape),
																			  UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			const FGameplayAbilitySpec* const Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* const Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Skill)
			{
				return false;
			}
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			if (At)
			{
				Skill->ClickedTarget = Character->GetWorld()->SpawnActor<ATargetPoint>(At->GetActorLocation(), FRotator::ZeroRotator);
			}
			return System->TryActivateAbility(Handle);
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAhead(UWorld* World)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* const Made = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}
}

#define CATACLYSM_WAR_WORN_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

/** Rending Strike by the game, with two of Bladestorm's stacks beside it, and then Bladestorm by the game until no armor is left. */
CATACLYSM_WAR_WORN_TEST(FCataclysmWarWornPlatesTest, "Cataclysm.WarWorn.PlatesAreTheSumOfWhatTheEnemyCarriesAndEachSourceEndsWithItsOwnTime")
{
	using namespace CataclysmWarWornTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarLooks::Look());
	const FWarUser User(World, TEXT("Sword"));
	ACataclysmEnemyCharacter* const Enemy = EnemyAhead(World);
	UCataclysmAbilitySystemComponent* const Its = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
	if (!TestTrue(TEXT("set-up"), User.System && Its))
	{
		return false;
	}
	const auto Now = [&]()
	{
		FCataclysmWarWorn::Refresh(*Enemy);
		return FCataclysmWarWorn::On(*Enemy);
	};
	const auto Bleeds = [&]() { return UCataclysmSkillEffects::HasTag(Enemy, UCataclysmDebuffs::BleedTag()); };

	TestTrue(TEXT("set-up: Rending Strike is used"), User.Uses(TEXT("War_Sword_Heavy"), Enemy));
	float ToTheBlow = 0.0f;
	while (ToTheBlow < 3.0f && Its->ArmourRemovedPercentNow() <= 0.0f)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
		ToTheBlow += 0.05f;
	}
	const double StruckAt = World->GetTimeSeconds();
	if (!TestTrue(TEXT("set-up: it has reduced the enemy's armor"), Its->ArmourRemovedPercentNow() > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("**THREE PLATES** of Rending Strike"), Now().Plates, 3);
	TestTrue(TEXT("set-up: it bleeds"), Bleeds());
	TestEqual(TEXT("and it has the open cut"), Now().Cut, 2);
	TestEqual(TEXT("a bleed is no slow: no clods"), Now().Clods, 0);

	CataclysmTestWorld::RunClock(World, 1.0f);
	for (int32 Blow = 0; Blow < 2; ++Blow)
	{
		Its->ReceivePlacedStack(TEXT("Bladestorm_ArmourRemoved"), 20.0f, 6.0f, 5, UCataclysmAbilitySystemComponent::EPlacedStackKind::ArmourRemoved);
	}
	TestEqual(TEXT("**ONE ENTRY FOR THE ENEMY**: three and two are five"), Now().Plates, 5);
	CataclysmTestWorld::RunClock(World, 6.3f);
	TestEqual(TEXT("**BLADESTORM'S TIME IS OVER, RENDING STRIKE'S IS NOT**: its three stay"), Now().Plates, 3);
	CataclysmTestWorld::RunClock(World, static_cast<float>(StruckAt + 8.3 - World->GetTimeSeconds()));
	TestEqual(TEXT("and fall when that one's is"), Now().Plates, 0);
	for (float Waited = 0.0f; Bleeds() && Waited < 20.0f; Waited += 0.25f)
	{
		TestEqual(TEXT("the cut stays for as long as it bleeds, whatever its armor"), Now().Cut, 2);
		CataclysmTestWorld::RunClock(World, 0.25f);
	}
	TestFalse(TEXT("control: the bleed ends"), Bleeds());
	TestEqual(TEXT("and closes with it"), Now().Cut, 0);

	TestTrue(TEXT("set-up: Bladestorm is used"), User.Uses(TEXT("War_Sword_Ultimate"), Enemy));
	int32 Most = 0;
	bool bNoneLeft = false;
	for (int32 Look = 0; Look < 60; ++Look)
	{
		CataclysmTestWorld::RunClock(World, 0.1f);
		const int32 Plates = Now().Plates;
		const int32 Strikes = Its->PlacedStacksNow(TEXT("Bladestorm_ArmourRemoved"));
		if (Its->ArmourRemovedPercentNow() >= 100.0f)
		{
			bNoneLeft = true;
			TestEqual(TEXT("**NO ARMOR IS LEFT: ALL HAVE FALLEN**"), Plates, 0);
		}
		else
		{
			Most = FMath::Max(Most, Plates);
			TestEqual(TEXT("one plate for each of its strikes"), Plates, Strikes);
		}
	}
	TestEqual(TEXT("four hung at once"), Most, 4);
	TestTrue(TEXT("control: there was a time with no armor left"), bNoneLeft);
	CataclysmTestWorld::RunClock(World, 10.0f);
	TestEqual(TEXT("none hangs when its armor is back"), Now().Plates, 0);
	return true;
}

/** Skirmish by the game: its sword for its four seconds, its clods for as long as the enemy is slowed at all. */
CATACLYSM_WAR_WORN_TEST(FCataclysmWarWornSwordTest, "Cataclysm.WarWorn.SkirmishsSwordGoesWithItsSkillAndTheClodsWithTheSlow")
{
	using namespace CataclysmWarWornTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const FWarUser User(World, TEXT("Sword"));
	ACataclysmEnemyCharacter* const Enemy = EnemyAhead(World);
	if (!TestTrue(TEXT("set-up"), User.System && Enemy))
	{
		return false;
	}
	const auto Now = [&]()
	{
		FCataclysmWarWorn::Refresh(*Enemy);
		return FCataclysmWarWorn::On(*Enemy);
	};
	const auto Lay = [&](ECataclysmWarSign Sign, int32 Steps)
	{
		FCataclysmWarSignAsk Ask;
		Ask.Sign = Sign;
		Ask.Steps = Steps;
		FCataclysmWarWorn::PutOn(*Enemy, Ask);
	};
	Lay(ECataclysmWarSign::Earth, 2);
	Lay(ECataclysmWarSign::StuckSword, 1);
	TestTrue(TEXT("CONTROL: without a slow neither is seen"), Now().Clods == 0 && !Now().bSword);

	UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(Enemy);
	Its->AddLooseGameplayTag(UCataclysmDebuffs::CrippleTag());
	Lay(ECataclysmWarSign::Earth, 1);
	Lay(ECataclysmWarSign::StuckSword, 1);
	TestTrue(TEXT("slowed, it has the sword"), Now().bSword);
	TestEqual(TEXT("and clods as high as the strongest slow that put them on"), Now().Clods, 2);
	CataclysmTestWorld::RunClock(World, FCataclysmWarWorn::SwordSeconds + 0.3f);
	TestFalse(TEXT("**THE SWORD FALLS OUT WITH ITS SKILL'S OWN TIME**, though somebody else's slow goes on"), Now().bSword);
	TestEqual(TEXT("**THE CLODS STAY FOR AS LONG AS IT IS SLOWED**"), Now().Clods, 2);
	Its->RemoveLooseGameplayTag(UCataclysmDebuffs::CrippleTag());
	TestEqual(TEXT("and drop off with the slow"), Now().Clods, 0);
	return true;
}

/** What the shared drawing tells of a longer effect reaches the sword; and each lasting effect of War's Sword names the condition it shows. */
CATACLYSM_WAR_WORN_TEST(FCataclysmWarWornLongerTest, "Cataclysm.WarWorn.ALongerEffectKeepsTheSwordLongerAndDropsAndGrooveEachNameTheirCondition")
{
	using namespace CataclysmWarWornTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarLooks::Look());
	const FWarUser User(World, TEXT("Sword"));
	ACataclysmEnemyCharacter* const Enemy = EnemyAhead(World);
	if (!TestTrue(TEXT("set-up"), User.System && Enemy))
	{
		return false;
	}
	const FGameplayTag Slow = UCataclysmDebuffs::CrippleTag();
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	UCataclysmTargeting::AbilitySystemOf(Enemy)->AddLooseGameplayTag(Slow);
	const auto HasTheSword = [&]()
	{
		FCataclysmWarWorn::Refresh(*Enemy);
		return FCataclysmWarWorn::On(*Enemy).bSword;
	};
	FCataclysmSkillVisuals::BeginWound(*User.Character, *Enemy, TEXT("War_Sword_Special"), TEXT("War"), User.Character->GetActorLocation(),
									   MakeArrayView(&Slow, 1), ECataclysmVisualMoment::Wound, /*AtMostSeconds=*/0.0f, /*LaidSeconds=*/6.0f);
	CataclysmTestWorld::RunClock(World, 5.0f);
	TestTrue(TEXT("**AFTER FIVE OF ITS SIX SECONDS THE SWORD STILL STICKS**"), HasTheSword());
	CataclysmTestWorld::RunClock(World, 1.3f);
	TestFalse(TEXT("and it has fallen out after them"), HasTheSword());

	int32 Drops = 0;
	int32 Grooves = 0;
	for (const FCataclysmSkillVisual& Row : FCataclysmSkillVisuals::Table())
	{
		const FString Path(Row.Path);
		const bool bDrops = Path.EndsWith(TEXT(".NS_War_Drops"));
		if (!bDrops && !Path.EndsWith(TEXT(".NS_War_Drags")))
		{
			continue;
		}
		++(bDrops ? Drops : Grooves);
		const TArray<FGameplayTag> Keeps = FCataclysmSkillVisuals::WhatKeeps(Row, {Bleed, Slow});
		TestTrue(*FString::Printf(TEXT("%s of %s stays with its own condition alone"), *FPaths::GetBaseFilename(Path), Row.SkillRow),
				 Keeps.Num() == 1 && Keeps[0].IsValid() && Keeps[0] == (bDrops ? Bleed : Slow));
	}
	TestTrue(*FString::Printf(TEXT("control: skills that leave drops (%d) and a groove (%d)"), Drops, Grooves), Drops >= 3 && Grooves >= 1);
	return true;
}

/** Combat Stance given by a trap or a gadget shows no shield on the user (`UCataclysmBuffSkill`), and used by the user itself it does. */
CATACLYSM_WAR_WORN_TEST(FCataclysmWarWornSparksTest, "Cataclysm.WarWorn.SparksJumpOnlyFromAShieldThatIsThere")
{
	using namespace CataclysmWarWornTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarLooks::Look());
	const FWarUser User(World, TEXT("Sword"));
	if (!TestNotNull(TEXT("set-up"), User.System))
	{
		return false;
	}
	const auto SparksOf = [&](EMoment Moment, bool bFromADevice = false, bool bFromACopy = false)
	{
		const int32 Before = FCataclysmWarLooks::SparksAsked;
		FCataclysmVisualPlace Place;
		Place.bFromADevice = bFromADevice;
		Place.bFromACopy = bFromACopy;
		Place.At = Place.Toward = User.Character->GetActorLocation();
		Place.Body = User.Character;
		FCataclysmSkillVisuals::Play(User.Character, TEXT("War_Sword_Support"), Moment, TEXT("War"), Place);
		return FCataclysmWarLooks::SparksAsked - Before;
	};
	TestEqual(TEXT("**WITHOUT THE STANCE'S SHIELD NO SPARKS AT AN ATTACK**"), SparksOf(EMoment::AsItLands), 0);
	TestEqual(TEXT("nor at the sweep"), SparksOf(EMoment::AllRound), 0);
	const int32 Before = FCataclysmWarLooks::SparksAsked;
	TestTrue(TEXT("set-up: Combat Stance is used"), User.Uses(TEXT("War_Sword_Support"), nullptr));
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("sparks as it begins"), FCataclysmWarLooks::SparksAsked > Before);
	TestEqual(TEXT("CONTROL: and with it at an attack"), SparksOf(EMoment::AsItLands), 1);
	TestEqual(TEXT("**NOT AT A HIT**, which is for enemies and never for the user"), SparksOf(EMoment::Hit), 0);
	TestEqual(TEXT("none at the blow of a trap or a gadget"), SparksOf(EMoment::AsItLands, /*bFromADevice=*/true), 0);
	TestEqual(TEXT("nor at a copy's"), SparksOf(EMoment::AsItLands, /*bFromADevice=*/false, /*bFromACopy=*/true), 0);
	return true;
}

/** Fortress by the game, and the user turns a quarter round inside it. */
CATACLYSM_WAR_WORN_TEST(FCataclysmWarWornRingTest, "Cataclysm.WarWorn.FortressRingDoesNotTurnWithTheUser")
{
	using namespace CataclysmWarWornTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarLooks::Look());
	const FWarUser User(World, TEXT("Shield"));
	if (!TestTrue(TEXT("set-up: Fortress is used"), User.Uses(TEXT("War_Shield_Ultimate"), nullptr)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	const TCHAR* const Ring = TEXT("/Game/Effects/Meshes/SM_War_RingOfShields.SM_War_RingOfShields");
	const ACataclysmModelLook* Stands = nullptr;
	for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
	{
		Stands = It->CountOf(Ring) > 0 && !It->IsEnding() ? *It : Stands;
	}
	if (!TestNotNull(TEXT("the ring of shields stands"), Stands))
	{
		return false;
	}
	const USceneComponent* const Drawn = Stands->DrawnWith(Ring);
	const float Faced = Drawn->GetComponentRotation().Yaw;
	User.Character->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	TestEqual(TEXT("control: the user has turned"), static_cast<float>(User.Character->GetActorRotation().Yaw), 90.0f, 0.1f);
	TestEqual(TEXT("**THE RING HAS NOT**"), static_cast<float>(Drawn->GetComponentRotation().Yaw), Faced, 0.1f);
	const FVector Was = Drawn->GetComponentLocation();
	User.Character->SetActorLocation(User.Character->GetActorLocation() + FVector(50.0f, 0.0f, 0.0f));
	TestEqual(TEXT("and it stays round the user, who may be shoved"), Drawn->GetComponentLocation(), Was + FVector(50.0f, 0.0f, 0.0f), 0.1f);
	return true;
}

/** Shield Bash by the game with the row that strikes a second time. The second blow evaded is the control. */
CATACLYSM_WAR_WORN_TEST(FCataclysmWarWornEchoTest, "Cataclysm.WarWorn.TheSecondBlowOfASkillIsSeenAsItsFirstAndNotAsAnotherWeapons")
{
	using namespace CataclysmWarWornTest;
	for (const bool bSecondIsEvaded : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		TUniquePtr<CataclysmTestWorld::FScopedEvasionRoll> Rolls = MakeUnique<CataclysmTestWorld::FScopedEvasionRoll>(99.9f);
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FWarUser User(World, TEXT("Shield"));
		ACataclysmEnemyCharacter* const Enemy = EnemyAhead(World);
		if (!TestTrue(TEXT("set-up"), User.System && Enemy))
		{
			return false;
		}
		FCataclysmPoolAction Again;
		Again.Event = FName(TEXT("hit_dealt"));
		Again.Percent = 60.0f;
		Again.EventValue = 0.4f;
		Again.bEchoHitLater = true;
		Again.TriggerKey = FName(TEXT("WarWorn:second-bash"));
		for (const TCHAR* const Tag : {TEXT("Item.Weapon.Shield"), TEXT("Element.War"), TEXT("Slot.Heavy")})
		{
			Again.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(Tag), /*ErrorIfNotFound=*/false));
		}
		User.System->SetPoolActions({Again});
		const auto Asked = [&](EMoment Moment)
		{
			return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
			{
				return One.Moment == Moment && (Moment == EMoment::Phantom || One.SkillRow == FName(TEXT("War_Shield_Heavy")));
			}).Num();
		};
		TestTrue(TEXT("set-up: Shield Bash is used"), User.Uses(TEXT("War_Shield_Heavy"), Enemy));
		for (float Waited = 0.0f; Waited < 3.0f && Asked(EMoment::Hit) == 0; Waited += 0.05f)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		TestEqual(TEXT("its own blow is seen"), Asked(EMoment::Hit), 1);
		if (bSecondIsEvaded)
		{
			Rolls = nullptr;
			Rolls = MakeUnique<CataclysmTestWorld::FScopedEvasionRoll>(0.0f);
			TestTrue(TEXT("set-up: it evades from now on"), CataclysmTestLooks::MakeItEvade(Enemy));
		}
		const UCataclysmAbilitySystemComponent* const Its =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
		const auto HitsBefore = Its->GetResolvedHitStamp();
		const int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
		CataclysmTestWorld::RunClock(World, 0.5f);
		User.System->StepTimedGrants();
		TestTrue(TEXT("set-up: the second blow is struck"), Its->GetResolvedHitStamp() > HitsBefore);
		TestEqual(bSecondIsEvaded ? TEXT("CONTROL: evaded, it shows nothing") : TEXT("**THE SECOND IS SEEN AS THE FIRST**"), Asked(EMoment::Hit),
				  bSecondIsEvaded ? 1 : 2);
		TestEqual(TEXT("**NO BLADE BESIDE IT**"), Asked(EMoment::Phantom), 0);
		TestEqual(TEXT("and no general burst"), UCataclysmImpactEffect::TimesAsked - BurstsBefore, 0);
	}
	return true;
}

#undef CATACLYSM_WAR_WORN_TEST

#endif // WITH_AUTOMATION_TESTS
