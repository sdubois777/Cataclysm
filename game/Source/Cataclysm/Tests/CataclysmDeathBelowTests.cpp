// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDeathBelow.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
 * WHAT DEATH'S STAFF AND SWORD SHOW, 2026-12-24. How it looks is judged in pictures. HERE: that it reaches as far as the blow at half, whole and double area,
 * that each moment is told once and to whom it happened, also with the skills' enchantments, and that nothing stays when its skill is over.
 */
namespace CataclysmDeathBelowTest
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmDeathSign;
	using FAsked = FCataclysmSkillVisuals::FAsked;
	constexpr float M = 100.0f;
	/** Where a piece is told how long it is, among the numbers of its material (`ACataclysmModelLook::NumbersEach`). */
	constexpr int32 LengthAt = 3;

	/** A player who holds this weapon of Death, and can learn its skills. */
	struct FUser
	{
		FUser(UWorld* World, const TCHAR* Weapon)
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
			State->SetCreationChoice(FName(Weapon), FName(TEXT("Death")));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			if (!System || !Equipment)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(FString(TEXT("Weapon_")) + Weapon));
			Held.DamageTypes = {FName(TEXT("Death"))};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		template <typename T>
		T* Learn(const TCHAR* SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!System || !UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			T* Skill = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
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

		/** The whole of what this user wears: a flat row for one stat, for every skill. */
		void Wears(const TCHAR* Stat, float Value) const
		{
			FCataclysmStatModifier Worn;
			Worn.Bucket = ECataclysmStatBucket::Flat;
			Worn.Source = ECataclysmModifierSource::Enchantment;
			Worn.Value = Value;
			TMap<FName, FCataclysmStatInputs> Lines;
			Lines.FindOrAdd(FName(Stat)).Modifiers.Add(Worn);
			System->SetStatInputs(MoveTemp(Lines));
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where, float Health = 10000000.0f)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(Health);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** What was asked at this moment of this skill of the looks that are made of models; with a path, of the effects. */
	TArray<FAsked> AskedAt(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, const TCHAR* Row, EMoment Moment, const TCHAR* Path = nullptr)
	{
		return Answer.Asked.FilterByPredicate([&](const FAsked& One)
		{
			return One.SkillRow == Row && One.Moment == Moment && (Path ? One.Path && FString(One.Path).Contains(Path) : !One.Path);
		});
	}

	bool IsSeen(const ACataclysmPlayerCharacter& Body)
	{
		return Body.GetMesh() && Body.GetMesh()->IsVisible() && !Body.IsHidden();
	}

	TArray<ACataclysmModelLook*> LooksIn(UWorld* World)
	{
		TArray<ACataclysmModelLook*> All;
		for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
		{
			if (!It->IsEnding())
			{
				All.Add(*It);
			}
		}
		return All;
	}

	const UInstancedStaticMeshComponent* PiecesOf(const ACataclysmModelLook* Look, ESign Sign)
	{
		return Look ? Look->DrawnWith(FCataclysmDeathSigns::ModelOf(Sign)) : nullptr;
	}
}

