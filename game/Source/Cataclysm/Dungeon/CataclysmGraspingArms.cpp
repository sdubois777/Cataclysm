// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmGraspingArms.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/PackageName.h"

namespace CataclysmGraspingArmsFile
{
	using EDo = ECataclysmGraspingArmsDo;
	constexpr int32 Points = FCataclysmGraspingArm::Points;

	/** Uneven, so that they never look like the spokes of a wheel. */
	constexpr float LiesAt[UCataclysmGraspingArms::HowMany] = {10.0f, 72.0f, 195.0f, 285.0f};
	/** How far under the floor an arm begins, and how far from the crack's middle. */
	constexpr double RootDeepCm = 12.0;
	constexpr double RootOutCm = 13.0;
	/** How far from the middle of a body its legs are gripped, before the arm's own thickness. */
	constexpr double LegsCm = 21.0;
	/** Once and a third round. */
	constexpr double RoundDegrees = 480.0;
	/** Each that holds lies so much higher than the one before it. */
	constexpr double ApartCm = 16.0;
	/** The points of the line that lead to the legs; the others wind. */
	constexpr int32 LeadingPoints = 3;
	/** What a slack arm's half thickness is over the floor. */
	constexpr double SlackLies = 0.72;
	constexpr float AsksForWarningsEvery = 0.2f;
	constexpr float SeenThroughAWarning = 0.55f;
	constexpr float WorksSeldomSeconds = 0.25f;
	/** Shorter than this no wall makes one. */
	constexpr float ShortestCm = 90.0f;

	double Smooth(double From, double To, double Value)
	{
		return FMath::SmoothStep(From, To, Value);
	}

	/** Toward a value, at a speed that would bring it from 0 to 1 in `Whole` seconds. */
	float Nearer(float Value, float To, float Seconds, float Whole)
	{
		return FMath::FInterpConstantTo(Value, To, Seconds, 1.0f / FMath::Max(Whole, 0.01f));
	}

	/** An arm's thickness is told as a share of this. */
	constexpr double ThickestCm = 32.0;

	/** Three shares from 0 to 1 in one number, each in 255 steps: a mesh takes 36 numbers and an arm needs more. */
	float ThreeInOne(double A, double B, double C)
	{
		const auto Step = [](double Share) { return FMath::RoundToDouble(255.0 * FMath::Clamp(Share, 0.0, 1.0)); };
		return static_cast<float>(Step(A) + 256.0 * Step(B) + 65536.0 * Step(C));
	}

	/** A place within 512 cm, in steps of a quarter centimetre. */
	float TwoInOne(const FVector& Place)
	{
		const auto Step = [](double Cm) { return FMath::RoundToDouble(FMath::Clamp(4.0 * (Cm + 512.0), 0.0, 4095.0)); };
		return static_cast<float>(Step(Place.X) + 4096.0 * Step(Place.Y));
	}

	/** How long each takes to become what it is. */
	float Takes(EDo What)
	{
		switch (What)
		{
		case EDo::ComeOut:
			return UCataclysmDungeonModifierEffects::GraspingTentaclesComeOutSeconds;
		case EDo::Hold:
			return UCataclysmGraspingArms::ShootsInSeconds;
		case EDo::LieLimp:
			return UCataclysmGraspingArms::SlipsOffInSeconds;
		default:
			return 0.5f;
		}
	}
}

const TCHAR* const UCataclysmGraspingArms::ModelPath = TEXT("/Game/Effects/Meshes/SM_Void_Arm.SM_Void_Arm");
const TCHAR* const UCataclysmGraspingArms::MaterialPath = TEXT("/Game/Effects/Materials/M_Void_GraspingArm.M_Void_GraspingArm");

float FCataclysmGraspingArm::HalfThickAt(float Share) const
{
	return FMath::Max(0.5f * ThickCm * (0.9f * FMath::Pow(FMath::Clamp(1.0f - Share, 0.0f, 1.0f), 0.5f) + 0.1f), 2.0f);
}

