// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#if WITH_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputMappingContext.h"
#include "Player/CataclysmPlayerController.h"

/**
 * REAL KEYS FOR A TEST: a local player for the game's own controller, so that the game's mapping context maps a key to the
 * game's own action and `ACataclysmPlayerController::InputKey` carries a press as the viewport delivers one. Written for
 * `CataclysmPauseTests.cpp` on 2026-12-13 and in a header since 2026-12-24, when a held key was found to switch an aura off
 * and on again, which no test that called the ability system could see.
 */
namespace CataclysmRealKeys
{
	/** A local player given to `Controller`, removed again before the world goes. The world has a game instance. */
	struct FLocalInput
	{
		FLocalInput(UWorld* World, ACataclysmPlayerController* Controller)
		{
			Instance = World ? World->GetGameInstance() : nullptr;
			if (!Instance || !Controller)
			{
				Why = TEXT("no game instance or no controller");
				return;
			}
			// NOT `UGameInstance::CreateLocalPlayer`, which raises an engine ensure (`IsDedicatedServerInstance()`,
			// GameInstance.cpp line 856) in a world with no game viewport, and so failed whichever of these tests made
			// the first local player of a run. Measured in this branch's first window, 2026-12-13.
			const TSubclassOf<ULocalPlayer> LocalClass =
				GEngine && GEngine->LocalPlayerClass ? GEngine->LocalPlayerClass : TSubclassOf<ULocalPlayer>(ULocalPlayer::StaticClass());
			Local = NewObject<ULocalPlayer>(GEngine, LocalClass);
			if (!Local || Instance->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0)) == INDEX_NONE)
			{
				Why = TEXT("AddLocalPlayer did not add the local player");
				Local = nullptr;
				return;
			}
			// `SetPlayer` runs `InitInputSystem`, which makes the player input and calls `SetupInputComponent`.
			Controller->SetPlayer(Local);
			Subsystem = Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
			if (Subsystem)
			{
				// THE GAME'S OWN MAPPING CONTEXT, `DefaultMappingContext` in `game/Config/DefaultGame.ini`. Added here only
				// if `SetupInputComponent` did not add it: a controller spawned with no local player sets up its input
				// then, when there was no subsystem to add it to.
				UInputMappingContext* Context = LoadObject<UInputMappingContext>(
					nullptr, TEXT("/Game/Input/IMC_KeyboardMovement.IMC_KeyboardMovement"));
				bContextAddedBySetup = Context && Subsystem->HasMappingContext(Context);
				FModifyContextOptions Now;
				Now.bForceImmediately = true; // At once, so it is in force before the first press.
				if (Context && !bContextAddedBySetup)
				{
					Subsystem->AddMappingContext(Context, /*Priority=*/0, Now);
				}
				bMapped = Context && Subsystem->HasMappingContext(Context);
				Subsystem->RequestRebuildControlMappings(Now);
			}
			bEnhancedPlayerInput = Cast<UEnhancedPlayerInput>(Controller->PlayerInput) != nullptr;
		}

		~FLocalInput()
		{
			if (Instance && Local)
			{
				Instance->RemoveLocalPlayer(Local);
			}
		}

		FLocalInput(const FLocalInput&) = delete;
		FLocalInput& operator=(const FLocalInput&) = delete;

		bool IsUsable() const { return Local && Subsystem && bEnhancedPlayerInput && bMapped; }

		static const TCHAR* YesNo(bool bValue) { return bValue ? TEXT("yes") : TEXT("no"); }

		FString Describe() const
		{
			return FString::Printf(TEXT("local player %s, Enhanced Input subsystem %s, Enhanced player input %s, the "
										"game's mapping context in force %s (added by SetupInputComponent %s)%s%s"),
								   YesNo(Local != nullptr), YesNo(Subsystem != nullptr),
								   YesNo(bEnhancedPlayerInput), YesNo(bMapped), YesNo(bContextAddedBySetup),
								   Why.IsEmpty() ? TEXT("") : TEXT("; "), *Why);
		}

		UGameInstance* Instance = nullptr;
		ULocalPlayer* Local = nullptr;
		UEnhancedInputLocalPlayerSubsystem* Subsystem = nullptr;
		bool bEnhancedPlayerInput = false;
		bool bMapped = false;
		bool bContextAddedBySetup = false;
		FString Why;
	};
}

#endif // WITH_AUTOMATION_TESTS
