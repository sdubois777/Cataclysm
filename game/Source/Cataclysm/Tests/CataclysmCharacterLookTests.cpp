// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Cataclysm.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmPlayerHandsAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstance.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

#include <limits>

/**
 * A character's look, and the figure made of it. The owner, 2026-12-30: "Let's just do the sliders, give them a bunch of different
 * hairstyles to pick from, skin tones, eye color, hair color."
 *
 * WHAT THESE GUARD. The record's defaults and limits and its lists, which a save, the screen and the files of `/Game/PlayerBodies` all
 * hold by name; that a value outside its limits and a name nobody knows become something every reader can draw; and that the height is
 * the size of the body and of nothing else of the player.
 *
 * WHAT THEY DO NOT COVER. Anything a person can see. On a machine without the files of `/Game/PlayerBodies` (git ignores them) the
 * test of the body and the head checks only that the grey figure stays, and says that it skipped the rest.
 */

namespace CataclysmCharacterLookTest
{
	inline ACataclysmPlayerCharacter* SpawnPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Actor = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (State && Actor)
		{
			Actor->SetPlayerState(State);
			Actor->OnRep_PlayerState();
			return Actor;
		}
		return nullptr;
	}

	/** Whether no name stands twice in a list, and every entry has words to show. */
	inline bool IsAListOfItsOwn(TConstArrayView<FCataclysmLookChoice> List)
	{
		TSet<FName> Seen;
		for (const FCataclysmLookChoice& Each : List)
		{
			bool bAlready = false;
			Seen.Add(FName(Each.Name), &bAlready);
			if (bAlready || !Each.Shown || !*Each.Shown)
			{
				return false;
			}
		}
		return true;
	}
}

#define CATACLYSM_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// --------------------------------------------------------------------------
// The record
// --------------------------------------------------------------------------

