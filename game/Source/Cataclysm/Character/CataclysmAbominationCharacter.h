// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmAbominationBody.h"
#include "CataclysmAbominationCharacter.generated.h"

class ACataclysmTelegraphMarker;
class ACataclysmUnburiedCharacter;

/**
 * The Cursed Abomination of a lair: the boss of the Quest dungeons Death sends, on the last wave of their last floor. The
 * owner, 2026-12-24: "the death boss is that abomination thing, and it should also be the boss that comes out during the death
 * horde quest dungeons. Kinda feeds into the idea that for each one you kill the next gets stronger."
 *
 * ON ALL ITS ARMS it sweeps, drops its whole weight, and feeds: the nearest of the dead run to it, and each that arrives gives
 * it some of its health back. The player kills, stuns or binds them on their way. AT HALF HEALTH it rises, walks upright and
 * throws corpses out of its shoulder, which get up where they land; and five run to it instead of three.
 *
 * ITS STRENGTH is the lair's (`ACataclysmDungeonGameMode::MakeTheCursedAbomination`): 10% more for each city fallen when the
 * lair appeared and for each Abomination killed. Its body grows with that and its reaches do not. The dungeon game mode
 * chooses this class (`ClassAtRungHere`), for a lair saved with a Gatekeeper in it too.
 */
UCLASS()
class CATACLYSM_API ACataclysmAbominationCharacter : public ACataclysmAbominationBodyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmAbominationCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override { return IsFeeding() || Super::IsChannellingItsOwnAttack(); }
	virtual float AttackReachCm() const override { return SweepRadiusCm; }

	/** In the order its brain chooses in. */
	enum : int32 { FallAbility = 0, ThrowAbility = 1, SweepAbility = 2 };

	static constexpr float RisesAtHealthFraction = 0.5f;

	/** Its ordinary attack: a half circle before it, every `SweepEverySeconds`. */
	static constexpr float SweepRadiusCm = 400.0f;
	static constexpr float SweepDamagePercent = 200.0f;

	static constexpr float FallRadiusCm = 550.0f;
	static constexpr float FallCooldownSeconds = 14.0f;
	static constexpr float FallDamagePercent = 400.0f;

	static constexpr float ThrowReachCm = 1400.0f;
	static constexpr float ThrowRadiusCm = 250.0f;
	static constexpr float ThrowCooldownSeconds = 8.0f;
	static constexpr float ThrowDamagePercent = 150.0f;
	static const TCHAR* ThrowTags;
	/** How many of those it has thrown live at most. One more bursts on the player and stays down. */
	static constexpr int32 MostThrownAlive = 6;
	static constexpr float ThrownClimbsSeconds = 1.0f;

	static constexpr float FeedEverySeconds = 20.0f;
	static constexpr float FeedSeconds = 5.0f;
	static constexpr float FeedReachCm = 1500.0f;
	static constexpr int32 FeedsOn = 3;
	static constexpr int32 FeedsOnFromHalfHealth = 5;
	static constexpr float FeedHealthShare = 0.02f;
	/** Between its core and the body that arrives. */
	static constexpr float FeedArrivesWithinCm = 60.0f;

	/** 5% larger for each city fallen and each one killed, a quarter at most. */
	static constexpr float GrowsForEach = 0.05f;
	static float SizeFor(int32 CitiesFallen, int32 Killed);

	/**
	 * The dead it would feed on now, nearest first: of its own side, standing, within `FeedReachCm`. Never a boss, a thing that
	 * only stands there, one that serves the player, an illusion, or one that a rule keeps from fighting.
	 */
	TArray<ACataclysmEnemyCharacter*> TheDeadNearIt() const;

	bool IsFeeding() const { return FeedSecondsLeft > 0.0f; }
	/** Who is on the way to it. */
	TArray<ACataclysmEnemyCharacter*> OnTheirWay() const;
	/** False, and it does nothing, when nobody is near. */
	bool BeginToFeed();
	float SecondsToTheNextFeed() const { return NextFeedInSeconds; }

	/** Those it has thrown that live. */
	TArray<ACataclysmUnburiedCharacter*> ThrownAlive() const;

	/** What is marked on the ground for the corpse it throws; null but for its warning. */
	ACataclysmTelegraphMarker* ThrowMarker() const { return Mark.Get(); }

protected:
	virtual bool NoAttackOfItsRuns() const override { return !IsFeeding() && Super::NoAttackOfItsRuns(); }

private:
	void StepTheFeed(float DeltaSeconds);
	void Eat(ACataclysmEnemyCharacter& One);
	void EndTheFeed();
	void RaiseTheThrown(const FVector& At);
	void DismissTheMark();

	float NextFeedInSeconds = FeedEverySeconds;
	float FeedSecondsLeft = 0.0f;
	TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Chosen;
	TArray<TWeakObjectPtr<ACataclysmUnburiedCharacter>> Thrown;
	TWeakObjectPtr<ACataclysmTelegraphMarker> Mark;
};
