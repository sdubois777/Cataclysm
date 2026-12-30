// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "HAL/PlatformMisc.h"
#include "Items/CataclysmWearing.h"
#include "Math/RandomStream.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Player/CataclysmPressWatch.h"
#include "EnhancedPlayerInput.h"
#include "Framework/Application/SlateApplication.h"
#include "Tests/CataclysmKeyedPlayer.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * EVERY BUILT SKILL ANSWERS ITS KEY AGAIN, WHATEVER BROKE INTO ITS USE. The owner, 2026-12-24: "I've noticed in game sometimes
 * my heavy attack will stop working until I unequip/requip my weapon", and of which attacks: "Others too".
 *
 * A PRESS OF A SKILL WHOSE USE NEVER ENDS DOES NOTHING, and taking the weapon off ends it, because that takes the skill away. So
 * each test here uses every skill of game/Data/WeaponSkills.csv that is built, by its own key, breaks into the use in one way,
 * lets the longest time pass, and asks two things: that the use is over, and that a fresh press starts the skill.
 *
 * EACH BREAK IS MADE TWICE, during the wind-up of the blow and after it. A test's player plays no clips, so its blows land in the
 * frame of the press; the wind-up is given by the row that delays a blow, `blow_delay_seconds`.
 *
 * ONE TEST FOR EACH WAY, so that a failure names the way, and no test runs over half a minute.
 */
namespace CataclysmEverySkillAnswersTest
{
	using CataclysmKeyedPlayer::FKeyedPlayer;
	using CataclysmKeyedPlayer::KeyedFrameSeconds;
	using CataclysmVoidLastSkillsTest::FLastVoidCreature;

	/** Uses of a skill after which it is no longer waited for. */
	constexpr float EveryLongestUseSeconds = 45.0f;
	constexpr float EveryWindUpSeconds = 0.5f;

	/** One skill in the middle of its use. */
	struct FEveryUse
	{
		FKeyedPlayer& Keys;
		UCataclysmSkillTemplate* Skill = nullptr;
		TUniquePtr<FLastVoidCreature>& Enemy;
		FName Row;
		/** Another skill that broke in and may run on after this one: the fresh press waits for it too. */
		FGameplayAbilitySpecHandle Also;
	};

	struct FEveryWay
	{
		/** What breaks in. */
		TFunction<void(FEveryUse&)> Breaks = [](FEveryUse&) {};
		/** The key stays down for a second after the break; otherwise it comes up two frames after it went down. */
		bool bHeld = false;
		bool bNoTarget = false;
		/** The break puts gear on or takes it off. */
		bool bChangesGear = false;
		/** Pressed first, so that the skill's own press is saved, and the key is up again before it is used. */
		bool bSaved = false;
		/** A row worn, and the shape it is for. */
		const TCHAR* Stat = nullptr;
		float Value = 0.0f;
		ECataclysmSkillShape Only = ECataclysmSkillShape::None;
		/** Without the uses that are broken into during the wind-up. */
		bool bOnlyAfterTheBlow = false;
		/** Which skills are asked; every one unless this says otherwise. */
		TFunction<bool(const FCataclysmWeaponSkill&)> Asks;
	};

	TArray<FCataclysmWeaponSkill> EveryBuiltRow()
	{
		TArray<FCataclysmWeaponSkill> Built;
		const UDataTable* const Table = UCataclysmWeaponSkills::LoadGeneratedTable();
		if (Table)
		{
			for (const FName& Name : Table->GetRowNames())
			{
				FCataclysmWeaponSkill Row;
				if (UCataclysmWeaponSkills::SkillOfRow(Table, Name, Row) && UCataclysmWeaponSkills::IsBuilt(Row))
				{
					Built.Add(Row);
				}
			}
		}
		return Built;
	}

	bool EveryRuns(const FKeyedPlayer& Keys, const FGameplayAbilitySpecHandle Handle)
	{
		const FGameplayAbilitySpec* const Spec = Keys.System->FindAbilitySpecFromHandle(Handle);
		return Spec && Spec->IsActive();
	}

