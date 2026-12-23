// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/**
 * THE MOVEMENTS OF WAR'S SKILLS: a soldier at work, short, planted, no spin for show. `docs/Skill_Looks.md`, "War", says what each shows.
 *
 * NOT HERE YET: Braced Guard, Fortress and Shield Charge, whose clips are made (`PM_Own_Shield_Brace`, `_Behind`, `_Plant`, `_Stand`, `_Run`, `_Heave`)
 * and need a movement held for as long as the skill lasts.
 */
namespace CataclysmSkillMovementsWarFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

// Clips made by us from key poses, `tools/own_movements_war.py`.
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	constexpr FCataclysmSkillMovement Rows[] = {
		// THE SWORD. The basic attack: a cut from the right with half a step, and the cut back.
		{TEXT("War_Sword_Basic"), EPart::Start, OURS("Sword_Right"), EGoes::FromTheRight},
		{TEXT("War_Sword_Basic"), EPart::Start, OURS("Sword_Left"), EGoes::FromTheLeft},

		// Combat Stance: the flat of the blade slapped on the small round shield, then side-on behind both.
		{TEXT("War_Sword_Support"), EPart::Start, OURS("Sword_Stance"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Rending Strike: a long lunge, a boot on the body, and the blade dragged out.
		{TEXT("War_Sword_Heavy"), EPart::Start, OURS("Sword_Rend"), EGoes::NotAcross},

		// Bladestorm: one turn of the body for each of its strikes, at the shoulders and at the knees in turn. HOLDS AND NOT STRIKES, or two swords
		// would take turns and the body would spin one way and then the other.
		{TEXT("War_Sword_Ultimate"), EPart::Start, OURS("Sword_Whirl_Begin"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("War_Sword_Ultimate"), EPart::Again, OURS("Sword_Whirl_Low"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
		{TEXT("War_Sword_Ultimate"), EPart::Again, OURS("Sword_Whirl_High"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Lunge: its thrust. The strides before it (`PM_Own_Sword_Stride`) have no time: this charge arrives in the moment it begins.
		{TEXT("War_Sword_Movement"), EPart::End, OURS("Sword_Thrust"), EGoes::NotAcross, 0.05f},

		// Skirmish: the free hand hurls the short sword, the long one stays low.
		{TEXT("War_Sword_Special"), EPart::Start, OURS("Sword_Hurl"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// WIDENED BY AN ENCHANTMENT OR A NODE: the level sweep and the turn on the spot that the one-handed blades share.
		{TEXT("War_Sword_Basic"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Sword_Basic"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},
		{TEXT("War_Sword_Heavy"), EPart::Wide, OURS("Dagger_Sweep"), EGoes::FromTheRight},
		{TEXT("War_Sword_Heavy"), EPart::Round, OURS("Dagger_Round"), EGoes::NotAcross},

		// THE SHIELD. Shield Bash: a stamping step, and the rim driven up from the knee.
		{TEXT("War_Shield_Heavy"), EPart::Start, OURS("Shield_Rise"), EGoes::NotAcross},

		// Shield Wall: the rim rammed into the floor, a kick to the left and a kick to the right.
		{TEXT("War_Shield_Special"), EPart::Start, OURS("Shield_Wall"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},

		// Blood and Iron, with any weapon: two stamps in marching step, the free fist on the chest.
		{TEXT("War_All_Aura"), EPart::Start, OURS("March_Stamp"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Holds},
	};
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::War()
{
	return CataclysmSkillMovementsWarFile::Rows;
}
