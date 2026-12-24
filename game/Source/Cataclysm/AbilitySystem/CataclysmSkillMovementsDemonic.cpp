// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/** THE MOVEMENTS OF THE DEMONIC SKILLS. Each damage type has a file of its own, so that two people never change the same lines. */
namespace CataclysmSkillMovementsDemonicFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

// Clips made from a hero pack by `tools/generate_player_movements.py`; `tools/player_movements.json` says what each shows.
#define COUNTESS(Clip) TEXT("/Game/PlayerMovementsFromPacks/PM_Countess_" Clip ".PM_Countess_" Clip)

// Clips made by us from key poses, `tools/own_movements.py`. In git.
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	// THE SECONDS ARE READ OFF THE CLIPS AS FIGURES OF LINES (`tools/draw_player_movements.py`, 2026-12-22), and are to be
	// judged in the game.
	constexpr FCataclysmSkillMovement Rows[] = {
		// THE BASIC ATTACK: three short right-handed cuts in turn, so that a held attack does not repeat itself. Each is
		// fitted to the time between two swings.
		{TEXT("Demonic_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight},
		{TEXT("Demonic_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft},
		{TEXT("Demonic_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Normal"), EGoes::FromTheLeft, 0.0f, 0.6f},

		// Emberpierce: the dagger drawn back to the hip and driven forward, the foot stepping after it.
		{TEXT("Demonic_Dagger_Heavy"), EPart::Start, OURS("Dagger_Stab"), EGoes::NotAcross},

		// Slipstream: a short gesture above the hips, the dagger turned over before the chest. The attacks after it are the
		// movement of the eight seconds.
		{TEXT("Demonic_Dagger_Support"), EPart::Start, OURS("Dagger_Turn"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Everywhere at Once: her right-handed cuts in turn, each from just before it strikes, because the blow lands as the
		// user arrives. At the end the user turns once and comes down on one knee.
		{TEXT("Demonic_Dagger_Ultimate"), EPart::Again, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight, 0.10f, 0.42f},
		{TEXT("Demonic_Dagger_Ultimate"), EPart::Again, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft, 0.07f, 0.37f},
		{TEXT("Demonic_Dagger_Ultimate"), EPart::Again, COUNTESS("Primary_Attack_B_Normal"), EGoes::FromTheLeft, 0.08f, 0.45f},
		{TEXT("Demonic_Dagger_Ultimate"), EPart::End, COUNTESS("Ability_RMB"), EGoes::NotAcross, 0.10f, 0.0f, EHand::Both},

		// Ashwalk: comes out of the ash on one knee and stands up.
		{TEXT("Demonic_Dagger_Movement"), EPart::End, COUNTESS("Ability_Q"), EGoes::NotAcross, 0.10f, 0.0f, EHand::Both},

		// Echo: both arms back and down, leaving the image, before the clip's own push forward. Back at it, on one knee.
		{TEXT("Demonic_Dagger_Special"), EPart::Start, COUNTESS("Ability_E"), EGoes::NotAcross, 0.0f, 0.45f, EHand::Both},
		{TEXT("Demonic_Dagger_Special"), EPart::End, COUNTESS("Ability_Q"), EGoes::NotAcross, 0.10f, 0.0f, EHand::Both},

		// SETTING A TRAP OR A GADGET DOWN, with any weapon.
		{TEXT("Device"), EPart::End, OURS("Set_Down"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// THE WARHAMMER, both hands on its shaft in every one (2026-12-23). The basic attack: a heavy swing down from the right
		// shoulder, and a short one back up from the left hip.
		{TEXT("Demonic_Warhammer_Basic"), EPart::Start, OURS("Hammer_Down"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Warhammer_Basic"), EPart::Start, OURS("Hammer_Up"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Groundbreaker: one foot stamped down as the hammer goes up. The blows after it are the movement of the ten seconds.
		{TEXT("Demonic_Warhammer_Support"), EPart::Start, OURS("Hammer_Stamp"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Molten Crush: overhead and down, a long step into it.
		{TEXT("Demonic_Warhammer_Heavy"), EPart::Start, OURS("Hammer_Crush"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Break the World: up onto the toes, still for a moment, and the whole body falls into one blow.
		{TEXT("Demonic_Warhammer_Ultimate"), EPart::Start, OURS("Hammer_World"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Crater: through the air with the hammer over the head, down as the leap ends, and it stays in the ground for a moment.
		// THE LANDING'S CLIP BEGINS AT ITS STRIKE, because the leap ends with the hammer down.
		{TEXT("Demonic_Warhammer_Movement"), EPart::Air, OURS("Hammer_Leap"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Warhammer_Movement"), EPart::End, OURS("Hammer_Land"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Upthrust: down onto one knee, the hammer slammed onto the floor before it.
		{TEXT("Demonic_Warhammer_Special"), EPart::Start, OURS("Hammer_Kneel"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE GREATAXE (2026-12-23). The basic attack: a level swing from the right, and the swing back.
		{TEXT("Demonic_Greataxe_Basic"), EPart::Start, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greataxe_Basic"), EPart::Start, OURS("Axe_Back"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},

		// Burning Wrath: the axe beaten against the chest, and a roar.
		{TEXT("Demonic_Greataxe_Support"), EPart::Start, OURS("Axe_Roar"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Molten Cleave: one great level swing, wound up far behind the hip.
		{TEXT("Demonic_Greataxe_Heavy"), EPart::Start, OURS("Axe_Cleave"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},

		// Pyroclasm: round and round with the axe held out, one turn for each of its blows, and the last comes down from above.
		{TEXT("Demonic_Greataxe_Ultimate"), EPart::Start, OURS("Axe_Spin_Begin"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greataxe_Ultimate"), EPart::Again, OURS("Axe_Spin"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greataxe_Ultimate"), EPart::End, OURS("Axe_Spin_End"), EGoes::NotAcross, 0.05f, 0.0f, EHand::Both},

		// Infernal Plunge: the axe over the head in the air, buried in the ground as the leap ends, and torn out again.
		{TEXT("Demonic_Greataxe_Movement"), EPart::Air, OURS("Axe_Leap"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greataxe_Movement"), EPart::End, OURS("Axe_Bury"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// A STRIKE THAT AN ENCHANTMENT OR A NODE WIDENS (2026-12-23): to half a circle a level sweep, to a whole one once round on the spot. The
		// axe's own sweeps are half a circle already.
		{TEXT("Demonic_Dagger_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("Demonic_Dagger_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("Demonic_Dagger_Heavy"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("Demonic_Dagger_Heavy"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("Demonic_Warhammer_Basic"), EPart::Wide, OURS("Hammer_Sweep"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Warhammer_Basic"), EPart::Round, OURS("Hammer_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Warhammer_Heavy"), EPart::Wide, OURS("Hammer_Sweep"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Warhammer_Heavy"), EPart::Round, OURS("Hammer_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greataxe_Basic"), EPart::Round, OURS("Axe_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greataxe_Heavy"), EPart::Round, OURS("Axe_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Emberhurl: once round, and thrown with both hands.
		{TEXT("Demonic_Greataxe_Special"), EPart::Start, OURS("Axe_Throw"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};
#undef COUNTESS
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::Demonic()
{
	return CataclysmSkillMovementsDemonicFile::Rows;
}
