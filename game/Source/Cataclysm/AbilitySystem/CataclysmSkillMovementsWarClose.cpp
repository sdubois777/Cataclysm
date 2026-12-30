// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/**
 * HOW THE BODY MOVES WITH WAR'S AXE AND FIST, 2026-12-24. The axe hooks and tears, close to the body and out of a crouch; the Fist puts the whole body
 * behind every blow. The clips are `tools/own_movements_war_close.py`'s; the basic attacks and the two widened blows are the ones these weapons share.
 */
namespace CataclysmSkillMovementsWarCloseFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	constexpr FCataclysmSkillMovement Rows[] = {
		// ------------------------------------------------------------------------------------------ THE AXE: it hooks, and tears loose.
		{TEXT("War_Axe_Basic"), EPart::Start, OURS("Hatchet_Chop"), EGoes::NotAcross},
		{TEXT("War_Axe_Basic"), EPart::Start, OURS("Hatchet_Cut"), EGoes::FromTheLeft},

		// Battle Rage: one stamp, and the flat of the axe on the thigh. Its enchantment rips the strip off and chops once.
		{TEXT("War_Axe_Support"), EPart::Start, OURS("Hatchet_Thigh"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Axe_Support"), EPart::Again, OURS("Hatchet_Strips"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Cleaving Blow: hooked in, and the whole body leans back to tear.
		{TEXT("War_Axe_Heavy"), EPart::Start, OURS("Hatchet_Rips"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Skull Splitter: bent back like a bow for as long as it is held, then down. Widened, it comes down slanting.
		{TEXT("War_Axe_Ultimate"), EPart::Start, OURS("Hatchet_Bends"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Axe_Ultimate"), EPart::Held, OURS("Hatchet_Bent"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Axe_Ultimate"), EPart::End, OURS("Hatchet_Splits"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Axe_Ultimate"), EPart::Wide, OURS("Hatchet_Slants"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},

		// Headlong Charge: low, the axe dragged beside the foot, and torn up out of the floor at the end.
		{TEXT("War_Axe_Movement"), EPart::Held, OURS("Hatchet_Drags"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Axe_Movement"), EPart::End, OURS("Hatchet_Hacks"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Thrown Axe: flicked level out of the wrist.
		{TEXT("War_Axe_Special"), EPart::Start, OURS("Hatchet_Flicks"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes, /*bLetsGo=*/true},

		// ------------------------------------------------------------------------------------------ THE FIST: the body is the ram.
		{TEXT("War_Fist_Basic"), EPart::Start, OURS("Fist_Punch"), EGoes::NotAcross},
		{TEXT("War_Fist_Basic"), EPart::Start, OURS("Fist_Hook"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Iron Skin: one deep breath, and both fists on the chest.
		{TEXT("War_Fist_Support"), EPart::Start, OURS("Fist_Breathes"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Haymaker: wound up from far behind, with the back foot.
		{TEXT("War_Fist_Heavy"), EPart::Start, OURS("Fist_Haymaker"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Unchained Fury: arms and chest strain until the chain bursts, and then every blow of the basic attack is a wide, wild swing.
		{TEXT("War_Fist_Ultimate"), EPart::Start, OURS("Fist_Bursts"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Fist_Ultimate"), EPart::ForTheBasic, OURS("Fist_Swings_Right"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Fist_Ultimate"), EPart::ForTheBasic, OURS("Fist_Swings_Left"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},

		// Bull Rush: stamping, shoulder first. Its enchantment rolls it off the wall.
		{TEXT("War_Fist_Movement"), EPart::Held, OURS("Fist_Pounds"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Fist_Movement"), EPart::Again, OURS("Fist_Rolls"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Fist_Movement"), EPart::End, OURS("Fist_Parts"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Bolas: whirled once over the head, and let go.
		{TEXT("War_Fist_Special"), EPart::Start, OURS("Fist_Bolas"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// WIDENED BY AN ENCHANTMENT OR A NODE: the level sweep and the turn on the spot that these weapons share.
		{TEXT("War_Axe_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Axe_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("War_Axe_Heavy"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Axe_Heavy"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("War_Axe_Ultimate"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("War_Fist_Basic"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Fist_Basic"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Fist_Heavy"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Fist_Heavy"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};

#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::WarClose()
{
	return CataclysmSkillMovementsWarCloseFile::Rows;
}
