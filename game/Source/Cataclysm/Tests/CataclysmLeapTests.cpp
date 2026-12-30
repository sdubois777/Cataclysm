// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonStairs.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSkip.h"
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

		/** The whole of what this player wears and has: one line of a stat, with its base and one row, or none for a value of nought. */
		void Wears(const TCHAR* Stat, float Base, ECataclysmStatBucket Bucket, float Value, const TCHAR* Tag = nullptr) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = Base;
			if (Value != 0.0f)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = Bucket;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Value;
				if (Tag)
				{
					Row.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(Tag)));
				}
				Line.Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Inputs));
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

		/** One frame. The keys in `Held` are pressed again in it, as the binding presses a key that is held. */
		void Frame() const
		{
			for (const ECataclysmAbilitySlot Slot : Held)
			{
				System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Slot));
			}
			Controller->PostProcessInput(1.0f / 60.0f, /*bGamePaused=*/false);
		}

		/** The key of `Slot` goes down and stays down. */
		void Hold(ECataclysmAbilitySlot Slot) const
		{
			Held.Add(Slot);
			Frame();
		}

		void Tap(ECataclysmAbilitySlot Slot) const
		{
			Press(Slot);
			Release(Slot);
		}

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
		mutable TArray<ECataclysmAbilitySlot> Held;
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
	const TCHAR* const Speed = TEXT("attack_speed");
	Leaper.Wears(Speed, 1.0f, ECataclysmStatBucket::Increased, 0.0f);
	const float Expected = Skill->ScaledByAttackSpeed(UCataclysmMovementSkill::LeapSeconds);
	TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill));
	TestEqual(TEXT("the blow comes when the leap ends"), SecondsUntilStruck(World, Enemy), Expected, 0.021f);

	Leaper.Wears(Speed, 1.0f, ECataclysmStatBucket::Increased, 100.0f);
	if (!TestEqual(TEXT("set-up: the skill's own time is halved"), Skill->ScaledByAttackSpeed(UCataclysmMovementSkill::LeapSeconds),
				   Expected * 0.5f, 0.001f))
	{
		return false;
	}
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
	Leaper.Wears(UCataclysmMovementSkill::MovementReturnsWithinSecondsStat, 0.0f, ECataclysmStatBucket::Flat, 6.0f);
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

/** The leap's own key and a strike's, each pressed in the air after the other. The owner, 2026-12-12: "Save the latest press". */
CATACLYSM_LEAP_TEST(FCataclysmLeapLatestKeyTest, "Cataclysm.Leap.OfItsOwnKeyAndAnotherTheLatestPressedInTheAirIsCarriedOut")
{
	for (const bool bItsOwnLast : {false, true})
	{
		CATACLYSM_LEAP_WORLD();
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
		UCataclysmStrikeSkill* Strike = Leaper.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=2; Angle=90"));
		if (!TestTrue(TEXT("set-up: a leap and a strike"), Skill && Strike))
		{
			return false;
		}
		const FString What = bItsOwnLast ? TEXT("ITS OWN KEY LAST: ") : TEXT("the strike's key last: ");
		Leaper.Wears(UCataclysmMovementSkill::MovementReturnsWithinSecondsStat, 0.0f, ECataclysmStatBucket::Flat, 6.0f);
		Leaper.Aim(Skill, Landing);
		Leaper.Press(ECataclysmAbilitySlot::Movement);
		Leaper.Release(ECataclysmAbilitySlot::Movement);
		TestTrue(*(What + TEXT("set-up: it is in the air")), Skill->bInTheAir);
		for (const bool bItsOwn : {!bItsOwnLast, bItsOwnLast})
		{
			Leaper.Press(bItsOwn ? ECataclysmAbilitySlot::Movement : ECataclysmAbilitySlot::Heavy);
			Leaper.Release(bItsOwn ? ECataclysmAbilitySlot::Movement : ECataclysmAbilitySlot::Heavy);
		}
		CataclysmTestWorld::RunClock(World, 0.5f);
		Leaper.Frame();
		TestEqual(*(What + TEXT("the player has leapt back")), Leaper.FromLanding() > M, bItsOwnLast);
		TestEqual(*(What + TEXT("the strike is made")), Leaper.HasUsed(ECataclysmAbilitySlot::Heavy), !bItsOwnLast);
	}
	return true;
}

/** A key that places a trap, pressed in the air: one trap, where the player lands, and none before. */
CATACLYSM_LEAP_TEST(FCataclysmLeapTrapKeyTest, "Cataclysm.Leap.ATrapsKeyPressedInTheAirPlacesItOnLanding")
{
	CATACLYSM_LEAP_WORLD();
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	UCataclysmStrikeSkill* Strike = Leaper.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=2; Angle=90"));
	if (!TestTrue(TEXT("set-up: a leap and a strike"), Skill && Strike))
	{
		return false;
	}
	Leaper.Wears(UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat, 0.0f, ECataclysmStatBucket::Flat, 1.0f, TEXT("Slot.Heavy"));
	TestTrue(TEXT("set-up: the Heavy key places a trap"), Leaper.System->SlotIsASkillTrap(ECataclysmAbilitySlot::Heavy));
	Leaper.Aim(Skill, Landing);
	Leaper.Press(ECataclysmAbilitySlot::Movement);
	TestTrue(TEXT("set-up: it is in the air"), Skill->bInTheAir);
	Leaper.Press(ECataclysmAbilitySlot::Heavy);
	Leaper.Press(ECataclysmAbilitySlot::Heavy);
	Leaper.Release(ECataclysmAbilitySlot::Heavy);
	TestEqual(TEXT("NO TRAP IS PLACED IN THE AIR"), ACataclysmMinion::SkillTrapsOf(Leaper.Player).Num(), 0);
	TestTrue(TEXT("its press is saved"), Leaper.System->HasASavedPress());
	CataclysmTestWorld::RunClock(World, 0.5f);
	Leaper.Frame();
	Leaper.Frame();
	TestEqual(TEXT("ONE IS PLACED ON LANDING"), ACataclysmMinion::SkillTrapsOf(Leaper.Player).Num(), 1);
	TestFalse(TEXT("and nothing is saved after it"), Leaper.System->HasASavedPress());
	TestTrue(TEXT("the key may be pressed again"), Leaper.System->SkillTrapSlotsHeldDown.IsEmpty());
	return true;
}