UCataclysmGraspingArms::UCataclysmGraspingArms()
{
	PrimaryComponentTick.bCanEverTick = true;
	// AFTER THE PLAYER HAS MOVED, so that an arm lies round the legs where they are and not where they were.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool UCataclysmGraspingArms::CanBeShown(const FString& Model, const FString& Material)
{
	return FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Model))
		&& FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Material));
}

TArray<FString> UCataclysmGraspingArms::Files()
{
	TArray<FString> Paths = {ModelPath, MaterialPath};
	if (const FCataclysmPlacedRow Crack = FCataclysmPlacedThings::OfRule(FName(UCataclysmDungeonModifierEffects::GraspingTentaclesKey)))
	{
		for (const FCataclysmPlacedPart& Part : Crack->Parts)
		{
			Paths.Add(Part.Path);
		}
	}
	return Paths;
}

UCataclysmGraspingArms* UCataclysmGraspingArms::PutOn(AActor& Ground, const AActor& Watched, float InReachCm)
{
	UWorld* World = Ground.GetWorld();
	if (!World || !Ground.GetRootComponent())
	{
		return nullptr;
	}
	const FVector Where = Ground.GetActorLocation();
	float FloorZ = static_cast<float>(Where.Z);
	CataclysmEffectPlacement::FloorSurfaceUnder(World, Where, FloorZ);

	UCataclysmGraspingArms* Made = NewObject<UCataclysmGraspingArms>(&Ground);
	Made->SetupAttachment(Ground.GetRootComponent());
	Made->SetUsingAbsoluteRotation(true);
	Made->SetRelativeLocation(FVector(0.0, 0.0, FloorZ - Where.Z));
	Made->Watches = &Watched;
	Made->ReachCm = InReachCm;
	Made->CameAtSeconds = World->GetTimeSeconds();

	// BY WHERE IT IS, so that the same crack always has the same arms.
	FRandomStream Luck(static_cast<int32>(HashCombine(GetTypeHash(FMath::RoundToInt(Where.X)), GetTypeHash(FMath::RoundToInt(Where.Y)))));
	const float Turned = Luck.FRandRange(0.0f, 360.0f);
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		FCataclysmGraspingArm& One = Made->Arms[Index];
		One.LiesAtDegrees = Turned + CataclysmGraspingArmsFile::LiesAt[Index] + Luck.FRandRange(-9.0f, 9.0f);
		// ITS TIP SHOWS HOW FAR IT IS DANGEROUS: they take hold within three metres.
		One.LongCm = Luck.FRandRange(220.0f, 280.0f);
		One.ThickCm = Luck.FRandRange(18.0f, 23.0f);
		One.Own = Luck.FRand();
	}
	Made->RegisterComponent();
	Made->ShortenBeforeWalls();
	FCataclysmReadyAssets::LoadAhead(Files(), /*bWait=*/false);
	UCataclysmPlacedThingLook::PutOn(Ground, FCataclysmPlacedThings::OfRule(FName(UCataclysmDungeonModifierEffects::GraspingTentaclesKey)),
									 static_cast<float>(Where.Z) - FloorZ);
	Made->Advance(0.0f);
	return Made;
}

void UCataclysmGraspingArms::ShortenBeforeWalls()
{
	const UWorld* World = GetWorld();
	const FVector From = GetComponentLocation() + FVector(0.0, 0.0, 25.0);
	const FCollisionQueryParams But(FName(TEXT("CataclysmGraspingArms")), /*bTraceComplex=*/false, GetOwner());
	for (FCataclysmGraspingArm& One : Arms)
	{
		FHitResult Wall;
		const FVector Way = FRotator(0.0f, One.LiesAtDegrees, 0.0f).Vector();
		if (World->LineTraceSingleByObjectType(Wall, From, From + Way * One.LongCm, FCollisionObjectQueryParams(ECC_WorldStatic), But))
		{
			One.LongCm = FMath::Max(CataclysmGraspingArmsFile::ShortestCm, Wall.Distance - 10.0f);
		}
	}
}

