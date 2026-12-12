// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmArenaStands.h"

#include "Cataclysm.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmRoundMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/SoftObjectPath.h"

const TCHAR* ACataclysmArenaStands::SeatedClipName = TEXT("idle");
const TCHAR* ACataclysmArenaStands::StandingClipName = TEXT("RMB_Drawback");

namespace CataclysmArenaStands
{
	/** Sides of the bank for a whole turn: the wall's own 128. */
	constexpr int32 SidesPerTurn = ACataclysmDungeonFloor::ColosseumSides;

	/**
	 * The point at `AngleDegrees` on the ellipse of half-lengths `HalfX` and `HalfY`, moved `Out` along the ellipse's
	 * normal there, relative to the centre. The wall's outer face is the inner face moved its thickness this way
	 * (`CataclysmRoundMesh::OvalPointOut`).
	 */
	FVector OutFrom(double HalfX, double HalfY, double AngleDegrees, double Out)
	{
		const double Radians = FMath::DegreesToRadians(AngleDegrees);
		const double Cos = FMath::Cos(Radians);
		const double Sin = FMath::Sin(Radians);
		const FVector Normal = FVector(Cos / HalfX, Sin / HalfY, 0.0).GetSafeNormal();
		return FVector(HalfX * Cos, HalfY * Sin, 0.0) + Normal * Out;
	}
}

ACataclysmArenaStands::ACataclysmArenaStands()
{
	PrimaryActorTick.bCanEverTick = true;

	// DRAWN AND NOTHING ELSE: no collision and no part in navigation. It stands outside the wall, where nothing walks.
	Drawn = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Bank"));
	RootComponent = Drawn;
	Drawn->SetMobility(EComponentMobility::Movable);
	Drawn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drawn->SetCollisionProfileName(TEXT("NoCollision"));
	Drawn->SetCanEverAffectNavigation(false);

	for (int32 Body = 0; Body < BodiesPerSection; ++Body)
	{
		USkeletalMeshComponent* Mesh =
			CreateDefaultSubobject<USkeletalMeshComponent>(*FString::Printf(TEXT("Body%d"), Body));
		Mesh->SetupAttachment(Drawn);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCollisionProfileName(TEXT("NoCollision"));
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->CanCharacterStepUpOn = ECB_No;
		BodyMeshes.Add(Mesh);
	}
}

float ACataclysmArenaStands::WestEndAngleDegrees(double HalfLengthCm)
{
	// WHERE THE INNER FACE IS `WestEndCm` WEST OF THE CENTRE: HalfLength cos A = -WestEnd, south of the X axis.
	const double Share = HalfLengthCm > 0.0 ? FMath::Clamp(-WestEndCm / HalfLengthCm, -1.0, 1.0) : -1.0;
	return static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(Share)));
}

void ACataclysmArenaStands::ArcOf(ECataclysmArenaQuarter Over, double HalfLengthCm, float& OutFromDegrees,
								  float& OutToDegrees)
{
	const float WestEnd = WestEndAngleDegrees(HalfLengthCm);
	switch (Over)
	{
	case ECataclysmArenaQuarter::EastSouth:
		OutFromDegrees = 0.0f;
		OutToDegrees = 90.0f;
		return;
	case ECataclysmArenaQuarter::WestSouth:
		OutFromDegrees = 90.0f;
		OutToDegrees = FMath::Min(180.0f, WestEnd);
		return;
	case ECataclysmArenaQuarter::WestNorth:
		OutFromDegrees = FMath::Max(180.0f, 360.0f - WestEnd);
		OutToDegrees = 270.0f;
		return;
	case ECataclysmArenaQuarter::EastNorth:
	default:
		OutFromDegrees = 270.0f;
		OutToDegrees = 360.0f;
		return;
	}
}

