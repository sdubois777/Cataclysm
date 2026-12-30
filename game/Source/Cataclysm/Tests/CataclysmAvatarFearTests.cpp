// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarTestPlayer.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmNova.h"
#include "AbilitySystem/CataclysmTaunt.h"

/**
 * Step 4 of the Avatar of Madness' tree (2026-12-22): fear, and the choices that change how madness shows. The nodes by their
 * numbers on the page the owner approved: Paranoia (9), Terror (10), Fight, Not Flight (12), Slip Away (15), Falling Further In
 * (22), Run (23) and One of Them (27).
 */
namespace CataclysmAvatarFearTest
{
	using namespace CataclysmAvatarTest;

	const TCHAR* const BrokenMindNode = TEXT("AvatarofMadness_keystone_spine_001");
	const TCHAR* const Paranoia = TEXT("AvatarofMadness_keystone_b_kC");
	const TCHAR* const Terror = TEXT("AvatarofMadness_keystone_c_kA");
	const TCHAR* const FightNotFlight = TEXT("AvatarofMadness_keystone_c_kC");
	const TCHAR* const SlipAway = TEXT("AvatarofMadness_keystone_d_kC");
	const TCHAR* const Choice100 = TEXT("AvatarofMadness_capstone_100");
	const TCHAR* const Choice200 = TEXT("AvatarofMadness_capstone_200");
	constexpr int32 BossStep = ACataclysmEnemyCharacter::FirstBossRarityStep;

