// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisuals.h"

#include "AbilitySystem/CataclysmCastEffect.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmFallingArrow.h"
#include "AbilitySystem/CataclysmGroundEffect.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmImpactEffect.h"
#include "AbilitySystem/CataclysmProjectileEffect.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmShotModels.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmStrikeEffect.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"


namespace CataclysmSkillVisualsFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;

	// Our own eleven, which `tools/generate_skill_effects.py` builds.
	constexpr const TCHAR* DemonicLayer = TEXT("/Game/Effects/Systems/Skills/NS_Layer_Demonic.NS_Layer_Demonic");
	constexpr const TCHAR* DemonicWay = TEXT("/Game/Effects/Systems/Skills/NS_Way_Demonic.NS_Way_Demonic");
	constexpr const TCHAR* DemonicCut = TEXT("/Game/Effects/Systems/Skills/NS_Cut_Demonic.NS_Cut_Demonic");
	constexpr const TCHAR* DemonicNick = TEXT("/Game/Effects/Systems/Skills/NS_Nick_Demonic.NS_Nick_Demonic");
	constexpr const TCHAR* DemonicLow = TEXT("/Game/Effects/Systems/Skills/NS_Low_Demonic.NS_Low_Demonic");
	constexpr const TCHAR* DemonicRend = TEXT("/Game/Effects/Systems/Skills/NS_Rend_Demonic.NS_Rend_Demonic");
	constexpr const TCHAR* DemonicGash = TEXT("/Game/Effects/Systems/Skills/NS_Gash_Demonic.NS_Gash_Demonic");
	constexpr const TCHAR* DemonicFlare = TEXT("/Game/Effects/Systems/Skills/NS_Flare_Demonic.NS_Flare_Demonic");
	constexpr const TCHAR* DemonicImage = TEXT("/Game/Effects/Systems/Skills/NS_Image_Demonic.NS_Image_Demonic");
	constexpr const TCHAR* DemonicWound = TEXT("/Game/Effects/Systems/Skills/NS_Wound_Demonic.NS_Wound_Demonic");
	constexpr const TCHAR* DemonicThump = TEXT("/Game/Effects/Systems/Skills/NS_Thump_Demonic.NS_Thump_Demonic");
	constexpr const TCHAR* DemonicMolten = TEXT("/Game/Effects/Systems/Skills/NS_Molten_Demonic.NS_Molten_Demonic");
	constexpr const TCHAR* DemonicSlam = TEXT("/Game/Effects/Systems/Skills/NS_Slam_Demonic.NS_Slam_Demonic");
	constexpr const TCHAR* DemonicCollapse = TEXT("/Game/Effects/Systems/Skills/NS_Collapse_Demonic.NS_Collapse_Demonic");
	constexpr const TCHAR* DemonicRidge = TEXT("/Game/Effects/Systems/Skills/NS_Ridge_Demonic.NS_Ridge_Demonic");
	constexpr const TCHAR* DemonicSplit = TEXT("/Game/Effects/Systems/Skills/NS_Split_Demonic.NS_Split_Demonic");
	constexpr const TCHAR* DemonicHew = TEXT("/Game/Effects/Systems/Skills/NS_Hew_Demonic.NS_Hew_Demonic");
	constexpr const TCHAR* DemonicCleave = TEXT("/Game/Effects/Systems/Skills/NS_Cleave_Demonic.NS_Cleave_Demonic");
	constexpr const TCHAR* DemonicWheel = TEXT("/Game/Effects/Systems/Skills/NS_Wheel_Demonic.NS_Wheel_Demonic");
	constexpr const TCHAR* DemonicBlast = TEXT("/Game/Effects/Systems/Skills/NS_Blast_Demonic.NS_Blast_Demonic");
	constexpr const TCHAR* DemonicPlunge = TEXT("/Game/Effects/Systems/Skills/NS_Plunge_Demonic.NS_Plunge_Demonic");
	constexpr const TCHAR* DemonicFlight = TEXT("/Game/Effects/Systems/Skills/NS_Flight_Demonic.NS_Flight_Demonic");
	constexpr const TCHAR* DemonicBlaze = TEXT("/Game/Effects/Systems/Skills/NS_Blaze_Demonic.NS_Blaze_Demonic");
	constexpr const TCHAR* BodyGlow = TEXT("/Game/Effects/Systems/Skills/NS_Body_Glow.NS_Body_Glow");

	// The bought pack's: "V1 - Combat VFX [Top-Down]". Its straight effects are left out: they are about 11 m long at
	// every scale, and these skills reach 2.5 to 14 m (measured 2026-12-22).
	constexpr const TCHAR* Burst = TEXT("/Game/V1_Pack/Niagara/Skill/Skill05/NS_Skill05_04.NS_Skill05_04");

	// HOW LARGE EACH IS AT SCALE ONE, measured in pictures at the game's camera on 2026-12-22 (`tools/effect_shots.py`).
	// The flames reach 130 cm from their middle; on a body they are drawn at about four fifths of that, so that they cover
	// what was struck and not its neighbours.
	constexpr float LayerRadiusCm = 130.0f;
	constexpr float LayerBodyCm = 240.0f;
	constexpr float WayLengthCm = 400.0f;
	constexpr float GlowBodyCm = 180.0f;
	constexpr float CutLengthCm = 150.0f;
	constexpr float NickBodyCm = 180.0f;
	/** DOES NOT FOLLOW ITS SCALE: about 300 cm to each side at any. It fits Echo, which strikes 3 m, as designed. */
	constexpr float BurstRadiusCm = 300.0f;
	/** A low ring round one body, half as wide as round a circle of 2 m. */
	constexpr float LowBodyCm = 240.0f;
	/** The Warhammer's, by the sizes they are built with (`tools/generate_skill_effects.py`). */
	constexpr float MoltenLengthCm = 350.0f;
	constexpr float SlamRadiusCm = 500.0f;
	constexpr float RidgeLengthCm = 1000.0f;
	constexpr float SplitRadiusCm = 200.0f;
	/** The Greataxe's. */
	constexpr float HewLengthCm = 240.0f;
	constexpr float CleaveLengthCm = 400.0f;
	constexpr float WheelLengthCm = 350.0f;
	constexpr float PlungeRadiusCm = 500.0f;
	constexpr float FlightBodyCm = 180.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// THE BASIC ATTACK, seen several times a second and so much quieter than the five skills: a thin arc of light where
		// the blade went, and a few sparks on what it struck.
		{TEXT("Demonic_Dagger_Basic"), EMoment::Way, DemonicCut, ESize::Length, CutLengthCm, 2},
		{TEXT("Demonic_Dagger_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 3},

		// Emberpierce: a line of flame as long as the stab reaches, and fire on the enemy it struck. WITHOUT THE PACK'S CUT:
		// narrowed to the skill's 60 degrees it leaves pale streaks beside and behind the user (seen in play, 2026-12-22).
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 3},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Wound, DemonicWound, ESize::Body, GlowBodyCm, 4},

		// Everywhere at Once: at each arrival two broad strokes before the user, and fire that is driven out of the enemy's far
		// side, so that the user's own body stays free. Low fire where the user goes and comes back; its body falls to ash
		// (`FCataclysmSkillBodies`).
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Leave, DemonicLow, ESize::Body, LowBodyCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Way, DemonicRend, ESize::Length, CutLengthCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Hit, DemonicGash, ESize::Body, NickBodyCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Arrive, DemonicLow, ESize::Body, LowBodyCm, 2},

		// Ashwalk: the body falls to ash and rises from it, in the middle of a low ring of fire as large as the circle it
		// strikes, and a line of fire runs between the two.
		{TEXT("Demonic_Dagger_Movement"), EMoment::Leave, DemonicLow, ESize::Radius, LayerRadiusCm, 3},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Arrive, DemonicLow, ESize::Radius, LayerRadiusCm, 3},

		// Echo: embers rise from the burning image while it stands. On the return the line back to it, and its burst.
		{TEXT("Demonic_Dagger_Special"), EMoment::Mark, DemonicImage, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, Burst, ESize::Radius, BurstRadiusCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, DemonicLow, ESize::Radius, LayerRadiusCm, 3},

		// Slipstream: catches fire, then a few embers and small tongues at the feet while the outline glows
		// (`FCataclysmSkillBodies`), and a flare at every blow from behind.
		{TEXT("Demonic_Dagger_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Support"), EMoment::Hit, DemonicFlare, ESize::Body, GlowBodyCm, 2},

		// THE WARHAMMER, 2026-12-23: the ground takes the blow. What stays, the pit, the bowl, the cracks and the rocks, is
		// `ACataclysmGroundLook`; these are what bursts out as it breaks. NO ARC for its basic attack, as the approved page says:
		// a short thump of dust and a few glowing splinters where it hits.
		{TEXT("Demonic_Warhammer_Basic"), EMoment::Hit, DemonicThump, ESize::Body, NickBodyCm, 3},

		// Molten Crush: molten drops spray forward from the blow, and the floor under it cracks.
		{TEXT("Demonic_Warhammer_Heavy"), EMoment::Way, DemonicMolten, ESize::Length, MoltenLengthCm, 2},
		{TEXT("Demonic_Warhammer_Heavy"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 3},

		// Break the World: the floor falls in. Three bowls at once for the skill enchantment that opens a row of them.
		{TEXT("Demonic_Warhammer_Ultimate"), EMoment::Ground, DemonicCollapse, ESize::Radius, SlamRadiusCm, 3},
		{TEXT("Demonic_Warhammer_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 3},

		// Crater: dust where the user leaps off, and the ground bursts where it lands.
		{TEXT("Demonic_Warhammer_Movement"), EMoment::Leave, DemonicThump, ESize::Body, NickBodyCm, 3},
		{TEXT("Demonic_Warhammer_Movement"), EMoment::Ground, DemonicSlam, ESize::Radius, SlamRadiusCm, 2},

		// Upthrust: dust and sparks run along the line with the rocks.
		{TEXT("Demonic_Warhammer_Special"), EMoment::Ground, DemonicRidge, ESize::Length, RidgeLengthCm, 2},
		{TEXT("Demonic_Warhammer_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 3},

		// Groundbreaker: the stamp of a foot, and then every blow's crack throws up a little dust and embers.
		{TEXT("Demonic_Warhammer_Support"), EMoment::While, DemonicThump, ESize::Body, NickBodyCm, 3},
		{TEXT("Demonic_Warhammer_Support"), EMoment::Ground, DemonicSplit, ESize::Radius, SplitRadiusCm, 4},

		// THE GREATAXE, 2026-12-23: wide arcs of heavy, dark fire. Its basic attack is a dark red arc with a ragged edge, sparks out to
		// the side, and no light on the floor, because it is seen several times a second.
		{TEXT("Demonic_Greataxe_Basic"), EMoment::Way, DemonicHew, ESize::Length, HewLengthCm, 2},
		{TEXT("Demonic_Greataxe_Basic"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 3},

		// Molten Cleave: a wide cut that throws molten metal. The slag behind it is `ACataclysmGroundLook`.
		{TEXT("Demonic_Greataxe_Heavy"), EMoment::Way, DemonicCleave, ESize::Length, CleaveLengthCm, 2},
		{TEXT("Demonic_Greataxe_Heavy"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 4},

		// Pyroclasm: every blow drives the wheel of fire once more round the user, each a little longer than the time to the next, and
		// the last one bursts outward.
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Way, DemonicWheel, ESize::Length, WheelLengthCm, 3},
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Finish, DemonicBlast, ESize::Length, WheelLengthCm, 2},
		{TEXT("Demonic_Greataxe_Ultimate"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 4},

		// Infernal Plunge: low fire where the user leaps off, and it comes down in a trail of fire. The pool is `ACataclysmGroundLook`.
		{TEXT("Demonic_Greataxe_Movement"), EMoment::Leave, DemonicLow, ESize::Body, LowBodyCm, 3},
		{TEXT("Demonic_Greataxe_Movement"), EMoment::Arrive, DemonicPlunge, ESize::Radius, PlungeRadiusCm, 2},

		// Emberhurl: the axe is a burning wheel.
		{TEXT("Demonic_Greataxe_Special"), EMoment::Flight, DemonicFlight, ESize::Body, FlightBodyCm, 6},
		{TEXT("Demonic_Greataxe_Special"), EMoment::Hit, DemonicNick, ESize::Body, NickBodyCm, 4},

		// Burning Wrath: flames break out of the axe and the shoulders, larger for every enemy that burned near the user.
		{TEXT("Demonic_Greataxe_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Greataxe_Support"), EMoment::Weapon, DemonicBlaze, ESize::Body, GlowBodyCm, 6},
		{TEXT("Demonic_Greataxe_Support"), EMoment::Shoulders, DemonicBlaze, ESize::Body, GlowBodyCm, 6},
	};

	/** Where our effects draw what lies on the ground: this far below themselves. */
	const FName FloorParameter(TEXT("Floor"));

	/**
	 * DRAWN BEFORE EVERY WARNING ON THE FLOOR, whose markers are at 0, so an enemy's warning shows through a player's fire.
	 * Without this the two are ordered by their distance to the camera, and the fire stands nearer.
	 */
	constexpr int32 BeforeWarnings = -10;

	TAutoConsoleVariable<int32> CVarSkillEffects(
		TEXT("Cataclysm.SkillEffects"), 1,
		TEXT("1: a skill with effects of its own draws them. 0: it draws what every skill draws, to compare the two."));

	FCataclysmSkillVisuals::FScopedTestAnswer* TestAnswer = nullptr;
	bool bTestAnswerLoads = false;

	/** The effect at a path, or null when there is none or it is not here yet. */
	UNiagaraSystem* SystemAt(const TCHAR* Path)
	{
		return FCataclysmReadyAssets::Get<UNiagaraSystem>(Path);
	}

	/** The effects of each path playing now, oldest first. */
	TMap<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>>& Playing()
	{
		static TMap<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>> Now;
		return Now;
	}

	bool HasAt(FName SkillRow, EMoment Moment)
	{
		for (const FCataclysmSkillVisual& Visual : Rows)
		{
			if (Visual.Moment == Moment && SkillRow == FName(Visual.SkillRow))
			{
				return true;
			}
		}
		return false;
	}

	/** Ends the oldest of an effect until one more may begin. */
	void MakeRoomFor(const FCataclysmSkillVisual& Visual)
	{
		TArray<TWeakObjectPtr<UNiagaraComponent>>& Now = Playing().FindOrAdd(FName(Visual.Path));
		Now.RemoveAll([](const TWeakObjectPtr<UNiagaraComponent>& One) { return !One.IsValid() || !One->IsActive(); });
		while (!Now.IsEmpty() && Now.Num() >= Visual.MostAtOnce)
		{
			Now[0]->DestroyComponent();
			Now.RemoveAt(0);
		}
	}

	/** The colours of ours. The pack's keep their own: these three have no colour to set, and ignore this. */
	void Colour(UNiagaraComponent& Component, FName DamageType)
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Component.SetVariableLinearColor(CataclysmEffectParameterNames::ElementColour, Primary);
			Component.SetVariableLinearColor(CataclysmEffectParameterNames::ElementColourDark, Secondary);
		}
	}

	void Note(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place, float Scale, FName DamageType,
			  float UserYaw)
	{
		if (TestAnswer)
		{
			TestAnswer->Asked.Add({FName(Visual.SkillRow), Visual.Moment, Visual.Path, Place.At, Place.Toward, Scale,
								   static_cast<float>(FCataclysmSkillVisuals::FacingFor(Place, UserYaw).Yaw),
								   DamageType, Place.bFromTheLeft ? 180.0f : 0.0f, Place.bMirrored});
		}
	}

	/** Coloured before it starts, because an effect takes its colours as its first particles are made. */
	void Start(UNiagaraComponent* Component, const FCataclysmSkillVisual& Visual, FName DamageType, const AActor& User,
			   const FCataclysmVisualPlace& Place)
	{
		if (!Component)
		{
			return;
		}
		Colour(*Component, DamageType);
		// WITH NO FLOOR FOUND the effect keeps its own figure, which is a standing body's.
		if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), Place.At, FloorZ))
		{
			Component->SetVariableFloat(FloorParameter, static_cast<float>(Place.At.Z) - FloorZ);
		}
		Component->SetTranslucentSortPriority(BeforeWarnings);
		Component->Activate(/*bReset=*/true);
		Playing().FindOrAdd(FName(Visual.Path)).Add(Component);
	}
}

