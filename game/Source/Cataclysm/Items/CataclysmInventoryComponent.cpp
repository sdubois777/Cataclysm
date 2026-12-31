// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmInventoryComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Save/CataclysmSaveWriter.h"

namespace CataclysmBagGrid
{
	constexpr int32 Columns = UCataclysmInventoryComponent::Columns;
	constexpr int32 Rows = UCataclysmInventoryComponent::Rows;

	/** No place in the grid: beside the bag. */
	const FIntPoint Nowhere(INDEX_NONE, INDEX_NONE);

	FIntPoint CornerOf(const FCataclysmCarriedSlot& Slot)
	{
		return FIntPoint(Slot.Column, Slot.Row);
	}

	bool IsInside(FIntPoint Corner, FIntPoint Size)
	{
		return Corner.X >= 0 && Corner.Y >= 0 && Corner.X + Size.X <= Columns && Corner.Y + Size.Y <= Rows;
	}

	/** Which cells of the grid are taken. */
	struct FGrid
	{
		bool Taken[Columns][Rows] = {};

		bool Fits(FIntPoint Corner, FIntPoint Size) const
		{
			if (!IsInside(Corner, Size))
			{
				return false;
			}
			for (int32 Column = Corner.X; Column < Corner.X + Size.X; ++Column)
			{
				for (int32 Row = Corner.Y; Row < Corner.Y + Size.Y; ++Row)
				{
					if (Taken[Column][Row])
					{
						return false;
					}
				}
			}
			return true;
		}

		void Take(FIntPoint Corner, FIntPoint Size)
		{
			for (int32 Column = Corner.X; Column < Corner.X + Size.X; ++Column)
			{
				for (int32 Row = Corner.Y; Row < Corner.Y + Size.Y; ++Row)
				{
					Taken[Column][Row] = true;
				}
			}
		}

		/** Takes the first free place of this size, column by column from the left, each from the top. */
		FIntPoint TakeFirst(FIntPoint Size)
		{
			for (int32 Column = 0; Column + Size.X <= Columns; ++Column)
			{
				for (int32 Row = 0; Row + Size.Y <= Rows; ++Row)
				{
					if (Fits(FIntPoint(Column, Row), Size))
					{
						Take(FIntPoint(Column, Row), Size);
						return FIntPoint(Column, Row);
					}
				}
			}
			return Nowhere;
		}
	};

	/** The grid with every piece on it but these two. */
	FGrid GridWithout(const TArray<FCataclysmCarriedSlot>& Slots, int32 First = INDEX_NONE, int32 Second = INDEX_NONE)
	{
		FGrid Grid;
		for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
		{
			if (Slot != First && Slot != Second && !UCataclysmInventoryComponent::SlotIsEmpty(Slots[Slot].Item)
				&& Slots[Slot].Column != INDEX_NONE)
			{
				Grid.Take(CornerOf(Slots[Slot]), UCataclysmInventoryComponent::CellsOf(Slots[Slot].Item));
			}
		}
		return Grid;
	}

	bool IsLarger(FIntPoint A, FIntPoint B)
	{
		return A.Y != B.Y ? A.Y > B.Y : A.X > B.X;
	}

	/** What the sort button orders pieces by. */
	struct FSortKey
	{
		int32 Slot = INDEX_NONE;
		FIntPoint Size = FIntPoint(1, 1);
		int32 GearSlot = 0;
		int32 Rarity = 0;
		FString Name;

		bool operator<(const FSortKey& Other) const
		{
			if (Size != Other.Size)
			{
				return IsLarger(Size, Other.Size);
			}
			if (GearSlot != Other.GearSlot)
			{
				return GearSlot < Other.GearSlot;
			}
			if (Rarity != Other.Rarity)
			{
				return Rarity > Other.Rarity;
			}
			const int32 ByName = Name.Compare(Other.Name);
			return ByName != 0 ? ByName < 0 : Slot < Other.Slot;
		}
	};

	const FCataclysmItemBaseRow* BaseRowOf(const FCataclysmItem& Item)
	{
		const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
		return Bases ? Bases->FindRow<FCataclysmItemBaseRow>(Item.Base, TEXT("the carried bag"), /*bWarnIfMissing=*/false)
					 : nullptr;
	}

