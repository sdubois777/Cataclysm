// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmNailerCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Dungeon/CataclysmFloorPopulation.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/CataclysmSixCreaturesFixture.h"

/** Death's far shooter, in the Void Nexus's round room, 18 m to its wall. 2026-12-24. */
namespace CataclysmNailerTest
{
	using FNailer = ACataclysmNailerCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::LostTo;
	using CataclysmSixCreaturesTest::StandOne;
	using CataclysmSixCreaturesTest::WhatFloorsHold;

	/** Lets his brain begin a movement, with the player in the room's middle; how long it took, or less than nought. */
	float WaitForHisNails(const FNexusFight& Fight, FNailer* One)
	{
		for (float Waited = 0.0f; Waited < 5.0f; Waited += 0.05f)
		{
			Fight.PutThePlayer(0.0, 0.0);
			Fight.Pass(One, 0.05f);
			if (!One->OwnMarkers.IsEmpty())
			{
				return Waited;
			}
		}
		return -1.0f;
	}

	bool IsOnTheFloor(const FNexusFight& Fight, const FVector& Where)
	{
		return Fight.Room.Floor->GetPlan().IsFloor(Fight.Room.Floor->CellOfWorld(Where));
	}
}

#define CATACLYSM_NAILER_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_NAILER_TEST(FCataclysmNailerMovementTest, "Cataclysm.Nailer.ThreeNailsInOneMovementSpanATriangleAndItsChainsDragWhoeverStaysInItToTheMiddle")
{
	using namespace CataclysmNailerTest;
	FNexusFight Fight(*this);
	FNailer* One = StandOne<FNailer>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/true);
	if (!One || !TestTrue(TEXT("set-up: he throws"), WaitForHisNails(Fight, One) >= 0.0f))
	{
		return false;
	}
	const FVector Stood = Fight.Room.At(0.0, 0.0, 0.0);
	TestTrue(TEXT("**the first is marked where the player stands**"), FVector::Dist2D(One->NailAt[0], Stood) < 5.0);

	// THEY WALK ALONG PLUS Y, and are held far from every nail until all three stand.
	const auto Walks = [&]
	{
		Fight.PutThePlayer(270.0, 900.0);
		Fight.Player->GetCharacterMovement()->Velocity = FVector(0.0, 300.0, 0.0);
	};
	Walks();
	double Passed = 0.0;
	double StoodAt[FNailer::Nails] = {-1.0, -1.0, -1.0};
	const float LostToNails = LostTo(Fight, [&]
	{
		Fight.Pass(One, 2.2f, [&]
		{
			Passed += 0.05;
			for (int32 Which = 0; Which < One->NailsStanding; ++Which)
			{
				StoodAt[Which] = StoodAt[Which] < 0.0 ? Passed : StoodAt[Which];
			}
			Walks();
		});
	});
	TestEqual(TEXT("who is nowhere near is struck by none"), LostToNails, 0.0f);
	for (int32 Which = 0; Which < FNailer::Nails; ++Which)
	{
		TestTrue(FString::Printf(TEXT("**nail %d stands %.1f s after the beginning, measured %.2f**"), Which + 1,
								 FNailer::NailLandsAtSeconds(Which), StoodAt[Which]),
				 FMath::IsNearlyEqual(StoodAt[Which], static_cast<double>(FNailer::NailLandsAtSeconds(Which)), 0.11));
		TestTrue(TEXT("**3.5 m from the next**"),
				 FMath::IsNearlyEqual(FVector::Dist2D(One->NailAt[Which], One->NailAt[(Which + 1) % FNailer::Nails]), 350.0, 2.0));
	}
	TestTrue(TEXT("**the other two on the side the player walks to**"),
			 One->NailAt[1].Y - Stood.Y > 300.0 && One->NailAt[2].Y - Stood.Y > 300.0);
	TestEqual(TEXT("three nails are drawn"), One->DrawnNails.Num(), 3);
	TestTrue(TEXT("**each throws up earth and chips where it enters the floor**"), One->ThrownUpByItsBlow.Num() == 2
			 && One->ThrownUpByItsBlow[0].At.Equals(One->NailAt[2]) && One->ThrownUpByItsBlow[1].At.Equals(One->NailAt[2]));
	TestTrue(TEXT("**he stands still for it**"), One->IsChannellingItsOwnAttack());
	TArray<TWeakObjectPtr<ACataclysmNailersNail>> Drawn = One->DrawnNails;

	// INTO THE TRIANGLE, a metre from its middle.
	const FVector Middle = One->MiddleOfTheTriangle();
	const FVector Inside = Middle + (One->NailAt[0] - Middle).GetSafeNormal2D() * 100.0;
	const int32 Caught = One->LastChainsCaught;
	Fight.Player->SetActorLocation(FNexusFight::Standing(*Fight.Player, Inside));
	TestTrue(TEXT("CONTROL: there they are inside it"), One->IsInTheTriangle(Inside, 0.0f));
	TestTrue(TEXT("**until he has laid hold of the chains none goes to his fists**"),
			 Drawn.Num() == 3 && Drawn[0].IsValid() && !Drawn[0]->IsPulled());
	const float InTheWarning = LostTo(Fight, [&] { Fight.Pass(One, 0.9f); });
	for (int32 Which = 0; Which < Drawn.Num(); ++Which)
	{
		TestTrue(FString::Printf(TEXT("**nail %d is pulled at by his fist**"), Which + 1), Drawn[Which].IsValid() && Drawn[Which]->IsPulled());
	}
	TestTrue(TEXT("two from one fist and one from the other"), One->FistOf(1).Equals(One->FistOf(2), 0.01) && !One->FistOf(0).Equals(One->FistOf(1), 1.0));
	TestEqual(TEXT("**in the warning nothing strikes**"), InTheWarning, 0.0f);
	TestEqual(TEXT("and no chains yet"), One->LastChainsCaught, Caught);
	const float ToTheChains = LostTo(Fight, [&] { Fight.Pass(One, 0.3f); });
	TestTrue(TEXT("**1.3 s after the third nail who is inside is struck**"), ToTheChains > 1.0f);
	TestEqual(TEXT("once"), One->LastChainsCaught, 1);
	TestEqual(TEXT("**dust in two lengths along each side, and sparks at each nail**"), One->ThrownUpByItsBlow.Num(), 9);
	TestTrue(TEXT("the chains are seen"), Drawn.Num() == 3 && Drawn[0].IsValid() && Drawn[0]->IsChained());
	TestTrue(TEXT("**and those to his fists are let go**"), Drawn.Num() == 3 && Drawn[0].IsValid() && !Drawn[0]->IsPulled());
	Fight.Pass(One, FNailer::DragSeconds + 0.1f);
	TestTrue(TEXT("**and dragged to its middle**"), FVector::Dist2D(Fight.Player->GetActorLocation(), Middle) < 10.0);
	TestEqual(TEXT("then they let go"), One->Dragged().Num(), 0);
	TestEqual(TEXT("**the nails are used up**"), One->NailsStanding, 0);
	TestFalse(TEXT("and he may walk"), One->IsChannellingItsOwnAttack());

	// FOUR SECONDS WITHOUT NAILS, counted from the chains.
	bool bBegan = false;
	Fight.Pass(One, 3.2f, [&] { bBegan |= !One->OwnMarkers.IsEmpty(); });
	TestFalse(TEXT("**for four seconds after the chains he begins nothing**"), bBegan);
	Fight.Pass(One, 1.5f, [&] { bBegan |= !One->OwnMarkers.IsEmpty(); });
	TestTrue(TEXT("CONTROL: then he throws again"), bBegan);
	return true;
}

