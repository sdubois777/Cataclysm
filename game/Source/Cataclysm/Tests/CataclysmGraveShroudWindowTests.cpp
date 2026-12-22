// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "TimerManager.h"

/**
 * Issue #2885: GRAVE SHROUD, the Death Dagger's support, keeps its aura of Necrosis, and "for the first 5 seconds every hit
 * you land counts as from behind". The project owner said yes to both on 2026-12-21.
 *
 * EVERY ENEMY HERE FACES THE ONE THAT STRIKES IT, so by where they stand no blow is from behind: only the shroud can make
 * one. It stands 5 m away, outside the aura's 4 m, so the Necrosis adds nothing to what a blow takes.
 */
namespace CataclysmGraveShroudWindowTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;

	/** Grave Shroud's own row from 2026-12-21, verbatim, and the same without the new entry. */
	constexpr const TCHAR* ShroudCell =
		TEXT("Radius=4; Duration=6; Interval=1; Ailment=Necrosis; Immune=Slow, Stun; RearHitsSeconds=5");
	constexpr const TCHAR* ShroudCellBefore = TEXT("Radius=4; Duration=6; Interval=1; Ailment=Necrosis; Immune=Slow, Stun");
	constexpr const TCHAR* ShroudTags =
		TEXT("Item.Weapon.Dagger, Element.Death, Type.Buff, Type.AOE.Aura, Keyword.DoT.Necrosis, Slot.Support");

	/** A stab that reaches 6 m and deals 40% more from behind, as Gravepoint and Emberpierce do; and a shot that does. */
	constexpr const TCHAR* StabCell = TEXT("Radius=6; Angle=60; MaxTargets=1; MoreDamageFromBehind=40");
	constexpr const TCHAR* StabTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.Strike, Type.Melee, Slot.Heavy");
	constexpr const TCHAR* ShotCell = TEXT("Range=10; Radius=0.5; Speed=1800; MoreDamageFromBehind=40");
	constexpr const TCHAR* ShotTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.Projectile, Type.Ranged, Slot.Special");

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character on `Team`'s side at `Where`, facing `Yaw`, whose brain does nothing while the clock runs. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team, float Yaw)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator(0.0f, Yaw, 0.0f), Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (const AController* Brain = Made->GetController())
			{
				World->GetTimerManager().ClearAllTimersForObject(Brain);
			}
			UAbilitySystemComponent* System = Made->GetAbilitySystemComponent();
			if (System && Team == ECataclysmTeam::Players)
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			}
		}
		return Made;
	}

	/** What `Actor` has lost: its maximum health less its health. */
	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** A skill of class `T` on `Who` in `Slot`, with this cell, these tags and this percent, and no cooldown; or null. */
	template <typename T>
	T* Grant(ACataclysmEnemyCharacter* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags,
			 float DamagePercent)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Who);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = DamagePercent;
			Granted->CooldownOverride = 0.0f;
		}
		return Granted;
	}

	bool Use(const AActor* Who, const UGameplayAbility* Skill)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		return System && Skill && System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	/** Run the clock until this use of `Stab` is over, since a use still running can refuse the next. */
	void LetTheStabEnd(UWorld* World, const UCataclysmStrikeSkill* Stab)
	{
		for (int32 Beat = 0; Beat < 40 && Stab->IsActive(); ++Beat)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
	}

	/** Stab once: what `Struck` loses to it, with the clock stopped where the blow lands. Below nought when none lands. */
	float LosesToAStab(UWorld* World, const AActor* Who, const UCataclysmStrikeSkill* Stab, const AActor* Struck)
	{
		LetTheStabEnd(World, Stab);
		const float Before = LostBy(Struck);
		if (!Use(Who, Stab))
		{
			return -1.0f;
		}
		for (int32 Beat = 0; Beat < 20 && LostBy(Struck) <= Before; ++Beat)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		return LostBy(Struck) > Before ? LostBy(Struck) - Before : -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveShroudWindowTest,
	"Cataclysm.GraveShroudWindow.EveryHitCountsAsFromBehindForTheFirstFiveSecondsOfEachUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL, before the shroud: a stab at the face. In the shroud's first second the same stab takes 1.4 times as much. 4.9
 * seconds after it went up a hit still counts as from behind; 5.1 seconds after, with the shroud still up, it does not, and
 * the stab takes what it took before. A second use opens the window again, and ending that use closes it at once. THE
 * HOLDER'S OWN HITS: its Imp, in front of the enemy too, strikes nothing from behind. CONTROL: a shroud whose row states no
 * such seconds never counts one. Prints "GRAVE SHROUD".
 */
bool FCataclysmGraveShroudWindowTest::RunTest(const FString&)
{
	using namespace CataclysmGraveShroudWindowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	ACataclysmEnemyCharacter* User = BodyAt(World, FVector::ZeroVector, ECataclysmTeam::Players, 0.0f);
	ACataclysmEnemyCharacter* Facing = BodyAt(World, FVector(5.0f * M, 0.0f, 0.0f), ECataclysmTeam::Monsters, 180.0f);
	UCataclysmAuraSkill* Shroud = User
		? Grant<UCataclysmAuraSkill>(User, ECataclysmAbilitySlot::Support, ShroudCell, ShroudTags, 0.0f) : nullptr;
	UCataclysmStrikeSkill* Stab = User
		? Grant<UCataclysmStrikeSkill>(User, ECataclysmAbilitySlot::Heavy, StabCell, StabTags, 100.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a user with the shroud and a stab, and an enemy facing it"), Shroud && Stab && Facing)
		|| !TestTrue(TEXT("set-up: both cells are read"), Shroud->Params.bValid && Stab->Params.bValid))
	{
		return false;
	}

	const float Plain = LosesToAStab(World, User, Stab, Facing);
	LetTheStabEnd(World, Stab);
	if (!TestTrue(TEXT("set-up: a stab without the shroud lands"), Plain > 0.0f)
		|| !TestFalse(TEXT("CONTROL: and is not from behind"), UCataclysmSkillEffects::IsBehind(User, Facing))
		|| !TestTrue(TEXT("set-up: the shroud goes up"), Use(User, Shroud)))
	{
		return false;
	}
	const double WentUp = World->GetTimeSeconds();
	const auto SinceItWentUp = [World, WentUp] { return static_cast<float>(World->GetTimeSeconds() - WentUp); };

	TestTrue(TEXT("**AS IT GOES UP A HIT ON A FACE COUNTS AS FROM BEHIND**"), UCataclysmSkillEffects::IsBehind(User, Facing));
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(User, FVector(3.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false);
	if (TestNotNull(TEXT("set-up: an Imp of the holder's"), Imp))
	{
		TestFalse(TEXT("the holder's own hits: its Imp strikes nothing from behind"),
				  UCataclysmSkillEffects::IsBehind(Imp, Facing));
		Imp->Destroy();
	}
	const float Within = LosesToAStab(World, User, Stab, Facing);
	const float WithinAt = SinceItWentUp();
	CataclysmTestWorld::RunClock(World, 4.9f - SinceItWentUp());
	TestTrue(*FString::Printf(TEXT("%.2f seconds after, it still does"), SinceItWentUp()),
			 UCataclysmSkillEffects::IsBehind(User, Facing));
	CataclysmTestWorld::RunClock(World, 0.2f);
	TestTrue(TEXT("set-up: the shroud is still up"), Shroud->IsHeld());
	TestFalse(*FString::Printf(TEXT("**%.2f SECONDS AFTER, IT DOES NOT**"), SinceItWentUp()),
			  UCataclysmSkillEffects::IsBehind(User, Facing));
	const float After = LosesToAStab(World, User, Stab, Facing);
	const float AfterAt = SinceItWentUp();
	AddInfo(FString::Printf(TEXT("GRAVE SHROUD: a stab at a face takes %.2f without it, %.2f at %.2f seconds and %.2f at %.2f "
								 "seconds"),
							Plain, Within, WithinAt, After, AfterAt));
	TestTrue(TEXT("set-up: the shroud was still up as that stab landed"), Shroud->IsHeld());
	TestEqual(TEXT("**A STAB THAT DEALS 40% MORE FROM BEHIND DEALS IT TO A FACE IN THE WINDOW**"), Within / Plain, 1.4f, 0.005f);
	TestEqual(TEXT("**AND NOT AFTER IT**"), After / Plain, 1.0f, 0.005f);

	// A SECOND USE, after this one has run out, and ended early.
	CataclysmTestWorld::RunClock(World, 6.2f - SinceItWentUp());
	if (!TestFalse(TEXT("set-up: the shroud has run out"), Shroud->IsHeld())
		|| !TestTrue(TEXT("set-up: and goes up again"), Use(User, Shroud)))
	{
		return false;
	}
	TestTrue(TEXT("a second use counts its hits as from behind again"), UCataclysmSkillEffects::IsBehind(User, Facing));
	SystemOf(User)->CancelAbilityHandle(Shroud->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("set-up: ended early"), Shroud->IsHeld());
	TestFalse(TEXT("and ending it closes the window"), UCataclysmSkillEffects::IsBehind(User, Facing));

	// CONTROL: the row as it was.
	ACataclysmEnemyCharacter* Other = BodyAt(World, FVector(0.0f, 60.0f * M, 0.0f), ECataclysmTeam::Players, 0.0f);
	ACataclysmEnemyCharacter* FacingOther =
		BodyAt(World, FVector(5.0f * M, 60.0f * M, 0.0f), ECataclysmTeam::Monsters, 180.0f);
	UCataclysmAuraSkill* Before = Other
		? Grant<UCataclysmAuraSkill>(Other, ECataclysmAbilitySlot::Support, ShroudCellBefore, ShroudTags, 0.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a shroud whose row states no seconds goes up"), Before && FacingOther && Use(Other, Before)))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: and counts no hit as from behind"), UCataclysmSkillEffects::IsBehind(Other, FacingOther));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveShroudWindowShotTest,
	"Cataclysm.GraveShroudWindow.AShotOfTheHoldersCountsAsWellAndSoDoesABlowCastFromAnotherPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A SHOT that deals 40% more from behind, at a face 5 m away: 1.4 times as much with the shroud just gone up as without it.
 * AND WHAT A BLOW CAST FROM ANOTHER PLACE ASKS, a gadget's copy of a skill: with the shroud up, yes, though the place itself
 * is in front.
 */
bool FCataclysmGraveShroudWindowShotTest::RunTest(const FString&)
{
	using namespace CataclysmGraveShroudWindowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	float Loss[2] = {0.0f, 0.0f};
	for (const bool bShroud : {false, true})
	{
		const TCHAR* Which = bShroud ? TEXT("with the shroud") : TEXT("control, without it");
		const float Y = bShroud ? 60.0f * M : 0.0f;
		ACataclysmEnemyCharacter* User = BodyAt(World, FVector(0.0f, Y, 0.0f), ECataclysmTeam::Players, 0.0f);
		ACataclysmEnemyCharacter* Facing = BodyAt(World, FVector(5.0f * M, Y, 0.0f), ECataclysmTeam::Monsters, 180.0f);
		UCataclysmAuraSkill* Shroud = User
			? Grant<UCataclysmAuraSkill>(User, ECataclysmAbilitySlot::Support, ShroudCell, ShroudTags, 0.0f) : nullptr;
		UCataclysmProjectileSkill* Skill = User
			? Grant<UCataclysmProjectileSkill>(User, ECataclysmAbilitySlot::Special, ShotCell, ShotTags, 100.0f) : nullptr;
		ATargetPoint* There = World->SpawnActor<ATargetPoint>(FVector(5.0f * M, Y, 0.0f), FRotator::ZeroRotator);
		if (!TestTrue(FString::Printf(TEXT("set-up: a user, a shot and an enemy, %s"), Which),
					  Shroud && Skill && Facing && There)
			|| (bShroud && !TestTrue(TEXT("set-up: the shroud goes up"), Use(User, Shroud))))
		{
			return false;
		}
		Skill->ClickedTarget = There;
		if (!TestTrue(FString::Printf(TEXT("set-up: the shot is fired, %s"), Which), Use(User, Skill)))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Skill->InFlight.Get();
		if (!TestNotNull(FString::Printf(TEXT("set-up: and flies, %s"), Which), Shot))
		{
			return false;
		}
		for (int32 Steps = 0; Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		Loss[bShroud ? 1 : 0] = LostBy(Facing);
		TestFalse(FString::Printf(TEXT("set-up: the place it was fired from is in front of the enemy, %s"), Which),
				  UCataclysmSkillEffects::IsBehindFrom(User->GetActorLocation(), Facing));
		TestEqual(FString::Printf(TEXT("whether a blow judged from a place counts as from behind for the user, %s"), Which),
				  UCataclysmSkillEffects::CountsEveryHitAsFromBehind(User), bShroud);
	}
	if (!TestTrue(TEXT("set-up: the shot without the shroud struck"), Loss[0] > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("**THE SHOT DEALS ITS 40% MORE TO A FACE WHILE THE WINDOW IS OPEN**"), Loss[1] / Loss[0], 1.4f, 0.005f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmGraveShroudWindowReadTest,
	"Cataclysm.GraveShroudWindow.TheSecondsAreReadFromTheRowAndNoughtOrLessIsRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmGraveShroudWindowReadTest::RunTest(const FString&)
{
	using namespace CataclysmGraveShroudWindowTest;

	FString Error;
	const FCataclysmSkillShapeParams Read = UCataclysmSkillShapes::ParseParams(ShroudCell, &Error);
	TestTrue(*FString::Printf(TEXT("Grave Shroud's row is read: %s"), *Error), Read.bValid);
	TestEqual(TEXT("its window is 5 seconds"), Read.RearHitsSeconds, 5.0f);
	TestFalse(TEXT("which is not its own blows striking from behind"), Read.bRearHits);
	TestEqual(TEXT("and its 6 seconds are as before"), Read.Duration, 6.0f);
	TestEqual(TEXT("a row that states none has none"), UCataclysmSkillShapes::ParseParams(ShroudCellBefore).RearHitsSeconds, 0.0f);
	for (const TCHAR* Bad : {TEXT("0"), TEXT("-1")})
	{
		FString Why;
		const FString Cell = FString::Printf(TEXT("Radius=4; Duration=6; Interval=1; RearHitsSeconds=%s"), Bad);
		TestFalse(FString::Printf(TEXT("%s is refused"), *Cell), UCataclysmSkillShapes::ParseParams(Cell, &Why).bValid);
		TestTrue(FString::Printf(TEXT("and says why: %s"), *Why),
				 Why.Contains(FString::Printf(TEXT("RearHitsSeconds=%s must be above nought"), Bad)));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