TConstArrayView<FCataclysmSkillVisual> FCataclysmSkillVisuals::Table()
{
	return CataclysmSkillVisualsFile::Rows;
}

bool FCataclysmSkillVisuals::HasOwn(FName SkillRow)
{
	using namespace CataclysmSkillVisualsFile;
	if (CVarSkillEffects.GetValueOnGameThread() == 0)
	{
		return false;
	}
	bool bHasRows = false;
	bool bAll = true;
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow))
		{
			continue;
		}
		// EACH IS ASKED FOR, so that what is not here yet comes for the next use.
		bHasRows = true;
		bAll &= TestAnswer ? bTestAnswerLoads : SystemAt(Visual.Path) != nullptr;
	}
	// AND THE GROUND IT BREAKS, so that a skill is never drawn half as its own and half as every skill is.
	if (bHasRows && !TestAnswer)
	{
		for (const FString& File : ACataclysmGroundLook::FilesOf(SkillRow))
		{
			bAll &= FCataclysmReadyAssets::Find(*File) != nullptr;
		}
	}
	return bHasRows && bAll;
}

TArray<FString> FCataclysmSkillVisuals::FilesOf(TConstArrayView<FName> SkillRows)
{
	TArray<FString> Files;
	for (const FCataclysmSkillVisual& Visual : CataclysmSkillVisualsFile::Rows)
	{
		if (SkillRows.Contains(FName(Visual.SkillRow)))
		{
			Files.AddUnique(Visual.Path);
		}
	}
	for (const FCataclysmSkillMovement& Movement : FCataclysmSkillMovements::Table())
	{
		if (SkillRows.Contains(FName(Movement.SkillRow)))
		{
			Files.AddUnique(Movement.Path);
		}
	}
	for (const FName Row : SkillRows)
	{
		for (const FString& Ground : ACataclysmGroundLook::FilesOf(Row))
		{
			Files.AddUnique(Ground);
		}
		if (FCataclysmSkillBodies::FallsToAsh(Row))
		{
			Files.AddUnique(FCataclysmSkillBodies::EmbersPath);
		}
		if (FCataclysmSkillBodies::Heats(Row))
		{
			Files.AddUnique(FCataclysmSkillBodies::HeatPath);
		}
		if (FCataclysmSkillBodies::WeaponHeatOf(Row))
		{
			Files.AddUnique(FCataclysmSkillBodies::WeaponHeatPath);
		}
		FString Type;
		if (Row.ToString().Split(TEXT("_"), &Type, nullptr))
		{
			if (const TCHAR* Ground = UCataclysmGroundEffect::OwnSystemPathFor(FName(*Type)))
			{
				Files.AddUnique(Ground);
			}
		}
	}
	return Files;
}

