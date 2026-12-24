// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTether.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHEN WHAT A SKILL SHOWS BEGINS AND ENDS, AND HOW OFTEN, 2026-12-23, through the skills that do it. How it looks is not asked here, so a test may bring a look
 * of its own.
 */
namespace CataclysmSkillMomentsTest
{
	using EMoment = ECataclysmVisualMoment;
	constexpr float M = 100.0f;

	struct FUser
	{
		FUser(UWorld* World, const FString& Weapon)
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
			State->SetCreationChoice(FName(*Weapon), FName(TEXT("Death")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			if (!System || !Equipment)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(TEXT("Weapon_") + Weapon));
			Held.DamageTypes = {FName(TEXT("Death"))};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			// ROOM FOR WHAT A SUMMON RESERVES.
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		/** The skill with this row, as a weapon grants it. */
		UCataclysmSkillTemplate* Learn(FName SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		bool UseAimedAt(UCataclysmSkillTemplate& Skill, const FVector& Point) const
		{
			Skill.ClickedTarget = Character->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator);
			return System->TryActivateAbility(Skill.GetCurrentAbilitySpecHandle());
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** The whole of what this user wears: a flat row for each of these stats, for every skill. */
	void Wears(const FUser& User, const TArray<TPair<const TCHAR*, float>>& Rows)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<const TCHAR*, float>& Row : Rows)
		{
			FCataclysmStatModifier Worn;
			Worn.Bucket = ECataclysmStatBucket::Flat;
			Worn.Source = ECataclysmModifierSource::Enchantment;
			Worn.Value = Row.Value;
			Lines.FindOrAdd(FName(Row.Key)).Modifiers.Add(Worn);
		}
		User.System->SetStatInputs(MoveTemp(Lines));
	}

	/** The one moment of one skill that `TheLook` shows, and what it made. */
	FName Skill;
	EMoment At = EMoment::Cast;
	TArray<TWeakObjectPtr<AActor>> Begun;
	int32 Ended = 0;

	const FCataclysmOtherLook TheLook = {
		[](FName Row, TOptional<EMoment> Moment) { return Row == Skill && (!Moment.IsSet() || *Moment == At); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Moments")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) {},
		[](const AActor& User, FName, EMoment, FName, const FCataclysmVisualPlace& Place, USceneComponent*) -> AActor*
		{
			AActor* const One = User.GetWorld()->SpawnActor<ATargetPoint>(Place.At, FRotator::ZeroRotator);
			Begun.Add(One);
			return One;
		},
		[](AActor& Shown)
		{
			const bool bMine = Begun.Contains(&Shown);
			if (bMine)
			{
				++Ended;
				Shown.Destroy();
			}
			return bMine;
		}};

	/** What was asked for at this moment of this skill. */
	TArray<FCataclysmSkillVisuals::FAsked> AskedAt(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, const TCHAR* Row, EMoment Moment, const TCHAR* Path)
	{
		return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
		{
			return One.SkillRow == Row && One.Moment == Moment && One.Path && FString(One.Path).Contains(Path);
		});
	}

