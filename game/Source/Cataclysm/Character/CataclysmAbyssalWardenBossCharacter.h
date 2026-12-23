// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmAbyssalWardenCharacter.h"
#include "Character/CataclysmWardenCracks.h"
#include "CataclysmAbyssalWardenBossCharacter.generated.h"

class ACataclysmDungeonFloor;
class ACataclysmGroundZone;
class ACataclysmTelegraphMarker;

/**
 * The Abyssal Warden as the boss of a Demonic dungeon's boss floors, a Rift's last floor among them.
 * `docs/Cataclysm_GDD_v2.md`, "The bosses of the last floors", which the owner approved on 2026-12-23.
 *
 * THE FLOOR REMEMBERS WHERE IT HAS BEEN. Its Stampede leaves a crack where it stops and Split the Floor one at its end. A
 * crack hurts nobody until the Molten Roar, which breaks the cracks open together with the ring round the Warden. From half
 * health on it charges three times in a row and roars right after the third.
 *
 * AN ABYSSAL WARDEN AT THE BOSS RUNG IS THIS CLASS, WHEREVER THE GAME MODE PLACES OR LOADS ONE. It keeps the ordinary
 * creature's row, so its name and its record are the Warden's; its health, damage and armour are the Gatekeeper's
 * (`FiguresRow`), so a boss floor is as strong as it was.
 */
UCLASS()
class CATACLYSM_API ACataclysmAbyssalWardenBossCharacter : public ACataclysmAbyssalWardenCharacter
{
	GENERATED_BODY()

public:
	ACataclysmAbyssalWardenBossCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual FName FiguresRow() const override;
	virtual float DesignedSecondsBetweenAttacks() const override;
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual int32 AbilityChosenFirst() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual void PlayPhaseChangeClip(float Seconds) override;

	/** After the ordinary creature's roar (0) and charge (1). */
	enum : int32 { SplitTheFloorAbility = 2 };

	static constexpr float BossResistancePercent = 30.0f;
	static constexpr float RowsHealthFraction = 0.5f;

	/** The charge: 12 m in its clip's 0.7 seconds, as the ordinary one covers its 8. */
	static constexpr float BossStampedeRangeCm = 1200.0f;
	static constexpr float BossStampedeSpeedCmPerSecond = BossStampedeRangeCm / StampedeAnimationSeconds;

	static constexpr float SplitLengthCm = 1200.0f;
	static constexpr float SplitHalfWidthCm = 100.0f;
	static constexpr float SplitWindUpSeconds = 1.0f;
	static constexpr float SplitCooldownSeconds = 8.0f;
	static constexpr float SplitDamagePercent = 200.0f;
	static const TCHAR* SplitTags;

	/** The sign of a crack that lies open: smaller than what it strikes, because it strikes nobody yet. */
	static constexpr float CrackSignRadiusCm = 120.0f;

	/** The row from half health on: this many charges and a roar, the next move this long after the last was let loose. */
	static constexpr int32 ChargesInARow = 3;
	static constexpr float SecondsBetweenMovesOfARow = StampedeAnimationSeconds + 0.2f;

	/** A row whose next move finds nobody for this long ends. */
	static constexpr float RowGivenUpAfterSeconds = 4.0f;

	/** The player's time to strike: after a row it splits the floor and uses its fists, and begins no new row for this long. */
	static constexpr float SecondsBetweenRows = 6.0f;

	/** Where the open cracks lie, the oldest first. */
	TArray<FVector> OpenCracks() const;

	/** Whether a crack's circle is marked for the roar that is being wound up. */
	int32 CracksBreakingOpen() const;

	/** Lay a crack under this point; a fifth closes the oldest. */
	void OpenACrack(const FVector& Where);

	/** The charges its row still has to make, and whether the roar that ends the row is still to come. */
	int32 ChargesLeft = 0;
	bool bRoarEndsTheRow = false;
	bool IsInARow() const { return ChargesLeft > 0 || bRoarEndsTheRow; }

private:
	struct FCrack
	{
		FVector At = FVector::ZeroVector;
		TWeakObjectPtr<ACataclysmGroundZone> Sign;
		bool bBreaksOpen = false;
	};

	void BeginARow();
	void EndTheRow();
	/** False where it no longer leaves a way out, and then the wind-up is given up. */
	bool MarkTheRoar(AActor* Target);
	void LandTheRoar();
	void MarkTheSplit(const AActor* Target);
	void LandTheSplit();
	void DismissItsMarkers();
	void ClearTheFloor();

	/** What the roar would break open now, or unset where it leaves no way out. */
	TOptional<TArray<int32>> CracksARoarWouldOpen(const AActor* Target) const;
	/** Asked once before each search over the floor, not for every point of it. */
	void FindTheFloor() const;
	bool IsFloorAt(const FVector2D& Point) const;

	/** Whether nothing of its own keeps the row's next move back. */
	bool MayMakeTheRowsNextMove() const;

	TArray<FCrack> Cracks;
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> Markers;
	mutable TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
	FVector SplitFrom = FVector::ZeroVector;
	FVector SplitTo = FVector::ZeroVector;
	double RowGivenUpAtSeconds = 0.0;
	double NextRowAtSeconds = 0.0;
	double LooksForAWayOutAtSeconds = 0.0;
	bool bWasCharging = false;
	bool bARoarLeavesAWayOut = true;
};
