// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidDaggerLook.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidSlime.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/** WHAT THE VOID'S DAGGER SHOWS, 2027-01-01: its five skills and seven skill enchantments, each used as in play. Whether it looks right is judged in the film. */
namespace CataclysmVoidDaggerLookTest
{
	using namespace CataclysmVoidLastSkillsTest;
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;
	using FIts = FCataclysmVoidDaggerLook;

	const TCHAR* const PassesOn = TEXT("Positive_If_an_enemy_dies_before_Hollow_Edge_s_second_hit");
	const TCHAR* const AlsoCuts = TEXT("Positive_Absent_Cut_also_cuts_up_to_8_splintered_enemies");
	const TCHAR* const StepsOn = TEXT("Positive_If_the_enemy_you_cut_your_way_out_of_dies_you_s");
	const TCHAR* const Steers = TEXT("Positive_While_you_are_inside_an_enemy_it_walks_where_yo");
	const TCHAR* const Grows = TEXT("Positive_Each_enemy_Slip_Out_kills_adds_3_meters_to_the_r");
	const TCHAR* const TradesBack = TEXT("Positive_Within_4_seconds_you_may_use_Trade_Places_again");
	const TCHAR* const SetsOn = TEXT("Positive_For_3_seconds_after_you_trade_places_every_enem");

	FVector DaggerMetres(double X, double Y) { return FVector(X * 100.0, Y * 100.0, 0.0); }

	/** A world in which the dagger's own looks are made and everything else is only noted. */
	struct FDaggerWorld
	{
		FDaggerWorld()
			: World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
			, Answer(true)
			, NeverCrits(100.0f)
		{
			Answer.InPlaceOfTheOtherLooks.Add(&FIts::Look);
		}
		~FDaggerWorld() { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

		TArray<FCataclysmSkillVisuals::FAsked> Of(const TCHAR* Skill, EMoment Moment, bool bForms = true) const
		{
			return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
			{ return One.SkillRow == FName(Skill) && One.Moment == Moment && (One.Path == nullptr) == bForms; });
		}

		/** The clock, and with it what these looks do in every frame: no test world ticks its actors. */
		void Runs(float Seconds) const
		{
			constexpr float Step = 0.05f;
			for (float Left = Seconds; Left > 0.001f; Left -= Step)
			{
				CataclysmTestWorld::RunClock(World, Step);
				for (TActorIterator<ACataclysmDaggerShown> It(World); It; ++It)
				{
					if (!It->IsActorBeingDestroyed())
					{
						It->Tick(Step);
					}
				}
			}
		}

		template <typename Kind>
		Kind* The(int32* OutHowMany = nullptr) const
		{
			Kind* Found = nullptr;
			int32 All = 0;
			for (TActorIterator<Kind> It(World); It; ++It)
			{
				if (!It->IsActorBeingDestroyed() && !It->IsEnding())
				{
					Found = *It;
					++All;
				}
			}
			if (OutHowMany)
			{
				*OutHowMany = All;
			}
			return Found;
		}
		template <typename Kind>
		int32 CountOf() const
		{
			int32 All = 0;
			The<Kind>(&All);
			return All;
		}

		/** The looks with this form in them that are not on their way out, on this body alone or anywhere. */
		TArray<ACataclysmModelLook*> With(EForm Form, const AActor* On = nullptr) const
		{
			TArray<ACataclysmModelLook*> All;
			for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
			{
				if (!It->IsActorBeingDestroyed() && !It->IsEnding() && It->CountOf(FCataclysmVoidForms::ModelOf(Form)) > 0 && (!On || It->GetAttachParentActor() == On))
				{
					All.Add(*It);
				}
			}
			return All;
		}
		/** The widest of a form that stands there. */
		float WidestOf(EForm Form, const AActor* On = nullptr) const
		{
			float Widest = 0.0f;
			for (const ACataclysmModelLook* One : With(Form, On))
			{
				const UInstancedStaticMeshComponent* const Drawn = One->DrawnWith(FCataclysmVoidForms::ModelOf(Form));
				const int32 Each = Drawn ? Drawn->NumCustomDataFloats : 0;
				for (int32 At = 4; Each > 4 && At < Drawn->PerInstanceSMCustomData.Num(); At += Each)
				{
					Widest = FMath::Max(Widest, Drawn->PerInstanceSMCustomData[At]);
				}
			}
			return Widest;
		}
		/** Everything of these looks that is there and is not closing. */
		int32 Everything() const { return CountOf<ACataclysmDaggerShown>() + CountOf<ACataclysmModelLook>(); }

		UWorld* World;
		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		const CataclysmTestWorld::FScopedCritRoll NeverCrits;
	};

	/** With a body, which the coat is laid on and the eyes open on. */
	bool WearsABody(FAutomationTestBase& Test, const ACharacter& Who)
	{
		return Test.TestTrue(TEXT("set-up: it wears the Mannequin's body"),
							 ACataclysmPlayerCharacter::WearTheMannequinsBody(Who.GetMesh(), Who.GetSimpleCollisionHalfHeight()));
	}

	/** A player with a dagger of the Void in the right hand, a body, and full pools. */
	struct FDaggerPlayer : FStandPlayer
	{
		FDaggerPlayer(FAutomationTestBase& Test, UWorld* World)
			: FStandPlayer(World)
		{
			if (!IsReady() || !WearsABody(Test, *Player))
			{
				return;
			}
			FCataclysmItem Held, Off, AlsoOff;
			Held.Base = FName(TEXT("Weapon_Dagger"));
			Held.DamageTypes = {FName(TEXT("Void"))};
			Player->GetEquipment()->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Player->GetEquipment()->RefreshAttributes(System);
			Player->RefreshWeaponMeshes();
			Fill(1000.0f);
			bStands = Test.TestNotNull(TEXT("set-up: the dagger is in the hand"), Blade());
		}
		UStaticMeshComponent* Blade() const { return FCataclysmSkillBodies::WeaponInTheHand(*Player, FName(FIts::SupportRow)); }
		void TakesTheDaggerOff() const
		{
			FCataclysmItem Off;
			Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon1, Off);
			Player->RefreshWeaponMeshes();
		}
		bool bStands = false;
	};

	void LeaveAPoint(const FLastVoidCreature& Who) { Who.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f); }

	void LetGo(UCataclysmSkillTemplate* Skill)
	{
		Skill->InputReleased(Skill->GetCurrentAbilitySpecHandle(), Skill->GetCurrentActorInfo(), Skill->GetCurrentActivationInfo());
	}
}

