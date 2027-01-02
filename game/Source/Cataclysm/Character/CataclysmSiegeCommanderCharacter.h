// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmCommanderLooks.h"
#include "Character/CataclysmCommanderOrders.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Math/RandomStream.h"
#include "CataclysmSiegeCommanderCharacter.generated.h"

class ACataclysmShieldbearerCharacter;
class ACataclysmTelegraphMarker;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * THE SIEGE COMMANDER: the boss of War's Quest dungeon, on a field of his own (`FCataclysmCommandersField`). He does not chase
 * and is weak alone. He gives orders from behind his men, and each can be read before it is carried out: a signal shot that
 * calls down four shells in a line, a line of eight shields down one whole strip, and from half health on the great siege
 * weapon, which strikes all three strips one after another. With his pistol he fires down a lane, and who reaches him is
 * kicked away. `docs/Cataclysm_GDD_v2.md`, "The Siege Commander"; the owner approved all six on 2026-12-23.
 *
 * WHAT HE HAS ORDERED IS CARRIED OUT WHATEVER HAPPENS TO HIM, a stun too, and ends with his death. The pistol and the kick are
 * his own blows, which a stun stops as it stops any creature's.
 *
 * HIS ORDERS ARE FOR THE PLAYER and never for a minion that draws him. Their arithmetic is `FCataclysmCommanderOrders`.
 */
UCLASS()
class CATACLYSM_API ACataclysmSiegeCommanderCharacter : public ACataclysmGunnerCharacter
{
	GENERATED_BODY()

public:
	ACataclysmSiegeCommanderCharacter();

	using Orders = FCataclysmCommanderOrders;

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual FName FiguresRow() const override;
	virtual FName EffectsRow() const override { return TEXT("Siege_Commander"); }
	virtual FString NameInsteadOfItsRow() const override { return CommanderName; }
	virtual float DesignedSecondsBetweenAttacks() const override { return SecondsBetweenOrders; }
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;
	virtual bool HasAnOrdinaryAttack() const override { return false; }
	virtual bool CirclePlaceFor(const AActor* Target, FVector& OutPlace) override;
	virtual float AttackReachCm() const override { return WholeFieldCm; }
	virtual float FightCameraDistanceCm() const override { return CameraCm; }
	virtual float RoamRadiusCm() const override { return 0.0f; }

	static const TCHAR* CommanderName;

	/** In the order his brain chooses in. */
	enum : int32 { GreatWeaponAbility = 0, KickAbility = 1, ForwardAbility = 2, SignalShotAbility = 3, PistolAbility = 4 };

	/** 2.1 m, the project owner's measure for him, and not as large as a floor boss grows: he is an officer among his men. */
	static constexpr float TallerThanHisBody = 1.11f;
	virtual float MostBodyScale() const override { return TallerThanHisBody; }

	virtual void BeginPlay() override;

	/** One movement of his own and the moment its order goes out, in seconds. `tools/commander_movements.py` makes them. */
	struct FMovement
	{
		const TCHAR* Clip;
		float StrikeSeconds;
	};
	/** For each of his orders, in their order. */
	static TConstArrayView<FMovement> Movements();

	/** What he wears over his body, each where it lies in the body's own space at rest. Without the body he wears nothing. */
	void Dress();
	const TArray<TObjectPtr<UStaticMeshComponent>>& Worn() const { return WornThings; }

	static constexpr float HalfHealthFraction = 0.5f;
	static constexpr float SecondsBetweenOrders = 1.0f;
	static constexpr float CommanderResistancePercent = 30.0f;

	/** His orders reach the whole field, and he stops for nobody: he only ever walks to his place behind his men. */
	static constexpr float WholeFieldCm = 7000.0f;
	static constexpr float CommanderNoticeCm = 3000.0f;
	static constexpr float CameraCm = 1000.0f;

	/** How long he raises his arm before an order is given: no warning of a blow, for each order's own warning begins with it. */
	static constexpr float SignalGestureSeconds = 0.5f;
	static constexpr float ForwardGestureSeconds = 0.6f;
	static constexpr float GreatWeaponGestureSeconds = 0.8f;

	static constexpr float PistolRangeCm = 1400.0f;
	static constexpr float PistolHalfWidthCm = 60.0f;
	static constexpr float PistolSpeedCmPerSecond = 3000.0f;
	static constexpr float PistolWarningSeconds = 1.0f;
	static constexpr float PistolCooldownSeconds = 4.0f;
	static constexpr float PistolDamagePercent = 100.0f;
	static_assert(PistolHalfWidthCm <= PistolWarningSeconds * Orders::SlowWalkCmPerSecond, "Nobody can walk out of the pistol's lane.");

	/** Who comes this near, from middle to middle, has reached him. */
	static constexpr float KickReachCm = 250.0f;
	static constexpr float KickRadiusCm = 300.0f;
	static constexpr float KickWarningSeconds = 1.3f;
	static constexpr float KickCooldownSeconds = 10.0f;
	static constexpr float KickDamagePercent = 100.0f;
	static constexpr float KickPushCm = 600.0f;
	static_assert(KickRadiusCm <= KickWarningSeconds * Orders::SlowWalkCmPerSecond, "Nobody can walk out of the kick.");

