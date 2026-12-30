// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmMinionBodyRows.h"

/**
 * Death's four servants, and the faces of Wailing Host. The servants' clips come from `tools/own_bodies_death.py`, and `tools/tests/test_own_bodies_death.py` holds these rows
 * to it: the heights, the lengths, the pace of the feet and the place of the Mage's mouth. ONE WHOSE MESH IS NOT IN THE CONTENT YET keeps the
 * plain cone until the file is there.
 */
#define CATACLYSM_SERVANT(Name) TEXT("/Game/Models/DeathServants/SK_" Name ".SK_" Name)
#define CATACLYSM_SERVANT_CLIP(Name) TEXT("/Game/Models/DeathServants/Clips/AS_" Name ".AS_" Name)

namespace CataclysmMinionBodiesDeathFile
{
	/** The height of the figure the meshes and the clips were made on. */
	constexpr float MadeCm = 180.0f;
	/** The pace the feet keep to the floor at: that of all four in `game/Data/MinionTypes.csv`. */
	constexpr float FeetCmPerSecond = 440.0f;

	/**
	 * A STARVED FACE AS LARGE AS A CHEST with grave linen behind it, a pale thing of the ground like the ones that Death's Wand lets fly: it tears up out of
	 * the floor and hangs at the height of a chest. Its mesh and its material come from `tools/generate_death_signs.py`.
	 */
	const FCataclysmBodyPart ShadeParts[] = {
		{.Mesh = TEXT("/Game/Effects/Meshes/SM_Death_Shade.SM_Death_Shade"),
		 .OpenAt = FVector(0.0f, 0.0f, 130.0f),
		 .ClosedMoved = FVector(0.0f, 0.0f, -190.0f),
		 .Starts = 0.0f,
		 .Lasts = 0.4f,
		 .Job = ECataclysmBodyPartJob::Head},
	};
}

TConstArrayView<FCataclysmMinionBody> CataclysmMinionBodyRows::Death()
{
	using namespace CataclysmMinionBodiesDeathFile;
	static const FCataclysmMinionBody Rows[] = {
		{.TypeName = TEXT("BarrowGuard"),
		 .Skeletal = CATACLYSM_SERVANT("BarrowGuard"),
		 .Clips = {.Rises = CATACLYSM_SERVANT_CLIP("BarrowGuard_Rises"),
				   .Waits = CATACLYSM_SERVANT_CLIP("BarrowGuard_Waits"),
				   .Walks = CATACLYSM_SERVANT_CLIP("BarrowGuard_Runs"),
				   .Strikes = CATACLYSM_SERVANT_CLIP("BarrowGuard_Strikes"),
				   .FallsApart = CATACLYSM_SERVANT_CLIP("BarrowGuard_FallsApart"),
				   .Flinches = CATACLYSM_SERVANT_CLIP("BarrowGuard_Flinches"),
				   .WalkMadeCmPerSecond = FeetCmPerSecond},
		 .SkeletalSize = 205.0f / MadeCm,
		 .EndSeconds = 2.0f},
		// A RULE'S HUSKS ARE UP SOONER than those of Shallow Graves, which rise as long as the clip lasts.
		{.TypeName = TEXT("Husk"),
		 .Skeletal = CATACLYSM_SERVANT("Husk"),
		 .Clips = {.Rises = CATACLYSM_SERVANT_CLIP("Husk_Rises"),
				   .Waits = CATACLYSM_SERVANT_CLIP("Husk_Waits"),
				   .Walks = CATACLYSM_SERVANT_CLIP("Husk_Lurches"),
				   .Strikes = CATACLYSM_SERVANT_CLIP("Husk_Strikes"),
				   .FallsApart = CATACLYSM_SERVANT_CLIP("Husk_FallsApart"),
				   .Flinches = CATACLYSM_SERVANT_CLIP("Husk_Flinches"),
				   .WalkMadeCmPerSecond = FeetCmPerSecond,
				   .RaisedRisesInSeconds = 0.6f},
		 .SkeletalSize = 165.0f / MadeCm,
		 .EndSeconds = 2.0f},
		// THE CROSSBOW'S EFFIGY: a dried corpse as the Husk is, which stands with its arms open and goes nowhere.
		{.TypeName = TEXT("Effigy"),
		 .Skeletal = CATACLYSM_SERVANT("Husk"),
		 .Clips = {.Rises = CATACLYSM_SERVANT_CLIP("Husk_Rises"),
				   .Waits = CATACLYSM_SERVANT_CLIP("Husk_Offers"),
				   .Strikes = CATACLYSM_SERVANT_CLIP("Husk_Shoots"),
				   .FallsApart = CATACLYSM_SERVANT_CLIP("Husk_FallsApart"),
				   .Flinches = CATACLYSM_SERVANT_CLIP("Husk_Flinches"),
				   .RaisedRisesInSeconds = 0.6f},
		 .SkeletalSize = 165.0f / MadeCm,
		 .EndSeconds = 2.0f},
		{.TypeName = TEXT("BoneReaper"),
		 .Skeletal = CATACLYSM_SERVANT("BoneReaper"),
		 .Clips = {.Rises = CATACLYSM_SERVANT_CLIP("BoneReaper_Rises"),
				   .Waits = CATACLYSM_SERVANT_CLIP("BoneReaper_Waits"),
				   .Walks = CATACLYSM_SERVANT_CLIP("BoneReaper_Strides"),
				   .Strikes = CATACLYSM_SERVANT_CLIP("BoneReaper_Strikes"),
				   .FallsApart = CATACLYSM_SERVANT_CLIP("BoneReaper_FallsApart"),
				   .Flinches = CATACLYSM_SERVANT_CLIP("BoneReaper_Flinches"),
				   .WalkMadeCmPerSecond = FeetCmPerSecond},
		 .SkeletalSize = 290.0f / MadeCm,
		 .EndSeconds = 2.3f},
		{.TypeName = TEXT("SkeletalMage"),
		 .Skeletal = CATACLYSM_SERVANT("SkeletalMage"),
		 .Clips = {.Rises = CATACLYSM_SERVANT_CLIP("SkeletalMage_Rises"),
				   .Waits = CATACLYSM_SERVANT_CLIP("SkeletalMage_Waits"),
				   .Walks = CATACLYSM_SERVANT_CLIP("SkeletalMage_Walks"),
				   .Strikes = CATACLYSM_SERVANT_CLIP("SkeletalMage_Throws"),
				   .FallsApart = CATACLYSM_SERVANT_CLIP("SkeletalMage_FallsApart"),
				   .Flinches = CATACLYSM_SERVANT_CLIP("SkeletalMage_Flinches"),
				   .WalkMadeCmPerSecond = FeetCmPerSecond},
		 .SkeletalSize = 185.0f / MadeCm,
		 // HIS OPEN MOUTH as the staff comes down (`docs/Skill_Looks.md`, Bone Choir).
		 .ThrowsFrom = FVector(48.0f, 4.0f, 139.0f),
		 .EndSeconds = 2.0f},
		// IT SCREAMS INTO THE ENEMY'S FACE: at a strike it goes forward, which is backward by less than nothing.
		{.TypeName = TEXT("Shade"), .Parts = ShadeParts, .RocksBackCm = -55.0f, .RocksForSeconds = 0.5f},
	};
	return Rows;
}

#undef CATACLYSM_SERVANT
#undef CATACLYSM_SERVANT_CLIP
