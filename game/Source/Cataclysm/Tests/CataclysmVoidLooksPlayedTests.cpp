// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmShadowImages.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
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
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestWorld.h"

/** WHAT THE VOID'S SKILLS SHOW WHEN THEY ARE USED IN PLAY, from the press to the forms in the world, 2026-12-23. */
namespace CataclysmVoidLooksPlayedTest
{
	using EMoment = ECataclysmVisualMoment;
	constexpr float M = 100.0f;

	struct FVoidUser
	{
		FVoidUser(UWorld* World, const TCHAR* Weapon)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(Weapon), FName(TEXT("Void")));
			State->SetLevelAndExperience(100, 0);
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System || !Equipment)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(FString(TEXT("Weapon_")) + Weapon));
			Held.DamageTypes = {FName(TEXT("Void"))};
			FCataclysmItem Off, AlsoOff;
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		static bool RowOf(const TCHAR* SkillRow, FCataclysmWeaponSkill& Row)
		{
			return UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(SkillRow), Row);
		}

		/** The skill with this row, as a weapon grants it, used at this point. */
		UCataclysmSkillTemplate* Uses(const TCHAR* SkillRow, const FVector& Point) const
		{
			FCataclysmWeaponSkill Row;
			if (!System || !RowOf(SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (!Skill)
			{
				return nullptr;
			}
			UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			Skill->ClickedTarget = Character->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator);
			return System->TryActivateAbility(Handle) ? Skill : nullptr;
		}

		/** The area of effect it wears from now on, in percent. */
		void WearsArea(float Percent) const { Wears(UCataclysmItemModifiers::AreaOfEffectStat, Percent); }

		/** One flat row for this stat, in place of all it wore. */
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

	/** AS EVERY ENEMY OF THE GAME THAT WALKS IS: with a body and with clips for dying (the Mannequin's last 0.93 to 1.13 s). The plain class has none,
	 *  and one that dies without a clip leaves the world in the next frame, before any mouth has closed over it. */
	bool WearsABodyThatDies(FAutomationTestBase& Test, ACataclysmEnemyCharacter& Enemy)
	{
		if (!Test.TestTrue(TEXT("set-up: it wears the Mannequin's body"),
						   ACataclysmPlayerCharacter::WearTheMannequinsBody(Enemy.GetMesh(), Enemy.GetSimpleCollisionHalfHeight())))
		{
			return false;
		}
		// LOADED FIRST AND COUNTED IN A LINE OF ITS OWN: C++ does not say which side of a comparison is worked out first, and the loader fills
		// the very list whose length is asked for. In one line the length can be read while the list is still empty.
		const int32 Loaded = ACataclysmPlayerCharacter::LoadTheMannequinsDeathClips(Enemy.DeathAnimations);
		return Test.TestTrue(TEXT("set-up: there are clips for dying"), Loaded > 0)
			&& Test.TestEqual(TEXT("set-up: every clip for dying was loaded"), Loaded, Enemy.DeathAnimations.Num());
	}

	/** What was asked for at this moment of this skill on this body, by the forms alone or by the effects of slime alone. */
	TArray<FCataclysmSkillVisuals::FAsked> AskedOn(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, const TCHAR* Skill, EMoment Moment,
												   const AActor* Body, bool bForms)
	{
		return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
		{ return One.SkillRow == FName(Skill) && One.Moment == Moment && One.Body.Get() == Body && (One.Path == nullptr) == bForms; });
	}

	/** How many looks made of models hang on this body and are not on their way out. */
	int32 WornBy(const UWorld* World, const AActor* Body)
	{
		int32 Worn = 0;
		for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
		{
			Worn += It->GetAttachParentActor() == Body && !It->IsEnding() ? 1 : 0;
		}
		return Worn;
	}
}