TArray<FString> FCataclysmSkillVisuals::FilesForAnyWeapon()
{
	TArray<FString> Files = {UCataclysmCastEffect::SystemAssetPath,		 UCataclysmGroundEffect::SystemAssetPath,
			UCataclysmImpactEffect::SystemAssetPath,	 UCataclysmProjectileEffect::SystemAssetPath,
			UCataclysmStrikeEffect::SystemAssetPath,	 FCataclysmFallingArrow::MeshPath,
			FCataclysmShotModels::BoulderPath,			 FCataclysmShotModels::PotionBottlePath,
			FCataclysmShotModels::SwordPath,			 FCataclysmShotModels::CometPath,
			ACataclysmTelegraphMarker::HazardMaterialPath,
			TEXT("/Game/Data/DT_ElementVisuals.DT_ElementVisuals"),
			TEXT("/Game/Data/DT_StatusEffects.DT_StatusEffects"),
			UCataclysmDropRoll::EnemyDropTableAssetPath,
			UCataclysmDropRoll::GoldTableAssetPath};
	Files.Append(UCataclysmWeaponMeshes::AllAssetPaths(UCataclysmWeaponMeshes::LoadTable()));
	return Files;
}

void FCataclysmSkillVisuals::LoadAhead(TConstArrayView<FName> SkillRows, bool bWait)
{
	TArray<FString> Files = FilesForAnyWeapon();
	Files.Append(FilesOf(SkillRows));
	FCataclysmReadyAssets::LoadAhead(Files, bWait);
}

