// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmModelLookShots.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmDeathGraves.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDeathWorn.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Cataclysm.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformTime.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

/**
 * What the picture run shows of Death: its signs (`CataclysmDeathSign.h`, `tools/generate_death_effects.py`), each as a skill will use it. EVERY SIGN OF AN
 * ENEMY ON TWO BODIES AT ONCE, one after another and never two on top of each other: at the right the pale Imp, at the left one of War's soldiers,
 * because a sign that is seen on a pale body may be lost on a dark one (the coordinator, 2026-12-23). `tools/death_sign_cards.py` cuts the pictures
 * into one card for each sign.
 */
namespace CataclysmDeathSignShots
{
	using namespace CataclysmModelLookShots;

	const TCHAR* const Poison = TEXT("/Game/Effects/Systems/Skills/NS_Death_Poison.NS_Death_Poison");
	const TCHAR* const Blood = TEXT("/Game/Effects/Systems/Skills/NS_Death_Blood.NS_Death_Blood");
	const TCHAR* const Breath = TEXT("/Game/Effects/Systems/Skills/NS_Death_Breath.NS_Death_Breath");
	const TCHAR* const Earth = TEXT("/Game/Effects/Systems/Skills/NS_Death_Earth.NS_Death_Earth");
	const TCHAR* const RimeOff = TEXT("/Game/Effects/Systems/Skills/NS_Death_Rime_Off.NS_Death_Rime_Off");
	const TCHAR* const Burst = TEXT("/Game/Effects/Systems/Skills/NS_Death_Burst.NS_Death_Burst");
	const TCHAR* const BonesFloor = TEXT("/Game/Effects/Systems/Skills/NS_Death_Bones_Floor.NS_Death_Bones_Floor");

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

	/** The two that every sign of an enemy is shown on, and what the pictures call them. */
	constexpr int32 Both[] = {0, 1};
	const TCHAR* const Called[] = {TEXT("pale"), TEXT("dark")};

	/** Says where a body with its sign stands in the picture. */
	void SayBoth(const FStage& Stage, const TCHAR* Sign)
	{
		for (const int32 Which : Both)
		{
			Stage.SayWhere(*FString::Printf(TEXT("%s_%s"), Sign, Called[Which]), On(Stage, Which, -45.0, -1.0), On(Stage, Which, 45.0, 1.0));
		}
	}

	/** Does something each frame for so long, and tells it how much time has passed. */
	void EachFrame(const FStage& Stage, float Seconds, TFunction<void(float)> Does)
	{
		UWorld* World = Stage.World.Get();
		const TSharedRef<FTimerHandle> Timer = MakeShared<FTimerHandle>();
		const double Began = World->GetTimeSeconds();
		World->GetTimerManager().SetTimer(*Timer, FTimerDelegate::CreateWeakLambda(World, [World, Timer, Began, Seconds, Does]
		{
			const float Since = static_cast<float>(World->GetTimeSeconds() - Began);
			Does(FMath::Min(Since, Seconds));
			if (Since >= Seconds)
			{
				// A COPY, because clearing the timer destroys this very function and what it holds.
				FTimerHandle Its = *Timer;
				World->GetTimerManager().ClearTimer(Its);
			}
		}), 1.0f / 60.0f, /*bLoop=*/true);
	}

