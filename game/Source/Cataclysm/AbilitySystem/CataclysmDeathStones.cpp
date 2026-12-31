// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathStones.h"

#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

const FName FCataclysmDeathStones::Tolls(TEXT("Tolls"));

namespace CataclysmDeathStonesFile
{
	using ESign = ECataclysmDeathSign;

	/** Half the side of the square Grave Return's grave is drawn in (`tools/death_ground_pictures.py`). */
	constexpr float GraveHalfCm = 135.0f;
	/** The slab's model is so long at a hundred hundredths (`CRACKS` in `tools/generate_death_signs.py`). */
	constexpr float SlabLongCm = 85.5f;

	FCataclysmModelPiece PieceOf(ESign Sign, float Seconds, int32 Which = 0)
	{
		FCataclysmModelPiece Piece;
		Piece.Model = FCataclysmDeathSigns::ModelOf(Sign, Which);
		Piece.Material = FCataclysmDeathSigns::MaterialOf(Sign);
		Piece.Seconds = Seconds;
		return Piece;
	}

	FVector LevelWay(const FVector& From, const FVector& To)
	{
		return (To - From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	}

	FVector OnTheFloor(const AActor& User, FVector At)
	{
		float FloorZ = 0.0f;
		if (CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ))
		{
			At.Z = FloorZ;
		}
		return At;
	}

	/**
	 * The player's own body once more, pale as a soul, on its back in the grave. THE GRAVE'S DEPTH IS A PICTURE and the floor above it is whole, so the body lies
	 * on the floor over the dark of it. WITHOUT `Pale` it lies there as it is.
	 */
	AActor* LaysTheBody(const ACharacter& Whose, const FVector& Floor, float FacingDegrees, UMaterialInterface* Pale)
	{
		/** The movement with which the player steps out of it, held where the arms are crossed. */
		constexpr const TCHAR* ArmsCrossed = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Wand_Step_Out.PM_Own_Wand_Step_Out");
		constexpr float CrossedAtSeconds = 0.14f;
		/** So that the back of the head and the heels are not in the floor. */
		constexpr double OverTheFloorCm = 13.0;
		UWorld* World = Whose.GetWorld();
		const USkeletalMeshComponent* Theirs = Whose.GetMesh();
		USkeletalMesh* Mesh = Theirs ? Theirs->GetSkeletalMeshAsset() : nullptr;
		if (!World || !Mesh)
		{
			return nullptr;
		}
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Parameters.ObjectFlags |= RF_Transient;
		AActor* Lies = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Parameters);
		if (!Lies)
		{
			return nullptr;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Lies);
		Lies->SetRootComponent(Root);
		Root->RegisterComponent();
		// ON ITS BACK, its head where the user looked, and its middle in the grave's middle.
		const FVector Head = FRotator(0.0, FacingDegrees, 0.0).Vector();
		const double High = FMath::Max(80.0, 2.0 * static_cast<double>(Whose.GetSimpleCollisionHalfHeight()));
		Lies->SetActorLocationAndRotation(Floor + FVector(0.0, 0.0, OverTheFloorCm) - Head * High * 0.5, FRotationMatrix::MakeFromXZ(FVector::UpVector, Head).ToQuat());