	/** `Seconds` of play in steps of a tenth: the clock, the shots and the controller. */
	void EveryLetPass(const FKeyedPlayer& Keys, float Seconds)
	{
		constexpr float Step = 0.1f;
		const int32 Steps = FMath::Max(1, FMath::RoundToInt(Seconds / Step));
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			CataclysmTestWorld::RunClock(Keys.World, Step, Step);
			for (TActorIterator<ACataclysmProjectile> Shot(Keys.World); Shot; ++Shot)
			{
				Shot->Step(Step);
			}
			Keys.Controller->TickActor(Step, LEVELTICK_All, Keys.Controller->PrimaryActorTick);
		}
	}

	/** Ten seconds at most, while `Wait` says so. */
	template <typename TWait>
	void EveryLetPassWhile(const FKeyedPlayer& Keys, TWait&& Wait)
	{
		for (int32 Tenth = 0; Tenth < 100 && Wait(); ++Tenth)
		{
			EveryLetPass(Keys, 0.1f);
		}
	}

	/** A thrown greatsword stands in the ground and leaves no skill to use until it is back (Sundering Throw: five seconds). */
	bool EveryWeaponIsAway(const FKeyedPlayer& Keys)
	{
		return ACataclysmPlantedWeapon::HeldBy(Keys.Player) != nullptr;
	}

	/** Every skill granted now. */
	TSet<FGameplayAbilitySpecHandle> EveryGranted(const FKeyedPlayer& Keys)
	{
		TSet<FGameplayAbilitySpecHandle> Granted;
		for (const FGameplayAbilitySpec& Spec : Keys.System->GetActivatableAbilities())
		{
			Granted.Add(Spec.Handle);
		}
		return Granted;
	}

	/** Every skill in use but `Than`, each with what it waits for. */
	FString EveryOtherInUse(const FKeyedPlayer& Keys, const FGameplayAbilitySpecHandle Than)
	{
		TArray<FString> Lines;
		for (const FGameplayAbilitySpec& Spec : Keys.System->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* const Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Spec.Handle != Than && Spec.IsActive())
			{
				Lines.Add(Skill ? Skill->PressUnansweredLine() : GetNameSafe(Spec.Ability));
			}
		}
		return Lines.IsEmpty() ? FString(TEXT("no other runs, so a swing's time has not passed")) : FString::Join(Lines, TEXT(" | "));
	}

	/** Every built skill, used and broken into as `Way` says, during the wind-up and after the blow. */
	bool EverySkillAnswers(FAutomationTestBase& Test, const FEveryWay& Way)
	{
		const TArray<FCataclysmWeaponSkill> Rows = EveryBuiltRow();
		if (!Test.TestTrue(TEXT("set-up: the game's table holds more than two hundred built skills"), Rows.Num() > 200))
		{
			return false;
		}

		int32 Asked = 0;
		int32 Started = 0;
		TArray<FString> NeverStarted;
		TUniquePtr<FKeyedPlayer> Keys;
		int32 InThisWorld = 0;
		for (int32 Index = 0; Index < Rows.Num() * 2; ++Index)
		{
			const FCataclysmWeaponSkill& Row = Rows[Index / 2];
			const bool bInTheWindUp = Index % 2 == 0;
			if ((Way.Only != ECataclysmSkillShape::None && Row.Shape != Way.Only) || (Way.Asks && !Way.Asks(Row))
				|| (Way.bOnlyAfterTheBlow && bInTheWindUp))
			{
				continue;
			}
			++Asked;
			const FString What = FString::Printf(TEXT("%s (%s), %s"), *Row.Name, *Row.RowName.ToString(),
												 bInTheWindUp ? TEXT("in the wind-up") : TEXT("after the blow"));

			// A NEW WORLD EVERY FORTY-EIGHT USES, so what one skill leaves behind reaches few others.
			if (!Keys || ++InThisWorld >= 48)
			{
				Keys.Reset();
				Keys = MakeUnique<FKeyedPlayer>();
				InThisWorld = 0;
				if (!Test.TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys->Describe()),
								   Keys->IsUsable()))
				{
					return false;
				}
			}
			Keys->System->ClearAllAbilities();
			UCataclysmFloorContents::ClearTheFloor(*Keys->World);
			Keys->Player->SetActorLocation(FVector::ZeroVector);
			Keys->Fill();
			{
				TMap<FName, FCataclysmStatInputs> Worn;
				const auto Wear = [&Worn](const TCHAR* Stat, float Value)
				{
					FCataclysmStatModifier Line;
					Line.Bucket = ECataclysmStatBucket::Flat;
					Line.Source = ECataclysmModifierSource::Enchantment;
					Line.Value = Value;
					Worn.FindOrAdd(FName(Stat)).Modifiers.Add(Line);
				};
				if (bInTheWindUp)
				{
					Wear(UCataclysmSkillTemplate::BlowDelaySecondsStat, EveryWindUpSeconds);
				}
				if (Way.Stat)
				{
					Wear(Way.Stat, Way.Value);
				}
				Keys->System->SetStatInputs(MoveTemp(Worn));
			}
			TUniquePtr<FLastVoidCreature> Enemy;
			if (!Way.bNoTarget)
			{
				Enemy = MakeUnique<FLastVoidCreature>(Keys->World, FVector(150.0f, 0.0f, 0.0f));
			}
			ON_SCOPE_EXIT { Enemy.Reset(); };

			const ECataclysmAbilitySlot Slot = UCataclysmWeaponSkills::DesignedSlotOf(Row);
			const FGameplayAbilitySpecHandle Handle =
				Keys->System->GiveAbilityInSlot(UCataclysmWeaponSkills::TemplateFor(Row.Shape), Slot, /*Level=*/1, Keys->Player);
			FGameplayAbilitySpec* const Spec = Keys->System->FindAbilitySpecFromHandle(Handle);
			UCataclysmSkillTemplate* const Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Skill)
			{
				Test.AddError(What + TEXT(": was not granted"));
				continue;
			}
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			Skill->CooldownOverride = 0.0f;
			Skill->FervourCostOverride = 0.0f;

			// WHAT THE USE BEFORE THIS ONE LEFT, its swing and a weapon that is away, would keep this one waiting.
			EveryLetPassWhile(*Keys, [&]() { return Keys->System->ASkillInUseBlocks(Handle) || EveryWeaponIsAway(*Keys); });

			// ANOTHER SKILL FIRST, so that the press of this one is saved, and its key is up when it is used.
			const ECataclysmAbilitySlot Other =
				Slot == ECataclysmAbilitySlot::Special ? ECataclysmAbilitySlot::Support : ECataclysmAbilitySlot::Special;
			if (Way.bSaved)
			{
				Keys->Grant<UCataclysmStrikeSkill>(Other, TEXT("Range=3; Radius=1"));
				Keys->Press(Other, 2);
			}

			Keys->Down(Slot);
			Keys->Frames(2);
			if (!Way.bHeld)
			{
				Keys->Up(Slot);
			}
			Keys->Frames(Way.bSaved ? 45 : 13);
			if (Keys->StartsOf(Skill) == 0)
			{
				Keys->Up(Slot);
				NeverStarted.Add(What);
				continue;
			}
			++Started;

			FEveryUse Use{*Keys, Skill, Enemy, Row.RowName, FGameplayAbilitySpecHandle()};
			const TSet<FGameplayAbilitySpecHandle> GrantedBefore = EveryGranted(*Keys);
			Way.Breaks(Use);
			const TSet<FGameplayAbilitySpecHandle> GrantedByTheBreak = EveryGranted(*Keys).Difference(GrantedBefore);
			if (Way.bHeld)
			{
				Keys->Frames(60);
				Keys->Up(Slot);
			}

			// UNTIL IT IS OVER. A skill a press switches off, and one whose gadgets stand, run on by design.
			bool bNothingLeft = false;
			const auto RunsOnByDesign = [&]()
			{
				return Skill->AnswersOnlyAFreshPress(Keys->System) || Row.Shape == ECataclysmSkillShape::Deployable;
			};
			for (float Passed = 0.0f; Passed < EveryLongestUseSeconds && EveryRuns(*Keys, Handle); Passed += 0.1f)
			{
				EveryLetPass(*Keys, 0.1f);
				if (EveryRuns(*Keys, Handle) && Skill->NothingWillEndThisUse())
				{
					bNothingLeft = true;
					break;
				}
				if (Passed >= 1.5f && RunsOnByDesign())
				{
					break;
				}
			}
			if (!Keys->System->FindAbilitySpecFromHandle(Handle))
			{
				Test.AddError(What + TEXT(": is no longer granted"));
				continue;
			}
			if (bNothingLeft || (EveryRuns(*Keys, Handle) && !RunsOnByDesign()))
			{
				Test.AddError(FString::Printf(TEXT("%s: its use is not over: %s"), *What, *Skill->PressUnansweredLine()));
				continue;
			}

			// AND A FRESH PRESS STARTS IT, with the player alive and able to act, and an enemy in reach.
			if (Keys->Player->IsAwaitingRespawn())
			{
				Keys->Player->Revive();
			}
			EveryLetPassWhile(*Keys, [&]() { return UCataclysmSkillEffects::IsStunned(Keys->Player) || EveryWeaponIsAway(*Keys); });
			for (float Passed = 0.0f; Passed < 20.0f && EveryRuns(*Keys, Use.Also); Passed += 0.1f)
			{
				EveryLetPass(*Keys, 0.1f);
			}
			if (EveryRuns(*Keys, Use.Also))
			{
				Test.AddInfo(What + TEXT(": the skill that broke in still runs after twenty seconds: ") + EveryOtherInUse(*Keys, Handle));
			}

			// NO OTHER SKILL KEEPS THIS ONE WAITING, asked before anything is taken away: "will stop working until I
			// unequip/requip my weapon" (the owner, 2026-12-24) is what such a skill would look like. A swing's time may pass first.
			// AND A THROWN WEAPON COMES BACK, which no skill of that weapon begins without (Sundering Throw, five seconds). One that this
			// skill still holds in the ground is left there: its next press pulls it free.
			EveryLetPassWhile(*Keys, [&]() { return Keys->System->ASkillInUseBlocks(Handle)
				|| (!EveryRuns(*Keys, Handle) && EveryWeaponIsAway(*Keys)); });
			if (Keys->System->ASkillInUseBlocks(Handle))
			{
				Test.AddError(What + TEXT(": another skill in use keeps it waiting for ever: ") + EveryOtherInUse(*Keys, Handle));
			}
			Keys->Player->SetActorLocation(FVector::ZeroVector);
			Keys->Fill();
			Keys->Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 2.0f);
			if (Enemy)
			{
				Enemy->Actor->SetActorLocation(FVector(150.0f, 0.0f, 0.0f));
			}
			else if (!Way.bNoTarget)
			{
				Enemy = MakeUnique<FLastVoidCreature>(Keys->World, FVector(150.0f, 0.0f, 0.0f));
			}
			// A CHANGE OF GEAR GRANTS THE WORN WEAPON'S OWN SKILLS ANEW, beside the one asked here, and the key would start the one
			// on it. IN THE GAME A KEY HOLDS ONE: there the skill asked would be the worn weapon's and be granted anew itself.
			// Only what the break granted is taken away, and only after the question above.
			if (Way.bChangesGear)
			{
				for (const FGameplayAbilitySpecHandle& Of : GrantedByTheBreak)
				{
					Keys->System->ClearAbility(Of);
				}
			}
			const int32 Before = Keys->StartsOf(Skill);
			const bool bRunsOn = EveryRuns(*Keys, Handle);
			if (bRunsOn)
			{
				Keys->Press(Slot, 3); // This one switches it off.
			}
			// HELD UNTIL IT STARTS, two seconds at most: what is left of its own swing, or of another skill's, comes first.
			Keys->Down(Slot);
			Keys->Frames(1);
			for (int32 Tenth = 0; Tenth < 20 && Keys->StartsOf(Skill) == Before; ++Tenth)
			{
				EveryLetPass(*Keys, 0.1f);
			}
			Keys->Up(Slot);
			Keys->Frames(1); // SEEN UP, or the next use's press of the same key is no fresh one, which an aura asks for.
			if (Keys->StartsOf(Skill) == Before && !(bRunsOn && Row.Shape == ECataclysmSkillShape::Deployable))
			{
				Test.AddError(What + TEXT(": a fresh press, held for two seconds, did not start it"));
			}
			Test.TestEqual(*(What + TEXT(": presses found nothing left to end the use")), Keys->System->PressesUnansweredCount(), 0);
		}

		Test.AddInfo(FString::Printf(TEXT("%d uses asked for, %d started. Not started: %s"), Asked, Started,
									 *FString::Join(NeverStarted, TEXT("; "))));
		Test.TestTrue(TEXT("set-up: some use was asked for"), Asked > 0);
		if (!Way.bNoTarget)
		{
			Test.TestTrue(*FString::Printf(TEXT("set-up: at least three quarters of the uses started, and %d of %d did. Not started: %s"),
										   Started, Asked, *FString::Join(NeverStarted, TEXT("; "))), Started * 4 >= Asked * 3);
		}
		return true;
	}

	/** A ring worn from the bag by the inventory's own right click. */
	void EveryWearARing(FEveryUse& Use)
	{
		UCataclysmInventoryComponent* const Bag = Use.Keys.Player->GetInventory();
		FCataclysmItem Ring;
		Ring.Base = FName(TEXT("Ring_Band"));
		ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
		UCataclysmWearing::WearFromCarried(Bag, Use.Keys.Player->GetEquipment(), Bag->AddItem(Ring), Went);
	}
}

/** Nothing breaks in: the control of every test below. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillNothingBreaksInTest,
	"Cataclysm.EverySkillAnswers.WhenNothingBreaksIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillNothingBreaksInTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	return EverySkillAnswers(*this, Way);
}

/** No enemy is there. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillNoTargetTest,
	"Cataclysm.EverySkillAnswers.WithNoEnemyInReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillNoTargetTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.bNoTarget = true;
	return EverySkillAnswers(*this, Way);
}

/** The enemy it was aimed at dies, and is gone the frame after. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillTargetDiesTest,
	"Cataclysm.EverySkillAnswers.WhenItsTargetDies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillTargetDiesTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		if (Use.Enemy)
		{
			Use.Enemy->Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
			Use.Keys.Frames(1);
			Use.Enemy.Reset();
		}
	};
	return EverySkillAnswers(*this, Way);
}

/** A ring goes on from the bag by the inventory's right click. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillRingTest,
	"Cataclysm.EverySkillAnswers.WhenARingIsPutOnByTheRightClick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillRingTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = EveryWearARing;
	Way.bChangesGear = true;
	return EverySkillAnswers(*this, Way);
}

/** The key stays down for a second and more. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillHeldTest,
	"Cataclysm.EverySkillAnswers.WhenItsKeyIsHeldThroughout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillHeldTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.bHeld = true;
	return EverySkillAnswers(*this, Way);
}

/** Its press is saved behind another skill's, and its key is up when it is used. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillSavedTest,
	"Cataclysm.EverySkillAnswers.WhenItsPressWasSavedAndItsKeyIsUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillSavedTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.bSaved = true;
	return EverySkillAnswers(*this, Way);
}

/** Its user is stunned for a second. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillStunTest,
	"Cataclysm.EverySkillAnswers.WhenItsUserIsStunned",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillStunTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		UCataclysmSkillEffects::ApplyStun(Use.Enemy ? Use.Enemy->Actor : nullptr, Use.Keys.Player, 1.0f, 0.0f, /*bStunIsDesigned=*/true);
	};
	return EverySkillAnswers(*this, Way);
}