CATACLYSM_NAILER_TEST(FCataclysmNailerLeavesTest, "Cataclysm.Nailer.WhoHasLeftTheTriangleIsNotTouchedAndAStunEndsTheMovement")
{
	using namespace CataclysmNailerTest;
	FNexusFight Fight(*this);
	FNailer* One = StandOne<FNailer>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/true);
	if (!One || !TestTrue(TEXT("set-up: he throws"), WaitForHisNails(Fight, One) >= 0.0f))
	{
		return false;
	}
	Fight.PutThePlayer(270.0, 1200.0);
	Fight.Pass(One, 2.2f);
	if (!TestTrue(TEXT("set-up: a triangle"), One->bIsATriangle && One->NailsStanding == FNailer::Nails))
	{
		return false;
	}
	// OUT OF ITS SIDE: a metre from the middle to the edge, the body's own half metre, and a step more.
	const FVector Middle = One->MiddleOfTheTriangle();
	const FVector Side = ((One->NailAt[1] + One->NailAt[2]) / 2.0 - Middle).GetSafeNormal2D();
	const FVector Outside = FNexusFight::Standing(*Fight.Player, Middle + Side * 170.0);
	Fight.Player->SetActorLocation(Outside);
	TestTrue(TEXT("CONTROL: a step back and they would touch it"), One->IsInTheTriangle(Middle + Side * 130.0, 42.0f));
	TestEqual(TEXT("**who has left it loses nothing**"), LostTo(Fight, [&] { Fight.Pass(One, 1.8f); }), 0.0f);
	TestEqual(TEXT("CONTROL: the chains did strike"), One->LastChainsCaught, 0);
	TestTrue(TEXT("**nor are they moved**"), FVector::Dist2D(Fight.Player->GetActorLocation(), Outside) < 1.0);

	if (!TestTrue(TEXT("set-up: he throws again"), WaitForHisNails(Fight, One) >= 0.0f))
	{
		return false;
	}
	Fight.PutThePlayer(270.0, 1200.0);
	Fight.Pass(One, 1.5f);
	TestTrue(TEXT("set-up: two nails stand"), One->NailsStanding == 2);
	One->LastChainsCaught = -1;
	TestTrue(TEXT("set-up: stunned"), UCataclysmSkillEffects::ApplyStun(Fight.Player, One, 1.0f, 100.0f, /*bStunIsDesigned=*/true));
	Fight.Pass(One, 0.1f);
	TestEqual(TEXT("**a stun ends it: no nail stands**"), One->NailsStanding, 0);
	TestEqual(TEXT("**and nothing is marked any more**"), One->OwnMarkers.Num(), 0);
	Fight.Pass(One, 2.5f);
	TestEqual(TEXT("**and no chains come**"), One->LastChainsCaught, -1);

	if (!TestTrue(TEXT("set-up: he throws a third time"), WaitForHisNails(Fight, One) >= 0.0f))
	{
		return false;
	}
	Fight.PutThePlayer(270.0, 1200.0);
	Fight.Pass(One, 1.2f);
	TestTrue(TEXT("set-up: one nail stands"), One->NailsStanding == 1);
	One->FleeFrom(Middle, Fight.Room.World->GetTimeSeconds() + 1.0f);
	Fight.Pass(One, 0.1f);
	TestTrue(TEXT("**frightened he ends it too**"), One->NailsStanding == 0 && One->OwnMarkers.IsEmpty() && One->DrawnNails.IsEmpty());
	return true;
}

