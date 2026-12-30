// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UStaticMeshComponent;

/**
 * THE HAND IS EMPTY WHILE ITS WEAPON FLIES. The owner, 2026-12-30, from play: a thrown weapon stayed in the hand while its copy flew. Until then only
 * the War Greatsword on its chain took the weapon out of the hand (`ACataclysmSwordOnAChain`), and a throwing movement did for as long as its clip ran
 * (`FCataclysmSkillMovement::bLetsGo`), so Carom's axe was back in the hand before it had reached its first enemy and a Greataxe never left it.
 *
 * ONE PLACE DECIDES WHETHER A HAND'S WEAPON IS SEEN, because two things may empty it at once: what flies, and the clip that lets go. The weapon is
 * seen when neither holds. RULED THAT DAY: it is seen again as soon as the next attack or skill begins (several axes may fly at once, and WHAT FLIES
 * GOES ON FLYING), when the last one is caught, when it is called back, at death, when the weapon is changed and on the next floor. With a second
 * weapon in the other hand only the hand that threw is empty.
 *
 * NOTHING HERE IS A RULE OF THE GAME: the weapon strikes as it did. Only what is seen.
 */
struct CATACLYSM_API FCataclysmEmptyHand
{
	/**
	 * Whether this skill throws THE WEAPON IN THE HAND, when its shot is drawn as that weapon (`UCataclysmProjectileSkill::ThrownWeaponBaseFor`). Not
	 * the three whose words and approved look say it is another: Skirmish hurls "a throwing sword" drawn with the free hand, Butcher's Bill empties a
	 * rack of thirty, and the Wraith Knife is a pale knife of no steel (`docs/Skill_Looks.md`).
	 */
	static bool ThrowsItsOwn(FName SkillRow);

	/** The rows `ThrowsItsOwn` says no to. */
	static TConstArrayView<FName> ThrowAnother();

	/** The weapon in this hand is not seen from now, for as long as `Flies` is in the world and has not been told `NoLonger`, or until the hand is filled. */
	static void While(UStaticMeshComponent& Held, const AActor& Flies);

	/** `Flies` is caught, has landed or is gone. The hand it left is full again when nothing else of it flies. Nothing for one that emptied no hand. */
	static void NoLonger(const AActor& Flies);

	/** The clip this body plays has let go of the weapon, or holds it again (`ACataclysmPlayerCharacter::KeepTheHandEmpty`). */
	static void LetGoByTheMovement(UStaticMeshComponent& Held, bool bLetGo);

	/** Every hand of this body is full again, whatever of it flies: the next attack begins, it dies, its weapon is changed, it stands on the next floor. */
	static void Fill(const AActor& User);

	/** Whether this piece keeps the weapon in this hand unseen now. */
	static bool IsEmpty(const UStaticMeshComponent& Held);

	/** How many things in the air keep this hand empty now. For the tests. */
	static int32 InTheAirFrom(const UStaticMeshComponent& Held);
};