/** Its user is frightened for a second. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillFearTest,
	"Cataclysm.EverySkillAnswers.WhenItsUserIsFeared",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillFearTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		UCataclysmFear::ApplyFear(Use.Enemy ? Use.Enemy->Actor : nullptr, Use.Keys.Player, 1.0f, FVector(300.0f, 0.0f, 0.0f));
	};
	return EverySkillAnswers(*this, Way);
}

/** Its user is shoved four metres. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillShoveTest,
	"Cataclysm.EverySkillAnswers.WhenItsUserIsShoved",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillShoveTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		UCataclysmSkillEffects::ApplyKnockback(Use.Enemy ? Use.Enemy->Actor : nullptr, Use.Keys.Player, 400.0f);
	};
	return EverySkillAnswers(*this, Way);
}

/** Its user dies and comes back a second later. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillDeathTest,
	"Cataclysm.EverySkillAnswers.WhenItsUserDiesAndComesBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillDeathTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		Use.Keys.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
		Use.Keys.Player->HandleDeath();
		EveryLetPass(Use.Keys, 1.0f);
		Use.Keys.Player->Revive();
		Use.Keys.Fill();
	};
	return EverySkillAnswers(*this, Way);
}

/** Its user's attack speed falls to a third of what it was and then goes to three times it. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillSpeedTest,
	"Cataclysm.EverySkillAnswers.WhenItsAttackSpeedChanges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		Use.Keys.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 0.7f);
		Use.Keys.Frames(6);
		Use.Keys.Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), 6.0f);
	};
	return EverySkillAnswers(*this, Way);
}

/** The floor is cleared as a change of floor clears it, and its user stands elsewhere. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillFloorTest,
	"Cataclysm.EverySkillAnswers.WhenTheFloorChanges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillFloorTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		Use.Enemy.Reset();
		UCataclysmFloorContents::ClearTheFloor(*Use.Keys.World, /*bCarryFollowers=*/true);
		Use.Keys.Player->SetActorLocation(FVector(3000.0f, 0.0f, 0.0f));
	};
	return EverySkillAnswers(*this, Way);
}

/** The game is paused for half a second. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillPauseTest,
	"Cataclysm.EverySkillAnswers.WhenTheGameIsPaused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillPauseTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		Use.Keys.Controller->SetPause(true);
		Use.Keys.Frames(30);
		Use.Keys.Controller->SetPause(false);
	};
	return EverySkillAnswers(*this, Way);
}

/** Another skill is pressed in the middle of it, whose movement cuts its own off. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillOtherTest,
	"Cataclysm.EverySkillAnswers.WhenAnotherSkillIsPressed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillOtherTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FEveryWay Way;
	Way.Breaks = [](FEveryUse& Use)
	{
		const ECataclysmAbilitySlot Other =
			Use.Skill->Slot == ECataclysmAbilitySlot::Special ? ECataclysmAbilitySlot::Support : ECataclysmAbilitySlot::Special;
		Use.Keys.Grant<UCataclysmStrikeSkill>(Other, TEXT("Range=3; Radius=1"));
		Use.Keys.Press(Other, 3);
	};
	return EverySkillAnswers(*this, Way);
}

/**
 * EVERY HEAVY WITH EVERY ULTIMATE OF ITS WEAPON, of all damage types: the Ultimate is pressed while the Heavy's blow or its shot is
 * still on its way, and begins when the Heavy's swing is over. Asked for by the coordinating session on 2026-12-24, for the owner's Null Bolt and Silence of 2026-12-22.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryHeavyWithEveryUltimateTest,
	"Cataclysm.EverySkillAnswers.EveryHeavyWhenAnUltimateOfItsWeaponBegins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEveryHeavyWithEveryUltimateTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	const auto WeaponOf = [](const FName Row)
	{
		TArray<FString> Cells;
		Row.ToString().ParseIntoArray(Cells, TEXT("_"));
		return Cells.Num() >= 3 ? Cells[1] : FString();
	};
	TMap<FString, TArray<FCataclysmWeaponSkill>> Ultimates;
	int32 Most = 0;
	for (const FCataclysmWeaponSkill& Row : EveryBuiltRow())
	{
		if (UCataclysmWeaponSkills::DesignedSlotOf(Row) == ECataclysmAbilitySlot::Ultimate)
		{
			TArray<FCataclysmWeaponSkill>& OfTheWeapon = Ultimates.FindOrAdd(WeaponOf(Row.RowName));
			OfTheWeapon.Add(Row);
			Most = FMath::Max(Most, OfTheWeapon.Num());
		}
	}
	if (!TestTrue(TEXT("set-up: some weapon has several Ultimates"), Most > 1))
	{
		return false;
	}
	int32 Asked = 0;
	int32 Begun = 0;
	int32 WhileItRan = 0;
	for (int32 Which = 0; Which < Most; ++Which)
	{
		const auto TheUltimateFor = [&](const FName Heavy) -> const FCataclysmWeaponSkill*
		{
			const TArray<FCataclysmWeaponSkill>* const OfTheWeapon = Ultimates.Find(WeaponOf(Heavy));
			return OfTheWeapon && OfTheWeapon->IsValidIndex(Which) ? &(*OfTheWeapon)[Which] : nullptr;
		};
		FEveryWay Way;
		Way.Asks = [&](const FCataclysmWeaponSkill& Row)
		{
			return UCataclysmWeaponSkills::DesignedSlotOf(Row) == ECataclysmAbilitySlot::Heavy && TheUltimateFor(Row.RowName);
		};
		Way.Breaks = [&](FEveryUse& Use)
		{
			const FCataclysmWeaponSkill& Row = *TheUltimateFor(Use.Row);
			Use.Also = Use.Keys.System->GiveAbilityInSlot(UCataclysmWeaponSkills::TemplateFor(Row.Shape),
														   ECataclysmAbilitySlot::Ultimate, /*Level=*/1, Use.Keys.Player);
			FGameplayAbilitySpec* const Spec = Use.Keys.System->FindAbilitySpecFromHandle(Use.Also);
			UCataclysmSkillTemplate* const Ultimate = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Ultimate)
			{
				AddError(FString::Printf(TEXT("%s was not granted"), *Row.RowName.ToString()));
				return;
			}
			UCataclysmWeaponSkills::StampOnto(*Ultimate, Row);
			Ultimate->CooldownOverride = 0.0f;
			Ultimate->FervourCostOverride = 0.0f;
			// HELD UNTIL IT BEGINS, as soon as the game lets it: the Heavy's own swing comes first.
			Use.Keys.Down(ECataclysmAbilitySlot::Ultimate);
			for (int32 Frame = 0; Frame < 90 && Use.Keys.StartsOf(Ultimate) == 0; ++Frame)
			{
				Use.Keys.Frames(1);
			}
			Use.Keys.Up(ECataclysmAbilitySlot::Ultimate);
			Use.Keys.Frames(1);
			++Asked;
			Begun += Use.Keys.StartsOf(Ultimate) > 0 ? 1 : 0;
			WhileItRan += Use.Keys.StartsOf(Ultimate) > 0 && Use.Skill->IsActive() ? 1 : 0;
		};
		EverySkillAnswers(*this, Way);
	}
	// THE LAST COUNT IS TOLD AND NOT ASKED FOR. Since 2026-12-30 a Heavy's use is over with its swing, whatever of it still
	// flies, and the Ultimate waits for that swing, so it is nought: 0 of 334 that day. Two kinds of
	// Heavy could still be in use: one still being charged (Backswing), and one that waits for what it threw
	// (`UCataclysmProjectileSkill::WaitsForWhatItThrew`), which none does by its own row: it takes an enchantment that lets
	// it stay, be gone to or carry its user, and none is worn here.
	AddInfo(FString::Printf(TEXT("%d of %d Ultimates began, %d of them while the Heavy's use still ran"), Begun, Asked, WhileItRan));
	return TestTrue(TEXT("set-up: at least three quarters of the Ultimates began"), Begun * 4 >= Asked * 3);
}

