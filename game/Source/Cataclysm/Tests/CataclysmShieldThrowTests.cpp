// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/ScopeExit.h"
#include "Templates/UniquePtr.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Shield Bash throws the shield: WAR-SHD-H-1, ruled 2026-12-09 as "Your Shield Bash throws your shield up to 8
 * meters: it stuns its target, then ricochets to 2-3 more enemies within 8 meters, stunning each as the bash does",
 * reworded 2026-12-10 to state that stun's seconds: "stunning each for 1.5 seconds as the bash does".
 * `strike_thrown_metres` turns the swing into a throw (`UCataclysmStrikeSkill::ThrowTheBlow`), and
 * `projectile_bounces`, asked with the bash's own tags, gives the ricochets.
 *
 * EVERY CASE HAS ITS OWN LANE, 60 m from the next, and a user at the lane's start facing along +X. A strike used with
 * no player controller is aimed along its user's facing. The bash is Shield Bash's cell, verbatim from the Weapon
 * Skills sheet, with its tag cell, so a row scoped to `Item.Weapon.Shield, Element.War, Slot.Heavy` reaches it as the
 * workbook's row will.
 */
namespace CataclysmShieldThrowTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Shield Bash's cell and tags, verbatim from the Weapon Skills sheet. */
	constexpr const TCHAR* BashCell =
		TEXT("Radius=2.5; Angle=60; MaxTargets=1; Effect=Stun; StunSeconds=1.5; BlockedDamageWithin=3");
	constexpr const TCHAR* BashTags =
		TEXT("Item.Weapon.Shield, Element.War, Type.Strike, Type.Melee, Keyword.CC, Stat.Defense.Block, Slot.Heavy");

	/** The tag cell the batch session scopes a "Your Shield Bash" row by. */
	constexpr const TCHAR* BashRowTags = TEXT("Item.Weapon.Shield, Element.War, Slot.Heavy");

	/** Shield Bash's damage column. */
	constexpr float BashDamagePercent = 249.0f;

	/** One stat line of a row: which stat, which bucket, how much, and the tag cell that scopes it. */
	struct FLine
	{
		const TCHAR* Stat;
		ECataclysmStatBucket Bucket;
		float Value;
		const TCHAR* Tags;
	};

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FShieldBody
	{
		FShieldBody(UWorld* World, const FVector& Where)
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

		~FShieldBody()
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

		bool Stunned() const
		{
			return UCataclysmSkillEffects::IsStunned(Actor);
		}

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
		void Carry(const TArray<FLine>& Lines) const
		{
			TMap<FName, FCataclysmStatInputs> Inputs;
			for (const FLine& Line : Lines)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = Line.Bucket;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = Line.Value;
				Row.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Line.Tags);
				FCataclysmStatInputs& Stat = Inputs.FindOrAdd(FName(Line.Stat));
				Stat.Base = 0.0f;
				Stat.Modifiers.Add(Row);
			}
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** Shield Bash, granted on the heavy attack, dealing its sheet figure. */
		UCataclysmStrikeSkill* Bash() const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmStrikeSkill* Granted =
				Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = TEXT("Shield Bash");
				Granted->Params = UCataclysmSkillShapes::ParseParams(BashCell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(BashTags);
				Granted->DamagePercentOverride = BashDamagePercent;
			}
			return Granted;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/**
	 * Use the bash, and step whatever it threw until that says it has finished. False when the bash did not run. A
	 * bash that was swung throws nothing and has struck by the time the use returns.
	 */
	bool BashAndFly(const FShieldBody& User, UCataclysmStrikeSkill* Bash)
	{
		if (!Bash || !User.AbilitySystem->TryActivateAbility(
				Bash->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false))
		{
			return false;
		}
		ACataclysmProjectile* Shot = Bash->LastThrown.Get();
		for (int32 Steps = 0; Shot && Steps < 600 && !Shot->bFinished; ++Steps)
		{
			Shot->Step(1.0f / 60.0f);
		}
		return true;
	}

	/** The two lines WAR-SHD-H-1's row carries, the ricochets at this count; none when the count is below nought. */
	TArray<FLine> ThrowLines(float Ricochets, const TCHAR* Tags = BashRowTags)
	{
		TArray<FLine> Lines = {{UCataclysmStrikeSkill::StrikeThrownMetresStat, ECataclysmStatBucket::Flat, 8.0f, Tags}};
		if (Ricochets > 0.0f)
		{
			Lines.Add({UCataclysmProjectileSkill::ProjectileBouncesStat, ECataclysmStatBucket::Flat, Ricochets, Tags});
		}
		return Lines;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldThrowStrikesTheFirstEnemyTest,
	"Cataclysm.ShieldThrow.AThrownBashStrikesAndStunsTheFirstEnemyAlongTheAimAndNothingBesideIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShieldThrowStrikesTheFirstEnemyTest::RunTest(const FString&)
{
	using namespace CataclysmShieldThrowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// CONTROL: NO ROW. An enemy 6 m along the aim stands outside the bash's 2.5 m reach and is untouched.
	{
		FShieldBody User(World, FVector(0.0f, 0.0f, 0.0f));
		FShieldBody Far(World, FVector(6.0f * Metre, 0.0f, 0.0f));
		TestTrue(TEXT("set-up: the control's bash ran"), BashAndFly(User, User.Bash()));
		TestEqual(TEXT("control: with no row, an enemy 6 m away loses nothing"), Far.Lost(), 0.0f, 0.001f);
		TestFalse(TEXT("control: and is not stunned"), Far.Stunned());
	}

	// THE ROW: the bash is thrown 8 m. The enemy 6 m along the aim is struck and stunned.
	{
		const float Y = LaneApart;
		FShieldBody User(World, FVector(0.0f, Y, 0.0f));
		FShieldBody Far(World, FVector(6.0f * Metre, Y, 0.0f));
		User.Carry(ThrowLines(0.0f));
		UCataclysmStrikeSkill* Bash = User.Bash();
		if (!TestTrue(TEXT("set-up: the thrown bash ran"), BashAndFly(User, Bash)))
		{
			return false;
		}
		TestTrue(TEXT("the bash threw something"), Bash->LastThrown.IsValid());
		TestTrue(TEXT("a thrown bash strikes the enemy 6 m along the aim"), Far.Lost() > 0.0f);
		TestTrue(TEXT("and stuns it, as the bash does"), Far.Stunned());
	}

	// TWO ENEMIES SIDE BY SIDE, the same distance along the aim and 0.6 m apart. The shield touches both in one step
	// and strikes the first: a bash states one target. A blast where it stops would strike both.
	{
		const float Y = 2.0f * LaneApart;
		FShieldBody User(World, FVector(0.0f, Y, 0.0f));
		FShieldBody Left(World, FVector(6.0f * Metre, Y + 0.3f * Metre, 0.0f));
		FShieldBody Right(World, FVector(6.0f * Metre, Y - 0.3f * Metre, 0.0f));
		User.Carry(ThrowLines(0.0f));
		if (!TestTrue(TEXT("set-up: the side-by-side bash ran"), BashAndFly(User, User.Bash())))
		{
			return false;
		}
		const int32 Struck = (Left.Lost() > 0.0f ? 1 : 0) + (Right.Lost() > 0.0f ? 1 : 0);
		TestEqual(TEXT("of two enemies side by side, the thrown shield strikes exactly one: no blast where it stops"),
				  Struck, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldThrowRicochetsTest,
	"Cataclysm.ShieldThrow.ItRicochetsToTheNearestEnemyWithinEightMetresAndStunsEach",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShieldThrowRicochetsTest::RunTest(const FString&)
{
	using namespace CataclysmShieldThrowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A CHAIN: A, B, C and D 5 m apart along the aim, A 6 m from the user. E is 9 m to the side of A, and more than
	// 8 m from every other enemy, so no ricochet can reach it.
	int32 LanesUsed = 0;
	const auto Chain = [&](float Ricochets, TArray<bool>& OutStruck, TArray<bool>& OutStunned, bool& bOutRan)
	{
		const float Y = LaneApart * LanesUsed++;
		FShieldBody User(World, FVector(0.0f, Y, 0.0f));
		TArray<TUniquePtr<FShieldBody>> Enemies;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Enemies.Add(MakeUnique<FShieldBody>(World, FVector((6.0f + 5.0f * Index) * Metre, Y, 0.0f)));
		}
		Enemies.Add(MakeUnique<FShieldBody>(World, FVector(6.0f * Metre, Y + 9.0f * Metre, 0.0f)));
		User.Carry(ThrowLines(Ricochets));
		bOutRan = BashAndFly(User, User.Bash());
		OutStruck.Reset();
		OutStunned.Reset();
		for (const TUniquePtr<FShieldBody>& Enemy : Enemies)
		{
			OutStruck.Add(Enemy->Lost() > 0.0f);
			OutStunned.Add(Enemy->Stunned());
		}
	};

	TArray<bool> Struck;
	TArray<bool> Stunned;
	bool bRan = false;

	Chain(2.0f, Struck, Stunned, bRan);
	if (!TestTrue(TEXT("set-up: the bash with two ricochets ran"), bRan))
	{
		return false;
	}
	TestTrue(TEXT("two ricochets: A, the first, is struck"), Struck[0]);
	TestTrue(TEXT("and B, the first ricochet"), Struck[1]);
	TestTrue(TEXT("and C, the second"), Struck[2]);
	TestFalse(TEXT("and D is not: one target and two ricochets is three"), Struck[3]);
	TestFalse(TEXT("and E, 9 m from every enemy, is never struck"), Struck[4]);
	TestTrue(TEXT("A is stunned"), Stunned[0]);
	TestTrue(TEXT("B is stunned: every ricochet stuns as the bash does"), Stunned[1]);
	TestTrue(TEXT("C is stunned"), Stunned[2]);
	TestFalse(TEXT("D is not stunned"), Stunned[3]);

	// CONTROL: THREE RICOCHETS REACH D, so the count above is the row's and not the chain's end.
	Chain(3.0f, Struck, Stunned, bRan);
	if (!TestTrue(TEXT("set-up: the bash with three ricochets ran"), bRan))
	{
		return false;
	}
	TestTrue(TEXT("control: three ricochets strike D"), Struck[3]);
	TestFalse(TEXT("control: and still never E"), Struck[4]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldThrowDealsWhatTheSwingDealsTest,
	"Cataclysm.ShieldThrow.AThrownHitDealsWhatTheSwungHitDeals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShieldThrowDealsWhatTheSwingDealsTest::RunTest(const FString&)
{
	using namespace CataclysmShieldThrowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// SWUNG: no row, an enemy 1 m along the aim, inside the bash's reach.
	float Swung = 0.0f;
	{
		FShieldBody User(World, FVector(0.0f, 0.0f, 0.0f));
		FShieldBody Near(World, FVector(1.0f * Metre, 0.0f, 0.0f));
		TestTrue(TEXT("set-up: the swung bash ran"), BashAndFly(User, User.Bash()));
		Swung = Near.Lost();
	}

	// THROWN: the row, an enemy 6 m along the aim.
	float Thrown = 0.0f;
	{
		const float Y = LaneApart;
		FShieldBody User(World, FVector(0.0f, Y, 0.0f));
		FShieldBody Far(World, FVector(6.0f * Metre, Y, 0.0f));
		User.Carry(ThrowLines(0.0f));
		TestTrue(TEXT("set-up: the thrown bash ran"), BashAndFly(User, User.Bash()));
		Thrown = Far.Lost();
	}

	if (!TestTrue(TEXT("set-up: the swung bash struck"), Swung > 0.0f))
	{
		return false;
	}
	// WITHIN 1, against a gap the wrong pricing would make: a throw priced at 100% instead of the bash's 249% would
	// lose about 60% of the swung figure, which is hundreds of points at 100 attack damage.
	TestEqual(TEXT("a thrown hit deals what the swung hit deals, within 1"), Thrown, Swung, 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldThrowRowForAnotherSlotTest,
	"Cataclysm.ShieldThrow.ARowScopedToAnotherSlotLeavesTheBashASwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShieldThrowRowForAnotherSlotTest::RunTest(const FString&)
{
	using namespace CataclysmShieldThrowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FShieldBody User(World, FVector::ZeroVector);
	FShieldBody Near(World, FVector(1.0f * Metre, 0.0f, 0.0f));
	FShieldBody Far(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	User.Carry(ThrowLines(2.0f, TEXT("Item.Weapon.Shield, Element.War, Slot.Special")));
	UCataclysmStrikeSkill* Bash = User.Bash();
	if (!TestTrue(TEXT("set-up: the bash ran"), BashAndFly(User, Bash)))
	{
		return false;
	}
	TestFalse(TEXT("a row scoped to the Special slot throws nothing for the heavy attack"),
			  Bash->LastThrown.IsValid());
	TestTrue(TEXT("the bash is swung: the enemy 1 m away is struck"), Near.Lost() > 0.0f);
	TestEqual(TEXT("and the enemy 6 m away is not"), Far.Lost(), 0.0f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldThrowCarriesModifiersTest,
	"Cataclysm.ShieldThrow.EveryRicochetCarriesTheBashsOwnModifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShieldThrowCarriesModifiersTest::RunTest(const FString&)
{
	using namespace CataclysmShieldThrowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	// A, B AND C 5 m APART, A 6 m from the user, and two ricochets. The case carries 50% increased attack damage on a
	// line scoped to the bash; the control carries the same line scoped to the Special slot, which does not reach
	// the bash. The two differ only in whose tags the increase asks for. The owner's rule: an effect reaches every
	// instance of the skill, so every ricochet carries the increase.
	int32 LanesUsed = 0;
	const auto Losses = [&](const TCHAR* IncreaseTags, TArray<float>& OutLost)
	{
		const float Y = LaneApart * LanesUsed++;
		FShieldBody User(World, FVector(0.0f, Y, 0.0f));
		TArray<TUniquePtr<FShieldBody>> Enemies;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Enemies.Add(MakeUnique<FShieldBody>(World, FVector((6.0f + 5.0f * Index) * Metre, Y, 0.0f)));
		}
		TArray<FLine> Lines = ThrowLines(2.0f);
		Lines.Add({TEXT("attack_damage"), ECataclysmStatBucket::Increased, 50.0f, IncreaseTags});
		User.Carry(Lines);
		const bool bRan = BashAndFly(User, User.Bash());
		OutLost.Reset();
		for (const TUniquePtr<FShieldBody>& Enemy : Enemies)
		{
			OutLost.Add(Enemy->Lost());
		}
		return bRan;
	};

	TArray<float> Plain;
	TArray<float> Raised;
	if (!TestTrue(TEXT("set-up: the control's bash ran"),
				  Losses(TEXT("Item.Weapon.Shield, Element.War, Slot.Special"), Plain))
		|| !TestTrue(TEXT("set-up: the case's bash ran"), Losses(BashRowTags, Raised)))
	{
		return false;
	}
	const TCHAR* Names[] = {TEXT("A"), TEXT("B"), TEXT("C")};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (!TestTrue(FString::Printf(TEXT("set-up: control enemy %s lost health"), Names[Index]),
					  Plain[Index] > 0.0f))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("enemy %s loses 1.5 times what it loses without the increase"),
								  Names[Index]),
				  Raised[Index] / Plain[Index], 1.5f, 0.01f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShieldThrowDrawsTheShieldTest,
	"Cataclysm.ShieldThrow.TheThrownShieldDrawsTheShieldsMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmShieldThrowDrawsTheShieldTest::RunTest(const FString&)
{
	using namespace CataclysmShieldThrowTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FShieldBody User(World, FVector::ZeroVector);
	User.Carry(ThrowLines(0.0f));
	UCataclysmStrikeSkill* Bash = User.Bash();
	if (!Bash || !TestTrue(TEXT("set-up: the bash ran"), User.AbilitySystem->TryActivateAbility(
			Bash->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false)))
	{
		return false;
	}

	// READ IN THE AIR, before it is stepped: nothing stands in front of it, so it flies its 8 m and finishes.
	ACataclysmProjectile* Shot = Bash->LastThrown.Get();
	if (!TestNotNull(TEXT("the bash threw something"), Shot))
	{
		return false;
	}

	// THE MESH DT_WeaponMeshes NAMES FOR THE SHIELD, which is the one the left hand draws. It is gitignored art
	// (`game/Content/Medieval_Weapons/`), so a checkout without it loads none, and then only the projectile's own
	// effect is drawn and this half cannot be checked.
	float Scale = 1.0f;
	const UStaticMesh* Expected = UCataclysmWeaponMeshes::MeshFor(
		UCataclysmWeaponMeshes::LoadTable(), FName(TEXT("Weapon_Shield")), Scale);
	if (!Expected)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the shield's mesh did not load (no Medieval_Weapons art in this checkout), so which mesh the thrown "
				 "shield draws was not checked"));
		return true;
	}
	TestTrue(TEXT("the thrown shield has a body"), Shot->PlaceholderBody != nullptr);
	TestTrue(TEXT("and it draws the shield's own mesh"),
			 Shot->PlaceholderBody && Shot->PlaceholderBody->GetStaticMesh() == Expected);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
