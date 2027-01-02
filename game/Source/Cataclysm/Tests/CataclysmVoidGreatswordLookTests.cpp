// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBladeEyes.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "AbilitySystem/CataclysmVoidLooks.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Tests/CataclysmTestWorld.h"
#include "Tests/CataclysmVoidSkillFixture.h"

/**
 * WHAT THE FIVE SKILLS OF THE VOID'S GREATSWORD AND THEIR EIGHT SKILL ENCHANTMENTS SHOW, 2027-01-01: each used as in play, and with its row worn beside the same without.
 * Whether it looks right is judged in the film (`CataclysmVoidFilm.cpp`, Greatsword).
 */
namespace CataclysmVoidGreatswordLookTest
{
	using namespace CataclysmVoidLastSkillsTest;
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;
	const TCHAR* const SwordLight = TEXT("Void_Greatsword_Support");
	const TCHAR* const SwordErasure = TEXT("Void_Greatsword_Heavy");
	const TCHAR* const SwordCollapse = TEXT("Void_Greatsword_Ultimate");
	const TCHAR* const SwordFall = TEXT("Void_Greatsword_Movement");
	const TCHAR* const SwordStar = TEXT("Void_Greatsword_Special");

	FVector SwordMetres(double X, double Y) { return FVector(X * 100.0, Y * 100.0, 0.0); }

	/** What one form that stands in the world was told. */
	struct FSwordForm
	{
		float LateSeconds = 0.0f;
		float Seconds = 0.0f;
		float LengthCm = 0.0f;
		float SizeCm = 0.0f;
		float Bend = 0.0f;
	};

	/** A world in which the Void's forms and the eyes on a blade are made and everything else is only noted. */
	struct FSwordWorld
	{
		FSwordWorld()
			: World(CataclysmTestWorld::MakeWorldThatHasBegunPlay())
			, Answer(true)
			, NeverCrits(100.0f)
		{
			Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmVoidLooks::Look);
			Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmBladeEyes::Look);
		}
		~FSwordWorld() { World->DestroyWorld(/*bInformEngineOfWorld=*/false); }

		TArray<FCataclysmSkillVisuals::FAsked> Of(const TCHAR* Skill, EMoment Moment) const
		{
			return Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One) { return One.SkillRow == FName(Skill) && One.Moment == Moment; });
		}

		/** What draws one of this form, or null. */
		const UInstancedStaticMeshComponent* Drawn(EForm Form) const
		{
			for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
			{
				if (!It->IsActorBeingDestroyed() && It->CountOf(FCataclysmVoidForms::ModelOf(Form)) > 0)
				{
					return It->DrawnWith(FCataclysmVoidForms::ModelOf(Form));
				}
			}
			return nullptr;
		}

		/** Those of a form that stand in the world, and with `bAlsoEnding` those that are on their way out and still seen. */
		TArray<FSwordForm> Stand(EForm Form, bool bAlsoEnding = false) const
		{
			TArray<FSwordForm> All;
			for (TActorIterator<ACataclysmModelLook> It(World); It; ++It)
			{
				const int32 Its = It->IsActorBeingDestroyed() || (It->IsEnding() && !bAlsoEnding) ? 0 : It->CountOf(FCataclysmVoidForms::ModelOf(Form));
				const UInstancedStaticMeshComponent* const Drawn = Its > 0 ? It->DrawnWith(FCataclysmVoidForms::ModelOf(Form)) : nullptr;
				const int32 Each = Drawn ? Drawn->NumCustomDataFloats : 0;
				for (int32 Index = 0; Each > 5 && (Index + 1) * Each <= Drawn->PerInstanceSMCustomData.Num(); ++Index)
				{
					const float* const Told = &Drawn->PerInstanceSMCustomData[Index * Each];
					All.Add({Told[0], Told[1], Told[3], Told[4], Told[5]});
				}
			}
			return All;
		}

		UWorld* World;
		FCataclysmSkillVisuals::FScopedTestAnswer Answer;
		const CataclysmTestWorld::FScopedCritRoll NeverCrits;
	};

	/** A player with this greatsword in the hand, with health to spare. */
	struct FSwordHolder : FStandPlayer
	{
		explicit FSwordHolder(UWorld* World, const TCHAR* Base = TEXT("Weapon_Greatsword")) : FStandPlayer(World)
		{
			if (IsReady() && Player->GetEquipment())
			{
				TakesOff();
				FCataclysmItem Item, Removed, AlsoRemoved;
				Item.Base = FName(Base);
				Player->GetEquipment()->EquipInto(Item, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
				Player->RefreshWeaponMeshes();
				Ready();
			}
		}

		void TakesOff() const
		{
			FCataclysmItem Off;
			Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon1, Off);
			Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon2, Off);
			Player->RefreshWeaponMeshes();
		}

		/** Full pools, 100 weapon damage and much health. AFTER EVERY CHANGE OF WHAT IS WORN, which writes them again. */
		void Ready() const
		{
			Fill(/*Attack=*/100.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 100000.0f);
		}

		int32 Wears(const TCHAR* Row) const
		{
			const int32 Lines = WearVoidRowOn(*System, Row);
			Ready();
			return Lines;
		}

		UStaticMeshComponent* Weapon() const { return FCataclysmSkillBodies::WeaponInTheHand(*Player, FName(SwordLight)); }
	};

	/** Fly the star of `Who` until it bursts or hangs. */
	ACataclysmProjectile* SwordFliesItsStar(UWorld* World, const AActor* Who)
	{
		for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
		{
			if (It->GetOwner() != Who || It->IsActorBeingDestroyed())
			{
				continue;
			}
			for (int32 Frame = 0; Frame < 120 && !It->bFinished && !It->IsHanging(); ++Frame)
			{
				It->Step(1.0f / 60.0f);
			}
			return *It;
		}
		return nullptr;
	}

	/** Struck for 125, of which Swallowed Light stores 50: one hit's worth, and one pair of eyes. */
	void SwordIsStruck(const FSwordHolder& Who, const FLastVoidCreature& By, int32 Times)
	{
		By.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 125.0f);
		for (int32 Blow = 0; Blow < Times; ++Blow)
		{
			UCataclysmSkillEffects::ApplyHit(By.Actor, Who.Player, /*DamagePercent=*/100.0f);
		}
	}

	void SwordWalks(const FLastVoidCreature& Who, const FVector& To)
	{
		Who.Actor->SetActorLocation(FVector(To.X, To.Y, Who.Actor->GetActorLocation().Z));
	}
}

