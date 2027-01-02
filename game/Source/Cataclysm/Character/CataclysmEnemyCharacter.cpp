// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmCreatureMovement.h"
// For the walking speed a commanded creature takes from its commander. Issue #2793.
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmMadnessSpread.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmMovement.h"
// For this creature's debuffs passing to whatever stands by its body. #1060.
#include "AbilitySystem/CataclysmContagion.h"
// For Deeper Hurt's pass of a Cripple and a Weaken on death. The Ravager tree rework of 2026-11-24.
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmHealthDebt.h"
// For dropping an ordinary blow whose attacker was frightened before it landed.
// Issue #783.
#include "AbilitySystem/CataclysmFear.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
// For refusing a charge out of a pit. The Warhammer's Crater: "enemies in
// the pit cannot charge or leap."
#include "AbilitySystem/CataclysmTerrain.h"
// For the potion charges a kill adds. Issue #806.
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmRisenImps.h"
#include "AbilitySystem/CataclysmNecromancerArmy.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
// For the stack a kill may build. Issue #1004.
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
// For turning an ability's tag list into a container, the same way a player's
// skill row is read. Issue #519.
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyController.h"
#include "Character/CataclysmEnemyDeath.h"
// For the line that says a creature died, and who struck it last. Issue #2874.
#include "Character/CataclysmHitLog.h"
#include "Character/CataclysmKneel.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmAbyssalWardenBossCharacter.h"
#include "Character/CataclysmChampionCharacter.h"
#include "Character/CataclysmGatekeeperCharacter.h"
// For what a kill drops. The rules live in the item module; this file
// only says when they run and where the result lands.
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Dungeon/CataclysmDungeonModifierEffects.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Items/CataclysmDropRoll.h"
#include "Player/CataclysmGameMode.h"
#include "Items/CataclysmDroppedItem.h"
#include "Player/CataclysmPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
// For loading the hit-reaction clips by path. Issue #745.
#include "UObject/SoftObjectPath.h"
#include "Save/CataclysmSaveWriter.h"
#include "Empire/CataclysmSeedMix.h"

namespace
{
	/** Half-height and radius of the collision capsule, in centimetres. */
	constexpr float EnemyCapsuleRadius = 48.0f;
	constexpr float EnemyCapsuleHalfHeight = 80.0f;

}

// A SINGLE MELEE SWING AT ONE TARGET, which is what Cinderslash carries in the
// weapon skill matrix. Not area damage, so it can be evaded.
const TCHAR* ACataclysmEnemyCharacter::BasicAttackTags =
	TEXT("Type.Strike, Type.Melee");

// RUNS THROUGH WHAT IT HITS AND SHOVES IT ASIDE. Furnace Charge and Flamedart
// carry Type.Strike with Keyword.Charge; the stagger is this one's own, because
// it displaces.
const TCHAR* ACataclysmEnemyCharacter::ChargeTags =
	TEXT("Type.Strike, Type.Melee, Keyword.Charge, Keyword.Stagger");

ACataclysmEnemyCharacter::ACataclysmEnemyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCataclysmCreatureMovement>(
		  ACharacter::CharacterMovementComponentName))
{
	// Every enemy is on the Monsters side, so no skill of one enemy's can hit
	// another. The exception the design asks for -- Madness, where "the enemy
	// attacks anything nearby, friend or foe" -- is a change of attitude for a
	// tagged actor and not a change of side. Issue #163 builds it.
	TeamId = UCataclysmTeams::IdFor(ECataclysmTeam::Monsters);

	// Its own brain, possessed as soon as it exists. Without both of these an
	// enemy stands where it was spawned for its whole life: nothing else in the
	// project gives a non-player pawn a controller.
	AIControllerClass = ACataclysmEnemyController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// It turns to face where it is walking, like the player character does.
	// Without this the cylinder slides sideways and there is no way to tell from
	// looking at it which way it thinks it is going.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 480.0f, 0.0f);

	AbilitySystemComponent = CreateDefaultSubobject<UCataclysmAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);

	// Minimal replication: no client owns an enemy, so no client needs full
	// gameplay effect data for one. Tags and cues are enough to drive visuals.
	// A dungeon floor can hold a great many enemies and this is where the
	// bandwidth goes if it is set wrong.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	// Three sets, not five. An enemy has no attribute points to spend and no
	// class tree, so the primary attribute set and the class resource set would
	// be dead weight replicated on every spawn, and a dungeon floor can hold a
	// great many enemies.
	VitalAttributes = CreateDefaultSubobject<UCataclysmVitalAttributeSet>(TEXT("VitalAttributes"));
	CombatAttributes = CreateDefaultSubobject<UCataclysmCombatAttributeSet>(TEXT("CombatAttributes"));
	ResistanceAttributes = CreateDefaultSubobject<UCataclysmAllResistanceAttributeSet>(TEXT("ResistanceAttributes"));

	// A stand-in body, for the same reason the player has one: this project's
	// own Content folder holds no meshes at all, so without it an enemy is an
	// invisible capsule and there is no way to tell whether one is there.
	//
	// Slightly wider and shorter than the player's, so the two can be told
	// apart at a glance while both are cylinders.
	GetCapsuleComponent()->InitCapsuleSize(EnemyCapsuleRadius, EnemyCapsuleHalfHeight);

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(RootComponent);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(
		(EnemyCapsuleRadius * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		(EnemyCapsuleRadius * 2.0f) / ACataclysmCharacterBase::BasicShapeSize,
		(EnemyCapsuleHalfHeight * 2.0f) / ACataclysmCharacterBase::BasicShapeSize));

	// Found by path rather than referenced as an asset, because these are engine
	// content. A failure here is not fatal: the capsule is still there and still
	// takes damage, it is just invisible.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(CylinderMesh.Object);
	}

	// NO ENEMY SIMULATES CLOTH. Issue #1545. Three of the Paragon models the
	// creatures wear carry cloth -- Rampage on the Brute, SM_Countess on the
	// Succubus and GruxMolten on the Abyssal Warden -- and with it simulating,
	// Unreal 5.8 stopped the editor in a Horde fight with "Assertion failed:
	// bPrevious" at GPUSkinVertexFactory.cpp line 1348: the renderer found a
	// cloth model's current simulated-cloth buffer missing.
	// Cataclysm.Debug.ClothStress reproduces it in a few minutes.
	//
	// WHY SWITCHING IT OFF STOPS IT. The renderer keeps two cloth buffers for a
	// model, and the check that failed is inside the two-buffer path, which it
	// enters only once it has been handed cloth data for that model. With both
	// switches below, USkeletalMeshComponent::
	// GetUpdateClothSimulationData_AnyThread hands it an empty map every frame,
	// so that path is never entered.
	//
	// BOTH SWITCHES, FOR DIFFERENT REASONS. bAllowClothActors off means no cloth
	// simulation is ever created for the mesh, which is also what stops a Horde
	// arena simulating cloth on dozens of creatures every frame.
	// bDisableClothSimulation on is what that renderer call reads, so it holds
	// even if something creates a simulation later.
	//
	// WHAT IT COSTS, approved by the project owner on 2026-09-10: the cloth on
	// those three creatures follows their animation instead of swinging. See
	// docs/DECISIONS.md.
	GetMesh()->bAllowClothActors = false;
	GetMesh()->bDisableClothSimulation = true;

	// A CREATURE THAT IS NOT DRAWN ADVANCES ITS ANIMATION ONE FRAME IN FOUR, and a drawn one every frame. Issue #3032.
	// The engine's own switch for it; the figures are given when the body registers. See `HiddenAnimationEveryNthFrame`.
	GetMesh()->bEnableUpdateRateOptimizations = true;
	GetMesh()->OnAnimUpdateRateParamsCreated.BindStatic(&ACataclysmEnemyCharacter::SetAnimationRates);

	// EVERY ENEMY TICKS, BECAUSE A CHARGE ADVANCES PER FRAME.
	// `ACataclysmCharacterBase` turns ticking off, and AdvanceCharge cannot be
	// driven by the brain instead: the brain thinks four times a second and a
	// charge covers metres in one of those. Issue #491.
	//
	// WHAT IT COSTS A CREATURE THAT NEVER CHARGES: one boolean test a frame.
	// Tick below returns immediately unless a charge is running.
	PrimaryActorTick.bCanEverTick = true;
}

void ACataclysmEnemyCharacter::SetAnimationRates(FAnimUpdateRateParameters* Rates)
{
	if (!Rates)
	{
		return;
	}

	// DRAWN: EVERY FRAME, however small on the screen. The engine's own rule skips frames for a small body. With this
	// flag it reads a list of skipped frames by level of detail instead, and an empty list skips none.
	Rates->bShouldUseLodMap = true;
	Rates->LODToFrameSkipMap.Reset();

	Rates->BaseNonRenderedUpdateRate = HiddenAnimationEveryNthFrame;
}

void ACataclysmEnemyCharacter::HandleDeath()
{
	// NOBODY'S TARGET IS NOBODY'S KILL: Demonic Guide's guide does not die. Issue #2860, the owner's play-test of
	// 2026-11-23: "sometimes he manages to die." Its health is held at its maximum (`bCannotBeHurt`), so no write to
	// health reaches here for it; but a rule that kills by calling this outright after writing health to nought --
	// Epidemic's chain ending, Infernal Sacrifice eating an ally, a drained delayed blow or health debt -- skips that
	// hold. BEFORE THE MARK, so it is not marked dead either, and every rule that asks `IsDead` still finds it standing.
	if (IsNeverATarget())
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s is the floor's guide and nobody's target; it was not killed."), *GetName());
		return;
	}

	if (!UCataclysmSkillEffects::MarkDead(this))
	{
		// Already dead, or its death is being marked by a call this one is inside (issue #2871). Nothing here is safe
		// to run twice.
		return;
	}

	// STUNNED OR NOT, IT FALLS NOW: the knee fades under the clip of its death.
	FCataclysmKneel::Refresh(this);

	// AND THE LOG SAYS THE CREATURE DIED, which it did not until issue #2874. On 2026-11-24 a Boss Brute's swing killed
	// the owner 0.36 s after the owner's 438 critical on it, and nothing could say whether the Brute was already dead.
	// AT `Display`, the level the hit log's lines use, so the death sits among the blows in a play session's log, and
	// ONCE: below the mark, which refuses a second death. Its health is read now, before anything below can move it.
	if (AbilitySystemComponent)
	{
		const FCataclysmLastBlow& Last = AbilitySystemComponent->GetLastBlow();
		UE_LOG(LogCataclysm, Display, TEXT("%s"), *FCataclysmHitLog::CreatureDeathLine(
			this,
			AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()),
			AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()),
			Last.IsOnRecord() ? Last.Attacker.Get() : nullptr));
	}

	// AND A CREATURE CARRYING HORDE LEADER RALLIES WHAT IS LEFT OF ITS PACK.
	// "On death, all nearby enemies become enraged, increasing their attack
	// speed and movement speed for 5 seconds."
	//
	// AFTER THE MARK AND NOT BEFORE IT, so it cannot run twice, and so the
	// dying creature is already dead when its allies are found -- which is
	// what stops it rallying itself.
	UCataclysmEnemyModifiers::RallyAlliesOnDeath(this);

	// AND A MAD ENEMY'S DEATH: the other of the two of Folie à Deux comes back to itself, and Contagious maddens the nearest.
	UCataclysmMadnessSpread::NoteDeath(this);

	// AND WHAT DEATH'S MODIFIERS DO AT A DEATH, 2026-11-24, ahead of their window: Final Curse curses the player, a
	// creature Shadow Step hid is seen to fall, and one Spectral Shift had out of existence is back in it. After the
	// mark, as the rally is, so it runs once.
	UCataclysmEnemyModifiers::NoteDeathOfACarrier(this);

	// A CREATURE DYING IS ONE OF THE FIVE EVENTS SECTION 6 WRITES ON, and it
	// is the one that fires most: it is what stops a player killing a boss,
	// quitting, and coming back to find it alive again.
	//
	// AFTER THE MARK RATHER THAN BEFORE IT, WHICH IS THE OPPOSITE OF THE
	// PLAYER'S. The gather skips a dead creature, and that is exactly what is
	// wanted here: the record should show the creature gone. The player's own
	// death wants the opposite, so its write is placed above its mark.
	//
	// THE WRITE IS ASYNCHRONOUS, so this costs the frame the time to build
	// the JSON and no more. Several creatures dying together share one write,
	// because the run record is written at most once a frame.
	UCataclysmSaveWriter::NoteTriggerIn(GetWorld(),
										ECataclysmSaveTrigger::CreatureDied);

	// WHATEVER IT WAS DOING STOPS. A charge already in flight is the one that
	// matters: it advances per frame from Tick and would otherwise carry the
	// corpse across the room. The same reasoning as being stunned mid-charge,
	// issue #499.
	CancelCharge();

	// AND AN ORDINARY BLOW STILL WAITING FOR ITS SWING IS NOT DEALT. Issue
	// #783, ruled 2026-11-02: a creature that dies between ordering a swing and
	// the swing connecting did not land it. `LandPendingBasicAttack` asks
	// `IsDead` as well, for a caller that is not Tick.
	ForgetPendingBasicAttack();

	// AND WHAT AN ATTACK WAS SHOWING ON ITS BODY FADES. Tick, which ends it otherwise, stops below.
	WindUpLook.End();

	// AND SO DOES EVERY PER-FRAME JOB THE CREATURE HAD, which matters more
	// than it looks now that the body stays on screen for a clip's length.
	// The Abyssal Warden's UpdateLoopingAnimation runs from Tick and would
	// put an idle loop back over the death pose within a frame or two, since
	// a corpse has no velocity and therefore reads as standing. The Brute's
	// Tick keeps a rock and a crater in step with a wind-up that is no longer
	// happening. Neither of those checks whether the creature is dead, and a
	// check in each would be a thing every future creature had to remember.
	//
	// IT DOES NOT STOP THE ANIMATION. AActor::SetActorTickEnabled sets
	// PrimaryActorTick and nothing else; a skeletal mesh component has its
	// own tick function and that is what evaluates the clip, so the death
	// animation plays out with the actor's own Tick switched off.
	SetActorTickEnabled(false);

	// DisableMovement CLEARS THE VELOCITY TOO, so there is no separate call to
	// stop it. UCharacterMovementComponent::OnMovementModeChanged runs
	// StopMovementKeepPathing when the new mode is MOVE_None -- "Kill velocity
	// and clear queued up events". A StopMovementImmediately beside this was
	// written first and proved to be doing nothing: removing it failed no test,
	// which is how it was found.
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
	}

	// The capsule stops blocking, so a corpse on its way out cannot push the
	// player around or stand in the way of another creature for the frame it
	// has left.
	SetActorEnableCollision(false);

	// AND IT LEAVES THE CROWD, for the same reason: the living steer round
	// every agent the crowd holds, and a corpse whose capsule blocks nothing is
	// not one of them. Ruled 2026-11-02; the controller says how.
	if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		Brain->LeaveTheCrowdAtDeath();
	}

	// WHAT IT DROPPED, before the actor goes away. How much and how good both
	// follow from this creature's own rarity, which it already knows as a Step
	// from 0 to 5.
	//
	// THE SEED IS THIS CREATURE AND THE MOMENT IT DIED, so two creatures dying
	// in the same frame do not drop identical loot, and so a run is not
	// reproducible in a way a player could exploit. A shared stream would make
	// every kill in a frame the same.
	//
	// THE PLAYER'S MAGIC FIND AND LOOT QUANTITY ARE READ HERE, AND UNTIL ISSUE
	// #896 THIS PASSED CONSTANTS. The comment that stood here said nothing
	// computed a character's stats at the moment of a kill. That had stopped
	// being true: UCataclysmEquipmentComponent::RefreshAttributes writes them
	// on every equipment change and ACataclysmPlayerCharacter::
	// ApplyChosenClassStats writes them on possession, so three affixes were
	// granting numbers no roll ever read.
	//
	// A WORLD WITH NO PLAYER STILL GETS THE BASELINES, which is what
	// PlayerLootStats answers, so every automation test that kills a creature
	// directly is unchanged by this.
	//
	// THE ENEMY'S OWN MAGIC FIND IS ADDED ON TOP INSIDE SpawnDropsFor rather
	// than here. A rarer creature carries up to +500% of its own, and it is
	// added to the player's rather than multiplied by it.
	if (UWorld* World = GetWorld())
	{
		float MagicFind = 0.0f;
		float LootQuantity = UCataclysmDropRoll::BaselineLootQuantity;
		UCataclysmDropSpawner::PlayerLootStats(World, MagicFind, LootQuantity);

		// AND THE FLOOR'S OWN BONUS, FOR A BOSS AND NOTHING ELSE. Judgment Zones pays
		// for the damage its radiant ground did: once the player has taken the row's
		// five ticks, a boss on that floor drops as though they carried more magic
		// find. The row says "increases BOSS loot quality", so this asks IsBoss().
		//
		// THE ARITHMETIC IS IN THE RULE LIBRARY AND THE LOOKUP IS NOT, which is the
		// same split `UCataclysmEnemyScore::FloorFor` above is written for.
		// `JudgmentZonesMagicFindIn` finds the floor through `GetAuthGameMode`, and an
		// automation world has no authority game mode, so a test reaches the
		// arithmetic and cannot reach the lookup. A floor without the row, or one that
		// has not been earned, answers nothing and this line changes no roll.
		MagicFind = UCataclysmDungeonModifierEffects::JudgmentZonesMagicFindFor(
			MagicFind, IsBoss(),
			ACataclysmDungeonGameMode::JudgmentZonesMagicFindIn(World));

		// A CREATURE BROUGHT BACK PAYS NOTHING A SECOND TIME, the project owner's
		// decision of 2026-09-17: its first death already paid. Issues #1820 and #41.
		// See `bRisenFromTheDead`. The drop roll and the experience below are the two
		// payments, and both ask this; nothing else on this path changes.
		const bool bPays = PaysForItsDeath();

		// AND WHAT THE CITY THE DUNGEON STANDS ON GIVES (issue #2781): its Treasurer and Artisan upgrades, none for a
		// fallen city (X1). The magic find adds and the loot quantity multiplies here, before anything rolls (X2, X3);
		// the materials, the gold and the experience take theirs below. Asking draws nothing.
		FCataclysmCityDungeonRewards CityRewards = ACataclysmDungeonGameMode::CityRewardsIn(World);
		MagicFind += CityRewards.MagicFindIncreased;
		LootQuantity *= CityRewards.LootMore;

		// AND TWICE AS MUCH ON THE DARK FLOOR A CHASM LEADS TO (`ThoseInTheDarkLootMore`, the owner's "increase the loot
		// drops by a significant amount", 2026-12-26), 1 anywhere else. Asking draws nothing.
		LootQuantity *= ACataclysmDungeonGameMode::DarkFloorLootMoreIn(World);

		// AND THE GAP BETWEEN THE DUNGEON'S SCORE AND THE PLAYER'S (issue #2824, slice c; rule D and the owner's 25% loot
		// floor, 2026-11-22; the per-tier start of the cut, issue #2853, 2026-11-24): full from the tier's start, 1.4 of
		// a tier width over the dungeon at tier 1 down to 0.8 at tiers 7 and 8, to 0.25 under it, up to 25% more above,
		// down to 5% experience and 25% loot below. The loot factor reaches the loot quantity and the gold multiplier
		// through `KillLootFor`, once the tree's gold multiplier is known below; the experience takes its own factor at
		// the grants. Both 1 outside an empire dungeon or with nobody playing (`PowerGapRewardsIn`). Asking draws nothing.
		const FCataclysmPowerGapRewards GapRewards = ACataclysmDungeonGameMode::PowerGapRewardsIn(World);

		// Its identity, a salt of its own ("dr") and the clock, through the mix: issue #2749's placement seeding slice; until it this was their XOR, so creatures made or killed together, with neighbouring identities and one clock, drew related rolls.
		FRandomStream Stream(CataclysmSeedMix::Mix(static_cast<int32>(GetUniqueID()), 0x6472,
			static_cast<int32>(World->GetTimeSeconds() * 1000.0f)));

		// THE EMPIRE UPGRADE TREE'S DROP RULES FOR THIS FLOOR, none outside a dungeon of the empire. Issue #2741 slice 5b:
		// Scavenger's chance reaches the kill's own materials below; the other two are rolled after the gold. Asked
		// before the paying branch and drawing nothing from the stream, so a kill that pays nothing is as it was.
		const FCataclysmEmpireTreeDropRules TreeDrops = ACataclysmDungeonGameMode::EmpireTreeDropRulesIn(World);

		// AND THE MAGIC FIND THE GOLD HELD GIVES (issue #2741 slice 6c, B6): Venture Capital's.
		MagicFind += TreeDrops.MagicFindFromGold;

		// AND HOW MUCH MORE LOOT AND EXPERIENCE THE TREE'S NODES OF 2027-01-01 MAKE AN ENEMY WORTH: Quality over Quantity,
		// Architect of Greed and Lessons of War. LOOT IS ALL AN ENEMY LEAVES, its gold too. The experience goes with the
		// city's, which is "more" as these are.
		LootQuantity *= TreeDrops.LootMore;
		CityRewards.ExperienceMore *= ACataclysmDungeonGameMode::EnemyExperienceTimesIn(World, ModifierRows.Num());

		// AND WHAT A BOSS IS WORTH BY THE HIGH ROLLER, all of it, and by THE COLLECTOR'S DECREE, its items. 2027-01-01.
		const ACataclysmDungeonGameMode::FBossPay BossPay =
			bPays ? ACataclysmDungeonGameMode::BossPayIn(World, *this) : ACataclysmDungeonGameMode::FBossPay();
		const bool bDropsAnything = bPays && BossPay.Times > 0;
		LootQuantity *= static_cast<float>(FMath::Max(1, BossPay.Times) * BossPay.ItemsTimes);

		// THE LOOT FACTOR, ON THE LOOT QUANTITY (so the gear, the materials, the tree's extra drops and the gems) AND ON
		// THE GOLD MULTIPLIER (the tree's times the city's), in one function a test can call: issue #2824, slice c.
		const FCataclysmPowerGapKillLoot KillLoot = FCataclysmPowerGapRule::KillLootFor(
			LootQuantity, TreeDrops.GoldMultiplier * CityRewards.GoldMore * TreeDrops.LootMore * BossPay.Times, GapRewards);
		LootQuantity = KillLoot.LootQuantity;

		// THE RUNG IT PAYS AS, which is its own unless a subclass says otherwise, and its random gear as that rung's
		// unless a subclass gives a count; then what it wore. Issue #1308; see `RarityStepItPaysAs`.
		if (bDropsAnything)
		{
			UCataclysmDropSpawner::SpawnDropsFor(
				World, RarityStepItPaysAs(), MagicFind, LootQuantity, GetActorLocation(),
				Stream, /*bMarked=*/bRaisedByARule, /*bInfested=*/false, RandomGearDropsGiven(),
				/*MaterialCountGiven=*/-1, TreeDrops.LowTierMaterialExtraChance, ECataclysmRarity::Everyday,
				CityRewards.MaterialsMore * TreeDrops.MaterialsMultiplier, /*bTheCataclysmBossesPiece=*/false,
				/*GearMore=*/AbominationGearMore, // A lair's Cursed Abomination pays more gear (L6). Issue #51 slice B5.
				ECataclysmRarity::Cataclysmic, /*bAPlacedBossesGuaranteedItem=*/false,
				// TWICE THE ROLLED GEAR ON A COW LEVEL, once elsewhere: the owner's choice of 2026-12-04. Asking draws
				// nothing, so a kill anywhere else is as it was.
				/*RolledGearTimes=*/ACataclysmGameMode::GearRollsIn(World));
			DropWhatItWore(World, GetActorLocation(), Stream, MagicFind);

			// AND ITS GOLD, LAST, so the piles draw on the stream after every item and leave each item as it was. The
			// rung it pays as sets how many piles; the tier and the floor set how much each holds. None where the
			// character playing has no balance to put it in, which is a world with nobody playing (`GoldDropsIn`). A
			// Solo Self-Found character's kills drop gold for its own balance. Issue #2742.
			if (UCataclysmDropSpawner::GoldDropsIn(World))
			{
				UCataclysmDropSpawner::SpawnGoldFor(World, RarityStepItPaysAs(), GetActorLocation(), Stream,
													KillLoot.GoldMultiplier);
			}

			// AND THE TREE'S EXTRA DROPS AFTER THE GOLD, so every draw above is as it was, and a kill with none of the
			// nodes bought draws nothing more. At the rung it pays as, as everything above is. Issue #2741 slice 5b.
			static_assert(UCataclysmDropSpawner::FirstBossRarityStep == FirstBossRarityStep,
						  "A placed Boss's guaranteed items are no longer rolled at the first rung IsBoss calls a boss");
			UCataclysmDropSpawner::SpawnTheTreesExtraDropsFor(World, RarityStepItPaysAs(), MagicFind, LootQuantity,
															  GetActorLocation(), Stream, TreeDrops,
															  /*bMarked=*/bRaisedByARule);

			// AND ITS GEMS, LAST, FROM A STREAM OF THEIR OWN seeded from this one, so every draw above is as it was.
			// At the rung it pays as, with the magic find and loot quantity everything above rolled with. Issue #46,
			// slice G5.
			UCataclysmDropSpawner::SpawnGemsFor(World, RarityStepItPaysAs(), MagicFind, LootQuantity, GetActorLocation(),
												Stream, /*bMarked=*/bRaisedByARule);

			// AND THE CATACLYSM BOSS'S ONE PIECE OF THE NEXT TIER'S BEST, LAST, so every draw above is as it was, and
			// nothing for any other rung. Issue #2853, the owner's ruling of 2026-11-24: "The next tier's best
			// (Recommended)". One piece whatever the loot quantity or the gap rule's loot factor: the owner said "always".
			static_assert(UCataclysmDropSpawner::CataclysmBossRarityStep == ACataclysmDungeonGameMode::CataclysmBossRung,
						  "The Cataclysm Boss's piece is no longer dropped at the rung the Gatekeeper is placed at");
			// TWO UNDER THE COLLECTOR'S DECREE, whose last boss it is.
			for (int32 Piece = 0; Piece < BossPay.ItemsTimes; ++Piece)
			{
				UCataclysmDropSpawner::SpawnTheCataclysmBossesPieceFor(World, RarityStepItPaysAs(), MagicFind,
																	   GetActorLocation(), Stream,
																	   /*bMarked=*/bRaisedByARule);
			}

			// AND MARKED PREY'S TWO MORE ITEMS, from a stream of the floor's. 2027-01-01.
			ACataclysmDungeonGameMode::DropTheMarkedPreysItemsIn(World, *this, MagicFind, LootQuantity);
		}

		// AND THE EXPERIENCE, which is this creature's Enemy Score. Issue #926.
		// `docs/Cataclysm_GDD_v2.md` section XII: "An enemy's Enemy Score IS the
		// experience it grants." Nothing separate is stored or tuned, so the
		// difficulty tier, the dungeon's kind, how deep this floor is and this
		// creature's rarity all already move it.
		//
		// HERE RATHER THAN INSIDE THE DROP ROLL, although both happen on the
		// same death and both read the player. A drop is rolled and a score is
		// computed; folding one into the other would make the loot code the
		// place experience comes from, which is where nobody would look for it.
		//
		// A SCORE OF ZERO OR LESS GRANTS NOTHING, and that is a real case rather
		// than defensive coding. The depth term is large and negative near a
		// dungeon entrance, so at difficulty tier 1 the first floors score a
		// Common enemy below zero: measured, three floors of fifty. Nothing here
		// checks for it, because `GrantExperience` already ignores an amount of
		// zero or less and doing it twice would invite the two to disagree.
		// NAMED `Watching` AND NOT `Controller`, because this creature is an
		// APawn and APawn already has a member of that name -- its own AI
		// controller. Shadowing it compiles nowhere and reads as though the
		// creature were awarding experience to itself.
		if (APlayerController* Watching = World->GetFirstPlayerController())
		{
			ACataclysmPlayerState* State =
				Watching->GetPlayerState<ACataclysmPlayerState>();
			// LESS WHAT THE PLAYER'S OWN STATS HOLD BACK. Issue #1833: "Kills no
			// longer generate any experience". `GrantExperience` stays the first
			// thing inside the gate, which a Python test reads as text.
			if (State && bPays)
			{
				// THE CITY'S "MORE EXPERIENCE" DOUBLES THE CREATURE'S FIGURE (issue #2781, X4), and the skills' share
				// below follows it (ruling 1). THEN THE POWER SCORE GAP'S FACTOR, rounded to a whole point (issue #2824,
				// slice c), and the skills' share follows that too.
				State->GrantExperience(State->ExperienceAfterGain(GapRewards.ExperienceFrom(CityRewards.ExperienceFrom(
					UCataclysmEnemyScore::ExperienceForAKill(UCataclysmEnemyScore::FloorIn(World), RarityStepItPaysAs())))));

				// AND THE SAME EXPERIENCE TO THE SKILLS THAT HURT IT, by the share of its health each removed. Issue
				// #2764, ruled 2026-11-19. The character's own grant above is unchanged. AND A QUARTER OF IT TO EACH SKILL
				// IN EFFECT THAT HURT IT NOT AT ALL -- an aura switched on, or a skill used in the last ten seconds (issue
				// #3030) -- so a creature the basic attack alone killed still pays the aura that was on.
				State->GrantSkillExperience(State->ExperienceAfterGain(GapRewards.ExperienceFrom(CityRewards.ExperienceFrom(
												UCataclysmEnemyScore::ExperienceForAKill(UCataclysmEnemyScore::FloorIn(World),
																						 RarityStepItPaysAs())))),
											HealthRemovedBySkill, MaxHealthForTheSkillSplit());
			}

			// AND A KILL CLEARS WHAT THE KILLER OWES. Issue #997. The
			// Masochist's The Reckoning keystone reads "the debt is cleared only
			// by killing an enemy", and this is the one place a kill is known
			// about at all.
			//
			// ON THE PAWN AND NOT ON THE PLAYER STATE, which is the difference
			// from the experience above. Attributes live on the pawn's ability
			// system; the player state is where a level and its experience live.
			//
			// NOTHING HAPPENS FOR ANY OTHER CHARACTER. `ClearOnKill` refuses
			// every ability system without that keystone's flag, so an ordinary
			// deferred cost is still owed after a kill.
			UCataclysmHealthDebt::ClearOnKill(Watching->GetPawn());

			// AND A KILL MAY BUILD A STACK. Issue #1004. The Masochist's
			// Carnage keystone reads "Killing an enemy while above 75 Fervour
			// grants a stack of Carnage for 8 seconds, up to 10 stacks."
			//
			// THE FERVOUR TEST IS NOT HERE. It is a property of the killer at
			// the moment of the kill, so it is read where the stack is granted.
			// This file's job is to say that a kill happened and to whom.
			//
			// THE THIRD THING A KILL DOES, after the experience above and the
			// health debt beside it. All three find the player through the same
			// controller, and the two that touch attributes read the pawn.
			UCataclysmStacks::NoteEnemyKilled(Watching->GetPawn());

			// AND A KILL FILLS THE POTION SLOTS, by how strong this creature
			// was. Issue #806. ONLY A DEATH THAT PAYS, like the experience and
			// the drops above: a creature risen from the dead has already filled
			// them once, and one marked to die unpaid pays nothing at all.
			if (bPays)
			{
				UCataclysmPotions::NoteEnemyKilled(Watching->GetPawn(), RarityStep);
			}

			// AND THE KILLER'S RUNNING SKILLS ARE TOLD. Issue #37. The Axe's
			// Butcher's Heat: "every enemy you kill while it lasts grants 1%
			// more damage and adds another second to the heat." Nothing else
			// listens; a buff that does not count kills ignores it.
			//
			// THE FOURTH READER OF THIS EVENT, after the experience, the health
			// debt and the stack above. All four find the player through the
			// same controller, and the three that touch a character read the
			// pawn.
			// AND WHO DIED, so Butcher's Heat's row drops its cut where this creature fell (DEM-AXE-P-6, 2026-12-18).
			UCataclysmSkillTemplate::NoteKill(Watching->GetPawn(), this);

			// AND WHAT THIS CREATURE WAS SUFFERING FROM MAY PASS TO WHATEVER
			// STANDS BY ITS BODY. Issue #1060. The Masochist's Empathic Link:
			// "When an enemy dies, its debuffs have a 2% chance per point to
			// pass to a random enemy within 6 metres."
			//
			// THE FOURTH THING A KILL DOES, and the first that reads the dying
			// creature rather than only the player. The debuffs are this
			// creature's; the chance is the player's stat and the effects are
			// credited to the player, which is why both actors are passed.
			//
			// AFTER THE COLLISION IS SWITCHED OFF ABOVE, which is what keeps the
			// body out of its own search: `FindEnemiesInSphere` runs a sphere
			// overlap and refuses the dead, and this creature is both by now.
			//
			// ITS RETURN VALUE IS DROPPED, the same as the three calls above.
			// Zero is the ordinary answer for every kill in the game, because
			// the chance is zero without the node.
			UCataclysmContagion::SpreadOnDeath(this, Watching->GetPawn());
		}
	}

	// AND ITS DISEASE PASSES TO THE TWO NEAREST ENEMIES, with whatever a row adds
	// to that or gives another ailment. Issue #919, the design document's own
	// rule for Disease, built 2026-10-06.
	//
	// OUTSIDE THE KILLER'S BLOCK ABOVE, because the rule asks who APPLIED the
	// ailment and not who landed the last blow or who is watching. The ailments
	// are read off this creature's own running effects, which `MarkDead` leaves
	// in place.
	//
	// AND WHOEVER HAS A DAMAGE OVER TIME AILMENT ON THIS CREATURE HEARS THAT IT
	// DIED, FIRST. Ruled 2026-10-07: `afflicted_death`, with this creature and its
	// maximum health. Before the spread, so what a row does on hearing it lands
	// before the ailments pass on by themselves.
	UCataclysmContagion::AnnounceAfflictedDeath(this);
	UCataclysmContagion::SpreadFromTheDying(this);

	// AND A CRIPPLE OR A WEAKEN PASSES TO THE NEAREST ENEMY, FOR AN APPLIER HOLDING DEEPER HURT. The Ravager tree
	// rework of 2026-11-24: "When an enemy you have Crippled or Weakened dies, its Cripple and Weaken pass to the
	// nearest enemy within 1 metre per point." Outside the killer's block for the reason the spread above is: the
	// sentence asks who applied the effect, which is read off this creature's own running effects. Nought for every
	// death of a creature no holder of the node crippled or weakened.
	UCataclysmDebuffs::PassCrippleAndWeakenOnDeath(this);

	// AND A CREATURE THAT DIES CURSED MAY RISE AS AN IMP FOR WHOEVER CURSED IT.
	// Issue #1479, the Ritualist's starting node: "An enemy that dies carrying a
	// curse you laid on it rises as a lesser imp that fights for you".
	//
	// OUTSIDE THE KILLER'S BLOCK ABOVE, because the sentence asks who laid the
	// curse and not who landed the last blow: a minion's kill of a cursed enemy
	// raises an imp too. The curse is read off this creature's own running
	// effects, which `MarkDead` leaves in place.
	UCataclysmRisenImps::RiseOnDeath(this);

	// AND A CREATURE THAT DIES UNDER A RISING CURSE RISES FOR WHOEVER LAID IT. Issue #2885, the Death draft's N5, slice
	// DS3: the Greataxe's Death Rattle, "any that dies while it rattles rises at once as a husk". Beside the risen imp
	// and for the same reason, outside the killer's block: the sentence asks who laid the curse. Inert for every
	// creature no such curse was laid on: a component lookup.
	UCataclysmRisingCurse::RiseFromDying(this);

	// AND AN ENEMY KILLED BY A NECROMANCER'S ARMY MAY RISE FOR IT: Carrion Host and Harvest of the Host for a permanent
	// minion's kill, The Restless Dead for any kill of its commander's side (the Death line's finishing slice B,
	// 2026-11-26). Beside the curses' rises, outside the killer's block, reading the last blow itself.
	UCataclysmNecromancerArmy::EnemyDied(this);

	// AND ALL IT DROPS LIES ON THE FLOOR NOW, which a Cataclysm's boss's way out asks to know.
	ACataclysmDungeonGameMode::NoteTheLootHasFallen(*this);

	// WHAT DYING LOOKS LIKE, AND HOW LONG THE BODY IS KEPT FOR IT. Before
	// issue #522 a creature played nothing and was gone within a frame.
	// LONGER FOR ONE THAT IS TO RISE AGAIN WHERE IT FELL (Endless Ranks, 2027-01-01), whichever of the two came first: the
	// death is told to the floor's rules before this or after it.
	CorpseSeconds = FMath::Max(PlayDeathAnimation(), BodyKeptForSeconds);

	if (UWorld* World = GetWorld())
	{
		FTimerDelegate Removal =
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				Destroy();
			});

		if (CorpseSeconds > 0.0f)
		{
			// BUT FOR ONE THAT LIES ON (`LiesDeadSeconds`).
			CorpseSeconds += LiesDeadSeconds();
			// THE BODY OUTLIVES THE KILLING BLOW BY ITS CLIP, and one that lies on by
			// `LiesDeadSeconds` more (added just above). Removing
			// it any earlier would cut the animation off part way through,
			// and keeping it any longer is a design decision about corpses
			// that has not been made. UCataclysmEnemyDeath::CorpseSecondsFor
			// is where it would be made.
			World->GetTimerManager().SetTimer(CorpseRemoval, Removal, CorpseSeconds,
										  /*bLoop=*/false);
		}
		else
		{
			// NOTHING TO PLAY, SO NOTHING TO WAIT FOR. A creature with no art
			// goes on the next tick, which is what every creature did before
			// this. It is stated rather than left as an accident: five of the
			// seven vertical slice creatures reach it every time they die.
			CorpseRemoval = World->GetTimerManager().SetTimerForNextTick(Removal);
		}
	}
}

