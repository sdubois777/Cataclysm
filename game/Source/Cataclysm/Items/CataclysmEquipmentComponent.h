// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/CataclysmItem.h"
// FOR FCataclysmWeaponCarrying, WHICH WornWeaponsCarrying BELOW RETURNS: each worn weapon with its own damage types, for
// the skill pool (the owner's "Each weapon its own types", 2026-12-03).
#include "AbilitySystem/CataclysmWeaponSkills.h"
// FOR ECataclysmPoolFill, WHICH RefreshAttributes BELOW TAKES A DEFAULT VALUE
// OF. A forward declaration will not do: naming an enumerator of a scoped enum
// in a default argument needs the complete type. Issue #1054.
#include "Character/CataclysmPlayerClassStats.h"

#include "CataclysmEquipmentComponent.generated.h"

class UAbilitySystemComponent;
class UDataTable;
struct FCataclysmPlayerBuild;

/**
 * Every place a character can wear one item.
 *
 * WHERE THE LIST COMES FROM. The Item Slots section of
 * `docs/Cataclysm_GDD_v2.md`: seven armour pieces, eight rings, a necklace, a
 * relic, and weapons. `game/Data/ItemBases.csv` carries a `Slot` column whose
 * values are exactly Head, Chest, Shoulders, Gloves, Pants, Boots, Belt,
 * Necklace, Relic, Ring and Weapon, so the data and the document already agree
 * and this enum is the third statement of the same list.
 *
 * EIGHT RINGS ARE WRITTEN OUT RATHER THAN COUNTED. A slot is a place a player
 * puts something, and the interface has to name each one; a ring count with an
 * index would make "which ring did I take off" a thing the caller computes.
 * `UCataclysmGearSlots::RingSlots` is the list, so nothing hard-codes eight.
 *
 * TWO WEAPON SLOTS AND NEITHER IS THE MAIN HAND. The Item Slots section states
 * it outright: this game blends two weapons into one swing, summing their base
 * damage and averaging their attack speed, so "there is no primary hand" and the
 * pair stays unordered. The two entries are interchangeable, and which one an
 * item lands in carries no meaning. A two-handed weapon occupies both -- see
 * UCataclysmEquipmentComponent::TwoHandedOccupiesBothWeaponSlots.
 *
 * THE FOUR POTION SLOTS ARE DELIBERATELY ABSENT. The design lists them under
 * Consumables and they are not gear: a potion is a thing you drink, its
 * behaviour is undesigned, and it grants no stats to accumulate. Four entries
 * nothing could ever fill would make every count and every test here report a
 * character as part-equipped forever. Issue #806 is where potions are asked for.
 */
UENUM(BlueprintType)
enum class ECataclysmGearSlot : uint8
{
	Head		UMETA(DisplayName = "Head"),
	Chest		UMETA(DisplayName = "Chest"),
	Shoulders	UMETA(DisplayName = "Shoulders"),
	Gloves		UMETA(DisplayName = "Gloves"),
	Pants		UMETA(DisplayName = "Pants"),
	Boots		UMETA(DisplayName = "Boots"),
	Belt		UMETA(DisplayName = "Belt"),

	Necklace	UMETA(DisplayName = "Necklace"),
	Relic		UMETA(DisplayName = "Relic"),

	Ring1		UMETA(DisplayName = "Ring 1"),
	Ring2		UMETA(DisplayName = "Ring 2"),
	Ring3		UMETA(DisplayName = "Ring 3"),
	Ring4		UMETA(DisplayName = "Ring 4"),
	Ring5		UMETA(DisplayName = "Ring 5"),
	Ring6		UMETA(DisplayName = "Ring 6"),
	Ring7		UMETA(DisplayName = "Ring 7"),
	Ring8		UMETA(DisplayName = "Ring 8"),

	Weapon1		UMETA(DisplayName = "Weapon 1"),
	Weapon2		UMETA(DisplayName = "Weapon 2"),

	Count		UMETA(Hidden),
};

/**
 * What a request to wear something did.
 *
 * IT ANSWERS RATHER THAN ASSUMES, for the same reason
 * `UCataclysmInventoryComponent::AddItem` does. An equip can fail, and a caller
 * that treats failure as success has taken an item out of the bag and put it
 * nowhere, which destroys it.
 */
UENUM(BlueprintType)
enum class ECataclysmEquipResult : uint8
{
	/** It went on, and nothing came off. */
	Equipped				UMETA(DisplayName = "Equipped"),

	/** It went on and what was already there came off. See the swapped-out item. */
	Swapped					UMETA(DisplayName = "Equipped, and something came off"),

	/** The item has no base, so it is not an item. */
	NotAnItem				UMETA(DisplayName = "Not an item"),

	/** Its base names no slot, or names one this character does not have. */
	NoSlotForThisItem		UMETA(DisplayName = "No slot for this item"),

	/** A slot was named explicitly and this item does not belong in it. */
	WrongSlotForThisItem	UMETA(DisplayName = "Wrong slot for this item"),

	/** The item bases table could not be read, so nothing could be judged. */
	NoBaseTable				UMETA(DisplayName = "The item bases table is missing"),
};

/**
 * What `Equip` would do with an item, found without doing it. Issue #832, the comparison a carried item's tooltip
 * makes, and issue #2687's question before a crossing, which both ask it through
 * `UCataclysmEquipmentComponent::PreviewEquip`.
 *
 * A PLAIN STRUCT AND NOT A USTRUCT: it is a return value read at once by C++ and never saved, replicated or shown to a
 * Blueprint.
 */
struct FCataclysmEquipPreview
{
	/** Whether `Equip` would put it on. When false, nothing below is filled. */
	bool bWearable = false;

	/** Where it would go: the slot `Equip` reports in its `OutSlot`. `Count` when it would not go on. */
	ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;

	/**
	 * What would come off, in the order `Equip` reports it: its `OutRemoved`, then its `OutAlsoRemoved`. Empty when
	 * nothing would. TWO ONLY FOR A WEAPON, a two-handed weapon over two held being the ordinary case.
	 */
	TArray<FCataclysmItem> Replaced;

