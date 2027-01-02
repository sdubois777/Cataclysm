// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmVoidDaggerLook.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmVoidForm.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmKneel.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

namespace CataclysmVoidDaggerLookFile
{
	using EMoment = ECataclysmVisualMoment;
	using EForm = ECataclysmVoidForm;
	using EPart = ECataclysmBodyPart;
	using FIts = FCataclysmVoidDaggerLook;

	/** By these a layer on a body is known. */
	const FName Swells(TEXT("VoidDaggerSwells"));
	const FName Outline(TEXT("VoidDaggerOutline"));
	const FName OfTheCopy(TEXT("VoidDaggerCopy"));
	const FName Smear(TEXT("VoidDaggerSmear"));
	/** And by this an actor of the common kind is known for one of these. */
	const FName Mine(TEXT("VoidDaggerLook"));
	constexpr float Never = 1.0e9f;

	double RadiusOf(const AActor* Body)
	{
		return Body ? FMath::Max(20.0, static_cast<double>(Body->GetSimpleCollisionRadius())) : 34.0;
	}

	double HeightOf(const AActor* Body)
	{
		return Body ? FMath::Max(60.0, 2.0 * Body->GetSimpleCollisionHalfHeight()) : 180.0;
	}

	USkeletalMeshComponent* SkinOf(const AActor* Body)
	{
		const ACharacter* const Character = Cast<ACharacter>(Body);
		USkeletalMeshComponent* const Mesh = Character ? Character->GetMesh() : nullptr;
		return Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh : nullptr;
	}

	/** A part of the body: where it is and what to hang on. The body's middle where it has no such bone. */
	struct FOnBody
	{
		FVector At = FVector::ZeroVector;
		FCataclysmModelHold Holds;
	};
	FOnBody PartOf(const AActor& Body, EPart Part, bool bKeepsItsDirection)
	{
		FOnBody Its;
		USkeletalMeshComponent* const Skin = SkinOf(&Body);
		const FName Bone = Skin ? FCataclysmBodyBones::Find(Skin, Part) : NAME_None;
		Its.Holds.bKeepsItsDirection = bKeepsItsDirection;
		if (Bone.IsNone())
		{
			Its.At = FCataclysmBodySlide::SeenAt(Body);
			Its.Holds.On = FCataclysmBodySlide::HangsOn(Body);
			return Its;
		}
		Its.At = Skin->GetSocketLocation(Bone);
		Its.Holds.On = Skin;
		Its.Holds.Bone = Bone;
		return Its;
	}

	/**
	 * WHERE THE SKIN IS, seen from a part of the body toward `Out`, `UpCm` farther up the body, and the bone it goes with. The capsule is how much ROOM a body takes: what
	 * was hung at its edge hung in the air beside an imp's head (seen 2027-01-01). The shapes on a creature's bones are asked. Without them chest and hips are as thick as
	 * was measured (`ShardsInTheBody`), and head, arms and thighs as thick as was estimated. THE EYES DO NOT USE THIS but `EyeIn`.
	 */
	FOnBody OnTheSkin(const AActor& Body, EPart Part, const FVector& Out, double UpCm)
	{
		FOnBody Its = PartOf(Body, Part, /*bKeepsItsDirection=*/true);
		const double Round = RadiusOf(&Body);
		USkeletalMeshComponent* const Skin = Its.Holds.Bone.IsNone() ? nullptr : SkinOf(&Body);
		if (!Skin)
		{
			Its.At += Out * Round * 0.6 + FVector(0.0, 0.0, UpCm);
			return Its;
		}
		const TOptional<FCataclysmBodyTrunk> Trunk = FCataclysmBodyTrunk::Of(Body);
		const bool bLevel = Trunk && Trunk->bLevel;
		const bool bOfTheTrunk = Part == EPart::Chest || Part == EPart::Hips;
		// UP A BODY THAT GOES ON FOUR LEGS is along its back.
		const FVector Middle = Its.At + (bLevel && bOfTheTrunk ? Trunk->Along : FVector::UpVector) * UpCm;
		FClosestPointOnPhysicsAsset Found;
		if (Skin->GetPhysicsAsset() && Skin->GetClosestPointOnPhysicsAsset(Middle + Out * Round * 1.5, Found, /*bApproximate=*/false) && !Found.BoneName.IsNone())
		{
			Its.At = Found.ClosestWorldPosition;
			Its.Holds.Bone = Found.BoneName;
			return Its;
		}
		double SkinCm = Part == EPart::Chest ? 0.32 * Round : Part == EPart::Hips ? 0.30 * Round : Part == EPart::Head ? 0.24 * Round : 0.18 * Round;
		if (bLevel && bOfTheTrunk)
		{
			// HIGHER THAN IT IS WIDE, as such a trunk is.
			const double Over = (Out | Trunk->Front) / 0.24;
			const double Beside = (Out | (Trunk->Along ^ Trunk->Front)) / FCataclysmBodyTrunk::SideOfTheLine;
			SkinCm = Trunk->LongCm / FMath::Max(FMath::Sqrt(Over * Over + Beside * Beside), 1.0);
		}
		Its.At = Middle + Out * SkinCm;
		return Its;
	}

	/**
	 * A PLACE OF ITS OWN ON SOMETHING THAT TURNS: it goes with the blade or the bone to wherever that place is, and turns with nobody. A form that keeps its
	 * direction keeps its OFFSET in the world's directions too, so one hung on a blade beside its middle would be left in the air as the blade turns.
	 */
	USceneComponent* HingeAt(AActor& Owner, const FVector& At, USceneComponent* On, FName Bone = NAME_None)
	{
		USceneComponent* const Hinge = NewObject<USceneComponent>(&Owner);
		Hinge->SetupAttachment(Owner.GetRootComponent());
		Hinge->RegisterComponent();
		Hinge->SetWorldLocation(At);
		if (On)
		{
			Hinge->AttachToComponent(On, FAttachmentTransformRules::KeepWorldTransform, Bone);
		}
		Hinge->SetUsingAbsoluteRotation(true);
		Hinge->SetUsingAbsoluteScale(true);
		Hinge->SetWorldRotation(FQuat::Identity);
		Hinge->SetWorldScale3D(FVector::OneVector);
		return Hinge;
	}

	FCataclysmVoidFormAsk Form(EForm Which, const FVector& At, const FVector& Toward, double LengthCm, double SizeCm, float Seconds, float LateSeconds = 0.0f)
	{
		FCataclysmVoidFormAsk Ask;
		Ask.Form = Which;
		Ask.At = At;
		Ask.Toward = Toward;
		Ask.LengthCm = static_cast<float>(LengthCm);
		Ask.SizeCm = static_cast<float>(SizeCm);
		Ask.Seconds = Seconds;
		Ask.LateSeconds = LateSeconds;
		return Ask;
	}

	/** What is hung on many enemies, kind by kind. */
	enum class EKind : uint8
	{
		Wounds,
		Backs,
		SmallTears,
		Count
	};

