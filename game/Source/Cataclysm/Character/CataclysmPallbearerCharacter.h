// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "CataclysmPallbearerCharacter.generated.h"

/**
 * The Pallbearer, Death's heavy fighter, two together. The owner agreed to it on 2026-12-24. He carries a coffin on his back,
 * and WHILE HE CARRIES IT HE TAKES HALF OF EVERY BLOW, from whichever side it comes. He marks a lane 4 metres long before him
 * and brings the coffin down on it; then it lies on the floor for 2 seconds and he needs 0.9 more to lift it, chained to it,
 * and takes all of every blow. The player makes him strike, steps aside and hits then.
 *
 * HE SWINGS IT UP TO 4.5 METRES, so under anything lower he does not begin it and uses his fist.
 *
 * HIS BODY stands in `FCataclysmVoidBodies::Pallbearer`; whether floors hold him in
 * `FCataclysmFloorPopulator::bThePallbearerIsPlaced`. The figures are the simulation's
 * (`tools/tests/test_the_six_new_creatures_match_the_model.py`).
 */
UCLASS()
class CATACLYSM_API ACataclysmPallbearerCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmPallbearerCharacter();

	virtual void AttackTarget(AActor* Target) override { PlaySwingAt(Target); }
	virtual float DesignedSecondsBetweenAttacks() const override { return DesignedAttackIntervalSeconds; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool IsChannellingItsOwnAttack() const override { return !CarriesHisCoffin(); }
	virtual float DamageTakenShareFromItsOwnMechanics() const override;

	enum : int32 { CoffinAbility = 0 };
	static constexpr int32 PhaseNeverReached = 1000;

	static constexpr float DesignedAttackIntervalSeconds = 1.8f;
	static constexpr float DesignedMeleeReachCm = 130.0f;
	static constexpr float DesignedResistancePercent = 15.0f;
	static constexpr float DesignedCritChancePercent = 5.0f;
	static constexpr float DesignedCritMultiplierPercent = 150.0f;
	static constexpr float DesignedEvasionPercent = 0.0f;
	static constexpr float DesignedWalkSpeedCmPerSecond = 280.0f;
	/** "He turns slowly": as the Brute, whose place he takes. */
	static constexpr float DesignedTurnRateDegreesPerSecond = 180.0f;
	static constexpr float PallbearerNoticeRadiusCm = 1200.0f;

	/** THE LANE, ITS WIDTH, HIS REACH AND THE HEIGHT HE NEEDS ARE FOR A BODY OF SIZE 1, and grow with him: the coffin he lays there does. */
	static constexpr float CoffinLaneCm = 400.0f;
	static constexpr float CoffinHalfWidthCm = 70.0f;
	static constexpr float CoffinWindUpSeconds = 1.2f;
	static constexpr float CoffinCooldownSeconds = 6.0f;
	static constexpr float CoffinDamagePercent = 250.0f;
	static constexpr float CoffinLiesSeconds = 2.0f;
	static constexpr float CoffinIsLiftedSeconds = 0.9f;
	/** What he takes of a blow while it is on his back. */
	static constexpr float CarryingDamageTakenShare = 0.5f;
	static const TCHAR* CoffinTags;

	/**
	 * WHAT THE COFFIN THROWS UP AS IT LANDS (the coordinating session, 2026-12-30: "THE COFFIN'S BLOW HAS NO WEIGHT"): stone
	 * chips and dust at three places along each long side, wood and earth out of the coffin itself, and the floor cracked
	 * under it. JUDGEMENTS, to be looked at in the film.
	 */
	static const TCHAR* StruckGround;
	static const TCHAR* SplintersPath;
	static const TCHAR* EarthPath;
	static constexpr int32 PlacesASide = 3;
	static constexpr float StonesRadiusCm = 150.0f;
	static constexpr int32 StonesAPlace = 7;
	static constexpr float StonesLieSeconds = 1.5f;
	static constexpr float CrackRadiusCm = 115.0f;
	static constexpr float FloorStaysCrackedSeconds = 3.0f;
	static constexpr float LidHighCm = 55.0f;

	/** How high the coffin goes over the floor in the blow, and about as high as he lifts it again. */
	static constexpr float CoffinRisesToCm = 450.0f;

	/** Whether nothing is in the way of the coffin over him and just before him. */
	bool HasRoomForTheCoffin() const;

	/** Whether the coffin is on his back: always, but from the moment it strikes until he has lifted it. */
	bool CarriesHisCoffin() const;

	/** The lane, on the floor. */
	FVector LaneFrom = FVector::ZeroVector;
	FVector LaneTo = FVector::ZeroVector;

	/** How many his last coffin blow struck; -1 before the first. */
	int32 LastBlowCaught = -1;

	/** How it lies before him, and how he takes it up again. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> CoffinLiesAnimation;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> CoffinLiftAnimation;

protected:
	virtual void LoadItsOtherClips() override;
	virtual void StepItsOwnRules() override;

private:
	void ThrowUpTheFloor();

	double CoffinFellAtSeconds = -1.0;
	/** Frightened while it lay, he ran with it on his back, and does not lay it down again when the fear is over. */
	bool bRanWithTheCoffin = false;
};
