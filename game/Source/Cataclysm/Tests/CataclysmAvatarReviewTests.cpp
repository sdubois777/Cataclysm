// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarTestPlayer.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmRetaliation.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmWraithCharacter.h"
#include "Components/BoxComponent.h"

/**
 * What the readers of the Avatar of Madness' steps 2 to 4 found wrong against the page (2026-12-22), each with the case in which it
 * showed. The nodes by their numbers there.
 */
namespace CataclysmAvatarReviewTest
{
	using namespace CataclysmAvatarTest;

	const TCHAR* const FirstNode = TEXT("AvatarofMadness_basic_spine_000");
	const TCHAR* const BrokenMindNode = TEXT("AvatarofMadness_keystone_spine_001");
	const TCHAR* const DeliriumNode = TEXT("AvatarofMadness_keystone_spine_003");
	const TCHAR* const EveryHandNode = TEXT("AvatarofMadness_keystone_a_kA");
	const TCHAR* const VoicesNode = TEXT("AvatarofMadness_keystone_c_kB");
	const TCHAR* const ReciprocityNode = TEXT("Masochist_keystone_spine_003");
	const TCHAR* const Choice25 = TEXT("AvatarofMadness_capstone_25");
	const TCHAR* const Choice50 = TEXT("AvatarofMadness_capstone_50");
	const TCHAR* const Choice100 = TEXT("AvatarofMadness_capstone_100");
	const TCHAR* const Choice200 = TEXT("AvatarofMadness_capstone_200");

	bool Crazed(const AActor* Enemy) { return UCataclysmTeams::IsMaddened(Enemy); }
	bool Fears(const AActor* Enemy) { return UCataclysmFear::IsFeared(Enemy); }
	void NextFrame(const FAvatarScene& Scene) { CataclysmTestWorld::RunClock(Scene.World, 0.1f); }

