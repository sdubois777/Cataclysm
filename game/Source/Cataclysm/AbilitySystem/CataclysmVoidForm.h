// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmModelLook.h"

/** THE SEVEN FORMS OF THE VOID, each with one meaning (`docs/Skill_Looks.md`, "Void"; approved by the owner on 2026-12-23), what hangs from slime, and what only
 *  the Staff shows, which bends the place itself. */
enum class ECataclysmVoidForm : uint8
{
	/** Thin, wet black strings from an enemy to a place: this enemy is dragged there. */
	Threads,
	/** A slit in the air: something was cut, or someone went through. */
	Tear,
	/** A round black throat in the floor: this ground stays for a while. */
	Hole,
	/** Thick and with suckers: it grips or holds. */
	Arm,
	/** It looks at the enemy it means. */
	Eye,
	/** Rings of teeth without a face: it eats. */
	Mouth,
	/** Pieces of black glass that stand out of the body: this enemy has the Void Splinter. */
	Shards,
	/** Strands of slime that hang from a body while the slime lies on it. */
	Drips,
	/** A black ball: the Staff's shot, and what closes over the enemies in Crush. */
	Ball,
	/** The ring round a ball: an arc of pale light that goes round it, and what is seen through it is shifted. */
	Lens,
	/** Strands of slime, stones and dust that creep into a hole. */
	Stones,
	/** A black skin that rises at an edge, runs inward in low folds and shuts in the middle. */
	Sack,
	/** The floor between two places, folded up like paper. It shows the floor that is there. */
	Fold,
	/** A round piece of floor that turns over like a page. It shows the floor that is there, and its black underside. */
	Page,
	/** A heavy, lumpy ball of wet slime: the Greatsword's Dark Star, and the drop its user falls as. */
	Clot,
	/** THE FLOOR ITSELF as a cloth that is drawn into folds toward one place (Collapse) or dips under what lands on it (Fall Inward). It moves the picture of the
	 *  floor and of nothing that stands on it. */
	Cloth,
	/** An eye in the steel of a blade: it lies in the flat, its corners along the blade (`LiesAlong`), and nothing hangs from it. `LengthCm` is how long it is along the blade and
	 *  `SizeCm` how wide across; `At` is the middle of the steel, and `Bend` where it looks: toward the point at 1, toward the hand at -1, about it at 0. */
	BladeEye,
	Count
};

/** What a clot does. Its material reads the same numbers (`CLOT` in `tools/void_staff_texts.py`). */
enum class ECataclysmVoidClot : uint8
{
	/** It grows out of nothing and stays until it is ended. */
	Stays,
	/** It swells from `LengthCm` to `SizeCm`, the violet inside it comes through its skin, and it is gone. */
	Bursts,
	/** It was there already, so it does not grow. */
	IsThere,
	/** It is a drop, drawn out behind and above, and closes over whoever is in it. */
	Drops
};

/** One form at one place. Everything it can be told, so that a skill, an enchantment, a trap and a gadget all ask in the same way. */
struct FCataclysmVoidFormAsk
{
	ECataclysmVoidForm Form = ECataclysmVoidForm::Arm;

	/** An arm's or a hole's place on the floor; the middle of a tear, an eye, a ball, a sack or of the body shards stick in; where the floor begins to fold; the end of a
	 *  mouth's throat, where it leaves the hand; the dragged enemy's middle. */
	FVector At = FVector::ZeroVector;

	/** A PLACE and not a direction: what an arm bends to, where a tear runs to, what an eye or a mouth looks at, where the enemy on threads
	 *  is dragged to. Threads slide along their way by themselves in the time they last, so they need not follow the enemy. */
	FVector Toward = FVector::ZeroVector;

	/** How thick an arm is at its foot or one thread is, how wide a tear opens, how wide a hole, an eye, a mouth, a ball, a sack, a strip of floor or the body with
	 *  shards is; for stones the hole they fall into. */
	float SizeCm = 30.0f;

	/** How long an arm or a tear is, how high the body with shards is, how deep a hole is (0 is flat and
	 *  dark), how deep a mouth is, how high a sack's walls, how far from the hole the stones begin. Threads and a fold take the way between their two places. */
	float LengthCm = 200.0f;

	/** ANOTHER SKIN in place of the form's own: the path of a material that reads the same numbers (`tools/generate_void_dagger.py`). Null takes the form's own. */
	const TCHAR* OtherSkin = nullptr;

