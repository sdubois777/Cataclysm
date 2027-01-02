// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Character/CataclysmAbominationMoves.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "CataclysmAbominationBody.generated.h"

/**
 * The Cursed Abomination's body and how it moves, which its two fights share: the lair's (`ACataclysmAbominationCharacter`)
 * and the graveyard's (`ACataclysmGraveGatekeeperCharacter`). The attacks are theirs.
 *
 * IT IS A GATEKEEPER BY ITS ROW, as the Watcher is, so each of its fights is as strong as it was and every rule that asks for
 * a floor's boss finds it.
 *
 * TWO POSTURES: on all its arms until it has risen, then upright. IT IS HELD while it gets up, rises or roars
 * (`IsBusyWithItsBody`): it stands and begins nothing. What comes due while an attack runs is
 * done right after it, one after the other (`StepItsPosture`).
 *
 * THE ACTOR KEEPS ITS SIZE AND ONLY THE BODY GROWS. Its core stays 48 cm wide, so a headstone never holds it fast, and no
 * reach of its attacks grows with it.
 *
 * WHILE ITS OWN FILES ARE MISSING it wears the Gatekeeper's body at its own height, with that body's clips
 * (`FCataclysmAbominationMove::EStandIn`). The rules run by the table either way.
 */
UCLASS(Abstract)
class CATACLYSM_API ACataclysmAbominationBodyCharacter : public ACataclysmGatekeeperCharacter
{
	GENERATED_BODY()

public:
	using Moves = FCataclysmAbominationMoves;
	using FMove = FCataclysmAbominationMove;

	ACataclysmAbominationBodyCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual void StartPendingWindUpClip() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool ResolveBody(bool bIncludeAnimation = true) override;
	virtual FString NameInsteadOfItsRow() const override { return AbominationName; }
	virtual float FightCameraDistanceCm() const override { return CameraCm; }
	virtual float MostBodyScale() const override { return 1.0f; }
	virtual bool IsChannellingItsOwnAttack() const override { return IsBusyWithItsBody(); }

	/** A Sweep lands every 3 s. The brain counts from a blow to the next warning, so its wait is that without the warning. */
	static constexpr float SweepEverySeconds = 3.0f;
	virtual float DesignedSecondsBetweenAttacks() const override
	{
		return SweepEverySeconds - Moves::CreepSweepRight.BlowSeconds;
	}

	static const TCHAR* AbominationName;
	static constexpr float CameraCm = 1200.0f;
	/** A phase no fight reaches: an attack held back has it. */
	static constexpr int32 PhaseNeverReached = 1000;

	/** Whether it stands on its feet now, whether it has risen for good, and whether it lies after a Fall. */
	bool StandsUpright() const { return bStands; }
	bool HasRisen() const { return PhaseShown > 1; }
	bool IsLying() const { return bLies; }

	/** It lies as the still heap of corpses it is before the fight, and gets up out of it: 2 s in which it begins nothing. */
	bool IsAHeap() const { return bHeap; }
	void GetUpFromTheHeap();

	/** A phase it has reached and not shown yet: its rise or its roar waits until nothing else runs, and the phase change with it. */
	bool IsAPhaseChangeWaiting() const { return PhaseShown < CurrentPhase(); }

	/** Put back by a load: it stands as the phase it had reached stands, and does not rise or roar for it again. */
	void GoOnFromASave();

	/** Something holds it: it gets up, lies, rises or roars, or one of these is due. */
	bool IsBusyWithItsBody() const;

	/** How large its body is drawn, 1 to `FullSize`. Nothing else of it grows. */
	void SetItsSize(float Size);
	float GetItsSize() const { return ItsSize; }

	/** One bell for each fallen city, `MostBells` at most. */
	void HangItsBells(int32 Count);
	int32 BellsHanging() const { return Bells; }

	/** How many faces at its front are lit, by the body's material parameter `FacesLit`. */
	void LightItsFaces(int32 Count);
	int32 FacesLit() const { return Faces; }

	/** Whether its chest stands open. */
	bool IsTheChestOpen() const { return bChestOpen; }

	/** How bright the light of its eyes and of the hole in its chest is: the body's material parameter `Glow`. */
	float GlowsNow() const { return Glow; }
	static constexpr float GlowWithItsChestOpen = 1.5f;
	static constexpr float GlowAsItEats = 2.0f;
	/** How long that light takes to go out as it dies. */
	static constexpr float GlowGoesOutSeconds = 3.0f;

	/** Whom pale threads run to from the hole in its chest now. */
	TArray<AActor*> ThreadsRunTo() const;

	/** Of `UpThrow`: so long before its blow a corpse leaves its shoulder. */
	static constexpr float ThrownFliesSeconds = 0.4f;
	/** The corpses it has thrown that are in the air. */
	TArray<class ACataclysmAbominationCorpse*> CorpsesInTheAir() const;
	/** How many corpses fall off it as it dies. */
	static constexpr int32 FallOffAsItDies = 5;
	/** A part of its death: a timer makes it, because a dead creature no longer ticks. Public for tests. */
	void StepItsDeath(float Seconds);

	/**
	 * A run of `Cm` on all its arms: 9 m/s, never shorter than `LeastRunSeconds`, and half a second more when it has to go
	 * down from its feet first.
	 */
	static float RunSecondsFor(double Cm, bool bFromItsFeet);
	/** What the way to the bier and to the steps took before it had to run. */
	static constexpr float LeastRunSeconds = 1.2f;

	/** Whether it wears its own body, and not the Gatekeeper's. */
	bool WearsItsOwnBody() const { return bWearsItsOwnBody; }

