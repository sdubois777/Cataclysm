// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The gear a figure wears (`CataclysmPlayerFigure::WornMeshes`, `ShownFor`, `Dress`). The owner, 2026-12-25: the player's character
 * wears what is equipped.
 *
 * WHAT THESE GUARD. That every row is whole; that an item base shows its look's piece, another look's until its own is made, or
 * nothing of its own; that a figure dressed in the iron set wears each piece in its slot, draws no skin under a piece that covers
 * it whole, draws the skin a row covers in the row's cloth, and shows nothing of the head under the closed helm but the neck; that
 * what is taken off gives the linen and the skin back; that a copy of the figure hides what the figure hides; and that a change of
 * gear dresses the player at once and leaves the capsule as it was.
 *
 * WHAT THEY DO NOT COVER. How a piece looks and whether it cuts through another in movement: that is for a film. Without the files
 * of `/Game/PlayerBodies` (git ignores them) or of the iron set, the half that needs them is reported as skipped.
 */

namespace CataclysmWornGearTest
{
	using namespace CataclysmPlayerFigure;

	const TCHAR* const WholeSet[] = {TEXT("Head_Helm"),	 TEXT("Shoulders_Pauldrons"), TEXT("Chest_Cuirass"), TEXT("Gloves_Gauntlets"),
									 TEXT("Belt_Cinch"), TEXT("Pants_Greaves"),		  TEXT("Boots_Sabatons")};

	inline FWorn WornOfThe(const TConstArrayView<const TCHAR*> Bases)
	{
		TArray<FWornBase> Names;
		for (const TCHAR* const Base : Bases)
		{
			Names.Emplace(FName(Base));
		}
		return WornOf(Names);
	}

	inline ACataclysmPlayerCharacter* SpawnPossessedPlayer(UWorld* World)
	{
		ACataclysmPlayerState* PlayerState = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (!PlayerState || !Controller || !Character)
		{
			return nullptr;
		}
		Controller->SetPlayerState(PlayerState);
		Controller->Possess(Character);
		return Character;
	}

	/** Whether the body, the linen and every piece of the iron set are on this machine, for both sexes. */
	inline bool TheIronSetIsHere()
	{
		bool bAll = HasOwnBodies();
		for (const FWornMesh& Row : WornMeshes())
		{
			bAll = bAll && FPackageName::DoesPackageExist(Row.Mans) && FPackageName::DoesPackageExist(Row.Womans) && (!Row.Cover || FPackageName::DoesPackageExist(Row.Cover));
		}
		return bAll;
	}

	/** The package of what the figure wears in a slot, or nothing. */
	inline FString InSlot(const ACataclysmPlayerCharacter& Player, const EWornSlot Slot)
	{
		const USkeletalMeshComponent* const Piece = WornIn(Player, *Player.GetMesh(), Slot);
		return Piece ? Piece->GetSkeletalMeshAsset()->GetPackage()->GetName() : FString();
	}

	/** The package of the material a place of the body's skin is drawn in, or nothing for a body without that place. */
	inline FString SkinWears(const USkeletalMeshComponent& Body, const ESkinPlace Place)
	{
		const FString Wanted = FString(TEXT("PlayerBodySkin_")) + NameOf(Place);
		const TArray<FName> Places = Body.GetMaterialSlotNames();
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			if (Places[Index].ToString().Contains(Wanted))
			{
				const UMaterialInterface* const Worn = Body.GetMaterial(Index);
				return Worn ? Worn->GetPackage()->GetName() : FString();
			}
		}
		return FString();
	}

	/** How many material places of a mesh are not drawn, on its nearest level of detail. */
	inline int32 PlacesNotDrawn(const USkeletalMeshComponent& Mesh)
	{
		int32 Hidden = 0;
		for (int32 Place = 0; Mesh.LODInfo.IsValidIndex(0) && Place < Mesh.LODInfo[0].HiddenMaterials.Num(); ++Place)
		{
			Hidden += Mesh.LODInfo[0].HiddenMaterials[Place] ? 1 : 0;
		}
		return Hidden;
	}
}

