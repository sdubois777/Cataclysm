// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmHurtingFloor.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CataclysmHurtingFloorFile
{
	using EKind = ECataclysmFloorKind;

	constexpr const TCHAR* Rift = TEXT("/Game/Effects/Materials/M_FX_FloorRift.M_FX_FloorRift");
	constexpr const TCHAR* Slime = TEXT("/Game/Effects/Materials/M_FX_FloorSlime.M_FX_FloorSlime");
	/** Gravity Well's own: narrow streams that run to its hole. */
	constexpr const TCHAR* Streams = TEXT("/Game/Effects/Materials/M_FX_FloorStreams.M_FX_FloorStreams");
	constexpr const TCHAR* Flesh = TEXT("/Game/Effects/Materials/M_FX_FloorFlesh.M_FX_FloorFlesh");
	constexpr const TCHAR* Frost = TEXT("/Game/Effects/Materials/M_FX_FloorFrost.M_FX_FloorFrost");
	constexpr const TCHAR* Iron = TEXT("/Game/Effects/Materials/M_FX_FloorIron.M_FX_FloorIron");
	constexpr const TCHAR* ToothModel = TEXT("/Game/Effects/Meshes/SM_FX_FloorTooth.SM_FX_FloorTooth");
	constexpr const TCHAR* ToothMaterial = TEXT("/Game/Effects/Materials/M_FX_FloorTooth.M_FX_FloorTooth");
	/** The picture of one open grave, which Grave Return's looks open too. */
	constexpr const TCHAR* GravesRow = TEXT("Death_Wand_Movement");

	/** How long the tooth is as it is modelled (`TOOTH_CM` in `tools/generate_hurting_floor.py`). */
	constexpr float ModelCm = 100.0f;
	constexpr float HalfThicknessCm = 10.0f;
	constexpr float PastTheEdgeCm = 20.0f;
	/** THE ROWS OF ERASE'S TEETH, as its decal draws the ridges they stand in (`ROWS_CM`, `FIRST_ROW_CM`). */
	constexpr float RowsCm = 130.0f;
	constexpr float FirstRowCm = 260.0f;
	/** The tear's edge, as its decal draws it (`NARROWER` and `edge`). */
	constexpr double Narrower = 1.9;

	double TearsEdge(double Turn)
	{
		return 0.88 + 0.05 * FMath::Sin(3.0 * Turn + 1.3) + 0.045 * FMath::Sin(7.0 * Turn + 0.4) + 0.025 * FMath::Sin(13.0 * Turn);
	}

	/** The same answer from 0 to 1 for the same numbers. */
	float Lot(int32 X, int32 Y, int32 Which)
	{
		return static_cast<float>(HashCombineFast(HashCombineFast(GetTypeHash(X * 73856093), GetTypeHash(Y * 19349663)), GetTypeHash(Which * 83492791)) % 10007u)
			/ 10007.0f;
	}

	/** Many places of one model, each with the four numbers its material asks for. */
	struct FMany
	{
		TArray<FTransform> At;
		TArray<float> Told;

		/** `Rest` and `Swing` in radians, toward the way it faces. */
		void Tooth(const FVector& Where, double YawDegrees, float LongCm, float Thick, float Chance, float Late, float Rest, float Swing)
		{
			const double Size = LongCm / ModelCm;
			At.Emplace(FRotator(0.0, YawDegrees, 0.0), Where, FVector(Size * Thick, Size * Thick, Size));
			Told.Append({Chance, Late, Rest, Swing});
		}

		void FillInto(UInstancedStaticMeshComponent& Component) const
		{
			Component.AddInstances(At, /*bShouldReturnIndices=*/false);
			for (int32 Index = 0; Index < At.Num(); ++Index)
			{
				Component.SetCustomData(Index, MakeArrayView(&Told[Index * 4], 4), /*bMarkRenderStateDirty=*/false);
			}
			Component.MarkRenderInstancesDirty();
		}
	};

	/** Round the tear, each toward its long middle line, and in turns longer and shorter. */
	void TeethOfATear(FMany& Out, float RadiusCm, double WayDegrees)
	{
		const FRotator Turned(0.0, WayDegrees, 0.0);
		const auto Edge = [&](double Turn)
		{
			const double Off = RadiusCm * TearsEdge(Turn);
			return FVector(Off * FMath::Cos(Turn), Off * FMath::Sin(Turn) / Narrower, 0.0);
		};
		constexpr double ApartCm = 15.0;
		double Gone = ApartCm;
		int32 Number = 0;
		for (int32 Step = 0; Step < 720; ++Step)
		{
			const double Turn = UE_DOUBLE_TWO_PI * Step / 720.0;
			const FVector Here = Edge(Turn);
			const FVector Next = Edge(Turn + UE_DOUBLE_TWO_PI / 720.0);
			Gone += FVector::Dist2D(Here, Next);
			if (Gone < ApartCm)
			{
				continue;
			}
			Gone = 0.0;
			const FVector Along = (Next - Here).GetSafeNormal();
			const FVector Inward(-Along.Y, Along.X, 0.0);
			// NEAR ITS TWO CORNERS THEY ARE SMALL, as in a mouth.
			const float Wide = static_cast<float>(FMath::Min(1.0, 0.45 + 0.9 * FMath::Abs(FMath::Sin(Turn))));
			const float Long = (Number % 2 ? 26.0f : 44.0f) * (0.8f + 0.4f * Lot(Number, 1, 1)) * Wide * FMath::Clamp(RadiusCm / 200.0f, 0.5f, 1.3f);
			// BOTH LIPS BITE TOGETHER.
			Out.Tooth(Turned.RotateVector(Here - Inward * 4.0), WayDegrees + Inward.Rotation().Yaw + 24.0 * (Lot(Number, 2, 1) - 0.5), Long, 1.15f, 0.5f + 0.12f * Lot(Number, 3, 1),
					  0.10f + 0.22f * Lot(Number, 4, 1), 0.10f + 0.2f * Lot(Number, 5, 1), 0.95f);
			++Number;
		}
	}

	/** How far a row lies from its even line, as `FLESH` in `tools/generate_hurting_floor.py` has it. */
	double RowsWave(double Aside)
	{
		return 30.0 * FMath::Sin(Aside / 190.0 + 1.0) + 13.0 * FMath::Sin(Aside / 67.0 + 2.1);
	}

	/** Two lines to a row, whose teeth stand in each other's gaps and close on each other. */
	void TeethInRows(FMany& Out, const FCataclysmBurningShape& Shape)
	{
		const double Half = FMath::DegreesToRadians(FMath::Min(Shape.WedgeDegrees > 0.0f ? Shape.WedgeDegrees : 360.0f, 360.0f) * 0.5);
		const double Way = Shape.Facing.Rotation().Yaw;
		double Whole = 0.0;
		for (double Out_ = FirstRowCm; Out_ < Shape.RadiusCm - 30.0; Out_ += RowsCm)
		{
			Whole += 4.0 * Half * Out_;
		}
		const double Apart = FMath::Max(17.0, Whole / ACataclysmHurtingFloor::MostTeeth);
		int32 Row = 0;
		for (double Far = FirstRowCm; Far < Shape.RadiusCm - 30.0; Far += RowsCm, ++Row)
		{
			for (int32 Line = 0; Line < 2; ++Line)
			{
				const double Off = Far + (Line ? 17.0 : -17.0);
				const int32 Many = FMath::FloorToInt(2.0 * Half * Off / Apart);
				for (int32 Number = 0; Number < Many; ++Number)
				{
					const double Turn = -Half + (Number + 0.25 + 0.5 * Line + 0.25 * (Lot(Row, Number, 10 + Line) - 0.5)) * Apart / Off;
					const double Aside = Off * FMath::Sin(Turn);
					// NO ZIP: each row has places where nothing stands.
					if (FMath::Sin(Aside / 90.0 + 2.4 * Row) > 0.82)
					{
						continue;
					}
					const double Stood = Off - RowsWave(Aside);
					// NOT IN THE SKIN that lies rolled up along both edges.
					if ((Half - FMath::Abs(Turn)) * Stood < 68.0 && Shape.WedgeDegrees < 360.0f)
					{
						continue;
					}
					const double Yaw = Way + FMath::RadiansToDegrees(Turn);
					const float Broken = Lot(Row, Number, 12 + Line) < 0.1f ? 0.5f : 1.0f;
					Out.Tooth(FRotator(0.0, Yaw, 0.0).Vector() * Stood, Yaw + (Line ? 180.0 : 0.0) + 26.0 * (Lot(Row, Number, 14 + Line) - 0.5),
							  (18.0f + 24.0f * FMath::Square(Lot(Row, Number, 16 + Line))) * Broken, 1.2f, FMath::Frac(0.37f * Row) + 0.06f * Lot(Row, Number, 18 + Line),
							  static_cast<float>(0.35 * Far / Shape.RadiusCm) + 0.1f * Lot(Row, Number, 20 + Line), 0.05f + 0.15f * Lot(Row, Number, 22 + Line), 0.8f);
				}
			}
		}
	}

	/** Every so often in the world's floor, so that ground laid anew has them where they were. */
	template <typename FDoes>
	void Everywhere(const FCataclysmBurningShape& Shape, double Apart, float InsideCm, FDoes&& Does)
	{
		const FVector Middle = Shape.Middle();
		const FVector Reach = Shape.Reach();
		for (int32 X = FMath::FloorToInt((Middle.X - Reach.X) / Apart); X <= FMath::CeilToInt((Middle.X + Reach.X) / Apart); ++X)
		{
			for (int32 Y = FMath::FloorToInt((Middle.Y - Reach.Y) / Apart); Y <= FMath::CeilToInt((Middle.Y + Reach.Y) / Apart); ++Y)
			{
				const FVector At((X + Lot(X, Y, 31)) * Apart, (Y + Lot(X, Y, 32)) * Apart, 0.0);
				if (Shape.InsideCm(At) >= InsideCm)
				{
					Does(X, Y, At);
				}
			}
		}
	}

	UInstancedStaticMeshComponent* Plant(AActor& On, UStaticMesh* Model, UMaterialInterface* Material, const FMany& Many, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Paints)
	{
		UInstancedStaticMeshComponent* const Made = NewObject<UInstancedStaticMeshComponent>(&On);
		Made->SetupAttachment(On.GetRootComponent());
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Made->SetCanEverAffectNavigation(false);
		Made->SetCastShadow(false);
		Made->SetReceivesDecals(false);
		Made->NumCustomDataFloats = 4;
		Made->SetBoundsScale(2.0f);
		Made->SetStaticMesh(Model);
		Paints.Add(Made->CreateDynamicMaterialInstance(0, Material));
		Made->RegisterComponent();
		Many.FillInto(*Made);
		return Made;
	}
}