void ACataclysmEnemyCharacter::KeepTheBodyFor(float Seconds)
{
	BodyKeptForSeconds = FMath::Max(BodyKeptForSeconds, Seconds);
	UWorld* World = GetWorld();
	if (!World || !CorpseRemoval.IsValid())
	{
		return; // ITS DEATH IS NOT OVER YET, and reads the figure when it is (`HandleDeath`).
	}
	CorpseSeconds = FMath::Max(CorpseSeconds, BodyKeptForSeconds);
	World->GetTimerManager().ClearTimer(CorpseRemoval);
	World->GetTimerManager().SetTimer(CorpseRemoval, FTimerDelegate::CreateWeakLambda(this, [this]() { Destroy(); }),
									  CorpseSeconds, /*bLoop=*/false);
}

float ACataclysmEnemyCharacter::FallSeconds() const
{
	return DiedWith ? DiedWith->GetPlayLength() : 0.0f;
}

void ACataclysmEnemyCharacter::GetUpAgain(float Seconds, int32 ToRung)
{
	USkeletalMeshComponent* const Body = GetMesh();
	UWorld* const World = GetWorld();
	if (!Body || !World || Seconds <= 0.0f)
	{
		return;
	}
	if (DiedWith && DiedWith->GetPlayLength() > 0.0f)
	{
		// FROM THE POSE IT LIES IN BACK TO THE ONE IT WAS HIT IN. Through the one helper, as its fall was.
		UCataclysmCreatureAnimInstance::PlayLoop(Body, DiedWith, /*bLooping=*/false,
												 /*PlayRate=*/-DiedWith->GetPlayLength() / Seconds,
												 /*StartSeconds=*/DiedWith->GetPlayLength());
	}

	// AND IT GROWS WHILE IT DOES. THE BODY'S OWN SIZE, from its feet, and not the actor's: the actor is about to be replaced.
	const UDataTable* const Rarities = UCataclysmEnemyRarity::LoadEnemyRarityTable();
	const float Was = FMath::Min(MostBodyScale(), UCataclysmEnemyRarity::BodyScaleForStep(Rarities, RarityStep));
	const float Becomes = FMath::Min(MostBodyScale(), UCataclysmEnemyRarity::BodyScaleForStep(Rarities, ToRung));
	if (Was <= 0.0f || Becomes <= Was)
	{
		return;
	}
	const FVector AtFirst = Body->GetRelativeScale3D();
	const double From = World->GetTimeSeconds();
	FTimerHandle Grows;
	World->GetTimerManager().SetTimer(Grows, FTimerDelegate::CreateWeakLambda(this,
		[this, AtFirst, From, Seconds, Times = Becomes / Was]()
		{
			const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : From;
			const float Share = FMath::Clamp(static_cast<float>((Now - From) / Seconds), 0.0f, 1.0f);
			GetMesh()->SetRelativeScale3D(AtFirst * FMath::Lerp(1.0f, Times, FMath::SmoothStep(0.0f, 1.0f, Share)));
		}), GrowsEverySeconds, /*bLoop=*/true);
}

FString ACataclysmEnemyCharacter::ClipPathIn(const TCHAR* Folder,
											 const TCHAR* Name)
{
	// AN UNREAL ASSET PATH REPEATS THE ASSET'S NAME after the package path. See
	// the header for why this lives on the base class rather than as a private
	// helper in each creature's own file.
	return FString::Printf(TEXT("%s/%s.%s"), Folder, Name, Name);
}

float ACataclysmEnemyCharacter::PlayDeathAnimation()
{
	USkeletalMeshComponent* MeshComponent = GetMesh();
	if (!MeshComponent)
	{
		return 0.0f;
	}

	// ITS OWN STREAM, seeded from this creature and the moment it died so two
	// creatures dying in the same frame do not fall the same way, and salted
	// so it is not the stream the drops were rolled from. See the header for
	// why those must not be the same stream.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	// Its identity, the draw's salt and the clock, through the mix: issue #2749's placement seeding slice; until it this was their XOR, so creatures made or killed together, with neighbouring identities and one clock, drew related rolls.
	FRandomStream Stream(CataclysmSeedMix::Mix(static_cast<int32>(GetUniqueID()), DeathDrawSalt,
		static_cast<int32>(Now * 1000.0f)));

	const int32 Index =
		UCataclysmEnemyDeath::ClipToPlay(DeathAnimations.Num(), Stream);
	if (!DeathAnimations.IsValidIndex(Index))
	{
		return 0.0f;
	}

	// A NULL ENTRY IS A CLIP THAT FAILED TO LOAD, which is what a subclass
	// leaves behind when its pack is absent. It is not dropped from the array,
	// because doing so would change how many clips there are and therefore
	// which one every OTHER creature drew.
	UAnimSequence* Clip = DeathAnimations[Index].Get();
	if (!Clip)
	{
		return 0.0f;
	}

	DiedWith = Clip;
	FCataclysmEnemyVisuals::PlayDeath(*this, Clip->GetName());

	// AT ITS AUTHORED SPEED. Nothing constrains a death to a window, unlike
	// every other clip in this project, which has to fit inside a telegraph or
	// an attack interval.
	//
	// THROUGH THE ONE HELPER, issue #2976: played once and held, under the slot on a creature that plays over a pose
	// (whatever flinch or swing was in the slot is stopped), and in single-node mode on any other.
	UCataclysmCreatureAnimInstance::StopOneShots(MeshComponent);
	UCataclysmCreatureAnimInstance::PlayLoop(MeshComponent, Clip, /*bLooping=*/false, /*PlayRate=*/1.0f);

	return UCataclysmEnemyDeath::CorpseSecondsFor(Clip->GetPlayLength());
}

void ACataclysmEnemyCharacter::SetHitReactionClipsIn(const TCHAR* Folder, const TCHAR* Front, const TCHAR* Back,
													 const TCHAR* Left, const TCHAR* Right)
{
	// IN `ECataclysmHitDirection` ORDER, which is what `FlinchFrom` indexes by.
	HitReactionClipPaths.Reset();
	HitReactionClipPaths.Add(ClipPathIn(Folder, Front));
	HitReactionClipPaths.Add(ClipPathIn(Folder, Back));
	HitReactionClipPaths.Add(ClipPathIn(Folder, Left));
	HitReactionClipPaths.Add(ClipPathIn(Folder, Right));
}

void ACataclysmEnemyCharacter::LoadHitReactionClips()
{
	// A NULL ENTRY IS KEPT for a clip that did not load, so every clip stays at its own direction.
	HitReactionAnimations.Reset();
	for (const FString& Path : HitReactionClipPaths)
	{
		HitReactionAnimations.Add(Cast<UAnimSequence>(FSoftObjectPath(Path).TryLoad()));
	}
}

FCataclysmFlinchFacts ACataclysmEnemyCharacter::FlinchFactsNow() const
{
	FCataclysmFlinchFacts Facts;
	Facts.bHasHitReactions = !HitReactionClipPaths.IsEmpty();
	Facts.bDead = UCataclysmSkillEffects::IsDead(this);

	// STUNNED OR KNOCKED DOWN, ONE QUESTION. The same one `LandPendingBasicAttack` and the brain ask.
	Facts.bCannotAct = UCataclysmSkillEffects::CannotAct(this);
	Facts.bCharging = IsCharging();

	// COMMITTED TO A TELEGRAPH: the brain's wind-up, which is every telegraphed ability of every creature, and
	// Inferno Charge's channel, which is a modifier's wind-up held on the creature rather than on the brain. Both draw
	// a marker and both are "committed once the wind-up starts". Ruled 2026-11-02, (a).
	const ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	Facts.bWindingUp = (Brain && Brain->WindingUpAbility != INDEX_NONE) || IsChannellingInfernoCharge();

	Facts.bFlinching = IsFlinching();

	// AN ATTACK IN PROGRESS: its blow still waiting for the swing (issue #783), or a clip of its own still playing.
	Facts.bAttacking = HasPendingBasicAttack() || IsPlayingAOneShot();
	return Facts;
}

ECataclysmFlinchRefusal ACataclysmEnemyCharacter::WhyNoFlinchNow() const
{
	return UCataclysmHitReaction::RefusalFor(FlinchFactsNow());
}

bool ACataclysmEnemyCharacter::IsFlinching() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < FlinchEndsAtSeconds;
}

bool ACataclysmEnemyCharacter::FlinchFrom(const FVector& From)
{
	LastFlinchRefusal = WhyNoFlinchNow();
	if (LastFlinchRefusal != ECataclysmFlinchRefusal::None)
	{
		return false;
	}

	// THE DECISION, RECORDED BEFORE ANYTHING IS ASKED TO PLAY IT. See the header.
	const ECataclysmHitDirection Direction =
		UCataclysmHitReaction::DirectionOf(GetActorForwardVector(), From - GetActorLocation());
	const int32 Index = static_cast<int32>(Direction);

	++FlinchesChosen;
	LastFlinchDirection = Direction;
	LastFlinchClipPath = HitReactionClipPaths.IsValidIndex(Index) ? HitReactionClipPaths[Index] : FString();
	LastFlinchClip = HitReactionAnimations.IsValidIndex(Index) ? HitReactionAnimations[Index].Get() : nullptr;

	// NOTHING TO PLAY WITHOUT THE ART, and so nothing to wait for: the rate limit is the clip's own length.
	if (!LastFlinchClip)
	{
		return true;
	}

	// THROUGH THE CREATURE'S OWN `PlayOneShot`, which forgets any earlier flinch first, so this is set after it.
	const float Seconds = PlayFlinchClip(LastFlinchClip);
	const UWorld* World = GetWorld();
	if (Seconds > 0.0f && World)
	{
		FlinchEndsAtSeconds = World->GetTimeSeconds() + Seconds;
	}
	return true;
}

void ACataclysmEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AdvanceCharge(DeltaSeconds);

	// AFTER THE CHARGE MOVES, so a charge's step this frame is judged this frame.
	// Walking moves in the movement component's own tick, and is judged here on
	// the next frame. Issue #1515, Nowhere to Run.
	HoldAgainstMovingAway();
	RefreshWalkSpeed();

	// A BOSS SAYS WHEN THE CUTS ON WHAT IT DEALS CHANGE. Asked each frame, because nothing announces a debuff ending.
	NoteDamageCutsIfChanged();

	// AND WHETHER IT IS IN A FIGHT: its brain has a target. A boss in one writes its health every 5 seconds.
	if (const UWorld* TickWorld = GetWorld())
	{
		const ACataclysmEnemyController* Its = Cast<ACataclysmEnemyController>(GetController());
		NoteCombatFrame(static_cast<float>(TickWorld->GetTimeSeconds()), Its && IsValid(Its->CurrentTarget));
	}

	// AN ORDINARY BLOW WAITING FOR ITS SWING LANDS HERE, or is dropped here if
	// the creature lost its attack. Issue #783. Nothing else calls it in play,
	// and `tools/tests/test_hooks_no_headless_test_can_drive_still_call_their_jobs.py`
	// is what fails if this line goes, because no automation test ticks a world.
	LandPendingBasicAttack();

	// AND A WIND-UP LANDS HERE, ON THE FRAME IT IS DUE, rather than on the
	// brain's next quarter-second thinking pass. Issue #2808. The same test
	// file pins this line, for the same reason.
	if (ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController()))
	{
		Brain->LandWindUpIfDue();
	}
	// AFTER BOTH, which end the look of an attack that lands: what is left here was broken off.
	WindUpLook.EndIfBrokenOff(*this);
	StepTheClimb(DeltaSeconds);
	LetItsGraphStepAtItsSize();
}

