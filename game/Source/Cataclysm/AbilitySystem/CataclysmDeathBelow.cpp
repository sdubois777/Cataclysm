// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathBelow.h"

#include "AbilitySystem/CataclysmSkillBodies.h"
#include "Character/CataclysmBodyBones.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Algo/MinElement.h"
#include "GameFramework/Character.h"

const FName FCataclysmDeathBelow::More(TEXT("More"));

namespace CataclysmDeathBelowFile
{
	using ESign = ECataclysmDeathSign;

	FCataclysmModelPiece PartOf(ESign Sign, float Seconds)
	{
		FCataclysmModelPiece Piece;
		Piece.Model = FCataclysmDeathSigns::ModelOf(Sign);
		Piece.Material = FCataclysmDeathSigns::MaterialOf(Sign);
		Piece.Seconds = Seconds;
		return Piece;
	}

	double FeetOf(const AActor& Body)
	{
		return Body.GetActorLocation().Z - Body.GetSimpleCollisionHalfHeight();
	}
}

int32 FCataclysmDeathBelow::ArmsFor(float RadiusCm)
{
	/** As large as Grasping Dead's row states: there all of them come. */
	constexpr float WholeAtCm = 500.0f;
	return FMath::Clamp(FMath::RoundToInt32(MostArms * FMath::Square(RadiusCm / WholeAtCm)), 6, MostArms);
}

