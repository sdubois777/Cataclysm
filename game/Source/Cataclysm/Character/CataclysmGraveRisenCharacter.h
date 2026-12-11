// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "CataclysmGraveRisenCharacter.generated.h"

/**
 * One of the Risen: an undead the Death arena's active headstones raise from their graves. Slice 2b of the Death boss,
 * `docs/Proposal_Death_Cataclysm_Boss.md`, the Risen's row of the attack table; the coordinating session accepted the
 * plan on 2026-12-10. The dungeon game mode raises them (`ACataclysmDungeonGameMode::RaiseFromTheGrave`), and the rule
 * with no world -- when, how many and what each is worth -- is `FCataclysmGraveRisen`.
 *
 * NOT "ACataclysmRisenCharacter": "Risen" already names the risen Imps (`UCataclysmRisenImps`) and a creature brought
 * back by a Lich (`bRisenFromTheDead`). Neither is this.
 *
 * ITS HEALTH AND ITS HIT ARE SHARES OF THE BOSS, read when it is raised and written by the game mode: 0.5% of the boss's
 * maximum health and 40% of the boss's attack damage, which is one ordinary hit of the boss
 * (`AttackPercentOfOwnDamage` is 100). It walks at 4 m a second and strikes every 1.5 s. No abilities; it carries no
 * modifiers and its death pays nothing (`bDiesUnpaid`, set as it is raised).
 *
 * THE LICH'S BODY FOR NOW, as the proposal says: its mesh, its walk, idle, hit and death clips. THE SWING IS `Attack4`,
 * A LABELLED JUDGEMENT the coordinating session accepted: the pack's five attack clips are named only `Attack1` to
 * `Attack5` and which is a swing was never seen; `Attack4` (1.000 s) is the only one shorter than the 1.5 s between
 * strikes. Its blow lands at `SwingStrikeSeconds`, half the clip, also a judgement. The owner is to watch the five clips
 * once the Risen are playable. The Lich pack is gitignored, so outside the main checkout it keeps the placeholder.
 *
 * NO ARCHETYPE ROW: its figures are set in code, and a load puts it back by the game mode's tag
 * (`ACataclysmDungeonGameMode::ClassToRestore`), never by its row, so `FCataclysmSaveApply`'s map of rows leaves its
 * class out, as it leaves out the floor sources.
 */
UCLASS()
class CATACLYSM_API ACataclysmGraveRisenCharacter : public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmGraveRisenCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void AttackTarget(AActor* Target) override;
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(class UAnimSequence* Clip) override;
	virtual float DesignedSecondsBetweenAttacks() const override;

	/** The swing clip, from the Lich's folder: a judgement, see the class comment. */
	static const TCHAR* SwingAnimationName;
	/** Seconds into `Attack4` (1.000 s) at which its blow lands: half the clip, a judgement. */
	static constexpr float SwingStrikeSeconds = 0.5f;

	/**
	 * Loads the Lich's body and clips. False, keeping the placeholder, where the Lich pack is absent. Public so a test can
	 * call it on a creature in a world that has not begun play.
	 */
	bool ResolveBody(bool bIncludeAnimation = true);

	/** The rate the last swing's clip played at; 0 when none played, which the strike reads as the authored speed. */
	float LastSwingRate() const { return LastPlayedRate; }

	/**
	 * While the Harvest draws it to the bier it attacks nothing (slice 3a), and while it climbs out of its grave it does
	 * nothing hostile either (slice 3c, G6).
	 */
	virtual bool TakesNoHostileAction() const override
	{
		return bDrawnToTheBier || bClimbing || Super::TakesNoHostileAction();
	}

	/**
	 * CLIMB OUT OF THE GRAVE: put it `FCataclysmOpenGrave::ClimbDepthCm` below `StandingZ` with its walking switched off,
	 * to rise to `StandingZ` over `FCataclysmOpenGrave::ClimbSeconds` (slice 3c, G6). It can be struck throughout.
	 */
	void BeginTheClimb(double StandingZ);

	/** Steps the climb by `Seconds`: raised to its depth at that point, and ended when it is done. Its `Tick` calls it. */
	void StepTheClimb(float Seconds);

	/**
	 * Ends the climb now: at its standing height, walking again unless the Harvest is drawing it or it is dead. The Harvest
	 * calls it when it draws a climbing Risen (G9), and a test may.
	 */
	void EndTheClimb();

	/** Whether it is still climbing out of its grave. */
	bool IsClimbing() const { return bClimbing; }

	/** Seconds since its climb began. */
	float ClimbedSeconds() const { return ClimbSeconds; }

	/** While it climbs, where it will stand, so a save made then loads it standing (G7). */
	virtual FVector LocationToSave() const override;

	/**
	 * Whether the boss's Harvest is drawing it to the bier: set and cleared by `ACataclysmGraveGatekeeperCharacter`,
	 * which moves it. Its own walking is switched off for as long.
	 */
	bool bDrawnToTheBier = false;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> IdleAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> JogAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> SwingAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<class UAnimSequence> CurrentLoopingAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotEndsAtSeconds = 0.0f;

	float LastPlayedRate = 0.0f;

private:
	bool bClimbing = false;
	float ClimbSeconds = 0.0f;
	double ClimbStandingZ = 0.0;

	void UpdateLoopingAnimation();
	float PlayOneShot(class UAnimSequence* Animation);
};
