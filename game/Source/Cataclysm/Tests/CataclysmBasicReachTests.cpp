// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "InputMappingContext.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A ranged weapon's basic attack reaches its range, and a click aims at the enemy clicked. Ruled 2026-10-16 by the
 * coordinating session (P7 and P7-b, brief 38): `UCataclysmBasicAttack::ReachCmOf` returns a Projectile basic's
 * `ScaledRangeCm()`, so a Wand (`ItemBases.csv`: Range=12; Radius=0.6), a Crossbow (Range=14; Radius=0.4), a Staff
 * (Range=12; Radius=0.9) and a Two-Handed Crossbow (Range=14; Radius=0.9) fire from their range rather than from their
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
		/**
		 * `bAimsAtItsCursor` HAS THE CONTROLLER OWN THE PLAYER STATE, as the game spawns it: a skill finds the controller,
		 * and with it the cursor, only through that owner. NOT FOR EVERY TEST: in these test worlds the basic attack of such
		 * a player still counts as in use after its bolt has landed, so it swings once and `RemoveTheBasicAttack` has to
		 * take it away before the world goes. Measured in the joint window of 2026-12-21; the cause is the
		 * engine's second start of a use where the controller is not the local one, which
		 * `Cataclysm.BasicAttackPace.WithTheControllerTheGameGivesAPlayerTheHeldAttackSwingsAgain` describes.
		 * `ObserveEachSwingThenRemoveTheStrikes` in CataclysmWhipAimTests.cpp met the same with the whip's strike.
		 */
		FReachRig(UWorld* World, const FVector& Where, const TCHAR* WeaponType, bool bAimsAtItsCursor = false)
		{
			Controller = World->SpawnActor<ACataclysmPlayerController>();
			FActorSpawnParameters MaybeOwned;
			MaybeOwned.Owner = bAimsAtItsCursor ? Controller : nullptr;
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>(MaybeOwned);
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

		/** Takes the basic attack out of the ability system, its use ended or not. */
		void RemoveTheBasicAttack() const
		{
			FGameplayAbilitySpecHandle Handle;
			for (const FGameplayAbilitySpec& Spec : System->GetActivatableAbilities())
			{
				const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
				if (Skill && Skill->Slot == ECataclysmAbilitySlot::BasicAttack)
				{
					Handle = Spec.Handle;
				}
			}
			if (Handle.IsValid())
			{
				System->ClearAbility(Handle);
			}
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

	// A WAND PLAYER AT THE ORIGIN FACING +X: an enemy 5 m along X, beyond the bolt's 0.6 m and inside the 12 m range,
	// and one 15 m along -Y, beyond it. A WHIP PLAYER 60 M AWAY, an enemy 2 m from it, inside its 3 m.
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
	ACataclysmEnemyCharacter* Far = ReachEnemy(World, FVector(0.0f, -15.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: three enemies"), WhipEnemy && Near && Far)
		|| !TestTrue(*FString::Printf(TEXT("set-up: the wand's range, %.1f cm, lies between 5 m and 15 m"),
									  WandRow.Params.RangeCm),
			   WandRow.Params.RangeCm > 5.0f * M && WandRow.Params.RangeCm < 14.0f * M))
	{
		return false;
	}

	// THE CONTROL, READ FIRST: the rig swings at all. A whip press on an enemy inside its Strike's reach starts a swing.
	const float WhipNeverSwung = Whip.Controller->LastSwingSecondsForTest();
	Whip.Controller->PressOnAnEnemyForTest(WhipEnemy);
	Whip.Controller->ReleaseTheButtonForTest();
	TestTrue(TEXT("control: a whip press on an enemy 2 m away starts a swing"),
		Whip.Controller->LastSwingSecondsForTest() > WhipNeverSwung);

	// THE CONTROL OUT OF RANGE: an enemy 15 m away, beyond the wand's range, starts no swing, before and after.
	const float NeverSwung = Wand.Controller->LastSwingSecondsForTest();
	Wand.Controller->PressOnAnEnemyForTest(Far);
	Wand.Controller->ReleaseTheButtonForTest();
	TestEqual(TEXT("control: a wand press on an enemy 15 m away, beyond its range, starts no swing"),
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
// 4. A player's melee reach: on the floor, to the target's near edge, and a click that follows (owner, 2026-12-09)
// ==========================================================================

namespace CataclysmBasicReachTest
{
	/** What one dagger click on a Brute saw. `Swung` is -1 for a set-up that failed, which is reported. */
	struct FBruteCase
	{
		int32 Swung = -1;
		bool bInReach = false;
		bool bInCone = false;
		float Up = 0.0f;
		float OnTheFloor = 0.0f;
		float Body = 0.0f;
		float Reach = 0.0f;
		float HealthTaken = 0.0f;
	};

	/**
	 * A dagger player standing at `X` on a floor at height nought, and a Brute of `Rung` stood on the floor along +X
	 * with its body's NEAR EDGE `EdgeCm` from the player's centre. Both stood as `ACataclysmDungeonGameMode` stands a
	 * creature, its centre at its scaled half height, after its rarity is set. The player presses on it and releases,
	 * and the swing is finished by hand. What the reach check, the player's cone and the swing said. EACH CASE HAS ITS
	 * OWN PLAYER, so one swing's rate limit does not refuse the next.
	 */
	FBruteCase DaggerClickOnABrute(FAutomationTestBase& Test, UWorld* World, float X, int32 Rung, float EdgeCm,
								   const TCHAR* Label)
	{
		FBruteCase Out;
		FReachRig Rig(World, FVector(X, 0.0f, 0.0f), TEXT("Dagger"));
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(Test, TEXT("Dagger"), Row, Basic))
		{
			return Out;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmBruteCharacter* Brute = World->SpawnActor<ACataclysmBruteCharacter>(
			ACataclysmBruteCharacter::StaticClass(), FVector(X + 10.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
		UAbilitySystemComponent* Its = Brute ? Brute->GetAbilitySystemComponent() : nullptr;
		const UCapsuleComponent* MyBody = Rig.Player->GetCapsuleComponent();
		const UCapsuleComponent* ItsBody = Brute ? Brute->GetCapsuleComponent() : nullptr;
		if (!Its || !MyBody || !ItsBody)
		{
			Test.AddError(FString::Printf(TEXT("set-up (%s): a Brute with a capsule and an ability system"), Label));
			return Out;
		}
		Brute->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Brute->SetRarityStep(Rung);
		Brute->SetHealth(100000.0f);
		Brute->SetArmour(0.0f);
		Brute->SetAttackDamage(0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetArmorAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 50000.0f);
		Out.Body = ItsBody->GetScaledCapsuleRadius();
		Rig.Player->SetActorLocation(FVector(X, 0.0f, MyBody->GetScaledCapsuleHalfHeight()));
		Brute->SetActorLocation(FVector(X + EdgeCm + Out.Body, 0.0f, ItsBody->GetScaledCapsuleHalfHeight()));

		const FVector From = Rig.Player->GetActorLocation();
		const FVector To = Brute->GetActorLocation();
		Out.Up = To.Z - From.Z;
		Out.OnTheFloor = FVector::Dist2D(From, To);
		Out.Reach = UCataclysmBasicAttack::ReachCmOf(Rig.System);
		Out.bInReach = UCataclysmBasicAttack::TargetIsInReach(Rig.Player, Brute, Out.Reach);
		Out.bInCone = UCataclysmTargeting::IsActorInCone(From, To - From, Brute, Out.Reach, Row.Params.AngleDegrees,
														 /*bToTheBodyEdge=*/true);

		const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
		Rig.Controller->PressOnAnEnemyForTest(Brute);
		Rig.Controller->ReleaseTheButtonForTest();
		Out.Swung = Rig.Controller->LastSwingSecondsForTest() > NeverSwung ? 1 : 0;
		if (Out.Swung == 1 && ReachFinishTheSwing(World, Basic))
		{
			Out.HealthTaken = 50000.0f - ReachHealthOf(Brute);
		}
		Test.AddInfo(FString::Printf(TEXT("%s: body %.1f cm, centre %.1f cm above the player's and %.1f cm away on the "
										  "floor, against a reach of %.1f; in reach %d, in the cone %d, swung %d, took "
										  "%.1f"),
			Label, Out.Body, Out.Up, Out.OnTheFloor, Out.Reach, Out.bInReach ? 1 : 0, Out.bInCone ? 1 : 0, Out.Swung,
			Out.HealthTaken));
		return Out;
	}
}

/**
 * A DAGGER CLICK REACHES A HERALD BRUTE ON THE FLOOR. The owner, 2026-12-09: "daggers/fists have no range and you can't
 * really melee enemies when it feels like you should be able to".
 *
 * WHY IT DID NOT. `UCataclysmBasicAttack::TargetIsInReach` measured in three dimensions, and a rarer creature, scaled
 * bigger and stood on the floor after it, has its centre higher than the player's 96 cm: a Herald Brute's is 110 x
 * 1.728 = 190.1 cm up, 94.1 cm above. A click walked into it and never swung. Issue #373 is the same fault on the
 * creatures' side, mended there by measuring on the floor. THE CASE: its near edge one centimetre inside the dagger's
 * reach on the floor, which through the air is 167 cm to its edge.
 *
 * THE CONTROLS: a Common Brute touching the player is swung at (the rig swings at all), and a Herald Brute whose near
 * edge is one centimetre past the reach on the floor is not (the reach did not grow; it is measured on the floor).
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachOnTheFloorTest,
	"Cataclysm.BasicReach.ADaggerClickSwingsAtAHeraldBruteWhoseBodyIsInReachOnTheFloor")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	constexpr int32 HeraldRung = ACataclysmEnemyCharacter::FirstBossRarityStep - 1;
	const FBruteCase Common = DaggerClickOnABrute(*this, Scope.World, 0.0f, 0, 42.0f, TEXT("a Common Brute touching"));
	const FBruteCase Herald =
		DaggerClickOnABrute(*this, Scope.World, 60.0f * M, HeraldRung, 149.0f, TEXT("a Herald Brute 1 cm inside"));
	const FBruteCase Past =
		DaggerClickOnABrute(*this, Scope.World, 120.0f * M, HeraldRung, 151.0f, TEXT("a Herald Brute 1 cm past"));
	if (!TestTrue(TEXT("set-up: every case was made"), Common.Swung >= 0 && Herald.Swung >= 0 && Past.Swung >= 0)
		|| !TestEqual(TEXT("set-up: a dagger's basic reaches 1.5 m"), Herald.Reach, 150.0f, 0.01f)
		|| !TestEqual(TEXT("set-up: a Herald Brute's body is 82.9 cm"), Herald.Body, 82.94f, 0.05f)
		|| !TestEqual(TEXT("set-up: and its centre sits 94.1 cm above the player's"), Herald.Up, 94.08f, 0.05f))
	{
		return false;
	}

	TestEqual(TEXT("CONTROL: a dagger press on a Common Brute it touches starts a swing"), Common.Swung, 1);
	TestTrue(TEXT("a Herald Brute whose near edge is 1 cm inside the reach on the floor is in reach"), Herald.bInReach);
	TestTrue(TEXT("and the player's cone takes it, so the click and the swing agree"), Herald.bInCone);
	TestEqual(TEXT("and a dagger press on it starts a swing"), Herald.Swung, 1);
	TestTrue(FString::Printf(TEXT("and the blow lands (%.1f taken)"), Herald.HealthTaken), Herald.HealthTaken > 0.0f);
	TestFalse(TEXT("CONTROL: one whose near edge is 1 cm past the reach on the floor is not in reach"), Past.bInReach);
	TestEqual(TEXT("CONTROL: and a press on it starts no swing"), Past.Swung, 0);
	return true;
}

/**
 * A DAGGER REACHES TO A CREATURE'S NEAR EDGE, EVEN A CATACLYSM BOSS'S. The owner's ruling of 2026-12-09, reversing
 * ruling P7-c for the player's own attacks: "Count their body", told "only for your attacks; enemies' attacks
 * unchanged". Measured to the centre, a Cataclysm Boss rung Brute (a body of 119.4 cm) touching the player is 161.4 cm
 * away, past the dagger's 150, and no dagger could ever strike it. THE CASES: a Common Brute whose near edge is a
 * centimetre inside the reach (its centre 197 cm away) is struck, and so is a Cataclysm Boss rung Brute touching the
 * player; the blow lands, so the swing's own search (`UCataclysmStrikeSkill::SwingOnce`) reaches it too. THE CONTROL:
 * a Common Brute whose near edge is a centimetre past the reach is not.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachToTheEdgeTest,
	"Cataclysm.BasicReach.ADaggerReachesToACreaturesNearEdgeSoItStrikesACataclysmBossItTouches")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	constexpr int32 CataclysmBossRung = ACataclysmEnemyCharacter::FirstBossRarityStep + 1;
	const FBruteCase Inside =
		DaggerClickOnABrute(*this, Scope.World, 0.0f, 0, 149.0f, TEXT("a Common Brute 1 cm inside"));
	const FBruteCase Biggest = DaggerClickOnABrute(*this, Scope.World, 60.0f * M, CataclysmBossRung, 42.0f,
		TEXT("a Cataclysm Boss rung Brute touching"));
	const FBruteCase Past =
		DaggerClickOnABrute(*this, Scope.World, 120.0f * M, 0, 151.0f, TEXT("a Common Brute 1 cm past"));
	if (!TestTrue(TEXT("set-up: every case was made"), Inside.Swung >= 0 && Biggest.Swung >= 0 && Past.Swung >= 0)
		|| !TestEqual(TEXT("set-up: a Cataclysm Boss rung Brute's body is 119.4 cm"), Biggest.Body, 119.44f, 0.05f)
		|| !TestTrue(FString::Printf(TEXT("set-up: so touching, its centre is past the reach (%.1f)"),
									  Biggest.OnTheFloor),
			   Biggest.OnTheFloor > Biggest.Reach)
		|| !TestTrue(FString::Printf(TEXT("set-up: and the Common Brute 1 cm inside has its centre past it (%.1f)"),
									  Inside.OnTheFloor),
			   Inside.OnTheFloor > Inside.Reach))
	{
		return false;
	}

	TestTrue(TEXT("a Common Brute whose near edge is 1 cm inside the reach is in reach"), Inside.bInReach);
	TestEqual(TEXT("and a dagger press on it starts a swing"), Inside.Swung, 1);
	TestTrue(FString::Printf(TEXT("and the blow lands (%.1f taken)"), Inside.HealthTaken), Inside.HealthTaken > 0.0f);
	TestTrue(TEXT("a Cataclysm Boss rung Brute touching the player is in reach"), Biggest.bInReach);
	TestTrue(TEXT("and the player's cone takes it"), Biggest.bInCone);
	TestEqual(TEXT("and a dagger press on it starts a swing"), Biggest.Swung, 1);
	TestTrue(FString::Printf(TEXT("and the blow lands (%.1f taken)"), Biggest.HealthTaken), Biggest.HealthTaken > 0.0f);
	TestFalse(TEXT("CONTROL: a Common Brute whose near edge is 1 cm past the reach is not in reach"), Past.bInReach);
	TestEqual(TEXT("CONTROL: and a press on it starts no swing"), Past.Swung, 0);
	return true;
}

/**
 * ONE CLICK FOLLOWS THE ENEMY UNTIL THE SWING. The owner, 2026-12-09: "one click on an enemy keeps following that enemy
 * until it is in reach and the swing happens". Until then a released click walked to where the creature stood while
 * the button was down, and stood there when it moved.
 *
 * A TEST WORLD HAS NO NAVIGATION MESH, so an ordered walk moves nobody: the walks the click orders are read off the
 * controller (`AttackWalksOrderedForTest`), and the player is stood beside the creature by hand where the walk would
 * have brought them. Each frame is `UpdatePendingAttackForTest`, what `PlayerTick` runs.
 *
 * THE CASE: a dagger click on an enemy 10 m away, released; the enemy moves; the next frame orders a walk to where it
 * now stands. Stood beside it, the next frame swings. THE CONTROL: after that swing the follow is over, so an enemy that
 * then moves 10 m off is not walked after.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachFollowTest,
	"Cataclysm.BasicReach.OneClickFollowsTheEnemyAfterItMovesUntilTheSwing")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Dagger"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Dagger"), Row, Basic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Enemy = ReachEnemy(World, FVector(10.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 10 m away"), Enemy))
	{
		return false;
	}

	const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
	Rig.Controller->PressOnAnEnemyForTest(Enemy);
	Rig.Controller->ReleaseTheButtonForTest();
	if (!TestEqual(TEXT("set-up: a press on an enemy 10 m away starts no swing"),
			Rig.Controller->LastSwingSecondsForTest(), NeverSwung, 0.0001f)
		|| !TestTrue(TEXT("set-up: and the enemy is the click's target after the release"),
			   Rig.Controller->PendingAttackForTest() == Enemy))
	{
		return false;
	}

	const FVector Moved(8.0f * M, 6.0f * M, 0.0f);
	Enemy->SetActorLocation(Moved);
	const int32 WalksBefore = Rig.Controller->AttackWalksOrderedForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("after the release, the enemy moved: the next frame orders a walk toward it"),
		Rig.Controller->AttackWalksOrderedForTest() - WalksBefore, 1);
	TestTrue(TEXT("and the walk goes to where it now stands"),
		Rig.Controller->LastAttackWalkDestinationForTest().Equals(Moved, 0.5f));

	Rig.Player->SetActorLocation(Moved - FVector(M, 0.0f, 0.0f));
	Rig.Controller->UpdatePendingAttackForTest();
	TestTrue(TEXT("stood beside it, the next frame swings at it"), Rig.Controller->LastSwingSecondsForTest() > NeverSwung);

	Enemy->SetActorLocation(Moved + FVector(10.0f * M, 0.0f, 0.0f));
	const int32 WalksAfterTheSwing = Rig.Controller->AttackWalksOrderedForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("CONTROL: after the swing the follow is over, so an enemy that moves 10 m off is not walked after"),
		Rig.Controller->AttackWalksOrderedForTest() - WalksAfterTheSwing, 0);
	return true;
}

/**
 * A NEW CLICK ELSEWHERE CANCELS THE FOLLOW. The owner, 2026-12-09. A press with no enemy under the cursor is
 * `PressOnAnEnemy(nullptr)`, the call `Input_MoveToCursorStarted` makes; a test world has no cursor, and the release of
 * such a press traces it, so only the press is driven. THE CASE: a released click on an enemy 10 m away, then a press on
 * no enemy: the click's target is gone at the press, and an enemy that then moves is not walked after.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachCancelTest,
	"Cataclysm.BasicReach.APressOnNoEnemyEndsTheFollowOfTheLastClickAtThePress")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Dagger"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Dagger"), Row, Basic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Enemy = ReachEnemy(World, FVector(10.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 10 m away"), Enemy))
	{
		return false;
	}
	Rig.Controller->PressOnAnEnemyForTest(Enemy);
	Rig.Controller->ReleaseTheButtonForTest();
	if (!TestTrue(TEXT("set-up: the enemy is the click's target after the release"),
			Rig.Controller->PendingAttackForTest() == Enemy))
	{
		return false;
	}

	Rig.Controller->PressOnAnEnemyForTest(nullptr);
	TestNull(TEXT("a press on no enemy ends the click's attack at the press"), Rig.Controller->PendingAttackForTest());
	Enemy->SetActorLocation(FVector(8.0f * M, 6.0f * M, 0.0f));
	const int32 WalksBefore = Rig.Controller->AttackWalksOrderedForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("and an enemy that then moves is not walked after"),
		Rig.Controller->AttackWalksOrderedForTest() - WalksBefore, 0);
	return true;
}

/**
 * A FOLLOWED ENEMY THAT DIES IS NOT WALKED AFTER. The owner, 2026-12-09: a click on an enemy follows it until the
 * swing, and the creature's death ends that too. A dead creature's body stays in the world while its death clip runs,
 * so it is still an actor the follow could aim at; `UCataclysmSkillEffects::IsDead` is what ends it. THE CONTROL, first:
 * alive and 10 m away, the frame after the release orders a walk toward it. THE CASE: marked dead and moved, the next
 * frame orders no walk and the click's target is gone.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachFollowEndsOnDeathTest,
	"Cataclysm.BasicReach.AFollowedEnemyThatDiesIsNotWalkedAfter")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Dagger"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Dagger"), Row, Basic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Enemy = ReachEnemy(World, FVector(10.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 10 m away"), Enemy))
	{
		return false;
	}
	Rig.Controller->PressOnAnEnemyForTest(Enemy);
	Rig.Controller->ReleaseTheButtonForTest();

	const int32 WalksAlive = Rig.Controller->AttackWalksOrderedForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	if (!TestEqual(TEXT("CONTROL: alive, the frame after the release orders a walk toward it"),
			Rig.Controller->AttackWalksOrderedForTest() - WalksAlive, 1))
	{
		return false;
	}

	UCataclysmSkillEffects::MarkDead(Enemy);
	if (!TestTrue(TEXT("set-up: the enemy is marked dead and its body is still in the world"),
			UCataclysmSkillEffects::IsDead(Enemy) && IsValid(Enemy)))
	{
		return false;
	}
	Enemy->SetActorLocation(FVector(8.0f * M, 6.0f * M, 0.0f));
	const int32 WalksDead = Rig.Controller->AttackWalksOrderedForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("dead, the next frame orders no walk toward its body"),
		Rig.Controller->AttackWalksOrderedForTest() - WalksDead, 0);
	TestNull(TEXT("and the click's target is gone"), Rig.Controller->PendingAttackForTest());
	return true;
}

// ==========================================================================
// A press that is not on an enemy. Issue #2949
// ==========================================================================

/**
 * A PRESS BESIDE AN ENEMY IS A PRESS ON IT. The owner, 2026-11-26: "it's too strict with where the mouse cursor has to
 * be". The cursor is given by hand on the floor beside the creatures, never on one. MEASURED FROM THE BODY'S EDGE, so
 * every place below is stated from it: 90 cm from the first creature's body is a press on it, and 110 cm is not. Of two
 * whose bodies are both within the margin, the nearer. A hidden creature is not one, and nor is any with the cursor on
 * the name of a drop.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachPressBesideTest,
	"Cataclysm.BasicReach.APressBesideAnEnemyCountsAsAPressOnTheNearestOne")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
	{
		return false;
	}
	const FVector FirstAt(5.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* First = ReachEnemy(World, FirstAt);
	if (!TestNotNull(TEXT("set-up: an enemy 5 m away, inside the wand's range"), First))
	{
		return false;
	}
	const float Body = UCataclysmTargeting::BodyRadiusOf(First);
	const float Margin = ACataclysmPlayerController::PressBesideAnEnemyCm;
	const auto BesideTheFirst = [&FirstAt, Body](float FromItsBodyCm)
	{
		return FirstAt + FVector(0.0f, Body + FromItsBodyCm, 0.0f);
	};
	if (!TestTrue(*FString::Printf(TEXT("set-up: the enemy has a body, %.1f cm, and the margin, %.1f cm, lies between 90 "
									   "and 110"), Body, Margin),
			Body > 1.0f && Margin > 90.0f && Margin < 110.0f))
	{
		return false;
	}

	// THE CONTROL, READ FIRST: 110 cm from its body is open ground.
	const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
	Rig.Controller->PointCursorForTest(nullptr, BesideTheFirst(110.0f));
	Rig.Controller->PressOnTheWorldForTest();
	TestNull(TEXT("control: a press 110 cm from an enemy's body is a press on no enemy"),
		Rig.Controller->PendingAttackForTest());

	// ON A NAME, 90 CM FROM IT: the name is what was pointed at.
	Rig.Controller->PointCursorForTest(nullptr, BesideTheFirst(90.0f), /*bOnAName=*/true);
	Rig.Controller->PressOnTheWorldForTest();
	TestNull(TEXT("a press on a drop's name 90 cm from an enemy's body is a press on no enemy"),
		Rig.Controller->PendingAttackForTest());
	TestEqual(TEXT("and neither press started a swing"), Rig.Controller->LastSwingSecondsForTest(), NeverSwung, 0.0001f);

	// THE CASE.
	Rig.Controller->PointCursorForTest(nullptr, BesideTheFirst(90.0f));
	Rig.Controller->PressOnTheWorldForTest();
	TestTrue(TEXT("a press 90 cm from an enemy's body is a press on that enemy"),
		Rig.Controller->PendingAttackForTest() == First);
	TestTrue(TEXT("and swings at it, 5 m away"), Rig.Controller->LastSwingSecondsForTest() > NeverSwung);
	Rig.Controller->ReleaseTheButtonForTest();

	// A SECOND ENEMY WITH A METRE AND A HALF BETWEEN THE TWO BODIES, so a point between them can be within both margins.
	ACataclysmEnemyCharacter* Second = ReachEnemy(World, FirstAt + FVector(0.0f, 2.0f * Body + 150.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a second enemy"), Second)
		|| !TestEqual(TEXT("set-up: with the first one's body"), UCataclysmTargeting::BodyRadiusOf(Second), Body, 0.1f))
	{
		return false;
	}
	Rig.Controller->PointCursorForTest(nullptr, BesideTheFirst(60.0f));
	Rig.Controller->PressOnTheWorldForTest();
	TestTrue(TEXT("60 cm from the first and 90 from the second, the press is on the first"),
		Rig.Controller->PendingAttackForTest() == First);
	Rig.Controller->PointCursorForTest(nullptr, BesideTheFirst(90.0f));
	Rig.Controller->PressOnTheWorldForTest();
	TestTrue(TEXT("90 cm from the first and 60 from the second, the press is on the second"),
		Rig.Controller->PendingAttackForTest() == Second);

	// HIDDEN BY THE VISION SYSTEM, IT CANNOT BE CLICKED: 110 cm from the first and 40 from the hidden one.
	Second->SetActorHiddenInGame(true);
	Rig.Controller->PointCursorForTest(nullptr, BesideTheFirst(110.0f));
	Rig.Controller->PressOnTheWorldForTest();
	TestNull(TEXT("a press beside an enemy the player cannot see is a press on no enemy"),
		Rig.Controller->PendingAttackForTest());
	return true;
}

/**
 * UNDER KEYBOARD MOVEMENT A PRESS ON OPEN GROUND ATTACKS TOWARD THE CURSOR, AND HOLDING KEEPS ATTACKING. The owner,
 * 2026-11-26: "you can't really run and gun because it just doesn't fire". THE CASE: a wand player facing +X, the cursor
 * on the floor 5 m along +Y, an enemy 7 m along +Y, more than the margin past it, and one 5 m along the facing. The bolt
 * goes the cursor's way and flies on past it, so the first is struck and the second is not. THEN A SECOND PLAYER, 50 m
 * from the first, holds the button (`FReachRig` says why it is another one). No enemy is named and no walk is ordered. The
 * interval refuses a second swing at once, and allows one after it while the button is held. After the release nothing
 * swings.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachOpenGroundTest,
	"Cataclysm.BasicReach.UnderKeyboardMovementAPressOnOpenGroundAttacksTowardTheCursorWhileHeld")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
	{
		return false;
	}
	const FVector There(0.0f, 50.0f * M, 0.0f);
	FReachRig Aiming(World, There, TEXT("Wand"), /*bAimsAtItsCursor=*/true);
	FCataclysmWeaponSkill AimingRow;
	UCataclysmSkillTemplate* AimingBasic = nullptr;
	if (!Aiming.IsUsable(*this, TEXT("Wand"), AimingRow, AimingBasic))
	{
		return false;
	}
	UInputMappingContext* Keyboard = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement"));
	Rig.Controller->UseControlSchemeForTest(Keyboard);
	Aiming.Controller->UseControlSchemeForTest(Keyboard);
	ACataclysmEnemyCharacter* PastTheCursor = ReachEnemy(World, There + FVector(0.0f, 7.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AlongTheFacing = ReachEnemy(World, There + FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two enemies"), PastTheCursor && AlongTheFacing)
		|| !TestFalse(TEXT("set-up: under this scheme the left button does not move the character (the asset is made by "
						   "tools/generate_input_assets.py)"), Rig.Controller->LeftButtonAlsoMovesForTest())
		|| !TestTrue(*FString::Printf(TEXT("set-up: the wand's range, %.1f cm, is past 7 m"), Row.Params.RangeCm),
			   Row.Params.RangeCm > 7.0f * M))
	{
		return false;
	}

	// WHERE THE BOLT GOES.
	TSet<const ACataclysmProjectile*> Done;
	Aiming.Controller->PointCursorForTest(nullptr, There + FVector(0.0f, 5.0f * M, 0.0f));
	Aiming.Controller->PressOnTheWorldForTest();
	Aiming.Controller->ReleaseTheButtonForTest();
	const bool bAimedSwingConnected = ReachFinishTheSwing(World, AimingBasic);
	ReachLandEveryProjectile(World, Done);
	Aiming.RemoveTheBasicAttack();
	TestTrue(TEXT("set-up: the aimed swing connected once the clock was moved on"), bAimedSwingConnected);
	TestTrue(*FString::Printf(TEXT("its bolt went the cursor's way and on past it: %.1f of 50000 left"),
							  ReachHealthOf(PastTheCursor)),
		ReachHealthOf(PastTheCursor) < 50000.0f);
	TestEqual(TEXT("and not along the facing"), ReachHealthOf(AlongTheFacing), 50000.0f, 0.001f);

	// WHILE IT IS HELD.
	const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
	const int32 WalksBefore = Rig.Controller->AttackWalksOrderedForTest();
	Rig.Controller->PointCursorForTest(nullptr, FVector(0.0f, 5.0f * M, 0.0f));
	Rig.Controller->PressOnTheWorldForTest();
	const float FirstSwing = Rig.Controller->LastSwingSecondsForTest();
	if (!TestTrue(TEXT("a press on open ground starts a swing"), FirstSwing > NeverSwung))
	{
		return false;
	}
	TestNull(TEXT("which names no enemy"), Rig.Controller->PendingAttackForTest());
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("and is not followed by another before the weapon's interval has passed"),
		Rig.Controller->LastSwingSecondsForTest(), FirstSwing, 0.0001f);

	if (!TestTrue(TEXT("set-up: the swing connected once the clock was moved on"), ReachFinishTheSwing(World, Basic)))
	{
		return false;
	}
	ReachLandEveryProjectile(World, Done);

	// STILL HELD, ONE INTERVAL AND A LITTLE LATER.
	const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Rig.System);
	CataclysmTestWorld::RunClock(World, Interval + 0.1f);
	Rig.Controller->UpdatePendingAttackForTest();
	const float SecondSwing = Rig.Controller->LastSwingSecondsForTest();
	TestTrue(TEXT("held, the next frame after the interval swings again"), SecondSwing > FirstSwing);
	TestEqual(TEXT("and no walk was ordered by any of it"), Rig.Controller->AttackWalksOrderedForTest(), WalksBefore);

	// RELEASED. The second swing is finished first: until its shot has left the hand nothing could swing, whether the button
	// were let go of or not. Its bolt is landed too, though no swing waits for one (ruled 2026-12-21).
	Rig.Controller->ReleaseTheButtonForTest();
	ReachFinishTheSwing(World, Basic);
	ReachLandEveryProjectile(World, Done);
	CataclysmTestWorld::RunClock(World, Interval + 0.1f);
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("released, nothing swings"), Rig.Controller->LastSwingSecondsForTest(), SecondSwing, 0.0001f);

	// AND A PRESS ON A DROP'S NAME IS A PICK-UP, not an attack.
	Rig.Controller->PointCursorForTest(nullptr, FVector(0.0f, 5.0f * M, 0.0f), /*bOnAName=*/true);
	Rig.Controller->PressOnTheWorldForTest();
	TestEqual(TEXT("a press on a drop's name starts no swing"), Rig.Controller->LastSwingSecondsForTest(), SecondSwing,
		0.0001f);
	return true;
}

/**
 * UNDER MOUSE MOVEMENT A PRESS ON OPEN GROUND ATTACKS ONLY WITH THE STAND-STILL KEY HELD, because without it the press is
 * a walk. Issue #2949. THE WALK ITSELF IS NOT DRIVEN: its destination is traced under a cursor a test world does not
 * have. THE CONTROL, FIRST: without the key the press swings nothing. With it, it does; and letting go of the key while
 * the button is held does not stop the attack, which is decided at the press.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachStandStillTest,
	"Cataclysm.BasicReach.UnderMouseMovementAPressOnOpenGroundAttacksOnlyWithTheStandStillKeyHeld")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
	{
		return false;
	}
	UInputMappingContext* Mouse = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_MouseMovement.IMC_MouseMovement"));
	Rig.Controller->UseControlSchemeForTest(Mouse);
	if (!TestNotNull(TEXT("set-up: the mouse scheme's asset, made by tools/generate_input_assets.py"), Mouse)
		|| !TestTrue(TEXT("set-up: under it the left button also moves the character"),
			   Rig.Controller->LeftButtonAlsoMovesForTest()))
	{
		return false;
	}
	Rig.Controller->PointCursorForTest(nullptr, FVector(0.0f, 5.0f * M, 0.0f));

	const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
	Rig.Controller->PressOnTheWorldForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	TestEqual(TEXT("control: without the stand-still key a press on open ground starts no swing"),
		Rig.Controller->LastSwingSecondsForTest(), NeverSwung, 0.0001f);

	Rig.Controller->HoldStandStillForTest(true);
	Rig.Controller->PressOnTheWorldForTest();
	const float FirstSwing = Rig.Controller->LastSwingSecondsForTest();
	if (!TestTrue(TEXT("with it held, the press starts a swing"), FirstSwing > NeverSwung)
		|| !TestTrue(TEXT("set-up: the swing connected once the clock was moved on"), ReachFinishTheSwing(World, Basic)))
	{
		return false;
	}

	Rig.Controller->HoldStandStillForTest(false);
	// THE BOLT LANDED, since nothing here ticks one. No swing waits for it (ruled 2026-12-21).
	TSet<const ACataclysmProjectile*> Done;
	ReachLandEveryProjectile(World, Done);
	CataclysmTestWorld::RunClock(World, UCataclysmBasicAttack::SecondsBetweenSwingsFor(Rig.System) + 0.1f);
	Rig.Controller->UpdatePendingAttackForTest();
	TestTrue(TEXT("the key let go and the button still held, it swings again"),
		Rig.Controller->LastSwingSecondsForTest() > FirstSwing);
	Rig.Controller->ReleaseTheButtonForTest();
	return true;
}

/**
 * UNDER MOUSE MOVEMENT A PLAYER CAN STILL WALK BETWEEN TWO ENEMIES BY CLICKING THE GROUND BETWEEN THEM, when the gap is
 * wider than the margin on both sides. Issue #2949; asked for by the coordinating session, 2026-12-21: a margin that
 * stopped walking through a pack would be worse than the fault. Two enemies stand with 2.5 m between their bodies. A
 * press midway names neither and starts no attack, so its release is the walk it was before. THE CONTROL: 90 cm from the
 * nearer one's body the press is on it. THE WALK ITSELF IS NOT DRIVEN, for the reason the test above gives. A gap
 * narrower than twice the margin cannot be clicked into: every point of it is within the margin of one of the two.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachWalkBetweenTest,
	"Cataclysm.BasicReach.UnderMouseMovementAPressMidwayBetweenTwoEnemiesTwoAndAHalfMetresApartAttacksNeither")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
	{
		return false;
	}
	Rig.Controller->UseControlSchemeForTest(LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_MouseMovement.IMC_MouseMovement")));
	const FVector OneAt(5.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* One = ReachEnemy(World, OneAt);
	if (!TestNotNull(TEXT("set-up: an enemy"), One)
		|| !TestTrue(TEXT("set-up: under this scheme the left button also moves the character (the asset is made by "
						  "tools/generate_input_assets.py)"), Rig.Controller->LeftButtonAlsoMovesForTest()))
	{
		return false;
	}
	const float Body = UCataclysmTargeting::BodyRadiusOf(One);
	constexpr float GapCm = 250.0f;
	ACataclysmEnemyCharacter* Other = ReachEnemy(World, OneAt + FVector(0.0f, 2.0f * Body + GapCm, 0.0f));
	if (!TestNotNull(TEXT("set-up: a second enemy"), Other)
		|| !TestEqual(TEXT("set-up: with the first one's body"), UCataclysmTargeting::BodyRadiusOf(Other), Body, 0.1f))
	{
		return false;
	}

	const float NeverSwung = Rig.Controller->LastSwingSecondsForTest();
	Rig.Controller->PointCursorForTest(nullptr, OneAt + FVector(0.0f, Body + 0.5f * GapCm, 0.0f));
	Rig.Controller->PressOnTheWorldForTest();
	Rig.Controller->UpdatePendingAttackForTest();
	TestNull(TEXT("a press midway between the two is a press on neither"), Rig.Controller->PendingAttackForTest());
	TestEqual(TEXT("and starts no swing"), Rig.Controller->LastSwingSecondsForTest(), NeverSwung, 0.0001f);

	Rig.Controller->PointCursorForTest(nullptr, OneAt + FVector(0.0f, Body + 90.0f, 0.0f));
	Rig.Controller->PressOnTheWorldForTest();
	TestTrue(TEXT("control: a press 90 cm from the first one's body is a press on it"),
		Rig.Controller->PendingAttackForTest() == One);
	return true;
}

/**
 * A PRESS ON AN ENEMY OUT OF REACH ATTACKS TOWARD THE CURSOR FROM WHERE THE PLAYER IS, while a movement key steers them or
 * the stand-still key holds them, as the same press on open ground does. Issue #2949, ruled by the coordinating session on
 * 2026-12-21; until then such a press did nothing. Each frame is the controller's own, `PostProcessInput`.
 *
 * THE CONTROL, FIRST, IN EACH SCHEME: with neither key the press on an enemy 15 m away, past the wand's range, starts no
 * swing and its frame orders the walk, and so does the next frame once it is let go of. THE CASE: with the key, that frame
 * swings and orders no walk, and so does the one after the weapon's interval. THE ENEMY PRESSED ON IS STILL THE TARGET ONCE
 * IT IS IN REACH: stood 5 m along +Y, while a swing that names no enemy goes along +X here, the next swing strikes it.
 * A CLICK LET GO OF WITH THE STAND-STILL KEY HELD orders no walk when that key is let go of.
 *
 * THEN WHERE SUCH A SWING GOES, by a player whose skill can ask the cursor (`FReachRig` says why it is another one): the
 * cursor on an enemy 12 m along +Y, one 5 m along +Y and one 5 m along the facing. The bolt strikes the one on the
 * cursor's way.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachFromWhereTheyAreTest,
	"Cataclysm.BasicReach.APressOnAnEnemyOutOfReachAttacksTowardTheCursorWhileAKeySteersOrTheStandStillKeyIsHeld")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	UInputMappingContext* Keyboard = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement"));
	UInputMappingContext* Mouse = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_MouseMovement.IMC_MouseMovement"));
	constexpr float FrameSeconds = 1.0f / 60.0f;
	TSet<const ACataclysmProjectile*> Done;

	for (const bool bSteers : {true, false})
	{
		const FString Which = bSteers ? TEXT("a movement key held") : TEXT("the stand-still key held");
		const FVector Home(bSteers ? 0.0f : 60.0f * M, 0.0f, 0.0f);
		FReachRig Rig(World, Home, TEXT("Wand"));
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
		{
			return false;
		}
		Rig.Controller->UseControlSchemeForTest(bSteers ? Keyboard : Mouse);
		const FVector OutOfReach = Home + FVector(0.0f, 15.0f * M, 0.0f);
		ACataclysmEnemyCharacter* Enemy = ReachEnemy(World, OutOfReach);
		if (!TestNotNull(*(Which + TEXT(": set-up: an enemy")), Enemy)
			|| !TestEqual(*(Which + TEXT(": set-up: whether the left button also moves the character (the assets are made by "
										 "tools/generate_input_assets.py)")),
						  Rig.Controller->LeftButtonAlsoMovesForTest(), !bSteers)
			|| !TestTrue(*FString::Printf(TEXT("set-up: the wand's range, %.1f cm, lies between 5 m and 15 m"),
										  Row.Params.RangeCm),
				   Row.Params.RangeCm > 5.5f * M && Row.Params.RangeCm < 14.0f * M))
		{
			return false;
		}
		// THE ENEMY DOES NOT THINK: its AI would walk and swing while the clock is moved on.
		Enemy->DetachFromControllerPendingDestroy();
		const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Rig.System);
		const auto LastSwing = [&Rig] { return Rig.Controller->LastSwingSecondsForTest(); };
		const auto WalksOrdered = [&Rig] { return Rig.Controller->AttackWalksOrderedForTest(); };
		const auto WaitForTheWeapon = [World, Basic, Interval, &Done]
		{
			ReachFinishTheSwing(World, Basic);
			ReachLandEveryProjectile(World, Done);
			CataclysmTestWorld::RunClock(World, Interval + 0.1f);
		};
		const auto FrameWithTheKey = [&Rig, &FrameSeconds, bSteers]
		{
			if (bSteers)
			{
				Rig.Controller->SteerByAKeyForTest();
			}
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		};

		// THE CONTROL: neither key.
		const float NeverSwung = LastSwing();
		int32 Walks = WalksOrdered();
		Rig.Controller->PointCursorForTest(Enemy, Enemy->GetActorLocation());
		Rig.Controller->PressOnTheWorldForTest();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		TestEqual(*(Which + TEXT(": control: without it the press starts no swing")), LastSwing(), NeverSwung, 0.0001f);
		TestEqual(*(Which + TEXT(": control: and its frame orders the walk")), WalksOrdered() - Walks, 1);
		Rig.Controller->ReleaseTheButtonForTest();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		TestEqual(*(Which + TEXT(": control: let go of, the next frame orders it again")), WalksOrdered() - Walks, 2);

		// THE CASE.
		Rig.Controller->HoldStandStillForTest(!bSteers);
		Walks = WalksOrdered();
		Rig.Controller->PressOnTheWorldForTest();
		FrameWithTheKey();
		const float First = LastSwing();
		if (!TestTrue(*(Which + TEXT(": THE FRAME OF THE PRESS SWINGS")), First > NeverSwung))
		{
			return false;
		}
		TestTrue(*(Which + TEXT(": the enemy pressed on stays the target")), Rig.Controller->PendingAttackForTest() == Enemy);
		WaitForTheWeapon();
		FrameWithTheKey();
		const float Second = LastSwing();
		TestTrue(*(Which + TEXT(": held, the frame after the interval swings again")), Second > First);
		TestEqual(*(Which + TEXT(": and no walk was ordered")), WalksOrdered(), Walks);
		WaitForTheWeapon();
		TestEqual(*(Which + TEXT(": set-up: neither swing reached the enemy 15 m away")), ReachHealthOf(Enemy), 50000.0f,
			0.001f);

		// IN REACH IT IS WHAT IS SWUNG AT, as before.
		Enemy->SetActorLocation(Home + FVector(0.0f, 5.0f * M, 0.0f));
		FrameWithTheKey();
		TestTrue(*(Which + TEXT(": the enemy come into reach, the next frame swings")), LastSwing() > Second);
		WaitForTheWeapon();
		TestTrue(*FString::Printf(TEXT("%s: AT THAT ENEMY, 90 degrees off the facing: %.1f of 50000 left"), *Which,
								  ReachHealthOf(Enemy)),
			ReachHealthOf(Enemy) < 50000.0f);
		Rig.Controller->ReleaseTheButtonForTest();
		Rig.Controller->HoldStandStillForTest(false);

		// A CLICK LET GO OF WITH THE STAND-STILL KEY HELD. The control above is the click without it.
		if (!bSteers)
		{
			Enemy->SetActorLocation(OutOfReach);
			Rig.Controller->HoldStandStillForTest(true);
			Rig.Controller->PointCursorForTest(Enemy, OutOfReach);
			Rig.Controller->PressOnTheWorldForTest();
			Rig.Controller->ReleaseTheButtonForTest();
			Rig.Controller->HoldStandStillForTest(false);
			Walks = WalksOrdered();
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
			TestEqual(*(Which + TEXT(": a click let go of with it held orders no walk once the key is let go of")),
				WalksOrdered(), Walks);
		}
	}

	// WHERE SUCH A SWING GOES.
	const FVector There(120.0f * M, 0.0f, 0.0f);
	FReachRig Aiming(World, There, TEXT("Wand"), /*bAimsAtItsCursor=*/true);
	FCataclysmWeaponSkill AimingRow;
	UCataclysmSkillTemplate* AimingBasic = nullptr;
	if (!Aiming.IsUsable(*this, TEXT("Wand"), AimingRow, AimingBasic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* PressedOn = ReachEnemy(World, There + FVector(0.0f, 15.0f * M, 0.0f));
	ACataclysmEnemyCharacter* OnTheWay = ReachEnemy(World, There + FVector(0.0f, 5.0f * M, 0.0f));
	ACataclysmEnemyCharacter* AlongTheFacing = ReachEnemy(World, There + FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: three enemies"), PressedOn && OnTheWay && AlongTheFacing))
	{
		return false;
	}
	Aiming.Controller->UseControlSchemeForTest(Mouse);
	Aiming.Controller->HoldStandStillForTest(true);
	Aiming.Controller->PointCursorForTest(PressedOn, PressedOn->GetActorLocation());
	Aiming.Controller->PressOnTheWorldForTest();
	Aiming.Controller->UpdatePendingAttackForTest();
	Aiming.Controller->ReleaseTheButtonForTest();
	const bool bAimedSwingConnected = ReachFinishTheSwing(World, AimingBasic);
	ReachLandEveryProjectile(World, Done);
	Aiming.RemoveTheBasicAttack();
	TestTrue(TEXT("set-up: the aimed swing connected once the clock was moved on"), bAimedSwingConnected);
	TestTrue(*FString::Printf(TEXT("ITS BOLT WENT THE CURSOR'S WAY: %.1f of 50000 left to the enemy on it"),
							  ReachHealthOf(OnTheWay)),
		ReachHealthOf(OnTheWay) < 50000.0f);
	TestEqual(TEXT("and not along the facing"), ReachHealthOf(AlongTheFacing), 50000.0f, 0.001f);
	return true;
}

/**
 * A PLAYER WHO CANNOT WALK ATTACKS AN ENEMY OUT OF REACH FROM WHERE THEY STAND, TOWARD THAT ENEMY. Ruled by the
 * coordinating session on 2026-12-21; until then no walk into reach was ordered for them and nothing else was done, so the
 * press did nothing. Each frame is the controller's own, `PostProcessInput`, under mouse movement.
 *
 * TWICE, each with its own player, whose skill can ask the cursor (`FReachRig` says why such a one swings only once):
 * PINNED, and ROOTED BY THEIR OWN SKILL, with the line `cannot_walk` that War's Fortify and Fortress lay while they run.
 *
 * THE CONTROL, FIRST: before either, the press on an enemy 15 m away, past the wand's range, starts no swing and its frame
 * orders the walk. THE CASE: rooted, the enemy pressed on and the cursor moved off it before the frame, that frame swings
 * and orders no walk. The bolt strikes an enemy 5 m along the way to the one pressed on, and not one 5 m along the cursor's
 * new way, which is the facing. THE MOMENT THEY MAY WALK AGAIN, the button still down, the next frame orders the walk.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmRootedPressTest,
	"Cataclysm.RootedPress.APlayerWhoCannotWalkAttacksAnEnemyOutOfReachFromWhereTheyStand")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	UInputMappingContext* Mouse = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_MouseMovement.IMC_MouseMovement"));
	constexpr float FrameSeconds = 1.0f / 60.0f;
	TSet<const ACataclysmProjectile*> Done;

	for (const bool bPinned : {true, false})
	{
		const FString Which = bPinned ? TEXT("pinned") : TEXT("rooted by their own skill");
		const FVector Home(bPinned ? 0.0f : 60.0f * M, 0.0f, 0.0f);
		FReachRig Rig(World, Home, TEXT("Wand"), /*bAimsAtItsCursor=*/true);
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
		{
			return false;
		}
		Rig.Controller->UseControlSchemeForTest(Mouse);
		ACataclysmEnemyCharacter* PressedOn = ReachEnemy(World, Home + FVector(0.0f, 15.0f * M, 0.0f));
		ACataclysmEnemyCharacter* OnTheWay = ReachEnemy(World, Home + FVector(0.0f, 5.0f * M, 0.0f));
		ACataclysmEnemyCharacter* AlongTheFacing = ReachEnemy(World, Home + FVector(5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(*(Which + TEXT(": set-up: three enemies")), PressedOn && OnTheWay && AlongTheFacing)
			|| !TestTrue(*FString::Printf(TEXT("set-up: the wand's range, %.1f cm, lies between 5 m and 15 m"),
										  Row.Params.RangeCm),
				   Row.Params.RangeCm > 5.5f * M && Row.Params.RangeCm < 14.0f * M))
		{
			return false;
		}
		// THEY DO NOT THINK: their AI would walk and swing while the clock is moved on.
		for (ACataclysmEnemyCharacter* Each : {PressedOn, OnTheWay, AlongTheFacing})
		{
			Each->DetachFromControllerPendingDestroy();
		}
		const auto LastSwing = [&Rig] { return Rig.Controller->LastSwingSecondsForTest(); };
		const auto WalksOrdered = [&Rig] { return Rig.Controller->AttackWalksOrderedForTest(); };
		const auto CannotWalk = [&Rig]
		{
			return UCataclysmSkillEffects::IsPinned(Rig.Player) || UCataclysmSkillEffects::CannotWalkByARow(Rig.Player);
		};

		// THE CONTROL: a player who may walk.
		const float NeverSwung = LastSwing();
		TestFalse(*(Which + TEXT(": control: before it the player may walk")), CannotWalk());
		int32 Walks = WalksOrdered();
		Rig.Controller->PointCursorForTest(PressedOn, PressedOn->GetActorLocation());
		Rig.Controller->PressOnTheWorldForTest();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		TestEqual(*(Which + TEXT(": control: then the press starts no swing")), LastSwing(), NeverSwung, 0.0001f);
		TestEqual(*(Which + TEXT(": control: and its frame orders the walk")), WalksOrdered() - Walks, 1);
		Rig.Controller->ReleaseTheButtonForTest();

		// ROOTED. Laying the line writes the player's stat line again, so the weapon damage is given a second time.
		int32 Line = 0;
		if (bPinned)
		{
			UCataclysmSkillEffects::ApplyPin(PressedOn, Rig.Player, /*DurationSeconds=*/60.0f);
		}
		else
		{
			FCataclysmStatModifier Rooted;
			Rooted.Bucket = ECataclysmStatBucket::Flat;
			Rooted.Source = ECataclysmModifierSource::SkillBuff;
			Rooted.Value = 1.0f;
			Line = Rig.System->AddSkillBuffStatLine(FName(UCataclysmSkillEffects::CannotWalkStat), Rooted);
			Rig.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}
		if (!TestTrue(*(Which + TEXT(": set-up: the player cannot walk")), CannotWalk()))
		{
			return false;
		}

		// THE CASE.
		Walks = WalksOrdered();
		Rig.Controller->PressOnTheWorldForTest();
		Rig.Controller->PointCursorForTest(nullptr, Home + FVector(5.0f * M, 0.0f, 0.0f));
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		TestTrue(*(Which + TEXT(": THE FRAME OF THE PRESS SWINGS")), LastSwing() > NeverSwung);
		TestEqual(*(Which + TEXT(": and orders no walk")), WalksOrdered(), Walks);
		TestTrue(*(Which + TEXT(": the enemy pressed on stays the target")),
			Rig.Controller->PendingAttackForTest() == PressedOn);
		const bool bConnected = ReachFinishTheSwing(World, Basic);
		ReachLandEveryProjectile(World, Done);
		TestTrue(*(Which + TEXT(": set-up: the swing connected once the clock was moved on")), bConnected);
		AddInfo(FString::Printf(TEXT("ROOTED PRESS, %s: %.1f of 50000 left to the enemy on the way to the one pressed on, "
									 "%.1f to the one the cursor's way"), *Which, ReachHealthOf(OnTheWay),
								ReachHealthOf(AlongTheFacing)));
		TestTrue(*(Which + TEXT(": ITS BOLT WENT TOWARD THE ENEMY PRESSED ON")), ReachHealthOf(OnTheWay) < 50000.0f);
		TestEqual(*(Which + TEXT(": and not the way the cursor points now")), ReachHealthOf(AlongTheFacing), 50000.0f, 0.001f);

		// AND THE WALK BEGINS ONCE THEY MAY WALK, the button still down.
		if (bPinned)
		{
			UCataclysmSkillEffects::ReleasePin(Rig.Player);
		}
		else
		{
			Rig.System->RemoveSkillBuffStatLine(Line);
		}
		TestFalse(*(Which + TEXT(": set-up: the player may walk again")), CannotWalk());
		Walks = WalksOrdered();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		TestEqual(*(Which + TEXT(": THE NEXT FRAME ORDERS THE WALK")), WalksOrdered() - Walks, 1);

		Rig.Controller->ReleaseTheButtonForTest();
		Rig.RemoveTheBasicAttack();
	}
	return true;
}

/**
 * AN ATTACK HELD ON AN ENEMY THAT DIES GOES ON TOWARD THE CURSOR WHERE A PRESS ON OPEN GROUND ATTACKS: under keyboard
 * movement, and under mouse movement while the stand-still key is held. Under mouse movement without it the attack ends, so
 * that the character does not set off by itself. Issue #2949, ruled by the coordinating session on 2026-12-21, because an
 * attack held on open ground goes on.
 *
 * EACH CASE HAS A PLAYER OF ITS OWN with a wand, an enemy 5 m along +Y, which is pressed on, and another 7 m along +Y
 * behind it, inside the range. THE CONTROL, IN EACH: while the first lives, the frame after the interval swings again.
 * Then the first dies, or is gone from the world. Where the attack goes on, the next frame swings, naming no enemy and
 * ordering no walk, and the bolt flies on past the body to the second. It is a press on open ground from then on: letting
 * go of the stand-still key does not stop it, and the button's release does. Where it ends, nothing swings, and holding the
 * stand-still key afterwards does not start it again. A button let go of before the death attacks nothing after it. And in
 * every case the next press, on the second enemy, attacks.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachItsEnemyDiesTest,
	"Cataclysm.BasicReach.AnAttackHeldOnAnEnemyGoesOnTowardTheCursorAfterItsDeathWhereAPressOnOpenGroundAttacks")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	UInputMappingContext* Keyboard = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement"));
	UInputMappingContext* Mouse = LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_MouseMovement.IMC_MouseMovement"));
	constexpr float FrameSeconds = 1.0f / 60.0f;
	TSet<const ACataclysmProjectile*> Done;

	struct FCase
	{
		const TCHAR* Which;
		bool bKeyboard;
		bool bStandsStill;
		bool bLetGoBefore;
		bool bGoneAndNotOnlyDead;
		bool bGoesOn;
	};
	const FCase Cases[] = {
		{TEXT("keyboard movement"), true, false, false, false, true},
		{TEXT("keyboard movement, the enemy gone from the world"), true, false, false, true, true},
		{TEXT("mouse movement, the stand-still key held"), false, true, false, false, true},
		{TEXT("mouse movement"), false, false, false, false, false},
		{TEXT("keyboard movement, the button let go of before"), true, false, true, false, false},
	};
	float Along = 0.0f;
	for (const FCase& Case : Cases)
	{
		const FString Which = Case.Which;
		const FVector Home(Along, 0.0f, 0.0f);
		Along += 60.0f * M;
		FReachRig Rig(World, Home, TEXT("Wand"));
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
		{
			return false;
		}
		Rig.Controller->UseControlSchemeForTest(Case.bKeyboard ? Keyboard : Mouse);
		ACataclysmEnemyCharacter* First = ReachEnemy(World, Home + FVector(0.0f, 5.0f * M, 0.0f));
		ACataclysmEnemyCharacter* Behind = ReachEnemy(World, Home + FVector(0.0f, 7.0f * M, 0.0f));
		if (!TestTrue(*(Which + TEXT(": set-up: two enemies")), First && Behind)
			|| !TestEqual(*(Which + TEXT(": set-up: whether the left button also moves the character")),
						  Rig.Controller->LeftButtonAlsoMovesForTest(), !Case.bKeyboard))
		{
			return false;
		}
		// NEITHER THINKS: its AI would walk and swing while the clock is moved on.
		First->DetachFromControllerPendingDestroy();
		Behind->DetachFromControllerPendingDestroy();
		const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Rig.System);
		const auto LastSwing = [&Rig] { return Rig.Controller->LastSwingSecondsForTest(); };
		const auto WaitForTheWeapon = [World, Basic, Interval, &Done]
		{
			ReachFinishTheSwing(World, Basic);
			ReachLandEveryProjectile(World, Done);
			CataclysmTestWorld::RunClock(World, Interval + 0.1f);
		};

		// THE CONTROL: the attack on a living enemy.
		const float NeverSwung = LastSwing();
		Rig.Controller->HoldStandStillForTest(Case.bStandsStill);
		Rig.Controller->PointCursorForTest(First, First->GetActorLocation());
		Rig.Controller->PressOnTheWorldForTest();
		const float AtThePress = LastSwing();
		if (Case.bLetGoBefore)
		{
			Rig.Controller->ReleaseTheButtonForTest();
		}
		WaitForTheWeapon();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		const float WhileItLived = LastSwing();
		if (!TestTrue(*(Which + TEXT(": the press starts a swing")), AtThePress > NeverSwung)
			|| !TestTrue(*(Which + TEXT(": control: while the enemy lives, the frame after the interval swings again")),
						 WhileItLived > AtThePress))
		{
			return false;
		}
		WaitForTheWeapon();

		// ITS DEATH.
		if (Case.bGoneAndNotOnlyDead)
		{
			First->Destroy();
		}
		else
		{
			UCataclysmSkillEffects::MarkDead(First);
		}
		const float BehindBefore = ReachHealthOf(Behind);
		const int32 Walks = Rig.Controller->AttackWalksOrderedForTest();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		const float AfterItsDeath = LastSwing();
		TestNull(*(Which + TEXT(": no enemy is the target any more")), Rig.Controller->PendingAttackForTest());
		TestEqual(*(Which + TEXT(": and no walk is ordered")), Rig.Controller->AttackWalksOrderedForTest(), Walks);
		if (Case.bGoesOn)
		{
			TestTrue(*(Which + TEXT(": THE ATTACK GOES ON")), AfterItsDeath > WhileItLived);
			WaitForTheWeapon();
			TestTrue(*FString::Printf(TEXT("%s: and its bolt flies on to the enemy behind: %.1f left of %.1f"), *Which,
									  ReachHealthOf(Behind), BehindBefore),
				ReachHealthOf(Behind) < BehindBefore);
			Rig.Controller->HoldStandStillForTest(false);
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
			const float WhileHeld = LastSwing();
			TestTrue(*(Which + TEXT(": still held, the frame after the interval swings again")), WhileHeld > AfterItsDeath);
			Rig.Controller->ReleaseTheButtonForTest();
			WaitForTheWeapon();
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
			TestEqual(*(Which + TEXT(": and the button's release ends it")), LastSwing(), WhileHeld, 0.0001f);
		}
		else
		{
			TestEqual(*(Which + TEXT(": THE ATTACK ENDS")), AfterItsDeath, WhileItLived, 0.0001f);
			Rig.Controller->HoldStandStillForTest(true);
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
			TestEqual(*(Which + TEXT(": and holding the stand-still key does not start it again")), LastSwing(),
				WhileItLived, 0.0001f);
			Rig.Controller->HoldStandStillForTest(false);
			TestEqual(*(Which + TEXT(": the enemy behind took nothing")), ReachHealthOf(Behind), BehindBefore, 0.001f);
		}

		// THE NEXT PRESS IS A NEW ATTACK.
		const float BeforeTheNext = LastSwing();
		Rig.Controller->PointCursorForTest(Behind, Behind->GetActorLocation());
		Rig.Controller->PressOnTheWorldForTest();
		TestTrue(*(Which + TEXT(": the next press attacks")), LastSwing() > BeforeTheNext);
		Rig.Controller->ReleaseTheButtonForTest();
	}
	return true;
}

/**
 * AN ATTACK HELD WITH THE LEFT BUTTON ENDS WHEN A MENU SCREEN OPENS, WHEN THE GAME PAUSES AND WHEN THE PLAYER DIES, whether
 * it was pressed on open ground or on an enemy. Issue #2949, asked for by the coordinating session on 2026-12-21. Each is
 * driven through the controller's own frame, `PostProcessInput`. THE CONTROL, IN EACH: held, with none of the three, the
 * frame after the interval swings. Then the interval passes, one of them happens for one frame, and neither that frame nor
 * one an interval later swings. And the next press attacks again.
 *
 * A PAUSE TWICE. The engine reports a held button's action completed on the first paused frame, before the controller's
 * own frame, so the release is sent first here, with the world paused; `Cataclysm.Pause.
 * APauseEndsAnAttackHeldOnAnEnemyAndNotTheOrderOfAClick` sends real keys. And once with nothing reported, which is what the
 * paused frame's own call is for.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachHeldAttackEndsTest,
	"Cataclysm.BasicReach.AHeldAttackEndsWhenAScreenOpensWhenTheGamePausesAndWhenThePlayerDies")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
	{
		return false;
	}
	Rig.Controller->UseControlSchemeForTest(LoadObject<UInputMappingContext>(
		nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement")));
	ACataclysmEnemyCharacter* Enemy = ReachEnemy(World, FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 5 m away"), Enemy)
		|| !TestFalse(TEXT("set-up: under this scheme the left button does not move the character (the asset is made by "
						   "tools/generate_input_assets.py)"), Rig.Controller->LeftButtonAlsoMovesForTest()))
	{
		return false;
	}

	constexpr float FrameSeconds = 1.0f / 60.0f;
	const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Rig.System);
	const auto LastSwing = [&Rig] { return Rig.Controller->LastSwingSecondsForTest(); };
	// THE BOLT LANDED TOO, since nothing here ticks one. No swing waits for it (ruled 2026-12-21).
	TSet<const ACataclysmProjectile*> Done;
	const auto WaitForTheWeapon = [World, Basic, Interval, &Done]
	{
		ReachFinishTheSwing(World, Basic);
		ReachLandEveryProjectile(World, Done);
		CataclysmTestWorld::RunClock(World, Interval + 0.1f);
	};

	enum class EEnds : uint8
	{
		AScreenOpens,
		TheGamePauses,
		TheGamePausesUnreported,
		ThePlayerDies
	};
	const TPair<EEnds, const TCHAR*> Ways[] = {
		{EEnds::AScreenOpens, TEXT("a screen opens")},
		{EEnds::TheGamePauses, TEXT("the game pauses")},
		{EEnds::TheGamePausesUnreported, TEXT("the game pauses and no release is reported")},
		{EEnds::ThePlayerDies, TEXT("the player dies")},
	};
	for (const bool bOnAnEnemy : {false, true})
	{
		for (const TPair<EEnds, const TCHAR*>& Way : Ways)
		{
			const bool bPauses = Way.Key == EEnds::TheGamePauses || Way.Key == EEnds::TheGamePausesUnreported;
			const FString Which = FString::Printf(TEXT("%s, %s"),
				bOnAnEnemy ? TEXT("held on an enemy") : TEXT("held on open ground"), Way.Value);
			if (bOnAnEnemy)
			{
				Rig.Controller->PointCursorForTest(Enemy, Enemy->GetActorLocation());
			}
			else
			{
				Rig.Controller->PointCursorForTest(nullptr, FVector(0.0f, 5.0f * M, 0.0f));
			}

			WaitForTheWeapon();
			const float BeforeThePress = LastSwing();
			Rig.Controller->PressOnTheWorldForTest();
			const float AtThePress = LastSwing();
			WaitForTheWeapon();
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
			const float Held = LastSwing();
			if (!TestTrue(*(Which + TEXT(": the press starts a swing")), AtThePress > BeforeThePress)
				|| !TestTrue(*(Which + TEXT(": control: held, the frame after the interval swings again")), Held > AtThePress))
			{
				return false;
			}

			WaitForTheWeapon();
			// BY THE WORLD'S OWN SETTINGS, because this world has no game mode to ask for a pause.
			World->GetWorldSettings()->SetPauserPlayerState(bPauses ? Rig.Controller->PlayerState.Get() : nullptr);
			if (!TestEqual(*(Which + TEXT(": set-up: whether the controller finds the game paused")),
						   Rig.Controller->IsPaused(), bPauses))
			{
				return false;
			}
			if (Way.Key == EEnds::TheGamePauses)
			{
				Rig.Controller->ReleaseTheButtonForTest();
			}
			if (Way.Key == EEnds::ThePlayerDies)
			{
				Rig.System->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
			}
			Rig.Controller->SetInventoryOpenForTest(Way.Key == EEnds::AScreenOpens);
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/bPauses);
			Rig.Controller->SetInventoryOpenForTest(false);
			World->GetWorldSettings()->SetPauserPlayerState(nullptr);
			if (Way.Key == EEnds::ThePlayerDies)
			{
				Rig.System->RemoveLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
			}
			TestEqual(*(Which + TEXT(": that frame starts no swing")), LastSwing(), Held, 0.0001f);
			TestNull(*(Which + TEXT(": and no enemy is left to attack")), Rig.Controller->PendingAttackForTest());
			WaitForTheWeapon();
			Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
			TestEqual(*(Which + TEXT(": and nor does a frame after it")), LastSwing(), Held, 0.0001f);

			// THE NEXT PRESS IS A NEW ONE, with the button's release still not seen in three of the four.
			Rig.Controller->PressOnTheWorldForTest();
			TestTrue(*(Which + TEXT(": the next press attacks")), LastSwing() > Held);
			Rig.Controller->ReleaseTheButtonForTest();
		}
	}
	return true;
}

/**
 * A CLICK ON AN ENEMY BESIDE A SCREEN THAT IS ALREADY OPEN IS STILL AN ORDER. Outside a dungeon an open screen pauses
 * nothing, and only the frame it opens on ends an attack being held. Until 2026-12-21, in issue #2949's change before it was
 * compiled, every frame with a screen open did, so the character never walked to an enemy out of reach that was clicked
 * then. The enemy is 40 m away, so the order is a walk: held, and again once the button is let go.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachOpenScreenTest,
	"Cataclysm.BasicReach.AClickOnAnEnemyBesideAScreenAlreadyOpenIsStillAnOrder")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Wand"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	if (!Rig.IsUsable(*this, TEXT("Wand"), Row, Basic))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Far = ReachEnemy(World, FVector(40.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy 40 m away"), Far))
	{
		return false;
	}

	constexpr float FrameSeconds = 1.0f / 60.0f;
	const auto WalksInAFrame = [&Rig, FrameSeconds]
	{
		const int32 Before = Rig.Controller->AttackWalksOrderedForTest();
		Rig.Controller->PostProcessInput(FrameSeconds, /*bGamePaused=*/false);
		return Rig.Controller->AttackWalksOrderedForTest() - Before;
	};
	Rig.Controller->SetInventoryOpenForTest(true);
	TestEqual(TEXT("control: the frame the screen opens on orders no walk"), WalksInAFrame(), 0);

	Rig.Controller->PointCursorForTest(Far, Far->GetActorLocation());
	Rig.Controller->PressOnTheWorldForTest();
	TestEqual(TEXT("held on the enemy with the screen open, the character walks to it"), WalksInAFrame(), 1);
	Rig.Controller->ReleaseTheButtonForTest();
	TestEqual(TEXT("and goes on once the button is let go"), WalksInAFrame(), 1);
	TestTrue(TEXT("and the enemy is still the one to attack"), Rig.Controller->PendingAttackForTest() == Far);
	return true;
}

