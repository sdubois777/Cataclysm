// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/** HOW THE BODY MOVES WITH WAR'S SPEAR, 2026-12-30: this ground is held. The clips are `tools/own_movements_war_spear.py`'s; the two thrusts and the run are
 *  those of every spear. */
namespace CataclysmSkillMovementsWarSpearFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	constexpr FCataclysmSkillMovement Rows[] = {
		// A thrust at the chest, and a lower one with half a step. Widened, as every long weapon.
		{TEXT("War_Spear_Basic"), EPart::Start, OURS("Spear_Thrust"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Basic"), EPart::Start, OURS("Spear_Low"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Basic"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Basic"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Phalanx Stance: lowered, clamped under the arm, and the user walks on behind the point for as long as it lasts.
		{TEXT("War_Spear_Support"), EPart::Start, OURS("Spear_Brace"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Support"), EPart::Held, OURS("Spear_Behind"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Impaler: stabbed down beside the boot, levered half round, torn free.
		{TEXT("War_Spear_Heavy"), EPart::Start, OURS("Spear_Twist"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Iron Fortress: once round over the head, and down upright. MOVED TO THE USER, its enchantment, the hands heave at the ropes.
		{TEXT("War_Spear_Ultimate"), EPart::Start, OURS("Spear_Fortress"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Ultimate"), EPart::Otherwise, OURS("Gsword_Yank"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Cavalry Charge: run low behind the level spear, and the load thrown down over the knee.
		{TEXT("War_Spear_Movement"), EPart::SetsOff, OURS("Spear_Level"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Movement"), EPart::Held, OURS("Spear_Run"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Spear_Movement"), EPart::End, OURS("Spear_Heave"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Ballista: dropped, its stake driven in with the butt, kicked open.
		{TEXT("War_Spear_Special"), EPart::Start, OURS("Spear_Stake"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};

#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::WarSpear()
{
	return CataclysmSkillMovementsWarSpearFile::Rows;
}
