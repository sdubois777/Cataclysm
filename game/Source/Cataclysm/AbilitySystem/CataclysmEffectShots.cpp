// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmParticleEffect.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/MeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `Cataclysm.EffectShots pictures|cost <list file> <folder>`: DEVELOPMENT ONLY. Plays effects at the game's own camera beside
 * the player's body, and quits the game when it is done. `tools/effect_shots.py` writes the list, starts the game and reads
 * what comes out. Written 2026-12-22 for the Demonic Dagger's sample.
 *
 * A LINE OF THE LIST is a name for the pictures, the effect's asset path, a scale, and a damage type or `-` for the
 * effect's own colours, with spaces between, and after those, if it is wanted, how many cm to the right of the body,
 * and then settings of the effect as Name=Number. A colour after the folder, as six hexadecimal digits, paints the ground in
 * the game's own stone in that colour: no ordinary floor of the game is dark yet, and light effects look another way on one.
 *
 * `pictures` first plays every effect once unseen, so that its shaders are compiled, and waits until none is left to
 * compile. Then it saves one picture with nothing playing and eight of each effect, at the seconds in `Moments`. THE CLOCK
 * GOES A SIXTIETH OF A SECOND A FRAME, however long a picture takes to save, so two runs show the same moments.
 *
 * `cost` saves no pictures: it plays each effect three times a second for three seconds, as Everywhere at Once would, while
 * the engine's own counter runs (`fx.ParticlePerfStats.RunTest`), whose table goes to `Saved/Profiling/ParticlePerf`.
 *
 * It opens and changes no effect. It has no automated test: it is a camera, and its pictures are its check.
 */
namespace CataclysmEffectShots
{
	constexpr float Moments[] = {0.05f, 0.15f, 0.3f, 0.5f, 0.8f, 1.2f, 2.0f, 3.5f};
	/** An effect still playing after this long is written down as lasting. */
	constexpr float LongestSeconds = 4.0f;
	constexpr float CostSecondsEach = 3.0f;
	constexpr float CostSecondsBetween = 1.0f / 3.0f;
	/** Beside the body, to the right as the camera sees it, when the line does not say otherwise. */
	constexpr float BesideCm = 200.0f;

	struct FOne
	{
		FString Name;
		FString Path;
		float Scale = 1.0f;
		FName DamageType;
		float RightCm = BesideCm;
		/** Settings of the effect by name, `Name=Number` in the line. `Yaw` turns the whole effect. */
		TMap<FName, float> Settings;
		TWeakObjectPtr<UNiagaraSystem> System;
	};

	struct FRun
	{
		TWeakObjectPtr<UWorld> World;
		TArray<FOne> Effects;
		FString Folder;
		bool bCost = false;
		bool bWarm = false;
		int32 Index = -1;
		int32 Moment = 0;
		double StepBegan = 0.0;
		double LastPlayed = 0.0;
		int32 QuietFrames = 0;
		TWeakObjectPtr<UNiagaraComponent> Playing;
		FVector Extent = FVector::ZeroVector;
	};

