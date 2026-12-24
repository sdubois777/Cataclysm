// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * An enemy that is struck notices who struck it, wherever that one stands, calls the enemies near it, and forgets after
 * five seconds. The project owner, 2026-12-06 (issue #3188), `docs/Cataclysm_GDD_v2.md`, "How an enemy notices the
 * player"; built on 2026-12-23 with the ranged weapons' longer reach (issue #2948), and the coordinating session's five
 * rulings of that day.
 *
 * AN ENEMY HERE NOTICES FROM 15 M and everybody who strikes stands 40 m from it, so its search finds nobody. WHAT IS ASKED
 * IS `ChooseTarget`, which every think asks, and once `Think` itself. NO WORLD HERE IS TICKED: nobody walks, no brain
 * thinks by itself, and the clock moves only where a test moves it.
 *
 * Helper names carry the subject, so no unity build meets two of one name.
 */
namespace CataclysmNoticeTest
{
	constexpr float NoticeM = 100.0f;

	/** Where the attackers stand: past every notice distance. */
	constexpr float NoticeFarM = 40.0f * NoticeM;

	/** An ordinary character of a side, with this much health and a blow of nought. */
	ACataclysmEnemyCharacter* NoticeStandIn(UWorld* World, const FVector& At, ECataclysmTeam Side, float Health = 1000.0f)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(At, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Side));
			Made->SetHealth(Health);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	ACataclysmEnemyController* NoticeBrainOf(const APawn* Whom)
	{
		return Whom ? Cast<ACataclysmEnemyController>(Whom->GetController()) : nullptr;
	}

	/** Whom it would go after now, or null. */
	AActor* NoticeChoiceOf(const APawn* Whom)
	{
		const ACataclysmEnemyController* Brain = NoticeBrainOf(Whom);
		return Brain ? Brain->ChooseTarget() : nullptr;
	}

	float NoticeHealthOf(const AActor* Whom)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Whom);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	/** `By` takes ten health off `Whom`, or `Damage`. True when it lost some. */
	bool NoticeStrike(AActor* By, AActor* Whom, float Damage = 10.0f)
	{
		const float Before = NoticeHealthOf(Whom);
		UCataclysmSkillEffects::ApplyDirectDamage(By, Whom, Damage);
		return NoticeHealthOf(Whom) < Before;
	}

	/** A wall across the X axis at `X`, ten metres wide, blocking the visibility channel. */
	AActor* NoticeWall(UWorld* World, float X)
	{
		AActor* Wall = World->SpawnActor<AActor>(FVector(X, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (Wall)
		{
			UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 500.0f, 500.0f));
			Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Solid->SetCollisionObjectType(ECC_WorldStatic);
			Solid->SetCollisionResponseToAllChannels(ECR_Block);
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(FVector(X, 0.0f, 0.0f));
		}
		return Wall;
	}

	/** A minion of a named type standing for ten minutes, or null with the reason reported. */
	ACataclysmMinion* NoticeMinion(FAutomationTestBase& Test, AActor* Of, const TCHAR* Type, const FVector& At)
	{
		ACataclysmMinion* Made = ACataclysmMinion::Spawn(Of, At, /*Lifetime=*/600.0f, /*bBurns=*/false, FString(Type));
		if (!Made || Made->TypeName != FString(Type))
		{
			Test.AddError(FString::Printf(TEXT("set-up: DT_MinionTypes could not supply the %s row"), Type));
			return nullptr;
		}
		return Made;
	}
}

