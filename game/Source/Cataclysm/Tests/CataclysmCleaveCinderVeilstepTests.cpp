// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The fifth batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-13:
 *
 * - WAR-AXE-H-7, "Your Cleaving Blow is thrown: the axe flies up to 8 metres, chops the first enemy with the same armour
 *   reduction and bleed chance, and drops beside it; until you walk over it you fight unarmed". `strike_thrown_metres`
 *   and `strike_thrown_drops_the_weapon`: `Cataclysm.ThrownCleave.`.
 * - DEM-FST-M-4, "Cinder Rush no longer moves you: you stand and send the rush ahead as a 10 meter wave of fire that
 *   knocks aside everything it passes, with 100% burn chance, and leaves the same trail". `movement_sends_a_wave`:
 *   `Cataclysm.CinderWave.`.
 * - DTH-DAG-M-6, "Veilstep steps from enemy to enemy instead: it strikes 3-4 enemies within 6 meters of each other in
 *   turn, each from behind, and leaves you behind the last". `shape_mode_flicker`, `flicker_chain_reach_metres` and
 *   `flicker_chain_steps`: `Cataclysm.VeilstepChain.`.
 *
 * EVERY TEST HAS ITS OWN WORLD and a user at the origin facing along +X, so a skill used with no player controller is
 * aimed along +X. Each skill is its Weapon Skills cell, verbatim, with its tag cell, so a line scoped as the workbook's
 * row is reaches it as the worn row will. Two users sharing a world stand 60 m apart along Y, beyond every reach here. NO
 * BLOW CRITS. A projectile is stepped a sixtieth of a second at a time; the world is ticked only where a test waits.
 */
namespace CataclysmCleaveCinderVeilstepTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Cleaving Blow, the War Axe's heavy, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* CleavingBlowCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Ailment=Bleed; "
												   "AilmentChance=30; ArmourRemoved=20; ArmourRemovedDuration=8");
	constexpr const TCHAR* CleavingBlowTags = TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, "
												   "Stat.Defense.Armor, Keyword.DoT.Bleed, Slot.Heavy");
	constexpr const TCHAR* CleavingBlowRowTags = TEXT("Item.Weapon.Axe, Element.War, Slot.Heavy");

	/** Cinder Rush, the Demonic Fist's movement, verbatim. */
	constexpr const TCHAR* CinderRushCell = TEXT("Mode=Charge; Range=10; Radius=2; Duration=1.1; Knockback=2; Burn=1; "
												 "GroundRadius=2; GroundDuration=5; GroundPercent=20.0; "
												 "Immune=CrowdControl");
	constexpr const TCHAR* CinderRushTags = TEXT("Item.Weapon.Fist, Element.Demonic, Type.Strike, Type.Melee, "
												 "Keyword.Charge, Keyword.DoT.Burn, Type.AOE.Persistent, Keyword.CC, "
												 "Slot.Movement");
	constexpr const TCHAR* CinderRushRowTags = TEXT("Item.Weapon.Fist, Element.Demonic, Slot.Movement");

	/** Veilstep, the Death Dagger's movement, verbatim. */
	constexpr const TCHAR* VeilstepCell = TEXT("Mode=Blink; Range=12; Radius=2; RearHits=1");
	constexpr const TCHAR* VeilstepTags = TEXT("Item.Weapon.Dagger, Element.Death, Type.Strike, Type.Melee, "
											   "Slot.Movement");
	constexpr const TCHAR* VeilstepRowTags = TEXT("Item.Weapon.Dagger, Element.Death, Slot.Movement");

	/** Danse Macabre, the Death Sword's ultimate, verbatim: a flicker no Veilstep row reaches. */
	constexpr const TCHAR* DanseMacabreCell = TEXT("Mode=Flicker; Range=10; Duration=4; Interval=0.33; RearHits=1; "
												   "Untargetable=1; DurationPer=0.5; ScalingSource=Kill; "
												   "MaxDuration=8; KillFervour=5");
	constexpr const TCHAR* DanseMacabreTags = TEXT("Item.Weapon.Sword, Element.Death, Type.Strike, Type.Melee, "
												   "Stat.Defense.Evasion, Stat.Resource.ClassResource, "
												   "Trigger.OnKill, Slot.Ultimate");

	/** One stat line of a row: which stat, how much, and the tag cell that scopes it. Flat. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();
			Actor->SetActorLocationAndRotation(Where, FRotator::ZeroRotator);

			AbilitySystem = NewObject<UCataclysmAbilitySystemComponent>(Actor);
			AbilitySystem->RegisterComponent();
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmVitalAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmCombatAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			AbilitySystem->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Actor));
			AbilitySystem->InitAbilityActorInfo(Actor, Actor);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Pool);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		float Lost() const
		{
			return Pool - AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
		void Carry(const TArray<FLine>& Lines) const
		{
			AbilitySystem->SetStatInputs(LinesOf(Lines));
		}

		/** `Lines` as stat inputs, each a flat row scoped by its tag cell, with no base. */
		static TMap<FName, FCataclysmStatInputs> LinesOf(const TArray<FLine>& Lines)
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
				FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
				Stat.Base = 0.0f;
				Stat.Modifiers.Add(Row);
			}
			return Inputs;
		}

		/**
		 * `Carry`, and an attack speed stat line beside them: a weapon's `WeaponRate` and `IncreasedPercent` of it, the
		 * attribute at the sum. For `Cataclysm.AttackSpeedInterval.` (attack speed's intervals, 2026-12-14).
		 */
		void CarryWithAttackSpeed(const TArray<FLine>& Lines, float WeaponRate, float IncreasedPercent) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs = LinesOf(Lines);
			FCataclysmStatInputs& Speed = Inputs.FindOrAdd(FName(TEXT("attack_speed")));
			Speed.Base = WeaponRate;
			Speed.Modifiers.Reset();
			if (IncreasedPercent != 0.0f)
			{
				FCataclysmStatModifier Increase;
				Increase.Bucket = ECataclysmStatBucket::Increased;
				Increase.Source = ECataclysmModifierSource::Enchantment;
				Increase.Value = IncreasedPercent;
				Speed.Modifiers.Add(Increase);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(),
												   WeaponRate * (1.0f + IncreasedPercent / 100.0f));
		}

		/** A skill of class `T` in `Slot`, given this cell, these tags and this name, or null. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name) const
		{
			const FGameplayAbilitySpecHandle Handle =
				AbilitySystem->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Name;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Step `Shot` at 60 a second until it says it has finished. */
	void FlyOut(ACataclysmProjectile* Shot)
	{
		for (int32 Steps = 0; Shot && Steps < 900 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}

	/**
	 * Tick the whole world for `Seconds` at 60 a second, so its clock and its timers run. `GFrameCounter` first, for the
	 * reason `CataclysmThrowAndReturnTests.cpp`'s `Wait` gives: the timer manager ticks at most once a frame number.
	 */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	/** Cleaving Blow's row's lines: thrown 8 m, and dropped when `bDrops`. */
	TArray<FLine> CleavingBlowLines(bool bDrops)
	{
		TArray<FLine> Lines = {{UCataclysmStrikeSkill::StrikeThrownMetresStat, 8.0f, CleavingBlowRowTags}};
		if (bDrops)
		{
			Lines.Add({UCataclysmStrikeSkill::StrikeThrownDropsTheWeaponStat, 1.0f, CleavingBlowRowTags});
		}
		return Lines;
	}

	/** Veilstep's row's lines with `Steps` steps, and Veilstep's built Shadow Step row (DTH-DAG-M-4) when `bStep`. */
	TArray<FLine> VeilstepLines(float Steps, bool bStep = false)
	{
		TArray<FLine> Lines = {{TEXT("shape_mode_flicker"), 1.0f, VeilstepRowTags},
							   {UCataclysmMovementSkill::FlickerChainReachMetresStat, 6.0f, VeilstepRowTags},
							   {UCataclysmMovementSkill::FlickerChainStepsStat, Steps, VeilstepRowTags}};
		if (bStep)
		{
			Lines.Add({UCataclysmShadowImages::ShadowStepMetresStat, 12.0f, VeilstepRowTags});
		}
		return Lines;
	}

	/** How many patches of ground `Owner` has left in `World`. */
	int32 GroundLeftBy(UWorld* World, const AActor* Owner)
	{
		int32 Count = 0;
		for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Owner)
			{
				++Count;
			}
		}
		return Count;
	}

	/** Whether `Chain` holds exactly `Expected`, in that order. */
	bool ChainedInOrder(const TArray<TWeakObjectPtr<AActor>>& Chain, const TArray<const AActor*>& Expected)
	{
		if (Chain.Num() != Expected.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < Chain.Num(); ++Index)
		{
			if (Chain[Index].Get() != Expected[Index])
			{
				return false;
			}
		}
		return true;
	}
}

