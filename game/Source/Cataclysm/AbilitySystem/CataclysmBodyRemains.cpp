// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBodyRemains.h"

#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace CataclysmBodyRemainsFile
{
	/** The remains that stand, oldest first, over every world. */
	TArray<TWeakObjectPtr<ACataclysmBodyRemains>> Standing;

	/** From this share of an end on, what lies there sinks, as far as this. */
	constexpr float SinksFrom = 0.6f;
	constexpr float SinksCm = 40.0f;

	/** How far a part falls away from the middle, how far it tips, and how small a body is drawn before it bursts. */
	constexpr float FallsAwayCm = 35.0f;
	constexpr float TipsDegrees = 80.0f;
	constexpr float DrawnTo = 0.55f;
}

ACataclysmBodyRemains::ACataclysmBodyRemains()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Middle")));
	SetActorEnableCollision(false);
	SetCanBeDamaged(false);
}

float ACataclysmBodyRemains::SecondsOf(const FCataclysmMinionBody& Body, ECataclysmBodyEnd How)
{
	return How == ECataclysmBodyEnd::Explodes ? DrawnTogetherSeconds : FMath::Clamp(Body.EndSeconds, 0.05f, MostSeconds);
}

FTransform ACataclysmBodyRemains::PlaceOf(const FTransform& From, const FVector& Middle, int32 Index, ECataclysmBodyEnd How,
										  float Share)
{
	using namespace CataclysmBodyRemainsFile;
	const float Along = FMath::Clamp(Share, 0.0f, 1.0f);
	FTransform Place = From;
	if (How == ECataclysmBodyEnd::Explodes)
	{
		const double Drawn = FMath::Lerp(1.0, static_cast<double>(DrawnTo), static_cast<double>(Along));
		const FVector Heart(Middle.X, Middle.Y, From.GetLocation().Z);
		Place.SetScale3D(From.GetScale3D() * Drawn);
		Place.SetLocation(Heart + (From.GetLocation() - Heart) * Drawn);
		return Place;
	}
	if (How == ECataclysmBodyEnd::Killed)
	{
		// AWAY FROM THE MIDDLE, OR ITS OWN WAY for a part that stands in it: a third of the circle and a little further on
		// each time, so no two go together.
		FVector Away = (From.GetLocation() - Middle).GetSafeNormal2D();
		if (Away.IsNearlyZero())
		{
			Away = FRotator(0.0f, 137.0f * Index, 0.0f).Vector();
		}
		const float Falls = FMath::Min(1.0f, Along / SinksFrom);
		FVector At = From.GetLocation() + Away * FallsAwayCm * Falls;
		At.Z = FMath::Lerp(From.GetLocation().Z, FMath::Min(From.GetLocation().Z, Middle.Z), static_cast<double>(Falls * Falls));
		Place.SetLocation(At);
		Place.SetRotation(FQuat(FVector::CrossProduct(FVector::UpVector, Away), FMath::DegreesToRadians(TipsDegrees * Falls))
						  * From.GetRotation());
	}
	const float Sinks = FMath::Max(0.0f, (Along - SinksFrom) / (1.0f - SinksFrom));
	Place.AddToTranslation(FVector(0.0f, 0.0f, -SinksCm * Sinks));
	return Place;
}

