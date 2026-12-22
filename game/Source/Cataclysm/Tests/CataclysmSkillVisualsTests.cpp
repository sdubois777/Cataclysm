// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE EFFECTS A SKILL HAS OF ITS OWN: the Demonic Dagger's five, 2026-12-22.
 *
 * WHAT THESE CAN AND CANNOT CHECK. The harness has no rendering device, so no effect is ever made here, and the bought
 * pack is not in git, so most of them would not load here either. `FScopedTestAnswer` says whether they count as
 * loaded, and collects what a skill asked for: which effect, where, facing where and how large. How it looks is judged
 * in pictures.
 */
namespace CataclysmSkillVisualsTest
{
	using FTestAnswer = FCataclysmSkillVisuals::FScopedTestAnswer;
	using EMoment = ECataclysmVisualMoment;

	constexpr float M = 100.0f;

	/** A character at `Where` facing +X with 100000 health, mana for anything, and no armour, evasion or block. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			// NO AI, so nobody walks or strikes while the clock runs.
			Made->DetachFromControllerPendingDestroy();
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(100000.0f);
			Made->SetAttackDamage(100.0f);
			Made->SetArmour(0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			}
		}
		return Made;
	}

	/** A Demonic Dagger skill on `Who`, with its row's name, cell and tags as `game/Data/WeaponSkills.csv` has them. */
	template <typename T>
	T* Grant(AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Row, const TCHAR* Cell)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Who);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillRow = FName(Row);
			Granted->SkillName = Row;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Dagger, Element.Demonic"));
			Granted->DamagePercentOverride = 100.0f;
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	bool UseAimedAt(AActor* Who, UCataclysmSkillTemplate* Skill, const FVector& Point)
	{
		UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Who);
		ATargetPoint* There = Who->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator);
		if (!System || !Skill || !There)
		{
			return false;
		}
		Skill->ClickedTarget = There;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** What was asked for at one moment. */
	TArray<FCataclysmSkillVisuals::FAsked> At(const FTestAnswer& Answer, EMoment Moment)
	{
		return Answer.Asked.FilterByPredicate(
			[Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	}

	constexpr const TCHAR* Heavy = TEXT("Demonic_Dagger_Heavy");
	constexpr const TCHAR* EmberpierceCell =
		TEXT("Radius=2.5; Angle=60; MaxTargets=1; Burn=1; MoreDamageFromBehind=40");
}

#define CATACLYSM_SKILL_VISUALS_TEST(Class, Name)                                                                      \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name,                                           \
									 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsRowsTest,
							 "Cataclysm.SkillVisuals.EveryRowNamesADesignedSkillAndALimit")

bool FCataclysmSkillVisualsRowsTest::RunTest(const FString&)
{
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		const FString What = FString::Printf(TEXT("%s, %s"), Visual.SkillRow, Visual.Path);
		FCataclysmWeaponSkill Row;
		TestTrue(*(What + TEXT(": the skill is in the weapon skills table")),
				 UCataclysmTriggeredSkill::FindSkillRowNamed(FName(Visual.SkillRow), TEXT("Demonic"), Row));
		TestTrue(*(What + TEXT(": at least one may play at once")), Visual.MostAtOnce > 0);
		TestTrue(*(What + TEXT(": it has a size")), Visual.MadeSizeCm > 0.0f);
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsSizeTest,
							 "Cataclysm.SkillVisuals.AnEffectIsAsLargeAsTheSkillsOwnFigure")

bool FCataclysmSkillVisualsSizeTest::RunTest(const FString&)
{
	FCataclysmVisualPlace Place;
	Place.Toward = FVector(900.0f, 0.0f, 50.0f);
	Place.RadiusCm = 200.0f;
	const auto Scale = [&Place](ECataclysmVisualSize Size, float MadeCm)
	{
		return FCataclysmSkillVisuals::ScaleFor({TEXT(""), ECataclysmVisualMoment::Way, TEXT(""), Size, MadeCm, 1}, Place);
	};
	TestEqual(TEXT("made with a radius of 50 cm, drawn over 200"), Scale(ECataclysmVisualSize::Radius, 50.0f), 4.0f);
	TestEqual(TEXT("made 300 cm long, drawn along 900 of floor"), Scale(ECataclysmVisualSize::Length, 300.0f), 3.0f);
	TestEqual(TEXT("with no body, as it was made"), Scale(ECataclysmVisualSize::Body, 50.0f), 1.0f);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsWithoutThePackTest,
							 "Cataclysm.SkillVisuals.WithoutThePackASkillDrawsWhatItDrewBefore")