TArray<FString> ACataclysmHurtingFloor::Files()
{
	using namespace CataclysmHurtingFloorFile;
	TArray<FString> All = {Rift, Slime, Streams, Flesh, Frost, Iron, ToothModel, ToothMaterial};
	All.Append(ACataclysmGroundLook::FilesOf(GravesRow));
	return All;
}

ECataclysmFloorKind ACataclysmHurtingFloor::KindFor(FName DamageType, bool bHostile)
{
	static const FName Void(TEXT("Void"));
	static const FName Death(TEXT("Death"));
	static const FName War(TEXT("War"));
	return DamageType == Void ? (bHostile ? ECataclysmFloorKind::Slime : ECataclysmFloorKind::Threads)
		: DamageType == Death ? ECataclysmFloorKind::Frost
		: DamageType == War	  ? ECataclysmFloorKind::Iron
							  : ECataclysmFloorKind::OfItsType;
}

const TCHAR* ACataclysmHurtingFloor::DecalOf(ECataclysmFloorKind Kind)
{
	using namespace CataclysmHurtingFloorFile;
	switch (Kind)
	{
	case EKind::Rift: return Rift;
	case EKind::Slime:
	case EKind::Well:
	case EKind::Threads: return Slime;
	case EKind::Streams: return Streams;
	case EKind::Flesh: return Flesh;
	case EKind::Frost:
	case EKind::Grave: return Frost;
	case EKind::Iron: return Iron;
	default: return nullptr;
	}
}