#define CATACLYSM_VOID_DAGGER_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

// ---------------------------------------------------------------- Hollow Edge

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookHollowTest, "Cataclysm.VoidDaggerLook.HollowEdgeLeavesTheDaggersOutlineAndEachWoundClosesAndOpensAgain")
{
	using namespace CataclysmVoidDaggerLookTest;
	FDaggerWorld Seen;
	const FDaggerPlayer Who(*this, Seen.World);
	FLastVoidCreature Struck(Seen.World, DaggerMetres(3.0, 0.0));
	UCataclysmSelfBuffSkill* const Skill = Who.bStands ? Who.GrantRow<UCataclysmSelfBuffSkill>(FIts::SupportRow) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	TestTrue(TEXT("set-up: a hit before it"), Who.Hit(Struck) > 0.0f);
	TestEqual(TEXT("control: no wound closes before it is used"), Seen.Of(FIts::SupportRow, EMoment::WoundShuts).Num(), 0);
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, DaggerMetres(3.0, 0.0)));
	TestEqual(TEXT("THE DAGGER IS HOLLOW"), Seen.CountOf<ACataclysmHollowDagger>(), 1);
	TestTrue(TEXT("its outline lies on the blade"), UCataclysmBodyLayers::Has(*Who.Blade(), FName(TEXT("VoidDaggerOutline"))));
	TestEqual(TEXT("and slime hangs from it in two places"), Seen.With(EForm::Drips).Num(), 2);

	Who.Fill(1000.0f);
	Who.Hit(Struck);
	TestEqual(TEXT("THE WOUND CLOSES on the one that was hit"), Seen.Of(FIts::SupportRow, EMoment::WoundShuts).Num(), 1);
	TestEqual(TEXT("one tear that shuts and its seam, in one look on that body"), Seen.With(EForm::Tear, Struck.Actor).Num(), 1);
	Seen.Runs(1.35f);
	TestEqual(TEXT("1.35 seconds on it has not opened"), Seen.Of(FIts::SupportRow, EMoment::OpensAgain).Num(), 0);
	TestEqual(TEXT("and the seam is still there"), Seen.With(EForm::Tear, Struck.Actor).Num(), 1);
	Seen.Runs(0.25f);
	TestEqual(TEXT("AND TEARS OPEN AGAIN"), Seen.Of(FIts::SupportRow, EMoment::OpensAgain).Num(), 1);
	TestEqual(TEXT("once in slime too"), Seen.Of(FIts::SupportRow, EMoment::OpensAgain, /*bForms=*/false).Num(), 1);
	TestTrue(TEXT("wider than the seam"), Seen.WidestOf(EForm::Tear, Struck.Actor) > 15.0f);
	Seen.Runs(2.0f);
	TestEqual(TEXT("the second hit opens no third wound"), Seen.Of(FIts::SupportRow, EMoment::WoundShuts).Num(), 1);
	TestEqual(TEXT("and nothing is left on that body"), Seen.With(EForm::Tear, Struck.Actor).Num(), 0);

	Seen.Runs(5.2f);
	TestEqual(TEXT("THE DAGGER IS A DAGGER AGAIN after eight seconds"), Seen.CountOf<ACataclysmHollowDagger>(), 0);
	Seen.Runs(0.6f);
	TestFalse(TEXT("with nothing on its blade"), UCataclysmBodyLayers::Has(*Who.Blade(), FName(TEXT("VoidDaggerOutline"))));
	TestEqual(TEXT("and nothing in the world"), Seen.Everything(), 0);
	return true;
}

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookMovesOnTest, "Cataclysm.VoidDaggerLook.TheWoundOfADeadBodyDartsToTheNextWithTheEnchantmentAndIsGoneWithoutIt")
{
	using namespace CataclysmVoidDaggerLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FDaggerWorld Seen;
		const FDaggerPlayer Who(*this, Seen.World);
		FLastVoidCreature Victim(Seen.World, DaggerMetres(3.0, 0.0));
		FLastVoidCreature Next(Seen.World, DaggerMetres(3.0, 3.0));
		UCataclysmSelfBuffSkill* const Skill = Who.bStands ? Who.GrantRow<UCataclysmSelfBuffSkill>(FIts::SupportRow) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, DaggerMetres(3.0, 0.0)));
		if (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRowOn(*Who.System, PassesOn), 1))
		{
			return false;
		}
		Who.Fill(1000.0f);
		const FVector Died = Victim.Actor->GetActorLocation();
		LeaveAPoint(Victim);
		Who.Hit(Victim);
		TestTrue(TEXT("set-up: the hit kills"), Victim.IsDead());
		Seen.Runs(1.55f);
		const TArray<FCataclysmSkillVisuals::FAsked> Opened = Seen.Of(FIts::SupportRow, EMoment::OpensAgain);
		TestEqual(TEXT("whether a wound opens once more"), Opened.Num(), bWithTheRow ? 1 : 0);
		if (!bWithTheRow || Opened.IsEmpty())
		{
			TestEqual(TEXT("control: nothing is on the next"), Seen.With(EForm::Tear, Next.Actor).Num(), 0);
			continue;
		}
		TestTrue(TEXT("ON THE NEXT ENEMY"), Opened[0].Body.Get() == Next.Actor && Seen.With(EForm::Tear, Next.Actor).Num() == 1);
		const TArray<ACataclysmModelLook*> Threads = Seen.With(EForm::Threads);
		TestEqual(TEXT("with a thread from the dead one"), Threads.Num(), 1);
		// THE TEAR THAT LEAVES IT stands where the first died, and a third is between the two.
		double Nearest = UE_BIG_NUMBER;
		for (const ACataclysmModelLook* One : Seen.With(EForm::Tear))
		{
			Nearest = FMath::Min(Nearest, FVector::Dist2D(One->GetActorLocation(), Died));
		}
		TestTrue(FString::Printf(TEXT("it leaves the dead body (%.0f cm from it)"), Nearest), Nearest < 80.0);
		// THE ONE ON THE NEXT STAYS 0.9 SECONDS, longer than the other two: it opens in a body nobody struck.
		Seen.Runs(1.2f);
		TestEqual(TEXT("and all three are gone soon"), Seen.With(EForm::Tear).Num(), 0);
	}
	return true;
}

