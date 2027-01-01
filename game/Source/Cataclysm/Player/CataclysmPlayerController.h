// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "CataclysmPlayerController.generated.h"

enum class ECataclysmAbilitySlot : uint8;

class ACataclysmDroppedItem;
class FCataclysmPressWatch;
class ACataclysmPlayerCharacter;
class UCataclysmAbilitySystemComponent;
class UCataclysmCharacterCreationWidget;
class UCataclysmCharacterSheetWidget;
class UCataclysmCityScreenWidget;
class UCataclysmEmpireMapWidget;
class UCataclysmEmpireTreeWidget;
class UCataclysmForgeWidget;
class UCataclysmFloorModifierPanel;
class UCataclysmGroundItemTooltip;
class ACataclysmComparisonStandIn;

/**
 * What `ACataclysmPlayerController::ShowFloorModifiers` was last told, and how many times it has been told anything,
 * for a test that cannot read the screen. Issue #1841.
 *
 * ONLY THE LAST CALL, so it never grows during play (ruled 2026-11-01). Set before the local-player check, because a
 * test world has no local player and the panel is never made there.
 */
struct FCataclysmFloorModifiersShown
{
	TArray<FName> RowKeys;
	int32 FloorNumber = 0;
	TMap<FName, FString> LiveCounts;
	FString ScoreLine;
	int32 Calls = 0;
};
class UCataclysmInputConfig;
class UCataclysmInventoryWidget;
class UCataclysmPassiveTreeWidget;
class UCataclysmPauseScreenWidget;
class UInputMappingContext;
struct FInputActionValue;

/**
 * What one press of Esc did. The project owner, 2026-11-24: "Offline and online, pause is a must".
 * `ACataclysmPlayerController::EscapeDoes` decides the first three from two facts; `Refused` is the engine's answer
 * when the game could not be paused. `docs/DECISIONS.md`, 2026-11-24.
 */
enum class ECataclysmEscape : uint8
{
	/**
	 * Screens were open: every one Esc closes was closed, and the pause screen was not put up. In a dungeon a menu screen
	 * held the pause, and closing the last one lets the game run (issue #3204).
	 */
	ClosedScreens,

	/** Nothing was open: the game is paused and the pause screen asked for. */
	Paused,

	/** The game was paused: it runs again and the pause screen is gone. */
	Resumed,

	/** Nothing was open and the game could not be paused: no game mode to ask, on a client, and the log says so. */
	Refused,
};

// THE UNDERLYING TYPE IS PART OF THE DECLARATION for a scoped enum, and it
// has to match CataclysmWearing.h exactly or the two are different types.
// Declared rather than included, because the header is only needed for one
// parameter and including it here would pull the item system into every
// translation unit that knows about the controller.
enum class ECataclysmWearResult : uint8;

// AND THE GEAR SLOT, for the same reason and with the same rule: its underlying
// type matches CataclysmEquipmentComponent.h. AskBeforeWearing's slot, issue
// #837's slice 3.
enum class ECataclysmGearSlot : uint8;

/**
 * The player's controller: it owns input, the cursor, and the movement order.
 *
 * WHAT THE LEFT MOUSE BUTTON DOES, WHICH IS A DESIGN DECISION AND NOT AN
 * ACCIDENT OF THE CODE. It moves, and only moves. It does not fire the basic
 * attack. The design document's combat section says basic attacks are handled
 * automatically, and the ability slot enum says the same, so there is no second
 * job for this button to do and no ground-versus-enemy disambiguation to get
 * wrong. Clicking an enemy walks toward it like clicking anything else.
 *
 * Recorded in docs/DECISIONS.md. The automatic basic attack itself is issue #36
 * and cannot be built yet, because attack speed still has no base value
 * anywhere and therefore has no rate to fire at -- that is issue #120.
 *
 * Holding the button steers continuously toward the cursor; a short press paths
 * to the point clicked. That split is the shape Unreal's own top-down template
 * uses and matches what the genre does.
 */
