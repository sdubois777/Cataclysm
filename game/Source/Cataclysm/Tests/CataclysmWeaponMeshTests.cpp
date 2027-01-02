// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
// For a weapon left standing in the ground, which draws no weapon in a
// hand while it stands there. Issue #1141.
#include "AbilitySystem/CataclysmBuriedWeapon.h"
#include "AbilitySystem/CataclysmLodgedWeapon.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Items/CataclysmWhipRope.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

/**
 * Tests for the weapon drawn in the player character's hand. Issue #1125.
 *
 * WHAT THESE GUARD. No weapon was drawn anywhere in this game. A player equipped
 * a Greataxe, its stats and its six skills changed, and nothing on screen
 * changed at all.
 *
 * THE HALF THAT BREAKS SILENTLY IS CLEARING, NOT DRAWING. A
 * `RefreshWeaponMeshes` that only ever assigned a mesh would look completely
 * correct in play until somebody took a weapon off: the old one would stay in
 * the character's hand for ever, while the gear panel and every number said the
 * hand was empty. `ItStopsDrawingAWeaponThatWasTakenOff` below is the assertion
 * this file exists for.
 *
 * THESE NEED THE MODELS IN `game/Content/Models/Weapons`, which are ours and in git. Where git LFS
 * has fetched only pointers they report through `CataclysmTestSkip::ReportSkippedHalf` rather than failing.
 *
 * WHAT THESE DELIBERATELY DO NOT COVER. Whether the weapon looks right, sits in
 * the hand at a sensible angle, or is a sensible size. The automation command
 * passes `-nullrhi`, so nothing reaches a screen under test. Somebody has to
 * look.
 */

namespace CataclysmWeaponMeshTest
{
	/** Real rows in `game/Data/ItemBases.csv`, chosen so the two shapes that
	 *  matter are both covered: a one-handed weapon that leaves the off-hand
	 *  free, and a two-handed one that takes both slots. */
	const TCHAR* OneHandedBase = TEXT("Weapon_Sword");
	const TCHAR* OffHandBase = TEXT("Weapon_Shield");
	const TCHAR* TwoHandedBase = TEXT("Weapon_Greatsword");

	/** A weapon that is worn on the hand and not held in it. It drew nothing until 2026-12-31. */
	const TCHAR* WornOnTheHandBase = TEXT("Weapon_Fist");

	FCataclysmItem Plain(const TCHAR* Base)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		return Item;
	}

	ACataclysmPlayerCharacter* SpawnPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Actor =
			World->SpawnActor<ACataclysmPlayerCharacter>(
				FVector::ZeroVector, FRotator::ZeroRotator);
		if (State && Actor)
		{
			Actor->SetPlayerState(State);
			Actor->OnRep_PlayerState();
			return Actor;
		}
		return nullptr;
	}

	/**
	 * Wears an item and redraws, which is what an equipment change does.
	 *
	 * @return what is worn in that slot afterwards, or None. **Checked by every
	 *         caller before it looks at a hand.** The first version of these
	 *         tests assumed the equip worked and asserted only on the mesh, so
	 *         when a starting weapon got in the way the failure read "no weapon
	 *         is drawn" and said nothing about why.
	 */
	FName Wear(ACataclysmPlayerCharacter* Player, const TCHAR* Base,
			   ECataclysmGearSlot& OutSlot)
	{
		// OutSlot IS AN OUTPUT AND NOT A REQUEST, which is easy to read the
		// wrong way round. `UCataclysmEquipmentComponent::Equip` chooses the
		// slot itself -- the first free candidate -- and writes back which one
		// it used. `EquipInto` is the one that takes a slot you name. These
		// tests empty both weapon slots first, so Weapon1 is always the first
		// free candidate and the answer is always Weapon1; the parameter is
		// still passed by reference so a caller reads the truth rather than
		// what it hoped for.
		UCataclysmEquipmentComponent* Equipment = Player->GetEquipment();
		if (!Equipment)
		{
			return NAME_None;
		}

		// EVERY WEAPON SLOT IS EMPTIED FIRST. The character puts on a starting
		// Greataxe at BeginPlay, which is two-handed and therefore occupies both
		// weapon slots, so equipping over it takes the swap path rather than the
		// ordinary one. These tests are about drawing a weapon, not about how
		// swapping resolves -- CataclysmEquipmentTests.cpp owns that -- so they
		// start from an empty pair of hands and say so.
		FCataclysmItem Discarded;
		Equipment->Unequip(ECataclysmGearSlot::Weapon1, Discarded);
		Equipment->Unequip(ECataclysmGearSlot::Weapon2, Discarded);

		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		Equipment->Equip(Plain(Base), Removed, AlsoRemoved, OutSlot);

		// DRIVEN DIRECTLY RATHER THAN LEFT TO THE BROADCAST. Equip does
		// broadcast, and in the running game that reaches OnEquipmentChanged
		// and then RefreshWeaponMeshes. Calling it here as well makes the test
		// independent of whether the handler happens to be bound in a world
		// that was never possessed.
		Player->RefreshWeaponMeshes();

		const FCataclysmItem* Worn = Equipment->EquippedAt(OutSlot);
		return Worn ? Worn->Base : NAME_None;
	}

	/** The named weapon component, or null. Found by name rather than by class
	 *  because the character's camera brings a CameraProxyMeshComponent of its
	 *  own, which also derives from UStaticMeshComponent. */
	UStaticMeshComponent* HandNamed(const AActor* Player,
									const TCHAR* Name)
	{
		TArray<UStaticMeshComponent*> All;
		Player->GetComponents<UStaticMeshComponent>(All);
		for (UStaticMeshComponent* Component : All)
		{
			if (Component && Component->GetName() == Name)
			{
				return Component;
			}
		}
		return nullptr;
	}

	/** Whether a weapon's model loads at all. Every one is ours and in git since 2026-12-31, so on a sound checkout it does. */
	bool WeaponArtIsPresent()
	{
		const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
		if (!Table)
		{
			return false;
		}

		float Scale = 1.0f;
		return UCataclysmWeaponMeshes::MeshFor(
				   Table, FName(OffHandBase), Scale) != nullptr;
	}

	FString NoArtReason()
	{
		return TEXT("the Shield's model did not load (git LFS?), so "
					"every weapon mesh lookup answers null and there is nothing "
					"to see in a hand. That the table has a row for every "
					"weapon base IS checked; that a mesh reaches a hand is not. "
					"See game/docs/weapon-source-assets.md.");
	}
}

#define CATACLYSM_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// --------------------------------------------------------------------------
// The table
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmWeaponMeshTableTest,
	"Cataclysm.WeaponMesh.EveryWeaponBaseHasARowInTheTable")
{
	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
	if (!TestNotNull(TEXT("DT_WeaponMeshes"), Table))
	{
		return false;
	}

	// EVERY WEAPON BASE. A base with no
	// row would draw nothing and say nothing, which is the failure this table
	// exists to make impossible.
	for (const TCHAR* Base : {CataclysmWeaponMeshTest::OneHandedBase,
							  CataclysmWeaponMeshTest::OffHandBase,
							  CataclysmWeaponMeshTest::TwoHandedBase,
							  CataclysmWeaponMeshTest::WornOnTheHandBase})
	{
		TestTrue(FString::Printf(TEXT("%s has a row"), Base),
			UCataclysmWeaponMeshes::HasRowFor(Table, FName(Base)));
	}

	// AND A BASE THAT IS NOT A WEAPON HAS NONE, so that "has a row" means
	// something rather than answering true for anything asked of it.
	TestFalse(TEXT("a helm has no weapon mesh row"),
		UCataclysmWeaponMeshes::HasRowFor(Table, TEXT("Head_Helm")));

	return true;
}

