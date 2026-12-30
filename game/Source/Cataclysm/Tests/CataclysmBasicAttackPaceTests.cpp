// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputMappingContext.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * THE STATED ATTACK SPEED IS WHAT THE PLAYER GETS. Ruled by the coordinating session on 2026-12-21: "For the basic attack
 * only, the use ends as the shot leaves the hand; skills keep the rule of 2026-10-12." Until then a ranged basic attack
 * ran until its shot had finished its flight, and no swing starts while the last one runs, so a held attack waited for
 * every shot to land and fired more slowly than the weapon states.
 *
 * THE RIG is the basic attack reach tests': a possessed player character with the game's own `ACataclysmPlayerController`,
 * holding one Demonic weapon, attacking open ground under keyboard movement. NOTHING TICKS IN A TEST WORLD, so each test
 * moves the clock, flies the shots and asks the controller by hand, once a frame, in that order.
 */
namespace CataclysmBasicAttackPaceTest
{
	/** One frame at 60 a second. */
	constexpr float PaceFrame = 1.0f / 60.0f;

	/** A world for one measurement, destroyed when it ends. */
	struct FPaceWorld
	{
		FPaceWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FPaceWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** A possessed player character with the game's own controller, holding one Demonic weapon, at this attack speed. */
	struct FPaceRig
	{
		/**
		 * `bOwnsTheState` HAS THE CONTROLLER OWN THE PLAYER STATE, AND `bIsTheLocalOne` HAS IT COUNT AS THE LOCAL ONE, both as
		 * the game's does. A test world's controller is not local by itself. The last test of this file measures what a held
		 * attack does with such a player and with the game's. Every other rig here leaves the player state unowned, and then
		 * the ability system finds no controller.
		 */
		FPaceRig(UWorld* World, const TCHAR* InWeaponType, float AttacksASecond, bool bOwnsTheState = false,
				 bool bIsTheLocalOne = false)
			: WeaponType(InWeaponType)
		{
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters MaybeOwned;
			MaybeOwned.Owner = bOwnsTheState ? Controller : nullptr;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(MaybeOwned);
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmWeaponSlotsComponent* Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Demonic"));
			Slots->EquipWeaponType(InWeaponType);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), AttacksASecond);
			Set(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			Set(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			Set(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);

			if (const FCataclysmWeaponSkill* Held = Slots->GetAvailableSkills().FindByPredicate(
					[](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == ECataclysmAbilitySlot::BasicAttack; }))
			{
				Row = *Held;
				bHoldsItsRow = true;
			}
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
				if (Skill && Skill->Slot == ECataclysmAbilitySlot::BasicAttack)
				{
					Basic = Skill;
					BasicHandle = Spec.Handle;
				}
			}

			Controller->UseControlSchemeForTest(LoadObject<UInputMappingContext>(
				nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement")));
			Controller->PointCursorForTest(nullptr, FVector(500.0f, 0.0f, 0.0f));
			if (bIsTheLocalOne)
			{
				Controller->SetAsLocalPlayerController();
			}
		}

		/** Whether everything was made and the interval is the stated speed's. Reports why not. */
		bool IsUsable(FAutomationTestBase& Test, float AttacksASecond) const
		{
			if (!Player || !Controller || !System || !Basic || !bHoldsItsRow)
			{
				Test.AddError(FString::Printf(TEXT("set-up: a possessed player with the game's controller, holding a %s with "
					"a basic attack row and its granted instance. If the row is missing, DT_ItemBases may be older than "
					"game/Data: run tools/generate_datatable_assets.py"), *WeaponType));
				return false;
			}
			return Test.TestFalse(TEXT("set-up: under keyboard movement the left button does not move the character"),
								  Controller->LeftButtonAlsoMovesForTest())
				&& Test.TestEqual(*FString::Printf(TEXT("set-up: %s: at %.2f attacks a second a swing starts every"),
												   *WeaponType, AttacksASecond),
								  Interval(), 1.0f / AttacksASecond, 0.001f);
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		float Interval() const { return UCataclysmBasicAttack::SecondsBetweenSwingsFor(System); }
		float LastSwing() const { return Controller->LastSwingSecondsForTest(); }

		/** The basic attack as the projectile skill it is for a ranged weapon; null for a melee one. */
		UCataclysmProjectileSkill* Shoots() const { return Cast<UCataclysmProjectileSkill>(Basic); }

		/** "Your spells leave a persistent AOE zone at the impact point", for four seconds, on every skill of this player. */
		void ItsShotsLeaveAZone() const
		{
			FCataclysmStatModifier Line;
			Line.Bucket = ECataclysmStatBucket::Flat;
			Line.Source = ECataclysmModifierSource::Enchantment;
			Line.Value = 4.0f;
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(UCataclysmDamageCalculation::ZoneAtImpactSecondsStat)).Modifiers = {Line};
			System->SetStatInputs(MoveTemp(Lines));
		}

		FString WeaponType;
		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmSkillTemplate* Basic = nullptr;
		FGameplayAbilitySpecHandle BasicHandle;
		FCataclysmWeaponSkill Row;
		bool bHoldsItsRow = false;
	};

	/** Fly every shot in the air for `Seconds`. How many were in the air and fly on. `Seen` collects every shot met. */
	int32 PaceFly(UWorld* World, float Seconds, TSet<const ACataclysmProjectile*>& Seen)
	{
		TArray<ACataclysmProjectile*> Flying;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (IsValid(*It) && !It->bFinished)
			{
				Flying.Add(*It);
			}
		}
		int32 StillFly = 0;
		for (ACataclysmProjectile* Shot : Flying)
		{
			Seen.Add(Shot);
			StillFly += Shot->Step(Seconds) ? 1 : 0;
		}
		return StillFly;
	}