void UCataclysmGraspingArms::Hold(const AActor& Who, float UntilSeconds, float InAgainAtSeconds)
{
	Holds = &Who;
	HoldsUntilSeconds = UntilSeconds;
	AgainAtSeconds = InAgainAtSeconds;

	// THE NEAREST SHOOT TO THE LEGS: three where they stand close, two farther out. By how far each would have to turn.
	const FVector To = Who.GetActorLocation() - GetComponentLocation();
	const float Toward = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
	TArray<int32, TInlineAllocator<HowMany>> Nearest;
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		Arms[Index].Grips = INDEX_NONE;
		Nearest.Add(Index);
	}
	Nearest.Sort([this, Toward](int32 A, int32 B)
	{
		return FMath::Abs(FMath::FindDeltaAngleDegrees(Arms[A].LiesAtDegrees, Toward)) < FMath::Abs(FMath::FindDeltaAngleDegrees(Arms[B].LiesAtDegrees, Toward));
	});
	const int32 Take = To.Size2D() < 0.6f * ReachCm ? 3 : 2;
	for (int32 Place = 0; Place < Take; ++Place)
	{
		Arms[Nearest[Place]].Grips = Place;
	}
	SetComponentTickInterval(0.0f);
	Advance(0.0f);
}

bool UCataclysmGraspingArms::FeetOfTheHeld(FVector& Out) const
{
	const AActor* Who = Holds.Get();
	if (!Who)
	{
		return false;
	}
	Out = Who->GetActorLocation() - FVector(0.0, 0.0, Who->GetSimpleCollisionHalfHeight()) - GetComponentLocation();
	return Out.Size2D() <= StretchesToCm;
}

ECataclysmGraspingArmsDo UCataclysmGraspingArms::Does() const
{
	const UWorld* World = GetWorld();
	const float Time = World ? World->GetTimeSeconds() : 0.0f;
	FVector Feet;
	if (HoldsUntilSeconds > Time && FeetOfTheHeld(Feet))
	{
		return ECataclysmGraspingArmsDo::Hold;
	}
	if (AgainAtSeconds - StirsBeforeSeconds > Time)
	{
		return ECataclysmGraspingArmsDo::LieLimp;
	}
	return Time < CameAtSeconds + UCataclysmDungeonModifierEffects::GraspingTentaclesComeOutSeconds ? ECataclysmGraspingArmsDo::ComeOut
																							: ECataclysmGraspingArmsDo::Wait;
}

bool UCataclysmGraspingArms::Feels() const
{
	const AActor* Who = Watches.Get();
	return Who && FVector::Dist2D(Who->GetActorLocation(), GetComponentLocation()) <= ReachCm;
}

void UCataclysmGraspingArms::Begin(ECataclysmGraspingArmsDo What)
{
	Now = What;
	SinceSeconds = 0.0f;
	for (FCataclysmGraspingArm& One : Arms)
	{
		for (int32 Point = 0; Point < FCataclysmGraspingArm::Points; ++Point)
		{
			One.Was[Point] = One.At[Point];
		}
		if (What != ECataclysmGraspingArmsDo::Hold)
		{
			One.Grips = INDEX_NONE;
		}
	}
}

