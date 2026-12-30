// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
// For `DrawWhole`, which every mesh drawn with the marker material needs.
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Cataclysm.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * The placeholder shape a wall is built out of.
	 *
	 * THE SAME ONE `ACataclysmDungeonFloor` USES, deliberately. This project has
	 * no art content, so both are the engine's own unit cube scaled to size, and
	 * a wall a skill raises looks like a wall the dungeon generated.
	 */
	const TCHAR* const BlockMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");

	/** The engine's material for its basic shapes, which has the vector parameter "Color". The cube's own has none. */
	const TCHAR* const PaintedBlockMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	// A ROUND FISSURE'S DRAWING. The engine's cylinder is 100 cm across and 100 cm tall about its centre, as the cube is.
	const TCHAR* const DiscMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	/** How tall a raised wall stands, in centimetres. */
	constexpr float WallHeightCm = 400.0f;

	/** How thick it is, in centimetres. */
	constexpr float WallThicknessCm = 100.0f;

	/** Between a wall and a body set beside it, and between that body and the floor while its way there is asked. */
	constexpr float BesideTheWallGapCm = 5.0f;

	/** A body this near a wall's middle line stood on neither side of it. */
	constexpr float OnTheLineCm = 1.0f;

	/** The engine's unit cube is 100 centimetres on each side. */
	constexpr float CubeSideCm = 100.0f;

	/**
	 * The telegraph markers' material and its two parameters, which a crack is drawn in. NAMED FOR THIS FILE: a unity
	 * build joins `.cpp` files, so a name in an anonymous namespace must be unique to the module.
	 */
	const TCHAR* const TerrainCrackMaterialPath = TEXT("/Game/Effects/M_TelegraphMarker.M_TelegraphMarker");
	const TCHAR* const TerrainCrackColourParameter = TEXT("Colour");
	const TCHAR* const TerrainCrackOpacityParameter = TEXT("Opacity");
}

const UStaticMeshComponent* ACataclysmTerrain::CrackDrawing() const
{
	return Crack.Get();
}

const UStaticMeshComponent* ACataclysmTerrain::DiscDrawing() const
{
	return Disc.Get();
}

FLinearColor ACataclysmTerrain::CrackColour()
{
	return FLinearColor::FromSRGBColor(FColor(0xC0, 0x39, 0x1B));
}

FLinearColor ACataclysmTerrain::ColourOf(ECataclysmTerrainKind Kind)
{
	switch (Kind)
	{
	case ECataclysmTerrainKind::Fissure:
		return CrackColour();
	case ECataclysmTerrainKind::Pit:
		return FLinearColor::FromSRGBColor(FColor(0x4A, 0x3B, 0x8C));
	case ECataclysmTerrainKind::Thicket:
		return FLinearColor::FromSRGBColor(FColor(0x2E, 0x8B, 0x57));
	default:
		return FLinearColor::Black;
	}
}

bool ACataclysmTerrain::IsDrawnFlat(ECataclysmTerrainKind Kind)
{
	return Kind == ECataclysmTerrainKind::Fissure || Kind == ECataclysmTerrainKind::Pit
		|| Kind == ECataclysmTerrainKind::Thicket;
}

ACataclysmTerrain::ACataclysmTerrain()
{
	// Nothing to do per frame. A zone sweeps on a timer and a wall does nothing
	// at all after it is raised.
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// See the header: without a root the actor has no position and every sweep
	// happens around the world origin.
	Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
	SetRootComponent(Anchor);

	Blocks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Blocks"));
	Blocks->SetupAttachment(Anchor);

	// MOVABLE, AND `ACataclysmDungeonFloor` RECORDS WHY STATIC IS WRONG HERE. A
	// static component's transform does not follow its actor, so terrain placed
	// anywhere other than the world origin would have its geometry somewhere
	// else entirely. Static mobility buys precomputation, and nothing that does
	// not exist until the game runs can be precomputed against.
	Blocks->SetMobility(EComponentMobility::Movable);

	// COLLISION IS THE WHOLE POINT OF A WALL. Upthrust's ridge "blocks movement
	// and projectiles", and BlockAll is what makes both true at once.
	Blocks->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Blocks->SetCollisionProfileName(TEXT("BlockAll"));

	// AND SAYING SO, BECAUSE COLLISION ALONE IS NOT ENOUGH AND THE DEFAULT IS NO.
	// `bCanEverAffectNavigation` is false in both `UActorComponent`'s constructor
	// and `UPrimitiveComponent`'s, and no mesh component turns it back on, so a
	// component created in C++ is invisible to the navigation system however
	// solid it is. Without this a raised wall would stop the player and let every
	// creature path straight through it.
	Blocks->SetCanEverAffectNavigation(true);

	// EMPTY FOR EVERY KIND BUT A WALL. The component exists on all of them
	// because a constructor cannot know which kind this will be -- `Spawn` sets
	// that afterwards -- and an instanced mesh with no instances draws nothing,
	// collides with nothing and affects no navigation.
	//
	// `ConstructorHelpers::FObjectFinder` RATHER THAN `LoadObject`: a constructor
	// runs while the class default object is being created, and a raw load during
	// that pass can assert with "Illegal call to StaticFindObject() while
	// serializing object data". `ACataclysmDungeonFloor` carries the same note.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BlockMesh(BlockMeshPath);
	if (BlockMesh.Succeeded())
	{
		Blocks->SetStaticMesh(BlockMesh.Object);
	}
	// A MATERIAL THAT TAKES A COLOUR, in place of the cube's own, which is the engine's grey checker. See
	// `WearTheFloorsStone`.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Painted(PaintedBlockMaterialPath);
	if (Painted.Succeeded())
	{
		Blocks->SetMaterial(0, Painted.Object);
	}

	// THE CRACK'S DRAWING, HIDDEN UNTIL `DrawCrack` SHOWS IT. The same cube, with none of the wall's collision.
	Crack = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crack"));
	Crack->SetupAttachment(Anchor);
	Crack->SetMobility(EComponentMobility::Movable);
	Crack->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crack->SetGenerateOverlapEvents(false);
	Crack->SetCanEverAffectNavigation(false);
	Crack->SetCastShadow(false);
	Crack->SetVisibility(false);
	if (BlockMesh.Succeeded())
	{
		Crack->SetStaticMesh(BlockMesh.Object);
	}
	// A ROUND FISSURE'S DRAWING, HIDDEN UNTIL `DrawCrack` SHOWS IT. The cylinder, with no collision either.
	Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
	Disc->SetupAttachment(Anchor);
	Disc->SetMobility(EComponentMobility::Movable);
	Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Disc->SetGenerateOverlapEvents(false);
	Disc->SetCanEverAffectNavigation(false);
	Disc->SetCastShadow(false);
	Disc->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DiscMesh(DiscMeshPath);
	if (DiscMesh.Succeeded())
	{
		Disc->SetStaticMesh(DiscMesh.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoundCrackMaterial(TerrainCrackMaterialPath);
	if (FoundCrackMaterial.Succeeded())
	{
		CrackMaterial = FoundCrackMaterial.Object;
	}
}

ECataclysmTerrainKind ACataclysmTerrain::KindFromCell(const FString& Cell)
{
	const FString Word = Cell.TrimStartAndEnd();
	if (Word.Equals(TEXT("Pit"), ESearchCase::IgnoreCase))
	{
		return ECataclysmTerrainKind::Pit;
	}
	if (Word.Equals(TEXT("Wall"), ESearchCase::IgnoreCase))
	{
		return ECataclysmTerrainKind::Wall;
	}
	if (Word.Equals(TEXT("Fissure"), ESearchCase::IgnoreCase))
	{
		return ECataclysmTerrainKind::Fissure;
	}
	if (Word.Equals(TEXT("Thicket"), ESearchCase::IgnoreCase))
	{
		return ECataclysmTerrainKind::Thicket;
	}

	// AN EMPTY CELL IS THE ORDINARY CASE and is not worth a warning: 398 of the
	// 403 rows in the sheet leave no terrain at all. A cell holding a word this
	// build does not know is different, and the generator's closed list is what
	// should have refused it.
	if (!Word.IsEmpty())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A skill states Terrain='%s', which is not one of Pit, Wall, "
				 "Fissure or Thicket. No terrain was left."), *Word);
	}
	return ECataclysmTerrainKind::None;
}

