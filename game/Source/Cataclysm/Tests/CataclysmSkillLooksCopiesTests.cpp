// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * WHAT IS SEEN OF A BLOW THAT NO KEY WAS PRESSED FOR, 2026-12-23: a clone's and an afterimage's own attack, the strikes and blades that
 * repeat a hit, the explosions, and the player's movement made by a creature that wears the player's body.
 */
namespace CataclysmSkillLooksCopiesTest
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

		/** For a row that names a slot: the Demonic skill the weapon put on that key would be the one it means. Before `Learn`. */
		void ForgetsItsWeaponsSkills() const
		{
			if (System)
			{
				System->ClearAllAbilities();
			}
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

	float HealthOf(const ACataclysmEnemyCharacter* Enemy)
	{
		return Enemy->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** The whole of what this user wears: a flat row for each of these stats, for every skill. */
	void Wears(const FUser& User, const TArray<TPair<const TCHAR*, float>>& Rows)
	{
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<const TCHAR*, float>& Row : Rows)
		{
			FCataclysmStatModifier Worn;
			Worn.Bucket = ECataclysmStatBucket::Flat;
			Worn.Source = ECataclysmModifierSource::Enchantment;
			Worn.Value = Row.Value;
			Lines.FindOrAdd(FName(Row.Key)).Modifiers.Add(Worn);
		}
		User.System->SetStatInputs(MoveTemp(Lines));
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

#define CATACLYSM_LOOKS_COPIES_TEST(Class, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

CATACLYSM_LOOKS_COPIES_TEST(FCataclysmLooksStrikesAgainTest,
							"Cataclysm.SkillLooksCopies.TheStrikesThatRepeatAHitAreSeenOneAfterAnotherAndAtMostFive")

/** Flurry of the Dead with eight: all eight are dealt at once, and five are shown over the next third of a second. */
bool FCataclysmLooksStrikesAgainTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksCopiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	const TCHAR* const Row = TEXT("Demonic_Dagger_Heavy");
	Give(Answer, Row, {EMoment::Hit}, ESize::Body);
	Give(Answer, TEXT("Demonic_AnyStrike"), {EMoment::StruckAgain}, ESize::Body);
	FUser User(World, TEXT("Dagger"));
	UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
	ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up"), Skill && Enemy))
	{
		return false;
	}
	Wears(User, {{UCataclysmShadowImages::ExtraStrikesStat, 8.0f}});
	FCataclysmHitDelivery Delivery;
	Delivery.bCannotBeEvaded = true;
	TestEqual(TEXT("set-up: eight more are dealt"),
			  UCataclysmShadowImages::StrikeAgain(User.Character, Enemy, 10.0f, FGameplayTagContainer(), Delivery), 8);
	CataclysmTestWorld::RunClock(World, 1.0f);
	TestEqual(TEXT("CONTROL: for a hit of no skill with effects of its own, none is shown so"), AskedAt(Answer, EMoment::StruckAgain).Num(), 0);
	Delivery.Skill = Skill;
	TestEqual(TEXT("set-up: and eight again"),
			  UCataclysmShadowImages::StrikeAgain(User.Character, Enemy, 10.0f, FGameplayTagContainer(), Delivery), 8);
	TestEqual(TEXT("**NONE AT ONCE**, or eight look like one"), AskedAt(Answer, EMoment::StruckAgain).Num(), 0);
	CataclysmTestWorld::RunClock(World, UCataclysmShadowImages::SecondsBetweenStrikesAgain * 2.5f);
	const int32 Early = AskedAt(Answer, EMoment::StruckAgain).Num();
	TestTrue(TEXT("some of them a moment later"), Early >= 1 && Early < UCataclysmShadowImages::MostStrikesAgainShown);
	CataclysmTestWorld::RunClock(World, 1.0f);
	const auto Shown = AskedAt(Answer, EMoment::StruckAgain);
	if (TestEqual(TEXT("**FIVE IN ALL**"), Shown.Num(), UCataclysmShadowImages::MostStrikesAgainShown))
	{
		TestTrue(TEXT("each at another place of the body than the one before"), !Shown[0].At.Equals(Shown[1].At, 5.0));
		TestTrue(TEXT("on the enemy"), FVector::Dist(Shown[0].At, Enemy->GetActorLocation()) < 60.0);
	}
	return true;
}

CATACLYSM_LOOKS_COPIES_TEST(FCataclysmLooksPhantomBladeTest,
							"Cataclysm.SkillLooksCopies.APhantomBladeIsSeenToStrikeInPlaceOfTheGeneralBurst")

/** Phantom Blades' echo, 0.4 seconds after the hit. The control is the same echo of a damage type without a look for it. */
bool FCataclysmLooksPhantomBladeTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksCopiesTest;
	for (const bool bHasALook : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, bHasALook ? TEXT("Demonic_AnyStrike") : TEXT("Void_AnyStrike"), {EMoment::Phantom}, ESize::Body);
		FUser User(World, TEXT("Dagger"));
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up"), User.System && Enemy))
		{
			return false;
		}
		FCataclysmPoolAction Blades;
		Blades.Event = FName(TEXT("hit_dealt"));
		Blades.Percent = 50.0f;
		Blades.EventValue = 0.4f;
		Blades.bEchoStrikeLater = true;
		Blades.TriggerKey = FName(TEXT("SkillLooksCopies:phantom-blades"));
		User.System->SetPoolActions({Blades});
		const float Was = User.System->SetHitBeingAnnouncedSent(1000.0f);
		User.System->ActOnEvent(FName(TEXT("hit_dealt")), nullptr, /*EventAmount=*/1000.0f, /*bLanded=*/true, Enemy);
		User.System->SetHitBeingAnnouncedSent(Was);
		CataclysmTestWorld::RunClock(World, 0.2f);
		User.System->StepTimedGrants();
		TestEqual(TEXT("nothing before its time"), AskedAt(Answer, EMoment::Phantom).Num(), 0);
		const int32 BurstsBefore = UCataclysmImpactEffect::TimesAsked;
		const float HealthBefore = HealthOf(Enemy);
		CataclysmTestWorld::RunClock(World, 0.8f);
		User.System->StepTimedGrants();
		TestTrue(TEXT("set-up: the echo is struck"), HealthOf(Enemy) < HealthBefore);
		const int32 Bursts = UCataclysmImpactEffect::TimesAsked - BurstsBefore;
		TestEqual(bHasALook ? TEXT("**ONE BLADE IS SEEN**") : TEXT("CONTROL: none"), AskedAt(Answer, EMoment::Phantom).Num(), bHasALook ? 1 : 0);
		TestEqual(bHasALook ? TEXT("**AND NO GENERAL BURST BESIDE IT**") : TEXT("CONTROL: the general burst, as before"), Bursts, bHasALook ? 0 : 1);
	}
	return true;
}