UCLASS(Config = Game)
class CATACLYSM_API ACataclysmPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ACataclysmPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 * ALSO APPLIES THE SAVED INTERFACE SIZE, when the player given is a local one: a controller that receives its local
	 * player after BeginPlay would otherwise never apply it, and nothing in the tests would show it. A test-world
	 * controller is not local at BeginPlay (measured, 2026-12-16); whether the packaged game's is, the engine source
	 * installed here does not show. SetPlayer rather than ReceivedPlayer, because SetPlayer is the call both routes
	 * make and the engine source that would show ReceivedPlayer's caller is not installed. Applies once per controller
	 * (`ApplySavedInterfaceSize`). Ruled by the coordinating session, 2026-12-16.
	 */
	virtual void SetPlayer(UPlayer* InPlayer) override;

	/**
	 * Treats an automation-test run as the game for `ShouldApplySavedInterfaceSize`, so the one test of the SetPlayer
	 * route can see the size applied. False everywhere else.
	 */
	static bool bTreatTestsAsTheGameForTest;

	/**
	 * Whether BeginPlay applies the saved Interface size: only for a local controller, and NOT WHILE AUTOMATION TESTS
	 * RUN, so a test's result does not depend on what this machine's settings file holds. A size saved at 130% in a
	 * worktree's editor would otherwise put every later test's local controllers at 1.3. A test that needs a size sets
	 * it itself. Ruled by the coordinating session, 2026-12-16.
	 */
	static bool ShouldApplySavedInterfaceSize(bool bLocal, bool bAutomationTesting);

	/**
	 * Records the engine's interface scale for `EndPlay` to put back in the editor, then applies the saved Interface
	 * size (`UCataclysmGameUserSettings`). What BeginPlay does when `ShouldApplySavedInterfaceSize` says so; public so a
	 * test can do it to a controller that is not local. ONCE PER CONTROLLER: a second call, from SetPlayer after
	 * BeginPlay, does nothing, so the scale recorded for EndPlay is the one before the first. False, with nothing done,
	 * when the engine's settings are not the game's class.
	 */
	bool ApplySavedInterfaceSize();
	virtual void SetupInputComponent() override;
	virtual void OnUnPossess() override;

	/**
	 * Shows the dungeon modifiers in force on the floor being walked, or hides
	 * the panel when there are none. Issue #41.
	 *
	 * CALLED BY THE DUNGEON GAME MODE WHENEVER A FLOOR BEGINS, not opened by a
	 * key. A modifier changes the floor the player is standing on, so what it
	 * says has to be on the screen while that floor is played rather than behind
	 * a menu. The panel never takes a click, so it cannot get in the way of
	 * click-to-move.
	 *
	 * CALLED AGAIN WHENEVER A COUNT MOVES, since 2026-09-14, and not only when a
	 * floor begins. A count shown once at floor entry is always the count the
	 * player had before they did anything, which is nothing.
	 *
	 * @param RowKeys     `FCataclysmFloorBrief::Modifiers`. Empty hides the panel
	 * @param FloorNumber counted from 1
	 * @param LiveCounts  what each row is counting now, by row key. Defaulted
	 *                    empty; see `FCataclysmFloorModifierLine::LiveCount`
	 */
	void ShowFloorModifiers(const TArray<FName>& RowKeys, int32 FloorNumber,
							const TMap<FName, FString>& LiveCounts =
								TMap<FName, FString>(),
							const FString& ScoreLine = FString());

	/** What `ShowFloorModifiers` was last told, for a test that cannot read the screen. Issue #1841. */
	const FCataclysmFloorModifiersShown& FloorModifiersShown() const { return LastFloorModifiersShown; }

	/**
	 * Put the game into the one input mode it plays in.
	 *
	 * WHY THIS EXISTS RATHER THAN A CALL PER SCREEN. Issue #1015. Nothing in this
	 * project set an input mode at all: the game booted into whatever the engine
	 * defaults to, and the first screen to open replaced it. Each screen then
	 * built its own mode by hand -- GameAndUI to open, GameOnly to close -- so
	 * closing a screen left the game in `FInputModeGameOnly`, a mode it had never
	 * otherwise run in, and the player could no longer move. Reopening the screen
	 * restored GameAndUI and movement came back, which is what the project owner
	 * observed in a play test on 2026-08-26 and what makes this diagnosable at
	 * all.
	 *
	 * GameAndUI IS THE MODE, AND IT IS NOT A COMPROMISE. This game shows its
	 * cursor permanently -- the constructor sets `bShowMouseCursor` and nothing
	 * turns it off -- and every order a player gives is read off that cursor.
	 * `UpdateCachedDestination` traces under it, `CursorIsOverInterface` and
	 * `InventoryPressTarget` read its position. `FInputModeGameOnly` captures the
	 * mouse permanently and offers no way to say "do not hide or lock the cursor",
	 * which the two options below exist to say.
	 *
	 * CALL THIS, NEVER `SetInputMode` DIRECTLY. One mode in one place is what
	 * stops the next screen reintroducing the same fault, and
	 * `test_one_input_mode.py` fails if a second one appears in the source.
	 */
	void ApplyPlayingInputMode();

	/**
	 * THE ONE PLACE THE GAME SETS AN INPUT MODE, for this controller or any other: the playing mode above, and for a
	 * menu the same mode with the menu focused. `ApplyPlayingInputMode` calls it for this controller; the character
	 * select screen's controller, which is not one of these, calls it for its menu. Issue #1015's one mode in one
	 * place, kept; select-screen step 3a (#753), ruled 2026-10-31.
	 *
	 * IT SAYS WHICH IT ASKED FOR, "Playing" or "Menu", in `OutAskedFor` when given, for a test to read: the engine applies a mode only to a
	 * controller with a game viewport and a local player, and records its name only then, and a test world has neither.
	 * Whether the mode is right is still for a person playing to see.
	 */
	static void ApplyPlayingInputModeTo(APlayerController& Controller, class UUserWidget* MenuToFocus = nullptr,
										FString* OutAskedFor = nullptr);

	/**
	 * Runs after the frame's input has been gathered. This is where a slot press
	 * becomes an ability activation; see ProcessAbilityInput for why it is not
	 * done in the key handler itself.
	 */
	virtual void PostProcessInput(const float DeltaTime, const bool bGamePaused) override;

	/**
	 * Each running frame first sets the engine's pause to what `ApplyThePause` wants, then runs the engine's own frame, so
	 * a menu screen opened by any route pauses a dungeon. Issue #3204.
	 *
	 * THE ENGINE DOES NOT CALL THIS ON A PAUSED FRAME. It only gathers that frame's input, and `PostProcessInput` makes the
	 * same call there, so a menu screen closed by any route -- its own Close button, Esc, `CloseEmpireScreens` when a walk
	 * starts, a console command -- lets the game run again on the next frame. This comment said until 2026-12-21 that this
	 * function ran then too, and a dungeon could stay paused with no screen open.
	 *
	 * THE ENGINE CALLS IT ONLY FOR A CONTROLLER WITH A LOCAL PLAYER, which few automation tests give one (`FLocalInput` in
	 * CataclysmPauseTests.cpp); `tools/tests/test_hooks_no_headless_test_can_drive_still_call_their_jobs.py` pins the call.
	 */
	virtual void PlayerTick(float DeltaTime) override;

	/**
	 * The engine's `pause` console command. The engine's own version switched the engine's pause directly, which
	 * `ApplyThePause` would undo on the next frame. This one does what Esc does with no screen open: it puts the pause
	 * screen up, or takes it down when it is up. Issue #3204.
	 */
	virtual void Pause() override;

	/**
	 * Whether the cursor is over an interface screen that is open right now.
	 *
	 * ASKS THE WIDGET, which knows its own geometry. Answers false when the
	 * screen has never been opened, when it is closed, and when there is no
	 * mouse.
	 *
	 * PUBLIC SINCE ISSUE #740, AND THE SECOND CALLER IS WHY. The heads-up
	 * display has to ask it before describing the creature under the cursor:
	 * without that, a cursor resting on an inventory cell would describe
	 * whatever creature stands behind the panel. It is the same fault this
	 * function was written for -- a click going through an open screen to the
	 * floor behind it, issue #731 -- asked about hovering rather than clicking.
	 */
	bool CursorIsOverInterface() const;

	/**
	 * Shows the map of the current floor if it is hidden, and hides it if it is shown. Issue #2805.
	 *
	 * THE GAME KEEPS RUNNING: the map is drawn over play, as Diablo II's Automap is, and takes no input. On a level with
	 * no dungeon floor it is still toggled, and draws nothing until there is one; the log says so.
	 */
	void ToggleFloorMap();

	/** Whether the player has the floor map shown. `ACataclysmHUD::DrawFloorMap` reads it. */
	bool IsFloorMapShown() const { return bFloorMapShown; }

	/**
	 * Whether a full screen is open over the game: the inventory, the character sheet or its creator, the passive
	 * tree, the skill assignment, or one of the empire's screens. The floor map is not drawn under one. Issue #2805.
	 */
	bool IsAFullScreenOpen() const;

	/**
	 * Whether a menu screen holds the pause: one of `IsAFullScreenOpen`'s eleven, or the test stand-in
	 * (`SetAScreenOpenForTest`). NOT THE FLOOR OBJECT'S CHOICE PANEL, which is a choice made in the world and stays live,
	 * and not the floor map, which is drawn over play. Issue #3204.
	 */
	bool IsAMenuScreenOpen() const { return IsAFullScreenOpen() || bScreenOpenForTest || bInventoryOpenForTest; }

	/** Whether the inventory screen is open: in the viewport, or the test stand-in (`SetInventoryOpenForTest`). */
	bool IsTheInventoryScreenOpen() const;

	/**
	 * WHETHER `InputKey` READS A PRESS ITSELF, BEFORE ENHANCED INPUT: while the game is paused with a menu screen open.
	 * Then the left and right mouse buttons and the six screen keys (I, C, P, K, L, M, or whatever the mapping context in
	 * force puts them on) are read in `InputKey`. The owner, 2026-12-13, on the packaged build: the inventory ignored
	 * every click, "even on a new character", while the passive tree and the character screen took them. Until the
	 * follow-up audit of the same day, this rule covered the inventory's two mouse presses only
	 * (`TakesAPausedInventoryPress`), and a screen's own key could not close it while it held the pause.
	 *
	 * WHY. Since issue #3204 an open menu screen pauses the game in a dungeon. The inventory takes no clicks of its own
	 * (`UCataclysmInventoryWidget` is hit-test invisible); its presses arrive through two Enhanced Input actions,
	 * `IA_MoveToCursor` for the left button and the Heavy ability's for the right, and an input action does not
	 * trigger while the game is paused unless `bTriggerWhenPaused` is set (`InputAction.h`), which
	 * `tools/generate_input_assets.py` never set. The passive tree and the character screen are UMG buttons, which
	 * Slate delivers while paused. So the presses are read here, before Enhanced Input, as Esc is and for the same
	 * reason; the action assets are left as they are.
	 *
	 * ONLY WHILE PAUSED, so a running game reads every key exactly as it did, and no press is acted on twice.
	 */
	static bool TakesAPausedScreenInput(bool bPaused, bool bMenuScreenOpen);

	/**
	 * A press of `Key` while a menu screen holds the pause, if the mapping context in force maps it to one of the six
	 * screen toggles (inventory, character sheet, passive tree, skill assignment, loot filter, empire map): runs that
	 * toggle and answers true. The floor map's key is not among them: the floor map is not drawn under a full screen.
	 */
	bool PressAScreenToggleKey(const FKey& Key);

	/** The skill box on the heads-up bar under the cursor, or `None`. `SetSkillBoxUnderCursorForTest` stands in for it. */
	ECataclysmAbilitySlot SkillBoxUnderCursor() const;

	/**
	 * Whether the world is a dungeon: its game mode is `ACataclysmDungeonGameMode`, the check `ToggleFloorMap` makes. A
	 * client has no game mode, so the answer there is no.
	 */
	bool IsInADungeon() const;

	/**
	 * Whether the game should be paused, from four facts. PAUSED WHILE ANY ONE HOLDS: the pause screen is up, a resumed
	 * walk is held until the first press, or a menu screen is open in a dungeon. The owner, 2026-12-06: "any menu screen
	 * such as inventory/character screens should also pause the game when in a dungeon." Issue #3204. Static, so a test
	 * can ask the rule with no world.
	 */
	static bool PauseIsWanted(bool bThePauseScreenIsUp, bool bAWalkIsHeld, bool bInsideADungeon, bool bAMenuIsOpen);

	/**
	 * Whether a skill may use itself now ("uses itself whenever it is ready", D1-4 and D2-1, the new-code drawbacks'
	 * slice 3, 2026-12-18). Ruled by the coordinating session (Q2): IN A DUNGEON ONLY, at any moment there, in combat or
	 * not; not while paused, not while a full screen is open, not while dead or stunned. Static, so a test can ask the
	 * rule with no world, as `PauseIsWanted` is.
	 */
	static bool AutomaticUseIsAllowed(bool bInADungeon, bool bPaused, bool bAFullScreenIsOpen, bool bDead,
									  bool bStunned);

	/**
	 * Press the key of each slot that uses itself when ready -- the movement skill under D1-4, the ultimate under D2-1
	 * -- when the character holds its flag, `bAllowed` (`AutomaticUseIsAllowed`) and the slot `IsReadyToUse`. THROUGH
	 * `Input_AbilitySlotPressed`, the handler a key calls, so the use does only what a press would (ruled Q-B): it is
	 * paid, waits behind a skill in use as a press does, and aims at the cursor. The key pressed is let go of on the
	 * next call, so the skill is not left held. Called from `PlayerTick`; a test calls it with `bAllowed` in hand.
	 * Returns how many keys it pressed.
	 *
	 * AND FIRST THE ULTIMATE THAT STOPPED A LETHAL HIT (Nothing Stops It, 2026-12-22), whatever `bAllowed` says:
	 * `UCataclysmAbilitySystemComponent::UseTheUltimateOwed`.
	 */
	int32 UseWhatUsesItselfWhenReady(bool bAllowed);

	/**
	 * Sets the engine's pause (`APlayerController::SetPause`) to what `PauseIsWanted` says, and does nothing when it
	 * already matches. THE ONE PLACE THE GAME PAUSES OR RUNS, so a reason ending cannot let the game run while another
	 * still holds it: the pause screen's Resume under an open inventory leaves the game paused, and closing the
	 * inventory then lets it run. `PlayerTick` calls it on a running frame and `PostProcessInput` on a paused one, so it is
	 * asked every frame, and `PressEscape`, `PauseTheGame`,
	 * `ResumeTheGame`, `HoldUntilFirstInput` and `ReleaseTheHold` call it as they finish. True when the game is paused
	 * afterwards. A client cannot pause, so there it stays false.
	 */
	bool ApplyThePause();

	/**
	 * Esc, READ HERE BEFORE ENHANCED INPUT SEES IT, and every other key passed on unchanged. The project owner,
	 * 2026-11-24: "Offline and online, pause is a must". A press runs `PressEscape`; a release or a repeat does
	 * nothing, so holding Esc does not pause and resume over and over.
	 *
	 * NOT AN INPUT ACTION, and that is a judgement with two reasons. The engine calls this from the game viewport
	 * whether or not the world is paused, so Esc reaches it while paused with nothing more to set; an input action
	 * would need `bTriggerWhenPaused` set by `tools/generate_input_assets.py`, which only an editor run can write. And
	 * Esc is the one key a game menu needs that a player should not rebind away. `docs/DECISIONS.md`, 2026-11-24.
	 *
	 * IN PLAY IN EDITOR THE EDITOR TAKES ESC FIRST, for its Stop command, before this is called
	 * (`UGameViewportClient::InputKey` asks the editor's play-world commands before the player controller).
	 * `game/Config/DefaultEditorSettings.ini` moves Stop to Shift+Esc for this project, so Esc reaches the game there.
	 */
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	/** The engine's, with the frame noted for `FCataclysmPressWatch`. The game viewport calls it when it loses the focus. */
	virtual void FlushPressedKeys() override;

	/**
	 * While a resumed walk is held, the view is the camera manager's, whatever its timestamp. Issue #2970's follow-up.
	 *
	 * WHY. `APlayerController::GetPlayerViewPoint` uses the camera manager's view only when its cache's time is above 0
	 * (UE 5.8 PlayerController.cpp lines 1009-1013), and otherwise returns the view target's own location and rotation
	 * (lines 1016-1021): the pawn's centre, facing along the floor. The renderer takes the view's location and rotation
	 * from it (`ULocalPlayer::GetViewPoint`, LocalPlayer.cpp line 716). A resume holds before the level's first frame, so
	 * the world's time is 0, the cache `HoldUntilFirstInput` fills is stamped 0, and the engine ignored it for the whole
	 * hold. The package of a99c644ab logged the camera manager at the top-down camera while the screen showed ground level.
	 *
	 * Otherwise, and always once the hold ends, the engine's own answer.
	 */
	virtual void GetPlayerViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;

	/**
	 * What a press of Esc does, as `InputKey` runs it: what `EscapeDoes` decides from whether a screen is open and
	 * whether the game is paused, done. Public so a test can press it; a test world has no viewport to press from.
	 */
	ECataclysmEscape PressEscape();

	/**
	 * What Esc does, from two facts. WITH THE PAUSE SCREEN UP THE GAME RESUMES, because the pause screen is the one on
	 * top. Otherwise AN OPEN SCREEN CLOSES and the game goes on. Otherwise THE GAME PAUSES. Never `Refused`, which is
	 * the engine's answer and not this rule's. Static, so a test can ask the rule with no screen.
	 *
	 * THE SECOND FACT IS THE PAUSE SCREEN, NOT THE ENGINE'S PAUSE, since issue #3204: a menu screen in a dungeon pauses
	 * the game too, and Esc there must close the screen rather than "resume" a game the screen still holds.
	 */
	static ECataclysmEscape EscapeDoes(bool bAScreenIsOpen, bool bPauseScreenIsUp);

	/**
	 * Pauses the game and puts the pause screen up. Through `APlayerController::SetPause`, the engine's own pause:
	 * the world stops ticking its actors and its timers and its clock stands still (`UWorld::Tick`), so combat,
	 * creature brains, cooldowns, damage over time, ground zones, projectiles and every dungeon timer stop together,
	 * and Slate, which draws and clicks the screen, does not stop. True when the game is paused afterwards; false,
	 * logged, when the game mode refused: none to ask, which a client has.
	 */
	bool PauseTheGame();

	/**
	 * Takes the pause screen down and lets the game run, unless a menu screen open in a dungeon still holds the pause
	 * (`ApplyThePause`). True when the game runs afterwards.
	 */
	bool ResumeTheGame();

	/**
	 * Whether the pause screen is wanted: from `PauseTheGame` until `ResumeTheGame`. Set before the screen is made, as
	 * `ShowFloorModifiers` records what it was told, because a test world has no local player and so no screen.
	 */
	bool IsPauseScreenWanted() const { return bPauseScreenWanted; }

	/** Whether Esc has a screen to close: any full screen (`IsAFullScreenOpen`) or the choice panel. */
	bool HasAScreenEscCloses() const;

	/**
	 * Pauses a walk that has just been resumed from a save, until the player presses a key or a button. Issue #2970.
	 * The project owner, 2026-11-27, verbatim: "it will also need to freeze all of your minions until you press a
	 * button as well. Maybe just make them load in paused?"
	 *
	 * THE GAME'S OWN PAUSE, the one `PauseTheGame` uses (`APlayerController::SetPause`), so creatures, the player's
	 * minions, cooldowns, damage over time and every dungeon timer stop together, with no rule of their own for each.
	 * NO PAUSE SCREEN: the heads-up display draws `HeldUntilFirstInputLine` instead, while `IsHeldUntilFirstInput`.
	 *
	 * THE CAMERA IS UPDATED ONCE BEFORE THE PAUSE (`UpdateCameraManager`), because the engine does not update a camera
	 * while paused and a resume pauses before the level's first tick; without it the hold showed the camera manager's
	 * default view. Issue #2970's follow-up.
	 *
	 * THE HOLD IS RECORDED BEFORE THE PAUSE IS ASKED FOR, as `PauseTheGame` records the pause screen: a world with no
	 * game mode to ask (a client, or a test world) refuses the pause, and the line and the first press still work.
	 * True when the game is paused afterwards. Called by `FCataclysmSaveLoad::CharacterAndRun` when it resumes a walk.
	 */
	bool HoldUntilFirstInput();

	/** Whether a resumed walk is waiting for the player's first press: from `HoldUntilFirstInput` until that press. */
	bool IsHeldUntilFirstInput() const { return bHeldUntilFirstInput; }

	/**
	 * Ends the hold and lets the game run, unless the pause screen is up or a menu screen is open in a dungeon
	 * (`ApplyThePause`). `InputKey` calls it on the first press. True when the game runs afterwards.
	 */
	bool ReleaseTheHold();

	/**
	 * Whether a key event ends the hold. A PRESS OF ANY KEY OR BUTTON: keyboard, mouse button or gamepad button, Esc
	 * included. Not a release or a repeat, not the mouse wheel (a scroll is not a press), and not an analogue axis, whose
	 * events are not presses. Static, so a test can ask the rule with no controller.
	 */
	static bool PressEndsTheHold(const FKey& Key, EInputEvent Event);

	/**
	 * The view as the camera manager holds it, the view target, the pawn's top-down camera and the conditions the
	 * engine's camera update asks, in one line for the log. The package of e0a690c97 still showed the ground-level view
	 * during the hold; these lines are to find out why from the real game.
	 */
	FString DescribeTheView() const;

	/** Logs `DescribeTheView` once per hold, while held; the heads-up display calls it each frame it draws the line. */
	void LogTheHeldViewOnce();

	/** The line the heads-up display draws while the walk is held. */
	static const TCHAR* HeldUntilFirstInputLine() { return TEXT("Press any key or button to resume"); }

	/**
	 * Closes every screen Esc closes, EACH THROUGH WHAT CLOSES IT TODAY: its own toggle, which on an open screen is its
	 * close, so Esc does exactly what the screen's key does (the inventory lets go of what is on the cursor); the
	 * empire's four through `CloseEmpireScreens`, as a walk closes them; and the choice panel through `Close`, which is
	 * its "Leave" and chooses nothing. The floor map is not a screen: it is drawn over play and stays.
	 */
	void CloseEveryScreenEscCloses();

	/**
	 * For automation tests: a screen Esc closes, standing in for the real ones, which a test world cannot put in a
	 * viewport. `CloseEveryScreenEscCloses` clears it. Nothing in the game calls it.
	 */
	void SetAScreenOpenForTest(bool bOpen) { bScreenOpenForTest = bOpen; }

	/**
	 * For automation tests: the inventory screen open, and the cursor over an open screen, standing in for the real
	 * ones, which a test world has no viewport or cursor for. Nothing in the game calls them.
	 */
	void SetInventoryOpenForTest(bool bOpen) { bInventoryOpenForTest = bOpen; }
	void SetCursorOverInterfaceForTest(bool bOver) { bCursorOverInterfaceForTest = bOver; }
	void SetSkillBoxUnderCursorForTest(ECataclysmAbilitySlot Box) { SkillBoxUnderCursorForTest = Box; }

	/**
	 * For automation tests: the floor's modifier panel, and the cursor over its list, standing in for the real ones.
	 * A test world cannot make the panel with `CreateWidget` (#1841) and has no cursor. Nothing in the game calls them.
	 */
	void SetFloorModifierPanelForTest(UCataclysmFloorModifierPanel* Panel);
	void SetFloorListUnderCursorForTest(bool bOver) { bFloorListUnderCursorForTest = bOver; }

	/**
	 * A turn of the mouse wheel, `Input_Zoom`'s whole work.
	 *
	 * THE FLOOR'S MODIFIER LIST FIRST, WHEN THE CURSOR IS ON IT AND IT CAN MOVE, and the camera zoom otherwise. The
	 * panel takes no input of its own -- it must never take a click -- so the wheel is brought to it from here, as the
	 * inventory screen's presses are. Not while a menu screen is open, which is drawn over the panel. 2026-12-14: the
	 * owner could not scroll the panel to its second modifier.
	 *
	 * @param Notches positive is the wheel pushed forward
	 */
	void WheelTurned(float Notches);

	/**
	 * For automation tests: the six screen toggles and `OpenSkillAssignmentOn` count the call and do nothing else, so
	 * a test can see which one a key reached without a screen being made in a world that has no viewport to show it.
	 */
	void SetScreenTogglesOnlyCountedForTest(bool bOnlyCounted) { bScreenTogglesOnlyCountedForTest = bOnlyCounted; }

	/** How many times a screen toggle ran, by its action's name (`CataclysmInputActionNames`), read by tests. */
	int32 ScreenTogglesSeen(const FName& Action) const { return ScreenTogglesCount.FindRef(Action); }

	/** How many times `OpenSkillAssignmentOn` ran, read by tests. */
	int32 SkillBoxOpensSeen() const { return SkillBoxOpensCount; }

	/**
	 * How many presses reached each handler, read by tests: `Input_MoveToCursorStarted` and `Input_AbilitySlotPressed`
	 * (what Enhanced Input delivered), and `PressOnTheInventoryScreen` and `RightPressOnTheInventoryScreen` (what reached
	 * the inventory). They say whether a press arrived, which a test world cannot otherwise see: it has no cursor, so
	 * the press itself finds no cell.
	 */
	int32 MoveToCursorStartsSeen() const { return MoveToCursorStartsCount; }
	int32 AbilityPressesSeen() const { return AbilityPressesCount; }
	/** The same for one slot, asked by `FCataclysmPressWatch` whether a press arrived. */
	int32 AbilityPressesSeenOf(const FGameplayTag& SlotTag) const { return AbilityPressesBySlot.FindRef(SlotTag); }
	/**
	 * What its line says of the keys: how often a press of `Key` came to `InputKey`, and the frame, 0 for never, of the last
	 * flush and of the last `ApplyPlayingInputMode`.
	 */
	int32 KeyPressesHandedIn(const FKey& Key) const { return PressesHandedInByKey.FindRef(Key); }
	uint64 FrameOfTheLastFlush() const { return LastFlushFrame; }
	uint64 FrameOfTheLastInputMode() const { return LastInputModeFrame; }
	int32 InventoryLeftPressesSeen() const { return InventoryLeftPressesCount; }
	int32 InventoryRightPressesSeen() const { return InventoryRightPressesCount; }
	/** Presses of a slot's mouse button that went to a screen and started no skill, each counted once. */
	int32 PressesToAScreenSeen() const { return PressesToAScreen; }

	/**
	 * How many input frames `PostProcessInput` was told the game was paused, read by tests. A test that advances the
	 * controller with `PlayerTick` and a nonzero time never shows Enhanced Input a paused frame; the engine's pause-tick
	 * path (`TickActor` with `LEVELTICK_PauseTick`) does. This says which one a test ran.
	 */
	int32 PausedInputFramesSeen() const { return PausedInputFramesCount; }

	/**
	 * Marks what the player can see of the floor as seen, when the player has entered a new cell or the floor has
	 * been built again. Issue #2805. Runs every frame from `PostProcessInput`; no automation test ticks a player
	 * controller, so `tools/tests/test_hooks_no_headless_test_can_drive_still_call_their_jobs.py` pins the call.
	 */
	void RefreshFloorMapSeen();

	/**
	 * Acts on a LEFT press that landed on the open inventory screen.
	 *
	 * Left picks an item up onto the cursor and puts it down again, so the
	 * grid can be rearranged. Right wears and takes off, which is what left
	 * used to do. Issues #831 and #853.
	 *
	 * WHY THE TWO BUTTONS ARE SPLIT THIS WAY. Path of Exile, Last Epoch and
	 * Diablo all do it, so it is what a player expects without being told, and
	 * `docs/Inventory_Screen_Design.md` settles it for this game.
	 *
	 * HERE RATHER THAN IN THE WIDGET, and that is the arrangement the
	 * screen already had. Nothing in the widget's tree consumes a mouse
	 * event -- see UCataclysmInventoryWidget's header -- so the controller
	 * is what learns about the click, and it already had to ask whether the
	 * press landed on the screen before deciding it was not a move order.
	 * Asking which cell is one more question of the same kind.
	 *
	 * WHAT IT DECIDES IS NOWHERE NEAR HERE. UCataclysmWearing holds the
	 * rule for moving an item between the bag and the body without ever
	 * losing one, and it is covered by automation tests. This function
	 * finds the slot and calls it.
	 */
	void PressOnTheInventoryScreen();

	/**
	 * Acts on a RIGHT press that landed on the open inventory screen.
	 *
	 * Wears what is in a carried cell, or takes a worn piece off into the
	 * bag. This is what a left press did before issue #853.
	 */
	void RightPressOnTheInventoryScreen();

	/**
	 * What a right press on a bag cell does once the cursor has found the cell: wears it through
	 * `UCataclysmWearing::WearFromCarried` with no slot named, asks before the Consumption Threshold, and reports the
	 * press. `RightPressOnTheInventoryScreen` calls it. Public so a test can make that press: a test world has no
	 * viewport, so the cursor finds no cell there. Issue #2982.
	 */
	ECataclysmWearResult RightPressOnCarriedCell(ACataclysmPlayerCharacter* Wearer, int32 Carried);

	/** Whether the inventory is open with a piece on the cursor: every left press is the inventory's then, on the panel or beside it. */
	bool HoldsAPieceOnTheCursor() const;

	/**
	 * What a left press does with the piece on the cursor where it hits no cell and no slot: beside the panel it falls on the floor
	 * in front of the character, on the panel it stays on the cursor. Reports the press. Public for the reason above.
	 */
	ECataclysmWearResult LetGoOfThePiece(ACataclysmPlayerCharacter& Holder);

	/**
	 * The cursor's place on screen and the character it is acting on, or
	 * false when there is no open screen, no cursor or no pawn.
	 *
	 * SHARED BY BOTH BUTTONS RATHER THAN COPIED. A second copy of a
	 * file-local helper in this module is how a name collided with a
	 * neighbouring translation unit and reached `development` despite a full
	 * build, because Unreal's unity build leaves modified files out.
	 */
	bool InventoryPressTarget(FVector2D& OutPoint,
							  ACataclysmPlayerCharacter*& OutWearer) const;

	/**
	 * Says what a press did, when it did not do what was asked.
	 *
	 * SHOWN ON THE SCREEN AND LOGGED, since issue #837's slice 3. Until then it
	 * was only logged, a gap issue #831 recorded: a press that changes nothing
	 * looked exactly like a press that missed. The owner's Q6 of 2026-11-24 had
	 * the last weapon's refusal shown, and every refusal is shown the same way,
	 * above the inventory panel (`UCataclysmInventoryWidget::ShowPressLine`), in
	 * the words `UCataclysmInventoryScreen::PressLineFor` gives. A press that did
	 * what was asked takes the line away.
	 */
	void ReportInventoryPress(ECataclysmWearResult Result) const;

	/** The same for a press that can be refused for want of room: the piece and the gear slot it was about, to name what has no room. */
	void ReportInventoryPress(ECataclysmWearResult Result, int32 CarriedSlot, ECataclysmGearSlot GearSlot) const;

	/**
	 * Asks, on the choice panel, before the item in this carried cell is put on past this tier's Consumption
	 * Threshold, and puts it on only for "Wear it". Issue #2687. The answer goes through
	 * `UCataclysmWearing::WearAfterConfirming`, so a cell that changed while the question was open puts nothing on.
	 *
	 * @param Into  the gear slot a held item was pressed onto (issue #837, slice 3): the question is about that slot
	 *              and the yes wears it there. `ECataclysmGearSlot::Count` for the right press, `Equip`'s choice.
	 */
	void AskBeforeWearing(class ACataclysmPlayerCharacter* Wearer, int32 CarriedSlot, ECataclysmGearSlot Into);

	/**
	 * Whether the question `AskBeforeWearing` opened is on the screen. While it is, a press on the inventory screen
	 * does nothing: the question names one carried cell, and a press that moved the item in it would leave the answer
	 * about a different one. Issue #2687.
	 */
	bool WearingQuestionIsOpen() const;

	/** The choice panel, created the first time it is needed; null, with the reason logged, when it cannot be. */
	class UCataclysmChoicePanelWidget* EnsureChoicePanel();

	/**
	 * Says that a press on the inventory screen did nothing at all, and why.
	 *
	 * THE GAP THIS FILLS. `ReportInventoryPress` above only speaks once a press
	 * has REACHED `UCataclysmWearing` and been refused. Two earlier ways to do
	 * nothing were both silent: a press that could not read a cursor position,
	 * and a press whose position landed in no cell. From a player's side those
	 * two are identical to each other and to a press that was never delivered,
	 * which is why issue #1016 -- "equipping often does nothing on the first
	 * right click" -- could not be turned into a cause by reading the code.
	 *
	 * WHAT IT PRINTS IS CHOSEN TO SEPARATE THE REMAINING CAUSES. The point
	 * itself, and whether the panel test accepted a point the cell test refused.
	 * A press the panel accepts and no cell does means the two hit tests
	 * disagree; a press neither accepts means the cursor is not where the press
	 * thinks it is.
	 *
	 * @param Button       "left" or "right", for the log line
	 * @param Point        the cursor in viewport pixels, zero if none was read
	 * @param bHadTarget   whether a cursor position and a pawn were found at all
	 */
	void ReportPressThatFoundNothing(const TCHAR* Button, const FVector2D& Point,
									 bool bHadTarget) const;

	/**
	 * Which key fires the ability in a slot right now.
	 *
	 * PUBLIC BECAUSE THE SKILL BAR HAS TO LABEL ITS BOXES, and because the answer
	 * is not a constant anybody could write into the interface instead. The
	 * Support slot is on **W** under mouse movement and on **1** under keyboard
	 * movement, because keyboard movement needs W for walking forward --
	 * `tools/generate_input_assets.py` builds the two mapping contexts and says
	 * so where it does it. A label written down anywhere else would be wrong for
	 * half of the players.
	 *
	 * THE FIRST KEY WHEN SEVERAL ARE BOUND. Nothing binds two keys to one slot
	 * today; if something does, a box has room for one label and the first is as
	 * good an answer as any.
	 *
	 * IT DOES NOT LOAD THE INPUT CONFIGURATION. The heads-up display calls this
	 * from its draw pass, and a synchronous asset load there would stall a frame.
	 * It reads the configuration `HoldTheInputConfig` holds; before input has
	 * been set up that is none, which answers with no key and draws an
	 * unlabelled box.
	 *
	 * @param SlotTag a Slot.* tag. Anything else answers no key.
	 * @return the key, or an invalid `FKey` when nothing is bound
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Input")
	FKey KeyForAbilitySlot(FGameplayTag SlotTag) const;

	/** The slot whose key `Key` is, or no tag. */
	FGameplayTag SlotOfKey(const FKey& Key) const;

	/**
	 * Load the input configuration and hold it for as long as this controller lives.
	 *
	 * HELD IN A PROPERTY BECAUSE NOTHING ELSE HOLDS IT. `InputConfig` is a soft pointer, which keeps nothing loaded, and
	 * until 2026-11-27 the loaded configuration was kept only in a local in `SetupInputComponent`. The editor happens
	 * to keep the asset loaded; a packaged game does not, so its first garbage collection, about a minute in, freed
	 * it. From then `KeyForAbilitySlot` answered no key, so a right click over the inventory was sent to the Heavy
	 * skill instead of equipping the item, and the skill bar lost its key letters.
	 *
	 * `SetupInputComponent` calls it; public so a test, whose world has no local player and so sets up no input, can.
	 *
	 * @return the configuration held, or null when none is set or it will not load
	 */
	const UCataclysmInputConfig* HoldTheInputConfig();

	/** The configuration `HoldTheInputConfig` holds, or null before it has run. */
	const UCataclysmInputConfig* GetHeldInputConfig() const { return HeldInputConfig; }

	/**
	 * Opens and closes the character creator.
	 *
	 * THE SAME SHAPE AS THE INVENTORY SCREEN, with one difference that matters:
	 * this screen is a Widget Blueprint rather than a C++ class that builds its
	 * own tree, so it is created from `CharacterCreationScreenClass` below
	 * rather than from a `StaticClass()`. A C++ widget whose whole layout lives
	 * in `BindWidget` properties has no tree of its own and would draw nothing
	 * at all. `docs/DECISIONS.md`, 2026-08-24. Issue #50.
	 *
	 * PUBLIC BECAUSE `Cataclysm.CharacterCreation` CALLS IT, and since
	 * 2026-11-19 that console command is the only way to it inside a level. C
	 * opened it until the project owner gave C to the character sheet (issue
	 * #2770). New characters are made from the front end's New character
	 * screen, `UCataclysmNewCharacterWidget`, which is a different screen and
	 * does not come through here.
	 */
	void ToggleCharacterCreation();

	/**
	 * Opens and closes the passive class tree.
	 *
	 * THE SAME SHAPE AS THE CHARACTER CREATOR ABOVE, and public because
	 * `Cataclysm.PassiveTree` calls it, so a checkout whose input assets
	 * predate the P key can still open the screen. Issue #50.
	 */
	void TogglePassiveTree();

	/**
	 * Opens and closes the empire overview.
	 *
	 * THE SAME SHAPE AS THE TWO ABOVE, and public for the same reason:
	 * `Cataclysm.EmpireMap` calls it, so a checkout whose input assets predate
	 * the M key can still open the screen. Issue #1087.
	 *
	 * THE M KEY CALLS IT TOO, since 2026-11-17 (ruled by the coordinating
	 * session on 2026-11-03: "M opens and closes the empire map"; issue #2733
	 * slice 3), through `Input_ToggleEmpireMap`. The key and the command are one
	 * function, so they cannot behave differently.
	 *
	 * IT STARTS AN EMPIRE RUN WHEN THERE IS NONE, which the console command used
	 * to do itself before calling this. Moved here on 2026-11-17 so the key does
	 * what the command does without copying it: asking for the empire map is
	 * asking for an empire. A character's run, begun when it is made or loaded,
	 * is already there and is left alone.
	 */
	void ToggleEmpireMap();

	/**
	 * Opens the empire overview and leaves it open: refreshed and shown, and never closed by a second call, which
	 * `ToggleEmpireMap` would do. `ACataclysmCapitalGameMode` calls it when the player arrives in the capital. Issue
	 * #2733 slice 2.
	 *
	 * @return whether the screen is shown afterwards; false, logged, when its asset does not load.
	 */
	bool OpenEmpireMap();

	/**
	 * Opens and closes the character sheet.
	 *
	 * THE SAME SHAPE AS THE THREE ABOVE, and public for the same reason:
	 * `Cataclysm.CharacterSheet` calls it, so a checkout whose input assets
	 * predate the C key can still open the screen. Issues #1233 and #50.
	 *
	 * THE C KEY CALLS IT TOO, since 2026-11-19 (ruled by the project owner:
	 * "C opens the sheet"; issue #2770), through `Input_ToggleCharacterSheet`.
	 * The key and the command are one function, so they cannot behave
	 * differently. C opened the character creator until then.
	 */
	void ToggleCharacterSheet();

	/**
	 * Opens the city screen on one city, or closes it if it is already showing
	 * that city.
	 *
	 * IT TAKES A CITY, WHICH THE OTHER FOUR SCREENS DO NOT. There is one
	 * character sheet and one empire overview; there are 25 cities, and which
	 * one is being looked at is the whole content of the screen.
	 *
	 * OPENING IT ON A DIFFERENT CITY WHILE IT IS ALREADY OPEN SWITCHES CITIES
	 * rather than closing it. Clicking a second city on the empire overview
	 * means "show me that one", never "close this".
	 *
	 * `Cataclysm.CityScreen` calls it, and so does clicking a city on the empire
	 * overview. It has no key of its own: a key would have to choose a city, and
	 * clicking one on the empire overview, which M opens since 2026-11-17, is
	 * how a city is chosen. Issue #42.
	 */
	void ToggleCityScreen(int32 CityId);

	/**
	 * Closes the empire overview and the city screen, whichever are open.
	 *
	 * WHAT A WALK BUTTON CALLS once a dungeon has been entered, so the player is
	 * left standing on the floor they walked into rather than behind two screens.
	 * Issue #2715. A screen that is not open is left alone, and the input mode is
	 * the one every screen's closing sets, for the reason issue #1015 recorded.
	 */
	void CloseEmpireScreens();

	/**
	 * Opens and closes the empire upgrade tree screen. Issue #2741 slice 2.
	 *
	 * THE EMPIRE MAP'S "Empire upgrade tree" BUTTON CALLS IT, and so do the screen's own Close button and
	 * `Cataclysm.EmpireTree`. It opens wherever the map opens -- during a walk too, to be read; buying, choosing and
	 * respec are refused there (`UCataclysmGameInstance::EmpireTreeChangeRefusal`). REFRESHED ON EVERY OPENING: points
	 * banked by a clear, a load, or another character of the mode can have moved the tree since it was last open.
	 */
	void ToggleEmpireTree();

	/** Whether the empire upgrade tree screen is open. For the empire map's button and for tests. */
	bool IsEmpireTreeOpen() const;

	/**
	 * Opens and closes the Cataclysmic Forge's screen. The owner's ruling of 2026-11-19, "build it next".
	 *
	 * THE EMPIRE MAP'S "Forge" BUTTON CALLS IT, until the capital's Smith exists, and so does the screen's own Close
	 * button. It opens wherever the map opens -- during a walk too, to be read; every craft is refused there
	 * (`UCataclysmForgeCraft::WalkRefusal`). REFRESHED ON EVERY OPENING: a walk changes what is carried and worn.
	 */
	void ToggleForge();

	/** Whether the forge's screen is open. For tests. */
	bool IsForgeOpen() const;

	/** The forge's screen, or null before it is first opened. For `Cataclysm.ForgeShots`, crafting slice 1. */
	UCataclysmForgeWidget* GetForgeScreen() const;

	/**
	 * Opens and closes the merchant's screen. Issue #48, slice S1, the owner's O5 of 2026-11-22: "Screen from the
	 * empire map". THE FORGE'S SHAPE: the empire map's "Merchant" button calls it, and so does the screen's own Close. It
	 * opens wherever the map opens, during a walk too, to be read; a sale is refused there
	 * (`UCataclysmMerchant::WalkRefusal`). REFRESHED ON EVERY OPENING: a walk changes what is carried.
	 */
	void ToggleMerchant();

	/** Whether the merchant's screen is open. For tests. */
	bool IsMerchantOpen() const;

	/** The merchant's screen, or null before it is first opened. For `Cataclysm.MerchantShots`, crafting slice 5. */
	class UCataclysmMerchantWidget* GetMerchantScreen() const;

	/**
	 * Open the choice panel for this floor object, or show its choices on the panel already open. Called when the
	 * player clicks the object's name in reach, or arrives at it after a click from further off. Issues #1820 and
	 * #41, the choice screen.
	 */
	void OpenChoicePanel(class ACataclysmFloorObject* Object);

	/**
	 * Scale the passive tree view, or fit the whole tree when given nothing.
	 *
	 * THE MOUSE WHEEL AND A DRAG ARE HOW THIS IS MEANT TO BE DRIVEN, and this
	 * exists beside them for the reason every other console command in this
	 * project exists: a person checking one thing quickly should not have to
	 * find the right number of wheel notches, and neither an automation test
	 * nor a script has a wheel.
	 *
	 * @param Notches  positive scales in, negative out, and zero fits the tree
	 */
	void ZoomPassiveTree(float Notches);

	/**
	 * Opens and closes the skill-choice screen: which pool skill goes on which of the six keys. Issue #837 layer 4.
	 *
	 * THE SAME SHAPE AS THE PASSIVE TREE'S, and public for the same reason: `Cataclysm.ChooseSkills` calls it, so a
	 * checkout whose input assets predate the K key can still open the screen (ruled Q1: "K plus
	 * Cataclysm.ChooseSkills"). It opens anywhere, a dungeon included (ruled Q2). Q2 also ruled that it does not pause;
	 * since 2026-12-06 it pauses in a dungeon, as every menu screen does (`ApplyThePause`, issue #3204).
	 */
	void ToggleSkillAssignment();

	/**
	 * The key of the skill box on the player's bar under a point of the screen, or `None`. Issue #837 slice 2, the owner's
	 * Q3: a left press over a box opens the skill screen with that key selected and is neither a move nor a swing
	 * (`Input_MoveToCursorStarted` asks this first). The viewport is the caller's, so a test can ask without one.
	 */
	ECataclysmAbilitySlot SkillBoxKeyAt(const FVector2D& Point, const FVector2D& Viewport) const;

	/**
	 * Opens the skill screen if it is closed, never closing it, and selects `Key` when it is one of the six (the basic
	 * attack's box opens the screen with nothing selected). Issue #837 slice 2. Whether the screen is open after.
	 */
	bool OpenSkillAssignmentOn(ECataclysmAbilitySlot Key);

	/**
	 * Opens and closes the loot filter screen. Issue #2846, slice LF2. The skill-choice screen's shape, and public for
	 * its reason: `Cataclysm.EditLootFilters` calls it, so a checkout whose input assets predate the L key can still
	 * open the screen. In a dungeon it pauses the game, as every menu screen does (`ApplyThePause`, issue #3204).
	 */
	void ToggleLootFilterScreen();

