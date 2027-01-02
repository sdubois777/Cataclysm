// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmPlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Player/CataclysmPlayerState.h"
// For `EmpireRunFor`, which `ToggleEmpireMap` asks to start a run when there is none.
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameUserSettings.h"
#include "Interface/CataclysmHudScale.h"
#include "Interface/CataclysmHUD.h"
#include "Interface/CataclysmCharacterCreationWidget.h"
#include "Interface/CataclysmCharacterSheetWidget.h"
#include "Interface/CataclysmCityScreenWidget.h"
#include "Interface/CataclysmChoicePanelWidget.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "Dungeon/CataclysmPlacedThingRoom.h"
#include "Interface/CataclysmEmpireMapWidget.h"
#include "Interface/CataclysmEmpireTreeWidget.h"
#include "Interface/CataclysmForgeWidget.h"
#include "Interface/CataclysmInventoryScreen.h"
#include "Interface/CataclysmInventoryWidget.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
#include "Interface/CataclysmPauseScreenWidget.h"
#include "Interface/CataclysmSkillAssignmentWidget.h"
#include "Interface/CataclysmSkillBar.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Interface/CataclysmLootFilterWidget.h"
#include "Interface/CataclysmMerchantWidget.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmWearing.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmFreefall.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmReaperSoul.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "Dungeon/CataclysmGraveSoulShard.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmNeverLetsGo.h"
#include "AbilitySystem/CataclysmShoulderThrough.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSiegeWeaponCharacter.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Input/CataclysmInputComponent.h"
#include "Input/CataclysmInputConfig.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "EngineUtils.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "Navigation/PathFollowingComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Cataclysm.h"
#include "Interface/CataclysmFloorModifierPanel.h"
#include "Interface/CataclysmGroundItemHover.h"
#include "Character/CataclysmComparisonStandIn.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Player/CataclysmPressWatch.h"
#include "Framework/Application/SlateApplication.h"

ACataclysmPlayerController::ACataclysmPlayerController()
{
	// Click-to-move needs somewhere to walk the path it finds. Without this
	// component SimpleMoveToLocation creates one on demand, but creating it here
	// means it exists before the first click rather than during it.
	CreateDefaultSubobject<UPathFollowingComponent>(TEXT("PathFollowingComponent"));

	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void ACataclysmPlayerController::ShowFloorModifiers(
	const TArray<FName>& RowKeys, int32 FloorNumber,
	const TMap<FName, FString>& LiveCounts, const FString& ScoreLine)
{
	// WHAT THIS WAS TOLD, FIRST, for a test that cannot read the screen: a test world has no local player, so the
	// return below is taken there and the panel never made. The last call only. Issue #1841.
	LastFloorModifiersShown.RowKeys = RowKeys;
	LastFloorModifiersShown.FloorNumber = FloorNumber;
	LastFloorModifiersShown.LiveCounts = LiveCounts;
	LastFloorModifiersShown.ScoreLine = ScoreLine;
	++LastFloorModifiersShown.Calls;

	// NOTHING ON THE FLOOR, NOTHING ON THE SCREEN. Every floor walked in the
	// sandbox carries no modifiers, and a panel reading "0 dungeon modifiers" on
	// all of them would be noise over the game.
	// AND NO SCORE TO SHOW: an empire dungeon's floor always has its Dungeon Score (issue #2824), so its panel shows
	// on every floor; a sandbox floor has none.
	if (RowKeys.IsEmpty() && ScoreLine.IsEmpty())
	{
		if (FloorModifierPanel && FloorModifierPanel->IsInViewport())
		{
			FloorModifierPanel->RemoveFromParent();
		}
		return;
	}

	// ONLY THE MACHINE THE PLAYER IS SITTING AT HAS A SCREEN TO DRAW ON.
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (!FloorModifierPanel)
	{
		const TSubclassOf<UCataclysmFloorModifierPanel> Class =
			FloorModifierPanelClass.LoadSynchronous();
		if (!Class)
		{
			// ONCE, AND IT SAYS WHAT TO RUN, for the reason every screen's soft
			// class is resolved on demand: the asset is generated, and a checkout
			// that has not run the generator does not have it.
			static bool bSaidSo = false;
			if (!bSaidSo)
			{
				bSaidSo = true;
				UE_LOG(LogCataclysm, Warning,
					TEXT("The floor's dungeon modifiers cannot be shown: "
						 "WBP_FloorModifiers does not exist. Run "
						 "python tools/run_editor_python.py "
						 "tools/generate_interface_assets.py"));
			}
			return;
		}

		FloorModifierPanel = CreateWidget<UCataclysmFloorModifierPanel>(this, Class);
		if (!FloorModifierPanel)
		{
			return;
		}
	}

	FloorModifierPanel->SetFloorModifiers(RowKeys, FloorNumber, LiveCounts, ScoreLine);
	if (!FloorModifierPanel->IsInViewport())
	{
		FloorModifierPanel->AddToViewport();
	}
}

void ACataclysmPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// SET THE MODE RATHER THAN INHERIT ONE. Issue #1015. Before this, no code in
	// the project stated what input mode the game plays in: it ran in whatever
	// the engine defaults to, and the first screen to close replaced that with
	// something nothing had chosen. Setting it here means the mode a screen
	// restores IS the mode the game started in, because they are one function.
	ApplyPlayingInputMode();
	WatchThePresses();

	// THE PLAYER'S INTERFACE SIZE, from this machine's settings file, handed to the engine's interface scale before
	// anything is drawn. Only a local player has a screen to draw on. Owner, 2026-12-16; `UCataclysmGameUserSettings`.
	// NOT WHILE AUTOMATION TESTS RUN: see `ShouldApplySavedInterfaceSize`.
	if (ShouldApplySavedInterfaceSize(IsLocalController(), GIsAutomationTesting && !bTreatTestsAsTheGameForTest))
	{
		ApplySavedInterfaceSize();
	}
}

bool ACataclysmPlayerController::bTreatTestsAsTheGameForTest = false;

void ACataclysmPlayerController::SetPlayer(UPlayer* InPlayer)
{
	Super::SetPlayer(InPlayer);
	WatchThePresses();

	// THE SECOND ROUTE TO THE SAVED SIZE: see the declaration.
	if (ShouldApplySavedInterfaceSize(Cast<ULocalPlayer>(InPlayer) != nullptr,
									  GIsAutomationTesting && !bTreatTestsAsTheGameForTest))
	{
		ApplySavedInterfaceSize();
	}
}

void ACataclysmPlayerController::WatchThePresses()
{
	// FROM `BeginPlay` AND `SetPlayer`, whichever knows first that this is the player who sits here.
	if (!PressWatch && !GIsAutomationTesting && IsLocalPlayerController() && FSlateApplication::IsInitialized())
	{
		PressWatch = MakeShared<FCataclysmPressWatch>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(PressWatch);
		UE_LOG(LogCataclysm, Log, TEXT("PRESS WATCH: on")); // So that a log without a "PRESS NEVER ARRIVED" line says something.
	}
}

bool ACataclysmPlayerController::ShouldApplySavedInterfaceSize(const bool bLocal, const bool bAutomationTesting)
{
	return bLocal && !bAutomationTesting;
}

bool ACataclysmPlayerController::ApplySavedInterfaceSize()
{
	const UCataclysmGameUserSettings* Settings = UCataclysmGameUserSettings::Get();
	if (!Settings)
	{
		return false;
	}
	// ONCE PER CONTROLLER: already applied, by BeginPlay or an earlier SetPlayer.
	if (InterfaceScaleBeforePlay >= 0.0f)
	{
		return true;
	}
	InterfaceScaleBeforePlay = UCataclysmHudScale::PlayerScale();
	Settings->ApplyInterfaceSize();
	return true;
}

void ACataclysmPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// THE EDITOR'S SCALE PUT BACK, whatever the play session or the pause screen's row set: see
	// `InterfaceScaleBeforePlay`. The size the player chose is still in the settings file for the next session.
	if (GIsEditor && InterfaceScaleBeforePlay > 0.0f)
	{
		UCataclysmHudScale::SetPlayerScale(InterfaceScaleBeforePlay);
		InterfaceScaleBeforePlay = -1.0f;
	}
	if (PressWatch && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(PressWatch);
	}
	PressWatch.Reset();
	Super::EndPlay(EndPlayReason);
}

void ACataclysmPlayerController::ApplyPlayingInputModeTo(APlayerController& Controller, UUserWidget* MenuToFocus,
												   FString* OutAskedFor)
{
	// BOTH OPTIONS ARE LOAD-BEARING AND NEITHER IS TIDINESS.
	//
	// DoNotLock, because a cursor locked to the viewport cannot leave it, and
	// this is a windowed game a player alt-tabs out of.
	//
	// HideCursorDuringCapture(false), because holding the move button captures
	// the mouse, and a cursor hidden during that capture is a cursor
	// `UpdateCachedDestination` cannot trace under -- which is click-to-move
	// steering nowhere for as long as the button is held.
	FInputModeGameAndUI Mode = FInputModeGameAndUI()
								   .SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock)
								   .SetHideCursorDuringCapture(false);

	// AND A MENU FOCUSED, the character select screen's: the same mode, so its buttons take clicks as every other
	// screen's do. Only a menu in a world has a widget to focus; one a test built has none. Select-screen step 3a.
	if (MenuToFocus && MenuToFocus->GetWorld())
	{
		Mode.SetWidgetToFocus(MenuToFocus->TakeWidget());
	}
	Controller.SetInputMode(Mode);
	if (OutAskedFor)
	{
		*OutAskedFor = MenuToFocus ? TEXT("Menu") : TEXT("Playing");
	}
}

void ACataclysmPlayerController::ApplyPlayingInputMode()
{
	// THIS CONTROLLER'S, through the one function above.
	ApplyPlayingInputModeTo(*this);
	LastInputModeFrame = GFrameCounter; // Read by `FCataclysmPressWatch`.
}

void ACataclysmPlayerController::FlushPressedKeys()
{
	LastFlushFrame = GFrameCounter; // Read by `FCataclysmPressWatch`.
	Super::FlushPressedKeys();
}

UCataclysmAbilitySystemComponent* ACataclysmPlayerController::GetCataclysmAbilitySystem() const
{
	const ACataclysmPlayerState* PS = GetPlayerState<ACataclysmPlayerState>();
	return PS ? PS->GetCataclysmAbilitySystemComponent() : nullptr;
}

void ACataclysmPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Input only exists on the machine the player is sitting at. On a server
	// simulating a remote client there is no local player and no subsystem.
	if (!IsLocalPlayerController())
	{
		return;
	}

	const UCataclysmInputConfig* Config = HoldTheInputConfig();
	if (!Config)
	{
		// Loudly, because the symptom otherwise is a character that does nothing
		// at all with no indication that the cause is a missing asset path.
		UE_LOG(LogCataclysm, Error,
			TEXT("No input config. Set InputConfig under [/Script/Cataclysm.CataclysmPlayerController] ")
			TEXT("in Config/DefaultGame.ini, and run tools/generate_input_assets.py if the asset is absent."));
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (UInputMappingContext* Context = DefaultMappingContext.LoadSynchronous())
		{
			Subsystem->AddMappingContext(Context, /*Priority=*/0);
		}
		else
		{
			UE_LOG(LogCataclysm, Error,
				TEXT("No input mapping context. No key is bound to anything."));
		}
	}

	UCataclysmInputComponent* Input = Cast<UCataclysmInputComponent>(InputComponent);
	if (!Input)
	{
		// DefaultInputComponentClass in Config/DefaultInput.ini decides this
		// class. If it is left at the engine default, every binding below is
		// skipped and no key does anything.
		UE_LOG(LogCataclysm, Error,
			TEXT("InputComponent is %s, not UCataclysmInputComponent. Check DefaultInputComponentClass ")
			TEXT("in Config/DefaultInput.ini."), *GetNameSafe(InputComponent));
		return;
	}

	// Fully qualified rather than pulled in with a using-directive. Unreal
	// declares a global template named Move in UnrealTemplate.h, so an unqualified
	// Move here is ambiguous and does not compile.
	namespace Names = CataclysmInputActionNames;

	Input->BindNativeAction(Config, Names::Move, ETriggerEvent::Triggered,
		this, &ACataclysmPlayerController::Input_Move);

	Input->BindNativeAction(Config, Names::MoveToCursor, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_MoveToCursorStarted);
	Input->BindNativeAction(Config, Names::MoveToCursor, ETriggerEvent::Triggered,
		this, &ACataclysmPlayerController::Input_MoveToCursorHeld);
	Input->BindNativeAction(Config, Names::MoveToCursor, ETriggerEvent::Completed,
		this, &ACataclysmPlayerController::Input_MoveToCursorReleased);
	// Canceled as well as Completed: a press interrupted by the mapping context
	// changing reports Canceled, and without this the follow timer is never
	// reset and the next click is misread as a long hold.
	Input->BindNativeAction(Config, Names::MoveToCursor, ETriggerEvent::Canceled,
		this, &ACataclysmPlayerController::Input_MoveToCursorReleased);

	Input->BindNativeAction(Config, Names::StandStill, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_StandStillStarted);
	Input->BindNativeAction(Config, Names::StandStill, ETriggerEvent::Completed,
		this, &ACataclysmPlayerController::Input_StandStillReleased);

	// Alt held shows the drops the loot filter hides; let go, it stops. Canceled as well as Completed, as for
	// MoveToCursor above: a release lost to a change of mapping context must not leave hidden drops shown. Issue
	// #2846, slice LF1, the owner's ruling O3.
	Input->BindNativeAction(Config, Names::RevealDrops, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_RevealDropsStarted);
	Input->BindNativeAction(Config, Names::RevealDrops, ETriggerEvent::Completed,
		this, &ACataclysmPlayerController::Input_RevealDropsReleased);
	Input->BindNativeAction(Config, Names::RevealDrops, ETriggerEvent::Canceled,
		this, &ACataclysmPlayerController::Input_RevealDropsReleased);

	Input->BindNativeAction(Config, Names::Zoom, ETriggerEvent::Triggered,
		this, &ACataclysmPlayerController::Input_Zoom);

	// Started rather than Completed, so the screen opens as the key goes down
	// the way a screen does everywhere else, rather than when it comes back up.
	Input->BindNativeAction(Config, Names::ToggleInventory, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_ToggleInventory);

	// The character sheet on C, ruled by the project owner on 2026-11-19. C
	// opened the character creator until then; the creator has no key now.
	// Issue #2770.
	Input->BindNativeAction(Config, Names::ToggleCharacterSheet,
		ETriggerEvent::Started, this,
		&ACataclysmPlayerController::Input_ToggleCharacterSheet);

	Input->BindNativeAction(Config, Names::TogglePassiveTree,
		ETriggerEvent::Started, this,
		&ACataclysmPlayerController::Input_TogglePassiveTree);

	// The skill-choice screen, on K. Issue #837 layer 4, ruled Q1.
	Input->BindNativeAction(Config, Names::ToggleSkillAssignment,
		ETriggerEvent::Started, this,
		&ACataclysmPlayerController::Input_ToggleSkillAssignment);

	// The loot filter screen on L. Issue #2846, slice LF2. Started, as every screen's key is.
	Input->BindNativeAction(Config, Names::ToggleLootFilter,
		ETriggerEvent::Started, this,
		&ACataclysmPlayerController::Input_ToggleLootFilterScreen);

	// The empire overview on M, ruled by the coordinating session on
	// 2026-11-03. Started, as every screen's key is. Issue #2733 slice 3.
	Input->BindNativeAction(Config, Names::ToggleEmpireMap,
		ETriggerEvent::Started, this,
		&ACataclysmPlayerController::Input_ToggleEmpireMap);

	// The floor map on Tab. Issue #2805, accepted 2026-11-21. Started, as every
	// screen's key is.
	Input->BindNativeAction(Config, Names::ToggleFloorMap,
		ETriggerEvent::Started, this,
		&ACataclysmPlayerController::Input_ToggleFloorMap);

	// Started, so a potion is drunk as the key goes down. Issue #806.
	Input->BindNativeAction(Config, Names::DrinkPotion1, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_DrinkPotion1);
	Input->BindNativeAction(Config, Names::DrinkPotion2, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_DrinkPotion2);
	Input->BindNativeAction(Config, Names::DrinkPotion3, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_DrinkPotion3);
	Input->BindNativeAction(Config, Names::DrinkPotion4, ETriggerEvent::Started,
		this, &ACataclysmPlayerController::Input_DrinkPotion4);

	TArray<uint32> BindHandles;
	Input->BindAbilityActions(Config, this,
		&ACataclysmPlayerController::Input_AbilitySlotPressed,
		&ACataclysmPlayerController::Input_AbilitySlotReleased,
		BindHandles);
}

void ACataclysmPlayerController::OnUnPossess()
{
	// The pawn is going away while keys may still be held. Anything waiting on a
	// release has to be told now, because no release event will arrive.
	if (UCataclysmAbilitySystemComponent* ASC = GetCataclysmAbilitySystem())
	{
		ASC->ClearAbilityInput();
		// AND A KEY HELD NOW IS NEVER RELEASED TO IT, so its next refused press would otherwise say nothing.
		ASC->ForgetHeldSlotKeys();
		// AND A PRESS SAVED WHILE ANOTHER SKILL WAS IN USE, which no later frame of this controller would try.
		ASC->ForgetTheSavedPress();
	}
	// AND THE LEFT BUTTON'S ATTACK, or the next pawn would start with it. Before the pawn goes, which it is let go of on.
	EndTheHeldAttack();

	Super::OnUnPossess();
}

bool ACataclysmPlayerController::IsPawnStunned() const
{
	// KNOCKED DOWN AS WELL AS STUNNED, which is what `CannotAct` answers. Section
	// VI of the design document puts the two in one row of its table of hard
	// stops, so everything this gates -- movement, item pickup and skill input --
	// is refused for both.
	//
	// THE FUNCTION KEEPS ITS NAME, because a stun is still the only thing in the
	// game that reaches a PLAYER: all three rows that knock down are player
	// skills aimed at enemies. Renaming it would rename it in the header, its
	// callers in this file and every log line, to describe a case nothing can
	// currently produce. NO TEST CALLS IT: this said "both tests that call it",
	// and none did when that was corrected (issue #1627, 2026-10-27).
	//
	// THE SKILL ASKS THE SAME, since #1627, in
	// `UCataclysmSkillTemplate::CanActivateAbility`, for every route; this check
	// stays, and drops a press before it is queued.
	//
	// AND FEARED, since fear exists. A feared player can neither attack, use a
	// skill nor choose where to walk; `PostProcessInput` walks them away from
	// the source instead. Everything this gates is what fear takes away.
	return UCataclysmSkillEffects::CannotAct(GetPawn())
		|| UCataclysmFear::IsFeared(GetPawn());
}

bool ACataclysmPlayerController::IsPawnPinned() const
{
	return UCataclysmSkillEffects::IsPinned(GetPawn());
}