CATACLYSM_TEST(FCataclysmWeaponWornOnTheHandTest,
	"Cataclysm.WeaponMesh.AFistWeaponIsWornOnTheHandAndMirroredForTheLeft")
{
	using namespace CataclysmWeaponMeshTest;
	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("DT_WeaponMeshes"), Table) || !TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// UNTIL 2026-12-31 A FIST DREW NOTHING. A character with no weapon at all still shows bare hands.
	for (const TCHAR* const Fist : {WornOnTheHandBase, TEXT("Weapon_Fist_Knuckles"), TEXT("Weapon_Fist_Claws"), TEXT("Weapon_Fist_Cestus"), TEXT("Weapon_Fist_Blood_Wraps")})
	{
		float Scale = 0.0f;
		const UStaticMesh* const Mesh = UCataclysmWeaponMeshes::MeshFor(Table, FName(Fist), Scale);
		if (TestNotNull(FString::Printf(TEXT("%s has its model"), Fist), Mesh))
		{
			TestTrue(FString::Printf(TEXT("**%s is worn, not held**"), Fist), UCataclysmWeaponMeshes::IsWornOnTheHand(*Mesh));
			const FBox Box = Mesh->GetBoundingBox();
			TestTrue(FString::Printf(TEXT("%s: the hand is inside it, and it strikes along +Y, where the fingers' joints are"), Fist), Box.IsInside(FVector::ZeroVector) && Box.Max.Y > 5.0);
		}
		TestTrue(FString::Printf(TEXT("%s is as it was made on the right hand"), Fist), UCataclysmWeaponMeshes::GripFor(Table, FName(Fist), 1.0f).Equals(FTransform::Identity, 1.e-3f));
		TestTrue(FString::Printf(TEXT("**%s is its own mirror image on the left**"), Fist),
			UCataclysmWeaponMeshes::GripFor(Table, FName(Fist), 1.0f, /*bInTheLeftHand=*/true).GetScale3D().Equals(FVector(-1.0, 1.0, 1.0), 1.e-3));
	}
	TestTrue(TEXT("CONTROL: a sword in the left hand is no mirror image"), UCataclysmWeaponMeshes::GripFor(Table, FName(OneHandedBase), 1.0f, true).GetScale3D().Equals(FVector::OneVector, 1.e-3));

	ACataclysmPlayerCharacter* const Player = SpawnPlayer(World);
	ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
	if (!TestNotNull(TEXT("a player"), Player) || !TestEqual(TEXT("set-up: Claws are worn"), Wear(Player, TEXT("Weapon_Fist_Claws"), WentTo), FName(TEXT("Weapon_Fist_Claws"))))
	{
		return false;
	}
	const UStaticMeshComponent* const Right = HandNamed(Player, TEXT("RightHandWeapon"));
	TestTrue(TEXT("**THE CLAWS ARE ON THE HAND**"), Right && Right->GetStaticMesh());
	TestNull(TEXT("**and no skill takes them for a blade to heat or to throw**"), FCataclysmSkillBodies::WeaponInTheHand(*Player));
	TestEqual(TEXT("set-up: a sword is worn"), Wear(Player, OneHandedBase, WentTo), FName(OneHandedBase));
	TestNotNull(TEXT("CONTROL: a sword is one"), FCataclysmSkillBodies::WeaponInTheHand(*Player));
	return true;
}

// --------------------------------------------------------------------------
// The hands
// --------------------------------------------------------------------------

CATACLYSM_TEST(FCataclysmWeaponReachesTheHandTest,
	"Cataclysm.WeaponMesh.EquippingAWeaponPutsItInTheRightHand")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player = CataclysmWeaponMeshTest::SpawnPlayer(World);
	if (TestNotNull(TEXT("a player"), Player))
	{
		if (CataclysmWeaponMeshTest::WeaponArtIsPresent())
		{
			// WHAT IS WORN IS ASSERTED FIRST, so that a failure here names the
			// equipment rather than the mesh. Without it an equip that did not
			// take reads as "no weapon is drawn", which points at the wrong
			// half of the feature.
			ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
			const FName Worn = CataclysmWeaponMeshTest::Wear(
				Player, CataclysmWeaponMeshTest::OneHandedBase, WentTo);

			TestEqual(TEXT("the sword is worn in the first weapon slot"),
				Worn, FName(CataclysmWeaponMeshTest::OneHandedBase));

			const UStaticMeshComponent* Right =
				CataclysmWeaponMeshTest::HandNamed(Player, TEXT("RightHandWeapon"));

			if (TestNotNull(TEXT("the right hand component"), Right))
			{
				// COMPARED RATHER THAN PASSED TO TestNotNull, because
				// GetStaticMesh returns a TObjectPtr and the template cannot
				// deduce a raw pointer type from one.
				TestTrue(TEXT("a weapon is drawn in the right hand"),
					Right->GetStaticMesh() != nullptr);
			}
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(
				*this, CataclysmWeaponMeshTest::NoArtReason());
		}
	}

	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmWeaponLeavesTheHandTest,
	"Cataclysm.WeaponMesh.ItStopsDrawingAWeaponThatWasTakenOff")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player = CataclysmWeaponMeshTest::SpawnPlayer(World);
	UCataclysmEquipmentComponent* Equipment =
		Player ? Player->GetEquipment() : nullptr;

	if (TestNotNull(TEXT("a player with equipment"), Equipment))
	{
		if (CataclysmWeaponMeshTest::WeaponArtIsPresent())
		{
			ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
			const FName Worn = CataclysmWeaponMeshTest::Wear(
				Player, CataclysmWeaponMeshTest::OneHandedBase, WentTo);

			TestEqual(TEXT("the sword is worn to begin with"),
				Worn, FName(CataclysmWeaponMeshTest::OneHandedBase));

			UStaticMeshComponent* Right =
				CataclysmWeaponMeshTest::HandNamed(Player, TEXT("RightHandWeapon"));

			if (TestNotNull(TEXT("the right hand component"), Right))
			{
				TestTrue(TEXT("it starts by holding something"),
					Right->GetStaticMesh() != nullptr);

				// AND NOW THE HAND IS EMPTIED. This is the assertion this file
				// exists for: a RefreshWeaponMeshes that only ever assigned
				// would pass every other check here and leave a weapon in the
				// hand of a character that is no longer carrying one.
				FCataclysmItem Removed;
				Equipment->Unequip(ECataclysmGearSlot::Weapon1, Removed);
				Player->RefreshWeaponMeshes();

				TestTrue(TEXT("and taking it off empties the hand"),
					Right->GetStaticMesh() == nullptr);
			}
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(
				*this, CataclysmWeaponMeshTest::NoArtReason());
		}
	}

	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmWeaponSwapRedrawsTest,
	"Cataclysm.WeaponMesh.SwappingATwoHandedWeaponForAOneHandedOneRedrawsTheHand")
{
	// WRITTEN BECAUSE THE OTHER TESTS IN THIS FILE FAILED FIRST TIME AND THE
	// FIX COULD HAVE HIDDEN A REAL FAULT. They equipped a one-handed weapon
	// straight over the two-handed Greataxe the character starts wearing, and
	// the right hand came back empty. The fix was to empty both weapon slots
	// first, which made those tests test what they say -- and would also have
	// buried the question of whether the swap itself is broken.
	//
	// SWAPPING IS AN ORDINARY THING A PLAYER DOES, so it gets its own test
	// rather than being assumed. This starts from the character's real starting
	// state, wearing the two-handed Greataxe, and equips a one-handed sword
	// over it exactly as a player would.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player = CataclysmWeaponMeshTest::SpawnPlayer(World);
	UCataclysmEquipmentComponent* Equipment =
		Player ? Player->GetEquipment() : nullptr;

	if (TestNotNull(TEXT("a player with equipment"), Equipment))
	{
		if (CataclysmWeaponMeshTest::WeaponArtIsPresent())
		{
			// THE STARTING STATE IS PUT ON DELIBERATELY rather than relied on.
			// GiveStartingWeapon runs from BeginPlay behind a HasAuthority
			// check, and a test world is not the running game, so what a
			// character happens to be wearing here is not something to build an
			// assertion on top of.
			// AN LVALUE, BECAUSE Equip TAKES THE SLOT BY NON-CONST REFERENCE
			// AND CAN CHANGE IT. A two-handed weapon lands in Weapon1 whichever
			// slot was asked for, and the caller is told which one it actually
			// went to. Passing the enumerator directly does not compile.
			ECataclysmGearSlot Slot = ECataclysmGearSlot::Weapon1;
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			Equipment->Equip(
				CataclysmWeaponMeshTest::Plain(TEXT("Weapon_Greataxe")),
				Removed, AlsoRemoved, Slot);
			Player->RefreshWeaponMeshes();

			UStaticMeshComponent* Right =
				CataclysmWeaponMeshTest::HandNamed(Player, TEXT("RightHandWeapon"));

			if (TestNotNull(TEXT("the right hand component"), Right))
			{
				TestTrue(TEXT("the two-handed axe is drawn to begin with"),
					Right->GetStaticMesh() != nullptr);

				const UStaticMesh* Axe = Right->GetStaticMesh();

				// AND NOW THE SWAP, WITH NO UNEQUIP FIRST. The equipment
				// component takes the two-hander off itself; a player never
				// has to.
				// THE COMPONENT CHOOSES THE SLOT AND TELLS YOU WHICH. `Equip`'s
				// fourth parameter is an OUTPUT, not a request: it takes the
				// first free candidate slot, and `EquipInto` is the one that
				// takes a slot you name. That matters here: a two-handed
				// weapon occupies Weapon1 and leaves Weapon2 reading as empty.
				// Until 2026-12-03 a one-handed weapon swapped in over it
				// landed in Weapon2, with Weapon1 empty; since then it lands in
				// **Weapon1**, the hand the two-hander empties
				// (docs/DECISIONS.md, "A new character carries only the weapon it chose"). This test reads the slot back
				// from `SwappedInto` rather than assuming either.
				//
				// THE SLOT IS MEANINGLESS BY DESIGN, AND THE DRAWING FOLLOWS THE
				// ONE WEAPON WORN. UCataclysmEquipmentComponent says so where it
				// relocates a two-hander: "The two weapon slots are
				// interchangeable -- the design says there is no primary hand".
				// So a lone weapon is drawn in the right hand whichever slot holds
				// it (ruled 2026-10-25, `ACataclysmPlayerCharacter::WeaponsInHands`).
				// Until then this asserted the hand of the slot, the left.
				ECataclysmGearSlot SwappedInto = ECataclysmGearSlot::Weapon1;
				Equipment->Equip(
					CataclysmWeaponMeshTest::Plain(
						CataclysmWeaponMeshTest::OneHandedBase),
					Removed, AlsoRemoved, SwappedInto);
				Player->RefreshWeaponMeshes();

				const FCataclysmItem* Worn = Equipment->EquippedAt(SwappedInto);
				if (TestNotNull(TEXT("the sword is worn after the swap"), Worn))
				{
					TestEqual(TEXT("and it is the sword"), Worn->Base,
						FName(CataclysmWeaponMeshTest::OneHandedBase));
				}

				// THE RIGHT HAND, WHICHEVER SLOT IT WENT TO.
				const UStaticMeshComponent* Holding =
					CataclysmWeaponMeshTest::HandNamed(Player, TEXT("RightHandWeapon"));

				if (TestNotNull(TEXT("the right hand"), Holding))
				{
					TestTrue(TEXT("holds a weapon after the swap"),
						Holding->GetStaticMesh() != nullptr);

					TestTrue(TEXT("and it is not the axe"),
						Holding->GetStaticMesh() != Axe);
				}

				// AND THE AXE IS GONE FROM BOTH SLOTS. This is the half that
				// would break silently: a swap that drew the new weapon without
				// clearing the old one leaves the character holding both.
				const FCataclysmItem* First =
					Equipment->EquippedAt(ECataclysmGearSlot::Weapon1);
				const FCataclysmItem* Second =
					Equipment->EquippedAt(ECataclysmGearSlot::Weapon2);
				const FName Axed = TEXT("Weapon_Greataxe");

				TestFalse(TEXT("the two-handed axe is no longer worn"),
					(First && First->Base == Axed)
					|| (Second && Second->Base == Axed));
			}
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(
				*this, CataclysmWeaponMeshTest::NoArtReason());
		}
	}

	World->DestroyWorld(false);
	return true;
}

