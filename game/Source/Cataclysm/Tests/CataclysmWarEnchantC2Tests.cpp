// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Session C's War batch 2 of skill enchantments, approved by the coordinating session on 2026-12-14. Each is CODE
 * BUILT: the stat is in the game and its workbook row waits, so each test gives the row by hand, scoped by the skill's
 * three tags, as the workbook's row will be.
 *
 * - WAR-XB-U-1, Artillery Barrage: "Your Artillery Barrage follows your aim while it falls, moving toward the cursor at
 *   4 metres per second". `projectile_rack_follows_aim_metres_per_second` 4.
 * - WAR-XB-U-3, Artillery Barrage: "Your Artillery Barrage's bolts lay no mines; instead each bolt bursts twice, the
 *   second burst 0.5 seconds later for 50% damage". `projectile_rack_bursts_twice_percent` 50.
 * - WAR-FST-H-4, Haymaker: "Your Haymaker knocks the target toward your cursor instead of straight away from you, up to
 *   90 degrees off". `strike_knockback_toward_aim_degrees` 90.
 * - WAR-DAG-U-7, Death by a Thousand Cuts: "Your Death by a Thousand Cuts lays its ring of mines around the enemy nearest
 *   your cursor within 8 metres instead of around you". `buff_ring_on_aimed_enemy_metres` 8.
 * - WAR-GS-U-3, Warlord's Decree: "Your Warlord's Decree is driven into the ground at a point up to 10 meters away, and
 *   its 8 meter strike goes off around that point when the 1 second wind-up ends". `strike_cast_at_aim_metres` 10.
 *
 * THE BARRAGE AND THE RING ARE USED BY A PLAYER CHARACTER (`FPlayer`), the user `Cataclysm.WarSkills.` lays mines with
 * today; the other users are plain bodies.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along +X. A skill used with no
 * player controller is aimed at what `ClickedTarget` names. Each skill is its Weapon Skills cell, verbatim, with its tag
 * cell, unless a test says otherwise. EVERY ULTIMATE COSTS NO FERVOUR here (`FervourCostOverride`), which these bodies
 * have none of.
 */