#define CATACLYSM_GREATSWORD_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordEyesOpenTest, "Cataclysm.VoidGreatswordLook.EyesOpenOnBothFlatsAsSwallowedLightStoresAndEachHitClosesOnePair")
{
	using namespace CataclysmVoidGreatswordLookTest;
	FSwordWorld Sword;
	const FSwordHolder Who(Sword.World);
	const FLastVoidCreature Strikes(Sword.World, SwordMetres(3.0, 0.0));
	UCataclysmSelfBuffSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmSelfBuffSkill>(SwordLight) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill) || !TestTrue(TEXT("set-up: a greatsword is in the hand"), Who.Weapon() && Who.Weapon()->GetStaticMesh()))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAimedAt(Skill, SwordMetres(3.0, 0.0)));
	const ACataclysmBladeEyes* const Eyes = ACataclysmBladeEyes::Of(*Who.Player, FName(SwordLight));
	if (!TestNotNull(TEXT("the blade has its eyes"), Eyes))
	{
		return false;
	}
	TestEqual(TEXT("NONE IS OPEN WHILE NOTHING IS STORED"), Eyes->OpenNow(), 0);
	TestEqual(TEXT("AND NONE IS SEEN THAT CLOSES AGAIN"), Sword.Stand(EForm::BladeEye, /*bAlsoEnding=*/true).Num(), 0);
	TestEqual(TEXT("AND NOTHING HANGS FROM THE BLADE"), Sword.Stand(EForm::Drips).Num(), 0);
	int32 Before = 0;
	for (int32 Blow = 1; Blow <= 6; ++Blow)
	{
		SwordIsStruck(Who, Strikes, /*Times=*/1);
		const int32 Wanted = FCataclysmBladeEyes::OpenFor(Skill->Stored / Skill->StoreCeiling());
		TestEqual(*FString::Printf(TEXT("blow %d: as many are open as the store has hits in it"), Blow), Eyes->OpenNow(), Wanted);
		TestTrue(TEXT("and never fewer for more"), Eyes->OpenNow() >= Before && (Blow > 1 || Eyes->OpenNow() > 0));
		TestEqual(TEXT("TWO AT EACH PLACE, one out of each flat"), Sword.Stand(EForm::BladeEye).Num(), 2 * Eyes->OpenNow());
		Before = Eyes->OpenNow();
	}
	TestEqual(TEXT("FOUR WHEN IT IS FULL"), Eyes->OpenNow(), FCataclysmBladeEyes::Most);
	for (int32 Left = FCataclysmBladeEyes::Most - 1; Left >= 0; --Left)
	{
		// A BLOW OF A SKILL OR OF THE ORDINARY ATTACK, as both say it when they land.
		UCataclysmSkillTemplate::NoteBlowLanded(Who.Player, Strikes.Actor, Strikes.Actor->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
		TestEqual(TEXT("EACH HIT CLOSES ONE"), Eyes->OpenNow(), Left);
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordEyePlacesTest, "Cataclysm.VoidGreatswordLook.EveryEyeSitsOnAFlatOfTheModelThatIsHeldWhicheverOfTheFiveItIs")
{
	using namespace CataclysmVoidGreatswordLookTest;
	FSwordWorld Sword;
	for (const TCHAR* const Base : {TEXT("Weapon_Greatsword"), TEXT("Weapon_Greatsword_Claymore"), TEXT("Weapon_Greatsword_Flamberge"), TEXT("Weapon_Greatsword_Executioners_Sword"),
									TEXT("Weapon_Greatsword_Zweihander")})
	{
		const FSwordHolder Who(Sword.World, Base);
		const UStaticMeshComponent* const Weapon = Who.IsReady() ? Who.Weapon() : nullptr;
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s is in the hand"), Base), Weapon && Weapon->GetStaticMesh()))
		{
			return false;
		}
		const FBox Box = Weapon->GetStaticMesh()->GetBoundingBox();
		const bool bThinIsX = Box.GetSize().X < Box.GetSize().Y;
		TArray<double> Shares;
		Shares.Append(FCataclysmBladeEyes::Along, FCataclysmBladeEyes::Most);
		Shares.Add(FCataclysmBladeEyes::LargeAlong);
		for (const double Share : Shares)
		{
			const FCataclysmBladeEyes::FPlace One = FCataclysmBladeEyes::PlaceOn(*Weapon, Share, /*bOtherFlat=*/false);
			const FCataclysmBladeEyes::FPlace Other = FCataclysmBladeEyes::PlaceOn(*Weapon, Share, /*bOtherFlat=*/true);
			const FTransform& Held = Weapon->GetComponentTransform();
			const FVector At = Held.InverseTransformPosition(One.At);
			const FVector Out = Held.InverseTransformVectorNoScale(One.Out);
			TestTrue(*FString::Printf(TEXT("%s: ON THE BLADE and not beyond its point or under the hand (%.0f of %.0f)"), Base, At.Z, Box.Max.Z), At.Z > 20.0 && At.Z < Box.Max.Z - 8.0);
			TestEqual(TEXT("OUT OF THE FLAT, which is the thinner side"), FMath::Abs(bThinIsX ? Out.X : Out.Y), 1.0, 0.001);
			TestTrue(TEXT("and the other out of the other"), (One.Out | Other.Out) < -0.999);
			// EACH IS CLOSED OFF BY THE OTHER'S BACK, in the middle of the steel.
			TestTrue(TEXT("NEITHER IS SEEN THROUGH THE BLADE: both begin in its middle"), FVector::Dist(One.At, Other.At) < 0.1);
			TestTrue(*FString::Printf(TEXT("LONGER THAN WIDE, AND NO BALL: %.1f by %.1f cm"), One.LongCm, One.WideCm), One.LongCm > One.WideCm * 1.5f && One.WideCm > 7.0f && One.WideCm < 12.0f);
		}
		Who.Player->Destroy();
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordErasureTest, "Cataclysm.VoidGreatswordLook.ErasureTearsTheAirAsFarRoundAsItStrikesAndShutsAndLeavesShardsInWhomItStruck")
{
	using namespace CataclysmVoidGreatswordLookTest;
	FSwordWorld Sword;
	const CataclysmTestWorld::FScopedAilmentRoll AlwaysSplinters(0.0f);
	// A REAL PLAYER: what a blow leaves on a body is drawn only for a user that has a body of its own (`ACharacter`).
	const FSwordHolder Who(Sword.World);
	const FLastVoidCreature Struck(Sword.World, SwordMetres(2.5, 0.0));
	UCataclysmStrikeSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmStrikeSkill>(SwordErasure) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAimedAt(Skill, SwordMetres(3.0, 0.0)));
	// WHOEVER HAS A MOVEMENT STRIKES WHERE THAT SAYS, and not at the first moment.
	for (int32 Step = 0; Step < 40 && Struck.Lost() <= 0.0f; ++Step)
	{
		CataclysmTestWorld::RunClock(Sword.World, 0.05f);
	}
	TestTrue(TEXT("set-up: it strikes"), Struck.Lost() > 0.0f);
	const TArray<FSwordForm> Tears = Sword.Stand(EForm::Tear);
	if (!TestEqual(TEXT("ONE TEAR"), Tears.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("as far round as it strikes"), FMath::RadiansToDegrees(Tears[0].Bend), Skill->Params.AngleDegrees, 0.5f);
	TestTrue(TEXT("SHARDS in the one it struck"), Sword.Stand(EForm::Shards).Num() > 0);
	CataclysmTestWorld::RunClock(Sword.World, 0.9f);
	TestEqual(TEXT("it has shut"), Sword.Stand(EForm::Tear).Num(), 0);
	TestTrue(TEXT("and the shards stay while it splinters"), Sword.Stand(EForm::Shards).Num() > 0);
	Who.Player->Destroy();
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordCollapseTest, "Cataclysm.VoidGreatswordLook.CollapseDrawsTheFloorInFromAsFarAsItStrikesWithThreadsOnWhoeverItDrags")
{
	using namespace CataclysmVoidGreatswordLookTest;
	FSwordWorld Sword;
	const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
	const FLastVoidCreature One(Sword.World, SwordMetres(7.0, 0.0));
	const FLastVoidCreature Two(Sword.World, SwordMetres(-4.0, 5.0));
	const FLastVoidCreature Outside(Sword.World, SwordMetres(0.0, -12.0));
	UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(SwordCollapse);
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, SwordMetres(5.0, 0.0)));
	const TArray<FSwordForm> Cloth = Sword.Stand(EForm::Cloth);
	if (!TestEqual(TEXT("THE FLOOR IS ONE CLOTH"), Cloth.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("as wide as it strikes"), Cloth[0].SizeCm, 2.0f * Skill->ScaledRadiusCm(), 1.0f);
	TestEqual(TEXT("drawn into folds, and no dip"), Cloth[0].Bend, 0.0f);
	TestEqual(TEXT("THREADS ON THE TWO IT DRAGS, and not on the one outside"), Sword.Of(SwordCollapse, EMoment::Dragged).Num(), 2);
	TestEqual(TEXT("set-up: who was not struck"), Outside.Lost(), 0.0f);
	CataclysmTestWorld::RunClock(Sword.World, 1.2f);
	TestEqual(TEXT("AND THE FLOOR IS AS IT WAS"), Sword.Stand(EForm::Cloth).Num(), 0);
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordLeaningFloorTest, "Cataclysm.VoidGreatswordLook.TheClothLeansWithTheFloorAndIsDrawnUnderTheFlamesOnIt")
{
	using namespace CataclysmVoidGreatswordLookTest;
	constexpr double UnderCm = 100.0, ThickCm = 20.0;
	/** A floor 30 metres square, and with `StepCm` a block on it from 2.5 metres on. */
	const auto Lay = [](UWorld* World, const FRotator& Leans, double StepCm)
	{
		const auto Block = [World](const FVector& At, const FVector& Half, const FRotator& Turned)
		{
			LastVoidWall(World, At, Half);
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->GetActorLocation().Equals(At, 0.01) && Cast<UBoxComponent>(It->GetRootComponent()))
				{
					It->SetActorRotation(Turned);
				}
			}
		};
		Block(-FVector(0.0, 0.0, UnderCm) - Leans.RotateVector(FVector(0.0, 0.0, ThickCm)), FVector(1500.0, 1500.0, ThickCm), Leans);
		if (StepCm > 0.0)
		{
			Block(FVector(875.0, 0.0, StepCm * 0.5 - UnderCm), FVector(625.0, 1500.0, StepCm * 0.5), FRotator::ZeroRotator);
		}
	};
	const struct
	{
		const TCHAR* Says;
		FRotator Leans;
		double StepCm;
	} Floors[] = {{TEXT("level"), FRotator::ZeroRotator, 0.0}, {TEXT("a slope of 5 degrees"), FRotator(5.0, 0.0, 0.0), 0.0},
				  {TEXT("one of 14 degrees another way"), FRotator(-14.0, 40.0, 0.0), 0.0}, {TEXT("level with a step beside it"), FRotator::ZeroRotator, 35.0}};
	for (const auto& Floor : Floors)
	{
		FSwordWorld Sword;
		Lay(Sword.World, Floor.Leans, Floor.StepCm);
		const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
		UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(SwordCollapse);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, SwordMetres(5.0, 0.0)));
		const UInstancedStaticMeshComponent* const Cloth = Sword.Drawn(EForm::Cloth);
		FTransform Lies;
		if (!TestTrue(TEXT("the cloth is there"), Cloth && Cloth->GetInstanceTransform(0, Lies, /*bWorldSpace=*/true)))
		{
			return false;
		}
		const double Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Min(Lies.GetUnitAxis(EAxis::Z) | Floor.Leans.RotateVector(FVector::UpVector), 1.0)));
		TestTrue(*FString::Printf(TEXT("%s: IT LEANS AS THE FLOOR DOES, %.2f degrees off"), Floor.Says, Off), Off < 0.3);
		TestEqual(TEXT("and lies on it"), Lies.GetLocation().Z, -UnderCm, 1.0);
		TestTrue(TEXT("DRAWN BEFORE THE FLAMES ON THE FLOOR, which are seen over it"), Cloth->TranslucencySortPriority < FCataclysmEnemyVisuals::BurningGround);
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordFallTest, "Cataclysm.VoidGreatswordLook.FallInwardIsABlackDropInTheAirAndTheFloorDipsWhereItLands")
{
	using namespace CataclysmVoidGreatswordLookTest;
	FSwordWorld Sword;
	const FSwordHolder Who(Sword.World);
	const FVector Landing = SwordMetres(8.0, 0.0);
	const FLastVoidCreature Caught(Sword.World, Landing + SwordMetres(0.0, 4.0));
	UCataclysmMovementSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmMovementSkill>(SwordFall) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAimedAt(Skill, Landing));
	if (!TestTrue(TEXT("set-up: it is in the air"), Skill->bInTheAir))
	{
		return false;
	}
	const TArray<FSwordForm> Drop = Sword.Stand(EForm::Clot);
	TestTrue(TEXT("ITS USER IS A DROP"), Drop.Num() == 1 && Drop[0].Bend == static_cast<float>(ECataclysmVoidClot::Drops));
	TestEqual(TEXT("no dip before it lands"), Sword.Stand(EForm::Cloth).Num(), 0);
	for (int32 Step = 0; Step < 60 && Skill->bInTheAir; ++Step)
	{
		CataclysmTestWorld::RunClock(Sword.World, 0.02f, 0.02f);
	}
	TestFalse(TEXT("set-up: it has landed"), Skill->bInTheAir);
	TestEqual(TEXT("THE DROP IS GONE"), Sword.Stand(EForm::Clot).Num(), 0);
	const TArray<FSwordForm> Cloth = Sword.Stand(EForm::Cloth);
	if (TestEqual(TEXT("THE FLOOR DIPS, once"), Cloth.Num(), 1))
	{
		TestEqual(TEXT("as wide as it drags"), Cloth[0].SizeCm, 2.0f * Skill->ScaledRadiusCm(), 1.0f);
		TestEqual(TEXT("and it is the dip"), Cloth[0].Bend, 1.0f);
	}
	TestEqual(TEXT("threads on the one it drags"), Sword.Of(SwordFall, EMoment::Dragged).Num(), 1);
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordStarTest, "Cataclysm.VoidGreatswordLook.DarkStarFliesAsADrippingBallInBentLightAndBurstsAsWideAsItStrikesWithThreadsTowardItsUser")
{
	using namespace CataclysmVoidGreatswordLookTest;
	const FVector Point = SwordMetres(10.0, 0.0);
	// "DARK STAR DRAGS ENEMIES TO ITS OWN CENTER": a core is left there, and the threads go to it.
	for (const bool bToItself : {false, true})
	{
		FSwordWorld Sword;
		const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
		const FLastVoidCreature Caught(Sword.World, Point + SwordMetres(0.0, 3.0));
		UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(SwordStar);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bToItself && !TestTrue(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_Dark_Star_drags_enemies_to_its_own_center_instea")) > 0)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
		const TArray<FSwordForm> Flies = Sword.Stand(EForm::Clot);
		const TArray<FSwordForm> Light = Sword.Stand(EForm::Lens);
		TestTrue(TEXT("A BALL"), Flies.Num() == 1 && Flies[0].Bend == static_cast<float>(ECataclysmVoidClot::Stays));
		TestTrue(TEXT("in bent light, wider than it is"), Light.Num() == 1 && Light[0].Bend == 1.0f && Light[0].SizeCm > 2.0f * Flies[0].SizeCm);
		TestTrue(TEXT("that drips"), Sword.Stand(EForm::Drips).Num() > 0);
		const ACataclysmProjectile* const Star = SwordFliesItsStar(Sword.World, User.Actor);
		if (!TestTrue(TEXT("set-up: it has burst"), Star && Star->bFinished && Caught.Lost() > 0.0f))
		{
			return false;
		}
		// THE ONE THAT FLEW closes inside the one that swells: what it hangs on is asked ten times a second.
		const TArray<FSwordForm> Bursts =
			Sword.Stand(EForm::Clot).FilterByPredicate([](const FSwordForm& One) { return One.Bend != static_cast<float>(ECataclysmVoidClot::Stays); });
		TestEqual(TEXT("IT TURNS INSIDE OUT, and a core stays in the middle with the row alone"), Bursts.Num(), bToItself ? 2 : 1);
		TestTrue(TEXT("its violet inside comes out"),
				 Bursts.ContainsByPredicate([](const FSwordForm& One) { return One.Bend == static_cast<float>(ECataclysmVoidClot::Bursts); }));
		const TArray<FCataclysmSkillVisuals::FAsked> Wide = Sword.Of(SwordStar, EMoment::Arrive).FilterByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Path != nullptr; });
		if (TestEqual(TEXT("one burst"), Wide.Num(), 1))
		{
			TestEqual(TEXT("AS WIDE AS IT STRIKES"), Wide[0].DrawnCm, Skill->ScaledRadiusCm(), 1.0f);
		}
		const TArray<FCataclysmSkillVisuals::FAsked> Threads = Sword.Of(SwordStar, EMoment::Dragged);
		if (TestEqual(TEXT("THREADS ON THE ONE IT DRAGS"), Threads.Num(), 1))
		{
			TestTrue(TEXT("toward its user, or with the row to where it burst"), bToItself ? FVector::Dist2D(Threads[0].Toward, Point) < 60.0
																						  : Threads[0].Toward.X < Threads[0].At.X - 200.0);
		}
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordRoundTest, "Cataclysm.VoidGreatswordLook.ErasureAfterAMovementSkillTearsTheWholeWayRound")
{
	using namespace CataclysmVoidGreatswordLookTest;
	for (const bool bAfterOne : {true, false})
	{
		FSwordWorld Sword;
		const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
		UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(SwordErasure);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its line"), WearVoidRow(User, TEXT("Positive_Within_2_seconds_after_your_movement_skill_ends")), 1))
		{
			return false;
		}
		if (bAfterOne)
		{
			User.System->NoteMovementSkillEnded();
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, SwordMetres(3.0, 0.0)));
		const TArray<FSwordForm> Tears = Sword.Stand(EForm::Tear);
		if (TestEqual(TEXT("ONE TEAR, in place of the other"), Tears.Num(), 1))
		{
			TestEqual(TEXT("ALL ROUND, and else as far as it is written"), FMath::RadiansToDegrees(Tears[0].Bend), bAfterOne ? 360.0f : Skill->Params.AngleDegrees, 0.5f);
		}
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordSlitTest, "Cataclysm.VoidGreatswordLook.TheCutThatStaysIsASlitForAsLongAsItCutsAndOpensAtEachItCuts")
{
	using namespace CataclysmVoidGreatswordLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSwordWorld Sword;
		const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
		const FLastVoidCreature Comes(Sword.World, SwordMetres(9.0, 0.0));
		UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(SwordErasure);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_Erasure_s_cut_stays_in_the_air_for_2_seconds_whe")), 2)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, SwordMetres(3.0, 0.0)));
		CataclysmTestWorld::RunClock(Sword.World, 1.0f);
		const TArray<FSwordForm> Slit = Sword.Stand(EForm::Tear);
		if (!TestEqual(TEXT("A SLIT STAYS, with the row alone"), Slit.Num(), bWithTheRow ? 1 : 0))
		{
			return false;
		}
		TestEqual(TEXT("and nothing has opened"), Sword.Of(SwordErasure, EMoment::Phantom).Num(), 0);
		SwordWalks(Comes, SwordMetres(2.5, 1.0));
		CataclysmTestWorld::RunClock(Sword.World, 0.15f);
		TestEqual(TEXT("IT OPENS AT THE ONE THAT WALKS INTO IT"), Sword.Of(SwordErasure, EMoment::Phantom).Num(), bWithTheRow ? 1 : 0);
		if (bWithTheRow)
		{
			TestEqual(TEXT("as far round as it cuts"), FMath::RadiansToDegrees(Slit[0].Bend), Skill->Params.AngleDegrees, 0.5f);
			TestTrue(TEXT("thin"), Slit[0].SizeCm < 10.0f);
			TestEqual(TEXT("beside the slit itself"), Sword.Stand(EForm::Tear).Num(), 2);
			CataclysmTestWorld::RunClock(Sword.World, 1.5f);
			TestEqual(TEXT("AND IT IS GONE WHEN IT CUTS NO MORE"), Sword.Stand(EForm::Tear).Num(), 0);
		}
	}
	// FORTY PULLED INTO IT AT ONCE: no more tears than any look on enemies may have.
	FSwordWorld Crowd;
	const FLastVoidFighter User(Crowd.World, FVector::ZeroVector);
	FCataclysmVisualPlace Opens;
	for (int32 Index = 0; Index < 40; ++Index)
	{
		Opens.At = SwordMetres(2.5, 0.1 * Index - 2.0);
		FCataclysmSkillVisuals::Play(User.Actor, FName(SwordErasure), EMoment::Phantom, FName(TEXT("Void")), Opens);
	}
	TestEqual(TEXT("AT MOST TWELVE OPEN AT ONCE"), Crowd.Stand(EForm::Tear).Num(), ACataclysmModelLook::MostEnemies);
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordStoreBurstsTest, "Cataclysm.VoidGreatswordLook.AllEyesOpenAtOnceAsWhatIsLeftInTheStoreBurstsOut")
{
	using namespace CataclysmVoidGreatswordLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSwordWorld Sword;
		const FSwordHolder Who(Sword.World);
		const FLastVoidCreature Strikes(Sword.World, SwordMetres(20.0, 0.0));
		UCataclysmSelfBuffSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmSelfBuffSkill>(SwordLight) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its line"), Who.Wears(TEXT("Positive_When_Swallowed_Light_ends_what_is_left_in_its_s")), 1)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), Who.UseAimedAt(Skill, SwordMetres(3.0, 0.0)));
		// ONE HIT IS LEFT IN IT, so that one is open and four open.
		SwordIsStruck(Who, Strikes, /*Times=*/1);
		TestEqual(TEXT("set-up: one pair is open"), Sword.Stand(EForm::BladeEye).Num(), 2);
		CataclysmTestWorld::RunClock(Sword.World, 7.5f);
		TestEqual(TEXT("nothing bursts while it lasts"), Sword.Of(SwordLight, EMoment::StoreBursts).Num(), 0);
		for (int32 Step = 0; Step < 20 && Skill->IsActive(); ++Step)
		{
			CataclysmTestWorld::RunClock(Sword.World, 0.05f);
		}
		TestFalse(TEXT("set-up: it has ended"), Skill->IsActive());
		TestEqual(TEXT("ALL FOUR PAIRS ARE OPEN, with the row alone"), Sword.Stand(EForm::BladeEye).Num(), bWithTheRow ? 2 * FCataclysmBladeEyes::Most : 0);
		const TArray<FCataclysmSkillVisuals::FAsked> Bursts = Sword.Of(SwordLight, EMoment::StoreBursts);
		TestEqual(TEXT("their light breaks out"), Bursts.Num() > 0, bWithTheRow);
		for (const FCataclysmSkillVisuals::FAsked& One : Bursts)
		{
			TestEqual(TEXT("AS FAR AS IT STRIKES, six meters"), One.DrawnCm, 600.0f, 1.0f);
		}
		CataclysmTestWorld::RunClock(Sword.World, 1.2f);
		TestEqual(TEXT("and then the blade is bare"), Sword.Stand(EForm::BladeEye).Num(), 0);
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordSwallowsAShotTest, "Cataclysm.VoidGreatswordLook.AnEyeTurnsToAShotAndDrawsItIn")
{
	using namespace CataclysmVoidGreatswordLookTest;
	FSwordWorld Sword;
	const FSwordHolder Who(Sword.World);
	const FLastVoidCreature Archer(Sword.World, SwordMetres(20.0, 0.0));
	Archer.Set(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	UCataclysmSelfBuffSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmSelfBuffSkill>(SwordLight) : nullptr;
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), Who.Wears(TEXT("Positive_While_Swallowed_Light_lasts_it_also_swallows_an")), 2))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), Who.UseAimedAt(Skill, SwordMetres(3.0, 0.0)));
	const FVector From = SwordMetres(2.5, 0.0);
	ACataclysmProjectile::Fire(Archer.Actor, From, FVector::ZeroVector, /*InRadiusCm=*/30.0f, /*InSpeed=*/1800.0f, /*InPierce=*/0, /*bInReturns=*/false,
							   /*InDamagePercent=*/100.0f, UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Projectile, Type.Ranged")), /*bInBurns=*/false);
	TestEqual(TEXT("nothing before it is swallowed"), Sword.Of(SwordLight, EMoment::Swallows).Num(), 0);
	for (int32 Step = 0; Step < 20 && Skill->ShotsSwallowed == 0; ++Step)
	{
		CataclysmTestWorld::RunClock(Sword.World, 0.05f);
	}
	TestEqual(TEXT("set-up: it is swallowed"), Skill->ShotsSwallowed, 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Seen = Sword.Of(SwordLight, EMoment::Swallows);
	if (TestEqual(TEXT("ONE EYE TURNS TO IT"), Seen.Num(), 1))
	{
		TestTrue(TEXT("where the shot is"), FVector::Dist2D(Seen[0].At, From) < 60.0);
	}
	TestEqual(TEXT("IT IS DRAWN IN AS THREADS"), Sword.Stand(EForm::Threads).Num(), 1);
	// THE PAIR OF WHAT WAS STORED BY IT, and the one that swallowed.
	TestEqual(TEXT("and what it stored opens a pair beside that one"), Sword.Stand(EForm::BladeEye).Num(), 2 * FCataclysmBladeEyes::OpenFor(Skill->Stored / Skill->StoreCeiling()) + 1);
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordStarHangsTest, "Cataclysm.VoidGreatswordLook.AStarThatHangsIsTheSameBallWithThreadsFromWhomItDrawsUntilItBursts")
{
	using namespace CataclysmVoidGreatswordLookTest;
	const FVector Point = SwordMetres(10.0, 0.0);
	FSwordWorld Sword;
	const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
	const FLastVoidCreature Inside(Sword.World, Point + SwordMetres(0.0, 4.5));
	const FLastVoidCreature Outside(Sword.World, Point - SwordMetres(0.0, 6.0));
	UCataclysmProjectileSkill* const Skill = User.GrantRow<UCataclysmProjectileSkill>(SwordStar);
	if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
		|| !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_Dark_Star_hangs_at_its_point_for_3_seconds_befor")), 3))
	{
		return false;
	}
	TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, Point));
	ACataclysmProjectile* const Star = SwordFliesItsStar(Sword.World, User.Actor);
	if (!TestTrue(TEXT("set-up: it hangs"), Star && Star->IsHanging()))
	{
		return false;
	}
	const TArray<FSwordForm> Hangs = Sword.Stand(EForm::Clot);
	TestTrue(TEXT("ONE BALL, which was there already, in place of the one that flew"), Hangs.Num() == 1 && Hangs[0].Bend == static_cast<float>(ECataclysmVoidClot::IsThere));
	TestEqual(TEXT("THREADS FROM THE ONE IT DRAWS, and none from the one outside"), Sword.Stand(EForm::Threads).Num(), 1);
	CataclysmTestWorld::RunClock(Sword.World, 2.0f);
	Star->Step(2.0f);
	TestTrue(TEXT("set-up: it hangs still"), Star->IsHanging());
	TestEqual(TEXT("and is seen"), Sword.Stand(EForm::Clot).Num(), 1);
	TestTrue(TEXT("with its threads"), Sword.Stand(EForm::Threads).Num() > 0);
	Star->Step(1.1f);
	TestTrue(TEXT("set-up: it has burst"), Star->bFinished);
	const TArray<FSwordForm> After = Sword.Stand(EForm::Clot);
	TestTrue(TEXT("THE ONE THAT HUNG IS GONE, and bursts"), After.Num() == 1 && After[0].Bend == static_cast<float>(ECataclysmVoidClot::Bursts));
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordHoleTest, "Cataclysm.VoidGreatswordLook.CollapseLeavesAHoleWithThreadsFromEverybodyItDrawsUntilItDrawsNoMore")
{
	using namespace CataclysmVoidGreatswordLookTest;
	for (const bool bWithTheRow : {true, false})
	{
		FSwordWorld Sword;
		const FLastVoidFighter User(Sword.World, FVector::ZeroVector);
		const FLastVoidCreature Comes(Sword.World, SwordMetres(0.0, 30.0));
		UCataclysmStrikeSkill* const Skill = User.GrantRow<UCataclysmStrikeSkill>(SwordCollapse);
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| (bWithTheRow && !TestEqual(TEXT("set-up: the row gives its lines"), WearVoidRow(User, TEXT("Positive_Collapse_leaves_a_hole_at_your_feet_for_4_second")), 3)))
		{
			return false;
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(Skill, SwordMetres(5.0, 0.0)));
		TestEqual(TEXT("A HOLE, with the row alone"), Sword.Stand(EForm::Hole).Num(), bWithTheRow ? 1 : 0);
		TestEqual(TEXT("no threads from nobody"), Sword.Stand(EForm::Threads).Num(), 0);
		SwordWalks(Comes, SwordMetres(7.0, 0.0));
		CataclysmTestWorld::RunClock(Sword.World, 0.7f);
		TestEqual(TEXT("THREADS FROM THE ONE THAT CAME NEAR"), Sword.Stand(EForm::Threads).Num() > 0, bWithTheRow);
		CataclysmTestWorld::RunClock(Sword.World, 4.5f);
		TestEqual(TEXT("AND BOTH ARE GONE WITH ITS FOUR SECONDS"), Sword.Stand(EForm::Hole).Num() + Sword.Stand(EForm::Threads).Num(), 0);
	}
	return true;
}

CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordReadyAgainTest, "Cataclysm.VoidGreatswordLook.ALargeEyeOpensWhenFallInwardIsReadyAgainAndClosesWithTheNextUse")
{
	using namespace CataclysmVoidGreatswordLookTest;
	for (const int32 Dragged : {4, 3})
	{
		FSwordWorld Sword;
		const FSwordHolder Who(Sword.World);
		const FVector Landing = SwordMetres(8.0, 0.0);
		TArray<TUniquePtr<FLastVoidCreature>> Crowd;
		for (const FVector& Place : {SwordMetres(0.0, 4.0), SwordMetres(0.0, -4.0), SwordMetres(3.0, 3.0), SwordMetres(3.0, -3.0)})
		{
			if (Crowd.Num() < Dragged)
			{
				Crowd.Add(MakeUnique<FLastVoidCreature>(Sword.World, Landing + Place));
			}
		}
		UCataclysmMovementSkill* const Skill = Who.IsReady() ? Who.GrantRow<UCataclysmMovementSkill>(SwordFall) : nullptr;
		if (!TestNotNull(TEXT("set-up: it is granted"), Skill)
			|| !TestEqual(TEXT("set-up: the row gives its lines"), Who.Wears(TEXT("Positive_If_Fall_Inward_drags_at_least_4_enemies_it_is_r")), 2))
		{
			return false;
		}
		const auto Lands = [&]()
		{
			for (int32 Step = 0; Step < 60 && Skill->bInTheAir; ++Step)
			{
				CataclysmTestWorld::RunClock(Sword.World, 0.02f, 0.02f);
			}
		};
		TestTrue(TEXT("it is pressed"), Who.UseAt(Skill, Landing));
		TestEqual(TEXT("no eye before it has dragged anybody"), Sword.Stand(EForm::BladeEye).Num(), 0);
		Lands();
		TestEqual(TEXT("set-up: whom it struck"), Skill->EnemiesHit, Dragged);
		TestEqual(TEXT("ONE LARGE EYE, seen from both sides, for four and not for three"), Sword.Stand(EForm::BladeEye).Num(), Dragged == 4 ? 2 : 0);
		TestEqual(TEXT("because it is ready again"), Sword.Of(SwordFall, EMoment::ReadyAgain).Num(), Dragged == 4 ? 1 : 0);
		if (Dragged < 4)
		{
			continue;
		}
		CataclysmTestWorld::RunClock(Sword.World, 2.0f);
		TestEqual(TEXT("IT STAYS WHILE IT IS READY"), Sword.Stand(EForm::BladeEye).Num(), 2);
		TestTrue(TEXT("it is pressed again"), Who.UseAt(Skill, FVector::ZeroVector));
		TestEqual(TEXT("AND CLOSES WITH THE NEXT USE"), Sword.Stand(EForm::BladeEye).Num(), 0);
	}
	return true;
}

