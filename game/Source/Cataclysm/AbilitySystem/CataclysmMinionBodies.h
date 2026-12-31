// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACataclysmMinion;
class USceneComponent;
class UMeshComponent;
class UStaticMeshComponent;
struct FCataclysmWeaponSkill;

/** What a part of a machine does besides standing there. */
enum class ECataclysmBodyPartJob : uint8
{
	Stands,
	/** Turns to the enemy in steps, and rocks back or tips forward at a shot. One for each body at most. */
	Head,
	/** Turns and rocks with the head. */
	WithHead,
	/** Leaves at a shot, and is put back shortly before the next one. */
	Shot,
	ShotWithHead,
	/** Stabs out toward the enemy at a strike and slides back in, where it is not seen. */
	Stabs,
};

/** What moves a part from its closed place to its open one. */
enum class ECataclysmBodyPartOpens : uint8
{
	AsPlaced,
	/** A trap's: open while it is armed, closed before and after. */
	AsArmed,
};

/** What a part does when the trap it belongs to goes off. */
enum class ECataclysmBodyPartSetOff : uint8
{
	Stays,
	/** The skill's effect draws it from here on. */
	Hidden,
	Closes,
	/** By `SetOffMoved` and `SetOffTurned`. */
	Moves,
	/** The same, and then it is hidden: the skill's effect goes on from there. */
	MovesAndIsHidden,
	/**
	 * Not seen until then. It opens where the enemy that set the trap off stands, `OpenAt` counted from that enemy's foot,
	 * and after `SetOffHolds` it goes back to where it came from and is seen no more.
	 */
	RisesRoundTheEnemy,
};

/** One static part of a machine. All in centimetres and degrees, as Unreal counts them; the machine looks along +X and stands at Z = 0. */
struct CATACLYSM_API FCataclysmBodyPart
{
	const TCHAR* Mesh = nullptr;
	/** Null for the material the mesh has itself. */
	const TCHAR* Material = nullptr;
	/** Where its turning point is while it is open, and how it is turned then. */
	FVector OpenAt = FVector::ZeroVector;
	FRotator OpenTurned = FRotator::ZeroRotator;
	/** What its closed place adds to the open one. */
	FVector ClosedMoved = FVector::ZeroVector;
	FRotator ClosedTurned = FRotator::ZeroRotator;
	float ClosedSize = 1.0f;
	/** When it begins to open, and for how long it opens. Nought for a part that is open from the first moment. */
	float Starts = 0.0f;
	float Lasts = 0.0f;
	ECataclysmBodyPartJob Job = ECataclysmBodyPartJob::Stands;
	ECataclysmBodyPartOpens Opens = ECataclysmBodyPartOpens::AsPlaced;
	ECataclysmBodyPartSetOff SetOff = ECataclysmBodyPartSetOff::Stays;
	/**
	 * Where it goes as the trap goes off, how long it takes, and how long it stays there; below nought for good. FOR GOOD IT
	 * ONLY MOVES WHERE THE TRAP IS USED UP: one that stays for each enemy keeps that part in its place, as Gut Wire's pegs hold.
	 */
	FVector SetOffMoved = FVector::ZeroVector;
	FRotator SetOffTurned = FRotator::ZeroRotator;
	float SetOffSeconds = 0.1f;
	float SetOffHolds = -1.0f;
	/** For one that `MovesAndIsHidden`: it goes over to the enemy that set its trap off as well. With none, `SetOffMoved` alone. */
	bool bSetOffToTheEnemy = false;
	/** Whether it is drawn out to the length of its trap's wire (`FCataclysmMinionBody::WireHalfCm`). */
	bool bLongAsTheWire = false;
	/** For what shows how far its ground strikes: the radius its model is made for, so that it grows with that ground. Nought for all else. */
	float MadeForGroundCm = 0.0f;
	/** Whether its material's light takes the colour of the skill inside (`FCataclysmMinionBodies::LightParameter`). */
	bool bLightOfTheSkill = false;

	bool IsAShot() const { return Job == ECataclysmBodyPartJob::Shot || Job == ECataclysmBodyPartJob::ShotWithHead; }
	bool GoesWithTheHead() const { return Job == ECataclysmBodyPartJob::WithHead || Job == ECataclysmBodyPartJob::ShotWithHead; }

	/** Where it is, open by this share. Above one it is past its open place. */
	FTransform PlaceOpenBy(float Share) const;

	/** Where it is this long after its opening began, `Starts` included: it swings a little past its open place and comes back. */
	FTransform PlaceAfter(float Seconds) const;
};

