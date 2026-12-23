// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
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
#include "AbilitySystem/CataclysmGroundEffect.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/Material.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestSkip.h"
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
		TestTrue(*(What + TEXT(": it is a designed skill or a basic attack")), CataclysmTestLooks::IsADesignedName(Visual.SkillRow));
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
		const int32 HitsBefore = UCataclysmImpactEffect::TimesAsked;
		TestTrue(TEXT("Emberpierce is used"), UseAimedAt(User, Stab, Enemy->GetActorLocation()));
		CataclysmTestWorld::RunClock(World, 2.0f);

		const TCHAR* Which = bLoads ? TEXT("with the effects") : TEXT("without them");
		const int32 Before = bLoads ? 0 : 1;
		TestEqual(*FString::Printf(TEXT("%s: bursts at the user"), Which),
				  UCataclysmCastEffect::TimesAsked - BurstsBefore, Before);
		TestEqual(*FString::Printf(TEXT("%s: swings"), Which), UCataclysmStrikeEffect::TimesAsked - ArcsBefore, Before);
		TestEqual(*FString::Printf(TEXT("%s: effects of its own"), Which), Answer.Asked.Num(), bLoads ? 3 : 0);
		TestEqual(*FString::Printf(TEXT("%s: what every blow draws on the enemy"), Which),
				  UCataclysmImpactEffect::TimesAsked - HitsBefore, Before);
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsEmberpierceTest,
							 "Cataclysm.SkillVisuals.EmberpierceThrustsAtTheEnemyItStrikesAndBurnsIt")

/** Aimed along +X, at an enemy a little to the side of that: the thrust goes to the enemy, as far as the stab reaches. */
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
	if (!TestEqual(TEXT("one thrust"), Thrusts.Num(), 1) || !TestEqual(TEXT("one fire"), Fires.Num(), 1))
	{
		return false;
	}
	const FCataclysmSkillVisuals::FAsked& Thrust = Thrusts[0];
	const FVector Way = Thrust.Toward - Thrust.At;
	const FVector ToEnemy = Enemy->GetActorLocation() - Thrust.At;
	TestEqual(TEXT("the thrust is as long as the stab reaches"), static_cast<float>(Way.Size2D()), 2.5f * M, 1.0f);
	TestTrue(TEXT("and points at the enemy"), FVector::DotProduct(Way.GetSafeNormal2D(), ToEnemy.GetSafeNormal2D()) > 0.999);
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
	if (!TestEqual(TEXT("one where it left"), Left.Num(), 1) || !TestEqual(TEXT("one on the way"), Way.Num(), 1)
		|| !TestEqual(TEXT("one where it came out"), Came.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("it left from where it stood"), Left[0].At, Began, 1.0f);
	TestEqual(TEXT("the streak begins there"), Way[0].At, Began, 1.0f);
	TestEqual(TEXT("and ends a little before where it came out, so that the body stays free"), Way[0].Toward,
			  Ended + (Way[0].At - Ended).GetSafeNormal2D() * UCataclysmMovementSkill::StopsShortOfTheBodyCm, 1.0f);
	TestEqual(TEXT("it came out where it stands"), Came[0].At, Ended, 1.0f);
	TestEqual(TEXT("both places are as large as the circle it strikes"), Left[0].Scale, Came[0].Scale);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsEchoTest,
							 "Cataclysm.SkillVisuals.EchoLeavesEmbersAtItsImageAndBurstsAsItReturns")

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
	TestEqual(TEXT("embers rise at it, and nothing else is drawn"), Answer.Asked.Num(), 1);
	TestEqual(TEXT("at the mark"), At(Answer, EMoment::Mark).Num(), 1);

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
	const TArray<FCataclysmSkillVisuals::FAsked> Fires = At(Answer, EMoment::Hit);
	TestEqual(TEXT("the fire at each arrival"), Fires.Num(), Flicker->Arrivals);
	TestEqual(TEXT("and the strokes"), At(Answer, EMoment::Way).Num(), Flicker->Arrivals);
	for (const FCataclysmSkillVisuals::FAsked& Stroke : At(Answer, EMoment::Way))
	{
		const FCataclysmSkillVisuals::FAsked* Fire = Fires.FindByPredicate(
			[&Stroke](const FCataclysmSkillVisuals::FAsked& One) { return One.At.Equals(Stroke.Toward, 1.0); });
		TestTrue(TEXT("THE FIRE GOES ON THE WAY THE STROKE WENT, away from the user"),
				 Fire && FVector::DotProduct((Fire->Toward - Fire->At).GetSafeNormal2D(),
											 (Stroke.Toward - Stroke.At).GetSafeNormal2D()) > 0.99);
	}
	TestEqual(TEXT("one flash as it ends"), At(Answer, EMoment::Arrive).Num(), 1);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsSlipstreamTest,
							 "Cataclysm.SkillVisuals.SlipstreamGlowsOnceAndFlaresAtEveryBlowFromBehind")