/**
 * THE ROWS THAT KEEP A USE OPEN LONGER THAN ITS OWN NUMBERS, each worn by every skill of the shape it is for, with nothing
 * breaking in and with the floor changing in the middle: a shot and what it left are gone then, and the use must not wait for them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillOpenRowsTest,
	"Cataclysm.EverySkillAnswers.WithEachRowThatKeepsAUseOpen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillOpenRowsTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	struct FOpenRow
	{
		const TCHAR* Stat;
		float Value;
		ECataclysmSkillShape Shape;
	};
	const FOpenRow OpenRows[] = {
		{UCataclysmProjectileSkill::RackThrowsAddedByKillsStat, 3.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmProjectileSkill::ProjectileRackBurstsTwicePercentStat, 50.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmProjectileSkill::RackHeldManaPerThrowStat, 1.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmProjectileSkill::RackGathersWhileHeldStat, 1.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmProjectileSkill::ProjectileStaysSecondsStat, 3.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmProjectileSkill::HangsBeforeItBurstsSecondsStat, 1.0f, ECataclysmSkillShape::Projectile},
		{UCataclysmStrikeSkill::StrikeLashesAddedByDeathsStat, 1.0f, ECataclysmSkillShape::Strike},
		{UCataclysmStrikeSkill::StrikeStaysSecondsStat, 2.0f, ECataclysmSkillShape::Strike},
		{UCataclysmStrikeSkill::StrikeThrownMetresStat, 8.0f, ECataclysmSkillShape::Strike},
		{UCataclysmMovementSkill::MovementRushesWhileHeldStat, 1.0f, ECataclysmSkillShape::Movement},
		{UCataclysmMovementSkill::LeapHeldSinkSecondsStat, 1.0f, ECataclysmSkillShape::Movement},
		{UCataclysmMovementSkill::LeapHeldHangSecondsStat, 1.0f, ECataclysmSkillShape::Movement},
		{UCataclysmMovementSkill::BlinkHeldUnderSecondsStat, 1.0f, ECataclysmSkillShape::Movement},
	};
	for (const FOpenRow& Open : OpenRows)
	{
		FEveryWay Way;
		Way.Stat = Open.Stat;
		Way.Value = Open.Value;
		Way.Only = Open.Shape;
		Way.bOnlyAfterTheBlow = true;
		EverySkillAnswers(*this, Way);
		Way.Breaks = [](FEveryUse& Use)
		{
			Use.Enemy.Reset();
			UCataclysmFloorContents::ClearTheFloor(*Use.Keys.World, /*bCarryFollowers=*/true);
		};
		EverySkillAnswers(*this, Way);
	}
	return true;
}

/**
 * WITH THE GAME'S OWN WEAPONS: each weapon of each damage type in the hands, its Heavy pressed, and the weapon taken off and put
 * on again in the middle of the use. The Heavy of the weapon in the hands then answers its key.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEverySkillWeaponChangedTest,
	"Cataclysm.EverySkillAnswers.TheHeavyOfEveryWeaponWhenTheWeaponGoesOffAndOnInItsUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmEverySkillWeaponChangedTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	int32 Asked = 0;
	for (const FCataclysmWeaponSkill& Row : EveryBuiltRow())
	{
		if (UCataclysmWeaponSkills::DesignedSlotOf(Row) != ECataclysmAbilitySlot::Heavy)
		{
			continue;
		}
		TArray<FString> Cells;
		Row.RowName.ToString().ParseIntoArray(Cells, TEXT("_"));
		FKeyedPlayer Keys;
		UCataclysmWeaponSlotsComponent* const Slots = Keys.Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		if (!TestTrue(TEXT("set-up: a key reaches a skill, and the player holds weapons"), Keys.IsUsable() && Slots && Cells.Num() >= 3))
		{
			return false;
		}
		const FString Weapon = Cells[1];
		Slots->SetDamageType(Cells[0]);
		const auto TheHeavy = [&Keys]() -> UCataclysmSkillTemplate*
		{
			for (const FGameplayAbilitySpec& Spec : Keys.System->GetActivatableAbilities())
			{
				UCataclysmSkillTemplate* const Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
				if (Skill && Skill->Slot == ECataclysmAbilitySlot::Heavy)
				{
					return Skill;
				}
			}
			return nullptr;
		};
		Slots->EquipWeaponType(Weapon);
		UCataclysmSkillTemplate* const First = TheHeavy();
		if (!First)
		{
			continue; // A row of a weapon the player cannot hold.
		}
		++Asked;
		Keys.Fill();
		const FLastVoidCreature Enemy(Keys.World, FVector(150.0f, 0.0f, 0.0f));
		Keys.Down(ECataclysmAbilitySlot::Heavy);
		Keys.Frames(6);
		Slots->UnequipWeapon();
		Keys.Frames(6);
		Slots->EquipWeaponType(Weapon);
		Keys.Frames(6);
		Keys.Up(ECataclysmAbilitySlot::Heavy);
		EveryLetPass(Keys, 5.0f);

		UCataclysmSkillTemplate* const Again = TheHeavy();
		if (!TestNotNull(*FString::Printf(TEXT("%s: the Heavy is back with its weapon"), *Row.RowName.ToString()), Again))
		{
			continue;
		}
		Keys.Fill();
		const int32 Before = Keys.StartsOf(Again);
		Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
		TestTrue(*FString::Printf(TEXT("%s: a fresh press starts it"), *Row.RowName.ToString()), Keys.StartsOf(Again) > Before);
	}
	return TestTrue(TEXT("set-up: more than twenty weapons' Heavies were asked"), Asked > 20);
}

/**
 * THE SAFETY NET ITSELF, made to act: a use whose every timer is taken away. Its next press ends it, says so once, and starts the
 * skill; and so does a press of another skill that would wait for it. In a test the line is an error, expected here.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmUnansweredPressTest,
	"Cataclysm.EverySkillAnswers.AUseNothingWillEndEndsAtTheNextPressAndIsNamed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmUnansweredPressTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	AddExpectedError(TEXT("PRESS UNANSWERED: A Skill Of A Key"), EAutomationExpectedErrorFlags::Contains, 2);

	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* const Spin = Keys.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, TEXT("Range=3; Radius=3; Duration=2; Interval=0.5"));
	UCataclysmStrikeSkill* const Other = Keys.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Special, TEXT("Range=3; Radius=1"));
	if (!TestTrue(TEXT("set-up: both skills are granted"), Spin && Other))
	{
		return false;
	}
	const auto LoseItsTimers = [&]()
	{
		Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
		Keys.World->GetTimerManager().ClearAllTimersForObject(Spin);
		Keys.Seconds(5.0f);
		return Spin->IsActive();
	};

	TestTrue(TEXT("set-up: with its timers gone its use never ends"), LoseItsTimers());
	const int32 Before = Keys.StartsOf(Spin);
	Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
	TestEqual(TEXT("its next press starts it"), Keys.StartsOf(Spin), Before + 1);
	TestEqual(TEXT("and is said once"), Keys.System->PressesUnansweredCount(), 1);
	Keys.Seconds(5.0f);
	TestFalse(TEXT("and that use ends by itself"), Spin->IsActive());

	TestTrue(TEXT("set-up: and again its use never ends"), LoseItsTimers());
	Keys.Press(ECataclysmAbilitySlot::Special, 3);
	TestEqual(TEXT("a press of another skill, which would wait for it, starts that one"), Keys.StartsOf(Other), 1);
	TestFalse(TEXT("and the use is over"), Spin->IsActive());
	TestEqual(TEXT("said once more"), Keys.System->PressesUnansweredCount(), 2);

	// CONTROL: A USE THAT RUNS AS IT SHOULD IS LEFT ALONE by its own presses, however long it has run.
	Keys.Seconds(3.0f);
	Spin->Params.Duration = 6.0f;
	Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
	Keys.Seconds(3.0f);
	const int32 Running = Keys.StartsOf(Spin);
	Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
	TestTrue(TEXT("a spin of six seconds still runs after three"), Spin->IsActive());
	TestEqual(TEXT("and a press then starts nothing"), Keys.StartsOf(Spin), Running);
	TestEqual(TEXT("and says nothing"), Keys.System->PressesUnansweredCount(), 2);
	return true;
}

/** A shot the floor's change removes in flight ends the use that waits for it, one throw and a rack alike. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRemovedShotTest,
	"Cataclysm.EverySkillAnswers.AShotRemovedInFlightEndsTheUseThatWaitsForIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRemovedShotTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmProjectileSkill* const Throw = Keys.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Heavy, TEXT("Range=30; Speed=1000; Radius=0.5"));
	if (!TestNotNull(TEXT("set-up: the skill is granted"), Throw))
	{
		return false;
	}
	// A THROW WHOSE SECOND PRESS HAS A MEANING WHILE IT FLIES, so its use waits for it: since 2026-12-30 a player's throw
	// with no such text is over as it leaves the hand (`UCataclysmProjectileSkill::UseEndsAsItsShotsLeave`).
	Keys.Wears(UCataclysmProjectileSkill::ProjectileRecastGoesToItStat, 1.0f);
	Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
	// IT LEAVES THE HAND WHEN THE THROW'S SWING CONNECTS, a part of a second after the press.
	int32 Flying = 0;
	for (int32 Frame = 0; Frame < 60 && Flying == 0; ++Frame)
	{
		Keys.Frames(1);
		for (TActorIterator<ACataclysmProjectile> Shot(Keys.World); Shot; ++Shot)
		{
			++Flying;
		}
	}
	if (!TestTrue(TEXT("set-up: its shot flies and its use waits for it"), Flying == 1 && Throw->IsActive()))
	{
		return false;
	}
	UCataclysmFloorContents::ClearTheFloor(*Keys.World, /*bCarryFollowers=*/true);
	Keys.Frames(2);
	TestFalse(TEXT("the shot gone, the use is over"), Throw->IsActive());
	Keys.Seconds(1.0f);
	const int32 Before = Keys.StartsOf(Throw);
	Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
	TestEqual(TEXT("and a fresh press throws again"), Keys.StartsOf(Throw), Before + 1);
	TestEqual(TEXT("without the safety net"), Keys.System->PressesUnansweredCount(), 0);
	return true;
}

