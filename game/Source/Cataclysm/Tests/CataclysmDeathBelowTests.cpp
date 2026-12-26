// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCoffinNails.h"
#include "AbilitySystem/CataclysmDeathBelow.h"
#include "AbilitySystem/CataclysmDeathBones.h"
#include "AbilitySystem/CataclysmDeathFar.h"
#include "AbilitySystem/CataclysmDeathFlock.h"
#include "AbilitySystem/CataclysmDeathGrips.h"
#include "Character/CataclysmBodySlide.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT DEATH'S STAFF AND SWORD SHOW, 2026-12-24. How it looks is judged in pictures. HERE: that it reaches as far as the blow at half, whole and double area,
 * that each moment is told once and to whom it happened, also with the skills' enchantments, and that nothing stays when its skill is over.
 * AND WHAT DEATH'S FIST AND WHIP SHOW, 2026-12-25, in the group `Cataclysm.DeathGrips.`, and its Spear and Crossbow, 2026-12-26, in `Cataclysm.DeathFar.`.
 */
namespace CataclysmDeathBelowTest
{
	using EMoment = ECataclysmVisualMoment;
	using ESign = ECataclysmDeathSign;
	using FAsked = FCataclysmSkillVisuals::FAsked;
	constexpr float M = 100.0f;
	/** Where a piece is told how long it is, among the numbers of its material (`ACataclysmModelLook::NumbersEach`). */
	constexpr int32 LengthAt = 3;
	/** And how far it leans, for an arm. */
	constexpr int32 LeanAt = 4;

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

