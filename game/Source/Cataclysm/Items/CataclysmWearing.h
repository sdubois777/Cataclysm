// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "CataclysmWearing.generated.h"

class UCataclysmInventoryComponent;
class UWorld;

/** What taking an item out of the bag and putting it on, or the reverse, did. */
UENUM(BlueprintType)
enum class ECataclysmWearResult : uint8
{
	/** It went on and nothing came off. */
	Worn				UMETA(DisplayName = "Worn"),

	/** It went on and what came off is now carried. */
	Swapped				UMETA(DisplayName = "Worn, and what came off is carried"),

	/** It came off and is now carried. */
	TakenOff			UMETA(DisplayName = "Taken off"),

	/** That carried slot is empty, or holds a crafting material. */
	NothingToWear		UMETA(DisplayName = "Nothing there to wear"),

	/** That gear slot is empty. */
	NothingWorn			UMETA(DisplayName = "Nothing worn there"),

	/** Its base names no slot this character has. */
	CannotBeWorn		UMETA(DisplayName = "It goes in no slot"),

	/**
	 * Refused, because carrying out the change would have destroyed an item.
	 *
	 * NOT A FAILURE OF THE BAG BEING FULL AS SUCH. A change of pieces of one size
	 * works with a full bag, because the cells the item came out of are free by
	 * then. This is the case where what comes off finds no place -- two one-handed
	 * weapons, or a two-handed one for a dagger -- and the design's rule that an
	 * item which will not fit stays where it is rather than vanishing.
	 */
	NoRoomInTheBag		UMETA(DisplayName = "No room in the bag"),

	/** One of the two components was missing. */
	NothingToWorkWith	UMETA(DisplayName = "Nothing to work with"),

	// ADDED AT THE END RATHER THAN BESIDE WHAT THEY RESEMBLE, so every value
	// above keeps the number it had. Issue #853. (TheLastWeapon, removed by
	// issue #2983, sat above NothingToWorkWith, so every value from there on
	// moved down one. Nothing stores these numbers: no save, no asset.)

	/** It is on the cursor now, and still in its slot. */
	PickedUp			UMETA(DisplayName = "Picked up"),

	/** It lies there now, on cells that were free. */
	PutDown				UMETA(DisplayName = "Put down"),

	/** It lies there now, and the one piece that did is on the cursor. */
	Exchanged			UMETA(DisplayName = "Put down, and what lay there is held"),

	/** That cell is empty, so there is nothing there to pick up. */
	NothingToPickUp		UMETA(DisplayName = "Nothing there to pick up"),

	/** Asked to put something down with nothing on the cursor. */
	NothingHeld			UMETA(DisplayName = "Nothing is being held"),

	/** Asked to pick something up while already holding something. */
	AlreadyHolding		UMETA(DisplayName = "Something is already held"),

	// ADDED AT THE END AGAIN, for issue #1190, so every value above keeps the
	// number it had.

	/** It is out of the bag and lying on the floor. */
	Dropped				UMETA(DisplayName = "Dropped on the floor"),

	/** That carried slot is empty, so there is nothing there to drop. */
	NothingToDrop		UMETA(DisplayName = "Nothing there to drop"),

	/**
	 * The floor refused the item, so it is still in the bag.
	 *
	 * THE ONLY RESULT HERE THAT MEANS THE WORLD SAID NO rather than the rules
	 * did. A drop is spawned with AlwaysSpawn, so reaching this needs a world
	 * that is missing or shutting down. It exists because the alternative is
	 * emptying the slot first and then finding there is nowhere to put the item,
	 * which destroys it -- the one thing this whole class exists to prevent.
	 */
	TheFloorRefusedIt	UMETA(DisplayName = "It could not be put on the floor"),

	// ADDED AT THE END AGAIN, for issue #2687, so every value above keeps the
	// number it had.

	/**
	 * Not put on, and nothing moved: wearing it would take the Worn Residue
	 * from below this tier's Consumption Threshold to at or past it, and the
	 * player has not yet said yes. `WearAfterConfirming` is how they do.
	 */
	WouldCrossConsumptionThreshold	UMETA(DisplayName = "Past the Consumption Threshold; not yet confirmed"),

	/**
	 * Not put on, and nothing moved: the carried slot no longer holds the item
	 * the player was asked about, because the bag changed while the question
	 * was open.
	 */
	NoLongerThere		UMETA(DisplayName = "It is no longer where it was"),