ACataclysmTerrain* ACataclysmTerrain::Spawn(
	AActor* Owner, ECataclysmTerrainKind Kind, const FVector& Start,
	const FVector& End, float SizeCm, float Duration, float HoldSeconds)
{
	if (!IsValid(Owner) || Kind == ECataclysmTerrainKind::None
		|| SizeCm <= 0.0f || Duration <= 0.0f)
	{
		return nullptr;
	}

	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// SPAWNED IN TWO STEPS, AND A ONE-STEP SPAWN IS WRONG HERE IN A WAY THAT IS
	// SILENT. `UWorld::SpawnActor` runs `BeginPlay` before it returns, in any
	// world that has already begun play -- which is every world the game runs in.
	// So every property set on the line after it is set too late for `BeginPlay`
	// to see, and `BuildWall` read a kind of `None`, a far end at the world
	// origin and a radius of zero, and raised nothing at all.
	//
	// IT COST ONE TEST RUN TO FIND AND WOULD HAVE COST NOTHING TO MISS. The three
	// sweeping kinds work either way, because their timer only reads these
	// members when it fires, long after `Spawn` has returned. Only the wall does
	// work at `BeginPlay`, so only the wall noticed.
	//
	// ON THE FLOOR UNDER THE NEAR END, NOT AT THE HEIGHT IT WAS HANDED. Issue
	// #2878. Every caller hands over a capsule centre -- the caster's for
	// Upthrust, Thicket and Break the World, the caster's on arrival for Crater,
	// the struck creature's for Groundbreaker's fissure -- which is 45 to 155 cm
	// above the floor. A wall is built upward from the actor's own height, so
	// Upthrust's ridge stood with its base about 98 cm up, floating over the
	// floor it says it rises out of, and anything shorter than that gap walked or
	// flew underneath it.
	//
	// EVERY KIND, NOT ONLY THE WALL, so terrain is where it says it is. The three
	// round kinds decide who is inside them by a flat test (`IsInLine`). The
	// sphere their sweep gathers with is centred on the actor and as wide as the
	// terrain, and centred on the floor a sphere wider than about 1.3 m still
	// reaches every body standing inside its radius, on the floor or on the exit
	// stairs' 60 cm top tier; the smallest the sheet states is a fissure's 2 m.
	// So moving them changes their height and not who they hold.
	//
	// THE SURFACE ITSELF, NOT `OnTheFloor`'S TWO CENTIMETRES ABOVE IT. That lift
	// keeps a flat drawing from fighting the floor for the same pixels; a wall
	// is solid, and a gap under it is the fault being fixed.
	//
	// UNDER THE NEAR END, which is where the caster or the struck creature
	// stands, so there is floor under it. Under the middle of a ten metre ridge
	// there may be a dungeon wall, a pillar or the void past a floor's edge.
	//
	// LEFT WHERE IT WAS ASKED WHEN THERE IS NO FLOOR: every test world that
	// builds no geometry, and a point out over the void.
	FVector Near = Start;
	float FloorZ = 0.0f;
	const bool bFloor = CataclysmEffectPlacement::FloorSurfaceUnder(World, Start, FloorZ);
	if (bFloor)
	{
		Near.Z = FloorZ;
	}
	const FTransform Where(FRotator::ZeroRotator, Near);
	ACataclysmTerrain* Terrain = World->SpawnActorDeferred<ACataclysmTerrain>(
		ACataclysmTerrain::StaticClass(), Where, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Terrain)
	{
		return nullptr;
	}

	Terrain->Kind = Kind;
	Terrain->bOnAFloor = bFloor;

	// A WALL'S SIZE IS ITS LENGTH AND EVERY OTHER KIND'S IS ITS RADIUS, which is
	// what the parameter's own header says: "radius for a pit, fissure or
	// thicket, length for a wall". So a wall runs from Start to End and is as
	// thick as it is, and the rest are circles of SizeCm.
	Terrain->RadiusCm = Kind == ECataclysmTerrainKind::Wall
		? WallThicknessCm / 2.0f
		: SizeCm;

	// READ BACK FROM THE ACTOR RATHER THAN TRUSTING `Start`, so the near end is
	// wherever the actor actually is and the two ends cannot disagree.
	//
	// AND THAT IS EXACT RATHER THAN A GUARD. `AlwaysSpawn` does no adjusting, and
	// a deferred spawn has not reached the point where it would anyway, so this
	// reads back the position it was just given. It is written this way so this
	// actor and `ACataclysmGroundZone::SpawnAlong` read alike rather than because
	// either one needs it. That was the wording's original reason and it held
	// while the ground zone still spawned in one step; since issue #1153 both
	// spawn in two.
	//
	// AND IT CARRIES THE MOVE ONTO THE FLOOR WITH IT. The far end keeps its offset
	// from the near end, so a ridge whose two ends were handed at one height has
	// both on the floor under the near end, and a round kind's two ends are still
	// one point.
	Terrain->FarEnd = Terrain->GetActorLocation() + (End - Start);

	Terrain->HoldSeconds = HoldSeconds > 0.0f ? HoldSeconds : DefaultHoldSeconds;

	Terrain->SetLifeSpan(Duration);

	// AND NOW IT BEGINS PLAY, with everything above already set. This is the
	// second half of the deferred spawn and the reason for it: `BuildWall` runs
	// inside here and needs the kind, the two ends and the duration.
	Terrain->FinishSpawning(Where);

	return Terrain;
}