/** The clips of a body with bones. Any may be null; then the body keeps what it showed. */
struct FCataclysmBodyClips
{
	const TCHAR* Rises = nullptr;
	const TCHAR* Waits = nullptr;
	const TCHAR* Walks = nullptr;
	const TCHAR* Strikes = nullptr;
	const TCHAR* FallsApart = nullptr;
	/** How a blow it takes shakes it, or null for a body that no blow shakes. Laid over what it does, on its trunk and what hangs from that. */
	const TCHAR* Flinches = nullptr;
	/** The pace `Walks` was made for, so the feet keep to the floor at any other. */
	float WalkMadeCmPerSecond = 0.0f;
	/** How long `Rises` lasts for one that a rule raised (`ACataclysmMinion::RisenAtSeconds`), or nought for as long as the clip. */
	float RaisedRisesInSeconds = 0.0f;
};

/**
 * What one kind of minion looks like: static parts, or one mesh with bones.
 *
 * It is found by what it names. A row that names the skill wins over one that names none, then one that names the minion's
 * type, then one that names the damage type of the skill inside a trap or a gadget. What a row leaves out fits everything.
 */
struct FCataclysmMinionBody
{
	/** The row of `game/Data/WeaponSkills.csv` that places it. */
	const TCHAR* SkillRow = nullptr;
	/**
	 * The row of `game/Data/MinionTypes.csv`. `SkillTrap` and `SkillGadget` for any skill turned into one; for what is no
	 * minion one of the names `FCataclysmMinionBodies` has.
	 */
	const TCHAR* TypeName = nullptr;
	const TCHAR* DamageType = nullptr;

	/** At most `FCataclysmMinionBodies::MostParts`. */
	TConstArrayView<FCataclysmBodyPart> Parts;

	/** The mesh with bones, for a body without `Parts`. */
	const TCHAR* Skeletal = nullptr;
	FCataclysmBodyClips Clips;
	/** How the mesh is turned to look along +X. The project's mannequin looks along +Y. */
	FRotator SkeletalTurned = FRotator(0.0f, -90.0f, 0.0f);
	/** Its size against the mesh's own. Only what is seen: the minion's capsule and every reach stay as they are. */
	float SkeletalSize = 1.0f;

	/**
	 * Where a minion with bones throws its bolts from as its clip strikes: from its foot, along +X the way it looks, in its size in
	 * the game. Nought for one whose bolts are drawn from its middle.
	 */
	FVector ThrowsFrom = FVector::ZeroVector;

	/** How far the head rocks back at a shot, from which pitch to which it swings, and until when it has returned. */
	float RocksBackCm = 0.0f;
	float SwingsFromPitch = 0.0f;
	float SwingsToPitch = 0.0f;
	float RocksForSeconds = 0.5f;

	/** Whether the head whips round to the enemy that sets a trap off, and how far it spins then, in how long. */
	bool bHeadWhipsRound = false;
	float HeadSpinsDegrees = 0.0f;
	float HeadSpinsInSeconds = 0.25f;

	/**
	 * How far from the middle the ends of its wire stand in the models, along Y. Nought for what is no wire. Every part's place
	 * along Y is then moved out or in, so that the ends stand where the wire that sets it off ends (`ACataclysmMinion::WireEnds`).
	 */
	float WireHalfCm = 0.0f;

	/** How long its end is seen when it is destroyed. At most `ACataclysmBodyRemains::MostSeconds`. */
	float EndSeconds = 0.6f;

	/**
	 * For one its player heaves up, sticks into the floor or kicks open. THE RULE PLACES IT AS THE BUTTON IS PRESSED; it is seen from when the
	 * movement that places it strikes, or from when it strikes or goes off itself, if that comes first.
	 */
	bool bComesWithTheBlow = false;

	/**
	 * For such a one: how far round its foot the floor breaks open as it comes (`ECataclysmVisualMoment::Ground` of the skill that placed it). Nought
	 * breaks nothing. And up to how much later than the blow it may come, each at a moment of its own, so that several do not rise as one.
	 */
	float BreaksTheFloorCm = 0.0f;
	float ComesWithinSeconds = 0.0f;

	/**
	 * Each enemy its blows land on shows the `Hit` of the skill that placed it, and its `Pinned` for as long as it is pinned. FOR A MACHINE WHOSE BLOWS ARE
	 * WHAT ITS SKILL DOES; a servant's are its own.
	 */
	bool bShowsItsHits = false;

	/** Moved while it stands it folds up, is dragged along the floor and opens again: the picture alone, for up to a third of a second. */
	bool bIsDraggedWhenMoved = false;