float FCataclysmSkillVisuals::ScaleFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place)
{
	float SizeCm = 0.0f;
	switch (Visual.Size)
	{
	case ECataclysmVisualSize::Radius:
		SizeCm = Place.RadiusCm;
		break;
	case ECataclysmVisualSize::Length:
		SizeCm = static_cast<float>(FVector::Dist2D(Place.At, Place.Toward));
		break;
	case ECataclysmVisualSize::Body:
		SizeCm = Place.Body ? Place.Body->GetSimpleCollisionHalfHeight() * 2.0f : 0.0f;
		break;
	}
	return SizeCm > 0.0f && Visual.MadeSizeCm > 0.0f ? SizeCm / Visual.MadeSizeCm : 1.0f;
}

FRotator FCataclysmSkillVisuals::FacingFor(const FCataclysmVisualPlace& Place, float UserYaw)
{
	// FLAT, so an effect made to lie along the ground is not tipped toward a point above or below.
	const FVector Way = Place.Toward - Place.At;
	const float Yaw = Way.SizeSquared2D() < 1.0 ? UserYaw : static_cast<float>(Way.Rotation().Yaw);
	// HALF A TURN ABOUT THE WAY IT POINTS is the same line drawn from its other end: right and low to left and high becomes left
	// and high to right and low, which is how a cut and the cut back go.
	return FRotator(0.0f, Yaw, Place.bFromTheLeft ? 180.0f : 0.0f);
}

