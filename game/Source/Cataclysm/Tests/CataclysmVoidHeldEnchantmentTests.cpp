// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmUntilOver.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * THE VOID'S FIFTH BATCH OF SKILL ENCHANTMENTS, PLAYED: skills held, what rolls on or waits, and enemies turned on each other. And
 * what reading the fourth batch corrected. The owner approved the lines on 2026-12-23. As in
 * `CataclysmVoidStandingEnchantmentTests.cpp`, each test wears the row of the game's own table on the skill of the game's own table,
 * beside the same use without it 80 m away.
 */
namespace CataclysmVoidHeldEnchantmentTest
{
	using namespace CataclysmVoidLastSkillsTest;

	const FVector HeldElsewhere(0.0f, 80.0f * LastVoidMetre, 0.0f);

	FVector HeldMetres(float East, float North) { return FVector(East * LastVoidMetre, North * LastVoidMetre, 0.0f); }

	/** Set `Who` down at `Where`, as if it had walked there. */
	void HeldWalk(const FLastVoidCreature& Who, const FVector& Where)
	{
		Who.Actor->SetActorLocation(FVector(Where.X, Where.Y, Who.Actor->GetActorLocation().Z));
	}

	/** Leave `Who` a point of health, so the next blow kills it. */
	void HeldLeaveAPoint(const FLastVoidCreature& Who) { Who.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f); }

	/** Let go of `Skill`'s key, as the ability system tells a running skill its key came up. */
	void HeldLetGo(UCataclysmSkillTemplate* Skill)
	{
		Skill->InputReleased(Skill->GetCurrentAbilitySpecHandle(), Skill->GetCurrentActorInfo(), Skill->GetCurrentActivationInfo());
	}

	/** The key let go and pressed again while `Skill` runs. */
	void HeldPressAgain(const FLastVoidFighter& Who, const UCataclysmSkillTemplate* Skill)
	{
		if (FGameplayAbilitySpec* Spec = Who.System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()))
		{
			Who.System->AbilitySpecInputReleased(*Spec);
			Who.System->AbilitySpecInputPressed(*Spec);
		}
	}

	/** How many of `Who`'s projectiles are in the air. */
	int32 HeldShotsOf(UWorld* World, const AActor* Who)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			Count += It->GetOwner() == Who && !It->IsActorBeingDestroyed() && !It->bFinished ? 1 : 0;
		}
		return Count;
	}

	float HeldApart(const AActor* Who, const FVector& Where)
	{
		return static_cast<float>(FVector::Dist2D(Who->GetActorLocation(), Where));
	}
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidInsideStepsOnTest,
	"Cataclysm.VoidHeldEnchantment.WhenTheEnemyDiesUnderItsSkinStepsOnIntoTheNearestWithinSixMetresTwiceMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "If the enemy you cut your way out of dies, you step at once into the nearest enemy within 6 meters and come out of it for 400%,
 * up to 2 more times". Four stand in a row, 5 m between each. FIRST with the first dying alone: the fighter is inside the second at
 * once, and comes out of it for 400%, against the 300% an enemy beside the first took; the third is not touched. THEN with all four
 * dying at a blow: the second and the third die and the fourth is not touched, for two more is the most. THE CONTROL: without the
 * row the use is over when the first is dead.
 */
bool FCataclysmVoidInsideStepsOnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWho { OneDies, AllDie, WithoutTheRow };
	int32 Place = 0;
	for (const EWho Each : {EWho::OneDies, EWho::AllDie, EWho::WithoutTheRow})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector HostAt = Here + HeldMetres(6.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Host(World, HostAt);
		FLastVoidCreature Beside(World, HostAt - HeldMetres(0.0f, 5.8f));
		FLastVoidCreature Second(World, HostAt + HeldMetres(0.0f, 5.0f));
		FLastVoidCreature Third(World, HostAt + HeldMetres(0.0f, 10.0f));
		FLastVoidCreature Fourth(World, HostAt + HeldMetres(0.0f, 15.0f));
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Dagger_Ultimate"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EWho::WithoutTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
				TEXT("Positive_If_the_enemy_you_cut_your_way_out_of_dies_you_s")), 3)))
		{
			return false;
		}
		TestTrue(TEXT("it is pressed"), User.Use(Skill) && Skill->InsideOf() == Host.Actor);
		HeldLeaveAPoint(Host);
		HeldLetGo(Skill);
		TestTrue(TEXT("set-up: the first dies as the fighter comes out"), Host.IsDead());
		const float ThreeHundred = Beside.Lost();
		TestTrue(TEXT("set-up: the one beside it is struck"), ThreeHundred > 0.0f);
		TestEqual(TEXT("set-up: and the second as much"), Second.Lost(), ThreeHundred, 0.01f);
		if (Each == EWho::WithoutTheRow)
		{
			TestFalse(TEXT("control: without the row the use is over"), Skill->IsInside() || Skill->IsActive());
			continue;
		}
		TestTrue(TEXT("the fighter is inside the second at once"), Skill->InsideOf() == Second.Actor && User.Actor->IsHidden());
		if (Each == EWho::OneDies)
		{
			CataclysmTestWorld::RunClock(World, 0.3f);
			TestEqual(TEXT("which takes 400% more"), Second.Lost(), ThreeHundred * 7.0f / 3.0f, ThreeHundred * 0.02f);
			TestFalse(TEXT("and lives, so the use is over"), Skill->IsInside() || Skill->IsActive() || User.Actor->IsHidden());
			TestEqual(TEXT("and the third is not touched"), Third.Lost(), 0.0f, 0.01f);
			TestEqual(TEXT("nor the one beside the first again"), Beside.Lost(), ThreeHundred, 0.01f);
			continue;
		}
		HeldLeaveAPoint(Second);
		HeldLeaveAPoint(Third);
		HeldLeaveAPoint(Fourth);
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestTrue(TEXT("the second and the third die"), Second.IsDead() && Third.IsDead());
		TestFalse(TEXT("the fourth, a third more, is not touched"), Fourth.IsDead());
		TestFalse(TEXT("and the use is over"), Skill->IsInside() || Skill->IsActive() || User.Actor->IsHidden());
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidHostObeysTest,
	"Cataclysm.VoidHeldEnchantment.InsideItUnderItsSkinSteersTheEnemyForFourSecondsAndABossDoesNotObey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "While you are inside an enemy, it walks where you aim and attacks other enemies, and you can stay up to 4 seconds. The damage
 * still stops growing after 2 seconds. A Boss does not obey". On a player character. With the cursor on another creature the one it
 * is inside is set upon that one, and the two are hostile. With the cursor on bare floor it is sent there, and its own controller
 * walks it. 3.5 seconds on the player is still inside, and after 4 comes out for 900%, three times what the one beside takes. THE
 * CONTROLS: a boss is neither set upon anybody nor sent, and without the row the player is out after 2 seconds.
 */
bool FCataclysmVoidHostObeysTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	enum class EWho { Obeys, IsABoss, WithoutTheRow };
	for (const EWho Each : {EWho::Obeys, EWho::IsABoss, EWho::WithoutTheRow})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		const FVector HostAt = HeldMetres(6.0f, 0.0f);
		const FVector BareFloor = HeldMetres(6.0f, -8.0f);
		FStandPlayer Who(World);
		FLastVoidCreature Host(World, HostAt, Each == EWho::IsABoss ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0,
							   /*bKeepsItsBrain=*/true);
		FLastVoidCreature Other(World, HostAt + HeldMetres(0.0f, 4.0f));
		if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
		{
			return false;
		}
		UCataclysmMovementSkill* Skill = Who.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Dagger_Ultimate"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EWho::WithoutTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System,
				TEXT("Positive_While_you_are_inside_an_enemy_it_walks_where_yo")), 2)))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		TestTrue(TEXT("it is pressed"), Who.UseAt(Skill, HostAt) && Skill->InsideOf() == Host.Actor);
		Who.Controller->PointCursorForTest(nullptr, Other.Actor->GetActorLocation());
		CataclysmTestWorld::RunClock(World, 0.5f);
		const bool bObeys = Each == EWho::Obeys;
		TestEqual(TEXT("whether it is set upon the one at the cursor"),
				  UCataclysmMadness::VictimOf(Host.Actor) == Other.Actor, bObeys);
		TestEqual(TEXT("and the two are hostile"),
				  UCataclysmTeams::AttitudeBetween(Host.Actor, Other.Actor) == ETeamAttitude::Hostile
					  && UCataclysmTeams::AttitudeBetween(Other.Actor, Host.Actor) == ETeamAttitude::Hostile,
				  bObeys);

		Who.Controller->PointCursorForTest(nullptr, BareFloor);
		CataclysmTestWorld::RunClock(World, 0.5f);
		FVector SentTo = FVector::ZeroVector;
		TestEqual(TEXT("whether it is sent to bare floor at the cursor"),
				  UCataclysmMadness::WalksWhereItIsSent(Host.Actor, SentTo) && FVector::Dist2D(SentTo, BareFloor) < 50.0f, bObeys);
		if (bObeys)
		{
			ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(Host.Actor->GetController());
			if (TestNotNull(TEXT("set-up: it has its controller"), Brain))
			{
				TestEqual(TEXT("and its controller walks it"), static_cast<int32>(Brain->Think()),
						  static_cast<int32>(ECataclysmBrainAction::Guiding));
			}
		}
		HeldWalk(Host, HostAt);
		const float HostBefore = Host.Lost();
		const float OtherBefore = Other.Lost();
		CataclysmTestWorld::RunClock(World, 1.3f);
		TestEqual(TEXT("whether the player is still inside after 2.3 seconds"), Skill->IsInside(), Each != EWho::WithoutTheRow);
		if (Each == EWho::WithoutTheRow)
		{
			continue;
		}
		CataclysmTestWorld::RunClock(World, 1.2f);
		TestTrue(TEXT("and after 3.5"), Skill->IsInside());
		CataclysmTestWorld::RunClock(World, 0.7f);
		TestFalse(TEXT("and out after 4.2"), Skill->IsInside() || Skill->IsActive());
		const float Beside = Other.Lost() - OtherBefore;
		TestTrue(TEXT("the one beside it is struck"), Beside > 0.0f);
		TestEqual(TEXT("and the one it was inside for three times as much, no more than after 2 seconds"),
				  Host.Lost() - HostBefore, Beside * 3.0f, Beside * 0.03f);
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestNull(TEXT("and it is set upon nobody any more"), UCataclysmMadness::VictimOf(Host.Actor));
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTradesBackTest,
	"Cataclysm.VoidHeldEnchantment.TradePlacesPressedAgainWithinFourSecondsTradesBackAndStrikesTheSameEnemyAgain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Within 4 seconds you may use Trade Places again to trade back with the same enemy, striking it a second time". A second after the
 * trade a second press puts both back where they stood, strikes the enemy as hard again and costs nothing. THE CONTROLS: pressed
 * 4.3 seconds after the trade, nobody moves; without the row, neither.
 */
bool FCataclysmVoidTradesBackTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FTry
	{
		const TCHAR* What;
		bool bWithTheRow;
		float PressedAfter;
		bool bTradesBack;
	};
	int32 Place = 0;
	for (const FTry& Each : {FTry{TEXT("a second later"), true, 1.0f, true}, FTry{TEXT("control: too late"), true, 4.3f, false},
							 FTry{TEXT("control: without the row"), false, 1.0f, false}})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector There = Here + HeldMetres(6.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Partner(World, There);
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Dagger_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each.bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User,
				TEXT("Positive_Within_4_seconds_you_may_use_Trade_Places_again")), 1)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: it is used"), Each.What), User.Use(Skill));
		TestTrue(FString::Printf(TEXT("set-up: %s: the two have changed places"), Each.What),
				 HeldApart(User.Actor, There) < 50.0f && Partner.From(Here) < 50.0f);
		const float First = Partner.Lost();
		TestTrue(FString::Printf(TEXT("set-up: %s: and the enemy is struck"), Each.What), First > 0.0f);
		CataclysmTestWorld::RunClock(World, Each.PressedAfter);
		const float Before = Partner.Lost();
		const float Mana = User.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		HeldPressAgain(User, Skill);
		TestEqual(FString::Printf(TEXT("%s: whether both are back"), Each.What),
				  HeldApart(User.Actor, Here) < 50.0f && Partner.From(There) < 50.0f, Each.bTradesBack);
		TestEqual(FString::Printf(TEXT("%s: what the second press takes"), Each.What), Partner.Lost() - Before,
				  Each.bTradesBack ? First : 0.0f, First * 0.03f);
		TestEqual(FString::Printf(TEXT("%s: it costs nothing"), Each.What),
				  User.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()), Mana, 0.01f);
		TestFalse(FString::Printf(TEXT("%s: and the use is over"), Each.What), Skill->IsActive());
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidTradePlacesKeyTest,
	"Cataclysm.VoidHeldEnchantment.TradePlacesDoesNotKeepItsKeyWhenThePartnerIsDeadOrOutOfReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT THE ROW OF THE TRADE BACK DOES WHEN THERE IS NO TRADE BACK TO MAKE (corrected 2026-12-23). An enemy the trade itself kills
 * opens no time to trade back: the use is over. One that dies a second later ends the use at the next press. And with the partner
 * 40 m away and the skill ready again, that same press, a real one of the key, is a new use: it trades places with another enemy
 * and is paid for. THE CONTROL: with the skill not ready, the press does nothing and the time runs on.
 */
bool FCataclysmVoidTradePlacesKeyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	enum class EWho { DiesOfTheTrade, DiesLater, OutOfReachAndReady, OutOfReachNotReady };
	const FGameplayTag Key = CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::Special);
	int32 Place = 0;
	for (const EWho Each : {EWho::DiesOfTheTrade, EWho::DiesLater, EWho::OutOfReachAndReady, EWho::OutOfReachNotReady})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector There = Here + HeldMetres(6.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Partner(World, There);
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Dagger_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User,
				TEXT("Positive_Within_4_seconds_you_may_use_Trade_Places_again")), 1))
		{
			return false;
		}
		if (Each == EWho::DiesOfTheTrade)
		{
			HeldLeaveAPoint(Partner);
		}
		TestTrue(TEXT("it is used"), User.Use(Skill));
		TestTrue(TEXT("set-up: the fighter stands where the enemy stood"), HeldApart(User.Actor, There) < 50.0f);
		if (Each == EWho::DiesOfTheTrade)
		{
			TestTrue(TEXT("set-up: the trade killed it"), Partner.IsDead());
			TestFalse(TEXT("**the use is over**"), Skill->IsActive());
			continue;
		}
		TestTrue(TEXT("set-up: the time to trade back runs"), Skill->IsActive());
		CataclysmTestWorld::RunClock(World, 1.0f);
		if (Each == EWho::DiesLater)
		{
			UCataclysmSkillEffects::MarkDead(Partner.Actor);
			HeldPressAgain(User, Skill);
			TestFalse(TEXT("**a press after it died ends the use**"), Skill->IsActive());
			continue;
		}

		HeldWalk(Partner, There + HeldMetres(40.0f, 0.0f));
		const FVector OtherAt = There + HeldMetres(0.0f, 5.0f);
		FLastVoidCreature Other(World, OtherAt);
		const bool bReady = Each == EWho::OutOfReachAndReady;
		TestTrue(TEXT("set-up: it waits for its cooldown"), User.WaitsFor(ECataclysmAbilitySlot::Special));
		if (bReady)
		{
			User.System->RemoveActiveEffectsWithGrantedTags(
				FGameplayTagContainer(UCataclysmSkillSlots::CooldownTag(ECataclysmAbilitySlot::Special)));
			TestFalse(TEXT("set-up: and is ready again"), User.WaitsFor(ECataclysmAbilitySlot::Special));
		}
		const float Mana = User.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		User.System->AbilityInputTagReleased(Key);
		User.System->ProcessAbilityInput();
		User.System->AbilityInputTagPressed(Key);
		User.System->ProcessAbilityInput();
		TestEqual(TEXT("**whether that press trades places with the other enemy**"),
				  HeldApart(User.Actor, OtherAt) < 50.0f && Other.From(There) < 50.0f, bReady);
		TestEqual(TEXT("and strikes it"), Other.Lost() > 0.0f, bReady);
		TestEqual(TEXT("and is paid for"),
				  User.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()) < Mana - 1.0f, bReady);
		TestTrue(TEXT("and the time to trade back runs"), Skill->IsActive());
		TestFalse(TEXT("and no press is saved"), User.System->HasASavedPress());
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidReaperObeysNobodyTest,
	"Cataclysm.VoidHeldEnchantment.TheReaperIsNeitherSetUponAnotherNorSentAnywhere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE REAPER HUNTS ONLY THE PLAYER, the owner's rule: no skill sets it upon another enemy (`UCataclysmMadness::SetUpon`) and none
 * makes it walk elsewhere (`SendTo`). THE CONTROL: an ordinary Wraith takes both.
 */
bool FCataclysmVoidReaperObeysNobodyTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const bool bIsTheReaper : {true, false})
	{
		const FVector Here = bIsTheReaper ? FVector::ZeroVector : HeldElsewhere;
		ACataclysmWraithCharacter* Wraith = World->SpawnActor<ACataclysmWraithCharacter>(Here, FRotator::ZeroRotator);
		if (!TestNotNull(TEXT("set-up: a Wraith"), Wraith))
		{
			return false;
		}
		Wraith->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Wraith->SetHealth(100000.0f);
		FLastVoidCreature Other(World, Here + HeldMetres(3.0f, 0.0f));
		if (bIsTheReaper)
		{
			Wraith->BecomeTheReaper();
		}
		UCataclysmMadness::SendTo(Wraith, Here + HeldMetres(9.0f, 0.0f), 3.0f);
		FVector SentTo = FVector::ZeroVector;
		TestEqual(TEXT("whether it walks where it is sent"), UCataclysmMadness::WalksWhereItIsSent(Wraith, SentTo), !bIsTheReaper);
		TestEqual(TEXT("whether it is set upon another"), UCataclysmMadness::SetUpon(Wraith, Other.Actor, 3.0f), !bIsTheReaper);
		TestEqual(TEXT("and the two are hostile"),
				  UCataclysmTeams::AttitudeBetween(Other.Actor, Wraith) == ETeamAttitude::Hostile, !bIsTheReaper);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidSetsOnPartnerTest,
	"Cataclysm.VoidHeldEnchantment.AfterTradePlacesEveryEnemyWithinEightMetresButABossAttacksTheOnePutThereForThreeSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "For 3 seconds after you trade places, every enemy within 8 meters of the place you left attacks the enemy that now stands there. A
 * Boss does not". One 5 m from that place is set upon the enemy put there, and the two are hostile. After 3.2 seconds it is not. THE
 * CONTROLS: a boss as near is not, one 9 m away is not, and without the row nobody is.
 */
bool FCataclysmVoidSetsOnPartnerTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const bool bWithTheRow : {true, false})
	{
		const FVector Here = bWithTheRow ? FVector::ZeroVector : HeldElsewhere;
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Partner(World, Here + HeldMetres(6.0f, 0.0f));
		FLastVoidCreature Near(World, Here + HeldMetres(0.0f, 5.0f));
		FLastVoidCreature Boss(World, Here - HeldMetres(0.0f, 5.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		FLastVoidCreature TooFar(World, Here + HeldMetres(-9.0f, 0.0f));
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Dagger_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
				TEXT("Positive_For_3_seconds_after_you_trade_places_every_enem")), 2)))
		{
			return false;
		}
		// AIMED, for with no cursor a use takes the enemy nearest its user, which is another one here.
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Here + HeldMetres(6.0f, 0.0f)));
		TestTrue(TEXT("set-up: the enemy stands where the fighter stood"), Partner.From(Here) < 50.0f);
		TestEqual(TEXT("whether the near one attacks it"), UCataclysmMadness::VictimOf(Near.Actor) == Partner.Actor, bWithTheRow);
		TestEqual(TEXT("and whether the two are hostile"),
				  UCataclysmTeams::AttitudeBetween(Near.Actor, Partner.Actor) == ETeamAttitude::Hostile
					  && UCataclysmTeams::AttitudeBetween(Partner.Actor, Near.Actor) == ETeamAttitude::Hostile,
				  bWithTheRow);
		TestNull(TEXT("control: the boss does not"), UCataclysmMadness::VictimOf(Boss.Actor));
		TestNull(TEXT("control: nor does one 9 m away"), UCataclysmMadness::VictimOf(TooFar.Actor));
		CataclysmTestWorld::RunClock(World, 2.8f);
		TestEqual(TEXT("2.8 seconds on it still does"), UCataclysmMadness::VictimOf(Near.Actor) == Partner.Actor, bWithTheRow);
		CataclysmTestWorld::RunClock(World, 0.4f);
		TestNull(TEXT("and 3.2 seconds on no more"), UCataclysmMadness::VictimOf(Near.Actor));
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidEyeOpensTest,
	"Cataclysm.VoidHeldEnchantment.WhereNullBoltEndsAnEyeLoosesABoltASecondForFourSecondsAndAFourthClosesTheOldest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Where Null Bolt ends, an eye opens for 4 seconds: once a second it looses a bolt at the nearest enemy within 10 meters for 25%
 * weapon damage. You can have 3 eyes at once". The bolt flies 14 m and an enemy stands 5 m beside where it ends, out of its way. The
 * first bolt comes after a second, takes what a hit for 25% takes and splinters. Four bolts in all, and the eye is closed. Used four
 * times, three eyes stand and the first is not among them. THE CONTROLS: one 11 m from the eye is never struck, and without the row
 * no eye opens.
 */
bool FCataclysmVoidEyeOpensTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector Ends = HeldMetres(14.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, HeldElsewhere);
	FLastVoidCreature Near(World, Ends + HeldMetres(0.0f, 5.0f));
	FLastVoidCreature TooFar(World, Ends - HeldMetres(0.0f, 11.0f));
	FLastVoidCreature Measured(World, HeldMetres(-30.0f, 0.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Where_Null_Bolt_ends_an_eye_opens_for_4_seconds")), 4))
	{
		return false;
	}
	UCataclysmSkillEffects::ApplyHit(User.Actor, Measured.Actor, /*DamagePercent=*/25.0f, Skill->SkillTags);
	const float Quarter = Measured.Lost();
	TestTrue(TEXT("set-up: a hit for 25% takes something"), Quarter > 0.0f);

	TestTrue(TEXT("both are loosed"), User.Use(Skill) && Plain.Use(PlainSkill));
	TestEqual(TEXT("no eye while it flies"), User.System->OpenEyes.Num(), 0);
	LastVoidFlyEveryShot(World);
	TestEqual(TEXT("control: without the row no eye opens"), Plain.System->OpenEyes.Num(), 0);
	if (!TestEqual(TEXT("an eye is open where it ended"), User.System->OpenEyes.Num(), 1))
	{
		return false;
	}
	const TSharedPtr<FCataclysmOpenEye> Eye = User.System->OpenEyes[0];
	TestTrue(TEXT("14 m away"), FVector::Dist2D(Eye->At, Ends) < 60.0f);
	TestEqual(TEXT("set-up: the bolt itself struck nobody"), Near.Lost(), 0.0f, 0.01f);
	CataclysmTestWorld::RunClock(World, 0.9f);
	TestEqual(TEXT("nothing is loosed in the first 0.9 seconds"), Eye->Bolts, 0);
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestEqual(TEXT("then a bolt"), Eye->Bolts, 1);
	LastVoidFlyEveryShot(World);
	TestEqual(TEXT("which takes a quarter of the weapon's damage"), Near.Lost(), Quarter, Quarter * 0.02f);
	TestTrue(TEXT("and splinters"), Near.Carries(LastVoidSplinter));
	TestEqual(TEXT("and opens no second eye"), User.System->OpenEyes.Num(), 1);
	CataclysmTestWorld::RunClock(World, 4.0f);
	LastVoidFlyEveryShot(World);
	TestEqual(TEXT("four bolts in all"), Eye->Bolts, 4);
	TestEqual(TEXT("and it is closed"), User.System->OpenEyes.Num(), 0);
	TestEqual(TEXT("control: one 11 m from it is never struck"), TooFar.Lost(), 0.0f, 0.01f);

	TSharedPtr<FCataclysmOpenEye> First;
	for (int32 Time = 0; Time < 4; ++Time)
	{
		TestTrue(TEXT("it is loosed again"), User.UseAimedAt(Skill, HeldMetres(14.0f, 0.0f)));
		LastVoidFlyEveryShot(World);
		if (Time == 0 && !User.System->OpenEyes.IsEmpty())
		{
			First = User.System->OpenEyes[0];
		}
	}
	TestEqual(TEXT("three eyes stand after four uses"), User.System->OpenEyes.Num(), 3);
	TestTrue(TEXT("and the first is the one that closed"), First.IsValid() && !User.System->OpenEyes.Contains(First));
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidEyeAtAWallTest,
	"Cataclysm.VoidHeldEnchantment.TheEyeOfANullBoltThatAWallStoppedStandsInFrontOfTheWallAndSees",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A NULL BOLT THAT A WALL STOPS ENDS ON THE WALL'S FACE. Its eye opens 20 cm in front of it, sees an enemy 4 m off on that side, and
 * its first bolt reaches it, for what a hit for 25% takes. THE CONTROL: one behind the wall is never shot at.
 */
bool FCataclysmVoidEyeAtAWallTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FLastVoidFighter User(World, FVector::ZeroVector);
	LastVoidWall(World, HeldMetres(8.0f, 0.0f), FVector(20.0f, 1000.0f, 1000.0f));
	FLastVoidCreature Behind(World, HeldMetres(9.5f, 0.0f));
	FLastVoidCreature InFront(World, HeldMetres(6.0f, 4.0f));
	FLastVoidCreature Measured(World, HeldMetres(-30.0f, 0.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Wand_Heavy"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_Where_Null_Bolt_ends_an_eye_opens_for_4_seconds")), 4))
	{
		return false;
	}
	UCataclysmSkillEffects::ApplyHit(User.Actor, Measured.Actor, /*DamagePercent=*/25.0f, Skill->SkillTags);
	const float Quarter = Measured.Lost();
	TestTrue(TEXT("it is loosed"), User.Use(Skill));
	LastVoidFlyEveryShot(World);
	if (!TestEqual(TEXT("an eye is open"), User.System->OpenEyes.Num(), 1))
	{
		return false;
	}
	const double WallsFaceCm = 8.0 * LastVoidMetre - 20.0;
	TestEqual(TEXT("**20 cm in front of the wall's face**"), WallsFaceCm - User.System->OpenEyes[0]->At.X, 20.0, 2.0);
	CataclysmTestWorld::RunClock(World, 1.1f);
	LastVoidFlyEveryShot(World);
	TestEqual(TEXT("**its first bolt reaches the enemy on this side**"), InFront.Lost(), Quarter, Quarter * 0.02f);
	TestEqual(TEXT("control: and none is loosed at the one behind the wall"), Behind.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidDragsBackTest,
	"Cataclysm.VoidHeldEnchantment.NoWayOutDragsBackOnceWhoeverGetsMoreThanSixMetresFromItsPointWithinFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "For 4 seconds, an enemy that gets more than 6 meters away from the point of No Way Out is dragged back to it, once". One that
 * walks 7 m away is back at the point, the whole way, although the skill itself dragged it a moment before. It walks away again and
 * stays there. One that walks away after 4.3 seconds stays. FOR A USER WHOSE SPELLS PIERCE the skill is a line to the point, and one
 * it struck half way is held to the point as well. THE CONTROLS: one 5 m from the point is left alone, and without the row one 7 m
 * away is.
 */
bool FCataclysmVoidDragsBackTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Point = HeldMetres(8.0f, 0.0f);
	const FVector Away = Point + HeldMetres(0.0f, 7.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidFighter Plain(World, HeldElsewhere);
	FLastVoidCreature Goes(World, Point + HeldMetres(2.0f, 2.0f));
	FLastVoidCreature Stays(World, Point + HeldMetres(2.0f, -2.0f));
	FLastVoidCreature Late(World, Point + HeldMetres(-2.0f, 2.0f));
	FLastVoidCreature PlainGoes(World, HeldElsewhere + Point + HeldMetres(2.0f, 2.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Ultimate"));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Ultimate"));
	if (!TestTrue(TEXT("set-up: the skill is granted twice"), Skill && PlainSkill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_For_4_seconds_an_enemy_that_gets_more_than_6_me")), 2))
	{
		return false;
	}
	TestTrue(TEXT("both are used"), User.UseAimedAt(Skill, Point) && Plain.UseAimedAt(PlainSkill, HeldElsewhere + Point));
	TestTrue(TEXT("set-up: all three are dragged to the point"), Goes.From(Point) < LastVoidHeapedCm
		&& Stays.From(Point) < LastVoidHeapedCm && Late.From(Point) < LastVoidHeapedCm);
	CataclysmTestWorld::RunClock(World, 1.0f);
	HeldWalk(Goes, Away);
	HeldWalk(PlainGoes, HeldElsewhere + Away);
	HeldWalk(Stays, Point - HeldMetres(0.0f, 5.0f));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestTrue(FString::Printf(TEXT("the one 7 m away is dragged back (%.0f cm from the point)"), Goes.From(Point)),
			 Goes.From(Point) < LastVoidHeapedCm);
	TestEqual(TEXT("control: the one 5 m away is not"), Stays.From(Point), 5.0f * LastVoidMetre, 5.0f);
	TestEqual(TEXT("control: nor one 7 m away without the row"), PlainGoes.From(HeldElsewhere + Point), 7.0f * LastVoidMetre, 5.0f);
	HeldWalk(Goes, Away);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestEqual(TEXT("and not a second time"), Goes.From(Point), 7.0f * LastVoidMetre, 5.0f);
	CataclysmTestWorld::RunClock(World, 2.7f);
	HeldWalk(Late, Point + HeldMetres(-7.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestEqual(TEXT("control: one that goes after 4.3 seconds stays there"), Late.From(Point), 7.0f * LastVoidMetre, 5.0f);

	const FVector There = HeldElsewhere * 2.0f;
	FLastVoidFighter Piercing(World, There);
	FLastVoidCreature OnTheLine(World, There + HeldMetres(4.0f, 0.0f));
	UCataclysmProjectileSkill* PiercingSkill = Piercing.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Ultimate"));
	if (!TestNotNull(TEXT("set-up: the skill is granted to one whose spells pierce"), PiercingSkill)
		|| !TestTrue(TEXT("set-up: the two rows give their lines"), WearVoidRowsOn(*Piercing.System,
			{TEXT("Positive_For_4_seconds_an_enemy_that_gets_more_than_6_me"),
			 TEXT("Positive_Spells_pierce_through_all_enemies_in_their_path")}) >= 3))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Piercing.UseAimedAt(PiercingSkill, There + Point));
	TestTrue(TEXT("set-up: the one half way is struck"), OnTheLine.Lost() > 0.0f);
	TestTrue(TEXT("and dragged to the point"), OnTheLine.From(There + Point) < LastVoidHeapedCm);
	CataclysmTestWorld::RunClock(World, 1.0f);
	HeldWalk(OnTheLine, There + Away);
	CataclysmTestWorld::RunClock(World, 0.3f);
	TestTrue(FString::Printf(TEXT("**and dragged back to it (%.0f cm from the point)**"), OnTheLine.From(There + Point)),
			 OnTheLine.From(There + Point) < LastVoidHeapedCm);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidChangesTwoPlacesTest,
	"Cataclysm.VoidHeldEnchantment.FoldSpaceChangesThePlacesOfThoseRoundItsTwoPointsAndABossStays",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Fold Space changes the two places: enemies within 5 meters of where you arrive are put where you left, and those around where you
 * left are put where you arrive. It does not drag them. A Boss stays where it is". One 3 m north of where the fighter stood ends 3 m
 * north of where it arrives, and one 3 m south of the arrival ends 3 m south of the start. Both are struck. A boss is struck and
 * stays. THE CONTROL: without the row the one near the arrival is dragged toward the fighter.
 */
bool FCataclysmVoidChangesTwoPlacesTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const bool bWithTheRow : {true, false})
	{
		const FVector Here = bWithTheRow ? FVector::ZeroVector : HeldElsewhere;
		const FVector There = Here + HeldMetres(12.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature AtTheStart(World, Here + HeldMetres(0.0f, 3.0f));
		FLastVoidCreature AtTheEnd(World, There - HeldMetres(0.0f, 3.0f));
		FLastVoidCreature Boss(World, There + HeldMetres(3.0f, 0.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Staff_Movement"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User,
				TEXT("Positive_Fold_Space_changes_the_two_places_enemies_withi")), 1)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, There));
		TestTrue(TEXT("set-up: the fighter is 12 m on"), HeldApart(User.Actor, There) < 60.0f);
		TestTrue(TEXT("all three are struck"), AtTheStart.Lost() > 0.0f && AtTheEnd.Lost() > 0.0f && Boss.Lost() > 0.0f);
		if (!bWithTheRow)
		{
			TestTrue(TEXT("control: without the row the one at the end is dragged to the fighter"),
					 AtTheEnd.From(There) < LastVoidHeapedCm);
			TestTrue(TEXT("control: and the one at the start is not put there"), AtTheStart.From(There) > 6.0f * LastVoidMetre);
			continue;
		}
		TestEqual(TEXT("the one from the start stands north of the end"), AtTheStart.From(There + HeldMetres(0.0f, 3.0f)), 0.0f, 60.0f);
		TestEqual(TEXT("the one from the end stands south of the start"), AtTheEnd.From(Here - HeldMetres(0.0f, 3.0f)), 0.0f, 60.0f);
		TestEqual(TEXT("and the boss stays"), Boss.From(There + HeldMetres(3.0f, 0.0f)), 0.0f, 5.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidRackGathersTest,
	"Cataclysm.VoidHeldEnchantment.ShardRainHeldGathersAShardAQuarterSecondUpToEightAndLoosesThemAllAtTheNearestToTheAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Hold Shard Rain and its shards gather around you, one every 0.25 seconds, up to 8. Let go and all of them fly at once at the enemy
 * nearest your aim". Held 1.1 seconds, none is in the air; let go, five are, and only the nearest is struck, for five shards. Held three
 * seconds it looses eight. Tapped, one. A PLAYER whose cursor is on an enemy 10 m away strikes that one and not the one 4 m behind.
 * THE CONTROL: without the row shards fly while the key is held.
 */
bool FCataclysmVoidRackGathersTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	struct FTry
	{
		const TCHAR* What;
		float HeldSeconds;
		int32 Shards;
	};
	float OneShard = 0.0f;
	int32 Place = 0;
	for (const FTry& Each : {FTry{TEXT("tapped"), 0.0f, 1}, FTry{TEXT("held 1.1 seconds"), 1.1f, 5}, FTry{TEXT("held 3 seconds"), 3.0f, 8}})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Ahead(World, Here + HeldMetres(10.0f, 0.0f));
		FLastVoidCreature Farther(World, Here + HeldMetres(-11.0f, 0.0f));
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User,
				TEXT("Positive_Hold_Shard_Rain_and_its_shards_gather_around_you")), 1))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: it is pressed"), Each.What), User.Use(Skill));
		CataclysmTestWorld::RunClock(World, Each.HeldSeconds);
		TestEqual(FString::Printf(TEXT("%s: none is in the air while the key is held"), Each.What), HeldShotsOf(World, User.Actor), 0);
		TestEqual(FString::Printf(TEXT("%s: how many are gathered"), Each.What), Skill->ThrowsGathered, Each.Shards);
		HeldLetGo(Skill);
		TestEqual(FString::Printf(TEXT("%s: all of them fly at once"), Each.What), HeldShotsOf(World, User.Actor), Each.Shards);
		LastVoidFlyEveryShot(World);
		if (Each.Shards == 1)
		{
			OneShard = Ahead.Lost();
			TestTrue(TEXT("set-up: a shard takes something"), OneShard > 0.0f);
		}
		TestEqual(FString::Printf(TEXT("%s: every one strikes the nearest enemy"), Each.What), Ahead.Lost(), OneShard * Each.Shards,
				  OneShard * 0.02f * Each.Shards);
		TestTrue(FString::Printf(TEXT("%s: and splinters it"), Each.What), Ahead.Carries(LastVoidSplinter));
		TestEqual(FString::Printf(TEXT("%s: and not the farther one"), Each.What), Farther.Lost(), 0.0f, 0.01f);
	}

	FLastVoidFighter Plain(World, HeldElsewhere * 3.0f);
	FLastVoidCreature PlainAhead(World, HeldElsewhere * 3.0f + HeldMetres(10.0f, 0.0f));
	UCataclysmProjectileSkill* PlainSkill = Plain.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
	if (TestNotNull(TEXT("set-up: the skill is granted without the row"), PlainSkill))
	{
		TestTrue(TEXT("control: it is pressed"), Plain.Use(PlainSkill));
		TestTrue(TEXT("control: and a shard flies at once"), HeldShotsOf(World, Plain.Actor) > 0);
	}

	UWorld* Another = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a second world"), Another))
	{
		return false;
	}
	ON_SCOPE_EXIT { Another->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FStandPlayer Who(Another);
	FLastVoidCreature AtTheCursor(Another, HeldMetres(10.0f, 0.0f));
	FLastVoidCreature Behind(Another, HeldMetres(-4.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
	{
		return false;
	}
	UCataclysmProjectileSkill* Skill = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Special"));
	if (!TestNotNull(TEXT("set-up: the skill is granted to the player"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRowOn(*Who.System,
			TEXT("Positive_Hold_Shard_Rain_and_its_shards_gather_around_you")), 1))
	{
		return false;
	}
	Who.Fill(/*Attack=*/100.0f);
	TestTrue(TEXT("the player presses it"), Who.UseAt(Skill, HeldMetres(10.0f, 0.0f)));
	HeldLetGo(Skill);
	LastVoidFlyEveryShot(Another);
	TestTrue(TEXT("the enemy at the cursor is struck"), AtTheCursor.Lost() > 0.0f);
	TestEqual(TEXT("and not the nearer one behind the player"), Behind.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidHeldUnderTest,
	"Cataclysm.VoidHeldEnchantment.DraggedUnderHeldKeepsItsUserAndThoseItTookUnderTheFloorForUpToTwoSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Hold Dragged Under to stay under the floor for up to 2 seconds, with the enemies you took along. Nothing can touch you, and each of
 * them takes 50% weapon damage a second. Let go to come up". Held: the fighter and the creature 2 m away are out of sight, a blow at
 * either takes nothing, and the creature cannot act. A second on it has lost what a hit for 50% takes. LET GO, both are 12 m on, seen
 * and touchable. HELD TO THE END they come up after 2 seconds. A CANCEL brings both back where they were. THE CONTROLS: a boss as near
 * stays in sight and is not hurt, and without the row the fighter is 12 m on at the press.
 */
bool FCataclysmVoidHeldUnderTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EHow { LetGo, ToTheEnd, Cancelled, WithoutTheRow };
	int32 Place = 0;
	for (const EHow Each : {EHow::LetGo, EHow::ToTheEnd, EHow::Cancelled, EHow::WithoutTheRow})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector There = Here + HeldMetres(12.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Taken(World, Here + HeldMetres(0.0f, 2.0f));
		FLastVoidCreature Boss(World, Here - HeldMetres(0.0f, 2.0f), ACataclysmEnemyCharacter::FirstBossRarityStep);
		FLastVoidCreature Measured(World, Here - HeldMetres(30.0f, 0.0f));
		Boss.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Whip_Movement"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EHow::WithoutTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
				TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u")), 2)))
		{
			return false;
		}
		UCataclysmSkillEffects::ApplyHit(User.Actor, Measured.Actor, /*DamagePercent=*/50.0f, Skill->SkillTags);
		const float Half = Measured.Lost();
		TestTrue(TEXT("it is pressed"), User.Use(Skill));
		if (Each == EHow::WithoutTheRow)
		{
			TestTrue(TEXT("control: without the row the fighter is 12 m on at once"), HeldApart(User.Actor, There) < 60.0f);
			TestFalse(TEXT("control: and in sight"), User.Actor->IsHidden() || Taken.Actor->IsHidden());
			continue;
		}
		TestTrue(TEXT("the fighter is under the floor with one enemy"), Skill->bUnderTheFloor && Skill->HowManyAreHeldUnder() == 1);
		TestTrue(TEXT("where it stood"), HeldApart(User.Actor, Here) < 5.0f);
		TestTrue(TEXT("both out of sight"), User.Actor->IsHidden() && Taken.Actor->IsHidden());
		TestTrue(TEXT("and out of reach"), UCataclysmSkillEffects::IsUntargetable(User.Actor)
			&& UCataclysmSkillEffects::IsUntargetable(Taken.Actor));
		TestTrue(TEXT("and the enemy cannot act"), UCataclysmSkillEffects::CannotAct(Taken.Actor));
		TestFalse(TEXT("control: the boss is in sight"), Boss.Actor->IsHidden());
		const float Whole = User.Health();
		UCataclysmSkillEffects::ApplyHit(Boss.Actor, User.Actor, /*DamagePercent=*/100.0f);
		TestEqual(TEXT("a blow at the fighter takes nothing"), User.Health(), Whole, 0.01f);
		if (Each == EHow::Cancelled)
		{
			CataclysmTestWorld::RunClock(World, 0.3f);
			User.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
			TestFalse(TEXT("cancelled, both are seen again"), User.Actor->IsHidden() || Taken.Actor->IsHidden());
			TestFalse(TEXT("and in reach"), UCataclysmSkillEffects::IsUntargetable(User.Actor)
				|| UCataclysmSkillEffects::IsUntargetable(Taken.Actor));
			TestFalse(TEXT("and the enemy can act"), UCataclysmSkillEffects::CannotAct(Taken.Actor));
			TestTrue(TEXT("where they were"), HeldApart(User.Actor, Here) < 60.0f && Taken.From(Here) < 2.6f * LastVoidMetre);
			continue;
		}
		// 23 STEPS OF 0.05 s. The hold strikes every half second for the time that passed since. Its second blow falls at 1.05 seconds in
		// the first case and at 1.00 in the second: a timer set before the test's clock has run at all starts one step late. So what is
		// lost lies between 100% and 105% of a second's, and no time below stands nearer than two steps to a blow or to the end.
		CataclysmTestWorld::RunClock(World, 1.13f);
		TestEqual(TEXT("a second on the enemy has lost what 50% a second takes"), Taken.Lost(), Half * 1.025f, Half * 0.03f);
		TestEqual(TEXT("control: and the boss nothing"), Boss.Lost(), 0.0f, 0.01f);
		if (Each == EHow::LetGo)
		{
			HeldLetGo(Skill);
		}
		else
		{
			CataclysmTestWorld::RunClock(World, 0.68f);
			TestTrue(TEXT("held 1.85 seconds they are still under"), Skill->bUnderTheFloor);
			CataclysmTestWorld::RunClock(World, 0.4f);
		}
		TestFalse(TEXT("then they are up"), Skill->bUnderTheFloor || Skill->IsActive());
		TestTrue(TEXT("12 m on"), HeldApart(User.Actor, There) < 60.0f);
		TestTrue(TEXT("the enemy beside the fighter"), Taken.From(There) < 3.0f * LastVoidMetre);
		TestFalse(TEXT("both seen"), User.Actor->IsHidden() || Taken.Actor->IsHidden());
		TestFalse(TEXT("and in reach"), UCataclysmSkillEffects::IsUntargetable(User.Actor)
			|| UCataclysmSkillEffects::IsUntargetable(Taken.Actor));
		// THE HOLD ALONE TAKES 115% let go after 1.15 seconds, and 200% held to its end.
		TestTrue(TEXT("and the skill's own blow strikes it"), Taken.Lost() > Half * (Each == EHow::LetGo ? 1.2f : 2.1f));
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidHeldUnderIsSeenTest,
	"Cataclysm.VoidHeldEnchantment.DraggedUnderHeldShowsTheHoleAsItsUserGoesDownAndNotAgainWhenTheyComeUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The hole and the arm at the place left are drawn at the press, while the body is in sight; coming up draws the arrival alone. */
bool FCataclysmVoidHeldUnderIsSeenTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	using EMoment = ECataclysmVisualMoment;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FLastVoidFighter User(World, FVector::ZeroVector);
	UCataclysmMovementSkill* const Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Whip_Movement"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u")), 2))
	{
		return false;
	}
	const auto Drawn = [&Answer](EMoment Moment)
	{
		return Answer.Asked.FilterByPredicate([Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	};
	const FVector Went = User.Actor->GetActorLocation();
	TestTrue(TEXT("it is pressed"), User.Use(Skill));
	const auto Holes = Drawn(EMoment::Leave);
	TestTrue(TEXT("set-up: the user is under the floor"), Skill->bUnderTheFloor);
	TestTrue(TEXT("**THE HOLE OPENS AS THE USER GOES DOWN**"), Holes.Num() > 0 && FVector::Dist2D(Holes[0].At, Went) < 60.0);
	TestEqual(TEXT("and nothing arrives yet"), Drawn(EMoment::Arrive).Num(), 0);
	CataclysmTestWorld::RunClock(World, 1.0f);
	HeldLetGo(Skill);
	TestFalse(TEXT("set-up: let go, the user is up"), Skill->bUnderTheFloor);
	TestEqual(TEXT("**NO SECOND HOLE WHERE THE USER WENT DOWN A SECOND AGO**"), Drawn(EMoment::Leave).Num(), Holes.Num());
	TestTrue(TEXT("the arrival is seen"), Drawn(EMoment::Arrive).Num() > 0);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidArmsSeizeNextTest,
	"Cataclysm.VoidHeldEnchantment.TheArmsOfSnatchSeizeTheNextEnemyThatComesWithinThreeMetresInFiveSecondsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "The arms of Snatch stay at the point for 5 seconds and seize the next enemy that comes within 3 meters of it as well, once". One
 * that walks to 2.5 m from the point a second later is dragged to it, takes what the first took, is held and splintered. The next one
 * is left alone. THE CONTROLS: the first ones are not seized again; one that comes after 5.3 seconds is left alone; and so is one that
 * comes without the row.
 */
bool FCataclysmVoidArmsSeizeNextTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWho { InTime, TooLate, WithoutTheRow };
	int32 Place = 0;
	for (const EWho Each : {EWho::InTime, EWho::TooLate, EWho::WithoutTheRow})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector Point = Here + HeldMetres(8.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature First(World, Point + HeldMetres(1.0f, 0.0f));
		FLastVoidCreature Comes(World, Point + HeldMetres(0.0f, 9.0f));
		FLastVoidCreature ComesToo(World, Point - HeldMetres(0.0f, 9.0f));
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EWho::WithoutTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
				TEXT("Positive_The_arms_of_Snatch_stay_at_the_point_for_5_secon")), 2)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
		const float Seized = First.Lost();
		TestTrue(TEXT("set-up: the first is seized"), Seized > 0.0f && UCataclysmSkillEffects::IsPinned(First.Actor));
		CataclysmTestWorld::RunClock(World, Each == EWho::TooLate ? 5.3f : 0.8f);
		if (Each != EWho::TooLate)
		{
			TestEqual(TEXT("control: the first is not seized again"), First.Lost(), Seized, 0.01f);
		}
		HeldWalk(Comes, Point + HeldMetres(0.0f, 2.5f));
		CataclysmTestWorld::RunClock(World, 0.1f);
		const bool bSeizes = Each == EWho::InTime;
		TestEqual(TEXT("whether the one that comes is dragged to the point"), Comes.From(Point) < 1.6f * LastVoidMetre, bSeizes);
		TestEqual(TEXT("what it takes"), Comes.Lost(), bSeizes ? Seized : 0.0f, Seized * 0.02f);
		TestEqual(TEXT("whether it is held"), UCataclysmSkillEffects::IsPinned(Comes.Actor), bSeizes);
		TestEqual(TEXT("and splintered"), Comes.Carries(LastVoidSplinter), bSeizes);
		HeldWalk(ComesToo, Point - HeldMetres(0.0f, 2.5f));
		CataclysmTestWorld::RunClock(World, 0.1f);
		TestEqual(TEXT("and the one after it is left alone"), ComesToo.Lost(), 0.0f, 0.01f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidArmsGrowWithAreaTest,
	"Cataclysm.VoidHeldEnchantment.SnatchsWaitingArmsReachHalfAsFarAgainWithHalfAsMuchAreaOfEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT STAYS AS AN AREA OF THE SKILL GROWS WITH THE CHARACTER'S AREA OF EFFECT, ruled 2026-12-23. The arms Snatch leaves reach 3 m,
 * and 4.5 m at 150%: one that comes to 4.2 m from the point is seized. THE CONTROL: at 100% it is not.
 */
bool FCataclysmVoidArmsGrowWithAreaTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const float Area : {150.0f, 100.0f})
	{
		const FVector Here = Area > 100.0f ? FVector::ZeroVector : HeldElsewhere;
		const FVector Point = Here + HeldMetres(8.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Comes(World, Point + HeldMetres(0.0f, 9.0f));
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowsOn(*User.System,
				{TEXT("Positive_The_arms_of_Snatch_stay_at_the_point_for_5_secon")}, {{FName(TEXT("area_of_effect")), Area}}), 2)
			|| !TestEqual(TEXT("set-up: the area of effect"), Skill->AreaOfEffectMultiplier(), Area / 100.0f, 0.001f))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
		HeldWalk(Comes, Point + HeldMetres(0.0f, 4.2f));
		CataclysmTestWorld::RunClock(World, 0.2f);
		TestEqual(FString::Printf(TEXT("at %.0f%%, whether one 4.2 m from the point is seized"), Area), Comes.Lost() > 0.0f,
				  Area > 100.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidArmsBringToWhomTest,
	"Cataclysm.VoidHeldEnchantment.SnatchsWaitingArmsBringTheNextToWhereTheCastCameFromOrToWhereThePlayerStandsByThen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE TWO ROWS OF SNATCH TOGETHER: its arms wait at the point, and what they seize is brought to the user. Cast by a trap or a gadget,
 * the next enemy is brought to the place the cast came from (ruled 2026-12-23), 40 m from the player here. The player's own cast
 * brings it to where the player stands by then, who has walked 6 m in between.
 */
bool FCataclysmVoidArmsBringToWhomTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	for (const bool bFromAGadget : {true, false})
	{
		const FVector Here = bFromAGadget ? FVector::ZeroVector : HeldElsewhere;
		const FVector CastFrom = bFromAGadget ? Here + HeldMetres(40.0f, 0.0f) : Here;
		const FVector Point = CastFrom + HeldMetres(8.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Comes(World, Point + HeldMetres(0.0f, 9.0f));
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Whip_Special"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the two rows give their lines"), WearVoidRowsOn(*User.System,
				{TEXT("Positive_The_arms_of_Snatch_stay_at_the_point_for_5_secon"),
				 TEXT("Positive_The_arms_of_Snatch_bring_what_they_seize_to_your")}), 3))
		{
			return false;
		}
		Skill->bFreeRepeatHasOrigin = bFromAGadget;
		Skill->FreeRepeatOrigin = CastFrom;
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
		Skill->bFreeRepeatHasOrigin = false;
		const FVector StandsNow = Here - HeldMetres(0.0f, 6.0f);
		User.Actor->SetActorLocation(StandsNow);
		HeldWalk(Comes, Point + HeldMetres(0.0f, 2.5f));
		CataclysmTestWorld::RunClock(World, 0.2f);
		TestTrue(TEXT("set-up: the one that comes is seized"), Comes.Lost() > 0.0f);
		const FVector To = bFromAGadget ? CastFrom : StandsNow;
		TestTrue(FString::Printf(TEXT("**and brought there: it stands %.0f cm from it**"), Comes.From(To)),
				 Comes.From(To) < LastVoidHeapedCm);
	}
	return true;
}
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidMoonRollsOnTest,
	"Cataclysm.VoidHeldEnchantment.FallenMoonRollsOnTenMetresPushingEveryEnemyInItsWayAndStrikingEachOnceUntilAWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "After it lands, the moon rolls on 10 meters, away from you: it pushes every enemy in its way along and strikes each once for 150%
 * weapon damage". It lands 6 m ahead, and one stands 8 m beyond, out of the landing's reach. The moon strikes it for what a hit for
 * 150% takes, once, and pushes it on to the end of its way. THE CONTROLS: one 3.5 m beside the way is left alone; with a wall 3 m
 * beyond the landing nobody behind it is touched; and so it is without the row.
 */
bool FCataclysmVoidMoonRollsOnTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWho { Rolls, MeetsAWall, WithoutTheRow };
	int32 Place = 0;
	for (const EWho Each : {EWho::Rolls, EWho::MeetsAWall, EWho::WithoutTheRow})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector Lands = Here + HeldMetres(6.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature InTheWay(World, Lands + HeldMetres(8.0f, 0.0f));
		FLastVoidCreature Beside(World, Lands + HeldMetres(8.0f, 3.5f));
		FLastVoidCreature Measured(World, Here - HeldMetres(30.0f, 0.0f));
		if (Each == EWho::MeetsAWall)
		{
			LastVoidWall(World, Lands + HeldMetres(3.0f, 0.0f), FVector(20.0f, 400.0f, 10.0f * LastVoidMetre));
		}
		UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Warhammer_Ultimate"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EWho::WithoutTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
				TEXT("Positive_After_it_lands_the_moon_rolls_on_10_meters_awa")), 2)))
		{
			return false;
		}
		UCataclysmSkillEffects::ApplyHit(User.Actor, Measured.Actor, /*DamagePercent=*/150.0f, Skill->SkillTags,
										 FCataclysmHitDelivery::Area());
		const float Rolled = Measured.Lost();
		TestTrue(TEXT("set-up: a hit for 150% takes something"), Rolled > 0.0f);
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Lands));
		CataclysmTestWorld::RunClock(World, 1.6f);
		TestEqual(TEXT("set-up: the landing itself reaches neither"), InTheWay.Lost() + Beside.Lost(), 0.0f, 0.01f);
		CataclysmTestWorld::RunClock(World, 1.3f);
		const bool bRolls = Each == EWho::Rolls;
		TestEqual(TEXT("what the one in the way takes"), InTheWay.Lost(), bRolls ? Rolled : 0.0f, Rolled * 0.02f);
		TestEqual(TEXT("whether it is pushed on"), InTheWay.From(Lands) > 9.8f * LastVoidMetre, bRolls);
		TestEqual(TEXT("control: the one beside the way is not struck"), Beside.Lost(), 0.0f, 0.01f);
		TestEqual(TEXT("control: nor moved"), Beside.From(Lands + HeldMetres(8.0f, 3.5f)), 0.0f, 5.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidMoonRollsAwayFromThePlayerTest,
	"Cataclysm.VoidHeldEnchantment.TheMoonOfAGadgetRollsAwayFromThePlayerAndNotFromTheGadget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "THE MOON ROLLS ON 10 METERS, AWAY FROM YOU", ruled for every kind of cast 2026-12-23. A gadget 12 m east of the player casts it at
 * the point half way between the two. It rolls on east, past the gadget, and strikes one 8 m beyond the point. THE CONTROL: one as
 * far on the other side of the player, where it would roll by going away from the gadget, is not struck.
 */
bool FCataclysmVoidMoonRollsAwayFromThePlayerTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FVector Lands = HeldMetres(6.0f, 0.0f);
	FLastVoidFighter User(World, FVector::ZeroVector);
	FLastVoidCreature Beyond(World, Lands + HeldMetres(8.0f, 0.0f));
	FLastVoidCreature BehindThePlayer(World, Lands - HeldMetres(8.0f, 0.0f));
	UCataclysmProjectileSkill* Skill = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Warhammer_Ultimate"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
			TEXT("Positive_After_it_lands_the_moon_rolls_on_10_meters_awa")), 2))
	{
		return false;
	}
	Skill->bFreeRepeatHasOrigin = true;
	Skill->FreeRepeatOrigin = HeldMetres(12.0f, 0.0f);
	TestTrue(TEXT("it is cast from the gadget's place"), User.UseAimedAt(Skill, Lands));
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestTrue(TEXT("**the one beyond the point is struck**"), Beyond.Lost() > 0.0f);
	TestEqual(TEXT("control: the one behind the player is not"), BehindThePlayer.Lost(), 0.0f, 0.01f);
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFloorGoneWhileInsideTest,
	"Cataclysm.VoidHeldEnchantment.WhenTheFloorIsGoneWhoeverIsInsideAnEnemyHangsOrIsUnderItComesOutWhereTheyStandAndNobodyIsStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A FLOOR TAKEN AWAY UNDER A PLAYER WHO IS INSIDE AN ENEMY, HANGS OVER A POINT OR IS UNDER THE FLOOR (corrected 2026-12-23). The stay
 * ends: the player is seen, can be struck, stands where they stood and is stopped by bodies again, and may act. Nobody is struck,
 * nothing lands and nobody steps on into another enemy, though the rows that step on, hang and stay under are worn. So it is when the
 * whole floor is cleared, after which the player stays where the game puts them, and when the enemy alone is gone without dying.
 * AND THE STAIRS WAIT: standing on them inside an enemy takes nobody down, and coming out does.
 */
