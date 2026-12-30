// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * THE WAY OF THE THING THAT SWIMS UNDER THE FLOOR ROUND WHOEVER CARRIES FEEDING DARK, on the flat, in centimetres and seconds. Numbers only: nothing
 * here knows a world or draws.
 *
 * IT SWIMS IN THE WORLD and is not hung on the carrier: its head goes round at no even distance, passes beneath now and then, and its body follows
 * where the head has been. So it turns by its own way and not with the carrier. It is faster by as much as the carrier runs, keeps ahead of one that
 * runs, and slows while it turns round.
 */
struct CATACLYSM_API FCataclysmSwimmersWay
{
	/** So many places of its back are told to the material (`PLACES` in `tools/feeding_dark_texts.py`). */
	static constexpr int32 Places = 16;
	/** So fast it goes beside one that stands. */
	static constexpr float StillCmPerSecond = 150.0f;
	/** THE THICK OF ITS BODY IS NEVER FARTHER AWAY: what would be is carried along as a whole. That is seen as a glide, never as a jump. */
	static constexpr float NeverFartherCm = 430.0f;

	/** @param Own  from 0 to 1, by which one differs from another. */
	FCataclysmSwimmersWay(float InLongCm, float InOwn, const FVector2D& Carrier);

	/** Any length of time: a long one is gone in small steps. */
	void Go(const FVector2D& Carrier, float Seconds);

	/** Its back from the snout to the tail, bent as it swims. */
	void Back(FVector2D (&Out)[Places]) const;

	/** Where its body is, that share of its length behind the snout. */
	FVector2D At(float Share) const;

	float LongCm() const { return Long; }

private:
	void Step(const FVector2D& Carrier, float Seconds);
	void ChooseAWay();

	float Long;
	float Own;
	/** Its rings round the carrier lie between these. */
	float NearCm;
	float FarCm;

	double Time = 0.0;
	double WayEndsAt = 0.0;
	int32 WayNumber = 0;
	/** Beneath the carrier instead of round it. */
	bool bThrough = true;
	/** Left or right round it. */
	double Side = 1.0;
	double WantsCm = 0.0;

	FVector2D Was;
	FVector2D CarrierGoes = FVector2D::ZeroVector;
	FVector2D Head;
	double Faces = 0.0;
	double Speed = StillCmPerSecond;
	/** How far its swimming has come, in radians. */
	double Beat = 0.0;
	/** Where the head has been, the newest first. */
	TArray<FVector2D> Trail;
};
