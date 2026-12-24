// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmClingingVoidlings.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Algo/Count.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

static_assert(UCataclysmClingingVoidlings::Places == UCataclysmDungeonModifierEffects::VoidParasiteMostStacks,
			  "The player can carry more or fewer voidlings than there are places to draw them.");

namespace CataclysmClingingVoidlings
{
	/**
	 * A place: a point between two bones of the player's body, how thick the body is there, which way it is out of the body and
	 * which way the creature's head points. The two directions are as the player's mesh stands: its front is +Y, its left +X.
	 */
	struct FPlace
	{
		const TCHAR* Bone;
		const TCHAR* Towards;
		float Share;
		float ThickCm;
		FVector Out;
		FVector Up;
	};

	/** THE COORDINATING SESSION'S FIVE, 2026-12-23: "back, left shoulder, right hip, left thigh, right upper arm". */
	const FPlace All[UCataclysmClingingVoidlings::Places] = {
		{TEXT("spine_04"), TEXT("spine_05"), 0.0f, 22.0f, FVector(-0.15, -1.0, 0.0), FVector(0.15, 0.0, 1.0)},
		{TEXT("upperarm_l"), TEXT("lowerarm_l"), 0.05f, 8.0f, FVector(0.45, -0.55, 0.7), FVector(-0.7, 0.2, 0.6)},
		{TEXT("thigh_r"), TEXT("calf_r"), 0.08f, 11.0f, FVector(-1.0, -0.35, 0.1), FVector(0.1, 0.0, 1.0)},
		{TEXT("thigh_l"), TEXT("calf_l"), 0.55f, 8.5f, FVector(0.75, 0.65, 0.0), FVector(0.0, 0.0, 1.0)},
		{TEXT("upperarm_r"), TEXT("lowerarm_r"), 0.6f, 5.5f, FVector(-0.7, 0.45, 0.5), FVector(0.5, 0.0, 0.85)},
	};

	/** Where the creature's belly lies before its own middle while it holds, in cm at the size it is made in. */
	constexpr float BellyCm = 15.0f;
	/** How high its middle runs, at that size: the spring begins there, and its clip has its middle at nought. */
	constexpr float RunsAtCm = 50.0f;
}

const TCHAR* UCataclysmClingingVoidlings::DryingSkinPath =
	TEXT("/Game/Creatures/Voidling/M_Voidling_Dries.M_Voidling_Dries");

