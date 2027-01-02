// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmParticleEffect.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmFloorGenerator.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmSoulEmber.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#if WITH_EDITORONLY_DATA
#include "MeshDescription.h"
#endif
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Particles/ParticleSystemComponent.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Misc/App.h"

/**
 * THE DEATH BOSS'S GRAVEYARD AS DRAWN, the owner's picks of 2026-12-11 (docs/DECISIONS.md): the headstones' tombs, flame
 * and face light; the mausoleum's arch, steps and doorway glow; the bier; the soul ember. Every half that needs a pack
 * reports itself skipped where the pack is absent; the halves that need only the engine run everywhere.
 */
namespace CataclysmDeathBossVisualsTest
{
	FCataclysmFloorPlan GraveyardPlan()
	{
		FCataclysmFloorRequest Request;
		Request.DungeonSeed = 1;
		Request.FloorNumber = 1;
		Request.Layout = ECataclysmFloorLayout::CataclysmGraveyard;
		return FCataclysmFloorGenerator::Generate(Request);
	}

	ACataclysmHeadstoneCharacter* SpawnStone(UWorld* World, const FVector& At)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World ? World->SpawnActor<ACataclysmHeadstoneCharacter>(At, FRotator::ZeroRotator, Spawn) : nullptr;
	}

	/** The asset name at the end of `Path`, "/Game/A/B.B" giving "B". */
	FString AssetName(const TCHAR* Path)
	{
		return FPaths::GetExtension(FString(Path));
	}
}