CATACLYSM_TEST(FCataclysmTwoHandedUsesOneHandTest,
	"Cataclysm.WeaponMesh.ATwoHandedWeaponLeavesTheOffHandEmpty")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player = CataclysmWeaponMeshTest::SpawnPlayer(World);
	if (TestNotNull(TEXT("a player"), Player))
	{
		if (CataclysmWeaponMeshTest::WeaponArtIsPresent())
		{
			ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
			const FName Worn = CataclysmWeaponMeshTest::Wear(
				Player, CataclysmWeaponMeshTest::TwoHandedBase, WentTo);

			TestEqual(TEXT("the greatsword is worn in the first weapon slot"),
				Worn, FName(CataclysmWeaponMeshTest::TwoHandedBase));

			const UStaticMeshComponent* Right =
				CataclysmWeaponMeshTest::HandNamed(Player, TEXT("RightHandWeapon"));
			const UStaticMeshComponent* Left =
				CataclysmWeaponMeshTest::HandNamed(Player, TEXT("LeftHandWeapon"));

			if (TestNotNull(TEXT("the right hand"), Right)
				&& TestNotNull(TEXT("the left hand"), Left))
			{
				TestTrue(TEXT("a two-handed weapon is drawn in the right hand"),
					Right->GetStaticMesh() != nullptr);

				// A LIMITATION, WRITTEN DOWN AS ONE. UCataclysmEquipmentComponent
				// puts a two-handed weapon in Weapon1 and blocks Weapon2, so the
				// left hand has nothing to draw. Holding it in both hands needs
				// a two-handed grip pose, and nothing this project owns has one.
				TestTrue(TEXT("and the off hand stays empty"),
					Left->GetStaticMesh() == nullptr);
			}
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(
				*this, CataclysmWeaponMeshTest::NoArtReason());
		}
	}

	World->DestroyWorld(false);
	return true;
}


CATACLYSM_TEST(FCataclysmPlantedWeaponLeavesTheHandTest,
	"Cataclysm.WeaponMesh.AWeaponLeftInTheGroundIsNotDrawnInTheHand")
{
	// THE VISIBLE HALF OF "YOU FIGHT UNARMED UNTIL YOU DO". The Greatsword's
	// Buried Fire leaves the sword standing in the ground, and nothing is
	// unequipped -- the item stays in Weapon1 the whole time -- so without this
	// the character would go on holding a greatsword the player can see is
	// somewhere else. Issue #1141.
	//
	// AND THE HALF THAT WOULD BREAK SILENTLY IS THE SECOND ONE. Hands that empty
	// and never fill again look exactly like a skill that worked, until the
	// player pulls the sword free and finds they are still holding nothing.
	// `ACataclysmPlantedWeapon::EndPlay` lets go of its caster before asking for
	// the redraw for that reason, and this is what says so.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player = CataclysmWeaponMeshTest::SpawnPlayer(World);
	if (TestNotNull(TEXT("a player"), Player))
	{
		if (CataclysmWeaponMeshTest::WeaponArtIsPresent())
		{
			ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
			const FName Worn = CataclysmWeaponMeshTest::Wear(
				Player, CataclysmWeaponMeshTest::TwoHandedBase, WentTo);

			TestEqual(TEXT("the greatsword is worn to begin with"),
				Worn, FName(CataclysmWeaponMeshTest::TwoHandedBase));

			UStaticMeshComponent* Right =
				CataclysmWeaponMeshTest::HandNamed(Player, TEXT("RightHandWeapon"));

			if (TestNotNull(TEXT("the right hand component"), Right))
			{
				TestTrue(TEXT("it starts by holding something"),
					Right->GetStaticMesh() != nullptr);

				// DRIVEN THROUGH THE ACTOR RATHER THAN THROUGH THE SKILL,
				// because what is being checked is the drawing. What plants the
				// sword in play is UCataclysmStrikeSkill and
				// CataclysmSkillTemplateTests.cpp covers that.
				ACataclysmPlantedWeapon* Sword = ACataclysmPlantedWeapon::Plant(
					Player, Player->GetActorLocation(), TEXT("Greatsword"),
					/*InFire=*/nullptr, /*InMorePerSecond=*/12.0f);

				if (TestNotNull(TEXT("the sword went into the ground"), Sword))
				{
					// THE ITEM IS STILL WORN, which is what makes this a real
					// test rather than a test of unequipping. Without it, empty
					// hands would only mean the greatsword had come off.
					TestNotNull(TEXT("and the greatsword is still worn"),
						Player->GetEquipment()->EquippedAt(WentTo));

					TestTrue(TEXT("but the hand is empty while it stands there"),
						Right->GetStaticMesh() == nullptr);

					Sword->Destroy();

					TestTrue(TEXT("and it is back in the hand once it is gone"),
						Right->GetStaticMesh() != nullptr);
				}
			}
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(
				*this, CataclysmWeaponMeshTest::NoArtReason());
		}
	}

	World->DestroyWorld(false);
	return true;
}

