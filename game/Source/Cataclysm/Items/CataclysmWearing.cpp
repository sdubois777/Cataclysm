// Copyright Stephen Dubois. All Rights Reserved.

#include "Items/CataclysmWearing.h"

#include "Cataclysm.h"

#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "GameFramework/Pawn.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmForge.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Items/CataclysmItem.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmGameMode.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmKeptCampaign.h"

ECataclysmWearResult UCataclysmWearing::WearFromCarried(
	UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	int32 CarriedSlot,
	ECataclysmGearSlot& OutSlot,
	bool bConfirmedPastThreshold,
	int32 DifficultyTier,
	ECataclysmGearSlot Into)
{
	if (!Inventory || !Equipment)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}

	const FCataclysmItem* Carried = Inventory->ItemAt(CarriedSlot);
	if (!Carried)
	{
		// EMPTY, OR HOLDING A CRAFTING MATERIAL. ItemAt answers nothing for a
		// material rather than answering an item with no base, so both cases
		// arrive here and neither is something to wear.
		return ECataclysmWearResult::NothingToWear;
	}

	// COPIED BEFORE THE SLOT IS EMPTIED. The pointer is into the inventory's own
	// array, so removing the item would leave it pointing at a cleared slot.
	const FCataclysmItem Item = *Carried;

	// -- refuse before anything moves --------------------------------------
	// A WEAPON IS THE ONLY THING THAT CAN TAKE TWO PIECES OFF for one going on,
	// and the slot this item is vacating only makes room for one. So it needs a
	// second free slot, and the check happens here rather than after the fact:
	// a half-completed change would have to be rolled back, and a rollback has
	// failure modes of its own.
	//
	// ASKED OF THE EQUIPMENT, WHICH DECIDES IT. Issue #1515. Until Both Hands
	// Full only a two-handed weapon over two held weapons took two off. Now a
	// one-handed weapon over two two-handed ones does too, and a second
	// two-handed weapon beside a first takes none.
	//
	// EVERYTHING ELSE IS A ONE-FOR-ONE SWAP AND ALWAYS FITS, including on a full
	// bag, which is why this is not simply "refuse when the bag is full".
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const FCataclysmItemBaseRow* Base = BaseTable
		? BaseTable->FindRow<FCataclysmItemBaseRow>(
			  Item.Base, TEXT("WearFromCarried"), /*bWarnIfMissing=*/false)
		: nullptr;

	// A SLOT THE PLAYER NAMED IS ASKED ABOUT FIRST. Issue #837, slice 3. An item
	// that does not go there is refused before anything moves, so it stays in its
	// own cell: taken out and put back, AddItem would put it in the first free
	// cell.
	const bool bNamed = Into != ECataclysmGearSlot::Count;
	if (bNamed && !(Base && UCataclysmGearSlots::CandidateSlotsFor(Base->Slot).Contains(Into)))
	{
		return ECataclysmWearResult::CannotBeWorn;
	}

	// THE SAME ROOM CHECK FOR A NAMED HAND, AND IT IS EXACT THERE TOO. Two
	// weapons come off only when both hands are held, and then the hand pressed
	// does not change how many: a two-handed weapon without Both Hands Full
	// takes both from either hand, and a weapon of the other kind from the pair
	// held takes both wherever it goes.
	const bool bWeapon = Base
		&& UCataclysmGearSlots::CandidateSlotsFor(Base->Slot)
			   .Contains(ECataclysmGearSlot::Weapon1);
	const bool bTwoHanded = UCataclysmItemModifiers::IsTwoHanded(Item, BaseTable);
	if (bWeapon && Inventory->NumFreeSlots() < 1
		&& Equipment->WeaponsComingOffFor(bTwoHanded) > 1)
	{
		return ECataclysmWearResult::NoRoomInTheBag;
	}

	// ASKED AFTER THE ROOM, so a player is never asked about an equip that
	// would then be refused anyway. Issue #2687. ABOUT THE SLOT NAMED, when one
	// was: a ring pressed over a worn ring replaces it (issue #837, slice 3).
	if (!bConfirmedPastThreshold
		&& CrossingFor(Inventory, Equipment, CarriedSlot, DifficultyTier, Into).Crosses())
	{
		return ECataclysmWearResult::WouldCrossConsumptionThreshold;
	}

	// READ BEFORE THE SLOT IS EMPTIED, so the answer is about the item being
	// worn and not about whatever lands in its slot afterwards. Issue #878.
	const bool bWearingWhatIsHeld = Inventory->HeldSlot() == CarriedSlot;

	// THE HITS BEFORE ANYTHING MOVES, for the play loop's line below.
	const FCataclysmPlayLoopLog::FHits HitsBefore = FCataclysmPlayLoopLog::HitsOf(*Equipment);

	Inventory->RemoveItemAt(CarriedSlot);

	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmEquipResult Result = ECataclysmEquipResult::NotAnItem;
	if (bNamed)
	{
		Result = Equipment->EquipInto(Item, Into, First, Second);
		OutSlot = Equipment->SlotItLandsIn(Item, Into);
	}
	else
	{
		Result = Equipment->Equip(Item, First, Second, OutSlot);
	}

	if (Result != ECataclysmEquipResult::Equipped
		&& Result != ECataclysmEquipResult::Swapped)
	{
		// IT GOES STRAIGHT BACK, and it always fits: the slot it came out of is
		// still free because nothing has been put there.
		Inventory->AddItem(Item);
		return ECataclysmWearResult::CannotBeWorn;
	}

	// WEARING THE HELD ITEM ENDS THE HOLD. Ruled 2026-11-02 under issue #878.
	// The hold is a slot number and not the item, so left in place it would
	// pass to whatever lands in that slot next -- and what came off below
	// lands exactly there whenever no lower slot is free, being put in the
	// first free slot. The player would then see a piece they never
	// picked up drawn on the pointer, and the next press would move it.
	// Every wear the player chooses -- the right button's, a held item pressed
	// onto a gear slot (WearHeldInto, issue #837), the one asked about
	// first (WearAfterConfirming) and the Cataclysm.Equip command's -- comes
	// through here, so this is the one place that covers them all. Wearing a different item leaves the
	// hold where it is: that item is still in its slot.
	if (bWearingWhatIsHeld)
	{
		ReleaseHeld(Inventory);
	}

	bool bAnythingCameOff = false;
	for (const FCataclysmItem& CameOff : {First, Second})
	{
		if (CameOff.Base.IsNone())
		{
			continue;
		}
		bAnythingCameOff = true;

		// THE ANSWER IS READ. A refusal here would mean an item had been lost,
		// and the check at the top of this function is what makes it impossible;
		// if it ever happens, that check is wrong rather than this being a case
		// to handle quietly.
		if (Inventory->AddItem(CameOff) == INDEX_NONE)
		{
			UE_LOG(LogCataclysm, Error,
				   TEXT("%s came off and the bag would not take it. An item has "
						"been lost. UCataclysmWearing::WearFromCarried's room "
						"check is wrong."),
				   *CameOff.Base.ToString());
		}
	}

	// AND THE PLAY LOOP'S LINE, with the basic attack's hit before and after: the coordinating session's ruling of
	// 2026-11-19. After the equip, which refreshed the wearer's numbers as it announced the change.
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::WoreLine(
		UCataclysmForge::NameOf(Item, BaseTable, UCataclysmDropRoll::LoadAffixTable()),
		UCataclysmGearSlots::DisplayName(OutSlot), HitsBefore, FCataclysmPlayLoopLog::HitsOf(*Equipment)));

	return bAnythingCameOff ? ECataclysmWearResult::Swapped
							: ECataclysmWearResult::Worn;
}

