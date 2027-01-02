// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmVoidDaggerLook.h"
#include "CataclysmVoidSpearLook.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class UStaticMeshComponent;

/**
 * THE VOID'S SPEAR: FAR AWAY IS WHERE YOU WANT THEM (`docs/Skill_Looks.md`, "Void", "Spear"). What its five skills and seven skill enchantments show that no other look
 * has: the dark that begins five meters away, the tear that runs ahead, the standing spear with flesh on it, the figure that shrinks to a point, the spear with hooks.
 * Splashes, threads and the small arms of its slow are rows in the tables of `CataclysmSkillVisualsVoid.cpp`. Models and materials: `tools/generate_void_spear.py`.
 *
 * ONLY WHAT IS SEEN. The rules of these skills know nothing of it.
 */
struct CATACLYSM_API FCataclysmVoidSpearLook
{
	static const TCHAR* const SupportRow;
	static const TCHAR* const HeavyRow;
	static const TCHAR* const UltimateRow;
	static const TCHAR* const MovementRow;
	static const TCHAR* const SpecialRow;

	static const TCHAR* const HooksModel;
	static const TCHAR* const BoneMaterial;
	static const TCHAR* const ColumnModel;
	static const TCHAR* const ColumnMaterial;
	static const TCHAR* const TurnsMaterial;
	static const TCHAR* const DarkMaterial;
	static const TCHAR* const FarEdgeMaterial;
	/** The spear of a user who holds none that can be read, such as a trap. */
	static const TCHAR* const PlainSpear;

	/** What `FCataclysmOtherLook::All` lists. */
	static const FCataclysmOtherLook Look;

	/** AT MOST SO MANY OF ONE KIND on all enemies together, as the forms have it. The oldest goes first. */
	static constexpr int32 MostOnEnemies = 12;

	// ---- Long Dark
	/** The rule's own distance (`target_beyond`), from middle to middle. It does not grow with area. */
	static constexpr float DarkFromMetres = 5.0f;
	/** The dark lies so far round the user, and so far over and under. */
	static constexpr float DarkHalfCm = 3000.0f;
	static constexpr float DarkHalfHighCm = 600.0f;

	// ---- Lance of Nothing
	/** The tear begins to close so long after it began, so that all of it is gone at 0.9 seconds. */
	static constexpr float LanceOpenSeconds = 0.46f;
	static constexpr float LanceWideCm = 26.0f;

	// ---- Axis
	static constexpr float ColumnHighCm = 330.0f;
	static constexpr float ColumnFootCm = 96.0f;
	/** The spear is seen flying for the last part of the throw. */
	static constexpr float ThrownSeconds = 0.12f;
	static constexpr float RecalledSeconds = 0.2f;

	// ---- Vanishing Point
	static constexpr float ShrinksSeconds = 0.25f;
	static constexpr float PointSeconds = 0.45f;
	/** NEVER LONGER (the coordinating session, 2027-01-01). */
	static constexpr float HiddenSeconds = 0.12f;

	// ---- Anchor
	static constexpr float FliesOnSeconds = 0.15f;
};

/** LANCE OF NOTHING: one narrow tear from where the shot left to where it is by now. With `bTurnsOver` it is the way back, and rolls over where it turned. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmLanceTear : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmLanceTear();
	static ACataclysmLanceTear* Begin(const AActor& User, USceneComponent& Shot, bool bTurnsOver);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Read by tests. */
	double LongCm() const { return FVector::Dist(From, To); }
	bool IsTheWayBack() const { return bRolls; }

private:
	TWeakObjectPtr<USceneComponent> Shot;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	double BeganAt = 0.0;
	bool bRolls = false;
};

/** A spear that is in nobody's hand: the worn one's own model, with hooks of bone when it is Anchor's. */
UCLASS(Abstract, NotBlueprintable)
class CATACLYSM_API ACataclysmLooseSpear : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	/** Read by tests. */
	UStaticMeshComponent* GetShaft() const { return Shaft; }
	UStaticMeshComponent* GetHooks() const { return Hooks; }
	FVector PointNow() const;

protected:
	/** The model the user holds, or the plain one. False when neither is there. */
	bool TakesItsModel(const AActor& Whose, FName SkillRow, bool bWithHooks);
	/** Its point here, and the shaft behind it along this way. */
	void PutThePointAt(const FVector& Point, const FVector& Way);
	void EmptiesTheHandOf(const AActor& Whose, FName SkillRow) const;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Shaft;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Hooks;
	/** In the model's own space: where its point is, and on which side of its long axis. */
	FVector Tip = FVector::ZeroVector;
	double End = 1.0;
	FVector Scale = FVector::OneVector;
	double WholeCm = 200.0;
};

/** ONE THAT FLIES from one place to another in so many seconds, and is gone as it arrives: Axis thrown and pulled back. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSpearOnItsWay : public ACataclysmLooseSpear
{
	GENERATED_BODY()

public:
	ACataclysmSpearOnItsWay();
	/** `bToTheHand`: to the user's hand, wherever that is by then, butt first. Else from the hand to `There`, after `AfterSeconds`. */
	static ACataclysmSpearOnItsWay* Begin(const AActor& User, FName SkillRow, const FVector& There, bool bToTheHand, float AfterSeconds, float Seconds, bool bIsTheHands);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;
	bool IsToTheHand() const { return bBack; }

