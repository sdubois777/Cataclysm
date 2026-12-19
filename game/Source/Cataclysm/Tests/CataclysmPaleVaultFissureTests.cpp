// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Components/SphereComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Pale Vault's fissure, DTH-SPR-M-5, accepted by the coordinating session on 2026-12-19: "Your Pale Vault drives a
 * fissure 8 meters on in the direction you vaulted, striking everything on it for 100% weapon damage".
 * `movement_fissure_metres`, read by `UCataclysmMovementSkill::FissureCm` and struck by `StrikeTheFissure`.
 *
 * PALE VAULT IS ITS ROW IN `DT_WeaponSkills` (`PaleVaultRowName`), read here rather than copied, so the test uses the
 * leap's range, radius and 150% as the workbook states them. Each user stands at the origin of its own lane, facing
 * along +X, so a leap used with no player controller lands its whole 10 m along +X. Lanes stand 60 m apart along Y,
 * beyond every reach here. NO BLOW CRITS, and no body evades, so a blow's loss is its per cent of the same weapon damage.
 */
namespace CataclysmPaleVaultFissureTest
{
	constexpr float Metre = 100.0f;
	constexpr float Pool = 100000.0f;
	constexpr float LaneApart = 60.0f * Metre;

	/** Pale Vault's row in `DT_WeaponSkills`: the Death Spear's movement. */
	constexpr const TCHAR* PaleVaultRowName = TEXT("Death_Spear_Movement");

	/** The tag cell the workbook's row will carry: the skill's weapon, element and slot. */
	constexpr const TCHAR* PaleVaultRowTags = TEXT("Item.Weapon.Spear, Element.Death, Slot.Movement");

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

		FVector Where() const
		{
			return Actor->GetActorLocation();
		}

		/** Replace the stat lines with these, as a row's, each scoped by its tag cell. No base on any stat. */
		void Carry(const TArray<FLine>& Lines) const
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

		/** Pale Vault in the movement slot, as its row states it, or null. */
		UCataclysmMovementSkill* GrantPaleVault(const FCataclysmWeaponSkillRow& Row) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmMovementSkill::StaticClass(), ECataclysmAbilitySlot::Movement, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmMovementSkill* Granted = Spec ? Cast<UCataclysmMovementSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = Row.SkillName;
				Granted->Params = UCataclysmSkillShapes::ParseParams(Row.ShapeParams);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Row.Tags);
				Granted->DamagePercentOverride = Row.DamagePercent;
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

	/** The fissure's row at 8 m, and the shotgun stat beside it when `bShotgun`. */
	TArray<FLine> FissureLines(bool bShotgun)
	{
		TArray<FLine> Lines = {{UCataclysmMovementSkill::MovementFissureMetresStat, 8.0f, PaleVaultRowTags}};
		if (bShotgun)
		{
			Lines.Add({UCataclysmSkillTemplate::CanShotgunStat, 1.0f, PaleVaultRowTags});
		}
		return Lines;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPaleVaultFissureTest,
	"Cataclysm.PaleVaultFissure.PaleVaultDrivesAFissure8MetresOnTheWayItVaultedStrikingWhatTheLandingDidNotUnlessItShotguns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * FOUR LANES, each a user leaping 10 m along +X from its own origin to land at (10 m, 0):
 *
 * - CONTROL, no row: the enemy 4 m on from the landing, on the way it vaulted and outside the landing's 3 m, is not
 *   struck; the one 2.5 m beside the landing point, inside the 3 m, is.
 * - THE ROW, 8 m: the enemy 4 m on is struck for 100% weapon damage, two thirds of what the landing's 150% takes from
 *   the one beside the landing point. The one 9 m on, past the 8 m, and the one 4 m on and 2.5 m to the side, past the
 *   1.5 m, are not struck. The one 2 m on, inside the landing's 3 m and on the line, is struck once: what the one beside
 *   the landing point lost, and no more (the once-per-target-per-use default, judgement 2 of 2026-12-19).
 * - THE ROW AND THE SHOTGUN STAT: that same enemy 2 m on is struck by the landing and by the fissure, five thirds of the
 *   landing's blow (the owner's rule that the shotgun stat lifts the default at every decision point).
 * - THE WAY IT WENT, NOT THE WAY IT FACES: `StrikeTheFissure` called directly for a user facing +X, from a point to a
 *   landing 1 m along +Y, strikes the enemy 4 m on along +Y and not the one 4 m along +X. With no distance moved, the
 *   way it faces is used.
 */
