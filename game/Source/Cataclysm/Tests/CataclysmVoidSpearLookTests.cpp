// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmEmptyHand.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "AbilitySystem/CataclysmVoidSpearLook.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/** WHAT THE VOID'S SPEAR SHOWS, 2027-01-01: its five skills and seven skill enchantments, each used as in play. Whether it looks right is judged in the film. */
namespace CataclysmVoidSpearLookTest
{
	using namespace CataclysmVoidLastSkillsTest;
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;
	using FIts = FCataclysmVoidSpearLook;

	const TCHAR* const DarkThrows = TEXT("Positive_While_Long_Dark_lasts_each_hit_on_an_enemy_with");
	const TCHAR* const ComesBack = TEXT("Positive_Lance_of_Nothing_turns_at_its_end_and_comes_back");
	const TCHAR* const FromTheAxis = TEXT("Positive_While_your_Axis_stands_each_Lance_of_Nothing_al");
	const TCHAR* const PulledBack = TEXT("Positive_Use_Axis_again_while_the_spear_stands_to_pull_it");
	const TCHAR* const ToTheArrival = TEXT("Positive_Vanishing_Point_drags_the_enemies_it_strikes_to");
	const TCHAR* const FliesOn = TEXT("Positive_When_the_enemy_Anchor_holds_dies_the_spear_flie");
	const TCHAR* const TheFarthest = TEXT("Positive_Anchor_takes_hold_of_the_farthest_enemy_within_1");

	FVector SpearMetres(double X, double Y) { return FVector(X * 100.0, Y * 100.0, 0.0); }

	/** A world in which the spear's own looks are made and everything else is only noted. */
	struct FSpearWorld
	{
		FSpearWorld()
			: World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
			, Answer(true)
			, NeverCrits(100.0f)
		{
			Answer.InPlaceOfTheOtherLooks.Add(&FIts::Look);
		}
		~FSpearWorld() { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

		TArray<FCataclysmSkillVisuals::FAsked> Of(const TCHAR* Skill, EMoment Moment, bool bForms = true) const
		{
			return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
			{ return One.SkillRow == FName(Skill) && One.Moment == Moment && (One.Path == nullptr) == bForms; });
		}

		/** The clock, whatever flies, and what these looks do in every frame: no test world ticks its actors. */
		void Runs(float Seconds) const
		{
			constexpr float Step = 0.025f;
			for (float Left = Seconds; Left > 0.001f; Left -= Step)
			{
				CataclysmTestWorld::RunClock(World, Step, Step);
				TArray<ACataclysmProjectile*> InTheAir;
				for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
				{
					InTheAir.Add(*It);
				}
				for (ACataclysmProjectile* const Shot : InTheAir)
				{
					if (IsValid(Shot) && !Shot->IsActorBeingDestroyed() && !Shot->bFinished)
					{
						Shot->Step(Step);
					}
				}
				TArray<ACataclysmDaggerShown*> Shown;
				for (TActorIterator<ACataclysmDaggerShown> It(World); It; ++It)
				{
					Shown.Add(*It);
				}
				for (ACataclysmDaggerShown* const One : Shown)
				{
					if (IsValid(One) && !One->IsActorBeingDestroyed())
					{
						One->Tick(Step);
					}
				}
			}
		}

		template <typename Kind>
		TArray<Kind*> All() const
		{
			TArray<Kind*> Found;
			for (TActorIterator<Kind> It(World); It; ++It)
			{
				if (!It->IsActorBeingDestroyed() && !It->IsEnding())
				{
					Found.Add(*It);
				}
			}
			return Found;
		}
		template <typename Kind>
		Kind* The() const
		{
			const TArray<Kind*> Found = All<Kind>();
			return Found.Num() == 1 ? Found[0] : nullptr;
		}
		template <typename Kind>
		int32 CountOf() const
		{
			return All<Kind>().Num();
		}

		/** The looks with this form in them that are not on their way out, on this body alone or anywhere. */
		TArray<ACataclysmModelLook*> With(EForm Form, const AActor* On = nullptr) const
		{
			return All<ACataclysmModelLook>().FilterByPredicate([&](const ACataclysmModelLook* One)
			{ return One->CountOf(FCataclysmVoidForms::ModelOf(Form)) > 0 && (!On || One->GetAttachParentActor() == On); });
		}
		/** How many of a form stand there, in all looks together. */
		int32 Pieces(EForm Form) const
		{
			int32 Sum = 0;
			for (const ACataclysmModelLook* const One : With(Form))
			{
				Sum += One->CountOf(FCataclysmVoidForms::ModelOf(Form));
			}
			return Sum;
		}
		/** The widest of a form that stands there. */
		float WidestOf(EForm Form, const AActor* On = nullptr) const
		{
			float Widest = 0.0f;
			for (const ACataclysmModelLook* const One : With(Form, On))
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
		/** Where each bundle of threads that is there ends. */
		TArray<FVector> ThreadsEndAt() const
		{
			TArray<FVector> Ends;
			for (const ACataclysmModelLook* const One : With(EForm::Threads))
			{
				const UInstancedStaticMeshComponent* const Drawn = One->DrawnWith(FCataclysmVoidForms::ModelOf(EForm::Threads));
				for (int32 Index = 0; Drawn && Index < Drawn->GetInstanceCount(); ++Index)
				{
					FTransform Its;
					Drawn->GetInstanceTransform(Index, Its, /*bWorldSpace=*/true);
					// ITS LENGTH is the fourth number it is told, its size the fifth (`WidestOf`).
					Ends.Add(Its.GetLocation() + Its.GetUnitAxis(EAxis::X) * Drawn->PerInstanceSMCustomData[Index * Drawn->NumCustomDataFloats + 3]);
				}
			}
			return Ends;
		}
		/** Everything of these looks that is there and is not closing. */
		int32 Everything() const { return CountOf<ACataclysmDaggerShown>() + CountOf<ACataclysmModelLook>(); }

		UWorld* World;
		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		const CataclysmTestWorld::FScopedCritRoll NeverCrits;
	};

	/** With a body, which an outline is laid on and a copy is made of. */
	bool WearsABody(FAutomationTestBase& Test, const ACharacter& Who)
	{
		return Test.TestTrue(TEXT("set-up: it wears the Mannequin's body"),
							 ACataclysmPlayerCharacter::WearTheMannequinsBody(Who.GetMesh(), Who.GetSimpleCollisionHalfHeight()));
	}

