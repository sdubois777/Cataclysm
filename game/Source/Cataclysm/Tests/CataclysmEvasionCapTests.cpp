// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCharacterSheetLayout.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * EVASION IS HARD CAPPED AT 60%, FOR PLAYERS AND CREATURES ALIKE, AFTER OVERWHELM.
 *
 * Reported and ruled by the project owner on 2026-12-16: "evasion is already hard capped... or it should be". The
 * design's cap table said 60%, soft; nothing in the game applied it, so gear could take a character past 90. The cap
 * is applied where the hit is rolled (`UCataclysmDamageCalculation::EvasionChanceMet`), after Overwhelm is subtracted,
 * as resistance's 70% is applied after penetration: evasion held above 60 absorbs Overwhelm, and no blow meets a
 * chance above 60. An area hit that a worn row lets evasion reach (Ever Moving) meets its share of the capped figure.
 *
 * Every roll here is passed in or pinned, so nothing depends on a draw. Each figure is either side of the cap by a
 * tenth: 59.9 under it, 60.1 over it.
 */

#define CATACLYSM_EVASION_CAP_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

namespace CataclysmEvasionCapTest
{
	constexpr float UnderTheCap = 59.9f;
	constexpr float OverTheCap = 60.1f;

	/** Whether `Hit` on `Defender` is evaded on `Roll`, through `Resolve`, with block and critical strike ruled out. */
	bool Evaded(const UAbilitySystemComponent* Defender, const FCataclysmIncomingHit& Hit, float Roll)
	{
		return UCataclysmDamageCalculation::Resolve(Hit, Defender, /*Tier=*/1, Roll, /*BlockRoll=*/100.0f,
													/*CritRoll=*/100.0f)
			.bEvaded;
	}

	/**
	 * A player character possessed by a controller that has a player state, and so holding an ability system: a
	 * player's ability system is on its player state, and a player spawned alone has none. The same set-up as
	 * `FBossFloorPlayer` in CataclysmBossFloorTests.cpp. Answers null if any part of it could not be spawned.
	 */
	ACataclysmPlayerCharacter* SpawnPossessedPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Player =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!State || !Controller || !Player)
		{
			return nullptr;
		}
		Controller->SetPlayerState(State);
		Controller->Possess(Player);
		return Player;
	}

	/** A direct blow of 100. */
	FCataclysmIncomingHit DirectBlow(float Overwhelm = 0.0f)
	{
		FCataclysmIncomingHit Hit;
		Hit.Damage = 100.0f;
		Hit.OverwhelmPoints = Overwhelm;
		return Hit;
	}

	/**
	 * Sets the evasion a blow asks `System` for, and returns that figure for the test to check.
	 *
	 * THE ATTRIBUTE AND THE BASE OF THE CHARACTER'S OWN EVASION INPUTS. The evasion step reads `StatForSkill("evasion")`,
	 * and a player holds stat inputs for evasion, so for a player the attribute alone is not read. The same as
	 * `SetEvasion` in CataclysmBossFloorTests.cpp and `SetPlayerEvasion` in CataclysmDungeonModifierEffectsTests.cpp.
	 */
	float SetEvasion(UAbilitySystemComponent* Abilities, float Evasion)
	{
		UCataclysmAbilitySystemComponent* System = Cast<UCataclysmAbilitySystemComponent>(Abilities);
		Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), Evasion);
		if (!System)
		{
			return Evasion;
		}
		if (const FCataclysmStatInputs* Inputs = System->GetStatInputs(FName(TEXT("evasion"))))
		{
			const_cast<FCataclysmStatInputs*>(Inputs)->Base = Evasion;
		}
		return System->StatForSkill(FName(TEXT("evasion")), FGameplayTagContainer(),
									System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetEvasionAttribute()));
	}
}