	/** At most `MostOnEnemies` of a kind: the oldest closes. */
	void Keep(const AActor& User, EKind Kind, ACataclysmModelLook* Made)
	{
		static TArray<TWeakObjectPtr<ACataclysmModelLook>> All[static_cast<int32>(EKind::Count)];
		if (!Made)
		{
			return;
		}
		TArray<TWeakObjectPtr<ACataclysmModelLook>>& Its = All[static_cast<int32>(Kind)];
		Its.RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return !One.IsValid() || One->IsEnding(); });
		while (Its.Num() >= FIts::MostOnEnemies)
		{
			Its[0]->Close();
			Its.RemoveAt(0);
		}
		Its.Add(Made);
		if (Kind != EKind::SmallTears)
		{
			ACataclysmDaggerWatch::Over(User, Made);
		}
	}

	/** Level, from a body to where the user strikes from. */
	FVector ToTheUser(const AActor& User, const FVector& At)
	{
		return (User.GetActorLocation() - At).GetSafeNormal2D(UE_SMALL_NUMBER, -User.GetActorForwardVector());
	}

	// WHERE ON A BODY, in the order they open: the first ones where the camera surely sees them. Degrees from the way to the camera. `Along` is how far along the line from
	// the hips to the shoulders, for chest and hips, and how far down a thigh or an upper arm.
	struct FEyeSpot
	{
		EPart Part;
		float Degrees;
		float Along;
		float Large;
	};
	constexpr FEyeSpot Spots[] = {{EPart::Chest, 15.0f, 0.85f, 1.3f},		 {EPart::Hips, -35.0f, 0.12f, 1.0f},	   {EPart::Head, 20.0f, 0.0f, 0.85f},
								 {EPart::Chest, -70.0f, 0.70f, 0.95f},	 {EPart::LeftThigh, 10.0f, 0.35f, 0.75f},  {EPart::Hips, 60.0f, 0.35f, 1.15f},
								 {EPart::RightUpperArm, 0.0f, 0.35f, 0.7f}, {EPart::Chest, 80.0f, 0.60f, 0.8f},	   {EPart::Hips, 5.0f, 0.48f, 0.7f},
								 {EPart::LeftUpperArm, 0.0f, 0.40f, 0.65f}, {EPart::RightThigh, -20.0f, 0.5f, 0.8f}, {EPart::Chest, -25.0f, 0.95f, 0.7f}};
	static_assert(UE_ARRAY_COUNT(Spots) == FCataclysmVoidDaggerLook::MostEyes, "A spot for every eye.");

	/**
	 * Where such an eye sits in the skin that the camera sees, and on which bone. ALONG THE BODY'S OWN JOINTS, and as thick there as its shoulders are wide and its trunk is
	 * long: measured on the skins of the 23 bodies `Cataclysm.SignsOnOwnBodies.` asks, from 12 sides, 99 of 100 such places lie within 12 cm of the skin. By the capsule's
	 * height and the shapes on its bones an imp's eyes hung up to 39 cm beside it, because its capsule is 176 cm high and the imp 107 (2027-01-02).
	 */
	FOnBody EyeIn(const AActor& Body, const FEyeSpot& Spot, const FVector& Out)
	{
		FOnBody Its = PartOf(Body, Spot.Part, /*bKeepsItsDirection=*/true);
		const TOptional<FCataclysmBodyTrunk> Trunk = Its.Holds.Bone.IsNone() ? TOptional<FCataclysmBodyTrunk>() : FCataclysmBodyTrunk::Of(Body);
		if (!Trunk)
		{
			return OnTheSkin(Body, Spot.Part, Out, 0.0);
		}
		/** What of the way to the camera leads away from a line along `Way`. */
		const auto Beside = [&Out](const FVector& Way) { return FVector::VectorPlaneProject(Out, Way); };
		if (Spot.Part == EPart::Chest || Spot.Part == EPart::Hips)
		{
			const FVector To = Beside(Trunk->Along).GetSafeNormal(UE_SMALL_NUMBER, Trunk->Front);
			// A BODY ON FOUR LEGS is thicker toward its shoulders, and its back stands higher over the line than its flanks beside it.
			const double Front = Trunk->bLevel ? Trunk->HalfWideCm * (0.8 + Spot.Along) : 0.30 * Trunk->LongCm;
			const double Flank = Trunk->HalfWideCm * (Trunk->bLevel ? 0.7 + 0.6 * Spot.Along : 0.75);
			const double Over = (To | Trunk->Front) / FMath::Max(Front, 1.0);
			const double Aside = (To | (Trunk->Along ^ Trunk->Front)) / FMath::Max(Flank, 1.0);
			Its.At = FMath::Lerp(Trunk->Hips, Trunk->Shoulders, static_cast<double>(Spot.Along)) + To / FMath::Sqrt(Over * Over + Aside * Aside);
			return Its;
		}
		if (Spot.Part == EPart::Head)
		{
			const FOnBody Neck = PartOf(Body, EPart::Neck, /*bKeepsItsDirection=*/true);
			const double Most = 0.33 * Trunk->LongCm;
			Its.At += Out * 0.35 * (Neck.Holds.Bone.IsNone() ? Most : FMath::Min(FVector::Dist(Neck.At, Its.At), Most));
			return Its;
		}
		// A THIGH OR AN UPPER ARM: the joint after it is the next part in the list.
		const FOnBody Next = PartOf(Body, static_cast<EPart>(static_cast<uint8>(Spot.Part) + 1), /*bKeepsItsDirection=*/true);
		if (Next.Holds.Bone.IsNone())
		{
			return OnTheSkin(Body, Spot.Part, Out, 0.0);
		}
		const FVector Limb = Next.At - Its.At;
		const FVector Off = Beside(Limb.GetSafeNormal());
		const bool bThigh = Spot.Part == EPart::LeftThigh || Spot.Part == EPart::RightThigh;
		Its.At += Limb * Spot.Along
			+ (Off.Size() > 0.2 ? Off.GetSafeNormal() : Out) * (0.22 * Limb.Size() + (Trunk->bLevel ? (bThigh ? 0.25 : 0.10) * Trunk->HalfWideCm : 0.0));
		return Its;
	}

	// ---------------------------------------------------------------- Hollow Edge

	/** THE WOUND CLOSES, and a thin violet line is left of it until it opens again. */
	void TheWoundShuts(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const UWorld& World = *User.GetWorld();
		const FOnBody Chest = PartOf(*Place.Body, EPart::Chest, /*bKeepsItsDirection=*/false);
		const FVector Out = (ToTheUser(User, Chest.At) + FCataclysmVoidForms::TowardTheCamera(World) * 0.9).GetSafeNormal();
		const double High = HeightOf(Place.Body);
		const double Half = FMath::Clamp(High * 0.16, 13.0, 75.0);
		// NEVER TWICE ON ONE SPOT.
		const FVector Along = ((Out ^ FVector::UpVector) * FMath::FRandRange(-0.8, 0.8) + FVector::UpVector * 0.8).GetSafeNormal() * Half;
		const FVector At = Chest.At + Out * RadiusOf(Place.Body) * 0.75 + FVector(0.0, 0.0, FMath::FRandRange(-0.12, 0.04) * High);
		const float Waits = FMath::Max(Place.Seconds, FIts::WoundShutsSeconds + 0.1f);
		const FCataclysmVoidFormAsk Asks[] = {
			Form(EForm::Tear, At, At + Along, Half * 2.0, Half * 0.55, FIts::WoundShutsSeconds),
			Form(EForm::Tear, At, At + Along, Half * 1.7, FMath::Clamp(Half * 0.09, 1.8, 5.0), Waits - FIts::WoundShutsSeconds * 0.5f, FIts::WoundShutsSeconds * 0.5f)};
		Keep(User, EKind::Wounds, FCataclysmVoidForms::Show(User, Asks, Chest.Holds));
	}

	/** AND TEARS OPEN AGAIN FROM WITHIN. On another body when the first is dead: then it darts over from there as a small tear. */
	void TheWoundOpens(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const UWorld& World = *User.GetWorld();
		const FOnBody Chest = PartOf(*Place.Body, EPart::Chest, /*bKeepsItsDirection=*/false);
		const FVector Out = (ToTheUser(User, Chest.At) + FCataclysmVoidForms::TowardTheCamera(World) * 0.9).GetSafeNormal();
		// THE ONE THAT MOVED ON IS LARGER AND STAYS LONGER: it opens in a body nobody struck, and was not noticed there (2027-01-01).
		const double Half = FMath::Clamp(HeightOf(Place.Body) * 0.2, 17.0, 95.0) * (Place.bByItself ? 1.4 : 1.0);
		const FVector Along = ((Out ^ FVector::UpVector) * 0.5 + FVector::UpVector * 0.85).GetSafeNormal() * Half;
		const FVector Seen = Place.bByItself ? FCataclysmVoidForms::TowardTheCamera(World) : Out;
		const FVector At = Place.bByItself ? OnTheSkin(*Place.Body, EPart::Chest, Seen, 0.0).At + Seen * 6.0 : Chest.At + Out * RadiusOf(Place.Body) * 0.8;
		const float Late = Place.bByItself ? FIts::DartsSeconds : 0.0f;
		const FCataclysmVoidFormAsk Opens = Form(EForm::Tear, At, At + Along, Half * 2.0, Half * 0.95, Place.bByItself ? 0.9f : 0.5f, Late);
		Keep(User, EKind::SmallTears, FCataclysmVoidForms::Show(User, MakeArrayView(&Opens, 1), Chest.Holds));
		if (!Place.bByItself)
		{
			return;
		}
		// OUT OF THE DEAD BODY: one wider tear that stays there, a small one that flies, and a thread between them.
		const FVector Left = Place.StruckFrom.Get(Place.At);
		const FVector Way = (At - Left).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
		const FCataclysmVoidFormAsk Stays[] = {Form(EForm::Tear, Left, Left + Along, Half * 1.8, Half * 0.6, 0.35f),
											   Form(EForm::Threads, At, Left, 0.0, 7.0, 0.3f)};
		Keep(User, EKind::SmallTears, FCataclysmVoidForms::Show(User, Stays));
		const FCataclysmVoidFormAsk Flies = Form(EForm::Tear, Left, Left + Way * Half, Half * 1.5, Half * 0.5, FIts::DartsSeconds + 0.16f, -0.05f);
		if (ACataclysmModelLook* const Made = FCataclysmVoidForms::Show(User, MakeArrayView(&Flies, 1)))
		{
			Made->DrawInTo(At, 0.0f, FIts::DartsSeconds);
			Keep(User, EKind::SmallTears, Made);
		}
	}

	// ---------------------------------------------------------------- Absent Cut

	/** A HOLE THROUGH THE BODY, on the side the camera sees of where it was stabbed. From behind it is twice as wide and an eye is in it. */
	void AHoleThroughIt(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const UWorld& World = *User.GetWorld();
		const FOnBody Chest = PartOf(*Place.Body, EPart::Chest, /*bKeepsItsDirection=*/true);
		// BY THE RULE'S OWN QUESTION, so that what is seen and what is dealt say the same.
		const bool bElsewhere = (Place.bFromADevice || Place.bFromACopy) && Place.StruckFrom.IsSet();
		const bool bBehind = bElsewhere ? UCataclysmSkillEffects::IsBehindFrom(*Place.StruckFrom, Place.Body)
											  || UCataclysmSkillEffects::CountsEveryHitAsFromBehind(&User)
										: UCataclysmSkillEffects::IsBehind(&User, Place.Body);
		const double Wide = FMath::Clamp(HeightOf(Place.Body) * 0.17, 16.0, 70.0) * (bBehind ? FIts::FromBehindTimes : 1.0);
		const FVector Camera = FCataclysmVoidForms::TowardTheCamera(World);
		const FVector Out = (ToTheUser(User, Chest.At) * 0.5 + Camera).GetSafeNormal(UE_SMALL_NUMBER, Camera);
		const FVector At = Chest.At + Out * RadiusOf(Place.Body) * 0.85;
		TArray<FCataclysmVoidFormAsk, TInlineAllocator<2>> Asks;
		FCataclysmVoidFormAsk& Hole = Asks.Add_GetRef(Form(EForm::Tear, At, At + (Out ^ FVector::UpVector) * Wide, Wide * 1.15, Wide, FIts::HoleSeconds));
		Hole.bOfAnEye = true;
		Hole.OtherSkin = FIts::HoleMaterial;
		if (bBehind)
		{
			const FVector Before = At + Camera * 5.0 + FVector(0.0, 0.0, 4.0);
			Asks.Add_GetRef(Form(EForm::Eye, Before, FCataclysmVoidForms::SeenByTheCamera(World, Before), Wide * 0.55, Wide * 0.55, FIts::HoleSeconds, -0.12f)).OtherSkin =
				FIts::EyeInSkinMaterial;
		}
		Keep(User, EKind::SmallTears, FCataclysmVoidForms::Show(User, Asks, Chest.Holds));
	}

	/** A small tear where the shards are stuck: in the body, high up. */
	void ASmallTearAtTheShards(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const FOnBody Chest = PartOf(*Place.Body, EPart::Chest, /*bKeepsItsDirection=*/false);
		const double Half = FMath::Clamp(HeightOf(Place.Body) * 0.14, 12.0, 60.0);
		const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*User.GetWorld());
		const FVector Along = ((Camera ^ FVector::UpVector) * 0.75 + FVector::UpVector * 0.65) * Half;
		const FVector At = Chest.At + Camera * RadiusOf(Place.Body) * 0.7 + FVector(0.0, 0.0, 0.07 * HeightOf(Place.Body));
		const FCataclysmVoidFormAsk Tear = Form(EForm::Tear, At, At + Along, Half * 2.0, Half * 0.9, 0.4f);
		Keep(User, EKind::SmallTears, FCataclysmVoidForms::Show(User, MakeArrayView(&Tear, 1), Chest.Holds));
	}

	// ---------------------------------------------------------------- Under Its Skin

	/** ITS BACK SPLITS from the hips to the neck. A body that is gone is split where it stood. */
	void ItsBackSplits(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const double High = HeightOf(Place.Body);
		const double Round = RadiusOf(Place.Body);
		const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*User.GetWorld());
		const FVector Back = Place.Body ? -Place.Body->GetActorForwardVector() : ToTheUser(User, Place.At);
		const FVector Out = (Back.GetSafeNormal2D() + Camera * 0.8).GetSafeNormal(UE_SMALL_NUMBER, Camera);
		const FVector Middle = (Place.Body ? FCataclysmBodySlide::SeenAt(*Place.Body) : Place.At) + Out * Round * 0.9 + FVector(0.0, 0.0, 0.1 * High);
		const FVector Up = FVector::UpVector * 0.95 + (Out ^ FVector::UpVector) * 0.15;
		const FCataclysmVoidFormAsk Asks[] = {
			Form(EForm::Tear, Middle, Middle + Up * 100.0, High * 0.72, FMath::Clamp(High * 0.34, 30.0, 150.0), 0.55f),
			Form(EForm::Drips, Middle + FVector(0.0, 0.0, -0.12 * High), Middle, FMath::Min(High * 0.3, 90.0), 7.0, 0.6f)};
		FCataclysmModelHold Holds;
		Holds.On = Place.Body ? FCataclysmBodySlide::HangsOn(*Place.Body) : nullptr;
		FCataclysmVoidForms::Show(User, Asks, Holds);
	}

	// ---------------------------------------------------------------- Slip Out

	/** A CUT IN ITS BACK, whichever way it faces: high up, between the shoulders, where the camera looks down on one that faces it too. */
	void ACutInItsBack(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		const FOnBody Chest = PartOf(*Place.Body, EPart::Chest, /*bKeepsItsDirection=*/false);
		const double High = HeightOf(Place.Body);
		const double Half = FMath::Clamp(High * 0.19, 15.0, 90.0);
		const FVector Back = (-Place.Body->GetActorForwardVector()).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::BackwardVector);
		const FVector Along = ((Back ^ FVector::UpVector) * 0.8 + FVector::UpVector * 0.55) * Half;
		const FVector At = Chest.At + Back * RadiusOf(Place.Body) * 0.7 + FVector(0.0, 0.0, 0.12 * High);
		const FCataclysmVoidFormAsk Asks[] = {Form(EForm::Tear, At, At + Along, Half * 2.0, Half * 0.7, 0.9f),
											  Form(EForm::Drips, At, At, FMath::Clamp(High * 0.16, 12.0, 45.0), 4.0, 0.9f)};
		Keep(User, EKind::Backs, FCataclysmVoidForms::Show(User, Asks, Chest.Holds));
	}

	// ---------------------------------------------------------------- Trade Places

	/** Small, on its breast, while the user may trade back with it. */
	ACataclysmModelLook* ASmallEyeOn(const AActor& User, const AActor& Body)
	{
		const UWorld& World = *User.GetWorld();
		const double High = HeightOf(&Body);
		const double Wide = FMath::Clamp(High * 0.13, 13.0, 50.0);
		const FOnBody Chest = EyeIn(Body, {EPart::Chest, 0.0f, 0.85f, 1.0f}, FCataclysmVoidForms::TowardTheCamera(World));
		const FVector At = Chest.At;
		FCataclysmVoidFormAsk Eye = Form(EForm::Eye, At, FCataclysmVoidForms::SeenByTheCamera(World, At), Wide, Wide, /*Seconds=*/0.0f);
		Eye.OtherSkin = FIts::EyeInSkinMaterial;
		ACataclysmModelLook* const Made = FCataclysmVoidForms::Show(User, MakeArrayView(&Eye, 1), Chest.Holds);
		if (Made)
		{
			Made->Tags.Add(Mine);
			ACataclysmDaggerWatch::Over(User, Made);
		}
		return Made;
	}

	/** Large, over its head and not before it, while the others turn on it: whatever it stands over is seen under it. It looks down at the one it means. */
	void ALargeEyeOver(const AActor& User, const AActor& Body, float Seconds)
	{
		const double High = HeightOf(&Body);
		const double Wide = FMath::Clamp(High * FIts::LargeEyeShare, 20.0, 130.0);
		const FVector Middle = FCataclysmBodySlide::SeenAt(Body);
		const FVector At = Middle + FVector(0.0, 0.0, 0.5 * High + 0.62 * Wide);
		FCataclysmModelHold Holds;
		Holds.On = FCataclysmBodySlide::HangsOn(Body);
		Holds.bKeepsItsDirection = true;
		const FCataclysmVoidFormAsk Asks[] = {Form(EForm::Eye, At, Middle, Wide, Wide, Seconds),
											  Form(EForm::Drips, At - FVector(0.0, 0.0, Wide * 0.3), At, Wide * 0.35, 4.0, Seconds)};
		ACataclysmDaggerWatch::Over(User, FCataclysmVoidForms::Show(User, Asks, Holds));
	}

	// ---------------------------------------------------------------- what the game asks

	struct FRow
	{
		const TCHAR* SkillRow;
		EMoment Moment;
	};
	TConstArrayView<FRow> Rows()
	{
		static const FRow All[] = {
			{FIts::SupportRow, EMoment::Weapon},	   {FIts::SupportRow, EMoment::WoundShuts},	   {FIts::SupportRow, EMoment::OpensAgain},
			{FIts::HeavyRow, EMoment::Hit},			   {FIts::HeavyRow, EMoment::AlsoCut},		   {FIts::UltimateRow, EMoment::GoesInside},
			{FIts::UltimateRow, EMoment::ComesOutside}, {FIts::UltimateRow, EMoment::Steers},	   {FIts::MovementRow, EMoment::Carried},
			{FIts::MovementRow, EMoment::Hit},		   {FIts::MovementRow, EMoment::Eaten},		   {FIts::SpecialRow, EMoment::Way},
			{FIts::SpecialRow, EMoment::StillTrades},  {FIts::SpecialRow, EMoment::SetsOnIt}};
		return All;
	}

	bool Has(FName SkillRow, TOptional<EMoment> Moment)
	{
		return Rows().ContainsByPredicate([&](const FRow& One) { return SkillRow == FName(One.SkillRow) && (!Moment.IsSet() || *Moment == One.Moment); });
	}

	TArray<FString> FilesOf(FName SkillRow)
	{
		if (!Has(SkillRow, {}))
		{
			return {};
		}
		TArray<FString> Files = FCataclysmVoidForms::FilesOf({EForm::Tear, EForm::Eye, EForm::Threads, EForm::Drips});
		if (SkillRow == FName(FIts::SupportRow))
		{
			Files.Add(FIts::OutlineMaterial);
		}
		if (SkillRow == FName(FIts::UltimateRow))
		{
			Files.Add(FIts::SwellsMaterial);
		}
		if (SkillRow != FName(FIts::SupportRow) && SkillRow != FName(FIts::MovementRow))
		{
			Files.Add(FIts::EyeInSkinMaterial);
		}
		if (SkillRow == FName(FIts::HeavyRow))
		{
			Files.Add(FIts::HoleMaterial);
		}
		else if (SkillRow != FName(FIts::SupportRow))
		{
			// AND ON HAIR, which a layer finds by this name.
			Files.Add(FIts::WetMaterial);
			Files.Add(FIts::WetOnCardsMaterial);
		}
		return Files;
	}

	void GoesInside(const AActor& User, const FCataclysmVisualPlace& Place)
	{
		// CAST BY A TRAP OR BY A COPY nobody goes in: it comes out in the same moment.
		if (Place.bFromADevice || Place.bFromACopy)
		{
			return;
		}
		if (ACataclysmSwollenEnemy* const Before = ACataclysmSwollenEnemy::Of(User))
		{
			Before->EndsSoon();
		}
		// ON FROM A DEAD ONE the user is slime already, and only that flies over (`NS_Void_Slips`).
		if (const ACharacter* const Body = Cast<ACharacter>(&User); Body && !Place.bByItself)
		{
			ACataclysmSlimeFigure::Begin(*Body, FName(FIts::UltimateRow), Place.At, Place.Toward, Place.Toward - Place.At, 0.22f, /*bShrinks=*/true);
		}
		ACataclysmSwollenEnemy::Begin(User, *const_cast<AActor*>(Place.Body), Place.bByItself ? 0.06f : 0.14f);
	}

	void Play(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place)
	{
		if (!User.GetWorld() || !Has(SkillRow, Moment))
		{
			return;
		}
		const bool bNeedsABody = Moment != EMoment::Way && Moment != EMoment::ComesOutside;
		if (bNeedsABody && !IsValid(Place.Body))
		{
			return;
		}
		switch (Moment)
		{
		case EMoment::WoundShuts:
			TheWoundShuts(User, Place);
			return;
		case EMoment::OpensAgain:
			TheWoundOpens(User, Place);
			return;
		case EMoment::AlsoCut:
			ASmallTearAtTheShards(User, Place);
			return;
		case EMoment::Hit:
			if (SkillRow == FName(FIts::HeavyRow))
			{
				AHoleThroughIt(User, Place);
			}
			else
			{
				ACutInItsBack(User, Place);
			}
			return;
		case EMoment::GoesInside:
			GoesInside(User, Place);
			return;
		case EMoment::Steers:
			if (ACataclysmSwollenEnemy* const Its = ACataclysmSwollenEnemy::Of(User); Its && Its->InsideOf() == Place.Body)
			{
				Its->LooksAt(Place.Toward);
			}
			return;
		case EMoment::ComesOutside:
			if (ACataclysmSwollenEnemy* const Its = Place.bFromADevice || Place.bFromACopy ? nullptr : ACataclysmSwollenEnemy::Of(User))
			{
				Its->EndsSoon();
			}
			ItsBackSplits(User, Place);
			return;
		case EMoment::Eaten:
			if (ACataclysmSmearRun* const Its = ACataclysmSmearRun::Of(User))
			{
				Its->TakesIn(*const_cast<AActor*>(Place.Body));
			}
			return;
		case EMoment::Way:
			ACataclysmTwoDoors::Begin(User, Place.At, User.GetActorLocation());
			if (const ACharacter* const Body = Cast<ACharacter>(&User); Body && !Place.bFromADevice && !Place.bFromACopy)
			{
				// ONE STEP BEHIND THE OLD PLACE and backward into the tear that shuts round it, while the user already stabs at the new one.
				const FVector Faces = (User.GetActorLocation() - Place.At).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector());
				ACataclysmSlimeFigure::Begin(*Body, FName(FIts::SpecialRow), Place.At - Faces * 25.0, Place.At - Faces * ACataclysmTwoDoors::BehindCm, Faces, 0.25f, /*bShrinks=*/false);
			}
			return;
		case EMoment::SetsOnIt:
			ALargeEyeOver(User, *Place.Body, FMath::Max(Place.Seconds, 0.5f));
			return;
		default:
			return;
		}
	}

	AActor* Begin(const AActor& User, FName SkillRow, EMoment Moment, FName, const FCataclysmVisualPlace& Place, USceneComponent*)
	{
		if (!User.GetWorld() || !Has(SkillRow, Moment) || Place.bFromADevice || Place.bFromACopy)
		{
			return nullptr;
		}
		if (Moment == EMoment::Weapon)
		{
			return ACataclysmHollowDagger::Begin(User);
		}
		if (Moment == EMoment::Carried)
		{
			return ACataclysmSmearRun::Begin(User);
		}
		return Moment == EMoment::StillTrades && IsValid(Place.Body) && Place.Body != &User ? ASmallEyeOn(User, *Place.Body) : nullptr;
	}

	bool End(AActor& Shown)
	{
		if (ACataclysmDaggerShown* const Its = Cast<ACataclysmDaggerShown>(&Shown))
		{
			Its->EndsSoon();
			return true;
		}
		ACataclysmModelLook* const Eye = Shown.ActorHasTag(Mine) ? Cast<ACataclysmModelLook>(&Shown) : nullptr;
		if (Eye)
		{
			Eye->Close();
		}
		return Eye != nullptr;
	}

	/** One of these, empty, at a place. */
	template <typename Kind>
	Kind* Spawned(const AActor& User, const FVector& At)
	{
		UWorld* const World = User.GetWorld();
		FActorSpawnParameters Always;
		Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Always.ObjectFlags |= RF_Transient;
		return World ? World->SpawnActor<Kind>(At, FRotator::ZeroRotator, Always) : nullptr;
	}

	void InItsColour(const FCataclysmLayerPaint& Paint)
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(FName(TEXT("Void")), Primary, Secondary))
		{
			Paint.SetVectorParameterValue(TEXT("Violet"), Primary);
		}
	}

	/** BLACK AND WET from head to foot with all that the figure wears, until `ClosesAt` is told or it is taken off. */
	void Blacken(USkeletalMeshComponent& Body, FName Why)
	{
		UMaterialInterface* const Material = Body.GetWorld() ? FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::WetMaterial) : nullptr;
		const FCataclysmLayerPaint Paint = Material ? UCataclysmBodyLayers::PutOn(Body, *Material, Why) : FCataclysmLayerPaint();
		if (Paint)
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(Body.GetWorld()->GetTimeSeconds()));
			Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Never);
			InItsColour(Paint);
		}
	}

	/** Where this part is in the model as it was made, or nothing. */
	TOptional<FVector> MadeAt(const USkeletalMeshComponent& Skin, EPart Part)
	{
		const FReferenceSkeleton& Bones = Skin.GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Index = Bones.FindBoneIndex(FCataclysmBodyBones::Find(Bones, Part));
		return Index != INDEX_NONE ? TOptional<FVector>(FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Index).GetLocation()) : TOptional<FVector>();
	}
}

