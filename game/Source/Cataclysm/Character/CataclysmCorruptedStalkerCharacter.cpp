// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCorruptedStalkerCharacter.h"

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
// For an aura's mana reserve, which decides whether its aura fits. Ruled 2026-11-27.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmRegeneration.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AIController.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Cataclysm.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Items/CataclysmAutoLoot.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Player/CataclysmPowerScore.h"
#include "UObject/Package.h"

namespace
{
	FCataclysmStalkerPiece StalkerPiece(ECataclysmGearSlot Slot, const TCHAR* Base, const TCHAR* First,
										const TCHAR* Second)
	{
		FCataclysmStalkerPiece Piece;
		Piece.Slot = Slot;
		Piece.Base = FName(Base);
		Piece.Affixes = { FName(First), FName(Second) };
		return Piece;
	}

	FCataclysmStalkerEntry EmptySlotFor(const TCHAR* DamageType)
	{
		FCataclysmStalkerEntry Entry;
		Entry.DamageType = FName(DamageType);
		return Entry;
	}

	/**
	 * The Demonic entry: a Ravager with a Greataxe. AUTHORED BY THE DUNGEON SESSION ON 2026-10-25 for layer 1, under
	 * the owner's delegation of unstated numbers: armour and health on the armour pieces and the rings, damage on the
	 * gloves, necklace, relic and weapon, and the thirteen passive points of the Ravager's root and Thick Hide, as the
	 * diagnostic window w54d measured. Every affix is allowed on its piece's slot; a test reads `Affixes.csv` to say so.
	 */
	FCataclysmStalkerEntry DemonicEntry()
	{
		FCataclysmStalkerEntry Entry;
		Entry.DamageType = FName(TEXT("Demonic"));
		Entry.Name = TEXT("Kaedric the Hollowed");
		Entry.ClassName = TEXT("Ravager");
		Entry.WeaponType = TEXT("Greataxe");
		Entry.Allocation.Add(FName(TEXT("Ravager_basic_spine_000")), 1);
		Entry.Allocation.Add(FName(TEXT("Ravager_basic_spine_001")), 12);

		const TCHAR* const FlatHealth = TEXT("Stat_Flat_maximum_health");
		const TCHAR* const MoreHealth = TEXT("Stat_Increased_maximum_health");
		const TCHAR* const FlatArmour = TEXT("Stat_Flat_armor");
		const TCHAR* const MoreArmour = TEXT("Stat_Increased_armor");
		const TCHAR* const FlatDamage = TEXT("Stat_Flat_damage");
		const TCHAR* const MoreDamage = TEXT("Stat_Increased_damage");
		using Slot = ECataclysmGearSlot;
		Entry.Pieces = {
			StalkerPiece(Slot::Head, TEXT("Head_Helm"), FlatHealth, MoreArmour),
			StalkerPiece(Slot::Chest, TEXT("Chest_Cuirass"), FlatHealth, MoreArmour),
			StalkerPiece(Slot::Shoulders, TEXT("Shoulders_Pauldrons"), FlatHealth, FlatArmour),
			StalkerPiece(Slot::Gloves, TEXT("Gloves_Gauntlets"), FlatDamage, MoreDamage),
			StalkerPiece(Slot::Pants, TEXT("Pants_Greaves"), FlatHealth, FlatArmour),
			StalkerPiece(Slot::Boots, TEXT("Boots_Sabatons"), FlatHealth, FlatArmour),
			StalkerPiece(Slot::Belt, TEXT("Belt_Girdle"), FlatHealth, MoreArmour),
			StalkerPiece(Slot::Necklace, TEXT("Necklace_Amulet"), FlatDamage, MoreDamage),
			StalkerPiece(Slot::Relic, TEXT("Relic_Idol"), FlatDamage, MoreDamage),
			StalkerPiece(Slot::Ring1, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring2, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring3, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring4, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring5, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring6, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring7, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Ring8, TEXT("Ring_Band"), FlatHealth, MoreHealth),
			StalkerPiece(Slot::Weapon1, TEXT("Weapon_Greataxe"), FlatDamage, MoreDamage),
		};
		return Entry;
	}

