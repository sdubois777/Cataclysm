// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmWarSpearLooks.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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

	/**
	 * The test world's clock moves timers and no actor: every piece, and every machine's body, is moved by hand with it. BY THE SAME STEP: `FStage::Wait` moves
	 * the world by a twentieth of a second at least, and until 2026-12-30 the world here ran two and a half times as fast as the pieces, which is what four of
	 * these tests failed by in the first engine run.
	 */
	void Run(const FStage& Scene, float Seconds)
	{
		constexpr float Step = 0.02f;
		for (float Gone = 0.0f; Gone < Seconds - 0.001f; Gone += Step)
		{
			CataclysmTestWorld::RunClock(Scene.World, Step, Step);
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
		Run(Scene, 0.3f);
		const TArray<ACataclysmMinion*> Traps = ACataclysmMinion::SkillTrapsOf(Scene.Player);
		return Traps.Num() == 1 ? Traps[0] : nullptr;
	}

	/** A floor under the player, who stands on it as in the game: what is put down beside or before its user asks for floor there. */
	bool StandsOnAFloor(const FStage& Scene)
	{
		// AND WHAT ITS BROKEN GROUND IS MADE OF IS HERE, as the game has it before a skill is used: without its files no ground is broken at all.
		for (const TCHAR* const Row : All)
		{
			FCataclysmReadyAssets::LoadAhead(ACataclysmGroundLook::FilesOf(FName(Row)), /*bWait=*/true);
		}
		return Scene.LaysAFloor() && Scene.Player->SetActorLocation(FVector(0.0, 0.0, Scene.Player->GetSimpleCollisionHalfHeight()));
	}

	template <typename T>
	TArray<T*> Every(UWorld* World)
	{
		TArray<T*> Found;
		for (TActorIterator<T> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				Found.Add(*It);
			}
		}
		return Found;
	}

	constexpr const TCHAR* TallShield = TEXT("/Game/Models/War/SM_War_TallShield_shield.SM_War_TallShield_shield");
	constexpr const TCHAR* PaleBolt = TEXT("/Game/Models/War/SM_War_PaleBolt_bolt.SM_War_PaleBolt_bolt");
	constexpr const TCHAR* SplitStake = TEXT("/Game/Models/War/SM_War_SplitStake1_stake.SM_War_SplitStake1_stake");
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
	// WHAT THE OWNER DID NOT SEE IN THE FIRST FILMS ("NO SHIELD EVER APPEARS", 2026-12-30) was knee high: 80 to 100 cm high and 55 cm wide is the order.
	if (const UStaticMesh* const Planks = LoadObject<UStaticMesh>(nullptr, TallShield); TestNotNull(TEXT("the shield's planks are there"), Planks))
	{
		const FVector Size = Planks->GetBounds().BoxExtent * 2.0;
		TestTrue(*FString::Printf(TEXT("**A SHIELD IS 80 CM HIGH OR MORE AND 50 CM WIDE OR MORE** (%.0f high, %.0f wide)"), Size.Z, Size.Y), Size.Z >= 80.0 && Size.Y >= 50.0);
	}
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
	// LEANT BACK ON ITS PROP, so that the camera, which looks down, sees its face and not its upper edge.
	TestEqual(TEXT("**A STANDING SHIELD LEANS BACK**"), static_cast<float>(Round->GetModels()[1]->GetComponentRotation().Pitch), ACataclysmSpearPiece::LeansBackDegrees, 1.0f);
	TestEqual(TEXT("and clap up again after the shot"), Late->HowFarUp(0), 1.0f);
	// ONE PUFF FOR EACH SHIELD THAT COMES TO STAND: the three of the first, and the three of the other once its shot is out.
	TestEqual(TEXT("**DUST AT THE FOOT OF EACH AS IT CLAPS UP**"), Scene.At(Phalanx, EMoment::Rises).Num(), 2 * ACataclysmSpearPiece::ShieldsEach);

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
	Run(Scene, 2.5f);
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
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
		const FVector Stands(0.0f, 4.0f * M, 0.0f);
		ACataclysmMinion* const Trap = PlacesATrap(Scene, Stands);
		if (!TestNotNull(TEXT("set-up: a trap"), Trap))
		{
			return false;
		}
		Run(Scene, 1.5f);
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
		// WHAT THE BLOW LEAVES ON THAT ENEMY waited for the trap's skill, which is gone as its cast ends: no stake through the foot and no bleeding were
		// ever shown for a trap that Cavalry Charge's slam set off (the readers of 2026-12-30). It is held by the user's body now.
		TestEqual(TEXT("**AND THE STAKE THROUGH ITS FOOT THEN, OR NOT YET**"), Pieces(Scene.World, EPiece::ThroughTheFoot).Num(), Later > 0.0f ? 0 : 1);
		Run(Scene, 0.2f);
		const TArray<ACataclysmSpearPiece*> Nails = Pieces(Scene.World, EPiece::ThroughTheFoot);
		if (TestEqual(TEXT("**ONE STAKE THROUGH ITS FOOT, IN THE END**"), Nails.Num(), 1))
		{
			TestTrue(TEXT("that enemy's"), Nails[0]->WhatItIsOn() == Enemy);
		}
		const auto Off = Scene.At(Impaler, EMoment::AtTheDevice);
		if (TestEqual(TEXT("**ONCE, IN THE END**"), Off.Num(), 1))
		{
			TestTrue(TEXT("where the trap stood"), FVector::Dist2D(Off[0].At, Place) < 1.0f * M);
		}
		TestEqual(TEXT("and once on whom it struck"), Scene.At(Impaler, EMoment::Hit).Num(), 1);
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearNailLeavesTest, "Cataclysm.WarSpearLooks.TheNailGoesBackIntoTheFloorWhenItsEnemyIsMovedOffIt")
{
	using namespace CataclysmWarSpearLooksTest;
	FStage Scene(TEXT("Spear"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
	ACataclysmMinion* const Trap = PlacesATrap(Scene, FVector(0.0f, 4.0f * M, 0.0f));
	if (!TestNotNull(TEXT("set-up: a trap"), Trap))
	{
		return false;
	}
	Run(Scene, 1.5f);
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(Trap->GetActorLocation() + FVector(0.5f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: an enemy steps on it"), Enemy && Trap->TriggerSkillTrap(Enemy)))
	{
		return false;
	}
	const auto Nails = [&Scene]() { return Pieces(Scene.World, EPiece::ThroughTheFoot); };
	if (!TestEqual(TEXT("set-up: a stake through its foot"), Nails().Num(), 1) || !TestFalse(TEXT("set-up: with its model"), Nails()[0]->GetModels().IsEmpty()))
	{
		return false;
	}
	const FVector NailedAt = Enemy->GetActorLocation();
	const FVector In = Nails()[0]->GetModels()[0]->GetComponentLocation();
	// CONTROL: a foot that shifts by less than 40 cm keeps its nail, and the nail is in the floor: it does not follow the leg.
	Enemy->SetActorLocation(NailedAt + FVector(30.0f, 0.0f, 0.0f));
	Run(Scene, 0.3f);
	if (!TestEqual(TEXT("CONTROL: it stays for a foot that shifts 30 cm"), Nails().Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: and stays where it is"), Nails()[0]->GetModels()[0]->GetComponentLocation().Equals(In, 0.5));
	// THE RULES STAY AS THEY ARE: whether a push moves an enemy that is pinned is theirs to say. WHAT IS SEEN FOLLOWS THEM: once the enemy is more
	// than 40 cm from where it was nailed, the nail is gone within 0.2 seconds; while it is not, the nail holds.
	UCataclysmSkillEffects::ApplyKnockback(Scene.Player, Enemy, 4.0f * M);
	const bool bPushedOff = FVector::Dist2D(Enemy->GetActorLocation(), NailedAt) > ACataclysmSpearPiece::ComesOutWhenTheFootIsCm;
	AddInfo(FString::Printf(TEXT("A push moved the pinned enemy to %.0f cm from where it was nailed."), FVector::Dist2D(Enemy->GetActorLocation(), NailedAt)));
	Run(Scene, 0.1f);
	if (bPushedOff && TestEqual(TEXT("it is still seen as it goes"), Nails().Num(), 1))
	{
		TestTrue(TEXT("**PUSHED OFF IT: THE NAIL GOES BACK INTO THE FLOOR**"), Nails()[0]->GetModels()[0]->GetComponentLocation().Z < In.Z - 5.0);
	}
	Run(Scene, 0.2f);
	TestEqual(TEXT("**A NAIL STANDS ONLY UNDER A FOOT THAT IS ON IT**"), Nails().Num(), bPushedOff ? 0 : 1);
	if (!bPushedOff)
	{
		// WHATEVER MOVES IT, then.
		Enemy->SetActorLocation(NailedAt + FVector(1.0f * M, 0.0f, 0.0f));
		Run(Scene, ACataclysmSpearPiece::ComesOutSeconds + 0.1f);
		TestEqual(TEXT("**MOVED OFF IT: THE NAIL IS GONE WITHIN 0.2 SECONDS**"), Nails().Num(), 0);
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
	// "WHAT SHOWS THAT A STAKE BREAKS THROUGH IS A LOW COLLAR OF BROKEN FLOOR AT ITS FOOT: three to five lifted pieces" (the coordinating session, 2026-12-30).
	TestTrue(*FString::Printf(TEXT("**A COLLAR OF THREE TO FIVE LIFTED PIECES ROUND EACH** (%d pieces)"), Tips[0]->CollarPieces()),
			 Tips[0]->CollarPieces() >= 3 * ACataclysmSpearPiece::MostTips && Tips[0]->CollarPieces() <= 5 * ACataclysmSpearPiece::MostTips);
	TArray<UInstancedStaticMeshComponent*> Drawn;
	Tips[0]->GetComponents(Drawn);
	TestTrue(TEXT("**OF TWO MODELS, EACH DRAWN MANY TIMES**"), Drawn.Num() == 2);
	// AS IT GOES OFF each of them has its own puff at its foot, as far out as it has grown, and no burst in the middle.
	TestEqual(TEXT("CONTROL: nothing while it waits"), Grows.At(Impaler, EMoment::StakesBreakOut).Num(), 0);
	Tips[0]->GoOff();
	Run(Grows, 0.06f);
	const auto Out = Grows.At(Impaler, EMoment::StakesBreakOut);
	if (TestEqual(TEXT("**ONE EFFECT FOR ALL THE STAKES THAT COME OUT WHOLE**"), Out.Num(), 1))
	{
		TestTrue(TEXT("round the trap"), FVector::Dist2D(Out[0].At, Trap->GetActorLocation()) < 1.0f * M);
		TestTrue(*FString::Printf(TEXT("**AS FAR OUT AS THE FARTHEST OF THEM STANDS** (%.0f cm drawn)"), Out[0].DrawnCm),
				 Out[0].DrawnCm > ACataclysmSpearPiece::TipsFromCm && Out[0].DrawnCm <= ACataclysmSpearPiece::TipsToCm);
	}
	// THEY SINK BACK, and a trap that is kept begins anew with its tips.
	Run(Grows, 1.6f);
	TestEqual(TEXT("and once"), Grows.At(Impaler, EMoment::StakesBreakOut).Num(), 1);
	TestEqual(TEXT("set-up: its tips wait again"), Tips[0]->TipsSeen(), ACataclysmSpearPiece::MostTips);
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
		Run(Scene, 3.0f);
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
				// THE MIDDLE OF WHAT IS DRAWN, not where its model has its nought: every bolt of a bow has that at the bow's own foot.
				const double Apart = FVector::Dist2D(One->PlaceholderBody->Bounds.Origin, Middle->PlaceholderBody->Bounds.Origin);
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
		Run(Scene, 0.1f);
		if (bDragged)
		{
			// "AT THEIR NEW PLACE WITHIN ONE PICTURE AND NO ROPE IS SEEN" (the coordinating session, 2026-12-30): the rope is taut first, and nothing moves.
			TestEqual(TEXT("**THE ROPE IS TAUT**"), Pieces(Scene.World, EPiece::Rope).Num(), 1);
			TestTrue(TEXT("**AND THE MACHINE HAS NOT MOVED YET**"), FVector::Dist2D(Shown->GetStand()->GetComponentLocation(), StoodAt) < 1.0);
			const auto Dust = Scene.At(IronFortress, EMoment::MachineDragged);
			if (TestEqual(TEXT("**DUST BEHIND IT, ALONG ITS WAY**"), Dust.Num(), 1))
			{
				TestTrue(TEXT("from where it stood to where it is hauled"), FVector::Dist2D(Dust[0].At, StoodAt) < 1.0 && FVector::Dist2D(Dust[0].Toward, Is) < 1.0);
			}
		}
		Run(Scene, 0.14f);
		const double Off = FVector::Dist2D(Shown->GetStand()->GetComponentLocation(), Machine->GetActorLocation());
		if (bDragged)
		{
			TestTrue(*FString::Printf(TEXT("**IT IS SEEN ON ITS WAY** (%.0f cm off)"), Off), Off > 50.0 && Off < 790.0);
			TestTrue(TEXT("folded up"), Shown->PartPlaceNow(1).GetLocation().Z < 30.0);
			TestTrue(TEXT("and still seen"), Shown->PartIsSeenNow(1));
			TestEqual(TEXT("a rope to it"), Pieces(Scene.World, EPiece::Rope).Num(), 1);
			// IT MAY SHOOT FROM WHERE THE RULES HAVE IT, and slides on: a shot ended the drag, and the machine was there within one picture.
			UCataclysmMinionBodyComponent::Strikes(*Machine, nullptr);
			Run(Scene, 0.02f);
			const FVector OnItsWay = Shown->GetStand()->GetComponentLocation();
			const double StillOff = FVector::Dist2D(OnItsWay, Machine->GetActorLocation());
			TestTrue(*FString::Printf(TEXT("**A SHOT DOES NOT END THE DRAG** (%.0f cm off)"), StillOff), StillOff > 50.0 && StillOff < 790.0);
			// THE KEY IS PRESSED AGAIN WITHIN THE DRAG: the first ends where the machine is seen, and the second begins there with the same rope.
			const FVector Second = Is + FVector(0.0f, 4.0f * M, 0.0f);
			Machine->MoveGadgetTo(Second);
			UCataclysmMinionBodyComponent::IsPulledHere(*Machine, Is);
			Run(Scene, 0.05f);
			const double Jumped = FVector::Dist2D(Shown->GetStand()->GetComponentLocation(), OnItsWay);
			TestTrue(*FString::Printf(TEXT("**PRESSED AGAIN, IT IS DRAGGED ON FROM WHERE IT IS SEEN** (%.0f cm from there)"), Jumped), Jumped < 5.0);
			TestEqual(TEXT("**BY ONE ROPE**"), Pieces(Scene.World, EPiece::Rope).Num(), 1);
		}
		else
		{
			TestTrue(TEXT("CONTROL: any other machine is seen where it is"), Off < 1.0);
		}
		Run(Scene, 1.0f);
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
	// DOWN THE STAIRS, which takes every machine that stands where it was put. A save's restore keeps them, and what is round them with them.
	UCataclysmFloorContents::ClearTheFloor(*Scene.World, /*bCarryFollowers=*/true);
	TestEqual(TEXT("**NO SHIELD IS LEFT**"), Pieces(Scene.World, EPiece::Shields).Num(), 0);
	TestEqual(TEXT("**AND NO TIP**"), Pieces(Scene.World, EPiece::Tips).Num(), 0);
	TestEqual(TEXT("CONTROL: what is on the player goes along"), Pieces(Scene.World, EPiece::Holds).Num(), 1);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearPlateTest, "Cataclysm.WarSpearLooks.TheImpalersPlateLiesWhereThePointWentInAndItsStakesComeUpRoundWhoSteppedOnIt")
{
	using namespace CataclysmWarSpearLooksTest;
	// CONTROL: over nothing, as in every other test's world, it lies at the feet as it always did.
	{
		const FStage Empty(TEXT("Spear"));
		const ACataclysmMinion* const AtTheFeet = PlacesATrap(Empty, FVector(6.0f * M, 0.0f, 0.0f));
		TestTrue(TEXT("CONTROL: with no floor beside its user the plate lies at the feet"),
				 AtTheFeet && FVector::Dist2D(AtTheFeet->GetActorLocation(), Empty.Player->GetActorLocation()) < 1.0);
	}
	FStage Scene(TEXT("Spear"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
	TestNotNull(TEXT("the split stake is there"), LoadObject<UStaticMesh>(nullptr, SplitStake));
	if (!TestTrue(TEXT("set-up: a floor"), StandsOnAFloor(Scene)))
	{
		return false;
	}
	ACataclysmMinion* const Trap = PlacesATrap(Scene, FVector(6.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: a trap"), Trap))
	{
		return false;
	}
	// "THE PLATE LIES HALF UNDER THE PLAYER" (the coordinating session, 2026-12-30): where the point went in, beside the foot and clear of the body.
	const FVector Plate = Trap->GetActorLocation();
	const FVector From = Plate - Scene.Player->GetActorLocation();
	TestEqual(TEXT("**THE PLATE LIES WHERE THE POINT WENT IN, before its user**"), From.X, 62.0, 2.0);
	TestEqual(TEXT("**and to the right of the foot, clear of the body**"), From.Y, 46.0, 2.0);
	Run(Scene, 1.5f);
	TestEqual(TEXT("**THE EARTH ROUND IT STAYS BROKEN WHILE IT WAITS**"), Pieces(Scene.World, EPiece::BrokenFloor).Num(), 1);

	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(Plate + FVector(0.0f, 1.4f * M, 0.0f));
	Scene.Answer.Asked.Reset();
	if (!TestTrue(TEXT("set-up: an enemy steps on it"), Enemy && Trap->TriggerSkillTrap(Enemy)))
	{
		return false;
	}
	const auto Off = Scene.At(Impaler, EMoment::AtTheDevice);
	if (TestEqual(TEXT("**THE EARTH BURSTS ONCE**"), Off.Num(), 1))
	{
		const double FromTheEnemy = FVector::Dist2D(Off[0].At, Enemy->GetActorLocation()), FromThePlate = FVector::Dist2D(Off[0].At, Plate);
		TestTrue(*FString::Printf(TEXT("**ROUND WHOEVER STEPPED ON IT AND NOT ROUND THE PLATE** (%.0f cm from the enemy, %.0f from the plate)"), FromTheEnemy, FromThePlate),
				 FromTheEnemy < 5.0 && FromThePlate > 100.0);
		TestTrue(*FString::Printf(TEXT("**AS WIDE AS THE STAKES STAND, 2 meters round** (%.0f cm)"), Off[0].DrawnCm), Off[0].DrawnCm >= 150.0f);
	}
	// "EVERY STRUCK ENEMY KEEPS A STAKE THROUGH ITS FOOT FOR THE 2 S IT IS PINNED."
	const TArray<ACataclysmSpearPiece*> Nails = Pieces(Scene.World, EPiece::ThroughTheFoot);
	if (TestEqual(TEXT("**A STAKE THROUGH ITS FOOT**"), Nails.Num(), 1))
	{
		TestTrue(TEXT("that enemy's"), Nails[0]->WhatItIsOn() == Enemy);
		TestTrue(TEXT("within a step of it"),
				 !Nails[0]->GetModels().IsEmpty() && FVector::Dist2D(Nails[0]->GetModels()[0]->GetComponentLocation(), Enemy->GetActorLocation()) < 40.0);
	}
	Run(Scene, 2.6f);
	TestEqual(TEXT("**AND NONE ONCE IT IS FREE AGAIN**"), Pieces(Scene.World, EPiece::ThroughTheFoot).Num(), 0);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearAheadTest, "Cataclysm.WarSpearLooks.ASingleMachineStandsBeforeItsUserAndNotOnIt")
{
	using namespace CataclysmWarSpearLooksTest;
	enum class EThere : uint8 { NoFloor, Floor, SomebodyStandsThere };
	for (const EThere There : {EThere::NoFloor, EThere::Floor, EThere::SomebodyStandsThere})
	{
		const FStage Scene(TEXT("Spear"));
		if (There != EThere::NoFloor && !TestTrue(TEXT("set-up: a floor"), StandsOnAFloor(Scene)))
		{
			return false;
		}
		const FVector Feet = Scene.Player->GetActorLocation();
		if (There == EThere::SomebodyStandsThere)
		{
			TestNotNull(TEXT("set-up: an enemy where it would stand"), Scene.EnemyAt(Feet + FVector(0.0f, UCataclysmDeployableSkill::OneMachineStandsAheadCm, 0.0f)));
		}
		auto* const Skill = Scene.Learn<UCataclysmDeployableSkill>(Ballista);
		// AIMED TO THE RIGHT, so that "before" is not the way its user happens to look.
		if (!TestTrue(TEXT("set-up: a ballista is placed"), Scene.Uses(Skill, Feet + FVector(0.0f, 6.0f * M, 0.0f)) && Skill->Deployed.Num() == 1))
		{
			return false;
		}
		const FVector From = Skill->Deployed[0]->GetActorLocation() - Feet;
		if (There == EThere::Floor)
		{
			// "THE PLAYER STANDS INSIDE THE MACHINE" (the coordinating session, 2026-12-30).
			TestEqual(TEXT("**1.3 METERS BEFORE ITS USER, THE WAY IT IS AIMED**"), From.Y, static_cast<double>(UCataclysmDeployableSkill::OneMachineStandsAheadCm), 2.0);
			TestEqual(TEXT("and not beside that way"), From.X, 0.0, 2.0);
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("CONTROL: %s it stands at the feet, as before (%.0f cm off)"),
									  There == EThere::NoFloor ? TEXT("over nothing") : TEXT("where somebody stands"), From.Size2D()), From.Size2D() < 1.0);
		}
	}
	// AND THE FIVE OF IRON FORTRESS STAND ON THEIR RING as they did.
	const FStage Scene(TEXT("Spear"));
	auto* const Fortress = Scene.Learn<UCataclysmDeployableSkill>(IronFortress);
	if (TestTrue(TEXT("set-up: Iron Fortress"), StandsOnAFloor(Scene) && Scene.Uses(Fortress, FVector(6.0f * M, 0.0f, 0.0f)) && Fortress->Deployed.Num() == 5))
	{
		for (const ACataclysmMinion* const Machine : Fortress->Deployed)
		{
			TestEqual(TEXT("CONTROL: a set stands on its ring"), FVector::Dist2D(Machine->GetActorLocation(), Scene.Player->GetActorLocation()), 250.0, 2.0);
		}
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearBrokenFloorTest, "Cataclysm.WarSpearLooks.TheFloorAMachineBreaksStaysBrokenUntilThatMachineGoes")
{
	using namespace CataclysmWarSpearLooksTest;
	for (const TCHAR* const Row : {Ballista, IronFortress})
	{
		FStage Scene(TEXT("Spear"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
		auto* const Skill = Scene.Learn<UCataclysmDeployableSkill>(Row);
		if (!TestTrue(*FString::Printf(TEXT("set-up: a floor, and %s is used"), Row), StandsOnAFloor(Scene) && Scene.Uses(Skill, FVector(6.0f * M, 0.0f, 0.0f)))
			|| !TestFalse(TEXT("set-up: it places machines"), Skill->Deployed.IsEmpty()))
		{
			return false;
		}
		const int32 Machines = Skill->Deployed.Num();
		TestEqual(*FString::Printf(TEXT("%s: nothing breaks before the blow that brings them"), Row), Pieces(Scene.World, EPiece::BrokenFloor).Num(),
				  Scene.Player->SecondsUntilTheSwingConnects() > 0.0f ? 0 : Machines);
		Run(Scene, 2.0f);
		const TArray<ACataclysmSpearPiece*> Broke = Pieces(Scene.World, EPiece::BrokenFloor);
		if (!TestEqual(*FString::Printf(TEXT("%s: **THE FLOOR BREAKS UNDER EACH MACHINE**"), Row), Broke.Num(), Machines))
		{
			return false;
		}
		for (const ACataclysmSpearPiece* const One : Broke)
		{
			TestEqual(*FString::Printf(TEXT("%s: and each holds its own broken floor"), Row), One->BrokenFloors(), 1);
		}
		// TWO THINGS ARE ASKED OF THE FLOOR, AND THROWN STONES ARE NEITHER. The floor a machine broke is round and has its picture (`Broken`); a crack, and
		// the way that feet tear, is a line and has none. UNTIL 2026-12-30 ONE COUNT OF EVERY LOOK THAT WAS NOT CLOSING stood for both. Where a dragged
		// machine arrived it also counted the stones that every machine breaks loose as it comes up, which are a look of their own while they fly, lie
		// and sink, and so it said 7 for 6 where no crack had run.
		const auto Floors = [&Scene]()
		{
			return Every<ACataclysmGroundLook>(Scene.World).FilterByPredicate([](const ACataclysmGroundLook* One) { return !One->IsClosing() && One->Broken(); }).Num();
		};
		const auto Lines = [&Scene]()
		{
			return Every<ACataclysmGroundLook>(Scene.World)
				.FilterByPredicate([](const ACataclysmGroundLook* One) { return !One->IsClosing() && !One->Broken() && One->DustPlaces() > 0; })
				.Num();
		};
		// CONTROL: a crack is such a line, one from the butt of the spear to each machine of Iron Fortress. A Ballista comes up alone and gets none.
		TestEqual(*FString::Printf(TEXT("%s: control: the cracks that run to its machines, while they are open"), Row), Lines(), Row == IronFortress ? Machines : 0);
		// LONG AFTER A CRACK WOULD HAVE CLOSED BY ITSELF: "stay slanted until the machine goes" (the coordinating session, 2026-12-30).
		Run(Scene, FCataclysmWarSpearLooks::CrackStaysSeconds + 3.0f);
		TestEqual(*FString::Printf(TEXT("%s: **IT STAYS BROKEN FOR AS LONG AS THEY STAND**"), Row), Floors(), Machines);
		TestEqual(*FString::Printf(TEXT("%s: and the cracks to them have closed"), Row), Lines(), 0);
		if (Row == IronFortress)
		{
			const auto Dust = Scene.At(Row, EMoment::Ground);
			TestEqual(TEXT("**DUST AT EACH OF THE FIVE**"), Dust.Num(), Machines);
			TSet<int32> Turned;
			for (const auto& One : Dust)
			{
				Turned.Add(FMath::RoundToInt32((One.Toward - One.At).Rotation().Yaw));
			}
			TestTrue(*FString::Printf(TEXT("**NO TWO LIE THE SAME WAY ROUND** (%d ways for %d)"), Turned.Num(), Dust.Num()), Turned.Num() == Dust.Num());
			// ONE THAT A ROPE DRAGS breaks the floor anew where it arrives and leaves the floor it stood in, AND NO CRACK RUNS TO IT FROM ITS USER: no
			// spear came down for it. The one line there is the way its feet tear, which is open before it arrives and after.
			ACataclysmMinion* Hauled = nullptr;
			for (ACataclysmMinion* const One : Skill->Deployed)
			{
				const UCataclysmMinionBodyComponent* const Its = UCataclysmMinionBodyComponent::Of(One);
				Hauled = !Hauled && Its && Its->GetBody() && Its->GetBody()->bIsDraggedWhenMoved ? One : Hauled;
			}
			if (TestNotNull(TEXT("set-up: one of the five is dragged when it is moved"), Hauled))
			{
				const FVector StoodAt = Hauled->GetActorLocation();
				Hauled->MoveGadgetTo(StoodAt + FVector(0.0f, 3.0f * M, 0.0f));
				UCataclysmMinionBodyComponent::IsPulledHere(*Hauled, StoodAt);
				Run(Scene, 0.05f);
				const int32 TornOnItsWay = Lines();
				TestEqual(TEXT("control: its feet tear one way into the floor, and that is a line"), TornOnItsWay, 1);
				Run(Scene, 1.0f);
				TestEqual(TEXT("**WHERE A DRAGGED MACHINE ARRIVES NO CRACK RUNS TO IT**"), Lines(), TornOnItsWay);
				TestEqual(TEXT("**AND THE FLOOR BREAKS UNDER IT**, while the floor it left has closed"), Floors(), Machines);
				TestEqual(TEXT("and each machine holds its own broken floor again"), Pieces(Scene.World, EPiece::BrokenFloor).Num(), Machines);
			}
		}
		Skill->Deployed[0]->Destroy();
		Run(Scene, 0.1f);
		TestEqual(*FString::Printf(TEXT("%s: **AND CLOSES WHEN ITS MACHINE GOES**"), Row), Floors(), Machines - 1);
		TestEqual(*FString::Printf(TEXT("%s: with what held it"), Row), Pieces(Scene.World, EPiece::BrokenFloor).Num(), Machines - 1);
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearFurrowsTest, "Cataclysm.WarSpearLooks.FeetThatAreDraggedTearTheirFurrowsIntoTheFloorAsOneWay")
{
	using namespace CataclysmWarSpearLooksTest;
	const FStage Scene(TEXT("Spear"));
	if (!TestTrue(TEXT("set-up: a floor"), StandsOnAFloor(Scene)))
	{
		return false;
	}
	const FVector From(1.0f * M, 0.0f, 0.0f), To(7.0f * M, 0.0f, 0.0f);
	// CONTROL: a skill without such ground, and a way shorter than a furrow is wide, tear none.
	FCataclysmWarSpearLooks::IsDragged(*Scene.Player, FName(Basic), From, To, 0.1f, 0.5f);
	FCataclysmWarSpearLooks::IsDragged(*Scene.Player, FName(CavalryCharge), From, From + FVector(30.0f, 0.0f, 0.0f), 0.1f, 0.5f);
	TestEqual(TEXT("CONTROL: none for the basic attack, and none for a step"), Every<ACataclysmGroundLook>(Scene.World).Num(), 0);
	FCataclysmWarSpearLooks::IsDragged(*Scene.Player, FName(CavalryCharge), From, To, 0.1f, 0.5f);
	// "TWO ROWS OF SMALL DASHES LIKE A LINE OF WRITING" (the coordinating session, 2026-12-30) were effects; this is the floor itself, torn. ONE PICTURE HOLDS BOTH
	// HEELS' FURROWS: two lines of the trench, shrunk to a hand's width, were "black barbed wire" in the second films.
	const TArray<ACataclysmGroundLook*> Torn = Every<ACataclysmGroundLook>(Scene.World);
	if (!TestEqual(TEXT("**ONE TORN WAY FOR BOTH FEET**"), Torn.Num(), 1))
	{
		return false;
	}
	TArray<UDecalComponent*> Laid;
	Torn[0]->GetComponents(Laid);
	// SIX METERS OF A PICTURE DRAWN FOUR METERS LONG: two pieces, each one band of its three and so far narrower across the way than along it.
	TestEqual(TEXT("**IN PIECES ABOUT AS LONG AS THE PICTURE WAS DRAWN**"), Laid.Num(), 2);
	for (const UDecalComponent* const One : Laid)
	{
		TestTrue(*FString::Printf(TEXT("**ONE BAND OF THE PICTURE, AND AS WIDE AS IT WAS DRAWN** (%.0f cm across, %.0f along)"), 2.0 * One->DecalSize.Y, 2.0 * One->DecalSize.Z),
				 One->DecalSize.Y < 0.5 * One->DecalSize.Z && FMath::IsNearlyEqual(One->DecalSize.Y, 206.0 * ACataclysmGroundLook::PictureReach * ACataclysmGroundLook::BandShare, 2.0));
		TestEqual(TEXT("along the way"), FMath::Abs(static_cast<float>(One->GetComponentTransform().GetUnitAxis(EAxis::Z) | FVector::ForwardVector)), 1.0f, 0.01f);
	}
	TestEqual(TEXT("and no slab stands beside them"), Torn[0]->StonesShown(), 0);
	// ALL OF IT BEGINS WITHIN ONE FRAME: one for each width of the line was eight effects here.
	TestEqual(TEXT("**AS IT CLOSES DUST RISES ONCE FOR EACH TWO METRES OF IT**"), Torn[0]->DustPlaces(), 3);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearThrustEndsTest, "Cataclysm.WarSpearLooks.TheThrustEndsOnTheBodyItStruckAndThrowsItsDustOnlyWhenItStruckNobody")
{
	using namespace CataclysmWarSpearLooksTest;
	// "THE BASIC ATTACK STRIKES BEHIND THE ENEMY" (the coordinating session, 2026-12-30): its streak and its jet of dust began at the spear's full length.
	for (const bool bSomebody : {false, true})
	{
		FStage Scene(TEXT("Spear"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
		const ACataclysmEnemyCharacter* const Enemy = bSomebody ? Scene.EnemyAt(FVector(1.5f * M, 0.0f, 0.0f)) : nullptr;
		if (!TestTrue(TEXT("set-up: a thrust"), Scene.Uses(Scene.LearnTheBasicAttack(), FVector(3.0f * M, 0.0f, 0.0f)) && (Enemy != nullptr) == bSomebody))
		{
			return false;
		}
		Run(Scene, 1.0f);
		const auto Into = Scene.At(Basic, EMoment::IntoFlesh);
		const auto Jet = Scene.At(Basic, EMoment::StruckNobody);
		if (!bSomebody)
		{
			TestEqual(TEXT("**NOBODY IN ITS WAY: THE JET OF DUST FROM THE POINT**"), Jet.Num(), 1);
			TestEqual(TEXT("and nothing on a body"), Into.Num(), 0);
			continue;
		}
		if (TestEqual(TEXT("**ON THE BODY IT STRUCK**"), Into.Num(), 1))
		{
			TestTrue(TEXT("at that body"), FVector::Dist2D(Into[0].At, Enemy->GetActorLocation()) < 0.5f * M);
			TestTrue(TEXT("**AND OUT OF ITS FAR SIDE**, away from whoever thrust"),
					 ((Into[0].Toward - Into[0].At).GetSafeNormal2D() | (Enemy->GetActorLocation() - Scene.Player->GetActorLocation()).GetSafeNormal2D()) > 0.9);
		}
		TestEqual(TEXT("**NO DUST BEHIND ITS BACK**"), Jet.Num(), 0);
	}
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearStonesTest, "Cataclysm.WarSpearLooks.WhatBreaksThroughTheFloorThrowsAFewStonesToOneSideAndTheyAreGoneAgain")
{
	using namespace CataclysmWarSpearLooksTest;
	const FStage Scene(TEXT("Spear"));
	if (!TestTrue(TEXT("set-up: a floor"), StandsOnAFloor(Scene)))
	{
		return false;
	}
	// "THE CHIPS ARE PAPER CUT-OUTS" (the coordinating session, 2026-12-30): they were pictures in an effect. These are the floor's own stones, as models.
	const FCataclysmThrownFrom Places[] = {{FVector(2.0f * M, 0.0f, 0.0f), FVector::ForwardVector, 5, 0.0f}, {FVector(2.0f * M, 3.0f * M, 0.0f), FVector::RightVector, 4, 0.0f}};
	TestNull(TEXT("CONTROL: a skill that breaks no ground throws none"),
			 ACataclysmGroundLook::ThrowAFew(*Scene.Player, FName(Basic), Places, 8.0f, 20.0f, 1.0f, FName(TEXT("War"))));
	const ACataclysmGroundLook* const Thrown = ACataclysmGroundLook::ThrowAFew(*Scene.Player, FName(Ballista), Places, 8.0f, 20.0f, 1.0f, FName(TEXT("War")));
	if (!TestNotNull(TEXT("set-up: stones are thrown"), Thrown))
	{
		return false;
	}
	TestEqual(TEXT("**AS MANY AS EACH PLACE ASKS FOR, IN ONE LOOK**"), Thrown->StonesShown(), 9);
	TArray<UInstancedStaticMeshComponent*> Kinds;
	Thrown->GetComponents(Kinds);
	for (const UInstancedStaticMeshComponent* const Kind : Kinds)
	{
		for (int32 Index = 0; Index < Kind->GetInstanceCount(); ++Index)
		{
			FTransform Lies;
			Kind->GetInstanceTransform(Index, Lies, /*bWorldSpace=*/true);
			const FCataclysmThrownFrom& From = Lies.GetLocation().Y < 1.5f * M ? Places[0] : Places[1];
			const FVector Flew = (Lies.GetLocation() - From.At) * FVector(1.0, 1.0, 0.0);
			TestTrue(*FString::Printf(TEXT("**TO THE ONE SIDE IT WAS THROWN TO** (%.0f cm off, %.0f of them that way)"), Flew.Size(), Flew | From.Toward),
					 (Flew.GetSafeNormal() | From.Toward) > 0.8 && Flew.Size() > 20.0 && Flew.Size() < 1.3 * M);
			const double Long = Kind->GetStaticMesh()->GetBounds().BoxExtent.GetMax() * 2.0 * Lies.GetScale3D().X;
			TestTrue(*FString::Printf(TEXT("**SMALL**: 8 to 20 cm (%.0f)"), Long), Long > 7.5 && Long < 20.5);
		}
	}
	Run(Scene, 4.0f);
	TestEqual(TEXT("**AND THEY ARE GONE AGAIN**"), Every<ACataclysmGroundLook>(Scene.World).Num(), 0);
	return true;
}

CATACLYSM_WAR_SPEAR_TEST(FCataclysmWarSpearBoltIsSeenTest, "Cataclysm.WarSpearLooks.TheBallistasBoltFliesPaleAndThickAndTearsUpDustUnderItsWay")
{
	using namespace CataclysmWarSpearLooksTest;
	FStage Scene(TEXT("Spear"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&FCataclysmWarSpearLooks::Look());
	UStaticMesh* const Pale = LoadObject<UStaticMesh>(nullptr, PaleBolt);
	auto* const Skill = Scene.Learn<UCataclysmDeployableSkill>(Ballista);
	if (!TestNotNull(TEXT("the pale bolt is there"), Pale)
		|| !TestTrue(TEXT("set-up: a ballista is placed"), Scene.Uses(Skill, FVector(3.0f * M, 0.0f, 0.0f)) && Skill->Deployed.Num() == 1))
	{
		return false;
	}
	const FVector Size = Pale->GetBounds().BoxExtent * 2.0;
	TestTrue(*FString::Printf(TEXT("**A MAN LONG AND A HAND THICK** (%.0f by %.0f cm)"), Size.GetMax(), Size.GetMin()), Size.GetMax() >= 160.0 && Size.GetMin() >= 9.0);
	ACataclysmMinion* const Machine = Skill->Deployed[0];
	const FCataclysmMinionBody* const Body = FCataclysmMinionBodies::For(*Machine);
	if (!TestTrue(TEXT("set-up: its body"), Body != nullptr))
	{
		return false;
	}
	for (const FCataclysmBodyPart& Part : Body->Parts)
	{
		LoadObject<UStaticMesh>(nullptr, Part.Mesh);
	}
	ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(12.0f * M, 0.0f, 0.0f));
	Run(Scene, 3.0f);
	Scene.Answer.Asked.Reset();
	Machine->FireShotOfBolts(Enemy, {});
	const ACataclysmProjectile* const Bolt = Machine->BoltsOfTheLastShot.IsEmpty() ? nullptr : Cast<ACataclysmProjectile>(Machine->BoltsOfTheLastShot[0].Get());
	if (!TestTrue(TEXT("set-up: a bolt in the air"), Enemy && Bolt && Bolt->PlaceholderBody))
	{
		return false;
	}
	// "THE BOLT IN FLIGHT IS SEEN: man-long, pale wood, a line of dust under its way" (the coordinating session, 2026-12-30).
	TestTrue(TEXT("**IT FLIES AS THE PALE ONE**, which is thick enough to be seen from above"), Bolt->PlaceholderBody->GetStaticMesh() == Pale);
	const auto Wake = Scene.At(Ballista, EMoment::BoltFlies);
	if (TestEqual(TEXT("**ONE LINE OF DUST UNDER ITS WAY**"), Wake.Num(), 1))
	{
		TestTrue(*FString::Printf(TEXT("as long as its way (%.0f cm drawn)"), Wake[0].DrawnCm), Wake[0].DrawnCm > 8.0f * M && Wake[0].DrawnCm < 13.0f * M);
		TestTrue(TEXT("from the machine and not from its player"), FVector::Dist2D(Wake[0].At, Machine->GetActorLocation()) < 1.5f * M);
		TestTrue(*FString::Printf(TEXT("**NO FASTER THAN THE BOLT** (%.2f s)"), Wake[0].Seconds), Wake[0].Seconds > 0.0f);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