bool ACataclysmTerrain::IsStandingIn(const AActor* Actor,
									 ECataclysmTerrainKind Kind)
{
	if (!IsValid(Actor) || Kind == ECataclysmTerrainKind::None)
	{
		return false;
	}

	const UWorld* World = Actor->GetWorld();
	if (!World)
	{
		return false;
	}

	const FVector Where = Actor->GetActorLocation();
	for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
	{
		const ACataclysmTerrain* Terrain = *It;
		if (!IsValid(Terrain) || Terrain->Kind != Kind)
		{
			continue;
		}

		// THE SAME CONTAINMENT TEST THE SWEEP USES, so a creature the sweep
		// floored cannot also be one this says is standing outside.
		if (UCataclysmTargeting::IsInLine(Terrain->GetActorLocation(),
										  Terrain->FarEnd, Where,
										  Terrain->RadiusCm))
		{
			return true;
		}
	}

	return false;
}

bool ACataclysmTerrain::IsHeldInAPit(const AActor* Actor)
{
	const UWorld* World = IsValid(Actor) ? Actor->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
	{
		if (!IsValid(*It) || It->Kind != ECataclysmTerrainKind::Pit
			|| !UCataclysmTargeting::IsInLine(It->GetActorLocation(), It->FarEnd, Actor->GetActorLocation(), It->RadiusCm))
		{
			continue;
		}
		const AActor* Raiser = It->GetOwner();
		if (!IsValid(Raiser) || (Actor != Raiser && !UCataclysmTargeting::IsFriendlyTo(Actor, Raiser)))
		{
			return true;
		}
	}
	return false;
}

void ACataclysmTerrain::BeginPlay()
{
	Super::BeginPlay();

	if (Kind == ECataclysmTerrainKind::Wall)
	{
		// A WALL STOPS THINGS BY BEING SOLID AND NEEDS NO SWEEP AT ALL. Raising
		// it is the whole of what it does.
		//
		// AND A RING OF WALL LETS ITS RAISER'S SIDE THROUGH (DEM-HAM-S-2, ruled 2026-12-13). See `SpawnWallRing`.
		if (RingRadiusCm > 0.0f)
		{
			BuildWallRing();
			WearTheFloorsStone();
			// A PART OF A RING LETS NOBODY THROUGH (WAR-SHD-S-3).
			if (IsWholeRing())
			{
				LetItsSideThrough();
			}
			return;
		}
		BuildWall();
		WearTheFloorsStone();
		return;
	}

	// A CRACK IS DRAWN ALONG ITS LENGTH, AND A ROUND FISSURE, A PIT AND A THICKET AS A DISC OF THEIR AREA. The pit and the
	// thicket since 2026-12-12, the owner: "yes, draw them".
	DrawCrack();

	if (UWorld* World = GetWorld())
	{
		// FIRST SWEEP A FULL TICK IN RATHER THAN AT ONCE, the same as the burning
		// ground beside it. Terrain is left by a skill that has usually just hit
		// everyone standing there, and a pit that floored them again in the same
		// instant would spend its knockdown on the blow that made it.
		//
		// AND THAT DELAY IS WHAT MAKES `InsideLastSweep` START EMPTY MEAN THE
		// RIGHT THING. Everything found on the first sweep counts as having
		// entered, which is correct for a fissure and for a thicket. For a pit it
		// means whatever is still standing in the hole half a second after it
		// opened is knocked down once, which is what "the floor collapses ...
		// knocking down everything standing on it" describes.
		World->GetTimerManager().SetTimer(
			SweepTimer, this, &ACataclysmTerrain::Sweep,
			TickSeconds, /*bLoop=*/true, /*InFirstDelay=*/TickSeconds);
	}
}

void ACataclysmTerrain::BuildWall()
{
	if (!Blocks || !Blocks->GetStaticMesh())
	{
		// The engine's basic shapes are missing, which is a broken installation
		// rather than a case to handle. Saying so beats raising nothing quietly.
		UE_LOG(LogCataclysm, Warning,
			TEXT("A wall could not be raised: the placeholder cube at '%s' did "
				 "not load."), BlockMeshPath);
		return;
	}

	const FVector Start = GetActorLocation();
	const FVector Along = FarEnd - Start;
	const float LengthCm = Along.Size2D();
	if (LengthCm <= 0.0f)
	{
		// A wall of no length is not a wall. Upthrust states a ten metre line, so
		// reaching here means the caller passed one point twice.
		UE_LOG(LogCataclysm, Warning,
			TEXT("A wall was asked for with both ends at the same point, so it "
				 "has no length and was not raised."));
		return;
	}

	// ONE STRETCHED CUBE RATHER THAN A ROW OF THEM. A row would collide with
	// itself at every seam and would put as many instances in the world as the
	// wall is long over the block size, for a shape a single scaled box already
	// describes exactly. `ACataclysmDungeonFloor` places a row because its wall
	// follows a grid of cells and turns corners; a raised ridge is one straight
	// line and does not.
	const FVector Middle = Start + Along * 0.5f;
	const FRotator Facing = Along.GetSafeNormal2D().Rotation();
	const FVector Scale(LengthCm / CubeSideCm,
						WallThicknessCm / CubeSideCm,
						WallHeightCm / CubeSideCm);

	// RAISED FROM THE GROUND UP, so the ridge stands on the floor rather than
	// being buried to its middle in it. The cube's origin is its centre, so half
	// its height is where the bottom face sits.
	//
	// FROM THE ACTOR'S OWN HEIGHT, WHICH `Spawn` PUT ON THE FLOOR. Issue #2878.
	// This comment said "stands on the floor" while `Spawn` left the actor at the
	// caster's capsule centre, so the base was about 98 cm up and the top about
	// 498. The near end's height rather than the middle's, so a far end handed at
	// another height cannot tilt the base off the floor the near end found; the
	// facing and the length above are both flat already.
	const FVector Lifted(Middle.X, Middle.Y, Start.Z + WallHeightCm * 0.5f);

	// RELATIVE TO THE ACTOR, because the component is attached to it. Passing a
	// world transform here would place the wall at that offset from itself.
	const FTransform Local(Facing, Lifted - Start, Scale);
	Blocks->AddInstance(Local);

	UE_LOG(LogCataclysm, Verbose,
		TEXT("A wall %.0f cm long was raised for %.1f seconds."),
		LengthCm, GetLifeSpan());
}