void UCataclysmGraspingArms::LieOnTheFloor(const FCataclysmGraspingArm& One, bool bLimp, FVector (&Out)[FCataclysmGraspingArm::Points]) const
{
	using namespace CataclysmGraspingArmsFile;
	const FVector Way = FRotator(0.0f, One.LiesAtDegrees, 0.0f).Vector();
	Out[0] = Way * RootOutCm - FVector(0.0, 0.0, RootDeepCm);
	// OVER THE EDGE OF THE BROKEN FLOOR.
	Out[1] = Way * 34.0 + FVector(0.0, 0.0, One.HalfThickAt(0.12f) + 7.0);

	float Turns = 0.0f;
	if (const AActor* Who = Eager > 0.0f && !bLimp ? Watches.Get() : nullptr)
	{
		const FVector To = Who->GetActorLocation() - GetComponentLocation() - Out[1];
		Turns = FMath::Clamp(FMath::FindDeltaAngleDegrees(One.LiesAtDegrees, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)))), -125.0f, 125.0f)
			* Eager;
	}
	const double Step = (One.LongCm - 34.0) / (Points - 2);
	const double Winding = One.Own * UE_DOUBLE_TWO_PI;
	for (int32 Point = 2; Point < Points; ++Point)
	{
		const double Share = static_cast<double>(Point) / (Points - 1);
		// A SLACK ARM LIES IN A BEND OF ITS OWN and does not move; a living one's bends run along it to the tip.
		const double Bends = bLimp ? (20.0 + 46.0 * Share) * FMath::Sin(4.1 * Share + Winding)
								   : (9.0 + 40.0 * Share) * FMath::Sin(Phase - 4.6 * Share + Winding);
		const double Heading = One.LiesAtDegrees + Turns * Smooth(0.0, 0.65, Share) + Bends;
		Out[Point] = Out[Point - 1] + FRotator(0.0f, static_cast<float>(Heading), 0.0f).Vector() * Step;
		double Lies = One.HalfThickAt(static_cast<float>(Share)) * (bLimp ? SlackLies : 1.0);
		if (!bLimp)
		{
			// THE TIP FEELS: it lifts and is set down again somewhere else; an eager one stays up.
			const double Lift = FMath::Max(0.0, FMath::Sin(0.83 * Phase + 2.0 * Winding));
			Lies += Smooth(0.62, 1.0, Share) * (30.0 * Lift * Lift + 20.0 * Eager);
		}
		Out[Point].Z = Lies;
	}
}

void UCataclysmGraspingArms::WindRound(const FCataclysmGraspingArm& One, const FVector& Feet, FVector (&Out)[FCataclysmGraspingArm::Points]) const
{
	using namespace CataclysmGraspingArmsFile;
	LieOnTheFloor(One, /*bLimp=*/false, Out);
	const FVector Root = Out[0];
	const FVector Back = Root - Feet;
	// THEY ALL WIND THE SAME WAY and each begins at a side of its own, so that they lie over each other and not through each other.
	const double Starts = (Back.Size2D() > 5.0 ? FMath::RadiansToDegrees(FMath::Atan2(Back.Y, Back.X)) : One.LiesAtDegrees) + 35.0 * (One.Grips - 1);
	const double Hand = Arms[0].Own < 0.5f ? -1.0 : 1.0;
	const double Squeeze = 1.0 - 0.05 * FMath::Square(0.5 + 0.5 * FMath::Sin(1.6 * Phase + 6.0 * One.Own));
	const double Foot = 6.0 + ApartCm * One.Grips;
	const double Rise = WindsToCm - Foot - ApartCm * (2 - One.Grips);
	const int32 Winds = Points - LeadingPoints;
	for (int32 Point = LeadingPoints; Point < Points; ++Point)
	{
		const double Along = static_cast<double>(Point - LeadingPoints) / (Winds - 1);
		const float Share = static_cast<float>(Point) / (Points - 1);
		const double About = FMath::DegreesToRadians(Starts + Hand * RoundDegrees * Along);
		const double Away = LegsCm * Squeeze + One.HalfThickAt(Share);
		Out[Point] = Feet + FVector(FMath::Cos(About) * Away, FMath::Sin(About) * Away, Foot + Rise * Along);
	}
	const FVector First = Out[LeadingPoints];
	const FVector Aside = FVector::CrossProduct(FVector::UpVector, -Back).GetSafeNormal2D() * 26.0 * (One.Grips - 1);
	for (int32 Point = 1; Point < LeadingPoints; ++Point)
	{
		// A LOW ARCH from the crack to the legs, off the floor while it pulls, and each a little to its own side: they looked like one.
		const double Along = static_cast<double>(Point) / LeadingPoints;
		Out[Point] = FMath::Lerp(FVector(Root.X, Root.Y, 0.0), First, Along) + FVector(0.0, 0.0, 26.0 * (1.0 - Along)) + Aside * FMath::Sin(UE_DOUBLE_PI * Along);
	}
}