CATACLYSM_NAILER_TEST(FCataclysmNailerRoomTest, "Cataclysm.Nailer.EveryNailStandsOnTheFloorAndWithoutRoomForATriangleThereAreNoChains")
{
	using namespace CataclysmNailerTest;
	FNexusFight Fight(*this);
	FNailer* One = StandOne<FNailer>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/true);
	if (!One)
	{
		return false;
	}
	FVector Second;
	FVector Third;
	for (double Bearing = 0.0; Bearing < 360.0; Bearing += 30.0)
	{
		// AT THE WALL AND WALKING INTO IT. As near as a body stands: at 16.5 m the corners of the round room's cells leave none.
		const FVector First = Fight.Room.At(Bearing, 1550.0, 0.0);
		const FVector Out = (First - Fight.Room.At(0.0, 0.0, 0.0)).GetSafeNormal2D();
		TestTrue(TEXT("**at a wall there is room on another side**"), One->FindsRoomFor(First, Out, Second, Third));
		TestTrue(TEXT("**and both nails stand on the floor**"), IsOnTheFloor(Fight, Second) && IsOnTheFloor(Fight, Third));
		TestTrue(TEXT("3.5 m apart"), FMath::IsNearlyEqual(FVector::Dist2D(Second, Third), 350.0, 2.0));
	}
	TestFalse(TEXT("**where there is no floor round the first there is no triangle**"),
			  One->FindsRoomFor(Fight.Room.At(0.0, 6000.0, 0.0), FVector::ForwardVector, Second, Third));

	if (!TestTrue(TEXT("set-up: he throws"), WaitForHisNails(Fight, One) >= 0.0f))
	{
		return false;
	}
	Fight.PutThePlayer(270.0, 1200.0);
	Fight.Pass(One, 1.0f);
	One->bIsATriangle = false;
	const TArray<TWeakObjectPtr<ACataclysmNailersNail>>& Drawn = One->DrawnNails;
	Fight.Pass(One, 0.9f);
	const TArray<TWeakObjectPtr<ACataclysmNailersNail>> Nails = Drawn;
	Fight.Pass(One, 0.3f);
	TestEqual(TEXT("**after the third nail the movement is over**"), One->NailsStanding, 0);
	TestEqual(TEXT("nothing is marked"), One->OwnMarkers.Num(), 0);
	TestTrue(TEXT("**and the nails still stand**"), Nails.Num() == 3 && Nails[0].IsValid() && Nails[2].IsValid());
	Fight.Pass(One, 1.6f);
	TestEqual(TEXT("**no chains came**"), One->LastChainsCaught, -1);
	return true;
}