/** A press of the Heavy's mouse button over an open screen starts nothing and is said once, however long it is held. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPressToAScreenTest,
	"Cataclysm.EverySkillAnswers.APressThatGoesToAScreenIsSaidOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPressToAScreenTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* const Heavy = Keys.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, TEXT("Range=3; Radius=1"));
	Keys.Controller->SetCursorOverInterfaceForTest(true);
	Keys.Press(ECataclysmAbilitySlot::Heavy, 20);
	TestEqual(TEXT("over a screen it starts nothing"), Keys.StartsOf(Heavy), 0);
	TestEqual(TEXT("and one press is said once"), Keys.Controller->PressesToAScreenSeen(), 1);
	Keys.Controller->SetCursorOverInterfaceForTest(false);
	Keys.Press(ECataclysmAbilitySlot::Heavy, 3);
	TestEqual(TEXT("the screen gone, the next press starts it"), Keys.StartsOf(Heavy), 1);
	TestEqual(TEXT("and nothing more is said"), Keys.Controller->PressesToAScreenSeen(), 1);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The six skills of a weapon set, granted by the game to their keys, played two and more at a time.
// ---------------------------------------------------------------------------------------------------------------------
namespace CataclysmEverySkillAnswersTest
{
	/** What is worn, and what the player has put on a key by hand. */
	struct FEverySet
	{
		FString Name;
		TArray<TTuple<ECataclysmGearSlot, FString, FString>> Worn; // The hand, the item's base, its damage type.
		TArray<TPair<ECataclysmAbilitySlot, FName>> Chosen;
	};

	/** The owner's own, out of their logs of 2026-12-23: Restless Spirits on the Heavy's key, Hungering Soul on the Special's. */
	FEverySet TheOwnersSet()
	{
		FEverySet Set;
		Set.Name = TEXT("the owner's wand and shield");
		Set.Worn.Emplace(ECataclysmGearSlot::Weapon1, FString(TEXT("Weapon_Wand")), FString(TEXT("Death")));
		Set.Worn.Emplace(ECataclysmGearSlot::Weapon2, FString(TEXT("Weapon_Shield")), FString(TEXT("War")));
		Set.Chosen.Emplace(ECataclysmAbilitySlot::Heavy, FName(TEXT("Death_Wand_Special")));
		Set.Chosen.Emplace(ECataclysmAbilitySlot::Special, FName(TEXT("Death_Wand_Heavy")));
		Set.Chosen.Emplace(ECataclysmAbilitySlot::Support, FName(TEXT("War_All_Aura")));
		Set.Chosen.Emplace(ECataclysmAbilitySlot::Aura, FName(TEXT("Death_All_Aura")));
		Set.Chosen.Emplace(ECataclysmAbilitySlot::Ultimate, FName(TEXT("Death_Wand_Ultimate")));
		Set.Chosen.Emplace(ECataclysmAbilitySlot::Movement, FName(TEXT("War_Shield_Movement")));
		return Set;
	}

	const TArray<ECataclysmAbilitySlot>& EveryOtherKey()
	{
		static const TArray<ECataclysmAbilitySlot> Keys = {ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
			ECataclysmAbilitySlot::Aura, ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement};
		return Keys;
	}

	/** One player who wears a set, with an enemy in reach. */
	struct FEveryPlayerOfASet
	{
		FKeyedPlayer Keys;
		TUniquePtr<FLastVoidCreature> Enemy;
		FString WhyNot;
		bool bNoRoomForItsTrap = false; // The Heavy places a trap and all Fervour is reserved: refused by the rule, and no fault.

		explicit FEveryPlayerOfASet(const FEverySet& Set, const TCHAR* GameOption = TEXT("game=/Script/Engine.GameModeBase"))
			: Keys(GameOption)
		{
			ACataclysmPlayerState* const State = Keys.Player ? Keys.Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
			UCataclysmEquipmentComponent* const Equipment = Keys.Player ? Keys.Player->GetEquipment() : nullptr;
			if (!Keys.IsUsable() || !State || !Equipment)
			{
				WhyNot = TEXT("no key reaches a skill, or the player has no gear");
				return;
			}
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			Equipment->Unequip(ECataclysmGearSlot::Weapon1, Removed); // The Greataxe a player begins with.
			for (const TTuple<ECataclysmGearSlot, FString, FString>& Each : Set.Worn)
			{
				FCataclysmItem Item;
				Item.Base = FName(*Each.Get<1>());
				Item.DamageTypes = {FName(*Each.Get<2>())};
				const ECataclysmEquipResult Result = Equipment->EquipInto(Item, Each.Get<0>(), Removed, AlsoRemoved);
				if (Result != ECataclysmEquipResult::Equipped && Result != ECataclysmEquipResult::Swapped)
				{
					WhyNot = Each.Get<1>() + TEXT(" does not go on");
					return;
				}
			}
			for (const TPair<ECataclysmAbilitySlot, FName>& Each : Set.Chosen)
			{
				FString Reason;
				if (!State->AssignSkill(Each.Key, Each.Value, Reason))
				{
					WhyNot = Each.Value.ToString() + TEXT(" does not go on its key: ") + Reason;
					return;
				}
			}
			Keys.Fill();
			Enemy = MakeUnique<FLastVoidCreature>(Keys.World, FVector(150.0f, 0.0f, 0.0f));
			if (!On(ECataclysmAbilitySlot::Heavy))
			{
				WhyNot = TEXT("no skill on the Heavy's key");
			}
		}

		UCataclysmSkillTemplate* On(const ECataclysmAbilitySlot Slot) const
		{
			for (const FGameplayAbilitySpec& Spec : Keys.System->GetActivatableAbilities())
			{
				UCataclysmSkillTemplate* const Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
				if (Skill && Skill->Slot == Slot)
				{
					return Skill;
				}
			}
			return nullptr;
		}

		/** Every key up and twenty seconds at most to come to rest; then empty, or what leaves the Heavy's key without an answer. */
		FString WhatIsWrongWithTheHeavy()
		{
			for (const ECataclysmAbilitySlot Slot : EveryOtherKey())
			{
				Keys.Up(Slot);
			}
			Keys.Up(ECataclysmAbilitySlot::Heavy);
			Keys.Frames(1);
			const FGameplayAbilitySpecHandle Handle = On(ECataclysmAbilitySlot::Heavy)->GetCurrentAbilitySpecHandle();
			for (int32 Twice = 0; Twice < 2; ++Twice)
			{
				// A PRESS THAT IS STILL SAVED BEGINS FIRST, and may take the weapon away (Buried Fire, ten seconds).
				EveryLetPassWhile(Keys, [&]() { return Keys.System->HasASavedPress() || Keys.System->ASkillInUseBlocks(Handle)
					|| EveryRuns(Keys, Handle) || EveryWeaponIsAway(Keys) || UCataclysmSkillEffects::IsStunned(Keys.Player); });
			}
			if (Keys.System->ASkillInUseBlocks(Handle))
			{
				return TEXT("ANOTHER SKILL BLOCKS IT: ") + EveryOtherInUse(Keys, Handle);
			}
			UCataclysmSkillTemplate* const Heavy = On(ECataclysmAbilitySlot::Heavy);
			if (EveryRuns(Keys, Handle))
			{
				return TEXT("ITS OWN USE IS NOT OVER: ") + Heavy->PressUnansweredLine();
			}
			Keys.Fill();
			Keys.Player->SetActorLocation(FVector::ZeroVector);
			Enemy->Actor->SetActorLocation(FVector(150.0f, 0.0f, 0.0f));
			const int32 Before = Keys.StartsOf(Heavy);
			Keys.Down(ECataclysmAbilitySlot::Heavy);
			Keys.Frames(1);
			EveryLetPassWhile(Keys, [&]() { return Keys.StartsOf(Heavy) == Before; });
			Keys.Up(ECataclysmAbilitySlot::Heavy);
			Keys.Frames(1);
			if (Keys.StartsOf(Heavy) == Before && Heavy->PressRefusalLine(Keys.System).Contains(TEXT("can be placed no")))
			{
				bNoRoomForItsTrap = true;
				return FString();
			}
			if (Keys.StartsOf(Heavy) == Before)
			{
				return TEXT("A FRESH PRESS HELD FOR TEN SECONDS DOES NOT START IT, and nothing blocks it: ") + EveryOtherInUse(Keys, Handle);
			}
			return Keys.System->PressesUnansweredCount() > 0 ? FString(TEXT("A PRESS HAD TO END A USE THAT NOTHING ELSE WOULD")) : FString();
		}
	};

	struct FEveryCount
	{
		int32 Cases = 0;
		int32 BothStarted = 0;
		int32 Wrong = 0;
		int32 NoRoom = 0;
	};

	/** The Heavy with each other skill of `Set`, in both orders, at three moments. */
	void EveryPairOf(FAutomationTestBase& Test, const FEverySet& Set, FEveryCount& Count)
	{
		static const TCHAR* const Moments[] = {TEXT("in its wind-up"), TEXT("right after its blow"), TEXT("both keys held for three seconds")};
		for (const ECataclysmAbilitySlot Other : EveryOtherKey())
		{
			for (int32 Which = 0; Which < 6; ++Which)
			{
				const int32 Moment = Which / 2;
				const bool bHeavyFirst = Which % 2 == 0;
				FEveryPlayerOfASet Player(Set);
				if (!Player.WhyNot.IsEmpty())
				{
					Test.AddError(Set.Name + TEXT(": set-up: ") + Player.WhyNot);
					return;
				}
				const FKeyedPlayer& Keys = Player.Keys;
				const UCataclysmSkillTemplate* const Beside = Player.On(Other);
				if (!Beside)
				{
					break; // No skill of this set is on that key.
				}
				const ECataclysmAbilitySlot First = bHeavyFirst ? ECataclysmAbilitySlot::Heavy : Other;
				const ECataclysmAbilitySlot Second = bHeavyFirst ? Other : ECataclysmAbilitySlot::Heavy;
				const UCataclysmSkillTemplate* const Begun = Player.On(First);
				const UCataclysmSkillTemplate* const Next = Player.On(Second);
				const FString What = FString::Printf(TEXT("%s: %s first, then %s, %s"), *Set.Name, *Begun->SkillName, *Next->SkillName,
													 Moments[Moment]);
				Keys.Down(First);
				Keys.Frames(2);
				if (Moment != 2)
				{
					Keys.Up(First);
				}
				if (Moment == 1)
				{
					Keys.Frames(1);
					for (int32 Frame = 0; Frame < 120 && Begun->IsWaitingForTheSwingToConnect(); ++Frame)
					{
						Keys.Frames(1);
					}
				}
				Keys.Down(Second);
				Keys.Frames(2);
				if (Moment == 2)
				{
					Keys.Frames(180);
				}
				Keys.Up(First);
				Keys.Up(Second);
				Keys.Frames(60);
				++Count.Cases;
				Count.BothStarted += Keys.StartsOf(Begun) > 0 && Keys.StartsOf(Next) > 0 ? 1 : 0;
				const FString Wrong = Player.WhatIsWrongWithTheHeavy();
				Count.NoRoom += Player.bNoRoomForItsTrap ? 1 : 0;
				if (!Wrong.IsEmpty())
				{
					++Count.Wrong;
					Test.AddError(What + TEXT(": ") + Wrong);
				}
			}
		}
	}

	/** `Rounds` of three seconds in which all six keys go down and up at random, and after each the same question. */
	void EveryKeyAtRandom(FAutomationTestBase& Test, const FEverySet& Set, int32 Rounds, FEveryCount& Count)
	{
		FRandomStream Random(20261224);
		TUniquePtr<FEveryPlayerOfASet> Player;
		for (int32 Round = 0; Round < Rounds; ++Round)
		{
			if (!Player || Round % 20 == 0)
			{
				Player.Reset();
				Player = MakeUnique<FEveryPlayerOfASet>(Set);
				if (!Player->WhyNot.IsEmpty())
				{
					Test.AddError(Set.Name + TEXT(": set-up: ") + Player->WhyNot);
					return;
				}
			}
			const FKeyedPlayer& Keys = Player->Keys;
			Keys.Fill();
			TArray<ECataclysmAbilitySlot> Six = EveryOtherKey();
			Six.Add(ECataclysmAbilitySlot::Heavy);
			TSet<ECataclysmAbilitySlot> Down;
			FString Pressed;
			for (int32 Step = 0; Step < 60; ++Step)
			{
				for (const ECataclysmAbilitySlot Slot : Six)
				{
					if (Random.FRand() >= 0.08f)
					{
						continue;
					}
					const bool bWasDown = Down.Remove(Slot) > 0;
					if (bWasDown)
					{
						Keys.Up(Slot);
					}
					else
					{
						Down.Add(Slot);
						Keys.Down(Slot);
					}
					Pressed += FString::Printf(TEXT(" %d%s%d"), Step * 3, bWasDown ? TEXT("-") : TEXT("+"), static_cast<int32>(Slot));
				}
				Keys.Frames(3);
			}
			++Count.Cases;
			const FString Wrong = Player->WhatIsWrongWithTheHeavy();
			Count.NoRoom += Player->bNoRoomForItsTrap ? 1 : 0;
			Player->bNoRoomForItsTrap = false;
			if (!Wrong.IsEmpty())
			{
				++Count.Wrong;
				Test.AddError(FString::Printf(TEXT("%s: round %d at random: %s. Keys (frame, + down, - up, slot):%s"), *Set.Name, Round, *Wrong,
											  *Pressed));
				Player.Reset(); // A new player for the next round, so one fault is counted once.
			}
		}
	}
}