// ---------------------------------------------------------------- Absent Cut

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookHoleTest, "Cataclysm.VoidDaggerLook.AbsentCutLeavesAHoleAndFromBehindOneTwiceAsWideWithAnEyeInIt")
{
	using namespace CataclysmVoidDaggerLookTest;
	float Wide[2] = {0.0f, 0.0f};
	for (const bool bBehind : {false, true})
	{
		FDaggerWorld Seen;
		FLastVoidFighter User(Seen.World, FVector::ZeroVector);
		FLastVoidCreature Struck(Seen.World, DaggerMetres(2.0, 0.0));
		FLastVoidCreature Beside(Seen.World, DaggerMetres(2.0, 1.5));
		Struck.Actor->SetActorRotation(FRotator(0.0, bBehind ? 0.0 : 180.0, 0.0));
		UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(FIts::HeavyRow);
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DaggerMetres(2.0, 0.0)));
		TestTrue(TEXT("set-up: it strikes"), Struck.Lost() > 0.0f);
		TestEqual(TEXT("ONE HOLE, on the one it stabs"), Seen.With(EForm::Tear).Num(), 1);
		TestEqual(TEXT("and it hangs on that one"), Seen.With(EForm::Tear, Struck.Actor).Num(), 1);
		Wide[bBehind ? 1 : 0] = Seen.WidestOf(EForm::Tear, Struck.Actor);
		TestEqual(TEXT("AN EYE IN IT FROM BEHIND ALONE"), Seen.With(EForm::Eye, Struck.Actor).Num(), bBehind ? 1 : 0);
		TestEqual(TEXT("control: no splintered one is cut without the enchantment"), Seen.Of(FIts::HeavyRow, EMoment::AlsoCut).Num(), 0);
		Seen.Runs(0.9f);
		TestEqual(TEXT("IT CLOSES"), Seen.With(EForm::Tear).Num() + Seen.With(EForm::Eye).Num(), 0);
	}
	TestTrue(TEXT("set-up: there is a hole"), Wide[0] > 10.0f);
	TestEqual(TEXT("TWICE AS WIDE from behind"), Wide[1], Wide[0] * 2.0f, 0.5f);
	return true;
}

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookAlsoCutTest, "Cataclysm.VoidDaggerLook.ATearOpensInEachSplinteredEnemyTheStabAlsoCutsAndInNobodyElse")
{
	using namespace CataclysmVoidDaggerLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FDaggerWorld Seen;
		FLastVoidFighter User(Seen.World, FVector::ZeroVector);
		FLastVoidCreature Struck(Seen.World, DaggerMetres(2.0, 0.0));
		FLastVoidCreature One(Seen.World, DaggerMetres(0.0, 4.0));
		FLastVoidCreature Two(Seen.World, DaggerMetres(-4.0, 0.0));
		FLastVoidCreature Clean(Seen.World, DaggerMetres(0.0, -4.0));
		for (const FLastVoidCreature* Each : {&One, &Two})
		{
			Each->System->AddLooseGameplayTag(UCataclysmDebuffs::VoidSplinterTag());
		}
		UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(FIts::HeavyRow);
		if (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, AlsoCuts), 3))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DaggerMetres(2.0, 0.0)));
		TestEqual(TEXT("set-up: whether they are cut"), One.Lost() > 0.0f && Two.Lost() > 0.0f, bWithTheRow);
		for (const FLastVoidCreature* Each : {&One, &Two})
		{
			TestEqual(TEXT("A TEAR IN EACH OF THEM, with the row"), Seen.With(EForm::Tear, Each->Actor).Num(), bWithTheRow ? 1 : 0);
		}
		TestEqual(TEXT("control: none in one without shards"), Seen.With(EForm::Tear, Clean.Actor).Num(), 0);
		TestEqual(TEXT("and the hole is where it always is"), Seen.With(EForm::Tear, Struck.Actor).Num(), 1);
		TestEqual(TEXT("slime is thrown from each as well"), Seen.Of(FIts::HeavyRow, EMoment::AlsoCut, /*bForms=*/false).Num(), bWithTheRow ? 2 : 0);
	}
	return true;
}

