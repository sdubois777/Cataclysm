// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SceneComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Falling projectiles, part 3b: the attacks whose points used to be chosen as they landed choose them
 * `ACataclysmProjectile::SecondsToFall` ahead, so a shot is seen falling onto each. The approved plan of 2026-12-14
 * (docs/DECISIONS.md). Hallowed Groundfall's comets and Wings of the Host's orbs are held beside those rules' other
 * tests, in `CataclysmDungeonModifierEffectsTests.cpp`, whose floor helpers they use.
 */
namespace CataclysmFallingLeadTest
{
	constexpr float Metre = 100.0f;
	constexpr float LaneApart = 60.0f * Metre;
	constexpr float Frame = 1.0f / 60.0f;

	/** Artillery Barrage's cell and tags, as `game/Data/WeaponSkills.csv` holds them for `War_Crossbow_Ultimate`. */
	constexpr const TCHAR* BarrageCell = TEXT(
		"Range=14; Radius=1.5; Speed=0; CastDelay=1; Count=18; Duration=3; Interval=0.166; ScatterRadius=6; "
		"LeavesTrapWhereItLands=1; TrapBlastRadius=3; ArmingSeconds=0");
	constexpr const TCHAR* BarrageTags = TEXT("Item.Weapon.Crossbow, Element.War, Type.Projectile, Type.AOE.PointBlank, "
											  "Stat.Offense.Global, Type.Trap, Type.Ranged, Slot.Ultimate");

	/** A player character with its player state, mana to spare and 100 attack damage: the rig the Barrage's mines need. */
	struct FLeadPlayer
	{
		FLeadPlayer(UWorld* World, const FVector& Home)
		{
			ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(Home, FRotator::ZeroRotator);
			if (!State || !Character)
			{
				return;
			}
			Character->SetPlayerState(State);
			Character->OnRep_PlayerState();
			AbilitySystem = State->GetCataclysmAbilitySystemComponent();
			if (!AbilitySystem)
			{
				return;
			}
			Actor = Character;
			AbilitySystem->SetStatInputs({});
			AbilitySystem->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 10000.0f);
			AbilitySystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 10000.0f);
		}

		bool IsUsable() const { return Actor && AbilitySystem; }

		/** The Barrage reading `Cell`, in the Ultimate slot, costing no Fervour, or null. */
		UCataclysmProjectileSkill* GrantBarrage(const TCHAR* Cell) const
		{
			const FGameplayAbilitySpecHandle Handle = AbilitySystem->GiveAbilityInSlot(
				UCataclysmProjectileSkill::StaticClass(), ECataclysmAbilitySlot::Ultimate, /*Level=*/1, Actor);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmProjectileSkill* Granted = Spec ? Cast<UCataclysmProjectileSkill>(Spec->GetPrimaryInstance()) : nullptr;
			if (Granted)
			{
				Granted->SkillName = TEXT("Artillery Barrage");
				Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
				Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(BarrageTags);
				Granted->DamagePercentOverride = 100.0f;
				Granted->FervourCostOverride = 0.0f;
			}
			return Granted;
		}

		bool Use(UGameplayAbility* Skill) const
		{
			return Skill && AbilitySystem->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle(),
															  /*bAllowRemoteActivation=*/false);
		}

		AActor* Actor = nullptr;
		UCataclysmAbilitySystemComponent* AbilitySystem = nullptr;
	};

	/** A point to aim at that nothing strikes: an actor with no collision. */
	AActor* LeadMarkAt(UWorld* World, const FVector& Where)
	{
		AActor* Mark = World->SpawnActor<AActor>(Where, FRotator::ZeroRotator);
		check(Mark);
		USceneComponent* Root = NewObject<USceneComponent>(Mark);
		Mark->SetRootComponent(Root);
		Root->RegisterComponent();
		Mark->SetActorLocation(Where);
		return Mark;
	}

	/** Tick the whole world one frame, `GFrameCounter` first. */
	void LeadTick(UWorld* World)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, Frame);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFallingLeadBarrageTest,
	"Cataclysm.FallingLead.ArtilleryBarragesBoltsAreSeenFallingOntoPointsChosenAheadAndEachThrowLandsOnItsOwn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Artillery Barrage's own cell, used aimed 10 m out. EACH THROW'S POINT IS CHOSEN 0.75 s BEFORE IT, with a bolt
 * dropped onto it falling that long: the first chosen 0.75 s before the first throw (within two frames), 18 chosen and
 * 18 bolts for 18 throws, and every one of the 18 mines laid on a point chosen ahead. A USE CANCELLED BEFORE ITS FIRST
 * THROW TAKES ITS FALLING BOLTS AWAY and lays nothing. THE CONTROL: the same cell with no `ScatterRadius`, a rack that
 * throws at no marked area, chooses nothing ahead and drops no bolt.
 */