ACataclysmTerrain* ACataclysmTerrain::SpawnWallRing(AActor* Owner, const FVector& Centre, float InRingRadiusCm,
													  float Duration, float HoldSeconds, float ArcDegrees, const FVector& Facing)
{
	if (!IsValid(Owner) || InRingRadiusCm <= 0.0f || Duration <= 0.0f || ArcDegrees <= 0.0f)
	{
		return nullptr;
	}
	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// ON THE FLOOR, as `Spawn` puts a wall's near end, so the ring stands on it.
	FVector Middle = Centre;
	float FloorZ = 0.0f;
	const bool bFloor = CataclysmEffectPlacement::FloorSurfaceUnder(World, Centre, FloorZ);
	if (bFloor)
	{
		Middle.Z = FloorZ;
	}
	const FTransform Where(FRotator::ZeroRotator, Middle);
	ACataclysmTerrain* Terrain = World->SpawnActorDeferred<ACataclysmTerrain>(
		ACataclysmTerrain::StaticClass(), Where, Owner, /*Instigator=*/nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Terrain)
	{
		return nullptr;
	}
	Terrain->Kind = ECataclysmTerrainKind::Wall;
	Terrain->bOnAFloor = bFloor;
	Terrain->RadiusCm = WallThicknessCm / 2.0f;
	Terrain->RingRadiusCm = InRingRadiusCm;
	// AND HOW MUCH OF THE CIRCLE IT STANDS ON, AND WHICH WAY ITS MIDDLE FACES (WAR-SHD-S-3, 2026-12-19).
	Terrain->RingArcDegrees = FMath::Min(ArcDegrees, 360.0f);
	FVector Flat(Facing.X, Facing.Y, 0.0f);
	Terrain->RingFacing = Flat.Normalize() ? Flat : FVector::ForwardVector;
	// ROUND, SO ITS FAR END IS ITSELF, as a pit's is.
	Terrain->FarEnd = Terrain->GetActorLocation();

	// AND IT LEAVES THE NAVIGATION MESH AS IT WAS, unlike a wall along a line (see the constructor). A clicked walk is a
	// path on that mesh (`UAIBlueprintHelperLibrary::SimpleMoveToLocation`), and a ring that cut the mesh would leave no
	// path from inside it to outside, so the player could not walk out by clicking, which the ruling of 2026-12-13
	// requires. What it costs: an enemy outside is given a path straight through the ring, and its body, which the ring
	// does block, presses against the rock rather than standing back. A judgement of the building session, reported.
	// A PART OF A RING IS OPEN BEHIND AND CUTS THE MESH AS A WALL ALONG A LINE DOES (WAR-SHD-S-3): nobody is shut in.
	if (Terrain->Blocks && Terrain->IsWholeRing())
	{
		Terrain->Blocks->SetCanEverAffectNavigation(false);
	}
	Terrain->HoldSeconds = HoldSeconds > 0.0f ? HoldSeconds : DefaultHoldSeconds;
	Terrain->SetLifeSpan(Duration);
	Terrain->FinishSpawning(Where);
	return Terrain;
}

int32 ACataclysmTerrain::PiecesInTheArc() const
{
	return IsWholeRing()
		? WallRingPieces
		: FMath::Clamp(FMath::RoundToInt(static_cast<float>(WallRingPieces) * RingArcDegrees / 360.0f), 1, WallRingPieces);
}

bool ACataclysmTerrain::SheltersInsideTheBend(const FVector& DefenderAt, const FVector& AttackerAt) const
{
	// ALONG THE FLOOR, FROM THE MIDDLE OF THE CIRCLE.
	const FVector Middle = GetActorLocation();
	const FVector2D Defender(DefenderAt.X - Middle.X, DefenderAt.Y - Middle.Y);
	const FVector2D Attacker(AttackerAt.X - Middle.X, AttackerAt.Y - Middle.Y);
	const double Radius = RingRadiusCm;
	if (Radius <= 0.0 || Defender.SizeSquared() >= Radius * Radius || Attacker.SizeSquared() <= Radius * Radius)
	{
		return false;
	}

	// WHERE THE LINE FROM THE DEFENDER TO THE ATTACKER LEAVES THE CIRCLE: Defender + Along * T, T in (0, 1], solved for
	// the distance from the middle equal to the radius. The defender is inside, so exactly one root is in range.
	const FVector2D Along = Attacker - Defender;
	const double A = FVector2D::DotProduct(Along, Along);
	const double B = 2.0 * FVector2D::DotProduct(Defender, Along);
	const double C = FVector2D::DotProduct(Defender, Defender) - Radius * Radius;
	const double Discriminant = B * B - 4.0 * A * C;
	if (A <= 0.0 || Discriminant < 0.0)
	{
		return false;
	}
	const double T = (-B + FMath::Sqrt(Discriminant)) / (2.0 * A);
	const FVector2D Leaves = Defender + Along * T;

	// WITHIN THE ARC: no further round from the facing than half the arc.
	const FVector2D Facing(RingFacing.X, RingFacing.Y);
	const double Cosine = FVector2D::DotProduct(Leaves.GetSafeNormal(), Facing.GetSafeNormal());
	return Cosine >= FMath::Cos(FMath::DegreesToRadians(RingArcDegrees * 0.5)) - 1.0e-4;
}

int32 ACataclysmTerrain::WallPieces() const
{
	return Blocks ? Blocks->GetInstanceCount() : 0;
}

UMaterialInterface* ACataclysmTerrain::WallMaterial() const
{
	return Blocks ? Blocks->GetMaterial(0) : nullptr;
}

FLinearColor ACataclysmTerrain::WallColourWithoutAFloor()
{
	return FLinearColor::FromSRGBColor(FColor(0x4A, 0x46, 0x42));
}

void ACataclysmTerrain::WearTheFloorsStone()
{
	if (!Blocks)
	{
		return;
	}
	if (UMaterialInterface* const Stone = ACataclysmDungeonFloor::WallStoneIn(GetWorld()))
	{
		Blocks->SetMaterial(0, Stone);
		return;
	}
	if (UMaterialInstanceDynamic* const Paint = Blocks->CreateDynamicMaterialInstance(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), WallColourWithoutAFloor());
	}
}

bool ACataclysmTerrain::LetsThrough(const AActor* Who) const
{
	// A PART OF A RING LETS NOBODY THROUGH (WAR-SHD-S-3): it shuts nobody in.
	if (RingRadiusCm <= 0.0f || !Who || !IsWholeRing())
	{
		return false;
	}
	const AActor* Raiser = GetOwner();
	return Raiser && (Who == Raiser || UCataclysmTargeting::IsFriendlyTo(Who, Raiser));
}

TArray<AActor*> ACataclysmTerrain::RingsThatLetThrough(const UWorld* World, const AActor* Who)
{
	TArray<AActor*> Rings;
	if (!World || !Who)
	{
		return Rings;
	}
	for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
	{
		if (It->LetsThrough(Who) && !It->IsActorBeingDestroyed())
		{
			Rings.Add(*It);
		}
	}
	return Rings;
}

