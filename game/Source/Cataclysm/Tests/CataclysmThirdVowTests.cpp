// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Data/CataclysmDataRows.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveRecords.h"
#include "Tests/CataclysmTestWorld.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"

/**
 * The Soul Collector tree's slice 8 (2026-12-20): the Third Vow's first and third options, from the owner's file of
 * 2026-12-19. Spent Souls Rise, option 3 (slice 8b, was Soul Haste): "Every 10 fervour you spend creates a Risen
 * minion", a husk that reserves 3 Fervour and lasts 8 seconds (owner answer 3), within 2 m of the player (ruled J6),
 * one for each whole 10 of a spend taken from the pool, the remainder dropped (ruled J5); its tests are the last three.
 *
 * Slice 8a, Phylactery, the first option, from the owner's file of
 * 2026-12-19: "While at maximum fervour, if you would be killed you are immediately revived 6 meters in a random
 * direction and your maximum health/energy shield/mana values are set to 50% for the remainder of the dungeon." Once
 * per dungeon (owner answer 5). It replaces slice C3c's Phylactery, which spent all the Fervour held to save a blow
 * once every 60 seconds; that save and its two tests in `Cataclysm.FervourPaid.` were deleted.
 *
 * RULED 2026-12-20: each pool full at its new maximum (J1); every death, hits and ticks, decided where every death
 * begins (J2 A); exactly 6 m in up to 8 directions, then the nearest reachable point within 6 m, then where it stands
 * (J3 A); nothing outside a dungeon (J4); no Fervour spent. RULED 2026-12-21: never in a chasm, and never outside a 1 On 1
 * arena the player is inside.
 *
 * THE RIG. A possessed player, as the game makes one, with a full bar of 100 Fervour, a dungeon game mode in the world
 * (the death point finds it by walking the level, as `ACataclysmPlayerCharacter::Revive` does, because a test world
 * has no authority game mode), and a creature to strike. A blow of 100000 is a direct one, which can be neither
 * evaded nor critical, so it kills whatever the class's pools are. The stat is granted flat, as the exemption probes
 * grant theirs; the last test reads the real row, which the workbook step writes.
 */
