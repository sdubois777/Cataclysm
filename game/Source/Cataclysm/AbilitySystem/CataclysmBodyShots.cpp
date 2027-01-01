// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmDeathSign.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Animation/Skeleton.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmAbyssalWardenCharacter.h"
#include "Character/CataclysmAnglerCharacter.h"
#include "Character/CataclysmArcherCharacter.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmCenturionCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmCorruptedStalkerCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmDiverCharacter.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Character/CataclysmDroppedEyeCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmGorgeCharacter.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "Character/CataclysmGunnerCharacter.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmImpBodies.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmLegionaryCharacter.h"
#include "Character/CataclysmLichCharacter.h"
#include "Character/CataclysmNailerCharacter.h"
#include "Character/CataclysmPallbearerCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmRiftCharacter.h"
#include "Character/CataclysmRiftDuelistCharacter.h"
#include "Character/CataclysmShieldbearerCharacter.h"
#include "Character/CataclysmSplintererCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmUnburiedCharacter.h"
#include "Character/CataclysmVoidBodies.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Character/CataclysmWalkingGraveCharacter.h"
#include "Character/CataclysmWatcherCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenDungeon.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Player/CataclysmPlayerController.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "SceneView.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmBodyShots=<folder>`: DEVELOPMENT ONLY. Puts War's machines, the iron jaw, the lantern staff and Death's servants on a dungeon floor,
 * saves pictures of them from the game's own camera, and quits. `tools/body_shots.py` starts it. It has no automated test: it is
 * a camera, and its pictures are its check. The way it finds its floor is `CataclysmReaperShots.cpp`'s.
 *
 * The scene `film` saves 30 pictures a second of machines being placed, striking, going off and ending. The scene `cost` saves
 * none: it logs the frame time of twenty Ballistas in a fight, with their bodies and with the plain cone in turn; `cost_servants` that of
 * Death's four servants, five of each, whose bodies have bones and clips, and `cost_mages` that of twenty Skeletal Mages at the game's 8 m.
 *
 * THE SCENES `servants` AND `servants_5m` ARE A REAL FIGHT, filmed: the player raises the four with the skills that raise them, by the keys
 * that cast them, so that nothing here can differ from the game; they run to an enemy, strike it by their own brains and fall apart. `mage` is
 * the same with one Skeletal Mage and nobody else, `mage_3m` his throw from nearer than the game's camera comes, `three` the fight of the other three. THE GAME'S FLOOR IS BRIGHT GREY BLOCKS TODAY. The scenes `room` and those of the servants stand on the films' own stone
 * (made for the run by generate_film_stone.py and not kept), the servants on that stone almost black. `-CataclysmBodyShotsFloor=` and
 * `-CataclysmBodyShotsWalls=` name its materials, as the films' own options do: no packaged game holds them.
 *
 * THE SCENES OF VOIDLINGS, IMPS AND THE CORRUPTED SENTINEL stand on the dungeons' new stone in the light chosen for them on 2026-12-23
 * (`TheNewLight`), because the game has neither yet. `voidling_3m` shows one with each movement once, by the game's own rules; in the
 * others they fight the player by their own brains and die from a blow of the player's.
 *
 * THE PALLBEARER, THE NAILER, THE GORGE AND THE SPLINTERER, since 2026-12-30: `<name>_moves` shows two of each without a brain, walking at
 * the camera, turning, struck from four sides, stunned, knocked over, afraid and dying each its own way; `<name>_fights` one by its own
 * brain from near; `group_<name>` those who stand together in a dungeon, on the game's own floor from the game's own camera; `cost_<name>`
 * twenty with their bodies and with the plain cone in turn.
 *
 * THE UNBURIED AND THE WALKING GRAVE the same way, since 2026-12-31. The player runs in a curve before ten Unburied, and the Grave loses a
 * coffin at a time: two Unburied climb out of each and fight on.
 *
 * THE WATCHER AND THE ANGLER the same way, since 2026-12-24: `_wait` standing, `_walks` walking past the camera, and `watcher` and `angler` a
 * fight by their own brains, in which every attack comes in its turn. The Watcher spits an eye there and loses half its health. In its fight
 * the camera goes back to 12 m by the game's own rule.
 *
 * WEAKENED ENEMIES, since 2027-01-01: `ash_plain`, `ash` and `ash_all` are seven of them as they are, weakened, and weakened with rime and rot, from the
 * game's camera; the same names with `_small` and `_large` at the end are from near. `ash_rift` is an Abyssal Rift that the aura weakens, `ash_shroud`
 * the player in Grave Shroud, `ash_film` five who walk into Pall of Ending and out again. `ash_mounds_plain`, `ash_mounds` and `ash_mounds_all` are a Walking
 * Grave and two Unburied in the same three ways. `ash_bone_choir` and `ash_wraithwalk` are films of four enemies that the two skills slow: the log says
 * in which picture. `ash_cost` is forty Imps with ash and without it in turns, and the graphics card's time of both in the log. With `-CataclysmBodyShotsLava=<seed>` every scene stands on
 * Demonic's lava islands of that seed.
 */
namespace CataclysmBodyShots
{
	constexpr int32 FramesPerSecond = 60;
	constexpr float SettleSeconds = 4.0f;
	constexpr double MostSecondsToAFloor = 900.0;
	constexpr float FilmSeconds = 5.5f;
	constexpr int32 FramesPerFilmPicture = 2;
	/** When the film's machines strike, its traps go off, and its machines end. */
	constexpr float StrikesAtSeconds[] = {1.4f, 2.4f};
	constexpr float GoesOffAtSeconds = 3.0f;
	constexpr float EndsAtSeconds = 4.2f;
	/** The servants' fight: how long it is filmed, and when they end. */
	constexpr float FightSeconds = 12.0f;
	constexpr float FightEndsAtSeconds = 10.0f;
	/** How long a key is held that casts. */
	constexpr float KeyHeldSeconds = 0.1f;
	/** How bright the films' stone is as a dark floor. Its own number is 0.5. */
	constexpr float DarkStone = 0.08f;
	constexpr int32 CostTurns = 12;
	constexpr int32 CostFrames = 300;
	constexpr int32 CostFramesLeftOut = 120;
	constexpr int32 CostMinions = 20;
	/** How many enemies an aura turns to ash at once (`FCataclysmDeathSigns::MostAshen`). */
	constexpr int32 CostAshen = FCataclysmDeathSigns::MostAshen;

	enum class EMade : uint8
	{
		/** A minion of the type `Name`, summoned by the skill `Skill`. */
		Minion,
		/** A trap that holds the skill `Skill`, of the damage type `Name`. */
		Trap,
		/** The same, worn by the player. */
		WornTrap,
		/** A gadget made of the skill of the Special slot of the weapon `Skill`, of the damage type `Name`, cast by its own clock. */
		GadgetOfTheSlot,
		/** No minion: an empty actor with the body that names `Skill` and `Name`. */
		Thing,
	};

	/** Where it stands in cm from the player: +X is up in the picture, +Y is right. */
	struct FStand
	{
		EMade Made = EMade::Minion;
		const TCHAR* Skill = nullptr;
		const TCHAR* Name = nullptr;
		FVector2D At = FVector2D::ZeroVector;
		/** Which way one of the player's dead looks in a still picture: 0 is up the picture, 180 is into the camera. */
		float Yaw = 0.0f;
	};

	enum class EStone : uint8
	{
		/** The floor and the walls as the game has them. */
		AsTheyAre,
		OurStone,
		DarkStone,
		/** The dungeons' new stone in their new light. */
		NewLight,
	};

	enum class ECreature : uint8
	{
		Voidling,
		Imp,
		Sentinel,
		Hellhound,
		Lich,
		Watcher,
		Angler,
		DroppedEye,
		/** Whichever class the scene names. */
		OfAClass,
	};

	/** An enemy of a scene. */
	struct FCreature
	{
		ECreature Kind = ECreature::Imp;
		/** Which of its kind's bodies; the Sentinel has one. */
		int32 Body = 0;
		FVector2D At = FVector2D::ZeroVector;
		float Yaw = 180.0f;
		/** When it claws its way out of the ground in a film; it stands there from the beginning when this is below nought. */
		float ComesAt = -1.0f;
		/** For `OfAClass`, and the rung of the ladder of rarities it stands on: 0 for Common, 2 for Legendary, 4 for Boss. */
		UClass* Class = nullptr;
		int32 Rung = 0;
		/** For `OfAClass`: whose creature it is, or null for Demonic. */
		const TCHAR* Type = nullptr;
		/** It is a thing with a model and no body, as a rift is. */
		bool bAThing = false;
	};

	/** What Death has done to all the enemies of a scene. */
	enum class EDeaths : uint8
	{
		Nothing,
		Weakened,
		/** And slowed by half, and rotting from a wound. */
		WeakenedSlowedAndRotting,
	};

	enum class EDeed : uint8
	{
		Runs,
		Strikes,
		IsStruck,
		IsStunned,
		IsKnockedDown,
		IsAfraid,
		/** Or down to the share `Way.X`, if one is given. */
		LosesHalfItsHealth,
		Dies,
	};

	/** What an enemy without a brain does in a film, or what is done to it, from `Seconds` on. */
	struct FDeed
	{
		EDeed Does = EDeed::Dies;
		float Seconds = 0.0f;
		float Lasts = 0.0f;
		/** Which of the scene's enemies, or `INDEX_NONE` for all. */
		int32 Who = 0;
		/** Where it goes, or from where it is struck. */
		FVector2D Way = FVector2D::ZeroVector;
	};

	/** A press of the key of the slot `Slot` with the weapon `Weapon` of Death in the hand, `Seconds` into the film, pointed at `At`. */
	struct FCast
	{
		float Seconds = 0.0f;
		const TCHAR* Weapon = nullptr;
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::Ultimate;
		FVector2D At = FVector2D::ZeroVector;
		bool bAtTheEnemy = false;
		const TCHAR* Type = TEXT("Death");
	};

	struct FScene
	{
		FString Name;
		TArray<FStand> Stands;
		float CameraCm = 800.0f;
		bool bFilm = false;
		bool bCost = false;
		/** Filmed while what stands here fights an enemy by its own brain. */
		bool bFight = false;
		EStone Stone = EStone::AsTheyAre;
		/** What the player casts in a film of a fight. `Stands` is then only what has to be loaded, and is gone when the film begins. */
		TArray<FCast> Casts;
		/** Where the enemy of a fight stands from the player. */
		FVector2D EnemyAt = FVector2D(0, 300);
		/** Of each kind that has been raised only the first stays, so that it is seen alone. */
		bool bOneAlone = false;
		/** From when on one the player raised is struck, once, as soon as it neither rises nor strikes; never when this is below nought. */
		float StruckAt = -1.0f;
		/** Above nought: only when it has walked for so long without a stop. A walk begins when its own brain sees the enemy, and no figure here says when. */
		float StruckWalkingFor = 0.0f;
		/** How long a fight is filmed, and when those in it end. */
		float Seconds = FightSeconds;
		float EndsAt = FightEndsAtSeconds;
		/** Above nought: seen from so near, at the game's angle, with the first of the raised in the middle. The game's own camera stops at 5 m. */
		float NearCm = 0.0f;
		/** Seen from there in `NearCm`, but THE CAMERA STANDS STILL and looks at this place from the scene's middle, so wide in degrees. */
		TOptional<FVector2D> StillAt;
		float StillDegrees = 90.0f;
		/** The enemies of the scene, who fight the player by their own brains if `bTheirOwnBrains`, and what else happens to them. */
		TArray<FCreature> Creatures;
		bool bTheirOwnBrains = false;
		/** Above nought: from when on their own brains notice anybody. Until then they go about as if nobody were there. */
		float NoticesAt = 0.0f;
		TArray<FDeed> Deeds;
		/** The scene stands before a wall that is behind it in the picture, and its enemies one metre from that wall. */
		bool bAtAWall = false;
		/** Where the player stands from the scene's middle. */
		FVector2D PlayerAt = FVector2D::ZeroVector;
		/** Above nought: the player runs round the scene's middle in a ring of this radius, from `PlayerAt` on. */
		float RunsRoundCm = 0.0f;
		float RunsFrom = 0.0f;
		/** The log says in every picture where each bone is whose name holds this, so that the way of a standing hand can be read. */
		const TCHAR* StepBones = nullptr;
		float RunsUntil = 0.0f;
		EDeaths OnThem = EDeaths::Nothing;
		/** The player wears Grave Shroud's linen; or burns Pall of Ending from 0.3 s of a film to its end. */
		bool bInTheShroud = false;
		bool bPallOfEnding = false;
	};

	const TCHAR* const War = TEXT("War");
	/** Half the player's breadth, and half a cell of the floor's plan. */
	constexpr double PlayerRadiusCm = 42.0;
	constexpr double HalfACellCm = 200.0;
	const TCHAR* const AnySkill = TEXT("War_Any_Skill");

	TArray<FScene> AllScenes();
	TArray<FScene> AshScenes();

	TArray<FScene> Scenes()
	{
		TArray<FScene> All = AllScenes();
		All.Append(AshScenes());
		for (FScene& Each : All)
		{
			for (FCreature& One : Each.Creatures)
			{
				One.At.X = Each.bAtAWall ? HalfACellCm - 100.0 : One.At.X;
			}
		}
		return All;
	}

	/** Up to three enemies cross the picture side by side from the left, 2.6 m from each other. `bTwoSizes`: the second is a Legendary one. */
	FScene Crossing(const TCHAR* Name, const TArray<UClass*>& Who, bool bTwoSizes = false)
	{
		FScene Its;
		Its.Name = Name;
		Its.bFilm = true;
		Its.Stone = EStone::NewLight;
		Its.Seconds = 2.5f;
		Its.NearCm = 1200.0f;
		Its.StillAt = FVector2D(40, 0);
		Its.StillDegrees = 50.0f;
		// OUT OF THE PICTURE, behind the camera.
		Its.PlayerAt = FVector2D(-900, 0);
		for (int32 Which = 0; Which < Who.Num(); ++Which)
		{
			FCreature One;
			One.Kind = ECreature::OfAClass;
			One.Class = Who[Which];
			One.Rung = bTwoSizes && Which == 1 ? 2 : 0;
			One.At = FVector2D(300.0 - 260.0 * Which, -520.0);
			One.Yaw = 90.0f;
			Its.Creatures.Add(One);
			Its.Deeds.Add({EDeed::Runs, 0.2f, 2.3f, Which, FVector2D(0, 1)});
		}
		return Its;
	}

	/** One of the four of 2026-12-30, and whose it is. */
	FCreature OneOf(UClass* Class, const TCHAR* Type, const FVector2D& At, float Yaw)
	{
		FCreature One;
		One.Kind = ECreature::OfAClass;
		One.Class = Class;
		One.Type = Type;
		One.At = At;
		One.Yaw = Yaw;
		return One;
	}

