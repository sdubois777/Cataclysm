// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Cataclysm.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmGameplayAbility.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmMinionBodyComponent.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmPlayerCharacter.h"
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
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
	};

	enum class EStone : uint8
	{
		/** The floor and the walls as the game has them. */
		AsTheyAre,
		OurStone,
		DarkStone,
	};

	/** A press of the key of the slot `Slot` with the weapon `Weapon` of Death in the hand, `Seconds` into the film, pointed at `At`. */
	struct FCast
	{
		float Seconds = 0.0f;
		const TCHAR* Weapon = nullptr;
		ECataclysmAbilitySlot Slot = ECataclysmAbilitySlot::Ultimate;
		FVector2D At = FVector2D::ZeroVector;
		bool bAtTheEnemy = false;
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
		/** Of what has been raised only the first stays, so that it is seen alone. */
		bool bOneAlone = false;
		/** How long a fight is filmed, and when those in it end. */
		float Seconds = FightSeconds;
		float EndsAt = FightEndsAtSeconds;
		/** Above nought: seen from so near, at the game's angle, with the first of the raised in the middle. The game's own camera stops at 5 m. */
		float NearCm = 0.0f;
	};

	const TCHAR* const War = TEXT("War");
	const TCHAR* const AnySkill = TEXT("War_Any_Skill");

	TArray<FScene> Scenes()
	{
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
				{.Name = TEXT("servants_wait"), .Stands = Servants, .CameraCm = 500.0f, .Stone = EStone::DarkStone},
				{.Name = TEXT("servants"), .Stands = Servants, .bFilm = true, .bFight = true, .Stone = EStone::DarkStone, .Casts = Raises},
				{.Name = TEXT("servants_5m"), .Stands = Servants, .CameraCm = 500.0f, .bFilm = true, .bFight = true, .Stone = EStone::DarkStone, .Casts = Raises},
				// THE MAGE ALONE: he throws from 9 m, so an enemy 12.8 m away makes him walk first.
				{.Name = TEXT("mage"), .Stands = {{EMade::Minion, nullptr, TEXT("SkeletalMage"), FVector2D(130, -500)}}, .bFilm = true, .bFight = true,
				 .Stone = EStone::DarkStone, .Casts = {{0.5f, TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, FVector2D(130, -500)}},
				 .EnemyAt = FVector2D(130, 780), .bOneAlone = true},
				// AND WITHIN HIS REACH, so that he throws as soon as he has risen.
				{.Name = TEXT("mage_3m"), .Stands = {{EMade::Minion, nullptr, TEXT("SkeletalMage"), FVector2D(130, -430)}}, .bFilm = true, .bFight = true,
				 .Stone = EStone::DarkStone, .Casts = {{0.5f, TEXT("Staff"), ECataclysmAbilitySlot::Ultimate, FVector2D(130, -430)}},
				 .EnemyAt = FVector2D(130, 380), .bOneAlone = true, .Seconds = 6.0f, .EndsAt = 5.0f, .NearCm = 300.0f},
				// THE OTHER THREE: each strikes at least once and takes a few steps.
				{.Name = TEXT("three"), .Stands = {Servants[0], Servants[1], Servants[2]}, .bFilm = true, .bFight = true, .Stone = EStone::DarkStone,
				 .Casts = {Raises[0], Raises[1], Raises[2]}, .Seconds = 10.0f, .EndsAt = 9.0f},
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
		TWeakObjectPtr<ACataclysmEnemyCharacter> Enemy;
		/** The eye of a scene seen from nearer than the game's camera comes, and whether it has found the one it looks at. */
		TWeakObjectPtr<ACameraActor> NearEye;
		bool bNearEyeHasFound = false;
		TWeakObjectPtr<ACataclysmDungeonFloor> Floor;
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

	/** No creature but those of the scene, and no interface. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (Run.Enemy.Get() != *Enemy)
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
				Run.World = World;
				Run.Player = Player;
				Run.Floor = GameMode->CurrentFloor;
				Run.OwnLooks[0] = Run.Floor->Ground->GetMaterial(0);
				Run.OwnLooks[1] = Run.Floor->Walls->GetMaterial(0);
				Run.Middle = OpenGround(*GameMode->CurrentFloor);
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

	void ClearTheStage(FRun& Run)
	{
		for (const TWeakObjectPtr<AActor>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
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
		Player.TeleportTo(Run.Middle + FVector(0, 0, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator(0.0, -150.0, 0.0), /*bIsATest=*/false, /*bNoCheck=*/true);
		Player.AddCameraZoom((Player.GetTargetCameraDistance() - Scene.CameraCm) / 100.0f);
		PaintThePlayer(Player, Scene.Stone == EStone::DarkStone);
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
		Slots->SetDamageType(TEXT("Death"));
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
		const AActor* const Seen = Run.Staged.IsEmpty() ? nullptr : Run.Staged[0].Get();
		Run.bNearEyeHasFound = Seen != nullptr;
		const FVector At = (Seen ? FVector(Seen->GetActorLocation().X, Seen->GetActorLocation().Y, Run.Middle.Z)
								 : Run.Middle + FVector(Scene.Stands[0].At, 0.0)) + FVector(0.0, 0.0, 100.0);
		const FRotator Looks(-60.0, 0.0, 0.0);
		Run.NearEye->SetActorLocationAndRotation(At - Looks.Vector() * Scene.NearCm, Looks);
	}

	/** One frame of the film. Answers false when it is over. */
	bool FilmOneFrame(FRun& Run, const FScene& Scene, int32 Since)
	{
		if (Since == 0)
		{
			// STAGED ANEW with every file at hand, so that their opening is filmed too.
			Stage(Run, Scene);
			if (!Scene.Casts.IsEmpty())
			{
				ClearTheStage(Run);
			}
			if (Scene.bFight)
			{
				PutTheEnemy(Run, FVector(Scene.EnemyAt, 100.0));
			}
		}
		const auto IsNow = [Since](float Seconds) { return Since == FMath::RoundToInt(Seconds * FramesPerSecond); };
		for (const FCast& One : Scene.Casts)
		{
			if (IsNow(One.Seconds) || IsNow(One.Seconds + KeyHeldSeconds))
			{
				PressTheKey(Run, One, /*bDown=*/IsNow(One.Seconds));
			}
		}
		if (!Scene.Casts.IsEmpty())
		{
			// WHATEVER HAS RISEN BY NOW.
			Run.Staged.Reset();
			for (TActorIterator<ACataclysmMinion> Risen(Run.World.Get()); Risen; ++Risen)
			{
				if (Scene.bOneAlone && !Run.Staged.IsEmpty())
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
		if (Scene.bFight && Since % FMath::RoundToInt(0.2f * FramesPerSecond) == 0)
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
				if (IsNow(Scene.EndsAt))
				{
					Minion->HandleDeath();
				}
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
		return Since < FMath::RoundToInt((Scene.bFight ? Scene.Seconds : FilmSeconds) * FramesPerSecond);
	}

	/** One frame of the cost. Answers false when it is over, and logs it then. */
	bool MeasureOneFrame(FRun& Run, const FScene& Scene, int32 Since)
	{
		const int32 Turn = Since / CostFrames;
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
				UE_LOG(LogCataclysm, Display, TEXT("BODY SHOTS: %s, %d minions in a fight with %s: graphics %.1f us, game thread %.1f us, over %d frames"),
					   *Scene.Name, CostMinions, On ? TEXT("their bodies") : TEXT("the plain cone"), 1000.0 * Run.GpuMs[On] / Frames,
					   1000.0 * Run.GameMs[On] / Frames, Run.Counted[On]);
				Run.GpuMs[On] = Run.GameMs[On] = 0.0;
				Run.Counted[On] = 0;
			}
			ShowUnit(false);
			Run.Shown.Emplace(Run.Table);
			return false;
		}
		ShowUnit(true);
		const int32 On = Turn % 2;
		if (Since % CostFrames == 0)
		{
			ClearTheStage(Run);
			Run.Shown.Emplace(On ? TConstArrayView<FCataclysmMinionBody>(Run.Table) : TConstArrayView<FCataclysmMinionBody>());
			if (!Run.Enemy.IsValid())
			{
				PutTheEnemy(Run, FVector(350.0, 0.0, 100.0));
			}
			for (int32 Index = 0; Index < CostMinions; ++Index)
			{
				const FStand& Each = Scene.Stands[Index % Scene.Stands.Num()];
				Run.Staged.Add(Make(Run, {Each.Made, Each.Skill, Each.Name,
										  FVector2D(-150.0 - 170.0 * (Index / 5), 170.0 * (Index % 5 - 2))}));
			}
		}
		else if (Since % CostFrames >= CostFramesLeftOut)
		{
			// THE FIGURES OF `stat unit`, which the engine keeps only while that is shown.
			if (const FStatUnitData* Times = GEngine->GameViewport ? GEngine->GameViewport->GetStatUnitData() : nullptr)
			{
				Run.GpuMs[On] += Times->RawGPUFrameTime[0];
				Run.GameMs[On] += Times->RawGameThreadTime;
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
			LayTheStone(Run, Scene);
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

	/** After the engine is up and before the first level loads, so the floor is built from these settings. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		GRun->Scenes = Scenes();
		GRun->Table = WithTheRest();
		GRun->Shown.Emplace(GRun->Table);
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmBodyShots="), GRun->Folder);
		// ONLY THE SCENES NAMED, when some are: `-Scenes=five+film`.
		FString Named;
		TArray<FString> Only;
		if (FParse::Value(FCommandLine::Get(), TEXT("-Scenes="), Named) && Named.ParseIntoArray(Only, TEXT("+")) > 0)
		{
			GRun->Scenes.RemoveAll([&Only](const FScene& One) { return !Only.Contains(One.Name); });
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
