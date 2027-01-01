// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A projectile skill that throws its weapon draws that weapon's mesh in flight. The owner, 2026-12-09: "yes, draw sword
 * models on thrown swords", then "yes, draw the dagger and axes too". The coordinating session ruled, as judgements, that
 * the mesh is drawn at the hand's scale, tip first, flat side up to the top-down camera, with no spin
 * (`UCataclysmProjectileSkill::DrawTheThrownWeapon`, `UCataclysmWeaponMeshes::ThrownFor`). The one exception, ruled
 * the same day: the two skills whose text says the greataxe is hurled "spinning" turn it flat about the vertical,
 * centred on the shot, two turns a second (`UCataclysmProjectileSkill::SpinningThrowRows`).
 *
 * TWO HALVES. The turn, the placement and which skills throw a weapon need only DT_WeaponMeshes and DT_WeaponSkills,
 * which are in git, so they are checked everywhere. Whether a flying shot holds the hand's mesh needs the Medieval
 * Weapons pack, which only the main checkout has; without it that half is reported skipped.
 *
 * EVERY SKILL USED HERE IS ITS ROW in DT_WeaponSkills, its cell and its tags, granted on the special slot to a user at
 * the origin facing +X. A skill used with no player controller is aimed its whole range along its user's facing. NO
 * BLOW CRITS: the roll is pinned after each world is made.
 */
namespace CataclysmThrownWeaponTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;

	/**
	 * One weapon this game throws, with the measurements of its mesh that game/docs/weapon-source-assets.md records.
	 * The turn and the placement are checked against these, not against the code's own reading of the table.
	 */
	struct FWeapon
	{
		const TCHAR* Base;
		/** Which way along the mesh's Z the end that leads lies: toward +Z for all of them since they are models of our own, 2026-12-31. */
		float LeadsTowardZ;
		/** The two ends along Z, in centimetres, before the hand's scale. */
		float LowZ;
		float HighZ;
		/** Half the width (X) and half the thickness (Y). */
		float HalfWide;
		float HalfThick;
		/** The scale the hand draws it at, the Weapon Meshes sheet's. */
		float HandScale;
	};

	const FWeapon Weapons[] = {
		{TEXT("Weapon_Sword"), 1.0f, -11.7f, 70.0f, 9.7f, 1.3f, 1.0f},
		{TEXT("Weapon_Greatsword"), 1.0f, -31.4f, 145.0f, 16.5f, 2.6f, 1.0f},
		{TEXT("Weapon_Dagger"), 1.0f, -7.3f, 27.0f, 5.6f, 1.6f, 1.0f},
		{TEXT("Weapon_Axe"), 1.0f, -12.1f, 72.0f, 11.9f, 1.8f, 1.0f},
		{TEXT("Weapon_Greataxe"), 1.0f, -37.2f, 126.0f, 27.8f, 2.6f, 1.0f},
	};

	const FWeapon* WeaponFor(FName Base)
	{
		for (const FWeapon& Each : Weapons)
		{
			if (FName(Each.Base) == Base)
			{
				return &Each;
			}
		}
		return nullptr;
	}

	/** A projectile skill row of the Weapon Skills sheet, and the base it throws. */
	struct FThrower
	{
		const TCHAR* Row;
		const TCHAR* Name;
		const TCHAR* Base;
	};

	/** Every projectile skill that throws its weapon. */
	const FThrower Throwers[] = {
		{TEXT("War_Sword_Special"), TEXT("Skirmish"), TEXT("Weapon_Sword")},
		{TEXT("War_Greatsword_Special"), TEXT("Sundering Throw"), TEXT("Weapon_Greatsword")},
		{TEXT("Death_Dagger_Special"), TEXT("Wraith Knife"), TEXT("Weapon_Dagger")},
		{TEXT("War_Axe_Special"), TEXT("Thrown Axe"), TEXT("Weapon_Axe")},
		{TEXT("Demonic_Axe_Heavy"), TEXT("Carom"), TEXT("Weapon_Axe")},
		{TEXT("Demonic_Axe_Special"), TEXT("Harrower"), TEXT("Weapon_Axe")},
		{TEXT("Demonic_Axe_Ultimate"), TEXT("Butcher's Bill"), TEXT("Weapon_Axe")},
		{TEXT("War_Greataxe_Special"), TEXT("Spinning Axe"), TEXT("Weapon_Greataxe")},
		{TEXT("Demonic_Greataxe_Special"), TEXT("Emberhurl"), TEXT("Weapon_Greataxe")},
	};

	bool Near(double Value, double Wanted, double Within)
	{
		return FMath::Abs(Value - Wanted) <= Within;
	}

	/** The row of DT_WeaponSkills with this name, or null. */
	const FCataclysmWeaponSkillRow* SkillRow(const UDataTable* Skills, const TCHAR* Row)
	{
		return Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(FName(Row), TEXT("ThrownWeapon"), false) : nullptr;
	}

	/** A character an overlap finds, standing where it was spawned, with health, mana and 100 attack damage. */
	struct FThrowBody
	{
		FThrowBody(UWorld* World, const FVector& Where)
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

		~FThrowBody()
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}

		/** One flat stat line, scoped by a tag cell, as a row's. No base on the stat. */
		void Carry(const TCHAR* Stat, float Value, const TCHAR* Tags) const
		{
			FCataclysmStatModifier Line;
			Line.Bucket = ECataclysmStatBucket::Flat;
			Line.Source = ECataclysmModifierSource::Enchantment;
			Line.Value = Value;
			Line.RequiredTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Inputs0 = Inputs.FindOrAdd(FName(Stat));
			Inputs0.Base = 0.0f;
			Inputs0.Modifiers.Add(Line);
			AbilitySystem->SetStatInputs(MoveTemp(Inputs));
		}

		/** This row's skill, granted on the special slot, dealing 100% of weapon damage. */
		UCataclysmProjectileSkill* Grant(FName RowName, const FCataclysmWeaponSkillRow& Row) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Row.SkillName;
				// AS A GRANT FROM THE SHEET STAMPS IT (`UCataclysmWeaponSkills`): the spin is keyed by row name.
				Granted->SkillRow = RowName;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Row.ShapeParams);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
				Granted->DamagePercentOverride = 100.0f;
			}
			return Granted;
		}

		bool Use(UCataclysmProjectileSkill* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(
				Skill->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** Every projectile this actor fired. */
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

	/** Whether the actor of a shot faces its travel, within two degrees. */
	bool FacesItsTravel(const ACataclysmProjectile& Shot)
	{
		return FVector::DotProduct(Shot.GetActorForwardVector(), Shot.TravelDirection())
			> FMath::Cos(FMath::DegreesToRadians(2.0f));
	}

	/**
	 * Check that a flying shot holds `Hand`, the mesh the hand draws for this weapon, at the hand's scale, its leading end
	 * along the travel within two degrees and at the shot's centre within 2 cm, and its width flat on the ground.
	 */
	void CheckHoldsTheWeapon(FAutomationTestBase& Test, const ACataclysmProjectile& Shot, const FWeapon& Weapon,
		const UStaticMesh* Hand, float HandScale, const FString& Which, bool bSpins = false)
	{
		const UStaticMeshComponent* Body = Shot.PlaceholderBody;
		if (!Test.TestTrue(FString::Printf(TEXT("%s holds the mesh the hand draws"), *Which),
				Body && Body->GetStaticMesh() == Hand))
		{
			return;
		}
		const double Drawn = Body->GetRelativeScale3D().X;
		Test.TestTrue(FString::Printf(TEXT("%s is drawn at the hand's scale, %.2f; it is %.3f"), *Which, HandScale, Drawn),
			Near(Drawn, HandScale, 0.001));
		Test.TestTrue(FString::Printf(TEXT("%s is drawn at the sheet's hand scale for %s, %.2f"), *Which, Weapon.Base,
				Weapon.HandScale),
			Near(Drawn, Weapon.HandScale, 0.001));

		const FTransform Placed = Body->GetComponentTransform();
		const FVector Blade = Placed.GetRotation().RotateVector(FVector(0.0, 0.0, Weapon.LeadsTowardZ));
		Test.TestTrue(FString::Printf(TEXT("%s points its leading end along the flight; it points (%s), the flight (%s)"),
				*Which, *Blade.ToString(), *Shot.TravelDirection().ToString()),
			FVector::DotProduct(Blade, Shot.TravelDirection()) > FMath::Cos(FMath::DegreesToRadians(2.0f)));
		const FVector Width = Placed.GetRotation().RotateVector(FVector::ForwardVector);
		Test.TestTrue(FString::Printf(TEXT("%s lies flat: its width rises %.3f"), *Which, Width.Z),
			FMath::Abs(Width.Z) < 0.02);

		const FBoxSphereBounds Bounds = Hand->GetBounds();
		if (bSpins)
		{
			// A SPINNING WEAPON IS CENTRED: the middle of its bounds at the shot's centre.
			const double Off = FVector::Dist(Placed.TransformPosition(Bounds.Origin), Shot.GetActorLocation());
			Test.TestTrue(FString::Printf(TEXT("%s spins, so its middle is at the shot's centre; it is %.2f cm off"),
					*Which, Off),
				Near(Off, 0.0, 2.0));
			return;
		}
		const FVector LeadingEnd(Bounds.Origin.X, Bounds.Origin.Y,
			Bounds.Origin.Z + Weapon.LeadsTowardZ * Bounds.BoxExtent.Z);
		const double Ahead = FVector::DotProduct(
			Placed.TransformPosition(LeadingEnd) - Shot.GetActorLocation(), Shot.TravelDirection());
		Test.TestTrue(FString::Printf(TEXT("%s has its leading end at the shot's centre; it is %.2f cm ahead"),
				*Which, Ahead),
			Near(Ahead, 0.0, 2.0));
	}

	/** Whether a row's description says its weapon is hurled spinning. */
	bool SaysSpinning(const FCataclysmWeaponSkillRow& Row)
	{
		return Row.SkillDescription.Contains(TEXT("spinning"), ESearchCase::IgnoreCase);
	}

	/**
	 * How far, in degrees, the drawn body of this row's single shot turns over six steps of a sixtieth of a second, and
	 * about which axis. No art needed: it reads the body component's turn, not its mesh. Negative when the row's skill
	 * did not throw.
	 */
	double TurnOverSixSteps(FAutomationTestBase& Test, const UDataTable* Skills, const TCHAR* RowName, FVector& OutAxis)
	{
		OutAxis = FVector::ZeroVector;
		const FCataclysmWeaponSkillRow* Row = SkillRow(Skills, RowName);
		if (!Test.TestNotNull(FString::Printf(TEXT("the row %s"), RowName), Row))
		{
			return -1.0;
		}
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return -1.0;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FThrowBody User(World, FVector::ZeroVector);
		UCataclysmProjectileSkill* Skill = User.Grant(FName(RowName), *Row);
		const bool bUsed = User.Use(Skill);
		const TArray<ACataclysmProjectile*> Shots = FiredBy(World, User.Actor);
		if (!Test.TestTrue(FString::Printf(TEXT("%s is used and throws one"), *Row->SkillName), bUsed && Shots.Num() == 1)
			|| !Shots[0]->PlaceholderBody)
		{
			return -1.0;
		}
		ACataclysmProjectile* Shot = Shots[0];
		// AFTER ITS FIRST STEP, which stands one that rolls on its edge up.
		Shot->Step(1.0f / 60.0f);
		const FQuat Before = Shot->PlaceholderBody->GetRelativeTransform().GetRotation();
		for (int32 Step = 0; Step < 6; ++Step)
		{
			Shot->Step(1.0f / 60.0f);
		}
		const FQuat After = Shot->PlaceholderBody->GetRelativeTransform().GetRotation();
		const FQuat Turn = After * Before.Inverse();
		FVector Axis;
		double Radians = 0.0;
		Turn.ToAxisAndAngle(Axis, Radians);
		OutAxis = Axis;
		return FMath::RadiansToDegrees(FMath::Abs(Radians));
	}

	/** The mesh and scale the hand draws for this base, or null without the art. */
	UStaticMesh* HandMesh(FName Base, float& OutScale)
	{
		OutScale = 1.0f;
		return UCataclysmWeaponMeshes::MeshFor(UCataclysmWeaponMeshes::LoadTable(), Base, OutScale);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponTurnTest,
	"Cataclysm.ThrownWeapon.TheTurnLaysEachWeaponTipFirstWithItsFlatUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * For each of the five bases, with its grip turn out of DT_WeaponMeshes: the end that leads points along the flight
 * (+X), the width lies on the ground, the flat faces up; and with the bounds the asset document records, the leading end
 * sits at the shot's centre and the other end trails by the drawn length. Needs no art.
 */
bool FCataclysmThrownWeaponTurnTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
	if (!TestNotNull(TEXT("DT_WeaponMeshes loads"), Table))
	{
		return false;
	}
	for (const FWeapon& Weapon : Weapons)
	{
		const FName Base(Weapon.Base);
		if (!TestTrue(FString::Printf(TEXT("%s has a row in DT_WeaponMeshes"), Weapon.Base),
				UCataclysmWeaponMeshes::HasRowFor(Table, Base)))
		{
			continue;
		}

		const FQuat Turn = UCataclysmWeaponMeshes::ThrownTurnFor(Table, Base);
		const FVector Lead = Turn.RotateVector(FVector(0.0, 0.0, Weapon.LeadsTowardZ));
		TestTrue(FString::Printf(TEXT("%s: the end that leads points along the flight, +X; it points (%s)"),
				Weapon.Base, *Lead.ToString()),
			Lead.Equals(FVector::ForwardVector, 0.01));
		const FVector Width = Turn.RotateVector(FVector::ForwardVector);
		TestTrue(FString::Printf(TEXT("%s: the width lies on the ground; it points (%s)"), Weapon.Base,
				*Width.ToString()),
			FMath::Abs(Width.Z) < 0.01);
		const FVector Face = Turn.RotateVector(FVector::RightVector);
		TestTrue(FString::Printf(TEXT("%s: the flat faces up or down; its face points (%s)"), Weapon.Base,
				*Face.ToString()),
			FMath::Abs(Face.Z) > 0.99);

		const FBoxSphereBounds Bounds(FVector(0.0, 0.0, (Weapon.LowZ + Weapon.HighZ) * 0.5),
			FVector(Weapon.HalfWide, Weapon.HalfThick, (Weapon.HighZ - Weapon.LowZ) * 0.5), 0.0);
		const FTransform Placed = UCataclysmWeaponMeshes::ThrownFor(Table, Base, Bounds, Weapon.HandScale);
		const double LeadingZ = Weapon.LeadsTowardZ < 0.0f ? Weapon.LowZ : Weapon.HighZ;
		const double TrailingZ = Weapon.LeadsTowardZ < 0.0f ? Weapon.HighZ : Weapon.LowZ;
		const FVector Front = Placed.TransformPosition(FVector(0.0, 0.0, LeadingZ));
		const FVector Back = Placed.TransformPosition(FVector(0.0, 0.0, TrailingZ));
		const double Length = (Weapon.HighZ - Weapon.LowZ) * Weapon.HandScale;
		TestTrue(FString::Printf(TEXT("%s: the leading end is at the shot's centre; it is %.2f cm ahead"), Weapon.Base,
				Front.X),
			Near(Front.X, 0.0, 0.1));
		TestTrue(FString::Printf(TEXT("%s: the other end trails by the drawn length, %.2f cm; it is at %.2f"),
				Weapon.Base, Length, Back.X),
			Near(Back.X, -Length, 0.1));
		TestTrue(FString::Printf(TEXT("%s: drawn at the hand's scale, %.2f; it is %.3f"), Weapon.Base, Weapon.HandScale,
				Placed.GetScale3D().X),
			Near(Placed.GetScale3D().X, Weapon.HandScale, 0.001));

		// SPINNING, IT IS CENTRED: the middle of its bounds at the shot's centre, turned the same way.
		const FTransform Spun = UCataclysmWeaponMeshes::ThrownFor(Table, Base, Bounds, Weapon.HandScale, /*bSpins=*/true);
		const FVector Middle = Spun.TransformPosition(Bounds.Origin);
		TestTrue(FString::Printf(TEXT("%s: spinning, its middle is at the shot's centre; it is at (%s)"), Weapon.Base,
				*Middle.ToString()),
			Middle.Equals(FVector::ZeroVector, 0.1));
		TestTrue(FString::Printf(TEXT("%s: spinning, it is turned as when it is not"), Weapon.Base),
			Spun.GetRotation().Equals(Placed.GetRotation(), 0.0001));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponSkillsTest,
	"Cataclysm.ThrownWeapon.EachThrowingSkillThrowsItsOwnWeaponAndASpellOrABoltThrowsNone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each of the nine skills that throw a weapon, with its tags out of DT_WeaponSkills, throws its own base. THE CONTROLS:
 * Dark Star, a greatsword's spell, and Siege Bolt, a crossbow's bolt, throw none; Dark Star does carry the greatsword's
 * tag, so it is the spell that leaves it out. And THE SWEEP: no other projectile row of the sheet throws a weapon, so a
 * new one is seen here. Needs no art.
 */
bool FCataclysmThrownWeaponSkillsTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}

	TSet<FString> Named;
	for (const FThrower& Thrower : Throwers)
	{
		const FCataclysmWeaponSkillRow* Row = SkillRow(Skills, Thrower.Row);
		if (!TestNotNull(FString::Printf(TEXT("the row %s"), Thrower.Row), Row))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s is %s"), Thrower.Row, Thrower.Name), Row->SkillName, FString(Thrower.Name));
		const FName Thrown = UCataclysmProjectileSkill::ThrownWeaponBaseFor(
			UCataclysmSkillShapes::TagsFromCell(Row->Tags));
		TestEqual(FString::Printf(TEXT("%s throws %s"), Thrower.Name, Thrower.Base), Thrown, FName(Thrower.Base));
		Named.Add(Thrower.Row);
	}

	const FCataclysmWeaponSkillRow* DarkStar = SkillRow(Skills, TEXT("Void_Greatsword_Special"));
	const FCataclysmWeaponSkillRow* SiegeBolt = SkillRow(Skills, TEXT("War_2H_Crossbow_Heavy"));
	if (TestNotNull(TEXT("Dark Star's row"), DarkStar))
	{
		const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(DarkStar->Tags);
		TestEqual(TEXT("Dark Star carries the greatsword's tag"), UCataclysmBuriedWeapon::WeaponBaseFor(Tags),
			FName(TEXT("Weapon_Greatsword")));
		TestEqual(TEXT("Dark Star, a spell, throws no weapon"), UCataclysmProjectileSkill::ThrownWeaponBaseFor(Tags),
			FName(NAME_None));
	}
	if (TestNotNull(TEXT("Siege Bolt's row"), SiegeBolt))
	{
		TestEqual(TEXT("Siege Bolt, a crossbow's bolt, throws no weapon"),
			UCataclysmProjectileSkill::ThrownWeaponBaseFor(UCataclysmSkillShapes::TagsFromCell(SiegeBolt->Tags)),
			FName(NAME_None));
	}

	TArray<FString> Unnamed;
	Skills->ForeachRow<FCataclysmWeaponSkillRow>(TEXT("ThrownWeapon"),
		[&Named, &Unnamed](const FName& Key, const FCataclysmWeaponSkillRow& Row)
		{
			if (Row.Shape == TEXT("Projectile") && !Named.Contains(Key.ToString())
				&& !UCataclysmProjectileSkill::ThrownWeaponBaseFor(UCataclysmSkillShapes::TagsFromCell(Row.Tags)).IsNone())
			{
				Unnamed.Add(Key.ToString());
			}
		});
	TestEqual(FString::Printf(TEXT("no other projectile row throws a weapon; these do: %s"),
			*FString::Join(Unnamed, TEXT(", "))),
		Unnamed.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponInFlightTest,
	"Cataclysm.ThrownWeapon.EachThrownWeaponFliesAsTheHandDrawsItTipFirstAndFlat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Skirmish, Sundering Throw, Wraith Knife, Thrown Axe and Spinning Axe, one of each base, each used once. Everywhere: it
 * throws, and the shot faces its travel. With the art: the shot holds the mesh the hand draws for its base, at the hand's
 * scale, leading end first along the flight and at the shot's centre, flat.
 */
bool FCataclysmThrownWeaponInFlightTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	const TCHAR* const OneOfEach[] = {TEXT("War_Sword_Special"), TEXT("War_Greatsword_Special"),
		TEXT("Death_Dagger_Special"), TEXT("War_Axe_Special"), TEXT("War_Greataxe_Special")};

	TArray<FString> NoArt;
	for (const TCHAR* RowName : OneOfEach)
	{
		const FCataclysmWeaponSkillRow* Row = SkillRow(Skills, RowName);
		if (!TestNotNull(FString::Printf(TEXT("the row %s"), RowName), Row))
		{
			continue;
		}
		const FName Base = UCataclysmProjectileSkill::ThrownWeaponBaseFor(UCataclysmSkillShapes::TagsFromCell(Row->Tags));
		const FWeapon* Weapon = WeaponFor(Base);
		if (!TestNotNull(FString::Printf(TEXT("%s throws one of the five weapons"), *Row->SkillName), Weapon))
		{
			continue;
		}

		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FThrowBody User(World, FVector::ZeroVector);
		UCataclysmProjectileSkill* Skill = User.Grant(FName(RowName), *Row);
		if (!TestTrue(FString::Printf(TEXT("%s is used"), *Row->SkillName), User.Use(Skill)))
		{
			continue;
		}
		const TArray<ACataclysmProjectile*> Shots = FiredBy(World, User.Actor);
		if (!TestEqual(FString::Printf(TEXT("%s throws one"), *Row->SkillName), Shots.Num(), 1))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s's shot faces its travel"), *Row->SkillName), FacesItsTravel(*Shots[0]));

		float HandScale = 1.0f;
		const UStaticMesh* Hand = HandMesh(Base, HandScale);
		if (!Hand)
		{
			NoArt.Add(Row->SkillName);
			continue;
		}
		CheckHoldsTheWeapon(*this, *Shots[0], *Weapon, Hand, HandScale, Row->SkillName,
			UCataclysmProjectileSkill::SpinningThrowRows().Contains(FName(RowName)));
	}
	if (NoArt.Num() > 0)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("the weapons' models did not load, so what %s draws in flight is not checked; only that each "
				 "throws and faces its travel"),
			*FString::Join(NoArt, TEXT(", "))));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponFanAndRackTest,
	"Cataclysm.ThrownWeapon.EveryAxeOfAFanAndOfARackDrawsTheAxe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The other two places a projectile skill fires. A FAN: Thrown Axe with one more projectile, from a row scoped to it,
 * throws two. A RACK: Butcher's Bill throws its first axe when used and a second on `ThrowOne`, at an enemy 4 m away.
 * With the art, every axe holds the axe the hand draws, laid as the single throw's is, and a spinning one centred.
 */
bool FCataclysmThrownWeaponFanAndRackTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* ThrownAxe = SkillRow(Skills, TEXT("War_Axe_Special"));
	const FCataclysmWeaponSkillRow* ButchersBill = SkillRow(Skills, TEXT("Demonic_Axe_Ultimate"));
	const FWeapon* Axe = WeaponFor(TEXT("Weapon_Axe"));
	if (!TestNotNull(TEXT("Thrown Axe's row"), ThrownAxe) || !TestNotNull(TEXT("Butcher's Bill's row"), ButchersBill)
		|| !TestNotNull(TEXT("the axe's measurements"), Axe))
	{
		return false;
	}
	float HandScale = 1.0f;
	const UStaticMesh* Hand = HandMesh(TEXT("Weapon_Axe"), HandScale);

	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FThrowBody User(World, FVector::ZeroVector);
		User.Carry(UCataclysmProjectileSkill::ProjectileCountStat, 1.0f,
			TEXT("Item.Weapon.Axe, Element.War, Slot.Special"));
		UCataclysmProjectileSkill* Skill = User.Grant(TEXT("War_Axe_Special"), *ThrownAxe);
		TestTrue(TEXT("Thrown Axe is used"), User.Use(Skill));
		const TArray<ACataclysmProjectile*> Shots = FiredBy(World, User.Actor);
		TestEqual(TEXT("with one more projectile, Thrown Axe throws two"), Shots.Num(), 2);
		for (int32 Index = 0; Index < Shots.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("the fan's axe %d faces its travel"), Index + 1), FacesItsTravel(*Shots[Index]));
			if (Hand)
			{
				CheckHoldsTheWeapon(*this, *Shots[Index], *Axe, Hand, HandScale,
					FString::Printf(TEXT("the fan's axe %d"), Index + 1),
					UCataclysmProjectileSkill::SpinningThrowRows().Contains(FName(TEXT("War_Axe_Special"))));
			}
		}
	}

	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FThrowBody User(World, FVector::ZeroVector);
		FThrowBody Enemy(World, FVector(4.0f * Metre, 0.0f, 0.0f));
		UCataclysmProjectileSkill* Skill = User.Grant(TEXT("Demonic_Axe_Ultimate"), *ButchersBill);
		TestTrue(TEXT("Butcher's Bill is a rack"), Skill && Skill->ThrowsRepeatedly());
		TestTrue(TEXT("Butcher's Bill is used"), User.Use(Skill));
		TestTrue(TEXT("and throws a second axe"), Skill && Skill->ThrowOne());
		const TArray<ACataclysmProjectile*> Shots = FiredBy(World, User.Actor);
		TestEqual(TEXT("the rack has thrown two axes"), Shots.Num(), 2);
		for (int32 Index = 0; Index < Shots.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("the rack's axe %d faces its travel"), Index + 1), FacesItsTravel(*Shots[Index]));
			if (Hand)
			{
				CheckHoldsTheWeapon(*this, *Shots[Index], *Axe, Hand, HandScale,
					FString::Printf(TEXT("the rack's axe %d"), Index + 1),
					UCataclysmProjectileSkill::SpinningThrowRows().Contains(FName(TEXT("Demonic_Axe_Ultimate"))));
			}
		}
	}

	if (!Hand)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the axe's mesh did not load, so what the fan's and the rack's axes draw is not checked; only how many "
				 "each throws and that each faces its travel"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponControlTest,
	"Cataclysm.ThrownWeapon.ASpellAndABoltDrawNoWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * THE CONTROL. Dark Star, a greatsword's spell, and Siege Bolt, a crossbow's bolt, each used once: each throws, and its
 * shot holds no mesh. Without the art no thrown weapon draws a mesh either, so this tells the two apart only where the
 * art is present, and says so.
 */
bool FCataclysmThrownWeaponControlTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	for (const TCHAR* RowName : {TEXT("Void_Greatsword_Special"), TEXT("War_2H_Crossbow_Heavy")})
	{
		const FCataclysmWeaponSkillRow* Row = SkillRow(Skills, RowName);
		if (!TestNotNull(FString::Printf(TEXT("the row %s"), RowName), Row))
		{
			continue;
		}
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		FThrowBody User(World, FVector::ZeroVector);
		UCataclysmProjectileSkill* Skill = User.Grant(FName(RowName), *Row);
		TestTrue(FString::Printf(TEXT("%s is used"), *Row->SkillName), User.Use(Skill));
		const TArray<ACataclysmProjectile*> Shots = FiredBy(World, User.Actor);
		TestTrue(FString::Printf(TEXT("%s fires a shot"), *Row->SkillName), Shots.Num() >= 1);
		for (const ACataclysmProjectile* Shot : Shots)
		{
			TestTrue(FString::Printf(TEXT("%s's shot holds no mesh"), *Row->SkillName),
				Shot->PlaceholderBody && Shot->PlaceholderBody->GetStaticMesh() == nullptr);
		}
	}

	float HandScale = 1.0f;
	if (!HandMesh(TEXT("Weapon_Greatsword"), HandScale))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the greatsword's mesh did not load, so no thrown weapon draws a mesh here either and this control "
				 "cannot tell a spell from a thrown greatsword"));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponSpinRowsTest,
	"Cataclysm.ThrownWeapon.EachSpinningRowIsInTheSheetAndSaysSpinning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Each row name in `SpinningThrowRows` is a row of DT_WeaponSkills and a projectile. Two of them say "spinning" in their description, so a
 * reworded row fails here rather than quietly stopping the spin. THE AXE'S THREE SPIN BY THEIR LOOKS (docs/Skill_Looks.md, approved by the owner):
 * Carom "spins sharply from enemy to enemy" and Butcher's Bill's axes fly "turning". Harrower's line does not say; it turns as the other two do, a
 * judgement. SO DOES WAR'S THROWN AXE, "a backhand throw from the hip" (2026-12-24, a judgement too): an axe thrown so turns. Needs no art.
 */