protected:
	/** Every binding in the game, as data. Path set in Config/DefaultGame.ini. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Input")
	TSoftObjectPtr<UCataclysmInputConfig> InputConfig;

	/** The key-to-action mapping. Path set in Config/DefaultGame.ini. */
	UPROPERTY(Config, EditDefaultsOnly, Category = "Cataclysm|Input")
	TSoftObjectPtr<UInputMappingContext> DefaultMappingContext;

	/** `InputConfig`, loaded and held so garbage collection cannot free it while it is read. See `HoldTheInputConfig`. */
	UPROPERTY(Transient)
	TObjectPtr<const UCataclysmInputConfig> HeldInputConfig = nullptr;

	/** How long the move button may be held and still count as a click, in seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Input")
	float ShortPressThreshold = 0.3f;

private:
	UCataclysmAbilitySystemComponent* GetCataclysmAbilitySystem() const;

	//~ Ability input. Neither names an ability; both carry only a Slot.* tag.
	void Input_AbilitySlotPressed(FGameplayTag SlotTag);
	void Input_AbilitySlotReleased(FGameplayTag SlotTag);

	/** The keys `UseWhatUsesItselfWhenReady` pressed and lets go of on its next call. */
	TArray<FGameplayTag> SlotsPressedByThemselves;

	//~ Native input.
	void Input_Move(const FInputActionValue& Value);
	void Input_MoveToCursorStarted();
	void Input_MoveToCursorHeld();
	void Input_MoveToCursorReleased();
	void Input_StandStillStarted();
	void Input_StandStillReleased();

	/** Alt held and let go: show and stop showing the drops the loot filter hides. Issue #2846, slice LF1 (O3). */
	void Input_RevealDropsStarted();
	void Input_RevealDropsReleased();

	/** Mouse wheel. Handed to the pawn, because the camera boom lives there. */
	void Input_Zoom(const FInputActionValue& Value);

	/**
	 * Opens and closes the carried inventory.
	 *
	 * THE CONTROLLER OWNS THE WIDGET, not ACataclysmHUD. It already owns the key
	 * that opens it and the mouse position that has to be tested against it, and
	 * the heads-up display is on its way out: issue #650 deletes it once the
	 * three things it still draws have moved too. Issue #735.
	 *
	 * THE WIDGET IS MADE ON THE FIRST PRESS AND KEPT. Building 48 cells is not
	 * work to repeat every time the screen is opened, and a widget removed from
	 * the viewport costs nothing while it is not there.
	 */
	void Input_ToggleInventory();

	/** The C key's half of it. Calls ToggleCharacterSheet above, as `Cataclysm.CharacterSheet` does. Issue #2770. */
	void Input_ToggleCharacterSheet();

	/** The key's half of it. Calls TogglePassiveTree above. */
	void Input_TogglePassiveTree();

	/** The K key's half of it. Calls ToggleSkillAssignment above. Issue #837 layer 4. */
	void Input_ToggleSkillAssignment();

	/** The L key's half of it. Calls ToggleLootFilterScreen above. Issue #2846, slice LF2. */
	void Input_ToggleLootFilterScreen();

	/** The M key's half of it. Calls ToggleEmpireMap above, as `Cataclysm.EmpireMap` does. Ruled 2026-11-03. */
	void Input_ToggleEmpireMap();

	/** The Tab key's half of it. Calls ToggleFloorMap. Issue #2805. */
	void Input_ToggleFloorMap();

	/** See `IsFloorMapShown`. Hidden when the controller starts. */
	bool bFloorMapShown = false;

	/** The floor and cell the seen cells were last revealed from, and that floor's build then. See `RefreshFloorMapSeen`. */
	TWeakObjectPtr<class ACataclysmDungeonFloor> FloorMapLastFloor;
	FIntPoint FloorMapLastCell = FIntPoint(-1, -1);
	int32 FloorMapLastBuild = -1;

	/**
	 * The four potion keys, 2 to 5. One handler a slot, because a native
	 * action is bound by name with no argument. Each drinks through
	 * `UCataclysmPotions::Drink`, as `Cataclysm.DrinkPotion` does. Issue #806.
	 */
	void Input_DrinkPotion1();
	void Input_DrinkPotion2();
	void Input_DrinkPotion3();
	void Input_DrinkPotion4();

	/** Drink the potion in a slot, 0 to 3, and log a refusal. */
	void DrinkPotion(int32 Slot);

	/** Puts CachedDestination under the cursor. False if the cursor hit nothing. */
	bool UpdateCachedDestination();

	/**
	 * Whether the possessed pawn is under a hard stop and may not act.
	 *
	 * SEPARATE FROM bStandStill, WHICH SUPPRESSES MOVEMENT ONLY. The design
	 * defines a stun as the target being unable to act at all, so this gates
	 * skills as well, and the player did not choose it.
	 *
	 * IT ANSWERS FOR A KNOCKDOWN TOO, which section VI of the design document
	 * puts in the same row of its table as a stun. The name is unchanged because
	 * a stun is still the only one of the two that anything can apply to a
	 * player; see the .cpp.
	 */
	bool IsPawnStunned() const;

	/**
	 * Whether the possessed pawn is pinned and may not travel.
	 *
	 * NOT A HARD STOP AND DELIBERATELY NOT PART OF THE ONE ABOVE. A pinned
	 * character casts, swings and picks up as normal; the one thing it cannot do
	 * is walk. `UCataclysmSkillEffects::ApplyPin` carries the reasoning and issue
	 * #1149 carries the open question behind it.
	 */
	bool IsPawnPinned() const;

	/**
	 * Whether the possessed pawn may not travel, for either reason.
	 *
	 * WHAT EVERY MOVEMENT GATE ASKS. Three input handlers and the per-frame
	 * suppression read this; the one gate that refuses SKILLS reads
	 * `IsPawnStunned` instead, because a pin does not take a skill away.
	 */
	bool PawnCannotWalk() const;

	/**
	 * The drop whose drawn name the cursor is over, or nullptr for none.
	 *
	 * ASKS THE HEADS-UP DISPLAY, because it drew the names and is the only thing
	 * that knows where they landed. A controller with no ACataclysmHUD, or no
	 * mouse at all, answers nullptr and every click stays a move order.
	 */
	ACataclysmDroppedItem* DropUnderCursor() const;

	/** The floor object whose name is under the cursor, or null, as `DropUnderCursor` finds a drop. */
	class ACataclysmFloorObject* FloorObjectUnderCursor() const;

	/**
	 * Shows, moves or hides the ground hover's tooltip for the drop under the cursor. Issue #2807: the bag's tooltip
	 * and comparison for an item on the ground, see `UCataclysmGroundItemHover`. Run every frame from
	 * `PostProcessInput`; the text is worked out again only when `UCataclysmGroundItemHover::NeedsRebuild` says so.
	 *
	 * NOTHING WHILE THE CURSOR IS OVER THE INTERFACE, the inventory screen included, as
	 * `ACataclysmHUD::CreatureUnderCursor` gives nothing then.
	 */
	void RefreshGroundItemHover();

	/**
	 * Takes every crafting material lying near the character. Issue #851.
	 *
	 * RUN EVERY FRAME, beside UpdatePendingPickup, because the character walks
	 * and the drops do not: there is no moment to hook other than arriving
	 * somewhere, and arriving somewhere is what every frame is.
	 *
	 * A FULL BAG STOPS IT AND THAT IS NOT A FAILURE. UCataclysmDropPickup::
	 * TakeInto leaves the drop lying there when it will not fit, so a material
	 * that cannot be carried stays on the floor and is collected later if room
	 * appears. Nothing is destroyed and nothing is retried in a way that
	 * costs anything: the sweep runs anyway.
	 */
	void CollectMaterialsNearby();

	/**
	 * Takes a drop if the character can reach it.
	 *
	 * @return true when the item is now in the inventory and the drop is gone.
	 *         **False when the inventory was full**, which is not a failure and
	 *         not retried: the design says an item that will not fit stays on
	 *         the floor for the player to choose about.
	 */
	bool TakeDrop(ACataclysmDroppedItem* Drop);