float ACataclysmEnemyCharacter::ClimbDepthNow() const
{
	return bClimbing && ClimbLastsSeconds > 0.0f
		? FCataclysmOpenGrave::ClimbDepthAt(ClimbSeconds / ClimbLastsSeconds * FCataclysmOpenGrave::ClimbSeconds)
		: 0.0f;
}

bool ACataclysmEnemyCharacter::IsMostlyInTheGround() const
{
	return ClimbDepthNow() > 0.5f * FCataclysmOpenGrave::ClimbDepthCm;
}

void ACataclysmEnemyCharacter::BeginTheClimb(double StandingZ, float LastsSeconds)
{
	bClimbing = true;
	ClimbSeconds = 0.0f;
	ClimbLastsSeconds = LastsSeconds > 0.0f ? LastsSeconds : FCataclysmOpenGrave::ClimbSeconds;
	ClimbStandingZ = StandingZ;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	// SET, NOT SWEPT: a swept move would stop at the floor it has to start under. Teleported, so no velocity is derived.
	const FVector Here = GetActorLocation();
	SetActorLocation(FVector(Here.X, Here.Y, StandingZ - ClimbDepthNow()), /*bSweep=*/false,
					 nullptr, ETeleportType::TeleportPhysics);
}

void ACataclysmEnemyCharacter::StepTheClimb(float Seconds)
{
	if (!bClimbing)
	{
		return;
	}
	ClimbSeconds += FMath::Max(0.0f, Seconds);
	if (ClimbSeconds >= ClimbLastsSeconds)
	{
		EndTheClimb();
		return;
	}
	// NOT AS A TELEPORT, as its beginning and its end are: one in every frame tells the renderer each time that nothing has moved, and
	// the edge smoothing then draws older pictures of the body into the climb.
	const FVector Here = GetActorLocation();
	SetActorLocation(FVector(Here.X, Here.Y, ClimbStandingZ - ClimbDepthNow()), /*bSweep=*/false);
}

void ACataclysmEnemyCharacter::EndTheClimb()
{
	if (!bClimbing)
	{
		return;
	}
	bClimbing = false;
	const FVector Here = GetActorLocation();
	SetActorLocation(FVector(Here.X, Here.Y, ClimbStandingZ), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement && !UCataclysmSkillEffects::IsDead(this))
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
}

float ACataclysmEnemyCharacter::RoomToward(const FVector& Way, float UpToCm) const
{
	const UWorld* const World = GetWorld();
	const FVector Flat = Way.GetSafeNormal2D();
	if (!World || Flat.IsNearlyZero() || UpToCm <= 0.0f)
	{
		return FMath::Max(0.0f, UpToCm);
	}
	// AS WIDE AS A BODY IS, not as thin as a line, or the edge of a wall beside it is missed. Narrower than its own capsule, so a
	// wall it stands against sideways is not in the way.
	constexpr float HalfWidthCm = 40.0f;
	FCollisionResponseParams Walls(ECR_Block);
	Walls.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(CataclysmRoomToward), /*bInTraceComplex=*/false, this);
	const FVector From = GetActorLocation();
	FHitResult Wall;
	if (!World->SweepSingleByChannel(Wall, From, From + Flat * UpToCm, FQuat::Identity, ECC_Pawn,
									 FCollisionShape::MakeSphere(HalfWidthCm), Query, Walls))
	{
		return UpToCm;
	}
	return FMath::Clamp(static_cast<float>((Wall.ImpactPoint - From) | Flat), 0.0f, UpToCm);
}

float ACataclysmEnemyCharacter::RoomMissingBehindCm(const FVector& Way) const
{
	const float Needs = NeedsRoomBehindCm * static_cast<float>(GetActorScale3D().X);
	return Needs > 0.0f ? Needs - RoomToward(-Way, Needs) : 0.0f;
}

FRotator ACataclysmEnemyCharacter::FacingWithRoomBehind(const FRotator& Wished) const
{
	constexpr int32 Facings = 16;
	FRotator Best = Wished;
	float Least = RoomMissingBehindCm(Wished.Vector());
	// THE NEAREST FIRST, to either side in turn, so that of two with the same room the nearer one stays.
	for (int32 Step = 1; Step <= Facings && Least > 0.0f; ++Step)
	{
		const float Turn = (360.0f / Facings) * ((Step + 1) / 2) * (Step % 2 ? 1.0f : -1.0f);
		const FRotator Facing(0.0f, Wished.Yaw + Turn, 0.0f);
		const float Missing = RoomMissingBehindCm(Facing.Vector());
		if (Missing < Least - 1.0f)
		{
			Least = Missing;
			Best = Facing;
		}
	}
	return Best;
}

FVector ACataclysmEnemyCharacter::LocationToSave() const
{
	const FVector Here = GetActorLocation();
	return bClimbing ? FVector(Here.X, Here.Y, ClimbStandingZ) : Here;
}

void ACataclysmEnemyCharacter::NoteHeldBy(const AActor* Holder, float UntilSeconds,
										  float RadiusCm)
{
	if (!Holder)
	{
		return;
	}

	// A NEW HOLD MEASURES FROM WHERE THE CREATURE STANDS NOW. A renewed one keeps
	// the place it measured last, so a creature cannot gain ground between steps.
	if (!IsHeld() || HeldBy.Get() != Holder)
	{
		HeldLastLocation = GetActorLocation();
		HeldChargeStartCm = -1.0f;
	}
	HeldBy = Holder;
	HeldUntil = FMath::Max(HeldUntil, UntilSeconds);
	HeldRadiusCm = RadiusCm;
}

bool ACataclysmEnemyCharacter::IsHeld() const
{
	const UWorld* World = GetWorld();
	return World && HeldBy.IsValid() && World->GetTimeSeconds() < HeldUntil
		&& !UCataclysmSkillEffects::IsDead(this);
}

void ACataclysmEnemyCharacter::BeNowhere(bool bNowhere)
{
	bIsNowhere = bNowhere;
	// HIDDEN, WITH NO BODY AND NO MOVEMENT: nothing walks into it, it does not fall through a floor it no longer touches,
	// and the overhead bar, which skips a hidden creature, is not drawn.
	SetActorHiddenInGame(bNowhere);
	SetActorEnableCollision(!bNowhere);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bNowhere)
		{
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}
		else
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
	}
}

void ACataclysmEnemyCharacter::NoteDisplaced()
{
	HeldLastLocation = GetActorLocation();
	HeldChargeStartCm = -1.0f;
}

void ACataclysmEnemyCharacter::KeepFromMovingItself(float Seconds)
{
	if (const UWorld* World = GetWorld())
	{
		KeptFromMovingItselfUntilSeconds =
			FMath::Max(KeptFromMovingItselfUntilSeconds, static_cast<float>(World->GetTimeSeconds()) + Seconds);
	}
}

bool ACataclysmEnemyCharacter::IsKeptFromMovingItself() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < KeptFromMovingItselfUntilSeconds && !IsBoss();
}

bool ACataclysmEnemyCharacter::MayMoveItselfTo(const FVector& Landing) const
{
	if (IsKeptFromMovingItself())
	{
		return false;
	}
	if (!IsHeld())
	{
		return true;
	}
	const FVector Holder = HeldBy->GetActorLocation();
	return FVector::Dist2D(Landing, Holder) <= FVector::Dist2D(GetActorLocation(), Holder);
}

void ACataclysmEnemyCharacter::FleeFrom(const FVector& From, float UntilSeconds)
{
	FleeingFrom = From;
	FleeUntilSeconds = UntilSeconds;
}

void ACataclysmEnemyCharacter::StopFleeing()
{
	FleeUntilSeconds = -1.0f;
}

bool ACataclysmEnemyCharacter::FleeSourceNow(FVector& OutFrom) const
{
	const UWorld* World = GetWorld();
	if (!World || FleeUntilSeconds < 0.0f || World->GetTimeSeconds() >= FleeUntilSeconds)
	{
		return false;
	}
	OutFrom = FleeingFrom;
	return true;
}

void ACataclysmEnemyCharacter::HoldAgainstMovingAway()
{
	if (!IsHeld())
	{
		HeldBy = nullptr;
		HeldChargeStartCm = -1.0f;
		return;
	}

	const FVector Holder = HeldBy->GetActorLocation();
	const FVector Now = GetActorLocation();

	// PUSHED OUT OF REACH IS RELEASED. Ruled 2026-09-25: a creature displaced
	// beyond the radius is free at once, rather than held for the rest of the
	// holder's step.
	const float NowCm = FVector::Dist2D(Now, Holder);
	if (NowCm > HeldRadiusCm)
	{
		HeldBy = nullptr;
		HeldChargeStartCm = -1.0f;
		return;
	}

	// HOW FAR IT MAY BE: where it stood last frame for walking, and where the
	// charge began for a charge, which may pass through the holder to the far
	// side at that distance or less. Ruled 2026-09-25.
	float AllowedCm = FVector::Dist2D(HeldLastLocation, Holder);
	if (IsCharging())
	{
		if (HeldChargeStartCm < 0.0f)
		{
			HeldChargeStartCm = AllowedCm;
		}
		AllowedCm = HeldChargeStartCm;
	}
	else
	{
		HeldChargeStartCm = -1.0f;
	}

	if (NowCm > AllowedCm)
	{
		// BACK TO THE ALLOWED DISTANCE ON THE SAME BEARING, so moving around the
		// holder is kept and only the outward part is taken away.
		FVector Bearing = Now - Holder;
		Bearing.Z = 0.0f;
		const FVector Placed = FVector(Holder.X, Holder.Y, Now.Z)
			+ Bearing.GetSafeNormal() * AllowedCm;
		UCataclysmMovement::MoveWithoutSticking(this, Placed - GetActorLocation());
	}
	HeldLastLocation = GetActorLocation();
}

void ACataclysmEnemyCharacter::HealthChanged()
{
	RefreshPhase();
}

float ACataclysmEnemyCharacter::StrikeAlignedPlayRate(float StrikeSeconds,
													  float LandsAtSeconds,
													  float MinimumRate,
													  float MaximumRate)
{
	if (StrikeSeconds <= 0.0f || LandsAtSeconds <= 0.0f)
	{
		return 1.0f;
	}

	// NEVER SLOWER THAN AUTHORED. See the header: stretching a clip to fill a
	// longer window was tried and read as slow motion, so a clip that strikes
	// too early is DELAYED rather than slowed.
	return FMath::Clamp(FMath::Max(1.0f, StrikeSeconds / LandsAtSeconds),
						MinimumRate, MaximumRate);
}

float ACataclysmEnemyCharacter::StrikeAlignedDelaySeconds(float StrikeSeconds,
														  float LandsAtSeconds,
														  float MinimumRate,
														  float MaximumRate)
{
	if (StrikeSeconds <= 0.0f || LandsAtSeconds <= 0.0f)
	{
		return 0.0f;
	}

	const float Rate = StrikeAlignedPlayRate(StrikeSeconds, LandsAtSeconds,
											 MinimumRate, MaximumRate);

	// WAIT OUT WHATEVER THE ANIMATION DOES NOT COVER. At rate 1 the Gatekeeper's
	// hammer reaches the ground 0.282 seconds in and its blow lands at 0.971, so
	// this is 0.689. Where the clip had to be compressed instead, the rate above
	// has already put the strike at the blow and this is zero.
	//
	// **DIVIDING BY THE RATE CANNOT CHANGE THE ANSWER TODAY, AND NO TEST CAN
	// PROVE IT.** Breaking it to `LandsAtSeconds - StrikeSeconds` was tried on
	// 2026-08-21 and every test still passed, because the rate rule above makes
	// the two forms agree for every input:
	//
	//   strike <= lands   the rate is exactly 1, so dividing by it does nothing
	//   strike >  lands   the rate is strike/lands, so strike/rate is lands and
	//                     this is zero -- and so is lands minus strike, after the
	//                     Max below
	//   rate at its ceiling   strike/rate still exceeds lands, so both are zero
	//
	// IT IS KEPT RATHER THAN DELETED BECAUSE IT IS WHAT MAKES THE LINE TRUE
	// RATHER THAN COINCIDENTALLY RIGHT. The two forms agree only because the
	// rate is never below 1; remove that floor -- which `StrikeAlignedPlayRate`
	// has its own guard against -- and this division becomes load-bearing at
	// once. Writing the arithmetic that is actually meant is worth more than
	// writing the shortest arithmetic that happens to match it.
	return FMath::Max(0.0f, LandsAtSeconds - StrikeSeconds / Rate);
}

float ACataclysmEnemyCharacter::BasicAttackStrikeDelaySeconds(float StrikeSeconds,
															  float PlayRate)
{
	// NOT MEASURED LANDS AT ONCE, exactly as every ordinary attack did before
	// issue #783. The Wraith is the creature this is for: no figure is recorded
	// for its clips and none is invented here. The Hellhound was the first until
	// it got movements of its own, whose moment is known, on 2026-12-24.
	if (StrikeSeconds <= 0.0f)
	{
		return 0.0f;
	}

	// NO CLIP PLAYED IS READ AS THE AUTHORED SPEED, so a checkout without the
	// Paragon art deals its damage at the same moment a checkout with it does.
	// Every one of these clips plays at exactly 1 at its designed interval, so
	// the two agree in ordinary play.
	const float Rate = PlayRate > UE_KINDA_SMALL_NUMBER ? PlayRate : 1.0f;
	return StrikeSeconds / Rate;
}

void ACataclysmEnemyCharacter::StrikeWhenTheSwingConnects(AActor* Target,
														  float DelaySeconds)
{
	// A BLOW STILL WAITING IS DEALT NOW, before this order replaces it. See the
	// header: a little early is better than never.
	if (HasPendingBasicAttack())
	{
		PendingBasicAttackLandsAtSeconds = 0.0f;
		LandPendingBasicAttack();
		ForgetPendingBasicAttack();
	}

	const UWorld* World = GetWorld();
	if (DelaySeconds <= 0.0f || !World)
	{
		// AT ONCE, AND THEREFORE EXACTLY AS BEFORE: no reach test, no state
		// test, the same call in the same frame. A swing not measured takes this path.
		ACataclysmEnemyCharacter::AttackTarget(Target);
		return;
	}

	if (!Target)
	{
		// NOTHING TO STRIKE, so nothing waits. The base class's blow at a null
		// target dealt nothing either.
		return;
	}

	PendingBasicAttackTarget = Target;
	PendingBasicAttackByOrderOf = StrikesByOrderOf;
	PendingBasicAttackLandsAtSeconds = World->GetTimeSeconds() + DelaySeconds;

	// IN REACH NOW MEANS IT MUST STILL BE IN REACH THEN. The same test the brain
	// uses to decide to swing rather than chase -- `IsInReach`: flat distance,
	// the reach against this target plus the contact tolerance -- so a swing the
	// brain ordered always starts true. Issue #2706 made it the same function.
	//
	// UNLESS A RULE ORDERED IT, which strikes wherever the target stands. See
	// `StrikeAsARuleOrders`.
	bPendingBasicAttackMustStayInReach = !bStrikeOrderedByARule
		&& ACataclysmEnemyController::IsInReach(this, Target);
	WindUpLook.Begin(*this, FName(FCataclysmEnemyVisuals::Swing), INDEX_NONE);
}

void ACataclysmEnemyCharacter::StrikeAsARuleOrders(AActor* Target)
{
	// WHAT IT WAS ABOUT TO DO IS DROPPED, so an order is never a second attack beside one already begun.
	ACataclysmEnemyController* Brain = Cast<ACataclysmEnemyController>(GetController());
	if (Brain)
	{
		Brain->CancelWindUp();
	}
	OrderedAttackByOrderOf = StrikesByOrderOf;

	// ONE WHOSE ORDINARY ATTACK IS AN ABILITY makes that one: its `AttackTarget` does nothing. Until 2026-12-23 an order
	// did nothing at all for these.
	const int32 Ordinary = OrdinaryAttackAbility();
	if (Ordinary != INDEX_NONE)
	{
		if (!Brain || !Brain->BeginOrderedAttack(Ordinary, Target))
		{
			UseOrdinaryAttackOn(Ordinary, Target);
		}
		return;
	}

	// THE VIRTUAL, so the creature's own swing plays and its own strike times
	// the blow. The flag is put back however `AttackTarget` returns.
	TGuardValue<bool> OrderedByARule(bStrikeOrderedByARule, true);
	AttackTarget(Target);
}

int32 ACataclysmEnemyCharacter::OrdinaryAttackAbility() const
{
	return EnemyAbilities().IndexOfByPredicate([](const FCataclysmEnemyAbility& Ability)
	{
		return Ability.bIsBasicAttack && Ability.DamagePercent > 0.0f;
	});
}

void ACataclysmEnemyCharacter::UseOrdinaryAttackOn(int32 Index, AActor* Target)
{
	const TArray<FCataclysmEnemyAbility> Abilities = EnemyAbilities();
	if (!Target || !Abilities.IsValidIndex(Index))
	{
		return;
	}
	const UCataclysmAbilitySystemComponent* Struck =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target));
	const uint32 Before = Struck ? Struck->GetResolvedHitStamp() : 0;
	// THE ORDER GOES WITH IT, so that its blow is seen as the ordering skill's when it lands. A shot takes it along (`ACataclysmProjectile`).
	const TGuardValue<TWeakObjectPtr<const UCataclysmSkillTemplate>> Obeys(StrikesByOrderOf, OrderedAttackByOrderOf);
	OrderedAttackByOrderOf = nullptr;

	// AND WITH THE LOOK OF ITS OWN ATTACK, as one its brain chose: an order changes whom it strikes and not what is seen.
	const FCataclysmEnemyVisuals::FScopedAttack Its(this, Index, Target->GetActorLocation());

	// A SHOT FLIES TO WHERE IT IS AIMED, however far that is, and a wall stops it.
	UseEnemyAbility(Index, Target, Target->GetActorLocation());

	// A SWEEP REACHES ONLY WHAT STANDS ROUND THE CREATURE. An enemy it did not reach takes its one blow all the same, as an
	// ordered swing lands wherever its target stands.
	if (Abilities[Index].Shape != ECataclysmSkillShape::Projectile && !Abilities[Index].bLetsAShotFly)
	{
		if (!Struck || Struck->GetResolvedHitStamp() == Before)
		{
			UCataclysmSkillEffects::ApplyHit(this, Target, Abilities[Index].DamagePercent,
											 UCataclysmSkillShapes::TagsFromCell(BasicAttackTags));
		}
		if (Struck && Struck->GetResolvedHitStamp() != Before && Struck->GetLastResolvedHit().Landed() > 0.0f)
		{
			ShowTheObeyedBlow(Target);
		}
	}
}

bool ACataclysmEnemyCharacter::EchoStandsWithinItsStrike() const
{
	// ON THE FLOOR PLANE AND WITH THE BRAIN'S OWN TOLERANCE, as `ACataclysmEnemyController::IsInReach` measures, so a
	// Brute's echo pressed against the player at its 90 cm contact reach is within it. Issue #2740.
	const AActor* Target = EchoMovesInOn.Get();
	return Target
		&& FVector::Dist2D(GetActorLocation(), Target->GetActorLocation())
			<= EchoMovesInToCm + ACataclysmEnemyController::ContactToleranceCm;
}

bool ACataclysmEnemyCharacter::LandPendingBasicAttack()
{
	if (!HasPendingBasicAttack())
	{
		return false;
	}

	// THE ATTACKER LOST ITS ATTACK: dead, stunned or knocked down, or fleeing.
	// The brain's own order -- death, then `CannotAct`, then the flee step --
	// and the blow is dropped rather than held, as an interrupted wind-up is.
	// Asked every frame from Tick, so a stun that begins and ends inside the gap
	// still drops it.
	FVector FleeSource;
	if (UCataclysmSkillEffects::IsDead(this)
		|| UCataclysmSkillEffects::CannotAct(this)
		|| UCataclysmFear::FleeSourceOf(this, FleeSource))
	{
		ForgetPendingBasicAttack();
		return false;
	}

	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() < PendingBasicAttackLandsAtSeconds)
	{
		return false;
	}

	AActor* Target = PendingBasicAttackTarget.Get();
	const bool bMustStayInReach = bPendingBasicAttackMustStayInReach;
	const TGuardValue<TWeakObjectPtr<const UCataclysmSkillTemplate>> Obeys(StrikesByOrderOf, PendingBasicAttackByOrderOf);
	ForgetPendingBasicAttack();

	if (!Target)
	{
		return false;
	}

	// WALKED OUT OF THE BLOW. The swing was committed and is not taken back --
	// the animation plays and the attack interval is spent -- but it lands where
	// it was swung, and the target is no longer there. The brain's own test,
	// `IsInReach`, so a target pressed against a creature as wide as itself is
	// still struck. Issue #2706.
	if (bMustStayInReach && !ACataclysmEnemyController::IsInReach(this, Target))
	{
		UCataclysmMadness::NoteAttackConnects(this, AttackPercentOfOwnDamage);
		return false;
	}

	// THE SAME BLOW AS BEFORE, BY NAME. Calling the virtual would reach the
	// creature's own override and start a second swing.
	ACataclysmEnemyCharacter::AttackTarget(Target);
	return true;
}

void ACataclysmEnemyCharacter::ForgetPendingBasicAttack()
{
	PendingBasicAttackTarget = nullptr;
	PendingBasicAttackByOrderOf = nullptr;
	PendingBasicAttackLandsAtSeconds = -1.0f;
	bPendingBasicAttackMustStayInReach = false;
}

bool ACataclysmEnemyCharacter::RefreshPhase()
{
	if (PhaseHealthFractions.IsEmpty())
	{
		// No phases designed. Every ability's default phase is 1 and so is this,
		// so nothing is ever skipped.
		return false;
	}

	// THE DEAD CHANGE NO PHASE. A blow that takes a creature from above a threshold to nought marks it dead first and tells of
	// its health afterwards, so its phase change's clip played over its death.
	if (!AbilitySystemComponent || UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}

	const float MaxHealth = AbilitySystemComponent->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	if (MaxHealth <= 0.0f)
	{
		// Before ApplyStartingAttributes has run there is nothing to be a
		// fraction of, and dividing by it would put the creature in its last
		// phase on the frame it spawned.
		return false;
	}

	const float Health = AbilitySystemComponent->GetNumericAttribute(
		UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float Fraction = Health / MaxHealth;

	// HIGHEST THRESHOLD FIRST, so the count of thresholds already passed is the
	// number of phases begun since the first. `(0.60, 0.30)` at 25% health
	// passes both and gives phase 3.
	int32 Wanted = 1;
	for (const float Threshold : PhaseHealthFractions)
	{
		if (Fraction <= Threshold)
		{
			++Wanted;
		}
	}

	// **FORWARD ONLY.** See the header: a creature healed back above a threshold
	// keeps the phase it reached, because "phases add, they do not take away".
	if (Wanted <= PhaseReached)
	{
		return false;
	}

	const int32 From = PhaseReached;
	PhaseReached = Wanted;

	// SAID OUT LOUD, BECAUSE NOTHING ON SCREEN SAYS IT. A phase changes which
	// abilities are in the rotation and changes no number, so the only visible
	// sign is a creature doing something it had not done before -- which is
	// indistinguishable from a cooldown coming up. Issue #740 is the screen work
	// that would make this line unnecessary.
	UE_LOG(LogCataclysm, Log,
		TEXT("%s entered phase %d of %d at %.1f%% health. A phase adds "
			 "abilities and changes no number."),
		*GetNameSafe(this), PhaseReached, PhaseHealthFractions.Num() + 1,
		Fraction * 100.0f);

	// AND THE PHASE CHANGE BEGINS: about 2 seconds at 90% less damage taken, during which it starts nothing new. Once
	// for the move, however many thresholds this blow passed.
	BeginPhaseChange(From, PhaseReached);

	// A BOSS'S HEALTH, ON EVERY PHASE CHANGE.
	if (IsBoss())
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s"), *BossHealthLine(TEXT("phase change")));
	}

	return true;
}