CATACLYSM_EVASION_CAP_TEST(FCataclysmEvasionCapNinetyTest,
	"Cataclysm.EvasionCap.NinetyEvasionEvadesARollOf59Point9AndNotOf60Point1")
{
	using namespace CataclysmEvasionCapTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = SpawnPossessedPlayer(World);
	UAbilitySystemComponent* System = Player ? Player->GetAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with an ability system"), System))
	{
		return false;
	}

	const float AskedFifty = SetEvasion(System, 50.0f);
	const bool bFiftyUnder = Evaded(System, DirectBlow(), 49.9f);
	const bool bFiftyOver = Evaded(System, DirectBlow(), 50.1f);
	const float AskedNinety = SetEvasion(System, 90.0f);
	const bool bNinetyUnder = Evaded(System, DirectBlow(), UnderTheCap);
	const bool bNinetyOver = Evaded(System, DirectBlow(), OverTheCap);
	const bool bNinetyAtEightyNine = Evaded(System, DirectBlow(), 89.9f);
	AddInfo(FString::Printf(TEXT("EVASION CAP: 50 evasion evades 49.9 %d, 50.1 %d; 90 evasion evades 59.9 %d, 60.1 %d, "
								 "89.9 %d; EvasionChanceMet(90, 0) = %.2f"),
							bFiftyUnder, bFiftyOver, bNinetyUnder, bNinetyOver, bNinetyAtEightyNine,
							UCataclysmDamageCalculation::EvasionChanceMet(90.0f, 0.0f)));

	TestEqual(TEXT("set-up: a blow asks the player for 50 evasion"), AskedFifty, 50.0f);
	TestEqual(TEXT("set-up: then for 90, above the cap"), AskedNinety, 90.0f);
	TestTrue(TEXT("CONTROL: below the cap the chance is the evasion held: 50 evades 49.9"), bFiftyUnder);
	TestFalse(TEXT("CONTROL: and does not evade 50.1"), bFiftyOver);
	TestTrue(TEXT("90 evasion evades a roll of 59.9"), bNinetyUnder);
	TestFalse(TEXT("**90 evasion does not evade a roll of 60.1: the chance met is the cap, 60**"), bNinetyOver);
	TestFalse(TEXT("**nor a roll of 89.9, which the uncapped 90 would have evaded**"), bNinetyAtEightyNine);
	TestEqual(TEXT("the chance met by 90 evasion with no Overwhelm is 60"),
			  UCataclysmDamageCalculation::EvasionChanceMet(90.0f, 0.0f), 60.0f);
	return true;
}

CATACLYSM_EVASION_CAP_TEST(FCataclysmEvasionCapOverwhelmTest,
	"Cataclysm.EvasionCap.EvasionAboveTheCapAbsorbsOverwhelm")
{
	using namespace CataclysmEvasionCapTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = SpawnPossessedPlayer(World);
	UAbilitySystemComponent* System = Player ? Player->GetAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with an ability system"), System))
	{
		return false;
	}

	// 100 LESS 30 IS 70, AND THE CAP TAKES IT TO 60: the cap is applied after the Overwhelm, so the 40 above it absorbed
	// all 30. Applied before, 60 less 30 would be 30 and a roll of 59.9 would land.
	const float AskedHundred = SetEvasion(System, 100.0f);
	const bool bHundredUnder = Evaded(System, DirectBlow(30.0f), UnderTheCap);
	const bool bHundredOver = Evaded(System, DirectBlow(30.0f), OverTheCap);
	// 80 LESS 30 IS 50, UNDER THE CAP, so the Overwhelm still bites once the held figure is near the cap.
	const float AskedEighty = SetEvasion(System, 80.0f);
	const bool bEightyUnder = Evaded(System, DirectBlow(30.0f), 49.9f);
	const bool bEightyOver = Evaded(System, DirectBlow(30.0f), 50.1f);
	AddInfo(FString::Printf(TEXT("EVASION CAP AND OVERWHELM 30: 100 evasion evades 59.9 %d, 60.1 %d; 80 evasion evades "
								 "49.9 %d, 50.1 %d"),
							bHundredUnder, bHundredOver, bEightyUnder, bEightyOver));

	TestEqual(TEXT("set-up: a blow asks the player for 100 evasion"), AskedHundred, 100.0f);
	TestEqual(TEXT("set-up: then for 80"), AskedEighty, 80.0f);
	TestTrue(TEXT("**100 evasion less 30 Overwhelm still evades a roll of 59.9: the over-cap absorbed it**"),
			 bHundredUnder);
	TestFalse(TEXT("**and does not evade 60.1: 70 is capped to 60**"), bHundredOver);
	TestTrue(TEXT("CONTROL: 80 evasion less 30 is 50, which evades 49.9"), bEightyUnder);
	TestFalse(TEXT("CONTROL: and not 50.1"), bEightyOver);
	TestEqual(TEXT("EvasionChanceMet(100, 30) is 60"), UCataclysmDamageCalculation::EvasionChanceMet(100.0f, 30.0f),
			  60.0f);
	TestEqual(TEXT("EvasionChanceMet(20, 30) is held at nought"),
			  UCataclysmDamageCalculation::EvasionChanceMet(20.0f, 30.0f), 0.0f);
	return true;
}

