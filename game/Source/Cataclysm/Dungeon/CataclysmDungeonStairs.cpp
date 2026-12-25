// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmDungeonStairs.h"

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* ACataclysmDungeonStairs::StepMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
const TCHAR* ACataclysmDungeonStairs::LookMeshPath = TEXT("/Game/Models/Dungeon/SM_Dungeon_stairs.SM_Dungeon_stairs");
const TCHAR* ACataclysmDungeonStairs::GrateMeshPath = TEXT("/Game/Models/Dungeon/SM_Dungeon_stairs_grate.SM_Dungeon_stairs_grate");
const TCHAR* ACataclysmDungeonStairs::GrateDustPath = TEXT("/Game/Effects/Systems/Skills/NS_Settle_Demonic.NS_Settle_Demonic");

namespace
{
	/**
	 * The engine's unit cube is 100 cm on a side, so a scale of one is a metre.
	 *
	 * NAMED FOR THIS FILE. Unreal merges a module's `.cpp` files into one
	 * translation unit, so two files defining the same helper in an anonymous
	 * namespace collide -- and only once both are committed.
	 * `tools/tests/test_no_two_files_share_an_anonymous_helper.py` holds it.
	 */
	constexpr float DungeonStairsUnitCubeSizeCm = 100.0f;

	/** `NS_Settle_Demonic`'s dust covers a circle this wide at scale one; the grate's covers a metre. */
	constexpr float DungeonStairsDustRadiusCm = 500.0f;
	constexpr float DungeonStairsGrateDustCm = 100.0f;
}

ACataclysmDungeonStairs::ACataclysmDungeonStairs()
{
	// NOTHING TO TICK. It looks for the player on a timer instead, a quarter of a
	// second apart, which is four looks a second rather than sixty or more. It ticks only while its blocks come up from
	// under what lay on them, and while its grate falls.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Steps = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Steps"));
	Steps->SetupAttachment(Root);

	// MOVABLE, FOR THE REASON THE DUNGEON FLOOR NEXT DOOR RECORDS AT LENGTH. A
	// static component's transform does not follow its actor, so a marker built
	// once and then moved to the next floor's exit would leave its blocks behind
	// at the last one while `GetActorLocation` reported the new position.
	Steps->SetMobility(EComponentMobility::Movable);

	// SOLID, SO IT READS AS SOMETHING RATHER THAN AS A DECAL. The steps are 20 cm
	// each, which is well under the 45 cm a character can step over, so the
	// player walks onto it.
	Steps->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Steps->SetCollisionProfileName(TEXT("BlockAll"));

	// AND DELIBERATELY INVISIBLE TO NAVIGATION, which is the opposite of what the
	// dungeon floor does and is a decision rather than the default being left
	// alone.
	//
	// THE FLOOR'S NAVIGATION MESH IS MEASURED BY TESTS AND THIS MUST NOT MOVE IT.
	// `Cataclysm.DungeonFloor.AGeneratedFloorGetsANavigationMeshOverIt` and the
	// tests beside it check what can be walked on against the floor plan. A 60 cm
	// obstacle appearing on one cell would carve a hole in that mesh, on a
	// different cell of every floor, and the exit is the one cell the player has
	// to be able to reach. A 20 cm step is inside what a navigation agent steps
	// over anyway, so leaving it out of the mesh costs nothing.
	Steps->SetCanEverAffectNavigation(false);

	// `ConstructorHelpers::FObjectFinder` RATHER THAN `LoadObject`, the same as
	// the dungeon floor and for the reason recorded there: a raw load while the
	// class default object is being created can assert.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StepMesh(StepMeshPath);
	if (StepMesh.Succeeded())
	{
		Steps->SetStaticMesh(StepMesh.Object);
	}

	// WHAT IS SEEN collides with nothing and is in no navigation mesh: the blocks above are what is walked on.
	const auto Seen = [this](const TCHAR* Name, USceneComponent* On, const TCHAR* ModelPath)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(On);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetVisibility(false);
		const ConstructorHelpers::FObjectFinder<UStaticMesh> Model(ModelPath);
		if (Model.Succeeded())
		{
			Part->SetStaticMesh(Model.Object);
		}
		return Part;
	};
	Look = Seen(TEXT("Look"), Root, LookMeshPath);
	Look->SetRelativeRotation(FRotator(0.0f, LookYaw, 0.0f));
	Grate = Seen(TEXT("Grate"), Look, GrateMeshPath);
}

void ACataclysmDungeonStairs::BuildSteps()
{
	if (!Steps)
	{
		return;
	}

	// CLEARED FIRST, so that placing the marker twice does not draw two markers
	// on top of each other. `ACataclysmDungeonFloor::Build` says the same about
	// rebuilding being the ordinary case rather than an edge one.
	Steps->ClearInstances();

	for (int32 Tier = 0; Tier < TierCount; ++Tier)
	{
		Steps->AddInstance(StepAt(Tier));
	}

	PlaceTheSteps();
}

