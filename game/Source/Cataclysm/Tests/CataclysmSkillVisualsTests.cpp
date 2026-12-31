// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBurningFloor.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmBodySlide.h"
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
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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

	/** One or two stat lines `Who` carries for every skill, as a worn skill enchantment gives them to its own. */
	void Wear(AActor* Who, const TCHAR* Stat, float Value, const TCHAR* Other = nullptr, float OtherValue = 0.0f)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Who));
		if (!System)
		{
			return;
		}
		TMap<FName, FCataclysmStatInputs> Inputs;
		const auto Carry = [&Inputs](const TCHAR* Name, float Amount)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Amount;
			Inputs.FindOrAdd(FName(Name)).Modifiers.Add(Row);
		};
		Carry(Stat, Value);
		if (Other)
		{
			Carry(Other, OtherValue);
		}
		System->SetStatInputs(MoveTemp(Inputs));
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
	TestEqual(TEXT("a blow from the front does not flare"), At(Answer, EMoment::AsItLands).Num(), 0);
	Stream->NoteBlowLanded(Enemy, Enemy->GetActorLocation(), /*bFromBehind=*/true, /*bCritical=*/false);
	TestEqual(TEXT("one from behind does"), At(Answer, EMoment::AsItLands).Num(), 1);
	Stream->NoteBlowLanded(Enemy, Enemy->GetActorLocation(), /*bFromBehind=*/true, /*bCritical=*/false);
	TestEqual(TEXT("AND SO DOES A SECOND"), At(Answer, EMoment::AsItLands).Num(), 2);
	TestEqual(TEXT("**AND NONE OF THEM IS A HIT**, which is for enemies"), At(Answer, EMoment::Hit).Num(), 0);
	// THE USER HAS GONE ON by the time it is seen: until 2026-12-30 the flare stayed where its user had been.
	FCataclysmVisualPlace OnTheUser;
	OnTheUser.At = User->GetActorLocation();
	OnTheUser.Toward = OnTheUser.At;
	OnTheUser.Body = User;
	TestTrue(TEXT("**AND THE FLARE GOES ALONG WITH ITS USER**"),
			 FCataclysmSkillVisuals::GoesAlongWithTheBody(EMoment::AsItLands)
				 && FCataclysmSkillVisuals::WhatItGoesAlongWith(EMoment::AsItLands, OnTheUser) == FCataclysmBodySlide::HangsOn(*User));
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
		// AND WHAT A TRAP, A GADGET AND A WIDENED STRIKE OF ITS DAMAGE TYPE SHOW, which any of these skills may become.
		const FString Row(Visual.SkillRow);
		if (Row.StartsWith(TEXT("Demonic_Dagger_")) || Row == TEXT("Demonic_Device") || Row == TEXT("Demonic_AnyStrike"))
		{
			Daggers.Add(Visual.Path);
		}
	}
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		TestEqual(*FString::Printf(TEXT("the effect %s"), Visual.Path), Files.Contains(Visual.Path), Daggers.Contains(Visual.Path));
	}
	// AND SO MAY A MOVEMENT: Death's dagger moves with some of the Demonic dagger's.
	TSet<FString> Moves;
	for (const FCataclysmSkillMovement& Movement : FCataclysmSkillMovements::Table())
	{
		if (FString(Movement.SkillRow).StartsWith(TEXT("Demonic_Dagger_")))
		{
			Moves.Add(Movement.Path);
		}
	}
	for (const FCataclysmSkillMovement& Movement : FCataclysmSkillMovements::Table())
	{
		TestEqual(*FString::Printf(TEXT("the movement %s"), Movement.Path), Files.Contains(Movement.Path), Moves.Contains(Movement.Path));
	}
	TestTrue(TEXT("the material a body falls to ash with"), Files.Contains(FCataclysmSkillBodies::EmbersPath));
	TestTrue(TEXT("the outline"), Files.Contains(FCataclysmSkillBodies::HeatPath));
	TestTrue(TEXT("the ground"), Files.Contains(UCataclysmGroundEffect::OwnSystemPathFor(TEXT("Demonic"))));
	const TArray<FString> Any = FCataclysmSkillVisuals::FilesForAnyWeapon();
	TestTrue(TEXT("whatever the weapon, the dagger's own model"),
			 Any.Contains(TEXT("/Game/Models/Weapons/Dagger/SM_Weapon_Dagger.SM_Weapon_Dagger")));
	// IN A GAME THAT DRAWS, a file nobody asked for ahead is not there for the first ground that asks for it, and that ground asks once.
	for (const TCHAR* const Ground : {ACataclysmBurningFloor::Model, ACataclysmBurningFloor::FlameMaterial, ACataclysmBurningFloor::SootMaterial,
									  ACataclysmTelegraphMarker::HazardMaterialPath, ACataclysmTelegraphMarker::HazardFloorMaterialPath})
	{
		TestTrue(*FString::Printf(TEXT("and what the first ground that hurts is drawn with: %s"), Ground), Any.Contains(Ground));
		TestTrue(*FString::Printf(TEXT("which is there: %s"), Ground), FSoftObjectPath(Ground).TryLoad() != nullptr);
	}
	for (const FString& Ground : ACataclysmHurtingFloor::Files())
	{
		TestTrue(*FString::Printf(TEXT("and what the first ground of Death, War and the Void is drawn with: %s"), *Ground), Any.Contains(Ground));
		TestTrue(*FString::Printf(TEXT("which is there: %s"), *Ground), FSoftObjectPath(Ground).TryLoad() != nullptr);
	}
	for (const FString& File : Any)
	{
		// The tables are ours, so a wrong name among them is a fault wherever this runs.
		TestTrue(*FString::Printf(TEXT("the table %s is there"), *File),
				 !File.StartsWith(TEXT("/Game/Data/")) || FSoftObjectPath(File).TryLoad() != nullptr);
	}
	// NO SKILL THERE IS, because each gets its looks one day.
	const FName Undrawn[] = {TEXT("Nobody_Nothing_Heavy"), NAME_None};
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
	const USkinnedMeshComponent* Image = FCataclysmSkillBodies::StandIn(*Mark, *Player, Demonic);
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