CATACLYSM_EVASION_CAP_TEST(FCataclysmEvasionCapAreaTest,
	"Cataclysm.EvasionCap.AnAreaHitMeetsHalfTheCappedChance")
{
	using namespace CataclysmEvasionCapTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Creature =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	UCataclysmAbilitySystemComponent* System =
		Creature ? Cast<UCataclysmAbilitySystemComponent>(Creature->GetAbilitySystemComponent()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a creature with an ability system"), System))
	{
		return false;
	}

	// EVER MOVING'S SHARE, 50, AS A LINE WITH NO CONDITION. The shipped row is asked only while moving, and
	// `Cataclysm.ShadowVows.EverMovingEvadesAreaDamageAtItsShareOfTheChanceOnlyWhileMoving` tests that condition; this
	// test is about the figure the share multiplies, so it holds the share without one. The creature's own evasion line,
	// if it has one, is kept.
	TMap<FName, FCataclysmStatInputs> Lines;
	if (const FCataclysmStatInputs* Evasion = System->GetStatInputs(FName(TEXT("evasion"))))
	{
		Lines.Add(FName(TEXT("evasion")), *Evasion);
	}
	FCataclysmStatInputs Share;
	Share.Base = 50.0f;
	Lines.Add(FName(UCataclysmDamageCalculation::EvasionAgainstAreaPercentStat), Share);
	System->SetStatInputs(MoveTemp(Lines));
	SetEvasion(System, 90.0f);

	FCataclysmIncomingHit Area = DirectBlow();
	Area.bIsArea = true;
	const bool bAreaUnder = Evaded(System, Area, 29.9f);
	const bool bAreaOver = Evaded(System, Area, 30.1f);
	const bool bDirectUnder = Evaded(System, DirectBlow(), UnderTheCap);
	const float Held = System->StatForSkill(FName(TEXT("evasion")), FGameplayTagContainer(),
											System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetEvasionAttribute()),
											/*SkillHealthCostPercent=*/-1.0f, FCataclysmBlowContext());
	AddInfo(FString::Printf(TEXT("EVASION CAP, AREA: held %.1f, share 50; an area hit on 29.9 evaded %d, on 30.1 %d; a "
								 "direct hit on 59.9 %d"),
							Held, bAreaUnder, bAreaOver, bDirectUnder));

	TestEqual(TEXT("set-up: the evasion a blow asks for is 90"), Held, 90.0f);
	TestTrue(TEXT("an area hit is evaded on 29.9, under half of the capped 60"), bAreaUnder);
	TestFalse(TEXT("**and lands on 30.1: half of 60, not half of 90, which is 45**"), bAreaOver);
	TestTrue(TEXT("CONTROL: a direct hit meets the whole capped chance, so 59.9 is evaded"), bDirectUnder);
	return true;
}