	/** A player with a spear of the Void in the hands, a body, and full pools. */
	struct FSpearPlayer : FStandPlayer
	{
		FSpearPlayer(FAutomationTestBase& Test, UWorld* World)
			: FStandPlayer(World)
		{
			if (!IsReady() || !WearsABody(Test, *Player))
			{
				return;
			}
			FCataclysmItem Held, Off, AlsoOff;
			Held.Base = FName(TEXT("Weapon_Spear"));
			Held.DamageTypes = {FName(TEXT("Void"))};
			Player->GetEquipment()->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Player->GetEquipment()->RefreshAttributes(System);
			Player->RefreshWeaponMeshes();
			Fill(1000.0f);
			bStands = Test.TestNotNull(TEXT("set-up: the spear is in the hand"), FCataclysmSkillBodies::WeaponInTheHand(*Player, FName(FIts::HeavyRow)));
		}

		/** The skill, with this enchantment worn or none. Null, and the test fails, when either is not to be had. */
		template <typename T>
		T* Learns(FAutomationTestBase& Test, const TCHAR* Skill, const TCHAR* Worn = nullptr) const
		{
			T* const Made = bStands ? GrantRow<T>(Skill) : nullptr;
			if (!Test.TestNotNull(FString::Printf(TEXT("set-up: %s is granted"), Skill), Made) || (Worn && !Test.TestTrue(TEXT("set-up: the row gives its lines"), WearVoidRowOn(*System, Worn) > 0)))
			{
				return nullptr;
			}
			Fill(100.0f);
			return Made;
		}
		bool bStands = false;
	};

	void Kill(const FLastVoidCreature& Who, AActor* By) { UCataclysmSkillEffects::ApplyDirectDamage(By, Who.Actor, 1.0e7f); }
}

#define CATACLYSM_VOID_SPEAR_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

// ---------------------------------------------------------------- Long Dark

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookDarkTest, "Cataclysm.VoidSpearLook.LongDarkGoesWithThePlayerAndOnlyEnemiesBeyondFiveMetresAreOutlined")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	FLastVoidCreature Near(Seen.World, SpearMetres(4.9, 0.0));
	FLastVoidCreature Far(Seen.World, SpearMetres(0.0, 5.3));
	UCataclysmSelfBuffSkill* const Skill = Who.Learns<UCataclysmSelfBuffSkill>(*this, FIts::SupportRow);
	if (!Skill || !WearsABody(*this, *Near.Actor) || !WearsABody(*this, *Far.Actor))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, SpearMetres(3.0, 0.0)));
	const ACataclysmLongDark* const Dark = Seen.The<ACataclysmLongDark>();
	if (!TestNotNull(TEXT("THE DARK LIES ROUND THE PLAYER"), Dark))
	{
		return false;
	}
	TestTrue(TEXT("painted on the floor"), Dark->GetDark()->IsVisible() && Dark->GetDark()->GetDecalMaterial());
	TestEqual(TEXT("thirty meters to every side"), static_cast<float>(Dark->GetDark()->DecalSize.Y), FIts::DarkHalfCm);
	TestTrue(TEXT("UNDER EVERY OTHER MARK"), Dark->GetDark()->SortOrder < -10);
	TestTrue(TEXT("AN ENEMY BEYOND FIVE METERS IS OUTLINED"), ACataclysmLongDark::IsOutlined(*Far.Actor));
	TestFalse(TEXT("and one within is not"), ACataclysmLongDark::IsOutlined(*Near.Actor));

	// IT GOES WITH THE PLAYER AND DOES NOT TURN WITH HIM.
	const FQuat Lay = Dark->GetDark()->GetComponentQuat();
	Who.Player->SetActorLocationAndRotation(Who.Player->GetActorLocation() + SpearMetres(0.0, 2.0), FRotator(0.0, 130.0, 0.0));
	Seen.Runs(0.25f);
	TestTrue(TEXT("IT IS WHERE THE PLAYER IS"), FVector::Dist2D(Dark->GetDark()->GetComponentLocation(), Who.Player->GetActorLocation()) < 1.0);
	TestTrue(TEXT("AND LIES AS IT LAY"), Dark->GetDark()->GetComponentQuat().Equals(Lay, 1.0e-4));
	TestFalse(TEXT("the one that is within by now has lost its outline"), ACataclysmLongDark::IsOutlined(*Far.Actor));
	TestTrue(TEXT("and the other has one"), ACataclysmLongDark::IsOutlined(*Near.Actor));
	Seen.Runs(7.3f);
	TestEqual(TEXT("7.5 seconds on it is there"), Seen.CountOf<ACataclysmLongDark>(), 1);
	Seen.Runs(1.2f);
	TestEqual(TEXT("AND GONE AFTER EIGHT"), Seen.Everything(), 0);
	TestFalse(TEXT("with every outline"), ACataclysmLongDark::IsOutlined(*Near.Actor) || ACataclysmLongDark::IsOutlined(*Far.Actor));
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookDarkCrowdTest, "Cataclysm.VoidSpearLook.OfACrowdInLongDarkTheTwelveNearestToItsLineAreOutlined")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	UCataclysmSelfBuffSkill* const Skill = Who.Learns<UCataclysmSelfBuffSkill>(*this, FIts::SupportRow);
	if (!Skill)
	{
		return false;
	}
	// SIXTEEN, each thirty centimeters farther away than the one before, all round.
	TArray<TUniquePtr<FLastVoidCreature>> Crowd;
	for (int32 Index = 0; Index < 16; ++Index)
	{
		const double Turned = UE_TWO_PI * Index / 16.0, Away = 6.0 + 0.3 * Index;
		Crowd.Add(MakeUnique<FLastVoidCreature>(Seen.World, SpearMetres(Away * FMath::Cos(Turned), Away * FMath::Sin(Turned))));
		if (!WearsABody(*this, *Crowd.Last()->Actor))
		{
			return false;
		}
	}
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, SpearMetres(3.0, 0.0)));
	for (int32 Index = 0; Index < Crowd.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("THE TWELVE NEAREST TO THE LINE AND NO MORE: number %d"), Index + 1), ACataclysmLongDark::IsOutlined(*Crowd[Index]->Actor), Index < FIts::MostOnEnemies);
	}
	// ONE THAT HAS IT KEEPS IT while another is not a whole meter nearer.
	Crowd[12]->Actor->SetActorLocation(Crowd[12]->Actor->GetActorLocation() * (8.9 / 9.6));
	Seen.Runs(0.15f);
	TestTrue(TEXT("it does not go over for half a meter"), ACataclysmLongDark::IsOutlined(*Crowd[11]->Actor) && !ACataclysmLongDark::IsOutlined(*Crowd[12]->Actor));
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookDarkThrowsTest, "Cataclysm.VoidSpearLook.WithTheEnchantmentArmsOutOfAStainFlingTheEnemyAndWithoutItNothingDoes")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		FLastVoidCreature Struck(Seen.World, SpearMetres(2.0, 0.0));
		UCataclysmSelfBuffSkill* const Skill = Who.Learns<UCataclysmSelfBuffSkill>(*this, FIts::SupportRow, bWithTheRow ? DarkThrows : nullptr);
		if (!Skill)
		{
			return false;
		}
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, SpearMetres(3.0, 0.0)));
		TestEqual(TEXT("control: nobody is flung before a hit"), Seen.Of(FIts::SupportRow, EMoment::ThrownOut).Num(), 0);
		// ONCE MORE, because a player's buff has everything that is worn counted anew as it begins, and this row stands on no piece of gear.
		TestTrue(TEXT("set-up: the row is still worn"), !bWithTheRow || WearVoidRowOn(*Who.System, DarkThrows) > 0);
		const FVector Stood = Struck.Actor->GetActorLocation();
		Skill->NoteBlowLanded(Struck.Actor, Stood, /*bFromBehind=*/false, /*bCritical=*/false);
		TestEqual(TEXT("set-up: whether it is thrown"), Struck.From(Stood) > 100.0f, bWithTheRow);
		TestEqual(TEXT("THE DARK FLINGS IT"), Seen.Of(FIts::SupportRow, EMoment::ThrownOut).Num(), bWithTheRow ? 1 : 0);
		TestEqual(TEXT("three small arms"), Seen.Pieces(EForm::Arm), bWithTheRow ? 3 : 0);
		const TArray<ACataclysmModelLook*> Stains = Seen.With(EForm::Hole);
		TestEqual(TEXT("out of one stain"), Stains.Num(), bWithTheRow ? 1 : 0);
		Seen.Runs(1.4f);
		TestEqual(TEXT("and both are gone soon"), Seen.Pieces(EForm::Arm) + Seen.Pieces(EForm::Hole), 0);
	}
	return true;
}