	/** Every slot as it would be afterwards, `SlotCount` long, in the enum's order. Empty when it would not go on. */
	TArray<FCataclysmItem> SlotsAfter;
};

/**
 * What a character is wearing, and the one thing that makes gear matter.
 *
 * WHY THIS EXISTS. Issue #828. Before it, loot dropped, went into the 48-slot
 * carried bag, and could never be worn: there was no slot to put it in and
 * nothing would have happened if there were. Every character at a given level
 * was identical, whatever they found.
 *
 * **ALMOST NONE OF THE WORK IS HERE, AND THAT IS THE POINT.** The parts were all
 * built and tested already and simply had nothing joining them:
 *
 *   `UCataclysmItemModifiers::ModifiersFor` turns one item into stat modifiers.
 *   It existed with **no caller anywhere outside the automation tests**.
 *
 *   `UCataclysmItemModifiers::AccumulateInto` sums those across several items.
 *   Same.
 *
 *   `UCataclysmStatPipeline::Evaluate` combines a base value with modifiers
 *   through the three-bucket rule. At runtime it was used only for skill damage.
 *
 *   `UCataclysmPlayerClassStats::ApplyTo` writes stats onto the ability system.
 *   It wrote the class stat line and nothing else.
 *
 * This component holds the items, hands them to the first two, and hands the
 * result to the last two. It computes nothing about what an affix is worth.
 *
 * WHAT IT DOES NOT DO. Gear levelling, sockets and gems (#46). Tooltips (#733).
 * Potions. Moving items around the bag. Every enchantment's effect is gathered
 * here, including a set's bonuses, which `AccumulateEnchantmentsInto` turns on
 * by counting the worn pieces carrying that set (#45). It also does not
 * decide what the player sees; `UCataclysmEquipmentScreen` does that, for the
 * same reason `UCataclysmInventoryScreen` is separate from its widget -- the
 * automation test command passes `-nullrhi`, so nothing that reaches the screen
 * can be watched by a test.
 *
 * NOTHING HERE NEEDS RENDERING, so unlike the effects work every rule in this
 * file is covered by an ordinary automation test. Issue #559 does not apply.
 */
