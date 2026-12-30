// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "EngineUtils.h"
#include "Interface/CataclysmFloorModifierPanelLayout.h"
#include "Tests/CataclysmVoidNexusFixture.h"

/**
 * The voidlings of the Void Nexus's fight (`docs/DECISIONS.md`, 2026-12-22, "The Void Nexus's voidlings"): when and where a
 * Devour raises them, how they climb, what takes them off the player, and their end with the boss. What a voidling is and
 * does on any floor is `CataclysmVoidlingTests.cpp`'s.
 *
 * WHAT THESE CANNOT SAY. Nothing walks here, so whether one reaches the player from a seal is for a run of the game, and
 * whether its climb is seen in time on the black floor is for a picture and for a person playing it.
 */
namespace CataclysmVoidNexusVoidlingsTest
{
	using FNexus = ACataclysmVoidNexusCharacter;
	using CataclysmVoidNexusTest::FNexusFight;
	using CataclysmVoidNexusTest::GiveTheRoomADungeon;
	using CataclysmVoidNexusTest::KillTheNexus;
	using CataclysmVoidNexusTest::PassUntil;
	using CataclysmVoidNexusTest::StandTheNexus;
	using CataclysmVoidNexusTest::WoundTo;

	void PutThePlayerOnSeal(const FNexusFight& Fight, int32 Which)
	{
		Fight.PutThePlayer(ACataclysmDungeonFloor::NexusSealBearingDegrees(Which),
						   ACataclysmDungeonFloor::NexusSealFromMiddleCm);
	}

	void Beat(ACataclysmDungeonGameMode* Mode)
	{
		Mode->Tick(ACataclysmDungeonGameMode::SecondsBetweenWaveChecks);
	}

	/** The seals whose very middle a standing voidling is over or under, in order, as "012"; "?" for one at no seal. */
	FString SealsWithOne(const FNexusFight& Fight, const ACataclysmDungeonGameMode* Mode)
	{
		TArray<FString> At;
		for (const ACataclysmEnemyCharacter* Voidling : Mode->VoidlingsNow())
		{
			const ACataclysmNexusSeal* Seal = ACataclysmNexusSeal::Under(Fight.Room.World, Voidling->GetActorLocation());
			const bool bAtItsMiddle =
				Seal && FVector::Dist2D(Seal->GetActorLocation(), Voidling->GetActorLocation()) <= 1.0;
			At.Add(bAtItsMiddle ? FString::FromInt(Seal->Which()) : FString(TEXT("?")));
		}
		At.Sort();
		return FString::Join(At, TEXT(""));
	}

	void TakeThemAway(ACataclysmDungeonGameMode* Mode)
	{
		for (ACataclysmEnemyCharacter* Voidling : Mode->VoidlingsNow())
		{
			Voidling->Destroy();
		}
	}
}

