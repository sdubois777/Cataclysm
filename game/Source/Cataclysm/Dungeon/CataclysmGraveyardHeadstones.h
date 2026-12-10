// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** Where one of the graveyard's headstones stands in the fight. Saved as its number. */
enum class ECataclysmHeadstoneState : uint8
{
	/** Not yet drawn: it cannot be hurt and is nobody's target. */
	Inactive = 0,
	/** Drawn: it can be hurt and holds 4% of the boss's maximum health. */
	Active = 1,
	/** Destroyed after it was active. Never active again. */
	Broken = 2,
};

/**
 * THE DEATH ARENA'S 24 HEADSTONES, AS A RULE WITH NO WORLD: where they stand, how many become active as the boss's
 * health falls, and which one each activation takes. `docs/Proposal_Death_Cataclysm_Boss.md`, "Where the 24 headstones
 * stand", "The phases" and "Which headstone is chosen". The dungeon game mode places them and calls `ActivateDue`.
 *
 * THE FIGURES ARE THE PROPOSAL'S. Sixteen and a random order are the owner's rulings of 2026-12-09 ("16 is great
 * actually"; random "so players can't memorize the order"). The two limits on the draw are the proposal's judgement,
 * kept for fairness, and accepted with the slice-2 plan by the coordinating session on 2026-12-10.
 */
struct CATACLYSM_API FCataclysmGraveyardHeadstones
{
	/** How many stand in the yard. */
	static constexpr int32 Count = 24;

	/** How many become active in a whole fight: the owner's 16. */
	static constexpr int32 MostActive = 16;

	/** An active headstone's health, as a share of the boss's maximum health. */
	static constexpr float HealthShareOfTheBoss = 0.04f;

	/** How far the Harvest reaches from the bier. The four headstones nearer than this are drawn only at a phase change. */
	static constexpr float HarvestReachCm = 1000.0f;

	/** Limit 2: a headstone this far from an active one in its row or its column is left out while another remains. */
	static constexpr float NeighbourCm = 600.0f;

	/**
	 * Each headstone's place in centimetres from the bier: X along the yard's long axis (plus is the mausoleum, minus
	 * the gate), Y across it. Every pairing of X at 300, 900 and 1500 either way with Y at 600 and 1200 either way.
	 */
	static const TArray<FVector2D>& Places();

	/** Whether this headstone stands inside the Harvest's reach: the four at 3 m along and 6 m across. */
	static bool IsInsideTheHarvest(int32 Index);

	/** One step of the schedule: at or below this share of its maximum health, this many more become active. */
	struct FStep
	{
		float HealthShare = 1.0f;
		int32 Activations = 0;
		/** A phase change, at 70% and 35%: exactly one of its activations is one of the four inside the Harvest. */
		bool bPhaseChange = false;
	};

	/** The schedule, highest share first. Its activations add to `MostActive`. */
	static const TArray<FStep>& Schedule();

	/** How many activations are due in all when the boss has this share of its maximum health left. */
	static int32 ActivationsDueAt(float HealthShare);

	/**
	 * Whether activation number `Activation` (0 for the fight's first) is the one at a phase change that takes one of the
	 * four inside the Harvest. It is the first activation of its step.
	 */
	static bool IsAnInnerDraw(int32 Activation);

	/**
	 * Draws the headstone for activation number `Activation`, from those inactive, or `INDEX_NONE` when none is left.
	 *
	 * LIMIT 1: an inner draw takes one of the four inside the Harvest; every other draw takes one of the 20 outside it.
	 * LIMIT 2: it leaves out a headstone `NeighbourCm` from an active one in its row or its column, while another choice
	 * is left; when none is, it draws from all it may take.
	 */
	static int32 Draw(FRandomStream& Stream, const TArray<ECataclysmHeadstoneState>& States, int32 Activation);

	/** Whether this headstone stands `NeighbourCm` from an active one in its row or its column. */
	static bool IsBesideAnActiveOne(int32 Index, const TArray<ECataclysmHeadstoneState>& States);

	/**
	 * Makes every activation due at this share of health that is not yet made, one after another, so limit 2 applies
	 * between headstones made active at the same moment. Writes each into `States`, adds to `Made`, and returns the
	 * headstones made active, in order.
	 */
	static TArray<int32> ActivateDue(
		FRandomStream& Stream, TArray<ECataclysmHeadstoneState>& States, int32& Made, float HealthShare);
};

/**
 * THE RISEN, AS A RULE WITH NO WORLD: when each active headstone raises one, how many may stand, and what each is worth.
 * `docs/Proposal_Death_Cataclysm_Boss.md`, the Risen's row of the attack table: "Each active headstone raises one every
 * 8 s, the first 4 s after it becomes active. At most 12 stand at once; while 12 stand, no headstone raises one." Slice 2b
 * of the Death boss; the coordinating session accepted the plan on 2026-12-10. The dungeon game mode spawns them.
 *
 * THE FIGURES ARE THE PROPOSAL'S, set in code as the coordinating session ruled (no workbook row). TWO ARE JUDGEMENTS,
 * labelled where they stand: a clock that comes due while 12 stand waits and raises when one of them dies; and the grave
 * a Risen climbs from lies `GraveFromTheHeadstoneCm` from its headstone towards the bier.
 */
struct CATACLYSM_API FCataclysmGraveRisen
{
	/** Seconds from a headstone becoming active to its first Risen. */
	static constexpr float FirstRaiseSeconds = 4.0f;
	/** Seconds between an active headstone's Risen after its first. */
	static constexpr float RaiseEverySeconds = 8.0f;
	/** The most Risen that stand at once. */
	static constexpr int32 MostStanding = 12;
	/** A Risen's health, as a share of the boss's maximum health when it is raised. */
	static constexpr float HealthShareOfTheBoss = 0.005f;
	/** A Risen's hit, as a share of one ordinary hit of the boss when it is raised: the boss's attack damage. */
	static constexpr float HitShareOfTheBoss = 0.40f;
	/** Seconds between a Risen's strikes. */
	static constexpr float SecondsBetweenStrikes = 1.5f;
	/** A Risen's walking speed, 4 m a second. */
	static constexpr float WalkCmPerSecond = 400.0f;
	/** A JUDGEMENT: how far from its headstone, towards the bier, the grave a Risen climbs from lies. */
	static constexpr float GraveFromTheHeadstoneCm = 250.0f;
	/** A headstone's clock when it is not counting: inactive, broken, or active and not yet started. */
	static constexpr float NotCounting = -1.0f;

	/** Where headstone `Index`'s grave lies, in centimetres from the bier, as `FCataclysmGraveyardHeadstones::Places`. */
	static FVector2D GravePlace(int32 Index);

	/**
	 * Steps every headstone's clock by `Seconds` and returns the headstones that raise a Risen now, in order.
	 *
	 * `Clocks` holds the seconds to each headstone's next Risen, one per headstone, `NotCounting` where none is due. A
	 * headstone not active is set to `NotCounting`. An active one found `NotCounting` has just become active: its clock is
	 * set to `FirstRaiseSeconds` and not stepped this time. A clock that reaches 0 raises one while fewer than
	 * `MostStanding` stand, counting those this step raises, and starts again at `RaiseEverySeconds`; while
	 * `MostStanding` stand it waits at 0 (THE JUDGEMENT) and raises on the first step after one of them dies.
	 */
	static TArray<int32> StepClocks(
		TArray<float>& Clocks, const TArray<ECataclysmHeadstoneState>& States, float Seconds, int32 Standing);
};