FString ACataclysmEnemyCharacter::BossHealthLine(const TCHAR* Why) const
{
	const UCataclysmAbilitySystemComponent* Mine = AbilitySystemComponent.Get();
	const auto Read = [Mine](const FGameplayAttribute& Attribute)
	{
		return Mine ? Mine->GetNumericAttribute(Attribute) : 0.0f;
	};
	const float Health = Read(UCataclysmVitalAttributeSet::GetHealthAttribute());
	const float MaxHealth = Read(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
	FString Line = FString::Printf(TEXT("BOSS HEALTH (%s): %s in phase %d of %d: health %.0f of %.0f, %.1f%%"), Why,
								   *GetNameSafe(this), CurrentPhase(), PhaseHealthFractions.Num() + 1, Health, MaxHealth,
								   MaxHealth > 0.0f ? 100.0f * Health / MaxHealth : 0.0f);
	const float MaxShield = Read(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
	if (MaxShield > 0.0f)
	{
		Line += FString::Printf(TEXT("; energy shield %.0f of %.0f"),
								Read(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute()), MaxShield);
	}
	return Line;
}

namespace CataclysmBossBodyFile
{
	/** The bones of `Body` as they are drawn, as it was made, and each one's parent, for `BonesSizePercent`. */
	float BonesSizePercentOf(const USkeletalMeshComponent& Body)
	{
		const USkeletalMesh* const Asset = Body.GetSkeletalMeshAsset();
		if (!Asset)
		{
			return 100.0f;
		}
		const FReferenceSkeleton& Made = Asset->GetRefSkeleton();
		TArray<int32, TInlineAllocator<256>> Parents;
		Parents.Reserve(Made.GetNum());
		for (int32 Bone = 0; Bone < Made.GetNum(); ++Bone)
		{
			Parents.Add(Made.GetParentIndex(Bone));
		}
		return ACataclysmEnemyCharacter::BonesSizePercent(Body.GetComponentSpaceTransforms(), Made.GetRefBonePose(), Parents);
	}

	/** How far the middle of `Body`'s drawn bones lies from where the body was made with it, in cm of the world. */
	float BonesAwayCmOf(const USkeletalMeshComponent& Body)
	{
		const USkeletalMesh* const Asset = Body.GetSkeletalMeshAsset();
		if (!Asset)
		{
			return 0.0f;
		}
		const FReferenceSkeleton& Made = Asset->GetRefSkeleton();
		TArray<int32, TInlineAllocator<256>> Parents;
		Parents.Reserve(Made.GetNum());
		for (int32 Bone = 0; Bone < Made.GetNum(); ++Bone)
		{
			Parents.Add(Made.GetParentIndex(Bone));
		}
		return ACataclysmEnemyCharacter::BonesMiddleAwayCm(Body.GetComponentSpaceTransforms(), Made.GetRefBonePose(), Parents)
			* static_cast<float>(Body.GetComponentScale().GetAbsMax());
	}

	/** How high `Body` stands as it was made, in cm of the world. */
	float StandsHighCmOf(const USkeletalMeshComponent& Body)
	{
		const USkeletalMesh* const Asset = Body.GetSkeletalMeshAsset();
		if (!Asset)
		{
			return 0.0f;
		}
		const FReferenceSkeleton& Made = Asset->GetRefSkeleton();
		TArray<int32, TInlineAllocator<256>> Parents;
		Parents.Reserve(Made.GetNum());
		for (int32 Bone = 0; Bone < Made.GetNum(); ++Bone)
		{
			Parents.Add(Made.GetParentIndex(Bone));
		}
		return ACataclysmEnemyCharacter::StandsHighCm(Made.GetRefBonePose(), Parents)
			* static_cast<float>(Body.GetComponentScale().GetAbsMax());
	}

	/** The floor straight under or over `Feet`, looked for `LookCm` either way: the nearest surface below them, or with
	 *  none the lowest above them, which is the one they are in. World-static shapes only, as a drawing asks. */
	bool FloorNear(const UWorld* World, const FVector& Feet, float LookCm, float& OutFloorZ)
	{
		if (!World)
		{
			return false;
		}
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmBossBody), /*bInTraceComplex=*/false);
		const FCollisionObjectQueryParams Static(ECC_WorldStatic);
		FHitResult Hit;
		// BELOW THEM FIRST, from a little over them so that a floor they stand on exactly is found.
		const FVector Over(Feet.X, Feet.Y, Feet.Z + 5.0);
		if (World->LineTraceSingleByObjectType(Hit, Over, Feet - FVector(0.0, 0.0, LookCm), Static, Params) && !Hit.bStartPenetrating)
		{
			OutFloorZ = static_cast<float>(Hit.ImpactPoint.Z);
			return true;
		}
		// AND THEN FROM HIGH OVER THEM DOWN TO THEM: what is met there lies over the feet, so they are in it.
		if (World->LineTraceSingleByObjectType(Hit, Feet + FVector(0.0, 0.0, LookCm), Over, Static, Params) && !Hit.bStartPenetrating)
		{
			OutFloorZ = static_cast<float>(Hit.ImpactPoint.Z);
			return true;
		}
		return false;
	}
}

ACataclysmEnemyCharacter::FBodySeen ACataclysmEnemyCharacter::BodySeenNow() const
{
	FBodySeen Seen;
	const UWorld* const World = GetWorld();
	const USkeletalMeshComponent* const Body = GetMesh();
	Seen.bActorHidden = IsHidden();
	if (Body)
	{
		Seen.bMeshHidden = !Body->IsVisible();
		Seen.SmallestScale = static_cast<float>(Body->GetComponentScale().GetAbsMin());
		// WHAT A SLIDE, A FALL ON ITS BACK AND A STUNNED BODY'S SAG HAVE DONE TO IT IS MEANT; what lies beyond is not.
		// They are put on in this order (`FCataclysmKneel`'s `StepSag`, `FCataclysmBodySlide`'s `StepTipped`).
		const FTransform Meant = FCataclysmKneel::SagNow(this) * FCataclysmBodySlide::TransformNow(this);
		const FTransform Drawn = Body->GetRelativeTransform();
		const FTransform Rests = bBodyRestKnown ? BodyRests : Drawn * Meant.Inverse();
		const FTransform Should = Rests * Meant;
		Seen.SlidCm = static_cast<float>(GetActorTransform().TransformVector(FCataclysmBodySlide::OffsetNow(this)).Size());
		Seen.AstrayCm = static_cast<float>(GetActorTransform().TransformVector(Drawn.GetLocation() - Should.GetLocation()).Size());
		Seen.TurnedDegrees = static_cast<float>(FMath::RadiansToDegrees(Drawn.GetRotation().AngularDistance(Should.GetRotation())));
		Seen.SizePercent = CataclysmBossBodyFile::BonesSizePercentOf(*Body);
		Seen.BonesAwayCm = CataclysmBossBodyFile::BonesAwayCmOf(*Body);
		Seen.StandsHighCm = CataclysmBossBodyFile::StandsHighCmOf(*Body);
		Seen.UnseenForSeconds = World ? static_cast<float>(World->GetTimeSeconds()) - Body->GetLastRenderTimeOnScreen() : 0.0f;
		Seen.OnScreenForSeconds =
			World && OnScreenSinceSeconds >= 0.0f ? static_cast<float>(World->GetTimeSeconds()) - OnScreenSinceSeconds : 0.0f;
	}
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector Feet = GetActorLocation() - FVector(0.0, 0.0, HalfHeight);
	// AS A DRAWING LOOKS FOR IT FIRST, 1 m up and 3 m down, and then much further both ways: feet deeper or higher than
	// that read "no floor" until 2026-12-30, which named neither.
	float FloorZ = 0.0f;
	Seen.bFloorFound = CataclysmEffectPlacement::FloorSurfaceUnder(World, Feet, FloorZ)
		|| CataclysmBossBodyFile::FloorNear(World, Feet, BossBodyFloorLookCm, FloorZ);
	Seen.FeetOverTheFloorCm = Seen.bFloorFound ? static_cast<float>(Feet.Z) - FloorZ : 0.0f;
	const ACataclysmEnemyController* const Its = Cast<ACataclysmEnemyController>(GetController());
	const AActor* const Target = Its ? Its->CurrentTarget : nullptr;
	if (IsValid(Target))
	{
		Seen.TargetCm = static_cast<float>(FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()));
	}
	return Seen;
}

float ACataclysmEnemyCharacter::BonesSizePercent(TConstArrayView<FTransform> Drawn, TConstArrayView<FTransform> MadeIn,
												 TConstArrayView<int32> Parents)
{
	if (Drawn.IsEmpty() || MadeIn.Num() != Drawn.Num() || Parents.Num() != Drawn.Num())
	{
		return 100.0f;
	}
	// A BONE'S SIZE IN THE BODY is its own times its parent's, and a parent always comes before its children.
	TArray<double, TInlineAllocator<256>> MadeSize;
	TArray<float, TInlineAllocator<256>> Shares;
	MadeSize.SetNumUninitialized(MadeIn.Num());
	for (int32 Bone = 0; Bone < MadeIn.Num(); ++Bone)
	{
		const int32 Parent = Parents[Bone];
		MadeSize[Bone] = MadeIn[Bone].GetScale3D().GetAbsMin() * (Parent >= 0 && Parent < Bone ? MadeSize[Parent] : 1.0);
		if (MadeSize[Bone] > UE_KINDA_SMALL_NUMBER)
		{
			Shares.Add(static_cast<float>(Drawn[Bone].GetScale3D().GetAbsMin() / MadeSize[Bone]));
		}
	}
	if (Shares.IsEmpty())
	{
		return 100.0f;
	}
	Shares.Sort();
	return 100.0f * Shares[Shares.Num() / 2];
}

float ACataclysmEnemyCharacter::BonesMiddleAwayCm(TConstArrayView<FTransform> Drawn, TConstArrayView<FTransform> MadeIn,
												  TConstArrayView<int32> Parents)
{
	if (Drawn.IsEmpty() || MadeIn.Num() != Drawn.Num() || Parents.Num() != Drawn.Num())
	{
		return 0.0f;
	}
	// EACH BONE AS THE BODY WAS MADE, IN THE BODY'S SPACE: its own against its parent's, and a parent always comes first.
	TArray<FTransform, TInlineAllocator<256>> Made;
	Made.SetNumUninitialized(MadeIn.Num());
	FVector MadeSum = FVector::ZeroVector;
	FVector DrawnSum = FVector::ZeroVector;
	for (int32 Bone = 0; Bone < MadeIn.Num(); ++Bone)
	{
		const int32 Parent = Parents[Bone];
		Made[Bone] = Parent >= 0 && Parent < Bone ? MadeIn[Bone] * Made[Parent] : MadeIn[Bone];
		MadeSum += Made[Bone].GetLocation();
		DrawnSum += Drawn[Bone].GetLocation();
	}
	return static_cast<float>(FVector::Dist(DrawnSum, MadeSum) / Drawn.Num());
}

float ACataclysmEnemyCharacter::StandsHighCm(TConstArrayView<FTransform> MadeIn, TConstArrayView<int32> Parents)
{
	if (MadeIn.IsEmpty() || Parents.Num() != MadeIn.Num())
	{
		return 0.0f;
	}
	// EACH BONE IN THE BODY'S SPACE, as `BonesMiddleAwayCm` has it: a parent always comes first.
	TArray<FTransform, TInlineAllocator<256>> Made;
	Made.SetNumUninitialized(MadeIn.Num());
	double Lowest = 0.0;
	double Highest = 0.0;
	for (int32 Bone = 0; Bone < MadeIn.Num(); ++Bone)
	{
		const int32 Parent = Parents[Bone];
		Made[Bone] = Parent >= 0 && Parent < Bone ? MadeIn[Bone] * Made[Parent] : MadeIn[Bone];
		const double Up = Made[Bone].GetLocation().Z;
		Lowest = Bone == 0 ? Up : FMath::Min(Lowest, Up);
		Highest = Bone == 0 ? Up : FMath::Max(Highest, Up);
	}
	return static_cast<float>(Highest - Lowest);
}

float ACataclysmEnemyCharacter::BonesMayBeAwayCm(float StandsHighCm, bool bFallsOrRises, float Scale)
{
	return FMath::Max(BossBodyBonesAwayCm * FMath::Max(1.0f, Scale),
					  (bFallsOrRises ? FallenBodyBonesAwayHeights : BodyBonesAwayHeights) * StandsHighCm);
}

bool ACataclysmEnemyCharacter::IsWithinThePlayersScreen() const
{
	const UWorld* const World = GetWorld();
	const APlayerController* const View = World ? World->GetFirstPlayerController() : nullptr;
	FVector2D At;
	int32 Wide = 0;
	int32 High = 0;
	if (!View || !View->ProjectWorldLocationToScreen(GetActorLocation(), At))
	{
		return false;
	}
	View->GetViewportSize(Wide, High);
	return Wide > 0 && High > 0 && At.X >= 0.0 && At.X <= Wide && At.Y >= 0.0 && At.Y <= High;
}

uint32 ACataclysmEnemyCharacter::KindsWrongWith(const FBodySeen& Seen)
{
	uint32 Kinds = 0;
	Kinds |= Seen.bActorHidden ? BodyActorHidden : 0;
	Kinds |= Seen.bMeshHidden ? BodyMeshHidden : 0;
	Kinds |= Seen.SmallestScale < BossBodySmallestScale ? BodyMeshScaledAway : 0;
	Kinds |= !Seen.bFloorFound ? BodyOverNoFloor : 0;
	Kinds |= Seen.bFloorFound && Seen.FeetOverTheFloorCm < -BossBodySunkCm ? BodyInTheFloor : 0;
	Kinds |= Seen.bFloorFound && Seen.FeetOverTheFloorCm > BossBodyHighCm ? BodyHighOverTheFloor : 0;
	Kinds |= Seen.AstrayCm > BossBodyAstrayCm ? BodyAstray : 0;
	Kinds |= Seen.TurnedDegrees > BossBodyTurnedDegrees ? BodyTurned : 0;
	Kinds |= Seen.SizePercent < BossBodySmallPercent || Seen.SizePercent > BossBodyLargePercent ? BodyWrongSize : 0;
	// AS MANY TIMES FURTHER AS A LARGER BODY IS SCALED, never nearer than for one of scale 1, and for a tall body three
	// quarters of its height: the Void Nexus's Smash throws both arms over its head, 4.0 m at a boss's size.
	Kinds |= Seen.BonesAwayCm > BonesMayBeAwayCm(Seen.StandsHighCm, /*bFallsOrRises=*/false, Seen.SmallestScale) ? BodyBonesAway : 0;
	// WHAT IS HIDDEN IS NOT ALSO "NOT DRAWN": it would be named twice, the second time a second later. AND IT MUST HAVE
	// STOOD WITHIN THE SCREEN FOR AS LONG: one that walks in from beyond its edge was not drawn out there either.
	Kinds |= !Seen.bActorHidden && !Seen.bMeshHidden && Seen.UnseenForSeconds > BossBodyUnseenSeconds
			&& Seen.OnScreenForSeconds > BossBodyUnseenSeconds
		? BodyNotDrawn : 0;
	return Kinds;
}

FString ACataclysmEnemyCharacter::WhatIsWrongWith(const FBodySeen& Seen)
{
	const uint32 Kinds = KindsWrongWith(Seen);
	TArray<FString> Wrong;
	if (Kinds & BodyActorHidden)
	{
		Wrong.Add(TEXT("the actor is hidden"));
	}
	if (Kinds & BodyMeshHidden)
	{
		Wrong.Add(TEXT("its mesh is hidden"));
	}
	if (Kinds & BodyMeshScaledAway)
	{
		Wrong.Add(FString::Printf(TEXT("its mesh is scaled to %.3f"), Seen.SmallestScale));
	}
	if (Kinds & BodyOverNoFloor)
	{
		Wrong.Add(FString::Printf(TEXT("no floor is within %.0f m under or over its feet"), BossBodyFloorLookCm / 100.0f));
	}
	if (Kinds & BodyInTheFloor)
	{
		Wrong.Add(FString::Printf(TEXT("its feet are %.0f cm in the floor"), -Seen.FeetOverTheFloorCm));
	}
	if (Kinds & BodyHighOverTheFloor)
	{
		Wrong.Add(FString::Printf(TEXT("its feet are %.0f cm over the floor"), Seen.FeetOverTheFloorCm));
	}
	if (Kinds & BodyAstray)
	{
		Wrong.Add(FString::Printf(TEXT("its drawn body lies %.0f cm from where it rests on its capsule"), Seen.AstrayCm));
	}
	if (Kinds & BodyTurned)
	{
		Wrong.Add(FString::Printf(TEXT("its drawn body is turned %.0f degrees from how it rests on its capsule"), Seen.TurnedDegrees));
	}
	if (Kinds & BodyWrongSize)
	{
		Wrong.Add(FString::Printf(TEXT("its drawn body is %.0f %% of its size"), Seen.SizePercent));
	}
	if (Kinds & BodyBonesAway)
	{
		Wrong.Add(FString::Printf(TEXT("the middle of its drawn bones is %.0f cm from where its body was made with it"), Seen.BonesAwayCm));
	}
	if (Kinds & BodyNotDrawn)
	{
		Wrong.Add(FString::Printf(TEXT("it was not drawn for %.1f s though it has stood within the screen for %.1f s"),
								  Seen.UnseenForSeconds, Seen.OnScreenForSeconds));
	}
	return FString::Join(Wrong, TEXT("; "));
}

FString ACataclysmEnemyCharacter::BossBodyLine(const TCHAR* Why) const
{
	const FBodySeen Seen = BodySeenNow();
	const FString Wrong = WhatIsWrongWith(Seen);
	const FVector At = GetActorLocation();
	const USkeletalMeshComponent* const Body = GetMesh();
	const FString Feet = Seen.bFloorFound ? FString::Printf(TEXT("%.1f cm over the floor"), Seen.FeetOverTheFloorCm)
										  : FString(TEXT("over no floor"));
	return FString::Printf(
		TEXT("BOSS BODY (%s): %s capsule at (%.0f, %.0f, %.0f), feet %s, drawn body %.0f cm from its rest, turned %.0f degrees from it "
			 "and %.0f cm more by a slide, bones at %.0f %% of their size and their middle %.0f cm from where it was made, "
			 "mesh scale %.2f, actor hidden %s, mesh hidden %s, last drawn on the screen %.1f s ago, within the screen for %.1f s, "
			 "target %.0f cm away, wears %s: %s"),
		Why, *GetNameSafe(this), At.X, At.Y, At.Z, *Feet, Seen.AstrayCm, Seen.TurnedDegrees, Seen.SlidCm, Seen.SizePercent,
		Seen.BonesAwayCm, Seen.SmallestScale,
		Seen.bActorHidden ? TEXT("yes") : TEXT("no"), Seen.bMeshHidden ? TEXT("yes") : TEXT("no"), Seen.UnseenForSeconds,
		Seen.OnScreenForSeconds, Seen.TargetCm, *GetNameSafe(Body ? Body->GetMaterial(0) : nullptr),
		Wrong.IsEmpty() ? TEXT("nothing wrong") : *Wrong);
}

bool ACataclysmEnemyCharacter::NoteCombatFrame(float NowSeconds, bool bInCombat)
{
	if (!bInCombat || UCataclysmSkillEffects::IsDead(this))
	{
		return false;
	}
	bEnteredCombat = true;
	if (!IsBoss())
	{
		return false;
	}

	// WHERE ITS BODY RESTS ON ITS CAPSULE, once, and AT ONCE WHEN SOMETHING IS WRONG WITH WHERE IT IS OR WHETHER IT IS
	// SEEN, and again when that changes or is over. See `FBodySeen`.
	if (!bBodyRestKnown && GetMesh())
	{
		BodyRests = GetMesh()->GetRelativeTransform()
			* (FCataclysmKneel::SagNow(this) * FCataclysmBodySlide::TransformNow(this)).Inverse();
		bBodyRestKnown = true;
	}
	// SINCE WHEN IT HAS STOOD WITHIN THE SCREEN, by the world's clock, as `BodySeenNow` reads when it was last drawn.
	if (!IsWithinThePlayersScreen())
	{
		OnScreenSinceSeconds = -1.0f;
	}
	else if (OnScreenSinceSeconds < 0.0f)
	{
		OnScreenSinceSeconds = static_cast<float>(GetWorld()->GetTimeSeconds());
	}
	// THE KINDS ARE COMPARED AND NOT THE WORDS, which hold running numbers, and never more than a few lines a second.
	const uint32 WrongNow = KindsWrongWith(BodySeenNow());
	if (WrongNow != BodyFaultsLastWritten)
	{
		if (BodyLinesCountedFromSeconds < 0.0f || NowSeconds - BodyLinesCountedFromSeconds >= 1.0f)
		{
			BodyLinesCountedFromSeconds = NowSeconds;
			BodyLinesCounted = 0;
		}
		if (BodyLinesCounted < BossBodyLinesASecond)
		{
			++BodyLinesCounted;
			BodyFaultsLastWritten = WrongNow;
			UE_LOG(LogCataclysm, Log, TEXT("%s"), *BossBodyLine(WrongNow == 0 ? TEXT("right again") : TEXT("out of place")));
		}
	}
	if (NextBossHealthLineAtSeconds >= 0.0f && NowSeconds + UE_KINDA_SMALL_NUMBER < NextBossHealthLineAtSeconds)
	{
		return false;
	}
	NextBossHealthLineAtSeconds = NowSeconds + BossHealthLineIntervalSeconds;
	UE_LOG(LogCataclysm, Log, TEXT("%s"), *BossHealthLine(TEXT("every 5 s in combat")));
	UE_LOG(LogCataclysm, Log, TEXT("%s"), *BossBodyLine(TEXT("every 5 s in combat")));

	// AND WHAT RELENTLESS RESTORED SINCE THE LAST LINE, beside what it is meant to: whether its share a second runs.
	// The first line only starts the window. THE SHARE TO ONE DECIMAL PLACE, since 2026-12-16: at 0.5% a whole
	// number would print "0%" or "1%".
	if (UCataclysmEnemyModifiers::Carries(ModifierRows, UCataclysmEnemyModifiers::RelentlessRow))
	{
		if (RegenerationWindowBeganAtSeconds >= 0.0f)
		{
			const float Window = NowSeconds - RegenerationWindowBeganAtSeconds;
			const UCataclysmAbilitySystemComponent* Mine = AbilitySystemComponent.Get();
			const float Rate =
				Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthRegenAttribute()) : 0.0f;
			const float MaxHealth =
				Mine ? Mine->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
			UE_LOG(LogCataclysm, Log,
				   TEXT("RELENTLESS: %s regenerated %.0f health in the last %.1f s, %.0f a second; its health "
						"regeneration reads %.0f a second, and %.1f%% of its maximum health a second is %.0f."),
				   *GetNameSafe(this), RegeneratedInWindow, Window, Window > 0.0f ? RegeneratedInWindow / Window : 0.0f,
				   Rate, UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare * 100.0f,
				   MaxHealth * UCataclysmEnemyModifiers::RelentlessHealthPerSecondShare);
		}
		RegenerationWindowBeganAtSeconds = NowSeconds;
		RegeneratedInWindow = 0.0f;
	}
	return true;
}

void ACataclysmEnemyCharacter::NoteRegeneratedHealth(float Restored)
{
	RegeneratedInWindow += FMath::Max(0.0f, Restored);
}

void ACataclysmEnemyCharacter::OnHealthRegenerated(float Restored)
{
	NoteRegeneratedHealth(Restored);
}

bool ACataclysmEnemyCharacter::NoteDamageCutsIfChanged()
{
	if (!IsBoss() || !AbilitySystemComponent)
	{
		return false;
	}
	const FString Now = AbilitySystemComponent->DamageCutsDescription();
	if (Now == DamageCutsLogged)
	{
		return false;
	}
	DamageCutsLogged = Now;
	if (Now.IsEmpty())
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s's damage cuts changed: none now, so a blow sends its whole attack damage."),
			   *GetNameSafe(this));
	}
	else
	{
		UE_LOG(LogCataclysm, Log, TEXT("%s's damage cuts changed: %s"), *GetNameSafe(this), *Now);
	}
	return true;
}

void ACataclysmEnemyCharacter::BeginPhaseChange(int32 FromPhase, int32 ToPhase)
{
	if (!GetWorld())
	{
		return;
	}
	if (!ItsPhaseChangeBeginsWithItsClip())
	{
		StartThePhaseChangesClock(FromPhase, ToPhase);
	}
	PlayPhaseChangeClip(PhaseChangeLengthSeconds());
}

void ACataclysmEnemyCharacter::StartThePhaseChangesClock(int32 FromPhase, int32 ToPhase)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Length = PhaseChangeLengthSeconds();
	PhaseChangeEndsAtSeconds = World->GetTimeSeconds() + Length;
	++PhaseChangesBegun;
	UE_LOG(LogCataclysm, Log,
		TEXT("%s is changing from phase %d to phase %d for %.1f seconds, taking %.0f%% less damage and starting "
			 "nothing new."),
		*GetNameSafe(this), FromPhase, ToPhase, Length,
		(1.0f - PhaseChangeDamageTakenShare) * 100.0f);
}

