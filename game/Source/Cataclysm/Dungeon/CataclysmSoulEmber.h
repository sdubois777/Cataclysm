// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmSoulEmber.generated.h"

class UFXSystemComponent;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * A SOUL EMBER: what the player sees fly from the Death boss to a headstone it makes active. An orb
 * `FCataclysmDeathBossAttacks::EmberOrbCm` across, the engine's sphere in the telegraph material, moving in a straight
 * line from where it was spawned to its headstone over the flight time it was given, and gone when it arrives. Built for
 * the boss's phase change, "The Grave" (row 8 of `docs/Proposal_Death_Cataclysm_Boss.md`), where its flight is the
 * channel's time left; the flight is a parameter so row 11's 1.5 s ember for every other activation can use it.
 *
 * ITS ART, THE OWNER'S PICK OF 2026-12-11: the Sevarog pack's `P_SoulStageEmbers`, made as the Souls' passive effect,
 * attached as it spawns; the orb is hidden while it plays. Without the pack the orb is drawn as before. IT DOES NOTHING
 * OF ITS OWN: no collision and no blow. Its place is a function of the world clock
 * (`PlaceAt`), so a test that moves the clock and calls `Tick` sees where it is.
 */
UCLASS()
class CATACLYSM_API ACataclysmSoulEmber : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSoulEmber();

	/** The colour it is drawn in, as hex: the Grave Grasp hand's pale green. */
	static const TCHAR* const ColourHex;

	/**
	 * Spawns one at `From`, owned by `Owner`, to fly to `To` over `FlightSeconds` from now, or null with no world. A
	 * flight of nought or less places it at `To` at once, to be destroyed on its next tick.
	 */
	static ACataclysmSoulEmber* Spawn(AActor* Owner, const FVector& From, const FVector& To, float FlightSeconds);

	/** Moves it to its place at world time `NowSeconds`, and destroys it once it has arrived. */
	void PlaceAt(double NowSeconds);

	virtual void Tick(float DeltaSeconds) override;

	/** Where it flies to. Read by tests. */
	FVector Destination() const { return To; }

	/** When it arrives, in world seconds. Read by tests. */
	double ArrivesAtSeconds() const { return StartSeconds + FlightSeconds; }

	/** Its effect, at its made size. */
	static const TCHAR* const EffectPath;

	/** Its effect, or null without the pack; and its orb. Read by tests. */
	UFXSystemComponent* Effect() const { return EmberEffect; }
	UStaticMeshComponent* OrbBody() const { return Orb; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Soul ember")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> OrbMaterial;

	UPROPERTY()
	TObjectPtr<UFXSystemComponent> EmberEffect;

private:
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	double StartSeconds = 0.0;
	float FlightSeconds = 0.0f;
};
