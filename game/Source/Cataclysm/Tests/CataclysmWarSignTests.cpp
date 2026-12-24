// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmWarSign.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Those of War's signs that are models, 2026-12-23. How they look is judged in pictures. HERE: that each sits on the part of the body it is
 * about and the right way round, that a stronger one brings only what is new, and that a body without bones gets them too.
 */
namespace CataclysmWarSignTest
{
	FCataclysmWarSignAsk Ask(ECataclysmWarSign Sign, int32 Steps = 1, int32 Had = 0)
	{
		FCataclysmWarSignAsk Made;
		Made.Sign = Sign;
		Made.Steps = Steps;
		Made.Had = Had;
		return Made;
	}

	/** One without a skeleton, 180 cm high, whose foot is at the world's nought. */
	AActor* Post(UWorld& World, float Larger = 1.0f)
	{
		AActor* Made = World.SpawnActor<AActor>();
		UCapsuleComponent* Body = NewObject<UCapsuleComponent>(Made);
		Body->InitCapsuleSize(34.0f * Larger, 90.0f * Larger);
		Made->SetRootComponent(Body);
		Body->RegisterComponent();
		Made->SetActorLocation(FVector(0.0, 0.0, 90.0 * Larger));
		return Made;
	}
}

#define CATACLYSM_WAR_SIGN_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_SIGN_TEST(FCataclysmWarSignStepsTest, "Cataclysm.WarSign.AStrongerOneBringsOnlyWhatIsNew")
{
	using namespace CataclysmWarSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* Body = Post(*World);
	const auto Places = [Body](int32 Steps, int32 Had) { return FCataclysmWarSigns::PlacesOn(*Body, Ask(ECataclysmWarSign::Earth, Steps, Had)); };
	const TArray<FCataclysmWarSigns::FPlaced> Ankles = Places(1, 0);
	const TArray<FCataclysmWarSigns::FPlaced> ToKnees = Places(2, 1);
	const TArray<FCataclysmWarSigns::FPlaced> ToHips = Places(3, 2);
	if (!TestEqual(TEXT("clay on two ankles"), Ankles.Num(), 2) || !TestEqual(TEXT("then on two shins"), ToKnees.Num(), 2)
		|| !TestEqual(TEXT("then only on two thighs"), ToHips.Num(), 2))
	{
		return false;
	}
	TestTrue(TEXT("up to the knee begins where the ankle's ends"), ToKnees[0].Piece.Bend == Ankles[0].Piece.LengthCm);
	TestTrue(TEXT("and goes on above it"), ToKnees[0].Piece.LengthCm > Ankles[0].Piece.LengthCm);
	TestTrue(TEXT("the thigh's sits higher"), ToHips[0].Piece.Stands.GetLocation().Z > Ankles[0].Piece.Stands.GetLocation().Z + 20.0);
	TestEqual(TEXT("ALL AT ONCE are two shins and two thighs"), Places(3, 0).Num(), 4);
	TestEqual(TEXT("one as strong as before brings nothing"), Places(2, 2).Num(), 0);

	const TArray<FCataclysmWarSigns::FPlaced> Plates = FCataclysmWarSigns::PlacesOn(*Body, Ask(ECataclysmWarSign::Plates, 20, 3));
	if (TestEqual(TEXT("plates are one thing on the chest"), Plates.Num(), 1))
	{
		TestEqual(TEXT("more than there are is all eight"), Plates[0].Piece.LengthCm, 8.0f);
		TestEqual(TEXT("and three hang already"), Plates[0].Piece.Bend, 3.0f);
	}
	return true;
}