void FCataclysmSkillVisuals::Play(const AActor* User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType,
								  const FCataclysmVisualPlace& Place)
{
	using namespace CataclysmSkillVisualsFile;
	UWorld* World = User ? User->GetWorld() : nullptr;
	if (!World || !HasOwn(SkillRow))
	{
		return;
	}
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow) || Visual.Moment != Moment)
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		Note(Visual, Place, Scale, DamageType, User->GetActorRotation().Yaw);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		MakeRoomFor(Visual);
		const FRotator Facing = FacingFor(Place, User->GetActorRotation().Yaw);
		const FVector Size(Scale, Place.bMirrored ? -Scale : Scale, Scale);
		// WHAT A BLOW LANDED ON TAKES ITS FLAMES ALONG when it moves. The other moments stay where they happened: the user
		// has gone from the place it left.
		const bool bGoesAlong = Moment == EMoment::Hit && Place.Body && Place.Body->GetRootComponent();
		UNiagaraComponent* Component = bGoesAlong
			? UNiagaraFunctionLibrary::SpawnSystemAttached(
				  System, Place.Body->GetRootComponent(), NAME_None, Place.At, Facing, Size,
				  EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true, ENCPoolMethod::None,
				  /*bAutoActivate=*/false)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Place.At, Facing, Size,
															 /*bAutoDestroy=*/true, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType, *User, Place);
	}
}