CATACLYSM_LOOK_TEST(FCataclysmLookDefaultIsTheMiddleManTest, "Cataclysm.CharacterLook.ARecordNobodyFilledIsTheMiddleMan")
{
	// WHAT EVERY CHARACTER SAVED BEFORE THE LOOK EXISTED BECOMES: the decision's fourth judgement, "Until then it is the middle man".
	const FCataclysmCharacterLook Look;
	TestTrue(TEXT("a man"), !Look.IsWoman() && Look.Sex == CataclysmCharacterLook::Man);
	TestEqual(TEXT("180 cm"), Look.HeightCm, 180);
	TestEqual(TEXT("weight in the middle"), Look.Weight, 0.0f);
	TestEqual(TEXT("muscle in the middle"), Look.Muscle, 0.0f);
	TestEqual(TEXT("the face a new man begins with"), Look.Face, FName(TEXT("ManM")));
	TestEqual(TEXT("changed to a woman and back it is the same look"), Look.AsSex(true).Face, CataclysmCharacterLook::DefaultFace(true));
	TestTrue(TEXT("both ways"), Look.AsSex(true).AsSex(false) == Look);
	TestEqual(TEXT("dark brown hair"), Look.HairColour, FName(TEXT("DarkBrown")));
	TestTrue(TEXT("no beard"), Look.Beard.IsNone());
	TestEqual(TEXT("the third skin tone"), Look.SkinTone, FName(CataclysmCharacterLook::SkinTones()[2].Name));
	TestEqual(TEXT("brown eyes"), Look.EyeColour, FName(TEXT("Brown")));
	TestTrue(TEXT("it is the look a new man begins with"), Look == FCataclysmCharacterLook::DefaultFor(false));
	TestTrue(TEXT("and it is allowed as it is"), Look == Look.Allowed());
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookAWomanBeginsTest, "Cataclysm.CharacterLook.ANewWomanIs172CmWithTheUsualWomansFace")
{
	const FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(true);
	TestTrue(TEXT("a woman"), Look.IsWoman());
	TestEqual(TEXT("172 cm"), Look.HeightCm, 172);
	TestEqual(TEXT("the face a new woman begins with"), Look.Face, FName(TEXT("WomanM")));
	TestTrue(TEXT("no beard"), Look.Beard.IsNone());
	TestTrue(TEXT("a hairstyle of the list"), CataclysmCharacterLook::Find(CataclysmCharacterLook::Hairstyles(), Look.Hair) != nullptr);
	TestTrue(TEXT("allowed as it is"), Look == Look.Allowed());
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookOutsideItsLimitsTest, "Cataclysm.CharacterLook.AValueOutsideItsLimitsIsBroughtToTheNearest")
{
	FCataclysmCharacterLook Man;
	Man.HeightCm = 100;
	TestEqual(TEXT("a man too short is 165"), Man.Allowed().HeightCm, 165);
	Man.HeightCm = 300;
	TestEqual(TEXT("a man too tall is 195"), Man.Allowed().HeightCm, 195);
	Man.HeightCm = 171;
	TestEqual(TEXT("a height inside is kept"), Man.Allowed().HeightCm, 171);

	FCataclysmCharacterLook Woman = FCataclysmCharacterLook::DefaultFor(true);
	Woman.HeightCm = 100;
	TestEqual(TEXT("a woman too short is 160"), Woman.Allowed().HeightCm, 160);
	Woman.HeightCm = 300;
	TestEqual(TEXT("a woman too tall is 190"), Woman.Allowed().HeightCm, 190);

	Man.Weight = 5.0f;
	Man.Muscle = -5.0f;
	TestEqual(TEXT("too heavy is 1"), Man.Allowed().Weight, 1.0f);
	TestEqual(TEXT("too little muscle is -1"), Man.Allowed().Muscle, -1.0f);
	Man.Weight = -0.25f;
	TestEqual(TEXT("a weight inside is kept"), Man.Allowed().Weight, -0.25f);
	Man.Weight = std::numeric_limits<float>::quiet_NaN();
	Man.Muscle = std::numeric_limits<float>::infinity();
	TestEqual(TEXT("a weight that is no number is the middle"), Man.Allowed().Weight, 0.0f);
	TestEqual(TEXT("a muscle that is no number is the middle"), Man.Allowed().Muscle, 0.0f);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookUnknownNamesTest, "Cataclysm.CharacterLook.ANameNobodyKnowsBecomesTheDefault")
{
	FCataclysmCharacterLook Look;
	Look.Face = TEXT("Nobody");
	Look.Hair = TEXT("Hat");
	Look.HairColour = TEXT("Green");
	Look.Beard = TEXT("Braided");
	Look.SkinTone = TEXT("Tone9");
	Look.EyeColour = TEXT("Red");
	const FCataclysmCharacterLook Man = Look.Allowed();
	TestTrue(TEXT("every unknown name of a man's is the default's"), Man == FCataclysmCharacterLook());

	Look.Sex = TEXT("Elf");
	TestTrue(TEXT("a sex nobody knows is a man"), Look.Allowed() == FCataclysmCharacterLook());

	// A NAME OF THE LIST IS KEPT, the bald head among them.
	FCataclysmCharacterLook Known;
	Known.Hair = NAME_None;
	Known.Beard = TEXT("Goatee");
	Known.Face = TEXT("ManC");
	Known.EyeColour = TEXT("PaleBlue");
	TestTrue(TEXT("known names are kept"), Known == Known.Allowed());

	// A WOMAN HAS NO BEARD AND A WOMAN'S FACE.
	FCataclysmCharacterLook Woman = Known;
	Woman.Sex = CataclysmCharacterLook::Woman;
	Woman.HeightCm = 172;
	const FCataclysmCharacterLook Held = Woman.Allowed();
	TestTrue(TEXT("a woman's beard is none"), Held.Beard.IsNone());
	TestEqual(TEXT("a man's face on a woman is the usual woman's"), Held.Face, FName(TEXT("WomanM")));
	TestTrue(TEXT("her bald head is kept"), Held.Hair.IsNone());
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookOtherSexTest, "Cataclysm.CharacterLook.TheOtherSexKeepsTheFacesNumberAndHowTallForItsSex")
{
	FCataclysmCharacterLook Man;
	Man.Face = TEXT("ManB");
	Man.HeightCm = 190;
	Man.Beard = TEXT("Stubble");
	Man.Hair = TEXT("M_Mohawk");
	Man.Weight = 0.5f;

	const FCataclysmCharacterLook Woman = Man.AsSex(true);
	TestTrue(TEXT("a woman"), Woman.IsWoman());
	TestEqual(TEXT("the second face"), Woman.Face, FName(TEXT("WomanB")));
	TestEqual(TEXT("ten over the usual, so 182"), Woman.HeightCm, 182);
	TestTrue(TEXT("no beard"), Woman.Beard.IsNone());
	TestEqual(TEXT("the hair is kept"), Woman.Hair, FName(TEXT("M_Mohawk")));
	TestEqual(TEXT("the weight is kept"), Woman.Weight, 0.5f);

	const FCataclysmCharacterLook Back = Woman.AsSex(false);
	TestEqual(TEXT("and back: the second man's face"), Back.Face, FName(TEXT("ManB")));

	// THERE ARE MORE MEN THAN WOMEN: a man's face past her last becomes her last, and never a face that is not hers.
	FCataclysmCharacterLook Sixteenth = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
	Sixteenth.Face = FName(CataclysmCharacterLook::Faces(false).Last().Name);
	TestEqual(TEXT("CONTROL: the sixteenth man is allowed"), Sixteenth.Allowed().Face, Sixteenth.Face);
	TestEqual(TEXT("the sixteenth man as a woman has her last face"), Sixteenth.AsSex(true).Face, FName(CataclysmCharacterLook::Faces(true).Last().Name));
	FCataclysmCharacterLook Thirteenth = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
	Thirteenth.Face = FName(CataclysmCharacterLook::Faces(true).Last().Name);
	TestEqual(TEXT("the thirteenth woman as a man has the thirteenth man's"), Thirteenth.AsSex(false).Face, FName(CataclysmCharacterLook::Faces(false)[12].Name));
	TestEqual(TEXT("and back: 190"), Back.HeightCm, 190);
	TestTrue(TEXT("the beard does not come back"), Back.Beard.IsNone());

	// THE ENDS STAY INSIDE: the shortest man is 15 under the usual, and no woman is under 160.
	Man.HeightCm = 165;
	TestEqual(TEXT("the shortest man as a woman is 160"), Man.AsSex(true).HeightCm, 160);
	TestTrue(TEXT("the same sex changes nothing"), Man.AsSex(false) == Man.Allowed());
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookListsTest, "Cataclysm.CharacterLook.TheListsAreTheAgreedOnes")
{
	using namespace CataclysmCharacterLook;
	TestEqual(TEXT("sixteen men's faces"), Faces(false).Num(), 16);
	TestEqual(TEXT("thirteen women's faces"), Faces(true).Num(), 13);
	// THE THREE THAT STOOD FIRST ARE WHERE THEY WERE: a save holds their names, and a new character begins with the first.
	for (int32 Number = 0; Number < 3; ++Number)
	{
		TestEqual(TEXT("a man of the first three"), FString(Faces(false)[Number].Name), FString(TEXT("Man")) + FString::Chr(static_cast<TCHAR>(TEXT('A') + Number)));
		TestEqual(TEXT("a woman of the first three"), FString(Faces(true)[Number].Name), FString(TEXT("Woman")) + FString::Chr(static_cast<TCHAR>(TEXT('A') + Number)));
	}
	TestEqual(TEXT("the 34 hairstyles of Epic's that are cards, and the bald head"), Hairstyles().Num(), 35);
	TestTrue(TEXT("the bald head is the first"), FName(Hairstyles()[0].Name).IsNone());
	TestEqual(TEXT("seven beards and none"), Beards().Num(), 8);
	TestTrue(TEXT("no beard is the first"), FName(Beards()[0].Name).IsNone());
	TestEqual(TEXT("twelve hair colours"), HairColours().Num(), 12);
	TestEqual(TEXT("eight skin tones"), SkinTones().Num(), 8);
	TestEqual(TEXT("eight eye colours"), EyeColours().Num(), 8);

	for (const TConstArrayView<FCataclysmLookChoice> List : {Faces(false), Faces(true), Hairstyles(), Beards(), HairColours(), SkinTones(), EyeColours()})
	{
		TestTrue(TEXT("no name twice in a list, and words on every button"), CataclysmCharacterLookTest::IsAListOfItsOwn(List));
	}
	// A COLOUR'S BUTTON SHOWS ITS COLOUR, and no two of a list show the same.
	for (const TConstArrayView<FCataclysmLookChoice> List : {HairColours(), SkinTones(), EyeColours()})
	{
		TSet<uint32> Shown;
		for (const FCataclysmLookChoice& Each : List)
		{
			TestEqual(FString::Printf(TEXT("%s has a swatch that is not see-through"), Each.Name), static_cast<int32>(Each.Swatch.A), 255);
			Shown.Add(Each.Swatch.ToPackedARGB());
		}
		TestEqual(TEXT("every swatch of a list is its own colour"), Shown.Num(), List.Num());
	}
	TestTrue(TEXT("a name is found"), Find(HairColours(), FName(TEXT("Auburn"))) != nullptr);
	TestTrue(TEXT("an unknown name is not"), Find(HairColours(), FName(TEXT("Green"))) == nullptr);
	TestEqual(TEXT("Tone3 is the third"), IndexOf(SkinTones(), FName(TEXT("Tone3"))), 2);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookSliderMorphsTest, "Cataclysm.CharacterLook.ASliderSetsOneOfItsTwoMorphTargets")
{
	float Low = -1.0f;
	float High = -1.0f;
	CataclysmCharacterLook::MorphWeights(0.0f, Low, High);
	TestTrue(TEXT("the middle sets neither"), Low == 0.0f && High == 0.0f);
	CataclysmCharacterLook::MorphWeights(0.6f, Low, High);
	TestTrue(TEXT("heavy sets the high one"), Low == 0.0f && High == 0.6f);
	CataclysmCharacterLook::MorphWeights(-0.4f, Low, High);
	TestTrue(TEXT("thin sets the low one"), Low == 0.4f && High == 0.0f);
	CataclysmCharacterLook::MorphWeights(3.0f, Low, High);
	TestTrue(TEXT("no more than the whole of it"), Low == 0.0f && High == 1.0f);
	CataclysmCharacterLook::MorphWeights(-3.0f, Low, High);
	TestTrue(TEXT("nor of the other"), Low == 1.0f && High == 0.0f);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmLookScaleTest, "Cataclysm.CharacterLook.TheHeightIsTheFiguresScale")
{
	FCataclysmCharacterLook Look;
	Look.HeightCm = 195;
	TestEqual(TEXT("195 cm of a figure made 180.5 cm tall"), Look.Scale(), 195.0f / 180.5f);
	Look.HeightCm = 400;
	TestEqual(TEXT("a height outside is the nearest allowed"), Look.Scale(), 195.0f / 180.5f);
	TestEqual(TEXT("a new woman, 172 cm"), FCataclysmCharacterLook::DefaultFor(true).Scale(), 172.0f / 180.5f);
	return true;
}

