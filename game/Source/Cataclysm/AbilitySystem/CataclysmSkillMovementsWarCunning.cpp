// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/**
 * HOW THE BODY MOVES WITH WAR'S DAGGER AND WHIP, 2026-12-24. The Dagger's hands set things down and the body is gone from where they go off; the Whip's lean
 * against what they have tied. The clips are `tools/own_movements_war_cunning.py`'s; the three quick cuts and the first two cracks are those that all
 * daggers and whips share.
 */
namespace CataclysmSkillMovementsWarCunningFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

#define COUNTESS(Clip) TEXT("/Game/PlayerMovementsFromPacks/PM_Countess_" Clip ".PM_Countess_" Clip)
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	constexpr FCataclysmSkillMovement Rows[] = {
		// ------------------------------------------------------------------------------------------ THE DAGGER.
		{TEXT("War_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_Fast_V1"), EGoes::FromTheRight},
		{TEXT("War_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Fast_InMotion"), EGoes::FromTheLeft},
		{TEXT("War_Dagger_Basic"), EPart::Start, COUNTESS("Primary_Attack_B_Normal"), EGoes::FromTheLeft, 0.0f, 0.6f},
		{TEXT("War_Dagger_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Dagger_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},

		// Smoke Bomb: smashed at the own boots. With the enchantment the user is in the smoke at once, and comes up out of a crouch.
		{TEXT("War_Dagger_Support"), EPart::Start, OURS("Dagger_Smash"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Dagger_Support"), EPart::Otherwise, OURS("Dagger_Slides"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Gut Wire: one peg, a wide lunge, the other peg.
		{TEXT("War_Dagger_Heavy"), EPart::Start, OURS("Dagger_Wire"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Death by a Thousand Cuts: slung out in one spin; then no blow of the basic attack is struck upright.
		{TEXT("War_Dagger_Ultimate"), EPart::Start, OURS("Dagger_Slings"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Dagger_Ultimate"), EPart::ForTheBasic, OURS("Dagger_Ducks"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Dagger_Ultimate"), EPart::ForTheBasic, OURS("Dagger_Leans"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Dagger_Ultimate"), EPart::ForTheBasic, OURS("Dagger_Sidesteps"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Vanishing Trap: nobody is seen on the way, so there is only the arrival.
		{TEXT("War_Dagger_Movement"), EPart::End, OURS("Dagger_Slides"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Proximity Mine: dropped, trodden in, earth over it. Thrown, it is lobbed low.
		{TEXT("War_Dagger_Special"), EPart::Start, OURS("Dagger_Treads"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Dagger_Special"), EPart::Otherwise, OURS("Dagger_Lobs"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// ------------------------------------------------------------------------------------------ THE WHIP.
		{TEXT("War_Whip_Basic"), EPart::Start, OURS("Whip_Over"), EGoes::NotAcross},
		{TEXT("War_Whip_Basic"), EPart::Start, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("War_Whip_Basic"), EPart::Start, OURS("Whip_Level"), EGoes::FromTheLeft},
		{TEXT("War_Whip_Basic"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("War_Whip_Basic"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},

		// Entangle: out through the open hand, and jerked tight with both.
		{TEXT("War_Whip_Support"), EPart::Start, OURS("Whip_Wraps"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Flaying Lash: backhand across the body, and the elbow ripped down to the hip.
		{TEXT("War_Whip_Heavy"), EPart::Start, OURS("Whip_Flays"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Whip_Heavy"), EPart::Wide, OURS("Whip_Side"), EGoes::FromTheRight},
		{TEXT("War_Whip_Heavy"), EPart::Round, OURS("Whip_Round"), EGoes::NotAcross},

		// Whirlwind of Steel: both hands on the handle, step over step, for as long as it runs. EACH BLOW BEGINS A TURN, and the clip goes on for two
		// fifths of one while the next blends in, as `UCataclysmStrikeSkill::Repeat` fits it. Left standing, the handle is rammed into the floor.
		{TEXT("War_Whip_Ultimate"), EPart::Start, OURS("Whip_Storm_Begin"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Whip_Ultimate"), EPart::Again, OURS("Whip_Storm"), EGoes::NotAcross, 0.0f, 0.7f, EHand::Both},
		{TEXT("War_Whip_Ultimate"), EPart::Otherwise, OURS("Whip_Plants"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Whip Swing: hanging far out from the lash, boots first; kicked, and landed wide.
		{TEXT("War_Whip_Movement"), EPart::Air, OURS("Whip_Swings"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Whip_Movement"), EPart::End, OURS("Whip_Lands"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Snare Line: the winch down from the shoulder, the lash round it with one arm.
		{TEXT("War_Whip_Special"), EPart::Start, OURS("Whip_Sets"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};

#undef COUNTESS
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::WarCunning()
{
	return CataclysmSkillMovementsWarCunningFile::Rows;
}