bool UCataclysmWearing::WearPickedUp(UCataclysmEquipmentComponent* Equipment, const FCataclysmItem& Item,
									 ECataclysmGearSlot& OutSlot, FString& OutLine, int32 DifficultyTier)
{
	if (!Equipment)
	{
		return false;
	}

	// IT TAKES NOTHING OFF, or it does not go on. The probe answers for every slot of every kind: a ring with one of the
	// eight free, a one-handed weapon with a hand free and none or a one-handed one in the other.
	const FCataclysmEquipPreview Preview = Equipment->PreviewEquip(Item);
	if (!Preview.bWearable || !Preview.Replaced.IsEmpty())
	{
		return false;
	}

	// A TWO-HANDED WEAPON ONLY WITH BOTH HANDS EMPTY, which the probe already says of every character but one holding
	// Both Hands Full, whose second two-handed weapon would go beside the first.
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	if (UCataclysmItemModifiers::IsTwoHanded(Item, BaseTable)
		&& (!Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon1) || !Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2)))
	{
		return false;
	}

	// NOR PAST THE CONSUMPTION THRESHOLD. Every wear the player chooses asks first (issue #2687); this one goes to the bag.
	if (CrossingOf(Equipment, &Item, DifficultyTier).Crosses())
	{
		return false;
	}

	const FCataclysmPlayLoopLog::FHits HitsBefore = FCataclysmPlayLoopLog::HitsOf(*Equipment);
	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmGearSlot Went = ECataclysmGearSlot::Count;
	if (Equipment->Equip(Item, First, Second, Went) != ECataclysmEquipResult::Equipped)
	{
		// THE PROBE SAID OTHERWISE a few lines up, over the same slots. Nothing is said to be worn, and nothing came off:
		// `Equip` answers Swapped, never this, once it has moved something.
		UE_LOG(LogCataclysm, Error, TEXT("%s was to go on as it was picked up and did not."), *Item.Base.ToString());
		return false;
	}
	OutSlot = Went;
	OutLine = FCataclysmPlayLoopLog::WoreLine(
		UCataclysmForge::NameOf(Item, BaseTable, UCataclysmDropRoll::LoadAffixTable()),
		UCataclysmGearSlots::DisplayName(Went), HitsBefore, FCataclysmPlayLoopLog::HitsOf(*Equipment));
	return true;
}