// ---------------------------------------------------------------- Under Its Skin

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookInsideTest, "Cataclysm.VoidDaggerLook.TheEnemyYouAreInSwellsAndMoreEyesOpenTheLongerYouStayUntilItsBackSplits")
{
	using namespace CataclysmVoidDaggerLookTest;
	TestEqual(TEXT("three eyes at once"), FIts::EyesAfter(0.0f), 3);
	TestTrue(TEXT("more after a second"), FIts::EyesAfter(1.0f) > 6 && FIts::EyesAfter(1.0f) < 9);
	TestEqual(TEXT("twelve after two"), FIts::EyesAfter(2.0f), 12);
	TestEqual(TEXT("and no more after four"), FIts::EyesAfter(4.0f), 12);

	FDaggerWorld Seen;
	const FDaggerPlayer Who(*this, Seen.World);
	const FVector HostAt = DaggerMetres(5.0, 0.0);
	FLastVoidCreature Host(Seen.World, HostAt);
	FLastVoidCreature Beside(Seen.World, HostAt + DaggerMetres(0.0, 3.0));
	UCataclysmMovementSkill* const Skill = Who.bStands && WearsABody(*this, *Host.Actor) ? Who.GrantRow<UCataclysmMovementSkill>(FIts::UltimateRow) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	TestTrue(TEXT("it is pressed"), Who.UseAt(Skill, HostAt) && Skill->InsideOf() == Host.Actor);
	TestTrue(TEXT("set-up: the character is out of sight"), Who.Player->IsHidden());
	const ACataclysmSlimeFigure* const Copy = Seen.The<ACataclysmSlimeFigure>();
	if (TestNotNull(TEXT("A COPY OF IT UNDER SLIME dives in"), Copy))
	{
		TestFalse(TEXT("which is seen"), Copy->IsHidden());
		TestFalse(TEXT("and stops nobody"), Copy->GetActorEnableCollision() && Copy->IsRootComponentCollisionRegistered());
	}
	const FName Swells(TEXT("VoidDaggerSwells"));
	TestTrue(TEXT("THE COAT lies on the enemy"), UCataclysmBodyLayers::Has(*Host.Actor->GetMesh(), Swells));
	TestFalse(TEXT("control: not on the one beside it"), Beside.Actor->GetMesh() && UCataclysmBodyLayers::Has(*Beside.Actor->GetMesh(), Swells));
	Seen.Runs(0.3f);
	TestEqual(TEXT("and the copy is gone after 0.3 seconds"), Seen.CountOf<ACataclysmSlimeFigure>(), 0);
	const ACataclysmSwollenEnemy* const Swollen = Seen.The<ACataclysmSwollenEnemy>();
	if (!TestNotNull(TEXT("set-up: it swells"), Swollen))
	{
		return false;
	}
	TestTrue(TEXT("it is the one somebody is inside of"), Swollen->InsideOf() == Host.Actor);
	const int32 Early = Swollen->EyesOpen();
	TestTrue(FString::Printf(TEXT("THREE EYES OR FOUR at first (%d)"), Early), Early == 3 || Early == 4);
	Seen.Runs(1.3f);
	const int32 Later = Swollen->EyesOpen();
	TestTrue(FString::Printf(TEXT("MORE, THE LONGER IT LASTS (%d)"), Later), Later >= 9);
	TestEqual(TEXT("each of them in the world"), Seen.With(EForm::Eye).Num(), Later);
	// IN ITS SKIN AND NOT IN THE AIR BESIDE IT (seen 2027-01-01): each goes with a bone, and is as near to the body's own shapes as the swelling can push its skin out.
	const USkeletalMeshComponent* const Its = Host.Actor->GetMesh();
	const double Most = 2.0 * Host.Actor->GetSimpleCollisionHalfHeight() * FIts::SwellsShare;
	TInlineComponentArray<USceneComponent*> Places(Swollen);
	Places.RemoveAll([Its](const USceneComponent* One) { return One->GetAttachParent() != Its; });
	TestEqual(TEXT("EACH HANGS ON THE BODY"), Places.Num(), Later);
	for (const USceneComponent* const One : Places)
	{
		TestFalse(TEXT("by a bone of it"), One->GetAttachSocketName().IsNone());
		FClosestPointOnPhysicsAsset Near;
		if (Its->GetPhysicsAsset() && Its->GetClosestPointOnPhysicsAsset(One->GetComponentLocation(), Near, /*bApproximate=*/false))
		{
			TestTrue(FString::Printf(TEXT("AND SITS IN ITS SKIN (%.1f cm off)"), Near.Distance), Near.Distance <= Most);
		}
	}
	TestEqual(TEXT("control: nobody steers it, so nothing says so"), Seen.Of(FIts::UltimateRow, EMoment::Steers).Num(), 0);

	LetGo(Skill);
	TestFalse(TEXT("set-up: the character is out"), Skill->IsInside());
	TestEqual(TEXT("ITS BACK SPLITS"), Seen.Of(FIts::UltimateRow, EMoment::ComesOutside).Num(), 1);
	TestEqual(TEXT("one tear as long as a back"), Seen.With(EForm::Tear).Num(), 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Bursts = Seen.Of(FIts::UltimateRow, EMoment::ComesOutside, /*bForms=*/false);
	if (TestEqual(TEXT("and slime flies to all sides"), Bursts.Num(), 1))
	{
		TestEqual(TEXT("as far as the blow strikes"), Bursts[0].DrawnCm, 600.0f, 1.0f);
	}
	TestEqual(TEXT("no eye stays open"), Seen.With(EForm::Eye).Num(), 0);
	TestEqual(TEXT("and it goes into nobody else without the enchantment"), Seen.CountOf<ACataclysmSwollenEnemy>(), 0);
	Seen.Runs(1.2f);
	TestFalse(TEXT("THE COAT IS OFF"), UCataclysmBodyLayers::Has(*Host.Actor->GetMesh(), Swells));
	TestEqual(TEXT("and nothing is left"), Seen.Everything(), 0);
	return true;
}

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookStepsOnTest, "Cataclysm.VoidDaggerLook.OutOfADeadEnemyTheSlimeShootsIntoTheNextWhichSwellsAtOnce")
{
	using namespace CataclysmVoidDaggerLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FDaggerWorld Seen;
		const FDaggerPlayer Who(*this, Seen.World);
		const FVector HostAt = DaggerMetres(5.0, 0.0);
		FLastVoidCreature Host(Seen.World, HostAt);
		FLastVoidCreature Next(Seen.World, HostAt + DaggerMetres(0.0, 4.0));
		UCataclysmMovementSkill* const Skill = Who.bStands && WearsABody(*this, *Host.Actor) && WearsABody(*this, *Next.Actor)
			? Who.GrantRow<UCataclysmMovementSkill>(FIts::UltimateRow) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill) || (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System, StepsOn), 3)))
		{
			return false;
		}
		Who.Fill(100.0f);
		TestTrue(TEXT("it is pressed"), Who.UseAt(Skill, HostAt) && Skill->InsideOf() == Host.Actor);
		Seen.Runs(0.5f);
		LeaveAPoint(Host);
		LetGo(Skill);
		TestTrue(TEXT("set-up: the first dies"), Host.IsDead());
		TestEqual(TEXT("its back splits all the same"), Seen.Of(FIts::UltimateRow, EMoment::ComesOutside).Num(), 1);
		const ACataclysmSwollenEnemy* const Swollen = Seen.The<ACataclysmSwollenEnemy>();
		TestEqual(TEXT("whether THE NEXT ONE SWELLS AT ONCE"), Swollen && Swollen->InsideOf() == Next.Actor, bWithTheRow);
		const TArray<FCataclysmSkillVisuals::FAsked> Slips = Seen.Of(FIts::UltimateRow, EMoment::GoesInside, /*bForms=*/false);
		if (!TestEqual(TEXT("slime flies in once, or once more"), Slips.Num(), bWithTheRow ? 2 : 1) || !bWithTheRow)
		{
			continue;
		}
		TestTrue(TEXT("OUT OF THE DEAD ONE"), FVector::Dist2D(Slips[1].At, HostAt) < 60.0 && FVector::Dist2D(Slips[1].Toward, Next.Actor->GetActorLocation()) < 60.0);
		TestEqual(TEXT("with no copy of the character: it is slime already"), Seen.CountOf<ACataclysmSlimeFigure>(), 0);
		// OUT OF THE SECOND, WHICH LIVES: it strikes nobody round it, and nothing flies farther than that body is wide.
		Seen.Runs(0.6f);
		const TArray<FCataclysmSkillVisuals::FAsked> Bursts = Seen.Of(FIts::UltimateRow, EMoment::ComesOutside, /*bForms=*/false);
		if (TestEqual(TEXT("and out of that one too"), Bursts.Num(), 2))
		{
			TestEqual(TEXT("the first as far as it strikes"), Bursts[0].DrawnCm, 600.0f, 1.0f);
			TestTrue(FString::Printf(TEXT("the second no farther than round the body (%.0f cm)"), Bursts[1].DrawnCm), Bursts[1].DrawnCm <= 150.0f);
		}
		Seen.Runs(1.2f);
		TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);
	}
	return true;
}

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookSteersTest, "Cataclysm.VoidDaggerLook.ASteeredEnemyWalksInJerksAndAllItsEyesLookWhereYouAimButABossDoesNot")
{
	using namespace CataclysmVoidDaggerLookTest;
	for (const bool bBoss : {false, true})
	{
		FDaggerWorld Seen;
		const FDaggerPlayer Who(*this, Seen.World);
		const FVector HostAt = DaggerMetres(5.0, 0.0);
		FLastVoidCreature Host(Seen.World, HostAt, bBoss ? ACataclysmEnemyCharacter::FirstBossRarityStep : 0, /*bKeepsItsBrain=*/true);
		UCataclysmMovementSkill* const Skill = Who.bStands && WearsABody(*this, *Host.Actor) ? Who.GrantRow<UCataclysmMovementSkill>(FIts::UltimateRow) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill) || !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System, Steers), 2))
		{
			return false;
		}
		Who.Fill(100.0f);
		USkeletalMeshComponent* const Skin = Host.Actor->GetMesh();
		const float Own = Skin->GlobalAnimRateScale;
		TestTrue(TEXT("it is pressed"), Who.UseAt(Skill, HostAt) && Skill->InsideOf() == Host.Actor);
		Who.Controller->PointCursorForTest(nullptr, HostAt + DaggerMetres(0.0, 6.0));
		Seen.Runs(0.6f);
		ACataclysmSwollenEnemy* const Swollen = Seen.The<ACataclysmSwollenEnemy>();
		if (!TestNotNull(TEXT("set-up: it swells"), Swollen))
		{
			return false;
		}
		TestEqual(TEXT("whether it is said that it is steered"), Seen.Of(FIts::UltimateRow, EMoment::Steers).Num() > 0, !bBoss);

		// EVERY EYE FROM ONE PLACE TO ANOTHER: turned as far as the two ways to look are apart.
		const FVector Here = HostAt + DaggerMetres(0.0, 6.0);
		const FVector There = HostAt + DaggerMetres(-6.0, 0.0);
		TArray<FQuat> Before;
		const TArray<ACataclysmModelLook*> Eyes = Seen.With(EForm::Eye);
		const auto Settle = [Swollen](const FVector& Aim)
		{
			for (int32 Frame = 0; Frame < 30; ++Frame)
			{
				Swollen->LooksAt(Aim);
				Swollen->Tick(0.05f);
			}
		};
		Settle(Here);
		for (const ACataclysmModelLook* Eye : Eyes)
		{
			Before.Add(Eye->GetActorQuat());
		}
		Settle(There);
		TestTrue(TEXT("set-up: eyes are open"), Eyes.Num() >= 3);
		for (int32 Index = 0; Index < Eyes.Num(); ++Index)
		{
			const FVector At = Eyes[Index]->GetActorLocation();
			const FQuat Turned = Eyes[Index]->GetActorQuat() * Before[Index].Inverse();
			const FQuat Asked = FCataclysmVoidForms::EyeLooks(*Seen.World, At, There) * FCataclysmVoidForms::EyeLooks(*Seen.World, At, Here).Inverse();
			TestTrue(FString::Printf(TEXT("EYE %d LOOKS WHERE THE CURSOR IS (%.1f degrees off)"), Index, FMath::RadiansToDegrees(Turned.AngularDistance(Asked))),
					 Turned.AngularDistance(Asked) < FMath::DegreesToRadians(4.0));
		}

		// AS IT WALKS: still, a start, and on slowly. Only how its steps play, and never a Boss.
		TSet<int32> Rates;
		for (int32 Frame = 0; Frame < 24; ++Frame)
		{
			CataclysmTestWorld::RunClock(Seen.World, 0.05f);
			Host.Actor->GetCharacterMovement()->Velocity = FVector(0.0, 300.0, 0.0);
			Swollen->LooksAt(Here);
			Swollen->Tick(0.05f);
			Rates.Add(FMath::RoundToInt32(100.0f * Skin->GlobalAnimRateScale / Own));
		}
		TestEqual(TEXT("IN JERKS: three speeds of its steps, or its own alone"), Rates.Num(), bBoss ? 1 : 3);
		TestTrue(TEXT("nearly still and much faster among them"), bBoss ? Rates.Contains(100) : Rates.Contains(5) && Rates.Contains(260));
		Host.Actor->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		Swollen->Tick(0.05f);
		TestEqual(TEXT("its own again as soon as it stands"), Skin->GlobalAnimRateScale, Own, 0.001f);
		Host.Actor->GetCharacterMovement()->Velocity = FVector(0.0, 300.0, 0.0);
		Swollen->LooksAt(Here);
		Swollen->Tick(0.05f);
		LetGo(Skill);
		TestFalse(TEXT("set-up: the character is out"), Skill->IsInside());
		TestEqual(TEXT("AND AS SOON AS THE SKILL ENDS"), Skin->GlobalAnimRateScale, Own, 0.001f);
	}
	return true;
}