// --------------------------------------------------------------------------
// One weapon worn is drawn in the right hand, whichever slot holds it. Ruled
// 2026-10-25: "There is no primary hand", so the slot means nothing and the
// drawing follows the one weapon worn. Each test asks
// `ACataclysmPlayerCharacter::WeaponsInHands` first, which needs no art, and
// then the hands' meshes when the weapons pack is on the machine.
// --------------------------------------------------------------------------

namespace CataclysmWeaponMeshTest
{
	/** Whether a hand's item is of this base; false for an empty hand. */
	bool HandHolds(const FCataclysmItem* InHand, const TCHAR* Base)
	{
		return InHand && InHand->Base == FName(Base);
	}

	/** Both weapon slots emptied, since a spawned player starts with a Greataxe.
	 *  One set-up check. */
	bool EmptyWeaponSlots(FAutomationTestBase& Test, UCataclysmEquipmentComponent* Equipment)
	{
		FCataclysmItem Discarded;
		Equipment->Unequip(ECataclysmGearSlot::Weapon1, Discarded);
		Equipment->Unequip(ECataclysmGearSlot::Weapon2, Discarded);
		return Test.TestTrue(TEXT("set-up: both weapon slots are empty"),
			Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon1)
			&& Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon2));
	}

	/** A sword placed on the hand-2 box of the paper doll over a greatsword, as a
	 *  player does with `UCataclysmWearing::WearHeldInto`. The greatsword comes off
	 *  and the sword is left in Weapon2 with Weapon1 empty, and that is measured,
	 *  not assumed. One set-up check.
	 *
	 *  NAMES Weapon2 SINCE 2026-12-03. `Equip` with no slot named now puts the sword
	 *  in Weapon1, the hand the greatsword empties (docs/DECISIONS.md, "A new character carries only the weapon it chose"); a weapon placed on
	 *  the hand-2 box is how a lone weapon reaches Weapon2 now. */
	bool WearSwordOverGreatsword(FAutomationTestBase& Test, UCataclysmEquipmentComponent* Equipment)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
		Equipment->Equip(Plain(TwoHandedBase), Removed, AlsoRemoved, Slot);
		Equipment->EquipInto(Plain(OneHandedBase), ECataclysmGearSlot::Weapon2, Removed, AlsoRemoved);
		return Test.TestTrue(TEXT("set-up: the sword placed in Weapon2 leaves it there with Weapon1 empty"),
			Equipment->SlotIsEmpty(ECataclysmGearSlot::Weapon1)
			&& HandHolds(Equipment->EquippedAt(ECataclysmGearSlot::Weapon2), OneHandedBase));
	}

	/** A sword in Weapon1 and a shield in Weapon2. One set-up check. */
	bool WearSwordAndShield(FAutomationTestBase& Test, UCataclysmEquipmentComponent* Equipment)
	{
		FCataclysmItem Removed;
		FCataclysmItem AlsoRemoved;
		Equipment->EquipInto(Plain(OneHandedBase), ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
		Equipment->EquipInto(Plain(OffHandBase), ECataclysmGearSlot::Weapon2, Removed, AlsoRemoved);
		return Test.TestTrue(TEXT("set-up: the sword is in Weapon1 and the shield in Weapon2"),
			HandHolds(Equipment->EquippedAt(ECataclysmGearSlot::Weapon1), OneHandedBase)
			&& HandHolds(Equipment->EquippedAt(ECataclysmGearSlot::Weapon2), OffHandBase));
	}
}

CATACLYSM_TEST(FCataclysmLoneWeaponDrawnRightTest,
	"Cataclysm.WeaponMesh.ALoneOneHandedWeaponInTheSecondSlotIsDrawnInTheRightHand")
{
	using namespace CataclysmWeaponMeshTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// THE CONTROL: A LONE SWORD IN Weapon1 IS DRAWN IN THE RIGHT HAND ALREADY.
	UCataclysmEquipmentComponent* InFirst = NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
	UCataclysmEquipmentComponent* InSecond = NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
	if (!TestNotNull(TEXT("set-up: equipment"), InFirst) || !TestNotNull(TEXT("set-up: equipment"), InSecond))
	{
		return false;
	}
	FCataclysmItem Removed;
	FCataclysmItem AlsoRemoved;
	InFirst->EquipInto(Plain(OneHandedBase), ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
	const FCataclysmItem* Right = nullptr;
	const FCataclysmItem* Left = nullptr;
	ACataclysmPlayerCharacter::WeaponsInHands(InFirst, Right, Left);
	TestTrue(TEXT("control: a lone sword in Weapon1 is drawn in the right hand"), HandHolds(Right, OneHandedBase));
	TestNull(TEXT("control: and the left hand draws nothing"), Left);

	// THE RULE: THE SAME SWORD IN Weapon2, PLACED THERE OVER A TWO-HANDER.
	if (!WearSwordOverGreatsword(*this, InSecond))
	{
		return false;
	}
	ACataclysmPlayerCharacter::WeaponsInHands(InSecond, Right, Left);
	TestTrue(TEXT("a lone sword in Weapon2 is drawn in the right hand"), HandHolds(Right, OneHandedBase));
	TestNull(TEXT("and the left hand draws nothing"), Left);

	// AND ON A CHARACTER'S HANDS.
	if (!WeaponArtIsPresent())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, NoArtReason());
		return true;
	}
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	UCataclysmEquipmentComponent* Equipment = Player ? Player->GetEquipment() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with equipment"), Equipment)
		|| !EmptyWeaponSlots(*this, Equipment)
		|| !WearSwordOverGreatsword(*this, Equipment))
	{
		return false;
	}
	Player->RefreshWeaponMeshes();
	const UStaticMeshComponent* RightHand = HandNamed(Player, TEXT("RightHandWeapon"));
	const UStaticMeshComponent* LeftHand = HandNamed(Player, TEXT("LeftHandWeapon"));
	if (!TestNotNull(TEXT("set-up: the right hand"), RightHand) || !TestNotNull(TEXT("set-up: the left hand"), LeftHand))
	{
		return false;
	}
	TestTrue(TEXT("the right hand draws the sword"), RightHand->GetStaticMesh() != nullptr);
	TestTrue(TEXT("and the left hand draws nothing"), LeftHand->GetStaticMesh() == nullptr);
	return true;
}