bool ACataclysmPlayerController::PawnCannotWalk() const
{
	// WHAT EVERY MOVEMENT GATE ASKS, AND NO ABILITY GATE DOES. A hard stop
	// refuses everything; a pin refuses travel and leaves casting, swinging and
	// picking up alone. Four movement sites and one ability site read these two
	// questions, and getting one of the five wrong is the mistake this pair of
	// functions exists to make visible: a movement site asking `IsPawnStunned`
	// lets a pinned player walk, and an ability site asking this one takes a
	// pinned player's skills away.
	//
	// AND A THIRD REASON JOINED THEM ON 2026-09-02: the player's own skill may be
	// walking them. The Greatsword's Inexorable is "an advance that cannot be
	// turned aside ... unable to change direction or stop", so while it runs the
	// character's own movement input is refused and the skill's step timer is the
	// only thing moving it.
	//
	// AND A FOURTH ON THE SAME DAY, WHICH IS THE OPPOSITE CASE: the player's own
	// skill may be holding them still. The Greatsword's Backswing is "you cannot
	// move while holding" and its The Whole Weight "you cannot move, act or be
	// healed", so while either is drawn back the character stands where it is.
	// Issue #1141. UNLESS A ROW LETS IT WALK, which `HoldStopsWalking` asks:
	// Backswing's skill enchantment, "You can walk at 30% speed while holding
	// Backswing" (DEM-GS-H-2, 2026-12-21).
	//
	// THE THIRD AND THE FOURTH BELONG TOGETHER, though one is a skill moving the
	// player and the other a skill rooting them. Both are things the player
	// chose, both refuse a step, and both are read from the running abilities
	// rather than from a flag somebody has to remember to clear.
	//
	// IT BELONGS HERE AND NOT IN `IsPawnStunned`, though all four refuse a step.
	// A stun and a pin are done TO the player and these two are things the player
	// chose; more practically, the ability gate reads `IsPawnStunned`, so putting
	// them there would take the player's other skills away during their own
	// advance.
	//
	// AND A FIFTH ON 2026-10-08, WHICH IS A ROW AND NOT A SKILL: a worn row may
	// forbid the step. "You cannot move while channeling any skill" is an
	// enchantment's row on the flag stat `cannot_walk`, held only while a
	// channelled skill of the player's own is running, and
	// `UCataclysmSkillEffects::CannotWalkByARow` is what asks for it. So it is
	// something a worn item does to the player during a thing the player chose:
	// the skill is theirs, the standing still is the item's.
	//
	// NO SPEED IS MOVED FOR IT. A walking speed taken to nothing was the other
	// way to write that sentence, and
	// `ACataclysmPlayerCharacter::ApplyMovementSpeed` refuses a speed of nought
	// on purpose. The row is granted where every worn row is, by the equipment
	// refresh, and carries its own condition; nothing here knows what a channel
	// is.
	//
	// HERE AND NOT IN `IsPawnStunned`, for the reason the third and fourth are:
	// the ability gate reads that one, and a player forbidden to walk by this
	// row must still be able to act. A movement SKILL is refused by a second
	// row, on the skill lock.
	//
	// **THIS HAS NO AUTOMATION COVERAGE AND CANNOT HAVE ANY.** The automation
	// tests run with no player controller at all, so nothing they do reaches this
	// function. Every other part of the advance and of the hold -- the walk, what
	// it strikes, how far it counts, the immunity it grants, what a held swing
	// lands for and what breaks it -- is covered by tests; whether the player can
	// still take a step has to be judged by pressing a key. The fifth is the
	// same: what `CannotWalkByARow` answers under the row is tested, and that
	// the step is then refused is not.
	//
	// AND A SIXTH ON 2026-11-29, BESIDE THE FOURTH AND FOR ITS REASON: a cast
	// the player is channelling. The War Warhammer's Worldbreaker, "Channel for
	// 1.5 seconds then bring your hammer down ... at a target location up to 8
	// meters away", is a delayed cast at a marked point whose row states
	// `HoldsDuringDelay=1` (the War weapon skills' slice WS4d, issue #2972), and
	// while it waits out its delay the caster stands where it is, as a held
	// swing's does. NOT IN `IsPawnStunned`, so no other skill is refused. The
	// same coverage as the fifth: what `IsHoldingACast` answers is tested; that
	// the step is then refused is judged by pressing a key.
	//
	// AND A SEVENTH ON 2026-12-13: a character sunk by a held leap, Barrow Leap's skill enchantment (DTH-GS-M-4, Q16),
	// "sink into the barrow where you stand". The same coverage again: what `IsSinking` answers is tested.
	return IsPawnStunned() || IsPawnPinned()
		|| UCataclysmMovementSkill::IsBeingWalkedByASkill(GetPawn())
		|| UCataclysmMovementSkill::IsSinking(GetPawn())
		|| UCataclysmMovementSkill::IsInTheAir(GetPawn())
		|| UCataclysmMovementSkill::IsLeapingOn(GetPawn())
		|| UCataclysmStrikeSkill::HoldStopsWalking(GetPawn())
		|| UCataclysmProjectileSkill::IsHoldingACast(GetPawn())
		|| UCataclysmSkillEffects::CannotWalkByARow(GetPawn());
}

void ACataclysmPlayerController::PostProcessInput(const float DeltaTime, const bool bGamePaused)
{
	// WHILE THE GAME IS PAUSED THE PLAYER'S FRAME TOUCHES NOTHING IN THE WORLD. The project owner, 2026-11-24:
	// "Offline and online, pause is a must". A player controller ticks when the world is paused, so that input reaches
	// it (`APlayerController::TickActor` runs `TickPlayerInput` on a pause frame), and this function is part of that
	// tick. Everything below it acts on the world: the sweep takes materials and souls, a pending attack swings, a
	// pending pick-up is taken, Shoulder Through pushes, fear walks the pawn. So a paused frame only lets go of held
	// skill keys, so that none fires on the far side of the pause, and takes the ground hover's tooltip down, since the
	// cursor is over the pause screen. `Cataclysm.Pause.APausedFrameTakesNoMaterialAndAnUnpausedOneDoes` holds it.
	const bool bThePlayersFrameActs = !bGamePaused;
	if (!bThePlayersFrameActs)
	{
		++PausedInputFramesCount; // Read by tests: `PausedInputFramesSeen`.
		// THE PAUSE SET TO WHAT IS WANTED, HERE BECAUSE THE ENGINE DOES NOT RUN `PlayerTick` ON A PAUSED FRAME. A screen's own
		// Close button (the forge's, the merchant's, the empire tree's) only takes the screen away, so until 2026-12-21 a
		// dungeon stayed paused after it with no screen open. This frame is still a paused one; the game runs from the next.
		ApplyThePause();
		if (UCataclysmAbilitySystemComponent* PausedAbilities = GetCataclysmAbilitySystem())
		{
			PausedAbilities->ClearAbilityInput();
		}
		// AND OF AN ATTACK THE LEFT BUTTON HOLDS, as of the skill keys above. `Input_MoveToCursorReleased` has already ended
		// it if the engine reported the button's action completed, which it does on the first paused frame.
		EndTheHeldAttack();
		bSteeredByAKeyThisFrame = false;
		RefreshGroundItemHover();
		Super::PostProcessInput(DeltaTime, bGamePaused);
		return;
	}

	// A STUN HAS TO CANCEL MOVEMENT ALREADY UNDER WAY, NOT ONLY REFUSE NEW
	// MOVEMENT. A click-to-move order hands the pawn to the path following
	// component, which keeps walking the route with no further input, so a
	// player stunned mid-walk would stroll through the whole stun. This is the
	// same reason Input_StandStillStarted calls StopMovement rather than only
	// suppressing the handlers.
	//
	// HERE RATHER THAN IN THE HANDLERS because this runs every frame and the
	// handlers only run when a key is down. A stun that lands while nothing is
	// pressed still has to stop the pawn.
	const bool bStunned = IsPawnStunned();

	// A PIN STOPS THE WALK AND NOTHING ELSE, and that is the whole difference
	// between the two. A pinned character still casts, still swings and still
	// picks up what is already at its feet; it cannot travel. So this joins the
	// movement half below and is deliberately absent from the ability half.
	//
	// NOTHING APPLIES A PIN TO THE PLAYER TODAY. All four rows that pin are
	// player skills aimed at enemies. It is wired here because the tag is applied
	// by a function that takes "a target" rather than "an enemy", the same way
	// `UCataclysmSkillEffects::ApplyKnockback` was written for both directions,
	// and because a pin that silently did nothing to the player would be found
	// the day an enemy ability first states one.
	if (PawnCannotWalk())
	{
		StopMovement();

		// A STUN ABANDONS THE ITEM TOO. The walk toward it has just been
		// cancelled, so continuing to wait for an arrival that will never come
		// would take the item the moment the player next wandered near it.
		PendingPickup = nullptr;
	}

	// A FEARED PLAYER IS WALKED AWAY FROM THE SOURCE, every frame, after the
	// stop above has cancelled any walk of their own. `FleeDirectionFor` is zero
	// for anyone not fleeing. A wall stops the walk, which is a cornered player
	// standing still. NO AUTOMATION COVERAGE, for the reason `PawnCannotWalk`
	// gives: no test has a player controller.
	if (APawn* Feared = GetPawn())
	{
		const FVector Away = UCataclysmFear::FleeDirectionFor(Feared);
		if (!Away.IsNearlyZero() && UCataclysmFear::IsFeared(Feared))
		{
			Feared->AddMovementInput(Away, 1.0f, /*bForce=*/true);
		}
	}

	// A CHARGE TELLS THE MOVEMENT COMPONENT WHICH WAY IT IS GOING, AND IT HAS TO
	// DO THAT SEPARATELY FROM MOVING. The Greatsword's Inexorable is carried by a
	// root motion source, which writes the character's velocity directly and
	// never writes its acceleration. Two things read the acceleration rather
	// than the velocity, and both were wrong without this:
	//
	// - `ABP_Unarmed`, the animation Blueprint, sets `ShouldMove` from
	//   `GroundSpeed > 0.01 AND GetCurrentAcceleration != 0`. Read out of that
	//   asset's own event graph on 2026-09-02. So a charging character played
	//   its idle animation while travelling, which the project owner reported as
	//   sliding.
	// - `bOrientRotationToMovement` turns the character toward its acceleration,
	//   so a charge could otherwise carry it sideways.
	//
	// A CLICKED WALK HAD THE FIRST OF THOSE FAULTS AND IS FIXED ELSEWHERE, issue
	// #1174: the player's movement component follows a path by acceleration, set
	// in `ACataclysmPlayerCharacter`'s constructor. (It never had the second: with
	// no acceleration the movement component turns toward the path's requested
	// velocity, which a root motion source does not leave.) The two cannot add
	// together, because `PawnCannotWalk` stops any path while a charge runs.
	//
	// AFTER `StopMovement` AND NOT BEFORE. That call ends with
	// `StopMovementImmediately`, which zeroes both velocity and acceleration, so
	// input added before it would be thrown away in the same frame.
	//
	// IT CHANGES NOTHING ABOUT WHERE THE CHARACTER GOES. The root motion source
	// is in `Override` mode, so it replaces whatever velocity this input would
	// have produced. This is the skill saying which way it is going, not a second
	// thing pushing.
	//
	// **STILL NO AUTOMATION COVERAGE, FOR THE REASON `PawnCannotWalk` GIVES.**
	// The automation tests run with no player controller, so nothing they do
	// reaches this function. What IS covered is that the skill can be asked its
	// direction, in `Cataclysm.Skills.AChargeSaysWhichWayItIsCarryingTheCharacter`;
	// that the answer arrives
	// here has to be judged by pressing a key.
	if (APawn* ControlledPawn = GetPawn())
	{
		const FVector Carried =
			UCataclysmMovementSkill::AdvanceDirectionFor(ControlledPawn);
		if (!Carried.IsNearlyZero())
		{
			ControlledPawn->AddMovementInput(Carried, 1.0f, /*bForce=*/false);
		}

		// SHOULDER THROUGH ASKS ABOUT ORDINARY WALKING ONLY: not while a
		// movement skill carries the character, and not while it walks to an
		// enemy it clicked, which is an attack order. The acceleration and not
		// the velocity, because pressing into an enemy's capsule covers no
		// ground. Ruled 2026-09-25. Like the charge above, no automation test
		// reaches this line; the library's `Step` is what they drive.
		//
		// A CLICKED WALK COUNTS SINCE ISSUE #1174. Path following used to set
		// the velocity and leave the acceleration at zero, so this never fired on
		// a click; the player's movement component now follows a path by
		// acceleration (`ACataclysmPlayerCharacter`'s constructor), which is
		// ordinary walking as the ruling means it. The walk to a clicked enemy is
		// still excluded, by `PendingAttack` above.
		const ACharacter* Walker = Cast<ACharacter>(ControlledPawn);
		if (Carried.IsNearlyZero() && !PendingAttack.IsValid() && Walker
			&& Walker->GetCharacterMovement())
		{
			UCataclysmShoulderThrough::Step(
				ControlledPawn, Walker->GetCharacterMovement()->GetCurrentAcceleration());
		}

		// AND NEVER LETS GO DRAGS WHAT CARRIES THE CHARACTER'S CRIPPLE, on every walk, the one to a clicked enemy included:
		// the sentence says "when you walk away". The velocity is what the last move covered. 2026-12-22.
		if (Walker && Walker->GetCharacterMovement())
		{
			UCataclysmNeverLetsGo::Step(ControlledPawn, Walker->GetCharacterMovement()->Velocity, DeltaTime);
		}

		// AND THRONGED HOLDS THE ULTIMATE'S COOLDOWN STILL ON EVERY FRAME, beside its call in the regeneration step, so the
		// tenths the skill bar shows do not move to and fro. 2026-12-22.
		if (UCataclysmAbilitySystemComponent* Holder =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(ControlledPawn)))
		{
			Holder->StepUltimateCooldown();
		}
	}

	// A MENU SCREEN THAT OPENS AND THE PLAYER'S DEATH END A HELD ATTACK AS A PAUSE DOES. Issue #2949. BEFORE
	// `UpdatePendingAttack`, so the frame the screen opens on starts no swing. ONLY THE FRAME IT OPENS ON: outside a dungeon
	// a screen pauses nothing, and a click on an enemy beside an open one is still an order to walk there and strike.
	const bool bMenuScreenIsOpen = IsAMenuScreenOpen();
	if ((bMenuScreenIsOpen && !bMenuScreenWasOpen) || UCataclysmSkillEffects::IsDead(GetPawn()))
	{
		EndTheHeldAttack();
	}
	bMenuScreenWasOpen = bMenuScreenIsOpen;

	UpdatePendingPickup();
	UpdatePendingObject();
	UpdatePendingAttack();
	CollectMaterialsNearby();
	// AND EVERY SOUL OF THIS PAWN'S WITHIN REACH, BESIDE THE MATERIALS AND EVERY FRAME: Reaper's Embrace's six-piece,
	// ruled 2026-10-18 (R4). No automation test reaches this line, for the reason above; the tests call the same
	// function with the pawn.
	ACataclysmReaperSoul::TakeSoulsNear(GetPawn());
	// AND EVERY SOUL SHARD THE DEATH BOSS KNOCKED OUT, lying or flying within 1.5 m: the proposal's row 5, slice 3b. The
	// tests call the same function with the pawn.
	ACataclysmGraveSoulShard::TakeShardsNear(GetPawn());
	// AND THE PAWN'S OWN WEAPON, LYING WITHIN 1.5 M TO BE FETCHED: Cleaving Blow's thrown axe, WAR-AXE-H-7, accepted
	// 2026-12-13, "until you walk over it you fight unarmed". The tests call the same function with the pawn.
	ACataclysmPlantedWeapon::FetchNear(GetPawn());

	// CLEARED AFTER EVERYTHING THAT READS IT, AND EVERY FRAME. `Input_Move` sets
	// it while a movement key is down and this is the only place it is unset, so
	// a frame with no key press reads false without anything having to remember
	// to clear it.
	//
	// THIS FUNCTION IS `PostProcessInput`, WHICH IS WHY THE ORDERING WORKS: the
	// engine runs it after the frame's input has been processed, so `Input_Move`
	// has already had its say and the flag describes this frame rather than the
	// last one. Nothing above returns early but the paused frame, which clears it
	// too, so it is never left set.
	bSteeredByAKeyThisFrame = false;

	// A DEAD PLAYER'S KEYS START NOTHING. Issue #3216: the owner's packaged game started Emberpierce 50 ms after the
	// player died, and its blow killed a creature. The skill keys are bound on this controller, and the character's
	// death turns off only the character's own input (`ACataclysmPlayerCharacter::HandleDeath`), so a press -- a new
	// one or a key held through the death -- still reached `TryActivateAbility`. Dropped as a stun drops it, below.
	// ONLY A PRESS. A blow already waiting for its swing when the player died is not touched, by the owner's answer
	// to #1549; nor is a copy or a gadget's cast, which do not come through the keys.
	const bool bDead = UCataclysmSkillEffects::IsDead(GetPawn());

	if (UCataclysmAbilitySystemComponent* ASC = GetCataclysmAbilitySystem())
	{
		if (bStunned || bDead)
		{
			// A key held across a stun must not activate on the far side of the
			// stun -- the design's stun means the target cannot act at all, so a
			// skill fired the instant it ends was not the player reacting. A key
			// held across a pause is let go of the same way, by the paused frame
			// at the top of this function. This said "menus and the empire
			// layer's day clock both pause the world" until 2026-11-24, when
			// nothing in the game paused it: the pause screen is the first.
			ASC->ClearAbilityInput();
		}
		else
		{
			ASC->ProcessAbilityInput();
		}
	}

	// THE BAG'S TOOLTIP FOR AN ITEM ON THE GROUND, beside the cursor. Issue #2807.
	RefreshGroundItemHover();

	// WHAT THE PLAYER CAN SEE OF THE FLOOR, for the map Tab shows. Issue #2805.
	RefreshFloorMapSeen();

	Super::PostProcessInput(DeltaTime, bGamePaused);
}

void ACataclysmPlayerController::Input_ToggleFloorMap()
{
	ToggleFloorMap();
}

void ACataclysmPlayerController::ToggleFloorMap()
{
	bFloorMapShown = !bFloorMapShown;
	const ACataclysmDungeonGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
	if (bFloorMapShown && (!Mode || !Mode->CurrentFloor || !Mode->CurrentFloor->IsBuilt()))
	{
		UE_LOG(LogCataclysm, Log,
			TEXT("The floor map is shown and there is no dungeon floor here, so it draws nothing until there is one."));
	}
}

bool ACataclysmPlayerController::IsAFullScreenOpen() const
{
	const UUserWidget* Screens[] = {InventoryScreen, CharacterCreationScreen, PassiveTreeScreen, EmpireTreeScreen,
									ForgeScreen, EmpireMapScreen, CharacterSheetScreen, SkillAssignmentScreen, CityScreen,
									LootFilterScreen, MerchantScreen};
	for (const UUserWidget* Screen : Screens)
	{
		if (Screen && Screen->IsInViewport())
		{
			return true;
		}
	}
	return false;
}

bool ACataclysmPlayerController::IsInADungeon() const
{
	const UWorld* World = GetWorld();
	return World && World->GetAuthGameMode<ACataclysmDungeonGameMode>() != nullptr;
}

bool ACataclysmPlayerController::PauseIsWanted(const bool bThePauseScreenIsUp, const bool bAWalkIsHeld,
											   const bool bInsideADungeon, const bool bAMenuIsOpen)
{
	// THE OWNER, 2026-12-06: "any menu screen such as inventory/character screens should also pause the game when in a
	// dungeon." Issue #3204. Outside a dungeon nothing runs in real time (the empire's days pass only by what the
	// player does; `docs/DECISIONS.md`, 2026-11-24), so a screen there pauses nothing.
	const bool bAMenuScreenHoldsIt = bInsideADungeon && bAMenuIsOpen;
	return bThePauseScreenIsUp || bAWalkIsHeld || bAMenuScreenHoldsIt;
}

bool ACataclysmPlayerController::ApplyThePause()
{
	const bool bWanted = PauseIsWanted(bPauseScreenWanted, bHeldUntilFirstInput, IsInADungeon(), IsAMenuScreenOpen());
	if (bWanted != IsPaused())
	{
		// THE ENGINE'S OWN PAUSE, through the game mode (`AGameModeBase::SetPause`). A client has none and is refused.
		SetPause(bWanted);
	}
	return IsPaused();
}

bool ACataclysmPlayerController::AutomaticUseIsAllowed(const bool bInADungeon, const bool bPaused,
													  const bool bAFullScreenIsOpen, const bool bDead,
													  const bool bStunned)
{
	return bInADungeon && !bPaused && !bAFullScreenIsOpen && !bDead && !bStunned;
}