void UCataclysmGraspingArms::Advance(float Seconds)
{
	using namespace CataclysmGraspingArmsFile;
	const EDo What = Does();
	if (What != Now)
	{
		Begin(What);
	}
	SinceSeconds += Seconds;
	const bool bLimp = Now == EDo::LieLimp;
	const bool bEager = !bLimp && (Now == EDo::Hold || Feels());
	Eager = Nearer(Eager, bEager ? 1.0f : 0.0f, Seconds, 0.45f);
	Alive = Nearer(Alive, bLimp ? 0.0f : 1.0f, Seconds, bLimp ? 0.7f : 0.35f);
	Phase += Seconds * FMath::Lerp(1.2f, 3.4f, Eager) * Alive;

	const double Share = FMath::Clamp(SinceSeconds / Takes(Now), 0.0f, 1.0f);
	const double Done = Now == EDo::Hold ? 1.0 - FMath::Square(1.0 - Share) : Smooth(0.0, 1.0, Share);
	FVector Feet = FVector::ZeroVector;
	FeetOfTheHeld(Feet);
	for (FCataclysmGraspingArm& One : Arms)
	{
		FVector Wants[Points];
		const bool bWinds = Now == EDo::Hold && One.Grips != INDEX_NONE;
		if (bWinds)
		{
			WindRound(One, Feet, Wants);
		}
		else
		{
			LieOnTheFloor(One, bLimp, Wants);
		}
		One.Winds = bWinds ? static_cast<float>(Done) : One.Winds * (1.0f - static_cast<float>(Done));
		for (int32 Point = 0; Point < Points; ++Point)
		{
			if (Now == EDo::ComeOut)
			{
				// THEY BURST UP, longer and longer, and fall over to where they lie.
				const double Along = static_cast<double>(Point) / (Points - 1);
				const double Grown = 1.0 - FMath::Square(1.0 - FMath::Clamp(Share / 0.6, 0.0, 1.0));
				const FVector Out = FRotator(0.0f, One.LiesAtDegrees, 0.0f).Vector();
				const FVector Up = Wants[0] + Out * (70.0 * Along * Along) + FVector(0.0, 0.0, 0.55 * One.LongCm * Along);
				One.At[Point] = Wants[0] + (FMath::Lerp(Up, Wants[Point], Smooth(0.35, 1.0, Share)) - Wants[0]) * FMath::Max(Grown, 0.02);
				continue;
			}
			// WHAT SLIPS OFF FALLS FIRST, and then draws back.
			const double Falls = bLimp ? FMath::Min(1.0, 1.7 * Done) : Done;
			One.At[Point] = FMath::Lerp(One.Was[Point], Wants[Point], Done);
			One.At[Point].Z = FMath::Lerp(One.Was[Point].Z, Wants[Point].Z, Falls);
		}
	}

	AskedForWarnings += Seconds;
	if (AskedForWarnings >= AsksForWarningsEvery)
	{
		AskedForWarnings = 0.0f;
		SeeThrough = IsUnderAWarning() ? SeenThroughAWarning : 0.0f;
	}
}

bool UCataclysmGraspingArms::IsUnderAWarning() const
{
	// AN ENEMY'S WARNING MUST NEVER BE HIDDEN, and it lies lower than an arm is thick: where one reaches among them they are seen through.
	const FVector Here = GetComponentLocation();
	for (TActorIterator<ACataclysmTelegraphMarker> It(GetWorld()); It; ++It)
	{
		const FBox Drawn = It->GetComponentsBoundingBox(/*bNonColliding=*/true);
		if (Drawn.IsValid && Drawn.ComputeSquaredDistanceToPoint(FVector(Here.X, Here.Y, Drawn.GetCenter().Z)) < FMath::Square(ReachCm))
		{
			return true;
		}
	}
	return false;
}