ACataclysmModelLook* FCataclysmDeathBelow::ArmsReach(const AActor& User, const FVector& Middle, float RadiusCm, float Seconds, TConstArrayView<FVector> Legs)
{
	using namespace CataclysmDeathBelowFile;
	/** Between one and the next, as the seeds of a sunflower lie: the circle is filled evenly and shows no rows. */
	constexpr double GoldenDegrees = 137.508;
	constexpr float HighCm = 75.0f;
	/** Beside the legs and not all in one line at them. */
	constexpr double BesideDegrees = 12.0;
	constexpr double WithNobodyDegrees = 50.0;
	/** They do not all come at once. */
	constexpr float LastComesAfterSeconds = 0.16f;
	const int32 Count = ArmsFor(RadiusCm);
	const float Larger = FMath::Clamp(FMath::Sqrt(RadiusCm / 500.0f), 0.8f, 1.3f);
	const double TurnedBy = FMath::FRandRange(0.0, 360.0);
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// THE OUTERMOST STAND AT THE EDGE of what is struck, and none beyond it.
		const double Out = RadiusCm * 0.97 * FMath::Sqrt((Index + 0.5) / Count);
		const FVector Side = FRotator(0.0, TurnedBy + GoldenDegrees * Index, 0.0).Vector();
		FCataclysmModelPiece& Arm = Pieces.Add_GetRef(PartOf(ESign::DeadArm, Seconds));
		const FVector Comes = Middle + Side * Out;
		// TOWARD THE LEGS IT REACHES FOR; where nobody stands toward the middle, more or less.
		const FVector* Nearest = Algo::MinElementBy(Legs, [&Comes](const FVector& One) { return FVector::DistSquared2D(One, Comes); });
		const FVector Way = ((Nearest ? *Nearest : Middle) - Comes).GetSafeNormal2D(UE_SMALL_NUMBER, -Side);
		const double Beside = Nearest ? BesideDegrees : WithNobodyDegrees;
		Arm.Stands = FTransform(FRotator(0.0, Way.Rotation().Yaw + FMath::FRandRange(-Beside, Beside), 0.0), Comes);
		Arm.OverTheFloorCm = 0.0f;
		Arm.LateSeconds = FMath::FRandRange(0.0f, LastComesAfterSeconds);
		Arm.LengthCm = HighCm * Larger * FMath::FRandRange(0.8f, 1.2f);
		Arm.SizeCm = FMath::FRandRange(LeansAtLeastDegrees, LeansAtMostDegrees);
		Arm.bCastsShadow = true;
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathBelow::HandsRoundTheLegs(const AActor& User, const ACharacter& Enemy)
{
	using namespace CataclysmDeathBelowFile;
	constexpr double AnkleShare = 0.07;
	constexpr double KneeShare = 0.24;
	constexpr float EachLaterSeconds = 0.05f;
	/** The body for which the model's hand is as large as a man's. */
	constexpr float ManCm = 180.0f;
	const float High = FMath::Max(80.0f, 2.0f * Enemy.GetSimpleCollisionHalfHeight());
	const USkeletalMeshComponent* Body = Enemy.GetMesh();
	const double Turned = FMath::FRandRange(0.0, 360.0);
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 0; Index < Hands; ++Index)
	{
		// TWO AT THE ANKLES AND ONE HIGHER UP, each from another side.
		const bool bLeft = Index != 1;
		const FName Leg = FCataclysmBodyBones::Find(Body, bLeft ? ECataclysmBodyPart::LeftFoot : ECataclysmBodyPart::RightFoot);
		const FVector Beside = Enemy.GetActorRightVector() * (bLeft ? -0.4 : 0.4) * Enemy.GetSimpleCollisionRadius();
		FVector At = Leg.IsNone() ? Enemy.GetActorLocation() + Beside : Body->GetBoneLocation(Leg);
		At.Z = FeetOf(Enemy) + High * (Index == 2 ? KneeShare : AnkleShare);
		FCataclysmModelPiece& Hand = Pieces.Add_GetRef(PartOf(ESign::DeadHand, 0.0f));
		Hand.Stands = FTransform(FRotator(0.0, Turned + 120.0 * Index + FMath::FRandRange(-20.0, 20.0), 0.0), At);
		Hand.LateSeconds = Index * EachLaterSeconds;
		Hand.LengthCm = 100.0f * FMath::Clamp(High / ManCm, 0.7f, 2.0f);
	}
	FCataclysmModelHold Holds;
	Holds.On = Enemy.GetRootComponent();
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

ACataclysmModelLook* FCataclysmDeathBelow::ArmsPassOn(const AActor& User, const FVector& From, const FVector& To, float OverSeconds)
{
	using namespace CataclysmDeathBelowFile;
	constexpr double EachCm = 95.0;
	constexpr float StaysSeconds = 0.75f;
	constexpr float HighCm = 68.0f;
	const FVector Way = To - From;
	const double Far = Way.Size2D();
	const int32 Count = FMath::Clamp(FMath::RoundToInt32(Far / EachCm), 1, 8);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Way.GetSafeNormal2D());
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Share = (Index + 0.5) / Count;
		FCataclysmModelPiece& Arm = Pieces.Add_GetRef(PartOf(ESign::DeadArm, StaysSeconds));
		// ON EITHER SIDE OF THE WAY IN TURN, and each comes as the body is there.
		Arm.Stands = FTransform(Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), From + Way * Share + Side * (Index % 2 ? 26.0 : -26.0));
		Arm.OverTheFloorCm = 0.0f;
		Arm.LateSeconds = static_cast<float>(OverSeconds * Share * 0.8);
		Arm.LengthCm = HighCm;
		Arm.SizeCm = 0.0f;
		Arm.Bend = 1.0f;
		Arm.bCastsShadow = true;
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathBelow::LengthOfLance(const AActor& User, const FVector& From, const FVector& To, float StrikesToEachSideCm, float ThickCm, float Seconds)
{
	const FVector Way = To - From;
	if (Way.Size2D() < 20.0)
	{
		return nullptr;
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Way.GetSafeNormal2D());
	TArray<FCataclysmDeathSignAsk, TInlineAllocator<3>> Asks;
	const auto Bones = [&Asks, Seconds](const FVector& At, const FVector& Toward, float Thick, float High, float Late)
	{
		FCataclysmDeathSignAsk& Ask = Asks.AddDefaulted_GetRef();
		Ask.Sign = ECataclysmDeathSign::Bones;
		Ask.At = At;
		Ask.Toward = Toward;
		Ask.SizeCm = Thick;
		Ask.HighCm = High;
		Ask.Seconds = Seconds;
		Ask.LateSeconds = Late;
	};
	// THE SHAFT, a little longer than its part of the way, so that the next length begins inside it.
	Bones(From, To + Way * 0.18, ThickCm, ThickCm * 2.1f, 0.0f);
	// AND A SPLINTER ON EITHER SIDE, whose point is as far out as the lance strikes.
	for (const double Out : {-1.0, 1.0})
	{
		const double Shifted = FMath::FRandRange(0.0, 0.35);
		Bones(From + Way * Shifted + Side * Out * ThickCm * 0.6, From + Way * (Shifted + 0.62) + Side * Out * FMath::Max(StrikesToEachSideCm * 0.95, ThickCm * 1.2), ThickCm * 0.42f,
			  ThickCm * 1.7f, 0.03f);
	}
	return FCataclysmDeathSigns::Show(User, Asks);
}

