// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmDeathBones.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmRecallMarker.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * The player's figure as a whole. A figure of the player's own is several meshes: a body without a head, a head, hair, a beard, brows
 * and every piece it wears (`CataclysmPlayerFigure::Meshes`). Whatever hides the figure or lies over it has to reach each of them.
 *
 * WHAT THESE GUARD. That the bare bones of Pale Stride take every mesh of the figure out of sight and nothing else, and that their end
 * shows what they hid and nothing that something else had hidden. That a material laid over the body lies on every other mesh of the
 * figure too, on a mesh of hair cards only through an instance made for cards, and never on the lashes; that a number set on the layer
 * reaches every instance of it; and that taking it off leaves no part with a second material.
 *
 * HOW THEY HOLD WITHOUT THE FILES. Git ignores `/Game/PlayerBodies`, so on most machines the figure is the grey body alone. Each test
 * therefore hangs parts of its own on the body, marked as the figure's parts are marked, and checks those everywhere. With the files
 * there it checks the real head, hair and clothes as well, and says so when it could not.
 *
 * And that nothing which hides the person leaves a part of it standing, and that no copy an effect makes of the person is without
 * its head, its hair, its beard or a piece it wears: the stand-in, the body that falls to ash, the one pulled under, the one that
 * forms again, and a copy that moves as its maker does.
 *
 * WHAT THEY DO NOT COVER. Anything a person can see: whether rime on hair looks like rime is for a film. The Shadow's afterimage and
 * clone, the figure of embers that makes a movement and the figure in the grave are made by the same `CopyOf` and are not started
 * here: each needs a skill's row or a stat of its own.
 */

namespace CataclysmFigureWholeTest
{
	/** The marks `CataclysmPlayerFigure` puts on a part it made. Written out here because they are that file's own. */
	const FName PartTag(TEXT("CataclysmPlayerFigurePart"));
	const FName HairTag(TEXT("CataclysmPlayerFigureHair"));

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

	/** A mesh every engine has, for a part that needs no look. */
	inline USkeletalMesh* AnyMesh()
	{
		return LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
	}

	/** A part of the figure made here: on the body, marked as `Dress` marks its own, and as hair when `bCards`. */
	inline USkeletalMeshComponent* StandInPart(AActor& Owner, USkeletalMeshComponent& Body, const bool bCards = false)
	{
		USkeletalMeshComponent* const Part = NewObject<USkeletalMeshComponent>(&Owner);
		Part->SetupAttachment(&Body);
		Part->SetSkeletalMeshAsset(AnyMesh());
		Part->ComponentTags.Add(PartTag);
		if (bCards)
		{
			Part->ComponentTags.Add(HairTag);
		}
		Part->RegisterComponent();
		return Part;
	}

	/** Whether a mesh wears a second material anywhere: over the whole of it or over one of its material places. */
	inline bool WearsASecondMaterial(const UMeshComponent& Mesh)
	{
		if (Mesh.OverlayMaterial)
		{
			return true;
		}
		for (const TObjectPtr<UMaterialInterface>& Place : Mesh.GetComponentMaterialSlotsOverlayMaterial())
		{
			if (Place)
			{
				return true;
			}
		}
		return false;
	}

	/** Whether a material lies over a mesh: over the whole of it, or over every material place but `Except`. */
	inline bool LiesOver(const UMeshComponent& Mesh, const UMaterialInterface* const Material, const int32 Except = INDEX_NONE)
	{
		if (Except == INDEX_NONE)
		{
			return Mesh.OverlayMaterial == Material;
		}
		// THE ENGINE KEEPS THE LIST NO LONGER THAN ITS LAST PLACE THAT HAS SOMETHING (`UMeshComponent::ApplyMaterialSlotsOverlayMaterial`).
		const TArray<TObjectPtr<UMaterialInterface>>& Places = Mesh.GetComponentMaterialSlotsOverlayMaterial();
		if (Mesh.OverlayMaterial || Mesh.GetNumMaterials() < 2)
		{
			return false;
		}
		for (int32 Place = 0; Place < Mesh.GetNumMaterials(); ++Place)
		{
			const UMaterialInterface* const Lies = Places.IsValidIndex(Place) ? Places[Place].Get() : nullptr;
			if (Lies != (Place == Except ? nullptr : Material))
			{
				return false;
			}
		}
		return true;
	}