/**
 * A PLANTED WEAPON'S ERUPTION STILL REACHES ONLY TO AN ENEMY'S CENTRE. The owner's ruling of 2026-12-09 measures a
 * strike from the player's own body to an enemy's near edge; the coordinating session ruled the same day that the
 * eruption is not one, because it starts where the weapon is planted (`UCataclysmStrikeSkill::PullTheWeaponFree`). So a
 * real player plants Buried Fire, written as `Cataclysm.Equipment.PullingAPlantedWeaponFreeEruptsWithTheWeaponsDamage...`
 * writes it, walks 10 m off, and pulls it free. THE CONTROL: an enemy whose centre is 20 cm inside the eruption's reach
 * is struck. THE CASE: an enemy on the other side whose centre is 20 cm beyond it, its near edge 28 cm inside, is not.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicReachEruptionToTheCentreTest,
	"Cataclysm.BasicReach.APlantedWeaponsEruptionStillReachesOnlyToAnEnemysCentre")
{
	using namespace CataclysmBasicReachTest;

	FReachWorld Scope;
	if (!TestNotNull(TEXT("a world"), Scope.World))
	{
		return false;
	}
	UWorld* World = Scope.World;
	FReachRig Rig(World, FVector::ZeroVector, TEXT("Dagger"));
	if (!TestNotNull(TEXT("set-up: a possessed player with an ability system"), Rig.System))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle Handle = Rig.System->GiveAbilityInSlot(
		UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Rig.Player);
	FGameplayAbilitySpec* Spec = Rig.System->FindAbilitySpecFromHandle(Handle);
	UCataclysmStrikeSkill* BuriedFire = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the skill is granted"), BuriedFire))
	{
		return false;
	}
	BuriedFire->SkillName = TEXT("Buried Fire");
	BuriedFire->Params = UCataclysmSkillShapes::ParseParams(
		TEXT("Radius=4; Angle=360; Burn=1; GroundRadius=4; GroundDuration=10; GroundPercent=10.0; MoreDamagePer=12; "
			 "ScalingSource=Second; DisarmsUntilRecalled=1"));
	if (!TestTrue(TEXT("set-up: the skill is used"), Rig.System->TryActivateAbility(Handle)))
	{
		return false;
	}
	if (!ACataclysmPlantedWeapon::HeldBy(Rig.Player))
	{
		BuriedFire->PlantTheWeapon();
	}
	const ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::HeldBy(Rig.Player);
	if (!TestNotNull(TEXT("set-up: the weapon stands in the ground"), Sword))
	{
		return false;
	}
	const FVector Where = Sword->GetActorLocation();
	const float Reach = BuriedFire->ScaledRadiusCm();
	Rig.Player->SetActorLocation(Where + FVector(0.0f, 10.0f * M, 0.0f));

	ACataclysmEnemyCharacter* Inside = ReachEnemy(World, Where + FVector(Reach - 20.0f, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Beyond = ReachEnemy(World, Where - FVector(Reach + 20.0f, 0.0f, 0.0f));
	const float Body = Beyond ? UCataclysmTargeting::BodyRadiusOf(Beyond) : 0.0f;
	if (!TestNotNull(TEXT("set-up: the enemy inside"), Inside) || !TestNotNull(TEXT("set-up: the enemy beyond"), Beyond)
		|| !TestTrue(*FString::Printf(TEXT("set-up: the eruption reaches %.0f cm, and the beyond enemy's %.0f cm body "
										  "puts its near edge inside it"), Reach, Body),
			   Reach > 100.0f && Body > 20.0f))
	{
		return false;
	}

	BuriedFire->PullTheWeaponFree();
	TestTrue(*FString::Printf(TEXT("CONTROL: the enemy whose centre is 20 cm inside the reach is struck (%.1f left)"),
							 ReachHealthOf(Inside)),
		ReachHealthOf(Inside) < 50000.0f);
	TestEqual(TEXT("the enemy whose centre is 20 cm beyond it, its near edge inside, is not"),
		ReachHealthOf(Beyond), 50000.0f, 0.01f);
	return true;
}

// ==========================================================================
// A basic attack that lands is a blow for a running buff, melee and ranged alike
// ==========================================================================

/**
 * Ruled 2026-12-23: "a basic attack that lands is a blow (a hit) for every running buff whose text says 'every blow', 'each
 * hit' or 'every enemy you strike'". FOUR PLAYERS, each with its weapon's own basic attack, clicked onto one enemy as in
 * play. Three raise Groundbreaker, which opens a fissure under every blow landed; the dagger's raises Slipstream, stands
 * behind its enemy and has just used a movement skill. THE CONTROL is the same click before the buff is raised.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmBasicAttackTellsBuffsTest,
	"Cataclysm.BasicReach.ABasicAttackThatLandsIsABlowForARunningBuff")
{
	using namespace CataclysmBasicReachTest;
	FReachWorld Made;
	UWorld* World = Made.World;
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	const auto Grant = [](const FReachRig& Rig, TSubclassOf<UCataclysmSkillTemplate> Class, ECataclysmAbilitySlot Slot,
						  const TCHAR* Name, const TCHAR* Cell, const TCHAR* Tags) -> UCataclysmSkillTemplate*
	{
		const FGameplayAbilitySpecHandle Handle = Rig.System->GiveAbilityInSlot(Class, Slot, /*Level=*/1, Rig.Player);
		const FGameplayAbilitySpec* Spec = Handle.IsValid() ? Rig.System->FindAbilitySpecFromHandle(Handle) : nullptr;
		UCataclysmSkillTemplate* Granted = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = 0.0f;
		}
		return Granted;
	};
	// BESIDE ONE PLAYER: an earlier player's fissure closes while a later one swings.
	const auto Fissures = [World](const FVector& Home)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
		{
			Count += IsValid(*It) && It->Kind == ECataclysmTerrainKind::Fissure
				&& FVector::Dist2D(It->GetActorLocation(), Home) < 20.0f * M ? 1 : 0;
		}
		return Count;
	};

	struct FLane
	{
		const TCHAR* Weapon;
		float EnemyAtM;
		bool bSlipstream;
	};
	const FLane Lanes[] = {{TEXT("Warhammer"), 1.2f, false}, {TEXT("Sword"), 1.2f, false}, {TEXT("Wand"), 5.0f, false},
						   {TEXT("Dagger"), 1.0f, true}};
	TSet<const ACataclysmProjectile*> Done;
	for (int32 Lane = 0; Lane < UE_ARRAY_COUNT(Lanes); ++Lane)
	{
		const FLane& This = Lanes[Lane];
		const FVector Home(0.0f, 100.0f * M * Lane, 0.0f);
		FReachRig Rig(World, Home, This.Weapon);
		FCataclysmWeaponSkill Row;
		UCataclysmSkillTemplate* Basic = nullptr;
		if (!Rig.IsUsable(*this, This.Weapon, Row, Basic))
		{
			return false;
		}
		// FACING AWAY, so every blow lands on its back.
		ACataclysmEnemyCharacter* Enemy = ReachEnemy(World, Home + FVector(This.EnemyAtM * M, 0.0f, 0.0f));
		UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(This.bSlipstream
			? Grant(Rig, UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, TEXT("Slipstream"),
					TEXT("Duration=8; Requires=RearHit; RefundsCooldown=Movement"), TEXT("Type.Buff, Slot.Support"))
			: Grant(Rig, UCataclysmSelfBuffSkill::StaticClass(), ECataclysmAbilitySlot::Support, TEXT("Groundbreaker"),
					TEXT("Duration=10; Terrain=Fissure; TerrainSize=2; TerrainDuration=6"), TEXT("Type.Buff, Slot.Support")));
		UCataclysmSkillTemplate* Step = This.bSlipstream
			? Grant(Rig, UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, TEXT("A step"),
					TEXT("Mode=Blink; Range=0"), TEXT("Slot.Movement"))
			: nullptr;
		if (!TestTrue(TEXT("set-up: an enemy and the buff"), Enemy && Buff && (Step || !This.bSlipstream)))
		{
			return false;
		}
		const auto ClickLands = [&]()
		{
			const float Before = ReachHealthOf(Enemy);
			CataclysmTestWorld::RunClock(World, 1.5f);
			Rig.Controller->PressOnAnEnemyForTest(Enemy);
			Rig.Controller->ReleaseTheButtonForTest();
			const bool bConnected = ReachFinishTheSwing(World, Basic);
			ReachLandEveryProjectile(World, Done);
			return bConnected && ReachHealthOf(Enemy) < Before;
		};
		const auto Heard = [&]() { return This.bSlipstream ? Buff->CooldownsReturned : Fissures(Home); };

		const int32 AtFirst = Heard();
		if (!TestTrue(*FString::Printf(TEXT("set-up: a %s's click lands"), This.Weapon), ClickLands()))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("CONTROL: a %s's basic attack with no buff running does nothing more"), This.Weapon),
				  Heard(), AtFirst);
		if ((Step && !TestTrue(TEXT("set-up: the movement skill is used"),
							   Rig.System->TryActivateAbility(Step->GetCurrentAbilitySpecHandle())))
			|| !TestTrue(TEXT("set-up: the buff goes up"), Rig.System->TryActivateAbility(Buff->GetCurrentAbilitySpecHandle()))
			|| !TestTrue(*FString::Printf(TEXT("set-up: a %s's second click lands"), This.Weapon), ClickLands()))
		{
			return false;
		}
		TestTrue(TEXT("set-up: the buff still runs"), Buff->IsActive());
		TestEqual(*FString::Printf(TEXT("A %s'S BASIC ATTACK IS A BLOW FOR THE RUNNING %s"), This.Weapon, *Buff->SkillName),
				  Heard(), AtFirst + 1);
	}
	return true;
}