// ---------------------------------------------------------------- Slip Out

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookSmearTest, "Cataclysm.VoidDaggerLook.SlipOutIsASmearThatCutsEachBackItPassesAndWithTheEnchantmentTakesInItsDead")
{
	using namespace CataclysmVoidDaggerLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FDaggerWorld Seen;
		FLastVoidFighter User(Seen.World, FVector::ZeroVector);
		FLastVoidCreature First(Seen.World, DaggerMetres(2.0, -1.0));
		FLastVoidCreature Second(Seen.World, DaggerMetres(3.0, 1.0));
		FLastVoidCreature Beyond(Seen.World, DaggerMetres(5.0, 6.0));
		UCataclysmMovementSkill* const Skill = User.GrantRow<UCataclysmMovementSkill>(FIts::MovementRow);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill) || !WearsABody(*this, *First.Actor)
			|| !TestTrue(TEXT("set-up: and it has clips for dying"), ACataclysmPlayerCharacter::LoadTheMannequinsDeathClips(First.Actor->DeathAnimations) > 0)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, Grows), 1)))
		{
			return false;
		}
		LeaveAPoint(First);
		LeaveAPoint(Second);
		const FVector Large = First.Actor->GetMesh()->GetRelativeScale3D();
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, DaggerMetres(9.0, 0.0)));
		TestEqual(TEXT("THE RUNNER IS A SMEAR"), Seen.CountOf<ACataclysmSmearRun>(), 1);
		TestEqual(TEXT("with slime left along its way"), Seen.Of(FIts::MovementRow, EMoment::Carried, /*bForms=*/false).Num(), 1);
		int32 Taken = 0;
		for (int32 Tenth = 1; Tenth <= 30 && Skill->IsActive(); ++Tenth)
		{
			User.Actor->SetActorLocation(DaggerMetres(1.5 * Tenth, 0.0));
			Seen.Runs(0.1f);
			const ACataclysmSmearRun* const Run = Seen.The<ACataclysmSmearRun>();
			Taken = Run ? FMath::Max(Taken, Run->Taken()) : Taken;
		}
		TestTrue(TEXT("set-up: both are dead"), First.IsDead() && Second.IsDead());
		TestEqual(TEXT("A CUT IN EACH BACK it passes"), Seen.Of(FIts::MovementRow, EMoment::Hit).Num(), 2);
		TestFalse(TEXT("control: none in one it does not pass"), Seen.Of(FIts::MovementRow, EMoment::Hit).ContainsByPredicate([&](const FCataclysmSkillVisuals::FAsked& One) { return One.Body.Get() == Beyond.Actor; }));
		TestEqual(TEXT("ITS DEAD ARE DRAWN INTO IT, with the enchantment"), Taken, bWithTheRow ? 2 : 0);
		TestEqual(TEXT("and it is longer from the first on, once"), Seen.Of(FIts::MovementRow, EMoment::Fed, /*bForms=*/false).Num(), bWithTheRow ? 1 : 0);
		TestFalse(TEXT("the run is over"), Skill->IsActive());
		TestEqual(TEXT("AND SO IS THE SMEAR"), Seen.CountOf<ACataclysmSmearRun>(), 0);
		Seen.Runs(1.5f);
		TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);
		if (IsValid(First.Actor))
		{
			TestEqual(TEXT("whether the dead one is out of sight"), First.Actor->IsHidden(), bWithTheRow);
			TestTrue(TEXT("its body is as large as it was"), First.Actor->GetMesh()->GetRelativeScale3D().Equals(Large, 0.001));
		}
	}
	return true;
}