/**
 * Another skill's key is held down through the whole leap, and a trap's key or the leap's own is tapped in the air. The owner's "Save the
 * latest press": a held key makes no new press. THE CONTROL: held alone, it is the one that is kept.
 */
CATACLYSM_LEAP_TEST(FCataclysmLeapHeldKeyTest, "Cataclysm.Leap.AKeyHeldThroughItTakesThePlaceOfNoKeyTappedInTheAir")
{
	enum class ETapped { Nothing, ATrap, ItsOwn };
	for (const ETapped Tapped : {ETapped::Nothing, ETapped::ATrap, ETapped::ItsOwn})
	{
		CATACLYSM_LEAP_WORLD();
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
		UCataclysmStrikeSkill* Trap = Leaper.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Radius=2; Angle=90"));
		UCataclysmStrikeSkill* Strike = Leaper.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, TEXT("Radius=2; Angle=90"));
		if (!TestTrue(TEXT("set-up: a leap and two strikes"), Skill && Trap && Strike))
		{
			return false;
		}
		if (Tapped == ETapped::ATrap)
		{
			Leaper.Wears(UCataclysmAbilitySystemComponent::SkillSlotIsATrapStat, 0.0f, ECataclysmStatBucket::Flat, 1.0f, TEXT("Slot.Heavy"));
		}
		else
		{
			Leaper.Wears(UCataclysmMovementSkill::MovementReturnsWithinSecondsStat, 0.0f, ECataclysmStatBucket::Flat, 6.0f);
		}
		Leaper.Aim(Skill, Landing);
		Leaper.Hold(ECataclysmAbilitySlot::Special);
		TestTrue(TEXT("set-up: the held key's skill is used at once"), Leaper.HasUsed(ECataclysmAbilitySlot::Special));
		Leaper.Tap(ECataclysmAbilitySlot::Movement);
		TestTrue(TEXT("set-up: it is in the air"), Skill->bInTheAir);
		Leaper.Frame();
		TestTrue(TEXT("CONTROL: with no other press the held key is kept"),
				 Leaper.System->SavedPressHandle() == Strike->GetCurrentAbilitySpecHandle());
		if (Tapped != ETapped::Nothing)
		{
			Leaper.Tap(Tapped == ETapped::ATrap ? ECataclysmAbilitySlot::Heavy : ECataclysmAbilitySlot::Movement);
			Leaper.Frame();
			TestFalse(TEXT("A TAPPED ONE TAKES ITS PLACE"), Leaper.System->SavedPressHandle() == Strike->GetCurrentAbilitySpecHandle());
		}
		CataclysmTestWorld::RunClock(World, 0.5f);
		Leaper.Frame();
		Leaper.Frame();
		TestEqual(TEXT("the trap's key tapped: ONE TRAP"), ACataclysmMinion::SkillTrapsOf(Leaper.Player).Num(), Tapped == ETapped::ATrap ? 1 : 0);
		TestEqual(TEXT("its own key tapped: THE PLAYER HAS LEAPT BACK"), Leaper.FromLanding() > M, Tapped == ETapped::ItsOwn);
	}
	return true;
}

/** A thrown knife that its thrower goes to at a second press, pressed in the air: gone to on landing and not before, by a tap alone. */
CATACLYSM_LEAP_TEST(FCataclysmLeapRunningSkillTest, "Cataclysm.Leap.ARunningSkillsSecondPressInTheAirIsHandedToItOnLanding")
{
	for (const bool bTapped : {false, true})
	{
		CATACLYSM_LEAP_WORLD();
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
		UCataclysmProjectileSkill* Knife = Leaper.Grant<UCataclysmProjectileSkill>(
			ECataclysmAbilitySlot::Special, TEXT("Range=12; Radius=1; Pierce=99; Returns=1; Speed=2400"));
		if (!TestTrue(TEXT("set-up: a leap and a knife"), Skill && Knife))
		{
			return false;
		}
		const FString What = bTapped ? TEXT("TAPPED: ") : TEXT("held: ");
		Leaper.Wears(UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 0.0f, ECataclysmStatBucket::Flat, 1.0f);
		Leaper.Aim(Knife, FVector(0.0f, -8.0f * M, 0.0f));
		Leaper.Hold(ECataclysmAbilitySlot::Special);
		// THE CLOCK MOVES NO SHOT, so the knife stays where it left the hand, and its use goes on.
		CataclysmTestWorld::RunClock(World, 1.0f);
		if (!TestTrue(*(What + TEXT("set-up: the knife is out")), Knife->IsActive() && Knife->InFlight))
		{
			return false;
		}
		Leaper.Aim(Skill, Landing);
		Leaper.Tap(ECataclysmAbilitySlot::Movement);
		TestTrue(*(What + TEXT("set-up: it is in the air")), Skill->bInTheAir);
		if (bTapped)
		{
			Leaper.Held.Reset();
			Leaper.Release(ECataclysmAbilitySlot::Special);
			Leaper.Tap(ECataclysmAbilitySlot::Special);
		}
		Leaper.Frame();
		TestFalse(*(What + TEXT("THE KNIFE IS NOT GONE TO IN THE AIR")), Knife->bWentToTheShot);
		TestEqual(*(What + TEXT("whether the press is kept")),
				  Leaper.System->SavedPressHandle() == Knife->GetCurrentAbilitySpecHandle(), bTapped);
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestTrue(*(What + TEXT("the leap lands where it was going")), Leaper.FromLanding() < M);
		Leaper.Frame();
		TestEqual(*(What + TEXT("whether it is gone to on landing")), Knife->bWentToTheShot, bTapped);
		TestFalse(*(What + TEXT("nothing is saved after it")), Leaper.System->HasASavedPress());
	}
	return true;
}