int32 ACataclysmPlayerController::UseWhatUsesItselfWhenReady(const bool bAllowed)
{
	// LET GO OF WHAT THE LAST CALL PRESSED, first and whatever else holds, so no skill is left held down.
	for (const FGameplayTag& Pressed : SlotsPressedByThemselves)
	{
		Input_AbilitySlotReleased(Pressed);
	}
	SlotsPressedByThemselves.Reset();

	UCataclysmAbilitySystemComponent* Abilities = GetCataclysmAbilitySystem();
	int32 Pressed = 0;

	// AN ULTIMATE THAT STOPPED A LETHAL HIT IS USED NOW, `bAllowed` or not: a stun does not stop it. Its start is made here
	// and not left to the frame's input step, where a held basic attack would begin first and keep it waiting.
	if (Abilities && Abilities->UltimateOwedForALethalHit() != ECataclysmAbilitySlot::None)
	{
		const ECataclysmAbilitySlot Owed = Abilities->UltimateOwedForALethalHit();
		FVector Aim;
		if (Abilities->UseTheUltimateOwed(AimPointUnderCursor(Aim) ? &Aim : nullptr))
		{
			// NOTHING TO LET GO OF ON A TRAP'S OR A GADGET'S KEY; letting go would place another while the player holds it.
			if (!Abilities->SlotIsASkillTrap(Owed) && !Abilities->SlotIsASkillGadget(Owed))
			{
				SlotsPressedByThemselves.Add(CataclysmAbilitySlots::Tag(Owed));
			}
			++Pressed;
		}
	}
	if (!bAllowed || !Abilities)
	{
		return Pressed;
	}
	for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::Movement, ECataclysmAbilitySlot::Ultimate})
	{
		if (!Abilities->HoldsTheSlotThatUsesItself(Slot) || !Abilities->IsReadyToUse(Slot))
		{
			continue;
		}
		const FGameplayTag SlotTag = CataclysmAbilitySlots::Tag(Slot);
		if (!SlotTag.IsValid())
		{
			continue;
		}
		Input_AbilitySlotPressed(SlotTag);
		SlotsPressedByThemselves.Add(SlotTag);
		++Pressed;
	}
	return Pressed;
}

void ACataclysmPlayerController::PlayerTick(const float DeltaTime)
{
	// FIRST, so the frame's input is read with the pause as it now stands: a screen opened last frame pauses this one. A
	// paused frame does not come here: `PostProcessInput` makes the same call there.
	ApplyThePause();
	// BEFORE THE ENGINE'S TICK, whose input step runs `ProcessAbilityInput`, so a press made here starts its skill this
	// frame, as a key's does.
	UseWhatUsesItselfWhenReady(AutomaticUseIsAllowed(IsInADungeon(), IsPaused(), IsAFullScreenOpen(),
													 UCataclysmSkillEffects::IsDead(GetPawn()), IsPawnStunned()));
	Super::PlayerTick(DeltaTime);
}

void ACataclysmPlayerController::Pause()
{
	// WHAT ESC DOES WITH NO SCREEN OPEN: the engine's version switched the engine's pause directly, which
	// `ApplyThePause` would undo on the next frame. Issue #3204.
	if (IsPauseScreenWanted())
	{
		ResumeTheGame();
		return;
	}
	PauseTheGame();
}

bool ACataclysmPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (Params.Event == IE_Pressed || Params.Event == IE_DoubleClick)
	{
		++PressesHandedInByKey.FindOrAdd(Params.Key); // Read by `FCataclysmPressWatch`.
	}

	// A RESUMED WALK WAITS FOR ONE PRESS, AND THAT PRESS DOES NOTHING ELSE. Issue #2970. Every event is taken while
	// held, so the press that lets the walk run does not also cast a skill into whatever stands beside the player, and
	// Esc does not also open the pause screen. That is a judgement; the ruling says only "until you press a button".
	if (bHeldUntilFirstInput)
	{
		if (PressEndsTheHold(Params.Key, Params.Event))
		{
			ReleaseTheHold();
		}
		return true;
	}

	// ESC IS THIS GAME'S, AND ONLY A PRESS ACTS. A release and a repeat are taken too, so Enhanced Input, which binds
	// nothing to Esc, never sees half of a press. The header says why Esc is read here and not bound as an action.
	if (Params.Key == EKeys::Escape)
	{
		if (Params.Event == IE_Pressed)
		{
			PressEscape();
		}
		return true;
	}

	// WHAT A MENU SCREEN NEEDS WHILE IT HOLDS THE PAUSE, read here because Enhanced Input fires no action while paused.
	// The header's `TakesAPausedScreenInput` says why. Nothing here acts while the pause screen is up over the screen.
	if (TakesAPausedScreenInput(IsPaused(), IsAMenuScreenOpen()))
	{
		const bool bPress = Params.Event == IE_Pressed && !IsPauseScreenWanted();

		// THE MOUSE BUTTONS. A press acts only where the running game's would: a left press on a skill box on the
		// heads-up bar opens the skill screen on that key, as `Input_MoveToCursorStarted` does, asked first for the
		// reason it gives; a press on the open inventory is the inventory's (`CursorIsOverInterface`, as
		// `Input_MoveToCursorStarted` and `Input_AbilitySlotPressed` ask), and so is a left press anywhere while a piece is on
		// the cursor, which drops it. A press anywhere else is taken and does nothing,
		// so a click on the world while paused moves nothing and attacks nothing.
		//
		// A RELEASE GOES ON TO THE ENGINE, which counts the keys that are down and starts nothing on one coming up. Until
		// 2026-12-21 it was taken here too: a button pressed before the screen opened and let go of over it stayed down for
		// the engine, which reported it as a new press when the screen closed, so the character attacked, or used the right
		// button's skill, by itself.
		if (Params.Key == EKeys::LeftMouseButton || Params.Key == EKeys::RightMouseButton)
		{
			if (Params.Event == IE_Released)
			{
				return Super::InputKey(Params);
			}
			if (bPress)
			{
				const bool bLeft = Params.Key == EKeys::LeftMouseButton;
				const ECataclysmAbilitySlot Box = bLeft ? SkillBoxUnderCursor() : ECataclysmAbilitySlot::None;
				if (Box != ECataclysmAbilitySlot::None)
				{
					OpenSkillAssignmentOn(Box);
				}
				else if (IsTheInventoryScreenOpen() && (CursorIsOverInterface() || (bLeft && HoldsAPieceOnTheCursor())))
				{
					if (bLeft)
					{
						PressOnTheInventoryScreen();
					}
					else
					{
						RightPressOnTheInventoryScreen();
					}
				}
			}
			return true;
		}

		// A SCREEN'S OWN KEY, which opens or closes it as it does with the game running. The pause is applied again at
		// once, so closing the last screen lets the game run in the same frame, as Esc does.
		if (bPress && PressAScreenToggleKey(Params.Key))
		{
			ApplyThePause();
			return true;
		}
	}
	return Super::InputKey(Params);
}

bool ACataclysmPlayerController::TakesAPausedScreenInput(const bool bPaused, const bool bMenuScreenOpen)
{
	return bPaused && bMenuScreenOpen;
}

bool ACataclysmPlayerController::PressAScreenToggleKey(const FKey& Key)
{
	// THE KEYS ASKED OF THE MAPPING CONTEXT IN FORCE, as `KeyForAbilitySlot` asks, never written here: the two
	// schemes and any rebinding decide them.
	const ULocalPlayer* Local = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Subsystem =
		Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	const UCataclysmInputConfig* Config = HeldInputConfig;
	if (!Subsystem || !Config)
	{
		return false;
	}

	namespace Names = CataclysmInputActionNames;
	using FToggle = void (ACataclysmPlayerController::*)();
	const TPair<FName, FToggle> Toggles[] = {
		{Names::ToggleInventory, &ACataclysmPlayerController::Input_ToggleInventory},
		{Names::ToggleCharacterSheet, &ACataclysmPlayerController::Input_ToggleCharacterSheet},
		{Names::TogglePassiveTree, &ACataclysmPlayerController::Input_TogglePassiveTree},
		{Names::ToggleSkillAssignment, &ACataclysmPlayerController::Input_ToggleSkillAssignment},
		{Names::ToggleLootFilter, &ACataclysmPlayerController::Input_ToggleLootFilterScreen},
		{Names::ToggleEmpireMap, &ACataclysmPlayerController::Input_ToggleEmpireMap},
	};
	for (const TPair<FName, FToggle>& Toggle : Toggles)
	{
		const UInputAction* Action = Config->FindNativeAction(Toggle.Key);
		if (Action && Subsystem->QueryKeysMappedToAction(Action).Contains(Key))
		{
			(this->*Toggle.Value)();
			return true;
		}
	}
	return false;
}

ECataclysmAbilitySlot ACataclysmPlayerController::SkillBoxUnderCursor() const
{
	if (SkillBoxUnderCursorForTest.IsSet())
	{
		return SkillBoxUnderCursorForTest.GetValue(); // `SetSkillBoxUnderCursorForTest`: a test world has no cursor.
	}
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	int32 ViewportX = 0;
	int32 ViewportY = 0;
	GetViewportSize(ViewportX, ViewportY);
	return GetMousePosition(MouseX, MouseY)
		? SkillBoxKeyAt(FVector2D(MouseX, MouseY), FVector2D(ViewportX, ViewportY))
		: ECataclysmAbilitySlot::None;
}

bool ACataclysmPlayerController::CountAScreenToggle(const FName& Action)
{
	++ScreenTogglesCount.FindOrAdd(Action);
	return bScreenTogglesOnlyCountedForTest;
}

bool ACataclysmPlayerController::IsTheInventoryScreenOpen() const
{
	return bInventoryOpenForTest || (InventoryScreen && InventoryScreen->IsInViewport());
}

ECataclysmEscape ACataclysmPlayerController::EscapeDoes(const bool bAScreenIsOpen, const bool bPauseScreenIsUp)
{
	// THE PAUSE SCREEN IS ON TOP OF EVERYTHING, so the game resumes even when a screen is open under it; that screen is
	// still open afterwards, and the next Esc closes it. THE PAUSE SCREEN, NOT THE ENGINE'S PAUSE: in a dungeon a menu
	// screen holds the pause too (issue #3204), and Esc there closes the screen.
	if (bPauseScreenIsUp)
	{
		return ECataclysmEscape::Resumed;
	}
	// ESC CLOSES WHAT IS OPEN FIRST, AND ONLY ESC WITH NOTHING OPEN PAUSES. The brief of 2026-11-24 for the owner's
	// "pause is a must"; nothing in the game read Esc at all until then.
	if (bAScreenIsOpen)
	{
		return ECataclysmEscape::ClosedScreens; // Esc's first job: what is open closes.
	}
	return ECataclysmEscape::Paused;
}

ECataclysmEscape ACataclysmPlayerController::PressEscape()
{
	switch (EscapeDoes(HasAScreenEscCloses(), IsPauseScreenWanted()))
	{
		case ECataclysmEscape::Resumed:
			ResumeTheGame();
			return ECataclysmEscape::Resumed;
		case ECataclysmEscape::ClosedScreens:
			CloseEveryScreenEscCloses();
			ApplyThePause(); // In a dungeon the screens held the pause; with them closed the game runs at once.
			return ECataclysmEscape::ClosedScreens;
		default:
			break;
	}
	return PauseTheGame() ? ECataclysmEscape::Paused : ECataclysmEscape::Refused;
}

bool ACataclysmPlayerController::PauseTheGame()
{
	// THE ENGINE'S OWN PAUSE, through the game mode, which holds the list of what is pausing it and sets the world's
	// pauser (`AGameModeBase::SetPause`). It refuses on a client, which has no game mode to ask; online play, which is
	// where that would matter, does not exist yet, and its rule is in the design document. ASKED THROUGH
	// `ApplyThePause`, the one place the game pauses or runs (issue #3204), with the pause screen wanted first.
	bPauseScreenWanted = true;
	if (!ApplyThePause())
	{
		bPauseScreenWanted = false;
		UE_LOG(LogCataclysm, Warning,
			   TEXT("The game could not be paused: there is no game mode here to ask, or it refused (a client cannot "
					"pause)."));
		return false;
	}

	// WANTED FIRST, AND THEN MADE: a test world has no local player and so no screen, and the record is what it reads.
	ShowPauseScreen();
	UE_LOG(LogCataclysm, Log, TEXT("The game is paused. Esc, or the pause screen's Resume, lets it run again."));
	return true;
}

bool ACataclysmPlayerController::HoldUntilFirstInput()
{
	// RECORDED FIRST, AND THEN ASKED FOR: the header says why.
	bHeldUntilFirstInput = true;

	// THE CAMERA PLACED BEFORE THE PAUSE, AND THIS IS WHY. The engine updates a player's camera only while the world is
	// not paused (`UWorld::Tick` calls `UpdateCameraManager` under `!bIsPaused`, UE 5.8 LevelTick.cpp about line 1845),
	// and a resume pauses before the level's first tick. So the camera manager had never worked out a view, and the
	// packaged game showed its default one for the whole hold: at ground level beside the character, looking along the
	// floor, until the first press let the world tick and the view snapped to the boom's. Measured by the coordinating
	// session in the package of 1dda47127, 2026-11-28. One update now takes the view from the character's top-down
	// camera, at the end of its boom; nothing moves while paused, so it stays right.
	//
	// THE PACKAGE OF e0a690c97 STILL SHOWED THE GROUND-LEVEL VIEW, so the view is logged before and after this update,
	// and again at the first frame the heads-up display draws during the hold (`LogTheHeldViewOnce`). The package of
	// a99c644ab logged this update putting the camera manager at the top-down camera, with its cache stamped at world
	// time 0, which the engine's `GetPlayerViewPoint` ignores; this controller's `GetPlayerViewPoint` says why it reads
	// the cache anyway while held. The lines stay, one each per resume.
	UE_LOG(LogCataclysm, Log, TEXT("Resume hold, before the camera update: %s"), *DescribeTheView());
	UpdateCameraManager(0.0f);
	UE_LOG(LogCataclysm, Log, TEXT("Resume hold, after the camera update: %s"), *DescribeTheView());
	bLoggedTheHeldView = false;

	const bool bPaused = ApplyThePause(); // The hold is recorded above, so the pause is wanted. Issue #3204.
	UE_LOG(LogCataclysm, Log, TEXT("%s"),
		   bPaused ? TEXT("The resumed walk is paused until the first key or button is pressed.")
				   : TEXT("The resumed walk could not be paused (there is no game mode here to ask); the line asking for "
						  "a key is up all the same, and the first press takes it down."));
	return bPaused;
}

void ACataclysmPlayerController::GetPlayerViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	// THE HEADER SAYS WHY: during the hold the cache is stamped at world time 0, which the engine reads as "never updated".
	if (bHeldUntilFirstInput && PlayerCameraManager)
	{
		PlayerCameraManager->GetCameraViewPoint(OutLocation, OutRotation);
		return;
	}
	Super::GetPlayerViewPoint(OutLocation, OutRotation);
}

FString ACataclysmPlayerController::DescribeTheView() const
{
	const AActor* Target = GetViewTarget();
	const APawn* Body = GetPawn();
	const UCameraComponent* TopDown = Body ? Body->FindComponentByClass<UCameraComponent>() : nullptr;
	const APlayerCameraManager* Manager = PlayerCameraManager;
	FVector ViewAt;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewAt, ViewRotation); // What the renderer is given.
	return FString::Printf(
		TEXT("view target %s (the pawn: %s); camera manager %s at %s rotation %s, its cache from game time %.3f; top-down "
			 "camera %s at %s (active %s); pawn at %s; local player %s, local controller %s, client-side camera updates "
			 "%s; world paused %s, game time %.3f; the player view point (what is drawn) at %s rotation %s"),
		Target ? *Target->GetName() : TEXT("none"), Body ? *Body->GetName() : TEXT("none"),
		Manager ? *Manager->GetName() : TEXT("none"),
		Manager ? *Manager->GetCameraLocation().ToCompactString() : TEXT("-"),
		Manager ? *Manager->GetCameraRotation().ToCompactString() : TEXT("-"),
		Manager ? Manager->GetCameraCacheTime() : -1.0f,
		TopDown ? *TopDown->GetName() : TEXT("none"), TopDown ? *TopDown->GetComponentLocation().ToCompactString() : TEXT("-"),
		TopDown && TopDown->IsActive() ? TEXT("yes") : TEXT("no"),
		Body ? *Body->GetActorLocation().ToCompactString() : TEXT("-"), Player ? TEXT("yes") : TEXT("no"),
		IsLocalPlayerController() ? TEXT("yes") : TEXT("no"),
		Manager && Manager->bUseClientSideCameraUpdates ? TEXT("on") : TEXT("off"), IsPaused() ? TEXT("yes") : TEXT("no"),
		GetWorld() ? GetWorld()->GetTimeSeconds() : -1.0, *ViewAt.ToCompactString(), *ViewRotation.ToCompactString());
}

void ACataclysmPlayerController::LogTheHeldViewOnce()
{
	if (!bHeldUntilFirstInput || bLoggedTheHeldView)
	{
		return;
	}
	bLoggedTheHeldView = true;
	UE_LOG(LogCataclysm, Log, TEXT("Resume hold, the first frame drawn: %s"), *DescribeTheView());
}

bool ACataclysmPlayerController::ReleaseTheHold()
{
	UE_LOG(LogCataclysm, Log, TEXT("Resume hold, at the first press: %s"), *DescribeTheView());
	bHeldUntilFirstInput = false;

	// NOT WHILE THE PAUSE SCREEN IS UP, which holds the pause for its own reason. Nothing puts it up during the hold,
	// since `InputKey` takes Esc, but a console command could. Nor while a menu screen is open in a dungeon (issue
	// #3204). `ApplyThePause` asks all of them.
	ApplyThePause();
	ApplyPlayingInputMode();

	const bool bRuns = !IsPaused();
	UE_LOG(LogCataclysm, Log, TEXT("%s"),
		   bRuns ? TEXT("The first press: the resumed walk runs.")
				 : TEXT("The first press took the hold down, and the game is still paused by something else."));
	return bRuns;
}

bool ACataclysmPlayerController::PressEndsTheHold(const FKey& Key, const EInputEvent Event)
{
	if (Event != IE_Pressed)
	{
		return false; // A release, a repeat, a double click's second half, or an axis.
	}
	if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown || Key == EKeys::MouseWheelAxis)
	{
		return false; // A scroll is not a press.
	}
	return !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D();
}

bool ACataclysmPlayerController::ResumeTheGame()
{
	bPauseScreenWanted = false;
	bHeldUntilFirstInput = false; // The pause screen's Resume ends a hold too, so the line cannot outlive the pause.
	HidePauseScreen();
	ApplyThePause(); // Runs the game unless a menu screen open in a dungeon still holds it. Issue #3204.

	// THE PLAYING MODE, WITH THE GAME VIEWPORT FOCUSED AGAIN. A click on Resume can leave the button holding the
	// keyboard's focus as the screen leaves the viewport, and the playing mode's focus is the game's. Issue #1015's
	// one mode in one place.
	ApplyPlayingInputMode();

	const bool bRuns = !IsPaused();
	UE_LOG(LogCataclysm, Log, TEXT("%s"),
		   bRuns ? TEXT("The game runs again.") : TEXT("The pause screen is down and the game is still paused: something "
													   "other than the pause screen holds the pause: a menu screen open in a "
													   "dungeon, or the walk's hold)."));
	return bRuns;
}

bool ACataclysmPlayerController::HasAScreenEscCloses() const
{
	return IsAFullScreenOpen() || (ChoicePanel && ChoicePanel->IsInViewport()) || bScreenOpenForTest;
}

