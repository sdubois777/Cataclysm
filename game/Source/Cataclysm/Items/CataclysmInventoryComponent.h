// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/CataclysmItem.h"
#include "CataclysmInventoryComponent.generated.h"

/**
 * What a character carries into a dungeon: a grid of 20 by 12 cells, and nothing makes it larger.
 *
 * THE SIZE IS FIXED BY DESIGN AND NOT BY CONVENIENCE. The Storage section of `docs/Cataclysm_GDD_v2.md` says so, and that
 * no empire node, no affix and no city upgrade grants another cell. The decision of 2026-08-05 in `docs/DECISIONS.md`
 * gives the reasoning: a dungeon floor costs a day to begin with, so how much can be carried is part of how deep it is
 * worth going. 240 cells hold about the 48 pieces the bag held until 2026-12-31, when every piece took one slot.
 *
 * THE BAG IS A LIST OF PIECES, each at its own size (`CellsWide` and `CellsHigh` of `game/Data/ItemBases.csv`) and with
 * the cell of its top left corner. Issue #880. **A piece's number in the list is what every other screen names it by**
 * (the merchant, the forge, the console), so it stays what it is while the piece is carried: a piece that leaves, leaves
 * an empty entry, which the next piece that comes takes. Nothing is ever turned on its side.
 *
 * SO ADDING AN ITEM CAN FAIL, AND THAT IS THE INTERESTING BRANCH. An item that will not fit **stays on the floor** and
 * the player chooses what is worth the room (2026-08-14). AddItem answers where the item went, and a caller that ignores
 * the answer has destroyed an item.
 *
 * A PIECE CAN STAND BESIDE THE BAG. A bag saved before pieces had sizes held 48 of any size, and what does not fit is
 * never lost: it stands in a row under the grid, can be worn, dropped, sold and lifted in, and as long as one is there
 * nothing new is picked up. The same row is what is left when a change that asked for room first finds none after all.
 *
 * AN EMPTY ENTRY IS ONE WITH NO BASE. `FCataclysmItem::Base` names a row in the ItemBases table and every rolled item
 * has one; an item without a base cannot be named, valued or drawn, so it is not an item. See SlotIsEmpty.
 *
 * THE GRID HOLDS GEAR ONLY since issue #2849, and crafting materials and gems are carried in two stores of their own, one
 * stack per material and one per gem and rarity, with no limit. The project owner, 2026-11-22: "I think we need to add
 * tabs to the inventory. One for crafting materials and one for gems. Otherwise you wont be able to carry any loot".
 *
 * WHAT IS DELIBERATELY NOT HERE.
 *
 * - **The stash.** A different container with different rules -- 600 slots, six
 *   tabs, shared per lethality mode, and it never enters a dungeon.
 * - **The inventory screen**, `UCataclysmInventoryWidget`.
 * - **Replication.** Co-op is issue #56 and nothing in this project replicates
 *   yet; adding it here alone would be one replicated system in a game with none.
 */