bool FCataclysmFallingLeadBarrageTest::RunTest(const FString&)
{
	using namespace CataclysmFallingLeadTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FString Unscattered(BarrageCell);
	Unscattered.ReplaceInline(TEXT("ScatterRadius=6; "), TEXT(""));
	const FLeadPlayer User(World, FVector::ZeroVector);
	const FLeadPlayer Cancelled(World, FVector(0.0f, LaneApart, 0.0f));
	const FLeadPlayer Plain(World, FVector(0.0f, 2.0f * LaneApart, 0.0f));
	if (!TestTrue(TEXT("set-up: three players"), User.IsUsable() && Cancelled.IsUsable() && Plain.IsUsable()))
	{
		return false;
	}
	UCataclysmProjectileSkill* Barrage = User.GrantBarrage(BarrageCell);
	UCataclysmProjectileSkill* CancelledBarrage = Cancelled.GrantBarrage(BarrageCell);
	UCataclysmProjectileSkill* PlainRack = Plain.GrantBarrage(*Unscattered);
	if (!TestTrue(TEXT("set-up: three racks granted"), Barrage && CancelledBarrage && PlainRack))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the control's cell states no scatter"), PlainRack->Params.ScatterRadiusCm <= 0.0f);
	Barrage->ClickedTarget = LeadMarkAt(World, FVector(10.0f * Metre, 0.0f, 0.0f));
	CancelledBarrage->ClickedTarget = LeadMarkAt(World, FVector(10.0f * Metre, LaneApart, 0.0f));
	PlainRack->ClickedTarget = LeadMarkAt(World, FVector(10.0f * Metre, 2.0f * LaneApart, 0.0f));
	if (!TestTrue(TEXT("set-up: all three used"),
				  User.Use(Barrage) && Cancelled.Use(CancelledBarrage) && Plain.Use(PlainRack)))
	{
		return false;
	}

	double FirstChosenAt = -1.0;
	double FirstThrownAt = -1.0;
	float FirstFall = -1.0f;
	bool bFirstOnlySeen = false;
	int32 LeadCountSeen = INDEX_NONE;
	int32 MostChosen = 0;
	int32 MostBolts = 0;
	TArray<TArray<FVector>> Chosen;
	int32 PlainMostBolts = 0;
	int32 PlainLeadCount = INDEX_NONE;
	bool bCancelledYet = false;
	TArray<TWeakObjectPtr<ACataclysmProjectile>> CancelledBolts;
	int32 CancelledChosen = 0;
	int32 CancelledThrows = INDEX_NONE;
	int32 CancelledFalling = 0;
	int32 CancelledLeft = INDEX_NONE;
	for (int32 Tick = 0; Tick < 8 * 60; ++Tick)
	{
		LeadTick(World);
		const double Now = World->GetTimeSeconds();
		if (Barrage->IsActive())
		{
			if (FirstChosenAt < 0.0 && Barrage->ThrowsChosen > 0 && Barrage->LeadBolts.Num() > 0)
			{
				FirstChosenAt = Now;
				if (const ACataclysmProjectile* Bolt = Barrage->LeadBolts[0].Get())
				{
					FirstFall = Bolt->FlightSeconds;
					bFirstOnlySeen = Bolt->IsOnlySeen();
				}
			}
			if (FirstThrownAt < 0.0 && Barrage->ThrowsMade > 0)
			{
				FirstThrownAt = Now;
			}
			LeadCountSeen = Barrage->LeadCount != INDEX_NONE ? Barrage->LeadCount : LeadCountSeen;
			MostChosen = FMath::Max(MostChosen, Barrage->ThrowsChosen);
			MostBolts = FMath::Max(MostBolts, Barrage->LeadBolts.Num());
			if (Barrage->ChosenPoints.Num() > Chosen.Num())
			{
				Chosen = Barrage->ChosenPoints;
			}
		}
		if (PlainRack->IsActive())
		{
			PlainMostBolts = FMath::Max(PlainMostBolts, PlainRack->LeadBolts.Num());
			PlainLeadCount = PlainRack->LeadCount != INDEX_NONE ? PlainRack->LeadCount : PlainLeadCount;
		}
		if (!bCancelledYet && CancelledBarrage->IsActive() && CancelledBarrage->ThrowsChosen > 0)
		{
			bCancelledYet = true;
			CancelledBolts = CancelledBarrage->LeadBolts;
			CancelledChosen = CancelledBarrage->ThrowsChosen;
			CancelledThrows = CancelledBarrage->ThrowsMade;
			// Read at the cancel and not after the loop: a bolt lands and goes within 0.75 s whether or not the cancel
			// takes it away, so a count taken seconds later is nought either way.
			for (const TWeakObjectPtr<ACataclysmProjectile>& Bolt : CancelledBolts)
			{
				const ACataclysmProjectile* Falling = Bolt.Get();
				CancelledFalling += Falling && !Falling->bFinished && !Falling->IsActorBeingDestroyed() ? 1 : 0;
			}
			Cancelled.AbilitySystem->CancelAbilityHandle(CancelledBarrage->GetCurrentAbilitySpecHandle());
			CancelledLeft = 0;
			for (const TWeakObjectPtr<ACataclysmProjectile>& Bolt : CancelledBolts)
			{
				const ACataclysmProjectile* Still = Bolt.Get();
				CancelledLeft += Still && !Still->IsActorBeingDestroyed() ? 1 : 0;
			}
		}
	}

	TestEqual(TEXT("THE BARRAGE CHOSE AHEAD ITS 18 THROWS: the count read for the use"), LeadCountSeen, 18);
	TestEqual(TEXT("and chose all 18"), MostChosen, 18);
	TestEqual(TEXT("A BOLT FELL ONTO EACH: 18"), MostBolts, 18);
	TestEqual(TEXT("and it threw its 18"), Barrage->ThrowsMade, 18);
	if (!TestTrue(TEXT("set-up: a choice and a throw were seen"), FirstChosenAt >= 0.0 && FirstThrownAt >= 0.0))
	{
		return false;
	}
	const double Lead = FirstThrownAt - FirstChosenAt;
	TestTrue(*FString::Printf(TEXT("THE FIRST WAS CHOSEN 0.75 s BEFORE ITS THROW, within two frames: %.3f s"), Lead),
			 FMath::Abs(Lead - ACataclysmProjectile::SecondsToFall) <= 2.0 * Frame + 1.0e-3);
	TestTrue(*FString::Printf(TEXT("ITS BOLT FALLS FOR THAT LONG, within a frame: %.3f s"), FirstFall),
			 FMath::Abs(FirstFall - ACataclysmProjectile::SecondsToFall) <= Frame + 1.0e-3f);
	TestTrue(TEXT("and is only seen"), bFirstOnlySeen);

	// EVERY MINE ON A POINT CHOSEN AHEAD: each throw lands where its bolt was seen falling.
	TArray<FVector> Points;
	for (const TArray<FVector>& Throw : Chosen)
	{
		Points.Append(Throw);
	}
	TestEqual(TEXT("18 points were chosen, one a throw"), Points.Num(), 18);
	int32 Mines = 0;
	int32 OnAChosenPoint = 0;
	for (TActorIterator<ACataclysmMinion> It(World); It; ++It)
	{
		if (!IsValid(*It) || FVector::Dist2D(It->GetActorLocation(), FVector::ZeroVector) > 20.0f * Metre)
		{
			continue;
		}
		++Mines;
		for (const FVector& Point : Points)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Point) < 1.0f)
			{
				++OnAChosenPoint;
				break;
			}
		}
	}
	TestEqual(TEXT("the Barrage laid its 18 mines"), Mines, 18);
	TestEqual(TEXT("EACH ON A POINT CHOSEN AHEAD"), OnAChosenPoint, 18);

	// CANCELLED BEFORE ITS FIRST THROW.
	if (TestTrue(TEXT("set-up: the second Barrage was cancelled with a bolt falling"), bCancelledYet))
	{
		TestEqual(TEXT("set-up: before its first throw"), CancelledThrows, 0);
		TestTrue(TEXT("set-up: with a throw chosen"), CancelledChosen > 0 && CancelledBolts.Num() > 0);
		TestEqual(TEXT("set-up: every bolt it dropped was still falling at the cancel"), CancelledFalling,
				  CancelledBolts.Num());
		TestEqual(TEXT("A CANCELLED USE TAKES ITS FALLING BOLTS AWAY, at the cancel"), CancelledLeft, 0);
		TestEqual(TEXT("and laid nothing"), CancelledBarrage->TrapsLeftThisUse, 0);
		TestEqual(TEXT("and chooses nothing now"), CancelledBarrage->ChosenPoints.Num(), 0);
	}

	TestEqual(TEXT("CONTROL: a rack at no marked area chooses nothing ahead"), PlainLeadCount, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("control: and drops no bolt"), PlainMostBolts, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmFallingLeadOrbMarksTest,
	"Cataclysm.FallingLead.WingsOfTheHostDropsAtMostTwelveOrbsSpreadEvenlyAlongItsMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Which marks of a flyover get a falling orb: every mark up to 12, and of more, 12 spread evenly along the line, mark
 * floor((j + 0.5) x N / 12). Thirty marks give 1, 3, 6, 8, 11, 13, 16, 18, 21, 23, 26, 28. None gives none.
 */
bool FCataclysmFallingLeadOrbMarksTest::RunTest(const FString&)
{
	TestEqual(TEXT("the most is 12"), UCataclysmDungeonModifierEffects::WingsOfTheHostMostFallingOrbs, 12);
	TestEqual(TEXT("no marks, no orbs"), ACataclysmDungeonGameMode::WingsOfTheHostOrbMarks(0).Num(), 0);
	const auto Says = [](const TArray<int32>& Marks)
	{
		return FString::JoinBy(Marks, TEXT(", "), [](int32 Mark) { return FString::FromInt(Mark); });
	};
	TestEqual(TEXT("FIVE MARKS: EVERY ONE"), Says(ACataclysmDungeonGameMode::WingsOfTheHostOrbMarks(5)),
			  FString(TEXT("0, 1, 2, 3, 4")));
	TestEqual(TEXT("twelve marks: every one"), Says(ACataclysmDungeonGameMode::WingsOfTheHostOrbMarks(12)),
			  FString(TEXT("0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11")));
	TestEqual(TEXT("THIRTY MARKS: TWELVE, SPREAD EVENLY"), Says(ACataclysmDungeonGameMode::WingsOfTheHostOrbMarks(30)),
			  FString(TEXT("1, 3, 6, 8, 11, 13, 16, 18, 21, 23, 26, 28")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
