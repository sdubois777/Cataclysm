// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"

#include "CataclysmSwingBand.generated.h"

class UNiagaraSystem;

class UAnimMontage;
class USkeletalMeshComponent;

/**
 * A SWING IS ONE BAND ALONG THE BLADE'S PATH (`docs/Skill_Looks.md`), and its front is where the weapon's tip is seen.
 *
 * Until 2026-12-31 a swing was an effect played when the blow landed, a set time after the movement began. That is after the blade's fast
 * part has begun (0.07 s at the speed the Sword's cut was made at), and it knew nothing of the clip's speed, which a fast attack plays at up
 * to two and a half times.
 *
 * WHAT IS MEASURED AND WHAT IS DRAWN, both outside the engine. `tools/swing_bands.py` reads each clip's key poses: between which seconds of
 * the clip its blade is fast, and where its tip is at each moment between; from that it lays a strip of mesh in the body's own space.
 * `tools/swing_sheet.py` draws 16 moments of the band, 0.01875 s apart, each ROUND ITS FRONT. `tools/generate_swing_bands.py` builds the
 * strips and the material in the editor.
 *
 * WHAT THE GAME DOES: one of the player's two components wears the strip, and is told each picture which moment to show and HOW MUCH OF ITS
 * WAY THE WEAPON'S TIP HAS GONE AS IT IS SEEN (its angle from above round the strip's own axis): the first and the third of its own numbers
 * (custom primitive data), which cost two messages to the drawing thread a picture and no material of its own. The material lays the moment's picture
 * so that its front is at that place. `Cataclysm.SwingBand 0` shows none, for measuring what they cost.
 *
 * WHY THE SEEN TIP AND NOT THE CLIP'S TIME (the film of 2026-12-31): a clip blends in from the stance for its first tenths of a second, so
 * the blade seen is not yet where the clip's time says, and the band stood 40 degrees ahead of it; and the nearest of sixteen drawn moments
 * is up to 22 degrees from a tip that turns up to 51 degrees in one picture. The sheet's clock stays for how the band tears and ends.
 */
struct CATACLYSM_API FCataclysmSwingBand
{
	const TCHAR* Name;
	/** The clip whose blade it follows. */
	const TCHAR* Clip;
	/** The seconds of the clip between which its blade is fast. */
	float BeginsAt;
	float EndsAt;
	/** How far its outer edge runs. */
	float LengthCm;
	/** Where its tip is, seen from above, when the fast part begins (degrees to the left of straight ahead), and how far it turns from there. */
	float FromDeg;
	float TurnsDeg;
	/** How many equal steps of the fast part's time `Share` is told at. `STEPS` of `tools/swing_bands.py`. */
	static constexpr int32 Steps = 16;
	/** How much of its turn the clip's own tip has made at each of them: 0 at the first, 1 at the last, never less than before. */
	float Share[Steps + 1];

	/** How long a band is seen, and how many moments of it are drawn: `LASTS` and `MOMENTS` of `tools/swing_sheet.py`. */
	static constexpr float LastsSeconds = 0.30f;
	static constexpr int32 Moments = 16;
	/** This long after the blade became fast the flecks are thrown: its front has then reached the part of the band they fly off. */
	static constexpr float FlecksAfterSeconds = 0.03f;
	/**
	 * The tip is read only when it is at least this far from the strip's axis, seen from above (in the strip's own cm). A weapon held
	 * close before the body, as in the stance a clip blends in from, has an angle that says nothing of the stroke.
	 */
	static constexpr float ReadFromCm = 55.0f;
	/**
	 * The seen tip is taken no further than this much of the way beyond the clip's own tip. A blade that is still blending in, or is
	 * slowed, LAGS its clip; a reading far ahead of it is the weapon lying across the body before the stroke, and the band would jump there.
	 */
	static constexpr float LeadsTheClipAtMost = 0.12f;

	static TConstArrayView<FCataclysmSwingBand> All();
	static const FCataclysmSwingBand* Named(const TCHAR* Name);

	/** How much of its turn the clip's own tip has made this long after the fast part began. */
	float ShareAt(float Seconds) const;
	/** How long after the fast part began the clip's own tip has made this much of its turn: the other way round. */
	float SecondsAtShare(float OfTheTurn) const;
	/** How much of the turn a tip at this place of the strip's own space has made: its angle from above, counted on from the turn's
	 *  middle without a jump. Below nought before the beginning, above one beyond the end. */
	float ShareOfTip(const FVector& TipOnStrip) const;

