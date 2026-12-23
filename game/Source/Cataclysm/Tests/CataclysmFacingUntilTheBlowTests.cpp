#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE BODY FACES THE AIM FROM THE PRESS UNTIL THE SWING IS OVER, ruled 2026-12-22, and what the blow leaves lies the way it
 * struck.
 *
 * WHAT WAS WRONG. A skill turned the player to its aim at the press, and walking turned the body back within a few frames,
 * before the blow landed. The blow then struck the aim, while the slag it leaves was laid along the body's direction.
 *
 * WALKING IS DONE BY HAND HERE. A test world moves nobody, so `Walks` does the one thing that matters: it turns the body to
 * the way it walks when the movement component would, which is while `bOrientRotationToMovement` is on.
 */
namespace CataclysmFacingUntilTheBlowTest
{
	constexpr float M = 100.0f;
	constexpr float FrameSeconds = 0.05f;

	/** A possessed player who walks along +X, holding a strike with Molten Cleave's slag whose blow waits one second. */
	struct FWalkingStriker
	{
		explicit FWalkingStriker(UWorld* InWorld) : World(InWorld)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerController* Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			Target = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(0.0f, 2.0f * M, 0.0f), FRotator::ZeroRotator);
			if (!State || !Controller || !Player || !Target)
			{
				return;
			}
			Target->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Target->SetHealth(100000.0f);
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmWeaponSlotsComponent* Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Demonic"));
			Slots->EquipWeaponType(TEXT("Whip"));
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);

			// THE WAIT IS A ROW'S, as in `CataclysmDeadPlayerPressTests.cpp`, so it does not depend on an attack clip.
			FCataclysmStatModifier Delay;
			Delay.Bucket = ECataclysmStatBucket::Flat;
			Delay.Source = ECataclysmModifierSource::Enchantment;
			Delay.Value = 1.0f;
			Delay.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Type.AOE.PointBlank"), false));
			TMap<FName, FCataclysmStatInputs> Stats;
			FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(UCataclysmSkillTemplate::BlowDelaySecondsStat));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Delay);
			System->SetStatInputs(MoveTemp(Stats));

			Handle = System->GiveAbilityInSlot(UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Special, 1, Player);
			const FGameplayAbilitySpec* Spec = System->FindAbilitySpecFromHandle(Handle);
			Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Strike)
			{
				Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT(
					"Radius=4; Angle=120; GroundRadius=1.5; GroundAcrossArc=1; GroundDuration=6; GroundPercent=16.7"));
				Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(
					TEXT("Element.Demonic, Type.Melee, Type.AOE.PointBlank"));
			}
		}

		/** Aims at the target, 2 m along +Y, and uses the strike. Whether its blow waits. */
		bool Presses() const
		{
			Strike->ClickedTarget = Target;
			return System->TryActivateAbility(Handle, false) && Strike->IsWaitingForTheSwingToConnect();
		}

		/** What walking along +X does to the body between two frames. */
		void Walks() const
		{
			if (Player->GetCharacterMovement()->bOrientRotationToMovement)
			{
				Player->SetActorRotation(FRotator::ZeroRotator);
			}
		}

		/** Which way the body faces, in degrees from +X toward +Y. */
		float Yaw() const { return static_cast<float>(Player->GetActorRotation().Yaw); }

		UWorld* World = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		ACataclysmEnemyCharacter* Target = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmStrikeSkill* Strike = nullptr;
		FGameplayAbilitySpecHandle Handle;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFacingAWalkingPlayersSlagTest,
	"Cataclysm.FacingUntilTheBlow.AWalkingPlayersBodyAndSlagPointWhereTheBlowStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The press aims along +Y and the player walks along +X. The aim jumps to -Y just before the blow. */
