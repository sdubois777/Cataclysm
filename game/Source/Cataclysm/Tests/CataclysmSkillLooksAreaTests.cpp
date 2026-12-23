// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AS LARGE AS WHAT IT STRIKES. The owner asked on 2026-12-23 for the new effects to be tried with "aoe scaling from just the base aoe
 * stat". So a player WEARS that stat, in gems on a helm, and uses every skill that draws effects of its own at 100, 150 and 200 percent.
 * The radius a skill should have is worked out here from its row and that percent, and compared with what is drawn, with the ground and
 * the terrain it leaves, and with which of two enemies is struck: one just inside it and one just outside.
 */
namespace CataclysmSkillLooksAreaTest
{
	constexpr float M = 100.0f;

	struct FWearer
	{
		FWearer(UWorld* World, const FString& Weapon, int32 Gems)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(*Weapon), FName(TEXT("Demonic")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			if (!System || !Equipment)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(TEXT("Weapon_") + Weapon));
			Held.DamageTypes = {FName(TEXT("Demonic"))};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			for (int32 Index = 0; Index < Gems; ++Index)
			{
				FCataclysmSocket& Socket = Helm.Sockets.AddDefaulted_GetRef();
				Socket.Gem = FName(TEXT("Gem_Of_Area"));
				Socket.GemRarity = ECataclysmRarity::Legendary;
			}
			Equipment->EquipInto(Helm, ECataclysmGearSlot::Head, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
		}

		/** The skill of the Demonic table with this row, as a weapon grants it. */
		UCataclysmSkillTemplate* Learn(FName SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		bool UseAimedAt(UCataclysmSkillTemplate& Skill, const FVector& Point) const
		{
			Skill.ClickedTarget = Character->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator);
			return System->TryActivateAbility(Skill.GetCurrentAbilitySpecHandle());
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	bool WasStruck(const AActor* Enemy)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Enemy);
		return System && System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
			< System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksAreaTest,
								 "Cataclysm.SkillLooksArea.EverySkillIsDrawnAsLargeAsItStrikesAtAnyAreaOfEffect",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillLooksAreaTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	TSet<FName> Rows;
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		Rows.Add(FName(Visual.SkillRow));
	}
	int32 Circles = 0, Grounds = 0, Terrains = 0, Ridges = 0, Probed = 0;
	for (const FName Row : Rows)
	{
		TArray<FString> Parts;
		Row.ToString().ParseIntoArray(Parts, TEXT("_"));
		if (Parts.Num() != 3 || Parts[2] == TEXT("Basic"))
		{
			continue;
		}
		for (const int32 Gems : {0, 1, 2})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			FWearer User(World, Parts[1], Gems);
			UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
			const FString What = FString::Printf(TEXT("%s at %d percent"), *Row.ToString(), 100 + 50 * Gems);
			if (!TestNotNull(*(What + TEXT(": set-up: the skill")), Skill))
			{
				continue;
			}
			const float Area = 1.0f + 0.5f * Gems;
			TestEqual(*(What + TEXT(": set-up: what the helm gives")), Skill->AreaOfEffectMultiplier(), Area, 0.001f);
			const bool bGrows = Skill->SkillTags.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.AOE"))));
			// WORKED OUT FROM THE ROW, not asked of the skill.
			const float Reach = Skill->Params.RadiusCm * (bGrows ? Area : 1.0f);
			const bool bStrike = Skill->IsA<UCataclysmStrikeSkill>();
			const bool bMoves = Skill->IsA<UCataclysmMovementSkill>();
			const bool bThrows = Skill->IsA<UCataclysmProjectileSkill>();
			const bool bCircle = Reach > 0.0f && (bStrike || bMoves) && Parts[2] != TEXT("Ultimate") || Parts[2] == TEXT("Ultimate") && bStrike;

			// WHERE IT STRIKES: a strike from its user, ahead of it; a movement round where it comes down, to the side of its way.
			const FVector Aim(6.0f * M, 0.0f, 0.0f);
			const bool bReturns = Row == FName(TEXT("Demonic_Dagger_Special"));
			const FVector Middle = bStrike || bReturns ? FVector::ZeroVector : Aim;
			const FVector Out = bStrike ? FVector::ForwardVector : FVector::RightVector;
			ACataclysmEnemyCharacter* Inside = nullptr;
			ACataclysmEnemyCharacter* Outside = nullptr;
			if (bReturns)
			{
				TestTrue(*(What + TEXT(": set-up: the image is left")), User.UseAimedAt(*Skill, Aim));
				CataclysmTestWorld::RunClock(World, 0.2f);
				User.Character->SetActorLocation(Aim);
				Answer.Asked.Reset();
			}
			if (bCircle)
			{
				const float Body = 45.0f;
				Inside = EnemyAt(World, Middle + Out * (Reach - 15.0f));
				Outside = EnemyAt(World, Middle + Out * (Reach + 2.0f * Body + 15.0f));
			}
			TestTrue(*(What + TEXT(": it is used")), User.UseAimedAt(*Skill, bReturns ? FVector::ZeroVector : Aim));
			CataclysmTestWorld::RunClock(World, bMoves ? 1.6f : 1.0f);
			if (UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Skill))
			{
				if (ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f)))
				{
					Buff->NoteBlowLanded(Struck, Struck->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
				}
			}
			if (Inside && Outside)
			{
				++Probed;
				TestTrue(*(What + TEXT(": an enemy just inside its reach is struck")), WasStruck(Inside));
				TestFalse(*(What + TEXT(": and one just outside is not")), WasStruck(Outside));
			}

			for (const FCataclysmSkillVisuals::FAsked& One : Answer.Asked)
			{
				const bool bRadius = One.Size == ECataclysmVisualSize::Radius;
				if (!bRadius && !(bStrike && One.Size == ECataclysmVisualSize::Length))
				{
					continue;
				}
				++Circles;
				const float Should = Reach > 0.0f && (bStrike || bMoves || bThrows) ? Reach : Skill->Params.TerrainSizeCm * Area;
				TestEqual(*FString::Printf(TEXT("%s: %s IS DRAWN AS LARGE AS IT STRIKES"), *What, One.Path), One.DrawnCm, Should,
						  Should * 0.02f);
			}
			for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
			{
				++Terrains;
				const float Should = Skill->Params.TerrainSizeCm * Area;
				const double Long = FVector::Dist2D(It->GetActorLocation(), It->FarEnd);
				const bool bRidge = Skill->Params.Terrain == TEXT("Wall");
				Ridges += bRidge ? 1 : 0;
				TestEqual(*(What + TEXT(": THE TERRAIN IT LEAVES")), bRidge ? static_cast<float>(Long) : It->RadiusCm, Should, Should * 0.02f);
			}
			for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
			{
				++Grounds;
				const float Should = Skill->Params.GroundRadiusCm * Area;
				TestEqual(*(What + TEXT(": THE BURNING GROUND IT LEAVES")), It->RadiusCm, Should, Should * 0.02f);
			}
		}
	}
	// THE CONTROL: this test looked at each kind.
	TestTrue(*FString::Printf(TEXT("effects %d, terrains %d of them ridges %d, burning grounds %d, enemies placed %d times"), Circles, Terrains,
							  Ridges, Grounds, Probed),
			 Circles >= 30 && Terrains >= 12 && Ridges == 3 && Grounds >= 15 && Probed >= 27);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksCutShortTest, "Cataclysm.SkillLooksArea.MoltenCrushCutShortLosesTheHammersGlow",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The hammer is heated as the swing begins. The use is then cancelled, as a movement skill or a hit does it. */
bool FCataclysmSkillLooksCutShortTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FWearer User(World, TEXT("Warhammer"), 0);
	UCataclysmSkillTemplate* Crush = User.System ? User.Learn(TEXT("Demonic_Warhammer_Heavy")) : nullptr;
	UStaticMeshComponent* Hammer = nullptr;
	if (User.Character)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(User.Character);
		UStaticMeshComponent** Found =
			All.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == TEXT("RightHandWeapon"); });
		Hammer = Found ? *Found : nullptr;
	}
	if (!TestTrue(TEXT("set-up"), Crush && Hammer))
	{
		return false;
	}
	// ANY MODEL: the hammer's own is a bought pack's.
	Hammer->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	TestTrue(TEXT("it is used"), User.UseAimedAt(*Crush, FVector(2.0f * M, 0.0f, 0.0f)));
	if (!TestTrue(TEXT("set-up: its blow is still to come"), Crush->IsWaitingForTheSwingToConnect())
		|| !TestNotNull(TEXT("set-up: and the hammer is heated"), Hammer->GetOverlayMaterial()))
	{
		return false;
	}
	User.System->CancelAllAbilities();
	TestFalse(TEXT("set-up: it is given up"), Crush->IsActive());
	float Cools = 0.0f;
	const UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Hammer->GetOverlayMaterial());
	TestTrue(TEXT("THE GLOW IS TOLD TO COOL NOW"), Paint && Paint->GetScalarParameterValue(TEXT("CoolsAt"), Cools)
			 && FMath::IsNearlyEqual(Cools, static_cast<float>(World->GetTimeSeconds()), 0.02f));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestNull(TEXT("and is gone within its half second"), Hammer->GetOverlayMaterial());
	return true;
}

#endif