#define CATACLYSM_NOTICE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * Struck from 40 m it goes after the attacker, and five seconds after the last damage it has forgotten. THE CONTROL: before
 * the blow it stands idle. The second blow, at 4.9 s, starts the five seconds anew, so at 9.8 s it still goes.
 */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeStruckTest,
	"Cataclysm.Notice.AnEnemyStruckFromBeyondItsNoticeGoesAfterTheAttackerForFiveSeconds")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = NoticeStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Archer = NoticeStandIn(World, FVector(NoticeFarM, 0.0f, 0.0f), ECataclysmTeam::Players);
	ACataclysmEnemyController* Brain = NoticeBrainOf(Enemy);
	if (!TestTrue(TEXT("set-up: an enemy with a brain, and an attacker"), Enemy && Archer && Brain)
		|| !TestTrue(TEXT("set-up: the attacker stands past its notice distance"), Enemy->NoticesFromCm() < NoticeFarM))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: not struck, it stands idle"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::Idle));

	TestTrue(TEXT("set-up: the blow takes health"), NoticeStrike(Archer, Enemy));
	TestEqual(TEXT("**struck, it goes after somebody**"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::Chasing));
	TestTrue(TEXT("**the attacker**"), Brain->CurrentTarget.Get() == Archer);

	World->TimeSeconds += 4.9;
	TestTrue(TEXT("**4.9 seconds on it still does**"), NoticeChoiceOf(Enemy) == Archer);
	TestTrue(TEXT("set-up: a second blow takes health"), NoticeStrike(Archer, Enemy));
	World->TimeSeconds += 4.9;
	TestTrue(TEXT("**every further damage starts the five seconds anew**"), NoticeChoiceOf(Enemy) == Archer);
	World->TimeSeconds += 0.2;
	TestNull(TEXT("**5.1 seconds after the last it has forgotten**"), NoticeChoiceOf(Enemy));
	TestEqual(TEXT("**and stands idle again**"), static_cast<int32>(Brain->Think()),
			  static_cast<int32>(ECataclysmBrainAction::Idle));
	return true;
}

/**
 * A burn's ticks count as being struck, or a group burning from afar would stand still until it is dead. THE CONTROL: the
 * burn laid and no tick come, it has noticed nobody.
 */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeTickTest, "Cataclysm.Notice.ATickOfBurningCountsAsBeingStruck")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = NoticeStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Burner = NoticeStandIn(World, FVector(NoticeFarM, 0.0f, 0.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: an enemy and an attacker"), Enemy && Burner)
		|| !TestTrue(TEXT("set-up: the burn is laid"),
					 UCataclysmSkillEffects::ApplyBurn(Burner, Enemy, /*HitDamage=*/20.0f, /*bScalesWithInstigator=*/false)))
	{
		return false;
	}
	TestNull(TEXT("CONTROL: before its first tick it has noticed nobody"), NoticeChoiceOf(Enemy));
	const float Before = NoticeHealthOf(Enemy);
	CataclysmTestWorld::RunClock(World, 1.5f);
	if (!TestTrue(TEXT("set-up: a tick took health"), NoticeHealthOf(Enemy) < Before))
	{
		return false;
	}
	TestTrue(TEXT("**after a tick it goes after the one who set it alight**"), NoticeChoiceOf(Enemy) == Burner);
	return true;
}

