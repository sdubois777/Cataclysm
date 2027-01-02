// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPlayerBodies.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmSkillMovements.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/MorphTarget.h"
#include "AnimationRuntime.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmPlayerHandsAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "DynamicRHI.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkyLight.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace CataclysmPlayerBodies
{
	const TCHAR* const Folder = TEXT("/Game/PlayerBodies");

	bool IsAFingerBone(const FName Bone)
	{
		const FString Name = Bone.ToString();
		for (const TCHAR* const Finger : {TEXT("thumb_"), TEXT("index_"), TEXT("middle_"), TEXT("ring_"), TEXT("pinky_")})
		{
			if (Name.StartsWith(Finger))
			{
				return true;
			}
		}
		return false;
	}

	FRestPose RestPoseAgainst(const USkeletalMesh& Mesh, const USkeletalMesh& Like)
	{
		FRestPose Found;
		const FReferenceSkeleton& Mine = Mesh.GetRefSkeleton();
		const FReferenceSkeleton& Theirs = Like.GetRefSkeleton();
		TArray<FTransform> MineAt;
		TArray<FTransform> TheirsAt;
		FAnimationRuntime::FillUpComponentSpaceTransforms(Mine, Mine.GetRefBonePose(), MineAt);
		FAnimationRuntime::FillUpComponentSpaceTransforms(Theirs, Theirs.GetRefBonePose(), TheirsAt);
		Found.Bones = Mine.GetNum();
		for (int32 Bone = 0; Bone < Mine.GetNum(); ++Bone)
		{
			const FName Name = Mine.GetBoneName(Bone);
			const int32 Other = Theirs.FindBoneIndex(Name);
			if (Other == INDEX_NONE)
			{
				++Found.Missing;
				continue;
			}
			const float Cm = FVector::Dist(MineAt[Bone].GetLocation(), TheirsAt[Other].GetLocation());
			const float Degrees = FMath::RadiansToDegrees(MineAt[Bone].GetRotation().AngularDistance(TheirsAt[Other].GetRotation()));
			if (IsAFingerBone(Name))
			{
				if (Cm > Found.FingersCm)
				{
					Found.FingersCm = Cm;
					Found.FarthestFinger = Name;
				}
			}
			else if (Cm > Found.FarthestCm)
			{
				Found.FarthestCm = Cm;
				Found.Farthest = Name;
			}
			if (Degrees > Found.MostTurnedDegrees)
			{
				Found.MostTurnedDegrees = Degrees;
				Found.MostTurned = Name;
			}
		}
		return Found;
	}
}

// A NAME OF ITS OWN rather than none: several files are compiled as one, and this one's `Quit`, `Tick` and `Begin` are common names.
namespace CataclysmPlayerBodiesFilm
{
	using namespace CataclysmPlayerBodies;

	const TCHAR* const Grey = TEXT("Grey");
	const TCHAR* const HairSlots[] = {TEXT("Hair"), TEXT("Beard"), TEXT("Mustache")};
	constexpr int32 FramesPerSecond = 30;
	constexpr int32 BuildCount = 6;
	constexpr float RowStepCm = 130.0f;
	/** Pictures a still of the look waits after the camera moved. Epic's hair lets a pattern of dots through at the cards' edges, which the
	 *  engine's anti-aliasing takes away over several pictures; a still asked after six of them showed the dots (2026-12-30). */
	constexpr int32 LookStillFrames = 40;
	/** The game's camera: sixty degrees down, 8 m away, 90 degrees wide (`CataclysmPlayerCharacter.cpp`). */
	constexpr float GameCameraCm = 800.0f;
	/** A foot stands while its ball is no higher than this over the lowest it comes in the walk. */
	constexpr float StandsWithinCm = 1.5f;
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)
	const TCHAR* const OneHandedSwings[3] = {OURS("Sword_CutLeft"), OURS("Sword_CutRight"), OURS("Sword_Cut_Up")};