	/** He sets out for his place behind his men when it is this far off, and has come to it when it is this near. */
	static constexpr float SetsOutAtCm = 600.0f;
	static constexpr float HasComeAtCm = 120.0f;

	// ---- What he has ordered, and how it stands ------------------------------------------------------------------------

	struct FShell
	{
		FVector2D At = FVector2D::ZeroVector;
		float LandsInSeconds = 0.0f;
		bool bIsSeen = false;
		TWeakObjectPtr<ACataclysmTelegraphMarker> Marker;
	};
	const TArray<FShell>& ShellsToLand() const { return Shells; }

	struct FStripToStrike
	{
		int32 Strip = 0;
		/** 0, 1 or 2: one, two or three black cloths. */
		int32 Turn = 0;
		float StruckInSeconds = 0.0f;
		bool bWeaponHasFired = false;
		TWeakObjectPtr<ACataclysmTelegraphMarker> Marker;
	};
	const TArray<FStripToStrike>& StripsToStrike() const { return Strips; }

	/** The line of shields: first it stands at the far end while its strip is marked, then it walks. */
	struct FLine
	{
		bool bIsOut = false;
		int32 Strip = 0;
		float SetsOutInSeconds = 0.0f;
		double X = 0.0;
		/** One for each place, the dead and gone with them: a place without a living one is the gap. */
		TArray<TWeakObjectPtr<ACataclysmShieldbearerCharacter>> Shields;
		TArray<double> Places;
		TSet<TWeakObjectPtr<AActor>> Struck;
		TMap<TWeakObjectPtr<AActor>, float> SecondsToNextPush;
		TWeakObjectPtr<ACataclysmTelegraphMarker> Marker;
	};
	const FLine& LineNow() const { return Line; }

	/** One step of everything he has ordered. `bFights`: his brain has somebody to fight, which is when his own clocks run. Called each frame. */
	void StepWhatHeOrdered(float Seconds, bool bFights);

	/** Whether he could give this order now, its own wait aside. */
	bool MayOrderForward() const;
	int32 LeftOfTheLastLine() const;
	int32 CalledSoldiersAlive() const;

	struct FSquad
	{
		int32 Group = INDEX_NONE;
		bool bShields = false;
		FVector2D Middle = FVector2D::ZeroVector;
	};
	/** His squads that stand, one for each group with a member alive. The line's shields are of none. */
	TArray<FSquad> SquadsStanding() const;

	/** Calls the squad that is missing, shields or shooters, in from the far end. False when two stand, or too many called soldiers do. */
	bool CallASquad();

	FCataclysmCommanderGround Ground() const;

	/** The next strip to be struck is filled strongest, and the others less in their order. */
	static constexpr float StripFill[3] = {1.0f, 0.5f, 0.22f};

	/** What his orders show away from his body. */
	const FCataclysmCommanderLooks& Shown() const { return Looks; }

	// ---- What he last did, for the tests and the film ------------------------------------------------------------------

	/** FOR A FILM AND A TEST: he gives this order alone, by its number, or none at all. */
	static constexpr int32 AnyOrder = INDEX_NONE;
	static constexpr int32 NoOrder = -2;
	int32 OnlyOrder = AnyOrder;

	float FightSeconds = 0.0f;
	float SecondsToNextSquad = Orders::SecondsBetweenSquads;
	int32 SquadsCalled = 0;
	int32 LinesSent = 0;
	TArray<int32> LastOrderOfStrips;

	UPROPERTY(Transient)
	TObjectPtr<class ACataclysmProjectile> LastPistolShot;

protected:
	virtual void PlayPhaseChangeClip(float Seconds) override;
	virtual void LoadItsOtherClips() override;

private:
	/** Puts a model of his on a bone. `InTheBody` is where it lies in the body's space while the body is at rest. */
	UStaticMeshComponent* PutOn(const TCHAR* Model, FName Bone, const FTransform& InTheBody);

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Coat;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WornThings;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MapOnHisBack;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> TearsTheMap;

	void FireTheSignal(AActor* Target);
	void SendTheLine(AActor* Target);
	void CallTheGreatWeapon();
	void Kick();

	void LandShells(float Seconds);
	void StepTheLine(float Seconds);
	void StrikeStrips(float Seconds);
	void FillTheStrips();
	void StrikeAStrip(int32 Strip);

	/** The line's shields are ordinary soldiers from here on. */
	void LineComesApart();

	/** Everything he ordered that has not come yet is over: at his death. */
	void CallEverythingOff();

	/** The player, whom his orders are for, or `Target` where there is none. */
	AActor* WhoHisOrdersAreFor(AActor* Target) const;

	/** The floor's height under his feet, where his marks lie. */
	double FloorZ() const;

	TArray<FShell> Shells;
	TArray<FStripToStrike> Strips;
	FLine Line;
	FCataclysmCommanderLooks Looks;
	bool bMayOrderForward = false;
	bool bWalksToHisPlace = false;
	FRandomStream Draws;
};