	/** The clip it has for a movement: its own, or the Gatekeeper's that stands in. Null where that has none. */
	class UAnimSequence* ClipOf(const FMove& Move) const;
	/** Seconds into that clip until its blow. */
	float BlowOf(const FMove& Move) const;

	/** The movement last begun, for tests and the film. */
	const FMove* LastMove() const { return Last; }

protected:
	virtual void PlayPhaseChangeClip(float Seconds) override;
	virtual bool ItsPhaseChangeBeginsWithItsClip() const override { return true; }
	virtual bool ChooseItsLoop(bool bWalking, class UAnimSequence*& Loop, float& Rate) const override;
	virtual bool ChangesItsLoopUnderAClip() const override { return true; }
	virtual bool LogsItsClipsAndBlows() const override { return true; }

	/** Whether none of its attacks runs, so that what is due of its posture may begin. */
	virtual bool NoAttackOfItsRuns() const;

	/** The blow of its wind-up has landed. The brain lands one up to a thousandth of a second early, which is no breaking off. */
	void NoteItsBlowHasLanded()
	{
		WindUpBlowAt = 0.0;
		ThrownLandsAt = 0.0f;
	}
	/** Notes the wind-up of `Index`, whose clip begins when its blow then falls with the attack's. */
	void WindUpWith(int32 Index, const FMove& Move);
	/** Plays a movement once, at the speed it was made in. */
	void Play(const FMove& Move);
	/** Plays a movement that holds it, for its length or for `Seconds` when that is longer, and takes its posture. */
	void Hold(const FMove& Move, float Seconds = 0.0f);
	/** It stands and begins nothing for so long. */
	void HoldFor(float Seconds);

	/** The Sweep of its posture, from the right and from the left in turn, and the blow: a half circle from where it began. */
	void BeginTheSweep(int32 Index);
	void StrikeWithTheSweep(const FVector& AimedAt, float RadiusCm, float Percent);

	/** It has dropped flat and lies for `Seconds`, then gets up. */
	void LieFor(float Seconds);

	/** Corpses leave its shoulder for these places, to come down as the blow of this wind-up lands. */
	void WillThrowTo(const TArray<FVector>& Places) { ThrowsTo = Places; }

	/** Threads run to these, and to nobody else any more. Each frame, because both ends move. */
	void SpinThreadsTo(const TArray<AActor*>& These);

	/** The light flares for a moment: it has eaten. */
	void FlareUp() { Glow = GlowAsItEats; }
	/** How bright its light goes, unless it flares. */
	virtual float GlowWanted() const { return bChestOpen ? GlowWithItsChestOpen : 1.0f; }
	/** Until its light is out. */
	virtual float LiesDeadSeconds() const override { return 1.2f; }

	/** A socket of its own body, or about where that is while it wears another's. */
	FVector HoleInItsChest() const;
	FVector ItsShoulder() const;

	/** The chest opens and stays open until it is closed, over whatever it plays. */
	void OpenTheChest();
	void CloseTheChest();

	/** It runs from where it is to `To` in `RunSecondsFor`, going down first; `StepTheRun` moves it and says when it is there. */
	void BeginToRun(const FVector& To);
	bool StepTheRun(float Now);
	/** How long the run it has begun takes. */
	float RunTakesSeconds() const { return RunSeconds; }

	float NowSeconds() const;

private:
	/** Ends the clip it plays; its loop goes on. */
	void StopItsClip();
	void StepItsPosture();
	void StepTheChest();
	void ShowItsSize();
	void ShowItsBells();
	void ShowItsFaces();
	void ShowItsGlow();
	void StepTheThrow();
	void BreakOffTheThrow();
	FVector SocketOr(const TCHAR* Socket, const FVector& Else) const;

	bool bWearsItsOwnBody = false;

	bool bStands = false;
	bool bLies = false;
	bool bHeap = false;
	float LiesUntil = 0.0f;
	float HeldUntil = -1.0f;
	/** The last phase whose change its body has shown. */
	int32 PhaseShown = 1;

	const FMove* WindUp = nullptr;
	/** When the blow of the wind-up whose clip plays lands; 0 for none. */
	double WindUpBlowAt = 0.0;
	const FMove* Last = nullptr;
	FVector SweepFrom = FVector::ZeroVector;
	bool bSweepsFromTheLeft = false;

	FVector RunsFrom = FVector::ZeroVector;
	FVector RunsTo = FVector::ZeroVector;
	float RunBeganAt = 0.0f;
	float RunSeconds = 0.0f;
	float GoesDownSeconds = 0.0f;
	/** How fast it goes on a run now; 0 on none. */
	float RunsCmPerSecondNow = 0.0f;

	bool bChestOpen = false;
	float ChestHeldFrom = -1.0f;

	float Glow = 1.0f;
	TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<class UNiagaraComponent>> Threads;
	TArray<FVector> ThrowsTo;
	/** When what flies now comes down. */
	float ThrownLandsAt = 0.0f;
	TArray<TWeakObjectPtr<class ACataclysmAbominationCorpse>> InTheAir;
	FTimerHandle DeathSteps;
	float DeadForSeconds = 0.0f;
	float GlowAtItsDeath = 1.0f;
	int32 FellOff = 0;

	float ItsSize = 1.0f;
	int32 Bells = 0;
	int32 Faces = 0;

	UPROPERTY()
	TArray<TObjectPtr<class UStaticMeshComponent>> BellBodies;

	UPROPERTY()
	TMap<FName, TObjectPtr<class UAnimSequence>> Clips;
};
