// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmFeedingDarkLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/** WHAT FEEDING DARK IS SEEN AS (`CataclysmFeedingDarkLook.h`), 2026-12-24. Whether it looks alive is judged in pictures and a film. */
namespace CataclysmFeedingDarkLookTest
{
	using EMoment = ECataclysmVisualMoment;
	constexpr float Frame = 1.0f / 60.0f;

	/** How a carrier moves, by the second. */
	struct FWalk
	{
		const TCHAR* Name;
		FVector2D (*At)(double Seconds);
	};
	const FWalk Walks[] = {
		{TEXT("stands"), [](double) { return FVector2D::ZeroVector; }},
		{TEXT("runs"), [](double Seconds) { return FVector2D(600.0 * FMath::Max(0.0, Seconds - 3.0), 0.0); }},
		{TEXT("runs to and fro"), [](double Seconds) { return FVector2D(400.0 * (1.5 - FMath::Abs(FMath::Fmod(Seconds, 3.0) - 1.5)), 0.0); }},
		{TEXT("runs in a circle"), [](double Seconds) { return FVector2D(FMath::Sin(Seconds * 1.5), 1.0 - FMath::Cos(Seconds * 1.5)) * 400.0; }},
	};

	/** The clock, the timers and these actors: the test world ticks none. */
	void Run(UWorld* World, float Seconds)
	{
		for (int32 Index = 0; Index < FMath::CeilToInt32(Seconds / Frame); ++Index)
		{
			CataclysmTestWorld::RunClock(World, Frame, Frame);
			TArray<AActor*> Ours;
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (It->IsA<ACataclysmDarkSwimmer>() || It->IsA<ACataclysmDarkFeast>())
				{
					Ours.Add(*It);
				}
			}
			for (AActor* One : Ours)
			{
				One->Tick(Frame);
			}
		}
	}

	void Kill(AActor* One)
	{
		if (UAbilitySystemComponent* Its = UCataclysmTargeting::AbilitySystemOf(One))
		{
			Its->AddLooseGameplayTag(UCataclysmSkillEffects::DeadTag());
		}
	}
}

#define CATACLYSM_FEEDING_DARK_LOOK_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString&)

CATACLYSM_FEEDING_DARK_LOOK_TEST(FCataclysmSwimmersWayTest, "Cataclysm.FeedingDarkLook.TheBodyUnderTheFloorStaysNearNeverJumpsAndSometimesPassesBeneath")
{
	using namespace CataclysmFeedingDarkLookTest;
	for (const FWalk& Walk : Walks)
	{
		for (const float Long : {ACataclysmDarkSwimmer::LongCm, ACataclysmDarkSwimmer::SmallLongCm})
		{
			double Farthest = 0.0;
			double Fastest = 0.0;
			int32 Beneath = 0;
			double Longest = 0.0;
			for (const float Own : {0.1f, 0.37f, 0.62f, 0.9f})
			{
				FCataclysmSwimmersWay Way(Long, Own, Walk.At(0.0));
				FVector2D Before[FCataclysmSwimmersWay::Places];
				Way.Back(Before);
				bool bWasBeneath = false;
				for (int32 Index = 1; Index < 60 * 40; ++Index)
				{
					const FVector2D Carrier = Walk.At(Index * Frame);
					Way.Go(Carrier, Frame);
					FVector2D Now[FCataclysmSwimmersWay::Places];
					Way.Back(Now);
					double Nearest = 1.0e9;
					double Length = 0.0;
					for (int32 Place = 0; Place < FCataclysmSwimmersWay::Places; ++Place)
					{
						Fastest = FMath::Max(Fastest, (Now[Place] - Before[Place]).Size() / Frame);
						Nearest = FMath::Min(Nearest, (Now[Place] - Carrier).Size());
						Length += Place > 0 ? (Now[Place] - Now[Place - 1]).Size() : 0.0;
						Before[Place] = Now[Place];
					}
					Farthest = FMath::Max(Farthest, (Way.At(0.42f) - Carrier).Size());
					Longest = FMath::Max(Longest, Length);
					const bool bBeneath = Nearest < 40.0;
					Beneath += bBeneath && !bWasBeneath ? 1 : 0;
					bWasBeneath = bBeneath;
				}
			}
			const FString Case = FString::Printf(TEXT("round one who %s, %.0f cm long"), Walk.Name, Long);
			TestTrue(*FString::Printf(TEXT("%s: ITS MIDDLE IS NEVER MORE THAN 4.5 M AWAY (%.0f cm)"), *Case, Farthest), Farthest <= 450.0);
			// A JUMP OF A METRE IN ONE FRAME WOULD BE 6,000.
			TestTrue(*FString::Printf(TEXT("%s: NOTHING OF IT JUMPS (%.0f cm a second)"), *Case, Fastest), Fastest < 2500.0);
			// NOT ASKED OF ONE WHO RUNS IN A CIRCLE of a few metres without an end: there it is carried along at the leash.
			if (FString(Walk.Name) != TEXT("runs in a circle"))
			{
				TestTrue(*FString::Printf(TEXT("%s: it passes beneath now and then (%d times in 160 s)"), *Case, Beneath), Beneath >= 4);
			}
			TestTrue(*FString::Printf(TEXT("%s: it keeps its length (%.0f cm)"), *Case, Longest), Longest > Long * 0.9 && Longest < Long * 1.35);
		}
	}
	return true;
}