ACataclysmArenaStands* ACataclysmArenaStands::Raise(UWorld* World, const ACataclysmDungeonFloor& Floor,
													ECataclysmArenaQuarter Over, UMaterialInterface* Material)
{
	if (!World)
	{
		return nullptr;
	}
	const FCataclysmColosseumShape Room = Floor.ColosseumShape();
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmArenaStands* Stands = World->SpawnActor<ACataclysmArenaStands>(ACataclysmArenaStands::StaticClass(),
																			   Room.Centre, FRotator::ZeroRotator, Spawn);
	if (!Stands)
	{
		return nullptr;
	}
	Stands->Quarter = Over;
	ArcOf(Over, Room.HalfLengthCm, Stands->From, Stands->To);

	// THE BANK: from the wall's outer face out `DepthCm`, from the floor's top to the wall's, along its arc.
	const double HalfX = Room.HalfLengthCm;
	const double HalfY = Room.HalfWidthCm;
	const double Near = ACataclysmDungeonFloor::WallThicknessCm;
	const double Far = Near + DepthCm;
	const double Top = ACataclysmDungeonFloor::WallHeightCm;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt((Stands->To - Stands->From) / 360.0f
														* CataclysmArenaStands::SidesPerTurn));
	FCataclysmRoundMesh Mesh;
	auto Corner = [&](double Angle, double Out, double Z) { return CataclysmArenaStands::OutFrom(HalfX, HalfY, Angle, Out) + FVector(0.0, 0.0, Z); };
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const double A = Stands->From + (Stands->To - Stands->From) * Step / Steps;
		const double B = Stands->From + (Stands->To - Stands->From) * (Step + 1) / Steps;
		const FVector Outward = CataclysmArenaStands::OutFrom(HalfX, HalfY, (A + B) * 0.5, 1.0)
			- CataclysmArenaStands::OutFrom(HalfX, HalfY, (A + B) * 0.5, 0.0);
		// ITS TOP, facing up, and ITS BACK, facing away from the sand. Its front is against the wall's outer face.
		Mesh.AddQuadFacing(Mesh.Add(Corner(A, Near, Top), FVector::UpVector, FVector2D(0.0, 0.0)),
						   Mesh.Add(Corner(A, Far, Top), FVector::UpVector, FVector2D(1.0, 0.0)),
						   Mesh.Add(Corner(B, Far, Top), FVector::UpVector, FVector2D(1.0, 1.0)),
						   Mesh.Add(Corner(B, Near, Top), FVector::UpVector, FVector2D(0.0, 1.0)), FVector::UpVector);
		Mesh.AddQuadFacing(Mesh.Add(Corner(A, Far, 0.0), Outward, FVector2D(0.0, 0.0)),
						   Mesh.Add(Corner(B, Far, 0.0), Outward, FVector2D(1.0, 0.0)),
						   Mesh.Add(Corner(B, Far, Top), Outward, FVector2D(1.0, 1.0)),
						   Mesh.Add(Corner(A, Far, Top), Outward, FVector2D(0.0, 1.0)), Outward);
	}
	// ITS TWO ENDS, each facing along the arc away from the bank.
	for (const double End : {static_cast<double>(Stands->From), static_cast<double>(Stands->To)})
	{
		const double Inside = End == Stands->From ? End + 1.0 : End - 1.0;
		const FVector Away = (Corner(End, Near, 0.0) - Corner(Inside, Near, 0.0)).GetSafeNormal();
		Mesh.AddQuadFacing(Mesh.Add(Corner(End, Near, 0.0), Away, FVector2D(0.0, 0.0)),
						   Mesh.Add(Corner(End, Far, 0.0), Away, FVector2D(1.0, 0.0)),
						   Mesh.Add(Corner(End, Far, Top), Away, FVector2D(1.0, 1.0)),
						   Mesh.Add(Corner(End, Near, Top), Away, FVector2D(0.0, 1.0)), Away);
	}
	const TArray<FColor> NoColours;
	const TArray<FProcMeshTangent> NoTangents;
	Stands->Drawn->CreateMeshSection(0, Mesh.Positions, Mesh.Triangles, Mesh.Normals, Mesh.UVs, NoColours, NoTangents,
									 /*bCreateCollision=*/false);
	Stands->Drawn->SetMaterial(0, Material);

	// THE BODIES: evenly along the arc, in the middle of the bank, facing the centre.
	for (int32 Body = 0; Body < BodiesPerSection; ++Body)
	{
		const double Angle = Stands->From + (Stands->To - Stands->From) * (Body + 0.5) / BodiesPerSection;
		const FVector Feet = Room.Centre + Corner(Angle, (Near + Far) * 0.5, Top);
		Stands->StandingAt.Add(Feet);
		Stands->Facing.Add((Room.Centre - Feet).GetSafeNormal2D().Rotation());
	}

	// THE ARCHER'S BODY AND CLIPS, where the pack is.
	USkeletalMesh* Body = Cast<USkeletalMesh>(FSoftObjectPath(ACataclysmArcherCharacter::BodyMeshPathInUse).TryLoad());
	Stands->SeatedClip = Cast<UAnimSequence>(FSoftObjectPath(ACataclysmEnemyCharacter::ClipPathIn(
		ACataclysmArcherCharacter::AnimationFolderPath, SeatedClipName)).TryLoad());
	Stands->StandingClip = Cast<UAnimSequence>(FSoftObjectPath(ACataclysmEnemyCharacter::ClipPathIn(
		ACataclysmArcherCharacter::AnimationFolderPath, StandingClipName)).TryLoad());
	for (USkeletalMeshComponent* BodyMesh : Stands->Bodies())
	{
		BodyMesh->SetSkeletalMesh(Body);
	}
	if (!Body)
	{
		UE_LOG(LogCataclysm, Verbose,
			   TEXT("The stands' army has no body: %s was not found. Expected anywhere but the main checkout."),
			   ACataclysmArcherCharacter::BodyMeshPathInUse);
	}
	Stands->PlaceBodies();
	Stands->PlayOnEveryBody(Stands->SeatedClip, /*bLooping=*/true);
	return Stands;
}