void ACataclysmTerrain::BuildWallRing()
{
	if (!Blocks || !Blocks->GetStaticMesh())
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A ring of wall could not be raised: the placeholder cube at '%s' did not load."), BlockMeshPath);
		return;
	}

	// EACH PIECE IS A CHORD FROM ONE SIXTEENTH OF THE CIRCLE TO THE NEXT, as long as that chord, as thick and as high
	// as a wall along a line. Neighbouring pieces meet at their ends on the circle, so there is no gap between them
	// (Q9): their inner faces overlap and only a sliver of each outer corner is open, too narrow for a body.
	// A PART OF A RING (WAR-SHD-S-3) IS THE PIECES OF ITS ARC ONLY, from one side of its facing round to the other,
	// each the same sixteenth of the circle. A whole ring starts at nought degrees, as before.
	const float StepDegrees = 360.0f / static_cast<float>(WallRingPieces);
	const int32 Pieces = PiecesInTheArc();
	const float FirstDegrees =
		IsWholeRing() ? 0.0f : static_cast<float>(RingFacing.Rotation().Yaw) - StepDegrees * Pieces * 0.5f;
	for (int32 Piece = 0; Piece < Pieces; ++Piece)
	{
		const FVector From = FRotator(0.0f, FirstDegrees + StepDegrees * Piece, 0.0f).Vector() * RingRadiusCm;
		const FVector To = FRotator(0.0f, FirstDegrees + StepDegrees * (Piece + 1), 0.0f).Vector() * RingRadiusCm;
		const FVector Along = To - From;
		const float LengthCm = Along.Size2D();
		const FVector PieceMiddle = (From + To) * 0.5f;
		const FVector Scale(LengthCm / CubeSideCm, WallThicknessCm / CubeSideCm, WallHeightCm / CubeSideCm);
		// RELATIVE TO THE ACTOR, which is the ring's middle on the floor, and raised from the floor up as a line is.
		const FVector Local(PieceMiddle.X, PieceMiddle.Y, WallHeightCm * 0.5f);
		Blocks->AddInstance(FTransform(Along.GetSafeNormal2D().Rotation(), Local, Scale));
	}

	UE_LOG(LogCataclysm, Verbose,
		TEXT("A ring of wall %.0f cm across was raised for %.1f seconds."), RingRadiusCm * 2.0f, GetLifeSpan());
}

void ACataclysmTerrain::LetItsSideThrough()
{
	const AActor* Raiser = GetOwner();
	UWorld* World = GetWorld();
	if (!Raiser || !World)
	{
		return;
	}
	// EVERY PAWN ON THE RAISER'S SIDE STANDING NOW, the raiser first. A creature that comes later is not told: the
	// building session reports that gap rather than building it (the coordinating session's ruling 3, 2026-12-13).
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* Each = *It;
		if (Each != Raiser && !UCataclysmTargeting::IsFriendlyTo(Each, Raiser))
		{
			continue;
		}
		if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Each->GetRootComponent()))
		{
			Body->IgnoreActorWhenMoving(this, true);
			BodiesLetThrough.Add(Body);
		}
	}
}

namespace
{
	/** How far `Point` is from a wall's block along the floor; nought inside it. */
	double CataclysmTerrainFlatDistance(const FTransform& Block, const FVector& Point)
	{
		const FVector Local = Block.GetRotation().UnrotateVector(Point - Block.GetLocation());
		const FVector Half = Block.GetScale3D() * CubeSideCm * 0.5;
		return FVector2D(FMath::Max(FMath::Abs(Local.X) - Half.X, 0.0), FMath::Max(FMath::Abs(Local.Y) - Half.Y, 0.0)).Size();
	}
}

int32 ACataclysmTerrain::SetBesideTheWall(TConstArrayView<TWeakObjectPtr<AActor>> Thrown) const
{
	const UWorld* World = GetWorld();
	if (Kind != ECataclysmTerrainKind::Wall || !World || !Blocks)
	{
		return 0;
	}
	TArray<FTransform> Walls;
	for (int32 Index = 0; Index < Blocks->GetInstanceCount(); ++Index)
	{
		Blocks->GetInstanceTransform(Index, Walls.AddDefaulted_GetRef(), /*bWorldSpace=*/true);
	}

	int32 Moved = 0;
	for (const TWeakObjectPtr<AActor>& Each : Thrown)
	{
		ACharacter* Body = Cast<ACharacter>(Each.Get());
		const UCapsuleComponent* Capsule = Body ? Body->GetCapsuleComponent() : nullptr;
		const ACataclysmCharacterBase* Ours = Cast<ACataclysmCharacterBase>(Body);
		if (!Capsule || (Ours && Ours->NothingMovesIt()))
		{
			continue;
		}
		const FVector From = Body->GetActorLocation();
		const double Radius = Capsule->GetScaledCapsuleRadius();
		const FTransform* Under = nullptr;
		double Nearest = Radius;
		for (const FTransform& Wall : Walls)
		{
			// THE PIECE IT IS DEEPEST OVER: with two pieces of a ring under it, the one whose middle is nearer.
			const double Away = CataclysmTerrainFlatDistance(Wall, From);
			if (Away < Nearest || (Under && Away <= Nearest && FVector::DistSquared2D(Wall.GetLocation(), From)
																	< FVector::DistSquared2D(Under->GetLocation(), From)))
			{
				Nearest = Away;
				Under = &Wall;
			}
		}
		if (!Under)
		{
			continue;
		}

		const FVector Along = Under->GetRotation().GetForwardVector();
		const FVector Beside = Under->GetRotation().GetRightVector();
		const FVector Local = From - Under->GetLocation();
		const double Off = FVector::DotProduct(Local, Beside);
		const double AtCm = FVector::DotProduct(Local, Along);
		const double OutCm = WallThicknessCm * 0.5 + Radius + BesideTheWallGapCm;
		// FARTHEST ALONG THE RIDGE: just past its ends.
		const double FarthestCm = Under->GetScale3D().X * CubeSideCm * 0.5 + OutCm;

		// AT THE FLOOR AND NOT AT THE HEIGHT IT WAS THROWN TO, where it could pass over a wall of the room.
		const double StandsZ = GetActorLocation().Z + Capsule->GetScaledCapsuleHalfHeight() + BesideTheWallGapCm;
		const FCollisionShape Shape = Capsule->GetCollisionShape();
		FCollisionQueryParams Asked(SCENE_QUERY_STAT(CataclysmBesideTheWall), /*bTraceComplex=*/false, Body);
		Asked.AddIgnoredActor(this);
		// WHAT BLOCKS THIS BODY, except other bodies: they make room for each other as they fall.
		FCollisionResponseParams Blocking(Capsule->GetCollisionResponseToChannels());
		Blocking.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
		const auto Free = [&](double Side, double ShiftCm, FVector& Out)
		{
			if (FMath::Abs(AtCm + ShiftCm) > FarthestCm)
			{
				return false;
			}
			// A LITTLE FARTHER OUT ON THE INNER SIDE OF A RING, where the next piece leans in.
			for (double MoreCm = 0.0; MoreCm <= Radius; MoreCm += Radius * 0.25)
			{
				Out = Under->GetLocation() + Along * (AtCm + ShiftCm) + Beside * Side * (OutCm + MoreCm);
				Out.Z = StandsZ;
				if (!Walls.ContainsByPredicate([&](const FTransform& Wall) { return CataclysmTerrainFlatDistance(Wall, Out) < Radius; }))
				{
					const auto Open = [&](const FVector& One, const FVector& Other)
					{
						return !World->SweepTestByChannel(One, Other, FQuat::Identity, Capsule->GetCollisionObjectType(), Shape, Asked,
														  Blocking);
					};
					// STRAIGHT THERE, OR ALONG THE RIDGE FIRST AND THEN OUT: past the corner of a wall of the room the straight way is shut.
					const FVector Here(From.X, From.Y, StandsZ);
					const FVector Turn = Here + Along * ShiftCm;
					float FloorZ = 0.0f;
					return (Open(Here, Out) || (Open(Here, Turn) && Open(Turn, Out)))
						&& (!bOnAFloor || CataclysmEffectPlacement::FloorSurfaceUnder(World, Out, FloorZ));
				}
			}
			return false;
		};

		const double Own = Off < 0.0 ? -1.0 : 1.0;
		const bool bOnTheLine = FMath::Abs(Off) < OnTheLineCm;
		FVector To;
		bool bFound = false;
		// ITS OWN SIDE FIRST, straight out and then along the ridge, and only then the other. On the line both are its own.
		for (int32 Pass = 0; Pass < (bOnTheLine ? 1 : 2) && !bFound; ++Pass)
		{
			for (double ShiftCm = 0.0; ShiftCm <= 2.0 * FarthestCm && !bFound; ShiftCm += Radius)
			{
				for (const double Way : {1.0, -1.0})
				{
					bFound = bFound || Free(Pass ? -Own : Own, Way * ShiftCm, To) || (bOnTheLine && Free(-Own, Way * ShiftCm, To));
				}
			}
		}
		if (!bFound)
		{
			UE_LOG(LogCataclysm, Verbose, TEXT("%s was thrown over a wall with no free place beside it."), *Body->GetName());
			continue;
		}
		// AT THE HEIGHT IT WAS THROWN TO, unless something is there.
		const FVector High(To.X, To.Y, FMath::Max(From.Z, StandsZ));
		if (!World->OverlapBlockingTestByChannel(High, FQuat::Identity, Capsule->GetCollisionObjectType(), Shape, Asked, Blocking))
		{
			To = High;
		}
		Body->SetActorLocation(To, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
		FCataclysmBodySlide::From(Body, From);
		if (ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Body))
		{
			// NOT ITS OWN MOVEMENT, as the throw was not (issue #1515).
			Creature->NoteDisplaced();
		}
		++Moved;
	}
	return Moved;
}