// ==========================================================================
// What the skill enchantments change, 2026-12-23
// ==========================================================================

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsFlightTest,
							 "Cataclysm.SkillVisuals.AshwalkAsAFlightTurnsTheBodyToAshAtTheStartAndFormsItAtTheEnd")

/**
 * `movement_blink_flies_seconds` 1. LANE 0 lands: the fire where it leaves is drawn at the press and not a second later, no line of
 * fire, one cloud, fire on each of the two enemies crossed, and one arrival. The body is not drawn while it flies and is afterwards.
 * LANE 1 is cut short half way: the body is drawn again, and nothing arrives.
 */
bool FCataclysmSkillVisualsFlightTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	for (const bool bCutShort : {false, true})
	{
		FTestAnswer Answer(true);
		const FVector Origin(0.0f, bCutShort ? 60.0f * M : 0.0f, 0.0f);
		ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* First = BodyAt(World, Origin + FVector(3.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* Second = BodyAt(World, Origin + FVector(5.5f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		UCataclysmMovementSkill* Ash = User
			? Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Movement, TEXT("Demonic_Dagger_Movement"),
											 TEXT("Mode=Blink; Range=9; Radius=2; Burn=1"))
			: nullptr;
		if (!TestTrue(TEXT("set-up"), User && First && Second && Ash && User->GetMesh()))
		{
			return false;
		}
		Wear(User, UCataclysmMovementSkill::MovementBlinkFliesSecondsStat, 1.0f);
		const FVector Began = User->GetActorLocation();
		TestTrue(TEXT("Ashwalk is used"), UseAimedAt(User, Ash, Began + FVector(9.0f * M, 0.0f, 0.0f)));
		TestTrue(TEXT("set-up: it flies"), Ash->bFlying);
		const TArray<FCataclysmSkillVisuals::FAsked> Left = At(Answer, EMoment::Leave);
		if (TestEqual(TEXT("THE FIRE WHERE IT LEAVES COMES AT THE START"), Left.Num(), 1))
		{
			TestEqual(TEXT("there"), Left[0].At, Began, 1.0f);
		}
		TestEqual(TEXT("a cloud flies in its place"), At(Answer, EMoment::Carried).Num(), 1);
		TestTrue(TEXT("AND THE BODY IS NOT DRAWN"), User->GetMesh()->bHiddenInGame);
		// THE TEST MOVES THE BODY, 9 m in the second of the flight: a test world's clock moves no character, and what a flight crosses is
		// what lies between two places of it.
		const auto Fly = [World, User, Ash](const float Seconds)
		{
			constexpr float Step = 0.05f;
			for (int32 Left = FMath::RoundToInt(Seconds / Step); Left > 0; --Left)
			{
				if (Ash->bFlying)
				{
					User->SetActorLocation(User->GetActorLocation() + FVector(9.0f * M * Step, 0.0f, 0.0f));
				}
				CataclysmTestWorld::RunClock(World, Step);
			}
		};
		Fly(0.5f);
		TestTrue(TEXT("set-up: still in flight"), Ash->bFlying);
		TestTrue(TEXT("nor half way"), User->GetMesh()->bHiddenInGame);
		TestEqual(TEXT("nothing has arrived"), At(Answer, EMoment::Arrive).Num(), 0);
		if (bCutShort)
		{
			UCataclysmTargeting::AbilitySystemOf(User)->CancelAllAbilities();
			TestFalse(TEXT("CUT SHORT, THE BODY IS DRAWN AGAIN"), User->GetMesh()->bHiddenInGame);
			TestEqual(TEXT("and nothing arrives"), At(Answer, EMoment::Arrive).Num(), 0);
			continue;
		}
		Fly(1.0f);
		TestFalse(TEXT("set-up: it has landed"), Ash->bFlying || Ash->IsActive());
		TestEqual(TEXT("set-up: about nine metres on"), static_cast<float>(FVector::Dist2D(User->GetActorLocation(), Began)), 9.0f * M, 60.0f);
		TestFalse(TEXT("and the body is drawn again"), User->GetMesh()->bHiddenInGame);
		TestEqual(TEXT("each enemy it crossed caught fire once"), At(Answer, EMoment::Crossed).Num(), 2);
		TestEqual(TEXT("NOTHING MORE WHERE IT LEFT"), At(Answer, EMoment::Leave).Num(), 1);
		TestEqual(TEXT("and no line of fire over the way it flew"), At(Answer, EMoment::Way).Num(), 0);
		const TArray<FCataclysmSkillVisuals::FAsked> Came = At(Answer, EMoment::Arrive);
		if (TestEqual(TEXT("one arrival"), Came.Num(), 1))
		{
			TestEqual(TEXT("where it stands"), Came[0].At, User->GetActorLocation(), 1.0f);
		}
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsWoundThatBurstsTest,
							 "Cataclysm.SkillVisuals.EmberpiercesWoundFestersOnTheEnemyAndBurstsWhereItThenStands")

/** `strike_wound_bursts_percent` 60 within 2.5 m. The wounded enemy is moved 5 m away before the two seconds are over. */
bool FCataclysmSkillVisualsWoundThatBurstsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Enemy = BodyAt(World, FVector(1.5f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmStrikeSkill* Stab =
		User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, Heavy, EmberpierceCell) : nullptr;
	if (!TestTrue(TEXT("set-up"), User && Enemy && Stab))
	{
		return false;
	}
	Wear(User, UCataclysmStrikeSkill::StrikeWoundBurstsPercentStat, 60.0f, UCataclysmStrikeSkill::StrikeWoundBurstMetresStat, 2.5f);
	TestTrue(TEXT("Emberpierce is used"), UseAimedAt(User, Stab, Enemy->GetActorLocation()));
	CataclysmTestWorld::RunClock(World, 1.0f);
	const TArray<FCataclysmSkillVisuals::FAsked> Festers = At(Answer, EMoment::Fester);
	if (TestEqual(TEXT("THE WOUND SHOWS BEFORE IT BURSTS"), Festers.Num(), 1))
	{
		TestEqual(TEXT("on the enemy"), Festers[0].At, Enemy->GetActorLocation(), 1.0f);
	}
	TestEqual(TEXT("and has not burst after a second"), At(Answer, EMoment::Rupture).Num(), 0);
	Enemy->SetActorLocation(Enemy->GetActorLocation() + FVector(0.0f, 5.0f * M, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.6f);
	const TArray<FCataclysmSkillVisuals::FAsked> Bursts = At(Answer, EMoment::Rupture);
	if (TestEqual(TEXT("THEN IT BURSTS, ONCE"), Bursts.Num(), 1))
	{
		TestEqual(TEXT("where the enemy then stands"), static_cast<float>(FVector::Dist2D(Bursts[0].At, Enemy->GetActorLocation())), 0.0f, 5.0f);
		TestEqual(TEXT("as wide as it strikes"), Bursts[0].Scale, 1.0f, 0.01f);
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsStepTest,
							 "Cataclysm.SkillVisuals.AStepBehindTheNextEnemyAndAnImagePlacedFarOffEachLeaveAStreakOfAsh")

bool FCataclysmSkillVisualsStepTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	{
		// BOTH ENEMIES FACE AWAY FROM THE USER, so the stab comes from behind.
		FTestAnswer Answer(true);
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
		ACataclysmEnemyCharacter* Struck = BodyAt(World, FVector(1.5f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters);
		ACataclysmEnemyCharacter* Next = BodyAt(World, FVector(3.0f * M, 3.5f * M, 0.0f), ECataclysmTeam::Monsters);
		UCataclysmStrikeSkill* Stab =
			User ? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, Heavy, EmberpierceCell) : nullptr;
		if (!TestTrue(TEXT("set-up"), User && Struck && Next && Stab))
		{
			return false;
		}
		Wear(User, UCataclysmStrikeSkill::RearHitMovesBehindNextMetresStat, 6.0f);
		const FVector Began = User->GetActorLocation();
		TestTrue(TEXT("Emberpierce is used"), UseAimedAt(User, Stab, Struck->GetActorLocation()));
		CataclysmTestWorld::RunClock(World, 0.6f);
		const FVector Ended = User->GetActorLocation();
		TestTrue(TEXT("set-up: it has moved behind the next enemy"), FVector::Dist2D(Began, Ended) > M);
		const TArray<FCataclysmSkillVisuals::FAsked> Steps = At(Answer, EMoment::Step);
		if (TestEqual(TEXT("ONE STREAK"), Steps.Num(), 1))
		{
			TestEqual(TEXT("from where it stood"), Steps[0].At, Began, 1.0f);
			TestEqual(TEXT("to where it stands"), static_cast<float>(FVector::Dist2D(Steps[0].Toward, Ended)), 0.0f, 1.0f);
		}
	}
	for (const bool bWithTheRow : {false, true})
	{
		FTestAnswer Answer(true);
		ACataclysmEnemyCharacter* User =
			BodyAt(World, FVector(0.0f, (bWithTheRow ? 40.0f : 80.0f) * M, 0.0f), ECataclysmTeam::Players);
		UCataclysmMovementSkill* Echo = User
			? Grant<UCataclysmMovementSkill>(User, ECataclysmAbilitySlot::Special, TEXT("Demonic_Dagger_Special"),
											 TEXT("Mode=Recall; Range=14; Radius=3; Burn=1; EffectDuration=8"))
			: nullptr;
		if (!TestTrue(TEXT("set-up"), User && Echo))
		{
			return false;
		}
		if (bWithTheRow)
		{
			Wear(User, UCataclysmMovementSkill::MovementMarkAtAimMetresStat, 10.0f);
		}
		const FVector Aimed = User->GetActorLocation() + FVector(7.0f * M, 0.0f, 0.0f);
		TestTrue(TEXT("the image is left"), UseAimedAt(User, Echo, Aimed));
		TestEqual(TEXT("one image"), At(Answer, EMoment::Mark).Num(), 1);
		const TArray<FCataclysmSkillVisuals::FAsked> Steps = At(Answer, EMoment::Step);
		if (TestEqual(TEXT("ASH FLIES TO AN IMAGE PLACED AT THE AIM, and none to one left where the user stands"), Steps.Num(),
					  bWithTheRow ? 1 : 0)
			&& bWithTheRow)
		{
			TestEqual(TEXT("it ends at the image"), static_cast<float>(FVector::Dist2D(Steps[0].Toward, Aimed)), 0.0f, 1.0f);
			TestEqual(TEXT("where the image stands"), static_cast<float>(FVector::Dist2D(At(Answer, EMoment::Mark)[0].At, Aimed)), 0.0f, 1.0f);
		}
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsBowlsTest,
							 "Cataclysm.SkillVisuals.EachOfThreeBowlsFallsInWithItsOwnDust")

/** `slam_opens_bowls_in_a_line` 3: centres 6, 18 and 30 m ahead, half a second apart. */
bool FCataclysmSkillVisualsBowlsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	UCataclysmStrikeSkill* Break = User
		? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Ultimate, TEXT("Demonic_Warhammer_Ultimate"),
									   TEXT("Radius=12; Angle=360; Burn=1; Terrain=Pit; TerrainSize=12; TerrainDuration=12"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && Break))
	{
		return false;
	}
	Wear(User, UCataclysmStrikeSkill::SlamOpensBowlsInALineStat, 3.0f);
	TestTrue(TEXT("it is used"), UseAimedAt(User, Break, FVector(6.0f * M, 0.0f, 0.0f)));
	CataclysmTestWorld::RunClock(World, 2.5f);
	const TArray<FCataclysmSkillVisuals::FAsked> Falls = At(Answer, EMoment::Ground);
	if (TestEqual(TEXT("THREE BOWLS, THREE TIMES THE FLOOR FALLS IN"), Falls.Num(), 3))
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestEqual(TEXT("in its own middle"), static_cast<float>(Falls[Index].At.X), (6.0f + 12.0f * Index) * M, 5.0f);
			TestEqual(TEXT("as large as a bowl"), Falls[Index].Scale, 600.0f / 500.0f, 0.02f);
		}
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsTwelveTest,
							 "Cataclysm.SkillVisuals.TwelveEnemiesOfOneBlowShowItAndTheNearestAreNotTheOnesLeftOut")

bool FCataclysmSkillVisualsTwelveTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	const auto End = [](std::initializer_list<uint64> Began, int32 Most)
	{
		return FCataclysmSkillVisuals::HowManyToEnd(TArray<uint64>(Began), Most, /*ThisFrame=*/9);
	};
	TestEqual(TEXT("with room, none ends"), End({7, 8}, 3), 0);
	TestEqual(TEXT("full of older ones, the oldest ends"), End({7, 8, 9}, 3), 1);
	TestEqual(TEXT("FULL OF THIS BLOW'S, THE NEW ONE IS LEFT OUT"), End({9, 9, 9}, 3), static_cast<int32>(INDEX_NONE));
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		// THOSE WHOSE HIT IS NOT ON MANY: one enemy at a time (Subjugate too, by its row's MaxTargets=1), the user's own body, and the one
		// enemy that Blood and Iron strikes.
		const FString Row(Visual.SkillRow);
		if (Row == TEXT("War_All_Aura"))
		{
			continue;
		}
		if ((Visual.Moment == EMoment::Hit || Visual.Moment == EMoment::Wound) && Row != TEXT("Demonic_Dagger_Ultimate")
			&& Row != TEXT("Demonic_Dagger_Support") && Row != TEXT("Demonic_Staff_Ultimate"))
		{
			TestEqual(*(Row + TEXT(": twelve at once")), Visual.MostAtOnce, 12);
		}
	}

	// AND THE NEAREST IS ASKED FOR FIRST, whatever the order in which they were found.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players);
	for (const float Away : {8.0f, 3.0f, 11.0f, 5.0f, 2.0f})
	{
		BodyAt(World, FVector(0.0f, Away * M, 0.0f), ECataclysmTeam::Monsters);
	}
	UCataclysmStrikeSkill* Break = User
		? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Ultimate, TEXT("Demonic_Warhammer_Ultimate"),
									   TEXT("Radius=12; Angle=360; Burn=1"))
		: nullptr;
	if (!TestTrue(TEXT("set-up"), User && Break))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), UseAimedAt(User, Break, FVector(M, 0.0f, 0.0f)));
	CataclysmTestWorld::RunClock(World, 1.0f);
	const TArray<FCataclysmSkillVisuals::FAsked> Struck = At(Answer, EMoment::Hit);
	TestEqual(TEXT("each of the five"), Struck.Num(), 5);
	for (int32 Index = 1; Index < Struck.Num(); ++Index)
	{
		TestTrue(TEXT("each farther than the one before"), Struck[Index].At.Size2D() > Struck[Index - 1].At.Size2D());
	}
	return true;
}