TArray<USkeletalMeshComponent*> ACataclysmArenaStands::Bodies() const
{
	TArray<USkeletalMeshComponent*> Out;
	for (const TObjectPtr<USkeletalMeshComponent>& Mesh : BodyMeshes)
	{
		if (Mesh)
		{
			Out.Add(Mesh.Get());
		}
	}
	return Out;
}

void ACataclysmArenaStands::StandUp()
{
	if (bStanding)
	{
		return;
	}
	bStanding = true;
	++Stood;
	PlayOnEveryBody(StandingClip, /*bLooping=*/false);
}

void ACataclysmArenaStands::SitDown()
{
	if (!bStanding)
	{
		return;
	}
	bStanding = false;
	PlayOnEveryBody(SeatedClip, /*bLooping=*/true);
}

void ACataclysmArenaStands::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Wanted = bStanding ? 1.0f : 0.0f;
	if (Raised == Wanted || DeltaSeconds <= 0.0f)
	{
		return;
	}
	const float Step = DeltaSeconds / StandUpSeconds;
	Raised = bStanding ? FMath::Min(1.0f, Raised + Step) : FMath::Max(0.0f, Raised - Step);
	PlaceBodies();
}

void ACataclysmArenaStands::PlaceBodies()
{
	const TArray<USkeletalMeshComponent*> Meshes = Bodies();
	for (int32 Body = 0; Body < Meshes.Num() && Body < StandingAt.Num(); ++Body)
	{
		// FEET AT THE PLACE, SUNK BY WHAT IT HAS YET TO RISE; turned as every Paragon body here is, a quarter turn from
		// the way it faces.
		const FVector Feet = StandingAt[Body] - FVector(0.0, 0.0, RiseCm * (1.0f - Raised));
		Meshes[Body]->SetWorldLocationAndRotation(Feet, Facing[Body] + FRotator(0.0f, -90.0f, 0.0f));
	}
}

void ACataclysmArenaStands::PlayOnEveryBody(UAnimSequence* Clip, bool bLooping)
{
	if (!Clip)
	{
		return;
	}
	for (USkeletalMeshComponent* Mesh : Bodies())
	{
		if (Mesh->GetSkeletalMeshAsset())
		{
			UCataclysmCreatureAnimInstance::PlayLoop(Mesh, Clip, bLooping);
		}
	}
}