const TCHAR* const FCataclysmVoidDaggerLook::SupportRow = TEXT("Void_Dagger_Support");
const TCHAR* const FCataclysmVoidDaggerLook::HeavyRow = TEXT("Void_Dagger_Heavy");
const TCHAR* const FCataclysmVoidDaggerLook::UltimateRow = TEXT("Void_Dagger_Ultimate");
const TCHAR* const FCataclysmVoidDaggerLook::MovementRow = TEXT("Void_Dagger_Movement");
const TCHAR* const FCataclysmVoidDaggerLook::SpecialRow = TEXT("Void_Dagger_Special");
const TCHAR* const FCataclysmVoidDaggerLook::SwellsMaterial = TEXT("/Game/Effects/Materials/M_Void_Swells.M_Void_Swells");
const TCHAR* const FCataclysmVoidDaggerLook::OutlineMaterial = TEXT("/Game/Effects/Materials/M_Void_Outline.M_Void_Outline");
const TCHAR* const FCataclysmVoidDaggerLook::WetMaterial = TEXT("/Game/Effects/Materials/M_Void_WetAll.M_Void_WetAll");
const TCHAR* const FCataclysmVoidDaggerLook::WetOnCardsMaterial = TEXT("/Game/Effects/Materials/MI_Void_WetAll_Cards.MI_Void_WetAll_Cards");
const TCHAR* const FCataclysmVoidDaggerLook::EyeInSkinMaterial = TEXT("/Game/Effects/Materials/M_Void_EyeInSkin.M_Void_EyeInSkin");
const TCHAR* const FCataclysmVoidDaggerLook::HoleMaterial = TEXT("/Game/Effects/Materials/M_Void_StabHole.M_Void_StabHole");

