// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/** THE MOVEMENTS OF THE VOID'S SKILLS: the user commands something larger, so the hands beckon, open, close and are dragged along. */
namespace CataclysmSkillMovementsVoidFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

// Clips made by us from key poses, `tools/own_movements_void.py`. In git.
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	// DRAWN AS FIGURES OF LINES ONLY (2026-12-23), and to be judged in the game.
	constexpr FCataclysmSkillMovement Rows[] = {
		// THE FIST. The basic attack: a straight punch, and a hook with the other hand. THE HOOK STAYS AS IT WAS MADE, so that one fist and then
		// the other strikes whichever hand holds the weapon; and it says nothing of its way, which is read off the right hand.
		{TEXT("Void_Fist_Basic"), EPart::Start, OURS("Fist_Punch"), EGoes::NotAcross},
		{TEXT("Void_Fist_Basic"), EPart::Start, OURS("Fist_Hook"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Appetite: both hands together before the chest and opened outward, palms ahead.
		{TEXT("Void_Fist_Support"), EPart::Start, OURS("Fist_Spread"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Beckon: an open hand far out, held while the arm has hold, then the elbow torn back.
		{TEXT("Void_Fist_Heavy"), EPart::Start, OURS("Fist_Pull"), EGoes::NotAcross},

		// Swallow: both hands apart like jaws, and clapped shut with a step into it.
		{TEXT("Void_Fist_Ultimate"), EPart::Start, OURS("Fist_Jaws"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Pounce: gathered up, both hands ahead, and down on all fours. THE LANDING'S CLIP BEGINS AT ITS STRIKE.
		{TEXT("Void_Fist_Movement"), EPart::Air, OURS("Fist_Leap"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Fist_Movement"), EPart::End, OURS("Fist_Land"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Rip Away: the fingers hooked in and torn out sideways.
		{TEXT("Void_Fist_Special"), EPart::Start, OURS("Fist_Tear"), EGoes::NotAcross},

		// THE WHIP. The basic attack: over the head, and from the right at the height of the knees.
		{TEXT("Void_Whip_Basic"), EPart::Start, OURS("Whip_Over"), EGoes::NotAcross},
		{TEXT("Void_Whip_Basic"), EPart::Start, OURS("Whip_Side"), EGoes::FromTheRight},

		// Grasping Dark: the lash is let down, and the empty hand lifts the arms out of the floor.
		{TEXT("Void_Whip_Support"), EPart::Start, OURS("Whip_Sink"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Crack Together: a wide swing, and one short jerk of the handle as it lands.
		{TEXT("Void_Whip_Heavy"), EPart::Start, OURS("Whip_Jerk"), EGoes::NotAcross},

		// Many Arms: both hands thrown up, and at each lash one beats down while the other is swept up. No turn of the body.
		{TEXT("Void_Whip_Ultimate"), EPart::Start, OURS("Whip_Rise"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Whip_Ultimate"), EPart::Again, OURS("Whip_Beat_Right"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Whip_Ultimate"), EPart::Again, OURS("Whip_Beat_Left"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Dragged Under: nothing as it leaves, because it leaves at once; set down with the arms still up.
		{TEXT("Void_Whip_Movement"), EPart::End, OURS("Whip_Arrive"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Snatch: the lash driven into the floor, and the fist closed over it.
		{TEXT("Void_Whip_Special"), EPart::Start, OURS("Whip_Strike"), EGoes::NotAcross},

		// A STRIKE THAT AN ENCHANTMENT OR A NODE WIDENS: a level sweep for half a circle, once round on the spot for a whole one.
		{TEXT("Void_Fist_Basic"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("Void_Fist_Basic"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Fist_Heavy"), EPart::Wide, OURS("Fist_Sweep"), EGoes::FromTheRight},
		{TEXT("Void_Fist_Heavy"), EPart::Round, OURS("Fist_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Whip_Basic"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Void_Whip_Basic"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},
		{TEXT("Void_Whip_Heavy"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("Void_Whip_Heavy"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},

		// THE STAFF. The basic attack in turn: its head pushed forward, and swung up from below.
		{TEXT("Void_Staff_Basic"), EPart::Start, OURS("Staff_Push"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Staff_Basic"), EPart::Start, OURS("Staff_Up"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		// Gravity Well: the staff points down and stirs once. Crush: staff and free hand are pressed together. No Way Out: both arms wide, then clapped together.
		{TEXT("Void_Staff_Support"), EPart::Start, OURS("Staff_Stir"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Staff_Heavy"), EPart::Start, OURS("Staff_Press"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Staff_Ultimate"), EPart::Start, OURS("Staff_Clap"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		// Fold Space: one long step, seen where it ends.
		{TEXT("Void_Staff_Movement"), EPart::End, OURS("Staff_Step"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		// Shard Rain: the staff held upright, and the free hand sends each piece of glass off.
		{TEXT("Void_Staff_Special"), EPart::Start, OURS("Staff_Rain"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Staff_Special"), EPart::Again, OURS("Staff_Send_Over"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("Void_Staff_Special"), EPart::Again, OURS("Staff_Send_Out"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// THE AURA, with any weapon. Feeding Dark: the empty hand is held out and pressed toward the floor.
		{TEXT("Void_All_Aura"), EPart::Start, OURS("Hand_Down"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
	};
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::Void()
{
	return CataclysmSkillMovementsVoidFile::Rows;
}