CATACLYSM_NAILER_TEST(FCataclysmNailerOneAtATimeTest, "Cataclysm.Nailer.OneTriangleAtATimeOnAFloorAndAnotherWaitsWithHisNails")
{
	using namespace CataclysmNailerTest;
	FNexusFight Fight(*this);
	ACataclysmDungeonGameMode* Mode = Fight.Player ? CataclysmVoidNexusTest::GiveTheRoomADungeon(*this, Fight) : nullptr;
	FNailer* First = Mode ? StandOne<FNailer>(*this, Fight, 180.0, 700.0, /*bWithItsBrain=*/true) : nullptr;
	FNailer* Second = First ? StandOne<FNailer>(*this, Fight, 90.0, 700.0, /*bWithItsBrain=*/true) : nullptr;
	if (!Second)
	{
		return false;
	}
	Second->SetActorRotation(FRotator(0.0f, -90.0f, 0.0f)); // It looks at the player (issue #3188).
	const auto Throws = [](const FNailer* One) { return One->NailsStanding > 0 || !One->OwnMarkers.IsEmpty(); };
	bool bBoth = false;
	// WHICH OF THE TWO THROWS FIRST IS NOT RULED: their brains think at moments of their own.
	double LeaderEnded = -1.0;
	double OtherBegan = -1.0;
	const FNailer* Leader = nullptr;
	TSet<const FNailer*> Threw;
	Fight.Pass(First, 14.0f, [&]
	{
		Second->Tick(0.05f);
		Fight.PutThePlayer(0.0, 0.0);
		bBoth |= Throws(First) && Throws(Second);
		const double Now = Fight.Room.World->GetTimeSeconds();
		for (const FNailer* One : {First, Second})
		{
			if (Throws(One))
			{
				Threw.Add(One);
				Leader = Leader ? Leader : One;
				if (One != Leader && OtherBegan < 0.0)
				{
					OtherBegan = Now;
				}
			}
			else if (One == Leader && LeaderEnded < 0.0)
			{
				LeaderEnded = Now;
			}
		}
	});
	TestFalse(TEXT("**never two at once**"), bBoth);
	TestEqual(TEXT("**and each has his turn**"), Threw.Num(), 2);
	TestTrue(FString::Printf(TEXT("**the one who waited throws as soon as the other's chains have dragged: %.2f and %.2f**"), LeaderEnded, OtherBegan),
			 LeaderEnded >= 0.0 && OtherBegan >= LeaderEnded && OtherBegan <= LeaderEnded + FNailer::DragSeconds + 0.6);
	return true;
}

CATACLYSM_NAILER_TEST(FCataclysmNailerSwitchTest, "Cataclysm.Nailer.DeathsFloorsHoldHimInTheCorruptedSentinelsPlaceWhileHisSwitchIsOn")
{
	using namespace CataclysmNailerTest;
	using ECreature = ECataclysmDungeonCreature;
	TestTrue(TEXT("**he has his body and is placed**"), FCataclysmFloorPopulator::bTheNailerIsPlaced);
	TMap<ECreature, int32> Now;
	{
		const TGuardValue<bool> Placed(FCataclysmFloorPopulator::bTheNailerIsPlaced, false);
		Now = WhatFloorsHold(ECataclysmType::Death);
	}
	TestFalse(TEXT("**switched off there is no Nailer**"), Now.Contains(ECreature::Nailer));
	TestTrue(TEXT("CONTROL: the floors hold Corrupted Sentinels"), Now.Contains(ECreature::CorruptedSentinel));
	{
		TMap<ECreature, int32> Held = WhatFloorsHold(ECataclysmType::Death);
		TestTrue(TEXT("**he takes the Corrupted Sentinel's place**"),
				 Held.Contains(ECreature::Nailer) && !Held.Contains(ECreature::CorruptedSentinel));
		int32 Many = 0;
		Held.RemoveAndCopyValue(ECreature::Nailer, Many);
		Held.Add(ECreature::CorruptedSentinel, Many);
		TestTrue(TEXT("as many as there were, and nobody else's"), Held.OrderIndependentCompareEqual(Now));
	}
	TestTrue(TEXT("he has his class"),
			 ACataclysmDungeonGameMode::ClassFor(ECreature::Nailer) == ACataclysmNailerCharacter::StaticClass());
	TestNotNull(TEXT("and his throw a clip"), FCataclysmVoidBodies::Nailer().ClipOf(TEXT("Coffin Nails")));
	return true;
}

#undef CATACLYSM_NAILER_TEST

#endif // WITH_AUTOMATION_TESTS