/**
 * Above 60% of its health a Devour raises none. Below it, each raises one out of the middle of every dark seal, the one it
 * has just put out among them: two at the second, and three at the third and at the fourth, when the first seal is lit
 * again. Each is 1.8 m down, does nothing hostile and pays nothing; the one that comes up under the player does not cling
 * while it climbs. After 1.5 seconds it stands on the floor, and on the next beat it clings.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusRaisesVoidlingsTest,
	"Cataclysm.VoidNexusVoidlings.BelowSixtyPercentEachDevourRaisesOneOutOfEveryDarkSeal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusRaisesVoidlingsTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusVoidlingsTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	ACataclysmDungeonGameMode* Mode = Boss ? GiveTheRoomADungeon(*this, Fight) : nullptr;
	if (!Mode)
	{
		return false;
	}
	WoundTo(Boss, 0.61f);
	PutThePlayerOnSeal(Fight, 0);
	PassUntil(Fight, Boss, 30.05f);
	TestEqual(TEXT("set-up: the first Devour has hit"), Boss->DevoursLanded, 1);
	TestEqual(TEXT("**above 60% of its health it raises none**"), SealsWithOne(Fight, Mode), FString());

	WoundTo(Boss, 0.599f);
	PutThePlayerOnSeal(Fight, 1);
	PassUntil(Fight, Boss, 59.9f);
	TestEqual(TEXT("**nor does the roar at 60%, before the next Devour**"), SealsWithOne(Fight, Mode), FString());
	PassUntil(Fight, Boss, 60.05f);
	TestEqual(TEXT("**the second raises one out of each of the two dark seals**"), SealsWithOne(Fight, Mode),
			  FString(TEXT("01")));

	const TArray<ACataclysmEnemyCharacter*> Two = Mode->VoidlingsNow();
	const double Ground = Fight.Room.Floor->GetActorLocation().Z;
	for (const ACataclysmEnemyCharacter* One : Two)
	{
		const double Stands = Ground + One->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		TestTrue(TEXT("**it climbs**"), One->IsClimbing() && One->TakesNoHostileAction());
		TestEqual(TEXT("**from 1.8 m under where it will stand**"), One->GetActorLocation().Z, Stands - 180.0, 3.0);
		TestFalse(TEXT("**and pays nothing**"), One->PaysForItsDeath());
	}
	Beat(Mode);
	TestEqual(TEXT("**the one under the player does not cling while it climbs**"), Mode->VoidParasiteStacksHeld(), 0);
	for (ACataclysmEnemyCharacter* One : Two)
	{
		One->Tick(1.0f);
		TestTrue(TEXT("**after a second it still climbs**"), One->IsClimbing());
		One->Tick(0.5f);
		TestFalse(TEXT("**after one and a half it stands**"), One->IsClimbing());
		TestEqual(TEXT("**on the floor**"), One->GetActorLocation().Z,
				  Ground + One->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), 3.0);
	}
	Beat(Mode);
	TestEqual(TEXT("**and then it clings**"), Mode->VoidParasiteStacksHeld(), 1);
	TestEqual(TEXT("**and the other stands on its seal**"), SealsWithOne(Fight, Mode), FString(TEXT("0")));

	TakeThemAway(Mode);
	PutThePlayerOnSeal(Fight, 2);
	PassUntil(Fight, Boss, 90.05f);
	TestEqual(TEXT("**the third raises three**"), SealsWithOne(Fight, Mode), FString(TEXT("012")));
	TakeThemAway(Mode);
	PutThePlayerOnSeal(Fight, 3);
	PassUntil(Fight, Boss, 120.05f);
	TestEqual(TEXT("**and so does the fourth, and none out of the seal that is lit again**"), SealsWithOne(Fight, Mode),
			  FString(TEXT("123")));
	return true;
}

/**
 * Voidlings that cling stay on a player who stands on no seal and on a dark one, and come off as soon as the player stands
 * on a lit one. None springs at a player on a lit one. The panel says so in this room: "a lit seal takes them off".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusSealTakesThemOffTest,
	"Cataclysm.VoidNexusVoidlings.ALitSealTakesThemOffThePlayerAndADarkOneDoesNot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusSealTakesThemOffTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusVoidlingsTest;

	FNexusFight Fight(*this);
	FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
	ACataclysmDungeonGameMode* Mode = Boss ? GiveTheRoomADungeon(*this, Fight) : nullptr;
	if (!Mode)
	{
		return false;
	}
	PutThePlayerOnSeal(Fight, 0);
	PassUntil(Fight, Boss, 30.05f);

	Fight.PutThePlayer(36.0, 800.0);
	for (const double Beside : {-100.0, 100.0})
	{
		if (ACataclysmEnemyCharacter* One = Mode->RaiseAVoidling(Fight.Player->GetActorLocation()))
		{
			One->SetActorLocation(Fight.Player->GetActorLocation() + FVector(Beside, 0.0, 0.0));
		}
	}
	Beat(Mode);
	TestEqual(TEXT("set-up: two cling"), Mode->VoidParasiteStacksHeld(), 2);
	TestEqual(TEXT("**the panel says that a lit seal takes them off**"),
			  Mode->LiveCountsForTheFloor().FindRef(FName(UCataclysmFloorModifierPanelLayout::VoidlingsKey)),
			  FString(TEXT("2 of 5: 12% less damage, resistances and movement speed; a lit seal takes them off")));
	Fight.Pass(Boss, 0.05f);
	TestEqual(TEXT("**on no seal they stay**"), Mode->VoidParasiteStacksHeld(), 2);
	PutThePlayerOnSeal(Fight, 0);
	Fight.Pass(Boss, 0.05f);
	TestEqual(TEXT("**on a dark one too**"), Mode->VoidParasiteStacksHeld(), 2);
	PutThePlayerOnSeal(Fight, 1);
	Fight.Pass(Boss, 0.05f);
	TestEqual(TEXT("**on a lit one they come off**"), Mode->VoidParasiteStacksHeld(), 0);

	ACataclysmEnemyCharacter* Beside = Mode->RaiseAVoidling(Fight.Player->GetActorLocation());
	if (!TestNotNull(TEXT("set-up: one more"), Beside))
	{
		return false;
	}
	Beside->SetActorLocation(Fight.Player->GetActorLocation() + FVector(100.0, 0.0, 0.0));
	Beat(Mode);
	TestTrue(TEXT("**beside a player on a lit seal it stays on the floor**"),
			 IsValid(Beside) && Mode->VoidParasiteStacksHeld() == 0);
	return true;
}

/**
 * The Nexus dies with one voidling clinging and others standing: those die where they stand and the one comes off, and the
 * same when a Devour's own hit is answered by the blow that kills it. CONTROL: until it dies they stand and cling.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNexusVoidlingsEndTest,
	"Cataclysm.VoidNexusVoidlings.WhenItDiesTheyDieWithItAndNoneClingsAnyMore",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmNexusVoidlingsEndTest::RunTest(const FString&)
{
	using namespace CataclysmVoidNexusVoidlingsTest;

	for (const bool bByItsOwnDevour : {false, true})
	{
		bool bAnswered = false;
		int32 StoodAtTheAnswer = 0;
		FNexusFight Fight(*this);
		FNexus* Boss = StandTheNexus(*this, Fight, /*bWithItsBrain=*/false);
		ACataclysmDungeonGameMode* Mode = Boss ? GiveTheRoomADungeon(*this, Fight) : nullptr;
		UCataclysmCombatEvents* Events = Mode ? UCataclysmCombatEvents::In(Fight.Room.World) : nullptr;
		if (!TestNotNull(TEXT("set-up: the world's combat events"), Events))
		{
			return false;
		}
		PutThePlayerOnSeal(Fight, 0);
		PassUntil(Fight, Boss, 30.05f);
		WoundTo(Boss, 0.599f);
		Fight.PutThePlayer(36.0, 800.0);
		if (ACataclysmEnemyCharacter* One = Mode->RaiseAVoidling(Fight.Player->GetActorLocation()))
		{
			One->SetActorLocation(Fight.Player->GetActorLocation() + FVector(100.0, 0.0, 0.0));
		}
		Beat(Mode);
		TestEqual(TEXT("set-up: one clings"), Mode->VoidParasiteStacksHeld(), 1);
		// AGAIN, because the stacks' loss writes the player's stats anew, and the Devour below hits the player.
		Fight.GiveThePlayerHealth();
		if (bByItsOwnDevour)
		{
			// ONCE, AND SAID BEFORE THE BLOW: the answer is a hit too, and is heard here while the Nexus still lives.
			Events->OnHit.AddLambda([&Fight, &bAnswered, &StoodAtTheAnswer, Mode, Boss](const FCataclysmHitNotice&)
									{
										if (!bAnswered)
										{
											bAnswered = true;
											StoodAtTheAnswer = Mode->VoidlingsNow().Num();
											KillTheNexus(Fight.Player, Boss);
										}
									});
		}
		PassUntil(Fight, Boss, 59.9f);
		TestTrue(TEXT("CONTROL: until its Devour hits it stands, and the one clings"),
				 !UCataclysmSkillEffects::IsDead(Boss) && Mode->VoidParasiteStacksHeld() == 1);
		Fight.Pass(Boss, 0.15f);
		if (!bByItsOwnDevour)
		{
			TestEqual(TEXT("CONTROL: while it lives its two stand"), Mode->VoidlingsNow().Num(), 2);
			KillTheNexus(Fight.Player, Boss);
		}
		TestTrue(TEXT("set-up: it is dead"), UCataclysmSkillEffects::IsDead(Boss));

		int32 Fallen = 0;
		int32 Standing = 0;
		for (TActorIterator<ACataclysmVoidlingCharacter> It(Fight.Room.World); It; ++It)
		{
			if (IsValid(*It))
			{
				++(UCataclysmSkillEffects::IsDead(*It) ? Fallen : Standing);
			}
		}
		if (bByItsOwnDevour)
		{
			// THE BODIES ARE GONE BY NOW: the fight went on for some steps after this death. So those that stood are counted.
			TestEqual(TEXT("CONTROL: two stood when its own Devour was answered"), StoodAtTheAnswer, 2);
		}
		else
		{
			TestEqual(TEXT("**its two voidlings died with it**"), Fallen, 2);
		}
		TestEqual(TEXT("**none stands**"), Standing, 0);
		TestEqual(TEXT("**and none clings**"), Mode->VoidParasiteStacksHeld(), 0);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