TArray<TWeakObjectPtr<UFXSystemComponent>> FCataclysmSkillVisuals::BeginLasting(
	AActor* User, FName SkillRow, FName DamageType, ECataclysmVisualMoment Moment, USceneComponent* On, FName Socket,
	const FVector& Offset)
{
	using namespace CataclysmSkillVisualsFile;
	TArray<TWeakObjectPtr<UFXSystemComponent>> Lasting;
	if (!User || !User->GetRootComponent() || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	FCataclysmVisualPlace Place;
	Place.At = !On ? User->GetActorLocation() : Socket.IsNone() ? On->GetComponentTransform().TransformPosition(Offset) : On->GetSocketLocation(Socket);
	Place.Toward = Place.At;
	Place.Body = User;
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow) || Visual.Moment != Moment)
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		Note(Visual, Place, Scale, DamageType, User->GetActorRotation().Yaw);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		MakeRoomFor(Visual);
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
			System, On ? On : User->GetRootComponent(), Socket, On ? Offset : FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale),
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false);
		if (Component && On)
		{
			// UPRIGHT, AND NOT AS LARGE AGAIN AS THE PART IS: a greataxe is drawn at 1.75 times its model.
			Component->SetUsingAbsoluteRotation(true);
			Component->SetUsingAbsoluteScale(true);
			Component->SetWorldRotation(FRotator::ZeroRotator);
			Component->SetWorldScale3D(FVector(Scale));
		}
		Start(Component, Visual, DamageType, *User, Place);
		Lasting.Add(Component);
	}
	return Lasting;
}

TArray<TWeakObjectPtr<UFXSystemComponent>> FCataclysmSkillVisuals::BeginOnWeaponAndShoulders(AActor* User, FName SkillRow,
																								FName DamageType)
{
	TArray<TWeakObjectPtr<UFXSystemComponent>> Lasting;
	const ACharacter* Body = Cast<ACharacter>(User);
	if (!Body || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	if (UStaticMeshComponent* Weapon = FCataclysmSkillBodies::WeaponInTheHand(*Body))
	{
		const FVector Hand = Weapon->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector);
		Lasting.Append(BeginLasting(User, SkillRow, DamageType, ECataclysmVisualMoment::Weapon, Weapon, NAME_None,
									Hand + FVector(0.0, 0.0, FCataclysmSkillBodies::StrikingEndCm(*Weapon) * 0.85)));
	}
	for (const TCHAR* Shoulder : {TEXT("upperarm_l"), TEXT("upperarm_r")})
	{
		if (USkeletalMeshComponent* Mesh = Body->GetMesh(); Mesh && Mesh->DoesSocketExist(Shoulder))
		{
			Lasting.Append(BeginLasting(User, SkillRow, DamageType, ECataclysmVisualMoment::Shoulders, Mesh, Shoulder));
		}
	}
	return Lasting;
}

