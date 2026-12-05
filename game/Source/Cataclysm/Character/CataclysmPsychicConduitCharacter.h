// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "CataclysmPsychicConduitCharacter.generated.h"

/**
 * A Psychic Conduit: one of the three things that hold the Psyker in the air. "While any conduit stands, it takes 50%
 * less damage", and when the last breaks it falls (`docs/Proposal_Psyker_Boss_Fight.md`, Ascension and The Fall). A
 * floor source, so it has no brain and no attack; the Psyker raises it, tethers it and counts it. Issue #3037, slice
 * S4, pull request P2.
 *
 * ITS OWN CLASS AND NOT A SOUL ANCHOR, so that the Psyker, looking for anchors already standing on a loaded floor,
 * never takes a conduit for one, and so that breaking an anchor never brings it down.
 */
UCLASS()
class CATACLYSM_API ACataclysmPsychicConduitCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()
};