#define CATACLYSM_WORN_GEAR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_WORN_GEAR_TEST(FCataclysmWornGearRowsTest, "Cataclysm.WornGear.EveryRowIsWholeAndABaseShowsItsPieceAnotherLooksOrTheLinen")
{
	using namespace CataclysmPlayerFigure;
	int32 Iron = 0;
	for (const FWornMesh& Row : WornMeshes())
	{
		TestEqual(FString::Printf(TEXT("%s covers skin exactly when it names what it covers it in"), Row.Name), Row.Covers != 0u, Row.Cover != nullptr);
		TestEqual(FString::Printf(TEXT("%s does not hide a place it covers"), Row.Name), Row.Hides & Row.Covers, 0u);
		TestTrue(FString::Printf(TEXT("only a piece on the head says what is seen of the head: %s"), Row.Name), Row.Slot == EWornSlot::Head || Row.Head == EWornHead::Seen);
		TestEqual(FString::Printf(TEXT("%s is found by its name"), Row.Name), PieceNamed(FName(Row.Name)), &Row);
		Iron += FString(Row.Name).StartsWith(TEXT("Iron_")) ? 1 : 0;
	}
	TestEqual(TEXT("the iron set is a piece for each of the seven slots"), Iron, static_cast<int32>(EWornSlot::Count));
	TestNull(TEXT("a name nobody gave is no piece"), PieceNamed(FName(TEXT("Iron_Cape"))));

	bool bKnown = false;
	const FWornMesh* const Helm = ShownFor(FName(TEXT("Head_Helm")), &bKnown);
	if (TestNotNull(TEXT("**THE HELM SHOWS ITS PIECE**"), Helm))
	{
		TestTrue(TEXT("which is the iron set's, on the head, and closed"), FString(Helm->Name) == TEXT("Iron_Head") && Helm->Slot == EWornSlot::Head && Helm->Head == EWornHead::Nothing);
	}
	TestTrue(TEXT("and its base is known"), bKnown);
	const FWornMesh* const Chest = ShownFor(FName(TEXT("Chest_Cuirass")));
	if (TestNotNull(TEXT("the cuirass shows its piece"), Chest))
	{
		TestEqual(TEXT("**THE CHEST HIDES THE TRUNK ALONE**"), Chest->Hides, SkinBit(ESkinPlace::Trunk));
		TestEqual(TEXT("**AND COVERS CHEST AND UPPER ARMS: an armpit under mail is never skin**"), Chest->Covers, SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::UpperArms));
	}
	if (const FWornMesh* const Gloves = ShownFor(FName(TEXT("Gloves_Gauntlets"))); TestNotNull(TEXT("the gauntlets show their piece"), Gloves))
	{
		TestEqual(TEXT("the gauntlets cover the hands in the gloves' leather"), Gloves->Covers, SkinBit(ESkinPlace::Hands));
		TestEqual(TEXT("and hide the wrists"), Gloves->Hides, SkinBit(ESkinPlace::Wrists));
	}
	TestTrue(TEXT("**NO BASE OF MAIL OR SHELL SHOWS THE IRON SET'S PIECE ANY MORE**"), ShownFor(FName(TEXT("Chest_Hauberk"))) != Chest && ShownFor(FName(TEXT("Head_Casque"))) != Helm);
	bKnown = true;
	TestNull(TEXT("a weapon shows no piece"), ShownFor(FName(TEXT("Weapon_Dagger")), &bKnown));
	TestFalse(TEXT("CONTROL: and its base is not one of the table's"), bKnown);

	const FWorn Mixed = CataclysmWornGearTest::WornOfThe({TEXT("Head_Helm"), TEXT("Boots_Sabatons"), TEXT("Weapon_Dagger")});
	TestEqual(TEXT("what is worn goes into its piece's slot"), Mixed.In[static_cast<int32>(EWornSlot::Head)], Helm);
	TestNull(TEXT("a slot with no base on is left to the underclothes"), Mixed.In[static_cast<int32>(EWornSlot::Chest)]);
	TestEqual(TEXT("the sabatons are on the feet"), Mixed.In[static_cast<int32>(EWornSlot::Boots)], PieceNamed(FName(TEXT("Iron_Boots"))));
	TestNull(TEXT("and nothing is on the hands"), Mixed.In[static_cast<int32>(EWornSlot::Hands)]);

	// THE SECOND, THE THIRD AND THE FOURTH SET.
	const FWornMesh* const Visage = ShownFor(FName(TEXT("Head_Visage")));
	TestTrue(TEXT("**THE VISAGE SHOWS THE MAIL SET'S HELM, WHICH IS CLOSED**"), Visage && Visage == PieceNamed(FName(TEXT("Mail_Head"))) && Visage->Head == EWornHead::Nothing);
	const FWornMesh* const Vambraces = ShownFor(FName(TEXT("Gloves_Vambraces")));
	TestTrue(TEXT("its gloves are whole: the hands under them are not drawn"), Vambraces && Vambraces == PieceNamed(FName(TEXT("Mail_Hands"))) && (Vambraces->Hides & SkinBit(ESkinPlace::Hands)) != 0u);
	const FWornMesh* const Hood = ShownFor(FName(TEXT("Head_Hood")));
	TestTrue(TEXT("**THE HOOD SHOWS THE LEATHER'S AND TAKES HAIR AND BROWS, NOT THE FACE**"), Hood && Hood == PieceNamed(FName(TEXT("Leather_Head"))) && Hood->Head == EWornHead::NoHairNoBrows);
	const FWornMesh* const Circlet = ShownFor(FName(TEXT("Head_Circlet")));
	TestTrue(TEXT("the circlet leaves the head as it is"), Circlet && Circlet == PieceNamed(FName(TEXT("Robes_Head"))) && Circlet->Head == EWornHead::Seen);
	// THE FIFTH: all seven of its own, and a beard is seen under its casque.
	const TCHAR* const OfShell[][2] = {{TEXT("Head_Casque"), TEXT("Shell_Head")}, {TEXT("Shoulders_Spaulders"), TEXT("Shell_Shoulders")}, {TEXT("Chest_Carapace"), TEXT("Shell_Chest")},
		{TEXT("Gloves_Cerements"), TEXT("Shell_Hands")}, {TEXT("Belt_Baldric"), TEXT("Shell_Belt")}, {TEXT("Pants_Faulds"), TEXT("Shell_Pants")}, {TEXT("Boots_Treads"), TEXT("Shell_Boots")}};
	for (const TCHAR* const* const Pair : OfShell)
	{
		const FWornMesh* const Piece = ShownFor(FName(Pair[0]));
		TestTrue(FString::Printf(TEXT("%s shows %s"), Pair[0], Pair[1]), Piece && Piece == PieceNamed(FName(Pair[1])));
	}
	const FWornMesh* const Casque = ShownFor(FName(TEXT("Head_Casque")));
	TestTrue(TEXT("**THE CASQUE TAKES THE HAIR ALONE: brows, face and beard stay**"), Casque && Casque->Head == EWornHead::NoHair);
	const FWornMesh* const Carapace = ShownFor(FName(TEXT("Chest_Carapace")));
	TestTrue(TEXT("**UNDER THE CARAPACE THE UPPER ARMS ARE COVERED, NOT LEFT OUT: between jerkin and sleeve one can look in**"),
		Carapace && Carapace->Covers == (SkinBit(ESkinPlace::Chest) | SkinBit(ESkinPlace::UpperArms)) && Carapace->Hides == (SkinBit(ESkinPlace::Trunk) | SkinBit(ESkinPlace::Forearms)));
	// THE SIXTH, and the last that showed the linen.
	const TCHAR* const OfBone[][2] = {{TEXT("Head_Diadem"), TEXT("Bone_Head")}, {TEXT("Shoulders_Shawl"), TEXT("Bone_Shoulders")}, {TEXT("Chest_Bonecoat"), TEXT("Bone_Chest")}, {TEXT("Gloves_Bindings"), TEXT("Bone_Hands")},
		{TEXT("Belt_Cord"), TEXT("Bone_Belt")}, {TEXT("Pants_Wrappings"), TEXT("Bone_Pants")}, {TEXT("Boots_Footwraps"), TEXT("Bone_Boots")}};
	for (const TCHAR* const* const Pair : OfBone)
	{
		const FWornMesh* const Piece = ShownFor(FName(Pair[0]));
		TestTrue(FString::Printf(TEXT("%s shows %s"), Pair[0], Pair[1]), Piece && Piece == PieceNamed(FName(Pair[1])));
	}
	const FWornMesh* const Diadem = ShownFor(FName(TEXT("Head_Diadem")));
	TestTrue(TEXT("**THE DIADEM TAKES NOTHING OF THE HEAD AWAY**"), Diadem && Diadem->Head == EWornHead::Seen);
	const int32 Hands = static_cast<int32>(EWornSlot::Hands);
	TestEqual(TEXT("**UNDER THE ROBES' COAT THE HANDWRAPS ARE THE SHORT ONES**"),
		CataclysmWornGearTest::WornOfThe({TEXT("Gloves_Handwraps"), TEXT("Chest_Vestment")}).In[Hands], PieceNamed(FName(TEXT("Robes_Hands"))));
	TestEqual(TEXT("**WITHOUT IT THEY REACH TO BELOW THE ELBOW**"), CataclysmWornGearTest::WornOfThe({TEXT("Gloves_Handwraps")}).In[Hands], PieceNamed(FName(TEXT("RobesBare_Hands"))));
	TestEqual(TEXT("and over another look's chest as well"), CataclysmWornGearTest::WornOfThe({TEXT("Chest_Cuirass"), TEXT("Gloves_Handwraps")}).In[Hands], PieceNamed(FName(TEXT("RobesBare_Hands"))));
	TestEqual(TEXT("CONTROL: another look's gloves stay what they are"), CataclysmWornGearTest::WornOfThe({TEXT("Gloves_Grips")}).In[Hands], PieceNamed(FName(TEXT("Leather_Hands"))));
	return true;
}

