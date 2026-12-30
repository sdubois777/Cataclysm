// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWarCunningLooks.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmKneel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * WHAT WAR'S DAGGER AND WHIP SHOW, AND WHAT THEIR SKILL ENCHANTMENTS CHANGE IN IT, 2026-12-24. How it looks is judged in pictures. HERE: that each skill, used
 * as in the game, asks for its look at the right moment, place and size, with its enchantment and without.
 */
namespace CataclysmWarCunningLooksTest
{
	using EMoment = ECataclysmVisualMoment;
	using EPart = ECataclysmMovementPart;
	using CataclysmWarLooksStage::FStage;
	constexpr float M = CataclysmWarLooksStage::M;

	const TCHAR* const SmokeBomb = TEXT("War_Dagger_Support");
	const TCHAR* const GutWire = TEXT("War_Dagger_Heavy");
	const TCHAR* const ThousandCuts = TEXT("War_Dagger_Ultimate");
	const TCHAR* const VanishingTrap = TEXT("War_Dagger_Movement");
	const TCHAR* const ProximityMine = TEXT("War_Dagger_Special");
	const TCHAR* const Entangle = TEXT("War_Whip_Support");
	const TCHAR* const FlayingLash = TEXT("War_Whip_Heavy");
	const TCHAR* const Whirlwind = TEXT("War_Whip_Ultimate");
	const TCHAR* const WhipSwing = TEXT("War_Whip_Movement");
	const TCHAR* const SnareLine = TEXT("War_Whip_Special");

	/** What was told to a look that is no effect, in order. */
	struct FTold
	{
		EMoment Moment;
		FCataclysmVisualPlace Place;
		TWeakObjectPtr<const AActor> On;
	};
	TArray<FTold> Told;

	/** Hears what is asked of these weapons' models and makes none. */
	const FCataclysmOtherLook Hears = {
		[](FName Row, TOptional<EMoment> Moment) { return FCataclysmWarCunningLooks::Look().Has(Row, Moment); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Heard")}; },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place) { Told.Add({Moment, Place, nullptr}); },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent* On) -> AActor*
		{
			Told.Add({Moment, Place, On ? On->GetOwner() : nullptr});
			return nullptr;
		},
		[](AActor&) { return false; }};

	TArray<FTold> ToldAt(EMoment Moment)
	{
		return Told.FilterByPredicate([Moment](const FTold& One) { return One.Moment == Moment; });
	}
}

#define CATACLYSM_WAR_CUNNING_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningFilesTest, "Cataclysm.WarCunningLooks.EverythingTheTenSkillsShowIsThereAndReadInAheadOfThem")
{
	using namespace CataclysmWarCunningLooksTest;
	TestTrue(TEXT("these weapons' models are one of the kinds the game asks"), FCataclysmOtherLook::All().Contains(&FCataclysmWarCunningLooks::Look()));
	int32 Files = 0;
	for (const TCHAR* const Row : {SmokeBomb, GutWire, ThousandCuts, VanishingTrap, ProximityMine, Entangle, FlayingLash, Whirlwind, WhipSwing, SnareLine,
								   TEXT("War_Dagger_Basic"), TEXT("War_Whip_Basic")})
	{
		TestTrue(*FString::Printf(TEXT("%s has a look of its own"), Row), FCataclysmSkillVisuals::HasOwn(FName(Row)));
		// THREE CUTS OF THE BASIC ATTACK COME OUT OF A PACK that is not in git, and a skill whose clips are not all here moves as every skill does.
		const FCataclysmSkillMovement* const Lacks = FCataclysmSkillMovements::Table().FindByPredicate([Row](const FCataclysmSkillMovement& One)
		{
			return FCString::Strcmp(One.SkillRow, Row) == 0 && FString(One.Path).StartsWith(TEXT("/Game/PlayerMovementsFromPacks/")) && !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(One.Path)));
		});
		if (Lacks)
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%s is not here, so the movement of %s is not looked at"), Lacks->Path, Row));
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("%s has a movement of its own"), Row), FCataclysmSkillMovements::HasOwn(FName(Row)));
		}
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf({FName(Row)});
		for (const FString& File : Ahead)
		{
			if (Lacks && File.StartsWith(TEXT("/Game/PlayerMovementsFromPacks/")))
			{
				// REPORTED ABOVE AS NOT LOOKED AT.
				continue;
			}
			++Files;
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
		}
		for (const FString& File : FCataclysmWarCunningLooks::Look().FilesOf(FName(Row)))
		{
			TestTrue(*(File + TEXT(" is read in ahead")), Ahead.Contains(File));
		}
	}
	TestTrue(*FString::Printf(TEXT("control: files were asked for (%d)"), Files), Files > 40);
	return true;
}