CATACLYSM_WAR_SIGN_TEST(FCataclysmWarSignBonesTest, "Cataclysm.WarSign.EachSitsOnThePartOfTheBodyItIsAbout")
{
	using namespace CataclysmWarSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const ACataclysmPlayerCharacter* Body = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(500.0, 0.0, 300.0), FRotator(0.0, 90.0, 0.0));
	USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
	if (!TestNotNull(TEXT("the player has a body"), Mesh) || !TestTrue(TEXT("with bones"), Mesh->GetBoneIndex(TEXT("lowerarm_l")) != INDEX_NONE))
	{
		return false;
	}
	const TArray<FCataclysmWarSigns::FPlaced> Leather = FCataclysmWarSigns::PlacesOn(*Body, Ask(ECataclysmWarSign::LeatherEnds));
	if (TestEqual(TEXT("leather is on both arms"), Leather.Num(), 2))
	{
		TestEqual(TEXT("it goes with the forearm"), Leather[0].Holds.Bone, FName(TEXT("lowerarm_l")));
		const FVector Elbow = Mesh->GetSocketLocation(TEXT("lowerarm_l"));
		const FVector Arm = (Mesh->GetSocketLocation(TEXT("hand_l")) - Elbow).GetSafeNormal();
		TestTrue(TEXT("and is wound along it"), Leather[0].Piece.Stands.GetUnitAxis(EAxis::X).Equals(Arm, 0.01));
		TestTrue(TEXT("from the elbow on"), FVector::Dist(Leather[0].Piece.Stands.GetLocation(), Elbow) < 6.0);
		TestTrue(TEXT("how far the floor is below is told"), Leather[0].Piece.SizeCm > 60.0f);
	}
	const TArray<FCataclysmWarSigns::FPlaced> Cloth = FCataclysmWarSigns::PlacesOn(*Body, Ask(ECataclysmWarSign::BannerCloth));
	TestTrue(TEXT("cloth is on the right arm alone"), Cloth.Num() == 1 && Cloth[0].Holds.Bone == FName(TEXT("lowerarm_r")));

	const TArray<FCataclysmWarSigns::FPlaced> Plates = FCataclysmWarSigns::PlacesOn(*Body, Ask(ECataclysmWarSign::Plates, 3));
	if (TestEqual(TEXT("plates"), Plates.Num(), 1))
	{
		TestEqual(TEXT("go with the chest"), Plates[0].Holds.Bone, FName(TEXT("spine_03")));
		TestTrue(TEXT("AND THEIR FRONT IS THE BODY'S"), (Plates[0].Piece.Stands.GetUnitAxis(EAxis::X) | Body->GetActorForwardVector()) > 0.9);
		TestTrue(TEXT("the player's own size is the size they were made in"), FMath::IsNearlyEqual(Plates[0].Piece.Stands.GetScale3D().X, 1.0, 0.1));
	}
	FCataclysmWarSignAsk FromBehind = Ask(ECataclysmWarSign::OpenCut, 3);
	FromBehind.From = Body->GetActorLocation() - Body->GetActorForwardVector() * 200.0;
	const TArray<FCataclysmWarSigns::FPlaced> Cut = FCataclysmWarSigns::PlacesOn(*Body, FromBehind);
	TestTrue(TEXT("a cut from behind is on the back"),
			 Cut.Num() == 1 && (Cut[0].Piece.Stands.GetUnitAxis(EAxis::X) | Body->GetActorForwardVector()) < -0.9);

	FCataclysmWarSignAsk FromTheSide = Ask(ECataclysmWarSign::Bolt);
	FromTheSide.From = Body->GetActorLocation() + Body->GetActorRightVector() * 400.0;
	const TArray<FCataclysmWarSigns::FPlaced> Bolt = FCataclysmWarSigns::PlacesOn(*Body, FromTheSide);
	if (TestEqual(TEXT("a bolt"), Bolt.Num(), 1))
	{
		TestTrue(TEXT("stands in the floor"), Bolt[0].Piece.OverTheFloorCm.IsSet() && *Bolt[0].Piece.OverTheFloorCm == 0.0f);
		TestTrue(TEXT("leans to where it came from"), (Bolt[0].Piece.Stands.GetUnitAxis(EAxis::X) | Body->GetActorRightVector()) > 0.95);
		TestTrue(TEXT("goes through the nearer foot"),
				 FVector::Dist2D(Bolt[0].Piece.Stands.GetLocation(), Mesh->GetSocketLocation(TEXT("foot_r"))) < 1.0);
		TestTrue(TEXT("and does not follow the leg"), Bolt[0].Holds.Bone.IsNone() && Bolt[0].Holds.On == FCataclysmBodySlide::HangsOn(*Body));
	}
	return true;
}