ACataclysmHurtingFloor::ACataclysmHurtingFloor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ACataclysmHurtingFloor* ACataclysmHurtingFloor::Lay(AActor& Whose, const FCataclysmBurningShape& Shape, ECataclysmFloorKind Kind, const FLinearColor& Light,
													bool bHostile, bool bAlreadyLies)
{
	using namespace CataclysmHurtingFloorFile;
	UWorld* const World = Whose.GetWorld();
	const TCHAR* const Path = DecalOf(Kind);
	UMaterialInterface* const Picture = Path ? FCataclysmReadyAssets::Get<UMaterialInterface>(Path) : nullptr;
	if (!World || !Picture || !(Shape.RadiusCm > 0.0f))
	{
		return nullptr;
	}
	const bool bBites = Kind == EKind::Rift || Kind == EKind::Flesh;
	const FVector Middle = CataclysmEffectPlacement::OnTheFloor(World, Shape.Middle());
	FActorSpawnParameters How;
	How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	How.ObjectFlags |= RF_Transient;
	ACataclysmHurtingFloor* const Made = World->SpawnActor<ACataclysmHurtingFloor>(Middle, FRotator::ZeroRotator, How);
	if (!Made)
	{
		return nullptr;
	}
	Made->Kind = Kind;

	// A ROUND ONE LIES ANOTHER WAY in another place; a line and a wedge have a way of their own, and a grave its headstone's.
	const double Way = Shape.IsRound() && Kind != EKind::Grave ? 360.0 * Lot(FMath::RoundToInt(Middle.X), FMath::RoundToInt(Middle.Y), 7) : Shape.Way().Rotation().Yaw;
	const FVector2D Half = Shape.HalfSize();
	Made->Decal = NewObject<UDecalComponent>(Made);
	Made->Decal->SetupAttachment(Made->GetRootComponent());
	Made->Decal->DecalSize = FVector(HalfThicknessCm, Half.Y + PastTheEdgeCm, Half.X + PastTheEdgeCm);
	Made->Decal->SetRelativeRotation(FRotator(-90.0, Way, 0.0));
	Made->Decal->SortOrder = FCataclysmEnemyVisuals::BurningGround;
	UMaterialInstanceDynamic* const Paint = UMaterialInstanceDynamic::Create(Picture, Made);
	const FVector Ahead = FRotator(0.0, Way, 0.0).Vector();
	Paint->SetVectorParameterValue(TEXT("Middle"), FLinearColor(Middle));
	Paint->SetVectorParameterValue(TEXT("Way"), FLinearColor(Ahead.X, Ahead.Y, 0.0));
	Paint->SetVectorParameterValue(TEXT("Half"), FLinearColor(Half.X, Half.Y, Half.Y, FMath::DegreesToRadians(FMath::Min(Shape.WedgeDegrees, 360.0f) * 0.5f)));
	Paint->SetScalarParameterValue(TEXT("Comes"), Kind == EKind::Well || Kind == EKind::Streams ? 1.0f : Kind == EKind::Slime ? 0.6f : 0.35f);
	Paint->SetScalarParameterValue(TEXT("Film"), Kind == EKind::Threads ? 1.0f : 0.0f);
	Paint->SetScalarParameterValue(TEXT("Flow"), Kind == EKind::Well ? 1.0f : 0.0f);
	Paint->SetScalarParameterValue(TEXT("Grave"), Kind == EKind::Grave ? 1.0f : 0.0f);
	Paint->SetScalarParameterValue(TEXT("Bubbles"), Kind == EKind::Slime ? 1.0f : 0.0f);
	Made->Decal->SetDecalMaterial(Paint);
	Made->Paints.Add(Paint);
	Made->Decal->RegisterComponent();

	FMany Stand;
	FMany Smokes;
	if (Kind == EKind::Rift)
	{
		TeethOfATear(Stand, Shape.RadiusCm, Way);
	}
	else if (Kind == EKind::Flesh)
	{
		TeethInRows(Stand, Shape);
	}
	else if (Kind == EKind::Iron)
	{
		const TArray<double> Heights = Shape.HeightsOf(World);
		const double Covered = Shape.CoveredCm2();
		Everywhere(Shape, FMath::Max(38.0, FMath::Sqrt(Covered / MostSplinters)), 14.0f, [&](int32 X, int32 Y, FVector At)
		{
			At.Z = Shape.HeightAt(Heights, At);
			// THEY LIE AND STAND ANYHOW, most of them short.
			const float Size = Lot(X, Y, 41);
			Stand.Tooth(At - Middle, 360.0 * Lot(X, Y, 42), 14.0f + 32.0f * Size * Size, 0.55f + 0.4f * Lot(X, Y, 43), Lot(X, Y, 44), 0.15f * Lot(X, Y, 45), 0.15f + 0.95f * Lot(X, Y, 46), 0.0f);
		});
		Everywhere(Shape, FMath::Max(125.0, FMath::Sqrt(Covered / 36.0)), 20.0f, [&](int32 X, int32 Y, FVector At)
		{
			At.Z = Shape.HeightAt(Heights, At);
			Smokes.At.Emplace(At - Middle);
			Smokes.Told.Append({Lot(X, Y, 51), 24.0f, 0.0f, 1.0f});
		});
	}
	UStaticMesh* const Tooth = Stand.At.IsEmpty() ? nullptr : FCataclysmReadyAssets::Get<UStaticMesh>(ToothModel);
	UMaterialInterface* const ToothSkin = Stand.At.IsEmpty() ? nullptr : FCataclysmReadyAssets::Get<UMaterialInterface>(ToothMaterial);
	if (Tooth && ToothSkin)
	{
		Made->Stands = Plant(*Made, Tooth, ToothSkin, Stand, Made->Paints);
		Made->Paints.Last()->SetScalarParameterValue(TEXT("Iron"), bBites ? 0.0f : 1.0f);
	}
	UStaticMesh* const Wisp = Smokes.At.IsEmpty() ? nullptr : FCataclysmReadyAssets::Get<UStaticMesh>(ACataclysmBurningFloor::Model);
	UMaterialInterface* const WispSkin = Smokes.At.IsEmpty() ? nullptr : FCataclysmReadyAssets::Get<UMaterialInterface>(ACataclysmBurningFloor::FlameMaterial);
	if (Wisp && WispSkin)
	{
		Made->Smoke = Plant(*Made, Wisp, WispSkin, Smokes, Made->Paints);
		Made->Smoke->SetTranslucentSortPriority(FCataclysmEnemyVisuals::BurningGround);
	}
	if (Kind == EKind::Grave)
	{
		/** As long as a body and half a hand more, in the middle of what hurts. */
		constexpr float GraveHalfCm = 135.0f;
		Made->Grave = ACataclysmGroundLook::Open(Whose, FName(GravesRow), Middle, GraveHalfCm, FName(TEXT("Death")), static_cast<float>(Way));
	}
	for (UMaterialInstanceDynamic* One : Made->Paints)
	{
		One->SetVectorParameterValue(TEXT("Fire"), Light);
	}
	Made->TellAll(TEXT("Hostile"), bHostile ? 1.0f : 0.0f);
	Made->TellAll(TEXT("BornAt"), World->GetTimeSeconds() - (bAlreadyLies ? 100.0f : 0.0f));
	return Made;
}

