// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A ranged weapon's basic attack reaches its range, and a click aims at the enemy clicked. Ruled 2026-10-16 by the
 * coordinating session (P7 and P7-b, brief 38): `UCataclysmBasicAttack::ReachCmOf` returns a Projectile basic's
 * `ScaledRangeCm()`, so a Wand (`ItemBases.csv`: Range=8.4; Radius=0.6), a Crossbow (Range=10; Radius=0.4), a Staff
 * (Range=7.2; Radius=0.9) and a Two-Handed Crossbow (Range=12; Radius=0.9) fire from their range rather than from their
 * bolt's width; a Strike keeps its radius, the Whip's 3 m. And a click attack on an enemy aims at that enemy.
 *
 * THE RIG IS SKILL GADGETS STACK 2'S, with helpers of this file's own names: a possessed player character with the
 * game's own `ACataclysmPlayerController`, holding one Demonic weapon, given a weapon damage of 100 by hand; enemies of
 * the monsters' side with no defences. THE CLICK IS DRIVEN THROUGH `PressOnAnEnemyForTest`, because a test world has no
 * cursor to trace; and with no cursor the aim of a shot nothing names falls back to the character's facing, +X here.
 * NOTHING WAITS ON A TICK: a projectile is stepped by hand, a twentieth of a second at a time.
 *
 * A BASIC-ATTACK SWING WAITS ON THE PROJECT'S OWN MANNEQUIN CLIP IN EVERY WORKTREE, NOT ONLY WHERE THE PARAGON ART
 * EXISTS. Measured in the enchantment session's window on a928ddc4a: the swing waited after "Waiting for skinned assets
 * to be ready 0/1 (SKM_Manny_Simple)". So every swing here is FINISHED BY HAND, not skipped: the world's clock is moved
 * with `CataclysmTestWorld::RunClock`, the seam the skill template tests already use to land a blow that waits for its
 * swing (`CataclysmSkillTemplateTests.cpp`, the blow-delay tests), until `IsWaitingForTheSwingToConnect` says no.
 */
namespace CataclysmBasicReachTest
{
	/** Centimetres in a metre. */
	constexpr float M = 100.0f;

	/** A world for one test, destroyed when the test ends. */
	struct FReachWorld
	{
		FReachWorld() : World(CataclysmTestWorld::MakeWorldThatHasBegunPlay()) {}
		~FReachWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}
		UWorld* World = nullptr;
	};

	/** A creature of the monsters' side holding 50,000 health, with no armour, evasion, block or resistance. */
	ACataclysmEnemyCharacter* ReachEnemy(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		UAbilitySystemComponent* Its = Made ? Made->GetAbilitySystemComponent() : nullptr;
		if (!Its)
		{
			return nullptr;
		}
		Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Made->SetHealth(100000.0f);
		Made->SetArmour(0.0f);
		Made->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 50000.0f);
		return Made;
	}

	float ReachHealthOf(const AActor* Who)
	{
		const UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(Who);
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}

	/** A possessed player character with the game's own controller, holding one Demonic weapon. */
	struct FReachRig
	{
		FReachRig(UWorld* World, const FVector& Where, const TCHAR* WeaponType)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			Player = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
			if (!State || !Controller || !Player)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Player);
			System = State->GetCataclysmAbilitySystemComponent();
			Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return;
			}
			Slots->SetDamageType(TEXT("Demonic"));
			Slots->EquipWeaponType(WeaponType);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		}

		/** The basic attack row the weapon holds, its granted instance, and whether everything was made. Reports why not. */
		bool IsUsable(FAutomationTestBase& Test, const TCHAR* WeaponType, FCataclysmWeaponSkill& Row,
					  UCataclysmSkillTemplate*& Basic) const
		{
			Basic = nullptr;
			const FCataclysmWeaponSkill* Held = Slots ? Slots->GetAvailableSkills().FindByPredicate(
				[](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == ECataclysmAbilitySlot::BasicAttack; }) : nullptr;
			if (System)
			{
				for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
				{
					UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
					if (Skill && Skill->Slot == ECataclysmAbilitySlot::BasicAttack)
					{
						Basic = Skill;
					}
				}
			}
			if (!Player || !Controller || !System || !Held || !Basic)
			{
				Test.AddError(FString::Printf(TEXT("set-up: a possessed player with the game's controller, holding a %s "
					"with a basic attack row and its granted instance. If the row is missing, DT_ItemBases may be older "
					"than game/Data: run tools/generate_datatable_assets.py"), WeaponType));
				return false;
			}
			Row = *Held;
			return true;
		}

		ACataclysmPlayerController* Controller = nullptr;
		ACataclysmPlayerCharacter* Player = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmWeaponSlotsComponent* Slots = nullptr;
	};

	/**
	 * Step every projectile in the world not in `Done` by a twentieth of a second until each has finished, adding each
	 * to `Done`. How many finished in this call. `Done` is the test's own, because a finished projectile lingers.
	 */
	int32 ReachLandEveryProjectile(UWorld* World, TSet<const ACataclysmProjectile*>& Done)
	{
		int32 Finished = 0;
		for (int32 Round = 0; Round < 200; ++Round)
		{
			TArray<ACataclysmProjectile*> Flying;
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It) && !Done.Contains(*It))
				{
					Flying.Add(*It);
				}
			}
			if (Flying.IsEmpty())
			{
				break;
			}
			for (ACataclysmProjectile* Shot : Flying)
			{
				if (IsValid(Shot) && !Shot->Step(0.05f))
				{
					Done.Add(Shot);
					++Finished;
				}
			}
		}
		return Finished;
	}

	/**
	 * Move the world's clock on a tenth of a second at a time, firing its timers, until `Swinging`'s blow has connected,
	 * for at most five seconds. Whether it connected. THE WAIT IS FINISHED, NEVER SKIPPED: see the file's comment.
	 */
	bool ReachFinishTheSwing(UWorld* World, const UCataclysmSkillTemplate* Swinging)
	{
		for (int32 Each = 0; Each < 50 && Swinging->IsWaitingForTheSwingToConnect(); ++Each)
		{
			CataclysmTestWorld::RunClock(World, 0.1f);
		}
		return !Swinging->IsWaitingForTheSwingToConnect();
	}
}

