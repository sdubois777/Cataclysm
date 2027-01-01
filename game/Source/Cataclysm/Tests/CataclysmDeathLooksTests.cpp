// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmRiftCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHICH OF DEATH'S SIGNS A SKILL SHOWS, HOW LARGE AND HOW LONG (`CataclysmSkillVisualsDeath.cpp`), 2026-12-23. How it looks is judged in pictures.
 */
namespace CataclysmDeathLooksTest
{
	using EMoment = ECataclysmVisualMoment;

	/** What is drawn with this sign's model in the world and is not ending. */
	TArray<const UInstancedStaticMeshComponent*> Drawn(UWorld& World, ECataclysmDeathSign Sign)
	{
		TArray<const UInstancedStaticMeshComponent*> All;
		for (TActorIterator<ACataclysmModelLook> It(&World); It; ++It)
		{
			const UInstancedStaticMeshComponent* Its = It->IsEnding() ? nullptr : It->DrawnWith(FCataclysmDeathSigns::ModelOf(Sign));
			if (Its)
			{
				All.Add(Its);
			}
		}
		return All;
	}

	bool HasRot(const ACharacter& Body)
	{
		return UCataclysmBodyLayers::Has(*Body.GetMesh(), FCataclysmDeathSigns::OnTheBody);
	}

	/** Where a piece is told these, among the seven numbers of its material (`ACataclysmModelLook::NumbersEach`). */
	constexpr int32 LengthAt = 3;
	constexpr int32 SizeAt = 4;
	constexpr int32 BendAt = 5;

	/** A player who holds one weapon with its skills of Death, and only Death's signs are made: its effects are noted, because no test draws any. */
	struct FReaper
	{
		FReaper(UWorld* World, const TCHAR* Weapon)
		{
			Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			UCataclysmWeaponSlotsComponent* Slots = Player ? Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
			if (!State || !Controller || !Slots)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Death"));
			Slots->EquipWeaponType(Weapon);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			// ROOM FOR WHAT A SUMMON RESERVES.
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		/** Presses the skill of this name at that enemy; the skill, or null when it was not used. */
		UCataclysmSkillTemplate* Uses(const TCHAR* Name, AActor* At) const
		{
			for (const FGameplayAbilitySpec& Spec : System ? System->GetActivatableAbilities() : TArray<FGameplayAbilitySpec>())
			{
				UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
				if (Skill && Skill->SkillName == Name)
				{
					Skill->FervourCostOverride = 0.0f;
					Skill->ManaCostOverride = 0.0f;
					Skill->ClickedTarget = At;
					return System->TryActivateAbility(FGameplayAbilitySpecHandle(Spec.Handle)) ? Skill : nullptr;
				}
			}
			return nullptr;
		}

		FCataclysmSkillVisuals::FScopedTestAnswer Answer{true};
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** One that survives every blow and evades none. */
	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator(0.0, 180.0, 0.0));
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(10000000.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		return Made;
	}

	/** One with a body that every folder has. THE IMP'S OWN COMES FROM AN ART PACK that is on one machine alone, and what is asked here is of the signs. */
	ACataclysmImpCharacter* DressedEnemyAt(UWorld* World, const FVector& Where)
	{
		ACataclysmImpCharacter* Made = World->SpawnActor<ACataclysmImpCharacter>(Where, FRotator::ZeroRotator);
		if (Made && Made->GetMesh())
		{
			Made->GetMesh()->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
		}
		return Made;
	}

	/** The most of this sign that were seen at once while so much time passed. */
	int32 MostSeen(UWorld* World, ECataclysmDeathSign Sign, float Seconds)
	{
		int32 Most = Drawn(*World, Sign).Num();
		for (float Gone = 0.0f; Gone < Seconds; Gone += 0.05f)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
			Most = FMath::Max(Most, Drawn(*World, Sign).Num());
		}
		return Most;
	}
}