/**
 * One slot of the carried inventory or of the stash: a gear item, a stack of one crafting material, a stack of one gem
 * at one rarity, or nothing.
 *
 * SINCE ISSUE #2849 A CARRIED GEAR SLOT HOLDS GEAR ONLY, and a carried stack is an entry of
 * `UCataclysmInventoryComponent`'s material or gem store, of this same type so the screen, the tool tips and the save
 * draw and write it as before. THE STASH STILL HOLDS ALL THREE in this type
 * (`Stash`, `PrivateStash`); issue #529.
 *
 * A MATERIAL IS A NAME AND A COUNT, NOT AN ITEM. It has no affixes, no upgrade
 * level, no sockets and no residue; two of the same material are the same thing
 * twice. That is why they stack and gear cannot.
 *
 * A GEM IS A NAME, A RARITY AND A COUNT, for the same reason. Ruled by the
 * coordinating session on 2026-11-21 (issue #46): gems stack, one stack per gem
 * and rarity, because a gem of one rarity is "a quantity of an interchangeable
 * thing", which is the design's reason for stacking materials. Two rarities of
 * one gem are different things and take two slots.
 *
 * EVERY FIELD HERE IS MARKED `SaveGame` for the reason FCataclysmItem gives: a
 * carried slot is persisted inside a character record, and a field without the
 * flag is dropped from the save silently. Issue #529.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmCarriedSlot
{
	GENERATED_BODY()

	/**
	 * The gear item in this slot. Its Base is None when the slot holds no gear.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	FCataclysmItem Item;

	/**
	 * Which crafting material is stacked here, as a row key in
	 * `game/Data/CraftingMaterials.csv`. None when the slot holds no material.
	 *
	 * THE MATERIAL'S NAME AND NOT ITS TIER. Four materials share tier 1 and they
	 * are different things -- a Corrupted Mote is not a Whispering Ash -- so
	 * stacking by tier would merge four materials into one pile.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	FName Material;

	/**
	 * Which gem is stacked here, as a row key in `game/Data/Gems.csv`. None when
	 * the slot holds no gem. Issue #46, slice G2.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	FName Gem;

	/** The rarity of the gems stacked here. Read only when `Gem` names one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	ECataclysmRarity GemRarity = ECataclysmRarity::Everyday;

	/**
	 * How many of that material, or of that gem, are stacked here. Zero when the
	 * slot holds neither.
	 *
	 * NO CEILING. The project owner decided on 2026-08-19 that all crafting
	 * materials stack, and set no maximum. The Storage section of
	 * `docs/Cataclysm_GDD_v2.md` records that an unbounded stack means materials
	 * never contribute to a full inventory, and that a ceiling is the lever if
	 * carrying them should ever cost something.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	int32 Quantity = 0;

	/**
	 * The bag's cell the piece's top left corner is in, counted from 0. INDEX_NONE for a piece that stands beside the
	 * bag, for a stack, and in the stash. Issue #880. A record saved before 2026-12-31 has neither, and
	 * `UCataclysmInventoryComponent::RestoreSlots` lays its pieces out.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	int32 Column = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Inventory")
	int32 Row = INDEX_NONE;
};

/**
 * The three tabs of the carried inventory. Issue #2849, ruled 2026-11-22: gear in the grid, crafting materials and
 * gems each in a store of their own.
 */
UENUM(BlueprintType)
enum class ECataclysmInventoryTab : uint8
{
	Gear,
	Materials,
	Gems,
};

UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Cells across and down the carried grid. WRITTEN AS NUMBERS so that
	 * `tools/tests/test_the_carried_bag_is_twenty_by_twelve_cells.py` can hold them to the documents.
	 */
	static constexpr int32 Columns = 20;
	static constexpr int32 Rows = 12;

	UCataclysmInventoryComponent();

	/**
	 * Whether a loose gear item is really an item.
	 *
	 * A STATIC, because the drop spawner and the interface both need to ask the
	 * question about a loose item rather than about a slot, and neither should
	 * have to know that "no base" is how emptiness is spelled.
	 */
	static bool SlotIsEmpty(const FCataclysmItem& Item);

	/** Whether a slot of the bag holds neither gear nor a material stack. */
	static bool SlotIsEmpty(const FCataclysmCarriedSlot& Slot);

	/**
	 * How many cells wide (X) and high (Y) an item is in the bag, from its base's row. One by one for a base the table
	 * does not hold, so an unknown item can still be carried.
	 */
	static FIntPoint CellsOf(const FCataclysmItem& Item);

	/** How many pieces of gear are carried, those beside the bag included. A material or gem stack is not counted. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Inventory")
	int32 NumItems() const;

	/** How many of the grid's cells a piece lies on. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Inventory")
	int32 NumCellsUsed() const;

	/** How many pieces stand beside the bag because it has no room for them. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Inventory")
	int32 NumBeside() const;

	/** Whether the piece with this number stands beside the bag. False for an entry that holds none. */
	bool IsBeside(int32 Slot) const;

	/** The number of the piece that lies on this cell, or INDEX_NONE. */
	int32 PieceAt(FIntPoint Cell) const;

	/**
	 * Whether `AddItem` would take this item: a free place of its size, and no piece beside the bag. ASKED FOR A PIECE and
	 * never as "is the bag full": twelve scattered free cells hold twelve rings and no greatsword.
	 */
	bool HasRoomFor(const FCataclysmItem& Item) const;

	/**
	 * Whether all of these find a place together, the cells of piece `InPlaceOf` counted as free: what comes off when that
	 * piece is worn. When it stands beside the bag, one of them may stand there in its stead, so a bag with no free cell
	 * can still be worn from.
	 */
	bool HasRoomForThese(const TArray<FCataclysmItem>& Items, int32 InPlaceOf = INDEX_NONE) const;

	/**
	 * Puts a new item in the first free place: column by column from the left, each column from the top.
	 *
	 * @return the piece's number, or **INDEX_NONE when it does not fit**, or a piece stands beside the bag, in which case
	 *         nothing was stored and the caller still owns the item. Leaving it on the floor is what the design asks for.
	 *
	 * AN ITEM WITH NO BASE IS REFUSED rather than stored.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Inventory")
	int32 AddItem(const FCataclysmItem& Item);

	/**
	 * Puts an item the character already had into the bag, and **never fails**: in the first free place, or beside the bag
	 * when it has none. For a piece taken off and one put back; ask `HasRoomForThese` first, and refuse.
	 *
	 * @return the piece's number; INDEX_NONE only for an item with no base
	 */
	int32 Stow(const FCataclysmItem& Item);

	/**
	 * Takes a piece out and stows these in its stead, as ONE change: the record a save writes holds all of them or none.
	 * What wearing a piece does. False, changing nothing, for an entry that holds none.
	 */
	bool ExchangeItemAt(int32 Slot, const TArray<FCataclysmItem>& Arriving);

	/**
	 * Whether a piece may be put down with its top left corner in this cell. It must lie inside the grid, on free cells and
	 * its own, or on ONE other piece that then finds a place: where this one was, or else the first free one.
	 *
	 * @param OutOther  the piece it changes places with, or INDEX_NONE
	 */
	bool CanPutAt(int32 Slot, FIntPoint Corner, int32& OutOther) const;

	/** Puts it there, and the other piece in its new place. @return `CanPutAt`'s answer; false changes nothing. */
	bool PutAt(int32 Slot, FIntPoint Corner, int32& OutOther);

	/**
	 * Lays the whole bag out again: the largest first (by height, then width), within a size by gear slot, then rarity from
	 * high to low, then name. Issue #1191. The numbers of the pieces stay, only their cells change, and nothing stays on
	 * the cursor.
	 *
	 * @return false when the pieces in the bag do not fit in that order, and everything stays where it was
	 */
	bool Sort();

	/**
	 * Empties a slot.
	 *
	 * @return whether there was anything in it. False for an empty slot and for
	 *         a slot number outside the grid, so a caller cannot mistake either
	 *         for a successful removal.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Inventory")
	bool RemoveItemAt(int32 Slot);

	/**
	 * Puts a changed copy of the item in a slot back in that same slot: the forge raising a carried piece a gear level
	 * (`UCataclysmForgeCraft::Upgrade`). Issue #2742's follow-up, ruled 2026-11-19.
	 *
	 * IN PLACE, so the piece keeps its cell: a remove and an add would move it to the first free cell.
	 *
	 * REFUSED, CHANGING NOTHING, for a slot holding no item -- an empty one, a material's, one outside the grid -- and
	 * for a replacement of another base, which is a different item rather than this one changed.
	 *
	 * IT RAISES NO SAVE TRIGGER, and counts a change. The forge raises `ForgeCrafted`, which writes the character record
	 * this slot is in; raising `InventoryChanged` here too would ask for the same write twice.
	 *
	 * @param bAnotherBaseOfItsKind the forge's Change Base (2026-12-30): the replacement may be of another base of the
	 *        carried piece's kind (`UCataclysmItemModifiers::AreBasesOfOneKind`), which takes the same cells, so the
	 *        piece keeps its place. A base of another kind is refused with it as without it.
	 */
	bool ReplaceItemAt(int32 Slot, const FCataclysmItem& Changed, bool bAnotherBaseOfItsKind = false);

	/** Empties every slot. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Inventory")
	void RemoveEverything();

	/**
	 * Puts the saved pieces back, each with its number and in the cells it was saved in. Issue #753, the character step.
	 *
	 * A PIECE WITH NO CELLS IS LAID OUT, the largest first: every piece of a record saved before pieces had sizes, one that
	 * stood beside the bag, and one whose cells are outside the grid or taken. **What does not fit stands beside the bag;
	 * nothing is refused and nothing is lost.** IT RAISES NO SAVE TRIGGER, unlike every other change to the bag: putting
	 * back what the file holds is not a change the file needs to record.
	 *
	 * A STACK FOUND IN A SAVED SLOT GOES TO ITS STORE, added to any stack of that kind already there (#2849).
	 */
	void RestoreSlots(const TArray<FCataclysmCarriedSlot>& Saved);

	/**
	 * Puts the saved material and gem stores back, replacing what is carried there. Issue #2849.
	 *
	 * Each entry is a stack: a material name or a gem name and rarity, and a quantity. An entry with neither, or with a
	 * quantity of nought or less, is dropped; two entries of one kind are added together. IT RAISES NO SAVE TRIGGER, for
	 * the reason `RestoreSlots` gives.
	 *
	 * CALL IT BEFORE `RestoreSlots`: this empties both stores first, and `RestoreSlots` adds to them any stack it finds
	 * in a saved gear slot.
	 */
	void RestoreStacks(const TArray<FCataclysmCarriedSlot>& Materials, const TArray<FCataclysmCarriedSlot>& Gems);

	/**
	 * Adds crafting materials to the material store, onto any of that material already carried.
	 *
	 * @return whether they were added: false only for a material with no name or for none of it. **NEVER FALSE FOR WANT
	 *         OF ROOM**: the store has one stack per material and no limit, the owner's ruling of 2026-11-22 (#2849).
	 *         Until #2849 this returned the bag slot the stack took, and a new material was refused when every slot was
	 *         full.
	 *
	 * BY NAME AND NOT BY TIER. Four materials share tier 1 and they are different things; stacking by tier would merge
	 * them. All crafting materials stack, decided by the project owner on 2026-08-19.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Inventory")
	bool AddMaterial(FName Material, int32 Quantity);

	/** How many of a crafting material are carried. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Inventory")
	int32 CountOfMaterial(FName Material) const;

	/**
	 * Takes this many of a crafting material out of its stack. Issues #1820 and #41.
	 *
	 * @return whether they were taken. **ALL OR NOTHING**: fewer carried than asked takes none, so a price is paid
	 *         whole or not at all. A stack taken to zero leaves the store.
	 *
	 * Built for Forced Tithes, whose altar takes materials as one of its prices. It is the first thing in the game that
	 * spends a material; crafting will be the second.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Inventory")
	bool RemoveMaterial(FName Material, int32 Quantity);

	/**
	 * Adds gems of one kind and rarity to the gem store, onto any of that kind and rarity already carried. Issue #46,
	 * slice G2; a store of its own since #2849.
	 *
	 * @return whether they were added: false only for a gem with no name or for none of one. NEVER FALSE FOR WANT OF
	 *         ROOM, as `AddMaterial`. ONE STACK PER GEM AND RARITY, ruled 2026-11-21, so an Everyday Of The Viper does
	 *         not join a Superb one. The store is kept sorted by gem, then rarity, which is the order the gems tab shows
	 *         (Q7 of #2849).
	 */
	bool AddGems(FName Gem, ECataclysmRarity Rarity, int32 Quantity);

	/**
	 * Adds materials, and one gem for each of `Gems`, as ONE change of the bag, so that one save is asked for. What Auto-Loot
	 * dismantles comes in many kinds at once. @return whether anything was added.
	 */
	bool AddMaterialsAndGems(const TMap<FName, int32>& Materials, const TArray<TPair<FName, ECataclysmRarity>>& Gems);

	/** How many gems of this kind and rarity are carried. */
	int32 CountOfGems(FName Gem, ECataclysmRarity Rarity) const;

	/**
	 * Takes this many gems of one kind and rarity out of their stack. Issue #46, slice G4: the forge's Socket Gem.
	 *
	 * ALL OR NOTHING, as `RemoveMaterial` is: fewer carried than asked takes none. A stack taken to nought leaves the
	 * store.
	 */
	bool RemoveGems(FName Gem, ECataclysmRarity Rarity, int32 Quantity);

	/** Every carried material stack, one per material, in the order first carried. Issue #2849. */
	const TArray<FCataclysmCarriedSlot>& GetMaterialStacks() const { return MaterialStacks; }

	/** Every carried gem stack, one per gem and rarity, sorted by gem then rarity. Issue #2849. */
	const TArray<FCataclysmCarriedSlot>& GetGemStacks() const { return GemStacks; }

	/**
	 * The item in a gear slot, or nullptr when the slot is empty or is not a slot.
	 *
	 * NOT REACHABLE FROM BLUEPRINT, because a pointer to a struct is not a thing
	 * Blueprint can hold. The screen that needs this is issue #49 and it can take
	 * a copy through GetSlots.
	 */
	const FCataclysmItem* ItemAt(int32 Slot) const;

	/** Every entry in order, the empty ones included: a piece's number is its place here. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Inventory")
	const TArray<FCataclysmCarriedSlot>& GetSlots() const { return Slots; }

	/**
	 * Which carried slot is on the cursor, or INDEX_NONE for none.
	 *
	 * THE ITEM DOES NOT LEAVE ITS SLOT WHILE IT IS HELD, and that is the whole
	 * design. A held item is drawn as though it were on the cursor, but it is
	 * still one of the pieces and is still what FCataclysmSaveGather writes out, so
	 * a save taken mid-drag loses nothing and there is no third place for an
	 * item to be. UCataclysmWearing's rule that an item is never destroyed
	 * holds here for free rather than needing to be extended to cover a
	 * cursor.
	 *
	 * NOT SaveGame, and that is deliberate. What is held is where a cursor is
	 * pointing rather than anything about the character, and a save that
	 * restored a half-finished drag would be restoring the mouse.
	 */
	int32 HeldSlot() const { return Held; }

	/** Whether anything is on the cursor. */
	bool IsHolding() const { return Held != INDEX_NONE; }

	/**
	 * Put a carried slot on the cursor, or take it off the cursor with
	 * INDEX_NONE.
	 *
	 * @return false when the index is neither a slot in the bag nor
	 *         INDEX_NONE, having changed nothing
	 */
	bool HoldSlot(int32 Slot);

	/**
	 * How many times the contents have changed, for a screen that redraws
	 * every frame and should not redo work every frame.
	 *
	 * WHY A COUNT RATHER THAN COMPARING THE SLOTS. UCataclysmInventoryWidget
	 * refreshes from NativeTick, so anything it works out per piece it works
	 * out for each of them every frame. An item's tool tip is a dozen table lookups and a
	 * string join, and it changes when the player picks something up rather
	 * than when the frame advances. Comparing the slots to spot that would
	 * cost almost as much as rebuilding them.
	 *
	 * IT IS NOT A SAVED FIELD AND MUST NOT BECOME ONE. It says nothing about
	 * what is carried, only that it differs from a moment ago, and a loaded
	 * character starting again from zero is correct.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Inventory")
	int32 ChangeCount() const { return Changes; }

	/** While set, a change is counted but writes no record: `UCataclysmWearing` sets it until a piece going on or off is in one place. */
	bool bRecordWaits = false;

