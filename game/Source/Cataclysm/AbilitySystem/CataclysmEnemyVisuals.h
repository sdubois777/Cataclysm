// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmBodyPlaces.h"
#include "Components/SceneComponent.h"
#include "CataclysmEnemyVisuals.generated.h"

class ACataclysmCharacterBase;
class ACataclysmEnemyCharacter;
class ACataclysmProjectile;
class UNiagaraComponent;

/** When in a creature's attack one of its effects is drawn. */
enum class ECataclysmEnemyMoment : uint8
{
	/** On the body, from the attack's beginning until it lands or is broken off. */
	WindUp,
	/** On the body, once, as the attack lands or its shot leaves. */
	LetGo,
	/** On a shot for as long as it flies, in place of the glow every shot has. */
	Flight,
	/** Once, where the blow lands: where a shot stops, on whom a swing or a charge strikes, or the middle of a circle or point of a cone. */
	Strike,
	/** On the floor under that, for `StaysSeconds`. For a charge once, in the middle of its lane and along it. */
	Stays,
	/** On the body, once, from the beginning of the death movement the row is named after. The effect holds its own delay. */
	Dies,
};

/** Which figure an effect is drawn as large as. */
enum class ECataclysmEnemyVisualSize : uint8
{
	/** As it was made. */
	Made,
	/** The radius the attack strikes in, from the middle to the edge. */
	Radius,
	/** The height of the body it is drawn on. */
	Body,
};

/** One effect of one attack. The rows are in `CataclysmEnemyVisuals<Cataclysm>.cpp`. */
struct FCataclysmEnemyVisual
{
	/** Whose it is: the creature's row in `game/Data/EnemyArchetypes.csv`, or a modifier's name, which whoever draws it then gives. */
	const TCHAR* Owner;
	/** The attack's name in `EnemyAbilities()`, or `FCataclysmEnemyVisuals::Swing`. For `Dies`, how the death movement's name ends. */
	const TCHAR* Name;
	ECataclysmEnemyMoment Moment;
	/** The effect's asset path. */
	const TCHAR* Path;
	/** Where on the body it is drawn, or where a shot is seen to come from. Not read for `Strike` and `Stays`. */
	ECataclysmBodyPlace Place = ECataclysmBodyPlace::Middle;
	ECataclysmEnemyVisualSize Size = ECataclysmEnemyVisualSize::Made;
	/** How large it is at scale one, measured as `Size` says, in centimetres. Not read for `Made`. */
	float MadeSizeCm = 0.0f;
	/** How many of it may be seen at once, over every creature. Those nearest to the player are. */
	int32 MostAtOnce = 1;
	/** For `Stays` only. */
	float StaysSeconds = 0.0f;
	/** Drawn in its place when the one who attacks fights for the player, or null when that looks the same. */
	const TCHAR* PathForThePlayersSide = nullptr;
};

/** What a creature's attack shows on its body before it lands. A creature has one, because it winds up one attack at a time. */
struct CATACLYSM_API FCataclysmWindUpLook
{
	/** Shows this attack's, in place of any before it. `Owner` as `FCataclysmEnemyVisuals` says. */
	void Begin(ACataclysmEnemyCharacter& Creature, FName Attack, int32 Ability, FName Owner = NAME_None);

	/** Ends it once the creature no longer winds that attack up, whatever broke it off. Asked every frame, and at a death. */
	void EndIfBrokenOff(const ACataclysmEnemyCharacter& Creature);

	/** Lets it fade. Its particles live out their time where they are. */
	void End();

	bool IsSeen() const { return bSeen; }

private:
	bool bSeen = false;
	/** The place in `EnemyAbilities()`, or `INDEX_NONE` for the ordinary swing. */
	int32 Ability = INDEX_NONE;
	TArray<TWeakObjectPtr<UNiagaraComponent>> Effects;
};

/**
 * THE EFFECTS OF A CREATURE'S ATTACKS, one table for all of them, as `docs/Enemy_Looks.md` says they look. Begun 2026-12-23.
 *
 * AN ATTACK WITH NO ROW LOOKS AS IT DID, and so does one whose files are not all here: all or nothing for one attack, as for a skill
 * (`FCataclysmSkillVisuals`). NO RULE LIES HERE: when an attack lands, what it reaches and what its warning marks is asked of nobody else.
 *
 * MANY AT ONCE. A fixed number of each effect is seen, the nearest to the player first, and the engine keeps finished ones to use again. A
 * SHOT IN THE AIR IS NEVER TAKEN AWAY for another, because it is its own warning; one too many has the glow every shot has.
 *
 * EVERY ONE IS DRAWN BEFORE THE WARNINGS ON THE FLOOR, so none covers one.
 *
 * `Owner`, WHERE A FUNCTION HAS ONE, is whose rows are drawn. None is the creature's own; a modifier gives its name.
 */