ECataclysmWearResult UCataclysmWearing::WearHeldInto(
	UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	ECataclysmGearSlot GearSlot,
	ECataclysmGearSlot& OutSlot,
	bool bConfirmedPastThreshold,
	int32 DifficultyTier)
{
	if (!Inventory || !Equipment)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	if (!Inventory->IsHolding())
	{
		return ECataclysmWearResult::NothingHeld;
	}

	// THE HELD CELL, WORN IN THE SLOT PRESSED. WearFromCarried ends the hold when
	// the item goes on and leaves it on every refusal, the threshold question
	// included, so a "Keep it off" leaves the item on the cursor.
	return WearFromCarried(Inventory, Equipment, Inventory->HeldSlot(), OutSlot,
						   bConfirmedPastThreshold, DifficultyTier, GearSlot);
}

ECataclysmWearResult UCataclysmWearing::TakeOffInto(
	UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	ECataclysmGearSlot Slot,
	int32* OutCarriedSlot)
{
	if (!Inventory || !Equipment)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}

	if (Equipment->SlotIsEmpty(Slot))
	{
		return ECataclysmWearResult::NothingWorn;
	}

	// ANY WEAPON MAY COME OFF, THE LAST ONE INCLUDED. The project owner,
	// 2026-11-28: "Allow unarmed" (issue #2983). This used to refuse the only
	// weapon worn (ECataclysmWearResult::TheLastWeapon, from #840 and #841), and
	// the owner could not take every weapon off to put them back in the hands
	// they wanted. A character holding nothing has no weapon skills and no
	// attack, since UCataclysmWeaponSlotsComponent grants both from the worn
	// weapon type; "No attack for now" is ruled as well. docs/DECISIONS.md.

	// ASKED BEFORE THE PIECE COMES OFF. Taking it off first and finding nowhere
	// to put it would leave it held by a local variable about to go out of
	// scope, and there is no floor to drop it on from a screen.
	if (Inventory->IsFull())
	{
		return ECataclysmWearResult::NoRoomInTheBag;
	}

	FCataclysmItem TakenOff;
	if (!Equipment->Unequip(Slot, TakenOff))
	{
		return ECataclysmWearResult::NothingWorn;
	}

	const int32 LandedIn = Inventory->AddItem(TakenOff);
	if (OutCarriedSlot)
	{
		*OutCarriedSlot = LandedIn;
	}
	return ECataclysmWearResult::TakenOff;
}