CATACLYSM_SKILL_VISUALS_TEST(FCataclysmSkillVisualsHammerGlowTest,
							 "Cataclysm.SkillVisuals.AHeatedWeaponCoolsAtOnceWhenItsBlowIsGivenUpAndTheHandThatStrikesIsHeated")

bool FCataclysmSkillVisualsHammerGlowTest::RunTest(const FString&)
{
	using namespace CataclysmSkillVisualsTest;
	const FName Crush(TEXT("Demonic_Warhammer_Heavy"));
	const auto OnlyLeft = &ACataclysmPlayerCharacter::OnlyTheLeftHolds;
	TestTrue(TEXT("A HAMMER IN THE LEFT BESIDE A SWORD IN THE RIGHT is the one that strikes"), OnlyLeft(Crush, TEXT("Greatsword"), TEXT("Warhammer")));
	TestFalse(TEXT("with one in each hand the right one does"), OnlyLeft(Crush, TEXT("Warhammer"), TEXT("Warhammer")));
	TestFalse(TEXT("and so with one in the right"), OnlyLeft(Crush, TEXT("Warhammer"), TEXT("Greatsword")));

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FTestAnswer Answer(true);
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (const bool bGivenUp : {false, true})
	{
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector(0.0f, bGivenUp ? 50.0f * M : 0.0f, 0.0f), ECataclysmTeam::Players);
		UStaticMeshComponent* Hammer = User ? NewObject<UStaticMeshComponent>(User, TEXT("RightHandWeapon")) : nullptr;
		if (!TestTrue(TEXT("set-up"), Hammer && Shape))
		{
			return false;
		}
		Hammer->SetStaticMesh(Shape);
		Hammer->SetupAttachment(User->GetRootComponent());
		Hammer->RegisterComponent();
		FCataclysmSkillBodies::HeatWeapon(*User, Crush, TEXT("Demonic"), /*BlowInSeconds=*/0.8f);
		if (!TestNotNull(TEXT("set-up: it is heated"), Hammer->GetOverlayMaterial()))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 0.2f);
		if (bGivenUp)
		{
			FCataclysmSkillBodies::CoolWeapon(*User);
		}
		CataclysmTestWorld::RunClock(World, FCataclysmSkillBodies::CoolsInSeconds + 0.1f);
		TestEqual(bGivenUp ? TEXT("GIVEN UP, IT HAS COOLED before the blow would have come") : TEXT("otherwise it glows until the blow"),
				  Hammer->GetOverlayMaterial() == nullptr, bGivenUp);
	}
	return true;
}

#undef CATACLYSM_SKILL_VISUALS_TEST

#endif // WITH_AUTOMATION_TESTS