CATACLYSM_TEST(FCataclysmTwoWeaponsDrawnBySlotTest,
	"Cataclysm.WeaponMesh.TwoOneHandedWeaponsAreDrawnRightAndLeftBySlot")
{
	using namespace CataclysmWeaponMeshTest;

	// THE CONTROL FOR THE RULE ABOVE: WITH TWO WORN NOTHING MOVES.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	UCataclysmEquipmentComponent* TwoWorn = NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
	if (!TestNotNull(TEXT("set-up: equipment"), TwoWorn) || !WearSwordAndShield(*this, TwoWorn))
	{
		return false;
	}
	const FCataclysmItem* Right = nullptr;
	const FCataclysmItem* Left = nullptr;
	ACataclysmPlayerCharacter::WeaponsInHands(TwoWorn, Right, Left);
	TestTrue(TEXT("Weapon1's sword is drawn in the right hand"), HandHolds(Right, OneHandedBase));
	TestTrue(TEXT("and Weapon2's shield in the left"), HandHolds(Left, OffHandBase));

	if (!WeaponArtIsPresent())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, NoArtReason());
		return true;
	}
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	UCataclysmEquipmentComponent* Equipment = Player ? Player->GetEquipment() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with equipment"), Equipment)
		|| !EmptyWeaponSlots(*this, Equipment)
		|| !WearSwordAndShield(*this, Equipment))
	{
		return false;
	}
	Player->RefreshWeaponMeshes();
	const UStaticMeshComponent* RightHand = HandNamed(Player, TEXT("RightHandWeapon"));
	const UStaticMeshComponent* LeftHand = HandNamed(Player, TEXT("LeftHandWeapon"));
	if (!TestNotNull(TEXT("set-up: the right hand"), RightHand) || !TestNotNull(TEXT("set-up: the left hand"), LeftHand))
	{
		return false;
	}
	TestTrue(TEXT("the right hand draws a weapon"), RightHand->GetStaticMesh() != nullptr);
	TestTrue(TEXT("the left hand draws a weapon"), LeftHand->GetStaticMesh() != nullptr);
	TestTrue(TEXT("and they are different weapons"), RightHand->GetStaticMesh() != LeftHand->GetStaticMesh());
	return true;
}

CATACLYSM_TEST(FCataclysmRightHandEmptiedDrawsOtherTest,
	"Cataclysm.WeaponMesh.TakingTheRightHandWeaponOffOfTwoDrawsTheOtherInTheRightHand")
{
	using namespace CataclysmWeaponMeshTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	UCataclysmEquipmentComponent* TwoWorn = NewObject<UCataclysmEquipmentComponent>(GetTransientPackage());
	if (!TestNotNull(TEXT("set-up: equipment"), TwoWorn) || !WearSwordAndShield(*this, TwoWorn))
	{
		return false;
	}
	const FCataclysmItem* Right = nullptr;
	const FCataclysmItem* Left = nullptr;
	ACataclysmPlayerCharacter::WeaponsInHands(TwoWorn, Right, Left);
	TestTrue(TEXT("control: the shield is drawn in the left hand while the sword is worn"),
		HandHolds(Left, OffHandBase));

	FCataclysmItem TakenOff;
	if (!TestTrue(TEXT("set-up: the sword in Weapon1 comes off"),
			TwoWorn->Unequip(ECataclysmGearSlot::Weapon1, TakenOff)))
	{
		return false;
	}
	ACataclysmPlayerCharacter::WeaponsInHands(TwoWorn, Right, Left);
	TestTrue(TEXT("the shield left alone in Weapon2 is drawn in the right hand"), HandHolds(Right, OffHandBase));
	TestNull(TEXT("and the left hand draws nothing"), Left);

	if (!WeaponArtIsPresent())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, NoArtReason());
		return true;
	}
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	UCataclysmEquipmentComponent* Equipment = Player ? Player->GetEquipment() : nullptr;
	if (!TestNotNull(TEXT("set-up: a player with equipment"), Equipment)
		|| !EmptyWeaponSlots(*this, Equipment)
		|| !WearSwordAndShield(*this, Equipment))
	{
		return false;
	}
	Player->RefreshWeaponMeshes();
	UStaticMeshComponent* RightHand = HandNamed(Player, TEXT("RightHandWeapon"));
	UStaticMeshComponent* LeftHand = HandNamed(Player, TEXT("LeftHandWeapon"));
	if (!TestNotNull(TEXT("set-up: the right hand"), RightHand) || !TestNotNull(TEXT("set-up: the left hand"), LeftHand))
	{
		return false;
	}
	const UStaticMesh* Shield = LeftHand->GetStaticMesh();
	TestTrue(TEXT("control: the left hand draws the shield to begin with"), Shield != nullptr);

	if (!TestTrue(TEXT("set-up: the character's sword comes off"),
			Equipment->Unequip(ECataclysmGearSlot::Weapon1, TakenOff)))
	{
		return false;
	}
	Player->RefreshWeaponMeshes();
	TestTrue(TEXT("the right hand now draws the shield"), RightHand->GetStaticMesh() == Shield);
	TestTrue(TEXT("and the left hand draws nothing"), LeftHand->GetStaticMesh() == nullptr);
	return true;
}


// --------------------------------------------------------------------------
// The grip, 2026-11-27
// --------------------------------------------------------------------------
//
// THE OWNER, PLAY-TESTING: "he's holding the greatsword by the tip.. instead of
// the handle". The hand socket holds a mesh's origin, and SM_Sword_3 puts its
// origin at the blade's tip. Each row now names the mesh point the hand holds
// (GripX to GripZ) and the turn about it (GripPitch to GripRoll), and
// `UCataclysmWeaponMeshes::GripFor` puts that point on the socket. Automation
// tests do not render, so these say where the grip lands, not how it looks.
//
// SINCE 2026-12-31 every weapon is a model of our own, held at its origin, except the shields: they are made upright, and
// their row lays them on the arm.

namespace CataclysmWeaponMeshTest
{
	/** SM_Sword_3's grip, measured from its vertices: the middle of Z 78 to 88. */
	const FVector GreatswordGrip(0.0f, 0.0f, 83.0f);

	/** The shield's own row: which point of it the hand holds. It lies BEHIND the board, whose outer face looks to -Y in the engine. */
	const FVector ShieldGrip(-8.0f, 4.0f, -8.0f);

	/** Where the outer side of a shield on the arm looks, in the hand socket's space: away from the forearm (read from the pictures of 2026-12-23). */
	const FVector AwayFromTheArm(0.72f, 0.07f, -0.69f);

	/** How close to the socket's origin a grip point must land: a tenth of a millimetre. */
	constexpr float GripTolerance = 0.01f;
}

CATACLYSM_TEST(FCataclysmWeaponWornAsTest, "Cataclysm.WeaponMesh.ASkillThatThrowsAWeaponDrawsTheOneThatIsWorn")
{
	using namespace CataclysmWeaponMeshTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
	const FName Sword(OneHandedBase), Falchion(TEXT("Weapon_Sword_Falchion"));
	if (!TestNotNull(TEXT("a player"), Player) || !TestEqual(TEXT("set-up: a Falchion is worn"), Wear(Player, TEXT("Weapon_Sword_Falchion"), WentTo), Falchion))
	{
		return false;
	}
	// EACH BASE HAS A MODEL OF ITS OWN SINCE 2026-12-31, and a skill's tags name the type alone.
	TestEqual(TEXT("**A THROWN FALCHION IS A FALCHION**"), UCataclysmWeaponMeshes::WornAs(Player, Sword), Falchion);
	TestEqual(TEXT("a skill of a weapon that is not worn draws its type's first, as out of a trap"), UCataclysmWeaponMeshes::WornAs(Player, FName(TEXT("Weapon_Axe"))), FName(TEXT("Weapon_Axe")));
	TestEqual(TEXT("a greatsword is no sword"), UCataclysmWeaponMeshes::WornAs(Player, FName(TwoHandedBase)), FName(TwoHandedBase));
	TestEqual(TEXT("CONTROL: nobody's sword is the plain one"), UCataclysmWeaponMeshes::WornAs(nullptr, Sword), Sword);

	// TWO DIFFERENT AXES, which War's Thrown Axe throws by turns: each throw flies as the one that leaves its hand.
	const FName Axe(TEXT("Weapon_Axe")), InRight(TEXT("Weapon_Axe_Hatchet")), InLeft(TEXT("Weapon_Axe_Cleaver")), Throw(TEXT("War_Axe_Special"));
	FCataclysmItem Second, Off, AlsoOff;
	Second.Base = InLeft;
	Second.GearLevel = 3;
	ECataclysmGearSlot SecondWentTo = ECataclysmGearSlot::Weapon1;
	if (TestEqual(TEXT("set-up: a Hatchet is worn"), Wear(Player, TEXT("Weapon_Axe_Hatchet"), WentTo), InRight))
	{
		Player->GetEquipment()->Equip(Second, Off, AlsoOff, SecondWentTo);
		TestEqual(TEXT("set-up: a Cleaver in the other hand"), SecondWentTo, ECataclysmGearSlot::Weapon2);
		TestEqual(TEXT("with no skill named it is the right hand's"), UCataclysmWeaponMeshes::WornAs(Player, Axe), InRight);
		int32 FromTheLeft = 0, FromTheRight = 0;
		for (int32 Use = 0; Use < 2; ++Use)
		{
			TestTrue(TEXT("set-up: the throw's movement begins"), Player->PlaySkillMovement(Throw, ECataclysmMovementPart::Start));
			const bool bLeft = Player->StrikesFromTheLeft(Throw);
			(bLeft ? FromTheLeft : FromTheRight) += 1;
			TestEqual(TEXT("**WHAT FLIES IS THE AXE OF THE HAND THAT THROWS**"), UCataclysmWeaponMeshes::WornAs(Player, Axe, Throw), bLeft ? InLeft : InRight);
		}
		TestTrue(TEXT("set-up: each hand threw once"), FromTheLeft == 1 && FromTheRight == 1);
	}
	TestEqual(TEXT("and what is no weapon stays none"), UCataclysmWeaponMeshes::WornAs(Player, NAME_None), FName(NAME_None));
	return true;
}

