// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCurseSpread.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT A SUMMON, AN AURA AND A CURSE DRAW, 2026-12-23. None of them strikes with a blade, so each has moments of its own. No skill with such
 * a shape had a look when this was written, so each test gives rows in place of the table and reads what is asked for.
 */
namespace CataclysmSkillLooksShapesTest
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;
	constexpr float M = 100.0f;

	struct FUser
	{
		FUser(UWorld* World, const FString& Weapon)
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
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			// ROOM FOR WHAT A SUMMON RESERVES.
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		/** The skill with this row, as a weapon grants it. */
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

	/** A row for each of these moments of one skill. */
	void Give(FCataclysmSkillVisuals::FScopedTestAnswer& Answer, const TCHAR* Skill, std::initializer_list<EMoment> Moments, ESize Size)
	{
		for (const EMoment Moment : Moments)
		{
			Answer.InPlaceOfTheTable.Add({Skill, Moment, TEXT("/Game/None.None"), Size, 100.0f, 12});
		}
	}

	TArray<FCataclysmSkillVisuals::FAsked> AskedAt(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, EMoment Moment)
	{
		return Answer.Asked.FilterByPredicate([Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	}
}

#define CATACLYSM_LOOKS_SHAPES_TEST(Class, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksDraggedAndEatenTest,
							"Cataclysm.SkillLooksShapes.AnEnemyASkillPullsIsDrawnFromWhereItStoodAndOneItsBlowFinishesIsEaten")

/** Crack Together drags the nearer of two to the farther. Swallow kills an enemy with a fifth of its health and not one with all of it. */
bool FCataclysmLooksDraggedAndEatenTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Drags = TEXT("Void_Whip_Heavy");
	const TCHAR* const Eats = TEXT("Void_Fist_Ultimate");
	Give(Answer, Drags, {EMoment::Dragged}, ESize::Length);
	Give(Answer, Eats, {EMoment::Eaten}, ESize::Body);
	FUser User(World, TEXT("Whip"));
	UCataclysmSkillTemplate* Lash = User.System ? User.Learn(Drags) : nullptr;
	UCataclysmSkillTemplate* Swallow = User.System ? User.Learn(Eats) : nullptr;
	ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, FVector(4.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up"), Lash && Swallow && Near && Far)
		|| !TestTrue(TEXT("set-up: Crack Together is used"), User.UseAimedAt(*Lash, Far->GetActorLocation())))
	{
		return false;
	}
	const FVector Stood = Near->GetActorLocation();
	CataclysmTestWorld::RunClock(World, 1.5f);
	const auto Dragged = AskedAt(Answer, EMoment::Dragged);
	if (TestEqual(TEXT("**ONE IS DRAGGED**, the farthest is not"), Dragged.Num(), 1))
	{
		TestEqual(TEXT("from where it stood"), Dragged[0].At, Stood, 1.0f);
		TestEqual(TEXT("to where it stands"), Dragged[0].Toward, Near->GetActorLocation(), 1.0f);
		TestTrue(TEXT("CONTROL: it has moved"), FVector::Dist2D(Stood, Near->GetActorLocation()) > M);
	}

	Far->Destroy();
	Near->SetActorLocation(FVector(1.5f * M, 0.0f, 0.0f));
	UAbilitySystemComponent* const Theirs = UCataclysmTargeting::AbilitySystemOf(Near);
	for (const bool bWeak : {false, true})
	{
		Swallow->CooldownOverride = 0.01f;
		if (bWeak)
		{
			Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 2000000.0f);
		}
		TestTrue(TEXT("set-up: Swallow is used"), User.UseAimedAt(*Swallow, Near->GetActorLocation()));
		CataclysmTestWorld::RunClock(World, 2.0f);
		TestEqual(TEXT("set-up: whether it died"), UCataclysmSkillEffects::IsDead(Near), bWeak);
		TestEqual(bWeak ? TEXT("**ONE IT FINISHES IS EATEN**") : TEXT("one that lives is not"), AskedAt(Answer, EMoment::Eaten).Num(), bWeak ? 1 : 0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksLayersTest,
							"Cataclysm.SkillLooksShapes.OverABodyAFlashIsSeenFirstThenWhatWasPutOnLastAndWhatItWearsItselfComesBack")

bool FCataclysmLooksLayersTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	using FLayers = UCataclysmBodyLayers;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector::ZeroVector);
	UMaterialInterface* Plain = UMaterial::GetDefaultMaterial(MD_Surface);
	if (!TestTrue(TEXT("set-up"), Enemy && Enemy->GetMesh() && Plain))
	{
		return false;
	}
	UMeshComponent& Mesh = *Enemy->GetMesh();
	UMaterialInterface* Outline = UMaterialInstanceDynamic::Create(Plain, Enemy);
	UMaterialInterface* OfAPart = UMaterialInstanceDynamic::Create(Plain, Enemy);
	Mesh.SetOverlayMaterial(Outline);
	Mesh.MaterialSlotsOverlayMaterial = {OfAPart};
	const auto Seen = [&Mesh]() { return Mesh.GetOverlayMaterial(); };

	UMaterialInterface* Stripe = FLayers::PutOn(Mesh, *Plain, TEXT("Stripe"));
	TestTrue(TEXT("the first is seen"), Stripe && Seen() == Stripe);
	TestTrue(TEXT("and no part's own hides it"), Mesh.MaterialSlotsOverlayMaterial.IsEmpty());
	UMaterialInterface* Rime = FLayers::PutOn(Mesh, *Plain, TEXT("Rime"));
	TestTrue(TEXT("**THEN THE ONE PUT ON LAST**"), Rime != Stripe && Seen() == Rime);
	UMaterialInterface* Flash = FLayers::PutOn(Mesh, *Plain, TEXT("Flash"), 0.2f);
	TestTrue(TEXT("**A FLASH WINS**"), Seen() == Flash);
	TestTrue(TEXT("put on again, the first keeps its layer"), FLayers::PutOn(Mesh, *Plain, TEXT("Stripe")) == Stripe);
	TestTrue(TEXT("and does not hide the flash"), Seen() == Flash);
	CataclysmTestWorld::RunClock(World, 0.1f);
	FLayers::PutOn(Mesh, *Plain, TEXT("Flash"), 0.2f);
	CataclysmTestWorld::RunClock(World, 0.15f);
	TestTrue(TEXT("a second hit's flash lasts its own time"), Seen() == Flash);
	CataclysmTestWorld::RunClock(World, 0.1f);
	TestTrue(TEXT("**when it ends, what was put on last comes back**"), Seen() == Stripe);
	FLayers::TakeOff(Mesh, TEXT("Stripe"));
	TestTrue(TEXT("**and under that the other**"), Seen() == Rime && FLayers::Has(Mesh, TEXT("Rime")) && !FLayers::Has(Mesh, TEXT("Stripe")));
	FLayers::TakeOff(Mesh, TEXT("Rime"));
	TestTrue(TEXT("**and last what it wears itself**"), Seen() == Outline);
	TestTrue(TEXT("on its parts too"), Mesh.MaterialSlotsOverlayMaterial.Num() == 1 && Mesh.MaterialSlotsOverlayMaterial[0] == OfAPart);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksSummonTest,
							"Cataclysm.SkillLooksShapes.ASummonStrikesAndRaisesWhenTheBodyDoesAndIsDrawnWhereItRises")