	/**
	 * For a trap its player drives into the floor with the weapon: where that weapon's point goes in, ahead of the player's feet and to the right of them.
	 * THE RULE PLACES THE TRAP THERE (`UCataclysmSkillTemplate::PlaceItsTrapInstead`), so that what is seen and what goes off are one place, beside the
	 * foot and clear of the body. Nought for one that lies at the feet.
	 */
	FVector2D PutDownAtCm = FVector2D::ZeroVector;

	/**
	 * For a machine whose bolt is too thin to be seen in the air from the game's camera: the model that flies in place of the one that lay on it, its
	 * string end at nought and its point along +X. Null for a bolt that flies as it lay.
	 */
	const TCHAR* ShotFliesAs = nullptr;

	/**
	 * THE BODY IT WEARS INSTEAD once its player holds at least `WithAtLeast` of this stat for it, asked with its type's tags and those of the skill that placed
	 * it or lies in it: an enchantment that is seen on the machine itself. Null for none. THAT BODY MAY HAVE ONE TOO, for more of the same stat (a third, a
	 * fourth and a fifth bolt).
	 */
	const FCataclysmMinionBody* With = nullptr;
	const TCHAR* WithStat = nullptr;
	float WithAtLeast = 1.0f;

	const FCataclysmBodyPart* Head() const;
};

/**
 * What a machine does at the moment: when what began, and which way it looks. Everything a part's place is worked out from,
 * so that the machine and what is left of it once it is gone place their parts alike.
 *
 * All moments are in one clock's seconds. A place is seen from where the machine stands.
 */
struct CATACLYSM_API FCataclysmBodyPose
{
	/** For a moment that has not come. */
	static constexpr double Never = -1.0e6;

	/** How long a new shot takes to lie ready, up to the moment the next is due. */
	static constexpr float LoadsInSeconds = 0.4f;
	/** How fast a part that shuts as its trap goes off is shut, and how fast a head whips round then. */
	static constexpr float ShutsInSeconds = 0.06f;
	/** How long a part that moved as its trap went off takes to come back. */
	static constexpr float ComesBackInSeconds = 0.12f;
	static constexpr float FoldsInSeconds = 0.1f;
	static constexpr float StabsInSeconds = 0.06f;
	static constexpr float SlidesInSeconds = 0.4f;
	static constexpr float RocksBackInSeconds = 0.05f;
	static constexpr float SwingsInSeconds = 0.15f;

	/** Before it, none of it is seen. */
	double PlacedAt = Never;
	double ArmedChangedAt = Never;
	double StruckAt = Never;
	/** Below it, its shot is away. */
	double ShotIsBackAt = Never;
	/** MAY LIE AHEAD, for a trap whose going off is seen later than its blows. */
	double WentOffAt = Never;
	/** For one that is moved while it stands: when it folds up, and from when it opens again. */
	double FoldsAt = Never;
	double OpensAgainAt = Never;
	/** When what its trap's going off had taken away began to open again. */
	double BackAt = Never;
	bool bArmed = false;
	/** Its trap went off for one enemy and stays for the next. */
	bool bStays = false;

	/** How long its wire is beside the model's. */
	float WireLength = 1.0f;

	/** The world's directions: of the machine, of its head, and of its head before its trap went off. */
	float StandYaw = 0.0f;
	float HeadYaw = 0.0f;
	float HeadYawBefore = 0.0f;

	/** The foot of the enemy that set it off, seen from where it stands. */
	FVector EnemyAt = FVector::ZeroVector;

	FTransform PlaceOf(const FCataclysmMinionBody& Body, int32 Index, double Time) const;
	bool IsSeen(const FCataclysmMinionBody& Body, int32 Index, double Time) const;

	/** Whether anything of it moves then. */
	bool Moves(const FCataclysmMinionBody& Body, double Time) const;

	/**
	 * Its trap is live again: what had gone opens as it did when it was placed, the first part of it at once.
	 */
	void IsBack(const FCataclysmMinionBody& Body, double Time);

	/**
	 * The same machine folding up again, begun at nought: what opened last shuts first. For one whose time has run out.
	 * `OutSeconds` is how long that takes.
	 */
	FCataclysmBodyPose FoldingUp(const FCataclysmMinionBody& Body, float& OutSeconds) const;

private:
	/** Whether a part is not where it was once its trap has gone off. */
	bool LeavesItsPlace(const FCataclysmBodyPart& Part) const;
	FTransform OwnPlaceOf(const FCataclysmBodyPart& Part, double Time) const;
	FTransform HeadPlace(const FCataclysmMinionBody& Body, const FCataclysmBodyPart& Head, double Time) const;
};