// ---------------------------------------------------------------- Lance of Nothing

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookLanceTest, "Cataclysm.VoidSpearLook.TheTearRunsAheadWithTheShotAndOpensWiderAtEachEnemyItPasses")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	FLastVoidCreature First(Seen.World, SpearMetres(4.0, 0.0));
	FLastVoidCreature Second(Seen.World, SpearMetres(9.0, 0.0));
	FLastVoidCreature Beside(Seen.World, SpearMetres(6.0, 4.0));
	UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::HeavyRow);
	if (!Skill)
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, SpearMetres(14.0, 0.0)));
	Seen.Runs(0.1f);
	const ACataclysmLanceTear* const Tear = Seen.The<ACataclysmLanceTear>();
	if (!TestNotNull(TEXT("ONE TEAR"), Tear))
	{
		return false;
	}
	const double Early = Tear->LongCm();
	TestTrue(FString::Printf(TEXT("as long as the shot has come (%.0f cm)"), Early), Early > 100.0 && Early < 450.0);
	TestFalse(TEXT("on its way out"), Tear->IsTheWayBack());
	Seen.Runs(0.1f);
	TestTrue(FString::Printf(TEXT("IT RUNS ON (%.0f cm)"), Tear->LongCm()), Tear->LongCm() > Early + 150.0);
	TestTrue(TEXT("set-up: the first is struck"), First.Lost() > 0.0f);
	TestEqual(TEXT("IT OPENS IN THE ONE IT PASSED"), Seen.With(EForm::Tear, First.Actor).Num(), 1);
	TestTrue(TEXT("wider than it is itself"), Seen.WidestOf(EForm::Tear, First.Actor) > FIts::LanceWideCm * 1.25f);
	TestEqual(TEXT("not in the next yet"), Seen.With(EForm::Tear, Second.Actor).Num(), 0);
	Seen.Runs(0.2f);
	TestEqual(TEXT("then in that one"), Seen.With(EForm::Tear, Second.Actor).Num(), 1);
	TestEqual(TEXT("control: never in one beside its way"), Seen.With(EForm::Tear, Beside.Actor).Num(), 0);
	TestEqual(TEXT("and it does not come back without the enchantment"), Seen.Of(FIts::HeavyRow, EMoment::FlightBack).Num(), 0);
	Seen.Runs(0.55f);
	TestEqual(TEXT("ALL OF IT IS SHUT 0.95 seconds after the press"), Seen.Everything(), 0);
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookLanceMostTest, "Cataclysm.VoidSpearLook.AtMostTwelveOfTheWiderTearsAreOpenAtOnce")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	FLastVoidFighter User(Seen.World, FVector::ZeroVector);
	TArray<TUniquePtr<FLastVoidCreature>> Row;
	for (int32 Index = 0; Index < 15; ++Index)
	{
		Row.Add(MakeUnique<FLastVoidCreature>(Seen.World, SpearMetres(2.0 + 0.75 * Index, 0.0)));
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(User.GrantRow<UCataclysmProjectileSkill>(FIts::HeavyRow), SpearMetres(14.0, 0.0)));
	LastVoidFlyEveryShot(Seen.World);
	TestTrue(TEXT("set-up: all fifteen are struck"), Row[0]->Lost() > 0.0f && Row[12]->Lost() > 0.0f && Row.Last()->Lost() > 0.0f);
	TestEqual(TEXT("THE FIRST TWELVE ASK FOR A LOOK, and no more while theirs are open"), Seen.Of(FIts::HeavyRow, EMoment::Hit).Num(), FIts::MostOnEnemies);
	TestEqual(TEXT("in the first"), Seen.With(EForm::Tear, Row[0]->Actor).Num(), 1);
	TestEqual(TEXT("and not in the last"), Seen.With(EForm::Tear, Row.Last()->Actor).Num(), 0);
	int32 Open = 0;
	for (const TUniquePtr<FLastVoidCreature>& One : Row)
	{
		Open += Seen.With(EForm::Tear, One->Actor).Num();
	}
	TestEqual(TEXT("TWELVE ARE OPEN"), Open, FIts::MostOnEnemies);
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookLanceReturnsTest, "Cataclysm.VoidSpearLook.WithTheEnchantmentTheTearTurnsOverAndRunsBackOpeningAtEveryEnemyAgain")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	FLastVoidCreature Struck(Seen.World, SpearMetres(8.0, 0.0));
	UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::HeavyRow, ComesBack);
	if (!Skill)
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAt(Skill, SpearMetres(14.0, 0.0)));
	Seen.Runs(0.45f);
	TestEqual(TEXT("control: it has not turned yet"), Seen.Of(FIts::HeavyRow, EMoment::FlightBack).Num(), 0);
	TestEqual(TEXT("set-up: it has struck once"), Seen.Of(FIts::HeavyRow, EMoment::Hit).Num(), 1);
	Seen.Runs(0.2f);
	TestEqual(TEXT("THEN IT TURNS"), Seen.Of(FIts::HeavyRow, EMoment::FlightBack).Num(), 1);
	const ACataclysmLanceTear* const Back = Seen.The<ACataclysmLanceTear>();
	TestTrue(TEXT("and the tear that is there is the way back"), Back && Back->IsTheWayBack());
	Seen.Runs(0.3f);
	TestEqual(TEXT("IT OPENS IN THE SAME ENEMY AGAIN"), Seen.Of(FIts::HeavyRow, EMoment::Hit).Num(), 2);
	TestEqual(TEXT("a second wider tear"), Seen.With(EForm::Tear, Struck.Actor).Num(), 1);
	Seen.Runs(1.2f);
	TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookLanceFromTheAxisTest, "Cataclysm.VoidSpearLook.WithTheEnchantmentASecondTearRunsOutOfTheStandingSpearAtTheSameMoment")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		const FVector Spear = SpearMetres(0.0, 9.0);
		UCataclysmProjectileSkill* const Axis = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::UltimateRow);
		UCataclysmProjectileSkill* const Lance = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::HeavyRow, bWithTheRow ? FromTheAxis : nullptr);
		if (!Axis || !Lance)
		{
			return false;
		}
		TestTrue(TEXT("set-up: the Axis is thrown"), Who.UseAt(Axis, Spear));
		Seen.Runs(0.5f);
		TestEqual(TEXT("set-up: and stands"), Seen.CountOf<ACataclysmStandingAxis>(), 1);
		Who.Fill(100.0f);
		TestTrue(TEXT("the lance is used"), Who.UseAt(Lance, SpearMetres(12.0, 0.0)));
		TestEqual(TEXT("TWO TEARS BEGIN IN THE SAME MOMENT, one without the row"), Seen.CountOf<ACataclysmLanceTear>(), bWithTheRow ? 2 : 1);
		Seen.Runs(0.15f);
		int32 AtTheSpear = 0;
		for (const ACataclysmLanceTear* const Tear : Seen.All<ACataclysmLanceTear>())
		{
			AtTheSpear += FVector::Dist2D(Tear->GetActorLocation(), Spear) < 200.0 ? 1 : 0;
			TestTrue(FString::Printf(TEXT("each as long as its way (%.0f cm)"), Tear->LongCm()), Tear->LongCm() > 200.0);
		}
		TestEqual(TEXT("ONE OF THEM OUT OF THE STANDING SPEAR"), AtTheSpear, bWithTheRow ? 1 : 0);
	}
	return true;
}