/**
 * THE CALL. One is struck. THE ONE 5 M FROM IT notices the attacker too. THE ONE 5 M FROM IT BEHIND A WALL does not, nor
 * does THE ONE 7 M FROM IT, which stands 2 m from the called one: one that was called calls nobody, not even when it is
 * struck itself afterwards.
 */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeCallTest,
	"Cataclysm.Notice.TheStruckOneCallsThoseWithinSixMetresInAClearLineAndACalledOneCallsNobody")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Struck = NoticeStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Near = NoticeStandIn(World, FVector(0.0f, 5.0f * NoticeM, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Behind = NoticeStandIn(World, FVector(-5.0f * NoticeM, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Further = NoticeStandIn(World, FVector(0.0f, 7.0f * NoticeM, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Archer = NoticeStandIn(World, FVector(NoticeFarM, 0.0f, 0.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: four enemies and an attacker"), Struck && Near && Behind && Further && Archer)
		|| !TestNotNull(TEXT("set-up: a wall"), NoticeWall(World, -2.5f * NoticeM)))
	{
		return false;
	}
	TestNull(TEXT("CONTROL: before the blow the near one has noticed nobody"), NoticeChoiceOf(Near));
	TestTrue(TEXT("set-up: the blow takes health"), NoticeStrike(Archer, Struck));
	TestTrue(TEXT("the one struck goes after the attacker"), NoticeChoiceOf(Struck) == Archer);
	TestTrue(TEXT("**and so does the one 5 m from it**"), NoticeChoiceOf(Near) == Archer);
	TestNull(TEXT("**not the one 5 m from it behind a wall**"), NoticeChoiceOf(Behind));
	TestNull(TEXT("**nor the one 7 m from it, 2 m from the called one**"), NoticeChoiceOf(Further));

	TestTrue(TEXT("set-up: the called one is struck"), NoticeStrike(Archer, Near));
	TestNull(TEXT("**a called one calls nobody, struck or not**"), NoticeChoiceOf(Further));
	return true;
}

/** A blow that kills is a blow: the one beside the dead one goes after the attacker. */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeKilledTest, "Cataclysm.Notice.AnEnemyKilledFromAfarHasCalledTheOneBesideIt")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Killed = NoticeStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters, /*Health=*/5.0f);
	ACataclysmEnemyCharacter* Beside = NoticeStandIn(World, FVector(0.0f, 3.0f * NoticeM, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Archer = NoticeStandIn(World, FVector(NoticeFarM, 0.0f, 0.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: two enemies and an attacker"), Killed && Beside && Archer))
	{
		return false;
	}
	NoticeStrike(Archer, Killed, /*Damage=*/500.0f);
	TestTrue(TEXT("set-up: the blow killed"), !IsValid(Killed) || UCataclysmSkillEffects::IsDead(Killed));
	TestTrue(TEXT("**the one beside it goes after the attacker**"), NoticeChoiceOf(Beside) == Archer);
	return true;
}

/** With somebody within its notice distance it takes the nearest, as ever; with nobody there, the attacker far off. */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeNearestTest,
	"Cataclysm.Notice.SomebodyWithinItsNoticeComesBeforeTheAttackerFarAway")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = NoticeStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Archer = NoticeStandIn(World, FVector(NoticeFarM, 0.0f, 0.0f), ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Close = NoticeStandIn(World, FVector(0.0f, 8.0f * NoticeM, 0.0f), ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: an enemy and two against it"), Enemy && Archer && Close)
		|| !TestTrue(TEXT("set-up: the blow takes health"), NoticeStrike(Archer, Enemy)))
	{
		return false;
	}
	TestTrue(TEXT("**it takes the one 8 m away**"), NoticeChoiceOf(Enemy) == Close);
	Close->SetActorLocation(FVector(0.0f, 60.0f * NoticeM, 0.0f));
	TestTrue(TEXT("**and with nobody near, the attacker**"), NoticeChoiceOf(Enemy) == Archer);
	return true;
}

/**
 * WHO THE ATTACKER IS. Struck by an Imp it goes after the Imp; struck by a Bolt Turret, or by a Spike Trap, after the one
 * who placed it. Three enemies, 100 m apart, so none is near another.
 */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeDealerTest,
	"Cataclysm.Notice.AMinionIsGoneAfterItselfAndADeviceSendsTheEnemyToItsOwner")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Owner =
		NoticeStandIn(World, FVector(0.0f, -NoticeFarM, 0.0f), ECataclysmTeam::Players);
	if (!TestNotNull(TEXT("set-up: the one who commands them"), Owner))
	{
		return false;
	}
	const TCHAR* const Types[] = {TEXT("Imp"), TEXT("BoltTurret"), TEXT("SpikeTrap")};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Types); ++Index)
	{
		const FVector At(Index * 100.0f * NoticeM, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* Enemy = NoticeStandIn(World, At, ECataclysmTeam::Monsters);
		ACataclysmMinion* Minion = NoticeMinion(*this, Owner, Types[Index], At + FVector(NoticeFarM, 0.0f, 0.0f));
		if (!Enemy || !Minion)
		{
			return false;
		}
		TestTrue(*FString::Printf(TEXT("set-up: the %s's blow takes health"), Types[Index]), NoticeStrike(Minion, Enemy));
		const AActor* Expected = Index == 0 ? static_cast<AActor*>(Minion) : static_cast<AActor*>(Owner);
		const AActor* Chosen = NoticeChoiceOf(Enemy);
		TestTrue(*FString::Printf(TEXT("**struck by a %s it goes after %s (it chose %s)**"), Types[Index],
								  *GetNameSafe(Expected), *GetNameSafe(Chosen)),
				 Chosen == Expected);
	}
	return true;
}

/**
 * While the player who struck has vanished nothing chooses them, and when that ends within the five seconds the enemy goes
 * after them again. THE VANISHING IS THIN AIR'S, which hides a moving player from more than 10 m away.
 */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeVanishedTest,
	"Cataclysm.Notice.AVanishedAttackerIsNotChosenUntilTheyAreSeenAgain")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector(NoticeFarM, 0.0f, 0.0f), FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Enemy = NoticeStandIn(World, FVector::ZeroVector, ECataclysmTeam::Monsters);
	UCataclysmAbilitySystemComponent* System = State ? State->GetCataclysmAbilitySystemComponent() : nullptr;
	if (!TestTrue(TEXT("set-up: a player and an enemy"), Player && System && Enemy))
	{
		return false;
	}
	Player->SetPlayerState(State);
	Player->OnRep_PlayerState();
	Player->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));

	FCataclysmStatModifier Row;
	Row.Bucket = ECataclysmStatBucket::Flat;
	Row.Source = ECataclysmModifierSource::PassiveKeystone;
	Row.Value = 10.0f;
	TMap<FName, FCataclysmStatInputs> Stats;
	FCataclysmStatInputs& Line =
		Stats.FindOrAdd(FName(UCataclysmAbilitySystemComponent::CannotBeTargetedBeyondMetresWhileMovingStat));
	Line.Base = 0.0f;
	Line.Modifiers.Add(Row);
	System->SetStatInputs(MoveTemp(Stats));

	System->NoteDidNotMove();
	if (!TestTrue(TEXT("set-up: the blow takes health"), NoticeStrike(Player, Enemy)))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: standing still the attacker is gone after"), NoticeChoiceOf(Enemy) == Player);
	System->NoteMovedMetres(1.0f);
	TestNull(TEXT("**vanished, they are not**"), NoticeChoiceOf(Enemy));
	System->NoteDidNotMove();
	TestTrue(TEXT("**seen again within the five seconds, they are**"), NoticeChoiceOf(Enemy) == Player);
	World->TimeSeconds += 5.1;
	TestNull(TEXT("**and after them, no more**"), NoticeChoiceOf(Enemy));
	return true;
}

