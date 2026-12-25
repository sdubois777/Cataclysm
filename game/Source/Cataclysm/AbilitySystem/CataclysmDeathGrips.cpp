// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathGrips.h"

#include "AbilitySystem/CataclysmDeathLookParts.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

const FName FCataclysmDeathGrips::Tow(TEXT("Tow"));

namespace CataclysmDeathGripsFile
{
	using ESign = ECataclysmDeathSign;

	/** The body for which each model is as large as it was made. */
	constexpr double ManCm = 180.0;

	FCataclysmModelPiece PartOf(ESign Sign, float Seconds, int32 Which = 0)
	{
		FCataclysmModelPiece Piece;
		Piece.Model = FCataclysmDeathSigns::ModelOf(Sign, Which);
		Piece.Material = FCataclysmDeathSigns::MaterialOf(Sign);
		Piece.Seconds = Seconds;
		return Piece;
	}

	/** How many hundredths of its size something on this body has. */
	float LargeOn(const AActor& Body)
	{
		return 100.0f * static_cast<float>(FMath::Clamp(CataclysmDeathLookParts::HeightOf(&Body) / ManCm, 0.6, 2.4));
	}

	double ThickOf(const AActor& Body)
	{
		return FMath::Max(20.0, static_cast<double>(Body.GetSimpleCollisionRadius()));
	}

	/** Level, from the body toward a place; ahead of it when that is where it stands. */
	FVector SideToward(const AActor& Body, const FVector& From)
	{
		return (From - FCataclysmBodySlide::SeenAt(Body)).GetSafeNormal2D(UE_KINDA_SMALL_NUMBER, Body.GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector));
	}

	/** Goes along with the body as it is seen, and does not turn with it: what pulls at it comes from one side. */
	FCataclysmModelHold With(const AActor& Body)
	{
		FCataclysmModelHold Holds;
		Holds.On = FCataclysmBodySlide::HangsOn(Body);
		Holds.bKeepsItsDirection = true;
		return Holds;
	}

	/** The pieces of one chain or rope along `Turned`'s X, as long as the longest it will be. */
	void AddTow(TArray<FCataclysmModelPiece>& Pieces, const FVector& From, const FQuat& Turned, float LongestCm, float Seconds, bool bRope)
	{
		constexpr float PieceCm = 100.0f;
		for (float Begins = 0.0f; Begins < LongestCm; Begins += PieceCm)
		{
			FCataclysmModelPiece& Piece = Pieces.Add_GetRef(PartOf(ESign::Tow, Seconds, bRope ? 1 : 0));
			Piece.Stands = FTransform(Turned, From + Turned.GetForwardVector() * Begins);
			Piece.LengthCm = PieceCm;
			Piece.SizeCm = 0.0f;
			Piece.Bend = Begins;
		}
	}
}

namespace CataclysmDeathGripsFile
{
	/** `Pieces` on an enemy, and a rope or a chain from `Ends` to where it is pulled to. */
	ACataclysmModelLook* HeldBy(const AActor& User, const AActor& Enemy, TArray<FCataclysmModelPiece>& Pieces, const FVector& Ends, const FVector& PulledTo, float Seconds, bool bRope)
	{
		const float Long = static_cast<float>(FVector::Dist(Ends, PulledTo));
		AddTow(Pieces, Ends, (PulledTo - Ends).ToOrientationQuat(), Long, Seconds, bRope);
		ACataclysmModelLook* Look = ACataclysmModelLook::Show(User, Pieces, With(Enemy));
		if (Look)
		{
			FCataclysmDeathGrips::TowIs(*Look, Long, 0.0f, 4.0f);
		}
		return Look;
	}
}

