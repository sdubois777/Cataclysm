// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillMovementRows.h"

/**
 * THE MOVEMENTS OF WAR'S GREATSWORD, 2026-12-26: command and sentence. `docs/Skill_Looks.md`, "War", says what each shows.
 */
namespace CataclysmSkillMovementsWarGreatswordFile
{
	using EPart = ECataclysmMovementPart;
	using EGoes = ECataclysmBladeGoes;
	using EHand = ECataclysmMovementHand;

// Clips made by us from key poses, `tools/own_movements_war_greatsword.py`, and two that every long weapon makes when its strike is widened.
#define OURS(Clip) TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_" Clip ".PM_Own_" Clip)

	constexpr FCataclysmSkillMovement Rows[] = {
		// The basic attack: a cut slanting down, and one that rises from the other side.
		{TEXT("War_Greatsword_Basic"), EPart::Start, OURS("Gsword_Slant"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Basic"), EPart::Start, OURS("Gsword_Rise"), EGoes::FromTheLeft, 0.0f, 0.0f, EHand::Both},

		// War Shout: the sword upside down, and its hilt thrust up like a banner pole.
		{TEXT("War_Greatsword_Support"), EPart::Start, OURS("Gsword_Banner"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Executioner's Arc: the blade behind the neck, the hips first, and a level swing after them.
		{TEXT("War_Greatsword_Heavy"), EPart::Start, OURS("Gsword_Neck"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},

		// Warlord's Decree: crouched for its second, the point dragging behind, and round once as it rises. FAR FROM THE USER it is a chain that is yanked.
		{TEXT("War_Greatsword_Ultimate"), EPart::Start, OURS("Gsword_Crouch"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Ultimate"), EPart::Held, OURS("Gsword_Crouched"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Ultimate"), EPart::End, OURS("Gsword_Decree"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Ultimate"), EPart::Otherwise, OURS("Gsword_Yank"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// Leaping Cleave: the edge down before the chest, and into the floor between the boots.
		{TEXT("War_Greatsword_Movement"), EPart::Air, OURS("Gsword_Edge_Down"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Movement"), EPart::End, OURS("Gsword_Splits"), EGoes::NotAcross, 0.1f, 0.0f, EHand::Both},

		// Sundering Throw: hurled underhand from behind the hip, and jerked back over the shoulder when it comes back. WHEN THE HAND IS EMPTY the looks say
		// (`CataclysmWarGreatswordLooks.cpp`): for as long as the sword is in the air, which no clip knows.
		{TEXT("War_Greatsword_Special"), EPart::Start, OURS("Gsword_Hurl"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Special"), EPart::End, OURS("Gsword_Haul"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},

		// WIDENED BY AN ENCHANTMENT OR A NODE, as the other damage types' greatswords.
		{TEXT("War_Greatsword_Basic"), EPart::Wide, OURS("Axe_Level"), EGoes::FromTheRight, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Basic"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
		{TEXT("War_Greatsword_Heavy"), EPart::Round, OURS("Greatsword_Round"), EGoes::NotAcross, 0.0f, 0.0f, EHand::Both},
	};

#undef OURS
}

TConstArrayView<FCataclysmSkillMovement> CataclysmSkillMovementRows::WarGreatsword()
{
	return CataclysmSkillMovementsWarGreatswordFile::Rows;
}