#define CATACLYSM_DEATH_LOOKS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksClothTest, "Cataclysm.DeathLooks.VeilstepsClothReachesAsFarAsItCuts")
{
	using namespace CataclysmDeathLooksTest;
	// HOW LONG A PIECE IS stands fourth in what its material is told.
	constexpr int32 Reach = 3;
	for (const float RadiusCm : {100.0f, 200.0f, 400.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: a player"), User))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = FVector(300.0, 0.0, 96.0);
		Place.RadiusCm = RadiusCm;
		for (const EMoment Moment : {EMoment::Leave, EMoment::Arrive})
		{
			FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Dagger_Movement"), Moment, TEXT("Death"), Place);
		}
		const TArray<const UInstancedStaticMeshComponent*> Cloths = Drawn(*World, ECataclysmDeathSign::Cloth);
		TestEqual(TEXT("one cloth drops and one rises"), Cloths.Num(), 2);
		for (const UInstancedStaticMeshComponent* Cloth : Cloths)
		{
			TestEqual(*FString::Printf(TEXT("its hem lies %.0f cm away"), RadiusCm), Cloth->PerInstanceSMCustomData[Reach], RadiusCm, 0.01f);
		}
	}
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksDeviceTest, "Cataclysm.DeathLooks.ADevicesArmStrikesAnEnemyAndNotItsOwner")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = FVector(500.0, 0.0, 30.0);
	Place.bFromADevice = true;
	Place.Toward = User->GetActorLocation();
	FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Device"), EMoment::DeviceStrikes, TEXT("Death"), Place);
	TestEqual(TEXT("what it gives its owner brings no arm"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	Place.Toward = FVector(700.0, 0.0, 96.0);
	FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Device"), EMoment::DeviceStrikes, TEXT("Death"), Place);
	TestEqual(TEXT("a blow at an enemy does"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 1);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksWoundTest, "Cataclysm.DeathLooks.RotStaysForAsLongAsTheEnemyCarriesNecrosisAndAtMostTwelveShowIt")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	TArray<ACharacter*> Enemies;
	TArray<AActor*> Wounds;
	for (int32 Index = 0; Index < 15; ++Index)
	{
		ACharacter* Enemy = DressedEnemyAt(World, FVector(300.0, Index * 200.0, 96.0));
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy) || !TestNotNull(TEXT("set-up: with a model"), Enemy->GetMesh()->GetSkeletalMeshAsset()))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.At = Enemy->GetActorLocation();
		Place.Toward = User->GetActorLocation();
		Place.Body = Enemy;
		Cast<ACataclysmEnemyCharacter>(Enemy)->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmDebuffs::NecrosisTag());
		Enemies.Add(Enemy);
		Wounds.Add(FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Dagger_Heavy"), EMoment::Wound, TEXT("Death"), Place, Enemy->GetRootComponent()));
	}
	int32 Rotten = 0;
	for (int32 Index = 0; Index < Enemies.Num(); ++Index)
	{
		Rotten += HasRot(*Enemies[Index]) ? 1 : 0;
		TestEqual(*FString::Printf(TEXT("enemy %d: struck in one frame, so the first twelve show it"), Index), HasRot(*Enemies[Index]), Index < 12);
	}
	TestEqual(TEXT("twelve of fifteen"), Rotten, 12);
	if (!TestNotNull(TEXT("the first has a wound"), Wounds[0]))
	{
		return false;
	}
	TestTrue(TEXT("it is one of this kind, and is told to end"), FCataclysmDeathLooks::Look.End(*Wounds[0]));
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RotGoesSeconds + 0.3f);
	TestTrue(TEXT("THE ROT STAYS WHEN THE LOOK OF ITS BLOW IS OVER, because the enemy still carries Necrosis"), HasRot(*Enemies[0]));
	Cast<ACataclysmEnemyCharacter>(Enemies[0])->GetAbilitySystemComponent()->RemoveLooseGameplayTag(UCataclysmDebuffs::NecrosisTag());
	// ANOTHER CONDITION KEEPS NOTHING THAT IS NOT ITS OWN.
	Cast<ACataclysmEnemyCharacter>(Enemies[0])->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmDebuffs::WeakenTag());
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RotGoesSeconds + 0.3f);
	TestFalse(TEXT("AND GOES WITH THE NECROSIS, though the enemy is still weakened"), HasRot(*Enemies[0]));
	TestTrue(TEXT("and stays on the others"), HasRot(*Enemies[1]));
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksShroudTest, "Cataclysm.DeathLooks.GraveShroudIsWoundOnItsWearersBodyUntilItEndsAndNothingHangs")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	AActor* Minion = DressedEnemyAt(World, FVector(0.0, 400.0, 96.0));
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: one beside them"), Minion))
	{
		return false;
	}
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = User->GetActorLocation();
	Place.RadiusCm = 400.0f;
	const auto Begin = [&](AActor& Wearer)
	{
		Place.At = Place.Toward = Wearer.GetActorLocation();
		return FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Dagger_Support"), EMoment::While, TEXT("Death"), Place, Wearer.GetRootComponent());
	};
	const auto Wound = [](const AActor& Wearer)
	{
		return UCataclysmBodyLayers::Has(*CastChecked<ACharacter>(&Wearer)->GetMesh(), FCataclysmDeathSigns::WoundRound);
	};
	USkeletalMeshComponent& Skin = *CastChecked<ACharacter>(User)->GetMesh();
	if (!Skin.GetSkeletalMeshAsset())
	{
		Skin.SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	}
	const auto Number = [&Skin](const TCHAR* Name)
	{
		UMaterialInstanceDynamic* const Linen = Cast<UMaterialInstanceDynamic>(Skin.GetOverlayMaterial());
		return Linen ? Linen->K2_GetScalarParameterValue(Name) : -1.0f;
	};
	AActor* OnTheUser = Begin(*User);
	TestTrue(TEXT("**LINEN IS WOUND ON ITS BODY**"), Wound(*User));
	const AActor* OnTheMinion = Begin(*Minion);
	TestTrue(TEXT("and on one that carries it for the user"), Wound(*Minion));
	int32 Models = 0;
	for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
	{
		++Models;
	}
	TestEqual(TEXT("**AND NO MODEL HANGS ON EITHER**"), Models, 0);
	if (!TestNotNull(TEXT("the first"), OnTheUser) || !TestNotNull(TEXT("and the second"), OnTheMinion))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	const float Since = Number(TEXT("From"));
	FCataclysmDeathLooks::Look.End(*OnTheUser);
	OnTheUser = Begin(*User);
	TestTrue(TEXT("SHOWN ANEW IN ONE MOMENT it stays as it is wound"), Since >= 0.0f && Number(TEXT("From")) == Since && Number(TEXT("Ends")) > World->GetTimeSeconds());
	if (!TestNotNull(TEXT("the first once more"), OnTheUser))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("also after the first one's fall would be over"), Wound(*User));
	FCataclysmDeathLooks::Look.End(*OnTheUser);
	Minion->Destroy();
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestTrue(TEXT("it falls"), Wound(*User) && Number(TEXT("Ends")) < World->GetTimeSeconds());
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::ShroudDropsSeconds + 0.1f);
	TestFalse(TEXT("**ENDED, no linen stays**"), Wound(*User));
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksGrassTest, "Cataclysm.DeathLooks.GrimSwathMowsTheGrassThatStoodAndATrapsGrassIsItsOwn")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User))
	{
		return false;
	}
	const FName Swath(TEXT("Death_Greataxe_Heavy"));
	FCataclysmVisualPlace Place;
	Place.At = User->GetActorLocation();
	Place.Toward = Place.At + FVector(400.0, 0.0, 0.0);
	Place.RadiusCm = 400.0f;
	// WHAT A SWING THAT BEGINS TELLS is the middle of its strike (`UCataclysmStrikeSkill::ShowTheStrikeToCome`).
	FCataclysmVisualPlace ToCome = Place;
	ToCome.At = (Place.At + Place.Toward) * 0.5;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), ToCome);
	TestEqual(TEXT("grass stands before the user as the swing begins"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 1);
	FCataclysmVisualPlace FromATrap = Place;
	FromATrap.At = Place.At + FVector(0.0, 900.0, 0.0);
	FromATrap.Toward = FromATrap.At + FVector(400.0, 0.0, 0.0);
	FromATrap.bFromADevice = true;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Way, TEXT("Death"), FromATrap);
	TestEqual(TEXT("A TRAP'S BLOW has grass of its own and leaves the user's standing"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 2);
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Way, TEXT("Death"), Place);
	TestEqual(TEXT("the user's blow mows what stood there and grows no more"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 2);
	CataclysmTestWorld::RunClock(World, 2.8f);
	TestEqual(TEXT("and all of it goes"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 0);
	// AN AFTERIMAGE THAT REPEATS IT while the user swings.
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), ToCome);
	FCataclysmVisualPlace Copied = ToCome;
	Copied.bFromACopy = true;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), Copied);
	TestEqual(TEXT("AN AFTERIMAGE'S SWING grows none before the user"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 1);
	Copied = FromATrap;
	Copied.bFromADevice = false;
	Copied.bFromACopy = true;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Way, TEXT("Death"), Copied);
	TestEqual(TEXT("and its blow leaves the user's standing"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 2);
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Way, TEXT("Death"), Place);
	CataclysmTestWorld::RunClock(World, 2.8f);
	TestEqual(TEXT("and none of it stays"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 0);
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), ToCome);
	CataclysmTestWorld::RunClock(World, 2.8f);
	TestEqual(TEXT("GRASS THAT NO BLOW COMES FOR goes too"), Drawn(*World, ECataclysmDeathSign::Grass).Num(), 0);

	// A STRIKE ON EVERY SIDE is told where it is made and as far as it reaches.
	ToCome.At = Place.At;
	FCataclysmDeathLooks::Look.Play(*User, Swath, EMoment::Cast, TEXT("Death"), ToCome);
	const TArray<const UInstancedStaticMeshComponent*> Round = Drawn(*World, ECataclysmDeathSign::Grass);
	if (!TestEqual(TEXT("grass for a swing all round"), Round.Num(), 1))
	{
		return false;
	}
	int32 Before = 0;
	int32 Behind = 0;
	for (int32 Index = 0; Index < Round[0]->GetInstanceCount(); ++Index)
	{
		FTransform Stands;
		Round[0]->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
		TestTrue(TEXT("no farther than it reaches"), FVector::Dist2D(Stands.GetLocation(), Place.At) <= Place.RadiusCm + 1.0);
		(Stands.GetLocation().X > Place.At.X ? Before : Behind) += 1;
	}
	TestTrue(*FString::Printf(TEXT("GRASS STANDS ON EVERY SIDE: %d before the user and %d behind"), Before, Behind),
			 Before > 0 && Behind > 0 && FMath::Abs(Before - Behind) <= (Before + Behind) / 4);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksPaleHandTest, "Cataclysm.DeathLooks.APaleHandStabsWithGravepointsSecondBlowOnly")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FReaper User(World, TEXT("Dagger"));
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(150.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a player with skills"), User.System) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	const TCHAR* const Stab = TEXT("Gravepoint");
	const auto Wounds = [&User]
	{
		return User.Answer.Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::Wound && One.Path; }).Num();
	};
	for (int32 Press = 0; Press < 3; ++Press)
	{
		if (!TestNotNull(TEXT("set-up: it is used"), User.Uses(Stab, Enemy)))
		{
			return false;
		}
		TestEqual(TEXT("PRESSED AGAIN AND AGAIN WITHOUT THE ENCHANTMENT there is never a second hand"), MostSeen(World, ECataclysmDeathSign::Arm, 1.0f), 0);
	}
	TestEqual(TEXT("set-up: each of the three struck"), Wounds(), 3);

	FCataclysmPoolAction Twice;
	Twice.Event = FName(TEXT("skill_use"));
	Twice.Percent = 100.0f;
	Twice.bRepeatSkill = true;
	Twice.RepeatSharePercent = 75.0f;
	Twice.TriggerKey = FName(TEXT("Test:Gravepoint strikes twice"));
	Twice.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Heavy"), /*ErrorIfNotFound=*/false));
	User.System->SetPoolActions({Twice});
	TestNotNull(TEXT("set-up: it is used with the row"), User.Uses(Stab, Enemy));
	TestEqual(TEXT("WITH THE ROW one hand comes, for the second blow"), MostSeen(World, ECataclysmDeathSign::Arm, 2.5f), 1);
	TestEqual(TEXT("set-up: that use struck twice"), Wounds(), 5);

	// A TRAP'S SECOND BLOW: a trap strikes with an arm of its own.
	FCataclysmSkillVisuals::BeginWound(*User.Player, *Enemy, TEXT("Death_Dagger_Heavy"), TEXT("Death"), FVector(400.0, 0.0, 0.0), {UCataclysmDebuffs::NecrosisTag()},
									   EMoment::Wound, /*AtMostSeconds=*/0.0f, /*LaidSeconds=*/0.0f, /*bFromADevice=*/true, /*bLaterBlow=*/true);
	TestEqual(TEXT("and none for a trap's"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksHourTest, "Cataclysm.DeathLooks.ReapingHoursShadowsTurnUntilTheBlowAndCutWhomItStrikes")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FReaper User(World, TEXT("Dagger"));
	ACataclysmEnemyCharacter* Stays = EnemyAt(World, FVector(300.0, 0.0, 0.0));
	ACataclysmEnemyCharacter* Leaves = EnemyAt(World, FVector(0.0, 500.0, 0.0));
	ACataclysmEnemyCharacter* Comes = EnemyAt(World, FVector(-1500.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a player with skills"), User.System) || !TestTrue(TEXT("set-up: three enemies"), Stays && Leaves && Comes))
	{
		return false;
	}
	const UCataclysmSkillTemplate* Skill = User.Uses(TEXT("Reaping Hour"), Stays);
	if (!TestNotNull(TEXT("set-up: it is used"), Skill) || !TestTrue(TEXT("set-up: the body turns before the blow"), Skill->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	const TArray<const UInstancedStaticMeshComponent*> Turning = Drawn(*World, ECataclysmDeathSign::Hour);
	if (!TestEqual(TEXT("A SHADOW UNDER EACH ENEMY WITHIN 8 METERS as the user begins to turn"), Turning.Num(), 2))
	{
		return false;
	}
	const float Turns = Turning[0]->PerInstanceSMCustomData[BendAt];
	TestTrue(*FString::Printf(TEXT("AND IT TURNS, for %.2f seconds"), Turns), Turns > 0.1f);

	// ONE WALKS OUT AND ONE WALKS IN, while the user turns.
	Leaves->SetActorLocation(FVector(0.0, 1500.0, 0.0));
	Comes->SetActorLocation(FVector(-400.0, 0.0, 0.0));
	float Waited = 0.0f;
	while (Skill->IsWaitingForTheSwingToConnect() && Waited < 3.0f)
	{
		CataclysmTestWorld::RunClock(World, 0.05f);
		Waited += 0.05f;
	}
	TestEqual(TEXT("THE BLOW FALLS AS THEY STOP"), Waited, Turns, 0.11f);
	CataclysmTestWorld::RunClock(World, 0.1f);
	int32 Turned = 0;
	int32 Cut = 0;
	for (const UInstancedStaticMeshComponent* One : Drawn(*World, ECataclysmDeathSign::Hour))
	{
		(One->PerInstanceSMCustomData[BendAt] > 0.0f ? Turned : Cut) += 1;
	}
	TestEqual(TEXT("the one that stayed is cut by the shadow that turned, and the one that left has none any more"), Turned, 1);
	TestEqual(TEXT("the one that came is cut by a shadow of its own"), Cut, 1);
	CataclysmTestWorld::RunClock(World, 1.2f);
	TestEqual(TEXT("and all are gone"), Drawn(*World, ECataclysmDeathSign::Hour).Num(), 0);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksChainTest, "Cataclysm.DeathLooks.NoChainHaulsUpABoneReaperThatComesBackByItself")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FReaper User(World, TEXT("Greataxe"));
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(250.0, 0.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a player with skills"), User.System) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	UCataclysmSummonSkill* Skill = Cast<UCataclysmSummonSkill>(User.Uses(TEXT("Exhume"), Enemy));
	if (!TestNotNull(TEXT("set-up: it is used"), Skill))
	{
		return false;
	}
	TestEqual(TEXT("PRESSED, the user hauls it up on a chain"), MostSeen(World, ECataclysmDeathSign::Chain, 2.0f), 1);
	TestEqual(TEXT("set-up: one stands"), Skill->LivingMinionCount(), 1);
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("set-up: chain and grave are gone"), Drawn(*World, ECataclysmDeathSign::Chain).Num() + Drawn(*World, ECataclysmDeathSign::Earth).Num(), 0);
	// AS IT COMES BACK AFTER ITS DEATH (`UCataclysmSummonSkill::ScheduleResummon`).
	if (!TestNotNull(TEXT("set-up: another comes by itself"), UCataclysmSummonSkill::ResummonNow(User.Player, Skill)))
	{
		return false;
	}
	TestEqual(TEXT("it has its grave"), Drawn(*World, ECataclysmDeathSign::Earth).Num(), 1);
	TestEqual(TEXT("AND NO CHAIN TO A HAND THAT DOES NOTHING"), Drawn(*World, ECataclysmDeathSign::Chain).Num(), 0);
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksRimeTest, "Cataclysm.DeathLooks.RimeStaysWhenDeathRattleIsLaidAgain")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACataclysmImpCharacter* Enemy = DressedEnemyAt(World, FVector(300.0, 0.0, 96.0));
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy"), Enemy)
		|| !TestNotNull(TEXT("set-up: with a model"), Enemy->GetMesh()->GetSkeletalMeshAsset()))
	{
		return false;
	}
	Enemy->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmDebuffs::CrippleTag());
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Enemy->GetActorLocation();
	Place.Body = Enemy;
	const auto Lay = [&] { return FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Greataxe_Support"), EMoment::Cursed, TEXT("Death"), Place, Enemy->GetRootComponent()); };
	AActor* First = Lay();
	if (!TestNotNull(TEXT("it rattles"), First) || !TestTrue(TEXT("rime lies on it"), HasRot(*Enemy)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.6f);
	// AS `FCataclysmSkillVisuals::BeginWound` DOES IT: the look before ends as the new one begins.
	FCataclysmDeathLooks::Look.End(*First);
	Lay();
	UMaterialInstanceDynamic* Layer = Cast<UMaterialInstanceDynamic>(Enemy->GetMesh()->GetOverlayMaterial());
	if (!TestNotNull(TEXT("its layer is the one that is seen"), Layer))
	{
		return false;
	}
	TestTrue(TEXT("THE RIME CLIMBS ON FROM WHERE IT STOOD and does not begin at the floor"),
			 Layer->K2_GetScalarParameterValue(TEXT("RimeWas")) >= FCataclysmDeathSigns::RimeFor(20.0f) - 0.001f);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("and stays while it is slowed"), HasRot(*Enemy));
	Enemy->GetAbilitySystemComponent()->RemoveLooseGameplayTag(UCataclysmDebuffs::CrippleTag());
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RimeGoesSeconds + 0.4f);
	TestFalse(TEXT("AND GOES WHEN IT IS NOT"), HasRot(*Enemy));
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksAshTest, "Cataclysm.DeathLooks.EveryWeakenedEnemyIsAshenAndNothingHangsOnAny")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACataclysmRiftCharacter* Rift = World->SpawnActor<ACataclysmRiftCharacter>(FVector(-400.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: a rift"), Rift))
	{
		return false;
	}
	// EVEN A THING WHOSE MODEL HAS A SKELETON.
	Rift->GetMesh()->SetSkeletalMesh(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	const auto Weaken = [&](ACataclysmEnemyCharacter& Enemy, const TCHAR* Skill, EMoment Moment)
	{
		Enemy.GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmDebuffs::WeakenTag());
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Enemy.GetActorLocation();
		Place.Body = &Enemy;
		return FCataclysmDeathLooks::Look.Begin(*User, Skill, Moment, TEXT("Death"), Place, Enemy.GetRootComponent());
	};
	const auto AshOf = [](const ACharacter& Enemy, const TCHAR* Number)
	{
		UMaterialInstanceDynamic* const Layer = Cast<UMaterialInstanceDynamic>(Enemy.GetMesh()->GetOverlayMaterial());
		return Layer ? Layer->K2_GetScalarParameterValue(Number) : 0.0f;
	};

	// MORE THAN TWELVE come into the aura in one frame.
	TArray<ACataclysmImpCharacter*> Enemies;
	TArray<AActor*> Looks;
	for (int32 Index = 0; Index < 15; ++Index)
	{
		ACataclysmImpCharacter* Enemy = DressedEnemyAt(World, FVector(300.0, Index * 200.0, 96.0));
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy) || !TestNotNull(TEXT("set-up: with a model"), Enemy->GetMesh()->GetSkeletalMeshAsset()))
		{
			return false;
		}
		Enemies.Add(Enemy);
		Looks.Add(Weaken(*Enemy, TEXT("Death_All_Aura"), EMoment::Cursed));
	}
	Weaken(*Rift, TEXT("Death_All_Aura"), EMoment::Cursed);
	int32 Ashen = 0;
	for (const ACataclysmImpCharacter* Enemy : Enemies)
	{
		Ashen += AshOf(*Enemy, TEXT("AshTo")) > 0.0f ? 1 : 0;
	}
	TestEqual(TEXT("**EVERY ENEMY THE AURA WEAKENS TURNS TO ASH**, the thirteenth too"), Ashen, 15);
	TestFalse(TEXT("**A THING DOES NOT**"), HasRot(*Rift));
	const auto Linen = [](const ACataclysmImpCharacter& Enemy)
	{
		return UCataclysmBodyLayers::Has(*Enemy.GetMesh(), FCataclysmDeathSigns::WoundRound);
	};
	TestFalse(TEXT("**AND NO LINEN IS ON ANY**"), Enemies.ContainsByPredicate([&Linen](const ACataclysmImpCharacter* Enemy) { return Linen(*Enemy); }));

	// THE LOOK OF THE AURA ENDS ON ONE THAT LEFT IT, the weakness not yet.
	if (TestNotNull(TEXT("the aura's look on the first"), Looks[0]))
	{
		FCataclysmDeathLooks::Look.End(*Looks[0]);
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("IT STAYS WHILE THE ENEMY IS WEAKENED, also out of the aura"), AshOf(*Enemies[0], TEXT("AshEnds")) > World->GetTimeSeconds());
	Enemies[0]->GetAbilitySystemComponent()->RemoveLooseGameplayTag(UCataclysmDebuffs::WeakenTag());
	Enemies[1]->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::AshGoesSeconds + 0.5f);
	TestFalse(TEXT("**AND NOT LONGER**"), HasRot(*Enemies[0]));
	TestFalse(TEXT("nor on one that died"), HasRot(*Enemies[1]));
	TestTrue(TEXT("CONTROL: the others keep theirs"), HasRot(*Enemies[2]) && HasRot(*Enemies[14]));

	// REAPING HOUR'S WOUND rots and weakens.
	ACataclysmImpCharacter* Reaped = DressedEnemyAt(World, FVector(-300.0, 0.0, 96.0));
	if (!TestNotNull(TEXT("set-up: one more"), Reaped))
	{
		return false;
	}
	Reaped->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmDebuffs::NecrosisTag());
	Weaken(*Reaped, TEXT("Death_Dagger_Ultimate"), EMoment::Wound);
	TestTrue(TEXT("**ONE THAT WAS REAPED ROTS AND IS ASHEN**"), AshOf(*Reaped, TEXT("RotCm")) > 0.0f && AshOf(*Reaped, TEXT("AshTo")) > 0.0f);
	Reaped->GetAbilitySystemComponent()->RemoveLooseGameplayTag(UCataclysmDebuffs::NecrosisTag());
	CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RotGoesSeconds + 0.5f);
	TestTrue(TEXT("the rot is healed and the ash stays"), HasRot(*Reaped) && AshOf(*Reaped, TEXT("RotEnds")) < World->GetTimeSeconds() && AshOf(*Reaped, TEXT("AshEnds")) > World->GetTimeSeconds());
	TestFalse(TEXT("and no linen is on it"), Linen(*Reaped));
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksGraveLengthTest, "Cataclysm.DeathLooks.AServantsGraveIsAsLongAsItsBodyAndNotAsItsCapsule")
{
	using namespace CataclysmDeathLooksTest;
	struct FServant
	{
		const TCHAR* Type;
		float TallCm;
	};
	for (const FServant& One : {FServant{TEXT("Husk"), 165.0f}, FServant{TEXT("BarrowGuard"), 205.0f}, FServant{TEXT("BoneReaper"), 290.0f}})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		ACataclysmMinion* Servant = User ? ACataclysmMinion::Spawn(User, FVector(400.0, 0.0, 0.0), /*Lifetime=*/60.0f, /*bBurns=*/false, One.Type) : nullptr;
		if (!TestNotNull(*FString::Printf(TEXT("set-up: a %s"), One.Type), Servant))
		{
			return false;
		}
		TestTrue(TEXT("set-up: its capsule is lower than its body"), Servant->GetSimpleCollisionHalfHeight() * 2.0f < One.TallCm);
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Servant->GetActorLocation();
		Place.Body = Servant;
		FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Greataxe_Special"), EMoment::Rises, TEXT("Death"), Place);
		const TArray<const UInstancedStaticMeshComponent*> Graves = Drawn(*World, ECataclysmDeathSign::Earth);
		if (!TestEqual(TEXT("one grave"), Graves.Num(), 1))
		{
			return false;
		}
		TestTrue(*FString::Printf(TEXT("**a %s FITS INTO IT**, and it is no longer than a quarter more"), One.Type),
				 Graves[0]->PerInstanceSMCustomData[LengthAt] >= One.TallCm && Graves[0]->PerInstanceSMCustomData[LengthAt] <= One.TallCm * 1.25f);
	}
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksRimTest, "Cataclysm.DeathLooks.BrokenEarthLiesAlongTheEdgeOfOpenGravesPitAtAnySize")
{
	using namespace CataclysmDeathLooksTest;
	for (const float RadiusCm : {250.0f, 500.0f, 1000.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: a player"), User))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = FVector(600.0, 0.0, 0.0);
		Place.RadiusCm = RadiusCm;
		FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Greataxe_Movement"), EMoment::Ground, TEXT("Death"), Place);
		const TArray<const UInstancedStaticMeshComponent*> Rims = Drawn(*World, ECataclysmDeathSign::Earth);
		if (!TestEqual(TEXT("one rim"), Rims.Num(), 1))
		{
			return false;
		}
		TestEqual(TEXT("**AS WIDE AS THE PIT**"), Rims[0]->PerInstanceSMCustomData[LengthAt], RadiusCm * 2.0f, 0.1f);
		TestEqual(TEXT("and round"), Rims[0]->PerInstanceSMCustomData[SizeAt], RadiusCm * 2.0f, 0.1f);
		TestTrue(TEXT("with nothing in its middle, or no pit is seen"), Rims[0]->PerInstanceSMCustomData[BendAt] > 4.5f);
		CataclysmTestWorld::RunClock(World, 3.0f);
		TestEqual(TEXT("and it goes with the pit"), Drawn(*World, ECataclysmDeathSign::Earth).Num(), 0);
	}
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksGuardsRimeTest, "Cataclysm.DeathLooks.RimeLiesOnWhomABarrowGuardStrikesAndOnWhomItRunsThrough")
{
	using namespace CataclysmDeathLooksTest;
	for (const EMoment Moment : {EMoment::Hit, EMoment::Crossed})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
		ACataclysmImpCharacter* Enemy = World->SpawnActor<ACataclysmImpCharacter>(FVector(300.0, 0.0, 96.0), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy"), Enemy)
			|| !TestNotNull(TEXT("set-up: with a model"), Enemy->GetMesh()->GetSkeletalMeshAsset()))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.At = Enemy->GetActorLocation();
		Place.Toward = Place.At + FVector(100.0, 0.0, 0.0);
		Place.Body = Enemy;
		FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Greatsword_Ultimate"), Moment, TEXT("Death"), Place);
		// THE SLOW IS LAID JUST AFTER ITS BLOW IS DRAWN (`ACataclysmMinion`).
		Enemy->GetAbilitySystemComponent()->AddLooseGameplayTag(UCataclysmDebuffs::CrippleTag());
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestTrue(TEXT("**RIME LIES ON IT WHILE IT IS SLOWED**"), HasRot(*Enemy));
		Enemy->GetAbilitySystemComponent()->RemoveLooseGameplayTag(UCataclysmDebuffs::CrippleTag());
		CataclysmTestWorld::RunClock(World, FCataclysmDeathSigns::RimeGoesSeconds + 0.4f);
		TestFalse(TEXT("and no longer"), HasRot(*Enemy));
	}
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksDullTest, "Cataclysm.DeathLooks.AWeaponDulledAgainWhileItLosesThatStaysDull")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	TInlineComponentArray<UStaticMeshComponent*> Parts(User);
	UStaticMeshComponent** Hand = Parts.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == FName(TEXT("RightHandWeapon")); });
	if (!TestTrue(TEXT("set-up: a player with a hand for a weapon"), Hand && *Hand))
	{
		return false;
	}
	(*Hand)->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	const auto IsDull = [Hand] { return UCataclysmBodyLayers::Has(**Hand, FCataclysmDeathSigns::Dulled); };
	TestTrue(TEXT("it is dulled"), FCataclysmDeathSigns::Dull(*User) && IsDull());
	TestFalse(TEXT("and only once"), FCataclysmDeathSigns::Dull(*User));
	FCataclysmDeathSigns::EndDull(*User);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestTrue(TEXT("SWITCHED ON AGAIN WHILE IT GOES, that counts as dulled"), FCataclysmDeathSigns::Dull(*User));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestTrue(TEXT("AND IT STAYS DULL"), IsDull());
	FCataclysmDeathSigns::EndDull(*User);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("until it ends"), IsDull());
	return true;
}