bool FCataclysmVoidFloorGoneWhileInsideTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	struct FTry
	{
		const TCHAR* What;
		const TCHAR* Skill;
		const TCHAR* Row;
		bool bTheWholeFloor;
		bool bTheHostAlone;
	};
	const TCHAR* const StepsOn = TEXT("Positive_If_the_enemy_you_cut_your_way_out_of_dies_you_s");
	for (const FTry& Each : {
			 FTry{TEXT("inside"), TEXT("Void_Dagger_Ultimate"), StepsOn, false, false},
			 FTry{TEXT("inside, the whole floor"), TEXT("Void_Dagger_Ultimate"), StepsOn, true, false},
			 FTry{TEXT("inside, the enemy alone"), TEXT("Void_Dagger_Ultimate"), StepsOn, false, true},
			 FTry{TEXT("hanging"), TEXT("Void_Warhammer_Movement"),
				  TEXT("Positive_Hold_Gravity_Drop_to_hang_above_the_point_for_up"), false, false},
			 FTry{TEXT("under"), TEXT("Void_Whip_Movement"), TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u"),
				  false, false}})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
		const FVector HostAt = HeldMetres(2.5f, 0.0f);
		FStandPlayer Who(World);
		FLastVoidCreature Host(World, HostAt);
		FLastVoidCreature Beside(World, HostAt + HeldMetres(0.0f, 3.0f));
		if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
		{
			return false;
		}
		UCataclysmMovementSkill* Skill = Who.GrantRow<UCataclysmMovementSkill>(Each.Skill);
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestTrue(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System, Each.Row) > 0))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Who.Player->GetRootComponent());
		const ECollisionResponse MetPawnsWith = Body ? Body->GetCollisionResponseToChannel(ECC_Pawn) : ECR_Ignore;
		TestTrue(FString::Printf(TEXT("%s: it is pressed"), Each.What), Who.UseAt(Skill, HostAt));
		CataclysmTestWorld::RunClock(World, 0.3f);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s: and the stay runs"), Each.What),
					  UCataclysmMovementSkill::IsSinking(Who.Player)))
		{
			return false;
		}
		const FVector Stood = Who.Player->GetActorLocation();
		// ONE HELD UNDER THE FLOOR HAS LOST SOMETHING BY NOW.
		const float HostsLoss = Host.Lost();
		const float BesidesLoss = Beside.Lost();
		ACataclysmDungeonStairs* Stairs = World->SpawnActor<ACataclysmDungeonStairs>();
		if (!TestNotNull(TEXT("set-up: stairs"), Stairs))
		{
			return false;
		}
		Stairs->PlaceAt(Stood);
		TestTrue(TEXT("set-up: under the player"), Stairs->IsWithinReach(Stood));
		TestFalse(FString::Printf(TEXT("**%s: the stairs do not take the player**"), Each.What), Stairs->LookForThePlayer());

		if (Each.bTheWholeFloor)
		{
			UCataclysmFloorContents::ClearTheFloor(*World);
		}
		else if (Each.bTheHostAlone)
		{
			Stairs->StopWatching();
			Host.Actor->Destroy();
			CataclysmTestWorld::RunClock(World, 0.1f);
		}
		else
		{
			TestEqual(FString::Printf(TEXT("%s: one stay ends"), Each.What), UCataclysmMovementSkill::EndEveryStay(*World), 1);
		}
		TestFalse(FString::Printf(TEXT("**%s: the use is over**"), Each.What),
				  Skill->IsActive() || UCataclysmMovementSkill::IsSinking(Who.Player));
		TestFalse(FString::Printf(TEXT("**%s: the player is seen**"), Each.What), Who.Player->IsHidden());
		TestFalse(FString::Printf(TEXT("**%s: and can be struck**"), Each.What), UCataclysmSkillEffects::IsUntargetable(Who.Player));
		TestTrue(FString::Printf(TEXT("**%s: where they stood**"), Each.What), HeldApart(Who.Player, Stood) < 2.0f);
		TestTrue(FString::Printf(TEXT("%s: stopped by bodies again"), Each.What),
				 Body && Body->GetCollisionResponseToChannel(ECC_Pawn) == MetPawnsWith);
		if (!Each.bTheWholeFloor)
		{
			TestEqual(FString::Printf(TEXT("**%s: nobody is struck**"), Each.What),
					  Beside.Lost() - BesidesLoss + (Each.bTheHostAlone ? 0.0f : Host.Lost() - HostsLoss), 0.0f, 0.01f);
			TestFalse(FString::Printf(TEXT("%s: and everybody is seen"), Each.What), Beside.Actor->IsHidden());
		}

		TestTrue(FString::Printf(TEXT("%s: and now the stairs take them"), Each.What), Stairs->LookForThePlayer());

		// WHERE THE GAME PUTS THEM NEXT THEY STAY, and nothing of the stay comes after.
		const FVector Put = HeldMetres(-30.0f, 20.0f) + FVector(0.0f, 0.0f, Stood.Z);
		Who.Player->SetActorLocation(Put);
		FLastVoidCreature Fresh(World, HeldMetres(-30.0f, 18.0f));
		CataclysmTestWorld::RunClock(World, 3.0f);
		TestTrue(FString::Printf(TEXT("%s: three seconds on they stand where they were put"), Each.What),
				 HeldApart(Who.Player, Put) < 2.0f);
		TestEqual(FString::Printf(TEXT("%s: and one beside them there is not struck"), Each.What), Fresh.Lost(), 0.0f, 0.01f);
	}
	return true;
}