#define CATACLYSM_BASIC_REACH_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// ==========================================================================
// 1. The reach: a Projectile basic's range, a Strike's radius (R1, R2)
// ==========================================================================

CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachFigureTest,
	"Cataclysm.BasicReach.ARangedBasicAttackReachesItsRangeAndAStrikeKeepsItsRadius")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;

	// THE CONTROL, READ FIRST: a Whip, whose basic is a 3 m Strike, reaches its radius, before and after the change.
	FReachRig Whip(World, FVector::ZeroVector, TEXT("Whip"));
	FCataclysmWeaponSkill WhipRow;
	UCataclysmSkillTemplate* WhipBasic = nullptr;
	if (!Whip.IsUsable(*this, TEXT("Whip"), WhipRow, WhipBasic)
		|| !TestTrue(TEXT("set-up: the whip's basic attack is a Strike"), WhipRow.Shape == ECataclysmSkillShape::Strike))
	{
		return false;
	}
	const float WhipReach = UCataclysmBasicAttack::ReachCmOf(Whip.System);
	TestEqual(*FString::Printf(TEXT("control: the whip reaches its Strike's radius, %.1f cm: %.1f cm"),
							   WhipRow.Params.RadiusCm, WhipReach),
		WhipReach, WhipRow.Params.RadiusCm, 0.01f);

	// EACH OF THE FOUR RANGED WEAPONS, 60 M APART, AGAINST ITS OWN ROW. No figure is typed in.
	const TCHAR* const Ranged[] = {TEXT("Wand"), TEXT("Crossbow"), TEXT("Staff"), TEXT("2H Crossbow")};
	float Along = 0.0f;
	for (const TCHAR* Weapon : Ranged)
	{
		Along += 60.0f * M;
		FReachRig Rig(World, FVector(Along, 0.0f, 0.0f), Weapon);
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(*this, Weapon, Row, Basic)
			|| !TestTrue(*FString::Printf(TEXT("set-up: the %s's basic attack is a Projectile with a range past its "
											   "radius"), Weapon),
				   Row.Shape == ECataclysmSkillShape::Projectile && Row.Params.RangeCm > Row.Params.RadiusCm))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("set-up: holding no row, the %s's scaled range is its stated %.1f cm"), Weapon,
								   Row.Params.RangeCm),
			Basic->ScaledRangeCm(), Row.Params.RangeCm, 0.01f);

		const float Reach = UCataclysmBasicAttack::ReachCmOf(Rig.System);
		TestEqual(*FString::Printf(TEXT("the %s's basic reaches its range, %.1f cm: %.1f cm"), Weapon,
								   Basic->ScaledRangeCm(), Reach),
			Reach, Basic->ScaledRangeCm(), 0.01f);
		TestTrue(*FString::Printf(TEXT("and not its bolt's radius, %.1f cm: %.1f cm"), Row.Params.RadiusCm, Reach),
			Reach > Row.Params.RadiusCm + 1.0f);
	}
	return true;
}