void ACataclysmHurtingFloor::TellAll(FName Name, float Value)
{
	for (UMaterialInstanceDynamic* Paint : Paints)
	{
		if (Paint)
		{
			Paint->SetScalarParameterValue(Name, Value);
		}
	}
}

void ACataclysmHurtingFloor::GoOut()
{
	if (bGoesOut || IsActorBeingDestroyed())
	{
		return;
	}
	bGoesOut = true;
	TellAll(TEXT("ClosesAt"), GetWorld()->GetTimeSeconds());
	if (ACataclysmGroundLook* const Its = Grave.Get())
	{
		Its->Close();
		Grave.Reset();
	}
	SetLifeSpan(GoesOutSeconds);
}

void ACataclysmHurtingFloor::MoveBy(const FVector& Delta)
{
	AddActorWorldOffset(Delta);
	if (!Paints.IsEmpty() && Paints[0])
	{
		Paints[0]->SetVectorParameterValue(TEXT("Middle"), FLinearColor(GetActorLocation()));
	}
	if (ACataclysmGroundLook* const Its = Grave.Get())
	{
		Its->MoveBy(Delta);
	}
}

void ACataclysmHurtingFloor::EndPlay(const EEndPlayReason::Type Reason)
{
	// CUT SHORT, its grave goes with it.
	if (ACataclysmGroundLook* const Its = Grave.Get())
	{
		Its->Destroy();
	}
	Super::EndPlay(Reason);
}