void ACataclysmPlayerController::CloseEveryScreenEscCloses()
{
	// EACH THROUGH THE FUNCTION ITS OWN KEY OR BUTTON CALLS, which closes an open screen, so Esc and the key cannot
	// differ: the inventory lets go of whatever is on the cursor, for one. The playing input mode is put back last.
	if (InventoryScreen && InventoryScreen->IsInViewport())
	{
		Input_ToggleInventory();
	}
	if (CharacterCreationScreen && CharacterCreationScreen->IsInViewport())
	{
		ToggleCharacterCreation();
	}
	if (PassiveTreeScreen && PassiveTreeScreen->IsInViewport())
	{
		TogglePassiveTree();
	}
	if (CharacterSheetScreen && CharacterSheetScreen->IsInViewport())
	{
		ToggleCharacterSheet();
	}
	if (SkillAssignmentScreen && SkillAssignmentScreen->IsInViewport())
	{
		ToggleSkillAssignment();
	}
	if (LootFilterScreen && LootFilterScreen->IsInViewport())
	{
		ToggleLootFilterScreen();
	}
	if (MerchantScreen && MerchantScreen->IsInViewport())
	{
		ToggleMerchant();
	}

	// THE EMPIRE'S FOUR TOGETHER -- the map, a city, the upgrade tree and the forge -- as a walk closes them.
	CloseEmpireScreens();

	// THE CHOICE PANEL'S CLOSE IS ITS "LEAVE": it chooses nothing, and a question it was asking ends unanswered.
	if (ChoicePanel && ChoicePanel->IsInViewport())
	{
		ChoicePanel->Close();
	}

	bScreenOpenForTest = false;
	ApplyPlayingInputMode();
}

void ACataclysmPlayerController::ShowPauseScreen()
{
	// ONLY THE MACHINE THE PLAYER IS SITTING AT HAS A SCREEN TO DRAW ON. A test world has no local player, and
	// `CreateWidget` refuses a controller without one.
	if (!GetLocalPlayer())
	{
		return;
	}

	if (!PauseScreen)
	{
		PauseScreen = CreateWidget<UCataclysmPauseScreenWidget>(this, UCataclysmPauseScreenWidget::StaticClass());
		if (!PauseScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The pause screen could not be created. The game is paused all the same, and Esc resumes it."));
			return;
		}
		PauseScreen->SetResumer(this);
	}

	if (!PauseScreen->IsInViewport())
	{
		PauseScreen->AddToViewport(UCataclysmPauseScreenWidget::PauseScreenZOrder);
	}
	ApplyPlayingInputMode();
}

void ACataclysmPlayerController::HidePauseScreen()
{
	if (PauseScreen && PauseScreen->IsInViewport())
	{
		PauseScreen->RemoveFromParent();
	}
}

void ACataclysmPlayerController::RefreshFloorMapSeen()
{
	const UWorld* World = GetWorld();
	const APawn* Body = GetPawn();
	const ACataclysmDungeonGameMode* Mode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
	ACataclysmDungeonFloor* Floor = Mode ? Mode->CurrentFloor.Get() : nullptr;
	if (!Body || !Floor || !Floor->IsBuilt())
	{
		return;
	}

	// ONLY ON A CHANGE: a new cell, another floor, or this floor built again. Revealing is at most 49 cells with a
	// line of at most three steps each, and doing it once a cell rather than once a frame keeps it out of the frame.
	const FIntPoint Cell = Floor->CellOfWorld(Body->GetActorLocation());
	if (Floor == FloorMapLastFloor.Get() && Cell == FloorMapLastCell && Floor->BuildGeneration() == FloorMapLastBuild)
	{
		return;
	}
	FloorMapLastFloor = Floor;
	FloorMapLastCell = Cell;
	FloorMapLastBuild = Floor->BuildGeneration();
	Floor->RevealAround(Cell);
}

void ACataclysmPlayerController::Input_AbilitySlotPressed(FGameplayTag SlotTag)
{
	++AbilityPressesCount; // Read by tests: `AbilityPressesSeen`.
	++AbilityPressesBySlot.FindOrAdd(SlotTag); // Read by `FCataclysmPressWatch`.
	// A MOUSE PRESS THAT LANDS ON AN OPEN SCREEN IS A SCREEN CLICK AND NOT A
	// SKILL. The left button has worked that way since issue #731. The right
	// button did not, so right clicking an item both failed to wear it and
	// fired the Heavy ability at whatever floor lay behind the panel.
	// Issue #853.
	//
	// ASKED BY KEY RATHER THAN BY SLOT, so it stays true if a mapping context
	// moves the Heavy ability to another button, and so a keyboard slot is
	// untouched: pressing Q with the bag open still casts.
	//
	// BEFORE THE STUN CHECK, matching the left button, which diverts in
	// Input_MoveToCursorStarted before anything asks whether the character can
	// act. Rearranging a bag is not an action the character takes.
	if (KeyForAbilitySlot(SlotTag).IsMouseButton() && CursorIsOverInterface())
	{
		// ONCE PER PRESS, NOT ONCE PER FRAME, AND THAT IS THE WHOLE OF ISSUE
		// #1016. `BindAbilityActions` binds this function to
		// `ETriggerEvent::Triggered`, which fires EVERY FRAME the button is
		// held. That is right for an ability -- holding the button keeps casting
		// -- and wrong for a click on a screen.
		//
		// WHY IT ONLY SHOWED WHEN THE TARGET SLOT WAS ALREADY FULL, which is
		// what the project owner noticed and what made this findable.
		// `UCataclysmWearing::WearFromCarried` empties the carried cell and then
		// puts whatever came off the body into the first free slot -- which is
		// usually the cell just emptied. So the second frame of the same press
		// found the OLD item sitting in the cell and swapped it back on, the
		// third swapped it off again, and so on. Whether the player ended up
		// wearing what they clicked depended on whether they held the button for
		// an odd or an even number of frames.
		//
		// AN EMPTY TARGET SLOT NEVER SHOWED IT, because nothing comes off, so
		// the cell stays empty and every later frame of the press is refused
		// with "There is nothing there to wear". The play test log on
		// 2026-08-26 is full of those in runs of consecutive frames, which is
		// what a working press looks like under this defect.
		if (SlotsAlreadyPressedOnTheInventory.Contains(SlotTag))
		{
			return;
		}
		SlotsAlreadyPressedOnTheInventory.Add(SlotTag);
		// SAID, ONCE A PRESS, so that a skill which did not start is told from one whose press never reached it. 2026-12-24.
		++PressesToAScreen;
		UE_LOG(LogCataclysm, Log, TEXT("PRESS TO A SCREEN: the key of %s was pressed over an open screen and starts no skill"),
			   *SlotTag.ToString());

		RightPressOnTheInventoryScreen();
		return;
	}

	// A SLOT CONVERTED INTO A SKILL GADGET PLACES OR MOVES ITS GADGET, BEFORE THE
	// STUN CHECK. Ruled 2026-10-16 (S7): placing is free and nothing refuses it,
	// a stun included; only the gadget's cast can be refused. A slot that is not
	// converted answers false and goes on below as before.
	// AND THE POINT UNDER THE CURSOR GOES WITH IT, where every gadget moves when there is no room for another (V5g, G1),
	// and which says whether the key's gadget or trap is put down at a minion (Gathering Dark, 2026-12-21).
	FVector Aim;
	const FVector* const AimAt = AimPointUnderCursor(Aim) ? &Aim : nullptr;
	if (UCataclysmAbilitySystemComponent* Placing = GetCataclysmAbilitySystem())
	{
		if (Placing->PressOfASkillGadgetSlot(SlotTag, AimAt))
		{
			return;
		}
	}

	// A stunned character cannot act at all, and that includes skills. The
	// press is dropped rather than queued, so nothing fires when it wears off.
	if (IsPawnStunned())
	{
		return;
	}

	if (UCataclysmAbilitySystemComponent* ASC = GetCataclysmAbilitySystem())
	{
		ASC->AbilityInputTagPressed(SlotTag, AimAt);
	}
}

void ACataclysmPlayerController::Input_AbilitySlotReleased(FGameplayTag SlotTag)
{
	// THE PRESS IS OVER, SO THE NEXT ONE MAY ACT ON THE SCREEN AGAIN. Issue
	// #1016. Cleared unconditionally rather than only when the cursor is still
	// over the screen: a player who presses on a cell and drags off it has still
	// finished that press, and leaving the tag here would make the NEXT press do
	// nothing. That is the same reasoning `Input_MoveToCursorReleased` gives for
	// clearing `bPressBeganOnInterface` the way it does.
	//
	// `BindAbilityActions` BINDS THIS TO Canceled AS WELL AS Completed, so a
	// press interrupted by a mapping context change cannot leave a tag stuck
	// here and make the button appear dead. The left button's own binding
	// already did that for the same reason.
	SlotsAlreadyPressedOnTheInventory.Remove(SlotTag);

	if (UCataclysmAbilitySystemComponent* ASC = GetCataclysmAbilitySystem())
	{
		ASC->AbilityInputTagReleased(SlotTag);
	}
}

void ACataclysmPlayerController::Input_Move(const FInputActionValue& Value)
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || bStandStill || PawnCannotWalk())
	{
		return;
	}

	// Directional movement cancels any path the character is following, so the
	// two schemes cannot fight each other for the same frame.
	StopMovement();

	// AND IT ABANDONS THE ITEM THE CHARACTER WAS WALKING TO. Issue #1188,
	// decided by the project owner on 2026-09-02.
	//
	// WHY THIS CASE IS NEW. Under mouse movement every move was a click, and a
	// click anywhere else already cleared this. Under keyboard movement there are
	// moves that are not clicks, so without it a player could click a distant
	// sword, walk away on the keys, and silently pick it up much later by passing
	// within three metres of it.
	PendingPickup = nullptr;

	// THE ENEMY IS ONLY ABANDONED IF THE BUTTON IS NOT BEING HELD, and that
	// difference is the whole of issue #1209. This used to forget the target
	// unconditionally, which read in play as "moving cancels the attack": this
	// runs on `Triggered`, so it fires on EVERY frame a movement key is down, and
	// it wiped the target faster than the player could re-acquire it. Holding the
	// button on a creature and walking is a thing a player should be able to do,
	// and it was the one thing the new control scheme got wrong.
	//
	// A RELEASED CLICK IS STILL ABANDONED, which is the case the rule above was
	// written for: a player who clicked a distant creature and then walked off on
	// the keys has changed their mind, exactly as with the sword.
	if (!bPressBeganOnAnEnemy)
	{
		PendingAttack = nullptr;
	}

	// AND THE KEYS WIN THE MOVEMENT ARGUMENT THIS FRAME. `UpdatePendingAttack`
	// walks toward a target that is out of reach, and a path issued there while
	// the player is steering would be cancelled by the `StopMovement` above on
	// the next frame and re-issued on the one after. Recording it here and
	// reading it there stops the two fighting rather than letting one win by
	// running last.
	bSteeredByAKeyThisFrame = true;

	const FVector2D Axis = Value.Get<FVector2D>();

	// Movement is relative to the camera, not to the character. The camera does
	// not rotate with the character -- the spring arm uses absolute rotation --
	// so world axes and camera axes are the same thing, and pressing W moves up
	// the screen from wherever the character happens to be facing.
	ControlledPawn->AddMovementInput(FVector::ForwardVector, Axis.Y);
	ControlledPawn->AddMovementInput(FVector::RightVector, Axis.X);
}

void ACataclysmPlayerController::Input_ToggleInventory()
{
	if (CountAScreenToggle(CataclysmInputActionNames::ToggleInventory))
	{
		return; // `SetScreenTogglesOnlyCountedForTest`.
	}
	if (!InventoryScreen)
	{
		InventoryScreen =
			CreateWidget<UCataclysmInventoryWidget>(this,
				UCataclysmInventoryWidget::StaticClass());
		if (!InventoryScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The carried inventory screen could not be created, so "
						"the key that opens it does nothing."));
			return;
		}
	}

	if (InventoryScreen->IsInViewport())
	{
		// NOTHING STAYS ON THE CURSOR ONCE THE SCREEN IS GONE. A held item
		// never left its slot, so this loses nothing; it stops the next
		// opening from beginning part way through a move. Issue #853.
		if (ACataclysmPlayerCharacter* Wearer =
				Cast<ACataclysmPlayerCharacter>(GetPawn()))
		{
			UCataclysmWearing::ReleaseHeld(Wearer->GetInventory());
		}
		InventoryScreen->RemoveFromParent();
		return;
	}

	InventoryScreen->AddToViewport();
}

void ACataclysmPlayerController::ToggleCharacterCreation()
{
	if (!CharacterCreationScreen)
	{
		// LOADED SYNCHRONOUSLY, WHICH IS SAFE HERE AND WOULD NOT BE IN A DRAW
		// PASS. `KeyForAbilitySlot` below deliberately uses `Get` rather than
		// `LoadSynchronous` because it runs while the heads-up display is
		// drawing. This runs once, from `Cataclysm.CharacterCreation` (a key
		// press until issue #2770 gave C to the character sheet), at a moment
		// when the player has asked to see a screen and is waiting for one.
		UClass* ScreenClass = CharacterCreationScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no character creator to open: %s could not be "
						"loaded. Run  python tools/run_editor_python.py "
						"tools/generate_interface_assets.py  to build it."),
				   *CharacterCreationScreenClass.ToString());
			return;
		}

		CharacterCreationScreen =
			CreateWidget<UCataclysmCharacterCreationWidget>(this, ScreenClass);
		if (!CharacterCreationScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The character creator could not be created, so the "
						"command that opens it does nothing."));
			return;
		}
	}

	if (CharacterCreationScreen->IsInViewport())
	{
		// CLOSING IS NOT CONFIRMING. Whatever was half-chosen stays on the
		// widget and is there again when the screen is reopened, and nothing
		// about the character has changed. Only the confirm button changes
		// anything, which is why it is the only other thing that closes the
		// screen.
		CharacterCreationScreen->RemoveFromParent();

		// BACK TO THE MODE THE GAME PLAYS IN, which since issue #1015 is the
		// same mode it was already in. This used to set `FInputModeGameOnly`,
		// and that is what stopped the player moving after closing a screen.
		ApplyPlayingInputMode();
		return;
	}

	// THE FIRST SCREEN IN THIS PROJECT DRIVEN BY CLICKING ITS OWN BUTTONS, and
	// that is why the mode matters here at all: the buttons are clicked rather
	// than hit-tested by this controller, as the inventory screen's are.
	//
	// IT IS THE SAME CALL AS CLOSING SINCE ISSUE #1015, and that is the point.
	// The game plays in GameAndUI, so a screen that needs GameAndUI needs no
	// change at all -- it is written here so that opening and closing name one
	// mode rather than two, and a reader is not left wondering which is which.
	ApplyPlayingInputMode();

	CharacterCreationScreen->AddToViewport();
}

void ACataclysmPlayerController::ZoomPassiveTree(float Notches)
{
	if (!PassiveTreeScreen)
	{
		return;
	}

	if (FMath::IsNearlyZero(Notches))
	{
		PassiveTreeScreen->FitToTree();
		return;
	}

	PassiveTreeScreen->ZoomBy(Notches);
}

void ACataclysmPlayerController::Input_TogglePassiveTree()
{
	TogglePassiveTree();
}

void ACataclysmPlayerController::Input_DrinkPotion1() { DrinkPotion(0); }
void ACataclysmPlayerController::Input_DrinkPotion2() { DrinkPotion(1); }
void ACataclysmPlayerController::Input_DrinkPotion3() { DrinkPotion(2); }
void ACataclysmPlayerController::Input_DrinkPotion4() { DrinkPotion(3); }

void ACataclysmPlayerController::DrinkPotion(int32 Slot)
{
	const ECataclysmPotionRefusal Refusal = UCataclysmPotions::Drink(GetPawn(), Slot);
	if (Refusal != ECataclysmPotionRefusal::None)
	{
		// LOGGED AND NOT SHOWN, for now. The slot's box on screen already says
		// how many drinks it holds, which is the refusal a player meets most.
		UE_LOG(LogCataclysm, Log, TEXT("Potion slot %d not drunk: %s."), Slot + 1,
			   *UCataclysmPotions::DescribeRefusal(Refusal));
	}
}

void ACataclysmPlayerController::TogglePassiveTree()
{
	if (CountAScreenToggle(CataclysmInputActionNames::TogglePassiveTree))
	{
		return; // `SetScreenTogglesOnlyCountedForTest`.
	}
	if (!PassiveTreeScreen)
	{
		UClass* ScreenClass = PassiveTreeScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no passive tree screen to open: %s could not "
						"be loaded. Run  python tools/run_editor_python.py "
						"tools/generate_interface_assets.py  to build it."),
				   *PassiveTreeScreenClass.ToString());
			return;
		}

		PassiveTreeScreen =
			CreateWidget<UCataclysmPassiveTreeWidget>(this, ScreenClass);
		if (!PassiveTreeScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The passive tree screen could not be created, so the "
						"key that opens it does nothing."));
			return;
		}
	}

	if (PassiveTreeScreen->IsInViewport())
	{
		PassiveTreeScreen->RemoveFromParent();

		// THIS LINE IS THE ONE THE PROJECT OWNER FELT. Issue #1015. It used to
		// set `FInputModeGameOnly`, so closing the tree after spending a point
		// left the player unable to move, and reopening the tree brought
		// movement back because opening set GameAndUI again.
		ApplyPlayingInputMode();
		return;
	}

	// THE SAME CALL AS CLOSING, which is what issue #1015 was about. A click has
	// to reach a node rather than the floor behind it, and the game already
	// plays in the mode that allows that.
	ApplyPlayingInputMode();

	// REFRESHED ON EVERY OPENING, not only when it is made. The character's
	// level, its damage type and what it has spent can all have moved since the
	// screen was last closed, and the widget is kept rather than rebuilt.
	PassiveTreeScreen->RefreshDisplay();
	PassiveTreeScreen->AddToViewport();
}

void ACataclysmPlayerController::Input_ToggleEmpireMap()
{
	ToggleEmpireMap();
}

void ACataclysmPlayerController::ToggleEmpireMap()
{
	// COUNTED HERE, not in `Input_ToggleEmpireMap`, which stays a call to this and nothing else (`tools/tests/
	// test_the_empire_map_key_reaches_its_command.py`).
	if (CountAScreenToggle(CataclysmInputActionNames::ToggleEmpireMap))
	{
		return; // `SetScreenTogglesOnlyCountedForTest`.
	}
	if (EmpireMapScreen && EmpireMapScreen->IsInViewport())
	{
		EmpireMapScreen->RemoveFromParent();

		// THE SAME INPUT MODE AS CLOSING THE PASSIVE TREE, and for the reason
		// issue #1015 recorded: setting `FInputModeGameOnly` here would leave
		// the player unable to move after closing the screen.
		ApplyPlayingInputMode();
		return;
	}

	// STARTED HERE RATHER THAN BY THE SCREEN, so that opening a screen to look
	// at it never silently begins a campaign. Asking for the empire map IS
	// asking for an empire. This line was the console command's own until
	// 2026-11-17, when the M key was given this screen: here, the key and
	// `Cataclysm.EmpireMap` both reach it, and neither carries a copy. A
	// character's run, begun when it was made or loaded, is already there and
	// this finds it.
	UCataclysmGameInstance::EmpireRunFor(GetWorld(), /*bStartIfNone*/ true);

	OpenEmpireMap();
}

bool ACataclysmPlayerController::OpenEmpireMap()
{
	if (!EmpireMapScreen)
	{
		UClass* ScreenClass = EmpireMapScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no empire overview to open: %s could not be "
						"loaded. Run  python tools/run_editor_python.py "
						"tools/generate_interface_assets.py  to build it."),
				   *EmpireMapScreenClass.ToString());
			return false;
		}

		EmpireMapScreen =
			CreateWidget<UCataclysmEmpireMapWidget>(this, ScreenClass);
		if (!EmpireMapScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The empire overview could not be created, so the "
						"key and the command that open it do nothing."));
			return false;
		}
	}

	ApplyPlayingInputMode();

	// REFRESHED ON EVERY OPENING. Days can have passed since it was last
	// closed, and the widget is kept rather than rebuilt. AN OPEN SCREEN IS
	// REFRESHED AND LEFT OPEN, rather than added a second time.
	EmpireMapScreen->Refresh();
	if (!EmpireMapScreen->IsInViewport())
	{
		EmpireMapScreen->AddToViewport();
	}
	return EmpireMapScreen->IsInViewport();
}