// --------------------------------------------------------------------------
// The figure
// --------------------------------------------------------------------------

CATACLYSM_LOOK_TEST(FCataclysmFigureHeightIsTheBodysSizeTest, "Cataclysm.PlayerFigure.TheHeightIsTheSizeOfTheBodyAndOfNothingElse")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body))
	{
		const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
		const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		const float Radius = Capsule->GetScaledCapsuleRadius();
		const FVector Feet = Body->GetRelativeLocation();
		const FRotator Turn = Body->GetRelativeRotation();
		const int32 Components = Player->GetComponents().Num();
		TestEqual(TEXT("a body nobody dressed is as large as it was made"), CataclysmPlayerFigure::ScaleOf(*Body), 1.0f);

		FCataclysmCharacterLook Tall;
		Tall.HeightCm = 195;
		Tall.Weight = 1.0f;
		Tall.Muscle = -1.0f;
		CataclysmPlayerFigure::Dress(*Player, *Body, Tall);
		// WHAT DRESSING ADDS, where this machine has the bodies: the head; hair, beard and brows as far as the look has them and their
		// files are here; and in every slot the underclothes the table of worn meshes names, as far as the man's file is on the disk.
		// Nothing else is added, the first time or later.
		int32 Parts = CataclysmPlayerFigure::HeadOf(*Player, *Body) ? 1 : 0;
		Parts += CataclysmPlayerFigure::HairOf(*Player, *Body) ? 1 : 0;
		Parts += CataclysmPlayerFigure::BeardOf(*Player, *Body) ? 1 : 0;
		Parts += CataclysmPlayerFigure::BrowsOf(*Player, *Body) ? 1 : 0;
		int32 Underclothes = 0;
		for (int32 Slot = 0; Slot < static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Count); ++Slot)
		{
			const CataclysmPlayerFigure::FWornMesh* const Row = CataclysmPlayerFigure::UnderclothesIn(static_cast<CataclysmPlayerFigure::EWornSlot>(Slot));
			Underclothes += Row && CataclysmPlayerFigure::HasOwnBodies() && FPackageName::DoesPackageExist(Row->Mans) ? 1 : 0;
		}
		TestEqual(TEXT("dressed once adds the head, the hair and brows it has, the underclothes that are on this machine, and nothing else"),
				  Player->GetComponents().Num(), Components + Parts + Underclothes);
		CataclysmPlayerFigure::Dress(*Player, *Body, Tall); // A slider being dragged: again and again.

		TestTrue(TEXT("the body is 195 / 180.5 of its size, every way"), Body->GetRelativeScale3D().Equals(FVector(195.0 / 180.5), 1.0e-5));
		TestEqual(TEXT("ScaleOf says so"), CataclysmPlayerFigure::ScaleOf(*Body), 195.0f / 180.5f, 1.0e-5f);
		TestTrue(TEXT("its feet are where they stood"), Body->GetRelativeLocation().Equals(Feet, 1.0e-4));
		TestTrue(TEXT("it faces where it faced"), Body->GetRelativeRotation().Equals(Turn, 1.0e-4));
		TestTrue(TEXT("the actor is not scaled"), Player->GetActorScale3D().Equals(FVector::OneVector, 1.0e-6));
		TestEqual(TEXT("the hit zone is as high"), Capsule->GetScaledCapsuleHalfHeight(), HalfHeight);
		TestEqual(TEXT("the hit zone is as wide"), Capsule->GetScaledCapsuleRadius(), Radius);
		TestEqual(TEXT("dressed twice adds nothing"), Player->GetComponents().Num(), Components + Parts + Underclothes);

		// A MESH WITHOUT THE FOUR MORPH TARGETS IS LEFT AS IT IS: the grey figure has none.
		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			TestEqual(TEXT("no morph target is set on a mesh that has none"), Body->GetMorphTargetCurves().Num(), 0);
		}

		// AND A LOOK OUTSIDE ITS LIMITS IS DRAWN AS THE NEAREST.
		FCataclysmCharacterLook Giant;
		Giant.HeightCm = 900;
		CataclysmPlayerFigure::Dress(*Player, *Body, Giant);
		TestEqual(TEXT("no figure is taller than 195 cm"), CataclysmPlayerFigure::ScaleOf(*Body), 195.0f / 180.5f, 1.0e-5f);
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureHeldThingsKeepTheirSizeTest, "Cataclysm.PlayerFigure.WhatAHandHoldsKeepsItsSizeAndItsPlaceInTheHand")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body))
	{
		// THE PLAYER'S HANDS: the static meshes that hang on the body.
		TArray<UStaticMeshComponent*> Hands;
		for (UActorComponent* Each : Player->GetComponents())
		{
			UStaticMeshComponent* Hand = Cast<UStaticMeshComponent>(Each);
			if (Hand && Hand->GetAttachParent() == Body)
			{
				Hands.Add(Hand);
			}
		}
		if (TestTrue(TEXT("the player has a hand that hangs on its body"), Hands.Num() > 0))
		{
			// A WEAPON HELD AWAY FROM ITS OWN MIDDLE, larger than it was made: a greatsword by its grip.
			const FTransform Grip(FRotator(10.0, 20.0, 30.0), FVector(12.0, -40.0, 65.0), FVector(1.5));
			UStaticMeshComponent* Hand = Hands[0];
			Hand->SetRelativeTransform(Grip);
			const FName Socket = Hand->GetAttachSocketName();
			const FVector FromTheHand = Hand->GetComponentLocation() - Body->GetSocketLocation(Socket);

			FCataclysmCharacterLook Look;
			for (const int32 Height : {195, 165, 180, 195, 172, 165, 195})
			{
				Look.HeightCm = Height;
				CataclysmPlayerFigure::Dress(*Player, *Body, Look);
				const FString At = FString::Printf(TEXT(" at %d cm"), Height);
				TestTrue(TEXT("the weapon is as large as it was") + At, Hand->GetComponentScale().Equals(FVector(1.5), 1.0e-3));
				TestTrue(TEXT("and as far from the hand, the same way") + At,
						 (Hand->GetComponentLocation() - Body->GetSocketLocation(Socket)).Equals(FromTheHand, 1.0e-2));
				// WHOEVER PLACES IT ANEW gets the same place from the function made for that.
				TestTrue(TEXT("HeldAtItsOwnSize gives that place") + At,
						 CataclysmPlayerFigure::HeldAtItsOwnSize(*Body, Grip).Equals(Hand->GetRelativeTransform(), 1.0e-3));
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureWearsItsOwnBodyAndHeadTest, "Cataclysm.PlayerFigure.ItWearsTheBodyAndTheHeadOfItsLookAndBothTakeTheSliders")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body))
	{
		const USkeletalMesh* const Grey = Body->GetSkeletalMeshAsset();
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
		Look.Weight = 0.75f;
		Look.Muscle = -0.5f;
		CataclysmPlayerFigure::Dress(*Player, *Body, Look);
		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			// WITHOUT THE FILES THE GREY FIGURE STAYS, and nothing hangs on it that was not there.
			TestTrue(TEXT("the grey figure stays"), Body->GetSkeletalMeshAsset() == Grey);
			TestNull(TEXT("and has no head of its own"), CataclysmPlayerFigure::HeadOf(*Player, *Body));
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the body, the head and their morph targets were not checked"));
		}
		else
		{
			const auto Named = [](const USkeletalMeshComponent* Mesh) { return Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetName() : FString(); };
			USkeletalMeshComponent* const Head = CataclysmPlayerFigure::HeadOf(*Player, *Body);
			TestEqual(TEXT("a man wears the man's body"), Named(Body), FString(TEXT("SKM_Man")));
			if (TestNotNull(TEXT("and a head"), Head))
			{
				TestEqual(TEXT("the head is the face of the look"), Named(Head), TEXT("SKM_") + Look.Face.ToString());
				TestTrue(TEXT("the head takes its bones from the body"), Head->LeaderPoseComponent.Get() == Body);
				for (const USkeletalMeshComponent* const Mesh : {static_cast<const USkeletalMeshComponent*>(Body), static_cast<const USkeletalMeshComponent*>(Head)})
				{
					// EVERY MESH OF THE FIGURE HAS ALL FOUR, or the neck opens when a slider moves.
					for (const FName Morph : {CataclysmCharacterLook::WeightLowMorph, CataclysmCharacterLook::WeightHighMorph, CataclysmCharacterLook::MuscleLowMorph,
											  CataclysmCharacterLook::MuscleHighMorph})
					{
						TestNotNull(*FString::Printf(TEXT("%s has the morph target %s"), *Named(Mesh), *Morph.ToString()), Mesh->GetSkeletalMeshAsset()->FindMorphTarget(Morph));
					}
					TestEqual(*FString::Printf(TEXT("%s: heavier by three quarters"), *Named(Mesh)), Mesh->GetMorphTarget(CataclysmCharacterLook::WeightHighMorph), 0.75f);
					TestEqual(*FString::Printf(TEXT("%s: and not thinner"), *Named(Mesh)), Mesh->GetMorphTarget(CataclysmCharacterLook::WeightLowMorph), 0.0f);
					TestEqual(*FString::Printf(TEXT("%s: softer by a half"), *Named(Mesh)), Mesh->GetMorphTarget(CataclysmCharacterLook::MuscleLowMorph), 0.5f);
				}
			}
			// THE OTHER SEX AND ANOTHER FACE: the same two meshes' places, and no second head.
			const int32 Components = Player->GetComponents().Num();
			FCataclysmCharacterLook Hers = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
			Hers.Face = FName(CataclysmCharacterLook::Faces(/*bWoman=*/true)[2].Name);
			CataclysmPlayerFigure::Dress(*Player, *Body, Hers);
			TestEqual(TEXT("a woman wears the woman's body"), Named(Body), FString(TEXT("SKM_Woman")));
			TestTrue(TEXT("the head is the one it had"), CataclysmPlayerFigure::HeadOf(*Player, *Body) == Head);
			TestEqual(TEXT("and is her third face"), Named(Head), TEXT("SKM_") + Hers.Face.ToString());
			TestEqual(TEXT("nothing was added"), Player->GetComponents().Num(), Components);
			TestEqual(TEXT("the middle of both sliders is no morph target at all"), Body->GetMorphTarget(CataclysmCharacterLook::WeightHighMorph), 0.0f);
			// EVERY FACE OF BOTH LISTS GIVES A FIGURE WITH A HEAD, one whose files are not on this machine too: it wears the first face of its sex.
			for (const bool bWoman : {false, true})
			{
				for (const FCataclysmLookChoice& Face : CataclysmCharacterLook::Faces(bWoman))
				{
					FCataclysmCharacterLook Each = FCataclysmCharacterLook::DefaultFor(bWoman);
					Each.Face = FName(Face.Name);
					CataclysmPlayerFigure::Dress(*Player, *Body, Each);
					TestTrue(FString::Printf(TEXT("with the face %s the figure has a head"), Face.Name), !Named(CataclysmPlayerFigure::HeadOf(*Player, *Body)).IsEmpty());
				}
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureClosesItsHandsTest, "Cataclysm.PlayerFigure.ItsHandsCloseRoundWhatTheyHoldAndTheLeftIsBroughtToAWeaponHeldWithBoth")
{
	// A HAND CLOSES AND OPENS OVER A MOVEMENT'S OWN BLEND, and never past its ends.
	const float Ease = UCataclysmPlayerHandsAnimInstance::EaseSeconds;
	TestEqual(TEXT("half way after half the time"), UCataclysmPlayerHandsAnimInstance::Eased(0.0f, true, Ease * 0.5f), 0.5f);
	TestEqual(TEXT("closed, and no further"), UCataclysmPlayerHandsAnimInstance::Eased(0.9f, true, 1.0f), 1.0f);
	TestEqual(TEXT("open again"), UCataclysmPlayerHandsAnimInstance::Eased(1.0f, false, 1.0f), 0.0f);
	TestEqual(TEXT("no time, no change"), UCataclysmPlayerHandsAnimInstance::Eased(0.4f, true, 0.0f), 0.4f);

	// A BODY WITH MORE ON IT HOLDS ITS ARMS FARTHER FROM ITSELF: every step of a slider above its middle counts, and none below it.
	using FHands = UCataclysmPlayerHandsAnimInstance;
	for (const bool bWoman : {false, true})
	{
		const float (&Out)[3] = bWoman ? FHands::WomansArmsOut : FHands::MansArmsOut;
		const float (&Forward)[3] = bWoman ? FHands::WomansArmsForward : FHands::MansArmsForward;
		TestEqual(TEXT("at the middle of both sliders"), FHands::ArmsOutFor(bWoman, 0.0f, 0.0f), Out[0]);
		TestEqual(TEXT("thin and soft add nothing"), FHands::ArmsOutFor(bWoman, -1.0f, -1.0f), Out[0]);
		TestEqual(TEXT("heavy and strong add both"), FHands::ArmsOutFor(bWoman, 1.0f, 1.0f), Out[0] + Out[1] + Out[2]);
		TestEqual(TEXT("half way to heavy is half of what heavy adds"), FHands::ArmsForwardFor(bWoman, 0.5f, 0.0f), Forward[0] + Forward[1] * 0.5f);
		TestTrue(TEXT("no turn is towards the body"), Out[0] >= 0.0f && Out[1] >= 0.0f && Out[2] >= 0.0f && Forward[0] >= 0.0f && Forward[1] >= 0.0f && Forward[2] >= 0.0f);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body))
	{
		// THE GREY FIGURE HAS NO SUCH HANDS, and telling it is no mistake.
		CataclysmPlayerFigure::HoldsInItsHands(*Body, true, true);
		CataclysmPlayerFigure::MovesWithBothHands(*Body, 1.0f);
		CataclysmPlayerFigure::Dress(*Player, *Body, FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true));
		UCataclysmPlayerHandsAnimInstance* const Hands = Cast<UCataclysmPlayerHandsAnimInstance>(Body->GetPostProcessInstance());
		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			TestNull(TEXT("the grey figure has no hands of this kind"), Hands);
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the hands of a body of our own were not checked"));
		}
		else if (TestNotNull(TEXT("a body of our own has the hands' Blueprint after its movement (tools/generate_slider_bodies.py gives it)"), Hands))
		{
			CataclysmPlayerFigure::HoldsInItsHands(*Body, /*bRight=*/true, /*bLeft=*/false);
			Body->TickAnimation(1.0f, false);
			TestEqual(TEXT("the right hand that holds is closed"), Hands->GripRight, 1.0f);
			TestEqual(TEXT("the left, which holds nothing, is not"), Hands->GripLeft, 0.0f);
			TestEqual(TEXT("and is not brought anywhere"), Hands->BothHands, 0.0f);
			CataclysmPlayerFigure::MovesWithBothHands(*Body, 0.5f);
			Body->TickAnimation(0.25f, false);
			TestEqual(TEXT("in a movement for both hands the left closes"), Hands->GripLeft, 1.0f);
			TestEqual(TEXT("and is brought to the weapon"), Hands->BothHands, 1.0f);
			Body->TickAnimation(0.5f, false);
			Body->TickAnimation(1.0f, false);
			TestEqual(TEXT("after the movement it is let go"), Hands->BothHands, 0.0f);
			TestEqual(TEXT("and opens"), Hands->GripLeft, 0.0f);
			TestEqual(TEXT("the right still holds"), Hands->GripRight, 1.0f);

			// SHE STANDS AS A WOMAN: shoulders lowered, arms nearer, feet nearer; each side the other's mirror.
			TestFalse(TEXT("her shoulders are lowered"), Hands->ShoulderLeft.IsNearlyZero(0.1) || Hands->ShoulderRight.IsNearlyZero(0.1));
			TestFalse(TEXT("her feet stand nearer"), Hands->LegLeft.IsNearlyZero(0.1) || Hands->LegRight.IsNearlyZero(0.1));
			TestTrue(TEXT("a foot is turned back by what its leg was turned"), Hands->FootLeft.Quaternion().Equals(Hands->LegLeft.Quaternion().Inverse(), 1.0e-4));
			TestEqual(TEXT("left and right are turned as far"), static_cast<float>(Hands->ShoulderLeft.Quaternion().GetAngle()),
					  static_cast<float>(Hands->ShoulderRight.Quaternion().GetAngle()), 0.01f);
			CataclysmPlayerFigure::Dress(*Player, *Body, FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false));
			const UCataclysmPlayerHandsAnimInstance* const His = Cast<UCataclysmPlayerHandsAnimInstance>(Body->GetPostProcessInstance());
			if (TestNotNull(TEXT("the man's body has hands of its own too"), His))
			{
				Body->TickAnimation(1.0f, false);
				TestTrue(TEXT("a man of middle weight stands as the clips have him"),
						 His->ShoulderLeft.IsNearlyZero(0.01) && His->ArmLeft.IsNearlyZero(0.01) && His->LegLeft.IsNearlyZero(0.01) && His->FootRight.IsNearlyZero(0.01));
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureWearsEveryFaceTest, "Cataclysm.PlayerFigure.EveryFaceOfBothListsIsOnTheFigureWithItsOwnHeadSkinAndBrows")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body))
	{
		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: no face's head, skin or brows was checked"));
		}
		else
		{
			const auto Named = [](const USkeletalMeshComponent* Mesh) { return Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetName() : FString(); };
			double Longest = 0.0;
			FString Slowest;
			for (const bool bWoman : {false, true})
			{
				FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(bWoman);
				CataclysmPlayerFigure::Dress(*Player, *Body, Look); // The body, the hair and the first face: what is loaded before a click.
				for (const FCataclysmLookChoice& Each : CataclysmCharacterLook::Faces(bWoman))
				{
					const FString Face(Each.Name);
					Look.Face = FName(Each.Name);
					// A CLICK ON A FACE'S BUTTON IS THIS CALL: what it has not worn yet is loaded inside it, and the player waits for that.
					const double Began = FPlatformTime::Seconds();
					CataclysmPlayerFigure::Dress(*Player, *Body, Look);
					const double Took = FPlatformTime::Seconds() - Began;
					if (Took > Longest)
					{
						Longest = Took;
						Slowest = Face;
					}
					const USkeletalMeshComponent* const Head = CataclysmPlayerFigure::HeadOf(*Player, *Body);
					TestEqual(*FString::Printf(TEXT("%s: the head is the face's own"), *Face), Named(Head), TEXT("SKM_") + Face);
					TestEqual(*FString::Printf(TEXT("%s: the brows are the face's own"), *Face), Named(CataclysmPlayerFigure::BrowsOf(*Player, *Body)), TEXT("SKM_Brows_") + Face);
					// THE SKIN ON THE HEAD IS AN INSTANCE OF THE FACE'S OWN, in the look's tone: a head without one is drawn grey.
					FString Skin;
					const TArray<FName> Places = Head ? Head->GetMaterialSlotNames() : TArray<FName>();
					for (int32 Index = 0; Index < Places.Num() && Skin.IsEmpty(); ++Index)
					{
						const UMaterialInstance* const Worn = Places[Index].ToString().Contains(TEXT("PlayerHeadSkin")) ? Cast<UMaterialInstance>(Head->GetMaterial(Index)) : nullptr;
						Skin = Worn && Worn->Parent ? Worn->Parent->GetName() : FString();
					}
					TestEqual(*FString::Printf(TEXT("%s: the head wears the face's skin in the look's tone"), *Face), Skin,
							  FString::Printf(TEXT("MI_%s_Head_%s"), *Face, *Look.SkinTone.ToString()));
					for (const FName Morph : {CataclysmCharacterLook::WeightLowMorph, CataclysmCharacterLook::WeightHighMorph, CataclysmCharacterLook::MuscleLowMorph,
											  CataclysmCharacterLook::MuscleHighMorph})
					{
						TestTrue(*FString::Printf(TEXT("%s: the head has the morph target %s"), *Face, *Morph.ToString()),
								 Head && Head->GetSkeletalMeshAsset() && Head->GetSkeletalMeshAsset()->FindMorphTarget(Morph) != nullptr);
					}
				}
			}
			// NOT A LIMIT: the editor reads files the packaged game has cooked, so this is the larger of the two. It is logged to be read.
			UE_LOG(LogCataclysm, Display, TEXT("FACE CLICK: the slowest first click on a face took %.0f ms (%s), in the editor"), Longest * 1000.0, *Slowest);
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureWearsUnderclothesTest, "Cataclysm.PlayerFigure.ItWearsTheUnderclothesAndEveryMeshItIsSeenInIsGiven")
{
	using namespace CataclysmPlayerFigure;
	// THE TABLE: every row has a mesh for each sex, and a slot has at most one piece of underclothes.
	TSet<FString> Names;
	int32 Underclothes[static_cast<int32>(EWornSlot::Count)] = {};
	for (const FWornMesh& Row : WornMeshes())
	{
		TestTrue(FString::Printf(TEXT("%s has a mesh for the man and one for the woman, and they are two"), Row.Name),
				 Row.Mans && Row.Womans && FCString::Strcmp(Row.Mans, Row.Womans) != 0);
		TestTrue(FString::Printf(TEXT("%s is in a slot"), Row.Name), Row.Slot < EWornSlot::Count);
		TestFalse(FString::Printf(TEXT("%s is named once"), Row.Name), Names.Contains(Row.Name));
		Names.Add(Row.Name);
		Underclothes[static_cast<int32>(Row.Slot)] += Row.bUnderclothes ? 1 : 0;
	}
	for (int32 Slot = 0; Slot < static_cast<int32>(EWornSlot::Count); ++Slot)
	{
		TestTrue(TEXT("a slot has at most one piece of underclothes"), Underclothes[Slot] <= 1);
		TestEqual(TEXT("and that one is what `UnderclothesIn` gives"), UnderclothesIn(static_cast<EWornSlot>(Slot)) != nullptr, Underclothes[Slot] == 1);
	}
	// A PERSON IS ALWAYS AT LEAST IN UNDERCLOTHES: trunk and hips are covered.
	const FWornMesh* const Shirt = UnderclothesIn(EWornSlot::Chest);
	const FWornMesh* const Trousers = UnderclothesIn(EWornSlot::Pants);
	if (TestNotNull(TEXT("there is a shirt for a chest that wears nothing"), Shirt) && TestNotNull(TEXT("and trousers"), Trousers))
	{
		TestEqual(TEXT("the shirt hides the trunk below its slit and armholes, and not the chest, the neck or the arms"), Shirt->Hides, SkinBit(ESkinPlace::Trunk));
		TestEqual(TEXT("the trousers hide hips, thighs and knees"), Trousers->Hides, SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees));
	}
	if (const FWornMesh* const Wraps = UnderclothesIn(EWornSlot::Boots); TestNotNull(TEXT("and wraps"), Wraps))
	{
		TestEqual(TEXT("the wraps hide nothing: the shins show above their upper edge"), Wraps->Hides, 0u);
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body))
	{
		TestTrue(TEXT("a body nobody dressed is the one mesh it is seen in"), Meshes(*Player, *Body) == TArray<USkeletalMeshComponent*>{Body});
		FCataclysmCharacterLook Hers = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
		Hers.Weight = 1.0f;
		Dress(*Player, *Body, Hers);
		const bool bLinen = Shirt && FPackageName::DoesPackageExist(Shirt->Womans) && FPackageName::DoesPackageExist(Shirt->Mans);
		if (!HasOwnBodies())
		{
			TestTrue(TEXT("the grey figure is the one mesh it is seen in, dressed or not"), Meshes(*Player, *Body) == TArray<USkeletalMeshComponent*>{Body});
			TestNull(TEXT("and wears nothing"), WornIn(*Player, *Body, EWornSlot::Chest));
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: what a body of our own wears and every mesh it is seen in were not checked"));
		}
		else
		{
			const TArray<USkeletalMeshComponent*> All = Meshes(*Player, *Body);
			TestTrue(TEXT("the body comes first"), All.Num() > 0 && All[0] == Body);
			TestTrue(TEXT("**THE HEAD IS ONE OF THE MESHES THE FIGURE IS SEEN IN**"), All.Contains(HeadOf(*Player, *Body)) && HeadOf(*Player, *Body) != nullptr);
			for (USkeletalMeshComponent* const Mesh : All)
			{
				TestTrue(TEXT("every mesh has a model and is seen"), Mesh && Mesh->GetSkeletalMeshAsset() && Mesh->IsVisible());
				TestTrue(TEXT("and every one but the body takes its pose from the body"), Mesh == Body || Mesh->LeaderPoseComponent.Get() == Body);
			}
			TestEqual(TEXT("no mesh is given twice"), TSet<USkeletalMeshComponent*>(All).Num(), All.Num());
			if (!bLinen)
			{
				TestNull(TEXT("without the linen's files nothing is worn"), WornIn(*Player, *Body, EWornSlot::Chest));
				CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/Models/PlayerGear/Linen are not on this machine: the underclothes on a body of our own were not checked"));
			}
			else
			{
				for (const EWornSlot Slot : {EWornSlot::Chest, EWornSlot::Pants, EWornSlot::Boots})
				{
					USkeletalMeshComponent* const Piece = WornIn(*Player, *Body, Slot);
					const FWornMesh* const Row = UnderclothesIn(Slot);
					if (TestNotNull(TEXT("**A SLOT THAT SHOWS NO MODEL OF ITS OWN WEARS ITS UNDERCLOTHES**"), Piece) && TestNotNull(TEXT("its row"), Row))
					{
						TestEqual(TEXT("a woman wears the woman's piece"), Piece->GetSkeletalMeshAsset()->GetPathName(), FString(Row->Womans) + TEXT(".") + FPackageName::GetShortName(Row->Womans));
						TestTrue(TEXT("**EVERY PIECE WORN IS ONE OF THE MESHES THE FIGURE IS SEEN IN**"), All.Contains(Piece));
						TestEqual(TEXT("a piece takes the body's weight"), Piece->GetMorphTarget(CataclysmCharacterLook::WeightHighMorph), Body->GetMorphTarget(CataclysmCharacterLook::WeightHighMorph));
						TestEqual(TEXT("which is the heavy end here"), Piece->GetMorphTarget(CataclysmCharacterLook::WeightHighMorph), 1.0f);
					}
				}
				TestNull(TEXT("a slot without underclothes is bare"), WornIn(*Player, *Body, EWornSlot::Head));
				// DRESSED AGAIN, AND AS A MAN: what is there is changed, and nothing is added twice.
				Dress(*Player, *Body, Hers);
				TestEqual(TEXT("dressed again, the figure is seen in as many meshes"), Meshes(*Player, *Body).Num(), All.Num());
				Dress(*Player, *Body, FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false));
				if (USkeletalMeshComponent* const His = WornIn(*Player, *Body, EWornSlot::Chest); TestNotNull(TEXT("a man wears a shirt too"), His))
				{
					TestTrue(TEXT("**AND IT IS THE MAN'S**"), His->GetSkeletalMeshAsset()->GetPathName().StartsWith(Shirt->Mans));
				}
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureHidesSkinTest, "Cataclysm.PlayerFigure.SkinUnderAPieceIsNotDrawnOnAnyLevelOfDetailAndNothingElseIsHidden")
{
	using namespace CataclysmPlayerFigure;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	USkeletalMesh* const Asset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!Asset || Asset->GetMaterials().Num() < 2 || !Asset->GetResourceForRendering())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's body has no model with two material places on this machine: hiding places of its skin was not checked"));
		return true;
	}
	// ANY BODY SERVES: its first two material places are named as two places of a skin for the length of this test.
	TArray<FSkeletalMaterial>& Places = Asset->GetMaterials();
	const TArray<FSkeletalMaterial> Were = Places;
	ON_SCOPE_EXIT { Asset->GetMaterials() = Were; };
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		Places[Index].MaterialSlotName = Index == 0 ? FName(TEXT("PlayerBodySkin_Thighs")) : Index == 1 ? FName(TEXT("PlayerBodySkin_feet.001")) : FName(*FString::Printf(TEXT("Other%d"), Index));
	}
	const FSkeletalMeshRenderData& Data = *Asset->GetResourceForRendering();
	// Which material places a level draws nothing of: by the engine's own list of that level.
	const auto HiddenAt = [Body](const int32 Level, const int32 Material)
	{ return Body->LODInfo.IsValidIndex(Level) && Body->LODInfo[Level].HiddenMaterials.IsValidIndex(Material) && Body->LODInfo[Level].HiddenMaterials[Material]; };
	const auto MaterialOf = [Asset, &Data](const int32 Level, const int32 Section)
	{
		const FSkeletalMeshLODInfo* const Info = Asset->GetLODInfo(Level);
		return Info && Info->LODMaterialMap.IsValidIndex(Section) && Info->LODMaterialMap[Section] != INDEX_NONE ? Info->LODMaterialMap[Section]
																												   : static_cast<int32>(Data.LODRenderData[Level].RenderSections[Section].MaterialIndex);
	};
	TestEqual(TEXT("CONTROL: nothing is hidden before anybody asked"), HiddenSkin(*Body), 0u);
	TestEqual(TEXT("a place's name is read whatever its case, and Blender's number behind it is no part of it"), FString(NameOf(ESkinPlace::Feet)), FString(TEXT("Feet")));

	HideSkin(*Body, SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Neck));
	TestEqual(TEXT("**THE THIGHS ARE NOT DRAWN, and a place this body does not have changes nothing**"), HiddenSkin(*Body), SkinBit(ESkinPlace::Thighs));
	int32 Seen = 0;
	for (int32 Level = 0; Level < Data.LODRenderData.Num(); ++Level)
	{
		for (int32 Section = 0; Section < Data.LODRenderData[Level].RenderSections.Num(); ++Section)
		{
			const int32 Material = MaterialOf(Level, Section);
			TestEqual(FString::Printf(TEXT("**LEVEL %d, SECTION %d (material place %d): ONLY THE THIGHS ARE HIDDEN**"), Level, Section, Material), HiddenAt(Level, Material), Material == 0);
			++Seen;
		}
	}
	TestTrue(TEXT("CONTROL: the body has sections to look at"), Seen > 0);

	HideSkin(*Body, ~0u);
	TestEqual(TEXT("every place of the skin this body has can be hidden"), HiddenSkin(*Body), SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Feet));
	for (int32 Level = 0; Level < Data.LODRenderData.Num(); ++Level)
	{
		for (int32 Material = 2; Material < Places.Num(); ++Material)
		{
			TestFalse(FString::Printf(TEXT("**A MATERIAL PLACE THAT IS NO PLACE OF THE SKIN IS NEVER HIDDEN (level %d, place %d)**"), Level, Material), HiddenAt(Level, Material));
		}
	}
	HideSkin(*Body, SkinBit(ESkinPlace::Feet));
	TestEqual(TEXT("**WHAT IS NO LONGER COVERED IS DRAWN AGAIN**"), HiddenSkin(*Body), SkinBit(ESkinPlace::Feet));
	HideSkin(*Body, 0u);
	TestEqual(TEXT("and with nothing worn the whole skin is drawn"), HiddenSkin(*Body), 0u);
	return true;
}

