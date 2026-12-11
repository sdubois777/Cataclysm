// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Templates/UniquePtr.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Malefice seeks: DEM-WND-H-6, ruled by the coordinating session 2026-12-09, "Malefice seeks: it turns toward the nearest
 * cursed enemy ahead of it within 20 meters that it can still reach". `projectile_seeks_cursed_metres`, asked with
 * Malefice's own tags, gives each projectile of its use a reach (`UCataclysmProjectileSkill::SeeksCursedWithRowsCm`), and
 * the projectile turns toward the nearest cursed enemy ahead of it each sub-step, by at most 360 degrees a second
 * (`ACataclysmProjectile::TurnTowardWhatItSeeks`).
 *
 * EVERY CASE HAS A WORLD OF ITS OWN, a user at the origin facing along +X, and enemies placed in metres. A skill used with
 * no player controller is aimed its whole range along its user's facing, and Malefice flies its whole 14 m. Malefice is its
 * cell and tag cell verbatim from the Weapon Skills sheet. An enemy is cursed by a `Status.Debuff.` tag on it, which is
 * what `UCataclysmSkillEffects::CursesOn` reads. Every projectile is stepped a sixtieth of a second at a time. NO BLOW
 * CRITS: the roll is pinned after each world is made.
 *
 * THE LAYOUTS WERE SIMULATED BEFORE THIS WAS WRITTEN (the same step order, search interval, turn cap and contact width as
 * the code), so each case's enemy stands where the seek reaches it and the straight flight does not, with room either way.
 */
namespace CataclysmProjectileSeekTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float Sixtieth = 1.0f / 60.0f;

	/** Malefice's cell and tags, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* MaleficeCell = TEXT("Range=14; Radius=1; Speed=2600; Burn=1; SpreadCurses=2");
	constexpr const TCHAR* MaleficeTags = TEXT("Item.Weapon.Wand, Element.Demonic, Type.Spell, Type.Projectile, "
											   "Type.Debuff, Keyword.DoT.Burn, Type.Ranged, Slot.Heavy");

	/** The tag cell a "Malefice" row is scoped by. */
	constexpr const TCHAR* MaleficeRowTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Heavy");

	/** The same cell with the special slot in place of the heavy one: a row for another of the Wand's skills. */
	constexpr const TCHAR* WandSpecialRowTags = TEXT("Item.Weapon.Wand, Element.Demonic, Slot.Special");

	/** One flat stat line of a row, scoped by a tag cell. */
	struct FLine
	{
		const TCHAR* Stat;
		float Value;
		const TCHAR* Tags = MaleficeRowTags;
	};

	/** The seek line at the row's 20 m, scoped to Malefice unless told otherwise. */
	FLine Seeks(const TCHAR* Tags = MaleficeRowTags)
	{
		return {UCataclysmProjectileSkill::ProjectileSeeksCursedMetresStat, 20.0f, Tags};
	}

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FSeekBody
	{
		FSeekBody(UWorld* World, const FVector& Where)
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
			Actor->SetActorLocation(Where);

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

		~FSeekBody()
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

		/** Lay a tag on it, as a curse or a burn lays one. */
		void Carry(const TCHAR* Tag) const
		{
			AbilitySystem->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName(Tag)));
		}

		/** Take that tag off it again. */
		void Lose(const TCHAR* Tag) const
		{
			AbilitySystem->RemoveLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName(Tag)));
		}

		/** Replace the stat lines with these, as a row's, each flat and scoped by its tag cell. No base on any stat. */
		void Wear(const TArray<FLine>& Lines) const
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
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** Malefice, granted on the heavy slot, dealing 100% of weapon damage. */
		UCataclysmProjectileSkill* Malefice() const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = TEXT("Malefice");
				Granted->Params = UCataclysmSkillShapes::ParseParams(MaleficeCell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(MaleficeTags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A point on the floor, in metres. */
	FVector At(float XMetres, float YMetres)
	{
		return FVector(XMetres * Metre, YMetres * Metre, 0.0f);
	}

	/** The heading on the ground plane, in degrees from +X. */
	float DegreesOf(const FVector& Direction)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	}

	/** Every projectile this actor fired, split swords included. */
	TArray<ACataclysmProjectile*> FiredBy(UWorld* World, const AActor* Firer)
	{
		TArray<ACataclysmProjectile*> Found;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() == Firer)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** Step every projectile this actor fired, split swords included, until all have finished. */
	void FlyAllOf(UWorld* World, const AActor* Firer)
	{
		for (int32 Steps = 0; Steps < 1200; ++Steps)
		{
			bool bAnyFlew = false;
			for (ACataclysmProjectile* Shot : FiredBy(World, Firer))
			{
				if (!Shot->bFinished)
				{
					Shot->Step(Sixtieth);
					bAnyFlew = true;
				}
			}
			if (!bAnyFlew)
			{
				return;
			}
		}
	}

	/**
	 * One world: a user wearing `Lines`, enemies standing at `Enemies`, each carrying the tag beside it (none for an
	 * empty string). `Use` is called with the world, the user, the enemies and the bolt Malefice fired, and does the
	 * case's flying and checking. False when the world, the skill or its use could not be made.
	 */
	using FUse = TFunctionRef<void(UWorld*, FSeekBody&, TArray<TUniquePtr<FSeekBody>>&, ACataclysmProjectile*)>;

	bool UseMalefice(const TArray<FLine>& Lines, const TArray<TPair<FVector, const TCHAR*>>& Enemies, FUse Use)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FSeekBody User(World, FVector::ZeroVector);
		TArray<TUniquePtr<FSeekBody>> Standing;
		for (const TPair<FVector, const TCHAR*>& One : Enemies)
		{
			Standing.Add(MakeUnique<FSeekBody>(World, One.Key));
			if (One.Value && *One.Value)
			{
				Standing.Last()->Carry(One.Value);
			}
		}
		User.Wear(Lines);
		UCataclysmProjectileSkill* Skill = User.Malefice();
		if (!Skill || !User.AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false))
		{
			return false;
		}
		const TArray<ACataclysmProjectile*> Fired = FiredBy(World, User.Actor);
		if (Fired.Num() != 1)
		{
			return false;
		}
		Use(World, User, Standing, Fired[0]);
		return true;
	}

	constexpr const TCHAR* Shred = TEXT("Status.Debuff.Shred");
	constexpr const TCHAR* Cripple = TEXT("Status.Debuff.Cripple");
	constexpr const TCHAR* Burning = TEXT("Keyword.DoT.Burn");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekTurnsOntoTest,
	"Cataclysm.ProjectileSeek.ItTurnsOntoACursedEnemyOffItsLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekTurnsOntoTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// A CURSED ENEMY 6 m ALONG AND 4 m TO THE SIDE, 34 degrees off the aim: a straight bolt passes it by 3.3 m.
	const TArray<TPair<FVector, const TCHAR*>> Shredded = {{At(6.0f, 4.0f), Shred}};
	float Lost = -1.0f;
	auto FlyAndRead = [&Lost](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>& Enemies,
							  ACataclysmProjectile*)
	{
		FlyAllOf(World, User.Actor);
		Lost = Enemies[0]->Lost();
	};

	// CONTROL: NO ROW. The bolt flies straight on and passes the enemy.
	TestTrue(TEXT("set-up: Malefice ran with no row"), UseMalefice({}, Shredded, FlyAndRead));
	TestEqual(TEXT("control, no row: the cursed enemy off its line is not struck"), Lost, 0.0f);

	// CONTROL: THE LINE SCOPED TO THE WAND'S SPECIAL SLOT, NOT MALEFICE'S. It does not reach Malefice.
	TestTrue(TEXT("set-up: Malefice ran carrying a line for another slot"),
		UseMalefice({Seeks(WandSpecialRowTags)}, Shredded, FlyAndRead));
	TestEqual(TEXT("control, a line for another slot: the enemy is not struck"), Lost, 0.0f);

	// THE ROW: the bolt turns onto the enemy and strikes it.
	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), UseMalefice({Seeks()}, Shredded, FlyAndRead));
	TestTrue(TEXT("the seek: the cursed enemy off its line is struck"), Lost > 0.0f);

	// CRIPPLE IS A CURSE, ruled 2026-12-09 (A): a War skill's cripple makes Malefice seek its target.
	TestTrue(TEXT("set-up: Malefice ran carrying the seek, the enemy crippled"),
		UseMalefice({Seeks()}, {{At(6.0f, 4.0f), Cripple}}, FlyAndRead));
	TestTrue(TEXT("the seek: a crippled enemy off its line is struck"), Lost > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekCursedOnlyTest,
	"Cataclysm.ProjectileSeek.ItSeeksACursedEnemyAndNotANearerOneThatOnlyBurns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekCursedOnlyTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// U, BURNING AND NOT CURSED, 5 m along and 3 m to one side; C, CURSED, 8 m along and 3.5 m to the other. U is nearer.
	const TArray<TPair<FVector, const TCHAR*>> Enemies = {{At(5.0f, -3.0f), Burning}, {At(8.0f, 3.5f), Shred}};
	float LostU = -1.0f;
	float LostC = -1.0f;
	auto FlyAndRead = [&](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>& Standing, ACataclysmProjectile*)
	{
		FlyAllOf(World, User.Actor);
		LostU = Standing[0]->Lost();
		LostC = Standing[1]->Lost();
	};

	TestTrue(TEXT("set-up: Malefice ran with no row"), UseMalefice({}, Enemies, FlyAndRead));
	TestEqual(TEXT("control, no row: the burning enemy is not struck"), LostU, 0.0f);
	TestEqual(TEXT("control, no row: the cursed enemy is not struck"), LostC, 0.0f);

	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), UseMalefice({Seeks()}, Enemies, FlyAndRead));
	TestEqual(TEXT("the seek: a burn is not a curse, so the nearer burning enemy is not sought"), LostU, 0.0f);
	TestTrue(TEXT("the seek: the cursed enemy is struck"), LostC > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekTurnRateTest,
	"Cataclysm.ProjectileSeek.ItTurnsNoFasterThanItsFigure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekTurnRateTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// A CURSED ENEMY 68 DEGREES OFF THE AIM. One step of a tenth of a second turns the bolt by the most it may turn in
	// that time, 36 degrees, and not all the way.
	constexpr float Seconds = 0.1f;
	const float Most = ACataclysmProjectile::SeekTurnDegreesPerSecond * Seconds;
	float Turned = -1.0f;
	auto OneStep = [&Turned, Seconds](UWorld*, FSeekBody&, TArray<TUniquePtr<FSeekBody>>&, ACataclysmProjectile* Shot)
	{
		Shot->Step(Seconds);
		Turned = DegreesOf(Shot->TravelDirection());
	};

	TestTrue(TEXT("set-up: Malefice ran carrying the seek, nothing cursed"),
		UseMalefice({Seeks()}, {{At(2.0f, 5.0f), TEXT("")}}, OneStep));
	TestEqual(TEXT("control, nothing cursed: it does not turn"), Turned, 0.0f, 0.01f);

	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), UseMalefice({Seeks()}, {{At(2.0f, 5.0f), Shred}}, OneStep));
	TestEqual(TEXT("the seek: it turns by its figure times the step, 36 degrees, toward the enemy"), Turned, Most, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekReachTest,
	"Cataclysm.ProjectileSeek.ItIgnoresACursedEnemyItCannotReach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekReachTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// A CURSED ENEMY 15 m ALONG AND 3 m TO THE SIDE: inside the row's 20 m, but always further than the range the bolt has
	// left (ruled 2026-12-09, judgement (b)), so it never turns toward it.
	float Heading = -1.0f;
	float Lost = -1.0f;
	const bool bRan = UseMalefice({Seeks()}, {{At(15.0f, 3.0f), Shred}},
		[&](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>& Standing, ACataclysmProjectile* Shot)
		{
			FlyAllOf(World, User.Actor);
			Heading = DegreesOf(Shot->TravelDirection());
			Lost = Standing[0]->Lost();
		});
	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), bRan);
	TestEqual(TEXT("an enemy beyond the range it has left: it flies straight"), Heading, 0.0f, 0.01f);
	TestEqual(TEXT("an enemy beyond the range it has left: it is not struck"), Lost, 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekAheadTest,
	"Cataclysm.ProjectileSeek.ItIgnoresACursedEnemyBehindIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekAheadTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// A CURSED ENEMY 3 m BEHIND THE CASTER and 1 m to the side, 162 degrees off the aim: not ahead (ruled 2026-12-09,
	// judgement (a)), so the aim still decides where the bolt goes.
	float Heading = -1.0f;
	const bool bRan = UseMalefice({Seeks()}, {{At(-3.0f, 1.0f), Shred}},
		[&Heading](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>&, ACataclysmProjectile* Shot)
		{
			FlyAllOf(World, User.Actor);
			Heading = DegreesOf(Shot->TravelDirection());
		});
	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), bRan);
	TestEqual(TEXT("an enemy behind it: it flies straight"), Heading, 0.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekRepickTest,
	"Cataclysm.ProjectileSeek.ItTurnsToTheNextWhenItsTargetLosesItsCurse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekRepickTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// A, CURSED, 5 m along and 3 m to one side; B, CURSED, 8 m along and 1.5 m to the other. A is nearer and is sought.
	const TArray<TPair<FVector, const TCHAR*>> Enemies = {{At(5.0f, 3.0f), Shred}, {At(8.0f, -1.5f), Shred}};
	float LostA = -1.0f;
	float LostB = -1.0f;
	bool bSoughtA = false;
	auto Fly = [&](bool bTakeACurse)
	{
		return [&, bTakeACurse](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>& Standing,
								ACataclysmProjectile* Shot)
		{
			Shot->Step(Sixtieth);
			Shot->Step(Sixtieth);
			bSoughtA = Shot->SoughtEnemy() == Standing[0]->Actor;
			if (bTakeACurse)
			{
				Standing[0]->Lose(Shred);
			}
			FlyAllOf(World, User.Actor);
			LostA = Standing[0]->Lost();
			LostB = Standing[1]->Lost();
		};
	};

	// CONTROL: A KEEPS ITS CURSE. The bolt keeps it as its target and strikes it.
	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), UseMalefice({Seeks()}, Enemies, Fly(false)));
	TestTrue(TEXT("control: the nearer cursed enemy is the one sought"), bSoughtA);
	TestTrue(TEXT("control, A keeps its curse: A is struck"), LostA > 0.0f);
	TestEqual(TEXT("control, A keeps its curse: B is not"), LostB, 0.0f);

	// A LOSES ITS CURSE AFTER TWO STEPS: the bolt turns to B.
	TestTrue(TEXT("set-up: Malefice ran carrying the seek, again"), UseMalefice({Seeks()}, Enemies, Fly(true)));
	TestTrue(TEXT("A was sought before it lost its curse"), bSoughtA);
	TestEqual(TEXT("A lost its curse: A is not struck"), LostA, 0.0f);
	TestTrue(TEXT("A lost its curse: the bolt turned to B and struck it"), LostB > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekLobTest,
	"Cataclysm.ProjectileSeek.ALobbedShotNeverSeeks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekLobTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FSeekBody User(World, FVector::ZeroVector);
	FSeekBody Cursed(World, At(4.0f, 3.0f));
	Cursed.Carry(Shred);

	// A LOBBED SHOT GIVEN THE ROW'S REACH, aimed 8 m along, with a cursed enemy 37 degrees off its line. It must land where
	// it was aimed (ruled 2026-10-01 for the pull, and 2026-12-09 for the seek).
	ACataclysmProjectile* Lob = ACataclysmProjectile::Fire(User.Actor, FVector::ZeroVector, At(8.0f, 0.0f), 20.0f, 0.0f, 0,
		false, 0.0f, FGameplayTagContainer(), false, /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/0.75f);
	if (!TestNotNull(TEXT("set-up: a lobbed shot"), Lob))
	{
		return false;
	}
	Lob->SeeksCursedWithinCm = 20.0f * Metre;
	TestFalse(TEXT("a lobbed shot does not seek"), Lob->StillSeeks());
	for (int32 Steps = 0; Steps < 20 && !Lob->bFinished; ++Steps)
	{
		Lob->Step(Sixtieth);
		TestEqual(TEXT("a lobbed shot keeps its heading"), Lob->TravelDirection().Y, 0.0, 0.0001);
	}
	TestNull(TEXT("a lobbed shot seeks no enemy"), Lob->SoughtEnemy());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekRangeTest,
	"Cataclysm.ProjectileSeek.ItStillFliesItsRangeAlongTheCurve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekRangeTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// A CURSED ENEMY 5 m ALONG AND 7 m TO THE SIDE, which loses its curse after seven steps: the bolt has turned 42 degrees
	// by then and flies on, straight again, to the end of its range. The range is the distance flown, so the path is 14 m
	// and the line from where it started to where it stopped is shorter: 18 cm shorter, simulated, so the check allows 10.
	float Path = 0.0f;
	float Chord = 0.0f;
	float Heading = 0.0f;
	const bool bRan = UseMalefice({Seeks()}, {{At(5.0f, 7.0f), Shred}},
		[&](UWorld*, FSeekBody&, TArray<TUniquePtr<FSeekBody>>& Standing, ACataclysmProjectile* Shot)
		{
			const FVector Start = Shot->StartedAt;
			FVector Last = Shot->GetActorLocation();
			for (int32 Steps = 0; Steps < 600 && !Shot->bFinished; ++Steps)
			{
				if (Steps == 7)
				{
					Standing[0]->Lose(Shred);
				}
				Shot->Step(Sixtieth);
				const FVector Now = Shot->GetActorLocation();
				Path += FVector::Dist2D(Last, Now);
				Last = Now;
			}
			Chord = FVector::Dist2D(Start, Last);
			Heading = DegreesOf(Shot->TravelDirection());
		});
	TestTrue(TEXT("set-up: Malefice ran carrying the seek"), bRan);
	TestTrue(TEXT("set-up: the bolt turned before the curse was taken"), Heading > 30.0f);
	TestEqual(TEXT("the path it flew is its whole range, 14 m"), Path, 14.0f * Metre, 1.0f);
	TestTrue(TEXT("the line from start to stop is shorter than the path: it did not fly further to make up the curve"),
		Chord < Path - 10.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekStopsAtFirstStrikeTest,
	"Cataclysm.ProjectileSeek.ItStopsSeekingAtItsFirstStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekStopsAtFirstStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// THE RICOCHET ROW AND THE SEEK. The bolt strikes A on its line and glances to B, 4 m to the side. Ruled 2026-12-09
	// (C1): after its first strike it no longer seeks, and the glance goes where the ricochet rule sends it.
	//
	// THIS IS A CHECK OF ITS STATE AND NOT OF WHERE IT GOES. A glance sets the range left to the distance to the enemy it
	// glances to, and a seek reaches no further than the range left (judgement (b)), so an enemy a seek after a glance
	// could reach is nearer than that enemy, and the glance would have chosen it. Where the bolt goes cannot tell the two
	// rules apart; whether it still seeks can.
	bool bSeekingBefore = false;
	bool bSeekingAfter = true;
	bool bFlyingAfter = false;
	const AActor* SoughtAfter = nullptr;
	float LostA = -1.0f;
	float LostB = -1.0f;
	const bool bRan = UseMalefice({Seeks(), {UCataclysmProjectileSkill::ProjectileBouncesStat, 1.0f}},
		{{At(6.0f, 0.0f), TEXT("")}, {At(6.0f, -4.0f), TEXT("")}},
		[&](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>& Standing, ACataclysmProjectile* Shot)
		{
			Shot->Step(Sixtieth);
			bSeekingBefore = Shot->StillSeeks();
			for (int32 Steps = 0; Steps < 600 && !Shot->bFinished && Standing[0]->Lost() <= 0.0f; ++Steps)
			{
				Shot->Step(Sixtieth);
			}
			bFlyingAfter = !Shot->bFinished;
			Shot->Step(Sixtieth);
			bSeekingAfter = Shot->StillSeeks();
			SoughtAfter = Shot->SoughtEnemy();
			FlyAllOf(World, User.Actor);
			LostA = Standing[0]->Lost();
			LostB = Standing[1]->Lost();
		});
	TestTrue(TEXT("set-up: Malefice ran carrying the seek and a ricochet"), bRan);
	TestTrue(TEXT("before its first strike it seeks"), bSeekingBefore);
	TestTrue(TEXT("set-up: it struck A and flew on, glancing"), bFlyingAfter);
	TestFalse(TEXT("after its first strike it no longer seeks"), bSeekingAfter);
	TestNull(TEXT("after its first strike it seeks no enemy"), SoughtAfter);
	TestTrue(TEXT("A is struck"), LostA > 0.0f);
	TestTrue(TEXT("the glance reached B"), LostB > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmProjectileSeekSplitSwordTest,
	"Cataclysm.ProjectileSeek.ASplitProjectileDoesNotSeek",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmProjectileSeekSplitSwordTest::RunTest(const FString&)
{
	using namespace CataclysmProjectileSeekTest;

	// THE SPLIT ROW AND THE SEEK. The bolt stops on A, uncursed, 6 m along, and splits in two at +20 and -20 degrees. Only
	// then is C cursed, 4 m past where it stopped at 50 degrees: 30 degrees off the +20 projectile's way and 2 m off its
	// line, so a projectile that sought would turn onto it and one that does not passes it. Ruled 2026-12-09 (C2): a
	// projectile made by a split does not seek. C is cursed late so the bolt before its split does not seek it.
	int32 Projectiles = 0;
	int32 Split = 0;
	int32 GivenTheReach = 0;
	int32 Seeking = 0;
	TArray<float> Headings;
	float LostC = -1.0f;
	const bool bRan = UseMalefice({Seeks(), {UCataclysmProjectileSkill::ProjectileSplitCountStat, 2.0f}},
		{{At(6.0f, 0.0f), TEXT("")}, {At(30.0f, 30.0f), TEXT("")}},
		[&](UWorld* World, FSeekBody& User, TArray<TUniquePtr<FSeekBody>>& Standing, ACataclysmProjectile* Shot)
		{
			for (int32 Steps = 0; Steps < 600 && !Shot->bFinished; ++Steps)
			{
				Shot->Step(Sixtieth);
			}
			const FVector Stop = Shot->GetActorLocation();
			Standing[1]->Actor->SetActorLocation(
				Stop + FVector(1.0, 0.0, 0.0).RotateAngleAxis(50.0f, FVector::UpVector) * (4.0f * Metre));
			Standing[1]->Carry(Shred);
			for (ACataclysmProjectile* One : FiredBy(World, User.Actor))
			{
				++Projectiles;
				if (One->IsASplitSword())
				{
					++Split;
					GivenTheReach += One->SeeksCursedWithinCm > 0.0f ? 1 : 0;
					Seeking += One->StillSeeks() ? 1 : 0;
				}
			}
			FlyAllOf(World, User.Actor);
			for (ACataclysmProjectile* One : FiredBy(World, User.Actor))
			{
				if (One->IsASplitSword())
				{
					Headings.Add(DegreesOf(One->TravelDirection()));
				}
			}
			LostC = Standing[1]->Lost();
		});
	TestTrue(TEXT("set-up: Malefice ran carrying the seek and a split of 2"), bRan);
	TestEqual(TEXT("set-up: three projectiles flew, the bolt and its two"), Projectiles, 3);
	TestEqual(TEXT("set-up: two of them were made by its split"), Split, 2);
	TestEqual(TEXT("each projectile of the split is given the reach, as every projectile of a use is"), GivenTheReach, 2);
	TestEqual(TEXT("and neither seeks"), Seeking, 0);
	Headings.Sort();
	if (TestEqual(TEXT("set-up: both split projectiles were read"), Headings.Num(), 2))
	{
		TestEqual(TEXT("one flew its spread's -20 degrees and did not turn"), Headings[0], -20.0f, 0.5f);
		TestEqual(TEXT("the other flew +20 degrees and did not turn"), Headings[1], 20.0f, 0.5f);
	}
	TestEqual(TEXT("the enemy cursed after the split is not struck"), LostC, 0.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