void ACataclysmPlayerController::Input_ToggleCharacterSheet()
{
	ToggleCharacterSheet();
}

void ACataclysmPlayerController::ToggleCharacterSheet()
{
	// COUNTED HERE, not in `Input_ToggleCharacterSheet`, which stays a call to this and nothing else (`tools/tests/
	// test_the_empire_map_key_reaches_its_command.py`).
	if (CountAScreenToggle(CataclysmInputActionNames::ToggleCharacterSheet))
	{
		return; // `SetScreenTogglesOnlyCountedForTest`.
	}
	if (!CharacterSheetScreen)
	{
		UClass* ScreenClass = CharacterSheetScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no character sheet to open: %s could not be "
						"loaded. Run  python tools/run_editor_python.py "
						"tools/generate_interface_assets.py  to build it."),
				   *CharacterSheetScreenClass.ToString());
			return;
		}

		CharacterSheetScreen =
			CreateWidget<UCataclysmCharacterSheetWidget>(this, ScreenClass);
		if (!CharacterSheetScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The character sheet could not be created, so the "
						"key and the command that open it do nothing."));
			return;
		}
	}

	if (CharacterSheetScreen->IsInViewport())
	{
		CharacterSheetScreen->RemoveFromParent();

		// THE SAME INPUT MODE AS CLOSING THE PASSIVE TREE, and for the reason
		// issue #1015 recorded: setting `FInputModeGameOnly` here would leave
		// the player unable to move after closing the screen.
		ApplyPlayingInputMode();
		return;
	}

	ApplyPlayingInputMode();

	// REFRESHED ON EVERY OPENING. Every figure on it can have moved since it was
	// last closed: a level gained, a piece of gear equipped, or a different
	// dungeon entered and so a different difficulty tier under the armour and
	// resistance rows.
	CharacterSheetScreen->Refresh();
	CharacterSheetScreen->AddToViewport();
}

void ACataclysmPlayerController::Input_ToggleSkillAssignment()
{
	ToggleSkillAssignment();
}

void ACataclysmPlayerController::ToggleSkillAssignment()
{
	if (CountAScreenToggle(CataclysmInputActionNames::ToggleSkillAssignment))
	{
		return; // `SetScreenTogglesOnlyCountedForTest`.
	}
	// THE CHARACTER SHEET'S SHAPE. Issue #837 layer 4.
	if (!SkillAssignmentScreen)
	{
		UClass* ScreenClass = SkillAssignmentScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no skill-choice screen to open: %s could not be loaded. Run  python "
						"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
				   *SkillAssignmentScreenClass.ToString());
			return;
		}

		SkillAssignmentScreen = CreateWidget<UCataclysmSkillAssignmentWidget>(this, ScreenClass);
		if (!SkillAssignmentScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The skill-choice screen could not be created, so the key that opens it does nothing."));
			return;
		}
	}

	if (SkillAssignmentScreen->IsInViewport())
	{
		SkillAssignmentScreen->RemoveFromParent();

		// THE SAME INPUT MODE AS CLOSING EVERY OTHER SCREEN, for the reason issue #1015 recorded.
		ApplyPlayingInputMode();
		return;
	}

	// NO PAUSE (ruled Q2): creatures go on while the player chooses. The pause screen, Esc with nothing open, is the
	// one screen that pauses (2026-11-24).
	ApplyPlayingInputMode();

	// REFRESHED ON EVERY OPENING: the worn weapons, and so the pool, can have changed since it was last closed.
	SkillAssignmentScreen->Refresh();
	SkillAssignmentScreen->AddToViewport();
}

ECataclysmAbilitySlot ACataclysmPlayerController::SkillBoxKeyAt(const FVector2D& Point, const FVector2D& Viewport) const
{
	// NO BAR, NO BOX: the bar can be switched off, and a pawn with no slots draws none.
	if (!UCataclysmSkillBar::Enabled() || Viewport.X <= 0.0f || Viewport.Y <= 0.0f)
	{
		return ECataclysmAbilitySlot::None;
	}
	// THE SCALE THE BAR IS DRAWN AT, asked of the same function `ACataclysmHUD::DrawSkillBar` asks, so a click finds the
	// box the player sees.
	return UCataclysmSkillBar::KeyUnder(UCataclysmSkillBar::Read(GetPawn()), Point, Viewport.X, Viewport.Y,
										UCataclysmSkillBar::ScaleFor(Viewport.X, Viewport.Y));
}

bool ACataclysmPlayerController::OpenSkillAssignmentOn(ECataclysmAbilitySlot Key)
{
	++SkillBoxOpensCount; // Read by tests: `SkillBoxOpensSeen`.
	if (bScreenTogglesOnlyCountedForTest)
	{
		return true; // `SetScreenTogglesOnlyCountedForTest`.
	}
	// OPENED IF CLOSED, NEVER CLOSED: a second click on the bar with the screen open selects that key instead.
	if (!SkillAssignmentScreen || !SkillAssignmentScreen->IsInViewport())
	{
		ToggleSkillAssignment();
	}
	if (!SkillAssignmentScreen || !SkillAssignmentScreen->IsInViewport())
	{
		return false;
	}
	if (UCataclysmWeaponSkills::IsChoosableSlot(Key))
	{
		SkillAssignmentScreen->SelectSlot(Key);
	}
	return true;
}

void ACataclysmPlayerController::Input_ToggleLootFilterScreen()
{
	ToggleLootFilterScreen();
}

void ACataclysmPlayerController::ToggleLootFilterScreen()
{
	if (CountAScreenToggle(CataclysmInputActionNames::ToggleLootFilter))
	{
		return; // `SetScreenTogglesOnlyCountedForTest`.
	}
	// THE SKILL-CHOICE SCREEN'S SHAPE. Issue #2846, slice LF2.
	if (!LootFilterScreen)
	{
		UClass* ScreenClass = LootFilterScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no loot filter screen to open: %s could not be loaded. Run  python "
						"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
				   *LootFilterScreenClass.ToString());
			return;
		}

		LootFilterScreen = CreateWidget<UCataclysmLootFilterWidget>(this, ScreenClass);
		if (!LootFilterScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The loot filter screen could not be created, so the key that opens it does nothing."));
			return;
		}
	}

	if (LootFilterScreen->IsInViewport())
	{
		LootFilterScreen->RemoveFromParent();
		ApplyPlayingInputMode();
		return;
	}

	// NO PAUSE: no screen in this game pauses but the pause screen itself (2026-11-24).
	ApplyPlayingInputMode();
	LootFilterScreen->Refresh();
	LootFilterScreen->AddToViewport();
}

void ACataclysmPlayerController::ToggleCityScreen(int32 CityId)
{
	if (!CityScreen)
	{
		UClass* ScreenClass = CityScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no city screen to open: %s could not be "
						"loaded. Run  python tools/run_editor_python.py "
						"tools/generate_interface_assets.py  to build it."),
				   *CityScreenClass.ToString());
			return;
		}

		CityScreen = CreateWidget<UCataclysmCityScreenWidget>(this, ScreenClass);
		if (!CityScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The city screen could not be created, so the command "
						"that opens it does nothing."));
			return;
		}
	}

	// A SECOND CLICK ON THE SAME CITY CLOSES IT; A CLICK ON A DIFFERENT ONE
	// SWITCHES. Clicking another city on the empire overview means "show me that
	// one" and never "close this", which is the whole reason this takes a city
	// where the other screens take nothing.
	if (CityScreen->IsInViewport())
	{
		const bool bSameCity = CityScreen->ShownCityId() == CityId;

		CityScreen->RemoveFromParent();

		// THE SAME INPUT MODE AS CLOSING THE CHARACTER SHEET, and for the reason
		// issue #1015 recorded: setting `FInputModeGameOnly` here would leave
		// the player unable to move after closing the screen.
		ApplyPlayingInputMode();

		if (bSameCity)
		{
			return;
		}
	}

	ApplyPlayingInputMode();

	// `SetCity` REFRESHES, so nothing here needs to. Every figure on it can have
	// moved since it was last closed: days passed, a dungeon landed, or the city
	// fell.
	CityScreen->SetCity(CityId);
	CityScreen->AddToViewport();
}

void ACataclysmPlayerController::CloseEmpireScreens()
{
	bool bClosedAny = false;

	if (CityScreen && CityScreen->IsInViewport())
	{
		CityScreen->RemoveFromParent();
		bClosedAny = true;
	}

	if (EmpireMapScreen && EmpireMapScreen->IsInViewport())
	{
		EmpireMapScreen->RemoveFromParent();
		bClosedAny = true;
	}

	// AND THE EMPIRE UPGRADE TREE, which the map opens. Issue #2741 slice 2.
	if (EmpireTreeScreen && EmpireTreeScreen->IsInViewport())
	{
		EmpireTreeScreen->RemoveFromParent();
		bClosedAny = true;
	}

	// AND THE FORGE, which the map opens too, ruled 2026-11-19.
	if (ForgeScreen && ForgeScreen->IsInViewport())
	{
		ForgeScreen->RemoveFromParent();
		bClosedAny = true;
	}

	// THE SAME INPUT MODE AS CLOSING ANY ONE OF THEM, for the reason issue #1015
	// recorded: `FInputModeGameOnly` here would leave the player unable to move.
	if (bClosedAny)
	{
		ApplyPlayingInputMode();
	}
}

void ACataclysmPlayerController::ToggleEmpireTree()
{
	if (!EmpireTreeScreen)
	{
		UClass* ScreenClass = EmpireTreeScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no empire upgrade tree screen to open: %s could not be loaded. Run  python "
						"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
				   *EmpireTreeScreenClass.ToString());
			return;
		}

		EmpireTreeScreen = CreateWidget<UCataclysmEmpireTreeWidget>(this, ScreenClass);
		if (!EmpireTreeScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The empire upgrade tree screen could not be created, so the button that opens it does nothing."));
			return;
		}
	}

	// THE SAME INPUT MODE OPENING AND CLOSING, for the reason issue #1015 recorded on the passive tree screen.
	ApplyPlayingInputMode();

	if (EmpireTreeScreen->IsInViewport())
	{
		EmpireTreeScreen->RemoveFromParent();
		return;
	}

	EmpireTreeScreen->RefreshDisplay();
	EmpireTreeScreen->AddToViewport();
}

bool ACataclysmPlayerController::IsEmpireTreeOpen() const
{
	return EmpireTreeScreen != nullptr && EmpireTreeScreen->IsInViewport();
}

UCataclysmForgeWidget* ACataclysmPlayerController::GetForgeScreen() const
{
	return ForgeScreen;
}

void ACataclysmPlayerController::ToggleForge()
{
	if (!ForgeScreen)
	{
		UClass* ScreenClass = ForgeScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no forge screen to open: %s could not be loaded. Run  python "
						"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
				   *ForgeScreenClass.ToString());
			return;
		}

		ForgeScreen = CreateWidget<UCataclysmForgeWidget>(this, ScreenClass);
		if (!ForgeScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The forge screen could not be created, so the button that opens it does nothing."));
			return;
		}
	}

	// THE SAME INPUT MODE OPENING AND CLOSING, for the reason issue #1015 recorded on the passive tree screen.
	ApplyPlayingInputMode();

	if (ForgeScreen->IsInViewport())
	{
		ForgeScreen->RemoveFromParent();
		return;
	}

	ForgeScreen->RefreshDisplay();
	ForgeScreen->AddToViewport();
}

bool ACataclysmPlayerController::IsForgeOpen() const
{
	return ForgeScreen != nullptr && ForgeScreen->IsInViewport();
}

void ACataclysmPlayerController::ToggleMerchant()
{
	// THE FORGE'S SHAPE. Issue #48, slice S1.
	if (!MerchantScreen)
	{
		UClass* ScreenClass = MerchantScreenClass.LoadSynchronous();
		if (!ScreenClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no merchant screen to open: %s could not be loaded. Run  python "
						"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
				   *MerchantScreenClass.ToString());
			return;
		}

		MerchantScreen = CreateWidget<UCataclysmMerchantWidget>(this, ScreenClass);
		if (!MerchantScreen)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("The merchant screen could not be created, so the button that opens it does nothing."));
			return;
		}
	}

	// THE SAME INPUT MODE OPENING AND CLOSING, for the reason issue #1015 recorded on the passive tree screen.
	ApplyPlayingInputMode();

	if (MerchantScreen->IsInViewport())
	{
		MerchantScreen->RemoveFromParent();
		return;
	}

	MerchantScreen->Refresh();
	MerchantScreen->AddToViewport();
}

bool ACataclysmPlayerController::IsMerchantOpen() const
{
	return MerchantScreen != nullptr && MerchantScreen->IsInViewport();
}

UCataclysmMerchantWidget* ACataclysmPlayerController::GetMerchantScreen() const
{
	return MerchantScreen;
}

const UCataclysmInputConfig* ACataclysmPlayerController::HoldTheInputConfig()
{
	HeldInputConfig = InputConfig.LoadSynchronous();
	return HeldInputConfig;
}

FKey ACataclysmPlayerController::KeyForAbilitySlot(FGameplayTag SlotTag) const
{
	if (!SlotTag.IsValid())
	{
		return FKey();
	}

	// THE HELD CONFIGURATION, NOT A LOAD. See the header: this runs inside the
	// heads-up display's draw pass and a synchronous load there stalls a frame.
	// Not `InputConfig.Get()` either, which answers null once garbage collection
	// has freed an asset nothing held (2026-11-27).
	const UCataclysmInputConfig* Config = HeldInputConfig;
	if (!Config)
	{
		return FKey();
	}

	const UInputAction* Action = nullptr;
	for (const FCataclysmAbilityInputAction& Binding : Config->GetAbilityActions())
	{
		if (Binding.SlotTag == SlotTag)
		{
			Action = Binding.InputAction;
			break;
		}
	}

	if (!Action)
	{
		return FKey();
	}

	// NAMED `Local` AND NOT `Player`, because `APlayerController` already has a
	// member called `Player` and shadowing it is a warning this project builds
	// as an error.
	const ULocalPlayer* Local = GetLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Input =
		Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;

	if (!Input)
	{
		// NO SUBSYSTEM MEANS THIS IS NOT A LOCAL PLAYER. A remote client's
		// controller on the server has no keys of its own to report.
		return FKey();
	}

	// ASKED OF THE SUBSYSTEM RATHER THAN OF `DefaultMappingContext`, because the
	// mapping context in force is what actually decides the key, and the two
	// schemes bind the Support slot differently.
	const TArray<FKey> Keys = Input->QueryKeysMappedToAction(Action);
	return Keys.Num() > 0 ? Keys[0] : FKey();
}

FGameplayTag ACataclysmPlayerController::SlotOfKey(const FKey& Key) const
{
	if (HeldInputConfig && Key.IsValid())
	{
		for (const FCataclysmAbilityInputAction& Binding : HeldInputConfig->GetAbilityActions())
		{
			if (KeyForAbilitySlot(Binding.SlotTag) == Key)
			{
				return Binding.SlotTag;
			}
		}
	}
	return FGameplayTag();
}

bool ACataclysmPlayerController::CursorIsOverInterface() const
{
	if (bCursorOverInterfaceForTest)
	{
		return true; // `SetCursorOverInterfaceForTest`: a test world has no cursor.
	}
	// THE PAUSE SCREEN COVERS THE WHOLE VIEWPORT, so while it is wanted the cursor is over the interface wherever it
	// is: no creature under it is described and no drop's tooltip is shown. 2026-11-24.
	if (bPauseScreenWanted)
	{
		return true;
	}

	if (!InventoryScreen || !InventoryScreen->IsInViewport())
	{
		return false;
	}

	float X = 0.0f;
	float Y = 0.0f;
	if (!GetMousePosition(X, Y))
	{
		// NO CURSOR. A gamepad has none, and no screen can be clicked with one
		// yet; that is part of issue #137.
		return false;
	}

	return InventoryScreen->CursorIsOverPanel(FVector2D(X, Y));
}

bool ACataclysmPlayerController::HoldsAPieceOnTheCursor() const
{
	const ACataclysmPlayerCharacter* const Holder = IsTheInventoryScreenOpen() ? Cast<ACataclysmPlayerCharacter>(GetPawn()) : nullptr;
	return Holder && Holder->GetInventory() && Holder->GetInventory()->IsHolding();
}

ECataclysmWearResult ACataclysmPlayerController::LetGoOfThePiece(ACataclysmPlayerCharacter& Holder)
{
	// ON THE PANEL BUT ON NO CELL AND NO SLOT, a press that missed by a little: it must not throw a piece away.
	UCataclysmInventoryComponent* const Bag = Holder.GetInventory();
	const ECataclysmWearResult Result = CursorIsOverInterface()
		? ECataclysmWearResult::DoesNotFitThere
		: UCataclysmWearing::DropCarried(Bag, Bag ? Bag->HeldSlot() : INDEX_NONE, GetWorld(),
										 UCataclysmDropSpawner::DropSpotInFrontOf(Holder));
	ReportInventoryPress(Result);
	return Result;
}

bool ACataclysmPlayerController::InventoryPressTarget(
	FVector2D& OutPoint, ACataclysmPlayerCharacter*& OutWearer) const
{
	if (!InventoryScreen)
	{
		return false;
	}

	float X = 0.0f;
	float Y = 0.0f;
	if (!GetMousePosition(X, Y))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Wearer =
		Cast<ACataclysmPlayerCharacter>(GetPawn());
	if (!Wearer)
	{
		return false;
	}

	OutPoint = FVector2D(X, Y);
	OutWearer = Wearer;
	return true;
}

void ACataclysmPlayerController::ReportInventoryPress(ECataclysmWearResult Result) const
{
	ReportInventoryPress(Result, INDEX_NONE, ECataclysmGearSlot::Count);
}

void ACataclysmPlayerController::ReportInventoryPress(
	ECataclysmWearResult Result, int32 CarriedSlot, ECataclysmGearSlot GearSlot) const
{
	// NO ROOM FOR WHAT? Nothing moved, so the same question gives the piece the press was refused for.
	const ACataclysmPlayerCharacter* Wearer = Cast<ACataclysmPlayerCharacter>(GetPawn());
	const FString WithoutRoom = Wearer && Result == ECataclysmWearResult::NoRoomInTheBag
		? UCataclysmWearing::NameOfWhatHasNoRoom(Wearer->GetInventory(), Wearer->GetEquipment(), CarriedSlot, GearSlot)
		: FString();

	// THE SCREEN'S LINE DECIDES WHAT IS SAID, and the log says the same. Issue
	// #837, slice 3. A press that did what was asked takes the last line away,
	// so a refusal is never left up beside the change that followed it.
	const FString Line = UCataclysmInventoryScreen::PressLineFor(Result, WithoutRoom);
	if (!Line.IsEmpty())
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s"), *Line);
	}
	if (InventoryScreen)
	{
		const UWorld* World = GetWorld();
		InventoryScreen->ShowPressLine(Line, World ? World->GetTimeSeconds() : 0.0);
	}
}