// ==========================================================================
// 2. A press within a Wand's range swings; one beyond it does not (R1)
// ==========================================================================

CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachPressTest,
	"Cataclysm.BasicReach.APressOnAnEnemyWithinAWandsRangeSwingsAndOneBeyondItDoesNot")
{
	using namespace CataclysmBasicReachTest;

	// A WAND PLAYER AT THE ORIGIN FACING +X: an enemy 5 m along X, beyond the bolt's 0.6 m and inside the 8.4 m range,
	// and one 10 m along -Y, beyond it. A WHIP PLAYER 60 M AWAY, an enemy 2 m from it, inside its 3 m.
	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Whip(World, FVector(60.0f * M, 0.0f, 0.0f), TEXT("Whip"));
	FReachRig Wand(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill WhipRow;
	FCataclysmWeaponSkill WandRow;
	UCataclysmSkillTemplate* WhipBasic = nullptr;
	UCataclysmSkillTemplate* WandBasic = nullptr;
	if (!Whip.IsUsable(*this, TEXT("Whip"), WhipRow, WhipBasic) || !Wand.IsUsable(*this, TEXT("Wand"), WandRow, WandBasic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* WhipEnemy = ReachEnemy(World, FVector(62.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Near = ReachEnemy(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = ReachEnemy(World, FVector(0.0f, -10.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: three enemies"), WhipEnemy && Near && Far)
		|| !TestTrue(*FString::Printf(TEXT("set-up: the wand's range, %.1f cm, lies between 5 m and 10 m"),
									  WandRow.Params.RangeCm),
			   WandRow.Params.RangeCm > 5.0f * M && WandRow.Params.RangeCm < 10.0f * M))
	{
		return false;
	}

	// THE CONTROL, READ FIRST: the rig swings at all. A whip press on an enemy inside its Strike's reach starts a swing.
	const float WhipNeverSwung = Whip.Controller->LastSwingSecondsForTest();
	Whip.Controller->PressOnAnEnemyForTest(WhipEnemy);
	Whip.Controller->ReleaseTheButtonForTest();
	TestTrue(TEXT("control: a whip press on an enemy 2 m away starts a swing"),
		Whip.Controller->LastSwingSecondsForTest() > WhipNeverSwung);

	// THE CONTROL OUT OF RANGE: an enemy 10 m away, beyond the wand's range, starts no swing, before and after.
	const float NeverSwung = Wand.Controller->LastSwingSecondsForTest();
	Wand.Controller->PressOnAnEnemyForTest(Far);
	Wand.Controller->ReleaseTheButtonForTest();
	TestEqual(TEXT("control: a wand press on an enemy 10 m away, beyond its range, starts no swing"),
		Wand.Controller->LastSwingSecondsForTest(), NeverSwung, 0.0001f);

	// THE CASE: an enemy 5 m away, inside the range, is swung at from where the player stands.
	Wand.Controller->PressOnAnEnemyForTest(Near);
	Wand.Controller->ReleaseTheButtonForTest();
	if (!TestTrue(TEXT("a wand press on an enemy 5 m away, inside its range, starts a swing"),
			Wand.Controller->LastSwingSecondsForTest() > NeverSwung))
	{
		return false;
	}

	// AND THE BOLT LANDS FROM 5 M: the swing's wait for its clip finished by hand, then the bolt stepped.
	if (!TestTrue(TEXT("set-up: the wand's swing connected once the clock was moved on"),
			ReachFinishTheSwing(World, WandBasic)))
	{
		return false;
	}
	TSet<const ACataclysmProjectile*> Done;
	ReachLandEveryProjectile(World, Done);
	TestTrue(*FString::Printf(TEXT("the bolt struck the enemy 5 m away: %.1f of 50000 left"), ReachHealthOf(Near)),
		ReachHealthOf(Near) < 50000.0f);
	TestEqual(TEXT("and not the one beyond the range"), ReachHealthOf(Far), 50000.0f, 0.001f);
	return true;
}

// ==========================================================================
// 3. A click attack goes to the enemy clicked, not where the aim would otherwise fall (R4)
// ==========================================================================

CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachAimTest,
	"Cataclysm.BasicReach.AClickAttackGoesToTheEnemyClickedAndNotWhereTheAimWouldOtherwiseFall")
{
	using namespace CataclysmBasicReachTest;

	// THE STRIKE, WITHIN TODAY'S REACH: TWO WHIP PLAYERS 60 M APART, EACH FACING +X, each with an enemy 2 m ahead along
	// X, the line the aim falls back to since a test world has no cursor, and one 2 m to the side along Y. Both are
	// inside the whip's 3 m, and the side one is 90 degrees off a 45-degree cone that hits one target. The first player
	// clicks the side enemy; the second swings naming no enemy.
	// THE BOLT: TWO WAND PLAYERS AT 120 M AND 180 M ALONG X, each facing +X with an enemy 5 m ahead; the first also has
	// one 5 m along Y, which it clicks.
	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	const FVector WhipControlHome(60.0f * M, 0.0f, 0.0f);
	const FVector WandHome(120.0f * M, 0.0f, 0.0f);
	const FVector WandControlHome(180.0f * M, 0.0f, 0.0f);
	FReachRig Whip(World, FVector::ZeroVector, TEXT("Whip"));
	FReachRig WhipControl(World, WhipControlHome, TEXT("Whip"));
	FReachRig Wand(World, WandHome, TEXT("Wand"));
	FReachRig WandControl(World, WandControlHome, TEXT("Wand"));
	FCataclysmWeaponSkill WhipRow;
	FCataclysmWeaponSkill WhipControlRow;
	FCataclysmWeaponSkill WandRow;
	FCataclysmWeaponSkill WandControlRow;
	UCataclysmSkillTemplate* WhipBasic = nullptr;
	UCataclysmSkillTemplate* WhipControlBasic = nullptr;
	UCataclysmSkillTemplate* WandBasic = nullptr;
	UCataclysmSkillTemplate* WandControlBasic = nullptr;
	if (!Whip.IsUsable(*this, TEXT("Whip"), WhipRow, WhipBasic)
		|| !WhipControl.IsUsable(*this, TEXT("Whip"), WhipControlRow, WhipControlBasic)
		|| !Wand.IsUsable(*this, TEXT("Wand"), WandRow, WandBasic)
		|| !WandControl.IsUsable(*this, TEXT("Wand"), WandControlRow, WandControlBasic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Ahead = ReachEnemy(World, FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Side = ReachEnemy(World, FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* ControlAhead = ReachEnemy(World, WhipControlHome + FVector(2.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* ControlSide = ReachEnemy(World, WhipControlHome + FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* WandAhead = ReachEnemy(World, WandHome + FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* WandClicked = ReachEnemy(World, WandHome + FVector(0.0f, 5.0f * M, 0.0f));
	ACataclysmEnemyCharacter* WandControlAhead = ReachEnemy(World, WandControlHome + FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: seven enemies"),
			Ahead && Side && ControlAhead && ControlSide && WandAhead && WandClicked && WandControlAhead)
		|| !TestTrue(TEXT("set-up: the whip's basic is a 3 m Strike, so both its enemies are within today's reach"),
			   WhipRow.Shape == ECataclysmSkillShape::Strike && WhipRow.Params.RadiusCm > 2.0f * M)
		|| !TestTrue(TEXT("set-up: the whip player faces +X"),
			   Whip.Player->GetActorForwardVector().Equals(FVector::ForwardVector, 0.001f)))
	{
		return false;
	}

	// THE CONTROL, READ FIRST: a strike naming no enemy swings along the facing and strikes the enemy ahead only.
	if (!TestTrue(TEXT("control: a whip's basic attack swung with no enemy named starts"),
			UCataclysmBasicAttack::Swing(WhipControl.System))
		|| !TestTrue(TEXT("set-up: the control's swing connected once the clock was moved on"),
			   ReachFinishTheSwing(World, WhipControlBasic)))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("control: with no enemy named the strike struck the enemy ahead: %.1f of 50000 left"),
							  ReachHealthOf(ControlAhead)),
		ReachHealthOf(ControlAhead) < 50000.0f);
	TestEqual(TEXT("control: and not the enemy to the side"), ReachHealthOf(ControlSide), 50000.0f, 0.001f);

	// THE CASE: a click on the enemy to the side, with the aim (the facing) on the enemy ahead.
	const float WhipNeverSwung = Whip.Controller->LastSwingSecondsForTest();
	Whip.Controller->PressOnAnEnemyForTest(Side);
	Whip.Controller->ReleaseTheButtonForTest();
	if (!TestTrue(TEXT("set-up: the click on the enemy 2 m to the side, inside the whip's reach, starts a swing"),
			Whip.Controller->LastSwingSecondsForTest() > WhipNeverSwung)
		|| !TestTrue(TEXT("set-up: the click's swing connected once the clock was moved on"),
			   ReachFinishTheSwing(World, WhipBasic)))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("the click's strike struck the enemy clicked: %.1f of 50000 left"), ReachHealthOf(Side)),
		ReachHealthOf(Side) < 50000.0f);
	TestEqual(TEXT("and not the enemy ahead, where the aim would otherwise fall"), ReachHealthOf(Ahead), 50000.0f, 0.001f);
	TestTrue(*FString::Printf(TEXT("and the player turned to the enemy clicked: facing (%.3f, %.3f)"),
							  Whip.Player->GetActorForwardVector().X, Whip.Player->GetActorForwardVector().Y),
		FVector::DotProduct(Whip.Player->GetActorForwardVector(), FVector(0.0f, 1.0f, 0.0f)) > 0.99f);

	// THE BOLT'S CONTROL: a wand's swing naming no enemy fires along the facing, and its bolt strikes the enemy ahead.
	if (!TestTrue(TEXT("control: a wand's basic attack swung with no enemy named starts"),
			UCataclysmBasicAttack::Swing(WandControl.System))
		|| !TestTrue(TEXT("set-up: the wand control's swing connected once the clock was moved on"),
			   ReachFinishTheSwing(World, WandControlBasic)))
	{
		return false;
	}
	TSet<const ACataclysmProjectile*> Done;
	ReachLandEveryProjectile(World, Done);
	TestTrue(*FString::Printf(TEXT("control: with no enemy named the bolt struck the enemy ahead: %.1f of 50000 left"),
							  ReachHealthOf(WandControlAhead)),
		ReachHealthOf(WandControlAhead) < 50000.0f);

	// THE BOLT'S CASE: a click on the enemy 5 m along Y. It needs the wand's range to swing at all (R1).
	const float WandNeverSwung = Wand.Controller->LastSwingSecondsForTest();
	Wand.Controller->PressOnAnEnemyForTest(WandClicked);
	Wand.Controller->ReleaseTheButtonForTest();
	if (!TestTrue(TEXT("set-up: the click on the enemy 5 m away, inside the wand's range, starts a swing"),
			Wand.Controller->LastSwingSecondsForTest() > WandNeverSwung)
		|| !TestTrue(TEXT("set-up: the wand click's swing connected once the clock was moved on"),
			   ReachFinishTheSwing(World, WandBasic)))
	{
		return false;
	}
	ReachLandEveryProjectile(World, Done);
	TestTrue(*FString::Printf(TEXT("the click's bolt struck the enemy clicked: %.1f of 50000 left"),
							  ReachHealthOf(WandClicked)),
		ReachHealthOf(WandClicked) < 50000.0f);
	TestEqual(TEXT("and not the enemy ahead, where the aim would otherwise fall"), ReachHealthOf(WandAhead), 50000.0f,
		0.001f);
	return true;
}

// ==========================================================================
// 4. A melee reach is measured on the floor, not through the height between two bodies (issue: player melee reach)
// ==========================================================================

/**
 * A DAGGER PLAYER CLICKS A BRUTE PRESSED AGAINST THEM, and the click swings. The owner, 2026-12-09: "daggers/fists have
 * no range and you can't really melee enemies when it feels like you should be able to".
 *
 * WHY IT DID NOT. `UCataclysmBasicAttack::TargetIsInReach` measured between the two bodies' centres in three
 * dimensions. A rarer creature is scaled bigger (`SetRarityStep`, `EnemyRarities.csv` BodyScale), and the dungeon
 * stands it on the floor after that, so its centre sits higher than the player's 96 cm. A Herald Brute's centre is
 * 110 x 1.728 = 190.1 cm up, 94.1 cm above the player's; touching, the two centres are 124.9 cm apart on the floor and
 * 156.4 cm apart through the air, past the dagger's 150. The player walked into it and never swung. Issue #373 is the
 * same fault on the creatures' side, and was mended there by measuring on the floor (`ACataclysmEnemyController::
 * IsInReach`). The swing's own cone already measures on the floor (`UCataclysmTargeting::IsBodyInCone`).
 *
 * EACH CASE HAS ITS OWN PLAYER, 60 m from the others, so one swing's rate limit does not refuse the next. The bodies
 * are stood on a floor at height nought by hand, as `ACataclysmDungeonGameMode` stands a creature: its centre at its
 * scaled half height. Nothing ticks.
 *
 * THE CONTROLS:
 * - A Common Brute touching the player is swung at, before the change and after: the rig swings at all.
 * - A Herald Brute a centimetre beyond the dagger's reach on the floor is not: the reach did not grow, it is measured
 *   on the floor.
 * - A Brute at the Cataclysm Boss rung touching the player is not swung at, and the swing's cone does not take it
 *   either: its body, 119.4 cm, is wider than the dagger's reach past the player's own 42 cm, and reach is measured
 *   to its centre (ruling P7-c). Measuring on the floor does not change that.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachOnTheFloorTest,
	"Cataclysm.BasicReach.ADaggerClickSwingsAtAHeraldBruteItTouchesBecauseReachIsMeasuredOnTheFloor")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	constexpr int32 HeraldRung = ACataclysmEnemyCharacter::FirstBossRarityStep - 1;
	constexpr int32 CataclysmBossRung = ACataclysmEnemyCharacter::FirstBossRarityStep + 1;

	// One case: a dagger player standing at `X` on the floor, and a Brute of `Rung` stood on the floor beside it,
	// `Gap` centimetres past touching, along +X. Whether a press on the Brute started a swing, and what the reach
	// check and the swing's cone say; -1 in `Swung` for a set-up that failed, which is reported.
	struct FCase
	{
		int32 Swung = -1;
		bool bInReach = false;
		bool bInCone = false;
		float Up = 0.0f;
		float OnTheFloor = 0.0f;
		float ThroughTheAir = 0.0f;
		float Reach = 0.0f;
	};
	const auto Try = [this, World](float X, int32 Rung, float Gap, const TCHAR* Label) -> FCase
	{
		FCase Out;
		FReachRig Rig(World, FVector(X, 0.0f, 0.0f), TEXT("Dagger"));
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(*this, TEXT("Dagger"), Row, Basic))
		{
			return Out;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
			ACataclysmBruteCharacter::StaticClass(), FVector(X + 10.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		const UCapsuleComponent* Mine = Rig.Player->GetCapsuleComponent();
		const UCapsuleComponent* Its = Brute ? Brute->GetCapsuleComponent() : nullptr;
		if (!Brute || !Mine || !Its)
		{
			AddError(FString::Printf(TEXT("set-up (%s): a Brute with a capsule beside a player with one"), Label));
			return Out;
		}
		Brute->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Brute->SetRarityStep(Rung);
		Rig.Player->SetActorLocation(FVector(X, 0.0f, Mine->GetScaledCapsuleHalfHeight()));
		Brute->SetActorLocation(FVector(X + Mine->GetScaledCapsuleRadius() + Its->GetScaledCapsuleRadius() + Gap, 0.0f,
										Its->GetScaledCapsuleHalfHeight()));

		const FVector From = Rig.Player->GetActorLocation();
		const FVector To = Brute->GetActorLocation();
		Out.Up = To.Z - From.Z;
		Out.OnTheFloor = FVector::Dist2D(From, To);
		Out.ThroughTheAir = FVector::Dist(From, To);
		Out.Reach = UCataclysmBasicAttack::ReachCmOf(Rig.System);
		Out.bInReach = UCataclysmBasicAttack::TargetIsInReach(Rig.Player, Brute, Out.Reach);
		Out.bInCone = UCataclysmTargeting::IsActorInCone(From, To - From, Brute, Out.Reach, Row.Params.AngleDegrees);

		const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
		Rig.Controller->PressOnAnEnemyForTest(Brute);
		Rig.Controller->ReleaseTheButtonForTest();
		Out.Swung = Rig.Controller->LastSwingSecondsForTest() > NeverSwung ? 1 : 0;
		AddInfo(FString::Printf(TEXT("%s: centre %.1f cm above the player's, %.1f cm apart on the floor and %.1f "
									 "through the air, against a reach of %.1f; in reach %d, in the cone %d, swung %d"),
			Label, Out.Up, Out.OnTheFloor, Out.ThroughTheAir, Out.Reach, Out.bInReach ? 1 : 0, Out.bInCone ? 1 : 0,
			Out.Swung));
		return Out;
	};

	const FCase Common = Try(0.0f, 0, 0.0f, TEXT("a Common Brute touching"));
	const FCase Herald = Try(60.0f * M, HeraldRung, 0.0f, TEXT("a Herald Brute touching"));
	if (!TestTrue(TEXT("set-up: every case was made"), Common.Swung >= 0 && Herald.Swung >= 0)
		|| !TestEqual(TEXT("set-up: a dagger's basic reaches 1.5 m"), Herald.Reach, 150.0f, 0.01f)
		|| !TestEqual(TEXT("set-up: touching, a Herald Brute's centre is 124.9 cm away on the floor"), Herald.OnTheFloor,
			   124.94f, 0.05f)
		|| !TestTrue(FString::Printf(TEXT("set-up: and its centre sits 94.1 cm above the player's, so through the air it "
										  "is past the reach (%.1f up, %.1f through the air)"),
						 Herald.Up, Herald.ThroughTheAir),
			   FMath::IsNearlyEqual(Herald.Up, 94.08f, 0.05f) && Herald.ThroughTheAir > Herald.Reach))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: a dagger press on a Common Brute it touches starts a swing"), Common.Swung, 1);
	TestTrue(TEXT("a Herald Brute the player touches is in the dagger's reach"), Herald.bInReach);
	TestTrue(TEXT("and the swing's cone takes it too, so a click and the swing agree"), Herald.bInCone);
	TestEqual(TEXT("and a dagger press on it starts a swing"), Herald.Swung, 1);

	const FCase Past = Try(120.0f * M, HeraldRung, Herald.Reach + 1.0f - Herald.OnTheFloor, TEXT("a Herald Brute 1 cm past"));
	TestEqual(TEXT("set-up: the last Herald Brute stands one centimetre past the reach on the floor"), Past.OnTheFloor,
		Past.Reach + 1.0f, 0.05f);
	TestFalse(TEXT("CONTROL: a Herald Brute one centimetre past the reach on the floor is not in reach"), Past.bInReach);
	TestEqual(TEXT("CONTROL: and a press on it starts no swing"), Past.Swung, 0);

	const FCase Biggest = Try(180.0f * M, CataclysmBossRung, 0.0f, TEXT("a Cataclysm Boss rung Brute touching"));
	TestTrue(FString::Printf(TEXT("set-up: a Cataclysm Boss rung Brute touching is %.1f cm away on the floor, past the "
								  "reach"), Biggest.OnTheFloor),
		Biggest.OnTheFloor > Biggest.Reach);
	TestFalse(TEXT("CONTROL: a Cataclysm Boss rung Brute's centre is past the reach, so it is not in reach (P7-c)"),
		Biggest.bInReach);
	TestFalse(TEXT("CONTROL: and the swing's cone does not take it either"), Biggest.bInCone);
	TestEqual(TEXT("CONTROL: and a press on it starts no swing"), Biggest.Swung, 0);
	return true;
}

#undef CATACLYSM_BASIC_REACH_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