CATACLYSM_WORN_GEAR_TEST(FCataclysmWornGearOnTheFigureTest, "Cataclysm.WornGear.AFigureWearsWhatItHasOnAndTheLinenWhereThatShowsNothing")
{
	using namespace CataclysmPlayerFigure;
	using namespace CataclysmWornGearTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPossessedPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (!TestNotNull(TEXT("a player with a body"), Body))
	{
		return false;
	}
	const FCataclysmCharacterLook His = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
	FCataclysmCharacterLook Hers = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
	Hers.Weight = 1.0f;
	if (!TheIronSetIsHere())
	{
		// WITHOUT THE FILES A FIGURE DRESSED IN GEAR IS THE FIGURE IT WAS: nothing is worn that is not there, and nothing is hidden.
		Dress(*Player, *Body, His, WornOfThe(WholeSet));
		TestNull(TEXT("without the set's files no helm is worn"), WornIn(*Player, *Body, EWornSlot::Head));
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Iron are not on this machine: the iron set on a body of our own was not checked"));
		return true;
	}

	// THE WHOLE SET ON A MAN, who has hair and brows before it.
	Dress(*Player, *Body, His);
	TestTrue(TEXT("CONTROL: without a helm the man's hair and brows are seen"), HairOf(*Player, *Body) && BrowsOf(*Player, *Body));
	Dress(*Player, *Body, His, WornOfThe(WholeSet));
	const TArray<USkeletalMeshComponent*> All = Meshes(*Player, *Body);
	for (const TCHAR* const Base : WholeSet)
	{
		const FWornMesh* const Row = ShownFor(FName(Base));
		USkeletalMeshComponent* const Piece = Row ? WornIn(*Player, *Body, Row->Slot) : nullptr;
		if (TestNotNull(FString::Printf(TEXT("**%s IS WORN IN ITS SLOT**"), Base), Piece))
		{
			TestEqual(TEXT("a man wears the man's"), Piece->GetSkeletalMeshAsset()->GetPackage()->GetName(), FString(Row->Mans));
			TestTrue(TEXT("**AND IT IS ONE OF THE MESHES THE FIGURE IS SEEN IN**"), All.Contains(Piece));
			TestTrue(TEXT("it takes its pose from the body"), Piece->LeaderPoseComponent.Get() == Body);
			TestEqual(TEXT("it has as many places as it wears materials, one or two"), Piece->GetNumMaterials() >= 1 && Piece->GetNumMaterials() <= 2, true);
			for (int32 Place = 0; Place < Piece->GetNumMaterials(); ++Place)
			{
				TestNotNull(TEXT("and no place of it is without a material"), Piece->GetMaterial(Place));
			}
			for (const FName Morph : {CataclysmCharacterLook::WeightLowMorph, CataclysmCharacterLook::WeightHighMorph, CataclysmCharacterLook::MuscleLowMorph, CataclysmCharacterLook::MuscleHighMorph})
			{
				TestNotNull(FString::Printf(TEXT("**%s HAS THE SLIDERS' MORPH TARGET %s**"), Base, *Morph.ToString()), Piece->GetSkeletalMeshAsset()->FindMorphTarget(Morph));
			}
		}
	}
	const uint32 UnderTheSet = SkinBit(ESkinPlace::Trunk) | SkinBit(ESkinPlace::Wrists) | SkinBit(ESkinPlace::Hips) | SkinBit(ESkinPlace::Thighs) | SkinBit(ESkinPlace::Knees)
							   | SkinBit(ESkinPlace::Shins) | SkinBit(ESkinPlace::Feet);
	TestEqual(TEXT("**THE SKIN UNDER WHAT COVERS IT WHOLE IS NOT DRAWN, and neck, chest, arms and hands are**"), HiddenSkin(*Body), UnderTheSet);
	const FWornMesh* const Chest = PieceNamed(FName(TEXT("Iron_Chest")));
	const FWornMesh* const Gloves = PieceNamed(FName(TEXT("Iron_Hands")));
	TestEqual(TEXT("**THE CHEST'S SKIN IS DRAWN IN THE CHEST PIECE'S CLOTH**"), SkinWears(*Body, ESkinPlace::Chest), FString(Chest->Cover));
	TestEqual(TEXT("**AND SO ARE THE UPPER ARMS: no armpit shows skin**"), SkinWears(*Body, ESkinPlace::UpperArms), FString(Chest->Cover));
	TestEqual(TEXT("**THE HANDS ARE DRAWN IN THE GLOVES' LEATHER**"), SkinWears(*Body, ESkinPlace::Hands), FString(Gloves->Cover));
	const FString Skin = SkinWears(*Body, ESkinPlace::Neck);
	TestTrue(TEXT("CONTROL: the neck wears the skin, which is no cover"), !Skin.IsEmpty() && Skin != Chest->Cover && Skin != Gloves->Cover);
	TestEqual(TEXT("and so do the forearms"), SkinWears(*Body, ESkinPlace::Forearms), Skin);

	// UNDER THE CLOSED HELM.
	USkeletalMeshComponent* const Head = HeadOf(*Player, *Body);
	if (TestNotNull(TEXT("the figure keeps its head"), Head))
	{
		TestNull(TEXT("**NO HAIR UNDER THE CLOSED HELM**"), HairOf(*Player, *Body));
		TestNull(TEXT("no brows"), BrowsOf(*Player, *Body));
		TestNull(TEXT("no beard"), BeardOf(*Player, *Body));
		const bool bCut = Head->GetMaterialSlotNames().ContainsByPredicate([](const FName Place) { return Place.ToString().Contains(TEXT("PlayerHeadSkin_Neck")); });
		if (bCut)
		{
			TestEqual(TEXT("**EVERY PLACE OF THE HEAD BUT THE NECK'S IS NOT DRAWN**"), PlacesNotDrawn(*Head), Head->GetNumMaterials() - 1);
			TestTrue(TEXT("and the head is still a mesh the figure is seen in: its neck is"), All.Contains(Head));

			// A COPY HIDES WHAT THE FIGURE HIDES.
			AActor* const Other = World->SpawnActor<AActor>();
			USceneComponent* const Root = NewObject<USceneComponent>(Other);
			Other->SetRootComponent(Root);
			Root->RegisterComponent();
			const FFigureCopy Copy = CopyOf(*Other, *Body, FCopyAs());
			if (TestNotNull(TEXT("a copy of the figure"), Copy.Body))
			{
				USkeletalMeshComponent* const ItsHead = HeadOf(*Other, *Copy.Body);
				TestTrue(TEXT("**A COPY'S HEAD SHOWS AS LITTLE AS THE FIGURE'S**"), ItsHead && PlacesNotDrawn(*ItsHead) == PlacesNotDrawn(*Head));
				TestEqual(TEXT("its body draws as little skin"), HiddenSkin(*Copy.Body), UnderTheSet);
				TestEqual(TEXT("and its chest is drawn in the cloth too"), SkinWears(*Copy.Body, ESkinPlace::Chest), FString(Chest->Cover));
				TestEqual(TEXT("**THE COPY WEARS EVERY PIECE**"), Meshes(*Other, *Copy.Body).Num(), All.Num());
			}
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the heads on this machine are not cut for gear (no place PlayerHeadSkin_Neck): what a closed helm hides of the head was not checked"));
		}
	}

	// THE CHEST ALONE, ON A HEAVY WOMAN: the linen everywhere else, and the head as the look has it.
	Dress(*Player, *Body, Hers, WornOfThe({TEXT("Chest_Cuirass")}));
	TestEqual(TEXT("**A WOMAN WEARS THE WOMAN'S**"), InSlot(*Player, EWornSlot::Chest), FString(Chest->Womans));
	TestEqual(TEXT("**WHERE NOTHING IS WORN THE LINEN IS: trousers**"), InSlot(*Player, EWornSlot::Pants), FString(UnderclothesIn(EWornSlot::Pants)->Womans));
	TestEqual(TEXT("and wraps"), InSlot(*Player, EWornSlot::Boots), FString(UnderclothesIn(EWornSlot::Boots)->Womans));
	TestNull(TEXT("**THE HELM IS OFF**"), WornIn(*Player, *Body, EWornSlot::Head));
	TestNull(TEXT("and the gauntlets"), WornIn(*Player, *Body, EWornSlot::Hands));
	TestEqual(TEXT("**THE HANDS ARE SKIN AGAIN**"), SkinWears(*Body, ESkinPlace::Hands), SkinWears(*Body, ESkinPlace::Neck));
	TestEqual(TEXT("the chest is still in the cloth"), SkinWears(*Body, ESkinPlace::Chest), FString(Chest->Cover));
	TestEqual(TEXT("what the chest and the linen trousers cover whole is not drawn, and feet, shins and wrists are again"), HiddenSkin(*Body),
			  SkinBit(ESkinPlace::Trunk) | UnderclothesIn(EWornSlot::Pants)->Hides);
	if (USkeletalMeshComponent* const HerHead = HeadOf(*Player, *Body); TestNotNull(TEXT("her head"), HerHead))
	{
		TestEqual(TEXT("**WITHOUT THE HELM EVERY PLACE OF THE HEAD IS DRAWN AGAIN**"), PlacesNotDrawn(*HerHead), 0);
		TestTrue(TEXT("**AND HAIR AND BROWS ARE SEEN AGAIN**"), HairOf(*Player, *Body) && BrowsOf(*Player, *Body));
	}
	if (USkeletalMeshComponent* const Piece = WornIn(*Player, *Body, EWornSlot::Chest))
	{
		TestEqual(TEXT("**THE PIECE TAKES THE BODY'S WEIGHT**"), Piece->GetMorphTarget(CataclysmCharacterLook::WeightHighMorph), 1.0f);
	}

	// NOTHING AT ALL.
	Dress(*Player, *Body, Hers);
	TestEqual(TEXT("**WITHOUT A COAT THE CHEST IS SKIN AGAIN**"), SkinWears(*Body, ESkinPlace::Chest), SkinWears(*Body, ESkinPlace::Neck));
	TestEqual(TEXT("dressed without a word of gear, the figure is in its linen"), InSlot(*Player, EWornSlot::Chest), FString(UnderclothesIn(EWornSlot::Chest)->Womans));
	TestEqual(TEXT("and hides what the linen hides"), HiddenSkin(*Body), UnderclothesIn(EWornSlot::Chest)->Hides | UnderclothesIn(EWornSlot::Pants)->Hides | UnderclothesIn(EWornSlot::Boots)->Hides);
	return true;
}