	/**
	 * AN ENTRY OF ONE OF THE SIX TYPES WHOSE WEAPON KITS ISSUE #2580 AUTHORED, on the owner's rulings of 2026-11-17: Death
	 * a Dagger, Pestilence a Fist, Famine a Sword, Celestial a Warhammer, Chaos a Whip, Void a Greatsword, so
	 * `WearTheBuild`'s `SkillsFor` finds the weapon's five rows and the type's Aura.
	 *
	 * ON ITS CLASS'S OWN LINE WHERE `ClassStats.csv` HAS ONE, ON THE SHARED `Default` LINE WHERE IT HAS NONE, AND WITH NO
	 * PASSIVES: the owner's answer of 2026-10-25, "a class or passives only where designed", as the coordinating session
	 * applied it on 2026-12-21. The classes the six were drafted as are the Shadow (Death), Virion (Pestilence), Vampire
	 * (Famine), Nephilim (Celestial), Agent of Chaos (Chaos) and Singularity (Void). On 2026-11-17 none of them had a line,
	 * so all six stood on `Default`. The Shadow has had one since 2026-11-26 and the Singularity since 2026-12-21, so
	 * Morwen and Ysolde name theirs. NO POINTS IN A TREE FOR ANY OF THE SIX: the Shadow's tree is in the game, and since
	 * 2026-12-22 the first stage of the Singularity's; Morwen's points in the one and Ysolde's in the other are a later piece.
	 * The other four classes have no tree.
	 *
	 * A CLASS WITH NO LINE WOULD NOT FAIL: every stat it does not name is the shared line's, so a misspelt class is
	 * `Default` in silence. `tools/tests/test_stalker_kit_rows.py` asks that each class named here has a line.
	 *
	 * KAEDRIC'S EIGHTEEN PIECES, WITH THE ENTRY'S OWN WEAPON, under the owner's delegation of unstated numbers: the same
	 * armour, rings and jewellery, so every entry is built from one shape of gear and only the weapon differs. Copied
	 * from `DemonicEntry` rather than written out again, so the two cannot drift; the weapon carries the entry's type
	 * (`PiecesAt`).
	 */
	FCataclysmStalkerEntry KitEntry(const TCHAR* DamageType, const TCHAR* Name, const TCHAR* WeaponType,
									const TCHAR* WeaponBase,
									const FString& ClassName = UCataclysmClassStats::DefaultClassName)
	{
		FCataclysmStalkerEntry Entry = DemonicEntry();
		Entry.DamageType = FName(DamageType);
		Entry.Name = Name;
		Entry.ClassName = ClassName;
		Entry.WeaponType = WeaponType;
		Entry.Allocation = FCataclysmPassiveAllocation();
		for (FCataclysmStalkerPiece& Piece : Entry.Pieces)
		{
			if (Piece.Slot == ECataclysmGearSlot::Weapon1)
			{
				Piece.Base = FName(WeaponBase);
			}
		}
		return Entry;
	}
}

ACataclysmCorruptedStalkerCharacter::ACataclysmCorruptedStalkerCharacter()
{
	// THE TWO SETS A PLAYER HOLDS AND A CREATURE DOES NOT, AND THE TYPED RESISTANCES, so `ApplyTo` writes every stat
	// it writes for a player. Without them it skips the primary attributes, the class resource and every resistance
	// a piece carries, silently: it writes only attributes whose set the ability system holds.
	PrimaryAttributes = CreateDefaultSubobject<UCataclysmPrimaryAttributeSet>(TEXT("PrimaryAttributes"));
	TypedResistanceAttributes =
		CreateDefaultSubobject<UCataclysmResistanceAttributeSet>(TEXT("TypedResistanceAttributes"));
	ClassResourceAttributes = CreateDefaultSubobject<UCataclysmClassResourceAttributeSet>(TEXT("ClassResourceAttributes"));

	// ITS TWO HANDS, AS THE PLAYER'S ARE MADE: empty until it wears a build, hung from the body's hand sockets so they
	// follow the animation. Issue #2806. The body is put on in `PreRegisterAllComponents`, before these register and
	// ask for their sockets.
	RightHandWeapon = ACataclysmPlayerCharacter::MakeHand(this, TEXT("RightHandWeapon"),
														   UCataclysmWeaponMeshes::RightHandSocket);
	LeftHandWeapon = ACataclysmPlayerCharacter::MakeHand(this, TEXT("LeftHandWeapon"),
														  UCataclysmWeaponMeshes::LeftHandSocket);

	// ITS WALK IS DRIVEN BY ACCELERATION, SO IT PLAYS THE RUN. The cause of issue #1174 on the player's copies, corrected
	// 2026-12-21. `ABP_Unarmed`, which this creature plays since issue #2806, plays its run only while the movement
	// component's acceleration is not nought. Its brain walks it along a path, and with this setting at the engine's
	// default a path's walk sets a velocity and leaves the acceleration at nought, so it travelled in its standing pose.
	// `ACataclysmPlayerCharacter`'s constructor sets the same line and says what else it changes: at the end of a walk the
	// body brakes over about 15 cm instead of stopping dead.
	GetCharacterMovement()->GetNavMovementProperties()->bUseAccelerationForPaths = true;
}

const FLinearColor ACataclysmCorruptedStalkerCharacter::CopyTint(0.30f, 0.02f, 0.02f, 1.0f);
const FName ACataclysmCorruptedStalkerCharacter::CopyTintParameter(TEXT("Paint Tint"));

void ACataclysmCorruptedStalkerCharacter::WearTheCopiesTint()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return;
	}
	// EVERY SLOT, EACH ITS OWN INSTANCE, so one copy's tint is never written to an asset another body shares.
	for (int32 Slot = 0; Slot < MeshComponent->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Instance = MeshComponent->CreateDynamicMaterialInstance(Slot))
		{
			Instance->SetVectorParameterValue(CopyTintParameter, CopyTint);
		}
	}
}

void ACataclysmCorruptedStalkerCharacter::PreRegisterAllComponents()
{
	Super::PreRegisterAllComponents();

	// BEFORE THE HANDS REGISTER, as the player does, so they find their sockets on a body. Issue #1542 for the player.
	WearBodyBeforeComponentsRegister(ACataclysmPlayerCharacter::BodyMeshPath);
}

void ACataclysmCorruptedStalkerCharacter::BeginPlay()
{
	Super::BeginPlay();
	ResolveBody();
}