CATACLYSM_WAR_SIGN_TEST(FCataclysmWarSignStanceTest, "Cataclysm.WarSign.CombatStanceIsHeldWithTheShieldThatIsInTheHand")
{
	using namespace CataclysmWarSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* const Body = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	UStaticMeshComponent* Hand = nullptr;
	for (UStaticMeshComponent* One : TInlineComponentArray<UStaticMeshComponent*>(Body))
	{
		Hand = One->GetName() == TEXT("LeftHandWeapon") ? One : Hand;
	}
	UStaticMesh* const Broad = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* const Blade = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Effects/Meshes/SM_War_ThrownSword.SM_War_ThrownSword"));
	if (!TestTrue(TEXT("set-up: a left hand, something broad and a sword"), Hand && Broad && Blade))
	{
		return false;
	}
	const auto Places = [Body]() { return FCataclysmWarSigns::PlacesOn(*Body, Ask(ECataclysmWarSign::RoundShield)); };
	const FVector Elbow = Body->GetMesh()->GetSocketLocation(TEXT("lowerarm_l"));
	const FVector Arm = (Body->GetMesh()->GetSocketLocation(TEXT("hand_l")) - Elbow).GetSafeNormal();

	Hand->SetStaticMesh(nullptr);
	const TArray<FCataclysmWarSigns::FPlaced> Free = Places();
	TestTrue(TEXT("on a free fist it faces along the arm"), Free.Num() == 1 && Free[0].Piece.Stands.GetUnitAxis(EAxis::X).Equals(Arm, 0.01));

	// THE ITEM FIRST AND THEN ITS MODEL: without the pack of weapons the hand's own drawing leaves it empty.
	const auto Wears = [Body, Hand](const TCHAR* Left, UStaticMesh* Model)
	{
		int32 Slot = 0;
		for (const FName Base : {FName(TEXT("Weapon_Sword")), FName(Left)})
		{
			FCataclysmItem Item;
			Item.Base = Base;
			Item.DamageTypes = {FName(TEXT("War"))};
			FCataclysmItem Off, AlsoOff;
			Body->GetEquipment()->EquipInto(Item, Slot++ == 0 ? ECataclysmGearSlot::Weapon1 : ECataclysmGearSlot::Weapon2, Off, AlsoOff);
		}
		Hand->SetVisibility(true);
		Hand->SetStaticMesh(Model);
		const FCataclysmItem* const Has = Body->GetEquipment()->EquippedAt(ECataclysmGearSlot::Weapon2);
		return Has && Has->Base == FName(Left);
	};
	// THE BROAD MODEL FOR A CROSSBOW AND AN AXE: whatever its shape, neither is a shield.
	for (const TCHAR* const Other : {TEXT("Weapon_Crossbow"), TEXT("Weapon_Axe"), TEXT("Weapon_Sword")})
	{
		TestTrue(*FString::Printf(TEXT("set-up: a sword and %s"), Other), Wears(Other, Broad));
		const TArray<FCataclysmWarSigns::FPlaced> Beside = Places();
		TestTrue(*FString::Printf(TEXT("**%s IS NO SHIELD**: the small one is there"), Other),
				 Beside.Num() == 1 && FString(Beside[0].Piece.Model) == FString(Free[0].Piece.Model));
		TestTrue(TEXT("and the sparks are at its rim"), FCataclysmWarSigns::RimOfTheStance(*Body, 0.3f).On != Hand);
	}
	TestTrue(TEXT("set-up: two swords"), Wears(TEXT("Weapon_Sword"), Blade));
	const TArray<FCataclysmWarSigns::FPlaced> Strapped = Places();
	if (TestEqual(TEXT("with a second sword it is there too"), Strapped.Num(), 1))
	{
		TestEqual(TEXT("the same small shield"), FString(Strapped[0].Piece.Model), FString(Free[0].Piece.Model));
		TestTrue(TEXT("**ON THE OUTSIDE OF THE FOREARM**"), FMath::Abs(Strapped[0].Piece.Stands.GetUnitAxis(EAxis::X) | Arm) < 0.05
				 && (Strapped[0].Piece.Stands.GetUnitAxis(EAxis::X) | Body->GetActorRightVector()) < -0.5);
	}

	TestTrue(TEXT("set-up: a sword and a shield"), Wears(TEXT("Weapon_Shield"), Broad));
	const TArray<FCataclysmWarSigns::FPlaced> Real = Places();
	if (TestEqual(TEXT("with a shield"), Real.Num(), 1))
	{
		TestNotEqual(TEXT("**THERE IS NO SECOND ONE**, only its cloth"), FString(Real[0].Piece.Model), FString(Free[0].Piece.Model));
		TestTrue(TEXT("which hangs on that shield"), Real[0].Holds.On == Hand);
	}
	for (const float Round : {0.0f, 0.3f, 0.7f})
	{
		const FCataclysmWarSigns::FRim Rim = FCataclysmWarSigns::RimOfTheStance(*Body, Round);
		TestTrue(TEXT("**THE SPARKS JUMP FROM THAT SHIELD'S RIM**"),
				 Rim.On == Hand && FMath::IsNearlyEqual(FVector::Dist(Rim.At, Hand->Bounds.Origin), 50.0 * Hand->GetComponentScale().X, 2.0));
		TestTrue(TEXT("outward"), (Rim.Out | (Rim.At - Hand->Bounds.Origin).GetSafeNormal()) > 0.99);
	}
	return true;
}