CATACLYSM_FEEDING_DARK_LOOK_TEST(FCataclysmDarkBiteSharesTest, "Cataclysm.FeedingDarkLook.ThreePairsOfJawsAtMostTakeAsManyOfTheDeadAsTheyCan")
{
	const auto Shared = [this](const TCHAR* What, const TArray<FVector>& Dead, int32 Free, int32 Bites, int32 Left)
	{
		TArray<FCataclysmDarkBite> Its;
		TArray<int32> Others = FCataclysmFeedingDarkLook::ShareOut(Dead, Free, Its);
		TestEqual(*FString::Printf(TEXT("%s: pairs of jaws"), What), Its.Num(), Bites);
		TestEqual(*FString::Printf(TEXT("%s: who only sinks"), What), Others.Num(), Left);
		for (const FCataclysmDarkBite& Bite : Its)
		{
			for (const int32 One : Bite.Takes)
			{
				TestTrue(*FString::Printf(TEXT("%s: whom one pair takes is within two metres of it"), What), FVector::Dist2D(Dead[One], Bite.Middle) <= FCataclysmFeedingDarkLook::TakesWithinCm);
			}
			Others.Append(Bite.Takes);
		}
		Others.Sort();
		TArray<int32> Everybody;
		for (int32 Index = 0; Index < Dead.Num(); ++Index)
		{
			Everybody.Add(Index);
		}
		TestTrue(*FString::Printf(TEXT("%s: EVERYBODY ONCE AND NOBODY TWICE"), What), Others == Everybody);
	};
	const FVector East(600.0, 0.0, 0.0);
	const FVector North(0.0, 600.0, 0.0);
	Shared(TEXT("nobody"), {}, 3, 0, 0);
	Shared(TEXT("one"), {East}, 3, 1, 0);
	Shared(TEXT("five in a heap"), {East, East + FVector(90, 0, 0), East + FVector(0, 90, 0), East - FVector(90, 0, 0), East - FVector(0, 90, 0)}, 3, 1, 0);
	Shared(TEXT("five far apart"), {East, North, -East, -North, East + North}, 3, 3, 2);
	Shared(TEXT("while three pairs are up"), {East, North}, 0, 0, 2);
	// THE HEAP BEFORE THE ONE ALONE when only one pair is free.
	Shared(TEXT("one alone and three together"), {-East, East, East + FVector(100, 0, 0), East - FVector(100, 0, 0)}, 1, 1, 1);
	return true;
}