	FSortKey SortKeyOf(int32 Slot, const FCataclysmItem& Item)
	{
		FSortKey Key;
		Key.Slot = Slot;
		Key.Size = UCataclysmInventoryComponent::CellsOf(Item);
		ECataclysmRarity Rarity = ECataclysmRarity::Everyday;
		UCataclysmItemModifiers::RarityOfItem(Item, Rarity);
		Key.Rarity = static_cast<int32>(Rarity);
		if (const FCataclysmItemBaseRow* Row = BaseRowOf(Item))
		{
			const TArray<ECataclysmGearSlot> Goes = UCataclysmGearSlots::CandidateSlotsFor(Row->Slot);
			Key.GearSlot = static_cast<int32>(Goes.IsEmpty() ? ECataclysmGearSlot::Count : Goes[0]);
			Key.Name = Row->BaseName;
		}
		return Key;
	}
}

UCataclysmInventoryComponent::UCataclysmInventoryComponent()
{
	// NOTHING TICKS. An inventory changes when something puts an item in it or
	// takes one out, and neither of those is a frame event.
	PrimaryComponentTick.bCanEverTick = false;
}

FIntPoint UCataclysmInventoryComponent::CellsOf(const FCataclysmItem& Item)
{
	const FCataclysmItemBaseRow* Row = CataclysmBagGrid::BaseRowOf(Item);
	return Row ? FIntPoint(FMath::Clamp(Row->CellsWide, 1, Columns), FMath::Clamp(Row->CellsHigh, 1, Rows)) : FIntPoint(1, 1);
}

bool UCataclysmInventoryComponent::SlotIsEmpty(const FCataclysmItem& Item)
{
	return Item.Base.IsNone();
}

bool UCataclysmInventoryComponent::SlotIsEmpty(const FCataclysmCarriedSlot& Slot)
{
	// A SLOT IS EMPTY ONLY WHEN IT HOLDS NO KIND. A stack of zero is not a
	// stack, and a material or a gem with no name is not one, so a name has to be
	// there before the quantity is worth looking at. Gems since issue #46. A
	// stash slot still holds stacks; a carried gear slot holds none since #2849.
	return SlotIsEmpty(Slot.Item)
		&& ((Slot.Material.IsNone() && Slot.Gem.IsNone()) || Slot.Quantity <= 0);
}

void UCataclysmInventoryComponent::NoteChanged()
{
	++Changes;
	if (!bRecordWaits)
	{
		UCataclysmSaveWriter::NoteTriggerIn(GetWorld(), ECataclysmSaveTrigger::InventoryChanged);
	}
}

int32 UCataclysmInventoryComponent::NumItems() const
{
	int32 Count = 0;
	for (const FCataclysmCarriedSlot& Slot : Slots)
	{
		Count += SlotIsEmpty(Slot.Item) ? 0 : 1;
	}
	return Count;
}

int32 UCataclysmInventoryComponent::NumCellsUsed() const
{
	int32 Count = 0;
	for (const FCataclysmCarriedSlot& Slot : Slots)
	{
		if (!SlotIsEmpty(Slot.Item) && Slot.Column != INDEX_NONE)
		{
			const FIntPoint Size = CellsOf(Slot.Item);
			Count += Size.X * Size.Y;
		}
	}
	return Count;
}

int32 UCataclysmInventoryComponent::NumBeside() const
{
	int32 Count = 0;
	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		Count += IsBeside(Slot) ? 1 : 0;
	}
	return Count;
}

bool UCataclysmInventoryComponent::IsBeside(int32 Slot) const
{
	return Slots.IsValidIndex(Slot) && !SlotIsEmpty(Slots[Slot].Item) && Slots[Slot].Column == INDEX_NONE;
}

