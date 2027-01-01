// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACharacter;
class USkinnedMeshComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;

/**
 * WHAT A SKILL DOES TO THE LOOK OF A BODY ITSELF, which no particle can: a copy of it made of embers, a copy that falls to ash,
 * and a thin glow on its outline. Begun 2026-12-22 with the Demonic Dagger. The materials are our own
 * (`tools/generate_body_materials.py`), and take their time from the world's clock, so nothing here ticks.
 *
 * Asked only for a skill that draws effects of its own (`FCataclysmSkillVisuals::HasOwn`).
 */
struct CATACLYSM_API FCataclysmSkillBodies
{
	/**
	 * Echo: `On` shows a copy of `Of` made of embers, in the pose it has now. Null when the body has no mesh.
	 * OF A FIGURE OF THE PLAYER'S OWN IT IS THE WHOLE PERSON (`CataclysmPlayerFigure::CopyOf`): what is given back is the copy's
	 * body, and its head, hair and clothes hang on it and move with it. `TakeAway` takes all of it away.
	 */
	static USkinnedMeshComponent* StandIn(AActor& On, const ACharacter& Of, FName DamageType);
	/** Takes a copy that `StandIn` or `FormAgain` gave away again, with every mesh that hangs on it. Nothing for null. */
	static void TakeAway(USkinnedMeshComponent* Copy);

	/** Whether this skill's own look of the mark it leaves (`Mark`) shows the user itself, so that no copy of embers stands there. */
	static bool LeavesItsOwnFigure(FName SkillRow);

	/** Whether what lodges in an enemy is a figure of this skill's own (`Buried`), so that no copy of the weapon is drawn in the body. */
	static bool BuriesItsOwnFigure(FName SkillRow);

	/** Whether the user leaves their own body for as long as this skill's walk lasts: it is not drawn, and the skill's own rows show what goes in its place. */
	static bool LeavesTheBody(FName SkillRow);

	/** Whether the user of this skill falls to ash where it leaves. */
	static bool FallsToAsh(FName SkillRow);

	/** Whether whom a row of this skill's pushes is knocked over backward and slides on its back (`FCataclysmBodySlide::Tip`): Whip Swing's boots. */
	static bool KicksOffTheirFeet(FName SkillRow);

	/** A copy of `Of` that stands with its middle at `At` and falls to ash within `AshSeconds`. Null as `StandIn`. */
	static AActor* FallToAsh(const ACharacter& Of, const FVector& At, FName DamageType);

	/** Whether the user of this skill is pulled into the floor where it leaves (the Void Whip's Dragged Under). */
	static bool SinksAway(FName SkillRow);

	/**
	 * A copy of `Of` as it looks and stands now, with what it holds, its middle at `At`, that is pulled straight down through the floor within
	 * `SinkSeconds`, faster and faster. It meets nothing and strikes nothing. Null when the body has no mesh.
	 */
	static AActor* SinkAway(const ACharacter& Of, const FVector& At);
	static constexpr float SinkSeconds = 0.45f;

	/**
	 * A FIGURE OF EMBERS THAT MAKES THE USER'S OWN MOVEMENT FOR THIS SKILL TOWARD ANOTHER PLACE, where the user stands, and falls to ash as
	 * it ends: the copy a dungeon's Echo Chamber makes of a skill (2026-12-23). The user's body neither turns nor moves for it.
	 * Null when the body has no mesh or the skill no clip.
	 * AND A SHADOW'S OWN ATTACK (`ACataclysmShadowImage`), at the place where that stands: `At`. Not `bOfEmbers`, it looks as the user does.
	 * `WithinSeconds` when it has less time than `GhostSeconds`: a clone swings as often as its maker, and is done before it swings again.
	 */
	static AActor* Ghost(const class ACataclysmPlayerCharacter& Of, const FVector& Toward, FName SkillRow, FName DamageType,
						 const FVector* At = nullptr, bool bOfEmbers = true, float WithinSeconds = 0.0f);
	static constexpr float GhostSeconds = 0.9f;
	static float GhostStandsFor(float WithinSeconds);

	/** How long after such a figure appears it strikes, so that the copy's blow falls then. Nought when there is none to strike. */
	static float GhostStrikesInSeconds(const class ACataclysmPlayerCharacter& Of, FName SkillRow, float WithinSeconds = 0.0f);

	/** Whether the user is drawn. A blink that flies hides what it wears and holds, and shows it again: only what was drawn before. */
	static TArray<TWeakObjectPtr<UPrimitiveComponent>> Hide(const ACharacter& Body);
	static void Show(TArray<TWeakObjectPtr<UPrimitiveComponent>>& Hidden);

	/** A copy of `Body` on itself that forms out of ash within `Seconds`, from the feet up. Null as `StandIn`. */
	static USkinnedMeshComponent* FormAgain(ACharacter& Body, FName DamageType, float Seconds);