bool ACataclysmCorruptedStalkerCharacter::ResolveBody()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!ACataclysmPlayerCharacter::WearTheMannequinsBody(
			MeshComponent, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()))
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A player copy found no Mannequin body at %s, so it is keeping the placeholder cylinder."),
			ACataclysmPlayerCharacter::BodyMeshPath);
		return false;
	}
	if (!ACataclysmPlayerCharacter::PlayTheMannequinsAnimationOn(MeshComponent))
	{
		UE_LOG(LogCataclysm, Warning,
			TEXT("A player copy found no animation Blueprint at %s, so it will slide rather than walk."),
			ACataclysmPlayerCharacter::AnimationBlueprintPath);
	}

	// THE DEATH CLIPS ON THE CREATURE'S OWN LIST, which `ACataclysmEnemyCharacter::PlayDeathAnimation` draws from.
	const int32 Found = ACataclysmPlayerCharacter::LoadTheMannequinsDeathClips(DeathAnimations);
	if (Found < DeathAnimations.Num())
	{
		UE_LOG(LogCataclysm, Warning, TEXT("A player copy found %d of %d death clips in %s."), Found,
			DeathAnimations.Num(), ACataclysmPlayerCharacter::DeathAnimationFolder);
	}

	// AND THE PLAYER'S THREE ATTACK CLIPS, which `PlayAttackAnimation` cycles as the player's does. Issue #2811.
	const int32 Swings = ACataclysmPlayerCharacter::LoadTheMannequinsAttackClips(AttackAnimations);
	NextAttackAnimation = 0;
	if (Swings < static_cast<int32>(UE_ARRAY_COUNT(ACataclysmPlayerCharacter::AttackAnimationNames)))
	{
		UE_LOG(LogCataclysm, Warning, TEXT("A player copy found %d of %d attack clips in %s, so a blow with none "
			"lands without a swing."), Swings,
			static_cast<int32>(UE_ARRAY_COUNT(ACataclysmPlayerCharacter::AttackAnimationNames)),
			ACataclysmPlayerCharacter::AttackAnimationFolder);
	}

	// OTHERWISE THE CYLINDER SITS INSIDE THE BODY. `ACataclysmEnemyCharacter` creates PlaceholderBody in its
	// constructor and nothing about assigning a skeletal mesh removes it.
	if (PlaceholderBody)
	{
		PlaceholderBody->SetVisibility(false);
	}

	// AND THE COPIES' DARK RED, the owner's ruling of 2026-11-21: "give them a dark red tint". See `CopyTint`.
	WearTheCopiesTint();
	return true;
}

void ACataclysmCorruptedStalkerCharacter::PlayAttackAnimation()
{
	// THE PLAYER'S OWN STEP, so the two cannot drift. Nought when nothing played, which lands the blow now.
	SwingConnectsInSeconds =
		ACataclysmPlayerCharacter::PlayTheMannequinsSwing(GetMesh(), GetAbilitySystemComponent(), AttackAnimations,
														  NextAttackAnimation);
}

bool ACataclysmCorruptedStalkerCharacter::PlaySkillMovement(FName SkillRow, ECataclysmMovementPart Part, float SwingSeconds, float UseTime)
{
	if (ACataclysmPlayerCharacter::BeginsAUse(Part))
	{
		SwingConnectsInSeconds = 0.0f;
	}
	const FCataclysmSkillMovement* const Movement = FCataclysmSkillMovements::Find(SkillRow, Part, SkillMovementsBegun);
	if (!ACataclysmPlayerCharacter::PlayTheMovementOn(GetMesh(), Movement, SwingSeconds, UseTime, /*bLeft=*/false, SwingConnectsInSeconds))
	{
		return false;
	}
	++SkillMovementsBegun;
	LastSkillMovement = Movement;
	return true;
}

bool ACataclysmCorruptedStalkerCharacter::BladeCameFromTheLeft(FName SkillRow) const
{
	return LastSkillMovement && SkillRow == LastSkillMovement->SkillRow && LastSkillMovement->Goes == ECataclysmBladeGoes::FromTheLeft;
}

void ACataclysmCorruptedStalkerCharacter::DrawWornWeapons(const UCataclysmEquipmentComponent* Wardrobe)
{
	ACataclysmPlayerCharacter::DrawWeaponsInHands(Wardrobe, RightHandWeapon, LeftHandWeapon, RightHandBase,
												  LeftHandBase, /*bAsMade=*/true);
}

TArray<FCataclysmStalkerEntry> ACataclysmCorruptedStalkerCharacter::Entries()
{
	return {
		EmptySlotFor(TEXT("War")),
		DemonicEntry(),
		KitEntry(TEXT("Death"), TEXT("Morwen the Gravewalker"), TEXT("Dagger"), TEXT("Weapon_Dagger"), TEXT("Shadow")),
		KitEntry(TEXT("Pestilence"), TEXT("Oswin the Carrier"), TEXT("Fist"), TEXT("Weapon_Fist")),
		KitEntry(TEXT("Famine"), TEXT("Hesk the Starveling"), TEXT("Sword"), TEXT("Weapon_Sword")),
		KitEntry(TEXT("Celestial"), TEXT("Aurel the Unbowed"), TEXT("Warhammer"), TEXT("Weapon_Warhammer")),
		KitEntry(TEXT("Chaos"), TEXT("Tamsin the Unreasoning"), TEXT("Whip"), TEXT("Weapon_Whip")),
		KitEntry(TEXT("Void"), TEXT("Ysolde the Starless"), TEXT("Greatsword"), TEXT("Weapon_Greatsword"),
				 TEXT("Singularity")),
	};
}

