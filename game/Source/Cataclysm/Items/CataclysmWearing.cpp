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
	const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
	const FCataclysmItemBaseRow* Base = BaseTable
		? BaseTable->FindRow<FCataclysmItemBaseRow>(
			  Item.Base, TEXT("WearFromCarried"), /*bWarnIfMissing=*/false)
		: nullptr;

	// A SLOT THE PLAYER NAMED IS ASKED ABOUT FIRST. Issue #837, slice 3. An item
	// that does not go there is refused before anything moves.
	const bool bNamed = Into != ECataclysmGearSlot::Count;
	if (bNamed && !(Base && UCataclysmGearSlots::CandidateSlotsFor(Base->Slot).Contains(Into)))
	{
		return ECataclysmWearResult::CannotBeWorn;
	}

	// EVERYTHING THAT COMES OFF MUST FIND A PLACE, the cells this piece leaves among them. ASKED OF THE EQUIPMENT, WHICH
	// DECIDES WHAT COMES OFF: two weapons for one going on, or a longer weapon than the one that goes on. A one-for-one
	// change of pieces of one size always fits, on a full bag too.
	const FCataclysmEquipPreview Preview = Equipment->PreviewEquip(Item, Into);
	if (!Preview.bWearable)
	{
		return ECataclysmWearResult::CannotBeWorn;
	}
	if (!Inventory->HasRoomForThese(Preview.Replaced, CarriedSlot))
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

	// THE HITS BEFORE ANYTHING MOVES, for the play loop's line below.
	const FCataclysmPlayLoopLog::FHits HitsBefore = FCataclysmPlayLoopLog::HitsOf(*Equipment);

	FCataclysmItem First;
	FCataclysmItem Second;
	ECataclysmEquipResult Result = ECataclysmEquipResult::NotAnItem;
	{
		// A SECOND TWO-HANDED WEAPON CAN COME INTO THE BAG WHILE THIS ONE GOES ON (`ReturnSecondTwoHandedWeapon`).
		TGuardValue<bool> OneRecord(Inventory->bRecordWaits, true);
		if (bNamed)
		{
			Result = Equipment->EquipInto(Item, Into, First, Second);
			OutSlot = Equipment->SlotItLandsIn(Item, Into);
		}
		else
		{
			Result = Equipment->Equip(Item, First, Second, OutSlot);
		}
	}

	if (Result != ECataclysmEquipResult::Equipped
		&& Result != ECataclysmEquipResult::Swapped)
	{
		// NOTHING MOVED, and the piece is still in the bag: it leaves only below.
		return ECataclysmWearResult::CannotBeWorn;
	}

	// WEARING THE HELD ITEM ENDS THE HOLD. Ruled 2026-11-02 under issue #878. The hold is a piece's number, and what came
	// off takes that number next. Every wear the player chooses comes through here. Wearing a different item leaves the
	// hold where it is.
	if (Inventory->HeldSlot() == CarriedSlot)
	{
		ReleaseHeld(Inventory);
	}

	// THE BAG CHANGES LAST AND ONCE, so the character record its change writes holds the piece worn and what came off. Until
	// 2026-12-31 the piece left the bag before it was worn, and the record written then held it nowhere.
	TArray<FCataclysmItem> CameOff;
	for (const FCataclysmItem& Each : {First, Second})
	{
		if (!Each.Base.IsNone())
		{
			CameOff.Add(Each);
		}
	}
	Inventory->ExchangeItemAt(CarriedSlot, CameOff);

	// AND THE PLAY LOOP'S LINE, with the basic attack's hit before and after: the coordinating session's ruling of
	// 2026-11-19. After the equip, which refreshed the wearer's numbers as it announced the change.
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::WoreLine(
		UCataclysmForge::NameOf(Item, BaseTable, UCataclysmDropRoll::LoadAffixTable()),
		UCataclysmGearSlots::DisplayName(OutSlot), HitsBefore, FCataclysmPlayLoopLog::HitsOf(*Equipment)));

	return CameOff.IsEmpty() ? ECataclysmWearResult::Worn : ECataclysmWearResult::Swapped;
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
	if (!Inventory->HasRoomForThese({*Equipment->EquippedAt(Slot)}))
	{
		return ECataclysmWearResult::NoRoomInTheBag;
	}

	FCataclysmItem TakenOff;
	{
		// A SECOND TWO-HANDED WEAPON CAN COME OFF WITH IT, and a record written then would hold this piece nowhere.
		TGuardValue<bool> OneRecord(Inventory->bRecordWaits, true);
		if (!Equipment->Unequip(Slot, TakenOff))
		{
			return ECataclysmWearResult::NothingWorn;
		}
	}

	const int32 LandedIn = Inventory->Stow(TakenOff);
	if (OutCarriedSlot)
	{
		*OutCarriedSlot = LandedIn;
	}
	return ECataclysmWearResult::TakenOff;
}