void FCataclysmSkillVisuals::BeginFlight(AActor* User, AActor& Shot, FName SkillRow, FName DamageType)
{
	const bool bHas = CataclysmSkillVisualsFile::HasAt(SkillRow, ECataclysmVisualMoment::Flight);
	if (!User || !bHas || !Shot.GetRootComponent() || !HasOwn(SkillRow))
	{
		return;
	}
	TInlineComponentArray<UNiagaraComponent*> Usual(&Shot);
	for (UNiagaraComponent* One : Usual)
	{
		One->DestroyComponent();
	}
	BeginLasting(User, SkillRow, DamageType, ECataclysmVisualMoment::Flight, Shot.GetRootComponent());
}

void FCataclysmSkillVisuals::BeginWound(const AActor& User, AActor& Struck, FName SkillRow, FName DamageType)
{
	using namespace CataclysmSkillVisualsFile;
	UWorld* World = User.GetWorld();
	if (!World || !Struck.GetRootComponent() || !HasOwn(SkillRow))
	{
		return;
	}
	FCataclysmVisualPlace Place;
	const FVector ToUser = (User.GetActorLocation() - Struck.GetActorLocation()).GetSafeNormal2D();
	Place.At = Struck.GetActorLocation() + ToUser * Struck.GetSimpleCollisionRadius() * 0.7f + FVector(0.0f, 0.0f, 20.0f);
	Place.Toward = Place.At + ToUser;
	Place.Body = &Struck;
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow) || Visual.Moment != ECataclysmVisualMoment::Wound)
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		Note(Visual, Place, Scale, DamageType, User.GetActorRotation().Yaw);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		for (const TWeakObjectPtr<UNiagaraComponent>& Before : Playing().FindOrAdd(FName(Visual.Path)))
		{
			if (Before.IsValid() && Before->GetAttachParent() == Struck.GetRootComponent())
			{
				Before->DestroyComponent();
			}
		}
		MakeRoomFor(Visual);
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
			System, Struck.GetRootComponent(), NAME_None, Place.At, FacingFor(Place, 0.0f), FVector(Scale),
			EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType, User, Place);
		if (!Component)
		{
			continue;
		}
		// ASKED FIVE TIMES A SECOND, and by itself: the burn may end by its time, by a cleanse or by a death.
		const TSharedRef<FTimerHandle> Asking = MakeShared<FTimerHandle>();
		World->GetTimerManager().SetTimer(
			*Asking,
			FTimerDelegate::CreateWeakLambda(Component, [Component, World, Asking, Enemy = TWeakObjectPtr<AActor>(&Struck)]()
			{
				UCataclysmSkillEffects::FRunningAilment Burn;
				if (!Enemy.IsValid() || UCataclysmSkillEffects::IsDead(Enemy.Get())
					|| !UCataclysmSkillEffects::RunningAilmentOn(Enemy.Get(), UCataclysmSkillEffects::BurnTag(), Burn))
				{
					Component->Deactivate();
					World->GetTimerManager().ClearTimer(*Asking);
				}
			}),
			0.2f, /*bLoop=*/true);
	}
}

void FCataclysmSkillVisuals::EndLasting(TArray<TWeakObjectPtr<UFXSystemComponent>>& Lasting)
{
	for (const TWeakObjectPtr<UFXSystemComponent>& One : Lasting)
	{
		if (UFXSystemComponent* Component = One.Get())
		{
			// NOT DESTROYED: what is already in the air fades, and the component goes by itself afterwards.
			Component->Deactivate();
		}
	}
	Lasting.Reset();
}

FCataclysmSkillVisuals::FScopedTestAnswer::FScopedTestAnswer(bool bEveryEffectLoads)
{
	CataclysmSkillVisualsFile::TestAnswer = this;
	CataclysmSkillVisualsFile::bTestAnswerLoads = bEveryEffectLoads;
}

FCataclysmSkillVisuals::FScopedTestAnswer::~FScopedTestAnswer()
{
	CataclysmSkillVisualsFile::TestAnswer = nullptr;
}