UCLASS(ClassGroup = (Cataclysm), meta = (BlueprintSpawnableComponent))
class CATACLYSM_API UCataclysmEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCataclysmEquipmentComponent();

	/** How many places there are to wear something. */
	static constexpr int32 SlotCount = static_cast<int32>(ECataclysmGearSlot::Count);

	// -- what is worn ------------------------------------------------------

	/** The item in a slot, or null when it is empty or the slot is out of range. */
	const FCataclysmItem* EquippedAt(ECataclysmGearSlot Slot) const;

	/**
	 * Puts a changed copy of the item worn in a slot back in that slot, and announces the change, so the wearer's stat
	 * line is refreshed for it: the forge raising a worn piece a gear level (`UCataclysmForgeCraft::Upgrade`). Issue
	 * #2742's follow-up, ruled 2026-11-19.
	 *
	 * NOT `Equip`, which decides a slot and takes off what is there: this is the same piece, changed, in its own slot.
	 *
	 * REFUSED, CHANGING NOTHING, for an empty slot or one outside the range, and for a replacement of another base.
	 *
	 * @param bAnotherBaseOfItsKind the forge's Change Base (2026-12-30): the replacement may be of another base of the
	 *        worn piece's kind (`UCataclysmItemModifiers::AreBasesOfOneKind`), which fits the same slot and the same
	 *        hand. A base of another kind is refused with it as without it.
	 */
	bool ReplaceEquippedAt(ECataclysmGearSlot Slot, const FCataclysmItem& Changed, bool bAnotherBaseOfItsKind = false);

	/** Whether a slot holds an item. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Equipment")
	bool SlotIsEmpty(ECataclysmGearSlot Slot) const;

	/** How many slots hold an item. A two-handed weapon counts once. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Equipment")
	int32 NumEquipped() const;

	/**
	 * Worn Residue: the Cataclysmic Residue on every item worn, summed. Issue #1251.
	 *
	 * `docs/Cataclysm_GDD_v2.md`, "Worn Residue and Consumption": "the sum of the residue on every item the character
	 * currently has equipped. It is a property of the character, it changes whenever equipment changes". So it is
	 * COMPUTED, never stored: a carried item is not counted, and a two-handed weapon, which fills one slot and leaves
	 * the other empty, is counted once.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Equipment")
	float WornResidue() const;

	/** `WornResidue`'s sum over any list of slots: every item in them that is an item. */
	static float WornResidueOf(const TArray<FCataclysmItem>& WornSlots);

	/**
	 * Sets the residue on every worn item to zero, and announces the change when any held some. Issue #2688.
	 * `docs/Cataclysm_GDD_v2.md`, "Worn Residue and Consumption": "If the player kills the double, residue is set to
	 * zero on every equipped item. The character keeps its equipment and the run continues." What is carried keeps its
	 * residue: only the equipped items are named. Killing the double is the one caller in play.
	 *
	 * @return how many worn items held residue and now hold none
	 */
	int32 ClearResidueOnEveryWornItem();

	/**
	 * The Consumption Threshold for a difficulty tier, held to tiers 1 to 8: the Worn Residue at or past which an
	 * equip is to be confirmed first. The design document's table, one per tier, and
	 * `tools/tests/test_the_consumption_threshold_is_the_designs.py` holds this and that table to one set of numbers.
	 * Issue #1251.
	 */
	static float ConsumptionThresholdFor(int32 DifficultyTier);

	/**
	 * The Worn Residue there would be if this item were put on the way `Equip` would put it on, counting whatever
	 * that would take off. Issue #2687, the question asked before an equip crosses the Consumption Threshold.
	 *
	 * `Equip` ITSELF DECIDES, THROUGH `PreviewEquip`, which runs it on slots it puts back; the total is read from the
	 * slots it reports. Since issue #832 the tooltip's comparison asks the same function, so the two questions cannot
	 * disagree about where an item goes. Not const, for `PreviewEquip`'s reason.
	 *
	 * An item `Equip` refuses changes nothing, so the answer is the Worn Residue now.
	 *
	 * @param Into  a slot the player named, for a held item pressed onto a gear slot (issue #837, slice 3): the
	 *              total is then the one `EquipInto` that slot would leave. `Count`, the default, is `Equip`'s choice.
	 */
	float WornResidueIfEquipped(const FCataclysmItem& Item, ECataclysmGearSlot Into = ECataclysmGearSlot::Count);

	/**
	 * What `Equip` would do with this item, found by running it and putting everything back. Issue #832, the tooltip's
	 * comparison; `WornResidueIfEquipped` asks it too.
	 *
	 * `Equip` ITSELF DECIDES, ON A COPY THAT IS PUT BACK. Which slot an item goes to and what comes off with it -- the
	 * first free ring slot or the ring `UCataclysmGearSlots::SlotToReplace` names, a two-handed weapon over two held
	 * ones, Both Hands Full read off the owner's ability system -- is decided in `Equip` and `EquipInto`, and a second
	 * copy of that rule written for a preview would one day disagree with the first. So the slots are copied, `Equip`
	 * runs on them with nothing announced, what went where and what came off are recorded, and the slots and the change
	 * count are put back as they were.
	 * Nothing leaves the component, so nothing can be lost, and no listener hears of it. Not const for that reason
	 * alone.
	 *
	 * NOT `UCataclysmWearing::WearFromCarried`'S REFUSALS: a full bag refusing a weapon that would take two off is the
	 * wearer's rule, not `Equip`'s, and a preview of such an item still says what `Equip` would do.
	 *
	 * @param Into  a slot the player named: `EquipInto` that slot runs instead of `Equip`, on the same copy put back.
	 *              Issue #837, slice 3, a held item pressed onto a gear slot, whose threshold question has to be about
	 *              the slot pressed: a ring pressed over a worn ring replaces it, where `Equip` would add it in a free
	 *              slot, or, with every ring slot full, replace the one `UCataclysmGearSlots::SlotToReplace` names.
	 *              `Count`, the default, is `Equip`'s choice.
	 */
	FCataclysmEquipPreview PreviewEquip(const FCataclysmItem& Item, ECataclysmGearSlot Into = ECataclysmGearSlot::Count);

	/**
	 * The player's numbers `RefreshAttributes` reads before it gathers: the owning pawn's player state's, through
	 * `FCataclysmPlayerBuild::NumbersOf`. Issue #832: the tooltip's comparison gathers a stand-in's stats through
	 * `RefreshAttributesAs` with these, so it reads the player exactly as the live refresh does.
	 *
	 * @return false, leaving `OutNumbers` alone, when the owner is not a pawn with a player state; a refresh then
	 *         gathers with no build
	 */
	bool PlayerNumbers(FCataclysmPlayerBuild& OutNumbers) const;

	/** Every slot, in the enum's order. Always SlotCount long. */
	const TArray<FCataclysmItem>& GetSlots() const { return Slots; }

	/**
	 * Whether the weapon slots hold one two-handed weapon.
	 *
	 * THE ITEM IS STORED ONCE, IN Weapon1, AND Weapon2 IS LEFT EMPTY. Storing it
	 * in both would be the obvious way to say "it fills both hands" and it would
	 * be wrong: every accumulation over the slots would count the weapon's
	 * affixes twice, and a two-handed weapon already gets its own doubling from
	 * `UCataclysmItemValues::TwoHandedMultiplier`. So the second slot is empty
	 * and blocked rather than occupied, and this is how anything asks.
	 *
	 * NOT WHILE BOTH HANDS FULL IS HELD. Issue #1515. That option lets a second
	 * two-handed weapon go in the other hand, so a single one leaves that hand
	 * free for it, and two held are each in their own slot. The answer is then
	 * false, and the gear panel stops marking the second hand as taken.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Equipment")
	bool TwoHandedOccupiesBothWeaponSlots() const;

	/**
	 * The Ravager's Both Hands Full, `Ravager_capstone_200` option 2: "You may
	 * hold a two-handed weapon in each hand." A flag with no attribute, read
	 * off the owner's ability system. Issue #1515.
	 */
	static const TCHAR* BothHandsFullStat;

	/**
	 * Whether the owner holds Both Hands Full, read live each time it is asked.
	 * False for a component with no owner or no ability system, which is every
	 * component the older equipment tests build.
	 */
	bool MayHoldTwoTwoHanded() const;

	/**
	 * How many held weapons come off when `Equip` puts on a weapon of this
	 * kind, as `EquipInto` will decide it. Two exactly when both hands are held
	 * and the new weapon cannot stand beside either: a two-handed weapon
	 * without Both Hands Full, or a weapon of the other kind from the pair
	 * held, since no loadout mixes the two.
	 * `UCataclysmWearing::WearFromCarried` asks it to know whether the bag has
	 * room before anything moves.
	 */
	int32 WeaponsComingOffFor(bool bTwoHandedWeapon) const;

	// -- changing what is worn ---------------------------------------------

	/**
	 * Wear an item, choosing the slot from its base.
	 *
	 * A ring goes in the first free ring slot. When all eight are full it
	 * replaces the worn ring of its own rarity, else the ring of the lowest
	 * rarity worn, the lowest Power Score among several
	 * (`UCataclysmGearSlots::SlotToReplace`, the owner's report of 2026-11-24;
	 * until it, always Ring1). A weapon goes in the first free weapon slot, and
	 * with both hands full a weapon that may stand beside either held one
	 * replaces the hand chosen by the same rule. Anything else has exactly one
	 * slot to go in.
	 *
	 * TWO ITEMS CAN COME OFF FOR ONE GOING ON, and forgetting the second one
	 * destroys it. A two-handed weapon put on while two one-handed weapons are
	 * held takes both. The first version of this function called EquipInto
	 * with a local variable for the second and threw the local away, so one
	 * weapon silently vanished; nothing else in the project would have
	 * noticed, which is why
	 * Cataclysm.Equipment.ATwoHandedWeaponHandsBackBothWeaponsItReplaced
	 * exists.
	 *
	 * @param OutRemoved      what came off, if anything. Untouched otherwise.
	 * @param OutAlsoRemoved  the second thing that came off, for the two-handed
	 *                        case. Untouched otherwise.
	 * @param OutSlot         where it went.
	 */
	ECataclysmEquipResult Equip(const FCataclysmItem& Item,
								FCataclysmItem& OutRemoved,
								FCataclysmItem& OutAlsoRemoved,
								ECataclysmGearSlot& OutSlot);

	/**
	 * Wear an item in a named slot, refusing if it does not belong there.
	 *
	 * NEEDED SEPARATELY FROM Equip BECAUSE A PLAYER CHOOSES. With eight ring
	 * slots and two weapon slots, "put this one here" is a thing the interface
	 * has to be able to say, and picking the slot for them would move a ring
	 * they did not ask to move.
	 *
	 * A TWO-HANDED WEAPON PUT IN EITHER WEAPON SLOT LANDS IN Weapon1, because
	 * there is no primary hand and both slots mean the same thing. Whatever was
	 * in either hand comes off; only the first of the two is reported in
	 * OutRemoved, and OutAlsoRemoved carries the second.
	 *
	 * WITH BOTH HANDS FULL HELD, A TWO-HANDED WEAPON GOES WHERE IT WAS PUT.
	 * Issue #1515. What was in that slot comes off, and so does a one-handed
	 * weapon in the other hand, because no loadout mixes the two; a two-handed
	 * weapon in the other hand stays. A one-handed weapon put beside a
	 * two-handed one takes it off, whichever hand holds it.
	 *
	 * AN EQUIP THE PLAYER CHOOSES GOES THROUGH `UCataclysmWearing::WearFromCarried`, NOT HERE. That is where the
	 * player is asked before the Worn Residue crosses this tier's Consumption Threshold (issue #2687), and neither
	 * this nor `Equip` asks. The callers that do not ask are the ones the player does not choose: the equips of
	 * character creation, `RestoreWornGear` putting saved gear back, and the Corrupted Stalker dressing itself. A PICKUP
	 * THAT GOES ON BY ITSELF (`UCataclysmWearing::WearPickedUp`, issue #2981) does not ask either: it checks the threshold
	 * and goes to the bag instead of crossing it.
	 */
	ECataclysmEquipResult EquipInto(const FCataclysmItem& Item,
									ECataclysmGearSlot Slot,
									FCataclysmItem& OutRemoved,
									FCataclysmItem& OutAlsoRemoved);

	/**
	 * The slot an item put in `Asked` ends up in: `Asked`, except a two-handed weapon without Both Hands Full, which
	 * `EquipInto` keeps in Weapon1 whichever hand it was given. `Equip` reports its `OutSlot` through this, and so does
	 * `UCataclysmWearing::WearFromCarried` for a slot the player named (issue #837, slice 3), so the rule is written
	 * once beside `EquipInto`, which carries it out.
	 */
	ECataclysmGearSlot SlotItLandsIn(const FCataclysmItem& Item, ECataclysmGearSlot Asked) const;

	/**
	 * Take the item out of a slot.
	 *
	 * @return whether there was one to take.
	 */
	bool Unequip(ECataclysmGearSlot Slot, FCataclysmItem& OutRemoved);

	/** Take everything off. Used by tests and by a character being rebuilt. */
	void UnequipEverything();

	/**
	 * Puts saved worn gear back exactly: every slot emptied, then each saved item placed in the slot it was saved in.
	 * Issue #753, the character step.
	 *
	 * IT DOES NOT ANNOUNCE, AND THAT IS THE POINT. An announcement makes the wearer refresh its stats and hand back a
	 * second two-handed weapon it is not allowed to hold (`UCataclysmWearing::ReturnSecondTwoHandedWeapon`), and that
	 * permission comes from the stat line, which a passive node can grant. Gear is restored before the passive
	 * allocation, so announcing here would judge two two-handed weapons against an allocation not yet back.
	 * `FCataclysmSaveApply::CharacterInto` calls `AnnounceRestored` once everything is back. NOT `EquipInto`, for the
	 * same reason: it puts a two-handed weapon in the first weapon slot and empties the second unless the permission is
	 * already held. Slots outside `ECataclysmGearSlot::Count` are skipped; `CharacterInto` refuses such a record first.
	 */
	void RestoreWornGear(const TArray<TPair<ECataclysmGearSlot, FCataclysmItem>>& Worn);

	/** The one announcement after a save restore. See `RestoreWornGear`. */
	void AnnounceRestored();

	/**
	 * Whether the announcement under way is a restore's (`AnnounceRestored`), so a listener can tell a load from the
	 * player changing gear. Issue #837 slice 2: the skill pool's notice is not posted for a load.
	 */
	bool IsAnnouncingARestore() const { return bAnnouncingARestore; }

	/**
	 * One kill by the wearer: each worn weapon's `FCataclysmItem::Kills` rises
	 * by one. Issue #1833, the kill counter; ruled 2026-09-25 under the owner's
	 * delegation, since both weapons' damage is in every blow.
	 *
	 * NOT AN EQUIPMENT CHANGE: nothing is announced and no skill is granted
	 * again. The grants are refreshed only when a count crosses a step of a
	 * `weapon_kills` row the weapon carries, once per 100,000 or more kills, so
	 * a worn tooltip's count waits for the next change or re-opening.
	 *
	 * @param AbilitySystem  whose attributes are refreshed at a crossing
	 * @return whether a step was crossed and the grants refreshed
	 */
	bool NoteKillOnWornWeapons(UAbilitySystemComponent* AbilitySystem);

	// -- what it is all for ------------------------------------------------

	/**
	 * Every stat modifier the worn items grant, summed.
	 *
	 * Keyed by stat name, which is what `UCataclysmPlayerClassStats::
	 * StatToAttribute` turns into a gameplay attribute. An empty map is a
	 * legitimate answer and means the character is wearing nothing that grants
	 * anything, which is different from an error.
	 *
	 * @param Actions where worn rows that MOVE A POOL go, or null to skip them.
	 *                They cannot travel in the return value: a pool action is
	 *                not a modifier of any stat and has no stat to be keyed by.
	 * @param TagChanges where worn TAG ROWS go, or null to skip them, for the same reason. Ruled by the owner 2026-12-09.
	 */
	TMap<FName, TArray<FCataclysmStatModifier>> GatherModifiers(
		TArray<FCataclysmPoolAction>* Actions = nullptr, TArray<FCataclysmSkillTagChange>* TagChanges = nullptr) const;

	/**
	 * The slot a floor rule has switched off, or `ECataclysmGearSlot::Count` for none.
	 * `Famine_Scarcity` sets it as each floor begins. Issues #1820 and #41.
	 *
	 * GATHERMODIFIERS TREATS THE SLOT AS EMPTY, for the item's implicits and affixes and
	 * for its enchantments, so it also stops counting towards a set's piece bonus. The
	 * item stays worn and is drawn as worn. THE SLOT, NOT THE ITEM: whatever the player
	 * moves into it gives nothing, and what they move out of it works again.
	 *
	 * NOT SAVED. It belongs to the floor, and the floor sets it again when it begins.
	 * Setting it announces nothing; the caller refreshes the attributes.
	 */
	void SetDisabledSlot(ECataclysmGearSlot Slot) { DisabledSlot = Slot; }
	ECataclysmGearSlot GetDisabledSlot() const { return DisabledSlot; }

	/**
	 * Which weapon type the character is holding, for the ability slots.
	 *
	 * WHY IT LIVES HERE. `UCataclysmWeaponSlotsComponent` fills the seven
	 * ability slots from a weapon TYPE, and until issue #828 that type was a
	 * hard-coded string on the component with no item behind it. It is now read
	 * off the item actually worn, which is what makes a dropped weapon change
	 * what the player can do.
	 *
	 * WITH TWO ONE-HANDED WEAPONS IT ANSWERS THE FIRST OCCUPIED SLOT'S, AND
	 * THAT IS THE WRONG SHAPE RATHER THAN THE WRONG CHOICE. The design was
	 * settled on 2026-08-22 and it is not "pick a weapon": both weapons
	 * contribute their skills to one pool and the player assigns any of them
	 * to any slot. The Skill Slots section of docs/Cataclysm_GDD_v2.md said
	 * so before this function was written; issue #829 was raised calling it
	 * undefined and was wrong.
	 *
	 * IT NO LONGER DECIDES THE SKILLS, since issue #837 layer 2: the ability
	 * slots are filled from every worn weapon's type (`WornWeaponTypes` below),
	 * and the first of those is the basic attack's weapon, the same answer as this.
	 * What still reads this: `ACataclysmPlayerCharacter::ApplyCreationChoice`, to
	 * ask whether the chosen weapon type is already held; the `Cataclysm.ShowEquipment`
	 * line "Weapon type in hand"; and tests of the equipment and of character
	 * creation. A matched pair -- same weapon type, same damage types -- is
	 * unaffected either way, because both weapons contribute the same skills.
	 *
	 * @return the weapon type, or an empty string when no weapon is worn.
	 */
	FString EquippedWeaponType() const;

	/**
	 * The weapons actually worn, in slot order. Empty slots are left out.
	 *
	 * WHAT EquippedWeaponType ABOVE CANNOT ANSWER. That one names a single
	 * weapon type, which is enough to pick the ability slots and is not enough
	 * for anything about damage: it cannot say at what upgrade level the weapon
	 * is held, and with two weapons worn it names only one of them. Issue #840
	 * was two faults of exactly that shape -- a second weapon adding nothing,
	 * and an upgrade level never applying.
	 *
	 * ONE ENTRY FOR A TWO-HANDED WEAPON, because a two-handed weapon is stored
	 * in the first weapon slot alone and the second is left empty and blocked.
	 * That is deliberate, so its affixes are not counted twice, and there is a
	 * test that fails if somebody stores it in both.
	 *
	 * @return between zero and two items.
	 */
	TArray<FCataclysmItem> WornWeapons() const;

	/**
	 * The damage types these weapons carry, which is what decides the class trees a character can spend in and
	 * whose effects apply. Issue #857, layer 1.
	 *
	 * THE UNION, IN ORDER: the first weapon's `DamageTypes` in their own order, then each of the second weapon's not
	 * already listed. `docs/Cataclysm_GDD_v2.md`: "What the player has access to is determined by the set of damage
	 * types across all equipped weapons, not by either weapon alone." Ruled 2026-10-25 (Q3).
	 *
	 * A WEAPON WITH AN EMPTY LIST COUNTS AS CARRYING `CreationDamageType`. Every dropped weapon rolls at least one
	 * type and the weapon creation gives carries the chosen one, so an empty list is an item built before the list
	 * existed, or by a test. Counting it as carrying nothing would strip every tree from such a character.
	 *
	 * NOTHING WORN IS `CreationDamageType` ALONE, ruled 2026-10-25, "so the trees screen is never empty".
	 *
	 * STATIC AND HANDED THE WEAPONS, so the refresh can ask it of this component's own items without a pawn.
	 */
	static TArray<FName> CarriedDamageTypesOf(const TArray<FCataclysmItem>& Weapons, FName CreationDamageType);

	/** `CarriedDamageTypesOf` the weapons worn here, a weapon planted in the ground by a skill among them. */
	TArray<FName> CarriedDamageTypes(FName CreationDamageType) const;

	/**
	 * The weapon type of each worn weapon, in `WornWeapons` order: the first OCCUPIED weapon slot first, so a lone
	 * weapon in the second hand is first. Issue #837 layer 2, for the skill pool. A matched pair is listed twice and the
	 * pool reads it once. A weapon whose base the item bases table has no weapon type for is left out, as
	 * `EquippedWeaponType` leaves it out, and with no table the answer is empty.
	 */
	TArray<FString> WornWeaponTypes() const;

	/**
	 * Each worn weapon's type WITH THE DAMAGE TYPES THAT WEAPON CARRIES, in `WornWeaponTypes` order and leaving out the
	 * same weapons it leaves out, for the skill pool (`UCataclysmWeaponSkills::PoolFor`). The owner's choice of
	 * 2026-12-03, "Each weapon its own types": a weapon gives skills only for the damage types it carries itself.
	 *
	 * A WEAPON WITH AN EMPTY LIST CARRIES `CreationDamageType`, as `CarriedDamageTypesOf` counts it, and for its reason.
	 * Each weapon's types in its own order, a type it names twice once. With no table the answer is empty, as
	 * `WornWeaponTypes`' is.
	 */
	TArray<FCataclysmWeaponCarrying> WornWeaponsCarrying(FName CreationDamageType) const;

	/**
	 * Make the weapon creation gave carry `DamageType`, when the creation choice has moved to another damage type
	 * and not to another weapon type. Issue #857, layer 1.
	 *
	 * AS ITS FIRST TYPE, KEEPING THE TYPES AFTER IT, which are the ones the forge added. Issue #2845, option (b), ruled
	 * 2026-12-09: the first entry is replaced by `DamageType`, and a later entry equal to it is dropped.
	 *
	 * WHICH WEAPON THAT IS: a worn weapon marked `FCataclysmItem::bMadeAtCreation` whose weapon type is `WeaponType`.
	 * Ruled 2026-10-25 (Q-L1): the marker, not the item's contents, so a player's own drop of the same weapon type is
	 * never rewritten. A marked weapon of another weapon type is left alone, since a choice that moved the weapon
	 * type puts a new weapon on.
	 *
	 * NOTHING IS ANNOUNCED, and the count `ChangeCount` reads rises. The callers write the stat line themselves, which
	 * is what `Cataclysm.Passives.ChangingOnlyTheDamageTypeReRunsTheStatLine` asks of them. The weapon slots read the
	 * list at their next fill since issue #837 layer 2, which `ACataclysmPlayerCharacter::ApplyCreationChoice` runs
	 * straight after this; `ACataclysmPlayerState::ChooseAtCreation` and `SetCreationChoice` alone do not refill them.
	 * The count rises so a screen drawing the weapon draws it again.
	 *
	 * @return whether a weapon was changed
	 */
	bool CarryCreationDamageType(FName WeaponType, FName DamageType);

	/**
	 * Stat bases that come from the worn weapons rather than from a class line.
	 *
	 * ONE ENTRY TODAY AND IT IS EXPECTED TO STAY ONE: `attack_speed`. A
	 * character's swing rate is the average of its armed weapons' rates, and a
	 * rate is neither an implicit nor an affix, so nothing in the modifier
	 * pipeline can produce it. It is handed to
	 * UCataclysmPlayerClassStats::ApplyTo as a base override.
	 *
	 * `attack_damage` IS DELIBERATELY ABSENT, and adding it would double the
	 * character's damage. A weapon's damage IS an `attack_damage` implicit on
	 * its base, so GatherModifiers already hands it over as a flat modifier.
	 * That is also what makes two weapons sum and a Shield count for nothing
	 * without anything here arranging it.
	 *
	 * NOTHING ARMED GIVES AN ATTACK SPEED OF ZERO rather than no entry at all,
	 * so a character who somehow holds no weapon has its rate written down to
	 * zero rather than keeping the last weapon's. Zero is read by the automatic
	 * basic attack as never swinging.
	 */
	TMap<FName, float> StatBasesFromWeapons() const;

	/**
	 * Recompute every stat this character has and write it.
	 *
	 * THE ONE PLACE THAT KNOWS EVERY SOURCE, and it has to stay the only one.
	 * A character's stats come from four places at once -- the class line at its
	 * level, the items it is wearing, the attribute points it has spent, and the
	 * passive tree -- and this is the single function that gathers all four.
	 * Issue #1054 is what a second place holding the same knowledge cost:
	 * `ACataclysmPlayerCharacter::ApplyChosenClassStats` gathered its own
	 * modifiers and left the passive tree out, so a character arriving in the
	 * world got nothing for the points it had already spent.
	 *
	 * THE POOLS ARE LEFT WHERE THEY ARE UNLESS A CALLER SAYS OTHERWISE, and the
	 * difference is not cosmetic. `ECataclysmPoolFill::FillToMaximum` is right
	 * for a character arriving in the world and is a free heal for one that only
	 * changed a helmet -- a player could swap a hat back and forth mid-fight and
	 * never die. Only possession passes it.
	 *
	 * THE PLAYER'S NUMBERS ARE READ HERE AND APPLIED BY `RefreshAttributesAs`: this finds the owning pawn's player
	 * state, takes its numbers (`FCataclysmPlayerBuild::NumbersOf`), and hands them over. Since issue #2688 slice 2a,
	 * so the corrupted double is built by the same gatherer from a player's build rather than by a second copy of it.
	 *
	 * @return how many attributes were written.
	 */
	int32 RefreshAttributes(
		UAbilitySystemComponent* AbilitySystem,
		ECataclysmPoolFill PoolFill = ECataclysmPoolFill::LeaveAsTheyAre) const;

	/**
	 * What `RefreshAttributes` does, with the player's numbers handed in rather than read from a player state: the
	 * items worn here, then the build's attribute points, its passive allocation counted up to the points it earned
	 * with the class points these items grant, the floor's lines and a held buff's, and its class line at its level.
	 * ONE GATHERER, TWO CALLERS (issue #1054, issue #2688 slice 2a): `RefreshAttributes`, with the live player state's
	 * numbers or none, and `ACataclysmConsumptionDoubleCharacter::WearThePlayersBuild`, with a player's build worn by
	 * an equipment component that belongs to no actor.
	 *
	 * @param Build  the player's numbers, or null for none: then the console's class at the console's level, no
	 *               attribute points and no passive tree, as a character with no player state has always been given
	 * @return how many attributes were written.
	 */
	int32 RefreshAttributesAs(
		UAbilitySystemComponent* AbilitySystem,
		const FCataclysmPlayerBuild* Build,
		ECataclysmPoolFill PoolFill = ECataclysmPoolFill::LeaveAsTheyAre) const;

	/**
	 * How many class points the worn rows granted at the last
	 * `RefreshAttributes`. Ruled 2026-10-09.
	 *
	 * WORKED OUT IN `RefreshAttributes` AND KEPT HERE, by
	 * `UCataclysmPassivePoints::GrantedByWornRows` over what `GatherModifiers`
	 * returned. `ACataclysmPlayerState::PassivePointsAvailable` adds it to the
	 * points earned by level and by boss kills, and to the points an allocation
	 * was handed with.
	 *
	 * WHY IT IS KEPT AND NOT WORKED OUT FOR EACH READER. The same refresh that
	 * sets this figure is the one that leaves out the passive points it does
	 * not pay for, so the figure a screen prints and the stat line the
	 * character has are from one reading of the gear and cannot differ.
	 * Gathering the worn rows again for each reader would also read the whole
	 * enchantment effect table once for every node the tree screen draws.
	 *
	 * WHY IT IS ON THIS COMPONENT AND NOT ON THE PLAYER STATE. The player state
	 * outlives the pawn and this component does not. A player state with no
	 * pawn has no component to ask and reads nought, so a figure from gear on a
	 * pawn that no longer exists cannot be read. NOUGHT BEFORE THE FIRST
	 * REFRESH, for the same reason: nothing has been gathered yet.
	 *
	 * NOT A SAVED FIELD. It is worked out again from what is worn.
	 */
	int32 ClassPointsGranted() const { return ClassPointsGrantedAtLastRefresh; }

	/** Fires after anything changes what is worn, before attributes are written. */
	DECLARE_MULTICAST_DELEGATE(FOnEquipmentChanged);
	FOnEquipmentChanged EquipmentChanged;

	/**
	 * How many times what is worn has changed, for a screen that redraws every
	 * frame and must not redo work every frame.
	 *
	 * THE SAME SHAPE AS UCataclysmInventoryComponent::ChangeCount, and added for
	 * the same reason. The delegate above answers "tell me when it changes" and
	 * needs a listener with a lifetime; this answers "has it changed since I
	 * last looked", which is what something running from NativeTick actually
	 * wants. UCataclysmInventoryWidget is that something and is not bound to the
	 * delegate.
	 *
	 * WHY THIS IS NOT A COSMETIC SAVING. Setting a widget's tool tip text builds
	 * a NEW tool tip object on every call -- SWidget::SetToolTipText calls
	 * FSlateApplicationBase::MakeToolTip -- and FSlateUser::UpdateTooltip
	 * decides whether the tool tip changed by comparing that object against the
	 * active one. Setting it every frame therefore closes and re-opens the tool
	 * tip window every frame, and FSlateUser::ShowTooltip resets the fade-in
	 * clock each time, so the window is held permanently transparent. The worn
	 * gear panel did exactly that and showed no pop-up at all, while the carried
	 * grid beside it was already guarded and worked. Issue #1192.
	 *
	 * IT IS NOT A SAVED FIELD AND MUST NOT BECOME ONE. It says nothing about
	 * what is worn, only that it differs from a moment ago, and a loaded
	 * character starting again from zero is correct.
	 */
	int32 ChangeCount() const { return Changes; }

	/**
	 * How many times `RefreshAttributesAs` has written a stat line through this component: gear, a level gained, passive
	 * points, a dungeon modifier's stat change. Issue #2824, slice b: the live Power Score's cache is worked out again
	 * when this moves (`UCataclysmPowerScore::LiveScoreOf`). Starts at zero, only rises, not saved, as `ChangeCount`.
	 */
	int32 RefreshCount() const { return Refreshes; }