FTransform ACataclysmDungeonStairs::StepAt(int32 Tier) const
{
	// THE OUTERMOST STEP IS THE WIDEST AND THE LOWEST. Each one inside it is
	// a step narrower and a step taller, so from above the marker reads as
	// squares inside squares and from the side as steps.
	const float Width = WidestTierCm - Tier * TierNarrowingCm;
	const float Height = HeightOfStep(Tier);

	// THE BLOCK'S MIDDLE SITS AT HALF ITS HEIGHT, so its underside rests on
	// the walking surface and its top is `Height` above it. The engine's cube
	// has its origin at its own middle.
	FTransform Where;
	Where.SetScale3D(FVector(Width / DungeonStairsUnitCubeSizeCm,
							 Width / DungeonStairsUnitCubeSizeCm,
							 Height / DungeonStairsUnitCubeSizeCm));
	Where.SetLocation(FVector(0.0f, 0.0f, Height * 0.5f));
	return Where;
}

float ACataclysmDungeonStairs::HeightOfStep(int32 Tier) const
{
	const float Own = (Tier + 1) * TierRiseCm;
	return AreDown() ? FMath::Lerp(FMath::Min(Own, LidCm), Own, FMath::SmoothStep(0.0f, 1.0f, Up)) : Own;
}

void ACataclysmDungeonStairs::PlaceTheSteps()
{
	if (!Steps)
	{
		return;
	}
	for (int32 Tier = 0; Tier < StepBlockCount(); ++Tier)
	{
		Steps->UpdateInstanceTransform(Tier, StepAt(Tier), /*bWorldSpace=*/false, /*bMarkRenderStateDirty=*/true,
									   /*bTeleport=*/true);
	}

	// THE MODEL COMES UP AS THE BLOCKS DO, and is pressed flat rather than sunk: sunk, the dungeon's floor would be seen in its opening.
	const bool bSeen = !AreDown() || Up > 0.0f;
	const bool bModel = Look->GetStaticMesh() != nullptr;
	Steps->SetVisibility(bSeen && !bModel);
	Look->SetVisibility(bSeen && bModel);
	Look->SetRelativeScale3D(FVector(1.0f, 1.0f, HeightOfStep(TierCount - 1) / (TierCount * TierRiseCm)));
	Grate->SetVisibility(bSeen && AreBarred());
	// FASTER AND FASTER. Its far end is at its own -Y.
	const float Fell = FMath::Square(GrateFallen);
	Grate->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GrateFallsCm * Fell), FRotator(0.0f, 0.0f, -GrateTipsDegrees * Fell));
}

bool ACataclysmDungeonStairs::AreSeen() const
{
	return (Look && Look->GetVisibleFlag() && Look->GetStaticMesh()) || (Steps && Steps->GetVisibleFlag());
}

bool ACataclysmDungeonStairs::GrateIsSeen() const
{
	return Grate && Grate->GetVisibleFlag() && Grate->GetStaticMesh();
}

void ACataclysmDungeonStairs::Bar()
{
	if (GrateFallen > 0.0f || bGrateFalls)
	{
		GrateFallen = 0.0f;
		bGrateFalls = false;
		FCataclysmReadyAssets::LoadAhead({FString(GrateDustPath)}, /*bWait=*/false);
		SetActorTickEnabled(bRises);
		PlaceTheSteps();
	}
}

void ACataclysmDungeonStairs::Unbar(bool bAtOnce)
{
	if (!AreBarred() || (bGrateFalls && !bAtOnce))
	{
		return;
	}
	bGrateFalls = !bAtOnce;
	if (bAtOnce)
	{
		GrateFallen = 1.0f;
	}
	SetActorTickEnabled(bRises || bGrateFalls);
	PlaceTheSteps();
}

void ACataclysmDungeonStairs::LieUnder(float TopCm)
{
	if (LidCm == TopCm && !bRises)
	{
		return;
	}
	LidCm = TopCm;
	Up = 0.0f;
	bRises = false;
	SetActorTickEnabled(bGrateFalls);
	PlaceTheSteps();
}

void ACataclysmDungeonStairs::Rise(float AfterSeconds, bool bAtOnce)
{
	if (!AreDown() || (bRises && !bAtOnce))
	{
		return;
	}
	RisesAfterSeconds = AfterSeconds;
	bRises = true;
	SetActorTickEnabled(true);
	if (bAtOnce)
	{
		AdvanceSteps(AfterSeconds + RisesInSeconds);
	}
}