	/** Whether an instance holds this number itself, as `SetScalarParameterValue` leaves it there, whether or not its material reads it. */
	inline bool HoldsTheNumber(const UMaterialInstanceDynamic& Instance, const FName Name, const float Value)
	{
		return Instance.ScalarParameterValues.ContainsByPredicate([Name, Value](const FScalarParameterValue& One)
		{ return One.ParameterInfo.Name == Name && FMath::IsNearlyEqual(One.ParameterValue, Value); });
	}

	/** Whether an instance holds this picture itself. */
	inline bool HoldsThePicture(const UMaterialInstanceDynamic& Instance, const FName Name, const UTexture* const Picture)
	{
		return Instance.TextureParameterValues.ContainsByPredicate([Name, Picture](const FTextureParameterValue& One)
		{ return One.ParameterInfo.Name == Name && One.ParameterValue == Picture; });
	}
}

#define CATACLYSM_FIGURE_WHOLE_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_FIGURE_WHOLE_TEST(FCataclysmFigureBareBonesTest, "Cataclysm.PlayerFigure.BareBonesHideEveryMeshOfTheFigureAndTheirEndShowsWhatTheyHid")
{
	using namespace CataclysmFigureWholeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	USkeletalMesh* Bones = AnyMesh();
	if (!TestTrue(TEXT("set-up: a player with a body, and a mesh to put in its place"), Body && Bones))
	{
		return false;
	}
	if (!Body->GetSkeletalMeshAsset())
	{
		Body->SetSkeletalMeshAsset(Bones);
	}
	CataclysmPlayerFigure::Dress(*Player, *Body, FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true));
	// A PART THAT IS SEEN, ONE THAT SOMETHING ELSE HAS HIDDEN ALREADY, and what hangs in a hand, which is no part of the figure.
	USkeletalMeshComponent* const Seen = StandInPart(*Player, *Body);
	USkeletalMeshComponent* const HiddenBefore = StandInPart(*Player, *Body);
	HiddenBefore->SetHiddenInGame(true);
	UStaticMeshComponent* const Held = NewObject<UStaticMeshComponent>(Player);
	Held->SetupAttachment(Body);
	Held->RegisterComponent();

	const TArray<USkeletalMeshComponent*> Figure = CataclysmPlayerFigure::Meshes(*Player, *Body);
	TestTrue(TEXT("set-up: the figure is seen in its body and in the part made here, and not in the hidden one"),
			 Figure.Contains(Body) && Figure.Contains(Seen) && !Figure.Contains(HiddenBefore));
	const bool bOwn = CataclysmPlayerFigure::HeadOf(*Player, *Body) != nullptr;
	if (bOwn)
	{
		TestTrue(TEXT("set-up: with the files there, the head and the underclothes are meshes of the figure"),
				 Figure.Contains(CataclysmPlayerFigure::HeadOf(*Player, *Body)) && Figure.Num() >= 4);
	}

	ACataclysmDeathShown* Shown = ACataclysmDeathShown::Begin(*World, Player->GetRootComponent(), Player->GetActorLocation());
	const TWeakObjectPtr<USkeletalMeshComponent> Look = FCataclysmDeathBones::InPlaceOf(*Player, Bones, *Shown);
	if (!TestTrue(TEXT("set-up: the bones are there"), Look.IsValid()))
	{
		return false;
	}
	for (const USkeletalMeshComponent* const Mesh : Figure)
	{
		TestTrue(FString::Printf(TEXT("**WITH THE BONES IN ITS PLACE NO MESH OF THE FIGURE IS SEEN**: %s"), *Mesh->GetName()), static_cast<bool>(Mesh->bHiddenInGame));
	}
	TestFalse(TEXT("**WHAT HANGS IN ITS HAND IS STILL SEEN**"), static_cast<bool>(Held->bHiddenInGame));
	TestTrue(TEXT("and the bones are"), !Look->bHiddenInGame && Look->IsVisible());

	Shown->End();
	for (const USkeletalMeshComponent* const Mesh : Figure)
	{
		TestFalse(FString::Printf(TEXT("**AT THE END EVERY MESH IS BACK**: %s"), *Mesh->GetName()), static_cast<bool>(Mesh->bHiddenInGame));
	}
	TestTrue(TEXT("**AND WHAT SOMETHING ELSE HAD HIDDEN STAYS HIDDEN**"), static_cast<bool>(HiddenBefore->bHiddenInGame));
	TestFalse(TEXT("the bones are gone in the same moment"), Look.IsValid());

	if (!bOwn)
	{
		CataclysmTestSkip::ReportSkippedHalf(
			*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the bare bones were checked on the grey body and two parts made by the test, not on a real head, hair and clothes."));
	}
	return true;
}