CATACLYSM_DEATH_LOOKS_TEST(FCataclysmDeathLooksAnklesTest, "Cataclysm.DeathLooks.AHusksHandsHoldAPinnedEnemysAnklesUntilItIsFree")
{
	using namespace CataclysmDeathLooksTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	AActor* Pinned = World->SpawnActor<ACataclysmImpCharacter>(FVector(600.0, 0.0, 96.0), FRotator::ZeroRotator);
	AActor* Free = World->SpawnActor<ACataclysmImpCharacter>(FVector(600.0, 900.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: an enemy"), Pinned) || !TestNotNull(TEXT("set-up: another"), Free))
	{
		return false;
	}
	const auto RisesUnder = [User](const AActor& Who)
	{
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Who.GetActorLocation();
		FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Greataxe_Special"), EMoment::Rises, TEXT("Death"), Place);
	};
	RisesUnder(*Free);
	RisesUnder(*Pinned);
	// AFTER THE HUSK HAS RISEN, as the skill does it. PINNED BY ITSELF: this player has no player state and so no ability
	// system, and a pin from such a one is refused.
	if (!TestTrue(TEXT("set-up: it is pinned"), UCataclysmSkillEffects::ApplyPin(Pinned, Pinned, 1.0f, 0.0f)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 0.2f);
	const TArray<const UInstancedStaticMeshComponent*> Hands = Drawn(*World, ECataclysmDeathSign::Arm);
	if (!TestEqual(TEXT("hands come for the pinned enemy only"), Hands.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("one at each ankle"), Hands[0]->GetInstanceCount(), 2);
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("they hold as long as it is held"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 1);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("set-up: it is free again"), UCataclysmSkillEffects::IsPinned(Pinned));
	TestEqual(TEXT("AND LET GO WHEN IT IS FREE"), Drawn(*World, ECataclysmDeathSign::Arm).Num(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