CATACLYSM_LOOKS_COPIES_TEST(FCataclysmLooksBlastsTest,
							"Cataclysm.SkillLooksCopies.AnExplosionIsSeenAsWideAsItStrikesWithAMarkOnEachItStruck")

/** A slain enemy that bursts, and an ailment that ends in an explosion of another damage type than the weapon's. */
bool FCataclysmLooksBlastsTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksCopiesTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Give(Answer, TEXT("Demonic_AnyStrike"), {EMoment::Blast}, ESize::Radius);
	Give(Answer, TEXT("Demonic_AnyStrike"), {EMoment::StruckAgain}, ESize::Body);
	FUser User(World, TEXT("Dagger"));
	const FVector At(6.0f * M, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Near = EnemyAt(World, At + FVector(0.0f, 2.0f * M, 0.0f));
	ACataclysmEnemyCharacter* Far = EnemyAt(World, At + FVector(0.0f, 12.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up"), User.System && Near && Far))
	{
		return false;
	}
	const auto OneBlast = [&](const TCHAR* What, float RadiusCm, int32 Bursts)
	{
		const auto Blasts = AskedAt(Answer, EMoment::Blast);
		if (TestEqual(FString::Printf(TEXT("%s: **ONE BLAST**"), What), Blasts.Num(), 1))
		{
			TestEqual(FString::Printf(TEXT("%s: where it bursts"), What), Blasts[0].At, At, 1.0f);
			TestEqual(FString::Printf(TEXT("%s: as wide as it strikes"), What), Blasts[0].DrawnCm, RadiusCm, 1.0f);
		}
		TestEqual(FString::Printf(TEXT("%s: a mark on the one enemy it reached"), What), AskedAt(Answer, EMoment::StruckAgain).Num(), 1);
		TestEqual(FString::Printf(TEXT("%s: and no general burst"), What), Bursts, 0);
		Answer.Asked.Reset();
	};
	int32 Before = UCataclysmImpactEffect::TimesAsked;
	UCataclysmFervour::BurstTheSlain(User.Character, nullptr, At, 1000.0f, 50.0f);
	OneBlast(TEXT("a slain enemy"), UCataclysmSkillEffects::SlainBurstRadiusCm, UCataclysmImpactEffect::TimesAsked - Before);

	Before = UCataclysmImpactEffect::TimesAsked;
	TestEqual(TEXT("set-up: the ailment's end strikes one"),
			  UCataclysmSkillEffects::ExplodeAtAnAilmentsEnd(User.Character, nullptr, At, 500.0f, FName(TEXT("Demonic"))), 1);
	OneBlast(TEXT("an ailment's end"), UCataclysmSkillEffects::ExplosionAtAnAilmentsEndRadiusCm, UCataclysmImpactEffect::TimesAsked - Before);

	Before = UCataclysmImpactEffect::TimesAsked;
	UCataclysmSkillEffects::ExplodeAtAnAilmentsEnd(User.Character, nullptr, At, 500.0f, FName(TEXT("Void")));
	TestEqual(TEXT("CONTROL: a type without a look draws none"), Answer.Asked.Num(), 0);
	TestTrue(TEXT("CONTROL: and the general burst as before"), UCataclysmImpactEffect::TimesAsked - Before >= 1);
	return true;
}

CATACLYSM_LOOKS_COPIES_TEST(FCataclysmLooksShadowsSwingTest,
							"Cataclysm.SkillLooksCopies.AnAfterimageAndACloneMakeTheirOwnSwingAndStrikeAsItLands")

/**
 * An afterimage given Emberpierce, a dagger's skill with effects and a movement of its own: a figure stands where the image stood and
 * the enemy is struck when that figure's blade lands. The control is the same with a skill that has neither: struck at once, no figure.
 */
bool FCataclysmLooksShadowsSwingTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksCopiesTest;
	const TCHAR* const Row = TEXT("Demonic_Dagger_Heavy");
	USkeletalMesh* const Body = LoadObject<USkeletalMesh>(nullptr, ACataclysmPlayerCharacter::BodyMeshPath);
	if (!Body || !FCataclysmSkillMovements::Find(FName(Row), ECataclysmMovementPart::Start, 0))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's body or the dagger's movement is not here"));
		return true;
	}
	for (const bool bHasEffects : {true, false})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Give(Answer, bHasEffects ? Row : TEXT("Demonic_Dagger_Support"), {EMoment::Hit}, ESize::Body);
		FUser User(World, TEXT("Dagger"));
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(9.0f * M, 0.0f, 0.0f));
		FCataclysmWeaponSkill Skill;
		if (!TestTrue(TEXT("set-up"), User.System && Enemy
				&& UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(Row), Skill)))
		{
			return false;
		}
		User.Character->GetMesh()->SetSkeletalMesh(Body);
		const float Strikes = FCataclysmSkillBodies::GhostStrikesInSeconds(*User.Character, FName(Row));
		ACataclysmShadowImage* Image = World->SpawnActor<ACataclysmShadowImage>(FVector(8.0f * M, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (!TestTrue(TEXT("set-up: a figure would strike after a moment, and an image stands"), Strikes > 0.05f && Image))
		{
			return false;
		}
		Image->Maker = User.Character;
		Image->Kind = ECataclysmShadowImageKind::Afterimage;
		Image->ExpiresAtSeconds = World->GetTimeSeconds() + 5.0;
		Image->bHoldsAnAttack = true;
		Image->AttackToRepeat = Skill;
		Image->AttackAim = Enemy->GetActorLocation();
		const float Whole = HealthOf(Enemy);
		TestTrue(TEXT("set-up: it attacks"), Image->RepeatTheAttack());
		const bool bStruckAtOnce = HealthOf(Enemy) < Whole;
		if (bHasEffects)
		{
			AActor* const Figure = Image->Swinging.Get();
			if (TestNotNull(TEXT("**A FIGURE MAKES THE SWING**"), Figure))
			{
				TestTrue(TEXT("where the image stands"), FVector::Dist2D(Figure->GetActorLocation(), FVector(8.0f * M, 0.0f, 0.0f)) < 1.0);
			}
			TestTrue(TEXT("the image itself is not seen meanwhile"), Image->IsHidden());
			TestFalse(TEXT("**NOBODY IS STRUCK BEFORE THE BLADE LANDS**"), bStruckAtOnce);
			CataclysmTestWorld::RunClock(World, Strikes + 0.1f);
			TestTrue(TEXT("and it is as it lands"), HealthOf(Enemy) < Whole);
			CataclysmTestWorld::RunClock(World, FCataclysmSkillBodies::GhostSeconds + 0.2f);
			TestFalse(TEXT("then both are gone"), IsValid(Image) || IsValid(Figure));
		}
		else
		{
			TestTrue(TEXT("CONTROL: a skill without effects of its own strikes at once"), bStruckAtOnce);
			TestTrue(TEXT("CONTROL: and its image is spent at once"), !IsValid(Image) || Image->IsActorBeingDestroyed());
		}
	}

	// A CLONE HAS ONLY THE TIME BETWEEN TWO SWINGS.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FUser User(World, TEXT("Dagger"));
	User.Character->GetMesh()->SetSkeletalMesh(Body);
	const float Slowly = FCataclysmSkillBodies::GhostStrikesInSeconds(*User.Character, FName(Row));
	const float Quickly = FCataclysmSkillBodies::GhostStrikesInSeconds(*User.Character, FName(Row), 0.25f);
	TestTrue(TEXT("a figure with a quarter of a second strikes within it"), Quickly > 0.0f && Quickly < 0.25f && Quickly < Slowly);
	return true;
}