namespace CataclysmWarEnchantC2Test
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	constexpr const TCHAR* BarrageCell = TEXT(
		"Range=14; Radius=1.5; Speed=0; CastDelay=1; Count=18; Duration=3; Interval=0.166; ScatterRadius=6; "
		"LeavesTrapWhereItLands=1; TrapBlastRadius=3; ArmingSeconds=0");
	constexpr const TCHAR* BarrageTags = TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.AOE.PointBlank, "
											  "Stat.Offense.Global, Type.Trap, Type.Ranged, Slot.Ultimate");
	constexpr const TCHAR* BarrageRowTags = TEXT("Item.Weapon.Crossbow, Element.War, Slot.Ultimate");

	constexpr const TCHAR* HaymakerCell = TEXT("Radius=2.5; Angle=60; MaxTargets=1; Knockback=4; WallImpactPercent=100");
	constexpr const TCHAR* HaymakerTags =
		TEXT("Item.Weapon.Fist, Element.War, Type.Strike, Type.Melee, Keyword.CC, Slot.Heavy");
	constexpr const TCHAR* HaymakerRowTags = TEXT("Item.Weapon.Fist, Element.War, Slot.Heavy");

	constexpr const TCHAR* CutsCell = TEXT(
		"Duration=5; Grants=evasion:increased:30; LeavesTrapsInARing=5; RingRadius=3; TrapBlastRadius=3; "
		"ArmingSeconds=0.5; TrapAilment=Bleed; TrapAilmentMagnitude=2; TrapMagnitudeWhileBuffRuns=1; TrapsGoOffAtEnd=1");
	constexpr const TCHAR* CutsTags = TEXT("Item.Weapon.Dagger, Element.War, Type.AOE.PointBlank, Keyword.DoT.Bleed, "
										   "Stat.Defense.Evasion, Type.Trap, Type.Buff, Slot.Ultimate");
	constexpr const TCHAR* CutsRowTags = TEXT("Item.Weapon.Dagger, Element.War, Slot.Ultimate");

	constexpr const TCHAR* DecreeCell = TEXT(
		"ChargeTime=1; Radius=8; Angle=360; ForcedMovement=Knockdown; ForcedMovementDuration=2; DamageTakenIncreased=40; "
		"DamageTakenIncreasedDuration=8");
	constexpr const TCHAR* DecreeTags = TEXT("Item.Weapon.Greatsword, Element.War, Type.AOE.PointBlank, Keyword.CC, "
											 "Stat.Offense.Global, Type.Melee, Slot.Ultimate");
	constexpr const TCHAR* DecreeRowTags = TEXT("Item.Weapon.Greatsword, Element.War, Slot.Ultimate");

	/** One stat line of a row: which stat, how much, the tag cell that scopes it. Every line here is Flat, base nought. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** Replace `System`'s stat lines with these, as a row's, each scoped by its tag cell. */
	void CarryOn(UCataclysmAbilitySystemComponent* System, const TArray<FLine>& Lines)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		for (const FLine& Line : Lines)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = Line.Value;
			Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
			Inputs.FindOrAdd(FName(Line.Stat)).Modifiers.Add(Row);
		}
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** A skill of class `T` in `Slot` of `System`, given this cell, these tags and this name, costing no Fervour, or null. */
	template <typename T>
	T* GrantOn(UCataclysmAbilitySystemComponent* System, AActor* Avatar, ECataclysmAbilitySlot Slot, const TCHAR* Cell,
			   const TCHAR* Tags, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, Avatar);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = 100.0f;
			// AN ULTIMATE COSTS 50 FERVOUR (`game/Data/SkillSlots.csv`), which these users have none of.
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FBody
	{
		FBody(UWorld* World, const FVector& Where, bool bStoppedByWalls = false)
		{
			Actor = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			if (bStoppedByWalls)
			{
				Sphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
			}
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

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. */
		void Carry(const TArray<FLine>& Lines) const { CarryOn(AbilitySystem, Lines); }

		/** A skill of class `T` in `Slot`, given this cell, these tags and this name, costing no Fervour, or null. */
		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name) const
		{
			return GrantOn<T>(AbilitySystem, Actor, Slot, Cell, Tags, Name);
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * A PLAYER CHARACTER WITH ITS PLAYER STATE, for the skills that lay traps: Artillery Barrage's mines and Death by a
	 * Thousand Cuts' ring. The rig `Cataclysm.WarSkills.` lays both with today (`FWarSkillsTrapper` and
	 * `FWarSkillsRowTrapper` in `CataclysmWarSkillsTests.cpp`), so the mine counts here are measured on the same kind of
	 * user. Mana to spare and 100 attack damage; `Carry` replaces its stat lines, as `FWarSkillsRowTrapper` empties them.
	 */
	struct FPlayer
	{
		FPlayer(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			AbilitySystem = State->GetCataclysmAbilitySystemComponent();
			if (!AbilitySystem)
			{
				return;
			}
			Actor = Character;
			AbilitySystem->SetStatInputs({});
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		bool IsUsable() const { return Actor && AbilitySystem; }

		void Carry(const TArray<FLine>& Lines) const { CarryOn(AbilitySystem, Lines); }

		template <typename T>
		T* Grant(ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name) const
		{
			return GrantOn<T>(AbilitySystem, Actor, Slot, Cell, Tags, Name);
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A point to aim at that nothing strikes: an actor with no collision. */
	AActor* MarkAt(UWorld* World, const FVector& Where)
	{
		AActor* Mark = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		check(Mark);
		USceneComponent* Root = NewObject<USceneComponent>(Mark);
		Mark->SetRootComponent(Root);
		Root->RegisterComponent();
		Mark->SetActorLocation(Where);
		return Mark;
	}

	/** A block of the world's static geometry centred at `At`, blocking everything, as a dungeon wall does. */
	AActor* WallAt(UWorld* World, const FVector& At, const FVector& HalfExtent)
	{
		AActor* Wall = World->SpawnActor<AActor>(At, FRotator::ZeroRotator);
		check(Wall);
		UBoxComponent* Solid = NewObject<UBoxComponent>(Wall);
		Solid->InitBoxExtent(HalfExtent);
		Solid->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Solid->SetCollisionObjectType(ECC_WorldStatic);
		Solid->SetCollisionResponseToAllChannels(ECR_Block);
		Wall->SetRootComponent(Solid);
		Solid->RegisterComponent();
		Wall->SetActorLocation(At);
		return Wall;
	}

	/** Tick the whole world for `Seconds` at 60 a second, `GFrameCounter` first. */
	void Wait(UWorld* World, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	/** Tick a frame at a time, up to `Seconds`, until `Struck` has lost health. How long that took, or -1. */
	float SecondsUntilStruck(UWorld* World, const FBody& Struck, float Seconds)
	{
		const int32 Frames = FMath::CeilToInt(Seconds * 60.0f);
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			if (Struck.Lost() > 0.0f)
			{
				return Frame / 60.0f;
			}
			++GFrameCounter;
			World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
		return Struck.Lost() > 0.0f ? Seconds : -1.0f;
	}
}

// ==========================================================================
// Artillery Barrage (WAR-XB-U-1, WAR-XB-U-3)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBarrageFollowsTheAimTest,
	"Cataclysm.WarEnchantC2.ArtilleryBarrageFollowsTheAimAtFourMetresASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Aimed 10 m out, then the aim moved 20 m to the side as the use begins: with the row the marked point moves 4 m a
 * second for the 17 throws after the first, 0.166 s apart, so it ends 17 x 0.166 x 400 = 1128.8 cm from where it began,
 * toward the new aim. A SECOND LANE moves the aim only 2 m: the point ends on it and never passes it. THE CONTROL: with
 * no row the point stays where it was marked.
 */
bool FCataclysmBarrageFollowsTheAimTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const TArray<FLine> Row = {{UCataclysmProjectileSkill::ProjectileRackFollowsAimStat, 4.0f, BarrageRowTags}};

	struct FLane
	{
		TUniquePtr<FPlayer> User;
		AActor* Aim = nullptr;
		UCataclysmProjectileSkill* Barrage = nullptr;
		FVector Marked = FVector::ZeroVector;
	};
	const auto Begin = [&](float LaneY, bool bCarries, float MovedAimY, FLane& Lane) -> bool
	{
		Lane.User = MakeUnique<FPlayer>(World, FVector(0.0f, LaneY, 0.0f));
		if (!Lane.User->IsUsable())
		{
			return false;
		}
		if (bCarries)
		{
			Lane.User->Carry(Row);
		}
		Lane.Barrage = Lane.User->Grant<UCataclysmProjectileSkill>(ECataclysmAbilitySlot::Ultimate, BarrageCell,
																   BarrageTags, TEXT("Artillery Barrage"));
		if (!Lane.Barrage)
		{
			return false;
		}
		Lane.Aim = MarkAt(World, FVector(10.0f * Metre, LaneY, 0.0f));
		Lane.Barrage->ClickedTarget = Lane.Aim;
		if (!Lane.User->Use(Lane.Barrage))
		{
			return false;
		}
		Lane.Marked = Lane.Barrage->MarkedPoint;
		Lane.Aim->SetActorLocation(FVector(10.0f * Metre, LaneY + MovedAimY, 0.0f));
		return true;
	};

	FLane Far;
	FLane Near;
	FLane Plain;
	if (!TestTrue(TEXT("set-up: three Barrages used"),
				  Begin(0.0f, true, 20.0f * Metre, Far) && Begin(LaneApart, true, 2.0f * Metre, Near)
					  && Begin(2.0f * LaneApart, false, 20.0f * Metre, Plain)))
	{
		return false;
	}
	TestTrue(TEXT("set-up: each marked the point aimed at, 10 m out"),
			 FVector::Dist2D(Far.Marked, FVector(10.0f * Metre, 0.0f, 0.0f)) < 1.0f);

	Wait(World, 8.0f);
	const float FarMoved = FVector::Dist2D(Far.Barrage->MarkedPoint, Far.Marked);
	TestEqual(*FString::Printf(TEXT("WITH THE ROW THE MARK FOLLOWED THE AIM 4 m A SECOND for 17 throws: moved %.1f cm"),
							   FarMoved),
			  FarMoved, 17.0f * 0.166f * 400.0f, 15.0f);
	TestTrue(TEXT("and toward the aim, along +Y"), Far.Barrage->MarkedPoint.Y - Far.Marked.Y > 1000.0f);
	TestTrue(*FString::Printf(TEXT("AN AIM 2 m AWAY IS REACHED AND NEVER PASSED: the mark ends %.1f cm from it"),
							  FVector::Dist2D(Near.Barrage->MarkedPoint, Near.Aim->GetActorLocation())),
			 FVector::Dist2D(Near.Barrage->MarkedPoint, Near.Aim->GetActorLocation()) < 1.0f);
	TestTrue(TEXT("control: with no row the mark stays where it was marked"),
			 FVector::Dist2D(Plain.Barrage->MarkedPoint, Plain.Marked) < 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBarrageBurstsTwiceTest,
	"Cataclysm.WarEnchantC2.ArtilleryBarrageBoltsBurstTwiceAndLayNoMines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the row, the Barrage's 18 bolts lay no mines and each bursts a second time: 18 second bursts and no trap. THE
 * DAMAGE, measured with the Barrage's cell cut to two bolts (`Count=2`; a scattered rack needs more than one), whose
 * points lie 7.7 m apart, so only the first lands near: an enemy at that bolt's point loses a first hit, nothing more
 * before 0.5 s, and then half that again, though the rack threw its last bolt before then: A RACK WITH SECOND BURSTS
 * TO STRIKE STAYS OPEN FOR THEM, and its use ends after the last. THE CONTROL lays its 18 mines and bursts once. AND BOTH ROWS ON ONE BARRAGE (the coordinating session's combined lane): the mark follows the aim and
 * every bolt bursts twice.
 */
bool FCataclysmBarrageBurstsTwiceTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const FLine Bursts{UCataclysmProjectileSkill::ProjectileRackBurstsTwicePercentStat, 50.0f, BarrageRowTags};
	const FLine Follows{UCataclysmProjectileSkill::ProjectileRackFollowsAimStat, 4.0f, BarrageRowTags};

	FPlayer User(World, FVector::ZeroVector);
	User.Carry({Bursts});
	UCataclysmProjectileSkill* Barrage = User.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, BarrageCell, BarrageTags, TEXT("Artillery Barrage"));
	FPlayer Plain(World, FVector(0.0f, LaneApart, 0.0f));
	UCataclysmProjectileSkill* PlainBarrage = Plain.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, BarrageCell, BarrageTags, TEXT("Artillery Barrage"));
	FPlayer Both(World, FVector(0.0f, 2.0f * LaneApart, 0.0f));
	Both.Carry({Bursts, Follows});
	UCataclysmProjectileSkill* BothBarrage = Both.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, BarrageCell, BarrageTags, TEXT("Artillery Barrage"));
	if (!TestTrue(TEXT("set-up: three players"), User.IsUsable() && Plain.IsUsable() && Both.IsUsable())
		|| !TestTrue(TEXT("set-up: three Barrages granted"), Barrage && PlainBarrage && BothBarrage))
	{
		return false;
	}
	Barrage->ClickedTarget = MarkAt(World, FVector(10.0f * Metre, 0.0f, 0.0f));
	PlainBarrage->ClickedTarget = MarkAt(World, FVector(10.0f * Metre, LaneApart, 0.0f));
	AActor* BothAim = MarkAt(World, FVector(10.0f * Metre, 2.0f * LaneApart, 0.0f));
	BothBarrage->ClickedTarget = BothAim;
	if (!TestTrue(TEXT("set-up: all three used"), User.Use(Barrage) && Plain.Use(PlainBarrage) && Both.Use(BothBarrage)))
	{
		return false;
	}
	const FVector BothMarked = BothBarrage->MarkedPoint;
	BothAim->SetActorLocation(FVector(10.0f * Metre, 2.0f * LaneApart + 20.0f * Metre, 0.0f));
	Wait(World, 8.0f);
	TestEqual(TEXT("WITH THE ROW EVERY BOLT BURST A SECOND TIME: 18"), Barrage->SecondBurstsThisUse, 18);
	TestEqual(TEXT("and laid no mine"), Barrage->TrapsLeftThisUse, 0);
	TestEqual(TEXT("control: with no row it laid its 18 mines"), PlainBarrage->TrapsLeftThisUse, 18);
	TestEqual(TEXT("control: and burst once"), PlainBarrage->SecondBurstsThisUse, 0);
	TestEqual(TEXT("BOTH ROWS ON ONE BARRAGE: every bolt burst twice"), BothBarrage->SecondBurstsThisUse, 18);
	TestEqual(TEXT("and laid no mine"), BothBarrage->TrapsLeftThisUse, 0);
	TestTrue(TEXT("and the mark followed the aim"), FVector::Dist2D(BothBarrage->MarkedPoint, BothMarked) > 1000.0f);
	TestFalse(TEXT("AND THE USE ENDED ONCE ITS LAST SECOND BURST HAD STRUCK"), Barrage->IsActive());
	TestEqual(TEXT("with none still set"), Barrage->SecondBurstsPending, 0);

	// THE DAMAGE, two bolts, the second landing 7.7 m from the first, so nothing else lands near the enemy.
	FString OneBolt(BarrageCell);
	OneBolt.ReplaceInline(TEXT("Count=18"), TEXT("Count=2"));
	const float DamageY = 3.0f * LaneApart;
	FPlayer Bomber(World, FVector(0.0f, DamageY, 0.0f));
	Bomber.Carry({Bursts});
	UCataclysmProjectileSkill* OneBarrage = Bomber.Grant<UCataclysmProjectileSkill>(
		ECataclysmAbilitySlot::Ultimate, *OneBolt, BarrageTags, TEXT("Artillery Barrage"));
	const FVector Marked(10.0f * Metre, DamageY, 0.0f);
	const FVector Point = UCataclysmProjectileSkill::ScatterPoint(Marked, 600.0f, 0, 2);
	FBody Enemy(World, Point);
	if (!TestNotNull(TEXT("set-up: the one-bolt Barrage"), OneBarrage))
	{
		return false;
	}
	OneBarrage->ClickedTarget = MarkAt(World, Marked);
	if (!TestTrue(TEXT("set-up: it was used"), Bomber.Use(OneBarrage))
		|| !TestTrue(TEXT("set-up: the bolt struck the enemy at its point"), SecondsUntilStruck(World, Enemy, 6.0f) >= 0.0f))
	{
		return false;
	}
	const float First = Enemy.Lost();
	Wait(World, 0.4f);
	TestEqual(TEXT("nothing more before 0.5 seconds"), Enemy.Lost(), First, 0.01f);
	Wait(World, 0.2f);
	TestEqual(TEXT("THE SECOND BURST, 0.5 s LATER, STRUCK FOR HALF THE FIRST"), Enemy.Lost() - First, First * 0.5f,
			  First * 0.01f + 0.01f);
	return true;
}

// ==========================================================================
// Haymaker (WAR-FST-H-4)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHaymakerTowardTheAimTest,
	"Cataclysm.WarEnchantC2.HaymakerKnocksTheTargetTowardTheAimUpToNinetyDegreesOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A target 2 m ahead along +X, struck by Haymaker carrying the row, each in its own lane. THE AIM IS PLACED SO THE CONE
 * STILL FINDS THE TARGET (within 15 degrees of +X from the puncher) and so it lies to the target's side:
 * - aimed 45 degrees off, from the target: it goes 4 m along that line;
 * - aimed 149 degrees off, nearly behind: it is turned only the 90, to +Y;
 * - a wall 1.5 m to the target's +Y side, aimed 90 degrees off: it stops at the wall and the impact is struck;
 * - a target that cannot be knocked back (`knockback_suppressed`), aimed 90 degrees off: it is not moved at all (ruled);
 * - THE CONTROL, no row, aimed 90 degrees off: straight away along +X.
 */
bool FCataclysmHaymakerTowardTheAimTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const TArray<FLine> Row = {{UCataclysmSkillTemplate::KnockbackTowardAimDegreesStat, 90.0f, HaymakerRowTags}};

	struct FResult
	{
		FVector Moved = FVector::ZeroVector;
		int32 Impacts = -1;
	};
	// One lane: a puncher at (0, Y), a target at (2 m, Y), the aim at the target plus `AimFromTarget`.
	const auto Punch = [&](float LaneY, bool bCarries, const FVector& AimFromTarget, bool bWall, bool bImmune,
						   FResult& Out) -> bool
	{
		FBody Puncher(World, FVector(0.0f, LaneY, 0.0f));
		FBody Target(World, FVector(2.0f * Metre, LaneY, 0.0f), /*bStoppedByWalls=*/true);
		if (bCarries)
		{
			Puncher.Carry(Row);
		}
		if (bImmune)
		{
			Target.Carry({{UCataclysmSkillEffects::KnockbackSuppressedStat, 1.0f, TEXT("")}});
		}
		AActor* Wall = bWall ? WallAt(World, FVector(2.0f * Metre, LaneY + 1.5f * Metre, 0.0f),
									  FVector(3.0f * Metre, 20.0f, 3.0f * Metre))
							 : nullptr;
		UCataclysmStrikeSkill* Hook = Puncher.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Heavy, HaymakerCell,
																		   HaymakerTags, TEXT("Haymaker"));
		if (!Hook)
		{
			return false;
		}
		const FVector Was = Target.Actor->GetActorLocation();
		Hook->ClickedTarget = MarkAt(World, Was + AimFromTarget);
		const bool bUsed = Puncher.Use(Hook);
		Out.Moved = Target.Actor->GetActorLocation() - Was;
		Out.Moved.Z = 0.0f;
		Out.Impacts = Hook->WallImpactsStruck;
		if (Wall)
		{
			Wall->Destroy();
		}
		return bUsed && Target.Lost() > 0.0f;
	};

	FResult FortyFive;
	FResult Behind;
	FResult Walled;
	FResult Immune;
	FResult Plain;
	if (!TestTrue(TEXT("set-up: every hook was thrown and struck its target"),
				  Punch(0.0f, true, FVector(0.5f * Metre, 0.5f * Metre, 0.0f), false, false, FortyFive)
					  && Punch(LaneApart, true, FVector(-0.5f * Metre, 0.3f * Metre, 0.0f), false, false, Behind)
					  && Punch(2.0f * LaneApart, true, FVector(0.0f, 0.5f * Metre, 0.0f), true, false, Walled)
					  && Punch(3.0f * LaneApart, true, FVector(0.0f, 0.5f * Metre, 0.0f), false, true, Immune)
					  && Punch(4.0f * LaneApart, false, FVector(0.0f, 0.5f * Metre, 0.0f), false, false, Plain)))
	{
		return false;
	}

	const FVector Diagonal = FVector(1.0f, 1.0f, 0.0f).GetSafeNormal() * 400.0f;
	TestTrue(*FString::Printf(TEXT("AIMED 45 DEGREES OFF, IT WENT 4 m ALONG THAT LINE: moved %s"), *FortyFive.Moved.ToString()),
			 FortyFive.Moved.Equals(Diagonal, 2.0f));
	TestTrue(*FString::Printf(TEXT("AIMED NEARLY BEHIND, IT WAS TURNED ONLY THE 90, to +Y: moved %s"), *Behind.Moved.ToString()),
			 Behind.Moved.Equals(FVector(0.0f, 400.0f, 0.0f), 2.0f));
	TestTrue(*FString::Printf(TEXT("TOWARD A WALL IT STOPPED SHORT: moved %.0f cm toward +Y"), Walled.Moved.Y),
			 Walled.Moved.Y > 1.0f && Walled.Moved.Y < 150.0f && FMath::Abs(Walled.Moved.X) < 2.0f);
	TestEqual(TEXT("and the wall impact was struck"), Walled.Impacts, 1);
	TestTrue(*FString::Printf(TEXT("A TARGET THAT CANNOT BE KNOCKED BACK WAS NOT MOVED: %s"), *Immune.Moved.ToString()),
			 Immune.Moved.Size() < 1.0f);
	TestTrue(*FString::Printf(TEXT("control: with no row it went straight away, +X: moved %s"), *Plain.Moved.ToString()),
			 Plain.Moved.Equals(FVector(400.0f, 0.0f, 0.0f), 2.0f));
	return true;
}