bool ACataclysmEnemyCharacter::IsChangingPhase() const
{
	const UWorld* World = GetWorld();
	return World && PhaseChangeEndsAtSeconds >= 0.0f && World->GetTimeSeconds() < PhaseChangeEndsAtSeconds;
}

float ACataclysmEnemyCharacter::DamageTakenShareFromItsOwnMechanics() const
{
	return IsChangingPhase() ? PhaseChangeDamageTakenShare : 1.0f;
}

float ACataclysmEnemyCharacter::CommanderMultiplier() const
{
	// THE TAG IS THE SINGLE SOURCE OF TRUTH, rather than a flag this class
	// keeps in step with one. The Succubus grants and removes the tag; nothing
	// here has to be told.
	const FGameplayTag Commander = UCataclysmSkillShapes::StatusTagFor(
		TEXT("Commander"));

	if (!UCataclysmSkillEffects::HasTag(this, Commander))
	{
		return 1.0f;
	}

	return 1.0f + CommanderIncreasePercent / 100.0f;
}

float ACataclysmEnemyCharacter::DrumsOfWarMultiplier() const
{
	// COMMANDER'S SHAPE: THE TAG IS THE TRUTH. War's Drums of War grants it for a stated time on its aura pulse and
	// lets it lapse, so nothing here has to be told. 2026-11-25, ahead of its window.
	const FGameplayTag Drums = UCataclysmSkillShapes::StatusTagFor(TEXT("Drums of War"));
	if (!Drums.IsValid() || !UCataclysmSkillEffects::HasTag(this, Drums))
	{
		return 1.0f;
	}

	return 1.0f + DrumsOfWarIncreasePercent / 100.0f;
}

float ACataclysmEnemyCharacter::WraithMultiplier() const
{
	if (!bIsVengefulWraith)
	{
		return 1.0f;
	}

	// THE DUNGEON RULE'S OWN FIGURE, READ FROM IT RATHER THAN WRITTEN AGAIN HERE.
	// `VengefulWraithsIncreased` is the one place the row's "20% increased damage,
	// movespeed, and attack speed" is turned into arithmetic, and applying it to one
	// gives the multiplier this creature's two speeds want. A second twenty in this
	// file would be the same design figure in two places.
	return UCataclysmDungeonModifierEffects::VengefulWraithsIncreased(1.0f);
}

float ACataclysmEnemyCharacter::CrippleMultiplier() const
{
	// ONE FUNCTION FOR A CREATURE AND A PLAYER, since issue #2273. The body that was here is
	// `UCataclysmSkillEffects::CrippleMultiplierOn`, moved and not changed, so a creature's figures are what they
	// were.
	return UCataclysmSkillEffects::CrippleMultiplierOn(this);
}

float UCataclysmSkillEffects::CrippleMultiplierOn(const AActor* Carrier)
{
	// THE TAG IS THE SINGLE SOURCE OF TRUTH, exactly as it is for Commander
	// above. `UCataclysmSkillEffects::ApplyNamedEffect` grants it for the
	// row's own duration and the ability system takes it away when that
	// expires, so nothing here has to be told.
	const FGameplayTag Cripple = UCataclysmSkillShapes::StatusTagFor(
		TEXT("Cripple"));

	if (!Carrier || !UCataclysmSkillEffects::HasTag(Carrier, Cripple))
	{
		return 1.0f;
	}

	// WHAT THE APPLICATION STATED, AND THE ROW'S OWN FIGURE WHEN IT STATED
	// NOTHING. Issue #1256. Until that issue this read the row alone, so every
	// Cripple in the game was the designed 30% however it was applied and the
	// row's promise of a cap at 80% could not be true of anything.
	//
	// THE ROW IS STILL THE ANSWER FOR AN APPLICATION THAT STATES NOTHING, so
	// re-tuning the curse remains a data change and anything applying the tag
	// by another route still slows a creature by the designed amount.
	const float Stated = UCataclysmSkillEffects::StatedStrengthOn(Carrier, Cripple);
	const float Designed =
		UCataclysmSkillEffects::NumbersForEffectTag(Cripple).Strength;

	// CLAMPED AT A HUNDRED WHATEVER IT CAME FROM. The row's own cap is 80 and
	// the applier holds the figure to it, but this is the last place before a
	// multiplier and a row edited past 100 should still slow a creature to a
	// crawl rather than reverse it.
	const float Reduction =
		FMath::Clamp(Stated >= 0.0f ? Stated : Designed, 0.0f, 100.0f);

	// A HUNDRED PER CENT WOULD BE A CREATURE THAT CANNOT MOVE AT ALL AND
	// CANNOT ATTACK EVER, and the second half is the dangerous one: the
	// attack interval DIVIDES by this, so a multiplier of zero is an
	// interval of infinity. The clamp above bounds the reduction and this
	// bounds what comes out of it, because a row edited to 100 should slow a
	// creature to a crawl rather than produce a number nothing can divide.
	return FMath::Max(1.0f - Reduction / 100.0f, KINDA_SMALL_NUMBER);
}

float UCataclysmSkillEffects::WitherMultiplierOn(const AActor* Carrier)
{
	// CRIPPLE'S READER WITH WITHER'S TAG AND ROW, and for its reasons: the tag is the single source of truth, the
	// application's stated figure wins and the row's is the answer when none was stated, and the result never
	// reaches nought because an interval divides by it. Issue #1722.
	const FGameplayTag Wither = UCataclysmSkillShapes::StatusTagFor(TEXT("Wither"));
	if (!Carrier || !Wither.IsValid() || !UCataclysmSkillEffects::HasTag(Carrier, Wither))
	{
		return 1.0f;
	}

	const float Stated = UCataclysmSkillEffects::StatedStrengthOn(Carrier, Wither);
	const float Designed = UCataclysmSkillEffects::NumbersForEffectTag(Wither).Strength;
	const float Reduction = FMath::Clamp(Stated >= 0.0f ? Stated : Designed, 0.0f, 100.0f);
	return FMath::Max(1.0f - Reduction / 100.0f, KINDA_SMALL_NUMBER);
}

float ACataclysmEnemyCharacter::FeastingMultiplier() const
{
	// THE TAG IS THE SINGLE SOURCE OF TRUTH, exactly as it is for Commander and
	// Cripple above. A creature that is not feasting attacks at its designed
	// rate whatever it may still be holding, and nothing has to clear the count:
	// Feast stacks lapse on their own five seconds after the last blow.
	const FGameplayTag Feasting =
		UCataclysmSkillShapes::StatusTagFor(TEXT("Feasting"));

	if (!UCataclysmSkillEffects::HasTag(this, Feasting))
	{
		return 1.0f;
	}

	// HOLDING THE BUFF AND NO STACKS IS THE ORDINARY OPENING STATE, before the
	// creature has been hit at all. It attacks at its designed rate until the
	// first blow lands, which is what the row describes.
	const int32 Stacks = UCataclysmStacks::Held(AbilitySystemComponent,
											   ECataclysmStackKind::Feast);
	if (Stacks <= 0)
	{
		return 1.0f;
	}

	// THE ROW'S OWN FIGURE, so re-tuning it is a data change and not a build.
	// Four per cent a stack as the sheet stands. Floored at nothing, because a
	// negative would be a creature that slows down as it is hit, which no row
	// says and which the caller would divide by.
	const float PerStack = FMath::Max(
		0.0f, UCataclysmSkillEffects::NumbersForEffectTag(Feasting).Strength);

	// BOUNDED BY THE STACK CAP RATHER THAN BY A CLAMP WRITTEN HERE.
	// `UCataclysmAbilitySystemComponent::GrantStack` never stores more than
	// `UCataclysmStacks::CapFor` allows, which is five, so the most this returns
	// is 1 + 5 x the row's figure -- 1.20 as the sheet stands, the same number
	// Commander gives.
	//
	// AND IT CANNOT PRODUCE THE VALUE CRIPPLE HAD TO GUARD AGAINST. That one
	// clamps its result away from zero because the attack interval DIVIDES by
	// it and a multiplier of zero is an interval of infinity. This only ever
	// grows, so the smallest it can return is exactly 1.
	return 1.0f + Stacks * PerStack / 100.0f;
}

int32 ACataclysmEnemyCharacter::NoteHealthForFeedingDark(float HealthPercentNow, bool bLostInside, float StepPercent)
{
	if (bLostInside)
	{
		UnpaidForFeedingDarkPercent += FMath::Max(0.0f, LowestHealthNotedForFeedingDark - HealthPercentNow);
	}
	LowestHealthNotedForFeedingDark = FMath::Min(LowestHealthNotedForFeedingDark, HealthPercentNow);
	if (StepPercent <= 0.0f)
	{
		return 0;
	}
	// A HUNDREDTH OF A PERCENT OF ROOM, so shares that sum to a whole step are not a rounding short of it.
	const int32 Steps = FMath::FloorToInt32((UnpaidForFeedingDarkPercent + 0.01f) / StepPercent);
	UnpaidForFeedingDarkPercent = FMath::Max(0.0f, UnpaidForFeedingDarkPercent - Steps * StepPercent);
	return Steps;
}

bool ACataclysmEnemyCharacter::NoteFellBelowHalfForFeedingDark(float HealthPercentNow)
{
	if (IsBoss() || HealthPercentNow < 0.0f || HealthPercentNow >= 50.0f || LowestHealthNotedForFeedingDark < 50.0f)
	{
		return false;
	}
	LowestHealthNotedForFeedingDark = HealthPercentNow;
	return true;
}

float ACataclysmEnemyCharacter::GroundDownPercentNow() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}
	const float GroundDown = World->GetTimeSeconds() < GroundDownUntil ? GroundDownPercent : 0.0f;
	const float Siphon = World->GetTimeSeconds() < BothSpeedsSlowedUntil ? BothSpeedsSlowedPercent : 0.0f;
	return FMath::Clamp(FMath::Max(GroundDown, Siphon), 0.0f, 100.0f);
}

float ACataclysmEnemyCharacter::GroundDownMultiplier() const
{
	return FMath::Max(1.0f - GroundDownPercentNow() / 100.0f, KINDA_SMALL_NUMBER);
}

void ACataclysmEnemyCharacter::NoteNearGroundDown(float PercentPerSecond, float MostPercent, float UntilSeconds)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (Now >= GroundDownUntil)
	{
		GroundDownSince = Now;
		GroundDownPercent = 0.0f;
	}
	GroundDownUntil = FMath::Max(GroundDownUntil, UntilSeconds);

	// A HUNDREDTH OF A SECOND IS FORGIVEN, because the steps that make up a
	// second are added in floating point and may sum to a little less than one.
	const float Seconds = FMath::FloorToFloat(Now - GroundDownSince + 0.01f);
	GroundDownPercent = FMath::Max(GroundDownPercent, FMath::Min(Seconds * PercentPerSecond, MostPercent));
}

void ACataclysmEnemyCharacter::NoteBothSpeedsSlowed(float Percent, float UntilSeconds)
{
	const UWorld* World = GetWorld();
	if (!World || Percent <= 0.0f)
	{
		return;
	}
	const bool bRunning = World->GetTimeSeconds() < BothSpeedsSlowedUntil;
	BothSpeedsSlowedPercent = bRunning ? FMath::Max(BothSpeedsSlowedPercent, Percent) : Percent;
	BothSpeedsSlowedUntil = FMath::Max(BothSpeedsSlowedUntil, UntilSeconds);
}

float ACataclysmEnemyCharacter::AilmentSlowMultiplier() const
{
	const float Slow = FMath::Clamp(
		UCataclysmAbilitySystemComponent::AilmentRiderPercentOn(
			GetAbilitySystemComponent(), ECataclysmAilmentRider::Speed),
		0.0f, 99.0f);
	return 1.0f - Slow / 100.0f;
}

float ACataclysmEnemyCharacter::AilmentWalkMultiplier() const
{
	const float Slow = FMath::Clamp(
		UCataclysmAbilitySystemComponent::AilmentRiderPercentOn(
			GetAbilitySystemComponent(), ECataclysmAilmentRider::MovementSpeed),
		0.0f, 99.0f);
	return 1.0f - Slow / 100.0f;
}

float ACataclysmEnemyCharacter::WalkSpeedMultiplierWithSlows() const
{
	const UCataclysmAbilitySystemComponent* Abilities =
		Cast<const UCataclysmAbilitySystemComponent>(GetAbilitySystemComponent());
	const float Raised =
		1.0f + (Abilities ? Abilities->AuraSharePercentNow(ECataclysmAuraShareKind::MovementRaised) : 0.0f) / 100.0f;
	const float Raises =
		SpeedRaisesWithWraithFactor(bWalkSpeedFollowsACommander ? 1.0f : WraithMultiplier()) * Raised;
	const float Reduced = 1.0f
		- FMath::Clamp(Abilities ? Abilities->AuraSharePercentNow(ECataclysmAuraShareKind::MovementReduced) : 0.0f,
					   0.0f, 99.0f) / 100.0f;
	const float Slows = SpeedSlows() * AilmentWalkMultiplier() * Reduced;

	// THE IMMUNITY IS ASKED FOR ONLY WHEN SOMETHING SLOWS IT. Issue #3032. This runs in every frame for every creature, and
	// that question searches its stats up to four times and walks its abilities. With no slow the answer changes nothing.
	return Slows >= 1.0f || UCataclysmSkillTemplate::IsImmuneTo(this, TEXT("Slow")) ? Raises : Raises * Slows;
}

void ACataclysmEnemyCharacter::RefreshWalkSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement)
	{
		return;
	}

	// A FLOOR RULE'S GUIDE WALKS AT THE SPEED THE RULE GIVES IT, its share of the player's own, and nothing on the
	// floor or the creature moves it. Issue #2790. A creature that is not a guide, or a guide not given one yet, goes on.
	if (bGuidesThePlayerForTheFloorRule && GuideWalkSpeedCmPerSecond > 0.0f)
	{
		if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, GuideWalkSpeedCmPerSecond))
		{
			Movement->MaxWalkSpeed = GuideWalkSpeedCmPerSecond;
		}
		return;
	}

	// AND SO DOES A BEARER IN ITS PLACE AT FUNEREAL PROCESSION'S COFFIN: nothing makes a funeral hurry. Issue #3025.
	if (bBearsTheCoffin && CoffinWalkSpeedCmPerSecond > 0.0f)
	{
		Movement->MaxWalkSpeed = CoffinWalkSpeedCmPerSecond;
		return;
	}

	// A COMMANDED CREATURE WALKS FROM ITS COMMANDER'S SPEED, NOT ITS OWN. Issue #2793, the owner's ruling of
	// 2026-11-20: every minion walks at 1.25 times the player's speed. Asked before the refusal below, because that
	// refusal is what kept a Corrupted Sentinel the player had taken rooted where it stood: designed at nought, it was
	// refused here and never given a speed, so the brain's order to follow moved it nowhere.
	const bool bWasCommanded = bWalkSpeedFollowsACommander;
	const float Base = WalkSpeedBaseCmPerSecond(DesignedSpeedNowCmPerSecond());

	// NOTHING TO SCALE UNTIL BeginPlay HAS READ THE DESIGNED FIGURE. Writing
	// zero here would freeze every creature in place for a frame.
	//
	// AND A CREATURE DESIGNED AT ZERO THAT NOBODY COMMANDS STAYS AT ZERO, and is put back to it when a commander had
	// moved it, so it roots again rather than walking on at its last commander's pace. Issue #2793. The Void Nexus is
	// designed at zero. The Corrupted Sentinel was, and walks since the owner's "Walk everywhere" of 2026-11-27.
	if (Base <= 0.0f)
	{
		if (bWasCommanded)
		{
			Movement->MaxWalkSpeed = 0.0f;
		}
		return;
	}

	// MULTIPLIED BY EVERYTHING AT ONCE, so a creature that is both inspired
	// and crippled gets both. See SpeedMultiplier.
	//
	// AND WHAT SLOWS ITS MOVEMENT ALONE, which `SpeedMultiplier` must not hold.
	// See `AilmentWalkMultiplier`.
	//
	// A THRALL'S OWN HASTES AND SLOWS STILL APPLY, ON TOP OF ITS COMMANDER'S PACE, as ruled by the coordinating
	// session on 2026-11-20: a Cripple on a thrall slows it, as it slowed it before. Issue #2793.
	//
	// BUT NOT THE VENGEFUL WRAITHS RULE'S 1.2, WHILE IT IS COMMANDED: a standing figure a dungeon rule gives the
	// player's enemies, ruled the same night after window follow-w1. See `WalkSpeedMultiplier`.
	const float Wanted = UCataclysmCommand::HeldToTheCommandersPace(this, Base * WalkSpeedMultiplierWithSlows());

	// ONLY ON A CHANGE. Assigning the same float every frame is harmless, and
	// checking first says out loud that this is a state that changes rarely
	// rather than a value being recomputed.
	if (!FMath::IsNearlyEqual(Movement->MaxWalkSpeed, Wanted))
	{
		Movement->MaxWalkSpeed = Wanted;
	}
}

const TCHAR* ACataclysmEnemyCharacter::GhostMaterialPath = TEXT("/Game/Effects/M_EchoGhost.M_EchoGhost");
const FName ACataclysmEnemyCharacter::GhostTintParameter(TEXT("Tint"));
const FName ACataclysmEnemyCharacter::GhostOpacityParameter(TEXT("Opacity"));
// sRGB B4C8DC IN LINEAR, written out rather than converted while statics are made, which would depend on another
// file's table being made first. tools/generate_ghost_material.py converts the same three channels.
const FLinearColor ACataclysmEnemyCharacter::GhostTint(0.4564f, 0.5776f, 0.7157f, 1.0f);

int32 ACataclysmEnemyCharacter::WearTheGhostLook()
{
	UMaterialInterface* Ghost = LoadObject<UMaterialInterface>(nullptr, GhostMaterialPath);
	if (!Ghost)
	{
		// ONCE, AND THE ECHO IS DRAWN AS IT WAS: an echo that cannot be ghostly is still an echo.
		static bool bWarned = false;
		if (!bWarned)
		{
			bWarned = true;
			UE_LOG(LogCataclysm, Warning, TEXT("Echoes of the Past: %s did not load, so echoes are drawn solid. Run "
											   "tools/generate_ghost_material.py."),
				   GhostMaterialPath);
		}
		return 0;
	}

	int32 Changed = 0;
	TArray<UMeshComponent*> Meshes;
	GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* Body : Meshes)
	{
		// EACH SLOT ITS OWN INSTANCE, so one echo's look is never written to an asset another body shares.
		for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Ghost, this))
			{
				Instance->SetVectorParameterValue(GhostTintParameter, GhostTint);
				Instance->SetScalarParameterValue(GhostOpacityParameter, GhostOpacity);
				Body->SetMaterial(Slot, Instance);
				++Changed;
			}
		}
	}
	return Changed;
}

void ACataclysmEnemyCharacter::SetGuideWalkSpeed(float CmPerSecond)
{
	GuideWalkSpeedCmPerSecond = FMath::Max(0.0f, CmPerSecond);
	RefreshWalkSpeed();
}

void ACataclysmEnemyCharacter::SetCoffinWalkSpeed(float CmPerSecond)
{
	CoffinWalkSpeedCmPerSecond = FMath::Max(0.0f, CmPerSecond);
	RefreshWalkSpeed();
}

float ACataclysmEnemyCharacter::WalkSpeedBaseCmPerSecond(float UncommandedCmPerSecond)
{
	// NOUGHT FOR EVERY CREATURE NOBODY HAS TAKEN, so every one of them walks as it was designed. Issue #2793.
	const float Commanded = UCataclysmCommand::CommandedWalkSpeedCmPerSecond(this);
	bWalkSpeedFollowsACommander = Commanded > 0.0f;
	return bWalkSpeedFollowsACommander ? Commanded : UncommandedCmPerSecond;
}

float ACataclysmEnemyCharacter::StepRateAtItsSize(float RateAtCommonSize, float MinimumPlayRate, float MaximumPlayRate) const
{
	// THE SIZE THE ACTOR REALLY HAS, which `SetRarityStep` gives it, and not the rung: whatever else grows a body grows its stride.
	const float Size = FMath::Max(static_cast<float>(GetActorScale3D().X), UE_KINDA_SMALL_NUMBER);
	return FMath::Clamp(RateAtCommonSize / Size, MinimumPlayRate, MaximumPlayRate);
}

void ACataclysmEnemyCharacter::LetItsGraphStepAtItsSize()
{
	USkeletalMeshComponent* const Body = GetMesh();
	if (!Body || !AGraphMovesItsLegs())
	{
		return;
	}
	// A STUNNED ONE STANDS STILL, dragged or not: the rule that stops it sets the same number, and gives it back at 1.
	if (FCataclysmKneel::HoldsItsPace(this))
	{
		bItsGraphStepsAtItsSize = false;
		return;
	}
	const UAnimInstance* const Graph = Body->GetAnimInstance();
	const bool bSteps = GetVelocity().Size2D() > 10.0f && !(Graph && Graph->IsAnyMontagePlaying());
	if (bSteps)
	{
		Body->GlobalAnimRateScale = StepRateAtItsSize(1.0f, 0.2f, 2.5f);
	}
	else if (bItsGraphStepsAtItsSize)
	{
		Body->GlobalAnimRateScale = 1.0f;
	}
	bItsGraphStepsAtItsSize = bSteps;
}

float ACataclysmEnemyCharacter::JogPlayRateAtItsWalkingSpeed(float DesignedPlayRate, float DesignedSpeedCmPerSecond,
															 float MinimumPlayRate, float MaximumPlayRate) const
{
	// WHILE A CHARGE RUNS, AT THE CHARGE'S SPEED, capped as every rate is. Issue #2809, the coordinating session's
	// ruling J1 of 2026-11-21: no creature has a clip that matches a charge under its 2.5 ceiling, so a charge plays its
	// jog at the ceiling, and the owner judges in play whether that still reads as sliding.
	if (bCharging && DesignedSpeedCmPerSecond > 0.0f)
	{
		return StepRateAtItsSize(DesignedPlayRate * ChargeSpeedCmPerSecond / DesignedSpeedCmPerSecond, MinimumPlayRate,
								 MaximumPlayRate);
	}

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!bWalkSpeedFollowsACommander || !Movement || DesignedSpeedCmPerSecond <= 0.0f)
	{
		return StepRateAtItsSize(DesignedPlayRate, MinimumPlayRate, MaximumPlayRate);
	}
	return StepRateAtItsSize(DesignedPlayRate * Movement->MaxWalkSpeed / DesignedSpeedCmPerSecond, MinimumPlayRate,
							 MaximumPlayRate);
}

void ACataclysmEnemyCharacter::BeginCharge(const FVector& ToPoint,
										   float SpeedCmPerSecond,
										   float HalfWidthCm,
										   float DamagePercent,
										   float KnockbackCm)
{
	if (SpeedCmPerSecond <= 0.0f)
	{
		// A charge with no speed would never end, because nothing else finishes
		// one. Refused rather than started, so the creature keeps walking.
		return;
	}

	// A CREATURE STANDING IN A PIT CANNOT CHARGE OUT OF IT. The Warhammer's
	// Crater says so outright: "anything inside has to climb out: enemies in the
	// pit cannot charge or leap."
	//
	// REFUSED AT THE START RATHER THAN STOPPED PART WAY, unlike the pin check in
	// `AdvanceCharge`. A pin arrives while a charge is already running and has to
	// interrupt one; a pit is somewhere the creature is standing before it
	// decides, so the decision is what is refused. The creature keeps walking,
	// which is the ordinary way out of a hole.
	if (ACataclysmTerrain::IsHeldInAPit(this))
	{
		return;
	}

	// NOR ONE THAT A HOLDER OF LONG HORIZON HAS JUST MOVED. See `KeepFromMovingItself`.
	if (IsKeptFromMovingItself())
	{
		return;
	}

	// ON THE CREATURE'S OWN HEIGHT, NOT THE POINT'S. The lane is a floor-plane
	// thing and ToPoint arrives flattened onto the ground -- the controller
	// captures it through FloorUnder for the same reason issue #471 flattened
	// the aim point. Charging toward a point at floor height would drag the
	// capsule down through the floor by its own half-height.
	//
	// AND IT IS ONLY THE HEIGHT IT SET OFF AT, NOT THE HEIGHT IT WILL ARRIVE AT.
	// Nothing reads this Z: the direction and the distance left are both measured
	// in the floor plane, and each step's height comes from the floor under it.
	// Issue #497.
	ChargeEndPoint = FVector(ToPoint.X, ToPoint.Y, GetActorLocation().Z);

	ChargeSpeedCmPerSecond = SpeedCmPerSecond;
	ChargeHalfWidthCm = HalfWidthCm;
	ChargeDamagePercent = DamagePercent;
	ChargeKnockbackCm = KnockbackCm;
	ChargeTravelledCm = 0.0f;
	ChargeHitCount = 0;
	ChargeAlreadyHit.Reset();
	bCharging = true;

	// WHICH WAY IT GOES, for `GetVelocity` from the first frame, before any step has run. Issue #2809.
	FVector Along = ChargeEndPoint - GetActorLocation();
	Along.Z = 0.0f;
	ChargeDirection = Along.GetSafeNormal();

	ChargeAttack = FCataclysmEnemyVisuals::LandingOf(this);
	FCataclysmEnemyVisuals::PlayAlongItsLane(*this, ChargeAttack, GetActorLocation(), ChargeEndPoint, HalfWidthCm);
}

