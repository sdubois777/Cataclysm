// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmWeaponMeshes.generated.h"

class AActor;
class UDataTable;
class UStaticMesh;

/**
 * Which mesh is drawn in the hand for a weapon base, and how big.
 *
 * WHAT THIS EXISTS FOR. Issue #1125. No weapon was drawn anywhere in this game.
 * A player equipped a Greataxe, its stats and its six skills changed, and
 * nothing on screen changed at all. A search of the whole codebase for mesh
 * attachment found two socket uses in total: the camera boom on the player, and
 * `ACataclysmBruteCharacter` holding a rock.
 *
 * THE MAPPING IS DATA, NOT CODE, so changing which mesh a Greatsword draws costs
 * no rebuild. It lives in the Weapon Meshes sheet of
 * `docs/All_Things_Cataclysm.xlsx`, becomes `game/Data/WeaponMeshes.csv`, and
 * becomes `DT_WeaponMeshes`. `game/docs/weapon-source-assets.md` records the
 * measurements behind each choice.
 *
 * WHY A SEPARATE TABLE FROM ITEM BASES. A mesh path is an art binding rather
 * than a design decision, so a new weapons pack moves one table instead of
 * editing the design's own sheet. `FCataclysmWeaponMeshRow` says more about it.
 */
UCLASS()
class CATACLYSM_API UCataclysmWeaponMeshes : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Where DT_WeaponMeshes lives. */
	static const TCHAR* TableAssetPath;

	/**
	 * The socket on the Mannequin's right and left hands.
	 *
	 * BOTH SHIP WITH THE SKELETON and neither had to be authored. `SK_Mannequin`
	 * carries `HandGrip_R` on the `hand_r` bone and `HandGrip_L` on `hand_l`,
	 * along with `weapon_r_muzzle` for the firearm animation sets this project
	 * does not use. Read out of the mesh on 2026-09-01 rather than assumed.
	 */
	static const FName RightHandSocket;
	static const FName LeftHandSocket;

	/** Loads DT_WeaponMeshes, saying loudly in the log when it cannot. */
	static const UDataTable* LoadTable();

	/**
	 * THE WEAPON SOMEBODY HOLDS OF A TYPE, for a skill that throws, plants or lodges it: `Weapon_Sword_Falchion` when `OfType` is
	 * `Weapon_Sword` and a Falchion is worn. `OfType` itself, a type's first base, when nobody is named, nothing is worn or it is
	 * another type, as when a trap throws after its owner changed weapons. Since each base has a model of its own a thrown
	 * Falchion would otherwise fly as a plain sword. OF TWO OF THE TYPE the one in the hand that `SkillRow` strikes from
	 * (`ACataclysmPlayerCharacter::StrikesFromTheLeft`), and the right hand's when no skill is named. That hand changes with the
	 * next blow, so what flies and stays keeps the answer (`ACataclysmProjectile::ThrownBase`). 2026-12-31.
	 */
	static FName WornAs(const AActor* Whose, FName OfType, FName SkillRow = NAME_None);

	/**
	 * HOW WELL KEPT THAT WEAPON IS DRAWN, 0 beaten to 1 pristine, by its item's quality (`CataclysmPlayerFigure::ConditionOfItem`): of the one `WornAs` finds
	 * for the same three. `CataclysmPlayerFigure::AsMade` when it finds none, and for everybody who is no player: an enemy's weapon is as it was made.
	 * The owner, 2026-12-31: "Could we "paint" items based on their quality?"
	 */
	static float WornKept(const AActor* Whose, FName OfType, FName SkillRow = NAME_None);

	/**
	 * Whether a base has a model that no other base shares: those lie in their type's folder under `/Game/Models/Weapons/`. A base without
	 * one is held with its type's first model. 2026-12-31.
	 */
	static bool HasAModelOfItsOwn(const UDataTable* Table, FName Base);

	/** Whether this is the model of a fist weapon, which lies round the hand and is not held in it. */
	static bool IsWornOnTheHand(const UStaticMesh& Mesh);

	/** The asset path of the mesh a base draws; empty when it draws none or has no row. */
	static FString AssetPathFor(const UDataTable* Table, FName Base);

	/** Every mesh the table names, once each, so that a change of weapon in a fight has nothing to load. */
	static TArray<FString> AllAssetPaths(const UDataTable* Table);

	/**
	 * The mesh a base draws, and the scale to draw it at.
	 *
	 * @param Table     DT_WeaponMeshes, or null
	 * @param Base      the ItemBases row name, which is this table's row name too
	 * @param OutScale  the scale to draw at. Left alone when nothing is found,
	 *                  so a caller that ignores the return value still has 1.
	 * @return the mesh, or null both when the base draws nothing on purpose and
	 *         when it has no row at all. **Those two are not the same** and the
	 *         caller cannot tell them apart from here; `HasRowFor` below can.
	 */
	static UStaticMesh* MeshFor(const UDataTable* Table, FName Base,
								float& OutScale);

	/**
	 * Whether the table has a row for this base at all.
	 *
	 * SEPARATE FROM MeshFor BECAUSE "DRAWS NOTHING" AND "NOBODY SAID" ARE
	 * DIFFERENT and issue #1125 asked for the difference to be visible:
	 * "Drawing nothing is a reasonable answer; drawing nothing silently is
	 * not." A row may name no mesh, though since 2026-12-31 every one does. A base with no row is a mistake,
	 * and the player character logs it as one.
	 */
	static bool HasRowFor(const UDataTable* Table, FName Base);

	/**
	 * Where a base's mesh sits on the hand socket: the hand component's relative
	 * transform, which puts the row's grip point on the socket and draws the mesh
	 * at `Scale`. A base with no row is held at its origin.
	 *
	 * THE OWNER, 2026-11-27: "he's holding the greatsword by the tip.. instead of
	 * the handle". The grip point and turn are data (`FCataclysmWeaponMeshRow`'s
	 * GripX to GripRoll), so a correction costs no rebuild.
	 *
	 * @param Scale           the scale `MeshFor` gave, so the two always agree
	 * @param bInTheLeftHand  a fist weapon is worn, made for the right hand and mirrored for the left; no other weapon is
	 */
	static FTransform GripFor(const UDataTable* Table, FName Base, float Scale, bool bInTheLeftHand = false);

	/**
	 * The arithmetic `GripFor` does, apart from the table: rotate by
	 * `GripRotation`, scale by `Scale`, then move so the mesh point `GripPoint`
	 * lands on the socket's origin.
	 */
	static FTransform GripFrom(const FVector& GripPoint, const FRotator& GripRotation, float Scale);

	/**
	 * The turn that lays a thrown weapon in flight: tip first, flat side up. A projectile actor faces its travel (+X),
	 * so this is the body's turn relative to the projectile.
	 *
	 * THE OWNER, 2026-12-09: "yes, draw sword models on thrown swords", then "yes, draw the dagger and axes too".
	 * The coordinating session ruled, as judgements, that the blade's flat faces up to the top-down camera, that the
	 * tip leads, and that nothing spins.
	 *
	 * BUILT ON THE HAND'S OWN TURN, so the row's grip figures are read once for both. After the grip turn the end
	 * that points away from the hand lies along the mesh's +Z for every weapon this game throws: a blade of our own and the
	 * axes' head without a turn, a blade of the bought pack turned 180 degrees about X (`GripRoll`). Their width lies along X.
	 * This turn then sends +Z along the travel and X across it on the ground, so the flat faces up. Measurements in
	 * `game/docs/weapon-source-assets.md`.
	 */
	static FQuat ThrownTurnFrom(const FRotator& GripRotation);

	/** `ThrownTurnFrom` with the base's grip turn out of the table; no turn for a base with no row. */
	static FQuat ThrownTurnFor(const UDataTable* Table, FName Base);

	/**
	 * Where a thrown weapon's mesh sits on the projectile: turned by `ThrownTurnFor`, drawn at the hand's `Scale`,
	 * and moved back along the travel so its leading end is at the shot's centre, which is where the shot strikes.
	 *
	 * THE LEADING END IS READ OFF THE MESH'S OWN BOUNDS, because the origin is seldom at an end: a weapon of our own has it in
	 * the middle of the hand, 70 cm behind a sword's tip and 72 behind an axe's head.
	 *
	 * A WEAPON THAT SPINS IS CENTRED INSTEAD: the middle of its bounds at the shot's centre, so it turns about its own
	 * middle. A spinning weapon has no end that stays in front. A judgement of the writing session, 2026-12-09.
	 *
	 * @param MeshBounds  the mesh's bounds in its own space, `UStaticMesh::GetBounds()`
	 * @param Scale       the scale `MeshFor` gave, the one the hand draws
	 * @param bSpins      whether the skill spins it (`UCataclysmProjectileSkill::SpinningThrowRows`)
	 */
	static FTransform ThrownFor(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds, float Scale,
		bool bSpins = false);

	/** How much of the way from its origin to its far end the part of a weapon that strikes lies: an axe's edge, a blade near its point. */
	static constexpr double StrikingPartOfItsLength = 0.85;

	/** Where that is, in the mesh's own space. */
	static FVector StrikingPart(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds);

	/** How a weapon sits in a body: one with an edge has its haft down and back out of it, one with a point its hilt up and back out of it. */
	static constexpr double LodgedEdgePitch = -35.0;
	static constexpr double LodgedPointPitch = -105.0;

	/** Where a weapon lies whose striking part is at `Where` in a body it flew into along `Toward`. */
	static FTransform LodgedFor(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds, float Scale, const FVector& Where,
		const FVector& Toward);

	/**
	 * How a weapon stands in the floor it was driven into: its striking end down, and its grip 12 degrees back toward whoever drove it in.
	 * NOT `LodgedPointPitch`: that is 15 degrees below level, which is right in a body that stands and lays a sword in the floor flat on it.
	 */
	static constexpr double InTheFloorPitch = -168.0;

	/** Where a weapon stands whose striking part is at `Where` in the floor, driven in by somebody who faced along `Toward`. */
	static FTransform StandingInTheFloorFor(const UDataTable* Table, FName Base, const FBoxSphereBounds& MeshBounds, float Scale, const FVector& Where,
		const FVector& Toward);
};