/**
 * The glow begins with the buff. Every blow from behind flares, also when there is no cooldown to give back; one from the
 * front does not.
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
	TestEqual(TEXT("AND SO DOES A SECOND"), At(Answer, EMoment::Hit).Num(), 2);
	TestEqual(TEXT("which had nothing to give back"), Stream->CooldownsReturned, 1);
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

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsFilesTest,
							 "Cataclysm.SkillVisuals.AWeaponsLooksAreAllAskedForWhenItComesIntoTheHand")

bool FCataclysmSkillVisualsFilesTest::RunTest(const FString&)
{
	const FName Dagger[] = {TEXT("Demonic_Dagger_Basic"), TEXT("Demonic_Dagger_Heavy"), TEXT("Demonic_Dagger_Movement"),
							TEXT("Demonic_Dagger_Special"), TEXT("Demonic_Dagger_Support"), TEXT("Demonic_Dagger_Ultimate")};
	const TArray<FString> Files = FCataclysmSkillVisuals::FilesOf(Dagger);
	// AN EFFECT MAY BE SHARED: the Warhammer's blows open the Dagger's small hit on an enemy, so it is asked for with either.
	TSet<FString> Daggers;
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		if (FString(Visual.SkillRow).StartsWith(TEXT("Demonic_Dagger_")))
		{
			Daggers.Add(Visual.Path);
		}
	}
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		TestEqual(*FString::Printf(TEXT("the effect %s"), Visual.Path), Files.Contains(Visual.Path), Daggers.Contains(Visual.Path));
	}
	for (const FCataclysmSkillMovement& Movement : FCataclysmSkillMovements::Table())
	{
		TestEqual(*FString::Printf(TEXT("the movement %s"), Movement.Path), Files.Contains(Movement.Path),
				  FString(Movement.SkillRow).StartsWith(TEXT("Demonic_Dagger_")));
	}
	TestTrue(TEXT("the material a body falls to ash with"), Files.Contains(FCataclysmSkillBodies::EmbersPath));
	TestTrue(TEXT("the outline"), Files.Contains(FCataclysmSkillBodies::HeatPath));
	TestTrue(TEXT("the ground"), Files.Contains(UCataclysmGroundEffect::OwnSystemPathFor(TEXT("Demonic"))));
	const TArray<FString> Any = FCataclysmSkillVisuals::FilesForAnyWeapon();
	TestTrue(TEXT("whatever the weapon, the dagger's own model"),
			 Any.Contains(TEXT("/Game/Medieval_Weapons/Meshes/VOL2/SM_Dagger.SM_Dagger")));
	for (const FString& File : Any)
	{
		// The tables are ours, so a wrong name among them is a fault wherever this runs.
		TestTrue(*FString::Printf(TEXT("the table %s is there"), *File),
				 !File.StartsWith(TEXT("/Game/Data/")) || FSoftObjectPath(File).TryLoad() != nullptr);
	}
	const FName Undrawn[] = {TEXT("War_Sword_Heavy"), NAME_None};
	TestEqual(TEXT("a skill without looks of its own asks for none"), FCataclysmSkillVisuals::FilesOf(Undrawn).Num(), 0);
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsGroundTest,
							 "Cataclysm.SkillVisuals.DemonicGroundHasFlamesOfItsOwnAndTheOthersKeepTheSharedLook")

bool FCataclysmSkillVisualsGroundTest::RunTest(const FString&)
{
	const TCHAR* const Own = UCataclysmGroundEffect::OwnSystemPathFor(TEXT("Demonic"));
	if (TestNotNull(TEXT("Demonic ground names one"), Own))
	{
		TestNotNull(TEXT("and it is there"), LoadObject<UObject>(nullptr, Own));
	}
	TestNull(TEXT("War's does not yet"), UCataclysmGroundEffect::OwnSystemPathFor(TEXT("War")));
	TestNull(TEXT("nor does ground without a type"), UCataclysmGroundEffect::OwnSystemPathFor(NAME_None));
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsBodiesTest,
							 "Cataclysm.SkillVisuals.ABodyIsCopiedInEmbersFallsToAshAndGlows")

/** On the Mannequin the player wears. */
bool FCataclysmSkillVisualsBodiesTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = World->SpawnActor<ACataclysmPlayerCharacter>();
	AActor* Mark = World->SpawnActor<ACataclysmRecallMarker>(FVector(300.0f, 0.0f, 96.0f), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up"), Player && Player->GetMesh() && Mark))
	{
		return false;
	}
	if (!Player->GetMesh()->GetSkeletalMeshAsset())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player wears no mesh here"));
		return true;
	}
	const FName Demonic(TEXT("Demonic"));
	const UPoseableMeshComponent* Image = FCataclysmSkillBodies::StandIn(*Mark, *Player, Demonic);
	if (TestNotNull(TEXT("ECHO LEAVES A COPY OF THE BODY"), Image))
	{
		TestTrue(TEXT("of the same mesh"), Image->GetSkinnedAsset() == Player->GetMesh()->GetSkeletalMeshAsset());
		TestEqual(TEXT("standing at the mark"), static_cast<float>(FVector::Dist2D(Image->GetComponentLocation(), Mark->GetActorLocation())),
				  static_cast<float>(FVector::Dist2D(Player->GetMesh()->GetComponentLocation(), Player->GetActorLocation())), 0.5f);
		TestTrue(TEXT("made of embers"), Image->GetMaterial(0) && Image->GetMaterial(0)->GetMaterial()->GetName() == TEXT("M_FX_BodyEmbers"));
	}
	const TWeakObjectPtr<AActor> Ash = FCataclysmSkillBodies::FallToAsh(*Player, FVector::ZeroVector, Demonic);
	TestTrue(TEXT("ASHWALK LEAVES A BODY THAT FALLS"), Ash.IsValid() && Ash->FindComponentByClass<UPoseableMeshComponent>());
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestFalse(TEXT("and is gone after it"), Ash.IsValid());

	FCataclysmSkillBodies::Heat(*Player, Demonic);
	TestNotNull(TEXT("SLIPSTREAM GLOWS ON THE BODY"), Player->GetMesh()->GetOverlayMaterial());
	FCataclysmSkillBodies::EndHeat(*Player);
	TestNull(TEXT("and the glow is taken off"), Player->GetMesh()->GetOverlayMaterial());
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsPyroclasmTest,
							 "Cataclysm.SkillVisuals.PyroclasmTurnsAtEveryBlowAndBurstsOnceAtTheLast")

