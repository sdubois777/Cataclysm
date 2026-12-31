// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Tests/CataclysmAvatarTestPlayer.h"
#include "AbilitySystem/CataclysmTaunt.h"
#include "Character/CataclysmNailerCharacter.h"

/**
 * Step 2 of the Avatar of Madness' tree (2026-12-22): what follows a mad enemy's blow, and whom a mad enemy attacks. The nodes
 * by their numbers on the page the owner approved: Every Hand (4), Sweet Relief (5), Mob Rule (6), Not You (13), Catching (18),
 * Point the Finger (20), Flailing (21) and Turned Inward (24).
 */
namespace CataclysmAvatarBlowTest
{
	using namespace CataclysmAvatarTest;

	const TCHAR* const EveryHand = TEXT("AvatarofMadness_keystone_a_kA");
	const TCHAR* const SweetRelief = TEXT("AvatarofMadness_keystone_a_kB");
	const TCHAR* const MobRule = TEXT("AvatarofMadness_keystone_a_kC");
	const TCHAR* const NotYou = TEXT("AvatarofMadness_keystone_d_kA");
	const TCHAR* const At25 = TEXT("AvatarofMadness_capstone_25");
	const TCHAR* const At50 = TEXT("AvatarofMadness_capstone_50");
	const TCHAR* const At100 = TEXT("AvatarofMadness_capstone_100");
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarMobRuleTest,
	"Cataclysm.AvatarTree.MobRuleTurnsTheEnemiesNearTheOneStruckOnTheMadOneUntilItsMadnessEnds")
{
	using namespace CataclysmAvatarBlowTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	// EVERY ONE STANDS NEARER TO THE PLAYER THAN TO THE MAD ONE. From the one struck: Near 3.5 metres, Far 5, the Boss 2.
	ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, 3.0f, 8.0f);
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(Scene.World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 3.0f, -3.5f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(Scene.World, 3.0f, -5.0f);
	ACataclysmEnemyCharacter* Boss =
		SingularityCreatureAt(Scene.World, 5.0f, 0.0f, ACataclysmEnemyCharacter::FirstBossRarityStep);
	const auto AttacksThePlayer = [&](ACataclysmEnemyCharacter* Creature) { return ChoiceOf(Creature) == Player.Character; };
	for (ACataclysmEnemyCharacter* Each : {Struck, Near, Far, Boss})
	{
		LooksAt(Player, Each);
	}

	Player.Take({});
	Madden(Player, Mad);
	Strikes(Mad, Struck);
	TestTrue(TEXT("control: without the keystone the one struck attacks the player"), AttacksThePlayer(Struck));
	Calm(Mad);

	Player.Take({{MobRule, 1, 0}});
	Scene.Wait(1.0f);
	Strikes(Mad, Struck);
	TestTrue(TEXT("control: a blow of an enemy that is not mad draws nobody"), AttacksThePlayer(Struck));
	Madden(Player, Mad);
	Strikes(Mad, Struck);
	TestTrue(TEXT("**the one struck attacks the mad one**"), ChoiceOf(Struck) == Mad);
	TestTrue(TEXT("**and so does one 3.5 metres from it**"), ChoiceOf(Near) == Mad);
	TestTrue(TEXT("control: one 5 metres from it does not"), AttacksThePlayer(Far));
	TestTrue(TEXT("control: and no Boss does"), AttacksThePlayer(Boss));

	Scene.Wait(1.0f);
	Calm(Mad);
	TestTrue(TEXT("**when the madness ends they attack the player again**"), AttacksThePlayer(Struck) && AttacksThePlayer(Near));
	Scene.Wait(1.0f);
	Madden(Player, Mad);
	TestTrue(TEXT("control: a later madness of the same enemy draws nobody before it strikes"), AttacksThePlayer(Struck));

	// ONE THAT GOES MAD ITSELF CHOOSES AS MAD ENEMIES DO, whoever is nearest: the Boss, 2 metres away. The player stands 3 from it.
	Strikes(Mad, Struck);
	TestTrue(TEXT("set-up: drawn again"), ChoiceOf(Struck) == Mad);
	Madden(Player, Struck);
	TestTrue(TEXT("one that is mad itself is not drawn"), ChoiceOf(Struck) == Boss);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarWhomTheyAttackTest,
	"Cataclysm.AvatarTree.NotYouPointTheFingerAndTurnedInwardDecideWhomAMadEnemyAttacks")
{
	using namespace CataclysmAvatarBlowTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, 1.5f, 0.0f);
	const auto DriveMad = [&]
	{
		Calm(Mad);
		Madden(Player, Mad);
	};

	// NOT YOU, with nobody else near.
	Player.Take({{NotYou, 1, 0}});
	TestTrue(TEXT("control: an enemy that is not mad attacks the player"), ChoiceOf(Mad) == Player.Character);
	DriveMad();
	TestNull(TEXT("**a mad one with nobody else near attacks nobody**"), ChoiceOf(Mad));
	const float Whole = Player.Health();
	TestEqual(TEXT("**and stands still**"), static_cast<int32>(BrainOf(Mad)->Think()),
			  static_cast<int32>(ECataclysmBrainAction::Idle));
	TestEqual(TEXT("the player loses nothing"), Player.Health(), Whole, 0.01f);
	UCataclysmTaunt::ApplyTaunt(Player.Character, Mad, 10.0f);
	TestTrue(TEXT("set-up: the player taunts it"), UCataclysmTaunt::TaunterOf(Mad) == Player.Character);
	TestNull(TEXT("**not even when the player taunts it**"), ChoiceOf(Mad));
	Calm(Mad);
	TestTrue(TEXT("control: the taunt holds once it is not mad"), ChoiceOf(Mad) == Player.Character);
	Scene.Wait(11.0f);
	DriveMad();
	TestTrue(TEXT("**a blow that is meant for another can still hit the player**"), Strikes(Mad, Player.Character).Landed() > 0.0f);

	// POINT THE FINGER. The other enemy stands 7 metres off, so the player is the nearest.
	ACataclysmEnemyCharacter* Hit = SingularityCreatureAt(Scene.World, 1.5f, 7.0f);
	Player.Take({{At50, 1, 2}});
	DriveMad();
	TestTrue(TEXT("control: before the player hits anybody it attacks the nearest"), ChoiceOf(Mad) == Player.Character);
	Player.Hit(Hit, SingularityMelee);
	TestTrue(TEXT("**it attacks the last enemy the player hit**"), ChoiceOf(Mad) == Hit);
	Mad->SetActorLocation(FVector(1190.0f, 0.0f, 0.0f));
	TestTrue(TEXT("**from 11.9 metres too**"), ChoiceOf(Mad) == Hit);
	Mad->SetActorLocation(FVector(1210.0f, 0.0f, 0.0f));
	TestTrue(TEXT("control: not from 12.1 metres"), ChoiceOf(Mad) != Hit || !UCataclysmMadness::TargetForcedOn(Mad));
	Mad->SetActorLocation(FVector(150.0f, 0.0f, 0.0f));
	Player.Hit(Mad, SingularityMelee);
	TestTrue(TEXT("**when it is itself the last one hit, it attacks the nearest other enemy**"), ChoiceOf(Mad) == Hit);
	Calm(Mad);
	TestTrue(TEXT("control: one that is not mad attacks the player"), ChoiceOf(Mad) == Player.Character);

	// TURNED INWARD. The player stands within its reach.
	Player.Take({{At100, 1, 3}, {TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
	DriveMad();
	Scene.Wait(10.0f);
	const float Before = Player.Health();
	float Took = 0.0f;
	const float Paid = Gained(Player, [&] { Took = TakenFrom(Mad, [&] { BrainOf(Mad)->Think(); }); });
	TestTrue(TEXT("**a mad enemy's attack takes health from itself**"), Took > 0.0f);
	TestEqual(TEXT("**and not from the player beside it**"), Player.Health(), Before, 0.01f);
	TestEqual(TEXT("**the blow pays 1 Fervour as a blow between enemies does**"), Paid, 1.0f, 0.001f);
	Calm(Mad);
	Scene.Wait(10.0f);
	TestEqual(TEXT("control: one that is not mad takes nothing from itself"), TakenFrom(Mad, [&] { BrainOf(Mad)->Think(); }),
			  0.0f, 0.001f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarInwardWithoutASwingTest,
	"Cataclysm.AvatarTree.TurnedInwardANailerWhoHasNoOrdinaryAttackTakesOneNailsBlowAtEachInterval")
{
	using namespace CataclysmAvatarBlowTest;
	using FNailer = ACataclysmNailerCharacter;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FNailer* Mad = Scene.World->SpawnActor<FNailer>(FNailer::StaticClass(), FVector(600.0, 0.0, 0.0), FRotator(0.0, 180.0, 0.0), Spawn);
	if (!TestNotNull(TEXT("set-up: a Nailer"), Mad))
	{
		return false;
	}
	Mad->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
	Mad->SetHealth(100000.0f);
	Mad->SetAttackDamage(100.0f);
	TestFalse(TEXT("set-up: he has no ordinary attack"), Mad->HasAnOrdinaryAttack());
	const float OneNail = TakenFrom(Mad, [&]
	{
		UCataclysmSkillEffects::ApplyHit(Mad, Mad, FNailer::NailDamagePercent,
										 UCataclysmSkillShapes::TagsFromCell(ACataclysmEnemyCharacter::BasicAttackTags));
	});
	TestTrue(TEXT("set-up: a nail's blow takes health"), OneNail > 1.0f);

	Player.Take({{At100, 1, 3}});
	Calm(Mad);
	TestTrue(TEXT("set-up: he is mad"), Madden(Player, Mad));
	Scene.Wait(10.0f);
	const float Whole = Player.Health();
	const auto Thinks = [&] { return TakenFrom(Mad, [&] { BrainOf(Mad)->Think(); }); };
	TestEqual(TEXT("**he strikes himself for one nail**"), Thinks(), OneNail, OneNail * 0.01f);
	Scene.Wait(FNailer::DesignedAttackIntervalSeconds - 1.0f);
	TestEqual(TEXT("**not again before his interval is over**"), Thinks(), 0.0f, 0.001f);
	Scene.Wait(1.5f);
	TestEqual(TEXT("**and then once more**"), Thinks(), OneNail, OneNail * 0.01f);
	TestEqual(TEXT("**the player loses nothing**"), Player.Health(), Whole, 0.01f);
	TestTrue(TEXT("no nail is thrown"), Mad->OwnMarkers.IsEmpty());
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarFlailingTest,
	"Cataclysm.AvatarTree.CatchingMaddensTheOneStruckAndFlailingStrikesAllNearTheMadOneThePlayerToo")
{
	using namespace CataclysmAvatarBlowTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(Scene.World, 2.0f, 3.0f);

	// CATCHING, 20%.
	Player.Take({{At25, 1, 3}});
	const auto CatchesOn = [&](float Roll, bool bMad)
	{
		const CataclysmTestWorld::FScopedAilmentRoll Pinned(Roll);
		Calm(Mad);
		Calm(Struck);
		if (bMad)
		{
			Madden(Player, Mad);
		}
		Strikes(Mad, Struck);
		return UCataclysmTeams::IsMaddened(Struck);
	};
	TestTrue(TEXT("**a mad enemy's blow maddens on a roll of 19.5**"), CatchesOn(19.5f, true));
	TestFalse(TEXT("control: not on one of 20.5"), CatchesOn(20.5f, true));
	TestFalse(TEXT("control: and no blow of one that is not mad does"), CatchesOn(19.5f, false));

	// FLAILING, 60% within 2.5 metres. The player stands 2 metres from the mad one, Near 2.4, Far 2.6.
	ACataclysmEnemyCharacter* Near = SingularityCreatureAt(Scene.World, 2.0f, -2.4f);
	ACataclysmEnemyCharacter* Far = SingularityCreatureAt(Scene.World, 4.6f, 0.0f);
	const auto Flails = [&](float& OnNear, float& OnFar, float& OnPlayer, float& OnStruck, AActor* At)
	{
		Scene.Wait(1.0f);
		const float PlayerBefore = Player.Health();
		OnNear = TakenFrom(Near, [&]
		{
			OnFar = TakenFrom(Far, [&] { OnStruck = TakenFrom(Struck, [&] { Strikes(Mad, At); }); });
		});
		OnPlayer = PlayerBefore - Player.Health();
	};
	float OnNear = 0.0f, OnFar = 0.0f, OnPlayer = 0.0f, OnStruck = 0.0f;
	Calm(Mad);
	Calm(Struck);
	Player.Take({{At50, 1, 3}, {EveryHand, 1, 0}});
	Flails(OnNear, OnFar, OnPlayer, OnStruck, Struck);
	TestTrue(TEXT("control: the blow of one that is not mad strikes nobody else"), OnStruck > 0.0f && OnNear == 0.0f && OnPlayer == 0.0f);
	const float Blow = OnStruck;
	Madden(Player, Mad);
	Flails(OnNear, OnFar, OnPlayer, OnStruck, Struck);
	TestTrue(TEXT("set-up: Every Hand adds to the blow itself"), OnStruck > Blow * 1.01f);
	TestEqual(TEXT("**an enemy 2.4 metres off takes 60% of the blow, without Every Hand**"), OnNear, Blow * 0.6f, Blow * 0.002f);
	TestEqual(TEXT("control: one 2.6 metres off takes nothing"), OnFar, 0.0f, 0.001f);
	TestTrue(TEXT("**and the player beside it is struck too**"), OnPlayer > 0.0f);

	Flails(OnNear, OnFar, OnPlayer, OnStruck, Player.Character);
	TestEqual(TEXT("**a blow on the player strikes those near it as well**"), OnNear, Blow * 0.6f, Blow * 0.002f);
	TestEqual(TEXT("control: not the one 3 metres off"), OnStruck, 0.0f, 0.001f);

	Scene.Wait(1.0f);
	const float Twice = TakenFrom(Near, [&]
	{
		Strikes(Mad, Struck);
		Strikes(Mad, Far);
	});
	TestEqual(TEXT("**an attack that hits two at the same moment strikes those near it once**"), Twice, Blow * 0.6f, Blow * 0.002f);
	return true;
}

CATACLYSM_AVATAR_TEST(FCataclysmAvatarSweetReliefTest,
	"Cataclysm.AvatarTree.SweetReliefTakesHalfOfWhatItsOwnBlowsDealtAndEveryHandAddsYourWeaponDamage")
{
	using namespace CataclysmAvatarBlowTest;
	const FAvatarScene Scene(*this);
	if (!Scene.bReady)
	{
		return false;
	}
	const FSingularityPlayer& Player = Scene.Player;
	ACataclysmEnemyCharacter* Mad = StrikerAt(Scene.World, 5.0f, 0.0f);
	ACataclysmEnemyCharacter* Struck = SingularityCreatureAt(Scene.World, 5.0f, 2.0f);
	const float Blow = Strikes(Mad, Struck).DealtToHealth;

	// EVERY HAND: 30% of the weapon damage on top of the blow.
	Player.Take({{EveryHand, 1, 0}, {SweetRelief, 1, 0}, {TEXT("AvatarofMadness_basic_spine_000"), 1, 0}});
	Madden(Player, Mad);
	const float Weapon = UCataclysmSkillEffects::WeaponDamageOf(Player.System);
	TestEqual(TEXT("**a blow between enemies also deals 30% of the weapon damage**"),
			  TakenFrom(Struck, [&] { Strikes(Mad, Struck); }) - Blow, Weapon * 0.3f, Weapon * 0.001f);
	// WHILE THE PLAYER CARRIES WITHERED TOUCH, 80% of it: the blow is the enemy's, and the share is the player's weapon's.
	const FGameplayTag Withered = UCataclysmSkillShapes::StatusTagFor(TEXT("Withered Touch"));
	TestTrue(TEXT("set-up: the player carries the curse"),
			 UCataclysmSkillEffects::ApplyTagForDuration(Struck, Player.Character, Withered, 60.0f));
	TestEqual(TEXT("**and under Withered Touch 24% of it**"),
			  TakenFrom(Struck, [&] { Strikes(Mad, Struck); }) - Blow, Weapon * 0.24f, Weapon * 0.001f);
	UCataclysmSkillEffects::RemoveEffectsGranting(Player.Character, Withered);
	Strikes(Mad, Player.Character);

	// SWEET RELIEF: two blows on another enemy, the player's own not counted, and nothing of Every Hand.
	const auto End = [&]
	{
		Calm(Mad);
		CataclysmTestWorld::RunClock(Scene.World, 0.1f);
	};
	TestEqual(TEXT("**when its madness ends it takes half of what its own two blows dealt to the other enemy**"),
			  TakenFrom(Mad, End), Blow, Blow * 0.002f);
	Madden(Player, Mad);
	TestEqual(TEXT("control: a madness in which it struck nobody takes nothing"), TakenFrom(Mad, End), 0.0f, 0.001f);
	Madden(Player, Mad);
	Strikes(Mad, Struck);
	TestEqual(TEXT("**what the end takes is no blow, and pays no Fervour**"), Gained(Player, End), 0.0f, 0.001f);

	// AND IT KILLS. With Whose Kill it is the player's kill: What They Weighed of the Singularity pays 4 Fervour for one.
	Player.Take({{SweetRelief, 1, 0}, {TEXT("AvatarofMadness_keystone_spine_002"), 1, 0}, {TEXT("Singularity_basic_b_b0"), 8, 0}});
	Madden(Player, Mad);
	Strikes(Mad, Struck);
	Mad->GetAbilitySystemComponent()->SetNumericAttributeBase(NodeVital::GetHealthAttribute(), 1.0f);
	TestEqual(TEXT("**with Whose Kill an enemy that dies of it is the player's kill**"), Gained(Player, End), 4.0f, 0.001f);
	TestTrue(TEXT("and it is dead"), UCataclysmSkillEffects::IsDead(Mad));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