public:
	/**
	 * Whether the key that shows hidden drops is held: Alt by default. Issue #2846, slice LF1. The owner's ruling O3 of
	 * 2026-11-22: a drop the loot filter hides stays on the floor, holding Alt shows it, and while shown it can be taken.
	 * `ACataclysmHUD::DrawDropNames` reads it every frame, so a name shown this way is drawn, clicked and hovered as any
	 * other while the key is down.
	 */
	bool IsRevealingHiddenDrops() const { return bRevealHiddenDrops; }

	/** Holds or lets go of the reveal key, exactly as the two key events do, for automation tests. */
	void SetRevealingHiddenDropsForTest(bool bHeld) { bRevealHiddenDrops = bHeld; }

	/**
	 * Whether an actor found under the cursor is an enemy the player may click: a living hostile that is not the
	 * player's own pawn and is not hidden. A creature the vision system hides cannot be clicked: "a label you cannot see
	 * is a label you cannot click". Static so a test can ask it. Issues #1820 and #41.
	 */
	static bool IsClickableEnemy(const AActor* Found, const AActor* ControlledPawn);

	/**
	 * The click's take and the per-frame sweep, exactly as play runs them, for automation
	 * tests. Issues #1820 and #41: Trick or Treat's "clicked pickups only" rests on
	 * `TakeDrop` saying "by hand" and the sweep not, and a test world has no input to click
	 * with. Nothing in the game calls these.
	 */
	bool TakeDropForTest(ACataclysmDroppedItem* Drop) { return TakeDrop(Drop); }
	void CollectMaterialsNearbyForTest() { CollectMaterialsNearby(); }

	/**
	 * The basic attack's swing exactly as play runs it, and when the last one
	 * started, for automation tests. Issue #1515: Follow Through's ruling that
	 * its repeat of a basic attack leaves the swing interval alone is a claim
	 * about `LastSwingSeconds`, which only this swing writes. Nothing in the game
	 * calls these.
	 */
	bool TrySwingAtForTest(AActor* Target) { return TrySwingAt(Target); }
	float LastSwingSecondsForTest() const { return LastSwingSeconds; }

	/**
	 * A press of the left button on this enemy, from the point where `Input_MoveToCursorStarted` has found it under
	 * the cursor, and the button's release, exactly as play runs them, for automation tests. Ruled 2026-10-16 (skill
	 * gadgets stack 2): with the basic attack converted, the click places its gadget and does not swing. A test world
	 * has no cursor to trace, so the press is given its enemy. CALL THE RELEASE ONLY AFTER A PRESS ON AN ENEMY: after
	 * any other press it goes on to the pick-up and the move order, which trace the cursor. Nothing in the game calls
	 * these.
	 */
	void PressOnAnEnemyForTest(AActor* Enemy) { PressOnAnEnemy(Enemy); }
	void ReleaseTheButtonForTest() { Input_MoveToCursorReleased(); }

	/**
	 * How far from an enemy's body, along the floor, a press of the left button still counts as a press on that enemy.
	 * Issue #2949. The owner, 2026-11-26: "it's too strict with where the mouse cursor has to be, so you can't really run
	 * and gun because it just doesn't fire." MEASURED TO THE BODY'S NEAR EDGE, so it is the same margin round a small
	 * creature and a large one; for an ordinary creature, whose body is 48 cm, it is about a metre and a half from the
	 * centre. A judgement to be tuned in play, not a figure read off another game.
	 */
	static constexpr float PressBesideAnEnemyCm = 100.0f;

	/**
	 * A press of the left button on the world, from the point where the interface has been ruled out, exactly as play
	 * runs it, for automation tests: which enemy the press means, and what a press that means none does. Issue #2949. A
	 * test world has no cursor, so give one first with `PointCursorForTest`. And the stand-still key held or let go; a
	 * movement key down for one frame, to be called before that frame, east when no way is given (`Axis` is the keys': X east,
	 * Y north); the control scheme to use, which play takes from
	 * `DefaultMappingContext`; and whether that scheme walks on this button. Nothing in the game calls these.
	 */
	void PressOnTheWorldForTest() { PressOnTheWorld(); }
	void HoldStandStillForTest(bool bHeld) { bHeld ? Input_StandStillStarted() : Input_StandStillReleased(); }
	void SteerByAKeyForTest(const FVector2D& Axis = FVector2D(1.0, 0.0));
	void UseControlSchemeForTest(UInputMappingContext* Scheme);
	bool LeftButtonAlsoMovesForTest() const { return LeftButtonAlsoMoves(); }

	/**
	 * One frame of the clicked attack exactly as `PlayerTick` runs it, the enemy it is for, and the walks toward it it
	 * ordered, for automation tests: a click that follows a creature that moved (the owner, 2026-12-09). A test world
	 * has no navigation mesh, so an ordered walk moves nobody and is read here instead. Nothing in the game calls these.
	 */
	void UpdatePendingAttackForTest() { UpdatePendingAttack(); }
	AActor* PendingAttackForTest() const { return PendingAttack.Get(); }
	int32 AttackWalksOrderedForTest() const { return AttackWalksOrdered; }
	FVector LastAttackWalkDestinationForTest() const { return LastAttackWalkDestination; }

	/**
	 * Where the cursor last pointed, given by hand, and where the last short click on the floor sent the character, for
	 * automation tests: release the button between the two with `ReleaseTheButtonForTest`. Nothing in the game calls these.
	 */
	void SetCachedDestinationForTest(const FVector& Point) { CachedDestination = Point; }
	FVector LastClickWalkDestinationForTest() const { return LastClickWalkDestination; }

	/**
	 * Where a skill this player uses is aimed: the point under the cursor. False when the cursor points at nothing in
	 * the world, and then `UCataclysmSkillTemplate::AimPoint` falls back to the character, whose facing aims the use.
	 * Issue #2870.
	 *
	 * AN ENEMY UNDER THE CURSOR IS AIMED AT ITSELF, at its location, before the floor is asked. WHAT IT FIXES: the floor
	 * trace is on the visibility channel, and the engine's stock `Pawn` and `CharacterMesh` profiles both ignore it, so
	 * a cursor resting on a creature's body passes through it and lands on the floor BEHIND it. The camera looks down at
	 * sixty degrees (`ACataclysmPlayerCharacter`'s boom), so a cursor on a creature's body a metre above the floor lands
	 * about 0.58 m (one metre over the tangent of sixty degrees) beyond its feet, up the screen. For a creature a metre
	 * to the character's left or right on screen that turns the aim about thirty degrees off it, outside the 22.5
	 * either side of the Whip's 45 degree swing; the same creature three metres away is off by about eleven, inside.
	 * That is the owner's "it only hits them if they're on the edge" from the aim's side, beside the cone's own.
	 *
	 * THE SAME TEST THE CLICK ATTACK USES, `EnemyUnderCursor` (bodies, a living hostile that is not hidden),
	 * so a press with the cursor on an enemy aims where a click on it would, which ruling P7-b of 2026-10-16 already
	 * gives the click. An ally, a corpse or the player's own body under the cursor is not an
	 * enemy, and the floor is asked as before.
	 *
	 * NOTHING ELSE CHANGES: no auto-target, no nearest enemy, no lock. With no enemy under the cursor the floor point
	 * is the aim, as it always was, and the character's facing is used only when the cursor points at nothing.
	 */
	bool AimPointUnderCursor(FVector& OutPoint) const;

	/**
	 * What the cursor is over, given by hand for automation tests, which have no cursor to trace: an enemy (or null),
	 * the floor point the visibility trace would answer, and whether a drop's or a floor object's name is there. While
	 * given, `EnemyUnderCursor`, `AimPointUnderCursor` and `ANameIsUnderCursor` read these instead of tracing, and run
	 * their own choices between them unchanged. `ForgetCursorForTest` returns them to tracing. Nothing in the game calls
	 * these. Issues #2870 and #2949.
	 */
	void PointCursorForTest(AActor* Enemy, const FVector& FloorPoint, bool bOnAName = false)
	{
		bCursorGivenForTest = true;
		CursorEnemyForTest = Enemy;
		CursorFloorForTest = FloorPoint;
		bCursorOnANameForTest = bOnAName;
	}
	void ForgetCursorForTest() { bCursorGivenForTest = false; CursorEnemyForTest.Reset(); }