/**
 * THE OWNER'S OWN SIX SKILLS ON THE KEYS THEY PUT THEM ON, each with the Heavy, and all six at random: afterwards nothing may
 * block the Heavy's key and a fresh press starts it. The owner, 2026-12-24: "sometimes my heavy attack will stop working until I
 * unequip/requip my weapon".
 *
 * WITH `CATACLYSM_HEAVY_PAIRS=all` IN THE ENVIRONMENT EVERY WEAPON OF DEMONIC, DEATH, WAR AND VOID IS ASKED TOO, and more at
 * random. That takes minutes and is a search, not a part of a whole run.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHeavyBesideTheOthersTest,
	"Cataclysm.EverySkillAnswers.TheHeavyBesideTheOtherFiveSkillsOfItsSet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmHeavyBesideTheOthersTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	const bool bAll = FPlatformMisc::GetEnvironmentVariable(TEXT("CATACLYSM_HEAVY_PAIRS")) == TEXT("all");
	const auto Say = [this](const TCHAR* What, const FEveryCount& Count)
	{
		AddInfo(FString::Printf(TEXT("%s: %d cases, both skills started in %d, %d wrong, %d refused because all Fervour is reserved"), What, Count.Cases,
			Count.BothStarted, Count.Wrong, Count.NoRoom));
	};

	FEveryCount Owners;
	EveryPairOf(*this, TheOwnersSet(), Owners);
	Say(TEXT("THE OWNER'S SET IN PAIRS"), Owners);
	TestEqual(TEXT("set-up: five skills beside the Heavy, two orders, three moments"), Owners.Cases, 30);
	TestTrue(*FString::Printf(TEXT("set-up: in half of them at least both skills start, and in %d they did"), Owners.BothStarted),
			 Owners.BothStarted * 2 >= Owners.Cases);
	FEveryCount AtRandom;
	EveryKeyAtRandom(*this, TheOwnersSet(), bAll ? 400 : 20, AtRandom);
	Say(TEXT("THE OWNER'S SET AT RANDOM"), AtRandom);
	if (!bAll)
	{
		return true;
	}

	int32 Weapons = 0;
	for (const FCataclysmWeaponSkill& Row : EveryBuiltRow())
	{
		const FString Name = Row.RowName.ToString();
		FString Type;
		FString Weapon;
		if (UCataclysmWeaponSkills::DesignedSlotOf(Row) != ECataclysmAbilitySlot::Heavy || !Name.Split(TEXT("_"), &Type, &Weapon)
			|| !Weapon.RemoveFromEnd(TEXT("_Heavy"))
			|| (Type != TEXT("Demonic") && Type != TEXT("Death") && Type != TEXT("War") && Type != TEXT("Void")))
		{
			continue;
		}
		FEverySet Set;
		Set.Name = Type + TEXT(" ") + Weapon;
		Set.Worn.Emplace(Weapon == TEXT("Shield") ? ECataclysmGearSlot::Weapon2 : ECataclysmGearSlot::Weapon1,
						 Weapon == TEXT("2H_Crossbow") ? FString(TEXT("Weapon_Two_Handed_Crossbow")) : TEXT("Weapon_") + Weapon, Type);
		FEveryCount Count;
		EveryPairOf(*this, Set, Count);
		EveryKeyAtRandom(*this, Set, 10, Count);
		Say(*Set.Name, Count);
		++Weapons;
	}
	return TestTrue(TEXT("set-up: more than thirty weapons were asked"), Weapons > 30);
}

/**
 * BOTH ATTACK KEYS HELD, AS THE OWNER PLAYS: the two skills take turns. In their logs of 2026-12-20 to 23 the Heavy's key was held
 * beside another attack key 144 times while the other skill began again and again, once thirteen times in ten seconds, because
 * each held key wiped the other's saved press on every frame. `UCataclysmAbilitySystemComponent::KeepThePress`.
 *
 * AND WITH A COOLDOWN SHORTER THAN THE SWING, as gear makes it: the skill began again inside its own swing, before the one that waited.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTwoAttackKeysHeldTest,
	"Cataclysm.EverySkillAnswers.TwoAttackKeysHeldForTenSecondsTakeTurns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTwoAttackKeysHeldTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	TArray<FEverySet> Sets = {TheOwnersSet()};
	for (const TCHAR* const Type : {TEXT("War"), TEXT("Demonic")})
	{
		FEverySet Axe;
		Axe.Name = FString(Type) + TEXT(" Axe");
		Axe.Worn.Emplace(ECataclysmGearSlot::Weapon1, FString(TEXT("Weapon_Axe")), FString(Type));
		Sets.Add(Axe);
		Axe.Name += TEXT(", half the cooldown");
		Sets.Add(Axe);
	}
	for (const FEverySet& Set : Sets)
	{
		FEveryPlayerOfASet Player(Set);
		const FKeyedPlayer& Keys = Player.Keys;
		if (UCataclysmSkillTemplate* const Short = Player.WhyNot.IsEmpty() ? Player.On(ECataclysmAbilitySlot::Special) : nullptr;
			Short && Set.Name.EndsWith(TEXT("half the cooldown")))
		{
			Short->CooldownOverride = Short->GetBaseCooldown() * 0.5f;
		}
		const ECataclysmAbilitySlot Slots[] = {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special};
		const UCataclysmSkillTemplate* const Skills[] = {Player.WhyNot.IsEmpty() ? Player.On(Slots[0]) : nullptr,
														 Player.WhyNot.IsEmpty() ? Player.On(Slots[1]) : nullptr};
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: a skill on each key (%s)"), *Set.Name, *Player.WhyNot), Skills[0] && Skills[1]))
		{
			continue;
		}
		int32 InARow[] = {0, 0};
		int32 MostInARow = 0;
		Keys.Down(Slots[0]);
		Keys.Down(Slots[1]);
		for (int32 Frame = 0; Frame < 600; ++Frame)
		{
			if (Frame % 30 == 0)
			{
				Keys.Fill();
				Player.Enemy->Actor->SetActorLocation(FVector(150.0f, 0.0f, 0.0f));
			}
			const int32 Before[] = {Keys.StartsOf(Skills[0]), Keys.StartsOf(Skills[1])};
			// READY BUT FOR THE USE THAT RUNS: `IsReadyToUse` answers no while another skill keeps it waiting.
			const auto Waits = [&Skills](const int32 Which) { return Skills[Which]->GetCooldownTimeRemaining() <= 0.0f; };
			const bool bWaits[] = {Waits(0), Waits(1)};
			Keys.Frames(1);
			for (int32 Which = 0; Which < 2; ++Which)
			{
				if (Keys.StartsOf(Skills[Which]) > Before[Which])
				{
					InARow[Which] = bWaits[1 - Which] ? InARow[Which] + 1 : 0;
					InARow[1 - Which] = 0;
					MostInARow = FMath::Max(MostInARow, InARow[Which]);
				}
			}
		}
		Keys.Up(Slots[0]);
		Keys.Up(Slots[1]);
		const FString What = FString::Printf(TEXT("%s: %s began %d times and %s %d times in ten seconds, at most %d in a row while the other waited"),
			*Set.Name, *Skills[0]->SkillName, Keys.StartsOf(Skills[0]), *Skills[1]->SkillName, Keys.StartsOf(Skills[1]), MostInARow);
		AddInfo(What);
		TestTrue(*(What + TEXT(": each at least three times")), Keys.StartsOf(Skills[0]) >= 3 && Keys.StartsOf(Skills[1]) >= 3);
		TestTrue(*(What + TEXT(": never three in a row")), MostInARow < 3);
	}
	return true;
}

/**
 * GEAR PUT ON OVER A USE THAT IS NOT OVER, as in the owner's log of 2026-12-23, 18:36:13 to 18:36:27: Restless Spirits begins, some
 * of its six are away, no enemy is near any more, the inventory opens and the dungeon stands still, two rings go on, the inventory
 * closes, and the right button is pressed again. Twice: the button up before the screen opens, and let go of over it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingsOverAUseTest,
	"Cataclysm.EverySkillAnswers.TheHeavyAfterTwoRingsWentOnInTheMiddleOfItsUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmRingsOverAUseTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	for (const bool bHeldOverTheScreen : {false, true})
	{
		const FString What = bHeldOverTheScreen ? TEXT("let go over the screen: ") : TEXT("let go before the screen: ");
		FEveryPlayerOfASet Player(TheOwnersSet(), TEXT("game=/Script/Cataclysm.CataclysmDungeonGameMode"));
		const FKeyedPlayer& Keys = Player.Keys;
		UCataclysmInventoryComponent* const Bag = Keys.Player ? Keys.Player->GetInventory() : nullptr;
		if (!TestTrue(*(What + TEXT("set-up: the owner's set in a dungeon ") + Player.WhyNot), Player.WhyNot.IsEmpty() && Bag))
		{
			return false;
		}
		constexpr ECataclysmAbilitySlot Heavy = ECataclysmAbilitySlot::Heavy;
		int32 Away = 0;
		const FDelegateHandle Counts = Keys.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda(
			[&Away](AActor* Made) { Away += Cast<ACataclysmProjectile>(Made) ? 1 : 0; }));
		Keys.Down(Heavy);
		Keys.Frames(2);
		if (!bHeldOverTheScreen)
		{
			Keys.Up(Heavy);
		}
		for (int32 Frame = 0; Frame < 120 && Away < 3; ++Frame)
		{
			Keys.Frames(1);
		}
		Keys.World->RemoveOnActorSpawnedHandler(Counts);
		TestTrue(*FString::Printf(TEXT("%sset-up: three spirits are away (%d) and the use goes on"), *What, Away),
				 Away == 3 && EveryRuns(Keys, Player.On(Heavy)->GetCurrentAbilitySpecHandle()));
		Player.Enemy->Actor->SetActorLocation(FVector(100000.0f, 0.0f, 0.0f));

		Keys.Controller->SetInventoryOpenForTest(true);
		Keys.Controller->SetCursorOverInterfaceForTest(true);
		Keys.Frames(3);
		TestTrue(*(What + TEXT("set-up: the inventory pauses the dungeon")), Keys.World->IsPaused());
		if (bHeldOverTheScreen)
		{
			Keys.Up(Heavy);
			Keys.Frames(3);
		}
		for (const TCHAR* const Base : {TEXT("Ring_Band"), TEXT("Ring_Loop")})
		{
			// THE CLICK ITSELF, through the controller, and then what it does to a cell: a test world has no cursor to find one.
			Keys.Press(Heavy, 2);
			FCataclysmItem Ring;
			Ring.Base = FName(Base);
			TestEqual(*(What + TEXT("set-up: a ring goes on")), Keys.Controller->RightPressOnCarriedCell(Keys.Player, Bag->AddItem(Ring)),
					  ECataclysmWearResult::Worn);
		}
		Keys.Controller->SetInventoryOpenForTest(false);
		Keys.Controller->SetCursorOverInterfaceForTest(false);
		Keys.Frames(2);
		TestFalse(*(What + TEXT("set-up: the inventory closed, the game runs")), Keys.World->IsPaused());

		const int32 Before = Keys.StartsOf(Player.On(Heavy));
		const int32 Arrived = Keys.Controller->AbilityPressesSeen();
		Keys.Down(Heavy);
		EveryLetPassWhile(Keys, [&]() { return Keys.StartsOf(Player.On(Heavy)) == Before; });
		Keys.Up(Heavy);
		Keys.Frames(1);
		TestTrue(*(What + TEXT("the press reaches the game")), Keys.Controller->AbilityPressesSeen() > Arrived);
		TestTrue(*(What + TEXT("**a fresh press of the right button starts it, with no enemy near**")),
				 Keys.StartsOf(Player.On(Heavy)) > Before);
		TestEqual(*(What + TEXT("and nothing is wrong with it afterwards")), Player.WhatIsWrongWithTheHeavy(), FString());
	}
	return true;
}

/**
 * THE OWNER'S SIX SKILLS, two of them in use, AND THEN A STUN OF A SECOND OR THE INVENTORY OPENED AND CLOSED in the middle: the Heavy
 * with each other skill in both orders, and afterwards a fresh press of the Heavy starts it.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPairsBrokenIntoTest,
	"Cataclysm.EverySkillAnswers.TheHeavyBesideAnotherSkillThroughAStunAndThroughAnOpenInventory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPairsBrokenIntoTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	int32 Broken = 0;
	for (const ECataclysmAbilitySlot Other : EveryOtherKey())
	{
		for (int32 Which = 0; Which < 4; ++Which)
		{
			const bool bStun = Which < 2;
			const bool bHeavyFirst = Which % 2 == 0;
			FEveryPlayerOfASet Player(TheOwnersSet(), TEXT("game=/Script/Cataclysm.CataclysmDungeonGameMode"));
			const FKeyedPlayer& Keys = Player.Keys;
			if (!TestTrue(*(TEXT("set-up: the owner's set ") + Player.WhyNot), Player.WhyNot.IsEmpty() && Player.On(Other)))
			{
				return false;
			}
			const ECataclysmAbilitySlot First = bHeavyFirst ? ECataclysmAbilitySlot::Heavy : Other;
			const ECataclysmAbilitySlot Second = bHeavyFirst ? Other : ECataclysmAbilitySlot::Heavy;
			const FString What = FString::Printf(TEXT("%s first, then %s, %s: "), *Player.On(First)->SkillName, *Player.On(Second)->SkillName,
												 bStun ? TEXT("a stun of a second") : TEXT("the inventory"));
			Keys.Press(First, 2);
			Keys.Down(Second);
			Keys.Frames(4);
			if (bStun)
			{
				UCataclysmSkillEffects::ApplyStun(Player.Enemy->Actor, Keys.Player, 1.0f, 0.0f, /*bStunIsDesigned=*/true);
				Broken += UCataclysmSkillEffects::IsStunned(Keys.Player) ? 1 : 0; // A Shield Charge cannot be stunned.
				Keys.Frames(20);
			}
			else
			{
				Keys.Controller->SetInventoryOpenForTest(true);
				Keys.Controller->SetCursorOverInterfaceForTest(true);
				Keys.Frames(3);
				Broken += Keys.World->IsPaused() ? 1 : 0;
				Keys.Press(ECataclysmAbilitySlot::Heavy, 2);
				Keys.Controller->SetInventoryOpenForTest(false);
				Keys.Controller->SetCursorOverInterfaceForTest(false);
				Keys.Frames(2);
			}
			Keys.Up(Second);
			Keys.Frames(60);
			TestEqual(*(What + TEXT("nothing is wrong with the Heavy afterwards")), Player.WhatIsWrongWithTheHeavy(), FString());
		}
	}
	AddInfo(FString::Printf(TEXT("%d of 20 cases were broken into"), Broken));
	return TestTrue(TEXT("set-up: most of the twenty cases were broken into"), Broken >= 15);
}

