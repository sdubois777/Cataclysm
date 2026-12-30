// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmWarGreatswordLooks.generated.h"

class ACharacter;
class UStaticMeshComponent;
struct FCataclysmRingPiece;

/**
 * WHAT WAR'S GREATSWORD SHOWS AS MODELS: a banner that drops open from the upturned sword, or stands planted; the ring its point rips, the split of its
 * leap with two slabs that tip up beside it, the plates of its enchantment, the chalk stripe, and the sword itself while it is not in the hand. The effects
 * beside them are in `CataclysmSkillVisualsWarGreatsword.cpp`, and `docs/Skill_Looks.md`, "War", says what each means.
 */
struct CATACLYSM_API FCataclysmWarGreatswordLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** THE PIECES THE DECREE'S POINT RIPS, and those that are trodden round the planted banner: none as long as another, with whole floor between them. */
	static TConstArrayView<FCataclysmRingPiece> TornPieces();
	static TConstArrayView<FCataclysmRingPiece> TroddenPieces();

	/** How long the stripe stays where nobody says how long the mark does. `game/Data/WeaponSkills.csv`, `DamageTakenIncreasedDuration`. */
	static constexpr float StripeSeconds = 8.0f;
};

/**
 * THE GREATSWORD WHILE IT IS NOT IN THE HAND. As long as one of these lives the hand is empty, and what it shows is a copy of what the hand holds, so ONE SWORD
 * IS SEEN AND NEVER TWO. While a shot carries the sword, or while it stands planted for the rules (`ACataclysmPlantedWeapon`), those show it and this does not.
 * Only a picture: when the user is armed again the rules say, and not this.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSwordOnAChain : public AActor
{
	GENERATED_BODY()

public:
	enum class EDoes : uint8
	{
		/** The shot shows it, and the floor is torn open under that. */
		InTheAir,
		/** From the hand to where it will stand. */
		FliesOut,
		Stands,
		/** The chain pulls taut, and then it flies back into the hand. */
		ComesBack,
	};

	static constexpr float FliesOutSeconds = 0.22f;
	static constexpr float PullsTautSeconds = 0.08f;
	static constexpr float ComesBackSeconds = 0.26f;
	/** A piece of the rut for so much of its way. */
	static constexpr float RutEveryCm = 240.0f;

	ACataclysmSwordOnAChain();

	/** With a shot that carries the sword. `bFromTheHand` is false for one a trap or a copy threw: then the hand keeps its sword and only the rut is torn. */
	static ACataclysmSwordOnAChain* GoWith(const AActor& User, FName SkillRow, FName DamageType, USceneComponent& Shot, bool bFromTheHand);
	/** Out of the hand to a place, where it stands on its chain until `ComeBack`. */
	static ACataclysmSwordOnAChain* SendTo(const AActor& User, FName SkillRow, FName DamageType, const FVector& To);
	/** Out of the floor there, back into the hand. */
	static ACataclysmSwordOnAChain* CallBackFrom(const AActor& User, FName SkillRow, FName DamageType, const FVector& From);

	void ComeBack();

	EDoes Does() const { return Doing; }
	/** Whether it draws a sword of its own now. */
	bool ShowsASword() const;
	/** The one that keeps this user's hand empty, or null. */
	static ACataclysmSwordOnAChain* Of(const AActor& User);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	static ACataclysmSwordOnAChain* Make(const AActor& User, FName SkillRow, FName DamageType, EDoes What, bool bEmptiesTheHand);
	void Begin(EDoes Next);
	/** The sword with its grip here and its point that way. */
	void Lay(const FVector& Grip, const FVector& PointsTo);
	/** Where the hand holds it, or would. */
	FVector InTheHand() const;
	/** Where the grip is of one that stands with its point in the floor at `Foot`, slanting the way it flew. */
	void StandAt(const FVector& Foot);
	void TearTheRutTo(const FVector& At);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Sword;

	TWeakObjectPtr<const ACharacter> User;
	TWeakObjectPtr<UStaticMeshComponent> Hand;
	TWeakObjectPtr<USceneComponent> Shot;
	FName SkillRow;
	FName DamageType;
	EDoes Doing = EDoes::InTheAir;
	float Since = 0.0f;
	/** In the weapon's own space: where along its up axis the hand holds it, and how far from there its point lies, below nought for one that points down. */
	float GripCm = 0.0f;
	float PointCm = 0.0f;
	FVector BeganAt = FVector::ZeroVector;
	FVector StandsAt = FVector::ZeroVector;
	FVector StandsTo = FVector::DownVector;
	FVector RutFrom = FVector::ZeroVector;
	FCataclysmLineBetween Chain;
};

/** WHAT OF THE GREATSWORD'S MOVES BY ITSELF FOR A MOMENT and is no effect: the banner's cloth and the two slabs. It ends by itself. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmGreatswordPiece : public AActor
{
	GENERATED_BODY()

public:
	enum class EDoes : uint8
	{
		/** The cloth drops open from the hilt of the upturned sword, and is gone as that comes down. */
		DropsOpen,
		/** The cloth slaps onto the floor and lies there for a moment. */
		SlapsDown,
		/** Two slabs, as tall as a man, tip up to the left and the right of a split and crumble. */
		TipsUp,
		/** Nothing: a planted banner's body hangs on it (`UCataclysmMinionBodyComponent::GiveTo`). */
		Holds,
	};

	/** It hangs on the sword until that comes down, and never longer than this; then it falls. */
	static constexpr float ClothHangsSeconds = 0.62f;
	static constexpr float ClothOpensSeconds = 0.12f;
	/** The sword is on its way down when its pommel is so far below where it was. */
	static constexpr double LetsGoBelowCm = 25.0;
	static constexpr float ClothLiesSeconds = 1.2f;
	/** Then it sinks between the stones. It never fades. */
	static constexpr float ClothSinksSeconds = 0.5f;
	static constexpr float TipsInSeconds = 0.16f;
	static constexpr float CrumblesAfterSeconds = 0.5f;
	/** They sink that long until they are no higher than a knee, and there they break. */
	static constexpr float FallsToTheKneeSeconds = 0.2f;
	static constexpr float KneeHighCm = 50.0f;
	static constexpr float ManHighCm = 180.0f;

	ACataclysmGreatswordPiece();

	static ACataclysmGreatswordPiece* Show(const AActor& User, FName SkillRow, FName DamageType, EDoes What, const FVector& At, float Yaw);

	EDoes Does() const { return Doing; }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetModels() const { return Models; }

	virtual void Tick(float DeltaSeconds) override;

private:
	void Place();
	UStaticMeshComponent* Add(const TCHAR* Model);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Models;

	TWeakObjectPtr<const ACharacter> User;
	FName SkillRow;
	FName DamageType;
	EDoes Doing = EDoes::Holds;
	float Since = 0.0f;
	/** The slabs are in pieces, or the cloth has begun to sink. */
	bool bCrumbled = false;
	/** The held cloth: how high its top has been, and where and when it was let go. */
	double HighestCm = -UE_BIG_NUMBER;
	FVector LetGoAt = FVector::ZeroVector;
	float LetGoSince = -1.0f;
	/** It has sunk together on the floor. */
	bool bIsDown = false;
};