private:
	/**
	 * Raise the count and tell every listener, in that order.
	 *
	 * ONE FUNCTION SO THE TWO CANNOT SEPARATE. Before this there were five bare
	 * calls to EquipmentChanged.Broadcast(). A sixth added later that raised the
	 * count and forgot the delegate, or the reverse, would leave a screen
	 * drawing gear that is no longer worn, and nothing would fail.
	 */
	void AnnounceChange();

	/** See `IsAnnouncingARestore`. True only inside `AnnounceRestored`. */
	bool bAnnouncingARestore = false;

	/**
	 * The count ChangeCount answers with. Starts at zero, only ever rises.
	 *
	 * DELIBERATELY NOT SaveGame, unlike the slots beside it. It describes the
	 * session rather than the character.
	 */
	int32 Changes = 0;

	/** The count `RefreshCount` answers with. Mutable because `RefreshAttributesAs` is const. */
	mutable int32 Refreshes = 0;

	/** While true, `AnnounceChange` changes nothing: `PreviewEquip` runs `Equip` on slots it puts back. */
	bool bAnnouncingSilenced = false;

	/**
	 * One entry per slot, always SlotCount long, an empty item meaning nothing
	 * is worn there.
	 *
	 * A FIXED ARRAY RATHER THAN A MAP, matching UCataclysmInventoryComponent: a
	 * slot is a place rather than a unit of capacity, an empty one has to be
	 * representable, and the interface draws all of them whether or not
	 * anything is in them.
	 */
	UPROPERTY(SaveGame)
	TArray<FCataclysmItem> Slots;

	/** See `SetDisabledSlot`. Not a saved field. */
	ECataclysmGearSlot DisabledSlot = ECataclysmGearSlot::Count;

	/**
	 * See `ClassPointsGranted`. Not a saved field.
	 *
	 * MUTABLE BECAUSE `RefreshAttributes` IS CONST and is what writes it. It is
	 * a record of what that refresh read and changes nothing about what is worn.
	 */
	mutable int32 ClassPointsGrantedAtLastRefresh = 0;

	/**
	 * What `GatherModifiers` does, with one choice: whether a weapon planted in
	 * the ground is read as worn. `GatherModifiers` passes false, which is what
	 * every stat is made from. `RefreshAttributes` passes true to read the
	 * class points a planted weapon still grants, and reads nothing else from
	 * that answer. Ruled 2026-10-09 (J5a).
	 */
	TMap<FName, TArray<FCataclysmStatModifier>> GatherModifiersReading(
		TArray<FCataclysmPoolAction>* Actions, bool bPlantedWeaponIsRead,
		TArray<FCataclysmSkillTagChange>* TagChanges = nullptr) const;

	/**
	 * Puts the item in and reports what came out. Announces nothing.
	 *
	 * THE COMMENT HERE USED TO SAY IT RAISED THE CHANGE AND IT NEVER HAS.
	 * Every caller announces for itself, because a caller may make two edits
	 * to the slots and owes the listeners one announcement rather than two.
	 */
	void PlaceInto(const FCataclysmItem& Item, ECataclysmGearSlot Slot,
				   FCataclysmItem& OutRemoved);

	/**
	 * Takes the item out of a slot and tells nobody.
	 *
	 * WHY IT IS SEPARATE FROM Unequip, WHICH IS ISSUE #1214. Swapping a
	 * one-handed weapon in over a two-handed one has to remove the two-hander
	 * and then place the new weapon, and that is one player action. Calling
	 * the public Unequip for the first half announced it, so the one action
	 * raised the change twice and the first of the two fired while the
	 * character held no weapon at all.
	 *
	 * A LISTENER MUST NEVER SEE A HALF-FINISHED SWAP.
	 * ACataclysmPlayerCharacter::OnEquipmentChanged recomputes the whole stat
	 * line and refills every ability slot from the worn weapon's type, so the
	 * first announcement had it do all of that for an unarmed character.
	 *
	 * @return whether there was one to take.
	 */
	bool TakeOutOf(ECataclysmGearSlot Slot, FCataclysmItem& OutRemoved);
};

