// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCurseSpread.h"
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

#endif // WITH_AUTOMATION_TESTS