const FCataclysmOtherLook FCataclysmVoidDaggerLook::Look = {&CataclysmVoidDaggerLookFile::Has, &CataclysmVoidDaggerLookFile::FilesOf, &CataclysmVoidDaggerLookFile::Play,
															&CataclysmVoidDaggerLookFile::Begin, &CataclysmVoidDaggerLookFile::End};

int32 FCataclysmVoidDaggerLook::EyesAfter(float Seconds)
{
	return FMath::Clamp(FewestEyes + FMath::FloorToInt32((MostEyes - FewestEyes) * FMath::Max(Seconds, 0.0f) / EyesInSeconds + 0.001f), FewestEyes, MostEyes);
}

TArray<FVector> FCataclysmVoidDaggerLook::EyePlaces(const AActor& Body)
{
	using namespace CataclysmVoidDaggerLookFile;
	TArray<FVector> Places;
	const FVector Camera = Body.GetWorld() ? FCataclysmVoidForms::TowardTheCamera(*Body.GetWorld()) : FVector::UpVector;
	for (const FEyeSpot& Spot : Spots)
	{
		Places.Add(EyeIn(Body, Spot, Camera.RotateAngleAxis(Spot.Degrees, FVector::UpVector)).At);
	}
	return Places;
}

float FCataclysmVoidDaggerLook::JerkAt(double Seconds)
{
	// STILL, a start, and on slowly. Two beats of unlike length, so that it is no march.
	const double In = FMath::Fmod(FMath::Max(Seconds, 0.0), 0.97);
	const double Beat = In < 0.43 ? In : (In - 0.43) * 0.8;
	return Beat < 0.16 ? 0.05f : Beat < 0.28 ? 2.6f : 0.7f;
}