struct CATACLYSM_API FCataclysmEnemyVisuals
{
	/** What a creature's ordinary swing is called here, for one whose swing is no ability. */
	static const TCHAR* const Swing;

	/** Each is drawn at this, before every warning on the floor, whose markers are at 0 (`ACataclysmTelegraphMarker`). */
	static constexpr int32 DrawnBeforeWarnings = -10;

	/** GROUND THAT HURTS AND THE PLAYER'S OWN BURNING GROUND, under all that a skill opens in the floor, throws, stands or strikes with. From below:
	 *  the floor, this, what is opened or burnt into the floor, every effect, the red warnings. The owner, 2026-12-25: "the emberhurl effect itself is
	 *  appearing under other ground effects like burning ground and such". For a decal it is the order among decals, which all lie under every effect. */
	static constexpr int32 BurningGround = DrawnBeforeWarnings - 2;

	static TConstArrayView<FCataclysmEnemyVisual> Table();

	/** Whether this attack draws effects of its own: it has rows, and the file of each is here. */
	static bool HasOwn(FName Owner, FName Attack);

	/** Whether it has one for this moment. */
	static bool HasOwn(FName Owner, FName Attack, ECataclysmEnemyMoment Moment);

	static TArray<FString> FilesOf(FName Owner);

	/** Asked as a creature comes into the world, because an attack never waits for its picture. */
	static void LoadAhead(FName Owner);

	/** What the rows of whoever attacks stand under. None for one that has none. */
	static FName OwnerOf(const AActor* Attacker);

	/**
	 * WHILE ONE LIVES, THIS CREATURE'S ATTACK IS LANDING: a shot fired is that attack's, and once its strike was drawn its blows show that in
	 * place of the burst every blow draws. Around each call that makes a creature's attack.
	 */
	struct CATACLYSM_API FScopedAttack
	{
		FScopedAttack(const AActor* Attacker, FName Attack, FName Owner = NAME_None);
		/**
		 * One of its abilities, as it lands: its wind-up's look ends, and what it lets go is drawn.
		 *
		 * A CIRCLE OR A CONE THE CONTROLLER WARNED OF is struck here too, once and where that warning lay. An attack that draws its own
		 * warnings (`bDrawsNoMarker`) strikes where only its own code knows, which calls `PlayStrike` before its blows.
		 */
		FScopedAttack(AActor* Attacker, int32 Ability, const FVector& AimedAt);
		/** A blow of a shot, which lands long after its attack. */
		explicit FScopedAttack(const ACataclysmProjectile& Shot);
		~FScopedAttack();
		FScopedAttack(const FScopedAttack&) = delete;
		FScopedAttack& operator=(const FScopedAttack&) = delete;

	private:
		void Set(const AActor* Attacker, FName Attack, FName Owner);
		TWeakObjectPtr<const AActor> AttackerBefore;
		FName AttackBefore;
		FName OwnerBefore;
		bool bStrikeBefore = false;
	};

	/** This one's attack that is landing now, or none. */
	static FName LandingOf(const AActor* Attacker);

	/** Whether the blow landing now is this attacker's and its strike was drawn, or will be where its shot stops. */
	static bool DrawsTheBlowLanding(const AActor* Attacker);

	/** Gives a shot its attack's flight. False when it has none, or none may begin: it then needs the glow every shot has. */
	static bool BeginShot(ACataclysmProjectile& Shot);

	/** Draws what an attack shows where it strikes, and what stays there. It is turned as its creature is where it strikes round itself, or by `Yaw`. */
	static void PlayStrike(const ACataclysmCharacterBase& Attacker, FName Attack, const FVector& At, float RadiusCm, const AActor* Struck,
						   FName Owner = NAME_None, TOptional<float> Yaw = {});

	/** Draws a charge's strike on one it runs through, before that blow. */
	static void PlayOnTheOneRunThrough(const ACataclysmCharacterBase& Attacker, FName Attack, const AActor& Struck, FName Owner = NAME_None);

