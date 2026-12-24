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

		// THE AXE, in one hand (2026-12-23). Its clips are `Hatchet`, because `Axe` is the greataxe's. The basic attack: a chop from above, and a
		// cut from the other side.
		{TEXT("Demonic_Axe_Basic"), EPart::Start, OURS("Hatchet_Chop"), EGoes::NotAcross},
		{TEXT("Demonic_Axe_Basic"), EPart::Start, OURS("Hatchet_Cut"), EGoes::FromTheLeft},

		// Butcher's Heat: a hard shake of the shoulders, the axe swung once at the wrist.
		{TEXT("Demonic_Axe_Support"), EPart::Start, OURS("Hatchet_Heat"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Carom: thrown from above the shoulder, and caught as it comes back.
		{TEXT("Demonic_Axe_Heavy"), EPart::Start, OURS("Hatchet_Throw"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes, /*bLetsGo=*/true},
		{TEXT("Demonic_Axe_Heavy"), EPart::End, OURS("Hatchet_Catch"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Butcher's Bill: the right and the left throw in turn, once for each axe.
		{TEXT("Demonic_Axe_Ultimate"), EPart::Again, OURS("Hatchet_Right"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Axe_Ultimate"), EPart::Again, OURS("Hatchet_Left"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Emberhaul: dragged by the cord, leaning back against it, and the axe torn out as the feet catch.
		{TEXT("Demonic_Axe_Movement"), EPart::Air, OURS("Hatchet_Haul"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Axe_Movement"), EPart::End, OURS("Hatchet_Haul_End"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Harrower: a low, hard throw with one arm.
		{TEXT("Demonic_Axe_Special"), EPart::Start, OURS("Hatchet_Low"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes, /*bLetsGo=*/true},

		// THE FIST (2026-12-23). The basic attack: a straight punch, and a hook with the other hand.
		{TEXT("Demonic_Fist_Basic"), EPart::Start, OURS("Fist_Punch"), EGoes::NotAcross},
		{TEXT("Demonic_Fist_Basic"), EPart::Start, OURS("Fist_Hook"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Martyr's Ember: both arms crossed before the chest and pressed in.
		{TEXT("Demonic_Fist_Support"), EPart::Start, OURS("Fist_Cross"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Searing Hook: wound up low behind the hip, and the whole body turned into it.
		{TEXT("Demonic_Fist_Heavy"), EPart::Start, OURS("Fist_Sear"), EGoes::FromTheRight},

		// Living Pyre: the arms thrown wide and the head back.
		{TEXT("Demonic_Fist_Ultimate"), EPart::Start, OURS("Fist_Pyre"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Cinder Rush: run bent low with the shoulder first. SENT AHEAD, its skill enchantment: both arms push it away.
		{TEXT("Demonic_Fist_Movement"), EPart::Held, OURS("Fist_Rush"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Fist_Movement"), EPart::Again, OURS("Fist_Shove"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Blood Pyre: hurled underhand with the whole arm.
		{TEXT("Demonic_Fist_Special"), EPart::Start, OURS("Fist_Hurl"), EGoes::NotAcross},

		// AND THESE TWO WEAPONS' STRIKES THAT AN ENCHANTMENT OR A NODE WIDENS.
		{TEXT("Demonic_Axe_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("Demonic_Axe_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("Demonic_Fist_Basic"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("Demonic_Fist_Basic"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Fist_Heavy"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("Demonic_Fist_Heavy"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE GREATSWORD (2026-12-23). The basic attack: a slanting cut down, and a rising one from the other side.
		{TEXT("Demonic_Greatsword_Basic"), EPart::Start, OURS("Greatsword_Slant"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Basic"), EPart::Start, OURS("Greatsword_Rise"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},

		// Unbroken: the feet set wide, and fought from there without moving them.
		{TEXT("Demonic_Greatsword_Basic"), EPart::FromAStance, OURS("Greatsword_Slant_Planted"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Basic"), EPart::FromAStance, OURS("Greatsword_Rise_Planted"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Support"), EPart::Start, OURS("Greatsword_Plant"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Support"), EPart::Held, OURS("Greatsword_Stand"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Support"), EPart::End, OURS("Greatsword_Ease"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Backswing: drawn far back and held there, then let go. Its skill enchantment: a short cut at whoever strikes, and the hold goes on.
		{TEXT("Demonic_Greatsword_Heavy"), EPart::Start, OURS("Greatsword_Draw"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Heavy"), EPart::Held, OURS("Greatsword_Drawn"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Heavy"), EPart::End, OURS("Greatsword_Loose"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Heavy"), EPart::Again, OURS("Greatsword_Answer"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// The Whole Weight: held overhead, and brought down with the whole body.
		{TEXT("Demonic_Greatsword_Ultimate"), EPart::Start, OURS("Greatsword_Raise"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Ultimate"), EPart::Held, OURS("Greatsword_Raised"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Ultimate"), EPart::End, OURS("Greatsword_Fall"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Inexorable: run heavily behind the lowered sword.
		{TEXT("Demonic_Greatsword_Movement"), EPart::Held, OURS("Greatsword_Advance"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Movement"), EPart::End, OURS("Greatsword_Halt"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Buried Fire: driven in with both hands, and torn out upward.
		{TEXT("Demonic_Greatsword_Special"), EPart::Start, OURS("Greatsword_Bury"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Special"), EPart::End, OURS("Greatsword_Free"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE SPEAR (2026-12-23). The basic attack: a thrust at the chest, and a lower one with half a step.
		{TEXT("Demonic_Spear_Basic"), EPart::Start, OURS("Spear_Thrust"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Basic"), EPart::Start, OURS("Spear_Low"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Impale: a long lunge that lets go of the spear.
		{TEXT("Demonic_Spear_Heavy"), EPart::Start, OURS("Spear_Lunge"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both, /*bLetsGo=*/true},

		// Nail Down: run with the spear level, then stab down. Its skill enchantment: over them all, and down spear first.
		{TEXT("Demonic_Spear_Movement"), EPart::SetsOff, OURS("Spear_Level"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Movement"), EPart::Held, OURS("Spear_Run"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Movement"), EPart::Air, OURS("Spear_Vault"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Movement"), EPart::End, OURS("Spear_Nail"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Skewer: a step, and thrown overarm. Held Fast: the spear set on the ground, and a look around. Thicket: driven into the ground.
		{TEXT("Demonic_Spear_Special"), EPart::Start, OURS("Spear_Throw"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both, /*bLetsGo=*/true},
		{TEXT("Demonic_Spear_Support"), EPart::Start, OURS("Spear_Set"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Ultimate"), EPart::Start, OURS("Spear_Drive"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// AND THESE TWO WEAPONS' STRIKES THAT AN ENCHANTMENT OR A NODE WIDENS.
		{TEXT("Demonic_Greatsword_Basic"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Greatsword_Basic"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Basic"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Basic"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Heavy"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Spear_Heavy"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE SWORD (2026-12-23), in one hand. The basic attack: a cut from the right, and one back from the left.
		{TEXT("Demonic_Sword_Basic"), EPart::Start, OURS("Sword_Right"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Basic"), EPart::Start, OURS("Sword_Left"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Strikes},

		// Ashen Edge: the free hand drawn along the blade. Quench: one level cut. Extinction: raised, and its point turned down hard. Touch Off: struck
		// on the ground like a flint.
		{TEXT("Demonic_Sword_Support"), EPart::Start, OURS("Sword_Edge"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Sword_Heavy"), EPart::Start, OURS("Sword_Quench"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Ultimate"), EPart::Start, OURS("Sword_Snuff"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Special"), EPart::Start, OURS("Sword_Flint"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},

		// Flashpoint: down into a low dash, its strides for as long as the way is, and a thrust at the end of it.
		{TEXT("Demonic_Sword_Movement"), EPart::SetsOff, OURS("Sword_Dart"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Movement"), EPart::Held, OURS("Sword_Run"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Movement"), EPart::End, OURS("Sword_Through"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Strikes},

		// AND ITS STRIKES THAT AN ENCHANTMENT OR A NODE WIDENS, as with every weapon held in one hand.
		{TEXT("Demonic_Sword_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Heavy"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Sword_Heavy"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},

		// THE STAFF (2026-12-23). The basic attack: its head pushed forward, and swung up from below.
		{TEXT("Demonic_Staff_Basic"), EPart::Start, OURS("Staff_Push"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Staff_Basic"), EPart::Start, OURS("Staff_Up"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Quarry: pointed at the prey. Compel: thrust forward with both hands. Subjugate: held out while the free hand slowly closes. Vesselstep: its
		// foot struck on the ground where the user comes out. Summon Imp: pulled up as if tearing cloth.
		{TEXT("Demonic_Staff_Support"), EPart::Start, OURS("Staff_Point"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Strikes},
		{TEXT("Demonic_Staff_Heavy"), EPart::Start, OURS("Staff_Compel"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Staff_Ultimate"), EPart::Start, OURS("Staff_Close"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Staff_Movement"), EPart::End, OURS("Staff_Strike"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Staff_Special"), EPart::Start, OURS("Staff_Tear"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE WAND (2026-12-23), flicked from the wrist. The basic attack: outward, and back across the body.
		{TEXT("Demonic_Wand_Basic"), EPart::Start, OURS("Wand_Out"), EGoes::NotAcross},
		{TEXT("Demonic_Wand_Basic"), EPart::Start, OURS("Wand_Back"), EGoes::NotAcross},

		// Hex of Cinders: a quick sign drawn in the air. Malefice: flung from beside the ear. Anathema: both arms lifted, and torn down. Foul Wake:
		// gliding backward, the wand sweeping across in front. Whisper of Madness: lifted to the lips.
		{TEXT("Demonic_Wand_Support"), EPart::Start, OURS("Wand_Sign"), EGoes::NotAcross},
		{TEXT("Demonic_Wand_Heavy"), EPart::Start, OURS("Wand_Fling"), EGoes::NotAcross},
		{TEXT("Demonic_Wand_Ultimate"), EPart::Start, OURS("Wand_Condemn"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Wand_Movement"), EPart::End, OURS("Wand_Slip"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Wand_Special"), EPart::Start, OURS("Wand_Whisper"), EGoes::NotAcross},

		// THE WHIP (2026-12-23). The basic attack: cracked from above the head, and from the side, low.
		{TEXT("Demonic_Whip_Basic"), EPart::Start, OURS("Whip_Over"), EGoes::NotAcross},
		{TEXT("Demonic_Whip_Basic"), EPart::Start, OURS("Whip_Side"), EGoes::FromTheRight},

		// Coil of Embers: swung once round over the head, while the user walks on. Searing Lash: far back, and cracked with the whole body. The
		// Gathering: once round, then a pull with both arms. Tether: cracked twice.
		{TEXT("Demonic_Whip_Support"), EPart::Start, OURS("Whip_Coil"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("Demonic_Whip_Heavy"), EPart::Start, OURS("Whip_Lash"), EGoes::NotAcross},
		{TEXT("Demonic_Whip_Ultimate"), EPart::Start, OURS("Whip_Gather"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Whip_Special"), EPart::Start, OURS("Whip_Twice"), EGoes::NotAcross},

		// Reel: thrown, and pulled after it by the arm. Its skill enchantment: the user stays, and hauls the enemy in with both hands.
		{TEXT("Demonic_Whip_Movement"), EPart::Air, OURS("Whip_Reel"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Demonic_Whip_Movement"), EPart::End, OURS("Whip_Reel_End"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},
		{TEXT("Demonic_Whip_Movement"), EPart::Again, OURS("Whip_Haul"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// AND ITS STRIKES THAT AN ENCHANTMENT OR A NODE WIDENS.
		{TEXT("Demonic_Whip_Basic"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Demonic_Whip_Basic"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},
		{TEXT("Demonic_Whip_Heavy"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Demonic_Whip_Heavy"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},

		// THE AURA, Conflagration, with any weapon: the free hand lifts a flame, while the user walks on.
		{TEXT("Demonic_All_Aura"), EPart::Start, OURS("Aura_Kindle"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};
#undef COUNTESS
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::Demonic()
{
	return CataclysmSkillMovementsDemonicFile::Rows;
}