private:
	/** What `PointCursorForTest` gave, read by the functions its comment names while `bCursorGivenForTest` is set. */
	bool bCursorGivenForTest = false;
	bool bCursorOnANameForTest = false;
	TWeakObjectPtr<AActor> CursorEnemyForTest;
	FVector CursorFloorForTest = FVector::ZeroVector;

private:
	/**
	 * What a press of the left button on the world does once it knows the enemy under the cursor, or null for the
	 * floor: remembers whether the press began on an enemy, and on one, places the basic attack's trap or gadget when
	 * that slot is converted (traps layer 2, L1; S15) or else takes it as the target and swings. Split out of
	 * `Input_MoveToCursorStarted` on 2026-10-16 so a test can reach it.
	 */
	void PressOnAnEnemy(AActor* Enemy);

	/**
	 * What a press of the left button on the world does: finds the enemy it means (`EnemyAPressMeans`) and hands it to
	 * `PressOnAnEnemy`, and, when it means none, attacks toward the cursor if this press is one that does. Issue #2949.
	 *
	 * A PRESS ON OPEN GROUND ATTACKS TOWARD THE CURSOR UNDER KEYBOARD MOVEMENT, where it had nothing to do, AND UNDER
	 * MOUSE MOVEMENT WHILE THE STAND-STILL KEY IS HELD, where the design already says "Abilities fire without the
	 * character moving". Under mouse movement without that key it is still a walk. It is the same for every weapon.
	 *
	 * NOT ON A DROP'S OR A FLOOR OBJECT'S NAME, which the release takes or opens as before, and NOT WITH THE BASIC ATTACK
	 * CONVERTED into a skill gadget or trap: ruled 2026-10-16 (S15) and 2026-10-21 (L1), only a press on an enemy places
	 * one.
	 */
	void PressOnTheWorld();

	/**
	 * The enemy a press of the left button means, or null: the one under the cursor; or, with no name of a drop or a
	 * floor object there, the one whose body is nearest the cursor's point on the floor and within `PressBesideAnEnemyCm`
	 * of it. The same creatures as a click on the body accepts (`IsClickableEnemy`). Issue #2949.
	 *
	 * ONLY THE PRESS ASKS IT. A skill on a key is still aimed at the exact point under the cursor
	 * (`AimPointUnderCursor`), so a skill placed on the ground beside an enemy goes where it was pointed.
	 */
	AActor* EnemyAPressMeans() const;

	/** Whether the cursor is on the name of a dropped item or of a floor object. */
	bool ANameIsUnderCursor() const;