bool FCataclysmPaleVaultFissureTest::RunTest(const FString&)
{
	using namespace CataclysmPaleVaultFissureTest;

	const UDataTable* Skills = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Row =
		Skills ? Skills->FindRow<FCataclysmWeaponSkillRow>(FName(PaleVaultRowName), TEXT("PaleVault")) : nullptr;
	if (!TestNotNull(TEXT("set-up: DT_WeaponSkills holds Pale Vault's row"), Row))
	{
		return false;
	}
	const FCataclysmSkillShapeParams RowParams = UCataclysmSkillShapes::ParseParams(Row->ShapeParams);
	AddInfo(FString::Printf(TEXT("PALE VAULT'S ROW: \"%s\", %.0f%%"), *Row->ShapeParams, Row->DamagePercent));
	if (!TestTrue(TEXT("set-up: Pale Vault is a 10 m leap striking within 3 m"),
			RowParams.MovementMode == ECataclysmMovementMode::Leap && FMath::IsNearlyEqual(RowParams.RangeCm, 10.0f * Metre)
				&& FMath::IsNearlyEqual(RowParams.RadiusCm, 3.0f * Metre))
		|| !TestTrue(TEXT("set-up: its blow is above 100% weapon damage, so the fissure's 100% is told apart"),
			Row->DamagePercent > 110.0f))
	{
		return false;
	}
	const float FissureShare = UCataclysmMovementSkill::FissurePercentOfWeaponDamage / Row->DamagePercent;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

	const FVector Landing(10.0f * Metre, 0.0f, 0.0f);

	// CONTROL.
	{
		const FVector Lane(0.0f, 0.0f, 0.0f);
		FBody User(World, Lane);
		FBody BesideTheLanding(World, Lane + Landing + FVector(0.0f, 2.5f * Metre, 0.0f));
		FBody FourOn(World, Lane + Landing + FVector(4.0f * Metre, 0.0f, 0.0f));
		UCataclysmMovementSkill* Vault = User.GrantPaleVault(*Row);
		if (TestTrue(TEXT("control set-up: Pale Vault was used"), User.Use(Vault)))
		{
			TestEqual(TEXT("control set-up: it landed 10 m along"), static_cast<float>(User.Where().X),
					  10.0f * Metre, 5.0f);
			TestTrue(TEXT("control: the landing struck the enemy beside it"), BesideTheLanding.Lost() > 0.0f);
			TestEqual(TEXT("CONTROL: WITHOUT THE ROW, THE ENEMY 4 M ON IS NOT STRUCK"), FourOn.Lost(), 0.0f);
			TestEqual(TEXT("and no fissure was struck"), Vault->LastFissureTo, FVector::ZeroVector);
		}
	}

	// THE ROW.
	{
		const FVector Lane(0.0f, LaneApart, 0.0f);
		FBody User(World, Lane);
		FBody BesideTheLanding(World, Lane + Landing + FVector(0.0f, 2.5f * Metre, 0.0f));
		FBody TwoOn(World, Lane + Landing + FVector(2.0f * Metre, 0.0f, 0.0f));
		FBody FourOn(World, Lane + Landing + FVector(4.0f * Metre, 0.0f, 0.0f));
		FBody FourOnAndBeside(World, Lane + Landing + FVector(4.0f * Metre, 2.5f * Metre, 0.0f));
		FBody NineOn(World, Lane + Landing + FVector(9.0f * Metre, 0.0f, 0.0f));
		User.Carry(FissureLines(/*bShotgun=*/false));
		UCataclysmMovementSkill* Vault = User.GrantPaleVault(*Row);
		if (TestTrue(TEXT("set-up: Pale Vault was used"), User.Use(Vault))
			&& TestTrue(TEXT("set-up: the landing struck the enemy beside it"), BesideTheLanding.Lost() > 0.0f))
		{
			const float Landed = BesideTheLanding.Lost();
			AddInfo(FString::Printf(TEXT("THE ROW: landing %.2f; 4 m on %.2f (x%.4f); 2 m on %.2f; fissure from (%.0f, %.0f) "
										 "to (%.0f, %.0f)"),
									Landed, FourOn.Lost(), FourOn.Lost() / Landed, TwoOn.Lost(), Vault->LastFissureFrom.X,
									Vault->LastFissureFrom.Y - Lane.Y, Vault->LastFissureTo.X,
									Vault->LastFissureTo.Y - Lane.Y));
			// THE SEGMENT LIES 1.5 M INSIDE EACH END, so the line with its rounded ends reaches 8 m and no further.
			TestEqual(TEXT("THE FISSURE RUNS 8 M ON FROM THE LANDING, THE WAY IT VAULTED: its segment ends 6.5 m on"),
					  FVector::Dist2D(Vault->LastFissureTo, Lane + Landing + FVector(6.5f * Metre, 0.0f, 0.0f)), 0.0,
					  5.0);
			TestEqual(TEXT("THE ENEMY 4 M ON IS STRUCK FOR 100% WEAPON DAMAGE: two thirds of the landing's 150%"),
					  FourOn.Lost() / Landed, FissureShare, FissureShare * 0.01f);
			TestEqual(TEXT("the one 9 m on, past the 8 m, is not struck"), NineOn.Lost(), 0.0f);
			TestEqual(TEXT("the one 2.5 m beside the line, past its 1.5 m, is not struck"), FourOnAndBeside.Lost(), 0.0f);
			TestEqual(TEXT("THE ONE INSIDE THE LANDING AND ON THE LINE IS STRUCK ONCE, by the landing"), TwoOn.Lost(),
					  Landed, Landed * 0.01f);
		}
	}

	// THE ROW AND THE SHOTGUN STAT.
	{
		const FVector Lane(0.0f, 2.0f * LaneApart, 0.0f);
		FBody User(World, Lane);
		FBody BesideTheLanding(World, Lane + Landing + FVector(0.0f, 2.5f * Metre, 0.0f));
		FBody TwoOn(World, Lane + Landing + FVector(2.0f * Metre, 0.0f, 0.0f));
		User.Carry(FissureLines(/*bShotgun=*/true));
		UCataclysmMovementSkill* Vault = User.GrantPaleVault(*Row);
		if (TestTrue(TEXT("shotgun set-up: Pale Vault was used"), User.Use(Vault))
			&& TestTrue(TEXT("shotgun set-up: the landing struck the enemy beside it"), BesideTheLanding.Lost() > 0.0f))
		{
			const float Landed = BesideTheLanding.Lost();
			AddInfo(FString::Printf(TEXT("THE SHOTGUN: landing %.2f; 2 m on %.2f (x%.4f)"), Landed, TwoOn.Lost(),
									TwoOn.Lost() / Landed));
			TestEqual(TEXT("WITH THE SHOTGUN STAT, THE ONE INSIDE THE LANDING AND ON THE LINE IS STRUCK BY BOTH"),
					  TwoOn.Lost() / Landed, 1.0f + FissureShare, (1.0f + FissureShare) * 0.01f);
		}
	}

	// THE WAY IT WENT, NOT THE WAY IT FACES.
	{
		const FVector Lane(0.0f, 3.0f * LaneApart, 0.0f);
		FBody User(World, Lane);
		const FVector Went = Lane + FVector(0.0f, 1.0f * Metre, 0.0f);
		FBody AlongTheWayItWent(World, Went + FVector(0.0f, 4.0f * Metre, 0.0f));
		FBody AlongTheWayItFaces(World, Went + FVector(4.0f * Metre, 0.0f, 0.0f));
		const FVector Stood = Lane + FVector(0.0f, 20.0f * Metre, 0.0f);
		FBody AheadWhereItStood(World, Stood + FVector(4.0f * Metre, 0.0f, 0.0f));
		FBody BesideWhereItStood(World, Stood + FVector(0.0f, 4.0f * Metre, 0.0f));
		User.Carry(FissureLines(/*bShotgun=*/false));
		UCataclysmMovementSkill* Vault = User.GrantPaleVault(*Row);
		if (TestNotNull(TEXT("direction set-up: Pale Vault was granted"), Vault)
			&& TestTrue(TEXT("direction set-up: the user faces +X"),
				User.Actor->GetActorForwardVector().Equals(FVector::ForwardVector, 0.01f)))
		{
			Vault->StrikeTheFissure(Lane, Went, TArray<AActor*>());
			TestTrue(TEXT("THE FISSURE FOLLOWS THE WAY IT WENT: the enemy 4 m on along +Y is struck"),
				AlongTheWayItWent.Lost() > 0.0f);
			TestEqual(TEXT("and not the way it faces: the one 4 m along +X is not"), AlongTheWayItFaces.Lost(), 0.0f);

			Vault->StrikeTheFissure(Stood, Stood, TArray<AActor*>());
			TestTrue(TEXT("HAVING MOVED NOWHERE, IT FOLLOWS THE WAY IT FACES: the enemy 4 m along +X is struck"),
				AheadWhereItStood.Lost() > 0.0f);
			TestEqual(TEXT("and not the one 4 m along +Y"), BesideWhereItStood.Lost(), 0.0f);
		}
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