namespace CataclysmThirdVowTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using FResource = UCataclysmClassResourceAttributeSet;

	/** More than any pool the class can have: a blow of this much kills. */
	constexpr float ThirdVowKillingBlow = 100000.0f;

	/** The percent the real row and these grants take off the three maxima. */
	constexpr float ThirdVowLessPercent = 50.0f;

	/** A possessed player, its Fervour bar, and a creature to strike it. */
	struct FThirdVowRig
	{
		explicit FThirdVowRig(UWorld* World)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<APlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Dungeon = World->SpawnActor<ACataclysmDungeonGameMode>();
			Killer = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(300.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
			if (!State || !Controller || !Player || !Dungeon || !Killer)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			Killer->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Killer->SetHealth(1000.0f);
		}

		bool IsUsable() const { return Player && Dungeon && Killer && System && Player->GetEquipment(); }

		/** The stats worked out as a floor's start works them out, with this dungeon's effects. */
		void WorkOutStats() const { Dungeon->ApplyFloorRulesTo(System, Player->GetEquipment()); }

		/** Fervour held, out of a bar of 100. After `WorkOutStats`, which may write the maximum. */
		void HoldFervour(float Held) const
		{
			System->SetNumericAttributeBase(FResource::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(FResource::GetClassResourceAttribute(), Held);
		}

		/** One stat at a flat figure. Replaces the stat line, so after `WorkOutStats`. */
		void Hold(const TCHAR* Stat, float Value) const
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::PassiveKeystone;
			Flat.Value = Value;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
			System->SetStatInputs(MoveTemp(Inputs));
		}

		/** Phylactery at its real figure. */
		void HoldPhylactery() const { Hold(UCataclysmAbilitySystemComponent::PhylacteryStat, ThirdVowLessPercent); }

		/** The husks standing that this player raised. */
		TArray<ACataclysmMinion*> Husks() const
		{
			TArray<ACataclysmMinion*> Found;
			for (TActorIterator<ACataclysmMinion> It(Player->GetWorld()); It; ++It)
			{
				if (It->Summoner == Player && It->TypeName == TEXT("Husk") && !UCataclysmSkillEffects::IsDead(*It))
				{
					Found.Add(*It);
				}
			}
			return Found;
		}

		void Strike() const { UCataclysmSkillEffects::ApplyDirectDamage(Killer, Player, ThirdVowKillingBlow); }

		void Tick() const
		{
			FCataclysmHitDelivery AsATick;
			AsATick.bIsDamageOverTime = true;
			UCataclysmSkillEffects::ApplyDirectDamage(Killer, Player, ThirdVowKillingBlow, AsATick);
		}

		float Read(const FGameplayAttribute& Attribute) const { return System->GetNumericAttribute(Attribute); }
		bool IsDead() const { return UCataclysmSkillEffects::IsDead(Player); }

		ACataclysmPlayerState* State = nullptr;
		APlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmDungeonGameMode* Dungeon = nullptr;
		ACataclysmEnemyCharacter* Killer = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** Pins the first direction Phylactery tries, until it goes out of scope. */
	struct FThirdVowPinnedDirection
	{
		explicit FThirdVowPinnedDirection(float Degrees)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.PhylacteryDegrees")))
		{
			if (Variable)
			{
				Was = Variable->GetFloat();
				Variable->Set(Degrees, ECVF_SetByConsole);
			}
		}
		~FThirdVowPinnedDirection()
		{
			if (Variable)
			{
				Variable->Set(Was, ECVF_SetByConsole);
			}
		}
		IConsoleVariable* Variable = nullptr;
		float Was = -1.0f;
	};
}

#define CATACLYSM_THIRD_VOW_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * A killing blow at a full bar is answered and the player lives, with no Fervour spent. THE CONTROL: the same blow at
 * one Fervour below full kills, in its own world so nothing carries over.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowFullBarTest,
	"Cataclysm.ThirdVow.PhylacteryRevivesAKillingBlowOnlyAtAFullBar")
{
	using namespace CataclysmThirdVowTest;
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FThirdVowRig Short(World);
		if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Short.IsUsable()))
		{
			return false;
		}
		Short.WorkOutStats();
		Short.HoldFervour(99.0f);
		Short.HoldPhylactery();
		TestFalse(TEXT("control set-up: at 99 of 100 the bar is not full"), Short.System->FervourBarIsFull());
		Short.Strike();
		TestTrue(TEXT("control: one below a full bar, the blow kills"), Short.IsDead());
		TestEqual(TEXT("control: and nothing was kept"), Short.Dungeon->PhylacteryMaximumsLessPercentNow(), 0.0f);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowRig Full(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Full.IsUsable()))
	{
		return false;
	}
	Full.WorkOutStats();
	Full.HoldFervour(100.0f);
	Full.HoldPhylactery();
	TestTrue(TEXT("set-up: the bar is full"), Full.System->FervourBarIsFull());
	Full.Strike();
	TestFalse(TEXT("at a full bar the blow does not kill"), Full.IsDead());
	TestTrue(TEXT("and the player has health"), Full.Read(Vital::GetHealthAttribute()) > 0.0f);
	TestEqual(TEXT("and the dungeon keeps the halving"), Full.Dungeon->PhylacteryMaximumsLessPercentNow(),
			  ThirdVowLessPercent, 0.001f);
	TestEqual(TEXT("and no Fervour was spent"), Full.Read(FResource::GetClassResourceAttribute()), 100.0f, 0.001f);
	return true;
}