/** Onto the stairs: they wait until the blow has fallen. */
CATACLYSM_LEAP_TEST(FCataclysmLeapStairsTest, "Cataclysm.Leap.StairsWaitUntilItHasLanded")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Landing + FVector(0.0f, 2.0f * M, 0.0f));
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	ACataclysmDungeonStairs* Stairs = World->SpawnActor<ACataclysmDungeonStairs>();
	if (!TestTrue(TEXT("set-up: an enemy, a leap and stairs"), Enemy && Skill && Stairs))
	{
		return false;
	}
	// ON THE FLOOR, as the dungeon puts them: under the feet, and not at the height of the character's middle.
	Stairs->PlaceAt(Landing - FVector(0.0f, 0.0f, Leaper.Player->GetSimpleCollisionHalfHeight()));
	// AND NOT IN THE WAY: solid steps put a body that is set down on them beside them, 238 cm from their middle, which is out of their reach.
	Stairs->SetActorEnableCollision(false);
	TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill));
	TestTrue(TEXT("set-up: the player stands within their reach"), Stairs->IsWithinReach(Leaper.Player->GetActorLocation()));
	TestFalse(TEXT("THEY DO NOT TAKE A PLAYER IN THE AIR"), Stairs->LookForThePlayer());
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestTrue(TEXT("the blow falls beside them"), LostBy(Enemy) > 0.0f);
	TestTrue(TEXT("and then they take the player"), Stairs->LookForThePlayer());
	return true;
}

/**
 * Put at a floor's entrance in the air, as the dungeon puts a player: neither place is struck. Pushed, or moved by the move of the worn row
 * "Teleport to a random location within 4 meters when hit": the blow falls where the character then stands.
 */
CATACLYSM_LEAP_TEST(FCataclysmLeapElsewhereTest,
					"Cataclysm.Leap.PutOnAFloorInTheAirItStrikesNobodyAndPushedOrTeleportedByAnItemItStrikesWhereItThenStands")
{
	enum class EMoved { ByTheDungeon, ByAPush, ByAnItem };
	for (const EMoved Moved : {EMoved::ByTheDungeon, EMoved::ByAPush, EMoved::ByAnItem})
	{
		CATACLYSM_LEAP_WORLD();
		// FOUR METRES, the row's, along +Y. The two enemies stand on either side, each six metres from the other place.
		const FVector Elsewhere = Landing + FVector(0.0f, 4.0f * M, 0.0f);
		ACataclysmEnemyCharacter* There = EnemyAt(World, Elsewhere + FVector(0.0f, 2.0f * M, 0.0f));
		ACataclysmEnemyCharacter* WhereItWent = EnemyAt(World, Landing - FVector(0.0f, 2.0f * M, 0.0f));
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
		if (!TestTrue(TEXT("set-up: two enemies and a leap"), There && WhereItWent && Skill)
			|| !TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill)))
		{
			return false;
		}
		const FString What = Moved == EMoved::ByTheDungeon ? TEXT("PUT ON A FLOOR: ") : Moved == EMoved::ByAPush ? TEXT("pushed: ") : TEXT("BY AN ITEM: ");
		CataclysmTestWorld::RunClock(World, 0.1f);
		if (Moved == EMoved::ByAPush)
		{
			Leaper.Player->SetActorLocation(Elsewhere);
		}
		else if (Moved == EMoved::ByAnItem)
		{
			// THE POINT PINNED, as the row's own test pins it: along +Y, the whole of its metres.
			IConsoleVariable* const Degrees = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.TeleportRandomlyDegrees"));
			IConsoleVariable* const Share = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.TeleportRandomlyShare"));
			if (!TestTrue(TEXT("set-up: the point can be pinned"), Degrees && Share))
			{
				return false;
			}
			const float DegreesWere = Degrees->GetFloat();
			const float ShareWas = Share->GetFloat();
			ON_SCOPE_EXIT
			{
				Degrees->Set(DegreesWere, ECVF_SetByConsole);
				Share->Set(ShareWas, ECVF_SetByConsole);
			};
			Degrees->Set(90.0f, ECVF_SetByConsole);
			Share->Set(1.0f, ECVF_SetByConsole);
			TestTrue(TEXT("set-up: the row's move moves it"), Leaper.System->TeleportTheWearerRandomly(4.0f));
		}
		else
		{
			TestTrue(TEXT("set-up: it is put there"), Leaper.Player->TeleportTo(Elsewhere, FRotator::ZeroRotator, false, true));
			Leaper.Player->NotePutOnAFloor();
			TestEqual(TEXT("its body stands there at once"), Leaper.BodyIsOff(), 0.0f, 0.01f);
		}
		TestTrue(*(What + TEXT("set-up: it stands there")), FVector::Dist2D(Leaper.Player->GetActorLocation(), Elsewhere) < 0.5f * M);
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(*(What + TEXT("whether it strikes where it is now")), LostBy(There) > 0.0f, Moved != EMoved::ByTheDungeon);
		TestEqual(*(What + TEXT("where it was going nobody is struck")), LostBy(WhereItWent), 0.0f);
		TestFalse(*(What + TEXT("the use is over")), Skill->IsActive());
	}
	return true;
}

/** The clip in the air of a leap made slower: it lasts as long as the leap and does not begin to fade before its end. */
CATACLYSM_LEAP_TEST(FCataclysmLeapClipTest, "Cataclysm.Leap.TheMovementInTheAirLastsAsLongAsTheLeapAndHoldsItsLastPose")
{
	CATACLYSM_LEAP_WORLD();
	const FName Row(TEXT("Demonic_Greataxe_Movement"));
	const FCataclysmSkillMovement* Movement = FCataclysmSkillMovements::Find(Row, ECataclysmMovementPart::Air, 0);
	if (!TestNotNull(TEXT("Infernal Plunge has a movement in the air"), Movement))
	{
		return false;
	}
	const UAnimSequence* Clip = FCataclysmSkillMovements::ClipAt(Movement->Path);
	UAnimInstance* Body = Leaper.Player->GetMesh()->GetAnimInstance();
	if (!Clip || !Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the clip or the body it moves is not here"));
		return true;
	}
	const float Leap = Clip->GetPlayLength() * 2.0f;
	TestTrue(TEXT("it plays"), Leaper.Player->PlaySkillMovement(Row, ECataclysmMovementPart::Air, Leap));
	const FAnimMontageInstance* Playing = Body->GetActiveMontageInstance();
	if (!TestTrue(TEXT("as a montage"), Playing && Playing->Montage))
	{
		return false;
	}
	TestEqual(TEXT("IT LASTS AS LONG AS THE LEAP"), Playing->Montage->GetPlayLength() / (Playing->GetPlayRate() * Playing->Montage->RateScale), Leap, 0.02f);
	TestEqual(TEXT("AND BEGINS TO FADE ONLY AT ITS END"), Playing->Montage->BlendOutTriggerTime, 0.0f);
	Leaper.Player->StopTheMovement(0.0f);
	TestNull(TEXT("a leap cut short ends it"), Body->GetActiveMontageInstance());
	return true;
}