/** Emberpierce at one enemy, with every effect missing and then with every effect there. */
bool FCataclysmSkillVisualsWithoutThePackTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	for (const bool bLoads : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FTestAnswer Answer(bLoads);
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Enemy = BodyAt(World, FVector(1.5f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		UCataclysmStrikeSkill* Stab =
			User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, Heavy, EmberpierceCell) : nullptr;
		if (!TestTrue(TEXT("set-up"), User && Enemy && Stab))
		{
			return false;
		}
		const int32 BurstsBefore = UCataclysmCastEffect::TimesAsked;
		const int32 ArcsBefore = UCataclysmStrikeEffect::TimesAsked;
		TestTrue(TEXT("Emberpierce is used"), UseAimedAt(User, Stab, Enemy->GetActorLocation()));
		CataclysmTestWorld::RunClock(World, 2.0f);

		const TCHAR* Which = bLoads ? TEXT("with the effects") : TEXT("without them");
		const int32 Before = bLoads ? 0 : 1;
		TestEqual(*FString::Printf(TEXT("%s: bursts at the user"), Which),
				  UCataclysmCastEffect::TimesAsked - BurstsBefore, Before);
		TestEqual(*FString::Printf(TEXT("%s: swings"), Which), UCataclysmStrikeEffect::TimesAsked - ArcsBefore, Before);
		TestEqual(*FString::Printf(TEXT("%s: effects of its own"), Which), Answer.Asked.Num(), bLoads ? 3 : 0);
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsEmberpierceTest,
							 "Cataclysm.SkillVisuals.EmberpierceCutsAndThrustsAtTheEnemyItStrikesAndBurnsIt")

/** Aimed along +X, at an enemy a little to the side of that: the cut and the thrust go to the enemy, as far and as wide as the stab reaches. */
bool FCataclysmSkillVisualsEmberpierceTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Enemy = BodyAt(World, FVector(1.5f * M, 0.5f * M, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmStrikeSkill* Stab =
		User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, Heavy, EmberpierceCell) : nullptr;
	if (!TestTrue(TEXT("set-up"), User && Enemy && Stab))
	{
		return false;
	}
	TestTrue(TEXT("Emberpierce is used"), UseAimedAt(User, Stab, FVector(2.0f * M, 0.0f, 0.0f)));
	CataclysmTestWorld::RunClock(World, 2.0f);

	const TArray<FCataclysmSkillVisuals::FAsked> Thrusts = At(Answer, EMoment::Way);
	const TArray<FCataclysmSkillVisuals::FAsked> Fires = At(Answer, EMoment::Hit);
	if (!TestEqual(TEXT("a cut and a thrust"), Thrusts.Num(), 2) || !TestEqual(TEXT("one fire"), Fires.Num(), 1))
	{
		return false;
	}
	const FCataclysmSkillVisuals::FAsked& Cut = Thrusts[0];
	const FCataclysmSkillVisuals::FAsked& Thrust = Thrusts[1];
	const FVector Way = Thrust.Toward - Thrust.At;
	const FVector ToEnemy = Enemy->GetActorLocation() - Thrust.At;
	TestEqual(TEXT("the thrust is as long as the stab reaches"), static_cast<float>(Way.Size2D()), 2.5f * M, 1.0f);
	TestTrue(TEXT("and points at the enemy"), FVector::DotProduct(Way.GetSafeNormal2D(), ToEnemy.GetSafeNormal2D()) > 0.999);
	// A SWEEP BEGINS AT ITS FACING AND GOES LEFT, so half of the 60 degrees to the right puts its middle on the enemy.
	TestEqual(TEXT("the cut covers 60 of 360 degrees"), Cut.Sweep, 60.0f / 360.0f, 0.001f);
	TestEqual(TEXT("with its middle on the enemy"), Cut.Yaw, static_cast<float>(ToEnemy.Rotation().Yaw) + 30.0f, 0.1f);
	TestEqual(TEXT("the thrust covers no arc"), Thrust.Sweep, 0.0f);
	TestEqual(TEXT("and is turned at the enemy"), Thrust.Yaw, static_cast<float>(ToEnemy.Rotation().Yaw), 0.1f);
	TestEqual(TEXT("the fire is on the enemy"), Fires[0].At, Enemy->GetActorLocation(), 1.0f);
	TestEqual(TEXT("in the Demonic colour"), Fires[0].DamageType, FName(TEXT("Demonic")));
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsAshwalkTest,
							 "Cataclysm.SkillVisuals.AshwalkDrawsBothPlacesAndTheWayBetweenThem")

bool FCataclysmSkillVisualsAshwalkTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	UCataclysmMovementSkill* Ash = User
		? Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Movement, TEXT("Demonic_Dagger_Movement"),
										 TEXT("Mode=Blink; Range=9; Radius=2; Burn=1"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && Ash))
	{
		return false;
	}
	const FVector Began = User->GetActorLocation();
	TestTrue(TEXT("Ashwalk is used"), UseAimedAt(User, Ash, Began + FVector(6.0f * M, 0.0f, 0.0f)));
	const FVector Ended = User->GetActorLocation();
	TestTrue(TEXT("set-up: it went somewhere"), FVector::Dist2D(Began, Ended) > 3.0f * M);

	const TArray<FCataclysmSkillVisuals::FAsked> Left = At(Answer, EMoment::Leave);
	const TArray<FCataclysmSkillVisuals::FAsked> Way = At(Answer, EMoment::Way);
	const TArray<FCataclysmSkillVisuals::FAsked> Came = At(Answer, EMoment::Arrive);
	if (!TestEqual(TEXT("two where it left"), Left.Num(), 2) || !TestEqual(TEXT("one on the way"), Way.Num(), 1)
		|| !TestEqual(TEXT("two where it came out"), Came.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("it left from where it stood"), Left[0].At, Began, 1.0f);
	TestEqual(TEXT("the streak begins there"), Way[0].At, Began, 1.0f);
	TestEqual(TEXT("and ends where it came out"), Way[0].Toward, Ended, 1.0f);
	TestEqual(TEXT("it came out where it stands"), Came[0].At, Ended, 1.0f);
	TestEqual(TEXT("both places are as large as the circle it strikes"), Left[0].Scale, Came[0].Scale);
	TestTrue(TEXT("set-up: at both, fire and then ash"), FCString::Strcmp(Left[0].Path, Left[1].Path) != 0);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsEchoTest,
							 "Cataclysm.SkillVisuals.EchoDrawsNothingAsItLeavesItsImageAndBurstsAsItReturns")

bool FCataclysmSkillVisualsEchoTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	UCataclysmMovementSkill* Echo = User
		? Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Special, TEXT("Demonic_Dagger_Special"),
										 TEXT("Mode=Recall; Range=14; Radius=3; Burn=1; EffectDuration=8"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && Echo))
	{
		return false;
	}
	const FVector Image = User->GetActorLocation();
	TestTrue(TEXT("the image is left"), UseAimedAt(User, Echo, Image + FVector(M, 0.0f, 0.0f)));
	TestEqual(TEXT("nothing is drawn by it"), Answer.Asked.Num(), 0);

	User->SetActorLocation(Image + FVector(8.0f * M, 0.0f, 0.0f));
	TestTrue(TEXT("the user returns"), UseAimedAt(User, Echo, Image));
	const TArray<FCataclysmSkillVisuals::FAsked> Way = At(Answer, EMoment::Way);
	const TArray<FCataclysmSkillVisuals::FAsked> Came = At(Answer, EMoment::Arrive);
	if (!TestEqual(TEXT("one streak"), Way.Num(), 1) || !TestEqual(TEXT("two at the image"), Came.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("the streak begins where the user stood"), Way[0].At, Image + FVector(8.0f * M, 0.0f, 0.0f), 1.0f);
	TestEqual(TEXT("the burst is where the user came out"), Came[0].At, User->GetActorLocation(), 1.0f);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsFlickerTest,
							 "Cataclysm.SkillVisuals.EverywhereAtOnceCutsAtEachArrivalAndFlashesAtItsEnds")

bool FCataclysmSkillVisualsFlickerTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* First = BodyAt(World, FVector(4.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmEnemyCharacter* Second = BodyAt(World, FVector(0.0f, 5.0f * M, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmMovementSkill* Flicker = User
		? Grant<UCataclysmMovementSkill>(
			  User, ECataclysmAbilitySlot::Ultimate, TEXT("Demonic_Dagger_Ultimate"),
			  TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; Burn=1; RearHits=1; Untargetable=1"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && First && Second && Flicker))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), UseAimedAt(User, Flicker, First->GetActorLocation()));
	CataclysmTestWorld::RunClock(World, 5.0f);

	TestFalse(TEXT("set-up: it is over"), Flicker->IsActive());
	TestTrue(TEXT("set-up: it arrived many times"), Flicker->Arrivals > 5);
	TestEqual(TEXT("one flash as it begins"), At(Answer, EMoment::Leave).Num(), 1);
	TestEqual(TEXT("the cuts and the fire at each arrival"), At(Answer, EMoment::Hit).Num(), 2 * Flicker->Arrivals);
	TestEqual(TEXT("one flash as it ends"), At(Answer, EMoment::Arrive).Num(), 1);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsSlipstreamTest,
							 "Cataclysm.SkillVisuals.SlipstreamGlowsOnceAndFlaresOnlyWhenItPays")

/**
 * The glow begins with the buff. A blow from behind while the movement skill recovers flares; one from the front, and
 * one from behind when there is nothing to give back, do not.
 */
bool FCataclysmSkillVisualsSlipstreamTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Enemy = BodyAt(World, FVector(20.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmSelfBuffSkill* Stream = User
		? Grant<UCataclysmSelfBuffSkill>(User, ECataclysmAbilitySlot::Support, TEXT("Demonic_Dagger_Support"),
										 TEXT("Duration=8; Requires=RearHit; RefundsCooldown=Movement"))
		: nullptr;
	// A MOVEMENT SKILL WITH NO ROW, so nothing it draws is counted here, and a cooldown for the buff to give back.
	UCataclysmMovementSkill* Step = User
		? Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Movement, TEXT(""), TEXT("Mode=Blink; Range=9; Radius=2"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && Enemy && Stream && Step))
	{
		return false;
	}
	TestTrue(TEXT("Slipstream is used"), UseAimedAt(User, Stream, FVector(M, 0.0f, 0.0f)));
	TestEqual(TEXT("one glow"), At(Answer, EMoment::While).Num(), 1);

	TestTrue(TEXT("the movement skill is used"), UseAimedAt(User, Step, FVector(3.0f * M, 0.0f, 0.0f)));
	Stream->NoteBlowLanded(Enemy, Enemy->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
	TestEqual(TEXT("a blow from the front does not flare"), At(Answer, EMoment::Hit).Num(), 0);
	Stream->NoteBlowLanded(Enemy, Enemy->GetActorLocation(), /*bFromBehind=*/true, /*bCritical=*/false);
	TestEqual(TEXT("one from behind does"), At(Answer, EMoment::Hit).Num(), 1);
	Stream->NoteBlowLanded(Enemy, Enemy->GetActorLocation(), /*bFromBehind=*/true, /*bCritical=*/false);
	TestEqual(TEXT("a second has nothing to give back"), At(Answer, EMoment::Hit).Num(), 1);
	TestEqual(TEXT("and still one glow"), At(Answer, EMoment::While).Num(), 1);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsSwitchTest,
							 "Cataclysm.SkillVisuals.SwitchedOffASkillDrawsWhatItDrewBefore")

bool FCataclysmSkillVisualsSwitchTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	IConsoleVariable* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.SkillEffects"));
	if (!TestNotNull(TEXT("the switch is there"), Switch))
	{
		return false;
	}
	const int32 Was = Switch->GetInt();
	ON_SCOPE_EXIT { Switch->Set(Was, ECVF_SetByConsole); };
	FTestAnswer Answer(true);
	Switch->Set(1, ECVF_SetByConsole);
	TestTrue(TEXT("on"), FCataclysmSkillVisuals::HasOwn(FName(Heavy)));
	Switch->Set(0, ECVF_SetByConsole);
	TestFalse(TEXT("off"), FCataclysmSkillVisuals::HasOwn(FName(Heavy)));
	return true;
}

#undef CATACLYSM_SKILL_VISUALS_TEST

#endif // WITH_AUTOMATION_TESTS