FVector ACataclysmEnemyCharacter::GetVelocity() const
{
	// THE CHARGE'S OWN VELOCITY WHILE IT RUNS, since its steps move the body with `SetActorLocation` and leave the
	// movement component's velocity at nought. See the header. Issue #2809.
	if (bCharging)
	{
		return ChargeDirection * ChargeSpeedCmPerSecond;
	}
	return Super::GetVelocity();
}

void ACataclysmEnemyCharacter::CancelCharge()
{
	// WHERE IT STOPPED IS WHERE IT STOPS. The creature is left standing at the
	// point it had reached, which is the honest outcome of being interrupted
	// mid-run. Nothing is rewound and it does not slide on.
	//
	// THE HIT LIST GOES WITH IT. It belongs to this charge, and the next one has
	// to be able to hit the same target again.
	bCharging = false;
	ChargeAlreadyHit.Reset();
}

void ACataclysmEnemyCharacter::AdvanceCharge(float DeltaSeconds)
{
	if (!bCharging || DeltaSeconds <= 0.0f)
	{
		return;
	}

	// A PIN STOPS A CHARGE ALREADY IN FLIGHT. `ForcedMovement=Pin` means the
	// target cannot move, and a creature travelling ten metres down a lane is
	// moving whatever else is true of it. The Spear's Thicket pins everything
	// within twelve metres, so a charging creature caught by one is an ordinary
	// case rather than a corner.
	//
	// CANCELLED RATHER THAN PAUSED, which is what the controller does for a stun
	// and for the same reason: a charge that resumed when the pin ended would
	// land an attack the player had already walked out of, several seconds after
	// its telegraph.
	//
	// HERE RATHER THAN IN THE BRAIN, because the brain thinks four times a second
	// and this runs every frame. A charge covers metres inside one thinking pass,
	// so a creature pinned mid-lane would otherwise keep going for a quarter of a
	// second after it was held.
	// AND SO DOES A MOVE BY A HOLDER OF LONG HORIZON, whose enemy "cannot charge" while it lasts.
	// AND SO DOES ANYTHING THAT KEEPS IT FROM ACTING: a stun was found only at the brain's next pass, up to a quarter of a
	// second and some metres later (2026-12-23).
	if (UCataclysmSkillEffects::IsPinned(this) || IsKeptFromMovingItself() || UCataclysmSkillEffects::CannotAct(this))
	{
		CancelCharge();
		return;
	}

	// SPLIT INTO STEPS NO LONGER THAN LongestChargeStepCm. See the header: one
	// long sweep can tunnel a thin wall. A whole frame's travel is covered
	// either way, so this changes where the charge is checked and not how far
	// it goes.
	float RemainingThisFrameCm = ChargeSpeedCmPerSecond * DeltaSeconds;

	while (bCharging && RemainingThisFrameCm > 0.0f)
	{
		const float StepCm = FMath::Min(RemainingThisFrameCm, LongestChargeStepCm);
		RemainingThisFrameCm -= StepCm;

		if (!StepCharge(StepCm))
		{
			return;
		}
	}
}

bool ACataclysmEnemyCharacter::StepCharge(float StepCm)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		bCharging = false;
		return false;
	}

	const FVector From = GetActorLocation();

	// HOW FAR IS LEFT, IN THE FLOOR PLANE. The lane is a floor-plane thing -- the
	// marker is drawn on the ground as a rectangle -- so both the distance left
	// and the distance travelled are measured flat. The creature's path over a
	// slope is longer than that, and charging it for the difference would leave it
	// short of the end of the lane the marker promised.
	const float RemainingCm = FVector::Dist2D(From, ChargeEndPoint);
	if (RemainingCm <= KINDA_SMALL_NUMBER)
	{
		bCharging = false;
		return false;
	}

	FVector Direction = ChargeEndPoint - From;
	Direction.Z = 0.0f;
	Direction = Direction.GetSafeNormal();
	ChargeDirection = Direction;

	// NEVER PAST THE END OF ITS OWN LANE. The marker was drawn to exactly this
	// point, so a step that overshot would take the creature onto ground it
	// never warned about.
	const float ThisStepCm = FMath::Min(StepCm, RemainingCm);
	FVector To = From + Direction * ThisStepCm;

	// ALONG THE GROUND, NOT AT THE HEIGHT IT SET OFF FROM. Issue #497. Direction
	// is flat, so without this the step would keep the previous height and a
	// charge would be horizontal for its whole run.
	if (!SetChargeStepHeight(From, RemainingCm, ThisStepCm, To))
	{
		// GROUND IT COULD NOT GET ONTO IS THE LEVEL STOPPING IT, the same as a
		// wall, and the creature is left standing at the foot of it.
		bCharging = false;
		return false;
	}

	// STOPPED BY THE LEVEL, NOT BY BODIES, AND THE DESIGN ASKS FOR BOTH HALVES.
	//
	// Not by bodies: the creature is committed and runs the full distance,
	// ending past its target -- "it ends up ten metres past the player, facing
	// away", which is the window the telegraph buys. A charge that stopped on
	// contact would arrive in melee range instead, which is the opposite of what
	// the design says a miss costs.
	//
	// By the level: a charge that ran through a wall would be the marker lying
	// about where the creature ends up.
	//
	// BY OBJECT TYPE, NOT BY CHANNEL, AND THAT DISTINCTION IS THE WHOLE THING.
	// SweepSingleByChannel(ECC_WorldStatic) asks "what BLOCKS the WorldStatic
	// channel", and a Pawn capsule blocks it -- so the first version of this
	// stopped dead on the creature's own capsule and travelled nothing, and
	// would have stopped on the player too. SweepSingleByObjectType asks "what
	// IS a WorldStatic object", which is the question actually being asked here.
	//
	// A SPHERE RATHER THAN THE CAPSULE, AND IT IS SMALLER ON PURPOSE. A capsule
	// sweep would be more faithful and is wrong here: the capsule's bottom rests
	// ON the floor, and the floor is WorldStatic, so a capsule swept along it
	// grazes the ground and every charge would stop on its first step. A sphere
	// of the capsule's radius centred at the capsule's centre sits well clear of
	// the floor -- 66 cm clear for the Warden -- and still meets a wall at body
	// height, which is what a charge should be stopped by.
	//
	// SWEPT TO WHERE THE STEP IS REALLY GOING, WHICH IS WHY IT RUNS AFTER THE
	// HEIGHT IS DECIDED AND NOT BEFORE. Up a ramp the sphere then travels PARALLEL
	// to the slope and keeps its whole 66 cm of clearance, where a sphere swept
	// flat into rising ground would graze the ramp and stop the charge on the
	// floor. That clearance is also what the sphere cannot see: anything shorter
	// than it passes underneath, which is why the height check above is what stops
	// a charge on a low obstacle and this sweep is not.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmCharge),
								 /*bInTraceComplex=*/false, this);
	// LESS WHAT THIS CREATURE'S CHARGE PASSES OVER: nothing, but for the Psyker's Dive and its room's pillars. #3198.
	AddWhatItsChargePassesOver(Params);

	FHitResult Hit;
	const bool bBlocked = World->SweepSingleByObjectType(
		Hit, From, To, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(GetCapsuleComponent()
			? GetCapsuleComponent()->GetScaledCapsuleRadius()
			: 0.0f),
		Params);

	const FVector Landed = bBlocked ? Hit.Location : To;

	// NO SWEEP ON THE MOVE ITSELF, because the sweep above already decided where
	// it may go and a second one against Pawn would stop it on the very target
	// it is meant to run through.
	SetActorLocation(Landed, /*bSweep=*/false);
	ChargeTravelledCm += FVector::Dist2D(From, Landed);

	// EVERYTHING THIS STEP PASSED, ONCE EACH. "A charge hits everything on the
	// way" -- section X of docs/Cataclysm_GDD_v2.md, which distinguishes it from
	// a leap that hits only where it lands. Tested against the segment actually
	// travelled rather than the whole lane, so nothing is hit before the
	// creature reaches it.
	// PARSED ONCE RATHER THAN PER TARGET. A charge can run through several.
	const FGameplayTagContainer AbilityTags =
		UCataclysmSkillShapes::TagsFromCell(ChargeTags);

	// UNLESS IT ONLY CARRIES THE BODY: a charge with no damage and no shove is the
	// Rift Duelist's roll (2026-12-21), and it touches nobody. `ApplyHit` and
	// `ApplyKnockback` already do nothing at nought, so what this changes is that
	// whoever it passed is not counted in `ChargeHitCount`.
	const bool bTouchesNobody = ChargeDamagePercent <= 0.0f && ChargeKnockbackCm <= 0.0f;

	for (AActor* Caught : UCataclysmTargeting::FindEnemiesInLine(
			World, this, From, Landed, ChargeHalfWidthCm))
	{
		if (bTouchesNobody || !Caught || ChargeAlreadyHit.Contains(Caught))
		{
			continue;
		}

		ChargeAlreadyHit.Add(Caught);
		++ChargeHitCount;
		{
			const FCataclysmEnemyVisuals::FScopedAttack ItsCharge(this, ChargeAttack);
			FCataclysmEnemyVisuals::PlayOnTheOneRunThrough(*this, ChargeAttack, *Caught);
			UCataclysmSkillEffects::ApplyHit(this, Caught, ChargeDamagePercent, AbilityTags);
		}

		// AND IT SHOVES WHAT IT RUNS THROUGH ASIDE, when the ability asked for
		// it. The design settled on issue #310 that enemies displace the player
		// and gave the reason for a charge in particular: the player's own Bull
		// Rush and Cinder Rush charge through a crowd "knocking them aside", so a
		// charge that runs through the player does the same to them. Issue #625.
		//
		// AWAY FROM THE CREATURE AT THE MOMENT OF CONTACT, which is what
		// ApplyKnockback works out from the two positions. For a charge that is
		// diagonal rather than straight out: contact happens at the LEADING edge
		// of the lane, so the target is carried forward as well as out. It still
		// finishes outside the lane, which is what clears the ground.
		//
		// ONCE PER TARGET PER CHARGE, because it sits inside the same guard the
		// damage does. A charge that shoved on every step would push a target the
		// whole length of the lane.
		UCataclysmSkillEffects::ApplyKnockback(this, Caught, ChargeKnockbackCm);
	}

	if (bBlocked || FVector::Dist2D(Landed, ChargeEndPoint) <= KINDA_SMALL_NUMBER)
	{
		bCharging = false;
		return false;
	}

	return true;
}

bool ACataclysmEnemyCharacter::SetChargeStepHeight(const FVector& From,
												   float RemainingCm,
												   float StepCm,
												   FVector& Step) const
{
	UWorld* World = GetWorld();
	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!World || !Movement)
	{
		return true;
	}

	// AN ACTOR'S LOCATION IS ITS CAPSULE CENTRE, so this is what turns a height
	// on the ground into a height for the creature and back again.
	const float HalfHeightCm = GetCapsuleComponent()
		? GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 0.0f;

	// THE STEEPEST SLOPE THE CREATURE COULD WALK, AS A RISE PER CENTIMETRE ALONG.
	// The movement component holds that angle as the cosine of itself, which is
	// what GetWalkableFloorZ returns, and tan = sqrt(1 - cos^2) / cos converts it.
	// At the engine's default 44.765 degrees this is 0.99, so very nearly one
	// centimetre up for each one along.
	//
	// CLAMPED AWAY FROM ZERO because a walkable angle of 90 degrees would divide
	// by nothing. It is not a figure anybody would set, and the guard is one line.
	const float CosWalkable = FMath::Clamp(Movement->GetWalkableFloorZ(), 0.05f, 1.0f);
	const float WalkableRisePerCm =
		FMath::Sqrt(1.0f - CosWalkable * CosWalkable) / CosWalkable;

	// HOW FAR DOWN IT IS WORTH LOOKING, AND WHY IT IS DERIVED RATHER THAN PICKED.
	// The creature descends at most WalkableRisePerCm for every centimetre it has
	// still to travel, so a floor lower than that cannot be reached before the
	// lane ends. Below that depth, finding a floor and finding none produce
	// exactly the same run, so there is nothing to gain by looking further.
	const float DeepestWorthLookingCm =
		HalfHeightCm + RemainingCm * WalkableRisePerCm;

	// FROM THE MIDDLE OF THE BODY, NOT FROM OVER ITS HEAD. A trace that began
	// above the creature would find a ceiling or an overhead walkway and call it
	// the floor. Begun at the capsule's centre, the first thing below is the floor
	// or something resting on it, and anything higher than that is a wall, which
	// is what the sweep in StepCharge is for.
	const FVector LookFrom(Step.X, Step.Y, From.Z);

	// BY OBJECT TYPE, FOR THE SAME REASON THE SWEEP IN StepCharge IS. Asking what
	// IS a WorldStatic object excludes other creatures' capsules, so one enemy
	// cannot serve as the floor another charges along.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CataclysmChargeFloor),
								 /*bInTraceComplex=*/false, this);
	// AND THE SAME THINGS PASSED OVER AS THE SWEEP IN StepCharge, so a pillar the charge passes over is not its floor.
	AddWhatItsChargePassesOver(Params);

	FHitResult Floor;
	if (!World->LineTraceSingleByObjectType(
			Floor, LookFrom,
			LookFrom - FVector(0.0f, 0.0f, DeepestWorthLookingCm),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		// NOTHING UNDER IT MEANS NOTHING TO FOLLOW, so the step keeps the height it
		// already had and the charge is horizontal, which is what it always was.
		// That is the case in every automation test in this project, because a test
		// world built with UWorld::CreateWorld holds no geometry at all.
		return true;
	}

	// HOW MUCH THIS ONE STEP MAY RISE. Two allowances and the larger wins.
	//
	// A SLOPE'S WORTH, which is what makes a ramp followed and a steeper ramp
	// refused. Being proportional to the step, the angle the creature will follow
	// is the same at any frame rate, where a fixed allowance would let a charge up
	// a steeper hill the slower the machine.
	//
	// OR ONE STEP UP, when the ground ahead is flat enough to stand on. A doorway
	// lip is a vertical rise of a few centimetres with no slope to it at all, so
	// the proportional allowance alone would refuse it on a fast frame and allow
	// it on a slow one. MaxStepHeight is the movement component's own answer to
	// the same question for walking, so a charge mounts what a walk would.
	const bool bCouldStandOnIt =
		Floor.ImpactNormal.Z >= Movement->GetWalkableFloorZ();
	const float SlopesWorthCm = StepCm * WalkableRisePerCm;
	const float MostItCouldClimbCm = bCouldStandOnIt
		? FMath::Max(Movement->MaxStepHeight, SlopesWorthCm)
		: SlopesWorthCm;

	const float WantedChangeCm = (Floor.ImpactPoint.Z + HalfHeightCm) - From.Z;

	if (WantedChangeCm > MostItCouldClimbCm)
	{
		return false;
	}

	// AND DOWN NO FASTER THAN IT COULD WALK DOWN, which is a slope's worth and not
	// a step's. Asked of the project owner on 2026-08-18 and answered "run down as
	// steeply as it could walk": a charge that reaches a ledge leaves the edge and
	// descends at the walkable angle until it meets the floor below, rather than
	// dropping to it in one frame. See docs/DECISIONS.md.
	Step.Z = From.Z + FMath::Max(WantedChangeCm, -SlopesWorthCm);
	return true;
}

void ACataclysmEnemyCharacter::SetHealth(float NewMaxHealth)
{
	if (NewMaxHealth <= 0.0f)
	{
		return;
	}

	// REMEMBERED AS WELL AS APPLIED, and that is what makes the order of calls
	// not matter. A spawner naturally sets health on the line after SpawnActor,
	// which on an actor whose BeginPlay has not run yet is before the attribute
	// sets are registered -- so writing then is either lost or, worse, raises an
	// engine ensure. Storing it means InitAbilityActorInfo applies it when the
	// ability system is genuinely ready.
	StartingMaxHealth = NewMaxHealth;
	ApplyStartingAttributes(TEXT("SetHealth"));
}

void ACataclysmEnemyCharacter::SetIsAnIllusion(bool bNowAnIllusion)
{
	if (bIsAnIllusion == bNowAnIllusion)
	{
		return;
	}

	bIsAnIllusion = bNowAnIllusion;
	ApplyStartingAttributes(TEXT("SetIsAnIllusion"));
}

