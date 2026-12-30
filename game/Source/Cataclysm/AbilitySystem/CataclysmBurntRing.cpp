// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmBurntRing.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmModelLook.h"

namespace CataclysmBurntRingFile
{
	struct FRow
	{
		const TCHAR* SkillRow;
		/** How many places begin to glow in a second, and on how many of the youngest something burns: `tools/burnt_places.py`. */
		float Glows;
		float Burning;
	};
	constexpr FRow Rows[] = {{TEXT("Demonic_All_Aura"), 1.15f, 4.0f}, {TEXT("Demonic_Fist_Ultimate"), 1.8f, 6.0f}};

	/** As the material's: its light dies first, then the ground is whole again. */
	constexpr float ClosingSeconds = 0.9f;
	/** UNDER THE FLAMES ON IT, which are drawn before every warning. */
	constexpr int32 BeforeTheEffects = FCataclysmEnemyVisuals::DrawnBeforeWarnings - 1;

	const FName Mine(TEXT("BurntRing"));

	const FRow* Find(FName SkillRow, TOptional<ECataclysmVisualMoment> Moment)
	{
		const bool bLasts = !Moment.IsSet() || *Moment == ECataclysmVisualMoment::While;
		return bLasts ? MakeArrayView(Rows).FindByPredicate([SkillRow](const FRow& Row) { return SkillRow == FName(Row.SkillRow); }) : nullptr;
	}

	AActor* Begin(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place, USceneComponent* On)
	{
		const FRow* const Row = Find(SkillRow, Moment);
		if (!Row)
		{
			return nullptr;
		}
		FCataclysmModelPiece Piece;
		Piece.Model = FCataclysmBurntRing::Model;
		Piece.Material = FCataclysmBurntRing::Material;
		Piece.Stands = FTransform(FQuat::Identity, Place.At, FVector(Place.RadiusCm / FCataclysmBurntRing::MadeForCm));
		Piece.OverTheFloorCm = ACataclysmModelLook::FlatCm;
		// TWO OF THE SEVEN NUMBERS are this material's own.
		Piece.LengthCm = Row->Glows;
		Piece.Bend = Row->Burning;
		FCataclysmModelHold Holds;
		Holds.On = On;
		Holds.ClosingSeconds = ClosingSeconds;
		Holds.bKeepsItsDirection = On != nullptr;
		ACataclysmModelLook* const Made = ACataclysmModelLook::Show(User, MakeArrayView(&Piece, 1), Holds);
		if (!Made)
		{
			return nullptr;
		}
		Made->Tags.Add(Mine);
		Made->SortAt(BeforeTheEffects);
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Made->Paint(TEXT("Fire"), Primary);
		}
		return Made;
	}

	bool End(AActor& Shown)
	{
		ACataclysmModelLook* const Its = Shown.ActorHasTag(Mine) ? Cast<ACataclysmModelLook>(&Shown) : nullptr;
		if (Its)
		{
			Its->Close();
		}
		return Its != nullptr;
	}
}

const TCHAR* const FCataclysmBurntRing::Model = TEXT("/Game/Effects/Meshes/SM_FX_BurntRing.SM_FX_BurntRing");
const TCHAR* const FCataclysmBurntRing::Material = TEXT("/Game/Effects/Materials/M_FX_BurntRing.M_FX_BurntRing");

const FCataclysmOtherLook& FCataclysmBurntRing::Look()
{
	using namespace CataclysmBurntRingFile;
	static const FCataclysmOtherLook Its = {
		[](FName SkillRow, TOptional<ECataclysmVisualMoment> Moment) { return Find(SkillRow, Moment) != nullptr; },
		[](FName SkillRow) { return Find(SkillRow, {}) ? TArray<FString>{Model, Material} : TArray<FString>(); },
		// NOTHING THAT IS SHOWN ONCE AND GOES.
		[](const AActor&, FName, ECataclysmVisualMoment, FName, const FCataclysmVisualPlace&) {},
		&Begin,
		&End,
		/*SetStrength=*/nullptr,
		// ITS MIDDLE IS THE BODY'S, a metre above it: made larger as a whole it would sink into the floor.
		/*bBeginsAnewToResize=*/true};
	return Its;
}