	/** Every movement that is no attack, by two of a kind without a brain: they die each its own way. */
	FScene Moves(const TCHAR* Name, UClass* Class, const TCHAR* Type)
	{
		FScene Its;
		Its.Name = Name;
		Its.bFilm = true;
		Its.Stone = EStone::NewLight;
		Its.Seconds = 22.5f;
		Its.NearCm = 900.0f;
		Its.StillAt = FVector2D(150, 0);
		Its.StillDegrees = 62.0f;
		// OUT OF THE PICTURE, behind the camera.
		Its.PlayerAt = FVector2D(-900, 0);
		Its.Creatures = {OneOf(Class, Type, FVector2D(430, -170), 180.0f), OneOf(Class, Type, FVector2D(430, 170), 180.0f)};
		const FVector2D AtTheCamera(-1, 0);
		const FVector2D Away(1, 0);
		Its.Deeds = {{EDeed::Runs, 0.3f, 1.4f, INDEX_NONE, AtTheCamera}, {EDeed::Runs, 2.2f, 0.5f, INDEX_NONE, FVector2D(0, 1)},
					 {EDeed::Runs, 2.8f, 0.9f, INDEX_NONE, Away}, {EDeed::Runs, 4.1f, 0.9f, INDEX_NONE, AtTheCamera},
					 // WHERE THE BLOW COMES FROM: the front, behind, its left and its right as it looks into the camera.
					 {EDeed::IsStruck, 5.6f, 0.4f, INDEX_NONE, AtTheCamera}, {EDeed::IsStruck, 6.4f, 0.4f, INDEX_NONE, Away},
					 {EDeed::IsStruck, 7.2f, 0.4f, INDEX_NONE, FVector2D(0, -1)}, {EDeed::IsStruck, 8.0f, 0.4f, INDEX_NONE, FVector2D(0, 1)},
					 {EDeed::IsStunned, 9.0f, 1.8f, INDEX_NONE}, {EDeed::IsKnockedDown, 12.0f, 2.2f, INDEX_NONE},
					 {EDeed::IsAfraid, 16.4f, 1.0f, INDEX_NONE, Away}, {EDeed::Runs, 17.8f, 1.0f, INDEX_NONE, AtTheCamera},
					 {EDeed::Dies, 19.4f, 0.0f, INDEX_NONE}};
		return Its;
	}

	/** One by its own brain against the player, near, under a camera that stands still between the two. */
	FScene Fights(const TCHAR* Name, UClass* Class, const TCHAR* Type, const FVector2D& At, float Seconds, double NearCm)
	{
		FScene Its;
		Its.Name = Name;
		Its.bFilm = true;
		Its.Stone = EStone::NewLight;
		Its.Seconds = Seconds;
		Its.NearCm = static_cast<float>(NearCm);
		Its.StillAt = At / 2.0;
		Its.StillDegrees = 72.0f;
		Its.bTheirOwnBrains = true;
		Its.Creatures = {OneOf(Class, Type, At, 90.0f)};
		return Its;
	}

	/**
	 * Those who stand together in a dungeon, from the game's own camera, on the floor and in the light the game has. The
	 * camera keeps its width in degrees, so taken at 3440 x 1440 (`CATACLYSM_SHOTS_SIZE`) all is 1.34 times as many pixels high
	 * as on a screen of 2560 x 1080, and shows the same floor.
	 */
	FScene Group(const TCHAR* Name, const TArray<FCreature>& Who)
	{
		FScene Its;
		Its.Name = Name;
		Its.bFilm = true;
		Its.Seconds = 14.0f;
		Its.bTheirOwnBrains = true;
		Its.Creatures = Who;
		for (int32 Which = 0; Which < Who.Num(); ++Which)
		{
			Its.Deeds.Add({EDeed::Dies, 11.0f + 0.6f * Which, 0.0f, Which});
		}
		return Its;
	}

	/** Ten Unburied come at a player who runs in a curve, stops, and lets them come up round them. */
	FScene TenOfTheUnburied(UClass* Class, const TCHAR* Type)
	{
		TArray<FCreature> Who;
		for (int32 Which = 0; Which < 10; ++Which)
		{
			// FROM TWO SIDES, as two packs come, at uneven distances.
			const double Side = Which < 5 ? -1.0 : 1.0;
			Who.Add(OneOf(Class, Type, FVector2D(180.0 - 95.0 * (Which % 5) + 40.0 * (Which % 3), Side * (640.0 + 70.0 * (Which * 3 % 4))), -90.0f * static_cast<float>(Side)));
		}
		FScene Its = Group(TEXT("group_unburied"), Who);
		Its.PlayerAt = FVector2D(-230, 0);
		Its.RunsRoundCm = 230.0f;
		Its.RunsFrom = 0.4f;
		Its.RunsUntil = 6.5f;
		return Its;
	}

	FScene Costs(const TCHAR* Name, UClass* Class, const TCHAR* Type)
	{
		FScene Its;
		Its.Name = Name;
		Its.CameraCm = 1200.0f;
		Its.bCost = true;
		Its.Creatures = {OneOf(Class, Type, FVector2D(300, 0), 180.0f)};
		return Its;
	}

	/** See the head of this file. */
	TArray<FScene> AshScenes()
	{
		const TCHAR* const OfDeath = TEXT("Death");
		UClass* const Imp = ACataclysmImpCharacter::StaticClass();
		UClass* const Hound = ACataclysmHellhoundCharacter::StaticClass();
		UClass* const Brute = ACataclysmBruteCharacter::StaticClass();
		UClass* const Succubus = ACataclysmSuccubusCharacter::StaticClass();
		UClass* const Warden = ACataclysmAbyssalWardenCharacter::StaticClass();
		UClass* const Unburied = ACataclysmUnburiedCharacter::StaticClass();
		UClass* const Bearer = ACataclysmPallbearerCharacter::StaticClass();
		TArray<FScene> All;
		const TPair<const TCHAR*, EDeaths> States[] = {{TEXT("ash_plain"), EDeaths::Nothing}, {TEXT("ash"), EDeaths::Weakened},
													  {TEXT("ash_all"), EDeaths::WeakenedSlowedAndRotting}};
		for (const TPair<const TCHAR*, EDeaths>& State : States)
		{
			FScene Far;
			Far.Name = State.Key;
			Far.CameraCm = 1200.0f;
			Far.OnThem = State.Value;
			Far.Creatures = {OneOf(Brute, nullptr, FVector2D(260, -520), 180.0f), OneOf(Succubus, nullptr, FVector2D(260, -190), 180.0f),
							 OneOf(Warden, nullptr, FVector2D(260, 170), 180.0f), OneOf(Bearer, OfDeath, FVector2D(260, 530), 180.0f),
							 OneOf(Imp, nullptr, FVector2D(-230, -430), 180.0f), OneOf(Hound, nullptr, FVector2D(-230, -170), 180.0f),
							 OneOf(Unburied, OfDeath, FVector2D(-230, 230), 180.0f)};
			FScene Small = Far;
			Small.Name += TEXT("_small");
			Small.CameraCm = 500.0f;
			Small.PlayerAt = FVector2D(-120, 0);
			Small.Creatures = {OneOf(Imp, nullptr, FVector2D(60, -210), 180.0f), OneOf(Hound, nullptr, FVector2D(60, 0), 180.0f),
							   OneOf(Unburied, OfDeath, FVector2D(60, 210), 180.0f)};
			FScene Large = Far;
			Large.Name += TEXT("_large");
			Large.CameraCm = 750.0f;
			Large.PlayerAt = FVector2D(-220, 0);
			Large.Creatures = {OneOf(Brute, nullptr, FVector2D(60, -390), 180.0f), OneOf(Succubus, nullptr, FVector2D(60, -140), 180.0f),
							   OneOf(Warden, nullptr, FVector2D(60, 120), 180.0f), OneOf(Bearer, OfDeath, FVector2D(60, 400), 180.0f)};
			All.Append({Far, Small, Large});
		}
		FScene Rift;
		Rift.Name = TEXT("ash_rift");
		Rift.CameraCm = 800.0f;
		Rift.PlayerAt = FVector2D(-250, 0);
		Rift.OnThem = EDeaths::Weakened;
		Rift.Creatures = {OneOf(ACataclysmRiftCharacter::StaticClass(), nullptr, FVector2D(60, 0), 180.0f), OneOf(Imp, nullptr, FVector2D(-60, -330), 180.0f)};
		Rift.Creatures[0].bAThing = true;
		FScene Shroud;
		Shroud.Name = TEXT("ash_shroud");
		Shroud.CameraCm = 500.0f;
		Shroud.bInTheShroud = true;
		FScene Film;
		Film.Name = TEXT("ash_film");
		Film.bFilm = true;
		// THE WEAKNESS LASTS 5 S AFTER THEY HAVE LEFT, and its end is what is asked to be seen.
		Film.Seconds = 11.0f;
		Film.bPallOfEnding = true;
		// THE AURA REACHES 10 M, so its edge lies 1 m right of the scene's middle, which the standing camera looks at.
		Film.PlayerAt = FVector2D(0, -900);
		Film.NearCm = 1200.0f;
		Film.StillAt = FVector2D(0, 0);
		Film.Creatures = {OneOf(Imp, nullptr, FVector2D(-260, 420), -90.0f), OneOf(Hound, nullptr, FVector2D(-80, 520), -90.0f),
						  OneOf(Succubus, nullptr, FVector2D(90, 430), -90.0f), OneOf(Brute, nullptr, FVector2D(300, 520), -90.0f),
						  OneOf(Unburied, OfDeath, FVector2D(-420, 540), -90.0f)};
		Film.Deeds = {{EDeed::Runs, 0.6f, 2.4f, INDEX_NONE, FVector2D(0, -1)}, {EDeed::Runs, 3.3f, 2.9f, INDEX_NONE, FVector2D(0, 1)}};
		All.Append({Rift, Shroud, Film});
		// THE TWO OF DEATH THAT ARE HEAPS OF EARTH: the Walking Grave, and an Unburied while it runs as one.
		for (const TPair<const TCHAR*, EDeaths>& State : States)
		{
			FScene Mounds;
			Mounds.Name = FString(State.Key).Replace(TEXT("ash"), TEXT("ash_mounds"));
			Mounds.CameraCm = 1200.0f;
			Mounds.PlayerAt = FVector2D(-330, 60);
			Mounds.OnThem = State.Value;
			Mounds.Creatures = {OneOf(ACataclysmWalkingGraveCharacter::StaticClass(), OfDeath, FVector2D(150, -330), 180.0f),
								OneOf(Unburied, OfDeath, FVector2D(-60, 260), 180.0f), OneOf(Unburied, OfDeath, FVector2D(200, 420), 210.0f)};
			All.Add(Mounds);
		}
		// THE TWO SKILLS OF THE STAFF THAT SLOW, each on four enemies, from a camera that stands still.
		FScene Choir;
		Choir.Name = TEXT("ash_bone_choir");
		Choir.bFilm = true;
		Choir.Seconds = 4.0f;
		Choir.PlayerAt = FVector2D(-330, 0);
		Choir.NearCm = 950.0f;
		Choir.StillAt = FVector2D(60, 0);
		Choir.Casts = {{0.3f, TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, FVector2D(130, 0)}};
		Choir.Creatures = {OneOf(Imp, nullptr, FVector2D(40, -330), 180.0f), OneOf(Hound, nullptr, FVector2D(300, -210), 180.0f),
						   OneOf(Succubus, nullptr, FVector2D(300, 210), 180.0f), OneOf(Unburied, OfDeath, FVector2D(40, 330), 180.0f)};
		FScene Walk = Choir;
		Walk.Name = TEXT("ash_wraithwalk");
		Walk.PlayerAt = FVector2D(0, -620);
		Walk.StillAt = FVector2D(0, 0);
		Walk.Casts = {{0.3f, TEXT("Staff"), ECataclysmAbilitySlot::Movement, FVector2D(0, 560)}};
		Walk.Creatures = {OneOf(Imp, nullptr, FVector2D(30, -330), 180.0f), OneOf(Hound, nullptr, FVector2D(-30, -110), 180.0f),
						  OneOf(Succubus, nullptr, FVector2D(30, 110), 180.0f), OneOf(Unburied, OfDeath, FVector2D(-30, 330), 180.0f)};
		// WHAT ASH COSTS THE GRAPHICS CARD: as many as ever wear it, all of them in the picture, in turns with and without.
		FScene Cost;
		Cost.Name = TEXT("ash_cost");
		Cost.CameraCm = 1200.0f;
		Cost.bCost = true;
		Cost.OnThem = EDeaths::Weakened;
		All.Append({Choir, Walk, Cost});
		return All;
	}