private:

	/**
	 * Takes the drop the player clicked, once walking has brought them near it.
	 *
	 * WHY A CLICK ALONE IS NOT ENOUGH. A name can be clicked from anywhere on
	 * screen and the character has to be within
	 * UCataclysmDropPickup::PickupRangeCm to reach it, so a click from further
	 * off is a walk followed by a pick-up. Every game in the genre does this.
	 *
	 * RUNS EVERY FRAME, from PostProcessInput, because arriving is not an event
	 * anything here is told about.
	 */
	void UpdatePendingPickup();

	/** The floor object the player clicked from out of reach: its panel opens on arrival, as a drop is taken. */
	void UpdatePendingObject();

	// ----------------------------------------------------------------------
	// The basic attack, which is on this button since issue #1187
	// ----------------------------------------------------------------------

	/**
	 * The enemy the cursor is over, or null.
	 *
	 * TRACED AGAINST BODIES (`FirstBodyAlong`) rather than on visibility, which is what
	 * `UpdateCachedDestination` uses to place a move order. Visibility stops at
	 * the floor and would answer with a piece of ground under the creature.
	 *
	 * IT REFUSES AN ALLY AND A CORPSE, not only a non-actor, so that pointing at
	 * either is a click on the world rather than a click on a target.
	 */
	AActor* EnemyUnderCursor() const;