bool FCataclysmThrownWeaponSpinRowsTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	const TSet<FName> ByTheApprovedLook = {TEXT("Demonic_Axe_Heavy"), TEXT("Demonic_Axe_Ultimate"), TEXT("Demonic_Axe_Special"),
										 TEXT("War_Axe_Special")};
	int32 BySaying = 0;
	int32 ByLook = 0;
	for (const FName& RowName : UCataclysmProjectileSkill::SpinningThrowRows())
	{
		const FCataclysmWeaponSkillRow* Row =
			Skills->FindRow<FCataclysmWeaponSkillRow>(RowName, TEXT("ThrownWeapon"), false);
		if (!TestNotNull(FString::Printf(TEXT("%s is a row of DT_WeaponSkills"), *RowName.ToString()), Row))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s is a projectile"), *RowName.ToString()), Row->Shape, FString(TEXT("Projectile")));
		if (ByTheApprovedLook.Contains(RowName))
		{
			++ByLook;
			continue;
		}
		++BySaying;
		TestTrue(FString::Printf(TEXT("%s (%s) says its weapon is hurled spinning: \"%s\""), *RowName.ToString(),
				*Row->SkillName, *Row->SkillDescription),
			SaysSpinning(*Row));
	}
	TestEqual(TEXT("two rows spin because they say so"), BySaying, 2);
	TestEqual(TEXT("and the axes' four by their looks"), ByLook, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponSpinSweepTest,
	"Cataclysm.ThrownWeapon.EveryProjectileRowThatSaysSpinningSpins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE REVERSE SWEEP: every projectile row of DT_WeaponSkills whose description says "spinning" is in the list. */
bool FCataclysmThrownWeaponSpinSweepTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	int32 Saying = 0;
	TArray<FString> Missing;
	Skills->ForeachRow<FCataclysmWeaponSkillRow>(TEXT("ThrownWeapon"),
		[&Saying, &Missing](const FName& Key, const FCataclysmWeaponSkillRow& Row)
		{
			if (Row.Shape == TEXT("Projectile") && SaysSpinning(Row))
			{
				++Saying;
				if (!UCataclysmProjectileSkill::SpinningThrowRows().Contains(Key))
				{
					Missing.Add(Key.ToString());
				}
			}
		});
	TestTrue(FString::Printf(TEXT("the sweep finds the rows that say spinning; it found %d"), Saying), Saying >= 2);
	TestEqual(FString::Printf(TEXT("every one spins; these do not: %s"), *FString::Join(Missing, TEXT(", "))),
		Missing.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponSpinsTest,
	"Cataclysm.ThrownWeapon.SpinningAxeRollsAndEmberhurlTurnsFlatTwiceASecond",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Spinning Axe, used once: over six steps of a sixtieth of a second its drawn body turns 72 degrees, two turns a second,
 * as a wheel that rolls along the floor ("Out, the axe rolls upright", its approved look). Emberhurl's turns as fast, flat. Needs no art: the body component turns whether or not a mesh is in
 * it.
 */
bool FCataclysmThrownWeaponSpinsTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	const double Wanted = 360.0 * UCataclysmProjectileSkill::ThrownWeaponTurnsPerSecond * 0.1;
	for (const TCHAR* RowName : {TEXT("War_Greataxe_Special"), TEXT("Demonic_Greataxe_Special")})
	{
		FVector Axis;
		const double Degrees = TurnOverSixSteps(*this, Skills, RowName, Axis);
		TestTrue(FString::Printf(TEXT("%s's axe turns %.1f degrees in a tenth of a second; it turned %.2f"), RowName,
				Wanted, Degrees),
			Near(Degrees, Wanted, 1.0));
		const bool bRolls = FCString::Strcmp(RowName, TEXT("War_Greataxe_Special")) == 0;
		TestTrue(FString::Printf(TEXT("%s's axe turns about %s; the axis is (%s)"), RowName,
				bRolls ? TEXT("the line across its way") : TEXT("the vertical"), *Axis.ToString()),
			FMath::Abs(bRolls ? Axis.Y : Axis.Z) > 0.999);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponStillTest,
	"Cataclysm.ThrownWeapon.AThrownWeaponThatIsNotSaidToSpinDoesNotTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** THE CONTROL: Wraith Knife, thrown and measured by the same steps, and its drawn body does not turn. Needs no art. */
bool FCataclysmThrownWeaponStillTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	FVector Axis;
	const double Degrees = TurnOverSixSteps(*this, Skills, TEXT("Death_Dagger_Special"), Axis);
	TestTrue(FString::Printf(TEXT("Wraith Knife throws, so the reading is a reading; it turned %.2f"), Degrees),
		Degrees >= 0.0);
	TestTrue(FString::Printf(TEXT("Wraith Knife's knife does not turn; it turned %.2f degrees"), Degrees),
		Near(Degrees, 0.0, 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrownWeaponSplitSwordsTest,
	"Cataclysm.ThrownWeapon.EachSwordASkirmishSplitsIntoDrawsTheSword",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Skirmish carrying its split row (`projectile_split_count` 2, scoped to its tags) is thrown at an enemy 6 m ahead. The
 * moment the throw splits there, each of the two swords it splits into faces its own travel, 20 degrees either side,
 * and holds the sword the hand draws, as the throw did: the split swords are fired through the same function as every
 * other shot of a use (`UCataclysmProjectileSkill::FireOneOfTheUse`), which draws the weapon. Without the Medieval
 * Weapons pack the mesh half is reported skipped.
 */
bool FCataclysmThrownWeaponSplitSwordsTest::RunTest(const FString&)
{
	using namespace CataclysmThrownWeaponTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	const FCataclysmWeaponSkillRow* Row = SkillRow(Skills, TEXT("War_Sword_Special"));
	const FWeapon* Sword = WeaponFor(TEXT("Weapon_Sword"));
	if (!TestNotNull(TEXT("the row War_Sword_Special"), Row) || !TestNotNull(TEXT("the sword's measurements"), Sword))
	{
		return false;
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	FThrowBody User(World, FVector::ZeroVector);
	const FThrowBody Enemy(World, FVector(6.0f * Metre, 0.0f, 0.0f));
	User.Carry(UCataclysmProjectileSkill::ProjectileSplitCountStat, 2.0f,
		TEXT("Item.Weapon.Sword, Element.War, Slot.Special"));
	UCataclysmProjectileSkill* Skill = User.Grant(TEXT("War_Sword_Special"), *Row);
	if (!TestTrue(TEXT("Skirmish is used"), User.Use(Skill)))
	{
		return false;
	}

	// STEPPED UNTIL THE THROW HAS SPLIT, and no further, so the swords are read in flight, where they were fired.
	TArray<ACataclysmProjectile*> Swords;
	for (int32 Steps = 0; Steps < 600 && Swords.IsEmpty(); ++Steps)
	{
		for (ACataclysmProjectile* Shot : FiredBy(World, User.Actor))
		{
			if (!Shot->bFinished)
			{
				Shot->Step(1.0f / 60.0f);
			}
		}
		for (ACataclysmProjectile* Shot : FiredBy(World, User.Actor))
		{
			if (Shot->IsASplitSword())
			{
				Swords.Add(Shot);
			}
		}
	}
	if (!TestEqual(TEXT("the throw split into two swords"), Swords.Num(), 2))
	{
		return false;
	}

	float HandScale = 1.0f;
	const UStaticMesh* Hand = HandMesh(TEXT("Weapon_Sword"), HandScale);
	for (int32 Index = 0; Index < Swords.Num(); ++Index)
	{
		const ACataclysmProjectile& One = *Swords[Index];
		const FString Which = FString::Printf(TEXT("split sword %d"), Index + 1);
		TestFalse(FString::Printf(TEXT("%s is still in flight"), *Which), One.bFinished);
		TestTrue(FString::Printf(TEXT("%s faces its travel"), *Which), FacesItsTravel(One));
		TestTrue(FString::Printf(TEXT("%s flies 20 degrees off the throw's line; it flies %.2f"), *Which,
				FMath::RadiansToDegrees(FMath::Acos(FMath::Abs(One.TravelDirection().X)))),
			Near(FMath::RadiansToDegrees(FMath::Acos(FMath::Abs(One.TravelDirection().X))), 20.0, 0.5));
		TestEqual(FString::Printf(TEXT("%s does not spin"), *Which), One.ThrownTurnsPerSecond(), 0.0f);
		if (Hand)
		{
			CheckHoldsTheWeapon(*this, One, *Sword, Hand, HandScale, Which);
		}
	}
	if (!Hand)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT(
			"the weapons' models did not load, so whether each split sword holds the sword is not checked; only "
			"that the throw splits into two swords that face their travel and do not spin"));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