CATACLYSM_WORN_GEAR_TEST(FCataclysmWornGearChangeOfGearTest, "Cataclysm.WornGear.AChangeOfGearDressesThePlayerAtOnceAndLeavesItsCapsuleAsItWas")
{
	using namespace CataclysmPlayerFigure;
	using namespace CataclysmWornGearTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("a player with a state"), State) || !TestNotNull(TEXT("and equipment"), Player->GetEquipment()))
	{
		return false;
	}
	const float Radius = Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	State->SetLook(FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false));

	// THE BASES THE FIGURE IS DRESSED IN ARE THOSE OF WHAT IS ON, in the seven slots; a ring and a weapon are none of them.
	FCataclysmItem Cuirass;
	Cuirass.Base = FName(TEXT("Chest_Cuirass"));
	FCataclysmItem Off;
	FCataclysmItem AlsoOff;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const ECataclysmEquipResult Result = Player->GetEquipment()->Equip(Cuirass, Off, AlsoOff, Went);
	if (!TestTrue(TEXT("the cuirass goes on"), Result == ECataclysmEquipResult::Equipped && Went == ECataclysmGearSlot::Chest))
	{
		return false;
	}
	TestTrue(TEXT("**WHAT IS ON THE CHEST IS ONE OF THE BASES THE FIGURE IS DRESSED IN**"), BasesWornBy(Player->GetEquipment()).ContainsByPredicate([](const FWornBase& One) { return One.Base == FName(TEXT("Chest_Cuirass")); }));
	TestEqual(TEXT("and nothing else is"), BasesWornBy(Player->GetEquipment()).Num(), 1);
	TestEqual(TEXT("no equipment is no bases"), BasesWornBy(nullptr).Num(), 0);
	TestEqual(TEXT("**THE CAPSULE IS AS WIDE AS IT WAS**"), Player->GetCapsuleComponent()->GetScaledCapsuleRadius(), Radius);
	TestEqual(TEXT("**AND AS HIGH**"), Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), HalfHeight);

	if (!TheIronSetIsHere())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Iron are not on this machine: that the figure changes with the gear was not checked"));
		return true;
	}
	const FWornMesh* const Chest = PieceNamed(FName(TEXT("Iron_Chest")));
	TestEqual(TEXT("**PUT ON, IT IS SEEN AT ONCE**"), InSlot(*Player, EWornSlot::Chest), FString(Chest->Mans));
	FCataclysmItem Removed;
	TestTrue(TEXT("it comes off"), Player->GetEquipment()->Unequip(ECataclysmGearSlot::Chest, Removed));
	TestEqual(TEXT("**TAKEN OFF, THE LINEN SHIRT IS SEEN AT ONCE**"), InSlot(*Player, EWornSlot::Chest), FString(UnderclothesIn(EWornSlot::Chest)->Mans));
	FCataclysmItem Hauberk;
	Hauberk.Base = FName(TEXT("Chest_Hauberk"));
	Player->GetEquipment()->Equip(Hauberk, Off, AlsoOff, Went);
	const FWornMesh* const Mail = PieceNamed(FName(TEXT("Mail_Chest")));
	TestEqual(TEXT("**A HAUBERK IS SEEN AS THE MAIL SET'S CHEST**"), InSlot(*Player, EWornSlot::Chest), FString(Mail->Mans));
	// CHANGED AT THE FORGE INTO ANOTHER BASE OF ITS KIND, where it is worn.
	FCataclysmItem Bonecoat;
	Bonecoat.Base = FName(TEXT("Chest_Bonecoat"));
	if (Player->GetEquipment()->ReplaceEquippedAt(ECataclysmGearSlot::Chest, Bonecoat, /*bAnotherBaseOfItsKind=*/true))
	{
		TestEqual(TEXT("**A BASE CHANGED AT THE FORGE IS SEEN AT ONCE: the coat of bone**"), InSlot(*Player, EWornSlot::Chest), FString(PieceNamed(FName(TEXT("Bone_Chest")))->Mans));
		TestTrue(TEXT("and back into the hauberk"), Player->GetEquipment()->ReplaceEquippedAt(ECataclysmGearSlot::Chest, Hauberk, /*bAnotherBaseOfItsKind=*/true));
		TestEqual(TEXT("which is the mail again"), InSlot(*Player, EWornSlot::Chest), FString(Mail->Mans));
	}
	else
	{
		AddError(TEXT("the forge's change of a worn piece into another base of its kind was refused: a hauberk into a jerkin"));
	}
	// ANOTHER LOOK ON THE SAME GEAR: the look's change keeps what is worn.
	State->SetLook(FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true));
	TestEqual(TEXT("**A CHANGE OF LOOK KEEPS THE GEAR ON, in the other sex's piece**"), InSlot(*Player, EWornSlot::Chest), FString(Mail->Womans));
	TestEqual(TEXT("the capsule is as wide as it was"), Player->GetCapsuleComponent()->GetScaledCapsuleRadius(), Radius);
	return true;
}