CATACLYSM_LOOK_TEST(FCataclysmFigureHeadsNeckTest, "Cataclysm.PlayerFigure.TheHeadsNeckWearsTheHeadsSkinAndIsHiddenWithTheBodysNeck")
{
	using namespace CataclysmPlayerFigure;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = CataclysmCharacterLookTest::SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (!TestNotNull(TEXT("a player with a body"), Body))
	{
		return false;
	}
	const FCataclysmCharacterLook His = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
	Dress(*Player, *Body, His);
	USkeletalMeshComponent* const Head = HeadOf(*Player, *Body);
	USkeletalMesh* const Asset = Head ? Head->GetSkeletalMeshAsset() : nullptr;
	if (!Asset || Asset->GetMaterials().Num() < 2 || !Asset->GetResourceForRendering())
	{
		// WITHOUT A HEAD, HIDING THE NECK MUST STILL BE SAFE to ask of the grey figure.
		HideSkin(*Body, SkinBit(ESkinPlace::Neck));
		HideSkin(*Body, 0u);
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the skin places of a head were not checked"));
		return true;
	}
	// THE HEAD'S OWN PLACE FOR THE NECK'S BASE, or, on a head that is not cut yet, its last place that is no skin, named so for the length of this test.
	TArray<FSkeletalMaterial>& Places = Asset->GetMaterials();
	const TArray<FSkeletalMaterial> Were = Places;
	ON_SCOPE_EXIT { Asset->GetMaterials() = Were; };
	const auto Named = [&Places](const TCHAR* const Holds)
	{
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			if (Places[Index].MaterialSlotName.ToString().Contains(Holds))
			{
				return Index;
			}
		}
		return static_cast<int32>(INDEX_NONE);
	};
	if (!TestTrue(TEXT("set-up: the head has a place of its skin"), Named(TEXT("PlayerHeadSkin")) != INDEX_NONE))
	{
		return false;
	}
	int32 Neck = Named(TEXT("PlayerHeadSkin_Neck"));
	if (Neck == INDEX_NONE)
	{
		for (int32 Index = Places.Num() - 1; Index >= 0 && Neck == INDEX_NONE; --Index)
		{
			Neck = Places[Index].MaterialSlotName.ToString().Contains(TEXT("PlayerHeadSkin")) ? INDEX_NONE : Index;
		}
		if (!TestTrue(TEXT("set-up: the head has a place that is no skin"), Neck != INDEX_NONE))
		{
			return false;
		}
		Places[Neck].MaterialSlotName = FName(TEXT("PlayerHeadSkin_Neck"));
	}
	int32 Skin = INDEX_NONE;
	for (int32 Index = 0; Index < Places.Num() && Skin == INDEX_NONE; ++Index)
	{
		Skin = Index != Neck && Places[Index].MaterialSlotName.ToString().Contains(TEXT("PlayerHeadSkin")) ? Index : INDEX_NONE;
	}
	if (!TestTrue(TEXT("set-up: the face is another place than the neck's base"), Skin != INDEX_NONE))
	{
		return false;
	}

	// DRESSED AGAIN, as a slider being dragged does it: both places wear the one instance whose numbers are the tone's and the hair's.
	Dress(*Player, *Body, His);
	UMaterialInterface* const Worn = Head->GetMaterial(Skin);
	TestNotNull(TEXT("the head's skin wears a material"), Worn);
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		if (Places[Index].MaterialSlotName.ToString().Contains(TEXT("PlayerHeadSkin")))
		{
			TestTrue(FString::Printf(TEXT("**EVERY PLACE OF THE HEAD'S SKIN WEARS THE SAME INSTANCE (place %d, %s)**"), Index, *Places[Index].MaterialSlotName.ToString()),
					 Head->GetMaterial(Index) == Worn);
		}
	}

	const FSkeletalMeshRenderData& Data = *Asset->GetResourceForRendering();
	const auto HiddenAt = [Head](const int32 Level, const int32 Material)
	{ return Head->LODInfo.IsValidIndex(Level) && Head->LODInfo[Level].HiddenMaterials.IsValidIndex(Material) && Head->LODInfo[Level].HiddenMaterials[Material]; };
	const auto Check = [this, Asset, &Data, &HiddenAt, Neck](const TCHAR* const When, const bool bNeckHidden)
	{
		int32 Seen = 0;
		for (int32 Level = 0; Level < Data.LODRenderData.Num(); ++Level)
		{
			const FSkeletalMeshLODInfo* const Info = Asset->GetLODInfo(Level);
			for (int32 Section = 0; Section < Data.LODRenderData[Level].RenderSections.Num(); ++Section)
			{
				const int32 Material = Info && Info->LODMaterialMap.IsValidIndex(Section) && Info->LODMaterialMap[Section] != INDEX_NONE
					? Info->LODMaterialMap[Section] : static_cast<int32>(Data.LODRenderData[Level].RenderSections[Section].MaterialIndex);
				TestEqual(FString::Printf(TEXT("**%s, THE HEAD'S LEVEL %d, SECTION %d (material place %d)**"), When, Level, Section, Material), HiddenAt(Level, Material),
						  bNeckHidden && Material == Neck);
				Seen += Material == Neck ? 1 : 0;
			}
		}
		return Seen;
	};
	// WHATEVER THE UNDERCLOTHES HID STAYS OUT OF THE QUESTION: the head is asked alone, with the neck and with nothing.
	HideSkin(*Body, 0u);
	Check(TEXT("CONTROL: NOTHING OF THE HEAD IS HIDDEN WITH NOTHING ASKED"), false);
	HideSkin(*Body, SkinBit(ESkinPlace::Neck));
	TestTrue(TEXT("CONTROL: the neck's base has sections to look at"), Check(TEXT("WITH THE NECK HIDDEN ONLY THE HEAD'S NECK PLACE IS NOT DRAWN"), true) > 0);
	HideSkin(*Body, ~0u & ~SkinBit(ESkinPlace::Neck));
	Check(TEXT("WITH EVERY PLACE BUT THE NECK HIDDEN THE HEAD IS DRAWN WHOLE"), false);
	HideSkin(*Body, 0u);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