// ---------------------------------------------------------------------------

namespace CataclysmVoidHeldEnchantmentTest
{
	const TCHAR* const FaultWhereYouStand = TEXT("Positive_Fault_s_second_blow_lands_where_you_stand_by_the");
	const TCHAR* const FaultDrags = TEXT("Positive_Just_before_Fault_s_second_blow_every_enemy_wit");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFaultFollowsTest,
	"Cataclysm.VoidHeldEnchantment.FaultsSecondBlowLandsWhereThePlayerOrTheDeviceStandsByThen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Fault's second blow lands where you stand by then, not where the first one landed". The user strikes, walks 30 m west within the
 * second, and the same blow lands round them there. From a gadget it lands where the gadget stands by then, and nothing lands beside
 * the player; from one that is gone, where it stood. THE CONTROL: without the row the first place is struck twice.
 */
bool FCataclysmVoidFaultFollowsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWho { Player, Gadget, GadgetGone, WithoutTheRow };
	int32 Place = 0;
	for (const EWho Each : {EWho::Player, EWho::Gadget, EWho::GadgetGone, EWho::WithoutTheRow})
	{
		const bool bFromAGadget = Each == EWho::Gadget || Each == EWho::GadgetGone;
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector From = bFromAGadget ? Here + HeldMetres(15.0f, 0.0f) : Here;
		const FVector UserGoesTo = Here - HeldMetres(30.0f, 0.0f);
		const FVector GadgetGoesTo = From + HeldMetres(15.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidFighter Gadget(World, bFromAGadget ? From : Here + HeldMetres(0.0f, -30.0f));
		FLastVoidCreature AtTheFirst(World, From + HeldMetres(3.0f, 0.0f));
		FLastVoidCreature AtTheUser(World, UserGoesTo + HeldMetres(3.0f, 0.0f));
		FLastVoidCreature AtTheGadget(World, GadgetGoesTo + HeldMetres(3.0f, 0.0f));
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Heavy"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EWho::WithoutTheRow
				&& !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, FaultWhereYouStand), 1)))
		{
			return false;
		}
		if (bFromAGadget)
		{
			Skill->bFreeRepeatHasOrigin = true;
			Skill->FreeRepeatOrigin = From;
			Skill->FreeRepeatCastBy = Gadget.Actor;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, From + HeldMetres(3.0f, 0.0f)));
		const float First = AtTheFirst.Lost();
		TestTrue(TEXT("set-up: the first blow strikes"), First > 0.0f);
		CataclysmTestWorld::RunClock(World, 0.5f);
		User.Actor->SetActorLocation(UserGoesTo);
		if (Each == EWho::GadgetGone)
		{
			Gadget.Actor->Destroy();
		}
		else if (bFromAGadget)
		{
			Gadget.Actor->SetActorLocation(GadgetGoesTo);
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		const bool bTheFirstPlace = Each == EWho::GadgetGone || Each == EWho::WithoutTheRow;
		TestEqual(TEXT("**what the first place takes in all**"), AtTheFirst.Lost(), bTheFirstPlace ? First * 2.0f : First, 0.05f);
		TestEqual(TEXT("**and the one beside the player**"), AtTheUser.Lost(), Each == EWho::Player ? First : 0.0f, 0.05f);
		TestEqual(TEXT("**and the one beside the gadget**"), AtTheGadget.Lost(), Each == EWho::Gadget ? First : 0.0f, 0.05f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFaultDragsTest,
	"Cataclysm.VoidHeldEnchantment.JustBeforeFaultsSecondBlowThoseWithinSixMetresAreDraggedThreeTowardItsPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Just before Fault's second blow, every enemy within 6 meters of its place is dragged 3 meters toward it". One 5.5 m away is out of
 * the first blow's reach, stands at 2.5 m a second later, and the second blow strikes it. One 7 m away stays, and with twice the area
 * of effect is dragged too. A second Fault inside five seconds drags the first one half as far. BOTH ROWS WORN: those near where the
 * player stands by then are dragged there and struck, and one near the first place is not. THE CONTROL: without the row nobody moves.
 */
bool FCataclysmVoidFaultDragsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWho { Drags, TwiceTheArea, WithTheOtherRow, WithoutTheRow };
	int32 Place = 0;
	for (const EWho Each : {EWho::Drags, EWho::TwiceTheArea, EWho::WithTheOtherRow, EWho::WithoutTheRow})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector Goes = Here - HeldMetres(30.0f, 0.0f);
		const bool bBoth = Each == EWho::WithTheOtherRow;
		const FVector Lands = bBoth ? Goes : Here;
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Near(World, Lands + HeldMetres(0.0f, 5.5f));
		FLastVoidCreature Far(World, Lands - HeldMetres(0.0f, 7.0f));
		FLastVoidCreature AtTheOtherPlace(World, (bBoth ? Here : Goes) + HeldMetres(0.0f, 5.5f));
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Heavy"));
		TArray<const TCHAR*> Rows;
		if (Each != EWho::WithoutTheRow)
		{
			Rows.Add(FaultDrags);
		}
		if (bBoth)
		{
			Rows.Add(FaultWhereYouStand);
		}
		const bool bTwice = Each == EWho::TwiceTheArea;
		TMap<FName, float> Area;
		if (bTwice)
		{
			Area.Add(FName(UCataclysmItemModifiers::AreaOfEffectStat), 200.0f);
		}
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the rows give their lines"), WearVoidRowsOn(*User.System, Rows, Area),
						  Each == EWho::WithoutTheRow ? 0 : bBoth ? 3 : 2))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Here + HeldMetres(3.0f, 0.0f)));
		const float FromTheFirst = Near.Lost();
		TestEqual(TEXT("set-up: whether the first blow reaches the near one"), FromTheFirst > 0.0f, bTwice);
		User.Actor->SetActorLocation(Goes);
		CataclysmTestWorld::RunClock(World, 0.9f);
		TestEqual(TEXT("before the second blow it stands where it stood"), Near.From(Lands), 5.5f * LastVoidMetre, 1.0f);
		CataclysmTestWorld::RunClock(World, 0.2f);
		const bool bDrags = Each != EWho::WithoutTheRow;
		TestEqual(TEXT("**how far it stands from the place after it**"), Near.From(Lands),
				  (bDrags ? 2.5f : 5.5f) * LastVoidMetre, 5.0f);
		TestEqual(TEXT("**whether the second blow strikes it**"), Near.Lost() > FromTheFirst, bDrags);
		TestEqual(TEXT("**and the one 7 m away**"), Far.From(Lands), (bTwice ? 4.0f : 7.0f) * LastVoidMetre, 5.0f);
		TestEqual(TEXT("the one at the other place stays"), AtTheOtherPlace.From(bBoth ? Here : Goes), 5.5f * LastVoidMetre, 1.0f);
		TestEqual(TEXT("and is not struck"), AtTheOtherPlace.Lost(), 0.0f, 0.01f);
		if (Each != EWho::Drags)
		{
			continue;
		}
		HeldWalk(Near, Here + HeldMetres(0.0f, 5.5f));
		User.Actor->SetActorLocation(Here);
		TestTrue(TEXT("it is used again"), User.UseAimedAt(Skill, Here + HeldMetres(3.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 1.1f);
		TestEqual(TEXT("**a second drag inside five seconds goes half as far**"), Near.From(Here), 4.0f * LastVoidMetre, 5.0f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFaultFloorLeftTest,
	"Cataclysm.VoidHeldEnchantment.FaultsSecondBlowDoesNotLandOnTheNextFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE FLOOR LEFT IN THE SECOND BETWEEN FAULT'S TWO BLOWS. Nothing lands and nobody is dragged on the next floor, neither beside the
 * player with both rows worn nor, without them, at the first blow's place. THE CONTROL: with the floor kept both strike.
 */
bool FCataclysmVoidFaultFloorLeftTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	for (const bool bWorn : {true, false})
	{
		for (const bool bLeft : {true, false})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!TestNotNull(TEXT("a world"), World))
			{
				return false;
			}
			ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
			FLastVoidFighter User(World, FVector::ZeroVector);
			UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Warhammer_Heavy"));
			if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
				|| (bWorn && !TestEqual(TEXT("set-up: the rows give their lines"),
										WearVoidRowsOn(*User.System, {FaultWhereYouStand, FaultDrags}), 3)))
			{
				return false;
			}
			TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, HeldMetres(3.0f, 0.0f)));
			CataclysmTestWorld::RunClock(World, 0.5f);
			if (bLeft)
			{
				UCataclysmFloorContents::ClearTheFloor(*World);
			}
			const FVector Now = bWorn ? HeldMetres(-30.0f, 0.0f) : FVector::ZeroVector;
			User.Actor->SetActorLocation(Now);
			const FVector Stands = Now + HeldMetres(0.0f, 3.5f);
			FLastVoidCreature Next(World, Stands);
			CataclysmTestWorld::RunClock(World, 1.0f);
			TestEqual(TEXT("**whether the second blow strikes**"), Next.Lost() > 0.0f, !bLeft);
			TestEqual(TEXT("**and whether it is dragged**"), Next.From(Stands) > 100.0f, bWorn && !bLeft);
		}
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidFollowsAHeldUseTest,
	"Cataclysm.VoidHeldEnchantment.WhatFollowsAHeldSkillStartsWhenItIsLetGoAndIsDroppedWhenItIsBrokenOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * WHAT FOLLOWS A USE, A REPEAT OR A TRIGGERED SKILL, WAITS WHILE THE PLAYER HOLDS THE SKILL BACK (ruled 2026-12-23), for every kind of
 * hold: shards that gather, a stay under the floor, a hang over a point, Barrow Leap under the ground, a stay inside an enemy, and a
 * swing drawn back. Let go, it starts. Broken off instead, it is dropped. THE CONTROL: nobody holding, it starts at once.
 */