int32 FCataclysmVoidDaggerLook::EndWithTheFloor(UWorld& World)
{
	TArray<ACataclysmDaggerShown*> Going;
	for (TActorIterator<ACataclysmDaggerShown> It(&World); It; ++It)
	{
		Going.Add(*It);
	}
	for (ACataclysmDaggerShown* const One : Going)
	{
		One->Destroy();
	}
	return Going.Num();
}

// ---------------------------------------------------------------- what they have in common

ACataclysmDaggerShown::ACataclysmDaggerShown()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ACataclysmDaggerShown::ItsUserLives() const
{
	const AActor* const Its = User.Get();
	return Its && !UCataclysmSkillEffects::IsDead(Its);
}

void ACataclysmDaggerShown::EndsSoon()
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Forms)
	{
		if (One.IsValid())
		{
			One->Close();
		}
	}
	SetLifeSpan(ClosesSeconds);
}

void ACataclysmDaggerShown::EndPlay(const EEndPlayReason::Type Reason)
{
	for (const TWeakObjectPtr<ACataclysmModelLook>& One : Forms)
	{
		if (One.IsValid() && Reason == EEndPlayReason::Destroyed)
		{
			One->Destroy();
		}
	}
	Forms.Reset();
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- the hollow dagger

ACataclysmHollowDagger* ACataclysmHollowDagger::Begin(const AActor& User)
{
	using namespace CataclysmVoidDaggerLookFile;
	const ACharacter* const Body = Cast<ACharacter>(&User);
	UStaticMeshComponent* const Weapon = Body && !UCataclysmSkillEffects::IsDead(&User) ? FCataclysmSkillBodies::WeaponInTheHand(*Body, FName(FIts::SupportRow)) : nullptr;
	ACataclysmHollowDagger* const Made = Weapon && Weapon->GetStaticMesh() ? Spawned<ACataclysmHollowDagger>(User, User.GetActorLocation()) : nullptr;
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->On = Weapon;
	Made->Model = Weapon->GetStaticMesh();
	if (UMaterialInterface* const Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::OutlineMaterial))
	{
		const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Weapon, *Material, Outline);
		if (Paint)
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(User.GetWorld()->GetTimeSeconds()));
			Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Never);
			Paint.SetVectorParameterValue(TEXT("Middle"), FLinearColor(Weapon->GetStaticMesh()->GetBoundingBox().GetCenter()));
			InItsColour(Paint);
		}
	}
	// SLIME HANGS FROM IT, so that so small a blade is seen to have become something else. Each strand from a place of its own on the blade.
	const double Blade = FCataclysmSkillBodies::StrikingEndCm(*Weapon);
	const double Hand = Weapon->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z;
	for (const double Share : {0.35, 0.8})
	{
		const FVector At = Weapon->GetComponentTransform().TransformPosition(FVector(0.0, 0.0, Hand + Blade * Share));
		FCataclysmModelHold Holds;
		Holds.On = HingeAt(*Made, At, Weapon);
		const FCataclysmVoidFormAsk Strands = Form(EForm::Drips, At, At, 15.0, 4.0, /*Seconds=*/0.0f);
		Made->Forms.Add(FCataclysmVoidForms::Show(User, MakeArrayView(&Strands, 1), Holds));
	}
	// TEN TIMES A SECOND: nobody sees the edge of a dagger on another weapon for longer than that.
	Made->GetWorldTimerManager().SetTimer(Made->Asking, Made, &ACataclysmHollowDagger::Ask, 0.1f, /*bLoop=*/true);
	return Made;
}

bool ACataclysmHollowDagger::IsStillHeld() const
{
	const ACharacter* const Body = Cast<ACharacter>(User.Get());
	const UStaticMeshComponent* const Weapon = On.Get();
	return Body && Weapon && Model.IsValid() && ItsUserLives() && Weapon->GetStaticMesh() == Model.Get()
		&& FCataclysmSkillBodies::WeaponInTheHand(*Body, FName(FCataclysmVoidDaggerLook::SupportRow)) == Weapon;
}

void ACataclysmHollowDagger::Ask()
{
	if (!IsStillHeld())
	{
		Destroy();
		return;
	}
	// OUT OF SIGHT WITH THE USER, as it slips into an enemy: what hangs here asks this actor whether it is seen.
	SetActorHiddenInGame(User->IsHidden());
}

void ACataclysmHollowDagger::EndsSoon()
{
	using namespace CataclysmVoidDaggerLookFile;
	UStaticMeshComponent* const Weapon = On.Get();
	if (UMaterialInterface* const Material = !bEnding && Weapon && UCataclysmBodyLayers::Has(*Weapon, Outline)
			? FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::OutlineMaterial) : nullptr)
	{
		const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Weapon, *Material, Outline);
		if (Paint)
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
		}
	}
	Super::EndsSoon();
}