// ---------------------------------------------------------------------------
// Moving a carried slot with the cursor. Issue #853.
// ---------------------------------------------------------------------------

ECataclysmWearResult UCataclysmWearing::PickUpCarried(
	UCataclysmInventoryComponent* Inventory, int32 CarriedSlot)
{
	if (!Inventory)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	if (Inventory->IsHolding())
	{
		return ECataclysmWearResult::AlreadyHolding;
	}
	if (!Inventory->GetSlots().IsValidIndex(CarriedSlot)
		|| UCataclysmInventoryComponent::SlotIsEmpty(
			   Inventory->GetSlots()[CarriedSlot]))
	{
		return ECataclysmWearResult::NothingToPickUp;
	}

	Inventory->HoldSlot(CarriedSlot);
	return ECataclysmWearResult::PickedUp;
}

ECataclysmWearResult UCataclysmWearing::PutDownCarried(
	UCataclysmInventoryComponent* Inventory, int32 CarriedSlot)
{
	if (!Inventory)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	if (!Inventory->IsHolding())
	{
		return ECataclysmWearResult::NothingHeld;
	}
	if (!Inventory->GetSlots().IsValidIndex(CarriedSlot))
	{
		return ECataclysmWearResult::NothingToPickUp;
	}

	// READ BEFORE THE SWAP, because afterwards the target holds what was on
	// the cursor and the two cases cannot be told apart.
	const int32 From = Inventory->HeldSlot();
	const bool bWasOccupied =
		!UCataclysmInventoryComponent::SlotIsEmpty(
			Inventory->GetSlots()[CarriedSlot])
		&& CarriedSlot != From;

	if (!Inventory->SwapSlots(From, CarriedSlot))
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	Inventory->HoldSlot(INDEX_NONE);

	return bWasOccupied ? ECataclysmWearResult::Exchanged
						: ECataclysmWearResult::PutDown;
}

ECataclysmWearResult UCataclysmWearing::PickUpWorn(
	UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	ECataclysmGearSlot Slot)
{
	if (!Inventory || !Equipment)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	if (Inventory->IsHolding())
	{
		return ECataclysmWearResult::AlreadyHolding;
	}

	// TAKEN OFF FIRST AND HELD SECOND, because a worn piece is not in the bag
	// and the cursor holds a carried slot. A refusal TakeOffInto makes -- a
	// full bag, the one left since issue #2983 -- comes back unchanged and
	// nothing is held.
	int32 LandedIn = INDEX_NONE;
	const ECataclysmWearResult Result =
		TakeOffInto(Inventory, Equipment, Slot, &LandedIn);
	if (Result != ECataclysmWearResult::TakenOff)
	{
		return Result;
	}

	if (LandedIn == INDEX_NONE)
	{
		// IT CAME OFF AND IS IN THE BAG, so nothing is lost; only the cursor
		// missed it. Reported as taken off rather than picked up, because that
		// is what happened.
		return ECataclysmWearResult::TakenOff;
	}

	Inventory->HoldSlot(LandedIn);
	return ECataclysmWearResult::PickedUp;
}

void UCataclysmWearing::ReleaseHeld(UCataclysmInventoryComponent* Inventory)
{
	if (Inventory)
	{
		Inventory->HoldSlot(INDEX_NONE);
	}
}

