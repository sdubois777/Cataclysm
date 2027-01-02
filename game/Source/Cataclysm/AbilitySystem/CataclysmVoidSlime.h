// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"

class ACharacter;
class USkeletalMeshComponent;

/** Black slime over the user's own body at one moment of a skill. */
struct FCataclysmVoidSlimeRow
{
	const TCHAR* SkillRow;
	ECataclysmVisualMoment Moment;
	/** How far from the wrist it comes, in cm: on the hand that strikes and on the other. Nought is not at all. */
	float StrikingCm;
	float OtherCm;
	/** How long it lies there, or nought for one that ends with the forms of the same moment (`CataclysmSkillVisualsVoid.cpp`). */
	float Seconds;
};

/**
 * THE HORROR ON THE PLAYER'S OWN BODY IS ONLY ON THE HANDS, AND ONLY WHILE A SKILL RUNS (the owner, 2026-12-23): black slime that comes out of the
 * wrists, over hands and forearms, and over the whole body only for the moment of Pounce and of Under Its Skin. A second material on the body
 * (`UCataclysmBodyLayers`, `M_Void_Slime` of `tools/generate_void_forms.py`); nothing of it runs each frame.
 */
struct CATACLYSM_API FCataclysmVoidSlime
{
	static const TCHAR* const Material;
	static TConstArrayView<FCataclysmVoidSlimeRow> Rows();
	static const FCataclysmVoidSlimeRow* RowOf(FName SkillRow, ECataclysmVisualMoment Moment);

	/** What this skill shows at this moment, for its own time or until `Uncover`. `bLeft` when the left hand strikes. Answers whether anything lies on
	 *  the body now. NOTHING FOR A TRAP, A GADGET OR A BODY WITHOUT HANDS. */
	static bool Cover(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, bool bLeft);
	/** OVER THE WHOLE OF ANY BODY, hands or not, and at once, until it is taken off (`UCataclysmBodyLayers::TakeOff`) or `Uncover` lets it draw back. `Why` is its name. */
	static bool CoverAll(USkeletalMeshComponent& Body, FName Why);
	/** What this skill laid on draws back into the wrists. */
	static void Uncover(const AActor& User, FName SkillRow);

	/** How long it takes to draw back. ITS MATERIAL HOLDS THE SAME NUMBER. */
	static constexpr float GoesSeconds = 0.3f;
};