// ---------------------------------------------------------------- Axis

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookAxisTest, "Cataclysm.VoidSpearLook.TheAxisStandsInFleshWithEyesItsFloorIsAsWideAsItsGroundAndThreadsHoldEverybody")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	const FVector Spear = SpearMetres(9.0, 0.0);
	FLastVoidCreature One(Seen.World, Spear + SpearMetres(0.0, 6.5));
	FLastVoidCreature Two(Seen.World, Spear + SpearMetres(4.0, -4.0));
	FLastVoidCreature Outside(Seen.World, Spear + SpearMetres(9.5, 0.0));
	UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::UltimateRow);
	if (!Skill)
	{
		return false;
	}
	TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, Spear));
	Seen.Runs(0.4f);
	const ACataclysmStandingAxis* const Axis = Seen.The<ACataclysmStandingAxis>();
	const ACataclysmGroundZone* const Ground = LastVoidOnlyZoneOf(Seen.World, Who.Player);
	if (!TestTrue(TEXT("IT STANDS"), Axis && Ground))
	{
		return false;
	}
	TestTrue(TEXT("where it was thrown"), FVector::Dist2D(Axis->GetActorLocation(), Spear) < 20.0);
	TestTrue(TEXT("with the spear itself"), Axis->GetShaft() && Axis->GetShaft()->GetStaticMesh() && !Axis->GetHooks());
	TestTrue(TEXT("its point in the floor"), Axis->PointNow().Z < Axis->GetActorLocation().Z - 10.0);
	TestTrue(TEXT("THE FLESH CLIMBS IT"), Axis->GetColumn() && Axis->GetColumn()->CountOf(FIts::ColumnModel) == 1);
	TestEqual(TEXT("THE FLOOR THAT TURNS IS AS WIDE AS THE GROUND THAT HURTS"), Seen.WidestOf(EForm::Cloth), Ground->RadiusCm * 2.0f, 1.0f);
	TestEqual(TEXT("THREADS FROM BOTH THAT ARE IN IT and not from the one outside"), Seen.Pieces(EForm::Threads), 2);
	TestTrue(TEXT("no other floor lies under it"), Ground->GetHurtingFloor() == nullptr);
	TestEqual(TEXT("nobody stands behind it"), Axis->GetSeeThrough(), 0.0f);
	TestTrue(TEXT("no eye has opened before the flesh is there"), Seen.Pieces(EForm::Eye) <= 1);
	Seen.Runs(0.8f);
	TestEqual(TEXT("FIVE EYES"), Seen.Pieces(EForm::Eye), 5);
	Seen.Runs(5.4f);
	TestEqual(TEXT("IT FALLS WITH ITS GROUND, after six seconds"), Seen.CountOf<ACataclysmStandingAxis>(), 0);
	TestNull(TEXT("set-up: which is gone"), LastVoidOnlyZoneOf(Seen.World, Who.Player));
	Seen.Runs(3.0f);
	TestEqual(TEXT("and nothing is left"), Seen.Everything(), 0);
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookAxisHidesNobodyTest, "Cataclysm.VoidSpearLook.TheColumnIsSeenThroughWhileAnEnemyStandsBehindItAndNotOtherwise")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bBehind : {true, false})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		const FVector Spear = SpearMetres(6.0, 0.0);
		const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*Seen.World);
		FLastVoidCreature One(Seen.World, Spear + Camera * (bBehind ? -190.0 : 190.0));
		UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::UltimateRow);
		if (!Skill)
		{
			return false;
		}
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, Spear));
		Seen.Runs(0.25f);
		const ACataclysmStandingAxis* const Axis = Seen.The<ACataclysmStandingAxis>();
		if (!TestNotNull(TEXT("it stands"), Axis))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("SEEN THROUGH ONLY WITH AN ENEMY BEHIND IT (%.2f)"), Axis->GetSeeThrough()), Axis->GetSeeThrough() > 0.4f, bBehind);
	}
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookAxisBackTest, "Cataclysm.VoidSpearLook.PulledBackTheSpearFliesToTheHandWithThreadsToEverybodyItDragsAndNoneToABoss")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		const FVector Spear = SpearMetres(10.0, 0.0);
		FLastVoidCreature Near(Seen.World, Spear + SpearMetres(0.0, 5.0));
		FLastVoidCreature Boss(Seen.World, Spear - SpearMetres(0.0, 5.0), ACataclysmEnemyCharacter::FirstBossRarityStep);
		UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::UltimateRow, bWithTheRow ? PulledBack : nullptr);
		if (!Skill)
		{
			return false;
		}
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, Spear));
		Seen.Runs(0.3f);
		TestEqual(TEXT("set-up: it stands"), Seen.CountOf<ACataclysmStandingAxis>(), 1);
		TestEqual(TEXT("control: nothing flies back by itself"), Seen.Of(FIts::UltimateRow, EMoment::Recalled).Num(), 0);
		// FROM HERE ON THE VOID'S SHARED LOOKS AS WELL: the threads on whoever is dragged are theirs.
		Seen.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
		Who.PressAgain(Skill);
		TestEqual(TEXT("IT IS PULLED OUT"), Seen.Of(FIts::UltimateRow, EMoment::Recalled).Num(), bWithTheRow ? 1 : 0);
		TestEqual(TEXT("and the column falls"), Seen.CountOf<ACataclysmStandingAxis>(), bWithTheRow ? 0 : 1);
		TestEqual(TEXT("THREADS FROM THE ONE IT DRAGS, and none from the boss"), Seen.Of(FIts::UltimateRow, EMoment::Dragged).Num(), bWithTheRow ? 1 : 0);
		if (!bWithTheRow)
		{
			continue;
		}
		const ACataclysmSpearOnItsWay* const Flies = Seen.The<ACataclysmSpearOnItsWay>();
		if (!TestTrue(TEXT("THE SPEAR IS ON ITS WAY TO THE HAND"), Flies && Flies->IsToTheHand()))
		{
			return false;
		}
		const double Before = FVector::Dist2D(Flies->PointNow(), Who.Player->GetActorLocation());
		Seen.Runs(0.15f);
		TestTrue(TEXT("nearer with every frame"), FVector::Dist2D(Flies->PointNow(), Who.Player->GetActorLocation()) < Before - 200.0);
		Seen.Runs(0.15f);
		TestEqual(TEXT("and in it after a fifth of a second"), Seen.CountOf<ACataclysmSpearOnItsWay>(), 0);
		Seen.Runs(3.5f);
		TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);
	}
	return true;
}