void ACataclysmTerrain::DrawCrack()
{
	const FVector Near = GetActorLocation();
	const FVector Along(FarEnd.X - Near.X, FarEnd.Y - Near.Y, 0.0f);
	if (!IsDrawnFlat(Kind) || !Crack || !Disc)
	{
		return;
	}
	const float LiftCm = CrackDrawnLiftCm + CrackDrawnThicknessCm * 0.5f;
	if (Along.Size() < 1.0f)
	{
		// A ROUND FISSURE, PIT OR THICKET: a disc of its radius, centred under it, lifted the same as a crack.
		Disc->SetRelativeLocation(FVector(0.0f, 0.0f, LiftCm));
		Disc->SetRelativeScale3D(FVector(2.0f * RadiusCm / CubeSideCm, 2.0f * RadiusCm / CubeSideCm,
										 CrackDrawnThicknessCm / CubeSideCm));
		PaintAndShow(Disc);
		return;
	}

	// THE WHOLE AREA THE SWEEP HOLDS, the line and its rounded ends, as one strip: the line's length plus a radius at
	// each end, and twice the radius wide. Centred on the middle of the line, turned along it, and lying on the floor
	// `Spawn` put the near end on, lifted a little so it does not fight the floor for the same pixels.
	const float LengthCm = Along.Size() + 2.0f * RadiusCm;
	const FVector Middle = Near + Along * 0.5f;
	const FVector Lifted(Middle.X, Middle.Y, Near.Z + LiftCm);
	Crack->SetRelativeLocationAndRotation(Lifted - Near, Along.GetSafeNormal().Rotation());
	Crack->SetRelativeScale3D(FVector(LengthCm / CubeSideCm, 2.0f * RadiusCm / CubeSideCm,
									  CrackDrawnThicknessCm / CubeSideCm));
	PaintAndShow(Crack);
}

void ACataclysmTerrain::WearTheLookOf(FName SkillRow, FName DamageType, float BlowReachCm, bool bOnlyAsFarAsTheBlow)
{
	AActor* User = GetOwner();
	if (!User || !Looks.IsEmpty() || !ACataclysmGroundLook::RowFor(SkillRow) || !FCataclysmSkillVisuals::HasOwn(SkillRow))
	{
		return;
	}
	const FVector Near = GetActorLocation();
	const FVector Along(FarEnd.X - Near.X, FarEnd.Y - Near.Y, 0.0);
	if (Kind == ECataclysmTerrainKind::Wall)
	{
		TArray<FTransform> Walls;
		for (int32 Index = 0; Blocks && Index < Blocks->GetInstanceCount(); ++Index)
		{
			Blocks->GetInstanceTransform(Index, Walls.AddDefaulted_GetRef(), /*bWorldSpace=*/true);
		}
		Looks.Add(ACataclysmGroundLook::Raise(*User, SkillRow, Near, Walls, DamageType));
	}
	else
	{
		// A CRACK THAT RUNS ALONG A LINE is several, one into the next.
		const int32 Steps = FMath::CeilToInt(Along.Size() / (RadiusCm * 1.2f));
		// NOT FOR EVERY ENEMY OF A LARGE CROWD: one blow has twelve looks, and a fissure past them stays the flat mark it is without
		// one. That is twelve enemies, or three when a row makes each fissure a 5 metre crack, which takes four looks.
		if (!ACataclysmGroundLook::HasRoomFor(*User, SkillRow, Near, RadiusCm, Steps + 1))
		{
			return;
		}
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			Looks.Add(ACataclysmGroundLook::Open(*User, SkillRow, Near + Along * (Steps > 0 ? static_cast<double>(Step) / Steps : 0.0),
												 RadiusCm, DamageType));
		}
	}
	Looks.RemoveAll([](const TWeakObjectPtr<ACataclysmGroundLook>& One) { return !One.IsValid(); });
	if (Looks.IsEmpty())
	{
		// ITS FILES ARE NOT HERE: it stays drawn as it was.
		return;
	}
	// STILL SOLID, AND STILL IN THE WAY: only no longer drawn.
	for (UPrimitiveComponent* Plain : {static_cast<UPrimitiveComponent*>(Blocks), static_cast<UPrimitiveComponent*>(Crack),
									   static_cast<UPrimitiveComponent*>(Disc)})
	{
		if (Plain)
		{
			Plain->SetVisibility(false);
		}
	}
	// AND WHAT BURSTS OUT OF IT. From a little above the floor, because the search for the floor looks down from there.
	FCataclysmVisualPlace Place;
	Place.At = Near + FVector(0.0, 0.0, 50.0);
	// A RING'S FIRST PIECE STANDS AT THE WORLD'S X (`BuildWallRing`), whichever way its user faces, and its dust runs round with the rocks.
	const bool bRing = RingRadiusCm > 0.0f;
	// ONLY AS FAR AS THE BLOW when that is shorter, a line's length as well as a circle's radius.
	const bool bShorter = bOnlyAsFarAsTheBlow && BlowReachCm > 0.0f;
	const double LongCm = bShorter ? BlowReachCm : FMath::Max(Along.Size(), static_cast<double>(BlowReachCm));
	Place.Toward = Place.At + (bRing ? FVector::ForwardVector * 100.0 : Along.GetSafeNormal() * LongCm);
	Place.RadiusCm = bRing ? RingRadiusCm : bShorter ? BlowReachCm : FMath::Max(RadiusCm, BlowReachCm);
	// ALONG A LINE THAT IS LONGER THAN IT IS WIDE, for a skill whose circle is another picture (Thicket's wall).
	const bool bAlong = !bRing && Along.Size() > RadiusCm * 2.0f && FCataclysmSkillVisuals::HasFor(SkillRow, ECataclysmVisualMoment::LineAhead);
	FCataclysmSkillVisuals::Play(User, SkillRow, bRing ? ECataclysmVisualMoment::Round : bAlong ? ECataclysmVisualMoment::LineAhead
																							   : ECataclysmVisualMoment::Ground, DamageType, Place);
	StandingLooks = FCataclysmSkillVisuals::BeginStanding(*User, SkillRow, DamageType, ECataclysmVisualMoment::Open, Place);
}