	/**
	 * How much of its way the front has gone after one more picture. Never back, and at most all of it.
	 *
	 * @param Before      until now
	 * @param ClipSeconds where the clip is, or below nought when it plays no longer (the front then stays)
	 * @param Seen        how much of the way the weapon's tip has gone as it is seen, or below nought when it cannot be read: the clip's
	 *                    own tip is taken then, as it was until 2026-12-31
	 */
	float FrontAfter(float Before, float ClipSeconds, float Seen) const;

	/**
	 * The band's own time after one more picture, counted from the moment its blade became fast: the sheet's clock, by which it tears.
	 *
	 * WHILE THE BLADE IS IN ITS FAST PART it is the time at which the clip's tip is where the front is, so the moment drawn is the one
	 * whose front is nearest; in the picture in which the clip passes that part's end it is at that end; from then on, and when the clip was
	 * broken off, it goes on in the world's seconds. It never goes back.
	 *
	 * @param Before       its time until now
	 * @param ClipSeconds  where the clip is, or below nought when it plays no longer
	 * @param DeltaSeconds the world's time since the last picture
	 * @param Front        how much of its way the front has gone (`FrontAfter`)
	 */
	float SecondsAfter(float Before, float ClipSeconds, float DeltaSeconds, float Front) const;

	/** Which moment of the sheet is drawn for this time, counted in its cells: the first for one step after the beginning. */
	static float CellAt(float Seconds) { return Seconds * Moments / LastsSeconds - 1.0f; }

	/**
	 * What the material is told to show at this time: `cell_shown` of `tools/swing_sheet.py`.
	 *
	 * WHILE THE FRONT RUNS, ONE MOMENT AND NOT TWO MIXED. The material mixes the two moments on either side of a number that is not whole, and
	 * a mix of two neighbours is two fronts half seen, a hand apart, and a hard edge drawn twice. After the blade's fast part nothing moves
	 * any more, and what thins is mixed from one moment to the next.
	 */
	float CellShownAt(float Seconds) const
	{
		return Seconds < EndsAt - BeginsAt ? FMath::FloorToFloat(CellAt(Seconds) + 0.5f) : CellAt(Seconds);
	}
};

/** Which skill's swing wears which band and sheet. A skill that is not here shows none. */
struct CATACLYSM_API FCataclysmSwingLook
{
	const TCHAR* SkillRow;
	const TCHAR* Band;
	const TCHAR* Strip;
	const TCHAR* Material;
	/**
	 * WHAT FLIES OFF THE BAND, sprites: an effect made for a cut from the right, 145 cm out, with the one who strikes at its middle (+X ahead).
	 * It is put at the band and not where a skill's `Way` row would put it: at this height over the feet, where this cut's band runs, as wide
	 * as the band whatever the skill's reach, and for a cut from the left with left and right changed, so that nothing of it is turned over.
	 */
	const TCHAR* Flecks;
	float FlecksHighCm;
	bool bFromTheLeft;

	static TConstArrayView<FCataclysmSwingLook> All();
	/** The look of this skill's movement with this clip, or null. */
	static const FCataclysmSwingLook* Find(FName SkillRow, const TCHAR* ClipPath);
	/** Whether any movement of this skill shows a band. */
	static bool HasFor(FName SkillRow);
	/** The files this skill's bands are in, to be loaded ahead with its other files. */
	static TArray<FString> FilesOf(FName SkillRow);
};