CATACLYSM_WORN_GEAR_TEST(FCataclysmWornGearConditionTest, "Cataclysm.WornGear.APieceIsAsWellKeptAsItsItemIsGood")
{
	using namespace CataclysmPlayerFigure;
	// THE OWNER'S LADDER (2026-12-31 and 2027-01-01): beaten for Everyday, pristine from Masterful on, and two steps between them as the pictures asked for.
	const TPair<ECataclysmRarity, float> Ladder[] = {
		{ECataclysmRarity::Everyday, 0.0f}, {ECataclysmRarity::Quality, 0.2f},	{ECataclysmRarity::Superb, 0.67f},	 {ECataclysmRarity::Masterful, 1.0f},
		{ECataclysmRarity::Legendary, 1.0f}, {ECataclysmRarity::Mythical, 1.0f}, {ECataclysmRarity::Ascendant, 1.0f}, {ECataclysmRarity::Cataclysmic, 1.0f}};
	for (const TPair<ECataclysmRarity, float>& Step : Ladder)
	{
		TestEqual(FString::Printf(TEXT("**the condition of quality %d**"), static_cast<int32>(Step.Key)), ConditionFor(Step.Key), Step.Value);
		// AND OF AN ITEM THAT CARRIES WHAT THAT QUALITY CARRIES.
		FCataclysmItem Item;
		Item.Base = FName(TEXT("Chest_Cuirass"));
		Item.EnchantmentCount = UCataclysmItemValues::EnchantmentsFor(Step.Key);
		Item.Affixes.SetNum(UCataclysmItemValues::AffixSlotsFor(Step.Key));
		TestEqual(FString::Printf(TEXT("**and of an item of quality %d**"), static_cast<int32>(Step.Key)), ConditionOfItem(Item), Step.Value);
	}
	TestEqual(TEXT("an item that carries nothing at all, which the game never makes, is as it is made"), ConditionOfItem(FCataclysmItem()), AsMade);
	for (const float Asked : {0.0f, 0.2f, 0.67f, 1.0f})
	{
		FCataclysmItem Made;
		MakeOfCondition(Made, Asked);
		TestEqual(FString::Printf(TEXT("**a film's item made for condition %.2f has it**"), Asked), ConditionOfItem(Made), Asked);
	}

	// THE PICTURE TOOLS' WORDS.
	const TArray<FWornBase> Said = WornBasesFrom(TEXT("Head_Helm,Chest_Cuirass@0.5,Boots_Sabatons@7"), 0.25f);
	if (TestEqual(TEXT("three bases are said"), Said.Num(), 3))
	{
		TestTrue(TEXT("**one that names no condition has the one of all**"), Said[0] == FWornBase(FName(TEXT("Head_Helm")), 0.25f));
		TestTrue(TEXT("**one that names its own has that**"), Said[1] == FWornBase(FName(TEXT("Chest_Cuirass")), 0.5f));
		TestEqual(TEXT("and none is better than pristine"), Said[2].Condition, 1.0f);
	}
	const FWorn Worn = WornOf(Said);
	TestEqual(TEXT("**the slot's piece takes its own base's condition**"), Worn.Condition[static_cast<int32>(EWornSlot::Chest)], 0.5f);
	TestEqual(TEXT("and a slot with nothing on stays as it is made"), Worn.Condition[static_cast<int32>(EWornSlot::Pants)], AsMade);

	// A MESH NOBODY TOLD ANYTHING IS AS IT IS MADE, AND NOT BEATEN: its own numbers hold nothing there.
	TestEqual(TEXT("**a mesh that was told nothing**"), ConditionOf(*NewObject<USkeletalMeshComponent>()), AsMade);
	return true;
}

