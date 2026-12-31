// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPlayerHandsAnimInstance.h"

#include "AbilitySystem/CataclysmEmptyHand.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AnimationRuntime.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Items/CataclysmWeaponMeshes.h"

const FName UCataclysmPlayerHandsAnimInstance::GripRightVariable(GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, GripRight));
const FName UCataclysmPlayerHandsAnimInstance::GripLeftVariable(GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, GripLeft));
const FName UCataclysmPlayerHandsAnimInstance::BothHandsVariable(GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, BothHands));

TArray<TPair<FName, FName>> UCataclysmPlayerHandsAnimInstance::StanceBones()
{
	return {TPair<FName, FName>(TEXT("clavicle_l"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, ShoulderLeft)),
			TPair<FName, FName>(TEXT("clavicle_r"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, ShoulderRight)),
			TPair<FName, FName>(TEXT("upperarm_l"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, ArmLeft)),
			TPair<FName, FName>(TEXT("upperarm_r"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, ArmRight)),
			TPair<FName, FName>(TEXT("thigh_l"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, LegLeft)),
			TPair<FName, FName>(TEXT("foot_l"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, FootLeft)),
			TPair<FName, FName>(TEXT("thigh_r"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, LegRight)),
			TPair<FName, FName>(TEXT("foot_r"), GET_MEMBER_NAME_CHECKED(UCataclysmPlayerHandsAnimInstance, FootRight))};
}

namespace
{
	/** A turn of three numbers: at the middle of both sliders, and what the heavy end and the muscle's high end add. Thin and soft add nothing. */
	float TurnBy(const float (&Turn)[3], const float Weight, const float Muscle)
	{
		return Turn[0] + Turn[1] * FMath::Clamp(Weight, 0.0f, 1.0f) + Turn[2] * FMath::Clamp(Muscle, 0.0f, 1.0f);
	}
}

float UCataclysmPlayerHandsAnimInstance::ArmsOutFor(const bool bWoman, const float Weight, const float Muscle)
{
	return TurnBy(bWoman ? WomansArmsOut : MansArmsOut, Weight, Muscle);
}

float UCataclysmPlayerHandsAnimInstance::ArmsForwardFor(const bool bWoman, const float Weight, const float Muscle)
{
	return TurnBy(bWoman ? WomansArmsForward : MansArmsForward, Weight, Muscle);
}

void UCataclysmPlayerHandsAnimInstance::StandsAs(const bool bWoman, const float Weight, const float Muscle)
{
	bHerStance = bWoman;
	HersNearer = bWoman ? WomansArmsNearerDegrees : 0.0f;
	ArmsOut = ArmsOutFor(bWoman, Weight, Muscle);
	ArmsForward = ArmsForwardFor(bWoman, Weight, Muscle);
	LayTheStance();
}

void UCataclysmPlayerHandsAnimInstance::ArmsTurned(const float NearerDegrees, const float ForwardInABlowDegrees)
{
	HersNearer = FMath::Max(NearerDegrees, 0.0f);
	ArmsOut = FMath::Max(-NearerDegrees, 0.0f);
	ArmsForward = ForwardInABlowDegrees;
	LayTheStance();
}

void UCataclysmPlayerHandsAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	const USkeletalMeshComponent* const Body = GetSkelMeshComponent();
	const USkeletalMesh* const Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!Mesh)
	{
		return;
	}
	const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
	const auto At = [&Bones](const TCHAR* const Bone, FVector& OutWhere)
	{
		const int32 Index = Bones.FindBoneIndex(Bone);
		OutWhere = Index == INDEX_NONE ? FVector::ZeroVector : FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Index).GetLocation();
		return Index != INDEX_NONE;
	};
	FVector CollarLeft, CollarRight, ShoulderOnLeft, ShoulderOnRight, Thigh, Foot, Ball;
	if (At(TEXT("clavicle_l"), CollarLeft) && At(TEXT("clavicle_r"), CollarRight) && At(TEXT("upperarm_l"), ShoulderOnLeft) && At(TEXT("upperarm_r"), ShoulderOnRight) &&
		At(TEXT("thigh_l"), Thigh) && At(TEXT("foot_l"), Foot) && At(TEXT("ball_l"), Ball))
	{
		ToItsLeft = (ShoulderOnLeft - ShoulderOnRight).GetSafeNormal2D();
		ToItsFront = (Ball - Foot).GetSafeNormal2D();
		Collar[0] = ShoulderOnLeft - CollarLeft;
		Collar[1] = ShoulderOnRight - CollarRight;
		LegCm = static_cast<float>(FVector::Dist(Thigh, Foot));
	}
	// WHOSE BODY THIS IS AND HOW MUCH IS ON IT, read off the body: the engine makes this instance anew with every change of the
	// body's animation mode (a death, coming back), and a copy of the figure that moves has one that nobody ever told anything.
	// `CataclysmPlayerFigure::Stands` still tells one that is there when the look changes under it, as while a slider is dragged.
	bool bWoman = false;
	float Weight = 0.0f;
	float Muscle = 0.0f;
	if (CataclysmPlayerFigure::ReadOff(*Body, bWoman, Weight, Muscle))
	{
		StandsAs(bWoman, Weight, Muscle);
		return;
	}
	LayTheStance();
}

void UCataclysmPlayerHandsAnimInstance::LayTheStance()
{
	const FVector Down = FVector::DownVector;
	// A DEAD BODY STANDS IN NO WAY: every turn below goes out with `Alive`. The arms' own bone lengths are not a stance and stay.
	const float Hers = bHerStance ? NoBlow * Alive : 0.0f;
	const float Feet = LegCm > UE_KINDA_SMALL_NUMBER ? Hers * Stands * FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(WomansFeetNearerCm / LegCm, 0.0f, 1.0f))) : 0.0f;
	FRotator* const Shoulders[2] = {&ShoulderLeft, &ShoulderRight};
	FRotator* const Arms[2] = {&ArmLeft, &ArmRight};
	FRotator* const Legs[2] = {&LegLeft, &LegRight};
	FRotator* const TheFeet[2] = {&FootLeft, &FootRight};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// TOWARDS THE BODY'S MIDDLE, from this side.
		const FVector Inwards = Side == 0 ? -ToItsLeft : ToItsLeft;
		// What hangs down, hung nearer the middle by so many degrees: below nought, away from it.
		const auto Nearer = [&Down, &Inwards](const float Degrees)
		{
			const double Turn = FMath::DegreesToRadians(static_cast<double>(Degrees));
			return FQuat::FindBetweenNormals(Down, (Down * FMath::Cos(Turn) + Inwards * FMath::Sin(Turn)).GetSafeNormal());
		};
		FQuat Lowered = FQuat::Identity;
		if (!Collar[Side].IsNearlyZero() && !Inwards.IsNearlyZero())
		{
			const FVector Lower = Collar[Side] + Down * WomansShouldersDownCm - ToItsFront * WomansShouldersBackCm;
			Lowered = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(Collar[Side], Lower), Hers);
		}
		// THE ARM HANGS ON THE COLLAR BONE: a lowered shoulder has brought it nearer already, and the arm's own turn is what is left.
		const FVector Hangs = Lowered.RotateVector(Down);
		const float ByTheShoulder = FMath::RadiansToDegrees(static_cast<float>(FMath::Atan2(Hangs | Inwards, Hangs | Down)));
		*Shoulders[Side] = Lowered.Rotator();
		// IN A BLOW THE ARMS ARE IN FRONT: what hangs down is turned towards the front, which lifts a forearm that crosses the belly.
		const double Lifts = FMath::DegreesToRadians(static_cast<double>(ArmsForward * (1.0f - NoBlow) * Alive));
		const FQuat Forwards = FQuat::FindBetweenNormals(Down, (Down * FMath::Cos(Lifts) + ToItsFront * FMath::Sin(Lifts)).GetSafeNormal());
		*Arms[Side] = Inwards.IsNearlyZero() ? FRotator::ZeroRotator : (Forwards * Nearer((HersNearer - ArmsOut) * NoBlow * Alive - ByTheShoulder)).Rotator();
		const FQuat Leg = Inwards.IsNearlyZero() ? FQuat::Identity : Nearer(Feet);
		*Legs[Side] = Leg.Rotator();
		// THE SOLE STAYS FLAT ON THE FLOOR.
		*TheFeet[Side] = Leg.Inverse().Rotator();
	}
}

