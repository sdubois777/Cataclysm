// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmShotModels.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"

/**
 * Falling projectiles, part 3 of 3, the lobbed shots' models (`FCataclysmShotModels`, the plan the coordinating session
 * approved on 2026-12-14, section C): a lob is drawn as a boulder, an arrow, a bottle, a sword or a comet in place of the
 * glowing ball alone, and only what is drawn changes.
 *
 * TWO HALVES. Which model a shot asks for, and whether it points along its flight, need no art, so they are checked
 * everywhere (`ACataclysmProjectile::ModelAskedFor`, `PointsAlongItsFlight`). Whether the shot holds the model, at its
 * drawn width, needs the art packs, which only the main checkout has; without them that half is reported skipped.
 */
namespace CataclysmShotModelTest
{
	constexpr float Pool = 100000.0f;

	/** A character an overlap finds, with health, mana and 100 attack damage, at the origin facing +X. */
	struct FBody
	{
		explicit FBody(UWorld* World)
		{
			Actor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
			check(Actor);
			USphereComponent* Sphere = NewObject<USphereComponent>(Actor);
			Sphere->InitSphereRadius(34.0f);
			Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Sphere->SetCollisionObjectType(ECC_Pawn);
			Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
			Actor->SetRootComponent(Sphere);
			Sphere->RegisterComponent();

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

		/** This row's skill, granted on the special slot, and used once. The shots it fired. */
		TArray<ACataclysmProjectile*> UseRow(UWorld* World, FName RowName, const FCataclysmWeaponSkillRow& Row) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Special, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted =
				Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			TArray<ACataclysmProjectile*> Fired;
			if (!Granted)
			{
				return Fired;
			}
			Granted->SkillName = Row.SkillName;
			Granted->SkillRow = RowName;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Row.ShapeParams);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
			Granted->DamagePercentOverride = 100.0f;
			AbilitySystem->TryActivateAbility(Granted->GetCurrentAbilitySpecHandle(), /*bAllowRemoteActivation=*/false);
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				if (IsValid(*It) && It->GetOwner() == Actor)
				{
					Fired.Add(*It);
				}
			}
			return Fired;
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** The first live projectile `Firer` owns, or null. */
	ACataclysmProjectile* ShotOf(UWorld* World, const AActor* Firer)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (IsValid(*It) && It->GetOwner() == Firer)
			{
				return *It;
			}
		}
		return nullptr;
	}

	/**
	 * Check `Shot` asked for `Model` and points as it says; then, when the model's pack is there, that it holds the model
	 * at its drawn width. Returns whether the art half was checked.
	 */
	bool CheckDrawnAs(FAutomationTestBase& Test, const ACataclysmProjectile& Shot, const FCataclysmShotModel& Model,
					  const FString& Which)
	{
		Test.TestEqual(FString::Printf(TEXT("**%s asks for its model**"), *Which), Shot.ModelAskedFor(),
					   FString(Model.Path));
		Test.TestEqual(FString::Printf(TEXT("**%s points along its flight as its model says**"), *Which),
					   Shot.PointsAlongItsFlight(), Model.bPointsAlong);
		UStaticMesh* Mesh = Cast<UStaticMesh>(FSoftObjectPath(Model.Path).TryLoad());
		if (!Mesh)
		{
			Test.TestEqual(FString::Printf(TEXT("%s without its pack keeps the ball: drawn at no model width"), *Which),
						   Shot.DrawnBodyRadiusCm(), 0.0f);
			return false;
		}
		Test.TestTrue(FString::Printf(TEXT("**%s holds its model**"), *Which),
					  Shot.PlaceholderBody && Shot.PlaceholderBody->GetStaticMesh() == Mesh);
		Test.TestEqual(FString::Printf(TEXT("**%s is drawn at its size**"), *Which), Shot.DrawnBodyRadiusCm(),
					   Model.DrawnRadiusCm);
		if (Shot.PlaceholderBody)
		{
			// MEASURED, not only reported: the mesh's longest side at the body's scale, and the middle of its bounds.
			const FBoxSphereBounds Bounds = Mesh->GetBounds();
			const FTransform Body = Shot.PlaceholderBody->GetComponentTransform();
			const double Half = Bounds.BoxExtent.GetMax() * Body.GetScale3D().X;
			Test.TestTrue(FString::Printf(TEXT("**%s's longest side is %.0f cm end to end; it is %.1f**"), *Which,
							  2.0 * Model.DrawnRadiusCm, 2.0 * Half),
						  FMath::Abs(Half - Model.DrawnRadiusCm) < 0.5);
			const double Off = FVector::Dist(Body.TransformPosition(Bounds.Origin), Shot.GetActorLocation());
			Test.TestTrue(FString::Printf(TEXT("**%s's middle is on the shot: %.2f cm off**"), *Which, Off), Off < 1.0);
		}
		if (Shot.PlaceholderBody && !Model.TurnOfBase.IsNone())
		{
			const FQuat Turn =
				UCataclysmWeaponMeshes::ThrownTurnFor(UCataclysmWeaponMeshes::LoadTable(), Model.TurnOfBase);
			Test.TestTrue(FString::Printf(TEXT("**%s is turned tip first by its weapon's row**"), *Which),
						  Shot.PlaceholderBody->GetRelativeTransform().GetRotation().Equals(Turn, 1.0e-4));
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotModelDrawBodyAsTest,
	"Cataclysm.ShotModel.ABodyIsDrawnAtTheWidthAskedPointingAlongItsFlightAndStrikesAsWideAsBefore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * `ACataclysmProjectile::DrawBodyAs`, with the engine's cube, which every checkout has: a lob 3 metres round drawn as a
 * 40 cm cube is drawn 40 cm wide, still strikes 3 metres round, and pitches along its flight each step. THE CONTROLS: the
 * same lob not told to point keeps its level turn, and a null mesh keeps the ball and still sets the pointing.
 */
bool FCataclysmShotModelDrawBodyAsTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	AActor* Firer = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	UStaticMesh* Cube = Cast<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")).TryLoad());
	if (!TestNotNull(TEXT("a firer"), Firer) || !TestNotNull(TEXT("the engine's cube"), Cube))
	{
		return false;
	}
	const FVector Aim(1000.0f, 0.0f, 0.0f);
	auto Lob = [&]() {
		return ACataclysmProjectile::Fire(Firer, FVector::ZeroVector, Aim, 300.0f, /*InSpeed=*/0.0f, /*InPierce=*/1000,
										  /*bInReturns=*/false, 0.0f, FGameplayTagContainer(), /*bInBurns=*/false,
										  /*InBodyMesh=*/nullptr, /*InFlightSeconds=*/1.0f);
	};

	ACataclysmProjectile* Pointing = Lob();
	if (!TestNotNull(TEXT("a lob"), Pointing))
	{
		return false;
	}
	const float StrikesBefore = Pointing->BodyRadiusCm;
	TestTrue(TEXT("it lays the cube"), Pointing->DrawBodyAs(Cube, 40.0f, /*bPointsAlong=*/true));
	TestEqual(TEXT("**drawn at a radius of 40 cm**"), Pointing->DrawnBodyRadiusCm(), 40.0f);
	const double Drawn = Cube->GetBounds().BoxExtent.GetMax() * Pointing->PlaceholderBody->GetRelativeScale3D().X;
	TestTrue(*FString::Printf(TEXT("**its longest side is 40 cm each way from its middle: %.2f**"), Drawn),
			 FMath::Abs(Drawn - 40.0) < 0.01);
	TestEqual(TEXT("**and it strikes as wide as before**"), Pointing->BodyRadiusCm, StrikesBefore);
	const FVector Before = Pointing->GetActorLocation();
	Pointing->Step(1.0f / 60.0f);
	const FVector Moved = (Pointing->GetActorLocation() - Before).GetSafeNormal();
	TestTrue(TEXT("set-up: the lob rises on its first step"), Moved.Z > 0.1);
	TestTrue(*FString::Printf(TEXT("**it points along its step: forward (%s), step (%s)**"),
							  *Pointing->GetActorForwardVector().ToString(), *Moved.ToString()),
			 FVector::DotProduct(Pointing->GetActorForwardVector(), Moved) > 0.999);

	ACataclysmProjectile* Level = Lob();
	if (TestNotNull(TEXT("a second lob"), Level))
	{
		Level->DrawBodyAs(Cube, 40.0f, /*bPointsAlong=*/false);
		Level->Step(1.0f / 60.0f);
		TestEqual(TEXT("**CONTROL: one not told to point stays level**"), Level->GetActorForwardVector().Z, 0.0, 1.0e-3);
	}

	ACataclysmProjectile* NoMesh = Lob();
	if (TestNotNull(TEXT("a third lob"), NoMesh))
	{
		TestFalse(TEXT("CONTROL: a null mesh lays nothing"), NoMesh->DrawBodyAs(nullptr, 40.0f, /*bPointsAlong=*/true));
		TestEqual(TEXT("and is drawn at no model width"), NoMesh->DrawnBodyRadiusCm(), 0.0f);
		TestTrue(TEXT("**but its pointing is still set**"), NoMesh->PointsAlongItsFlight());
	}

	// TURNED AND CENTRED: the turn asked for is the body's, and the cube's bounds stay on the shot's centre. The engine's
	// cube has its origin at its middle, so the expected offset is nought; a model with its origin elsewhere is not
	// checked here, as no checkout without the packs has one.
	ACataclysmProjectile* Turned = Lob();
	if (TestNotNull(TEXT("a fourth lob"), Turned))
	{
		const FQuat Turn(FRotator(90.0f, 0.0f, 0.0f));
		Turned->DrawBodyAs(Cube, 40.0f, /*bPointsAlong=*/false, Turn);
		const FTransform Body = Turned->PlaceholderBody->GetRelativeTransform();
		TestTrue(TEXT("**the body is turned as asked**"), Body.GetRotation().Equals(Turn, 1.0e-4));
		TestTrue(*FString::Printf(TEXT("**and centred: (%s)**"), *Body.GetLocation().ToString()),
				 Body.GetLocation().Equals(FVector::ZeroVector, 0.01));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotModelPlayerLobsTest,
	"Cataclysm.ShotModel.CatapultStoneArtilleryStrikeAndBileFlaskAreDrawnAsTheirModelsAndSkirmishAndBloodPyreAreNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The three player skills with a lob model, each its row of DT_WeaponSkills used once: Catapult Stone the boulder,
 * Artillery Strike the arrow pointing along its flight, Bile Flask the bottle. THE CONTROLS ask for none: Skirmish, a
 * projectile skill with no model in the table, and Blood Pyre, whose lob is burning blood since 2026-12-23.
 */
bool FCataclysmShotModelPlayerLobsTest::RunTest(const FString&)
{
	using namespace CataclysmShotModelTest;
	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	if (!TestNotNull(TEXT("DT_WeaponSkills loads"), Skills))
	{
		return false;
	}
	bool bAnyArtMissing = false;
	const TCHAR* Rows[] = {TEXT("War_Warhammer_Special"), TEXT("War_2H_Crossbow_Ultimate"), TEXT("Demonic_Fist_Special"),
						   TEXT("Pestilence_Fist_Special"), TEXT("War_Sword_Special")};
	for (const TCHAR* RowName : Rows)
	{
		const FCataclysmWeaponSkillRow* Row = Skills->FindRow<FCataclysmWeaponSkillRow>(FName(RowName), TEXT("ShotModel"));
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
		FBody User(World);
		const TArray<ACataclysmProjectile*> Shots = User.UseRow(World, FName(RowName), *Row);
		if (!TestTrue(FString::Printf(TEXT("%s is used and fires"), *Row->SkillName), Shots.Num() >= 1))
		{
			continue;
		}
		const FCataclysmShotModel* Model = FCataclysmShotModels::ForSkillRow(FName(RowName));
		if (FName(RowName) == FName(TEXT("War_Sword_Special")) || FName(RowName) == FName(TEXT("Demonic_Fist_Special")))
		{
			TestNull(*FString::Printf(TEXT("CONTROL: %s has no lob model"), *Row->SkillName), Model);
			TestTrue(TEXT("**CONTROL: and its shot asks for none**"), Shots[0]->ModelAskedFor().IsEmpty());
			continue;
		}
		if (!TestNotNull(FString::Printf(TEXT("%s has a model"), *Row->SkillName), Model))
		{
			continue;
		}
		for (const ACataclysmProjectile* Shot : Shots)
		{
			bAnyArtMissing |= !CheckDrawnAs(*this, *Shot, *Model, Row->SkillName);
		}
	}
	const FCataclysmShotModel* Strike = FCataclysmShotModels::ForSkillRow(FName(TEXT("War_2H_Crossbow_Ultimate")));
	TestTrue(TEXT("Artillery Strike's lob is the falling arrow"),
			 Strike && FString(Strike->Path) == FString(FCataclysmFallingArrow::MeshPath));
	if (bAnyArtMissing)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("An art pack a lob model comes from is not installed, so whether "
														 "the shot holds the model at its width is not checked."));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShotModelCreaturesTest,
	"Cataclysm.ShotModel.TheCenturionsSwordAndTheGatekeepersSoulfallAreDrawnAsTheirModelsAndTheMortarKeepsTheBall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The Centurion's thrown sword is drawn as a sword, 120 cm wide, pointing along its flight; the Gatekeeper's Soulfall as
 * Sevarog's comet, 40 cm, level. THE CONTROL: the Corrupted Sentinel's Brimstone Mortar, which no model fits (the
 * coordinating session, 2026-12-14), asks for none and keeps the ball.
 */
bool FCataclysmShotModelCreaturesTest::RunTest(const FString&)
{
	using namespace CataclysmShotModelTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FVector Aim(700.0f, 0.0f, 0.0f);
	bool bAnyArtMissing = false;

	// THE SWORD IS THE ONE THE PLAYER HOLDS, so its turn is the one the thrown-weapon tests check: its path is its Weapon
	// Meshes row's mesh. Needs only the table, which is in git.
	const FCataclysmShotModel& SwordModel = FCataclysmShotModels::CenturionSword();
	const UDataTable* WeaponMeshes = UCataclysmWeaponMeshes::LoadTable();
	const FCataclysmWeaponMeshRow* SwordRow = WeaponMeshes
		? WeaponMeshes->FindRow<FCataclysmWeaponMeshRow>(SwordModel.TurnOfBase, TEXT("ShotModel"), false)
		: nullptr;
	if (TestNotNull(TEXT("the sword's Weapon Meshes row"), SwordRow))
	{
		TestEqual(TEXT("**the sword's model is its row's mesh**"),
				  FSoftObjectPath(SwordModel.Path).GetLongPackageName(), SwordRow->Mesh);
	}

	ACataclysmCenturionCharacter* Centurion =
		World->SpawnActor<ACataclysmCenturionCharacter>(FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("a Centurion"), Centurion))
	{
		Centurion->UseEnemyAbility(ACataclysmCenturionCharacter::ThrowAbility, nullptr, Aim);
		const ACataclysmProjectile* Sword = ShotOf(World, Centurion);
		if (TestNotNull(TEXT("its sword flies"), Sword))
		{
			TestEqual(TEXT("its sword is drawn 120 cm long, 60 cm each way from its middle"),
					  FCataclysmShotModels::CenturionSword().DrawnRadiusCm, 60.0f);
			bAnyArtMissing |= !CheckDrawnAs(*this, *Sword, FCataclysmShotModels::CenturionSword(), TEXT("The sword"));
		}
	}

	ACataclysmGatekeeperCharacter* Gatekeeper =
		World->SpawnActor<ACataclysmGatekeeperCharacter>(FVector(0.0f, 2000.0f, 100.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("a Gatekeeper"), Gatekeeper))
	{
		Gatekeeper->UseEnemyAbility(ACataclysmGatekeeperCharacter::SoulfallAbility, nullptr,
									Aim + FVector(0.0f, 2000.0f, 0.0f));
		const ACataclysmProjectile* Soulfall = ShotOf(World, Gatekeeper);
		if (TestNotNull(TEXT("its Soulfall flies"), Soulfall))
		{
			bAnyArtMissing |=
				!CheckDrawnAs(*this, *Soulfall, FCataclysmShotModels::GatekeeperSoulfall(), TEXT("Soulfall"));
		}
	}

	ACataclysmCorruptedSentinelCharacter* Sentinel =
		World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(FVector(0.0f, -2000.0f, 100.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("a Corrupted Sentinel"), Sentinel))
	{
		Sentinel->UseEnemyAbility(ACataclysmCorruptedSentinelCharacter::BrimstoneMortarAbility, nullptr,
								  Aim + FVector(0.0f, -2000.0f, 0.0f));
		const ACataclysmProjectile* Mortar = ShotOf(World, Sentinel);
		if (TestNotNull(TEXT("CONTROL: its mortar flies"), Mortar))
		{
			TestTrue(TEXT("**CONTROL: Brimstone Mortar asks for no model**"), Mortar->ModelAskedFor().IsEmpty());
			TestEqual(TEXT("**and keeps the ball**"), Mortar->DrawnBodyRadiusCm(), 0.0f);
		}
	}
	if (bAnyArtMissing)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("An art pack a lob model comes from is not installed, so whether "
														 "the shot holds the model at its width is not checked."));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
