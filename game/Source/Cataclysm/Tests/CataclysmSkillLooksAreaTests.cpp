// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAreaStrikes.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmEnemyMoves.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillMovements.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisualRows.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerClassStats.h"
#include "Components/StaticMeshComponent.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * AS LARGE AS WHAT IT STRIKES. The owner asked on 2026-12-23 for the new effects to be tried with "aoe scaling from just the base aoe
 * stat". So a player WEARS that stat, in gems on a helm, and uses every skill that draws effects of its own at 100, 150 and 200 percent.
 * The radius a skill should have is worked out here from its row and that percent, and compared with what is drawn, with the ground and
 * the terrain it leaves, and with which of two enemies is struck: one just inside it and one just outside.
 */
namespace CataclysmSkillLooksAreaTest
{
	constexpr float M = 100.0f;

	struct FWearer
	{
		FWearer(UWorld* World, const FString& Weapon, int32 Gems, const FString& DamageType = TEXT("Demonic"))
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(*Weapon), FName(*DamageType));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			UCataclysmEquipmentComponent* Equipment = Character->GetEquipment();
			if (!System || !Equipment)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(TEXT("Weapon_") + Weapon));
			Held.DamageTypes = {FName(*DamageType)};
			FCataclysmItem Off, AlsoOff;
			if (Weapon == TEXT("Shield"))
			{
				// BESIDE A SWORD, which adds nothing to the area: a shield alone has no damage, so nobody it strikes loses anything.
				Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon2, Off, AlsoOff);
				Held.Base = TEXT("Weapon_Sword");
			}
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			for (int32 Index = 0; Index < Gems; ++Index)
			{
				FCataclysmSocket& Socket = Helm.Sockets.AddDefaulted_GetRef();
				Socket.Gem = FName(TEXT("Gem_Of_Area"));
				Socket.GemRarity = ECataclysmRarity::Legendary;
			}
			Equipment->EquipInto(Helm, ECataclysmGearSlot::Head, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
			// AND FERVOUR, without which every Ultimate is refused.
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 200.0f);
			System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 200.0f);
		}

		/** The skill with this row, as a weapon grants it. */
		UCataclysmSkillTemplate* Learn(FName SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		bool UseAimedAt(UCataclysmSkillTemplate& Skill, const FVector& Point) const
		{
			Skill.ClickedTarget = Character->GetWorld()->SpawnActor<ATargetPoint>(Point, FRotator::ZeroRotator);
			return System->TryActivateAbility(Skill.GetCurrentAbilitySpecHandle());
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** What this character's reach is without a gem: its class's own area, and what its weapon adds before the gems do. FROM THE TABLES. */
	struct FOwnArea
	{
		float OfTheClass = 1.0f;
		float OfTheWeapon = 0.0f;
	};
	FOwnArea OwnArea(const FString& Weapon, const FString& DamageType)
	{
		FOwnArea Own;
		const FString Stat(UCataclysmItemModifiers::AreaOfEffectStat);
		Own.OfTheClass = UCataclysmClassStats::BaseFor(UCataclysmPlayerClassStats::LoadTable(),
			UCataclysmPlayerClassStats::ClassFor(UCataclysmPassiveTree::LoadNodeTable(), FCataclysmPassiveAllocation(), FName(*DamageType)), Stat, 100) / 100.0f;
		const UDataTable* Bases = UCataclysmItemModifiers::LoadBaseTable();
		if (const FCataclysmItemBaseRow* Base = Bases ? Bases->FindRow<FCataclysmItemBaseRow>(FName(*(TEXT("Weapon_") + Weapon)), TEXT("OwnArea"), false) : nullptr)
		{
			Own.OfTheWeapon = (Base->Implicit1Stat == Stat ? Base->Implicit1AtZero : Base->Implicit2Stat == Stat ? Base->Implicit2AtZero : 0) / 100.0f;
		}
		return Own;
	}

	bool WasStruck(const AActor* Enemy)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Enemy);
		return System && System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
			< System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	}

	/**
	 * THE WORLD'S CLOCK, WITH THE USER CARRIED ALONG BY A CHARGE THAT IS WALKED (Cinder Rush, Inexorable, Shield Charge). The game's movement
	 * component carries it there, and a test world runs timers only, so without this the user stands still and passes nobody.
	 */
	struct FWalkedClock
	{
		FWalkedClock(UWorld* InWorld, AActor* InUser, const FCataclysmSkillShapeParams& Params, const FVector& InAlong)
			: World(InWorld), User(InUser), Along(InAlong),
			  Seconds(Params.MovementMode == ECataclysmMovementMode::Charge ? Params.Duration : 0.0f),
			  CmPerSecond(Seconds > 0.0f ? Params.RangeCm / Seconds : 0.0f)
		{
		}
		void Run(float For)
		{
			constexpr float Step = 0.05f;
			for (int32 Left = FMath::RoundToInt(For / Step); Left > 0; --Left)
			{
				if (Gone < Seconds)
				{
					User->SetActorLocation(User->GetActorLocation() + Along * CmPerSecond * Step);
				}
				Gone += Step;
				CataclysmTestWorld::RunClock(World, Step);
			}
		}

		UWorld* World;
		AActor* User;
		FVector Along;
		float Seconds;
		float CmPerSecond;
		float Gone = 0.0f;
	};

	bool SetAlight(AActor* By, AActor* Enemy)
	{
		return Enemy && UCataclysmSkillEffects::ApplyBurn(By, Enemy, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksAreaTest,
								 "Cataclysm.SkillLooksArea.EverySkillIsDrawnAsLargeAsItStrikesAtAnyAreaOfEffect",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillLooksAreaTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	TSet<FName> Rows;
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		Rows.Add(FName(Visual.SkillRow));
	}
	// AND GRASPING DARK, which is made of models only and so has no row in that table.
	Rows.Add(FName(TEXT("Void_Whip_Support")));
	int32 Circles = 0, Ways = 0, Grounds = 0, Terrains = 0, Ridges = 0, RidgesDue = 0, Probed = 0;
	for (const FName Row : Rows)
	{
		TArray<FString> Parts;
		Row.ToString().ParseIntoArray(Parts, TEXT("_"));
		if (Parts.Num() != 3 || Parts[2] == TEXT("Basic"))
		{
			continue;
		}
		for (const int32 Gems : {0, 1, 2})
		{
			UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			ON_SCOPE_EXIT { World->DestroyWorld(false); };
			FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
			FWearer User(World, Parts[1], Gems, Parts[0]);
			UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Row) : nullptr;
			const FString What = FString::Printf(TEXT("%s at %d percent"), *Row.ToString(), 100 + 50 * Gems);
			if (!TestNotNull(*(What + TEXT(": set-up: the skill")), Skill))
			{
				continue;
			}
			const FOwnArea Own = OwnArea(Parts[1], Parts[0]);
			const float Area = Own.OfTheClass * (1.0f + Own.OfTheWeapon + 0.5f * Gems);
			TestEqual(*(What + TEXT(": set-up: what the helm gives")), Skill->AreaOfEffectMultiplier(), Area, 0.001f);
			// WITH THE TAG, OR WHERE THE RADIUS IS AN AREA WITHOUT IT (the rule of 2026-12-23), as Warcry's is.
			const bool bGrows = Skill->SkillTags.HasTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.AOE")))) || Skill->RadiusIsAnAreaWithoutItsTag();
			// WORKED OUT FROM THE ROW, not asked of the skill.
			const float Reach = Skill->Params.RadiusCm * (bGrows ? Area : 1.0f);
			const bool bStrike = Skill->IsA<UCataclysmStrikeSkill>();
			const bool bMoves = Skill->IsA<UCataclysmMovementSkill>();
			const bool bThrows = Skill->IsA<UCataclysmProjectileSkill>();
			// PARTING SHOT STRIKES WITH A BOLT that flies from where it lands: its radius says how far off an enemy may stand, and is no circle.
			const bool bLoosesABolt = bMoves && CastChecked<UCataclysmMovementSkill>(Skill)->LoosesBolts();
			const bool bCircle = Reach > 0.0f && (bStrike || bMoves) && Parts[2] != TEXT("Ultimate") || Parts[2] == TEXT("Ultimate") && bStrike;

			// WHERE IT STRIKES: a strike from its user, ahead of it; a movement round where it comes down, to the side of its way.
			// A TRADE OF PLACES LEAVES GROUND AT BOTH ENDS, and two patches of one skill become one larger patch when the later one's middle lies in the
			// earlier: so these ends lie farther apart than the ground reaches.
			const bool bTradesWithACreature = bMoves && Skill->Params.MovementMode == ECataclysmMovementMode::Swap && !Skill->Params.bSwapsWithEnemy;
			const FVector Aim((bTradesWithACreature ? 13.0f : 6.0f) * M, 0.0f, 0.0f);
			// ECHO AND GRAVE RETURN leave a mark first and strike round it at the second use.
			const bool bReturns = bMoves && Skill->Params.MovementMode == ECataclysmMovementMode::Recall;
			// FOUL WAKE SLIPS AWAY FROM THE AIM and strikes round where it was, where its ground burns too.
			// A TRAP THAT STRIKES DOES SO ROUND THE ENEMY THAT SET IT OFF (ruled 2026-11-28), here one a meter beside it; one that pulls strikes from itself.
			const bool bTrap = Skill->Params.bPlacesTrap;
			// SO DOES ONE THAT PINS WHOM IT STRIKES (Impaler): only a row that pulls or drags casts from the trap itself (`ACataclysmMinion`, the same ruling).
			// Until 2026-12-30 anything a row forced on its enemy was taken for a pull here, and the Impaler's enemy stood where it never strikes.
			const bool bHauls = Skill->Params.ForcedMovement.Contains(TEXT("Pull")) || Skill->Params.ForcedMovement.Contains(TEXT("Drag"));
			const bool bRoundWhoTripsIt = bTrap && (Skill->Params.ForcedMovement.IsEmpty() || (bStrike && !bHauls));
			const FVector Middle = bRoundWhoTripsIt ? FVector(1.0f * M, 0.0f, 0.0f)
				: bStrike || bReturns || Skill->Params.bBackward ? FVector::ZeroVector : Aim;
			const FVector Out = bStrike ? FVector::ForwardVector : FVector::RightVector;
			ACataclysmEnemyCharacter* Inside = nullptr;
			ACataclysmEnemyCharacter* Outside = nullptr;
			if (bReturns)
			{
				TestTrue(*(What + TEXT(": set-up: the image is left")), User.UseAimedAt(*Skill, Aim));
				CataclysmTestWorld::RunClock(World, 0.2f);
				User.Character->SetActorLocation(Aim);
				Answer.Asked.Reset();
			}
			// ONE THAT STRIKES A SINGLE ENEMY (Gut Wire) strikes the one that set it off, so that is the one inside its reach.
			const bool bOnlyWhoTripsIt = bRoundWhoTripsIt && Skill->Params.MaxTargets == 1;
			if (bRoundWhoTripsIt && !bOnlyWhoTripsIt)
			{
				TestNotNull(*(What + TEXT(": set-up: one to set it off")), EnemyAt(World, Middle));
			}
			if (bCircle)
			{
				const float Body = 45.0f;
				Inside = EnemyAt(World, bOnlyWhoTripsIt ? Middle : Middle + Out * (Reach - 15.0f));
				// TOUCH OFF BURSTS ROUND WHOM IT STRIKES, so who stands outside its reach stands on the other side.
				Outside = EnemyAt(World, Middle + (Skill->Params.ConsumeRadiusCm > 0.0f ? -Out : Out) * (Reach + 2.0f * Body + 15.0f));
			}
			const FVector InsideStood = Inside ? Inside->GetActorLocation() : FVector::ZeroVector;

			// WHAT ITS TEXT ASKS FOR. Flashpoint goes to an enemy that burns, Touch Off strikes only those that do, and Vesselstep trades places
			// with a creature of the user's.
			const bool bToBurning = Skill->Params.Requires.Contains(TEXT("Burning"));
			if (bToBurning && bMoves)
			{
				TestTrue(*(What + TEXT(": set-up: an enemy burns where it goes")), SetAlight(User.Character, EnemyAt(World, Aim)));
			}
			else if (bToBurning && Inside && Outside)
			{
				TestTrue(*(What + TEXT(": set-up: both burn")), SetAlight(User.Character, Inside) && SetAlight(User.Character, Outside));
			}
			if (bTradesWithACreature)
			{
				TestNotNull(*(What + TEXT(": set-up: a creature to trade with")),
							ACataclysmMinion::Spawn(User.Character, Aim, /*Lifetime=*/20.0f, /*bBurns=*/false));
			}
			// TRADE PLACES AND UNDER ITS SKIN GO TO AN ENEMY AND NOWHERE ELSE.
			if (bMoves && (Skill->Params.bSwapsWithEnemy || Skill->Params.MovementMode == ECataclysmMovementMode::Inside))
			{
				TestNotNull(*(What + TEXT(": set-up: an enemy to go to")), EnemyAt(World, Aim));
			}
			TestTrue(*(What + TEXT(": it is used")), User.UseAimedAt(*Skill, bReturns ? FVector::ZeroVector : Aim));
			// PYROCLASM'S BURNING GROUND reaches farther than its blows and first strikes a second after it is laid, so who stands outside is
			// asked before that. NOT CHECKED: the ground Emberhurl leaves along its way, because no shot flies in a test world.
			constexpr float BeforeTheGroundStrikes = 0.9f;
			FWalkedClock Clock(World, User.Character, Skill->Params, FVector::ForwardVector);
			// A BLOW THAT IS HELD FALLS WHEN IT HAS BEEN HELD ITS WHOLE TIME (Backswing, The Whole Weight).
			// AND A TRAP HAS TO ARM FIRST.
			Clock.Run(Skill->Params.ChargeTime + (bTrap ? ACataclysmMinion::SkillTrapArmSeconds : 0.0f) + BeforeTheGroundStrikes);
			// AND BURIED FIRE STRIKES WHEN THE SWORD IS PULLED OUT.
			if (UCataclysmStrikeSkill* const Buried = bStrike && Skill->Params.bDisarmsUntilRecalled ? Cast<UCataclysmStrikeSkill>(Skill) : nullptr)
			{
				TestNotNull(*(What + TEXT(": set-up: the sword stands")), ACataclysmPlantedWeapon::HeldBy(User.Character));
				Buried->PullTheWeaponFree();
			}
			// WHO BURNS ALREADY LOSES HEALTH TO THAT A SECOND AFTER IT WAS LIT, so for those skills both are asked before then.
			const bool bStruckOutside = Outside && WasStruck(Outside);
			const bool bStruckInsideByNow = Inside && WasStruck(Inside);
			Clock.Run((bMoves ? 1.6f : 1.0f) - BeforeTheGroundStrikes);
			// THE CLOCK FLIES NO SHOT, so the bolt is flown here, for as long as it needs to the edge of its reach.
			if (bLoosesABolt)
			{
				constexpr float Step = 0.02f;
				int32 Bolts = 0;
				for (float Flown = 0.0f; Flown < 1.0f; Flown += Step)
				{
					for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
					{
						Bolts += Flown <= 0.0f ? 1 : 0;
						It->Step(Step);
					}
				}
				TestEqual(*(What + TEXT(": one bolt is in the air")), Bolts, 1);
			}
			// WHOM IT DRAGS: the one inside its reach, or the one that a blow landed on while a buff lasts (Death Grip).
			const AActor* Pulled = Inside;
			FVector PulledStood = InsideStood;
			if (UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Skill))
			{
				if (ACataclysmEnemyCharacter* Struck = EnemyAt(World, FVector(1.5f * M, 0.0f, 0.0f)))
				{
					Pulled = Struck;
					PulledStood = Struck->GetActorLocation();
					Buff->NoteBlowLanded(Struck, Struck->GetActorLocation(), /*bFromBehind=*/false, /*bCritical=*/false);
				}
			}
			if (Inside && Outside)
			{
				++Probed;
				TestTrue(*(What + TEXT(": an enemy just inside its reach is struck")), bToBurning ? bStruckInsideByNow : WasStruck(Inside));
				TestFalse(*(What + TEXT(": and one just outside is not")), bLoosesABolt ? WasStruck(Outside) : bStruckOutside);
			}

			// WHAT LOOKS MADE OF MODELS SHOW OF THE WAY AN ENEMY WAS DRAGGED, drag by drag: such a look says its two ends and no length.
			double ShownOfTheDrags = 0.0;
			int32 DragsOfModels = 0;
			for (const FCataclysmSkillVisuals::FAsked& One : Answer.Asked)
			{
				// A LOOK MADE OF MODELS ON A WOUNDED ENEMY is as large as that enemy, and nothing says so but the look itself.
				if (!One.Path && One.Moment == ECataclysmVisualMoment::Wound)
				{
					continue;
				}
				if (!One.Path && One.Moment == ECataclysmVisualMoment::Dragged)
				{
					ShownOfTheDrags += FVector::Dist2D(One.At, One.Toward);
					++DragsOfModels;
					continue;
				}
				// THE FLOOR A TRAP BREAKS AS IT IS LAID is as wide as the trap and not as its blow (the Impaler's plate in broken earth).
				if (bTrap && One.Moment == ECataclysmVisualMoment::Ground)
				{
					continue;
				}
				const bool bRadius = One.Size == ECataclysmVisualSize::Radius;
				if (!bRadius && !(bStrike && One.Size == ECataclysmVisualSize::Length))
				{
					continue;
				}
				// A SIGN ON A BODY has no reach of its own: only a look that is no effect (no path) is asked for without one.
				if (!One.Path && One.DrawnCm <= 0.0f)
				{
					continue;
				}
				// A LOOK THAT RUNS BETWEEN TWO BODIES is as long as the way between them: the cord that drags an enemy in, and the spark that
				// runs to a fire.
				if (One.Moment == ECataclysmVisualMoment::AtTheDevice && !bRadius)
				{
					++Ways;
					// FROM THE TOP OF THE TRAP TO THE CHEST, so a little longer than the way along the floor.
					TestEqual(*FString::Printf(TEXT("%s: %s RUNS FROM THE TRAP TO WHOM IT LASHES"), *What, One.Path), One.DrawnCm,
							  static_cast<float>(FVector::Dist2D(InsideStood, Middle)), 15.0f);
					continue;
				}
				if (One.Moment == ECataclysmVisualMoment::Dragged || One.Moment == ECataclysmVisualMoment::FireLeaps)
				{
					++Ways;
					const FVector To = One.Moment == ECataclysmVisualMoment::Dragged && Inside ? Inside->GetActorLocation() : Middle;
					TestEqual(*FString::Printf(TEXT("%s: %s RUNS ALL THE WAY"), *What, One.Path ? One.Path : TEXT("a look made of models")), One.DrawnCm,
							  static_cast<float>(FVector::Dist2D(InsideStood, To)), 2.0f);
					continue;
				}
				++Circles;
				// An aura and a summons reach as far as their radius too. What makes terrain is as large as that.
				const bool bByItsRadius = Reach > 0.0f && (bStrike || bMoves || bThrows || Skill->Params.TerrainSizeCm <= 0.0f);
				// A SHOT THAT STOPS AT THE FIRST IT MEETS is as wide as any shot; the row's radius is then its burst where it stops.
				// SO IS A LEAP'S BOLT, which strikes one enemy and no other.
				const bool bStopsAtTheFirst = One.Moment == ECataclysmVisualMoment::Flight && (bLoosesABolt || bThrows && Skill->Params.Pierce <= 0);
				// AND WHAT BURSTS ROUND EACH FIRE is as large as that burst, not as the circle in which fires are looked for.
				const bool bBurstOfAFire = One.Moment == ECataclysmVisualMoment::Rupture && Skill->Params.ConsumeRadiusCm > 0.0f;
				// A SHOUT THAT HELPS ALLIES goes out as far as it helps them (War Shout), and its row has no other radius.
				const bool bShoutThatHelps = One.Moment == ECataclysmVisualMoment::Shout && Skill->Params.RadiusCm <= 0.0f && Skill->Params.AllyRadiusCm > 0.0f;
				const float Should = bStopsAtTheFirst ? ACataclysmProjectile::DefaultBodyRadiusCm
					: bShoutThatHelps ? Skill->Params.AllyRadiusCm * Area
					: bBurstOfAFire ? Skill->Params.ConsumeRadiusCm * Area
					: bByItsRadius ? Reach
					// WITH NO RADIUS BUT ITS GROUND'S, that (Smoke Bomb).
					: Skill->Params.TerrainSizeCm > 0.0f ? Skill->Params.TerrainSizeCm * Area : Skill->Params.GroundRadiusCm * Area;
				TestEqual(*FString::Printf(TEXT("%s: %s IS DRAWN AS LARGE AS IT STRIKES"), *What, One.Path ? One.Path : TEXT("a look made of models")), One.DrawnCm, Should,
						  Should * 0.02f);
			}
			if (DragsOfModels > 0)
			{
				++Ways;
				TestEqual(*FString::Printf(TEXT("%s: the looks made of models of its %d drags SHOW THE WHOLE WAY"), *What, DragsOfModels),
						  static_cast<float>(ShownOfTheDrags), Pulled ? static_cast<float>(FVector::Dist2D(PulledStood, Pulled->GetActorLocation())) : 0.0f, 2.0f);
			}
			RidgesDue += Skill->Params.Terrain == TEXT("Wall") ? 1 : 0;
			for (TActorIterator<ACataclysmTerrain> It(World); It; ++It)
			{
				++Terrains;
				const double Long = FVector::Dist2D(It->GetActorLocation(), It->FarEnd);
				const bool bRidge = Skill->Params.Terrain == TEXT("Wall");
				Ridges += bRidge ? 1 : 0;
				// SHIELD WALL IS NO AREA and stays as long as it is.
				const float Should = Skill->Params.TerrainSizeCm * (bRidge && !bGrows ? 1.0f : Area);
				TestEqual(*(What + TEXT(": THE TERRAIN IT LEAVES")), bRidge ? static_cast<float>(Long) : It->RadiusCm, Should, Should * 0.02f);
			}
			for (TActorIterator<ACataclysmGroundZone> It(World); It; ++It)
			{
				++Grounds;
				const float Should = Skill->Params.GroundRadiusCm * Area;
				TestEqual(*(What + TEXT(": THE BURNING GROUND IT LEAVES")), It->RadiusCm, Should, Should * 0.02f);
			}
		}
	}
	// THE CONTROL: this test looked at each kind.
	TestTrue(*FString::Printf(TEXT("effects %d, ways between two bodies %d, terrains %d of them ridges %d where %d uses should leave one, burning grounds %d, enemies placed %d times"),
							  Circles, Ways, Terrains, Ridges, RidgesDue, Grounds, Probed),
			 Circles >= 30 && Ways >= 6 && Terrains >= 12 && RidgesDue >= 6 && Ridges == RidgesDue && Grounds >= 15 && Probed >= 27);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksCutShortTest, "Cataclysm.SkillLooksArea.MoltenCrushCutShortLosesTheHammersGlow",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The hammer is heated as the swing begins. The use is then cancelled, as a movement skill or a hit does it. */
bool FCataclysmSkillLooksCutShortTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FWearer User(World, TEXT("Warhammer"), 0);
	UCataclysmSkillTemplate* Crush = User.System ? User.Learn(TEXT("Demonic_Warhammer_Heavy")) : nullptr;
	UStaticMeshComponent* Hammer = nullptr;
	if (User.Character)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(User.Character);
		UStaticMeshComponent** Found =
			All.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == TEXT("RightHandWeapon"); });
		Hammer = Found ? *Found : nullptr;
	}
	if (!TestTrue(TEXT("set-up"), Crush && Hammer))
	{
		return false;
	}
	// ANY MODEL: the hammer's own is a bought pack's.
	Hammer->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	TestTrue(TEXT("it is used"), User.UseAimedAt(*Crush, FVector(2.0f * M, 0.0f, 0.0f)));
	if (!TestTrue(TEXT("set-up: its blow is still to come"), Crush->IsWaitingForTheSwingToConnect())
		|| !TestNotNull(TEXT("set-up: and the hammer is heated"), Hammer->GetOverlayMaterial()))
	{
		return false;
	}
	User.System->CancelAllAbilities();
	TestFalse(TEXT("set-up: it is given up"), Crush->IsActive());
	float Cools = 0.0f;
	const UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Hammer->GetOverlayMaterial());
	TestTrue(TEXT("THE GLOW IS TOLD TO COOL NOW"), Paint && Paint->GetScalarParameterValue(TEXT("CoolsAt"), Cools)
			 && FMath::IsNearlyEqual(Cools, static_cast<float>(World->GetTimeSeconds()), 0.02f));
	CataclysmTestWorld::RunClock(World, 0.6f);
	TestNull(TEXT("and is gone within its half second"), Hammer->GetOverlayMaterial());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksLeapHeatTest, "Cataclysm.SkillLooksArea.ALeapingAxeIsHottestAsItLandsAndCoolsWhenTheLeapIsCutShort",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillLooksLeapHeatTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FWearer User(World, TEXT("Greataxe"), 0);
	UCataclysmMovementSkill* Plunge = Cast<UCataclysmMovementSkill>(User.System ? User.Learn(TEXT("Demonic_Greataxe_Movement")) : nullptr);
	UStaticMeshComponent* Axe = nullptr;
	if (User.Character)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(User.Character);
		UStaticMeshComponent** Found =
			All.FindByPredicate([](const UStaticMeshComponent* One) { return One->GetFName() == TEXT("RightHandWeapon"); });
		Axe = Found ? *Found : nullptr;
	}
	if (!TestTrue(TEXT("set-up"), Plunge && Axe))
	{
		return false;
	}
	Axe->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	const float Lands = static_cast<float>(World->GetTimeSeconds()) + Plunge->ScaledByAttackSpeed(UCataclysmMovementSkill::LeapSeconds);
	TestTrue(TEXT("it is used"), User.UseAimedAt(*Plunge, FVector(6.0f * M, 0.0f, 0.0f)));
	const UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Axe->GetOverlayMaterial());
	float Hottest = 0.0f;
	if (!TestTrue(TEXT("set-up: it is in the air and its axe is heated"), Plunge->bInTheAir && Paint))
	{
		return false;
	}
	TestTrue(TEXT("THE AXE IS HOTTEST AS IT LANDS"), Paint->GetScalarParameterValue(TEXT("HottestAt"), Hottest)
			 && FMath::IsNearlyEqual(Hottest, Lands, 0.02f));
	User.System->CancelAllAbilities();
	float Cools = 0.0f;
	TestTrue(TEXT("AND COOLS AT ONCE WHEN THE LEAP IS CUT SHORT"), Paint->GetScalarParameterValue(TEXT("CoolsAt"), Cools)
			 && FMath::IsNearlyEqual(Cools, static_cast<float>(World->GetTimeSeconds()), 0.02f));
	return true;
}