// ---------------------------------------------------------------- Trade Places

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookDoorsTest, "Cataclysm.VoidDaggerLook.TradePlacesOpensTwoDoorsAtOnceAndWithTheEnchantmentASmallEyeWaitsOnTheEnemy")
{
	using namespace CataclysmVoidDaggerLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FDaggerWorld Seen;
		const FDaggerPlayer Who(*this, Seen.World);
		const FVector There = DaggerMetres(6.0, 0.0);
		FLastVoidCreature Partner(Seen.World, There);
		UCataclysmMovementSkill* const Skill = Who.bStands ? Who.GrantRow<UCataclysmMovementSkill>(FIts::SpecialRow) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill) || (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRowOn(*Who.System, TradesBack), 1)))
		{
			return false;
		}
		Who.Fill(100.0f);
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, There));
		TestTrue(TEXT("set-up: the two have changed places"), FVector::Dist2D(Who.Player->GetActorLocation(), There) < 50.0 && Partner.From(FVector::ZeroVector) < 50.0f);
		TestTrue(TEXT("set-up: and the blow is dealt in the same moment"), Partner.Lost() > 0.0f);
		const ACataclysmTwoDoors* const Doors = Seen.The<ACataclysmTwoDoors>();
		if (!TestNotNull(TEXT("TWO DOORS"), Doors))
		{
			return false;
		}
		TestEqual(TEXT("two tears, at the same moment"), Seen.With(EForm::Tear).Num(), 2);
		TestEqual(TEXT("one behind where the character stood"), static_cast<float>(Doors->DoorAt(0).X), -75.0f, 2.0f);
		TestEqual(TEXT("one behind where the enemy stood"), static_cast<float>(Doors->DoorAt(1).X), 675.0f, 50.0f);
		const ACataclysmSlimeFigure* const Copy = Seen.The<ACataclysmSlimeFigure>();
		if (TestNotNull(TEXT("A COPY STEPS BACKWARD"), Copy))
		{
			TestTrue(TEXT("from behind the old place"), Copy->GetActorLocation().X < -10.0 && Copy->GetActorLocation().X > -75.0);
			TestTrue(TEXT("and looks at the new one"), Copy->GetActorForwardVector().X > 0.99);
		}
		TestEqual(TEXT("A SMALL EYE ON THE ENEMY while it may be traded with again"), Seen.With(EForm::Eye, Partner.Actor).Num(), bWithTheRow ? 1 : 0);
		TestEqual(TEXT("control: nobody is set on it"), Seen.Of(FIts::SpecialRow, EMoment::SetsOnIt).Num(), 0);
		Seen.Runs(0.3f);
		TestEqual(TEXT("the copy is gone after 0.3 seconds"), Seen.CountOf<ACataclysmSlimeFigure>(), 0);
		Seen.Runs(0.5f);
		TestEqual(TEXT("and the doors after 0.8"), Seen.CountOf<ACataclysmTwoDoors>() + Seen.With(EForm::Tear).Num(), 0);
		if (!bWithTheRow)
		{
			continue;
		}
		Seen.Runs(0.6f);
		TestEqual(TEXT("the eye is still there"), Seen.With(EForm::Eye, Partner.Actor).Num(), 1);
		Who.PressAgain(Skill);
		TestTrue(TEXT("set-up: both are back"), Partner.From(There) < 50.0f);
		TestEqual(TEXT("THE TWO OPEN AGAIN"), Seen.CountOf<ACataclysmTwoDoors>(), 1);
		TestEqual(TEXT("and the eye is shut"), Seen.With(EForm::Eye, Partner.Actor).Num(), 0);
		Seen.Runs(1.0f);
		TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);
	}

	// AND ITS FOUR SECONDS, when nobody presses again.
	FDaggerWorld Seen;
	const FDaggerPlayer Who(*this, Seen.World);
	FLastVoidCreature Partner(Seen.World, DaggerMetres(6.0, 0.0));
	UCataclysmMovementSkill* const Skill = Who.bStands ? Who.GrantRow<UCataclysmMovementSkill>(FIts::SpecialRow) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	WearVoidRowOn(*Who.System, TradesBack);
	Who.Fill(100.0f);
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, DaggerMetres(6.0, 0.0)));
	Seen.Runs(3.7f);
	TestEqual(TEXT("3.7 seconds on the eye is there"), Seen.With(EForm::Eye, Partner.Actor).Num(), 1);
	Seen.Runs(0.5f);
	TestEqual(TEXT("and after 4.2 it is not"), Seen.With(EForm::Eye, Partner.Actor).Num(), 0);
	return true;
}

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookLargeEyeTest, "Cataclysm.VoidDaggerLook.ALargeEyeStandsOverTheEnemyTheOthersAreSetOnForThreeSeconds")
{
	using namespace CataclysmVoidDaggerLookTest;
	struct FTry
	{
		const TCHAR* What;
		bool bWithTheRow;
		bool bOthersAreNear;
	};
	for (const FTry& Each : {FTry{TEXT("with others near"), true, true}, FTry{TEXT("control: with nobody near"), true, false}, FTry{TEXT("control: without the row"), false, true}})
	{
		FDaggerWorld Seen;
		const FDaggerPlayer Who(*this, Seen.World);
		const FVector There = DaggerMetres(6.0, 0.0);
		FLastVoidCreature Partner(Seen.World, There);
		FLastVoidCreature Near(Seen.World, Each.bOthersAreNear ? DaggerMetres(0.0, 5.0) : DaggerMetres(0.0, 30.0));
		UCataclysmMovementSkill* const Skill = Who.bStands ? Who.GrantRow<UCataclysmMovementSkill>(FIts::SpecialRow) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill) || (Each.bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*Who.System, SetsOn), 2)))
		{
			return false;
		}
		Who.Fill(100.0f);
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, There));
		const bool bSeen = Each.bWithTheRow && Each.bOthersAreNear;
		const TArray<ACataclysmModelLook*> Eyes = Seen.With(EForm::Eye, Partner.Actor);
		TestEqual(FString::Printf(TEXT("%s: whether an eye opens over it"), Each.What), Eyes.Num(), bSeen ? 1 : 0);
		if (!bSeen || Eyes.IsEmpty())
		{
			continue;
		}
		const float High = 2.0f * Partner.Actor->GetSimpleCollisionHalfHeight();
		const float Wide = Seen.WidestOf(EForm::Eye, Partner.Actor);
		TestTrue(FString::Printf(TEXT("LARGE, and at most a third of its height (%.0f of %.0f)"), Wide, High), Wide > High * 0.2f && Wide <= High / 3.0f + 0.5f);
		const UInstancedStaticMeshComponent* const Drawn = Eyes[0]->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Eye));
		FTransform Stands;
		if (TestTrue(TEXT("set-up: it is drawn"), Drawn && Drawn->GetInstanceTransform(0, Stands, /*bWorldSpace=*/true)))
		{
			const double Head = Partner.Actor->GetActorLocation().Z + 0.5 * High;
			TestTrue(FString::Printf(TEXT("ITS LOWER EDGE IS NO LOWER THAN THE HEAD (%.0f above)"), Stands.GetLocation().Z - 0.5 * Wide - Head), Stands.GetLocation().Z - 0.5 * Wide >= Head - 1.0);
		}
		Seen.Runs(2.6f);
		TestEqual(TEXT("2.6 seconds on it is open"), Seen.With(EForm::Eye, Partner.Actor).Num(), 1);
		Seen.Runs(1.0f);
		TestEqual(TEXT("and after 3.6 it is gone"), Seen.Everything(), 0);
	}
	return true;
}