/**
 * Ended in the air, as a hit under the row that cancels skills or an Ultimate used for a lethal hit ends it. A STUN OR A DEATH DOES NOT:
 * the blow falls.
 */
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

/**
 * WHAT FOLLOWS A LEAP STARTS WHEN IT HAS LANDED, as behind a swing (`UCataclysmAbilitySystemComponent::CastAfterTheUse`): a leap has no swing
 * that waits, so it says itself that its blow is to come. It is let go with a leap cut short. And another use's blow that is given up
 * meanwhile stops no clip of the leap.
 */
CATACLYSM_LEAP_TEST(FCataclysmLeapFollowersTest, "Cataclysm.Leap.WhatFollowsItStartsAfterTheLandingAndABlowGivenUpDoesNotStopItsMovement")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Landing);
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, LeapCell);
	if (!TestTrue(TEXT("set-up: an enemy and a leap"), Enemy && Skill))
	{
		return false;
	}
	Skill->CooldownOverride = 0.0f;
	FString Order;
	float LostAsItStarted = 0.0f;
	const auto Follow = [&]()
	{
		UCataclysmAbilitySystemComponent::FFollowsTheUse Next;
		Next.Skill.Name = TEXT("Heavy");
		Next.Skill.Shape = ECataclysmSkillShape::Strike;
		Next.Skill.Slot = ECataclysmAbilitySlot::Heavy;
		Next.Skill.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=360"));
		Next.Skill.Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Element.Demonic, Type.Melee"));
		Next.Aim = Landing;
		Next.Then = [&, Enemy](bool bStarted)
		{
			Order += bStarted ? TEXT("a") : TEXT("-");
			LostAsItStarted = LostBy(Enemy);
		};
		return Leaper.System->CastAfterTheUse(MoveTemp(Next));
	};

	if (!TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill)) || !TestTrue(TEXT("set-up: and in the air"), Skill->bInTheAir))
	{
		return false;
	}
	TestTrue(TEXT("what follows it is taken"), Follow());
	CataclysmTestWorld::RunClock(World, UCataclysmMovementSkill::LeapSeconds * 0.5f);
	TestEqual(TEXT("NOTHING STARTS IN THE AIR"), Order, FString());
	TestFalse(TEXT("and it is no key pressed there"), UCataclysmMovementSkill::ItsOwnKeyWaitsInTheAir(Leaper.Player) || Leaper.System->HasASavedPress());

	// ANOTHER USE'S BLOW IS GIVEN UP MEANWHILE.
	const FCataclysmSkillMovement* Movement = FCataclysmSkillMovements::Find(TEXT("Demonic_Greataxe_Movement"), ECataclysmMovementPart::Air, 0);
	UAnimInstance* Body = Leaper.Player->GetMesh()->GetAnimInstance();
	if (Movement && Body && FCataclysmSkillMovements::ClipAt(Movement->Path))
	{
		Leaper.Player->PlaySkillMovement(TEXT("Demonic_Greataxe_Movement"), ECataclysmMovementPart::Air, 1.0f);
		Leaper.Player->BreakOffTheSwing();
		TestNotNull(TEXT("ITS MOVEMENT GOES ON"), Body->GetActiveMontageInstance());
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the clip or the body it moves is not here"));
	}

	CataclysmTestWorld::RunClock(World, UCataclysmMovementSkill::LeapSeconds);
	TestEqual(TEXT("IT STARTS ONCE THE LEAP HAS LANDED"), Order, FString(TEXT("a")));
	TestTrue(TEXT("and its blow has fallen by then"), LostAsItStarted > 0.0f);
	CataclysmTestWorld::RunClock(World, 3.0f);

	// CUT SHORT IN THE AIR.
	Order.Reset();
	Leaper.Player->SetActorLocation(FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: it is used again"), Leaper.Leap(Skill)) || !TestTrue(TEXT("set-up: and in the air again"), Skill->bInTheAir))
	{
		return false;
	}
	Follow();
	Leaper.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
	TestEqual(TEXT("WHAT WAITED FOR ITS BLOW IS LET GO"), Order, FString(TEXT("-")));
	TestEqual(TEXT("and nothing waits any more"), Leaper.System->WhatFollowsTheUseCount(), 0);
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

/**
 * A CHARGE WITHOUT A DURATION TAKES AS LONG AS A LEAP, ALONG THE GROUND. Two enemies stand on its line and one beside it. The character is at
 * the end at the press, the body is on its way and never above the ground, and the two are struck as it arrives, once. THE CONTROL is the
 * same charge without a body to run, as a trap casts it: at once, for the same loss.
 */
CATACLYSM_LEAP_TEST(FCataclysmChargeRunsTest, "Cataclysm.Leap.AChargeWithoutADurationRunsAndStrikesItsWholeLineAsItArrives")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(3.0f * M, 0.5f * M, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(6.0f * M, -0.5f * M, 0.0f));
	ACataclysmEnemyCharacter* Beside = EnemyAt(World, FVector(4.0f * M, 5.0f * M, 0.0f));
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=8; Radius=1.5; PassesThroughEnemies=1"));
	if (!TestTrue(TEXT("set-up: three enemies and a charge"), Near && Far && Beside && Skill))
	{
		return false;
	}
	Skill->CooldownOverride = 0.0f;
	if (!TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill)))
	{
		return false;
	}
	const float Takes = Skill->ScaledByAttackSpeed(UCataclysmMovementSkill::LeapSeconds);
	TestTrue(TEXT("it is under way"), Skill->bInTheAir && UCataclysmMovementSkill::IsInTheAir(Leaper.Player));
	TestTrue(TEXT("the character stands where it ends"), Leaper.FromLanding() < 0.5f * M);
	TestTrue(TEXT("and its body is drawn where the charge began"), Leaper.BodyIsOff() > 7.0f * M);
	TestEqual(TEXT("NOBODY IS STRUCK AT THE PRESS"), LostBy(Near) + LostBy(Far), 0.0f);

	CataclysmTestWorld::RunClock(World, Takes * 0.5f, Takes * 0.1f);
	Leaper.Player->Tick(0.01f);
	TestTrue(TEXT("half way the body is on the line"), Leaper.BodyIsOff() > 2.0f * M && Leaper.BodyIsOff() < 6.0f * M);
	TestEqual(TEXT("AND ON THE GROUND"), Leaper.Player->GetMesh()->GetRelativeLocation().Z, Leaper.BodyRests.Z, 0.1);

	CataclysmTestWorld::RunClock(World, Takes * 0.7f, Takes * 0.1f);
	const float NearLost = LostBy(Near);
	const float FarLost = LostBy(Far);
	TestTrue(TEXT("BOTH ON THE LINE ARE STRUCK AS IT ARRIVES"), NearLost > 0.0f && FarLost > 0.0f);
	TestEqual(TEXT("and not the one beside it"), LostBy(Beside), 0.0f);
	TestEqual(TEXT("the body is back on the character"), Leaper.BodyIsOff(), 0.0f, 0.01f);
	TestFalse(TEXT("and the use is over"), Skill->IsActive() || UCataclysmMovementSkill::IsInTheAir(Leaper.Player));
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("ONCE AND NOT TWICE"), LostBy(Near), NearLost, 0.01f);

	// AS A TRAP OR A GADGET CASTS IT, from where the first use began.
	Leaper.Player->SetActorLocation(FVector::ZeroVector);
	Skill->bFreeRepeat = true;
	Skill->FreeRepeatAim = Landing;
	Skill->bFreeRepeatHasOrigin = true;
	Skill->FreeRepeatOrigin = FVector::ZeroVector;
	TestFalse(TEXT("WITHOUT A BODY IT TAKES NO TIME"), Skill->TakesTimeInTheAir());
	TestTrue(TEXT("it is used"), Leaper.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle()));
	TestFalse(TEXT("nothing is under way"), UCataclysmMovementSkill::IsInTheAir(Leaper.Player));
	TestEqual(TEXT("THE BLOW HAS FALLEN ALREADY, and takes what the run's took"), LostBy(Near) - NearLost, NearLost, 0.01f);
	TestEqual(TEXT("from both"), LostBy(Far) - FarLost, FarLost, 0.01f);
	return true;
}

