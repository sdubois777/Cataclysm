// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmWarSpearLooks.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * WHAT WAR'S SPEAR SHOWS, AND WHAT ITS SKILL ENCHANTMENTS CHANGE IN IT, 2026-12-30. How it looks is judged in pictures. HERE: that each look is asked for at the
 * right moment and place, that it goes when what it shows is over, and that a trap a falling body sets off is seen as that body lands.
 */
namespace CataclysmWarSpearLooksTest
{
	using CataclysmWarLooksStage::EMoment;
	using CataclysmWarLooksStage::FStage;
	using CataclysmWarLooksStage::M;
	using EPart = ECataclysmMovementPart;
	using EPiece = ACataclysmSpearPiece::EDoes;

	const TCHAR* const Basic = TEXT("War_Spear_Basic");
	const TCHAR* const Impaler = TEXT("War_Spear_Heavy");
	const TCHAR* const Phalanx = TEXT("War_Spear_Support");
	const TCHAR* const IronFortress = TEXT("War_Spear_Ultimate");
	const TCHAR* const CavalryCharge = TEXT("War_Spear_Movement");
	const TCHAR* const Ballista = TEXT("War_Spear_Special");
	const TCHAR* const All[] = {Basic, Impaler, Phalanx, IronFortress, CavalryCharge, Ballista};