// ==========================================================================
// Death by a Thousand Cuts (WAR-DAG-U-7)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCutsRingOnTheAimedEnemyTest,
	"Cataclysm.WarEnchantC2.DeathByAThousandCutsRingsTheEnemyNearestTheAim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two enemies within 8 m of the caster, one 5 m along +X and one 6 m along +Y, and the aim beside the second: with the
 * row the ring is centred on the second, and its five mines stand 3 m round it. THE CONTROLS: with the row and the only
 * enemy 10 m away, out of reach, the ring is round the caster (ruled); and with no row, round the caster.
 */
bool FCataclysmCutsRingOnTheAimedEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const TArray<FLine> Row = {{UCataclysmSelfBuffSkill::BuffRingOnAimedEnemyMetresStat, 8.0f, CutsRowTags}};

	// THE CELL LESS ITS EVASION GRANT. A self buff's grant has a player's equipment rebuild its stat lines
	// (`UCataclysmAbilitySystemComponent::RefreshWornStatLine`), which drops a line a test gave by hand: the first window
	// of this group measured the ring round the caster for that reason. A row worn on an item is rebuilt with the rest,
	// so play is not affected; the ring's centre does not depend on the grant.
	FString NoGrant(CutsCell);
	NoGrant.ReplaceInline(TEXT("Grants=evasion:increased:30; "), TEXT(""));

	const auto Cast = [&](float LaneY, bool bCarries, const TArray<FVector>& EnemiesAt, const FVector& AimAt,
						  FVector& OutCentre, int32& OutMinesRoundIt) -> bool
	{
		FPlayer Caster(World, FVector(0.0f, LaneY, 0.0f));
		if (!Caster.IsUsable())
		{
			return false;
		}
		TArray<TUniquePtr<FBody>> Enemies;
		for (const FVector& At : EnemiesAt)
		{
			Enemies.Add(MakeUnique<FBody>(World, At + FVector(0.0f, LaneY, 0.0f)));
		}
		if (bCarries)
		{
			Caster.Carry(Row);
		}
		UCataclysmSelfBuffSkill* Cuts = Caster.Grant<UCataclysmSelfBuffSkill>(
			ECataclysmAbilitySlot::Ultimate, *NoGrant, CutsTags, TEXT("Death by a Thousand Cuts"));
		if (!Cuts)
		{
			return false;
		}
		Cuts->ClickedTarget = MarkAt(World, AimAt + FVector(0.0f, LaneY, 0.0f));
		if (!Caster.Use(Cuts))
		{
			return false;
		}
		OutCentre = Cuts->RingCentreThisCast - FVector(0.0f, LaneY, 0.0f);
		OutMinesRoundIt = 0;
		for (TActorIterator<ACataclysmMinion> It(World); It; ++It)
		{
			const float Off = FVector::Dist2D(It->GetActorLocation(), Cuts->RingCentreThisCast);
			if (FMath::IsNearlyEqual(Off, 3.0f * Metre, 5.0f))
			{
				++OutMinesRoundIt;
			}
		}
		return true;
	};

	FVector OnEnemy;
	FVector OutOfReach;
	FVector Plain;
	int32 MinesOnEnemy = 0;
	int32 Unused = 0;
	const FVector Second(0.0f, 6.0f * Metre, 0.0f);
	if (!TestTrue(TEXT("set-up: all three were used"),
				  Cast(0.0f, true, {FVector(5.0f * Metre, 0.0f, 0.0f), Second}, Second + FVector(50.0f, 0.0f, 0.0f),
					   OnEnemy, MinesOnEnemy)
					  && Cast(LaneApart, true, {FVector(10.0f * Metre, 0.0f, 0.0f)}, FVector(10.0f * Metre, 0.0f, 0.0f),
							  OutOfReach, Unused)
					  && Cast(2.0f * LaneApart, false, {FVector(5.0f * Metre, 0.0f, 0.0f), Second}, Second, Plain, Unused)))
	{
		return false;
	}
	TestTrue(*FString::Printf(TEXT("WITH THE ROW THE RING IS ROUND THE ENEMY NEAREST THE AIM: centred %s"), *OnEnemy.ToString()),
			 FVector::Dist2D(OnEnemy, Second) < 1.0f);
	TestEqual(TEXT("and its five mines stand 3 m round that enemy"), MinesOnEnemy, 5);
	TestTrue(*FString::Printf(TEXT("control: with the only enemy 10 m off, round the caster: centred %s"),
							  *OutOfReach.ToString()),
			 FVector::Dist2D(OutOfReach, FVector::ZeroVector) < 1.0f);
	TestTrue(*FString::Printf(TEXT("control: with no row, round the caster: centred %s"), *Plain.ToString()),
			 FVector::Dist2D(Plain, FVector::ZeroVector) < 1.0f);
	return true;
}