// ---------------------------------------------------------------- what holds for all of them

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookAllGoesTest, "Cataclysm.VoidDaggerLook.EverythingGoesWhenTheEnemyDiesWhenThePlayerDiesWhenTheDaggerIsTakenOffAndWithTheFloor")
{
	using namespace CataclysmVoidDaggerLookTest;
	enum class EEnd { TheEnemyDies, ThePlayerDies, TheDaggerIsOff, TheFloorIsLeft };
	struct FShown
	{
		const TCHAR* What;
		const TCHAR* Skill;
		const TCHAR* Row;
	};
	const FShown All[] = {
		{TEXT("a closed wound and the hollow dagger"), FIts::SupportRow, PassesOn}, {TEXT("inside an enemy"), FIts::UltimateRow, Steers},
		{TEXT("the small eye and the doors"), FIts::SpecialRow, TradesBack},		{TEXT("the large eye"), FIts::SpecialRow, SetsOn},
		{TEXT("the smear"), FIts::MovementRow, Grows},
	};
	const TPair<EEnd, const TCHAR*> Ends[] = {{EEnd::TheEnemyDies, TEXT("the enemy dies")}, {EEnd::ThePlayerDies, TEXT("the player dies")},
											  {EEnd::TheDaggerIsOff, TEXT("the dagger is taken off")}, {EEnd::TheFloorIsLeft, TEXT("the floor is left")}};
	for (const FShown& Each : All)
	{
		for (const TPair<EEnd, const TCHAR*>& End : Ends)
		{
			FDaggerWorld Seen;
			const FDaggerPlayer Who(*this, Seen.World);
			const FVector There = DaggerMetres(4.0, 0.0);
			FLastVoidCreature Enemy(Seen.World, There);
			FLastVoidCreature Near(Seen.World, DaggerMetres(0.0, 4.0));
			FCataclysmWeaponSkill Row;
			if (!Who.bStands || !WearsABody(*this, *Enemy.Actor)
				|| !TestTrue(TEXT("set-up: its row"), UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), FName(Each.Skill), Row)))
			{
				return false;
			}
			const bool bBuff = Each.Skill == FIts::SupportRow;
			UCataclysmSkillTemplate* const Skill =
				bBuff ? static_cast<UCataclysmSkillTemplate*>(Who.GrantRow<UCataclysmSelfBuffSkill>(Each.Skill)) : Who.GrantRow<UCataclysmMovementSkill>(Each.Skill);
			if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
			{
				return false;
			}
			if (!bBuff)
			{
				WearVoidRowOn(*Who.System, Each.Row);
			}
			Who.Fill(100.0f);
			const FString What = FString::Printf(TEXT("%s, %s"), Each.What, End.Value);
			TestTrue(FString::Printf(TEXT("%s: it is used"), *What), Who.UseAt(Skill, There));
			Who.Fill(100.0f);
			if (bBuff)
			{
				Who.Hit(Enemy);
			}
			Seen.Runs(0.1f);
			TestTrue(FString::Printf(TEXT("%s: set-up: something is there"), *What), Seen.Everything() > 0);
			switch (End.Key)
			{
			case EEnd::TheEnemyDies:
				Enemy.Set(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
				break;
			case EEnd::ThePlayerDies:
				Who.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
				break;
			case EEnd::TheDaggerIsOff:
				// AS THE GAME DOES: what the weapon granted goes with it.
				Who.System->ClearAbility(Skill->GetCurrentAbilitySpecHandle());
				Who.TakesTheDaggerOff();
				break;
			case EEnd::TheFloorIsLeft:
				UCataclysmFloorContents::ClearTheFloor(*Seen.World);
				break;
			}
			if (End.Key == EEnd::TheFloorIsLeft)
			{
				// AT ONCE, or it would stand at the entrance of the next floor.
				TestEqual(FString::Printf(TEXT("%s: NOTHING IS LEFT"), *What), Seen.Everything(), 0);
				TestFalse(FString::Printf(TEXT("%s: nor slime on the player"), *What), UCataclysmBodyLayers::Has(*Who.Player->GetMesh(), FName(TEXT("VoidDaggerSmear"))));
				continue;
			}
			// THE PLAYER'S OWN STAY when an enemy dies: the dagger is hollow for its eight seconds, and the run goes on. And what strikes has its moment.
			Seen.Runs(1.3f);
			const bool bHisOwn = End.Key == EEnd::TheEnemyDies && bBuff;
			if (bHisOwn)
			{
				TestEqual(FString::Printf(TEXT("%s: the dagger alone stays"), *What), Seen.CountOf<ACataclysmDaggerShown>(), 1);
				TestEqual(FString::Printf(TEXT("%s: and no wound"), *What), Seen.With(EForm::Tear).Num(), 0);
				continue;
			}
			TestEqual(FString::Printf(TEXT("%s: NOTHING IS LEFT"), *What), Seen.Everything(), 0);
			TestFalse(FString::Printf(TEXT("%s: nor a coat on the enemy"), *What),
					  IsValid(Enemy.Actor) && Enemy.Actor->GetMesh() && UCataclysmBodyLayers::Has(*Enemy.Actor->GetMesh(), FName(TEXT("VoidDaggerSwells"))));
			TestFalse(FString::Printf(TEXT("%s: nor anything on the dagger"), *What), Who.Blade() && UCataclysmBodyLayers::Has(*Who.Blade(), FName(TEXT("VoidDaggerOutline"))));
		}
	}
	return true;
}

