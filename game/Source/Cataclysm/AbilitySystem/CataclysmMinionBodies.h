// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ACataclysmMinion;
class USceneComponent;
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
	/** Whether its material's light takes the colour of the skill inside (`FCataclysmMinionBodies::LightParameter`). */
	bool bLightOfTheSkill = false;

	bool IsAShot() const { return Job == ECataclysmBodyPartJob::Shot || Job == ECataclysmBodyPartJob::ShotWithHead; }
	bool GoesWithTheHead() const { return Job != ECataclysmBodyPartJob::Stands && Job != ECataclysmBodyPartJob::Shot; }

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
	/** The pace `Walks` was made for, so the feet keep to the floor at any other. */
	float WalkMadeCmPerSecond = 0.0f;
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
	/** The row of `game/Data/MinionTypes.csv`. `SkillTrap` and `SkillGadget` for any skill turned into one. */
	const TCHAR* TypeName = nullptr;
	const TCHAR* DamageType = nullptr;

	/** At most `FCataclysmMinionBodies::MostParts`. */
	TConstArrayView<FCataclysmBodyPart> Parts;

	/** The mesh with bones, for a body without `Parts`. */
	const TCHAR* Skeletal = nullptr;
	FCataclysmBodyClips Clips;
	/** How the mesh is turned to look along +X. The project's mannequin looks along +Y. */
	FRotator SkeletalTurned = FRotator(0.0f, -90.0f, 0.0f);

	/** How far the head rocks back at a shot, how far it tips forward, and until when it has returned. */
	float RocksBackCm = 0.0f;
	float TipsForwardDegrees = 0.0f;
	float RocksForSeconds = 0.5f;

	/** How long its end is seen when it is destroyed. At most `ACataclysmBodyRemains::MostSeconds`. */
	float EndSeconds = 0.6f;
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

	/** The colour a part's light has, as its material names it. */
	static const FName LightParameter;

	static TArray<const FCataclysmMinionBody*> All();

	/** The row that fits best, or null. */
	static const FCataclysmMinionBody* Find(FName SkillRow, const FString& TypeName, FName DamageType);

	/** The same, for a minion as it stands. */
	static const FCataclysmMinionBody* For(const ACataclysmMinion& Minion);

	/** The damage type of the skill inside a trap or a gadget; none for any other minion. */
	static FName DamageTypeInside(const ACataclysmMinion& Minion);

	/** Every file a body shows, each once. */
	static TArray<FString> FilesOf(const FCataclysmMinionBody& Body);

	/**
	 * Every file the bodies these skills may place show: what a skill's own row or its minions' types name, and what any
	 * skill turned into a trap or a gadget becomes.
	 */
	static TArray<FString> FilesFor(TConstArrayView<FCataclysmWeaponSkill> Skills);

	/** One part, made and hung on `On`. Null when its mesh is not ready. */
	static UStaticMeshComponent* MakePart(AActor& Owner, USceneComponent& On, const FCataclysmBodyPart& Part, FName DamageType);

	/** While one lives, the table holds these rows instead. For tests. */
	struct CATACLYSM_API FScopedRows
	{
		explicit FScopedRows(TConstArrayView<FCataclysmMinionBody> Rows);
		~FScopedRows();
	};
};