void ACataclysmEnemyCharacter::SetPlacedDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(PlacedDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetTimeAliveDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(TimeAliveDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetFloorDepthDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(FloorDepthDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetSpireDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(SpireDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetPlagueBeaconsDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(PlagueBeaconsDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetInfernalBeaconsDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(InfernalBeaconsDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetPactOfTemptationDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(PactOfTemptationDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetAbominationDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(AbominationDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetTrialOfEnduranceDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(TrialOfEnduranceDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetObsidianSarcophagiDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(ObsidianSarcophagiDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetCarrionFeastDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(CarrionFeastDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetInfectionBloomDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(InfectionBloomDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetGrimTotemsDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(GrimTotemsDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetBlackestShadowDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(BlackestShadowDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetPlaguebearerDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(PlaguebearerDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetFamishedBeastsDamageMultiplier(float NewMultiplier)
{
	SetDamageMultiplierFrom(FamishedBeastsDamageSource, NewMultiplier);
}

void ACataclysmEnemyCharacter::SetDamageMultiplierFrom(const TCHAR* Source, float NewMultiplier)
{
	const float Wanted = FMath::Max(0.0f, NewMultiplier);
	if (DamageMultiplierFrom(Source) == Wanted)
	{
		return;
	}

	// 1.0 IS NO ENTRY, so a creature every rule has let go of carries an empty map.
	if (Wanted == 1.0f)
	{
		DamageMultipliersBySource.Remove(FName(Source));
	}
	else
	{
		DamageMultipliersBySource.Add(FName(Source), Wanted);
	}
	RewriteAttackDamage();
}

float ACataclysmEnemyCharacter::DamageMultiplierFrom(const TCHAR* Source) const
{
	const float* Found = DamageMultipliersBySource.Find(FName(Source));
	return Found ? *Found : 1.0f;
}

float ACataclysmEnemyCharacter::DamageMultiplierProduct() const
{
	float Product = 1.0f;
	for (const TPair<FName, float>& One : DamageMultipliersBySource)
	{
		Product *= One.Value;
	}
	return Product;
}

float ACataclysmEnemyCharacter::AttackDamageFromParts(float Own, float Added, float IncreasedPercent, float More)
{
	// THE THREE BUCKETS, `(base + flat) x (1 + increases) x more`, the shape docs/DECISIONS.md adopted from Path of
	// Exile, Last Epoch and Torchlight Infinite for damage. Issue #2723.
	return FMath::Max(0.0f, (Own + Added) * (1.0f + IncreasedPercent / 100.0f) * More);
}

void ACataclysmEnemyCharacter::SumRuleDamageParts(float& OutAdded, float& OutIncreasedPercent, float& OutMore) const
{
	OutAdded = 0.0f;
	OutIncreasedPercent = 0.0f;
	OutMore = 1.0f;
	for (const TPair<FName, FRuleDamagePart>& One : RuleDamageParts)
	{
		// FLAT AND INCREASES ADD WITHIN THEIR BUCKETS; EACH "MORE" MULTIPLIES ON ITS OWN.
		OutAdded += One.Value.Added;
		OutIncreasedPercent += One.Value.IncreasedPercent;
		OutMore *= One.Value.More;
	}
}

ACataclysmEnemyCharacter::FRuleDamagePart ACataclysmEnemyCharacter::RuleDamagePartFrom(const TCHAR* Source) const
{
	const FRuleDamagePart* Found = RuleDamageParts.Find(FName(Source));
	return Found ? *Found : FRuleDamagePart();
}

float ACataclysmEnemyCharacter::OwnAttackDamage() const
{
	const FGameplayAttribute Damage = UCataclysmCombatAttributeSet::GetAttackDamageAttribute();

	// A PLAYER'S BUILD: the base on the attribute with its parts taken off, the inverse of the write in
	// `SetRuleDamagePart`. The base and not the current value, so an effect running on it is not taken as its own.
	if (bHoldsAPlayerBuild)
	{
		if (!AbilitySystemComponent || !AbilitySystemComponent->HasAttributeSetForAttribute(Damage))
		{
			return 0.0f;
		}
		float Added = 0.0f;
		float IncreasedPercent = 0.0f;
		float More = 1.0f;
		SumRuleDamageParts(Added, IncreasedPercent, More);
		const float Factor = (1.0f + IncreasedPercent / 100.0f) * More;
		return Factor > 0.0f
			? FMath::Max(0.0f, AbilitySystemComponent->GetNumericAttributeBase(Damage) / Factor - Added)
			: 0.0f;
	}

	// ANY OTHER CREATURE: its designed figure at its rung, the figure `WriteAttackDamage` builds from.
	float HealthScale = 1.0f;
	float DamageScale = 1.0f;
	float ArmourScale = 1.0f;
	RarityScaling(HealthScale, DamageScale, ArmourScale);
	return FMath::Max(0.0f, StartingAttackDamage) * DamageScale;
}

void ACataclysmEnemyCharacter::RarityScaling(float& OutHealth, float& OutDamage, float& OutArmour) const
{
	UCataclysmEnemyRarity::ScalingFromCommon(
		UCataclysmEnemyRarity::LoadEnemyRarityTable(), RarityStep, OutHealth, OutDamage, OutArmour);
	if (GetGenericTeamId() != UCataclysmTeams::IdFor(ECataclysmTeam::Monsters))
	{
		return;
	}
	const float Cut = static_cast<float>(
		UCataclysmEnemyScore::HeraldAndLegendaryCut(ACataclysmGameMode::DifficultyTierIn(this), RarityStep));
	OutHealth *= Cut;
	OutDamage *= Cut;
}

void ACataclysmEnemyCharacter::SetRuleDamagePart(const TCHAR* Source, const FRuleDamagePart& Part)
{
	FRuleDamagePart Wanted;
	Wanted.Added = FMath::Max(0.0f, Part.Added);
	Wanted.IncreasedPercent = FMath::Max(-100.0f, Part.IncreasedPercent);
	Wanted.More = FMath::Max(0.0f, Part.More);

	const FRuleDamagePart Was = RuleDamagePartFrom(Source);
	if (Was.Added == Wanted.Added && Was.IncreasedPercent == Wanted.IncreasedPercent && Was.More == Wanted.More)
	{
		return;
	}

	// A BUILD'S OWN FIGURE, READ BEFORE THE PART CHANGES, because it is read back through the parts held now.
	const float BuildOwn = bHoldsAPlayerBuild ? OwnAttackDamage() : 0.0f;

	// A PART THAT GIVES NOTHING IS NO ENTRY, as 1.0 is no entry of the multipliers.
	if (Wanted.Added == 0.0f && Wanted.IncreasedPercent == 0.0f && Wanted.More == 1.0f)
	{
		RuleDamageParts.Remove(FName(Source));
	}
	else
	{
		RuleDamageParts.Add(FName(Source), Wanted);
	}

	if (!bHoldsAPlayerBuild)
	{
		RewriteAttackDamage();
		return;
	}

	// A PLAYER'S BUILD TAKES THE PARTS AND NOT THE FLOOR'S MULTIPLIERS. See `bHoldsAPlayerBuild`.
	const FGameplayAttribute Damage = UCataclysmCombatAttributeSet::GetAttackDamageAttribute();
	if (AbilitySystemComponent && AbilitySystemComponent->HasAttributeSetForAttribute(Damage))
	{
		float Added = 0.0f;
		float IncreasedPercent = 0.0f;
		float More = 1.0f;
		SumRuleDamageParts(Added, IncreasedPercent, More);
		AbilitySystemComponent->SetNumericAttributeBase(
			Damage, AttackDamageFromParts(BuildOwn, Added, IncreasedPercent, More));
	}
}

void ACataclysmEnemyCharacter::RewriteAttackDamage()
{
	// NOT OVER A PLAYER'S BUILD. See `bHoldsAPlayerBuild`.
	if (bHoldsAPlayerBuild)
	{
		return;
	}

	// THE DAMAGE ALONE, AND NOT `ApplyStartingAttributes`, which sets health and the
	// energy shield to their maximums: a creature whose damage a rule grows in the
	// middle of a fight would be healed by it. See the header.
	float HealthScale = 1.0f;
	float DamageScale = 1.0f;
	float ArmourScale = 1.0f;
	RarityScaling(HealthScale, DamageScale, ArmourScale);
	WriteAttackDamage(DamageScale);
}

void ACataclysmEnemyCharacter::SetAttackDamage(float NewAttackDamage)
{
	if (NewAttackDamage < 0.0f)
	{
		return;
	}

	StartingAttackDamage = NewAttackDamage;
	ApplyStartingAttributes(TEXT("SetAttackDamage"));
}

float ACataclysmEnemyCharacter::BodyGrowthCm() const
{
	// THE CAPSULE AS IT STANDS AGAINST THE CAPSULE AS DESIGNED. See the header. Issues #2706 and #2716.
	return FMath::Max(0.0f, CapsuleGrowthCm(GetCapsuleComponent()));
}

float ACataclysmEnemyCharacter::CapsuleGrowthCm(const UCapsuleComponent* Capsule)
{
	return Capsule ? Capsule->GetScaledCapsuleRadius() - Capsule->GetUnscaledCapsuleRadius() : 0.0f;
}

void ACataclysmEnemyCharacter::SetRarityStep(int32 NewStep)
{
	// A NEGATIVE STEP IS A CALLER ERROR, ANSWERED WITH COMMON. There is nothing
	// below Common on the ladder, and clamping beats letting a bad value make
	// IsBoss's comparison quietly meaningless.
	RarityStep = FMath::Max(0, NewStep);

	// A RARER CREATURE IS PHYSICALLY BIGGER, so a player can tell what they
	// are facing before it hits them. Issue #849.
	//
	// THE ACTOR'S SCALE AND NOT THE CAPSULE'S, so the collision capsule, the
	// body and everything attached move together. It is also what makes
	// GetScaledCapsuleRadius report the real size, which is what the telegraph
	// drawing reads, so a bigger creature's attack shapes follow without a
	// second rule.
	//
	// IT DOES NOT MOVE THE CREATURE, AND THAT WAS TRIED AND UNDONE. A capsule
	// grows from its middle, so a creature placed for its unscaled size ends
	// up half-buried, and the obvious answer is to read where the feet were,
	// scale, and put them back. That works when a creature is first placed and
	// is WRONG WHEN ONE IS RESTORED FROM A SAVE: the saved height already
	// accounts for the scale, so correcting it again raises the creature by
	// the same amount a second time. Three save tests caught it, one reporting
	// a creature saved at Z=90 coming back at Z=740.
	//
	// THE TWO CASES CANNOT BE TOLD APART FROM HERE, and the header above says
	// the order a spawner calls these setters in must not matter. So this only
	// scales, and whoever places a creature does it after its size is known.
	// ACataclysmDungeonGameMode::SpawnFloorCreatures is the one place that has
	// to; the sandbox spawners do not, because their own comments record that
	// the movement component pushes a buried creature back out.
	SetActorScale3D(FVector(FMath::Min(MostBodyScale(), UCataclysmEnemyRarity::BodyScaleForStep(
		UCataclysmEnemyRarity::LoadEnemyRarityTable(), RarityStep))));

	// A BOSS'S BONES ARE BROUGHT UP TO DATE IN EVERY FRAME, DRAWN OR NOT. The engine's characters do so only while
	// they were drawn within the last second (`AlwaysTickPose`, Character.cpp; SkinnedMeshComponent.cpp
	// `ShouldUpdateTransform`), and where a body is drawn follows its bones. So a clip that takes the bones out of
	// sight for over a second leaves them there for good: the body is not drawn, so its bones stay, so it is not drawn.
	// That is how War's last boss was lost in the owner's fight of 2026-12-27 and in the played one of 2026-12-30, 1.5 s
	// into his stone. WHAT IT COSTS: one body's bones in the frames it is not drawn; a floor has one boss.
	TInlineComponentArray<USkeletalMeshComponent*> Bodies(this);
	for (USkeletalMeshComponent* const Body : Bodies)
	{
		if (IsBoss())
		{
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
		else if (Body->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)
		{
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		}
	}

	// RE-APPLIED, BECAUSE THE RARITY IS PART OF THE STAT BLOCK SINCE ISSUE #848.
	// Every other setter here re-applies for the reason SetHealth states: a
	// spawner sets these on the lines after SpawnActor, in whatever order suits
	// it, and the order must not matter. This one did not, because rarity used
	// to change nothing about the creature -- only what its corpse dropped.
	ApplyStartingAttributes(TEXT("SetRarityStep"));
}

void ACataclysmEnemyCharacter::DrawModifiersForRarity(int32 FromTheFloor)
{
	// AND A CATACLYSM BOSS'S VOLATILE CONTRIBUTIONS, issue #3037 slice S4. See `ContributedModifiers`.
	const int32 Wanted =
		UCataclysmEnemyModifiers::CountForRarityStep(RarityStep) + FMath::Max(0, ContributedModifiers);
	// THE FLOOR'S REALITY IS NOT THE CREATURE'S OWN ROW, so it does not fill a rung. Ruled 2026-10-01.
	const int32 Shortfall = Wanted - ModifierRows.Num() + (ModifierRows.Contains(FloorRealityRow) ? 1 : 0);
	if (Shortfall <= 0)
	{
		// ALREADY HAS ENOUGH, OR MORE THAN ENOUGH. More than enough is a
		// creature somebody typed a list onto; the header says why those are
		// kept rather than trimmed back to the rung's count.
		return;
	}

	// A STREAM PER CREATURE, SEEDED FROM ITS OWN IDENTITY AND THE CLOCK, and
	// salted so it is not the stream the drops or the death animation are drawn
	// from. The same shape the drop roll uses and for the reason it gives:
	// creatures made in the same frame must not all come out the same.
	const UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;
	//
	// EXCEPT A CREATURE THE FLOOR ITSELF IS PLACING, which draws from the floor's
	// seed and its place in the floor's list, so the same seed builds the same
	// floor. Issue #2669, ruled 2026-11-01, as #2490 did for the rung.
	FRandomStream Stream(ModifierSeedForTests != 0 ? ModifierSeedForTests
		: FromTheFloor != 0 ? FromTheFloor // A creature's modifiers: the floor's seed when the floor places it.
		: CataclysmSeedMix::Mix(static_cast<int32>(GetUniqueID()), ModifierDrawSalt,
			static_cast<int32>(Now * 1000.0f))); // Through the mix since #2749's seeding slice; it was their XOR.

	// AND NONE THAT DUPLICATES AN EFFECT IT HAS INNATELY: "An innate ability must not duplicate a modifier its own
	// Cataclysm can roll" (the design, the Succubus). Closed for whatever Cataclysm it belongs to now, since a creature
	// takes its dungeon's: a War dungeon's Succubus never rolls `War_Commander`, which its Dominion already grants.
	// Kept out of the pool beside what it carries, and never added to it. Nothing for a creature with no innate effect,
	// whose draw is the one it always was. 2026-11-25. See `InnateEffectNames`.
	const UDataTable* ModifierTable = UCataclysmEnemyModifiers::LoadEnemyModifierTable();
	TArray<FName> NotToDraw = ModifierRows;
	NotToDraw.Append(UCataclysmEnemyModifiers::ClosedByInnateEffects(ModifierTable, DamageType, InnateEffectNames()));

	// AND NO GATEKEEPER, NOR EITHER OTHER FLOOR'S BOSS, DRAWS VOID TWIN, which would stand a second one beside it: a floor's
	// boss or a Cataclysm's own is one creature, and its floor knows it by this class. So its panel never names a modifier
	// that does nothing. 2026-12-22, and the Abyssal Warden and the Champion as bosses 2026-12-23.
	if (IsA<ACataclysmGatekeeperCharacter>() || IsA<ACataclysmAbyssalWardenBossCharacter>()
		|| IsA<ACataclysmChampionCharacter>())
	{
		NotToDraw.Add(FName(FCataclysmVoidModifiers::VoidTwinRow));
	}
	const TArray<FName> Drawn = UCataclysmEnemyModifiers::Draw(
		ModifierTable, DamageType, Shortfall, Stream, NotToDraw);

	ModifierRows.Append(Drawn);

	if (Drawn.IsEmpty())
	{
		return;
	}

	// SAID OUT LOUD, FOR THE REASON THE RARITY LINE IN ACataclysmGameMode IS. A
	// modifier has no name plate and no colour; the hover panel shows it and
	// only while the cursor is on the creature. Without this line the only
	// evidence the draw happened is to find the creature and point at it.
	//
	// Log rather than Verbose, deliberately: it is one line per creature above
	// Common, and it is what a play test is read against.
	TArray<FString> Names;
	for (const FName& Key : Drawn)
	{
		Names.Add(Key.ToString());
	}

	UE_LOG(LogCataclysm, Log,
		   TEXT("%s (%s, rarity step %d) drew %d modifier%s: %s"),
		   *GetName(), *DamageType.ToString(), RarityStep, Drawn.Num(),
		   Drawn.Num() == 1 ? TEXT("") : TEXT("s"),
		   *FString::Join(Names, TEXT(", ")));

	// AND WHAT IT DREW BECOMES STATS NOW, BECAUSE NOTHING LATER DOES IT. Issue
	// #1552. Every spawner calls this after its last setter -- all fifteen of
	// them, eight in the sandbox and seven on a dungeon floor -- and until this
	// line nothing after the draw turned a modifier into a stat. A creature that
	// drew Shielder spawned with no shield, and one that drew Titanic Resolve
	// with its ordinary health, until something happened to call a setter again.
	//
	// THE SAME CALL EVERY SETTER ENDS WITH, for the reason `SetHealth` gives:
	// the order a spawner does these things in must not matter. It refills
	// health and shield to the new maximums, which is right for a creature that
	// has only just been spawned. It is not reached when nothing was drawn, so a
	// Common creature, which draws none, is not touched here.
	//
	// A SPAWNER IS NO LONGER THE ONLY CALLER, AND THIS COMMENT SAID IT WAS. The
	// dungeon rule `Chaos_Volatile_Evolution` raises a wounded creature's rarity
	// in the middle of a fight and calls this afterwards to draw the modifiers
	// the new rung carries. The refill below is wrong for that creature, so that
	// rule reads its health and energy shield before it starts and writes both
	// back when it is done; see `ACataclysmDungeonGameMode::StepVolatileEvolution`.
	// Nothing here tries to tell the two cases apart, for the reason
	// `SetRarityStep` gives about the creature's height: from inside this
	// function they look the same.
	ApplyStartingAttributes(TEXT("DrawModifiersForRarity"));
}

void ACataclysmEnemyCharacter::SetCommanderHealthMultiplier(float NewMultiplier)
{
	const float Wanted = FMath::Max(0.0f, NewMultiplier);
	// UNCHANGED, NOTHING WRITTEN, so a commander with no minion health takes a creature
	// exactly as before #1715: `ApplyStartingAttributes` also rewrites every other figure.
	if (Wanted == CommanderHealthMultiplier)
	{
		return;
	}
	CommanderHealthMultiplier = Wanted;
	ApplyStartingAttributes(TEXT("SetCommanderHealthMultiplier"));
}

void ACataclysmEnemyCharacter::RewriteCommandedFiguresKeepingHealth(float NewMaxHealth, float NewAttackDamage,
																   float NewArmour, float NewMultiplier)
{
	// NOR OVER A PLAYER'S BUILD, as `ApplyStartingAttributes` refuses for the reason it gives.
	if (!AbilitySystemComponent || bHoldsAPlayerBuild)
	{
		return;
	}
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const FGameplayAttribute Shield = UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
	const bool bHoldsHealth = AbilitySystemComponent->HasAttributeSetForAttribute(Health);
	const bool bHoldsShield = AbilitySystemComponent->HasAttributeSetForAttribute(Shield);
	const float HealthBefore = bHoldsHealth ? AbilitySystemComponent->GetNumericAttribute(Health) : 0.0f;
	const float ShieldBefore = bHoldsShield ? AbilitySystemComponent->GetNumericAttribute(Shield) : 0.0f;

	if (NewMaxHealth > 0.0f)
	{
		StartingMaxHealth = NewMaxHealth;
	}
	if (NewAttackDamage >= 0.0f)
	{
		StartingAttackDamage = NewAttackDamage;
	}
	if (NewArmour >= 0.0f)
	{
		StartingArmour = NewArmour;
	}
	CommanderHealthMultiplier = FMath::Max(0.0f, NewMultiplier);
	ApplyStartingAttributes(TEXT("RewriteCommandedFiguresKeepingHealth"), /*bCallerPutsHealthBack=*/true);

	// AND PUT BACK, because `ApplyStartingAttributes` writes health and shield at their maximums. Held at the new maximum,
	// which the vital attribute set's clamp would do anyway; written here so the figure does not rest on it.
	if (bHoldsHealth)
	{
		const float Maximum =
			AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		AbilitySystemComponent->SetNumericAttributeBase(Health, FMath::Min(HealthBefore, Maximum));
	}
	if (bHoldsShield)
	{
		const float Maximum =
			AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute());
		AbilitySystemComponent->SetNumericAttributeBase(Shield, FMath::Min(ShieldBefore, Maximum));
	}
}

ACataclysmEnemyCharacter::FFiguresWrittenOnce::FFiguresWrittenOnce(ACataclysmEnemyCharacter& InCreature)
	: Creature(InCreature)
{
	++Creature.FiguresHeldBack;
}

ACataclysmEnemyCharacter::FFiguresWrittenOnce::~FFiguresWrittenOnce()
{
	if (--Creature.FiguresHeldBack == 0 && Creature.bFiguresWaitToBeWritten)
	{
		Creature.bFiguresWaitToBeWritten = false;
		Creature.ApplyStartingAttributes(TEXT("FFiguresWrittenOnce"));
	}
}

void ACataclysmEnemyCharacter::ApplyStartingAttributes(const TCHAR* Caller, bool bCallerPutsHealthBack)
{
	// NOR OVER A PLAYER'S BUILD, which every setter below would otherwise undo. See `bHoldsAPlayerBuild`.
	if (!AbilitySystemComponent || bHoldsAPlayerBuild)
	{
		return;
	}

	// AND NOT YET, WHILE A CALLER SETS SEVERAL FIGURES IN A ROW: it is run once when the last is set.
	if (FiguresHeldBack > 0 && !bCallerPutsHealthBack)
	{
		bFiguresWaitToBeWritten = true;
		return;
	}

	// AFTER ITS FIRST FRAME IN COMBAT IT IS SAID OUT LOUD, because it writes every starting figure again, health
	// included. Added after the owner's seventh play of the Psyker's fight, 2026-12-06, when its boss bar was seen to
	// refill and nothing in the log said why. NOT FOR A CALLER THAT PUTS HEALTH BACK, where no refill reaches play
	// (the coordinating session's ruling of 2026-12-20).
	if (bEnteredCombat && !bCallerPutsHealthBack)
	{
		UE_LOG(LogCataclysm, Warning,
			   TEXT("%s: ApplyStartingAttributes ran from %s after its first frame in combat, with health %.0f of %.0f "
					"before it; it writes every starting figure again, health included."),
			   *GetNameSafe(this), Caller,
			   AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()),
			   AbilitySystemComponent->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
	}

	// WHAT THE RARITY MULTIPLIES THESE BY. Issue #848: until it, an enemy's
	// rarity changed how much its corpse dropped and nothing else, so a
	// Legendary was exactly as easy to kill as a Common. The figures every
	// spawner passes in are the model's COMMON figures -- `ImpHealth` names
	// `stats_on_floor("Common", ...)` in its own comment -- so scaling from
	// Common is what turns one into the other and leaves Common untouched.
	//
	// THE THREE CLIMB AT DIFFERENT RATES ON PURPOSE. Health multiplies by 1.85 a
	// step and damage by only 1.4, so a Legendary takes 3.4 times as long to
	// kill while hitting under twice as hard. A single multiplier for all three
	// would make every rung above Common a damage race.
	//
	// AND AT TIER 1 A LEGENDARY OR HERALD ENEMY'S HEALTH AND DAMAGE ARE HALVED, inside `RarityScaling`. 2026-12-16.
	float HealthScale = 1.0f;
	float DamageScale = 1.0f;
	float ArmourScale = 1.0f;
	RarityScaling(HealthScale, DamageScale, ArmourScale);

	// Writing to an attribute the ability system does not hold yet raises an
	// engine ensure rather than failing quietly, so each is checked rather than
	// attempted. HasAttributeSetForAttribute is false before the component has
	// been initialised.
	const FGameplayAttribute MaxHealth =
		UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
	if (StartingMaxHealth > 0.0f
		&& AbilitySystemComponent->HasAttributeSetForAttribute(MaxHealth))
	{
		// THE MODIFIERS THIS CREATURE CARRIES MOVE THIS FIGURE, and they do it
		// HERE rather than at the end of the function so that everything
		// downstream reads the final number. The energy shield further down is
		// a share of maximum health, so a creature whose health changed after
		// that was computed would carry a shield sized for health it has not
		// got.
		//
		// A MULTIPLIER ON THE FRESHLY COMPUTED BASE, NEVER ON THE ATTRIBUTE.
		// This function runs again every time a spawner sets anything, so a
		// multiplier applied to the current value would compound on every call.
		// AND WHAT WAR'S 1 ON 1 ATE, ADDED AFTER THE MULTIPLIERS: half the eaten allies' own maximum health, a flat
		// figure each recompute adds again rather than one this rewrite would drop. 2026-12-03.
		const float ScaledHealth = StartingMaxHealth * HealthScale
			* UCataclysmEnemyModifiers::MaxHealthMultiplier(ModifierRows)
			* CommanderHealthMultiplier
			+ OneOnOneAddedMaxHealth
			// AND WHAT THE SECOND HALF OF A SPLIT CREATURE NEEDS TO HOLD ITS SHARE, for the same reason. 2026-12-22.
			+ VoidModifierState.AddedMaxHealth;

		// MAXIMUM FIRST, THEN CURRENT, and the order is not incidental. The vital
		// attribute set clamps health to the maximum in PreAttributeChange, so
		// raising the current value before the maximum would clamp it straight
		// back down to whatever the old maximum was.
		AbilitySystemComponent->SetNumericAttributeBase(MaxHealth, ScaledHealth);
		AbilitySystemComponent->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetHealthAttribute(), ScaledHealth);
	}

	// THE ATTACK DAMAGE, THROUGH THE ONE HELPER THAT WRITES IT. Issues #1820 and #41.
	// An illusion's zero and a floor rule's multiplier are both decided there, so
	// every recompute here honours them, and the two floor-rule setters, which must not
	// re-run this function, write the same figure.
	WriteAttackDamage(DamageScale);

	// --- the rest of the designed stat block. Issue #372 ---
	//
	// UNTIL THIS LANDED AN ENEMY HELD THREE ATTRIBUTES OUT OF ROUGHLY TWENTY.
	// Armour, every resistance, evasion and both crit figures sat at the
	// attribute sets' own defaults and nothing ever wrote to them, so the Brute
	// -- which the design document calls heavily armoured and gives the
	// second-highest armour share of the seven vertical slice enemies -- was a
	// slow enemy with extra health and nothing else.
	//
	// WRITTEN DIRECTLY RATHER THAN THROUGH A GameplayEffect, which was the open
	// question on that issue. These are BASE values, and a modifier layers on
	// top of the base either way, so the effect's one real advantage does not
	// apply here. It would need an asset per enemy or a programmatic effect, and
	// issue #355 rebuilds this transport anyway once the archetype numbers are
	// game data. Two mechanisms for one job is worse than one.
	//
	// NO ZERO CHECKS BELOW, unlike the two writes above. Zero armour, zero
	// resistance and zero evasion are all designed values -- the Imp's armour
	// share really is 0.0 -- so treating zero as "not configured" would make an
	// unarmoured creature impossible to express.
	// ARMOUR SCALES WITH RARITY AND THE THREE BELOW IT DO NOT, which is the
	// split FCataclysmEnemyRarityRow states: rarity scales MAGNITUDE, and
	// evasion, critical chance and critical multiplier say what KIND of creature
	// this is. A Legendary Imp is a bigger Imp, not a different one.
	//
	// AND WHAT TWO OF WAR'S MODIFIERS DO TO THESE FIGURES, 2026-11-25, ahead of their window: Armored Juggernaut's
	// "Gain 50% armor" multiplies the armour and Battle Scarred's "increased critical strike chance" the chance, each
	// on the freshly computed figure as Titanic Resolve's multiplier is on health, so a recompute never compounds them.
	// One for every creature carrying neither. Overpowered's certain critical strike still wins: it is written after,
	// in `ApplyModifierAttributes`.
	ApplyIfHeld(UCataclysmCombatAttributeSet::GetArmorAttribute(),
				StartingArmour * ArmourScale * UCataclysmEnemyModifiers::ArmourMultiplier(ModifierRows));
	ApplyIfHeld(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
				FMath::Max(EvasionPercent, LeastEvasionPercent));
	ApplyIfHeld(UCataclysmCombatAttributeSet::GetCritChanceAttribute(),
				FMath::Min(100.0f, CritChancePercent * UCataclysmEnemyModifiers::CritChanceMultiplier(ModifierRows)));
	ApplyIfHeld(UCataclysmCombatAttributeSet::GetCritMultiplierAttribute(),
				CritMultiplierPercent);

	// ONE FIGURE, AND THIS CREATURE HAS NO TYPED RESISTANCES AT ALL -- it does not
	// hold the attribute set they live in. The design model says so in as many
	// words: "percent of all incoming damage resisted, whatever its type. One
	// figure, not eight." A per-type enemy profile is not something the design
	// has, and inventing one here would be inventing design.
	//
	// IT USED TO BE THE SAME NUMBER WRITTEN INTO ALL EIGHT TYPED SLOTS, and that
	// resisted nothing. `ResistanceFor` in CataclysmDamageCalculation.cpp picks a
	// slot from the incoming hit's damage type, and player damage carries no type
	// -- deliberately, because this creature resists everything equally, so a type
	// would be choosing between eight copies of one number. With no type there was
	// no slot to pick and all eight were skipped. Issue #486.
	//
	// AND BATTLE SCARRED'S "DAMAGE RESISTANCE", ADDED TO IT, War's modifier, 2026-11-25, ahead of its window. Nought
	// for every creature not carrying it. The damage calculation's own resistance cap still bounds the sum.
	ApplyIfHeld(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(),
				ResistancePercent + UCataclysmEnemyModifiers::AddedResistance(ModifierRows));

	// A CREATURE DOES NOT REGENERATE, AND THAT IS A STATED POSITION RATHER THAN
	// AN OMISSION. Issue #653 wired up the three regeneration attributes, which
	// until then no code read at all. UCataclysmVitalAttributeSet's constructor
	// sets health and mana regeneration to 1.0 as a placeholder for a character
	// with no class attached, so leaving them alone would have handed every
	// creature in the game a heal nobody designed: a Brute recovering while the
	// player disengages, and anything walked away from returning to full.
	//
	// THE DESIGN GIVES REGENERATION TO CLASSES, NOT TO CREATURES. Each of the
	// three Demonic class stat lines states a health and a mana regeneration
	// figure. The enemy archetype table has no column for either, and
	// `stats_for` in sim/cataclysm_sim/enemy_stats.py computes no such figure. A
	// creature that should regenerate would be expressed as an archetype
	// property or a modifier, which is issue #355's territory rather than a
	// default nobody chose.
	//
	// ZERO RATHER THAN A SKIPPED TICK, so the rule lives in the creature's own
	// numbers where it can be read and changed, rather than inside the
	// mechanism as a special case for one kind of character.
	//
	// THE ENERGY SHIELD IS THE EXCEPTION, AND THE DESIGN MAKES IT. Issue #1562:
	// its regeneration is written with the shield below, a fifth of the maximum a
	// second, because the design says every source of maximum energy shield
	// grants that rate. A creature with no shield gets nought there.
	ApplyIfHeld(UCataclysmVitalAttributeSet::GetHealthRegenAttribute(), 0.0f);
	ApplyIfHeld(UCataclysmVitalAttributeSet::GetManaRegenAttribute(), 0.0f);

	// THE ENERGY SHIELD, WHICH NOTHING WROTE AT ALL UNTIL ISSUE #485. The
	// fraction reached the generated archetype table and the row struct that
	// reads it, and then stopped: there was no property on this class and no
	// write here, so every enemy in the editor had a shield of zero whatever the
	// design said. The layer itself works -- it is step 7 of the eight in
	// UCataclysmDamageCalculation::Resolve -- so the number was the only thing
	// missing.
	//
	// COMPUTED FROM THE FRACTION AND THE MAXIMUM HEALTH, which is the same
	// arithmetic `stats_for` in sim/cataclysm_sim/enemy_stats.py does:
	// `health * energy_shield_fraction`. Storing a second absolute number here
	// would be a figure that could disagree with the health beside it.
	//
	// READ BACK OFF THE ATTRIBUTE RATHER THAN FROM StartingMaxHealth, because
	// this function runs from the setters AND from InitAbilityActorInfo, and a
	// creature whose health was never set through SetHealth still has the
	// attribute set's own maximum. Reading the attribute gives the right answer
	// in both cases; StartingMaxHealth is zero in the second.
	//
	// MAXIMUM FIRST, THEN CURRENT, for the same reason the health write above
	// says: the vital attribute set clamps the current shield to the maximum, so
	// filling it before raising the maximum would clamp it straight back down.
	//
	// NO ZERO CHECK, like the four writes above it and unlike the two at the top.
	// Five of the seven designed enemies have a fraction of exactly 0.00, so
	// treating zero as "not configured" would make an unshielded creature
	// impossible to express.
	const FGameplayAttribute MaxShield =
		UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute();
	if (AbilitySystemComponent->HasAttributeSetForAttribute(MaxShield))
	{
		const float Health = AbilitySystemComponent->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute());

		// AND WHATEVER THE MODIFIERS ADD. Shielder grants half the creature's
		// maximum health as shield. Added to the archetype's own fraction
		// rather than replacing it, because five of the seven designed
		// creatures have a fraction of zero and the two that do not should
		// keep theirs.
		const float Fraction = EnergyShieldFraction
			+ UCataclysmEnemyModifiers::EnergyShieldShareOfHealth(ModifierRows);
		const float Shield = FMath::Max(0.0f, Health * Fraction);

		AbilitySystemComponent->SetNumericAttributeBase(MaxShield, Shield);
		AbilitySystemComponent->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), Shield);

		// AND IT REFILLS, AT A FIFTH OF ITSELF A SECOND, after the three seconds
		// `UCataclysmRegeneration::ApplyStep` already waits. Issue #1562. From the
		// whole shield, the kind's own share and Shielder's alike, so the Succubus's
		// refills as Shielder's does; nought for a creature with none.
		AbilitySystemComponent->SetNumericAttributeBase(
			UCataclysmVitalAttributeSet::GetEnergyShieldRegenAttribute(),
			Shield * EnergyShieldRegenShareOfMaximum);
	}

	// AND WHAT ELSE THE MODIFIERS THIS CREATURE CARRIES CHANGE. Maximum health
	// is done further up, where it has to be; these three do not feed anything
	// else in this function, so they go last.
	//
	// LAST, SO THEY WIN. Every write above sets a base from the archetype and
	// the rarity, and a modifier is a change to that creature specifically. A
	// modifier written before the archetype's own figure would be overwritten by
	// it on the next call, which happens every time a spawner sets anything.
	ApplyModifierAttributes();
}

void ACataclysmEnemyCharacter::SetLeastEvasionPercent(float Percent)
{
	const float Least = FMath::Max(0.0f, Percent);
	if (LeastEvasionPercent == Least)
	{
		return;
	}
	LeastEvasionPercent = Least;

	// THE BASE, as `ApplyStartingAttributes` writes it, so what lowers or raises evasion for a while still adds to it.
	const FGameplayAttribute Evasion = UCataclysmCombatAttributeSet::GetEvasionAttribute();
	if (AbilitySystemComponent && AbilitySystemComponent->HasAttributeSetForAttribute(Evasion))
	{
		AbilitySystemComponent->SetNumericAttributeBase(Evasion, FMath::Max(EvasionPercent, LeastEvasionPercent));
	}
}

void ACataclysmEnemyCharacter::WriteAttackDamage(float DamageScale)
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	// AN ILLUSION DEALS NOTHING, AND IT IS DECIDED HERE SO THAT EVERY RECOMPUTE
	// HONOURS IT. Issues #1820 and #41. Six public setters re-run
	// `ApplyStartingAttributes`, which writes the damage through this helper, and
	// each would otherwise put the creature's designed damage back; see
	// `bIsAnIllusion` in the header for why the flag is on the creature rather
	// than a zero written once after the floor is populated.
	//
	// THE DESIGNED FIGURE IS LEFT WHERE IT IS RATHER THAN OVERWRITTEN, so a
	// creature that stops being an illusion goes back to dealing exactly what its
	// kind deals, with nothing to restore.
	const FGameplayAttribute Damage =
		UCataclysmCombatAttributeSet::GetAttackDamageAttribute();

	// `>= 0.0f` AND NOT `> 0.0f`, WHICH IS A DEFECT FIX AND NOT PART OF THE
	// ILLUSION. Issues #1820 and #41. Until now, asking for zero through
	// `SetAttackDamage` recorded the zero and skipped this write, so the
	// attribute kept whatever it held: a creature already given its designed
	// damage went on dealing it in full, and the declaration of
	// `StartingAttackDamage` said the opposite. Nothing reported it.
	//
	// THE ILLUSION DOES NOT DEPEND ON THIS, said plainly because it would be easy
	// to read the two changes as one. The branch above answers zero for an
	// illusion whatever this guard says. This is fixed here because the rule is
	// what uncovered it and because a public setter documented as working should
	// work.
	//
	// AND A DUNGEON FLOOR'S RULES MULTIPLY THE SCALED FIGURE: every entry of
	// `DamageMultipliersBySource`, one per rule -- `Famine_Ravenous_Hoard` for time alive,
	// `Death_Grave_Tide` for the wave that placed the creature, `War_March_of_Progress` for
	// how deep the floor is and `Celestial_Golden_Spires` for standing near a spire -- so no
	// rule's figure is lost when another writes. See `DamageMultipliersBySource`.
	//
	// COUNT THE FACTORS RATHER THAN READING A NUMBER HERE. This comment named two rules
	// and said "both" until March of Progress made it three, which is the trap issue
	// #1760 records: a comment that counts what is under it goes wrong without being
	// touched and nothing reports it.
	//
	// AND EVERY RULE'S PART IN ITS BUCKET, since issue #2723: Nothing Is Forgotten's flat damage before the increases
	// and the multipliers, a wraith's increase, and Soul Harvest's "more" beside the floor's. Until then those three
	// were written onto the attribute and this write, which every multiplier makes, dropped them. The order is the one
	// `AttackDamageFromParts` states, and it is the same whichever rule wrote first.
	if (StartingAttackDamage >= 0.0f
		&& AbilitySystemComponent->HasAttributeSetForAttribute(Damage))
	{
		float Added = 0.0f;
		float IncreasedPercent = 0.0f;
		float More = 1.0f;
		SumRuleDamageParts(Added, IncreasedPercent, More);
		AbilitySystemComponent->SetNumericAttributeBase(
			Damage, bIsAnIllusion
				? 0.0f
				: AttackDamageFromParts(StartingAttackDamage * DamageScale, Added, IncreasedPercent,
										More * DamageMultiplierProduct()));
	}
}

bool ACataclysmEnemyCharacter::StrikesBackWhenHit() const
{
	return UCataclysmEnemyModifiers::StrikesBack(ModifierRows);
}

bool ACataclysmEnemyCharacter::TakeAStrikeBackIfDue()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	// AT OR PAST THE INTERVAL, as `AuraPulseIsDue` reads its own: a hit landing exactly one interval after the last
	// strike back is struck back.
	if (bHasStruckBack && Now - LastStrikeBackSeconds < static_cast<double>(SecondsBetweenAttacks()))
	{
		return false;
	}
	bHasStruckBack = true;
	LastStrikeBackSeconds = Now;
	return true;
}

void ACataclysmEnemyCharacter::TakeTheStatsOf(const ACataclysmEnemyCharacter& From)
{
	// WHAT IT CARRIES FIRST, so the rung's write below reads it: the modifier rows scale its armour, its critical
	// strike chance and its resistance in `ApplyStartingAttributes`.
	ModifierRows = From.ModifierRows;
	FloorRealityRow = From.FloorRealityRow;
	StartingAttackDamage = From.StartingAttackDamage;
	StartingArmour = From.StartingArmour;
	EvasionPercent = From.EvasionPercent;
	CritChancePercent = From.CritChancePercent;
	CritMultiplierPercent = From.CritMultiplierPercent;
	ResistancePercent = From.ResistancePercent;
	EnergyShieldFraction = From.EnergyShieldFraction;
	DamageType = From.DamageType;
	DamageMultipliersBySource = From.DamageMultipliersBySource;
	RuleDamageParts = From.RuleDamageParts;

	// AND WHAT THE ORDINARY DUNGEONS DEFEATED GAVE IT, issue #3037 slice S4: a body carries every contribution of the
	// Psyker it splits from (the coordinating session's judgement, 2026-12-04). The attack speed is applied by
	// `SecondsBetweenAttacks` after the interval copied below, so it is copied here and applied once, on the body.
	ContributedAttackSpeedMultiplier = From.ContributedAttackSpeedMultiplier;
	ContributedCreaturesPerCall = From.ContributedCreaturesPerCall;
	ContributedAbilityLevel = From.ContributedAbilityLevel;
	ContributedModifiers = From.ContributedModifiers;

	// ITS INTERVAL AS IT STANDS, which its own class may work out rather than hold (the Gatekeeper's does). Taken before
	// the buffs `SecondsBetweenAttacks` divides by, which belong to where each creature stands and are worked out for
	// each on its own.
	AttackIntervalSeconds = From.DesignedSecondsBetweenAttacks();

	// AND ITS RUNG, WHICH WRITES THEM ALL: its body's scale and `ApplyStartingAttributes`.
	SetRarityStep(From.RarityStep);
	ApplyModifierAttributes();
}

void ACataclysmEnemyCharacter::ApplyModifierAttributes()
{
	if (ModifierRows.IsEmpty())
	{
		// NOTHING TO DO IS THE COMMON CASE. Every Common creature is here, and
		// Common is 60% of what spawns.
		return;
	}

	// ALWAYS CRITS. Overpowered. An enemy's hits already read its own critical
	// strike chance -- `UCataclysmVitalAttributeSet` copies it into the incoming
	// hit -- so this is the whole of the modifier.
	const float Crit = UCataclysmEnemyModifiers::ForcedCritChance(ModifierRows);
	if (Crit >= 0.0f)
	{
		ApplyIfHeld(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), Crit);
	}

	// HEALS FOR A SHARE OF WHAT IT DEALS. Bloodthirsty. `UCataclysmLeech` pays
	// this out over the three seconds after a hit for anything that has the
	// stat, so an enemy needed nothing new for it.
	const float Leech = UCataclysmEnemyModifiers::LifeLeechPercent(ModifierRows);
	if (Leech > 0.0f)
	{
		ApplyIfHeld(UCataclysmVitalAttributeSet::GetLifeLeechAttribute(), Leech);
	}

	// THORNS OF GLASS WRITES NO STAT. Since issue #2749 (B2) it strikes back at
	// whatever hits it for a fifth of its own attack damage, which the attribute set asks
	// of the creature through `StrikesBackWhenHit`; until then it wrote 50
	// retaliation here, and half of every hit taken went back.

	// AND SHRUGS OFF BEING STUNNED, KNOCKED DOWN OR SHOVED. Unyielding. The
	// stat shortens a stun's seconds, a knockdown's seconds and a shove's
	// centimetres and answers nothing at a hundred, so a hundred is immunity.
	// Until 2026-09-05 it touched only the chance of an incidental blunt stun
	// and this modifier could not have been built at all. NOT A SLOW, which
	// this said until 2026-09-17: the decision of 2026-09-05 leaves slows out,
	// and nothing about a slow reads the stat. The knockdown is from issue
	// #1815.
	const float CrowdControl =
		UCataclysmEnemyModifiers::CrowdControlResistancePercent(ModifierRows);
	if (CrowdControl > 0.0f)
	{
		ApplyIfHeld(
			UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(),
			CrowdControl);
	}

	// AND HEALS ITSELF OVER TIME. Relentless. `ApplyStartingAttributes`
	// writes every creature's health regeneration to zero a few lines above,
	// with a comment saying a creature that should regenerate "would be
	// expressed as an archetype property or a modifier". This is that
	// modifier, and it runs after the zero for exactly that reason.
	//
	// A SHARE OF ITS OWN MAXIMUM HEALTH, not a flat figure, because a
	// creature's health grows about twentyfold across the difficulty tiers
	// and again with rarity.
	const float RegenShare =
		UCataclysmEnemyModifiers::HealthRegenShareOfMaximum(ModifierRows);
	if (RegenShare > 0.0f && AbilitySystemComponent)
	{
		const float Health = AbilitySystemComponent->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute());
		ApplyIfHeld(UCataclysmVitalAttributeSet::GetHealthRegenAttribute(),
					Health * RegenShare);
	}
}

void ACataclysmEnemyCharacter::ApplyIfHeld(const FGameplayAttribute& Attribute,
										   float Value)
{
	// THE CHECK IS THE WHOLE POINT OF THE HELPER. Writing to an attribute the
	// ability system does not hold yet raises an engine ensure rather than
	// failing quietly, and HasAttributeSetForAttribute is false until the
	// component has been initialised. ApplyStartingAttributes runs both from the
	// setters and from InitAbilityActorInfo, so it really does run before that
	// sometimes.
	if (AbilitySystemComponent
		&& AbilitySystemComponent->HasAttributeSetForAttribute(Attribute))
	{
		AbilitySystemComponent->SetNumericAttributeBase(Attribute, Value);
	}
}

void ACataclysmEnemyCharacter::SetArmour(float NewArmour)
{
	if (NewArmour < 0.0f)
	{
		return;
	}

	StartingArmour = NewArmour;
	ApplyStartingAttributes(TEXT("SetArmour"));
}

void ACataclysmEnemyCharacter::SetEnergyShieldFraction(float NewFraction)
{
	if (NewFraction < 0.0f)
	{
		return;
	}

	EnergyShieldFraction = NewFraction;
	ApplyStartingAttributes(TEXT("SetEnergyShieldFraction"));
}

void ACataclysmEnemyCharacter::AttackTarget(AActor* Target)
{
	const FName Swing(FCataclysmEnemyVisuals::Swing);
	const FCataclysmEnemyVisuals::FScopedAttack ItsSwing(this, Swing);
	FCataclysmEnemyVisuals::PlayOnTheBody(*this, Swing, ECataclysmEnemyMoment::LetGo);
	if (Target)
	{
		FCataclysmEnemyVisuals::PlayStrike(*this, Swing, Target->GetActorLocation(), 0.0f, Target);
	}

	// ON A FLOOR CARRYING CONTAGIOUS TOUCH, A SWING AT THE PLAYER IS A TOUCH: it deals nothing and, unless the player
	// evades it, adds one Contagion stack. Issues #1820 and #41. Only the basic attack is contact, as ruled; a charge, a
	// stomp, a leap, a projectile or an aura still deals its damage, and a swing at anything but the player (a minion,
	// or a maddened ally) is dealt as always, since the debuff is the player's.
	//
	// EVADED OR NOT IS ASKED OF THE REAL PIPELINE, as ruled: the swing is sent through `ApplyHit` as it always is, with
	// `bSwingIsAContagiousTouch` set, and the attribute set keeps only the evasion step's answer. No second roll and
	// no copy of the evasion formula or of the conditions it reads. The defender's resolved-hit stamp tells a blow that
	// reached the pipeline from one refused before it -- an untargetable player -- which is not a touch.
	ACataclysmDungeonGameMode* Floor = ACataclysmDungeonGameMode::InWorld(GetWorld());
	if (Floor && Floor->ContagiousTouchIsOn() && Cast<ACataclysmPlayerCharacter>(Target))
	{
		UCataclysmAbilitySystemComponent* Touched =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Target));
		const uint32 Before = Touched ? Touched->GetResolvedHitStamp() : 0;
		FCataclysmDamageResult Touch;
		bSwingIsAContagiousTouch = true;
		UCataclysmSkillEffects::ApplyHit(
			this, Target, AttackPercentOfOwnDamage,
			UCataclysmSkillShapes::TagsFromCell(BasicAttackTags), FCataclysmHitDelivery(), &Touch);
		bSwingIsAContagiousTouch = false;
		if (Touched && Touched->GetResolvedHitStamp() != Before && !Touch.bEvaded)
		{
			Floor->NoteContagiousTouch(this);
		}
		UCataclysmMadness::NoteAttackConnects(this, AttackPercentOfOwnDamage);
		return;
	}

	// The same path a player's skill takes: written into the Damage meta
	// attribute and resolved through the full mitigation order. An enemy with no
	// attack damage set deals nothing and says so once, which ApplyHit handles.
	//
	// AND IT CARRIES TAGS NOW, LIKE A PLAYER'S SKILL DOES. Issue #519.
	//
	// AND EACH SWING IS AN ATTACK, its blow the attack's first hit: read only when this creature is a thrall whose
	// commander's Conduit credits it (`first_hit_of_an_attack`, ruled by the coordinating session 2026-12-20).
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetAttacksFirstHitPending(true);
	}
	FCataclysmDamageResult Resolved;
	UCataclysmSkillEffects::ApplyHit(
		this, Target, AttackPercentOfOwnDamage,
		UCataclysmSkillShapes::TagsFromCell(BasicAttackTags), FCataclysmHitDelivery(), &Resolved);
	if (Resolved.Landed() > 0.0f)
	{
		ShowTheObeyedBlow(Target);
	}
	UCataclysmMadness::NoteAttackConnects(this, AttackPercentOfOwnDamage);
}

void ACataclysmEnemyCharacter::StrikeItself()
{
	// ONE WHOSE ORDINARY ATTACK IS AN ABILITY, a shot for example, cannot aim it at itself: what one blow of it deals lands at
	// once. Every other one makes its swing, and the blow lands when the swing connects.
	const int32 Ordinary = OrdinaryAttackAbility();
	if (Ordinary != INDEX_NONE)
	{
		const float Percent = EnemyAbilities()[Ordinary].DamagePercent;
		PlayAttackAnimation();
		UCataclysmSkillEffects::ApplyHit(this, this, Percent, UCataclysmSkillShapes::TagsFromCell(BasicAttackTags));
		UCataclysmMadness::NoteAttackConnects(this, Percent);
		return;
	}
	AttackTarget(this);
}

UAbilitySystemComponent* ACataclysmEnemyCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ACataclysmEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Owner and avatar are both this actor, so there is no possession or
	// replication ordering to wait for. BeginPlay is sufficient on both sides.
	InitAbilityActorInfo();

	// WHAT THIS CREATURE WALKS AT WITH NOTHING HELPING IT, captured before
	// anything can change it. Every creature sets MaxWalkSpeed in its own
	// constructor, so by now it holds the designed figure; recording it here
	// rather than declaring it again per creature means there is one copy of
	// the number and it cannot drift.
	//
	// A CREATURE DESIGNED AT ZERO STAYS AT ZERO. The Void Nexus's designed
	// speed really is 0.0, and 20% more of nothing is nothing, which is the
	// right answer: an aura does not un-root what stands in the middle of its room.
	//
	// A COMMANDER DOES, SINCE ISSUE #2793: a creature the player has taken walks at 1.25 times its commander's pace
	// whatever it was designed at (`RefreshWalkSpeed`). This designed figure is left as it is, so everything that
	// reads it -- the Echoes rule telling a creature that walks from one that cannot, among them -- reads the design.
	if (const UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		DesignedWalkSpeedCmPerSecond = Movement->MaxWalkSpeed;
	}

	FCataclysmEnemyVisuals::LoadAhead(EffectsRow());

	// NOBODY APPEARS OVER A TOWN'S DEPTH, whatever calls it there: an Imp a Gatekeeper calls to a random point, a pyre
	// raised beside a player, and whatever is added later. It begins on the nearest ground (2026-12-23).
	if (!UCataclysmMovement::IsOnGround(GetWorld(), GetActorLocation()))
	{
		SetActorLocation(
			UCataclysmMovement::NearestGround(GetWorld(), GetActorLocation(), UCataclysmTargeting::BodyRadiusOf(this)),
			/*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void ACataclysmEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A CARRIER OF WAR'S 1 ON 1 LEAVING THE WORLD WITHOUT DYING ENDS IT: its ring comes down and a warning still running
	// never forms. The header says why. AFTER A DEATH this finds nothing left to end, because `NoteDeathOfACarrier`
	// ended it at the death.
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		UCataclysmEnemyModifiers::EndOneOnOne(this);
		// AND SO DOES WHAT THE VOID'S MODIFIERS PUT DOWN. After a death there is none: its ground is the floor's. 2026-12-22.
		FCataclysmVoidModifiers::EndWhatItPutDown(this);
	}
	WindUpLook.End();
	Super::EndPlay(EndPlayReason);
}

void ACataclysmEnemyCharacter::KeepTheFightsCamera(bool bFightIsOn, bool bAtOnce)
{
	if (bFightIsOn == bKeepsTheCamera || FightCameraDistanceCm() <= 0.0f || !GetWorld())
	{
		return;
	}
	bKeepsTheCamera = bFightIsOn;
	for (TActorIterator<ACataclysmPlayerCharacter> It(GetWorld()); It; ++It)
	{
		if (bFightIsOn)
		{
			It->BeginAFightsCamera(this, FightCameraDistanceCm(), bAtOnce);
		}
		else
		{
			It->EndAFightsCamera(this);
		}
	}
}

void ACataclysmEnemyCharacter::InitAbilityActorInfo()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	// STUNNED, IT DROPS TO ONE KNEE, whoever stunned it. The owner, 2026-12-23.
	FCataclysmKneel::Watch(this);

	// Now that the attribute sets are registered, whatever health and attack
	// damage a spawner asked for before this point can finally be written.
	ApplyStartingAttributes(TEXT("InitAbilityActorInfo"));

	if (HasAuthority() && StartingAbilitySet)
	{
		GrantedHandles.TakeFromAbilitySystem(AbilitySystemComponent);
		StartingAbilitySet->GiveToAbilitySystem(AbilitySystemComponent, &GrantedHandles, this);
	}
}

void ACataclysmEnemyCharacter::NoteHealthRemovedBySkill(FName SkillRow, float Amount)
{
	if (SkillRow.IsNone() || Amount <= 0.0f)
	{
		return;
	}
	HealthRemovedBySkill.FindOrAdd(SkillRow) += Amount;
}

float ACataclysmEnemyCharacter::MaxHealthForTheSkillSplit() const
{
	const UAbilitySystemComponent* System = GetAbilitySystemComponent();
	return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()) : 0.0f;
}

bool ACataclysmEnemyCharacter::OldPackPassesOver(const AActor* Searcher, const AActor* Candidate)
{
	// A THRALL SUBJUGATE'S ROW STAMPED, AND ONLY WHILE THE STAMP RUNS (DEM-STF-U-5, 2026-12-19). Cheapest first: every
	// candidate no stamp covers answers false before anything is asked of the searcher.
	const ACataclysmEnemyCharacter* Thrall = Cast<ACataclysmEnemyCharacter>(Candidate);
	const UWorld* World = Thrall ? Thrall->GetWorld() : nullptr;
	if (!World || !Searcher || Thrall->IgnoredByOldPackUntilSeconds <= World->GetTimeSeconds())
	{
		return false;
	}
	// SEARCHER-SIDED: A MONSTER, so the player's minions and other thralls choose as before.
	if (UCataclysmTeams::TeamOf(Searcher) != UCataclysmTeams::IdFor(ECataclysmTeam::Monsters))
	{
		return false;
	}
	// ITS OLD PACK, AND EVERY MONSTER FOR A THRALL THAT HAD NONE (ruled 2026-12-19: a creature a wave or a rule brought
	// fought beside every monster on the floor).
	const ACataclysmEnemyCharacter* Creature = Cast<ACataclysmEnemyCharacter>(Searcher);
	const int32 SearchersPack = Creature ? Creature->PackGroup : INDEX_NONE;
	return Thrall->PackGroup == INDEX_NONE || SearchersPack == Thrall->PackGroup;
}