/** A row that goes to an enemy strikes that one although it walks on, a kill gives the use back, and one carried far away is not struck. */
CATACLYSM_LEAP_TEST(FCataclysmChargeAtOneTest, "Cataclysm.Leap.AChargeAtAnEnemyStrikesThatEnemyThoughItWalkedOn")
{
	enum class ECase : uint8 { WalksOn, WalksOnAndDies, IsCarriedAway };
	for (const ECase Case : {ECase::WalksOn, ECase::WalksOnAndDies, ECase::IsCarriedAway})
	{
		CATACLYSM_LEAP_WORLD();
		const FString What = FString::Printf(TEXT("case %d: "), static_cast<int32>(Case));
		ACataclysmEnemyCharacter* Chosen = EnemyAt(World, Landing);
		ACataclysmEnemyCharacter* WalksIn = EnemyAt(World, FVector(0.0f, 11.0f * M, 0.0f));
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Requires=Target; RefundsCooldown=Self"));
		if (!TestTrue(*(What + TEXT("set-up: two enemies and a charge")), Chosen && WalksIn && Skill))
		{
			return false;
		}
		if (Case == ECase::WalksOnAndDies)
		{
			Chosen->SetHealth(1.0f);
		}
		if (!TestTrue(*(What + TEXT("set-up: it is used and under way")), Leaper.Leap(Skill) && Skill->bInTheAir))
		{
			return false;
		}
		const float Before = LostBy(Chosen);
		// THE ONE IT WENT TO WALKS OUT OF THE SKILL'S 1.5 M, and another walks onto the line, nearer to where it began.
		Chosen->SetActorLocation(Landing + (Case == ECase::IsCarriedAway ? FVector(0.0f, -10.0f * M, 0.0f) : FVector(1.5f * M, 2.0f * M, 0.0f)));
		WalksIn->SetActorLocation(FVector(4.0f * M, 1.0f * M, 0.0f));
		CataclysmTestWorld::RunClock(World, 0.6f);
		TestFalse(*(What + TEXT("it has arrived")), Skill->IsActive());
		const bool bStruck = LostBy(Chosen) > Before;
		if (Case == ECase::IsCarriedAway)
		{
			TestFalse(*(What + TEXT("ONE CARRIED AWAY IS NOT STRUCK")), bStruck);
			TestEqual(*(What + TEXT("AND NOBODY IT RAN PAST IN ITS PLACE")), LostBy(WalksIn), 0.0f);
			continue;
		}
		TestTrue(*(What + TEXT("IT IS STRUCK THOUGH IT WALKED ON")), bStruck || UCataclysmSkillEffects::IsDead(Chosen));
		TestEqual(*(What + TEXT("AND NOBODY IN ITS PLACE")), LostBy(WalksIn), 0.0f);
		TestTrue(*(What + TEXT("A KILL GIVES THE USE BACK, and nothing else does")),
				 Leaper.HasUsed(ECataclysmAbilitySlot::Movement) == (Case == ECase::WalksOn));
	}
	return true;
}

/**
 * THE ENEMY A CHARGE WAS SENT AT DIES, IS CARRIED AWAY OR IS GONE WHILE IT RUNS: the blow strikes the enemy nearest to where the player
 * lands, within the skill's 1.5 m there, and with none there nobody. Never the one 4 m along, which it ran past. Both cells: one that stops
 * at its enemy (Emberhaul, Pale Stride) and one that runs on with it (Nail Down), which ends 8 m along too.
 */
