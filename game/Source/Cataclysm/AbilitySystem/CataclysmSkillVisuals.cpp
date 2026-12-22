// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillVisuals.h"

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

const FName FCataclysmSkillVisuals::PackColourParameter(TEXT("Color"));

namespace CataclysmSkillVisualsFile
{
	using EMoment = ECataclysmVisualMoment;
	using ESize = ECataclysmVisualSize;

	// Our own two.
	constexpr const TCHAR* DemonicLayer = TEXT("/Game/Effects/Systems/Skills/NS_Layer_Demonic.NS_Layer_Demonic");
	constexpr const TCHAR* BodyGlow = TEXT("/Game/Effects/Systems/Skills/NS_Body_Glow.NS_Body_Glow");

	// The bought pack's: "V1 - Combat VFX [Top-Down]".
	constexpr const TCHAR* Thrust = TEXT("/Game/V1_Pack/Niagara/Skill/Skill02/NS_Skill02_01.NS_Skill02_01");
	constexpr const TCHAR* DashStreak = TEXT("/Game/V1_Pack/Niagara/Skill/Skill02/NS_Skill02_02.NS_Skill02_02");
	constexpr const TCHAR* CrissCross = TEXT("/Game/V1_Pack/Niagara/Skill/Skill02/NS_Skill02_03.NS_Skill02_03");
	constexpr const TCHAR* BodyFlash = TEXT("/Game/V1_Pack/Niagara/Skill/Skill04/NS_Skill04_02.NS_Skill04_02");
	constexpr const TCHAR* WideFlash = TEXT("/Game/V1_Pack/Niagara/Skill/Skill04/NS_Skill04_04.NS_Skill04_04");

	/**
	 * NOT MEASURED YET. How large the pack's pieces are at scale one is measured in the run that plays all 33 at the
	 * game's camera; until then each row says 100 cm. Nothing has been drawn with these figures.
	 */
	constexpr float NotMeasuredCm = 100.0f;

	// OUR OWN TWO, as `tools/generate_skill_effects.py` makes them. The layer reaches 100 cm from its middle; on a body it is
	// drawn at three quarters of that, so that it covers what was struck and not its neighbours.
	constexpr float LayerRadiusCm = 100.0f;
	constexpr float LayerBodyCm = 240.0f;
	constexpr float GlowBodyCm = 180.0f;

	constexpr FCataclysmSkillVisual Rows[] = {
		// Emberpierce: the thrust as long as the stab reaches, and fire on the one enemy it struck.
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Way, Thrust, ESize::Length, NotMeasuredCm, 2},
		{TEXT("Demonic_Dagger_Heavy"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 4},

		// Everywhere at Once: cuts across each enemy it arrives at, and a flash as it begins and as it ends.
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Leave, BodyFlash, ESize::Body, NotMeasuredCm, 2},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Hit, CrissCross, ESize::Body, NotMeasuredCm, 4},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 4},
		{TEXT("Demonic_Dagger_Ultimate"), EMoment::Arrive, BodyFlash, ESize::Body, NotMeasuredCm, 2},

		// Ashwalk: a flash and fire over both circles it strikes, and a streak between them.
		{TEXT("Demonic_Dagger_Movement"), EMoment::Leave, BodyFlash, ESize::Radius, NotMeasuredCm, 4},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Leave, DemonicLayer, ESize::Radius, LayerRadiusCm, 4},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Way, DashStreak, ESize::Length, NotMeasuredCm, 2},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Arrive, BodyFlash, ESize::Radius, NotMeasuredCm, 4},
		{TEXT("Demonic_Dagger_Movement"), EMoment::Arrive, DemonicLayer, ESize::Radius, LayerRadiusCm, 4},

		// Echo's return: the streak back to the image, and its burst as wide as it strikes.
		{TEXT("Demonic_Dagger_Special"), EMoment::Way, DashStreak, ESize::Length, NotMeasuredCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, WideFlash, ESize::Radius, NotMeasuredCm, 2},
		{TEXT("Demonic_Dagger_Special"), EMoment::Arrive, DemonicLayer, ESize::Radius, LayerRadiusCm, 4},

		// Slipstream: the body glows while it lasts, and flares each time it gives the movement skill back.
		{TEXT("Demonic_Dagger_Support"), EMoment::While, BodyGlow, ESize::Body, GlowBodyCm, 2},
		{TEXT("Demonic_Dagger_Support"), EMoment::Hit, DemonicLayer, ESize::Body, LayerBodyCm, 4},
	};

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

	/** Its colours, by the pack's name and by ours. An effect ignores a setting it does not have. */
	void Colour(UNiagaraComponent& Component, FName DamageType)
	{
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(DamageType, Primary, Secondary))
		{
			Component.SetVariableLinearColor(FCataclysmSkillVisuals::PackColourParameter, Primary);
			Component.SetVariableLinearColor(CataclysmEffectParameterNames::ElementColour, Primary);
			Component.SetVariableLinearColor(CataclysmEffectParameterNames::ElementColourDark, Secondary);
		}
	}

	void Note(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place, float Scale, FName DamageType)
	{
		if (TestAnswer)
		{
			TestAnswer->Asked.Add({FName(Visual.SkillRow), Visual.Moment, Visual.Path, Place.At, Place.Toward, Scale,
								   DamageType});
		}
	}

	/** Coloured before it starts, because an effect takes its colours as its first particles are made. */
	void Start(UNiagaraComponent* Component, const FCataclysmSkillVisual& Visual, FName DamageType)
	{
		if (!Component)
		{
			return;
		}
		Colour(*Component, DamageType);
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

void FCataclysmSkillVisuals::Play(const AActor* User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType,
								  const FCataclysmVisualPlace& Place)
{
	using namespace CataclysmSkillVisualsFile;
	UWorld* World = User ? User->GetWorld() : nullptr;
	if (!World || !HasOwn(SkillRow))
	{
		return;
	}
	// FLAT, so an effect made to lie along the ground is not tipped toward a point above or below.
	FVector Way = Place.Toward - Place.At;
	Way.Z = 0.0f;
	const FRotator Facing = Way.IsNearlyZero() ? FRotator(0.0f, User->GetActorRotation().Yaw, 0.0f) : Way.Rotation();
	for (const FCataclysmSkillVisual& Visual : Rows)
	{
		if (SkillRow != FName(Visual.SkillRow) || Visual.Moment != Moment)
		{
			continue;
		}
		const float Scale = ScaleFor(Visual, Place);
		Note(Visual, Place, Scale, DamageType);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		MakeRoomFor(Visual);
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
		Start(Component, Visual, DamageType);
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
		Note(Visual, Place, Scale, DamageType);
		UNiagaraSystem* System = TestAnswer ? nullptr : SystemAt(Visual.Path);
		if (!System)
		{
			continue;
		}
		MakeRoomFor(Visual);
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(
			System, User->GetRootComponent(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale),
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, ENCPoolMethod::None, /*bAutoActivate=*/false);
		Start(Component, Visual, DamageType);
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