/** EVERYTHING THAT HANGS ON THE PLAYER OR LIES IN THE WEAPON goes with it. One test for the three ways it may go. */
CATACLYSM_GREATSWORD_LOOK_TEST(FCataclysmGreatswordNothingStaysTest, "Cataclysm.VoidGreatswordLook.NothingStaysOnTheBladeWhenItIsTakenOffWhenItsUserDiesAndWhenTheFloorIsLeft")
{
	using namespace CataclysmVoidGreatswordLookTest;
	enum class EGoes { TakenOff, Dead, FloorLeft };
	for (const EGoes How : {EGoes::TakenOff, EGoes::Dead, EGoes::FloorLeft})
	{
		FSwordWorld Sword;
		const FSwordHolder Who(Sword.World);
		const FLastVoidCreature Strikes(Sword.World, SwordMetres(20.0, 0.0));
		UCataclysmSelfBuffSkill* const Light = Who.IsReady() ? Who.GrantRow<UCataclysmSelfBuffSkill>(SwordLight) : nullptr;
		UCataclysmMovementSkill* const Fall = Who.IsReady() ? Who.GrantRow<UCataclysmMovementSkill>(SwordFall) : nullptr;
		if (!TestTrue(TEXT("set-up: both are granted"), Light && Fall))
		{
			return false;
		}
		TestTrue(TEXT("set-up: it is used"), Who.UseAimedAt(Light, SwordMetres(3.0, 0.0)));
		SwordIsStruck(Who, Strikes, /*Times=*/6);
		ACataclysmBladeEyes::Begin(*Who.Player, FName(SwordFall), /*Seconds=*/30.0f);
		// AND IN THE AIR, as a drop.
		TestTrue(TEXT("set-up: it leaps"), Who.UseAimedAt(Fall, SwordMetres(8.0, 0.0)));
		const auto Hung = [&]() { return Sword.Stand(EForm::BladeEye).Num() + Sword.Stand(EForm::Clot).Num(); };
		// THE FOUR PAIRS OF THE STORE and the large one.
		TestTrue(TEXT("set-up: eyes and the drop are there"), Sword.Stand(EForm::BladeEye).Num() == 2 * FCataclysmBladeEyes::Most + 2 && Sword.Stand(EForm::Clot).Num() == 1);
		if (How == EGoes::TakenOff)
		{
			Who.TakesOff();
		}
		else if (How == EGoes::Dead)
		{
			UCataclysmSkillEffects::MarkDead(Who.Player);
		}
		else
		{
			UCataclysmFloorContents::ClearTheFloor(*Sword.World);
		}
		// A LEAP TAKES A THIRD OF A SECOND, and the eyes are asked about ten times a second.
		CataclysmTestWorld::RunClock(Sword.World, 0.6f);
		TestEqual(*FString::Printf(TEXT("**NOTHING HANGS THERE** (way %d)"), static_cast<int32>(How)), Hung(), 0);
		TestFalse(TEXT("and nobody keeps it"), static_cast<bool>(TActorIterator<ACataclysmBladeEyes>(Sword.World)));
		// WHAT RAN OFF THE BODY AS IT LEAPT has its own 0.7 seconds.
		CataclysmTestWorld::RunClock(Sword.World, 0.6f);
		TestEqual(TEXT("nor any slime on the body"), Sword.Stand(EForm::Drips).Num(), 0);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
