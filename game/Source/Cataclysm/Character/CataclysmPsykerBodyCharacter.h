// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "CataclysmPsykerBodyCharacter.generated.h"

/**
 * One of the Psyker's three bodies in Mirror Split: "It becomes three bodies, each holding a third of its remaining
 * health, which jump to three points 22.5 m apart around the room and hold them. Each body throws Hurled Ruin and lashes
 * with Mind Lash" (`docs/Proposal_Psyker_Boss_Fight.md`, the attacks table, row 9). Issue #3037, slice S4, pull request
 * P3.
 *
 * A PSYKER, so it looks, moves its clips and throws exactly as the Psyker does; its stats are copied from the Psyker as
 * it stands at the split (`TakeTheStatsOf`). It runs none of the Psyker's own fight: no anchors, no rise, no split of
 * its own, no phases. It jumps to its point, holds it, and fights from there.
 *
 * Its Hurled Ruin is shared with the other two: the Psyker says which body may throw (`MayThrowDuringTheSplit`), so
 * there is one block at a time. Its death pays nothing (`bDiesUnpaid`) and is not a floor boss's death: the Psyker's is.
 */
UCLASS()
class CATACLYSM_API ACataclysmPsykerBodyCharacter : public ACataclysmPsykerCharacter
{
	GENERATED_BODY()

public:
	ACataclysmPsykerBodyCharacter();

	/** The Gatekeeper's frame and its jump; none of the Psyker's own fight. */
	virtual void Tick(float DeltaSeconds) override;

	/** Hurled Ruin when the Psyker says it is this body's turn, and Mind Lash; nothing else. */
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;

	/** Notes when it threw, for the shared turn. */
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** No rise and no phase change: a body has neither. */
	virtual void HealthChanged() override;

	/** No floor under its health: the Psyker's 31% floor is the Psyker's. */
	virtual float HealthItCannotFallBelow() const override { return 0.0f; }

	/** It holds its point: "jump to three points ... and hold them". Its brain never walks it toward the player. */
	virtual float AttackReachCm() const override { return PsykerAirReachCm; }

	/** Nothing while in the air between its point and the middle. It can still be hit. */
	virtual bool TakesNoHostileAction() const override;

	/** Its whole: the Psyker it is a third of. */
	TWeakObjectPtr<ACataclysmPsykerCharacter> Whole;

	// ITS JUMP (`BeginJump`, `StepTheJump`, `bJumping`) IS THE PSYKER'S since 2026-12-05, when the Psyker began jumping
	// to its room's middle for Psychic Nova.

	/** When it last threw Hurled Ruin, in world seconds; -1 before its first. */
	float LastThrewAtSeconds = -1.0f;
};