	bool Mad(const AActor* Enemy) { return UCataclysmTeams::IsMaddened(Enemy); }
	bool Afraid(const AActor* Enemy) { return UCataclysmFear::IsFeared(Enemy); }
	float FearLeft(const AActor* Enemy) { return SecondsLeftOf(Enemy, UCataclysmFear::FearedTag()); }
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarParanoiaTest,
	"Cataclysm.AvatarTree.ParanoiaPassesAFearOnForTheTimeItHasLeftAndSlipAwayFrightensWhereYouStood")
{
	using namespace CataclysmAvatarFearTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* A = SingularityCreatureAt(Scene.World, 8.0f, 0.0f);
	ACataclysmEnemyCharacter* B = SingularityCreatureAt(Scene.World, 8.0f, 1.4f);
	ACataclysmEnemyCharacter* C = SingularityCreatureAt(Scene.World, 8.0f, 2.8f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(Scene.World, 8.0f, -1.6f);
	Player.Take({{Paranoia, 1, 0}});
	Frighten(Player, A);
	Scene.Wait(1.0f);
	StepOf(Player);
	TestTrue(TEXT("**one 1.4 metres from a frightened enemy is frightened**"), Afraid(B));
	TestEqual(TEXT("**for the 2 seconds the first fear has left**"), FearLeft(B), 2.0f, 0.02f);
	TestFalse(TEXT("control: one 1.6 metres off is not"), Afraid(Far));
	TestFalse(TEXT("control: nor one near the second only, in the same step"), Afraid(C));
	Scene.Wait(0.25f);
	StepOf(Player);
	TestEqual(TEXT("**in the next step that one is, for as long as the fear it came from**"), FearLeft(C), 1.75f, 0.02f);

	// AND ONCE MORE WITH THE TIMERS THAT END A FEAR: all three run for the 3 seconds of the first.
	for (ACataclysmEnemyCharacter* Each : {A, B, C})
	{
		Calm(Each);
	}
	Frighten(Player, A);
	for (int32 Quarter = 0; Quarter < 11; ++Quarter)
	{
		QuarterSecond(Player);
	}
	TestTrue(TEXT("set-up: after 2.75 seconds all three are afraid"), Afraid(A) && Afraid(B) && Afraid(C));
	QuarterSecond(Player);
	QuarterSecond(Player);
	TestFalse(TEXT("**the whole fear is over when the first one's is**"), Afraid(A) || Afraid(B) || Afraid(C));

	for (ACataclysmEnemyCharacter* Each : {A, B, C, Far})
	{
		Each->Destroy();
	}
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 3.9f, 0.0f);
	ACataclysmEnemyCharacter* Beyond = SingularityCreatureAt(Scene.World, 0.0f, 4.9f);
	Player.Take({});
	Player.System->NoteMovementSkillUsed();
	TestFalse(TEXT("control: without Slip Away a Movement skill frightens nobody"), Afraid(Near));
	Player.Take({{SlipAway, 1, 0}});
	Player.System->NoteMovementSkillUsed();
	Player.Character->SetActorLocation(FVector(900.0f, 0.0f, 0.0f));
	TestEqual(TEXT("**an enemy 3.9 metres from the place you leave is frightened for 2 seconds**"), FearLeft(Near), 2.0f, 0.02f);
	TestFalse(TEXT("control: one 4.9 metres from it is not"), Afraid(Beyond));
	FVector From = FVector(1.0f, 1.0f, 1.0f);
	TestTrue(TEXT("**and it runs from that place, not from where you went**"),
			 UCataclysmFear::FleeSourceOf(Near, From) && From.Size2D() < 1.0f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarTerrorTest,
	"Cataclysm.AvatarTree.TerrorFrightensRoundAMadEnemyAndFightNotFlightTurnsAFearThatIsHitIntoMadness")
{
	using namespace CataclysmAvatarFearTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(Scene.World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 5.0f, 2.9f);
	ACataclysmEnemyCharacter* Beyond = SingularityCreatureAt(Scene.World, 5.0f, -3.1f);
	const auto NextFrame = [&] { CataclysmTestWorld::RunClock(Scene.World, 0.05f); };
	Player.Take({{Terror, 1, 0}, {FightNotFlight, 1, 0}});
	Madden(Player, Struck);
	Player.Hit(Struck, SingularityMelee);
	NextFrame();
	TestFalse(TEXT("control: a hit that is no critical strike frightens nobody"), Afraid(Near));
	{
		const CataclysmTestWorld::FScopedCritRoll AlwaysCritical(0.0f);
		Player.Hit(Beyond, SingularityMelee);
		NextFrame();
		TestFalse(TEXT("control: nor does a critical strike on one that is not mad"), Afraid(Near) || Afraid(Struck));
		// ONE SWING HITS BOTH. It judges each by what it was as the hit landed, so the fear it causes is not used up by it.
		Player.Hit(Struck, SingularityMelee);
		Player.Hit(Near, SingularityMelee);
		NextFrame();
	}
	TestTrue(TEXT("**a critical strike on a mad one frightens one 2.9 metres from it**"), Afraid(Near) && !Mad(Near));
	TestEqual(TEXT("**for 2 seconds**"), FearLeft(Near), 2.0f, 0.06f);
	TestFalse(TEXT("control: not one 3.1 metres from it"), Afraid(Beyond));

	Scene.Wait(0.5f);
	const float Left = FearLeft(Near);
	const float RefusesFor = SecondsLeftOf(Near, UCataclysmSkillEffects::StunImmuneTag());
	TestEqual(TEXT("**the madness it becomes pays the 5 Fervour of any other**"), Gained(Player, [&]
	{
		Player.Take({{Terror, 1, 0}, {FightNotFlight, 1, 0}, {TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
		Player.SetFervour(50.0f);
		Player.Hit(Near, SingularityMelee);
		NextFrame();
	}), 5.0f, 0.001f);
	TestTrue(TEXT("**a frightened enemy that is hit goes mad, inside the 5 seconds, and is frightened no more**"),
			 Mad(Near) && !Afraid(Near));
	TestEqual(TEXT("**for the time its fear had left**"), SecondsLeftOf(Near, UCataclysmTeams::MadnessTag()), Left, 0.06f);
	TestTrue(TEXT("**and the 5 seconds are still those of the fear**"),
			 SecondsLeftOf(Near, UCataclysmSkillEffects::StunImmuneTag()) <= RefusesFor);
	Player.Take({});
	Calm(Near);
	Frighten(Player, Near);
	Player.Hit(Near, SingularityMelee);
	NextFrame();
	TestTrue(TEXT("control: without the keystone it stays frightened"), Afraid(Near) && !Mad(Near));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarFallTest,
	"Cataclysm.AvatarTree.FallingFurtherInEmptiesAFullBarAndUntilThenEveryEnemyNearIsMad")
{
	using namespace CataclysmAvatarFearTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 9.9f, 0.0f);
	ACataclysmEnemyCharacter* Beyond = SingularityCreatureAt(Scene.World, 0.0f, 11.5f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(Scene.World, -5.0f, 0.0f, BossStep);
	Player.Take({{Choice100, 1, 1}, {BrokenMindNode, 1, 0}});
	const float Full = Player.Get(NodeResource::GetMaxClassResourceAttribute());
	Player.SetFervour(Full - 1.0f);
	StepOf(Player);
	Scene.Wait(1.0f);
	StepOf(Player);
	TestEqual(TEXT("control: a bar that is not full does not fall"), Player.Fervour(), Full - 1.0f, 0.001f);
	TestFalse(TEXT("control: and nobody is mad"), Mad(Near));

	// INSIDE THE 5 SECONDS: this one was mad a moment ago and would refuse another madness.
	Madden(Player, Near);
	UCataclysmSkillEffects::RemoveEffectsGranting(Near, UCataclysmTeams::MadnessTag());
	TestFalse(TEXT("set-up: it cannot be maddened"), UCataclysmMadness::CanBeMaddened(Near));

	// A GAIN FILLS THE BAR AND A SKILL IS PAID FOR AT ONCE: it falls all the same.
	Player.SetFervour(Full - 1.0f);
	UCataclysmFervour::RaisePool(Player.System, 1.0f);
	Player.SetFervour(Full - 50.0f);
	TestTrue(TEXT("**a full bar that is spent from in the same moment falls too**"), UCataclysmMadnessFear::IsFalling(Player.System));
	Player.SetFervour(0.0f);
	StepOf(Player);
	TestFalse(TEXT("set-up: and an empty one falls no more"), UCataclysmMadnessFear::IsFalling(Player.System));

	Player.SetFervour(Full);
	StepOf(Player);
	TestTrue(TEXT("**from the moment it is full every enemy within 10 metres is mad, whatever the 5 seconds say**"), Mad(Near));
	TestFalse(TEXT("control: not one 11.5 metres off"), Mad(Beyond));
	TestTrue(TEXT("**a Boss is not, and gains a stack**"),
			 !Mad(Boss) && UCataclysmMadness::ReadingOf(Boss).Stacks == 1);
	TestEqual(TEXT("**no Fervour is gained while it falls**"), UCataclysmFervour::RaisePool(Player.System, 20.0f), 0.0f, 0.001f);
	const float Lost[] = {10.0f, 25.0f, 45.0f, 70.0f};
	for (int32 Second = 1; Second <= 4; ++Second)
	{
		for (int32 Quarter = 0; Quarter < 4; ++Quarter)
		{
			QuarterSecond(Player);
		}
		TestEqual(*FString::Printf(TEXT("**lost after %d seconds**"), Second), Full - Player.Fervour(), Lost[Second - 1], 0.02f);
	}
	TestTrue(TEXT("**the enemy is mad all the while, longer than any other madness lasts**"), Mad(Near));
	TestEqual(TEXT("**and the Boss has gained a stack each second and used five up**"),
			  UCataclysmMadness::ReadingOf(Boss).Stacks, 0);
	Player.SetFervour(1.0f);
	QuarterSecond(Player);
	TestEqual(TEXT("the bar is empty"), Player.Fervour(), 0.0f, 0.001f);
	CataclysmTestWorld::RunClock(Scene.World, 0.6f);
	TestFalse(TEXT("**half a second later nobody is mad**"), Mad(Near));
	TestEqual(TEXT("**and Fervour is gained again**"), UCataclysmFervour::RaisePool(Player.System, 20.0f), 20.0f, 0.001f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarRunTest,
	"Cataclysm.AvatarTree.RunFrightensWhomYouWouldMaddenAndHurtsThemEachSecondOfTheirFear")
{
	using namespace CataclysmAvatarFearTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Enemy = SingularityCreatureAt(Scene.World, 6.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = SingularityCreatureAt(Scene.World, 0.0f, 6.0f, BossStep);

	// WHAT 40% OF THE WEAPON DAMAGE DOES TO ITS LIKE, through the same defences and by no hit.
	const float Weapon = UCataclysmSkillEffects::WeaponDamageOf(Player.System);
	ACataclysmEnemyCharacter* Measured = SingularityCreatureAt(Scene.World, 0.0f, -6.0f);
	const float OneSecond = TakenFrom(Measured, [&]
	{
		UCataclysmSkillEffects::ApplyDirectDamage(Player.Character, Measured, UCataclysmNova::AmountFromWeaponDamage(40.0f, Weapon),
												  FCataclysmHitDelivery::NotAHit(FName(TEXT("Run"))));
	});
	TestTrue(TEXT("set-up: it hurts"), OneSecond > 0.0f);

	Player.Take({{Choice100, 1, 2}, {BrokenMindNode, 1, 0}});
	Madden(Player, Enemy);
	TestTrue(TEXT("**an enemy you would madden is frightened instead**"), Afraid(Enemy) && !Mad(Enemy));
	TestEqual(TEXT("**for as long as the madness would have been**"), FearLeft(Enemy), 3.0f, 0.02f);
	const auto OneMoreSecond = [&]
	{
		for (int32 Quarter = 0; Quarter < 4; ++Quarter)
		{
			QuarterSecond(Player);
		}
	};
	TestEqual(TEXT("**in its first second it takes 40% of your weapon damage**"), TakenFrom(Enemy, OneMoreSecond), OneSecond,
			  OneSecond * 0.001f);
	TestEqual(TEXT("**and as much in each of the next two**"), TakenFrom(Enemy, [&] { OneMoreSecond(); OneMoreSecond(); }),
			  OneSecond * 2.0f, OneSecond * 0.002f);
	QuarterSecond(Player);
	TestFalse(TEXT("set-up: its fear is over"), Afraid(Enemy));
	TestEqual(TEXT("control: after it nothing"), TakenFrom(Enemy, OneMoreSecond), 0.0f, 0.001f);
	const FGameplayTag Withered = UCataclysmSkillShapes::StatusTagFor(TEXT("Withered Touch"));
	Calm(Enemy);
	TestTrue(TEXT("set-up: the player carries Withered Touch"),
			 UCataclysmSkillEffects::ApplyTagForDuration(Enemy, Player.Character, Withered, 60.0f));
	Madden(Player, Enemy);
	TestTrue(TEXT("set-up: frightened again"), Afraid(Enemy));
	TestEqual(TEXT("**under Withered Touch it takes 80% of that**"), TakenFrom(Enemy, OneMoreSecond), OneSecond * 0.8f,
			  OneSecond * 0.001f);
	UCataclysmSkillEffects::RemoveEffectsGranting(Player.Character, Withered);
	Madden(Player, Boss);
	TestTrue(TEXT("**a Boss gains its stack all the same**"),
			 UCataclysmMadness::ReadingOf(Boss).Stacks == 1 && !Afraid(Boss));

	Player.Take({{Choice100, 1, 2}, {FightNotFlight, 1, 0}});
	Calm(Enemy);
	Madden(Player, Enemy);
	Player.Hit(Enemy, SingularityMelee);
	CataclysmTestWorld::RunClock(Scene.World, 0.05f);
	TestTrue(TEXT("**through Fight, Not Flight it goes mad**"), Mad(Enemy) && !Afraid(Enemy));
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarOneOfThemTest,
	"Cataclysm.AvatarTree.OneOfThemHidesYouFromEnemiesYouHaveNotHitWhileAMadOneIsNear")
{
	using namespace CataclysmAvatarFearTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Sane = StrikerAt(Scene.World, 4.0f, 0.0f);
	ACataclysmEnemyCharacter* Boss = StrikerAt(Scene.World, 0.0f, 4.0f, BossStep);
	ACataclysmEnemyCharacter* Crazed = StrikerAt(Scene.World, -9.0f, 0.0f);
	LooksAt(Player, Sane);
	Player.Take({{Choice200, 1, 3}});
	TestTrue(TEXT("control: with nobody mad near it attacks you"), ChoiceOf(Sane) == Player.Character);
	Madden(Player, Crazed);
	TestTrue(TEXT("**with a mad enemy within 10 metres it does not**"), ChoiceOf(Sane) != Player.Character);
	UCataclysmTaunt::ApplyTaunt(Player.Character, Sane, 1.0f);
	TestTrue(TEXT("**not even when you taunt it**"),
			 UCataclysmTaunt::TaunterOf(Sane) == Player.Character && ChoiceOf(Sane) != Player.Character);
	TestTrue(TEXT("**a Boss still does**"), ChoiceOf(Boss) == Player.Character);
	Crazed->SetActorLocation(FVector(-300.0f, 0.0f, 0.0f));
	TestTrue(TEXT("**and so does the mad one**"), ChoiceOf(Crazed) == Player.Character);
	Player.Hit(Sane, SingularityMelee);
	TestTrue(TEXT("**one you hit attacks you again**"), ChoiceOf(Sane) == Player.Character);
	Scene.Wait(3.9f);
	Calm(Crazed);
	Madden(Player, Crazed);
	TestTrue(TEXT("for 4 seconds"), ChoiceOf(Sane) == Player.Character);
	Scene.Wait(0.2f);
	TestTrue(TEXT("**and then no more**"), ChoiceOf(Sane) != Player.Character);
	Calm(Crazed);
	TestTrue(TEXT("**when nobody near is mad any more it attacks you**"), ChoiceOf(Sane) == Player.Character);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