	/** Not put down, and still held: two or more pieces lie there, or part of it would be outside the bag. Issue #880. */
	DoesNotFitThere		UMETA(DisplayName = "It does not fit there"),
};

/**
 * What putting one carried item on would do to the Worn Residue, against this
 * tier's Consumption Threshold. Issue #2687.
 */
struct FCataclysmThresholdCrossing
{
	/** The Worn Residue now. */
	float Now = 0.0f;

	/** The Worn Residue once it is on, counting whatever would come off. */
	float After = 0.0f;

	/** This tier's Consumption Threshold. */
	float Threshold = 0.0f;

	/** The difficulty tier the threshold is for. */
	int32 Tier = 1;

	/**
	 * Whether the wearer is a character that does not carry the Consumption mark. False for a wearer that is no
	 * character, which has no mark to carry. Issue #2693.
	 */
	bool bUnmarked = false;

	/** Whether this is a practice fight, which costs no run (`UCataclysmKeptCampaign::IsKeptIn`). */
	bool bPracticeFight = false;

	/**
	 * Whether the player is asked: below the threshold now, and at or past it
	 * once it is on. ONLY THE CROSSING ASKS, a reading of the design's "would
	 * take Worn Residue to or past the threshold" ruled on 2026-11-01: a character
	 * already past it is not asked again at every equip, and an equip that
	 * brings it back below is never asked about.
	 *
	 * AND A CHARACTER PAST THE THRESHOLD WITH NO MARK IS ASKED AT THE NEXT THING THAT RAISES ITS RESIDUE. Issue #2693. A
	 * character its double killed keeps its residue and loses its mark, so it stands past the threshold already, and
	 * without this it could put on any amount more and never be asked, marked or hunted again. A marked character is
	 * asked nothing more, and neither is anybody about a change that lowers the residue or leaves it as it was.
	 * The hundredth is for two sums of the same residues added in another order.
	 */
	bool Crosses() const { return After >= Threshold && (Now < Threshold || (bUnmarked && After > Now + 0.01f)); }
};

/**
 * Moving an item between the bag and what is worn, without ever losing one.
 *
 * WHY THIS IS ITS OWN CLASS. Two things ask for it and they must not disagree:
 * the `Cataclysm.Equip` console command added with the equipment slots in issue
 * #828, and a click on the inventory screen's gear panel, issue #831. The first
 * version had the whole rule written inside the console command, so the screen
 * would have had a second copy of a rule whose failure mode is a destroyed item.
 *
 * NOTHING HERE TOUCHES A WIDGET, so all of it is covered by ordinary automation
 * tests. That matters more than usual: the automation command in
 * `tools/unreal_build.py` passes `-nullrhi` and no test in this project can watch
 * a widget draw (issue #559), so a rule left inside the screen is a rule nothing
 * checks.
 *
 * THE ONE RULE WORTH STATING TWICE. **An item is never destroyed.** Every path
 * below either completes, leaving every item either worn or carried, or changes
 * nothing at all. `UCataclysmInventoryComponent::AddItem` answers where an item
 * went rather than assuming it went anywhere, and every use of it here reads
 * that answer.
 */
