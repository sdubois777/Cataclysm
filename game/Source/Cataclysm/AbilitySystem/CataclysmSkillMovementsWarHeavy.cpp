// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/**
 * THE MOVEMENTS OF WAR'S WARHAMMER AND GREATAXE, 2026-12-23: the weight is seen before the blow is. `docs/Skill_Looks.md`, "War", says what each shows.
 */
namespace CataclysmSkillMovementsWarHeavyFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

// Clips made by us from key poses, `tools/own_movements_war_heavy.py`, and four of `tools/own_movements.py` that any such weapon makes.
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	constexpr FCataclysmSkillMovement Rows[] = {
		// THE WARHAMMER. The basic attack: the weight falls from the right shoulder, and a short knock up from beside the left knee.
		{TEXT("War_Warhammer_Basic"), EPart::Start, OURS("Hammer_Knock"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Warhammer_Basic"), EPart::Start, OURS("Hammer_Lift"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Earthquake: a full circle past the hip and over the head, down into a squat.
		{TEXT("War_Warhammer_Heavy"), EPart::Start, OURS("Hammer_Circle"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Shockwave Leap: upright through the air, and the head driven straight down before the toes. WITH ITS ENCHANTMENT a low run with the head in the floor.
		{TEXT("War_Warhammer_Movement"), EPart::Air, OURS("Hammer_Upright"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Warhammer_Movement"), EPart::Ploughs, OURS("Hammer_Ploughs"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Warhammer_Movement"), EPart::End, OURS("Hammer_Drives"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Catapult Stone: pried loose with the shaft, and struck away with a full swing.
		{TEXT("War_Warhammer_Special"), EPart::Start, OURS("Hammer_Pries"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},

		// Warcry: the hammer planted, a boot on its head, the free arm thrown wide.
		{TEXT("War_Warhammer_Support"), EPart::Start, OURS("Hammer_Planted"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Worldbreaker: heaved up inch by inch, held up there with shaking knees, and all of it down at once. The last begins 0.15 s before the blow.
		{TEXT("War_Warhammer_Ultimate"), EPart::Start, OURS("Hammer_Heaves"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Warhammer_Ultimate"), EPart::Held, OURS("Hammer_Strains"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Warhammer_Ultimate"), EPart::End, OURS("Hammer_Falls"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE GREATAXE. The basic attack: a level swing with both hands, and the swing back.
		{TEXT("War_Greataxe_Basic"), EPart::Start, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Basic"), EPart::Start, OURS("Axe_Back"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},

		// Sundering Arc: the back turned to the enemy, unwound from the heels, and stopped at the hip.
		{TEXT("War_Greataxe_Heavy"), EPart::Start, OURS("Axe_Unwinds"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},

		// Savage Leap: off one foot with the axe far behind, and a chop past the hip in a deep crouch.
		{TEXT("War_Greataxe_Movement"), EPart::Air, OURS("Axe_Trails"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Movement"), EPart::End, OURS("Axe_Chops"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Spinning Axe: one running step and thrown from over the head; the catch swings the body half round.
		{TEXT("War_Greataxe_Special"), EPart::Start, OURS("Axe_Hurl"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Special"), EPart::End, OURS("Axe_Catches"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Blood Frenzy: the axe points from one enemy to the next, and is then gripped low.
		{TEXT("War_Greataxe_Support"), EPart::Start, OURS("Axe_Counts"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Annihilator: leaning back against the axe's pull, one stamp each turn, and the last blow straight down.
		{TEXT("War_Greataxe_Ultimate"), EPart::Start, OURS("Axe_Pull_Begin"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Ultimate"), EPart::Again, OURS("Axe_Pull"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Ultimate"), EPart::End, OURS("Axe_Drops"), EGoes::NotAcross, 0.05f, 0.0f, EHand::Both},

		// WIDENED BY AN ENCHANTMENT OR A NODE: the level sweep and the turn on the spot that these weapons share. Earthquake goes all round already.
		{TEXT("War_Warhammer_Basic"), EPart::Wide, OURS("Hammer_Sweep"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Warhammer_Basic"), EPart::Round, OURS("Hammer_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Basic"), EPart::Round, OURS("Axe_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greataxe_Heavy"), EPart::Round, OURS("Axe_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};

#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::WarHeavy()
{
	return CataclysmSkillMovementsWarHeavyFile::Rows;
}