/** Barrow Guard, "strike the ground ... every enemy within 5 meters": nothing at the press, and at the blow the ring, the struck and both guards. */
bool FCataclysmLooksSummonTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Greatsword_Ultimate");
	Give(Answer, Row, {EMoment::Cast, EMoment::Rises, EMoment::Stands, EMoment::Hit}, ESize::Body);
	Give(Answer, Row, {EMoment::Arrive}, ESize::Radius);
	FUser User(World, TEXT("Greatsword"));
	UCataclysmSummonSkill* Skill = User.System ? Cast<UCataclysmSummonSkill>(User.Learn(Row)) : nullptr;
	const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	TestTrue(TEXT("set-up: its body makes a gesture to wait for"), Skill->IsWaitingForTheSwingToConnect());
	TestEqual(TEXT("**at the press nothing has risen**"), Skill->LivingMinionCount(), 0);
	TestEqual(TEXT("and nothing is drawn"), Answer.Asked.Num(), 0);
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**at the blow both guards rise**"), Skill->LivingMinionCount(), 2);
	TestEqual(TEXT("the gesture, once"), AskedAt(Answer, EMoment::Cast).Num(), 1);
	TestEqual(TEXT("each guard's arrival"), AskedAt(Answer, EMoment::Rises).Num(), 2);
	TestEqual(TEXT("and what each wears while it stands"), AskedAt(Answer, EMoment::Stands).Num(), 2);
	TestEqual(TEXT("the enemy struck"), AskedAt(Answer, EMoment::Hit).Num(), 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Ring = AskedAt(Answer, EMoment::Arrive);
	if (TestEqual(TEXT("the ring, once"), Ring.Num(), 1))
	{
		TestEqual(TEXT("as wide as it strikes"), Ring[0].DrawnCm, Skill->ScaledRadiusCm(), 0.1f);
	}
	TestFalse(TEXT("and the use is over"), Skill->IsActive());
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAuraTest,
							"Cataclysm.SkillLooksShapes.AnAuraDrawsItsRingOnceForAsLongAsItRunsAsWideAsItReaches")

bool FCataclysmLooksAuraTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Dagger_Support");
	Give(Answer, Row, {EMoment::Cast}, ESize::Body);
	Give(Answer, Row, {EMoment::While}, ESize::Radius);
	FUser User(World, TEXT("Dagger"));
	UCataclysmAuraSkill* Skill = User.System ? Cast<UCataclysmAuraSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Grave Shroud"), Skill) || !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: it has pulsed three times and still runs"), Skill->Pulses >= 3 && Skill->IsActive());
	TestEqual(TEXT("the gesture, once"), AskedAt(Answer, EMoment::Cast).Num(), 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Ring = AskedAt(Answer, EMoment::While);
	if (TestEqual(TEXT("**one ring and not one for every pulse**"), Ring.Num(), 1))
	{
		TestEqual(TEXT("as wide as it reaches"), Ring[0].DrawnCm, Skill->ScaledRadiusCm(), 0.1f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksCurseTest,
							"Cataclysm.SkillLooksShapes.ACurseIsSeenOnTheEnemyThatCarriesItAndOnTheOneItPassesTo")

/** Death Warrant: one enemy, and at its death "the warrant passes to the nearest enemy within 10 meters". */
bool FCataclysmLooksCurseTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Death_Sword_Special");
	Give(Answer, Row, {EMoment::Cast, EMoment::Cursed}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	ACataclysmEnemyCharacter* First = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Second = EnemyAt(World, FVector(4.0f * M, 5.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and two enemies"), Skill && First && Second)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, First->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("the gesture, once"), AskedAt(Answer, EMoment::Cast).Num(), 1);
	TArray<FCataclysmSkillVisuals::FAsked> On = AskedAt(Answer, EMoment::Cursed);
	if (!TestEqual(TEXT("**the curse on the one enemy it takes**"), On.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("the first"), FVector::Dist2D(On[0].At, First->GetActorLocation()) < 1.0);
	TestTrue(TEXT("set-up: it passes on"), UCataclysmCurseSpread::SpreadFromDying(First) > 0);
	On = AskedAt(Answer, EMoment::Cursed);
	if (TestEqual(TEXT("**and on the one it passes to**"), On.Num(), 2))
	{
		TestTrue(TEXT("the second"), FVector::Dist2D(On[1].At, Second->GetActorLocation()) < 1.0);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWoundTest, "Cataclysm.SkillLooksShapes.AWoundIsKeptByWhateverItsSkillLeavesAndNotOnlyByABurn")

/** THE HARNESS MAKES NO EFFECT, so this reads what keeps one: Reaping Hour lays Necrosis and Weaken, and the enemy must carry just those tags. */
bool FCataclysmLooksWoundTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Dagger"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(TEXT("Death_Dagger_Ultimate")) : nullptr;
	const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(2.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const TArray<FGameplayTag> Left = Skill->WhatItsBlowsLeave();
	TestEqual(TEXT("two things are left"), Left.Num(), 2);
	TestFalse(TEXT("and no burn"), Left.Contains(UCataclysmSkillEffects::BurnTag()));
	for (const FGameplayTag& One : Left)
	{
		TestFalse(*(One.ToString() + TEXT(": not before the blow")), UCataclysmSkillEffects::HasTag(Enemy, One));
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	for (const FGameplayTag& One : Left)
	{
		TestTrue(*(One.ToString() + TEXT(": on the enemy after it")), UCataclysmSkillEffects::HasTag(Enemy, One));
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksDeviceTypeTest, "Cataclysm.SkillLooksShapes.ATrapShowsItsOwnDamageTypesLookAndNeverAnothers")

bool FCataclysmLooksDeviceTypeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Dagger"));
	for (const TCHAR* const Type : {TEXT("Demonic"), TEXT("Death")})
	{
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, TEXT("Demonic_Device"), {EMoment::DeviceStrikes}, ESize::Body);
		FCataclysmSkillVisuals::PlayForADevice(User.Character, EMoment::DeviceStrikes, FVector::ZeroVector, FVector(M, 0.0f, 0.0f), 0.0f, 1.0f, nullptr,
											   FName(Type));
		TestEqual(*FString::Printf(TEXT("%s with only Demonic's look made"), Type), Answer.Asked.Num(), FString(Type) == TEXT("Demonic") ? 1 : 0);
	}
	return true;
}

namespace CataclysmSkillLooksShapesTest
{
	/** A look that is no effect: an empty actor for each time it is asked. */
	struct FSigns
	{
		TArray<TWeakObjectPtr<AActor>> Lasting;
		TArray<AActor*> Ended;
		int32 Once = 0;
	};
	FSigns Signs;
	const FName TheSkill(TEXT("Death_Sword_Special"));

	AActor* MakeOne(const AActor& User, FName, EMoment, FName, const FCataclysmVisualPlace& Place, USceneComponent*)
	{
		AActor* One = User.GetWorld()->SpawnActor<ATargetPoint>(Place.At, FRotator::ZeroRotator);
		Signs.Lasting.Add(One);
		return One;
	}

	bool EndOne(AActor& Shown)
	{
		if (!Signs.Lasting.Contains(&Shown))
		{
			return false;
		}
		Signs.Ended.Add(&Shown);
		Shown.Destroy();
		return true;
	}

	const FCataclysmOtherLook SignsLook = {
		[](FName Row, TOptional<EMoment> Moment) { return Row == TheSkill && (!Moment.IsSet() || *Moment == EMoment::Cast || *Moment == EMoment::Cursed); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Sign")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) { ++Signs.Once; }, &MakeOne, &EndOne};
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksOtherTest, "Cataclysm.SkillLooksShapes.ALookMadeOfModelsIsShownAndEndedAsAnEffectIs")

/** Death Warrant with a sign and no row at all: it counts as the skill's own look, is loaded ahead, is worn once and ends with the curse. */
bool FCataclysmLooksOtherTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	ON_SCOPE_EXIT { Signs = FSigns(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&SignsLook);
	TestTrue(TEXT("a skill with only that has a look of its own"), FCataclysmSkillVisuals::HasOwn(TheSkill));
	TestTrue(TEXT("at that moment"), FCataclysmSkillVisuals::HasFor(TheSkill, EMoment::Cursed));
	TestFalse(TEXT("and at no other"), FCataclysmSkillVisuals::HasFor(TheSkill, EMoment::Hit));
	TestTrue(TEXT("its file is loaded ahead"), FCataclysmSkillVisuals::FilesOf({TheSkill}).Contains(TEXT("/Game/None.Sign")));

	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(TheSkill) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(4.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**shown once for the gesture**"), Signs.Once, 1);
	TestEqual(TEXT("**and one is on the enemy**"), Signs.Lasting.Num(), 1);
	TestEqual(TEXT("where it stays while the curse does"), Signs.Ended.Num(), 0);
	Skill->DrawItsCurseOn(Enemy);
	TestEqual(TEXT("cursed again, it wears a new one"), Signs.Lasting.Num(), 2);
	TestEqual(TEXT("and the first ends"), Signs.Ended.Num(), 1);
	Enemy->Destroy();
	CataclysmTestWorld::RunClock(World, 0.5f);
	TestEqual(TEXT("**and when the enemy is gone the second**"), Signs.Ended.Num(), 2);

	TArray<TWeakObjectPtr<UObject>> Held = FCataclysmSkillVisuals::BeginStanding(*User.Character, TheSkill, TEXT("Death"), EMoment::Cursed,
																				  FVector::ZeroVector, 100.0f);
	TestEqual(TEXT("one that a skill holds"), Held.Num(), 1);
	FCataclysmSkillVisuals::EndLasting(Held);
	TestTrue(TEXT("ends when the skill ends it"), Signs.Ended.Num() == 3 && Held.IsEmpty());
	return true;
}

// WHAT DEATH'S AND WAR'S SKILLS NEEDED, 2026-12-23.

namespace CataclysmSkillLooksShapesTest
{
	/** Lets every shot in the air fly for so long. The test world's clock moves timers and no actor. */
	void Fly(UWorld* World, float Seconds)
	{
		for (float Flown = 0.0f; Flown < Seconds; Flown += 0.02f)
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				It->Step(0.02f);
			}
		}
	}

	TArray<FCataclysmSkillVisuals::FAsked> AskedOf(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, FName Skill, EMoment Moment)
	{
		return AskedAt(Answer, Moment).FilterByPredicate([Skill](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == Skill; });
	}

	/** A look that stands until its strike falls. */
	const FCataclysmOtherLook StandsLook = {
		[](FName Row, TOptional<EMoment> Moment) { return Row == FName(TEXT("War_Sword_Heavy")) && (!Moment.IsSet() || *Moment == EMoment::Cast); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Stands")}; },
		[](const AActor&, FName, EMoment, FName, const FCataclysmVisualPlace&) { ++Signs.Once; }, &MakeOne, &EndOne};
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksShotTest, "Cataclysm.SkillLooksShapes.AShotShowsItsBlowOnWhatItLandsOnTheWayItFlew")

/** Emberhurl goes through an enemy, and once more as it comes back. */
bool FCataclysmLooksShotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Greataxe_Special");
	Give(Answer, Row, {EMoment::Hit, EMoment::Wound}, ESize::Body);
	FUser User(World, TEXT("Greataxe"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(5.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: the skill and an enemy"), Skill && Enemy)
		|| !TestTrue(TEXT("set-up: it is thrown"), User.UseAimedAt(*Skill, Enemy->GetActorLocation())))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("CONTROL: nothing before it has flown there"), AskedAt(Answer, EMoment::Hit).Num(), 0);
	Fly(World, 3.0f);
	const auto Hits = AskedAt(Answer, EMoment::Hit);
	if (TestEqual(TEXT("**ITS BLOW SHOWS, OUT AND BACK**"), Hits.Num(), 2))
	{
		TestEqual(TEXT("on the enemy"), Hits[0].At, Enemy->GetActorLocation(), 1.0f);
		TestTrue(TEXT("away from the user as it goes out"), Hits[0].Toward.X > Hits[0].At.X + 50.0);
		TestTrue(TEXT("**and toward the user as it comes back**"), Hits[1].Toward.X < Hits[1].At.X - 50.0);
	}
	TestTrue(TEXT("and it leaves its wound"), AskedAt(Answer, EMoment::Wound).Num() > 0);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksGoToTheShotTest, "Cataclysm.SkillLooksShapes.GoingToAThrownWeaponIsSeenAtBothEndsAsLargeAsTheBody")

bool FCataclysmLooksGoToTheShotTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Greataxe_Special");
	Give(Answer, Row, {EMoment::Leave, EMoment::Arrive}, ESize::Body);
	FUser User(World, TEXT("Greataxe"));
	UCataclysmProjectileSkill* Skill = User.System ? Cast<UCataclysmProjectileSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: the skill"), Skill)
		|| !TestTrue(TEXT("set-up: it is thrown"), User.UseAimedAt(*Skill, FVector(8.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	Fly(World, 0.2f);
	const FVector Was = User.Character->GetActorLocation();
	if (!TestTrue(TEXT("set-up: the user goes to it"), Skill->GoToTheShot()))
	{
		return false;
	}
	const auto Left = AskedAt(Answer, EMoment::Leave);
	const auto Came = AskedAt(Answer, EMoment::Arrive);
	if (TestTrue(TEXT("**SEEN WHERE IT STOOD AND WHERE IT IS**"), Left.Num() == 1 && Came.Num() == 1))
	{
		TestEqual(TEXT("where it stood"), Left[0].At, Was, 1.0f);
		TestEqual(TEXT("where it is"), Came[0].At, User.Character->GetActorLocation(), 1.0f);
		TestTrue(TEXT("CONTROL: those are apart"), FVector::Dist2D(Left[0].At, Came[0].At) > M);
		TestEqual(TEXT("as large as the body"), Came[0].DrawnCm, User.Character->GetSimpleCollisionHalfHeight() * 2.0f, 0.1f);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksStrikeToComeTest, "Cataclysm.SkillLooksShapes.WhereAStrikeWillFallIsShownFromItsSwingUntilItFalls")

/** Rending Strike reaches 3 m before the user. */
bool FCataclysmLooksStrikeToComeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	Signs = FSigns();
	ON_SCOPE_EXIT { Signs = FSigns(); };
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&StandsLook);
	const TCHAR* const Row = TEXT("War_Sword_Heavy");
	Give(Answer, Row, {EMoment::Cast}, ESize::Radius);
	FUser User(World, TEXT("Sword"));
	UCataclysmStrikeSkill* Skill = User.System ? Cast<UCataclysmStrikeSkill>(User.Learn(Row)) : nullptr;
	if (!TestNotNull(TEXT("set-up: Rending Strike"), Skill)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f)))
		|| !TestTrue(TEXT("set-up: its blow is still to come"), Skill->IsWaitingForTheSwingToConnect()))
	{
		return false;
	}
	const auto Shown = AskedAt(Answer, EMoment::Cast);
	if (TestTrue(TEXT("**SHOWN AS THE SWING BEGINS**"), Shown.Num() >= 1))
	{
		const float Reach = Skill->SwingReachCm();
		TestEqual(TEXT("in the middle of what it reaches"), Shown[0].At, User.Character->GetActorLocation() + FVector(Reach / 2.0f, 0.0f, 0.0f), 2.0f);
		TestEqual(TEXT("as wide as it reaches"), Shown[0].DrawnCm, Reach, 0.1f);
		TestTrue(TEXT("and told how long until the blow"), Shown[0].Seconds > 0.0f);
	}
	TestEqual(TEXT("one stands there"), Signs.Lasting.Num(), 1);
	TestEqual(TEXT("until the blow"), Signs.Ended.Num(), 0);
	CataclysmTestWorld::RunClock(World, 2.0f);
	TestFalse(TEXT("set-up: the blow has fallen"), Skill->IsWaitingForTheSwingToConnect());
	TestEqual(TEXT("**AND IS GONE WITH IT**"), Signs.Ended.Num(), 1);

	if (TestTrue(TEXT("set-up: used again"), User.UseAimedAt(*Skill, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		TestEqual(TEXT("a second one stands"), Signs.Lasting.Num(), 2);
		User.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
		TestEqual(TEXT("**AND GOES WITH A BLOW THAT IS GIVEN UP**"), Signs.Ended.Num(), 2);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAuraWhoTest, "Cataclysm.SkillLooksShapes.AnAuraIsSeenOnWhomItHoldsAndOnWhomItHelpsForAsLongAsItDoes")

/** Blood and Iron reaches 10 m and lays nothing that is a tag. Conflagration reaches 4 m and sets alight. */
bool FCataclysmLooksAuraWhoTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Iron = TEXT("War_All_Aura");
	const TCHAR* const Fire = TEXT("Demonic_All_Aura");
	Give(Answer, Iron, {EMoment::Cursed, EMoment::Sheltered}, ESize::Body);
	Give(Answer, Fire, {EMoment::Cursed}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmAuraSkill* Held = User.System ? Cast<UCataclysmAuraSkill>(User.Learn(Iron)) : nullptr;
	ACataclysmEnemyCharacter* Inside = EnemyAt(World, FVector(6.0f * M, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Outside = EnemyAt(World, FVector(30.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Blood and Iron and two enemies"), Held && Inside && Outside)
		|| !TestTrue(TEXT("set-up: it is switched on"), User.UseAimedAt(*Held, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: it has pulsed three times"), Held->Pulses >= 3);
	TestTrue(TEXT("set-up: it lays no tag"), Held->WhatItsBlowsLeave().IsEmpty());
	const auto On = AskedOf(Answer, Iron, EMoment::Cursed);
	if (TestEqual(TEXT("**ONE ENEMY WEARS IT, AND ONE LOOK OF IT**"), On.Num(), 1))
	{
		TestTrue(TEXT("the one inside"), On[0].Body.Get() == Inside);
	}
	const auto Helped = AskedOf(Answer, Iron, EMoment::Sheltered);
	if (TestEqual(TEXT("**AND THE USER WEARS THE OTHER**"), Helped.Num(), 1))
	{
		TestTrue(TEXT("the user"), Helped[0].Body.Get() == User.Character);
	}
	Inside->SetActorLocation(FVector(30.0f * M, 3.0f * M, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.5f);
	Inside->SetActorLocation(FVector(6.0f * M, 0.0f, 0.0f));
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestEqual(TEXT("**OUT AND IN AGAIN, IT WEARS A NEW ONE**: the first ended as it left"), AskedOf(Answer, Iron, EMoment::Cursed).Num(), 2);
	User.System->CancelAbilityHandle(Held->GetCurrentAbilitySpecHandle());

	Inside->SetActorLocation(FVector(3.0f * M, 0.0f, 0.0f));
	UCataclysmAuraSkill* Burns = Cast<UCataclysmAuraSkill>(User.Learn(Fire));
	if (!TestNotNull(TEXT("set-up: Conflagration"), Burns)
		|| !TestTrue(TEXT("set-up: it is switched on"), User.UseAimedAt(*Burns, FVector(M, 0.0f, 0.0f))))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 3.5f);
	TestTrue(TEXT("set-up: the enemy carries what it lays"), Burns->WhatItsBlowsLeave().ContainsByPredicate(
		[Inside](const FGameplayTag& One) { return UCataclysmSkillEffects::HasTag(Inside, One); }));
	TestEqual(TEXT("**ONE WHAT IT LAYS KEEPS IS LAID ONCE TOO**"), AskedOf(Answer, Fire, EMoment::Cursed).Num(), 1);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksWarBuffsTest, "Cataclysm.SkillLooksShapes.ABuffShowsEachAttackMadeUnderItEachBlockAndItsStoreSpent")

/** Combat Stance asks for no kind of blow. Braced Guard stores what is blocked, twice the weapon's damage at the most. */
bool FCataclysmLooksWarBuffsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Stance = TEXT("War_Sword_Support");
	const TCHAR* const Guard = TEXT("War_Shield_Support");
	Give(Answer, Stance, {EMoment::Hit}, ESize::Body);
	Give(Answer, Guard, {EMoment::Blocked, EMoment::Spent}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Strike = User.System ? User.Learn(TEXT("War_Sword_Heavy")) : nullptr;
	UCataclysmSelfBuffSkill* Stands = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Stance)) : nullptr;
	UCataclysmSelfBuffSkill* Guards = User.System ? Cast<UCataclysmSelfBuffSkill>(User.Learn(Guard)) : nullptr;
	ACataclysmEnemyCharacter* One = EnemyAt(World, FVector(1.8f * M, -0.3f * M, 0.0f));
	ACataclysmEnemyCharacter* Two = EnemyAt(World, FVector(1.8f * M, 0.3f * M, 0.0f));
	const FVector Ahead(1.8f * M, 0.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: three skills and two enemies"), Strike && Stands && Guards && One && Two)
		|| !TestTrue(TEXT("set-up: Combat Stance"), User.UseAimedAt(*Stands, Ahead)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("CONTROL: nothing without an attack"), AskedOf(Answer, Stance, EMoment::Hit).Num(), 0);
	if (!TestTrue(TEXT("set-up: Rending Strike"), User.UseAimedAt(*Strike, Ahead)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.0f);
	const auto Shown = AskedOf(Answer, Stance, EMoment::Hit);
	if (TestEqual(TEXT("**ONCE FOR AN ATTACK THAT STRUCK TWO**"), Shown.Num(), 1))
	{
		TestTrue(TEXT("on the user"), Shown[0].Body.Get() == User.Character);
	}

	if (!TestTrue(TEXT("set-up: Braced Guard"), User.UseAimedAt(*Guards, Ahead)))
	{
		return false;
	}
	User.System->NoteBlocked(One, Guards->StoreCeiling() / 2.0f);
	const auto Blocks = AskedOf(Answer, Guard, EMoment::Blocked);
	if (TestEqual(TEXT("**A BLOCK IS SEEN**"), Blocks.Num(), 1))
	{
		TestTrue(TEXT("on the user"), Blocks[0].Body.Get() == User.Character);
		TestEqual(TEXT("toward the one whose blow it was"), Blocks[0].Toward, One->GetActorLocation(), 1.0f);
	}
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("CONTROL: the store is not spent yet"), AskedOf(Answer, Guard, EMoment::Spent).Num(), 0);
	if (!TestTrue(TEXT("set-up: Rending Strike again"), User.UseAimedAt(*Strike, Ahead)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.0f);
	const auto Paid = AskedOf(Answer, Guard, EMoment::Spent);
	if (TestEqual(TEXT("**THE STORE IS SEEN BEING SPENT, ON THE FIRST IT STRIKES**"), Paid.Num(), 1))
	{
		TestTrue(TEXT("on an enemy"), Paid[0].Body.Get() == One || Paid[0].Body.Get() == Two);
		TestEqual(TEXT("half full, it is of its middle size"), Paid[0].DrawnCm, One->GetSimpleCollisionHalfHeight() * 2.0f, 2.0f);
	}
	TestEqual(TEXT("nearly empty, it is still seen"), FCataclysmSkillVisuals::SpentTimesAsLarge(0.0f), 0.6f, 0.001f);
	TestEqual(TEXT("and no share makes it larger than full"), FCataclysmSkillVisuals::SpentTimesAsLarge(3.0f), 1.4f, 0.001f);
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksChargeTest, "Cataclysm.SkillLooksShapes.AChargeIsSeenOnItsUserFromWhereItBegins")

bool FCataclysmLooksChargeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("War_Shield_Movement");
	Give(Answer, Row, {EMoment::Carried}, ESize::Body);
	FUser User(World, TEXT("Sword"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	if (!TestNotNull(TEXT("set-up: Shield Charge"), Skill)
		|| !TestTrue(TEXT("set-up: it is used"), User.UseAimedAt(*Skill, FVector(9.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	const auto Worn = AskedAt(Answer, EMoment::Carried);
	if (TestEqual(TEXT("**ONE GOES ALONG AS IT RUNS**"), Worn.Num(), 1))
	{
		TestTrue(TEXT("on the user"), Worn[0].Body.Get() == User.Character);
	}
	return true;
}

CATACLYSM_LOOKS_SHAPES_TEST(FCataclysmLooksAddedStrikeTest, "Cataclysm.SkillLooksShapes.AStrikeAnEnchantmentAddsToASkillLooksLikeThatSkillsAsFarAsItReaches")

/** A row that names a skill's slot adds its blow to that skill. One that names none is a passive's or an item's. */
bool FCataclysmLooksAddedStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksShapesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Give(Answer, TEXT("War_Sword_Heavy"), {EMoment::Hit}, ESize::Body);
	Give(Answer, TEXT("War_AnyStrike"), {EMoment::AllRound}, ESize::Radius);
	Give(Answer, TEXT("War_AnyStrike"), {EMoment::LineAhead}, ESize::Length);
	FUser User(World, TEXT("Sword"));
	if (!TestTrue(TEXT("set-up: Rending Strike"), User.System && User.Learn(TEXT("War_Sword_Heavy"))))
	{
		return false;
	}
	const FGameplayTagContainer Heavy(FGameplayTag::RequestGameplayTag(TEXT("Slot.Heavy")));
	const FName Dealt(TEXT("hit_dealt"));
	const auto After = [&](ECataclysmNearbyAction Kind, float Metres, const FGameplayTagContainer& Named)
	{
		FCataclysmPoolAction Action;
		Action.Event = Dealt;
		Action.Pool = FName(UCataclysmAbilitySystemComponent::SmiteNearbyAction);
		Action.Percent = 10.0f;
		Action.Nearby = Kind;
		Action.EventValue = Metres;
		Action.RequiredTags = Named;
		User.System->SetPoolActions({Action});
		Answer.Asked.Reset();
		User.System->ActOnEvent(Dealt, &Heavy, 100.0f);
	};
	After(ECataclysmNearbyAction::SmiteByHit, 4.0f, FGameplayTagContainer());
	TestEqual(TEXT("CONTROL: a row that names no slot shows nothing"), Answer.Asked.Num(), 0);
	After(ECataclysmNearbyAction::SmiteByHit, 4.0f, Heavy);
	if (TestEqual(TEXT("**ALL ROUND, AS ANY OF WAR'S STRIKES LOOKS**"), AskedAt(Answer, EMoment::AllRound).Num(), 1))
	{
		TestEqual(TEXT("as far as it reaches"), Answer.Asked[0].DrawnCm, 4.0f * M, 0.1f);
	}
	After(ECataclysmNearbyAction::SmiteLineByHit, 6.0f, Heavy);
	if (TestEqual(TEXT("**AND ALONG A LINE**"), AskedAt(Answer, EMoment::LineAhead).Num(), 1))
	{
		TestEqual(TEXT("as long as it is"), Answer.Asked[0].DrawnCm, 6.0f * M, 0.1f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
