// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The eighth batch of skill enchantments that change how a skill is delivered, accepted by the coordinating session on
 * 2026-12-13 with its rulings (Q1 to Q18, and the ring's three of that afternoon):
 *
 * - WAR-SW-S-2, "Your Skirmish's sword circles you at 3 meters for 4 seconds instead of flying, striking each enemy it
 *   passes once every 0.5 seconds with 100% bleed chance and 100% Cripple chance". `projectile_orbit_metres`,
 *   `projectile_orbit_seconds` and `projectile_orbit_seconds_per_turn`: `Cataclysm.OrbitingSword.`.
 * - DEM-HAM-S-2, "Upthrust raises a 5 meter ring of rock around you instead of a line". `terrain_wall_ring_metres`:
 *   `Cataclysm.RingOfRock.`.
 * - DTH-GS-M-4, "Hold Barrow Leap to sink into the barrow where you stand instead of leaping: for up to 2 seconds nothing
 *   can touch you, and when you let go you burst out with the landing's Cripple and detonations".
 *   `leap_held_sink_seconds`: `Cataclysm.SinkingBarrowLeap.`.
 *
 * EVERY TEST HAS ITS OWN WORLD. Each skill is its Weapon Skills cell, verbatim, with its tag cell, and each line is
 * scoped as the workbook's row is, so the line reaches the skill as the worn row will. A use is aimed by a free start's
 * aim (`bFreeRepeat` and `FreeRepeatAim`), which is how a test with no player controller points a skill, except where a
 * test reads the cooldown: a free start commits nothing, so those uses are made as a key press makes them. NO BLOW
 * CRITS. A projectile is stepped a sixtieth of a second at a time. No creature a test makes has an AI controller, so
 * nothing walks or attacks on its own; where a test needs a body to walk, it moves it as a skill's sweep does
 * (`UCataclysmMovement::MoveWithoutSticking`), which is the swept move a click's path follower and every leap make.
 */
namespace CataclysmOrbitRingSinkTest
{
	constexpr float Metre = 100.0f;
	constexpr float Health = 100000.0f;

	/** Skirmish, the War Sword's special, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* SkirmishCell = TEXT("Range=14; Radius=0.5; Speed=2400; Ailment=Bleed; Effect=Cripple; "
											   "EffectMagnitude=30; EffectDuration=4");
	constexpr const TCHAR* SkirmishTags = TEXT("Item.Weapon.Sword, Element.War, Type.Projectile, Keyword.DoT.Bleed, "
											   "Keyword.CC, Type.Ranged, Slot.Special");
	constexpr const TCHAR* SkirmishRowTags = TEXT("Item.Weapon.Sword, Element.War, Slot.Special");

	/** Upthrust, the Demonic Warhammer's special, verbatim. */
	constexpr const TCHAR* UpthrustCell = TEXT("Radius=10; Angle=15; Burn=1; Terrain=Wall; TerrainSize=10; "
											   "TerrainDuration=8; ForcedMovement=Launch; ForcedMovementDistance=3");
	constexpr const TCHAR* UpthrustTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Type.AOE.Persistent, "
											   "Keyword.Stagger, Stat.Defense.Ranged, Keyword.DoT.Burn, Type.Melee, "
											   "Keyword.CC, Slot.Special");
	constexpr const TCHAR* UpthrustRowTags = TEXT("Item.Weapon.Warhammer, Element.Demonic, Slot.Special");

	/** Barrow Leap, the Death Greatsword's movement skill, verbatim. */
	constexpr const TCHAR* BarrowLeapCell = TEXT("Mode=Leap; Range=10; Radius=4; Effect=Cripple; EffectMagnitude=30; "
												 "EffectDuration=3; Detonates=1");
	constexpr const TCHAR* BarrowLeapTags = TEXT("Item.Weapon.Greatsword, Element.Death, Type.AOE.PointBlank, "
												 "Type.Debuff, Keyword.Summon, Type.Melee, Keyword.CC, Slot.Movement");
	constexpr const TCHAR* BarrowLeapRowTags = TEXT("Item.Weapon.Greatsword, Element.Death, Slot.Movement");

	/** A plain leap of 9 m, for the ring's leap: any movement skill the player has would do. */
	constexpr const TCHAR* PlainLeapCell = TEXT("Mode=Leap; Range=9; Radius=2");
	constexpr const TCHAR* PlainLeapTags = TEXT("Type.Movement, Slot.Movement");

	/** The rows' figures, as the workbook states them. */
	constexpr float OrbitMetres = 3.0f;
	constexpr float OrbitSeconds = 4.0f;
	constexpr float OrbitSecondsPerTurn = 0.5f;
	constexpr float RingMetres = 5.0f;
	constexpr float SinkSeconds = 2.0f;

	/** One stat line of a row: which stat, how much, and the tag cell that scopes it. Flat. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags;
	};

	/** Replace `System`'s stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
	void Carry(UCataclysmAbilitySystemComponent* System, const TArray<FLine>& Lines)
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
		System->SetStatInputs(MoveTemp(Inputs));
	}

	/** Skirmish's three orbit lines at the row's figures. */
	TArray<FLine> OrbitLines()
	{
		return {{UCataclysmProjectileSkill::ProjectileOrbitMetresStat, OrbitMetres, SkirmishRowTags},
				{UCataclysmProjectileSkill::ProjectileOrbitSecondsStat, OrbitSeconds, SkirmishRowTags},
				{UCataclysmProjectileSkill::ProjectileOrbitSecondsPerTurnStat, OrbitSecondsPerTurn, SkirmishRowTags}};
	}

	/**
	 * A creature at `Where` on `Team`, with health to spare, no armour, no evasion, no block, 100 attack damage and
	 * 150 Fervour, as the seventh batch's tests make theirs. ITS AI CONTROLLER IS TAKEN AWAY, so it neither walks nor
	 * attacks while a test ticks the world.
	 */
	struct FCreature
	{
		FCreature(UWorld* World, const FVector& Where, ECataclysmTeam Team)
		{
			Actor = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
			check(Actor);
			Actor->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Actor->SetHealth(Health);
			Actor->SetArmour(0.0f);
			Actor->DetachFromControllerPendingDestroy();
			System = Cast<UCataclysmAbilitySystemComponent>(Actor->GetAbilitySystemComponent());
			check(System);
			if (!System->GetSet<UCataclysmClassResourceAttributeSet>())
			{
				System->AddAttributeSetSubobject(NewObject<UCataclysmClassResourceAttributeSet>(Actor));
			}
			Set(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
			Set(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
			Set(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		~FCreature()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		void Set(const FGameplayAttribute& Attribute, float Value) const
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}

		/** Health lost from the `Health` it was given. */
		float Lost() const
		{
			return Health - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
		}

		FVector Where() const
		{
			return Actor->GetActorLocation();
		}

		ACataclysmEnemyCharacter* Actor = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/**
	 * A player character with its player state, 100 Fervour, 10000 mana and 100 attack damage, and no stat line, so
	 * nothing but a line given here changes what its skills do. As the seventh batch's tests make theirs.
	 */
	struct FPlayer
	{
		FPlayer(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			System->SetStatInputs({});
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}

		bool IsUsable() const { return Character && System; }

		FVector Where() const
		{
			return Character->GetActorLocation();
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	/** A template of class `T` granted to `System` on `Slot` at level 100, reading `Cell` with `Tags`, or null. */
	template <typename T>
	T* Grant(UCataclysmAbilitySystemComponent* System, AActor* Owner, ECataclysmAbilitySlot Slot, const TCHAR* Cell,
			 const TCHAR* Tags, const TCHAR* Name)
	{
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/100, Owner);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
		}
		return Granted;
	}

	/** Use `Skill` aimed at `Aim`, as a free start's aim points a use; whether the use was made. Commits nothing. */
	bool UseAimedAt(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill, const FVector& Aim)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = true;
		Skill->FreeRepeatAim = Aim;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
	}

	/** Use `Skill` as a key press does, paying and committing; whether the use was made. */
	bool Press(UCataclysmAbilitySystemComponent* System, UCataclysmSkillTemplate* Skill)
	{
		if (!System || !Skill)
		{
			return false;
		}
		Skill->bFreeRepeat = false;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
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

	/** Every projectile `Firer` has fired that stands in `World`. */
	TArray<ACataclysmProjectile*> ShotsOf(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Found;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer && !It->IsActorBeingDestroyed())
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Step `Shot` at 60 a second for `Seconds`, or until it has finished. */
	void StepFor(ACataclysmProjectile* Shot, float Seconds)
	{
		const int32 Steps = FMath::RoundToInt(Seconds * 60.0f);
		for (int32 Step = 0; Step < Steps && IsValid(Shot) && !Shot->bFinished; ++Step)
		{
			Shot->Step(1.0f / 60.0f);
		}
	}

	/** Step `Shot` at 60 a second until it has finished, for at most 15 seconds. */
	void FlyOut(ACataclysmProjectile* Shot)
	{
		StepFor(Shot, 15.0f);
	}

	/** The only terrain standing in `World`, or null when there is none or more than one. */
	ACataclysmTerrain* TheOnlyTerrainIn(UWorld* World)
	{
		ACataclysmTerrain* Found = nullptr;
		for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
		{
			if (Found)
			{
				return nullptr;
			}
			Found = *It;
		}
		return Found;
	}

	/** Whether `Who`'s slot `Slot` is on cooldown: the slot's cooldown tag, as the skill tests read it. */
	bool IsOnCooldown(const UCataclysmAbilitySystemComponent* Who, ECataclysmAbilitySlot Slot)
	{
		const FGameplayTag Tag = UCataclysmSkillSlots::CooldownTag(Slot);
		return Who && Tag.IsValid() && Who->HasMatchingGameplayTag(Tag);
	}

	/** Raise Upthrust's ring round `Raiser` and wait out the swing; the ring, or null. */
	ACataclysmTerrain* RaiseTheRing(FAutomationTestBase& Test, UWorld* World, const FPlayer& Raiser)
	{
		Carry(Raiser.System, {{UCataclysmSkillTemplate::TerrainWallRingMetresStat, RingMetres, UpthrustRowTags}});
		UCataclysmStrikeSkill* Upthrust = Grant<UCataclysmStrikeSkill>(
			Raiser.System, Raiser.Character, ECataclysmAbilitySlot::Special, UpthrustCell, UpthrustTags,
			TEXT("Upthrust"));
		if (!Test.TestNotNull(TEXT("set-up: Upthrust is granted"), Upthrust))
		{
			return nullptr;
		}
		if (!Test.TestTrue(TEXT("set-up: Upthrust was used"),
						   UseAimedAt(Raiser.System, Upthrust, Raiser.Where() + FVector(Metre, 0.0f, 0.0f))))
		{
			return nullptr;
		}
		Wait(World, 1.5f);
		ACataclysmTerrain* Ring = TheOnlyTerrainIn(World);
		Test.TestNotNull(TEXT("set-up: one terrain stands"), Ring);
		return Ring;
	}
}

// ---------------------------------------------------------------------------
// Skirmish's sword circles you (WAR-SW-S-2)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrbitingSwordCirclesTest,
	"Cataclysm.OrbitingSword.TheSwordCirclesThreeMetresRoundItsThrowerFollowsItAndStopsAfterFourSeconds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the lines, Skirmish aimed east puts one sword in the air, and it circles. A second in, it is 3 m from the
 * thrower, within a centimetre. The thrower is moved 5 m and the sword, half a second later, is 3 m from where the
 * thrower now stands: it circles the thrower and not the point it was thrown from. At 3.9 seconds it is still circling;
 * by 4.1 it has stopped, saying it circled its thrower for its seconds, having turned at least seven whole turns.
 */
bool FCataclysmOrbitingSwordCirclesTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	Carry(Thrower.System, OrbitLines());
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the lines make it circle"), Skirmish->Circles());
	if (!TestTrue(TEXT("set-up: Skirmish was used"),
				  UseAimedAt(Thrower.System, Skirmish, FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Thrower.Actor);
	if (!TestEqual(TEXT("ONE SWORD IS IN THE AIR"), Shots.Num(), 1))
	{
		return false;
	}
	ACataclysmProjectile* Sword = Shots[0];
	TestTrue(TEXT("and it circles"), Sword->IsCircling());

	StepFor(Sword, 1.0f);
	const float AfterASecond = FVector::Dist2D(Sword->GetActorLocation(), Thrower.Where());
	TestEqual(FString::Printf(TEXT("A SECOND IN IT IS 3 M FROM ITS THROWER (%.1f cm)"), AfterASecond), AfterASecond,
			  OrbitMetres * Metre, 1.0f);

	Thrower.Actor->SetActorLocation(Thrower.Where() + FVector(0.0f, 5.0f * Metre, 0.0f));
	StepFor(Sword, 0.5f);
	const float AfterTheMove = FVector::Dist2D(Sword->GetActorLocation(), Thrower.Where());
	TestEqual(FString::Printf(TEXT("THE THROWER MOVED 5 M AND THE SWORD IS 3 M FROM WHERE IT STANDS NOW (%.1f cm)"),
							  AfterTheMove),
			  AfterTheMove, OrbitMetres * Metre, 1.0f);

	StepFor(Sword, 2.4f);
	TestFalse(TEXT("AT 3.9 SECONDS IT IS STILL CIRCLING"), Sword->bFinished);
	StepFor(Sword, 0.2f);
	TestTrue(TEXT("BY 4.1 SECONDS IT HAS STOPPED"), Sword->bFinished);
	TestEqual(TEXT("because it circled its thrower for its seconds"), FString(Sword->WhyItStopped()),
			  FString(TEXT("it circled its thrower for its seconds")));
	TestTrue(FString::Printf(TEXT("having turned at least seven whole turns (%d)"), Sword->TurnsMade()),
			 Sword->TurnsMade() >= 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrbitingSwordOnceATurnTest,
	"Cataclysm.OrbitingSword.AnEnemyOnTheCircleIsStruckOnceEachHalfSecondTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy stands on the circle a quarter turn on from the aimed direction, which the sword reaches 0.125 seconds in
 * and again every 0.5 seconds (ruled Q1: one strike per enemy per turn). After two seconds it has been struck four
 * times, not once and not every step: the sword passes through it (Q4) and is not stopped by it.
 */
bool FCataclysmOrbitingSwordOnceATurnTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature OnTheCircle(World, FVector(0.0f, -OrbitMetres * Metre, 0.0f), ECataclysmTeam::Monsters);
	Carry(Thrower.System, OrbitLines());
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish)
		|| !TestTrue(TEXT("set-up: Skirmish was used"),
					 UseAimedAt(Thrower.System, Skirmish, FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Thrower.Actor);
	if (!TestEqual(TEXT("set-up: one sword is in the air"), Shots.Num(), 1))
	{
		return false;
	}
	ACataclysmProjectile* Sword = Shots[0];

	StepFor(Sword, 2.0f);
	TestEqual(TEXT("AFTER TWO SECONDS THE ENEMY ON THE CIRCLE HAS BEEN STRUCK FOUR TIMES"), Sword->EnemiesHit, 4);
	TestTrue(FString::Printf(TEXT("and it is hurt (%.1f)"), OnTheCircle.Lost()), OnTheCircle.Lost() > 0.0f);
	TestFalse(TEXT("and the sword still circles"), Sword->bFinished);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrbitingSwordAnticlockwiseTest,
	"Cataclysm.OrbitingSword.ItStartsOnTheAimAndTurnsAnticlockwise",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Two enemies on the circle, a quarter turn to each side of the aimed direction (east). Anticlockwise seen from above
 * (ruled Q2) is toward -Y in this engine, so 0.2 seconds in, the enemy at -Y has been struck and the enemy at +Y, three
 * quarters of a turn away, has not. A sword that turned the other way, or started anywhere else, fails one of the two.
 */
bool FCataclysmOrbitingSwordAnticlockwiseTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	FCreature Anticlockwise(World, FVector(0.0f, -OrbitMetres * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature Clockwise(World, FVector(0.0f, OrbitMetres * Metre, 0.0f), ECataclysmTeam::Monsters);
	Carry(Thrower.System, OrbitLines());
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish)
		|| !TestTrue(TEXT("set-up: Skirmish was used"),
					 UseAimedAt(Thrower.System, Skirmish, FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Thrower.Actor);
	if (!TestEqual(TEXT("set-up: one sword is in the air"), Shots.Num(), 1))
	{
		return false;
	}

	StepFor(Shots[0], 0.2f);
	TestTrue(FString::Printf(TEXT("0.2 SECONDS IN, THE ENEMY A QUARTER TURN ANTICLOCKWISE IS STRUCK (%.1f)"),
							 Anticlockwise.Lost()),
			 Anticlockwise.Lost() > 0.0f);
	TestEqual(TEXT("AND THE ENEMY A QUARTER TURN CLOCKWISE IS NOT"), Clockwise.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrbitingSwordsSpacedTest,
	"Cataclysm.OrbitingSword.ExtraSwordsCircleSpacedEvenlyRoundTheThrower",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With two more projectiles a use (`projectile_count` 2, scoped as the orbit lines are), three swords go up, and all
 * three circle (ruled Q7). A tenth of a second in, each is 3 m from the thrower and the three stand 120 degrees apart
 * round it, within two degrees: spaced evenly, not fanned.
 */
bool FCataclysmOrbitingSwordsSpacedTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	TArray<FLine> Lines = OrbitLines();
	Lines.Add({UCataclysmProjectileSkill::ProjectileCountStat, 2.0f, SkirmishRowTags});
	Carry(Thrower.System, Lines);
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish)
		|| !TestTrue(TEXT("set-up: Skirmish was used"),
					 UseAimedAt(Thrower.System, Skirmish, FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Thrower.Actor);
	if (!TestEqual(TEXT("THREE SWORDS GO UP"), Shots.Num(), 3))
	{
		return false;
	}

	TArray<float> Yaws;
	for (ACataclysmProjectile* Sword : Shots)
	{
		TestTrue(TEXT("and each circles"), Sword->IsCircling());
		StepFor(Sword, 0.1f);
		const FVector Out = Sword->GetActorLocation() - Thrower.Where();
		TestEqual(TEXT("and is 3 m from the thrower"), static_cast<float>(Out.Size2D()), OrbitMetres * Metre, 1.0f);
		Yaws.Add(FRotator::NormalizeAxis(static_cast<float>(Out.Rotation().Yaw)) + 180.0f);
	}
	Yaws.Sort();
	const float Gaps[3] = {Yaws[1] - Yaws[0], Yaws[2] - Yaws[1], 360.0f - (Yaws[2] - Yaws[0])};
	for (const float Gap : Gaps)
	{
		TestEqual(FString::Printf(TEXT("THE SWORDS STAND 120 DEGREES APART (%.1f)"), Gap), Gap, 120.0f, 2.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmOrbitingSwordControlTest,
	"Cataclysm.OrbitingSword.WithoutTheLinesTheSwordFliesOutItsFourteenMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Without the lines Skirmish is thrown as it always was: one sword that does not circle, and flies more than 10 m from
 * its thrower before it stops.
 */
bool FCataclysmOrbitingSwordControlTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FCreature Thrower(World, FVector::ZeroVector, ECataclysmTeam::Players);
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Thrower.System, Thrower.Actor, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish)
		|| !TestTrue(TEXT("set-up: Skirmish was used"),
					 UseAimedAt(Thrower.System, Skirmish, FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	TestFalse(TEXT("WITHOUT THE LINES IT DOES NOT CIRCLE"), Skirmish->Circles());
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Thrower.Actor);
	if (!TestEqual(TEXT("one sword is in the air"), Shots.Num(), 1))
	{
		return false;
	}
	TestFalse(TEXT("and it does not circle"), Shots[0]->IsCircling());
	FlyOut(Shots[0]);
	const float Reached = FVector::Dist2D(Shots[0]->GetActorLocation(), Thrower.Where());
	TestTrue(FString::Printf(TEXT("AND IT FLIES MORE THAN 10 M OUT (%.0f cm)"), Reached), Reached > 10.0f * Metre);
	return true;
}

// ---------------------------------------------------------------------------
// Upthrust raises a ring of rock (DEM-HAM-S-2)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockShapeTest,
	"Cataclysm.RingOfRock.TheRingIsSixteenPiecesFiveMetresRoundTheRaiserWithNoGap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, Upthrust leaves one wall, a ring 5 m round the player who raised it, built of 16 pieces (ruled Q9).
 * No gap: a line traced out from the middle at every 11.25 degrees, which passes through every joint between two
 * pieces and the middle of every piece, is stopped by the ring each time, before it is 6 m out.
 */
bool FCataclysmRingOfRockShapeTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	ACataclysmTerrain* Ring = RaiseTheRing(*this, World, Raiser);
	if (!Ring)
	{
		return false;
	}
	TestEqual(TEXT("IT IS A WALL"), static_cast<int32>(Ring->Kind), static_cast<int32>(ECataclysmTerrainKind::Wall));
	TestEqual(TEXT("A RING 5 M ROUND"), Ring->RingRadiusCm, RingMetres * Metre, 0.01f);
	TestEqual(TEXT("OF SIXTEEN PIECES"), Ring->WallPieces(), ACataclysmTerrain::WallRingPieces);
	const float FromTheRaiser = FVector::Dist2D(Ring->GetActorLocation(), Raiser.Where());
	TestTrue(FString::Printf(TEXT("round the player who raised it (%.1f cm off)"), FromTheRaiser), FromTheRaiser < 1.0f);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmRingOfRockGapTest), /*bInTraceComplex=*/false);
	Query.AddIgnoredActor(Raiser.Character);
	const FVector Middle = Ring->GetActorLocation() + FVector(0.0f, 0.0f, Metre);
	int32 Stopped = 0;
	for (int32 Each = 0; Each < 32; ++Each)
	{
		const FVector Out = FRotator(0.0f, 11.25f * Each, 0.0f).Vector();
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Middle, Middle + Out * 6.0f * Metre, ECC_Visibility, Query)
			&& Hit.GetActor() == Ring)
		{
			++Stopped;
		}
	}
	TestEqual(TEXT("NO GAP: EVERY ONE OF 32 LINES OUT OF IT, JOINTS INCLUDED, IS STOPPED BY THE RING"), Stopped, 32);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockBandTest,
	"Cataclysm.RingOfRock.ItStrikesOnlyEnemiesFourToSixMetresAwayAndNoneInside",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Four enemies round the player, in four directions: at 3 m, inside the ring; at 4.3 and 5.7 m, on it; at 6.5 m,
 * outside it. Only the two on it are struck as it rises (ruled Q10: 4 to 6 m); the one inside is not (Q12), and nor is
 * the one outside. The line's own cone, 10 m along the aim, strikes nothing the ring does not.
 */
bool FCataclysmRingOfRockBandTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	FCreature Inside(World, FVector(3.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature NearSide(World, FVector(0.0f, 4.3f * Metre, 0.0f), ECataclysmTeam::Monsters);
	FCreature FarSide(World, FVector(-5.7f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature Outside(World, FVector(0.0f, -6.5f * Metre, 0.0f), ECataclysmTeam::Monsters);
	if (!RaiseTheRing(*this, World, Raiser))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("THE ENEMY 4.3 M AWAY IS STRUCK (%.1f)"), NearSide.Lost()), NearSide.Lost() > 0.0f);
	TestTrue(FString::Printf(TEXT("THE ENEMY 5.7 M AWAY IS STRUCK (%.1f)"), FarSide.Lost()), FarSide.Lost() > 0.0f);
	TestEqual(TEXT("THE ENEMY 3 M AWAY, INSIDE THE RING, IS NOT"), Inside.Lost(), 0.0f);
	TestEqual(TEXT("NOR THE ENEMY 6.5 M AWAY, OUTSIDE IT"), Outside.Lost(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockWalkOutTest,
	"Cataclysm.RingOfRock.ThePlayerAndAnAllyInsideWalkOutThroughIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The ring holds the enemy side only (ruled 2026-12-13). The player who raised it, and an ally of the player's standing
 * in it as it rose (a minion is an ally, ruled 2026-11-28), are each moved 8 m out by a swept move, as a walk is: each
 * ends 8 m from where it began, beyond the ring.
 */
bool FCataclysmRingOfRockWalkOutTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	FCreature Ally(World, FVector(0.0f, 2.0f * Metre, 0.0f), ECataclysmTeam::Players);
	ACataclysmTerrain* Ring = RaiseTheRing(*this, World, Raiser);
	if (!Ring)
	{
		return false;
	}
	TestTrue(TEXT("set-up: the ring lets its raiser through"), Ring->LetsThrough(Raiser.Character));

	const FVector PlayerWas = Raiser.Where();
	UCataclysmMovement::MoveWithoutSticking(Raiser.Character, FVector(8.0f * Metre, 0.0f, 0.0f));
	const float PlayerWent = FVector::Dist2D(Raiser.Where(), PlayerWas);
	TestEqual(FString::Printf(TEXT("THE PLAYER WALKS 8 M OUT THROUGH THE RING (%.0f cm)"), PlayerWent), PlayerWent,
			  8.0f * Metre, 1.0f);

	const FVector AllyWas = Ally.Where();
	UCataclysmMovement::MoveWithoutSticking(Ally.Actor, FVector(0.0f, 8.0f * Metre, 0.0f));
	const float AllyWent = FVector::Dist2D(Ally.Where(), AllyWas);
	TestEqual(FString::Printf(TEXT("AND SO DOES THE ALLY (%.0f cm)"), AllyWent), AllyWent, 8.0f * Metre, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockHoldsEnemiesTest,
	"Cataclysm.RingOfRock.AnEnemyOutsideCannotWalkIn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 9 m from the player, outside the ring, is moved 8 m toward the player by the same swept move. It is stopped
 * by the ring: it ends more than 5 m from the ring's middle, outside it.
 */
bool FCataclysmRingOfRockHoldsEnemiesTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	FCreature Enemy(World, FVector(-9.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmTerrain* Ring = RaiseTheRing(*this, World, Raiser);
	if (!Ring)
	{
		return false;
	}
	TestFalse(TEXT("set-up: the ring does not let an enemy through"), Ring->LetsThrough(Enemy.Actor));

	UCataclysmMovement::MoveWithoutSticking(Enemy.Actor, FVector(8.0f * Metre, 0.0f, 0.0f));
	const float FromTheMiddle = FVector::Dist2D(Enemy.Where(), Ring->GetActorLocation());
	TestTrue(FString::Printf(TEXT("THE ENEMY IS STOPPED OUTSIDE THE RING (%.0f cm from its middle)"), FromTheMiddle),
			 FromTheMiddle > RingMetres * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockLeapOutTest,
	"Cataclysm.RingOfRock.ThePlayerLeapsOutOfIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player who raised the ring leaps 9 m east, a leap being a sweep that a wall stops: it arrives more than 8 m out,
 * beyond the ring, and not at the ring's inner face.
 */
bool FCataclysmRingOfRockLeapOutTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	if (!RaiseTheRing(*this, World, Raiser))
	{
		return false;
	}
	UCataclysmMovementSkill* Leap = Grant<UCataclysmMovementSkill>(
		Raiser.System, Raiser.Character, ECataclysmAbilitySlot::Movement, PlainLeapCell, PlainLeapTags, TEXT("Leap"));
	const FVector Was = Raiser.Where();
	if (!TestNotNull(TEXT("set-up: a leap is granted"), Leap)
		|| !TestTrue(TEXT("set-up: the leap was used"),
					 UseAimedAt(Raiser.System, Leap, Was + FVector(9.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	Wait(World, 0.5f);
	const float Went = FVector::Dist2D(Raiser.Where(), Was);
	TestTrue(FString::Printf(TEXT("THE PLAYER LEAPS OUT, MORE THAN 8 M (%.0f cm)"), Went), Went > 8.0f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockShotOutTest,
	"Cataclysm.RingOfRock.ThePlayersShotFliesOutThroughIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player who raised the ring throws Skirmish east from its middle (ruled Q18: the player's projectiles pass through
 * their own ring). The sword is not stopped by the rock and flies more than 10 m out.
 */
bool FCataclysmRingOfRockShotOutTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	if (!RaiseTheRing(*this, World, Raiser))
	{
		return false;
	}
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Raiser.System, Raiser.Character, ECataclysmAbilitySlot::Heavy, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish)
		|| !TestTrue(TEXT("set-up: Skirmish was thrown"),
					 UseAimedAt(Raiser.System, Skirmish, Raiser.Where() + FVector(10.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	// THE PLAYER'S SWORD LEAVES THE HAND WHEN THE SWING CONNECTS (`UCataclysmSkillTemplate::WhenTheSwingConnects`): the
	// player character has a wind-up that the enemy creatures throwing in the other tests do not. So the world runs a
	// frame at a time until the sword is in the air, for at most 1.5 seconds.
	for (int32 Frame = 0; Frame < 90 && ShotsOf(World, Raiser.Character).Num() == 0; ++Frame)
	{
		Wait(World, 1.0f / 60.0f);
	}
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Raiser.Character);
	if (!TestEqual(TEXT("set-up: one sword is in the air"), Shots.Num(), 1))
	{
		return false;
	}
	FlyOut(Shots[0]);
	TestFalse(TEXT("THE PLAYER'S SWORD IS NOT STOPPED BY THE RING"), Shots[0]->bBlockedByGeometry);
	const float Reached = FVector::Dist2D(Shots[0]->GetActorLocation(), Raiser.Where());
	TestTrue(FString::Printf(TEXT("and flies more than 10 m out (%.0f cm)"), Reached), Reached > 10.0f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockStopsEnemyShotsTest,
	"Cataclysm.RingOfRock.AnEnemysShotIsStoppedByIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An enemy 10 m east of the player throws Skirmish at the player across the ring. The sword is stopped by the rock,
 * the ring being what stopped it, more than 4 m from the ring's middle.
 */
bool FCataclysmRingOfRockStopsEnemyShotsTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	FCreature Enemy(World, FVector(10.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	ACataclysmTerrain* Ring = RaiseTheRing(*this, World, Raiser);
	if (!Ring)
	{
		return false;
	}
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Enemy.System, Enemy.Actor, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!TestNotNull(TEXT("set-up: the enemy has Skirmish"), Skirmish)
		|| !TestTrue(TEXT("set-up: the enemy threw it"), UseAimedAt(Enemy.System, Skirmish, Raiser.Where())))
	{
		return false;
	}
	const TArray<ACataclysmProjectile*> Shots = ShotsOf(World, Enemy.Actor);
	if (!TestEqual(TEXT("set-up: one sword is in the air"), Shots.Num(), 1))
	{
		return false;
	}
	FlyOut(Shots[0]);
	TestTrue(TEXT("THE ENEMY'S SWORD IS STOPPED BY THE WORLD"), Shots[0]->bBlockedByGeometry);
	TestTrue(TEXT("and what stopped it is the ring"), Shots[0]->WhatBlockedIt() == Ring);
	const float FromTheMiddle = FVector::Dist2D(Shots[0]->GetActorLocation(), Ring->GetActorLocation());
	TestTrue(FString::Printf(TEXT("outside it (%.0f cm from its middle)"), FromTheMiddle), FromTheMiddle > 4.0f * Metre);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmRingOfRockControlTest,
	"Cataclysm.RingOfRock.WithoutTheLineUpthrustRaisesItsTenMetreLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Without the line Upthrust raises the wall it always did: one piece, 10 m long, and no ring. */
bool FCataclysmRingOfRockControlTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Raiser(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Raiser.IsUsable()))
	{
		return false;
	}
	UCataclysmStrikeSkill* Upthrust = Grant<UCataclysmStrikeSkill>(
		Raiser.System, Raiser.Character, ECataclysmAbilitySlot::Special, UpthrustCell, UpthrustTags, TEXT("Upthrust"));
	if (!TestNotNull(TEXT("set-up: Upthrust is granted"), Upthrust)
		|| !TestTrue(TEXT("set-up: Upthrust was used"),
					 UseAimedAt(Raiser.System, Upthrust, Raiser.Where() + FVector(Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	Wait(World, 1.5f);
	ACataclysmTerrain* Wall = TheOnlyTerrainIn(World);
	if (!TestNotNull(TEXT("one terrain stands"), Wall))
	{
		return false;
	}
	TestEqual(TEXT("WITHOUT THE LINE THERE IS NO RING"), Wall->RingRadiusCm, 0.0f);
	TestEqual(TEXT("it is one piece"), Wall->WallPieces(), 1);
	const float LengthCm = FVector::Dist2D(Wall->GetActorLocation(), Wall->FarEnd);
	TestEqual(TEXT("ten metres long"), LengthCm, 10.0f * Metre, 1.0f);
	return true;
}

// ---------------------------------------------------------------------------
// Barrow Leap held sinks you (DTH-GS-M-4)
// ---------------------------------------------------------------------------

namespace CataclysmOrbitRingSinkTest
{
	/** Barrow Leap with the line, on `Player`'s movement key, with a 4 second cooldown of its own; or null. */
	UCataclysmMovementSkill* SinkingBarrowLeapOn(FAutomationTestBase& Test, const FPlayer& Player, bool bWithTheLine)
	{
		if (bWithTheLine)
		{
			Carry(Player.System, {{UCataclysmMovementSkill::LeapHeldSinkSecondsStat, SinkSeconds, BarrowLeapRowTags}});
		}
		UCataclysmMovementSkill* Leap = Grant<UCataclysmMovementSkill>(
			Player.System, Player.Character, ECataclysmAbilitySlot::Movement, BarrowLeapCell, BarrowLeapTags,
			TEXT("Barrow Leap"));
		if (Test.TestNotNull(TEXT("set-up: Barrow Leap is granted"), Leap))
		{
			Leap->CooldownOverride = 4.0f;
		}
		return Leap;
	}

	/** Let go of `Leap`'s key, as the ability system tells a running skill its key came up. */
	void LetGo(UCataclysmMovementSkill* Leap)
	{
		Leap->InputReleased(Leap->GetCurrentAbilitySpecHandle(), Leap->GetCurrentActorInfo(),
							Leap->GetCurrentActivationInfo());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSinkingLeapSinksTest,
	"Cataclysm.SinkingBarrowLeap.APressSinksThePlayerWhereItStandsHiddenAndUntouchable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With the line, a press of Barrow Leap does not leap: the player is sunk where it stands, hidden (Q17), untargetable,
 * and counted as sinking, which is what refuses it a step. Nothing is committed yet: the movement key is not on
 * cooldown (Q15), and the enemy 3 m away is not Crippled. A second later all of it still holds.
 */
bool FCataclysmSinkingLeapSinksTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Near(World, FVector(3.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmMovementSkill* Leap = SinkingBarrowLeapOn(*this, Player, /*bWithTheLine=*/true);
	if (!Leap)
	{
		return false;
	}
	TestEqual(TEXT("set-up: the line sinks it for up to 2 seconds"), Leap->HeldSinkSeconds(), SinkSeconds, 0.001f);
	const FVector Was = Player.Where();
	if (!TestTrue(TEXT("set-up: Barrow Leap was pressed"), Press(Player.System, Leap)))
	{
		return false;
	}

	for (const float After : {0.0f, 1.0f})
	{
		Wait(World, After);
		const FString When = After > 0.0f ? TEXT(" A SECOND LATER") : TEXT("");
		TestTrue(TEXT("THE PLAYER IS SUNK") + When, Leap->IsSunk());
		TestTrue(TEXT("and counted as sinking, which refuses it a step") + When,
				 UCataclysmMovementSkill::IsSinking(Player.Character));
		TestTrue(TEXT("and hidden") + When, Player.Character->IsHidden());
		TestTrue(TEXT("and untargetable") + When, UCataclysmSkillEffects::IsUntargetable(Player.Character));
		TestTrue(FString::Printf(TEXT("WHERE IT STOOD%s (%.1f cm off)"), *When, FVector::Dist2D(Player.Where(), Was)),
				 FVector::Dist2D(Player.Where(), Was) < 1.0f);
		TestFalse(TEXT("NOTHING IS COMMITTED: the movement key is not on cooldown") + When,
				  IsOnCooldown(Player.System, ECataclysmAbilitySlot::Movement));
		TestEqual(TEXT("and the enemy 3 m away is not Crippled") + When,
				  UCataclysmSkillEffects::CrippleMultiplierOn(Near.Actor), 1.0f, 0.001f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSinkingLeapBurstTest,
	"Cataclysm.SinkingBarrowLeap.LettingGoBurstsWhereItSankCripplingWithinFourMetres",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Half a second into the sink the key comes up. The player bursts out where it sank: no longer sunk, seen,
 * touchable, and not moved. The burst is the landing's own: the enemy 3 m away is Crippled, the enemy 6 m away, beyond
 * the landing's 4 m, is not. The use is committed now (Q15): the movement key is on cooldown.
 *
 * AIMED AT THE ENEMY 6 M AWAY, as a click on it aims a use. With no aim the leap's end is the player's own place (no
 * controller, so `AimPoint` falls back to it), and a burst that leapt would land where it sank anyway; aimed, one that
 * leapt would land 6 m off, beyond the Cripple's 4 m of the enemy 3 m away.
 */
bool FCataclysmSinkingLeapBurstTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Near(World, FVector(3.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	FCreature Far(World, FVector(0.0f, 6.0f * Metre, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmMovementSkill* Leap = SinkingBarrowLeapOn(*this, Player, /*bWithTheLine=*/true);
	const FVector Was = Player.Where();
	if (Leap)
	{
		Leap->ClickedTarget = Far.Actor;
	}
	if (!Leap || !TestTrue(TEXT("set-up: Barrow Leap was pressed"), Press(Player.System, Leap))
		|| !TestTrue(TEXT("set-up: and the player sank"), Leap->IsSunk()))
	{
		return false;
	}
	Wait(World, 0.5f);
	LetGo(Leap);
	Wait(World, 0.1f);

	TestFalse(TEXT("LETTING GO, THE PLAYER IS NO LONGER SUNK"), Leap->IsSunk());
	TestFalse(TEXT("nor counted as sinking"), UCataclysmMovementSkill::IsSinking(Player.Character));
	TestFalse(TEXT("and is seen"), Player.Character->IsHidden());
	TestFalse(TEXT("and can be touched"), UCataclysmSkillEffects::IsUntargetable(Player.Character));
	TestTrue(FString::Printf(TEXT("WHERE IT SANK (%.1f cm off)"), FVector::Dist2D(Player.Where(), Was)),
			 FVector::Dist2D(Player.Where(), Was) < 1.0f);
	TestTrue(FString::Printf(TEXT("THE ENEMY 3 M AWAY IS CRIPPLED BY THE BURST (keeps %.2f of its speed)"),
							 UCataclysmSkillEffects::CrippleMultiplierOn(Near.Actor)),
			 UCataclysmSkillEffects::CrippleMultiplierOn(Near.Actor) < 1.0f);
	TestEqual(TEXT("the enemy 6 m away is not"), UCataclysmSkillEffects::CrippleMultiplierOn(Far.Actor), 1.0f, 0.001f);
	TestTrue(TEXT("AND NOW THE USE IS COMMITTED: the movement key is on cooldown"),
			 IsOnCooldown(Player.System, ECataclysmAbilitySlot::Movement));
	TestFalse(TEXT("and the skill has ended"), Leap->IsActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSinkingLeapKeepsOtherUntargetableTest,
	"Cataclysm.SinkingBarrowLeap.AnUntargetableFromAnotherSourceOutlastsTheBurst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The burst takes back only the untargetable the sink added (ruled by the coordinating session 2026-12-13). A 3 second
 * untargetable granted before the press still holds after a burst at half a second, and ends by its own clock: THE
 * CONTROL that the sink's own was taken back, since nothing else could hold the player untargetable past 3 seconds.
 */
bool FCataclysmSinkingLeapKeepsOtherUntargetableTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Leap = SinkingBarrowLeapOn(*this, Player, /*bWithTheLine=*/true);
	if (!Leap || !TestTrue(TEXT("set-up: another source makes the player untargetable for 3 seconds"),
						   UCataclysmSkillEffects::ApplyUntargetable(Player.Character, Player.Character, 3.0f))
		|| !TestTrue(TEXT("set-up: Barrow Leap was pressed"), Press(Player.System, Leap))
		|| !TestTrue(TEXT("set-up: and the player sank"), Leap->IsSunk()))
	{
		return false;
	}
	Wait(World, 0.5f);
	LetGo(Leap);
	Wait(World, 0.1f);

	TestFalse(TEXT("set-up: the player has burst out"), Leap->IsSunk());
	TestTrue(TEXT("AFTER THE BURST THE OTHER SOURCE'S UNTARGETABLE STILL HOLDS"),
			 UCataclysmSkillEffects::IsUntargetable(Player.Character));
	Wait(World, 2.6f);
	TestFalse(TEXT("AND IT ENDS BY ITS OWN CLOCK AT 3 SECONDS, so the sink's own was taken back"),
			  UCataclysmSkillEffects::IsUntargetable(Player.Character));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSinkingLeapLetsGoTest,
	"Cataclysm.SinkingBarrowLeap.AfterTwoSecondsItBurstsByItself",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The key is never let go. At 1.9 seconds the player is still sunk; by 2.1 it has burst by itself, Crippling the
 * enemy 3 m away, and the movement key is on cooldown.
 */
bool FCataclysmSinkingLeapLetsGoTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	FCreature Near(World, FVector(3.0f * Metre, 0.0f, 0.0f), ECataclysmTeam::Monsters);
	UCataclysmMovementSkill* Leap = SinkingBarrowLeapOn(*this, Player, /*bWithTheLine=*/true);
	if (!Leap || !TestTrue(TEXT("set-up: Barrow Leap was pressed"), Press(Player.System, Leap)))
	{
		return false;
	}
	Wait(World, 1.9f);
	TestTrue(TEXT("AT 1.9 SECONDS THE PLAYER IS STILL SUNK"), Leap->IsSunk());
	Wait(World, 0.2f);
	TestFalse(TEXT("BY 2.1 SECONDS IT HAS BURST BY ITSELF"), Leap->IsSunk());
	TestTrue(TEXT("Crippling the enemy 3 m away"), UCataclysmSkillEffects::CrippleMultiplierOn(Near.Actor) < 1.0f);
	TestTrue(TEXT("and the movement key is on cooldown"), IsOnCooldown(Player.System, ECataclysmAbilitySlot::Movement));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSinkingLeapNoOtherSkillTest,
	"Cataclysm.SinkingBarrowLeap.WhileSunkNoOtherSkillCanBeUsed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * While the player is sunk a press of Skirmish is refused (Q16); once it has burst, the same press is made.
 */
bool FCataclysmSinkingLeapNoOtherSkillTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Leap = SinkingBarrowLeapOn(*this, Player, /*bWithTheLine=*/true);
	UCataclysmProjectileSkill* Skirmish = Grant<UCataclysmProjectileSkill>(
		Player.System, Player.Character, ECataclysmAbilitySlot::Special, SkirmishCell, SkirmishTags, TEXT("Skirmish"));
	if (!Leap || !TestNotNull(TEXT("set-up: Skirmish is granted"), Skirmish)
		|| !TestTrue(TEXT("set-up: Barrow Leap was pressed"), Press(Player.System, Leap))
		|| !TestTrue(TEXT("set-up: and the player sank"), Leap->IsSunk()))
	{
		return false;
	}
	TestFalse(TEXT("WHILE SUNK A PRESS OF SKIRMISH IS REFUSED"), Press(Player.System, Skirmish));
	LetGo(Leap);
	Wait(World, 0.1f);
	TestTrue(TEXT("ONCE IT HAS BURST THE SAME PRESS IS MADE"), Press(Player.System, Skirmish));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSinkingLeapControlTest,
	"Cataclysm.SinkingBarrowLeap.WithoutTheLineBarrowLeapLeaps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Without the line Barrow Leap aimed 8 m east leaps there: the player does not sink and lands more than 7 m out. */
bool FCataclysmSinkingLeapControlTest::RunTest(const FString&)
{
	using namespace CataclysmOrbitRingSinkTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FPlayer Player(World, FVector::ZeroVector);
	if (!TestTrue(TEXT("set-up: a player"), Player.IsUsable()))
	{
		return false;
	}
	UCataclysmMovementSkill* Leap = SinkingBarrowLeapOn(*this, Player, /*bWithTheLine=*/false);
	const FVector Was = Player.Where();
	if (!Leap || !TestTrue(TEXT("set-up: Barrow Leap was used"),
						   UseAimedAt(Player.System, Leap, Was + FVector(8.0f * Metre, 0.0f, 0.0f))))
	{
		return false;
	}
	TestEqual(TEXT("WITHOUT THE LINE THERE IS NO SINK"), Leap->HeldSinkSeconds(), 0.0f, 0.001f);
	TestFalse(TEXT("and the player is not sunk"), Leap->IsSunk());
	Wait(World, 0.5f);
	const float Went = FVector::Dist2D(Player.Where(), Was);
	TestTrue(FString::Printf(TEXT("IT LEAPS, MORE THAN 7 M (%.0f cm)"), Went), Went > 7.0f * Metre);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
