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
	/** So much larger the stalks on an enemy are: about 45 cm on a man, out of whose outline they have to stand. */
	constexpr float LargerOnABody = 1.5f;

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
		/** A piece of the model is 100 cm long. Its links are drawn as much longer as they are thicker: `TOWED` in `tools/generate_death_signs.py`. */
		constexpr float PieceCm = 160.0f;
		for (float Begins = 0.0f; Begins < LongestCm; Begins += PieceCm)
		{
			FCataclysmModelPiece& Piece = Pieces.Add_GetRef(PartOf(ESign::Tow, Seconds, bRope ? 1 : 0));
			Piece.Stands = FTransform(Turned, From + Turned.GetForwardVector() * Begins);
			Piece.LengthCm = PieceCm;
			// WHICH OF THE TWO IT IS, because both wear one material.
			Piece.SizeCm = bRope ? 1.0f : 0.0f;
			Piece.Bend = Begins;
		}
	}
}

namespace CataclysmDeathGripsFile
{
	/** `Pieces` on an enemy, and a rope or a chain of its own from `From` to `Ends` on them. OF ITS OWN, because its other end is in a hand that moves. */
	FCataclysmDeathHold HeldBy(const AActor& User, TConstArrayView<FCataclysmModelPiece> Pieces, const FCataclysmModelHold& Holds, const FVector& Ends, const FVector& From, float Seconds, bool bRope)
	{
		/** The hand draws back while the body is still far. */
		constexpr float SpareCm = 150.0f;
		FCataclysmDeathHold Made;
		Made.Holds = ACataclysmModelLook::Show(User, Pieces, Holds);
		if (!Made.Holds.IsValid())
		{
			return Made;
		}
		Made.EndsOffIt = Ends - Made.Holds->GetActorLocation();
		const FVector Way = Ends - From;
		Made.Began = Way.ToOrientationQuat();
		TArray<FCataclysmModelPiece> Tow;
		AddTow(Tow, From, Made.Began, static_cast<float>(Way.Size()) + SpareCm, Seconds, bRope);
		Made.Tow = ACataclysmModelLook::Show(User, Tow);
		FCataclysmDeathGrips::TowKeepsUp(Made, From);
		return Made;
	}

	/** A place on the skin of an enemy's trunk, and the bone it goes with. */
	struct FOnTheSkin
	{
		FVector At;
		FCataclysmModelHold Holds;
	};

	/**
	 * WHERE A HAND FROM `Out` TOUCHES THE TRUNK. The capsule says how much room a body takes and not where its chest is: a print at its edge hung in the air beside
	 * a creature on four legs (seen 2026-12-25). An arm or a leg in the way is not the trunk; then, and without a body of bones, it is the chest as the capsule has it.
	 */
	FOnTheSkin SkinToward(const AActor& Enemy, const FVector& Out)
	{
		constexpr ECataclysmBodyPart Limbs[] = {ECataclysmBodyPart::LeftUpperArm, ECataclysmBodyPart::RightUpperArm, ECataclysmBodyPart::LeftThigh, ECataclysmBodyPart::RightThigh};
		FOnTheSkin Found;
		Found.At = FCataclysmBodySlide::ChestSeenAt(Enemy) + Out * ThickOf(Enemy) * 0.62;
		Found.Holds.On = FCataclysmBodySlide::HangsOn(Enemy);
		const ACharacter* Body = Cast<ACharacter>(&Enemy);
		USkeletalMeshComponent* Mesh = Body ? Body->GetMesh() : nullptr;
		const FName Chest = Mesh ? FCataclysmBodyBones::Find(Mesh, ECataclysmBodyPart::Chest) : FName();
		if (Chest.IsNone())
		{
			return Found;
		}
		const FVector Middle = Mesh->GetSocketLocation(Chest);
		FClosestPointOnPhysicsAsset Skin;
		if (!Mesh->GetClosestPointOnPhysicsAsset(Middle + Out * ThickOf(Enemy) * 1.5, Skin, /*bApproximate=*/false) || Skin.BoneName.IsNone())
		{
			return Found;
		}
		for (const ECataclysmBodyPart Limb : Limbs)
		{
			const FName Top = FCataclysmBodyBones::Find(Mesh, Limb);
			if (!Top.IsNone() && (Skin.BoneName == Top || Mesh->BoneIsChildOf(Skin.BoneName, Top)))
			{
				return Found;
			}
		}
		Found.At = Skin.ClosestWorldPosition;
		Found.Holds.On = Mesh;
		Found.Holds.Bone = Skin.BoneName;
		return Found;
	}
}