namespace CataclysmWeaponKeptTest
{
	/** A base made so good that it is drawn in that condition. */
	FCataclysmItem Kept(const TCHAR* Base, float Condition)
	{
		FCataclysmItem Item;
		Item.Base = FName(Base);
		Item.GearLevel = 3;
		CataclysmPlayerFigure::MakeOfCondition(Item, Condition);
		return Item;
	}

	bool Holds(ACataclysmPlayerCharacter& Player, const FCataclysmItem& Right, const FCataclysmItem* Left = nullptr)
	{
		UCataclysmEquipmentComponent* const Equipment = Player.GetEquipment();
		FCataclysmItem Off, AlsoOff;
		Equipment->Unequip(ECataclysmGearSlot::Weapon1, Off);
		Equipment->Unequip(ECataclysmGearSlot::Weapon2, Off);
		Equipment->EquipInto(Right, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
		if (Left)
		{
			Equipment->EquipInto(*Left, ECataclysmGearSlot::Weapon2, Off, AlsoOff);
		}
		const FCataclysmItem* InRight = nullptr;
		const FCataclysmItem* InLeft = nullptr;
		ACataclysmPlayerCharacter::WeaponsInHands(Equipment, InRight, InLeft);
		return InRight && InRight->Base == Right.Base && (!Left || (InLeft && InLeft->Base == Left->Base));
	}
}

CATACLYSM_TEST(FCataclysmWeaponKeptInTheHandTest, "Cataclysm.WeaponMesh.AWeaponInTheHandIsAsWellKeptAsItsItemIsGood")
{
	using namespace CataclysmWeaponMeshTest;
	using namespace CataclysmWeaponKeptTest;
	using CataclysmPlayerFigure::ConditionOf;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	const FCataclysmItem Sword = Kept(OneHandedBase, 0.0f), Shield = Kept(OffHandBase, 1.0f);
	if (!TestNotNull(TEXT("a player"), Player) || !TestTrue(TEXT("set-up: an everyday sword and a legendary shield are held"), Holds(*Player, Sword, &Shield)))
	{
		return false;
	}
	UStaticMeshComponent* const Right = HandNamed(Player, TEXT("RightHandWeapon"));
	const UStaticMeshComponent* const Left = HandNamed(Player, TEXT("LeftHandWeapon"));
	if (!TestNotNull(TEXT("a right hand"), Right) || !TestNotNull(TEXT("and a left"), Left))
	{
		return false;
	}
	// THE OWNER, 2026-12-31: "an everyday whatever could be beat up and rusty/chipped while a masterful could be pristine and shiny".
	TestEqual(TEXT("**AN EVERYDAY SWORD IS BEATEN**"), ConditionOf(*Right), 0.0f, 1.0e-4f);
	TestEqual(TEXT("**AND THE SHIELD BESIDE IT PRISTINE, each by its own item**"), ConditionOf(*Left), 1.0f, 1.0e-4f);

	// AT THE FORGE, WHERE IT IS WORN.
	TestTrue(TEXT("set-up: the forge makes the worn sword a masterful one"), Player->GetEquipment()->ReplaceEquippedAt(ECataclysmGearSlot::Weapon1, Kept(OneHandedBase, 1.0f)));
	TestEqual(TEXT("**SEEN AT ONCE**"), ConditionOf(*Right), 1.0f, 1.0e-4f);
	TestEqual(TEXT("and the shield is what it was"), ConditionOf(*Left), 1.0f, 1.0e-4f);

	// A WHIP IS SEEN AS ITS ROPE, and its coil is not drawn.
	if (TestTrue(TEXT("set-up: a superb whip is held"), Holds(*Player, Kept(TEXT("Weapon_Whip"), 0.67f))))
	{
		if (const UCataclysmWhipRopeComponent* const Rope = UCataclysmWhipRopeComponent::In(Right))
		{
			TestEqual(TEXT("**THE ROPE IS AS WELL KEPT AS THE WHIP**"), ConditionOf(*Rope), 0.67f, 1.0e-4f);
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the whip's rope did not load (git LFS?): that it is told its condition was not checked"));
		}
	}

	// AN ENEMY'S WEAPON IS AS IT WAS MADE, whatever item it is made from.
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedStalkerCharacter* const Stalker = World->SpawnActor<ACataclysmCorruptedStalkerCharacter>(FVector(900.0, 0.0, 0.0), FRotator::ZeroRotator, Always);
	FRandomStream Dice(2);
	const TArray<FCataclysmStalkerEntry> Entries = ACataclysmCorruptedStalkerCharacter::Entries();
	const FCataclysmStalkerEntry* const Armed = Entries.FindByPredicate([](const FCataclysmStalkerEntry& One) { return One.IsAuthored(); });
	if (TestNotNull(TEXT("a stalker"), Stalker) && TestNotNull(TEXT("and a build for it"), Armed) && TestTrue(TEXT("set-up: it is armed"), Stalker->WearTheBuild(*Armed, /*DifficultyTier=*/4, Dice)))
	{
		const UStaticMeshComponent* const Its = HandNamed(Stalker, TEXT("RightHandWeapon"));
		TestTrue(TEXT("**THE CORRUPTED STALKER'S WEAPON IS AS IT WAS MADE**"), Its && ConditionOf(*Its) == CataclysmPlayerFigure::AsMade);
		TestTrue(TEXT("CONTROL: its items are of another condition"), Stalker->WornPieces().ContainsByPredicate([](const FCataclysmItem& One)
		{
			return One.Base.ToString().StartsWith(TEXT("Weapon_")) && CataclysmPlayerFigure::ConditionOfItem(One) != CataclysmPlayerFigure::AsMade;
		}));
	}
	return true;
}

CATACLYSM_TEST(FCataclysmWeaponKeptThrownTest, "Cataclysm.WeaponMesh.WhatIsThrownAndWhatStaysBehindIsAsWellKeptAsTheWeaponWorn")
{
	using namespace CataclysmWeaponMeshTest;
	using namespace CataclysmWeaponKeptTest;
	using CataclysmPlayerFigure::ConditionOf;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	const FCataclysmItem Worn = Kept(TEXT("Weapon_Axe_Hatchet"), 0.0f), Other = Kept(TEXT("Weapon_Axe_Cleaver"), 1.0f);
	if (!TestNotNull(TEXT("a player"), Player) || !TestTrue(TEXT("set-up: two axes are held, an everyday one and a legendary one"), Holds(*Player, Worn, &Other)))
	{
		return false;
	}
	const FName Axe(TEXT("Weapon_Axe")), Throw(TEXT("War_Axe_Special"));
	int32 FromTheLeft = 0;
	for (int32 Use = 0; Use < 2; ++Use)
	{
		TestTrue(TEXT("set-up: the throw's movement begins"), Player->PlaySkillMovement(Throw, ECataclysmMovementPart::Start));
		const bool bLeft = Player->StrikesFromTheLeft(Throw);
		FromTheLeft += bLeft ? 1 : 0;
		TestEqual(TEXT("**WHAT FLIES IS AS WELL KEPT AS THE AXE OF THE HAND THAT THROWS**"), UCataclysmWeaponMeshes::WornKept(Player, Axe, Throw), bLeft ? 1.0f : 0.0f);
	}
	TestEqual(TEXT("set-up: each hand threw once"), FromTheLeft, 1);
	TestEqual(TEXT("a weapon that is not worn is as it was made"), UCataclysmWeaponMeshes::WornKept(Player, FName(TwoHandedBase)), CataclysmPlayerFigure::AsMade);
	TestEqual(TEXT("and nobody's"), UCataclysmWeaponMeshes::WornKept(nullptr, Axe), CataclysmPlayerFigure::AsMade);

	// ONE THROW, FOLLOWED: in the air, in a body, on the floor.
	const FGameplayTagContainer Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Item.Weapon.Axe, Element.War, Type.Projectile, Slot.Special"));
	TestTrue(TEXT("set-up: the everyday axe alone is held"), Holds(*Player, Worn));
	ACataclysmProjectile* const Shot = ACataclysmProjectile::Fire(Player, FVector::ZeroVector, FVector(1000.0, 0.0, 0.0), 40.0f, 1500.0f, /*InPierce=*/1, /*bInReturns=*/false,
																  /*InDamagePercent=*/100.0f, Tags, /*bInBurns=*/false);
	AActor* const Struck = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("a shot"), Shot) || !TestNotNull(TEXT("somebody struck"), Struck))
	{
		return false;
	}
	USceneComponent* const Root = NewObject<USceneComponent>(Struck);
	Struck->SetRootComponent(Root);
	Root->RegisterComponent();
	UCataclysmProjectileSkill::DrawTheWeaponThrownBy(Shot, Tags, NAME_None);
	TestEqual(TEXT("**THE SHOT REMEMBERS IT**"), Shot->ThrownKept, 0.0f);
	// WHILE IT FLIES THE THROWER TAKES ANOTHER INTO THE HAND: what was thrown stays what it was.
	TestTrue(TEXT("set-up: the legendary one is held now"), Holds(*Player, Other));
	const FName Base = UCataclysmBuriedWeapon::BaseOf(*Shot, Tags, NAME_None);
	const float Flew = UCataclysmBuriedWeapon::KeptOf(*Shot, Tags, NAME_None);
	TestEqual(TEXT("**WHAT IT LEAVES BEHIND IS THE ONE THAT WAS THROWN**"), Flew, 0.0f);
	const UCataclysmLodgedWeapon* const Lodged = UCataclysmLodgedWeapon::LodgeIn(Struck, Tags, FVector(-500.0, 0.0, 0.0), 2.0f, Base, Flew);
	UCataclysmBuriedWeapon* const Buried = UCataclysmBuriedWeapon::BuryIn(Struck, Player, 500.0f, 100.0f, Tags, /*bInBurns=*/false);
	ACataclysmPlantedWeapon* const Lies = ACataclysmPlantedWeapon::Plant(Player, FVector(300.0, 0.0, 0.0), TEXT("Axe"), /*InFire=*/nullptr, /*InMorePerSecond=*/0.0f);
	if (!TestNotNull(TEXT("one is lodged"), Lodged) || !TestNotNull(TEXT("one is buried"), Buried) || !TestNotNull(TEXT("one lies on the floor"), Lies))
	{
		return false;
	}
	TestEqual(TEXT("**a weapon buried with no throw named is the worn one's**"), Buried->Kept, 1.0f);
	if (!WeaponArtIsPresent())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, NoArtReason());
		return true;
	}
	TestEqual(TEXT("**IN THE AIR**"), ConditionOf(*Shot->PlaceholderBody), 0.0f);
	TestTrue(TEXT("**LODGED IN A BODY**"), Lodged->DrawnWeapon && ConditionOf(*Lodged->DrawnWeapon) == 0.0f);
	TestTrue(TEXT("**BURIED IN ONE**"), Buried->DrawIn(FVector(-500.0, 0.0, 0.0)) && Buried->DrawnWeapon && FMath::IsNearlyEqual(ConditionOf(*Buried->DrawnWeapon), 1.0f, 1.0e-4f));
	TestTrue(TEXT("**LYING ON THE FLOOR**"), Lies->DrawLying(Base, FVector::ZeroVector, Flew) && Lies->DrawnWeapon && ConditionOf(*Lies->DrawnWeapon) == 0.0f);
	return true;
}