/** One band while it is seen. A player has two, so that the one still thinning is not cut off by the next blow. */
UCLASS()
class CATACLYSM_API UCataclysmSwingBandComponent : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UCataclysmSwingBandComponent();

	/**
	 * Shows the band of the movement just begun on this body. False, and nothing is shown, when this skill's swing has none with this clip or
	 * its files are not loaded yet.
	 *
	 * @param Montage     what plays the clip, whose position is the clip's seconds
	 * @param bLeft       the left hand strikes: the body's pose is mirrored, and so is the strip
	 * @param Weapon      what the striking hand holds, or null: its tip is read each picture
	 * @param TipOnWeapon the tip in the weapon's own space (`TipOf`)
	 *
	 * THE FIGURE'S SIZE HAS NO WORD HERE: the strip hangs on `Body` and is scaled with it, so a body of another height, which is that
	 * mesh scaled, has a band of its size. A scale given here as well would count it twice.
	 */
	bool Begin(FName SkillRow, const TCHAR* ClipPath, USkeletalMeshComponent* Body, const UAnimMontage* Montage, bool bLeft,
			   const USceneComponent* Weapon = nullptr, const FVector& TipOnWeapon = FVector::ZeroVector);

	/** The end of a weapon's model that is farther from where the hand holds it, in the model's own space: its tip.
	 *  @param Model     the model's own box
	 *  @param InTheHand how the model lies on the hand's socket (the weapon component's relative transform) */
	static FVector TipOf(const FBox& Model, const FTransform& InTheHand);

	/** One picture on, the weapon's tip read where it is seen now. The component's own tick calls this. */
	void Advance(float ClipSeconds, float DeltaSeconds);
	/** One picture on. `ClipSeconds` and `Seen` as `FCataclysmSwingBand::FrontAfter` takes them. */
	void AdvanceSeeing(float ClipSeconds, float DeltaSeconds, float Seen);
	/** How much of the band's way the weapon's tip has gone as it is seen now; below nought when there is no weapon or its tip is too
	 *  near the strip's axis to be read. */
	float SeenShare() const;

	bool ShowsABand() const { return Band != nullptr; }
	/** Whether this blow's flecks have been thrown; they are thrown once. */
	bool HasThrownItsFlecks() const { return bFlecksThrown; }
	/** The effect thrown off this blow's band, and where on the strip and how large: kept here because an editor without a renderer, which is
	 *  what the tests run in, hangs no effect on anything (`UNiagaraFunctionLibrary`, `FApp::CanEverRender`). Null before, and without flecks. */
	const UNiagaraSystem* FlecksThrown() const;
	FVector FlecksThrownAt() const { return FlecksAt; }
	FVector FlecksThrownScale() const { return FlecksScale; }
	/** How the effect is turned on the strip: its +X where the tip is when the fast part begins. */
	float FlecksThrownYaw() const { return FlecksYaw; }
	const FCataclysmSwingBand* ShownBand() const { return Band; }
	float ShownSeconds() const { return Seconds; }
	/** How much of its way the front has gone: what the material is told as the strip's third number. */
	float ShownFront() const { return Front; }
	/** After the blade's fast part it lies where it was drawn, and turns no more with the body. */
	bool LiesInTheWorld() const { return bLiesInTheWorld; }

	/** Which of the component's own numbers the material reads: `MOMENT_INDEX`, `STRENGTH_INDEX` and `FRONT_INDEX` of
	 *  `tools/generate_swing_bands.py`. */
	static constexpr int32 MomentIndex = 0;
	static constexpr int32 StrengthIndex = 1;
	static constexpr int32 FrontIndex = 2;
	/** Among what is seen through, the band is drawn where a skill's effects are (before the warnings on the floor,
	 *  `CataclysmEnemyVisuals.h`), and what flies off it and its dust one step under it: the dust lies under the slivers. */
	static constexpr int32 SortsAt = -10;
	static constexpr int32 DustSortsAt = -11;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void End();
	void ThrowTheFlecks();

	const FCataclysmSwingBand* Band = nullptr;
	const FCataclysmSwingLook* Look = nullptr;
	bool bFlecksThrown = false;
	TWeakObjectPtr<const UNiagaraSystem> ThrownFlecks;
	FVector FlecksAt = FVector::ZeroVector;
	FVector FlecksScale = FVector::OneVector;
	float FlecksYaw = 90.0f;
	TWeakObjectPtr<USkeletalMeshComponent> OnBody;
	TWeakObjectPtr<const UAnimMontage> Playing;
	/** The clip was broken off, or is gone: its position counts no longer for this band, whatever it does while it blends out. */
	bool bBrokenOff = false;
	TWeakObjectPtr<const USceneComponent> Blade;
	FVector TipOnBlade = FVector::ZeroVector;
	float Seconds = 0.0f;
	float Front = 0.0f;
	/** The most the seen tip was ahead of the clip's own and behind it (shares of the turn), and in how many pictures it was read. */
	float SeenLed = 0.0f;
	float SeenLagged = 0.0f;
	int32 TipsRead = 0;
	bool bLiesInTheWorld = false;
};