// ---------------------------------------------------------------- Vanishing Point

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookPointTest, "Cataclysm.VoidSpearLook.TheFigureShrinksToAPointThatAllThreadsRunIntoAndWithTheEnchantmentTheyRunToTheArrival")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {false, true})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		const FVector There = SpearMetres(9.0, 0.0);
		FLastVoidCreature One(Seen.World, SpearMetres(0.0, 3.5));
		FLastVoidCreature Two(Seen.World, SpearMetres(0.0, -3.5));
		UCataclysmMovementSkill* const Skill = Who.Learns<UCataclysmMovementSkill>(*this, FIts::MovementRow, bWithTheRow ? ToTheArrival : nullptr);
		if (!Skill)
		{
			return false;
		}
		const FVector Left = Who.Player->GetActorLocation();
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, There));
		TestTrue(TEXT("set-up: the character is there"), FVector::Dist2D(Who.Player->GetActorLocation(), There) < 50.0);
		const ACataclysmVioletPoint* const Shrinks = ACataclysmVioletPoint::Of(*Who.Player, /*bOpens=*/false);
		if (!TestTrue(TEXT("A COPY OF IT STAYS"), Shrinks && Shrinks->HasTheBody()))
		{
			return false;
		}
		TestTrue(TEXT("and shrinks where it stood"), FVector::Dist2D(Shrinks->PointAt(), Left) < 5.0);
		TestEqual(TEXT("THREADS FROM BOTH"), Seen.Pieces(EForm::Threads), 2);
		const ACataclysmVioletPoint* const Opens = ACataclysmVioletPoint::Of(*Who.Player, /*bOpens=*/true);
		TestEqual(TEXT("A POINT OPENS AT THE ARRIVAL with the row alone"), Opens != nullptr, bWithTheRow);
		TestTrue(TEXT("there"), !Opens || FVector::Dist2D(Opens->PointAt(), There) < 60.0);
		TestTrue(TEXT("THE BODY IS NOT SEEN YET"), static_cast<bool>(Who.Player->GetMesh()->bHiddenInGame));
		Seen.Runs(0.15f);
		TestFalse(TEXT("AND IS AFTER 0.15 SECONDS"), static_cast<bool>(Who.Player->GetMesh()->bHiddenInGame));
		Seen.Runs(0.15f);
		TestTrue(FString::Printf(TEXT("the copy is a point after 0.3 (%.2f of its size)"), Shrinks->GetActorScale3D().X), Shrinks->GetActorScale3D().X < 0.1);
		Seen.Runs(0.3f);
		TestEqual(TEXT("AND OUT AFTER 0.5"), Seen.CountOf<ACataclysmVioletPoint>(), 0);
		Seen.Runs(0.4f);
		TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);

		// A SECOND CAST BEFORE THE BODY IS SEEN AGAIN, and then the floor is left.
		TestTrue(TEXT("it is used twice at once"), Who.UseAimedAt(Skill, Left) && Who.UseAimedAt(Skill, There));
		TestEqual(TEXT("hidden once and not twice"), Seen.CountOf<ACataclysmNotYetThere>(), 1);
		Seen.Runs(0.15f);
		TestFalse(TEXT("SEEN AGAIN AFTER TWO"), static_cast<bool>(Who.Player->GetMesh()->bHiddenInGame));
		TestTrue(TEXT("once more"), Who.UseAimedAt(Skill, Left) && static_cast<bool>(Who.Player->GetMesh()->bHiddenInGame));
		UCataclysmFloorContents::ClearTheFloor(*Seen.World);
		TestFalse(TEXT("SEEN AGAIN WHEN THE FLOOR IS LEFT"), static_cast<bool>(Who.Player->GetMesh()->bHiddenInGame));
		TestEqual(TEXT("with nothing of it there"), Seen.Everything(), 0);
	}
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookNearTheArrivalTest, "Cataclysm.VoidSpearLook.AnEnemyThatAWallKeepsNearTheArrivalShowsTheEnchantmentOnlyWithTheEnchantment")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {false, true})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		const FVector There = SpearMetres(9.0, 0.0);
		FLastVoidCreature Near(Seen.World, SpearMetres(9.0, 4.0));
		// ON ITS WAY TO WHERE THE USER LEFT, and beside the way of the user.
		LastVoidWall(Seen.World, SpearMetres(7.6, 3.5), FVector(20.0, 200.0, 300.0));
		UCataclysmMovementSkill* const Skill = Who.Learns<UCataclysmMovementSkill>(*this, FIts::MovementRow, bWithTheRow ? ToTheArrival : nullptr);
		if (!Skill)
		{
			return false;
		}
		const FVector Left = Who.Player->GetActorLocation();
		TestTrue(TEXT("it is used"), Who.UseAt(Skill, There));
		const FVector Reached = Who.Player->GetActorLocation(), Ended = Near.Actor->GetActorLocation();
		TestTrue(TEXT("set-up: the character is there"), FVector::Dist2D(Reached, There) < 50.0);
		TestTrue(TEXT("set-up: IT ENDS NEARER TO THE ARRIVAL either way"), FVector::Dist2D(Ended, Reached) < FVector::Dist2D(Ended, Left));
		const TArray<FVector> Ends = Seen.ThreadsEndAt();
		if (!TestEqual(TEXT("set-up: it was dragged, with one bundle of threads"), Ends.Num(), 1))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("THE THREADS RUN %s (they end at %s)"), bWithTheRow ? TEXT("TO THE ARRIVAL") : TEXT("TO WHERE IT BEGAN"), *Ends[0].ToCompactString()),
				 FVector::Dist2D(Ends[0], bWithTheRow ? Reached : Left) < 30.0);
		TestEqual(TEXT("A POINT OPENS with the row alone"), ACataclysmVioletPoint::Of(*Who.Player, /*bOpens=*/true) != nullptr, bWithTheRow);
	}
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookWholePersonTest, "Cataclysm.VoidSpearLook.WhatShrinksAndWhatComesOutOfThePointIsTheWholePersonWithHeadHairAndGear")
{
	using namespace CataclysmVoidSpearLookTest;
	if (!CataclysmPlayerFigure::HasOwnBodies())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the copies of a body of our own were not looked at"));
		return true;
	}
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	UCataclysmMovementSkill* const Skill = Who.Learns<UCataclysmMovementSkill>(*this, FIts::MovementRow, ToTheArrival);
	if (!Skill)
	{
		return false;
	}
	CataclysmPlayerFigure::Dress(*Who.Player, *Who.Player->GetMesh(), FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true),
								 CataclysmPlayerFigure::WornOf(CataclysmPlayerFigure::WornBasesFrom(TEXT("Chest_Cuirass,Gloves_Gauntlets,Pants_Greaves,Boots_Sabatons"))));
	if (!TestTrue(TEXT("set-up: it is a body of our own"), CataclysmPlayerFigure::IsOurOwn(*Who.Player, *Who.Player->GetMesh())))
	{
		return false;
	}
	const int32 Whole = CataclysmPlayerFigure::Meshes(*Who.Player, *Who.Player->GetMesh()).Num();
	TestTrue(FString::Printf(TEXT("set-up: body, head and four pieces at least (%d)"), Whole), Whole >= 6);
	const auto IsWhole = [&](const TCHAR* When)
	{
		for (const bool bOpens : {false, true})
		{
			const ACataclysmVioletPoint* const Point = ACataclysmVioletPoint::Of(*Who.Player, bOpens);
			if (TestTrue(FString::Printf(TEXT("%s: a copy %s"), When, bOpens ? TEXT("comes out") : TEXT("shrinks")), Point && Point->GetCopy()))
			{
				TestEqual(FString::Printf(TEXT("%s: WITH EVERYTHING when it %s"), When, bOpens ? TEXT("comes out") : TEXT("shrinks")),
						  CataclysmPlayerFigure::Meshes(*Point, *Point->GetCopy()).Num(), Whole);
			}
		}
		TestTrue(FString::Printf(TEXT("%s: the body itself is hidden"), When), static_cast<bool>(Who.Player->GetMesh()->bHiddenInGame));
	};
	TestTrue(TEXT("it is used"), Who.UseAimedAt(Skill, SpearMetres(9.0, 0.0)));
	IsWhole(TEXT("once"));
	// AGAIN WHILE THE BODY IS STILL HIDDEN.
	TestTrue(TEXT("it is used again at once"), Who.UseAimedAt(Skill, FVector::ZeroVector));
	IsWhole(TEXT("twice"));
	Seen.Runs(0.15f);
	TestEqual(TEXT("AND THE BODY IS SEEN AGAIN, all of it"), CataclysmPlayerFigure::Meshes(*Who.Player, *Who.Player->GetMesh()).Num(), Whole);
	return true;
}