void ACataclysmHollowDagger::EndPlay(const EEndPlayReason::Type Reason)
{
	// NOT WHEN A NEWER ONE LIES ON THE SAME BLADE by now: a use that followed at once.
	bool bAnotherIsThere = false;
	for (TActorIterator<ACataclysmHollowDagger> It(GetWorld()); It; ++It)
	{
		bAnotherIsThere |= *It != this && !It->bEnding && It->On == On;
	}
	if (UStaticMeshComponent* const Weapon = On.Get(); Weapon && !bAnotherIsThere)
	{
		UCataclysmBodyLayers::TakeOff(*Weapon, CataclysmVoidDaggerLookFile::Outline);
	}
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- what hangs on enemies, and whose it is

void ACataclysmDaggerWatch::Over(const AActor& User, ACataclysmModelLook* Made)
{
	if (!Made)
	{
		return;
	}
	for (TActorIterator<ACataclysmDaggerWatch> It(User.GetWorld()); It; ++It)
	{
		if (!It->bEnding && !It->IsActorBeingDestroyed() && It->User.Get() == &User)
		{
			It->Forms.Add(Made);
			return;
		}
	}
	ACataclysmDaggerWatch* const Its = CataclysmVoidDaggerLookFile::Spawned<ACataclysmDaggerWatch>(User, User.GetActorLocation());
	if (!Its)
	{
		return;
	}
	Its->User = &User;
	Its->Forms.Add(Made);
	const ACharacter* const Body = Cast<ACharacter>(&User);
	const UStaticMeshComponent* const Held = Body ? FCataclysmSkillBodies::WeaponInTheHand(*Body, FName(FCataclysmVoidDaggerLook::SupportRow)) : nullptr;
	Its->Dagger = Held;
	Its->Model = Held ? Held->GetStaticMesh() : nullptr;
	Its->GetWorldTimerManager().SetTimer(Its->Asking, Its, &ACataclysmDaggerWatch::Ask, 0.1f, /*bLoop=*/true);
}

void ACataclysmDaggerWatch::Ask()
{
	Forms.RemoveAll([](const TWeakObjectPtr<ACataclysmModelLook>& One) { return !One.IsValid() || One->IsEnding(); });
	if (Forms.IsEmpty())
	{
		Destroy();
		return;
	}
	const ACharacter* const Body = Cast<ACharacter>(User.Get());
	const UStaticMeshComponent* const Held = Body && Model.IsValid() ? FCataclysmSkillBodies::WeaponInTheHand(*Body, FName(FCataclysmVoidDaggerLook::SupportRow)) : nullptr;
	if (!ItsUserLives() || (Model.IsValid() && (!Held || Held != Dagger.Get() || Held->GetStaticMesh() != Model.Get())))
	{
		EndsSoon();
	}
}

// ---------------------------------------------------------------- the enemy that swells

ACataclysmSwollenEnemy::ACataclysmSwollenEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	// AFTER THE BODY HAS MOVED and before it is drawn.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

ACataclysmSwollenEnemy* ACataclysmSwollenEnemy::Of(const AActor& User)
{
	for (TActorIterator<ACataclysmSwollenEnemy> It(User.GetWorld()); It; ++It)
	{
		if (!It->bEnding && !It->IsActorBeingDestroyed() && It->User.Get() == &User)
		{
			return *It;
		}
	}
	return nullptr;
}

ACataclysmSwollenEnemy* ACataclysmSwollenEnemy::Begin(const AActor& User, AActor& Host, float AfterSeconds)
{
	using namespace CataclysmVoidDaggerLookFile;
	ACataclysmSwollenEnemy* const Made = Spawned<ACataclysmSwollenEnemy>(User, Host.GetActorLocation());
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	Made->Host = &Host;
	Made->BeganAt = User.GetWorld()->GetTimeSeconds() + AfterSeconds;
	USkeletalMeshComponent* const Skin = SkinOf(&Host);
	Made->Skin = Skin;
	UMaterialInterface* const Material = Skin ? FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::SwellsMaterial) : nullptr;
	if (!Material)
	{
		return Made;
	}
	Made->Coat = UCataclysmBodyLayers::PutOn(*Skin, *Material, Swells);
	if (!Made->Coat)
	{
		return Made;
	}
	const double Times = FMath::Max(FMath::Abs(Skin->GetComponentScale().Z), 0.001);
	const double High = HeightOf(&Host);
	const FVector FarAway(0.0, 0.0, -10000.0);
	Made->Coat.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(Made->BeganAt));
	Made->Coat.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Never);
	// THE BODY AS ITS MODEL WAS MADE: its middle line, how high it is there, and its hands, which do not swell.
	Made->Coat.SetVectorParameterValue(TEXT("MadeMiddle"), FLinearColor(MadeAt(*Skin, EPart::Hips).Get(FVector(0.0, 0.0, 0.5 * High / Times))));
	Made->Coat.SetVectorParameterValue(TEXT("HandR"), FLinearColor(MadeAt(*Skin, EPart::RightHand).Get(FarAway)));
	Made->Coat.SetVectorParameterValue(TEXT("HandL"), FLinearColor(MadeAt(*Skin, EPart::LeftHand).Get(FarAway)));
	Made->Coat.SetScalarParameterValue(TEXT("MadeHigh"), static_cast<float>(High / Times));
	Made->Coat.SetScalarParameterValue(TEXT("OutCm"), static_cast<float>(High) * FIts::SwellsShare);
	Made->Coat.SetScalarParameterValue(TEXT("FullIn"), FIts::EyesInSeconds);
	InItsColour(Made->Coat);
	return Made;
}

void ACataclysmSwollenEnemy::OpenAnEye()
{
	using namespace CataclysmVoidDaggerLookFile;
	const AActor* const Whose = User.Get();
	AActor* const Body = Host.Get();
	UWorld* const World = GetWorld();
	if (!Whose || !Body || !World)
	{
		return;
	}
	if (Eyes.Num() >= static_cast<int32>(UE_ARRAY_COUNT(Spots)))
	{
		return;
	}
	const FEyeSpot& Spot = Spots[Eyes.Num()];
	const double High = HeightOf(Body);
	const FVector Camera = FCataclysmVoidForms::TowardTheCamera(*World);
	const FVector Out = Camera.RotateAngleAxis(Spot.Degrees, FVector::UpVector);
	const FOnBody Part = EyeIn(*Body, Spot, Out);
	// ITS MIDDLE LIES IN THE SKIN, so half of it is sunk in. Belly and back have swollen by then, by a third of what the coat may push them out on the whole.
	const bool bSwells = Spot.Part == EPart::Chest || Spot.Part == EPart::Hips;
	const double Wide = FMath::Clamp(High * 0.11, 11.0, 60.0) * Spot.Large;
	const FVector At = Part.At + Out * (bSwells ? FCataclysmVoidDaggerLook::SwellsShare * High * 0.33 : 0.0);

	FEye& Eye = Eyes.AddDefaulted_GetRef();
	Eye.At = HingeAt(*this, At, Part.Holds.On, Part.Holds.Bone);
	Eye.Away = (Camera + FVector(FMath::FRandRange(-0.5, 0.5), FMath::FRandRange(-0.5, 0.5), 0.5)).GetSafeNormal();
	Eye.LooksElsewhereAt = World->GetTimeSeconds() + FMath::FRandRange(0.35, 0.9);
	const FVector Looks = Aim.IsSet() ? *Aim : At + Eye.Away * 300.0;
	Eye.Began = FCataclysmVoidForms::EyeLooks(*World, At, Looks);
	FCataclysmModelHold Holds;
	Holds.On = Eye.At.Get();
	FCataclysmVoidFormAsk Ask = Form(EForm::Eye, At, Looks, Wide, Wide, /*Seconds=*/0.0f);
	Ask.OtherSkin = FCataclysmVoidDaggerLook::EyeInSkinMaterial;
	Forms.Add(FCataclysmVoidForms::Show(*Whose, MakeArrayView(&Ask, 1), Holds));
}

void ACataclysmSwollenEnemy::LooksAt(const FVector& There)
{
	Aim = There;
	AimedAt = GetWorld()->GetTimeSeconds();
}

void ACataclysmSwollenEnemy::GoEvenly()
{
	// GIVEN BACK ONLY WHAT IS STILL THIS ONE'S: another rule may have stopped it meanwhile.
	if (USkeletalMeshComponent* const Its = Skin.Get(); Its && WrittenRate >= 0.0f && Its->GlobalAnimRateScale == WrittenRate)
	{
		Its->GlobalAnimRateScale = OwnRate;
	}
	WrittenRate = -1.0f;
}

void ACataclysmSwollenEnemy::GoInJerks()
{
	USkeletalMeshComponent* const Its = Skin.Get();
	ACataclysmEnemyCharacter* const Creature = Cast<ACataclysmEnemyCharacter>(Host.Get());
	const UAnimInstance* const Graph = Its ? Its->GetAnimInstance() : nullptr;
	// ONLY HOW ITS STEPS PLAY, WHILE IT WALKS. Never a Boss, which does not obey, and never in an attack, whose blow is timed by what it plays.
	const bool bWalks = Its && Creature && !Creature->IsBoss() && !bEnding && Aim.IsSet() && GetWorld()->GetTimeSeconds() < AimedAt + 0.3
		&& Creature->GetVelocity().Size2D() > 20.0 && !FCataclysmKneel::HoldsItsPace(Creature) && !(Graph && Graph->IsAnyMontagePlaying())
		&& !UCataclysmCreatureAnimInstance::PlaysAOneShot(Its);
	if (!bWalks)
	{
		GoEvenly();
		return;
	}
	if (WrittenRate < 0.0f || Its->GlobalAnimRateScale != WrittenRate)
	{
		// WRITTEN ANEW BY THE CREATURE ITSELF, which fits its steps to its size.
		OwnRate = Its->GlobalAnimRateScale;
	}
	WrittenRate = OwnRate * FCataclysmVoidDaggerLook::JerkAt(GetWorld()->GetTimeSeconds() - BeganAt);
	Its->GlobalAnimRateScale = WrittenRate;
}

void ACataclysmSwollenEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* const World = GetWorld();
	if (!World || bEnding)
	{
		return;
	}
	// NOBODY IS INSIDE ANY MORE, however that came about: cancelled, dead, the floor gone.
	const AActor* const Whose = User.Get();
	const UCataclysmMovementSkill* const Stay = Whose ? UCataclysmMovementSkill::StayOf(Whose) : nullptr;
	if (!Host.IsValid() || !ItsUserLives() || !Stay || !Stay->IsInside())
	{
		EndsSoon();
		return;
	}
	// WHAT THE PLAYER DOES NOT SEE is not given away by its eyes.
	SetActorHiddenInGame(Host->IsHidden());
	const double Now = World->GetTimeSeconds();
	// ONE IN A FRAME, so that even many do not open together.
	if (Now >= BeganAt && Eyes.Num() < FCataclysmVoidDaggerLook::EyesAfter(static_cast<float>(Now - BeganAt)))
	{
		OpenAnEye();
	}
	for (FEye& Eye : Eyes)
	{
		USceneComponent* const Hinge = Eye.At.Get();
		if (!Hinge)
		{
			continue;
		}
		const FVector At = Hinge->GetComponentLocation();
		if (!Aim.IsSet() && Now > Eye.LooksElsewhereAt)
		{
			Eye.LooksElsewhereAt = Now + FMath::FRandRange(0.35, 0.9);
			Eye.Away = (FCataclysmVoidForms::TowardTheCamera(*World)
						+ FVector(FMath::FRandRange(-0.9, 0.9), FMath::FRandRange(-0.9, 0.9), FMath::FRandRange(0.1, 0.9))).GetSafeNormal();
		}
		const FQuat Looks = FCataclysmVoidForms::EyeLooks(*World, At, Aim.IsSet() ? *Aim : At + Eye.Away * 300.0) * Eye.Began.Inverse();
		Hinge->SetWorldRotation(FMath::QInterpTo(Hinge->GetComponentQuat(), Looks, DeltaSeconds, 12.0f));
	}
	GoInJerks();
}

void ACataclysmSwollenEnemy::EndsSoon()
{
	if (!bEnding)
	{
		GoEvenly();
		if (Coat)
		{
			Coat.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
		}
	}
	Super::EndsSoon();
}

void ACataclysmSwollenEnemy::EndPlay(const EEndPlayReason::Type Reason)
{
	GoEvenly();
	// NOT WHEN SOMEBODY IS INSIDE THE SAME BODY AGAIN by now.
	bool bAnotherIsThere = false;
	for (TActorIterator<ACataclysmSwollenEnemy> It(GetWorld()); It; ++It)
	{
		bAnotherIsThere |= *It != this && !It->bEnding && It->Skin == Skin;
	}
	if (USkeletalMeshComponent* const Its = Skin.Get(); Its && !bAnotherIsThere)
	{
		UCataclysmBodyLayers::TakeOff(*Its, CataclysmVoidDaggerLookFile::Swells);
	}
	Eyes.Reset();
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- the copy under slime

ACataclysmSlimeFigure::ACataclysmSlimeFigure()
{
	PrimaryActorTick.bCanEverTick = true;
}

ACataclysmSlimeFigure* ACataclysmSlimeFigure::Begin(const ACharacter& Of, FName SkillRow, const FVector& From, const FVector& To, const FVector& Faces, float Seconds, bool bShrinks)
{
	using namespace CataclysmVoidDaggerLookFile;
	USkeletalMeshComponent* const Theirs = SkinOf(&Of);
	if (!Theirs)
	{
		return nullptr;
	}
	for (TActorIterator<ACataclysmSlimeFigure> It(Of.GetWorld()); It; ++It)
	{
		if (It->User.Get() == &Of)
		{
			It->Destroy();
		}
	}
	ACataclysmSlimeFigure* const Made = Spawned<ACataclysmSlimeFigure>(Of, From);
	if (!Made)
	{
		return nullptr;
	}
	// THE CLIP THAT THE USER'S OWN BODY NEVER PLAYS: it is hidden, or somewhere else.
	const FCataclysmSkillMovement* const Movement = FCataclysmSkillMovements::Find(SkillRow, ECataclysmMovementPart::Otherwise, 0);
	UAnimSequence* const Clip = Movement ? FCataclysmSkillMovements::ClipAt(Movement->Path) : nullptr;
	Made->User = &Of;
	Made->From = From;
	Made->To = To;
	Made->BeganAt = Of.GetWorld()->GetTimeSeconds();
	Made->Within = FMath::Min(Seconds, MostSeconds - 0.02f);
	Made->bShrinking = bShrinks;
	Made->SetActorRotation(FRotator(0.0, Faces.GetSafeNormal2D(UE_SMALL_NUMBER, Of.GetActorForwardVector()).Rotation().Yaw, 0.0));
	Made->SetLifeSpan(Made->Within);
	USkeletalMeshComponent* Look = nullptr;
	if (CataclysmPlayerFigure::IsOurOwn(Of, *Theirs))
	{
		// THE WHOLE PERSON, with what it wears and holds.
		CataclysmPlayerFigure::FCopyAs As;
		As.bStill = Clip == nullptr;
		As.bWhatItHolds = true;
		Look = CataclysmPlayerFigure::CopyOf(*Made, *Theirs, As).Body;
	}
	else
	{
		Look = NewObject<USkeletalMeshComponent>(Made);
		Look->SetupAttachment(Made->GetRootComponent());
		Look->SetRelativeTransform(Theirs->GetRelativeTransform());
		Look->SetSkeletalMeshAsset(Theirs->GetSkeletalMeshAsset());
		Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Look->SetCanEverAffectNavigation(false);
		Look->SetCastShadow(false);
		Look->RegisterComponent();
	}
	if (!Look)
	{
		Made->Destroy();
		return nullptr;
	}
	Blacken(*Look, OfTheCopy);
	if (Clip)
	{
		UCataclysmCreatureAnimInstance::PlayOneShot(Look, Clip, FMath::Max(1.0f, Clip->GetPlayLength() / Made->Within), /*BlendInSeconds=*/0.0f, /*BlendOutSeconds=*/0.0f, 0.0f);
	}
	return Made;
}

void ACataclysmSlimeFigure::EndsSoon()
{
	Destroy();
}

void ACataclysmSlimeFigure::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!ItsUserLives())
	{
		Destroy();
		return;
	}
	const float Share = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - BeganAt) / FMath::Max(Within, 0.01f), 0.0f, 1.0f);
	// INTO A BODY FASTER AND FASTER, drawn thin at the end; through a door at one step's own pace.
	SetActorLocation(FMath::Lerp(From, To, static_cast<double>(bShrinking ? FMath::Square(Share) : Share)));
	if (bShrinking)
	{
		const double Thin = FMath::Lerp(1.0, 0.3, static_cast<double>(FMath::SmoothStep(0.55f, 1.0f, Share)));
		SetActorScale3D(FVector(1.0, Thin, Thin));
	}
	else
	{
		SetActorScale3D(FVector(FMath::Lerp(1.0, 0.45, static_cast<double>(FMath::SmoothStep(0.6f, 1.0f, Share))), 1.0, 1.0));
	}
}

// ---------------------------------------------------------------- the run

ACataclysmSmearRun::ACataclysmSmearRun()
{
	PrimaryActorTick.bCanEverTick = true;
}

ACataclysmSmearRun* ACataclysmSmearRun::Of(const AActor& User)
{
	for (TActorIterator<ACataclysmSmearRun> It(User.GetWorld()); It; ++It)
	{
		if (!It->bEnding && !It->IsActorBeingDestroyed() && It->User.Get() == &User)
		{
			return *It;
		}
	}
	return nullptr;
}

ACataclysmSmearRun* ACataclysmSmearRun::Begin(const AActor& User)
{
	using namespace CataclysmVoidDaggerLookFile;
	ACataclysmSmearRun* const Made = Spawned<ACataclysmSmearRun>(User, User.GetActorLocation());
	if (!Made)
	{
		return nullptr;
	}
	Made->User = &User;
	if (USkeletalMeshComponent* const Skin = SkinOf(&User))
	{
		Blacken(*Skin, Smear);
	}
	return Made;
}