CATACLYSM_TEST(FCataclysmWeaponGripArithmeticTest,
	"Cataclysm.WeaponMesh.AGripPointIsPutOnTheHandSocket")
{
	using namespace CataclysmWeaponMeshTest;

	// A MESH HELD BY ITS GRIP AND TURNED: the grip lands on the socket, and the
	// tip, at the mesh's origin, lands 83 cm times the scale along +Z, the way
	// the blade of a mesh held at its origin points.
	const FTransform Corrected =
		UCataclysmWeaponMeshes::GripFrom(GreatswordGrip, FRotator(0.0f, 0.0f, 180.0f), 1.75f);
	TestTrue(TEXT("the grip point lands on the socket"),
		Corrected.TransformPosition(GreatswordGrip).IsNearlyZero(GripTolerance));
	TestTrue(TEXT("and the tip lands 83 x 1.75 cm along +Z from it"),
		Corrected.TransformPosition(FVector::ZeroVector).Equals(FVector(0.0f, 0.0f, 83.0f * 1.75f), GripTolerance));
	TestTrue(TEXT("and the mesh is drawn at its scale"), Corrected.GetScale3D().Equals(FVector(1.75f)));

	// THE CONTROL: the same mesh with no grip is held at its origin, which puts
	// the grip 145 cm out along +Z -- the tip in the hand, as the owner saw.
	const FTransform Uncorrected = UCataclysmWeaponMeshes::GripFrom(FVector::ZeroVector, FRotator::ZeroRotator, 1.75f);
	TestTrue(TEXT("CONTROL: with no grip, the origin is on the socket"),
		Uncorrected.TransformPosition(FVector::ZeroVector).IsNearlyZero(GripTolerance));
	TestFalse(TEXT("CONTROL: and the grip point is not"),
		Uncorrected.TransformPosition(GreatswordGrip).IsNearlyZero(GripTolerance));
	return true;
}

