// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWarGreatswordLooks.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFloorContents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmWarLooksStage.h"

/**
 * WHAT WAR'S GREATSWORD SHOWS, AND WHAT EACH OF ITS SIX SKILL ENCHANTMENTS CHANGES IN IT, 2026-12-26. How it looks is judged in pictures. HERE: that each look
 * is asked for at the right moment, place and size, that one sword is seen and never two, and that what lies on the floor stays as it lies.
 */
namespace CataclysmWarGreatswordLooksTest
{
	using CataclysmWarLooksStage::EMoment;
	using CataclysmWarLooksStage::FStage;
	using CataclysmWarLooksStage::M;
	using EPart = ECataclysmMovementPart;
	using ESword = ACataclysmSwordOnAChain::EDoes;
	using EPiece = ACataclysmGreatswordPiece::EDoes;

	const TCHAR* const Basic = TEXT("War_Greatsword_Basic");
	const TCHAR* const ExecutionersArc = TEXT("War_Greatsword_Heavy");
	const TCHAR* const WarShout = TEXT("War_Greatsword_Support");
	const TCHAR* const WarlordsDecree = TEXT("War_Greatsword_Ultimate");
	const TCHAR* const LeapingCleave = TEXT("War_Greatsword_Movement");
	const TCHAR* const SunderingThrow = TEXT("War_Greatsword_Special");

	/** What was told to a look that is no effect, in order. An ended one has `bEnded`. */
	struct FTold
	{
		EMoment Moment;
		FCataclysmVisualPlace Place;
		TWeakObjectPtr<AActor> Shown;
		bool bEnded = false;
	};
	TArray<FTold> Told;

	/** Hears what is asked of this weapon's models and stands an empty actor for each that lasts. */
	const FCataclysmOtherLook Hears = {
		[](FName Row, TOptional<EMoment> Moment) { return FCataclysmWarGreatswordLooks::Look().Has(Row, Moment); },
		[](FName) { return TArray<FString>{TEXT("/Game/None.Heard")}; },
		[](const AActor&, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place) { Told.Add({Moment, Place, nullptr}); },
		[](const AActor& User, FName, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent*) -> AActor*
		{
			AActor* const Made = User.GetWorld()->SpawnActor<AActor>();
			Told.Add({Moment, Place, Made});
			return Made;
		},
		[](AActor& Shown)
		{
			for (FTold& One : Told)
			{
				if (One.Shown == &Shown)
				{
					One.bEnded = true;
					return true;
				}
			}
			return false;
		}};

	TArray<FTold> ToldAt(EMoment Moment)
	{
		return Told.FilterByPredicate([Moment](const FTold& One) { return One.Moment == Moment; });
	}

	int32 LastingAt(EMoment Moment)
	{
		return ToldAt(Moment).FilterByPredicate([](const FTold& One) { return !One.bEnded; }).Num();
	}

	/** Something in the hand: the greatsword's own model is a bought pack's. A block that is longer on one side of the hand, so that it has a point. */
	UStaticMeshComponent* PutsSomethingInTheHand(const FStage& Scene)
	{
		TInlineComponentArray<UStaticMeshComponent*> Held(Scene.Player);
		for (UStaticMeshComponent* const One : Held)
		{
			if (One->GetFName() == TEXT("RightHandWeapon"))
			{
				One->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
				One->SetRelativeLocation(FVector(0.0, 0.0, 30.0));
				One->SetVisibility(true, true);
				return One;
			}
		}
		return nullptr;
	}

	template <typename T>
	T* OnlyOne(UWorld* World)
	{
		T* Found = nullptr;
		for (TActorIterator<T> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				if (Found)
				{
					return nullptr;
				}
				Found = *It;
			}
		}
		return Found;
	}

	FCataclysmVisualPlace AtTheUser(const FStage& Scene, float RadiusCm)
	{
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Scene.Player->GetActorLocation();
		Place.RadiusCm = RadiusCm;
		return Place;
	}

	const TCHAR* const War = TEXT("War");
}

