// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Cataclysm.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

/** What the picture run shows of Death: its signs (`CataclysmDeathSign.h`, `tools/generate_death_effects.py`), each as a skill will use it. */
namespace CataclysmDeathSignShots
{
	using namespace CataclysmModelLookShots;

	const TCHAR* const Poison = TEXT("/Game/Effects/Systems/Skills/NS_Death_Poison.NS_Death_Poison");
	const TCHAR* const Blood = TEXT("/Game/Effects/Systems/Skills/NS_Death_Blood.NS_Death_Blood");
	const TCHAR* const Breath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Breath.NS_Death_Breath");
	const TCHAR* const Earth = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");
	const TCHAR* const RimeOff = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rime_Off.NS_Death_Rime_Off");
	const TCHAR* const Burst = TEXT("/Game/Effects/Systems/Skills/NS_Death_Burst.NS_Death_Burst");

	/** Plays one of the signs that are particles, on a body when one is given. One that would go on stops after `Seconds`. */
	void Particles(const FStage& Stage, const TCHAR* Path, const FVector& At, const FVector& Toward, float Scale, AActor* Body = nullptr,
				   float Seconds = 0.0f)
	{
		UNiagaraSystem* System = FCataclysmReadyAssets::Get<UNiagaraSystem>(Path);
		if (!System)
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: nothing was shown of %s; has it been made?"), Path);
			return;
		}
		const FRotator Faces = (Toward - At).Rotation();
		UNiagaraComponent* Made = Body
			? UNiagaraFunctionLibrary::SpawnSystemAttached(System, Body->GetRootComponent(), NAME_None, At, Faces, FVector(Scale),
														   EAttachLocation::KeepWorldPosition, /*bAutoDestroy=*/true, ENCPoolMethod::None,
														   /*bAutoActivate=*/false)
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(Stage.World.Get(), System, At, Faces, FVector(Scale), /*bAutoDestroy=*/true,
															 /*bAutoActivate=*/false);
		if (!Made)
		{
			return;
		}
		FLinearColor Primary;
		FLinearColor Secondary;
		if (UCataclysmElementVisuals::ColoursFor(FName(TEXT("Death")), Primary, Secondary))
		{
			Made->SetVariableLinearColor(CataclysmEffectParameterNames::ElementColour, Primary);
			Made->SetVariableLinearColor(CataclysmEffectParameterNames::ElementColourDark, Secondary);
		}
		if (float FloorZ = 0.0f; CataclysmEffectPlacement::FloorSurfaceUnder(Stage.World.Get(), At, FloorZ))
		{
			Made->SetVariableFloat(TEXT("Floor"), static_cast<float>(At.Z) - FloorZ);
		}
		Made->SetTranslucentSortPriority(-10);
		Made->Activate(/*bReset=*/true);
		if (Seconds > 0.0f)
		{
			FTimerHandle Stops;
			Stage.World->GetTimerManager().SetTimer(Stops, FTimerDelegate::CreateWeakLambda(Made, [Made] { Made->Deactivate(); }), Seconds,
													/*bLoop=*/false);
		}
	}

	FCataclysmDeathSignAsk BonesFrom(const FStage& Stage, const FVector2D& From, const FVector2D& To, float ThickCm, float HighCm)
	{
		FCataclysmDeathSignAsk Ask;
		Ask.At = Stage.Spot(From);
		Ask.Toward = Stage.Spot(To);
		Ask.SizeCm = ThickCm;
		Ask.HighCm = HighCm;
		Ask.Seconds = 1.5f;
		return Ask;
	}

	ACharacter* Enemy(const FStage& Stage, int32 Which)
	{
		return Stage.Staged.IsValidIndex(Which) ? Cast<ACharacter>(Stage.Staged[Which].Get()) : nullptr;
	}

	/** How many times the 180 cm the particles are made for this body is high. */
	float TimesAsHigh(const ACharacter& Body)
	{
		return Body.GetSimpleCollisionHalfHeight() / 90.0f;
	}

	/** Where on an enemy something is, from one share of its half height over its middle to another. */
	FVector On(const FStage& Stage, int32 Which, double Across, double Up)
	{
		const ACharacter* One = Enemy(Stage, Which);
		return One ? One->GetActorLocation() + FVector(0.0, Across, One->GetSimpleCollisionHalfHeight() * Up) : FVector::ZeroVector;
	}

	void Bones(FStage& Stage)
	{
		// A LONG ONE FROM THE PLAYER THROUGH THE ENEMY AT THE RIGHT, the same before the warning at the left but dissolved, and a short one.
		TArray<FCataclysmDeathSignAsk> Asks = {BonesFrom(Stage, FVector2D(30.0, 35.0), EnemiesAt[0], 13.0f, 95.0f),
											   BonesFrom(Stage, FVector2D(30.0, -40.0), EnemiesAt[1], 13.0f, 95.0f),
											   BonesFrom(Stage, FVector2D(-105.0, 170.0), EnemiesAt[2], 9.0f, 60.0f)};
		Asks[1].SeeThrough = 0.5f;
		Asks[2].LateSeconds = 0.1f;
		Stage.Expect(FCataclysmDeathSigns::Show(*Stage.Player, Asks), TEXT("Death's bones"));
		for (const FCataclysmDeathSignAsk& Ask : Asks)
		{
			Particles(Stage, Earth, Ask.At, Ask.At + FVector::ForwardVector, 0.7f);
		}
		Stage.SayWhere(TEXT("bones"), Asks[0].At, Asks[0].Toward + FVector(0.0, 0.0, 95.0));
		Stage.SayWhere(TEXT("bones_dissolved"), Asks[1].At, Asks[1].Toward + FVector(0.0, 0.0, 95.0));
		Stage.SayWhere(TEXT("bones_short"), Asks[2].At, Asks[2].Toward + FVector(0.0, 0.0, 60.0));
	}

	void LinenAndRime(FStage& Stage)
	{
		// RIME TO THE KNEES, THE HIPS AND THE ANKLES; linen on the arms of the first two.
		constexpr float Slows[] = {40.0f, 50.0f, 20.0f};
		constexpr float Seconds = 1.8f;
		for (int32 Which = 0; Which < 3; ++Which)
		{
			ACharacter* One = Enemy(Stage, Which);
			if (!One)
			{
				continue;
			}
			FCataclysmDeathSigns::Rime(*One->GetMesh(), FCataclysmDeathSigns::RimeFor(Slows[Which]), Seconds);
			if (Which < 2)
			{
				const TArray<ACataclysmModelLook*> Linen = FCataclysmDeathSigns::LinenOnTheArmsOf(*Stage.Player, *One, Seconds);
				Stage.Expect(Linen.IsEmpty() ? nullptr : Linen[0], TEXT("Death's linen"));
			}
		}
		Stage.SayWhere(TEXT("rime_knees"), On(Stage, 0, -25.0, -1.0), On(Stage, 0, 25.0, 0.0));
		Stage.SayWhere(TEXT("rime_hips"), On(Stage, 1, -25.0, -1.0), On(Stage, 1, 25.0, 0.0));
		Stage.SayWhere(TEXT("rime_ankles"), On(Stage, 2, -25.0, -1.0), On(Stage, 2, 25.0, 0.0));
		Stage.SayWhere(TEXT("linen"), On(Stage, 0, -45.0, -0.3), On(Stage, 0, 45.0, 0.6));
	}

	/** As the rime of the moment above comes to its end. */
	void RimeCracksOff(FStage& Stage)
	{
		for (int32 Which = 0; Which < 3; ++Which)
		{
			if (ACharacter* One = Enemy(Stage, Which))
			{
				Particles(Stage, RimeOff, One->GetActorLocation(), One->GetActorLocation() + FVector::ForwardVector, TimesAsHigh(*One), One);
			}
		}
	}

	void RotAndDrops(FStage& Stage)
	{
		// ROT IN THE FIRST TWO, from a wound toward the player; the first is poisoned, the second bleeds; from the third a breath flows back.
		for (int32 Which = 0; Which < 2; ++Which)
		{
			ACharacter* One = Enemy(Stage, Which);
			if (!One)
			{
				continue;
			}
			const FVector Middle = One->GetActorLocation();
			const double Half = One->GetSimpleCollisionHalfHeight();
			const FVector ToPlayer = (Stage.Player->GetActorLocation() - Middle).GetSafeNormal2D();
			FCataclysmDeathSigns::Rot(*One->GetMesh(), Middle + ToPlayer * One->GetSimpleCollisionRadius() + FVector(0.0, 0.0, Half * 0.3),
									  static_cast<float>(Half) * 0.45f, 1.7f);
			Particles(Stage, Which == 0 ? Poison : Blood, Middle, Middle + FVector::ForwardVector, TimesAsHigh(*One), One, 1.7f);
		}
		Stage.SayWhere(TEXT("rot_poison"), On(Stage, 0, -40.0, -1.0), On(Stage, 0, 40.0, 0.8));
		Stage.SayWhere(TEXT("rot_blood"), On(Stage, 1, -40.0, -1.0), On(Stage, 1, 40.0, 0.8));
		const FVector From = Stage.Spot(EnemiesAt[2], 90.0f);
		const FVector To = Stage.Spot(FVector2D::ZeroVector, 100.0f);
		Particles(Stage, Breath, From, To, static_cast<float>(FVector::Dist(From, To)) / 400.0f);
		Stage.SayWhere(TEXT("breath"), From, To);
	}

	void EarthAndBurst(FStage& Stage)
	{
		const FVector Grave = Stage.Spot(FVector2D(60.0, 120.0));
		Particles(Stage, Earth, Grave, Grave + FVector::ForwardVector, 1.5f);
		Stage.SayWhere(TEXT("earth"), Grave - FVector(75.0, 75.0, 0.0), Grave + FVector(75.0, 75.0, 60.0));
		// WHERE THE FOLLOWER STANDS, three meters wide. It stays standing: only the look is judged.
		const FVector Follower = Stage.Spot(FollowerAt, 60.0f);
		Particles(Stage, Burst, Follower, Follower + FVector::ForwardVector, 3.0f);
		Stage.SayWhere(TEXT("burst"), Follower - FVector(200.0, 200.0, 50.0), Follower + FVector(200.0, 200.0, 50.0));
	}

	/** What a ring of bones and Pall of Ending would cost together: twelve bones, rime, rot and linen on all of the staged. */
	void Costliest(FStage& Stage)
	{
		TArray<FCataclysmDeathSignAsk> Asks;
		for (int32 Index = 0; Index < 12; ++Index)
		{
			const FVector2D Out = FVector2D(1.0, 0.0).GetRotated(Index * 30.0);
			Asks.Add(BonesFrom(Stage, Out * 80.0, Out * 400.0, 13.0f, 95.0f));
			Asks.Last().Seconds = 0.0f;
		}
		Stage.Expect(FCataclysmDeathSigns::Show(*Stage.Player, Asks), TEXT("Death's bones"));
		for (int32 Which = 0; Which < Stage.Staged.Num(); ++Which)
		{
			if (ACharacter* One = Enemy(Stage, Which))
			{
				FCataclysmDeathSigns::Rime(*One->GetMesh(), 0.52f, 0.0f);
				FCataclysmDeathSigns::Rot(*One->GetMesh(), One->GetActorLocation(), 30.0f, 0.0f);
				FCataclysmDeathSigns::LinenOnTheArmsOf(*Stage.Player, *One, 0.0f);
			}
		}
	}

	/** What Pall of Ending and the slows leave on an enemy. */
	ACataclysmModelLook* OnOneBody(FStage& Stage, AActor& Body)
	{
		const ACharacter* One = Cast<ACharacter>(&Body);
		if (!One)
		{
			return nullptr;
		}
		FCataclysmDeathSigns::Rime(*One->GetMesh(), 0.52f, 0.8f);
		const TArray<ACataclysmModelLook*> Linen = FCataclysmDeathSigns::LinenOnTheArmsOf(*Stage.Player, *One, 0.8f);
		return Linen.IsEmpty() ? nullptr : Linen[0];
	}

	TArray<FString> Files()
	{
		TArray<FString> All = FCataclysmDeathSigns::FilesOf({ECataclysmDeathSign::Bones, ECataclysmDeathSign::Linen});
		All.Append({FCataclysmDeathSigns::BodyMaterial, Poison, Blood, Breath, Earth, RimeOff, Burst});
		return All;
	}

	const FMoment Moments[] = {{0.2f, &Bones}, {2.0f, &LinenAndRime}, {3.8f, &RimeCracksOff}, {4.7f, &RotAndDrops}, {7.2f, &EarthAndBurst}};

	const FAdds Deaths(FList{TEXT("Death"), &Files, Moments, 8.4f, &Costliest, TEXT("twelve bones, and rime, rot and linen on every body"),
								  &OnOneBody, TEXT("rime, and linen on both arms")});
}

#endif // !UE_BUILD_SHIPPING
