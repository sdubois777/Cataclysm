// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/** THE MOVEMENTS OF DEATH'S SKILLS: nothing in haste. The body begins slowly and stops dead (`docs/Skill_Looks.md`, "Death"). */
namespace CataclysmSkillMovementsDeathFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

// Clips made from the bought Countess pack (`tools/generate_player_movements.py`), which are not in git, and our own, which are
// (`tools/own_movements.py`, `tools/own_movements_death.py`).
#define COUNTESS(Clip) TEXT("/Game/PlayerMovementsFromPacks/PM_Countess_" Clip ".PM_Countess_" Clip)
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	// DEATH'S OWN ARE DRAWN AS FIGURES OF LINES ONLY (2026-12-23), and to be judged in the game.
	constexpr FCataclysmSkillMovement Rows[] = {
		// THE DAGGER. The basic attack: short, quick cuts, each different from the one before.
		{TEXT("Death_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight},
		{TEXT("Death_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft},
		{TEXT("Death_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Normal"), EGoes::FromTheLeft, 0.0f, 0.6f},

		// Grave Shroud: the linen thrown over one shoulder with the free hand.
		{TEXT("Death_Dagger_Support"), EPart::Start, OURS("Dagger_Shroud"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Gravepoint: the enemy's shoulder gripped, the dagger up under the ribs and turned.
		{TEXT("Death_Dagger_Heavy"), EPart::Start, OURS("Dagger_Under"), EGoes::NotAcross},

		// Reaping Hour: slowly round on one heel, and a dead stop.
		{TEXT("Death_Dagger_Ultimate"), EPart::Start, OURS("Dagger_Clock"), EGoes::NotAcross},

		// Veilstep: IT LEAVES AT ONCE, so nothing is played before; up from under the cloth, which the free arm throws off. A step from enemy to
		// enemy cuts at each.
		{TEXT("Death_Dagger_Movement"), EPart::Again, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight, 0.10f, 0.42f},
		{TEXT("Death_Dagger_Movement"), EPart::Again, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft, 0.07f, 0.37f},
		{TEXT("Death_Dagger_Movement"), EPart::End, OURS("Dagger_Rise"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Wraith Knife: slung out from the opposite shoulder, and the hand drawn back as the knife comes home.
		{TEXT("Death_Dagger_Special"), EPart::Start, OURS("Dagger_Sling"), EGoes::NotAcross},
		{TEXT("Death_Dagger_Special"), EPart::End, OURS("Dagger_Catch"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// A STRIKE THAT AN ENCHANTMENT OR A NODE WIDENS.
		{TEXT("Death_Dagger_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("Death_Dagger_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("Death_Dagger_Heavy"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("Death_Dagger_Heavy"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},

		// PALL OF ENDING, with every weapon: the open free hand lowered slowly, palm down.
		{TEXT("Death_All_Aura"), EPart::Start, OURS("Pall_Lower"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// THE GREATAXE, ALWAYS IN BOTH HANDS. The basic attack: a level swing, and one back with a turn of the hips.
		{TEXT("Death_Greataxe_Basic"), EPart::Start, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greataxe_Basic"), EPart::Start, OURS("Axe_Back"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},

		// Death Rattle: the axe held up and shaken once, hard.
		{TEXT("Death_Greataxe_Support"), EPart::Start, OURS("Axe_Shake"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Grim Swath: mown as with a scythe, the weight going from one leg to the other.
		{TEXT("Death_Greataxe_Heavy"), EPart::Start, OURS("Axe_Mow"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},

		// Exhume: straight down through the enemy, then hauled up hand over hand.
		{TEXT("Death_Greataxe_Ultimate"), EPart::Start, OURS("Axe_Haul"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Open Grave: upright through the air as on a grave's edge, and the axe driven into the floor.
		{TEXT("Death_Greataxe_Movement"), EPart::Air, OURS("Axe_Upright"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greataxe_Movement"), EPart::End, OURS("Axe_Grave"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Shallow Graves: the axe's head knocks on the floor.
		{TEXT("Death_Greataxe_Special"), EPart::Start, OURS("Axe_Knock"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// A STRIKE THAT AN ENCHANTMENT OR A NODE WIDENS to a whole circle. To half of one its own swings go far enough.
		{TEXT("Death_Greataxe_Basic"), EPart::Round, OURS("Axe_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greataxe_Heavy"), EPart::Round, OURS("Axe_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE GREATSWORD. A slanting cut down, and a rising one from the other side.
		{TEXT("Death_Greatsword_Basic"), EPart::Start, OURS("Greatsword_Slant"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greatsword_Basic"), EPart::Start, OURS("Greatsword_Rise"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greatsword_Basic"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greatsword_Basic"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Grave Muster: upright in both hands, one heavy step, and onto the shoulder.
		{TEXT("Death_Greatsword_Support"), EPart::Start, OURS("Greatsword_Muster"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Gravebell: the sword hangs and sways back once, then goes through and carries its user along.
		{TEXT("Death_Greatsword_Heavy"), EPart::Start, OURS("Greatsword_Toll"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greatsword_Heavy"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Barrow Guard: the sword planted, a knee down behind it, up again together with the guards.
		{TEXT("Death_Greatsword_Ultimate"), EPart::Start, OURS("Greatsword_Barrow"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Barrow Leap: the sword trailing low, the knees high; then both heels come down.
		{TEXT("Death_Greatsword_Movement"), EPart::Air, OURS("Greatsword_Knees"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Greatsword_Movement"), EPart::End, OURS("Greatsword_Stamp"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Wailing Host: the point drawn through the floor, and black earth flung toward the place.
		{TEXT("Death_Greatsword_Special"), EPart::Start, OURS("Greatsword_Drag"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE WAND. A flick of the wrist outward, and one back across the body.
		{TEXT("Death_Wand_Basic"), EPart::Start, OURS("Wand_Out"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("Death_Wand_Basic"), EPart::Start, OURS("Wand_Back"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Soul Snare: a small loop is thrown, then drawn tight to the hip.
		{TEXT("Death_Wand_Support"), EPart::Start, OURS("Wand_Snare"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Hungering Soul: the jerking wand held back with both hands, let go, and half a step back.
		{TEXT("Death_Wand_Heavy"), EPart::Start, OURS("Wand_Hunger"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Requiem: the wand on the heart, the head back, then down onto one knee.
		{TEXT("Death_Wand_Ultimate"), EPart::Start, OURS("Wand_Requiem"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Grave Return: out of the shade that stays; and upright out of the grave.
		{TEXT("Death_Wand_Movement"), EPart::Start, OURS("Wand_Step_Out"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("Death_Wand_Movement"), EPart::End, OURS("Wand_Rise"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Restless Spirits: leaning back against the pull; then one shoulder jerks, and the other.
		{TEXT("Death_Wand_Special"), EPart::Start, OURS("Wand_Hold_Back"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("Death_Wand_Special"), EPart::Again, OURS("Wand_Jerk_Right"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("Death_Wand_Special"), EPart::Again, OURS("Wand_Jerk_Left"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// THE STAFF. The basic attack: its head pushed forward, then swung up from below.
		{TEXT("Death_Staff_Basic"), EPart::Start, OURS("Staff_Push"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Staff_Basic"), EPart::Start, OURS("Staff_Up"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Bone Choir: the head bowed over the upright staff; head and both arms go up as they rise.
		{TEXT("Death_Staff_Ultimate"), EPart::Start, OURS("Staff_Choir"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Grasping Dead: the free hand to the floor, and it rips them up.
		{TEXT("Death_Staff_Support"), EPart::Start, OURS("Staff_Grasp"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Marrow Lance: the staff set slanting into the ground, and shoved.
		{TEXT("Death_Staff_Heavy"), EPart::Start, OURS("Staff_Shove"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Wraithwalk: limp, then adrift with hanging feet, there and back; and a stumble.
		{TEXT("Death_Staff_Movement"), EPart::Start, OURS("Staff_Limp"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Staff_Movement"), EPart::Held, OURS("Staff_Drift"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Staff_Movement"), EPart::End, OURS("Staff_Stumble"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Grave Mouth: the staff pushed in like a spade, and levered.
		{TEXT("Death_Staff_Special"), EPart::Start, OURS("Staff_Spade"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE SWORD. A cut from the right, and one back from the left.
		{TEXT("Death_Sword_Basic"), EPart::Start, OURS("Sword_CutRight"), EGoes::FromTheRight},
		{TEXT("Death_Sword_Basic"), EPart::Start, OURS("Sword_CutLeft"), EGoes::FromTheLeft},
		{TEXT("Death_Sword_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("Death_Sword_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},

		// Cold Blood: the bare hand grips the blade, once and hard.
		{TEXT("Death_Sword_Support"), EPart::Start, OURS("Sword_Grip"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Mercy Stroke: measured with the free hand, lifted high, let fall. WHEN A MINION DEALS IT the user only points.
		{TEXT("Death_Sword_Heavy"), EPart::Start, OURS("Sword_Mercy"), EGoes::NotAcross},
		{TEXT("Death_Sword_Heavy"), EPart::ByAnother, OURS("Sword_Points"), EGoes::NotAcross},

		// Danse Macabre: it arrives turning, one way and then the other.
		{TEXT("Death_Sword_Ultimate"), EPart::Again, OURS("Sword_Dance_Right"), EGoes::FromTheRight},
		{TEXT("Death_Sword_Ultimate"), EPart::Again, OURS("Sword_Dance_Left"), EGoes::FromTheLeft},

		// Pale Stride: one long stride, upright, and the cut upward as the foot lands.
		{TEXT("Death_Sword_Movement"), EPart::Air, OURS("Sword_Glide"), EGoes::NotAcross},
		{TEXT("Death_Sword_Movement"), EPart::End, OURS("Sword_Cut_Up"), EGoes::NotAcross},

		// Death Warrant: one line scratched into the floor.
		{TEXT("Death_Sword_Special"), EPart::Start, OURS("Sword_Scratch"), EGoes::NotAcross},

		// THE FIST. A straight punch with the one hand and a short hook with the other.
		{TEXT("Death_Fist_Basic"), EPart::Start, OURS("Fist_Punch"), EGoes::NotAcross},
		{TEXT("Death_Fist_Basic"), EPart::Start, OURS("Fist_Hook"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Fist_Basic"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("Death_Fist_Basic"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Hemlock: the dry stalks are crushed between the hands.
		{TEXT("Death_Fist_Support"), EPart::Start, OURS("Fist_Crush"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Gravetouch: the open hand is laid on the chest, slowly, and pressed once.
		{TEXT("Death_Fist_Heavy"), EPart::Start, OURS("Fist_Lay"), EGoes::NotAcross},
		{TEXT("Death_Fist_Heavy"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("Death_Fist_Heavy"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Quietus: the hand closes the enemy's eyes.
		{TEXT("Death_Fist_Ultimate"), EPart::Start, OURS("Fist_Quiet"), EGoes::NotAcross},

		// Severing Rush: low, both arms out as blades, and braced where it ends.
		{TEXT("Death_Fist_Movement"), EPart::Held, OURS("Fist_Sever"), EGoes::NotAcross},
		{TEXT("Death_Fist_Movement"), EPart::End, OURS("Fist_Sever_End"), EGoes::NotAcross},

		// Nightshade: a vial flicked from the wrist.
		{TEXT("Death_Fist_Special"), EPart::Start, OURS("Fist_Flick"), EGoes::NotAcross},

		// THE WHIP. Three cracks: over the head, from the side, and War's low one back from the left.
		{TEXT("Death_Whip_Basic"), EPart::Start, OURS("Whip_Over"), EGoes::NotAcross},
		{TEXT("Death_Whip_Basic"), EPart::Start, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Death_Whip_Basic"), EPart::Start, OURS("Whip_Level"), EGoes::FromTheLeft},
		{TEXT("Death_Whip_Basic"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Death_Whip_Basic"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},

		// Death Grip: the rope is drawn through the hand and knotted.
		{TEXT("Death_Whip_Support"), EPart::Start, OURS("Whip_Knot"), EGoes::NotAcross},

		// Soul Lash: the arm far back, one long lash, and hauled in with the whole back.
		{TEXT("Death_Whip_Heavy"), EPart::Start, OURS("Whip_Rib"), EGoes::NotAcross},
		{TEXT("Death_Whip_Heavy"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Death_Whip_Heavy"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},

		// Last Toll: once round with the whole body, and drawn shut downward.
		{TEXT("Death_Whip_Ultimate"), EPart::Start, OURS("Whip_Toll"), EGoes::NotAcross},

		// Soul Herd: the whip over the head in the leap, and a crack as it lands.
		{TEXT("Death_Whip_Movement"), EPart::Air, OURS("Whip_Herd"), EGoes::NotAcross},
		{TEXT("Death_Whip_Movement"), EPart::End, OURS("Whip_Herd_End"), EGoes::NotAcross},

		// Gallows Chain: heaved from below, and leaned back into.
		{TEXT("Death_Whip_Special"), EPart::Start, OURS("Whip_Heave"), EGoes::NotAcross},

		// THE SPEAR. A thrust at the chest, and a lower one with half a step. ONE THAT IS WIDENED is swung level.
		{TEXT("Death_Spear_Basic"), EPart::Start, OURS("Spear_Thrust"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Basic"), EPart::Start, OURS("Spear_Low"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Basic"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Basic"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Grim Reach: the shaft slides through both hands and is caught at its end; when it is over the hands close behind the head.
		{TEXT("Death_Spear_Support"), EPart::Start, OURS("Spear_Slide"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Support"), EPart::End, OURS("Spear_Close"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Reaping Arc: a wide step, and mown leaning back. To half a circle its own way goes far enough.
		{TEXT("Death_Spear_Heavy"), EPart::Start, OURS("Spear_Reap"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Heavy"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Pale Rider: up onto it, the ride, and off it running.
		{TEXT("Death_Spear_Ultimate"), EPart::SetsOff, OURS("Spear_Mount"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Ultimate"), EPart::Held, OURS("Spear_Ride"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Ultimate"), EPart::End, OURS("Spear_Dismount"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Pale Vault: sideways over the planted spear, and stabbed down.
		{TEXT("Death_Spear_Movement"), EPart::Air, OURS("Spear_Over"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Death_Spear_Movement"), EPart::End, OURS("Spear_Stab"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Soul Lance: driven off with the palm.
		{TEXT("Death_Spear_Special"), EPart::Start, OURS("Spear_Palm"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both, /*bLetsGo=*/true},

		// THE CROSSBOW. A shot at arm's length, and one from the chest with the other foot forward.
		{TEXT("Death_Crossbow_Basic"), EPart::Start, OURS("Bow_Reach"), EGoes::NotAcross},
		{TEXT("Death_Crossbow_Basic"), EPart::Start, OURS("Bow_Chest"), EGoes::NotAcross},

		// Carrion Crows: one shot straight up.
		{TEXT("Death_Crossbow_Support"), EPart::Start, OURS("Bow_Sky"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Coffin Nail: on one knee, over the forearm.
		{TEXT("Death_Crossbow_Heavy"), EPart::Start, OURS("Bow_Kneel"), EGoes::NotAcross},

		// None Spared: only what is over the hips goes round.
		{TEXT("Death_Crossbow_Ultimate"), EPart::Start, OURS("Bow_Spare"), EGoes::NotAcross},

		// Parting Shot: a twist in the air, and from the hip as it lands.
		{TEXT("Death_Crossbow_Movement"), EPart::Air, OURS("Bow_Twist"), EGoes::NotAcross},
		{TEXT("Death_Crossbow_Movement"), EPart::End, OURS("Bow_Low"), EGoes::NotAcross, 0.1f, 0.0f},

		// Effigy: one high shot, and the head bowed.
		{TEXT("Death_Crossbow_Special"), EPart::Start, OURS("Bow_High"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
	};
#undef COUNTESS
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::Death()
{
	return CataclysmSkillMovementsDeathFile::Rows;
}