	/** Draws what a charge leaves on the ground it runs over, once. */
	static void PlayAlongItsLane(const ACataclysmCharacterBase& Attacker, FName Attack, const FVector& From, const FVector& To,
								 float HalfWidthCm, FName Owner = NAME_None);

	/** Draws an effect once at a place of its body. */
	static void PlayOnTheBody(const ACataclysmCharacterBase& Attacker, FName Attack, ECataclysmEnemyMoment Moment, FName Owner = NAME_None);

	/**
	 * Draws one effect of a creature at a place in the world, for what an order of its does far from its body. `bEnded`: the caller moves it
	 * and ends it with `EndOne`; otherwise it ends by itself. Null when nothing is drawn.
	 */
	static UNiagaraComponent* PlayAt(const ACataclysmCharacterBase& Creature, FName Attack, ECataclysmEnemyMoment Moment, const FVector& At, float YawDegrees,
									 bool bEnded);

	/** Lets one fade that `PlayAt` gave, and forgets it. */
	static void EndOne(TWeakObjectPtr<UNiagaraComponent>& Effect);

	/** Keeps what hangs on a body in this size, however large that body is. Where it hangs moves out with the body. */
	static void KeepItsSize(USceneComponent& Effect, const FVector& Size);

	/** Draws what belongs to the movement a creature dies with. It hurts nobody: a death has no blow. */
	static void PlayDeath(const ACataclysmCharacterBase& Creature, const FString& Movement);

	/** Which of those seen ends for one more at this distance: its index, `INDEX_NONE` when there is room, or `NotThisOne`. */
	static constexpr int32 NotThisOne = -2;
	static int32 WhichEnds(TConstArrayView<double> DistancesNow, double Distance, int32 MostAtOnce);

	/** Ends everything seen in a world at once: a floor is being taken down. */
	static void EndAllIn(const UWorld* World);

	/** One effect asked for. The harness has no rendering device, so none is ever made there. */
	struct FAsked
	{
		FName Owner;
		FName Attack;
		ECataclysmEnemyMoment Moment = ECataclysmEnemyMoment::WindUp;
		const TCHAR* Path = nullptr;
		FVector At = FVector::ZeroVector;
		float Scale = 1.0f;
		/** Which way it is turned, in degrees. */
		float Yaw = 0.0f;
	};

	/** FOR TESTS ONLY: every effect counts as here or as missing, and what was asked for is kept. */
	struct CATACLYSM_API FScopedTestAnswer
	{
		explicit FScopedTestAnswer(bool bEveryEffectLoads);
		~FScopedTestAnswer();
		TArray<FAsked> Asked;
		/** How many wind-ups that were seen have ended. */
		int32 WindUpsEnded = 0;
		/** The table for as long as it lives, when it holds anything. */
		TArray<FCataclysmEnemyVisual> InPlaceOfTheTable;
	};
};

/**
 * WHAT A CREATURE'S SHOT LOOKS LIKE. The shot flies from the middle of the body, as its rules say; this is SEEN to come from the hand or the
 * muzzle and joins the true way within the first stretch. It lets its effects fade as the shot goes, so a tail of smoke outlives the shot.
 */
UCLASS()
class CATACLYSM_API UCataclysmEnemyShotLook : public USceneComponent
{
	GENERATED_BODY()

public:
	UCataclysmEnemyShotLook();

	/** The way in which a shot is seen to come together with its true one, in centimetres flown, once that has reached the hand. */
	static constexpr float JoinsWithinCm = 150.0f;

	/**
	 * What is left of the distance to the hand after a shot has flown this far, along its flight, to its right and up.
	 *
	 * IT IS NEVER SEEN TO MOVE BACK. A muzzle ahead of the body is where the shot is seen until the true one has come as far.
	 */
	static FVector LeftOf(const FVector& FromTheHand, float FlownCm);

	/** False when none of its effects may be seen. */
	bool Begin(ACataclysmProjectile& Shot, const ACataclysmCharacterBase& Attacker, FName Attack, FName Owner);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	FName Attack;
	/** Whose rows it is drawn with. */
	FName RowsOwner;

	/** How high above the floor its effects were last told they are, or below nought before that. */
	float ToldHeightCm = -1.0f;

private:
	void TellTheHeight();
	void Stopped(ACataclysmProjectile* Shot);

	/** From the shot to the place it is seen to come from, in the shot's own space. */
	FVector FromTheHand = FVector::ZeroVector;
	TArray<TWeakObjectPtr<UNiagaraComponent>> Effects;
};