ECataclysmWearResult UCataclysmWearing::DropCarried(
	UCataclysmInventoryComponent* Inventory, int32 CarriedSlot, UWorld* World,
	const FVector& At)
{
	if (!Inventory)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}

	const TArray<FCataclysmCarriedSlot>& Slots = Inventory->GetSlots();
	if (!Slots.IsValidIndex(CarriedSlot)
		|| UCataclysmInventoryComponent::SlotIsEmpty(Slots[CarriedSlot]))
	{
		return ECataclysmWearResult::NothingToDrop;
	}

	// COPIED BEFORE ANYTHING IS EMPTIED. RemoveItemAt overwrites the slot, so a
	// reference into the array would be reading freed contents by the time the
	// spawn needed them.
	const FCataclysmCarriedSlot Leaving = Slots[CarriedSlot];

	// THE FLOOR IS ASKED FIRST. If this fails the item is still in the bag and
	// the character has lost nothing, which is this class's one rule. Emptying
	// the slot first would destroy the item on a failed spawn, and a spawn is
	// the only step here that can fail for a reason the rules did not choose.
	// THE TWO NAMES FOR THE COUNT ARE NOT THE SAME. A carried slot calls it
	// `Quantity` and a drop on the floor calls it `MaterialQuantity`, or
	// `GemQuantity` for a gem stack, which lies on the floor whole as one gem
	// drop (issue #46, slice G5; until it, G2 refused to drop gems at all).
	const bool bGems = !Leaving.Gem.IsNone();
	if (!UCataclysmDropSpawner::PutOnTheFloor(World, At, Leaving.Item,
											  Leaving.Material,
											  bGems ? 0 : Leaving.Quantity, /*Gold=*/0,
											  Leaving.Gem, Leaving.GemRarity,
											  bGems ? Leaving.Quantity : 0))
	{
		return ECataclysmWearResult::TheFloorRefusedIt;
	}

	Inventory->RemoveItemAt(CarriedSlot);

	// THE CURSOR IS ONLY RELEASED WHEN IT WAS POINTING AT THIS SLOT. Dropping by
	// console command while a screen holds a different slot must not silently
	// put that other item down.
	if (Inventory->HeldSlot() == CarriedSlot)
	{
		ReleaseHeld(Inventory);
	}

	return ECataclysmWearResult::Dropped;
}

// ---------------------------------------------------------------------------
// Both Hands Full taken away. Issue #1515.
// ---------------------------------------------------------------------------

namespace CataclysmBothHandsFull
{
	/** Whether each hand holds a two-handed weapon, whatever allows it. */
	bool HoldsTwoTwoHanded(const UCataclysmEquipmentComponent& Equipment)
	{
		const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
		const FCataclysmItem* First = Equipment.EquippedAt(ECataclysmGearSlot::Weapon1);
		const FCataclysmItem* Second = Equipment.EquippedAt(ECataclysmGearSlot::Weapon2);
		return First && Second && UCataclysmItemModifiers::IsTwoHanded(*First, BaseTable)
			&& UCataclysmItemModifiers::IsTwoHanded(*Second, BaseTable);
	}
}

FString UCataclysmWearing::RefusalForGivingUpBothHandsFull(const UCataclysmInventoryComponent* Inventory,
														   const UCataclysmEquipmentComponent* Equipment)
{
	if (!Inventory || !Equipment || !Inventory->IsFull() || !CataclysmBothHandsFull::HoldsTwoTwoHanded(*Equipment))
	{
		return FString();
	}
	return FString::Printf(
		TEXT("Make room in your bag for %s first: without these points you can hold only one two-handed weapon."),
		*UCataclysmForge::NameOf(*Equipment->EquippedAt(ECataclysmGearSlot::Weapon2),
								 UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable()));
}