private:
	FVector HandOf() const;
	FName Row;
	FVector There = FVector::ZeroVector;
	FVector Left = FVector::ZeroVector;
	double BeganAt = 0.0;
	float Within = 0.2f;
	bool bBack = false;
	bool bHands = false;
	bool bFlies = false;
};

/** ANCHOR: the spear with hooks. It flies with the shot, or sticks in an enemy with arms round that, or is on its way from a dead one to the next. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmHookedSpear : public ACataclysmLooseSpear
{
	GENERATED_BODY()

public:
	ACataclysmHookedSpear();
	static ACataclysmHookedSpear* FliesWith(const AActor& User, USceneComponent& Shot, bool bIsTheHands);
	static ACataclysmHookedSpear* SticksIn(const AActor& User, AActor& Struck, const FVector& CameFrom, bool bIsTheHands);
	static ACataclysmHookedSpear* FliesOn(const AActor& User, const FVector& From, AActor& Next);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Read by tests. */
	const AActor* InWhom() const { return Struck.Get(); }
	bool IsOnItsWayOn() const { return bGoesOn; }

private:
	TWeakObjectPtr<USceneComponent> Shot;
	TWeakObjectPtr<AActor> Struck;
	FVector Left = FVector::ZeroVector;
	FVector Way = FVector::ForwardVector;
	FTransform Stood;
	double BeganAt = 0.0;
	double EndsAt = 0.0;
	bool bGoesOn = false;
	/** It began with a shot, and whether that came out of the user's own hand. */
	bool bFlew = false;
	bool bFromTheHand = false;
	/** One that flies on is not there yet: until then this is not seen. */
	bool bWaits = false;
};

/** LONG DARK: the floor beyond five meters, and the outline of every enemy out there. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmLongDark : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmLongDark();
	static ACataclysmLongDark* Begin(const AActor& User);
	static ACataclysmLongDark* Of(const AActor& User);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Read by tests. */
	const UDecalComponent* GetDark() const { return Dark; }
	static bool IsOutlined(const AActor& Enemy);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void AskWhoIsOutThere();

	UPROPERTY()
	TObjectPtr<UDecalComponent> Dark;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> Outlined;
	FTimerHandle Asking;
};

/** AXIS: the spear that stands, the flesh on it with its eyes, the floor that turns round it and the threads of everybody it draws. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmStandingAxis : public ACataclysmLooseSpear
{
	GENERATED_BODY()

public:
	ACataclysmStandingAxis();
	static ACataclysmStandingAxis* Begin(const AActor& User, const FVector& At, float RadiusCm, bool bIsTheHands);
	/** The one of this user that stands nearest to there, also one that has just begun to fall. */
	static ACataclysmStandingAxis* Of(const AActor& User, const FVector& At);
	/** The spear is pulled out: only the flesh is left, and that falls. */
	void LosesItsSpear();
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Read by tests. */
	const ACataclysmModelLook* GetColumn() const { return Column.Get(); }
	const ACataclysmModelLook* GetFloor() const { return Floor.Get(); }
	float GetSeeThrough() const { return SeenThrough; }

private:
	void DrawThreads();
	void AskWhatStandsBehind();
	void OpenEyes();

	struct FEye
	{
		TWeakObjectPtr<USceneComponent> At;
		FQuat Began = FQuat::Identity;
		FVector Looks = FVector::ZeroVector;
		double ElsewhereAt = 0.0;
	};
	TArray<FEye> Eyes;
	TWeakObjectPtr<ACataclysmModelLook> Column;
	TWeakObjectPtr<ACataclysmModelLook> Floor;
	FVector Foot = FVector::ZeroVector;
	/** Which way the spear and the flesh on it stand. */
	FVector Along = FVector::UpVector;
	float RadiusCm = 800.0f;
	double BeganAt = 0.0;
	double EndsAt = 0.0;
	double ThreadsAt = 0.0;
	double AskedAt = 0.0;
	float SeenThrough = 0.0f;
	FTransform Stood;
};

/** VANISHING POINT: a copy of the whole person under slime, drawn together to one violet point; and with the enchantment one at the arrival that opens. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmVioletPoint : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	ACataclysmVioletPoint();
	static ACataclysmVioletPoint* Begin(const AActor& User, const FVector& At, bool bWithTheBody, bool bOpens);
	static ACataclysmVioletPoint* Of(const AActor& User, bool bOpens);
	virtual void EndsSoon() override;
	virtual void Tick(float DeltaSeconds) override;

	FVector PointAt() const { return Point; }
	/** Read by tests. */
	bool HasTheBody() const { return Copy.IsValid(); }
	USkeletalMeshComponent* GetCopy() const { return Copy.Get(); }

private:
	TWeakObjectPtr<USkeletalMeshComponent> Copy;
	FVector Point = FVector::ZeroVector;
	FVector Stood = FVector::ZeroVector;
	double BeganAt = 0.0;
	bool bOpening = false;
};

/** AND WHERE THEY COME OUT the body is not seen for a moment. It is seen again when this goes, whatever takes it. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmNotYetThere : public ACataclysmDaggerShown
{
	GENERATED_BODY()

public:
	static ACataclysmNotYetThere* Begin(const AActor& User);
	static void IsSeenAgain(const AActor& User);
	virtual void EndsSoon() override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Hidden;
};