	/** Fly one shot until it finishes. Whether it did. */
	bool PaceLand(ACataclysmProjectile* Shot)
	{
		for (int32 Steps = 0; Shot && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(PaceFrame);
		}
		return Shot && Shot->bFinished;
	}

	/** Move the clock on frame by frame, asking the controller each frame, until `IsSo` or three seconds have gone. */
	bool PaceWaitUntil(UWorld* World, const FPaceRig& Rig, TFunctionRef<bool()> IsSo)
	{
		for (int32 Frames = 0; Frames < 180 && !IsSo(); ++Frames)
		{
			CataclysmTestWorld::RunClock(World, PaceFrame, PaceFrame);
			Rig.Controller->UpdatePendingAttackForTest();
		}
		return IsSo();
	}

	/** What a held attack did. */
	struct FPaceMeasured
	{
		int32 Swings = 0;
		int32 SwingsBegunWhileAShotFlew = 0;
		int32 Shots = 0;
		float SecondsFromFirstToLastSwing = 0.0f;

		float MeanInterval() const { return Swings > 1 ? SecondsFromFirstToLastSwing / (Swings - 1) : -1.0f; }
	};

	/** Hold the attack on open ground for `Seconds`, a frame of `Frame` seconds at a time, with every shot really flying. */
	FPaceMeasured PaceHoldFor(UWorld* World, const FPaceRig& Rig, float Seconds, float Frame)
	{
		FPaceMeasured Out;
		TSet<const ACataclysmProjectile*> Seen;
		float Known = Rig.LastSwing();
		double FirstSwingAt = 0.0;
		const auto NoteASwing = [&Out, &Known, &FirstSwingAt, &Rig, World](int32 InTheAir)
		{
			if (Rig.LastSwing() <= Known)
			{
				return;
			}
			Known = Rig.LastSwing();
			FirstSwingAt = Out.Swings == 0 ? World->GetTimeSeconds() : FirstSwingAt;
			++Out.Swings;
			Out.SwingsBegunWhileAShotFlew += InTheAir > 0 ? 1 : 0;
			Out.SecondsFromFirstToLastSwing = static_cast<float>(World->GetTimeSeconds() - FirstSwingAt);
		};

		Rig.Controller->PressOnTheWorldForTest();
		NoteASwing(0);
		const int32 Frames = FMath::RoundToInt(Seconds / Frame);
		for (int32 Each = 0; Each < Frames; ++Each)
		{
			CataclysmTestWorld::RunClock(World, Frame, Frame);
			const int32 InTheAir = PaceFly(World, Frame, Seen);
			Rig.Controller->UpdatePendingAttackForTest();
			NoteASwing(InTheAir);
		}
		Rig.Controller->ReleaseTheButtonForTest();
		Out.Shots = Seen.Num();
		return Out;
	}

