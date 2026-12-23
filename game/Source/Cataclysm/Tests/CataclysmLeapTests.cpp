// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A PLAYER'S LEAP TAKES 0.3 SECONDS (`UCataclysmMovementSkill::LeapSeconds`), and its blow comes at the end. The character is moved at the
 * press and the drawn body flies after it. A key is driven as the player controller drives one, as `Cataclysm.OneSkillAtATime.` does.
 */
namespace CataclysmLeapTest
{
	constexpr float M = 100.0f;
	const FVector Landing(8.0f * M, 0.0f, 0.0f);
	const TCHAR* const LeapCell = TEXT("Mode=Leap; Range=9; Radius=3");

	struct FLeaper
	{
		explicit FLeaper(UWorld* InWorld) : World(InWorld)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->ClearAllAbilities();
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 10.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			BodyRests = Player->GetMesh()->GetRelativeLocation();
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const { System->SetNumericAttributeBase(Attribute, Value); }

		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Params) const
		{
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Player);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Made = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Made)
			{
				Made->SkillName = TEXT("A Skill");
				Made->Params = UCataclysmSkillShapes::ParseParams(Params);
				Made->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.Melee, Slot.Movement"));
				Made->CooldownOverride = 30.0f;
				Made->FervourCostOverride = 0.0f;
			}
			return Made;
		}

		void Aim(UCataclysmSkillTemplate* Skill, const FVector& At) const
		{
			Skill->ClickedTarget = World->SpawnActor<ATargetPoint>(At, FRotator::ZeroRotator);
		}

		bool Leap(UCataclysmMovementSkill* Skill) const
		{
			Aim(Skill, Landing);
			return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
		}

		void Press(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		void Release(ECataclysmAbilitySlot Slot) const
		{
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Slot));
			Frame();
		}

		void Frame() const { Controller->PostProcessInput(1.0f / 60.0f, /*bGamePaused=*/false); }

		bool HasUsed(ECataclysmAbilitySlot Slot) const
		{
			return System->HasMatchingGameplayTag(UCataclysmSkillSlots::CooldownTag(Slot));
		}

		/** How far the drawn body is from where it rests on the character, in cm. */
		float BodyIsOff() const { return static_cast<float>(FVector::Dist(Player->GetMesh()->GetRelativeLocation(), BodyRests)); }

		float FromLanding() const { return static_cast<float>(FVector::Dist2D(Player->GetActorLocation(), Landing)); }

		UWorld* World = nullptr;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		FVector BodyRests = FVector::ZeroVector;
	};

	constexpr float Pool = 1000000.0f;

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Pool);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	float LostBy(const ACataclysmEnemyCharacter* Enemy)
	{
		const UAbilitySystemComponent* System = Enemy->GetAbilitySystemComponent();
		return Pool - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** The clock until `Skill` has struck, in steps of a hundredth, or -1 after a second. */
	float SecondsUntilStruck(UWorld* World, const ACataclysmEnemyCharacter* Enemy)
	{
		for (int32 Step = 1; Step <= 100; ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.01f, 0.01f);
			if (LostBy(Enemy) > 0.0f)
			{
				return Step * 0.01f;
			}
		}
		return -1.0f;
	}
}

#define CATACLYSM_LEAP_TEST(Class, Name)                                                                                               \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)            \
	bool Class::RunTest(const FString&)

#define CATACLYSM_LEAP_WORLD()                                                                                                         \
	using namespace CataclysmLeapTest;                                                                                                 \
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();                                                                   \
	if (!TestNotNull(TEXT("a world"), World))                                                                                          \
	{                                                                                                                                  \
		return false;                                                                                                                  \
	}                                                                                                                                  \
	ON_SCOPE_EXIT { World->DestroyWorld(false); };                                                                                     \
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);                                                                      \
	const FLeaper Leaper(World);                                                                                                       \
	if (!TestNotNull(TEXT("set-up: a player with an ability system"), Leaper.System))                                                  \
	{                                                                                                                                  \
		return false;                                                                                                                  \
	}