	/** One tick of the player's damage over time, which is no hit. */
	void Tick(const FSingularityPlayer& Player, AActor* Enemy)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.bIsDamageOverTime = true;
		UCataclysmSkillEffects::ApplyDirectDamage(Player.Character, Enemy, 50.0f, Delivery);
	}

	/** The player pays this enemy back half of a blow of 200 it took from it. */
	void PayBack(const FSingularityPlayer& Player, AActor* Enemy)
	{
		UCataclysmRetaliation::Pay(Player.System, Player.Character, Enemy, /*DamageTaken=*/200.0f, /*Percent=*/50.0f);
	}

	/** A wall across the X axis, 6 metres wide, `X` metres from the middle of the world. */
	AActor* WallAcrossX(UWorld* World, float X)
	{
		const FVector Where(X * 100.0f, 0.0f, 0.0f);
		AActor* const Wall = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		UBoxComponent* const Body = NewObject<UBoxComponent>(Wall);
		Body->InitBoxExtent(FVector(20.0f, 300.0f, 300.0f));
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionObjectType(ECC_WorldStatic);
		Body->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Body);
		Body->RegisterComponent();
		Wall->SetActorLocation(Where);
		return Wall;
	}

	/** A creature of its own class with neither a brain nor a defence, that deals 100 a blow. */
	template <typename T>
	T* OfItsKindAt(UWorld* World, float X, float Y)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		T* const Made = World->SpawnActor<T>(FVector(X * 100.0f, Y * 100.0f, 0.0f), FRotator::ZeroRotator, Spawn);
		check(Made);
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(100.0f);
		UAbilitySystemComponent* const Its = Made->GetAbilitySystemComponent();
		Its->SetNumericAttributeBase(NodeCombat::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(NodeCombat::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(NodeCombat::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(NodeCombat::GetCrowdControlResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Made->DetachFromControllerPendingDestroy();
		return Made;
	}
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarWhatIsAHitTest,
	"Cataclysm.AvatarTree.NoTickAndNoBlowReturnedCountsAsAHitForOneOfThemPointTheFingerOrFirstGlance")
{
	using namespace CataclysmAvatarReviewTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;

	// ONE OF THEM (27).
	{
		ACataclysmEnemyCharacter* Sane = StrikerAt(Scene.World, 4.0f, 0.0f);
		ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, -5.0f, 0.0f);
		LooksAt(Player, Sane);
		Player.Take({{Choice200, 1, 3}});
		Madden(Player, Mad);
		Player.Hit(Sane, SingularityMelee);
		TestTrue(TEXT("set-up: one you hit attacks you"), ChoiceOf(Sane) == Player.Character);
		Scene.Wait(3.5f);
		TestTrue(TEXT("set-up: a tick takes health"), TakenFrom(Sane, [&] { Tick(Player, Sane); }) > 0.0f);
		Scene.Wait(0.6f);
		TestTrue(TEXT("**4 seconds after the hit it does not, though a tick came since**"), ChoiceOf(Sane) != Player.Character);
		TestTrue(TEXT("set-up: what you pay back takes health"), TakenFrom(Sane, [&] { PayBack(Player, Sane); }) > 0.0f);
		TestTrue(TEXT("**nor after a blow you returned**"), ChoiceOf(Sane) != Player.Character);
		Player.Hit(Sane, SingularityMelee);
		TestTrue(TEXT("control: a new hit brings it back"), ChoiceOf(Sane) == Player.Character);
		Scene.Wait(4.1f);
		Player.Take({{Choice200, 1, 3}, {ReciprocityNode, 1, 0}});
		TestTrue(TEXT("set-up: forgotten again"), ChoiceOf(Sane) != Player.Character);
		PayBack(Player, Sane);
		TestTrue(TEXT("**with Reciprocity a blow you return is a hit**"), ChoiceOf(Sane) == Player.Character);
		Sane->Destroy();
		Mad->Destroy();
	}

	// POINT THE FINGER (20).
	{
		ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, 1.5f, 0.0f);
		ACataclysmEnemyCharacter* Chosen = StrikerAt(Scene.World, 1.5f, 7.0f);
		ACataclysmEnemyCharacter* Other = StrikerAt(Scene.World, 1.5f, -5.0f);
		Player.Take({{Choice50, 1, 2}});
		Madden(Player, Mad);
		Player.Hit(Chosen, SingularityMelee);
		TestTrue(TEXT("set-up: it attacks the one you hit"), ChoiceOf(Mad) == Chosen);
		PayBack(Player, Other);
		TestTrue(TEXT("**a blow you return to another does not turn it**"), ChoiceOf(Mad) == Chosen);
		Tick(Player, Other);
		TestTrue(TEXT("control: nor does a tick"), ChoiceOf(Mad) == Chosen);
		Player.Take({{Choice50, 1, 2}, {ReciprocityNode, 1, 0}});
		PayBack(Player, Other);
		TestTrue(TEXT("**with Reciprocity it does**"), ChoiceOf(Mad) == Other);
		for (ACataclysmEnemyCharacter* Each : {Mad, Chosen, Other})
		{
			Each->Destroy();
		}
	}

	// FIRST GLANCE (16).
	Player.Take({{Choice25, 1, 1}});
	ACataclysmEnemyCharacter* Burned = SingularityCreatureAt(Scene.World, 3.0f, 3.0f);
	Tick(Player, Burned);
	NextFrame(Scene);
	TestFalse(TEXT("control: a tick maddens nobody"), Crazed(Burned));
	Player.Hit(Burned, SingularityMelee);
	NextFrame(Scene);
	TestTrue(TEXT("**the first hit on an enemy only a tick has touched maddens it**"), Crazed(Burned));
	Calm(Burned);
	Player.Hit(Burned, SingularityMelee);
	NextFrame(Scene);
	TestFalse(TEXT("control: the second does not"), Crazed(Burned));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarWallTest,
	"Cataclysm.AvatarTree.NoMadnessTheGameAimsAtOneEnemyGoesThroughAWall")
{
	using namespace CataclysmAvatarReviewTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	AActor* Wall = WallAcrossX(Scene.World, 2.5f);
	ACataclysmEnemyCharacter* Behind = SingularityCreatureAt(Scene.World, 4.0f, 0.0f, 2);
	ACataclysmEnemyCharacter* InSight = SingularityCreatureAt(Scene.World, 0.0f, -4.0f);

	// THE VOICES (11).
	Player.Take({{VoicesNode, 1, 0}});
	StepOf(Player);
	TestTrue(TEXT("**The Voices pass over a Legendary enemy behind a wall and madden a Common one in sight**"),
			 Crazed(InSight) && !Crazed(Behind));
	Calm(InSight);
	InSight->SetActorLocation(FVector(0.0f, -3000.0f, 0.0f));
	Scene.Wait(5.1f);
	StepOf(Player);
	TestFalse(TEXT("**with only the one behind it nobody goes mad**"), Crazed(Behind));

	// FOLIE A DEUX (19): the one behind the wall stands 2 metres from the first, the one in sight 4.
	InSight->SetActorLocation(FVector(200.0f, -400.0f, 0.0f));
	ACataclysmEnemyCharacter* First = SingularityCreatureAt(Scene.World, 2.0f, 0.0f);
	Player.Take({{Choice50, 1, 1}});
	Madden(Player, First);
	TestTrue(TEXT("**Folie a Deux takes the nearest one in sight**"), Crazed(InSight) && !Crazed(Behind));
	Calm(First);
	Calm(InSight);
	First->SetActorLocation(FVector(0.0f, 3000.0f, 0.0f));

	// THE FIRST NODE (28), a hit that kills.
	Player.Take({{FirstNode, 1, 0}});
	const CataclysmTestWorld::FScopedAilmentRoll AlwaysSucceeds(0.0f);
	const auto Kill = [&]
	{
		ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(Scene.World, 2.0f, 0.0f, 0, /*Health=*/1.0f);
		Player.Hit(Weak, SingularityMelee);
		TestTrue(TEXT("set-up: the hit kills it"), UCataclysmSkillEffects::IsDead(Weak));
	};
	Kill();
	TestTrue(TEXT("**and so does a hit that kills**"), Crazed(InSight) && !Crazed(Behind));
	Calm(InSight);
	Wall->Destroy();
	Kill();
	TestTrue(TEXT("control: without the wall the nearest is the one that was behind it"), Crazed(Behind) && !Crazed(InSight));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarFullBarAndKillTest,
	"Cataclysm.AvatarTree.SteadyVoicePassesAKillingHitOnAndDeliriumCountsABarAThrallHoldsBackAsFull")
{
	using namespace CataclysmAvatarReviewTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;

	// STEADY VOICE (17) with the first node (28).
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 5.0f, 2.0f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(Scene.World, 5.0f, -7.0f);
	const auto Kill = [&]
	{
		ACataclysmEnemyCharacter* Weak = SingularityCreatureAt(Scene.World, 5.0f, 0.0f, 0, /*Health=*/1.0f);
		Player.Hit(Weak, SingularityMelee);
		TestTrue(TEXT("set-up: the hit kills it"), UCataclysmSkillEffects::IsDead(Weak));
		NextFrame(Scene);
	};
	Player.Take({{Choice25, 1, 2}});
	Kill();
	TestFalse(TEXT("control: without the first node a killing hit passes nothing on"), Crazed(Near));
	Player.Take({{Choice25, 1, 2}, {FirstNode, 1, 0}});
	Kill();
	TestTrue(TEXT("**a certain hit that kills maddens the nearest enemy within 6 metres instead**"), Crazed(Near) && !Crazed(Far));
	Calm(Near);
	Kill();
	TestFalse(TEXT("**and that uses the 2 seconds**"), Crazed(Near));
	CataclysmTestWorld::RunClock(Scene.World, 2.0f);
	Kill();
	TestTrue(TEXT("control: after them the next one does"), Crazed(Near));

	// DELIRIUM (3) with a thrall that holds back 30 Fervour.
	ACataclysmEnemyCharacter* First = SingularityCreatureAt(Scene.World, -9.0f, 0.0f);
	ACataclysmEnemyCharacter* One = SingularityCreatureAt(Scene.World, -9.0f, 1.0f);
	ACataclysmEnemyCharacter* Two = SingularityCreatureAt(Scene.World, -9.0f, 2.0f);
	ACataclysmEnemyCharacter* Thrall = SingularityCreatureAt(Scene.World, 0.0f, 20.0f);
	Player.Take({{DeliriumNode, 1, 0}});
	const float Whole = Player.Get(NodeResource::GetMaxClassResourceAttribute());
	TestTrue(TEXT("set-up: a thrall"), UCataclysmCommand::Subjugate(Player.Character, Thrall));
	Thrall->ReservedFervour = 30.0f;
	TestEqual(TEXT("set-up: it holds back 30"), UCataclysmCommand::ReservedFervourOf(Player.Character), 30.0f, 0.001f);
	Player.SetFervour(Whole - 31.0f);
	Madden(Player, First);
	TestFalse(TEXT("control: one short of that a madness reaches nobody else"), Crazed(One) || Crazed(Two));
	Calm(First);
	Player.SetFervour(Whole - 30.0f);
	Madden(Player, First);
	TestTrue(TEXT("**a bar as full as it can be counts as full**"), Crazed(One) && Crazed(Two));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarStrikesItselfTest,
	"Cataclysm.AvatarTree.AShieldKeepsTheFivePercentAShooterStrikesItselfTooAndGraveTouchCountsOnceInAFlail")
{
	using namespace CataclysmAvatarReviewTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	const auto SystemOf = [](ACataclysmEnemyCharacter* Enemy)
	{
		return CastChecked<UCataclysmAbilitySystemComponent>(Enemy->GetAbilitySystemComponent());
	};

	// BROKEN MIND (1) AND EVERY HAND (4) ON A BOSS WITH A SHIELD AND ON ONE WITHOUT.
	Player.Take({{BrokenMindNode, 1, 0}, {EveryHandNode, 1, 0}});
	for (const bool bShield : {false, true})
	{
		ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(Scene.World, 8.0f, 0.0f,
															   ACataclysmEnemyCharacter::FirstBossRarityStep, /*Health=*/1000.0f);
		UCataclysmAbilitySystemComponent* const Its = SystemOf(Boss);
		Boss->SetAttackDamage(1000000.0f);
		const float Most = Its->GetNumericAttribute(NodeVital::GetMaxHealthAttribute());
		if (bShield)
		{
			Its->SetNumericAttributeBase(NodeVital::GetMaxEnergyShieldAttribute(), Most * 0.2f);
			Its->SetNumericAttributeBase(NodeVital::GetEnergyShieldAttribute(), Most * 0.2f);
		}
		Its->Madness.AttacksThatStrikeItself = 1;
		Its->Madness.StacksBy = Player.System;
		const auto Both = [&]
		{
			return SingularityHealthOf(Boss) + Its->GetNumericAttribute(NodeVital::GetEnergyShieldAttribute());
		};
		const float Before = Both();
		UCataclysmMadness::NoteAttackConnects(Boss, 100.0f);
		TestEqual(bShield ? TEXT("**a Boss with a shield loses 5% of its maximum health in all, Every Hand included**")
						  : TEXT("control: and so does one without"),
				  (Before - Both()) / Most * 100.0f, 5.0f, 0.01f);
		Boss->Destroy();
	}

	// TURNED INWARD (24) AND LAUGHING LAST (26) ON AN ARCHER, whose ordinary attack is a shot.
	{
		ACataclysmArcherCharacter* Archer = OfItsKindAt<ACataclysmArcherCharacter>(Scene.World, 6.0f, 0.0f);
		Player.Take({{Choice100, 1, 3}, {Choice200, 1, 2}});
		Madden(Player, Archer);
		for (int32 Refused = 0; Refused < 3; ++Refused)
		{
			Scene.Wait(1.1f);
			Madden(Player, Archer);
		}
		TestEqual(TEXT("set-up: three stacks are used up for its next attack"), SystemOf(Archer)->Madness.AttacksThatStrikeItself, 1);
		const float WithTheStacks = TakenFrom(Archer, [&] { Archer->StrikeItself(); });
		const float Ordinary = TakenFrom(Archer, [&] { Archer->StrikeItself(); });
		TestTrue(TEXT("set-up: its shot strikes itself"), Ordinary > 0.0f);
		TestEqual(TEXT("**its next attack also strikes it for three times its damage**"), WithTheStacks / Ordinary, 4.0f, 0.02f);
		Archer->Destroy();
	}

	// FLAILING (21) BY AN ENEMY WITH GRAVE TOUCH, which hits half again harder below half health.
	ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, 9.0f, 0.0f);
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(Scene.World, 9.0f, 1.5f);
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(Scene.World, 9.0f, -2.0f);
	Mad->ModifierRows.Add(FName(UCataclysmEnemyModifiers::GraveTouchRow));
	Player.Take({{Choice50, 1, 3}});
	Madden(Player, Mad);
	const auto ShareOfTheBlow = [&](float HealthOfTheOneBeside)
	{
		Scene.Wait(1.0f);
		const auto LeaveAt = [&](ACataclysmEnemyCharacter* Enemy, float Share)
		{
			SystemOf(Enemy)->SetNumericAttributeBase(
				NodeVital::GetHealthAttribute(), SystemOf(Enemy)->GetNumericAttribute(NodeVital::GetMaxHealthAttribute()) * Share);
		};
		LeaveAt(Struck, 0.4f);
		LeaveAt(Beside, HealthOfTheOneBeside);
		float OnStruck = 0.0f;
		const float OnBeside = TakenFrom(Beside, [&] { OnStruck = TakenFrom(Struck, [&] { Strikes(Mad, Struck); }); });
		return OnStruck > 0.0f ? OnBeside / OnStruck : 0.0f;
	};
	TestEqual(TEXT("**one near that is low too takes 60% of the blow, not 90%**"), ShareOfTheBlow(0.4f), 0.6f, 0.002f);
	TestEqual(TEXT("**one near at full health takes 60% of the blow without Grave Touch**"), ShareOfTheBlow(1.0f), 0.4f, 0.002f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarDeathEndsItTest,
	"Cataclysm.AvatarTree.YourDeathEndsThePairTheWaitsAndTheFallAndAHitOfThatMomentMaddensNobody")
{
	using namespace CataclysmAvatarReviewTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* First = SingularityCreatureAt(Scene.World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Other = SingularityCreatureAt(Scene.World, 5.0f, 3.0f);
	Player.Take({{Choice50, 1, 1}, {Choice100, 1, 1}});
	Madden(Player, First);
	TestTrue(TEXT("set-up: a pair"), UCataclysmMadnessSpread::OpponentOf(First) == Other);
	FCataclysmMadnessSpreadState& State = Player.System->MadnessSpread;
	State.SteadyAgainAtSeconds = State.VoicesAgainAtSeconds = State.LookAgainAtSeconds = 100.0f;
	Player.SetFervour(Player.Get(NodeResource::GetMaxClassResourceAttribute()));
	UCataclysmMadnessFear::FallsOnceFull(Player.System);
	TestTrue(TEXT("set-up: the bar falls"), UCataclysmMadnessFear::IsFalling(Player.System));

	Player.System->ClearWhatDeathEnds();
	TestTrue(TEXT("**the pair is over**"),
			 !UCataclysmMadnessSpread::OpponentOf(First) && !UCataclysmMadnessSpread::OpponentOf(Other));
	TestTrue(TEXT("**and the three waits are**"),
			 State.SteadyAgainAtSeconds < 0.0f && State.VoicesAgainAtSeconds < 0.0f && State.LookAgainAtSeconds < 0.0f);
	TestFalse(TEXT("**the bar falls no more, before any step**"), UCataclysmMadnessFear::IsFalling(Player.System));
	Player.SetFervour(10.0f);
	TestEqual(TEXT("**and Fervour is gained at once**"), UCataclysmFervour::RaisePool(Player.System, 20.0f), 20.0f, 0.001f);

	// STEADY VOICE, and the character dies in the frame of its hit.
	Player.Take({{Choice25, 1, 2}});
	Calm(First);
	Calm(Other);
	Player.Hit(First, SingularityMelee);
	Player.System->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	NextFrame(Scene);
	TestFalse(TEXT("**a hit of the moment you die maddens nobody**"), Crazed(First));
	Player.System->RemoveLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
	Player.Hit(First, SingularityMelee);
	NextFrame(Scene);
	TestTrue(TEXT("control: one of a living character does"), Crazed(First));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarFearAndTheReaperTest,
	"Cataclysm.AvatarTree.TheFallMaddensAFrightenedEnemyTooAndRunLeavesTheReaperAlone")
{
	using namespace CataclysmAvatarReviewTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Enemy = StrikerAt(Scene.World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Beside = SingularityCreatureAt(Scene.World, 4.5f, 0.0f);
	ACataclysmWraithCharacter* Reaper = OfItsKindAt<ACataclysmWraithCharacter>(Scene.World, 0.0f, 6.0f);

	// RUN (23), with the first node, which pays 5 Fervour for a fear.
	Player.Take({{Choice100, 1, 2}, {FirstNode, 1, 0}});
	const auto Whisper = [&]
	{
		UCataclysmSkillEffects::ApplyNamedEffect(Player.Character, Reaper, UCataclysmTeams::MadnessTag(), 6.0f, 0.0f, NAME_None);
	};
	TestEqual(TEXT("control: a Wraith you would madden is frightened and pays"), Gained(Player, Whisper), 5.0f, 0.001f);
	TestTrue(TEXT("control: it is"), Fears(Reaper) && !Crazed(Reaper));
	Calm(Reaper);
	Reaper->BecomeTheReaper();
	TestEqual(TEXT("**the Reaper pays nothing**"), Gained(Player, Whisper), 0.0f, 0.001f);
	TestTrue(TEXT("**and is neither frightened nor mad**"), !Fears(Reaper) && !Crazed(Reaper));

	// FALLING FURTHER IN (22).
	Player.Take({{Choice100, 1, 1}});
	Frighten(Player, Enemy);
	Frighten(Player, Reaper);
	TestTrue(TEXT("set-up: both are frightened"), Fears(Enemy) && Fears(Reaper));
	Player.SetFervour(Player.Get(NodeResource::GetMaxClassResourceAttribute()));
	StepOf(Player);
	TestTrue(TEXT("**as the bar begins to fall a frightened enemy goes mad and fears no more**"), Crazed(Enemy) && !Fears(Enemy));
	TestTrue(TEXT("**so it attacks the nearest instead of running**"), ChoiceOf(Enemy) == Beside);
	TestTrue(TEXT("control: the Reaper, which no madness reaches, keeps its fear"), Fears(Reaper) && !Crazed(Reaper));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