	void Shows(FCataclysmSkillVisuals::FScopedTestAnswer& Answer, const TCHAR* Row, EMoment Moment)
	{
		Skill = Row;
		At = Moment;
		Begun.Reset();
		Ended = 0;
		Answer.InPlaceOfTheOtherLooks.Add(&TheLook);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfAMinionsChargeTest,
	"Cataclysm.SkillMoments.AMinionKilledOrTakenAwayInTheMiddleOfItsChargeStopsShowingIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Two Barrow Guards run at the farthest enemy. One dies on the way and the other is taken away; neither has a frame of its own after that. */
bool FCataclysmMomentOfAMinionsChargeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Shows(Answer, TEXT("Death_Greatsword_Ultimate"), EMoment::Carried);
	FUser User(World, TEXT("Greatsword"));
	UCataclysmSkillTemplate* Barrow = User.System ? User.Learn(Skill) : nullptr;
	if (!TestTrue(TEXT("set-up"), Barrow && EnemyAt(World, FVector(11.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	Wears(User, {{UCataclysmSummonSkill::SummonChargesFarthestWithinMetresStat, 12.0f}});
	TestTrue(TEXT("set-up: Barrow Guard is used"), User.UseAimedAt(*Barrow, FVector(5.0f * M, 0.0f, 0.0f)));
	TArray<ACataclysmMinion*> Guards;
	// THEY RISE AS THE PLAYER'S BLADE COMES DOWN, which is at once only while that movement has no file.
	for (int32 Step = 0; Step < 120 && Guards.IsEmpty(); ++Step)
	{
		for (AActor* Each : UCataclysmCommand::ThingsCommandedBy(User.Character))
		{
			if (ACataclysmMinion* Guard = Cast<ACataclysmMinion>(Each); Guard && Guard->IsMinionCharging())
			{
				Guards.Add(Guard);
			}
		}
		if (Guards.IsEmpty())
		{
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
		}
	}
	if (!TestEqual(TEXT("set-up: two guards run"), Guards.Num(), 2) || !TestEqual(TEXT("**EACH SHOWS IT**"), Begun.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: none has ended while both run"), Ended, 0);
	Guards[0]->HandleDeath();
	TestEqual(TEXT("**THE ONE THAT DIED NO LONGER DOES**"), Ended, 1);
	Guards[1]->Destroy();
	TestEqual(TEXT("**NOR THE ONE THAT WAS TAKEN AWAY**"), Ended, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheCarriedTest,
	"Cataclysm.SkillMoments.EachEnemyAReturnCarriesIsShownOnceAndToWhereItIsSetDownThoughAWallStoppedTheReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Behind a wall the enemies are carried twice: to the mark, back, and to where the return really ends. */
bool FCataclysmMomentOfTheCarriedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	for (const bool bWall : {false, true})
	{
		const FString With = bWall ? TEXT(", with a wall") : TEXT(", with no wall");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const TCHAR* const Row = TEXT("Death_Wand_Movement");
		Answer.InPlaceOfTheTable.Add({Row, EMoment::Dragged, TEXT("/Game/None.None"), ECataclysmVisualSize::Length, 100.0f, 12});
		FUser User(World, TEXT("Wand"));
		UCataclysmMovementSkill* Return = User.System ? Cast<UCataclysmMovementSkill>(User.Learn(Row)) : nullptr;
		const FVector Mark(10.0f * M, 0.0f, 0.0f);
		if (!TestNotNull(TEXT("set-up: Grave Return") + With, Return))
		{
			return false;
		}
		Wears(User, {{UCataclysmMovementSkill::MovementReturnCarriesMetresStat, 4.0f}});
		User.Character->SetActorLocation(Mark, false, nullptr, ETeleportType::TeleportPhysics);
		TestTrue(TEXT("set-up: it leaves a mark") + With, User.UseAimedAt(*Return, Mark) && Return->HasMark());
		User.Character->SetActorLocation(FVector::ZeroVector, false, nullptr, ETeleportType::TeleportPhysics);
		const TArray<ACataclysmEnemyCharacter*> Enemies = {EnemyAt(World, FVector(0.0f, 3.0f * M, 0.0f)), EnemyAt(World, FVector(0.0f, -3.0f * M, 0.0f))};
		if (!TestTrue(TEXT("set-up: two enemies") + With, Enemies[0] && Enemies[1]))
		{
			return false;
		}
		const FVector Stood[] = {Enemies[0]->GetActorLocation(), Enemies[1]->GetActorLocation()};
		if (bWall)
		{
			AActor* const Wall = World->SpawnActor<AActor>();
			UBoxComponent* const Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 8.0f * M, 5.0f * M));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(FVector(6.0f * M, 0.0f, 0.0f));
		}
		TestTrue(TEXT("set-up: it returns") + With, User.UseAimedAt(*Return, Mark));
		const double Ends = User.Character->GetActorLocation().X;
		TestTrue(TEXT("set-up: as far as it can") + With, bWall ? Ends < 6.0f * M : Ends > 9.0f * M);
		// THE EFFECT ALONE: the same moment is noted once more for the chains, which are of models and have no path.
		const TArray<FCataclysmSkillVisuals::FAsked> Shown =
			Answer.Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::Dragged && One.Path; });
		TestEqual(TEXT("**EACH OF THE TWO ONCE**") + With, Shown.Num(), 2);
		for (const FCataclysmSkillVisuals::FAsked& One : Shown)
		{
			TestTrue(TEXT("from where it stood") + With, FVector::Dist2D(One.At, Stood[0]) < 5.0f || FVector::Dist2D(One.At, Stood[1]) < 5.0f);
			TestTrue(TEXT("**TO BESIDE WHERE THE USER ENDED**") + With, FMath::Abs(One.Toward.X - Ends) < 2.5f * M && (!bWall || One.Toward.X < 6.0f * M));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheSinkTest,
	"Cataclysm.SkillMoments.WhatClosesOverASunkLeapGoesWhenItBurstsOutAndWhenItIsCutShort",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMomentOfTheSinkTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	for (const bool bCutShort : {false, true})
	{
		const FString How = bCutShort ? TEXT(", cut short") : TEXT(", at its end");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Shows(Answer, TEXT("Death_Greatsword_Movement"), EMoment::Open);
		FUser User(World, TEXT("Greatsword"));
		UCataclysmMovementSkill* Leap = User.System ? Cast<UCataclysmMovementSkill>(User.Learn(Skill)) : nullptr;
		if (!TestNotNull(TEXT("set-up: Barrow Leap") + How, Leap))
		{
			return false;
		}
		Wears(User, {{UCataclysmMovementSkill::LeapHeldSinkSecondsStat, 2.0f}});
		TestTrue(TEXT("set-up: it sinks") + How, User.UseAimedAt(*Leap, FVector(5.0f * M, 0.0f, 0.0f)) && Leap->IsSunk());
		TestEqual(TEXT("**THE GROUND CLOSES OVER IT**") + How, Begun.Num(), 1);
		TestEqual(TEXT("CONTROL: and stays closed") + How, Ended, 0);
		if (bCutShort)
		{
			User.System->CancelAbilityHandle(Leap->GetCurrentAbilitySpecHandle());
		}
		else
		{
			CataclysmTestWorld::RunClock(World, 2.2f);
		}
		TestFalse(TEXT("set-up: it is up again") + How, Leap->IsSunk());
		TestEqual(TEXT("**AND OPENS**") + How, Ended, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheSwingTest,
	"Cataclysm.SkillMoments.AStrikeToComeSaysWhenItIsAnAfterimagesAndAThrownStrikeShowsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Gravebell, swung and thrown. In the middle of the swing an afterimage repeats it. */
bool FCataclysmMomentOfTheSwingTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	const TCHAR* const Row = TEXT("Death_Greatsword_Heavy");
	for (const bool bThrown : {false, true})
	{
		const FString How = bThrown ? TEXT(", thrown") : TEXT(", swung");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Shows(Answer, Row, EMoment::Cast);
		FUser User(World, TEXT("Greatsword"));
		UCataclysmStrikeSkill* Bell = User.System ? Cast<UCataclysmStrikeSkill>(User.Learn(Row)) : nullptr;
		FCataclysmWeaponSkill Repeated;
		if (!TestTrue(TEXT("set-up: Gravebell") + How, Bell && UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Row, Repeated)))
		{
			return false;
		}
		if (bThrown)
		{
			Wears(User, {{UCataclysmStrikeSkill::StrikeThrownMetresStat, 10.0f}});
		}
		TestTrue(TEXT("set-up: used") + How, User.UseAimedAt(*Bell, FVector(3.0f * M, 0.0f, 0.0f)) && Bell->IsWaitingForTheSwingToConnect());
		if (bThrown)
		{
			TestEqual(TEXT("**NOTHING SHOWS WHERE IT WOULD HAVE STRUCK**"), Begun.Num(), 0);
			continue;
		}
		TestEqual(TEXT("CONTROL: it shows where it will strike"), Begun.Num(), 1);
		ACataclysmShadowImage* Image = World->SpawnActor<ACataclysmShadowImage>(FVector(8.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: an afterimage"), Image))
		{
			return false;
		}
		Image->Maker = User.Character;
		Image->Kind = ECataclysmShadowImageKind::Afterimage;
		Image->ExpiresAtSeconds = World->GetTimeSeconds() + 5.0;
		Image->bHoldsAnAttack = true;
		Image->AttackToRepeat = Repeated;
		Image->AttackAim = FVector(11.0f * M, 0.0f, 0.0f);
		TestTrue(TEXT("set-up: it repeats the strike"), Image->RepeatTheAttack());
		TestTrue(TEXT("set-up: while the player still swings"), Bell->IsWaitingForTheSwingToConnect());
		const TArray<FCataclysmSkillVisuals::FAsked> Told =
			Answer.Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::Cast; });
		if (TestEqual(TEXT("set-up: both say where they strike"), Told.Num(), 2))
		{
			TestFalse(TEXT("CONTROL: the player's is no copy's"), Told[0].bFromACopy);
			TestTrue(TEXT("**THE AFTERIMAGE'S SAYS THAT IT IS ONE**"), Told[1].bFromACopy);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheRingTest,
	"Cataclysm.SkillMoments.EveryShotOfARingIsShownRoundTheUserUntilAllLeaveTogether",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Restless Spirits, one after the other as its row says and all at once in a ring. */
bool FCataclysmMomentOfTheRingTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	const TCHAR* const Row = TEXT("Death_Wand_Special");
	for (const bool bRing : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Shows(Answer, Row, EMoment::Cast);
		FUser User(World, TEXT("Wand"));
		UCataclysmProjectileSkill* Spirits = User.System ? Cast<UCataclysmProjectileSkill>(User.Learn(Row)) : nullptr;
		if (!TestNotNull(TEXT("set-up: Restless Spirits"), Spirits))
		{
			return false;
		}
		if (bRing)
		{
			Wears(User, {{UCataclysmProjectileSkill::ProjectileRingAtOnceStat, 1.0f}});
		}
		TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Spirits, FVector(5.0f * M, 0.0f, 0.0f)) && Spirits->IsWaitingForTheSwingToConnect());
		if (!bRing)
		{
			TestEqual(TEXT("CONTROL: one after the other they are not shown so"), Begun.Num(), 0);
			continue;
		}
		const int32 Shots = Spirits->ProjectilesOfTheRing();
		TestEqual(TEXT("**ONE FOR EACH SHOT**"), Begun.Num(), Shots);
		FVector Together = FVector::ZeroVector;
		for (const FCataclysmSkillVisuals::FAsked& One : Answer.Asked)
		{
			if (One.Moment == EMoment::Cast)
			{
				Together += (One.Toward - One.At).GetSafeNormal2D();
				TestTrue(TEXT("and told how long until they leave"), One.Seconds > 0.0f);
			}
		}
		TestTrue(TEXT("**ON EVERY SIDE ALIKE**"), Shots > 1 && Together.Size() < 0.01);
		TestEqual(TEXT("CONTROL: all hang there until then"), Ended, 0);
		for (int32 Step = 0; Step < 200 && Spirits->IsWaitingForTheSwingToConnect(); ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.01f);
		}
		TestEqual(TEXT("**AND ALL ARE GONE AS THE SHOTS LEAVE**"), Ended, Shots);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheMagesBoltTest,
	"Cataclysm.SkillMoments.ASkeletalMagesBoltIsASungBoneThatBreaksOnWhatItStrikesAndNoOtherMinionsIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMomentOfTheMagesBoltTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	const TCHAR* const Choir = TEXT("Death_Staff_Ultimate");
	for (const TCHAR* const Kind : {TEXT("SkeletalMage"), TEXT("Ballista")})
	{
		const bool bMage = FString(Kind) == TEXT("SkeletalMage");
		const FString Of = FString(TEXT(", ")) + Kind;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FUser User(World, TEXT("Staff"));
		ACataclysmMinion* Thrower = User.System ? ACataclysmMinion::Spawn(User.Character, FVector(0.0f, 10.0f * M, 0.0f), 60.0f, /*bBurns=*/false, Kind) : nullptr;
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(8.0f * M, 10.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up") + Of, Thrower && Enemy) || !TestEqual(TEXT("set-up: of its kind") + Of, Thrower->TypeName, FString(Kind)))
		{
			return false;
		}
		Thrower->AttackChosenByItsBrain(Enemy);
		const TArray<TWeakObjectPtr<ACataclysmProjectile>> Bolts = Thrower->BoltsOfTheLastShot;
		if (!TestTrue(TEXT("set-up: it throws") + Of, !Bolts.IsEmpty() && Bolts[0].IsValid()))
		{
			return false;
		}
		TestEqual(bMage ? TEXT("**ITS BOLT IS A SUNG BONE**") : TEXT("CONTROL: a ballista's is none"), AskedAt(Answer, Choir, EMoment::Flight, TEXT("Sung_Bone")).Num(),
				  bMage ? 1 : 0);
		const int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
		for (int32 Step = 0; Step < 600; ++Step)
		{
			for (const TWeakObjectPtr<ACataclysmProjectile>& Bolt : Bolts)
			{
				if (Bolt.IsValid() && !Bolt->bFinished)
				{
					Bolt->Step(1.0f / 60.0f);
				}
			}
		}
		const TArray<FCataclysmSkillVisuals::FAsked> Breaks = AskedAt(Answer, Choir, EMoment::Finish, TEXT("Splinter_Breaks"));
		TestEqual(bMage ? TEXT("**IT BREAKS WHERE IT STRIKES**") : TEXT("CONTROL: a ballista's does not"), Breaks.Num(), bMage ? 1 : 0);
		if (bMage && Breaks.Num() == 1)
		{
			TestTrue(TEXT("on whom it struck"), Breaks[0].Body.Get() == Enemy);
			TestTrue(TEXT("onward along its flight"), (Breaks[0].Toward - Breaks[0].At).GetSafeNormal2D().X > 0.95);
			TestEqual(TEXT("**AND THE BURST OF EVERY BLOW IS NOT DRAWN OVER IT**"), UCataclysmImpactEffect::TimesAsked, BurstsBefore);
			Thrower->AttackTarget(Enemy);
			TestTrue(TEXT("CONTROL: a blow of its own without a bolt draws that burst"), UCataclysmImpactEffect::TimesAsked > BurstsBefore);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheJoinedLineTest,
	"Cataclysm.SkillMoments.AnEnemyIsShownOnceEachTimeItStepsOntoTheLineBetweenTwoMages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMomentOfTheJoinedLineTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	const TCHAR* const Row = TEXT("Death_Staff_Ultimate");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FUser User(World, TEXT("Staff"));
	const UCataclysmSkillTemplate* Choir = User.System ? User.Learn(Row) : nullptr;
	const auto MageAt = [&](double Y) { return ACataclysmMinion::Spawn(User.Character, FVector(4.0f * M, Y, 0.0f), 60.0f, /*bBurns=*/false, TEXT("SkeletalMage")); };
	ACataclysmMinion* One = Choir ? MageAt(-6.0f * M) : nullptr;
	ACataclysmMinion* Other = Choir ? MageAt(6.0f * M) : nullptr;
	ACataclysmTether* Line = One && Other ? ACataclysmTether::Join(User.Character, One, Other, 50.0f, 40.0f, 2.0f, Choir) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(9.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two mages joined by a line, and an enemy"), Line && Enemy))
	{
		return false;
	}
	const auto StandsAt = [&](double X)
	{
		Enemy->SetActorLocation(FVector(X, 0.0, 0.0), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		Line->Check();
		return AskedAt(Answer, Row, EMoment::Crossed, TEXT("Rime_On")).Num();
	};
	TestEqual(TEXT("CONTROL: nothing beside the line"), StandsAt(9.0 * M), 0);
	TestEqual(TEXT("**AS IT STEPS ONTO THE LINE**"), StandsAt(4.0 * M), 1);
	TestEqual(TEXT("set-up: it is slowed there"), Line->LastCheckCrippled, 1);
	TestEqual(TEXT("**NOT AGAIN WHILE IT STANDS THERE**"), StandsAt(4.0 * M), 1);
	TestEqual(TEXT("nor as it leaves"), StandsAt(9.0 * M), 1);
	TestEqual(TEXT("**AND AGAIN AS IT COMES BACK**"), StandsAt(4.0 * M), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMomentOfTheChoirTest,
	"Cataclysm.SkillMoments.TheSungRingIsAsWideAsItStrikesAtHalfWholeAndDoubleArea",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Bone Choir, with an enemy just inside what it reaches and one just outside. */
bool FCataclysmMomentOfTheChoirTest::RunTest(const FString&)
{
	using namespace CataclysmSkillMomentsTest;
	const TCHAR* const Row = TEXT("Death_Staff_Ultimate");
	for (const float Percent : {50.0f, 100.0f, 200.0f})
	{
		const FString With = FString::Printf(TEXT(", at %.0f percent"), Percent);
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FUser User(World, TEXT("Staff"));
		UCataclysmSkillTemplate* Choir = User.System ? User.Learn(Row) : nullptr;
		if (!TestNotNull(TEXT("set-up: Bone Choir") + With, Choir))
		{
			return false;
		}
		Wears(User, {{UCataclysmItemModifiers::AreaOfEffectStat, Percent}});
		const float ReachCm = Choir->ScaledRadiusCm();
		TestEqual(TEXT("set-up: it reaches as far as the area says") + With, ReachCm, 5.0f * M * Percent / 100.0f, 1.0f);
		const FVector Aimed(6.0f * M, 0.0f, 0.0f);
		const AActor* Inside = EnemyAt(World, Aimed + FVector(0.0, ReachCm - 20.0, 0.0));
		const AActor* Outside = EnemyAt(World, Aimed - FVector(0.0, ReachCm + 2.0 * M, 0.0));
		TestTrue(TEXT("set-up: used") + With, Inside && Outside && User.UseAimedAt(*Choir, Aimed));
		CataclysmTestWorld::RunClock(World, 2.0f);
		const TArray<FCataclysmSkillVisuals::FAsked> Ring = AskedAt(Answer, Row, EMoment::Arrive, TEXT("Choir"));
		if (TestEqual(TEXT("**ONE RING IS SUNG**") + With, Ring.Num(), 1))
		{
			TestEqual(TEXT("**AS WIDE AS IT STRIKES**") + With, Ring[0].DrawnCm, ReachCm, 1.0f);
			TestTrue(TEXT("where it strikes") + With, FVector::Dist2D(Ring[0].At, Aimed) < 5.0);
		}
		const TArray<FCataclysmSkillVisuals::FAsked> Struck = AskedAt(Answer, Row, EMoment::Hit, TEXT("Rime_On"));
		TestTrue(TEXT("**RIME COMES ON THE ONE INSIDE AND ON NOBODY ELSE**") + With, Struck.Num() == 1 && Struck[0].Body.Get() == Inside);
		TestEqual(TEXT("**AND TWO MAGES CLIMB OUT**") + With, AskedAt(Answer, Row, EMoment::Rises, TEXT("Death_Earth")).Num(), 2);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