/**
 * A PRESS OF A SKILL'S KEY THAT NEVER REACHES THE GAME IS SAID ONCE, WITH WHAT STOOD IN ITS WAY, and no other press is. The rule
 * first, in all its cases; then a key that goes on to the controller, and one that a widget would have taken.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPressNeverArrivedTest,
	"Cataclysm.EverySkillAnswers.APressThatNeverArrivesIsSaidOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmPressNeverArrivedTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	for (int32 Case = 0; Case < 32; ++Case)
	{
		FCataclysmPressWatch::FFacts Facts;
		Facts.bArrived = (Case & 1) != 0;
		Facts.bHasACharacter = (Case & 2) == 0;
		Facts.bLetTheWalkRun = (Case & 4) != 0;
		Facts.bPausedByAScreen = (Case & 8) != 0;
		Facts.bTyped = (Case & 16) != 0;
		TestEqual(*FString::Printf(TEXT("case %d: only a press that nothing explains gets a line"), Case),
				  FCataclysmPressWatch::GetsALine(Facts), Case == 0);
	}

	FKeyedPlayer Keys;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable()))
	{
		return false;
	}
	constexpr ECataclysmAbilitySlot Heavy = ECataclysmAbilitySlot::Heavy;
	FCataclysmPressWatch Watch(*Keys.Controller);
	int32 Asked = 0;
	const auto Where = [&Asked]() { ++Asked; return FString(TEXT("under the cursor a box")); };

	Watch.WentDown(Keys.KeyOf(Heavy), 10, /*bTyped=*/false, Where);
	Keys.Press(Heavy, 2);
	Watch.Look(12);
	TestEqual(TEXT("a press that arrives gets no line"), Watch.LinesSaid(), 0);

	Watch.WentDown(Keys.KeyOf(Heavy), 20, /*bTyped=*/false, Where);
	Watch.Look(21);
	TestEqual(TEXT("one frame is too early to say"), Watch.LinesSaid(), 0);
	Watch.Look(22);
	Watch.Look(31);
	TestEqual(TEXT("its line waits for the second look"), Watch.LinesSaid(), 0);
	Watch.Look(32);
	Watch.Look(33);
	TestEqual(TEXT("a press that does not arrive gets one line, once"), Watch.LinesSaid(), 1);
	TestTrue(*FString::Printf(TEXT("which names the key, its slot, what lay there and the pause: %s"), *Watch.LastLine()),
			 Watch.LastLine().StartsWith(FString::Printf(TEXT("PRESS NEVER ARRIVED: %s of %s; under the cursor a box; paused no; "),
														 *Keys.KeyOf(Heavy).ToString(), *CataclysmAbilitySlots::Tag(Heavy).ToString())));
	Watch.WentDown(EKeys::F12, 40, /*bTyped=*/false, Where);
	Watch.Look(42);
	Watch.Look(52);
	TestEqual(TEXT("a key of no skill gets none"), Watch.LinesSaid(), 1);
	TestEqual(TEXT("and nobody looks what lay under it"), Asked, 2);
	return true;
}

