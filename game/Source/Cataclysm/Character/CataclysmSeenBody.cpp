// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmSeenBody.h"

#include "Character/CataclysmBodyParts.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace CataclysmSeenBodyFile
{
	/** Its stated height at the size it has now, or nought. As `UCataclysmCombatOverlay::AnchorHeightFor` reads it for the health bar. */
	float StatedHeightCm(const AActor& One)
	{
		const ACataclysmCharacterBase* const Character = Cast<ACataclysmCharacterBase>(&One);
		const UCapsuleComponent* const Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
		return Capsule && Character->SeenHeightCm() > 0.0f ? Character->SeenHeightCm() * Capsule->GetShapeScale() : 0.0f;
	}

	float RisenCm(const AActor& One)
	{
		const ACataclysmCharacterBase* const Character = Cast<ACataclysmCharacterBase>(&One);
		return Character ? Character->SeenRisenCm() : 0.0f;
	}
}

bool FCataclysmSeenBody::KnowsItsHeight(const AActor& One)
{
	return CataclysmSeenBodyFile::StatedHeightCm(One) > 0.0f;
}

float FCataclysmSeenBody::HeightCm(const AActor& One)
{
	const float Stated = CataclysmSeenBodyFile::StatedHeightCm(One);
	return Stated > 0.0f ? Stated : One.GetSimpleCollisionHalfHeight() * 2.0f;
}

float FCataclysmSeenBody::MiddleOverTheCapsulesCm(float SeenHeightCm, float CapsuleHalfHeightCm, float RisenCm)
{
	// ITS FEET ARE ON THE CAPSULE'S BOTTOM, so its middle is half its own height above that.
	return (SeenHeightCm > 0.0f ? SeenHeightCm * 0.5f - CapsuleHalfHeightCm : 0.0f) + RisenCm;
}

float FCataclysmSeenBody::MiddleOverTheCapsulesCm(const AActor& One)
{
	return MiddleOverTheCapsulesCm(CataclysmSeenBodyFile::StatedHeightCm(One), One.GetSimpleCollisionHalfHeight(), CataclysmSeenBodyFile::RisenCm(One));
}

FVector FCataclysmSeenBody::MiddleAt(const AActor& One)
{
	return OnTheSeen(One, FCataclysmBodySlide::SeenAt(One));
}

FVector FCataclysmSeenBody::OnTheSeen(const AActor& One, const FVector& AgainstTheCapsule)
{
	return AgainstTheCapsule + FVector(0.0, 0.0, MiddleOverTheCapsulesCm(One));
}

FVector FCataclysmSeenBody::SkinToward(const AActor& One, const FVector& From)
{
	const FVector Middle = MiddleAt(One);
	const double FarCm = FVector::Dist2D(From, Middle);
	const FVector Way = (From - Middle).GetSafeNormal2D();
	const ACataclysmCharacterBase* const Character = Cast<ACataclysmCharacterBase>(&One);
	const USkeletalMeshComponent* const Body = Character ? Character->GetMesh() : nullptr;
	UCataclysmBodyParts* const Parts = Body && !Way.IsZero() ? UCataclysmBodyParts::In(One.GetWorld()) : nullptr;
	FCataclysmBodyShapes* const Shapes = Parts ? Parts->ShapesOf(Character) : nullptr;
	if (!Shapes)
	{
		return Middle;
	}
	// THE PARTS ARE WHERE THE RULES HAVE THE BODY (`FCataclysmBodySlide::StandsByTheRules`), and it is seen as far from there as it has yet to slide.
	const FVector YetToSlide = FCataclysmBodySlide::SeenAt(One) - One.GetActorLocation();
	const FVector ByTheRules = Middle - YetToSlide;
	const double HighCm = HeightCm(One);
	// AT THE HEIGHT OF ITS MIDDLE FIRST. UNDER A BODY ON FOUR LEGS that line can pass between them, so then at its flank, and then at its knees.
	for (const double OfItsHeight : {0.5, 0.7, 0.3})
	{
		const FVector Inside = ByTheRules + FVector(0.0, 0.0, (OfItsHeight - 0.5) * HighCm);
		float MetAfterCm = 0.0f;
		FVector Met = FVector::ZeroVector;
		int32 Part = INDEX_NONE;
		if (Shapes->MetByRay(*Body, Inside + Way * FMath::Min(FarCm, AskedFromAtMostCm), Inside, MetAfterCm, Met, Part))
		{
			return Met + YetToSlide;
		}
	}
	return Middle;
}
