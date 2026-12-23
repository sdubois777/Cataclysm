// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmVoidForm.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace CataclysmVoidFormFile
{
	struct FFiles
	{
		const TCHAR* Model;
		const TCHAR* Material;
	};

	/** In the order of `ECataclysmVoidForm`. Null for one that is not made yet; one whose files are not there is left out. */
	constexpr FFiles Files[] = {
		{TEXT("/Game/Effects/Meshes/SM_Void_Threads.SM_Void_Threads"), TEXT("/Game/Effects/Materials/M_Void_Threads.M_Void_Threads")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Tear.SM_Void_Tear"), TEXT("/Game/Effects/Materials/M_Void_Tear.M_Void_Tear")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Hole.SM_Void_Hole"), TEXT("/Game/Effects/Materials/M_Void_Hole.M_Void_Hole")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Arm.SM_Void_Arm"), TEXT("/Game/Effects/Materials/M_Void_Arm.M_Void_Arm")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Eye.SM_Void_Eye"), TEXT("/Game/Effects/Materials/M_Void_Eye.M_Void_Eye")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Mouth.SM_Void_Mouth"), TEXT("/Game/Effects/Materials/M_Void_Mouth.M_Void_Mouth")},
		{TEXT("/Game/Effects/Meshes/SM_Void_Shards.SM_Void_Shards"), TEXT("/Game/Effects/Materials/M_Void_Shards.M_Void_Shards")},
	};
	static_assert(UE_ARRAY_COUNT(Files) == static_cast<int32>(ECataclysmVoidForm::Count));

	const FName BornAt(TEXT("BornAt"));
	const FName ClosesAt(TEXT("ClosesAt"));
	const FName Violet(TEXT("Violet"));

	const FFiles& Of(ECataclysmVoidForm Form)
	{
		return Files[static_cast<int32>(Form)];
	}

	bool IsReady(ECataclysmVoidForm Form)
	{
		return Of(Form).Model && FCataclysmReadyAssets::Find(Of(Form).Model) && FCataclysmReadyAssets::Find(Of(Form).Material);
	}

	/** Which way the game's camera looks, or its usual way when there is none. */
	FVector CameraLooks(const UWorld& World)
	{
		const APlayerController* Controller = World.GetFirstPlayerController();
		return Controller && Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetCameraRotation().Vector()
															 : FRotator(-60.0f, 0.0f, 0.0f).Vector();
	}

	/** Where one stands and which way round. */
	FTransform Stands(const UWorld& World, const FCataclysmVoidFormAsk& Ask)
	{
		FVector At = Ask.At;
		if (Ask.Form == ECataclysmVoidForm::Tear)
		{
			// ALONG ITS LINE, AND ITS OPEN SIDE TO THE CAMERA as far as the line allows: seen from the edge a tear is a line.
			const FVector Along = (Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			return FTransform(FRotationMatrix::MakeFromXY(Along, -CameraLooks(World)).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Threads)
		{
			return FTransform((Ask.Toward - Ask.At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Eye)
		{
			// HALF WAY BETWEEN WHAT IT WATCHES AND THE CAMERA: of an eye that looks straight down one would see only the back.
			const FVector Camera = -CameraLooks(World);
			const FVector Looks = ((Ask.Toward - Ask.At).GetSafeNormal() + Camera).GetSafeNormal(UE_SMALL_NUMBER, Camera);
			return FTransform(FRotationMatrix::MakeFromXZ(Looks, FVector::UpVector).ToQuat(), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Mouth)
		{
			// TILTED UP: the camera looks steeply down, and of a mouth that looks level ahead it would see only the back.
			constexpr float UpDegrees = 40.0f;
			const FVector Ahead = (Ask.Toward - Ask.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
			return FTransform(FRotator(UpDegrees, Ahead.Rotation().Yaw, 0.0f), At);
		}
		if (Ask.Form == ECataclysmVoidForm::Shards)
		{
			return FTransform(At);
		}
		float FloorZ = 0.0f;
		if (CataclysmEffectPlacement::FloorSurfaceUnder(&World, At, FloorZ))
		{
			At.Z = FloorZ;
		}
		if (Ask.Form == ECataclysmVoidForm::Hole)
		{
			// UNTURNED: its material takes the world's directions for its own.
			return FTransform(At);
		}
		return FTransform(
			FRotationMatrix::MakeFromXZ((Ask.Toward - Ask.At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector), FVector::UpVector)
				.ToQuat(),
			At);
	}
}

ACataclysmVoidForm::ACataclysmVoidForm()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
}

bool ACataclysmVoidForm::IsBuilt(ECataclysmVoidForm Form)
{
	return Form < ECataclysmVoidForm::Count && CataclysmVoidFormFile::Of(Form).Model != nullptr;
}

TArray<FString> ACataclysmVoidForm::FilesOf(TConstArrayView<ECataclysmVoidForm> Forms)
{
	TArray<FString> Files;
	for (const ECataclysmVoidForm Form : Forms)
	{
		if (IsBuilt(Form))
		{
			Files.AddUnique(CataclysmVoidFormFile::Of(Form).Model);
			Files.AddUnique(CataclysmVoidFormFile::Of(Form).Material);
		}
	}
	return Files;
}

ACataclysmVoidForm* ACataclysmVoidForm::Show(AActor& User, TConstArrayView<FCataclysmVoidFormAsk> Asks, AActor* Follows)
{
	using namespace CataclysmVoidFormFile;
	UWorld* World = User.GetWorld();
	const FCataclysmVoidFormAsk* First =
		Asks.FindByPredicate([](const FCataclysmVoidFormAsk& Ask) { return IsBuilt(Ask.Form) && IsReady(Ask.Form); });
	if (!World || !First)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// NOT OWNED BY THE USER: a trap that is used up as it casts must not take them along.
	ACataclysmVoidForm* Made = World->SpawnActor<ACataclysmVoidForm>(StaticClass(), FTransform(First->At), Parameters);
	if (!Made)
	{
		return nullptr;
	}
	float LongestSeconds = 0.0f;
	bool bOneStays = false;
	for (const FCataclysmVoidFormAsk& Ask : Asks)
	{
		UInstancedStaticMeshComponent* Part = IsBuilt(Ask.Form) && IsReady(Ask.Form) ? Made->PartFor(Ask.Form) : nullptr;
		if (!Part)
		{
			continue;
		}
		// FROM THIS ACTOR: the component is not in the world yet and does not know where it stands.
		const int32 Added = Part->AddInstance(Stands(*World, Ask).GetRelativeTransform(Made->GetActorTransform()), /*bWorldSpace=*/false);
		// THREADS ARE AS LONG AS THEIR WAY, whatever was said.
		const float LongCm =
			Ask.Form == ECataclysmVoidForm::Threads ? static_cast<float>(FVector::Dist(Ask.At, Ask.Toward)) : Ask.LengthCm;
		const float Told[] = {Ask.LateSeconds, Ask.Seconds, FMath::FRand(), LongCm, Ask.SizeCm, Ask.Bend, Ask.SeeThrough};
		static_assert(UE_ARRAY_COUNT(Told) == NumbersEach);
		Part->SetCustomData(Added, MakeArrayView(Told), /*bMarkRenderStateDirty=*/false);
		bOneStays |= Ask.Seconds <= 0.0f;
		LongestSeconds = FMath::Max(LongestSeconds, Ask.LateSeconds + Ask.Seconds);
	}
	for (UInstancedStaticMeshComponent* Part : Made->Parts)
	{
		if (Part)
		{
			// THE INSTANCES FIRST AND THE COMPONENT INTO THE WORLD AFTER, so that it is built once.
			Part->RegisterComponent();
		}
	}
	if (Follows)
	{
		Made->AttachToActor(Follows, FAttachmentTransformRules::KeepWorldTransform);
	}
	if (!bOneStays)
	{
		Made->SetLifeSpan(LongestSeconds + 0.1f);
	}
	return Made;
}

UInstancedStaticMeshComponent* ACataclysmVoidForm::PartFor(ECataclysmVoidForm Form)
{
	using namespace CataclysmVoidFormFile;
	Parts.SetNum(static_cast<int32>(ECataclysmVoidForm::Count));
	TObjectPtr<UInstancedStaticMeshComponent>& Part = Parts[static_cast<int32>(Form)];
	if (!Part)
	{
		Part = NewObject<UInstancedStaticMeshComponent>(this);
		Part->SetupAttachment(GetRootComponent());
		Part->SetStaticMesh(FCataclysmReadyAssets::Get<UStaticMesh>(Of(Form).Model));
		// ONLY A LOOK: it stops nobody and nothing stands on it.
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetNumCustomDataFloats(NumbersEach);
		UMaterialInstanceDynamic* Paint =
			UMaterialInstanceDynamic::Create(FCataclysmReadyAssets::Get<UMaterialInterface>(Of(Form).Material), this);
		if (Paint)
		{
			Paint->SetScalarParameterValue(BornAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
			FLinearColor Primary;
			FLinearColor Secondary;
			if (UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
			{
				Paint->SetVectorParameterValue(Violet, Primary);
			}
			Part->SetMaterial(0, Paint);
			Paints.Add(Paint);
		}
	}
	return Part;
}

void ACataclysmVoidForm::Close()
{
	if (bClosing)
	{
		return;
	}
	bClosing = true;
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		Paint->SetScalarParameterValue(CataclysmVoidFormFile::ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
	}
	SetLifeSpan(ClosingSeconds);
}

int32 ACataclysmVoidForm::CountOf(ECataclysmVoidForm Form) const
{
	const UInstancedStaticMeshComponent* Part = DrawnWith(Form);
	return Part ? Part->GetInstanceCount() : 0;
}

const UInstancedStaticMeshComponent* ACataclysmVoidForm::DrawnWith(ECataclysmVoidForm Form) const
{
	return Parts.IsValidIndex(static_cast<int32>(Form)) ? Parts[static_cast<int32>(Form)].Get() : nullptr;
}