CATACLYSM_LOOKS_COPIES_TEST(FCataclysmLooksDoubleMovesTest,
							"Cataclysm.SkillLooksCopies.ACreatureInThePlayersBodyMakesThePlayersMovementForItsSkill")

/** A double uses Emberpierce: it plays that skill's own clip and waits for that clip's strike. A creature with another body makes none. */
bool FCataclysmLooksDoubleMovesTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksCopiesTest;
	const FName Row(TEXT("Demonic_Dagger_Heavy"));
	const FCataclysmSkillMovement* const Movement = FCataclysmSkillMovements::Find(Row, ECataclysmMovementPart::Start, 0);
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedStalkerCharacter* Double = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	ACataclysmEnemyCharacter* Other = EnemyAt(World, FVector(20.0f * M, 0.0f, 0.0f));
	UCataclysmAbilitySystemComponent* System = Double ? Cast<UCataclysmAbilitySystemComponent>(Double->GetAbilitySystemComponent()) : nullptr;
	FCataclysmWeaponSkill Skill;
	if (!TestTrue(TEXT("set-up"), System && Other && UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), Row, Skill)))
	{
		return false;
	}
	const ACataclysmCharacterBase* const AsAny = Other;
	TestFalse(TEXT("CONTROL: a creature with another body makes none"), AsAny->MakesSkillMovements());
	UAnimInstance* const Anim = Double->GetMesh() ? Double->GetMesh()->GetAnimInstance() : nullptr;
	const UAnimSequence* const Clip = Movement ? FCataclysmSkillMovements::ClipAt(Movement->Path) : nullptr;
	if (!Anim || !Clip)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's body or the dagger's movement is not here"));
		return true;
	}
	Double->AutoPossessAI = EAutoPossessAI::Disabled;
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
	System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
	const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
		UCataclysmWeaponSkills::TemplateFor(Skill.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Skill), /*Level=*/100, Double);
	FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
	UCataclysmSkillTemplate* Used = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: the double has the skill"), Used))
	{
		return false;
	}
	UCataclysmWeaponSkills::StampOnto(*Used, Skill);
	TestEqual(TEXT("set-up: it has made none"), Double->SkillMovementsMade(), 0);
	TestTrue(TEXT("set-up: it uses it"), System->TryActivateAbility(Handle));
	TestEqual(TEXT("**IT MAKES THE SKILL'S OWN MOVEMENT**"), Double->SkillMovementsMade(), 1);
	const UAnimMontage* const Montage = Anim->GetCurrentActiveMontage();
	TestTrue(TEXT("the player's clip for it"), Montage && !Montage->SlotAnimTracks.IsEmpty()
				 && !Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()
				 && Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0].GetAnimReference().Get() == Clip);
	TestTrue(TEXT("and its blow waits for that clip"), Double->SecondsUntilTheSwingConnects() > 0.0f);
	return true;
}

#undef CATACLYSM_LOOKS_COPIES_TEST

#endif // WITH_AUTOMATION_TESTS