CATACLYSM_WAR_SIGN_TEST(FCataclysmWarSignFourLegsTest, "Cataclysm.WarSign.OnABodyThatLiesLevelTheCutIsOnItsBack")
{
	using namespace CataclysmWarSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	// THE PLAYER'S BODY LAID LEVEL, its shoulders ahead of its hips, as those of one that goes on four legs are.
	ACataclysmPlayerCharacter* Body = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 300.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("there is a body"), Body))
	{
		return false;
	}
	Body->GetMesh()->SetWorldRotation(FRotator(-90.0, 0.0, 0.0).Quaternion() * Body->GetMesh()->GetComponentQuat());
	const FVector Shoulders = 0.5 * (Body->GetMesh()->GetSocketLocation(TEXT("upperarm_l")) + Body->GetMesh()->GetSocketLocation(TEXT("upperarm_r")));
	const FVector Hips = 0.5 * (Body->GetMesh()->GetSocketLocation(TEXT("thigh_l")) + Body->GetMesh()->GetSocketLocation(TEXT("thigh_r")));
	if (!TestTrue(TEXT("it lies level, shoulders ahead"), ((Shoulders - Hips).GetSafeNormal() | Body->GetActorForwardVector()) > 0.9))
	{
		return false;
	}
	FCataclysmWarSignAsk FromBelow = Ask(ECataclysmWarSign::OpenCut);
	FromBelow.From = Shoulders + FVector(200.0, 0.0, -80.0);
	const TArray<FCataclysmWarSigns::FPlaced> Cut = FCataclysmWarSigns::PlacesOn(*Body, FromBelow);
	TestTrue(TEXT("a blow from below leaves the cut on its back all the same"),
			 Cut.Num() == 1 && Cut[0].Piece.Stands.GetUnitAxis(EAxis::X).Z > 0.9 && Cut[0].Piece.Stands.GetLocation().Z > Shoulders.Z);
	return true;
}

CATACLYSM_WAR_SIGN_TEST(FCataclysmWarSignNoBonesTest, "Cataclysm.WarSign.ABodyWithoutBonesShowsEveryOneAndALargeBodyLargerOnes")
{
	using namespace CataclysmWarSignTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const AActor* Small = Post(*World);
	const AActor* Large = Post(*World, 2.0f);
	for (int32 Index = 0; Index < static_cast<int32>(ECataclysmWarSign::Count); ++Index)
	{
		const ECataclysmWarSign Sign = static_cast<ECataclysmWarSign>(Index);
		const TArray<FCataclysmWarSigns::FPlaced> OnSmall = FCataclysmWarSigns::PlacesOn(*Small, Ask(Sign));
		const TArray<FCataclysmWarSigns::FPlaced> OnLarge = FCataclysmWarSigns::PlacesOn(*Large, Ask(Sign));
		if (!TestTrue(*FString::Printf(TEXT("sign %d is there on both"), Index), OnSmall.Num() > 0 && OnSmall.Num() == OnLarge.Num()))
		{
			continue;
		}
		for (int32 One = 0; One < OnSmall.Num(); ++One)
		{
			const FTransform& Stands = OnSmall[One].Piece.Stands;
			TestTrue(*FString::Printf(TEXT("sign %d hangs on the body itself"), Index),
					 OnSmall[One].Holds.On == FCataclysmBodySlide::HangsOn(*Small) && OnSmall[One].Holds.Bone.IsNone());
			TestTrue(*FString::Printf(TEXT("sign %d is on it and not elsewhere"), Index),
					 Stands.GetLocation().Size2D() < 60.0 && Stands.GetLocation().Z > -5.0 && Stands.GetLocation().Z < 180.0);
			TestTrue(*FString::Printf(TEXT("sign %d is larger on the larger body"), Index),
					 OnLarge[One].Piece.Stands.GetScale3D().X > 1.4 * Stands.GetScale3D().X);
		}
		TestTrue(*FString::Printf(TEXT("sign %d stays where it falls, for longer than is usual"), Index),
				 OnSmall[0].Holds.bStaysWhereItEnds && OnSmall[0].Holds.ClosingSeconds > FCataclysmModelHold().ClosingSeconds);
		const TArray<FString> Files = FCataclysmWarSigns::FilesOf({Sign});
		TestTrue(*FString::Printf(TEXT("sign %d names the files it needs"), Index),
				 Files.Contains(OnSmall[0].Piece.Model) && Files.Contains(OnSmall[0].Piece.Material));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