ACataclysmModelLook* FCataclysmDeathGrips::StalksRoundTheFist(const AActor& User, const ACharacter& Body, bool bLeft)
{
	using namespace CataclysmDeathGripsFile;
	constexpr float GrowsSeconds = 0.45f;
	/** From the wrist to the middle of the fist. */
	constexpr double FistCm = 9.0;
	USkeletalMeshComponent* Mesh = Body.GetMesh();
	const FName Hand = FCataclysmBodyBones::Find(Mesh, bLeft ? ECataclysmBodyPart::LeftHand : ECataclysmBodyPart::RightHand);
	if (Hand.IsNone())
	{
		return nullptr;
	}
	const FVector Wrist = Mesh->GetSocketLocation(Hand);
	const FName Arm = Mesh->GetParentBone(Hand);
	// ALONG THE FOREARM, which every body's bones tell; the hand of a fist goes on in its line.
	const FVector Along = (Wrist - Mesh->GetSocketLocation(Arm)).GetSafeNormal(UE_SMALL_NUMBER, Body.GetActorForwardVector());
	FCataclysmModelPiece Stalks = PartOf(ESign::Stalks, 0.0f);
	Stalks.Stands = FTransform(FRotationMatrix::MakeFromXZ(Along, FVector::UpVector).ToQuat(), Wrist + Along * FistCm);
	Stalks.LengthCm = LargeOn(Body);
	Stalks.SizeCm = GrowsSeconds;
	FCataclysmModelHold Holds;
	Holds.On = Mesh;
	Holds.Bone = Hand;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Stalks, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGrips::StalksOutOf(const AActor& User, const AActor& Enemy, const FVector& From)
{
	using namespace CataclysmDeathGripsFile;
	constexpr float BreaksOutSeconds = 0.12f;
	const FVector Out = SideToward(Enemy, From);
	FCataclysmModelPiece Stalks = PartOf(ESign::Stalks, 0.0f, 1);
	// UPWARD A LITTLE, or the camera over them sees only their tips.
	Stalks.Stands = FTransform(FRotationMatrix::MakeFromXZ(Out + FVector(0.0, 0.0, 0.45), FVector::UpVector).ToQuat(), FCataclysmBodySlide::ChestSeenAt(Enemy) + Out * ThickOf(Enemy) * 0.45);
	Stalks.LengthCm = LargeOn(Enemy);
	Stalks.SizeCm = BreaksOutSeconds;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Stalks, 1), With(Enemy));
}

ACataclysmModelLook* FCataclysmDeathGrips::StalksRound(const AActor& User, const AActor& Enemy)
{
	using namespace CataclysmDeathGripsFile;
	constexpr float GrowsSeconds = 0.5f;
	/** The first comes as the crumbs of `NS_Death_Hemlock_Goes` are there. */
	constexpr float ArrivesSeconds = 0.4f;
	constexpr double Shares[] = {-0.30, -0.12, 0.05, 0.20, 0.32};
	static_assert(UE_ARRAY_COUNT(Shares) == StalksRoundIt);
	const FVector Middle = FCataclysmBodySlide::SeenAt(Enemy);
	const double High = CataclysmDeathLookParts::HeightOf(&Enemy);
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 0; Index < StalksRoundIt; ++Index)
	{
		// THEY WIND UP ROUND IT: each stands a third of the way further round and higher than the one before.
		const FVector Out = FRotator(0.0, Enemy.GetActorRotation().Yaw + 130.0 * Index, 0.0).Vector();
		const FVector Beside = FVector::CrossProduct(FVector::UpVector, Out);
		FCataclysmModelPiece& Stalks = Pieces.Add_GetRef(PartOf(ESign::Stalks, 0.0f, 1));
		Stalks.Stands = FTransform(FRotationMatrix::MakeFromXZ(Out * 0.6 + Beside * 0.6 + FVector(0.0, 0.0, 0.5), Out).ToQuat(),
								   Middle + Out * ThickOf(Enemy) * 0.55 + FVector(0.0, 0.0, High * Shares[Index]));
		Stalks.LengthCm = LargeOn(Enemy) * 1.15f;
		Stalks.SizeCm = GrowsSeconds;
		Stalks.LateSeconds = ArrivesSeconds + 0.09f * Index;
	}
	FCataclysmModelHold Holds;
	Holds.On = FCataclysmBodySlide::HangsOn(Enemy);
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