TArray<FCataclysmStalkerEntry> ACataclysmCorruptedStalkerCharacter::AuthoredEntries()
{
	return Entries().FilterByPredicate([](const FCataclysmStalkerEntry& Entry) { return Entry.IsAuthored(); });
}

TArray<FCataclysmItem> ACataclysmCorruptedStalkerCharacter::PiecesAt(const FCataclysmStalkerEntry& Entry,
																	  int32 DifficultyTier, FRandomStream& Stream)
{
	const int32 AffixTier = UCataclysmDropRoll::MaxAffixTierOnADrop(DifficultyTier);

	// AT THE REFERENCE CHARACTER'S GEAR LEVEL, ruled by the coordinating session on 2026-10-25 (issue #1308): the
	// tier's ceiling is upgraded to `min(10, Tier + 2)`, and "rebuilt to the peak of player power" grows as a player
	// does. At gear level 0 its attack damage stopped rising at 414 from tier 6, where the affix tier stops at 7, while
	// a player's goes on rising with its upgrades: window w58 measured the plateau.
	const TArray<FCataclysmScoredGear> Reference = UCataclysmPowerScore::ReferenceCharacter(DifficultyTier).Gear;
	const int32 GearLevel = Reference.Num() > 0 ? Reference[0].Upgrade : 0;
	TArray<FCataclysmItem> Items;
	for (const FCataclysmStalkerPiece& Piece : Entry.Pieces)
	{
		FCataclysmItem Item;
		Item.Base = Piece.Base;
		Item.GearLevel = GearLevel;
		if (Piece.Slot == ECataclysmGearSlot::Weapon1 || Piece.Slot == ECataclysmGearSlot::Weapon2)
		{
			Item.DamageTypes = { Entry.DamageType };
		}
		for (const FName& Affix : Piece.Affixes)
		{
			FCataclysmRolledAffix Rolled;
			Rolled.Affix = Affix;
			Rolled.Tier = AffixTier;
			Rolled.Roll = Stream.FRand();
			Item.Affixes.Add(Rolled);
		}
		Items.Add(Item);
	}
	return Items;
}

bool ACataclysmCorruptedStalkerCharacter::WearTheBuild(const FCataclysmStalkerEntry& Entry, int32 DifficultyTier,
														FRandomStream& Stream, ECataclysmCityTier Ring)
{
	using Effects = UCataclysmDungeonModifierEffects;

	UAbilitySystemComponent* Abilities = GetAbilitySystemComponent();
	const UDataTable* ClassTable = UCataclysmPlayerClassStats::LoadTable();
	const UDataTable* NodeTable = UCataclysmPassiveTree::LoadNodeTable();
	const UDataTable* EffectTable = UCataclysmPassiveTree::LoadEffectTable();
	if (!Abilities || !ClassTable || !NodeTable || !EffectTable || !Entry.IsAuthored())
	{
		return false;
	}

	// ITS PIECES, GATHERED THROUGH AN EQUIPMENT COMPONENT THAT BELONGS TO NO ACTOR. See the header.
	Pieces = PiecesAt(Entry, DifficultyTier, Stream);
	UCataclysmEquipmentComponent* Wardrobe = NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
	for (int32 Index = 0; Index < Pieces.Num() && Index < Entry.Pieces.Num(); ++Index)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		Wardrobe->EquipInto(Pieces[Index], Entry.Pieces[Index].Slot, Removed, AlsoRemoved);
	}
	// THE WEAPONS IT WEARS, IN ITS HANDS. Issue #2806.
	DrawWornWeapons(Wardrobe);
	TMap<FName, TArray<FCataclysmStatModifier>> Modifiers = Wardrobe->GatherModifiers();
	UCataclysmPassiveTree::AccumulateInto(Modifiers, Entry.Allocation, NodeTable, EffectTable, { Entry.DamageType });
	const TMap<FName, float> Bases = Wardrobe->StatBasesFromWeapons();

	// AT THE TIER'S REFERENCE LEVEL: the design document's reference character is "the ceiling at the end of each
	// difficulty tier", which is "the peak of player power for this dungeon tier".
	const int32 Level = UCataclysmPowerScore::ReferenceCharacter(DifficultyTier).Level;
	UCataclysmPlayerClassStats::ApplyTo(Abilities, ClassTable, Entry.ClassName, Level, &Modifiers,
										ECataclysmPoolFill::FillToMaximum, &Bases);

	// THE MULTIPLIERS, a table of eight each, ruled by the coordinating session on 2026-10-26 from the simulation's fight
	// model. See `CorruptedStalkerHealthMultiplier` and `CorruptedStalkerDamageMultiplier`. The damage one on the
	// floor's ring since issue #2749's ring slice; the health one is the same on every ring, as a creature's is.
	const FGameplayAttribute MaxHealth = UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	const float Health = Abilities->GetNumericAttribute(MaxHealth)
		* Effects::CorruptedStalkerHealthMultiplier(DifficultyTier);
	Abilities->SetNumericAttributeBase(MaxHealth, Health);
	Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Health);
	const FGameplayAttribute AttackDamage = UCataclysmCombatAttributeSet::GetAttackDamageAttribute();
	// KEPT, SO EVERY DAMAGE OVER TIME IT APPLIES TAKES THE SAME MULTIPLIER ITS HITS DO, the floor's ring included. Issue
	// #2749's enemy burn slice; see `DamageOverTimeMultiplier`. THE RING IS PASSED, NOT LEFT TO ITS DEFAULT: the ring's
	// parameter defaults to an Outpost, so a call without it compiles and gives the damage over time an Outpost's
	// multiplier on every ring -- which is what the rebase onto the ring slice first produced.
	WornDamageMultiplier = Effects::CorruptedStalkerDamageMultiplier(DifficultyTier, Ring);
	Abilities->SetNumericAttributeBase(AttackDamage,
		Abilities->GetNumericAttribute(AttackDamage) * WornDamageMultiplier);

	// ENOUGH FERVOUR FOR ITS ULTIMATE ONCE, on every floor, since every floor it hunts raises it through here. See
	// `CorruptedStalkerStartingFervour`.
	Abilities->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
									   Effects::CorruptedStalkerStartingFervour);

	// AND NOTHING WRITES OVER IT FROM HERE ON. The diagnostic window w54d measured one archetype setter taking armour
	// from 416.1 to 0 and crit from 0 to 5.
	bHoldsAPlayerBuild = true;
	BasicAttack = UCataclysmWeaponSkills::BasicAttackFor(UCataclysmItemModifiers::LoadBaseTable(), Entry.WeaponType);
	// THE WEAPON'S SKILLS, AND A STALKER'S OWN IN PLACE OF THEM WHERE A ROW STATES ONE: Ysolde's Undertow.
	const UDataTable* SkillTable = UCataclysmWeaponSkills::LoadGeneratedTable();
	Skills = UCataclysmWeaponSkills::WithAStalkersOwn(
		SkillTable, Entry.DamageType.ToString(),
		UCataclysmWeaponSkills::SkillsFor(SkillTable, Entry.WeaponType, Entry.DamageType.ToString()));
	WornEntryName = Entry.Name;

	// AND IT DEALS ITS ENTRY'S DAMAGE TYPE, as the corrupted former character wearing that build: a Void entry's blows
	// meet the player's Void resistance. Ruled by the coordinating session on 2026-11-25 for slice B3. Not the dungeon's
	// sender: it is not the Cataclysm's creature, and nothing gives it one (`ACataclysmDungeonGameMode::
	// GiveTheDungeonsCataclysm` is not called on it). Raised again through here on every floor it hunts and after a load.
	if (!Entry.DamageType.IsNone())
	{
		DamageType = Entry.DamageType;
	}
	return true;
}