void ACataclysmPlayerController::PressOnTheInventoryScreen()
{
	++InventoryLeftPressesCount; // Read by tests: `InventoryLeftPressesSeen`.
	if (WearingQuestionIsOpen())
	{
		return; // AskBeforeWearing's: the question names one cell, and nothing may move it until it is answered.
	}

	FVector2D Point = FVector2D::ZeroVector;
	ACataclysmPlayerCharacter* Wearer = nullptr;
	if (!InventoryPressTarget(Point, Wearer))
	{
		ReportPressThatFoundNothing(TEXT("left"), Point, /*bHadTarget=*/false);
		return;
	}

	UCataclysmInventoryComponent* Bag = Wearer->GetInventory();

	// A TAB'S NAME SHOWS THAT TAB, issue #2849: gear, crafting materials or gems. Nothing is picked up or put down by it,
	// and an item already on the cursor stays there. The materials and gems tabs take no other press: a stack is never
	// picked up, and dropping one is not offered, because the 15 m automatic collection would take it straight back (Q9,
	// revised 2026-11-22).
	ECataclysmInventoryTab Tab = ECataclysmInventoryTab::Gear;
	if (InventoryScreen->TabUnderCursor(Point, Tab))
	{
		InventoryScreen->ShowTab(Tab);
		return;
	}

	// AND THE GEMS TAB'S "PREVIOUS" AND "NEXT" TURN ITS PAGE: the coordinating session, 2026-11-22.
	int32 PageStep = 0;
	if (InventoryScreen->GemPagerUnderCursor(Point, PageStep))
	{
		InventoryScreen->TurnGemPage(PageStep);
		return;
	}

	// THE SORT BUTTON. Issue #1191. What is on the cursor goes back into the bag with the rest.
	if (InventoryScreen->SortUnderCursor(Point))
	{
		if (Bag)
		{
			const UWorld* World = GetWorld();
			InventoryScreen->ShowPressLine(UCataclysmInventoryScreen::SortLineFor(Bag->Sort()), World ? World->GetTimeSeconds() : 0.0);
		}
		return;
	}

	// ONE BUTTON, TWO HALVES OF ONE GESTURE. Holding something, a press on the grid puts it down on the cells shown under it, and
	// holding nothing, a press lifts the piece under the cursor. The two halves ask different things: a cell, and a piece.
	const FCataclysmItem* Held = Bag && Bag->IsHolding() ? Bag->ItemAt(Bag->HeldSlot()) : nullptr;
	FIntPoint Corner(INDEX_NONE, INDEX_NONE);
	if (Held && InventoryScreen->LandingCornerUnderCursor(Point, *Held, Corner))
	{
		ReportInventoryPress(UCataclysmWearing::PutDownCarried(Bag, Corner));
		return;
	}
	const int32 Carried = InventoryScreen->CarriedSlotUnderCursor(Point);
	if (Carried != INDEX_NONE)
	{
		// SAID, when something is held already: only a piece beside the bag can be pressed then.
		ReportInventoryPress(UCataclysmWearing::PickUpCarried(Bag, Carried));
		return;
	}

	const ECataclysmGearSlot Worn = InventoryScreen->GearSlotUnderCursor(Point);
	if (Worn != ECataclysmGearSlot::Count)
	{
		// HOLDING AN ITEM, THE PRESS WEARS IT IN THIS SLOT, and what was there
		// goes into the bag. The owner's Q5 of 2026-11-24 (issue #837 comment
		// 7150408605), which docs/Inventory_Screen_Design.md's table now states;
		// until then this press was refused because no rule had been chosen. A
		// crossing of the Consumption Threshold is asked about first, about this
		// slot, as the right press asks it.
		if (Bag && Bag->IsHolding())
		{
			const int32 HeldCell = Bag->HeldSlot();
			ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
			const ECataclysmWearResult Result = UCataclysmWearing::WearHeldInto(
				Bag, Wearer->GetEquipment(), Worn, Went);
			if (Result == ECataclysmWearResult::WouldCrossConsumptionThreshold)
			{
				AskBeforeWearing(Wearer, HeldCell, Worn);
				return;
			}
			ReportInventoryPress(Result, HeldCell, Worn);
			return;
		}

		// HOLDING NOTHING, A WORN PIECE COMES OFF ONTO THE CURSOR.
		ReportInventoryPress(UCataclysmWearing::PickUpWorn(
			Bag, Wearer->GetEquipment(), Worn), INDEX_NONE, Worn);
		return;
	}

	// A PRESS BESIDE THE PANEL WHILE HOLDING SOMETHING IS THE DROP GESTURE, and
	// it is the only way an item leaves the bag without going onto the body.
	// docs/Cataclysm_GDD_v2.md gives this game no town portal, so a player who
	// fills the bag part way down a dungeon cannot leave, sell or destroy
	// anything; dropping is the whole release valve. Issue #1190.
	//
	// THE EXISTING GESTURE EXTENDED RATHER THAN A SECOND ONE ADDED. The screen
	// is click-to-pick-up and click-to-place, which docs/Inventory_Screen_Design.md
	// chose over press-and-drag after looking at Path of Exile, Last Epoch and
	// Diablo. This is one more place to click, not a new way to operate the
	// screen.
	//
	// NO CONFIRMATION AT ANY RARITY, decided by the project owner on 2026-09-02.
	// The item lands within reach and can be picked straight back up.
	if (Bag && Bag->IsHolding())
	{
		LetGoOfThePiece(*Wearer);
		return;
	}

	// SAME REPORT AS THE RIGHT BUTTON. Issue #1016 is about equipping, which is
	// the right button, but the two share every step up to this point and a
	// left press that lands on nothing is the same silence.
	ReportPressThatFoundNothing(TEXT("left"), Point, /*bHadTarget=*/true);
}

ECataclysmWearResult ACataclysmPlayerController::RightPressOnCarriedCell(ACataclysmPlayerCharacter* Wearer, int32 Carried)
{
	// WHAT A RIGHT PRESS ON A BAG CELL DOES, once the cursor has found the cell. Split out of
	// `RightPressOnTheInventoryScreen` for issue #2982 so an automation test can make the press the owner made: a test
	// world has no viewport, so `GetMousePosition` and the screen's cached geometry find nothing there.
	if (!Wearer)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	const ECataclysmWearResult Result = UCataclysmWearing::WearFromCarried(
		Wearer->GetInventory(), Wearer->GetEquipment(), Carried, Went);
	if (Result == ECataclysmWearResult::WouldCrossConsumptionThreshold)
	{
		AskBeforeWearing(Wearer, Carried, ECataclysmGearSlot::Count);
		return Result;
	}
	ReportInventoryPress(Result, Carried, ECataclysmGearSlot::Count);
	return Result;
}

void ACataclysmPlayerController::RightPressOnTheInventoryScreen()
{
	++InventoryRightPressesCount; // Read by tests: `InventoryRightPressesSeen`.
	if (WearingQuestionIsOpen())
	{
		return; // AskBeforeWearing's: the question names one cell, and nothing may move it until it is answered.
	}

	FVector2D Point = FVector2D::ZeroVector;
	ACataclysmPlayerCharacter* Wearer = nullptr;
	if (!InventoryPressTarget(Point, Wearer))
	{
		ReportPressThatFoundNothing(TEXT("right"), Point, /*bHadTarget=*/false);
		return;
	}

	const int32 Carried = InventoryScreen->CarriedSlotUnderCursor(Point);
	if (Carried != INDEX_NONE)
	{
		RightPressOnCarriedCell(Wearer, Carried);
		return;
	}

	const ECataclysmGearSlot Worn = InventoryScreen->GearSlotUnderCursor(Point);
	if (Worn != ECataclysmGearSlot::Count)
	{
		ReportInventoryPress(UCataclysmWearing::TakeOffInto(
			Wearer->GetInventory(), Wearer->GetEquipment(), Worn), INDEX_NONE, Worn);
		return;
	}

	// THE PRESS REACHED THE SCREEN AND LANDED ON NO CELL. Issue #1016: the
	// project owner reports that equipping often does nothing on the first
	// right click while the item's tooltip shows correctly, which means Slate's
	// own hit test finds the cell and this one does not.
	ReportPressThatFoundNothing(TEXT("right"), Point, /*bHadTarget=*/true);
}

void ACataclysmPlayerController::ReportPressThatFoundNothing(
	const TCHAR* Button, const FVector2D& Point, bool bHadTarget) const
{
	// WHY THIS EXISTS AT ALL. Issue #1016. There were two ways to press a cell
	// and have nothing happen, and BOTH WERE SILENT: a press that could not read
	// a cursor position, and a press whose position landed in no cell. From a
	// player's side the two are identical and identical to a press that was
	// never delivered, so a report of "it takes several tries" could not be
	// turned into a cause without guessing.
	//
	// LOG RATHER THAN VERBOSE, DELIBERATELY. This only fires when a press did
	// nothing, which is not supposed to happen, so it cannot spam a working
	// game -- and a verbose line is one the project owner would have to know to
	// turn on before reproducing the fault.
	//
	// IT PRINTS THE POINT AND WHAT EACH TEST SAID, because those are the two
	// things that distinguish the remaining causes: a cursor position that could
	// not be read at all, one that the panel test accepted and the cell test
	// did not, and one that both refused.
	if (!bHadTarget)
	{
		UE_LOG(LogCataclysm, Log,
			   TEXT("An inventory %s press did nothing: there was no cursor "
					"position, no open screen, or no pawn to act on."),
			   Button);
		return;
	}

	const bool bOverPanel = InventoryScreen
		&& InventoryScreen->CursorIsOverPanel(Point);

	UE_LOG(LogCataclysm, Log,
		   TEXT("An inventory %s press at (%.1f, %.1f) did nothing: it is over "
				"the panel (%s) but over no carried cell and no gear slot. "
				"Issue #1016."),
		   Button, Point.X, Point.Y, bOverPanel ? TEXT("yes") : TEXT("no"));
}

void ACataclysmPlayerController::Input_MoveToCursorStarted()
{
	++MoveToCursorStartsCount; // Read by tests: `MoveToCursorStartsSeen`.
	// A PRESS THAT LANDS ON AN OPEN SCREEN IS NOT A MOVE ORDER, and it does not
	// stop a walk already under way either. The cursor ray goes straight through
	// anything drawn on the canvas, so without this a click on a grid cell would
	// send the character to whatever piece of floor lies behind the panel.
	// Issue #731.
	// A PRESS ON A SKILL BOX OPENS THE SKILL SCREEN WITH THAT KEY SELECTED, AND IS NEITHER A MOVE NOR A SWING. Issue
	// #837 slice 2, the owner's Q3 of 2026-11-24. Asked first: the bar is drawn by the heads-up display, so the
	// interface test below does not see it.
	{
		const ECataclysmAbilitySlot Box = SkillBoxUnderCursor();
		if (Box != ECataclysmAbilitySlot::None)
		{
			bPressBeganOnInterface = true;
			OpenSkillAssignmentOn(Box);
			return;
		}
	}

	// WITH A PIECE ON THE CURSOR A PRESS ANYWHERE IS THE INVENTORY'S: beside the panel it drops the piece, and nobody walks there.
	bPressBeganOnInterface = CursorIsOverInterface() || HoldsAPieceOnTheCursor();
	if (bPressBeganOnInterface)
	{
		// IT IS NOT A MOVE ORDER, AND SINCE ISSUE #831 IT IS NOT NOTHING
		// EITHER. Since issue #853 a left press picks an item up onto the
		// cursor and puts it down again; wearing moved to the right button.
		PressOnTheInventoryScreen();
		return;
	}

	StopMovement();
	FollowTime = 0.0f;
	UpdateCachedDestination();

	// AND A PRESS ON A CREATURE IS AN ATTACK ORDER. Issue #1187, which took the
	// basic attack off its own timer and put it on this button. Remembered here
	// rather than asked again on every frame of the hold, for the reason
	// `bPressBeganOnAnEnemy` records: a creature that steps aside mid-swing must
	// not turn the attack into a walk.
	//
	// IT IS SET WHETHER OR NOT THE TARGET IS IN REACH. Out of reach is a walk
	// followed by a swing, which `UpdatePendingAttack` performs, and it is the
	// same shape a click on a distant dropped item already had.
	//
	// AND SINCE ISSUE #2949 A PRESS BESIDE A CREATURE IS ONE ON IT, and a press on open ground may attack toward the
	// cursor. `PressOnTheWorld` has both.
	PressOnTheWorld();
}

void ACataclysmPlayerController::PressOnTheWorld()
{
	bHeldAttackWasEnded = false; // A new press: what ended the last one does not reach it.
	AActor* Enemy = EnemyAPressMeans();
	PressOnAnEnemy(Enemy);

	bPressAttacksTowardTheCursor = !Enemy && APressOnOpenGroundAttacks() && !ANameIsUnderCursor();
	if (!bPressAttacksTowardTheCursor)
	{
		return;
	}

	// THE PLAYER CHANGED THEIR MIND about whatever they were walking to, as any click elsewhere says. The release used to
	// be what forgot these; the release of this press finishes an attack instead.
	PendingPickup = nullptr;
	PendingObject = nullptr;

	// ON THE PRESS RATHER THAN THE NEXT FRAME, as a press on an enemy in reach swings.
	TrySwing(nullptr);
}

AActor* ACataclysmPlayerController::EnemyAPressMeans() const
{
	if (AActor* Exact = EnemyUnderCursor())
	{
		return Exact;
	}

	// A NAME IS A SMALL TARGET POINTED AT DELIBERATELY, so an item lying beside a creature can still be picked up.
	FVector Floor;
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || ANameIsUnderCursor() || !AimPointUnderCursor(Floor))
	{
		return nullptr;
	}

	// SEARCHED WIDER THAN THE MARGIN AND MEASURED AFTERWARDS. The search is a sphere round a point on the floor, and a
	// capsule's rounded foot curves away from it, so a sphere of the margin itself would miss a body whose side is
	// inside the margin. The margin is along the floor, to the body's near edge, as a click attack's reach is.
	AActor* Nearest = nullptr;
	float NearestCm = PressBesideAnEnemyCm;
	for (AActor* Found : UCataclysmTargeting::FindEnemiesInSphere(
			 GetWorld(), ControlledPawn, Floor, PressBesideAnEnemyCm * 3.0f, /*MaxTargets=*/0))
	{
		const float EdgeCm = UCataclysmTargeting::DistanceToTheBodyEdgeCm(
			FVector::Dist2D(Floor, Found->GetActorLocation()), UCataclysmTargeting::BodyRadiusToward(Found, Floor));
		if (IsClickableEnemy(Found, ControlledPawn) && (Nearest ? EdgeCm < NearestCm : EdgeCm <= NearestCm))
		{
			Nearest = Found;
			NearestCm = EdgeCm;
		}
	}
	return Nearest;
}

bool ACataclysmPlayerController::APressOnOpenGroundAttacks() const
{
	const UCataclysmAbilitySystemComponent* AbilitySystem = GetCataclysmAbilitySystem();
	return AbilitySystem && (bStandStill || !LeftButtonAlsoMoves())
		&& !AbilitySystem->SlotIsASkillTrap(ECataclysmAbilitySlot::BasicAttack)
		&& !AbilitySystem->SlotIsASkillGadget(ECataclysmAbilitySlot::BasicAttack);
}

bool ACataclysmPlayerController::ANameIsUnderCursor() const
{
	return bCursorGivenForTest ? bCursorOnANameForTest
							   : (DropUnderCursor() != nullptr || FloorObjectUnderCursor() != nullptr);
}

void ACataclysmPlayerController::PressOnAnEnemy(AActor* Enemy)
{
	bPressBeganOnAnEnemy = Enemy != nullptr;

	// A NEW PRESS ENDS THE FOLLOW OF THE LAST CLICK, AND A PRESS ON NO ENEMY ENDS THE ATTACK ORDER ITSELF, AT THE
	// PRESS. The owner, 2026-12-09: a click on an enemy follows it until the swing, "a new click elsewhere cancels
	// it". The release used to be where a click elsewhere abandoned the attack; a follow that went on through the hold
	// of that click would have fought its walk for a frame each, so it ends here.
	bFollowTheClickedEnemy = false;
	if (!Enemy)
	{
		PendingAttack = nullptr;
	}

	if (Enemy)
	{
		// WITH THE BASIC ATTACK CONVERTED INTO A SKILL GADGET, A CLICK ON AN ENEMY PLACES OR MOVES ITS GADGET AT THE
		// PLAYER'S FEET AND ORDERS NOTHING. Ruled 2026-10-16 (S15; skill gadgets stack 2, item 2): no swing, and no
		// target, so `UpdatePendingAttack` neither swings nor walks. `bPressBeganOnAnEnemy` stays true, so the hold
		// steers nothing and the release orders no walk. The press is debounced by the ability system until the
		// release. A walk under way was already stopped by `Input_MoveToCursorStarted`, as every click on the world
		// stops one (P4). A slot that is not converted answers false and goes on below as before.
		if (UCataclysmAbilitySystemComponent* Placing = GetCataclysmAbilitySystem())
		{
			// AND WITH IT CONVERTED INTO A SKILL TRAP, THE CLICK PLACES A BASIC TRAP AT THE PLAYER'S FEET AND ORDERS NOTHING,
			// the same way. Ruled 2026-10-21 (traps layer 2, L1). FIRST, because a slot converted both ways makes a trap
			// (T17). The press answers true for a converted slot whatever it placed, so a click its clock refuses (L2)
			// still swings nothing.
			// AIMED AT THE ENEMY CLICKED, which is the way the trap points with nobody near it (2026-12-23).
			const FVector Clicked = Enemy->GetActorLocation();
			if (Placing->PressOfASkillTrapSlot(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack), &Clicked))
			{
				PendingAttack = nullptr;
				return;
			}
			// WITH NO ROOM FOR ANOTHER, EVERY GADGET MOVES TO THE POINT UNDER THE CURSOR, ON EVERY CLICK (V5g, G5).
			FVector Aim;
			if (Placing->PressOfASkillGadgetSlot(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack),
												 AimPointUnderCursor(Aim) ? &Aim : nullptr))
			{
				PendingAttack = nullptr;
				return;
			}
		}

		PendingAttack = Enemy;

		// THE FIRST SWING HAPPENS ON THE PRESS rather than waiting for the next
		// frame, so a click on something already in reach answers immediately.
		TrySwingAt(Enemy);
	}
}

void ACataclysmPlayerController::LetTheNextClickPlaceAgain()
{
	if (UCataclysmAbilitySystemComponent* Releasing = GetCataclysmAbilitySystem())
	{
		Releasing->ReleaseOfASkillGadgetSlot(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack));
		// AND THE NEXT CLICK MAY PLACE A BASIC TRAP AGAIN. Ruled 2026-10-21 (traps layer 2, L1).
		Releasing->ReleaseOfASkillTrapSlot(CataclysmAbilitySlots::Tag(ECataclysmAbilitySlot::BasicAttack));
	}
}

void ACataclysmPlayerController::EndTheHeldAttack()
{
	if (!bPressBeganOnAnEnemy && !bPressAttacksTowardTheCursor)
	{
		// NOTHING IS HELD. A click already let go is an order that stands: its enemy is still walked to and struck.
		return;
	}

	bPressBeganOnAnEnemy = false;
	bPressAttacksTowardTheCursor = false;
	PendingAttack = nullptr;
	bFollowTheClickedEnemy = false;
	LetTheNextClickPlaceAgain();
	bHeldAttackWasEnded = true;
}

void ACataclysmPlayerController::Input_MoveToCursorHeld()
{
	// DECIDED AT THE PRESS AND NOT HERE. A player who presses on a cell and
	// drags the cursor off the panel has still not ordered a move, and asking
	// again each frame would start steering the moment the cursor left the edge.
	if (bPressBeganOnInterface)
	{
		return;
	}

	FollowTime += GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.0f;

	// HOLDING ON A CREATURE KEEPS ATTACKING IT, which is the project owner's
	// decision of 2026-09-02 and what Path of Exile and Last Epoch both do.
	// `UpdatePendingAttack` does the work every frame; there is nothing to do
	// here except refuse to steer, because a player holding the button on an
	// enemy is not driving the character across the floor.
	//
	// AND NOR IS ONE HOLDING IT TO ATTACK TOWARD THE CURSOR, which `UpdatePendingAttack` keeps doing. Issue #2949.
	//
	// NOR ONE WHOSE ATTACK A SCREEN, A PAUSE OR A DEATH ENDED: the rest of that hold is not a walk either.
	if (bPressBeganOnAnEnemy || bPressAttacksTowardTheCursor || bHeldAttackWasEnded)
	{
		return;
	}

	// AND UNDER KEYBOARD MOVEMENT THIS BUTTON DOES NOT STEER AT ALL. Issue
	// #1188: the keys move the character, so the only jobs left for this button
	// are attacking and picking things up.
	if (!LeftButtonAlsoMoves())
	{
		return;
	}

	if (!UpdateCachedDestination())
	{
		return;
	}

	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || bStandStill || PawnCannotWalk())
	{
		return;
	}

	// Held: steer toward the cursor every frame, without pathfinding. This is
	// what makes holding the button feel like driving the character rather than
	// issuing a series of orders.
	const FVector Direction = (CachedDestination - ControlledPawn->GetActorLocation()).GetSafeNormal();
	ControlledPawn->AddMovementInput(Direction, 1.0f, false);
}