/**
 * Which slots an item may go in, and what each is called.
 *
 * SEPARATE FROM THE COMPONENT because all of it is a judgement over plain values
 * with no actor involved, which is the same split
 * `UCataclysmInventoryScreen` and `UCataclysmItemValues` already use. Every rule
 * below is testable without building a world.
 */
UCLASS()
class CATACLYSM_API UCataclysmGearSlots : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Every slot, in the enum's order. */
	static const TArray<ECataclysmGearSlot>& AllSlots();

	/** The eight ring slots, in order. */
	static const TArray<ECataclysmGearSlot>& RingSlots();

	/** The two weapon slots, in order. */
	static const TArray<ECataclysmGearSlot>& WeaponSlots();

	/** Whether a slot is one of the eight ring slots. */
	static bool IsRingSlot(ECataclysmGearSlot Slot);

	/** Whether a slot is one of the two weapon slots. */
	static bool IsWeaponSlot(ECataclysmGearSlot Slot);

	/** What to call a slot on screen. */
	static FString DisplayName(ECataclysmGearSlot Slot);

	/**
	 * The `Slot` value an item base must carry to go in this slot.
	 *
	 * All eight ring slots answer "Ring" and both weapon slots answer "Weapon",
	 * which is what makes one column in `game/Data/ItemBases.csv` serve eighteen
	 * places.
	 */
	static FString BaseSlotFor(ECataclysmGearSlot Slot);

	/**
	 * Every slot an item with this base `Slot` value could go in, in order.
	 *
	 * Empty when the value names nothing this character has, which is not an
	 * error worth logging: a consumable's base names a slot this enum does not
	 * carry, on purpose.
	 */
	static TArray<ECataclysmGearSlot> CandidateSlotsFor(const FString& BaseSlot);

	/**
	 * Which of several slots of one kind, every one of them full, a piece put on replaces: the slot `Equip` chooses for a
	 * ring when all eight ring slots hold one, and for a weapon that may stand beside either of two held weapons.
	 *
	 * THE OWNER'S REPORT OF 2026-11-24: "when a ring drops on the ground and actually shows through the filter, it's
	 * supposed to compare against whatever ring is of equal tier. At the moment, it just compares with ring 1 no matter
	 * what". Ruled by the coordinating session under it:
	 *   1. the worn piece of the SAME RARITY as the one put on; with several, the one with the lowest Power Score
	 *      (`UCataclysmPowerScore::WornPieceScoreOf`), and among those the first in `Candidates`' order, the lowest
	 *      slot number;
	 *   2. with none of that rarity worn, the piece of the LOWEST rarity worn -- the loot filter's reference for rings
	 *      ("Rings compare with the lowest ring worn") -- with the same two tie rules.
	 * A PIECE WITH NO RARITY -- no affix and no enchantment, as the starting weapon is -- ranks below Everyday, a
	 * judgement: the loot filter reads such a piece as nothing worn, and nothing is the lowest there is.
	 *
	 * ONLY THE FULL CANDIDATES ARE WEIGHED: a free slot is `Equip`'s first answer and never reaches this. With none of
	 * the candidates holding anything the answer is the first candidate, and `Count` for no candidates.
	 *
	 * STATIC AND HANDED THE SLOTS, so a test asks it of plain values and the comparison cannot ask a different question
	 * from `Equip`: `Equip` calls it, and the tooltip's comparison asks `Equip` (`PreviewEquip`).
	 *
	 * @param Worn  every slot's item, `UCataclysmEquipmentComponent::GetSlots`'s shape: indexed by `ECataclysmGearSlot`
	 */
	static ECataclysmGearSlot SlotToReplace(const FCataclysmItem& Incoming, const TArray<ECataclysmGearSlot>& Candidates,
											const TArray<FCataclysmItem>& Worn);
};