/** One enemy stays where the leap lands, one walks out in the air, one walks in. The body is above the ground on the way and back at the end. */
CATACLYSM_LEAP_TEST(FCataclysmLeapBlowTest, "Cataclysm.Leap.TheBlowFallsOnceAsItLandsOnWhoeverStandsThereThen")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* Stays = EnemyAt(World, Landing + FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* WalksOut = EnemyAt(World, Landing - FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* WalksIn = EnemyAt(World, Landing + FVector(9.0f * M, 0.0f, 0.0f));
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	if (!TestTrue(TEXT("set-up: three enemies and a leap"), Stays && WalksOut && WalksIn && Skill)
		|| !TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill)))
	{
		return false;
	}
	const float Takes = Skill->ScaledByAttackSpeed(UCataclysmMovementSkill::LeapSeconds);
	TestTrue(TEXT("it is in the air"), Skill->bInTheAir && UCataclysmMovementSkill::IsInTheAir(Leaper.Player));
	TestTrue(TEXT("the character stands where it lands"), Leaper.FromLanding() < 0.5f * M);
	TestTrue(TEXT("and its body is drawn where the leap began"), Leaper.BodyIsOff() > 7.0f * M);
	TestEqual(TEXT("NOBODY IS STRUCK AT THE PRESS"), LostBy(Stays), 0.0f);

	CataclysmTestWorld::RunClock(World, Takes * 0.5f, Takes * 0.1f);
	Leaper.Player->Tick(0.01f);
	TestTrue(TEXT("half way the body is above the ground"),
			 Leaper.Player->GetMesh()->GetRelativeLocation().Z - Leaper.BodyRests.Z > M);
	TestEqual(TEXT("and still nobody is struck"), LostBy(Stays), 0.0f);
	WalksOut->SetActorLocation(Landing - FVector(0.0f, 9.0f * M, 0.0f));
	WalksIn->SetActorLocation(Landing + FVector(2.0f * M, 0.0f, 0.0f));

	CataclysmTestWorld::RunClock(World, Takes * 0.7f, Takes * 0.1f);
	const float Once = LostBy(Stays);
	TestTrue(TEXT("IT STRIKES AS IT LANDS"), Once > 0.0f);
	TestEqual(TEXT("WHO WALKED OUT IS NOT STRUCK"), LostBy(WalksOut), 0.0f);
	TestTrue(TEXT("and who walked in is"), LostBy(WalksIn) > 0.0f);
	TestEqual(TEXT("the body is back on the character"), Leaper.BodyIsOff(), 0.0f, 0.01f);
	TestFalse(TEXT("and the use is over"), Skill->IsActive() || UCataclysmMovementSkill::IsInTheAir(Leaper.Player));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("ONCE AND NOT TWICE"), LostBy(Stays), Once, 0.01f);
	return true;
}

/** The same leap at the weapon's speed and at twice that. */
CATACLYSM_LEAP_TEST(FCataclysmLeapSpeedTest, "Cataclysm.Leap.AttackSpeedShortensIt")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Landing);
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	if (!TestTrue(TEXT("set-up: an enemy and a leap"), Enemy && Skill))
	{
		return false;
	}
	const FGameplayAttribute Speed = UCataclysmCombatAttributeSet::GetAttackSpeedAttribute();
	const float Was = Leaper.System->GetNumericAttribute(Speed);
	const float Expected = Skill->ScaledByAttackSpeed(UCataclysmMovementSkill::LeapSeconds);
	TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill));
	TestEqual(TEXT("the blow comes when the leap ends"), SecondsUntilStruck(World, Enemy), Expected, 0.021f);

	Leaper.Set(Speed, Was * 2.0f);
	CataclysmTestWorld::RunClock(World, 31.0f, 0.5f);
	Enemy->SetHealth(Pool);
	Leaper.Player->SetActorLocation(FVector::ZeroVector);
	TestTrue(TEXT("set-up: it is used again"), Leaper.Leap(Skill));
	TestEqual(TEXT("AT TWICE THE SPEED IT COMES IN HALF THE TIME"), SecondsUntilStruck(World, Enemy), Expected * 0.5f, 0.021f);
	return true;
}

/** A strike's key, and a blink's, which waits for no other skill, go down in the air. */
CATACLYSM_LEAP_TEST(FCataclysmLeapKeyTest, "Cataclysm.Leap.AKeyPressedInTheAirIsCarriedOutOnLanding")
{
	CATACLYSM_LEAP_WORLD();
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	UCataclysmStrikeSkill* Strike = Leaper.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=2; Angle=90"));
	UCataclysmMovementSkill* Blink = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Special,
																		   TEXT("Mode=Blink; Range=4; Radius=1"));
	if (!TestTrue(TEXT("set-up: a leap, a strike and a blink"), Skill && Strike && Blink))
	{
		return false;
	}
	Leaper.Aim(Skill, Landing);
	Leaper.Press(ECataclysmAbilitySlot::Movement);
	TestTrue(TEXT("set-up: the key began the leap"), Skill->bInTheAir);
	Leaper.Press(ECataclysmAbilitySlot::Heavy);
	Leaper.Release(ECataclysmAbilitySlot::Heavy);
	TestFalse(TEXT("the strike does not begin in the air"), Leaper.HasUsed(ECataclysmAbilitySlot::Heavy));
	TestTrue(TEXT("it is saved"), Leaper.System->SavedPressHandle() == Strike->GetCurrentAbilitySpecHandle());
	Leaper.Press(ECataclysmAbilitySlot::Special);
	Leaper.Release(ECataclysmAbilitySlot::Special);
	TestFalse(TEXT("NOR DOES A BLINK, which waits for no other skill"), Leaper.HasUsed(ECataclysmAbilitySlot::Special));

	CataclysmTestWorld::RunClock(World, 0.5f);
	Leaper.Aim(Blink, Landing + FVector(3.0f * M, 0.0f, 0.0f));
	Leaper.Frame();
	TestTrue(TEXT("THE LATEST PRESS IS CARRIED OUT ON LANDING, with no key down"), Leaper.HasUsed(ECataclysmAbilitySlot::Special));
	TestFalse(TEXT("and nothing is saved after it"), Leaper.System->HasASavedPress());
	return true;
}