// ---------------------------------------------------------------- Anchor

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookAnchorTest, "Cataclysm.VoidSpearLook.TheHookedSpearSticksInTheFirstEnemyArmsWrapItAndThreadsDragTheOthers")
{
	using namespace CataclysmVoidSpearLookTest;
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	FLastVoidCreature First(Seen.World, SpearMetres(7.0, 0.0));
	FLastVoidCreature Beside(Seen.World, SpearMetres(7.0, 3.0));
	FLastVoidCreature Away(Seen.World, SpearMetres(7.0, -6.0));
	// THE THREADS on whoever is dragged are a row of the Void's shared looks.
	Seen.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
	UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::SpecialRow);
	if (!Skill)
	{
		return false;
	}
	TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, SpearMetres(7.0, 0.0)));
	Seen.Runs(0.1f);
	const ACataclysmHookedSpear* Spear = Seen.The<ACataclysmHookedSpear>();
	if (!TestTrue(TEXT("THE SPEAR FLIES, in nobody yet"), Spear && !Spear->InWhom()))
	{
		return false;
	}
	TestTrue(TEXT("WITH HOOKS"), Spear->GetHooks() && Spear->GetHooks()->GetStaticMesh() && Spear->GetHooks()->GetMaterial(0));
	TestTrue(TEXT("where the shot is"), Spear->PointNow().X > 100.0 && Spear->PointNow().X < 650.0);
	Seen.Runs(0.3f);
	TestTrue(TEXT("set-up: the first is held"), UCataclysmSkillEffects::IsPinned(First.Actor));
	Spear = Seen.The<ACataclysmHookedSpear>();
	TestTrue(TEXT("IT STICKS IN THE FIRST, one spear and not two"), Spear && Spear->InWhom() == First.Actor);
	TestEqual(TEXT("TWO ARMS ROUND IT and one over the shaft"), Seen.Pieces(EForm::Arm), 3);
	TestEqual(TEXT("THREADS DRAG THE ONE BESIDE IT and not the one farther away"), Seen.Of(FIts::SpecialRow, EMoment::Dragged).Num(), 1);
	TestEqual(TEXT("control: it flies on to nobody"), Seen.Of(FIts::SpecialRow, EMoment::TornFree).Num(), 0);
	Seen.Runs(1.5f);
	TestEqual(TEXT("it still sticks after 1.9 seconds"), Seen.CountOf<ACataclysmHookedSpear>(), 1);
	Seen.Runs(0.6f);
	TestEqual(TEXT("AND IS OUT when the two seconds are over"), Seen.CountOf<ACataclysmHookedSpear>() + Seen.Pieces(EForm::Arm), 0);
	Seen.Runs(0.6f);
	TestEqual(TEXT("nothing is left"), Seen.Everything(), 0);
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookSeveralAnchorsTest, "Cataclysm.VoidSpearLook.WithMoreProjectilesTheOtherSpearsFlyOnWhenOneSticksAndATrapsSpearLeavesTheHandFull")
{
	using namespace CataclysmVoidSpearLookTest;
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		FLastVoidCreature First(Seen.World, SpearMetres(10.0, 0.0));
		UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::SpecialRow);
		if (!Skill)
		{
			return false;
		}
		WearVoidRowsOn(*Who.System, {}, {{FName(UCataclysmProjectileSkill::ProjectileCountStat), 2.0f}});
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, SpearMetres(10.0, 0.0)));
		Seen.Runs(0.1f);
		TestEqual(TEXT("set-up: three fly"), Seen.CountOf<ACataclysmHookedSpear>(), 3);
		for (int32 Step = 0; Step < 20 && !UCataclysmSkillEffects::IsPinned(First.Actor); ++Step)
		{
			Seen.Runs(0.025f);
		}
		TestTrue(TEXT("set-up: the first is held"), UCataclysmSkillEffects::IsPinned(First.Actor));
		int32 InIt = 0, Flying = 0;
		for (const ACataclysmHookedSpear* const One : Seen.All<ACataclysmHookedSpear>())
		{
			InIt += One->InWhom() == First.Actor ? 1 : 0;
			Flying += One->InWhom() ? 0 : 1;
		}
		TestEqual(TEXT("one sticks in it"), InIt, 1);
		TestEqual(TEXT("AND THE OTHER TWO FLY ON"), Flying, 2);
	}
	FSpearWorld Seen;
	const FSpearPlayer Who(*this, Seen.World);
	FLastVoidCreature Caught(Seen.World, SpearMetres(6.0, 0.0));
	if (!Who.bStands)
	{
		return false;
	}
	const UStaticMeshComponent* const Held = FCataclysmSkillBodies::WeaponInTheHand(*Who.Player, FName(FIts::SpecialRow));
	const FGameplayTag Pin = UCataclysmSkillEffects::PinnedTag();
	for (const bool bFromATrap : {true, false})
	{
		TestTrue(TEXT("set-up: it is pinned"), UCataclysmSkillEffects::ApplyPin(Who.Player, Caught.Actor, 2.0f));
		FCataclysmSkillVisuals::BeginWound(*Who.Player, *Caught.Actor, FName(FIts::SpecialRow), FName(TEXT("Void")), SpearMetres(3.0, 0.0), MakeArrayView(&Pin, 1), EMoment::Pinned,
										   /*AtMostSeconds=*/0.0f, /*LaidSeconds=*/0.0f, bFromATrap);
		TestEqual(TEXT("set-up: a spear sticks in it"), Seen.CountOf<ACataclysmHookedSpear>(), 1);
		TestEqual(TEXT("A TRAP'S SPEAR IS NOT THE ONE IN THE HAND, and the user's own is"), FCataclysmEmptyHand::InTheAirFrom(*Held), bFromATrap ? 0 : 1);
	}
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookFliesOnTest, "Cataclysm.VoidSpearLook.OutOfADeadEnemyTheSpearFliesToTheNextAndItsArmsWrapThatOne")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		FLastVoidCreature First(Seen.World, SpearMetres(6.0, 0.0));
		FLastVoidCreature Next(Seen.World, SpearMetres(6.0, 6.0));
		UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::SpecialRow, bWithTheRow ? FliesOn : nullptr);
		if (!Skill)
		{
			return false;
		}
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, SpearMetres(6.0, 0.0)));
		Seen.Runs(0.5f);
		const ACataclysmHookedSpear* const Sticks = Seen.The<ACataclysmHookedSpear>();
		TestTrue(TEXT("set-up: it sticks in the first"), Sticks && Sticks->InWhom() == First.Actor);
		Kill(First, Who.Player);
		Seen.Runs(0.1f);
		TestEqual(TEXT("IT TEARS ITSELF OUT with the row"), Seen.Of(FIts::SpecialRow, EMoment::TornFree).Num(), bWithTheRow ? 1 : 0);
		int32 OnItsWay = 0, InTheNext = 0;
		for (const ACataclysmHookedSpear* const One : Seen.All<ACataclysmHookedSpear>())
		{
			OnItsWay += One->IsOnItsWayOn() ? 1 : 0;
			InTheNext += !One->IsOnItsWayOn() && One->InWhom() == Next.Actor && One->GetShaft()->IsVisible() ? 1 : 0;
		}
		TestEqual(TEXT("IT IS ON ITS WAY"), OnItsWay, bWithTheRow ? 1 : 0);
		TestEqual(TEXT("and not seen in the next before it is there"), InTheNext, 0);
		Seen.Runs(0.25f);
		const ACataclysmHookedSpear* const Holds = Seen.The<ACataclysmHookedSpear>();
		TestEqual(TEXT("THEN IT STICKS IN THE NEXT"), Holds && Holds->InWhom() == Next.Actor && !Holds->IsOnItsWayOn() && Holds->GetShaft()->IsVisible(), bWithTheRow);
		TestEqual(TEXT("with its arms"), Seen.Pieces(EForm::Arm), bWithTheRow ? 3 : 0);
		// THE ONE THAT TORE ITSELF OUT is gone half a second after that, and keeps the hand empty until then.
		Seen.Runs(0.25f);
		const UStaticMeshComponent* const InTheHand = FCataclysmSkillBodies::WeaponInTheHand(*Who.Player, FName(FIts::SpecialRow));
		TestTrue(TEXT("AND THE HAND IS FULL: it swings again by now"), InTheHand && FCataclysmEmptyHand::InTheAirFrom(*InTheHand) == 0);
		Seen.Runs(2.15f);
		TestEqual(TEXT("and out of it when that one's two seconds are over"), Seen.CountOf<ACataclysmHookedSpear>(), 0);
	}
	return true;
}

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookFarthestTest, "Cataclysm.VoidSpearLook.WithTheEnchantmentTheSpearPassesTheNearerOnesAndSticksInTheFarthest")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSpearWorld Seen;
		const FSpearPlayer Who(*this, Seen.World);
		FLastVoidCreature Nearest(Seen.World, SpearMetres(4.0, 0.0));
		FLastVoidCreature Farthest(Seen.World, SpearMetres(12.0, 0.0));
		UCataclysmProjectileSkill* const Skill = Who.Learns<UCataclysmProjectileSkill>(*this, FIts::SpecialRow, bWithTheRow ? TheFarthest : nullptr);
		if (!Skill)
		{
			return false;
		}
		TestTrue(TEXT("it is thrown"), Who.UseAt(Skill, SpearMetres(12.0, 0.0)));
		Seen.Runs(0.7f);
		const ACataclysmHookedSpear* const Spear = Seen.The<ACataclysmHookedSpear>();
		TestTrue(TEXT("IT STICKS IN THE FARTHEST, and in the first without the row"), Spear && Spear->InWhom() == (bWithTheRow ? Farthest.Actor : Nearest.Actor));
	}
	return true;
}