UCLASS()
class CATACLYSM_API UCataclysmWearing : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Take the item out of a carried slot and put it on.
	 *
	 * Whatever comes off goes into the bag, in the first free place, the cells
	 * the item leaves among them; so a change of pieces of one size always has
	 * somewhere to put the old piece even when the bag was full.
	 *
	 * WHEN SOMETHING THAT WOULD COME OFF FINDS NO PLACE, nothing moves: two
	 * weapons for one, or a two-handed weapon for a dagger. It is refused before
	 * anything moves rather than half-done and rolled back: a rollback has its
	 * own failure modes and this has one honest answer.
	 *
	 * ASKED FIRST WHEN IT WOULD CROSS THE CONSUMPTION THRESHOLD. Issue #2687.
	 * Unless the player has already said yes, an item that would take the Worn
	 * Residue from below this tier's threshold to at or past it is not put on,
	 * and the answer is WouldCrossConsumptionThreshold with nothing moved. The
	 * caller asks the player, and `WearAfterConfirming` puts it on. Every equip
	 * the player chooses comes through here; see `EquipInto`'s header for the
	 * ones that do not ask.
	 *
	 * WEARING THE ITEM ON THE CURSOR TAKES IT OFF THE CURSOR. Ruled 2026-11-02
	 * under issue #878. The hold is a piece's number, and what comes off takes
	 * the first free number -- often the one just emptied -- so a hold left in
	 * place would put that piece on the cursor. Wearing any other item leaves
	 * the hold alone, and so does every refusal.
	 *
	 * A SLOT CAN BE NAMED, `Into`, AND IT IS THEN THE ONLY SLOT. Issue #837, slice 3: a held item pressed onto a
	 * gear slot. `Equip`'s own choice is not asked, so with every ring slot full the ring pressed onto replaces
	 * the one pressed and not the one `UCataclysmGearSlots::SlotToReplace` names (the coordinating session's
	 * ruling of 2026-11-24). An item that does not go in that slot is refused as CannotBeWorn before anything moves. Every other check above
	 * is the same, and the threshold question is about that slot.
	 *
	 * @param OutSlot  where the item ended up. Untouched when nothing was worn.
	 * @param bConfirmedPastThreshold  the player has said yes, so do not ask.
	 * @param DifficultyTier  the tier whose threshold applies; 0 for the one
	 *                        the equipment's world is played at.
	 * @param Into  the slot the player named, or `Count`, the default, for
	 *              `Equip`'s choice.
	 */
	static ECataclysmWearResult WearFromCarried(
		UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment,
		int32 CarriedSlot,
		ECataclysmGearSlot& OutSlot,
		bool bConfirmedPastThreshold = false,
		int32 DifficultyTier = 0,
		ECataclysmGearSlot Into = ECataclysmGearSlot::Count);

	/**
	 * Wear the item on the cursor in the gear slot it was pressed onto, and put
	 * what was there into the bag. Issue #837, slice 3.
	 *
	 * THE OWNER'S RULING OF 2026-11-24, issue #837 comment 7150408605, Q5:
	 * "pressing a held item onto a gear slot wear[s] it in that slot", so a
	 * weapon goes into the hand the player chooses in one press and never
	 * through an empty hand. (It was also how a weapon was changed past the
	 * last-weapon rule, Q6, until the owner removed that rule on 2026-11-28,
	 * issue #2983.) A two-handed weapon pressed onto either hand is kept in
	 * Weapon1, as `EquipInto` decides.
	 *
	 * `WearFromCarried` ON THE HELD CELL WITH THE SLOT NAMED, so every rule of
	 * that function holds here: the room for a second weapon coming off, the
	 * threshold question, the play loop's line and the end of the hold.
	 *
	 * @return NothingHeld when nothing is on the cursor; otherwise as
	 *         WearFromCarried.
	 */
	static ECataclysmWearResult WearHeldInto(
		UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment,
		ECataclysmGearSlot GearSlot,
		ECataclysmGearSlot& OutSlot,
		bool bConfirmedPastThreshold = false,
		int32 DifficultyTier = 0);

	/**
	 * Put on the item the player was asked about and said yes to. Issue #2687.
	 *
	 * THE BAG MAY HAVE CHANGED WHILE THE QUESTION WAS OPEN, so the carried
	 * slot is read again: when it no longer holds exactly `AskedAbout`, nothing
	 * moves and the answer is NoLongerThere. A yes given about one item must
	 * never put on another.
	 *
	 * @param Into  the slot the question was about, as WearFromCarried's: a
	 *              yes to a press onto a gear slot puts it in that slot.
	 */
	static ECataclysmWearResult WearAfterConfirming(
		UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment,
		int32 CarriedSlot,
		const FCataclysmItem& AskedAbout,
		ECataclysmGearSlot& OutSlot,
		int32 DifficultyTier = 0,
		ECataclysmGearSlot Into = ECataclysmGearSlot::Count);

	/**
	 * Put a piece of gear on as it is picked up, when it takes nothing off. Issue #2981, asked for by the project owner on
	 * 2026-11-28 and answered on 2026-12-21: "Fill both slots".
	 *
	 * WORN when a slot it fits is empty: any of the eight ring slots, and the second hand beside a one-handed weapon when
	 * the two may stand together. A TWO-HANDED WEAPON ONLY WITH BOTH HANDS EMPTY, a character holding Both Hands Full
	 * included. NOT WORN, and nothing changed, when it would take any worn piece off, when it goes in no slot, or when it
	 * would cross the Consumption Threshold: a pickup is no place for that question, so the piece goes to the bag, where
	 * wearing it asks. The bag is not touched here; the caller puts a piece that was not worn there.
	 *
	 * THE INVENTORY'S OWN EQUIP, `UCataclysmEquipmentComponent::Equip`, which `WearFromCarried` calls, so the stat line,
	 * the skill pool and the hands follow in the same way. Asked first through `PreviewEquip`, the probe the tooltip uses.
	 *
	 * @param OutSlot  where it went. Untouched when it was not worn.
	 * @param OutLine  the play loop's line for it, `FCataclysmPlayLoopLog::WoreLine`, for the caller to say after the line
	 *                 of the pickup itself. Untouched when it was not worn.
	 * @param DifficultyTier  as WearFromCarried's.
	 * @return whether it was put on
	 */
	static bool WearPickedUp(UCataclysmEquipmentComponent* Equipment, const FCataclysmItem& Item,
							 ECataclysmGearSlot& OutSlot, FString& OutLine, int32 DifficultyTier = 0);

	/** `CrossingFor` for an item that is in no carried slot, null answering as an empty slot does. Issue #2981. */
	static FCataclysmThresholdCrossing CrossingOf(
		UCataclysmEquipmentComponent* Equipment,
		const FCataclysmItem* Item,
		int32 DifficultyTier = 0,
		ECataclysmGearSlot Into = ECataclysmGearSlot::Count);

	/**
	 * What putting on the item in a carried slot would do to the Worn Residue.
	 * An empty slot answers the Worn Residue now for both totals, so it never
	 * crosses. Issue #2687.
	 *
	 * @param DifficultyTier  as WearFromCarried's.
	 * @param Into  as WearFromCarried's: the total is the one that slot would
	 *              leave. Issue #837, slice 3.
	 */
	static FCataclysmThresholdCrossing CrossingFor(
		const UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment,
		int32 CarriedSlot,
		int32 DifficultyTier = 0,
		ECataclysmGearSlot Into = ECataclysmGearSlot::Count);

	/**
	 * Worn Residue as the Consumption Threshold counts it: `WornResidue` less the share Residue Protocols ignores,
	 * `IgnoredShare` held inside 0 to 1. #2741's crafting group, slice C6, the coordinating session's R1 of 2026-11-25:
	 * the design document and the simulation (`sim/cataclysm_sim/residue.py`) already use the node this way. The items
	 * keep their residue; only the comparison with the threshold reads this.
	 */
	static float CountedWornResidueOf(float WornResidue, float IgnoredShare);

	/** The share of Worn Residue the character playing in `WorldContext`'s world has Residue Protocols ignore. */
	static float IgnoredWornResidueShare(const UObject* WorldContext);

	/**
	 * THE ONE FUNCTION every comparison of Worn Residue with the Consumption Threshold reads: the equip crossing
	 * (`CrossingFor`), the forge's crossing (`UCataclysmForgeCraft::DoItemCraft`) and the character sheet's line.
	 */
	static float CountedWornResidue(const UObject* WorldContext, float WornResidue);

	/**
	 * What crossing the threshold does, in the design's words: `docs/Cataclysm_GDD_v2.md`, "What crossing it does",
	 * its first two sentences word for word, and since issue #2693 a third of this game's own: a kill by the double loses
	 * the run. Issue #2688 added it when the mark and the double became real.
	 */
	static constexpr const TCHAR* ThresholdConsequence =
		TEXT("The character is marked. On entering the next dungeon floor, a corrupted double of the character is "
			 "placed in the dungeon and hunts the player: same class, same level, same equipment, same skills. If the "
			 "double kills the player, the run is lost.");

	/** The same in a practice fight, whose double is as real but whose end costs no run: nothing of the fight is kept. */
	static constexpr const TCHAR* ThresholdConsequenceInPractice =
		TEXT("The character is marked. On entering the next dungeon floor, a corrupted double of the character is "
			 "placed in the dungeon and hunts the player: same class, same level, same equipment, same skills. If the "
			 "double kills the player, the practice fight is over.");

	/**
	 * Whether the character wearing this stands at or past its tier's threshold with no mark, as one its double killed
	 * does: the next thing that raises its residue asks the question (`FCataclysmThresholdCrossing::Crosses`). False for
	 * equipment no character wears. Issue #2693.
	 */
	static bool StandsPastTheThresholdUnmarked(UCataclysmEquipmentComponent* Equipment);

	/**
	 * The question asked before an equip crosses the threshold, in one line.
	 *
	 * IT STATES THE TOTAL, THE THRESHOLD AND THE CONSEQUENCE, AND PROMISES NOTHING ELSE. Ruled 2026-11-01 that it
	 * promises nothing that does not happen; the consequence, `ThresholdConsequence`, was added by issue #2688 once the
	 * mark and the double that hunts a marked character existed, and by issue #2693 once a kill by it ended the run.
	 */
	static FString ThresholdQuestion(const FString& ItemName,
									 const FCataclysmThresholdCrossing& Crossing);

	/**
	 * Take off what is worn in a gear slot and put it in the bag.
	 *
	 * REFUSED WHEN THE BAG HAS NO PLACE OF ITS SIZE, rather than taking the item
	 * off and leaving it nowhere.
	 *
	 * THIS COMMENT USED TO SAY "there is no floor to drop it on from a screen",
	 * AND SINCE ISSUE #1190 THERE IS: DropCarried below puts a carried item on
	 * the ground. The refusal is unchanged all the same, and deliberately.
	 * Taking a piece off is not a request to drop it, and quietly putting a
	 * player's gear on the floor because the bag was full is a worse outcome
	 * than refusing and saying so. Whether a full bag should offer to drop
	 * instead is a design question nobody has been asked.
	 *
	 * @param OutCarriedSlot  which carried slot the piece landed in.
	 *                        Untouched unless the result is TakenOff.
	 */
	static ECataclysmWearResult TakeOffInto(
		UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment,
		ECataclysmGearSlot Slot,
		int32* OutCarriedSlot = nullptr);

	/**
	 * Put a carried slot on the cursor. Issue #853.
	 *
	 * NOTHING MOVES. The item stays in its slot and only the cursor changes,
	 * so this cannot fail part way and cannot lose anything. See
	 * UCataclysmInventoryComponent::HeldSlot for why that is the design.
	 *
	 * A CRAFTING MATERIAL CAN BE PICKED UP TOO, unlike wearing, because moving
	 * a stack to a tidier cell is the same gesture and refusing it would be a
	 * rule the player has to learn for no reason.
	 */
	static ECataclysmWearResult PickUpCarried(
		UCataclysmInventoryComponent* Inventory, int32 CarriedSlot);

	/**
	 * Put what is on the cursor down with its top left corner in this cell of the bag. Issues #853 and #880.
	 *
	 * ON ONE OTHER PIECE THE TWO CHANGE PLACES, and that one is on the cursor next (Exchanged). On two or more, or partly
	 * outside, it is refused and stays on the cursor (DoesNotFitThere). Nothing enters or leaves the bag, so nothing can be
	 * destroyed. PUTTING IT BACK WHERE IT CAME FROM IS ALLOWED and is how a player cancels.
	 */
	static ECataclysmWearResult PutDownCarried(
		UCataclysmInventoryComponent* Inventory, FIntPoint Corner);

	/**
	 * Take a worn piece off into the bag and put it on the cursor. Issue #853.
	 *
	 * THE SAME REFUSALS AS TakeOffInto, because it is TakeOffInto: a full bag
	 * stops it and leaves the piece where it started. A character's last weapon
	 * stopped it too until issue #2983.
	 */
	static ECataclysmWearResult PickUpWorn(
		UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment,
		ECataclysmGearSlot Slot);

	/**
	 * Take whatever is on the cursor off it, leaving it in its slot.
	 *
	 * WHAT THE INVENTORY SCREEN CLOSING DOES. Nothing moves and nothing can be
	 * lost, because the item never left the bag to begin with.
	 */
	static void ReleaseHeld(UCataclysmInventoryComponent* Inventory);

	/**
	 * Take a carried item out of the bag and leave it on the floor. Issue #1190.
	 *
	 * THE ONLY WAY AN ITEM LEAVES THE BAG WITHOUT GOING ONTO THE BODY, and
	 * before this there was none. `docs/Inventory_Screen_Design.md` inherits the
	 * rule from `docs/Cataclysm_GDD_v2.md` that this game has no town portal, so
	 * a player who fills the bag part way down a dungeon cannot leave, cannot
	 * sell and cannot destroy anything. Dropping is the whole release valve.
	 *
	 * THE FLOOR IS ASKED FIRST AND THE SLOT IS EMPTIED SECOND, which is the
	 * order that keeps this class's one rule. Emptying first and then failing to
	 * spawn would destroy the item, and it is the only step here that can fail
	 * for a reason the rules did not choose.
	 *
	 * NO CONFIRMATION AT ANY RARITY. The project owner decided this on
	 * 2026-09-02: the item lies where it fell and can be picked straight back
	 * up, so a mis-click costs a walk. Path of Exile, Last Epoch and Diablo all
	 * behave this way. UCataclysmDropSpawner::DropInFrontCm is set to half the
	 * pickup range so that remains true.
	 *
	 * A CRAFTING MATERIAL DROPS AS ITS WHOLE STACK, because a carried slot holds
	 * one stack and this empties one slot. Dropping part of a stack would need a
	 * quantity to be chosen and there is no screen for that.
	 *
	 * THE CURSOR IS RELEASED when the slot dropped was the one being held, so a
	 * screen cannot be left carrying a slot whose item is now on the floor.
	 *
	 * @param At  where to put it. UCataclysmDropSpawner::DropSpotInFrontOf works
	 *            this out from a character; it is passed in rather than derived
	 *            here so this stays testable without an actor.
	 *
	 * @return Dropped, NothingToDrop for an empty slot or one outside the grid,
	 *         TheFloorRefusedIt when the spawn failed and the item is untouched,
	 *         or NothingToWorkWith when there is no inventory.
	 */
	static ECataclysmWearResult DropCarried(
		UCataclysmInventoryComponent* Inventory, int32 CarriedSlot,
		UWorld* World, const FVector& At);

	/**
	 * Return the weapon in the second hand when two two-handed weapons are held
	 * and Both Hands Full no longer is. Issue #1515.
	 *
	 * A RESPEC OR A CHANGED ALLOCATION CAN TAKE THE OPTION AWAY while both hands
	 * hold one, and the rules then allow only one. The weapon in Weapon2 goes to
	 * the bag, or on the floor at `At` when the bag is full. A RESPEC NEVER REACHES
	 * THE FLOOR since 2026-12-21: it is refused before anything changes when the bag
	 * has no room (`RefusalForGivingUpBothHandsFull`). A change of gear or an
	 * allocation handed over still can.
	 *
	 * @return TakenOff when it went to the bag, Dropped when it went on the
	 *         floor, TheFloorRefusedIt when neither could take it and it is still
	 *         held, NothingWorn when no second two-handed weapon is held without
	 *         the option, or NothingToWorkWith without an inventory or equipment.
	 */
	static ECataclysmWearResult ReturnSecondTwoHandedWeapon(
		UCataclysmInventoryComponent* Inventory,
		UCataclysmEquipmentComponent* Equipment, UWorld* World, const FVector& At);

	/**
	 * Why the passive points that allow two two-handed weapons cannot be given back now, or empty when they can: two are
	 * held and the bag has no room for the second. Ruled by the coordinating session on 2026-12-21, for the respec that
	 * costs days and the console's free reset alike; it replaces that session's ruling of 2026-09-24 that a respec is
	 * never refused, since a weapon left on a floor can be lost when that floor ends.
	 *
	 * ASKED OF THE HANDS AND THE BAG ALONE. Both Hands Full is the one source of the stat that allows the second
	 * (`game/Data/PassiveEffects.csv`), so two held means the passive points are what allow it.
	 */
	static FString RefusalForGivingUpBothHandsFull(const UCataclysmInventoryComponent* Inventory,
												   const UCataclysmEquipmentComponent* Equipment);

	/**
	 * The name of the piece the bag had no place for, when a wear or a taking off was refused as NoRoomInTheBag: of what
	 * would come off for the carried piece `CarriedSlot`, or of what is worn in `GearSlot` when that is none.
	 */
	static FString NameOfWhatHasNoRoom(const UCataclysmInventoryComponent* Inventory, UCataclysmEquipmentComponent* Equipment,
									   int32 CarriedSlot, ECataclysmGearSlot GearSlot);

	/** "No room in the bag for Greatsword.", or what to do first when pieces stand beside `Bag`: nothing goes in then, room or not. */
	static FString NoRoomLine(const FString& Name, const UCataclysmInventoryComponent* Bag = nullptr);

	/** What a result should say to somebody, in one line. `WithoutRoom` names the piece for NoRoomInTheBag. */
	static FString Explain(ECataclysmWearResult Result, const FString& WithoutRoom = FString());
};
