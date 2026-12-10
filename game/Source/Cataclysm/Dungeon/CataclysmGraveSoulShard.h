// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmGraveSoulShard.generated.h"

class ACataclysmDeviceWire;
class ACataclysmGraveGatekeeperCharacter;
class ACataclysmTelegraphMarker;
class UMaterialInterface;
class UStaticMeshComponent;
class UWorld;

/** Where a shard is in its short life. */
enum class ECataclysmSoulShardStage : uint8
{
	/** On its 0.4 s arc from the player to where it lands. It cannot be taken yet. */
	Arcing,
	/** Lying where it landed, for 3 s. */
	Lying,
	/** Flying to the boss at 10 m a second. */
	Flying,
};

/**
 * A shard of the player's soul, knocked out of the player by a blow of the Death boss's: the proposal's row 5, slice 3b,
 * accepted by the coordinating session on 2026-12-10. The figures and where it lands are `FCataclysmSoulShard`.
 *
 * ITS LIFE. It leaves the player on an arc that lands `FCataclysmSoulShard::OutCm` towards the bier in 0.4 s; it lies
 * there for 3 s; then it flies to the boss at 10 m a second, re-aimed at where the boss is on every step, and on
 * reaching it becomes one of the boss's Souls (held to 4: one arriving at 4 adds nothing). The player takes it back by
 * coming within 1.5 m of it along the floor, lying or flying, and taking it back gives the player nothing but the
 * denial (J4). Its boss dying, or the floor being cleared, destroys it.
 *
 * MOVED BY `Step`, which `Tick` calls and tests call, as `ACataclysmHarvestedSoul` is: a test world does not tick.
 * TAKEN BY `TakeShardsNear`, which the player controller calls every frame beside the Reaper Soul's, as that is taken.
 *
 * WHAT THE PLAYER SEES: an orb 50 cm across at the player's middle height, the engine's sphere in the telegraph
 * material; the 1.5 m ring under it while it lies, the telegraph marker's own circle, whose fill grows over the 3 s
 * (J5); a thin wire from it to the boss for as long as it exists; and its name over it, "Soul shard".
 *
 * NOT SAVED (J6): a floor restored from a save is cleared first, which destroys every shard, and the boss is given no
 * Soul for one. The Harvested Soul in flight is counted as arrived when saved; a shard is not, because the player can
 * still take one back.
 */
UCLASS()
class CATACLYSM_API ACataclysmGraveSoulShard : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmGraveSoulShard();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The words over it. */
	static const TCHAR* NameText;

	/** The colour of its orb, its wire and its tag: a pale violet, apart from the Reaper Soul's pale blue. */
	static FLinearColor NameColour();
	static const TCHAR* const ColourHex;

	/** How far above it its tag is drawn. */
	static constexpr float NameHeightCm = 60.0f;

	/**
	 * Knock a shard out of the player at `From` for `Boss`: it starts there and arcs to `Landing`. Null with no boss or
	 * no world.
	 */
	static ACataclysmGraveSoulShard* KnockOut(ACataclysmGraveGatekeeperCharacter* Boss, const FVector& From,
											  const FVector& Landing);

	/** Its life for `DeltaSeconds`: the arc, the lying and the flight, and its arrival at the boss. */
	void Step(float DeltaSeconds);

	/**
	 * Take every shard lying or flying within `FCataclysmSoulShard::ReachCm` of `Taker` along the floor. Nothing while
	 * `Taker` is dead. Called every frame by `ACataclysmPlayerController` with its pawn, and by tests.
	 *
	 * @return how many were taken
	 */
	static int32 TakeShardsNear(AActor* Taker);

	/** Every shard in `World`, or only `Boss`'s when it is given. */
	static void ShardsIn(const UWorld* World, const ACataclysmGraveGatekeeperCharacter* Boss,
						 TArray<ACataclysmGraveSoulShard*>& Out);

	ECataclysmSoulShardStage GetStage() const { return Stage; }
	FVector GetLanding() const { return Landing; }
	ACataclysmGraveGatekeeperCharacter* GetBoss() const { return Boss.Get(); }

	/** The ring under it while it lies, and the wire to the boss. Read by tests. */
	ACataclysmTelegraphMarker* GetRing() const { return Ring.Get(); }
	ACataclysmDeviceWire* GetWire() const { return Wire.Get(); }

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Soul Shard")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> OrbMaterial;

	TWeakObjectPtr<ACataclysmGraveGatekeeperCharacter> Boss;
	TWeakObjectPtr<ACataclysmTelegraphMarker> Ring;
	TWeakObjectPtr<ACataclysmDeviceWire> Wire;

	ECataclysmSoulShardStage Stage = ECataclysmSoulShardStage::Arcing;
	float StageSeconds = 0.0f;
	FVector From = FVector::ZeroVector;
	FVector Landing = FVector::ZeroVector;

	/** The wire stretched from it to its boss again, at their places now. */
	void SpanTheWire();
};