// ---------------------------------------------------------------- what ends all of it

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmVoidSpearLookAllGoesTest, "Cataclysm.VoidSpearLook.NothingOfTheSpearStaysWhenThePlayerDiesOrTheFloorIsLeft")
{
	using namespace CataclysmVoidSpearLookTest;
	for (const TCHAR* const Row : {FIts::SupportRow, FIts::HeavyRow, FIts::UltimateRow, FIts::MovementRow, FIts::SpecialRow})
	{
		for (const bool bDies : {true, false})
		{
			FSpearWorld Seen;
			const FSpearPlayer Who(*this, Seen.World);
			const FVector There = SpearMetres(6.0, 0.0);
			FLastVoidCreature Enemy(Seen.World, There);
			FLastVoidCreature Beside(Seen.World, There + SpearMetres(0.0, 2.5));
			if (!WearsABody(*this, *Enemy.Actor))
			{
				return false;
			}
			const FName Name(Row);
			UCataclysmSkillTemplate* const Skill = Name == FName(FIts::SupportRow) ? static_cast<UCataclysmSkillTemplate*>(Who.Learns<UCataclysmSelfBuffSkill>(*this, Row))
												   : Name == FName(FIts::MovementRow) ? static_cast<UCataclysmSkillTemplate*>(Who.Learns<UCataclysmMovementSkill>(*this, Row))
																					  : Who.Learns<UCataclysmProjectileSkill>(*this, Row);
			if (!Skill)
			{
				return false;
			}
			const FString What = FString::Printf(TEXT("%s, %s"), Row, bDies ? TEXT("the player dies") : TEXT("the floor is left"));
			TestTrue(What + TEXT(": it is used"), Who.UseAt(Skill, There));
			Seen.Runs(Name == FName(FIts::SpecialRow) ? 0.5f : 0.1f);
			TestTrue(What + TEXT(": set-up: something is there"), Seen.CountOf<ACataclysmDaggerShown>() > 0);
			if (bDies)
			{
				Who.System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
				Seen.Runs(0.6f);
				TestEqual(What + TEXT(": NOTHING OF ITS OWN IS LEFT"), Seen.CountOf<ACataclysmDaggerShown>(), 0);
			}
			else
			{
				// AT ONCE, or it would stand at the entrance of the next floor.
				UCataclysmFloorContents::ClearTheFloor(*Seen.World);
				TestEqual(What + TEXT(": NOTHING IS LEFT"), Seen.Everything(), 0);
			}
			TestFalse(What + TEXT(": nor an outline"), IsValid(Enemy.Actor) && ACataclysmLongDark::IsOutlined(*Enemy.Actor));
		}
	}
	return true;
}