void ACataclysmTerrain::PaintAndShow(UStaticMeshComponent* Drawing)
{
	if (CrackMaterial)
	{
		if (UMaterialInstanceDynamic* Paint = Drawing->CreateDynamicMaterialInstance(0, CrackMaterial))
		{
			Paint->SetVectorParameterValue(TerrainCrackColourParameter, ColourOf(Kind));
			Paint->SetScalarParameterValue(TerrainCrackOpacityParameter, 1.0f);
			// DRAWN WHOLE, or the material's band test draws it transparent once the world clock runs.
			ACataclysmTelegraphMarker::DrawWhole(Paint);
		}
	}
	Drawing->SetVisibility(true);
}

void ACataclysmTerrain::Sweep()
{
	// Named Source rather than Instigator: AActor already has a member of that
	// name, and shadowing it is an error at this project's warning level.
	AActor* Source = GetOwner();
	if (!IsValid(Source))
	{
		LastSweepCount = 0;
		return;
	}

	// ASKED AFRESH EVERY SWEEP, the same as the burning ground. Who is standing
	// in terrain is a question about now: walking in has to start it and walking
	// out has to stop it.
	//
	// ONE SEARCH FOR BOTH SHAPES. `FindEnemiesInLine` with two ends at the same
	// point is a circle, because `IsInLine` treats a segment of no length that
	// way, so a round kind and a long one cannot drift apart in behaviour.
	const TArray<AActor*> Inside = UCataclysmTargeting::FindEnemiesInLine(
		GetWorld(), Source, GetActorLocation(), FarEnd, RadiusCm);

	int32 Held = 0;
	for (AActor* Target : Inside)
	{
		// WAS IT ALREADY IN HERE LAST TIME? A pit floors "anything that falls
		// back in", so a creature that has been standing in the hole since it
		// opened must not be floored twice a second for its whole twelve. This is
		// what turns "is inside" into "just entered".
		const bool bWasInside = InsideLastSweep.ContainsByPredicate(
			[Target](const TWeakObjectPtr<AActor>& Was)
			{
				return Was.Get() == Target;
			});

		switch (Kind)
		{
		case ECataclysmTerrainKind::Thicket:
			// "ANYTHING THAT WALKS INTO THEM IS PINNED AS WELL." Applied on
			// entry rather than on every sweep, so a creature that fights its
			// way out and comes back is pinned again while one that stays put
			// keeps the pin it already has and is not silently refreshed for
			// ever. A pin is single stack, so refreshing would hold a creature
			// standing still for the whole twelve seconds rather than the six
			// its row states.
			if (!bWasInside
				&& UCataclysmSkillEffects::ApplyPin(Source, Target, HoldSeconds))
			{
				++Held;
			}
			break;

		case ECataclysmTerrainKind::Pit:
			// "ANYTHING THAT FALLS BACK IN IS KNOCKED DOWN AGAIN." A designed
			// knockdown, so it skips the damage threshold; it still takes the
			// five second window it shares with the stun, which is what stops a
			// creature at the bottom of a pit being floored for ever even if it
			// keeps crossing the rim.
			if (!bWasInside
				&& UCataclysmSkillEffects::ApplyKnockdown(
					Source, Target, HoldSeconds, /*DamageDealt=*/0.0f,
					/*bKnockdownIsDesigned=*/true))
			{
				++Held;
			}
			break;

		case ECataclysmTerrainKind::Fissure:
			// "KNOCKS DOWN THE NEXT ENEMY TO CROSS IT" -- one creature, and then
			// the crack is spent. Groundbreaker opens one under every blow it
			// lands over ten seconds and says "there is no limit to how many you
			// may open", so each one being worth a single knockdown is what
			// stops a Support skill flooring a room continuously.
			if (UCataclysmSkillEffects::ApplyKnockdown(
					Source, Target, HoldSeconds, /*DamageDealt=*/0.0f,
					/*bKnockdownIsDesigned=*/true))
			{
				++Held;
				LastSweepCount = Held;
				++TicksElapsed;

				// SPENT, SO IT GOES. Destroying rather than waiting out the
				// duration is what "the NEXT enemy" means: a fissure that stayed
				// would floor a second creature the moment the window allowed.
				Destroy();
				return;
			}
			break;

		case ECataclysmTerrainKind::Wall:
		case ECataclysmTerrainKind::None:
		default:
			// A wall has no timer, so this is unreachable for one. Listed rather
			// than left to the default so that adding a fifth kind is a compiler
			// error here instead of a kind that silently does nothing.
			break;
		}
	}

	// REMEMBERED AFTER ACTING, not before, so this sweep's decisions are made
	// against the last one.
	InsideLastSweep.Reset();
	InsideLastSweep.Reserve(Inside.Num());
	for (AActor* Target : Inside)
	{
		InsideLastSweep.Add(Target);
	}

	LastSweepCount = Held;
	++TicksElapsed;
}

// --------------------------------------------------------------------------
// A wall that shelters what stands behind it: the War weapon skills' slice WS4d (issue #2972, P13), Shield Wall.
// --------------------------------------------------------------------------

TArray<TWeakObjectPtr<ACataclysmTerrain>> ACataclysmTerrain::ShelteringWalls;

