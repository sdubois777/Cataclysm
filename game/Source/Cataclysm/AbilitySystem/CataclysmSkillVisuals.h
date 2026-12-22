// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UFXSystemAsset;
class UFXSystemComponent;

/** When in a skill's use an effect of its own is drawn. */
enum class ECataclysmVisualMoment : uint8
{
	/** Where the user stood as the skill took it away. */
	Leave,
	/** Along the line from where it began to where it went. */
	Way,
	/** Where the user came out. */
	Arrive,
	/** On what a blow of it struck; for a buff, on the user each time the buff pays out. */
	Hit,
	/** On the user's body for as long as the skill lasts. */
	While,
};

/** Which of the skill's own figures an effect is drawn as large as. */
enum class ECataclysmVisualSize : uint8
{
	/** The radius the skill strikes in, from the middle to the edge. */
	Radius,
	/** The length of the line it is drawn along. */
	Length,
	/** The height of the body it is drawn on. */
	Body,
};

/** One effect of one skill. The rows are in `CataclysmSkillVisuals.cpp`. */
struct FCataclysmSkillVisual
{
	/** The row of `game/Data/WeaponSkills.csv`. */
	const TCHAR* SkillRow;
	ECataclysmVisualMoment Moment;
	/** The effect's asset path. */
	const TCHAR* Path;
	ECataclysmVisualSize Size;
	/** How large the effect is at scale one, measured as `Size` says, in centimetres. */
	float MadeSizeCm;
	/** How many of it may play at once, over every user. The oldest ends when one more begins. */
	int32 MostAtOnce;
};

/** Where one moment of a use happens, and the figures its effects are sized by. All in centimetres. */
struct FCataclysmVisualPlace
{
	/** Where it is drawn, or where the line begins. */
	FVector At = FVector::ZeroVector;
	/** What it faces, and where the line ends. The same as `At` when it faces nothing. */
	FVector Toward = FVector::ZeroVector;
	float RadiusCm = 0.0f;
	/** How wide the skill strikes, in degrees; 0 for a skill that has no arc. */
	float AngleDegrees = 0.0f;
	/** The body it is drawn on, or null. */
	const AActor* Body = nullptr;
};

/**
 * THE EFFECTS A SKILL HAS OF ITS OWN, in place of the burst and the swing every skill draws. Begun 2026-12-22 with the
 * Demonic Dagger's five as a sample.
 *
 * ALL OR NOTHING FOR ONE SKILL. A skill draws these only when every effect its rows name loads. The bought pack's files
 * are not in git, so a checkout without the pack draws what it drew before (`UCataclysmCastEffect`,
 * `UCataclysmStrikeEffect`), and so does every skill with no row here.
 *
 * THE PACK'S EFFECTS ARE PLAYED AS THEY ARE. Its licence is why: nothing here opens or changes one. Only the
 * settings the pack offers from outside are set.
 */
struct CATACLYSM_API FCataclysmSkillVisuals
{
	/** Every row of the table. */
	static TConstArrayView<FCataclysmSkillVisual> Table();

	/** Whether this skill draws effects of its own: it has rows, and each one's effect loads. */
	static bool HasOwn(FName SkillRow);

	/** How many times its made size an effect is drawn, 1 when the place gives no figure for it. */
	static float ScaleFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place);

	/** How much of a turn a sweep covers, 0 to 1. 0 for every other effect, and where the skill has no arc. */
	static float SweepFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place);

	/** Which way an effect is turned: toward what the place faces, or as the user stands when it faces nothing. */
	static FRotator FacingFor(const FCataclysmSkillVisual& Visual, const FCataclysmVisualPlace& Place, float UserYaw);

	/**
	 * Draws a skill's effects of one moment. Nothing when `HasOwn` is false. `Moment` must not be `While`, which
	 * `BeginLasting` draws.
	 */
	static void Play(const AActor* User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType,
					 const FCataclysmVisualPlace& Place);

	/** Puts a skill's `While` effects on the user's body. The caller ends them with `EndLasting`. */
	static TArray<TWeakObjectPtr<UFXSystemComponent>> BeginLasting(AActor* User, FName SkillRow, FName DamageType);

	/** Lets each fade out, and empties the list. */
	static void EndLasting(TArray<TWeakObjectPtr<UFXSystemComponent>>& Lasting);

	/** One effect asked for. Kept for tests: the harness has no rendering device, so none is ever made there. */
	struct FAsked
	{
		FName SkillRow;
		ECataclysmVisualMoment Moment = ECataclysmVisualMoment::Leave;
		const TCHAR* Path = nullptr;
		FVector At = FVector::ZeroVector;
		FVector Toward = FVector::ZeroVector;
		float Scale = 1.0f;
		/** How much of a turn a sweep was told to cover, and which way the effect was turned. */
		float Sweep = 0.0f;
		float Yaw = 0.0f;
		FName DamageType;
	};

	/**
	 * FOR TESTS ONLY. While one of these lives, every effect counts as loaded or as missing, as it was told, whatever
	 * is on disk, and `Asked` collects what was asked for.
	 */
	struct CATACLYSM_API FScopedTestAnswer
	{
		explicit FScopedTestAnswer(bool bEveryEffectLoads);
		~FScopedTestAnswer();
		TArray<FAsked> Asked;
	};
};