#undef OURS

	/** A part of the body as a stick with a thickness, for telling at rest which skin belongs to it. */
	struct FLimb
	{
		const TCHAR* From;
		const TCHAR* To;
		float ThickCm;
	};
	enum ELimb { Chest, Belly, Head, UpperArmL, UpperArmR, ForearmL, ForearmR, HandL, HandR, ThighL, ThighR, CalfL, CalfR, FootL, FootR, LimbCount };
	const FLimb Limbs[LimbCount] = {{TEXT("spine_03"), TEXT("neck_01"), 15.0f},	   {TEXT("pelvis"), TEXT("spine_03"), 15.0f},
									{TEXT("neck_01"), TEXT("head"), 9.0f},		   {TEXT("upperarm_l"), TEXT("lowerarm_l"), 5.0f},
									{TEXT("upperarm_r"), TEXT("lowerarm_r"), 5.0f}, {TEXT("lowerarm_l"), TEXT("hand_l"), 4.0f},
									{TEXT("lowerarm_r"), TEXT("hand_r"), 4.0f},	   {TEXT("hand_l"), TEXT("middle_01_l"), 4.0f},
									{TEXT("hand_r"), TEXT("middle_01_r"), 4.0f},   {TEXT("thigh_l"), TEXT("calf_l"), 8.0f},
									{TEXT("thigh_r"), TEXT("calf_r"), 8.0f},	   {TEXT("calf_l"), TEXT("foot_l"), 5.5f},
									{TEXT("calf_r"), TEXT("foot_r"), 5.5f},		   {TEXT("foot_l"), TEXT("ball_l"), 5.0f},
									{TEXT("foot_r"), TEXT("ball_r"), 5.0f}};
	/** Where skin can go through skin: the limb whose skin is gone into, and the two limbs (left and right) that go into it. */
	struct FFold
	{
		const TCHAR* Name;
		ELimb Into[2];
		ELimb Goes[2];
	};

	/** One body in the world, and what was measured on it. */
	struct FFigure
	{
		FString Name;
		TWeakObjectPtr<ACharacter> Body;
		TWeakObjectPtr<UStaticMeshComponent> Weapon;
		/** The skin's points of each limb, told apart once, at rest. */
		TArray<int32> Skin[LimbCount];
		/** Where the balls of both feet were, and the skin's lowest point over the floor, in each frame of a run: the second of each.
		 *  The first of each was the walk's, and no film walks any more. */
		TArray<FVector> Balls[2][2];
		TArray<float> Lowest[2];
	};

	USkeletalMesh* MeshOf(const FString& Name, const TCHAR* const Hair = nullptr)
	{
		if (Name == Grey)
		{
			return Hair ? nullptr : LoadObject<USkeletalMesh>(nullptr, ACataclysmPlayerCharacter::BodyMeshPath);
		}
		const FString Asset = Hair ? FString::Printf(TEXT("SKM_%s_%s"), *Name, Hair) : FString::Printf(TEXT("SKM_%s"), *Name);
		const FString Package = FString::Printf(TEXT("%s/%s/%s"), Folder, *Name, *Asset);
		return FPackageName::DoesPackageExist(Package) ? LoadObject<USkeletalMesh>(nullptr, *(Package + TEXT(".") + Asset)) : nullptr;
	}

	/** A body on the floor at `OnTheFloor`, with its hair, moved by the player's own animation blueprint. Null when its mesh is not there. */
	ACharacter* Stand(UWorld& World, const FString& Name, const FVector& OnTheFloor, const float Yaw)
	{
		USkeletalMesh* const Skin = MeshOf(Name);
		if (!Skin)
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: %s has no mesh under %s"), *Name, Folder);
			return nullptr;
		}
		const ACataclysmPlayerCharacter* const Player = GetDefault<ACataclysmPlayerCharacter>();
		const float Half = Player->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACharacter* const Body =
			World.SpawnActor<ACharacter>(ACharacter::StaticClass(), OnTheFloor + FVector(0.0, 0.0, Half), FRotator(0.0, Yaw, 0.0), How);
		if (!Body)
		{
			return nullptr;
		}
		Body->GetCapsuleComponent()->SetCapsuleSize(ACataclysmPlayerCharacter::CapsuleRadiusCm(), Half);
		// THEY STAND AND WALK SIDE BY SIDE, and must not push each other or the player.
		Body->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Body->bUseControllerRotationYaw = false;
		USkeletalMeshComponent* const Mesh = Body->GetMesh();
		// AS THE PLAYER'S: feet on the capsule's bottom, and the engine's quarter turn.
		Mesh->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -Half), FRotator(0.0, -90.0, 0.0));
		Mesh->SetSkeletalMesh(Skin);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// MEASURED WHETHER SEEN OR NOT.
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		if (UClass* const Moves = LoadClass<UAnimInstance>(nullptr, ACataclysmPlayerCharacter::AnimationBlueprintPath))
		{
			Mesh->SetAnimInstanceClass(Moves);
		}
		UCharacterMovementComponent* const Movement = Body->GetCharacterMovement();
		Movement->bRunPhysicsWithNoController = true;
		// A BODY NOBODY STEERS HAS NO WAY OF MOVING UNTIL IT IS GIVEN ONE: the engine gives it only to one that was to move without a
		// controller already when it was made (`ACharacter::PostInitializeComponents`), and moves nobody who has none
		// (`UCharacterMovementComponent::PerformMovement`). In the sliders' first film nobody ran.
		Movement->SetDefaultMovementMode();
		Movement->bOrientRotationToMovement = true;
		Movement->RotationRate = Player->GetCharacterMovement()->RotationRate;
		Movement->MaxWalkSpeed = ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond;
		for (const TCHAR* const Slot : HairSlots)
		{
			if (USkeletalMesh* const Cards = MeshOf(Name, Slot))
			{
				USkeletalMeshComponent* const Worn = NewObject<USkeletalMeshComponent>(Body);
				Worn->SetupAttachment(Mesh);
				Worn->SetSkeletalMesh(Cards);
				Worn->SetLeaderPoseComponent(Mesh);
				Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Worn->RegisterComponent();
			}
		}
		return Body;
	}

	FVector At(const USkeletalMeshComponent& Mesh, const TCHAR* const Bone)
	{
		return Mesh.GetSocketLocation(FName(Bone));
	}

	/**
	 * Something in the right hand: the game's own mesh of `Base` held as the game holds it, or, in a checkout without the bought weapons,
	 * a rod of `RodCm` along the knuckles. `RodCm` 0 empties the hand.
	 */
	void Hold(FFigure& Who, const FName Base, const float RodCm)
	{
		if (UStaticMeshComponent* const Old = Who.Weapon.Get())
		{
			Old->DestroyComponent();
		}
		ACharacter* const Body = Who.Body.Get();
		if (!Body || RodCm <= 0.0f)
		{
			return;
		}
		USkeletalMeshComponent* const Mesh = Body->GetMesh();
		UStaticMeshComponent* const Held = NewObject<UStaticMeshComponent>(Body);
		Held->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Held->SetupAttachment(Mesh, UCataclysmWeaponMeshes::RightHandSocket);
		const UDataTable* const Table = UCataclysmWeaponMeshes::LoadTable();
		float Scale = 1.0f;
		if (UStaticMesh* const Real = UCataclysmWeaponMeshes::MeshFor(Table, Base, Scale))
		{
			Held->SetStaticMesh(Real);
			Held->SetRelativeTransform(UCataclysmWeaponMeshes::GripFor(Table, Base, Scale));
		}
		else if (const USkeletalMeshSocket* const Socket = Mesh->GetSocketByName(UCataclysmWeaponMeshes::RightHandSocket))
		{
			// ALONG THE KNUCKLES, which is where a closed hand's grip lies whatever the socket's own axes are.
			const FReferenceSkeleton& Bones = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
			const int32 Index = Bones.FindBoneIndex(TEXT("index_01_r"));
			const int32 Pinky = Bones.FindBoneIndex(TEXT("pinky_01_r"));
			const int32 Hand = Bones.FindBoneIndex(Socket->BoneName);
			if (Index != INDEX_NONE && Pinky != INDEX_NONE && Hand != INDEX_NONE)
			{
				const FTransform Grip = Socket->GetSocketLocalTransform() * FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Hand);
				const FVector Knuckles = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Index).GetLocation()
										 - FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Pinky).GetLocation();
				const FVector Along = Grip.InverseTransformVectorNoScale(Knuckles.GetSafeNormal());
				Held->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
				Held->SetRelativeLocationAndRotation(Along * (RodCm * 0.5f - RodCm * 0.15f), FRotationMatrix::MakeFromZ(Along).ToQuat());
				Held->SetRelativeScale3D(FVector(0.035, 0.035, RodCm / 100.0f));
			}
		}
		Held->RegisterComponent();
		Who.Weapon = Held;
		// A BODY OF OUR OWN CLOSES THE HAND THAT HOLDS. The grey figure has no such hands.
		CataclysmPlayerFigure::HoldsInItsHands(*Mesh, /*bRight=*/true, /*bLeft=*/false);
	}

	/**
	 * Adds what the morph targets set on `Mesh` move each point by, turned as the point's bones turn it. The engine's
	 * `ComputeSkinnedPositions` knows no morph target, and a body at an end of a slider is measured where it is drawn.
	 */
	void AddTheMorphTargets(const USkeletalMeshComponent& Mesh, const FSkeletalMeshLODRenderData& Level, const FSkinWeightVertexBuffer& Weights, const TArray<FMatrix44f>& Bones,
							TArray<FVector3f>& Points)
	{
		const USkeletalMesh* const Asset = Mesh.GetSkeletalMeshAsset();
		if (!Asset)
		{
			return;
		}
		for (const TObjectPtr<UMorphTarget>& Morph : Asset->GetMorphTargets())
		{
			const float By = Morph ? Mesh.GetMorphTarget(Morph->GetFName()) : 0.0f;
			if (By <= 0.0f)
			{
				continue;
			}
			for (FMorphTargetDeltaIterator Delta = Morph->GetDeltaIteratorForLOD(0); !Delta.AtEnd(); ++Delta)
			{
				const int32 Point = static_cast<int32>(Delta->SourceIdx);
				if (!Points.IsValidIndex(Point))
				{
					continue;
				}
				int32 Section = 0;
				int32 InSection = 0;
				Level.GetSectionFromVertexIndex(Point, Section, InSection);
				const TArray<FBoneIndexType>& Map = Level.RenderSections[Section].BoneMap;
				FVector3f Moved = FVector3f::ZeroVector;
				for (uint32 Influence = 0; Influence < Weights.GetMaxBoneInfluences(); ++Influence)
				{
					// A SHARE IS A WHOLE NUMBER OF 65535 (`UE::AnimationCore::MaxRawBoneWeight`), as the engine's own skinning of a point reads it.
					const float Share = static_cast<float>(Weights.GetBoneWeight(Point, Influence)) / 65535.0f;
					const int32 InMap = static_cast<int32>(Weights.GetBoneIndex(Point, Influence));
					if (Share > 0.0f && Map.IsValidIndex(InMap) && Bones.IsValidIndex(Map[InMap]))
					{
						Moved += Bones[Map[InMap]].TransformVector(Delta->PositionDelta) * Share;
					}
				}
				Points[Point] += Moved * By;
			}
		}
	}

	/** The skin's points where they are now, morph targets and all, in the mesh's own space. False when the mesh's points cannot be read. */
	bool SkinOf(USkeletalMeshComponent& Mesh, TArray<FVector3f>& OutPoints)
	{
		const FSkeletalMeshRenderData* const Render = Mesh.GetSkeletalMeshRenderData();
		const FSkinWeightVertexBuffer* const Weights = Render && !Render->LODRenderData.IsEmpty() ? Mesh.GetSkinWeightBuffer(0) : nullptr;
		if (!Weights)
		{
			return false;
		}
		TArray<FMatrix44f> Bones;
		Mesh.CacheRefToLocalMatrices(Bones);
		USkinnedMeshComponent::ComputeSkinnedPositions(&Mesh, OutPoints, Bones, Render->LODRenderData[0], *Weights);
		AddTheMorphTargets(Mesh, Render->LODRenderData[0], *Weights, Bones, OutPoints);
		return !OutPoints.IsEmpty();
	}

	double FromStick(const FVector& Point, const FVector& From, const FVector& To)
	{
		return FVector::Dist(Point, FMath::ClosestPointOnSegment(Point, From, To));
	}

	/** Which limb each point of the skin belongs to: told at rest, by the nearest of the limbs' sticks, each counted by its own thickness. */
	void TellTheLimbsApart(FFigure& Who)
	{
		const USkeletalMeshComponent* const Mesh = Who.Body.IsValid() ? Who.Body->GetMesh() : nullptr;
		const USkeletalMesh* const Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
		const FSkeletalMeshRenderData* const Render = Mesh ? Mesh->GetSkeletalMeshRenderData() : nullptr;
		if (!Asset || !Render || Render->LODRenderData.IsEmpty())
		{
			return;
		}
		const FReferenceSkeleton& Bones = Asset->GetRefSkeleton();
		FVector Ends[LimbCount][2];
		for (int32 Limb = 0; Limb < LimbCount; ++Limb)
		{
			const int32 From = Bones.FindBoneIndex(Limbs[Limb].From);
			const int32 To = Bones.FindBoneIndex(Limbs[Limb].To);
			if (From == INDEX_NONE || To == INDEX_NONE)
			{
				return;
			}
			Ends[Limb][0] = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, From).GetLocation();
			Ends[Limb][1] = FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, To).GetLocation();
		}
		const FPositionVertexBuffer& Rest = Render->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
		for (uint32 Point = 0; Point < Rest.GetNumVertices(); ++Point)
		{
			const FVector Where(Rest.VertexPosition(Point));
			int32 Nearest = 0;
			double Least = UE_BIG_NUMBER;
			for (int32 Limb = 0; Limb < LimbCount; ++Limb)
			{
				const double Far = FromStick(Where, Ends[Limb][0], Ends[Limb][1]) / Limbs[Limb].ThickCm;
				if (Far < Least)
				{
					Least = Far;
					Nearest = Limb;
				}
			}
			Who.Skin[Nearest].Add(static_cast<int32>(Point));
		}
	}

	/**
	 * How deep the skin of the limb `Goes` lies inside the skin of the limb `Into`, in cm. `Into`'s skin is taken as a tube round its
	 * stick whose width is its own skin's, in pieces 2 cm long and 15 degrees wide; a point of `Goes` that lies nearer to the stick
	 * than that piece's skin does is inside. The fifth of each limb next to the joint the two share is left out: there they are one.
	 * A ROUGH MEASURE, good for laying a body beside the grey figure and not for a number of its own.
	 */
	float SkinThroughSkin(const USkeletalMeshComponent& Mesh, const TArray<FVector3f>& Points, const FFigure& Who, const ELimb Into, const ELimb Goes)
	{
		const FTransform Inverse = Mesh.GetComponentTransform().Inverse();
		const FVector A0 = Inverse.TransformPosition(At(Mesh, Limbs[Into].From));
		const FVector A1 = Inverse.TransformPosition(At(Mesh, Limbs[Into].To));
		const FVector B0 = Inverse.TransformPosition(At(Mesh, Limbs[Goes].From));
		const FVector B1 = Inverse.TransformPosition(At(Mesh, Limbs[Goes].To));
		const double Long = FVector::Dist(A0, A1);
		const double LongGoes = FVector::Dist(B0, B1);
		if (Long < 1.0 || LongGoes < 1.0)
		{
			return 0.0f;
		}
		const FVector Along = (A1 - A0) / Long;
		FVector Side;
		FVector Other;
		Along.FindBestAxisVectors(Side, Other);
		constexpr int32 Round = 24;
		const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(Long / 2.0));
		TArray<FVector2D> Wide; // the sum of the skin's distances from the stick, and how many
		Wide.SetNumZeroed(Pieces * Round);
		const auto PieceOf = [&](const FVector& Point, double& OutFar) -> int32
		{
			const FVector Off = Point - A0;
			const double Up = Off | Along;
			if (Up < 0.2 * Long || Up > 0.8 * Long)
			{
				return INDEX_NONE;
			}
			const FVector Out = Off - Along * Up;
			OutFar = Out.Size();
			const double Angle = FMath::Atan2(Out | Other, Out | Side) + UE_DOUBLE_PI;
			return FMath::Min(Pieces - 1, static_cast<int32>(Up / 2.0)) * Round + FMath::Min(Round - 1, static_cast<int32>(Angle / UE_DOUBLE_TWO_PI * Round));
		};
		for (const int32 Point : Who.Skin[Into])
		{
			double Far = 0.0;
			const int32 Piece = PieceOf(FVector(Points[Point]), Far);
			if (Piece != INDEX_NONE)
			{
				Wide[Piece] += FVector2D(Far, 1.0);
			}
		}
		double Deepest = 0.0;
		for (const int32 Point : Who.Skin[Goes])
		{
			const FVector Where(Points[Point]);
			if (((Where - B0) | (B1 - B0)) / (LongGoes * LongGoes) < 0.2)
			{
				continue;
			}
			double Far = 0.0;
			const int32 Piece = PieceOf(Where, Far);
			if (Piece != INDEX_NONE && Wide[Piece].Y > 0.0)
			{
				Deepest = FMath::Max(Deepest, Wide[Piece].X / Wide[Piece].Y - Far);
			}
		}
		return static_cast<float>(Deepest);
	}

	/** The middle of the palm's skin against the weapon's grip, in cm: the skin within 4.5 cm of the place half way from the wrist to the middle finger's root. */
	float PalmAgainstGrip(const USkeletalMeshComponent& Mesh, const TArray<FVector3f>& Points)
	{
		const FTransform Inverse = Mesh.GetComponentTransform().Inverse();
		const FVector Half = Inverse.TransformPosition((At(Mesh, TEXT("hand_r")) + At(Mesh, TEXT("middle_01_r"))) * 0.5);
		FVector Sum = FVector::ZeroVector;
		int32 Count = 0;
		for (const FVector3f& Point : Points)
		{
			if (FVector::DistSquared(FVector(Point), Half) < 4.5 * 4.5)
			{
				Sum += FVector(Point);
				++Count;
			}
		}
		return Count ? static_cast<float>(FVector::Dist(Sum / Count, Inverse.TransformPosition(Mesh.GetSocketLocation(UCataclysmWeaponMeshes::RightHandSocket)))) : -1.0f;
	}

	/** How far a standing foot slides, over the steps of one walk: the mean of the steps and the worst, in cm. */
	FVector2D FootSlide(const TArray<FVector>& Left, const TArray<FVector>& Right)
	{
		double Sum = 0.0;
		double Worst = 0.0;
		int32 Steps = 0;
		for (const TArray<FVector>* const Ball : {&Left, &Right})
		{
			double Lowest = UE_BIG_NUMBER;
			for (const FVector& Where : *Ball)
			{
				Lowest = FMath::Min(Lowest, Where.Z);
			}
			double Slid = 0.0;
			bool bStood = false;
			for (int32 Frame = 0; Frame <= Ball->Num(); ++Frame)
			{
				const bool bStands = Frame < Ball->Num() && (*Ball)[Frame].Z <= Lowest + StandsWithinCm;
				if (bStands && bStood)
				{
					Slid += FVector::Dist2D((*Ball)[Frame], (*Ball)[Frame - 1]);
				}
				else if (!bStands && bStood)
				{
					Sum += Slid;
					Worst = FMath::Max(Worst, Slid);
					++Steps;
					Slid = 0.0;
				}
				bStood = bStands;
			}
		}
		return Steps ? FVector2D(Sum / Steps, Worst) : FVector2D(-1.0, -1.0);
	}

	// ------------------------------------------------------------------------------------------------ the film

	struct FStep
	{
		/** The picture saved at the step's last frame, and the folder a picture of every frame goes into. Either may be empty. */
		FString Still;
		FString Film;
		int32 Frames = 10;
		TFunction<void()> Begin;
		TFunction<void(int32)> Each;
	};

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACameraActor> Eye;
		FVector Floor = FVector::ZeroVector;
		TArray<FFigure> Row;
		TArray<FStep> Steps;
		int32 Step = INDEX_NONE;
		int32 Frame = 0;
		int32 Waited = 0;
		/** Six people as a look makes them, in the sun and in a dark hall (`-CataclysmPlayerBodiesPeople`): stills only. */
		bool bPeople = false;
		/** Every skin tone, hair colour and eye colour on one face, in both lights (`-CataclysmPlayerBodiesLists`): stills only. */
		bool bLists = false;
		/** Every hairstyle on a head of each sex and every beard on a man's (`-CataclysmPlayerBodiesHairs`): stills only. */
		bool bHairs = false;
		/** The small pictures on the buttons of the character's screen (`-CataclysmPlayerBodiesButtons`): stills only. */
		bool bButtons = false;
		/** People in gear (`-CataclysmPlayerBodiesGear`): stills only. */
		bool bGear = false;
		/** The places of the sliders, each beside the grey figure (`-CataclysmPlayerBodiesSliders`): stills of four moments and a table. */
		bool bSliders = false;
	};
	TUniquePtr<FRun> GRun;

	void Quit(const bool bDone, const FString& Why)
	{
		UE_CLOG(bDone, LogCataclysm, Display, TEXT("PLAYER BODIES: done. %s"), *Why);
		UE_CLOG(!bDone, LogCataclysm, Error, TEXT("PLAYER BODIES FAILED: %s"), *Why);
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Look(FRun& Run, const FVector& From, const FVector& To, const float Wide)
	{
		if (ACameraActor* const Eye = Run.Eye.Get())
		{
			Eye->SetActorLocationAndRotation(From, (To - From).Rotation());
			Eye->GetCameraComponent()->SetFieldOfView(Wide);
		}
	}

	void LookAsTheGame(FRun& Run, const FVector& To)
	{
		Look(Run, To + FVector(-FMath::Cos(FMath::DegreesToRadians(60.0)), 0.0, FMath::Sin(FMath::DegreesToRadians(60.0))) * GameCameraCm, To, 90.0f);
	}

	void Clear(FRun& Run)
	{
		for (FFigure& Who : Run.Row)
		{
			if (ACharacter* const Body = Who.Body.Get())
			{
				Body->Destroy();
			}
		}
		Run.Row.Reset();
	}

	void Play(const FFigure& Who, const TCHAR* const Clip, const bool bDeath)
	{
		USkeletalMeshComponent* const Mesh = Who.Body.IsValid() ? Who.Body->GetMesh() : nullptr;
		UAnimSequenceBase* const Movement = Mesh && Clip ? LoadObject<UAnimSequenceBase>(nullptr, Clip) : nullptr;
		if (!Movement)
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: the clip %s is not there"), Clip ? Clip : TEXT("(none)"));
		}
		else if (bDeath)
		{
			// AS THE PLAYER DIES (`ACataclysmPlayerCharacter::PlayDeathAnimation`): the clip alone, and its last picture
			// held, through the one helper that refuses an additive clip.
			Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			UCataclysmCreatureAnimInstance::PlayLoop(Mesh, Cast<UAnimSequence>(Movement), /*bLooping=*/false);
		}
		else if (UAnimInstance* const Moves = Mesh->GetAnimInstance())
		{
			Moves->PlaySlotAnimationAsDynamicMontage(Movement, ACataclysmPlayerCharacter::AttackSlotName, 0.15f, 0.15f, 1.0f);
		}
	}

	int32 FramesOf(const TCHAR* const Clip)
	{
		const UAnimSequenceBase* const Movement = LoadObject<UAnimSequenceBase>(nullptr, Clip);
		return Movement ? FMath::CeilToInt32(Movement->GetPlayLength() * FramesPerSecond) + 8 : 30;
	}

	void TurnTheRow(FRun& Run, const float Yaw)
	{
		for (const FFigure& Who : Run.Row)
		{
			if (ACharacter* const Body = Who.Body.Get())
			{
				Body->SetActorRotation(FRotator(0.0, Yaw, 0.0));
			}
		}
	}

	/** NOTHING OF THE GAME'S SCREEN LIES OVER A PICTURE: the skill bar's line stood in the lower edge of every picture of the sliders' first film. */
	void NothingOfTheScreen(FRun& Run)
	{
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == Run.World.Get() && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		const APlayerController* const Controller = Run.World->GetFirstPlayerController();
		if (AHUD* const Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	// ------------------------------------------------------------------------------------------------ the people

	/** One of the people of the first sheet (`-CataclysmPlayerBodiesPeople`): a face, a place of the sliders, and what a look chooses. */
	struct FPerson
	{
		const TCHAR* Face;
		int32 HeightCm;
		float Weight;
		float Muscle;
		const TCHAR* Hair;
		const TCHAR* HairColour;
		const TCHAR* Beard;
		const TCHAR* SkinTone;
		const TCHAR* EyeColour;
	};

	/**
	 * SIX DIFFERENT PEOPLE: every face once, each at another place of the sliders, with another hair, hair colour, skin and eye colour.
	 * The third man has the beard. (His hair was the buzz cut, paint in the skin alone, until the four hairstyles without cards left
	 * the list on 2026-12-31.)
	 */
	const FPerson People[] = {
		{TEXT("ManA"), 186, -0.4f, 0.2f, TEXT("S_PulledBack"), TEXT("DarkBlond"), nullptr, TEXT("Tone2"), TEXT("Blue")},
		{TEXT("ManB"), 180, 0.0f, 0.8f, TEXT("S_CurlyFade"), TEXT("Black"), nullptr, TEXT("Tone8"), TEXT("DarkBrown")},
		{TEXT("ManC"), 174, 0.8f, 0.3f, TEXT("S_BrushCut"), TEXT("Brown"), TEXT("LongFull"), TEXT("Tone4"), TEXT("Hazel")},
		{TEXT("WomanA"), 170, -0.5f, 0.0f, TEXT("M_BobStraight"), TEXT("Red"), nullptr, TEXT("Tone1"), TEXT("Green")},
		{TEXT("WomanB"), 177, 0.0f, 0.6f, TEXT("S_Updo"), TEXT("Blond"), nullptr, TEXT("Tone3"), TEXT("Grey")},
		{TEXT("WomanC"), 164, 0.7f, -0.3f, TEXT("M_TwistedBraids"), TEXT("SoftBlack"), nullptr, TEXT("Tone5"), TEXT("Brown")},
	};

	/** The two lights the people are judged in. The hall's lamps stand as the figure stage's do: one warm from the front and the
	 *  picture's left over the head, one cold from behind and above. The camera is at -X here, and the picture's left is -Y. */
	const TCHAR* const PeopleLights[2] = {TEXT("sun"), TEXT("hall")};
	const FVector HallKeyStands(-250.0, -250.0, 330.0);
	const FVector HallRimStands(270.0, 150.0, 370.0);
	// AS THE FIGURE STAGE HAS THEM the two were 105 and 52, and the three palest skins were one white in the game's fixed exposure;
	// at 48 and 30 the palest face was still 235 of 255 where the lamp fell on it, at 30 and 20 it was 224.
	constexpr float HallKeyCandelas = 26.0f;
	constexpr float HallRimCandelas = 18.0f;
	/** Where the sandbox's sun comes from for a person's pictures: the camera's side, from its left, as the hall's warm lamp. */
	constexpr float SunFromFrontLeftYaw = 45.0f;
	/** How far under the head the camera stands for a head's picture: the idle bows the head some seven degrees, and from
	 *  the head's own height the eyes looked at the floor in front of the camera. */
	constexpr double HeadSeenFromUnderCm = 18.0;
	/** What is left of the sky in the hall: the dark side of a face is dark there, and not black. */
	constexpr float HallSky = 0.5f;

	void HallLamp(FRun& Run, const FVector& Stands, const FVector& LooksAt, const FLinearColor& Colour, const float Candelas, const float OuterDegrees)
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector From = Run.Floor + Stands;
		ASpotLight* const Lamp = Run.World->SpawnActor<ASpotLight>(ASpotLight::StaticClass(), From, (Run.Floor + LooksAt - From).Rotation(), How);
		USpotLightComponent* const Light = Lamp ? Cast<USpotLightComponent>(Lamp->GetLightComponent()) : nullptr;
		if (!Light)
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES FAILED: a lamp of the hall could not be made"));
			return;
		}
		Light->SetMobility(EComponentMobility::Movable);
		// THE LAMP'S OWN LIGHT LOOKS DOWN from its actor (a spot light's component is turned -90 degrees in it), so the actor's
		// turn is not where the light goes: the first take lit two pools of floor beside the person and left the person black.
		Light->SetWorldRotation((Run.Floor + LooksAt - From).Rotation());
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Candelas);
		Light->SetLightColor(Colour);
		Light->SetOuterConeAngle(OuterDegrees);
		Light->SetInnerConeAngle(OuterDegrees * 0.55f);
		Light->SetAttenuationRadius(1200.0f);
		Light->SetCastShadows(true);
	}

	/**
	 * THE SANDBOX'S SUN, TURNED: as the map has it, it stands behind a person who looks at the camera, the face is in shade and the
	 * hair is lit from behind. `bFromFrontLeft` turns it to the camera's side, 45 degrees from its left, at the height it has; without
	 * it the sun goes back to where the map has it, for the one still that shows the hair against the sun, as play often has it.
	 */
	void TurnTheSun(FRun& Run, const bool bFromFrontLeft)
	{
		static TMap<TWeakObjectPtr<ADirectionalLight>, FRotator> AsTheMapHasIt;
		for (TActorIterator<ADirectionalLight> Sun(Run.World.Get()); Sun; ++Sun)
		{
			const FRotator Own = AsTheMapHasIt.FindOrAdd(*Sun, Sun->GetActorRotation());
			Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
			Sun->SetActorRotation(bFromFrontLeft ? FRotator(Own.Pitch, SunFromFrontLeftYaw, 0.0) : Own);
		}
	}

	/** THE DARK HALL: the sun goes out, a little of the sky is left, and the two lamps are lit. */
	void IntoTheHall(FRun& Run)
	{
		for (TActorIterator<ADirectionalLight> Sun(Run.World.Get()); Sun; ++Sun)
		{
			Sun->GetLightComponent()->SetIntensity(0.0f);
		}
		for (TActorIterator<ASkyLight> Sky(Run.World.Get()); Sky; ++Sky)
		{
			Sky->GetLightComponent()->SetLightColor(FLinearColor(0.70f, 0.80f, 1.0f));
			Sky->GetLightComponent()->SetIntensity(HallSky);
		}
		HallLamp(Run, HallKeyStands, FVector(0.0, 0.0, 110.0), FLinearColor(1.0f, 0.93f, 0.84f), HallKeyCandelas, 26.0f);
		HallLamp(Run, HallRimStands, FVector(0.0, 0.0, 140.0), FLinearColor(0.62f, 0.74f, 1.0f), HallRimCandelas, 30.0f);
	}

	/**
	 * One of the people alone on the floor, dressed by the game's own `Dress`, and what of its look was found on this machine.
	 * WITH `Bases` (item bases, with commas) it has those on and stands where `Weight` puts the slider, with the muscle in the middle.
	 */
	void StandThePerson(FRun& Run, const int32 One, const TCHAR* const Bases = nullptr, const float Weight = 0.0f, const float Muscle = 0.0f)
	{
		const FPerson& Person = People[One];
		Clear(Run);
		NothingOfTheScreen(Run);
		FFigure& Who = Run.Row.AddDefaulted_GetRef();
		Who.Name = Person.Face;
		Who.Body = Stand(*Run.World, Grey, Run.Floor, 180.0f);
		ACharacter* const Body = Who.Body.Get();
		if (!Body)
		{
			return;
		}
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(FString(Person.Face).StartsWith(TEXT("Woman")));
		Look.Face = Person.Face;
		Look.HeightCm = Person.HeightCm;
		Look.Weight = Person.Weight;
		Look.Muscle = Person.Muscle;
		Look.Hair = Person.Hair;
		Look.HairColour = Person.HairColour;
		Look.Beard = Person.Beard ? FName(Person.Beard) : FName();
		Look.SkinTone = Person.SkinTone;
		Look.EyeColour = Person.EyeColour;
		USkeletalMeshComponent& Mesh = *Body->GetMesh();
		CataclysmPlayerFigure::FWorn Gear;
		if (Bases)
		{
			Look.Weight = Weight;
			Look.Muscle = Muscle;
			// `-CataclysmPlayerBodiesCondition=0.5` DRAWS EVERY PIECE THAT NAMES NO CONDITION OF ITS OWN AS WELL KEPT AS THAT.
			float Kept = CataclysmPlayerFigure::AsMade;
			FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlayerBodiesCondition="), Kept);
			Gear = CataclysmPlayerFigure::WornOf(CataclysmPlayerFigure::WornBasesFrom(Bases, Kept));
		}
		CataclysmPlayerFigure::Dress(*Body, Mesh, Look, Gear);
		// WHAT IT HAS ON IS WHAT IS SEEN, slot by slot; a piece whose file is not here is said.
		FString InSlots;
		for (int32 Slot = 0; Slot < static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Count); ++Slot)
		{
			const USkeletalMeshComponent* const Piece = CataclysmPlayerFigure::WornIn(*Body, Mesh, static_cast<CataclysmPlayerFigure::EWornSlot>(Slot));
			const FString Has = Piece ? Piece->GetSkeletalMeshAsset()->GetPackage()->GetName() : FString();
			InSlots += FString::Printf(TEXT(" %s;"), Piece ? *GetNameSafe(Piece->GetSkeletalMeshAsset()) : TEXT("-"));
			if (const CataclysmPlayerFigure::FWornMesh* const Row = Gear.In[Slot]; Row && Has != (Look.IsWoman() ? Row->Womans : Row->Mans))
			{
				UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: person %s does not wear %s; tools/generate_player_gear.py makes it"), Person.Face, Row->Name);
			}
		}
		if (Bases)
		{
			UE_LOG(LogCataclysm, Display, TEXT("PLAYER BODIES: person %s at weight %.1f has %s on and wears:%s skin not drawn %#x"), Person.Face, Weight, Bases, *InSlots,
				   CataclysmPlayerFigure::HiddenSkin(Mesh));
		}
		const CataclysmPlayerFigure::FWornMesh* const OnTheHead = Gear.In[static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Head)];
		const bool bHairSeen = !OnTheHead || OnTheHead->Head == CataclysmPlayerFigure::EWornHead::Seen;
		const bool bBrowsSeen = !OnTheHead || OnTheHead->Head < CataclysmPlayerFigure::EWornHead::NoHairNoBrows;
		FString Wears;
		for (const USkeletalMeshComponent* const Part : {static_cast<const USkeletalMeshComponent*>(&Mesh), static_cast<const USkeletalMeshComponent*>(CataclysmPlayerFigure::HeadOf(*Body, Mesh)),
				 static_cast<const USkeletalMeshComponent*>(CataclysmPlayerFigure::HairOf(*Body, Mesh)), static_cast<const USkeletalMeshComponent*>(CataclysmPlayerFigure::BeardOf(*Body, Mesh)),
				 static_cast<const USkeletalMeshComponent*>(CataclysmPlayerFigure::BrowsOf(*Body, Mesh))})
		{
			for (int32 Place = 0; Part && Place < Part->GetNumMaterials(); ++Place)
			{
				const UMaterialInterface* const Worn = Part->GetMaterial(Place);
				const UMaterialInstanceDynamic* const Own = Cast<UMaterialInstanceDynamic>(Worn);
				Wears += FString::Printf(TEXT(" %s;"), Own && Own->Parent ? *Own->Parent->GetName() : *GetNameSafe(Worn));
			}
		}
		UE_LOG(LogCataclysm, Display, TEXT("PLAYER BODIES: person %s wears:%s"), Person.Face, *Wears);
		// A LOOK WHOSE FILES ARE MISSING stays grey or bald, and the run says so: every person has brows and a hair of cards.
		// UNDER A HOOD THERE IS NO HAIR TO FIND, under a closed helm no brows and no beard either.
		if (!CataclysmPlayerFigure::HeadOf(*Body, Mesh) || (bBrowsSeen && !CataclysmPlayerFigure::BrowsOf(*Body, Mesh)) || (bHairSeen && !CataclysmPlayerFigure::HairOf(*Body, Mesh)) ||
			(bBrowsSeen && Person.Beard && !CataclysmPlayerFigure::BeardOf(*Body, Mesh)) || !Wears.Contains(Person.SkinTone) || !Wears.Contains(Person.EyeColour))
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: the look of person %s is not there in full; tools/generate_player_looks.py makes it"), Person.Face);
		}
	}

	/** One head, some 600 pixels high in a picture 2560 wide, and the whole figure, some 900 pixels high in it. */
	void LookAtThePersonsHead(FRun& Run)
	{
		FVector Face = Run.Floor + FVector(0.0, 0.0, 165.0);
		if (const ACharacter* const Body = Run.Row.IsEmpty() ? nullptr : Run.Row[0].Body.Get())
		{
			Face.Z = At(*Body->GetMesh(), TEXT("head")).Z + 6.0;
		}
		Look(Run, Face + FVector(-150.0, 0.0, -HeadSeenFromUnderCm), Face, 45.6f);
	}

	void LookAtThePerson(FRun& Run)
	{
		Look(Run, Run.Floor + FVector(-600.0, 0.0, 95.0), Run.Floor + FVector(0.0, 0.0, 95.0), 48.5f);
	}

	/** The pictures the one who stands is drawn with: the body's and those of all that is fastened to it (head, hair, beard, brows). */
	TArray<UTexture*> PicturesOf(const FRun& Run)
	{
		TArray<UTexture*> Found;
		const ACharacter* const Body = Run.Row.IsEmpty() ? nullptr : Run.Row[0].Body.Get();
		if (!Body)
		{
			return Found;
		}
		TInlineComponentArray<UMeshComponent*> Parts(Body);
		for (const UMeshComponent* const Part : Parts)
		{
			for (const UMaterialInterface* const Material : Part->GetMaterials())
			{
				TArray<UTexture*> Used;
				if (Material)
				{
					Material->GetUsedTextures(Used);
				}
				for (UTexture* const One : Used)
				{
					if (One)
					{
						Found.AddUnique(One);
					}
				}
			}
		}
		return Found;
	}

	/** Says how much graphics memory the pictures of the one who stands take with every level at the size the game draws, and the largest. */
	void SayThePictures(const FRun& Run, const TCHAR* const When)
	{
		TArray<UTexture*> Pictures = PicturesOf(Run);
		uint64 Bytes = 0;
		int32 Virtual = 0;
		for (const UTexture* const One : Pictures)
		{
			Bytes += One->CalcTextureMemorySizeEnum(TMC_AllMipsBiased);
			Virtual += One->IsCurrentlyVirtualTextured() ? 1 : 0;
		}
		Pictures.Sort([](const UTexture& First, const UTexture& Second)
					  { return First.CalcTextureMemorySizeEnum(TMC_AllMipsBiased) > Second.CalcTextureMemorySizeEnum(TMC_AllMipsBiased); });
		FString Largest;
		for (int32 One = 0; One < FMath::Min(10, Pictures.Num()); ++One)
		{
			Largest += FString::Printf(TEXT(" %s %.0f x %.0f, level %d smaller, %.1f MB;"), *Pictures[One]->GetName(), Pictures[One]->GetSurfaceWidth(), Pictures[One]->GetSurfaceHeight(),
									   Pictures[One]->LODBias, Pictures[One]->CalcTextureMemorySizeEnum(TMC_AllMipsBiased) / 1048576.0);
		}
		UE_LOG(LogCataclysm, Display, TEXT("PLAYER BODIES: pictures of %s, %s: %d pictures (%d of them virtual, not counted), %.1f MB of graphics memory; the largest:%s"),
			   Run.Row.IsEmpty() ? TEXT("nobody") : *Run.Row[0].Name, When, Pictures.Num(), Virtual, Bytes / 1048576.0, *Largest);
	}

	/** Draws every picture of the one who stands that is wider than `Most` no wider than that (`bSmaller`), or gives each its own size back. */
	void PicturesAtMost(const FRun& Run, const int32 Most, const bool bSmaller)
	{
		static TMap<TWeakObjectPtr<UTexture>, int32> Own;
		if (!bSmaller)
		{
			for (const TPair<TWeakObjectPtr<UTexture>, int32>& Was : Own)
			{
				if (UTexture* const One = Was.Key.Get())
				{
					One->LODBias = Was.Value;
					One->UpdateResource();
				}
			}
			Own.Reset();
			return;
		}
		for (UTexture* const One : PicturesOf(Run))
		{
			const int32 Wide = FMath::RoundToInt32(FMath::Max(One->GetSurfaceWidth(), One->GetSurfaceHeight()));
			if (Wide > Most && !Own.Contains(One))
			{
				Own.Add(One, One->LODBias);
				One->LODBias += FMath::CeilLogTwo(Wide / Most);
				One->UpdateResource();
			}
		}
	}

	/** The widest a picture of a face is drawn for the still that is laid beside the one with every picture at its own size. */
	constexpr int32 FacesPicturesAtMost = 2048;

	/**
	 * THE FIRST SHEET'S PICTURES (`-CataclysmPlayerBodiesPeople`): each of `People` alone, in the sandbox's sun and then in a dark hall,
	 * its head from the front and from three quarters behind, the whole figure from the front, and as the game's camera sees it
	 * (`people_<light>_<Face>_<head_front|head_behind|figure|game>`). Nothing of the game's screen lies over a picture.
	 */
	/** Somebody in gear (`-CataclysmPlayerBodiesGear`): which of `People`, where the two sliders stand, and the item bases put on. */
	struct FGeared
	{
		const TCHAR* Name;
		int32 Person;
		float Weight;
		const TCHAR* Bases;
		float Muscle = 0.0f;
	};

	const TCHAR* const WholeIronSet = TEXT("Head_Helm,Shoulders_Pauldrons,Chest_Cuirass,Gloves_Gauntlets,Belt_Cinch,Pants_Greaves,Boots_Sabatons");

	/** The thinnest and the heaviest of both sexes in the whole set, and a man and a woman in one piece over the linen. */
	const FGeared Geared[] = {
		{TEXT("man_thin"), 1, -1.0f, WholeIronSet},		{TEXT("man_heavy"), 1, 1.0f, WholeIronSet},		{TEXT("woman_thin"), 4, -1.0f, WholeIronSet},
		{TEXT("woman_heavy"), 4, 1.0f, WholeIronSet},	{TEXT("man_helm"), 1, 0.0f, TEXT("Head_Helm")}, {TEXT("man_chest"), 1, 0.0f, TEXT("Chest_Cuirass")},
		{TEXT("man_boots"), 1, 0.0f, TEXT("Boots_Sabatons")}, {TEXT("woman_helm"), 4, 0.0f, TEXT("Head_Helm")}, {TEXT("woman_chest"), 4, 0.0f, TEXT("Chest_Cuirass")},
		{TEXT("woman_boots"), 4, 0.0f, TEXT("Boots_Sabatons")},
	};

	const TCHAR* const WholeLeatherSet = TEXT("Head_Hood,Shoulders_Mantle,Chest_Jerkin,Gloves_Grips,Belt_Purse,Pants_Leggings,Boots_Striders");
	const TCHAR* const WholeRobesSet = TEXT("Head_Circlet,Shoulders_Amice,Chest_Vestment,Gloves_Handwraps,Belt_Sash,Pants_Trousers,Boots_Slippers");
	const TCHAR* const WholeMailSet = TEXT("Head_Visage,Shoulders_Epaulets,Chest_Hauberk,Gloves_Vambraces,Belt_Girdle,Pants_Kilt,Boots_Sollerets");
	const TCHAR* const WholeShellSet = TEXT("Head_Casque,Shoulders_Spaulders,Chest_Carapace,Gloves_Cerements,Belt_Baldric,Pants_Faulds,Boots_Treads");
	const TCHAR* const WholeBoneSet = TEXT("Head_Diadem,Shoulders_Shawl,Chest_Bonecoat,Gloves_Bindings,Belt_Cord,Pants_Wrappings,Boots_Footwraps");

	/** THE SAME FOR ONE OF THE LATER SETS (`-CataclysmPlayerBodiesGearOf=Leather`, `=Robes`, `=Mail`, `=Shell` or `=Bone`): both sexes thin, in the middle, and heavy and muscular. */
	const FGeared GearedInLeather[] = {
		{TEXT("man_thin"), 1, -1.0f, WholeLeatherSet},	{TEXT("man_middle"), 1, 0.0f, WholeLeatherSet},	  {TEXT("man_heavy"), 1, 1.0f, WholeLeatherSet, 1.0f},
		{TEXT("woman_thin"), 4, -1.0f, WholeLeatherSet}, {TEXT("woman_middle"), 4, 0.0f, WholeLeatherSet}, {TEXT("woman_heavy"), 4, 1.0f, WholeLeatherSet, 1.0f},
		{TEXT("man_hood_on_iron"), 2, 0.0f, TEXT("Head_Hood,Shoulders_Pauldrons,Chest_Cuirass")},
	};
	const FGeared GearedInRobes[] = {
		{TEXT("man_thin"), 1, -1.0f, WholeRobesSet},   {TEXT("man_middle"), 1, 0.0f, WholeRobesSet},	{TEXT("man_heavy"), 1, 1.0f, WholeRobesSet, 1.0f},
		{TEXT("woman_thin"), 4, -1.0f, WholeRobesSet}, {TEXT("woman_middle"), 4, 0.0f, WholeRobesSet}, {TEXT("woman_heavy"), 4, 1.0f, WholeRobesSet, 1.0f},
		{TEXT("woman_wraps"), 4, 0.0f, TEXT("Gloves_Handwraps")},
	};
	const FGeared GearedInMail[] = {
		{TEXT("man_thin"), 1, -1.0f, WholeMailSet},	  {TEXT("man_middle"), 1, 0.0f, WholeMailSet},	 {TEXT("man_heavy"), 1, 1.0f, WholeMailSet, 1.0f},
		{TEXT("woman_thin"), 4, -1.0f, WholeMailSet}, {TEXT("woman_middle"), 4, 0.0f, WholeMailSet}, {TEXT("woman_heavy"), 4, 1.0f, WholeMailSet, 1.0f},
		{TEXT("man_mail_with_iron"), 2, 0.0f, TEXT("Head_Visage,Shoulders_Pauldrons,Chest_Hauberk,Gloves_Gauntlets,Pants_Greaves,Boots_Sollerets")},
	};
	const FGeared GearedInShell[] = {
		{TEXT("man_thin"), 1, -1.0f, WholeShellSet},   {TEXT("man_middle"), 1, 0.0f, WholeShellSet},	{TEXT("man_heavy"), 1, 1.0f, WholeShellSet, 1.0f},
		{TEXT("woman_thin"), 4, -1.0f, WholeShellSet}, {TEXT("woman_middle"), 4, 0.0f, WholeShellSet}, {TEXT("woman_heavy"), 4, 1.0f, WholeShellSet, 1.0f},
		{TEXT("man_casque"), 2, 0.0f, TEXT("Head_Casque")}, {TEXT("man_casque_on_iron"), 2, 0.0f, TEXT("Head_Casque,Shoulders_Pauldrons,Chest_Cuirass")},
	};
	const FGeared GearedInBone[] = {
		{TEXT("man_thin"), 1, -1.0f, WholeBoneSet},	  {TEXT("man_middle"), 1, 0.0f, WholeBoneSet},	 {TEXT("man_heavy"), 1, 1.0f, WholeBoneSet, 1.0f},
		{TEXT("woman_thin"), 4, -1.0f, WholeBoneSet}, {TEXT("woman_middle"), 4, 0.0f, WholeBoneSet}, {TEXT("woman_heavy"), 4, 1.0f, WholeBoneSet, 1.0f},
		{TEXT("man_diadem"), 2, 0.0f, TEXT("Head_Diadem")}, {TEXT("man_diadem_on_iron"), 2, 0.0f, TEXT("Head_Diadem,Shoulders_Shawl,Chest_Cuirass")},
	};

	/** What `-CataclysmPlayerBodiesGearOf=` asks for; the iron set's own list without it. */
	TConstArrayView<FGeared> WhoIsGeared()
	{
		FString Of;
		FParse::Value(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesGearOf="), Of);
		if (Of == TEXT("Leather"))
		{
			return GearedInLeather;
		}
		if (Of == TEXT("Robes"))
		{
			return GearedInRobes;
		}
		if (Of == TEXT("Mail"))
		{
			return GearedInMail;
		}
		if (Of == TEXT("Shell"))
		{
			return GearedInShell;
		}
		if (Of == TEXT("Bone"))
		{
			return GearedInBone;
		}
		if (!Of.IsEmpty())
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: no set of gear is called %s; the iron set is filmed"), *Of);
		}
		return Geared;
	}

	void SlidersRun(FRun& Run);

	/** From the side and a little from in front of somebody who runs, always as far off. */
	void LookAtTheRunner(FRun& Run)
	{
		if (const ACharacter* const Body = Run.Row.IsEmpty() ? nullptr : Run.Row[0].Body.Get())
		{
			const FVector Stands = Body->GetActorLocation();
			const FVector To(Stands.X, Stands.Y, Run.Floor.Z + 95.0);
			Look(Run, To + FVector(-0.82, 0.57 * FMath::Sign(Body->GetVelocity().Y), 0.0) * 600.0, To, 48.5f);
		}
	}

	/**
	 * PEOPLE IN GEAR (`-CataclysmPlayerBodiesGear`), in the sandbox's sun: each of `Geared` standing, from the front
	 * (`gear_<who>_figure`), three quarters from behind (`_behind`) and as the game's camera sees it (`_game`). One of a later set in the whole set runs
	 * as well: a film (`gear_<who>_run`) and its last picture.
	 */
	void TheGear(FRun& Run)
	{
		const TConstArrayView<FGeared> All = WhoIsGeared();
		for (const FGeared& Who : All)
		{
			FString Name = FString::Printf(TEXT("gear_%s"), Who.Name);
			if (FString Kept; FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlayerBodiesCondition="), Kept))
			{
				Name += TEXT("_c") + Kept; // Pictures of several conditions lie side by side: `gear_man_thin_c0.5_figure`.
			}
			Run.Steps.Add({FString(), FString(), 60, [&Who]
						   {
							   TurnTheSun(*GRun, /*bFromFrontLeft=*/true);
							   StandThePerson(*GRun, Who.Person, Who.Bases, Who.Weight, Who.Muscle);
							   LookAtThePerson(*GRun);
						   }});
			Run.Steps.Add({Name + TEXT("_figure"), FString(), LookStillFrames, [] { LookAtThePerson(*GRun); }});
			Run.Steps.Add({Name + TEXT("_behind"), FString(), LookStillFrames, [] { TurnTheRow(*GRun, 45.0f); }});
			Run.Steps.Add({Name + TEXT("_game"), FString(), LookStillFrames, []
						   {
							   TurnTheRow(*GRun, 180.0f);
							   LookAsTheGame(*GRun, GRun->Floor + FVector(0.0, 0.0, 90.0));
						   }});
			// WHOLE is a piece for each of the seven slots, counted and not named: until 2027-01-01 the sets were named here, and the mail was forgotten.
			TArray<FString> Pieces;
			FString(Who.Bases).ParseIntoArray(Pieces, TEXT(","));
			if (All.GetData() != Geared && Pieces.Num() == static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Count))
			{
				Run.Steps.Add({Name + TEXT("_run"), Name + TEXT("_run"), 75, nullptr, [](const int32)
							   {
								   SlidersRun(*GRun);
								   LookAtTheRunner(*GRun);
							   }});
			}
		}
	}

	void ThePeople(FRun& Run)
	{
		for (int32 Light = 0; Light < 2; ++Light)
		{
			for (int32 One = 0; One < UE_ARRAY_COUNT(People); ++One)
			{
				const FString Name = FString::Printf(TEXT("people_%s_%s"), PeopleLights[Light], People[One].Face);
				Run.Steps.Add({FString(), FString(), 60, [Light, One]
							   {
								   if (Light == 1 && One == 0)
								   {
									   IntoTheHall(*GRun);
								   }
								   TurnTheSun(*GRun, /*bFromFrontLeft=*/true);
								   StandThePerson(*GRun, One);
								   LookAtThePersonsHead(*GRun);
							   }});
				Run.Steps.Add({Name + TEXT("_head_front"), FString(), LookStillFrames, [] { LookAtThePersonsHead(*GRun); }});
				if (Light == 0)
				{
					// THE SAME HEAD WITH NO PICTURE WIDER THAN 2048, to lay beside the one before: what the game's largest size may be.
					Run.Steps.Add({Name + TEXT("_head_front_2048"), FString(), 90, []
								   {
									   SayThePictures(*GRun, TEXT("each at its own size"));
									   PicturesAtMost(*GRun, FacesPicturesAtMost, /*bSmaller=*/true);
									   SayThePictures(*GRun, TEXT("none wider than 2048"));
								   }});
					Run.Steps.Add({FString(), FString(), 30, [] { PicturesAtMost(*GRun, FacesPicturesAtMost, /*bSmaller=*/false); }});
				}
				Run.Steps.Add({Name + TEXT("_head_behind"), FString(), LookStillFrames, [] { TurnTheRow(*GRun, 45.0f); }});
				Run.Steps.Add({Name + TEXT("_figure"), FString(), LookStillFrames, []
							   {
								   TurnTheRow(*GRun, 180.0f);
								   LookAtThePerson(*GRun);
							   }});
				Run.Steps.Add({Name + TEXT("_game"), FString(), LookStillFrames, [] { LookAsTheGame(*GRun, GRun->Floor + FVector(0.0, 0.0, 90.0)); }});
				if (Light == 0)
				{
					// AGAINST THE SUN, as the map has it and as play often has it: the hair is lit from behind.
					Run.Steps.Add({Name + TEXT("_head_sun_behind"), FString(), LookStillFrames, []
								   {
									   TurnTheSun(*GRun, /*bFromFrontLeft=*/false);
									   LookAtThePersonsHead(*GRun);
								   }});
				}
			}
		}
	}

	/** One of the three lists of colours a look has, as the film shows it on one face (`-CataclysmPlayerBodiesLists`). */
	struct FListFilmed
	{
		const TCHAR* Name;
		TConstArrayView<FCataclysmLookChoice> (*Choices)();
		FName FCataclysmCharacterLook::* Value;
		bool bEyes;
	};

	const FListFilmed ListsFilmed[] = {{TEXT("skin"), &CataclysmCharacterLook::SkinTones, &FCataclysmCharacterLook::SkinTone, false},
									   {TEXT("hair"), &CataclysmCharacterLook::HairColours, &FCataclysmCharacterLook::HairColour, false},
									   {TEXT("eyes"), &CataclysmCharacterLook::EyeColours, &FCataclysmCharacterLook::EyeColour, true}};

	/** The one all three lists are shown on: the women's second face with a straight bob, which shows a hair colour whole. */
	FCataclysmCharacterLook TheListsLook()
	{
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
		Look.Face = TEXT("WomanB");
		Look.Hair = TEXT("M_BobStraight");
		Look.HairColour = TEXT("DarkBrown");
		Look.SkinTone = TEXT("Tone3");
		Look.EyeColour = TEXT("Brown");
		return Look;
	}

	/** Both eyes: a strip of the face some 34 cm wide in a picture 2560 wide, so that an iris is some ninety pixels across. */
	void LookAtTheEyes(FRun& Run)
	{
		FVector Face = Run.Floor + FVector(0.0, 0.0, 165.0);
		if (const ACharacter* const Body = Run.Row.IsEmpty() ? nullptr : Run.Row[0].Body.Get())
		{
			Face.Z = At(*Body->GetMesh(), TEXT("head")).Z + 0.5;      // the eyes lie that little over the head's joint when the idle bows it
		}
		Look(Run, Face + FVector(-80.0, 0.0, -HeadSeenFromUnderCm * 80.0 / 150.0), Face, 24.0f);
	}

	/**
	 * THE THREE LISTS ON ONE FACE (`-CataclysmPlayerBodiesLists`): every skin tone, every hair colour and every eye colour, one after
	 * another on the same person, who is dressed anew for each as a slider's move dresses the player; in the sandbox's sun and then
	 * in the dark hall (`lists_<light>_<skin|hair|eyes>_<Name>`). The head from the front; for the eyes, the eyes.
	 */
	void TheLists(FRun& Run)
	{
		for (int32 Light = 0; Light < 2; ++Light)
		{
			Run.Steps.Add({FString(), FString(), 60, [Light]
						   {
							   if (Light == 1)
							   {
								   IntoTheHall(*GRun);
							   }
							   TurnTheSun(*GRun, /*bFromFrontLeft=*/true);
							   Clear(*GRun);
							   NothingOfTheScreen(*GRun);
							   FFigure& Who = GRun->Row.AddDefaulted_GetRef();
							   Who.Name = TEXT("Lists");
							   Who.Body = Stand(*GRun->World, Grey, GRun->Floor, 180.0f);
							   if (ACharacter* const Body = Who.Body.Get())
							   {
								   CataclysmPlayerFigure::Dress(*Body, *Body->GetMesh(), TheListsLook());
							   }
							   LookAtThePersonsHead(*GRun);
						   }});
			for (const FListFilmed& List : ListsFilmed)
			{
				for (const FCataclysmLookChoice& Choice : List.Choices())
				{
					const FName Chosen(Choice.Name);
					Run.Steps.Add({FString::Printf(TEXT("lists_%s_%s_%s"), PeopleLights[Light], List.Name, Choice.Name), FString(), LookStillFrames, [&List, Chosen]
								   {
									   ACharacter* const Body = GRun->Row.IsEmpty() ? nullptr : GRun->Row[0].Body.Get();
									   if (!Body)
									   {
										   return;
									   }
									   FCataclysmCharacterLook Look = TheListsLook();
									   Look.*(List.Value) = Chosen;
									   CataclysmPlayerFigure::Dress(*Body, *Body->GetMesh(), Look);
									   // SHE STANDS STILL from the first choice on: the idle sways the head, and a swatch is measured at one place of
									   // every picture. The parts on the body take its pose, so they stand still with it.
									   Body->GetMesh()->bPauseAnims = true;
									   if (List.bEyes)
									   {
										   LookAtTheEyes(*GRun);
									   }
									   else
									   {
										   LookAtThePersonsHead(*GRun);
									   }
								   }});
				}
			}
		}
	}

	/** The one every hairstyle is shown on: a sex's second face with brown hair, so that the style is what differs. */
	FCataclysmCharacterLook TheHairsLook(const bool bWoman)
	{
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(bWoman);
		Look.Face = bWoman ? TEXT("WomanB") : TEXT("ManB");
		Look.Hair = TEXT("None");
		Look.Beard = NAME_None;
		Look.HairColour = TEXT("Brown");
		Look.SkinTone = TEXT("Tone3");
		Look.EyeColour = TEXT("Brown");
		return Look;
	}

	/** Four stills of the one who stands, dressed in `Look`: the head from the front, the side and behind, and as the game sees it. */
	void FourViews(FRun& Run, const FString& Name, const FCataclysmCharacterLook& Look)
	{
		Run.Steps.Add({Name + TEXT("_front"), FString(), LookStillFrames, [Look]
					   {
						   if (ACharacter* const Body = GRun->Row.IsEmpty() ? nullptr : GRun->Row[0].Body.Get())
						   {
							   CataclysmPlayerFigure::Dress(*Body, *Body->GetMesh(), Look);
						   }
						   TurnTheRow(*GRun, 180.0f);
						   LookAtThePersonsHead(*GRun);
					   }});
		Run.Steps.Add({Name + TEXT("_side"), FString(), LookStillFrames, [] { TurnTheRow(*GRun, 90.0f); }});
		Run.Steps.Add({Name + TEXT("_back"), FString(), LookStillFrames, [] { TurnTheRow(*GRun, 0.0f); }});
		Run.Steps.Add({Name + TEXT("_game"), FString(), LookStillFrames, []
					   {
						   TurnTheRow(*GRun, 180.0f);
						   LookAsTheGame(*GRun, GRun->Floor + FVector(0.0, 0.0, 90.0));
					   }});
	}

	/**
	 * EVERY HAIRSTYLE AND EVERY BEARD (`-CataclysmPlayerBodiesHairs`), in the sandbox's sun from the front left: each hairstyle of the list on a man
	 * and on a woman (`hairs_<Sex>_<Hair>_<front|side|back|game>`), each beard on the man without hair (`hairs_Beard_<Beard>_...`).
	 * The person is dressed anew for each, as a press of a button in the character's screen dresses the player.
	 */
	void TheHairs(FRun& Run)
	{
		for (int32 Sex = 0; Sex < 2; ++Sex)
		{
			const bool bWoman = Sex == 1;
			Run.Steps.Add({FString(), FString(), 60, [bWoman]
						   {
							   TurnTheSun(*GRun, /*bFromFrontLeft=*/true);
							   Clear(*GRun);
							   NothingOfTheScreen(*GRun);
							   FFigure& Who = GRun->Row.AddDefaulted_GetRef();
							   Who.Name = bWoman ? TEXT("Woman") : TEXT("Man");
							   Who.Body = Stand(*GRun->World, Grey, GRun->Floor, 180.0f);
							   if (ACharacter* const Body = Who.Body.Get())
							   {
								   CataclysmPlayerFigure::Dress(*Body, *Body->GetMesh(), TheHairsLook(bWoman));
							   }
							   LookAtThePersonsHead(*GRun);
						   }});
			for (const FCataclysmLookChoice& Choice : CataclysmCharacterLook::Hairstyles())
			{
				FCataclysmCharacterLook Look = TheHairsLook(bWoman);
				Look.Hair = FName(Choice.Name);
				FourViews(Run, FString::Printf(TEXT("hairs_%s_%s"), bWoman ? TEXT("Woman") : TEXT("Man"), Choice.Name), Look);
			}
			for (const FCataclysmLookChoice& Choice : CataclysmCharacterLook::Beards())
			{
				if (bWoman)
				{
					break;
				}
				FCataclysmCharacterLook Look = TheHairsLook(false);
				Look.Beard = FName(Choice.Name) == FName(TEXT("None")) ? FName() : FName(Choice.Name);
				FourViews(Run, FString::Printf(TEXT("hairs_Beard_%s"), Choice.Name), Look);
			}
		}
	}

	// ------------------------------------------------------------------------------------------------ the buttons' pictures

	/** How far the camera of the buttons' pictures stands from the head, how wide it sees, and how far the head is turned from it. */
	constexpr double ButtonCameraCm = 200.0;
	constexpr float ButtonCameraWide = 30.0f;
	constexpr float ButtonTurned = 30.0f;
	constexpr int32 ButtonFrames = 36;

	/** The plain grey of a place of the body or the head (`tools/generate_slider_bodies.py` makes them), or null for another place. */
	UMaterialInterface* GreyOf(const FName Place)
	{
		static const TCHAR* const Parts[][2] = {{TEXT("PlayerBodySkin"), TEXT("Body")},		{TEXT("PlayerHeadSkin"), TEXT("HeadSkin")}, {TEXT("PlayerEyeLeft"), TEXT("EyeLeft")},
												{TEXT("PlayerEyeRight"), TEXT("EyeRight")}, {TEXT("PlayerTeeth"), TEXT("Teeth")},		{TEXT("PlayerLashes"), TEXT("Lashes")}};
		for (const TCHAR* const* const Part : Parts)
		{
			if (Place.ToString().Contains(Part[0]))
			{
				return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/Grey/M_PlayerGrey%s.M_PlayerGrey%s"), CataclysmPlayerBodies::Folder, Part[1], Part[1]));
			}
		}
		return nullptr;
	}

	FVector ButtonsHead(const FRun& Run)
	{
		const ACharacter* const Body = Run.Row.IsEmpty() ? nullptr : Run.Row[0].Body.Get();
		return Body ? At(*Body->GetMesh(), TEXT("head")) : Run.Floor + FVector(0.0, 0.0, 160.0);
	}

	/**
	 * ONE PICTURE FOR A BUTTON: the one who stands is dressed in `Wears`, turned half to the hall's warm lamp, and the camera stands
	 * level with the head's bone at one distance for every picture. `bGrey` puts the plain grey on body and head, so that hair is
	 * what a picture shows. The game says where the head's bone lies in the picture and how many pixels a centimetre is there
	 * (`button <name> has its head at ...`): `tools/player_body_film.py` cuts the button's square by that line.
	 */
	void AButton(FRun& Run, const FString& Name, const FCataclysmCharacterLook& Wears, const bool bGrey)
	{
		Run.Steps.Add({Name, FString(), ButtonFrames,
					   [Wears, bGrey]
					   {
						   ACharacter* const Body = GRun->Row.IsEmpty() ? nullptr : GRun->Row[0].Body.Get();
						   if (!Body)
						   {
							   return;
						   }
						   USkeletalMeshComponent& Mesh = *Body->GetMesh();
						   CataclysmPlayerFigure::Dress(*Body, Mesh, Wears);
						   for (USkeletalMeshComponent* const Part : {&Mesh, CataclysmPlayerFigure::HeadOf(*Body, Mesh)})
						   {
							   const TArray<FName> Places = Part ? Part->GetMaterialSlotNames() : TArray<FName>();
							   for (int32 Place = 0; bGrey && Place < Places.Num(); ++Place)
							   {
								   if (UMaterialInterface* const Plain = GreyOf(Places[Place]))
								   {
									   Part->SetMaterial(Place, Plain);
								   }
							   }
						   }
						   Body->SetActorRotation(FRotator(0.0, 180.0 + ButtonTurned, 0.0));
						   // WHAT A LOOK NAMES AND THIS MACHINE LACKS leaves a bald or beardless head, and the run says so.
						   const bool bNoHair = Wears.Hair.IsNone() || Wears.Hair == FName(TEXT("None"));
						   if (!CataclysmPlayerFigure::HeadOf(*Body, Mesh) || (!bNoHair && !CataclysmPlayerFigure::HairOf(*Body, Mesh)))
						   {
							   UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: the look of a button's picture is not there in full (face %s, hair %s); tools/generate_player_looks.py makes it"),
									  *Wears.Face.ToString(), *Wears.Hair.ToString());
						   }
					   },
					   [Name](const int32 Frame)
					   {
						   const FVector Head = ButtonsHead(*GRun);
						   Look(*GRun, Head + FVector(-ButtonCameraCm, 0.0, 0.0), Head, ButtonCameraWide);
						   const APlayerController* const Controller = GRun->World.IsValid() ? GRun->World->GetFirstPlayerController() : nullptr;
						   FVector2D Seen, Higher;
						   if (Frame == ButtonFrames - 3 && Controller && Controller->ProjectWorldLocationToScreen(Head, Seen) &&
							   Controller->ProjectWorldLocationToScreen(Head + FVector(0.0, 0.0, 10.0), Higher))
						   {
							   UE_LOG(LogCataclysm, Display, TEXT("PLAYER BODIES: button %s has its head at %.1f %.1f and %.3f pixels a cm"), *Name, Seen.X, Seen.Y, (Seen.Y - Higher.Y) / 10.0);
						   }
					   }});
	}

	/**
	 * THE PICTURES ON THE BUTTONS OF THE CHARACTER'S SCREEN (`-CataclysmPlayerBodiesButtons`), in the dark hall, all from one camera:
	 *   `buttons_Face_<Face>`   every face of both lists in its skin, the third tone, with the hair pulled back
	 *   `buttons_Beard_<Beard>` every beard on the second man's face in its skin (the stubble is paint in the skin), without hair
	 *   `buttons_Hair_<Hair>`   every hairstyle in brown on the second woman's head in plain grey, so that the hair is what differs
	 *   `buttons_Neck_<Sex>_<Tone>` a sex's first face without hair in the first, fourth and last tone: is the neck the body's colour
	 * `-CataclysmPlayerBodiesButtonKinds=Face,Neck` films those kinds alone. The value is read to its end: without the last
	 * argument the engine ends a value without quotes at its first comma, and only the first kind was filmed.
	 */
	void TheButtons(FRun& Run)
	{
		FString Kinds;
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlayerBodiesButtonKinds="), Kinds, /*bShouldStopOnSeparator=*/false);
		const auto Asked = [&Kinds](const TCHAR* const Kind) { return Kinds.IsEmpty() || FString(TEXT(",") + Kinds + TEXT(",")).Contains(FString::Printf(TEXT(",%s,"), Kind)); };
		Run.Steps.Add({FString(), FString(), 60, []
					   {
						   IntoTheHall(*GRun);
						   Clear(*GRun);
						   NothingOfTheScreen(*GRun);
						   FFigure& Who = GRun->Row.AddDefaulted_GetRef();
						   Who.Name = TEXT("Buttons");
						   Who.Body = Stand(*GRun->World, Grey, GRun->Floor, 180.0f);
						   if (ACharacter* const Body = Who.Body.Get())
						   {
							   CataclysmPlayerFigure::Dress(*Body, *Body->GetMesh(), TheHairsLook(/*bWoman=*/true));
						   }
						   LookAtThePersonsHead(*GRun);
					   }});
		// THE GREY ONES COME LAST: a head keeps the grey until it is dressed in another skin.
		for (int32 Sex = 0; Sex < 2 && Asked(TEXT("Face")); ++Sex)
		{
			for (const FCataclysmLookChoice& Choice : CataclysmCharacterLook::Faces(Sex == 1))
			{
				FCataclysmCharacterLook Look = TheHairsLook(Sex == 1);
				Look.Face = FName(Choice.Name);
				Look.Hair = TEXT("S_PulledBack");
				AButton(Run, FString::Printf(TEXT("buttons_Face_%s"), Choice.Name), Look, /*bGrey=*/false);
			}
		}
		for (int32 Sex = 0; Sex < 2 && Asked(TEXT("Neck")); ++Sex)
		{
			for (const TCHAR* const Tone : {TEXT("Tone1"), TEXT("Tone4"), TEXT("Tone8")})
			{
				FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(Sex == 1);
				Look.Hair = TEXT("None");
				Look.SkinTone = Tone;
				AButton(Run, FString::Printf(TEXT("buttons_Neck_%s_%s"), Sex == 1 ? TEXT("Woman") : TEXT("Man"), Tone), Look, /*bGrey=*/false);
			}
		}
		for (const FCataclysmLookChoice& Choice : CataclysmCharacterLook::Beards())
		{
			if (!Asked(TEXT("Beard")))
			{
				break;
			}
			FCataclysmCharacterLook Look = TheHairsLook(/*bWoman=*/false);
			Look.Beard = FName(Choice.Name) == FName(TEXT("None")) ? FName() : FName(Choice.Name);
			AButton(Run, FString::Printf(TEXT("buttons_Beard_%s"), Choice.Name), Look, /*bGrey=*/false);
		}
		for (const FCataclysmLookChoice& Choice : CataclysmCharacterLook::Hairstyles())
		{
			if (!Asked(TEXT("Hair")))
			{
				break;
			}
			FCataclysmCharacterLook Look = TheHairsLook(/*bWoman=*/true);
			Look.Hair = FName(Choice.Name);
			AButton(Run, FString::Printf(TEXT("buttons_Hair_%s"), Choice.Name), Look, /*bGrey=*/true);
		}
	}

	// ------------------------------------------------------------------------------------------------ the sliders

	/** A place of the sliders that is filmed beside the grey figure (`-CataclysmPlayerBodiesSliders`). */
	struct FSliderPlace
	{
		const TCHAR* Name;
		bool bWoman;
		float Weight;
		float Muscle;
	};
	const FSliderPlace SliderPlaces[] = {{TEXT("Man_Middle"), false, 0.0f, 0.0f},	  {TEXT("Man_Weight_High"), false, 1.0f, 0.0f}, {TEXT("Man_Weight_Low"), false, -1.0f, 0.0f},
										 {TEXT("Man_Muscle_High"), false, 0.0f, 1.0f}, {TEXT("Woman_Middle"), true, 0.0f, 0.0f},	{TEXT("Woman_Weight_High"), true, 1.0f, 0.0f},
										 {TEXT("Woman_Weight_Low"), true, -1.0f, 0.0f}};
	constexpr int32 SliderPlaceCount = UE_ARRAY_COUNT(SliderPlaces);
	/** Pictures a still waits with both figures held, so that the engine's anti-aliasing has settled. */
	constexpr int32 SliderStillFrames = 14;
	/** How far apart the grey figure and the place stand, and from how far the near picture is taken: a figure is about 700 pixels high in a picture 1080 high. */
	constexpr float SliderApartCm = 130.0f;
	constexpr float SliderNearCm = 680.0f;
	/** The sides a place is looked at from while it stands alone, each a quarter turn further round it. */
	const TCHAR* const SliderSides[] = {TEXT("front"), TEXT("right"), TEXT("back"), TEXT("left")};
	constexpr int32 SliderSideCount = UE_ARRAY_COUNT(SliderSides);
	/** The joints laid against the grey figure's in every picture of a movement, each in its own body's space. */
	const TCHAR* const SliderJoints[] = {TEXT("head"), TEXT("hand_r"), TEXT("hand_l"), TEXT("foot_r"), TEXT("foot_l")};
	constexpr int32 SliderJointCount = UE_ARRAY_COUNT(SliderJoints);
	/** Where an arm's skin can go into the trunk or a thigh. As rough a measure as `SkinThroughSkin` is: good beside the grey figure. */
	const FFold ArmFolds[] = {{TEXT("upper arm in chest"), {Chest, Chest}, {UpperArmL, UpperArmR}}, {TEXT("upper arm in belly"), {Belly, Belly}, {UpperArmL, UpperArmR}},
							  {TEXT("forearm in belly"), {Belly, Belly}, {ForearmL, ForearmR}},	   {TEXT("hand in belly"), {Belly, Belly}, {HandL, HandR}},
							  {TEXT("forearm in thigh"), {ThighL, ThighR}, {ForearmL, ForearmR}},  {TEXT("hand in thigh"), {ThighL, ThighR}, {HandL, HandR}}};

	/** One thing the grey figure and a place did together, and what was measured in its pictures. */
	struct FSliderDoes
	{
		FString What;
		int32 Frames = 0;
		/** The farthest each of `SliderJoints` lay from the grey figure's. */
		double Joints[SliderJointCount] = {};
		/** With a weapon for both hands: how far the left palm lay from where the grey figure's lies on the weapon, the worst and the sum. */
		bool bBothHands = false;
		double LeftWorst = 0.0;
		double LeftSum = 0.0;
		int32 LeftFrames = 0;
		/** An arm's skin inside the trunk or a thigh, the deepest: the grey figure's, the place's, and where the place's was. */
		double Arm[2] = {0.0, 0.0};
		const TCHAR* ArmWhere = TEXT("nowhere");
		/** With a weapon: the place's own fingers on its shaft, the right hand's and the left's: the pad farthest off it, and the skin deepest in it. */
		bool bHolds = false;
		double PadOff[2] = {0.0, 0.0};
		double Deep[2] = {0.0, 0.0};
		/** The left palm's place along the weapon, from the weapon's end at the hand's side, at the least: below nought it lies past the end. */
		double FromTheEnd = UE_BIG_NUMBER;
		/** How many pictures the clip itself has. The left hand is measured inside them, without the pictures in which it is brought there and let go. */
		int32 ClipFrames = 0;
	};

	/** Which picture of several clips is kept for a still. */
	struct FSliderMoment
	{
		int32 Clip = 0;
		int32 Frame = 0;
		double Most = -UE_BIG_NUMBER;
	};

	struct FSliders
	{
		TArray<FSliderDoes> Did;
		/** The two-handed basic attacks' clips, each once. */
		TArray<const TCHAR*> BothHands;
		bool bMeasures = true;
		/** What the clip being played is looked through for: nothing, the right hand at its highest, both hands farthest in front. */
		FSliderMoment* Sought = nullptr;
		int32 Clip = 0;
		FSliderMoment High;
		FSliderMoment Front;
		/** The right palm's skin against the grip, the grey figure's and the place's. */
		float Palm[2] = {-1.0f, -1.0f};
		/** Six men at the game's distance with both sliders at an end, with both in the middle, and not seen: the graphics card's and the whole picture's time. */
		double CardMs[3] = {0.0, 0.0, 0.0};
		double PictureMs[3] = {0.0, 0.0, 0.0};
		double Before = 0.0;
		TArray<FString> Lines;
		/** In the run that was measured, the grey figure's: how far one foot was over the other at the most, and one hand from the other. */
		double Lift = 0.0;
		double Wide = 0.0;
		/** Both were stopped in their run, for a still. */
		bool bStopped = false;
		/** What the run measured of the feet, written when it was over: the bodies of a place are stood anew after it. */
		FString Feet;
		/** How the place stands: its lines, and where its shoulders' middle and how far apart its feet were as the clip has them. */
		TArray<FString> Stance;
		FVector PlainShoulders = FVector::ZeroVector;
		double PlainFeet = 0.0;
		/** The way they run: to a side of the near picture, and to the side on which the floor goes on farther. */
		FVector Way = FVector::ZeroVector;
	};
	FSliders GSliders;

	/**
	 * The deepest an arm's skin of a figure lies in its trunk or a thigh, by the rough measure (`SkinThroughSkin`), and where;
	 * `OutLower` is the same of forearm and hand alone, without the upper arm, whose skin meets the chest's on every figure.
	 */
	double ArmsInTheBody(const USkeletalMeshComponent& Mesh, const TArray<FVector3f>& Points, const FFigure& Who, const TCHAR*& OutWhere, double& OutLower)
	{
		double Deepest = 0.0;
		OutLower = 0.0;
		for (const FFold& Fold : ArmFolds)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const double Deep = SkinThroughSkin(Mesh, Points, Who, Fold.Into[Side], Fold.Goes[Side]);
				if (Deep > Deepest)
				{
					Deepest = Deep;
					OutWhere = Fold.Name;
				}
				if (Fold.Goes[0] != UpperArmL)
				{
					OutLower = FMath::Max(OutLower, Deep);
				}
			}
		}
		return Deepest;
	}

	/** The shaft a hand closes round, its radius in cm: `SHAFT_CM` of `tools/generate_slider_bodies.py`, which a test holds this to. */
	constexpr double ShaftRadiusCm = 1.8;
	/** The pictures over which a hand closes and is brought to the weapon (`UCataclysmPlayerHandsAnimInstance::EaseSeconds`), rounded up, and one more. */
	constexpr int32 EaseFrames = 6;

	/** The skin of the fingers of a mesh, by the bone that moves each point most: each finger's pad (its last bone's skin), and all of a hand's. Right, then left. */
	struct FFingerSkin
	{
		TArray<int32> Pads[2][5];
		TArray<int32> All[2];
	};

	const FFingerSkin& FingerSkinOf(const USkeletalMeshComponent& Mesh)
	{
		static TMap<TWeakObjectPtr<const USkeletalMesh>, FFingerSkin> Known;
		const USkeletalMesh* const Asset = Mesh.GetSkeletalMeshAsset();
		if (const FFingerSkin* const Has = Known.Find(Asset))
		{
			return *Has;
		}
		FFingerSkin& Skin = Known.Add(Asset);
		const FSkeletalMeshRenderData* const Render = Mesh.GetSkeletalMeshRenderData();
		const FSkinWeightVertexBuffer* const Weights = Render && !Render->LODRenderData.IsEmpty() ? Mesh.GetSkinWeightBuffer(0) : nullptr;
		if (!Asset || !Weights)
		{
			return Skin;
		}
		const FSkeletalMeshLODRenderData& Level = Render->LODRenderData[0];
		const TCHAR* const Fingers[5] = {TEXT("index_"), TEXT("middle_"), TEXT("ring_"), TEXT("pinky_"), TEXT("thumb_")};
		for (int32 Point = 0; Point < static_cast<int32>(Level.GetNumVertices()); ++Point)
		{
			int32 Section = 0;
			int32 InSection = 0;
			Level.GetSectionFromVertexIndex(Point, Section, InSection);
			const TArray<FBoneIndexType>& Map = Level.RenderSections[Section].BoneMap;
			int32 Most = INDEX_NONE;
			uint16 Share = 0;
			for (uint32 Influence = 0; Influence < Weights->GetMaxBoneInfluences(); ++Influence)
			{
				const int32 InMap = static_cast<int32>(Weights->GetBoneIndex(Point, Influence));
				if (Weights->GetBoneWeight(Point, Influence) > Share && Map.IsValidIndex(InMap))
				{
					Share = Weights->GetBoneWeight(Point, Influence);
					Most = Map[InMap];
				}
			}
			const FString Bone = Most == INDEX_NONE ? FString() : Asset->GetRefSkeleton().GetBoneName(Most).ToString();
			const int32 Side = Bone.EndsWith(TEXT("_r")) ? 0 : Bone.EndsWith(TEXT("_l")) ? 1 : INDEX_NONE;
			if (Side == INDEX_NONE || !IsAFingerBone(FName(*Bone)) || Bone.Contains(TEXT("metacarpal")))
			{
				continue;
			}
			Skin.All[Side].Add(Point);
			for (int32 Finger = 0; Finger < 5; ++Finger)
			{
				if (Bone.StartsWith(Fingers[Finger]) && Bone.Contains(TEXT("_03_")))
				{
					Skin.Pads[Side][Finger].Add(Point);
				}
			}
		}
		return Skin;
	}

	/**
	 * How the fingers of a hand (0 the right, 1 the left) lie on the shaft of the weapon in the right hand, which runs through the grip
	 * along the weapon's long side: `InOutPadOff` grows to the pad that lies farthest off it (each pad's nearest skin), `InOutDeep` to
	 * the fingers' skin deepest in it. `Points` are the skin's, in the mesh's own space.
	 */
	void FingersOnTheShaft(const USkeletalMeshComponent& Mesh, const TArray<FVector3f>& Points, const int32 Side, const UStaticMeshComponent& Weapon, double& InOutPadOff, double& InOutDeep)
	{
		const FTransform ToMesh = Mesh.GetComponentTransform().Inverse();
		const FVector Grip = ToMesh.TransformPosition(Mesh.GetSocketLocation(UCataclysmWeaponMeshes::RightHandSocket));
		const FVector Along = ToMesh.TransformVectorNoScale(Weapon.GetComponentTransform().GetUnitAxis(EAxis::Z)).GetSafeNormal();
		const FFingerSkin& Skin = FingerSkinOf(Mesh);
		for (const TArray<int32>& Pad : Skin.Pads[Side])
		{
			double Nearest = UE_BIG_NUMBER;
			for (const int32 Point : Pad)
			{
				if (Points.IsValidIndex(Point))
				{
					Nearest = FMath::Min(Nearest, static_cast<double>(FMath::PointDistToLine(FVector(Points[Point]), Along, Grip)) - ShaftRadiusCm);
				}
			}
			if (Nearest < UE_BIG_NUMBER)
			{
				InOutPadOff = FMath::Max(InOutPadOff, Nearest);
			}
		}
		for (const int32 Point : Skin.All[Side])
		{
			if (Points.IsValidIndex(Point))
			{
				InOutDeep = FMath::Max(InOutDeep, ShaftRadiusCm - static_cast<double>(FMath::PointDistToLine(FVector(Points[Point]), Along, Grip)));
			}
		}
	}

	/** The player's own body and head at a place of the sliders, on a body that stands as the grey figure. */
	void DressAs(ACharacter& Body, const bool bWoman, const float Weight, const float Muscle)
	{
		FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(bWoman);
		Look.Weight = Weight;
		Look.Muscle = Muscle;
		CataclysmPlayerFigure::Dress(Body, *Body.GetMesh(), Look);
		// AT THE SIZE IT WAS MADE: its joints are laid against the grey figure's, which is that tall.
		Body.GetMesh()->SetRelativeScale3D(FVector::OneVector);
	}

	FVector SliderStands(const FRun& Run, const int32 One)
	{
		return Run.Floor + FVector(0.0, (One == 0 ? -0.5 : 0.5) * SliderApartCm, 0.0);
	}

	/**
	 * The grey figure and a place, side by side. A PLACE IS STOOD ANEW FOR EACH PART OF ITS FILM (`bFirst` for the first, which begins
	 * its table), so that a run and a blow begin with bodies that nobody has held or stopped for a still.
	 */
	void StandThePlace(FRun& Run, const int32 Place, const bool bFirst)
	{
		Clear(Run);
		NothingOfTheScreen(Run);
		GSliders.bStopped = false;
		if (bFirst)
		{
			GSliders.Did.Reset();
			GSliders.High = GSliders.Front = FSliderMoment();
			GSliders.Palm[0] = GSliders.Palm[1] = -1.0f;
			GSliders.Lift = GSliders.Wide = 0.0;
			GSliders.Feet.Reset();
			GSliders.Stance.Reset();
		}
		for (int32 One = 0; One < 2; ++One)
		{
			FFigure& Who = Run.Row.AddDefaulted_GetRef();
			Who.Name = One == 0 ? Grey : SliderPlaces[Place].Name;
			Who.Body = Stand(*Run.World, Grey, SliderStands(Run, One), 180.0f);
			if (One == 1 && Who.Body.IsValid())
			{
				DressAs(*Who.Body, SliderPlaces[Place].bWoman, SliderPlaces[Place].Weight, SliderPlaces[Place].Muscle);
			}
			TellTheLimbsApart(Who);
		}
		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: %s has no mesh under %s; tools/generate_slider_bodies.py makes them"), SliderPlaces[Place].Name, Folder);
		}
	}

	/** Both figures stop where they are in their movement, or go on. */
	void SlidersHeld(FRun& Run, const bool bHeld)
	{
		for (const FFigure& Who : Run.Row)
		{
			if (ACharacter* const Body = Who.Body.Get())
			{
				Body->CustomTimeDilation = bHeld ? 0.0f : 1.0f;
			}
		}
	}

	void SlidersLook(FRun& Run, const bool bNear)
	{
		FVector Middle = FVector::ZeroVector;
		for (const FFigure& Who : Run.Row)
		{
			Middle += (Who.Body.IsValid() ? Who.Body->GetActorLocation() : Run.Floor) / Run.Row.Num();
		}
		const FVector To(Middle.X, Middle.Y, Run.Floor.Z + 92.0);
		if (bNear)
		{
			Look(Run, To + FVector(-FMath::Cos(FMath::DegreesToRadians(12.0)), 0.0, FMath::Sin(FMath::DegreesToRadians(12.0))) * SliderNearCm, To, 40.0f);
		}
		else
		{
			LookAsTheGame(Run, To);
		}
	}

	/** The place alone and near, from `Turn` degrees round it. The grey figure beside it is out of sight until the place is stood anew. */
	void SlidersLookRound(FRun& Run, const float Turn)
	{
		if (Run.Row.Num() < 2 || !Run.Row[1].Body.IsValid())
		{
			return;
		}
		if (Run.Row[0].Body.IsValid())
		{
			Run.Row[0].Body->SetActorHiddenInGame(true);
		}
		const FVector At = Run.Row[1].Body->GetActorLocation();
		const FVector To(At.X, At.Y, Run.Floor.Z + 92.0);
		const FVector From = FVector(-FMath::Cos(FMath::DegreesToRadians(12.0)), 0.0, FMath::Sin(FMath::DegreesToRadians(12.0))).RotateAngleAxis(Turn, FVector::UpVector);
		Look(Run, To + From * SliderNearCm, To, 40.0f);
	}

	/** Both turned a little away from the camera, so that an arm in front of the body is seen. */
	void SlidersTurned(FRun& Run)
	{
		for (const FFigure& Who : Run.Row)
		{
			if (ACharacter* const Body = Who.Body.Get())
			{
				Body->SetActorRotation(FRotator(0.0, 150.0, 0.0));
			}
		}
	}

	/** How far the floor goes on from where they stand, in cm and at most 20 m: level ground with nothing in the way at the height of a hip. */
	double FloorGoesOn(const FRun& Run, const FVector& Way)
	{
		FCollisionQueryParams How(FName(TEXT("CataclysmPlayerBodies")), false);
		// NOT THE BODIES THEMSELVES, which stand to both sides of where the trace begins: in the second film it read 0 cm both ways.
		for (TActorIterator<APawn> Pawn(Run.World.Get()); Pawn; ++Pawn)
		{
			How.AddIgnoredActor(*Pawn);
		}
		double Far = 0.0;
		for (double Cm = 100.0; Cm <= 2000.0; Cm += 100.0)
		{
			const FVector There = Run.Floor + Way * Cm;
			FHitResult Under;
			const bool bFloor = Run.World->LineTraceSingleByChannel(Under, There + FVector(0.0, 0.0, 100.0), There - FVector(0.0, 0.0, 100.0), ECC_WorldStatic, How) &&
								FMath::Abs(Under.ImpactPoint.Z - Run.Floor.Z) < 10.0;
			FHitResult Wall;
			if (!bFloor || Run.World->LineTraceSingleByChannel(Wall, Run.Floor + FVector(0.0, 0.0, 90.0), There + FVector(0.0, 0.0, 90.0), ECC_WorldStatic, How))
			{
				break;
			}
			Far = Cm;
		}
		return Far;
	}

	void SlidersRun(FRun& Run)
	{
		if (GSliders.Way.IsZero())
		{
			const double Right = FloorGoesOn(Run, FVector(0.0, 1.0, 0.0));
			const double Left = FloorGoesOn(Run, FVector(0.0, -1.0, 0.0));
			GSliders.Way = FVector(0.0, Right >= Left ? 1.0 : -1.0, 0.0);
			UE_LOG(LogCataclysm, Display, TEXT("PLAYER BODIES: they run where the floor goes on for %.0f cm (the other way %.0f)"), FMath::Max(Right, Left), FMath::Min(Right, Left));
		}
		for (const FFigure& Who : Run.Row)
		{
			if (ACharacter* const Body = Who.Body.Get())
			{
				Body->GetCharacterMovement()->MaxWalkSpeed = ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond;
				Body->AddMovementInput(GSliders.Way, 1.0f);
			}
		}
	}

	/**
	 * Both stop where they are in their run, bones and place, for a still: their poses are no longer worked out and they are no longer
	 * moved. The engine's time is left as it is, and nobody runs on afterwards: the place is stood anew.
	 */
	void SlidersStopped(FRun& Run)
	{
		for (const FFigure& Who : Run.Row)
		{
			if (ACharacter* const Body = Who.Body.Get())
			{
				Body->GetMesh()->bPauseAnims = true;
				Body->GetCharacterMovement()->SetComponentTickEnabled(false);
			}
		}
		GSliders.bStopped = true;
	}

	/** The forward turns of the upper arms tried in a blow, in degrees. */
	const float ForwardTried[] = {0.0f, 4.0f, 8.0f, 12.0f};

	/** The turns of the upper arms the film tries on every place, in degrees nearer the body. */
	const float ArmsTried[] = {12.0f, 9.0f, 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -9.0f, -12.0f};
	/** Pictures a standing body is given before it is measured after its stance was changed. */
	constexpr int32 StanceSettles = 10;
	constexpr int32 StanceFrames = StanceSettles * (3 + static_cast<int32>(UE_ARRAY_COUNT(ArmsTried)));

	/**
	 * HOW A PLACE STANDS, one picture of it: the standing body first as the clip has it (twice as long, it was just made), then with
	 * the stance of its sex and weight, then with its upper arms hung at each of `ArmsTried`. Each is measured in its last picture:
	 * how far shoulders and feet moved, and how deep the arms lie in the body. THE TABLE OF THE TURNS IS WHAT THE STANCE'S NUMBERS
	 * ARE SET FROM: the least turn away from the body at which a heavy body's forearms and hands are out of it.
	 */
	void StanceFrame(FRun& Run, const int32 Place, const int32 Frame)
	{
		if (Run.Row.Num() != 2 || !Run.Row[0].Body.IsValid() || !Run.Row[1].Body.IsValid())
		{
			return;
		}
		SlidersLook(Run, false);
		USkeletalMeshComponent& Mesh = *Run.Row[1].Body->GetMesh();
		UCataclysmPlayerHandsAnimInstance* const Hands = Cast<UCataclysmPlayerHandsAnimInstance>(Mesh.GetPostProcessInstance());
		if (!Hands)
		{
			if (Frame == 0)
			{
				GSliders.Stance.Add(TEXT("stance: the body has no hands' Blueprint, nothing was tried"));
			}
			return;
		}
		const FSliderPlace& Is = SliderPlaces[Place];
		// 0 as the clip has it, 1 its own stance, from 2 on the turns tried.
		const int32 Part = FMath::Max(Frame / StanceSettles - 1, 0);
		const int32 Tried = Part - 2;
		if (Frame == 0)
		{
			Hands->StandsAs(/*bWoman=*/false, 0.0f, 0.0f);
			Hands->ArmsTurned(0.0f, 0.0f);
		}
		else if (Frame % StanceSettles == 0 && Part == 1)
		{
			Hands->StandsAs(Is.bWoman, Is.Weight, Is.Muscle);
		}
		else if (Frame % StanceSettles == 0 && Tried >= 0 && Tried < static_cast<int32>(UE_ARRAY_COUNT(ArmsTried)))
		{
			Hands->ArmsTurned(ArmsTried[Tried], 0.0f);
		}
		if ((Frame + 1) % StanceSettles != 0 || Frame < 2 * StanceSettles - 1)
		{
			return;
		}
		const FVector Shoulders = (At(Mesh, TEXT("upperarm_l")) + At(Mesh, TEXT("upperarm_r"))) * 0.5;
		const double Feet = FVector::Dist2D(At(Mesh, TEXT("ball_l")), At(Mesh, TEXT("ball_r")));
		TArray<FVector3f> Points;
		const TCHAR* Where = TEXT("nowhere");
		double Lower = 0.0;
		const double Deep = SkinOf(Mesh, Points) ? ArmsInTheBody(Mesh, Points, Run.Row[1], Where, Lower) : -1.0;
		const FString Arms = FString::Printf(TEXT("arm in the body %.1f (%s), forearm and hand alone %.1f"), Deep, Where, Lower);
		if (Part == 0)
		{
			GSliders.PlainShoulders = Shoulders;
			GSliders.PlainFeet = Feet;
			GSliders.Stance.Add(FString::Printf(TEXT("stands as the clip has it: %s"), *Arms));
		}
		else if (Part == 1)
		{
			const FVector Moved = GSliders.PlainShoulders - Shoulders;
			GSliders.Stance.Add(FString::Printf(TEXT("stands with its stance (upper arms %.1f degrees nearer): shoulders %.1f lower and %.1f farther back, feet %.1f nearer each other; %s"),
												(Is.bWoman ? UCataclysmPlayerHandsAnimInstance::WomansArmsNearerDegrees : 0.0f) -
													UCataclysmPlayerHandsAnimInstance::ArmsOutFor(Is.bWoman, Is.Weight, Is.Muscle),
												Moved.Z, Moved | Run.Row[1].Body->GetActorForwardVector(),
												GSliders.PlainFeet - Feet, *Arms));
		}
		else
		{
			GSliders.Stance.Add(FString::Printf(TEXT("upper arms %+.0f degrees nearer: %s"), ArmsTried[Tried], *Arms));
			if (Tried == static_cast<int32>(UE_ARRAY_COUNT(ArmsTried)) - 1)
			{
				Hands->StandsAs(Is.bWoman, Is.Weight, Is.Muscle);
			}
		}
	}

	/** How far one of the grey figure's feet is over the other, and one of its hands from the other: what the run's two stills are chosen by. */
	double LiftOf(const USkeletalMeshComponent& Mesh)
	{
		return FMath::Abs(At(Mesh, TEXT("ball_l")).Z - At(Mesh, TEXT("ball_r")).Z);
	}

	double WideOf(const USkeletalMeshComponent& Mesh)
	{
		return FVector::Dist(At(Mesh, TEXT("hand_l")), At(Mesh, TEXT("hand_r")));
	}

	/**
	 * One picture of a run that is stopped where a still is wanted, chosen by the clip's own heights and not by time: with `bStep`
	 * where one foot is highest over the other (it is in the air and the other carries), else where the hands are farthest apart.
	 * What "highest" and "farthest" are was measured in the run before. Never in a run's first second, and at `Last` whatever is so.
	 */
	void RunsToItsStill(FRun& Run, const int32 Frame, const bool bStep, const int32 Last)
	{
		if (GSliders.bStopped || Run.Row.Num() != 2 || !Run.Row[0].Body.IsValid() || !Run.Row[1].Body.IsValid())
		{
			return;
		}
		SlidersRun(Run);
		SlidersLook(Run, false);
		const USkeletalMeshComponent& Like = *Run.Row[0].Body->GetMesh();
		if (Frame >= Last || (Frame >= 30 && (bStep ? LiftOf(Like) >= 0.97 * GSliders.Lift : WideOf(Like) >= 0.97 * GSliders.Wide)))
		{
			SlidersStopped(Run);
		}
	}

	/** What the run that is over measured of the feet, kept as a line of the table. A figure that did not get away from its place is named: its numbers are a standing body's. */
	void KeepTheFeet(FRun& Run)
	{
		GSliders.Feet = TEXT("running, grey then own:");
		for (int32 One = 0; One < Run.Row.Num(); ++One)
		{
			const FFigure& Who = Run.Row[One];
			const FVector2D Ran = FootSlide(Who.Balls[1][0], Who.Balls[1][1]);
			const double Far = Who.Body.IsValid() ? FVector::Dist2D(Who.Body->GetActorLocation(), SliderStands(Run, One)) : 0.0;
			GSliders.Feet += FString::Printf(TEXT(" ran %.0f cm, a standing foot slides %.1f cm a step (worst %.1f), soles from the floor at the lowest %.1f cm;"), Far, Ran.X, Ran.Y,
											 Who.Lowest[1].IsEmpty() ? -1.0f : FMath::Min(Who.Lowest[1]));
			if (Far < 300.0)
			{
				GSliders.Feet += TEXT(" IT DID NOT RUN;");
				UE_LOG(LogCataclysm, Error, TEXT("PLAYER BODIES: %s did not run: it came %.0f cm from its place"), *Who.Name, Far);
			}
		}
	}

	/** The middle of the left palm, by its bones, in the place and turn of the right hand's grip: where on the weapon the left hand is. */
	FVector LeftPalmOnTheWeapon(const USkeletalMeshComponent& Mesh)
	{
		return Mesh.GetSocketTransform(UCataclysmWeaponMeshes::RightHandSocket).InverseTransformPositionNoScale((At(Mesh, TEXT("hand_l")) + At(Mesh, TEXT("middle_01_l"))) * 0.5);
	}

	/** One picture in which both move: they are followed, and measured against each other. */
	void SliderFrame(FRun& Run, const int32 Frame, const bool bRuns)
	{
		if (Run.Row.Num() != 2 || !Run.Row[0].Body.IsValid() || !Run.Row[1].Body.IsValid() || GSliders.Did.IsEmpty())
		{
			return;
		}
		USkeletalMeshComponent* Meshes[2] = {Run.Row[0].Body->GetMesh(), Run.Row[1].Body->GetMesh()};
		if (bRuns)
		{
			SlidersRun(Run);
		}
		SlidersLook(Run, false);
		if (!GSliders.bMeasures)
		{
			return;
		}
		FSliderDoes& Does = GSliders.Did.Last();
		++Does.Frames;
		for (int32 Joint = 0; Joint < SliderJointCount; ++Joint)
		{
			const FName Bone(SliderJoints[Joint]);
			Does.Joints[Joint] = FMath::Max(Does.Joints[Joint], FVector::Dist(Meshes[0]->GetSocketTransform(Bone, RTS_Component).GetLocation(),
																			  Meshes[1]->GetSocketTransform(Bone, RTS_Component).GetLocation()));
		}
		// THE LEFT HAND IS MEASURED INSIDE THE CLIP: it is brought to the weapon as the clip blends in and let go as it blends out.
		const bool bLeftIsThere = Does.bBothHands && Frame >= EaseFrames && Frame < Does.ClipFrames - EaseFrames;
		if (bLeftIsThere)
		{
			const double Off = FVector::Dist(LeftPalmOnTheWeapon(*Meshes[0]), LeftPalmOnTheWeapon(*Meshes[1]));
			Does.LeftWorst = FMath::Max(Does.LeftWorst, Off);
			Does.LeftSum += Off;
			++Does.LeftFrames;
		}
		if (bRuns && Frame >= 30)
		{
			GSliders.Lift = FMath::Max(GSliders.Lift, LiftOf(*Meshes[0]));
			GSliders.Wide = FMath::Max(GSliders.Wide, WideOf(*Meshes[0]));
		}
		if (GSliders.Sought && Frame >= EaseFrames)
		{
			// LOOKED FOR ON THE GREY FIGURE: both are in the same picture of the same clip.
			const FVector Hands = (At(*Meshes[0], TEXT("hand_r")) + At(*Meshes[0], TEXT("hand_l"))) * 0.5;
			const double Now = GSliders.Sought == &GSliders.High ? At(*Meshes[0], TEXT("hand_r")).Z
																 : ((Hands - At(*Meshes[0], TEXT("pelvis"))) | Run.Row[0].Body->GetActorForwardVector());
			if (Now > GSliders.Sought->Most)
			{
				*GSliders.Sought = {GSliders.Clip, Frame, Now};
			}
		}
		for (int32 One = 0; One < 2; ++One)
		{
			FFigure& Who = Run.Row[One];
			TArray<FVector3f> Points;
			if (!SkinOf(*Meshes[One], Points))
			{
				continue;
			}
			const TCHAR* Where = Does.ArmWhere;
			double Lower = 0.0;
			const double Deep = ArmsInTheBody(*Meshes[One], Points, Who, Where, Lower);
			if (Deep > Does.Arm[One])
			{
				Does.Arm[One] = Deep;
				Does.ArmWhere = One == 1 ? Where : Does.ArmWhere;
			}
			UStaticMeshComponent* const Held = One == 1 ? Who.Weapon.Get() : nullptr;
			if (Held && Frame >= EaseFrames)
			{
				Does.bHolds = true;
				FingersOnTheShaft(*Meshes[1], Points, 0, *Held, Does.PadOff[0], Does.Deep[0]);
				if (bLeftIsThere)
				{
					FingersOnTheShaft(*Meshes[1], Points, 1, *Held, Does.PadOff[1], Does.Deep[1]);
					if (const UStaticMesh* const Shape = Held->GetStaticMesh())
					{
						const FTransform& Lies = Held->GetComponentTransform();
						const FVector Palm = (At(*Meshes[1], TEXT("hand_l")) + At(*Meshes[1], TEXT("middle_01_l"))) * 0.5;
						Does.FromTheEnd = FMath::Min(Does.FromTheEnd, (Lies.InverseTransformPosition(Palm).Z - Shape->GetBoundingBox().Min.Z) * Lies.GetScale3D().Z);
					}
				}
			}
			// THE FIRST SECOND OF A RUN IS ITS START, in which a foot is meant to push off.
			if (bRuns && Frame >= 30)
			{
				Who.Balls[1][0].Add(At(*Meshes[One], TEXT("ball_l")));
				Who.Balls[1][1].Add(At(*Meshes[One], TEXT("ball_r")));
				float Lowest = UE_BIG_NUMBER;
				for (const FVector3f& Point : Points)
				{
					Lowest = FMath::Min(Lowest, Point.Z);
				}
				Who.Lowest[1].Add(Lowest + static_cast<float>(Meshes[One]->GetComponentLocation().Z - Run.Floor.Z));
			}
			if (GSliders.Palm[One] < 0.0f && Who.Weapon.IsValid())
			{
				GSliders.Palm[One] = PalmAgainstGrip(*Meshes[One], Points);
			}
		}
	}

	/** What a place measured, as lines of the table. */
	void WriteTheSliderLines(FRun& Run)
	{
		if (Run.Row.Num() != 2 || !Run.Row[0].Body.IsValid() || !Run.Row[1].Body.IsValid())
		{
			GSliders.Lines.Add(TEXT("A PLACE DID NOT STAND AND WAS NOT MEASURED"));
			return;
		}
		const FString& Name = Run.Row[1].Name;
		const USkeletalMesh* const Like = Run.Row[0].Body->GetMesh()->GetSkeletalMeshAsset();
		const USkeletalMesh* const Own = Run.Row[1].Body->GetMesh()->GetSkeletalMeshAsset();
		if (Like && Own)
		{
			const FRestPose Rest = RestPoseAgainst(*Own, *Like);
			GSliders.Lines.Add(FString::Printf(TEXT("%-18s at rest against the grey figure: %d bones, %d it lacks; farthest %s %.3f cm; fingers %s %.3f cm"), *Name, Rest.Bones, Rest.Missing,
											   *Rest.Farthest.ToString(), Rest.FarthestCm, *Rest.FarthestFinger.ToString(), Rest.FingersCm));
		}
		for (const FSliderDoes& Does : GSliders.Did)
		{
			FString Line = FString::Printf(TEXT("%-18s %-22s %3d pictures | joints from the grey figure's:"), *Name, *Does.What, Does.Frames);
			for (int32 Joint = 0; Joint < SliderJointCount; ++Joint)
			{
				Line += FString::Printf(TEXT(" %s %.1f"), SliderJoints[Joint], Does.Joints[Joint]);
			}
			Line += FString::Printf(TEXT(" | arm in trunk or thigh: grey %.1f, own %.1f (%s)"), Does.Arm[0], Does.Arm[1], Does.ArmWhere);
			if (Does.bHolds)
			{
				Line += FString::Printf(TEXT(" | own right hand on a shaft of %.1f: the pad farthest off it %.1f, skin deepest in it %.1f"), ShaftRadiusCm, Does.PadOff[0], Does.Deep[0]);
			}
			if (Does.bBothHands)
			{
				Line += FString::Printf(TEXT(" | own left hand: pad %.1f, deepest %.1f, its palm %.1f from the weapon's end (below nought: past it)"
											 " | left palm from the grey figure's place on the weapon: worst %.1f, mean %.1f in %d pictures"),
										Does.PadOff[1], Does.Deep[1], Does.FromTheEnd, Does.LeftWorst, Does.LeftFrames ? Does.LeftSum / Does.LeftFrames : 0.0, Does.LeftFrames);
			}
			GSliders.Lines.Add(Line);
		}
		GSliders.Lines.Add(FString::Printf(TEXT("%-18s %s"), *Name, *GSliders.Feet));
		for (const FString& Line : GSliders.Stance)
		{
			GSliders.Lines.Add(FString::Printf(TEXT("%-18s %s"), *Name, *Line));
		}
		GSliders.Lines.Add(FString::Printf(TEXT("%-18s the right palm's skin from the grip: grey %.1f cm, own %.1f cm; stills: the swing is %s at its picture %d, both hands %s at its picture %d"), *Name,
										   GSliders.Palm[0], GSliders.Palm[1], OneHandedSwings[FMath::Clamp(GSliders.High.Clip, 0, 2)], GSliders.High.Frame,
										   GSliders.BothHands.IsValidIndex(GSliders.Front.Clip) ? GSliders.BothHands[GSliders.Front.Clip] : TEXT("(none)"), GSliders.Front.Frame));
	}

	/**
	 * THE SLIDERS IN THE GAME (`-CataclysmPlayerBodiesSliders`): each of `SliderPlaces` beside the grey figure in the same picture of the
	 * same clip, at the size it was made, in grey with painted underclothes. Stills as the game's camera sees them and near
	 * (`<Place>_<idle|run|run_arms|swing|both_hands>_<game|near>`): standing, running with one foot in the air and the other carrying,
	 * running with the arms at their widest, one arm at the top of a one-handed swing (the picture in which the right hand is
	 * highest), both hands on a weapon in front (the picture of a greatsword's basic attack in which the hands are farthest in front
	 * of the hips). Measured in every picture in which they move, and in every two-handed basic attack.
	 */
	void TheSliders(FRun& Run)
	{
		GSliders = FSliders();
		for (const FCataclysmSkillMovement& Row : FCataclysmSkillMovements::Table())
		{
			const FString Skill(Row.SkillRow);
			if (Skill.EndsWith(TEXT("_Basic")) && !Skill.Contains(TEXT("_Fist_")) && Row.Hand == ECataclysmMovementHand::Both
				&& !GSliders.BothHands.ContainsByPredicate([&Row](const TCHAR* const Has) { return FCString::Strcmp(Has, Row.Path) == 0; }))
			{
				GSliders.BothHands.Add(Row.Path);
			}
		}
		const auto Moves = [&Run](const FString& What, const int32 Frames, TFunction<void()> Begin, const bool bRuns = false)
		{
			Run.Steps.Add({FString(), FString(), Frames,
						   [What, Begin]
						   {
							   SlidersHeld(*GRun, false);
							   GSliders.bMeasures = true;
							   GSliders.Sought = nullptr;
							   if (Begin)
							   {
								   Begin();
							   }
							   GSliders.Did.AddDefaulted_GetRef().What = What;
						   },
						   [bRuns](const int32 Frame) { SliderFrame(*GRun, Frame, bRuns); }});
		};
		// A STILL OF A RUN IS OF BODIES STOPPED ALREADY (`SlidersStopped`); every other holds them here.
		const auto Still = [&Run](const TCHAR* const Place, const TCHAR* const Moment, const bool bOfARun = false)
		{
			Run.Steps.Add({FString::Printf(TEXT("%s_%s_game"), Place, Moment), FString(), SliderStillFrames, [bOfARun]
						   {
							   if (!bOfARun)
							   {
								   SlidersHeld(*GRun, true);
							   }
							   SlidersLook(*GRun, false);
						   }});
			Run.Steps.Add({FString::Printf(TEXT("%s_%s_near"), Place, Moment), FString(), SliderStillFrames, [] { SlidersLook(*GRun, true); }});
		};
		// A CLIP AGAIN, held at the picture that was found when it was measured.
		const auto Again = [&Run](const int32 Frames, const bool bBothHands)
		{
			Run.Steps.Add({FString(), FString(), Frames,
						   [bBothHands]
						   {
							   SlidersHeld(*GRun, false);
							   GSliders.bMeasures = false;
							   const FSliderMoment& Kept = bBothHands ? GSliders.Front : GSliders.High;
							   const TCHAR* const Clip = bBothHands ? (GSliders.BothHands.IsValidIndex(Kept.Clip) ? GSliders.BothHands[Kept.Clip] : nullptr) : OneHandedSwings[FMath::Clamp(Kept.Clip, 0, 2)];
							   for (const FFigure& Who : GRun->Row)
							   {
								   Play(Who, Clip, /*bDeath=*/false);
								   if (bBothHands && Clip && Who.Body.IsValid())
								   {
									   CataclysmPlayerFigure::MovesWithBothHands(*Who.Body->GetMesh(), static_cast<float>(FramesOf(Clip) - 8) / FramesPerSecond);
								   }
							   }
						   },
						   [bBothHands](const int32 Frame)
						   {
							   SliderFrame(*GRun, Frame, /*bRuns=*/false);
							   if (Frame >= (bBothHands ? GSliders.Front : GSliders.High).Frame)
							   {
								   SlidersHeld(*GRun, true);
							   }
						   }});
		};
		const auto ShortName = [](const TCHAR* const Clip) { return FPaths::GetExtension(FString(Clip)).Replace(TEXT("PM_Own_"), TEXT("")); };
		int32 LongestSwing = 30;
		for (const TCHAR* const Clip : OneHandedSwings)
		{
			LongestSwing = FMath::Max(LongestSwing, FramesOf(Clip));
		}
		int32 LongestBoth = 30;
		for (const TCHAR* const Clip : GSliders.BothHands)
		{
			LongestBoth = FMath::Max(LongestBoth, FramesOf(Clip));
		}
		for (int32 Place = 0; Place < SliderPlaceCount; ++Place)
		{
			const TCHAR* const Name = SliderPlaces[Place].Name;
			Moves(TEXT("stands"), 45, [Place] { StandThePlace(*GRun, Place, /*bFirst=*/true); });
			Still(Name, TEXT("idle"));
			// THE PLACE ALONE, STANDING, FROM FOUR SIDES: where two places of the skin meet, no line may show in the light.
			for (int32 Side = 0; Side < SliderSideCount; ++Side)
			{
				Run.Steps.Add({FString::Printf(TEXT("%s_idle_%s"), Name, SliderSides[Side]), FString(), SliderStillFrames, [Side] { SlidersLookRound(*GRun, 90.0f * Side); }});
			}
			Run.Steps.Add({FString(), FString(), StanceFrames,
						   [Place]
						   {
							   SlidersHeld(*GRun, false);
							   StandThePlace(*GRun, Place, /*bFirst=*/false);
						   },
						   [Place](const int32 Frame) { StanceFrame(*GRun, Place, Frame); }});
			Moves(TEXT("runs"), 105, [Place] { StandThePlace(*GRun, Place, /*bFirst=*/false); }, /*bRuns=*/true);
			for (const bool bStep : {true, false})
			{
				constexpr int32 RunsFor = 90;
				Run.Steps.Add({FString(), FString(), RunsFor,
							   [Place, bStep]
							   {
								   if (bStep)
								   {
									   KeepTheFeet(*GRun);
								   }
								   StandThePlace(*GRun, Place, /*bFirst=*/false);
							   },
							   [bStep](const int32 Frame) { RunsToItsStill(*GRun, Frame, bStep, RunsFor - 2); }});
				Still(Name, bStep ? TEXT("run") : TEXT("run_arms"), /*bOfARun=*/true);
			}
			Moves(TEXT("stands with a sword"), 20, [Place]
				  {
					  StandThePlace(*GRun, Place, /*bFirst=*/false);
					  SlidersTurned(*GRun);
					  for (FFigure& Who : GRun->Row)
					  {
						  Hold(Who, TEXT("Weapon_Sword"), 95.0f);
					  }
				  });
			for (int32 Clip = 0; Clip < 3; ++Clip)
			{
				Moves(ShortName(OneHandedSwings[Clip]), FramesOf(OneHandedSwings[Clip]), [Clip]
					  {
						  GSliders.Sought = &GSliders.High;
						  GSliders.Clip = Clip;
						  for (const FFigure& Who : GRun->Row)
						  {
							  Play(Who, OneHandedSwings[Clip], /*bDeath=*/false);
						  }
					  });
			}
			Again(LongestSwing, /*bBothHands=*/false);
			Still(Name, TEXT("swing"));
			Moves(TEXT("stands with a greatsword"), 20, []
				  {
					  for (FFigure& Who : GRun->Row)
					  {
						  Hold(Who, TEXT("Weapon_Greatsword"), 150.0f);
					  }
				  });
			for (int32 Clip = 0; Clip < GSliders.BothHands.Num(); ++Clip)
			{
				const TCHAR* const Path = GSliders.BothHands[Clip];
				Moves(ShortName(Path), FramesOf(Path), [Clip, Path]
					  {
						  // THE STILL IS OF A GREATSWORD'S OWN ATTACK: that is what is in the hands.
						  GSliders.Sought = FString(Path).Contains(TEXT("Greatsword_")) ? &GSliders.Front : nullptr;
						  GSliders.Clip = Clip;
						  for (const FFigure& Who : GRun->Row)
						  {
							  Play(Who, Path, /*bDeath=*/false);
						  }
					  });
				// ONLY FROM HERE ON do both hands hold: the step before stood with the weapon, and its hands hung.
				Run.Steps.Last().Begin = [Inner = Run.Steps.Last().Begin, Path]
				{
					Inner();
					GSliders.Did.Last().bBothHands = true;
					GSliders.Did.Last().ClipFrames = FramesOf(Path) - 8;
					for (const FFigure& Who : GRun->Row)
					{
						if (Who.Body.IsValid())
						{
							CataclysmPlayerFigure::MovesWithBothHands(*Who.Body->GetMesh(), static_cast<float>(GSliders.Did.Last().ClipFrames) / FramesPerSecond);
						}
					}
				};
			}
			// THE TURNS THAT KEEP THE ARMS OUT OF THE BODY IN A BLOW, tried in the blows that went deepest: each is a line of the table
			// like the clip's own, and the left palm's line says whether the hands kept their places on the weapon.
			for (const TCHAR* const Path : GSliders.BothHands)
			{
				const FString Short = ShortName(Path);
				if (Short != TEXT("Hammer_Down") && Short != TEXT("Hammer_Round") && Short != TEXT("Greatsword_Rise_Planted"))
				{
					continue;
				}
				for (const float Turn : ForwardTried)
				{
					Moves(FString::Printf(TEXT("%s, arms %.0f forward"), *Short, Turn), FramesOf(Path), [Path, Turn]
						  {
							  GSliders.Sought = nullptr;
							  for (const FFigure& Who : GRun->Row)
							  {
								  USkeletalMeshComponent* const Mesh = Who.Body.IsValid() ? Who.Body->GetMesh() : nullptr;
								  if (UCataclysmPlayerHandsAnimInstance* const Hands = Mesh ? Cast<UCataclysmPlayerHandsAnimInstance>(Mesh->GetPostProcessInstance()) : nullptr)
								  {
									  Hands->ArmsTurned(0.0f, Turn);
								  }
								  Play(Who, Path, /*bDeath=*/false);
								  if (Mesh)
								  {
									  CataclysmPlayerFigure::MovesWithBothHands(*Mesh, static_cast<float>(FramesOf(Path) - 8) / FramesPerSecond);
								  }
							  }
						  });
					Run.Steps.Last().Begin = [Inner = Run.Steps.Last().Begin, Path]
					{
						Inner();
						GSliders.Did.Last().bBothHands = true;
						GSliders.Did.Last().ClipFrames = FramesOf(Path) - 8;
					};
				}
			}
			Run.Steps.Add({FString(), FString(), 1, [Place]
						   {
							   const USkeletalMeshComponent* const Mesh = GRun->Row.Num() == 2 && GRun->Row[1].Body.IsValid() ? GRun->Row[1].Body->GetMesh() : nullptr;
							   if (UCataclysmPlayerHandsAnimInstance* const Hands = Mesh ? Cast<UCataclysmPlayerHandsAnimInstance>(Mesh->GetPostProcessInstance()) : nullptr)
							   {
								   Hands->StandsAs(SliderPlaces[Place].bWoman, SliderPlaces[Place].Weight, SliderPlaces[Place].Muscle);
							   }
						   }});
			Again(LongestBoth, /*bBothHands=*/true);
			Still(Name, TEXT("both_hands"));
			Run.Steps.Add({FString(), FString(), 1, []
						   {
							   SlidersHeld(*GRun, false);
							   WriteTheSliderLines(*GRun);
						   }});
		}
		// WHAT THE MORPH TARGETS COST: six men as the game's camera sees them, five seconds each with both sliders at an end, with both in
		// the middle (no morph target is then drawn at all), and not seen. The first second of each is left out.
		Run.Steps.Add({FString(), FString(), 450,
					   []
					   {
						   Clear(*GRun);
						   for (int32 Place = 0; Place < BuildCount; ++Place)
						   {
							   FFigure& Who = GRun->Row.AddDefaulted_GetRef();
							   Who.Name = TEXT("Man");
							   Who.Body = Stand(*GRun->World, Grey, GRun->Floor + FVector(0.0, (Place - 2.5) * RowStepCm, 0.0), 180.0f);
							   if (Who.Body.IsValid())
							   {
								   DressAs(*Who.Body, /*bWoman=*/false, 1.0f, 1.0f);
							   }
						   }
						   LookAsTheGame(*GRun, GRun->Floor + FVector(0.0, 0.0, 90.0));
					   },
					   [](const int32 Frame)
					   {
						   for (const FFigure& Who : GRun->Row)
						   {
							   ACharacter* const Body = Who.Body.Get();
							   if (Body && Frame == 150)
							   {
								   DressAs(*Body, /*bWoman=*/false, 0.0f, 0.0f);
							   }
							   if (Body && Frame == 300)
							   {
								   Body->SetActorHiddenInGame(true);
							   }
						   }
						   const double Now = FPlatformTime::Seconds();
						   if (Frame % 150 >= 30)
						   {
							   GSliders.CardMs[Frame / 150] += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()) / 120.0;
							   GSliders.PictureMs[Frame / 150] += (Now - GSliders.Before) * 1000.0 / 120.0;
						   }
						   GSliders.Before = Now;
					   }});
	}

	void FinishTheSliders(FRun& Run)
	{
		TArray<FString> Lines = {TEXT("EVERY PLACE STANDS 180.5 cm TALL, the size it was made, beside the grey figure in the same picture of the same clip. All in cm."),
								 TEXT("A hand that holds is closed, and the left hand is brought to a weapon held with both: their lines say how near that came, inside each clip."),
								 TEXT("A body stands with the stance of its sex and weight, except in a blow. \"Arm in the body\" is a rough measure: lay a place beside the grey figure, and beside itself as the clip has it.")};
		Lines.Append(GSliders.Lines);
		Lines.Add(FString::Printf(TEXT("six men at the game's distance, the graphics card a picture: %.3f ms with weight and muscle at an end, %.3f ms with both in the middle, %.3f ms not seen: "
									   "the morph targets cost %.3f ms a person, a person without them %.3f ms"),
								  GSliders.CardMs[0], GSliders.CardMs[1], GSliders.CardMs[2], (GSliders.CardMs[0] - GSliders.CardMs[1]) / BuildCount,
								  (GSliders.CardMs[1] - GSliders.CardMs[2]) / BuildCount));
		Lines.Add(FString::Printf(TEXT("the same three, the whole picture by the clock: %.2f ms, %.2f ms, %.2f ms (the game ran as fast as it could; other programs ran beside it)"),
								  GSliders.PictureMs[0], GSliders.PictureMs[1], GSliders.PictureMs[2]));
		if (GSliders.CardMs[0] <= 0.0 || GSliders.CardMs[1] <= 0.0 || GSliders.CardMs[2] <= 0.0)
		{
			Lines.Add(TEXT("what the morph targets cost on the graphics card was NOT MEASURED: the card told no time"));
		}
		for (const FString& Line : Lines)
		{
			UE_LOG(LogCataclysm, Display, TEXT("PLAYER BODIES: %s"), *Line);
		}
		FFileHelper::SaveStringToFile(FString::Join(Lines, TEXT("\n")) + TEXT("\n"), *(Run.Folder / TEXT("sliders_measured.txt")));
		Quit(true, FString::Printf(TEXT("the sliders: %d places, %d lines in %s"), SliderPlaceCount, Lines.Num(), *(Run.Folder / TEXT("sliders_measured.txt"))));
	}

	/** The level as the film needs it: nobody but the bodies, the dungeon's light of 2026-12-23, and a camera of the film's own. */
	bool Begin(FRun& Run, UWorld& World)
	{
		APlayerController* const Controller = World.GetFirstPlayerController();
		APawn* const Player = Controller ? Controller->GetPawn() : nullptr;
		if (!Player)
		{
			return false;
		}
		Run.World = &World;
		FHitResult Hit;
		const FVector Stands = Player->GetActorLocation();
		Run.Floor = World.LineTraceSingleByChannel(Hit, Stands, Stands - FVector(0.0, 0.0, 2000.0), ECC_WorldStatic, FCollisionQueryParams(FName(TEXT("CataclysmPlayerBodies")), false, Player))
						? Hit.ImpactPoint
						: Stands - FVector(0.0, 0.0, 90.0);
		for (TActorIterator<APawn> Other(&World); Other; ++Other)
		{
			Other->SetActorHiddenInGame(true);
			if (*Other != Player)
			{
				Other->Destroy();
			}
		}
		for (TActorIterator<ADirectionalLight> Sun(&World); Sun; ++Sun)
		{
			Sun->SetActorRotation(FRotator(-45.0, 150.0, 0.0));
			Sun->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.93f, 0.84f));
			Sun->GetLightComponent()->SetIntensity(3.5355f);
		}
		for (TActorIterator<ASkyLight> Sky(&World); Sky; ++Sky)
		{
			Sky->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.78f, 0.58f));
			Sky->GetLightComponent()->SetIntensity(8.32f);
		}
		Run.Eye = World.SpawnActor<ACameraActor>();
		if (!Run.Eye.IsValid())
		{
			return false;
		}
		Run.Eye->GetCameraComponent()->bConstrainAspectRatio = false;
		Controller->SetViewTarget(Run.Eye.Get());
		Run.bSliders = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesSliders"));
		Run.bPeople = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesPeople"));
		Run.bLists = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesLists"));
		Run.bHairs = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesHairs"));
		Run.bButtons = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesButtons"));
		Run.bGear = FParse::Param(FCommandLine::Get(), TEXT("CataclysmPlayerBodiesGear"));
		if (Run.bGear)
		{
			TheGear(Run);
		}
		else if (Run.bButtons)
		{
			TheButtons(Run);
		}
		else if (Run.bHairs)
		{
			TheHairs(Run);
		}
		else if (Run.bLists)
		{
			TheLists(Run);
		}
		else if (Run.bPeople)
		{
			ThePeople(Run);
		}
		else if (Run.bSliders)
		{
			TheSliders(Run);
		}
		return true;
	}

	void Finish(FRun& Run)
	{
		if (Run.bPeople || Run.bLists || Run.bHairs || Run.bButtons || Run.bGear)
		{
			Quit(true, FString::Printf(TEXT("%s: %d steps, pictures in %s"),
									   Run.bGear ? TEXT("the people in gear") : Run.bButtons ? TEXT("the buttons' pictures") : Run.bHairs ? TEXT("the hairs") : Run.bLists ? TEXT("the lists") : TEXT("the people"), Run.Steps.Num(),
									   *Run.Folder));
			return;
		}
		// THE SLIDERS ARE WHAT IS LEFT: `Tick` begins no film that none of the flags asked for.
		FinishTheSliders(Run);
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (Run.Step == INDEX_NONE)
		{
			UWorld* World = nullptr;
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->HasBegunPlay())
				{
					World = Context.World();
				}
			}
			if (++Run.Waited > 9000)
			{
				Quit(false, TEXT("the level never began, or its shaders never finished"));
				return false;
			}
			if (!World || ShadersLeft() || Run.Waited < 90 || !Begin(Run, *World))
			{
				return true;
			}
			// A START WITHOUT ONE OF THE FLAGS THAT SAY WHAT TO FILM has no step: it says so and ends, and films nothing.
			if (Run.Steps.IsEmpty())
			{
				Quit(false, TEXT("it was not told what to film: it needs one of -CataclysmPlayerBodiesSliders, -CataclysmPlayerBodiesPeople, -CataclysmPlayerBodiesLists, "
								 "-CataclysmPlayerBodiesHairs and -CataclysmPlayerBodiesButtons beside its folder; tools/player_body_film.py"));
				return false;
			}
			Run.Step = 0;
			Run.Frame = 0;
			if (Run.Steps[0].Begin)
			{
				Run.Steps[0].Begin();
			}
		}
		if (!Run.World.IsValid())
		{
			Quit(false, TEXT("the level went away"));
			return false;
		}
		// A PICTURE TAKEN WHILE A MATERIAL IS STILL BEING COMPILED shows the engine's grey squares in its place: the step waits.
		if (ShadersLeft() && ++Run.Waited < 30000)
		{
			return true;
		}
		const FStep& Step = Run.Steps[Run.Step];
		if (Step.Each)
		{
			Step.Each(Run.Frame);
		}
		if (!Step.Film.IsEmpty())
		{
			FScreenshotRequest::RequestScreenshot(Run.Folder / Step.Film / FString::Printf(TEXT("%04d.png"), Run.Frame), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		// THE PICTURE IS TAKEN WHEN THE NEXT FRAME IS DRAWN: asked for at the step's last frame, it showed what the next step had set up.
		else if (!Step.Still.IsEmpty() && Run.Frame == Step.Frames - 4)
		{
			FScreenshotRequest::RequestScreenshot(Run.Folder / Step.Still + TEXT(".png"), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame >= Step.Frames)
		{
			Run.Frame = 0;
			if (++Run.Step >= Run.Steps.Num())
			{
				Finish(Run);
				return false;
			}
			if (Run.Steps[Run.Step].Begin)
			{
				Run.Steps[Run.Step].Begin();
			}
		}
		return true;
	}

	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlayerBodies="), GRun->Folder);
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (GRun->Folder.IsEmpty() || !FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs a folder for its pictures and -UserDir= naming a folder of its own; tools/player_body_film.py"));
			return;
		}
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmPlayerBodies"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(EDelayedRegisterRunPhase::PreObjectSystemReady, []
											  {
												  FString Named;
												  if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmPlayerBodies="), Named))
												  {
													  FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
												  }
											  });
}

#endif // !UE_BUILD_SHIPPING