CATACLYSM_LEAP_TEST(FCataclysmChargeItsEnemyIsGoneTest, "Cataclysm.Leap.AChargeWhoseEnemyIsGoneStrikesTheOneNearestWhereItLands")
{
	enum class ECase : uint8 { Dies, IsCarriedAway, IsGone };
	for (const TCHAR* Cell : {TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; Requires=Target"),
							  TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; Requires=Target; ForcedMovement=Drag")})
	{
		for (const ECase Case : {ECase::Dies, ECase::IsCarriedAway, ECase::IsGone})
		{
			for (const bool bOneBeside : {true, false})
			{
				CATACLYSM_LEAP_WORLD();
				const FString What = FString::Printf(TEXT("%s, case %d, %s: "), Cell, static_cast<int32>(Case),
													 bOneBeside ? TEXT("another beside it") : TEXT("nobody beside it"));
				ACataclysmEnemyCharacter* Chosen = EnemyAt(World, Landing);
				ACataclysmEnemyCharacter* RunPast = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
				ACataclysmEnemyCharacter* Beside = EnemyAt(World, FVector(0.0f, 14.0f * M, 0.0f));
				UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, Cell);
				if (!TestTrue(*(What + TEXT("set-up: three enemies and a charge")), Chosen && RunPast && Beside && Skill)
					|| !TestTrue(*(What + TEXT("set-up: it is used and under way")), Leaper.Leap(Skill) && Skill->bInTheAir))
				{
					return false;
				}
				const FVector Lands = Leaper.Player->GetActorLocation();
				TestTrue(*(What + TEXT("set-up: it ran past the one 4 m along")), Lands.X > 6.0f * M);
				if (bOneBeside)
				{
					Beside->SetActorLocation(Lands + FVector(0.0f, 1.3f * M, 0.0f));
				}
				if (Case == ECase::Dies)
				{
					Chosen->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
					TestTrue(*(What + TEXT("set-up: it died")), UCataclysmSkillEffects::IsDead(Chosen));
				}
				else if (Case == ECase::IsCarriedAway)
				{
					Chosen->SetActorLocation(Landing + FVector(0.0f, -10.0f * M, 0.0f));
				}
				else
				{
					Chosen->Destroy();
				}
				CataclysmTestWorld::RunClock(World, 0.6f);
				TestFalse(*(What + TEXT("it has arrived")), Skill->IsActive());
				TestEqual(*(What + TEXT("THE ONE IT RAN PAST IS NOT STRUCK")), LostBy(RunPast), 0.0f);
				TestTrue(*(What + TEXT("THE ONE BESIDE THE LANDING IS, when there is one")), (LostBy(Beside) > 0.0f) == bOneBeside);
			}
		}
	}
	return true;
}

/** An enemy dragged along stands where it stood until the arrival. */
CATACLYSM_LEAP_TEST(FCataclysmChargeCarriesTest, "Cataclysm.Leap.AChargeThatDragsAnEnemyAlongBringsItAsItArrives")
{
	CATACLYSM_LEAP_WORLD();
	const FVector Stood(3.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Dragged = EnemyAt(World, Stood);
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=8; Radius=1.5; ForcedMovement=Drag; PassesThroughEnemies=1"));
	if (!TestTrue(TEXT("set-up: an enemy and a charge"), Dragged && Skill)
		|| !TestTrue(TEXT("set-up: it is used and under way"), Leaper.Leap(Skill) && Skill->bInTheAir))
	{
		return false;
	}
	TestTrue(TEXT("IT IS NOT AT THE END BEFORE THE PLAYER"), FVector::Dist2D(Dragged->GetActorLocation(), Stood) < 1.0);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestFalse(TEXT("it has arrived"), Skill->IsActive());
	TestTrue(TEXT("AND THEN IT IS"), FVector::Dist2D(Dragged->GetActorLocation(), Leaper.Player->GetActorLocation()) < 2.5f * M);
	return true;
}

/**
 * Nail Down and Cavalry Charge carry their enemy on to the end of the run. A player's body takes time for it: WHOM IT CARRIES IS CHOSEN AT
 * THE PRESS, and is struck and brought although it walked out of the skill's reach meanwhile, and not one who steps onto the way. A Boss
 * stops the run at the press and is struck as it arrives.
 */
CATACLYSM_LEAP_TEST(FCataclysmChargeCarriesItsChosenTest, "Cataclysm.Leap.AChargeThatRunsOnWithAnEnemyBringsTheOneItChoseAtThePress")
{
	for (const TCHAR* Cell : {TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; Requires=Target; ForcedMovement=Drag"),
							  TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; ForcedMovement=Drag")})
	{
		for (const bool bABoss : {false, true})
		{
			CATACLYSM_LEAP_WORLD();
			const FString What = FString::Printf(TEXT("%s, %s: "), Cell, bABoss ? TEXT("a Boss") : TEXT("an ordinary enemy"));
			ACataclysmEnemyCharacter* Chosen = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
			ACataclysmEnemyCharacter* StepsIn = EnemyAt(World, FVector(0.0f, 12.0f * M, 0.0f));
			UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, Cell);
			if (!TestTrue(*(What + TEXT("set-up: two enemies and a charge")), Chosen && StepsIn && Skill))
			{
				return false;
			}
			if (bABoss)
			{
				Chosen->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
				Chosen->SetHealth(Pool);
			}
			Leaper.Aim(Skill, FVector(8.0f * M, 0.0f, 0.0f));
			if (!TestTrue(*(What + TEXT("set-up: it is used and under way")),
						  Leaper.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle()) && Skill->bInTheAir))
			{
				return false;
			}
			const double RanTo = Leaper.Player->GetActorLocation().X;
			TestTrue(*(What + FString::Printf(TEXT("THE RUN ENDS WHERE IT SHOULD, and it ends at %.0f cm"), RanTo)),
					 bABoss ? RanTo < 3.0 * M : FMath::Abs(RanTo - 8.0 * M) < 20.0);
			const float Before = LostBy(Chosen);
			// THE CHOSEN ONE WALKS ON, out of the skill's 1.5 m, and another steps onto the way, nearer to where it began.
			const FVector WalkedTo(3.0f * M, 2.0f * M, 0.0f);
			Chosen->SetActorLocation(WalkedTo);
			StepsIn->SetActorLocation(FVector(1.0f * M, 0.5f * M, 0.0f));
			CataclysmTestWorld::RunClock(World, 0.6f);
			TestFalse(*(What + TEXT("it has arrived")), Skill->IsActive());
			TestTrue(*(What + TEXT("THE ONE CHOSEN AT THE PRESS IS STRUCK")), LostBy(Chosen) > Before);
			TestEqual(*(What + TEXT("AND NOT THE ONE THAT STEPPED IN")), LostBy(StepsIn), 0.0f);
			const double FromPlayer = FVector::Dist2D(Chosen->GetActorLocation(), Leaper.Player->GetActorLocation());
			if (bABoss)
			{
				TestTrue(*(What + TEXT("A BOSS STAYS WHERE IT IS")), FVector::Dist2D(Chosen->GetActorLocation(), WalkedTo) < 1.0);
			}
			else
			{
				TestTrue(*(What + FString::Printf(TEXT("AND LIES AT THE PLAYER'S FEET, %.0f cm away"), FromPlayer)), FromPlayer < 2.5 * M);
			}
		}
	}
	return true;
}

/** One that does not pass through enemies stops at the first body, as before, and strikes it as it arrives there. */
CATACLYSM_LEAP_TEST(FCataclysmChargeStopsAtABodyTest, "Cataclysm.Leap.AChargeThatPassesThroughNobodyStopsAtTheFirstBody")
{
	CATACLYSM_LEAP_WORLD();
	ACataclysmEnemyCharacter* InTheWay = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StepsIn = EnemyAt(World, FVector(0.0f, 12.0f * M, 0.0f));
	UCataclysmMovementSkill* Skill =
		Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=8; Radius=1.5; MaxTargets=1"));
	if (!TestTrue(TEXT("set-up: two enemies and a charge"), InTheWay && StepsIn && Skill)
		|| !TestTrue(TEXT("set-up: it is used and under way"), Leaper.Leap(Skill) && Skill->bInTheAir))
	{
		return false;
	}
	// ANOTHER STEPS IN BEHIND THE RUNNER, nearer to where it began: the line alone would strike that one.
	StepsIn->SetActorLocation(FVector(1.5f * M, 0.5f * M, 0.0f));
	TestTrue(TEXT("IT STOPS BEFORE THE ENEMY"), Leaper.Player->GetActorLocation().X > 2.0f * M && Leaper.Player->GetActorLocation().X < 4.0f * M);
	TestEqual(TEXT("which is not struck yet"), LostBy(InTheWay), 0.0f);
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestTrue(TEXT("AND STRIKES IT AS IT ARRIVES"), LostBy(InTheWay) > 0.0f);
	TestEqual(TEXT("AND NOT THE ONE THAT STEPPED IN BEHIND"), LostBy(StepsIn), 0.0f);
	return true;
}

/** Reel's enchantment hauls the enemy aimed at in instead. With nobody aimed at, one that comes near the cursor during the run changes nothing. */
CATACLYSM_LEAP_TEST(FCataclysmChargeHaulTest, "Cataclysm.Leap.WhetherAChargeHaulsAnEnemyInInsteadIsDecidedAtThePress")
{
	for (const bool bAimedAt : {false, true})
	{
		CATACLYSM_LEAP_WORLD();
		Leaper.Wears(UCataclysmMovementSkill::MovementHaulsTheEnemyInStat, 0.0f, ECataclysmStatBucket::Flat, 1.0f);
		ACataclysmEnemyCharacter* OnTheWay = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		ACataclysmEnemyCharacter* Comes = EnemyAt(World, bAimedAt ? Landing : FVector(0.0f, 14.0f * M, 0.0f));
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=12; Radius=1.5; PassesThroughEnemies=1"));
		if (!TestTrue(TEXT("set-up: two enemies and a charge"), OnTheWay && Comes && Skill)
			|| !TestTrue(TEXT("set-up: it is used"), Leaper.Leap(Skill)))
		{
			return false;
		}
		if (bAimedAt)
		{
			TestTrue(TEXT("CONTROL: with an enemy aimed at the player stays where it stood"), Leaper.Player->GetActorLocation().Size2D() < 10.0);
			continue;
		}
		TestTrue(TEXT("with nobody aimed at it runs"), Skill->bInTheAir && Leaper.FromLanding() < 0.5f * M);
		const FVector CameTo = Landing + FVector(0.5f * M, 2.2f * M, 0.0f);
		Comes->SetActorLocation(CameTo);
		CataclysmTestWorld::RunClock(World, 0.6f);
		TestTrue(TEXT("WHO CAME NEAR THE CURSOR IS NOT HAULED IN"), FVector::Dist2D(Comes->GetActorLocation(), CameTo) < 1.0);
		TestTrue(TEXT("AND THE LINE IS STRUCK AS IT ARRIVES"), LostBy(OnTheWay) > 0.0f);
	}
	return true;
}

/** Flashpoint takes its target's fire on arrival. A fire that goes out while it runs counts as taken. */
CATACLYSM_LEAP_TEST(FCataclysmChargeBurnTest, "Cataclysm.Leap.AFireThatGoesOutWhileAChargeRunsToItCountsAsTaken")
{
	enum class ECase : uint8 { PaysNothingForIt, StillBurns, GoesOut };
	float Lost[3] = {};
	for (const ECase Case : {ECase::PaysNothingForIt, ECase::StillBurns, ECase::GoesOut})
	{
		CATACLYSM_LEAP_WORLD();
		ACataclysmEnemyCharacter* Burning = EnemyAt(World, Landing);
		UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, Case == ECase::PaysNothingForIt
				? TEXT("Mode=Charge; Range=12; Radius=3; Requires=Burning; ConsumeBurn=1")
				: TEXT("Mode=Charge; Range=12; Radius=3; Requires=Burning; ConsumeBurn=1; MoreDamagePer=100; ScalingSource=Consume"));
		if (!TestTrue(TEXT("set-up: an enemy and a charge"), Burning && Skill))
		{
			return false;
		}
		UCataclysmSkillEffects::ApplyBurn(Leaper.Player, Burning, /*HitDamage=*/0.01f, /*bScalesWithInstigator=*/false, /*bBurnIsDesigned=*/true);
		if (!TestTrue(TEXT("set-up: it burns"), UCataclysmSkillEffects::HasTag(Burning, UCataclysmSkillEffects::BurnTag()))
			|| !TestTrue(TEXT("set-up: the charge is under way"), Leaper.Leap(Skill) && Skill->bInTheAir))
		{
			return false;
		}
		if (Case == ECase::GoesOut)
		{
			UCataclysmSkillEffects::RemoveEffectsGranting(Burning, UCataclysmSkillEffects::BurnTag());
		}
		CataclysmTestWorld::RunClock(World, 0.6f);
		Lost[static_cast<int32>(Case)] = LostBy(Burning);
	}
	TestTrue(TEXT("CONTROL: a fire taken pays"), Lost[1] > Lost[0] * 1.5f && Lost[0] > 0.0f);
	TestEqual(TEXT("ONE THAT WENT OUT MEANWHILE PAYS AS MUCH"), Lost[2], Lost[1], Lost[1] * 0.02f);
	return true;
}

/** Severing Rush's chain, in a player's body: each rush runs, and the next begins only when the one before has arrived. */
CATACLYSM_LEAP_TEST(FCataclysmChargeChainRunsTest, "Cataclysm.Leap.EachRushOfAHeldChainRunsBeforeTheNextBegins")
{
	CATACLYSM_LEAP_WORLD();
	TMap<FName, FCataclysmStatInputs> Inputs;
	for (const TPair<const TCHAR*, float>& Line : {TPair<const TCHAR*, float>(UCataclysmMovementSkill::MovementRushesWhileHeldStat, 3.0f),
												   TPair<const TCHAR*, float>(UCataclysmMovementSkill::MovementRushMetresStat, 6.0f)})
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::Enchantment;
		Row.Value = Line.Value;
		Inputs.FindOrAdd(FName(Line.Key)).Modifiers.Add(Row);
	}
	Leaper.System->SetStatInputs(MoveTemp(Inputs));
	UCataclysmMovementSkill* Skill = Leaper.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, TEXT("Mode=Charge; Range=12; Radius=2; PassesThroughEnemies=1"));
	if (!TestTrue(TEXT("set-up: a charge"), Skill != nullptr))
	{
		return false;
	}
	Leaper.Aim(Skill, FVector(50.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: it is used and under way"),
				  Leaper.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle()) && Skill->bInTheAir))
	{
		return false;
	}
	const auto Along = [&Leaper]() { return static_cast<float>(Leaper.Player->GetActorLocation().X); };
	TestEqual(TEXT("the first goes 6 m"), Along(), 6.0f * M, 1.0f);
	TestEqual(TEXT("and has not arrived"), Skill->RushesMade, 0);
	float LastAlong = Along();
	int32 BeganTooSoon = 0;
	for (int32 Step = 0; Step < 200 && Skill->IsActive(); ++Step)
	{
		const int32 MadeBefore = Skill->RushesMade;
		CataclysmTestWorld::RunClock(World, 0.01f, 0.01f);
		if (Along() > LastAlong + 1.0f)
		{
			// THE CHARACTER WENT ON, so a new rush began: the one before must have been counted by then.
			BeganTooSoon += MadeBefore * 6.0f * M + 1.0f < LastAlong ? 1 : 0;
			LastAlong = Along();
		}
	}
	TestEqual(TEXT("NONE BEGINS BEFORE THE ONE BEFORE IT HAS ARRIVED"), BeganTooSoon, 0);
	TestEqual(TEXT("three are made"), Skill->RushesMade, 3);
	TestEqual(TEXT("18 m in all"), Along(), 18.0f * M, 1.0f);
	TestFalse(TEXT("and the use is over"), Skill->IsActive());
	return true;
}

