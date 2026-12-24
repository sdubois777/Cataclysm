// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodyRows.h"

/**
 * The player's own imps: ten bodies on one skeleton (`FCataclysmImpBodies`), worn in turn. They are the enemy's own and white with
 * ash, trot upright where those run on all fours, and climb out of the ground: the owner's yes to Summon Imp's look of 2026-12-22,
 * "claws grip its edge, and the imp climbs out". EACH BODY HAS ONE OF THE THREE SWIPES AND ONE OF TWO DEATHS, so that no pack
 * strikes or falls all alike.
 */
#define CATACLYSM_IMP_CLIP(Movement, Arm) \
	TEXT("/Game/Models/Imp/Clips/Imp_" Movement "_Heavy" Arm ".Imp_" Movement "_Heavy" Arm)
#define CATACLYSM_IMP(Number, Arm, Swipe, Death) \
	{ \
		.TypeName = TEXT("Imp"), .Skeletal = TEXT("/Game/Models/Imp/SK_Imp_" Number ".SK_Imp_" Number), \
		.Clips = {.Rises = CATACLYSM_IMP_CLIP("Climb", Arm), \
				  .Waits = CATACLYSM_IMP_CLIP("Wait", Arm), \
				  .Walks = CATACLYSM_IMP_CLIP("Trot", Arm), \
				  .Strikes = CATACLYSM_IMP_CLIP("Swipe_" Swipe, Arm), \
				  .FallsApart = CATACLYSM_IMP_CLIP("Death_" Death, Arm), \
				  .WalkMadeCmPerSecond = TrotCmPerSecond, \
				  .RaisedRisesInSeconds = 0.6f}, \
		.EndSeconds = 1.0f \
	}

namespace CataclysmMinionBodiesDemonicFile
{
	/** The pace the feet keep to the floor at: the Imp's in `game/Data/MinionTypes.csv`. */
	constexpr float TrotCmPerSecond = 440.0f;
}

TConstArrayView<FCataclysmMinionBody> CataclysmMinionBodyRows::Demonic()
{
	using namespace CataclysmMinionBodiesDemonicFile;
	static const FCataclysmMinionBody Rows[] = {
		CATACLYSM_IMP("1", "L", "1", "BurntOut"), CATACLYSM_IMP("2", "R", "2", "Thrown"),
		CATACLYSM_IMP("3", "R", "3", "BurntOut"), CATACLYSM_IMP("4", "L", "2", "Thrown"),
		CATACLYSM_IMP("5", "L", "1", "BurntOut"), CATACLYSM_IMP("6", "R", "3", "Thrown"),
		CATACLYSM_IMP("7", "R", "1", "BurntOut"), CATACLYSM_IMP("8", "L", "2", "Thrown"),
		CATACLYSM_IMP("9", "L", "3", "BurntOut"), CATACLYSM_IMP("10", "R", "1", "Thrown"),
	};
	return Rows;
}

#undef CATACLYSM_IMP
#undef CATACLYSM_IMP_CLIP
