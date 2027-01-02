// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmVoidForm.h"

/** What a look of the Void is made from: who, where, and the body it is on. */
struct FCataclysmVoidScene
{
	const AActor& User;
	const UWorld& World;
	const FCataclysmVisualPlace& Place;
	/** What one that lasts hangs on; null for one at a place and for one that is shown once. */
	USceneComponent* On = nullptr;
};

/** Forms that move with one thing, or with none. A look with one in each hand has two of these. */
struct FCataclysmVoidPart
{
	TArray<FCataclysmVoidFormAsk> Asks;
	FCataclysmModelHold Holds;
	/** IT IS DRAWN TO THIS PLACE, as `ACataclysmModelLook::DrawInTo` says: what hangs on the end of threads. Unset it stays where it is or goes along with what
	 *  it hangs on. */
	TOptional<FVector> DrawnTo;
	float DrawnAfterSeconds = 0.0f;
	float DrawnWithinSeconds = 0.0f;
};

/** THE FORMS ONE SKILL SHOWS AT ONE MOMENT, beside its effects of slime. The rows are in `CataclysmSkillVisualsVoid.cpp`. */
struct FCataclysmVoidLook
{
	/** The row of `game/Data/WeaponSkills.csv`, or `Void_Device` or `Void_AnyStrike`. */
	const TCHAR* SkillRow;
	ECataclysmVisualMoment Moment;
	/** Says which forms, where and how large. Never null. IT MAY SAY NONE. */
	void (*Compose)(const FCataclysmVoidScene& Scene, TArray<FCataclysmVoidPart>& Parts);
	/** What it may say, for the files. */
	ECataclysmVoidForm Form;
	ECataclysmVoidForm AndForm = ECataclysmVoidForm::Count;
	/** Nought is shown once, or stays until it is ended. Else new ones come up every so many seconds where the body is by then. */
	float AgainEverySeconds = 0.0f;
	/** A third form it may say. */
	ECataclysmVoidForm AlsoForm = ECataclysmVoidForm::Count;
};

/** THE VOID'S LOOKS MADE OF MODELS, asked for beside the effects of the table at the same moments. */
struct CATACLYSM_API FCataclysmVoidLooks
{
	static TConstArrayView<FCataclysmVoidLook> Rows();
	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;
};