CATACLYSM_VOID_DAGGER_LOOK_TEST(FCataclysmVoidDaggerLookAtMostTest, "Cataclysm.VoidDaggerLook.AtMostTwentyWoundsAreSeenAtOnceAndTheOldestGoesFirst")
{
	using namespace CataclysmVoidDaggerLookTest;
	FDaggerWorld Seen;
	const FDaggerPlayer Who(*this, Seen.World);
	UCataclysmSelfBuffSkill* const Skill = Who.bStands ? Who.GrantRow<UCataclysmSelfBuffSkill>(FIts::SupportRow) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	TArray<TUniquePtr<FLastVoidCreature>> Crowd;
	for (int32 Index = 0; Index < 25; ++Index)
	{
		Crowd.Add(MakeUnique<FLastVoidCreature>(Seen.World, DaggerMetres(3.0 + 1.5 * (Index % 5), 1.5 * (Index / 5))));
	}
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, DaggerMetres(3.0, 0.0)));
	Who.Fill(100.0f);
	for (const TUniquePtr<FLastVoidCreature>& One : Crowd)
	{
		Who.Hit(*One);
	}
	TestEqual(TEXT("set-up: each of them is wounded"), Seen.Of(FIts::SupportRow, EMoment::WoundShuts).Num(), 25);
	TestEqual(TEXT("TWENTY ARE SEEN"), Seen.With(EForm::Tear).Num(), FIts::MostOnEnemies);
	TestEqual(TEXT("not the first"), Seen.With(EForm::Tear, Crowd[0]->Actor).Num(), 0);
	TestEqual(TEXT("but the last"), Seen.With(EForm::Tear, Crowd.Last()->Actor).Num(), 1);
	return true;
}

#undef CATACLYSM_VOID_DAGGER_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