float ACataclysmCorruptedStalkerCharacter::AttackReachCm() const
{
	return bHoldsAPlayerBuild && BasicAttack.Slot != ECataclysmAbilitySlot::None && BasicAttack.Params.RadiusCm > 0.0f
		? BasicAttack.Params.RadiusCm
		: Super::AttackReachCm();
}

bool ACataclysmCorruptedStalkerCharacter::AttackReachIsAContactReach() const
{
	// THE SAME QUESTION `AttackReachCm` ASKS, so the two cannot disagree: once its reach is its weapon's basic attack,
	// that is a player skill's radius started from its centre, and not a contact reach. Issue #2706.
	return bHoldsAPlayerBuild && BasicAttack.Slot != ECataclysmAbilitySlot::None && BasicAttack.Params.RadiusCm > 0.0f
		? false
		: Super::AttackReachIsAContactReach();
}

TArray<ECataclysmAbilitySlot> ACataclysmCorruptedStalkerCharacter::ChoiceOrder()
{
	using Slot = ECataclysmAbilitySlot;
	return {Slot::Aura, Slot::Support, Slot::Movement, Slot::Ultimate, Slot::Heavy, Slot::Special};
}

const FCataclysmWeaponSkill* ACataclysmCorruptedStalkerCharacter::SkillIn(ECataclysmAbilitySlot Slot) const
{
	// BY ITS DESIGNED SLOT, the slot every rule reads since issue #837 layer 3; a Stalker presses no keys.
	return Skills.FindByPredicate([Slot](const FCataclysmWeaponSkill& Skill)
		{ return UCataclysmWeaponSkills::DesignedSlotOf(Skill) == Slot; });
}

bool ACataclysmCorruptedStalkerCharacter::IsRunningASkillIn(ECataclysmAbilitySlot Slot) const
{
	const UAbilitySystemComponent* Abilities = GetAbilitySystemComponent();
	if (!Abilities)
	{
		return false;
	}
	// EVERY GRANT IS ITS OWN SPEC, because `UCataclysmTriggeredSkill::Trigger` grants a new one each time, and the
	// slot is stamped on the instance it grants.
	for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
	{
		const UCataclysmGameplayAbility* Running = Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance());
		if (Spec.IsActive() && Running && Running->GetDesignedSlot() == Slot)
		{
			return true;
		}
	}
	return false;
}