ACataclysmModelLook* FCataclysmDeathGrips::PrintOn(const AActor& User, const AActor& Enemy, const FVector& From)
{
	using namespace CataclysmDeathGripsFile;
	const FVector Out = SideToward(Enemy, From);
	/** The model's deepest place lies so far behind the skin, and no body has a hole there. */
	constexpr double DeepCm = 2.0;
	FCataclysmModelPiece Print = PartOf(ESign::Print, 0.0f);
	Print.Stands = FTransform(FRotationMatrix::MakeFromXZ(Out + FVector(0.0, 0.0, 0.25), FVector::UpVector).ToQuat(), FCataclysmBodySlide::ChestSeenAt(Enemy) + Out * (ThickOf(Enemy) * 0.62 + DeepCm));
	Print.LengthCm = LargeOn(Enemy);
	// IT IS IN THE SKIN, so it turns with the body.
	FCataclysmModelHold Holds;
	Holds.On = FCataclysmBodySlide::HangsOn(Enemy);
	return ACataclysmModelLook::Show(User, MakeArrayView(&Print, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGrips::VialOn(const AActor& User, USceneComponent& Flies, bool bBroken)
{
	using namespace CataclysmDeathGripsFile;
	/** ONE AND A HALF TIMES AS LARGE as it would be, or nobody sees it fly. */
	constexpr float Hundredths = 150.0f;
	constexpr float RadiansPerSecond = 17.0f;
	FCataclysmModelPiece Vial = PartOf(ESign::Vial, 0.0f);
	Vial.Stands = FTransform(FRotator(0.0, Flies.GetComponentRotation().Yaw, 0.0), Flies.GetComponentLocation());
	Vial.LengthCm = Hundredths;
	Vial.SizeCm = RadiansPerSecond;
	// ONLY ITS NECK IS LEFT.
	Vial.Bend = bBroken ? 1.0f : 0.0f;
	FCataclysmModelHold Holds;
	Holds.On = &Flies;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Vial, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGrips::Lash(const AActor& User, const FVector& From, const FVector& Toward, float LongCm, float HalfDegrees, bool bHooks, const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathGripsFile;
	/** As long as the model is. A longer lash is thicker too, but less so. */
	constexpr float MadeAtCm = 400.0f;
	FCataclysmModelPiece Spine = PartOf(ESign::Lash, LashSeconds, bHooks ? 1 : 0);
	const FVector Level = (Toward - From).GetSafeNormal2D(UE_KINDA_SMALL_NUMBER, User.GetActorForwardVector());
	Spine.Stands = FTransform(Level.ToOrientationQuat(), From);
	Spine.LengthCm = LongCm;
	Spine.SizeCm = 100.0f * FMath::Clamp(LongCm / MadeAtCm, 0.6f, 1.6f);
	Spine.Bend = FMath::DegreesToRadians(HalfDegrees);
	return ACataclysmModelLook::Show(User, MakeArrayView(&Spine, 1), Holds);
}

ACataclysmModelLook* FCataclysmDeathGrips::HandGrips(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** From the wrist to the middle of what it holds, on a man. */
	constexpr double WristCm = 30.0;
	const FVector Out = SideToward(Enemy, From);
	const FVector Chest = FCataclysmBodySlide::ChestSeenAt(Enemy);
	const float Large = LargeOn(Enemy) * 1.25f;
	const FVector Wrist = Chest + Out * WristCm * Large / 100.0;
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece& Hand = Pieces.Add_GetRef(PartOf(ESign::Grasp, Seconds));
	Hand.Stands = FTransform((-Out).ToOrientationQuat(), Wrist);
	Hand.LengthCm = Large;
	return HeldBy(User, Enemy, Pieces, Wrist, From, Seconds, /*bRope=*/true);
}

ACataclysmModelLook* FCataclysmDeathGrips::HandHangsFrom(const AActor& User, const ACharacter& Body, bool bLeft)
{
	using namespace CataclysmDeathGripsFile;
	constexpr float Hundredths = 55.0f;
	constexpr float RopeCm = 26.0f;
	USkeletalMeshComponent* Mesh = Body.GetMesh();
	const FName Hand = FCataclysmBodyBones::Find(Mesh, bLeft ? ECataclysmBodyPart::LeftHand : ECataclysmBodyPart::RightHand);
	if (Hand.IsNone())
	{
		return nullptr;
	}
	const FQuat Down = FRotationMatrix::MakeFromXZ(FVector::DownVector, Body.GetActorForwardVector()).ToQuat();
	const FVector From = Mesh->GetSocketLocation(Hand);
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece& Bones = Pieces.Add_GetRef(PartOf(ESign::Grasp, 0.0f));
	Bones.Stands = FTransform(Down, From + FVector::DownVector * RopeCm);
	Bones.LengthCm = Hundredths;
	AddTow(Pieces, From, Down, RopeCm, 0.0f, /*bRope=*/true);
	FCataclysmModelHold Holds;
	Holds.On = Mesh;
	Holds.Bone = Hand;
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(User, Pieces, Holds);
	if (Look)
	{
		TowIs(*Look, RopeCm, 0.0f, 0.0f);
	}
	return Look;
}

ACataclysmModelLook* FCataclysmDeathGrips::CollarOn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** The model is 40 cm wide inside. A neck is narrower, and shoulders are not. */
	constexpr float OfTheModel = 0.62f;
	constexpr double NeckShare = 0.30;
	/** From the middle of the collar to its hinge. */
	constexpr double HingeCm = 24.0;
	const FVector Out = SideToward(Enemy, From);
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece& Collar = Pieces.Add_GetRef(PartOf(ESign::Collar, Seconds));
	const USkeletalMeshComponent* Mesh = nullptr;
	if (const ACharacter* Body = Cast<ACharacter>(&Enemy))
	{
		Mesh = Body->GetMesh();
	}
	FVector Neck = FCataclysmBodySlide::SeenAt(Enemy) + FVector(0.0, 0.0, CataclysmDeathLookParts::HeightOf(&Enemy) * NeckShare);
	if (const FName Head = Mesh ? FCataclysmBodyBones::Find(Mesh, ECataclysmBodyPart::Head) : FName(); !Head.IsNone())
	{
		Neck = Mesh->GetSocketLocation(Head) - FVector(0.0, 0.0, CataclysmDeathLookParts::HeightOf(&Enemy) * 0.05);
	}
	Collar.Stands = FTransform((-Out).ToOrientationQuat(), Neck);
	Collar.LengthCm = LargeOn(Enemy) * OfTheModel;
	const FVector Hinge = Neck + Out * HingeCm * Collar.LengthCm / 100.0;
	return HeldBy(User, Enemy, Pieces, Hinge, From, Seconds, /*bRope=*/false);
}

ACataclysmModelLook* FCataclysmDeathGrips::CollarFlies(const AActor& User, const FVector& At, const FVector& Goes, float LongestCm)
{
	using namespace CataclysmDeathGripsFile;
	const FVector Way = Goes.GetSafeNormal(UE_SMALL_NUMBER, User.GetActorForwardVector());
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece& Collar = Pieces.Add_GetRef(PartOf(ESign::Collar, 0.0f));
	Collar.Stands = FTransform(Way.ToOrientationQuat(), At);
	Collar.LengthCm = 90.0f;
	Collar.SizeCm = 1.0f;
	AddTow(Pieces, At - Way * 20.0, (-Way).ToOrientationQuat(), LongestCm, 0.0f, /*bRope=*/false);
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(User, Pieces);
	if (Look)
	{
		TowIs(*Look, 1.0f, 0.0f, 5.0f);
	}
	return Look;
}

ACataclysmModelLook* FCataclysmDeathGrips::CollarsAllRound(const AActor& User, const FVector& Middle, int32 HowMany, float LongestCm)
{
	using namespace CataclysmDeathGripsFile;
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 0; Index < HowMany; ++Index)
	{
		const FQuat Out = FRotator(0.0, User.GetActorRotation().Yaw + 360.0 * Index / FMath::Max(HowMany, 1), 0.0).Quaternion();
		FCataclysmModelPiece& Collar = Pieces.Add_GetRef(PartOf(ESign::Collar, 0.0f));
		Collar.Stands = FTransform(Out, Middle);
		Collar.LengthCm = 90.0f;
		Collar.SizeCm = Collar.Bend = 1.0f;
		AddTow(Pieces, Middle, Out, LongestCm, 0.0f, /*bRope=*/false);
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathGrips::TowBetween(const AActor& User, const FVector& From, const FVector& To, float Seconds, bool bRope)
{
	using namespace CataclysmDeathGripsFile;
	const float Long = static_cast<float>(FVector::Dist(From, To));
	if (Long < 20.0f)
	{
		return nullptr;
	}
	TArray<FCataclysmModelPiece> Pieces;
	AddTow(Pieces, From, (To - From).ToOrientationQuat(), Long, Seconds, bRope);
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(User, Pieces);
	if (Look)
	{
		TowIs(*Look, Long, 0.0f, 4.0f);
	}
	return Look;
}

void FCataclysmDeathGrips::TowKeepsUp(ACataclysmModelLook& Look, const AActor& Enemy, const FVector& PulledTo)
{
	const double Away = FVector::Dist2D(FCataclysmBodySlide::SeenAt(Enemy), PulledTo) - CataclysmDeathGripsFile::ThickOf(Enemy);
	TowIs(Look, static_cast<float>(FMath::Max(1.0, Away)), 0.0f, 4.0f);
}

void FCataclysmDeathGrips::TowIs(ACataclysmModelLook& Look, float LongCm, float ArchCm, float TremblesCm)
{
	Look.Paint(Tow, FLinearColor(LongCm, ArchCm, TremblesCm, 0.0f));
}

ACataclysmModelLook* FCataclysmDeathGrips::NooseShuts(const AActor& User, const FVector& Middle, float FromCm, float ToCm, float ShutsSeconds, float Seconds, float LateSeconds)
{
	using namespace CataclysmDeathGripsFile;
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(NoosePieces);
	for (int32 Index = 0; Index < NoosePieces; ++Index)
	{
		FCataclysmModelPiece& Rope = Pieces.Add_GetRef(PartOf(ESign::Noose, Seconds));
		Rope.Stands = FTransform(Middle);
		Rope.OverTheFloorCm = 0.0f;
		Rope.Own = static_cast<float>(Index) / NoosePieces;
		Rope.LengthCm = FromCm;
		Rope.SizeCm = ToCm;
		Rope.Bend = ShutsSeconds;
		Rope.LateSeconds = LateSeconds;
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathGrips::GreatHookIn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** Along its shank, from the ring to the bend: `HookCm` in `CataclysmDeathGraves.cpp`. */
	constexpr double RingToBendCm = 28.0;
	/** It reaches from before the enemy over its shoulder into its back, and is about as long as that one is tall. */
	const double High = CataclysmDeathLookParts::HeightOf(&Enemy);
	const double Larger = High * 0.75 / RingToBendCm;
	const FVector Out = SideToward(Enemy, From);
	const FVector Bend = FCataclysmBodySlide::ChestSeenAt(Enemy) - Out * ThickOf(Enemy) * 0.7;
	const FVector Shank = (Out + FVector(0.0, 0.0, 0.55)).GetSafeNormal();
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece& Hook = Pieces.Add_GetRef(PartOf(ESign::GreatHook, Seconds));
	const FVector Ring = Bend + Shank * RingToBendCm * Larger;
	Hook.Stands = FTransform((-Shank).ToOrientationQuat(), Ring);
	Hook.LengthCm = static_cast<float>(100.0 * Larger);
	return HeldBy(User, Enemy, Pieces, Ring, From, Seconds, /*bRope=*/true);
}