#define CATACLYSM_VOID_PLAYED_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedSwallowTest, "Cataclysm.VoidLooks.SwallowTakesWhoeverItKillsByTheBlowOrByWhatTheBlowLeaves")
{
	using namespace CataclysmVoidLooksPlayedTest;
	const TCHAR* const Swallow = TEXT("Void_Fist_Ultimate");
	struct FCase
	{
		const TCHAR* What;
		const TCHAR* Skill;
		float Health;
		bool bDies;
		bool bEaten;
	};
	const FCase Cases[] = {
		{TEXT("ONE THE BLOW ITSELF KILLS"), Swallow, 1.0f, true, true},
		{TEXT("ONE LEFT BELOW A QUARTER"), Swallow, 2000000.0f, true, true},
		{TEXT("one that lives"), Swallow, 10000000.0f, false, false},
		{TEXT("CONTROL: one Rip Away kills"), TEXT("Void_Fist_Special"), 1.0f, true, false},
	};
	for (const FCase& Case : Cases)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		// THE GAME'S OWN FORMS ARE MADE, because the mouth is what hides a body.
		Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
		FVoidUser User(World, TEXT("Fist"));
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f));
		UAbilitySystemComponent* Theirs = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		if (!TestNotNull(TEXT("set-up: an enemy"), Theirs) || !WearsABodyThatDies(*this, *Enemy))
		{
			return false;
		}
		Theirs->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Case.Health);
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: it is used"), Case.What), User.Uses(Case.Skill, Enemy->GetActorLocation())))
		{
			return false;
		}
		// THE BLOW LANDS A THIRD OF A SECOND AFTER THE PRESS, and the body lies there for the length of its clip.
		CataclysmTestWorld::RunClock(World, 1.0f);
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: its body is still there"), Case.What), IsValid(Enemy)))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("%s: set-up: whether it died"), Case.What), UCataclysmSkillEffects::IsDead(Enemy), Case.bDies);
		TestEqual(*FString::Printf(TEXT("%s: how often it is swallowed"), Case.What), AskedOn(Answer, Case.Skill, EMoment::Eaten, Enemy, /*bForms=*/false).Num(),
				  Case.bEaten ? 1 : 0);
		TestEqual(*FString::Printf(TEXT("%s: whether it is gone"), Case.What), Enemy->IsHidden(), Case.bEaten);
	}
	return true;
}

CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedBeckonTest, "Cataclysm.VoidLooks.BeckonsArmReachesToWhereTheEnemyStoodBeforeItWasPulled")
{
	using namespace CataclysmVoidLooksPlayedTest;
	const TCHAR* const Beckon = TEXT("Void_Fist_Heavy");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FVoidUser User(World, TEXT("Fist"));
	const ACataclysmEnemyCharacter* Enemy = EnemyAt(World, FVector(4.5f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	const FVector Stood = Enemy->GetActorLocation();
	if (!TestNotNull(TEXT("set-up: it is used"), User.Uses(Beckon, Stood)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	TestTrue(TEXT("CONTROL: the enemy is pulled more than a metre and a half"), FVector::Dist2D(Stood, Enemy->GetActorLocation()) > 1.5f * M);
	const auto Arms = AskedOn(Answer, Beckon, EMoment::Way, Enemy, /*bForms=*/true);
	const FCataclysmVoidLook* Row = FCataclysmVoidLooks::Rows().FindByPredicate(
		[&](const FCataclysmVoidLook& One) { return FString(One.SkillRow) == Beckon && One.Moment == EMoment::Way; });
	if (!TestNotNull(TEXT("set-up: its row"), Row) || !TestEqual(TEXT("one arm is asked for"), Arms.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("TO WHERE THE ENEMY STOOD"), FVector::Dist2D(Arms[0].Toward, Stood) < 5.0);
	FCataclysmVisualPlace Place;
	Place.At = Arms[0].At;
	Place.Toward = Arms[0].Toward;
	Place.Body = Enemy;
	TArray<FCataclysmVoidPart> Parts;
	Row->Compose({*User.Character, *World, Place}, Parts);
	if (TestTrue(TEXT("and it is an arm"), Parts.Num() == 1 && Parts[0].Asks.Num() == 1))
	{
		TestTrue(*FString::Printf(TEXT("AS LONG AS THE WAY THERE: %.0f cm"), Parts[0].Asks[0].LengthCm), Parts[0].Asks[0].LengthCm > 3.3f * M);
		const FCataclysmVoidFormAsk& Arm = Parts[0].Asks[0];
		TestTrue(TEXT("**IT IS BENT AS THE BLOW LANDS**, or its tip is over the enemy's head"), Arm.LateSeconds <= -0.5f);
		TestTrue(TEXT("winds as little as it can"), Arm.bHitsTrue);
		TestTrue(TEXT("AND DOES NOT TURN AWAY WITH THE HAND"), Parts[0].Holds.On == User.Character->GetMesh() && Parts[0].Holds.bKeepsItsDirection);
		TestEqual(TEXT("it is gone as soon as any other arm"), Arm.LateSeconds + Arm.Seconds, 0.55f, 0.001f);
	}
	return true;
}

CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedGraspingTest, "Cataclysm.VoidLooks.GraspingDarkShowsTheSplinterAndTheHoldEachForAsLongAsTheEnemyCarriesIt")
{
	using namespace CataclysmVoidLooksPlayedTest;
	const TCHAR* const Grasping = TEXT("Void_Whip_Support");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
	FVoidUser User(World, TEXT("Whip"));
	ACataclysmEnemyCharacter* Inside = EnemyAt(World, FVector(2.5f * M, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Outside = EnemyAt(World, FVector(30.0f * M, 0.0f, 0.0f));
	UCataclysmSkillTemplate* Skill = Inside && Outside ? User.Uses(Grasping, Inside->GetActorLocation()) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is used"), Skill))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 2.5f);
	const FGameplayTag Splinter = UCataclysmDebuffs::VoidSplinterTag();
	const FGameplayTag Cripple = UCataclysmDebuffs::CrippleTag();
	if (!TestTrue(TEXT("set-up: the enemy inside is splintered and crippled"),
				  UCataclysmSkillEffects::HasTag(Inside, Splinter) && UCataclysmSkillEffects::HasTag(Inside, Cripple)))
	{
		return false;
	}
	TestEqual(TEXT("IT WEARS THE SHARDS, once in two pulses"), AskedOn(Answer, Grasping, EMoment::Wound, Inside, /*bForms=*/true).Num(), 1);
	TestEqual(TEXT("and the arms round its feet"), AskedOn(Answer, Grasping, EMoment::Cursed, Inside, /*bForms=*/true).Num(), 1);
	TestEqual(TEXT("both are in the world"), WornBy(World, Inside), 2);
	TestEqual(TEXT("CONTROL: an enemy outside wears none"), AskedOn(Answer, Grasping, EMoment::Wound, Outside, /*bForms=*/true).Num(), 0);

	User.System->CancelAbilityHandle(Skill->GetCurrentAbilitySpecHandle());
	TestTrue(TEXT("set-up: the splinter is taken from it"), UCataclysmSkillEffects::RemoveEffectsGranting(Inside, Splinter) > 0);
	CataclysmTestWorld::RunClock(World, 0.3f);
	if (TestTrue(TEXT("set-up: it is still crippled, and splintered no more"),
				 UCataclysmSkillEffects::HasTag(Inside, Cripple) && !UCataclysmSkillEffects::HasTag(Inside, Splinter)))
	{
		TestEqual(TEXT("**THE SHARDS GO WITH THE SPLINTER**, and the arms stay for the cripple"), WornBy(World, Inside), 1);
	}
	return true;
}

CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedShadowTest, "Cataclysm.VoidLooks.AShadowThatRepeatsBeckonPutsNoSlimeOnThePlayer")
{
	using namespace CataclysmVoidLooksPlayedTest;
	const TCHAR* const Beckon = TEXT("Void_Fist_Heavy");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
	FVoidUser User(World, TEXT("Fist"));
	const ACataclysmEnemyCharacter* Near = EnemyAt(World, FVector(3.0f * M, 0.0f, 0.0f));
	// THE SHADOW IS WITHIN A STEP OF THE PLAYER, where its arm could be taken for the player's.
	const FVector Shadow(0.0f, 1.0f * M, 0.0f);
	const ACataclysmEnemyCharacter* Beside = EnemyAt(World, FVector(0.0f, 5.0f * M, 0.0f));
	const USkeletalMeshComponent* Body = User.Character ? User.Character->GetMesh() : nullptr;
	FCataclysmWeaponSkill Repeated;
	if (!TestTrue(TEXT("set-up"), Near && Beside && Body && Body->GetSkeletalMeshAsset() && FVoidUser::RowOf(Beckon, Repeated)))
	{
		return false;
	}
	/** Whether the slime was on the player at any time of the next two seconds. */
	const auto IsBlackened = [&]()
	{
		bool bSeen = false;
		for (int32 Step = 0; Step < 40; ++Step)
		{
			CataclysmTestWorld::RunClock(World, 0.05f);
			bSeen |= UCataclysmBodyLayers::Has(*Body, FName(Beckon));
		}
		return bSeen;
	};
	if (!TestNotNull(TEXT("set-up: the player uses it"), User.Uses(Beckon, Near->GetActorLocation())))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the player's own Beckon blackens the arm"), IsBlackened());
	TestFalse(TEXT("CONTROL: and it is gone before the shadow strikes"), UCataclysmBodyLayers::Has(*Body, FName(Beckon)));
	const int32 Before = AskedOn(Answer, Beckon, EMoment::Way, Beside, /*bForms=*/true).Num();

	ACataclysmShadowImage* Image = World->SpawnActor<ACataclysmShadowImage>(Shadow, FRotator(0.0, 90.0, 0.0));
	if (!TestNotNull(TEXT("set-up: a shadow"), Image))
	{
		return false;
	}
	Image->Maker = User.Character;
	Image->Kind = ECataclysmShadowImageKind::Afterimage;
	Image->ExpiresAtSeconds = World->GetTimeSeconds() + 5.0;
	Image->bHoldsAnAttack = true;
	Image->AttackToRepeat = Repeated;
	Image->AttackAim = Beside->GetActorLocation();
	TestTrue(TEXT("set-up: it attacks"), Image->RepeatTheAttack());
	TestFalse(TEXT("**THE SHADOW'S PUTS NOTHING ON THE PLAYER**"), IsBlackened());
	const auto Arms = AskedOn(Answer, Beckon, EMoment::Way, Beside, /*bForms=*/true);
	if (TestEqual(TEXT("CONTROL: its arm is shown"), Arms.Num(), Before + 1))
	{
		TestTrue(TEXT("as a copy's"), Arms.Last().bFromACopy);
		TestTrue(TEXT("from where the shadow stands"), FVector::Dist2D(Arms.Last().At, Shadow) < 60.0);
	}
	return true;
}

CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedRingTest, "Cataclysm.VoidLooks.AnAurasRingIsNeverGoneLongerThanOneBeatHoweverOftenItsReachChanges")
{
	using namespace CataclysmVoidLooksPlayedTest;
	// FEEDING DARK HAS NO RING: `CataclysmFeedingDarkLookTests.cpp`.
	struct FCase
	{
		const TCHAR* Weapon;
		const TCHAR* Aura;
	};
	for (const FCase& Case : {FCase{TEXT("Whip"), TEXT("Void_Whip_Support")}})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
		FVoidUser User(World, Case.Weapon);
		if (!TestNotNull(TEXT("set-up: a player"), User.System))
		{
			return false;
		}
		User.WearsArea(100.0f);
		UCataclysmSkillTemplate* Skill = User.Uses(Case.Aura, FVector(M, 0.0f, 0.0f));
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: it is on"), Case.Aura), Skill))
		{
			return false;
		}
		constexpr float Step = 0.05f;
		const float Beat = Skill->Params.Interval;
		const float Before = Skill->ScaledRadiusCm();
		float Gone = 0.0f;
		float LongestGone = 0.0f;
		// NOBODY ELSE IS THERE, so every look that is not on its way out is of the ring.
		const auto Passes = [&](float Seconds)
		{
			for (int32 Index = 0; Index < FMath::RoundToInt32(Seconds / Step); ++Index)
			{
				CataclysmTestWorld::RunClock(World, Step, Step);
				bool bSeen = false;
				for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
				{
					bSeen |= !It->IsEnding();
				}
				Gone = bSeen ? 0.0f : Gone + Step;
				LongestGone = FMath::Max(LongestGone, Gone);
			}
		};
		if (!TestTrue(TEXT("set-up: it beats"), Beat > 0.0f))
		{
			return false;
		}
		// LESS THAN THE EIGHT SECONDS GRASPING DARK LASTS.
		for (const float Percent : {120.0f, 140.0f, 160.0f, 180.0f})
		{
			User.WearsArea(Percent);
			Passes(Beat);
		}
		TestEqual(TEXT("set-up: its reach has changed"), Skill->ScaledRadiusCm(), Before * 1.8f, 1.0f);
		Passes(2.0f * Beat);
		TestTrue(*FString::Printf(TEXT("%s: NOTHING IS SEEN FOR %.2f s AT MOST, and a beat is %.2f s"), Case.Aura, LongestGone, Beat), LongestGone <= Beat + 1.5f * Step);
		const int32 Last = Answer.Asked.FindLastByPredicate(
			[&](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == FName(Case.Aura) && One.Moment == EMoment::While; });
		TestTrue(*FString::Printf(TEXT("%s: AND TWO BEATS AFTER THE LAST CHANGE IT IS AS LARGE AS THE AURA REACHES"), Case.Aura),
				 Gone == 0.0f && Last != INDEX_NONE && FMath::IsNearlyEqual(Answer.Asked[Last].DrawnCm, Skill->ScaledRadiusCm(), 6.0f));
	}
	return true;
}

/** ONE BALL ENDS ONCE, where its way ends (the coordinating session, 2026-12-30): not on each enemy its burst catches, nor on one it goes through. */
CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedStaffBallTest, "Cataclysm.VoidLooks.TheStaffsBallEndsOnceWhereItsWayEndsHoweverManyItStrikes")
{
	using namespace CataclysmVoidLooksPlayedTest;
	const TCHAR* const Basic = TEXT("Void_Staff_Basic");
	struct FCase
	{
		const TCHAR* What;
		/** From where the ball starts, in metres. The first is the one it is aimed at. */
		TArray<FVector> Enemies;
		int32 Splashes;
		/** The enemy it ends on, or none: then it ends where its range of 12 m does. */
		int32 EndsOn;
		bool bPierces = false;
		bool bFromATrap = false;
		bool bTheyEvade = false;
	};
	const FCase Cases[] = {
		{TEXT("one that strikes"), {FVector(4.0, 0.0, 0.0)}, 1, 0},
		{TEXT("one that strikes nobody"), {}, 0, INDEX_NONE},
		{TEXT("ONE WHOSE BURST CATCHES THREE"), {FVector(4.0, 0.0, 0.0), FVector(4.0, 0.7, 0.0), FVector(4.0, -0.7, 0.0)}, 3, 0},
		{TEXT("ONE THAT GOES THROUGH TWO"), {FVector(4.0, 0.0, 0.0), FVector(7.0, 0.0, 0.0)}, 2, INDEX_NONE, /*bPierces=*/true},
		{TEXT("one from a trap that strikes"), {FVector(4.0, 0.0, 0.0)}, 1, 0, /*bPierces=*/false, /*bFromATrap=*/true},
		{TEXT("ONE FROM A TRAP THAT STRIKES NOBODY and has no burst"), {FVector(4.0, 0.0, 0.0)}, 0, INDEX_NONE, /*bPierces=*/true, /*bFromATrap=*/true, /*bTheyEvade=*/true},
	};
	for (const FCase& Case : Cases)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedEvasionRoll Rolls(Case.bTheyEvade ? 0.0f : 100.0f);
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FVoidUser User(World, TEXT("Staff"));
		if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: a player"), Case.What), User.System))
		{
			return false;
		}
		if (Case.bPierces)
		{
			User.Wears(UCataclysmProjectileSkill::ProjectilePierceAllStat, 1.0f);
		}
		const FVector From = Case.bFromATrap ? FVector(0.0f, 20.0f * M, 0.0f) : FVector::ZeroVector;
		TArray<ACataclysmEnemyCharacter*> Enemies;
		for (const FVector& Where : Case.Enemies)
		{
			ACataclysmEnemyCharacter* const Enemy = EnemyAt(World, From + Where * M);
			if (!TestNotNull(*FString::Printf(TEXT("%s: set-up: an enemy"), Case.What), Enemy)
				|| (Case.bTheyEvade && !TestTrue(*FString::Printf(TEXT("%s: set-up: it evades"), Case.What), CataclysmTestLooks::MakeItEvade(Enemy))))
			{
				return false;
			}
			Enemies.Add(Enemy);
		}
		ACataclysmEnemyCharacter* const First = Enemies.IsEmpty() ? nullptr : Enemies[0];
		ACataclysmMinion* const Trap = Case.bFromATrap ? ACataclysmMinion::PlaceSkillTrap(User.Character, ECataclysmAbilitySlot::BasicAttack, From) : nullptr;
		if (!TestTrue(*FString::Printf(TEXT("%s: set-up: the staff's basic attack is used"), Case.What),
					  Case.bFromATrap ? Trap && Trap->TriggerSkillTrap(First) : UCataclysmBasicAttack::Swing(User.System, First)))
		{
			return false;
		}
		CataclysmTestWorld::RunClock(World, 1.0f);
		int32 Balls = 0;
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			++Balls;
		}
		TestEqual(*FString::Printf(TEXT("%s: set-up: one ball flies"), Case.What), Balls, 1);
		for (int32 Step = 0; Step < 250; ++Step)
		{
			for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
			{
				It->Step(0.02f);
			}
		}
		/** All that was asked for at this moment: of the forms, or of the effects whose path holds this. */
		const auto AskedAt = [&Answer, Basic](EMoment Moment, const TCHAR* InItsPath)
		{
			return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
			{
				return One.SkillRow == FName(Basic) && One.Moment == Moment
					&& (InItsPath ? One.Path && FString(One.Path).Contains(InItsPath) : One.Path == nullptr);
			});
		};
		TestEqual(*FString::Printf(TEXT("%s: A SPLASH ON EACH IT STRIKES"), Case.What), AskedAt(EMoment::Hit, TEXT("NS_Void_Splash")).Num(), Case.Splashes);
		TestEqual(*FString::Printf(TEXT("%s: and nothing of its end there"), Case.What),
				  AskedAt(EMoment::Hit, nullptr).Num() + AskedAt(EMoment::Hit, TEXT("NS_Void_GoesOut")).Num(), 0);
		const auto Ends = AskedAt(EMoment::Arrive, nullptr);
		TestEqual(*FString::Printf(TEXT("%s: with one light"), Case.What), AskedAt(EMoment::Arrive, TEXT("NS_Void_GoesOut")).Num(), 1);
		if (!TestEqual(*FString::Printf(TEXT("%s: IT ENDS ONCE"), Case.What), Ends.Num(), 1))
		{
			continue;
		}
		if (Enemies.IsValidIndex(Case.EndsOn))
		{
			TestTrue(*FString::Printf(TEXT("%s: ON THE NEAREST IT STRUCK THERE"), Case.What),
					 Ends[0].Body.Get() == Enemies[Case.EndsOn] && FVector::Dist2D(Ends[0].At, Enemies[Case.EndsOn]->GetActorLocation()) < 1.0);
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("%s: WHERE ITS WAY ENDED, %.1f m off, and on nobody"), Case.What, FVector::Dist2D(Ends[0].At, From) / M),
					 !Ends[0].Body.IsValid() && FVector::Dist2D(Ends[0].At, From) > 10.0 * M);
		}
	}
	return true;
}