		// ITS FEET AT THE ROOT, turned to its actor's front as the player's own body is.
		const FTransform FeetAtTheRoot(Theirs->GetRelativeRotation(), FVector::ZeroVector, Theirs->GetRelativeScale3D());
		const FBoxSphereBounds Made = Mesh->GetImportedBounds();
		const float Tall = static_cast<float>(FMath::Max(1.0, 2.0 * Made.BoxExtent.Z));
		const auto Whole = [&Made, Tall, World](UMaterialInstanceDynamic& Paint)
		{
			// WHOLE, and not fading toward the legs as a soul does that hangs out of a body: the material counts from here.
			Paint.SetScalarParameterValue(TEXT("Bottom"), static_cast<float>(Made.Origin.Z - Made.BoxExtent.Z) - 2.0f * Tall);
			Paint.SetScalarParameterValue(TEXT("Tall"), Tall);
			Paint.SetScalarParameterValue(TEXT("World"), 0.0f);
			Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(World->GetTimeSeconds()));
		};
		USkeletalMeshComponent* Look = nullptr;
		if (CataclysmPlayerFigure::IsOurOwn(Whose, *Theirs))
		{
			// THE WHOLE PERSON LIES THERE: body, head, hair and what it wears, as it looks or each in the pale, the hair in the pale
			// left out, because the pale has no form for cards; a pale one without brows and lashes. Its body plays the pose, and the rest follows it.
			CataclysmPlayerFigure::FCopyAs As;
			As.Paint = Pale;
			As.PaintOnCards = Pale ? CataclysmPlayerFigure::ForCards(*Pale) : nullptr;
			As.bBrowsAndLashes = Pale == nullptr;
			As.bStill = false;
			const CataclysmPlayerFigure::FFigureCopy Copy = CataclysmPlayerFigure::CopyOf(*Lies, const_cast<USkeletalMeshComponent&>(*Theirs), As);
			Copy.ForEachPaint(Whole);
			Look = Copy.Body;
			if (Look)
			{
				Look->SetRelativeTransform(FeetAtTheRoot);
			}
		}
		else
		{
			Look = NewObject<USkeletalMeshComponent>(Lies);
			Look->SetupAttachment(Root);
			Look->SetRelativeTransform(FeetAtTheRoot);
			Look->SetSkeletalMeshAsset(Mesh);
			Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Look->SetCanEverAffectNavigation(false);
			Look->SetCastShadow(false);
			Look->RegisterComponent();
			UMaterialInstanceDynamic* Paint = Pale ? UMaterialInstanceDynamic::Create(Pale, Lies) : nullptr;
			if (Paint)
			{
				Whole(*Paint);
			}
			for (int32 Slot = 0; Slot < Look->GetNumMaterials(); ++Slot)
			{
				Look->SetMaterial(Slot, Paint ? static_cast<UMaterialInterface*>(Paint) : Theirs->GetMaterial(Slot));
			}
		}
		UAnimSequence* const Pose = Look ? FCataclysmSkillMovements::ClipAt(ArmsCrossed) : nullptr;
		if (Pose)
		{
			/** So slowly that it does not move while it lies there. */
			constexpr float Held = 0.0001f;
			UCataclysmCreatureAnimInstance::PlayOneShot(Look, Pose, Held, /*BlendInSeconds=*/0.0f, /*BlendOutSeconds=*/0.0f, CrossedAtSeconds);
		}
		return Lies;
	}
}

ACataclysmModelLook* FCataclysmDeathStones::BellBeside(const AActor& User, const FVector& At, const FVector& Toward, float ReachCm, float Seconds)
{
	using namespace CataclysmDeathStonesFile;
	/** At this reach it is as tall as a man; a wider swing has a larger one, up to a third more. */
	constexpr float TallAsAManAtCm = 450.0f;
	FCataclysmModelPiece Bell = PieceOf(ESign::Toll, Seconds);
	Bell.Stands = FTransform(LevelWay(At, Toward).ToOrientationQuat(), At);
	Bell.OverTheFloorCm = 0.0f;
	Bell.LengthCm = ReachCm;
	Bell.SizeCm = 100.0f * FMath::Clamp(ReachCm / TallAsAManAtCm, 0.5f, 1.3f);
	Bell.bCastsShadow = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Bell, 1));
}

void FCataclysmDeathStones::Toll(ACataclysmModelLook& Bell)
{
	if (const UWorld* World = Bell.GetWorld())
	{
		Bell.Paint(Tolls, FLinearColor(static_cast<float>(World->GetTimeSeconds()), 0.0f, 0.0f));
	}
}

