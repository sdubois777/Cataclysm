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
 * It throws Hurled Ruin on its own 8-second cooldown, its first 1, 3.5 or 6 seconds after it lands, and casts Psychic
 * Bolt from across the room between throws, every 2 seconds at most (the coordinating session's ruling, 2026-12-05).
 * Its death pays nothing (`bDiesUnpaid`) and is not a floor boss's death: the Psyker's is.
 */
UCLASS()
class CATACLYSM_API ACataclysmPsykerBodyCharacter : public ACataclysmPsykerCharacter
{
	GENERATED_BODY()

public:
	ACataclysmPsykerBodyCharacter();

	/** The Gatekeeper's frame and its jump; none of the Psyker's own fight. */
	virtual void Tick(float DeltaSeconds) override;

	/** Hurled Ruin from its first throw on, Psychic Bolt from across the room, and Mind Lash; nothing else. */
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;

	/** Counts its throws and its bolts. */
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** No rise and no phase change: a body has neither. */
	virtual void HealthChanged() override;

	/**
	 * IT SEES THE WHOLE ROOM (`PsykerAirReachCm`), so a body across the room from the player Bolts and throws. The
	 * Gatekeeper's own override returns its 14 m and never reads `NoticeRadiusCm`, so the body overrides it again;
	 * until 2026-12-05 it set only that field, and a body more than 14 m from the player chose no target.
	 */
	virtual float SightRadiusCm() const override { return PsykerAirReachCm; }

	/** As the Psyker does, whose fight it is: it lands facing away from the player as often as not, and never walks to look. */
	virtual bool NoticesAllRound() const override { return true; }

	/** 2 seconds between its attacks (`MirrorSplitBodyAttackIntervalSeconds`). */
	virtual float DesignedSecondsBetweenAttacks() const override { return MirrorSplitBodyAttackIntervalSeconds; }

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

	/** When it may first throw Hurled Ruin, in world seconds; set as it is raised. */
	float FirstRuinAtSeconds = 0.0f;

	/** Whether it may throw Hurled Ruin at `NowSeconds`: landed, and its first throw due. Its brain's cooldown spaces
	 *  the rest. PUBLIC FOR TESTS. */
	bool MayThrowRuinAt(float NowSeconds) const;

	/** How many Hurled Ruins and Psychic Bolts it has cast. Read by tests. */
	int32 RuinsThrown = 0;
	int32 BoltsCast = 0;
};