ACataclysmBodyRemains* ACataclysmBodyRemains::TakeOver(const UCataclysmMinionBodyComponent& Shown, ECataclysmBodyEnd How)
{
	using namespace CataclysmBodyRemainsFile;
	const FCataclysmMinionBody* const Body = Shown.GetBody();
	UWorld* const World = Shown.GetWorld();
	const AActor* const Gone = Shown.GetOwner();
	if (!Body || !World || !Gone)
	{
		return nullptr;
	}

	Standing.RemoveAll([](const TWeakObjectPtr<ACataclysmBodyRemains>& Each) { return !Each.IsValid(); });
	TArray<ACataclysmBodyRemains*> Here;
	for (const TWeakObjectPtr<ACataclysmBodyRemains>& Each : Standing)
	{
		if (Each->GetWorld() == World && !Each->IsActorBeingDestroyed())
		{
			Here.Add(Each.Get());
		}
	}
	for (int32 Index = 0; Index <= Here.Num() - MostAtOnce; ++Index)
	{
		Here[Index]->Destroy();
	}

	const USkeletalMeshComponent* const Bones = Shown.GetSkeletal();
	const FVector Foot = Bones ? Bones->GetComponentLocation()
							   : Shown.GetStand() ? Shown.GetStand()->GetComponentLocation() : Gone->GetActorLocation();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ACataclysmBodyRemains* const Made = World->SpawnActor<ACataclysmBodyRemains>(StaticClass(), Foot, FRotator::ZeroRotator, Params);
	if (!Made)
	{
		return nullptr;
	}
	Standing.Add(Made);
	Made->How = How;
	Made->Body = *Body;
	Made->Pose = Shown.GetPose();
	Made->PoseBegan = Shown.Now();
	if (Shown.GetStand())
	{
		Made->StoodAt = Shown.GetStand()->GetComponentTransform();
	}
	if (How == ECataclysmBodyEnd::SetOff)
	{
		Made->PoseRuns = 1.0;
	}
	else if (How == ECataclysmBodyEnd::Expired)
	{
		// BACKWARDS, AND NO FURTHER THAN ITS BEGINNING, where it is shut.
		float Folds = 0.0f;
		Made->Pose = Shown.GetPose().FoldingUp(*Body, Folds);
		Made->PoseBegan = Folds;
		Made->PoseRuns = -1.0;
	}
	Made->Lasts = SecondsOf(*Body, How);
	Made->SetLifeSpan(Made->Lasts);

	if (Bones)
	{
		USkeletalMeshComponent* const Fallen = NewObject<USkeletalMeshComponent>(Made, NAME_None, RF_Transient);
		Fallen->SetupAttachment(Made->GetRootComponent());
		Fallen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Fallen->SetGenerateOverlapEvents(false);
		Fallen->SetSkeletalMeshAsset(Bones->GetSkeletalMeshAsset());
		Fallen->RegisterComponent();
		Fallen->SetWorldTransform(Bones->GetComponentTransform());
		for (int32 Slot = 0; Slot < Bones->GetNumMaterials(); ++Slot)
		{
			Fallen->SetMaterial(Slot, Bones->GetMaterial(Slot));
		}
		FCataclysmMinionBodies::TellTheMaterials(*Fallen, FCataclysmMinionBodies::FallsAtNumber, static_cast<float>(World->GetTimeSeconds()));
		UCataclysmCreatureAnimInstance::UseOn(Fallen);
		UCataclysmCreatureAnimInstance::LetBonesLeaveTheirPlaces(Fallen);
		UCataclysmCreatureAnimInstance::LetTheHandKeepItsWeapon(Fallen);
		// ONE THAT EXPLODES HAS NO FALLING CLIP: it stops as it stands and is drawn together.
		const TCHAR* const Path = How == ECataclysmBodyEnd::Explodes ? Body->Clips.Waits : Body->Clips.FallsApart;
		if (UAnimSequence* const Clip = FCataclysmReadyAssets::Get<UAnimSequence>(Path))
		{
			// WHOLE WITHIN THE TIME IT IS SEEN.
			UCataclysmCreatureAnimInstance::PlayLoop(Fallen, Clip, /*bLooping=*/false,
													 FMath::Max(1.0f, Clip->GetPlayLength() / Made->Lasts));
		}
		UCataclysmCreatureAnimInstance::ShowTheFirstMoment(Fallen);
		Made->Skeletal = Fallen;
		Made->SkeletalBegan = Fallen->GetComponentTransform();
		return Made;
	}

	for (int32 Index = 0; Index < Shown.GetParts().Num(); ++Index)
	{
		const UStaticMeshComponent* const Was = Shown.GetParts()[Index];
		const FCataclysmBodyPart& Part = Body->Parts[Index];
		// WHAT IS NOT SEEN NOW IS LEFT OUT, but for what a trap going off still brings up.
		if (!Was || (!Shown.PartIsSeenNow(Index) && Part.SetOff != ECataclysmBodyPartSetOff::RisesRoundTheEnemy))
		{
			continue;
		}
		UStaticMeshComponent* const Left = FCataclysmMinionBodies::MakePart(*Made, *Made->GetRootComponent(), Part, NAME_None);
		if (!Left)
		{
			continue;
		}
		for (int32 Slot = 0; Slot < Was->GetNumMaterials(); ++Slot)
		{
			Left->SetMaterial(Slot, Was->GetMaterial(Slot));
		}
		Made->Parts.Add(Left);
		Made->Which.Add(Index);
	}
	Made->ShowAfter(0.0f);
	return Made;
}

void ACataclysmBodyRemains::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ShowAfter(GetGameTimeSinceCreation());
}

void ACataclysmBodyRemains::ShowAfter(float Seconds)
{
	const float Share = Lasts > 0.0f ? Seconds / Lasts : 1.0f;
	const FVector Middle = GetActorLocation();
	const double Time = PoseRuns < 0.0 ? FMath::Max(0.0, PoseBegan + PoseRuns * Seconds) : PoseBegan + PoseRuns * Seconds;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		const FTransform From = Pose.PlaceOf(Body, Which[Index], Time) * StoodAt;
		Parts[Index]->SetWorldTransform(PlaceOf(From, Middle, Index, How, Share));
		Parts[Index]->SetVisibility(Pose.IsSeen(Body, Which[Index], Time));
	}
	if (Skeletal && How == ECataclysmBodyEnd::Explodes)
	{
		Skeletal->SetWorldTransform(PlaceOf(SkeletalBegan, Middle, 0, How, Share));
	}
}
