// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmSkillFilm.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMovement.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmHurtingFloor.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Cataclysm.h"
#include "Character/CataclysmAbyssalWardenBossCharacter.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Containers/Ticker.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "DrawDebugHelpers.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "UnrealClient.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NiagaraComponent.h"
#include "NiagaraEffectType.h"
#include "NiagaraSystem.h"
#include "Player/CataclysmPlayerController.h"
#include "Player/CataclysmPlayerState.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

#include <initializer_list>

#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

/**
 * `-CataclysmSkillFilm=<folder>`: DEVELOPMENT ONLY. Plays a weapon's skills on a dungeon floor by pressing their
 * keys, saves a picture of every second frame, and quits. `tools/skill_film.py` starts it and joins the pictures into films.
 * Written 2026-12-22, because the owner judges these effects in movement.
 *
 * THE WEAPON is `-CataclysmSkillFilmWeapon=`, the Dagger without it, and its damage type `-CataclysmSkillFilmType=`, Demonic without it.
 * Demonic's scenes stand here; another type's stand in a file of its own, which gives them to `FTakesOf`.
 *
 * EACH SKILL FOUR TIMES: `before`, drawn and moved as every skill is; `after`, with its own effects and movements; `warned`, with
 * those over an enemy's warning on the ground; and `close`, as `after` with the camera as near as the wheel brings it.
 * `-CataclysmSkillFilmModes=after,close` films only those, and `-CataclysmSkillFilmTakes=walking` only that take
 * (`walking@1.5` its first 1.5 seconds; `walking@0.2-1-2-3` pictures of 0.2 to 1 and of 2 to 3 seconds alone). Everything is played once unseen first, so that its shaders are
 * compiled. The last take is no skill: the player strikes while walking sideways and backward.
 *
 * THE CLOCK GOES A SIXTIETH OF A SECOND A FRAME, however long a picture takes to save, so the films run at the game's speed.
 * `close` GOES A NINETIETH and saves every frame, so that its film runs at a third of it.
 *
 * IT STANDS ON THE GAME'S OWN FLOOR. `-CataclysmSkillFilmFloor=` and `-CataclysmSkillFilmWalls=` name materials laid on it for the film alone,
 * as the older films were taken. `-CataclysmSkillFilmSun=yaw,pitch,intensity,red,green,blue`
 * and `-CataclysmSkillFilmSky=intensity,red,green,blue` give the level's two lights other numbers (`tools/dungeon_light.py`), also for the film alone.
 * The enemies stand still and do not die unless a scene says so, and the interface is taken away. The rest is the game: its floor, its light, its
 * camera and its own use of each skill. It has no automated test: it is a camera, and its films are its check.
 */
namespace CataclysmSkillFilm
{
	constexpr int32 FramesPerSecond = 60;
	/** Two frames of the game for one of the film: 30 a second. */
	constexpr int32 FramesPerPicture = 2;
	/** Near: three times as many pictures of a second as the film shows in one. */
	constexpr int32 NearFramesPerSecond = 90;
	/** Between two takes, so that the last one's burning ground has gone and its skill is ready again. */
	constexpr float RestSeconds = 13.0f;
	/** What a creature the film made is given as its attack damage, where it strikes the player (`Stage`). */
	constexpr float StagedAttackDamage = 100.0f;
	constexpr double MostSecondsToAFloor = 900.0;

	enum class EMode : uint8
	{
		Before,
		After,
		Warned,
		Close,
		Count
	};
	const TCHAR* const ModeNames[] = {TEXT("before"), TEXT("after"), TEXT("warned"), TEXT("close")};

	/** Every damage type's scenes. */
	TArray<TPair<FString, FMakeTakes>>& TakesByType()
	{
		static TArray<TPair<FString, FMakeTakes>> All;
		return All;
	}

	FTakesOf::FTakesOf(const TCHAR* DamageType, FMakeTakes Make)
	{
		TakesByType().Emplace(DamageType, Make);
	}

	void AddAtThreeSizes(TArray<FTake>& All, const TCHAR* What, FTake Take, std::initializer_list<FStand> Enemies,
						 std::initializer_list<FAct> Acts)
	{
		static TArray<TUniquePtr<FString>> Names;
		for (const int32 Gems : {0, 1, 2})
		{
			Names.Add(MakeUnique<FString>(FString::Printf(TEXT("area_%s_%d"), What, 100 + 50 * Gems)));
			FTake One = Take;
			One.Name = **Names.Last();
			One.AreaGems = Gems;
			One.Enemies = Enemies;
			One.Acts = Acts;
			All.Add(MoveTemp(One));
		}
	}

	/**
	 * A SCENE ASKED FOR ON ANOTHER BODY OR OUT OF A RUN, made from the scene it names when the scene book has none of that name:
	 * `basic_on_a_hound`, `basic_on_an_imp`, `basic_on_a_floor_boss` and `basic_on_a_hound_that_dies` (of the first blow) are `basic` with one such
	 * enemy where its first one stands, and
	 * `spinning_axe_running` is `spinning_axe` out of a run in a curve. So a look that lies on a body can be filmed on a low, a small and a large one
	 * with every weapon (2026-12-30: the flash of a hit hung a metre above a hound).
	 */
	void AddTheTwinAskedFor(TArray<FTake>& All, const FString& Asked)
	{
		static TArray<TUniquePtr<FString>> Names;
		const auto Named = [&All](const FString& Name) { return All.FindByPredicate([&Name](const FTake& Take) { return Name == Take.Name; }); };
		if (Named(Asked))
		{
			return;
		}
		UClass* (*const Hound)() = []() -> UClass* { return ACataclysmHellhoundCharacter::StaticClass(); };
		const struct
		{
			const TCHAR* Ending;
			UClass* (*Kind)();
			bool bFloorBoss;
			/** What it can lose before it dies, or nought for one that does not. */
			float Health;
		} Bodies[] = {{TEXT("_on_a_hound"), Hound, false, 0.0f},
					  {TEXT("_on_an_imp"), nullptr, false, 0.0f},
					  {TEXT("_on_a_floor_boss"), Hound, true, 0.0f},
					  {TEXT("_on_a_hound_that_dies"), Hound, false, 1.0f}};
		for (const auto& Body : Bodies)
		{
			const FTake* const Of = Asked.EndsWith(Body.Ending) ? Named(Asked.LeftChop(FCString::Strlen(Body.Ending))) : nullptr;
			if (!Of || Of->Enemies.IsEmpty())
			{
				continue;
			}
			FTake Twin = *Of;
			Names.Add(MakeUnique<FString>(Asked));
			Twin.Name = **Names.Last();
			Twin.Enemies.SetNum(1);
			Twin.Enemies[0].Kind = Body.Kind;
			Twin.Enemies[0].bFloorBoss = Body.bFloorBoss;
			Twin.Enemies[0].Health = Body.Health;
			All.Add(MoveTemp(Twin));
			return;
		}
		const TCHAR* const Running = TEXT("_running");
		if (const FTake* const Of = Asked.EndsWith(Running) ? Named(Asked.LeftChop(FCString::Strlen(Running))) : nullptr)
		{
			// ROUND THE MIDDLE OF THE SCENE, a point 50 degrees ahead on the circle each time, as the War Greatsword's scenes run.
			constexpr float RunsFrom = 0.1f, StepSeconds = 0.1f, StepDegrees = 9.0f, RoundCm = 330.0f;
			FTake Twin = *Of;
			Names.Add(MakeUnique<FString>(Asked));
			Twin.Name = **Names.Last();
			Twin.PlayerAt = FVector2D(0.0, -RoundCm);
			for (int32 Step = 0; RunsFrom + StepSeconds * Step < Twin.Seconds - 0.3f; ++Step)
			{
				const float Ahead = FMath::DegreesToRadians(-90.0f + 50.0f + StepDegrees * Step);
				Twin.Acts.Add(FAct{RunsFrom + StepSeconds * Step, ECataclysmAbilitySlot::None, FVector2D(FMath::Cos(Ahead), FMath::Sin(Ahead)) * RoundCm, StepSeconds});
			}
			All.Add(MoveTemp(Twin));
		}
	}