void ACataclysmPlayerController::Input_MoveToCursorReleased()
{
	// THE BUTTON IS UP, so the next click on an enemy may place or move the basic attack's gadget again. Ruled
	// 2026-10-16 (skill gadgets stack 2, item 2). FIRST, before any branch returns: the press debounces until this,
	// so without it every later click on an enemy would be swallowed, neither moving the gadget nor swinging. Both
	// the Completed and the Canceled events reach here. Nothing for a player whose basic attack is not converted.
	LetTheNextClickPlaceAgain();

	// THE PRESS BEGAN ON AN OPEN SCREEN, so releasing it finishes nothing in the
	// world. Cleared here and on the Canceled event this is also bound to, so a
	// mapping context change mid-press cannot leave every later click ignored.
	if (bPressBeganOnInterface)
	{
		bPressBeganOnInterface = false;
		FollowTime = 0.0f;
		return;
	}

	// WHILE PAUSED THIS IS NOT THE PLAYER LETTING GO. No action here triggers while paused (`bTriggerWhenPaused` on the
	// asset), so the engine reports a held one completed on the first paused frame, the button still down or not. Read as a
	// release, it would make an attack held on an enemy a click on it, whose order stands, and the character would go on to
	// it after the pause. So the attack ends instead. A button still down when the game runs again is a new press.
	if (IsPaused())
	{
		EndTheHeldAttack();
	}

	// THE PRESS WAS AN ATTACK TOWARD THE CURSOR, so releasing it ends that attack and orders nothing. Issue #2949. And
	// so does the release of a press whose attack was ended while the button was down (`EndTheHeldAttack`).
	if (bPressAttacksTowardTheCursor || bHeldAttackWasEnded)
	{
		bPressAttacksTowardTheCursor = false;
		bHeldAttackWasEnded = false;
		FollowTime = 0.0f;
		return;
	}

	// THE PRESS BEGAN ON A CREATURE, so releasing it finishes an attack order and
	// not a move order. Issue #1187.
	//
	// THE TARGET IS KEPT RATHER THAN CLEARED, which is what makes a click on
	// something out of reach walk to it and swing on arrival -- the behaviour the
	// project owner asked for on 2026-09-02 and the one a click on a distant
	// dropped item already had. `UpdatePendingAttack` carries it from here.
	if (bPressBeganOnAnEnemy)
	{
		bPressBeganOnAnEnemy = false;
		FollowTime = 0.0f;
		// AND THE PLAYER GOES ON FOLLOWING IT UNTIL THE SWING. The owner, 2026-12-09: "one click on an enemy keeps
		// following that enemy until it is in reach and the swing happens". Until then a released click walked to
		// where the creature stood while the button was down, and stood there when it moved.
		//
		// NOT AFTER A PRESS LET GO OF WITH THE STAND-STILL KEY HELD. It attacked from where the player stands, and a walk
		// would otherwise begin by itself when that key is let go of. Issue #2949.
		bFollowTheClickedEnemy = PendingAttack.IsValid() && !bStandStill;
		return;
	}

	// AND UNDER KEYBOARD MOVEMENT A RELEASE ORDERS NO WALK. Issue #1188. The
	// branches below still run, because a click on a dropped item's name is a
	// pick-up in either scheme; only the move order at the end is dropped.
	const bool bMayOrderAWalk = LeftButtonAlsoMoves();

	// Released quickly: treat it as a click and path to the point. Released after
	// a hold: the steering above already happened and there is nothing to add.
	if (FollowTime <= ShortPressThreshold && !bStandStill && !PawnCannotWalk())
	{
		// A CLICK ON A DROP'S NAME IS A PICK-UP AND NOT A MOVE ORDER. That is
		// the project owner's decision of 2026-08-18: "a player sees a drop as a
		// nametag and clicking on it loots the item". This button otherwise only
		// moves, which is its own decision recorded on this class, and the two do
		// not conflict because a name is a small target that the player has to be
		// pointing at deliberately.
		//
		// ONLY ON A SHORT PRESS. Holding the button steers the character, and
		// dragging the cursor across a name on the way past is not a click on it.
		if (ACataclysmDroppedItem* Clicked = DropUnderCursor())
		{
			APawn* ControlledPawn = GetPawn();
			const bool bInReach = ControlledPawn
				&& UCataclysmDropPickup::IsWithinPickupRange(
					ControlledPawn->GetActorLocation(),
					Clicked->GetActorLocation());

			if (bInReach)
			{
				// CLOSE ENOUGH ALREADY. Whether or not it fits, this click is
				// finished; a full inventory leaves the item where it is.
				TakeDrop(Clicked);
				PendingPickup = nullptr;
			}
			else
			{
				// TOO FAR. Walk there and take it on arrival.
				PendingPickup = Clicked;
				UAIBlueprintHelperLibrary::SimpleMoveToLocation(
					this, Clicked->GetActorLocation());
			}

			FollowTime = 0.0f;
			return;
		}

		// A CLICK ON A FLOOR OBJECT'S NAME OPENS ITS CHOICES, the way a click on a drop's name takes it: at once in
		// reach, and after walking there from further off. After the drop, so a drop's name lying over an object's
		// is taken first. Issues #1820 and #41, the choice screen.
		if (ACataclysmFloorObject* Object = FloorObjectUnderCursor())
		{
			const APawn* ControlledPawn = GetPawn();
			if (ControlledPawn && Object->IsWithinReachOf(ControlledPawn->GetActorLocation()))
			{
				OpenChoicePanel(Object);
				PendingObject = nullptr;
			}
			else
			{
				PendingObject = Object;
				UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, Object->GetActorLocation());
			}
			PendingPickup = nullptr;
			FollowTime = 0.0f;
			return;
		}

		// A CLICK ANYWHERE ELSE ABANDONS THE ITEM the player was walking to, and
		// the creature they were walking to attack. They changed their mind, and
		// the walk that follows is a move order rather than the tail of the last
		// one.
		PendingPickup = nullptr;
		PendingAttack = nullptr;
		PendingObject = nullptr;

		// UNDER KEYBOARD MOVEMENT THERE IS NO WALK TO ORDER. Everything above
		// still ran, because a click on a drop's name loots it in either scheme.
		if (bMayOrderAWalk)
		{
			// OVER A TOWN'S DEPTH THERE IS NOTHING TO WALK ON, and a walk ordered there would not begin: the nearest ground
			// to the click instead. The click itself on every other floor.
			LastClickWalkDestination = UCataclysmMovement::NearestGround(
				GetWorld(), CachedDestination, UCataclysmTargeting::BodyRadiusOf(GetPawn()));
			UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, LastClickWalkDestination);
		}
	}

	FollowTime = 0.0f;
}

ACataclysmFloorObject* ACataclysmPlayerController::FloorObjectUnderCursor() const
{
	const ACataclysmHUD* Overlay = Cast<ACataclysmHUD>(GetHUD());
	float X = 0.0f;
	float Y = 0.0f;
	if (!Overlay || !GetMousePosition(X, Y))
	{
		return nullptr;
	}
	return Overlay->FloorObjectUnderPoint(FVector2D(X, Y));
}

void ACataclysmPlayerController::UpdatePendingObject()
{
	ACataclysmFloorObject* Object = PendingObject.Get();
	const APawn* ControlledPawn = GetPawn();
	if (!Object || !ControlledPawn)
	{
		if (!Object)
		{
			PendingObject = nullptr;
		}
		return;
	}
	if (!Object->IsWithinReachOf(ControlledPawn->GetActorLocation()))
	{
		return;
	}
	// ARRIVED: its choices open, and this click is finished. The walk ends here at a thing that cannot be walked into.
	if (FCataclysmPlacedThingRoom::SolidRadiusOf(Object) > 0.0f)
	{
		StopMovement();
	}
	OpenChoicePanel(Object);
	PendingObject = nullptr;
}

UCataclysmChoicePanelWidget* ACataclysmPlayerController::EnsureChoicePanel()
{
	if (!ChoicePanel)
	{
		UClass* PanelClass = ChoicePanelClass.LoadSynchronous();
		if (!PanelClass)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("There is no choice panel to open: %s could not be loaded. Run  python "
						"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
				   *ChoicePanelClass.ToString());
			return nullptr;
		}
		ChoicePanel = CreateWidget<UCataclysmChoicePanelWidget>(this, PanelClass);
	}
	return ChoicePanel;
}

bool ACataclysmPlayerController::WearingQuestionIsOpen() const
{
	return ChoicePanel && ChoicePanel->IsAskingAQuestion() && ChoicePanel->IsInViewport();
}

void ACataclysmPlayerController::AskBeforeWearing(ACataclysmPlayerCharacter* Wearer, int32 CarriedSlot,
												  ECataclysmGearSlot Into)
{
	UCataclysmInventoryComponent* Bag = Wearer ? Wearer->GetInventory() : nullptr;
	const FCataclysmItem* Carried = Bag ? Bag->ItemAt(CarriedSlot) : nullptr;
	UCataclysmChoicePanelWidget* Panel = Carried ? EnsureChoicePanel() : nullptr;
	if (!Panel)
	{
		return;
	}

	// A COPY, because the yes is about this item, and WearAfterConfirming compares the cell with it.
	const FCataclysmItem AskedAbout = *Carried;
	// ABOUT THE SLOT PRESSED, when one was (issue #837, slice 3), and the yes puts it there.
	const FCataclysmThresholdCrossing Crossing =
		UCataclysmWearing::CrossingFor(Bag, Wearer->GetEquipment(), CarriedSlot, 0, Into);
	const FString Name = UCataclysmItemName::NameOf(
		AskedAbout, UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable());

	FCataclysmFloorObjectChoice WearIt;
	WearIt.Key = FName(TEXT("WearPastTheThreshold"));
	WearIt.Label = TEXT("Wear it");

	// THE CONTROLLER IS HELD WEAKLY. The panel can outlive it across a level change, and an answer arriving then
	// does nothing rather than reaching a controller that is gone.
	const TWeakObjectPtr<ACataclysmPlayerController> Asker(this);
	Panel->SetQuestion(
		TEXT("Past the Consumption Threshold"), UCataclysmWearing::ThresholdQuestion(Name, Crossing), {WearIt},
		TEXT("Keep it off"),
		[Asker, CarriedSlot, AskedAbout, Into](FName)
		{
			ACataclysmPlayerController* Controller = Asker.Get();
			ACataclysmPlayerCharacter* Now =
				Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (!Now)
			{
				return;
			}
			ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
			Controller->ReportInventoryPress(Now->WearPastTheThreshold(CarriedSlot, &AskedAbout, Went, Into), CarriedSlot, Into);
		});
	if (!Panel->IsInViewport())
	{
		Panel->AddToViewport();
	}
	ApplyPlayingInputMode();
}

void ACataclysmPlayerController::OpenChoicePanel(ACataclysmFloorObject* Object)
{
	if (!IsValid(Object) || !EnsureChoicePanel())
	{
		return;
	}

	// NOTHING PAUSES, as no screen in the project pauses but the pause screen: the panel sits over the floor while the
	// creatures go on. Esc closes it as its "Leave" does.
	ChoicePanel->SetObject(Object);
	if (!ChoicePanel->IsInViewport())
	{
		ChoicePanel->AddToViewport();
	}
	ApplyPlayingInputMode();
}

void ACataclysmPlayerController::RefreshGroundItemHover()
{
	using Hover = UCataclysmGroundItemHover;

	// WHAT A CLICK WOULD PICK UP, and nothing while the cursor is over the interface.
	ACataclysmDroppedItem* Hovered = CursorIsOverInterface() ? nullptr : DropUnderCursor();
	if (Hover::KindFor(Hovered) == ECataclysmGroundHover::Nothing)
	{
		Hovered = nullptr;
	}

	if (!Hovered)
	{
		if (GroundItemTooltip && GroundItemTooltip->IsInViewport())
		{
			GroundItemTooltip->RemoveFromParent();
		}
		GroundTooltipShows = nullptr;
		return;
	}

	if (!GroundItemTooltip)
	{
		GroundItemTooltip = CreateWidget<UCataclysmGroundItemTooltip>(this, UCataclysmGroundItemTooltip::StaticClass());
		if (!GroundItemTooltip)
		{
			return;
		}
		// NEVER HIT-TESTED, so it cannot take a click or make the cursor read as over the interface.
		GroundItemTooltip->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (!GroundItemTooltip->IsInViewport())
	{
		GroundItemTooltip->AddToViewport();
	}

	// WORKED OUT AGAIN ONLY ON A CHANGE: another drop, or a change to what is worn. The hover must not cost the frame.
	const ACataclysmPlayerCharacter* Hoverer = Cast<ACataclysmPlayerCharacter>(GetPawn());
	UCataclysmEquipmentComponent* Equipment = Hoverer ? Hoverer->GetEquipment() : nullptr;
	const int32 WornChanges = Equipment ? Equipment->ChangeCount() : 0;
	if (Hover::NeedsRebuild(Hovered, GroundTooltipShows.Get(), WornChanges, GroundTooltipShownAtWornChanges))
	{
		// ITS OWN STAND-IN, spawned the first time gear is hovered; see the header.
		if (!GroundStandIn.IsValid() && Hover::KindFor(Hovered) == ECataclysmGroundHover::Gear)
		{
			GroundStandIn = ACataclysmComparisonStandIn::SpawnIn(GetWorld());
		}
		FString Left;
		FString Right;
		Hover::ColumnsFor(Hovered, Equipment, Hoverer ? Hoverer->GetAbilitySystemComponent() : nullptr,
						  GroundStandIn.Get(), Left, Right);
		GroundItemTooltip->Show(Left, Right);
		GroundTooltipShows = Hovered;
		GroundTooltipShownAtWornChanges = WornChanges;
	}

	// BESIDE THE CURSOR, IN PIXELS. The panel's desired size is in the interface's units, so it is scaled to pixels.
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	int32 ViewportX = 0;
	int32 ViewportY = 0;
	if (!GetMousePosition(MouseX, MouseY))
	{
		return;
	}
	GetViewportSize(ViewportX, ViewportY);
	const FVector2D PanelPx = GroundItemTooltip->GetDesiredSize() * UWidgetLayoutLibrary::GetViewportScale(this);
	GroundItemTooltip->SetPositionInViewport(
		Hover::PanelPositionFor(FVector2D(MouseX, MouseY), PanelPx,
								FVector2D(static_cast<double>(ViewportX), static_cast<double>(ViewportY))),
		/*bRemoveDPIScale=*/true);
}

ACataclysmDroppedItem* ACataclysmPlayerController::DropUnderCursor() const
{
	const ACataclysmHUD* Overlay = Cast<ACataclysmHUD>(GetHUD());
	if (!Overlay)
	{
		return nullptr;
	}

	float X = 0.0f;
	float Y = 0.0f;
	if (!GetMousePosition(X, Y))
	{
		// NO CURSOR. A gamepad has none, and binding pick-up to a pad is part of
		// issue #137. Answering nullptr makes the click an ordinary move order.
		return nullptr;
	}

	return Overlay->DropUnderPoint(FVector2D(X, Y));
}

// ---------------------------------------------------------------------------
// The basic attack, which is on this button since issue #1187
// ---------------------------------------------------------------------------

AActor* ACataclysmPlayerController::EnemyUnderCursor() const
{
	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return nullptr;
	}

	// GIVEN BY HAND IN AN AUTOMATION TEST, and asked the same question as what the trace below finds.
	if (bCursorGivenForTest)
	{
		return IsClickableEnemy(CursorEnemyForTest.Get(), ControlledPawn) ? CursorEnemyForTest.Get() : nullptr;
	}

	// BODIES, NOT VISIBILITY. `UpdateCachedDestination` traces on
	// visibility because it wants the piece of floor under the cursor; that
	// trace stops at the ground and would answer with the ground beneath a
	// creature rather than the creature.
	float X = 0.0f;
	float Y = 0.0f;
	FVector From;
	FVector Toward;
	if (!GetMousePosition(X, Y) || (GetHUD() && GetHUD()->GetHitBoxAtCoordinates(FVector2D(X, Y), /*bIsConsumingInput=*/true))
		|| !DeprojectScreenPositionToWorld(X, Y, From, Toward) || !GetWorld())
	{
		return nullptr;
	}
	AActor* Found = FirstBodyAlong(*GetWorld(), From, From + Toward * HitResultTraceDistance);
	return IsClickableEnemy(Found, ControlledPawn) ? Found : nullptr;
}

AActor* ACataclysmPlayerController::FirstBodyAlong(const UWorld& World, const FVector& From, const FVector& To)
{
	TArray<FHitResult> Hits;
	World.LineTraceMultiByObjectType(Hits, From, To, FCollisionObjectQueryParams(ECC_Pawn), FCollisionQueryParams(SCENE_QUERY_STAT(ClickableTrace), /*bTraceComplex=*/false));
	for (const FHitResult& Hit : Hits)
	{
		// A BODY THAT LETS OTHERS THROUGH COVERS NOBODY, as when this was a trace on the pawn channel: a trap worn on the player, who is held under the floor.
		const UPrimitiveComponent* const Body = Hit.GetComponent();
		// A siege weapon's boxes let everybody through and are there to be pointed at.
		if (Body && (Body->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block || Body->ComponentHasTag(FCataclysmSiegeBody::TargetTag)))
		{
			return Hit.GetActor();
		}
	}
	return nullptr;
}

bool ACataclysmPlayerController::AimPointUnderCursor(FVector& OutPoint) const
{
	// AN ENEMY UNDER THE CURSOR FIRST, by the click's own test. Issue #2870: the floor trace below passes through every
	// creature and lands behind it, so the body the player is pointing at is asked for before the floor is.
	if (const AActor* Enemy = EnemyUnderCursor())
	{
		OutPoint = Enemy->GetActorLocation();
		return true;
	}

	if (bCursorGivenForTest)
	{
		OutPoint = CursorFloorForTest;
		return true;
	}

	// AND OTHERWISE THE FLOOR, THE TRACE THE AIM HAS ALWAYS MADE: visibility, against complex collision, the same as
	// `UpdateCachedDestination` places a move order with. Nothing under the cursor is the sky or the space past the
	// floor's edge, and the caller falls back to the character.
	FHitResult Hit;
	if (GetHitResultUnderCursor(ECollisionChannel::ECC_Visibility, /*bTraceComplex=*/true, Hit))
	{
		OutPoint = Hit.Location;
		return true;
	}
	return false;
}