TArray<FCataclysmEnemyAbility> ACataclysmCorruptedStalkerCharacter::EnemyAbilities() const
{
	using Effects = UCataclysmDungeonModifierEffects;
	using Vital = UCataclysmVitalAttributeSet;

	const UAbilitySystemComponent* Abilities = GetAbilitySystemComponent();
	const UDataTable* SlotTable = UCataclysmSkillSlots::LoadGeneratedTable();
	const auto Read = [Abilities](const FGameplayAttribute& Attribute)
	{
		return Abilities && Abilities->HasAttributeSetForAttribute(Attribute)
			? Abilities->GetNumericAttribute(Attribute) : 0.0f;
	};
	const float Mana = Read(Vital::GetManaAttribute());
	const float MaxMana = Read(Vital::GetMaxManaAttribute());
	const auto UnreservedMana = [Abilities, MaxMana]()
	{
		const UCataclysmAbilitySystemComponent* Reserving = Cast<const UCataclysmAbilitySystemComponent>(Abilities);
		return Reserving ? Reserving->UnreservedMaximumMana() : MaxMana;
	};
	const float Health = Read(Vital::GetHealthAttribute());
	const float MaxHealth = Read(Vital::GetMaxHealthAttribute());
	const float Fervour = Read(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute());
	constexpr float Anywhere = 1000000.0f;

	// A SKILL'S RADIUS AT THIS CREATURE'S OWN AREA OF EFFECT, as its swing measures it (`UCataclysmSkillTemplate::
	// ScaledRadiusCm`): the radius of a skill with an area tag follows the stat, and a plain strike's reach does not. The
	// stated radius was read here until 2026-12-21, which was never too far while no Stalker's area was below 100 (Tamsin's
	// is above it, by the Whip's implicit). The Shadow's line has 90, so Morwen would have started Reaping Hour, 8 m by its
	// row, from as far as 8 m with a swing that reaches 7.2, and spent the Fervour of her one Ultimate a floor on nobody.
	const auto RadiusItReachesCm = [Abilities](const FCataclysmWeaponSkill& Held, const FGameplayTagContainer& EffectiveTags)
	{
		return EffectiveTags.HasTag(UCataclysmDamageCalculation::AreaDamageTag())
			? Held.Params.RadiusCm
				* UCataclysmSkillEffects::AsMultiplierForSkill(
					Abilities, UCataclysmCombatAttributeSet::GetAreaOfEffectAttribute(),
					FName(UCataclysmItemModifiers::AreaOfEffectStat), EffectiveTags)
			: Held.Params.RadiusCm;
	};

	TArray<FCataclysmEnemyAbility> Choices;
	for (const ECataclysmAbilitySlot Slot : ChoiceOrder())
	{
		FCataclysmEnemyAbility Choice;
		Choice.Name = FName(*UEnum::GetValueAsString(Slot));
		Choice.WindUpSeconds = 0.0f;
		const FCataclysmWeaponSkill* Skill = SkillIn(Slot);
		const FCataclysmSkillSlotNumbers Numbers = UCataclysmSkillSlots::NumbersFor(SlotTable, Slot);

		// ITS TAGS AS ITS WORN ENCHANTMENTS LEAVE THEM, as the cast reads them: the double of a player whose Quench cuts a full
		// circle holds an area skill, and its row has no area tag. Its reach, its cooldown, its use time and what an aura
		// holds back are asked with these.
		const FGameplayTagContainer EffectiveTags = Skill
			? UCataclysmAbilitySystemComponent::EffectiveTagsIn(Skill->Tags, Abilities) : FGameplayTagContainer();

		// ITS MANA AT THE LEVEL `Trigger` GRANTS AT, which is the level a player's own grant is at too.
		const float ManaCost = Skill
			? UCataclysmSkillSlots::ManaCostAtLevel(Skill->ManaCost >= 0.0f ? Skill->ManaCost
																			  : Numbers.ManaCostAtLevel100, 1)
			: 0.0f;
		// NOT A HELD SKILL WITH NO SHAPE, which no template runs: `UCataclysmWeaponSkills::TemplateFor` answers null and
		// a cast grants the placeholder, so choosing it would spend a turn and its mana on nothing. Every War row but
		// seven has no shape, and the corrupted double holds whatever a player held (issue #2688 slice 2a). Skipped,
		// and nothing is built to make such a skill work for an enemy, under the standing order of no War work.
		bool bMay = bHoldsAPlayerBuild && Skill && Skill->Shape != ECataclysmSkillShape::None && Mana >= ManaCost
			&& !IsRunningASkillIn(Slot);
		float Nearest = 0.0f;
		float Farthest = Anywhere;
		float Cooldown = Skill ? (Skill->Cooldown >= 0.0f ? Skill->Cooldown : Numbers.Cooldown) : 0.0f;
		switch (Slot)
		{
		case ECataclysmAbilitySlot::Aura:
			// WHEN ITS AURA FITS, AS THE PLAYER'S DOES, since 2026-11-27: the reserve, after this creature's own rows,
			// against what its auras leave unreserved. A percentage of its own maximum mana since 2026-12-21, as the
			// player's is (issue #3021). Until 2026-11-27 it waited for 30% of its mana, a rule removed with the
			// drain ("Its aura reserves like the player's").
			bMay = bMay && MaxMana > 0.0f
				&& UnreservedMana() >= UCataclysmCommand::ManaReserveFor(Abilities, Numbers.ManaReserved, EffectiveTags);
			break;
		case ECataclysmAbilitySlot::Support:
			bMay = bMay && MaxHealth > 0.0f && Health < Effects::CorruptedStalkerSupportBelowHealthShare * MaxHealth;
			Cooldown = FMath::Max(Cooldown, Skill ? Skill->Params.Duration : 0.0f);
			break;
		case ECataclysmAbilitySlot::Movement:
			Nearest = Effects::CorruptedStalkerMovementBeyondCm;
			break;
		case ECataclysmAbilitySlot::Ultimate:
			bMay = bMay && Fervour >= Numbers.FervourCost;
			Farthest = Skill ? RadiusItReachesCm(*Skill, EffectiveTags) : 0.0f;
			break;
		default:
			// A STRIKE REACHES ITS RADIUS, A SHOT ITS RANGE.
			Farthest = Skill ? FMath::Max(RadiusItReachesCm(*Skill, EffectiveTags), Skill->Params.RangeCm) : 0.0f;
			break;
		}
		Choice.MinRangeCm = bMay ? Nearest : 1.0f;
		Choice.MaxRangeCm = bMay ? Farthest : 0.0f;
		Choice.Shape = Skill ? Skill->Shape : ECataclysmSkillShape::None;
		// THE SKILL'S OWN PERCENTAGE. Its aura is switched on and is no attack.
		if (Skill && Slot != ECataclysmAbilitySlot::Aura)
		{
			Choice.DamagePercent = Skill->DamagePercent >= 0.0f ? Skill->DamagePercent : Numbers.DamagePercent;
		}
		Choice.CooldownSeconds = Skill
			? UCataclysmGameplayAbility::CooldownAfterReduction(Abilities, Cooldown, EffectiveTags) : 0.0f;
		// A SKILL WITH NO COOLDOWN, A HEAVY SINCE 2026-12-16, WAITS ITS USE TIME instead: its Use Time times this
		// creature's own swing with the skill's tags, which its attack speed shortens. A judgement the coordinating
		// session approved that day. Not the Aura, a toggle. Not through `CooldownAfterReduction`, whose Heavy clause
		// would count attack speed a second time.
		if (Skill && Cooldown <= 0.0f && Slot != ECataclysmAbilitySlot::Aura)
		{
			const float UseTime = Skill->UseTime > 0.0f ? Skill->UseTime : Numbers.UseTime;
			Choice.CooldownSeconds = UseTime * UCataclysmBasicAttack::SecondsBetweenSwingsForTags(
				Cast<const UCataclysmAbilitySystemComponent>(Abilities), EffectiveTags);
		}
		Choices.Add(Choice);
	}
	return Choices;
}