FCataclysmModelHold FCataclysmDeathGrips::OnTheSkin(const AActor& Enemy, const FVector& Out, FVector& At)
{
	const CataclysmDeathGripsFile::FOnTheSkin Skin = CataclysmDeathGripsFile::SkinToward(Enemy, Out);
	At = Skin.At;
	return Skin.Holds;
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
	/** The model has room for a fist of 12 cm. At 1.6 it looked like a coil of rope round each hand (seen 2026-12-25). */
	constexpr float Larger = 1.2f;
	Stalks.LengthCm = LargeOn(Body) * Larger;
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
	// UPWARD, or the camera over them sees only their tips.
	const FVector Outward = (Out + FVector(0.0, 0.0, 0.6)).GetSafeNormal();
	const FOnTheSkin Skin = SkinToward(Enemy, Outward);
	/** They come out from under the skin. */
	constexpr double DeepCm = 5.0;
	Stalks.Stands = FTransform(FRotationMatrix::MakeFromXZ(Outward, FVector::UpVector).ToQuat(), Skin.At - Outward * DeepCm);
	Stalks.LengthCm = LargeOn(Enemy) * LargerOnABody;
	Stalks.SizeCm = BreaksOutSeconds;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Stalks, 1), Skin.Holds);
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
		Stalks.LengthCm = LargeOn(Enemy) * LargerOnABody;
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
	const FVector Outward = (Out + FVector(0.0, 0.0, 0.6)).GetSafeNormal();
	const FOnTheSkin Skin = SkinToward(Enemy, Outward);
	Print.Stands = FTransform(FRotationMatrix::MakeFromXZ(Outward, FVector::UpVector).ToQuat(), Skin.At + Outward * DeepCm);
	Print.LengthCm = LargeOn(Enemy) * 1.25f;
	// IT IS IN THE SKIN, so it turns with the body.
	return ACataclysmModelLook::Show(User, MakeArrayView(&Print, 1), Skin.Holds);
}

ACataclysmModelLook* FCataclysmDeathGrips::VialOn(const AActor& User, USceneComponent& Flies, bool bBroken)
{
	using namespace CataclysmDeathGripsFile;
	/** MORE THAN TWICE AS LARGE as it would be, or nobody sees it fly. */
	constexpr float Hundredths = 240.0f;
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

ACataclysmModelLook* FCataclysmDeathGrips::Lash(const AActor& User, const FVector& From, const FVector& Toward, float LongCm, float HalfDegrees, bool bHooks, const FCataclysmModelHold& Holds, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** As long as the model is. A longer lash is thicker too, but less so. */
	constexpr float MadeAtCm = 400.0f;
	FCataclysmModelPiece Spine = PartOf(ESign::Lash, Seconds, bHooks ? 1 : 0);
	const FVector Level = (Toward - From).GetSafeNormal2D(UE_KINDA_SMALL_NUMBER, User.GetActorForwardVector());
	Spine.Stands = FTransform(Level.ToOrientationQuat(), From);
	Spine.LengthCm = LongCm;
	/** Its ribs lie shut, so it is thicker, or it is a thread at the game's camera. */
	const float Thicker = bHooks ? 1.0f : 1.8f;
	Spine.SizeCm = 100.0f * Thicker * FMath::Clamp(LongCm / MadeAtCm, 0.75f, 1.6f);
	Spine.Bend = FMath::DegreesToRadians(HalfDegrees);
	return ACataclysmModelLook::Show(User, MakeArrayView(&Spine, 1), Holds);
}

float FCataclysmDeathGrips::LashIsOut(float AfterSeconds)
{
	return 1.0f - 0.55f * FMath::SmoothStep(0.16f, 0.42f, AfterSeconds);
}

ACataclysmModelLook* FCataclysmDeathGrips::SplintersFrom(const AActor& User, const FVector& At, float RadiusCm)
{
	using namespace CataclysmDeathGripsFile;
	constexpr float LieSeconds = 1.7f;
	/** The models are 11 to 26 cm long, which the game's camera hardly shows. */
	const float Larger = 100.0f * 1.7f * FMath::Clamp(RadiusCm / 300.0f, 0.75f, 1.8f);
	TArray<FCataclysmModelPiece> Pieces;
	Pieces.Reserve(Splinters);
	for (int32 Index = 0; Index < Splinters; ++Index)
	{
		// NO RING OF EQUAL ONES: neither the way nor how far is even. Each fourth goes as far as the burst strikes.
		const double Uneven = FMath::Frac(Index * 0.618034 + 0.21);
		FCataclysmModelPiece& Bone = Pieces.Add_GetRef(PartOf(ESign::Splinter, LieSeconds, Index));
		Bone.Stands = FTransform(FRotator(0.0, Index * 137.508 + 26.0 * Uneven, 0.0), At);
		Bone.OverTheFloorCm = 0.0f;
		Bone.LengthCm = RadiusCm * static_cast<float>(Index % 4 == 0 ? 1.0 : 0.30 + 0.62 * Uneven);
		Bone.SizeCm = Larger * static_cast<float>(0.75 + 0.5 * FMath::Frac(Index * 0.754878));
		Bone.Bend = 25.0f + 70.0f * static_cast<float>(FMath::Frac(Index * 0.569840));
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathGrips::WingsOf(const AActor& User, const FVector& At, const FVector& Goes, float ReachCm)
{
	using namespace CataclysmDeathGripsFile;
	/** How far behind the hip its tip lies. */
	const float SweptBackCm = 0.85f * ReachCm;
	TArray<FCataclysmModelPiece> Pieces;
	for (const float Side : {1.0f, -1.0f})
	{
		FCataclysmModelPiece& Blade = Pieces.Add_GetRef(PartOf(ESign::Wing, 0.0f));
		Blade.Stands = FTransform(Goes.GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector()).ToOrientationQuat(), At);
		Blade.LengthCm = ReachCm;
		Blade.SizeCm = SweptBackCm;
		Blade.Bend = Side;
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathGrips::RagFlies(const AActor& User, const FVector& From, const FVector& To, float LargeCm, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** It hangs on the one it struck so long, and is gone. */
	constexpr float HangsSeconds = 0.75f;
	FCataclysmModelPiece Rag = PartOf(ESign::Rag, Seconds + HangsSeconds);
	Rag.Stands = FTransform((To - From).ToOrientationQuat(), From);
	Rag.LengthCm = static_cast<float>(FVector::Dist(From, To));
	Rag.SizeCm = LargeCm * 0.5f;
	Rag.Bend = Seconds;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Rag, 1));
}

ACataclysmModelLook* FCataclysmDeathGrips::Spill(const AActor& User, const FVector& At, float RadiusCm, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** A flat sheet and no heap (`EARTH` in `tools/generate_death_signs.py`). */
	constexpr float IsFlat = 1.0f;
	FCataclysmModelPiece Juice = PartOf(ESign::Spill, Seconds);
	Juice.Stands = FTransform(FRotator(0.0, FMath::FRand() * 360.0, 0.0), At);
	Juice.OverTheFloorCm = 0.0f;
	Juice.LengthCm = Juice.SizeCm = RadiusCm * 2.0f;
	Juice.Bend = IsFlat;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Juice, 1));
}

