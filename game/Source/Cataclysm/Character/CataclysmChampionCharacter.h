// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "CataclysmChampionCharacter.generated.h"

/**
 * The Champion: the Centurion at the Boss rung, the boss of War's boss floors. `docs/Cataclysm_GDD_v2.md`, "The bosses of
 * the last floors", which the owner approved on 2026-12-23.
 *
 * HIS SWORDS IN THE GROUND SAY WHERE HE WILL BE NEXT. He keeps the Centurion's greatsword, throw and return, and adds a
 * broad cut. From half health on he has a second sword: he throws both, one after the other, and once both stand in the
 * ground he runs from the first to the second and strikes everything between them; then he has both back.
 *
 * A CENTURION AT THE BOSS RUNG IS THIS CLASS, wherever the game mode places or loads one. His row, name and record are what
 * they were; his health, damage and armour are the Gatekeeper's (`FiguresRow`).
 */
UCLASS()
class CATACLYSM_API ACataclysmChampionCharacter : public ACataclysmCenturionCharacter
{
	GENERATED_BODY()

public:
	ACataclysmChampionCharacter();

	virtual FName FiguresRow() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual int32 AbilityChosenFirst() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual void PlayPhaseChangeClip(float Seconds) override;

	/** After the Centurion's return (0) and throw (1). */
	enum : int32 { BroadCutAbility = 2, SecondThrowAbility = 3, RunAbility = 4 };

	static constexpr float SecondSwordHealthFraction = 0.5f;

	static constexpr float BroadCutRadiusCm = 400.0f;
	static constexpr float BroadCutAngleDegrees = 180.0f;
	static constexpr float BroadCutWindUpSeconds = 1.5f;
	static constexpr float BroadCutCooldownSeconds = 8.0f;
	static constexpr float BroadCutDamagePercent = 200.0f;
	static constexpr float BroadCutKnockbackCm = 400.0f;

	static constexpr float RunHalfWidthCm = 150.0f;
	static constexpr float RunWindUpSeconds = 1.2f;
	static constexpr float RunDamagePercent = 250.0f;

	/** Fast enough to read as one run: a throw's whole ten metres in a third of a second. */
	static constexpr float RunSpeedCmPerSecond = 3000.0f;

	/** Two swords thrown at a player who stood still lie in one place; the lane is never shorter than this. */
	static constexpr float RunShortestCm = 400.0f;

	/** He runs however far from him the player stands, as long as he sees them. */
	static constexpr float RunRangeCm = 2400.0f;

	/** The second sword, as `SwordAt` and its two times are the first's. */
	FVector SecondSwordAt = FVector::ZeroVector;
	float SecondSwordLandsAtSeconds = 0.0f;
	float SecondSwordGoneAtSeconds = 0.0f;
	bool IsSecondSwordOut() const;
	bool DoBothSwordsStand() const;

	/** The lane between two swords, drawn out past the second where they lie closer than `RunShortestCm`. */
	static void LaneBetween(const FVector& First, const FVector& Second, const FVector& OtherwiseAlong, FVector& OutFrom,
							FVector& OutTo);

	/** How many the last run and the last broad cut struck. For the tests. */
	int32 LastRunCaught = 0;
	int32 LastBroadCutCaught = 0;

private:
	void CutBroadly(const FVector& AimedAt);
	void ThrowTheSecondSword(const FVector& AimedAt);
	void RunBetweenTheSwords(const AActor* Target);

	FVector LaneFrom = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;
};