	/** From its first moment to its last. A mouth snaps shut 0.4 to 0.26 seconds before its end. NOUGHT STAYS UNTIL `Close`. */
	float Seconds = 0.0f;

	/** How much later it comes, so that many do not come at once. */
	float LateSeconds = 0.0f;

	/** How far an arm bends from its foot to its tip, in radians: at 0 it stands nearly upright, at 3 its tip points down. */
	float Bend = 1.8f;

	/**
	 * HOW THICK THE BODY IS THAT AN ARM GRIPS, from its middle, in cm: it rises out of the floor and lies once and a third round it, instead of
	 * bending. Its `LengthCm` is then how high over the floor it lies, `Toward` the body's middle, and `At` has to be `GripsFromCm` away from
	 * that. At 0 it grips nothing.
	 */
	float GripsCm = 0.0f;

	/** AN ARM THAT GRIPS SOMEBODY WHO WALKS goes along with them, so it has no hole in the floor and no broken pieces round its foot. */
	bool bGoesAlong = false;

	/** From 0 to 1: how much of it is dissolved in fine dots, where it stands before a warning or an enemy. */
	float SeeThrough = 0.0f;

	/** IT GROWS OUT OF A BODY AND NOT OUT OF THE FLOOR: an arm out of a hand, which reaches to `Toward` itself, and a mouth in a palm, which
	 *  looks exactly there. */
	bool bOutOfABody = false;

	/** It lies in the floor, whatever height `At` says. An arm that comes out of the floor and a hole always do. */
	bool bInTheFloor = false;

	/** It stands so far over the floor under `At`, whatever height `At` says. */
	TOptional<float> OverTheFloorCm;

	/** FOR A MOUTH THAT LIES IN THE FLOOR: it looks straight up, and `LengthCm` is how high its lips stand over the floor. */
	bool bLooksUp = false;

	/** FOR AN EYE IN A BLADE: the way its wide axis lies. It looks out of the flat, exactly at `Toward`. */
	FVector LiesAlong = FVector::ZeroVector;

	/** FOR A CLOT. */
	ECataclysmVoidClot Clot = ECataclysmVoidClot::Stays;

	/** FOR A CLOTH: it dips as something heavy lands on it. Else it is drawn to its middle from its edge, and the light goes out as the folds run in. */
	bool bDips = false;

	/** FOR A LENS: it only bends what is behind it, round a clot, and draws no disc of dust. `LengthCm` is how wide the clot is. */
	bool bBendsAlone = false;

	/** FOR A PAGE: it is the dark place it leaves and not the page. */
	bool bBed = false;

	/** FOR A MOUTH, from 0 to 1: how far it stays shut. At 1 only its lips move. */
	float Shut = 0.0f;

	/** How far round a tear runs, in degrees, as a lying arc with its middle at `Toward` and its nearest point at `At`. At 0 it is straight. */
	float RoundDegrees = 0.0f;

	/** FOR STONES: they are crumbs of the floor that run once into Crush's fist, and are in it `HangsSeconds` before their time ends. Else a hole draws them in. */
	bool bShrinks = false;

	/** FOR A BALL AND ITS LENS: it ends. The ball swells from `LengthCm` to `SizeCm` and is pulled into nothing in `Seconds`; its lens, whose `LengthCm` is
	 *  how wide the ball swells and whose `SizeCm` twice how far its ripple runs, lasts `EndsLongerSeconds` longer, for a point of light and that ripple.
	 *  Else a ball flies as wide as `SizeCm`, and its lens knows by `LengthCm` how wide the ball in it is. */
	bool bEnds = false;
	static constexpr float EndsLongerSeconds = 0.14f;

	/** FOR A BALL AND ITS LENS THAT END BEFORE A BODY (the Staff's basic attack): its point shines two and a half times as long, and all the lens draws is as much
	 *  larger or smaller as its ripple is than `RippleMadeCm`, so that it is as large on the screen however much nearer to the camera it stands. */
	bool bBeforeABody = false;
	static constexpr float RippleMadeCm = 135.0f;

	/** FOR A LENS: it is Crush's own pressed space, as wide as the blow, that shrinks to a black core of `LengthCm` and hangs there for the last `HangsSeconds` of its time. */
	bool bDark = false;
	static constexpr float HangsSeconds = 0.2f;