ECataclysmWearResult UCataclysmWearing::ReturnSecondTwoHandedWeapon(
	UCataclysmInventoryComponent* Inventory, UCataclysmEquipmentComponent* Equipment,
	UWorld* World, const FVector& At)
{
	if (!Inventory || !Equipment)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}

	// ONLY TWO TWO-HANDED WEAPONS HELD WITHOUT THE OPTION. Every other loadout
	// is one the rules allow, so there is nothing to return.
	if (!CataclysmBothHandsFull::HoldsTwoTwoHanded(*Equipment) || Equipment->MayHoldTwoTwoHanded())
	{
		return ECataclysmWearResult::NothingWorn;
	}

	// TO THE BAG WHEN IT HAS ROOM, which a respec has asked before it takes the option away
	// (`RefusalForGivingUpBothHandsFull`). Ruled 2026-12-21.
	if (!Inventory->IsFull())
	{
		FCataclysmItem TakenOff;
		Equipment->Unequip(ECataclysmGearSlot::Weapon2, TakenOff);
		Inventory->AddItem(TakenOff);
		return ECataclysmWearResult::TakenOff;
	}

	// AND ON THE FLOOR WHEN IT HAS NONE, asked first, as DropCarried asks it:
	// a refused spawn leaves the weapon held rather than destroyed.
	const FCataclysmItem Leaving = *Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
	if (!UCataclysmDropSpawner::PutOnTheFloor(World, At, Leaving, NAME_None, 0))
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("%s is a second two-handed weapon held without Both Hands "
					"Full, the bag is full and the floor refused it, so it is "
					"still held."),
			   *Leaving.Base.ToString());
		return ECataclysmWearResult::TheFloorRefusedIt;
	}
	FCataclysmItem Gone;
	Equipment->Unequip(ECataclysmGearSlot::Weapon2, Gone);
	return ECataclysmWearResult::Dropped;
}

ECataclysmWearResult UCataclysmWearing::WearAfterConfirming(
	UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	int32 CarriedSlot,
	const FCataclysmItem& AskedAbout,
	ECataclysmGearSlot& OutSlot,
	int32 DifficultyTier,
	ECataclysmGearSlot Into)
{
	if (!Inventory || !Equipment)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}

	// EVERY SAVED FIELD COMPARED, not the base alone: two helms of one base are
	// two items, and the yes was given about one of them.
	const FCataclysmItem* Now = Inventory->ItemAt(CarriedSlot);
	if (!Now || !FCataclysmItem::StaticStruct()->CompareScriptStruct(Now, &AskedAbout, PPF_None))
	{
		return ECataclysmWearResult::NoLongerThere;
	}
	return WearFromCarried(Inventory, Equipment, CarriedSlot, OutSlot,
						   /*bConfirmedPastThreshold=*/true, DifficultyTier, Into);
}

FCataclysmThresholdCrossing UCataclysmWearing::CrossingFor(
	const UCataclysmInventoryComponent* Inventory,
	UCataclysmEquipmentComponent* Equipment,
	int32 CarriedSlot,
	int32 DifficultyTier,
	ECataclysmGearSlot Into)
{
	return CrossingOf(Equipment, Inventory ? Inventory->ItemAt(CarriedSlot) : nullptr, DifficultyTier, Into);
}

FCataclysmThresholdCrossing UCataclysmWearing::CrossingOf(
	UCataclysmEquipmentComponent* Equipment,
	const FCataclysmItem* Item,
	int32 DifficultyTier,
	ECataclysmGearSlot Into)
{
	FCataclysmThresholdCrossing Crossing;
	Crossing.Tier = DifficultyTier > 0 ? DifficultyTier : ACataclysmGameMode::DifficultyTierIn(Equipment);
	Crossing.Threshold = UCataclysmEquipmentComponent::ConsumptionThresholdFor(Crossing.Tier);
	if (!Equipment)
	{
		return Crossing;
	}
	// AS THE THRESHOLD COUNTS IT (Residue Protocols, #2741's crafting slice C6).
	Crossing.Now = CountedWornResidue(Equipment, Equipment->WornResidue());
	Crossing.After = Crossing.Now;
	if (Item)
	{
		Crossing.After = CountedWornResidue(Equipment, Equipment->WornResidueIfEquipped(*Item, Into));
	}
	const APawn* Wearer = Cast<APawn>(Equipment->GetOwner());
	const ACataclysmPlayerState* State = Wearer ? Wearer->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	Crossing.bUnmarked = State && !State->IsMarkedByConsumption();
	Crossing.bPracticeFight = UCataclysmKeptCampaign::IsKeptIn(Equipment);
	return Crossing;
}