bool ACataclysmPlayerController::IsClickableEnemy(const AActor* Found, const AActor* ControlledPawn)
{
	if (!IsValid(Found) || Found == ControlledPawn)
	{
		return false;
	}

	// AND NOT HIDDEN: a creature beyond the player's sight is hidden by the vision system, and a creature the player
	// cannot see is not one they can click. Issues #1820 and #41.
	if (Found->IsHidden())
	{
		return false;
	}

	// AND NOT AN INACTIVE HEADSTONE in the Death arena, which cannot be hurt and is nobody's target: a click on one is a
	// click on the ground. The coordinating session's ruling, 2026-12-10, for this one creature; the other creatures that
	// are nobody's target still take a click, as they did.
	if (const ACataclysmHeadstoneCharacter* Stone = Cast<ACataclysmHeadstoneCharacter>(Found))
	{
		if (!Stone->IsActive())
		{
			return false;
		}
	}

	// AN ALLY AND A CORPSE ARE BOTH "NOT A TARGET" rather than "a target that
	// cannot be hit", so pointing at either leaves the click as a click on the
	// world. The same two questions `UCataclysmBasicAttack::TargetIsInReach`
	// asks, minus the distance, because reach is not what decides whether the
	// player aimed at something.
	return UCataclysmTargeting::IsHostileTo(Found, ControlledPawn)
		&& !UCataclysmSkillEffects::IsDead(Found);
}

bool ACataclysmPlayerController::TrySwingAt(AActor* Target)
{
	return IsValid(Target) && TrySwing(Target);
}

bool ACataclysmPlayerController::TrySwing(AActor* Target, const bool bOnTheSpot)
{
	APawn* ControlledPawn = GetPawn();
	UCataclysmAbilitySystemComponent* AbilitySystem = GetCataclysmAbilitySystem();
	const UWorld* World = GetWorld();
	if (!ControlledPawn || !AbilitySystem || !World)
	{
		return false;
	}

	// THE SAME GATE THE TIMER USED TO ASK. A stunned or knocked-down character
	// cannot act, and pressing a button does not change that.
	if (!UCataclysmBasicAttack::MaySwing(ControlledPawn))
	{
		return false;
	}

	// A USE NOTHING IS LEFT TO END KEEPS NO ATTACK WAITING, another skill's or the basic attack's own. 2026-12-24.
	AbilitySystem->EndUsesNothingWillEnd(UCataclysmBasicAttack::HandleOf(AbilitySystem));

	// AND NOT WHILE ANOTHER SKILL IS IN USE, OR A PRESS IS SAVED TO FIRE WHEN IT ENDS. The owner, 2026-12-12: "all
	// abilities should be prevented from being used while another ability is in use". The saved press goes first: this
	// function runs before `ProcessAbilityInput` in the frame, so without this a held attack would start each next
	// swing before the saved press could fire (the coordinating session, J4, 2026-12-12). Refused here, the pending
	// attack is asked again next frame.
	if (UCataclysmBasicAttack::WaitsForAnotherSkill(AbilitySystem))
	{
		return false;
	}

	// AN ATTACK TOWARD THE CURSOR ASKS FOR NOTHING IN REACH: it names no target. Issue #2949. Nor does one made on the spot
	// by a player who cannot walk into reach.
	// AND A HOLDER OF FREEFALL SWINGS FROM AFAR, since the swing then first moves them to the nearest enemy (2026-12-22).
	if (Target && !bOnTheSpot && !UCataclysmBasicAttack::TargetIsInReach(
			ControlledPawn, Target,
			UCataclysmBasicAttack::ReachCmOf(AbilitySystem))
		&& !UCataclysmFreefall::BasicAttackWouldMove(AbilitySystem, Target))
	{
		return false;
	}

	// AND NOT FASTER THAN THE WEAPON SWINGS. While the basic attack ran off a
	// repeating timer the weapon's attack speed WAS the interval; a button can
	// be pressed faster than any weapon, so the rate has to be enforced here
	// instead. Issue #1187.
	//
	// THE RATE IS READ FRESH EVERY SWING rather than cached, so swapping a
	// weapon or gaining an attack speed affix takes effect on the next swing
	// rather than on the next possession -- which is what the timer did too.
	const float Now = World->GetTimeSeconds();
	const float Interval = UCataclysmBasicAttack::SecondsBetweenSwingsFor(AbilitySystem);
	if (!UCataclysmBasicAttack::IntervalHasPassed(LastSwingSeconds, Now, Interval))
	{
		return false;
	}

	// AIMED AT THE ENEMY CLICKED, not at the cursor. Ruled 2026-10-16 (P7-b): a held button whose cursor has left the
	// creature still sends every swing at the creature. WITH NO ENEMY NAMED, AT WHERE THE CURSOR POINTS as the swing
	// starts, which `UCataclysmSkillTemplate::AimPoint` reads.
	if (!UCataclysmBasicAttack::Swing(AbilitySystem, Target))
	{
		return false;
	}

	// RECORDED ONLY WHEN A SWING ACTUALLY STARTED. Writing it on every attempt
	// would let a refused activation -- no basic attack granted, or the previous
	// swing still running -- push the next allowed swing further away.
	//
	// AS OF WHEN IT WAS DUE, IF THAT WAS WITHIN THIS FRAME. A swing can only start as a frame begins, so counting the next
	// interval from that frame rounded every interval of a held attack up to a whole number of frames, and the player got
	// less than the stated attack speed: the more, the faster the weapon and the slower the machine. Ruled 2026-12-21: "The
	// stated attack speed is what the player gets." The repeating timer that swung before issue #1187 carried what was left
	// over the same way. A SWING DUE IN AN EARLIER FRAME, because nothing was held or something else kept it waiting, is
	// counted from now, so no swing is ever owed.
	//
	// WITH TWO MILLISECONDS MORE THAN THE FRAME, for the reason `UCataclysmAbilitySystemComponent::NoteSkillUseBegan` gives:
	// an interval of a whole number of frames ends on a frame, and the clock can stand a rounding error short of that end.
	constexpr float RoundingSeconds = 0.002f;
	const float DueAt = LastSwingSeconds + Interval;
	LastSwingSeconds = Now - DueAt <= World->GetDeltaSeconds() + RoundingSeconds ? DueAt : Now;
	return true;
}

void ACataclysmPlayerController::UpdatePendingAttack()
{
	// THE BUTTON IS HELD ON OPEN GROUND, ATTACKING TOWARD THE CURSOR. Issue #2949. No walk is ordered or stopped: under
	// keyboard movement the keys move the character while it attacks.
	if (bPressAttacksTowardTheCursor)
	{
		TrySwing(nullptr);
		return;
	}

	// NOTHING WAS CLICKED, OR IT IS GONE, OR IT HAS DIED, OR IT IS NO ENEMY TO STRIKE NOW: it fights for the player (Dominion and
	// the thrall skills take an enemy; until 2026-12-23 the character kept walking after it and struck nothing), or it is
	// nobody's target for a while, as the Psyker is while it is split. All mean there is nothing left to walk to. A weak pointer
	// answers the second for free. A creature that has died is finished with even though its corpse is an actor for as long
	// as its death clip runs: without this the character would stand over the body swinging at it.
	AActor* Target = PendingAttack.Get();
	if (!Target || UCataclysmSkillEffects::IsDead(Target) || !UCataclysmTargeting::IsHostileTo(Target, GetPawn()))
	{
		const bool bThereWasOne = Target != nullptr || PendingAttack.IsStale();
		PendingAttack = nullptr;
		bFollowTheClickedEnemy = false;

		// AN ATTACK STILL HELD ON IT GOES ON TOWARD THE CURSOR, WHERE A PRESS ON OPEN GROUND ATTACKS, and is one of those from
		// here on: an attack held on open ground goes on too. Where such a press is a walk it ends, so that the character
		// does not set off by itself. Ruled by the coordinating session on 2026-12-21. Issue #2949. `bThereWasOne` keeps out
		// a press that placed the basic attack's trap or gadget, and one whose attack has already ended this way.
		if (bThereWasOne && bPressBeganOnAnEnemy && APressOnOpenGroundAttacks())
		{
			bPressBeganOnAnEnemy = false;
			bPressAttacksTowardTheCursor = true;
			TrySwing(nullptr);
		}
		return;
	}

	const APawn* ControlledPawn = GetPawn();
	UCataclysmAbilitySystemComponent* AbilitySystem = GetCataclysmAbilitySystem();
	if (!ControlledPawn || !AbilitySystem)
	{
		return;
	}

	if (UCataclysmBasicAttack::TargetIsInReach(
			ControlledPawn, Target,
			UCataclysmBasicAttack::ReachCmOf(AbilitySystem))
		|| UCataclysmFreefall::BasicAttackWouldMove(AbilitySystem, Target))
	{
		// CLOSE ENOUGH. Swing whenever the weapon is ready. The target is KEPT
		// rather than cleared, so a held button keeps swinging and a click that
		// arrived after a walk swings on arrival. It is released when the button
		// is, when the creature dies, or when the player orders something else.
		//
		// THE WALK IS ONLY STOPPED IF THIS CODE STARTED IT. Stopping it whenever
		// a target came into reach would cancel a walk the player is giving on
		// the keys, which is issue #1209 pointed the other way: swinging must
		// not take movement away any more than moving takes the swing away.
		if (!bSteeredByAKeyThisFrame)
		{
			StopMovement();
		}
		// THE SWING ENDS THE FOLLOW OF A RELEASED CLICK: "until it is in reach and the swing happens". The target is
		// still kept, so it is swung at again while it stays in reach, as before.
		if (TrySwingAt(Target))
		{
			bFollowTheClickedEnemy = false;
		}
		return;
	}

	// AND A PLAYER WHO STEERS OR STANDS STILL ATTACKS FROM WHERE THEY ARE, toward the cursor, as the same press on open
	// ground does. Ruled by the coordinating session on 2026-12-21; until then the press did nothing. Issue #2949.
	if (bPressBeganOnAnEnemy && (bSteeredByAKeyThisFrame || bStandStill))
	{
		TrySwing(nullptr);
		return;
	}

	// AND SO DOES A PLAYER WHO CANNOT WALK BUT CAN FIGHT, TOWARD THE ENEMY PRESSED ON: one who is pinned, or whom War's
	// Fortify or Fortress roots. No walk into reach is ordered for them below, so until 2026-12-21 the press did nothing for
	// as long as that lasted, 10 seconds for Fortify. Ruled by the coordinating session on that day. Aimed at the enemy
	// wherever the cursor goes next, as a swing at one in reach is. A STUN AND A FEAR ARE REFUSED BY THE SWING ITSELF, and a
	// skill that holds or carries the player keeps it waiting. The target is kept, so the walk begins once they may walk.
	if (bPressBeganOnAnEnemy && PawnCannotWalk())
	{
		TrySwing(Target, /*bOnTheSpot=*/true);
		return;
	}

	// TOO FAR. Walk toward it while the button is down, AND AFTER A RELEASED CLICK UNTIL THE SWING, re-aimed every
	// frame at where it now stands (the owner, 2026-12-09). A move order the player gives afterwards is a new press,
	// which ends the follow and the attack at the press (`PressOnAnEnemy`), so this never overrides one.
	//
	// AND NOT WHILE THE PLAYER IS STEERING. A path issued here would be cancelled
	// by `Input_Move`'s `StopMovement` next frame and re-issued the frame after,
	// which is two systems fighting over the character rather than one answer.
	// The player's own keys win.
	if ((bPressBeganOnAnEnemy || bFollowTheClickedEnemy) && !bSteeredByAKeyThisFrame
		&& !bStandStill && !PawnCannotWalk())
	{
		// TO THE EDGE OF A SIEGE WEAPON, which has no floor under its middle to walk to.
		const ACataclysmSiegeWeaponCharacter* const Weapon = Cast<ACataclysmSiegeWeaponCharacter>(Target);
		const FVector Goal = Weapon && GetPawn() ? Weapon->GroundBefore(GetPawn()->GetActorLocation()) : Target->GetActorLocation();
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, Goal);
		++AttackWalksOrdered;
		LastAttackWalkDestination = Goal;
	}
}

void ACataclysmPlayerController::SteerByAKeyForTest(const FVector2D& Axis)
{
	Input_Move(FInputActionValue(Axis));
}

void ACataclysmPlayerController::UseControlSchemeForTest(UInputMappingContext* Scheme)
{
	DefaultMappingContext = Scheme;
	HoldTheInputConfig();
}

bool ACataclysmPlayerController::LeftButtonAlsoMoves() const
{
	const UInputMappingContext* Context = DefaultMappingContext.Get();
	// THE HELD CONFIGURATION, for `KeyForAbilitySlot`'s reason. The mapping context stays `Get`: the input subsystem
	// holds it once `SetupInputComponent` has added it.
	const UCataclysmInputConfig* Config = HeldInputConfig;
	if (!Context || !Config)
	{
		// NOTHING LOADED YET, OR NOTHING TO LOAD. Answering true is how this
		// button behaved before either scheme existed, so a missing asset does
		// not silently take movement away from the player.
		return true;
	}

	const UInputAction* Move =
		Config->FindNativeAction(CataclysmInputActionNames::Move);
	if (!Move)
	{
		return true;
	}

	for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
	{
		// A GAMEPAD STICK DOES NOT COUNT. Directional movement is on the left
		// stick in BOTH schemes, so counting it would make every scheme look
		// like keyboard movement and no scheme would move on this button.
		if (Mapping.Action == Move && !Mapping.Key.IsGamepadKey())
		{
			return false;
		}
	}

	return true;
}

bool ACataclysmPlayerController::TakeDrop(ACataclysmDroppedItem* Drop)
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn || !IsValid(Drop))
	{
		return false;
	}

	UCataclysmInventoryComponent* Inventory =
		ControlledPawn->FindComponentByClass<UCataclysmInventoryComponent>();
	if (!Inventory)
	{
		// A PAWN WITH NO INVENTORY CANNOT CARRY ANYTHING. Only the player
		// character has one, and only the player clicks.
		return false;
	}

	// BY HAND: the player clicked this drop. Trick or Treat rolls only for such a take.
	if (UCataclysmDropPickup::TakeInto(Inventory, Drop, /*bByHand=*/true))
	{
		return true;
	}

	// A GOLD PILE THE BALANCE REFUSED, which a full bag has nothing to do with. Issue #2742.
	if (Drop->IsGold())
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("'%s' stays on the floor: there is no gold balance to put it in (no character playing, or an "
					"account record that would not read)."),
			   *Drop->DisplayName);
		return false;
	}

	// NO ROOM FOR IT, or pieces beside the bag. Said out loud rather than silently ignored, because from the
	// player's side a click that does nothing is indistinguishable from a click
	// that missed.
	const FString Line = UCataclysmWearing::NoRoomLine(Drop->DisplayName, Inventory);
	UE_LOG(LogCataclysm, Log, TEXT("%s"), *Line);
	if (ACataclysmPlayerCharacter* Taker = Cast<ACataclysmPlayerCharacter>(ControlledPawn))
	{
		Taker->PostNotice(Line);
	}
	return false;
}

void ACataclysmPlayerController::UpdatePendingPickup()
{
	ACataclysmDroppedItem* Drop = PendingPickup.Get();
	if (!Drop)
	{
		// EITHER NOTHING WAS CLICKED OR IT IS GONE. Both mean there is nothing
		// left to walk to, and a weak pointer answers the second for free.
		PendingPickup = nullptr;
		return;
	}

	const APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	if (!UCataclysmDropPickup::IsWithinPickupRange(
			ControlledPawn->GetActorLocation(), Drop->GetActorLocation()))
	{
		// STILL WALKING.
		return;
	}

	// ARRIVED. Taken if it fits; either way this click is finished, so a full
	// inventory does not leave the character trying again every frame.
	TakeDrop(Drop);
	PendingPickup = nullptr;
}

void ACataclysmPlayerController::CollectMaterialsNearby()
{
	const APawn* ControlledPawn = GetPawn();
	UWorld* World = GetWorld();
	if (!ControlledPawn || !World)
	{
		return;
	}

	ACataclysmPlayerCharacter* Wearer =
		Cast<ACataclysmPlayerCharacter>(GetPawn());
	UCataclysmInventoryComponent* Inventory =
		Wearer ? Wearer->GetInventory() : nullptr;
	if (!Inventory)
	{
		return;
	}

	const FVector Standing = ControlledPawn->GetActorLocation();

	// GATHERED BEFORE ANY IS TAKEN. UCataclysmDropPickup::TakeInto destroys
	// the actor it took, and destroying an actor while a TActorIterator is
	// walking the level is not something to rely on.
	//
	// ITERATING EVERY DROP EACH FRAME IS WHAT THE HEADS-UP DISPLAY ALREADY
	// DOES to draw their names, so this adds a second pass over the same small
	// set rather than a new kind of cost.
	//
	// GOLD COMES THE SAME WAY, within the same fifteen metres, and is gathered
	// apart: it goes to the account rather than the bag, and every pile in reach
	// is banked together so the account record is written once. Issue #2742.
	TArray<ACataclysmDroppedItem*> Coming;
	TArray<ACataclysmDroppedItem*> GoldComing;
	for (TActorIterator<ACataclysmDroppedItem> It(World); It; ++It)
	{
		ACataclysmDroppedItem* Drop = *It;
		if (IsValid(Drop)
			&& UCataclysmDropPickup::ComesAutomatically(
				   Drop->IsAQuantity(), Standing, Drop->GetActorLocation(),
				   Drop->bInfested))
		{
			(Drop->IsGold() ? GoldComing : Coming).Add(Drop);
		}
	}

	for (ACataclysmDroppedItem* Drop : Coming)
	{
		UCataclysmDropPickup::TakeInto(Inventory, Drop);
	}

	if (GoldComing.Num() > 0)
	{
		UCataclysmDropPickup::BankGold(World, GoldComing);
	}
}

void ACataclysmPlayerController::Input_Zoom(const FInputActionValue& Value)
{
	WheelTurned(Value.Get<float>());
}

void ACataclysmPlayerController::SetFloorModifierPanelForTest(UCataclysmFloorModifierPanel* Panel)
{
	FloorModifierPanel = Panel; // In the .cpp, where the panel's class is complete.
}

bool ACataclysmPlayerController::FloorListUnderCursor() const
{
	if (bFloorListUnderCursorForTest)
	{
		return true; // `SetFloorListUnderCursorForTest`: a test world has no cursor.
	}
	float X = 0.0f;
	float Y = 0.0f;
	return FloorModifierPanel && GetMousePosition(X, Y) && FloorModifierPanel->CursorIsOverList(FVector2D(X, Y));
}

void ACataclysmPlayerController::WheelTurned(float Notches)
{
	// THE LIST TAKES THE TURN WHEN THE CURSOR IS ON IT AND IT MOVES; a list that fits, or is at that end, leaves the
	// turn to the camera, as before the list could scroll. See the header.
	if (FloorModifierPanel && !IsAMenuScreenOpen() && FloorListUnderCursor()
		&& FloorModifierPanel->ScrollList(Notches))
	{
		return;
	}

	// Only the player character has a camera boom. A pawn possessed for some
	// other reason, such as a cutscene camera, simply has no zoom.
	// Not named Character: AController already has a member by that name, and
	// shadowing it is an error under this project's warning settings.
	if (ACataclysmPlayerCharacter* PlayerPawn = Cast<ACataclysmPlayerCharacter>(GetPawn()))
	{
		PlayerPawn->AddCameraZoom(Notches);
	}
}

void ACataclysmPlayerController::Input_StandStillStarted()
{
	bStandStill = true;

	// Cancel a path already being followed. Without this, holding the modifier
	// stops new movement but the character keeps walking the last route it was
	// given, which reads as the key not working.
	StopMovement();
}

void ACataclysmPlayerController::Input_StandStillReleased()
{
	bStandStill = false;
}

void ACataclysmPlayerController::Input_RevealDropsStarted()
{
	bRevealHiddenDrops = true;
}

void ACataclysmPlayerController::Input_RevealDropsReleased()
{
	bRevealHiddenDrops = false;
}

bool ACataclysmPlayerController::UpdateCachedDestination()
{
	FHitResult Hit;
	if (GetHitResultUnderCursor(ECollisionChannel::ECC_Visibility, /*bTraceComplex=*/true, Hit))
	{
		CachedDestination = Hit.Location;
		return true;
	}

	// The cursor is off the world -- over the sky, or past the floor's edge.
	// Keeping the previous destination is better than moving to the origin.
	return false;
}