bool FCataclysmSkillVisualsPyroclasmTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	UCataclysmStrikeSkill* Spin = User
		? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Ultimate, TEXT("Demonic_Greataxe_Ultimate"),
									   TEXT("Radius=3.5; Angle=360; Burn=1; Duration=3; Interval=0.5; FinalHitPercent=300"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && Spin))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), UseAimedAt(User, Spin, FVector(2.0f * M, 0.0f, 0.0f)));
	CataclysmTestWorld::RunClock(World, 5.0f);
	TestFalse(TEXT("set-up: it is over"), Spin->IsActive());
	const TArray<FCataclysmSkillVisuals::FAsked> Turns = At(Answer, EMoment::Way);
	const TArray<FCataclysmSkillVisuals::FAsked> Bursts = At(Answer, EMoment::Finish);
	TestTrue(*FString::Printf(TEXT("the wheel turns at every blow, %d times"), Turns.Num()), Turns.Num() >= 6);
	if (TestEqual(TEXT("AND BURSTS ONCE, WITH THE GREATER BLOW"), Bursts.Num(), 1) && !Turns.IsEmpty())
	{
		TestEqual(TEXT("as wide as it strikes"), static_cast<float>(FVector::Dist2D(Bursts[0].At, Bursts[0].Toward)), 3.5f * M, 1.0f);
	}
	return true;
}

#undef CATACLYSM_SKILL_VISUALS_TEST

#endif // WITH_AUTOMATION_TESTS