float UCataclysmWearing::CountedWornResidueOf(float WornResidue, float IgnoredShare)
{
	return WornResidue * (1.0f - FMath::Clamp(IgnoredShare, 0.0f, 1.0f));
}

float UCataclysmWearing::IgnoredWornResidueShare(const UObject* WorldContext)
{
	return UCataclysmGameInstance::EmpireTreePlayerBonusesFor(WorldContext).WornResidueIgnored;
}

float UCataclysmWearing::CountedWornResidue(const UObject* WorldContext, float WornResidue)
{
	return CountedWornResidueOf(WornResidue, IgnoredWornResidueShare(WorldContext));
}

bool UCataclysmWearing::StandsPastTheThresholdUnmarked(UCataclysmEquipmentComponent* Equipment)
{
	const FCataclysmThresholdCrossing AsItIs = CrossingFor(nullptr, Equipment, INDEX_NONE);
	return AsItIs.bUnmarked && AsItIs.Now >= AsItIs.Threshold;
}

FString UCataclysmWearing::ThresholdQuestion(const FString& ItemName,
											 const FCataclysmThresholdCrossing& Crossing)
{
	// AND THE CONSEQUENCE, IN THE DESIGN'S WORDS, now that the double exists (issue #2688): `docs/Cataclysm_GDD_v2.md`,
	// "What crossing it does", its first two sentences word for word, and since issue #2693 a third of this game's own: a
	// kill by the double loses the run.
	return FString::Printf(
		TEXT("Wearing %s brings your Worn Residue to %d, past this tier's Consumption Threshold of %d. %s"),
		ItemName.IsEmpty() ? TEXT("this") : *ItemName, FMath::RoundToInt(Crossing.After),
		FMath::RoundToInt(Crossing.Threshold),
		Crossing.bPracticeFight ? ThresholdConsequenceInPractice : ThresholdConsequence);
}

FString UCataclysmWearing::Explain(ECataclysmWearResult Result)
{
	switch (Result)
	{
	case ECataclysmWearResult::Worn:
		return TEXT("Worn.");
	case ECataclysmWearResult::Swapped:
		return TEXT("Worn, and what came off is in the bag.");
	case ECataclysmWearResult::TakenOff:
		return TEXT("Taken off and put in the bag.");
	case ECataclysmWearResult::NothingToWear:
		return TEXT("There is nothing there to wear.");
	case ECataclysmWearResult::NothingWorn:
		return TEXT("Nothing is worn there.");
	case ECataclysmWearResult::CannotBeWorn:
		return TEXT("That goes in no slot this character has.");
	case ECataclysmWearResult::NoRoomInTheBag:
		return TEXT("There is no room in the bag, so nothing was moved.");
	case ECataclysmWearResult::NothingToWorkWith:
		return TEXT("This character has no inventory or no equipment.");
	case ECataclysmWearResult::PickedUp:
		return TEXT("Picked up.");
	case ECataclysmWearResult::PutDown:
		return TEXT("Put down.");
	case ECataclysmWearResult::Exchanged:
		return TEXT("Put down, and the two changed places.");
	case ECataclysmWearResult::NothingToPickUp:
		return TEXT("There is nothing there to pick up.");
	case ECataclysmWearResult::NothingHeld:
		return TEXT("Nothing is being held.");
	case ECataclysmWearResult::AlreadyHolding:
		return TEXT("Something is already being held. Put it down first.");
	case ECataclysmWearResult::Dropped:
		return TEXT("Dropped on the floor in front of you.");
	case ECataclysmWearResult::NothingToDrop:
		return TEXT("There is nothing there to drop.");
	case ECataclysmWearResult::TheFloorRefusedIt:
		return TEXT("It could not be put on the floor, so it is still in "
					"the bag.");
	case ECataclysmWearResult::WouldCrossConsumptionThreshold:
		return TEXT("Wearing it would take your Worn Residue past this tier's "
					"Consumption Threshold, so it was not put on. Confirm to "
					"wear it.");
	case ECataclysmWearResult::NoLongerThere:
		return TEXT("It is no longer where it was when you were asked, so "
					"nothing was put on.");
	}
	return FString();
}