ACataclysmModelLook* FCataclysmDeathBelow::WraithOn(const AActor& User, USceneComponent& On, float HighCm, float Speed)
{
	using namespace CataclysmDeathBelowFile;
	const AActor* Wearer = On.GetOwner();
	const FVector Middle = Wearer ? Wearer->GetActorLocation() : On.GetComponentLocation();
	FCataclysmModelPiece Cloth = PartOf(ESign::Wraith, 0.0f);
	Cloth.Stands = FTransform(FRotator(0.0, Wearer ? Wearer->GetActorRotation().Yaw : 0.0, 0.0), FVector(Middle.X, Middle.Y, Wearer ? FeetOf(*Wearer) : Middle.Z));
	Cloth.LengthCm = HighCm;
	Cloth.SizeCm = FMath::Clamp(Speed, 0.0f, 1.0f);
	Cloth.bCastsShadow = true;
	FCataclysmModelHold Holds;
	Holds.On = &On;
	// IT LETS GO OF WHOEVER WORE IT and lies where it fell.
	Holds.bStaysWhereItEnds = true;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Cloth, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathBelow::GravesRun(const AActor& User, const FVector& From, const FVector& To, float OverSeconds)
{
	using namespace CataclysmDeathBelowFile;
	constexpr double EachCm = 120.0;
	constexpr float StaysSeconds = 0.8f;
	const FVector Way = To - From;
	const int32 Count = FMath::Clamp(FMath::RoundToInt32(Way.Size2D() / EachCm), 1, 9);
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Share = (Index + 0.5) / Count;
		FCataclysmModelPiece& Grave = Pieces.Add_GetRef(PartOf(ESign::Earth, StaysSeconds));
		Grave.Stands = FTransform(Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), From + Way * Share);
		Grave.OverTheFloorCm = 0.0f;
		Grave.LateSeconds = static_cast<float>(OverSeconds * Share);
		Grave.LengthCm = 104.0f;
		Grave.SizeCm = 34.0f;
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathBelow::MouthOn(const AActor& User, USceneComponent& On, const FVector& At, const FVector& Along, const FVector& Out, float LongCm)
{
	using namespace CataclysmDeathBelowFile;
	FCataclysmModelPiece Mouth = PartOf(ESign::Earth, 0.0f);
	Mouth.Stands = FTransform(FRotationMatrix::MakeFromZX(Out, Along).ToQuat(), At);
	Mouth.LengthCm = LongCm;
	Mouth.SizeCm = LongCm * 0.5f;
	// THE KIND WITH A BLACK MIDDLE AND A RIM: a grave.
	Mouth.Bend = 0.0f;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Mouth, 1), {&On});
}

ACataclysmModelLook* FCataclysmDeathBelow::IciclesOn(const ACharacter& Holder, UStaticMeshComponent& Blade)
{
	using namespace CataclysmDeathBelowFile;
	/** From the hand on: the guard lies before it. Less than the whole, so that the last hangs on the blade and not at its point. */
	constexpr double BeginsShare = 0.17;
	constexpr double EndsShare = 0.95;
	/** The roots are in the steel. */
	constexpr double OfTheHalfWidth = 0.75;
	if (!Blade.GetStaticMesh())
	{
		return nullptr;
	}
	const FBox Whole = Blade.GetStaticMesh()->GetBoundingBox();
	const bool bWideAlongX = Whole.GetSize().X >= Whole.GetSize().Y;
	const double Hand = Blade.GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	const double Striking = FCataclysmSkillBodies::StrikingEndCm(Blade);
	const FTransform& In = Blade.GetComponentTransform();
	const FVector Across = In.TransformVectorNoScale(bWideAlongX ? FVector::ForwardVector : FVector::RightVector);
	// ON THE EDGE THAT IS THE LOWER ONE NOW. They are frozen there, and go round with the blade.
	const double Down = Across.Z > 0.0 ? -1.0 : 1.0;
	const auto OnTheEdge = [&](double Share)
	{
		FVector At = Whole.GetCenter();
		At.Z = Hand + Striking * Share;
		(bWideAlongX ? At.X : At.Y) += Down * OfTheHalfWidth * (bWideAlongX ? Whole.GetExtent().X : Whole.GetExtent().Y);
		return In.TransformPosition(At);
	};
	const FVector Begins = OnTheEdge(BeginsShare);
	const FVector Ends = OnTheEdge(EndsShare);
	FCataclysmModelPiece Row = PartOf(ESign::Icicles, 0.0f);
	Row.Stands = FTransform(FRotationMatrix::MakeFromXZ(Ends - Begins, Across * -Down).ToQuat(), Begins);
	Row.LengthCm = static_cast<float>(FVector::Dist(Begins, Ends));
	FCataclysmModelHold Holds;
	Holds.On = &Blade;
	return ACataclysmModelLook::Show(Holder, MakeArrayView(&Row, 1), Holds);
}

void FCataclysmDeathBelow::HangIcicles(ACataclysmModelLook& Row, int32 MoreOfThem, float NewestAtSeconds, float LongPercent)
{
	Row.Paint(More, FLinearColor(static_cast<float>(FMath::Clamp(MoreOfThem, 0, MostMoreIcicles)), NewestAtSeconds, LongPercent));
}