CATACLYSM_FEEDING_DARK_LOOK_TEST(FCataclysmDarkSwimmerTest, "Cataclysm.FeedingDarkLook.TheBodyGoesWithItsCarrierDivesWhenThatIsPutElsewhereAndIsGoneWhenItEnds")
{
	using namespace CataclysmFeedingDarkLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACataclysmImpCharacter* Minion = World->SpawnActor<ACataclysmImpCharacter>(FVector(900.0, 0.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: another who carries one"), Minion))
	{
		return false;
	}
	const FCataclysmOtherLook& Look = FCataclysmFeedingDarkLook::Look;
	const FName Aura(FCataclysmFeedingDarkLook::SkillRow);
	const auto Begin = [&](AActor& Carrier)
	{
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = Carrier.GetActorLocation();
		Place.Body = &Carrier;
		Place.RadiusCm = 1000.0f;
		return Cast<ACataclysmDarkSwimmer>(Look.Begin(Carrier, Aura, EMoment::While, TEXT("Void"), Place, Carrier.GetRootComponent()));
	};
	ACataclysmDarkSwimmer* Its = Begin(*User);
	ACataclysmDarkSwimmer* Small = Begin(*Minion);
	if (!TestNotNull(TEXT("something swims under the user"), Its) || !TestNotNull(TEXT("and under another who carries the aura"), Small))
	{
		return false;
	}
	TestEqual(TEXT("5.5 m long under the user"), Its->Way()->LongCm(), ACataclysmDarkSwimmer::LongCm);
	TestEqual(TEXT("and 3 m under another"), Small->Way()->LongCm(), ACataclysmDarkSwimmer::SmallLongCm);
	Run(World, 1.0f);
	TestEqual(TEXT("it has come up"), Its->Shown(), 1.0f);

	FCataclysmSkillVisuals::Resize({Its}, 1.5f);
	Run(World, 0.2f);
	TestFalse(TEXT("A WIDER REACH DOES NOT BEGIN IT ANEW"), Its->IsDiving());

	// PUT ELSEWHERE, eight metres off in one frame.
	User->SetActorLocation(FVector(0.0, 800.0, 96.0));
	Run(World, 0.1f);
	TestTrue(*FString::Printf(TEXT("IT DIVES WHERE IT WAS (%.2f of it is seen)"), Its->Shown()), Its->Shown() < 0.6f);
	TestTrue(TEXT("and does not shoot across the floor"), Its->Way()->At(0.42f).Y < 450.0);
	Run(World, 1.0f);
	TestEqual(TEXT("and is up again"), Its->Shown(), 1.0f);
	TestTrue(TEXT("beside the new place"), (Its->Way()->At(0.42f) - FVector2D(0.0, 800.0)).Size() <= 450.0);

	const TWeakObjectPtr<ACataclysmDarkSwimmer> Seen = Its;
	TestTrue(TEXT("its own kind ends it"), Look.End(*Its));
	TestTrue(TEXT("and may be asked twice"), Look.End(*Its));
	TestFalse(TEXT("and leaves an actor of another kind alone"), Look.End(*User));
	Run(World, 0.3f);
	TestTrue(TEXT("CONTROL: it takes its time to dive"), Seen.IsValid());
	Run(World, 0.5f);
	TestFalse(TEXT("IT IS GONE"), Seen.IsValid());
	const TWeakObjectPtr<ACataclysmDarkSwimmer> Other = Small;
	Minion->Destroy();
	Run(World, 0.8f);
	TestFalse(TEXT("AND SO IS ONE WHOSE CARRIER IS GONE"), Other.IsValid());
	return true;
}

CATACLYSM_FEEDING_DARK_LOOK_TEST(FCataclysmDarkFeastTest, "Cataclysm.FeedingDarkLook.TheDeadGoDownAndAreGoneOneThatLivesIsOnlySnappedAtAndTheUserIsFed")
{
	using namespace CataclysmFeedingDarkLookTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	ACataclysmPlayerCharacter* User = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0, 0.0, 96.0), FRotator::ZeroRotator);
	ACataclysmImpCharacter* Lives = World->SpawnActor<ACataclysmImpCharacter>(FVector(-400.0, 0.0, 96.0), FRotator::ZeroRotator);
	TArray<ACataclysmImpCharacter*> Dead;
	for (const FVector& At : {FVector(700.0, 0.0, 96.0), FVector(0.0, 700.0, 96.0), FVector(0.0, -700.0, 96.0), FVector(700.0, 700.0, 96.0), FVector(700.0, -700.0, 96.0)})
	{
		Dead.Add(World->SpawnActor<ACataclysmImpCharacter>(At, FRotator::ZeroRotator));
	}
	if (!TestNotNull(TEXT("set-up: a player"), User) || !TestNotNull(TEXT("set-up: one that lives"), Lives) || !TestFalse(TEXT("set-up: five to die"), Dead.Contains(nullptr)))
	{
		return false;
	}
	const FCataclysmOtherLook& Look = FCataclysmFeedingDarkLook::Look;
	const FName Aura(FCataclysmFeedingDarkLook::SkillRow);
	TArray<FVector> Stood;
	for (ACataclysmImpCharacter* One : Dead)
	{
		Stood.Add(One->GetMesh()->GetRelativeLocation());
		Kill(One);
		FCataclysmVisualPlace Place;
		Place.At = One->GetActorLocation();
		Place.Toward = User->GetActorLocation();
		Place.Body = One;
		Look.Play(*User, Aura, EMoment::Eaten, TEXT("Void"), Place);
	}
	ACataclysmDarkFeast* Feast = ACataclysmDarkFeast::Of(*User);
	Run(World, 0.25f);
	TestEqual(TEXT("THREE PAIRS OF JAWS for five who died far apart"), Feast->BitesNow(), FCataclysmFeedingDarkLook::MostBites);
	TestEqual(TEXT("AND ALL FIVE GO DOWN"), Feast->BodiesGoingDown(), 5);
	for (int32 Index = 0; Index < Dead.Num(); ++Index)
	{
		TestTrue(TEXT("each is seen lower by now"), Dead[Index]->GetMesh()->GetRelativeLocation().Z < Stood[Index].Z - 5.0);
		TestFalse(TEXT("CONTROL: and not gone yet"), Dead[Index]->IsHidden());
	}
	TestFalse(TEXT("CONTROL: nothing has reached the user"), Answer.Asked.ContainsByPredicate([](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::Fed; }));
	Run(World, 0.6f);
	for (int32 Index = 0; Index < Dead.Num(); ++Index)
	{
		TestTrue(TEXT("WHO WAS TAKEN IS GONE"), Dead[Index]->IsHidden());
		TestTrue(TEXT("and its body is where it was, for whoever raises it"), Dead[Index]->GetMesh()->GetRelativeLocation().Equals(Stood[Index], 0.01));
	}
	const int32 Fed = Answer.Asked.FilterByPredicate([&](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == EMoment::Fed && One.Body == User; }).Num();
	TestEqual(TEXT("THE USER IS FED once for each pair of jaws"), Fed, FCataclysmFeedingDarkLook::MostBites);

	// THE LIGHT THAT CLIMBS THE USER'S LEGS stays on whoever runs on.
	TestTrue(TEXT("WHAT FEEDS THE USER GOES ALONG WITH IT"), FCataclysmSkillVisuals::GoesAlongWithTheBody(EMoment::Fed));
	TestFalse(TEXT("CONTROL: a step's mark stays where it was made"), FCataclysmSkillVisuals::GoesAlongWithTheBody(EMoment::Step));
	TestTrue(TEXT("and the light is told whose legs they are"), Answer.Asked.ContainsByPredicate([User](const FCataclysmSkillVisuals::FAsked& One)
																				{ return One.Moment == EMoment::Fed && One.Body == User; }));

	// THE JAWS NEVER RISE ROUND THE USER, wherever the dead came to lie.
	for (const FVector& Lies : {FVector(100.0, 200.0, 0.0), FVector(140.0, 200.0, 0.0), FVector(100.0, 80.0, 0.0), FVector(400.0, 200.0, 0.0), FVector(700.0, 200.0, 0.0)})
	{
		const FVector Stands(100.0, 200.0, 90.0);
		FVector Middle = Lies;
		const float Round = FCataclysmFeedingDarkLook::KeepOffTheUser(Middle, 150.0f, Stands);
		const double Between = FVector::Dist2D(Middle, Stands);
		TestTrue(*FString::Printf(TEXT("JAWS OF %.0f CM STAND %.0f CM FROM THE USER"), Round, Between), Between >= Round + FCataclysmFeedingDarkLook::OffTheUserCm - 0.1);
		TestTrue(TEXT("as large as they can be there"), Round >= FCataclysmFeedingDarkLook::SmallestRoundCm && Round <= 150.0f);
		TestEqual(TEXT("and at the floor's height"), Middle.Z, Lies.Z);
		if (FVector::Dist2D(Lies, Stands) >= 200.0)
		{
			TestTrue(TEXT("CONTROL: far from the user nothing changes"), Middle.Equals(Lies) && Round == 150.0f);
		}
	}

	// ONE THAT A SKILL DRAGS OFF AS IT DIES is eaten where it comes to lie.
	ACataclysmImpCharacter* Dragged = World->SpawnActor<ACataclysmImpCharacter>(FVector(0.0, 1200.0, 96.0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: one to drag"), Dragged))
	{
		return false;
	}
	Kill(Dragged);
	FCataclysmVisualPlace Its;
	Its.At = Dragged->GetActorLocation();
	Its.Toward = User->GetActorLocation();
	Its.Body = Dragged;
	Look.Play(*User, Aura, EMoment::Eaten, TEXT("Void"), Its);
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Dragged->SetActorLocation(Dragged->GetActorLocation() - FVector(0.0, 20.0, 0.0));
		Run(World, Frame);
	}
	TestEqual(TEXT("NO JAWS WHILE IT IS DRAGGED"), ACataclysmDarkFeast::Of(*User)->BitesNow(), 0);
	Run(World, 0.1f);
	TestEqual(TEXT("AND ONE PAIR ONCE IT LIES STILL"), ACataclysmDarkFeast::Of(*User)->BitesNow(), 1);
	Run(World, 0.9f);
	TestTrue(TEXT("which takes it"), Dragged->IsHidden());

	// ONE THAT LIVES, a Boss at each fiftieth of its health.
	FCataclysmVisualPlace Place;
	Place.At = Lives->GetActorLocation();
	Place.Toward = User->GetActorLocation();
	Place.Body = Lives;
	Look.Play(*User, Aura, EMoment::Eaten, TEXT("Void"), Place);
	TestEqual(TEXT("one pair snaps at it"), ACataclysmDarkFeast::Of(*User)->BitesNow(), 1);
	Run(World, 0.9f);
	TestFalse(TEXT("IT IS NOT GONE"), Lives->IsHidden());
	int32 Feasts = 0;
	for (TActorIterator<ACataclysmDarkFeast> It(World); It; ++It)
	{
		++Feasts;
	}
	TestEqual(TEXT("and with nothing left to eat nothing is left of it"), Feasts, 0);
	return true;
}

#undef CATACLYSM_FEEDING_DARK_LOOK_TEST

#endif // WITH_AUTOMATION_TESTS