/**
 * EMBERHAUL GOES TO THE ENEMY NEAREST THE CURSOR. The owner, 2026-12-27: "I need emberhaul to go to the enemy nearest to my
 * cursor... not just wherever it feels like". Its own cell without its ground, and three enemies in its reach: one 3 m along
 * the way, one 8 m, one 6 m off to the side. The cursor's place decides, however far it is from everyone, and the haul runs past
 * who stands between and strikes only the one it went to.
 */
CATACLYSM_LEAP_TEST(FCataclysmHaulToTheCursorTest, "Cataclysm.Leap.EmberhaulGoesToTheEnemyNearestTheCursorPastTheOthers")
{
	const FVector Between(3.0f, 0.0f, 0.0f), Ahead(8.0f, 0.0f, 0.0f), Aside(0.0f, -6.0f, 0.0f);
	const struct
	{
		const TCHAR* What;
		FVector Cursor;
		int32 GoesTo;
	} Cases[] = {{TEXT("on the far one, with another between: "), Ahead, 1},
				 {TEXT("on open ground 20 m beyond them: "), FVector(20.0f, 0.0f, 0.0f), 1},
				 {TEXT("beside the near one: "), FVector(3.5f, 1.0f, 0.0f), 0},
				 {TEXT("off to the side: "), FVector(1.0f, -9.0f, 0.0f), 2}};
	for (const auto& Case : Cases)
	{
		CATACLYSM_LEAP_WORLD();
		ACataclysmEnemyCharacter* const Enemies[] = {EnemyAt(World, Between * M), EnemyAt(World, Ahead * M), EnemyAt(World, Aside * M)};
		UCataclysmMovementSkill* Haul = Leaper.Grant<UCataclysmMovementSkill>(ECataclysmAbilitySlot::Movement,
			TEXT("Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; Burn=1; Requires=Target; RefundsCooldown=Self"));
		if (!TestTrue(TEXT("set-up: three enemies and the haul"), Enemies[0] && Enemies[1] && Enemies[2] && Haul))
		{
			return false;
		}
		const FVector Stood = Enemies[Case.GoesTo]->GetActorLocation();
		Leaper.Aim(Haul, Case.Cursor * M);
		if (!TestTrue(*(FString(Case.What) + TEXT("set-up: it is used")),
					  Leaper.System->TryActivateAbility(Haul->GetCurrentAbilitySpecHandle())))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestTrue(*FString::Printf(TEXT("%senemy %d is %s"), Case.What, Index, Index == Case.GoesTo ? TEXT("struck") : TEXT("not struck")),
					 (LostBy(Enemies[Index]) > 0.0f) == (Index == Case.GoesTo));
		}
		TestTrue(*(FString(Case.What) + TEXT("and it has arrived there")),
				 FVector::Dist2D(Leaper.Player->GetActorLocation(), Stood) < 2.0f * M);
	}
	return true;
}

#undef CATACLYSM_LEAP_WORLD
#undef CATACLYSM_LEAP_TEST

#endif // WITH_AUTOMATION_TESTS