	TArray<ACataclysmSpearPiece*> Pieces(UWorld* World, EPiece What)
	{
		TArray<ACataclysmSpearPiece*> Found;
		for (TActorIterator<ACataclysmSpearPiece> It(World); It; ++It)
		{
			if (IsValid(*It) && It->Does() == What)
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	/** The test world's clock moves timers and no actor: every piece, and every machine's body, is moved by hand with it. */
	void Run(const FStage& Scene, float Seconds)
	{
		constexpr float Step = 0.02f;
		for (float Gone = 0.0f; Gone < Seconds - 0.001f; Gone += Step)
		{
			Scene.Wait(Step);
			for (TActorIterator<ACataclysmSpearPiece> It(Scene.World); It; ++It)
			{
				if (IsValid(*It) && It->IsActorTickEnabled())
				{
					It->Tick(Step);
				}
			}
			for (TActorIterator<ACataclysmMinion> It(Scene.World); It; ++It)
			{
				if (UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(*It); Shown && Shown->IsComponentTickEnabled())
				{
					Shown->TickComponent(Step, LEVELTICK_All, nullptr);
				}
			}
		}
	}

	float HealthOf(const AActor* One)
	{
		const UAbilitySystemComponent* const Its = One ? UCataclysmTargeting::AbilitySystemOf(One) : nullptr;
		return Its ? Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	/** Its only trap that waits, or null. */
	ACataclysmMinion* PlacesATrap(const FStage& Scene, const FVector& At)
	{
		Scene.Fill();
		if (!Scene.Uses(Scene.Learn(Impaler), At))
		{
			return nullptr;
		}
		Run(Scene, 0.1f);
		const TArray<ACataclysmMinion*> Traps = ACataclysmMinion::SkillTrapsOf(Scene.Player);
		return Traps.Num() == 1 ? Traps[0] : nullptr;
	}
}

#define CATACLYSM_WAR_SPEAR_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearFilesTest, "Cataclysm.WarSpearLooks.EverythingTheSixSkillsShowIsThereAndReadInAheadOfThem")
{
	using namespace CataclysmWarSpearLooksTest;
	TestTrue(TEXT("this weapon's models are one of the kinds the game asks"), FCataclysmOtherLook::All().Contains(&FCataclysmWarSpearLooks::Look()));
	int32 Files = 0;
	for (const TCHAR* const Row : All)
	{
		TestTrue(*FString::Printf(TEXT("%s has a look of its own"), Row), FCataclysmSkillVisuals::HasOwn(FName(Row)));
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf({FName(Row)});
		for (const FString& File : FCataclysmWarSpearLooks::Look().FilesOf(FName(Row)))
		{
			++Files;
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
			TestTrue(*(File + TEXT(" is read in ahead")), Ahead.Contains(File));
		}
	}
	TestTrue(*FString::Printf(TEXT("control: files were asked for (%d)"), Files), Files > 8);
	for (const FCataclysmMinionBody* const Body : FCataclysmMinionBodies::All())
	{
		for (const FCataclysmMinionBody* With = Body->With; With; With = With->With)
		{
			for (const FString& File : FCataclysmMinionBodies::FilesOf(*With))
			{
				TestNotNull(*(File + TEXT(", which an enchantment puts on, is there")), LoadObject<UObject>(nullptr, *File));
			}
		}
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearMovesTest, "Cataclysm.WarSpearLooks.EachSkillHasAMovementForEveryPartOfItsUse")
{
	using namespace CataclysmWarSpearLooksTest;
	const struct
	{
		const TCHAR* Row;
		EPart Part;
		const TCHAR* What;
	} Needs[] = {
		{Basic, EPart::Start, TEXT("the basic attack's thrust")},
		{Phalanx, EPart::Start, TEXT("Phalanx Stance's brace")},
		{Phalanx, EPart::Held, TEXT("and how it is held")},
		{Impaler, EPart::Start, TEXT("Impaler")},
		{IronFortress, EPart::Start, TEXT("Iron Fortress")},
		{IronFortress, EPart::Otherwise, TEXT("and the heave at its ropes")},
		{CavalryCharge, EPart::SetsOff, TEXT("Cavalry Charge's lowered spear")},
		{CavalryCharge, EPart::Held, TEXT("and its run")},
		{CavalryCharge, EPart::End, TEXT("and how it throws its load down")},
		{Ballista, EPart::Start, TEXT("Ballista")},
	};
	for (const auto& Need : Needs)
	{
		TestNotNull(Need.What, FCataclysmSkillMovements::Find(FName(Need.Row), Need.Part, 0));
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearShieldsTest, "Cataclysm.WarSpearLooks.PlankShieldsClapUpRoundEachMachineAndNoneIsLeft")
{
	using namespace CataclysmWarSpearLooksTest;
	const FStage Scene(TEXT("Spear"));
	ACataclysmMinion* const Machine = ACataclysmMinion::Spawn(Scene.Player, FVector(3.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Ballista"));
	ACataclysmMinion* const Shoots = ACataclysmMinion::Spawn(Scene.Player, FVector(-3.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Ballista"));
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(-9.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a machine"), Machine) || !TestNotNull(TEXT("set-up: another"), Shoots) || !TestNotNull(TEXT("set-up: an enemy"), Enemy))
	{
		return false;
	}
	for (ACataclysmMinion* const One : {Machine, Shoots})
	{
		if (AController* const Brain = One->GetController())
		{
			Brain->UnPossess();
		}
	}
	Run(Scene, 1.0f);
	ACataclysmSpearPiece* const Round = ACataclysmSpearPiece::Show(*Machine, FName(Phalanx), EPiece::Shields);
	ACataclysmSpearPiece* const Late = ACataclysmSpearPiece::Show(*Shoots, FName(Phalanx), EPiece::Shields);
	if (!TestNotNull(TEXT("set-up: shields"), Round) || !TestNotNull(TEXT("set-up: and round the other"), Late))
	{
		return false;
	}
	Run(Scene, 0.1f);
	Shoots->FireShotOfBolts(Enemy, {});
	Run(Scene, 0.02f);
	TestTrue(TEXT("one is up before the next"), Round->HowFarUp(0) > Round->HowFarUp(1) && Round->HowFarUp(1) > Round->HowFarUp(2));
	Run(Scene, 0.3f);
	for (int32 Index = 0; Index < ACataclysmSpearPiece::ShieldsEach; ++Index)
	{
		TestEqual(TEXT("**ALL THREE STAND**"), Round->HowFarUp(Index), 1.0f);
		TestEqual(TEXT("**WHERE THE MACHINE SHOOTS THEY LIE FLAT FOR IT**"), Late->HowFarUp(Index), 0.0f);
	}
	const FQuat Before = Round->GetModels()[1]->GetComponentQuat();
	Scene.Player->SetActorRotation(FRotator(0.0f, 140.0f, 0.0f));
	Machine->SetActorRotation(FRotator(0.0f, 70.0f, 0.0f));
	Run(Scene, 0.5f);
	TestTrue(TEXT("**THEY TURN NEITHER WITH THE PLAYER NOR WITH THE MACHINE**"), Before.Equals(Round->GetModels()[1]->GetComponentQuat(), 0.01));
	TestEqual(TEXT("and clap up again after the shot"), Late->HowFarUp(0), 1.0f);

	TestTrue(TEXT("it is one of these looks that ends"), FCataclysmWarSpearLooks::Look().End(*Round));
	TestTrue(TEXT("and may be asked twice"), FCataclysmWarSpearLooks::Look().End(*Round));
	Run(Scene, 0.4f);
	TestEqual(TEXT("**THE BUFF OVER, ONLY THE OTHER MACHINE'S ARE LEFT**"), Pieces(Scene.World, EPiece::Shields).Num(), 1);
	Shoots->Destroy();
	Run(Scene, 0.4f);
	TestEqual(TEXT("**AND NONE ROUND A MACHINE THAT IS GONE**"), Pieces(Scene.World, EPiece::Shields).Num(), 0);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearPhalanxTest, "Cataclysm.WarSpearLooks.PhalanxStanceShieldsItsMachinesButNoTrapAndTiesClothToTheSpear")
{
	using namespace CataclysmWarSpearLooksTest;
	FStage Scene(TEXT("Spear"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
	TInlineComponentArray<UStaticMeshComponent*> Held(Scene.Player);
	UStaticMeshComponent* Spear = nullptr;
	for (UStaticMeshComponent* const One : Held)
	{
		Spear = One->GetFName() == TEXT("RightHandWeapon") ? One : Spear;
	}
	if (!TestNotNull(TEXT("set-up: the hand"), Spear))
	{
		return false;
	}
	Spear->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Spear->SetRelativeLocation(FVector(0.0, 0.0, 30.0));
	Spear->SetVisibility(true, true);
	ACataclysmMinion* const Machine = ACataclysmMinion::Spawn(Scene.Player, FVector(3.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Ballista"));
	if (!TestNotNull(TEXT("set-up: a machine"), Machine) || !TestNotNull(TEXT("set-up: a trap"), PlacesATrap(Scene, FVector(0.0f, 4.0f * M, 0.0f))))
	{
		return false;
	}
	Run(Scene, 1.0f);
	Scene.Fill();
	if (!TestTrue(TEXT("set-up: it is used"), Scene.Uses(Scene.Learn(Phalanx), FVector(3.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	Run(Scene, 2.0f);
	const TArray<ACataclysmSpearPiece*> Shields = Pieces(Scene.World, EPiece::Shields);
	if (TestEqual(TEXT("**SHIELDS ROUND THE MACHINE ALONE**"), Shields.Num(), 1))
	{
		TestTrue(TEXT("that one"), Shields[0]->WhatItIsOn() == Machine);
	}
	const TArray<ACataclysmSpearPiece*> Cloth = Pieces(Scene.World, EPiece::ClothOnTheSpear);
	if (TestEqual(TEXT("**AND ONE CLOTH ON THE SPEAR**"), Cloth.Num(), 1))
	{
		TestTrue(TEXT("seen"), Cloth[0]->GetModels()[0]->IsVisible());
		Spear->SetVisibility(false, true);
		Run(Scene, 0.04f);
		TestFalse(TEXT("**NOT IN THE AIR WHILE THE HAND HOLDS NOTHING**"), Cloth[0]->GetModels()[0]->IsVisible());
	}
	Run(Scene, 8.0f);
	TestEqual(TEXT("**EIGHT SECONDS ON NOTHING OF IT IS LEFT**"),
			  Pieces(Scene.World, EPiece::Shields).Num() + Pieces(Scene.World, EPiece::ClothOnTheSpear).Num(), 0);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearLateTrapTest, "Cataclysm.WarSpearLooks.ATrapTheThrownBodySetsOffIsSeenAsThatBodyLands")
{
	using namespace CataclysmWarSpearLooksTest;
	for (const float Later : {0.0f, 0.16f})
	{
		FStage Scene(TEXT("Spear"));
		const FVector Stands(0.0f, 4.0f * M, 0.0f);
		ACataclysmMinion* const Trap = PlacesATrap(Scene, Stands);
		if (!TestNotNull(TEXT("set-up: a trap"), Trap))
		{
			return false;
		}
		Run(Scene, 0.4f);
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(Trap->GetActorLocation() + FVector(0.5f * M, 0.0f, 0.0f));
		const float Before = HealthOf(Enemy);
		Scene.Answer.Asked.Reset();
		const FVector Place = Trap->GetActorLocation();
		TestEqual(TEXT("set-up: it is set off"),
				  ACataclysmMinion::SetOffSkillTrapsNear(Scene.Player, &Place, 3.0f * M, /*bNearestOnly=*/false, /*Except=*/nullptr, /*bEvenForADeadPlayer=*/false, Later), 1);
		Scene.System->DrainQueuedSkillTrapSetOffs();
		TestTrue(TEXT("**ITS BLOW LANDS AT ONCE**"), HealthOf(Enemy) < Before);
		TestEqual(TEXT("**AND IS SEEN THEN, OR NOT YET**"), Scene.At(Impaler, EMoment::AtTheDevice).Num(), Later > 0.0f ? 0 : 1);
		TestEqual(TEXT("so on whom it struck"), Scene.At(Impaler, EMoment::Hit).Num(), Later > 0.0f ? 0 : 1);
		Run(Scene, 0.2f);
		const auto Off = Scene.At(Impaler, EMoment::AtTheDevice);
		if (TestEqual(TEXT("**ONCE, IN THE END**"), Off.Num(), 1))
		{
			TestTrue(TEXT("where the trap stood"), FVector::Dist2D(Off[0].At, Place) < 1.0f * M);
		}
		TestEqual(TEXT("and once on whom it struck"), Scene.At(Impaler, EMoment::Hit).Num(), 1);
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearGrowsTest, "Cataclysm.WarSpearLooks.MoreTipsComeOutAsTheImpalerThatWaitsReachesFarther")
{
	using namespace CataclysmWarSpearLooksTest;
	const FStage Scene(TEXT("Spear"));
	if (!TestNotNull(TEXT("CONTROL: a trap without the enchantment"), PlacesATrap(Scene, FVector(0.0f, 4.0f * M, 0.0f))))
	{
		return false;
	}
	Run(Scene, 3.0f);
	TestEqual(TEXT("shows no tips"), Pieces(Scene.World, EPiece::Tips).Num(), 0);

	const FStage Grows(TEXT("Spear"));
	Grows.Wears({{TEXT("trap_blast_grows_metres_per_second"), 0.5f}});
	ACataclysmMinion* const Trap = PlacesATrap(Grows, FVector(0.0f, 4.0f * M, 0.0f));
	if (!TestNotNull(TEXT("set-up: a trap with it"), Trap))
	{
		return false;
	}
	Run(Grows, 3.0f);
	const TArray<ACataclysmSpearPiece*> Tips = Pieces(Grows.World, EPiece::Tips);
	if (!TestEqual(TEXT("**ONE FIELD OF TIPS ROUND IT**"), Tips.Num(), 1))
	{
		return false;
	}
	const int32 Few = Tips[0]->TipsSeen();
	Run(Grows, 6.0f);
	TestTrue(*FString::Printf(TEXT("**MORE AS IT REACHES FARTHER** (%d, then %d)"), Few, Tips[0]->TipsSeen()), Few > 0 && Tips[0]->TipsSeen() > Few);
	TestEqual(TEXT("in the end all of them"), Tips[0]->TipsSeen(), ACataclysmSpearPiece::MostTips);
	Trap->Destroy();
	Run(Grows, 0.6f);
	TestEqual(TEXT("**AND NONE STAYS WITHOUT ITS TRAP**"), Pieces(Grows.World, EPiece::Tips).Num(), 0);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearBarbsTest, "Cataclysm.WarSpearLooks.ItsStakesHaveBarbsOnceTheirBleedLandsAtTwiceItsStrength")
{
	using namespace CataclysmWarSpearLooksTest;
	for (const float Chance : {0.0f, 200.0f})
	{
		const FStage Scene(TEXT("Spear"));
		if (Chance > 0.0f)
		{
			Scene.Wears({{TEXT("bleed_chance"), Chance}});
		}
		const ACataclysmMinion* const Trap = PlacesATrap(Scene, FVector(0.0f, 4.0f * M, 0.0f));
		const FCataclysmMinionBody* const Body = Trap ? FCataclysmMinionBodies::For(*Trap) : nullptr;
		if (!TestTrue(TEXT("set-up: a trap with a body"), Body && Body->Parts.Num() > 1))
		{
			return false;
		}
		TestEqual(*FString::Printf(TEXT("**BARBS AT %.0f PERCENT**"), Chance), FString(Body->Parts[1].Mesh).Contains(TEXT("Barbed")), Chance > 0.0f);
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearFanTest, "Cataclysm.WarSpearLooks.EachBoltOfAFanLiesInAGrooveOfItsOwnAndLeavesFromThere")
{
	using namespace CataclysmWarSpearLooksTest;
	for (const int32 Extra : {0, 2, 3, 4})
	{
		const FStage Scene(TEXT("Spear"));
		if (Extra > 0)
		{
			Scene.Wears({{ACataclysmMinion::MachineExtraBoltsStat, static_cast<float>(Extra)}});
		}
		auto* const Skill = Scene.Learn<UCataclysmDeployableSkill>(Ballista);
		if (!TestTrue(TEXT("set-up: a ballista is placed"), Scene.Uses(Skill, FVector(3.0f * M, 0.0f, 0.0f)) && Skill->Deployed.Num() == 1))
		{
			return false;
		}
		ACataclysmMinion* const Machine = Skill->Deployed[0];
		const FString Said = FString::Printf(TEXT("%d more bolts"), Extra);
		const FCataclysmMinionBody* const Body = FCataclysmMinionBodies::For(*Machine);
		if (!TestNotNull(*(Said + TEXT(": it has a body")), Body))
		{
			return false;
		}
		TArray<const FCataclysmBodyPart*> Lie;
		int32 Triangles = 0;
		TSet<const UMaterialInterface*> Wears;
		for (const FCataclysmBodyPart& Part : Body->Parts)
		{
			if (Part.IsAShot())
			{
				Lie.Add(&Part);
			}
			const UStaticMesh* const Model = LoadObject<UStaticMesh>(nullptr, Part.Mesh);
			if (TestNotNull(*(Said + TEXT(": ") + Part.Mesh + TEXT(" is there")), Model))
			{
				Triangles += Model->GetNumTriangles(0);
				for (const FStaticMaterial& Each : Model->GetStaticMaterials())
				{
					Wears.Add(Each.MaterialInterface);
				}
			}
		}
		TestEqual(*(Said + TEXT(": **AS MANY LIE ON IT AS ONE SHOT FIRES**")), Lie.Num(), 1 + Extra);
		TestTrue(*(Said + FString::Printf(TEXT(": %d parts, %d triangles, %d materials"), Body->Parts.Num(), Triangles, Wears.Num())),
				 Body->Parts.Num() <= (Extra == 4 ? FCataclysmMinionBodies::MostPartsOfTheRoundWall : FCataclysmMinionBodies::MostParts) && Triangles < 8000 && Wears.Num() <= 2);
		TestTrue(*(Said + TEXT(": it comes with the blow as the plain one does")), Body->bComesWithTheBlow && Body->bShowsItsHits);

		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(12.0f * M, 0.0f, 0.0f));
		Run(Scene, 1.5f);
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
		{
			return false;
		}
		Machine->FireShotOfBolts(Enemy, Machine->ExtraBoltsOfAShot());
		if (!TestEqual(*(Said + TEXT(": the shot")), Machine->BoltsOfTheLastShot.Num(), Lie.Num()))
		{
			return false;
		}
		for (int32 Index = 1; Index < Lie.Num(); ++Index)
		{
			// THE SAME SIDE: the one that lies to the left flies to the left, and the outer one farther out.
			const float Flies = ACataclysmMinion::ExtraBoltDegrees(Index - 1);
			TestEqual(*FString::Printf(TEXT("%s: **BOLT %d LIES ON THE SIDE IT FLIES TO**"), *Said, Index), Lie[Index]->OpenTurned.Yaw, 0.5 * Flies, 0.01);
			TestTrue(*FString::Printf(TEXT("%s: bolt %d beside the middle"), *Said, Index), Lie[Index]->OpenAt.Y * Flies > 0.0);
			const ACataclysmProjectile* const One = Cast<ACataclysmProjectile>(Machine->BoltsOfTheLastShot[Index].Get());
			const ACataclysmProjectile* const Middle = Cast<ACataclysmProjectile>(Machine->BoltsOfTheLastShot[0].Get());
			if (One && Middle && One->PlaceholderBody && Middle->PlaceholderBody && One->PlaceholderBody->GetStaticMesh())
			{
				const double Apart = FVector::Dist2D(One->PlaceholderBody->GetComponentLocation(), Middle->PlaceholderBody->GetComponentLocation());
				TestTrue(*FString::Printf(TEXT("%s: **AND BOLT %d LEAVES FROM ITS OWN GROOVE** (%.0f cm beside the middle one)"), *Said, Index, Apart), Apart > 10.0);
			}
		}
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearDraggedTest, "Cataclysm.WarSpearLooks.AMachineCalledBackIsSeenToComeAndStandsWhereItIs")
{
	using namespace CataclysmWarSpearLooksTest;
	const TCHAR* const Cube = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FCataclysmBodyPart Parts[] = {{.Mesh = Cube}, {.Mesh = Cube, .OpenAt = FVector(0.0f, 0.0f, 60.0f), .ClosedMoved = FVector(0.0f, 0.0f, -40.0f), .Lasts = 0.2f}};
	const FCataclysmMinionBody Rows[] = {{.SkillRow = IronFortress, .Parts = Parts, .bIsDraggedWhenMoved = true}, {.TypeName = TEXT("Ballista"), .Parts = Parts}};
	const FCataclysmMinionBodies::FScopedRows Scoped(Rows);
	const FStage Scene(TEXT("Spear"));
	const FVector Was(10.0f * M, 0.0f, 0.0f), Is(2.0f * M, 0.0f, 0.0f);
	for (const bool bDragged : {false, true})
	{
		ACataclysmMinion* const Machine = ACataclysmMinion::Spawn(Scene.Player, Was, /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Ballista"));
		if (!TestNotNull(TEXT("set-up: a machine"), Machine))
		{
			return false;
		}
		if (bDragged)
		{
			Machine->SummoningSkillRow = FName(IronFortress);
		}
		Run(Scene, 0.6f);
		const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Machine);
		if (!TestTrue(TEXT("set-up: it shows a body"), Shown && Shown->GetStand()))
		{
			return false;
		}
		const FVector StoodAt = Machine->GetActorLocation();
		const FVector Belongs = Shown->GetStand()->GetRelativeLocation();
		Machine->MoveGadgetTo(Is);
		UCataclysmMinionBodyComponent::IsPulledHere(*Machine, StoodAt);
		TestTrue(TEXT("the machine itself is there at once"), FVector::Dist2D(Machine->GetActorLocation(), Is) < 1.0);
		Run(Scene, 0.12f);
		const double Off = FVector::Dist2D(Shown->GetStand()->GetComponentLocation(), Machine->GetActorLocation());
		if (bDragged)
		{
			TestTrue(*FString::Printf(TEXT("**IT IS SEEN ON ITS WAY** (%.0f cm off)"), Off), Off > 50.0 && Off < 790.0);
			TestTrue(TEXT("folded up"), Shown->PartPlaceNow(1).GetLocation().Z < 30.0);
			TestTrue(TEXT("and still seen"), Shown->PartIsSeenNow(1));
			TestEqual(TEXT("a rope to it"), Pieces(Scene.World, EPiece::Rope).Num(), 1);
		}
		else
		{
			TestTrue(TEXT("CONTROL: any other machine is seen where it is"), Off < 1.0);
		}
		Run(Scene, 0.7f);
		TestTrue(TEXT("**AND THEN WHERE IT IS**"), Shown->GetStand()->GetRelativeLocation().Equals(Belongs, 0.01));
		TestEqual(TEXT("open again"), Shown->PartPlaceNow(1).GetLocation().Z, 60.0, 0.1);
		TestEqual(TEXT("**NO ROPE IS LEFT**"), Pieces(Scene.World, EPiece::Rope).Num(), 0);
		Machine->Destroy();
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearWaitsTest, "Cataclysm.WarSpearLooks.AMachineDoesNothingBeforeTheBlowThatBringsIt")
{
	using namespace CataclysmWarSpearLooksTest;
	for (const TCHAR* const Row : {Ballista, IronFortress})
	{
		const FStage Scene(TEXT("Spear"));
		auto* const Skill = Scene.Learn<UCataclysmDeployableSkill>(Row);
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s is used"), Row), Scene.Uses(Skill, FVector(3.0f * M, 0.0f, 0.0f))) || !TestFalse(TEXT("set-up: it places machines"), Skill->Deployed.IsEmpty()))
		{
			return false;
		}
		const float Blow = Scene.Player->SecondsUntilTheSwingConnects();
		if (Blow <= 0.0f)
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("the movement of %s is not made yet, so no blow lies ahead"), Row));
			continue;
		}
		const float Now = static_cast<float>(Scene.World->GetTimeSeconds());
		float Last = 0.0f;
		for (const ACataclysmMinion* const Machine : Skill->Deployed)
		{
			const FString Each = FString::Printf(TEXT("%s, %s"), Row, *Machine->TypeName);
			const float Waits = Machine->ActsFromSeconds() - Now;
			// UNFOLDED FIRST, but for the one whose text says that it is armed at once.
			const float Unfolds = Row == IronFortress ? 0.0f : ACataclysmMinion::SecondsToRise(Machine->TypeName);
			TestTrue(*(Each + FString::Printf(TEXT(": **NOTHING BEFORE THE BLOW** (acts after %.2f s, the blow falls after %.2f)"), Waits, Blow)), Waits >= Blow + Unfolds - 0.001f);
			TestTrue(*(Each + TEXT(": and at most a fifth of a second later")), Waits <= Blow + Unfolds + 0.201f);
			TestTrue(*(Each + TEXT(": the rules know")), Machine->IsStillRising());
			if (Machine->IsGadget())
			{
				TestEqual(*(Each + TEXT(": it stands for good all the same")), Machine->GetLifeSpan(), 0.0f, 0.001f);
			}
			else
			{
				TestEqual(*(Each + TEXT(": **AND ITS TIME IS LONGER BY THAT**")), Machine->GetLifeSpan(), ACataclysmMinion::SkillTrapSeconds + Waits, 0.01f);
			}
			Last = FMath::Max(Last, Waits);
		}
		Run(Scene, Last + 0.05f);
		for (const ACataclysmMinion* const Machine : Skill->Deployed)
		{
			TestFalse(*(FString(Row) + TEXT(": then it acts")), Machine->IsStillRising());
		}
		// CONTROL: one that no blow brings waits for its unfolding alone.
		const ACataclysmMinion* const Other = ACataclysmMinion::Spawn(Scene.Player, FVector(0.0f, 5.0f * M, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Ballista"));
		TestTrue(TEXT("CONTROL: one placed without a blow does not wait for one"),
				 Other && FMath::IsNearlyEqual(Other->ActsFromSeconds() - static_cast<float>(Scene.World->GetTimeSeconds()), ACataclysmMinion::SecondsToRise(TEXT("Ballista")), 0.01f)
					 && UCataclysmMinionBodyComponent::SecondsUntilItComes(*Other) == 0.0f);
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearNextFloorTest, "Cataclysm.WarSpearLooks.NoShieldAndNoTipFoldsAwayOnTheNextFloor")
{
	using namespace CataclysmWarSpearLooksTest;
	const FStage Scene(TEXT("Spear"));
	ACataclysmMinion* const Machine = ACataclysmMinion::Spawn(Scene.Player, FVector(5.0f * M, 0.0f, 0.0f), /*Lifetime=*/60.0f, /*bBurns=*/false, TEXT("Ballista"));
	if (!TestNotNull(TEXT("set-up: a machine"), Machine))
	{
		return false;
	}
	ACataclysmSpearPiece::Show(*Machine, FName(IronFortress), EPiece::Shields);
	ACataclysmSpearPiece::Show(*Machine, FName(IronFortress), EPiece::Tips);
	ACataclysmSpearPiece::Show(*Scene.Player, FName(IronFortress), EPiece::Holds);
	TestTrue(TEXT("set-up: shields and tips"), Pieces(Scene.World, EPiece::Shields).Num() == 1 && Pieces(Scene.World, EPiece::Tips).Num() == 1);
	UCataclysmFloorContents::ClearTheFloor(*Scene.World, /*bCarryFollowers=*/false);
	TestEqual(TEXT("**NO SHIELD IS LEFT**"), Pieces(Scene.World, EPiece::Shields).Num(), 0);
	TestEqual(TEXT("**AND NO TIP**"), Pieces(Scene.World, EPiece::Tips).Num(), 0);
	TestEqual(TEXT("CONTROL: what is on the player goes along"), Pieces(Scene.World, EPiece::Holds).Num(), 1);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
