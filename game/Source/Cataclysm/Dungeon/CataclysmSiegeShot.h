// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmSiege.h"
#include "GameFramework/Actor.h"
#include "CataclysmSiegeShot.generated.h"

class ACataclysmSiegeWeaponCharacter;
class ACataclysmTelegraphMarker;
class UNiagaraComponent;
class USceneComponent;
class UStaticMeshComponent;

/**
 * One shot of one of the siege's weapons, from the red circle on the ground to the last flame in it.
 *
 * THE CIRCLE LIES FIRST, where the player stands at that moment, and does not follow him. The weapon fires so long before the
 * landing as its shot is in the air. Of a weapon destroyed before that nothing comes, and the circle goes; what is in the air already
 * still lands. WHO STANDS IN THE CIRCLE AS IT LANDS IS STRUCK, and nobody else: the player and whoever fights for him, not War's own.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSiegeShot : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSiegeShot();

	/** How often the flames burn who stands in them. */
	static constexpr float BurnsEverySeconds = 0.5f;

	/** Begins a shot of `Weapon` at where `At` is now. `EliteHit` is the ordinary hit of an Elite of this floor. */
	static ACataclysmSiegeShot* Begin(ACataclysmSiegeWeaponCharacter& Weapon, const FVector& At, float EliteHit, FName DamageType);

	/** How long from the circle to the last piece's landing. The next weapon of the floor may begin right after it; this one only after its own pause as well. */
	static float SecondsToTheLastLanding(ECataclysmSiegeWeapon Weapon);

	/** How long after the circle the weapon lets go. ALL THREE STONES LEAVE IT IN ONE STROKE; the later ones fly higher and so land later. */
	static float LeavesAt(ECataclysmSiegeWeapon Weapon);

	/** What has landed lies there so long before it is taken away. */
	static constexpr float LiesSeconds = 2.4f;

	/** Whether pieces are still to land: the next weapon waits for it. The flames do not count. */
	bool IsUnderWay() const { return Landed < Places.Num(); }

	ECataclysmSiegeWeapon Kind() const { return Weapon; }
	const TArray<FVector>& Circles() const { return Places; }
	int32 PiecesLanded() const { return Landed; }
	bool IsBurning() const { return BurnLeft > 0.0f; }

	/** Takes its circles, its flames and what flies away with it, all at once. */
	void TakeAway();

	/** The flames on the ground while it burns. Null before and after, and where nothing is drawn. */
	const UNiagaraComponent* FlamesNow() const { return Flames; }

	void Advance(float Seconds);
	virtual void Tick(float DeltaSeconds) override;

private:
	float LandsAt(int32 Piece) const;
	void Fly();
	void Launch(int32 Piece);
	void Land(int32 Piece);
	void Burn(float Seconds);
	void Strike(const FVector& Where, float Damage, bool bOverTime);

	TWeakObjectPtr<ACataclysmSiegeWeaponCharacter> From;
	TArray<FVector> Places;
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> Marks;

	/** What is in the air: one for each piece, turned along its way, with its model and its effect on it. Empty where nothing is drawn. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Carriers;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Models;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Trails;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Flames;
	TArray<FVector> Left;
	ECataclysmSiegeWeapon Weapon = ECataclysmSiegeWeapon::Bombard;
	FName Type;
	float Hit = 0.0f;
	float Now = 0.0f;
	float BurnLeft = 0.0f;
	float BurnOwed = 0.0f;
	int32 Launched = 0;
	int32 Landed = 0;
	float Over = 0.0f;
};