/**
 * Once per dungeon. THE CONTROL IS THE FIRST BLOW, which is answered; the second, at a full bar again, kills.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowOnceTest,
	"Cataclysm.ThirdVow.ASecondKillingBlowInTheSameDungeonKills")
{
	using namespace CataclysmThirdVowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowRig Rig(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
	{
		return false;
	}
	Rig.WorkOutStats();
	Rig.HoldFervour(100.0f);
	Rig.HoldPhylactery();
	Rig.Strike();
	TestFalse(TEXT("control: the first blow is answered"), Rig.IsDead());

	Rig.HoldFervour(100.0f);
	Rig.HoldPhylactery();
	TestTrue(TEXT("set-up: the bar is full again and the stat still held"), Rig.System->FervourBarIsFull());
	Rig.Strike();
	TestTrue(TEXT("the second blow in the same dungeon kills"), Rig.IsDead());
	return true;
}

/**
 * The three maxima are halved and each pool is full at its new maximum (J1); a floor's start keeps the halving, and
 * leaving the dungeon gives the maxima back. THE CONTROL is the maxima worked out before the revival, the same way.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowMaximumsTest,
	"Cataclysm.ThirdVow.TheMaximumsAreHalvedForTheRestOfTheDungeonAndWholeAfterIt")
{
	using namespace CataclysmThirdVowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowRig Rig(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
	{
		return false;
	}
	Rig.WorkOutStats();
	const float WholeHealth = Rig.Read(Vital::GetMaxHealthAttribute());
	const float WholeShield = Rig.Read(Vital::GetMaxEnergyShieldAttribute());
	const float WholeMana = Rig.Read(Vital::GetMaxManaAttribute());
	if (!TestTrue(TEXT("set-up: the player has maximum health and mana to halve"), WholeHealth > 0.0f && WholeMana > 0.0f))
	{
		return false;
	}
	Rig.HoldFervour(100.0f);
	Rig.HoldPhylactery();
	Rig.Strike();
	if (!TestFalse(TEXT("set-up: the blow was answered"), Rig.IsDead()))
	{
		return false;
	}

	const float Share = 1.0f - ThirdVowLessPercent / 100.0f;
	TestEqual(TEXT("maximum health is half"), Rig.Read(Vital::GetMaxHealthAttribute()), WholeHealth * Share, 0.01f);
	TestEqual(TEXT("maximum energy shield is half"), Rig.Read(Vital::GetMaxEnergyShieldAttribute()),
			  WholeShield * Share, 0.01f);
	TestEqual(TEXT("maximum mana is half"), Rig.Read(Vital::GetMaxManaAttribute()), WholeMana * Share, 0.01f);
	TestEqual(TEXT("health is full at the new maximum"), Rig.Read(Vital::GetHealthAttribute()),
			  Rig.Read(Vital::GetMaxHealthAttribute()), 0.01f);
	TestEqual(TEXT("energy shield is full at the new maximum"), Rig.Read(Vital::GetEnergyShieldAttribute()),
			  Rig.Read(Vital::GetMaxEnergyShieldAttribute()), 0.01f);
	TestEqual(TEXT("mana is full at the new maximum"), Rig.Read(Vital::GetManaAttribute()),
			  Rig.Read(Vital::GetMaxManaAttribute()), 0.01f);

	Rig.WorkOutStats();
	TestEqual(TEXT("the next floor's start keeps maximum health half"), Rig.Read(Vital::GetMaxHealthAttribute()),
			  WholeHealth * Share, 0.01f);

	Rig.Dungeon->LeaveEmpireDungeon();
	TestEqual(TEXT("leaving the dungeon clears the halving"), Rig.Dungeon->PhylacteryMaximumsLessPercentNow(), 0.0f);
	Rig.WorkOutStats();
	TestEqual(TEXT("and the next dungeon's maximum health is whole"), Rig.Read(Vital::GetMaxHealthAttribute()),
			  WholeHealth, 0.01f);
	return true;
}

/**
 * A damage over time tick that would kill is answered too (J2 A): "if you would be killed" names no kind of damage,
 * where the five hit-only saves say "a single hit". THE CONTROL: the same tick one below a full bar kills.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowTickTest,
	"Cataclysm.ThirdVow.ATickThatWouldKillIsAnsweredLikeAHit")
{
	using namespace CataclysmThirdVowTest;
	for (const float Held : {99.0f, 100.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FThirdVowRig Rig(World);
		if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
		{
			return false;
		}
		Rig.WorkOutStats();
		Rig.HoldFervour(Held);
		Rig.HoldPhylactery();
		Rig.Tick();
		if (Held < 100.0f)
		{
			TestTrue(TEXT("control: one below a full bar, the tick kills"), Rig.IsDead());
		}
		else
		{
			TestFalse(TEXT("at a full bar the tick does not kill"), Rig.IsDead());
			TestEqual(TEXT("and the dungeon keeps the halving"), Rig.Dungeon->PhylacteryMaximumsLessPercentNow(),
					  ThirdVowLessPercent, 0.001f);
		}
	}
	return true;
}

/**
 * The revived player stands 6 metres from where it fell (J3 A): with the first direction pinned and no navigation in
 * a test world, the exact point in that direction. And a save keeps the halving: the walk carries it, and a dungeon
 * that restores the walk has it. THE CONTROL: a dungeon nobody was revived in saves nought.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowMoveAndSaveTest,
	"Cataclysm.ThirdVow.TheRevivedPlayerStandsSixMetresAwayAndASaveKeepsTheHalving")
{
	using namespace CataclysmThirdVowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowPinnedDirection Pinned(90.0f);
	if (!TestNotNull(TEXT("set-up: Cataclysm.PhylacteryDegrees exists"), Pinned.Variable))
	{
		return false;
	}
	const FThirdVowRig Rig(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
	{
		return false;
	}
	TestEqual(TEXT("control: a dungeon nobody was revived in saves nought"),
			  Rig.Dungeon->WalkStateNow().PhylacteryMaximumsLessPercent, 0.0f);
	Rig.WorkOutStats();
	Rig.HoldFervour(100.0f);
	Rig.HoldPhylactery();
	const FVector Fell = Rig.Player->GetActorLocation();
	Rig.Strike();
	if (!TestFalse(TEXT("set-up: the blow was answered"), Rig.IsDead()))
	{
		return false;
	}
	const FVector Stands = Rig.Player->GetActorLocation();
	TestEqual(TEXT("the player stands 6 metres from where it fell"), static_cast<float>(FVector::Dist2D(Fell, Stands)),
			  ACataclysmDungeonGameMode::PhylacteryMoveMetres * 100.0f, 1.0f);
	TestEqual(TEXT("in the pinned direction, 90 degrees: along Y"), static_cast<float>(Stands.Y - Fell.Y),
			  ACataclysmDungeonGameMode::PhylacteryMoveMetres * 100.0f, 1.0f);

	const FCataclysmSavedWalk Walk = Rig.Dungeon->WalkStateNow();
	TestEqual(TEXT("the walk saves the halving"), Walk.PhylacteryMaximumsLessPercent, ThirdVowLessPercent, 0.001f);
	ACataclysmDungeonGameMode* Loaded = World->SpawnActor<ACataclysmDungeonGameMode>();
	if (TestNotNull(TEXT("set-up: a second dungeon game mode, as after a load"), Loaded))
	{
		Loaded->RestoreWalkState(Walk);
		TestEqual(TEXT("and a load restores it"), Loaded->PhylacteryMaximumsLessPercentNow(), ThirdVowLessPercent,
				  0.001f);
	}
	return true;
}

/**
 * THE PLAYER DID NOT CHOOSE THE MOVE, so it never takes them out of a 1 On 1 arena they are inside, ruled by the
 * coordinating session on 2026-12-21; and the revival is never refused for it. The first direction is pinned along Y, and
 * each case is a world of its own, since a dungeon revives once. THE CONTROL: with no arena the player stands 6 metres
 * along Y. With an arena of 8 metres round a point 4 metres against Y, that place and the next, an eighth of the way round,
 * are 10 and 9.3 metres from its centre, and the third, 6 metres against X, is 7.2: the player stands there. With one of 5
 * metres round the player every place is outside: the player is revived where it fell.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowArenaTest,
	"Cataclysm.ThirdVow.TheRevivedPlayerIsNeverPutOutsideTheArenaThatHoldsThem")
{
	using namespace CataclysmThirdVowTest;
	const FThirdVowPinnedDirection Pinned(90.0f);
	if (!TestNotNull(TEXT("set-up: Cataclysm.PhylacteryDegrees exists"), Pinned.Variable))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* What;
		FVector ArenaAt;
		float ArenaMetres;
		FVector StandsAt;
	};
	const FCase Cases[] = {
		{TEXT("control: with no arena, 6 metres in the first direction"), FVector::ZeroVector, 0.0f, FVector(0.0, 600.0, 0.0)},
		{TEXT("**in the first direction whose place is inside the arena**"), FVector(0.0, -400.0, 0.0), 8.0f,
		 FVector(-600.0, 0.0, 0.0)},
		{TEXT("**and with every place outside it, where the player fell**"), FVector::ZeroVector, 5.0f, FVector::ZeroVector}};
	for (const FCase& Case : Cases)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FThirdVowRig Rig(World);
		if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
		{
			return false;
		}
		if (Case.ArenaMetres > 0.0f
			&& !TestNotNull(TEXT("set-up: the arena"), ACataclysmOneOnOneArena::Raise(Rig.Killer, Rig.Player, Case.ArenaAt,
																				  Case.ArenaMetres * 100.0f)))
		{
			return false;
		}
		Rig.WorkOutStats();
		Rig.HoldFervour(100.0f);
		Rig.HoldPhylactery();
		const FVector Fell = Rig.Player->GetActorLocation();
		Rig.Strike();
		TestFalse(TEXT("the player is revived"), Rig.IsDead());
		const FVector Went = Rig.Player->GetActorLocation() - Fell;
		AddInfo(FString::Printf(TEXT("PHYLACTERY: %s: it went %s"), Case.What, *Went.ToCompactString()));
		TestEqual(Case.What, static_cast<float>(FVector::Dist2D(Went, Case.StandsAt)), 0.0f, 1.0f);
	}
	return true;
}

/**
 * The real row: the Third Vow's first option is one row of `revive_at_full_fervour_maximums_less_percent` at 50.
 * PASSES AFTER THE WORKBOOK STEP, which writes it in place of slice C3c's `fervour_lethal_save_every_seconds` 60.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowRowTest,
	"Cataclysm.ThirdVow.PhylacterysRowIsTheThirdVowsFirstOptionAtFifty")
{
	using namespace CataclysmThirdVowTest;
	const UDataTable* Effects = UCataclysmPassiveTree::LoadEffectTable();
	if (!TestNotNull(TEXT("set-up: the passive effects table"), Effects))
	{
		return false;
	}
	int32 Found = 0;
	int32 OptionOne = 0;
	for (const FCataclysmPassiveEffectRow* Row :
		 UCataclysmPassiveTree::EffectsFor(Effects, FName(TEXT("SoulCollector_capstone_100"))))
	{
		OptionOne += Row->Option == 1 ? 1 : 0;
		if (Row->Stat == FString(UCataclysmAbilitySystemComponent::PhylacteryStat))
		{
			++Found;
			TestEqual(TEXT("Phylactery is the first option"), Row->Option, 1);
			TestEqual(TEXT("at 50"), Row->ValuePerPoint, ThirdVowLessPercent, 0.001f);
		}
		TestFalse(TEXT("the old save's row is gone"), Row->Stat == FString(TEXT("fervour_lethal_save_every_seconds")));
	}
	TestEqual(TEXT("Phylactery has one row"), Found, 1);
	TestEqual(TEXT("and it is the first option's only row"), OptionOne, 1);
	return true;
}

/**
 * Spent Souls Rise raises one husk for each whole 10 Fervour of a spend: 20 raises 2, then 25 raises 2 more and 9
 * none (the remainder dropped, J5). Each is a husk lasting 8 seconds, reserving 3 Fervour, within 2 m of the player.
 * THE CONTROL: the same spend of 20 before the stat is held raises none.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowSpentSoulsTest,
	"Cataclysm.ThirdVow.SpentSoulsRiseRaisesAHuskForEachWholeTenFervourOfASpend")
{
	using namespace CataclysmThirdVowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowRig Rig(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
	{
		return false;
	}
	Rig.WorkOutStats();
	Rig.HoldFervour(60.0f);
	Rig.System->NoteFervourSpent(20.0f);
	TestEqual(TEXT("control: with no husks_per_ten_fervour_spent a spend of 20 raises none"), Rig.Husks().Num(), 0);

	Rig.Hold(UCataclysmAbilitySystemComponent::HusksPerTenFervourSpentStat, 1.0f);
	Rig.System->NoteFervourSpent(20.0f);
	const TArray<ACataclysmMinion*> Two = Rig.Husks();
	if (!TestEqual(TEXT("a spend of 20 raises two. If none, DT_WeaponSkills or DT_MinionTypes is older than the CSV"),
				   Two.Num(), 2))
	{
		return false;
	}
	for (const ACataclysmMinion* Husk : Two)
	{
		TestEqual(TEXT("each lasts 8 seconds after it has risen"), Husk->GetLifeSpan(),
				  UCataclysmAbilitySystemComponent::SpentSoulsRiseHuskSeconds
					  + ACataclysmMinion::SecondsToRise(TEXT("Husk"), /*bRaisedByARule=*/true), 0.01f);
		TestEqual(TEXT("each reserves 3 Fervour"), Husk->ReservedFervourInAll(), 3.0f, 0.001f);
		TestTrue(TEXT("each stands within 2 m of the player"),
				 FVector::Dist2D(Husk->GetActorLocation(), Rig.Player->GetActorLocation())
					 <= UCataclysmAbilitySystemComponent::SpentSoulsRiseWithinCm);
	}
	Rig.System->NoteFervourSpent(25.0f);
	TestEqual(TEXT("a spend of 25 raises two more: the 5 left over is dropped"), Rig.Husks().Num(), 4);
	Rig.System->NoteFervourSpent(9.0f);
	TestEqual(TEXT("and a spend of 9 raises none"), Rig.Husks().Num(), 4);
	return true;
}