	UNiagaraComponent* Play(const FRun& Run, const FOne& One)
	{
		UWorld* World = Run.World.Get();
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Pawn || !One.System.IsValid())
		{
			return nullptr;
		}
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World, One.System.Get(), Pawn->GetActorLocation() + FVector(0.0f, One.RightCm, 0.0f),
			FRotator(0.0f, One.Settings.FindRef(TEXT("Yaw")), 0.0f),
			FVector(One.Scale), /*bAutoDestroy=*/true, /*bAutoActivate=*/false, ENCPoolMethod::None, /*bPreCullCheck=*/false);
		FLinearColor Primary;
		FLinearColor Secondary;
		// `Green` IS NO DAMAGE TYPE: a colour none of the effects has, to see where the setting reaches.
		const bool bGreen = One.DamageType == TEXT("Green");
		Primary = Secondary = FLinearColor(0.0f, 5.0f, 0.0f);
		if (Component && (bGreen || UCataclysmElementVisuals::ColoursFor(One.DamageType, Primary, Secondary)))
		{
			Component->SetVariableLinearColor(FCataclysmSkillVisuals::PackColourParameter, Primary);
			// AND BY THE SETTING'S OWN TYPE: a value of another type is dropped without a word.
			if (bGreen)
			{
				TArray<FNiagaraVariable> Settings;
				One.System->GetExposedParameters().GetUserParameters(Settings);
				for (const FNiagaraVariable& Setting : Settings)
				{
					if (Setting.GetName().ToString().EndsWith(FCataclysmSkillVisuals::PackColourParameter.ToString()))
					{
						UE_LOG(LogCataclysm, Log, TEXT("EFFECT SETTING %s: %s is a %s"), *One.Name,
							   *Setting.GetName().ToString(), *Setting.GetType().GetName());
					}
				}
				Component->SetVariableVec4(FCataclysmSkillVisuals::PackColourParameter, FVector4(0.0, 5.0, 0.0, 1.0));
				Component->SetVariableVec3(FCataclysmSkillVisuals::PackColourParameter, FVector(0.0, 5.0, 0.0));
			}
			Component->SetVariableLinearColor(CataclysmEffectParameterNames::ElementColour, Primary);
			Component->SetVariableLinearColor(CataclysmEffectParameterNames::ElementColourDark, Secondary);
		}
		if (Component)
		{
			for (const TPair<FName, float>& Setting : One.Settings)
			{
				Component->SetVariableFloat(Setting.Key, Setting.Value);
			}
			Component->Activate(/*bReset=*/true);
		}
		return Component;
	}

	void End(FRun& Run)
	{
		if (UNiagaraComponent* Component = Run.Playing.Get())
		{
			Component->DestroyComponent();
		}
		Run.Playing.Reset();
	}

	void Picture(const FRun& Run, const FString& Name)
	{
		FScreenshotRequest::RequestScreenshot(Run.Folder / Name + TEXT(".png"), /*bInShowUI=*/false,
											  /*bAddFilenameSuffix=*/false);
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** Begins the next effect, or answers false when there is none. */
	bool Next(FRun& Run, double Now)
	{
		End(Run);
		++Run.Index;
		Run.Moment = 0;
		Run.StepBegan = Now;
		Run.LastPlayed = -1.0;
		Run.Extent = FVector::ZeroVector;
		if (!Run.Effects.IsValidIndex(Run.Index))
		{
			return false;
		}
		if (!Run.bCost || !Run.bWarm)
		{
			Run.Playing = Play(Run, Run.Effects[Run.Index]);
		}
		return true;
	}

	/** No enemy and no interface: the map sends enemies at the player, and either would be measured as part of an effect. */
	void ClearTheScene(UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			Enemy->Destroy();
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
	}

	/** One frame. Answers whether there is another. */
	bool Step(FRun& Run)
	{
		UWorld* World = Run.World.Get();
		if (!World)
		{
			return false;
		}
		ClearTheScene(World);
		const double Now = World->GetTimeSeconds();
		const float Seconds = static_cast<float>(Now - Run.StepBegan);

		// FIRST, EVERY EFFECT UNSEEN, then a wait until a second of frames has gone by with nothing to compile.
		if (!Run.bWarm)
		{
			if (Run.Index < Run.Effects.Num())
			{
				if (Run.Index < 0 || Seconds > 0.7f)
				{
					Next(Run, Now);
				}
				return true;
			}
			Run.QuietFrames = ShadersLeft() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < 60)
			{
				return true;
			}
			Run.bWarm = true;
			Run.Index = -1;
			if (Run.bCost)
			{
				GEngine->Exec(World, TEXT("t.MaxFPS 60"));
				GEngine->Exec(World, *FString::Printf(TEXT("fx.ParticlePerfStats.RunTest %d 1 1 0"),
													  FMath::CeilToInt(Run.Effects.Num() * CostSecondsEach * 60.0f)));
			}
			else
			{
				Picture(Run, TEXT("nothing"));
			}
			// THE FIRST EFFECT BEGINS A FRAME LATER, so the picture with nothing playing shows nothing.
			Run.StepBegan = Now;
			return true;
		}
		if (Run.Index < 0)
		{
			return Next(Run, Now);
		}

		const FOne& One = Run.Effects[Run.Index];
		if (Run.bCost)
		{
			if (Seconds >= CostSecondsEach)
			{
				return Next(Run, Now);
			}
			if (Run.LastPlayed < 0.0 || Now - Run.LastPlayed >= CostSecondsBetween)
			{
				Run.LastPlayed = Now;
				Play(Run, One);
			}
			return true;
		}

		const UNiagaraComponent* Component = Run.Playing.Get();
		const bool bPlays = Component && Component->IsActive();
		if (bPlays)
		{
			Run.Extent = Run.Extent.ComponentMax(Component->Bounds.BoxExtent);
		}
		if (Run.Moment < UE_ARRAY_COUNT(Moments) && Seconds >= Moments[Run.Moment] - 0.001f)
		{
			Picture(Run, FString::Printf(TEXT("%s_%d"), *One.Name, Run.Moment + 1));
			++Run.Moment;
		}
		// WHEN IT ENDED, written once, and the next only when all pictures are taken.
		if (Run.LastPlayed < 0.0 && (!bPlays || Seconds >= LongestSeconds))
		{
			Run.LastPlayed = Now;
			UE_LOG(LogCataclysm, Log, TEXT("EFFECT SHOT %s: %s %.2f s; box %.0f by %.0f by %.0f cm"), *One.Name,
				   bPlays ? TEXT("still playing after") : TEXT("ended after"), Seconds, Run.Extent.X * 2.0,
				   Run.Extent.Y * 2.0, Run.Extent.Z * 2.0);
		}
		// A FEW FRAMES AFTER THE LAST PICTURE WAS ASKED FOR: it is taken at the end of the frame, and showed the next effect.
		return Run.LastPlayed < 0.0 || Run.Moment < UE_ARRAY_COUNT(Moments) || Seconds < Moments[Run.Moment - 1] + 0.1f
			? true
			: Next(Run, Now);
	}

	/** Everything that is not a body: the ground, the walls and what stands on them. */
	void PaintTheGround(UWorld* World, const FString& ColourHex)
	{
		UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Effects/M_WarlordStone.M_WarlordStone"));
		UMaterialInstanceDynamic* Made = Stone ? UMaterialInstanceDynamic::Create(Stone, World) : nullptr;
		int32 Painted = 0;
		for (TActorIterator<AActor> It(World); It && Made; ++It)
		{
			if (It->IsA<APawn>() || It->GetOwner() != nullptr)
			{
				continue;
			}
			It->ForEachComponent<UMeshComponent>(false, [Made, &Painted](UMeshComponent* Mesh)
			{
				for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
				{
					Mesh->SetMaterial(Slot, Made);
					++Painted;
				}
			});
		}
		if (Made)
		{
			Made->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(ColourHex)));
		}
		UE_LOG(LogCataclysm, Log, TEXT("EFFECT SHOTS: %d surfaces painted in %s"), Painted, *ColourHex);
	}

	void Begin(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		TArray<FString> Lines;
		if (!World || (Args.Num() != 3 && Args.Num() != 4) || (Args[0] != TEXT("pictures") && Args[0] != TEXT("cost"))
			|| !FFileHelper::LoadFileToStringArray(Lines, *Args[1]))
		{
			Ar.Log(TEXT("Cataclysm.EffectShots pictures|cost <list file> <folder>. Nothing was started."));
			return;
		}
		const TSharedRef<FRun> Run = MakeShared<FRun>();
		Run->World = World;
		if (Args.Num() == 4)
		{
			PaintTheGround(World, Args[3]);
		}
		Run->bCost = Args[0] == TEXT("cost");
		Run->Folder = Args[2];
		for (const FString& Line : Lines)
		{
			TArray<FString> Parts;
			if (Line.ParseIntoArrayWS(Parts) < 4)
			{
				continue;
			}
			FOne One;
			One.Name = Parts[0];
			One.Path = Parts[1];
			One.Scale = FCString::Atof(*Parts[2]);
			One.DamageType = Parts[3] == TEXT("-") ? NAME_None : FName(*Parts[3]);
			One.RightCm = Parts.Num() > 4 ? FCString::Atof(*Parts[4]) : BesideCm;
			for (int32 Part = 5; Part < Parts.Num(); ++Part)
			{
				FString Name;
				FString Value;
				if (Parts[Part].Split(TEXT("="), &Name, &Value))
				{
					One.Settings.Add(FName(*Name), FCString::Atof(*Value));
				}
			}
			UNiagaraSystem* System = Cast<UNiagaraSystem>(FCataclysmParticleEffect::Load(*One.Path));
			if (!System)
			{
				UE_LOG(LogCataclysm, Log, TEXT("EFFECT SHOT %s: NOT LOADED, %s"), *One.Name, *One.Path);
				continue;
			}
			System->AddToRoot();
			One.System = System;
			Run->Effects.Add(One);
		}
		if (!Run->bCost)
		{
			FApp::SetFixedDeltaTime(1.0 / 60.0);
			FApp::SetUseFixedTimeStep(true);
		}
		UE_LOG(LogCataclysm, Log, TEXT("EFFECT SHOTS: %d of %d effects loaded"), Run->Effects.Num(), Lines.Num());
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
			[Run](float)
			{
				if (Step(*Run))
				{
					return true;
				}
				UE_LOG(LogCataclysm, Log, TEXT("EFFECT SHOTS: done"));
				// TWO SECONDS LATER, so the last picture and the engine's table are written.
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
														 [](float)
														 {
															 FPlatformMisc::RequestExit(false);
															 return false;
														 }),
													 2.0f);
				return false;
			}));
	}
}

static FAutoConsoleCommandWithWorldArgsAndOutputDevice GCataclysmEffectShotsCommand(
	TEXT("Cataclysm.EffectShots"),
	TEXT("DEVELOPMENT ONLY. Play the effects a file lists beside the player and save pictures of each, or measure their "
		 "cost, then quit: Cataclysm.EffectShots pictures|cost <list file> <folder>. Started by tools/effect_shots.py."),
	FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&CataclysmEffectShots::Begin));

#endif // !UE_BUILD_SHIPPING