void ACataclysmDungeonStairs::AdvanceSteps(float Seconds)
{
	if (!bRises && !bGrateFalls)
	{
		return;
	}
	if (bRises)
	{
		const float Over = Seconds - RisesAfterSeconds;
		RisesAfterSeconds = FMath::Max(0.0f, RisesAfterSeconds - Seconds);
		Up = FMath::Min(1.0f, Up + FMath::Max(0.0f, Over) / RisesInSeconds);
		if (Up >= 1.0f)
		{
			LidCm = 0.0f;
			bRises = false;
			bWaitsForItsLid = false;
		}
	}
	if (bGrateFalls)
	{
		const bool bWasSeen = GrateIsSeen();
		GrateFallen = FMath::Min(1.0f, GrateFallen + Seconds / GrateFallsInSeconds);
		if (GrateFallen >= 1.0f)
		{
			bGrateFalls = false;
			if (bWasSeen && !IsHidden())
			{
				RaiseTheGratesDust();
			}
		}
	}
	SetActorTickEnabled(bRises || bGrateFalls);
	PlaceTheSteps();
}

void ACataclysmDungeonStairs::RaiseTheGratesDust() const
{
	UNiagaraSystem* System = FCataclysmReadyAssets::Get<UNiagaraSystem>(GrateDustPath);
	UNiagaraComponent* Dust = System ? UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		GetWorld(), System, GetActorLocation() + FVector(0.0f, 0.0f, TierCount * TierRiseCm), FRotator::ZeroRotator,
		FVector(DungeonStairsGrateDustCm / DungeonStairsDustRadiusCm), /*bAutoDestroy=*/true, /*bAutoActivate=*/false) : nullptr;
	if (Dust)
	{
		Dust->SetVariableFloat(TEXT("Floor"), 0.0f);
		Dust->Activate(/*bReset=*/true);
	}
}

void ACataclysmDungeonStairs::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AdvanceSteps(DeltaSeconds);
}

void ACataclysmDungeonStairs::PlaceAt(const FVector& Where)
{
	SetActorLocation(Where);

	// NOTHING LIES ON THEM AT A NEW PLACE until a rule of that floor lays it there.
	Rise(0.0f, /*bAtOnce=*/true);
	Unbar(/*bAtOnce=*/true);
	bWaitsForItsLid = false;

	if (StepBlockCount() != TierCount)
	{
		BuildSteps();
	}
}

int32 ACataclysmDungeonStairs::StepBlockCount() const
{
	return Steps ? Steps->GetInstanceCount() : 0;
}

bool ACataclysmDungeonStairs::IsWithinReach(const FVector& Where) const
{
	// FLAT, IGNORING HEIGHT. The marker is a platform the player may be standing
	// on top of, so a distance that counted height would ask the player to be at
	// the marker's own height as well as its position.
	return FVector::Dist2D(Where, GetActorLocation()) <= ReachCm;
}

bool ACataclysmDungeonStairs::ArriveAt(const FVector& Where)
{
	if (!IsWithinReach(Where))
	{
		return false;
	}

	// STOPPED BEFORE THE BROADCAST AND NOT AFTER IT. What is bound to this
	// rebuilds the floor and moves the player, all inside this call, and a look
	// arriving part way through would be a look at a floor that is half replaced.
	StopWatching();

	OnTaken.Broadcast();
	return true;
}

bool ACataclysmDungeonStairs::LookForThePlayer()
{
	const UWorld* World = GetWorld();
	const APlayerController* Controller =
		World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	// NOT IN THE AIR OF A LEAP ONTO THEM, NOR INSIDE AN ENEMY, HANGING OVER ITS POINT OR UNDER THE FLOOR: the character stands here already
	// or is carried here, and what it still has to do belongs to this floor. The next look finds it.
	if (!Pawn || UCataclysmMovementSkill::IsInTheAir(Pawn) || UCataclysmMovementSkill::IsSinking(Pawn))
	{
		return false;
	}

	// NOR DOWN A WAY THAT IS STILL SEEN SHUT: the wings swing open and the blocks come up first, two seconds at most.
	if (bWaitsForItsLid)
	{
		return false;
	}

	// ONE ARRIVAL PER STEP WHEN ASKED FOR: until a look finds the player out of reach,
	// they are still on the step that was already answered.
	if (bPlayerMustLeaveFirst)
	{
		if (!IsWithinReach(Pawn->GetActorLocation()))
		{
			bPlayerMustLeaveFirst = false;
		}
		return false;
	}

	// NOR THROUGH THE GRATE. Asked last, so that a player who steps off while it lies there has stepped off.
	if (AreBarred())
	{
		return false;
	}

	return ArriveAt(Pawn->GetActorLocation());
}

void ACataclysmDungeonStairs::StartWatching()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().SetTimer(
		LookHandle, this, &ACataclysmDungeonStairs::LookForThePlayerOnTimer,
		LookIntervalSeconds, /*bLoop=*/true);
}

void ACataclysmDungeonStairs::StopWatching()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LookHandle);
	}
}

bool ACataclysmDungeonStairs::IsWatching() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimerManager().IsTimerActive(LookHandle);
}

void ACataclysmDungeonStairs::LookForThePlayerOnTimer()
{
	LookForThePlayer();
}