bool FCataclysmFacingAWalkingPlayersSlagTest::RunTest(const FString&)
{
	using namespace CataclysmFacingUntilTheBlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWalkingStriker Walker(World);
	if (!TestNotNull(TEXT("set-up: a player holding a strike"), Walker.Strike)
		|| !TestTrue(TEXT("set-up: its blow waits for its swing"), Walker.Presses()))
	{
		return false;
	}

	float FarthestOff = 0.0f;
	for (int32 Step = 0; Step < 10; ++Step)
	{
		Walker.Walks();
		FarthestOff = FMath::Max(FarthestOff, FMath::Abs(FMath::FindDeltaAngleDegrees(Walker.Yaw(), 90.0f)));
		Walker.Player->Tick(FrameSeconds);
		CataclysmTestWorld::RunClock(World, FrameSeconds, FrameSeconds);
	}
	TestTrue(TEXT("set-up: half a second later the blow still waits"), Walker.Strike->IsWaitingForTheSwingToConnect());
	TestTrue(FString::Printf(TEXT("THE BODY FACED THE AIM ALL THE TIME, though the player walked (%.1f degrees off at most)"),
							 FarthestOff),
			 FarthestOff < 1.0f);

	Walker.Target->SetActorLocation(FVector(0.0f, -2.0f * M, 0.0f));
	Walker.Player->Tick(FrameSeconds);
	TestEqual(TEXT("AND IT FOLLOWS AN AIM THAT MOVES"), Walker.Yaw(), -90.0f, 1.0f);

	// THE AIM MOVES BACK AND NO FRAME OF THE BODY RUNS BEFORE THE BLOW, so only the turn at the blow itself can face it.
	Walker.Target->SetActorLocation(FVector(0.0f, 2.0f * M, 0.0f));
	for (int32 Step = 0; Step < 100 && Walker.Strike->IsWaitingForTheSwingToConnect(); ++Step)
	{
		CataclysmTestWorld::RunClock(World, FrameSeconds, FrameSeconds);
	}
	const ACataclysmGroundZone* Slag = nullptr;
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		Slag = *It;
	}
	if (!TestNotNull(TEXT("set-up: the blow landed and left its slag"), Slag))
	{
		return false;
	}
	TestTrue(TEXT("THE SLAG LIES ACROSS THE AIM: in front, 2 m along +Y"), Slag->Covers(FVector(0.0f, 2.0f * M, 0.0f)));
	TestTrue(TEXT("and 3 m to its side"), Slag->Covers(FVector(3.0f * M, 2.0f * M, 0.0f)));
	TestFalse(TEXT("AND NOT WHERE THE WALK OR THE AIM BEFORE WOULD HAVE LAID IT: 2 m along +X and 3 m along -Y"), Slag->Covers(FVector(2.0f * M, -3.0f * M, 0.0f)));

	// AFTER THE BLOW, with a hold of half a second set by hand so that its end does not depend on the swing's length.
	Walker.Player->FaceTheAimDuring(Walker.Strike, 0.5f);
	Walker.Player->KeepTheFacingOfTheBlow(Walker.Strike);
	float TurnedBetween = 0.0f;
	for (int32 Step = 0; Step < 9; ++Step)
	{
		CataclysmTestWorld::RunClock(World, FrameSeconds, FrameSeconds);
		Walker.Player->Tick(FrameSeconds);
		Walker.Walks();
		TurnedBetween = FMath::Max(TurnedBetween, FMath::Abs(FMath::FindDeltaAngleDegrees(Walker.Yaw(), 90.0f)));
	}
	TestTrue(FString::Printf(TEXT("AFTER THE BLOW THE BODY KEEPS THE WAY IT STRUCK UNTIL THE SWING IS OVER (%.1f degrees off at most)"),
							 TurnedBetween),
			 TurnedBetween < 1.0f);

	CataclysmTestWorld::RunClock(World, 0.1f, FrameSeconds);
	Walker.Player->Tick(FrameSeconds);
	Walker.Walks();
	TestEqual(TEXT("AND THEN IT TURNS WITH THE WALK AGAIN"), Walker.Yaw(), 0.0f, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFacingAHeldAttackTest,
	"Cataclysm.FacingUntilTheBlow.AHeldAttacksBodyDoesNotTurnBetweenTwoBlows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The key is held: every frame asks for the next use, and the game accepts it when the swing before it is over. */
bool FCataclysmFacingAHeldAttackTest::RunTest(const FString&)
{
	using namespace CataclysmFacingUntilTheBlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWalkingStriker Walker(World);
	if (!TestNotNull(TEXT("set-up: a player holding a strike"), Walker.Strike))
	{
		return false;
	}
	// NO COOLDOWN, as a basic attack and a Heavy have none. While a held skill waits for one, walking turns the body.
	Walker.Strike->CooldownOverride = 0.0f;
	if (!TestTrue(TEXT("set-up: its blow waits for its swing"), Walker.Presses()))
	{
		return false;
	}

	constexpr float ShortFrame = 1.0f / 60.0f;
	int32 Blows = 0;
	float FarthestOff = 0.0f;
	for (int32 Step = 0; Step < 300 && Blows < 2; ++Step)
	{
		const bool bWaited = Walker.Strike->IsWaitingForTheSwingToConnect();
		CataclysmTestWorld::RunClock(World, ShortFrame, ShortFrame);
		Blows += bWaited && !Walker.Strike->IsWaitingForTheSwingToConnect() ? 1 : 0;
		if (!Walker.Strike->IsWaitingForTheSwingToConnect())
		{
			Walker.Presses();
		}
		Walker.Player->Tick(ShortFrame);
		Walker.Walks();
		FarthestOff = FMath::Max(FarthestOff, FMath::Abs(FMath::FindDeltaAngleDegrees(Walker.Yaw(), 90.0f)));
	}
	TestEqual(TEXT("set-up: two blows landed"), Blows, 2);
	TestTrue(FString::Printf(TEXT("THE BODY DOES NOT TURN BETWEEN THEM, though the player walks sideways (%.1f degrees off at most)"),
							 FarthestOff),
			 FarthestOff < 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFacingACancelledUseTest,
	"Cataclysm.FacingUntilTheBlow.ACancelledUseGivesTheTurningBackToTheWalk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A use cut short lands no blow, so nothing but the next frame can end the hold. */
bool FCataclysmFacingACancelledUseTest::RunTest(const FString&)
{
	using namespace CataclysmFacingUntilTheBlowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FWalkingStriker Walker(World);
	if (!TestNotNull(TEXT("set-up: a player holding a strike"), Walker.Strike)
		|| !TestTrue(TEXT("set-up: its blow waits for its swing"), Walker.Presses()))
	{
		return false;
	}
	TestFalse(TEXT("set-up: walking does not turn the body while the blow waits"),
			  Walker.Player->GetCharacterMovement()->bOrientRotationToMovement);

	Walker.System->CancelAbilityHandle(Walker.Handle);
	Walker.Player->Tick(FrameSeconds);
	TestTrue(TEXT("WALKING TURNS THE BODY AGAIN AFTER A CANCELLED USE"),
			 Walker.Player->GetCharacterMovement()->bOrientRotationToMovement);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