UCataclysmClingingVoidlings::UCataclysmClingingVoidlings()
{
	PrimaryComponentTick.bCanEverTick = true;
	// AFTER THE PLAYER'S BODY has moved for this frame, or a body flying at a place would trail behind it.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

FName UCataclysmClingingVoidlings::BoneOf(int32 Place)
{
	return FName(CataclysmClingingVoidlings::All[Place].Bone);
}

int32 UCataclysmClingingVoidlings::Holding() const
{
	return static_cast<int32>(Algo::CountIf(All, [](const FOne& One) { return One.Does != EDoes::LetsGo; }));
}

int32 UCataclysmClingingVoidlings::Falling() const
{
	return All.Num() - Holding();
}

void UCataclysmClingingVoidlings::Springs(const FTransform& From, USkeletalMesh* Body)
{
	Waiting.Add({From, Body});
}

void UCataclysmClingingVoidlings::LetGo()
{
	bToldToLetGo = true;
}

USkeletalMeshComponent* UCataclysmClingingVoidlings::PlayersBody() const
{
	const ACharacter* Player = Cast<ACharacter>(GetOwner());
	return Player ? Player->GetMesh() : nullptr;
}

TArray<FString> UCataclysmClingingVoidlings::WhatClings()
{
	return {ACataclysmVoidlingCharacter::OwnClipPath(TEXT("Cling_Spring")), ACataclysmVoidlingCharacter::OwnClipPath(TEXT("Cling")),
			ACataclysmVoidlingCharacter::OwnClipPath(TEXT("Cling_LetGo")), DryingSkinPath};
}

bool UCataclysmClingingVoidlings::LoadClips()
{
	const auto Load = [](TObjectPtr<UAnimSequence>& Clip, const TCHAR* Name)
	{
		if (!Clip)
		{
			Clip = FCataclysmReadyAssets::Get<UAnimSequence>(*ACataclysmVoidlingCharacter::OwnClipPath(Name));
		}
		return Clip != nullptr;
	};
	return Load(SpringClip, TEXT("Cling_Spring")) && Load(HoldClip, TEXT("Cling")) && Load(LetGoClip, TEXT("Cling_LetGo"));
}

bool UCataclysmClingingVoidlings::FindThePlaces()
{
	const USkeletalMeshComponent* Player = PlayersBody();
	const USkeletalMesh* Mesh = Player ? Player->GetSkeletalMeshAsset() : nullptr;
	if (!Mesh)
	{
		return false;
	}
	if (PlacesFoundOn.Get() == Mesh)
	{
		return true;
	}
	const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
	const auto Where = [&Bones](const TCHAR* Name, FTransform& Out)
	{
		int32 Bone = Bones.FindBoneIndex(FName(Name));
		if (Bone == INDEX_NONE)
		{
			return false;
		}
		Out = FTransform::Identity;
		for (; Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			Out = Out * Bones.GetRefBonePose()[Bone];
		}
		return true;
	};
	const float Size = ACataclysmVoidlingCharacter::VoidlingMeshScale * DrawnIn;
	for (int32 Place = 0; Place < Places; ++Place)
	{
		const CataclysmClingingVoidlings::FPlace& One = CataclysmClingingVoidlings::All[Place];
		FTransform Bone;
		FTransform Next;
		if (!Where(One.Bone, Bone) || !Where(One.Towards, Next))
		{
			return false;
		}
		const FVector Middle = FMath::Lerp(Bone.GetLocation(), Next.GetLocation(), One.Share);
		const FVector Out = One.Out.GetSafeNormal();
		// ITS FRONT, +Y, TOWARDS THE LIMB, and its belly on the skin.
		const FQuat Faces = FRotationMatrix::MakeFromYZ(-Out, One.Up).ToQuat();
		const FTransform Held(Faces, Middle + Out * (One.ThickCm - CataclysmClingingVoidlings::BellyCm * Size), FVector(Size));
		OnTheBone[Place] = Held.GetRelativeTransform(Bone);
	}
	PlacesFoundOn = const_cast<USkeletalMesh*>(Mesh);
	return true;
}

FTransform UCataclysmClingingVoidlings::HeldAt(int32 Place) const
{
	return OnTheBone[Place] * PlayersBody()->GetSocketTransform(BoneOf(Place));
}

int32 UCataclysmClingingVoidlings::NextPlace()
{
	for (int32 Place = 0; Place < Places; ++Place)
	{
		if (!All.ContainsByPredicate([Place](const FOne& One) { return One.Place == Place && One.Does != EDoes::LetsGo; }))
		{
			return Place;
		}
	}
	// ALL FIVE HOLD: each in turn is replaced.
	return Turn++ % Places;
}

bool UCataclysmClingingVoidlings::Add(const FSpring* Spring)
{
	AActor* Owner = GetOwner();
	USkeletalMesh* Body = Spring ? Spring->Body.Get() : nullptr;
	if (!Body)
	{
		const TArray<const TCHAR*>& Paths = ACataclysmVoidlingCharacter::OwnBodyMeshPaths();
		Body = FCataclysmReadyAssets::Get<USkeletalMesh>(Paths[BodiesMade % Paths.Num()]);
	}
	if (!Owner || !Body || !LoadClips() || !FindThePlaces())
	{
		return false;
	}
	++BodiesMade;
	USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(Owner, NAME_None, RF_Transient);
	Mesh->SetSkeletalMesh(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->bReceivesDecals = false;
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->RegisterComponent();
	if (UCataclysmCreatureAnimInstance* Moves = UCataclysmCreatureAnimInstance::UseOn(Mesh))
	{
		Moves->LoopBlendSeconds = 0.08f;
		Moves->bTentaclesTrail = true;
	}

	FOne One;
	One.Body = Mesh;
	One.Place = NextPlace();
	if (Spring)
	{
		One.Does = EDoes::Springs;
		// ITS CLIP HAS ITS MIDDLE AT NOUGHT, and the one that ran had its feet there.
		One.From = Spring->From;
		One.From.AddToTranslation(FVector(0.0, 0.0, CataclysmClingingVoidlings::RunsAtCm * Spring->From.GetScale3D().Z));
		Mesh->SetWorldTransform(One.From);
		UCataclysmCreatureAnimInstance::PlayLoop(Mesh, SpringClip, /*bLooping=*/false);
	}
	else
	{
		Hold(One);
	}
	All.Add(One);
	return true;
}

void UCataclysmClingingVoidlings::Hold(FOne& One)
{
	// THE ONE WHOSE PLACE IT TAKES is gone only now, not while this one was still in the air.
	for (int32 Index = All.Num() - 1; Index >= 0; --Index)
	{
		if (All[Index].Place == One.Place && All[Index].Does == EDoes::Holds && All[Index].Body != One.Body)
		{
			if (USkeletalMeshComponent* Old = All[Index].Body.Get())
			{
				Old->DestroyComponent();
			}
			All[Index].Body = nullptr;
		}
	}
	One.Does = EDoes::Holds;
	One.Seconds = 0.0f;
	if (USkeletalMeshComponent* Mesh = One.Body.Get())
	{
		Mesh->AttachToComponent(PlayersBody(), FAttachmentTransformRules::KeepWorldTransform, BoneOf(One.Place));
		Mesh->SetWorldTransform(HeldAt(One.Place));
		// NOT ALL OF THEM AT ONCE: each gnaws at a slightly different speed.
		UCataclysmCreatureAnimInstance::PlayLoop(Mesh, HoldClip, /*bLooping=*/true, 0.85f + 0.08f * One.Place);
	}
}

void UCataclysmClingingVoidlings::Remove(int32 Index)
{
	if (USkeletalMeshComponent* Mesh = All[Index].Body.Get())
	{
		Mesh->DestroyComponent();
	}
	All.RemoveAt(Index);
}

void UCataclysmClingingVoidlings::Follow(int32 Count, float DeltaSeconds)
{
	const int32 Wanted = FMath::Clamp(Count, 0, Places);
	const UWorld* World = GetWorld();

	// THE GAME TOOK THEM OFF: every one lets go where it is. NOBODY TOOK THEM OFF and there are none: the floor ended.
	if (Wanted == 0)
	{
		for (int32 Index = All.Num() - 1; Index >= 0; --Index)
		{
			FOne& One = All[Index];
			if (One.Does == EDoes::LetsGo)
			{
				continue;
			}
			USkeletalMeshComponent* Mesh = One.Body.Get();
			if (!bToldToLetGo || !Mesh)
			{
				Remove(Index);
				continue;
			}
			One.Does = EDoes::LetsGo;
			One.Seconds = 0.0f;
			Mesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			const FVector Away = (Mesh->GetComponentLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
			One.Falls = Away * 90.0 + FVector(0.0, 0.0, 60.0);
			UCataclysmCreatureAnimInstance::PlayLoop(Mesh, LetGoClip, /*bLooping=*/false);
			UMaterialInterface* Dries = FCataclysmReadyAssets::Get<UMaterialInterface>(DryingSkinPath);
			UMaterialInstanceDynamic* Skin = Dries ? Mesh->CreateDynamicMaterialInstance(0, Dries) : nullptr;
			if (Skin && World)
			{
				Skin->SetScalarParameterValue(TEXT("DriedAt"), World->GetTimeSeconds());
			}
		}
		Waiting.Reset();
	}
	bToldToLetGo = false;

	// THOSE THAT SPRANG, and for any the count has besides, one that holds already: a loaded save, or one whose files were
	// still on their way.
	for (const FSpring& Spring : Waiting)
	{
		Add(&Spring);
	}
	Waiting.Reset();
	while (Holding() < Wanted && Add(nullptr))
	{
	}

	const float FloorZ = PlayersBody() ? static_cast<float>(PlayersBody()->GetComponentLocation().Z) : 0.0f;
	for (int32 Index = All.Num() - 1; Index >= 0; --Index)
	{
		FOne& One = All[Index];
		USkeletalMeshComponent* Mesh = One.Body.Get();
		if (!Mesh)
		{
			All.RemoveAt(Index);
			continue;
		}
		One.Seconds += DeltaSeconds;
		if (One.Does == EDoes::Springs)
		{
			const float Share = FMath::Clamp(One.Seconds / SpringSeconds, 0.0f, 1.0f);
			if (Share >= 1.0f)
			{
				Hold(One);
				continue;
			}
			// AT WHERE THE PLACE IS NOW, for the player runs on. It grows small only at the end, so that it is seen coming.
			const FTransform Goal = HeldAt(One.Place);
			FTransform At;
			At.Blend(One.From, Goal, Share);
			At.SetScale3D(FMath::Lerp(One.From.GetScale3D(), Goal.GetScale3D(), FMath::Square(Share)));
			At.AddToTranslation(FVector(0.0, 0.0, SpringRiseCm * 4.0f * Share * (1.0f - Share)));
			Mesh->SetWorldTransform(At);
		}
		else if (One.Does == EDoes::LetsGo)
		{
			if (One.Seconds >= LetGoSeconds + FallsApartSeconds)
			{
				Remove(Index);
				continue;
			}
			// IT FALLS TO THE PLAYER'S OWN FLOOR and lies there: curled up its middle is about 9 cm over it.
			FVector At = Mesh->GetComponentLocation();
			if (At.Z > FloorZ + 9.0)
			{
				One.Falls.Z -= 980.0 * DeltaSeconds;
				At += One.Falls * DeltaSeconds;
				At.Z = FMath::Max(At.Z, FloorZ + 9.0);
				Mesh->SetWorldLocation(At);
			}
		}
	}
}

void UCataclysmClingingVoidlings::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!ACataclysmVoidlingCharacter::WearsItsOwnBody())
	{
		Waiting.Reset();
		bToldToLetGo = false;
		if (!All.IsEmpty())
		{
			Follow(0, DeltaTime);
		}
		return;
	}
	const UWorld* World = GetWorld();
	const ACataclysmDungeonGameMode* Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
	const int32 Count = Mode ? Mode->VoidParasiteStacksHeld() : 0;
	if (Count > 0 || !All.IsEmpty() || !Waiting.IsEmpty())
	{
		Follow(Count, DeltaTime);
	}
	bToldToLetGo = false;
}

void UCataclysmClingingVoidlings::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	while (!All.IsEmpty())
	{
		Remove(All.Num() - 1);
	}
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}
