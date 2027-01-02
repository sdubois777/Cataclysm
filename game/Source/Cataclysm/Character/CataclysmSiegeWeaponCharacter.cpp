// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Character/CataclysmSiegeMotion.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmGroundSolid.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmSiegeEffects.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"

TArray<FCataclysmFieldPieceStop> FCataclysmSiegeBody::StopsOfAWreck(const FCataclysmFieldPieceRow& Whole, const FCataclysmFieldPieceRow& Broken)
{
	// WHERE BOTH STAND, and so nowhere one could stand before: the wreck comes up under the feet of whoever broke it. Narrower than that
	// is a splinter.
	constexpr double LeastHalfCm = 15.0;
	TArray<FCataclysmFieldPieceStop> Kept;
	for (const FCataclysmFieldPieceStop& Was : Whole.Stops)
	{
		for (const FCataclysmFieldPieceStop& Lies : Broken.Stops)
		{
			const FVector2D Low = FVector2D::Max(Was.Middle - Was.Half, Lies.Middle - Lies.Half);
			const FVector2D High = FVector2D::Min(Was.Middle + Was.Half, Lies.Middle + Lies.Half);
			const FVector2D Half = (High - Low) * 0.5;
			if (Half.X >= LeastHalfCm && Half.Y >= LeastHalfCm)
			{
				FCataclysmFieldPieceStop& One = Kept.Add_GetRef(Was);
				One.Middle = (High + Low) * 0.5;
				One.Half = Half;
			}
		}
	}
	return Kept;
}

bool FCataclysmSiegeBody::PutOn(AActor& Owner, const TCHAR* Piece, float FloorZ, const TCHAR* WasThere)
{
	const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(Piece);
	const FCataclysmFieldPieceRow* const Before = WasThere ? CataclysmFieldPieces::Find(WasThere) : nullptr;
	USceneComponent* const Root = Owner.GetRootComponent();
	if (!Row || !Root)
	{
		return false;
	}
	Model = NewObject<UStaticMeshComponent>(&Owner);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetCanEverAffectNavigation(false);
	Model->SetStaticMesh(CataclysmFieldPieces::ModelOf(*Row));
	Model->SetupAttachment(Root);
	Model->SetRelativeLocation(FVector(0.0, 0.0, FloorZ));
	Owner.AddInstanceComponent(Model);
	Model->RegisterComponent();
	for (const FCataclysmFieldPieceStop& Stop : Before ? StopsOfAWreck(*Before, *Row) : TArray<FCataclysmFieldPieceStop>(Row->Stops))
	{
		// NO HIGHER THAN WHAT STOPS A BODY ELSEWHERE ON THE FIELD: a shot, a leap and the camera pass over it.
		UBoxComponent* const Block = NewObject<UBoxComponent>(&Owner);
		const double High = FCataclysmGroundSolid::LowStopsAreCm;
		Block->InitBoxExtent(FVector(Stop.Half.X, Stop.Half.Y, 0.5 * High));
		Block->SetCollisionProfileName(ACataclysmOpenGround::EdgeProfile);
		Block->SetCanEverAffectNavigation(true);
		Block->SetupAttachment(Root);
		Block->SetRelativeLocationAndRotation(FVector(Stop.Middle.X, Stop.Middle.Y, FloorZ + 0.5 * High), FRotator(0.0, Stop.YawDegrees, 0.0));
		Owner.AddInstanceComponent(Block);
		Block->RegisterComponent();
		Blocks.Add(Block);
	}
	return true;
}

UStaticMeshComponent* FCataclysmSiegeBody::Hang(AActor& Owner, const TCHAR* Part, const FVector& Where)
{
	// A FLOOR IS BEING BUILT or a weapon bursts: both are asked for long before, and nothing waits for it twice.
	UStaticMesh* const Mesh = FCataclysmReadyAssets::Get<UStaticMesh>(*FCataclysmSiegeEffects::Model(Part));
	if (!Mesh || !Owner.GetRootComponent())
	{
		return nullptr;
	}
	UStaticMeshComponent* const Made = NewObject<UStaticMeshComponent>(&Owner);
	Made->SetMobility(EComponentMobility::Movable);
	Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Made->SetCanEverAffectNavigation(false);
	Made->SetStaticMesh(Mesh);
	Made->SetupAttachment(Owner.GetRootComponent());
	Made->SetRelativeLocation(Where);
	Owner.AddInstanceComponent(Made);
	Made->RegisterComponent();
	return Made;
}