/**
 * An attack held on an enemy that comes over to the player's side, as Dominion and the thrall skills bring one, ends as it
 * does on one that dies. Until 2026-12-23 it stayed the target. THE CONTROL is the same held attack before it changes sides.
 */
CATACLYSM_BASIC_REACH_TEST(FCataclysmHeldAttackOnAnAllyTest,
	"Cataclysm.BasicReach.AnAttackHeldOnAnEnemyEndsWhenItFightsForThePlayer")
{
	using namespace CataclysmBasicReachTest;
	FReachWorld Made;
	if (!TestNotNull(TEXT("a world"), Made.World))
	{
		return false;
	}
	FReachRig Rig(Made.World, FVector::ZeroVector, TEXT("Sword"));
	FCataclysmWeaponSkill Row;
	UCataclysmSkillTemplate* Basic = nullptr;
	ACataclysmEnemyCharacter* Enemy = ReachEnemy(Made.World, FVector(1.2f * M, 0.0f, 0.0f));
	if (!Rig.IsUsable(*this, TEXT("Sword"), Row, Basic) || !TestNotNull(TEXT("an enemy"), Enemy))
	{
		return false;
	}
	Rig.Controller->PressOnAnEnemyForTest(Enemy);
	Rig.Controller->UpdatePendingAttackForTest();
	TestTrue(TEXT("CONTROL: held on an enemy, it stays the target"), Rig.Controller->PendingAttackForTest() == Enemy);
	Enemy->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Rig.Controller->UpdatePendingAttackForTest();
	TestNull(TEXT("NOW ON THE PLAYER'S SIDE, IT IS NOT"), Rig.Controller->PendingAttackForTest());
	return true;
}

#undef CATACLYSM_BASIC_REACH_TEST

#endif // WITH_DEV_AUTOMATION_TESTS
