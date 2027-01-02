// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmAbominationLooks.generated.h"

class ACataclysmAbominationBodyCharacter;
class ACharacter;
class UNiagaraComponent;
class UStaticMeshComponent;

/**
 * A corpse that comes off the Cursed Abomination: thrown, or fallen from it as it dies. ONLY SEEN: the blow where a thrown one comes down is the throw's, and
 * who gets up there is raised by the fight. Without its model, only what runs off it is drawn.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmAbominationCorpse : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmAbominationCorpse();

	/** From a place on its body to the floor at another, within so many seconds. It bursts there and is gone, unless it is told to lie. */
	static ACataclysmAbominationCorpse* Throw(ACataclysmAbominationBodyCharacter& Boss, const FVector& From, const FVector& To, float OverSeconds);
	/** It lets go and falls, a little to one side, and lies there for a while. */
	static ACataclysmAbominationCorpse* Drop(ACataclysmAbominationBodyCharacter& Boss, const FVector& From, const FVector& Aside);

	/** It comes down and does not burst: the throw was broken off. */
	void LieWhereItFalls() { bLiesAfterwards = true; }

	bool HasLanded() const { return bLanded; }
	FVector GoesTo() const { return Ends; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static constexpr float LiesSeconds = 2.5f;
	static constexpr float SinksSeconds = 1.0f;
	static constexpr float SinksCm = 70.0f;
	static constexpr float FallsCmPerSecondSquared = 980.0f;

private:
	static ACataclysmAbominationCorpse* Make(ACataclysmAbominationBodyCharacter& Boss, const FVector& From, const FVector& To, float OverSeconds, float TurnsDegrees);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;

	TWeakObjectPtr<UNiagaraComponent> RunsOff;
	FVector Starts = FVector::ZeroVector;
	FVector Ends = FVector::ZeroVector;
	FRotator Rests = FRotator::ZeroRotator;
	float Over = 0.0f;
	float Turns = 0.0f;
	float Age = 0.0f;
	bool bLanded = false;
	bool bLiesAfterwards = false;
};

/**
 * WHAT THE CURSED ABOMINATION'S TWO FIGHTS SHOW besides its body, as `docs/Enemy_Looks.md` says ("Death's boss and its graveyard"). ONLY LOOKS: what
 * strikes, when and how far is the fights' own, and they call these where a blow lands. The rows are in `CataclysmEnemyVisualsDeath.cpp`.
 *
 * THE FLOOR IT BREAKS is War's plain rock, as under every blow of Death's creatures: it does not glow.
 */
struct CATACLYSM_API FCataclysmAbominationLooks
{
	/** The name its rows stand under. */
	static constexpr const TCHAR* Owner = TEXT("Abomination");
	static constexpr const TCHAR* Sweep = TEXT("Sweep");
	static constexpr const TCHAR* SweepLeft = TEXT("Sweep_Left");
	static constexpr const TCHAR* Fall = TEXT("Fall");
	static constexpr const TCHAR* Harvest = TEXT("Harvest");
	static constexpr const TCHAR* Eaten = TEXT("Eaten");
	static constexpr const TCHAR* Tear = TEXT("Tear");
	static constexpr const TCHAR* Burst = TEXT("Burst");
	static constexpr const TCHAR* ArmIn = TEXT("ArmIn");
	static constexpr const TCHAR* Sheds = TEXT("Sheds");
	static constexpr const TCHAR* Roars = TEXT("Roars");
	static constexpr const TCHAR* Steps = TEXT("Steps");
	static constexpr const TCHAR* Dies = TEXT("Dies");

	/** The paths of what goes on until it is ended (`Begin`, `LetGo`). */
	static const TCHAR* const Thread;
	static const TCHAR* const Pulls;
	static const TCHAR* const Runs;
	static const TCHAR* const Flies;

	/** Every file it is drawn with besides its body's, loaded ahead with a lair's first floor and with the graveyard. */
	static TArray<FString> Files();

	using FBoss = ACataclysmAbominationBodyCharacter;

	/** A half circle of torn dust before it, and where its limbs dragged, two rows of furrows. */
	static void DragAcross(FBoss& Boss, const FVector& From, double Yaw, float RadiusCm, bool bFromTheLeft);
	/** Its whole weight comes down here. `bCrushes` for the Harvest's, which crushes what it drew there. */
	static void FallOn(FBoss& Boss, const FVector& Feet, double Yaw, float RadiusCm, bool bCrushes);
	/** One of the dead goes into the hole in its chest. */
	static void DrawIn(FBoss& Boss, const AActor& One);
	/** A corpse is torn out at its shoulder; and where one comes down it bursts. */
	static void TearOut(FBoss& Boss, const FVector& At);
	static void BurstAt(FBoss& Boss, const FVector& Where, float RadiusCm);
	/** Its arm goes into the floor here. */
	static void PutTheArmIn(FBoss& Boss, const FVector& Where);
	/** Dead hands break out along this stretch of a lane one after another, in two rows, as what runs below passes them. */
	static void HandsBreakOut(FBoss& Boss, const FVector& From, const FVector& To, float HalfWidthCm, float OverSeconds);
	/** Hands hold this one's legs for a moment. */
	static void HoldTheLegs(FBoss& Boss, const ACharacter& Caught);
	static constexpr float HoldsTheLegsSeconds = 0.8f;
	/** It beats the ground here: cracks run out toward `Yaw`, another way at each blow. */
	static void BeatTheGround(FBoss& Boss, const FVector& Where, double Yaw, int32 Blow);
	static constexpr int32 CracksABlow = 4;
	/** What lies on it runs off it; it roars; it dies. Each as large as its body is drawn. */
	static void ShedEarth(FBoss& Boss);
	static void Roar(FBoss& Boss);
	static void BreakDown(FBoss& Boss);

	/** Begins what goes on. Null without a rendering device, or while its file is not here. */
	static UNiagaraComponent* Begin(const AActor& For, const TCHAR* Path, const FVector& At, double Yaw = 0.0, float Scale = 1.0f);
	/** It makes no more; what it made lives out its time. */
	static void LetGo(TWeakObjectPtr<UNiagaraComponent>& Of);
	/** Moves one of them. */
	static void Move(const TWeakObjectPtr<UNiagaraComponent>& Of, const FVector& To);
	/** Stretches a thread from the hole in its chest to one it eats from. */
	static void Span(const TWeakObjectPtr<UNiagaraComponent>& Of, const FVector& Hole, const FVector& Other);
	/** How long the thread was made. */
	static constexpr float ThreadCm = 400.0f;
};