const FName FCataclysmSiegeBody::TargetTag(TEXT("SiegeTarget"));

void FCataclysmSiegeBody::BeATarget(AActor& Owner, double PieceHighCm)
{
	// AS HIGH AS THE PIECE and not as its blocks, so that the cursor finds it above them: of a bombard no air over it, of a tall one not all.
	// NOTHING IS STOPPED by these.
	const double High = FMath::Min(PieceHighCm, TargetsAtMostHighCm);
	for (const UBoxComponent* const Block : Blocks)
	{
		UBoxComponent* const Target = NewObject<UBoxComponent>(&Owner);
		const FVector Half = Block->GetUnscaledBoxExtent();
		Target->InitBoxExtent(FVector(Half.X, Half.Y, 0.5 * High));
		Target->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Target->SetCollisionObjectType(ECC_Pawn);
		Target->SetCollisionResponseToAllChannels(ECR_Ignore);
		Target->SetCanEverAffectNavigation(false);
		Target->ComponentTags.Add(TargetTag);
		Target->SetupAttachment(Owner.GetRootComponent());
		Target->SetRelativeLocationAndRotation(Block->GetRelativeLocation() + FVector(0.0, 0.0, 0.5 * High - Half.Z), Block->GetRelativeRotation());
		Owner.AddInstanceComponent(Target);
		Target->RegisterComponent();
		Targets.Add(Target);
	}
}

void FCataclysmSiegeBody::TellTheNavigation(bool bNow)
{
	for (UBoxComponent* const Block : Blocks)
	{
		Block->SetCanEverAffectNavigation(bNow);
	}
}

ACataclysmSiegeWeaponCharacter* ACataclysmSiegeWeaponCharacter::Raise(UWorld* World, ECataclysmSiegeWeapon Kind, const FVector& Where)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmSiegeWeaponCharacter* const Made = World->SpawnActor<ACataclysmSiegeWeaponCharacter>(StaticClass(), Where, FRotator(0.0, StandsTurned(Kind), 0.0), Spawn);
	if (Made)
	{
		Made->Become(Kind);
		Made->SetActorLocation(Where + FVector(0.0, 0.0, Made->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics);
	}
	return Made;
}

void ACataclysmSiegeWeaponCharacter::Become(ECataclysmSiegeWeapon NewKind)
{
	Weapon = NewKind;
	const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(FCataclysmSiege::PieceName(Weapon));
	UCapsuleComponent* const Capsule = GetCapsuleComponent();
	const float Radius = Weapon == ECataclysmSiegeWeapon::Bombard ? 92.0f : 130.0f;
	Capsule->SetCapsuleSize(Radius, FMath::Max(Radius, Row ? 0.5f * static_cast<float>(Row->High.Z) : 0.0f));
	// NO WIDER THAN THE THING ITSELF. Its blocks stop bodies, and boxes as long as it is are what one aims at.
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Capsule->SetCanEverAffectNavigation(false);
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}
	Stands.PutOn(*this, FCataclysmSiege::PieceName(Weapon), -Capsule->GetUnscaledCapsuleHalfHeight());
	Stands.BeATarget(*this, Row ? Row->High.Z : FCataclysmSiegeBody::TargetsAtMostHighCm);
	TakeApart();
	// AS `SetRarityStep` DOES LATER TOO. Everything on it is placed in the field's own measure and shrinks with it.
	SetActorScale3D(FVector(FCataclysmSiege::DrawnAt(Weapon)));
}