FCataclysmDeathHold FCataclysmDeathGrips::HandGrips(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds)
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
	return HeldBy(User, Pieces, With(Enemy), Wrist, From, Seconds, /*bRope=*/true);
}

ACataclysmModelLook* FCataclysmDeathGrips::HandHangsFrom(const AActor& User, const ACharacter& Body, bool bLeft)
{
	using namespace CataclysmDeathGripsFile;
	constexpr float Hundredths = 80.0f;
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

namespace CataclysmDeathGripsFile
{
	/** From the middle of the collar to its hinge. */
	constexpr double HingeCm = 24.0;

	/** The collar on this neck, its hinge toward `Out`, and what it goes with. */
	FCataclysmModelPiece CollarRound(const AActor& Enemy, const FVector& Out, float Seconds, FCataclysmModelHold& Holds)
	{
		/** The model is 40 cm wide inside. A neck is narrower, and shoulders are not. */
		constexpr float OfTheModel = 0.62f;
		constexpr double NeckShare = 0.30;
		FCataclysmModelPiece Collar = PartOf(ESign::Collar, Seconds);
		USkeletalMeshComponent* Mesh = nullptr;
		if (const ACharacter* Body = Cast<ACharacter>(&Enemy))
		{
			Mesh = Body->GetMesh();
		}
		FVector Neck = FCataclysmBodySlide::SeenAt(Enemy) + FVector(0.0, 0.0, CataclysmDeathLookParts::HeightOf(&Enemy) * NeckShare);
		Holds = With(Enemy);
		if (const FName Bone = Mesh ? FCataclysmBodyBones::Find(Mesh, ECataclysmBodyPart::Neck) : FName(); !Bone.IsNone())
		{
			// ON THE NECK ITSELF: a body that is struck and hauled bends, and one that hung on its middle floated over its head (seen 2026-12-25).
			Neck = Mesh->GetSocketLocation(Bone);
			Holds.On = Mesh;
			Holds.Bone = Bone;
		}
		Collar.Stands = FTransform((-Out).ToOrientationQuat(), Neck);
		Collar.LengthCm = LargeOn(Enemy) * OfTheModel;
		return Collar;
	}
}

FCataclysmDeathHold FCataclysmDeathGrips::CollarOn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	const FVector Out = SideToward(Enemy, From);
	FCataclysmModelHold Holds;
	const FCataclysmModelPiece Collar = CollarRound(Enemy, Out, Seconds, Holds);
	const FVector Hinge = Collar.Stands.GetLocation() + Out * HingeCm * Collar.LengthCm / 100.0;
	return HeldBy(User, MakeArrayView(&Collar, 1), Holds, Hinge, From, Seconds, /*bRope=*/false);
}