namespace CataclysmSkillLooksAreaTest
{
	/** Worn rows on every skill, as the items or the nodes would build them. */
	void Wears(UCataclysmAbilitySystemComponent& System, TConstArrayView<TPair<const TCHAR*, float>> Worn)
	{
		TMap<FName, FCataclysmStatInputs> Stats;
		for (const TPair<const TCHAR*, float>& One : Worn)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = One.Value;
			FCataclysmStatInputs& Line = Stats.FindOrAdd(FName(One.Key));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
		}
		System.SetStatInputs(MoveTemp(Stats));
	}
	void Wears(UCataclysmAbilitySystemComponent& System, const TCHAR* Stat, float Value)
	{
		const TPair<const TCHAR*, float> One[] = {{Stat, Value}};
		Wears(System, One);
	}

	/** What a skill asked to be drawn, at a moment. */
	TArray<FCataclysmSkillVisuals::FAsked> At(const FCataclysmSkillVisuals::FScopedTestAnswer& Answer, ECataclysmVisualMoment Moment)
	{
		return Answer.Asked.FilterByPredicate([Moment](const FCataclysmSkillVisuals::FAsked& One) { return One.Moment == Moment; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksWidenedTest,
								 "Cataclysm.SkillLooksArea.AWidenedStrikeDrawsTheHalfOrWholeCircleItStrikesInAndTheBodyTurnsWithIt",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillLooksWidenedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	struct FCase
	{
		const TCHAR* Row;
		const TCHAR* Stat;
		float Value;
		ECataclysmMovementPart Part;
		int32 Halves, Wholes, Ways;
	};
	// EMBERPIERCE STILL TAKES ONE ENEMY WITH A FULL CIRCLE, so its line goes to that one and no ring is drawn, while the body turns.
	// MOLTEN CLEAVE IS AN ARC ITSELF, so its own is drawn with the ring.
	for (const FCase& Case : {FCase{TEXT("Demonic_Dagger_Heavy"), nullptr, 0.0f, ECataclysmMovementPart::Start, 0, 0, 1},
							  FCase{TEXT("Demonic_Dagger_Heavy"), UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 180.0f, ECataclysmMovementPart::Wide, 1, 0, 0},
							  FCase{TEXT("Demonic_Dagger_Heavy"), UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f, ECataclysmMovementPart::Round, 0, 0, 1},
							  FCase{TEXT("Demonic_Warhammer_Heavy"), UCataclysmStrikeSkill::StrikeArcAtLeastDegreesStat, 180.0f, ECataclysmMovementPart::Wide, 1, 0, 0},
							  FCase{TEXT("Demonic_Warhammer_Heavy"), UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f, ECataclysmMovementPart::Round, 0, 1, 0},
							  FCase{TEXT("Demonic_Greataxe_Heavy"), UCataclysmStrikeSkill::MeleeArcFullCircleStat, 1.0f, ECataclysmMovementPart::Round, 0, 1, 1}})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		TArray<FString> Parts;
		FString(Case.Row).ParseIntoArray(Parts, TEXT("_"));
		FWearer User(World, Parts[1], 0);
		UCataclysmSkillTemplate* Skill = User.System ? User.Learn(Case.Row) : nullptr;
		const FString What = FString::Printf(TEXT("%s with %s"), Case.Row, Case.Stat ? Case.Stat : TEXT("nothing"));
		if (!TestNotNull(*(What + TEXT(": set-up")), Skill))
		{
			continue;
		}
		if (Case.Stat)
		{
			Wears(*User.System, Case.Stat, Case.Value);
		}
		TestEqual(*(What + TEXT(": THE MOVEMENT IT BEGINS WITH")), static_cast<int32>(Skill->BeginsWithMovement()), static_cast<int32>(Case.Part));
		// BEHIND THE USER, who aims along +X: only a full circle reaches it.
		const FVector Behind(-1.5f * M, 0.0f, 0.0f);
		ACataclysmEnemyCharacter* Enemy = EnemyAt(World, Behind);
		TestTrue(*(What + TEXT(": it is used")), User.UseAimedAt(*Skill, FVector(6.0f * M, 0.0f, 0.0f)));
		CataclysmTestWorld::RunClock(World, 1.0f);
		const bool bFull = Case.Part == ECataclysmMovementPart::Round;
		TestEqual(*(What + TEXT(": set-up: whether the enemy behind is struck")), WasStruck(Enemy), bFull);
		const TArray<FCataclysmSkillVisuals::FAsked> Halves = At(Answer, ECataclysmVisualMoment::HalfRound);
		const TArray<FCataclysmSkillVisuals::FAsked> Wholes = At(Answer, ECataclysmVisualMoment::AllRound);
		const TArray<FCataclysmSkillVisuals::FAsked> Ways = At(Answer, ECataclysmVisualMoment::Way);
		TestEqual(*(What + TEXT(": HALF CIRCLES DRAWN")), Halves.Num(), Case.Halves);
		TestEqual(*(What + TEXT(": WHOLE CIRCLES DRAWN")), Wholes.Num(), Case.Wholes);
		TestEqual(*(What + TEXT(": ITS OWN LINE OR ARC")), Ways.Num(), Case.Ways);
		for (const FCataclysmSkillVisuals::FAsked& One : Halves.IsEmpty() ? Wholes : Halves)
		{
			TestEqual(*(What + TEXT(": AS FAR AS IT REACHES")), One.DrawnCm, Skill->Params.RadiusCm, 1.0f);
			TestTrue(*(What + TEXT(": TOWARD THE AIM")), (One.Toward - One.At).GetSafeNormal2D().X > 0.95);
		}
		if (bFull && Case.Halves + Case.Wholes == 0 && Ways.Num() == 1)
		{
			TestTrue(*(What + TEXT(": THE LINE GOES TO THE ONE STRUCK, BEHIND")), (Ways[0].Toward - Ways[0].At).GetSafeNormal2D().X < -0.95);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksElsewhereTest,
								 "Cataclysm.SkillLooksArea.ASecondCentreAnAreaHalfAsWideAndAPullAreDrawnWhereTheyHappen",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** The Singularity's capstones that change where and how wide an area skill strikes, on Crater, which breaks the ground. */
bool FCataclysmSkillLooksElsewhereTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	const FVector Aim(6.0f * M, 0.0f, 0.0f);
	const FVector Crowd(6.0f * M, 7.0f * M, 0.0f);
	for (const TCHAR* Stat : {UCataclysmAreaStrikes::SecondCentreMetresStat, UCataclysmAreaStrikes::HalfAsWideStat})
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FWearer User(World, TEXT("Warhammer"), 0);
		UCataclysmSkillTemplate* Crater = User.System ? User.Learn(TEXT("Demonic_Warhammer_Movement")) : nullptr;
		if (!TestNotNull(TEXT("set-up"), Crater))
		{
			return false;
		}
		const bool bSecond = FString(Stat) == UCataclysmAreaStrikes::SecondCentreMetresStat;
		Wears(*User.System, Stat, bSecond ? 8.0f : 1.0f);
		const float Reach = Crater->Params.RadiusCm;
		// THREE TOGETHER BESIDE WHERE IT LANDS, or one in the part of the area that is given up.
		for (const FVector& Each : bSecond ? TArray<FVector>{Crowd, Crowd + FVector(1.5f * M, 0.0f, 0.0f), Crowd - FVector(1.5f * M, 0.0f, 0.0f)}
										   : TArray<FVector>{Aim + FVector(0.0f, Reach * 0.8f, 0.0f)})
		{
			EnemyAt(World, Each);
		}
		TestTrue(TEXT("it is used"), User.UseAimedAt(*Crater, Aim));
		CataclysmTestWorld::RunClock(World, 1.6f);
		const TArray<FCataclysmSkillVisuals::FAsked> Grounds = At(Answer, ECataclysmVisualMoment::Ground);
		const TArray<FCataclysmSkillVisuals::FAsked> Pulls = At(Answer, ECataclysmVisualMoment::DevicePulls);
		if (bSecond)
		{
			TestEqual(TEXT("TWO CENTRES: the ground bursts at each"), Grounds.Num(), 2);
			TestTrue(TEXT("AND THE SECOND IS AT THE MOST CROWDED ENEMY, as wide as the first"),
					 Grounds.ContainsByPredicate([&Crowd, Reach](const FCataclysmSkillVisuals::FAsked& One)
					 {
						 return FVector::Dist2D(One.At, Crowd) < 200.0 && FMath::IsNearlyEqual(One.DrawnCm, Reach, Reach * 0.02f);
					 }));
			TestEqual(TEXT("and nobody is pulled"), Pulls.Num(), 0);
		}
		else if (TestEqual(TEXT("HALF AS WIDE: one burst"), Grounds.Num(), 1))
		{
			TestEqual(TEXT("AS WIDE AS IT STRIKES NOW"), Grounds[0].DrawnCm, Reach * 0.5f, Reach * 0.02f);
			if (TestEqual(TEXT("AND THE PULL IS SEEN"), Pulls.Num(), 1))
			{
				TestEqual(TEXT("from as far as it draws"), Pulls[0].DrawnCm, Reach, Reach * 0.02f);
				TestEqual(TEXT("in the colours of the skill"), Pulls[0].DamageType, FName(TEXT("Demonic")));
			}
		}
	}

	// HEAVIEST BODY MOVES A STRIKE TO THE STRONGEST ENEMY: Break the World's pit opens under the user, and the ground breaks where it struck.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
	FWearer User(World, TEXT("Warhammer"), 0);
	UCataclysmSkillTemplate* Break = User.System ? User.Learn(TEXT("Demonic_Warhammer_Ultimate")) : nullptr;
	if (!TestNotNull(TEXT("set-up: Break the World"), Break))
	{
		return false;
	}
	const TPair<const TCHAR*, float> Both[] = {{UCataclysmAreaStrikes::HalfAsWideStat, 1.0f}, {UCataclysmEnemyMoves::PullsGoToTheStrongestStat, 1.0f}};
	Wears(*User.System, Both);
	const FVector Strongest(0.0f, 5.0f * M, 0.0f);
	ACataclysmEnemyCharacter* const Heavy = EnemyAt(World, Strongest);
	// FURTHER FROM THE STRONGEST THAN THE HALVED AREA REACHES, so the pull has somebody to draw.
	EnemyAt(World, FVector(0.0f, -6.0f * M, 0.0f));
	if (Heavy)
	{
		Heavy->SetHealth(50000000.0f);
	}
	TestTrue(TEXT("Break the World is used"), User.UseAimedAt(*Break, FVector(6.0f * M, 0.0f, 0.0f)));
	CataclysmTestWorld::RunClock(World, 1.6f);
	const auto Near = [&Strongest](const FCataclysmSkillVisuals::FAsked& One) { return FVector::Dist2D(One.At, Strongest) < M; };
	const TArray<FCataclysmSkillVisuals::FAsked> Grounds = At(Answer, ECataclysmVisualMoment::Ground);
	TestEqual(TEXT("THE GROUND BREAKS TWICE: under the user, where the pit is, and where the blow struck"), Grounds.Num(), 2);
	TestEqual(TEXT("ONCE AT THE STRONGEST"), Grounds.FilterByPredicate(Near).Num(), 1);
	const TArray<FCataclysmSkillVisuals::FAsked> Pulls = At(Answer, ECataclysmVisualMoment::DevicePulls);
	TestTrue(TEXT("AND THE PULL RUNS TO IT"), Pulls.Num() == 1 && Near(Pulls[0]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksStruckTest,
								 "Cataclysm.SkillLooksArea.WhoeverABlowLandsOnShowsItTheNearestToTheStrikeFirstAndAtMostTwelve",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillLooksStruckTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksAreaTest;
	const FVector Aim(6.0f * M, 0.0f, 0.0f);
	const auto ShownWithin = [](const TArray<FCataclysmSkillVisuals::FAsked>& Hits, const FVector& Where, float Cm)
	{
		return Hits.FilterByPredicate([&Where, Cm](const FCataclysmSkillVisuals::FAsked& One) { return FVector::Dist2D(One.At, Where) <= Cm; }).Num();
	};
	// FOURTEEN WHERE CRATER LANDS, each farther from the landing and so nearer to where the user leapt off.
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FWearer User(World, TEXT("Warhammer"), 0);
		UCataclysmSkillTemplate* Crater = User.System ? User.Learn(TEXT("Demonic_Warhammer_Movement")) : nullptr;
		if (!TestNotNull(TEXT("set-up: Crater"), Crater))
		{
			return false;
		}
		TArray<ACataclysmEnemyCharacter*> Crowd;
		TArray<FVector> Stood;
		for (int32 Index = 0; Index < 14; ++Index)
		{
			Stood.Add(Aim + FVector(-30.0f * Index, Index % 2 ? M : -M, 0.0f));
			Crowd.Add(EnemyAt(World, Stood.Last()));
		}
		TestTrue(TEXT("Crater is used"), User.UseAimedAt(*Crater, Aim));
		CataclysmTestWorld::RunClock(World, 1.6f);
		int32 Struck = 0;
		for (const ACataclysmEnemyCharacter* One : Crowd)
		{
			Struck += WasStruck(One) ? 1 : 0;
		}
		TestEqual(TEXT("set-up: all fourteen are struck"), Struck, 14);
		const TArray<FCataclysmSkillVisuals::FAsked> Hits = At(Answer, ECataclysmVisualMoment::Hit);
		TestEqual(TEXT("TWELVE SHOW IT"), Hits.Num(), CataclysmSkillVisualRows::StruckAtOnce);
		TestEqual(TEXT("AND NOT THE TWO FARTHEST FROM THE LANDING"), ShownWithin(Hits, Stood[12], 10.0f) + ShownWithin(Hits, Stood[13], 10.0f), 0);
	}
	// EIGHT AT EACH OF TWO CENTRES, the second group the closer together.
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FWearer User(World, TEXT("Warhammer"), 0);
		UCataclysmSkillTemplate* Crater = User.System ? User.Learn(TEXT("Demonic_Warhammer_Movement")) : nullptr;
		if (!TestNotNull(TEXT("set-up: Crater again"), Crater))
		{
			return false;
		}
		Wears(*User.System, UCataclysmAreaStrikes::SecondCentreMetresStat, 12.0f);
		const FVector Second = Aim + FVector(0.0f, 11.0f * M, 0.0f);
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const FVector Way = FRotator(0.0f, 45.0f * Index, 0.0f).Vector();
			EnemyAt(World, Aim + Way * 3.0f * M);
			EnemyAt(World, Second + Way * 0.9f * M);
		}
		TestTrue(TEXT("Crater is used with two centres"), User.UseAimedAt(*Crater, Aim));
		CataclysmTestWorld::RunClock(World, 1.6f);
		const TArray<FCataclysmSkillVisuals::FAsked> Hits = At(Answer, ECataclysmVisualMoment::Hit);
		TestEqual(TEXT("TWO CENTRES SHARE THE TWELVE: six at the first"), ShownWithin(Hits, Aim, 4.0f * M), 6);
		TestEqual(TEXT("and six at the second"), ShownWithin(Hits, Second, 4.0f * M), 6);
	}
	// AN ARC GOES THE WAY IT WAS AIMED, although the nearest it strikes stands at its edge. AND WHOM A SWING OUT OF THE SLAG STRIKES SHOWS IT.
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		FWearer User(World, TEXT("Greataxe"), 0);
		UCataclysmSkillTemplate* Cleave = User.System ? User.Learn(TEXT("Demonic_Greataxe_Heavy")) : nullptr;
		if (!TestNotNull(TEXT("set-up: Molten Cleave"), Cleave))
		{
			return false;
		}
		const TPair<const TCHAR*, float> Slag[] = {{UCataclysmStrikeSkill::StrikeFromOwnGroundMetresStat, 10.0f},
												   {UCataclysmStrikeSkill::StrikeFromOwnGroundPercentStat, 50.0f}};
		Wears(*User.System, Slag);
		ACataclysmEnemyCharacter* const AtTheEdge = EnemyAt(World, FRotator(0.0f, 50.0f, 0.0f).Vector() * 2.0f * M);
		TestTrue(TEXT("Molten Cleave is used"), User.UseAimedAt(*Cleave, Aim));
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestTrue(TEXT("set-up: the one at the edge is struck"), WasStruck(AtTheEdge));
		const TArray<FCataclysmSkillVisuals::FAsked> Ways = At(Answer, ECataclysmVisualMoment::Way);
		TestTrue(TEXT("THE ARC GOES WHERE IT WAS AIMED"), Ways.Num() == 1 && (Ways[0].Toward - Ways[0].At).GetSafeNormal2D().X > 0.99);

		TActorIterator<ACataclysmGroundZone> Patch(World);
		if (!TestTrue(TEXT("set-up: it left slag"), static_cast<bool>(Patch)))
		{
			return false;
		}
		const FVector Middle = (Patch->GetActorLocation() + Patch->FarEnd) * 0.5f;
		const FVector Beyond = FVector(Middle.X, Middle.Y, 0.0f) + FVector(3.7f * M, 0.0f, 0.0f);
		TestTrue(*FString::Printf(TEXT("set-up: out of the user's own reach at %.0f cm"), Beyond.Size2D()), Beyond.Size2D() > 5.0f * M);
		EnemyAt(World, Beyond);
		Answer.Asked.Reset();
		TestTrue(TEXT("Molten Cleave is used again"), User.UseAimedAt(*Cleave, Aim));
		CataclysmTestWorld::RunClock(World, 1.0f);
		TestEqual(TEXT("THE ONE STRUCK OUT OF THE SLAG SHOWS IT"), ShownWithin(At(Answer, ECataclysmVisualMoment::Hit), Beyond, 10.0f), 1);
	}
	return true;
}

#endif