	/** How many of Death's looks are shown and not ending. */
	int32 ShownIn(UWorld* World)
	{
		int32 Shown = 0;
		for (TActorIterator<ACataclysmDeathShown> It(World); It; ++It)
		{
			Shown += It->IsEnding() ? 0 : 1;
		}
		return Shown;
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

		// WHOM THEY REACH FOR: two enemies, off the middle.
		const FVector Legs[] = {Middle + FVector(0.5 * RadiusCm, 0.0, 90.0), Middle + FVector(-0.3 * RadiusCm, 0.4 * RadiusCm, 90.0)};
		const UInstancedStaticMeshComponent* Reach = PiecesOf(FCataclysmDeathBelow::ArmsReach(*User, Middle, RadiusCm, 2.4f, Legs), ESign::DeadArm);
		if (!TestNotNull(TEXT("arms with somebody to reach for"), Reach))
		{
			return false;
		}
		for (int32 Index = 0; Index < Reach->GetInstanceCount(); ++Index)
		{
			FTransform Stands;
			Reach->GetInstanceTransform(Index, Stands, /*bWorldSpace=*/true);
			const FVector At = Stands.GetLocation();
			const FVector& Nearer = FVector::DistSquared2D(At, Legs[0]) < FVector::DistSquared2D(At, Legs[1]) ? Legs[0] : Legs[1];
			TestTrue(TEXT("**EACH LEANS TOWARD THE LEGS NEAREST TO IT**"), (Stands.GetUnitAxis(EAxis::X) | (Nearer - At).GetSafeNormal2D()) > 0.97);
			const float Leans = Reach->PerInstanceSMCustomData[Index * ACataclysmModelLook::NumbersEach + LeanAt];
			TestTrue(*FString::Printf(TEXT("**AND SO FAR THAT MORE THAN ITS HAND IS SEEN FROM ABOVE**, 35 to 50 degrees and not %.1f"), Leans), Leans >= 35.0f && Leans <= 50.0f);
		}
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
		const TWeakObjectPtr<ACataclysmProjectile> Flying = Shot;
		for (int32 Step = 0; Step < 60; ++Step)
		{
			// A SHOT FLIES IN ITS OWN TICK, which the test's clock does not run.
			if (Flying.IsValid())
			{
				Flying->Tick(1.0f / 60.0f);
			}
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
			for (const ACataclysmModelLook* Look : LooksIn(World))
			{
				bool bSeenBefore = false;
				Seen.Add(Look, &bSeenBefore);
				if (bSeenBefore)
				{
					continue;
				}
				// THE SHAFT AND ITS SPLINTERS ARE TWO COMPONENTS when only the shaft is high enough to cast a shadow, and
				// `DrawnWith` answers the first alone. IT IS STILL ASKED, because it draws a look that waits for its turn. THE PARTS BELONG TO
				// THE WORLD'S STORE and are only attached to the look, so that the look's own components are none of them.
				Look->DrawnWith(TEXT(""));
				TArray<USceneComponent*> Parts;
				Look->GetRootComponent()->GetChildrenComponents(/*bIncludeAllDescendants=*/true, Parts);
				for (const USceneComponent* Part : Parts)
				{
					const UInstancedStaticMeshComponent* Bones = Cast<UInstancedStaticMeshComponent>(Part);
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
	// HOWEVER THE BLADE IS HELD THEY ARE ROOTED IN IT. This one's box is a hundred centimetres wide, as a guard makes a sword's.
	for (const FRotator& Held : {FRotator::ZeroRotator, FRotator(90.0, 0.0, 0.0), FRotator(35.0, 60.0, 120.0), FRotator(-80.0, 200.0, 45.0)})
	{
		Blade->SetRelativeRotation(Held);
		FTransform Stands;
		Icicles->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
		const FVector Middle = Blade->GetComponentTransform().TransformPosition(Long->GetBoundingBox().GetCenter());
		const FVector Way = Blade->GetComponentTransform().GetUnitAxis(EAxis::Z);
		const float RowCm = Icicles->PerInstanceSMCustomData[3];
		for (const double Share : {0.0, 0.5, 1.0})
		{
			const double Beside = FMath::PointDistToLine(Stands.GetLocation() + Stands.GetUnitAxis(EAxis::X) * RowCm * Share, Way, Middle);
			TestTrue(*FString::Printf(TEXT("**THE ROOTS ARE IN THE STEEL** at %s: %.1f cm beside its middle line"), *Held.ToString(), Beside), RowCm > 20.0f && Beside < 2.0);
		}
	}
	Blade->SetRelativeRotation(FRotator::ZeroRotator);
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
	// TWO STEPS OF ITS CLOCK MAY FALL INTO ONE FRAME, and then it turns 22.5 degrees of the 180 at most. A jump would be all of them.
	TestTrue(*FString::Printf(TEXT("**WITHOUT A JUMP**: at most %.1f degrees and %.1f cm in one frame"), Turn, Way), Turn < 24.0 && Way < 45.0);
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

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowPassedThroughTest, "Cataclysm.DeathBelow.WhoeverAWraithPassesThroughWearsRimeOnceAndItCracksOffAsTheSlowEnds")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Staff_Movement");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Staff"));
	UCataclysmMovementSkill* Walk = User.Learn<UCataclysmMovementSkill>(Row);
	const ACataclysmEnemyCharacter* InTheWay = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Aside = EnemyAt(World, FVector(5.0f * M, 6.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: Wraithwalk and two enemies"), Walk && InTheWay && Aside)
		|| !TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Walk, FVector(12.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	// NO MOVEMENT COMPONENT RUNS IN THIS WORLD, so the walk's own steps are given the ground here.
	for (int32 Step = 0; Step < 40 && Walk->IsActive(); ++Step)
	{
		User.Character->SetActorLocation(FVector(FMath::Min(12.0 * M, 60.0 * (Step + 1)), 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		CataclysmTestWorld::RunClock(World, 0.05f);
	}
	TestFalse(TEXT("set-up: it is over"), Walk->IsActive());
	const TArray<FAsked> Rime = AskedAt(Answer, Row, EMoment::Hit, TEXT("NS_Death_Rime_On"));
	if (TestEqual(TEXT("**RIME ONCE ON THE ONE IT PASSED THROUGH**"), Rime.Num(), 1))
	{
		TestTrue(TEXT("and not on the one aside"), Rime[0].Body.Get() == InTheWay);
	}
	const auto CrackedOff = [&Answer, Row]
	{
		return Answer.Asked.FilterByPredicate([Row](const FAsked& One) { return One.SkillRow == Row && One.Path && FString(One.Path).Contains(TEXT("NS_Death_Rime_Off")); });
	};
	TestEqual(TEXT("**IT STAYS WHILE THE SLOW LASTS**"), CrackedOff().Num(), 0);
	CataclysmTestWorld::RunClock(World, 4.0f);
	const TArray<FAsked> Off = CrackedOff();
	TestTrue(TEXT("**AND CRACKS OFF ONCE AS IT ENDS**"), Off.Num() == 1 && Off[0].Body.Get() == InTheWay);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowCutShortTest, "Cataclysm.DeathBelow.AWraithsBodyIsSeenAgainAfterAWeaponChangeANewFloorOrADeath")
{
	using namespace CataclysmDeathBelowTest;
	enum class EWay { WeaponChange, NewFloor, Death };
	for (const EWay Way : {EWay::WeaponChange, EWay::NewFloor, EWay::Death})
	{
		const FString With = Way == EWay::WeaponChange ? TEXT(", the weapon changed") : Way == EWay::NewFloor ? TEXT(", on another floor") : TEXT(", dead");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Staff"));
		UCataclysmMovementSkill* Walk = User.Learn<UCataclysmMovementSkill>(TEXT("Death_Staff_Movement"));
		if (!TestTrue(TEXT("set-up: used") + With, Walk && User.UseAimedAt(*Walk, FVector(12.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 0.3f);
		TestFalse(TEXT("set-up: hidden on the way") + With, IsSeen(*User.Character));
		switch (Way)
		{
		case EWay::WeaponChange:
			// AS `UCataclysmWeaponSlotsComponent::UnequipWeapon` takes away what a weapon gave.
			User.System->ClearAbility(Walk->GetCurrentAbilitySpecHandle());
			TestTrue(TEXT("**SEEN AT ONCE**") + With, IsSeen(*User.Character));
			break;
		case EWay::NewFloor:
			// AS THE NEXT FLOOR PLACES THEM: the skill runs on for what is left of its second.
			User.Character->TeleportTo(FVector(90.0f * M, 40.0f * M, 0.0f), FRotator::ZeroRotator, /*bIsATest=*/false, /*bNoCheck=*/true);
			CataclysmTestWorld::RunClock(World, 1.0f);
			TestTrue(TEXT("**SEEN AS THE STEP IS OVER**") + With, IsSeen(*User.Character));
			break;
		case EWay::Death:
			User.Character->HandleDeath();
			CataclysmTestWorld::RunClock(World, 0.15f);
			TestTrue(TEXT("**SEEN TO FALL**, before the skill is over") + With, Walk->IsActive() && IsSeen(*User.Character));
			break;
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowSizedTest, "Cataclysm.DeathBelow.WhatHangsOnAnEnemyIsAsLargeAsThatEnemy")
{
	using namespace CataclysmDeathBelowTest;
	for (const float HalfHighCm : {90.0f, 180.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), User && Enemy && Enemy->GetCapsuleComponent()))
		{
			return false;
		}
		Enemy->GetCapsuleComponent()->SetCapsuleSize(40.0f, HalfHighCm);
		const float HighCm = Enemy->GetSimpleCollisionHalfHeight() * 2.0f;
		TestEqual(TEXT("set-up: it is as tall as this"), HighCm, HalfHighCm * 2.0f, 1.0f);
		FCataclysmVisualPlace Place;
		Place.Body = Enemy;
		Place.At = User->GetActorLocation();
		Place.Toward = Enemy->GetActorLocation();
		FCataclysmDeathLooks::Look.Play(*User, TEXT("Death_Sword_Heavy"), EMoment::Cast, TEXT("Death"), Place);
		FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Sword_Special"), EMoment::Cursed, TEXT("Death"), FCataclysmVisualPlace(), Enemy->GetRootComponent());
		for (const TCHAR* const Row : {TEXT("Death_Sword_Heavy"), TEXT("Death_Sword_Special")})
		{
			const TArray<FAsked> Hangs = AskedAt(Answer, Row, EMoment::Fester, TEXT("NS_Death_"));
			if (TestEqual(FString(TEXT("one: ")) + Row, Hangs.Num(), 1))
			{
				TestEqual(FString::Printf(TEXT("**%s IS AS LARGE AS AN ENEMY OF %.0f cm**, not as the player"), Row, HighCm), Hangs[0].DrawnCm, HighCm, 1.0f);
			}
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowMercyTrapTest, "Cataclysm.DeathBelow.MercyStrokesLineGoesWithTheBlowOfTheUserAndOfATrap")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Sword_Heavy");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Sword"));
	UCataclysmStrikeSkill* Mercy = User.Learn<UCataclysmStrikeSkill>(Row);
	const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(1.6f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Mercy Stroke and an enemy"), Mercy && Enemy))
	{
		return false;
	}
	// A TRAP'S OR A GADGET'S BLOW FALLS AT ONCE, so nothing says when its line ends but the row.
	FCataclysmVisualPlace Trap;
	Trap.Body = Enemy;
	Trap.At = FVector(0.5f * M, 0.0f, 0.0f);
	Trap.Toward = Enemy->GetActorLocation();
	Trap.bFromADevice = true;
	FCataclysmSkillVisuals::Play(User.Character, Row, EMoment::Cast, TEXT("Death"), Trap);
	TestEqual(TEXT("set-up: a trap's line"), ShownIn(World), 1);
	CataclysmTestWorld::RunClock(World, 0.4f);
	TestEqual(TEXT("**A TRAP'S LINE IS GONE A QUARTER OF A SECOND AFTER ITS BLOW**"), ShownIn(World), 0);

	TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Mercy, FVector(2.0f * M, 0.0f, 0.0f)));
	for (int32 Step = 0; Step < 100 && AskedAt(Answer, Row, EMoment::Hit, TEXT("Reaped")).IsEmpty(); ++Step)
	{
		TestEqual(TEXT("**THE USER'S OWN STAYS UNTIL THE BLOW**"), ShownIn(World), 1);
		CataclysmTestWorld::RunClock(World, 0.02f, 0.02f);
	}
	TestEqual(TEXT("set-up: and it has struck"), AskedAt(Answer, Row, EMoment::Hit, TEXT("Reaped")).Num(), 1);
	// WHAT WATCHES WHETHER THE BLOW KILLED goes after half a second.
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**AND GOES WITH IT**"), ShownIn(World), 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowFrameRateTest, "Cataclysm.DeathBelow.TheGraveFollowsAsFastAtThirtyFramesASecondAsAtAHundredAndTwenty")
{
	using namespace CataclysmDeathBelowTest;
	constexpr double WalksCmPerSecond = 300.0;
	TArray<double> LagsCm, Turns;
	for (const int32 Frames : {30, 60, 120})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(-900.0, 0.0, 0.0), FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector::ZeroVector);
		if (!User || !Enemy)
		{
			return false;
		}
		FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Sword_Special"), EMoment::Cursed, TEXT("Death"), FCataclysmVisualPlace(), Enemy->GetRootComponent());
		const TArray<ACataclysmModelLook*> Graves = LooksIn(World);
		if (!TestEqual(TEXT("set-up: one grave"), Graves.Num(), 1))
		{
			return false;
		}
		const double LayCm = Enemy->GetActorLocation().X - Graves[0]->GetActorLocation().X;
		const auto Walks = [&](const FVector& Way, double Seconds)
		{
			for (int32 Frame = 0; Frame < FMath::RoundToInt(Seconds * Frames); ++Frame)
			{
				Enemy->SetActorLocation(Enemy->GetActorLocation() + Way * (WalksCmPerSecond / Frames), false, nullptr, ETeleportType::TeleportPhysics);
				CataclysmTestWorld::RunClock(World, 1.0f / Frames, 1.0f / Frames);
			}
		};
		Walks(FVector::ForwardVector, 1.0);
		LagsCm.Add(Enemy->GetActorLocation().X - Graves[0]->GetActorLocation().X - LayCm);
		const double Yaw = Graves[0]->GetActorRotation().Yaw;
		Walks(FVector::RightVector, 0.25);
		Turns.Add(FMath::Abs(FRotator::NormalizeAxis(Graves[0]->GetActorRotation().Yaw - Yaw)));
	}
	for (int32 Index = 0; Index < LagsCm.Num(); ++Index)
	{
		// 300 cm a second eased at 9 a second lags 33 cm. By the length of a frame it was 60 at 120 frames.
		TestTrue(*FString::Printf(TEXT("**AS FAR BEHIND AT EVERY FRAME RATE**: %.1f cm"), LagsCm[Index]), LagsCm[Index] > 24.0 && LagsCm[Index] < 40.0);
		// 90 degrees eased at 4 a second for a quarter of a second are 57 of them.
		TestTrue(*FString::Printf(TEXT("**AND TURNED AS FAR**: %.1f degrees"), Turns[Index]), Turns[Index] > 48.0 && Turns[Index] < 63.0);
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
		// NONE BESIDE THE PLAYER WHEN A MINION DEALS IT: a minion whose player stands still goes for the enemy nearest the PLAYER
		// (`ChooseByThreat`), so it would strike that one. The far one is out of the player's own reach.
		const ACataclysmEnemyCharacter* Near = bByAMinion ? nullptr : EnemyAt(World, FVector(1.6f * M, 0.0f, 0.0f));
		const ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(8.0f * M, 2.0f * M, 0.0f));
		if (!TestTrue(TEXT("set-up: Mercy Stroke and its enemies") + With, Mercy && (Near || bByAMinion) && Far))
		{
			return false;
		}
		if (bByAMinion)
		{
			ACataclysmMinion* Husk = ACataclysmMinion::Spawn(User.Character, FVector(7.0f * M, 2.0f * M, 0.0f), 60.0f, /*bBurns=*/false, TEXT("Husk"));
			if (!TestNotNull(TEXT("set-up: a minion beside the far one"), Husk))
			{
				return false;
			}
			// UP ALREADY, for one that still climbs out of the ground is not ordered to strike.
			Husk->StandsReady();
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

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowBonesTest, "Cataclysm.DeathBelow.TheUserIsBareBonesInMidStrideAloneAndNeverStaysHidden")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Sword_Movement");
	// ONCE FROM THE BEGINNING OF THE STRIDE, and over as it lands.
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Sword"));
		UCataclysmMovementSkill* Stride = User.Learn<UCataclysmMovementSkill>(Row);
		if (!TestTrue(TEXT("set-up: Pale Stride and an enemy"), Stride && EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Stride, FVector(6.0f * M, 0.0f, 0.0f)));
		TestEqual(TEXT("**THE BONES ARE ASKED FOR ONCE, AT THE PRESS**"), AskedAt(Answer, Row, EMoment::Carried).Num(), 1);
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("and not again"), AskedAt(Answer, Row, EMoment::Carried).Num(), 1);
		TestTrue(TEXT("**AND THE BODY IS SEEN**"), IsSeen(*User.Character) && !User.Character->GetMesh()->bHiddenInGame);
	}

	// WITH ANY BODY IN THE SKELETON'S PLACE: how it is hung on the user, and every way in which it ends.
	USkeletalMesh* Bones = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	USkeletalMeshComponent* Mesh = User ? User->GetMesh() : nullptr;
	if (!TestTrue(TEXT("set-up: a user and a body to put in its place"), Bones && Mesh))
	{
		return false;
	}
	if (!Mesh->GetSkeletalMeshAsset())
	{
		Mesh->SetSkeletalMeshAsset(Bones);
	}
	const auto Begin = [&] { return ACataclysmDeathShown::Begin(*World, User->GetRootComponent(), User->GetActorLocation()); };

	ACataclysmDeathShown* Without = Begin();
	TestNull(TEXT("without its file there are no bones"), FCataclysmDeathBones::InPlaceOf(*User, nullptr, *Without));
	TestFalse(TEXT("**AND THEN NOBODY IS HIDDEN**"), static_cast<bool>(Mesh->bHiddenInGame));
	Without->End();

	ACataclysmDeathShown* Shown = Begin();
	const TWeakObjectPtr<USkeletalMeshComponent> Look = FCataclysmDeathBones::InPlaceOf(*User, Bones, *Shown);
	if (!TestTrue(TEXT("the bones"), Look.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("**IN THE PLACE OF THE BODY**, which is not seen meanwhile"), Mesh->bHiddenInGame && !Look->bHiddenInGame && Look->IsVisible());
	TestTrue(TEXT("**IN THE USER'S OWN POSE** and place"), Look->LeaderPoseComponent.Get() == Mesh && Look->GetAttachParent() == Mesh
			 && Look->GetComponentLocation().Equals(Mesh->GetComponentLocation(), 0.1));
	// A SECOND ONE AT THE SAME TIME hides nothing, so its end shows nothing too early.
	ACataclysmDeathShown* Second = Begin();
	TestNull(TEXT("no second bones over the first"), FCataclysmDeathBones::InPlaceOf(*User, Bones, *Second));
	Second->End();
	TestTrue(TEXT("and the body stays hidden"), static_cast<bool>(Mesh->bHiddenInGame));
	Shown->End();
	TestTrue(TEXT("**AT THE END THE BODY IS BACK AND THE BONES ARE GONE, IN ONE MOMENT**"), !Mesh->bHiddenInGame && !Look.IsValid());

	ACataclysmDeathShown* CutOff = Begin();
	FCataclysmDeathBones::InPlaceOf(*User, Bones, *CutOff);
	CutOff->Destroy();
	TestFalse(TEXT("**ALSO WHEN THE LOOK IS TAKEN AWAY FROM OUTSIDE**"), static_cast<bool>(Mesh->bHiddenInGame));
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathBelowDancerTest, "Cataclysm.DeathBelow.TheSkeletonLeadsTheUserForTheWholeDanceAndDancesAloneForADevice")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Sword_Ultimate");
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		const FUser User(World, TEXT("Sword"));
		UCataclysmMovementSkill* Dance = User.Learn<UCataclysmMovementSkill>(Row);
		if (!TestTrue(TEXT("set-up: Danse Macabre and an enemy"), Dance && EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Dance, FVector(4.0f * M, 0.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestTrue(TEXT("set-up: it arrived several times"), AskedAt(Answer, Row, EMoment::Way).Num() >= 3);
		TestEqual(TEXT("**ONE DANCER FOR ALL OF IT**, not one for each arrival"), AskedAt(Answer, Row, EMoment::Carried).Num(), 1);
	}

	const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, FCataclysmDeathBones::LeadsClip);
	const FCataclysmSkillMovement* Cuts[] = {FCataclysmSkillMovements::Find(Row, ECataclysmMovementPart::Again, 0), FCataclysmSkillMovements::Find(Row, ECataclysmMovementPart::Again, 1)};
	if (!TestTrue(TEXT("the user's two cuts"), Cuts[0] && Cuts[1] && FString(Cuts[0]->Path).Contains(TEXT("Dance_Right")) && FString(Cuts[1]->Path).Contains(TEXT("Dance_Left"))))
	{
		return false;
	}
	USkeletalMesh* Bones = LoadObject<USkeletalMesh>(nullptr, FCataclysmDeathBones::Model);
	if (!Clip || !Bones || !FCataclysmSkillMovements::HasOwn(Row))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the skeleton's model or the clips of the dance are not made yet, so nothing dances"));
		return true;
	}
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FUser User(World, TEXT("Sword"));
	ACataclysmDeathShown* Shown = ACataclysmDeathShown::Begin(*World, User.Character->GetRootComponent(), User.Character->GetActorLocation());
	const TWeakObjectPtr<USkeletalMeshComponent> Led = FCataclysmDeathBones::Leads(*User.Character, Bones, *Shown);
	if (!TestTrue(TEXT("the dancer"), Led.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("**TALLER THAN THE USER AND GOES WITH THEM**"), Led->GetAttachParent() == User.Character->GetMesh()
			 && FMath::IsNearlyEqual(Led->GetRelativeScale3D().Z, static_cast<double>(FCataclysmDeathBones::Taller), 0.001));
	for (int32 Cut = 0; Cut < 2; ++Cut)
	{
		User.Character->GetMesh()->GetAnimInstance()->PlaySlotAnimationAsDynamicMontage(FCataclysmSkillMovements::ClipAt(Cuts[Cut]->Path), TEXT("DefaultSlot"), 0.0f, 0.0f, 1.0f, 1, 0.0f, 0.1f);
		TestEqual(TEXT("**ITS HAND GOES WHERE THE USER'S IS**, in either cut"), FCataclysmDeathBones::LeadsAt(*User.Character->GetMesh()), FCataclysmDeathBones::EachCutSeconds * Cut + 0.1f, 0.02f);
	}
	Shown->End();
	TestFalse(TEXT("**IT IS GONE AS THE DANCE ENDS**"), Led.IsValid());

	ACataclysmDeathShown* Alone = ACataclysmDeathShown::Begin(*World, nullptr, FVector(900.0, 0.0, 0.0));
	const TWeakObjectPtr<USkeletalMeshComponent> Dances = FCataclysmDeathBones::DancesAlone(*User.Character, Bones, FVector(900.0, 0.0, 0.0), FVector(900.0, 300.0, 0.0), false, *Alone);
	if (TestTrue(TEXT("the dancer of a device"), Dances.IsValid()))
	{
		TestTrue(TEXT("**STANDS WHERE IT WAS PUT, AND NOT ON THE USER**"), !Dances->GetAttachParent() && Dances->GetComponentLocation().Equals(FVector(900.0, 0.0, 0.0), 0.1));
	}
	Alone->End();
	TestFalse(TEXT("and goes with its look"), Dances.IsValid());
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

// ---------------------------------------------------------------- the Fist, 2026-12-25

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsRushTest, "Cataclysm.DeathGrips.TheEdgeOfTheRushIsAsWideAsItStrikesAlongItsWholeWay")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Fist_Movement");
	for (const float Area : {0.5f, 1.0f, 2.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		FCataclysmVisualPlace Place;
		Place.Toward = FVector(12.0f * M, 0.0f, 0.0f);
		Place.RadiusCm = 2.0f * M * Area;
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Leave, TEXT("Death"), Place);
		const TArray<ACataclysmModelLook*> Wings = LooksIn(World);
		const UInstancedStaticMeshComponent* Blades = Wings.Num() == 1 ? PiecesOf(Wings[0], ESign::Wing) : nullptr;
		if (!TestTrue(TEXT("**A BLADE OF DUST TO EACH SIDE**"), Blades && Blades->GetInstanceCount() == 2))
		{
			return false;
		}
		TestEqual(TEXT("**WHICH REACHES AS FAR AS IT STRIKES**"), Blades->PerInstanceSMCustomData[LengthAt], Place.RadiusCm, 0.5f);
		CataclysmTestWorld::RunClock(World, 0.2f, 1.0f / 60.0f);
		const double Ran = Wings[0]->GetActorLocation().X;
		TestTrue(*FString::Printf(TEXT("**AND RUNS WITH THE BODY**: %.0f cm"), Ran), Ran > 4.0 * M && Ran < 11.0 * M);
		CataclysmTestWorld::RunClock(World, 0.4f, 1.0f / 60.0f);
		double Nearest = 1.0e9, Farthest = 0.0, Gap = 0.0;
		const TArray<FAsked> Edges = AskedAt(Answer, Row, EMoment::Fester, TEXT("NS_Death_Edges"));
		for (const FAsked& Edge : Edges)
		{
			TestEqual(TEXT("**AS FAR TO EACH SIDE AS IT STRIKES**"), Edge.DrawnCm, Place.RadiusCm, 0.5f);
			Gap = FMath::Max(Gap, Edge.At.X - Farthest);
			Nearest = FMath::Min(Nearest, Edge.At.X);
			Farthest = FMath::Max(Farthest, Edge.At.X);
		}
		TestTrue(*FString::Printf(TEXT("**FROM WHERE IT BEGAN TO WHERE IT ENDED**: %.0f to %.0f"), Nearest, Farthest), Nearest < 1.0 && Farthest > 11.0 * M);
		TestTrue(*FString::Printf(TEXT("without a gap: %.0f"), Gap), Gap <= 130.0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsSizesTest, "Cataclysm.DeathGrips.SplintersAndJuiceReachAsFarAsTheyStrike")
{
	using namespace CataclysmDeathBelowTest;
	const struct
	{
		const TCHAR* Row;
		EMoment Moment;
		const TCHAR* Path;
	} Shown[] = {{TEXT("Death_Fist_Heavy"), EMoment::Rupture, TEXT("NS_Death_Splinters")}, {TEXT("Death_Fist_Special"), EMoment::Arrive, TEXT("NS_Death_Juice")}};
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	for (const auto& One : Shown)
	{
		for (const float Cm : {100.0f, 200.0f, 400.0f, 800.0f})
		{
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			FCataclysmVisualPlace Place;
			Place.RadiusCm = Cm;
			FCataclysmSkillVisuals::Play(User, One.Row, One.Moment, TEXT("Death"), Place);
			const TArray<FAsked> Asked = AskedAt(Answer, One.Row, One.Moment, One.Path);
			TestTrue(*FString::Printf(TEXT("**%s AS WIDE AS %.0f cm**"), One.Path, Cm), Asked.Num() == 1 && FMath::IsNearlyEqual(Asked[0].DrawnCm, Cm, 0.5f));
			// AND WHAT IS A MODEL, or a sheet on the floor, reaches as far.
			Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
			FCataclysmDeathLooks::Look.Play(*User, One.Row, One.Moment, TEXT("Death"), Place);
			const bool bBones = One.Moment == EMoment::Rupture;
			int32 Pieces = 0;
			float Farthest = 0.0f;
			for (ACataclysmModelLook* Look : LooksIn(World))
			{
				for (int32 Which = 0; Which < (bBones ? 4 : 1); ++Which)
				{
					const UInstancedStaticMeshComponent* Drawn = Look->DrawnWith(FCataclysmDeathSigns::ModelOf(bBones ? ESign::Splinter : ESign::Spill, Which));
					for (int32 Index = 0; Drawn && Index < Drawn->GetInstanceCount(); ++Index)
					{
						++Pieces;
						Farthest = FMath::Max(Farthest, Drawn->PerInstanceSMCustomData[Index * Drawn->NumCustomDataFloats + LengthAt]);
					}
				}
				Look->Destroy();
			}
			TestEqual(TEXT("so many splinters, or one pool"), Pieces, bBones ? FCataclysmDeathGrips::Splinters : 1);
			TestEqual(*FString::Printf(TEXT("**AND AS FAR AS %.0f cm**"), Cm), Farthest, bBones ? Cm : Cm * 2.0f, 0.5f);
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsHemlockTest, "Cataclysm.DeathGrips.HemlockIsRoundTheFistsOrRoundTheOneItWasFlickedOnToAndNeverBoth")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Fist_Support");
	for (const bool bFlicked : {false, true})
	{
		const FString With = bFlicked ? TEXT(", flicked onto an enemy") : TEXT("");
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const FUser User(World, TEXT("Fist"));
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
		UCataclysmSelfBuffSkill* Hemlock = User.Learn<UCataclysmSelfBuffSkill>(Row);
		if (!TestTrue(TEXT("set-up") + With, Enemy && Hemlock))
		{
			return false;
		}
		if (bFlicked)
		{
			User.Wears(TEXT("buff_set_on_enemy_within_metres"), 8.0f);
		}
		TestTrue(TEXT("set-up: used") + With, User.UseAimedAt(*Hemlock, Enemy->GetActorLocation()));
		CataclysmTestWorld::RunClock(World, 1.0f);
		int32 OnIt = 0, OnTheFists = 0;
		for (const ACataclysmModelLook* Look : LooksIn(World))
		{
			const UInstancedStaticMeshComponent* Round = Look->DrawnWith(FCataclysmDeathSigns::ModelOf(ESign::Stalks, 1));
			OnIt += Round ? Round->GetInstanceCount() : 0;
			OnTheFists += Look->DrawnWith(FCataclysmDeathSigns::ModelOf(ESign::Stalks, 0)) ? 1 : 0;
		}
		TestEqual(TEXT("**ROUND THAT ENEMY**") + With, OnIt, bFlicked ? FCataclysmDeathGrips::StalksRoundIt : 0);
		if (User.Character->GetMesh()->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE)
		{
			TestEqual(TEXT("**ROUND BOTH FISTS**") + With, OnTheFists, bFlicked ? 0 : 2);
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's body is not in this checkout, so nothing is asked of its hands"));
		}
		TestEqual(TEXT("and it was seen to go there") + With, AskedAt(Answer, Row, EMoment::HandedOn, TEXT("NS_Death_Hemlock_Goes")).Num(), bFlicked ? 1 : 0);
		if (bFlicked)
		{
			const int32 Before = AskedAt(Answer, Row, EMoment::Fester, TEXT("NS_Death_Drips")).Num();
			Enemy->SetHealth(9000000.0f);
			CataclysmTestWorld::RunClock(World, 0.2f);
			TestEqual(TEXT("**IT DRIPS AS THAT ENEMY LOSES HEALTH**"), AskedAt(Answer, Row, EMoment::Fester, TEXT("NS_Death_Drips")).Num(), Before + 1);
		}
		CataclysmTestWorld::RunClock(World, 6.5f);
		TestEqual(TEXT("**NONE STAYS**") + With, LooksIn(World).Num(), 0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsPrintTest, "Cataclysm.DeathGrips.TheHandIsSunkInTheChestAndDropsFallOnlyWhereItWalks")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Fist_Heavy");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(-120.0, 0.0, 0.0), FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector::ZeroVector);
	FCataclysmVisualPlace Place;
	Place.Toward = User->GetActorLocation();
	Place.Body = Enemy;
	AActor* Wound = FCataclysmDeathLooks::Look.Begin(*User, Row, EMoment::Wound, TEXT("Death"), Place, Enemy->GetRootComponent());
	const TArray<ACataclysmModelLook*> First = LooksIn(World);
	const UInstancedStaticMeshComponent* Print = First.Num() == 1 ? PiecesOf(First[0], ESign::Print) : nullptr;
	if (!TestTrue(TEXT("one print"), Wound && Print && Print->GetInstanceCount() == 1))
	{
		return false;
	}
	FTransform Stands;
	Print->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("**ON THE SIDE OF WHOEVER LAID IT**"), Stands.GetLocation().X < 0.0 && Stands.GetLocation().X > -Enemy->GetSimpleCollisionRadius());
	const auto Drops = [&] { return AskedAt(Answer, Row, EMoment::Fester, TEXT("NS_Death_Blood")).Num(); };
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestEqual(TEXT("**NONE WHILE IT STANDS**"), Drops(), 0);
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Enemy->SetActorLocation(Enemy->GetActorLocation() + FVector(0.0, 6.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
		CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
	}
	TestTrue(TEXT("**AND WHERE IT WALKS**"), Drops() >= 1);
	FCataclysmDeathLooks::Look.End(*Wound);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("**THE HAND GOES WITH THE WOUND**"), LooksIn(World).Num(), 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsVialTest, "Cataclysm.DeathGrips.AWholeVialFliesAndItsBrokenNeckHopsOn")
{
	using namespace CataclysmDeathBelowTest;
	for (const int32 Bounce : {0, 1})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(User, FVector::ZeroVector, FVector(12.0f * M, 0.0f, 0.0f), 2.0f * M, 2000.0f, /*InPierce=*/0, /*bInReturns=*/false,
			100.0f, FGameplayTagContainer(), /*bInBurns=*/false);
		if (!TestNotNull(TEXT("set-up: a shot"), Shot))
		{
			return false;
		}
		const FCataclysmVisualPlace Place;
		FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Fist_Special"), EMoment::Flight, TEXT("Death"), Place, Shot->GetRootComponent());
		// AFTER ITS LOOK HAS BEGUN, as the game does it.
		Shot->BounceNumber = Bounce;
		CataclysmTestWorld::RunClock(World, 0.1f, 1.0f / 60.0f);
		const TArray<ACataclysmModelLook*> Vials = LooksIn(World);
		TestTrue(*FString::Printf(TEXT("**THE RIGHT ONE OF THE TWO**, bounce %d"), Bounce),
				 Vials.Num() == 1 && PiecesOf(Vials[0], ESign::Vial) && PiecesOf(Vials[0], ESign::Vial)->PerInstanceSMCustomData[LengthAt + 2] == static_cast<float>(Bounce));
		Shot->Destroy();
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	}
	return true;
}

// ---------------------------------------------------------------- the Whip, 2026-12-25

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsWideTest, "Cataclysm.DeathGrips.LashNooseAndCollarsReachAsFarAsTheyStrike")
{
	using namespace CataclysmDeathBelowTest;
	/** `Shape` begins where a piece is told how long it is. */
	constexpr int32 BendAt = LengthAt + 2;
	for (const float Area : {0.5f, 1.0f, 2.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		const struct
		{
			const TCHAR* Row;
			EMoment Moment;
			ESign Sign;
			int32 Which;
			float RadiusCm;
		} Shown[] = {{TEXT("Death_Whip_Heavy"), EMoment::Way, ESign::Lash, 1, 5.0f * M * Area}, {TEXT("Death_Whip_Ultimate"), EMoment::Way, ESign::Noose, 0, 12.0f * M * Area}};
		for (const auto& One : Shown)
		{
			FCataclysmVisualPlace Place;
			Place.Toward = FVector(One.RadiusCm, 0.0f, 0.0f);
			Place.RadiusCm = One.RadiusCm;
			FCataclysmDeathLooks::Look.Play(*User, One.Row, One.Moment, TEXT("Death"), Place);
			const TArray<ACataclysmModelLook*> Looks = LooksIn(World);
			const UInstancedStaticMeshComponent* Drawn = Looks.Num() == 1 ? Looks[0]->DrawnWith(FCataclysmDeathSigns::ModelOf(One.Sign, One.Which)) : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("%s"), One.Row), Drawn))
			{
				return false;
			}
			TestEqual(TEXT("**AS FAR AS IT STRIKES**"), Drawn->PerInstanceSMCustomData[LengthAt], One.RadiusCm, 0.5f);
			if (One.Sign == ESign::Lash)
			{
				TestEqual(TEXT("**AND AS WIDE**: half of 45 degrees to each side"), Drawn->PerInstanceSMCustomData[BendAt], FMath::DegreesToRadians(22.5f), 0.01f);
			}
			else
			{
				TestEqual(TEXT("a whole ring"), Drawn->GetInstanceCount(), FCataclysmDeathGrips::NoosePieces);
				const float Began = Drawn->PerInstanceSMCustomData[LengthAt];
				TestTrue(TEXT("which draws shut"), Drawn->PerInstanceSMCustomData[LengthAt + 1] < Began);
			}
			CataclysmTestWorld::RunClock(World, 0.5f, 1.0f / 60.0f);
			TestEqual(TEXT("**ONE RING OF DUST AS THE NOOSE IS SHUT**, and none for the lash"), AskedAt(Answer, One.Row, EMoment::Under, TEXT("NS_Death_Jumps")).Num(), One.Sign == ESign::Noose ? 1 : 0);
			CataclysmTestWorld::RunClock(World, 3.0f);
			TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsOneLashTest, "Cataclysm.DeathGrips.OneLashIsSeenWhenItDrawsTheUserInAndTheNextSwingHasItsOwn")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Whip_Heavy");
	// THE RULES' ORDER, the pull before the swing is drawn, and the other one.
	for (const bool bPullIsDrawnFirst : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(3.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator);
		const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(4.5f * M, 0.0f, 0.0f));
		FCataclysmVisualPlace Swing, Pull;
		Swing.Toward = FVector(5.0f * M, 0.0f, 0.0f);
		Swing.RadiusCm = 5.0f * M;
		Pull.Toward = User->GetActorLocation();
		Pull.Body = Enemy;
		const auto Lashes = [World]()
		{
			int32 Seen = 0;
			for (const ACataclysmModelLook* Look : LooksIn(World))
			{
				// THE ONE WHOSE RIBS STAND OPEN AS HOOKS, which is Soul Lash's.
				Seen += Look && Look->DrawnWith(FCataclysmDeathSigns::ModelOf(ESign::Lash, 1)) ? 1 : 0;
			}
			return Seen;
		};
		FCataclysmDeathLooks::Look.Play(*User, Row, bPullIsDrawnFirst ? EMoment::Step : EMoment::Way, TEXT("Death"), bPullIsDrawnFirst ? Pull : Swing);
		FCataclysmDeathLooks::Look.Play(*User, Row, bPullIsDrawnFirst ? EMoment::Way : EMoment::Step, TEXT("Death"), bPullIsDrawnFirst ? Swing : Pull);
		TestEqual(TEXT("**ONE LASH, NEVER TWO**"), Lashes(), 1);
		CataclysmTestWorld::RunClock(World, 3.0f);
		TestEqual(TEXT("which goes"), Lashes(), 0);
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Way, TEXT("Death"), Swing);
		TestEqual(TEXT("**AND THE NEXT SWING HAS ITS OWN**"), Lashes(), 1);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsHeldTest, "Cataclysm.DeathGrips.HandHookAndCollarGoWithTheBodyAsItIsSeen")
{
	using namespace CataclysmDeathBelowTest;
	const struct
	{
		const TCHAR* Row;
		EMoment Moment;
		ESign Sign;
	} Shown[] = {{TEXT("Death_Whip_Support"), EMoment::Dragged, ESign::Grasp}, {TEXT("Death_Whip_Movement"), EMoment::Dragged, ESign::GreatHook},
				 {TEXT("Death_Whip_Special"), EMoment::Hit, ESign::Collar}};
	for (const auto& One : Shown)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
		const FVector Stood = Enemy->GetActorLocation();
		// AS THE RULES DO IT: the actor stands at its new place at once, and its body is seen to slide there.
		Enemy->SetActorLocation(FVector(2.0f * M, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		FCataclysmBodySlide::From(Enemy, Stood);
		FCataclysmVisualPlace Place;
		Place.At = One.Moment == EMoment::Hit ? FCataclysmBodySlide::SeenAt(*Enemy) : Stood;
		Place.Toward = One.Moment == EMoment::Hit ? Place.At + FVector(100.0, 0.0, 0.0) : Enemy->GetActorLocation();
		Place.Body = Enemy;
		FCataclysmDeathLooks::Look.Play(*User, One.Row, One.Moment, TEXT("Death"), Place);
		const TArray<ACataclysmModelLook*> Looks = LooksIn(World);
		const UInstancedStaticMeshComponent* Drawn = nullptr;
		const ACataclysmModelLook* Rope = nullptr;
		for (const ACataclysmModelLook* Look : Looks)
		{
			const UInstancedStaticMeshComponent* Its = PiecesOf(Look, One.Sign);
			Drawn = Its ? Its : Drawn;
			Rope = Its ? Rope : Look;
		}
		if (!TestTrue(*FString::Printf(TEXT("%s: what holds it, and one rope"), One.Row), Drawn && Rope && Looks.Num() == 2))
		{
			return false;
		}
		const auto OffIt = [&]
		{
			FTransform Stands;
			Drawn->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
			return Stands.GetLocation().X - FCataclysmBodySlide::SeenAt(*Enemy).X;
		};
		const double AtFirst = OffIt();
		TestTrue(*FString::Printf(TEXT("**ON THE BODY WHERE IT IS SEEN**, %.0f cm from its middle"), AtFirst), FMath::Abs(AtFirst) < 130.0);
		TestTrue(TEXT("**AND PULLED FROM THE SIDE OF THE USER**, or round its neck"), AtFirst < 5.0);
		CataclysmTestWorld::RunClock(World, 0.4f, 1.0f / 60.0f);
		TestEqual(TEXT("**AND STILL WHEN THE BODY HAS ARRIVED**"), OffIt(), AtFirst, 6.0);
		TestTrue(TEXT("**THE ROPE IS IN THE HAND** and not somewhere on the way"), FVector::Dist2D(Rope->GetActorLocation(), User->GetActorLocation()) < 90.0);
		CataclysmTestWorld::RunClock(World, 2.5f);
		TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsTurnsTest, "Cataclysm.DeathGrips.ANooseForEachWaitsForItsTurnAndEachHasItsOwnRingOfDust")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Whip_Ultimate");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Whip"));
	const ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(0.0f, 8.0f * M, 0.0f));
	UCataclysmStrikeSkill* Toll = User.Learn<UCataclysmStrikeSkill>(Row);
	if (!TestTrue(TEXT("set-up"), Near && Far && Toll))
	{
		return false;
	}
	User.Wears(TEXT("strike_hauls_one_at_a_time_seconds"), 2.0f);
	TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Toll, Near->GetActorLocation()));
	CataclysmTestWorld::RunClock(World, 0.9f, 1.0f / 60.0f);
	const TArray<FAsked> Waits = AskedAt(Answer, Row, EMoment::Fester);
	TestTrue(TEXT("**ONE FOR EACH, THE NEAREST FIRST**"), Waits.Num() == 2 && Waits[0].Body == Near && Waits[1].Body == Far && Waits[0].Seconds < Waits[1].Seconds);
	TestEqual(TEXT("**AND NOT THE LARGE ONE ROUND ALL OF THEM**"), AskedAt(Answer, Row, EMoment::Way).Num(), 0);
	CataclysmTestWorld::RunClock(World, 4.5f, 1.0f / 60.0f);
	TestEqual(TEXT("**A RING OF DUST FOR EACH**"), AskedAt(Answer, Row, EMoment::Under, TEXT("NS_Death_Jumps")).Num(), 2);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsLetsGoTest, "Cataclysm.DeathGrips.TheRopeEndsAsSoonAsTheBodyItHoldsIsDead")
{
	using namespace CataclysmDeathBelowTest;
	const struct
	{
		const TCHAR* Row;
		EMoment Moment;
	} Shown[] = {{TEXT("Death_Whip_Support"), EMoment::Dragged}, {TEXT("Death_Whip_Movement"), EMoment::Dragged}, {TEXT("Death_Whip_Special"), EMoment::Hit}};
	for (const auto& One : Shown)
	{
		for (const bool bDies : {false, true})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
			const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
			FCataclysmVisualPlace Place;
			Place.At = Enemy->GetActorLocation();
			Place.Toward = FVector(1.0f * M, 0.0f, 0.0f);
			Place.Body = Enemy;
			FCataclysmDeathLooks::Look.Play(*User, One.Row, One.Moment, TEXT("Death"), Place);
			CataclysmTestWorld::RunClock(World, 0.2f, 1.0f / 60.0f);
			TestEqual(*FString::Printf(TEXT("%s: what holds it, and its rope"), One.Row), LooksIn(World).Num(), 2);
			if (bDies)
			{
				UCataclysmSkillEffects::MarkDead(Enemy);
			}
			CataclysmTestWorld::RunClock(World, 0.2f, 1.0f / 60.0f);
			TestEqual(*FString::Printf(TEXT("**%s: %s**"), One.Row, bDies ? TEXT("BOTH END AS IT DIES") : TEXT("both stay while it lives")), LooksIn(World).Num(), bDies ? 0 : 2);
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsWalksOnTest, "Cataclysm.DeathGrips.ANooseThatWaitsGoesWithTheFeetAndEndsWithItsEnemy")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Whip_Ultimate");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Whip"));
	const ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(0.0f, 8.0f * M, 0.0f));
	UCataclysmStrikeSkill* Toll = User.Learn<UCataclysmStrikeSkill>(Row);
	if (!TestTrue(TEXT("set-up"), Near && Far && Toll))
	{
		return false;
	}
	User.Wears(TEXT("strike_hauls_one_at_a_time_seconds"), 2.0f);
	TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Toll, Near->GetActorLocation()));
	for (int32 Frame = 0; Frame < 120 && AskedAt(Answer, Row, EMoment::Fester).IsEmpty(); ++Frame)
	{
		CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
	}
	/** How far, on the floor, the nearest look with such pieces stands from a place, and how many there are. */
	const auto Nearest = [&](ESign Sign, int32 Which, const FVector& To, int32& HowMany)
	{
		double Least = TNumericLimits<double>::Max();
		HowMany = 0;
		for (const ACataclysmModelLook* Look : LooksIn(World))
		{
			if (Look->DrawnWith(FCataclysmDeathSigns::ModelOf(Sign, Which)))
			{
				++HowMany;
				Least = FMath::Min(Least, FVector::Dist2D(Look->GetActorLocation(), To));
			}
		}
		return Least;
	};
	constexpr int32 IsARope = 1;
	int32 Nooses = 0, Ropes = 0;
	TestTrue(TEXT("set-up: a noose round each"), Nearest(ESign::Noose, 0, Far->GetActorLocation(), Nooses) < 5.0 && Nooses == 2);
	// NOTHING HOLDS IT: it walks on, and so does the user.
	Far->SetActorLocation(FVector(1.5f * M, 7.0f * M, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	User.Character->SetActorLocation(FVector(-1.0f * M, -1.0f * M, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	CataclysmTestWorld::RunClock(World, 0.1f, 1.0f / 60.0f);
	TestTrue(TEXT("**THE NOOSE GOES WITH ITS FEET**"), Nearest(ESign::Noose, 0, Far->GetActorLocation(), Nooses) < 5.0);
	TestTrue(TEXT("**AND THE ROPE BEGINS AT THE USER**"), Nearest(ESign::Tow, IsARope, User.Character->GetActorLocation(), Ropes) < 5.0 && Ropes == 2);
	// DEAD BEFORE ITS TURN.
	UCataclysmSkillEffects::MarkDead(Far);
	CataclysmTestWorld::RunClock(World, 0.1f, 1.0f / 60.0f);
	TestTrue(TEXT("**ONLY THE OTHER ONE'S NOOSE IS LEFT**"), Nearest(ESign::Noose, 0, Near->GetActorLocation(), Nooses) < 5.0 && Nooses == 1);
	Nearest(ESign::Tow, IsARope, FVector::ZeroVector, Ropes);
	TestEqual(TEXT("**AND ITS ROPE**"), Ropes, 1);
	CataclysmTestWorld::RunClock(World, 4.0f, 1.0f / 60.0f);
	TestEqual(TEXT("**AND DUST JUMPS ONLY FOR THE ONE THAT WAS HAULED IN**"), AskedAt(Answer, Row, EMoment::Under, TEXT("NS_Death_Jumps")).Num(), 1);
	TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsAllWaitTest, "Cataclysm.DeathGrips.EveryEnemyTheSwingCaughtIsSeenToStandUntilTheChainHasBeenRound")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Whip_Special");
	/** Two more than ever get a collar of their own. */
	constexpr int32 Caught = 14;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Whip"));
	TArray<const ACataclysmEnemyCharacter*> Enemies;
	TArray<FVector> Stood;
	for (int32 Index = 0; Index < Caught; ++Index)
	{
		Enemies.Add(EnemyAt(World, FRotator(0.0, 360.0 * Index / Caught, 0.0).Vector() * 5.0 * M));
		Stood.Add(Enemies.Last() ? Enemies.Last()->GetActorLocation() : FVector::ZeroVector);
	}
	UCataclysmProjectileSkill* Gallows = User.Learn<UCataclysmProjectileSkill>(Row);
	if (!TestTrue(TEXT("set-up"), Gallows && !Enemies.Contains(nullptr)))
	{
		return false;
	}
	User.Wears(*FString(UCataclysmProjectileSkill::ProjectileSwungAroundMetresStat), 6.0f);
	TestTrue(TEXT("set-up: used"), User.UseAimedAt(*Gallows, Stood[0]));
	for (int32 Frame = 0; Frame < 120 && AskedAt(Answer, Row, EMoment::AllRound).IsEmpty(); ++Frame)
	{
		CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
	}
	TestEqual(TEXT("set-up: it caught them all"), Gallows->EnemiesSwungAt, Caught);
	CataclysmTestWorld::RunClock(World, 0.2f, 1.0f / 60.0f);
	int32 Hauled = 0;
	double Farthest = 0.0;
	for (int32 Index = 0; Index < Caught; ++Index)
	{
		Hauled += FVector::Dist2D(Enemies[Index]->GetActorLocation(), Stood[Index]) > 50.0 ? 1 : 0;
		Farthest = FMath::Max(Farthest, FVector::Dist2D(FCataclysmBodySlide::SeenAt(*Enemies[Index]), Stood[Index]));
	}
	TestEqual(TEXT("the rules have hauled in every one"), Hauled, Caught);
	TestTrue(*FString::Printf(TEXT("**AND EVERY ONE IS SEEN WHERE IT WAS CAUGHT**: %.0f cm off at most"), Farthest), Farthest < 20.0);
	CataclysmTestWorld::RunClock(World, 1.0f, 1.0f / 60.0f);
	Farthest = 0.0;
	for (const ACataclysmEnemyCharacter* Enemy : Enemies)
	{
		Farthest = FMath::Max(Farthest, FVector::Dist2D(FCataclysmBodySlide::SeenAt(*Enemy), Enemy->GetActorLocation()));
	}
	TestTrue(*FString::Printf(TEXT("**AND THEN HAULED IN**: %.0f cm off at most"), Farthest), Farthest < 5.0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsRoundTest, "Cataclysm.DeathGrips.OneChainGoesOnceRoundAndThenWindsUpWithEverybodyItCaught")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Whip_Special");
	constexpr float Far = 6.0f * M;
	constexpr int32 LateAt = 0;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(0.0f, 4.0f * M, 0.0f));
	const FVector Stood = Enemy->GetActorLocation();
	// AS THE RULES DO IT: hauled in first, then the chain is drawn, and then what it does to each.
	Enemy->SetActorLocation(FVector(0.0f, 1.0f * M, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	FCataclysmBodySlide::From(Enemy, Stood);
	FCataclysmVisualPlace Place;
	Place.Toward = FVector(100.0, 0.0, 0.0);
	Place.RadiusCm = Far;
	FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::AllRound, TEXT("Death"), Place);
	const TArray<ACataclysmModelLook*> Chains = LooksIn(World);
	const UInstancedStaticMeshComponent* Collars = Chains.Num() == 1 ? PiecesOf(Chains[0], ESign::Collar) : nullptr;
	if (!TestTrue(TEXT("**ONE CHAIN**, with collars on it"), Collars && PiecesOf(Chains[0], ESign::Tow)))
	{
		return false;
	}
	TestEqual(TEXT("several"), Collars->GetInstanceCount(), 4);
	FTransform First, Last;
	Collars->GetInstanceTransform(0, First, /*bWorldSpace=*/true);
	Collars->GetInstanceTransform(3, Last, /*bWorldSpace=*/true);
	TestTrue(TEXT("**ALL THE SAME WAY** and not like spokes"), First.GetUnitAxis(EAxis::X).Equals(Last.GetUnitAxis(EAxis::X), 0.001));
	TestEqual(TEXT("the last at its end"), Collars->PerInstanceSMCustomData[3 * Collars->NumCustomDataFloats + LengthAt + 2], 1.0f, 0.001f);
	Place.At = Stood;
	Place.Body = Enemy;
	FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Hit, TEXT("Death"), Place);
	const ACataclysmModelLook* OnIt = nullptr;
	for (const ACataclysmModelLook* Look : LooksIn(World))
	{
		OnIt = Look != Chains[0] ? Look : OnIt;
	}
	if (!TestTrue(TEXT("**A COLLAR ON ITS NECK AND NO CHAIN OF ITS OWN**"), OnIt && LooksIn(World).Num() == 2 && PiecesOf(OnIt, ESign::Collar) && !PiecesOf(OnIt, ESign::Tow)))
	{
		return false;
	}
	TestEqual(TEXT("**WHICH SHUTS AS THE CHAIN COMES PAST**, a quarter of the way round"), PiecesOf(OnIt, ESign::Collar)->PerInstanceSMCustomData[LateAt], 0.3f * 0.25f, 0.01f);
	CataclysmTestWorld::RunClock(World, 3.2f, 1.0f / 60.0f);
	TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathGripsArcTest, "Cataclysm.DeathGrips.TheCollarGoesOverAllHeadsOnlyWhenItIsMeantForOne")
{
	using namespace CataclysmDeathBelowTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	for (const bool bFarthest : {false, true})
	{
		const FString With = bFarthest ? TEXT(", for the farthest") : TEXT("");
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(12.0f * M, 0.0f, 0.0f));
		ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(User, FVector::ZeroVector, FVector(14.0f * M, 0.0f, 0.0f), 0.5f * M, 2400.0f, /*InPierce=*/0, /*bInReturns=*/false,
			100.0f, FGameplayTagContainer(), /*bInBurns=*/false);
		if (!TestTrue(TEXT("set-up") + With, Shot && Enemy))
		{
			return false;
		}
		const FCataclysmVisualPlace Place;
		FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Whip_Special"), EMoment::Flight, TEXT("Death"), Place, Shot->GetRootComponent());
		if (bFarthest)
		{
			// AFTER ITS LOOK HAS BEGUN, as the game does it.
			Shot->StrikeOnly(Enemy);
		}
		const TArray<ACataclysmModelLook*> Looks = LooksIn(World);
		if (!TestEqual(TEXT("one collar") + With, Looks.Num(), 1))
		{
			return false;
		}
		const TWeakObjectPtr<ACataclysmProjectile> Flying = Shot;
		double Highest = 0.0, Farthest = 0.0;
		for (int32 Step = 0; Step < 27; ++Step)
		{
			if (Flying.IsValid())
			{
				Flying->Tick(1.0f / 60.0f);
			}
			CataclysmTestWorld::RunClock(World, 1.0f / 60.0f, 1.0f / 60.0f);
			Highest = FMath::Max(Highest, Looks[0]->GetActorLocation().Z);
			Farthest = FMath::Max(Farthest, Looks[0]->GetActorLocation().X);
		}
		TestTrue(*(FString::Printf(TEXT("**IT GOES WITH THE SHOT**, %.0f cm"), Farthest) + With), Farthest > 9.0 * M);
		TestTrue(*(FString::Printf(TEXT("**%.0f cm HIGH**"), Highest) + With), bFarthest ? Highest > 220.0 : Highest < 60.0);
		if (Flying.IsValid())
		{
			Flying->Destroy();
		}
		Enemy->Destroy();
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("**NONE STAYS**") + With, LooksIn(World).Num(), 0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarReaperTest, "Cataclysm.DeathFar.TheReapersBladeAndTheRimeReachAsFarAsTheyStrike")
{
	using namespace CataclysmDeathBelowTest;
	/** And how far it bends or sweeps. */
	constexpr int32 BendAt = LengthAt + 2;
	for (const float Area : {0.5f, 1.0f, 2.0f})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		const ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		const struct
		{
			const TCHAR* Row;
			EMoment Moment;
			ESign Sign;
			float RadiusCm;
			float LengthCm;
			float Bend;
		} Shown[] = {{TEXT("Death_Spear_Heavy"), EMoment::Way, ESign::Reaper, 7.0f * M * Area, 7.0f * M * Area, FMath::DegreesToRadians(60.0f)},
					 {TEXT("Death_Spear_Heavy"), EMoment::AllRound, ESign::Reaper, 7.0f * M * Area, 7.0f * M * Area, FMath::DegreesToRadians(180.0f)},
					 // THE FROST LIES as wide as it strikes to both sides.
					 {TEXT("Death_Spear_Movement"), EMoment::Arrive, ESign::Frost, 3.0f * M * Area, 6.0f * M * Area, 0.0f}};
		for (const auto& One : Shown)
		{
			FCataclysmVisualPlace Place;
			Place.Toward = FVector(One.RadiusCm, 0.0f, 0.0f);
			Place.RadiusCm = One.RadiusCm;
			FCataclysmDeathLooks::Look.Play(*User, One.Row, One.Moment, TEXT("Death"), Place);
			const TArray<ACataclysmModelLook*> Looks = LooksIn(World);
			const UInstancedStaticMeshComponent* Drawn = Looks.Num() == 1 ? Looks[0]->DrawnWith(FCataclysmDeathSigns::ModelOf(One.Sign, 0)) : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("%s"), One.Row), Drawn))
			{
				return false;
			}
			TestEqual(TEXT("**AS FAR AS IT STRIKES**"), Drawn->PerInstanceSMCustomData[LengthAt], One.LengthCm, 0.5f);
			TestEqual(TEXT("**AND AS WIDE**"), Drawn->PerInstanceSMCustomData[BendAt], One.Bend, 0.01f);
			CataclysmTestWorld::RunClock(World, 6.0f);
			TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarLanceTest, "Cataclysm.DeathFar.TheThrownSpearIsSeenOnItsShotAndGoesWithIt")
{
	using namespace CataclysmDeathBelowTest;
	// A STAND-IN FOR THE SPEAR, whose model is in no folder of ours: a rod of the engine's, 100 cm long and pointing up out of the hand.
	UStaticMesh* const Rod = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!TestNotNull(TEXT("set-up: the engine's cylinder"), Rod))
	{
		return false;
	}
	struct FCase
	{
		const TCHAR* Name;
		EMoment Moment;
		bool bCalledBack, bFromADevice;
	};
	for (const FCase& One : {FCase{TEXT("thrown"), EMoment::Flight, false, false}, FCase{TEXT("called back out of the floor"), EMoment::Flight, true, false},
							 FCase{TEXT("out of a trap"), EMoment::Flight, false, true}})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		TInlineComponentArray<UStaticMeshComponent*> Hands(User);
		UStaticMeshComponent** const Hand = Hands.FindByPredicate([](const UStaticMeshComponent* Each) { return Each->GetFName() == TEXT("RightHandWeapon"); });
		if (!TestNotNull(TEXT("set-up: a hand"), Hand))
		{
			return false;
		}
		(*Hand)->SetStaticMesh(Rod);
		(*Hand)->SetRelativeLocation(FVector(0.0, 0.0, 40.0));
		// THE HAND HAS LET IT GO.
		(*Hand)->SetVisibility(false, /*bPropagateToChildren=*/true);
		TArray<TWeakObjectPtr<ACataclysmProjectile>> Shots;
		for (const double Aside : {0.0, 600.0})
		{
			ACataclysmProjectile* Shot = ACataclysmProjectile::Fire(User, FVector(0.0, Aside, 0.0), FVector(0.0, Aside + 1400.0, 0.0), 100.0f, 2400.0f, /*InPierce=*/99,
				/*bInReturns=*/false, 100.0f, FGameplayTagContainer(), /*bInBurns=*/false);
			if (!TestNotNull(TEXT("set-up: a shot"), Shot))
			{
				return false;
			}
			if (One.bCalledBack)
			{
				Shot->FliesHandleFirst();
			}
			FCataclysmVisualPlace Place;
			Place.bFromADevice = One.bFromADevice;
			FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Spear_Special"), One.Moment, TEXT("Death"), Place, Shot->GetRootComponent());
			Shots.Add(Shot);
		}
		const bool bButtAhead = One.bCalledBack;
		for (const TWeakObjectPtr<ACataclysmProjectile>& Shot : Shots)
		{
			// THE SHOT'S OWN BODY IS A MODEL TOO. The spear hangs beside it, and out of a trap it is the table's where that model is.
			TInlineComponentArray<UStaticMeshComponent*> On(Shot.Get());
			On.RemoveAll([](const UStaticMeshComponent* Each) { return Each->IsDefaultSubobject(); });
			if (!TestEqual(*FString::Printf(TEXT("**ONE SPEAR ON EACH SHOT**, %s"), One.Name), On.Num(), 1))
			{
				continue;
			}
			const UStaticMeshComponent* Spear = On[0];
			if (!One.bFromADevice)
			{
				TestTrue(*FString::Printf(TEXT("**THE ONE THE USER HOLDS**, %s"), One.Name), Spear->GetStaticMesh() == Rod);
			}
			TestTrue(*FString::Printf(TEXT("**SEEN THOUGH THE HAND IS EMPTY**, %s"), One.Name), Spear->GetVisibleFlag() && !Spear->bHiddenInGame);
			const FVector Way = Shot->GetActorForwardVector();
			const double Points = Spear->GetUpVector() | Way;
			TestTrue(*FString::Printf(TEXT("**LEVEL, THE RIGHT END AHEAD**, %s: %.2f"), One.Name, Points), One.bFromADevice ? FMath::Abs(Points) > 0.99 : Points * (bButtAhead ? -1.0 : 1.0) > 0.99);
			const FBox Box = Spear->Bounds.GetBox();
			const double Foremost = FMath::Max(Box.Min | Way, Box.Max | Way) - (Shot->GetActorLocation() | Way);
			TestEqual(*FString::Printf(TEXT("**ITS FRONT END IS WHERE THE SHOT STRIKES**, %s"), One.Name), static_cast<float>(Foremost), 0.0f, 3.0f);
			const FVector Was = Spear->GetComponentLocation(), ShotWas = Shot->GetActorLocation();
			Shot->Tick(0.1f);
			TestTrue(*FString::Printf(TEXT("set-up: it flew, %s"), One.Name), FVector::Dist(Shot->GetActorLocation(), ShotWas) > 100.0);
			TestTrue(*FString::Printf(TEXT("**AND IT GOES WITH THE SHOT**, %s"), One.Name), (Spear->GetComponentLocation() - Was).Equals(Shot->GetActorLocation() - ShotWas, 1.0));
		}
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarStumpTest, "Cataclysm.DeathFar.TheStumpGoesWhenAnotherWeaponIsInTheHand")
{
	using namespace CataclysmDeathBelowTest;
	UStaticMesh* const Rod = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* const Other = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("set-up: the engine's cylinder"), Rod) || !TestNotNull(TEXT("set-up: and its cube"), Other))
	{
		return false;
	}
	for (UStaticMesh* const Next : {Other, static_cast<UStaticMesh*>(nullptr)})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
		ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		TInlineComponentArray<UStaticMeshComponent*> Hands(User);
		UStaticMeshComponent** const Hand = Hands.FindByPredicate([](const UStaticMeshComponent* Each) { return Each->GetFName() == TEXT("RightHandWeapon"); });
		if (!TestNotNull(TEXT("set-up: a hand"), Hand))
		{
			return false;
		}
		(*Hand)->SetStaticMesh(Rod);
		FCataclysmVisualPlace Place;
		FCataclysmDeathLooks::Look.Begin(*User, TEXT("Death_Spear_Support"), EMoment::ShortGrip, TEXT("Death"), Place, User->GetRootComponent());
		const auto Stumps = [World]()
		{
			int32 Seen = 0;
			for (const ACataclysmModelLook* Look : LooksIn(World))
			{
				Seen += Look && !Look->IsEnding() && Look->DrawnWith(FCataclysmDeathSigns::ModelOf(ESign::Reach, 0)) ? 1 : 0;
			}
			return Seen;
		};
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("while the spear is held the stump stays"), Stumps(), 1);
		(*Hand)->SetStaticMesh(Next);
		CataclysmTestWorld::RunClock(World, 0.3f);
		TestEqual(*FString::Printf(TEXT("**AND IT IS NOT ON WHAT COMES AFTER**, %s"), Next ? TEXT("another weapon") : TEXT("an empty hand")), Stumps(), 0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarNailsTest, "Cataclysm.DeathFar.EveryCoffinNailStaysInAndAllFallTogether")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Crossbow_Heavy");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	const auto Nails = [World]()
	{
		int32 Seen = 0;
		for (const ACataclysmModelLook* Look : LooksIn(World))
		{
			Seen += Look && !Look->IsEnding() && Look->DrawnWith(FCataclysmDeathSigns::ModelOf(ESign::Nail, 0)) ? 1 : 0;
		}
		return Seen;
	};
	constexpr int32 Most = 4;
	for (int32 Index = 0; Index < Most + 1; ++Index)
	{
		UCataclysmCoffinNails::DriveInto(Enemy, User, 5.0f, 5.0f * Most, 4.0f);
		FCataclysmVisualPlace Place;
		Place.At = Enemy->GetActorLocation();
		Place.Toward = User->GetActorLocation();
		Place.Body = Enemy;
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Nailed, TEXT("Death"), Place);
		CataclysmTestWorld::RunClock(World, 0.5f);
		TestEqual(*FString::Printf(TEXT("**AS MANY ARE SEEN AS IT CARRIES**, after nail %d"), Index + 1), Nails(), FMath::Min(Most, UCataclysmCoffinNails::NailsIn(Enemy, User)));
	}
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("all are in still"), Nails(), Most);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("**AND ALL HAVE FALLEN OUT TOGETHER**"), Nails(), 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarCandlesTest, "Cataclysm.DeathFar.OneCandleGoesOutForEachBoltAndNoneFollowsTheUser")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Crossbow_Ultimate");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	constexpr int32 Bolts = 12;
	// TWO USES, the second soon after the first: it lights its own.
	for (int32 Use = 0; Use < 2; ++Use)
	{
		FVector Stood = FVector::ZeroVector;
		const ACataclysmModelLook* Its = nullptr;
		for (int32 Index = 1; Index <= Bolts; ++Index)
		{
			FCataclysmVisualPlace Place;
			Place.At = User->GetActorLocation();
			Place.HowMany = Bolts;
			Place.Strength = 1.0f - static_cast<float>(Index) / Bolts;
			FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Loosed, TEXT("Death"), Place);
			TArray<ACataclysmModelLook*> Looks = LooksIn(World);
			Looks.RemoveAll([](const ACataclysmModelLook* Look) { return !Look || Look->IsEnding(); });
			if (!TestEqual(TEXT("**ONE SET OF CANDLES FOR A USE**"), Looks.Num(), 1))
			{
				return false;
			}
			if (Index == 1)
			{
				Its = Looks[0];
				Stood = Its->GetActorLocation();
			}
			TestTrue(TEXT("**THE SAME ONES**, where they were lit"), Looks[0] == Its && Its->GetActorLocation().Equals(Stood, 0.1));
			// THE USER WALKS AND TURNS.
			User->SetActorLocationAndRotation(User->GetActorLocation() + FVector(20.0, 0.0, 0.0), FRotator(0.0, 30.0 * Index, 0.0));
			CataclysmTestWorld::RunClock(World, 0.125f);
		}
		TestEqual(TEXT("**ONE THREAD OF SMOKE FOR EACH BOLT**"), AskedAt(Answer, Row, EMoment::Under, TEXT("NS_Death_Candle_Goes")).Num(), Bolts * (Use + 1));
		CataclysmTestWorld::RunClock(World, 0.3f);
	}
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	// A KILL ADDS A BOLT to a volley that is under way.
	for (const int32 Many : {Bolts, Bolts, Bolts + 1})
	{
		FCataclysmVisualPlace Place;
		Place.At = User->GetActorLocation();
		Place.HowMany = Many;
		Place.Strength = 0.5f;
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Loosed, TEXT("Death"), Place);
		CataclysmTestWorld::RunClock(World, 0.1f);
	}
	int32 Lit = 0;
	for (ACataclysmModelLook* Look : LooksIn(World))
	{
		for (int32 Which = 0; Look && Which < 3; ++Which)
		{
			Lit += Look->CountOf(FCataclysmDeathSigns::ModelOf(ESign::Candle, Which));
		}
	}
	TestEqual(TEXT("**ONE CANDLE MORE FOR THE BOLT THAT WAS ADDED**"), Lit, Bolts + 1);
	CataclysmTestWorld::RunClock(World, 3.0f);
	TestEqual(TEXT("**AND NONE OF THEM STAYS**"), LooksIn(World).Num(), 0);
	// NO RING OF EQUAL THINGS: they stand at different distances, with wide gaps between the groups.
	TArray<double> Turns;
	double Nearest = 1000.0, Farthest = 0.0;
	for (int32 Index = 0; Index < Bolts; ++Index)
	{
		const FVector At = FCataclysmDeathFar::CandleStands(FVector::ZeroVector, Index);
		Turns.Add(FMath::RadiansToDegrees(FMath::Atan2(At.Y, At.X)));
		Nearest = FMath::Min(Nearest, At.Size2D());
		Farthest = FMath::Max(Farthest, At.Size2D());
	}
	Turns.Sort();
	int32 Gaps = 0;
	for (int32 Index = 0; Index < Turns.Num(); ++Index)
	{
		const double Next = Index + 1 < Turns.Num() ? Turns[Index + 1] : Turns[0] + 360.0;
		Gaps += Next - Turns[Index] > 40.0 ? 1 : 0;
	}
	TestTrue(*FString::Printf(TEXT("**NOT A RING**: %.0f to %.0f cm from the user and %d gaps"), Nearest, Farthest, Gaps), Farthest - Nearest > 60.0 && Gaps >= 3);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarFlockTest, "Cataclysm.DeathFar.TheCrowsCircleAreNoRingDiveAndDoNotTurnWithTheUser")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Crossbow_Support");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector Stands(520.0, 0.0, 0.0);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Stands);
	if (!TestTrue(TEXT("set-up"), User && Enemy))
	{
		return false;
	}
	ACataclysmDeathShown* Flock = Cast<ACataclysmDeathShown>(FCataclysmDeathLooks::Look.Begin(*User, Row, EMoment::While, TEXT("Death"), FCataclysmVisualPlace(), User->GetRootComponent()));
	if (!TestNotNull(TEXT("a flock"), Flock))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.6f);
	const TArray<FVector> Before = FCataclysmDeathFlock::CrowsOf(*User);
	if (!TestEqual(TEXT("**SIX CROWS**"), Before.Num(), FCataclysmDeathFlock::HowMany))
	{
		return false;
	}
	double Nearest = 10000.0, Farthest = 0.0, Lowest = 10000.0, Highest = 0.0;
	for (const FVector& One : Before)
	{
		// ROUND THE USER ("circle wide around you"), wherever the enemy stands.
		const FVector From = One - User->GetActorLocation();
		// THE GAME'S CAMERA: 8 m away, 60 degrees down, 90 degrees wide, 16 to 9.
		const double Deep = 800.0 + 0.5 * From.X - 0.866 * From.Z;
		TestTrue(*FString::Printf(TEXT("**IT IS IN THE PICTURE**: %s"), *From.ToCompactString()), FMath::Abs(0.866 * From.X + 0.5 * From.Z) < 0.5625 * Deep && FMath::Abs(From.Y) < Deep);
		Nearest = FMath::Min(Nearest, From.Size2D());
		Farthest = FMath::Max(Farthest, From.Size2D());
		Lowest = FMath::Min(Lowest, From.Z);
		Highest = FMath::Max(Highest, From.Z);
	}
	TestTrue(*FString::Printf(TEXT("**NO RING**: %.0f to %.0f cm away and %.0f to %.0f cm high"), Nearest, Farthest, Lowest, Highest),
			 Nearest > 295.0 && Farthest < 455.0 && Farthest - Nearest > 15.0 && Highest - Lowest > 40.0 && Lowest > 60.0);
	// THE USER TURNS ON THE SPOT, and no crow is anywhere else for it.
	User->SetActorRotation(FRotator(0.0, 170.0, 0.0));
	CataclysmTestWorld::RunClock(World, 0.02f);
	const TArray<FVector> Turned = FCataclysmDeathFlock::CrowsOf(*User);
	double Moved = 0.0;
	for (int32 Index = 0; Index < Turned.Num(); ++Index)
	{
		Moved = FMath::Max(Moved, FVector::Dist(Turned[Index], Before[Index]));
	}
	TestTrue(*FString::Printf(TEXT("**THEY DO NOT TURN WITH THE USER**, the farthest went %.0f cm"), Moved), Turned.Num() == Before.Num() && Moved < 60.0);

	// A CRITICAL STRIKE: one drops on the enemy, and what flies off is seen where and when it arrives.
	FCataclysmVisualPlace Place;
	Place.At = User->GetActorLocation();
	Place.Toward = Stands;
	Place.Body = Enemy;
	FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Ordered, TEXT("Death"), Place);
	TestEqual(TEXT("nothing flies off before it is there"), AskedAt(Answer, Row, EMoment::Ploughed).Num(), 0);
	CataclysmTestWorld::RunClock(World, FCataclysmDeathFlock::DivesSeconds + 0.06f);
	TestEqual(TEXT("**ITS FEATHERS FLY WHERE IT STRIKES**"), AskedAt(Answer, Row, EMoment::Ploughed, TEXT("NS_Death_Feathers")).Num(), 1);
	const TArray<FVector> There = FCataclysmDeathFlock::CrowsOf(*User);
	const int32 Close = There.FilterByPredicate([&Stands](const FVector& One) { return FVector::Dist2D(One, Stands) < 90.0 && One.Z < 130.0; }).Num();
	TestEqual(TEXT("**AND ONE CROW IS THERE**"), Close, 1);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("and climbs back"), FCataclysmDeathFlock::CrowsOf(*User).FilterByPredicate([](const FVector& One) { return One.Z < 60.0; }).Num(), 0);

	// ITS END, and the enchantment's strike in the same moment, in the order the game says them.
	FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Finish, TEXT("Death"), Place);
	Flock->End();
	FCataclysmVisualPlace Round;
	Round.At = Round.Toward = User->GetActorLocation();
	Round.RadiusCm = 5.0f * M;
	FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::AllRound, TEXT("Death"), Round);
	CataclysmTestWorld::RunClock(World, 0.35f);
	const TArray<FVector> Wheel = FCataclysmDeathFlock::CrowsOf(*User);
	double Out = 0.0;
	for (const FVector& One : Wheel)
	{
		Out = FMath::Max(Out, FVector::Dist2D(One, User->GetActorLocation()));
	}
	TestTrue(*FString::Printf(TEXT("**THE WHEEL IS NO WIDER THAN IT STRIKES AND NEARLY AS WIDE**: %d crows, %.0f cm"), Wheel.Num(), Out),
			 Wheel.Num() == FCataclysmDeathFlock::HowMany && Out < 5.0 * M && Out > 3.6 * M);
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("**NONE STAYS**"), FCataclysmDeathFlock::CrowsOf(*User).Num(), 0);

	// WITH NO FLOCK OVER THE USER, as when a trap called them: one comes, strikes and goes.
	FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Ordered, TEXT("Death"), Place);
	CataclysmTestWorld::RunClock(World, FCataclysmDeathFlock::DivesSeconds + 0.06f);
	TestEqual(TEXT("**ONE CAME FOR A SINGLE STRIKE**"), AskedAt(Answer, Row, EMoment::Ploughed, TEXT("NS_Death_Feathers")).Num(), 2);
	CataclysmTestWorld::RunClock(World, 4.0f);
	int32 Left = 0;
	for (TActorIterator<ACataclysmDeathShown> One(World); One; ++One)
	{
		++Left;
	}
	TestEqual(TEXT("and nothing of it is left"), Left, 0);
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarVaultedTest, "Cataclysm.DeathFar.TheVaultedEnemysWoundIsInItsBack")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Spear_Movement");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	const FUser User(World, TEXT("Spear"));
	if (!TestNotNull(TEXT("a user"), User.System))
	{
		return false;
	}
	UCataclysmMovementSkill* Skill = User.Learn<UCataclysmMovementSkill>(Row);
	const FVector Stands(600.0, 0.0, 0.0);
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Stands);
	if (!TestTrue(TEXT("set-up"), Skill && Enemy))
	{
		return false;
	}
	// WITHOUT THE ROW NOBODY IS VAULTED OVER.
	TestEqual(TEXT("nothing before the leap"), AskedAt(Answer, Row, EMoment::Crossed).Num(), 0);
	User.Wears(UCataclysmMovementSkill::MovementVaultsOverMetresStat, 3.0f);
	Skill->ClickedTarget = Enemy;
	if (!TestTrue(TEXT("it leaps"), User.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle())))
	{
		return false;
	}
	// NO MOVEMENT COMPONENT RUNS IN THIS WORLD, so it is put where the leap goes before its time is over.
	CataclysmTestWorld::RunClock(World, 0.1f);
	User.Character->SetActorLocation(FVector(9.0 * M, 0.0, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	CataclysmTestWorld::RunClock(World, 1.5f);
	const TArray<FAsked> Wounds = AskedAt(Answer, Row, EMoment::Crossed, TEXT("NS_Death_Reaped"));
	if (TestEqual(TEXT("**ONE WOUND**"), Wounds.Num(), 1))
	{
		TestTrue(*FString::Printf(TEXT("**ON THE FAR SIDE OF THE ENEMY** from where they came: %.0f"), Wounds[0].At.X), Wounds[0].At.X > Stands.X + 15.0);
	}
	return true;
}

CATACLYSM_DEATH_BELOW_TEST(FCataclysmDeathFarSteedTest, "Cataclysm.DeathFar.TheHorseRunsUnderTheUserAndAloneOutOfATrap")
{
	using namespace CataclysmDeathBelowTest;
	const TCHAR* const Row = TEXT("Death_Spear_Ultimate");
	/** How fast it goes, in cm a second. */
	constexpr int32 BendAt = LengthAt + 2;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks = {&FCataclysmDeathLooks::Look};
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator(0.0, 90.0, 0.0));
	const TCHAR* const Horse = FCataclysmDeathSigns::ModelOf(ESign::Steed, 0);
	const auto HorsesIn = [World, Horse](TArray<ACataclysmModelLook*>& Found)
	{
		Found = LooksIn(World).FilterByPredicate([Horse](const ACataclysmModelLook* Look) { return Look && !Look->IsEnding() && Look->CountOf(Horse) > 0; });
		return Found.Num();
	};
	TArray<ACataclysmModelLook*> Horses;
	ACataclysmDeathShown* Rides = Cast<ACataclysmDeathShown>(FCataclysmDeathLooks::Look.Begin(*User, Row, EMoment::Carried, TEXT("Death"), FCataclysmVisualPlace(), User->GetRootComponent()));
	if (!TestNotNull(TEXT("a ride"), Rides) || !TestEqual(TEXT("**ONE HORSE**"), HorsesIn(Horses), 1))
	{
		return false;
	}
	const UInstancedStaticMeshComponent* Drawn = Horses[0]->DrawnWith(Horse);
	if (!TestNotNull(TEXT("it is drawn"), Drawn))
	{
		return false;
	}
	FTransform Stands;
	Drawn->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true);
	TestTrue(TEXT("**IT LOOKS WHERE THE USER RUNS**"), FVector::DotProduct(Stands.GetUnitAxis(EAxis::X), User->GetActorForwardVector()) > 0.99);
	TestEqual(TEXT("**IT HAS NO WAY OF ITS OWN**"), Drawn->PerInstanceSMCustomData[LengthAt], 0.0f, 0.01f);
	TestEqual(TEXT("**AND GALLOPS AS FAST AS THE ROW SAYS**, 14 metres in 1.5 seconds"), Drawn->PerInstanceSMCustomData[BendAt], 1400.0f / 1.5f, 0.5f);
	const FVector Began = Horses[0]->GetActorLocation();
	User->SetActorLocation(FVector(0.0, 700.0, 0.0));
	TestTrue(TEXT("**IT GOES WITH THE USER**"), Horses[0]->GetActorLocation().Equals(Began + FVector(0.0, 700.0, 0.0), 1.0));
	Rides->End();
	TestEqual(TEXT("**AND FALLS WHERE THEY LEAVE IT**"), HorsesIn(Horses), 0);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestEqual(TEXT("nothing of it stays"), LooksIn(World).Num(), 0);

	// THREE STRUCK AT ONCE BY A TRAP are run over by one horse.
	for (int32 Index = 0; Index < 3; ++Index)
	{
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(300.0 + 250.0 * Index, 0.0, 0.0));
		FCataclysmVisualPlace Place;
		Place.At = Enemy->GetActorLocation();
		Place.Toward = FVector::ZeroVector;
		Place.Body = Enemy;
		Place.bFromADevice = true;
		FCataclysmDeathLooks::Look.Play(*User, Row, EMoment::Hit, TEXT("Death"), Place);
	}
	if (TestEqual(TEXT("**ONE HORSE WITHOUT A RIDER**"), HorsesIn(Horses), 1))
	{
		const UInstancedStaticMeshComponent* Alone = Horses[0]->DrawnWith(Horse);
		TestTrue(TEXT("**IT RUNS 14 METRES BY ITSELF**"), Alone && FMath::IsNearlyEqual(Alone->PerInstanceSMCustomData[LengthAt], 1400.0f, 1.0f));
		TestTrue(TEXT("and stands in the middle of its way"), FMath::IsNearlyEqual(Horses[0]->GetActorLocation().X, 700.0, 1.0));
	}
	CataclysmTestWorld::RunClock(World, 4.0f);
	TestEqual(TEXT("**NONE STAYS**"), LooksIn(World).Num(), 0);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