	/** The one-use grant of a basic attack that is running, started in the player's name, or null when none runs. */
	UCataclysmProjectileSkill* PaceRunningGrant(const UCataclysmAbilitySystemComponent* System)
	{
		for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
		{
			UCataclysmProjectileSkill* Skill = Cast<UCataclysmProjectileSkill>(Spec.GetPrimaryInstance());
			if (Skill && Spec.IsActive() && Skill->bFreeRepeat)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/** Every zone on the ground. */
	TArray<ACataclysmGroundZone*> PaceZones(UWorld* World)
	{
		TArray<ACataclysmGroundZone*> Found;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}
}

#define CATACLYSM_PACE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * HELD FOR SIX SECONDS AT OPEN GROUND, EACH RANGED WEAPON FIRES AT ITS STATED SPEED, though each shot flies its whole range
 * and is still in the air as the next swing begins. At twice the weapon's own speed, as a player with 100% increased
 * attack speed attacks, and the Two-Handed Crossbow at its own as well, whose bolt flies 14 m at 18 m a second. NO SWING
 * COMES SOONER than the interval, and none later than the frame it falls in. THE CONTROL is the Whip, whose swing never
 * waited for anything: measured the same way it answers the same. Prints "PACE HELD".
 */
CATACLYSM_PACE_TEST(FCataclysmPaceHeldRangedTest,
	"Cataclysm.BasicAttackPace.AHeldRangedBasicAttackFiresAtTheStatedSpeedWhileItsShotsStillFly")
{
	using namespace CataclysmBasicAttackPaceTest;

	struct FCase
	{
		const TCHAR* WeaponType;
		float AttacksASecond;
		bool bRanged;
	};
	const FCase Cases[] = {
		{TEXT("Whip"), 2.8f, false},	   {TEXT("Wand"), 2.7f, true},		  {TEXT("Crossbow"), 2.7f, true},
		{TEXT("Staff"), 2.6f, true}, {TEXT("2H Crossbow"), 2.6f, true}, {TEXT("2H Crossbow"), 1.3f, true},
	};
	constexpr float HeldSeconds = 6.0f;

	for (const FCase& Case : Cases)
	{
		FPaceWorld Scope;
		if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
		{
			return false;
		}
		const FPaceRig Rig(Scope.World, Case.WeaponType, Case.AttacksASecond);
		if (!Rig.IsUsable(*this, Case.AttacksASecond))
		{
			return false;
		}
		const FString Who = FString::Printf(TEXT("%s at %.1f a second"), Case.WeaponType, Case.AttacksASecond);
		const float Interval = Rig.Interval();
		const FPaceMeasured Got = PaceHoldFor(Scope.World, Rig, HeldSeconds, PaceFrame);
		AddInfo(FString::Printf(TEXT("PACE HELD: %s: %d swings and %d shots in %.1f s, one every %.4f s against %.4f stated; "
									 "%d swings began while a shot flew"),
								*Who, Got.Swings, Got.Shots, HeldSeconds, Got.MeanInterval(), Interval,
								Got.SwingsBegunWhileAShotFlew));

		TestTrue(*FString::Printf(TEXT("%s: held, it swings again in the frame the interval ends in: one every %.4f s, "
									   "stated %.4f"), *Who, Got.MeanInterval(), Interval),
				 Got.Swings > 2 && Got.MeanInterval() <= Interval + PaceFrame + 0.001f);
		TestTrue(*FString::Printf(TEXT("%s: and never sooner than stated: one every %.4f s, stated %.4f"), *Who,
								  Got.MeanInterval(), Interval),
				 Got.MeanInterval() >= Interval - 0.001f);
		if (Case.bRanged)
		{
			TestTrue(*FString::Printf(TEXT("%s: swings began while a shot was still in the air, so nothing waited for one: "
										   "%d of %d"), *Who, Got.SwingsBegunWhileAShotFlew, Got.Swings),
					 Got.SwingsBegunWhileAShotFlew > 0);
			// THE LAST SWING MAY STILL BE WINDING UP as the button is let go.
			TestTrue(*FString::Printf(TEXT("%s: and every swing fired its shot: %d shots for %d swings"), *Who, Got.Shots,
									  Got.Swings),
					 Got.Shots >= Got.Swings - 1);
		}
		else
		{
			TestEqual(*FString::Printf(TEXT("control: %s fires nothing"), *Who), Got.Shots, 0);
		}
	}
	return true;
}

/**
 * AND A HELD ATTACK'S INTERVAL IS NOT ROUNDED UP TO WHOLE FRAMES. Held for eight seconds at 20 frames a second and at 60,
 * each weapon's swings together take as long as the stated speed says, to within one frame for all of them and not one for
 * each. At 20 frames a second an interval of 0.370 s used to last 0.4 s. AND NO SWING IS OWED: after a second with the
 * button up, the next press swings once, and the swing after that waits a whole interval. Prints "PACE FRAMES".
 */
CATACLYSM_PACE_TEST(FCataclysmPaceFramesTest,
	"Cataclysm.BasicAttackPace.AHeldAttacksIntervalIsNotRoundedUpToWholeFrames")
{
	using namespace CataclysmBasicAttackPaceTest;

	struct FCase
	{
		const TCHAR* WeaponType;
		float AttacksASecond;
		float Frame;
	};
	const FCase Cases[] = {
		{TEXT("Whip"), 2.8f, 0.05f},
		{TEXT("Wand"), 2.7f, 0.05f},
		{TEXT("2H Crossbow"), 1.3f, 0.05f},
		{TEXT("Wand"), 2.7f, PaceFrame},
		// INTERVALS OF A WHOLE NUMBER OF FRAMES, 24 and 10: such a swing ends on a frame, and the clock's rounding made some
		// of them one frame late, each of which the next interval was counted from until 2026-12-30.
		{TEXT("Whip"), 2.5f, PaceFrame},
		{TEXT("Wand"), 2.0f, 0.05f},
	};
	constexpr float HeldSeconds = 8.0f;

	for (const FCase& Case : Cases)
	{
		FPaceWorld Scope;
		if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
		{
			return false;
		}
		UWorld* World = Scope.World;
		// THE LENGTH OF A FRAME, which the engine writes as it ticks a world and nothing writes here.
		World->DeltaTimeSeconds = Case.Frame;
		const FPaceRig Rig(World, Case.WeaponType, Case.AttacksASecond);
		if (!Rig.IsUsable(*this, Case.AttacksASecond))
		{
			return false;
		}
		const FString Who = FString::Printf(TEXT("%s at %.1f a second, %.0f frames a second"), Case.WeaponType,
											Case.AttacksASecond, 1.0f / Case.Frame);
		const float Interval = Rig.Interval();
		const FPaceMeasured Got = PaceHoldFor(World, Rig, HeldSeconds, Case.Frame);
		const float Stated = Interval * (Got.Swings - 1);
		AddInfo(FString::Printf(TEXT("PACE FRAMES: %s: %d swings, the last %.4f s after the first, against %.4f s stated"),
								*Who, Got.Swings, Got.SecondsFromFirstToLastSwing, Stated));
		TestTrue(*FString::Printf(TEXT("%s: %d swings took %.4f s, no more than one frame over the %.4f s stated"), *Who,
								  Got.Swings, Got.SecondsFromFirstToLastSwing, Stated),
				 Got.Swings > 5 && Got.SecondsFromFirstToLastSwing <= Stated + Case.Frame + 0.002f);
		TestTrue(*FString::Printf(TEXT("%s: and no less"), *Who), Got.SecondsFromFirstToLastSwing >= Stated - 0.002f);

		// A SECOND WITH THE BUTTON UP, THEN HELD AGAIN for a little less than one interval: one swing and not two.
		CataclysmTestWorld::RunClock(World, 1.0f, Case.Frame);
		const FPaceMeasured Again = PaceHoldFor(World, Rig, Interval - 2.0f * Case.Frame, Case.Frame);
		TestEqual(*FString::Printf(TEXT("%s: after a second with the button up it swings once within one interval"), *Who),
				  Again.Swings, 1);
	}
	return true;
}

/**
 * A SHOT OF THE LAST USE THAT FINISHES WHILE THE NEXT SWING WINDS UP LEAVES THAT SWING ALONE: it is still in use, it still
 * waits for its blow, and it fires. AND WHILE IT WINDS UP A HIT CAN CUT IT SHORT, as any wind-up, though the earlier shot
 * is still in the air: "a projectile in flight" is what a hit cannot take, and this swing's has not left.
 */
CATACLYSM_PACE_TEST(FCataclysmPaceEarlierShotTest,
	"Cataclysm.BasicAttackPace.AnEarlierShotThatLandsInTheNextWindUpLeavesThatSwingAlone")
{
	using namespace CataclysmBasicAttackPaceTest;

	FPaceWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FPaceRig Rig(World, TEXT("2H Crossbow"), 1.3f);
	if (!Rig.IsUsable(*this, 1.3f) || !TestNotNull(TEXT("set-up: it shoots"), Rig.Shoots()))
	{
		return false;
	}
	UCataclysmProjectileSkill* Skill = Rig.Shoots();

	Rig.Controller->PressOnTheWorldForTest();
	const float FirstSwing = Rig.LastSwing();
	if (!TestTrue(TEXT("set-up: the first swing fires one shot"), PaceWaitUntil(World, Rig,
					  [Skill]() { return Skill->FiredThisUse.Num() == 1; })))
	{
		return false;
	}
	ACataclysmProjectile* First = Skill->FiredThisUse[0];
	TestFalse(TEXT("the use is over as its shot leaves the hand"), Skill->IsActive());

	// THE SHOT IS HELD WHERE IT IS: nothing here flies it until the next swing winds up.
	if (!TestTrue(TEXT("the next swing begins while the first shot is in the air"), PaceWaitUntil(World, Rig,
					  [&Rig, FirstSwing]() { return Rig.LastSwing() > FirstSwing; }))
		|| !TestFalse(TEXT("set-up: the first shot is still in the air"), First->bFinished)
		|| !TestTrue(TEXT("set-up: and the second swing winds up"),
					 Skill->IsActive() && Skill->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	TestTrue(TEXT("a hit now can cut the second swing short, whatever is still in the air"), Skill->CanBeInterruptedByAHit());

	if (!TestTrue(TEXT("set-up: the first shot flies to its end"), PaceLand(First)))
	{
		return false;
	}
	TestTrue(TEXT("the second swing is still in use after the first shot's end"), Skill->IsActive());
	TestTrue(TEXT("and still winds up"), Skill->IsWaitingForTheSwingToConnect());

	Rig.Controller->ReleaseTheButtonForTest();
	TestTrue(TEXT("and fires its own shot"), PaceWaitUntil(World, Rig,
				 [Skill, First]() { return Skill->FiredThisUse.Num() == 1 && Skill->FiredThisUse[0] != First; }));
	return true;
}

/**
 * WHAT A SHOT LEAVES WHERE IT ENDS IS PRICED AS THE USE THAT FIRED IT, though the next use has begun by then. The player
 * wears "Your spells leave a persistent AOE zone at the impact point", and a charge doubles the damage of its next skill.
 * A use that spent the charge leaves a zone of the doubled damage whether or not another use begins before its shot lands,
 * and a charge spent by the later use does nothing for the earlier shot's zone. THE CONTROLS are the two shots with
 * nothing between: the charged zone deals more than the plain one. Prints "PACE ZONE".
 */
CATACLYSM_PACE_TEST(FCataclysmPacePricedAsItsUseTest,
	"Cataclysm.BasicAttackPace.WhatAShotLeavesIsPricedAsTheUseThatFiredItWhenTheNextHasBegun")
{
	using namespace CataclysmBasicAttackPaceTest;

	/** The damage of one sweep of the zone the FIRST shot leaves, or -1 when something was not made. */
	const auto FirstZone = [this](const TCHAR* Who, bool bFirstUseSpendsACharge, bool bAnotherUseBegins,
								  bool bThatOneSpendsACharge) -> float
	{
		FPaceWorld Scope;
		if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
		{
			return -1.0f;
		}
		UWorld* World = Scope.World;
		const FPaceRig Rig(World, TEXT("2H Crossbow"), 1.3f);
		if (!Rig.IsUsable(*this, 1.3f) || !TestNotNull(TEXT("set-up: it shoots"), Rig.Shoots()))
		{
			return -1.0f;
		}
		UCataclysmProjectileSkill* Skill = Rig.Shoots();
		Rig.ItsShotsLeaveAZone();
		const FName Charge(TEXT("PaceTest"));
		const auto GrantACharge = [&Rig, Charge]()
		{
			Rig.System->GrantNextUseCharge(Charge, /*bAttack=*/false, /*Percent=*/100.0f, /*Cap=*/1);
		};

		if (bFirstUseSpendsACharge)
		{
			GrantACharge();
		}
		Rig.Controller->PressOnTheWorldForTest();
		const float FirstSwing = Rig.LastSwing();
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s: the first shot leaves"), Who), PaceWaitUntil(World, Rig,
						  [Skill]() { return Skill->FiredThisUse.Num() == 1; }))
			|| !TestEqual(*FString::Printf(TEXT("set-up: %s: no charge is left over"), Who),
						  Rig.System->NextUseChargesHeld(Charge), 0))
		{
			return -1.0f;
		}
		ACataclysmProjectile* First = Skill->FiredThisUse[0];
		if (bThatOneSpendsACharge)
		{
			GrantACharge();
		}
		if (bAnotherUseBegins
			&& (!TestTrue(*FString::Printf(TEXT("set-up: %s: another use begins before it lands"), Who),
						  PaceWaitUntil(World, Rig, [&Rig, FirstSwing]() { return Rig.LastSwing() > FirstSwing; }))
				|| !TestEqual(*FString::Printf(TEXT("set-up: %s: and it spent what charge there was"), Who),
							  Rig.System->NextUseChargesHeld(Charge), 0)))
		{
			return -1.0f;
		}
		Rig.Controller->ReleaseTheButtonForTest();

		if (!TestTrue(*FString::Printf(TEXT("set-up: %s: the first shot flies to its end"), Who), PaceLand(First)))
		{
			return -1.0f;
		}
		const TArray<ACataclysmGroundZone*> Zones = PaceZones(World);
		if (!TestEqual(*FString::Printf(TEXT("%s: the first shot left one zone"), Who), Zones.Num(), 1))
		{
			return -1.0f;
		}
		return Zones[0]->DamagePerTick;
	};

	const float Plain = FirstZone(TEXT("a plain use alone"), false, false, false);
	const float Charged = FirstZone(TEXT("a charged use alone"), true, false, false);
	const float ChargedThenAnother = FirstZone(TEXT("a charged use, then a plain one"), true, true, false);
	const float PlainThenCharged = FirstZone(TEXT("a plain use, then a charged one"), false, true, true);
	AddInfo(FString::Printf(TEXT("PACE ZONE: plain %.3f, charged %.3f, charged with a plain use begun since %.3f, plain with a "
								 "charged use begun since %.3f"),
							Plain, Charged, ChargedThenAnother, PlainThenCharged));

	if (!TestTrue(TEXT("control: a plain use's zone deals something"), Plain > 0.0f)
		|| !TestTrue(TEXT("control: and a charged use's deals more"), Charged > Plain * 1.5f))
	{
		return false;
	}
	TestEqual(TEXT("a charged use's shot leaves the charged zone after another use has begun"), ChargedThenAnother, Charged,
			  0.01f);
	TestEqual(TEXT("and a plain use's shot gains nothing from the charge the next use spent"), PlainThenCharged, Plain, 0.01f);
	return true;
}

/**
 * A BASIC ATTACK STARTED IN THE PLAYER'S NAME KEEPS THE OLD END: an afterimage's, a gadget's, a trap's. It is an ability of
 * its own, granted for one use and removed as that use ends, and what its shot leaves is the ability's to leave. So it runs
 * until the shot has finished, and the zone the player's row gives stands where that was. No swing waits for it.
 */
CATACLYSM_PACE_TEST(FCataclysmPaceOneUseGrantTest,
	"Cataclysm.BasicAttackPace.ABasicAttackStartedInThePlayersNameLastsUntilItsShotHasLanded")
{
	using namespace CataclysmBasicAttackPaceTest;

	FPaceWorld Scope;
	if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FPaceRig Rig(World, TEXT("Wand"), 1.35f);
	if (!Rig.IsUsable(*this, 1.35f))
	{
		return false;
	}
	Rig.ItsShotsLeaveAZone();
	if (!TestTrue(TEXT("set-up: the wand's basic attack is started in the player's name"),
				  UCataclysmTriggeredSkill::Trigger(Rig.Player, Rig.Row, FVector(1000.0f, 0.0f, 0.0f))))
	{
		return false;
	}
	UCataclysmProjectileSkill* Grant = PaceRunningGrant(Rig.System);
	if (!TestNotNull(TEXT("set-up: it runs"), Grant)
		|| !TestTrue(TEXT("set-up: its shot leaves"), PaceWaitUntil(World, Rig,
						 [Grant]() { return Grant->FiredThisUse.Num() == 1; })))
	{
		return false;
	}
	ACataclysmProjectile* Shot = Grant->FiredThisUse[0];
	TestTrue(TEXT("it still runs while its shot flies"), PaceRunningGrant(Rig.System) == Grant);
	TestTrue(TEXT("and the player's own basic attack can start all the same"), UCataclysmBasicAttack::Swing(Rig.System));

	if (!TestTrue(TEXT("set-up: its shot flies to its end"), PaceLand(Shot)))
	{
		return false;
	}
	TestNull(TEXT("its shot landed, it is over"), PaceRunningGrant(Rig.System));
	TestEqual(TEXT("and it left the zone of the player's row"), PaceZones(World).Num(), 1);
	return true;
}

/**
 * WITH THE CONTROLLER THE GAME GIVES A PLAYER, THE HELD ATTACK SWINGS AGAIN AND AGAIN. In a test world a player whose
 * controller owns the player state swung once and never again, its basic attack counting as in use for ever: measured in
 * the joint window of 2026-12-21 (`FReachRig` in CataclysmBasicReachTests.cpp works round it). THE CAUSE, read in the engine
 * on 2026-12-24: where the controller is not the local one, `InternalTryActivateAbility` tells "the client" of the use, and in
 * a world of one process `ClientActivateAbilitySucceed` runs at once and starts the same instance a second time. Two uses are
 * counted and one ends. "PACE LOCAL" prints the count of the first swing. A test
 * world's controller is not the local one (`Cataclysm.HudScale.ATestsPlayerControllerAppliesNoSavedSize` prints it) and the
 * game's is, so here it is made so, and the attack is held for three seconds. THE SAME PLAYER WITH THE FLAG LEFT ALONE IS
 * MEASURED AND NOT JUDGED: what it does is the test world's and no player's. Since 2026-12-24 a press ends a use that is only
 * counted (`EndAUseNothingWillEnd`), so that player swings on too, and each such press is written as an error; with the
 * controller of the game there is none. Prints "PACE LOCAL".
 */
CATACLYSM_PACE_TEST(FCataclysmPaceLocalControllerTest,
	"Cataclysm.BasicAttackPace.WithTheControllerTheGameGivesAPlayerTheHeldAttackSwingsAgain")
{
	using namespace CataclysmBasicAttackPaceTest;

	AddExpectedError(TEXT("PRESS UNANSWERED: Basic Attack in Slot.Basic is counted as running"),
					 EAutomationExpectedErrorFlags::Contains, 0);
	int32 PressesUnanswered = 0;
	const auto Held = [this, &PressesUnanswered](bool bIsTheLocalOne) -> FPaceMeasured
	{
		FPaceWorld Scope;
		if (!TestNotNull(TEXT("set-up: a world"), Scope.World))
		{
			return FPaceMeasured();
		}
		const FPaceRig Rig(Scope.World, TEXT("Wand"), 2.7f, /*bOwnsTheState=*/true, bIsTheLocalOne);
		if (!Rig.IsUsable(*this, 2.7f))
		{
			return FPaceMeasured();
		}
		// THE FIRST SWING ALONE, for the count it leaves while it runs.
		PaceHoldFor(Scope.World, Rig, PaceFrame, PaceFrame);
		const FGameplayAbilitySpec* First = Rig.System->FindAbilitySpecFromHandle(Rig.BasicHandle);
		AddInfo(FString::Printf(TEXT("PACE LOCAL: controller local %s: in its first swing its spec counts %d uses running"),
								Rig.Controller->IsLocalController() ? TEXT("yes") : TEXT("no"), First ? First->ActiveCount : -1));
		const FPaceMeasured Got = PaceHoldFor(Scope.World, Rig, 3.0f, PaceFrame);
		// EVERY SWING BEGUN IS LET FINISH, so what is read is what a finished swing leaves.
		PaceWaitUntil(Scope.World, Rig, [&Rig]() { return !Rig.Basic->IsWaitingForTheSwingToConnect(); });
		const FGameplayAbilitySpec* Spec = Rig.System->FindAbilitySpecFromHandle(Rig.BasicHandle);
		AddInfo(FString::Printf(TEXT("PACE LOCAL: controller local %s: %d swings and %d shots in 3 s; afterwards the ability "
									 "says it is active: %s, its spec counts %d uses running"),
								Rig.Controller->IsLocalController() ? TEXT("yes") : TEXT("no"), Got.Swings, Got.Shots,
								Rig.Basic->IsActive() ? TEXT("yes") : TEXT("no"), Spec ? Spec->ActiveCount : -1));
		PressesUnanswered = Rig.System->PressesUnansweredCount();
		// REMOVED BEFORE THE WORLD GOES: a spec that still counts a use fails an ensure of the engine's as the world is
		// destroyed. `ObserveEachSwingThenRemoveTheStrikes` in CataclysmWhipAimTests.cpp says why a removal and no cancel.
		Rig.System->ClearAbility(Rig.BasicHandle);
		return Got;
	};

	const FPaceMeasured AsInATestWorld = Held(/*bIsTheLocalOne=*/false);
	const FPaceMeasured AsInTheGame = Held(/*bIsTheLocalOne=*/true);
	TestTrue(*FString::Printf(TEXT("the local controller's player swings again and again: %d swings in three seconds, and %d "
								   "without the flag"), AsInTheGame.Swings, AsInATestWorld.Swings),
			 AsInTheGame.Swings >= 7);
	TestEqual(TEXT("and no press of theirs met a use that was only counted"), PressesUnanswered, 0);
	return true;
}

#undef CATACLYSM_PACE_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