// ---------------------------------------------------------------------------
// Cleaving Blow (WAR-AXE-H-7)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownCleaveDropsTest,
	"Cataclysm.ThrownCleave.TheAxeChopsTheFirstEnemyAndLiesBesideItOnTheThrowersSide",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With both lines, Cleaving Blow is thrown along the aim at enemies 3, 6 and 9 m away. It chops the first, cutting its
 * armour as the swing would, and passes nobody: the other two lose nothing. The axe then lies beside the first, half a
 * metre out from its body on the thrower's side, waiting to be fetched, and the user fights unarmed.
 */
bool FCataclysmThrownCleaveDropsTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody First(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Second(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	FBody Third(World, FVector(9.0f * Metre, 0.0f, 0.0f));
	User.Carry(CleavingBlowLines(/*bDrops=*/true));
	UCataclysmStrikeSkill* Cleave = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, CleavingBlowCell, CleavingBlowTags, TEXT("Cleaving Blow"));
	if (!TestTrue(TEXT("set-up: Cleaving Blow was thrown"), User.Use(Cleave))
		|| !TestNotNull(TEXT("set-up: a thrown axe"), Cleave->LastThrown.Get()))
	{
		return false;
	}
	TestNull(TEXT("while the axe flies, nothing lies on the floor yet"), ACataclysmPlantedWeapon::HeldBy(User.Actor));
	FlyOut(Cleave->LastThrown.Get());

	TestTrue(TEXT("THE FIRST ENEMY, 3 M AWAY, IS CHOPPED"), First.Lost() > 0.0f);
	TestTrue(TEXT("and its armour is cut, as the swing cuts it"), First.AbilitySystem->ArmourRemovedPercentNow() > 0.0f);
	TestEqual(TEXT("the enemy at 6 m is not struck"), Second.Lost(), 0.0f);
	TestEqual(TEXT("nor the one at 9 m"), Third.Lost(), 0.0f);

	const ACataclysmPlantedWeapon* Axe = ACataclysmPlantedWeapon::HeldBy(User.Actor);
	if (!TestNotNull(TEXT("THE AXE LIES ON THE FLOOR"), Axe))
	{
		return false;
	}
	TestTrue(TEXT("waiting to be fetched"), Axe->WaitsToBeFetched());
	TestFalse(TEXT("and keeping no time of its own"), Axe->ComesBackByItself());
	const float BodyRadius = 34.0f;
	TestEqual(TEXT("BESIDE THE FIRST ENEMY, half a metre out from its body on the thrower's side"),
			  static_cast<float>(Axe->GetActorLocation().X),
			  3.0f * Metre - BodyRadius - UCataclysmStrikeSkill::DroppedBesideCm, 1.0f);
	TestEqual(TEXT("on the line of the throw"), static_cast<float>(Axe->GetActorLocation().Y), 0.0f, 1.0f);
	TestTrue(TEXT("AND THE USER FIGHTS UNARMED"), ACataclysmPlantedWeapon::LeavesUnarmed(User.Actor));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownCleaveFetchTest,
	"Cataclysm.ThrownCleave.WhileItLiesEverySkillButTheBasicAttackIsRefusedAndWalkingOverItTakesItUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * While the axe lies on the floor, Cleaving Blow, another strike and the movement skill are refused; the movement
 * skill's refusal is kept by the coordinating session's ruling of 2026-12-13, a point for the owner's play. Standing 2 m
 * from it takes nothing up; walking within 1.5 m of it takes it up, the hands are full again, and the movement skill and
 * the other strike are used.
 */
bool FCataclysmThrownCleaveFetchTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Enemy(World, FVector(5.0f * Metre, 0.0f, 0.0f));
	User.Carry(CleavingBlowLines(/*bDrops=*/true));
	UCataclysmStrikeSkill* Cleave = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, CleavingBlowCell, CleavingBlowTags, TEXT("Cleaving Blow"));
	UCataclysmStrikeSkill* Other = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Special, TEXT("Radius=2.5; Angle=60"),
		TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Slot.Special"), TEXT("Another strike"));
	UCataclysmMovementSkill* Move = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, TEXT("Mode=Blink; Range=4; Radius=1"),
		TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Slot.Movement"), TEXT("A blink"));
	if (!TestTrue(TEXT("set-up: Cleaving Blow was thrown"), User.Use(Cleave)) || !TestNotNull(TEXT("another"), Other)
		|| !TestNotNull(TEXT("a movement skill"), Move))
	{
		return false;
	}
	FlyOut(Cleave->LastThrown.Get());
	const ACataclysmPlantedWeapon* Axe = ACataclysmPlantedWeapon::HeldBy(User.Actor);
	if (!TestNotNull(TEXT("set-up: the axe lies on the floor"), Axe))
	{
		return false;
	}

	TestFalse(TEXT("WHILE IT LIES, THE MOVEMENT SKILL IS REFUSED"), User.Use(Move));
	TestFalse(TEXT("and another strike is refused"), User.Use(Other));
	TestFalse(TEXT("and Cleaving Blow itself"), User.Use(Cleave));

	const FVector Lies = Axe->GetActorLocation();
	User.Actor->SetActorLocation(FVector(Lies.X - 2.0f * Metre, Lies.Y, 0.0f));
	TestFalse(TEXT("2 m from it, nothing is taken up"), ACataclysmPlantedWeapon::FetchNear(User.Actor));
	TestNotNull(TEXT("and it still lies there"), ACataclysmPlantedWeapon::HeldBy(User.Actor));

	User.Actor->SetActorLocation(FVector(Lies.X - 1.4f * Metre, Lies.Y, 0.0f));
	TestTrue(TEXT("WITHIN 1.5 M OF IT, IT IS TAKEN UP"), ACataclysmPlantedWeapon::FetchNear(User.Actor));
	TestNull(TEXT("nothing lies on the floor"), ACataclysmPlantedWeapon::HeldBy(User.Actor));
	TestFalse(TEXT("the user is armed again"), ACataclysmPlantedWeapon::LeavesUnarmed(User.Actor));
	TestTrue(TEXT("AND THE MOVEMENT SKILL IS USED"), User.Use(Move));
	TestTrue(TEXT("and the other strike"), User.Use(Other));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownCleaveComesBackTest,
	"Cataclysm.ThrownCleave.ADeathOrAClearedFloorHandsTheAxeBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two users, each with the axe lying on the floor. The first dies, and its axe is gone from the floor. The floor is
 * cleared, as a floor change and a save's restore clear it, and the second's axe is gone too.
 */
bool FCataclysmThrownCleaveComesBackTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody Dying(World, FVector::ZeroVector);
	FBody ItsEnemy(World, FVector(4.0f * Metre, 0.0f, 0.0f));
	FBody Leaving(World, FVector(0.0f, LaneApart, 0.0f));
	FBody TheirEnemy(World, FVector(4.0f * Metre, LaneApart, 0.0f));
	for (FBody* User : {&Dying, &Leaving})
	{
		User->Carry(CleavingBlowLines(/*bDrops=*/true));
		UCataclysmStrikeSkill* Cleave = User->Grant<UCataclysmStrikeSkill>(
			ECataclysmAbilitySlot::Heavy, CleavingBlowCell, CleavingBlowTags, TEXT("Cleaving Blow"));
		if (!TestTrue(TEXT("set-up: Cleaving Blow was thrown"), User->Use(Cleave)))
		{
			return false;
		}
		FlyOut(Cleave->LastThrown.Get());
	}
	if (!TestNotNull(TEXT("set-up: the first's axe lies on the floor"), ACataclysmPlantedWeapon::HeldBy(Dying.Actor))
		|| !TestNotNull(TEXT("set-up: and the second's"), ACataclysmPlantedWeapon::HeldBy(Leaving.Actor)))
	{
		return false;
	}

	UCataclysmSkillEffects::MarkDead(Dying.Actor);
	TestNull(TEXT("A DEATH HANDS THE AXE BACK"), ACataclysmPlantedWeapon::HeldBy(Dying.Actor));
	TestNotNull(TEXT("control: the other user's still lies there"), ACataclysmPlantedWeapon::HeldBy(Leaving.Actor));

	UCataclysmFloorContents::ClearTheFloor(*World);
	TestNull(TEXT("AND A CLEARED FLOOR HANDS IT BACK"), ACataclysmPlantedWeapon::HeldBy(Leaving.Actor));
	TestFalse(TEXT("and the user is armed again"), ACataclysmPlantedWeapon::LeavesUnarmed(Leaving.Actor));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownCleaveControlTest,
	"Cataclysm.ThrownCleave.WithoutTheDropLineTheThrowKeepsTheAxe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. With the throw line and no drop line, Cleaving Blow is thrown and chops the enemy, and nothing lies on the
 * floor: the user is armed and another strike is used at once.
 */
bool FCataclysmThrownCleaveControlTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Enemy(World, FVector(5.0f * Metre, 0.0f, 0.0f));
	User.Carry(CleavingBlowLines(/*bDrops=*/false));
	UCataclysmStrikeSkill* Cleave = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Heavy, CleavingBlowCell, CleavingBlowTags, TEXT("Cleaving Blow"));
	UCataclysmStrikeSkill* Other = User.Grant<UCataclysmStrikeSkill>(
		ECataclysmAbilitySlot::Special, TEXT("Radius=2.5; Angle=60"),
		TEXT("Item.Weapon.Axe, Element.War, Type.Strike, Type.Melee, Slot.Special"), TEXT("Another strike"));
	if (!TestTrue(TEXT("set-up: Cleaving Blow was thrown"), User.Use(Cleave)))
	{
		return false;
	}
	FlyOut(Cleave->LastThrown.Get());
	TestTrue(TEXT("control: the throw chopped the enemy"), Enemy.Lost() > 0.0f);
	TestNull(TEXT("CONTROL: WITHOUT THE DROP LINE NOTHING LIES ON THE FLOOR"),
			 ACataclysmPlantedWeapon::HeldBy(User.Actor));
	TestFalse(TEXT("the user is armed"), ACataclysmPlantedWeapon::LeavesUnarmed(User.Actor));
	TestTrue(TEXT("and another strike is used at once"), User.Use(Other));
	return true;
}

// ---------------------------------------------------------------------------
// Cinder Rush (DEM-FST-M-4)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCinderWaveStrikesTest,
	"Cataclysm.CinderWave.TheWaveBurnsEveryEnemyAlongItsTenMetresAndTheUserStaysWhereTheyStood",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Cinder Rush sends a wave along the aim and the user does not move. The use is over in the frame it
 * fired: it is no longer running, and it keeps no other skill waiting (ruled 2026-12-13). The wave strikes and burns the
 * enemies 3 and 7 m along its line, and not the one 12 m along, beyond its 10 m, nor the one 4 m to the side, beyond its
 * 2 m width.
 */
bool FCataclysmCinderWaveStrikesTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Near(World, FVector(3.0f * Metre, 0.0f, 0.0f));
	FBody Far(World, FVector(7.0f * Metre, 0.0f, 0.0f));
	FBody Beyond(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	FBody Aside(World, FVector(5.0f * Metre, 4.0f * Metre, 0.0f));
	User.Carry({{UCataclysmMovementSkill::MovementSendsAWaveStat, 1.0f, CinderRushRowTags}});
	UCataclysmMovementSkill* Rush = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, CinderRushCell, CinderRushTags, TEXT("Cinder Rush"));
	if (!TestTrue(TEXT("set-up: Cinder Rush was used"), User.Use(Rush)))
	{
		return false;
	}
	TestFalse(TEXT("THE USE IS OVER IN THE FRAME IT FIRED"), Rush->IsActive());
	TestFalse(TEXT("and keeps no other skill waiting"), Rush->ItsWholeRunBlocksOtherSkills());
	ACataclysmProjectile* Wave = Rush->LastWave.Get();
	if (!TestNotNull(TEXT("A WAVE WAS SENT"), Wave))
	{
		return false;
	}
	FlyOut(Wave);

	TestEqual(TEXT("THE USER DID NOT MOVE"), static_cast<float>(User.Actor->GetActorLocation().Size2D()), 0.0f, 1.0f);
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	TestTrue(TEXT("THE ENEMY 3 M ALONG IS STRUCK"), Near.Lost() > 0.0f);
	TestTrue(TEXT("and burning"), UCataclysmSkillEffects::HasTag(Near.Actor, Burn));
	TestTrue(TEXT("THE ENEMY 7 M ALONG IS STRUCK"), Far.Lost() > 0.0f);
	TestTrue(TEXT("and burning"), UCataclysmSkillEffects::HasTag(Far.Actor, Burn));
	TestEqual(TEXT("the enemy 12 m along, beyond the 10 m, is not"), Beyond.Lost(), 0.0f);
	TestEqual(TEXT("nor the one 4 m to the side, beyond the 2 m"), Aside.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCinderWaveAsideTest,
	"Cataclysm.CinderWave.EachEnemyIsKnockedAsideFromTheLineAndTheTrailIsLeftWhereTheWaveFlew",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The enemy standing half a metre left of the wave's line is knocked further left, away from the line, by more than a
 * metre, and barely along it: aside, not ahead. The enemy half a metre right is knocked right. Nothing lies on the
 * floor before the wave stops; when it stops, the charge's own trail lies where it flew.
 */
bool FCataclysmCinderWaveAsideTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Left(World, FVector(4.0f * Metre, 0.5f * Metre, 0.0f));
	FBody Right(World, FVector(7.0f * Metre, -0.5f * Metre, 0.0f));
	User.Carry({{UCataclysmMovementSkill::MovementSendsAWaveStat, 1.0f, CinderRushRowTags}});
	UCataclysmMovementSkill* Rush = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, CinderRushCell, CinderRushTags, TEXT("Cinder Rush"));
	if (!TestTrue(TEXT("set-up: Cinder Rush was used"), User.Use(Rush))
		|| !TestNotNull(TEXT("set-up: a wave"), Rush->LastWave.Get()))
	{
		return false;
	}
	TestEqual(TEXT("no trail lies before the wave stops"), GroundLeftBy(World, User.Actor), 0);
	FlyOut(Rush->LastWave.Get());

	const FVector LeftNow = Left.Actor->GetActorLocation();
	const FVector RightNow = Right.Actor->GetActorLocation();
	TestTrue(TEXT("set-up: both were struck"), Left.Lost() > 0.0f && Right.Lost() > 0.0f);
	TestTrue(TEXT("THE ENEMY LEFT OF THE LINE IS KNOCKED FURTHER LEFT, by more than a metre"),
			 LeftNow.Y > 1.5f * Metre);
	TestEqual(TEXT("and barely along the line"), static_cast<float>(LeftNow.X), 4.0f * Metre, 0.5f * Metre);
	TestTrue(TEXT("THE ENEMY RIGHT OF THE LINE IS KNOCKED RIGHT"), RightNow.Y < -1.5f * Metre);
	TestTrue(TEXT("AND THE TRAIL LIES WHERE THE WAVE FLEW"), GroundLeftBy(World, User.Actor) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCinderWaveControlTest,
	"Cataclysm.CinderWave.WithoutTheLineCinderRushStillChargesAndSendsNoWave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the line, Cinder Rush is the walked charge it was: still running after the use, keeping the other
 * skills waiting for its whole run, and sending no wave.
 */
bool FCataclysmCinderWaveControlTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FBody User(World, FVector::ZeroVector);
	UCataclysmMovementSkill* Rush = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, CinderRushCell, CinderRushTags, TEXT("Cinder Rush"));
	if (!TestTrue(TEXT("set-up: Cinder Rush was used without the line"), User.Use(Rush)))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: THE CHARGE IS STILL RUNNING"), Rush->IsActive());
	TestTrue(TEXT("and keeps the other skills waiting for its whole run"), Rush->ItsWholeRunBlocksOtherSkills());
	TestNull(TEXT("and no wave was sent"), Rush->LastWave.Get());
	return true;
}

// ---------------------------------------------------------------------------
// Veilstep (DTH-DAG-M-6)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVeilstepChainTest,
	"Cataclysm.VeilstepChain.TheChainStrikesThreeEnemiesInTurnFromBehindAndEndsBehindTheLast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the three lines and 3 steps, Veilstep steps to the enemy 4 m away, then to the one 4 m beyond it, then to the one
 * 4 m beyond that, striking each, and not to the fourth: its steps are spent. While it runs, it keeps the other skills
 * waiting (ruled 2026-12-13); when it ends, the user stands behind the third enemy.
 */
bool FCataclysmVeilstepChainTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody A(World, FVector(4.0f * Metre, 0.0f, 0.0f));
	FBody B(World, FVector(8.0f * Metre, 0.0f, 0.0f));
	FBody C(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	FBody D(World, FVector(16.0f * Metre, 0.0f, 0.0f));
	User.Carry(VeilstepLines(3.0f));
	UCataclysmMovementSkill* Veilstep = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, VeilstepCell, VeilstepTags, TEXT("Veilstep"));
	if (!TestTrue(TEXT("set-up: Veilstep was used"), User.Use(Veilstep)))
	{
		return false;
	}
	TestTrue(TEXT("the first step is at once: the enemy 4 m away is struck"), A.Lost() > 0.0f);
	TestTrue(TEXT("WHILE THE CHAIN RUNS, the use is running"), Veilstep->IsActive());
	TestTrue(TEXT("and keeps the other skills waiting"), Veilstep->ItsWholeRunBlocksOtherSkills());

	Wait(World, 1.0f);
	TestTrue(TEXT("THE CHAIN STRUCK THE THREE IN TURN"),
			 ChainedInOrder(Veilstep->EnemiesChained(), {A.Actor, B.Actor, C.Actor}));
	TestTrue(TEXT("the second was struck"), B.Lost() > 0.0f);
	TestTrue(TEXT("and the third"), C.Lost() > 0.0f);
	TestEqual(TEXT("and not the fourth: the steps are spent"), D.Lost(), 0.0f);
	TestFalse(TEXT("the use has ended"), Veilstep->IsActive());
	const FVector Ended = User.Actor->GetActorLocation();
	TestTrue(TEXT("AND THE USER STANDS BEHIND THE THIRD ENEMY"),
			 Ended.X < 12.0f * Metre && Ended.X > 10.0f * Metre && FMath::Abs(Ended.Y) < 0.5f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVeilstepChainReachTest,
	"Cataclysm.VeilstepChain.AnEnemyBeyondSixMetresOfTheLastEndsTheChainEarly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With 4 steps, Veilstep steps to the enemy 4 m away; the only other enemy stands 8 m beyond it, inside Veilstep's own
 * 12 m but beyond the chain's 6 m from the last, so the chain ends after one step and that enemy is not struck.
 */
bool FCataclysmVeilstepChainReachTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody A(World, FVector(4.0f * Metre, 0.0f, 0.0f));
	FBody Far(World, FVector(12.0f * Metre, 0.0f, 0.0f));
	User.Carry(VeilstepLines(4.0f));
	UCataclysmMovementSkill* Veilstep = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, VeilstepCell, VeilstepTags, TEXT("Veilstep"));
	if (!TestTrue(TEXT("set-up: Veilstep was used"), User.Use(Veilstep)))
	{
		return false;
	}
	Wait(World, 1.0f);
	TestTrue(TEXT("THE CHAIN STRUCK THE ONE ENEMY WITHIN REACH"), ChainedInOrder(Veilstep->EnemiesChained(), {A.Actor}));
	TestEqual(TEXT("AND NOT THE ONE 8 M BEYOND IT"), Far.Lost(), 0.0f);
	TestFalse(TEXT("the use has ended"), Veilstep->IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVeilstepChainShadowStepTest,
	"Cataclysm.VeilstepChain.WithVeilstepsShadowStepRowTheChainStartsAtTheAimedEnemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The coordinating session's ruling of 2026-12-13: DTH-DAG-M-4 ("Veilstep takes you behind the enemy you aim at within
 * 12 meters") and DTH-DAG-M-6 combine, the first setting where the chain starts. Two users, each aiming at the enemy 9 m
 * along with a nearer one 3 m along and 3 m to the side. Wearing both rows, the chain starts at the aimed enemy and goes
 * on to the one 4 m beyond it. CONTROL: wearing the chain's rows alone, the chain starts at the nearer enemy.
 */
bool FCataclysmVeilstepChainShadowStepTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody Stepper(World, FVector::ZeroVector);
	FBody Near(World, FVector(3.0f * Metre, 3.0f * Metre, 0.0f));
	FBody Aimed(World, FVector(9.0f * Metre, 0.0f, 0.0f));
	FBody Beyond(World, FVector(13.0f * Metre, 0.0f, 0.0f));
	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody ItsNear(World, FVector(3.0f * Metre, LaneApart + 3.0f * Metre, 0.0f));
	FBody ItsAimed(World, FVector(9.0f * Metre, LaneApart, 0.0f));

	Stepper.Carry(VeilstepLines(4.0f, /*bStep=*/true));
	Plain.Carry(VeilstepLines(4.0f));
	UCataclysmMovementSkill* WithStep = Stepper.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, VeilstepCell, VeilstepTags, TEXT("Veilstep"));
	UCataclysmMovementSkill* Without = Plain.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Movement, VeilstepCell, VeilstepTags, TEXT("Veilstep"));
	if (!TestNotNull(TEXT("set-up: Veilstep with both rows"), WithStep)
		|| !TestNotNull(TEXT("set-up: Veilstep with the chain alone"), Without))
	{
		return false;
	}
	WithStep->ClickedTarget = Aimed.Actor;
	Without->ClickedTarget = ItsAimed.Actor;
	if (!TestTrue(TEXT("set-up: both were used"), Stepper.Use(WithStep) && Plain.Use(Without)))
	{
		return false;
	}
	Wait(World, 1.0f);

	const TArray<TWeakObjectPtr<AActor>>& Chain = WithStep->EnemiesChained();
	TestTrue(TEXT("WITH BOTH ROWS, THE CHAIN STARTS AT THE AIMED ENEMY"), Chain.Num() > 0 && Chain[0].Get() == Aimed.Actor);
	TestTrue(TEXT("and goes on to the one 4 m beyond it"), ChainedInOrder(Chain, {Aimed.Actor, Beyond.Actor}));
	TestEqual(TEXT("the nearer enemy, 6.7 m from the aimed one, is not struck"), Near.Lost(), 0.0f);

	const TArray<TWeakObjectPtr<AActor>>& PlainChain = Without->EnemiesChained();
	TestTrue(TEXT("CONTROL: WITH THE CHAIN'S ROWS ALONE, IT STARTS AT THE NEARER ENEMY"),
			 PlainChain.Num() > 0 && PlainChain[0].Get() == ItsNear.Actor);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVeilstepChainControlTest,
	"Cataclysm.VeilstepChain.WithoutTheRowsVeilstepIsTheBlinkItWas",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. Without the rows Veilstep is a blink: it ends in the frame it is used, keeps nothing waiting, and chains
 * nobody. And with the two chain lines but no mode line it is still a blink, because only a flicker chains.
 */
bool FCataclysmVeilstepChainControlTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody Bare(World, FVector::ZeroVector);
	FBody Enemy(World, FVector(4.0f * Metre, 0.0f, 0.0f));
	FBody NoMode(World, FVector(0.0f, LaneApart, 0.0f));
	FBody ItsEnemy(World, FVector(4.0f * Metre, LaneApart, 0.0f));
	NoMode.Carry({{UCataclysmMovementSkill::FlickerChainReachMetresStat, 6.0f, VeilstepRowTags},
				  {UCataclysmMovementSkill::FlickerChainStepsStat, 4.0f, VeilstepRowTags}});
	for (FBody* User : {&Bare, &NoMode})
	{
		UCataclysmMovementSkill* Veilstep = User->Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, VeilstepCell, VeilstepTags, TEXT("Veilstep"));
		if (!TestTrue(TEXT("set-up: Veilstep was used"), User->Use(Veilstep)))
		{
			return false;
		}
		TestTrue(TEXT("CONTROL: IT IS A BLINK"), Veilstep->Params.MovementMode == ECataclysmMovementMode::Blink);
		TestFalse(TEXT("over in the frame it was used"), Veilstep->IsActive());
		TestFalse(TEXT("keeping nothing waiting"), Veilstep->ItsWholeRunBlocksOtherSkills());
		TestEqual(TEXT("and chaining nobody"), Veilstep->EnemiesChained().Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVeilstepChainDanseTest,
	"Cataclysm.VeilstepChain.DanseMacabreStillCirclesWithVeilstepsRowsWorn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * CONTROL. A user wearing Veilstep's three lines uses Danse Macabre, the Death Sword's flicker: the lines name Veilstep's
 * tags, so the dance does not chain. It runs its four seconds and strikes the enemy near it, and chains nobody.
 */
bool FCataclysmVeilstepChainDanseTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FBody User(World, FVector::ZeroVector);
	FBody Enemy(World, FVector(4.0f * Metre, 0.0f, 0.0f));
	User.Carry(VeilstepLines(4.0f));
	UCataclysmMovementSkill* Danse = User.Grant<UCataclysmMovementSkill>(
		ECataclysmAbilitySlot::Ultimate, DanseMacabreCell, DanseMacabreTags, TEXT("Danse Macabre"));
	if (!TestNotNull(TEXT("set-up: Danse Macabre"), Danse))
	{
		return false;
	}
	Danse->FervourCostOverride = 0.0f;
	if (!TestTrue(TEXT("set-up: Danse Macabre was used"), User.Use(Danse)))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: THE DANCE DOES NOT CHAIN"), Danse->ChainsFromEnemyToEnemy());
	TestTrue(TEXT("it runs its four seconds"), Danse->IsActive());
	TestTrue(TEXT("and struck the enemy near it"), Enemy.Lost() > 0.0f);
	TestEqual(TEXT("and chained nobody"), Danse->EnemiesChained().Num(), 0);
	return true;
}

// ---------------------------------------------------------------------------
// Attack speed's intervals (2026-12-14): a chain's steps and a flicker's arrivals come sooner
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmVeilstepChainAttackSpeedTest,
	"Cataclysm.AttackSpeedInterval.AChainAtTwiceItsWeaponsRateTakesItsThreeStepsTwiceAsFast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Veilstep's chain of 3 steps, with enemies 4, 8, 12 and 16 m away, used twice in worlds of their own: by a user at a
 * dagger's own 1.5 attacks a second, and by one with +100% increased attack speed. The first steps every 0.15 s, so
 * 0.2 s in it has struck two; the second every 0.075 s, so it has struck all three. THE STEPS ARE NOT SCALED: neither
 * strikes the fourth.
 */
bool FCataclysmVeilstepChainAttackSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	struct FRun
	{
		bool bUsed = false;
		float Interval = 0.0f;
		int32 ChainedAtAFifth = 0;
		int32 ChainedAtTheEnd = 0;
		bool bFourthStruck = true;
	};
	const auto Run = [](float IncreasedPercent) -> FRun
	{
		FRun Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FBody User(World, FVector::ZeroVector);
		FBody A(World, FVector(4.0f * Metre, 0.0f, 0.0f));
		FBody B(World, FVector(8.0f * Metre, 0.0f, 0.0f));
		FBody C(World, FVector(12.0f * Metre, 0.0f, 0.0f));
		FBody D(World, FVector(16.0f * Metre, 0.0f, 0.0f));
		User.CarryWithAttackSpeed(VeilstepLines(3.0f), 1.5f, IncreasedPercent);
		UCataclysmMovementSkill* Veilstep = User.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Movement, VeilstepCell, VeilstepTags, TEXT("Veilstep"));
		Read.bUsed = User.Use(Veilstep);
		if (!Read.bUsed)
		{
			return Read;
		}
		Read.Interval = Veilstep->SecondsBetweenArrivals;
		Wait(World, 0.2f);
		Read.ChainedAtAFifth = Veilstep->EnemiesChained().Num();
		Wait(World, 1.0f);
		Read.ChainedAtTheEnd = Veilstep->EnemiesChained().Num();
		Read.bFourthStruck = D.Lost() > 0.0f;
		return Read;
	};

	const FRun Plain = Run(0.0f);
	const FRun Hasted = Run(100.0f);
	if (!TestTrue(TEXT("set-up: the unbuffed user used Veilstep"), Plain.bUsed)
		|| !TestTrue(TEXT("set-up: the hastened user used Veilstep"), Hasted.bUsed))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: at its weapon's own rate a step every 0.15 s"), Plain.Interval, 0.15f, 0.0001f);
	TestEqual(TEXT("CONTROL: so 0.2 s in it has struck two"), Plain.ChainedAtAFifth, 2);
	TestEqual(TEXT("at twice its weapon's rate a step every 0.075 s"), Hasted.Interval, 0.075f, 0.0001f);
	TestEqual(TEXT("so 0.2 s in it has struck all three"), Hasted.ChainedAtAFifth, 3);
	TestEqual(TEXT("CONTROL: in the end the unbuffed chain struck three"), Plain.ChainedAtTheEnd, 3);
	TestEqual(TEXT("and the hastened chain three as well: the steps are not scaled"), Hasted.ChainedAtTheEnd, 3);
	TestFalse(TEXT("CONTROL: the unbuffed chain never reached the fourth"), Plain.bFourthStruck);
	TestFalse(TEXT("nor did the hastened one"), Hasted.bFourthStruck);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFlickerAttackSpeedTest,
	"Cataclysm.AttackSpeedInterval.AFlickerAtTwiceItsWeaponsRateArrivesTwiceAsOftenInTheSameFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Danse Macabre, a flicker no Veilstep row reaches, with three enemies inside its 10 m, used twice in worlds of their
 * own: by a user at a sword's own 1.0 attacks a second, and by one with +100% increased attack speed. The first arrives
 * at once and every 0.33 s, so 0.4 s in it has arrived twice; the second every 0.165 s, so three times. BOTH RUN FOR
 * THE ROW'S 4 SECONDS: each is still running 3.9 s in and has ended by 4.2 s.
 */
bool FCataclysmFlickerAttackSpeedTest::RunTest(const FString&)
{
	using namespace CataclysmCleaveCinderVeilstepTest;

	struct FRun
	{
		bool bUsed = false;
		float Interval = 0.0f;
		int32 ArrivalsAtTwoFifths = 0;
		bool bRunningJustBeforeFour = false;
		bool bRunningJustAfterFour = true;
	};
	const auto Run = [](float IncreasedPercent) -> FRun
	{
		FRun Read;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Read;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FBody User(World, FVector::ZeroVector);
		FBody A(World, FVector(3.0f * Metre, 0.0f, 0.0f));
		FBody B(World, FVector(0.0f, 5.0f * Metre, 0.0f));
		FBody C(World, FVector(-4.0f * Metre, 0.0f, 0.0f));
		User.CarryWithAttackSpeed({}, 1.0f, IncreasedPercent);
		UCataclysmMovementSkill* Danse = User.Grant<UCataclysmMovementSkill>(
			ECataclysmAbilitySlot::Ultimate, DanseMacabreCell, DanseMacabreTags, TEXT("Danse Macabre"));
		if (!Danse)
		{
			return Read;
		}
		Danse->FervourCostOverride = 0.0f;
		Read.bUsed = User.Use(Danse);
		if (!Read.bUsed)
		{
			return Read;
		}
		Read.Interval = Danse->SecondsBetweenArrivals;
		Wait(World, 0.4f);
		Read.ArrivalsAtTwoFifths = Danse->Arrivals;
		Wait(World, 3.5f);
		Read.bRunningJustBeforeFour = Danse->IsActive();
		Wait(World, 0.3f);
		Read.bRunningJustAfterFour = Danse->IsActive();
		return Read;
	};

	const FRun Plain = Run(0.0f);
	const FRun Hasted = Run(100.0f);
	if (!TestTrue(TEXT("set-up: the unbuffed user used Danse Macabre"), Plain.bUsed)
		|| !TestTrue(TEXT("set-up: the hastened user used Danse Macabre"), Hasted.bUsed))
	{
		return false;
	}
	TestEqual(TEXT("CONTROL: at its weapon's own rate an arrival every 0.33 s"), Plain.Interval, 0.33f, 0.0001f);
	TestEqual(TEXT("CONTROL: so 0.4 s in it has arrived twice"), Plain.ArrivalsAtTwoFifths, 2);
	TestEqual(TEXT("at twice its weapon's rate an arrival every 0.165 s"), Hasted.Interval, 0.165f, 0.0001f);
	TestEqual(TEXT("so 0.4 s in it has arrived three times"), Hasted.ArrivalsAtTwoFifths, 3);
	TestTrue(TEXT("CONTROL: the unbuffed flicker is still running 3.9 s in"), Plain.bRunningJustBeforeFour);
	TestTrue(TEXT("and so is the hastened one: the same length"), Hasted.bRunningJustBeforeFour);
	TestFalse(TEXT("CONTROL: the unbuffed flicker has ended 4.2 s in"), Plain.bRunningJustAfterFour);
	TestFalse(TEXT("and so has the hastened one"), Hasted.bRunningJustAfterFour);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