void ACataclysmCorruptedStalkerCharacter::UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt)
{
	const TArray<ECataclysmAbilitySlot> Order = ChoiceOrder();
	const FCataclysmWeaponSkill* Skill = Order.IsValidIndex(Index) ? SkillIn(Order[Index]) : nullptr;
	if (!bHoldsAPlayerBuild || !Skill)
	{
		return;
	}
	// NO CAST PLACE, AS THE PLAYER'S OWN USE HAS NONE. Issue #2811, ruled 2026-11-21: a use given a place turns
	// nobody, plays no swing and waits for none (`UCataclysmSkillTemplate::bFreeRepeatHasOrigin`), so with one this
	// creature dealt every blow at once with its body standing still. It is cast from where it stands when its swing
	// connects.
	const FVector Aim = Target ? Target->GetActorLocation() : AimedAt;
	UCataclysmTriggeredSkill::Trigger(this, *Skill, Aim, /*DamageShare=*/1.0f, /*bPaysCost=*/true);

	// A LEAP MOVED IT AT ONCE, so the path it was following is stale; the controller chases again on its next pass.
	if (Order[Index] == ECataclysmAbilitySlot::Movement)
	{
		if (AAIController* Brain = Cast<AAIController>(GetController()))
		{
			Brain->StopMovement();
		}
	}
}

void ACataclysmCorruptedStalkerCharacter::RefreshWalkSpeed()
{
	const UCataclysmAbilitySystemComponent* Abilities =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	if (bHoldsAPlayerBuild && Abilities)
	{
		// IMMUNE TO SLOW, IT KEEPS WHAT RAISES ITS SPEED AND DROPS WHAT LOWERS IT, as the player does. `IsImmuneTo` answers
		// yes as well while a row says that nothing may lower the holder's speed, so this one question asks both of the
		// player's. The base class asks it again for Cripple and the other slows laid on it.
		const float MetresPerSecond = ACataclysmPlayerCharacter::MovementSpeedOf(
			*Abilities, UCataclysmSkillTemplate::IsImmuneTo(this, TEXT("Slow")));

		// A FIGURE OF NOUGHT IS NOT WRITTEN, as the player's is not (`ApplyMovementSpeed`): it would hold the creature where it
		// stands, and what roots a creature is no stat.
		if (MetresPerSecond > 0.0f)
		{
			DesignedWalkSpeedCmPerSecond = MetresPerSecond * ACataclysmPlayerCharacter::CentimetresPerMetre;
		}
	}
	Super::RefreshWalkSpeed();
}

float ACataclysmCorruptedStalkerCharacter::DesignedSecondsBetweenAttacks() const
{
	return bHoldsAPlayerBuild ? UCataclysmDungeonModifierEffects::CorruptedStalkerSecondsBetweenSkillUses
							  : Super::DesignedSecondsBetweenAttacks();
}