/**
 * WHOM THIS IS NOT FOR: a player's minion, which chooses by its player's threat table, a gadget, and a Cataclysm arena's
 * boss, which takes the player at any distance. Each is struck from 40 m and keeps nobody. THE CONTROL: an ordinary enemy
 * struck by the same one does.
 */
CATACLYSM_NOTICE_TEST(FCataclysmNoticeExemptTest,
	"Cataclysm.Notice.AMinionAGadgetAndAnArenaBossKeepNobody")
{
	using namespace CataclysmNoticeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
	ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player"), State && Player))
	{
		return false;
	}
	Player->SetPlayerState(State);
	Player->OnRep_PlayerState();
	Player->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	ACataclysmMinion* Imp = NoticeMinion(*this, Player, TEXT("Imp"), FVector(2.0f * NoticeM, 0.0f, 0.0f));
	ACataclysmMinion* Turret = NoticeMinion(*this, Player, TEXT("BoltTurret"), FVector(-2.0f * NoticeM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Monster =
		NoticeStandIn(World, FVector(0.0f, NoticeFarM, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Boss =
		NoticeStandIn(World, FVector(0.0f, -NoticeFarM, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Ordinary =
		NoticeStandIn(World, FVector(NoticeFarM, -NoticeFarM, 0.0f), ECataclysmTeam::Monsters);
	if (!Imp || !Turret || !TestTrue(TEXT("set-up: three monsters"), Monster && Boss && Ordinary))
	{
		return false;
	}
	Boss->bIsACataclysmArenaBoss = true;
	const auto KeepsSomebody = [](const APawn* Whom)
	{
		const ACataclysmEnemyController* Brain = NoticeBrainOf(Whom);
		return Brain && Brain->HasNoticedSomebody();
	};
	TestTrue(TEXT("set-up: each has a brain"), NoticeBrainOf(Imp) && NoticeBrainOf(Turret) && NoticeBrainOf(Boss));
	TestTrue(TEXT("set-up: the ordinary enemy loses health"), NoticeStrike(Player, Ordinary));
	TestTrue(TEXT("CONTROL: an ordinary enemy keeps the one that struck it"), KeepsSomebody(Ordinary));
	TestTrue(TEXT("set-up: the Imp loses health"), NoticeStrike(Monster, Imp, /*Damage=*/1.0f));
	TestFalse(TEXT("**the player's Imp keeps nobody**"), KeepsSomebody(Imp));
	TestTrue(TEXT("set-up: the turret loses health"), NoticeStrike(Monster, Turret, /*Damage=*/1.0f));
	TestFalse(TEXT("**nor does the player's turret**"), KeepsSomebody(Turret));
	TestTrue(TEXT("set-up: the arena's boss loses health"), NoticeStrike(Player, Boss));
	TestFalse(TEXT("**nor does a Cataclysm arena's boss**"), KeepsSomebody(Boss));
	return true;
}

#undef CATACLYSM_NOTICE_TEST

#endif // WITH_AUTOMATION_TESTS