bool FCataclysmVoidFollowsAHeldUseTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	struct FHeld
	{
		const TCHAR* Skill;
		ECataclysmSkillShape Shape;
		const TCHAR* Row;
	};
	for (const FHeld& Each : {
			 FHeld{TEXT("Void_Staff_Special"), ECataclysmSkillShape::Projectile, TEXT("Positive_Hold_Shard_Rain_and_its_shards_gather_around_you")},
			 FHeld{TEXT("Void_Whip_Movement"), ECataclysmSkillShape::Movement, TEXT("Positive_Hold_Dragged_Under_to_stay_under_the_floor_for_u")},
			 FHeld{TEXT("Void_Warhammer_Movement"), ECataclysmSkillShape::Movement, TEXT("Positive_Hold_Gravity_Drop_to_hang_above_the_point_for_up")},
			 FHeld{TEXT("Death_Greatsword_Movement"), ECataclysmSkillShape::Movement, TEXT("Positive_Hold_Barrow_Leap_to_sink_into_the_barrow_where_y")},
			 FHeld{TEXT("Void_Dagger_Ultimate"), ECataclysmSkillShape::Movement, nullptr},
			 FHeld{TEXT("Demonic_Greatsword_Heavy"), ECataclysmSkillShape::Strike, nullptr}})
	{
		for (const bool bBrokenOff : {false, true})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			if (!TestNotNull(TEXT("a world"), World))
			{
				return false;
			}
			ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
			FStandPlayer Who(World);
			FLastVoidCreature Host(World, HeldMetres(4.0f, 0.0f));
			if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
			{
				return false;
			}
			UCataclysmSkillTemplate* Skill = nullptr;
			switch (Each.Shape)
			{
			case ECataclysmSkillShape::Projectile:
				Skill = Who.GrantRow<UCataclysmProjectileSkill>(Each.Skill);
				break;
			case ECataclysmSkillShape::Strike:
				Skill = Who.GrantRow<UCataclysmStrikeSkill>(Each.Skill);
				break;
			default:
				Skill = Who.GrantRow<UCataclysmMovementSkill>(Each.Skill);
				break;
			}
			if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
				|| (Each.Row && !TestTrue(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System, Each.Row) > 0)))
			{
				return false;
			}
			Who.Fill(/*Attack=*/100.0f);

			FString Told;
			const auto Follow = [&Who, &Told]
			{
				UCataclysmAbilitySystemComponent::FFollowsTheUse Next;
				Next.Skill.Name = TEXT("Follower");
				Next.Skill.Shape = ECataclysmSkillShape::Strike;
				Next.Skill.Slot = ECataclysmAbilitySlot::Heavy;
				Next.Skill.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
				Next.Skill.Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Void, Type.Melee"));
				Next.Aim = HeldMetres(4.0f, 0.0f);
				Next.Then = [&Told](bool bStarted) { Told += bStarted ? TEXT("started ") : TEXT("dropped "); };
				return Who.System->CastAfterTheUse(MoveTemp(Next));
			};
			Follow();
			TestEqual(FString::Printf(TEXT("control: %s: with nothing held it starts at once"), Each.Skill), Told,
					  FString(TEXT("started ")));
			CataclysmTestWorld::RunClock(World, 1.0f);
			Told.Reset();

			TestTrue(FString::Printf(TEXT("%s: it is pressed"), Each.Skill), Who.UseAt(Skill, HeldMetres(4.0f, 0.0f)));
			if (FString(Each.Skill) == TEXT("Void_Warhammer_Movement"))
			{
				// A PLAYER'S LEAP TAKES 0.3 SECONDS AND LANDS; ONE THAT IS HELD IS SEEN TO GO THERE AND DOES NOT LAND.
				TestTrue(TEXT("the body is seen on its way to the point"), Who.Player->IsTheBodyFlying());
				TestFalse(TEXT("and it is no leap that lands by itself"), UCataclysmMovementSkill::IsInTheAir(Who.Player));
			}
			CataclysmTestWorld::RunClock(World, 0.6f);
			TestTrue(FString::Printf(TEXT("%s: and held back"), Each.Skill), Skill->IsActive() && Skill->HoldsItsBlowBack());
			TestTrue(FString::Printf(TEXT("%s: what follows is taken"), Each.Skill), Follow());
			CataclysmTestWorld::RunClock(World, 0.3f);
			TestEqual(FString::Printf(TEXT("**%s: and waits**"), Each.Skill), Told, FString());
			if (bBrokenOff)
			{
				Who.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
			}
			else
			{
				HeldLetGo(Skill);
			}
			CataclysmTestWorld::RunClock(World, 1.0f);
			TestEqual(FString::Printf(TEXT("**%s: and then**"), Each.Skill), Told,
					  FString(bBrokenOff ? TEXT("dropped ") : TEXT("started ")));
			TestFalse(FString::Printf(TEXT("%s: nothing is held back any more"), Each.Skill), Skill->HoldsItsBlowBack());
		}
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidLeapHangsTest,
	"Cataclysm.VoidHeldEnchantment.GravityDropHeldHangsOverThePointUpToASecondAndAHalfDrawingEveryEnemyWithinEightMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Hold Gravity Drop to hang above the point for up to 1.5 seconds: every enemy within 8 meters of it is drawn toward it at 3 meters a
 * second until you let go and fall". Held: the fighter is over the point 9 m on and nobody is struck. In a second one 7 m from the
 * point is drawn 3 m nearer. LET GO, the fall strikes and knocks it down, for it is within 5 m now. HELD TO THE END the fall comes
 * after 1.5 seconds. THE CONTROLS: one 9.5 m from the point is not drawn, and without the row the leap lands at the press and does
 * not reach the one 7 m away.
 */
bool FCataclysmVoidLeapHangsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	enum class EHow { LetGo, ToTheEnd, WithoutTheRow };
	int32 Place = 0;
	for (const EHow Each : {EHow::LetGo, EHow::ToTheEnd, EHow::WithoutTheRow})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		const FVector Point = Here + HeldMetres(9.0f, 0.0f);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Drawn(World, Point + HeldMetres(0.0f, 7.0f));
		FLastVoidCreature TooFar(World, Point - HeldMetres(0.0f, 9.5f));
		UCataclysmMovementSkill* Skill = User.GrantRow<UCataclysmMovementSkill>(TEXT("Void_Warhammer_Movement"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| (Each != EHow::WithoutTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User,
				TEXT("Positive_Hold_Gravity_Drop_to_hang_above_the_point_for_up")), 3)))
		{
			return false;
		}
		TestTrue(TEXT("it is pressed"), User.Use(Skill));
		if (Each == EHow::WithoutTheRow)
		{
			CataclysmTestWorld::RunClock(World, 1.0f);
			TestFalse(TEXT("control: without the row the leap is over"), Skill->bHanging || Skill->IsActive());
			TestEqual(TEXT("control: and the one 7 m from it is not struck"), Drawn.Lost(), 0.0f, 0.01f);
			TestEqual(TEXT("control: nor drawn"), Drawn.From(Point), 7.0f * LastVoidMetre, 5.0f);
			continue;
		}
		TestTrue(TEXT("the fighter hangs"), Skill->bHanging);
		TestTrue(TEXT("over the point"), HeldApart(User.Actor, Point) < 60.0f);
		TestFalse(TEXT("and can be struck"), UCataclysmSkillEffects::IsUntargetable(User.Actor));
		ACataclysmGroundZone* Draws = LastVoidOnlyZoneOf(World, User.Actor);
		if (!TestNotNull(TEXT("what draws lies below"), Draws))
		{
			return false;
		}
		Draws->PullStep(1.0f);
		TestEqual(TEXT("in a second it draws the one 7 m away 3 m nearer"), Drawn.From(Point), 4.0f * LastVoidMetre, 40.0f);
		TestEqual(TEXT("control: and not the one 9.5 m away"), TooFar.From(Point), 9.5f * LastVoidMetre, 5.0f);
		TestEqual(TEXT("and strikes nobody"), Drawn.Lost(), 0.0f, 0.01f);
		if (Each == EHow::LetGo)
		{
			HeldLetGo(Skill);
		}
		else
		{
			CataclysmTestWorld::RunClock(World, 1.4f);
			TestTrue(TEXT("1.4 seconds on it still hangs"), Skill->bHanging);
			CataclysmTestWorld::RunClock(World, 0.2f);
		}
		TestFalse(TEXT("then it has fallen"), Skill->bHanging || Skill->IsActive());
		TestTrue(TEXT("and struck and knocked down the one it drew"),
				 Drawn.Lost() > 0.0f && UCataclysmSkillEffects::IsKnockedDown(Drawn.Actor));
		TestNull(TEXT("and nothing draws any more"), LastVoidOnlyZoneOf(World, User.Actor));
		TestTrue(TEXT("and the cooldown runs"), User.WaitsFor(ECataclysmAbilitySlot::Movement));
	}
	return true;
}