/** THE MODELS THEMSELVES, with nothing in place of them. */
CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningSmokeTornTest, "Cataclysm.WarCunningLooks.ABlowThatMissesTearsTheSmokeOfWhoeverStandsInIt")
{
	using namespace CataclysmWarCunningLooksTest;
	const FStage Scene(TEXT("Dagger"));
	const FCataclysmOtherLook& Look = FCataclysmWarCunningLooks::Look();
	const auto Seen = [&]()
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmModelLook> It(Scene.World); It; ++It)
		{
			Count += IsValid(*It) && !It->IsHidden() ? 1 : 0;
		}
		return Count;
	};
	const ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(2.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up"), Enemy))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: without smoke nothing is torn"), FCataclysmWarCunningLooks::TearTheSmoke(*Scene.Player, *Enemy));
	FCataclysmVisualPlace Place;
	Place.At = Place.Toward = Scene.Player->GetActorLocation();
	Place.RadiusCm = 5.0f * M;
	Place.Seconds = 0.24f;
	AActor* const Smoke = Look.Begin(*Scene.Player, FName(SmokeBomb), EMoment::LeftBehind, TEXT("War"), Place, nullptr);
	if (!TestNotNull(TEXT("the smoke is laid"), Smoke))
	{
		return false;
	}
	TestEqual(TEXT("**THE POT IS IN THE HAND** beside it"), Seen(), 2);
	TestFalse(TEXT("**SMOKE THAT IS NOT OUT YET IS NOT TORN**"), FCataclysmWarCunningLooks::TearTheSmoke(*Scene.Player, *Enemy));
	TestEqual(TEXT("and the pot is still in the hand"), Seen(), 2);
	Scene.Wait(0.6f);
	TestEqual(TEXT("and gone when it broke"), Seen(), 1);
	TestTrue(TEXT("**A MISSED BLOW TEARS IT**"), FCataclysmWarCunningLooks::TearTheSmoke(*Scene.Player, *Enemy));
	TestTrue(TEXT("the whole one is unseen"), Smoke->IsHidden());
	TestEqual(TEXT("**AND THE TORN ONE IS THERE IN ITS PLACE**"), Seen(), 1);
	TestFalse(TEXT("many misses at once are one hole"), FCataclysmWarCunningLooks::TearTheSmoke(*Scene.Player, *Enemy));
	Scene.Wait(FCataclysmWarCunningLooks::HoleEverySeconds + 0.1f);
	TestTrue(TEXT("a later one tears it again"), FCataclysmWarCunningLooks::TearTheSmoke(*Scene.Player, *Enemy));
	TestEqual(TEXT("and still one cloud is seen"), Seen(), 1);
	TestTrue(TEXT("it ends whole and torn together"), Look.End(*Smoke));
	Scene.Wait(1.0f);
	TestEqual(TEXT("then nothing is left"), Seen(), 0);
	return true;
}

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningSmokeTest, "Cataclysm.WarCunningLooks.TheSmokeRollsOutAsThePotBreaksAndThrownItIsThereAtOnce")
{
	using namespace CataclysmWarCunningLooksTest;
	for (const bool bThrown : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Dagger"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmSelfBuffSkill* const Bomb = Scene.Learn<UCataclysmSelfBuffSkill>(SmokeBomb);
		const FVector Aim(6.0f * M, 0.0f, 0.0f);
		const ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(bThrown ? Aim + FVector(2.0f * M, 0.0f, 0.0f) : FVector(2.0f * M, 0.0f, 0.0f));
		if (bThrown)
		{
			Scene.Wears({{TEXT("buff_ground_thrown_metres"), 10.0f}});
		}
		if (!TestTrue(TEXT("set-up"), Bomb && Enemy))
		{
			return false;
		}
		TestEqual(bThrown ? TEXT("**THE USER COMES UP OUT OF A CROUCH**") : TEXT("CONTROL: else the pot is smashed down"), static_cast<int32>(Bomb->BeginsWithMovement()),
				  static_cast<int32>(bThrown ? EPart::Otherwise : EPart::Start));
		if (!TestTrue(TEXT("set-up: Smoke Bomb is used"), Scene.Uses(Bomb, Aim)))
		{
			return false;
		}
		const TArray<FTold> Clouds = ToldAt(EMoment::LeftBehind);
		if (!TestEqual(TEXT("**ONE CLOUD**"), Clouds.Num(), 1))
		{
			return false;
		}
		TestEqual(TEXT("as wide as it slows"), Clouds[0].Place.RadiusCm, 5.0f * M, 1.0f);
		TestTrue(bThrown ? TEXT("**THROWN, IT IS THERE AT ONCE**") : TEXT("**IT WAITS FOR THE POT TO BREAK**"), (Clouds[0].Place.Seconds > 0.05f) != bThrown);
		TestEqual(TEXT("and so do the shards"), Scene.At(SmokeBomb, EMoment::Rupture).Num(), bThrown ? 1 : 0);
		Scene.Wait(1.5f);
		TestEqual(TEXT("once"), Scene.At(SmokeBomb, EMoment::Rupture).Num(), 1);
		const TArray<FTold> Slowed = ToldAt(EMoment::Cursed);
		if (TestEqual(TEXT("**WHOEVER STANDS IN IT WEARS EARTH**, and it is put on once"), Slowed.Num(), 1))
		{
			TestTrue(TEXT("that one"), Slowed[0].On == Enemy);
		}
	}
	return true;
}