int32 UCataclysmInventoryComponent::PieceAt(FIntPoint Cell) const
{
	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		if (SlotIsEmpty(Slots[Slot].Item) || Slots[Slot].Column == INDEX_NONE)
		{
			continue;
		}
		const FIntPoint In = Cell - CataclysmBagGrid::CornerOf(Slots[Slot]);
		const FIntPoint Size = CellsOf(Slots[Slot].Item);
		if (In.X >= 0 && In.Y >= 0 && In.X < Size.X && In.Y < Size.Y)
		{
			return Slot;
		}
	}
	return INDEX_NONE;
}

int32 UCataclysmInventoryComponent::PlacesFor(const TArray<FCataclysmItem>& Items, int32 Leaving,
											  TArray<FIntPoint>& OutCorners) const
{
	TArray<FIntPoint> Sizes;
	TArray<int32> Order;
	for (const FCataclysmItem& Item : Items)
	{
		Order.Add(Sizes.Add(CellsOf(Item)));
	}
	Order.StableSort([&Sizes](int32 A, int32 B) { return CataclysmBagGrid::IsLarger(Sizes[A], Sizes[B]); });

	CataclysmBagGrid::FGrid Grid = CataclysmBagGrid::GridWithout(Slots, Leaving);
	OutCorners.Init(CataclysmBagGrid::Nowhere, Items.Num());
	int32 Without = 0;
	for (const int32 Each : Order)
	{
		OutCorners[Each] = Grid.TakeFirst(Sizes[Each]);
		Without += OutCorners[Each] == CataclysmBagGrid::Nowhere ? 1 : 0;
	}
	return Without;
}

bool UCataclysmInventoryComponent::HasRoomForThese(const TArray<FCataclysmItem>& Items, int32 InPlaceOf) const
{
	TArray<FIntPoint> Corners;
	return PlacesFor(Items, InPlaceOf, Corners) <= (IsBeside(InPlaceOf) ? 1 : 0);
}

bool UCataclysmInventoryComponent::HasRoomFor(const FCataclysmItem& Item) const
{
	return NumBeside() == 0 && HasRoomForThese({Item});
}

int32 UCataclysmInventoryComponent::PutPiece(const FCataclysmItem& Item, FIntPoint Corner)
{
	int32 Slot = Slots.IndexOfByPredicate([](const FCataclysmCarriedSlot& Each) { return SlotIsEmpty(Each.Item); });
	if (Slot == INDEX_NONE)
	{
		Slot = Slots.AddDefaulted();
	}
	Slots[Slot] = FCataclysmCarriedSlot();
	Slots[Slot].Item = Item;
	Slots[Slot].Column = Corner.X;
	Slots[Slot].Row = Corner.Y;
	return Slot;
}

int32 UCataclysmInventoryComponent::AddItem(const FCataclysmItem& Item)
{
	// NO ROOM, AND THE ITEM IS UNTOUCHED: the caller still has it, which is what lets a drop stay on the floor.
	return !SlotIsEmpty(Item) && HasRoomFor(Item) ? Stow(Item) : INDEX_NONE;
}

int32 UCataclysmInventoryComponent::Stow(const FCataclysmItem& Item)
{
	if (SlotIsEmpty(Item))
	{
		return INDEX_NONE;
	}
	TArray<FIntPoint> Corners;
	PlacesFor({Item}, INDEX_NONE, Corners);
	const int32 Slot = PutPiece(Item, Corners[0]);

	// AN ITEM ENTERING THE INVENTORY IS ONE OF THE FIVE EVENTS SECTION 6
	// WRITES ON. What a character is carrying lives in its own record rather
	// than in the run's, so this is one of the two triggers that writes it.
	NoteChanged();
	return Slot;
}

bool UCataclysmInventoryComponent::ExchangeItemAt(int32 Slot, const TArray<FCataclysmItem>& Arriving)
{
	if (ItemAt(Slot) == nullptr)
	{
		return false;
	}
	TArray<FIntPoint> Corners;
	PlacesFor(Arriving, Slot, Corners);
	Slots[Slot] = FCataclysmCarriedSlot();
	for (int32 Each = 0; Each < Arriving.Num(); ++Each)
	{
		if (!SlotIsEmpty(Arriving[Each]))
		{
			PutPiece(Arriving[Each], Corners[Each]);
		}
	}
	NoteChanged();
	return true;
}