// ---------------------------------------------------------------------------
// What reading the fourth batch corrected, 2026-12-23
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidPiercingCrushInTheWellTest,
	"Cataclysm.VoidHeldEnchantment.ACrushThatPiercesStrikesEveryEnemyInTheWellItLandsInToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "A Crush that lands in your Gravity Well strikes every enemy in the well", worn with "Spells pierce through all enemies in their
 * path", which makes Crush and the well lines. The well is a line east, and Crush is aimed at its middle from beside it, a line that
 * crosses the well. One at the well's far end, off Crush's own line, is struck. THE CONTROL: with the pierce alone it is not.
 */
bool FCataclysmVoidPiercingCrushInTheWellTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const TCHAR* const Pierces = TEXT("Positive_Spells_pierce_through_all_enemies_in_their_path");
	const TCHAR* const InTheWell = TEXT("Positive_A_Crush_that_lands_in_your_Gravity_Well_strikes");
	for (const bool bWithTheRow : {true, false})
	{
		const FVector Here = bWithTheRow ? FVector::ZeroVector : HeldElsewhere;
		FLastVoidFighter User(World, Here);
		UCataclysmProjectileSkill* Well = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Support"));
		UCataclysmProjectileSkill* Crush = User.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Staff_Heavy"));
		if (!TestTrue(TEXT("set-up: both skills are granted"), Well && Crush))
		{
			return false;
		}
		TArray<const TCHAR*> Rows = {Pierces};
		if (bWithTheRow)
		{
			Rows.Add(InTheWell);
		}
		TestTrue(TEXT("set-up: the rows give their lines"), WearVoidRowsOn(*User.System, Rows) >= Rows.Num());
		TestTrue(TEXT("set-up: the well is opened"), User.UseAimedAt(Well, Here + HeldMetres(13.0f, 0.0f)));
		ACataclysmGroundZone* Zone = LastVoidOnlyZoneOf(World, User.Actor);
		if (!TestNotNull(TEXT("set-up: and stands"), Zone))
		{
			return false;
		}
		// A PLAYER'S GROUND SAYS WHICH SKILL LEFT IT; this fighter has no player state, so it is written here.
		Zone->SkillRowItWasLeftWith = FName(TEXT("Void_Staff_Support"));
		// THE FARTHEST PLACE EAST THAT THE WELL COVERS, less half a metre, whatever its shape is.
		float East = 0.0f;
		for (float Metres = 0.0f; Metres < 30.0f; Metres += 0.25f)
		{
			East = Zone->Covers(Here + HeldMetres(Metres, 0.0f)) ? Metres : East;
		}
		TestTrue(TEXT("set-up: the well reaches past Crush"), East > 9.0f);
		// THE FIGHTER STANDS BESIDE THE WELL, so that Crush's line crosses it.
		User.Actor->SetActorLocation(Here + HeldMetres(6.0f, -6.0f));
		FLastVoidCreature AtTheEnd(World, Here + HeldMetres(East - 0.5f, 0.0f));
		TestTrue(TEXT("Crush is used"), User.UseAimedAt(Crush, Here + HeldMetres(6.0f, 0.0f)));
		TestEqual(TEXT("whether the one at the well's end is struck"), AtTheEnd.Lost() > 0.0f, bWithTheRow);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidCutHasWhatTheSwingHadTest,
	"Cataclysm.VoidHeldEnchantment.ErasuresCutTakesHalfOfASwingThatSpentAChargeStandsAllRoundWithAFullCircleAndEndsWithTheFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * ERASURE'S STANDING CUT IS THE SWING'S. The swing spends a charge of 50% more damage: whoever comes into the cut loses half of what
 * the swing took, charge and all. With a full circle worn as well, one that comes in behind the fighter is cut. AND IT ENDS WITH THE
 * FLOOR: once everything that is going has been ended, nobody is cut. THE CONTROL: with the cut's row alone nobody behind is cut.
 */
bool FCataclysmVoidCutHasWhatTheSwingHadTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	enum class EWho { Charged, AllRound, FloorLeft };
	int32 Place = 0;
	for (const EWho Each : {EWho::Charged, EWho::AllRound, EWho::FloorLeft})
	{
		const FVector Here = HeldElsewhere * static_cast<float>(Place++);
		FLastVoidFighter User(World, Here);
		FLastVoidCreature Struck(World, Here + HeldMetres(2.5f, 0.0f));
		FLastVoidCreature ComesAhead(World, Here + HeldMetres(9.0f, 0.0f));
		FLastVoidCreature ComesBehind(World, Here - HeldMetres(9.0f, 0.0f));
		UCataclysmStrikeSkill* Skill = User.GrantRow<UCataclysmStrikeSkill>(TEXT("Void_Greatsword_Heavy"));
		TMap<FName, float> Also;
		if (Each == EWho::AllRound)
		{
			Also.Add(FName(UCataclysmStrikeSkill::MeleeArcFullCircleStat), 1.0f);
		}
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowsOn(*User.System,
				{TEXT("Positive_Erasure_s_cut_stays_in_the_air_for_2_seconds_whe")}, Also), 2))
		{
			return false;
		}
		if (Each == EWho::Charged)
		{
			User.System->GrantNextUseCharge(FName(TEXT("TestCharge")), /*bAttack=*/false, /*Percent=*/50.0f, /*Cap=*/1);
		}
		TestTrue(TEXT("it swings"), Each == EWho::Charged ? User.Use(Skill) : User.UseAimedAt(Skill, Here + HeldMetres(3.0f, 0.0f)));
		if (Each == EWho::Charged)
		{
			TestEqual(TEXT("set-up: the charge is spent"), Skill->LastNextUseIncreasePercent, 50.0f, 0.01f);
		}
		const float Whole = Struck.Lost();
		TestTrue(TEXT("set-up: the one ahead is struck"), Whole > 0.0f);
		CataclysmTestWorld::RunClock(World, 0.2f);
		if (Each == EWho::FloorLeft)
		{
			TestTrue(TEXT("something is going"), FCataclysmUntilOver::EndAll(*World) > 0);
		}
		HeldWalk(ComesAhead, Here + HeldMetres(2.5f, 1.2f));
		HeldWalk(ComesBehind, Here - HeldMetres(2.5f, 0.0f));
		CataclysmTestWorld::RunClock(World, 0.2f);
		TestEqual(TEXT("what the one that comes in ahead takes"), ComesAhead.Lost(), Each == EWho::FloorLeft ? 0.0f : Whole * 0.5f,
				  Whole * 0.01f);
		TestEqual(TEXT("what the one that comes in behind takes"), ComesBehind.Lost(), Each == EWho::AllRound ? Whole * 0.5f : 0.0f,
				  Whole * 0.01f);
	}
	return true;
}

// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVoidAxisGroundGoneTest,
	"Cataclysm.VoidHeldEnchantment.OnceItsGroundIsGoneASecondPressOfAxisDragsNobody",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * "Use Axis again WHILE THE SPEAR STANDS to pull it back". Its ground is taken away, as a newer area of its user's takes it. The second
 * press drags nobody, strikes nobody and costs nothing. THE CONTROL: with the ground there it does.
 */
bool FCataclysmVoidAxisGroundGoneTest::RunTest(const FString&)
{
	using namespace CataclysmVoidHeldEnchantmentTest;
	for (const bool bGroundGone : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

		const FVector Spear = HeldMetres(10.0f, 0.0f);
		FStandPlayer Who(World);
		FLastVoidCreature Near(World, Spear + HeldMetres(0.0f, 5.0f));
		if (!TestTrue(TEXT("set-up: a player whose skills find its cursor"), Who.IsReady()))
		{
			return false;
		}
		UCataclysmProjectileSkill* Skill = Who.GrantRow<UCataclysmProjectileSkill>(TEXT("Void_Spear_Ultimate"));
		if (!TestNotNull(TEXT("set-up: the skill is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System,
				TEXT("Positive_Use_Axis_again_while_the_spear_stands_to_pull_it")), 2))
		{
			return false;
		}
		Who.Fill(/*Attack=*/100.0f);
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, Spear));
		ACataclysmGroundZone* Ground = LastVoidOnlyZoneOf(World, Who.Player);
		if (!TestNotNull(TEXT("set-up: its ground stands"), Ground))
		{
			return false;
		}
		if (bGroundGone)
		{
			Ground->Destroy();
		}
		const float Thrown = Near.Lost();
		const FVector Stood = Near.Actor->GetActorLocation();
		const float Mana = Who.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute());
		Who.PressAgain(Skill);
		TestEqual(TEXT("whether the press strikes"), Near.Lost() > Thrown + 0.01f, !bGroundGone);
		TestEqual(TEXT("whether it drags"), Near.From(Stood) > LastVoidMetre, !bGroundGone);
		TestEqual(TEXT("it costs nothing"), Who.System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetManaAttribute()), Mana, 0.01f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