CATACLYSM_TEST(FCataclysmWeaponGripRowsTest,
	"Cataclysm.WeaponMesh.TheShieldsRowHoldsItByItsGripAndOurOwnWeaponsByTheirOrigin")
{
	using namespace CataclysmWeaponMeshTest;

	const UDataTable* Table = UCataclysmWeaponMeshes::LoadTable();
	if (!TestNotNull(TEXT("DT_WeaponMeshes"), Table))
	{
		return false;
	}

	// THE TABLE THE GAME LOADS, not the arithmetic alone: an asset built before
	// the grip columns existed reads every grip as nought and fails here.
	const FTransform Shield = UCataclysmWeaponMeshes::GripFor(Table, FName(OffHandBase), 1.0f);
	TestTrue(TEXT("the Shield's grip lands on the socket"), Shield.TransformPosition(ShieldGrip).IsNearlyZero(GripTolerance));
	TestFalse(TEXT("and it is turned"), Shield.GetRotation().Equals(FQuat::Identity, 0.1f));

	// THE ARM IS BEHIND THE BOARD, for every shield. Until 2026-12-31 our models kept the bought shield's row, whose face looks the other way:
	// the arm went through the board and the inner side looked at the enemy.
	for (const TCHAR* const Each : {TEXT("Weapon_Shield"), TEXT("Weapon_Shield_Tower_Shield"), TEXT("Weapon_Shield_Buckler"), TEXT("Weapon_Shield_Spiked_Shield"),
									TEXT("Weapon_Shield_Kite_Shield")})
	{
		float Scale = 0.0f;
		const UStaticMesh* const Mesh = UCataclysmWeaponMeshes::MeshFor(Table, FName(Each), Scale);
		if (!TestNotNull(FString::Printf(TEXT("%s has its model"), Each), Mesh))
		{
			continue;
		}
		const FTransform Lies = UCataclysmWeaponMeshes::GripFor(Table, FName(Each), Scale);
		TestTrue(FString::Printf(TEXT("**%s: its outer face looks away from the arm**"), Each),
				 FVector::DotProduct(Lies.TransformVectorNoScale(FVector(0.0, -1.0, 0.0)), AwayFromTheArm.GetSafeNormal()) > 0.95);
		// ITS MIDDLE IS OUTSIDE THE HAND, whichever way the model was made.
		TestTrue(FString::Printf(TEXT("**%s: the board is on the outer side of the hand**"), Each),
				 FVector::DotProduct(Lies.TransformPosition(Mesh->GetBoundingBox().GetCenter()), AwayFromTheArm) > 2.0);
	}

	// OUR OWN MODELS ARE MADE AS THE HAND HOLDS THEM, at their size. No scale and no turn of the bought pack's may stay on ours.
	for (const TCHAR* const Own : {TEXT("Weapon_Sword"), TEXT("Weapon_Dagger_Kris"), TEXT("Weapon_Greatsword"), TEXT("Weapon_Greatsword_Zweihander"), TEXT("Weapon_Axe_Reaver"),
								   TEXT("Weapon_Wand"), TEXT("Weapon_Wand_Siphon_Wand")})
	{
		float Scale = 0.0f;
		const UStaticMesh* const Mesh = UCataclysmWeaponMeshes::MeshFor(Table, FName(Own), Scale);
		if (TestNotNull(FString::Printf(TEXT("%s has its model, on every machine"), Own), Mesh))
		{
			TestEqual(FString::Printf(TEXT("**%s is drawn at its own size**"), Own), Scale, 1.0f);
			TestTrue(FString::Printf(TEXT("**%s is held at its origin, unturned**"), Own),
				UCataclysmWeaponMeshes::GripFor(Table, FName(Own), Scale).Equals(FTransform::Identity, 1.e-3f));
			// THE HAND IS ON ITS GRIP AND ITS POINT IS UP.
			const FBox Box = Mesh->GetBoundingBox();
			TestTrue(FString::Printf(TEXT("%s: the hand is on it, and its far end is above"), Own), Box.Min.Z < -4.0 && Box.Max.Z > 4.0 * -Box.Min.Z * 0.8);
		}
	}

	// THE CONTROL: the axe was always held the right way, at its origin, unturned.
	const FTransform Axe = UCataclysmWeaponMeshes::GripFor(Table, TEXT("Weapon_Axe"), 1.0f);
	TestTrue(TEXT("CONTROL: the Axe is held at its origin"),
		Axe.TransformPosition(FVector::ZeroVector).IsNearlyZero(GripTolerance));
	TestTrue(TEXT("CONTROL: and is not turned"), Axe.GetRotation().Equals(FQuat::Identity, 1.e-4f));

	// WHEREVER IT IS SEEN, not in the hand alone: thrown, stuck in a body, standing in the floor. A box that is a shaft, two metres along Z.
	const FBoxSphereBounds Shaft(FVector(0.0, 0.0, 100.0), FVector(3.0, 3.0, 100.0), 100.0);
	const FVector Where(300.0, 200.0, 0.0), Toward(1.0, 0.0, 0.0);
	for (const TCHAR* const Base : {TEXT("Weapon_Spear"), TEXT("Weapon_Axe")})
	{
		const FVector Strikes = UCataclysmWeaponMeshes::StrikingPart(Table, Base, Shaft);
		const FTransform Thrown = UCataclysmWeaponMeshes::ThrownFor(Table, Base, Shaft, 1.0f, /*bSpins=*/false);
		const FTransform Spun = UCataclysmWeaponMeshes::ThrownFor(Table, Base, Shaft, 1.0f, /*bSpins=*/true);
		const FTransform Lodged = UCataclysmWeaponMeshes::LodgedFor(Table, Base, Shaft, 1.0f, Where, Toward);
		const FTransform Stands = UCataclysmWeaponMeshes::StandingInTheFloorFor(Table, Base, Shaft, 1.0f, Where, Toward);
		for (const FTransform* const One : {&Thrown, &Spun, &Lodged, &Stands})
		{
			TestEqual(*FString::Printf(TEXT("**%s: AS LARGE OUT OF THE HAND AS IN IT**"), Base), One->GetScale3D(), FVector::OneVector, 1.e-3f);
		}
		TestTrue(*FString::Printf(TEXT("%s: its leading end is at the shot's middle"), Base), Thrown.TransformPosition(FVector(0.0, 0.0, 200.0)).IsNearlyZero(GripTolerance));
		TestTrue(*FString::Printf(TEXT("%s: one that spins turns about its own middle"), Base), Spun.TransformPosition(Shaft.Origin).IsNearlyZero(GripTolerance));
		TestTrue(*FString::Printf(TEXT("%s: its striking part is in the body"), Base), Lodged.TransformPosition(Strikes).Equals(Where, GripTolerance));
		TestTrue(*FString::Printf(TEXT("%s: and in the floor"), Base), Stands.TransformPosition(Strikes).Equals(Where, GripTolerance));
	}

	// AND A BASE WITH NO ROW IS HELD AT ITS ORIGIN.
	TestTrue(TEXT("a helm, with no row, is held at its origin"),
		UCataclysmWeaponMeshes::GripFor(Table, TEXT("Head_Helm"), 1.0f)
			.TransformPosition(FVector::ZeroVector).IsNearlyZero(GripTolerance));
	return true;
}

CATACLYSM_TEST(FCataclysmWeaponGripInTheHandTest,
	"Cataclysm.WeaponMesh.AnEquippedShieldIsHeldByItsGripAndTheNextWeaponIsNotTurned")
{
	using namespace CataclysmWeaponMeshTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmPlayerCharacter* Player = SpawnPlayer(World);
	if (!TestNotNull(TEXT("a player"), Player))
	{
		return false;
	}
	if (!WeaponArtIsPresent())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, NoArtReason());
		return true;
	}

	ECataclysmGearSlot WentTo = ECataclysmGearSlot::Weapon1;
	if (!TestEqual(TEXT("set-up: the Shield is worn"), Wear(Player, OffHandBase, WentTo), FName(OffHandBase)))
	{
		return false;
	}
	const UStaticMeshComponent* Right = HandNamed(Player, TEXT("RightHandWeapon"));
	if (!TestNotNull(TEXT("the right hand component"), Right))
	{
		return false;
	}
	TestTrue(TEXT("the Shield's grip is on the hand socket"),
		Right->GetRelativeTransform().TransformPosition(ShieldGrip).IsNearlyZero(GripTolerance));

	// THE CONTROL, AND THE HALF THAT WOULD BREAK SILENTLY: the axe drawn next is
	// held at its origin, unturned, so the shield's turn did not stay on the hand.
	if (!TestEqual(TEXT("set-up: the Axe is worn"), Wear(Player, TEXT("Weapon_Axe"), WentTo), FName(TEXT("Weapon_Axe"))))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: the Axe is held at its origin"),
		Right->GetRelativeTransform().GetLocation().IsNearlyZero(GripTolerance));
	TestTrue(TEXT("CONTROL: and the Shield's turn did not stay"),
		Right->GetRelativeTransform().GetRotation().Equals(FQuat::Identity, 1.e-4f));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