/** Open Grave's leap back, asked for in the air: the key comes up and goes down again before the landing. A held key asks for nothing. */
CATACLYSM_LEAP_TEST(FCataclysmLeapBackTest, "Cataclysm.Leap.ItsOwnKeyPressedAgainInTheAirLeapsBackOnLandingAndAHeldKeyDoesNot")
{
	CATACLYSM_LEAP_WORLD();
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	if (!TestNotNull(TEXT("set-up: a leap"), Skill))
	{
		return false;
	}
	TMap<FName, FCataclysmStatInputs> Inputs;
	FCataclysmStatModifier Line;
	Line.Bucket = ECataclysmStatBucket::Flat;
	Line.Source = ECataclysmModifierSource::Enchantment;
	Line.Value = 6.0f;
	FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(UCataclysmMovementSkill::MovementReturnsWithinSecondsStat));
	Stat.Base = 0.0f;
	Stat.Modifiers.Add(Line);
	Leaper.System->SetStatInputs(MoveTemp(Inputs));
	Skill->CooldownOverride = 1.0f;

	for (const bool bPressedAgain : {false, true})
	{
		const FString What = bPressedAgain ? TEXT("PRESSED AGAIN: ") : TEXT("held: ");
		Leaper.Player->SetActorLocation(FVector::ZeroVector);
		Leaper.Aim(Skill, Landing);
		Leaper.Press(ECataclysmAbilitySlot::Movement);
		TestTrue(*(What + TEXT("set-up: it is in the air")), Skill->bInTheAir);
		if (bPressedAgain)
		{
			Leaper.Release(ECataclysmAbilitySlot::Movement);
		}
		Leaper.Press(ECataclysmAbilitySlot::Movement);
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestEqual(*(What + TEXT("the player ends where")), Leaper.FromLanding() < M, !bPressedAgain);
		TestEqual(*(What + TEXT("the way back stays open")), Skill->IsActive() && Skill->bMayReturn, !bPressedAgain);
		Leaper.Release(ECataclysmAbilitySlot::Movement);
		CataclysmTestWorld::RunClock(World, 7.0f);
	}
	return true;
}

/** Ended in the air, as a stun or a death ends it. */
CATACLYSM_LEAP_TEST(FCataclysmLeapCutShortTest, "Cataclysm.Leap.CutShortInTheAirItStrikesNobodyAndTheBodyIsBackOnTheCharacter")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Landing);
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	if (!TestTrue(TEXT("set-up: an enemy and a leap"), Enemy && Skill) || !TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: its body is in the air"), Leaper.BodyIsOff() > M);
	Leaper.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
	TestFalse(TEXT("it is over"), Skill->IsActive() || Skill->bInTheAir);
	TestEqual(TEXT("THE BODY IS BACK ON THE CHARACTER"), Leaper.BodyIsOff(), 0.0f, 0.01f);
	TestTrue(TEXT("which stands where it would have landed"), Leaper.FromLanding() < M);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("AND NOBODY IS STRUCK"), LostBy(Enemy), 0.0f);
	return true;
}

/** A trap and a gadget have no body to fly (`bFreeRepeatHasOrigin`), so their blow is not late. */
CATACLYSM_LEAP_TEST(FCataclysmLeapDeviceTest, "Cataclysm.Leap.ATrapsOrAGadgetsBlowIsNotLate")
{
	CATACLYSM_LEAP_WORLD();
	const FVector Device(0.0f, 6.0f * M, 0.0f);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Device + FVector(4.0f * M, 0.0f, 0.0f));
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	if (!TestTrue(TEXT("set-up: an enemy and a leap"), Enemy && Skill))
	{
		return false;
	}
	Skill->bFreeRepeat = true;
	Skill->FreeRepeatAim = Enemy->GetActorLocation();
	Skill->bFreeRepeatHasOrigin = true;
	Skill->FreeRepeatOrigin = Device;
	TestFalse(TEXT("it takes no time"), Skill->TakesTimeInTheAir());
	TestTrue(TEXT("it is used"), Leaper.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle()));
	TestFalse(TEXT("nothing is in the air"), UCataclysmMovementSkill::IsInTheAir(Leaper.Player));
	TestEqual(TEXT("the player's body stays"), Leaper.BodyIsOff(), 0.0f, 0.01f);
	TestTrue(TEXT("THE BLOW HAS FALLEN ALREADY"), LostBy(Enemy) > 0.0f);
	TestFalse(TEXT("and the use is over"), Skill->IsActive());
	return true;
}

#undef CATACLYSM_LEAP_WORLD
#undef CATACLYSM_LEAP_TEST

#endif // WITH_AUTOMATION_TESTS
