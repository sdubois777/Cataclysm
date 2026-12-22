// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisuals.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"


namespace CataclysmSkillVisualsFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;

	// Our own three, which `tools/generate_skill_effects.py` builds.
	constexpr const TCHAR* DemonicLayer = TEXT("/Game/Effects/Systems/Skills/NS_Layer_Demonic.NS_Layer_Demonic");
	constexpr const TCHAR* DemonicWay = TEXT("/Game/Effects/Systems/Skills/NS_Way_Demonic.NS_Way_Demonic");
	constexpr const TCHAR* BodyGlow = TEXT("/Game/Effects/Systems/Skills/NS_Body_Glow.NS_Body_Glow");

	// The bought pack's: "V1 - Combat VFX [Top-Down]". Its straight effects are left out: they are about 11 m long at
	// every scale, and these skills reach 2.5 to 14 m (measured 2026-12-22).
	constexpr const TCHAR* Dust = TEXT("/Game/V1_Pack/Niagara/Skill/Skill05/NS_Skill05_02.NS_Skill05_02");
	constexpr const TCHAR* Sweep = TEXT("/Game/V1_Pack/Niagara/Skill/Skill05/NS_Skill05_03.NS_Skill05_03");
	constexpr const TCHAR* Burst = TEXT("/Game/V1_Pack/Niagara/Skill/Skill05/NS_Skill05_04.NS_Skill05_04");

	// HOW LARGE EACH IS AT SCALE ONE, measured in pictures at the game's camera on 2026-12-22 (`tools/effect_shots.py`).
	// The flames reach 130 cm from their middle; on a body they are drawn at about four fifths of that, so that they cover
	// what was struck and not its neighbours.
	constexpr float LayerRadiusCm = 130.0f;
	constexpr float LayerBodyCm = 240.0f;
	constexpr float WayLengthCm = 400.0f;
	constexpr float GlowBodyCm = 180.0f;
	constexpr float SweepRadiusCm = 350.0f;
	/** Across one struck body, 150 cm to each side of a body 192 cm high. */
	constexpr float SweepBodyCm = 446.0f;
	/** ONLY PARTLY FOLLOWS ITS SCALE: 5.2 m across at one and 3.8 m at a half, so 4 m is a little above a half. */
	constexpr float DustRadiusCm = 360.0f;
	/** DOES NOT FOLLOW ITS SCALE: about 300 cm to each side at any. It fits Echo, which strikes 3 m, as designed. */
	constexpr float BurstRadiusCm = 300.0f;
	/** Within the pack's burst the flames fill two thirds of the circle, or they would hide it. */
	constexpr float LayerInBurstCm = LayerRadiusCm * 1.5f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// Emberpierce: a cut as wide and as long as the stab reaches, the stab through it, and fire on the enemy it struck.
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Way, Sweep, ESize::Radius, SweepRadiusCm, 2},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 3},

		// Everywhere at Once: a small cut and fire at each enemy it arrives at, three times a second, so few at once: two
		// cuts and three fires cost the game thread about 0.25 ms (measured one by one, 2026-12-22). And fire where the user
		// goes and comes back.
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Leave, DemonicLayer, ESize::Body, LayerBodyCm, 3},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Hit, Sweep, ESize::Body, SweepBodyCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 3},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Arrive, DemonicLayer, ESize::Body, LayerBodyCm, 3},

		// Ashwalk: fire and ash over both circles it strikes, and a line of fire between them.
		{TEXT("Demonic_Dagger_Movement"), EMoment::Leave, DemonicLayer, ESize::Radius, LayerRadiusCm, 3},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Leave, Dust, ESize::Radius, DustRadiusCm, 4},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Arrive, DemonicLayer, ESize::Radius, LayerRadiusCm, 3},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Arrive, Dust, ESize::Radius, DustRadiusCm, 4},

		// Echo's return: the line back to the image, and the image's burst.
		{TEXT("Demonic_Dagger_Special"), EMoment::Way, DemonicWay, ESize::Length, WayLengthCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, Burst, ESize::Radius, BurstRadiusCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, DemonicLayer, ESize::Radius, LayerInBurstCm, 3},

		// Slipstream: the body burns while it lasts, and flares each time it gives the movement skill back.
		{TEXT("Demonic_Dagger_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Support"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 3},
	};

	/** The two names the pack's sweeps have for how much of a turn they cover: a part of one, so a half is 0.5. */
	const FName SweepParameters[] = {TEXT("Degree"), TEXT("Arc")};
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

	/** The effect at a path, asked of the disk once and kept, or null when it did not load. */
	UNiagaraSystem* SystemAt(const TCHAR* Path)
	{
		static TMap<FName, TWeakObjectPtr<UNiagaraSystem>> Known;
		if (const TWeakObjectPtr<UNiagaraSystem>* Before = Known.Find(FName(Path)))
		{
			return Before->Get();
		}
		UNiagaraSystem* System = Cast<UNiagaraSystem>(FCataclysmParticleEffect::Load(Path));
		if (System)
		{
			// KEPT ALIVE, as `UCataclysmStrikeEffect` keeps its system: nothing else refers to it.
			System->AddToRoot();
		}
		Known.Add(FName(Path), System);
		return System;
	}

	/** The effects of each path playing now, oldest first. */
	TMap<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>>& Playing()
	{
		static TMap<FName, TArray<TWeakObjectPtr<UNiagaraComponent>>> Now;
		return Now;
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
								   FCataclysmSkillVisuals::SweepFor(Visual, Place),
								   static_cast<float>(FCataclysmSkillVisuals::FacingFor(Visual, Place, UserYaw).Yaw),
								   DamageType});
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
		if (const float Turn = FCataclysmSkillVisuals::SweepFor(Visual, Place); Turn > 0.0f)
		{
			for (const FName& Name : SweepParameters)
			{
				Component->SetVariableFloat(Name, Turn);
			}
		}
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
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow))
		{
			continue;
		}
		bHasRows = true;
		if (TestAnswer ? !bTestAnswerLoads : SystemAt(Visual.Path) == nullptr)
		{
			return false;
		}
	}
	return bHasRows;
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