/**
 * THE LINE OF A LOST PRESS SAYS WHAT THE KEYS DID, so that the next lost key names its cause: a key the player input ignores
 * until it comes up, one that never came to the controller, one that came late, and what else was down. The owner's Q, 2026-12-24.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLostPressSaysWhatTheKeysDidTest,
	"Cataclysm.EverySkillAnswers.TheLineOfALostPressSaysWhatTheKeysDid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmLostPressSaysWhatTheKeysDidTest::RunTest(const FString&)
{
	using namespace CataclysmEverySkillAnswersTest;
	FKeyedPlayer Keys;
	UEnhancedPlayerInput* const Input = Keys.Controller ? Cast<UEnhancedPlayerInput>(Keys.Controller->PlayerInput) : nullptr;
	if (!TestTrue(*FString::Printf(TEXT("set-up: a key pressed here reaches a skill (%s)"), *Keys.Describe()), Keys.IsUsable())
		|| !TestNotNull(TEXT("set-up: the player input is Enhanced Input's"), Input))
	{
		return false;
	}
	constexpr ECataclysmAbilitySlot Special = ECataclysmAbilitySlot::Special;
	const FKey Key = Keys.KeyOf(Special);
	const auto Where = []() { return FString(TEXT("a floor")); };
	FCataclysmPressWatch Watch(*Keys.Controller);
	const auto Says = [this, &Watch](const TCHAR* What, const TCHAR* Text)
	{
		TestTrue(*FString::Printf(TEXT("%s: '%s' in '%s'"), What, Text, *Watch.LastLine()), Watch.LastLine().Contains(Text));
	};

	// A KEY THAT IS IGNORED UNTIL IT COMES UP, pressed and held: handed on, held down, and it starts nothing.
	const uint64 First = GFrameCounter;
	for (const FEnhancedActionKeyMapping& Mapping : Input->GetEnhancedActionMappingsView())
	{
		if (Mapping.Key == Key)
		{
			Input->AddIgnoredKey(Key, Mapping.Action);
		}
	}
	Watch.WentDown(Key, First, /*bTyped=*/false, Where);
	Keys.Down(Special);
	Keys.Frames(2);
	Watch.Look(First + 2);
	Keys.Frames(10);
	Watch.Look(First + 12);
	TestEqual(TEXT("an ignored key gets its line"), Watch.LinesSaid(), 1);
	Says(TEXT("an ignored key"), TEXT("PRESS NEVER ARRIVED"));
	Says(TEXT("an ignored key"), TEXT("handed to the controller yes; held down yes; ignored until released yes; keys flushed never"));
	Says(TEXT("an ignored key"), TEXT("10 frames later: still not arrived"));
	Keys.Up(Special);
	Keys.Frames(2);

	// ONE THAT NEVER CAME TO THE CONTROLLER, just after a flush and a new input mode.
	Keys.Controller->FlushPressedKeys();
	Keys.Controller->ApplyPlayingInputMode();
	const uint64 Second = GFrameCounter;
	Watch.WentDown(Key, Second, /*bTyped=*/false, Where);
	Keys.Frames(2);
	Watch.Look(Second + 2);
	Watch.Look(Second + 12);
	TestEqual(TEXT("a key that never came gets its line"), Watch.LinesSaid(), 2);
	Says(TEXT("a key that never came"), TEXT("handed to the controller no; held down no; ignored until released no; keys flushed 2 frames ago; input mode set 2 frames ago"));

	// ONE THAT COMES LATE, and one whose key was pressed again, which may be what arrived.
	for (const bool bAgain : {false, true})
	{
		const uint64 Late = GFrameCounter;
		Watch.WentDown(Key, Late, /*bTyped=*/false, Where);
		Watch.Look(Late + 2);
		if (bAgain)
		{
			Watch.WentDown(Key, Late + 5, /*bTyped=*/false, Where);
		}
		Keys.Press(Special, 2);
		Watch.Look(Late + 12);
		Says(bAgain ? TEXT("pressed again") : TEXT("late"), bAgain ? TEXT("PRESS NEVER ARRIVED") : TEXT("PRESS ARRIVED LATE"));
		Says(bAgain ? TEXT("pressed again") : TEXT("late"),
			 bAgain ? TEXT("arrived, and the key was pressed again meanwhile") : TEXT("10 frames later: arrived"));
	}
	TestEqual(TEXT("each of the two has one line, and the second press, which arrived, none"), Watch.LinesSaid(), 4);

	// WHAT ELSE WAS DOWN: the rule, and that a key's event brings it into the line.
	TestEqual(TEXT("nothing else down"), FCataclysmPressWatch::WhatElseIsDown(FModifierKeysState(), {}), FString(TEXT("none")));
	const FModifierKeysState ShiftCtrlAlt(true, false, true, false, true, false, false, false, false);
	TestEqual(TEXT("three keys and two buttons"),
			  FCataclysmPressWatch::WhatElseIsDown(ShiftCtrlAlt, {EKeys::RightMouseButton, EKeys::LeftMouseButton}),
			  FString(TEXT("Shift, Ctrl, Alt, LeftMouseButton, RightMouseButton")));
	if (TestTrue(TEXT("set-up: the interface runs"), FSlateApplication::IsInitialized()))
	{
		const uint64 Seen = GFrameCounter;
		Watch.HandleKeyDownEvent(FSlateApplication::Get(), FKeyEvent(Key, ShiftCtrlAlt, 0, /*bInIsRepeat=*/false, 0, 0));
		Watch.Look(Seen + 2);
		Watch.Look(Seen + 12);
		TestEqual(TEXT("a key's event is watched"), Watch.LinesSaid(), 5);
		Says(TEXT("a key's event"), TEXT("also down Shift, Ctrl, Alt"));
	}

	// NOT ASKED, ONLY SAID, because it is the engine's: whether a flush leaves a key that is held ignored.
	Keys.Down(Special);
	Keys.Frames(2);
	Keys.Controller->FlushPressedKeys();
	AddInfo(FString::Printf(TEXT("after a flush the held key is ignored until released: %s"),
							Input->IsKeyIgnored(Key) ? TEXT("yes") : TEXT("no")));
	Keys.Up(Special);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