CATACLYSM_WORN_GEAR_TEST(FCataclysmWornGearConditionSeenTest, "Cataclysm.WornGear.AnItemThatGetsBetterAtTheForgeIsSeenLessWornAtOnceAndOnEveryCopy")
{
	using namespace CataclysmPlayerFigure;
	using namespace CataclysmWornGearTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPossessedPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	if (!TestNotNull(TEXT("a player with a state"), State) || !TestNotNull(TEXT("and equipment"), Player->GetEquipment()))
	{
		return false;
	}
	State->SetLook(FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false));
	FCataclysmItem Cuirass;
	Cuirass.Base = FName(TEXT("Chest_Cuirass"));
	Cuirass.Affixes.SetNum(UCataclysmItemValues::AffixSlotsFor(ECataclysmRarity::Everyday));
	FCataclysmItem Off;
	FCataclysmItem AlsoOff;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	Player->GetEquipment()->Equip(Cuirass, Off, AlsoOff, Went);
	const TArray<FWornBase> Bases = BasesWornBy(Player->GetEquipment());
	TestTrue(TEXT("**THE FIGURE IS DRESSED IN THE BASE AND ITS CONDITION**"), Bases.Num() == 1 && Bases[0] == FWornBase(Cuirass.Base, 0.0f));
	if (!TheIronSetIsHere())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies or of /Game/Models/PlayerGear/Iron are not on this machine: that the mesh is told its condition was not checked"));
		return true;
	}
	USkeletalMeshComponent* const Body = Player->GetMesh();
	const USkeletalMeshComponent* const Piece = WornIn(*Player, *Body, EWornSlot::Chest);
	const USkeletalMeshComponent* const Linen = WornIn(*Player, *Body, EWornSlot::Pants);
	if (!TestNotNull(TEXT("the cuirass is seen"), Piece) || !TestNotNull(TEXT("and linen trousers"), Linen))
	{
		return false;
	}
	TestEqual(TEXT("**AN EVERYDAY CUIRASS IS BEATEN**"), ConditionOf(*Piece), 0.0f);
	TestEqual(TEXT("**AND THE LINEN IS AS IT WAS MADE**"), ConditionOf(*Linen), AsMade);

	// WHAT IT HOLDS IS COPIED WITH IT: an everyday sword, as the figure in the inventory shows it.
	FCataclysmItem Sword;
	Sword.Base = FName(TEXT("Weapon_Sword"));
	MakeOfCondition(Sword, 0.0f);
	Player->GetEquipment()->Unequip(ECataclysmGearSlot::Weapon1, Off);
	Player->GetEquipment()->EquipInto(Sword, ECataclysmGearSlot::Weapon1, Off, AlsoOff);

	// A COPY IS AS WORN AS WHAT IT COPIES.
	AActor* const Elsewhere = World->SpawnActor<AActor>();
	USceneComponent* const Root = NewObject<USceneComponent>(Elsewhere);
	Elsewhere->SetRootComponent(Root);
	Root->RegisterComponent();
	FCopyAs As;
	As.bStill = false;
	As.bWhatItHolds = true;
	const FFigureCopy Copy = CopyOf(*Elsewhere, *Body, As);
	const UStaticMeshComponent* const Held = Elsewhere->FindComponentByClass<UStaticMeshComponent>();
	TestTrue(TEXT("**THE COPY'S SWORD IS AS BEATEN**"), Held && ConditionOf(*Held) == 0.0f);
	const USkeletalMeshComponent* const Copied = Copy.Body ? WornIn(*Elsewhere, *Copy.Body, EWornSlot::Chest) : nullptr;
	if (!TestNotNull(TEXT("the copy wears the cuirass"), Copied))
	{
		return false;
	}
	TestEqual(TEXT("**THE COPY'S CUIRASS IS AS BEATEN**"), ConditionOf(*Copied), 0.0f);

	// THE FORGE MAKES IT A MASTERFUL ONE WHERE IT IS WORN.
	Cuirass.Affixes.SetNum(UCataclysmItemValues::AffixSlotsFor(ECataclysmRarity::Masterful));
	TestTrue(TEXT("the worn piece is changed"), Player->GetEquipment()->ReplaceEquippedAt(ECataclysmGearSlot::Chest, Cuirass));
	TestEqual(TEXT("**SEEN AT ONCE, ON THE SAME MESH**"), ConditionOf(*Piece), 1.0f, 1.0e-4f);
	MakeOfCondition(Sword, 1.0f);
	TestTrue(TEXT("and the worn sword"), Player->GetEquipment()->ReplaceEquippedAt(ECataclysmGearSlot::Weapon1, Sword));
	KeepLike(*Elsewhere, *Copy.Body, *Player, *Body);
	TestTrue(TEXT("**AND THE SWORD OF A COPY THAT KEEPS UP WITH IT**"), Held && FMath::IsNearlyEqual(ConditionOf(*Held), 1.0f, 1.0e-4f));
	TestEqual(TEXT("**AND ON A COPY THAT KEEPS UP WITH IT**"), ConditionOf(*Copied), 1.0f, 1.0e-4f);
	// TAKEN OFF, THE SHIRT UNDER IT IS NOT WHAT THE CUIRASS WAS.
	FCataclysmItem Removed;
	Player->GetEquipment()->Unequip(ECataclysmGearSlot::Chest, Removed);
	TestEqual(TEXT("**THE LINEN SHIRT IS AS IT WAS MADE**"), ConditionOf(*Piece), AsMade);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