void ACataclysmSiegeWeaponCharacter::TakeApart()
{
	using Pose = FCataclysmSiegePose;
	FCataclysmSiegeEffects::LoadAhead(Weapon, /*bWait=*/true);
	const TCHAR* const Still = Weapon == ECataclysmSiegeWeapon::Bombard ? TEXT("bombard_gun") : Weapon == ECataclysmSiegeWeapon::Catapult ? TEXT("catapult_frame") : TEXT("trebuchet_frame");
	UStaticMesh* const Frame = FCataclysmReadyAssets::Get<UStaticMesh>(*FCataclysmSiegeEffects::Model(Still));
	if (!Frame || !Stands.Model)
	{
		return;
	}
	const auto Put = [this](const TCHAR* Part, const FVector& Where)
	{
		return FCataclysmSiegeBody::Hang(*this, Part, Where - FVector(0.0, 0.0, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	};
	switch (Weapon)
	{
	case ECataclysmSiegeWeapon::Bombard:
		Wall = Put(TEXT("bombard_wall"), Pose::WallFoot);
		break;
	case ECataclysmSiegeWeapon::Catapult:
		Arm = Put(TEXT("catapult_arm"), Pose::CatapultAxle);
		Hook = Put(TEXT("catapult_hook"), FVector::ZeroVector);
		// THE THREE STONES OF ITS SHOT lie in the bowl, where the field's model has one large one.
		for (int32 Stone = 0; Stone < 3; ++Stone)
		{
			if (UStaticMeshComponent* const One = Put(TEXT("siege_stone"), FVector::ZeroVector))
			{
				Load.Add(One);
			}
		}
		break;
	default:
		Arm = Put(TEXT("trebuchet_arm"), Pose::TrebuchetAxle);
		Weight = Put(TEXT("trebuchet_weight"), Pose::TrebuchetHangs);
		Cord = Put(TEXT("siege_cord"), Pose::TrebuchetTip);
		if (UStaticMeshComponent* const One = Put(TEXT("siege_bale"), FVector::ZeroVector))
		{
			Load.Add(One);
		}
		break;
	}
	if (IsOfParts())
	{
		Stands.Model->SetStaticMesh(Frame);
	}
	Show(Pose::OverAfterSeconds);
}

void ACataclysmSiegeWeaponCharacter::FireIn(float Seconds)
{
	SinceItLeft = -Seconds;
	if (Weapon == ECataclysmSiegeWeapon::Trebuchet && !Load.IsEmpty())
	{
		// SET ALIGHT before the arm takes it up. In the air the shot has a fire of its own.
		Alight = FCataclysmSiegeEffects::Play(*this, Weapon, ECataclysmSiegeMoment::Flight, Load[0]->GetComponentLocation(), 0.0, FootOnTheFloor().Z, 1.0, Load[0]);
		if (Alight)
		{
			Alight->SetUsingAbsoluteRotation(true);
		}
	}
}

void ACataclysmSiegeWeaponCharacter::Show(float SinceTheShotLeft)
{
	using Pose = FCataclysmSiegePose;
	const Pose Now = Pose::At(Weapon, SinceTheShotLeft);
	const FVector Foot(0.0, 0.0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
	if (Stands.Model)
	{
		Stands.Model->SetRelativeLocationAndRotation(Foot - FVector(Now.KickCm, 0.0, 0.0), FRotator(Now.KickPitch, 0.0, 0.0));
	}
	if (Wall)
	{
		Wall->SetRelativeLocationAndRotation(Foot + Pose::WallFoot - FVector(Now.WallCm, 0.0, 0.0), FRotator(Now.WallPitch, 0.0, 0.0));
	}
	if (Hook)
	{
		Hook->SetVisibility(Now.bHooked);
	}
	const bool bCatapult = Weapon == ECataclysmSiegeWeapon::Catapult;
	if (Arm)
	{
		Arm->SetRelativeRotation(FRotator(Now.ArmPitch, 0.0, 0.0));
	}
	if (Weight)
	{
		Weight->SetRelativeLocationAndRotation(Foot + Pose::Turned(Pose::TrebuchetAxle, Now.ArmPitch, Pose::TrebuchetHangs), FRotator(Now.WeightPitch, 0.0, 0.0));
	}
	const FVector Tip = Foot + Pose::Turned(Pose::TrebuchetAxle, Now.ArmPitch, Pose::TrebuchetTip);
	const FRotator Sling(Now.SlingPitch, 0.0, 0.0);
	if (Cord)
	{
		Cord->SetRelativeLocationAndRotation(Tip, Sling);
		Cord->SetRelativeScale3D(FVector(0.01 * Pose::SlingCm, 1.0, 1.0));
	}
	for (int32 Number = 0; Number < Load.Num(); ++Number)
	{
		Load[Number]->SetVisibility(Now.bLoaded);
		if (bCatapult)
		{
			const double Round = FMath::DegreesToRadians(120.0 * Number + 30.0);
			const FVector Lies = Pose::CatapultStone + FVector(15.0 * FMath::Cos(Round), 15.0 * FMath::Sin(Round), 0.0);
			Load[Number]->SetRelativeLocationAndRotation(Foot + Pose::Turned(Pose::CatapultAxle, Now.ArmPitch, Lies), FRotator(Now.ArmPitch, 77.0 * Number, 0.0));
			Load[Number]->SetRelativeScale3D(FVector(FCataclysmSiegeEffects::StoneInTheBowl));
		}
		else
		{
			Load[Number]->SetRelativeLocationAndRotation(Tip + Sling.RotateVector(FVector(Pose::SlingCm, 0.0, 0.0)), Sling);
		}
	}
}

namespace
{
	/** How far `At` is from a block about the origin, nought inside it. */
	double SiegeWeaponFromABlock(const FVector2D& At, const FVector2D& Half)
	{
		const FVector2D Off = At.GetAbs() - Half;
		return FVector2D(FMath::Max(Off.X, 0.0), FMath::Max(Off.Y, 0.0)).Size();
	}

	/** The same of a line from `A` to `B`. */
	double SiegeWeaponLineFromABlock(const FVector2D& A, const FVector2D& B, const FVector2D& Half)
	{
		// WHICH PART OF IT is between the block's sides, first along X and then along Y too. Any that is left lies in the block.
		double In = 0.0;
		double Out = 1.0;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			const double Long = B[Axis] - A[Axis];
			if (FMath::IsNearlyZero(Long))
			{
				Out = FMath::Abs(A[Axis]) <= Half[Axis] ? Out : -1.0;
				continue;
			}
			const double One = (-Half[Axis] - A[Axis]) / Long;
			const double Other = (Half[Axis] - A[Axis]) / Long;
			In = FMath::Max(In, FMath::Min(One, Other));
			Out = FMath::Min(Out, FMath::Max(One, Other));
		}
		if (In <= Out)
		{
			return 0.0;
		}
		// OUTSIDE IT the nearest is an end of the line or a corner of the block.
		double Least = FMath::Min(SiegeWeaponFromABlock(A, Half), SiegeWeaponFromABlock(B, Half));
		for (const FVector2D& Side : {FVector2D(1.0, 1.0), FVector2D(1.0, -1.0), FVector2D(-1.0, 1.0), FVector2D(-1.0, -1.0)})
		{
			Least = FMath::Min(Least, static_cast<double>(FMath::PointDistToSegment(FVector(Half * Side, 0.0), FVector(A, 0.0), FVector(B, 0.0))));
		}
		return Least;
	}
}

FVector ACataclysmSiegeWeaponCharacter::FootOnTheFloor() const
{
	return GetActorLocation() - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

float ACataclysmSiegeWeaponCharacter::EdgeTowardCm(const FVector& From) const
{
	const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(FCataclysmSiege::PieceName(Weapon));
	if (!Row)
	{
		return 0.0f;
	}
	const double Size = FCataclysmSiege::DrawnAt(Weapon);
	const FVector There = GetActorRotation().UnrotateVector(From - GetActorLocation()) / Size;
	const FVector2D At(There.X, There.Y);
	double Gap = TNumericLimits<double>::Max();
	for (const FCataclysmFieldPieceStop& Stop : Row->Stops)
	{
		Gap = FMath::Min(Gap, SiegeWeaponFromABlock((At - Stop.Middle).GetRotated(-Stop.YawDegrees), Stop.Half));
	}
	return static_cast<float>(FMath::Max(0.0, At.Size() - Gap) * Size);
}

bool ACataclysmSiegeWeaponCharacter::IsTouchedByALine(const FVector& Start, const FVector& End, float HalfWidthCm) const
{
	const FCataclysmFieldPieceRow* const Row = CataclysmFieldPieces::Find(FCataclysmSiege::PieceName(Weapon));
	if (!Row || HalfWidthCm <= 0.0f)
	{
		return false;
	}
	const double Size = FCataclysmSiege::DrawnAt(Weapon);
	const FVector From = GetActorRotation().UnrotateVector(Start - GetActorLocation()) / Size;
	const FVector To = GetActorRotation().UnrotateVector(End - GetActorLocation()) / Size;
	for (const FCataclysmFieldPieceStop& Stop : Row->Stops)
	{
		const FVector2D A = (FVector2D(From.X, From.Y) - Stop.Middle).GetRotated(-Stop.YawDegrees);
		const FVector2D B = (FVector2D(To.X, To.Y) - Stop.Middle).GetRotated(-Stop.YawDegrees);
		if (SiegeWeaponLineFromABlock(A, B, Stop.Half) * Size <= HalfWidthCm)
		{
			return true;
		}
	}
	return false;
}

FVector ACataclysmSiegeWeaponCharacter::GroundBefore(const FVector& From) const
{
	const FVector Middle = GetActorLocation();
	const double Far = FVector::Dist2D(From, Middle);
	const double Goal = EdgeTowardCm(From) + BeforeItsEdgeCm;
	return Far <= Goal || Far < 1.0 ? From : FVector(Middle.X, Middle.Y, From.Z) + FVector(From.X - Middle.X, From.Y - Middle.Y, 0.0) * (Goal / Far);
}

FVector ACataclysmSiegeWeaponCharacter::Mouth() const
{
	// IT LOOKS TOWARD +X, the city, while it is not turned, as its model on an ordinary field does.
	return FootOnTheFloor() + GetActorRotation().RotateVector(FCataclysmSiegePose::Leaves(Weapon) * FCataclysmSiege::DrawnAt(Weapon));
}

float ACataclysmSiegeWeaponCharacter::StillToTurn(const FVector& Where) const
{
	const FVector To = Where - GetActorLocation();
	return static_cast<float>(FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) - GetActorRotation().Yaw));
}

void ACataclysmSiegeWeaponCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (SinceItLeft < FCataclysmSiegePose::OverAfterSeconds)
	{
		SinceItLeft += DeltaSeconds;
		Show(SinceItLeft);
		if (Alight)
		{
			FCataclysmSiegeEffects::TellItsHeight(*Alight, Load[0]->GetComponentLocation().Z - FootOnTheFloor().Z);
			if (SinceItLeft >= 0.0f)
			{
				Alight->Deactivate();
				Alight = nullptr;
			}
		}
	}
	const AActor* const Whom = Followed.Get();
	// IT STANDS STILL while its shot leaves it.
	const bool bFires = SinceItLeft > -0.2f && SinceItLeft < 0.6f;
	const float Left = Whom && !bFires && Turns(Weapon) && !UCataclysmSkillEffects::IsDead(this) ? StillToTurn(Whom->GetActorLocation()) : 0.0f;
	const bool bTurns = FMath::Abs(Left) > (bTurning ? 1.0f : FollowsFromDegrees);
	if (bTurns != bTurning)
	{
		bTurning = bTurns;
		Stands.TellTheNavigation(!bTurning);
	}
	if (bTurning)
	{
		const float Most = TurnsDegreesASecond * DeltaSeconds;
		SetActorRotation(FRotator(0.0, GetActorRotation().Yaw + FMath::Clamp(Left, -Most, Most), 0.0));
	}
}