private:
	/**
	 * Raised by every function that changes what is carried. See ChangeCount.
	 *
	 * DELIBERATELY NOT SaveGame. Every other field on this component carries
	 * that flag because an inventory is persisted inside a character record;
	 * this one describes the session rather than the character.
	 */
	int32 Changes = 0;

	/**
	 * The carried slot on the cursor, or INDEX_NONE. See HeldSlot above for
	 * why this is not persisted and why the item stays in its slot.
	 */
	int32 Held = INDEX_NONE;

	/** The pieces, each at its number. An entry a piece left is empty until the next piece takes it. */
	UPROPERTY()
	TArray<FCataclysmCarriedSlot> Slots;

	/** The material store: one entry per material carried, its `Material` and `Quantity` set and nothing else. #2849. */
	UPROPERTY()
	TArray<FCataclysmCarriedSlot> MaterialStacks;

	/** The gem store: one entry per gem and rarity carried, sorted by gem then rarity, its `Gem`, `GemRarity` and
	 *  `Quantity` set and nothing else. #2849. */
	UPROPERTY()
	TArray<FCataclysmCarriedSlot> GemStacks;

	/** Where a material's stack is in `MaterialStacks`, or INDEX_NONE. */
	int32 StackOfMaterial(FName Material) const;

	/** Where a gem's stack is in `GemStacks`, or INDEX_NONE. */
	int32 StackOfGems(FName Gem, ECataclysmRarity Rarity) const;

	/** Adds to a material's stack, or starts one. No count, no save trigger: the callers do that. */
	void PutMaterial(FName Material, int32 Quantity);

	/** Adds to a gem stack, or starts one where the order by gem then rarity puts it. No count, no save trigger. */
	void PutGems(FName Gem, ECataclysmRarity Rarity, int32 Quantity);

	/** `CanPutAt`, and where the other piece goes: a cell, or INDEX_NONE twice for beside the bag. */
	bool PlanPutAt(int32 Slot, FIntPoint Corner, int32& OutOther, FIntPoint& OutOtherCorner) const;

	/**
	 * Where each of these would go with the piece `Leaving` gone, the largest placed first: a cell each, or INDEX_NONE
	 * twice where there is none. @return how many found none
	 */
	int32 PlacesFor(const TArray<FCataclysmItem>& Items, int32 Leaving, TArray<FIntPoint>& OutCorners) const;

	/** Puts an item at a corner under the first free number. No count, no save trigger. @return the number */
	int32 PutPiece(const FCataclysmItem& Item, FIntPoint Corner);

	/** One change to what is carried: counted, and the inventory save trigger raised. */
	void NoteChanged();
};