	/** FOR A HOLE: slime on the floor runs to it, ends at its rim and pours down its wall (Gravity Well). Its edge is then the one the floor's streams know
	 *  (`STREAMS` in `tools/generate_hurting_floor.py`), and so wide: 44 of 100 of the ground, 150 to 320 cm. */
	bool bSlimePoursIn = false;
	static constexpr float SlimePoursIn = 5.0f;

	/** FOR A TEAR: it is the hole in a face where an eye was: black, with one thin violet line round it. */
	bool bOfAnEye = false;

	/** FOR DRIPS: they are drops that fall `LengthCm` deep, one after the other, and no strands that hang. */
	bool bFalls = false;

	/** FOR AN ARM OUT OF A BODY: it winds as little to the side and up as it ever does WHILE THE BLOW LANDS, so that it is seen to have hold of the one it was sent to.
	 *  Any other winds as it happens to, by up to an eleventh of its length. */
	bool bHitsTrue = false;

	/** WHICH HALF OF A SACK THIS IS: 0 it rises, 1 it closes, 2 both. The blow falls between the two. */
	int32 SackHalf = 0;

	/** WHICH OF THE THREE BUNDLES OF SHARDS THIS IS, from 1: its root is at `At` and it points at `Toward`. At 0 it is all three round `At`. */
	int32 OnlyBundle = 0;
};

/** THE VOID'S FORMS AS A LOOK MADE OF MODELS: which files each has, and where and which way round it stands. What a look can do while it lives,
 *  and when it ends, is `ACataclysmModelLook`'s. Their materials are made by `tools/generate_void_forms.py`. */
struct CATACLYSM_API FCataclysmVoidForms
{
	/**
	 * THE ONE FUNCTION THAT SHOWS THEM. Null, and nothing drawn, when none of the forms asked for is built or their files are not here yet;
	 * a form that is not there is left out and the others are drawn.
	 *
	 * @param User   whose skill it is, or the trap or gadget that casts it
	 * @param Holds  what they move with, a struck enemy or a hand for example; without it they stay where they are
	 */
	static ACataclysmModelLook* Show(const AActor& User, TConstArrayView<FCataclysmVoidFormAsk> Asks, const FCataclysmModelHold& Holds = {});

	/** Out of the floor round `At`, for a form that is wide and lies on it: read once at four places so far from it. A side on which the floor does not rise or fall evenly (a
	 *  step, a trench) says nothing, and of two that differ the flatter one counts. Straight up where there is no floor. */
	static FVector FloorFaces(const UWorld& World, const FVector& At, double FarCm);
	/** THE CLOTH IS DRAWN UNDER EVERYTHING ELSE THAT IS SEE-THROUGH, the flames and the smoke of burning ground and the low fog too: it lays the picture of the floor over the floor, and in
	 *  that picture there is nothing see-through. */
	static constexpr int32 ClothOrder = -14;

	/** The files these forms are drawn with, for `FCataclysmReadyAssets`; none for a form that is not built. */
	static TArray<FString> FilesOf(TConstArrayView<ECataclysmVoidForm> Forms);

	/** The way from the ground to the game's camera, level. Its usual one when there is no camera. */
	static FVector TowardTheCamera(const UWorld& World);

	/** Which way round an eye stands at this place that looks at that one, for one that turns while it lives. */
	static FQuat EyeLooks(const UWorld& World, const FVector& At, const FVector& Toward);

	/** A place for an eye at `At` to look at so that the whole of its iris is seen: its material turns it up by `EyeLooksUpDegrees` more (`LIDS`). */
	static FVector SeenByTheCamera(const UWorld& World, const FVector& At);
	static constexpr float EyeLooksUpDegrees = 16.0f;

	/** THE END OF THREADS THAT WAS TORN OUT begins to be drawn in so long after they came, and is at `Toward` so long before they end, slowly at first and then
	 *  faster and faster, as the square of the time (`PULL`). For what hangs on that end. */
	static constexpr float ThreadsHoldSeconds = 0.14f;
	static constexpr float ThreadsInBeforeEndSeconds = 0.12f;

	/** How far from the middle of a body an arm of this thickness stands that grips it. `BEND` in `tools/generate_void_forms.py` counts on it. */
	static float GripsFromCm(float GripsCm, float SizeCm)
	{
		return GripsCm + 1.2f * SizeCm;
	}

	/** The model of a form, or null for one that is not built. */
	static const TCHAR* ModelOf(ECataclysmVoidForm Form);
};