#define CATACLYSM_DEATH_BELOW_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowArmsTest, "Cataclysm.DeathBelow.ArmsStandAllOverTheCircleThatIsHeldAndNoneOutsideIt")
{
	using namespace CataclysmDeathBelowTest;
	int32 Before = 0;
	for (const float RadiusCm : {250.0f, 500.0f, 1000.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const AActor* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		const FVector Middle(700.0, 0.0, 0.0);
		const UInstancedStaticMeshComponent* Arms = PiecesOf(FCataclysmDeathBelow::ArmsReach(*User, Middle, RadiusCm, 2.4f), ESign::DeadArm);
		if (!TestNotNull(TEXT("arms"), Arms))
		{
			return false;
		}
		TestEqual(TEXT("as many as so large a circle has"), Arms->GetInstanceCount(), FCataclysmDeathBelow::ArmsFor(RadiusCm));
		TestTrue(TEXT("never fewer in a larger one, and never more than are drawn at once"), Arms->GetInstanceCount() >= Before && Arms->GetInstanceCount() <= FCataclysmDeathBelow::MostArms);
		Before = Arms->GetInstanceCount();
		double Farthest = 0.0;
		TArray<int32> Quarters = {0, 0, 0, 0};
		for (int32 Index = 0; Index < Arms->GetInstanceCount(); ++Index)
		{
			FTransform Stands;
			Arms->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
			const FVector Off = Stands.GetLocation() - Middle;
			Farthest = FMath::Max(Farthest, Off.Size2D());
			++Quarters[(Off.X > 0.0 ? 1 : 0) + (Off.Y > 0.0 ? 2 : 0)];
		}
		TestTrue(*FString::Printf(TEXT("**THE FARTHEST STANDS AT THE EDGE OF %.0f cm AND NOT BEYOND IT**, not at %.0f"), RadiusCm, Farthest), Farthest <= RadiusCm && Farthest > RadiusCm * 0.8);
		TestTrue(TEXT("and there are some on every side"), !Quarters.Contains(0));
		CataclysmTestWorld::RunClock(World, 3.0f);
		TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowLanceTest, "Cataclysm.DeathBelow.TheLanceIsAsLongAsItsShotFliesAndAsWideAsItStrikes")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Staff_Heavy");
	for (const float Area : {0.5f, 1.0f, 2.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		const float LongCm = 1400.0f, WideCm = 120.0f * Area;
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(User, FVector::ZeroVector, FVector(LongCm, 0.0f, 0.0f), WideCm, 2400.0f, /*InPierce=*/99, /*bInReturns=*/false,
			100.0f, FGameplayTagContainer(), /*bInBurns=*/false);
		if (!TestNotNull(TEXT("set-up: a shot"), Shot))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		FCataclysmDeathLooks::Look.Begin(*User, Row, EMoment::Flight, TEXT("Death"), Place, Shot->GetRootComponent());
		double Farthest = 0.0, Aside = 0.0;
		TSet<const ACataclysmModelLook*> Seen;
		for (int32 Step = 0; Step < 60; ++Step)
		{
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
			for (const ACataclysmModelLook* Look : LooksIn(World))
			{
				bool bSeenBefore = false;
				Seen.Add(Look, &bSeenBefore);
				const UInstancedStaticMeshComponent* Bones = bSeenBefore ? nullptr : PiecesOf(Look, ESign::Bones);
				for (int32 Index = 0; Bones && Index < Bones->GetInstanceCount(); ++Index)
				{
					FTransform Stands;
					Bones->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
					const float Long = Bones->PerInstanceSMCustomData[Index * ACataclysmModelLook::NumbersEach + LengthAt];
					const FVector Ends = Stands.GetLocation() + Stands.GetUnitAxis(EAxis::X) * Long;
					Farthest = FMath::Max(Farthest, Ends.X);
					Aside = FMath::Max(Aside, FMath::Abs(Ends.Y));
				}
			}
		}
		TestTrue(*FString::Printf(TEXT("**AS FAR AS %.0f cm**, not %.0f"), LongCm, Farthest), Farthest > LongCm * 0.93 && Farthest < LongCm + 60.0);
		TestTrue(*FString::Printf(TEXT("**AND %.0f cm TO EACH SIDE**, not %.0f"), WideCm, Aside), Aside > WideCm * 0.85 && Aside < WideCm * 1.1);
		CataclysmTestWorld::RunClock(World, 1.5f);
		TestEqual(TEXT("**IT CRUMBLES, and none stays**"), LooksIn(World).Num(), 0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowIciclesTest, "Cataclysm.DeathBelow.IciclesHangOnTheBladeGrowWithTheFervourAndOneMoreFreezesForAKill")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Sword_Support");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Sword"));
	UStaticMesh* Long = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestTrue(TEXT("set-up"), User.System && Long))
	{
		return false;
	}
	UStaticMeshComponent* Blade = NewObject<UStaticMeshComponent>(User.Character);
	Blade->SetStaticMesh(Long);
	Blade->SetupAttachment(User.Character->GetRootComponent());
	Blade->RegisterComponent();
	const FCataclysmVisualPlace Place;
	AActor* Cold = FCataclysmDeathLooks::Look.Begin(*User.Character, Row, EMoment::Weapon, TEXT("Death"), Place, Blade);
	const TArray<ACataclysmModelLook*> Rows = LooksIn(World);
	const UInstancedStaticMeshComponent* Icicles = Rows.Num() == 1 ? PiecesOf(Rows[0], ESign::Icicles) : nullptr;
	if (!TestTrue(TEXT("one row of icicles"), Cold && Icicles))
	{
		return false;
	}
	const auto More = [Icicles]
	{
		UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Icicles->GetMaterial(0));
		return Paint ? Paint->K2_GetVectorParameterValue(FCataclysmDeathBelow::More) : FLinearColor(-1.0f, -1.0f, -1.0f);
	};
	TestEqual(TEXT("with all the Fervour they are whole"), More().B, 100.0f, 0.5f);
	User.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 0.0f);
	CataclysmTestWorld::RunClock(World, 0.5f);
	const FLinearColor Empty = More();
	TestTrue(TEXT("**WITHOUT IT THEY ARE SHORT, and still there**"), Empty.B > 20.0f && Empty.B < 50.0f);
	TestEqual(TEXT("CONTROL: none has been added"), Empty.R, 0.0f);
	for (int32 Kill = 1; Kill <= FCataclysmDeathBelow::MostMoreIcicles + 2; ++Kill)
	{
		FCataclysmDeathLooks::Look.Play(*User.Character, Row, EMoment::Eaten, TEXT("Death"), Place);
		TestEqual(TEXT("**ONE MORE FOR A KILL, as many as the model has**"), More().R, static_cast<float>(FMath::Min(Kill, FCataclysmDeathBelow::MostMoreIcicles)));
	}
	FCataclysmDeathLooks::Look.End(*Cold);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**THEY DROP WHEN IT ENDS**"), LooksIn(World).Num(), 0);
	FCataclysmDeathLooks::Look.Begin(*User.Character, Row, EMoment::Weapon, TEXT("Death"), Place, Blade);
	const TArray<ACataclysmModelLook*> Next = LooksIn(World);
	Icicles = Next.Num() == 1 ? PiecesOf(Next[0], ESign::Icicles) : nullptr;
	TestTrue(TEXT("and the next time it begins with the first ones alone"), Icicles && More().R == 0.0f);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowWarrantTest, "Cataclysm.DeathBelow.TheGraveKeepsAtTheEnemysHeelsAndTurnsAfterItWithoutAJump")
{
	using namespace CataclysmDeathBelowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(-900.0, 0.0, 0.0), FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector::ZeroVector);
	const FCataclysmVisualPlace Place;
	AActor* Warrant = User && Enemy
		? FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Sword_Special"), EMoment::Cursed, TEXT("Death"), Place, Enemy->GetRootComponent()) : nullptr;
	const TArray<ACataclysmModelLook*> First = LooksIn(World);
	if (!TestTrue(TEXT("one grave"), Warrant && First.Num() == 1))
	{
		return false;
	}
	const ACataclysmModelLook* Grave = First[0];
	const auto Walks = [&](const FVector& Way, int32 Frames, double& OutMostTurn, double& OutMostWay)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			const FVector Lay = Grave->GetActorLocation();
			const double Yaw = Grave->GetActorRotation().Yaw;
			Enemy->SetActorLocation(Enemy->GetActorLocation() + Way * 5.0, false, nullptr, ETeleportType::TeleportPhysics);
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
			OutMostTurn = FMath::Max(OutMostTurn, FMath::Abs(FRotator::NormalizeAxis(Grave->GetActorRotation().Yaw - Yaw)));
			OutMostWay = FMath::Max(OutMostWay, FVector::Dist2D(Lay, Grave->GetActorLocation()));
		}
	};
	double Turn = 0.0, Way = 0.0;
	Walks(FVector::ForwardVector, 90, Turn, Way);
	const FVector Behind = Grave->GetActorLocation() - Enemy->GetActorLocation();
	TestTrue(*FString::Printf(TEXT("**IT LIES BEHIND IT**, at %s"), *Behind.ToCompactString()), Behind.X < -60.0 && Behind.X > -190.0 && FMath::Abs(Behind.Y) < 10.0);
	Walks(-FVector::ForwardVector, 120, Turn, Way);
	TestTrue(TEXT("**AND TURNS ROUND AFTER IT**"), Grave->GetActorLocation().X > Enemy->GetActorLocation().X + 40.0);
	TestTrue(*FString::Printf(TEXT("**WITHOUT A JUMP**: at most %.1f degrees and %.1f cm in one frame"), Turn, Way), Turn < 16.0 && Way < 45.0);
	FCataclysmDeathLooks::Look.End(*Warrant);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("**NONE STAYS OF ONE THAT LIVES**"), LooksIn(World).Num(), 0);

	Warrant = FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Sword_Special"), EMoment::Cursed, TEXT("Death"), Place, Enemy->GetRootComponent());
	Enemy->SetHealth(1.0f);
	Enemy->HandleDeath();
	if (Warrant)
	{
		FCataclysmDeathLooks::Look.End(*Warrant);
	}
	TestEqual(TEXT("**A WHOLE GRAVE IS OPEN WHERE IT DIES**"), LooksIn(World).Num(), 1);
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestEqual(TEXT("and shuts"), LooksIn(World).Num(), 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowWraithTest, "Cataclysm.DeathBelow.AWraithsBodyIsHiddenFromItsFirstStepToItsLastAndLiesThereWhenItComesBack")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Staff_Movement");
	for (const bool bComesBack : {false, true})
	{
		const FString With = bComesBack ? TEXT(", there and back") : TEXT("");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Staff"));
		UCataclysmMovementSkill* Walk = User.Learn<UCataclysmMovementSkill>(Row);
		if (!TestTrue(TEXT("set-up: Wraithwalk") + With, Walk && IsSeen(*User.Character)))
		{
			return false;
		}
		if (bComesBack)
		{
			User.Wears(UCataclysmMovementSkill::MovementDriftsBackStat, 1.0f);
		}
		TestTrue(TEXT("set-up: used") + With, User.UseAimedAt(*Walk, FVector(12.0f * M, 0.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 0.4f);
		TestFalse(TEXT("**ITS BODY IS NOT SEEN ON THE WAY**") + With, IsSeen(*User.Character));
		TestEqual(TEXT("**IT DROPS AWAY, OR LIES THERE**") + With, AskedAt(Answer, Row, EMoment::Leave).Num(), bComesBack ? 0 : 1);
		TestEqual(TEXT("one or the other") + With, AskedAt(Answer, Row, EMoment::Mark).Num(), bComesBack ? 1 : 0);
		TestEqual(TEXT("**THE CLOTH FLIES**") + With, AskedAt(Answer, Row, EMoment::Carried).Num(), 1);
		for (int32 Step = 0; Step < 80 && Walk->IsActive(); ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
		}
		TestFalse(TEXT("set-up: it is over") + With, Walk->IsActive());
		TestTrue(TEXT("**AND THE BODY IS THERE AGAIN**") + With, IsSeen(*User.Character));
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowMercyTest, "Cataclysm.DeathBelow.MercyStrokesLineLiesOnTheOneItWillStrikeAlsoWhenAMinionDealsIt")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Sword_Heavy");
	for (const bool bByAMinion : {false, true})
	{
		const FString With = bByAMinion ? TEXT(", dealt by a minion") : TEXT("");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Sword"));
		UCataclysmStrikeSkill* Mercy = User.Learn<UCataclysmStrikeSkill>(Row);
		const ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(1.6f * M, 0.0f, 0.0f));
		const ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(8.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: Mercy Stroke and two enemies") + With, Mercy && Near && Far))
		{
			return false;
		}
		if (bByAMinion)
		{
			TestNotNull(TEXT("set-up: a minion beside the far one"), ACataclysmMinion::Spawn(User.Character, FVector(7.0f * M, 2.0f * M, 0.0f), 60.0f, /*bBurns=*/false, TEXT("Husk")));
			User.Wears(UCataclysmStrikeSkill::StrikeDealtByMinionMetresStat, 10.0f);
		}
		TestTrue(TEXT("set-up: used") + With, User.UseAimedAt(*Mercy, FVector(2.0f * M, 0.0f, 0.0f)));
		const TArray<FAsked> Lines = AskedAt(Answer, Row, EMoment::Cast);
		if (TestEqual(TEXT("**ONE LINE, FROM THE BEGINNING OF THE SWING**") + With, Lines.Num(), 1))
		{
			TestTrue(TEXT("**ON THE ONE IT WILL STRIKE**") + With, Lines[0].Body.Get() == (bByAMinion ? Far : Near));
			TestTrue(TEXT("until the blow falls") + With, Lines[0].Seconds > 0.1f);
		}
		CataclysmTestWorld::RunClock(World, 2.5f);
		const TArray<FAsked> Struck = AskedAt(Answer, Row, EMoment::Hit, TEXT("Reaped"));
		TestTrue(TEXT("**AND THAT ONE IS STRUCK**") + With, Struck.Num() == 1 && Struck[0].Body.Get() == (bByAMinion ? Far : Near));
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowStrideTest, "Cataclysm.DeathBelow.TheEdgeStaysPaleForAsLongAsTheStrideWouldStillHaveWaited")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Sword_Movement");
	for (const bool bKills : {false, true})
	{
		const FString With = bKills ? TEXT(", which kills") : TEXT(", which does not kill");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Sword"));
		UCataclysmMovementSkill* Stride = User.Learn<UCataclysmMovementSkill>(Row);
		if (!TestTrue(TEXT("set-up: Pale Stride and an enemy") + With, Stride && EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f), bKills ? 1.0f : 10000000.0f)))
		{
			return false;
		}
		TestTrue(TEXT("set-up: used") + With, User.UseAimedAt(*Stride, FVector(6.0f * M, 0.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 1.0f);
		const TArray<FAsked> Pale = AskedAt(Answer, Row, EMoment::Eaten);
		TestEqual(TEXT("**THE EDGE IS PALE AFTER A KILL ALONE**") + With, Pale.Num(), bKills ? 1 : 0);
		if (Pale.Num() == 1)
		{
			TestTrue(*FString::Printf(TEXT("**FOR WHAT WAS LEFT OF ITS 4.4 SECONDS**, not %.2f"), Pale[0].Seconds), Pale[0].Seconds > 3.0f && Pale[0].Seconds <= 4.4f);
		}
	}

	// ITS ENCHANTMENT: both places in one moment, and not where nobody changed places.
	for (const bool bTrades : {false, true})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Sword"));
		UCataclysmMovementSkill* Stride = User.Learn<UCataclysmMovementSkill>(Row);
		const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a stride that may trade"), Stride && Enemy))
		{
			return false;
		}
		if (bTrades)
		{
			User.Wears(UCataclysmMovementSkill::MovementSwapsWithTargetStat, 1.0f);
		}
		TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Stride, FVector(6.0f * M, 0.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 1.0f);
		const TArray<FAsked> Cloths = AskedAt(Answer, Row, EMoment::Step);
		TestEqual(TEXT("**THE CLOTHS OF A TRADE, and of nothing else**"), Cloths.Num(), bTrades ? 1 : 0);
		if (Cloths.Num() == 1)
		{
			TestTrue(TEXT("from where the enemy stood"), FMath::Abs(Cloths[0].At.X - 6.0f * M) < 50.0f);
			TestTrue(TEXT("**TO WHERE THE USER STOOD**, over the enemy"), FMath::Abs(Cloths[0].Toward.X) < 50.0f && Cloths[0].Body.Get() == Enemy);
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowNobodyTest, "Cataclysm.DeathBelow.NoClothOpensForAStepThatMovedNobody")
{
	using namespace CataclysmDeathBelowTest;
	for (const TCHAR* const Row : {TEXT("Death_Sword_Movement"), TEXT("Death_Sword_Ultimate")})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), User && Enemy))
		{
			return false;
		}
		FCataclysmVisualPlace Place;
		Place.Toward = FVector(5.0f * M, 0.0f, 0.0f);
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Step, TEXT("Death"), Place);
		TestEqual(TEXT("**NONE FOR A THROWN TRAP, which names nobody**"), LooksIn(World).Num(), 0);
		Place.Body = Enemy;
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Step, TEXT("Death"), Place);
		TestTrue(TEXT("CONTROL: and one or two for a body that was moved"), LooksIn(World).Num() >= 1);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowMouthTest, "Cataclysm.DeathBelow.TheMouthInTheStaffOpensNoGraveAndClosesNone")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Staff_Special");
	for (const bool bInTheStaff : {false, true})
	{
		const FString With = bInTheStaff ? TEXT(", in the staff") : TEXT(", in the floor");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Staff"));
		UCataclysmSummonSkill* Mouth = User.Learn<UCataclysmSummonSkill>(Row);
		if (!TestNotNull(TEXT("set-up: Grave Mouth") + With, Mouth))
		{
			return false;
		}
		if (bInTheStaff)
		{
			User.Wears(UCataclysmSummonSkill::SummonReleasedByYourHitsStat, 1.0f);
		}
		const FVector Aimed(8.0f * M, 0.0f, 0.0f);
		TestTrue(TEXT("set-up: used") + With, User.UseAimedAt(*Mouth, Aimed));
		CataclysmTestWorld::RunClock(World, 6.0f);
		const TArray<FAsked> Graves = AskedAt(Answer, Row, EMoment::Open);
		TestEqual(TEXT("**A GRAVE IN THE FLOOR, OR NONE**") + With, Graves.Num(), bInTheStaff ? 0 : 1);
		if (Graves.Num() == 1)
		{
			TestTrue(TEXT("where it was aimed, as wide as the row says"), FVector::Dist2D(Graves[0].At, Aimed) < 5.0 && FMath::IsNearlyEqual(Graves[0].DrawnCm, 3.0f * M, 1.0f));
		}
		TestEqual(TEXT("**AND ONE THAT SHUTS, OR NONE**") + With, AskedAt(Answer, Row, EMoment::Finish, TEXT("Death_Earth")).Num(), bInTheStaff ? 0 : 1);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