	/** RIGHT IN THE PICTURE IS +Y. The scenes of one Demonic weapon, or none for a weapon without scenes. */
	TArray<FTake> DemonicTakes(const FString& Weapon)
	{
		using ESlot = ECataclysmAbilitySlot;
		using FAt = FVector2D;
		TArray<FTake> All;
		const auto Add = [&All](FTake Take, std::initializer_list<FStand> Enemies, std::initializer_list<FAct> Acts,
								const TCHAR* Wears = nullptr)
		{
			Take.Enemies = Enemies;
			Take.Acts = Acts;
			Take.Wears = Wears;
			All.Add(MoveTemp(Take));
		};
		/** To the take that was added last. */
		const auto Happens = [&All](std::initializer_list<FHappens> What) { All.Last().Happens = What; };
		// A STRIKE THAT IS WIDENED, OR MADE AT ANOTHER PLACE, by a passive node or a drawback; the Heavy to half a circle by an enchantment.
		const auto Holding = [&All](FTake Take, const TCHAR* Node, const TCHAR* Drawback, std::initializer_list<FStand> Enemies,
									std::initializer_list<FAct> Acts)
		{
			Take.Enemies = Enemies;
			Take.Acts = Acts;
			Take.Holds = Node;
			Take.Suffers = Drawback;
			All.Add(MoveTemp(Take));
		};
		const std::initializer_list<FStand> AllRound = {FStand{FAt(0.0, 170.0), -90.0f}, FStand{FAt(170.0, 0.0), 180.0f},
														FStand{FAt(0.0, -170.0), 90.0f}, FStand{FAt(-170.0, 0.0), 0.0f}};
		const TCHAR* const EverySwing = TEXT("Ravager_keystone_spine_002");
		Add({TEXT("wide_heavy"), 2.4f, FAt(0.0, 0.0), FAt(0.0, 170.0)}, AllRound, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 170.0)}},
			TEXT("Positive_Your_heavy_attack_hits_all_enemies_in_a_180_degr"));
		Holding({TEXT("round_heavy"), 2.4f, FAt(0.0, 0.0), FAt(0.0, 170.0)}, EverySwing, nullptr, AllRound,
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 170.0)}});
		Holding({TEXT("round_basic"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 170.0)}, EverySwing, nullptr, AllRound,
				{FAct{PressSeconds, ESlot::BasicAttack, FAt(0.0, 170.0)}, FAct{1.0f, ESlot::BasicAttack, FAt(0.0, 170.0)},
				 FAct{1.7f, ESlot::BasicAttack, FAt(0.0, 170.0)}});
		// ANY WEAPON'S FIVE SKILLS WITH TWELVE ENEMIES ROUND THE USER, to time them; and its Heavy set down as a trap.
		const std::initializer_list<FStand> Twelve = {
			FStand{FAt(0.0, 190.0), -90.0f}, FStand{FAt(150.0, 150.0), -90.0f}, FStand{FAt(200.0, 0.0), 180.0f}, FStand{FAt(150.0, -150.0), 90.0f},
			FStand{FAt(0.0, -200.0), 90.0f}, FStand{FAt(-150.0, -150.0), 90.0f}, FStand{FAt(-200.0, 0.0), 0.0f}, FStand{FAt(-150.0, 150.0), 0.0f},
			FStand{FAt(0.0, 330.0), -90.0f}, FStand{FAt(330.0, 0.0), 180.0f}, FStand{FAt(0.0, -330.0), 90.0f}, FStand{FAt(-330.0, 0.0), 0.0f}};
		for (const TPair<const TCHAR*, ESlot>& Skill : {TPair<const TCHAR*, ESlot>{TEXT("crowd_heavy"), ESlot::Heavy},
														TPair<const TCHAR*, ESlot>{TEXT("crowd_movement"), ESlot::Movement},
														TPair<const TCHAR*, ESlot>{TEXT("crowd_special"), ESlot::Special},
														TPair<const TCHAR*, ESlot>{TEXT("crowd_support"), ESlot::Support},
														TPair<const TCHAR*, ESlot>{TEXT("crowd_ultimate"), ESlot::Ultimate}})
		{
			Add({Skill.Key, 3.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, Twelve, {FAct{PressSeconds, Skill.Value, FAt(0.0, 190.0)}});
		}
		Add({TEXT("any_trap"), 4.2f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, {FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-60.0, 330.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable"));
		// ONE ENEMY AND THE SKILL'S REACH AS A RING, at three sizes.
		const auto Sized = [&All](const TCHAR* What, float Seconds, ESlot Slot, FAt From, FAt Ring, FAt Aim)
		{
			FTake Take;
			Take.Seconds = Seconds;
			Take.PlayerAt = From;
			Take.RingOf = Slot;
			Take.RingAt = Ring;
			AddAtThreeSizes(All, What, Take, {FStand{Ring + FAt(0.0, 190.0), -90.0f}}, {FAct{PressSeconds, Slot, Aim}});
		};
		if (Weapon == TEXT("Greatsword"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> InFront = {FStand{FAt(0.0, 230.0), -90.0f}, FStand{FAt(200.0, 180.0), 180.0f}, FStand{FAt(-190.0, 160.0), 0.0f}};
			// STANDS FOUR SECONDS, WALKS, STANDS AGAIN, and is over.
			Add({TEXT("unbroken"), 12.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront,
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 230.0)}, FAct{5.0f, ESlot::None, FAt(0.0, -4000.0), 1.5f}});
			Add({TEXT("backswing"), 4.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 230.0), 0.0f, 2.3f}});
			Add({TEXT("whole_weight"), 6.4f, FAt(0.0, 0.0), FAt(0.0, 300.0)},
				{FStand{FAt(0.0, 300.0), -90.0f}, FStand{FAt(420.0, 380.0), 180.0f}, FStand{FAt(-420.0, 380.0), 0.0f}, FStand{FAt(0.0, 750.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}});
			Happens({{1.0f, EHappens::StrikesThePlayer, 0, 0.05f}, {1.7f, EHappens::StrikesThePlayer, 0, 0.05f}, {2.4f, EHappens::StrikesThePlayer, 0, 0.05f}});
			Add({TEXT("inexorable"), 3.6f, FAt(0.0, -700.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, -150.0), -90.0f}, FStand{FAt(120.0, 250.0), -90.0f}, FStand{FAt(-90.0, 500.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 700.0)}});
			Add({TEXT("buried_fire"), 11.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront,
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 230.0)}, FAct{2.0f, ESlot::None, FAt(0.0, -4000.0), 0.7f}, FAct{8.6f, ESlot::Special, FAt(0.0, 230.0)}});
			Add({TEXT("basic"), 3.6f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 60.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.3f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_leap"), 3.4f, FAt(0.0, -500.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 420.0), -90.0f}}, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 200.0)}},
				TEXT("Positive_Unbroken_leaps_you_to_a_point_within_8_meters_an"));
			Add({TEXT("worn_cut_back"), 4.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 230.0), 0.0f, 2.3f}},
				TEXT("Positive_While_you_hold_Backswing_each_enemy_that_strike"));
			Happens({{1.0f, EHappens::StrikesThePlayer, 1, 0.02f}, {1.7f, EHappens::StrikesThePlayer, 2, 0.02f}});
			Add({TEXT("worn_whole_circle"), 5.6f, FAt(0.0, 0.0), FAt(0.0, 300.0)}, AllRound, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}},
				TEXT("Positive_The_Whole_Weight_strikes_a_full_circle"));
			// FROM THE EDGE OF THE OPEN FLOOR and no farther: from 1400 cm the player stood outside the room and fell (the film of 2026-12-24).
			Add({TEXT("worn_far"), 3.6f, FAt(0.0, -800.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, -100.0), -90.0f}, FStand{FAt(80.0, 600.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 2000.0)}}, TEXT("Positive_Inexorable_charges_28_meters_instead_of_14_in_th"));
			Add({TEXT("worn_called_back"), 8.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront,
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 230.0)}, FAct{2.0f, ESlot::None, FAt(0.0, -4000.0), 1.0f}, FAct{6.2f, ESlot::Special, FAt(0.0, 230.0)}},
				TEXT("Positive_Pulling_Buried_Fire_free_throws_the_greatsword_b"));
			// AND EACH OUT OF A RUN IN A CURVE, 2026-12-30: a skill is looked at standing and running in a curve. What it lays on the floor or hangs on the
			// body may not turn with the player, and its movement has to begin and end in a run. The player runs a circle of 330 cm round the middle for
			// as long as `Runs` says, and stands where they are between two runs.
			struct FRuns
			{
				float From;
				float To;
			};
			const auto Running = [&All, &Add](FTake Take, std::initializer_list<FStand> Enemies, std::initializer_list<FAct> Presses, std::initializer_list<FRuns> Runs)
			{
				Take.PlayerAt = FAt(0.0, -330.0);
				Add(MoveTemp(Take), Enemies, Presses);
				int32 Step = 0;
				for (const FRuns& Run : Runs)
				{
					for (float At = Run.From; At < Run.To; At += 0.1f, ++Step)
					{
						// A POINT 50 DEGREES AHEAD ON THE CIRCLE, as `running_fire` has it.
						const float Ahead = FMath::DegreesToRadians(-90.0f + 50.0f + 9.0f * Step);
						All.Last().Acts.Add(FAct{At, ESlot::None, FAt(FMath::Cos(Ahead), FMath::Sin(Ahead)) * 330.0, 0.1f});
					}
				}
			};
			const std::initializer_list<FStand> OnTheCircle = {FStand{FAt(330.0, 110.0), 180.0f}, FStand{FAt(0.0, 420.0), -90.0f}, FStand{FAt(-400.0, 0.0), 0.0f},
															   FStand{FAt(60.0, -150.0), -90.0f}};
			Running({TEXT("basic_running"), 5.2f}, OnTheCircle, {FAct{1.0f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack}, FAct{3.8f, ESlot::BasicAttack}},
					{{0.1f, 1.0f}, {1.8f, 2.4f}, {3.2f, 3.8f}, {4.6f, 5.0f}});
			// STANDS FOUR SECONDS OUT OF THE RUN, then runs the curve while the stone breaks off.
			Running({TEXT("unbroken_running"), 10.4f}, OnTheCircle, {FAct{1.1f, ESlot::Support, FAt(0.0, 0.0)}}, {{0.1f, 1.0f}, {5.4f, 10.0f}});
			Running({TEXT("backswing_running"), 6.2f}, OnTheCircle, {FAct{1.1f, ESlot::Heavy, FAt(330.0, 110.0), 0.0f, 2.3f}}, {{0.1f, 1.0f}, {4.6f, 6.0f}});
			Running({TEXT("whole_weight_running"), 7.6f}, OnTheCircle, {FAct{1.1f, ESlot::Ultimate, FAt(0.0, 420.0)}}, {{0.1f, 1.0f}, {6.2f, 7.4f}});
			Happens({{1.8f, EHappens::StrikesThePlayer, 3, 0.05f}, {2.5f, EHappens::StrikesThePlayer, 3, 0.05f}, {3.2f, EHappens::StrikesThePlayer, 3, 0.05f}});
			// THE CHARGE GOES UP THE HALL, where there is floor for it wherever on the circle it begins.
			Running({TEXT("inexorable_running"), 4.6f}, {FStand{FAt(60.0, 500.0), -90.0f}, FStand{FAt(-80.0, 800.0), -90.0f}}, {FAct{1.1f, ESlot::Movement, FAt(0.0, 1500.0)}},
					{{0.1f, 1.0f}});
			// DRIVEN IN OUT OF THE RUN, then the curve round it while it grows hotter, and torn out from where the player then is.
			Running({TEXT("buried_fire_running"), 10.6f}, OnTheCircle, {FAct{1.1f, ESlot::Special, FAt(0.0, 0.0)}, FAct{8.2f, ESlot::Special, FAt(0.0, 0.0)}},
					{{0.1f, 1.0f}, {2.6f, 8.0f}, {9.4f, 10.4f}});
			return All;
		}
		if (Weapon == TEXT("Spear"))
		{
			const std::initializer_list<FStand> InALine = {FStand{FAt(0.0, 100.0), -90.0f}, FStand{FAt(40.0, 330.0), -90.0f}, FStand{FAt(-30.0, 560.0), -90.0f}};
			Add({TEXT("impale"), 5.6f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 100.0), -90.0f}}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
			Add({TEXT("nail_down"), 5.0f, FAt(0.0, -700.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 0.0), -90.0f}, FStand{FAt(300.0, 200.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 400.0)}});
			Add({TEXT("skewer"), 6.4f, FAt(0.0, -500.0), FAt(0.0, 200.0)}, InALine, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 560.0)}});
			// ONE IS NAILED FIRST, and the spearheads come down on that one.
			Add({TEXT("held_fast"), 7.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 100.0), -90.0f}, FStand{FAt(260.0, 200.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{1.9f, ESlot::Support, FAt(0.0, 100.0)}});
			Add({TEXT("thicket"), 14.5f, FAt(0.0, 0.0), FAt(0.0, 400.0)},
				{FStand{FAt(0.0, 300.0), -90.0f}, FStand{FAt(500.0, 100.0), 180.0f}, FStand{FAt(-420.0, -300.0), 0.0f}, FStand{FAt(200.0, -700.0), 90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 300.0)}});
			Add({TEXT("basic"), 3.2f, FAt(0.0, -160.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 60.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.1f, ESlot::BasicAttack}, FAct{2.0f, ESlot::BasicAttack}});
			Add({TEXT("worn_madness"), 5.6f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 100.0), -90.0f}, FStand{FAt(150.0, 130.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{2.4f, ESlot::Heavy, FAt(0.0, 100.0)}},
				TEXT("Positive_Impale_has_a_25_40_chance_to_lay_Madness_on_it"));
			Add({TEXT("worn_torn_out"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 100.0), -90.0f}, FStand{FAt(180.0, 220.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{2.4f, ESlot::Heavy, FAt(0.0, 100.0)}},
				TEXT("Positive_Impaling_an_enemy_that_is_already_pinned_tears_t"));
			Add({TEXT("worn_vault"), 5.0f, FAt(0.0, -600.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 200.0), -90.0f}, FStand{FAt(120.0, 230.0), 180.0f}, FStand{FAt(-110.0, 250.0), 0.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}}, TEXT("Positive_Nail_Down_becomes_a_vault_you_leap_onto_the_nea"));
			Add({TEXT("worn_patch"), 6.4f, FAt(0.0, -500.0), FAt(0.0, 200.0)}, InALine, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 560.0)}},
				TEXT("Positive_Skewer_leaves_a_patch_of_fire_3_meters_across_fo"));
			Add({TEXT("worn_longer_tail"), 3.4f, FAt(0.0, -500.0), FAt(0.0, 200.0)}, InALine, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 560.0)}},
				TEXT("Positive_Skewer_deals_15_25_more_damage_to_each_enemy_f"));
			Add({TEXT("worn_ring"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, AllRound, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 170.0)}},
				TEXT("Positive_Using_Held_Fast_strikes_every_enemy_within_5_met"));
			Add({TEXT("worn_wall"), 6.0f, FAt(0.0, -900.0), FAt(0.0, 200.0)}, InALine, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 600.0)}},
				TEXT("Positive_Thicket_rises_as_a_30_meter_long_4_meter_wide_w"));
			return All;
		}
		if (Weapon == TEXT("Sword"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> InFront = {FStand{FAt(0.0, 200.0), -90.0f}, FStand{FAt(170.0, 160.0), 180.0f}, FStand{FAt(-160.0, 150.0), 0.0f}};
			// SIX AROUND, four of them burning.
			const std::initializer_list<FStand> Around = {FStand{FAt(0.0, 330.0), -90.0f}, FStand{FAt(420.0, 200.0), 180.0f}, FStand{FAt(-400.0, 220.0), 0.0f},
														  FStand{FAt(300.0, -260.0), 90.0f}, FStand{FAt(-280.0, -240.0), 90.0f}, FStand{FAt(0.0, 640.0), -90.0f}};
			const std::initializer_list<FHappens> Four = {{0.1f, EHappens::Burns, 0}, {0.1f, EHappens::Burns, 1}, {0.1f, EHappens::Burns, 2}, {0.1f, EHappens::Burns, 5}};
			// THE SWINGS LIGHT AND CUT, and a fire that Quench takes leaps on.
			Add({TEXT("ashen_edge"), 6.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront,
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 200.0)}, FAct{1.8f, ESlot::BasicAttack}, FAct{2.6f, ESlot::BasicAttack}, FAct{3.6f, ESlot::Heavy, FAt(0.0, 200.0)}});
			Happens({{3.4f, EHappens::Burns, 0}});
			Add({TEXT("quench"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 200.0)}});
			Happens({{0.1f, EHappens::Burns, 0}, {0.1f, EHappens::Burns, 1}});
			Add({TEXT("extinction"), 3.2f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, Around, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 330.0)}});
			Happens(Four);
			Add({TEXT("flashpoint"), 3.0f, FAt(0.0, -700.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 200.0), -90.0f}, FStand{FAt(180.0, 280.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}});
			Happens({{0.1f, EHappens::Burns, 0}});
			Add({TEXT("touch_off"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, Around, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 330.0)}});
			Happens(Four);
			Add({TEXT("basic"), 2.8f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 40.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_third_hit"), 6.6f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 170.0), -90.0f}, FStand{FAt(260.0, 260.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 170.0)}, FAct{1.9f, ESlot::BasicAttack}, FAct{2.7f, ESlot::BasicAttack}, FAct{3.5f, ESlot::BasicAttack},
				 FAct{4.3f, ESlot::BasicAttack}},
				TEXT("Positive_While_Ashen_Edge_lasts_every_third_hit_you_land"));
			Happens({{1.7f, EHappens::Burns, 0}, {3.3f, EHappens::Burns, 0}});
			Add({TEXT("worn_full_circle"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 170.0)}, AllRound, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 170.0)}},
				TEXT("Positive_Quench_cuts_a_full_circle_around_you_but_deals"));
			Happens({{0.1f, EHappens::Burns, 0}, {0.1f, EHappens::Burns, 2}});
			Add({TEXT("worn_into_one"), 3.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, Around, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 330.0)}},
				TEXT("Positive_Extinction_puts_every_fire_out_into_one_enemy_t"));
			Happens(Four);
			Add({TEXT("worn_given_back"), 3.4f, FAt(0.0, -700.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 200.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}}, TEXT("Positive_Killing_an_enemy_with_Flashpoint_s_burst_resets"));
			Happens({{0.1f, EHappens::Burns, 0}, {0.2f, EHappens::HasLeft, 0, 0.02f}});
			Add({TEXT("worn_cones"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 300.0)}, Around, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 330.0)}},
				TEXT("Positive_Touch_Off_s_bursts_are_thrown_away_from_you_eac"));
			Happens(Four);
			return All;
		}
		if (Weapon == TEXT("Staff"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> Three = {FStand{FAt(0.0, 400.0), -90.0f}, FStand{FAt(330.0, 520.0), 180.0f}, FStand{FAt(-300.0, 560.0), 0.0f}};
			// AN IMP IS CALLED FIRST wherever a creature of the user's has a part in it.
			const FAct CallsAnImp{PressSeconds, ESlot::Special, FAt(200.0, 60.0)};
			Add({TEXT("quarry"), 7.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, Three, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 400.0)}, FAct{3.6f, ESlot::Heavy, FAt(0.0, 400.0)}});
			Happens({{3.2f, EHappens::Weakened, 0}});
			Add({TEXT("compel"), 5.6f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, Three, {CallsAnImp, FAct{2.6f, ESlot::Heavy, FAt(0.0, 400.0)}});
			Add({TEXT("subjugate"), 8.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, Three, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 400.0)}});
			Happens({{0.1f, EHappens::HasLeft, 0, 0.55f}});
			Add({TEXT("vesselstep"), 8.0f, FAt(0.0, -400.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 420.0), -90.0f}, FStand{FAt(180.0, -300.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(200.0, 200.0)}, FAct{3.4f, ESlot::Movement, FAt(0.0, 330.0)}});
			Add({TEXT("summon_imp"), 4.4f, FAt(0.0, -100.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 600.0), -90.0f}}, {FAct{PressSeconds, ESlot::Special, FAt(100.0, 200.0)}});
			// THE LAST ONE STRIKES NOBODY.
			Add({TEXT("basic"), 6.0f, FAt(0.0, -300.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 260.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}, FAct{3.4f, ESlot::BasicAttack, FAt(-600.0, -300.0)}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_called"), 6.0f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 600.0), -90.0f}}, {CallsAnImp, FAct{2.6f, ESlot::Support, FAt(0.0, 600.0)}},
				TEXT("Positive_Marking_a_quarry_brings_every_creature_you_comma"));
			Add({TEXT("worn_through"), 5.6f, FAt(-300.0, -300.0), FAt(0.0, 200.0)}, Three, {CallsAnImp, FAct{2.6f, ESlot::Heavy, FAt(0.0, 400.0)}},
				TEXT("Positive_Compel_can_be_cast_through_a_creature_you_comman"));
			Add({TEXT("worn_arcs_on"), 3.6f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, Three, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 400.0)}},
				TEXT("Positive_Compel_s_lance_arcs_on_to_2_3_more_enemies_withi"));
			Add({TEXT("worn_dark_chains"), 13.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, Three, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 400.0)}},
				TEXT("Positive_For_8_seconds_after_Subjugate_takes_it_a_thrall"));
			Happens({{0.1f, EHappens::HasLeft, 0, 0.55f}});
			Add({TEXT("worn_follows"), 8.0f, FAt(0.0, -400.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 420.0), -90.0f}, FStand{FAt(180.0, -300.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(200.0, 200.0)}, FAct{3.4f, ESlot::Movement, FAt(0.0, 330.0)}},
				TEXT("Positive_Vesselstep_s_burning_ground_follows_the_creature"));
			Add({TEXT("worn_thrown"), 5.0f, FAt(0.0, -400.0), FAt(0.0, 200.0)}, Three, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 420.0)}},
				TEXT("Positive_Summon_Imp_is_thrown_the_imp_lands_at_the_aimed"));
			return All;
		}
		if (Weapon == TEXT("Wand"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> Four = {FStand{FAt(0.0, 300.0), -90.0f}, FStand{FAt(230.0, 460.0), 180.0f}, FStand{FAt(-220.0, 430.0), 0.0f},
														FStand{FAt(60.0, 640.0), -90.0f}};
			const std::initializer_list<FStand> Around = {FStand{FAt(0.0, 330.0), -90.0f}, FStand{FAt(420.0, 200.0), 180.0f}, FStand{FAt(-400.0, 220.0), 0.0f},
														  FStand{FAt(300.0, -260.0), 90.0f}, FStand{FAt(-280.0, -240.0), 90.0f}, FStand{FAt(0.0, 640.0), -90.0f}};
			const std::initializer_list<FStand> InTheRing = {FStand{FAt(0.0, 280.0), -90.0f}, FStand{FAt(260.0, 120.0), 180.0f}, FStand{FAt(-250.0, 160.0), 0.0f},
															 FStand{FAt(120.0, -270.0), 90.0f}, FStand{FAt(0.0, 640.0), -90.0f}};
			// THE HEXED ONE BURNS, so its fire leaps on.
			Add({TEXT("hex_of_cinders"), 5.0f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, Four, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 300.0)}});
			Happens({{0.1f, EHappens::Burns, 0}});
			Add({TEXT("malefice"), 3.4f, FAt(0.0, -400.0), FAt(0.0, 200.0)}, Four, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 300.0)}});
			Happens({{0.1f, EHappens::IsCursed, 0}});
			// ONE OF THE DAMNED DIES, so its curse goes on.
			Add({TEXT("anathema"), 6.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, Around, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 330.0)}});
			Happens({{4.0f, EHappens::Weakened, 0}});
			Add({TEXT("foul_wake"), 5.0f, FAt(0.0, 100.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 280.0), -90.0f}, FStand{FAt(200.0, 220.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, -600.0)}});
			Add({TEXT("whisper_of_madness"), 4.6f, FAt(0.0, -400.0), FAt(0.0, 200.0)}, Four, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}});
			Add({TEXT("basic"), 3.4f, FAt(0.0, -400.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 300.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.0f, ESlot::BasicAttack}, FAct{1.8f, ESlot::BasicAttack}});
			// THE AURA IS SWITCHED OFF AGAIN before the scene ends. The user walks in it, and one that burns dies in it.
			Add({TEXT("conflagration"), 7.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InTheRing,
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 200.0)}, FAct{2.4f, ESlot::None, FAt(0.0, 4000.0), 0.4f}, FAct{6.2f, ESlot::Aura, FAt(0.0, 200.0)}});
			Happens({{4.0f, EHappens::Weakened, 0}});
			// WHAT LIES ON THE FLOOR ROUND A BODY DOES NOT TURN WITH IT (the owner, 2026-12-24): the user stands askew, turns once round, and runs in a curve.
			Add({TEXT("conflagration_turns"), 8.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 900.0), -90.0f}}, {FAct{PressSeconds, ESlot::Aura, FAt(160.0, 120.0)}});
			// ALONG NO AXIS OF THE WORLD, toward its cursor: the ring once lay turned with the body until that first moved.
			All.Last().StartsYaw = 36.87f;
			Happens({{2.2f, EHappens::TurnsOnce, INDEX_NONE, 2.0f}});
			for (int32 Step = 0; Step < 13; ++Step)
			{
				const float Heads = FMath::DegreesToRadians(20.0f * Step);
				All.Last().Acts.Add(FAct{4.6f + 0.2f * Step, ESlot::None, FAt(FMath::Cos(Heads), FMath::Sin(Heads)) * 100000.0, 0.2f});
			}
			All.Last().Acts.Add(FAct{7.6f, ESlot::Aura, FAt(0.0, 200.0)});
			// SWITCHED OFF AGAIN before it ends: an aura outlasts its scene, and the next one's first press would end it.
			Add({TEXT("conflagration_twelve"), 5.0f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, Twelve,
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 200.0)}, FAct{4.4f, ESlot::Aura, FAt(0.0, 200.0)}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_splash"), 5.0f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, Four, {FAct{PressSeconds, ESlot::Support, FAt(0.0, 300.0)}},
				TEXT("Positive_Each_burn_tick_on_a_hexed_enemy_splashes_20_of"));
			Happens({{1.4f, EHappens::Burns, 0}});
			Add({TEXT("worn_seeks"), 3.4f, FAt(0.0, -500.0), FAt(0.0, 200.0)}, {FStand{FAt(330.0, 420.0), 180.0f}, FStand{FAt(140.0, 620.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 400.0)}}, TEXT("Positive_Malefice_seeks_it_turns_toward_the_nearest_curs"));
			Happens({{0.1f, EHappens::IsCursed, 0}});
			Add({TEXT("worn_heap"), 5.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, Around, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 330.0)}},
				TEXT("Positive_Anathema_hauls_every_enemy_it_damns_into_a_heap"));
			Add({TEXT("worn_after_image"), 6.0f, FAt(0.0, 100.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 320.0), -90.0f}, FStand{FAt(240.0, 240.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, -600.0)}}, TEXT("Positive_Foul_Wake_leaves_a_burning_after_image_at_your_s"));
			Add({TEXT("worn_spreads"), 8.0f, FAt(0.0, -400.0), FAt(0.0, 200.0)}, Four, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}},
				TEXT("Positive_Madness_spreads_every_2_seconds_it_passes_from"));
			Add({TEXT("worn_passes_to_more"), 7.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InTheRing,
				{FAct{PressSeconds, ESlot::Aura, FAt(0.0, 200.0)}, FAct{6.2f, ESlot::Aura, FAt(0.0, 200.0)}},
				TEXT("Positive_When_a_burning_enemy_dies_inside_your_Conflagrat"));
			Happens({{4.0f, EHappens::Weakened, 0}});
			return All;
		}
		if (Weapon == TEXT("Whip"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> InFront = {FStand{FAt(0.0, 330.0), -90.0f}, FStand{FAt(90.0, 420.0), 180.0f}, FStand{FAt(-60.0, 200.0), 0.0f}};
			const std::initializer_list<FStand> FarAround = {FStand{FAt(0.0, 600.0), -90.0f}, FStand{FAt(620.0, 200.0), 180.0f}, FStand{FAt(-600.0, 220.0), 0.0f},
															 FStand{FAt(420.0, -400.0), 90.0f}, FStand{FAt(-380.0, -420.0), 90.0f}, FStand{FAt(300.0, 760.0), -90.0f}};
			const std::initializer_list<FStand> TwoApart = {FStand{FAt(160.0, 400.0), -90.0f}, FStand{FAt(-160.0, 400.0), -90.0f}};
			// THE COILS THROW OUT WHO STANDS CLOSE, and the user walks on in them.
			Add({TEXT("coil_of_embers"), 6.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 200.0), -90.0f}, FStand{FAt(180.0, 60.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 200.0)}, FAct{3.2f, ESlot::None, FAt(0.0, 4000.0), 0.6f}, FAct{4.6f, ESlot::BasicAttack}});
			Add({TEXT("searing_lash"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, InFront, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 330.0)}});
			Add({TEXT("the_gathering"), 5.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, FarAround, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 600.0)}});
			Add({TEXT("reel"), 3.2f, FAt(0.0, -600.0), FAt(0.0, 0.0)}, {FStand{FAt(20.0, -200.0), -90.0f}, FStand{FAt(-60.0, 100.0), 0.0f}, FStand{FAt(300.0, 500.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 500.0)}});
			// ONE OF THE TWO IS PULLED AWAY by a second skill, so the chain goes taut.
			Add({TEXT("tether"), 6.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, TwoApart,
				{FAct{PressSeconds, ESlot::Special, FAt(160.0, 400.0)}, FAct{2.6f, ESlot::Heavy, FAt(160.0, 400.0)}});
			Add({TEXT("basic"), 3.4f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 140.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.0f, ESlot::BasicAttack}, FAct{1.8f, ESlot::BasicAttack}});
			// THE LASH IN THE HAND DRAGS: standing, a run in a curve, standing, a turn on the spot, a run straight back over it, three blows.
			Add({TEXT("the_rope_drags"), 11.0f, FAt(-60.0, -300.0), FAt(0.0, 60.0)}, {FStand{FAt(520.0, 330.0), 180.0f}},
				{FAct{1.0f, ESlot::None, FAt(-60.0, 4000.0), 0.45f}, FAct{1.45f, ESlot::None, FAt(2400.0, 2800.0), 0.45f}, FAct{1.9f, ESlot::None, FAt(4000.0, 200.0), 0.5f},
				 FAct{5.4f, ESlot::None, FAt(-4000.0, 0.0), 0.7f}, FAct{7.2f, ESlot::None, FAt(4000.0, 1600.0), 0.9f},
				 FAct{8.3f, ESlot::BasicAttack}, FAct{9.1f, ESlot::BasicAttack}, FAct{9.9f, ESlot::BasicAttack}});
			Happens({{3.4f, EHappens::TurnsOnce, 0, 1.4f}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_catches"), 6.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 640.0), -90.0f}, FStand{FAt(400.0, 500.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 200.0)}}, TEXT("Positive_While_Coil_of_Embers_lasts_an_enemy_projectile"));
			Happens({{2.4f, EHappens::Shoots, 0}, {3.6f, EHappens::Shoots, 1}});
			Add({TEXT("worn_behind"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 330.0), -90.0f}, FStand{FAt(0.0, -330.0), 90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 330.0)}}, TEXT("Positive_Searing_Lash_cracks_behind_you_as_well_for_70"));
			Add({TEXT("worn_at_the_aim"), 5.0f, FAt(0.0, -500.0), FAt(0.0, 200.0)}, FarAround, {FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 250.0)}},
				TEXT("Positive_The_Gathering_gathers_the_heap_at_the_aimed_poin"));
			Add({TEXT("worn_hauled_in"), 3.4f, FAt(0.0, -400.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 500.0), -90.0f}, FStand{FAt(40.0, 150.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 500.0)}}, TEXT("Positive_Reel_can_be_thrown_at_an_enemy_you_stay_put_and"));
			Add({TEXT("worn_web"), 5.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)},
				{FStand{FAt(160.0, 400.0), -90.0f}, FStand{FAt(-160.0, 400.0), -90.0f}, FStand{FAt(190.0, 680.0), -90.0f}, FStand{FAt(-170.0, 660.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(160.0, 400.0)}}, TEXT("Positive_Tether_binds_up_to_3_4_enemies_into_one_burning"));
			// NOT FILMED BUT TIMED: four uses on twelve enemies within the eight seconds a chain holds, as many chains as are seen at once.
			Add({TEXT("crowd_webs"), 7.0f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, Twelve,
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 330.0)}, FAct{1.9f, ESlot::Special, FAt(330.0, 0.0)},
				 FAct{3.3f, ESlot::Special, FAt(0.0, -330.0)}, FAct{4.7f, ESlot::Special, FAt(-330.0, 0.0)}},
				TEXT("Positive_Tether_binds_up_to_3_4_enemies_into_one_burning"));
			return All;
		}
		if (Weapon == TEXT("Axe"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> Scattered = {FStand{FAt(0.0, 0.0), -90.0f}, FStand{FAt(190.0, 160.0), 180.0f}, FStand{FAt(-150.0, 290.0), -90.0f},
															 FStand{FAt(110.0, 450.0), -90.0f}};
			Add({TEXT("carom"), 3.8f, FAt(0.0, -450.0), FAt(0.0, 200.0)}, Scattered, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}});
			// THE KEY HELD FOR FIVE SECONDS, five enemies 5 to 9 m off who do not die: a throw begins as the swing before it is over, whatever still
			// flies (the owner, 2026-12-30). Standing, at three swings a second and with two more projectiles; and running in a curve, at one and a half.
			const std::initializer_list<FStand> FiveOff = {FStand{FAt(0.0, 50.0), -90.0f}, FStand{FAt(250.0, 120.0), 180.0f}, FStand{FAt(-260.0, 230.0), 0.0f},
														   FStand{FAt(150.0, 330.0), -90.0f}, FStand{FAt(-60.0, 440.0), -90.0f}};
			const FAct HoldsTheKey{PressSeconds, ESlot::Heavy, FAt(0.0, 50.0), 0.0f, 5.0f};
			Add({TEXT("carom_held_fast"), 7.0f, FAt(0.0, -450.0), FAt(0.0, 200.0)}, FiveOff, {HoldsTheKey},
				TEXT("Positive_Skills_get_1_4_to_projectile_count"));
			All.Last().WearsRolled = 1.0f / 3.0f;
			All.Last().HeldAtAttackSpeed = 3.0f;
			Add({TEXT("carom_held_running"), 7.0f, FAt(260.0, -420.0), FAt(0.0, 200.0)}, FiveOff, {HoldsTheKey});
			All.Last().HeldAtAttackSpeed = 1.5f;
			for (int32 Step = 0; Step < 27; ++Step)
			{
				const float Heads = FMath::DegreesToRadians(90.0f + 14.4f * Step);
				All.Last().Acts.Add(FAct{0.1f + 0.2f * Step, ESlot::None, FAt(FMath::Cos(Heads), FMath::Sin(Heads)) * 100000.0, 0.2f});
			}
			// THE AXE'S FIRST HOLDER FALLS to its burn, and the axe goes on to the next.
			Add({TEXT("harrower"), 5.2f, FAt(0.0, -450.0), FAt(0.0, 200.0)}, Scattered, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}});
			Happens({{2.0f, EHappens::Weakened, 0, 0.0f}});
			Add({TEXT("emberhaul"), 6.0f, FAt(0.0, -650.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 250.0), -90.0f}, FStand{FAt(160.0, 420.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 250.0)}});
			Add({TEXT("butchers_heat"), 7.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)}, Scattered,
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 0.0)}, FAct{1.8f, ESlot::Heavy, FAt(0.0, 0.0)}, FAct{3.6f, ESlot::None, FAt(0.0, -4000.0), 0.8f},
				 FAct{4.6f, ESlot::None, FAt(0.0, 4000.0), 0.8f}});
			Happens({{1.7f, EHappens::Weakened, 0, 0.0f}, {1.7f, EHappens::Weakened, 1, 0.0f}, {1.7f, EHappens::Weakened, 2, 0.0f}});
			Add({TEXT("butchers_bill"), 9.6f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
				{FStand{FAt(250.0, -350.0), 0.0f}, FStand{FAt(-220.0, -250.0), 0.0f}, FStand{FAt(230.0, 300.0), 180.0f}, FStand{FAt(-200.0, 380.0), 180.0f},
				 FStand{FAt(0.0, 420.0), -90.0f}, FStand{FAt(-380.0, 40.0), 0.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 420.0)}, FAct{4.0f, ESlot::None, FAt(0.0, 4000.0), 0.8f}, FAct{5.6f, ESlot::None, FAt(0.0, -4000.0), 0.8f}});
			Add({TEXT("basic"), 3.4f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 40.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_cut"), 7.0f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 0.0), -90.0f}, FStand{FAt(150.0, 200.0), 180.0f}, FStand{FAt(-150.0, 420.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 0.0)}, FAct{1.5f, ESlot::Heavy, FAt(0.0, 0.0)}, FAct{3.6f, ESlot::None, FAt(0.0, 4000.0), 1.4f}},
				TEXT("Positive_During_your_Butcher_s_Heat_kills_no_longer_add"));
			Happens({{1.4f, EHappens::Weakened, 0, 0.0f}, {1.4f, EHappens::Weakened, 1, 0.0f}});
			Add({TEXT("worn_burst"), 5.0f, FAt(0.0, -450.0), FAt(0.0, 200.0)}, Scattered,
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}, FAct{2.8f, ESlot::Heavy, FAt(0.0, 0.0)}}, TEXT("Positive_Your_Carom_s_critical_strikes_deal_40_80_of_th"));
			Happens({{0.1f, EHappens::StrikesCritically, INDEX_NONE, 100.0f}});
			Add({TEXT("worn_held_bill"), 9.0f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
				{FStand{FAt(250.0, -350.0), 0.0f}, FStand{FAt(-220.0, -250.0), 0.0f}, FStand{FAt(230.0, 300.0), 180.0f}, FStand{FAt(-200.0, 380.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 420.0), 0.0f, 8.0f}}, TEXT("Positive_Butcher_s_Bill_has_no_rack_it_throws_an_axe_eve"));
			Add({TEXT("worn_haul_to_a_place"), 4.4f, FAt(0.0, -650.0), FAt(0.0, 200.0)}, {FStand{FAt(-420.0, 250.0), 0.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 250.0)}}, TEXT("Positive_Emberhaul_can_be_thrown_at_a_wall_or_the_ground"));
			Add({TEXT("worn_split"), 5.2f, FAt(0.0, -450.0), FAt(0.0, 200.0)}, Scattered, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)}},
				TEXT("Positive_When_the_enemy_holding_your_Harrower_dies_the_a"));
			Happens({{2.0f, EHappens::Weakened, 0, 0.0f}});
			// THIRTY AXES IN THE AIR AND TWELVE ENEMIES STRUCK IN ONE FRAME, timed.
			Add({TEXT("cost_thirty"), 3.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)},
				Twelve,
				{});
			return All;
		}
		if (Weapon == TEXT("Fist"))
		{
			using EHappens = FHappens::EKind;
			const std::initializer_list<FStand> Near = {FStand{FAt(10.0, 40.0), -90.0f}, FStand{FAt(-150.0, 90.0), -90.0f}, FStand{FAt(170.0, 110.0), -90.0f}};
			Add({TEXT("searing_hook"), 3.0f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, Near, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}});
			Add({TEXT("searing_hook_hurt"), 3.0f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, Near, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 40.0)}});
			Happens({{0.1f, EHappens::PlayerHasLeft, INDEX_NONE, 0.2f}});
			Add({TEXT("martyrs_ember"), 7.0f, FAt(0.0, -100.0), FAt(0.0, 100.0)}, Near,
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 40.0)}, FAct{3.6f, ESlot::BasicAttack}, FAct{4.4f, ESlot::BasicAttack}, FAct{5.2f, ESlot::BasicAttack}});
			Happens({{1.4f, EHappens::StrikesThePlayer, 0, 0.2f}, {2.0f, EHappens::StrikesThePlayer, 1, 0.2f}, {2.6f, EHappens::StrikesThePlayer, 2, 0.2f}});
			Add({TEXT("living_pyre"), 7.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(0.0, 220.0), -90.0f}, FStand{FAt(230.0, -60.0), 180.0f}, FStand{FAt(-250.0, 60.0), 0.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 200.0)}, FAct{4.0f, ESlot::None, FAt(0.0, 4000.0), 0.6f}});
			Happens({{1.4f, EHappens::StrikesThePlayer, 0, 0.1f}, {1.7f, EHappens::StrikesThePlayer, 1, 0.1f}, {2.0f, EHappens::StrikesThePlayer, 2, 0.1f},
					 {2.3f, EHappens::StrikesThePlayer, 0, 0.1f}, {2.6f, EHappens::StrikesThePlayer, 1, 0.1f}, {2.9f, EHappens::StrikesThePlayer, 2, 0.1f}});
			Add({TEXT("cinder_rush"), 7.0f, FAt(0.0, -550.0), FAt(0.0, 200.0)},
				{FStand{FAt(60.0, -150.0), -90.0f}, FStand{FAt(-70.0, 80.0), -90.0f}, FStand{FAt(40.0, 260.0), -90.0f}}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}});
			Add({TEXT("blood_pyre"), 9.6f, FAt(0.0, -500.0), FAt(0.0, 200.0)},
				{FStand{FAt(60.0, 150.0), -90.0f}, FStand{FAt(-140.0, 260.0), -90.0f}, FStand{FAt(260.0, 330.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}, FAct{3.4f, ESlot::None, FAt(0.0, 4000.0), 1.0f}});
			Add({TEXT("basic"), 3.4f, FAt(0.0, -100.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 40.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_tongue"), 5.0f, FAt(0.0, -100.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 40.0), -90.0f}, FStand{FAt(240.0, 160.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 40.0)}, FAct{2.4f, ESlot::BasicAttack}, FAct{3.3f, ESlot::BasicAttack}},
				TEXT("Positive_Each_hit_that_spends_Martyr_s_Ember_s_store_also"));
			Happens({{1.4f, EHappens::StrikesThePlayer, 0, 0.3f}, {1.8f, EHappens::StrikesThePlayer, 1, 0.3f}});
			Add({TEXT("worn_round_hook"), 3.0f, FAt(0.0, 0.0), FAt(0.0, 170.0)}, AllRound, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 170.0)}},
				TEXT("Positive_While_you_are_below_35_health_Searing_Hook_str"));
			Happens({{0.1f, EHappens::PlayerHasLeft, INDEX_NONE, 0.2f}});
			Add({TEXT("worn_answer"), 3.4f, FAt(0.0, -450.0), FAt(0.0, 170.0)}, {FStand{FAt(60.0, -250.0), -90.0f}, FStand{FAt(-80.0, 300.0), -90.0f}},
				{FAct{0.6f, ESlot::Heavy, FAt(60.0, -250.0)}}, TEXT("Positive_Searing_Hook_strikes_the_enemy_that_last_hit_you"));
			Happens({{0.3f, EHappens::StrikesThePlayer, 1, 0.05f}});
			Add({TEXT("worn_other_pyre"), 7.4f, FAt(0.0, -450.0), FAt(0.0, 200.0)},
				{FStand{FAt(0.0, 150.0), -90.0f}, FStand{FAt(230.0, 60.0), 180.0f}, FStand{FAt(-220.0, 260.0), 0.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 150.0)}, FAct{2.2f, ESlot::Special, FAt(0.0, 150.0)}},
				TEXT("Positive_Living_Pyre_can_be_set_on_an_enemy_within_8_mete"));
			Add({TEXT("worn_wave"), 5.0f, FAt(0.0, -550.0), FAt(0.0, 200.0)},
				{FStand{FAt(60.0, -150.0), -90.0f}, FStand{FAt(-70.0, 80.0), -90.0f}, FStand{FAt(40.0, 260.0), -90.0f}}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 450.0)}},
				TEXT("Positive_Cinder_Rush_no_longer_moves_you_you_stand_and_s"));
			Add({TEXT("worn_eruptions"), 5.6f, FAt(0.0, -500.0), FAt(0.0, 200.0)},
				{FStand{FAt(60.0, 150.0), -90.0f}, FStand{FAt(-140.0, 260.0), -90.0f}, FStand{FAt(260.0, 330.0), 180.0f}}, {FAct{PressSeconds, ESlot::Special, FAt(0.0, 200.0)}},
				TEXT("Positive_Blood_Pyre_leaves_no_pyre_its_impact_erupts_3_m"));
			return All;
		}
		if (Weapon == TEXT("Warhammer"))
		{
			// LONG ENOUGH TO SEE IT CLOSE: the pit lasts 8 seconds and closes in 1.4.
			Add({TEXT("crater"), 10.6f, FAt(0.0, -420.0), FAt(120.0, 250.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-160.0, 200.0), 180.0f}, FStand{FAt(230.0, -160.0), 180.0f},
				 FStand{FAt(-230.0, -230.0), 180.0f}, FStand{FAt(30.0, 440.0), -90.0f}, FStand{FAt(100.0, 740.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{4.5f, ESlot::None, FAt(0.0, 4000.0), 1.2f},
				 FAct{6.0f, ESlot::None, FAt(0.0, -4000.0), 1.2f}});
			Add({TEXT("break_the_world"), 15.0f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
				{FStand{FAt(250.0, -350.0), 0.0f}, FStand{FAt(-220.0, -250.0), 0.0f}, FStand{FAt(230.0, 300.0), 180.0f},
				 FStand{FAt(-200.0, 380.0), 180.0f}, FStand{FAt(0.0, 190.0), -90.0f}, FStand{FAt(-380.0, 40.0), 0.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(250.0, -350.0)}, FAct{4.0f, ESlot::None, FAt(0.0, 4000.0), 1.2f},
				 FAct{5.8f, ESlot::None, FAt(0.0, -4000.0), 1.2f}});
			Add({TEXT("upthrust"), 10.4f, FAt(0.0, -450.0), FAt(200.0, 150.0)},
				{FStand{FAt(20.0, -150.0), -90.0f}, FStand{FAt(-20.0, 120.0), -90.0f}, FStand{FAt(-250.0, 250.0), 0.0f},
				 FStand{FAt(260.0, 60.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}});
			Add({TEXT("groundbreaker"), 9.0f, FAt(0.0, -120.0), FAt(0.0, 200.0)},
				{FStand{FAt(0.0, 40.0), -90.0f}, FStand{FAt(-20.0, 400.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack},
				 FAct{3.0f, ESlot::None, FAt(0.0, 4000.0), 0.55f}, FAct{4.0f, ESlot::BasicAttack}});
			Add({TEXT("molten_crush"), 4.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)},
				{FStand{FAt(10.0, 10.0), -90.0f}, FStand{FAt(-120.0, 60.0), -90.0f}, FStand{FAt(130.0, 80.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
			Add({TEXT("basic"), 3.4f, FAt(0.0, -120.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 40.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_cracks"), 4.6f, FAt(0.0, -160.0), FAt(0.0, 200.0)},
				{FStand{FAt(0.0, 0.0), -90.0f}, FStand{FAt(40.0, 200.0), -90.0f}, FStand{FAt(-40.0, 330.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.4f, ESlot::BasicAttack}},
				TEXT("Positive_Groundbreaker_s_fissures_run_as_5_meter_cracks_i"));
			Add({TEXT("worn_bowls"), 5.4f, FAt(0.0, -700.0), FAt(0.0, 200.0)},
				{FStand{FAt(60.0, -200.0), -90.0f}, FStand{FAt(-150.0, 100.0), -90.0f}, FStand{FAt(250.0, 900.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 0.0)}, FAct{1.7f, ESlot::None, FAt(0.0, 4000.0), 2.2f}},
				TEXT("Positive_Break_the_World_opens_three_6_meter_bowls_one_af"));
			Add({TEXT("worn_ring"), 4.4f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(0.0, 180.0), -90.0f}, FStand{FAt(-160.0, -60.0), 0.0f}, FStand{FAt(700.0, 100.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 180.0)}},
				TEXT("Positive_Upthrust_raises_a_5_meter_ring_of_rock_around_yo"));
			Add({TEXT("worn_thrown_together"), 4.0f, FAt(0.0, -200.0), FAt(0.0, 200.0)},
				{FStand{FAt(0.0, 0.0), -90.0f}, FStand{FAt(20.0, 260.0), -90.0f}, FStand{FAt(-20.0, 520.0), -90.0f}}, {FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 0.0)}},
				TEXT("Positive_Enemies_Molten_Crush_knocks_back_are_thrown_into"));
			Add({TEXT("worn_long_leap"), 4.0f, FAt(0.0, -800.0), FAt(0.0, 200.0)}, {FStand{FAt(150.0, 590.0), 180.0f}, FStand{FAt(-160.0, 700.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 500.0)}}, TEXT("Positive_Crater_leaps_up_to_18_meters_and_lands_for_60_m"));
			// PLACED BY A TRAP OR A GADGET.
			Add({TEXT("trap_support"), 4.2f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-60.0, 330.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Support, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
				TEXT("Positive_Your_support_ability_is_converted_into_a_placeab"));
			Add({TEXT("gadget_heavy"), 4.6f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(190.0, 60.0), 180.0f}, FStand{FAt(-60.0, 380.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
				TEXT("Positive_Your_heavy_attack_is_converted_into_a_deployable"));
			Add({TEXT("trap_ultimate"), 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-60.0, 330.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 1.2f}},
				TEXT("Positive_Your_ultimate_ability_is_converted_into_a_placea"));
			// THE SINGULARITY'S TREE ON CRATER: a second centre in the crowd to the right, half as wide, and the pull before it strikes.
			for (const TPair<const TCHAR*, const TCHAR*>& Node : {TPair<const TCHAR*, const TCHAR*>{TEXT("second_crater"), TEXT("Singularity_capstone_50")},
																  TPair<const TCHAR*, const TCHAR*>{TEXT("half_crater"), TEXT("Singularity_capstone_200")},
																  TPair<const TCHAR*, const TCHAR*>{TEXT("pull_crater"), TEXT("Singularity_keystone_spine_003")}})
			{
				Holding({Node.Key, 4.0f, FAt(0.0, -420.0), FAt(120.0, 250.0)}, Node.Value, nullptr,
						{FStand{FAt(80.0, 0.0), 180.0f}, FStand{FAt(-420.0, 0.0), 0.0f}, FStand{FAt(420.0, 420.0), 180.0f},
						 FStand{FAt(560.0, 420.0), 180.0f}, FStand{FAt(490.0, 540.0), -90.0f}},
						{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}});
			}
			Holding({TEXT("late_world"), 4.5f, FAt(0.0, 0.0), FAt(0.0, 190.0)}, nullptr,
					TEXT("Negative_Point_blank_AOE_skills_have_a_1_2_second_cast_de"), {FStand{FAt(0.0, 190.0), -90.0f}},
					{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
			// MORE AREA OF EFFECT, WORN: what is drawn beside the reach itself.
			Sized(TEXT("break_the_world"), 2.2f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
			Sized(TEXT("crater"), 2.4f, ESlot::Movement, FAt(0.0, -420.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
			Sized(TEXT("upthrust"), 2.2f, ESlot::Special, FAt(0.0, -450.0), FAt(0.0, -450.0), FAt(0.0, 190.0));
			// TWELVE STRUCK AT ONCE, timed.
			Add({TEXT("cost_twelve"), 5.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)},
				Twelve,
				{});
			// NOT FILMED BUT TIMED: the same place without the bowl, which fills the picture, and with it.
			Add({TEXT("cost_without"), 6.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 190.0), -90.0f}}, {});
			Add({TEXT("cost_with"), 6.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 190.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
			return All;
		}
		if (Weapon == TEXT("Greataxe"))
		{
			Add({TEXT("molten_cleave"), 8.4f, FAt(0.0, -220.0), FAt(0.0, 200.0)},
				{FStand{FAt(10.0, 40.0), -90.0f}, FStand{FAt(-190.0, 60.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f},
				 FStand{FAt(-60.0, 130.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
			using EHappens = FHappens::EKind;
			UClass* (*const Hound)() = []() -> UClass* { return ACataclysmHellhoundCharacter::StaticClass(); };
			// RUNNING IN CURVES, ACROSS FLOOR THAT BURNS (the owner, 2026-12-25, watching a run): the body must turn as one, and every skill lies over the fire.
			Add({TEXT("running_fire"), 15.0f, FAt(0.0, -290.0), FAt(0.0, 200.0)},
				{FStand{FAt(190.0, 30.0), -90.0f}, FStand{FAt(-330.0, 330.0), 180.0f}, FStand{FAt(230.0, 420.0), 180.0f, 0.0f, Hound}, FStand{FAt(230.0, -430.0), 0.0f, 0.0f, Hound},
				 FStand{FAt(-60.0, 480.0), -90.0f}, FStand{FAt(-40.0, 40.0), -90.0f}},
				{FAct{1.7f, ESlot::Special, FAt(0.0, 600.0)}, FAct{4.4f, ESlot::Special, FAt(-600.0, 0.0)}, FAct{6.3f, ESlot::Heavy, FAt(200.0, 0.0)},
				 FAct{8.2f, ESlot::Special, FAt(600.0, 100.0)}, FAct{10.4f, ESlot::Ultimate, FAt(0.0, 300.0)}});
			Happens({{0.3f, EHappens::TheFloorBurns, 0, 14.0f}, {0.6f, EHappens::ThePlayersFloorBurns, 1, 13.0f}, {4.2f, EHappens::EverythingIsReady},
					 {8.0f, EHappens::EverythingIsReady}, {8.6f, EHappens::IsAnnounced, 0, 3.0f}, {10.2f, EHappens::EverythingIsReady}});
			for (int32 Step = 0; Step < 134; ++Step)
			{
				// A POINT 50 DEGREES AHEAD ON THE CIRCLE, so that a skill that slows the run does not carry it out of the picture.
				const float Ahead = FMath::DegreesToRadians(-90.0f + 50.0f + 9.0f * Step);
				All.Last().Acts.Add(FAct{1.0f + 0.1f * Step, ESlot::None, FAt(FMath::Cos(Ahead), FMath::Sin(Ahead)) * 330.0, 0.1f});
			}
			// EVERY OTHER FLOOR THAT HURTS, while the player runs over it: an enemy's four, then the player's own three, then Erase's 18 m.
			using EFloor = ECataclysmFloorKind;
			const auto Lies = [](float At, EFloor Kind, FVector2D Where, float Seconds)
			{
				FHappens Made{At, EHappens::AFloorHurts, 0, Seconds};
				Made.Where = Where;
				Made.Which = static_cast<int32>(Kind);
				return Made;
			};
			Add({TEXT("every_floor"), 19.0f, FAt(0.0, -290.0), FAt(0.0, 200.0)},
				{FStand{FAt(-60.0, 480.0), -90.0f}, FStand{FAt(-40.0, 40.0), -90.0f}},
				// ONE THROW, at the end: what it burns hides the ground beside it.
				{FAct{15.6f, ESlot::Special, FAt(0.0, 600.0)}});
			Happens({Lies(0.4f, EFloor::Rift, FAt(-250.0, 330.0), 5.4f), Lies(0.4f, EFloor::Slime, FAt(260.0, 330.0), 5.4f), Lies(0.4f, EFloor::Grave, FAt(-300.0, -290.0), 5.4f),
					 Lies(0.4f, EFloor::Well, FAt(310.0, -290.0), 5.4f), {4.2f, EHappens::IsAnnounced, 1, 1.4f}, {6.0f, EHappens::EverythingIsReady},
					 Lies(7.0f, EFloor::Threads, FAt(-280.0, 200.0), 5.0f), Lies(7.0f, EFloor::Frost, FAt(260.0, 240.0), 5.0f), Lies(7.0f, EFloor::Iron, FAt(60.0, -280.0), 5.0f),
					 {10.4f, EHappens::IsAnnounced, 1, 1.4f}, {12.0f, EHappens::EverythingIsReady}, Lies(13.0f, EFloor::Flesh, FAt(0.0, -700.0), 5.0f),
					 {16.0f, EHappens::IsAnnounced, 1, 1.4f}});
			for (int32 Step = 0; Step < 176; ++Step)
			{
				const float Ahead = FMath::DegreesToRadians(-90.0f + 50.0f + 9.0f * Step);
				All.Last().Acts.Add(FAct{1.0f + 0.1f * Step, ESlot::None, FAt(FMath::Cos(Ahead), FMath::Sin(Ahead)) * 330.0, 0.1f});
			}
			// ONE OF EACH ALONE while the player stands, for its picture and its cost.
			for (const TPair<const TCHAR*, EFloor>& One : {TPair<const TCHAR*, EFloor>{TEXT("floor_none"), EFloor::OfItsType}, TPair<const TCHAR*, EFloor>{TEXT("floor_rift"), EFloor::Rift},
						TPair<const TCHAR*, EFloor>{TEXT("floor_slime"), EFloor::Slime}, TPair<const TCHAR*, EFloor>{TEXT("floor_well"), EFloor::Well},
						TPair<const TCHAR*, EFloor>{TEXT("floor_grave"), EFloor::Grave}, TPair<const TCHAR*, EFloor>{TEXT("floor_threads"), EFloor::Threads},
						TPair<const TCHAR*, EFloor>{TEXT("floor_frost"), EFloor::Frost}, TPair<const TCHAR*, EFloor>{TEXT("floor_iron"), EFloor::Iron},
						TPair<const TCHAR*, EFloor>{TEXT("floor_erase"), EFloor::Flesh}})
			{
				Add({One.Key, 4.0f, FAt(-420.0, 0.0), FAt(0.0, 0.0)}, {FStand{FAt(560.0, 0.0), -90.0f}}, {FAct{0.1f, ESlot::None, FAt(0.0, 0.0)}});
				if (One.Value != EFloor::OfItsType)
				{
					Happens({Lies(0.3f, One.Value, One.Value == EFloor::Flesh ? FAt(-100.0, -700.0) : FAt(60.0, 0.0), 3.0f)});
				}
			}
			// THE FIRE ALONE, for its picture and its cost: one patch of 12 by 3 m, and five.
			Add({TEXT("burning_strip"), 4.0f, FAt(-420.0, 0.0), FAt(0.0, 0.0)}, {FStand{FAt(60.0, 0.0), -90.0f}}, {FAct{0.1f, ESlot::None, FAt(0.0, 0.0)}});
			Happens({{0.3f, EHappens::TheFloorBurns, 0, 3.0f}});
			Add({TEXT("burning_strips"), 4.0f, FAt(-420.0, 0.0), FAt(0.0, 0.0)},
				{FStand{FAt(-240.0, 0.0), -90.0f}, FStand{FAt(80.0, 0.0), -90.0f}, FStand{FAt(400.0, 0.0), -90.0f}, FStand{FAt(720.0, 0.0), -90.0f}, FStand{FAt(-560.0, 0.0), -90.0f}},
				{FAct{0.1f, ESlot::None, FAt(0.0, 0.0)}});
			Happens({{0.3f, EHappens::TheFloorBurns, 0, 3.0f}, {0.3f, EHappens::TheFloorBurns, 1, 3.0f}, {0.3f, EHappens::TheFloorBurns, 2, 3.0f},
					 {0.3f, EHappens::TheFloorBurns, 3, 3.0f}, {0.3f, EHappens::TheFloorBurns, 4, 3.0f}});
			Add({TEXT("infernal_plunge"), 8.4f, FAt(0.0, -420.0), FAt(120.0, 250.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-160.0, 200.0), 180.0f}, FStand{FAt(230.0, -160.0), 180.0f},
				 FStand{FAt(-230.0, -230.0), 180.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}, FAct{3.2f, ESlot::None, FAt(0.0, 4000.0), 1.2f}});
			Add({TEXT("pyroclasm"), 7.0f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
				{FStand{FAt(250.0, -150.0), 0.0f}, FStand{FAt(-220.0, -150.0), 0.0f}, FStand{FAt(180.0, 200.0), 180.0f},
				 FStand{FAt(-180.0, 230.0), 180.0f}, FStand{FAt(0.0, 260.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 260.0)}});
			Add({TEXT("emberhurl"), 7.0f, FAt(0.0, -550.0), FAt(100.0, 200.0)},
				{FStand{FAt(20.0, -150.0), -90.0f}, FStand{FAt(-20.0, 120.0), -90.0f}, FStand{FAt(30.0, 380.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}});
			// FIRST SOMETHING MUST BURN: the flames are as large as the number of enemies on fire says.
			Add({TEXT("burning_wrath"), 7.4f, FAt(0.0, -160.0), FAt(0.0, 200.0)},
				{FStand{FAt(10.0, 60.0), -90.0f}, FStand{FAt(-190.0, 60.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f},
				 FStand{FAt(-60.0, 150.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::Support, FAt(0.0, 100.0)},
				 FAct{3.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}, FAct{4.4f, ESlot::None, FAt(0.0, 4000.0), 0.7f},
				 FAct{5.4f, ESlot::BasicAttack}});
			Add({TEXT("basic"), 3.4f, FAt(0.0, -140.0), FAt(0.0, 100.0)}, {FStand{FAt(0.0, 40.0), -90.0f}},
				{FAct{0.2f, ESlot::BasicAttack}, FAct{1.2f, ESlot::BasicAttack}, FAct{2.2f, ESlot::BasicAttack}});
			// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
			Add({TEXT("worn_own_slag"), 5.4f, FAt(0.0, -220.0), FAt(0.0, 200.0)},
				{FStand{FAt(10.0, 40.0), -90.0f}, FStand{FAt(-190.0, 60.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f},
				 FStand{FAt(-60.0, 430.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{1.5f, ESlot::None, FAt(-4000.0, -220.0), 0.7f},
				 FAct{3.0f, ESlot::Heavy, FAt(0.0, 100.0)}},
				TEXT("Positive_Molten_Cleave_also_swings_from_every_patch_of_it"));
			Add({TEXT("worn_slag_line"), 5.0f, FAt(0.0, -350.0), FAt(0.0, 200.0)},
				{FStand{FAt(10.0, -100.0), -90.0f}, FStand{FAt(-60.0, 200.0), -90.0f}, FStand{FAt(60.0, 380.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}},
				TEXT("Positive_Molten_Cleave_throws_its_slag_forward_as_an_8_me"));
			Add({TEXT("worn_thrown_plunge"), 5.0f, FAt(0.0, -550.0), FAt(120.0, 250.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-160.0, 200.0), 180.0f}, FStand{FAt(30.0, -250.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 100.0)}},
				TEXT("Positive_Infernal_Plunge_throws_the_greataxe_instead_of_y"));
			Add({TEXT("worn_carried"), 4.6f, FAt(0.0, -600.0), FAt(100.0, 200.0)},
				{FStand{FAt(20.0, -150.0), -90.0f}, FStand{FAt(-20.0, 120.0), -90.0f}, FStand{FAt(30.0, 380.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 300.0)}},
				TEXT("Positive_Emberhurl_carries_you_with_the_greataxe_you_tra"));
			Add({TEXT("worn_travelling_spin"), 5.0f, FAt(0.0, -450.0), FAt(250.0, -350.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-150.0, 250.0), 0.0f}, FStand{FAt(0.0, 420.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 260.0)}},
				TEXT("Positive_Each_turn_of_Pyroclasm_carries_you_1_5_meters_to"));
			Add({TEXT("worn_held_wrath"), 5.0f, FAt(0.0, -160.0), FAt(0.0, 200.0)}, {FStand{FAt(10.0, 60.0), -90.0f}, FStand{FAt(-190.0, 60.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{1.6f, ESlot::Support, FAt(0.0, 100.0)}, FAct{3.0f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
				TEXT("Positive_Burning_Wrath_becomes_an_aura_you_hold_no_durat"));
			// PLACED BY A TRAP OR A GADGET.
			Add({TEXT("trap_heavy"), 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-60.0, 330.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
				TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable"));
			Add({TEXT("gadget_special"), 4.8f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
				{FStand{FAt(190.0, 160.0), 180.0f}, FStand{FAt(60.0, 480.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Special, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
				TEXT("Positive_Your_special_ability_is_converted_into_a_deploya"));
			// MORE AREA OF EFFECT, WORN: what is drawn beside the reach itself. Emberhurl's ring is the width of its line.
			Sized(TEXT("cleave"), 1.8f, ESlot::Heavy, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
			Sized(TEXT("pyroclasm"), 4.2f, ESlot::Ultimate, FAt(0.0, 0.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
			Sized(TEXT("plunge"), 2.2f, ESlot::Movement, FAt(0.0, -420.0), FAt(0.0, 0.0), FAt(0.0, 0.0));
			Sized(TEXT("emberhurl"), 1.8f, ESlot::Special, FAt(0.0, -450.0), FAt(0.0, 0.0), FAt(0.0, 190.0));
			Add({TEXT("cost_without"), 4.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 190.0), -90.0f}}, {});
			Add({TEXT("cost_with"), 4.5f, FAt(0.0, 0.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 190.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Ultimate, FAt(0.0, 190.0)}});
			Add({TEXT("cost_lava"), 4.5f, FAt(0.0, -300.0), FAt(0.0, 0.0)}, {FStand{FAt(0.0, 190.0), -90.0f}},
				{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 0.0)}});
			return All;
		}
		if (Weapon != TEXT("Dagger"))
		{
			return TArray<FTake>();
		}
		Add({TEXT("emberpierce"), 2.4f, FAt(0.0, -80.0), FAt(0.0, 60.0)}, {FStand{FAt(0.0, 100.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}});
		// NOT ITS WHOLE REACH, so that the place it leaves and the place it comes out are both in the near picture.
		Add({TEXT("ashwalk"), 1.9f, FAt(0.0, -190.0), FAt(0.0, 190.0)},
			{FStand{FAt(150.0, -260.0), -90.0f}, FStand{FAt(-170.0, 230.0), -90.0f}, FStand{FAt(130.0, 330.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 190.0)}});
		Add({TEXT("echo"), 3.0f, FAt(0.0, -200.0), FAt(0.0, -200.0)},
			{FStand{FAt(170.0, -260.0), 0.0f}, FStand{FAt(-150.0, -130.0), 0.0f}},
			{FAct{PressSeconds, ESlot::Special, FAt(0.0, 0.0)},
			 FAct{PressSeconds + 0.3f, ESlot::None, FAt(0.0, 500.0), 0.9f},
			 FAct{1.8f, ESlot::Special, FAt(0.0, -200.0)}});
		Add({TEXT("everywhere_at_once"), 3.2f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
			{FStand{FAt(250.0, -350.0), 0.0f}, FStand{FAt(-220.0, -250.0), 0.0f}, FStand{FAt(230.0, 300.0), 180.0f},
			 FStand{FAt(-200.0, 380.0), 180.0f}},
			{FAct{PressSeconds, ESlot::Ultimate, FAt(250.0, -350.0)}});
		// THE BLINK PUTS THE USER BEHIND THE ENEMY and leaves the movement skill recovering, which is what the strike gives back.
		// EMBERPIERCE STRIKES HERE. A basic attack from behind reports its blow to the buff in the same way.
		Add({TEXT("slipstream"), 3.4f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 150.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Support, FAt(0.0, 0.0)}, FAct{1.2f, ESlot::Movement, FAt(0.0, 290.0)},
			 FAct{1.8f, ESlot::Heavy, FAt(0.0, 150.0)}, FAct{2.6f, ESlot::None, FAt(0.0, -300.0), 0.9f}});
		// WITH A SKILL ENCHANTMENT WORN, each named after what it changes.
		Add({TEXT("worn_flight"), 2.9f, FAt(0.0, -420.0), FAt(0.0, 190.0)},
			{FStand{FAt(20.0, -120.0), -90.0f}, FStand{FAt(-30.0, 130.0), -90.0f}, FStand{FAt(260.0, 330.0), 180.0f}},
			{FAct{PressSeconds, ESlot::Movement, FAt(0.0, 420.0)}},
			TEXT("Positive_Ashwalk_becomes_a_1_second_flight_as_ash_you_ar"));
		Add({TEXT("worn_wound"), 3.8f, FAt(0.0, -80.0), FAt(0.0, 60.0)},
			{FStand{FAt(0.0, 60.0), -90.0f}, FStand{FAt(170.0, 150.0), 180.0f}, FStand{FAt(-150.0, 160.0), 0.0f}},
			{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 60.0)}},
			TEXT("Positive_The_wound_Emberpierce_leaves_bursts_2_seconds_la"));
		// THEY LOOK AWAY, so that the stab comes from behind.
		Add({TEXT("worn_behind"), 2.6f, FAt(0.0, -200.0), FAt(0.0, 60.0)},
			{FStand{FAt(0.0, -60.0), 90.0f}, FStand{FAt(260.0, 180.0), -90.0f}, FStand{FAt(-300.0, 420.0), 90.0f}},
			{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, -60.0)}},
			TEXT("Positive_An_Emberpierce_from_behind_moves_you_behind_the"));
		Add({TEXT("worn_echo"), 3.4f, FAt(0.0, -260.0), FAt(0.0, -200.0)},
			{FStand{FAt(160.0, 200.0), 180.0f}, FStand{FAt(-150.0, 330.0), 0.0f}},
			{FAct{PressSeconds, ESlot::Special, FAt(0.0, 260.0)}, FAct{1.9f, ESlot::Special, FAt(0.0, 260.0)}},
			TEXT("Positive_Echo_places_its_after_image_where_you_aim_up_to"));
		Add({TEXT("worn_slipstream"), 3.4f, FAt(0.0, -300.0), FAt(0.0, 200.0)}, {FStand{FAt(0.0, 150.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Support, FAt(0.0, 0.0)}, FAct{1.2f, ESlot::Movement, FAt(0.0, 0.0)}, FAct{1.8f, ESlot::Heavy, FAt(0.0, 150.0)}},
			TEXT("Positive_While_Slipstream_lasts_every_hit_you_land_in_th"));
		Add({TEXT("worn_pointed"), 3.2f, FAt(0.0, 0.0), FAt(250.0, -350.0)},
			{FStand{FAt(250.0, -350.0), 0.0f}, FStand{FAt(-220.0, -250.0), 0.0f}, FStand{FAt(230.0, 300.0), 180.0f}, FStand{FAt(-200.0, 380.0), 180.0f}},
			{FAct{PressSeconds, ESlot::Ultimate, FAt(230.0, 300.0)}}, TEXT("Positive_Everywhere_at_Once_goes_where_you_point_each_ar"));
		// PLACED BY A TRAP OR A GADGET: the user sets it down and walks away, and it strikes from where it stands.
		Add({TEXT("trap_heavy"), 4.2f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
			{FStand{FAt(150.0, 90.0), 180.0f}, FStand{FAt(-60.0, 330.0), -90.0f}},
			{FAct{PressSeconds, ESlot::Heavy, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			TEXT("Positive_Your_heavy_attack_is_converted_into_a_placeable"));
		Add({TEXT("gadget_basic"), 4.6f, FAt(0.0, 0.0), FAt(0.0, 200.0)},
			{FStand{FAt(170.0, 60.0), 180.0f}, FStand{FAt(-60.0, 380.0), -90.0f}},
			{FAct{PressSeconds, ESlot::BasicAttack, FAt(0.0, 100.0)}, FAct{0.8f, ESlot::None, FAt(0.0, -4000.0), 0.8f}},
			TEXT("Positive_Your_basic_attack_is_converted_into_a_deployable"));
		// MORE AREA OF EFFECT, WORN: what is drawn beside the reach itself.
		{
			FTake Take;
			Take.Seconds = 1.9f;
			Take.PlayerAt = FAt(0.0, -420.0);
			Take.RingOf = ESlot::Movement;
			Take.RingAt = FAt(0.0, 200.0);
			AddAtThreeSizes(All, TEXT("ashwalk"), Take, {FStand{FAt(0.0, 330.0), -90.0f}}, {FAct{PressSeconds, ESlot::Movement, FAt(0.0, 200.0)}});
			Take.Seconds = 2.8f;
			Take.PlayerAt = FAt(0.0, 0.0);
			Take.RingOf = ESlot::Special;
			Take.RingAt = FAt(0.0, 0.0);
			AddAtThreeSizes(All, TEXT("echo"), Take, {FStand{FAt(0.0, 190.0), -90.0f}},
							{FAct{PressSeconds, ESlot::Special, FAt(0.0, 190.0)}, FAct{0.6f, ESlot::None, FAt(0.0, -4000.0), 0.6f},
							 FAct{1.5f, ESlot::Special, FAt(0.0, 0.0)}});
		}
		// SIDEWAYS ALONG A ROW OF ENEMIES, BACK THE OTHER WAY, and then away from them, striking at the nearest all the time.
		Add({TEXT("walking"), 3.8f, FAt(-200.0, -60.0), FAt(0.0, 70.0)},
			{FStand{FAt(-200.0, 70.0), -90.0f}, FStand{FAt(0.0, 70.0), -90.0f}, FStand{FAt(200.0, 70.0), -90.0f},
			 FStand{FAt(400.0, 70.0), -90.0f}},
			{FAct{0.1f, ESlot::None, FAt(4000.0, -60.0), 1.2f}, FAct{1.3f, ESlot::None, FAt(-4000.0, -60.0), 1.2f},
			 FAct{2.5f, ESlot::None, FAt(-200.0, -4000.0), 1.2f},
			 FAct{0.2f, ESlot::BasicAttack}, FAct{0.9f, ESlot::BasicAttack}, FAct{1.6f, ESlot::BasicAttack},
			 FAct{2.3f, ESlot::BasicAttack}, FAct{3.0f, ESlot::Heavy}});
		return All;
	}
	const FTakesOf Demonic(TEXT("Demonic"), &DemonicTakes);

	struct FRun
	{
		FString Folder;
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		TArray<TWeakObjectPtr<ACataclysmEnemyCharacter>> Staged;
		TArray<FTake> Takes;
		/** For a take of which only parts are filmed: from and to, in seconds. */
		TMap<FString, TArray<FVector2f>> PartsShown;
		FVector Middle = FVector::ZeroVector;
		/** A floor that is not level, for a scene that asks for one. */
		TWeakObjectPtr<AActor> Uneven;
		float LeansDegrees = 0.0f;
		float StepCm = 0.0f;
		double StartedAt = 0.0;
		bool bFilming = false;
		/** Those whose death is in the log. */
		TSet<TWeakObjectPtr<const AActor>> SaidDead;
		int32 Take = 0;
		int32 Mode = 0;
		int32 Frame = 0;
		int32 QuietFrames = 0;
		int32 Uses = 0;
		bool bReady = false;
		/** Which modes are filmed. */
		bool bWanted[static_cast<int32>(EMode::Count)] = {true, true, true, true};
		float ArmCm = 0.0f;
		/** Where the camera's arm begins without a scene of its own. */
		TOptional<FVector> ArmBeside;
		TArray<float> GpuMs;
		/** `-CataclysmSkillFilmCost`: no pictures are taken; each take's frames are timed instead, those of the half second it settles in too. */
		bool bTiming = false;
		TArray<float> GameMs;
		/** What `CountTheThrows` counts in the take that plays. */
		int32 LastUseNumber = 0;
		int32 Throws = 0;
		int32 MostInTheAir = 0;
		int32 MostEffects = 0;
	};
	TUniquePtr<FRun> GRun;

	bool IsNear(const FRun& Run)
	{
		return static_cast<EMode>(Run.Mode) == EMode::Close;
	}
	int32 FramesASecond(const FRun& Run)
	{
		return IsNear(Run) ? NearFramesPerSecond : FramesPerSecond;
	}

	/** Lays the material this option names on these parts of the floor. */
	void Dress(const TCHAR* Option, std::initializer_list<UInstancedStaticMeshComponent*> Parts)
	{
		FString Path;
		if (!FParse::Value(FCommandLine::Get(), Option, Path))
		{
			return;
		}
		UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Look)
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: there is no material %s"), *Path);
			return;
		}
		for (UInstancedStaticMeshComponent* Part : Parts)
		{
			if (Part)
			{
				Part->SetMaterial(0, Look);
			}
		}
	}

	/** The numbers after an option, or none. Another count than `Many` is said and not used. */
	TArray<float> Numbers(const TCHAR* Option, int32 Many)
	{
		FString Said;
		TArray<float> All;
		if (FParse::Value(FCommandLine::Get(), Option, Said, /*bShouldStopOnSeparator=*/false))
		{
			TArray<FString> Parts;
			Said.ParseIntoArray(Parts, TEXT(","));
			for (const FString& Part : Parts)
			{
				All.Add(FCString::Atof(*Part));
			}
			if (All.Num() != Many)
			{
				UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: %s takes %d numbers and not %d"), Option, Many, All.Num());
				All.Reset();
			}
		}
		return All;
	}

	void LightAsAsked(UWorld& World)
	{
		if (const TArray<float> Sun = Numbers(TEXT("-CataclysmSkillFilmSun="), 6); !Sun.IsEmpty())
		{
			for (TActorIterator<ADirectionalLight> One(&World); One; ++One)
			{
				One->SetActorRotation(FRotator(Sun[1], Sun[0], 0.0f));
				One->GetLightComponent()->SetIntensity(Sun[2]);
				One->GetLightComponent()->SetLightColor(FLinearColor(Sun[3], Sun[4], Sun[5]));
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: the sun is as asked"));
			}
		}
		if (const TArray<float> Sky = Numbers(TEXT("-CataclysmSkillFilmSky="), 4); !Sky.IsEmpty())
		{
			for (TActorIterator<ASkyLight> One(&World); One; ++One)
			{
				One->GetLightComponent()->SetIntensity(Sky[0]);
				One->GetLightComponent()->SetLightColor(FLinearColor(Sky[1], Sky[2], Sky[3]));
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: the sky is as asked"));
			}
		}
	}

	void Quit(bool bDone, const FString& Why)
	{
		if (bDone)
		{
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: done. %s"), *Why);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM FAILED: %s"), *Why);
		}
		FPlatformMisc::RequestExitWithStatus(/*bForce=*/false, bDone ? 0 : 1);
	}

	void Set(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
		else
		{
			UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: there is no console variable %s"), Name);
		}
	}

	bool ShadersLeft()
	{
#if WITH_EDITOR
		return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#else
		return false;
#endif
	}

	UCataclysmAbilitySystemComponent* AbilitiesOf(ACataclysmPlayerCharacter& Player)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player));
	}

	/** Of a floor that is not level: how far it reaches from its middle, and where its step is. */
	constexpr double UnevenHalfCm = 1150.0;
	constexpr double StepAtCm = 200.0;

	/** How much higher the scene's floor is there than the dungeon's. */
	double HigherAt(const FRun& Run, const FVector2D& Where)
	{
		return Run.LeansDegrees > 0.0f ? (Where.X + UnevenHalfCm) * FMath::Tan(FMath::DegreesToRadians(static_cast<double>(Run.LeansDegrees)))
			: Where.X > StepAtCm	   ? Run.StepCm
									   : 0.0;
	}

	FVector Spot(const FRun& Run, const FVector2D& Where, float HalfHeight)
	{
		return Run.Middle + FVector(Where, HalfHeight + HigherAt(Run, Where));
	}

	/** Lays the floor the scene asks for, of the dungeon's own stones, and takes that of the scene before away. False when there is nothing to lay it of. */
	bool LayTheFloor(FRun& Run, const FTake& Take)
	{
		if (Run.Uneven.IsValid())
		{
			Run.Uneven->Destroy();
		}
		Run.LeansDegrees = Take.FloorLeansDegrees;
		Run.StepCm = Take.FloorStepCm;
		if (Run.LeansDegrees <= 0.0f && Run.StepCm <= 0.0f)
		{
			return true;
		}
		const ACataclysmDungeonGameMode* const Dungeon = Run.World->GetAuthGameMode<ACataclysmDungeonGameMode>();
		const ACataclysmDungeonFloor* const Floor = Dungeon ? Dungeon->CurrentFloor.Get() : nullptr;
		AActor* const Made = Floor ? Run.World->SpawnActor<AActor>() : nullptr;
		if (!Made)
		{
			return false;
		}
		USceneComponent* const Root = NewObject<USceneComponent>(Made);
		Made->SetRootComponent(Root);
		Root->RegisterComponent();
		int32 Stones = 0;
		for (const UInstancedStaticMeshComponent* const From : {Floor->Ground.Get(), Floor->ChamberGround.Get()})
		{
			if (!From || !From->GetStaticMesh())
			{
				continue;
			}
			UInstancedStaticMeshComponent* const Laid = NewObject<UInstancedStaticMeshComponent>(Made);
			Laid->SetStaticMesh(From->GetStaticMesh());
			for (int32 Index = 0; Index < From->GetNumMaterials(); ++Index)
			{
				Laid->SetMaterial(Index, From->GetMaterial(Index));
			}
			Laid->SetCollisionProfileName(TEXT("BlockAll"));
			Laid->SetupAttachment(Root);
			Laid->RegisterComponent();
			for (int32 Index = 0; Index < From->GetInstanceCount(); ++Index)
			{
				FTransform Stone;
				From->GetInstanceTransform(Index, Stone, /*bWorldSpace=*/true);
				const FVector Off = Stone.GetLocation() - Run.Middle;
				if (FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y)) > UnevenHalfCm || (Run.StepCm > 0.0f && Off.X < StepAtCm))
				{
					continue;
				}
				// ROUND THE MIDDLE OF THE SCENE, all of them together, and then up.
				const FQuat Leans = FRotator(Run.LeansDegrees, 0.0f, 0.0f).Quaternion();
				const double Higher = Run.LeansDegrees > 0.0f ? HigherAt(Run, FVector2D::ZeroVector) : Run.StepCm;
				Laid->AddInstance(FTransform(Leans * Stone.GetRotation(), Run.Middle + Leans.RotateVector(Off) + FVector(0.0, 0.0, Higher), Stone.GetScale3D()), /*bWorldSpace=*/true);
				++Stones;
			}
		}
		Run.Uneven = Made;
		UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %s stands on %d stones that lean by %.0f degrees or lie %.0f cm higher"), Take.Name, Stones, Run.LeansDegrees, Run.StepCm);
		return Stones > 0;
	}

	/** No skill cools down any more, and the Fervour is full: the Ultimate needs it, and without it nothing at all is drawn. */
	void MakeEverythingReady(UCataclysmAbilitySystemComponent& Abilities)
	{
		for (const ECataclysmAbilitySlot Slot : {ECataclysmAbilitySlot::Heavy, ECataclysmAbilitySlot::Special, ECataclysmAbilitySlot::Support,
												 ECataclysmAbilitySlot::Movement, ECataclysmAbilitySlot::Ultimate})
		{
			const FGameplayTagContainer Cools(UCataclysmSkillSlots::CooldownTag(Slot));
			Abilities.RefillSkillCharges(Cools);
			Abilities.RemoveActiveEffectsWithGrantedTags(Cools);
		}
		const FCataclysmFervourSource FervourLogSource(&Abilities, TEXT("the film of the skills"));
		Abilities.SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
										  Abilities.GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()));
	}

	/** The middle of the ground with the most open floor for the scene, or the entrance. */
	FVector OpenGround(const ACataclysmDungeonFloor& Floor)
	{
		const FCataclysmFloorPlan& Plan = Floor.GetPlan();
		FVector Best = Floor.EntranceWorld();
		int32 Most = -1;
		for (int32 Index = 0; Index < Plan.Width * Plan.Height; ++Index)
		{
			const FIntPoint Cell = Plan.CellAt(Index);
			if (!Plan.IsFloor(Cell))
			{
				continue;
			}
			const FVector Here = Floor.WorldOfCell(Cell);
			int32 Open = 0;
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
		UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %d of 187 places round the middle are open floor"), Most);
		return Best;
	}

	/** No creature but those of the take, and no interface. */
	void ClearTheScene(const FRun& Run, UWorld* World)
	{
		for (TActorIterator<ACataclysmEnemyCharacter> Enemy(World); Enemy; ++Enemy)
		{
			if (!Run.Staged.Contains(*Enemy))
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
		// NOR WHAT AN ENEMY THAT DIED DROPPED.
		for (TActorIterator<ACataclysmDroppedItem> Dropped(World); Dropped; ++Dropped)
		{
			Dropped->Destroy();
		}
		// AND WHAT IS PAINTED RATHER THAN BUILT OF WIDGETS: the skill bar, the pools and the damage figures.
		APlayerController* Controller = World->GetFirstPlayerController();
		if (AHUD* Painted = Controller ? Controller->GetHUD() : nullptr)
		{
			Painted->bShowHUD = false;
		}
	}

	/** Puts everybody in their places. */
	bool Stage(FRun& Run, const FTake& Take)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		FApp::SetFixedDeltaTime(1.0 / FramesASecond(Run));
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& Old : Run.Staged)
		{
			if (Old.IsValid())
			{
				Old->Destroy();
			}
		}
		Run.Staged.Reset();
		if (Take.bStartsEmpty)
		{
			for (TActorIterator<ACataclysmMinion> Left(Run.World.Get()); Left; ++Left)
			{
				Left->Destroy();
			}
			for (TActorIterator<ACataclysmRemainsMarker> Left(Run.World.Get()); Left; ++Left)
			{
				Left->Destroy();
			}
			// AND WITHOUT THE AURA OF THE SCENE BEFORE, or this scene's first press of its key would switch it off.
			if (UCataclysmAbilitySystemComponent* Abilities = AbilitiesOf(Player))
			{
				TArray<FGameplayAbilitySpecHandle> StillOn;
				for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
				{
					if (Spec.IsActive() && Cast<UCataclysmAuraSkill>(Spec.Ability))
					{
						StillOn.Add(Spec.Handle);
					}
				}
				for (const FGameplayAbilitySpecHandle& One : StillOn)
				{
					Abilities->CancelAbilityHandle(One);
				}
			}
		}
		if (!LayTheFloor(Run, Take))
		{
			Quit(false, FString::Printf(TEXT("the floor of %s could not be laid"), Take.Name));
			return false;
		}
		const FVector Was = Player.GetActorLocation();
		Player.TeleportTo(Spot(Run, Take.PlayerAt, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
						  FRotator(0.0f, Take.StartsYaw, 0.0f), /*bIsATest=*/false, /*bNoCheck=*/true);
		UCataclysmMovement::NoteRelocatedInstantly(&Player, Was);
		for (const FStand& One : Take.Enemies)
		{
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			// `-CataclysmSkillFilmOwnBodies`: A FOLDER WITHOUT THE BOUGHT BODIES WOULD SHOW GREY CYLINDERS, so a hound stands where one of those would.
			static const bool bOwnBodies = FParse::Param(FCommandLine::Get(), TEXT("CataclysmSkillFilmOwnBodies"));
			UClass* const Kind = !One.Kind ? ACataclysmImpCharacter::StaticClass() : bOwnBodies ? ACataclysmHellhoundCharacter::StaticClass() : One.Kind();
			const float HalfHeight =
				GetDefault<ACataclysmEnemyCharacter>(Kind)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			ACataclysmEnemyCharacter* Enemy = Run.World->SpawnActor<ACataclysmEnemyCharacter>(
				Kind, Spot(Run, One.At, HalfHeight), FRotator(0.0f, One.Yaw, 0.0f), Parameters);
			if (!Enemy)
			{
				Quit(false, TEXT("an enemy could not be made"));
				return false;
			}
			// IT STANDS STILL, DOES NOT DIE UNLESS ITS SCENE SAYS SO AND EVADES NOTHING, so both films of a skill show the same scene.
			if (!One.bHasItsMind)
			{
				Enemy->DetachFromControllerPendingDestroy();
			}
			// AND FALLS ALL THE SAME: without a controller the engine leaves a body that was thrown up hanging in the air.
			Enemy->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			if (Enemy->IsA<ACataclysmAbyssalWardenBossCharacter>() || One.bFloorBoss)
			{
				// A BOSS BY ITS RUNG, as the game mode places it: nothing cuts its head off.
				Enemy->SetRarityStep(ACataclysmEnemyCharacter::FirstBossRarityStep);
			}
			if (One.bFloorBoss)
			{
				// AS MUCH FARTHER FROM THE PLAYER AS ITS RANK HAS MADE IT WIDER, and on the floor at its new height.
				const float Larger = static_cast<float>(Enemy->GetActorScale3D().Z);
				const FVector2D Away = (One.At - Take.PlayerAt).GetSafeNormal();
				Enemy->SetActorLocation(Spot(Run, One.At + Away * Enemy->BodyGrowthCm(), HalfHeight * Larger));
			}
			Enemy->SetHealth(One.Health > 0.0f ? One.Health : 100000000.0f);
			if (UAbilitySystemComponent* Its = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Enemy))
			{
				Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			}
			// AND IT HAS AN ATTACK IN A TAKE IN WHICH IT STRIKES THE PLAYER. A creature gets its attack damage from the dungeon as it is
			// placed there (`ACataclysmDungeonGameMode`, `SetAttackDamage`); one made here has none, and a blow of nothing is no blow:
			// `UCataclysmSkillEffects::ApplyHit` answers nought for a weapon damage of nought. Until 2026-12-31 every `StrikesThePlayer`
			// of every film landed on nothing for that. How much it is does not matter: a blow is sized against the player's health.
			if (Take.Happens.ContainsByPredicate([](const FHappens& One) { return One.Kind == FHappens::EKind::StrikesThePlayer; }))
			{
				Enemy->SetAttackDamage(StagedAttackDamage);
			}
			Run.Staged.Add(Enemy);
		}
		if (UCataclysmAbilitySystemComponent* Abilities = AbilitiesOf(Player))
		{
			// EVERY BLOW IS CRITICAL in a take that says so, and is rolled as in play in the others.
			Set(TEXT("Cataclysm.CritRoll"), Take.Happens.ContainsByPredicate([](const FHappens& One) { return One.Kind == FHappens::EKind::StrikesCritically; })
				? TEXT("0") : TEXT("-1"));
			// ON A HELM AND WITHOUT A DRAWBACK, or none at all, through the game's own equipping.
			if (UCataclysmEquipmentComponent* Worn = Player.GetEquipment())
			{
				FCataclysmItem Off;
				Worn->Unequip(ECataclysmGearSlot::Head, Off);
				// WHAT THE COMMAND LINE PUT ON THE HEAD stays the head piece of every take and carries a take's enchantment or gems: a film of
				// a set of armour showed it without its helm, and every set of 2026-12-31 under the iron one.
				FString GearOn;
				FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmWears="), GearOn, /*bShouldStopOnSeparator=*/false);
				const TArray<CataclysmPlayerFigure::FWornBase> Told = CataclysmPlayerFigure::WornBasesFrom(GearOn, /*Otherwise=*/-1.0f);
				const CataclysmPlayerFigure::FWornBase* const ItsOwnHelm =
					Told.FindByPredicate([](const CataclysmPlayerFigure::FWornBase& One) { return One.Base.ToString().StartsWith(TEXT("Head_")); });
				if (ACataclysmPlayerState* const Its = Player.GetPlayerState<ACataclysmPlayerState>())
				{
					FCataclysmPassiveAllocation Nodes;
					if (Take.Holds)
					{
						Nodes.Add(FName(Take.Holds), 1);
						if (FString(Take.Holds).Contains(TEXT("_capstone_")))
						{
							Nodes.SetChosenOption(FName(Take.Holds), 1);
						}
					}
					Its->SetPassiveAllocation(Nodes, TArray<FName>());
				}
				if (Take.Wears || Take.Suffers || Take.AreaGems > 0 || ItsOwnHelm)
				{
					FCataclysmItem Helm;
					Helm.Base = ItsOwnHelm ? ItsOwnHelm->Base : FName(TEXT("Head_Helm"));
					if (ItsOwnHelm && ItsOwnHelm->Condition >= 0.0f)
					{
						CataclysmPlayerFigure::MakeOfCondition(Helm, ItsOwnHelm->Condition);
					}
					if (Take.Wears || Take.Suffers)
					{
						FCataclysmRolledEnchantment Rolled;
						Rolled.Positive = Take.Wears ? FName(Take.Wears) : NAME_None;
						Rolled.PositiveRoll = Take.WearsRolled;
						Rolled.Negative = Take.Suffers ? FName(Take.Suffers) : NAME_None;
						Helm.Enchantments.Add(Rolled);
						Helm.EnchantmentCount = 1;
						if (Take.AlsoWears)
						{
							FCataclysmRolledEnchantment Second;
							Second.Positive = FName(Take.AlsoWears);
							Second.PositiveRoll = Take.WearsRolled;
							Helm.Enchantments.Add(Second);
							Helm.EnchantmentCount = 2;
						}
					}
					for (int32 Index = 0; Index < Take.AreaGems; ++Index)
					{
						FCataclysmSocket& Socket = Helm.Sockets.AddDefaulted_GetRef();
						Socket.Gem = FName(TEXT("Gem_Of_Area"));
						Socket.GemRarity = ECataclysmRarity::Legendary;
					}
					FCataclysmItem AlsoOff;
					ECataclysmGearSlot Into = ECataclysmGearSlot::Count;
					const ECataclysmEquipResult Result = Worn->Equip(Helm, Off, AlsoOff, Into);
					if (Result != ECataclysmEquipResult::Equipped && Result != ECataclysmEquipResult::Swapped)
					{
						Quit(false, FString::Printf(TEXT("the helm of %s could not be worn"), Take.Name));
						return false;
					}
				}
				Worn->RefreshAttributes(Abilities);
			}
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
			Abilities->SetNumericAttributeBase(
				UCataclysmVitalAttributeSet::GetManaAttribute(),
				Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
			// EVERY BLOW IS BLOCKED in a scene whose enemies strike. `RefreshAttributes` above gives the player's own chance back in the next.
			if (Take.Enemies.ContainsByPredicate([](const FStand& One) { return One.StrikesEvery > 0.0f; }))
			{
				Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 100.0f);
			}
			// THROUGH THE STAT LINE, as worn affixes give it, and not as the attribute's base (2026-12-31): a swing's time is asked of the
			// stat's own lines (`UCataclysmBasicAttack::AttackSpeedAfterSlows`: `StatForSkill`, to which the attribute is only what it
			// answers when it has none), so a base set here need not be the speed the swings have. ONE LINE THAT MULTIPLIES, as large as brings the player's own
			// swings to the wanted number a second; the scene before's is taken back first, so the next scene has the player's own again.
			static int32 SpeedLine = 0;
			if (SpeedLine > 0)
			{
				Abilities->RemoveSkillBuffStatLine(SpeedLine);
				SpeedLine = 0;
			}
			if (Take.HeldAtAttackSpeed > 0.0f)
			{
				const float Own = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Abilities);
				FCataclysmStatModifier Faster;
				Faster.Bucket = ECataclysmStatBucket::More;
				Faster.Source = ECataclysmModifierSource::SkillBuff;
				Faster.Value = Own > 0.0f ? (Take.HeldAtAttackSpeed * Own - 1.0f) * 100.0f : 0.0f;
				SpeedLine = Abilities->AddSkillBuffStatLine(FName(TEXT("attack_speed")), Faster);
				const float Between = UCataclysmBasicAttack::SecondsBetweenSwingsFor(Abilities);
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %s swings %.2f times a second through the stat line (the player's own: %.2f)"), Take.Name,
					   Between > 0.0f ? 1.0f / Between : 0.0f, Own > 0.0f ? 1.0f / Own : 0.0f);
				if (SpeedLine <= 0 || Between <= 0.0f || FMath::Abs(1.0f / Between - Take.HeldAtAttackSpeed) > 0.05f * Take.HeldAtAttackSpeed)
				{
					// SAID, AND THE OLD WAY TAKEN, so that a scene is never slower than it was before this: whoever reads the film reads this line.
					UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: %s does not swing %.1f times a second through the stat line; the attribute's base is set instead"),
						   Take.Name, Take.HeldAtAttackSpeed);
					if (SpeedLine > 0)
					{
						Abilities->RemoveSkillBuffStatLine(SpeedLine);
						SpeedLine = 0;
					}
					Abilities->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackSpeedAttribute(), Take.HeldAtAttackSpeed);
				}
			}
			// NO SKILL COOLS DOWN FROM THE SCENE BEFORE: Break the World's 35 seconds had it refused in the second pass (2026-12-23).
			MakeEverythingReady(*Abilities);
			if (Take.HuskAt && !UCataclysmDetonation::RaiseHuskAt(&Player, Spot(Run, *Take.HuskAt, 90.0f), Take.Seconds + 1.0f))
			{
				// THE OTHER SCENES GO ON without it.
				UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: no husk rose for %s"), Take.Name);
			}
		}
		const TCHAR* const Own = static_cast<EMode>(Run.Mode) == EMode::Before ? TEXT("0") : TEXT("1");
		Set(TEXT("Cataclysm.SkillEffects"), Own);
		Set(TEXT("Cataclysm.SkillMovements"), Own);
		if (USpringArmComponent* Arm = Player.FindComponentByClass<USpringArmComponent>())
		{
			// BY THE GAME'S OWN ZOOM, as the wheel does it: a length written into the boom alone is drawn back at the next tick.
			// `close` is as near as the wheel goes.
			Run.ArmCm = Run.ArmCm > 0.0f ? Run.ArmCm : Player.GetTargetCameraDistance();
			Player.AddCameraZoom(static_cast<EMode>(Run.Mode) == EMode::Close ? 100.0f : -100.0f);
			if (static_cast<EMode>(Run.Mode) != EMode::Close)
			{
				Player.AddCameraZoom((Player.GetTargetCameraDistance() - (Take.CameraCm > 0.0f ? Take.CameraCm : Run.ArmCm)) / 100.0f);
			}
			Run.ArmBeside = Run.ArmBeside.IsSet() ? Run.ArmBeside : Arm->TargetOffset;
			Arm->TargetOffset = *Run.ArmBeside + FVector(Take.CameraBeside, 0.0);
			Arm->TargetArmLength = Player.GetTargetCameraDistance();
		}
		return true;
	}

	/** The skill in this slot, or null. */
	const UCataclysmSkillTemplate* SkillIn(ACataclysmPlayerCharacter& Player, ECataclysmAbilitySlot Slot)
	{
		const UCataclysmAbilitySystemComponent* Abilities = AbilitiesOf(Player);
		for (const FGameplayAbilitySpec& Spec : Abilities ? Abilities->GetActivatableAbilities() : TArray<FGameplayAbilitySpec>())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->Slot == Slot)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/** How far the skill in this slot strikes now, or nought. */
	float ReachOf(ACataclysmPlayerCharacter& Player, ECataclysmAbilitySlot Slot)
	{
		const UCataclysmSkillTemplate* const Skill = SkillIn(Player, Slot);
		return Skill ? Skill->ScaledRadiusCm() : 0.0f;
	}

	/**
	 * How often the held skill was used, how many of its shots flew at once, and how many effects of the type that player skills use lived at once.
	 * THE ENGINE DRAWS NO MORE OF THAT TYPE THAN ITS LIMIT (`tools/generate_effect_types.py`), so a count at the limit says that some were left out,
	 * and not how many. One line at the end of the filmed take.
	 */
	void CountTheThrows(FRun& Run, const FTake& Take, int32 Frame, int32 Last)
	{
		const UCataclysmSkillTemplate* const Skill = Take.Acts.IsEmpty() ? nullptr : SkillIn(*Run.Player, Take.Acts[0].Slot);
		static const TCHAR* const TypesPath = TEXT("/Game/Effects/EffectTypes/FXT_PlayerSkill.FXT_PlayerSkill");
		const UNiagaraEffectType* const Type = LoadObject<UNiagaraEffectType>(nullptr, TypesPath);
		if (!Skill || !Type)
		{
			if (Frame == 0)
			{
				UE_LOG(LogCataclysm, Error, TEXT("SKILL FILM: %s counts nothing: there is no %s"), Take.Name, Skill ? TypesPath : TEXT("skill on its key"));
			}
			return;
		}
		if (Frame == 0)
		{
			Run.LastUseNumber = Skill->UseNumber;
			Run.Throws = Run.MostInTheAir = Run.MostEffects = 0;
		}
		// EACH USE HAS A NUMBER OF ITS OWN, and no swing is as short as a frame.
		if (Skill->UseNumber != Run.LastUseNumber)
		{
			Run.LastUseNumber = Skill->UseNumber;
			++Run.Throws;
		}
		int32 InTheAir = 0;
		for (TActorIterator<ACataclysmProjectile> Shot(Run.World.Get()); Shot; ++Shot)
		{
			InTheAir += !Shot->bFinished && !Shot->IsOnlySeen() && Shot->WasFiredBy(Skill) ? 1 : 0;
		}
		int32 Effects = 0;
		for (TObjectIterator<UNiagaraComponent> Effect; Effect; ++Effect)
		{
			const UNiagaraSystem* const System = Effect->GetWorld() == Run.World.Get() && Effect->IsActive() ? Effect->GetAsset() : nullptr;
			Effects += System && System->GetEffectType() == Type ? 1 : 0;
		}
		Run.MostInTheAir = FMath::Max(Run.MostInTheAir, InTheAir);
		Run.MostEffects = FMath::Max(Run.MostEffects, Effects);
		if (Run.bFilming && Frame == Last - 1)
		{
			UE_LOG(LogCataclysm, Display,
				   TEXT("SKILL FILM: carom held: %d throws in %.1f s, at most %d axes in the air, at most %d skill effects at once of %d allowed (%s, %s)"),
				   Run.Throws, FMath::Min(Take.Acts[0].KeySeconds, Take.Seconds - Take.Acts[0].At), Run.MostInTheAir, Run.MostEffects, Type->GetActiveSystemScalabilitySettings().MaxInstances,
				   Take.Name, ModeNames[Run.Mode]);
		}
	}

	/**
	 * What twelve struck enemies cost that show it in one frame: the time to begin them, and the frames of the half second after against the
	 * half second before. For the sparks of a hammer's blow, and for Emberpierce's fire with its wound.
	 */
	void TimeTwelve(FRun& Run, int32 Frame, int32 ASecond)
	{
		static TArray<float> Game, Card;
		if (Frame == 1 && !GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
		{
			GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
		}
		const TPair<const TCHAR*, int32> Rows[] = {{TEXT("Demonic_Warhammer_Ultimate"), 2 * ASecond}, {TEXT("Demonic_Dagger_Heavy"), 4 * ASecond}};
		const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData();
		for (const TPair<const TCHAR*, int32>& Row : Rows)
		{
			const int32 Since = Frame - Row.Value;
			if (!Times || FMath::Abs(Since) > ASecond / 2)
			{
				continue;
			}
			const FName Skill(Row.Key);
			if (Since == 0)
			{
				const double Before = FPlatformTime::Seconds();
				for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Staged)
				{
					if (One.IsValid())
					{
						FCataclysmVisualPlace Place;
						Place.At = Place.Toward = One->GetActorLocation();
						Place.Body = One.Get();
						FCataclysmSkillVisuals::Play(Run.Player.Get(), Skill, ECataclysmVisualMoment::Hit, TEXT("Demonic"), Place);
						FCataclysmSkillVisuals::BeginWound(*Run.Player, *One, Skill, TEXT("Demonic"), Run.Player->GetActorLocation());
					}
				}
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: %s, %s, %d struck: begun in %.3f ms of the game thread"), Row.Key,
					   Run.bFilming ? TEXT("second") : TEXT("first"), Run.Staged.Num(), (FPlatformTime::Seconds() - Before) * 1000.0);
			}
			// TWO FRAMES LEFT OUT, because the times are those of the frames before.
			if (Since < 0 || Since > 2)
			{
				Game.Add(Times->RawGameThreadTime);
				Card.Add(Times->RawGPUFrameTime[0]);
			}
			if ((Since == -1 || Since == ASecond / 2) && !Game.IsEmpty())
			{
				Game.Sort();
				Card.Sort();
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: %s, %s, %s: median %.3f ms of the game thread, %.3f ms of the graphics card"),
					   Row.Key, Run.bFilming ? TEXT("second") : TEXT("first"), Since < 0 ? TEXT("before") : TEXT("after"), Game[Game.Num() / 2],
					   Card[Card.Num() / 2]);
				Game.Reset();
				Card.Reset();
			}
		}
	}

	/**
	 * Butcher's Bill at its worst: thirty axes' tails in the air, as hot as they get, and twelve enemies struck in one frame. The time to begin
	 * them, the dearest frame of the second they fly, and its median, against the second before. THE AXES THEMSELVES ARE NOT IN IT.
	 */
	void TimeThirty(FRun& Run, int32 Frame, int32 ASecond)
	{
		static TArray<float> Game, Card;
		static TArray<TWeakObjectPtr<AActor>> Flying;
		if (Frame == 1 && !GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
		{
			GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
		}
		const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData();
		const int32 Since = Frame - 2 * ASecond;
		if (!Times || FMath::Abs(Since) > ASecond)
		{
			return;
		}
		const FName Bill(TEXT("Demonic_Axe_Ultimate"));
		const auto Where = [&Run, ASecond](int32 Index, int32 At)
		{
			// ROUND THE USER at the speed they are thrown with, 20 metres a second.
			const double Far = 250.0 + 25.0 * Index;
			const double Angle = Index * 0.7 + 2000.0 / Far * At / ASecond;
			return FTransform(FRotator(0.0, FMath::RadiansToDegrees(Angle) + 90.0, 0.0), Run.Middle + FVector(Far * FMath::Cos(Angle), Far * FMath::Sin(Angle), 100.0));
		};
		if (Since == 0)
		{
			for (int32 Index = 0; Index < 30; ++Index)
			{
				if (AActor* const Axe = Run.World->SpawnActor<AActor>())
				{
					USceneComponent* const Root = NewObject<USceneComponent>(Axe);
					Axe->SetRootComponent(Root);
					Root->RegisterComponent();
					Axe->SetActorTransform(Where(Index, 0));
					Flying.Add(Axe);
				}
			}
			const double Before = FPlatformTime::Seconds();
			for (const TWeakObjectPtr<AActor>& Axe : Flying)
			{
				FCataclysmSkillVisuals::SetStrength(FCataclysmSkillVisuals::BeginFlight(Run.Player.Get(), *Axe, Bill, TEXT("Demonic"), 100.0f), 1.0f);
			}
			for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Staged)
			{
				if (One.IsValid())
				{
					FCataclysmVisualPlace Place;
					Place.At = Place.Toward = One->GetActorLocation();
					Place.Body = One.Get();
					FCataclysmSkillVisuals::Play(Run.Player.Get(), Bill, ECataclysmVisualMoment::Hit, TEXT("Demonic"), Place);
					FCataclysmSkillVisuals::BeginWound(*Run.Player, *One, Bill, TEXT("Demonic"), Run.Player->GetActorLocation());
				}
			}
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: Butcher's Bill, %s, %d axes and %d struck: begun in %.3f ms of the game thread"),
				   Run.bFilming ? TEXT("second") : TEXT("first"), Flying.Num(), Run.Staged.Num(), (FPlatformTime::Seconds() - Before) * 1000.0);
		}
		for (int32 Index = 0; Index < Flying.Num(); ++Index)
		{
			if (Flying[Index].IsValid())
			{
				Flying[Index]->SetActorTransform(Where(Index, Since));
			}
		}
		Game.Add(Times->RawGameThreadTime);
		Card.Add(Times->RawGPUFrameTime[0]);
		if (Since == -1 || Since == ASecond)
		{
			Game.Sort();
			Card.Sort();
			UE_LOG(LogCataclysm, Display,
				   TEXT("SKILL FILM COST: Butcher's Bill, %s, %s: game thread median %.3f ms, worst %.3f ms; graphics card median %.3f ms, worst %.3f ms"),
				   Run.bFilming ? TEXT("second") : TEXT("first"), Since < 0 ? TEXT("before") : TEXT("after"), Game[Game.Num() / 2], Game.Last(),
				   Card[Card.Num() / 2], Card.Last());
			Game.Reset();
			Card.Reset();
		}
		if (Since == ASecond)
		{
			for (const TWeakObjectPtr<AActor>& Axe : Flying)
			{
				if (Axe.IsValid())
				{
					Axe->Destroy();
				}
			}
			Flying.Reset();
		}
	}

	/** The middle one of the five frames round `At`, so that one slow frame is not taken for the skill's. */
	float MiddleOfFive(const TArray<float>& All, int32 At)
	{
		TArray<float> Five;
		for (int32 Index = FMath::Max(0, At - 2); Index <= FMath::Min(All.Num() - 1, At + 2); ++Index)
		{
			Five.Add(All[Index]);
		}
		Five.Sort();
		return Five.IsEmpty() ? 0.0f : Five[Five.Num() / 2];
	}

	/**
	 * What a take costs at its worst moment, against the same scene in the half second before it begins. THE WORST FIVE FRAMES IN A ROW and
	 * not a median of the whole: a skill's first moment is short and the dearest. Written once, in the round that would be filmed.
	 */
	void TimeATake(FRun& Run, const FTake& Take, int32 Frame, int32 Last, int32 ASecond)
	{
		if (Run.Frame == 0)
		{
			Run.GpuMs.Reset();
			Run.GameMs.Reset();
			if (!GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
			{
				GEngine->Exec(Run.World.Get(), TEXT("stat unit"));
			}
		}
		const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData();
		Run.GpuMs.Add(Times ? Times->RawGPUFrameTime[0] : 0.0f);
		Run.GameMs.Add(Times ? Times->RawGameThreadTime : 0.0f);
		if (Frame != Last - 1 || !Run.bFilming)
		{
			return;
		}
		// THE QUIET SCENE: the second half of the settling, before any key is pressed.
		const int32 Began = ASecond / 2;
		for (const TPair<const TCHAR*, const TArray<float>*>& One :
			 {TPair<const TCHAR*, const TArray<float>*>(TEXT("graphics card"), &Run.GpuMs), TPair<const TCHAR*, const TArray<float>*>(TEXT("game thread"), &Run.GameMs)})
		{
			TArray<float> Quiet(One.Value->GetData() + Began / 2, Began - Began / 2);
			Quiet.Sort();
			const float Still = Quiet[Quiet.Num() / 2];
			int32 Worst = Began;
			float Single = 0.0f;
			for (int32 At = Began; At < One.Value->Num(); ++At)
			{
				Single = FMath::Max(Single, (*One.Value)[At]);
				Worst = MiddleOfFive(*One.Value, At) > MiddleOfFive(*One.Value, Worst) ? At : Worst;
			}
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: %s, %s, %s: %.3f ms more at its worst, %.2f s in; %.3f ms before it; one frame at most %.3f ms"),
				   Take.Name, ModeNames[Run.Mode], One.Key, MiddleOfFive(*One.Value, Worst) - Still, static_cast<float>(Worst - Began) / ASecond, Still,
				   Single);
		}
	}

	ACataclysmEnemyCharacter* NearestStaged(const FRun& Run, const FVector& From)
	{
		ACataclysmEnemyCharacter* Nearest = nullptr;
		for (const TWeakObjectPtr<ACataclysmEnemyCharacter>& One : Run.Staged)
		{
			if (One.IsValid() && !UCataclysmSkillEffects::IsDead(One.Get())
				&& (!Nearest || FVector::DistSquared2D(One->GetActorLocation(), From)
									< FVector::DistSquared2D(Nearest->GetActorLocation(), From)))
			{
				Nearest = One.Get();
			}
		}
		return Nearest;
	}

	void Do(FRun& Run, const FTake& Take, float Seconds)
	{
		ACataclysmPlayerCharacter& Player = *Run.Player;
		ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(Player.GetController());
		UCataclysmAbilitySystemComponent* Abilities = AbilitiesOf(Player);
		if (!Controller || !Abilities)
		{
			return;
		}
		const auto Now = [Seconds, Half = 0.5f / FramesASecond(Run)](float At) { return FMath::Abs(Seconds - At) <= Half; };
		for (const FAct& Act : Take.Acts)
		{
			const FVector Point = Spot(Run, Act.Where, 0.0f);
			if (Act.Slot == ECataclysmAbilitySlot::None)
			{
				if (Act.WalkSeconds <= 0.0f && Now(Act.At))
				{
					Controller->PointCursorForTest(nullptr, Point);
				}
				if (Seconds >= Act.At && Seconds < Act.At + Act.WalkSeconds)
				{
					Player.AddMovementInput((Point - Player.GetActorLocation()).GetSafeNormal2D());
				}
				continue;
			}
			if (Now(Act.At))
			{
				ACataclysmEnemyCharacter* Enemy = NearestStaged(Run, Player.GetActorLocation());
				const bool bSwings = Act.Slot == ECataclysmAbilitySlot::BasicAttack;
				Controller->PointCursorForTest(
					bSwings || Act.Slot == ECataclysmAbilitySlot::Heavy ? Enemy : nullptr, Point);
				// WHETHER THE GAME BEGAN THE SWING IS SAID: a press it refuses (no weapon, nothing in reach, another skill in use) shows nothing.
				bool bSwung = false;
				if (bSwings)
				{
					bSwung = Controller->TrySwingAtForTest(Enemy);
					Run.Uses += bSwung ? 1 : 0;
				}
				else
				{
					Abilities->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Act.Slot));
				}
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM ACT: %s, %s, slot %d at %.2f s, the player at %s%s"), Take.Name,
					   ModeNames[Run.Mode], static_cast<int32>(Act.Slot), Seconds,
					   *(Player.GetActorLocation() - Run.Middle).ToCompactString(), !bSwings ? TEXT("") : bSwung ? TEXT(", the swing began") : TEXT(", THE SWING WAS REFUSED"));
			}
			else if (Now(Act.At + Act.KeySeconds) && Act.Slot != ECataclysmAbilitySlot::BasicAttack)
			{
				Abilities->AbilityInputTagReleased(CataclysmAbilitySlots::Tag(Act.Slot));
			}
			else if (Take.HeldAtAttackSpeed > 0.0f && Seconds > Act.At && Seconds < Act.At + Act.KeySeconds)
			{
				// AS THE GAME'S OWN BINDING DOES on every frame a key is down.
				Abilities->AbilityInputTagPressed(CataclysmAbilitySlots::Tag(Act.Slot));
				Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(),
												   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxManaAttribute()));
			}
		}
		for (const FHappens& One : Take.Happens)
		{
			if (One.Kind == FHappens::EKind::TurnsOnce && Seconds >= One.At && Seconds < One.At + One.Much)
			{
				Player.AddActorWorldRotation(FRotator(0.0, 360.0 / (One.Much * FramesASecond(Run)), 0.0));
			}
			if (One.Kind == FHappens::EKind::WalksTo && Seconds >= One.At && Seconds < One.At + One.Much && Run.Staged.IsValidIndex(One.Enemy) && Run.Staged[One.Enemy].IsValid())
			{
				ACataclysmEnemyCharacter* const Walks = Run.Staged[One.Enemy].Get();
				const FVector Left = (Run.Middle + FVector(One.Where, 0.0) - Walks->GetActorLocation()) * FVector(1.0, 1.0, 0.0);
				Walks->SetActorRotation(Left.IsNearlyZero() ? Walks->GetActorRotation() : Left.Rotation());
				UCataclysmMovement::MoveWithoutSticking(Walks, Left.GetClampedToMaxSize(500.0 / FramesASecond(Run)));
			}
			if (!Now(One.At))
			{
				continue;
			}
			ACataclysmEnemyCharacter* const Enemy = Run.Staged.IsValidIndex(One.Enemy) ? Run.Staged[One.Enemy].Get() : nullptr;
			UAbilitySystemComponent* const Its = Enemy ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Enemy) : nullptr;
			const float Whole = Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
			if (One.Kind == FHappens::EKind::Weakened && Its)
			{
				Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 1.0f);
			}
			else if (One.Kind == FHappens::EKind::Burns && Enemy)
			{
				UCataclysmSkillEffects::ApplyBurn(&Player, Enemy, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
			}
			else if (One.Kind == FHappens::EKind::HasLeft && Its)
			{
				Its->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											 One.Much * Its->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
			}
			else if (One.Kind == FHappens::EKind::IsCursed && Enemy)
			{
				UCataclysmSkillEffects::ApplyNamedEffect(&Player, Enemy, UCataclysmSkillShapes::StatusTagFor(TEXT("Shred")), 10.0f, 10.0f, TEXT("Demonic"));
			}
			else if (One.Kind == FHappens::EKind::Shoots && Enemy)
			{
				ACataclysmProjectile::Fire(Enemy, Enemy->GetActorLocation(), Player.GetActorLocation(), /*InRadiusCm=*/30.0f, /*InSpeed=*/1200.0f,
										   /*InPierce=*/0, /*bInReturns=*/false, /*InDamagePercent=*/1.0f, FGameplayTagContainer(), /*bInBurns=*/false);
			}
			else if (One.Kind == FHappens::EKind::TheFloorBurns && Enemy)
			{
				const FVector There = Enemy->GetActorLocation();
				ACataclysmGroundZone::SpawnAlong(Enemy, There - FVector(0.0, 450.0, 0.0), There + FVector(0.0, 450.0, 0.0), 150.0f, One.Much, 0.01f, false, TEXT("Demonic"));
			}
			else if (One.Kind == FHappens::EKind::ThePlayersFloorBurns && Enemy)
			{
				ACataclysmGroundZone::Spawn(&Player, Enemy->GetActorLocation(), 200.0f, One.Much, 0.01f, TEXT("Demonic"));
			}
			else if (One.Kind == FHappens::EKind::AFloorHurts && Run.Staged.IsValidIndex(0) && Run.Staged[0].IsValid())
			{
				ACataclysmEnemyCharacter* const First = Run.Staged[0].Get();
				const ECataclysmFloorKind Kind = static_cast<ECataclysmFloorKind>(One.Which);
				const FVector There = Run.Middle + FVector(One.Where, 0.0);
				const bool bPlayers = Kind == ECataclysmFloorKind::Threads || Kind == ECataclysmFloorKind::Frost || Kind == ECataclysmFloorKind::Iron;
				const TCHAR* const Type = Kind == ECataclysmFloorKind::Iron ? TEXT("War")
					: Kind == ECataclysmFloorKind::Frost || Kind == ECataclysmFloorKind::Grave ? TEXT("Death") : TEXT("Void");
				const FName Was = First->DamageType;
				// A WEDGE HAS NO TYPE OF ITS OWN and takes its owner's.
				First->DamageType = FName(Type);
				ACataclysmGroundZone* const Laid = Kind == ECataclysmFloorKind::Flesh
					? ACataclysmGroundZone::SpawnWedge(First, There, FVector(0.0, 1.0, 0.0), 1800.0f, 36.0f, One.Much, 0.01f)
					: ACataclysmGroundZone::Spawn(bPlayers ? static_cast<AActor*>(&Player) : First, There,
												  bPlayers || Kind == ECataclysmFloorKind::Rift ? 200.0f : 300.0f, One.Much, 0.01f, Type);
				if (Laid && !bPlayers)
				{
					Laid->SetActorRotation(FRotator(0.0, 90.0, 0.0));
					Laid->LieAs(Kind);
				}
				First->DamageType = Was;
			}
			else if (One.Kind == FHappens::EKind::IsAnnounced && Enemy)
			{
				ACataclysmTelegraphMarker::ShowCircle(Enemy, Enemy->GetActorLocation(), 250.0f, One.Much);
			}
			else if (One.Kind == FHappens::EKind::EverythingIsReady)
			{
				MakeEverythingReady(*Abilities);
			}
			else if (One.Kind == FHappens::EKind::StrikesThePlayer && Its)
			{
				// WHETHER THE BLOW WAS DEALT IS SAID: in the film of 2026-12-31 no blow of this kind reached the player and nothing in the log said so.
				const float Attack = UCataclysmSkillEffects::WeaponDamageOf(Its);
				const float Sent = UCataclysmSkillEffects::ApplyHit(Enemy, &Player, 100.0f * One.Much * Whole / FMath::Max(1.0f, Attack));
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %s, %s struck the player at %.2f s for %.0f (its attack damage is %.1f): %s"), Take.Name, *Enemy->GetName(), Seconds,
					   One.Much * Whole, Attack, Sent > 0.0f ? *FString::Printf(TEXT("%.0f were sent, before what the player's defences take"), Sent) : TEXT("THE BLOW LANDED ON NOTHING"));
			}
			else if (One.Kind == FHappens::EKind::PlayerHasLeft)
			{
				Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Whole * One.Much);
			}
			else if (One.Kind == FHappens::EKind::PlayerIsKilled)
			{
				// THE GAME'S OWN DEATH BY A WRITE TO HEALTH, as a health cost that empties it is: the fall, the three seconds and the return
				// are the player's own (`ACataclysmPlayerCharacter::HandleDeath`, `Revive`). One a blow has killed already stays dead.
				if (!UCataclysmSkillEffects::IsDead(&Player))
				{
					Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 0.0f);
				}
				if (!UCataclysmSkillEffects::IsDead(&Player))
				{
					Quit(false, FString::Printf(TEXT("%s: the player did not die at %.2f s, with %.0f health"), Take.Name, Seconds,
												Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())));
					return;
				}
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %s, the player died at %.2f s"), Take.Name, Seconds);
			}
			else if (One.Kind == FHappens::EKind::WearsInstead)
			{
				// BOTH HANDS EMPTIED FIRST, as the player does it in the inventory: a two-handed weapon gives way to a one-handed one and back.
				UCataclysmEquipmentComponent& Hands = *Player.GetEquipment();
				FCataclysmItem Off, AlsoOff;
				Hands.Unequip(ECataclysmGearSlot::Weapon1, Off);
				Hands.Unequip(ECataclysmGearSlot::Weapon2, Off);
				if (One.What)
				{
					FString Type = TEXT("Demonic");
					FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmType="), Type);
					FCataclysmItem Instead;
					Instead.Base = FName(*(FString(TEXT("Weapon_")) + One.What));
					Instead.DamageTypes = {FName(*Type)};
					// AS WELL KEPT AS THE ONE IT BEGAN WITH: on 2027-01-02 four films of four qualities showed one and the same.
					if (float Kept = 0.0f; FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmKept="), Kept))
					{
						CataclysmPlayerFigure::MakeOfCondition(Instead, Kept);
					}
					Hands.EquipInto(Instead, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
				}
				Player.RefreshWeaponMeshes();
				const FCataclysmItem* const Holds = Hands.EquippedAt(ECataclysmGearSlot::Weapon1);
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %s, the player holds %s from %.2f s, kept at %.2f"), Take.Name, One.What ? One.What : TEXT("nothing"), Seconds,
					   Holds ? CataclysmPlayerFigure::ConditionOfItem(*Holds) : 0.0f);
			}
			else if (One.Kind == FHappens::EKind::TakesTheStairs)
			{
				ACataclysmDungeonGameMode* const Dungeon = ACataclysmDungeonGameMode::InWorld(Run.World.Get());
				const bool bWentDown = Dungeon && Dungeon->GoDownOneFloor(&Player) && Dungeon->CurrentFloor;
				if (bWentDown)
				{
					// EVERYTHING AFTER THIS STANDS ON THE NEW FLOOR: the scenes' places are counted from its open ground.
					Run.Middle = OpenGround(*Dungeon->CurrentFloor);
				}
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: %s, the player %s at %.2f s"), Take.Name,
					   bWentDown ? TEXT("took the stairs") : TEXT("COULD NOT TAKE THE STAIRS"), Seconds);
			}
		}
		for (int32 Index = 0; Index < Take.Enemies.Num() && Index < Run.Staged.Num(); ++Index)
		{
			const float Every = Take.Enemies[Index].StrikesEvery;
			ACataclysmEnemyCharacter* const Striker = Run.Staged[Index].Get();
			// WHERE IT STOOD IS WHAT ITS WALK IS MEASURED FROM, so one that a trap drags off does not set out again.
			const FStand& Stood = Take.Enemies[Index];
			if (Striker && Stood.Walks > 0.0f && Seconds >= Stood.WalksFrom
				&& FVector::Dist2D(Striker->GetActorLocation(), Spot(Run, Stood.At, 0.0f)) < Stood.Walks)
			{
				Striker->AddMovementInput(FRotator(0.0f, Stood.Yaw, 0.0f).Vector(), 1.0f, /*bForce=*/true);
			}
			if (Every <= 0.0f || !Striker)
			{
				continue;
			}
			// WHAT GETS THROUGH A BLOCK never kills the player.
			Abilities->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
											   Abilities->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
			const int32 Blow = FMath::RoundToInt32(Seconds / Every);
			if (Blow > 0 && Now(Every * Blow))
			{
				// ONE WHOSE ORDINARY ATTACK IS A SHOT, such as the Archer, lets that go: its melee blow does nothing.
				const TArray<FCataclysmEnemyAbility> Its = Striker->EnemyAbilities();
				if (Its.IsValidIndex(0) && Its[0].bIsBasicAttack)
				{
					Striker->UseEnemyAbility(0, &Player, Player.GetActorLocation());
				}
				else
				{
					Striker->AttackTarget(&Player);
				}
			}
		}
		if (static_cast<EMode>(Run.Mode) == EMode::Warned && Now(0.1f))
		{
			ACataclysmTelegraphMarker::ShowCircle(Run.Staged[0].Get(), Spot(Run, Take.WarningAt, 0.0f), 300.0f,
												  Take.Seconds - 0.2f);
		}
	}

	int32 FirstMode(const FRun& Run)
	{
		int32 First = 0;
		while (!Run.bWanted[First])
		{
			++First;
		}
		return First;
	}

	/** Goes on to the next mode, take or round. False when there is none. */
	bool Next(FRun& Run)
	{
		Run.Frame = 0;
		while (++Run.Mode < static_cast<int32>(EMode::Count))
		{
			if (Run.bWanted[Run.Mode])
			{
				return true;
			}
		}
		Run.Mode = FirstMode(Run);
		if (++Run.Take < Run.Takes.Num())
		{
			return true;
		}
		Run.Take = 0;
		const bool bWasFilming = Run.bFilming;
		Run.bFilming = true;
		return !bWasFilming;
	}

	/** Puts this row of this weapon on its key, or ends the film. */
	/**
	 * THE PLAYER IN PLAY, for a film of a figure that wears a look (`-CataclysmSkillFilmLook=`): what one sees of one's own character
	 * in the game, in the order one sees it most. It stands for two seconds and turns once on the spot, runs round a square, strikes
	 * three times and uses its Heavy, is struck twice, takes another weapon and strikes with it, strikes with its fists, takes its
	 * own weapon again; then it is killed, lies, comes back at the dungeon's entrance, walks and takes the stairs. `in_play_near` is
	 * the same up to the death with the camera as near as the wheel brings it. Three Imps stand in front of it, which are our own
	 * and do not die.
	 *
	 * THE FISTS ARE BURIED FIRE'S. With nothing in its hands the game gives the player no basic attack at all. It strikes with empty
	 * hands in one case: while its Greatsword stands in the ground (the Demonic Greatsword's Special, `bDisarmsUntilRecalled`). So
	 * whichever of the two weapons is the Greatsword is driven into the ground, the player strikes twice, and a second press pulls
	 * it free.
	 *
	 * THE DEATH IS THE GAME'S: health is brought to a fiftieth, an Imp strikes for five times the whole, and the health is then
	 * written to nought, which kills whatever the blow did. The film fails if the player is not dead after that.
	 */
	TArray<FTake> InPlay(const FString& Weapon)
	{
		using ESlot = ECataclysmAbilitySlot;
		using EKind = FHappens::EKind;
		using FAt = FVector2D;
		// THE NAMES LIVE AS LONG AS THE FILM: a scene holds them as pointers.
		static FString Own;
		Own = Weapon;
		const bool bOwnIsTheGreatsword = Weapon.Equals(TEXT("Greatsword"));
		const TCHAR* const Other = bOwnIsTheGreatsword ? TEXT("Sword") : TEXT("Greatsword");
		// WHEN IT TAKES THE OTHER WEAPON, WHEN THE GREATSWORD GOES INTO THE GROUND, and when it has its own weapon again.
		const float OtherAt = bOwnIsTheGreatsword ? 15.4f : 12.1f;
		const float PlantsAt = bOwnIsTheGreatsword ? 12.0f : 14.2f;
		const float OwnAgainAt = 17.4f;
		FTake Whole;
		Whole.Name = TEXT("in_play");
		Whole.Seconds = 25.5f;
		Whole.bStartsEmpty = true;
		Whole.Enemies = {FStand{FAt(0.0, 150.0), -90.0f}, FStand{FAt(-160.0, 170.0), -90.0f}, FStand{FAt(160.0, 170.0), -90.0f}};
		Whole.Acts = {
			// ROUND A SQUARE AND BACK TO WHERE IT STOOD: each side one heading, so the turns are the body's own.
			FAct{4.0f, ESlot::None, FAt(-4000.0, 0.0), 0.6f}, FAct{4.6f, ESlot::None, FAt(0.0, -4000.0), 0.6f},
			FAct{5.2f, ESlot::None, FAt(4000.0, 0.0), 1.2f}, FAct{6.4f, ESlot::None, FAt(0.0, 4000.0), 0.6f},
			FAct{7.0f, ESlot::None, FAt(-4000.0, 0.0), 0.6f},
			FAct{7.8f, ESlot::BasicAttack}, FAct{8.6f, ESlot::BasicAttack}, FAct{9.4f, ESlot::BasicAttack}, FAct{10.2f, ESlot::Heavy},
			// WITH THE OTHER WEAPON,
			FAct{OtherAt + 0.5f, ESlot::BasicAttack}, FAct{OtherAt + 1.3f, ESlot::BasicAttack},
			// WITH THE FISTS while the Greatsword stands in the ground, and the second press that pulls it free,
			FAct{PlantsAt, ESlot::Special, FAt(0.0, 150.0)}, FAct{PlantsAt + 1.0f, ESlot::BasicAttack}, FAct{PlantsAt + 1.8f, ESlot::BasicAttack},
			FAct{PlantsAt + 2.6f, ESlot::Special, FAt(0.0, 150.0)},
			// and what comes after the death.
			FAct{21.6f, ESlot::None, FAt(4000.0, 0.0), 1.0f}, FAct{23.6f, ESlot::None, FAt(0.0, 4000.0), 1.0f}};
		const auto Happens = [](const float At, const EKind Kind, const int32 Enemy = INDEX_NONE, const float Much = 0.0f, const TCHAR* const What = nullptr)
		{
			FHappens One;
			One.At = At;
			One.Kind = Kind;
			One.Enemy = Enemy;
			One.Much = Much;
			One.What = What;
			return One;
		};
		Whole.Happens = {Happens(0.1f, EKind::EverythingIsReady), Happens(2.0f, EKind::TurnsOnce, INDEX_NONE, 2.0f),
						 Happens(11.0f, EKind::StrikesThePlayer, 0, 0.2f), Happens(11.5f, EKind::StrikesThePlayer, 1, 0.2f),
						 Happens(OtherAt, EKind::WearsInstead, INDEX_NONE, 0.0f, Other), Happens(OwnAgainAt, EKind::WearsInstead, INDEX_NONE, 0.0f, *Own),
						 // KILLED: more than it has, and then the health itself. It lies for the game's own three seconds and comes back by itself.
						 Happens(17.8f, EKind::PlayerHasLeft, INDEX_NONE, 0.02f), Happens(17.9f, EKind::StrikesThePlayer, 0, 5.0f),
						 Happens(18.0f, EKind::PlayerIsKilled), Happens(22.8f, EKind::TakesTheStairs)};
		FTake Near = Whole;
		Near.Name = TEXT("in_play_near");
		Near.Seconds = 17.7f;
		Near.CameraCm = 1.0f;
		return {Whole, Near};
	}

	/**
	 * The look `-CataclysmSkillFilmLook=` names, as `Face,HeightCm,Weight,Muscle,Hair,HairColour,Beard,SkinTone,EyeColour` (a beard
	 * left empty is none; a face whose name begins with Woman is a woman's). False when it does not have those nine.
	 */
	bool LookAsked(const FString& Asked, FCataclysmCharacterLook& OutLook)
	{
		TArray<FString> Its;
		Asked.ParseIntoArray(Its, TEXT(","), /*InCullEmpty=*/false);
		if (Its.Num() != 9)
		{
			return false;
		}
		OutLook = FCataclysmCharacterLook::DefaultFor(Its[0].StartsWith(TEXT("Woman")));
		OutLook.Face = FName(*Its[0]);
		OutLook.HeightCm = FCString::Atoi(*Its[1]);
		OutLook.Weight = FCString::Atof(*Its[2]);
		OutLook.Muscle = FCString::Atof(*Its[3]);
		OutLook.Hair = Its[4].IsEmpty() ? NAME_None : FName(*Its[4]);
		OutLook.HairColour = FName(*Its[5]);
		OutLook.Beard = Its[6].IsEmpty() ? NAME_None : FName(*Its[6]);
		OutLook.SkinTone = FName(*Its[7]);
		OutLook.EyeColour = FName(*Its[8]);
		return true;
	}

	bool Assign(ACataclysmPlayerState& State, ECataclysmAbilitySlot Slot, const FString& Row)
	{
		FString Refused;
		if (!State.AssignSkill(Slot, FName(*Row), Refused))
		{
			Quit(false, FString::Printf(TEXT("%s was refused: %s"), *Row, *Refused));
			return false;
		}
		return true;
	}

	bool Begin(FRun& Run, UWorld& World, ACataclysmDungeonGameMode& GameMode, ACataclysmPlayerCharacter& Player)
	{
		Run.World = &World;
		Run.Player = &Player;
		ACataclysmPlayerState* State = Player.GetPlayerState<ACataclysmPlayerState>();
		FString Weapon = TEXT("Dagger");
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmWeapon="), Weapon);
		FString Type = TEXT("Demonic");
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmType="), Type);
		for (const TPair<FString, FMakeTakes>& One : TakesByType())
		{
			if (One.Key == Type)
			{
				Run.Takes.Append(One.Value(Weapon));
			}
		}
		if (Run.Takes.IsEmpty())
		{
			Quit(false, FString::Printf(TEXT("there are no scenes of the %s %s"), *Type, *Weapon));
			return false;
		}
		FString Refused;
		if (!State
			|| !State->ChooseAtCreation(UCataclysmWeaponSkills::LoadGeneratedTable(), UCataclysmItemModifiers::LoadBaseTable(),
										*Weapon, *Type, Refused)
			|| !Player.ApplyCreationChoice())
		{
			Quit(false, FString::Printf(TEXT("the %s %s was refused: %s"), *Type, *Weapon, *Refused));
			return false;
		}
		// A FIGURE THAT WEARS A LOOK, and the scenes of it in play after the weapon's own.
		FString Person;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmLook="), Person, /*bShouldStopOnSeparator=*/false))
		{
			FCataclysmCharacterLook Look;
			if (!LookAsked(Person, Look))
			{
				Quit(false, FString::Printf(TEXT("the look %s is not nine values"), *Person));
				return false;
			}
			State->SetLook(Look);
			Run.Takes.Append(InPlay(Weapon));
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: the player wears the look %s, and its body is %s"), *Person,
				   *GetNameSafe(Player.GetMesh() ? Player.GetMesh()->GetSkeletalMeshAsset() : nullptr));
		}
		// WHAT THE FIGURE HAS ON (`-CataclysmSkillFilmWears=Head_Helm,Chest_Cuirass`): item bases, each put on as the bag puts it on.
		// `Head_Helm@0.5` is a helm of the quality that is drawn that well kept (`CataclysmPlayerFigure::ConditionFor`); without an `@` as it is made.
		FString GearOn;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmWears="), GearOn, /*bShouldStopOnSeparator=*/false))
		{
			for (const CataclysmPlayerFigure::FWornBase& One : CataclysmPlayerFigure::WornBasesFrom(GearOn, /*Otherwise=*/-1.0f))
			{
				FCataclysmItem Piece;
				Piece.Base = One.Base;
				if (One.Condition >= 0.0f)
				{
					CataclysmPlayerFigure::MakeOfCondition(Piece, One.Condition);
				}
				FCataclysmItem Off;
				FCataclysmItem AlsoOff;
				ECataclysmGearSlot Into;
				const ECataclysmEquipResult Went = Player.GetEquipment()->Equip(Piece, Off, AlsoOff, Into);
				if (Went != ECataclysmEquipResult::Equipped && Went != ECataclysmEquipResult::Swapped)
				{
					Quit(false, FString::Printf(TEXT("the %s could not be put on"), *One.Base.ToString()));
					return false;
				}
			}
			FString Seen;
			for (int32 Slot = 0; Slot < static_cast<int32>(CataclysmPlayerFigure::EWornSlot::Count); ++Slot)
			{
				const USkeletalMeshComponent* const Worn = Player.GetMesh() ? CataclysmPlayerFigure::WornIn(Player, *Player.GetMesh(), static_cast<CataclysmPlayerFigure::EWornSlot>(Slot)) : nullptr;
				Seen += FString::Printf(TEXT(" %s;"), Worn ? *GetNameSafe(Worn->GetSkeletalMeshAsset()) : TEXT("-"));
			}
			UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: the player has %s on, and the figure wears:%s"), *GearOn, *Seen);
		}
		// A SECOND DAGGER, to see the left hand strike.
		if (FParse::Param(FCommandLine::Get(), TEXT("CataclysmSkillFilmTwoDaggers")))
		{
			FCataclysmItem Second;
			Second.Base = FName(TEXT("Weapon_Dagger"));
			Second.DamageTypes = {FName(*Type)};
			FCataclysmItem Off;
			FCataclysmItem AlsoOff;
			ECataclysmGearSlot Into;
			Player.GetEquipment()->Equip(Second, Off, AlsoOff, Into);
			Player.RefreshWeaponMeshes();
		}
		// HOW WELL KEPT THE WEAPONS IT BEGAN WITH ARE (`-CataclysmSkillFilmKept=0.5`), by making each of the quality that is drawn so.
		if (float Kept = 0.0f; FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmKept="), Kept))
		{
			for (const ECataclysmGearSlot Slot : {ECataclysmGearSlot::Weapon1, ECataclysmGearSlot::Weapon2})
			{
				if (const FCataclysmItem* const Held = Player.GetEquipment()->EquippedAt(Slot))
				{
					FCataclysmItem Its = *Held;
					CataclysmPlayerFigure::MakeOfCondition(Its, Kept);
					const bool bMade = Player.GetEquipment()->ReplaceEquippedAt(Slot, Its);
					UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM: the %s is kept at %.2f: %s"), *Its.Base.ToString(), CataclysmPlayerFigure::ConditionOfItem(Its), bMade ? TEXT("yes") : TEXT("NO"));
				}
			}
		}
		// ANOTHER WEAPON IN THE RIGHT HAND, and the one of the scenes in the left: a shield is seldom worn alone, and one weapon alone is
		// drawn in the right.
		FString RightHand;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmRightHand="), RightHand))
		{
			UCataclysmEquipmentComponent& Hands = *Player.GetEquipment();
			FCataclysmItem Its, Off, AlsoOff, Right;
			Right.Base = FName(*(TEXT("Weapon_") + RightHand));
			Right.DamageTypes = {FName(*Type)};
			const bool bTaken = Hands.Unequip(ECataclysmGearSlot::Weapon1, Its) || Hands.Unequip(ECataclysmGearSlot::Weapon2, Its);
			const auto Wears = [&Hands, &Off, &AlsoOff](const FCataclysmItem& One, ECataclysmGearSlot Slot)
			{
				Hands.EquipInto(One, Slot, Off, AlsoOff);
				const FCataclysmItem* const Worn = Hands.EquippedAt(Slot);
				return Worn && Worn->Base == One.Base;
			};
			if (!bTaken || !Wears(Right, ECataclysmGearSlot::Weapon1) || !Wears(Its, ECataclysmGearSlot::Weapon2))
			{
				Quit(false, FString::Printf(TEXT("the %s could not be worn beside the %s"), *RightHand, *Weapon));
				return false;
			}
			Player.RefreshWeaponMeshes();
		}
		const TPair<ECataclysmAbilitySlot, const TCHAR*> Keys[] = {
			{ECataclysmAbilitySlot::Heavy, TEXT("Heavy")},		 {ECataclysmAbilitySlot::Special, TEXT("Special")},
			{ECataclysmAbilitySlot::Support, TEXT("Support")},	 {ECataclysmAbilitySlot::Ultimate, TEXT("Ultimate")},
			{ECataclysmAbilitySlot::Movement, TEXT("Movement")},
		};
		for (const TPair<ECataclysmAbilitySlot, const TCHAR*>& Key : Keys)
		{
			if (!Assign(*State, Key.Key, FString::Printf(TEXT("%s_%s_%s"), *Type, *Weapon, Key.Value)))
			{
				return false;
			}
		}
		Run.Middle = OpenGround(*GameMode.CurrentFloor);
		ACataclysmDungeonFloor& Floor = *GameMode.CurrentFloor;
		Dress(TEXT("-CataclysmSkillFilmFloor="), {Floor.Ground, Floor.ChamberGround});
		Dress(TEXT("-CataclysmSkillFilmWalls="), {Floor.Walls, Floor.ChamberWalls});
		LightAsAsked(*Floor.GetWorld());
		FString Wanted;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmTakes="), Wanted, /*bShouldStopOnSeparator=*/false))
		{
			TArray<FString> Names;
			Wanted.ParseIntoArray(Names, TEXT(","));
			// `carom@2.4` PLAYS ONLY ITS FIRST 2.4 SECONDS, and `carom@0.2-1-2-3` its first three with pictures of those two parts.
			TMap<FString, float> Until;
			Run.PartsShown.Reset();
			for (const FString& Name : Names)
			{
				FString Take, Seconds;
				const bool bCut = Name.Split(TEXT("@"), &Take, &Seconds);
				TArray<FString> Ends;
				Seconds.ParseIntoArray(Ends, TEXT("-"));
				Until.Add(bCut ? Take : Name, bCut && !Ends.IsEmpty() ? FCString::Atof(*Ends.Last()) : 0.0f);
				for (int32 Part = 1; Part < Ends.Num(); Part += 2)
				{
					Run.PartsShown.FindOrAdd(Take).Add(FVector2f(FCString::Atof(*Ends[Part - 1]), FCString::Atof(*Ends[Part])));
				}
			}
			for (const TPair<FString, float>& Asked : Until)
			{
				AddTheTwinAskedFor(Run.Takes, Asked.Key);
				if (!Run.Takes.ContainsByPredicate([&Asked](const FTake& Take) { return Asked.Key == Take.Name; }))
				{
					Quit(false, FString::Printf(TEXT("the %s %s has no scene called %s"), *Type, *Weapon, *Asked.Key));
					return false;
				}
			}
			Run.Takes.RemoveAll([&Until](const FTake& Take) { return !Until.Contains(Take.Name); });
			for (FTake& Take : Run.Takes)
			{
				if (const float Seconds = Until[Take.Name]; Seconds > 0.0f)
				{
					Take.Seconds = FMath::Min(Take.Seconds, Seconds);
				}
			}
		}
		// THE TYPE'S AURA, WHICH EVERY WEAPON HAS, only for scenes that press its key.
		const auto UsesTheAura = [](const FTake& Take)
		{ return Take.Acts.ContainsByPredicate([](const FAct& Act) { return Act.Slot == ECataclysmAbilitySlot::Aura; }); };
		if (Run.Takes.ContainsByPredicate(UsesTheAura) && !Assign(*State, ECataclysmAbilitySlot::Aura, Type + TEXT("_All_Aura")))
		{
			return false;
		}
		Run.bReady = true;
		return true;
	}

	bool Tick(float)
	{
		FRun& Run = *GRun;
		if (!Run.bReady)
		{
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* World = Context.WorldType == EWorldType::Game ? Context.World() : nullptr;
				ACataclysmDungeonGameMode* GameMode = World ? World->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
				const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
				ACataclysmPlayerCharacter* Player =
					Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
				if (GameMode && Player && World->HasBegunPlay() && GameMode->CurrentFloor && GameMode->CurrentFloor->IsBuilt())
				{
					return Begin(Run, *World, *GameMode, *Player);
				}
			}
			if (FPlatformTime::Seconds() - Run.StartedAt > MostSecondsToAFloor)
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

		// NOTHING IS FILMED WHILE A SHADER COMPILES: an effect whose shader is not ready is not drawn.
		if (Run.bFilming && Run.Take == 0 && Run.Mode == FirstMode(Run) && Run.Frame == 0)
		{
			Run.QuietFrames = ShadersLeft() ? 0 : Run.QuietFrames + 1;
			if (Run.QuietFrames < FramesPerSecond)
			{
				return true;
			}
		}

		const FTake& Take = Run.Takes[Run.Take];
		if (Run.Frame == 0 && !Stage(Run, Take))
		{
			return false;
		}
		// HALF A SECOND TO STAND in, before the take's own clock starts, for the camera and the bodies to come to rest.
		const int32 ASecond = FramesASecond(Run);
		const int32 Settling = ASecond / 2;
		const int32 Frame = Run.Frame - Settling;
		const int32 Last = FMath::RoundToInt(Take.Seconds * ASecond);
		const bool bTimed = Run.bTiming && FCString::Strncmp(Take.Name, TEXT("cost"), 4) != 0;
		if (bTimed && Frame < Last)
		{
			TimeATake(Run, Take, Frame, Last, ASecond);
		}
		if (Frame >= 0 && Frame < Last)
		{
			Do(Run, Take, static_cast<float>(Frame) / ASecond);
			if (Take.HeldAtAttackSpeed > 0.0f)
			{
				CountTheThrows(Run, Take, Frame, Last);
			}
			if (const float ReachCm = Take.RingOf != ECataclysmAbilitySlot::None ? ReachOf(*Run.Player, Take.RingOf) : 0.0f; ReachCm > 0.0f)
			{
				DrawDebugCircle(World, Spot(Run, Take.RingAt, 6.0f), ReachCm, 128, FColor(90, 220, 255), /*bPersistentLines=*/false,
								/*LifeTime=*/-1.0f, SDPG_World, /*Thickness=*/4.0f, FVector::XAxisVector, FVector::YAxisVector,
								/*bDrawAxis=*/false);
			}
			if (FCString::Strcmp(Take.Name, TEXT("cost_twelve")) == 0)
			{
				TimeTwelve(Run, Frame, ASecond);
				++Run.Frame;
				return true;
			}
			if (FCString::Strcmp(Take.Name, TEXT("cost_thirty")) == 0)
			{
				TimeThirty(Run, Frame, ASecond);
				++Run.Frame;
				return true;
			}
			if (FCString::Strncmp(Take.Name, TEXT("cost"), 4) == 0)
			{
				// AFTER THREE SECONDS, when the dust has gone and the broken ground lies there.
				if (Frame == 1 && !GEngine->GameViewport->IsStatEnabled(TEXT("Unit")))
				{
					GEngine->Exec(World, TEXT("stat unit"));
				}
				// AND WHAT IT COSTS THE GAME TO BREAK THE GROUND ONCE, for each skill that does, the first time left out.
				if (Frame == Last - 36 && FCString::Strcmp(Take.Name, TEXT("cost_with")) == 0)
				{
					for (const TCHAR* Slot : {TEXT("Movement"), TEXT("Ultimate"), TEXT("Support"), TEXT("Special")})
					{
						const FName Row(*FString::Printf(TEXT("Demonic_Warhammer_%s"), Slot));
						double Ms = 0.0;
						for (int32 Time = 0; Time < 11; ++Time)
						{
							const FTransform Wall(FQuat::Identity, Run.Middle, FVector(10.0, 1.0, 4.0));
							const double Before = FPlatformTime::Seconds();
							ACataclysmGroundLook* Look = FCString::Strcmp(Slot, TEXT("Special")) == 0
								? ACataclysmGroundLook::Raise(*Run.Player, Row, Run.Middle, MakeArrayView(&Wall, 1), FName(TEXT("Demonic")))
								: ACataclysmGroundLook::Open(*Run.Player, Row, Run.Middle, 200.0f, FName(TEXT("Demonic")));
							Ms += Time > 0 ? (FPlatformTime::Seconds() - Before) * 1000.0 : 0.0;
							if (Look)
							{
								Look->Destroy();
							}
						}
						UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: %s breaks the ground once in %.3f ms of the game thread"),
							   *Row.ToString(), Ms / 10.0);
					}
					// AND FORTY FISSURES OF GROUNDBREAKER'S AT ONCE, as a blow on forty enemies leaves them; the first time left out.
					double CrowdMs = 0.0;
					for (int32 Time = 0; Time < 6; ++Time)
					{
						TArray<ACataclysmTerrain*> Cracks;
						const double Before = FPlatformTime::Seconds();
						for (int32 Enemy = 0; Enemy < 40; ++Enemy)
						{
							const FVector Under = Run.Middle + FVector((Enemy % 8 - 3.5) * 150.0, (Enemy / 8 - 2.0) * 150.0, 0.0);
							if (ACataclysmTerrain* Crack = ACataclysmTerrain::Spawn(Run.Player.Get(), ECataclysmTerrainKind::Fissure, Under, Under,
																					200.0f, 6.0f, 1.0f))
							{
								Crack->WearTheLookOf(FName(TEXT("Demonic_Warhammer_Support")), FName(TEXT("Demonic")));
								Cracks.Add(Crack);
							}
						}
						CrowdMs += Time > 0 ? (FPlatformTime::Seconds() - Before) * 1000.0 : 0.0;
						for (ACataclysmTerrain* Crack : Cracks)
						{
							// ITS LOOKS WITH IT: they would count as this frame's for the next time.
							for (const TWeakObjectPtr<ACataclysmGroundLook>& Look : TArray<TWeakObjectPtr<ACataclysmGroundLook>>(Crack->LooksWorn()))
							{
								if (Look.IsValid())
								{
									Look->Destroy();
								}
							}
							Crack->Destroy();
						}
					}
					UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: Groundbreaker under forty enemies at once in %.3f ms of the game thread"),
						   CrowdMs / 5.0);
				}
				// EVERY PASS BY NAME, once the times are taken.
				if (Frame == Last - 30)
				{
					Set(TEXT("r.ProfileGPU.ShowUI"), TEXT("0"));
					GEngine->Exec(World, TEXT("ProfileGPU"));
				}
				const FStatUnitData* Times = GEngine->GameViewport->GetStatUnitData();
				if (Times && Frame > 3 * ASecond && Frame < Last - 40)
				{
					Run.GpuMs.Add(Times->RawGPUFrameTime[0]);
				}
				if (Frame == Last - 1 && !Run.GpuMs.IsEmpty())
				{
					Run.GpuMs.Sort();
					UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM COST: %s, %s: median %.3f ms of the graphics card, %d frames"),
						   Take.Name, Run.bFilming ? TEXT("second") : TEXT("first"), Run.GpuMs[Run.GpuMs.Num() / 2],
						   Run.GpuMs.Num());
					Run.GpuMs.Reset();
				}
				++Run.Frame;
				return true;
			}
			// WHICH WAY THE BODY FACES AND WHICH WAY IT WALKS, in degrees from the top of the picture to the right.
			if (Run.bFilming && Frame % 6 == 0)
			{
				const ACataclysmPlayerCharacter& Filmed = *Run.Player;
				UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM BODY: %s, %s, %.2f s: faces %.0f, walks %.0f at %.0f cm/s"), Take.Name,
					   ModeNames[Run.Mode], static_cast<float>(Frame) / ASecond, Filmed.GetActorRotation().Yaw,
					   Filmed.GetVelocity().Rotation().Yaw, Filmed.GetVelocity().Size2D());
			}
			// WHO DIED, AND WHEN, so that a picture can be held against it.
			for (int32 Index = 0; Run.bFilming && Index < Run.Staged.Num(); ++Index)
			{
				if (const ACataclysmEnemyCharacter* const One = Run.Staged[Index].Get(); One && UCataclysmSkillEffects::IsDead(One) && !Run.SaidDead.Contains(One))
				{
					Run.SaidDead.Add(One);
					UE_LOG(LogCataclysm, Display, TEXT("SKILL FILM DEAD: %s, %s, enemy %d at %.3f s"), Take.Name, ModeNames[Run.Mode], Index,
						   static_cast<float>(Frame) / ASecond);
				}
			}
			const int32 APicture = IsNear(Run) ? 1 : FramesPerPicture;
			const TArray<FVector2f>* const Parts = Run.PartsShown.Find(FString(Take.Name));
			const float Now = static_cast<float>(Frame) / ASecond;
			const bool bShown = !Parts || Parts->ContainsByPredicate([Now](const FVector2f& Part) { return Now >= Part.X && Now < Part.Y; });
			if (Run.bFilming && !bTimed && bShown && Frame % APicture == 0)
			{
				FScreenshotRequest::RequestScreenshot(
					Run.Folder / ModeNames[Run.Mode] / Take.Name / FString::Printf(TEXT("%04d.png"), Frame / APicture),
					/*bInShowUI=*/false, /*bAddFilenameSuffix=*/false);
			}
		}
		++Run.Frame;
		if (Frame < Last + FMath::RoundToInt(RestSeconds * ASecond))
		{
			return true;
		}
		if (Next(Run))
		{
			return true;
		}
		Quit(true, FString::Printf(TEXT("%d basic attacks landed"), Run.Uses));
		return false;
	}

	/** After the engine is up and before the first level loads, so the floor is built from these settings. */
	void Prepare()
	{
		GRun = MakeUnique<FRun>();
		GRun->StartedAt = FPlatformTime::Seconds();
		FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilm="), GRun->Folder);
		GRun->bTiming = FParse::Param(FCommandLine::Get(), TEXT("CataclysmSkillFilmCost"));
		FString Modes;
		if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilmModes="), Modes, /*bShouldStopOnSeparator=*/false))
		{
			TArray<FString> Asked;
			Modes.ParseIntoArray(Asked, TEXT(","));
			bool bAny = false;
			for (int32 Mode = 0; Mode < static_cast<int32>(EMode::Count); ++Mode)
			{
				GRun->bWanted[Mode] = Asked.Contains(ModeNames[Mode]);
				bAny |= GRun->bWanted[Mode];
			}
			if (!bAny)
			{
				Quit(false, FString::Printf(TEXT("-CataclysmSkillFilmModes=%s names no mode"), *Modes));
				return;
			}
			GRun->Mode = FirstMode(*GRun);
		}
		// A FOLDER OF ITS OWN, because the game saves this run as play does, and those files must not join the player's.
		FString UserFolder;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-UserDir="), UserFolder) || UserFolder.IsEmpty())
		{
			Quit(false, TEXT("it needs -UserDir= naming a folder of its own; tools/skill_film.py passes it"));
			return;
		}
		Set(TEXT("Cataclysm.DungeonSeed"), TEXT("547"));
		Set(TEXT("Cataclysm.DungeonFloor"), TEXT("1"));
		Set(TEXT("Cataclysm.DungeonLayout"), TEXT("0"));
		Set(TEXT("Cataclysm.PlayerLevel"), TEXT("100"));
		FApp::SetFixedDeltaTime(1.0 / FramesPerSecond);
		FApp::SetUseFixedTimeStep(true);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("CataclysmSkillFilm"), 0.0f, &Tick);
	}

	const FDelayedAutoRegisterHelper Register(
		EDelayedRegisterRunPhase::PreObjectSystemReady,
		[]
		{
			FString Folder;
			if (FParse::Value(FCommandLine::Get(), TEXT("-CataclysmSkillFilm="), Folder))
			{
				FCoreDelegates::GetOnPostEngineInit().AddStatic(&Prepare);
			}
		});
}

#endif // !UE_BUILD_SHIPPING
