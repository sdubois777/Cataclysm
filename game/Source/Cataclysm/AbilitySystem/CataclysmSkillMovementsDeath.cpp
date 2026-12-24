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
	};
#undef COUNTESS
#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::Death()
{
	return CataclysmSkillMovementsDeathFile::Rows;
}