/** The three that lie in wait, and the winch: each goes off in a way of its own, and the common sign of a trap is not shown with it. */
CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningTrapsTest, "Cataclysm.WarCunningLooks.EachTrapGoesOffInAWayOfItsOwn")
{
	using namespace CataclysmWarCunningLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	const struct
	{
		const TCHAR* Weapon;
		const TCHAR* Row;
		bool bToEach;
	} Traps[] = {{TEXT("Dagger"), GutWire, false}, {TEXT("Dagger"), ProximityMine, false}, {TEXT("Whip"), SnareLine, true}};
	for (const auto& Each : Traps)
	{
		const FStage Scene(Each.Weapon);
		UCataclysmSkillTemplate* const Skill = Scene.Learn(Each.Row);
		// THE MINE'S STANDS TWO METERS FROM IT, so that where it bursts and where it lay can be told apart.
		const FVector Stands((Each.Row == ProximityMine ? 2.0f : 1.0f) * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(Stands);
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s is used"), Each.Row), Enemy && Scene.Uses(Skill, FVector(0.5f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		Scene.Wait(2.5f);
		const auto Off = Scene.At(Each.Row, EMoment::AtTheDevice);
		if (TestEqual(*FString::Printf(TEXT("**%s: ONCE, IN ITS OWN WAY**"), Each.Row), Off.Num(), 1))
		{
			TestTrue(Each.bToEach ? TEXT("**FROM IT TO THE ENEMY**") : TEXT("where it stands"),
					 Each.bToEach ? FVector::Dist2D(Off[0].Toward, FCataclysmBodySlide::SeenAt(*Enemy)) < 1.5f * M : FVector::Dist2D(Off[0].At, FVector::ZeroVector) < 3.0f * M);
		}
		if (Each.Row == ProximityMine && Off.Num() == 1)
		{
			TestTrue(TEXT("**IT BURSTS WHERE IT STRIKES, ROUND THE ENEMY**"), FVector::Dist2D(Off[0].At, Stands) < 0.1f * M);
			const auto Jumps = Scene.At(Each.Row, EMoment::HopsOut);
			TestTrue(TEXT("**AND JUMPS THERE FROM WHERE IT LAY**"), Jumps.Num() == 1 && FVector::Dist2D(Jumps[0].At, Stands) > 1.5f * M
																			&& FVector::Dist2D(Jumps[0].Toward, Stands) < 0.1f * M);
		}
		TestEqual(TEXT("no stroke of the skill's"), Scene.At(Each.Row, EMoment::Way).Num(), 0);
		const auto Common = Scene.Answer.Asked.FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::DeviceStrikes; });
		TestEqual(TEXT("**AND NOT THE COMMON SIGN**"), Common.Num(), 0);
		TestTrue(TEXT("whom it strikes shows it"), Scene.At(Each.Row, EMoment::Hit).Num() >= 1);
	}
	// AND THROWN, IT ROLLS THERE.
	const FStage Scene(TEXT("Dagger"));
	UCataclysmSkillTemplate* const Mine = Scene.Learn(ProximityMine);
	if (!TestNotNull(TEXT("set-up"), Mine))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: trodden in at the feet"), static_cast<int32>(Mine->BeginsWithMovement()), static_cast<int32>(EPart::Start));
	Scene.Wears({{TEXT("trap_thrown_metres"), 10.0f}});
	TestEqual(TEXT("**THROWN, IT IS LOBBED**"), static_cast<int32>(Mine->BeginsWithMovement()), static_cast<int32>(EPart::Otherwise));
	if (TestTrue(TEXT("set-up: the mine is thrown"), Scene.Uses(Mine, FVector(8.0f * M, 0.0f, 0.0f))))
	{
		const auto Rolls = Scene.At(ProximityMine, EMoment::Step);
		if (TestEqual(TEXT("**AND ITS WAY IS SEEN**"), Rolls.Num(), 1))
		{
			TestEqual(TEXT("to where it lies"), static_cast<float>(FVector::Dist2D(Rolls[0].At, Rolls[0].Toward)), 8.0f * M, 1.0f * M);
		}
	}
	return true;
}

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningWhirlwindTest, "Cataclysm.WarCunningLooks.TheBladedLashTurnsForAsLongAsTheStormAndEachTurnCutsARutOfItsOwn")
{
	using namespace CataclysmWarCunningLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	for (const bool bLeft : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Whip"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmStrikeSkill* const Storm = Scene.Learn<UCataclysmStrikeSkill>(Whirlwind);
		if (bLeft)
		{
			Scene.Wears({{UCataclysmStrikeSkill::StrikeSpinLeftWhereCastStat, 1.0f}});
		}
		if (!TestNotNull(TEXT("set-up"), Storm))
		{
			return false;
		}
		TestEqual(bLeft ? TEXT("**THE HANDLE IS RAMMED INTO THE FLOOR**") : TEXT("CONTROL: else the user turns with it"), static_cast<int32>(Storm->BeginsWithMovement()),
				  static_cast<int32>(bLeft ? EPart::Otherwise : EPart::Start));
		if (!TestTrue(TEXT("set-up: the storm is begun"), Scene.Uses(Storm, FVector(3.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		if (bLeft)
		{
			for (float Waited = 0.0f; ToldAt(EMoment::While).IsEmpty() && Waited < 2.0f; Waited += 0.05f)
			{
				Scene.Wait(0.05f);
			}
			// THE USER HAS GONE, and a blade breaks off the lash that turns where it was left.
			AActor* const Reached = Scene.EnemyAt(FVector(6.0f * M, 0.0f, 0.0f));
			Scene.Player->SetActorLocation(FVector(0.0f, 9.0f * M, 0.0f));
			Storm->DrawWhomAnAddedStrikeHit({Reached}, Scene.Player->GetActorLocation());
			const auto Splinters = Scene.At(Whirlwind, EMoment::ReachesOut);
			if (TestEqual(TEXT("set-up: one splinter"), Splinters.Num(), 1))
			{
				TestTrue(TEXT("**FROM THE STORM AND NOT FROM THE USER**"), FVector::Dist2D(Splinters[0].At, FVector(3.0f * M, 0.0f, 0.0f)) < 0.5f * M);
			}
		}
		Scene.Wait(6.0f);
		const TArray<FTold> Lash = ToldAt(EMoment::While);
		if (!TestEqual(TEXT("**ONE LASH**"), Lash.Num(), 1))
		{
			return false;
		}
		// SEVEN METERS, and what a War character's own area of effect adds.
		TestEqual(TEXT("as long as it strikes"), Lash[0].Place.RadiusCm, 7.0f * M * Storm->AreaOfEffectMultiplier(), 1.0f);
		TestTrue(TEXT("one turn for each blow"), Lash[0].Place.Seconds > 0.1f && Lash[0].Place.Seconds <= 0.5f + UE_KINDA_SMALL_NUMBER);
		TestEqual(bLeft ? TEXT("**ROUND ITS HANDLE**") : TEXT("**ROUND THE USER**"), Lash[0].On.IsValid(), !bLeft);
		const auto Ruts = Scene.At(Whirlwind, EMoment::Way);
		TestTrue(*FString::Printf(TEXT("**A RUT FOR EACH TURN** (%d)"), Ruts.Num()), Ruts.Num() >= 8);
		for (int32 Index = 1; Index < Ruts.Num(); ++Index)
		{
			TestTrue(TEXT("**AND NO TWO ON ONE ANOTHER**"), FMath::Abs(Ruts[Index].Strength - Ruts[Index - 1].Strength) > 0.1f);
		}
		TestFalse(TEXT("set-up: it is over"), Storm->IsActive());
	}
	// A BLADE THAT BREAKS OFF, for whom the enchantment's blow reaches beyond the lash.
	const FStage Scene(TEXT("Whip"));
	const UCataclysmSkillTemplate* const Storm = Scene.Learn(Whirlwind);
	TArray<AActor*> Far;
	for (int32 Index = 0; Index < 14; ++Index)
	{
		Far.Add(Scene.EnemyAt(FVector(9.0f * M, (Index - 7) * 1.0f * M, 0.0f)));
	}
	if (TestNotNull(TEXT("set-up"), Storm))
	{
		Storm->DrawAnAddedStrike(FVector::ZeroVector, FVector(1.0f, 0.0f, 0.0f), 12.0f * M, /*bAlongALine=*/false);
		Storm->DrawWhomAnAddedStrikeHit(Far, FVector::ZeroVector);
		TestEqual(TEXT("**NO RING**"), Scene.At(Whirlwind, EMoment::AllRound).Num() + Scene.Answer.Asked.FilterByPredicate(
			[](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::AllRound; }).Num(), 0);
		const auto Splinters = Scene.At(Whirlwind, EMoment::ReachesOut);
		if (TestEqual(TEXT("**A SPLINTER TO EACH**, to twelve at most"), Splinters.Num(), 12))
		{
			TestTrue(TEXT("all from one place on the lash"), Splinters[0].At.Equals(Splinters[11].At, 1.0) && Splinters[0].At.Size2D() <= 3.6f * M);
		}
	}
	return true;
}

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningSwingTest, "Cataclysm.WarCunningLooks.TheBodySwingsToWhereTheCharacterAlreadyStandsAndItsBootsLandLater")
{
	using namespace CataclysmWarCunningLooksTest;
	Told.Reset();
	ON_SCOPE_EXIT { Told.Reset(); };
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	FStage Scene(TEXT("Whip"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
	UCataclysmMovementSkill* const Swing = Scene.Learn<UCataclysmMovementSkill>(WhipSwing);
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(8.0f * M, 0.0f, 0.0f));
	const FVector From = Scene.Player->GetActorLocation();
	if (!TestTrue(TEXT("set-up: Whip Swing is used"), Enemy && Scene.Uses(Swing, Enemy->GetActorLocation())))
	{
		return false;
	}
	TestTrue(TEXT("**THE CHARACTER STANDS THERE AT ONCE**"), FVector::Dist2D(Scene.Player->GetActorLocation(), From) > 5.0f * M);
	TestTrue(TEXT("**AND ITS BODY IS ON THE WAY**"), Scene.Player->IsTheBodyFlying());
	TestTrue(TEXT("whom it hooked is stunned at once"), UCataclysmSkillEffects::IsStunned(Enemy));
	const TArray<FTold> Hooks = ToldAt(EMoment::Swung);
	if (TestEqual(TEXT("**ONE HOOK**"), Hooks.Num(), 1))
	{
		TestTrue(TEXT("from where the user stood"), Hooks[0].Place.At.Equals(From, 1.0));
		TestTrue(TEXT("in the enemy"), FVector::Dist2D(Hooks[0].Place.Toward, Enemy->GetActorLocation()) < 0.5f * M);
	}
	TestEqual(TEXT("no dust before the boots are there"), Scene.At(WhipSwing, EMoment::Arrive).Num(), 0);
	TestTrue(TEXT("it says so"), Swing->SecondsUntilTheBodyIsThere() > 0.1f);
	TestFalse(TEXT("**THE USE IS OVER BEFORE THE BOOTS LAND**"), Swing->IsActive());
	Scene.Wait(UCataclysmMovementSkill::SwingsForSeconds + 0.1f);
	TestEqual(TEXT("**THEN DUST**"), Scene.At(WhipSwing, EMoment::Arrive).Num(), 1);
	TestTrue(TEXT("and the blow on whom it struck"), Scene.At(WhipSwing, EMoment::Hit).Num() >= 1);
	return true;
}

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningSwingAgainTest, "Cataclysm.WarCunningLooks.ARowsPushIsSeenAfterTheSwingsUseHasEndedAndASecondSwingTakesTheFirstLandingAway")
{
	using namespace CataclysmWarCunningLooksTest;
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	{
		// AS THE ENCHANTMENT DOES IT: a row that knocks back whom the swing strikes.
		const FStage Scene(TEXT("Whip"));
		UCataclysmMovementSkill* const Swing = Scene.Learn<UCataclysmMovementSkill>(WhipSwing);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), Swing && Enemy))
		{
			return false;
		}
		FCataclysmPoolAction Throws;
		Throws.Event = FName(TEXT("hit_dealt"));
		Throws.TriggerKey = Throws.ResetKey = FName(TEXT("WarCunningTest:throws"));
		Throws.Percent = 5.0f;
		Throws.bKnockBackTarget = true;
		Throws.RequiredTags = Swing->SkillTags;
		Scene.System->SetPoolActions({Throws});
		const FVector Stood = Enemy->GetActorLocation();
		if (!TestTrue(TEXT("set-up: Whip Swing is used"), Scene.Uses(Swing, Stood)))
		{
			return false;
		}
		TestTrue(TEXT("set-up: the enemy is thrown at once"), FVector::Dist2D(Enemy->GetActorLocation(), Stood) > 3.0f * M);
		TestFalse(TEXT("set-up: and the use is over"), Swing->IsActive());
		TestEqual(TEXT("no dust before the boots are there"), Scene.At(WhipSwing, EMoment::Pushed).Num(), 0);
		// IN SMALL STEPS: the body slides on at once, and a step of the clock is how far it has gone before the dust is asked for.
		CataclysmTestWorld::RunClock(Scene.World, UCataclysmMovementSkill::SwingsForSeconds + 0.1f, 0.002f);
		const auto Dust = Scene.At(WhipSwing, EMoment::Pushed);
		if (TestEqual(TEXT("**THEN DUST BEHIND WHOM THEY KICKED**"), Dust.Num(), 1))
		{
			TestTrue(TEXT("from where it stood"), FVector::Dist2D(Dust[0].At, Stood) < 0.2f * M);
		}
	}
	const FStage Scene(TEXT("Whip"));
	UCataclysmMovementSkill* const Swing = Scene.Learn<UCataclysmMovementSkill>(WhipSwing);
	if (!TestTrue(TEXT("set-up: Whip Swing is used"), Scene.Uses(Swing, FVector(8.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	Scene.Wait(0.1f);
	Swing->SwingRound(Scene.Player->GetActorLocation(), Scene.Player->GetActorLocation() + FVector(0.0f, 5.0f * M, 0.0f), nullptr);
	Scene.Wait(0.5f);
	TestEqual(TEXT("**THE FIRST LANDING IS NOT SHOWN ANY MORE**"), Scene.At(WhipSwing, EMoment::Arrive).Num(), 0);
	Swing->LandTheSwing(UCataclysmMovementSkill::SwingsForSeconds, {});
	Scene.Wait(0.5f);
	TestEqual(TEXT("CONTROL: one that nothing took away is"), Scene.At(WhipSwing, EMoment::Arrive).Num(), 1);
	return true;
}

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningKickTest, "Cataclysm.WarCunningLooks.WhomTheBootsKickAwayLiesOnItsBackUntilItGetsUp")
{
	using namespace CataclysmWarCunningLooksTest;
	const FStage Scene(TEXT("Whip"));
	for (const TCHAR* const Row : {WhipSwing, FlayingLash})
	{
		const bool bKicks = Row == WhipSwing;
		TestEqual(TEXT("only the swing's boots kick"), FCataclysmSkillBodies::KicksOffTheirFeet(FName(Row)), bKicks);
		const UCataclysmSkillTemplate* const Skill = Scene.Learn(Row);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(2.0f * M, bKicks ? 0.0f : 20.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up"), Skill && Enemy))
		{
			return false;
		}
		const auto Leans = [&]()
		{
			return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FCataclysmBodySlide::TransformNow(Enemy).GetRotation().GetUpVector().Z, -1.0, 1.0)));
		};
		const FTransform Rests = Enemy->GetMesh()->GetRelativeTransform();
		const FVector Stood = Enemy->GetActorLocation();
		UCataclysmSkillEffects::ApplyKnockback(Scene.Player, Enemy, 5.0f * M);
		TestTrue(TEXT("set-up: it is pushed"), FVector::Dist2D(Enemy->GetActorLocation(), Stood) > 1.0f * M);
		Skill->ShowWhomARowPushed(*Enemy, Stood);
		Scene.Wait(0.25f);
		TestTrue(*FString::Printf(TEXT("**%s** (%.0f degrees)"), bKicks ? TEXT("IT LIES ON ITS BACK") : TEXT("CONTROL: another's push leaves it standing"), Leans()),
				 bKicks ? Leans() > 70.0 : Leans() < 1.0);
		Scene.Wait(1.5f);
		TestTrue(TEXT("**AND THEN STANDS WHERE IT IS**"), Leans() < 1.0 && Enemy->GetMesh()->GetRelativeTransform().Equals(Rests, 0.5));
	}
	return true;
}

CATACLYSM_WAR_CUNNING_TEST(FCataclysmWarCunningLashTest, "Cataclysm.WarCunningLooks.EntangleWindsRoundItsTargetAndAWoundPaidAtOnceSplashesOnlyForTheLash")
{
	using namespace CataclysmWarCunningLooksTest;
	Told.Reset();
	ON_SCOPE_EXIT { Told.Reset(); };
	FStage Scene(TEXT("Whip"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
	UCataclysmSkillTemplate* const Ties = Scene.Learn(Entangle);
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Entangle is used"), Enemy && Scene.Uses(Ties, Enemy->GetActorLocation())))
	{
		return false;
	}
	Scene.Wait(0.5f);
	const TArray<FTold> Wound = ToldAt(EMoment::Cursed);
	if (TestEqual(TEXT("**THE LASH IS ROUND IT**"), Wound.Num(), 1))
	{
		TestTrue(TEXT("round that enemy"), Wound[0].On == Enemy);
	}
	const UCataclysmSkillTemplate* const Lash = Scene.Learn(FlayingLash);
	if (TestNotNull(TEXT("set-up"), Lash))
	{
		TestTrue(TEXT("**A SPLASH OF THE LASH'S OWN**"), Lash->DrawWhatBurstOut(*Enemy, Enemy->GetActorLocation()));
		TestEqual(TEXT("one"), Scene.At(FlayingLash, EMoment::Rupture).Num(), 1);
		TestFalse(TEXT("CONTROL: a skill without one has the common one"), Ties->DrawWhatBurstOut(*Enemy, Enemy->GetActorLocation()));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
