// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class ACataclysmProjectile;
class UStaticMesh;

/**
 * THE MODEL A LOBBED SHOT IS DRAWN AS, in place of the glowing ball alone (falling projectiles, part 3 of 3, the plan the
 * coordinating session approved on 2026-12-14, section C). The shot still flies, strikes and bursts exactly as before:
 * only what is drawn changes.
 *
 * NOT IN `ACataclysmProjectile`, which every projectile skill fires through and so may name no art-pack content
 * (tools/tests/test_projectile_art.py, `test_no_mesh_is_baked_into_the_generic_projectile`), for the reason
 * `FCataclysmFallingArrow` is not.
 *
 * EVERY FOLDER NAMED HERE MUST BE COOKED (`DirectoriesToAlwaysCook`, game/Config/DefaultGame.ini), or the model loads in
 * the editor and is missing from the package. tools/tests/test_package_game.py,
 * `test_every_path_the_game_loads_by_text_is_cooked`, reads every path below and fails when one is not.
 */
struct CATACLYSM_API FCataclysmShotModel
{
	/** The model's object path. */
	const TCHAR* Path = nullptr;

	/**
	 * How large it is drawn: HALF ITS LONGEST SIDE, in centimetres (`ACataclysmProjectile::DrawBodyAs`). A judgement for
	 * the owner's eyes, ruled 2026-12-14.
	 */
	float DrawnRadiusCm = 0.0f;

	/** Whether it is pitched along its flight each step, nose first: an arrow or a sword, not a stone or a bottle. */
	bool bPointsAlong = false;

	/**
	 * The Weapon Meshes row (DT_WeaponMeshes) whose thrown turn lays it tip first and flat side up
	 * (`UCataclysmWeaponMeshes::ThrownTurnFor`), or none for a model drawn as the pack made it.
	 */
	FName TurnOfBase = NAME_None;
};

struct CATACLYSM_API FCataclysmShotModels
{
	/**
	 * HOW LARGE EVERY LOBBED MODEL IS DRAWN, EXCEPT THE CENTURION'S SWORD: half its longest side is the 40 cm radius every
	 * non-piercing lob's glowing ball is drawn at today (`ACataclysmProjectile::DefaultBodyRadiusCm`), so a stone or a
	 * bottle is no bigger than the ball it replaces. A judgement, ruled 2026-12-14.
	 */
	static constexpr float LobDrawnRadiusCm = 40.0f;

	/**
	 * THE CENTURION'S SWORD IS DRAWN 120 cm LONG: at 80 cm, the ball's size, a sword reads as a knife. Ruled 2026-12-14
	 * as "120 cm"; read as its length, because as a half-length it would be a 2.4 m sword over a 4 m circle.
	 */
	static constexpr float CenturionSwordDrawnLengthCm = 120.0f;

	/** The Weapon Meshes row the Centurion's sword is turned by: the sword the player holds, whose mesh it is. */
	static const FName SwordBase;

	/**
	 * HALLOWED GROUNDFALL'S COMET IS 150 cm ACROSS, half its longest side this figure: a judgement for the owner's eyes,
	 * accepted by the coordinating session on 2026-12-14, against the 3 m crater it marks (falling projectiles part 3b).
	 */
	static constexpr float GroundfallCometDrawnRadiusCm = 75.0f;

	static const TCHAR* BoulderPath;
	static const TCHAR* PotionBottlePath;
	/** The heavy bolt a two-handed crossbow lobs, our own model. */
	static const TCHAR* BoltPath;
	static const TCHAR* SwordPath;
	static const TCHAR* CometPath;

	/**
	 * THE MODEL A PLAYER SKILL'S LOB IS DRAWN AS, by its row (`UCataclysmSkillTemplate::SkillRow`), or null for a skill
	 * that keeps the ball. Catapult Stone, Artillery Strike's plain lob, Blood Pyre and Bile Flask.
	 */
	static const FCataclysmShotModel* ForSkillRow(FName Row);

	/** The Centurion's thrown sword. */
	static const FCataclysmShotModel& CenturionSword();

	/** The Gatekeeper's Soulfall. */
	static const FCataclysmShotModel& GatekeeperSoulfall();

	/** Each comet seen falling onto a Hallowed Groundfall crater: Sevarog's comet, 150 cm across, not pointing. */
	static const FCataclysmShotModel& GroundfallComet();

	/**
	 * `Model`'s mesh, loaded, or null where its pack is absent (every worktree). A path that failed to load is not asked
	 * again in this run, as `UCataclysmProjectileSkill::DrawTheWeaponThrownBy` does, so a worktree does not warn on
	 * every throw. A mesh that loaded is kept for the session, so each model loads once, at its first throw.
	 */
	static UStaticMesh* Load(const FCataclysmShotModel& Model);

	/**
	 * DRAW `Shot` AS `Model`: its mesh at its drawn width, pointing along its flight where it should. Does nothing to a
	 * null shot. With no mesh (the pack absent), the shot keeps its glowing ball, and its pointing is still set, so what
	 * points does not hang on the art being present. Returns whether a mesh was laid.
	 */
	static bool Draw(ACataclysmProjectile* Shot, const FCataclysmShotModel& Model);
};
