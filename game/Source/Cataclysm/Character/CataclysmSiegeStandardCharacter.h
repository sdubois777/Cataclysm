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
 * ITS LOOK: the CastleTown pack's flag pole, `SM_FlagPole` (68 x 68 x 428 cm, standing), drawn 4 m tall with its foot on
 * the sand, where the pack is (the main checkout only; it is gitignored), and the floor sources' cylinder otherwise. Its
 * folder is cooked (`game/Config/DefaultGame.ini`), so a packaged game has it.
 *
 * NOT `SM_BannerPole_01`, which ruling U6 of 2026-12-12 chose: that mesh is a bar 80 x 5 x 5 cm lying on its side, and
 * scaled to 4 m tall it was drawn 64 m long across the arena in the owner's play of 2026-12-12 ("two huge arena long
 * things ... you can walk through them"). The coordinator ruled the flag pole the same day, and that a mesh whose
 * height is not its longest side is refused and the cylinder kept (`IsUpright`).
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

	/** The flag pole, found by path at run time. */
	static const TCHAR* const BannerMeshPath;

	/** Whether a mesh of these bounds stands: its height is at least its length and its width. One lying on its side
	 * would be drawn many times wider than 4 m once scaled to 4 m tall, so it is refused. */
	static bool IsUpright(const FBox& MadeBounds);

	/** How wide a mesh of these bounds is drawn, in cm, once scaled to `HeightCm` tall: its longer side across. */
	static float DrawnWidthCm(const FBox& MadeBounds);

	/** Whether it wears the flag pole, rather than the cylinder. For tests. */
	bool WearsTheBanner() const { return bWearsTheBanner; }

private:
	/** Puts on the flag pole where the pack is and it stands. */
	void Dress();

	bool bWearsTheBanner = false;
};