/**
 * A husk rises behind a creature and short of a wall. The node names no creature in the way (ruled 2026-12-23): sixteen
 * husks, two for each of eight spends in random directions, all rise 1.5 m out with creatures standing all round. THE
 * CONTROL: with a wall 1 m away on one side instead, some rise nearer.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowHusksPastCreaturesTest,
	"Cataclysm.ThirdVow.SpentSoulsRaisesHusksBehindACreatureAndShortOfAWall")
{
	using namespace CataclysmThirdVowTest;
	for (const bool bWall : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const FThirdVowRig Rig(World);
		if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
		{
			return false;
		}
		Rig.WorkOutStats();
		Rig.HoldFervour(100.0f);
		Rig.Hold(UCataclysmAbilitySystemComponent::HusksPerTenFervourSpentStat, 1.0f);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (bWall)
		{
			AActor* Wall = World->SpawnActor<AActor>();
			UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
			Solid->InitBoxExtent(FVector(20.0f, 500.0f, 200.0f));
			Solid->SetCollisionProfileName(TEXT("BlockAll"));
			Wall->SetRootComponent(Solid);
			Solid->RegisterComponent();
			Wall->SetActorLocation(FVector(120.0f, 0.0f, 0.0f));
		}
		else
		{
			// EIGHT OF THEM 75 CM AWAY, 57 cm apart and each wider than that, so every direction meets one. Not so far out that
			// one stands where a husk is to rise.
			for (int32 Each = 0; Each < 8; ++Each)
			{
				World->SpawnActor<ACataclysmEnemyCharacter>(
					FRotator(0.0f, 45.0f * Each, 0.0f).RotateVector(FVector(75.0f, 0.0f, 0.0f)), FRotator::ZeroRotator, Params);
			}
		}

		int32 Nearer = 0;
		int32 Rose = 0;
		// FORTY AT ONCE RAISES FOUR, 90 DEGREES APART, and the wall is met within 48 degrees of straight ahead, so one of each
		// four is always cut short, whichever way the first one goes. Two at once could both miss it.
		for (int32 Spend = 0; Spend < 4; ++Spend)
		{
			Rig.System->NoteFervourSpent(40.0f);
		}
		for (const ACataclysmMinion* Husk : Rig.Husks())
		{
			++Rose;
			Nearer += FVector::Dist2D(Husk->GetActorLocation(), Rig.Player->GetActorLocation()) < 140.0 ? 1 : 0;
		}
		TestTrue(TEXT("set-up: at least ten husks rose"), Rose >= 10);
		if (bWall)
		{
			TestTrue(TEXT("CONTROL: a wall a metre away makes some rise nearer"), Nearer > 0);
		}
		else
		{
			TestEqual(TEXT("with creatures all round none rises nearer"), Nearer, 0);
		}
	}
	return true;
}

/**
 * A reserve is not a spend: a spend noted as not taken from the pool, as Bound Offering's share of a reserve is,
 * raises none. THE CONTROL: the same 20 taken from the pool raises two.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowReserveTest,
	"Cataclysm.ThirdVow.SpentSoulsRiseRaisesNoneForFervourNotTakenFromThePool")
{
	using namespace CataclysmThirdVowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowRig Rig(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
	{
		return false;
	}
	Rig.WorkOutStats();
	Rig.HoldFervour(60.0f);
	Rig.Hold(UCataclysmAbilitySystemComponent::HusksPerTenFervourSpentStat, 1.0f);
	Rig.System->NoteFervourSpent(20.0f, nullptr, /*bTakenFromThePool=*/false);
	TestEqual(TEXT("20 counted as spent but not taken from the pool raises none"), Rig.Husks().Num(), 0);
	Rig.System->NoteFervourSpent(20.0f);
	TestEqual(TEXT("control: the same 20 taken from the pool raises two"), Rig.Husks().Num(), 2);
	return true;
}