#define CATACLYSM_WAR_GREATSWORD_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordFilesTest, "Cataclysm.WarGreatswordLooks.EverythingTheSixSkillsShowIsThereAndReadInAheadOfThem")
{
	using namespace CataclysmWarGreatswordLooksTest;
	TestTrue(TEXT("this weapon's models are one of the kinds the game asks"), FCataclysmOtherLook::All().Contains(&FCataclysmWarGreatswordLooks::Look()));
	int32 Files = 0;
	for (const TCHAR* const Row : {Basic, ExecutionersArc, WarShout, WarlordsDecree, LeapingCleave, SunderingThrow})
	{
		TestTrue(*FString::Printf(TEXT("%s has a look of its own"), Row), FCataclysmSkillVisuals::HasOwn(FName(Row)));
		TestTrue(*FString::Printf(TEXT("%s shows its own hit on whom it strikes, War Shout as it echoes too, and not any strike's ball of light"), Row),
				 FCataclysmSkillVisuals::HasFor(FName(Row), EMoment::Hit));
		const TArray<FString> Ahead = FCataclysmSkillVisuals::FilesOf({FName(Row)});
		TArray<FString> Its = FCataclysmWarGreatswordLooks::Look().FilesOf(FName(Row));
		Its.Append(ACataclysmGroundLook::FilesOf(FName(Row)));
		for (const FString& File : Its)
		{
			++Files;
			TestNotNull(*(File + TEXT(" is there")), LoadObject<UObject>(nullptr, *File));
			TestTrue(*(File + TEXT(" is read in ahead")), Ahead.Contains(File));
		}
	}
	TestTrue(*FString::Printf(TEXT("control: files were asked for (%d)"), Files), Files > 20);
	TestTrue(TEXT("the chalk is Warlord's Decree's"), FCataclysmWarGreatswordLooks::Look().FilesOf(FName(WarlordsDecree)).Contains(FCataclysmWarPaint::StripeFile()));
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordMovesTest, "Cataclysm.WarGreatswordLooks.EachSkillHasAMovementForEveryPartOfItsUse")
{
	using namespace CataclysmWarGreatswordLooksTest;
	const struct
	{
		const TCHAR* Row;
		EPart Part;
		const TCHAR* What;
	} Needs[] = {
		{Basic, EPart::Start, TEXT("the basic attack's cut")},
		{WarShout, EPart::Start, TEXT("War Shout's thrust")},
		{ExecutionersArc, EPart::Start, TEXT("Executioner's Arc")},
		{WarlordsDecree, EPart::Start, TEXT("Warlord's Decree's crouch")},
		{WarlordsDecree, EPart::Held, TEXT("and how it is held")},
		{WarlordsDecree, EPart::End, TEXT("and its whip round")},
		{WarlordsDecree, EPart::Otherwise, TEXT("and the yank of its enchantment")},
		{LeapingCleave, EPart::Air, TEXT("Leaping Cleave's flight")},
		{LeapingCleave, EPart::End, TEXT("and its landing")},
		{SunderingThrow, EPart::Start, TEXT("Sundering Throw's hurl")},
		{SunderingThrow, EPart::End, TEXT("and the yank at its chain")},
	};
	for (const auto& Need : Needs)
	{
		TestNotNull(Need.What, FCataclysmSkillMovements::Find(FName(Need.Row), Need.Part, 0));
	}
	// IN TURN, a cut down and one up from the other side.
	const FCataclysmSkillMovement* const First = FCataclysmSkillMovements::Find(FName(Basic), EPart::Start, 0);
	const FCataclysmSkillMovement* const Second = FCataclysmSkillMovements::Find(FName(Basic), EPart::Start, 1);
	TestTrue(TEXT("**TWO CUTS IN TURN**"), First && Second && FCString::Strcmp(First->Path, Second->Path) != 0);

	// THE DECREE THAT IS DRIVEN INTO THE GROUND FAR OFF ends with a yank and not with a whip round.
	for (const bool bFarOff : {false, true})
	{
		const FStage Scene(TEXT("Greatsword"));
		UCataclysmStrikeSkill* const Decree = Scene.Learn<UCataclysmStrikeSkill>(WarlordsDecree);
		if (bFarOff && Scene.System)
		{
			Scene.Wears({{UCataclysmStrikeSkill::StrikeCastAtAimMetresStat, 10.0f}});
		}
		if (!TestTrue(TEXT("set-up: Warlord's Decree is used"), Scene.Uses(Decree, FVector(7.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		TestEqual(bFarOff ? TEXT("**A YANK AT THE CHAIN**") : TEXT("CONTROL: else it whips round"), static_cast<int32>(Decree->EndsWithMovement()),
				  static_cast<int32>(bFarOff ? EPart::Otherwise : EPart::End));
	}
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordArcTest, "Cataclysm.WarGreatswordLooks.ExecutionersArcIsDrawnAsDeepAsItStrikes")
{
	using namespace CataclysmWarGreatswordLooksTest;
	float Drawn[2] = {};
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FStage Scene(TEXT("Greatsword"));
		UCataclysmStrikeSkill* const Sweep = Scene.Learn<UCataclysmStrikeSkill>(ExecutionersArc);
		if (Index == 1 && Scene.System)
		{
			Scene.Wears({{UCataclysmItemModifiers::AreaOfEffectStat, 60.0f}});
		}
		if (!TestTrue(TEXT("set-up: Executioner's Arc is used"), Scene.Uses(Sweep, FVector(2.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		Scene.Wait(2.5f);
		const auto Ways = Scene.At(ExecutionersArc, EMoment::Way);
		if (!TestEqual(TEXT("one sweep"), Ways.Num(), 1))
		{
			return false;
		}
		Drawn[Index] = Ways[0].DrawnCm;
		TestEqual(TEXT("**AS DEEP AS IT STRIKES**"), Ways[0].DrawnCm, Sweep->SwingReachCm(), 1.0f);
	}
	TestTrue(*FString::Printf(TEXT("set-up: two different depths (%.0f and %.0f cm)"), Drawn[0], Drawn[1]), Drawn[1] > Drawn[0] + 20.0f);
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordStripeTest, "Cataclysm.WarGreatswordLooks.TheChalkStripeStaysAsLongAsTheMark")
{
	using namespace CataclysmWarGreatswordLooksTest;
	Told.Reset();
	ON_SCOPE_EXIT { Told.Reset(); };
	FStage Scene(TEXT("Greatsword"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
	UCataclysmStrikeSkill* const Decree = Scene.Learn<UCataclysmStrikeSkill>(WarlordsDecree);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	ACataclysmEnemyCharacter* const Struck = Scene.EnemyAt(FVector(4.0f * M, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: Warlord's Decree is used on an enemy"), Struck && Scene.Uses(Decree, FVector(4.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	TestEqual(TEXT("**THE MARK'S OWN SECONDS**"), FCataclysmWarGreatswordLooks::StripeSeconds, Decree->Params.DamageTakenIncreasedSeconds, 0.001f);
	Scene.Wait(1.8f);
	const TArray<FTold> Marks = ToldAt(EMoment::Wound);
	if (!TestEqual(TEXT("**ONE STRIPE ON WHOM IT STRUCK**"), Marks.Num(), 1))
	{
		return false;
	}
	TestTrue(TEXT("and told no other time"), Marks[0].Place.LaidSeconds <= 0.0f
			 || FMath::IsNearlyEqual(Marks[0].Place.LaidSeconds, Decree->Params.DamageTakenIncreasedSeconds, 0.01f));
	const TArray<FTold> Rings = ToldAt(EMoment::Way);
	TestTrue(TEXT("and one ring, as wide as it strikes"), Rings.Num() == 1 && FMath::IsNearlyEqual(Rings[0].Place.RadiusCm, Decree->SwingReachCm(), 1.0f));
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordRingTest, "Cataclysm.WarGreatswordLooks.NoRingIsClosedAndNoTwoPiecesOfOneAreAlike")
{
	using namespace CataclysmWarGreatswordLooksTest;
	for (const TConstArrayView<FCataclysmRingPiece> Ring : {FCataclysmWarGreatswordLooks::TornPieces(), FCataclysmWarGreatswordLooks::TroddenPieces()})
	{
		float Torn = 0.0f;
		TestTrue(TEXT("it is in pieces"), Ring.Num() >= 5);
		for (int32 Index = 0; Index < Ring.Num(); ++Index)
		{
			Torn += Ring[Index].LongDegrees;
			const float Next = Index + 1 < Ring.Num() ? Ring[Index + 1].FromDegrees : Ring[0].FromDegrees + 360.0f;
			TestTrue(TEXT("**WHOLE FLOOR AFTER EACH PIECE**"), Next - Ring[Index].FromDegrees - Ring[Index].LongDegrees >= 5.0f);
			for (int32 Other = Index + 1; Other < Ring.Num(); ++Other)
			{
				TestTrue(TEXT("**NO TWO AS LONG**"), FMath::Abs(Ring[Index].LongDegrees - Ring[Other].LongDegrees) >= 2.0f);
			}
		}
		TestTrue(*FString::Printf(TEXT("and still a ring (%.0f degrees of it)"), Torn), Torn > 180.0f && Torn < 300.0f);
	}
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordFloorTest, "Cataclysm.WarGreatswordLooks.WhatLiesOnTheFloorStaysAsItLiesWhenTheUserTurns")
{
	using namespace CataclysmWarGreatswordLooksTest;
	const struct
	{
		const TCHAR* Row;
		EMoment Moment;
		float RadiusCm;
	} Lies[] = {{WarlordsDecree, EMoment::Way, 800.0f}, {LeapingCleave, EMoment::Arrive, 400.0f}, {WarShout, EMoment::AllRound, 500.0f}};
	for (const auto& One : Lies)
	{
		const FStage Scene(TEXT("Greatsword"));
		if (!TestTrue(TEXT("set-up: a floor"), Scene.LaysAFloor()))
		{
			return false;
		}
		Scene.Player->SetActorRotation(FRotator(0.0, 30.0, 0.0));
		FCataclysmWarGreatswordLooks::Look().Play(*Scene.Player, FName(One.Row), One.Moment, War, AtTheUser(Scene, One.RadiusCm));

		TArray<TPair<const USceneComponent*, FTransform>> Lay;
		for (TActorIterator<ACataclysmGroundLook> It(Scene.World); It; ++It)
		{
			TInlineComponentArray<USceneComponent*> Parts(*It);
			for (const USceneComponent* const Part : Parts)
			{
				Lay.Add({Part, Part->GetComponentTransform()});
			}
		}
		ACataclysmGreatswordPiece* const Piece = OnlyOne<ACataclysmGreatswordPiece>(Scene.World);
		if (One.Moment != EMoment::Way && TestNotNull(TEXT("set-up: its cloth or its slabs"), Piece))
		{
			// UNTIL IT LIES: what moves by itself is compared from then on.
			for (int32 Step = 0; Step < 10; ++Step)
			{
				Piece->Tick(0.04f);
			}
			TestEqual(TEXT("**THE WAY THE USER LOOKED**"), static_cast<float>(Piece->GetActorRotation().Yaw), 30.0f, 0.1f);
		}
		TestTrue(TEXT("set-up: something lies there"), Piece || Lay.Num() > 1);
		TArray<FVector> Before;
		if (Piece)
		{
			for (const UStaticMeshComponent* const Model : Piece->GetModels())
			{
				Before.Add(Model->GetForwardVector());
			}
		}
		Scene.Player->SetActorRotation(FRotator(0.0, 200.0, 0.0));
		if (Piece)
		{
			Piece->Tick(0.001f);
			for (int32 Index = 0; Index < Before.Num(); ++Index)
			{
				TestTrue(TEXT("**ITS MODELS DO NOT TURN WITH THE USER**"), (Before[Index] | Piece->GetModels()[Index]->GetForwardVector()) > 0.99);
			}
		}
		for (const TPair<const USceneComponent*, FTransform>& Each : Lay)
		{
			TestTrue(TEXT("**NOR DOES THE TORN FLOOR**"), Each.Key->GetComponentTransform().Equals(Each.Value, 0.01));
		}
	}
	return true;
}

/** FLAT, PALE AND SHINING IT WAS TAKEN FOR GLASS in the films of 2026-12-30. Whether it looks like cloth is judged in pictures. */
CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordSolidClothTest, "Cataclysm.WarGreatswordLooks.TheClothOnTheFloorIsSolidThrowsAShadowAndSinksRatherThanFades")
{
	using namespace CataclysmWarGreatswordLooksTest;
	const FStage Scene(TEXT("Greatsword"));
	if (!TestTrue(TEXT("set-up: a floor"), Scene.LaysAFloor()))
	{
		return false;
	}
	FCataclysmWarGreatswordLooks::Look().Play(*Scene.Player, FName(WarShout), EMoment::AllRound, War, AtTheUser(Scene, 500.0f));
	const TWeakObjectPtr<ACataclysmGreatswordPiece> Piece = OnlyOne<ACataclysmGreatswordPiece>(Scene.World);
	if (!TestTrue(TEXT("set-up: one cloth"), Piece.IsValid() && Piece->GetModels().Num() == 1))
	{
		return false;
	}
	const UStaticMeshComponent* const Cloth = Piece->GetModels()[0];
	const UMaterialInstanceDynamic* const Its = Cast<UMaterialInstanceDynamic>(Cloth->GetMaterial(0));
	if (!TestNotNull(TEXT("it wears a material that can be told when to sink"), Its))
	{
		return false;
	}
	TestEqual(TEXT("**NOTHING IS SEEN THROUGH IT**"), static_cast<int32>(Its->GetBlendMode()), static_cast<int32>(BLEND_Opaque));
	TestTrue(TEXT("**IT THROWS A SHADOW**"), Cloth->CastShadow);
	TestTrue(TEXT("its folds are its material's"), Cloth->bEvaluateWorldPositionOffset);
	const auto Gone = [Its]
	{
		float Now = -1.0f;
		Its->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Gone")), Now);
		return Now;
	};
	const auto Wait = [&Piece](float Seconds)
	{
		for (float Left = Seconds; Left > 0.0f && Piece.IsValid(); Left -= 0.05f)
		{
			Piece->Tick(0.05f);
		}
	};
	Wait(1.0f);
	TestEqual(TEXT("while it lies nothing of it is gone"), Gone(), 0.0f, 0.001f);
	const FVector Lay = Cloth->GetComponentLocation();
	Wait(ACataclysmGreatswordPiece::ClothLiesSeconds - 1.0f + 0.5f * ACataclysmGreatswordPiece::ClothSinksSeconds);
	TestTrue(*FString::Printf(TEXT("**THEN IT SINKS, half of it in half the time** (%.2f)"), Gone()), Gone() > 0.3f && Gone() < 0.7f);
	TestTrue(TEXT("and stays where it lay"), Cloth->GetComponentLocation().Equals(Lay, 0.1));
	Wait(ACataclysmGreatswordPiece::ClothSinksSeconds);
	TestFalse(TEXT("and it is away when it has sunk"), IsValid(Piece.Get()));
	return true;
}

/** ANOTHER WEAPON OF OURS SHOWED NO SWORD WHILE IT FLEW AND TWO WHILE IT STOOD. The hand, the copy on its chain, and whatever the rules' own actors draw. */
CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordOneSwordTest, "Cataclysm.WarGreatswordLooks.OneSwordIsSeenAndNeverNoneOrTwo")
{
	using namespace CataclysmWarGreatswordLooksTest;
	const FStage Scene(TEXT("Greatsword"));
	const UStaticMeshComponent* const Hand = PutsSomethingInTheHand(Scene);
	if (!TestNotNull(TEXT("set-up: something in the hand"), Hand))
	{
		return false;
	}
	const auto Seen = [Hand, &Scene]()
	{
		const ACataclysmSwordOnAChain* const Its = ACataclysmSwordOnAChain::Of(*Scene.Player);
		return (Hand->GetVisibleFlag() ? 1 : 0) + (Its && Its->ShowsASword() ? 1 : 0);
	};
	const auto Steps = [&](ACataclysmSwordOnAChain* Sword, float Seconds, const TCHAR* What)
	{
		for (float Gone = 0.0f; Gone < Seconds && IsValid(Sword); Gone += 0.02f)
		{
			Sword->Tick(0.02f);
			if (Seen() != 1)
			{
				AddError(FString::Printf(TEXT("%s: %d swords are seen after %.2f s"), What, Seen(), Gone));
				return;
			}
		}
	};
	TestEqual(TEXT("CONTROL: the one in the hand"), Seen(), 1);

	// FAR OFF ON ITS CHAIN, with Warlord's Decree's enchantment.
	ACataclysmSwordOnAChain* const Sent = ACataclysmSwordOnAChain::SendTo(*Scene.Player, FName(WarlordsDecree), War, FVector(8.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: it is sent"), Sent))
	{
		return false;
	}
	TestFalse(TEXT("**THE HAND IS EMPTY**"), Hand->GetVisibleFlag());
	TestEqual(TEXT("**AND ONE IS SEEN FROM THE FIRST MOMENT**"), Seen(), 1);
	Steps(Sent, 1.0f, TEXT("sent"));
	TestTrue(TEXT("it stands"), Sent->Does() == ESword::Stands);
	const auto Chains = Scene.At(WarlordsDecree, EMoment::Between);
	TestTrue(TEXT("**ON ITS CHAIN**"), Chains.Num() > 0);
	TestTrue(TEXT("and it is ended by whoever began it"), FCataclysmWarGreatswordLooks::Look().End(*Sent));
	Steps(Sent, 1.0f, TEXT("coming back"));
	TestFalse(TEXT("then it is gone"), IsValid(Sent));
	TestTrue(TEXT("**AND THE HAND IS FULL**"), Hand->GetVisibleFlag());

	// OUT OF THE FLOOR AFTER A THROW. What stood there is drawn for the rest of the frame it goes in, so the copy waits for its first.
	ACataclysmSwordOnAChain* const Called = ACataclysmSwordOnAChain::CallBackFrom(*Scene.Player, FName(SunderingThrow), War, FVector(9.0f * M, 0.0f, 0.0f));
	if (!TestNotNull(TEXT("set-up: it is called back"), Called))
	{
		return false;
	}
	TestEqual(TEXT("neither the hand nor the copy yet"), Seen(), 0);
	Steps(Called, 1.0f, TEXT("called back"));
	TestTrue(TEXT("**THE HAND IS FULL AGAIN**"), !IsValid(Called) && Hand->GetVisibleFlag());
	TestTrue(TEXT("on the throw's own chain"), Scene.At(SunderingThrow, EMoment::Between).Num() > 0);

	// WITH A SHOT THAT DRAWS IT: only the hand is emptied.
	AActor* const Shot = Scene.World->SpawnActor<AActor>();
	USceneComponent* const Root = NewObject<USceneComponent>(Shot);
	Shot->SetRootComponent(Root);
	Root->RegisterComponent();
	for (const bool bByADevice : {true, false})
	{
		FCataclysmVisualPlace Place = AtTheUser(Scene, 150.0f);
		Place.bFromADevice = bByADevice;
		AActor* const With = FCataclysmWarGreatswordLooks::Look().Begin(*Scene.Player, FName(SunderingThrow), EMoment::Flight, War, Place, Root);
		ACataclysmSwordOnAChain* const Its = Cast<ACataclysmSwordOnAChain>(With);
		if (!TestNotNull(TEXT("set-up: it goes with the shot"), Its))
		{
			return false;
		}
		TestFalse(TEXT("**THE SHOT SHOWS THE SWORD AND THIS DOES NOT**"), Its->ShowsASword());
		TestEqual(bByADevice ? TEXT("**A TRAP'S THROW LEAVES THE HAND AS IT IS**") : TEXT("**THE HAND IS EMPTY AS LONG AS IT FLIES**"), Hand->GetVisibleFlag(), bByADevice);
		TestTrue(TEXT("it ends with the shot"), FCataclysmWarGreatswordLooks::Look().End(*Its));
		TestTrue(TEXT("and the hand shows what it holds"), Hand->GetVisibleFlag());
	}
	// NOBODY ENDS IT IN THE GAME: it sees that its shot is gone.
	ACataclysmSwordOnAChain* const Left = ACataclysmSwordOnAChain::GoWith(*Scene.Player, FName(SunderingThrow), War, *Root, /*bFromTheHand=*/true);
	Shot->Destroy();
	if (TestNotNull(TEXT("set-up: one more"), Left))
	{
		Left->Tick(0.02f);
		TestTrue(TEXT("**IT GOES WITH ITS SHOT**"), !IsValid(Left) && Hand->GetVisibleFlag());
	}

	// AND THE NEXT ONE TAKES THE SWORD OVER.
	ACataclysmSwordOnAChain* const Older = ACataclysmSwordOnAChain::SendTo(*Scene.Player, FName(WarlordsDecree), War, FVector(8.0f * M, 0.0f, 0.0f));
	ACataclysmSwordOnAChain* const Newer = ACataclysmSwordOnAChain::SendTo(*Scene.Player, FName(WarlordsDecree), War, FVector(0.0f, 8.0f * M, 0.0f));
	TestTrue(TEXT("**ONE FOR ONE USER**"), !IsValid(Older) && IsValid(Newer) && Seen() == 1);
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordThrowTest, "Cataclysm.WarGreatswordLooks.TheThrownSwordIsCalledBackWhenItsTimeIsOverOrAtOnce")
{
	using namespace CataclysmWarGreatswordLooksTest;
	for (const bool bAtOnce : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Greatsword"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmProjectileSkill* const Throw = Scene.Learn<UCataclysmProjectileSkill>(SunderingThrow);
		if (bAtOnce && Scene.System)
		{
			Scene.Wears({{UCataclysmProjectileSkill::ThrowDoesNotDisarmStat, 1.0f}});
		}
		if (!TestTrue(TEXT("set-up: Sundering Throw is used"), Scene.Uses(Throw, FVector(8.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		for (float Waited = 0.0f; Waited < 2.5f; Waited += 0.05f)
		{
			Scene.Wait(0.05f);
			Scene.Fly(0.05f);
		}
		TestEqual(TEXT("**ONE FLIGHT**"), ToldAt(EMoment::Flight).Num(), 1);
		TestEqual(bAtOnce ? TEXT("**CALLED BACK AT ONCE**") : TEXT("CONTROL: it still stands"), ToldAt(EMoment::Recalled).Num(), bAtOnce ? 1 : 0);
		TestEqual(bAtOnce ? TEXT("nobody is disarmed") : TEXT("its user is disarmed"), ACataclysmPlantedWeapon::HeldBy(Scene.Player) != nullptr, !bAtOnce);
		Scene.Wait(5.0f);
		const TArray<FTold> Back = ToldAt(EMoment::Recalled);
		if (!TestEqual(TEXT("**ONCE AND NOT TWICE**"), Back.Num(), 1))
		{
			return false;
		}
		TestTrue(TEXT("from where it stood"), FVector::Dist2D(Back[0].Place.At, FVector(8.0f * M, 0.0f, 0.0f)) < 1.0f * M);
		TestNull(TEXT("and its user is armed"), ACataclysmPlantedWeapon::HeldBy(Scene.Player));
	}
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordBannerTest, "Cataclysm.WarGreatswordLooks.ThePlantedBannerStandsInPlaceOfTheRingAndOnlyWhoIsInsideWearsStrips")
{
	using namespace CataclysmWarGreatswordLooksTest;
	for (const bool bPlanted : {false, true})
	{
		Told.Reset();
		ON_SCOPE_EXIT { Told.Reset(); };
		FStage Scene(TEXT("Greatsword"));
		Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
		UCataclysmSelfBuffSkill* const Shout = Scene.Learn<UCataclysmSelfBuffSkill>(WarShout);
		if (bPlanted && Scene.System)
		{
			Scene.Wears({{UCataclysmSelfBuffSkill::BuffPlantedAsBannerMetresStat, 6.0f}});
		}
		const FVector Here = Scene.Player->GetActorLocation();
		if (!TestTrue(TEXT("set-up: War Shout is used"), Scene.Uses(Shout, FVector(3.0f * M, 0.0f, 0.0f))))
		{
			return false;
		}
		TestEqual(TEXT("the user wears strips"), LastingAt(EMoment::While), 1);
		TestEqual(bPlanted ? TEXT("**A BANNER STANDS**") : TEXT("CONTROL: no banner"), LastingAt(EMoment::Open), bPlanted ? 1 : 0);
		TestFalse(TEXT("**AND NO COLOURED RING**"), Shout->BannerRing.IsValid());
		TestEqual(TEXT("nothing is heard before the sword is up"), Scene.At(WarShout, EMoment::Shout).Num(), 0);
		Scene.Wait(1.0f);
		const auto Heard = Scene.At(WarShout, EMoment::Shout);
		if (!TestEqual(TEXT("**THE DUST JUMPS ONCE**"), Heard.Num(), 1))
		{
			return false;
		}
		TestEqual(TEXT("as far as it helps"), Heard[0].DrawnCm, bPlanted ? Shout->BannerReachCm : Shout->HelpsWithinCm(), 1.0f);
		if (bPlanted)
		{
			TestEqual(TEXT("the banner's ring lies at its reach"), ToldAt(EMoment::Open)[0].Place.RadiusCm, Shout->BannerReachCm, 1.0f);
		}
		Scene.Player->SetActorLocation(Here + FVector(-9.0f * M, 0.0f, 0.0f));
		Scene.Wait(0.4f);
		TestEqual(bPlanted ? TEXT("**OUTSIDE THE USER WEARS NONE**") : TEXT("CONTROL: anywhere"), LastingAt(EMoment::While), bPlanted ? 0 : 1);
		Scene.Player->SetActorLocation(Here);
		Scene.Wait(0.4f);
		TestEqual(TEXT("**AND INSIDE AGAIN**"), LastingAt(EMoment::While), 1);
		Scene.Wait(10.0f);
		TestFalse(TEXT("set-up: it is over"), Shout->IsActive());
		TestEqual(TEXT("**THE BANNER GOES WITH IT**"), LastingAt(EMoment::Open), 0);
		TestEqual(TEXT("and the strips"), LastingAt(EMoment::While), 0);
	}
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordHeadTest, "Cataclysm.WarGreatswordLooks.NoHeadComesOffABoss")
{
	using namespace CataclysmWarGreatswordLooksTest;
	USkeletalMesh* const Body = LoadObject<USkeletalMesh>(nullptr, ACataclysmPlayerCharacter::BodyMeshPath);
	const FName Head(TEXT("head"));
	for (const bool bBoss : {false, true})
	{
		const FStage Scene(TEXT("Greatsword"));
		ACataclysmEnemyCharacter* const Enemy = Scene.EnemyAt(FVector(2.0f * M, 0.0f, 0.0f));
		if (!TestNotNull(TEXT("set-up: an enemy"), Enemy))
		{
			return false;
		}
		if (bBoss)
		{
			Enemy->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
		}
		if (Body)
		{
			Enemy->GetMesh()->SetSkeletalMesh(Body);
		}
		// AS A BODY IS THAT HAS JUST BEEN KILLED.
		Enemy->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FCataclysmVisualPlace Place;
		Place.At = Enemy->GetActorLocation();
		Place.Body = Enemy;
		FCataclysmWarGreatswordLooks::Look().Play(*Scene.Player, FName(ExecutionersArc), EMoment::Eaten, War, Place);
		TestFalse(TEXT("**ONE THAT WAS NOT NEARLY DEAD KEEPS ITS HEAD**"), Body && Enemy->GetMesh()->IsBoneHiddenByName(Head));
		Place.bTearsSomethingOut = true;
		FCataclysmWarGreatswordLooks::Look().Play(*Scene.Player, FName(ExecutionersArc), EMoment::Eaten, War, Place);
		if (Body)
		{
			TestEqual(bBoss ? TEXT("**A BOSS KEEPS ITS HEAD**") : TEXT("CONTROL: anybody else does not"), Enemy->GetMesh()->IsBoneHiddenByName(Head), !bBoss);
			TArray<USceneComponent*> OnTheBody;
			Enemy->GetMesh()->GetChildrenComponents(/*bIncludeAllDescendants=*/true, OnTheBody);
			double WideCm = 0.0;
			for (const USceneComponent* const One : OnTheBody)
			{
				const UStaticMeshComponent* const Stump = Cast<UStaticMeshComponent>(One);
				if (Stump && Stump->GetStaticMesh() && Stump->GetStaticMesh()->GetName().StartsWith(TEXT("SM_FX_Stone")))
				{
					WideCm = Stump->GetStaticMesh()->GetBounds().BoxExtent.GetMax() * 2.0 * Stump->GetComponentScale().X;
				}
			}
			TestTrue(*FString::Printf(TEXT("**FLESH IS SEEN WHERE THE HEAD WAS, AS WIDE AS A NECK**: %.1f cm"), WideCm), bBoss ? WideCm == 0.0 : WideCm > 15.0 && WideCm < 40.0);
		}
	}
	if (!Body)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the player's body is not here, so no head is looked for"));
	}
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordNearlyDeadTest, "Cataclysm.WarGreatswordLooks.OnlyWhoWasNearlyDeadBeforeTheSwingLosesItsHead")
{
	using namespace CataclysmWarGreatswordLooksTest;
	Told.Reset();
	ON_SCOPE_EXIT { Told.Reset(); };
	FStage Scene(TEXT("Greatsword"));
	Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
	UCataclysmStrikeSkill* const Sweep = Scene.Learn<UCataclysmStrikeSkill>(ExecutionersArc);
	const CataclysmTestWorld::FScopedEvasionRoll NeverEvaded(99.9f);
	const auto With = [&Scene](const FVector& Where, float Share)
	{
		ACataclysmEnemyCharacter* const Made = Scene.EnemyAt(Where);
		UAbilitySystemComponent* const Its = Made ? UCataclysmTargeting::AbilitySystemOf(Made) : nullptr;
		if (!Its)
		{
			return static_cast<ACataclysmEnemyCharacter*>(nullptr);
		}
		Made->SetHealth(20.0f);
		Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
									 Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) * Share);
		return Made;
	};
	const ACataclysmEnemyCharacter* const Nearly = With(FVector(2.0f * M, 1.0f * M, 0.0f), 0.04f);
	const ACataclysmEnemyCharacter* const Half = With(FVector(2.0f * M, -1.0f * M, 0.0f), 0.5f);
	if (!TestTrue(TEXT("set-up: Executioner's Arc is used on two enemies"), Nearly && Half && Scene.Uses(Sweep, FVector(2.0f * M, 0.0f, 0.0f))))
	{
		return false;
	}
	Scene.Wait(2.5f);
	const TArray<FTold> Killed = ToldAt(EMoment::Eaten);
	const auto Lost = [&Killed](const AActor* Whose)
	{
		TArray<bool> Heads;
		for (const FTold& One : Killed)
		{
			if (One.Place.Body == Whose)
			{
				Heads.Add(One.Place.bTearsSomethingOut);
			}
		}
		return Heads;
	};
	TestEqual(TEXT("set-up: one swing kills both, and each is shown once"), Killed.Num(), 2);
	TestTrue(TEXT("**THE ONE AT 4% LOSES ITS HEAD**"), Lost(Nearly) == TArray<bool>{true});
	TestTrue(TEXT("**THE ONE AT 50% DIES OF IT AND KEEPS ITS OWN**"), Lost(Half) == TArray<bool>{false});
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordSplintersTest, "Cataclysm.WarGreatswordLooks.TheSplintersReachAsFarAsTheGroundBleeds")
{
	using namespace CataclysmWarGreatswordLooksTest;
	const FCataclysmMinionBody* const Standing = FCataclysmMinionBodies::Find(FName(SunderingThrow), FCataclysmMinionBodies::StandingSword, NAME_None);
	if (!TestNotNull(TEXT("set-up: the body of the standing sword"), Standing))
	{
		return false;
	}
	// READ IN FIRST: a body is made when every file of it is here.
	TArray<UObject*> Files;
	for (const FString& File : FCataclysmMinionBodies::FilesOf(*Standing))
	{
		Files.Add(LoadObject<UObject>(nullptr, *File));
		TestNotNull(*(TEXT("set-up: ") + File), Files.Last());
	}
	for (const bool bAtOnce : {false, true})
	{
		float Bleeds[2] = {};
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Told.Reset();
			ON_SCOPE_EXIT { Told.Reset(); };
			FStage Scene(TEXT("Greatsword"));
			Scene.Answer.InPlaceOfTheOtherLooks.Add(&Hears);
			UCataclysmProjectileSkill* const Throw = Scene.Learn<UCataclysmProjectileSkill>(SunderingThrow);
			if (Scene.System)
			{
				Scene.Wears({{UCataclysmProjectileSkill::ThrowDoesNotDisarmStat, bAtOnce ? 1.0f : 0.0f},
							 {UCataclysmItemModifiers::AreaOfEffectStat, Index == 1 ? 60.0f : 0.0f}});
			}
			if (!TestTrue(TEXT("set-up: Sundering Throw is used"), Scene.Uses(Throw, FVector(8.0f * M, 0.0f, 0.0f))))
			{
				return false;
			}
			for (float Waited = 0.0f; Waited < 2.5f; Waited += 0.05f)
			{
				Scene.Wait(0.05f);
				Scene.Fly(0.05f);
			}
			const ACataclysmGroundZone* const Ground = OnlyOne<ACataclysmGroundZone>(Scene.World);
			const AActor* const Holder = bAtOnce ? static_cast<const AActor*>(Ground) : ACataclysmPlantedWeapon::HeldBy(Scene.Player);
			UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Holder);
			if (!TestTrue(TEXT("set-up: its ground lies there and its splinters stand"), Ground && Shown && !Shown->GetParts().IsEmpty()))
			{
				return false;
			}
			Shown->ShowNow();
			Bleeds[Index] = Ground->RadiusCm;
			const UStaticMeshComponent* const Splinters = Shown->GetParts().Last();
			const UStaticMesh* const Model = Splinters ? Splinters->GetStaticMesh() : nullptr;
			if (!TestTrue(TEXT("set-up: the splinters' own model"), Model && Model->GetName().EndsWith(TEXT("splinters"))))
			{
				return false;
			}
			const double ReachCm = Model->GetBoundingBox().GetExtent().X * Splinters->GetComponentScale().X;
			TestTrue(*FString::Printf(TEXT("**AS FAR AS IT BLEEDS**: %.0f cm of %.0f"), ReachCm, Ground->RadiusCm), FMath::Abs(ReachCm - Ground->RadiusCm) < 0.15 * Ground->RadiusCm);
			if (!bAtOnce)
			{
				TestEqual(TEXT("and the sword is no larger"), Shown->GetParts()[0]->GetComponentScale().X, 1.0, 0.01);
			}
		}
		TestTrue(*FString::Printf(TEXT("set-up: two different grounds (%.0f and %.0f cm)"), Bleeds[0], Bleeds[1]), Bleeds[1] > Bleeds[0] * 1.2f);
	}
	return true;
}

CATACLYSM_WAR_GREATSWORD_TEST(FCataclysmWarGreatswordNextFloorTest, "Cataclysm.WarGreatswordLooks.NothingOfItGoesAlongToTheNextFloor")
{
	using namespace CataclysmWarGreatswordLooksTest;
	const auto Many = []<typename T>(UWorld* World, T*)
	{
		int32 Count = 0;
		for (TActorIterator<T> It(World); It; ++It)
		{
			Count += IsValid(*It) ? 1 : 0;
		}
		return Count;
	};
	for (const bool bKeepTheRulesCreatures : {false, true})
	{
		const FStage Scene(TEXT("Greatsword"));
		UStaticMeshComponent* const Hand = PutsSomethingInTheHand(Scene);
		if (!TestTrue(TEXT("set-up: a floor and a sword in the hand"), Scene.LaysAFloor() && Hand))
		{
			return false;
		}
		const AActor* const Pole = FCataclysmWarGreatswordLooks::Look().Begin(*Scene.Player, FName(WarShout), EMoment::Open, War, AtTheUser(Scene, 600.0f), nullptr);
		ACataclysmSwordOnAChain* const Sword = ACataclysmSwordOnAChain::SendTo(*Scene.Player, FName(WarlordsDecree), War, FVector(8.0f * M, 0.0f, 0.0f));
		if (!TestTrue(TEXT("set-up: a planted banner, and a sword on its way out"), Pole && Sword && Sword->Does() == ESword::FliesOut && !Hand->GetVisibleFlag()))
		{
			return false;
		}
		UCataclysmFloorContents::ClearTheFloor(*Scene.World, /*bCarryFollowers=*/true, bKeepTheRulesCreatures);
		TestEqual(TEXT("**THE BANNER STAYS BEHIND**"), Many(Scene.World, static_cast<ACataclysmGreatswordPiece*>(nullptr)), 0);
		TestEqual(TEXT("**AND THE SWORD ON ITS CHAIN**"), Many(Scene.World, static_cast<ACataclysmSwordOnAChain*>(nullptr)), 0);
		TestTrue(TEXT("**WHICH IS IN THE HAND AGAIN**"), Hand->GetVisibleFlag());
		TestEqual(TEXT("and neither the banner's ring nor the sword's rut lies on the new floor"), Many(Scene.World, static_cast<ACataclysmGroundLook*>(nullptr)), 0);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