int32 UCataclysmInventoryComponent::StackOfMaterial(FName Material) const
{
	if (Material.IsNone())
	{
		return INDEX_NONE;
	}
	for (int32 Stack = 0; Stack < MaterialStacks.Num(); ++Stack)
	{
		if (MaterialStacks[Stack].Material == Material)
		{
			return Stack;
		}
	}
	return INDEX_NONE;
}

int32 UCataclysmInventoryComponent::CountOfMaterial(FName Material) const
{
	const int32 Stack = StackOfMaterial(Material);
	return Stack == INDEX_NONE ? 0 : FMath::Max(0, MaterialStacks[Stack].Quantity);
}

void UCataclysmInventoryComponent::PutMaterial(FName Material, int32 Quantity)
{
	const int32 Stack = StackOfMaterial(Material);
	if (Stack != INDEX_NONE)
	{
		MaterialStacks[Stack].Quantity += Quantity;
		return;
	}
	FCataclysmCarriedSlot Added;
	Added.Material = Material;
	Added.Quantity = Quantity;
	MaterialStacks.Add(Added);
}

void UCataclysmInventoryComponent::PutGems(FName Gem, ECataclysmRarity Rarity, int32 Quantity)
{
	const int32 Stack = StackOfGems(Gem, Rarity);
	if (Stack != INDEX_NONE)
	{
		GemStacks[Stack].Quantity += Quantity;
		return;
	}
	// A NEW STACK GOES WHERE THE ORDER BY GEM, THEN RARITY, PUTS IT, which is the order the gems tab draws (Q7 of #2849).
	FCataclysmCarriedSlot Added;
	Added.Gem = Gem;
	Added.GemRarity = Rarity;
	Added.Quantity = Quantity;
	int32 At = 0;
	while (At < GemStacks.Num()
		   && (GemStacks[At].Gem.LexicalLess(Gem)
			   || (GemStacks[At].Gem == Gem && static_cast<int32>(GemStacks[At].GemRarity) < static_cast<int32>(Rarity))))
	{
		++At;
	}
	GemStacks.Insert(Added, At);
}

bool UCataclysmInventoryComponent::AddMaterial(FName Material, int32 Quantity)
{
	// NOTHING TO ADD. A material with no name cannot be told from another, and
	// none of something is not a drop.
	if (Material.IsNone() || Quantity <= 0)
	{
		return false;
	}

	// ONE STACK PER MATERIAL, AND NO LIMIT: the owner's ruling of 2026-11-22 (#2849). A material is never refused for
	// want of room and never takes a gear slot.
	PutMaterial(Material, Quantity);
	NoteChanged();
	return true;
}

bool UCataclysmInventoryComponent::RemoveMaterial(FName Material, int32 Quantity)
{
	// NOTHING TO TAKE, OR NOT ENOUGH OF IT: NOTHING IS TAKEN. A price is paid whole or not at all.
	const int32 Stack = StackOfMaterial(Material);
	if (Quantity <= 0 || Stack == INDEX_NONE || MaterialStacks[Stack].Quantity < Quantity)
	{
		return false;
	}

	MaterialStacks[Stack].Quantity -= Quantity;
	if (MaterialStacks[Stack].Quantity <= 0)
	{
		// AN EMPTY STACK LEAVES THE STORE. The materials tab still shows the material, with nought carried.
		MaterialStacks.RemoveAt(Stack);
	}

	// A STACK GETTING SMALLER IS A CHANGE, as one getting bigger is: the tool tip states how many are carried.
	NoteChanged();
	return true;
}

int32 UCataclysmInventoryComponent::StackOfGems(FName Gem, ECataclysmRarity Rarity) const
{
	if (Gem.IsNone())
	{
		return INDEX_NONE;
	}
	for (int32 Stack = 0; Stack < GemStacks.Num(); ++Stack)
	{
		if (GemStacks[Stack].Gem == Gem && GemStacks[Stack].GemRarity == Rarity)
		{
			return Stack;
		}
	}
	return INDEX_NONE;
}