void ACataclysmSiegeWeaponCharacter::HandleDeath()
{
	const bool bWasDead = UCataclysmSkillEffects::IsDead(this);
	const FVector Foot = FootOnTheFloor();
	const float Yaw = static_cast<float>(GetActorRotation().Yaw);
	Super::HandleDeath();
	if (bWasDead || !UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}
	SetActorHiddenInGame(true);
	if (Alight)
	{
		Alight->DeactivateImmediate();
		Alight = nullptr;
	}
	for (UBoxComponent* const Block : Stands.Blocks)
	{
		Block->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	for (UBoxComponent* const Target : Stands.Targets)
	{
		Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Stands.TellTheNavigation(false);
	ACataclysmSiegeWreck::Leave(GetWorld(), Weapon, Foot, Yaw, /*bBursts=*/true);
}

ACataclysmSiegeWreck::ACataclysmSiegeWreck()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ACataclysmSiegeWreck* ACataclysmSiegeWreck::Leave(UWorld* World, ECataclysmSiegeWeapon Kind, const FVector& OnTheFloor, float YawDegrees, bool bBursts)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmSiegeWreck* const Made = World->SpawnActor<ACataclysmSiegeWreck>(StaticClass(), OnTheFloor, FRotator(0.0, YawDegrees, 0.0), Spawn);
	if (Made)
	{
		Made->Weapon = Kind;
		Made->SetActorScale3D(FVector(FCataclysmSiege::DrawnAt(Kind)));
		Made->Lies.PutOn(*Made, *(FString(FCataclysmSiege::PieceName(Kind)) + TEXT("_broken")), 0.0f, FCataclysmSiege::PieceName(Kind));
		Made->Flying = WhatFlies(Kind, FMath::RoundToInt32(OnTheFloor.X + 7.0 * OnTheFloor.Y));
		for (const FThrown& One : Made->Flying)
		{
			UStaticMeshComponent* const Piece = FCataclysmSiegeBody::Hang(*Made, One.Part, One.From);
			if (Piece)
			{
				Piece->SetRelativeScale3D(FVector(One.Scale));
			}
			Made->Pieces.Add(Piece);
		}
		Made->Show(bBursts ? 0.0f : 10.0f);
		if (bBursts)
		{
			FCataclysmSiegeEffects::Play(*Made, Kind, ECataclysmSiegeMoment::Bursts, OnTheFloor, YawDegrees, OnTheFloor.Z, Kind == ECataclysmSiegeWeapon::Trebuchet ? 1.25 : 1.0);
			Made->SetActorTickEnabled(true);
		}
	}
	return Made;
}

TArray<ACataclysmSiegeWreck::FThrown> ACataclysmSiegeWreck::WhatFlies(ECataclysmSiegeWeapon Kind, int32 Seed)
{
	struct FMany
	{
		const TCHAR* Part;
		int32 Count;
		double LiesCm;
	};
	static const FMany Gun[] = {{TEXT("siege_beam"), 3, 14.0}, {TEXT("siege_spar"), 3, 9.0}, {TEXT("siege_hoop"), 2, 7.0}};
	static const FMany Thrower[] = {{TEXT("siege_beam"), 3, 14.0}, {TEXT("siege_spar"), 3, 9.0}, {TEXT("siege_wheel"), 2, 9.0}, {TEXT("siege_stone"), 2, 12.0}};
	static const FMany Great[] = {{TEXT("siege_beam"), 6, 16.0}, {TEXT("siege_spar"), 4, 9.0}, {TEXT("siege_stone"), 3, 12.0}};
	const TConstArrayView<FMany> Of = Kind == ECataclysmSiegeWeapon::Bombard ? MakeArrayView(Gun) : Kind == ECataclysmSiegeWeapon::Catapult ? MakeArrayView(Thrower) : MakeArrayView(Great);
	// TO BOTH SIDES, where its pit has room, and never as far as the bank.
	const double Side = Kind == ECataclysmSiegeWeapon::Bombard ? 110.0 : Kind == ECataclysmSiegeWeapon::Catapult ? 160.0 : 190.0;
	const double Long = Kind == ECataclysmSiegeWeapon::Trebuchet ? 380.0 : 260.0;
	const FRandomStream Luck(Seed);
	TArray<FThrown> Out;
	for (const FMany& One : Of)
	{
		for (int32 Number = 0; Number < One.Count; ++Number)
		{
			FThrown& Made = Out.AddDefaulted_GetRef();
			const double To = Out.Num() % 2 == 0 ? 1.0 : -1.0;
			Made.Part = One.Part;
			Made.From = FVector(Luck.FRandRange(-0.5, 0.5) * Long, To * Luck.FRandRange(20.0, 70.0), Luck.FRandRange(60.0, Kind == ECataclysmSiegeWeapon::Trebuchet ? 330.0 : 150.0));
			Made.To = FVector(FMath::Clamp(Made.From.X * 1.5 + Luck.FRandRange(-60.0, 60.0), -Long, Long), To * (Side + Luck.FRandRange(0.0, 170.0)), One.LiesCm);
			Made.Yaw = Luck.FRandRange(-180.0, 180.0);
			Made.Scale = Luck.FRandRange(0.8, Kind == ECataclysmSiegeWeapon::Trebuchet ? 1.3 : 1.05);
			Made.To.Z *= Made.Scale;
			Made.Seconds = static_cast<float>(Luck.FRandRange(0.55, 0.95));
			Made.Turns = Luck.RandRange(1, 2);
		}
	}
	return Out;
}

void ACataclysmSiegeWreck::Show(float Since)
{
	for (int32 Number = 0; Number < Flying.Num(); ++Number)
	{
		const FThrown& One = Flying[Number];
		UStaticMeshComponent* const Piece = Pieces.IsValidIndex(Number) ? Pieces[Number].Get() : nullptr;
		if (!Piece)
		{
			continue;
		}
		const double Share = FMath::Clamp(static_cast<double>(Since / One.Seconds), 0.0, 1.0);
		// AS HIGH AS A FALL OF THAT LENGTH RISES; it turns over whole times and so comes down flat.
		const double Rises = 980.0 * FMath::Square(static_cast<double>(One.Seconds)) / 8.0;
		const FVector Where = FMath::Lerp(One.From, One.To, Share) + FVector(0.0, 0.0, 4.0 * Rises * Share * (1.0 - Share));
		Piece->SetRelativeLocationAndRotation(Where, FRotator(360.0 * One.Turns * (1.0 - Share), One.Yaw + 90.0 * Share, 0.0));
	}
}

void ACataclysmSiegeWreck::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceTheBurst += DeltaSeconds;
	Show(SinceTheBurst);
	if (SinceTheBurst > 1.0f)
	{
		SetActorTickEnabled(false);
	}
}