/**
 * No husk rises without room in the pool for its reserve: with a bar of 5, a spend of 20 raises one of its two, whose
 * 3 leaves no room for the second. THE CONTROL is the first, which rose.
 */
CATACLYSM_THIRD_VOW_TEST(FCataclysmThirdVowRoomTest,
	"Cataclysm.ThirdVow.SpentSoulsRiseRaisesNoHuskThePoolHasNoRoomToReserve")
{
	using namespace CataclysmThirdVowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FThirdVowRig Rig(World);
	if (!TestTrue(TEXT("set-up: a possessed player, a dungeon and a creature"), Rig.IsUsable()))
	{
		return false;
	}
	Rig.WorkOutStats();
	Rig.System->SetNumericAttributeBase(FResource::GetMaxClassResourceAttribute(), 5.0f);
	Rig.System->SetNumericAttributeBase(FResource::GetClassResourceAttribute(), 0.0f);
	Rig.Hold(UCataclysmAbilitySystemComponent::HusksPerTenFervourSpentStat, 1.0f);
	Rig.System->NoteFervourSpent(20.0f);
	TestEqual(TEXT("with a bar of 5, one of the two rises: control, the first had room"), Rig.Husks().Num(), 1);
	TestEqual(TEXT("and 3 is reserved, leaving no room for a second 3"),
			  UCataclysmCommand::ReservedFervourOf(Rig.Player), 3.0f, 0.001f);
	return true;
}

#undef CATACLYSM_THIRD_VOW_TEST

#endif // WITH_AUTOMATION_TESTS