/**
 * AN ACTIVE HEADSTONE IS ASKED TO BURN AND AN INACTIVE ONE IS NOT. Its flame is not asked to burn as it is placed, is once
 * it is made active, and is not again when it is made inactive: in every run, since no flame component exists under
 * -nullrhi (issue #559). It has no face light (the owner, 2026-12-11: "Flame only, no light"). Where the packs are: it is
 * drawn as the tomb of its place; and where it can render, its flame names `P_Ult_GreenFlames`, burns while it is active
 * and not while it is not. Prints "HEADSTONE LOOK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathBossVisualsHeadstoneTest,
	"Cataclysm.DeathBossVisuals.AnActiveHeadstoneIsAskedToBurnAndAnInactiveOneIsNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathBossVisualsHeadstoneTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathBossVisualsTest;
	using Stone_t = ACataclysmHeadstoneCharacter;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Stone_t* Stone = SpawnStone(World, FVector(0.0, 0.0, 100.0));
	Stone_t* Facing = SpawnStone(World, FVector(500.0, 0.0, 100.0));
	if (!TestNotNull(TEXT("set-up: a headstone"), Stone) || !TestNotNull(TEXT("set-up: a second"), Facing))
	{
		return false;
	}
	Stone->SetActive(false);
	Stone->DressAs(7, 0.0f);
	Facing->DressAs(2, 180.0f);

	TestEqual(TEXT("**dressed by its place: place 7 is tomb 1 of 6**"), Stone->DressedAsTomb(), 1);
	TestEqual(TEXT("**place 2 is tomb 2**"), Facing->DressedAsTomb(), 2);
	TestFalse(TEXT("**inactive, its flame is not asked to burn**"), Stone->IsFlameAskedToBurn());
	Stone->SetActive(true);
	TestTrue(TEXT("**active, it is**"), Stone->IsFlameAskedToBurn());
	TestFalse(TEXT("**and the other, never made active, is not**"), Facing->IsFlameAskedToBurn());
	Stone->SetActive(false);
	TestFalse(TEXT("**made inactive again, it is not**"), Stone->IsFlameAskedToBurn());

	// THE PACK'S HALF: THE TOMB AND THE FLAME.
	const UStaticMesh* Body = Stone->PlaceholderBody ? Stone->PlaceholderBody->GetStaticMesh() : nullptr;
	const bool bTomb = Body && Body->GetName().StartsWith(TEXT("SM_Tomb_"));
	if (bTomb)
	{
		TestEqual(TEXT("**drawn as tomb 1, SM_Tomb_02**"), Body->GetName(), AssetName(Stone_t::TombMeshPaths[1]));
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the HauntedVillage pack is not here, so the tomb mesh cannot be read; the flame's request above is"));
	}
	if (!FApp::CanEverRender())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("no effect component exists under -nullrhi (issue #559), so %s is seen only in the editor captures"), TEXT("the flame")));
	}
	else if (bTomb && Stone->Flame())
	{
		TestEqual(TEXT("**its flame is P_Ult_GreenFlames**"), FCataclysmParticleEffect::AssetOf(Stone->Flame()),
				  FString(Stone_t::FlamePath));
		TestFalse(TEXT("**inactive, its flame does not burn**"), Stone->Flame()->IsActive());
		Stone->SetActive(true);
		TestTrue(TEXT("**active, it burns**"), Stone->Flame()->IsActive());
		const FBox Bounds = Body->GetBoundingBox();
		TestEqual(TEXT("**on the top of the tomb's own bounds**"), Stone->Flame()->GetRelativeLocation().Z,
				  -Stone_t::HeightCm * 0.5 + (Bounds.Max.Z - Bounds.Min.Z), 0.5);
		Stone->SetActive(false);
		TestFalse(TEXT("**and out again**"), Stone->Flame()->IsActive());
	}
	else
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the HauntedVillage or Paragon Sevarog pack is not here, so the flame cannot be read"));
	}
	AddInfo(FString::Printf(TEXT("HEADSTONE LOOK: tomb %d; body %s; flame %s"), Stone->DressedAsTomb(),
							Body ? *Body->GetName() : TEXT("none"), *FCataclysmParticleEffect::AssetOf(Stone->Flame())));
	return true;
}

/**
 * THE GRAVEYARD'S DRESSING NEITHER COLLIDES NOR CHANGES THE NAVIGATION, AND THE BIER IS ALWAYS DRAWN. On the graveyard the
 * bier is drawn on the bier's cell, 4 m across, with no collision; the arch and the steps, where drawn, have none either,
 * and none of the three affects navigation. The steps lie between the mausoleum's face and 3 m before it. On an ordinary
 * floor built after it, all three are hidden. Where the packs are: the arch, the steps and the platform are the owner's
 * picks, and the steps climb towards the doorway, measured by tracing down onto them. Prints "GRAVEYARD DRESSING".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathBossVisualsDressingTest,
	"Cataclysm.DeathBossVisuals.TheGraveyardsArchStepsAndBierAreDrawnWithNoCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathBossVisualsDressingTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathBossVisualsTest;
	using Floor_t = ACataclysmDungeonFloor;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Floor_t* Floor = World->SpawnActor<Floor_t>(FVector(300.0, -700.0, 50.0), FRotator::ZeroRotator);
	const FCataclysmFloorPlan Plan = GraveyardPlan();
	if (!TestNotNull(TEXT("set-up: a floor"), Floor) || !TestTrue(TEXT("set-up: the graveyard builds"), Floor->Build(Plan)))
	{
		return false;
	}

	UStaticMeshComponent* Bier = Floor->GraveyardBier;
	if (!TestNotNull(TEXT("**the floor has a bier**"), Bier))
	{
		return false;
	}
	TestTrue(TEXT("**drawn on the graveyard, with or without a pack**"), Bier->IsVisible() && Bier->GetStaticMesh());
	const FBox BierBox = Bier->Bounds.GetBox();
	const FVector BierCell = Floor->WorldOfCell(Plan.Exit);
	TestEqual(TEXT("**4 m across**"), BierBox.GetSize().X, static_cast<double>(Floor_t::GraveyardBierAcrossCm), 2.0);
	TestEqual(TEXT("**on the bier's cell, along X**"), BierBox.GetCenter().X, BierCell.X, 2.0);
	TestEqual(TEXT("**and along Y**"), BierBox.GetCenter().Y, BierCell.Y, 2.0);
	TestEqual(TEXT("**standing on the ground**"), BierBox.Min.Z, Floor->GetActorLocation().Z, 1.0);
	for (int32 Slot = 0; Slot < Bier->GetNumMaterials(); ++Slot)
	{
		TestTrue(TEXT("**of the walls' stone, whichever model draws it**"), Bier->GetMaterial(Slot) && Bier->GetMaterial(Slot) == Floor->Walls->GetMaterial(0));
	}
	int32 Pieces = 0;
	for (UStaticMeshComponent* Piece : {Floor->GraveyardFront.Get(), Floor->GraveyardSteps.Get(), Bier})
	{
		TestFalse(FString::Printf(TEXT("**%s does not collide**"), *Piece->GetName()), Piece->IsCollisionEnabled());
		TestFalse(FString::Printf(TEXT("**nor does %s change the navigation**"), *Piece->GetName()),
				  Piece->CanEverAffectNavigation());
		Pieces += Piece->IsVisible() ? 1 : 0;
	}

	const UStaticMesh* Front = Floor->GraveyardFront->GetStaticMesh();
	const UStaticMesh* Steps = Floor->GraveyardSteps->GetStaticMesh();
	const UStaticMesh* Platform = Bier->GetStaticMesh();
	const FString Drawn = FString::Printf(TEXT("arch %s, steps %s, bier %s"), Front ? *Front->GetName() : TEXT("none"),
										  Steps ? *Steps->GetName() : TEXT("none"), Platform ? *Platform->GetName() : TEXT("none"));
	FString Climb;
	if (Pieces == 3)
	{
		const double Face = Floor->GetActorLocation().X + Floor_t::GraveyardInnerHalfLengthCm - Floor_t::GraveyardMausoleumDepthCm;
		const FBox StepsBox = Floor->GraveyardSteps->Bounds.GetBox();
		TestEqual(TEXT("**the arch is SM_Door_Open_Crypt_Var_01**"), Front->GetName(), AssetName(Floor_t::GraveyardFrontPath));
		TestEqual(TEXT("**the steps are SM_Stairs_Short_A_300**"), Steps->GetName(), AssetName(Floor_t::GraveyardStepsPath));
		TestEqual(TEXT("**the bier is SM_AssetPlatform**"), Platform->GetName(), AssetName(Floor_t::GraveyardBierPath));
		TestTrue(FString::Printf(TEXT("**the steps lie before the face, from %.0f to %.0f against %.0f**"), StepsBox.Min.X,
								 StepsBox.Max.X, Face),
				 StepsBox.Max.X <= Face + 5.0 && StepsBox.Min.X >= Face - Floor_t::GraveyardStepsDepthCm - 5.0);
		TestTrue(TEXT("**the arch is no taller than the wall**"),
				 Floor->GraveyardFront->Bounds.GetBox().GetSize().Z <= Floor_t::WallHeightCm + 1.0);

		// THE STEPS CLIMB TO THE DOORWAY (the owner, 2026-12-11: "Turn them to the door"), measured from the steps mesh's
		// own vertices, placed as the floor drew them: the highest fifth by height must stand more than 50 cm nearer the
		// face than the lowest fifth. Read from the mesh's source data, which the editor keeps whatever the renderer, or
		// from its render data's positions where there is none. No vertices read fails. A downward trace was tried
		// first and hit nothing under -nullrhi, its cause not measured.
		const FTransform Placed = Floor->GraveyardSteps->GetComponentTransform();
		TArray<FVector> Points;
		const TCHAR* Source = TEXT("nothing");
#if WITH_EDITORONLY_DATA
		if (const FMeshDescription* Description = Steps->GetMeshDescription(0))
		{
			Source = TEXT("its mesh description");
			const TVertexAttributesRef<const FVector3f> Positions = Description->GetVertexPositions();
			for (const FVertexID Vertex : Description->Vertices().GetElementIDs())
			{
				Points.Add(Placed.TransformPosition(FVector(Positions[Vertex])));
			}
		}
#endif
		const FStaticMeshRenderData* Render = Steps->GetRenderData();
		if (Points.Num() == 0 && Render && Render->LODResources.Num() > 0)
		{
			const FPositionVertexBuffer& Buffer = Render->LODResources[0].VertexBuffers.PositionVertexBuffer;
			if (Buffer.GetVertexData())
			{
				Source = TEXT("its render data");
				for (uint32 Index = 0; Index < Buffer.GetNumVertices(); ++Index)
				{
					Points.Add(Placed.TransformPosition(FVector(Buffer.VertexPosition(Index))));
				}
			}
		}
		const double Ground = Floor->GetActorLocation().Z;
		double HighX = 0.0, LowX = 0.0, Highest = 0.0;
		if (TestTrue(FString::Printf(TEXT("**the steps' vertices were read: %d from %s**"), Points.Num(), Source),
					 Points.Num() > 0))
		{
			Points.Sort([](const FVector& A, const FVector& B) { return A.Z < B.Z; });
			const int32 Fifth = FMath::Max(1, Points.Num() / 5);
			for (int32 Index = 0; Index < Fifth; ++Index)
			{
				LowX += Points[Index].X / Fifth;
				HighX += Points[Points.Num() - 1 - Index].X / Fifth;
			}
			Highest = Points.Last().Z - Ground;
		}
		TestTrue(FString::Printf(TEXT("**the steps climb towards the doorway: their highest fifth stands %.0f cm nearer the "
									  "face than their lowest**"), HighX - LowX),
				 HighX - LowX > 50.0);
		TestEqual(TEXT("**the doorway's glow stands on the steps' landing, as high as their highest vertex**"),
				  Floor->DoorwayGlowHeightCm(), Highest, 15.0);
		Climb = FString::Printf(TEXT("; steps: %d vertices from %s, highest fifth %.0f cm nearer the face, highest %.0f cm; "
									 "glow at %.0f cm"), Points.Num(), Source, HighX - LowX, Highest,
								Floor->DoorwayGlowHeightCm());
	}
	else
	{
		TestEqual(TEXT("**without the packs, the bier's cylinder is the one piece drawn**"), Pieces, 1);
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the HallowedDepths, MysticDungeon or Paragon Sevarog pack is not here, so the arch, steps and platform "
				 "cannot be read"));
	}

	// AN ORDINARY FLOOR AFTER IT: NOTHING OF THE GRAVEYARD'S.
	FCataclysmFloorRequest Ordinary;
	Ordinary.DungeonSeed = 2;
	Ordinary.FloorNumber = 1;
	if (TestTrue(TEXT("set-up: an ordinary floor builds"), Floor->Build(FCataclysmFloorGenerator::Generate(Ordinary))))
	{
		TestFalse(TEXT("**the bier is hidden on an ordinary floor**"), Bier->IsVisible());
		TestFalse(TEXT("**the arch too**"), Floor->GraveyardFront->IsVisible());
		TestFalse(TEXT("**and the steps**"), Floor->GraveyardSteps->IsVisible());
		TestEqual(TEXT("**with no steps drawn, the glow's place is the ground**"), Floor->DoorwayGlowHeightCm(), 0.0);
	}
	AddInfo(FString::Printf(TEXT("GRAVEYARD DRESSING: %d of 3 drawn; %s; bier %s%s"), Pieces, *Drawn,
							*BierBox.ToString(), *Climb));
	return true;
}

/**
 * THE MAUSOLEUM'S DOORWAY LIGHTS ONLY ON THE GRAVEYARD, AND GOES OUT. Off the graveyard it answers false and draws
 * nothing. On it, where the pack is, it answers true, its glow is `NS_MagicalGlowRays` and burns, and putting it out
 * stops it; where it is not, it answers false, and the Reaping's own lit rectangle is all there is. Prints "DOORWAY GLOW".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathBossVisualsDoorwayTest,
	"Cataclysm.DeathBossVisuals.TheMausoleumsDoorwayLightsOnlyOnTheGraveyardAndGoesOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathBossVisualsDoorwayTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathBossVisualsTest;
	using Floor_t = ACataclysmDungeonFloor;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	Floor_t* Floor = World->SpawnActor<Floor_t>(FVector::ZeroVector, FRotator::ZeroRotator);
	FCataclysmFloorRequest Ordinary;
	Ordinary.DungeonSeed = 2;
	Ordinary.FloorNumber = 1;
	if (!TestNotNull(TEXT("set-up: a floor"), Floor)
		|| !TestTrue(TEXT("set-up: an ordinary floor builds"), Floor->Build(FCataclysmFloorGenerator::Generate(Ordinary))))
	{
		return false;
	}
	TestFalse(TEXT("**off the graveyard it does not light**"), Floor->LightTheMausoleumDoorway(3.1f));
	TestNull(TEXT("**and draws nothing**"), Floor->MausoleumDoorwayGlow());
	TestFalse(TEXT("**and is not asked to be lit**"), Floor->IsMausoleumDoorwayAskedToBeLit());

	if (!TestTrue(TEXT("set-up: the graveyard builds"), Floor->Build(GraveyardPlan())))
	{
		return false;
	}
	const bool bLit = Floor->LightTheMausoleumDoorway(3.1f);
	// THE REQUEST, IN EVERY RUN: asked to be lit on the graveyard, and put out again.
	TestTrue(TEXT("**on the graveyard it is asked to be lit**"), Floor->IsMausoleumDoorwayAskedToBeLit());
	Floor->PutOutTheMausoleumDoorway();
	TestFalse(TEXT("**put out, it is not**"), Floor->IsMausoleumDoorwayAskedToBeLit());
	Floor->LightTheMausoleumDoorway(3.1f);
	if (!FApp::CanEverRender())
	{
		TestFalse(TEXT("**with nothing to render, no glow burns**"), Floor->IsMausoleumDoorwayLit());
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("no effect component exists under -nullrhi (issue #559), so %s is seen only in the editor captures"), TEXT("the doorway's glow")));
	}
	else if (bLit)
	{
		TestTrue(TEXT("**lit, its glow burns**"), Floor->IsMausoleumDoorwayLit());
		TestEqual(TEXT("**and is NS_MagicalGlowRays**"), FCataclysmParticleEffect::AssetOf(Floor->MausoleumDoorwayGlow()),
				  FString(Floor_t::GraveyardDoorwayGlowPath));
		Floor->PutOutTheMausoleumDoorway();
		TestFalse(TEXT("**put out, it does not**"), Floor->IsMausoleumDoorwayLit());
		TestTrue(TEXT("**and lights again**"), Floor->LightTheMausoleumDoorway(1.0f) && Floor->IsMausoleumDoorwayLit());
	}
	else
	{
		TestFalse(TEXT("**without the pack it is not lit**"), Floor->IsMausoleumDoorwayLit());
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the RPGEnvironmentVFX pack is not here, or its Niagara system did not build, so the glow cannot be read"));
	}
	AddInfo(FString::Printf(TEXT("DOORWAY GLOW: lit %d; glow %s"), bLit ? 1 : 0,
							*FCataclysmParticleEffect::AssetOf(Floor->MausoleumDoorwayGlow())));
	return true;
}

/**
 * A SOUL EMBER WEARS THE PACK'S EMBERS AND HIDES ITS ORB, OR SHOWS THE ORB WITHOUT THEM. Where the pack is, its effect is
 * `P_SoulStageEmbers` and its orb is hidden; where it is not, it has no effect and its orb is drawn. Prints "SOUL EMBER LOOK".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmDeathBossVisualsEmberTest,
	"Cataclysm.DeathBossVisuals.ASoulEmberWearsThePacksEmbersOrShowsItsOrb",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmDeathBossVisualsEmberTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmDeathBossVisualsTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a test world was created"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmDungeonFloor* Owner = World->SpawnActor<ACataclysmDungeonFloor>(FVector::ZeroVector, FRotator::ZeroRotator);
	ACataclysmSoulEmber* Ember =
		ACataclysmSoulEmber::Spawn(Owner, FVector(0.0, 0.0, 200.0), FVector(1000.0, 0.0, 200.0), 1.5f);
	if (!TestNotNull(TEXT("set-up: an ember"), Ember) || !TestNotNull(TEXT("set-up: with its orb"), Ember->OrbBody()))
	{
		return false;
	}
	if (!FApp::CanEverRender())
	{
		TestTrue(TEXT("**with nothing to render, its orb is drawn**"), Ember->OrbBody()->IsVisible());
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("no effect component exists under -nullrhi (issue #559), so %s is seen only in the editor captures"), TEXT("the ember's effect")));
	}
	else if (Ember->Effect())
	{
		TestEqual(TEXT("**its effect is P_SoulStageEmbers**"), FCataclysmParticleEffect::AssetOf(Ember->Effect()),
				  FString(ACataclysmSoulEmber::EffectPath));
		TestFalse(TEXT("**and its orb is hidden**"), Ember->OrbBody()->IsVisible());
	}
	else
	{
		TestTrue(TEXT("**without the pack its orb is drawn**"), Ember->OrbBody()->IsVisible());
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Sevarog pack is not here, so the ember's effect cannot be read"));
	}
	AddInfo(FString::Printf(TEXT("SOUL EMBER LOOK: effect %s; orb drawn %d"),
							*FCataclysmParticleEffect::AssetOf(Ember->Effect()), Ember->OrbBody()->IsVisible() ? 1 : 0));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