	/** One of War's soldiers takes the place of the second Imp, once and for all floors. */
	void SoldierAtTheLeft(FStage& Stage)
	{
		ACharacter* Imp = Enemy(Stage, 1);
		if (!Imp || Imp->IsA<ACataclysmLegionaryCharacter>())
		{
			return;
		}
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const float HalfHeight = GetDefault<ACataclysmLegionaryCharacter>()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		ACataclysmLegionaryCharacter* Soldier = Stage.World->SpawnActor<ACataclysmLegionaryCharacter>(
			ACataclysmLegionaryCharacter::StaticClass(), Stage.Spot(EnemiesAt[1], HalfHeight), Imp->GetActorRotation(), Parameters);
		if (!Soldier)
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: the soldier could not be made, so both bodies are pale"));
			return;
		}
		Soldier->DetachFromControllerPendingDestroy();
		Soldier->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		Soldier->SetHealth(100000000.0f);
		if (!Soldier->GetMesh()->GetSkeletalMeshAsset())
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: the soldier has no body here; are its files installed?"));
		}
		Stage.Staged[1] = Soldier;
		Imp->Destroy();
	}

	void Bones(FStage& Stage)
	{
		// THROUGH EACH OF THE TWO AND OUT BEHIND IT, one a little later than the other; and one dissolved, as it stands before a warning.
		TArray<FCataclysmDeathSignAsk> Asks = {BonesFrom(Stage, FVector2D(30.0, 35.0), EnemiesAt[0] * 1.30, 13.0f, 105.0f),
											   BonesFrom(Stage, FVector2D(30.0, -40.0), EnemiesAt[1] * 1.30, 13.0f, 105.0f),
											   BonesFrom(Stage, FVector2D(-105.0, 170.0), EnemiesAt[2], 9.0f, 60.0f)};
		Asks[1].LateSeconds = 0.1f;
		Asks[2].SeeThrough = 0.5f;
		Stage.Expect(FCataclysmDeathSigns::Show(*Stage.Player, Asks), TEXT("Death's bones"));
		for (const FCataclysmDeathSignAsk& Ask : Asks)
		{
			// THE FLOOR TEARS OPEN AT EACH JOINT: made for a way of four metres along X.
			Particles(Stage, BonesFloor, Ask.At, FVector(Ask.Toward.X, Ask.Toward.Y, Ask.At.Z), static_cast<float>(FVector::Dist2D(Ask.At, Ask.Toward)) / 400.0f);
		}
		SayBoth(Stage, TEXT("bones"));
		Stage.SayWhere(TEXT("bones_dissolved"), Asks[2].At, Asks[2].Toward + FVector(0.0, 0.0, 60.0));
	}

	void Rime(FStage& Stage)
	{
		// TO THE HIPS OF THE PALE ONE AND THE KNEES OF THE DARK ONE; to the ankles of the third.
		constexpr float Slows[] = {50.0f, 40.0f, 20.0f};
		for (int32 Which = 0; Which < 3; ++Which)
		{
			if (ACharacter* One = Enemy(Stage, Which))
			{
				FCataclysmDeathSigns::Rime(*One->GetMesh(), FCataclysmDeathSigns::RimeFor(Slows[Which]), 1.7f);
			}
		}
		SayBoth(Stage, TEXT("rime"));
		Stage.SayWhere(TEXT("rime_ankles"), On(Stage, 2, -25.0, -1.0), On(Stage, 2, 25.0, 0.0));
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

	void Linen(FStage& Stage)
	{
		ACataclysmDeathWorn* Worn = ACataclysmDeathWorn::In(Stage.World.Get());
		for (const int32 Which : Both)
		{
			const ACharacter* One = Enemy(Stage, Which);
			if (One && Worn)
			{
				Worn->PutLinenOn(*One, 1.9f);
			}
		}
		if (!Worn || !Worn->Linen())
		{
			UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: nothing was shown of Death's linen"));
		}
		SayBoth(Stage, TEXT("linen"));
	}

	void Rot(FStage& Stage)
	{
		// FROM A WOUND TOWARD THE PLAYER.
		for (const int32 Which : Both)
		{
			if (ACharacter* One = Enemy(Stage, Which))
			{
				const double Half = One->GetSimpleCollisionHalfHeight();
				const FVector ToPlayer = (Stage.Player->GetActorLocation() - One->GetActorLocation()).GetSafeNormal2D();
				FCataclysmDeathSigns::Rot(*One->GetMesh(), One->GetActorLocation() + ToPlayer * One->GetSimpleCollisionRadius() + FVector(0.0, 0.0, Half * 0.3),
										  static_cast<float>(Half) * 0.48f, 1.9f);
			}
		}
		SayBoth(Stage, TEXT("rot"));
	}

	void DropsOf(FStage& Stage, const TCHAR* System, const TCHAR* Sign)
	{
		for (const int32 Which : Both)
		{
			if (ACharacter* One = Enemy(Stage, Which))
			{
				Particles(Stage, System, One->GetActorLocation(), One->GetActorLocation() + FVector::ForwardVector, TimesAsHigh(*One), One, 1.4f);
			}
		}
		SayBoth(Stage, Sign);
	}

	void Poisoned(FStage& Stage) { DropsOf(Stage, Poison, TEXT("poison")); }
	void Bleeding(FStage& Stage) { DropsOf(Stage, Blood, TEXT("blood")); }

	void BreathToThePlayer(FStage& Stage)
	{
		const FVector To = Stage.Spot(FVector2D::ZeroVector, 115.0f);
		for (const int32 Which : Both)
		{
			const FVector From = On(Stage, Which, 0.0, 0.35);
			Particles(Stage, Breath, From, To, static_cast<float>(FVector::Dist(From, To)) / 400.0f);
			Stage.SayWhere(*FString::Printf(TEXT("breath_%s"), Called[Which]), From, To);
		}
	}

	void GraveAndBurst(FStage& Stage)
	{
		const FVector At = Stage.Spot(FVector2D(40.0, 170.0));
		const FVector Beside = Stage.Spot(FVector2D(-45.0, 185.0));
		Stage.Expect(FCataclysmDeathGraves::Earth(*Stage.Player, At, At + FVector::RightVector, 170.0f, 80.0f, /*bFrozen=*/false, 1.8f), TEXT("Death's grave"));
		Stage.Expect(FCataclysmDeathGraves::Heap(*Stage.Player, Beside, 75.0f, 1.8f), TEXT("the heap beside it"));
		Particles(Stage, Earth, At, At + FVector::ForwardVector, 1.3f);
		Stage.SayWhere(TEXT("grave"), At - FVector(90.0, 90.0, 0.0), At + FVector(50.0, 90.0, 60.0));
		// WHERE THE FOLLOWER STANDS, three meters wide. It is gone as it bursts, as one that explodes is.
		const FVector Follower = Stage.Spot(FollowerAt, 60.0f);
		Particles(Stage, Burst, Follower, Follower + FVector::ForwardVector, 3.0f);
		Stage.SayWhere(TEXT("burst"), Follower - FVector(200.0, 200.0, 50.0), Follower + FVector(200.0, 200.0, 50.0));
		if (ACharacter* Its = Enemy(Stage, 3))
		{
			EachFrame(Stage, 1.7f, [Its = TWeakObjectPtr<ACharacter>(Its)](float Since)
			{
				if (Its.IsValid())
				{
					Its->SetActorHiddenInGame(Since > 0.16f && Since < 1.69f);
				}
			});
		}
	}

	void SoulsHalfOut(FStage& Stage)
	{
		for (const int32 Which : Both)
		{
			ACharacter* One = Enemy(Stage, Which);
			USkeletalMeshComponent* Soul = One ? FCataclysmDeathSigns::SoulOutOf(*One, One->GetActorLocation() - Stage.Player->GetActorLocation()) : nullptr;
			if (!Soul)
			{
				UE_LOG(LogCataclysm, Error, TEXT("MODEL LOOKS: no soul came out of the %s one"), Called[Which]);
				continue;
			}
			FTimerHandle Back;
			Stage.World->GetTimerManager().SetTimer(Back, FTimerDelegate::CreateWeakLambda(Soul, [Soul] { FCataclysmDeathSigns::PutTheSoulBack(*Soul); }), 1.6f,
													/*bLoop=*/false);
		}
		SayBoth(Stage, TEXT("soul_out"));
	}

	void SoulsFly(FStage& Stage)
	{
		constexpr float FliesSeconds = 0.95f;
		for (const int32 Which : Both)
		{
			FCataclysmDeathSignAsk Ask;
			Ask.Sign = ECataclysmDeathSign::Soul;
			Ask.At = Stage.Spot(FVector2D(EnemiesAt[Which]) * 0.12, 120.0f);
			Ask.Toward = On(Stage, Which, 0.0, 0.3);
			Ask.LengthCm = 110.0f;
			Ask.Seconds = FliesSeconds + 0.4f;
			ACataclysmModelLook* Soul = FCataclysmDeathSigns::Show(*Stage.Player, MakeArrayView(&Ask, 1));
			Stage.Expect(Soul, TEXT("Death's flying soul"));
			if (Soul)
			{
				EachFrame(Stage, FliesSeconds, [Its = TWeakObjectPtr<ACataclysmModelLook>(Soul), From = Ask.At, To = Ask.Toward](float Since)
				{
					if (Its.IsValid())
					{
						Its->MoveTo(FMath::Lerp(From, To, static_cast<double>(FMath::Pow(Since / FliesSeconds, 1.4f))));
					}
				});
			}
			Stage.SayWhere(*FString::Printf(TEXT("soul_%s"), Called[Which]), Ask.At, Ask.Toward);
		}
	}

	/** A chain with its hook in the pale one, a rope with its hook in the dark one; both are hauled toward the player's hand. */
	void Dragged(FStage& Stage)
	{
		for (const int32 Which : Both)
		{
			ACharacter* One = Enemy(Stage, Which);
			if (!One)
			{
				continue;
			}
			const FVector In = On(Stage, Which, 0.0, 0.25);
			const FVector Hand = Stage.Spot(FVector2D(EnemiesAt[Which]) * 0.15, 125.0f);
			Stage.Expect(FCataclysmDeathGraves::HookedOn(*Stage.Player, In, Hand, 1.6f, /*bRope=*/Which == 1), Which == 1 ? TEXT("Death's rope") : TEXT("Death's chain"));
			EachFrame(Stage, 1.6f, [Its = TWeakObjectPtr<ACharacter>(One), At = One->GetActorLocation(), Way = (Hand - In).GetSafeNormal2D()](float Since)
			{
				if (Its.IsValid())
				{
					// AS THE MATERIAL HAULS. It stands at its place again as the picture ends.
					const float Share = Since >= 1.59f ? 0.0f : FMath::SmoothStep(0.26f, 0.8f, Since);
					Its->SetActorLocation(At + Way * FCataclysmDeathGraves::HauledCm * Share, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
				}
			});
			Stage.SayWhere(Which == 1 ? TEXT("rope_dark") : TEXT("chain_pale"), Hand, On(Stage, Which, 0.0, 0.9));
		}
	}

	/** The follower vanishes under one cloth as the player comes out of the other. */
	void Cloths(FStage& Stage)
	{
		TArray<FCataclysmDeathSignAsk> Asks;
		FCataclysmDeathSignAsk& Drops = Asks.AddDefaulted_GetRef();
		Drops.Sign = ECataclysmDeathSign::Cloth;
		Drops.At = Stage.Spot(FollowerAt);
		Drops.Toward = Drops.At + FVector::ForwardVector;
		Drops.LengthCm = 130.0f;
		Drops.SizeCm = 150.0f;
		Drops.Seconds = 1.25f;
		FCataclysmDeathSignAsk Rises = Drops;
		Rises.At = Stage.Spot(FVector2D::ZeroVector);
		Rises.Toward = Rises.At + Stage.Player->GetActorForwardVector();
		Rises.SizeCm = Stage.Player->GetSimpleCollisionHalfHeight() * 2.0f;
		Rises.bRises = true;
		Rises.Seconds = 1.1f;
		Asks.Add(Rises);
		Stage.Expect(FCataclysmDeathSigns::Show(*Stage.Player, Asks), TEXT("Death's burial cloth"));
		if (ACharacter* Its = Enemy(Stage, 3))
		{
			EachFrame(Stage, 1.6f, [Its = TWeakObjectPtr<ACharacter>(Its)](float Since)
			{
				if (Its.IsValid())
				{
					Its->SetActorHiddenInGame(Since < 1.59f);
				}
			});
		}
		Stage.SayWhere(TEXT("cloth_drops"), Asks[0].At - FVector(130.0, 130.0, 0.0), Asks[0].At + FVector(130.0, 130.0, 150.0));
		Stage.SayWhere(TEXT("cloth_rises"), Asks[1].At - FVector(130.0, 130.0, 0.0), Asks[1].At + FVector(130.0, 130.0, 180.0));
	}

	/** One look that stays, so that a strike of which every sign hangs in `ACataclysmDeathWorn` has something to count by. */
	TWeakObjectPtr<ACataclysmModelLook> CountsBy;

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
		CountsBy = FCataclysmDeathSigns::Show(*Stage.Player, Asks);
		Stage.Expect(CountsBy.Get(), TEXT("Death's bones"));
		ACataclysmDeathWorn* Worn = ACataclysmDeathWorn::In(Stage.World.Get());
		for (int32 Which = 0; Which < Stage.Staged.Num(); ++Which)
		{
			if (ACharacter* One = Enemy(Stage, Which))
			{
				FCataclysmDeathSigns::Rime(*One->GetMesh(), 0.52f, 0.0f);
				FCataclysmDeathSigns::Rot(*One->GetMesh(), One->GetActorLocation(), 30.0f, 0.0f);
				if (Worn)
				{
					// LONGER THAN THE RUN and not for as long as it is weakened, which it is not.
					Worn->PutLinenOn(*One, 60.0f);
				}
			}
		}
	}

	/** What Pall of Ending and the slows leave on an enemy. THE TWO ARE TIMED APART, and with the twelfth so is what moving all of them takes. */
	ACataclysmModelLook* OnOneBody(FStage& Stage, AActor& Body)
	{
		static double RimeMs = 0.0;
		static double LinenMs = 0.0;
		static int32 Many = 0;
		const ACharacter* One = Cast<ACharacter>(&Body);
		ACataclysmDeathWorn* Worn = ACataclysmDeathWorn::In(Stage.World.Get());
		if (!One || !Worn)
		{
			return nullptr;
		}
		const double Begins = FPlatformTime::Seconds();
		FCataclysmDeathSigns::Rime(*One->GetMesh(), 0.52f, 0.8f);
		const double Between = FPlatformTime::Seconds();
		Worn->PutLinenOn(*One, 0.8f);
		const double Ends = FPlatformTime::Seconds();
		RimeMs += (Between - Begins) * 1000.0;
		LinenMs += (Ends - Between) * 1000.0;
		if (++Many == ACataclysmModelLook::MostEnemies)
		{
			Worn->Tick(0.0f);
			UE_LOG(LogCataclysm, Display,
				   TEXT("MODEL LOOKS COST: of one strike on twelve, rime with hoarfrost %.3f ms and linen %.3f ms; to move the %d strips and patches once took %.3f ms"),
				   RimeMs, LinenMs, Worn->Moving(), (FPlatformTime::Seconds() - Ends) * 1000.0);
			RimeMs = LinenMs = 0.0;
			Many = 0;
		}
		return CountsBy.Get();
	}

	TArray<FString> Files()
	{
		TArray<FString> All = FCataclysmDeathSigns::FilesOf({ECataclysmDeathSign::Bones, ECataclysmDeathSign::Linen, ECataclysmDeathSign::Cloth,
															 ECataclysmDeathSign::Chain, ECataclysmDeathSign::Earth, ECataclysmDeathSign::Soul});
		All.Append({FCataclysmDeathSigns::BodyMaterial, FCataclysmDeathSigns::SoulMaterial, Poison, Blood, Breath, Earth, RimeOff, Burst, BonesFloor});
		return All;
	}

	const FMoment Moments[] = {{0.0f, &SoldierAtTheLeft}, {0.3f, &Bones}, {2.1f, &Rime}, {3.8f, &RimeCracksOff}, {4.6f, &Linen}, {6.8f, &Rot},
							   {9.0f, &Poisoned}, {11.5f, &Bleeding}, {14.0f, &BreathToThePlayer}, {15.0f, &GraveAndBurst}, {17.1f, &SoulsHalfOut},
							   {19.2f, &SoulsFly}, {20.8f, &Dragged}, {22.8f, &Cloths}};

	const FAdds Deaths(FList{TEXT("Death"), &Files, Moments, 24.6f, &Costliest, TEXT("twelve bones, and rime, rot and linen on every body"),
								  &OnOneBody, TEXT("rime with hoarfrost, and linen on both arms")});
}

#endif // !UE_BUILD_SHIPPING
