// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "CataclysmSiegeStandardCharacter.generated.h"

/**
 * A Siege Standard: "a banner 4 m tall" the Warlord plants at each Reforged, 10 m from the centre of his colosseum, which
 * holds 10% of his maximum health. While it stands it adds one salvo to every Volley (`docs/Proposal_War_Cataclysm_Boss.md`,
 * row 6). A floor source, so it has no brain and no attack; the Warlord raises it (`ACataclysmFloorSourceCharacter::
 * RaiseFor`), counts it and draws its line to the stands. Slice L3 of the War boss, 2026-12-12.
 *
 * ITS LOOK: the CastleTown pack's banner pole, `SM_BannerPole_01`, drawn 4 m tall with its foot on the sand, where the
 * pack is (the main checkout only; it is gitignored), and the floor sources' cylinder otherwise. The coordinating
 * session's ruling U6 of 2026-12-12. Its folder is cooked (`game/Config/DefaultGame.ini`), so a packaged game has it.
 */
UCLASS()
class CATACLYSM_API ACataclysmSiegeStandardCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()

public:
	ACataclysmSiegeStandardCharacter();

	virtual void BeginPlay() override;

	/** "A banner 4 m tall". */
	static constexpr float HeightCm = 400.0f;

	/** How wide it is to be struck: a pole and its cloth. A judgement of slice L3. */
	static constexpr float WidthCm = 80.0f;

	/** The banner pole, found by path at run time. */
	static const TCHAR* const BannerMeshPath;

	/** Whether it wears the banner pole, rather than the cylinder. For tests. */
	bool WearsTheBanner() const { return bWearsTheBanner; }

private:
	/** Puts on the banner pole where the pack is. */
	void Dress();

	bool bWearsTheBanner = false;
};