int32 UCataclysmInventoryComponent::CountOfGems(FName Gem, ECataclysmRarity Rarity) const
{
	const int32 Stack = StackOfGems(Gem, Rarity);
	return Stack == INDEX_NONE ? 0 : FMath::Max(0, GemStacks[Stack].Quantity);
}

bool UCataclysmInventoryComponent::RemoveGems(FName Gem, ECataclysmRarity Rarity, int32 Quantity)
{
	// ALL OR NOTHING, as a material is taken.
	const int32 Stack = StackOfGems(Gem, Rarity);
	if (Quantity <= 0 || Stack == INDEX_NONE || GemStacks[Stack].Quantity < Quantity)
	{
		return false;
	}
	GemStacks[Stack].Quantity -= Quantity;
	if (GemStacks[Stack].Quantity <= 0)
	{
		GemStacks.RemoveAt(Stack);
	}
	NoteChanged();
	return true;
}

bool UCataclysmInventoryComponent::AddGems(FName Gem, ECataclysmRarity Rarity, int32 Quantity)
{
	if (Gem.IsNone() || Quantity <= 0)
	{
		return false;
	}

	// A STACK OF THIS GEM AT THIS RARITY FIRST, and a new one otherwise. No limit, so this never fails for room.
	PutGems(Gem, Rarity, Quantity);
	NoteChanged();
	return true;
}

bool UCataclysmInventoryComponent::AddMaterialsAndGems(const TMap<FName, int32>& Materials,
													   const TArray<TPair<FName, ECataclysmRarity>>& Gems)
{
	bool bAdded = false;
	for (const TPair<FName, int32>& Each : Materials)
	{
		if (!Each.Key.IsNone() && Each.Value > 0)
		{
			PutMaterial(Each.Key, Each.Value);
			bAdded = true;
		}
	}
	for (const TPair<FName, ECataclysmRarity>& Each : Gems)
	{
		if (!Each.Key.IsNone())
		{
			PutGems(Each.Key, Each.Value, 1);
			bAdded = true;
		}
	}
	if (bAdded)
	{
		NoteChanged();
	}
	return bAdded;
}

bool UCataclysmInventoryComponent::PlanPutAt(int32 Slot, FIntPoint Corner, int32& OutOther, FIntPoint& OutOtherCorner) const
{
	OutOther = INDEX_NONE;
	OutOtherCorner = CataclysmBagGrid::Nowhere;
	const FCataclysmItem* Piece = ItemAt(Slot);
	const FIntPoint Size = Piece ? CellsOf(*Piece) : FIntPoint(1, 1);
	if (!Piece || !CataclysmBagGrid::IsInside(Corner, Size))
	{
		return false;
	}

	for (int32 Column = Corner.X; Column < Corner.X + Size.X; ++Column)
	{
		for (int32 Row = Corner.Y; Row < Corner.Y + Size.Y; ++Row)
		{
			const int32 Under = PieceAt(FIntPoint(Column, Row));
			if (Under == INDEX_NONE || Under == Slot || Under == OutOther)
			{
				continue;
			}
			if (OutOther != INDEX_NONE)
			{
				return false; // Two pieces lie there, and a piece changes places with one.
			}
			OutOther = Under;
		}
	}
	if (OutOther == INDEX_NONE)
	{
		return true;
	}

	// THE OTHER ONE GOES WHERE THIS ONE WAS, or else to the first free place; beside the bag only when this one stood there.
	CataclysmBagGrid::FGrid Grid = CataclysmBagGrid::GridWithout(Slots, Slot, OutOther);
	Grid.Take(Corner, Size);
	const FIntPoint OtherSize = CellsOf(Slots[OutOther].Item);
	const FIntPoint Was = CataclysmBagGrid::CornerOf(Slots[Slot]);
	OutOtherCorner = Grid.Fits(Was, OtherSize) ? Was : Grid.TakeFirst(OtherSize);
	return OutOtherCorner != CataclysmBagGrid::Nowhere || IsBeside(Slot);
}

bool UCataclysmInventoryComponent::CanPutAt(int32 Slot, FIntPoint Corner, int32& OutOther) const
{
	FIntPoint OtherCorner;
	return PlanPutAt(Slot, Corner, OutOther, OtherCorner);
}