// ---------------------------------------------------------------------------
// Moving a carried piece with the cursor. Issue #853.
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
	UCataclysmInventoryComponent* Inventory, FIntPoint Corner)
{
	if (!Inventory)
	{
		return ECataclysmWearResult::NothingToWorkWith;
	}
	if (!Inventory->IsHolding())
	{
		return ECataclysmWearResult::NothingHeld;
	}

	int32 Other = INDEX_NONE;
	if (!Inventory->PutAt(Inventory->HeldSlot(), Corner, Other))
	{
		return ECataclysmWearResult::DoesNotFitThere;
	}

	// THE PIECE THAT LAY THERE IS HELD NEXT, so the player says where it goes. It is in the bag already.
	Inventory->HoldSlot(Other);
	return Other != INDEX_NONE ? ECataclysmWearResult::Exchanged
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
	if (!Inventory || !Equipment || !CataclysmBothHandsFull::HoldsTwoTwoHanded(*Equipment)
		|| Inventory->HasRoomForThese({*Equipment->EquippedAt(ECataclysmGearSlot::Weapon2)}))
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
	if (Inventory->HasRoomForThese({*Equipment->EquippedAt(ECataclysmGearSlot::Weapon2)}))
	{
		FCataclysmItem TakenOff;
		Equipment->Unequip(ECataclysmGearSlot::Weapon2, TakenOff);
		Inventory->Stow(TakenOff);
		return ECataclysmWearResult::TakenOff;
	}

	// AND ON THE FLOOR WHEN IT HAS NONE, asked first, as DropCarried asks it:
	// a refused spawn leaves the weapon held rather than destroyed.
	const FCataclysmItem Leaving = *Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
	if (!UCataclysmDropSpawner::PutOnTheFloor(World, At, Leaving, NAME_None, 0))
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("%s is a second two-handed weapon held without Both Hands "
					"Full, the bag has no room for it and the floor refused it, so it is "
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

FString UCataclysmWearing::NameOfWhatHasNoRoom(const UCataclysmInventoryComponent* Inventory,
											   UCataclysmEquipmentComponent* Equipment, int32 CarriedSlot,
											   ECataclysmGearSlot GearSlot)
{
	if (!Inventory || !Equipment)
	{
		return FString();
	}
	TArray<FCataclysmItem> ComingOff;
	if (const FCataclysmItem* GoingOn = Inventory->ItemAt(CarriedSlot))
	{
		ComingOff = Equipment->PreviewEquip(*GoingOn, GearSlot).Replaced;
	}
	else if (const FCataclysmItem* Worn = Equipment->EquippedAt(GearSlot))
	{
		ComingOff.Add(*Worn);
	}

	// THE ONE THAT DOES NOT FIT ALONE, or the last when each would and they do not together.
	const FCataclysmItem* Without = nullptr;
	for (const FCataclysmItem& Each : ComingOff)
	{
		Without = &Each;
		if (!Inventory->HasRoomForThese({Each}, CarriedSlot))
		{
			break;
		}
	}
	return Without ? UCataclysmForge::NameOf(*Without, UCataclysmItemModifiers::LoadBaseTable(),
											 UCataclysmDropRoll::LoadAffixTable())
				   : FString();
}

FString UCataclysmWearing::NoRoomLine(const FString& Name, const UCataclysmInventoryComponent* Bag)
{
	if (Bag && Bag->NumBeside() > 0)
	{
		return TEXT("Put away what lies beside the bag first.");
	}
	return FString::Printf(TEXT("No room in the bag for %s."), Name.IsEmpty() ? TEXT("it") : *Name);
}

FString UCataclysmWearing::Explain(ECataclysmWearResult Result, const FString& WithoutRoom)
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
		return NoRoomLine(WithoutRoom);
	case ECataclysmWearResult::NothingToWorkWith:
		return TEXT("This character has no inventory or no equipment.");
	case ECataclysmWearResult::PickedUp:
		return TEXT("Picked up.");
	case ECataclysmWearResult::PutDown:
		return TEXT("Put down.");
	case ECataclysmWearResult::Exchanged:
		return TEXT("Put down, and what lay there is held.");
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
	case ECataclysmWearResult::DoesNotFitThere:
		return TEXT("It does not fit there.");
	case ECataclysmWearResult::NoLongerThere:
		return TEXT("It is no longer where it was when you were asked, so "
					"nothing was put on.");
	}
	return FString();
}