bool UCataclysmGraspingArms::TryToShow()
{
	if (Meshes.Num() > 0)
	{
		return true;
	}
	UStaticMesh* Model = FCataclysmReadyAssets::Get<UStaticMesh>(ModelPath);
	UMaterialInterface* Skin = FCataclysmReadyAssets::Get<UMaterialInterface>(MaterialPath);
	if (!Model || !Skin)
	{
		return false;
	}
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(GetOwner());
		Mesh->SetStaticMesh(Model);
		Mesh->SetMaterial(0, Skin);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetReceivesDecals(false);
		Mesh->SetupAttachment(this);
		Mesh->RegisterComponent();
		Meshes.Add(Mesh);
	}
	return true;
}

void UCataclysmGraspingArms::Show()
{
	using namespace CataclysmGraspingArmsFile;
	if (!TryToShow())
	{
		return;
	}
	// IN THIS ORDER, which `NUMBERS` in `tools/generate_grasping_arms.py` names: three for each point but the root, then what is packed: the
	// root; the middle of what it winds round; how thick, how alive, how far seen through; its own number and how much it winds; and how far
	// every second point went since the last picture.
	FVector Feet = FVector::ZeroVector;
	FeetOfTheHeld(Feet);
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		FCataclysmGraspingArm& One = Arms[Index];
		TArray<float, TInlineAllocator<36>> Told;
		for (int32 Point = 1; Point < FCataclysmGraspingArm::Points; ++Point)
		{
			Told.Append({static_cast<float>(One.At[Point].X), static_cast<float>(One.At[Point].Y), static_cast<float>(One.At[Point].Z)});
		}
		Told.Append({TwoInOne(One.At[0]), TwoInOne(Feet), ThreeInOne(One.ThickCm / ThickestCm, Alive, SeeThrough), ThreeInOne(One.Own, One.Winds, 0.0)});
		for (int32 Point = 3; Point < FCataclysmGraspingArm::Points; Point += 2)
		{
			// IN QUARTERS OF A CENTIMETRE FROM 127, so that what lies still is told as exactly that.
			const FVector Went = (FVector(127.0) + 4.0 * (bShown ? One.At[Point] - One.Shown[Point] : FVector::ZeroVector)) / 255.0;
			Told.Add(ThreeInOne(Went.X, Went.Y, Went.Z));
		}
		Told.Add(0.0f);
		check(Told.Num() == FCustomPrimitiveData::NumCustomPrimitiveDataFloats);
		for (int32 Point = 0; Point < FCataclysmGraspingArm::Points; ++Point)
		{
			One.Shown[Point] = One.At[Point];
		}
		for (int32 At = 0; At < Told.Num(); At += 4)
		{
			Meshes[Index]->SetCustomPrimitiveDataVector4f(At, FVector4f(Told[At], Told[At + 1], Told[At + 2], Told[At + 3]));
		}
	}
	bShown = true;
}

void UCataclysmGraspingArms::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AActor* Who = Watches.Get();
	const bool bNear = Who && FVector::Dist2D(Who->GetActorLocation(), GetComponentLocation()) <= WorksWithinCm;
	const float Every = bNear ? 0.0f : CataclysmGraspingArmsFile::WorksSeldomSeconds;
	const bool bChanges = GetComponentTickInterval() != Every;
	if (bChanges)
	{
		SetComponentTickInterval(Every);
	}
	if (bNear)
	{
		Advance(DeltaTime);
	}
	if (bNear || bChanges)
	{
		// ALSO ONCE WHEN THEY STOP, so that the last thing told is that they do not move.
		Show();
	}
}