bool UCataclysmInventoryComponent::PutAt(int32 Slot, FIntPoint Corner, int32& OutOther)
{
	FIntPoint OtherCorner;
	if (!PlanPutAt(Slot, Corner, OutOther, OtherCorner))
	{
		return false;
	}
	if (CataclysmBagGrid::CornerOf(Slots[Slot]) == Corner)
	{
		return true; // Put back where it was: nothing moved, so nothing is recorded as having changed.
	}
	Slots[Slot].Column = Corner.X;
	Slots[Slot].Row = Corner.Y;
	if (OutOther != INDEX_NONE)
	{
		Slots[OutOther].Column = OtherCorner.X;
		Slots[OutOther].Row = OtherCorner.Y;
	}

	// COUNTED AND RECORDED, because where an item lies is part of what the save holds.
	NoteChanged();
	return true;
}

bool UCataclysmInventoryComponent::Sort()
{
	TArray<CataclysmBagGrid::FSortKey> InTheBag;
	TArray<CataclysmBagGrid::FSortKey> Beside;
	for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
	{
		if (!SlotIsEmpty(Slots[Slot].Item))
		{
			(IsBeside(Slot) ? Beside : InTheBag).Add(CataclysmBagGrid::SortKeyOf(Slot, Slots[Slot].Item));
		}
	}
	InTheBag.Sort();
	Beside.Sort();
	TArray<CataclysmBagGrid::FSortKey> All = InTheBag;
	All.Append(Beside);
	All.Sort();

	// EVERYTHING IN ONE ORDER, those beside the bag included; or, when that does not fit, what is in the bag first and
	// then as many of the others as find a place.
	for (const bool bTogether : {true, false})
	{
		TArray<CataclysmBagGrid::FSortKey> Order = bTogether ? All : InTheBag;
		if (!bTogether)
		{
			Order.Append(Beside);
		}
		CataclysmBagGrid::FGrid Grid;
		TArray<FIntPoint> Corners;
		bool bFits = true;
		for (int32 Each = 0; bFits && Each < Order.Num(); ++Each)
		{
			Corners.Add(Grid.TakeFirst(Order[Each].Size));
			bFits = Corners[Each] != CataclysmBagGrid::Nowhere || (!bTogether && Each >= InTheBag.Num());
		}
		if (!bFits)
		{
			continue;
		}
		for (int32 Each = 0; Each < Order.Num(); ++Each)
		{
			Slots[Order[Each].Slot].Column = Corners[Each].X;
			Slots[Order[Each].Slot].Row = Corners[Each].Y;
		}
		Held = INDEX_NONE;
		NoteChanged();
		return true;
	}
	return false;
}

bool UCataclysmInventoryComponent::HoldSlot(int32 Slot)
{
	if (Slot != INDEX_NONE && !Slots.IsValidIndex(Slot))
	{
		return false;
	}

	// NEITHER COUNTED NOR RECORDED. Nothing about the bag changed: the same
	// items are in the same slots, and only the cursor moved.
	Held = Slot;
	return true;
}

bool UCataclysmInventoryComponent::ReplaceItemAt(int32 Slot, const FCataclysmItem& Changed, bool bAnotherBaseOfItsKind)
{
	const FCataclysmItem* Current = ItemAt(Slot);
	if (Current == nullptr)
	{
		return false;
	}
	if (Changed.Base != Current->Base
		&& !(bAnotherBaseOfItsKind
			 && UCataclysmItemModifiers::AreBasesOfOneKind(UCataclysmItemModifiers::LoadBaseTable(), Current->Base,
														   Changed.Base)))
	{
		return false;
	}

	Slots[Slot].Item = Changed;
	++Changes;
	return true;
}