void ACataclysmCorruptedStalkerCharacter::AfterRegenerationStep()
{
	using Effects = UCataclysmDungeonModifierEffects;
	using Vital = UCataclysmVitalAttributeSet;

	Super::AfterRegenerationStep();
	UAbilitySystemComponent* Abilities = GetAbilitySystemComponent();
	if (!bHoldsAPlayerBuild || !Abilities || UCataclysmSkillEffects::IsDead(this))
	{
		return;
	}

	// NO AURA RULE OF ITS OWN SINCE 2026-11-27. Its aura reserves mana as the player's does and drains nothing, so the
	// rule that switched it off below 30% of its mana was removed, ruled by the coordinating session: "Its aura reserves
	// like the player's."

	// A POTION BELOW THE RULED SHARE OF ITS HEALTH, THE FIRST SLOT THAT CAN POUR ONE, under the player's rules:
	// `UCataclysmPotions::Drink` refuses while a heal runs and when a slot holds too few charges.
	const float MaxHealth = Abilities->GetNumericAttribute(Vital::GetMaxHealthAttribute());
	if (MaxHealth > 0.0f
		&& Abilities->GetNumericAttribute(Vital::GetHealthAttribute()) < Effects::CorruptedStalkerPotionBelowHealthShare * MaxHealth)
	{
		for (int32 Slot = 0; Slot < UCataclysmPotions::SlotCount; ++Slot)
		{
			const ECataclysmPotionRefusal Refused = UCataclysmPotions::Drink(this, Slot);
			if (Refused == ECataclysmPotionRefusal::None || Refused == ECataclysmPotionRefusal::AHealIsRunning)
			{
				break;
			}
		}
	}

	// AND A DRINK'S HEAL RUNS ON, as the player's does from the player's own step.
	UCataclysmPotions::HealStep(this, UCataclysmRegeneration::StepSeconds);
}

int32 ACataclysmCorruptedStalkerCharacter::RarityStepItPaysAs() const
{
	return bHoldsAPlayerBuild ? FirstBossRarityStep : Super::RarityStepItPaysAs();
}

int32 ACataclysmCorruptedStalkerCharacter::RandomGearDropsGiven() const
{
	return bHoldsAPlayerBuild ? 0 : Super::RandomGearDropsGiven();
}

TArray<int32> ACataclysmCorruptedStalkerCharacter::WornPiecesThatDrop(int32 PieceCount, FRandomStream& Stream)
{
	TArray<int32> Dropped;
	for (int32 Index = 0; Index < PieceCount; ++Index)
	{
		if (Stream.FRand() < UCataclysmDungeonModifierEffects::CorruptedStalkerPieceDropChance)
		{
			Dropped.Add(Index);
		}
	}
	return Dropped;
}

void ACataclysmCorruptedStalkerCharacter::DropWhatItWore(UWorld* World, const FVector& At, FRandomStream& Stream,
														 float MagicFind)
{
	if (!World || !bHoldsAPlayerBuild)
	{
		return;
	}
	// THE ITEMS AS IT WORE THEM: their values were rolled at the tier being played when it was raised.
	const TArray<int32> Dropped = WornPiecesThatDrop(Pieces.Num(), Stream);

	// AUTO-LOOT IS OFFERED THEM, as it is all gear that drops (ruled 2026-12-30), at the magic find the rest of this kill is
	// rolled with. A RAISED ONE'S TOO: `bDroppedByARaisedCreature` only stops Trick or Treat from answering the pick-up. This
	// is reached only when the death pays, and the gear a raised creature rolls is offered in `SpawnDropsFor` as well.
	const UDataTable* DropRows = UCataclysmDropRoll::LoadEnemyDropTable();
	FCataclysmAutoLoot AutoLoot(World, MagicFind + UCataclysmDropRoll::MagicFindFrom(
		DropRows, UCataclysmDropSpawner::EnemyRarityForStep(DropRows, RarityStepItPaysAs())));
	for (int32 Each = 0; Each < Dropped.Num(); ++Each)
	{
		if (AutoLoot.Takes(Pieces[Dropped[Each]]))
		{
			continue;
		}
		ACataclysmDroppedItem* Drop = UCataclysmDropSpawner::PutOnTheFloor(
			World, At + UCataclysmDropSpawner::ScatterOffset(Each, Dropped.Num()), Pieces[Dropped[Each]], NAME_None, 0);
		if (Drop)
		{
			Drop->bDroppedByARaisedCreature = bRaisedByARule;
		}
	}
}

void ACataclysmCorruptedStalkerCharacter::AttackTarget(AActor* Target)
{
	if (!bHoldsAPlayerBuild || BasicAttack.Slot == ECataclysmAbilitySlot::None || !Target || Target == this)
	{
		Super::AttackTarget(Target);
		return;
	}

	// ITS WEAPON'S BASIC ATTACK, WITH NO CAST PLACE, as the player's is: it turns to face its target, swings, and its
	// blow lands when the swing connects. Issue #2811, ruled 2026-11-21. Until then it was given its own place, "the
	// way the enemy-cast measurement of window w53 started a creature's Strike"; that measurement recorded only that
	// such a Strike hurt the player, and no fault without a place.
	UCataclysmTriggeredSkill::Trigger(this, BasicAttack, Target->GetActorLocation(), /*DamageShare=*/1.0f,
									  /*bPaysCost=*/false);
}