ACataclysmModelLook* FCataclysmDeathGrips::CollarAlone(const AActor& User, const AActor& Enemy, const FVector& From, float LateSeconds, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	FCataclysmModelHold Holds;
	FCataclysmModelPiece Collar = CollarRound(Enemy, SideToward(Enemy, From), Seconds, Holds);
	Collar.LateSeconds = LateSeconds;
	return ACataclysmModelLook::Show(User, MakeArrayView(&Collar, 1), Holds);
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
	// GONE AT ONCE: where it has caught somebody, the collar on the neck is there already with a chain of its own.
	FCataclysmModelHold Holds;
	Holds.ClosingSeconds = 0.08f;
	ACataclysmModelLook* Look = ACataclysmModelLook::Show(User, Pieces, Holds);
	if (Look)
	{
		TowIs(*Look, 1.0f, 0.0f, 5.0f);
	}
	return Look;
}

ACataclysmModelLook* FCataclysmDeathGrips::CollarsOnOneChain(const AActor& User, const FVector& Middle, const FVector& Goes, int32 HowMany, float LongestCm)
{
	using namespace CataclysmDeathGripsFile;
	const FQuat Out = Goes.GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector()).ToOrientationQuat();
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Index = 1; Index <= HowMany; ++Index)
	{
		FCataclysmModelPiece& Collar = Pieces.Add_GetRef(PartOf(ESign::Collar, 0.0f));
		Collar.Stands = FTransform(Out, Middle);
		Collar.LengthCm = 105.0f;
		Collar.SizeCm = 1.0f;
		/** At which share of the chain it hangs. */
		Collar.Bend = static_cast<float>(Index) / HowMany;
	}
	AddTow(Pieces, Middle, Out, LongestCm, 0.0f, /*bRope=*/false);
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

void FCataclysmDeathGrips::TowKeepsUp(const FCataclysmDeathHold& Hold, const FVector& From)
{
	ACataclysmModelLook* Rope = Hold.Tow.Get();
	if (!Rope || Rope->IsEnding())
	{
		return;
	}
	// WHAT HELD THE BODY LETS GO as that dies, and a rope that nothing holds would hang in the air until its own time is over.
	if (!Hold.Holds.IsValid() || Hold.Holds->IsEnding())
	{
		Rope->Close();
		return;
	}
	const FVector Way = Hold.Holds->GetActorLocation() + Hold.EndsOffIt - From;
	Rope->MoveTo(From);
	if (Way.Size() > 5.0)
	{
		Rope->SetActorRotation(Way.ToOrientationQuat() * Hold.Began.Inverse());
	}
	TowIs(*Rope, static_cast<float>(FMath::Max(1.0, Way.Size())), 0.0f, 4.0f);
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

FCataclysmDeathHold FCataclysmDeathGrips::GreatHookIn(const AActor& User, const AActor& Enemy, const FVector& From, float Seconds)
{
	using namespace CataclysmDeathGripsFile;
	/** Along its shank, from the ring to the bend: `HookCm` in `CataclysmDeathGraves.cpp`. */
	constexpr double RingToBendCm = 28.0;
	/** It reaches from before the enemy over its shoulder into its back, and is half as long as that one is tall: at three quarters it hid the one it holds (seen 2026-12-25). */
	const double High = CataclysmDeathLookParts::HeightOf(&Enemy);
	// LONGER THAN A LOW BODY IS TALL: it has to pass over that body's back.
	const double Larger = FMath::Max(High * 0.5, ThickOf(Enemy) * 1.6) / RingToBendCm;
	const FVector Out = SideToward(Enemy, From);
	/** So far under the skin its point sits. AT THE SKIN of the far side and not at the capsule's edge: beside a creature on four legs it hung in the air (seen 2026-12-25). */
	constexpr double DeepCm = 6.0;
	const FVector Behind = (FVector(0.0, 0.0, 0.45) - Out).GetSafeNormal();
	const FVector Bend = SkinToward(Enemy, Behind).At - Behind * DeepCm;
	const FVector Shank = (Out + FVector(0.0, 0.0, 0.75)).GetSafeNormal();
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece& Hook = Pieces.Add_GetRef(PartOf(ESign::GreatHook, Seconds));
	const FVector Ring = Bend + Shank * RingToBendCm * Larger;
	Hook.Stands = FTransform((-Shank).ToOrientationQuat(), Ring);
	Hook.LengthCm = static_cast<float>(100.0 * Larger);
	return HeldBy(User, Pieces, With(Enemy), Ring, From, Seconds, /*bRope=*/true);
}