/**
 * THE BODIES OF WHAT THE PLAYER'S SIDE PUTS ON THE FLOOR: minions, turrets, traps and gadgets. A minion with no row here, or
 * with a file of its row missing, keeps the plain cone.
 *
 * A body is a picture and nothing else. Its parts touch nothing, and no rule reads it.
 *
 * The rows stand in one file for each damage type, named in `CataclysmMinionBodyRows.h`.
 */
struct CATACLYSM_API FCataclysmMinionBodies
{
	static constexpr int32 MostParts = 6;
	/** AND FOR ONE BODY SEVEN, the coordinating session's ruling of 2026-12-23: `ShieldWallRound`, an iron shield and three panels a side. AND FOR THE
	 * WIDE BALLISTA with five bolts, its ruling of 2026-12-30, which no row holds by itself: it is another row's `With`. */
	static constexpr int32 MostPartsOfTheRoundWall = 7;

	/** The `TypeName` of what a skill puts on the floor that is no minion (`UCataclysmMinionBodyComponent::GiveTo`). */
	static constexpr const TCHAR* ShieldWall = TEXT("ShieldWall");
	static constexpr const TCHAR* ShieldWallRound = TEXT("ShieldWallRound");
	static constexpr const TCHAR* StandingSword = TEXT("StandingSword");
	/** What is left of that when a row gives the sword back at once: the iron splinters alone. */
	static constexpr const TCHAR* StandingSplinters = TEXT("StandingSplinters");
	static constexpr const TCHAR* PlantedBanner = TEXT("PlantedBanner");
	static constexpr const TCHAR* WhipPost = TEXT("WhipPost");

	/** The colour a part's light has, as its material names it. */
	static const FName LightParameter;

	static TArray<const FCataclysmMinionBody*> All();

	/**
	 * The rows that fit best. MORE THAN ONE where a kind has several bodies: rows that name the same, each a mesh with bones. Its
	 * minions wear them in turn.
	 */
	static TArray<const FCataclysmMinionBody*> FindAll(FName SkillRow, const FString& TypeName, FName DamageType);

	/** The first of them, or null. */
	static const FCataclysmMinionBody* Find(FName SkillRow, const FString& TypeName, FName DamageType);

	/** Where the player who uses this skill puts its trap down (`FCataclysmMinionBody::PutDownAtCm`): nought for a skill none of whose bodies says. */
	static FVector2D PutDownAt(FName SkillRow);

	/** Whether what this trap shows as it goes off comes up round the enemy that set it off (`ECataclysmBodyPartSetOff::RisesRoundTheEnemy`), and not at itself. */
	static bool ComesUpRoundItsEnemy(const ACataclysmMinion& Trap);

	/** The same, for a minion as it stands, or as one that this skill placed. */
	static const FCataclysmMinionBody* For(const ACataclysmMinion& Minion, FName AsPlacedBy = NAME_None);

	/** The damage type of the skill inside a trap or a gadget; none for any other minion. */
	static FName DamageTypeInside(const ACataclysmMinion& Minion);

	/** Every file a body shows, each once. */
	static TArray<FString> FilesOf(const FCataclysmMinionBody& Body);

	/**
	 * Every file the bodies these skills may place show: what names the skill or its minions' types, and what any skill
	 * turned into a trap or a gadget becomes.
	 */
	static TArray<FString> FilesFor(TConstArrayView<FCataclysmWeaponSkill> Skills);

	/** One part, made and hung on `On`. Null when its mesh is not ready. */
	static UStaticMeshComponent* MakePart(AActor& Owner, USceneComponent& On, const FCataclysmBodyPart& Part, FName DamageType);

	/**
	 * Tells every material of `Shown` that has a number of this name what it is. One without it is left as it is, so nothing is
	 * made for it.
	 */
	static void TellTheMaterials(UMeshComponent& Shown, FName Number, float Is);

	/** From 0 to 1, another for each body: a servant's cloth swings by it. */
	static const FName SeedNumber;
	/** The second of the world in which a body falls apart: a servant's eyes go out from then on, and an imp's coals. */
	static const FName FallsAtNumber;

	/**
	 * The glow of the body on `Shown` begins to go out now and is gone in `Seconds`. Its material counts from the moment it is told
	 * (`FallsAtNumber`, `BurnsOutInNumber`), for nothing of a dead creature runs any more.
	 */
	static void ItsGlowGoesOut(UMeshComponent& Shown, float Seconds);
	static const FName BurnsOutInNumber;
	/** One for what serves the player: their own imp is white with ash, the enemy's is not. */
	static const FName ServedNumber;

	/** While one lives, the table holds these rows instead. For tests. */
	struct CATACLYSM_API FScopedRows
	{
		explicit FScopedRows(TConstArrayView<FCataclysmMinionBody> Rows);
		~FScopedRows();
	};
};