	TArray<FScene> AllScenes()
	{
		const TCHAR* const OfDeath = TEXT("Death");
		const TCHAR* const OfTheVoid = TEXT("Void");
		UClass* const Bearer = ACataclysmPallbearerCharacter::StaticClass();
		UClass* const Nailer = ACataclysmNailerCharacter::StaticClass();
		UClass* const Unburied = ACataclysmUnburiedCharacter::StaticClass();
		UClass* const Grave = ACataclysmWalkingGraveCharacter::StaticClass();
		// AS WIDE AS A SMALL HOUSE: from farther away, and the two beside each other without touching.
		FScene GraveMoves = Moves(TEXT("grave_moves"), Grave, OfDeath);
		GraveMoves.NearCm = 1500.0f;
		GraveMoves.Creatures[0].At.Y = -330.0;
		GraveMoves.Creatures[1].At.Y = 330.0;
		// ITS TWO BLOWS IN TURN, and a coffin less at 5, 9 and 13 seconds.
		FScene GraveFights = Fights(TEXT("grave_fights"), Grave, OfDeath, FVector2D(120, -620), 22.0f, 1250.0);
		GraveFights.Deeds = {{EDeed::LosesHalfItsHealth, 5.0f, 0.0f, 0, FVector2D(0.70, 0.0)}, {EDeed::LosesHalfItsHealth, 9.0f, 0.0f, 0, FVector2D(0.45, 0.0)},
							 {EDeed::LosesHalfItsHealth, 13.0f, 0.0f, 0, FVector2D(0.20, 0.0)}, {EDeed::Dies, 19.0f}};
		FScene GraveFromTheGame = GraveFights;
		GraveFromTheGame.Name = TEXT("group_grave");
		GraveFromTheGame.Stone = EStone::AsTheyAre;
		GraveFromTheGame.NearCm = 0.0f;
		GraveFromTheGame.StillAt.Reset();
		FScene UnburiedCrosses = Crossing(TEXT("steps_unburied"), {Unburied, Unburied}, true);
		UnburiedCrosses.StepBones = TEXT("hand_");
		FScene GraveCrosses = Crossing(TEXT("steps_grave"), {Grave});
		GraveCrosses.StepBones = TEXT("_c");
		FScene AllThree = Group(TEXT("group_grave_pallbearer_unburied"),
								{OneOf(Grave, OfDeath, FVector2D(330, -560), 135.0f), OneOf(Bearer, OfDeath, FVector2D(330, 480), 225.0f),
								 OneOf(Unburied, OfDeath, FVector2D(60, -760), 90.0f), OneOf(Unburied, OfDeath, FVector2D(-120, -700), 90.0f),
								 OneOf(Unburied, OfDeath, FVector2D(-60, 740), -90.0f), OneOf(Unburied, OfDeath, FVector2D(120, 700), -90.0f)});
		AllThree.Deeds.Add({EDeed::LosesHalfItsHealth, 5.0f, 0.0f, 0, FVector2D(0.70, 0.0)});
		UClass* const Gorge = ACataclysmGorgeCharacter::StaticClass();
		UClass* const Splinterer = ACataclysmSplintererCharacter::StaticClass();
		const FStand Ballista{EMade::Minion, TEXT("War_Spear_Special"), TEXT("Ballista"), FVector2D(170, -350)};
		const FStand KnifePot{EMade::Trap, TEXT("War_Dagger_Ultimate"), War, FVector2D(150, -150)};
		const FStand BladeTrap{EMade::Trap, TEXT("War_Dagger_Movement"), War, FVector2D(150, 20)};
		const FStand IronJaw{EMade::Trap, TEXT("Death_Any_Skill"), TEXT("Death"), FVector2D(-120, -170)};
		const FStand Lantern{EMade::Minion, TEXT("Death_Any_Skill"), TEXT("SkillGadget"), FVector2D(-120, 170)};
		const TArray<FStand> Five = {Ballista, KnifePot, BladeTrap,
									 {EMade::Thing, nullptr, TEXT("Banner"), FVector2D(190, 200)},
									 {EMade::Thing, nullptr, TEXT("WarGadget"), FVector2D(160, 390)}, IronJaw, Lantern};
		const TArray<FStand> Others = {
			{EMade::Minion, TEXT("War_Spear_Ultimate"), TEXT("Ballista"), FVector2D(200, -380)},
			{EMade::Minion, TEXT("War_Spear_Ultimate"), TEXT("SpikeTrap"), FVector2D(200, -170)},
			{EMade::Minion, TEXT("War_Crossbow_Special"), TEXT("BoltTurret"), FVector2D(200, 0)},
			{EMade::Trap, TEXT("War_Whip_Special"), War, FVector2D(200, 170)},
			{EMade::Trap, TEXT("War_Spear_Heavy"), War, FVector2D(190, 360)},
			{EMade::Trap, TEXT("War_Dagger_Special"), War, FVector2D(-90, -400)},
			{EMade::Trap, TEXT("War_Crossbow_Movement"), War, FVector2D(-90, -260)},
			{EMade::Trap, TEXT("War_Crossbow_Ultimate"), War, FVector2D(-90, -140)},
			{EMade::Trap, TEXT("War_2H_Crossbow_Special"), War, FVector2D(-100, 170)},
			{EMade::Trap, AnySkill, War, FVector2D(-100, 330)}};
		const TArray<FStand> Things = {
			{EMade::Thing, TEXT("War_Shield_Special"), FCataclysmMinionBodies::ShieldWall, FVector2D(200, 0)},
			{EMade::Thing, TEXT("War_Greatsword_Special"), FCataclysmMinionBodies::StandingSword, FVector2D(-60, 330)},
			{EMade::Trap, TEXT("War_Dagger_Heavy"), War, FVector2D(-140, 0)},
			{EMade::Thing, nullptr, TEXT("DroppedAxe"), FVector2D(40, -300)},
			{EMade::Thing, nullptr, TEXT("WhipPost"), FVector2D(-100, -330)}};
		TArray<FStand> Moving = Five;
		Moving.Append({{EMade::Minion, TEXT("War_Spear_Ultimate"), TEXT("SpikeTrap"), FVector2D(-10, -400)},
					   {EMade::Minion, TEXT("War_Crossbow_Special"), TEXT("BoltTurret"), FVector2D(-160, -400)},
					   {EMade::Trap, TEXT("War_Spear_Heavy"), War, FVector2D(-20, 400)},
					   {EMade::Trap, TEXT("War_Dagger_Special"), War, FVector2D(20, 240)},
					   {EMade::Trap, AnySkill, War, FVector2D(-190, 340)},
					   {EMade::Trap, TEXT("War_Whip_Special"), War, FVector2D(-230, 0)}});
		const TArray<FStand> Servants = {{EMade::Minion, nullptr, TEXT("BarrowGuard"), FVector2D(60, -330)},
										 {EMade::Minion, nullptr, TEXT("BoneReaper"), FVector2D(190, -150)},
										 {EMade::Minion, nullptr, TEXT("Husk"), FVector2D(-150, -180)},
										 {EMade::Minion, nullptr, TEXT("SkeletalMage"), FVector2D(-190, -400)}};
		const TArray<FCast> Raises = {{0.3f, TEXT("Greatsword"), ECataclysmAbilitySlot::Ultimate, FVector2D(100, 0)},
									  {1.9f, TEXT("Greataxe"), ECataclysmAbilitySlot::Special, FVector2D(-120, -300)},
									  {3.5f, TEXT("Greataxe"), ECataclysmAbilitySlot::Ultimate, FVector2D(0, 300), /*bAtTheEnemy=*/true},
									  {5.1f, TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, FVector2D(120, -330)}};
		// THE SAME WHERE THE ENEMY IS ONE OF THE SCENE'S OWN.
		FCast RaisesAtAPoint = Raises[2];
		RaisesAtAPoint.bAtTheEnemy = false;
		FCast GuardRises = Raises[0];
		GuardRises.At = FVector2D(200, -90);
		FCast HuskRises = Raises[1];
		HuskRises.Seconds = 0.3f;
		HuskRises.At = FVector2D(200, -90);
		FCast ReaperRises = RaisesAtAPoint;
		ReaperRises.Seconds = 0.3f;
		ReaperRises.At = FVector2D(200, -90);
		FCast GuardRisesLeft = GuardRises;
		GuardRisesLeft.At = FVector2D(220, -200);
		FCast HuskRisesRight = Raises[1];
		HuskRisesRight.At = FVector2D(220, 200);
		const auto WalksAndIsStruck = [](const TCHAR* Name, const FStand& Who, FCast Rises, float EnemyComesAt, float Seconds)
		{
			Rises.At = FVector2D(200, -420);
			// NOBODY DIES, so that no film ends with an empty floor.
			return FScene{.Name = Name, .Stands = {Who}, .CameraCm = 600.0f, .bFilm = true, .bFight = true, .Stone = EStone::NewLight,
						  .Casts = {Rises}, .bOneAlone = true, .StruckAt = 0.0f, .StruckWalkingFor = 0.3f, .Seconds = Seconds, .EndsAt = Seconds + 100.0f,
						  .Creatures = {{ECreature::Imp, 0, FVector2D(200, 480), -90.0f, EnemyComesAt}}};
		};
		// FIVE COME OUT OF THE GROUND AND RUN AT THE PLAYER; one blow kills them all.
		FScene Voidlings{.Name = TEXT("voidlings"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 6.5f, .bTheirOwnBrains = true,
						 .Deeds = {{EDeed::Dies, 5.0f, 0.0f, INDEX_NONE}}};
		for (int32 Each = 0; Each < 5; ++Each)
		{
			Voidlings.Creatures.Add({ECreature::Voidling, Each + 1, FVector2D(300.0 + 60.0 * (Each % 2), -420.0 + 210.0 * Each), 180.0f, 0.1f + 0.1f * Each});
		}
		FScene VoidlingsNear = Voidlings;
		VoidlingsNear.Name = TEXT("voidlings_5m");
		VoidlingsNear.CameraCm = 500.0f;
		// EIGHT IMPS, AND THREE OF THE PLAYER'S OWN raised by the skill that raises them.
		FScene Imps{.Name = TEXT("imps"), .Stands = {{EMade::Minion, TEXT("Demonic_Staff_Special"), TEXT("Imp"), FVector2D(-200, 0)}}, .bFilm = true, .bFight = true, .Stone = EStone::NewLight, .Seconds = 9.0f, .EndsAt = 7.8f, .bTheirOwnBrains = true,
					.Deeds = {{EDeed::Dies, 6.4f, 0.0f, 0}, {EDeed::Dies, 6.4f, 0.0f, 1}, {EDeed::Dies, 6.4f, 0.0f, 2}, {EDeed::Dies, 6.7f, 0.0f, 3},
							  {EDeed::Dies, 6.7f, 0.0f, 4}, {EDeed::Dies, 7.0f, 0.0f, 5}, {EDeed::Dies, 7.0f, 0.0f, 6}, {EDeed::Dies, 7.0f, 0.0f, 7}}};
		for (int32 Each = 0; Each < 3; ++Each)
		{
			Imps.Casts.Add({0.2f + 1.3f * Each, TEXT("Staff"), ECataclysmAbilitySlot::Special, FVector2D(130.0, -250.0 + 250.0 * Each), false, TEXT("Demonic")});
		}
		for (int32 Each = 0; Each < 8; ++Each)
		{
			Imps.Creatures.Add({ECreature::Imp, Each, FVector2D(330.0 + 70.0 * (Each % 2), -490.0 + 140.0 * Each), 180.0f, 2.6f + 0.1f * (Each * 3 % 8)});
		}
		FScene ImpsNear = Imps;
		ImpsNear.Name = TEXT("imps_5m");
		ImpsNear.CameraCm = 500.0f;
		for (FCreature& One : ImpsNear.Creatures)
		{
			One.At = FVector2D(One.At.X * 0.6, One.At.Y * 0.65);
		}
		FScene AllImps{.Name = TEXT("imps_wait"), .CameraCm = 500.0f, .Stone = EStone::NewLight};
		for (int32 Each = 0; Each < FCataclysmImpBodies::Count; ++Each)
		{
			AllImps.Creatures.Add({ECreature::Imp, Each, FVector2D(Each < 5 ? 190.0 : 60.0, (Each % 5 - 2) * 150.0 + (Each < 5 ? 0.0 : 75.0)), 180.0f});
		}
		const FScene Sentinel{.Name = TEXT("sentinel"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 11.0f,
							  .Creatures = {{ECreature::Sentinel, 0, FVector2D(120, -560), 90.0f}}, .bTheirOwnBrains = true, .Deeds = {{EDeed::Dies, 9.0f}}};
		FScene SentinelNear = Sentinel;
		SentinelNear.Name = TEXT("sentinel_5m");
		SentinelNear.CameraCm = 500.0f;
		SentinelNear.Creatures[0].At = FVector2D(90, -410);
		// THE FOUR HOUNDS, who notice nobody at first, so that the start into the gallop is in the picture. One is as far off as its charge reaches
		// from, and one dies in full run.
		FScene Hounds{.Name = TEXT("hounds"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 9.5f,
					  .Creatures = {{ECreature::Hellhound, 0, FVector2D(240, -480), 90.0f}, {ECreature::Hellhound, 1, FVector2D(420, 60), 180.0f},
									{ECreature::Hellhound, 2, FVector2D(-120, 760), -90.0f}, {ECreature::Hellhound, 3, FVector2D(300, 500), 180.0f}},
					  .bTheirOwnBrains = true, .NoticesAt = 2.0f,
					  .Deeds = {{EDeed::Dies, 2.75f, 0.0f, 3}, {EDeed::Dies, 7.0f, 0.0f, 0}, {EDeed::Dies, 7.4f, 0.0f, 1}, {EDeed::Dies, 7.8f, 0.0f, 2}}};
		FScene HoundsNear = Hounds;
		HoundsNear.Name = TEXT("hounds_5m");
		HoundsNear.CameraCm = 500.0f;
		FScene AllHounds{.Name = TEXT("hounds_wait"), .CameraCm = 500.0f, .Stone = EStone::NewLight};
		FScene HoundsProwl{.Name = TEXT("hounds_prowl"), .CameraCm = 500.0f, .bFilm = true, .Stone = EStone::NewLight, .Seconds = 4.0f,
						   .Deeds = {{EDeed::Runs, 0.3f, 3.3f, INDEX_NONE, FVector2D(0, 1)}}};
		for (int32 Each = 0; Each < FCataclysmHellhoundBodies::Count; ++Each)
		{
			AllHounds.Creatures.Add({ECreature::Hellhound, Each, FVector2D(150.0, (Each - 1.5) * 190.0), 200.0f});
			HoundsProwl.Creatures.Add({ECreature::Hellhound, Each, FVector2D(270.0 - 170.0 * Each, -330.0 - 60.0 * (Each % 2)), 90.0f});
		}
		// THE WATCHER begins out of its Snap's reach, so that it walks up first. Half of its health is gone at 14 s.
		const FScene Watcher{.Name = TEXT("watcher"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 32.0f,
							 .Creatures = {{ECreature::Watcher, 0, FVector2D(150, -750), 90.0f}}, .bTheirOwnBrains = true,
							 .Deeds = {{EDeed::LosesHalfItsHealth, 14.0f}, {EDeed::Dies, 28.0f}}};
		// THE ANGLER begins out of its bolt's reach.
		const FScene Angler{.Name = TEXT("angler"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 15.0f,
							.Creatures = {{ECreature::Angler, 0, FVector2D(150, -950), 90.0f}}, .bTheirOwnBrains = true, .Deeds = {{EDeed::Dies, 13.0f}}};
		FScene AnglerNear = Angler;
		AnglerNear.Name = TEXT("angler_5m");
		AnglerNear.CameraCm = 500.0f;
		AnglerNear.Creatures[0].At = FVector2D(90, -410);
		return {{TEXT("five"), Five},
				{TEXT("five_5m"), Five, 500.0f},
				{TEXT("others"), Others},
				{TEXT("things"), Things},
				{TEXT("film"), Moving, 800.0f, /*bFilm=*/true},
				{TEXT("cost"), {Ballista}, 1200.0f, false, /*bCost=*/true},
				{TEXT("cost_servants"), Servants, 1200.0f, false, /*bCost=*/true},
				{TEXT("cost_mages"), {{EMade::Minion, nullptr, TEXT("SkeletalMage"), FVector2D::ZeroVector}}, 800.0f, false, /*bCost=*/true},
				{.Name = TEXT("room"), .Stands = Five, .Stone = EStone::OurStone},
				{.Name = TEXT("room_dark"), .Stands = Five, .Stone = EStone::DarkStone},
				{.Name = TEXT("servants_wait"), .Stands = Servants, .CameraCm = 500.0f, .Stone = EStone::NewLight},
				// TWO OF OUR OWN DEAD BESIDE THE GAME'S LICH, who is their measure. His files are in no checkout but the main one: `beside_the_lich.sh` lends them.
				{.Name = TEXT("beside_the_lich"), .Stands = {{EMade::Minion, nullptr, TEXT("BoneReaper"), FVector2D(20, -330), 125.0f},
															 {EMade::Minion, nullptr, TEXT("Husk"), FVector2D(-40, -130), 165.0f}},
				 .CameraCm = 500.0f, .Stone = EStone::NewLight, .Creatures = {{ECreature::Lich, 0, FVector2D(40, 260), 200.0f}}},
				{.Name = TEXT("servants"), .Stands = Servants, .bFilm = true, .bFight = true, .Stone = EStone::DarkStone, .Casts = Raises},
				{.Name = TEXT("servants_5m"), .Stands = Servants, .CameraCm = 500.0f, .bFilm = true, .bFight = true, .Stone = EStone::DarkStone, .Casts = Raises},
				// THE MAGE ALONE, against an Imp that only stands. He throws from 9 m, so one farther away makes him walk first, and he comes toward
				// the camera, because the two lights in his skull are seen from in front alone.
				{.Name = TEXT("mage"), .Stands = {{EMade::Minion, nullptr, TEXT("SkeletalMage"), FVector2D(660, 130)}}, .bFilm = true, .bFight = true,
				 .Stone = EStone::NewLight, .Casts = {{0.5f, TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, FVector2D(660, 130)}}, .bOneAlone = true,
				 .Creatures = {{ECreature::Imp, 0, FVector2D(-300, 430), 0.0f}}},
				// AND WITHIN HIS REACH, so that he throws as soon as he has risen.
				{.Name = TEXT("mage_3m"), .Stands = {{EMade::Minion, nullptr, TEXT("SkeletalMage"), FVector2D(280, -300)}}, .bFilm = true, .bFight = true,
				 .Stone = EStone::NewLight, .Casts = {{0.5f, TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, FVector2D(280, -300)}}, .bOneAlone = true,
				 .Seconds = 6.0f, .EndsAt = 5.0f, .NearCm = 300.0f, .Creatures = {{ECreature::Imp, 0, FVector2D(-330, -260), 0.0f}}},
				// THE BARROW GUARD AND THE HUSK, each seen half from the side: up from the ground, two blows, a blow taken, and dead. The Imp before them
				// stands from the beginning and does not die.
				{.Name = TEXT("guard_5m"), .Stands = {Servants[0]}, .CameraCm = 500.0f, .bFilm = true, .bFight = true, .Stone = EStone::NewLight,
				 .Casts = {GuardRises}, .bOneAlone = true, .StruckAt = 2.0f, .Seconds = 8.0f, .EndsAt = 5.6f, .Creatures = {{ECreature::Imp, 0, FVector2D(30, -270), 45.0f}}},
				{.Name = TEXT("husk_5m"), .Stands = {Servants[2]}, .CameraCm = 500.0f, .bFilm = true, .bFight = true, .Stone = EStone::NewLight,
				 .Casts = {HuskRises}, .bOneAlone = true, .StruckAt = 3.4f, .Seconds = 8.2f, .EndsAt = 5.8f, .Creatures = {{ECreature::Imp, 1, FVector2D(30, -270), 45.0f}}},
				{.Name = TEXT("reaper_5m"), .Stands = {Servants[1]}, .CameraCm = 500.0f, .bFilm = true, .bFight = true, .Stone = EStone::NewLight,
				 .Casts = {ReaperRises}, .bOneAlone = true, .StruckAt = 3.6f, .Seconds = 10.4f, .EndsAt = 7.7f, .Creatures = {{ECreature::Imp, 0, FVector2D(10, -330), 45.0f}}},
				{.Name = TEXT("guard_and_husk"), .Stands = {Servants[0], Servants[2]}, .bFilm = true, .bFight = true, .Stone = EStone::NewLight,
				 .Casts = {GuardRisesLeft, HuskRisesRight}, .bOneAlone = true, .StruckAt = 3.4f, .Seconds = 9.1f, .EndsAt = 6.7f,
				 .Creatures = {{ECreature::Imp, 0, FVector2D(50, -380), 45.0f}, {ECreature::Imp, 1, FVector2D(50, 380), -45.0f}}},
				// A BLOW TAKEN AT A WALK: each goes eight metres across the picture and is struck on the way.
				WalksAndIsStruck(TEXT("guard_walks_struck"), Servants[0], GuardRises, -1.0f, 4.0f),
				WalksAndIsStruck(TEXT("husk_walks_struck"), Servants[2], HuskRises, -1.0f, 4.0f),
				// HE RISES BESIDE AN ENEMY THAT IS THERE, and would not walk: his comes when he stands.
				WalksAndIsStruck(TEXT("reaper_walks_struck"), Servants[1], ReaperRises, 2.0f, 6.5f),
				// THE OTHER THREE: each strikes at least once and takes a few steps.
				{.Name = TEXT("three"), .Stands = {Servants[0], Servants[1], Servants[2]}, .bFilm = true, .bFight = true, .Stone = EStone::NewLight,
				 .Casts = {Raises[0], Raises[1], RaisesAtAPoint}, .Seconds = 11.7f, .EndsAt = 9.0f,
				 .Creatures = {{ECreature::Imp, 0, FVector2D(60, 420), -90.0f}}},
				// ONE VOIDLING, each movement once in one go, seen from 3 m, its mouth to the camera and the player outside the picture.
				{.Name = TEXT("voidling_3m"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 14.6f, .NearCm = 300.0f,
				 .Creatures = {{ECreature::Voidling, 0, FVector2D(620, -330), 180.0f, 0.1f}},
				 .Deeds = {{EDeed::Runs, 1.8f, 0.8f, 0, FVector2D(-1, -0.1)},
						   {EDeed::Strikes, 3.0f, 1.8f},
						   {EDeed::IsStruck, 5.8f, 0.0f, 0, FVector2D(-1, 0)},
						   {EDeed::IsStruck, 6.6f, 0.0f, 0, FVector2D(0, -1)},
						   {EDeed::IsStunned, 7.5f, 1.2f},
						   {EDeed::IsKnockedDown, 9.1f, 1.4f},
						   {EDeed::IsAfraid, 11.7f, 1.1f, 0, FVector2D(0.2, 1)},
						   {EDeed::Dies, 13.2f}}},
				// ONE HOUND, each movement once in one go: it prowls, bites to both sides, takes a blow from the front and from its side, is stunned, thrown
				// down, afraid, and dies.
				{.Name = TEXT("hound_4m"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 15.2f, .NearCm = 420.0f,
				 .Creatures = {{ECreature::Hellhound, 0, FVector2D(620, -330), 200.0f}},
				 .Deeds = {{EDeed::Runs, 0.8f, 1.8f, 0, FVector2D(-0.4, 1)},
						   {EDeed::Strikes, 3.2f, 2.0f},
						   {EDeed::IsStruck, 6.0f, 0.0f, 0, FVector2D(-0.4, 1)},
						   {EDeed::IsStruck, 6.9f, 0.0f, 0, FVector2D(-1, -0.4)},
						   {EDeed::IsStunned, 7.8f, 1.4f},
						   {EDeed::IsKnockedDown, 9.7f, 1.4f},
						   {EDeed::IsAfraid, 12.2f, 1.1f, 0, FVector2D(-0.4, 1)},
						   {EDeed::Dies, 13.8f}}},
				AllHounds,
				HoundsProwl,
				HoundsNear,
				Hounds,
				VoidlingsNear,
				Voidlings,
				AllImps,
				ImpsNear,
				Imps,
				// TWENTY OF ONE KIND, so that a dear body is told from what every body costs.
				{TEXT("cost_husks"), {{EMade::Minion, nullptr, TEXT("Husk")}}, 1200.0f, false, /*bCost=*/true},
				{TEXT("cost_guards"), {{EMade::Minion, nullptr, TEXT("BarrowGuard")}}, 1200.0f, false, /*bCost=*/true},
				{TEXT("cost_imps"), {{EMade::Minion, TEXT("Demonic_Staff_Special"), TEXT("Imp")}}, 1200.0f, false, /*bCost=*/true},
				// THE SENTINEL beside an Imp and the player; the player as close before its head as it lets them; and it alone with
				// a wall one metre behind it: it walks on until its tail has room, and fires.
				{.Name = TEXT("sentinel_wait"), .CameraCm = 500.0f, .Stone = EStone::NewLight,
				 .Creatures = {{ECreature::Sentinel, 0, FVector2D(110, -230), 160.0f}, {ECreature::Imp, 0, FVector2D(60, 170), 180.0f}}},
				{.Name = TEXT("sentinel_head"), .CameraCm = 500.0f, .Stone = EStone::NewLight,
				 .Creatures = {{ECreature::Sentinel, 0, FVector2D(0, -(ACataclysmCorruptedSentinelCharacter::SentinelCapsuleRadius + PlayerRadiusCm + 1.0)), 90.0f}}},
				{.Name = TEXT("sentinel_wall"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 2.5f, .NearCm = 700.0f,
				 .Creatures = {{ECreature::Sentinel, 0, FVector2D::ZeroVector, 180.0f}}, .bTheirOwnBrains = true, .bAtAWall = true, .PlayerAt = FVector2D(-380, 0)},
				SentinelNear,
				Sentinel,
				{.Name = TEXT("watcher_wait"), .Stone = EStone::NewLight, .Creatures = {{ECreature::Watcher, 0, FVector2D(170, -330), 160.0f}}},
				{.Name = TEXT("angler_wait"), .CameraCm = 500.0f, .Stone = EStone::NewLight,
				 .Creatures = {{ECreature::Angler, 0, FVector2D(110, -230), 160.0f}, {ECreature::Imp, 0, FVector2D(60, 170), 180.0f}}},
				{.Name = TEXT("dropped_eye"), .Stone = EStone::NewLight,
				 .Creatures = {{ECreature::DroppedEye, 0, FVector2D(150, -370), 112.0f}, {ECreature::Watcher, 0, FVector2D(370, -765), 115.0f}}},
				{.Name = TEXT("watcher_walks"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 4.0f, .NearCm = 900.0f, .StillAt = FVector2D(300, 0), .StillDegrees = 70.0f,
				 .Creatures = {{ECreature::Watcher, 0, FVector2D(300, -450), 90.0f}}, .Deeds = {{EDeed::Runs, 0.4f, 3.0f, 0, FVector2D(0, 1)}}},
				// IT PULLS AT ONCE, and strikes after 1.3 seconds.
				{.Name = TEXT("angler_pulls"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 2.8f, .NearCm = 500.0f, .StillAt = FVector2D(30, -280),
				 .Creatures = {{ECreature::Angler, 0, FVector2D(60, -560), 90.0f}}, .bTheirOwnBrains = true},
				{.Name = TEXT("angler_walks"), .bFilm = true, .Stone = EStone::NewLight, .Seconds = 6.5f, .NearCm = 500.0f,
				 .Creatures = {{ECreature::Angler, 0, FVector2D(300, -700), 90.0f}}, .Deeds = {{EDeed::Runs, 0.8f, 4.5f, 0, FVector2D(0, 1)}}},
				// THE STEPS OF THOSE WHOSE CLIPS NOBODY HAD MEASURED: each crosses the picture at its own walking speed under a camera that
				// stands still, so that the way of a standing foot over the floor can be read from the pictures.
				Crossing(TEXT("steps_war_1"), {ACataclysmLegionaryCharacter::StaticClass(), ACataclysmShieldbearerCharacter::StaticClass(),
											   ACataclysmArcherCharacter::StaticClass()}),
				Crossing(TEXT("steps_war_2"), {ACataclysmGunnerCharacter::StaticClass(), ACataclysmDiverCharacter::StaticClass(),
											   ACataclysmCenturionCharacter::StaticClass()}),
				Crossing(TEXT("steps_tall"), {ACataclysmWarlordCharacter::StaticClass(), ACataclysmBruteCharacter::StaticClass(),
											  ACataclysmGatekeeperCharacter::StaticClass()}),
				Crossing(TEXT("steps_dead"), {ACataclysmLichCharacter::StaticClass(), ACataclysmGraveRisenCharacter::StaticClass(),
											  ACataclysmCorruptedStalkerCharacter::StaticClass()}),
				// TWO WHOSE STEP IS KNOWN, to see what this way of measuring is worth, and one more whose step is not.
				Crossing(TEXT("steps_known"), {ACataclysmImpCharacter::StaticClass(), ACataclysmCorruptedSentinelCharacter::StaticClass(),
											   ACataclysmRiftDuelistCharacter::StaticClass()}),
				// THE PROOF: the same body twice, as a Common and as a Legendary one.
				Crossing(TEXT("steps_size_1"), {ACataclysmLegionaryCharacter::StaticClass(), ACataclysmLegionaryCharacter::StaticClass()}, true),
				Crossing(TEXT("steps_size_2"), {ACataclysmGunnerCharacter::StaticClass(), ACataclysmGunnerCharacter::StaticClass()}, true),
				Crossing(TEXT("steps_size_3"), {ACataclysmLichCharacter::StaticClass(), ACataclysmLichCharacter::StaticClass()}, true),
				Crossing(TEXT("steps_size_4"), {ACataclysmBruteCharacter::StaticClass(), ACataclysmBruteCharacter::StaticClass()}, true),
				Crossing(TEXT("steps_size_5"), {ACataclysmGraveRisenCharacter::StaticClass(), ACataclysmGraveRisenCharacter::StaticClass()}, true),
				Watcher,
				Angler,
				AnglerNear,
				Moves(TEXT("pallbearer_moves"), Bearer, OfDeath),
				Moves(TEXT("nailer_moves"), Nailer, OfDeath),
				Moves(TEXT("gorge_moves"), Gorge, OfTheVoid),
				Moves(TEXT("splinterer_moves"), Splinterer, OfTheVoid),
				// HE COMES NEAR, strikes with the coffin and with his fist until it is ready again.
				Fights(TEXT("pallbearer_fights"), Bearer, OfDeath, FVector2D(60, -420), 10.0f, 620.0),
				// FROM FARTHER AWAY, so that the whole triangle, and the tear on the player's far side, are in the picture.
				Fights(TEXT("nailer_fights"), Nailer, OfDeath, FVector2D(120, -640), 7.5f, 1100.0),
				Fights(TEXT("gorge_fights"), Gorge, OfTheVoid, FVector2D(60, -520), 10.0f, 650.0),
				Fights(TEXT("splinterer_fights"), Splinterer, OfTheVoid, FVector2D(100, -640), 6.0f, 1100.0),
				// SOMEBODY IS NEAR: it goes through its tear.
				Fights(TEXT("splinterer_steps"), Splinterer, OfTheVoid, FVector2D(120, -300), 4.5f, 900.0),
				Group(TEXT("group_pallbearers"), {OneOf(Bearer, OfDeath, FVector2D(420, -260), 180.0f), OneOf(Bearer, OfDeath, FVector2D(420, 180), 180.0f)}),
				Group(TEXT("group_nailer"), {OneOf(Nailer, OfDeath, FVector2D(260, -650), 90.0f)}),
				Group(TEXT("group_gorge_splinterer"), {OneOf(Gorge, OfTheVoid, FVector2D(330, -420), 135.0f),
														OneOf(Splinterer, OfTheVoid, FVector2D(330, 480), 225.0f)}),
				GraveMoves,
				Moves(TEXT("unburied_moves"), Unburied, OfDeath),
				GraveFights,
				Fights(TEXT("unburied_fights"), Unburied, OfDeath, FVector2D(60, -700), 9.0f, 800.0),
				TenOfTheUnburied(Unburied, OfDeath),
				GraveFromTheGame,
				AllThree,
				Crossing(TEXT("steps_own"), {Bearer, Nailer, Gorge}),
				UnburiedCrosses,
				GraveCrosses,
				Costs(TEXT("cost_pallbearer"), Bearer, OfDeath),
				Costs(TEXT("cost_nailer"), Nailer, OfDeath),
				Costs(TEXT("cost_unburied"), Unburied, OfDeath),
				Costs(TEXT("cost_grave"), Grave, OfDeath),
				Costs(TEXT("cost_gorge"), Gorge, OfTheVoid),
				Costs(TEXT("cost_splinterer"), Splinterer, OfTheVoid),
				// LAST, because the player keeps the dagger. Echo's gadget holds its burning image as an aura.
				{TEXT("worn_and_echo"),
				 {{EMade::WornTrap, TEXT("War_Whip_Special"), War}, {EMade::GadgetOfTheSlot, TEXT("Dagger"), TEXT("Demonic"), FVector2D(40, 230)}},
				 500.0f}};
	}

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TArray<TWeakObjectPtr<AActor>> Staged;
		/** For how many frames one of the raised has walked without a stop, in this scene. */
		int32 WalkedFrames = 0;
		TWeakObjectPtr<ACataclysmEnemyCharacter> Enemy;
		/** The enemies of the scene, each at its own place in the list; empty where it has not come yet. And which of them were killed. */
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Creatures;
		TSet<int32> Killed;
		/** Which of them stay at a share of their health, and at which. */
		TMap<int32, float> Halved;
		TWeakObjectPtr<ADirectionalLight> Sun;
		TWeakObjectPtr<ASkyLight> Sky;
		/** The light as the level has it. */
		FRotator SunStands = FRotator::ZeroRotator;
		float SunShines = 0.0f;
		float SkyShines = 0.0f;
		/** The middle of the most open ground, and of the ground before a wall. */
		FVector Open = FVector::ZeroVector;
		FVector BeforeAWall = FVector::ZeroVector;
		/** The eye of a scene seen from nearer than the game's camera comes, and whether it has found the one it looks at. */
		TWeakObjectPtr<ACameraActor> NearEye;
		bool bNearEyeHasFound = false;
		TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
		/** The seed of the lava islands the scenes stand on, or nothing for the dungeon; and whether they have been asked for. */
		FString Lava;
		bool bAskedForTheLava = false;
		/** What the player wears of Grave Shroud in this scene. */
		TWeakObjectPtr<AActor> Shroud;
		/** What the floor's parts wear in the game: the ground's and the walls'. */
		TWeakObjectPtr<UMaterialInterface> OwnLooks[2];
		TArray<FScene> Scenes;
		/** The table with the bodies the game does not place yet, and what holds it. */
		TArray<FCataclysmMinionBody> Table;
		TOptional<FCataclysmMinionBodies::FScopedRows> Shown;
		FVector Middle = FVector::ZeroVector;
		double StartedAt = 0.0;
		int32 Scene = 0;
		int32 Frame = 0;
		bool bReady = false;
		/** The summed milliseconds and the frames counted, with the cone [0] and with the body [1]. */
		double GpuMs[2] = {0.0, 0.0};
		double GameMs[2] = {0.0, 0.0};
		int32 Counted[2] = {0, 0};
		/** The game thread's milliseconds of every frame counted, for the median: one build of somebody else's can double a mean. */
		TArray<float> GameEach[2];
		/** The same of the graphics card. */
		TArray<float> GpuEach[2];
		/** In which picture of a film the first of its enemies was slowed. */
		int32 SlowedAt = INDEX_NONE;
	};
	TUniquePtr<FRun> GRun;

	void Quit(bool bDone, const FString& Why)
	{
		UE_CLOG(bDone, LogCataclysm, Display, TEXT("BODY SHOTS: done. %s"), *Why);
		UE_CLOG(!bDone, LogCataclysm, Error, TEXT("BODY SHOTS FAILED: %s"), *Why);
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	/** The floor cell with the most open floor round it, or the entrance. */
	FVector OpenGround(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FVector Here = Floor.WorldOfCell(Plan.CellAt(Index));
			int32 Open = Plan.IsFloor(Plan.CellAt(Index)) ? 0 : -1000;
			for (int32 X = -500; X <= 500; X += 100)
			{
				for (int32 Y = -800; Y <= 800; Y += 100)
				{
					Open += Plan.IsFloor(Floor.CellOfWorld(Here + FVector(X, Y, 0.0))) ? 1 : 0;
				}
			}
			if (Open > Most)
			{
				Most = Open;
				Best = Here;
			}
		}
		return Best;
	}

	/** The floor cell with a wall behind it in the picture and the most open floor before it. */
	FVector GroundBeforeAWall(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FVector Here = Floor.WorldOfCell(Plan.CellAt(Index));
			const auto IsFloor = [&](double X, double Y) { return Plan.IsFloor(Floor.CellOfWorld(Here + FVector(X, Y, 0.0))); };
			if (!IsFloor(0.0, 0.0) || IsFloor(400.0, -400.0) || IsFloor(400.0, 0.0) || IsFloor(400.0, 400.0))
			{
				continue;
			}
			int32 Open = 0;
			for (int32 X = -400; X <= 0; X += 100)
			{
				for (int32 Y = -500; Y <= 500; Y += 100)
				{
					Open += IsFloor(X, Y) ? 1 : 0;
				}
			}
			if (Open > Most)
			{
				Most = Open;
				Best = Here;
			}
		}
		return Best;
	}

	/** No creature but those of the scene, and no interface. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			// AN EYE THE WATCHER HAS SPAT BELONGS TO IT, and goes with it. So do those who climbed out of a Grave's coffin.
			if (Run.Enemy.Get() != *Enemy && !Run.Creatures.Contains(*Enemy) && !Enemy->IsA<ACataclysmDroppedEyeCharacter>()
				&& !(Enemy->bRaisedByARule && Enemy->IsA<ACataclysmUnburiedCharacter>()))
			{
				Enemy->Destroy();
			}
		}
		for (TObjectIterator<UUserWidget> Widget; Widget; ++Widget)
		{
			if (Widget->GetWorld() == World && Widget->IsInViewport())
			{
				Widget->RemoveFromParent();
			}
		}
		const APlayerController* Controller = World->GetFirstPlayerController();
		if (AHUD* Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	bool FindTheFloor(FRun& Run)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
			const ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			ACataclysmPlayerCharacter* Player = Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
			if (GameMode && Player && World->HasBegunPlay() && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt())
			{
				if (!Run.Lava.IsEmpty() && !Run.bAskedForTheLava)
				{
					Run.bAskedForTheLava = true;
					UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s"),
						   *FCataclysmOpenDungeon::OpenAPlace(World, ECataclysmDungeonPlace::LavaIslands, {TEXT("1"), Run.Lava, TEXT("yes")}));
					return false;
				}
				if (!Run.Lava.IsEmpty() && ACataclysmDungeonFloor::FindWithAnOpenEdge(World) != GameMode->CurrentFloor)
				{
					return false;
				}
				Run.World = World;
				Run.Player = Player;
				Run.Floor = GameMode->CurrentFloor;
				Run.OwnLooks[0] = Run.Floor->Ground->GetMaterial(0);
				Run.OwnLooks[1] = Run.Floor->Walls->GetMaterial(0);
				Run.Middle = Run.Open = OpenGround(*GameMode->CurrentFloor);
				Run.BeforeAWall = GroundBeforeAWall(*GameMode->CurrentFloor);
				for (TActorIterator<ADirectionalLight> One(World); One; ++One)
				{
					Run.Sun = *One;
					Run.SunStands = One->GetActorRotation();
					Run.SunShines = One->GetLightComponent()->Intensity;
				}
				for (TActorIterator<ASkyLight> One(World); One; ++One)
				{
					Run.Sky = *One;
					Run.SkyShines = One->GetLightComponent()->Intensity;
				}
				return true;
			}
		}
		return false;
	}

	/** The table, and what stands on the floor of no skill's own code yet: the banner, the whip's post, the fallen axe. */
	TArray<FCataclysmMinionBody> WithTheRest()
	{
#define CATACLYSM_WAR(Name) TEXT("/Game/Models/War/SM_War_" Name ".SM_War_" Name)
		static const FCataclysmBodyPart Banner[] = {
			{.Mesh = CATACLYSM_WAR("Banner_pole"), .ClosedMoved = FVector(0.0f, 0.0f, 90.0f), .Lasts = 0.1f},
			{.Mesh = CATACLYSM_WAR("Banner_cloth"), .OpenAt = FVector(5.6f, 0.0f, 215.0f), .ClosedMoved = FVector(0.0f, 0.0f, 90.0f),
			 .ClosedSize = 0.3f, .Lasts = 0.3f}};
		static const FCataclysmBodyPart WhipPost[] = {
			{.Mesh = CATACLYSM_WAR("WhipPost_post"), .ClosedMoved = FVector(0.0f, 0.0f, 40.0f), .Lasts = 0.08f},
			{.Mesh = CATACLYSM_WAR("WhipPost_lash"), .OpenAt = FVector(0.0f, 0.0f, 58.0f), .ClosedSize = 0.15f, .Starts = 0.06f, .Lasts = 0.2f}};
		static const FCataclysmBodyPart Axe[] = {
			{.Mesh = CATACLYSM_WAR("DroppedAxe_axe"), .OpenAt = FVector(30.0f, 0.0f, 4.0f)},
			{.Mesh = CATACLYSM_WAR("DroppedAxe_strap"), .OpenAt = FVector(-6.0f, -2.0f, 5.0f)}};
#undef CATACLYSM_WAR
		TArray<FCataclysmMinionBody> All;
		for (const FCataclysmMinionBody* Row : FCataclysmMinionBodies::All())
		{
			All.Add(*Row);
		}
		All.Add({.TypeName = TEXT("Banner"), .Parts = Banner});
		All.Add({.TypeName = TEXT("WhipPost"), .Parts = WhipPost});
		All.Add({.TypeName = TEXT("DroppedAxe"), .Parts = Axe});
		if (const FCataclysmMinionBody* Gadget = FCataclysmMinionBodies::Find(NAME_None, ACataclysmMinion::SkillGadgetTypeName, FName(War)))
		{
			FCataclysmMinionBody Named = *Gadget;
			Named.TypeName = TEXT("WarGadget");
			Named.DamageType = nullptr;
			All.Add(Named);
		}
		return All;
	}

	AActor* Make(const FRun& Run, const FStand& Stand)
	{
		const FVector Foot = Run.Middle + FVector(Stand.At, 0.0);
		ACataclysmPlayerCharacter* const Player = Run.Player.Get();
		if (Stand.Made == EMade::GadgetOfTheSlot)
		{
			// AS A WORN ITEM TURNS THE SLOT INTO ONE.
			UCataclysmAbilitySystemComponent* const System =
				Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
			UCataclysmWeaponSlotsComponent* const Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
			if (!System || !Slots)
			{
				return nullptr;
			}
			Slots->SetDamageType(Stand.Name);
			Slots->EquipWeaponType(Stand.Skill);
			FCataclysmStatModifier Turns;
			Turns.Bucket = ECataclysmStatBucket::Flat;
			Turns.Source = ECataclysmModifierSource::Enchantment;
			Turns.Value = 1.0f;
			Turns.RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Slot.Special"), /*ErrorIfNotFound=*/false));
			TMap<FName, FCataclysmStatInputs> Stats;
			Stats.FindOrAdd(FName(UCataclysmAbilitySystemComponent::SkillSlotIsAGadgetStat)).Modifiers.Add(Turns);
			System->SetStatInputs(MoveTemp(Stats));
			return ACataclysmMinion::PlaceSkillGadget(Player, ECataclysmAbilitySlot::Special, Foot);
		}
		if (Stand.Made == EMade::Trap || Stand.Made == EMade::WornTrap)
		{
			// AS A SKILL THAT PLACES ITS OWN TRAP HANDS IT OVER.
			FCataclysmWeaponSkill Row;
			Row.RowName = FName(Stand.Skill);
			Row.Name = Stand.Skill;
			// A TRAP WITHOUT A SLOT IS NOT PLACED.
			Row.Slot = ECataclysmAbilitySlot::Special;
			Row.Shape = ECataclysmSkillShape::Strike;
			Row.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(FString(TEXT("Element.")) + Stand.Name), /*ErrorIfNotFound=*/false));
			Row.Params.bPlacesTrap = true;
			Row.Params.RadiusCm = 100.0f;
			Row.Params.AngleDegrees = 360.0f;
			Row.Params.TrapTriggerRadiusCm = 100.0f;
			if (Row.RowName == FName(TEXT("War_Dagger_Heavy")))
			{
				// AS ITS ROW LAYS IT: a wire, 1.25 m to each side.
				Row.Params.bTrapIsAWire = true;
				Row.Params.TrapTriggerRadiusCm = 125.0f;
			}
			Row.Params.TrapArmingSeconds = 0.6f;
			ACataclysmMinion* const Trap = ACataclysmMinion::PlaceRowTrap(Player, Row, Foot, /*bReservesFervour=*/false);
			if (Trap && Stand.Made == EMade::WornTrap)
			{
				Trap->WearOn(Player, /*RearmSeconds=*/3.0f);
			}
			return Trap;
		}
		if (Stand.Made == EMade::Minion)
		{
			// AT THE HEIGHT OF ITS SUMMONER'S MIDDLE, as every summon of the game is: put with its middle on the floor, the Bone Reaper and
			// the Mage stayed half in the ground, so he could not walk and its bolts ended there (the films of 2026-12-23).
			const FVector Middle(Foot.X, Foot.Y, Foot.Z + Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			ACataclysmMinion* const Minion = ACataclysmMinion::Spawn(Player, Middle, /*Lifetime=*/600.0f, /*bBurns=*/false, Stand.Name);
			if (Minion)
			{
				Minion->SummoningSkillRow = FName(Stand.Skill);
				Minion->SetActorRotation(FRotator(0.0, Stand.Yaw, 0.0));
			}
			return Minion;
		}
		AActor* const Thing = Run.World->SpawnActor<AActor>();
		if (Thing)
		{
			USceneComponent* const Root = NewObject<USceneComponent>(Thing);
			Thing->SetRootComponent(Root);
			Root->RegisterComponent();
			Thing->SetActorLocation(Foot);
			UCataclysmMinionBodyComponent::GiveTo(*Thing, FName(Stand.Skill), Stand.Name, Foot,
												  static_cast<float>(Player->GetActorRotation().Yaw), /*InsteadOf=*/nullptr);
		}
		return Thing;
	}

	/** The Cataclysm a creature belongs to. A dungeon gives its creatures its own (`GiveTheDungeonsCataclysm`); a film has none to give. */
	FName TypeOf(ECreature Kind)
	{
		switch (Kind)
		{
		case ECreature::Voidling:
		case ECreature::Watcher:
		case ECreature::Angler:
		case ECreature::DroppedEye:
			return TEXT("Void");
		case ECreature::Lich:
			return TEXT("Death");
		default:
			return TEXT("Demonic");
		}
	}

	/** An enemy of the scene. With its own brain it fights the player; without one it stands and does what the scene says. */
	ACataclysmEnemyCharacter* MakeTheCreature(const FRun& Run, const FCreature& One, bool bItsOwnBrain, bool bWithItsBody = true)
	{
		const auto Spawn = [&Run, &One](auto* Class, float HalfHeight, auto&& Dress)
		{
			using TCreature = std::remove_pointer_t<decltype(Class)>;
			const FTransform Place(FRotator(0.0, One.Yaw, 0.0), Run.Middle + FVector(One.At, HalfHeight));
			TCreature* const Made = Run.World->SpawnActorDeferred<TCreature>(TCreature::StaticClass(), Place, nullptr, nullptr,
																			   ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Made)
			{
				Dress(*Made);
				Made->DamageType = TypeOf(One.Kind);
				Made->FinishSpawning(Place);
			}
			return static_cast<ACataclysmEnemyCharacter*>(Made);
		};
		ACataclysmEnemyCharacter* Made = nullptr;
		switch (One.Kind)
		{
		case ECreature::Voidling:
			Made = Spawn(static_cast<ACataclysmVoidlingCharacter*>(nullptr), ACataclysmVoidlingCharacter::VoidlingCapsuleHalfHeight,
						 [&One](ACataclysmVoidlingCharacter& It) { It.ChooseItsOwnBody(One.Body); });
			break;
		case ECreature::Imp:
			Made = Spawn(static_cast<ACataclysmImpCharacter*>(nullptr), ACataclysmImpCharacter::ImpCapsuleHalfHeight,
						 [&One](ACataclysmImpCharacter& It) { It.ChooseItsBody(One.Body); });
			break;
		case ECreature::Sentinel:
			Made = Spawn(static_cast<ACataclysmCorruptedSentinelCharacter*>(nullptr), ACataclysmCorruptedSentinelCharacter::SentinelCapsuleHalfHeight,
						 [](ACataclysmCorruptedSentinelCharacter&) {});
			break;
		case ECreature::Hellhound:
			Made = Spawn(static_cast<ACataclysmHellhoundCharacter*>(nullptr), ACataclysmHellhoundCharacter::HellhoundCapsuleHalfHeight,
						 [&One](ACataclysmHellhoundCharacter& It) { It.ChooseItsBody(One.Body); });
			break;
		case ECreature::Lich:
			Made = Spawn(static_cast<ACataclysmLichCharacter*>(nullptr), ACataclysmLichCharacter::LichCapsuleHalfHeight, [](ACataclysmLichCharacter&) {});
			break;
		case ECreature::Watcher:
			Made = Spawn(static_cast<ACataclysmWatcherCharacter*>(nullptr), FCataclysmVoidBodies::Watcher().CapsuleHalfHeightCm,
						 [](ACataclysmWatcherCharacter&) {});
			if (Made)
			{
				// AS LARGE AS THE GAME MAKES IT: half as large, its steps were too short for how fast it walks, and it slid (2026-12-24).
				Made->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
				Made->SetActorLocation(Run.Middle + FVector(One.At, Made->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			}
			break;
		case ECreature::Angler:
			Made = Spawn(static_cast<ACataclysmAnglerCharacter*>(nullptr), FCataclysmVoidBodies::Angler().CapsuleHalfHeightCm,
						 [](ACataclysmAnglerCharacter&) {});
			break;
		case ECreature::DroppedEye:
			Made = Spawn(static_cast<ACataclysmDroppedEyeCharacter*>(nullptr), FCataclysmVoidBodies::DroppedEye().CapsuleHalfHeightCm,
						 [](ACataclysmDroppedEyeCharacter&) {});
			if (Made)
			{
				// FOR AS LONG AS THE SCENE STANDS, and not for its 15 seconds.
				Made->SetLifeSpan(0.0f);
			}
			break;
		case ECreature::OfAClass:
		{
			const ACataclysmEnemyCharacter* const AsMade = One.Class ? Cast<ACataclysmEnemyCharacter>(One.Class->GetDefaultObject()) : nullptr;
			const float HalfHeight = AsMade ? AsMade->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * FMath::Min(AsMade->MostBodyScale(), UCataclysmEnemyRarity::BodyScaleForStep(
												  UCataclysmEnemyRarity::LoadEnemyRarityTable(), One.Rung)) : 0.0f;
			const FTransform Place(FRotator(0.0, One.Yaw, 0.0), Run.Middle + FVector(One.At, HalfHeight));
			Made = AsMade ? Run.World->SpawnActorDeferred<ACataclysmEnemyCharacter>(One.Class, Place, nullptr, nullptr,
																					 ESpawnActorCollisionHandlingMethod::AlwaysSpawn)
						  : nullptr;
			if (Made)
			{
				if (One.Type)
				{
					Made->DamageType = FName(One.Type);
				}
				ACataclysmDressedCreatureCharacter* const Bare = bWithItsBody ? nullptr : Cast<ACataclysmDressedCreatureCharacter>(Made);
				if (Bare)
				{
					Bare->WearNothing();
				}
				Made->FinishSpawning(Place);
				Made->SetRarityStep(One.Rung);
				if (One.Type)
				{
					// WITHOUT ANY A BLOW LANDS ON NOBODY, and a pull takes hold of nobody.
					Made->SetAttackDamage(100.0f);
				}
			}
			break;
		}
		}
		// AN EYE IS DRAWN AS THE VOID'S EYE and needs no body.
		UE_CLOG(bWithItsBody && !One.bAThing && One.Kind != ECreature::DroppedEye && (!Made || !Made->GetMesh() || !Made->GetMesh()->GetSkeletalMeshAsset()), LogCataclysm, Error,
				TEXT("BODY SHOTS: an enemy of the kind %d shows no body"), static_cast<int32>(One.Kind));
		if (!Made)
		{
			return nullptr;
		}
		if (!bItsOwnBrain)
		{
			Made->DetachFromControllerPendingDestroy();
			// WALKING NEEDS A CONTROLLER UNLESS THIS IS SET.
			Made->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		}
		else if (!Made->GetController())
		{
			Made->SpawnDefaultController();
		}
		return Made;
	}

	void TakeTheCreaturesAway(FRun& Run)
	{
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Old : Run.Creatures)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		for (TActorIterator<ACataclysmUnburiedCharacter> OutOfACoffin(Run.World.Get()); OutOfACoffin; ++OutOfACoffin)
		{
			OutOfACoffin->Destroy();
		}
		Run.Creatures.Reset();
		Run.Killed.Reset();
		Run.Halved.Reset();
	}

	void FillTheHealthOf(AActor* Who, float Share = 1.0f)
	{
		if (UAbilitySystemComponent* const Its = Who ? UCataclysmTargeting::AbilitySystemOf(Who) : nullptr)
		{
			Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
										 Share * Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		}
	}

	/** What one enemy does in this frame of a film, `Since` its deed's beginning in frames. */
	void DoTheDeed(FRun& Run, int32 Who, ACataclysmEnemyCharacter& It, const FDeed& Deed, int32 Since)
	{
		if (Since < 0 || Since > FMath::RoundToInt(Deed.Lasts * FramesPerSecond))
		{
			return;
		}
		AActor* const Player = Run.Player.Get();
		const FVector Here = It.GetActorLocation();
		if (Since == 0)
		{
			// IN THE GAME FIVE SECONDS LIE BETWEEN A STUN AND THE NEXT HOLD of any kind. Not in a film that shows them all.
			if (UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(&It))
			{
				Its->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(UCataclysmSkillEffects::StunImmuneTag()));
			}
		}
		bool bTaken = true;
		switch (Deed.Does)
		{
		case EDeed::Runs:
			It.AddMovementInput(FVector(Deed.Way, 0.0));
			break;
		case EDeed::Strikes:
			if (!It.IsPlayingAOneShot())
			{
				It.AttackTarget(nullptr);
			}
			break;
		case EDeed::IsStruck:
			bTaken = Since > 0 || It.FlinchFrom(Here + FVector(Deed.Way, 0.0) * 200.0);
			break;
		case EDeed::IsStunned:
			bTaken = Since > 0 || UCataclysmSkillEffects::ApplyStun(Player, &It, Deed.Lasts, 0.0f, /*bStunIsDesigned=*/true);
			break;
		case EDeed::IsKnockedDown:
			bTaken = Since > 0 || UCataclysmSkillEffects::ApplyKnockdown(Player, &It, Deed.Lasts, 0.0f, /*bKnockdownIsDesigned=*/true);
			break;
		case EDeed::IsAfraid:
			bTaken = Since > 0 || UCataclysmFear::ApplyFear(Player, &It, Deed.Lasts, Here - FVector(Deed.Way, 0.0) * 200.0);
			It.AddMovementInput(FVector(Deed.Way, 0.0));
			break;
		case EDeed::LosesHalfItsHealth:
			Run.Halved.Add(Who, Deed.Way.X > 0.0 ? static_cast<float>(Deed.Way.X) : 0.45f);
			break;
		case EDeed::Dies:
			Run.Killed.Add(Who);
			if (UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(&It))
			{
				// THE GAME DRAWS A DEATH BY CHANCE. In a film each of a pack dies the next one's way.
				if (It.DeathAnimations.Num() > 1)
				{
					It.DeathAnimations = {It.DeathAnimations[Who % It.DeathAnimations.Num()]};
				}
				Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
				UCataclysmSkillEffects::ApplyHit(Player, &It, 1.0e6f);
			}
			break;
		}
		UE_CLOG(!bTaken, LogCataclysm, Warning, TEXT("BODY SHOTS: enemy %d was refused its movement %d, so it is not in the film"), Who,
				static_cast<int32>(Deed.Does));
	}

	/** The enemies of a film in this frame. */
	void PlayTheCreatures(FRun& Run, const FScene& Scene, int32 Since)
	{
		if (Since == 0)
		{
			TakeTheCreaturesAway(Run);
			Run.Creatures.SetNum(Scene.Creatures.Num());
		}
		FillTheHealthOf(Run.Player.Get());
		for (int32 Which = 0; Which < Scene.Creatures.Num(); ++Which)
		{
			const FCreature& One = Scene.Creatures[Which];
			if (Since == FMath::RoundToInt(FMath::Max(0.0f, One.ComesAt) * FramesPerSecond))
			{
				Run.Creatures[Which] = MakeTheCreature(Run, One, Scene.bTheirOwnBrains);
				if (UAbilitySystemComponent* const Its = Scene.bFight && Scene.Deeds.IsEmpty() ? UCataclysmTargeting::AbilitySystemOf(Run.Creatures[Which].Get()) : nullptr)
				{
					// IT IS THERE TO BE STRUCK MORE THAN ONCE.
					Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1.0e6f);
					// A CREATURE HAS NO ATTACK DAMAGE until a floor gives it some, and a blow without any lands on nobody: until 2026-12-24 no `StruckAt` shook anyone.
					Run.Creatures[Which]->SetAttackDamage(100.0f);
				}
				if (UAbilitySystemComponent* const Its = !Scene.bFight && !Scene.Casts.IsEmpty() ? UCataclysmTargeting::AbilitySystemOf(Run.Creatures[Which].Get()) : nullptr)
				{
					// IT IS THERE TO BE STRUCK, every time, and to be seen afterwards: Bone Choir killed all four at once (2027-01-01).
					Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
					Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1.0e6f);
					FillTheHealthOf(Run.Creatures[Which].Get());
				}
				if (ACataclysmImpCharacter* const Imp = Cast<ACataclysmImpCharacter>(Run.Creatures[Which].Get()); Imp && One.ComesAt >= 0.0f)
				{
					Imp->ClawOutOfTheGround(Run.Middle.Z);
				}
				else if (Run.Creatures[Which].IsValid() && One.ComesAt >= 0.0f)
				{
					Run.Creatures[Which]->BeginTheClimb(Run.Creatures[Which]->GetActorLocation().Z);
				}
			}
			ACataclysmEnemyCharacter* const It = Run.Creatures[Which].Get();
			if (!It || Run.Killed.Contains(Which))
			{
				continue;
			}
			const float* const Share = Run.Halved.Find(Which);
			FillTheHealthOf(It, Share ? *Share : 1.0f);
			if (Scene.NoticesAt > 0.0f)
			{
				It->SightRadiusMultiplier = Since < FMath::RoundToInt(Scene.NoticesAt * FramesPerSecond) ? 0.0f : 1.0f;
			}
			for (const FDeed& Deed : Scene.Deeds)
			{
				if (Deed.Who == Which || Deed.Who == INDEX_NONE)
				{
					DoTheDeed(Run, Which, *It, Deed, Since - FMath::RoundToInt(Deed.Seconds * FramesPerSecond));
				}
			}
		}
	}

	void ClearTheStage(FRun& Run)
	{
		TakeTheCreaturesAway(Run);
		for (const TWeakObjectPtr<AActor>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
		if (Run.Shroud.IsValid())
		{
			FCataclysmDeathLooks::Look.End(*Run.Shroud);
		}
		Run.Shroud = nullptr;
	}

	/** What Death's skills leave on an enemy, asked for as they ask for it: the aura's weakness by its own look, which a thing gets as well. */
	void DoWhatDeathDoes(const FRun& Run, ACataclysmEnemyCharacter& To, EDeaths What)
	{
		UAbilitySystemComponent* const Its = UCataclysmTargeting::AbilitySystemOf(&To);
		if (!Its || What == EDeaths::Nothing)
		{
			return;
		}
		Its->AddLooseGameplayTag(UCataclysmDebuffs::WeakenTag());
		FCataclysmVisualPlace Place;
		Place.At = Place.Toward = To.GetActorLocation();
		Place.Body = &To;
		FCataclysmDeathLooks::Look.Begin(*Run.Player, TEXT("Death_All_Aura"), ECataclysmVisualMoment::Cursed, TEXT("Death"), Place, To.GetRootComponent());
		if (What == EDeaths::WeakenedSlowedAndRotting && To.GetMesh())
		{
			const double Half = To.GetSimpleCollisionHalfHeight();
			FCataclysmDeathSigns::Rime(*To.GetMesh(), FCataclysmDeathSigns::RimeFor(50.0f), 0.0f);
			// FROM A WOUND TOWARD THE CAMERA.
			FCataclysmDeathSigns::Rot(*To.GetMesh(), To.GetActorLocation() + FVector(-To.GetSimpleCollisionRadius(), 0.0, Half * 0.3), static_cast<float>(Half) * 0.48f, 0.0f);
		}
	}

	/**
	 * The light chosen for the dungeons on 2026-12-23, which the game does not have yet: the numbers of `lights_sky6.5` of the pictures it was
	 * chosen from. Or the level's own.
	 */
	void TheNewLight(const FRun& Run, bool bNew)
	{
		if (!Run.Sun.IsValid() || !Run.Sky.IsValid())
		{
			UE_LOG(LogCataclysm, Error, TEXT("BODY SHOTS: the level has no sun or no sky light"));
			return;
		}
		Run.Sun->SetActorRotation(bNew ? FRotator(-45.0, 150.0, 0.0) : Run.SunStands);
		Run.Sun->GetLightComponent()->SetLightColor(bNew ? FLinearColor(1.0f, 0.93f, 0.84f) : FLinearColor::White);
		Run.Sun->GetLightComponent()->SetIntensity(bNew ? 3.5355f : Run.SunShines);
		Run.Sky->GetLightComponent()->SetLightColor(bNew ? FLinearColor(1.0f, 0.78f, 0.58f) : FLinearColor::White);
		Run.Sky->GetLightComponent()->SetIntensity(bNew ? 8.32f : Run.SkyShines);
	}

	/** What the floor and the walls wear in this scene. */
	void LayTheStone(const FRun& Run, const FScene& Scene)
	{
		ACataclysmDungeonFloor* const Floor = Run.Floor.Get();
		if (!Floor)
		{
			return;
		}
		UInstancedStaticMeshComponent* const Parts[2][2] = {{Floor->Ground, Floor->ChamberGround}, {Floor->Walls, Floor->ChamberWalls}};
		for (int32 Which = 0; Which < 2; ++Which)
		{
			UMaterialInterface* Look = Run.OwnLooks[Which].Get();
			if (Scene.Stone != EStone::AsTheyAre)
			{
				FString File;
				FParse::Value(FCommandLine::Get(), Which == 0 ? TEXT("-CataclysmBodyShotsFloor=") : TEXT("-CataclysmBodyShotsWalls="), File);
				UMaterialInterface* const Stone = File.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *File);
				UE_CLOG(!Stone, LogCataclysm, Error, TEXT("BODY SHOTS: %s stands on the game's own floor and walls, because there is no '%s'"), *Scene.Name, *File);
				UMaterialInstanceDynamic* const Dark =
					Stone && Scene.Stone == EStone::DarkStone ? UMaterialInstanceDynamic::Create(Stone, Floor) : nullptr;
				if (Dark)
				{
					Dark->SetScalarParameterValue(TEXT("Bright"), DarkStone);
				}
				Look = Dark ? Dark : Stone ? Stone : Look;
			}
			for (UInstancedStaticMeshComponent* const Part : Parts[Which])
			{
				if (Part)
				{
					Part->SetMaterial(0, Look);
					// THE NEAR WALL'S SHADOW lies black over the lower edge of a picture on the dark stone.
					Part->SetCastShadow(Which == 0 || Scene.Stone != EStone::DarkStone);
				}
			}
		}
	}

	/** The player's figure is white in the game today. In a picture on the dark stone it is dark grey, and white again in the others. */
	void PaintThePlayer(ACataclysmPlayerCharacter& Player, bool bDark)
	{
		USkeletalMeshComponent* const Figure = Player.GetMesh();
		for (int32 Slot = 0; Figure && Slot < Figure->GetNumMaterials(); ++Slot)
		{
			Figure->SetMaterial(Slot, nullptr);
			UMaterialInstanceDynamic* const Grey = bDark ? Figure->CreateDynamicMaterialInstance(Slot) : nullptr;
			for (const TCHAR* const Tint : {TEXT("Paint Tint"), TEXT("Base Color"), TEXT("LogoTint")})
			{
				if (Grey)
				{
					Grey->SetVectorParameterValue(Tint, FLinearColor(0.03f, 0.03f, 0.033f));
				}
			}
		}
	}

	/** An enemy that does nothing and does not die. */
	void PutTheEnemy(FRun& Run, const FVector& At)
	{
		if (Run.Enemy.IsValid())
		{
			Run.Enemy->Destroy();
		}
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Run.Enemy = Run.World->SpawnActor<ACataclysmEnemyCharacter>(Run.Middle + At, FRotator::ZeroRotator, Parameters);
		if (Run.Enemy.IsValid())
		{
			Run.Enemy->DetachFromControllerPendingDestroy();
			Run.Enemy->SetHealth(1.0e9f);
		}
	}

	void Stage(FRun& Run, const FScene& Scene)
	{
		ClearTheStage(Run);
		ACataclysmPlayerCharacter& Player = *Run.Player;
		// WHAT IS PLACED LOOKS THE WAY THE PLAYER DOES: a little toward the camera, so that its front is seen.
		Player.TeleportTo(Run.Middle + FVector(Scene.PlayerAt, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator(0.0, -150.0, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
		Player.AddCameraZoom((Player.GetTargetCameraDistance() - Scene.CameraCm) / 100.0f);
		PaintThePlayer(Player, Scene.Stone == EStone::DarkStone || Scene.Stone == EStone::NewLight);
		// VOIDLINGS CLING ONLY WHERE A RULE OF THE FLOOR SAYS SO, and none does here.
		ACataclysmVoidlingCharacter::bNoneClings = true;
		if (Scene.Name.StartsWith(TEXT("ash")))
		{
			FCataclysmSkillVisuals::LoadAhead({FName(TEXT("Death_All_Aura")), FName(TEXT("Death_Dagger_Ultimate")), FName(TEXT("Death_Dagger_Support")),
											   FName(TEXT("Death_Greataxe_Support")), FName(TEXT("Death_Staff_Ultimate")), FName(TEXT("Death_Staff_Movement"))},
											  /*bWait=*/true);
		}
		for (const FCreature& One : Scene.Creatures)
		{
			ACataclysmEnemyCharacter* const Made = MakeTheCreature(Run, One, /*bItsOwnBrain=*/false);
			Run.Creatures.Add(Made);
			if (Made)
			{
				DoWhatDeathDoes(Run, *Made, Scene.OnThem);
			}
		}
		if (Scene.bInTheShroud)
		{
			FCataclysmVisualPlace Place;
			Place.At = Place.Toward = Player.GetActorLocation();
			Place.Body = &Player;
			Run.Shroud = FCataclysmDeathLooks::Look.Begin(Player, TEXT("Death_Dagger_Support"), ECataclysmVisualMoment::While, TEXT("Death"), Place, Player.GetRootComponent());
			UE_CLOG(!Run.Shroud.IsValid(), LogCataclysm, Error, TEXT("BODY SHOTS: %s: the player wears no shroud"), *Scene.Name);
		}
		for (const FStand& One : Scene.Stands)
		{
			AActor* const Made = Make(Run, One);
			UE_CLOG(!Made, LogCataclysm, Error, TEXT("BODY SHOTS: %s of %s could not be made"), One.Name, One.Skill ? One.Skill : TEXT("no skill"));
			Run.Staged.Add(Made);
		}
	}

	/** Says which of them show no body. */
	void CheckTheStage(const FRun& Run, const FScene& Scene)
	{
		for (int32 Index = 0; Index < Run.Staged.Num(); ++Index)
		{
			const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Run.Staged[Index].Get());
			UE_CLOG(!Shown || !Shown->GetBody(), LogCataclysm, Error, TEXT("BODY SHOTS: %s: %s shows no body"), *Scene.Name,
					Scene.Stands[Index].Skill ? Scene.Stands[Index].Skill : Scene.Stands[Index].Name);
		}
	}

	/** The light and the exposure a picture is taken in, and where in it a bare piece of the floor is, so that its colour can be read. */
	void SayTheLight(const FRun& Run, const FScene& Scene)
	{
		for (TObjectIterator<ULightComponentBase> Light; Light; ++Light)
		{
			if (Light->GetWorld() == Run.World.Get() && Light->IsRegistered() && Light->IsVisible()
				&& (Light->IsA<UDirectionalLightComponent>() || Light->IsA<USkyLightComponent>()))
			{
				UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s: %s, intensity %.3f, colour %s"), *Scene.Name, *Light->GetClass()->GetName(),
					   Light->Intensity, *Light->GetLightColor().ToString());
			}
		}
		const APlayerController* const Controller = Run.World->GetFirstPlayerController();
		ULocalPlayer* const Local = Controller ? Controller->GetLocalPlayer() : nullptr;
		if (!Local || !Local->ViewportClient)
		{
			return;
		}
		FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(Local->ViewportClient->Viewport, Run.World->Scene,
																			 Local->ViewportClient->EngineShowFlags).SetRealtimeUpdate(true));
		FVector From;
		FRotator Turned;
		if (const FSceneView* const View = Local->CalcSceneView(&Family, From, Turned, Local->ViewportClient->Viewport))
		{
			const FFinalPostProcessSettings& Used = View->FinalPostProcessSettings;
			UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s: exposure method %d, minimum %.3f, maximum %.3f, bias %.3f, shown exposure %s"), *Scene.Name,
				   static_cast<int32>(Used.AutoExposureMethod.GetValue()), Used.AutoExposureMinBrightness, Used.AutoExposureMaxBrightness,
				   Used.AutoExposureBias, Family.EngineShowFlags.EyeAdaptation ? TEXT("adapts") : TEXT("does not adapt"));
		}
		const ACataclysmDungeonFloor* const Floor = Run.Floor.Get();
		const UMaterialInterface* const Wears = Floor && Floor->Ground ? Floor->Ground->GetMaterial(0) : nullptr;
		float Bright = -1.0f;
		if (Wears)
		{
			Wears->GetScalarParameterValue(FName(TEXT("Bright")), Bright);
		}
		FVector2D Dot = FVector2D::ZeroVector;
		Controller->ProjectWorldLocationToScreen(Run.Middle + FVector(-60.0, -80.0, 0.0), Dot);
		UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s: a dot of the bare floor is at %.0f, %.0f of the picture; it wears %s, Bright %.3f"), *Scene.Name,
			   Dot.X, Dot.Y, *GetNameSafe(Wears), Bright);
	}

	/** What each of them does in this moment, for a film in which one stands where it should fight. */
	void SayWhatTheyDo(const FRun& Run)
	{
		for (const TWeakObjectPtr<AActor>& Each : Run.Staged)
		{
			const ACataclysmMinion* const Minion = Cast<ACataclysmMinion>(Each.Get());
			const ACataclysmEnemyController* const Brain = Minion ? Cast<ACataclysmEnemyController>(Minion->GetController()) : nullptr;
			if (!Brain)
			{
				continue;
			}
			UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s at %s, %.0f cm/s, %.0f cm from the enemy: %s, target %s, path status %d (0 stands, 3 walks)"), *Minion->TypeName,
				   *(Minion->GetActorLocation() - Run.Middle).ToCompactString(), Minion->GetVelocity().Size2D(),
				   Run.Enemy.IsValid() ? FVector::Dist2D(Minion->GetActorLocation(), Run.Enemy->GetActorLocation()) : -1.0,
				   *UEnum::GetValueAsString(Brain->LastAction), *GetNameSafe(Brain->CurrentTarget),
				   static_cast<int32>(Brain->GetMoveStatus()));
		}
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Each : Run.Creatures)
		{
			const ACataclysmEnemyController* const Brain = Each.IsValid() ? Cast<ACataclysmEnemyController>(Each->GetController()) : nullptr;
			UE_CLOG(Brain != nullptr, LogCataclysm, Display, TEXT("BODY SHOTS: %s at %s, %.0f cm/s: %s, winding up %d"), *Each->GetName(),
					*(Each->GetActorLocation() - Run.Middle).ToCompactString(), Each->GetVelocity().Size2D(),
					*UEnum::GetValueAsString(Brain->LastAction), Brain->WindingUpAbility);
		}
		for (TActorIterator<ACataclysmProjectile> Bolt(Run.World.Get()); Bolt; ++Bolt)
		{
			UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: a bolt at %s"), *(Bolt->GetActorLocation() - Run.Middle).ToCompactString());
		}
	}

	/** Presses or lets go the key of one cast, as the player does. */
	void PressTheKey(const FRun& Run, const FCast& One, bool bDown)
	{
		ACataclysmPlayerCharacter* const Player = Run.Player.Get();
		ACataclysmPlayerController* const Controller = Cast<ACataclysmPlayerController>(Player->GetController());
		UCataclysmAbilitySystemComponent* const System = Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
		UCataclysmWeaponSlotsComponent* const Slots = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		if (!Controller || !System || !Slots)
		{
			return;
		}
		if (!bDown)
		{
			System->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(One.Slot));
			return;
		}
		Slots->SetDamageType(One.Type);
		Slots->EquipWeaponType(One.Weapon);
		// THREE OF THE FOUR ARE ULTIMATES, whose wait and whose price are longer and higher than this film.
		const FGameplayTagContainer Cools(UCataclysmSkillSlots::CooldownTag(One.Slot));
		System->RefillSkillCharges(Cools);
		System->RemoveActiveEffectsWithGrantedTags(Cools);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(),
										System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
		const FCataclysmFervourSource FervourLogSource(System, TEXT("the film of the servants"));
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
										System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()));
		const FVector Point = Run.Middle + FVector(One.At, 0.0);
		Controller->PointCursorForTest(One.bAtTheEnemy ? Run.Enemy.Get() : nullptr, Point);
		System->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(One.Slot), &Point);
	}

	/** Looks from near, the way the game's camera looks, at the first of the raised as soon as it is there, and at its place before that. */
	void LookFromNear(FRun& Run, const FScene& Scene)
	{
		APlayerController* const Controller = Run.World->GetFirstPlayerController();
		if (!Controller || Run.bNearEyeHasFound)
		{
			return;
		}
		if (!Run.NearEye.IsValid())
		{
			Run.NearEye = Run.World->SpawnActor<ACameraActor>();
			if (!Run.NearEye.IsValid())
			{
				return;
			}
			Run.NearEye->GetCameraComponent()->SetConstraintAspectRatio(false);
			Controller->SetViewTarget(Run.NearEye.Get());
		}
		if (Scene.StillAt)
		{
			const FRotator Down(-60.0, 0.0, 0.0);
			Run.bNearEyeHasFound = true;
			Run.NearEye->GetCameraComponent()->SetFieldOfView(Scene.StillDegrees);
			Run.NearEye->SetActorLocationAndRotation(Run.Middle + FVector(*Scene.StillAt, 45.0) - Down.Vector() * Scene.NearCm, Down);
			return;
		}
		const AActor* const Seen = Run.Staged.IsEmpty() ? nullptr : Run.Staged[0].Get();
		Run.bNearEyeHasFound = Seen != nullptr;
		if (!Scene.Creatures.IsEmpty() && Scene.Casts.IsEmpty())
		{
			// ONE ENEMY ALONE IS FOLLOWED, a third of the picture high.
			Run.bNearEyeHasFound = false;
			const AActor* const Alone = Run.Creatures.IsEmpty() ? nullptr : Run.Creatures[0].Get();
			const FVector Its = Alone ? Alone->GetActorLocation() : Run.Middle + FVector(Scene.Creatures[0].At, 0.0);
			const FRotator Down(-60.0, 0.0, 0.0);
			Run.NearEye->GetCameraComponent()->SetFieldOfView(50.0f);
			Run.NearEye->SetActorLocationAndRotation(FVector(Its.X, Its.Y, Run.Middle.Z + 45.0) - Down.Vector() * Scene.NearCm, Down);
			return;
		}
		const FVector At = (Seen ? FVector(Seen->GetActorLocation().X, Seen->GetActorLocation().Y, Run.Middle.Z)
								 : Run.Middle + FVector(Scene.Stands[0].At, 0.0)) + FVector(0.0, 0.0, 100.0);
		const FRotator Looks(-60.0, 0.0, 0.0);
		Run.NearEye->SetActorLocationAndRotation(At - Looks.Vector() * Scene.NearCm, Looks);
	}

	void SayWhereTheHandsAre(const FRun& Run, const FScene& Scene, int32 Since)
	{
		for (int32 Which = 0; Which < Run.Creatures.Num(); ++Which)
		{
			const USkeletalMeshComponent* const Body = Run.Creatures[Which].IsValid() ? Run.Creatures[Which]->GetMesh() : nullptr;
			for (int32 Bone = 0; Body && Body->GetSkeletalMeshAsset() && Bone < Body->GetNumBones(); ++Bone)
			{
				const FString Name = Body->GetBoneName(Bone).ToString();
				if (Name.Contains(Scene.StepBones))
				{
					const FVector At = Body->GetBoneLocation(Body->GetBoneName(Bone)) - Run.Middle;
					UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: STEP %s %d %d %s %.2f %.2f %.2f"), *Scene.Name, Which, Since, *Name, At.X, At.Y, At.Z);
				}
			}
		}
	}

	/** The player runs on along the ring, on their own legs. */
	void RunRoundTheMiddle(const FRun& Run, const FScene& Scene, int32 Since)
	{
		if (Since < FMath::RoundToInt(Scene.RunsFrom * FramesPerSecond) || Since > FMath::RoundToInt(Scene.RunsUntil * FramesPerSecond))
		{
			return;
		}
		const FVector Out = (Run.Player->GetActorLocation() - Run.Middle) * FVector(1.0, 1.0, 0.0);
		const FVector Outward = Out.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::BackwardVector);
		// BACK TO THE RING where a blow or its own speed has carried it off.
		const double Off = (Out.Size2D() - Scene.RunsRoundCm) / 100.0;
		Run.Player->AddMovementInput((FVector(-Outward.Y, Outward.X, 0.0) - Outward * FMath::Clamp(Off, -0.8, 0.8)).GetSafeNormal2D());
	}

	/** One frame of the film. Answers false when it is over. */
	bool FilmOneFrame(FRun& Run, const FScene& Scene, int32 Since)
	{
		if (Since == 0)
		{
			// STAGED ANEW with every file at hand, so that their opening is filmed too.
			Stage(Run, Scene);
			Run.WalkedFrames = 0;
			Run.SlowedAt = INDEX_NONE;
			if (!Scene.Casts.IsEmpty())
			{
				ClearTheStage(Run);
			}
			if (Scene.bFight && Scene.Creatures.IsEmpty())
			{
				PutTheEnemy(Run, FVector(Scene.EnemyAt, 100.0));
			}
		}
		if (!Scene.Creatures.IsEmpty())
		{
			PlayTheCreatures(Run, Scene, Since);
		}
		if (Run.SlowedAt == INDEX_NONE && Run.Creatures.ContainsByPredicate([](const TWeakObjectPtr<ACataclysmEnemyCharacter>& One)
																			  { return One.IsValid() && UCataclysmSkillEffects::HasTag(One.Get(), UCataclysmDebuffs::CrippleTag()); }))
		{
			// SO THAT THE PICTURES SO LONG AFTER THE SLOW CAN BE FOUND (`sheets.py` of the turn).
			Run.SlowedAt = Since / FramesPerFilmPicture;
			UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s: the first is slowed in picture %d"), *Scene.Name, Run.SlowedAt);
		}
		if (Scene.StepBones)
		{
			SayWhereTheHandsAre(Run, Scene, Since);
		}
		if (Scene.RunsRoundCm > 0.0f)
		{
			RunRoundTheMiddle(Run, Scene, Since);
		}
		const auto IsNow = [Since](float Seconds) { return Since == FMath::RoundToInt(Seconds * FramesPerSecond); };
		for (const FCast& One : Scene.Casts)
		{
			if (IsNow(One.Seconds) || IsNow(One.Seconds + KeyHeldSeconds))
			{
				PressTheKey(Run, One, /*bDown=*/IsNow(One.Seconds));
			}
		}
		if (Scene.bPallOfEnding)
		{
			// ITS KEY AGAIN AT THE END, so that it does not burn on in the next scene.
			for (const float Seconds : {0.3f, Scene.Seconds - 0.3f})
			{
				if (IsNow(Seconds) || IsNow(Seconds + KeyHeldSeconds))
				{
					PressTheKey(Run, {Seconds, TEXT("Dagger"), ECataclysmAbilitySlot::Aura, Scene.PlayerAt + FVector2D(0.0, 100.0)}, /*bDown=*/IsNow(Seconds));
				}
			}
		}
		if (!Scene.Casts.IsEmpty())
		{
			// WHATEVER HAS RISEN BY NOW.
			Run.Staged.Reset();
			for (TActorIterator<ACataclysmMinion> Risen(Run.World.Get()); Risen; ++Risen)
			{
				const bool bAnotherIsThere = Run.Staged.ContainsByPredicate([&Risen](const TWeakObjectPtr<AActor>& There)
																			 { return CastChecked<ACataclysmMinion>(There.Get())->TypeName == Risen->TypeName; });
				if (Scene.bOneAlone && bAnotherIsThere)
				{
					Risen->Destroy();
				}
				else
				{
					Run.Staged.Add(*Risen);
				}
			}
		}
		if (Scene.NearCm > 0.0f)
		{
			LookFromNear(Run, Scene);
		}
		if ((Scene.bFight || Scene.bTheirOwnBrains) && Since % FMath::RoundToInt(0.2f * FramesPerSecond) == 0)
		{
			SayWhatTheyDo(Run);
		}
		for (int32 Index = 0; Index < Run.Staged.Num(); ++Index)
		{
			ACataclysmMinion* const Minion = Cast<ACataclysmMinion>(Run.Staged[Index].Get());
			if (!Minion)
			{
				continue;
			}
			if (Scene.bFight)
			{
				// THEIR OWN BRAINS DO THE REST.
				const UCataclysmMinionBodyComponent* const Shown = UCataclysmMinionBodyComponent::Of(Minion);
				Run.WalkedFrames = Minion->GetVelocity().Size2D() > 300.0 ? Run.WalkedFrames + 1 : 0;
				if (Scene.StruckAt >= 0.0f && Run.WalkedFrames >= FMath::RoundToInt(Scene.StruckWalkingFor * FramesPerSecond) && Since >= FMath::RoundToInt(Scene.StruckAt * FramesPerSecond) && Shown && Shown->LastFlinchedAt() < 0.0
					&& Shown->GetSkeletal() && !UCataclysmCreatureAnimInstance::PlaysAOneShot(Shown->GetSkeletal())
					&& !Run.Creatures.IsEmpty() && Run.Creatures[0].IsValid())
				{
					if (UAbilitySystemComponent* const Its = Minion->GetAbilitySystemComponent())
					{
						// NO BLOW HERE MAY KILL IT: when it ends is the scene's word.
						Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 1.0e6f);
						FillTheHealthOf(Minion);
					}
					UCataclysmSkillEffects::ApplyHit(Run.Creatures[0].Get(), Minion, 20.0f);
					UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: struck %.2f s after the beginning, at %.0f cm/s: %s"), Since / static_cast<float>(FramesPerSecond),
						   Minion->GetVelocity().Size2D(), Shown->LastFlinchedAt() >= 0.0 ? TEXT("it flinches") : TEXT("no flinch"));
				}
				if (IsNow(Scene.EndsAt))
				{
					Minion->HandleDeath();
				}
				continue;
			}
			if (!Scene.Stands.IsValidIndex(Index))
			{
				// ONE THAT THE SCENE'S OWN SKILL CALLED is none of its stands.
				continue;
			}
			const bool bTrap = Scene.Stands[Index].Made == EMade::Trap;
			if (!bTrap && (IsNow(StrikesAtSeconds[0]) || IsNow(StrikesAtSeconds[1])))
			{
				UCataclysmMinionBodyComponent::Strikes(*Minion, Run.Player.Get());
			}
			if (bTrap && IsNow(GoesOffAtSeconds))
			{
				UCataclysmMinionBodyComponent::GoesOff(*Minion, Run.Player.Get());
				if (FCString::Strcmp(Scene.Stands[Index].Skill, TEXT("War_Dagger_Movement")) != 0)
				{
					Minion->Destroy();
				}
			}
			else if (IsNow(EndsAtSeconds))
			{
				Index % 2 == 0 ? Minion->HandleDeath() : Minion->LifeSpanExpired();
			}
		}
		if (Since % FramesPerFilmPicture == 0)
		{
			FScreenshotRequest::RequestScreenshot(Run.Folder / Scene.Name / FString::Printf(TEXT("%04d.png"), Since / FramesPerFilmPicture),
												  /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		return Since < FMath::RoundToInt((Scene.bFight || !Scene.Creatures.IsEmpty() ? Scene.Seconds : FilmSeconds) * FramesPerSecond);
	}

	float MiddleOf(TArray<float> Of)
	{
		Of.Sort();
		return Of.IsEmpty() ? 0.0f : Of[Of.Num() / 2];
	}

	/** What the pose of the first of them is worked out for: what a body costs follows its bones and how often they are asked for. */
	void SayHowManyBones(const FRun& Run, const FScene& Scene)
	{
		const ACharacter* const First = !Run.Staged.IsEmpty() ? Cast<ACharacter>(Run.Staged[0].Get())
			: !Run.Creatures.IsEmpty() ? Run.Creatures[0].Get() : nullptr;
		const USkeletalMeshComponent* const Body = First ? First->GetMesh() : nullptr;
		const USkeletalMesh* const Mesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
		if (!Mesh || !Mesh->GetSkeleton())
		{
			return;
		}
		UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s: %d bones in the body, %d in the skeleton, %d virtual; detail level %d of %d, a pose of %d bones there; asked for every %d frames, evaluated every %d; %d things hang on it"),
			   *Scene.Name, Mesh->GetRefSkeleton().GetRawBoneNum(), Mesh->GetSkeleton()->GetReferenceSkeleton().GetRawBoneNum(),
			   Mesh->GetSkeleton()->GetVirtualBones().Num(), Body->GetPredictedLODLevel(), Mesh->GetLODNum(), Body->RequiredBones.Num(),
			   Body->AnimUpdateRateParams ? Body->AnimUpdateRateParams->UpdateRate : 0,
			   Body->AnimUpdateRateParams ? Body->AnimUpdateRateParams->EvaluationRate : 0, Body->GetAttachChildren().Num());
	}

	/** THE SAME BODIES ALL THE TIME, standing, so that the ash is all that differs between two turns. */
	void PutTheAshOnAndOff(FRun& Run, int32 Since, bool bOn)
	{
		if (Since == 0)
		{
			ClearTheStage(Run);
			for (int32 Index = 0; Index < CostAshen; ++Index)
			{
				FCreature Each{ECreature::Imp, Index, FVector2D(-330.0 + 190.0 * (Index / 8), 165.0 * (Index % 8 - 3.5))};
				Run.Creatures.Add(MakeTheCreature(Run, Each, /*bItsOwnBrain=*/false));
			}
		}
		int32 InThePicture = 0;
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Each : Run.Creatures)
		{
			USkeletalMeshComponent* const Body = Each.IsValid() ? Each->GetMesh() : nullptr;
			if (!Body)
			{
				continue;
			}
			InThePicture += Body->WasRecentlyRendered(0.1f) ? 1 : 0;
			if (Since % CostFrames == 0)
			{
				bOn ? static_cast<void>(FCataclysmDeathSigns::Ash(*Body, 0.0f)) : FCataclysmDeathSigns::EndAsh(*Body);
			}
		}
		UE_CLOG(Since % CostFrames == CostFrames - 1, LogCataclysm, Display, TEXT("BODY SHOTS: %d of %d are in the picture, %s"), InThePicture, Run.Creatures.Num(),
				bOn ? TEXT("in ash") : TEXT("as they are"));
	}

	/** One frame of the cost. Answers false when it is over, and logs it then. */
	bool MeasureOneFrame(FRun& Run, const FScene& Scene, int32 Since)
	{
		const int32 Turn = Since / CostFrames;
		const bool bOfAsh = Scene.OnThem != EDeaths::Nothing;
		const TCHAR* const Without = bOfAsh ? TEXT("nothing on them") : TEXT("the plain cone");
		const TCHAR* const With = bOfAsh ? TEXT("ash on them") : TEXT("their bodies");
		const auto ShowUnit = [&Run](bool bShown)
		{
			if (GEngine->GameViewport && GEngine->GameViewport->IsStatEnabled(TEXT("Unit")) != bShown)
			{
				GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
			}
		};
		if (Turn >= CostTurns)
		{
			for (int32 On = 0; On < 2; ++On)
			{
				const int32 Frames = FMath::Max(1, Run.Counted[On]);
				UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s, %d of them in a fight with %s: graphics %.1f us, game thread %.1f us, over %d frames"),
					   *Scene.Name, bOfAsh ? CostAshen : CostMinions, On ? With : Without, 1000.0 * Run.GpuMs[On] / Frames,
					   1000.0 * Run.GameMs[On] / Frames, Run.Counted[On]);
				FString Turns;
				for (int32 First = 0; First < Run.GameEach[On].Num(); First += CostFrames - CostFramesLeftOut)
				{
					Turns += FString::Printf(TEXT(" %.0f"), 1000.0f * MiddleOf(TArray<float>(MakeArrayView(Run.GameEach[On]).Slice(
						First, FMath::Min(CostFrames - CostFramesLeftOut, Run.GameEach[On].Num() - First)))));
				}
				UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s with %s: game thread's median %.1f us; of each turn%s"), *Scene.Name,
					   On ? With : Without, 1000.0f * MiddleOf(Run.GameEach[On]), *Turns);
				Turns.Reset();
				for (int32 First = 0; First < Run.GpuEach[On].Num(); First += CostFrames - CostFramesLeftOut)
				{
					Turns += FString::Printf(TEXT(" %.0f"), 1000.0f * MiddleOf(TArray<float>(MakeArrayView(Run.GpuEach[On]).Slice(
						First, FMath::Min(CostFrames - CostFramesLeftOut, Run.GpuEach[On].Num() - First)))));
				}
				UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s with %s: the graphics card's median %.1f us; of each turn%s"), *Scene.Name,
					   On ? With : Without, 1000.0f * MiddleOf(Run.GpuEach[On]), *Turns);
				Run.GameEach[On].Reset();
				Run.GpuEach[On].Reset();
				Run.GpuMs[On] = Run.GameMs[On] = 0.0;
				Run.Counted[On] = 0;
			}
			ShowUnit(false);
			Run.Shown.Emplace(Run.Table);
			return false;
		}
		ShowUnit(true);
		FillTheHealthOf(Run.Player.Get());
		const int32 On = Turn % 2;
		if (Turn == 1 && Since % CostFrames == CostFrames - 1)
		{
			SayHowManyBones(Run, Scene);
		}
		if (bOfAsh)
		{
			PutTheAshOnAndOff(Run, Since, On == 1);
		}
		else if (Since % CostFrames == 0)
		{
			ClearTheStage(Run);
			Run.Shown.Emplace(On ? TConstArrayView<FCataclysmMinionBody>(Run.Table) : TConstArrayView<FCataclysmMinionBody>());
			for (int32 Index = 0; !Scene.Creatures.IsEmpty() && Index < CostMinions; ++Index)
			{
				// ENEMIES FIGHT THE PLAYER, who does not die.
				FCreature Each = Scene.Creatures[Index % Scene.Creatures.Num()];
				Each.At = FVector2D(330.0 + 190.0 * (Index / 5), 190.0 * (Index % 5 - 2));
				Run.Creatures.Add(MakeTheCreature(Run, Each, /*bItsOwnBrain=*/true, /*bWithItsBody=*/On == 1));
			}
			if (Scene.Creatures.IsEmpty() && !Run.Enemy.IsValid())
			{
				PutTheEnemy(Run, FVector(350.0, 0.0, 100.0));
			}
			for (int32 Index = 0; !Scene.Stands.IsEmpty() && Index < CostMinions; ++Index)
			{
				const FStand& Each = Scene.Stands[Index % Scene.Stands.Num()];
				Run.Staged.Add(Make(Run, {Each.Made, Each.Skill, Each.Name,
										  FVector2D(-150.0 - 170.0 * (Index / 5), 170.0 * (Index % 5 - 2))}));
			}
		}
		if (Since % CostFrames >= CostFramesLeftOut)
		{
			// THE FIGURES OF `stat unit`, which the engine keeps only while that is shown.
			if (const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
			{
				Run.GpuMs[On] += Times->RawGPUFrameTime[0];
				Run.GameMs[On] += Times->RawGameThreadTime;
				Run.GameEach[On].Add(Times->RawGameThreadTime);
				Run.GpuEach[On].Add(Times->RawGPUFrameTime[0]);
				++Run.Counted[On];
			}
		}
		return true;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			Run.bReady = FindTheFloor(Run);
			if (!Run.bReady && FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
			{
				Quit(false, TEXT("no dungeon floor with a player on it appeared; start it on /Game/Maps/L_Dungeon"));
				return false;
			}
			return true;
		}
		UWorld* World = Run.World.Get();
		if (!World || !Run.Player.IsValid())
		{
			Quit(false, TEXT("the player or the floor is gone"));
			return false;
		}
		ClearTheScene(Run, World);
		const FScene& Scene = Run.Scenes[Run.Scene];
		if (Run.Frame == 0)
		{
			Run.Middle = Scene.bAtAWall ? Run.BeforeAWall : Run.Open;
			LayTheStone(Run, Scene);
			TheNewLight(Run, Scene.Stone == EStone::NewLight);
			Stage(Run, Scene);
		}
		const int32 Taken = FMath::RoundToInt(SettleSeconds * FramesPerSecond);
		if (Run.Frame == Taken)
		{
			if (ShadersLeft())
			{
				// STAGED AGAIN once they are ready: what has no shader yet is not drawn.
				Run.Frame = 0;
				return true;
			}
			CheckTheStage(Run, Scene);
		}
		if (Scene.bFilm || Scene.bCost)
		{
			if (Run.Frame < Taken || (Scene.bFilm ? FilmOneFrame(Run, Scene, Run.Frame - Taken) : MeasureOneFrame(Run, Scene, Run.Frame - Taken)))
			{
				++Run.Frame;
				return true;
			}
			Run.Frame = Taken + 10;
		}
		else if (Run.Frame == Taken)
		{
			SayTheLight(Run, Scene);
			FScreenshotRequest::RequestScreenshot(Run.Folder / Scene.Name + TEXT(".png"), /*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
		}
		if (++Run.Frame <= Taken + 10)
		{
			return true;
		}
		Run.Frame = 0;
		if (Run.Enemy.IsValid())
		{
			// ONLY FOR THE SCENE IT WAS PUT THERE FOR.
			Run.Enemy->Destroy();
		}
		if (Run.NearEye.IsValid())
		{
			World->GetFirstPlayerController()->SetViewTarget(Run.Player.Get());
			Run.NearEye->Destroy();
		}
		Run.bNearEyeHasFound = false;
		if (++Run.Scene < Run.Scenes.Num())
		{
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d scenes"), Run.Scenes.Num()));
		return false;
	}

	/**
	 * `-NoGeneralEffects`: the effects every hit, shot, swing, cast and zone without a look of its own is drawn with are taken away as soon as
	 * they are made, after the actors have moved and before the picture is drawn. FOR A CHECKOUT WITHOUT THE FILES THEY ARE MADE OF, where
	 * each would be a grey square.
	 */
	void TakeTheGeneralEffectsAway(UWorld* World, ELevelTick, float)
	{
		static const TSet<FName> General = {TEXT("NS_Impact_Point"), TEXT("NS_Impact_Ground"), TEXT("NS_Proj_Body"), TEXT("NS_Cast_Windup"),
											TEXT("NS_Strike_Arc"), TEXT("NS_Cast_Death")};
		TArray<UNiagaraComponent*> Gone;
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			if (It->GetWorld() == World && It->GetAsset() && General.Contains(It->GetAsset()->GetFName()))
			{
				Gone.Add(*It);
			}
		}
		for (UNiagaraComponent* const One : Gone)
		{
			One->DestroyComponent();
		}
	}

	/** After the engine is up and before the first level loads, so the floor is built from these settings. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		GRun->Scenes = Scenes();
		GRun->Table = WithTheRest();
		GRun->Shown.Emplace(GRun->Table);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBodyShots="), GRun->Folder);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBodyShotsLava="), GRun->Lava);
		// ONLY THE SCENES NAMED, AND IN THAT ORDER, when some are: `-Scenes=five+film`.
		FString Named;
		TArray<FString> Only;
		if (FParse::Value(FCommandLine::Get(), TEXT("-Scenes="), Named) && Named.ParseIntoArray(Only, TEXT("+")) > 0)
		{
			GRun->Scenes.RemoveAll([&Only](const FScene& One) { return !Only.Contains(One.Name); });
			GRun->Scenes.StableSort([&Only](const FScene& A, const FScene& B) { return Only.Find(A.Name) < Only.Find(B.Name); });
		}
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (GRun->Scenes.IsEmpty() || !FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs a scene that exists and -UserDir= naming a folder of its own; tools/body_shots.py"));
			return;
		}
		const TPair<const TCHAR*, const TCHAR*> Settings[] = {{TEXT("Cataclysm.DungeonSeed"), TEXT("547")},
															  {TEXT("Cataclysm.DungeonFloor"), TEXT("1")},
															  {TEXT("Cataclysm.DungeonLayout"), TEXT("0")},
															  // AN ULTIMATE IS NOT A BEGINNER'S.
															  {TEXT("Cataclysm.PlayerLevel"), TEXT("100")}};
		for (const TPair<const TCHAR*, const TCHAR*>& One : Settings)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(One.Key))
			{
				Variable->Set(One.Value, ECVF_SetByConsole);
			}
		}
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmBodyShots"), 0.0f, &Tick);
		if (FParse::Param(FCommandLine::Get(), TEXT("NoGeneralEffects")))
		{
			FWorldDelegates::OnWorldPostActorTick.AddStatic(&TakeTheGeneralEffectsAway);
		}
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBodyShots="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