void ACataclysmSmearRun::TakesIn(AActor& Dead)
{
	using namespace CataclysmVoidDaggerLookFile;
	const AActor* const Whose = User.Get();
	if (bEnding || !Whose)
	{
		return;
	}
	++Counted;
	const FVector At = FCataclysmBodySlide::SeenAt(Dead);
	const FVector Into = Whose->GetActorLocation() - FVector(0.0, 0.0, 30.0);
	const FCataclysmVoidFormAsk Asks[] = {Form(EForm::Threads, At + FVector(0.0, 0.0, 25.0), Into, 0.0, 12.0, 0.35f),
										  Form(EForm::Threads, At - FVector(0.0, 0.0, 20.0), Into, 0.0, 12.0, 0.35f)};
	Forms.Add(FCataclysmVoidForms::Show(*Whose, Asks));
	if (USkeletalMeshComponent* const Skin = SkinOf(&Dead))
	{
		FTaken& One = Going.AddDefaulted_GetRef();
		One.Body = &Dead;
		One.Scale = Skin->GetRelativeScale3D();
		One.From = GetWorld()->GetTimeSeconds();
		Blacken(*Skin, Smear);
	}
	// AND THE SMEAR IS LONGER FROM THE FIRST ONE ON, asked for once.
	if (Counted == 1)
	{
		Longer = FCataclysmSkillVisuals::BeginLasting(const_cast<AActor*>(Whose), FName(FIts::MovementRow), FName(TEXT("Void")), EMoment::Fed);
	}
}

void ACataclysmSmearRun::Draw(FTaken& One, const FVector& By, float Share)
{
	AActor* const Body = One.Body.Get();
	USkeletalMeshComponent* const Skin = CataclysmVoidDaggerLookFile::SkinOf(Body);
	// A HEAP OF LOOSE BONES is moved by nobody but itself. What others moved the body by stays, as `FCataclysmBodySlide` does it.
	if (Skin && !Skin->IsSimulatingPhysics())
	{
		const FVector Now = Body->GetActorTransform().InverseTransformVector(By * Share);
		Skin->SetRelativeLocation(Skin->GetRelativeLocation() - One.Moved + Now);
		Skin->SetRelativeScale3D(One.Scale * FMath::Lerp(1.0, 0.25, static_cast<double>(Share)));
		One.Moved = Now;
	}
}

void ACataclysmSmearRun::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	using namespace CataclysmVoidDaggerLookFile;
	const AActor* const Whose = User.Get();
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = Going.CreateIterator(); It; ++It)
	{
		AActor* const Body = It->Body.Get();
		const float Share = static_cast<float>((Now - It->From) / TakesSeconds);
		if (Body && Whose && Share < 1.0f)
		{
			// AFTER THE USER, but never farther than three metres: it is taken by the smear, which is there already.
			Draw(*It, (Whose->GetActorLocation() - Body->GetActorLocation()).GetClampedToMaxSize(300.0), FMath::Square(Share));
			continue;
		}
		// GONE, AND ITS BODY WHERE AND AS LARGE AS IT WAS, for whoever raises the dead. One that lives after all is not hidden.
		Draw(*It, FVector::ZeroVector, 0.0f);
		if (USkeletalMeshComponent* const Skin = SkinOf(Body))
		{
			UCataclysmBodyLayers::TakeOff(*Skin, Smear);
		}
		if (Body && UCataclysmSkillEffects::IsDead(Body))
		{
			Body->SetActorHiddenInGame(true);
		}
		It.RemoveCurrent();
	}
	if (!bEnding && !ItsUserLives())
	{
		EndsSoon();
	}
}

void ACataclysmSmearRun::EndsSoon()
{
	if (!bEnding)
	{
		FCataclysmSkillVisuals::EndLasting(Longer);
		using namespace CataclysmVoidDaggerLookFile;
		USkeletalMeshComponent* const Skin = SkinOf(User.Get());
		if (UMaterialInterface* const Material = Skin && UCataclysmBodyLayers::Has(*Skin, Smear) ? FCataclysmReadyAssets::Get<UMaterialInterface>(FIts::WetMaterial) : nullptr)
		{
			if (const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Skin, *Material, Smear))
			{
				Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(GetWorld()->GetTimeSeconds()));
			}
		}
	}
	Super::EndsSoon();
}

void ACataclysmSmearRun::EndPlay(const EEndPlayReason::Type Reason)
{
	using namespace CataclysmVoidDaggerLookFile;
	for (FTaken& One : Going)
	{
		Draw(One, FVector::ZeroVector, 0.0f);
		if (USkeletalMeshComponent* const Skin = SkinOf(One.Body.Get()))
		{
			UCataclysmBodyLayers::TakeOff(*Skin, Smear);
		}
	}
	Going.Reset();
	FCataclysmSkillVisuals::EndLasting(Longer);
	// NOT WHEN A SECOND RUN AT ONCE has laid it on again.
	bool bAnotherIsThere = false;
	for (TActorIterator<ACataclysmSmearRun> It(GetWorld()); It; ++It)
	{
		bAnotherIsThere |= *It != this && !It->bEnding && It->User == User;
	}
	if (USkeletalMeshComponent* const Skin = bAnotherIsThere ? nullptr : SkinOf(User.Get()))
	{
		UCataclysmBodyLayers::TakeOff(*Skin, Smear);
	}
	Super::EndPlay(Reason);
}

// ---------------------------------------------------------------- the two doors

ACataclysmTwoDoors::ACataclysmTwoDoors()
{
	PrimaryActorTick.bCanEverTick = true;
}

ACataclysmTwoDoors* ACataclysmTwoDoors::Begin(const AActor& User, const FVector& Left, const FVector& Reached)
{
	using namespace CataclysmVoidDaggerLookFile;
	ACataclysmTwoDoors* const Made = Spawned<ACataclysmTwoDoors>(User, Left);
	if (!Made)
	{
		return nullptr;
	}
	constexpr double HighCm = 205.0;
	constexpr double WideCm = 105.0;
	/** Half of what the material has by itself (`SCALARS` in `tools/generate_void_forms.py`). */
	constexpr float LipsSheen = 0.275f;
	Made->User = &User;
	Made->BeganAt = User.GetWorld()->GetTimeSeconds();
	Made->SetLifeSpan(Seconds + 0.1f);
	const FVector Way = (Reached - Left).GetSafeNormal2D(UE_SMALL_NUMBER, User.GetActorForwardVector());
	// BEHIND THE USER where it stood, and behind the enemy where that stood: both away from each other.
	Made->Places[0] = Left - Way * BehindCm;
	Made->Places[1] = Reached + Way * BehindCm;
	const FVector Across = (FCataclysmVoidForms::TowardTheCamera(*User.GetWorld()) ^ FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	for (int32 Which = 0; Which < 2; ++Which)
	{
		// ONE IS HUNG ON ITS LEFT EDGE and the other on its right.
		const double Side = Which == 0 ? 1.0 : -1.0;
		Made->Hinges[Which] = HingeAt(*Made, Made->Places[Which] + Across * Side * WideCm * 0.5, nullptr);
		FCataclysmModelHold Holds;
		Holds.On = Made->Hinges[Which];
		const FVector Middle = Made->Places[Which] + FVector(0.0, 0.0, 12.0);
		const FCataclysmVoidFormAsk Door = Form(EForm::Tear, Middle, Middle + FVector::UpVector * 100.0, HighCm, WideCm, Seconds);
		ACataclysmModelLook* const Shown = FCataclysmVoidForms::Show(User, MakeArrayView(&Door, 1), Holds);
		if (Shown)
		{
			// ITS WET LIPS HALF AS BRIGHT as those of a small tear: as large as a door they were pale lavender (2027-01-01).
			Shown->Paint(TEXT("Sheen"), LipsSheen);
		}
		Made->Forms.Add(Shown);
	}
	Made->Turn();
	return Made;
}

void ACataclysmTwoDoors::Turn()
{
	const float Share = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - BeganAt) / TurnsSeconds, 0.0f, 1.0f);
	// FROM STANDING OPEN, THROUGH ITS FULL WIDTH, TO THE OTHER SIDE. Never quite on edge, where a tear is a line.
	const float Turned = FMath::InterpEaseInOut(-68.0f, 64.0f, Share, 1.6f);
	for (int32 Which = 0; Which < 2; ++Which)
	{
		if (Hinges[Which])
		{
			Hinges[Which]->SetWorldRotation(FRotator(0.0f, Which == 0 ? Turned : -Turned, 0.0f));
		}
	}
}

void ACataclysmTwoDoors::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Turn();
	if (!bEnding && !ItsUserLives())
	{
		EndsSoon();
	}
}