	/** Whether this skill lays a glow on its user for as long as it lasts. */
	static bool Heats(FName SkillRow);

	/** The glow begins, or flares when it is there: strong for half a second and thin afterwards. */
	static void Heat(const ACharacter& Body, FName DamageType);

	/** The glow is taken off. */
	static void EndHeat(const ACharacter& Body);

	/**
	 * How a skill heats the weapon in the hand: from the swing's beginning to its blow the striking end begins to glow, and it cools within
	 * `CoolsInSeconds`. `White` is how far the glow goes beyond the damage type's own colour, from nought to one.
	 */
	struct FWeaponHeat
	{
		const TCHAR* SkillRow;
		float White;
		/** How much of the weapon glows, from its striking end, as a part of its length from the hand on. */
		float Part;
		/** Whether it stays hot for as long as the skill lasts and is then ended by the skill. */
		bool bForAsLongAsItLasts;
		/** From the middle of the blade to its edge in cm, for a blade that is turned to ash and glows along its edges alone. Nought is hot metal. */
		float AshCm = 0.0f;
		/** A blade: all of its hot part glows, dull red, then the colour, then pale. Without it the heat shows as thin lines on dark iron, as a hammer's head does. */
		bool bWholeBlade = false;
	};
	static const FWeaponHeat* WeaponHeatOf(FName SkillRow);

	/**
	 * The weapon begins to glow and is at its hottest after `BlowInSeconds`. Nothing for a body with no weapon in its hand.
	 * A GLOW THAT LASTS AS LONG AS ITS SKILL COMES BACK when a shorter one laid over it has cooled (Molten Cleave during Burning Wrath).
	 * `HeldFor` is the skill whose hand holds the weapon, when that is another than the row that says how hot it gets (`AnyStrike`).
	 * @return the glow. For one that lasts THE CALLER KEEPS IT ALIVE until it cools it: while another lies over it nothing else holds it.
	 */
	static class UMaterialInstanceDynamic* HeatWeapon(const ACharacter& Body, FName SkillRow, FName DamageType, float BlowInSeconds,
													  FName HeldFor = NAME_None);

	/**
	 * The same glow on the model of a weapon that is in nobody's hand: one that stands in the ground or in an enemy. `StrikingPart` is where that
	 * lies in the model's own space (`UCataclysmWeaponMeshes::StrikingPart`), and `Part` how much of its length glows. The model keeps it.
	 */
	static class UMaterialInstanceDynamic* HeatAModel(UStaticMeshComponent& Model, const FVector& StrikingPart, float Part, float White,
													  FName DamageType, float HottestInSeconds, bool bWholeBlade = false);

	/** The edges of a blade of ash flare up now and fade within half a second. `Glow` is what `HeatWeapon` gave back. */
	static void FlareUp(class UMaterialInstanceDynamic& Glow, const UWorld& World);

	/** What `HeatAModel` laid on it cools from now on. */
	static void CoolAModel(const UStaticMeshComponent& Model);

	/**
	 * What glows in either hand cools now: a skill that lasted has ended, or its blow has been given up. With `Only`, that glow and no
	 * other; one that another lies over does not come back.
	 */
	static void CoolWeapon(const ACharacter& Body, const class UMaterialInstanceDynamic* Only = nullptr);

	/** What `Body` holds in its right hand, or in its left when that is the hand that strikes with this skill; or null. A fist weapon is WORN and has no
	 *  blade to heat, throw or strike with: its skills show themselves on the bare hand, as they did when it was not drawn (2026-12-31). */
	static UStaticMeshComponent* WeaponInTheHand(const ACharacter& Body, FName SkillRow = NAME_None);

	/** Where along the weapon's own up axis its striking end lies, from the hand. Negative for one that is held upside down. */
	static float StrikingEndCm(const UStaticMeshComponent& Weapon);

	static constexpr float CoolsInSeconds = 0.45f;

	static constexpr float AshSeconds = 0.8f;

	/** The materials. */
	static constexpr const TCHAR* EmbersPath = TEXT("/Game/Effects/Materials/M_FX_BodyEmbers.M_FX_BodyEmbers");
	/** The embers' form for hair made of cards. `CataclysmPlayerFigure::ForCards` finds it by this name, so it is loaded with the embers. */
	static constexpr const TCHAR* EmbersOnCardsPath = TEXT("/Game/Effects/Materials/MI_FX_BodyEmbers_Cards.MI_FX_BodyEmbers_Cards");
	static constexpr const TCHAR* WeaponHeatPath = TEXT("/Game/Effects/Materials/M_FX_WeaponHeat.M_FX_WeaponHeat");
	static constexpr const TCHAR* HeatPath = TEXT("/Game/Effects/Materials/M_FX_BodyHeat.M_FX_BodyHeat");
};
