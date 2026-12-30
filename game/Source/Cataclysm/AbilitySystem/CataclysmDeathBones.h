// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACataclysmDeathShown;
class ACharacter;
class USkeletalMesh;
class USkeletalMeshComponent;

/**
 * THE BARE SKELETON OF DEATH'S SWORD (`docs/Skill_Looks.md`, "Death": Pale Stride and Danse Macabre; its form accepted on 2026-12-24). It hangs on the player's own
 * skeleton, so it stands in the player's own pose and plays the player's own clips. Each function answers null, and changes nothing, while its files are not here
 * yet: NOBODY IS HIDDEN WITHOUT WHAT TAKES THEIR PLACE. What it makes goes when `Shown` ends.
 */
struct CATACLYSM_API FCataclysmDeathBones
{
	static constexpr const TCHAR* Model = TEXT("/Game/Effects/Meshes/SK_Death_Bare.SK_Death_Bare");
	/** What it does while it leads the user: the first half goes with the cut from the right, the second with the one from the left. */
	static constexpr const TCHAR* LeadsClip = TEXT("/Game/Characters/Mannequins/Anims/Skills/PM_Own_Sword_Partner.PM_Own_Sword_Partner");
	/** The dancer is so much taller than the user. */
	static constexpr float Taller = 1.15f;
	/** How long each of the user's two cuts is, and so where the partner's second half begins. */
	static constexpr float EachCutSeconds = 0.4f;

	/** `Body` is these bones, in its own pose, until `Shown` ends. Its weapon stays in its hand. Null for a body that something else has hidden. */
	static USkeletalMeshComponent* InPlaceOf(ACharacter& Body, USkeletalMesh* Bones, ACataclysmDeathShown& Shown);

	/** The dancer beside `User`, whose free hand it holds, for as long as `Shown` lasts. It goes along from arrival to arrival. */
	static USkeletalMeshComponent* Leads(ACharacter& User, USkeletalMesh* Bones, ACataclysmDeathShown& Shown);

	/** The dancer alone, its feet on the floor at `Feet`: one cut toward `Toward` with a copy of what `User` holds. */
	static USkeletalMeshComponent* DancesAlone(const ACharacter& User, USkeletalMesh* Bones, const FVector& Feet, const FVector& Toward, bool bFromTheLeft, ACataclysmDeathShown& Shown);

	/** Where in its own clip the partner is while the user does this; below nought while the user does neither of the two cuts. */
	static float LeadsAt(const USkeletalMeshComponent& Users);
};