void UCataclysmPlayerHandsAnimInstance::Holds(const bool bRight, const bool bLeft)
{
	bRightHolds = bRight;
	bLeftHolds = bLeft;
	bToldWhatItHolds = true;
}

void UCataclysmPlayerHandsAnimInstance::SeeWhatTheHandsHold()
{
	const USkeletalMeshComponent* const Body = GetSkelMeshComponent();
	if (!Body)
	{
		return;
	}
	// A HAND IN WHICH NOTHING HANGS STAYS AS IT IS: only a body with a weapon's component on that socket is read.
	bool bHangs[2] = {false, false};
	bool bHeld[2] = {false, false};
	for (const USceneComponent* const Child : Body->GetAttachChildren())
	{
		const UStaticMeshComponent* const Thing = Cast<UStaticMeshComponent>(Child);
		if (!Thing)
		{
			continue;
		}
		const FName Socket = Thing->GetAttachSocketName();
		const int32 Hand = Socket == UCataclysmWeaponMeshes::RightHandSocket ? 0 : Socket == UCataclysmWeaponMeshes::LeftHandSocket ? 1 : INDEX_NONE;
		if (Hand != INDEX_NONE)
		{
			bHangs[Hand] = true;
			// ONE PLACE SAYS WHETHER A HAND IS EMPTY WHILE ITS WEAPON FLIES (`FCataclysmEmptyHand`): an open hand has let go.
			bHeld[Hand] = bHeld[Hand] || (Thing->GetStaticMesh() != nullptr && !FCataclysmEmptyHand::IsEmpty(*Thing));
		}
	}
	bRightHolds = bHangs[0] ? bHeld[0] : bRightHolds;
	bLeftHolds = bHangs[1] ? bHeld[1] : bLeftHolds;
}

void UCataclysmPlayerHandsAnimInstance::HoldWithBothHandsFor(const float Seconds)
{
	BothForSeconds = FMath::Max(Seconds, 0.0f);
}

float UCataclysmPlayerHandsAnimInstance::Eased(const float Now, const bool bWanted, const float DeltaSeconds)
{
	return FMath::FInterpConstantTo(Now, bWanted ? 1.0f : 0.0f, FMath::Max(DeltaSeconds, 0.0f), 1.0f / EaseSeconds);
}

void UCataclysmPlayerHandsAnimInstance::NativeUpdateAnimation(const float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!bToldWhatItHolds)
	{
		SeeWhatTheHandsHold();
	}
	// A DEAD BODY KEEPS NOTHING OF HOW IT STOOD AND REACHES FOR NO WEAPON (ordered 2026-12-31). Its hands stay closed round what they
	// hold: it dies with its weapon in the hand. A body's instance is made anew as it dies, so this is eased from 1 in its first frames.
	const AActor* const Whose = GetOwningActor();
	const bool bDead = Whose && UCataclysmSkillEffects::IsDead(Whose);
	Alive = Eased(Alive, !bDead, DeltaSeconds);
	const bool bBoth = BothForSeconds > 0.0f && !bDead;
	GripRight = Eased(GripRight, bRightHolds, DeltaSeconds);
	GripLeft = Eased(GripLeft, bLeftHolds || bBoth, DeltaSeconds);
	BothHands = Eased(BothHands, bBoth, DeltaSeconds);
	BothForSeconds = FMath::Max(BothForSeconds - DeltaSeconds, 0.0f);

	const USkeletalMeshComponent* const Body = GetSkelMeshComponent();
	const UAnimInstance* const Moves = Body ? Body->GetAnimInstance() : nullptr;
	NoBlow = Eased(NoBlow, !(Moves && Moves->IsAnyMontagePlaying()), DeltaSeconds);
	Stands = Eased(Stands, !Whose || Whose->GetVelocity().SizeSquared2D() < FMath::Square(StandsUnderCmPerSecond), DeltaSeconds);
	LayTheStance();
}