CATACLYSM_EVASION_CAP_TEST(FCataclysmEvasionCapInPlayTest,
	"Cataclysm.EvasionCap.ACreatureIsCappedTheSameWayInPlay")
{
	using namespace CataclysmEvasionCapTest;

	// THROUGH PLAY, NOT THROUGH `Resolve` DIRECTLY: a creature's swing goes `ApplyHit` -> the gameplay effect -> the
	// vital attribute set, which is where the roll is drawn, so `Cataclysm.EvasionRoll` is what pins it there. This test
	// is also what proves that console variable reaches play: were it not passed, ten blows on 60.1 would all land only
	// about 0.4 to the tenth of the time, and the one on 59.9 would be evaded only 60% of the time.
	IConsoleVariable* Pin = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.EvasionRoll"));
	if (!TestNotNull(TEXT("set-up: the console variable Cataclysm.EvasionRoll exists"), Pin))
	{
		return false;
	}
	TestEqual(TEXT("set-up: it rolls at random unless pinned (-1)"), Pin->GetFloat(), -1.0f);

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Attacker =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Defender =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(200.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: an attacker"), Attacker) || !TestNotNull(TEXT("set-up: a defender"), Defender))
	{
		return false;
	}
	Defender->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Defender->SetHealth(100000.0f);
	UAbilitySystemComponent* Offence = Attacker->GetAbilitySystemComponent();
	UCataclysmAbilitySystemComponent* Defence =
		Cast<UCataclysmAbilitySystemComponent>(Defender->GetAbilitySystemComponent());
	if (!TestNotNull(TEXT("set-up: the attacker's ability system"), Offence)
		|| !TestNotNull(TEXT("set-up: the defender's ability system"), Defence))
	{
		return false;
	}
	Offence->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 1000.0f);
	Defence->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
	const float Asked = SetEvasion(Defence, 90.0f);
	TestEqual(TEXT("set-up: a blow asks the defender for 90 evasion"), Asked, 90.0f);

	const auto Health = [Defence]
	{
		return Defence->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	};

	int32 ReachedOver = 0;
	int32 LandedOver = 0;
	{
		const CataclysmTestWorld::FScopedEvasionRoll Over(OverTheCap);
		for (int32 Blow = 0; Blow < 10; ++Blow)
		{
			const uint32 Stamp = Defence->GetResolvedHitStamp();
			const float Before = Health();
			Attacker->AttackTarget(Defender);
			ReachedOver += Defence->GetResolvedHitStamp() != Stamp ? 1 : 0;
			LandedOver += !Defence->GetLastResolvedHit().bEvaded && Health() < Before ? 1 : 0;
		}
	}
	const float AfterOverScope = Pin->GetFloat();

	bool bReachedUnder = false;
	bool bEvadedUnder = false;
	bool bHealthKeptUnder = false;
	{
		const CataclysmTestWorld::FScopedEvasionRoll Under(UnderTheCap);
		const uint32 Stamp = Defence->GetResolvedHitStamp();
		const float Before = Health();
		Attacker->AttackTarget(Defender);
		bReachedUnder = Defence->GetResolvedHitStamp() != Stamp;
		bEvadedUnder = Defence->GetLastResolvedHit().bEvaded;
		bHealthKeptUnder = Health() == Before;
	}
	AddInfo(FString::Printf(TEXT("EVASION CAP IN PLAY: 90 evasion; on 60.1, %d of 10 blows reached the pipeline and %d "
								 "landed; on 59.9 the blow reached it %d and was evaded %d; the pin read %.1f after its scope"),
							ReachedOver, LandedOver, bReachedUnder, bEvadedUnder, AfterOverScope));

	TestEqual(TEXT("set-up: every blow on 60.1 reached the pipeline"), ReachedOver, 10);
	TestEqual(TEXT("**on 60.1, all ten blows land on a creature holding 90 evasion: its chance is capped at 60**"),
			  LandedOver, 10);
	TestTrue(TEXT("set-up: the blow on 59.9 reached the pipeline"), bReachedUnder);
	TestTrue(TEXT("CONTROL: on 59.9 the blow is evaded"), bEvadedUnder);
	TestTrue(TEXT("CONTROL: and takes no health"), bHealthKeptUnder);
	TestEqual(TEXT("the pin put back what it found when its scope ended"), AfterOverScope, -1.0f);
	TestEqual(TEXT("and again after the second scope"), Pin->GetFloat(), -1.0f);
	return true;
}

CATACLYSM_EVASION_CAP_TEST(FCataclysmEvasionCapSheetTest,
	"Cataclysm.EvasionCap.TheSheetShowsTheHeldFigureAndTheChanceAHitMeets")
{
	using namespace CataclysmEvasionCapTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmPlayerCharacter* Player = SpawnPossessedPlayer(World);
	UAbilitySystemComponent* System = Player ? Player->GetAbilitySystemComponent() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with an ability system"), System))
	{
		return false;
	}

	// THE SHAPE OF THE RESISTANCE LINES: the held figure as the value, the figure a hit meets in the note.
	const auto Expected = [](float Met)
	{
		return FString::Printf(TEXT("A direct hit is evaded %s of the time; the cap is %s. Area damage lands unless a "
									"worn row says otherwise."),
							   *UCataclysmCharacterSheetLayout::Percent(Met),
							   *UCataclysmCharacterSheetLayout::Percent(60.0f));
	};

	TestEqual(TEXT("set-up: a blow asks the player for 85 evasion"), SetEvasion(System, 85.0f), 85.0f);
	const FCataclysmStatLine Over = UCataclysmCharacterSheetLayout::LineFor(TEXT("evasion"), System, 1);
	SetEvasion(System, 40.0f);
	const FCataclysmStatLine Under = UCataclysmCharacterSheetLayout::LineFor(TEXT("evasion"), System, 1);
	AddInfo(FString::Printf(TEXT("EVASION CAP SHEET: [%s] and [%s]"), *Over.AsLine(), *Under.AsLine()));

	TestEqual(TEXT("85 held: the value is the held figure"), Over.Value, UCataclysmCharacterSheetLayout::Percent(85.0f));
	TestEqual(TEXT("**85 held: the note gives the chance a hit meets, 60, and the cap**"), Over.Note, Expected(60.0f));
	TestEqual(TEXT("CONTROL: 40 held: the value is 40"), Under.Value, UCataclysmCharacterSheetLayout::Percent(40.0f));
	TestEqual(TEXT("CONTROL: 40 held: a hit meets 40"), Under.Note, Expected(40.0f));
	return true;
}

#undef CATACLYSM_EVASION_CAP_TEST

#endif // WITH_AUTOMATION_TESTS