// ==========================================================================
// Warlord's Decree (WAR-GS-U-3)
// ==========================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDecreeAtAPointTest,
	"Cataclysm.WarEnchantC2.WarlordsDecreeGoesOffAtThePointAimedAtTheEndOfItsWindUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Aimed 9 m out, Warlord's Decree with the row fixes that point at the press and goes off there when the 1 second
 * wind-up ends: an enemy 2 m past the point is struck, an enemy 6 m behind the caster is not. Nothing is drawn at the
 * point (the owner, 2026-12-14). Aimed 15 m out, the point is held to 10 m. THE CONTROL: with no row the strike goes off round the caster,
 * striking the enemy behind and not the one 11 m out.
 */
bool FCataclysmDecreeAtAPointTest::RunTest(const FString&)
{
	using namespace CataclysmWarEnchantC2Test;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const TArray<FLine> Row = {{UCataclysmStrikeSkill::StrikeCastAtAimMetresStat, 10.0f, DecreeRowTags}};

	FBody User(World, FVector::ZeroVector);
	FBody Past(World, FVector(11.0f * Metre, 0.0f, 0.0f));
	FBody Behind(World, FVector(-6.0f * Metre, 0.0f, 0.0f));
	User.Carry(Row);
	UCataclysmStrikeSkill* Decree = User.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Ultimate, DecreeCell,
																	  DecreeTags, TEXT("Warlord's Decree"));
	FBody Plain(World, FVector(0.0f, LaneApart, 0.0f));
	FBody PlainPast(World, FVector(11.0f * Metre, LaneApart, 0.0f));
	FBody PlainBehind(World, FVector(-6.0f * Metre, LaneApart, 0.0f));
	UCataclysmStrikeSkill* PlainDecree = Plain.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Ultimate, DecreeCell,
																		   DecreeTags, TEXT("Warlord's Decree"));
	FBody Far(World, FVector(0.0f, 2.0f * LaneApart, 0.0f));
	Far.Carry(Row);
	UCataclysmStrikeSkill* FarDecree = Far.Grant<UCataclysmStrikeSkill>(ECataclysmAbilitySlot::Ultimate, DecreeCell,
																	   DecreeTags, TEXT("Warlord's Decree"));
	if (!TestTrue(TEXT("set-up: three Decrees granted"), Decree && PlainDecree && FarDecree))
	{
		return false;
	}
	const FVector Aimed(9.0f * Metre, 0.0f, 0.0f);
	Decree->ClickedTarget = MarkAt(World, Aimed);
	PlainDecree->ClickedTarget = MarkAt(World, FVector(9.0f * Metre, LaneApart, 0.0f));
	FarDecree->ClickedTarget = MarkAt(World, FVector(15.0f * Metre, 2.0f * LaneApart, 0.0f));
	if (!TestTrue(TEXT("set-up: all three used"), User.Use(Decree) && Plain.Use(PlainDecree) && Far.Use(FarDecree)))
	{
		return false;
	}

	TestTrue(TEXT("WITH THE ROW THE STRIKE IS FIXED AT THE POINT AIMED AT"),
			 Decree->bStrikesAtAFixedPoint && FVector::Dist2D(Decree->FixedStrikePoint, Aimed) < 1.0f);
	TestEqual(*FString::Printf(TEXT("AIMED 15 m OUT, THE POINT IS HELD TO 10 m: %.0f cm"),
							   FVector::Dist2D(FarDecree->FixedStrikePoint, Far.Actor->GetActorLocation())),
			  static_cast<float>(FVector::Dist2D(FarDecree->FixedStrikePoint, Far.Actor->GetActorLocation())),
			  10.0f * Metre, 1.0f);
	TestFalse(TEXT("control: with no row nothing is fixed"), PlainDecree->bStrikesAtAFixedPoint);
	TestEqual(TEXT("nothing is struck during the wind-up"), Past.Lost() + Behind.Lost(), 0.0f);

	Wait(World, 1.3f);
	TestTrue(TEXT("AFTER THE WIND-UP IT WENT OFF AT THE POINT: the enemy 2 m past it was struck"), Past.Lost() > 0.0f);
	TestEqual(TEXT("and the enemy 6 m behind the caster was not"), Behind.Lost(), 0.0f);
	TestTrue(TEXT("control: with no row it went off round the caster, striking the enemy behind"),
			 PlainBehind.Lost() > 0.0f);
	TestEqual(TEXT("control: and not the one 11 m out"), PlainPast.Lost(), 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