CATACLYSM_VOID_PLAYED_TEST(FCataclysmVoidPlayedGravityWellTest, "Cataclysm.VoidLooks.GravityWellIsAHoleInSlimeThatRunsInwardAndArmsHoldWhoeverStandsInIt")
{
	using namespace CataclysmVoidLooksPlayedTest;
	const TCHAR* const GravityWell = TEXT("Void_Staff_Support");
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
	FVoidUser User(World, TEXT("Staff"));
	const FVector Middle(6.0f * M, 0.0f, 0.0f);
	const ACataclysmEnemyCharacter* Inside = EnemyAt(World, Middle + FVector(3.0f * M, 0.0f, 0.0f));
	const ACataclysmEnemyCharacter* Outside = EnemyAt(World, Middle + FVector(0.0f, 9.0f * M, 0.0f));
	if (!TestTrue(TEXT("set-up: two enemies"), Inside && Outside) || !TestNotNull(TEXT("set-up: it is used"), User.Uses(GravityWell, Middle)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 1.5f);
	ACataclysmGroundZone* Well = nullptr;
	for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
	{
		Well = It->PullsEnemiesCmPerSecond() > 0.0f ? *It : Well;
	}
	if (!TestNotNull(TEXT("set-up: its ground lies there"), Well))
	{
		return false;
	}
	const ACataclysmModelLook* Hole = nullptr;
	for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
	{
		Hole = It->CountOf(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Hole)) == 1 && It->CountOf(FCataclysmVoidForms::ModelOf(ECataclysmVoidForm::Stones)) == 1 ? *It : Hole;
	}
	TestNotNull(TEXT("A HOLE IS THERE, with stones that creep into it"), Hole);
	const ACataclysmHurtingFloor* Floor = Well->GetHurtingFloor();
	TestTrue(TEXT("THE FLOOR RUNS TO ITS HOLE, though a look stands in it"), Floor && Floor->GetKind() == ECataclysmFloorKind::Streams);
	TestTrue(TEXT("arms hold whoever stands in it"), AskedOn(Answer, GravityWell, EMoment::Cursed, Inside, /*bForms=*/true).Num() > 0);
	TestEqual(TEXT("CONTROL: and nobody outside"), AskedOn(Answer, GravityWell, EMoment::Cursed, Outside, /*bForms=*/true).Num(), 0);
	Well->Destroy();
	TestTrue(TEXT("the hole shuts as the ground ends"), !IsValid(Hole) || Hole->IsEnding());
	return true;
}

#undef CATACLYSM_VOID_PLAYED_TEST

#endif // WITH_AUTOMATION_TESTS
