// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmFloorSourceCharacter.generated.h"

/**
 * Something a dungeon rule places on a floor for the player to destroy, and which does nothing
 * itself: an Eternal Chorus's source, a Necrotic Bloom's flower. Issues #1820 and #41.
 *
 * A CREATURE, AND DELIBERATELY NOT A DESTRUCTIBLE OBJECT. Only a creature can be targeted today -- it
 * needs pawn collision, an ability system, a hostile team and health, and nothing else on a floor has
 * all four. A real destructible-object mechanism stays unbuilt. Ruled by the coordinating session under
 * the owner's delegation, 2026-09-24, for the Chorus, and made a shared class for the Bloom on
 * 2026-09-25 because more rows want one.
 *
 * IT DOES NOTHING. No brain (`AutoPossessAI` is disabled and there is no controller class), so it never
 * moves, turns, attacks or uses an ability: `AttackTarget` and `UseEnemyAbility` are only ever called by
 * a brain, and `EnemyAbilities` is the base's empty list. It wears the model of its row in
 * `CataclysmPlacedThingRows.cpp`, and the base enemy's placeholder cylinder until that model is in the game, unless a
 * class below names a body.
 *
 * ONE CLASS BELOW HAS A BRAIN: `ACataclysmDroppedEyeCharacter`, which burns lanes. It is one of these because every rule
 * that leaves out what a rule set down -- bonds, sacrifices, a floor's blessing on its creatures -- must leave it out too.
 * For its sake this class is a dressed creature since 2026-12-23; one that names no body and draws no warning is as it was.
 *
 * NO ARCHETYPE ROW. A class naming one must name a row of `game/Data/EnemyArchetypes.csv`, which is
 * generated from the design workbook, so this one names none, as the base class does. The save system
 * skips this class and every class below it when it maps archetype names to classes, so the sandbox's
 * training dummy keeps sole claim to that empty name (`FCataclysmSaveApply`), and a saved floor never
 * holds one anyway: the dungeon game mode marks each as raised by a rule, and
 * `FCataclysmSaveGather::FloorFrom` skips those.
 *
 * ABSTRACT: a rule places one of the classes below, which the health bar names.
 */
UCLASS(Abstract)
class CATACLYSM_API ACataclysmFloorSourceCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmFloorSourceCharacter();

	/**
	 * Raises one floor source of `SourceClass` for `Raiser` near `Wanted`, holding `HealthFraction` of the raiser's
	 * maximum health, on the raiser's team; null when it cannot. SHARED BY THE PSYKER'S RING (its anchors and conduits)
	 * AND THE WARLORD'S SIEGE STANDARDS: moved here from `ACataclysmPsykerCharacter::RaiseRing` in slice L3 of the War
	 * boss, the coordinating session's ruling of 2026-12-12, so neither copies the other.
	 *
	 * IN THE ROOM THE RAISER STANDS IN: a spot past a wall is moved back along the line from the raiser to the last point
	 * clear of the wall, then onto the navigation mesh where there is one. IT PAYS NOTHING and IS NOT SAVED: a part of a
	 * boss's fight, not a creature of the floor, which the boss raises again.
	 */
	static ACataclysmEnemyCharacter* RaiseFor(ACataclysmCharacterBase* Raiser,
											  TSubclassOf<ACataclysmEnemyCharacter> SourceClass, const FVector& Wanted,
											  float HealthFraction);

	/**
	 * What its rule says about its look: whether it has begun something at it, how far its count is from 0 to 1, and that
	 * it is used up while it still stands. Below half its health it looks damaged by itself, and its death leaves a wreck.
	 * Nothing without a model.
	 */
	void ShowAwake(bool bNow);
	void ShowProgress(float Now);
	void ShowUsedUp();

	/** Used up and still seen, with a model: it is only a look then, as a wreck is, so it stops nobody and is no target. */
	bool IsOnlyALook() const { return bLooksUsedUp && Look; }
	virtual bool IsNeverATarget() const override { return IsOnlyALook() || Super::IsNeverATarget(); }

	/** IT STAYS WHERE ITS RULE PUT IT, with a model or without: no push, pull, drag or exchange of places moves it. */
	virtual bool NothingMovesIt() const override { return true; }

	const class UCataclysmPlacedThingLook* GetLook() const { return Look; }

	virtual void HandleDeath() override;
	virtual void HealthChanged() override;

protected:
	virtual void BeginPlay() override;

private:
	void ShowItsState();

	/** Gives the capsule the size of the model, whatever the rung's size, and keeps the model on the floor under it. */
	void FitTheBody();
	void BodyMoved(USceneComponent* Root, EUpdateTransformFlags Flags, ETeleportType Teleport);
	float FittedAtScale = 1.0f;

	UPROPERTY(Transient)
	TObjectPtr<class UCataclysmPlacedThingLook> Look;

	bool bLooksAwake = false;
	bool bLooksUsedUp = false;
};