public:
	/**
	 * The first body on a line that blocks other bodies, or null. ONLY BODIES: what stops one without being seen, as the blocks of 120 cm before a sack in the
	 * Void's town, does not cover who stands behind it. 2027-01-01.
	 */
	static AActor* FirstBodyAlong(const UWorld& World, const FVector& From, const FVector& To);

private:

	/**
	 * Swing at this target if it is close enough and the weapon is ready.
	 *
	 * @return whether a swing was actually started. False is the ordinary answer
	 *         while walking toward something or between swings, not an error.
	 */
	bool TrySwingAt(AActor* Target);

	/**
	 * Swing if the weapon is ready: at `Target`, once it is in reach, or toward the cursor when `Target` is null, which
	 * asks for nothing in reach. `TrySwingAt` and a press on open ground both come here, so the two swing at one rate and
	 * are refused by the same things. Issue #2949.
	 *
	 * @param bOnTheSpot  swing at `Target` out of reach too, from where the player stands: for one who cannot walk to it
	 */
	bool TrySwing(AActor* Target, bool bOnTheSpot = false);

	/**
	 * Walk toward the enemy the player clicked, and swing on arrival.
	 *
	 * THE SAME SHAPE AS `UpdatePendingPickup` AND FOR THE SAME REASON: a target
	 * can be clicked from anywhere on screen, the character has to be within the
	 * basic attack's reach to hit it, and arriving is not an event anything here
	 * is told about. Runs every frame from `PostProcessInput`.
	 *
	 * AND WHAT A HELD BUTTON DOES WHEN THERE IS NO WALK, all ruled by the coordinating session on 2026-12-21 (issue
	 * #2949): on an enemy out of reach, a player who steers with the keys or holds the stand-still key attacks toward the
	 * cursor from where they are, and one who cannot walk (`PawnCannotWalk`) toward that enemy; and when the enemy dies, the
	 * attack goes on toward the cursor where a press on open ground attacks (`APressOnOpenGroundAttacks`), and ends where it
	 * does not.
	 */
	void UpdatePendingAttack();

	/**
	 * Whether a press on open ground attacks toward the cursor now: under keyboard movement, or with the stand-still key
	 * held, and only while the basic attack is not converted into a skill trap or gadget. Issue #2949. Asked at such a
	 * press, and when the enemy an attack is held on dies.
	 */
	bool APressOnOpenGroundAttacks() const;

	/**
	 * End the attack the held left button is making, whether it began on an enemy or on open ground: nothing more is
	 * swung or followed until the next press. Issue #2949. A click already let go is not a hold, and is left alone.
	 *
	 * SO THE CHARACTER CANNOT GO ON ATTACKING BY ITSELF: a paused frame, the frame a menu screen opens on, the player's
	 * death, and the pawn being let go of. A held skill key is let go of by the first, the third and the last already.
	 * AFTER A PAUSE A BUTTON STILL DOWN IS A NEW PRESS, because the engine reports it as one when the game runs again, and
	 * the attack starts again then, as a held skill key's does. THE WINDOW LOSING FOCUS NEEDS NO CALL: the engine lets go
	 * of every key then (`UInputSettings::bShouldFlushPressedKeysOnViewportFocusLost`, on by default and not changed by
	 * this project), which is a release. NOR DOES A NEW FLOOR OF THE SAME DUNGEON: the button is still down and its
	 * release still arrives. An enemy held on is gone with its floor, which is as good as dead (`UpdatePendingAttack`).
	 */
	void EndTheHeldAttack();

	/** The basic attack's gadget or trap may be placed by a click again, as after the button comes up. */
	void LetTheNextClickPlaceAgain();

	/**
	 * Whether this button moves the character as well as attacking with it.
	 *
	 * TRUE UNDER MOUSE MOVEMENT AND FALSE UNDER KEYBOARD MOVEMENT, and read off
	 * the active mapping context rather than stored as a second setting that
	 * could disagree with it. The question asked is the real one: **does
	 * something other than this button already move the character?** If a key
	 * is bound to directional movement then the answer is yes and this button
	 * only attacks and picks things up.
	 *
	 * GAMEPAD BINDINGS DO NOT COUNT. Directional movement is on the left stick
	 * in both schemes, so counting it would make both schemes look like keyboard
	 * movement and the left mouse button would stop moving anybody.
	 *
	 * NO CONTEXT MEANS TRUE, which is how this behaved before either scheme
	 * existed, so a failure to load an asset does not silently take movement
	 * away.
	 */
	bool LeftButtonAlsoMoves() const;

	/**
	 * The carried inventory screen, once it has been opened at least once.
	 *
	 * A UPROPERTY BECAUSE IT IS A UObject THIS OWNS. Without one nothing keeps
	 * the widget alive between the frame it is removed from the viewport and the
	 * next time the key is pressed, and it would be collected.
	 *
	 * WHETHER IT IS OPEN IS WHETHER IT IS IN THE VIEWPORT, which
	 * UUserWidget::IsInViewport answers. A separate flag here would be a second
	 * record of the same thing.
	 */
	UPROPERTY()
	TObjectPtr<UCataclysmInventoryWidget> InventoryScreen = nullptr;

	/**
	 * Which Widget Blueprint the character creator is.
	 *
	 * A SOFT PATH RESOLVED WHEN THE SCREEN IS FIRST ASKED FOR, rather than a
	 * hard reference found in the constructor. The asset is generated by
	 * `tools/generate_interface_assets.py`, so a checkout that has not run it
	 * does not have one -- and a hard reference to a missing class logs a
	 * warning on every single start of the editor, about a screen nobody has
	 * asked for. This way the complaint arrives when the screen is asked for,
	 * by a key or a console command, and says what to run.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmCharacterCreationWidget> CharacterCreationScreenClass =
		TSoftClassPtr<UCataclysmCharacterCreationWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_CharacterCreation.WBP_CharacterCreation_C")));

	/** The character creator, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<UCataclysmCharacterCreationWidget> CharacterCreationScreen = nullptr;

	/** Which Widget Blueprint the passive tree screen is. Soft, for the reason
	 *  the character creator's is. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmPassiveTreeWidget> PassiveTreeScreenClass =
		TSoftClassPtr<UCataclysmPassiveTreeWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_PassiveTree.WBP_PassiveTree_C")));

	/** The passive tree screen, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<UCataclysmPassiveTreeWidget> PassiveTreeScreen = nullptr;

	/** Which Widget Blueprint the empire upgrade tree screen is. Soft, for the reason the character creator's is.
	 *  Issue #2741 slice 2; `tools/generate_interface_assets.py` makes it. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmEmpireTreeWidget> EmpireTreeScreenClass =
		TSoftClassPtr<UCataclysmEmpireTreeWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_EmpireTree.WBP_EmpireTree_C")));

	/** The empire upgrade tree screen, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<UCataclysmEmpireTreeWidget> EmpireTreeScreen = nullptr;

	/** Which Widget Blueprint the forge's screen is. Soft, for the reason the character creator's is.
	 *  `tools/generate_crafting_screen_assets.py` builds and styles it. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmForgeWidget> ForgeScreenClass =
		TSoftClassPtr<UCataclysmForgeWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_CraftingScreen.WBP_CraftingScreen_C")));

	/** The forge's screen, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<UCataclysmForgeWidget> ForgeScreen = nullptr;

	/** Which Widget Blueprint the merchant's screen is. Soft, for the reason the forge's is. Issue #48, slice S1. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<class UCataclysmMerchantWidget> MerchantScreenClass =
		TSoftClassPtr<class UCataclysmMerchantWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_Merchant.WBP_Merchant_C")));

	/** The merchant's screen, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<class UCataclysmMerchantWidget> MerchantScreen = nullptr;

	/** Which Widget Blueprint the empire overview is. Soft, for the reason
	 *  the character creator's is. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmEmpireMapWidget> EmpireMapScreenClass =
		TSoftClassPtr<UCataclysmEmpireMapWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_EmpireMap.WBP_EmpireMap_C")));

	/** The empire overview, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<UCataclysmEmpireMapWidget> EmpireMapScreen = nullptr;

	/** Which Widget Blueprint the character sheet is. Soft, for the reason
	 *  the character creator's is. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmCharacterSheetWidget> CharacterSheetScreenClass =
		TSoftClassPtr<UCataclysmCharacterSheetWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_CharacterSheet.WBP_CharacterSheet_C")));

	/** The character sheet, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<UCataclysmCharacterSheetWidget> CharacterSheetScreen = nullptr;

	/** Which Widget Blueprint the skill-choice screen is. Soft, for the reason the character creator's is. Issue #837
	 *  layer 4. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<class UCataclysmSkillAssignmentWidget> SkillAssignmentScreenClass =
		TSoftClassPtr<class UCataclysmSkillAssignmentWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_SkillAssignment.WBP_SkillAssignment_C")));

	/** The skill-choice screen, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<class UCataclysmSkillAssignmentWidget> SkillAssignmentScreen = nullptr;

	/** Which Widget Blueprint the loot filter screen is. Soft, for the reason the character creator's is. Issue #2846,
	 *  slice LF2. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<class UCataclysmLootFilterWidget> LootFilterScreenClass =
		TSoftClassPtr<class UCataclysmLootFilterWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_LootFilter.WBP_LootFilter_C")));

	/** The loot filter screen, once it has been opened at least once. */
	UPROPERTY()
	TObjectPtr<class UCataclysmLootFilterWidget> LootFilterScreen = nullptr;

	/** Which Widget Blueprint one city's screen is. Soft, for the reason
	 *  the character creator's is. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmCityScreenWidget> CityScreenClass =
		TSoftClassPtr<UCataclysmCityScreenWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_CityScreen.WBP_CityScreen_C")));

	/**
	 * The city screen, once it has been opened at least once.
	 *
	 * ONE WIDGET FOR ALL 25 CITIES, told which one to show. A widget per city
	 * would be 25 of them holding the same rows.
	 */
	UPROPERTY()
	TObjectPtr<UCataclysmCityScreenWidget> CityScreen = nullptr;

	/** Which Widget Blueprint the choice panel is. Soft, for the reason the character creator's is. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<class UCataclysmChoicePanelWidget> ChoicePanelClass =
		TSoftClassPtr<class UCataclysmChoicePanelWidget>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_ChoicePanel.WBP_ChoicePanel_C")));

	/** The choice panel, once it has been opened at least once. One widget for every floor object, told which. */
	UPROPERTY()
	TObjectPtr<class UCataclysmChoicePanelWidget> ChoicePanel = nullptr;

	/** Which Widget Blueprint the floor's modifier panel is. Soft, for the reason
	 *  the character creator's is. Issue #41. */
	UPROPERTY(EditDefaultsOnly, Category = "Cataclysm|Interface")
	TSoftClassPtr<UCataclysmFloorModifierPanel> FloorModifierPanelClass =
		TSoftClassPtr<UCataclysmFloorModifierPanel>(FSoftObjectPath(
			TEXT("/Game/Interface/WBP_FloorModifiers.WBP_FloorModifiers_C")));

	/**
	 * The floor's modifier panel, once a floor carrying modifiers has been
	 * walked.
	 *
	 * ONE WIDGET FOR EVERY FLOOR, told what the floor carries each time one
	 * begins, for the reason the city screen is one widget for 25 cities.
	 */
	UPROPERTY()
	TObjectPtr<UCataclysmFloorModifierPanel> FloorModifierPanel = nullptr;

	/** The ground hover's tooltip, made the first time a drop is hovered. See `RefreshGroundItemHover`. Issue #2807. */
	UPROPERTY()
	TObjectPtr<UCataclysmGroundItemTooltip> GroundItemTooltip = nullptr;

	/** The drop the ground hover's tooltip was last worked out for, and the equipment's change count then. */
	TWeakObjectPtr<ACataclysmDroppedItem> GroundTooltipShows;
	int32 GroundTooltipShownAtWornChanges = -1;

	/**
	 * The stand-in the ground hover compares with: ITS OWN, spawned by `RefreshGroundItemHover` the first time a piece
	 * of gear is hovered, whether or not the inventory has ever been opened. Transient and hidden
	 * (`ACataclysmComparisonStandIn::SpawnIn`), so it goes with its world: a level change destroys it, this weak
	 * pointer reads null, and the next hover spawns one in the new world. The inventory screen keeps its own the same way.
	 */
	TWeakObjectPtr<ACataclysmComparisonStandIn> GroundStandIn;

	/** See `FloorModifiersShown`. Issue #1841. */
	FCataclysmFloorModifiersShown LastFloorModifiersShown;

	/** Where the last cursor hit landed, in world space. */
	FVector CachedDestination = FVector::ZeroVector;

	/** Where the last short click on the floor sent the character. Read by tests. */
	FVector LastClickWalkDestination = FVector::ZeroVector;

	/**
	 * The drop the player clicked and is walking toward, if any.
	 *
	 * WEAK, because the drop can be destroyed by anything at any time and a
	 * raw pointer would outlive it. Cleared when it is taken, when it goes
	 * away, when the player orders a move somewhere else, and on a stun.
	 */
	TWeakObjectPtr<ACataclysmDroppedItem> PendingPickup;

	/** The floor object the player is walking to after a click from out of reach. Weak, for `PendingPickup`'s reason. */
	TWeakObjectPtr<class ACataclysmFloorObject> PendingObject;

	/**
	 * The enemy the player clicked and is walking toward, if any.
	 *
	 * WEAK, for the reason `PendingPickup` above is: a creature can be killed by
	 * anything at any time. Cleared when it is reached, when it dies, when the
	 * player orders a move somewhere else, and on a movement key press.
	 */
	TWeakObjectPtr<AActor> PendingAttack;

	/**
	 * Whether a released click on `PendingAttack` is still followed: the walk toward it is re-aimed every frame until a
	 * swing starts. The owner, 2026-12-09: "one click on an enemy keeps following that enemy until it is in reach and
	 * the swing happens". Set on the release of a press on an enemy, unless the stand-still key is held then; cleared by a
	 * swing, by any new press (`PressOnAnEnemy`), and when the creature dies or is gone.
	 */
	bool bFollowTheClickedEnemy = false;

	/** How many walks toward `PendingAttack` were ordered, and the last one's destination. Read by tests. */
	int32 AttackWalksOrdered = 0;
	FVector LastAttackWalkDestination = FVector::ZeroVector;

	/**
	 * When the last basic attack swing was started, in world seconds, or was due, for one that was due within the frame it
	 * started in: see the end of `TrySwing`. The next swing's interval is counted from it.
	 *
	 * FAR ENOUGH IN THE PAST THAT THE FIRST SWING IS ALLOWED. A character that
	 * has never swung must not have to wait one interval before its first hit,
	 * and a large negative number says that without a separate "has ever swung"
	 * flag for the two to disagree about.
	 */
	float LastSwingSeconds = -1000.0f;

	/**
	 * True when this press of the button started on an enemy.
	 *
	 * DECIDED AT THE PRESS AND REMEMBERED, the same as `bPressBeganOnInterface`
	 * below and for the same reason: a player who presses on a creature and
	 * drags the cursor off it has ordered an attack, not a walk, and asking
	 * again each frame would turn the attack into a move the moment the creature
	 * stepped aside.
	 *
	 * AND CLEARED WHEN THAT ENEMY DIES, where the attack goes on toward the cursor (`UpdatePendingAttack`): the press is
	 * one on open ground from then on.
	 */
	bool bPressBeganOnAnEnemy = false;

	/**
	 * True while the left button is held after a press on open ground that attacks toward the cursor, or after one on an
	 * enemy that has died since. Issue #2949.
	 * DECIDED AT THE PRESS AND REMEMBERED, for `bPressBeganOnAnEnemy`'s reason: letting go of the stand-still key while
	 * the button is held must not turn the attack into a walk. `UpdatePendingAttack` swings again whenever the weapon is
	 * ready, each time toward where the cursor then points; the button's release ends it, and so does `EndTheHeldAttack`.
	 */
	bool bPressAttacksTowardTheCursor = false;

	/**
	 * True from the moment `EndTheHeldAttack` ends a held attack until the button's release or the next press on the
	 * world. While it is set, the rest of the hold steers nothing and its release orders no walk. Issue #2949.
	 */
	bool bHeldAttackWasEnded = false;

	/** Whether a menu screen was open on the last frame that was not paused, so the frame one opens on can be told. */
	bool bMenuScreenWasOpen = false;

	/**
	 * True when a movement key moved the character this frame.
	 *
	 * SET BY `Input_Move` AND CLEARED AT THE END OF `PostProcessInput`, so it
	 * always describes the frame being processed. The engine runs that function
	 * after the frame's input, which is what makes the ordering work.
	 *
	 * WHAT IT IS FOR. `UpdatePendingAttack` walks the character toward a target
	 * that is out of reach and stops the walk when it arrives. Both of those
	 * fight the player's own keys: a path issued while they are steering is
	 * cancelled by `Input_Move` on the next frame and re-issued on the one after,
	 * and a `StopMovement` on arrival would cancel a walk the player is giving
	 * rather than one this code started. Reading this makes the player's keys win
	 * instead of whichever ran last.
	 */
	bool bSteeredByAKeyThisFrame = false;

	/** How long the move button has been held this press, in seconds. */
	float FollowTime = 0.0f;

	/**
	 * True when this press of the move button started on an open screen.
	 *
	 * DECIDED ONCE AT THE PRESS AND REMEMBERED, rather than tested again on
	 * every frame of the hold. A player who presses on a grid cell and drags the
	 * cursor off the panel has not ordered a move, and testing each frame would
	 * start steering the character the moment the cursor left the edge.
	 *
	 * Cleared on release, and on the cancel that a mapping context change
	 * produces, for the same reason FollowTime is.
	 */
	bool bPressBeganOnInterface = false;

	/**
	 * Ability slots whose current press has already acted on the inventory.
	 *
	 * THE SAME IDEA AS `bPressBeganOnInterface` ABOVE, FOR THE OTHER BUTTON, and
	 * it exists because the two buttons are bound to different trigger events.
	 * The move button reports Started once; `BindAbilityActions` binds an
	 * ability slot to `ETriggerEvent::Triggered`, which fires EVERY FRAME the
	 * button is held. That is right for an ability and wrong for a click.
	 *
	 * WHAT IT COST BEFORE IT EXISTED. Issue #1016: a right press on a carried
	 * item wore it, and the second frame of the same press wore it back off
	 * again. `UCataclysmWearing::WearFromCarried` empties the cell and returns
	 * whatever came off the body to the first free slot, which is usually that
	 * same cell, so each frame swapped the two items over. Whether the player
	 * ended up wearing what they clicked depended on whether they held the
	 * button for an odd or an even number of frames, and the project owner
	 * reported it as "it will often not work on the first try".
	 *
	 * A SET RATHER THAN A BOOL, because two ability slots can be held at once
	 * and only one of them may be over the screen.
	 */
	TSet<FGameplayTag> SlotsAlreadyPressedOnTheInventory;

	/** See `PressesToAScreenSeen`. */
	int32 PressesToAScreen = 0;

	/** Says which press of a skill's key never arrives. A local player's, and none while tests run. */
	TSharedPtr<FCataclysmPressWatch> PressWatch;
	void WatchThePresses();

	/**
	 * True while the stand-still modifier is held. Suppresses movement only.
	 *
	 * Shift means stand still rather than force move. Last Epoch shipped the
	 * opposite and it is the subject of a standing player complaint; Path of
	 * Exile 2 uses shift for attack-in-place. Recorded in docs/DECISIONS.md.
	 */
	bool bStandStill = false;

	/** Whether Alt, the key that shows the drops the loot filter hides, is held. Issue #2846, slice LF1. */
	bool bRevealHiddenDrops = false;

	/** Puts the pause screen in the viewport, made the first time; nothing without a local player, as in a test. */
	void ShowPauseScreen();

	/** Takes the pause screen out of the viewport, if it is in it. */
	void HidePauseScreen();

	/** The pause screen, once the game has been paused at least once. A UPROPERTY so it is kept between pauses. */
	UPROPERTY()
	TObjectPtr<UCataclysmPauseScreenWidget> PauseScreen = nullptr;

	/** See `IsPauseScreenWanted`. */
	bool bPauseScreenWanted = false;

	/** See `IsHeldUntilFirstInput`. Issue #2970. */
	bool bHeldUntilFirstInput = false;

	/** Whether `LogTheHeldViewOnce` has logged during this hold. */
	bool bLoggedTheHeldView = false;

	/** See `SetAScreenOpenForTest`. */
	bool bScreenOpenForTest = false;

	/** See `SetInventoryOpenForTest` and `SetCursorOverInterfaceForTest`. */
	bool bInventoryOpenForTest = false;
	bool bCursorOverInterfaceForTest = false;

	/** See `SetFloorListUnderCursorForTest`. */
	bool bFloorListUnderCursorForTest = false;

	/** Whether the cursor is on the floor modifier panel's list. See `WheelTurned`. */
	bool FloorListUnderCursor() const;

	/** See `MoveToCursorStartsSeen`. */
	int32 MoveToCursorStartsCount = 0;
	int32 AbilityPressesCount = 0;
	TMap<FGameplayTag, int32> AbilityPressesBySlot;

	/** See `KeyPressesHandedIn`. */
	TMap<FKey, int32> PressesHandedInByKey;
	uint64 LastFlushFrame = 0;
	uint64 LastInputModeFrame = 0;
	int32 InventoryLeftPressesCount = 0;
	int32 InventoryRightPressesCount = 0;
	int32 PausedInputFramesCount = 0;

	/** See `SetSkillBoxUnderCursorForTest` and `SetScreenTogglesOnlyCountedForTest`. */
	TOptional<ECataclysmAbilitySlot> SkillBoxUnderCursorForTest;
	bool bScreenTogglesOnlyCountedForTest = false;
	TMap<FName, int32> ScreenTogglesCount;
	int32 SkillBoxOpensCount = 0;

	/** Counts `Action` in `ScreenTogglesSeen`; true when the toggle is to do nothing else (a test's stand-in). */
	bool CountAScreenToggle(const FName& Action);

	/**
	 * The engine's interface scale as it was before `BeginPlay` applied the player's Interface size, put back by
	 * `EndPlay` IN THE EDITOR ONLY. The scale is one value for the whole process: without this, a play session or a
	 * test world that applied 130% would leave the editor's later play sessions, its widget previews and every later
	 * test at 130%. A packaged game keeps the size it applied. Negative when nothing was applied.
	 */
	float InterfaceScaleBeforePlay = -1.0f;
};