CATACLYSM_FIGURE_WHOLE_TEST(FCataclysmFigureLayerTest, "Cataclysm.PlayerFigure.ALayerLiesOnEveryMeshOfTheFigureThroughCardsOnHairAndNeverOnTheLashes")
{
	using namespace CataclysmFigureWholeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	// THE HEAT'S OWN MATERIAL, which has a number of its own to set, or any material where its file is missing.
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, FCataclysmSkillBodies::HeatPath);
	const bool bHeat = Material != nullptr;
	if (!Material)
	{
		Material = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	if (!TestTrue(TEXT("set-up: a player with a body, and a material to lay over it"), Body && Material))
	{
		return false;
	}
	if (!Body->GetSkeletalMeshAsset())
	{
		Body->SetSkeletalMeshAsset(AnyMesh());
	}
	CataclysmPlayerFigure::Dress(*Player, *Body, FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true));
	USkeletalMeshComponent* const Piece = StandInPart(*Player, *Body);
	// CARDS WHOSE MATERIAL HAS NO PICTURE OF WHERE HAIR IS: nothing can be cut by it, so nothing may be laid on them.
	USkeletalMeshComponent* const BlindCards = StandInPart(*Player, *Body, /*bCards=*/true);
	// OUT OF SIGHT FOR A MOMENT, as a part is while the bones stand in the figure's place.
	USkeletalMeshComponent* const OutOfSight = StandInPart(*Player, *Body);
	OutOfSight->SetHiddenInGame(true);
	// ANOTHER MESH OF THE SAME ACTOR THAT IS NO PART OF THE FIGURE.
	USkeletalMeshComponent* const NoPart = NewObject<USkeletalMeshComponent>(Player);
	NoPart->SetupAttachment(Body);
	NoPart->SetSkeletalMeshAsset(AnyMesh());
	NoPart->RegisterComponent();

	const FName Why(TEXT("the test"));
	const FCataclysmLayerPaint Layer = UCataclysmBodyLayers::PutOn(*Body, *Material, Why);
	const TArray<UMaterialInstanceDynamic*> Instances = Layer.Instances();
	if (!TestTrue(TEXT("set-up: the layer lies there and has an instance for the body"), static_cast<bool>(Layer) && Instances.Num() >= 1 && Instances[0]))
	{
		return false;
	}
	UMaterialInstanceDynamic* const OnTheBody = Instances[0];
	TestTrue(TEXT("the layer lies over the body"), LiesOver(*Body, OnTheBody));
	TestTrue(TEXT("**AND OVER A PIECE THE FIGURE WEARS, AS THE SAME INSTANCE**"), LiesOver(*Piece, OnTheBody));
	TestTrue(TEXT("**AND OVER A PART THAT IS OUT OF SIGHT FOR A MOMENT**, so that it is on it when it is seen again"), LiesOver(*OutOfSight, OnTheBody));
	TestFalse(TEXT("**NOTHING IS LAID ON CARDS THAT HAVE NO PICTURE OF WHERE HAIR IS**"), WearsASecondMaterial(*BlindCards));
	TestFalse(TEXT("a mesh of the same actor that is no part of the figure has nothing"), WearsASecondMaterial(*NoPart));

	// WITH THE FILES: the real head place by place and never its lashes, the clothes, and the hair through an instance for cards.
	USkeletalMeshComponent* const Head = CataclysmPlayerFigure::HeadOf(*Player, *Body);
	if (Head)
	{
		const int32 Lashes = CataclysmPlayerFigure::LashesOf(*Head);
		TestTrue(TEXT("set-up: the head has a material place for its lashes"), Lashes != INDEX_NONE);
		TestTrue(TEXT("**THE LAYER LIES OVER EVERY PLACE OF THE HEAD BUT ITS LASHES**"), LiesOver(*Head, OnTheBody, Lashes));
		for (int32 Slot = 0; Slot < static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Count); ++Slot)
		{
			if (const USkeletalMeshComponent* const Worn = CataclysmPlayerFigure::WornIn(*Player, *Body, static_cast<CataclysmPlayerFigure::EWornSlot>(Slot)))
			{
				TestTrue(FString::Printf(TEXT("**AND OVER WHAT IS WORN**: %s"), *Worn->GetName()), LiesOver(*Worn, OnTheBody));
			}
		}
		for (USkeletalMeshComponent* const Cards : {CataclysmPlayerFigure::HairOf(*Player, *Body), CataclysmPlayerFigure::BrowsOf(*Player, *Body)})
		{
			if (!Cards)
			{
				continue;
			}
			UMaterialInterface* const ForCards = CataclysmPlayerFigure::ForCards(*Material);
			UTexture* const Cover = CataclysmPlayerFigure::CardCoverOf(*Cards);
			if (!ForCards || !Cover)
			{
				TestFalse(FString::Printf(TEXT("**A MATERIAL WITHOUT AN INSTANCE FOR CARDS IS NOT LAID ON %s**"), *Cards->GetName()), WearsASecondMaterial(*Cards));
				continue;
			}
			UMaterialInstanceDynamic* const Its = Cast<UMaterialInstanceDynamic>(Cards->OverlayMaterial);
			const bool bCutByItsOwnPicture = Its && HoldsThePicture(*Its, CataclysmPlayerFigure::CardCoverParameter, Cover);
			TestTrue(FString::Printf(TEXT("**ON %s THE LAYER IS ITS INSTANCE FOR CARDS, CUT BY THAT MESH'S OWN PICTURE**"), *Cards->GetName()),
					 Its && Its != OnTheBody && Its->Parent == ForCards && bCutByItsOwnPicture && Instances.Contains(Its));
		}
	}

	// A NUMBER SET ON THE LAYER IS SET ON EVERY INSTANCE OF IT.
	const FName Number(bHeat ? TEXT("Strong") : TEXT("ANumberOfTheTest"));
	Layer.SetScalarParameterValue(Number, 7.25f);
	for (UMaterialInstanceDynamic* const One : Layer.Instances())
	{
		TestTrue(FString::Printf(TEXT("**A NUMBER SET ON THE LAYER REACHES EVERY INSTANCE OF IT**: %s"), *One->GetName()), HoldsTheNumber(*One, Number, 7.25f));
	}

	// A PART THAT COMES LATER (the figure was dressed again, a piece was put on) wears the layer once the layers are told.
	USkeletalMeshComponent* const Later = StandInPart(*Player, *Body);
	TestFalse(TEXT("CONTROL: a part that comes later wears nothing by itself"), WearsASecondMaterial(*Later));
	UCataclysmBodyLayers::FigureChanged(*Body);
	TestTrue(TEXT("**AFTER `FigureChanged` THE NEW PART WEARS THE LAYER**"), LiesOver(*Later, OnTheBody));
	// AND ONE THAT IS TAKEN AWAY WEARS IT NO MORE.
	Piece->SetVisibility(false);
	UCataclysmBodyLayers::FigureChanged(*Body);
	TestFalse(TEXT("**A PIECE THAT IS NO LONGER OF THE FIGURE WEARS NOTHING OF IT**"), WearsASecondMaterial(*Piece));

	UCataclysmBodyLayers::TakeOff(*Body, Why);
	TestFalse(TEXT("taken off, the layer says no"), static_cast<bool>(Layer));
	for (const USkeletalMeshComponent* const Mesh : CataclysmPlayerFigure::MeshesAlsoHidden(*Player, *Body))
	{
		if (Mesh != Body)
		{
			TestFalse(FString::Printf(TEXT("**TAKEN OFF, NO PART OF THE FIGURE WEARS A SECOND MATERIAL**: %s"), *Mesh->GetName()), WearsASecondMaterial(*Mesh));
		}
	}

	if (!Head)
	{
		CataclysmTestSkip::ReportSkippedHalf(
			*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the layer was checked on the grey body and parts made by the test, not on a real head's lashes, hair and clothes."));
	}
	else if (!CataclysmPlayerFigure::ForCards(*Material))
	{
		CataclysmTestSkip::ReportSkippedHalf(
			*this, TEXT("the material laid on has no instance for cards here: that nothing is laid on the hair was checked, a layer cut by the hair's own picture was not."));
	}
	return true;
}

