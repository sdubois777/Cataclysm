// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "CataclysmSoulAnchorCharacter.generated.h"

/**
 * A Soul Anchor: one of the three things at the edge of the Psyker's fight that make it harder to hurt while they
 * stand. "Each has its own health and does not fight back" (`docs/Proposal_Psyker_Boss_Fight.md`). A floor source, so
 * it has no brain and no attack; the Psyker raises it, tethers it and counts it. Issue #3037, slice S4.
 */
UCLASS()
class CATACLYSM_API ACataclysmSoulAnchorCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()
};