ACataclysmModelLook* FCataclysmDeathStones::StoneAt(const AActor& User, const FVector& At, const FVector& Middle, float SizePercent, int32 Which, float Seconds)
{
	using namespace CataclysmDeathStonesFile;
	const FVector In = LevelWay(At, Middle);
	// THE GROUND HAS GIVEN WAY UNDER EACH in another direction.
	const FQuat Leans(In.RotateAngleAxis(FMath::FRandRange(0.0, 360.0), FVector::UpVector), FMath::DegreesToRadians(FMath::FRandRange(5.0, 15.0)));
	FCataclysmModelPiece Stone = PieceOf(ESign::Stone, Seconds, FMath::Clamp(Which, 0, 2));
	Stone.Stands = FTransform(Leans * FQuat(FVector::UpVector, FMath::DegreesToRadians(FMath::FRandRange(-24.0, 24.0))) * In.ToOrientationQuat(), At);
	Stone.OverTheFloorCm = -4.0f;
	Stone.LengthCm = 1.1f * SizePercent;
	Stone.SizeCm = SizePercent;
	Stone.bCastsShadow = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Stone, 1));
}

ACataclysmModelLook* FCataclysmDeathStones::SkullOn(const AActor& User, const FVector& At, const FVector& Toward, float Seconds)
{
	using namespace CataclysmDeathStonesFile;
	FCataclysmModelPiece Piece = PieceOf(ESign::Skull, Seconds);
	// ITS HEAD BACK, as one that sings.
	Piece.Stands = FTransform(LevelWay(At, Toward).ToOrientationQuat() * FQuat(FRotator(24.0, 0.0, 0.0)), At);
	Piece.LengthCm = 40.0f;
	Piece.SizeCm = 150.0f;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1));
}

ACataclysmModelLook* FCataclysmDeathStones::SlabOver(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, float BreaksAfterSeconds)
{
	using namespace CataclysmDeathStonesFile;
	FCataclysmModelPiece Slab = PieceOf(ESign::Slab, 0.0f);
	Slab.Stands = FTransform(LevelWay(At, Toward).ToOrientationQuat(), At);
	Slab.OverTheFloorCm = 0.0f;
	Slab.LengthCm = BreaksAfterSeconds;
	Slab.SizeCm = 100.0f * LongCm / SlabLongCm;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Slab, 1));
}

ACataclysmModelLook* FCataclysmDeathStones::SlabBreaks(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, bool bFromBelow, float Seconds)
{
	using namespace CataclysmDeathStonesFile;
	FCataclysmModelPiece Pieces = PieceOf(ESign::SlabBroken, Seconds);
	Pieces.Stands = FTransform(LevelWay(At, Toward).ToOrientationQuat(), At);
	Pieces.OverTheFloorCm = 0.0f;
	// HOW FAST OUTWARD AND HOW FAST UPWARD, in centimetres a second: under a weight it only cracks.
	Pieces.LengthCm = bFromBelow ? 260.0f : 90.0f;
	Pieces.SizeCm = 100.0f * LongCm / SlabLongCm;
	Pieces.Bend = bFromBelow ? 430.0f : 120.0f;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Pieces, 1));
}

int32 FCataclysmDeathStones::RidgeModelOf(int32 Piece)
{
	return Piece % RidgeSkullEach == 2 ? 1 : 0;
}

bool FCataclysmDeathStones::RidgeLiesTurned(int32 Piece)
{
	// NO EVEN TURN AND TURN ABOUT, which would be seen as a pattern. Two of the four skulls are among them.
	constexpr uint32 Turned = 0b101101001010011001010110;
	return (Turned >> (Piece % RidgePieces)) & 1u;
}