// ---------------------------------------------------------------- what is painted on the floor

CATACLYSM_VOID_SPEAR_LOOK_TEST(FCataclysmNoBodyTakesDecalsTest, "Cataclysm.VoidSpearLook.NothingPaintedOnTheFloorIsPaintedOnACreatureASummonedOneOrThePlayerWithItsGear")
{
	using namespace CataclysmVoidSpearLookTest;
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const auto TakeNone = [this](const AActor* Who, const TCHAR* What)
	{
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s"), What), Who))
		{
			return;
		}
		TInlineComponentArray<UMeshComponent*> Parts(Who);
		TestTrue(FString::Printf(TEXT("set-up: %s has a body"), What), !Parts.IsEmpty());
		for (const UMeshComponent* const Part : Parts)
		{
			TestFalse(FString::Printf(TEXT("%s: %s TAKES NO DECAL"), What, *Part->GetName()), static_cast<bool>(Part->bReceivesDecals));
		}
	};
	const ACataclysmHellhoundCharacter* const Hound = World->SpawnActor<ACataclysmHellhoundCharacter>(FVector(1000.0, 0.0, 0.0), FRotator::ZeroRotator);
	const FSpearPlayer Who(*this, World);
	if (!Who.bStands)
	{
		return false;
	}
	const ACataclysmMinion* const Husk = ACataclysmMinion::Spawn(Who.Player, FVector(0.0, 500.0, 0.0), /*Lifetime=*/20.0f, /*bBurns=*/false);
	CataclysmPlayerFigure::Dress(*Who.Player, *Who.Player->GetMesh(), FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true),
								 CataclysmPlayerFigure::WornOf(CataclysmPlayerFigure::WornBasesFrom(TEXT("Head_Helm,Chest_Cuirass,Gloves_Gauntlets,Pants_Greaves,Boots_Sabatons"))));
	// WHAT A KIND HANGS ON ITSELF WHILE IT BEGINS is told one frame later.
	CataclysmTestWorld::RunClock(World, 0.1f);
	TakeNone(Hound, TEXT("a hellhound"));
	TakeNone(Husk, TEXT("a summoned husk"));
	TakeNone(Who.Player, TEXT("the player with its spear and its gear"));
	if (!CataclysmPlayerFigure::HasOwnBodies())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: a body of our own with gear on it was not checked"));
	}
	// CONTROL: a mesh nobody told anything takes them, or the floor's own pieces would not either.
	TestTrue(TEXT("control: a mesh takes them unless it is told not to"), static_cast<bool>(NewObject<UStaticMeshComponent>()->bReceivesDecals));
	return true;
}

#undef CATACLYSM_VOID_SPEAR_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