float FCataclysmSkillVisuals::SweepFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place)
{
	return FCString::Strcmp(Visual.Path, CataclysmSkillVisualsFile::Sweep) == 0
		? FMath::Clamp(Place.AngleDegrees / 360.0f, 0.0f, 1.0f)
		: 0.0f;
}

FRotator FCataclysmSkillVisuals::FacingFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place,
										   float UserYaw)
{
	// FLAT, so an effect made to lie along the ground is not tipped toward a point above or below.
	const FVector Way = Place.Toward - Place.At;
	const float Yaw = Way.SizeSquared2D() < 1.0 ? UserYaw : static_cast<float>(Way.Rotation().Yaw);
	// A SWEEP BEGINS AT ITS FACING AND GOES LEFT, so it is turned right by half of what it covers to lie across the facing.
	return FRotator(0.0f, Yaw + SweepFor(Visual, Place) * 180.0f, 0.0f);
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
		const FRotator Facing = FacingFor(Visual, Place, User->GetActorRotation().Yaw);
		// WHAT A BLOW LANDED ON TAKES ITS FLAMES ALONG when it moves. The other moments stay where they happened: the user
		// has gone from the place it left.
		const bool bGoesAlong = Moment == EMoment::Hit && Place.Body && Place.Body->GetRootComponent();
		UNiagaraComponent* Component = bGoesAlong
			? UNiagaraFunctionLibrary::SpawnSystemAttached(
				  System, Place.Body->GetRootComponent(), NAME_None, Place.At, Facing, FVector(Scale),
				  EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true, ENCPoolMethod::None,
				  /*bAutoActivate=*/false)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Place.At, Facing, FVector(Scale),
															 /*bAutoDestroy=*/true, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType, *User, Place);
	}
}

TArray<TWeakObjectPtr<UFXSystemComponent>> FCataclysmSkillVisuals::BeginLasting(AActor* User, FName SkillRow,
																				FName DamageType)
{
	using namespace CataclysmSkillVisualsFile;
	TArray<TWeakObjectPtr<UFXSystemComponent>> Lasting;
	if (!User || !User->GetRootComponent() || !HasOwn(SkillRow))
	{
		return Lasting;
	}
	FCataclysmVisualPlace Place;
	Place.At = User->GetActorLocation();
	Place.Toward = Place.At;
	Place.Body = User;
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow) || Visual.Moment != ECataclysmVisualMoment::While)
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
			System, User->GetRootComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale),
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType, *User, Place);
		Lasting.Add(Component);
	}
	return Lasting;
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