bool UCataclysmInventoryComponent::RemoveItemAt(int32 Slot)
{
	if (!Slots.IsValidIndex(Slot) || SlotIsEmpty(Slots[Slot].Item))
	{
		return false;
	}

	// RESET RATHER THAN REMOVE. Taking the entry out of the array would give
	// every piece after this one another number.
	Slots[Slot] = FCataclysmCarriedSlot();

	// LEAVING COUNTS AS WELL AS ARRIVING. Section 6 says "an item entering or
	// leaving the inventory", and a record written only on arrival would hand
	// back an item the player had put down.
	NoteChanged();
	return true;
}

void UCataclysmInventoryComponent::RestoreSlots(const TArray<FCataclysmCarriedSlot>& Saved)
{
	// EACH PIECE KEEPS ITS NUMBER, AND ITS CELLS WHERE THEY ARE GOOD. A STACK IN A SAVED SLOT GOES TO ITS STORE, onto what
	// the store holds, and its entry is left empty (#2849).
	Slots.Reset();
	Slots.SetNum(Saved.Num());
	CataclysmBagGrid::FGrid Grid;
	TArray<int32> WithoutCells;
	TArray<FIntPoint> Sizes;
	Sizes.Init(FIntPoint(1, 1), Saved.Num());
	for (int32 Slot = 0; Slot < Saved.Num(); ++Slot)
	{
		const FCataclysmCarriedSlot& From = Saved[Slot];
		if (!SlotIsEmpty(From.Item))
		{
			Slots[Slot].Item = From.Item;
			Sizes[Slot] = CellsOf(From.Item);
			const FIntPoint Corner = CataclysmBagGrid::CornerOf(From);
			if (Grid.Fits(Corner, Sizes[Slot]))
			{
				Grid.Take(Corner, Sizes[Slot]);
				Slots[Slot].Column = Corner.X;
				Slots[Slot].Row = Corner.Y;
			}
			else
			{
				WithoutCells.Add(Slot);
			}
		}
		else if (From.Quantity > 0 && !From.Material.IsNone())
		{
			PutMaterial(From.Material, From.Quantity);
		}
		else if (From.Quantity > 0 && !From.Gem.IsNone())
		{
			PutGems(From.Gem, From.GemRarity, From.Quantity);
		}
	}

	// THE LARGEST FIRST, so that as few as can be stand beside the bag.
	WithoutCells.StableSort([&Sizes](int32 A, int32 B) { return CataclysmBagGrid::IsLarger(Sizes[A], Sizes[B]); });
	for (const int32 Slot : WithoutCells)
	{
		const FIntPoint Corner = Grid.TakeFirst(Sizes[Slot]);
		Slots[Slot].Column = Corner.X;
		Slots[Slot].Row = Corner.Y;
	}
	Held = INDEX_NONE;
	++Changes;
}

void UCataclysmInventoryComponent::RestoreStacks(const TArray<FCataclysmCarriedSlot>& Materials,
												 const TArray<FCataclysmCarriedSlot>& Gems)
{
	MaterialStacks.Reset();
	GemStacks.Reset();
	for (const FCataclysmCarriedSlot& Stack : Materials)
	{
		if (!Stack.Material.IsNone() && Stack.Quantity > 0)
		{
			PutMaterial(Stack.Material, Stack.Quantity);
		}
	}
	for (const FCataclysmCarriedSlot& Stack : Gems)
	{
		if (!Stack.Gem.IsNone() && Stack.Quantity > 0)
		{
			PutGems(Stack.Gem, Stack.GemRarity, Stack.Quantity);
		}
	}
	++Changes;
}

void UCataclysmInventoryComponent::RemoveEverything()
{
	Slots.Reset();
	Held = INDEX_NONE;
	MaterialStacks.Reset();
	GemStacks.Reset();

	// UNCONDITIONALLY, EVEN WHEN NOTHING WAS CARRIED. A screen reading
	// this only needs to know it cannot trust what it built last time, and
	// an extra rebuild costs one frame's work while a missed one shows the
	// player a tool tip for an item they no longer have.
	++Changes;
}

const FCataclysmItem* UCataclysmInventoryComponent::ItemAt(int32 Slot) const
{
	if (!Slots.IsValidIndex(Slot) || SlotIsEmpty(Slots[Slot].Item))
	{
		return nullptr;
	}
	return &Slots[Slot].Item;
}