ACataclysmModelLook* FCataclysmDeathStones::RidgeRolls(const AActor& User, const FVector& At, float ReachCm, float HighCm, float OverSeconds)
{
	using namespace CataclysmDeathStonesFile;
	/** It sinks once it is there. */
	constexpr float SinksSeconds = 0.35f;
	const FVector Floor = OnTheFloor(User, At);
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(RidgePieces);
	for (int32 Index = 0; Index < RidgePieces; ++Index)
	{
		FCataclysmModelPiece& Piece = Pieces.Add_GetRef(PieceOf(ESign::Ridge, OverSeconds + SinksSeconds, RidgeModelOf(Index)));
		Piece.Own = static_cast<float>(Index) / static_cast<float>(RidgePieces);
		Piece.Stands = FTransform(FRotator(0.0, 360.0 * Index / RidgePieces, 0.0), Floor);
		Piece.LengthCm = ReachCm;
		// BELOW NOUGHT FOR ONE THAT LIES THE OTHER WAY ROUND: the material pushes every piece outward along its own X, so the place may not be turned.
		Piece.SizeCm = RidgeLiesTurned(Index) ? -HighCm : HighCm;
		Piece.Bend = OverSeconds;
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathStones::Face(const AActor& User, const FVector& At, const FVector& Toward, float LongCm, ECataclysmShadeDoes Does, float Seconds,
												 const FCataclysmModelHold& Holds, int32 HalfTorn)
{
	using namespace CataclysmDeathStonesFile;
	FCataclysmModelPiece Starved = PieceOf(ESign::Shade, Seconds);
	const FVector Way = (Toward - At).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	Starved.Stands = FTransform(Way.ToOrientationQuat(), At);
	Starved.LengthCm = LongCm;
	Starved.SizeCm = static_cast<float>(FMath::Clamp(HalfTorn, -1, 2));
	Starved.Bend = static_cast<float>(Does);
	return ACataclysmModelLook::Show(User, MakeArrayView(&Starved, 1), Holds);
}

void FCataclysmDeathStones::EmptyBodyOf(const ACharacter& Whose, const FVector& At, float FacingDegrees, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathStonesFile;
	const TWeakObjectPtr<AActor> Lies = LaysTheBody(Whose, OnTheFloor(Whose, At), FacingDegrees, /*Pale=*/nullptr);
	Shown.AtTheEnd([Lies]
	{
		// THE USER STANDS UP IN IT, so it is gone in the same moment.
		if (Lies.IsValid())
		{
			Lies->Destroy();
		}
	});
}

void FCataclysmDeathStones::GraveOf(const AActor& Marks, const ACharacter* Whose, const FVector& At, float FacingDegrees, ACataclysmDeathShown& Shown)
{
	using namespace CataclysmDeathStonesFile;
	const FVector Floor = OnTheFloor(Marks, At);
	const TWeakObjectPtr<ACataclysmGroundLook> Grave =
		ACataclysmGroundLook::Open(const_cast<AActor&>(Marks), FName(TEXT("Death_Wand_Movement")), Floor, GraveHalfCm, FName(TEXT("Death")), FacingDegrees);
	/** Where its picture has its edge, and half a hand more (`one_grave` in `tools/death_ground_pictures.py`). */
	constexpr float RimLongCm = 246.0f;
	constexpr float RimWideCm = 100.0f;
	Shown.Add(FCataclysmDeathGraves::BrokenRim(Marks, Floor, Floor + FRotator(0.0, FacingDegrees, 0.0).Vector(), RimLongCm, RimWideCm, 0.0f));
	UMaterialInterface* Pale = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::SoulMaterial);
	const TWeakObjectPtr<AActor> Shade = Whose && Pale ? LaysTheBody(*Whose, Floor, FacingDegrees, Pale) : nullptr;
	Shown.AtTheEnd([Grave, Shade]
	{
		if (Grave.IsValid())
		{
			Grave->Close();
		}
		if (AActor* Lies = Shade.Get())
		{
			// IT SNAPS AWAY, as every soul does.
			// EVERY MESH OF IT: a figure of the player's own lies there as a body, a head, hair and what it wore, each in the pale.
			TInlineComponentArray<USkeletalMeshComponent*> Looks(Lies);
			for (const USkeletalMeshComponent* const Look : Looks)
			{
				for (int32 Slot = 0; Lies->GetWorld() && Slot < Look->GetNumMaterials(); ++Slot)
				{
					if (UMaterialInstanceDynamic* const Paint = Cast<UMaterialInstanceDynamic>(Look->GetMaterial(Slot)))
					{
						Paint->SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(Lies->GetWorld()->GetTimeSeconds()));
					}
				}
			}
			Lies->SetLifeSpan(FCataclysmDeathSigns::SoulGoesSeconds);
		}
	});
}
