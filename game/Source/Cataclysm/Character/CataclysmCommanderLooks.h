// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmCommandersField.h"

class ACataclysmCharacterBase;
class UNiagaraComponent;
class UStaticMeshComponent;

/**
 * What the Siege Commander's orders show that is not at his body: the smoking ball that climbs from his pistol and falls where the player stood, the
 * shells that come down, the mud before the walking line, the poles with one, two or three black cloths, the great weapon's shots and the strips that
 * go up. `docs/Enemy_Looks.md`, War. What he shows himself is drawn by the brain and by `FCataclysmEnemyVisuals`, which draws all of this too.
 *
 * IT CHANGES NOTHING OF THE FIGHT. Every number of an order is `FCataclysmCommanderOrders`'s, and a game that draws nothing fights the same.
 */
struct CATACLYSM_API FCataclysmCommanderLooks
{
	/** The ball is down before the first shell falls, and its smoke lies there when it does. */
	static constexpr float SignalFliesSeconds = 0.75f;
	static constexpr float SignalClimbsCm = 430.0f;
	/** A shell is seen this long before it strikes, and comes from this high and from behind the hill. */
	static constexpr float ShellIsSeenSeconds = 0.34f;
	static constexpr float ShellComesFromCm = 950.0f;
	static constexpr float ShellComesFromBehindCm = 280.0f;

	static constexpr double PolesApartCm = 1000.0;
	static constexpr double FirstPoleCm = 600.0;
	static constexpr float PoleRisesSeconds = 0.24f;
	static constexpr float PoleHighCm = 330.0f;
	/** From one pole of a strip to the next. */
	static constexpr float PolesFollowSeconds = 0.05f;

	/** The great weapon is seen to fire this long before a strip goes up. */
	static constexpr float WeaponFiresBeforeSeconds = 0.3f;
	static constexpr int32 PiecesOfAStrip = 4;
	static constexpr float PiecesFollowSeconds = 0.05f;

	/** Of `Commander_Tears` (`tools/commander_movements.py`): the map is in his hand, it is torn, and his half drops. */
	static constexpr float MapIsTakenSeconds = 0.45f;
	static constexpr float MapTearsSeconds = 1.15f;
	static constexpr float MapIsHeldSeconds = 1.6f;

	static const TCHAR* PolePath(int32 Cloths);
	static const TCHAR* const TornMapPath;
	/** What he first needs in the fight: a use never waits for its file, so these are asked for as he comes into the world. */
	static TArray<FString> Files();

	void FireTheSignal(const ACataclysmCharacterBase& Commander, const FVector& ToTheFloor);
	void ShellFalls(const ACataclysmCharacterBase& Commander, const FVector& OnTheFloor);
	void ShellStrikes(const ACataclysmCharacterBase& Commander, const FVector& OnTheFloor);

	void LineSetsOut(const ACataclysmCharacterBase& Commander, const FVector& OnTheFloor);
	void LineGoesOn(const FVector& OnTheFloor);
	void LineEnds();

	/** The poles of one strip, `Cloths` on each: 1 for the strip that is struck first. */
	void RaiseThePoles(ACataclysmCharacterBase& Commander, const FCataclysmCommanderGround& Ground, double FloorZ, int32 Strip, int32 Cloths);
	void WeaponFires(const ACataclysmCharacterBase& Commander, const FCataclysmCommanderGround& Ground, double FloorZ);
	/** The strip goes up from the great weapon's end, and its poles with it. */
	void StripGoesUp(const ACataclysmCharacterBase& Commander, const FCataclysmCommanderGround& Ground, double FloorZ, int32 Strip);

	/** He takes the map from his back and tears it; half of it stays in his left hand and then falls. Called as the movement begins. */
	void TearTheMap(ACataclysmCharacterBase& Commander);
	bool HasTakenTheMap() const { return bHasTakenTheMap; }

	void Step(const ACataclysmCharacterBase& Commander, float Seconds);

	/** Everything that is still to come or stands is taken away. */
	void End();

	/** For the tests. */
	int32 PolesStanding(int32 Strip) const;
	bool HalfTheMapIsOut() const { return HalfMap.IsValid(); }

private:
	struct FFlies
	{
		TWeakObjectPtr<UNiagaraComponent> Effect;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		float ClimbsCm = 0.0f;
		float Seconds = 0.0f;
		float Age = 0.0f;
		bool bOpensAsSmoke = false;
	};
	struct FPole
	{
		TWeakObjectPtr<UStaticMeshComponent> Model;
		FVector Foot = FVector::ZeroVector;
		int32 Strip = 0;
		float Age = 0.0f;
		bool bSeen = false;
	};
	struct FGoesUp
	{
		FVector At = FVector::ZeroVector;
		float InSeconds = 0.0f;
	};

	TArray<FFlies> Flying;
	TArray<FPole> Poles;
	TArray<FGoesUp> Pieces;
	TWeakObjectPtr<UNiagaraComponent> BeforeTheLine;
	TWeakObjectPtr<UStaticMeshComponent> HalfMap;
	float HalfMapAge = 0.0f;
	double HalfMapFallsTo = 0.0;
	float HalfMapSpeed = 0.0f;
	bool bHasTakenTheMap = false;
	bool bMapIsTorn = true;
};