CATACLYSM_FIGURE_WHOLE_TEST(FCataclysmFigureCopiesWholeTest, "Cataclysm.PlayerFigure.NothingThatHidesThePersonLeavesAPartStandingAndNoCopyIsWithoutItsHead")
{
	using namespace CataclysmFigureWholeTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	AActor* Mark = World->SpawnActor<ACataclysmRecallMarker>(FVector(300.0f, 0.0f, 96.0f), FRotator::ZeroRotator);
	AActor* Other = World->SpawnActor<ACataclysmRecallMarker>(FVector(600.0f, 0.0f, 96.0f), FRotator::ZeroRotator);
	AActor* Third = World->SpawnActor<ACataclysmRecallMarker>(FVector(900.0f, 0.0f, 96.0f), FRotator::ZeroRotator);
	if (!TestTrue(TEXT("set-up: a player with a body and a state, and three places for copies"), Body && State && Mark && Other && Third))
	{
		return false;
	}
	if (!CataclysmPlayerFigure::HasOwnBodies())
	{
		CataclysmTestSkip::ReportSkippedHalf(
			*this, TEXT("the files of /Game/PlayerBodies are not on this machine: the grey figure is one mesh, and no copy of a whole person was checked."));
		return true;
	}

	// A MAN WITH A BEARD: body, head, hair, beard, brows and the linen.
	FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
	// NOT THE FIRST OF THE LIST: the stubble is painted on the skin and has no mesh.
	Look.Beard = FName(TEXT("ShortFull"));
	TestTrue(TEXT("set-up: the list of beards has this one"),
		CataclysmCharacterLook::Beards().ContainsByPredicate([&Look](const FCataclysmLookChoice& One) { return One.Name && FName(One.Name) == Look.Beard; }));
	State->SetLook(Look);
	Player->WearLook();
	const TArray<USkeletalMeshComponent*> Whole = CataclysmPlayerFigure::Meshes(*Player, *Body);
	const USkeletalMeshComponent* const Head = CataclysmPlayerFigure::HeadOf(*Player, *Body);
	const USkeletalMeshComponent* const Hair = CataclysmPlayerFigure::HairOf(*Player, *Body);
	const USkeletalMeshComponent* const Beard = CataclysmPlayerFigure::BeardOf(*Player, *Body);
	const USkeletalMeshComponent* const Brows = CataclysmPlayerFigure::BrowsOf(*Player, *Body);
	if (!TestTrue(TEXT("the person is a body, a head, hair, a beard and more"), Head && Hair && Beard && Whole.Num() >= 5))
	{
		return false;
	}

	// WHAT HIDES THE PERSON HIDES ALL OF IT, and shows all of it again.
	TArray<bool> WasHidden;
	for (const USkeletalMeshComponent* const Part : Whole)
	{
		WasHidden.Add(Part->bHiddenInGame);
	}
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Hidden = FCataclysmSkillBodies::Hide(*Player);
	for (const USkeletalMeshComponent* const Part : Whole)
	{
		TestTrue(FString::Printf(TEXT("hidden, %s is not drawn"), *Part->GetName()), Part->bHiddenInGame);
	}
	FCataclysmSkillBodies::Show(Hidden);
	for (int32 Index = 0; Index < Whole.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("shown again, %s is drawn as before"), *Whole[Index]->GetName()), static_cast<bool>(Whole[Index]->bHiddenInGame) == WasHidden[Index]);
	}

	// A COPY IS THE WHOLE PERSON: every mesh the person is made of is in it, by its model. Ash and embers leave the brows out.
	const auto SkeletalOn = [](const AActor* const Actor)
	{
		TArray<USkeletalMeshComponent*> All;
		if (Actor)
		{
			Actor->GetComponents(All);
		}
		return All;
	};
	// HAIR, BEARD AND BROWS MADE OF CARDS, by their models. A copy in a paint that has no form for cards holds none of them.
	TSet<const USkeletalMesh*> OfCards;
	for (const USkeletalMeshComponent* const Part : Whole)
	{
		if (Part->GetSkeletalMeshAsset() && CataclysmPlayerFigure::MadeOfCards(*Part))
		{
			OfCards.Add(Part->GetSkeletalMeshAsset());
		}
	}
	// THE EMBERS HAVE SUCH A FORM where `tools/generate_body_materials.py` has made it; where its file is missing a figure of embers has no hair.
	const UMaterialInterface* const Embers = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmSkillBodies::EmbersPath);
	const bool bEmbersCutHair = Embers && CataclysmPlayerFigure::ForCards(*Embers) != nullptr;
	const auto IsWhole = [this, &Whole, &OfCards, Brows](const TCHAR* const What, const TArray<USkeletalMeshComponent*>& Copies, const bool bWithBrows,
														 const bool bWithCards = true)
	{
		TSet<const USkeletalMesh*> Has;
		for (const USkeletalMeshComponent* const One : Copies)
		{
			if (One && One->IsRegistered() && !One->bHiddenInGame)
			{
				Has.Add(One->GetSkeletalMeshAsset());
			}
		}
		for (const USkeletalMeshComponent* const Part : Whole)
		{
			if (!Part->GetSkeletalMeshAsset() || (Part == Brows && !bWithBrows) || (!bWithCards && OfCards.Contains(Part->GetSkeletalMeshAsset())))
			{
				continue;
			}
			TestTrue(FString::Printf(TEXT("%s has the person's %s"), What, *Part->GetSkeletalMeshAsset()->GetName()), Has.Contains(Part->GetSkeletalMeshAsset()));
		}
	};
	const FName Demonic(TEXT("Demonic"));
	TestNotNull(TEXT("a stand-in is made"), FCataclysmSkillBodies::StandIn(*Mark, *Player, Demonic));
	IsWhole(TEXT("the stand-in"), SkeletalOn(Mark), /*bWithBrows=*/false, bEmbersCutHair);

	const AActor* const Ash = FCataclysmSkillBodies::FallToAsh(*Player, FVector(0.0f, 300.0f, 96.0f), Demonic);
	TestNotNull(TEXT("a body that falls to ash is made"), Ash);
	IsWhole(TEXT("the body that falls to ash"), SkeletalOn(Ash), /*bWithBrows=*/false, bEmbersCutHair);

	const AActor* const Sinks = FCataclysmSkillBodies::SinkAway(*Player, FVector(0.0f, 600.0f, 96.0f));
	TestNotNull(TEXT("a body that is pulled under is made"), Sinks);
	IsWhole(TEXT("the body that is pulled under"), SkeletalOn(Sinks), /*bWithBrows=*/true);

	const TArray<USkeletalMeshComponent*> Before = SkeletalOn(Player);
	TestNotNull(TEXT("a body that forms again is made"), FCataclysmSkillBodies::FormAgain(*Player, Demonic, 1.0f));
	const TArray<USkeletalMeshComponent*> Forming = SkeletalOn(Player).FilterByPredicate([&Before](const USkeletalMeshComponent* const One) { return !Before.Contains(One); });
	IsWhole(TEXT("the body that forms again"), Forming, /*bWithBrows=*/false, bEmbersCutHair);

	// AS THE PERSON LOOKS, with the brows: what a decoy or an afterimage asks for.
	const CataclysmPlayerFigure::FFigureCopy Still = CataclysmPlayerFigure::CopyOf(*Other, *Body, CataclysmPlayerFigure::FCopyAs());
	TestNotNull(TEXT("a still copy is made"), Still.Body);
	IsWhole(TEXT("a still copy in the person's own look"), SkeletalOn(Other), /*bWithBrows=*/true);

	// A COPY THAT MOVES AS ITS MAKER: every mesh of it follows the living body itself.
	CataclysmPlayerFigure::FCopyAs Moving;
	Moving.Follows = Body;
	const CataclysmPlayerFigure::FFigureCopy Follows = CataclysmPlayerFigure::CopyOf(*Third, *Body, Moving);
	TestNotNull(TEXT("a copy that moves as its maker is made"), Follows.Body);
	IsWhole(TEXT("a copy that moves as its maker"), SkeletalOn(Third), /*bWithBrows=*/true);
	for (const USkeletalMeshComponent* const One : SkeletalOn(Third))
	{
		TestTrue(FString::Printf(TEXT("%s follows the living body"), *One->GetName()), One->LeaderPoseComponent.Get() == Body);
	}

	// A PAINT WITHOUT A FORM FOR CARDS: the copy is the person without the meshes of cards, and never one of them as whole strips.
	AActor* const Fourth = World->SpawnActor<ACataclysmRecallMarker>(FVector(1200.0f, 0.0f, 96.0f), FRotator::ZeroRotator);
	CataclysmPlayerFigure::FCopyAs Painted;
	Painted.Paint = UMaterial::GetDefaultMaterial(MD_Surface);
	Painted.bBrowsAndLashes = false;
	TestNotNull(TEXT("a copy in a paint without a form for cards is made"), CataclysmPlayerFigure::CopyOf(*Fourth, *Body, Painted).Body);
	IsWhole(TEXT("a copy in a paint without a form for cards"), SkeletalOn(Fourth), /*bWithBrows=*/false, /*bWithCards=*/false);
	for (const USkeletalMeshComponent* const One : SkeletalOn(Fourth))
	{
		TestFalse(FString::Printf(TEXT("%s, a mesh of cards, is in a copy whose paint has no form for cards"), *One->GetName()),
				  OfCards.Contains(One->GetSkeletalMeshAsset()));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