void ACataclysmTerrain::ShelterBehind(const FVector& Front, float LessPercent, float DepthCm)
{
	FVector Flat(Front.X, Front.Y, 0.0f);
	if (Kind != ECataclysmTerrainKind::Wall || LessPercent <= 0.0f || DepthCm <= 0.0f || !Flat.Normalize())
	{
		return;
	}

	// HELD BELOW 100, as the row's parser holds it, so a figure that reached here some other way never makes whoever
	// stands behind the wall immune.
	ShelterLessPercent = FMath::Min(LessPercent, 99.0f);
	ShelterFront = Flat;
	ShelterDepthCm = DepthCm;
	ShelteringWalls.AddUnique(TWeakObjectPtr<ACataclysmTerrain>(this));
}

bool ACataclysmTerrain::Shelters(const AActor* Defender, const FVector& AttackerAt) const
{
	const AActor* Raiser = GetOwner();
	if (ShelterLessPercent <= 0.0f || !IsValid(Defender) || !IsValid(Raiser) || ShelterFront.IsNearlyZero())
	{
		return false;
	}

	// ITS OWNER, OR ONE OF ITS OWNER'S SIDE: "all allies behind it", and the player behind it too (ruled 2026-11-28).
	if (Defender != Raiser && !UCataclysmTargeting::IsFriendlyTo(Defender, Raiser))
	{
		return false;
	}

	// A PART OF A RING SHELTERS WHOEVER STANDS INSIDE ITS BEND FROM A BLOW THAT CROSSES THE BEND (WAR-SHD-S-3). See
	// `SheltersInsideTheBend`.
	if (RingRadiusCm > 0.0f)
	{
		return SheltersInsideTheBend(Defender->GetActorLocation(), AttackerAt);
	}

	// ALONG THE FLOOR, FROM THE MIDDLE OF THE WALL'S LINE. The near end is the actor's own place, the far end `FarEnd`.
	const FVector Near = GetActorLocation();
	const FVector Along(FarEnd.X - Near.X, FarEnd.Y - Near.Y, 0.0f);
	const float LengthCm = static_cast<float>(Along.Size());
	if (LengthCm <= 0.0f)
	{
		return false;
	}
	const FVector AlongUnit = Along / LengthCm;
	const FVector Middle(Near.X + Along.X * 0.5f, Near.Y + Along.Y * 0.5f, 0.0f);

	// BEHIND: on the sheltered side, no deeper than the shelter reaches, within the wall's length to either side.
	const FVector Where = Defender->GetActorLocation();
	const FVector ToDefender(Where.X - Middle.X, Where.Y - Middle.Y, 0.0f);
	const float DefenderDepth = static_cast<float>(FVector::DotProduct(ToDefender, ShelterFront));
	const float DefenderSide = static_cast<float>(FVector::DotProduct(ToDefender, AlongUnit));
	if (DefenderDepth >= 0.0f || DefenderDepth < -ShelterDepthCm || FMath::Abs(DefenderSide) > LengthCm * 0.5f)
	{
		return false;
	}

	// FROM THE FRONT: the blow was struck from the far side of the line.
	const FVector ToAttacker(AttackerAt.X - Middle.X, AttackerAt.Y - Middle.Y, 0.0f);
	return FVector::DotProduct(ToAttacker, ShelterFront) > 0.0;
}

float ACataclysmTerrain::ShelterLessPercentFor(const AActor* Defender, const FVector& AttackerAt)
{
	const UWorld* World = IsValid(Defender) ? Defender->GetWorld() : nullptr;
	if (!World || ShelteringWalls.IsEmpty())
	{
		// The ordinary case, every blow in the game but one landing near a raised Shield Wall.
		return 0.0f;
	}

	ShelteringWalls.RemoveAll([](const TWeakObjectPtr<ACataclysmTerrain>& Wall)
	{
		return !Wall.IsValid();
	});

	float Most = 0.0f;
	for (const TWeakObjectPtr<ACataclysmTerrain>& Each : ShelteringWalls)
	{
		const ACataclysmTerrain* Wall = Each.Get();
		if (Wall && Wall->GetWorld() == World && !Wall->IsActorBeingDestroyed() && Wall->Shelters(Defender, AttackerAt))
		{
			Most = FMath::Max(Most, Wall->ShelterLessPercent);
		}
	}
	return Most;
}

void ACataclysmTerrain::HoldWhatSticksFor(FName SkillRow, FName DamageType, float SeenToCm)
{
	SticksForRow = SkillRow;
	SticksAsType = DamageType;
	SticksUpToCm = SeenToCm;
}

void ACataclysmTerrain::LetItStick(const FVector& At, const FVector& CameFrom)
{
	const AActor* const User = GetOwner();
	if (!User || SticksForRow.IsNone() || Kind != ECataclysmTerrainKind::Wall
		|| !FCataclysmSkillVisuals::HasFor(SticksForRow, ECataclysmVisualMoment::Stuck))
	{
		return;
	}
	const FVector Near = GetActorLocation();
	FCataclysmVisualPlace Place;
	Place.At = RingRadiusCm > 0.0f
		? Near + (At - Near).GetSafeNormal2D() * RingRadiusCm
		: FMath::ClosestPointOnSegment(FVector(At.X, At.Y, Near.Z), Near, FVector(FarEnd.X, FarEnd.Y, Near.Z));
	Place.At.Z = FMath::Clamp(At.Z, Near.Z, Near.Z + SticksUpToCm);
	Place.Toward = Place.At + (CameFrom - At).GetSafeNormal() * 100.0;
	while (StuckInIt.Num() >= MostThatStick)
	{
		FCataclysmSkillVisuals::EndLasting(StuckInIt[0]);
		StuckInIt.RemoveAt(0);
	}
	StuckInIt.Add(FCataclysmSkillVisuals::BeginStanding(*User, SticksForRow, SticksAsType, ECataclysmVisualMoment::Stuck, Place));
}

void ACataclysmTerrain::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A RING'S SIDE STOPS IGNORING IT, so no body keeps a gone ring in its list.
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : BodiesLetThrough)
	{
		if (UPrimitiveComponent* Moving = Body.Get())
		{
			Moving->IgnoreActorWhenMoving(this, false);
		}
	}
	BodiesLetThrough.Reset();

	// WHAT IT WAS DRAWN AS CLOSES AFTER IT. When the floor is swept it is gone already: `UCataclysmFloorContents::ClearTheFloor` takes it first.
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		for (TArray<TWeakObjectPtr<UObject>>& One : StuckInIt)
		{
			FCataclysmSkillVisuals::EndLasting(One);
		}
		StuckInIt.Reset();
		for (const TWeakObjectPtr<ACataclysmGroundLook>& One : Looks)
		{
			if (ACataclysmGroundLook* Look = One.Get())
			{
				Look->Close();
			}
		}
		FCataclysmSkillVisuals::EndLasting(StandingLooks);
	}

	// OUT OF THE REGISTER, and any entry already gone with it, so it never grows past what stands.
	ShelteringWalls.RemoveAll([this](const TWeakObjectPtr<ACataclysmTerrain>& Wall)
	{
		return !Wall.IsValid() || Wall.Get() == this;
	});

	Super::EndPlay(EndPlayReason);
}
